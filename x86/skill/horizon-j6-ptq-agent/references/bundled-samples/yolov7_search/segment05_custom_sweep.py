#!/usr/bin/env python3
"""Run focused INT16 experiments around YOLOv7 segment_05."""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path


ROOT = Path(__file__).resolve().parent
ONNX_MODEL = os.environ.get(
    "YOLOV7_ONNX_MODEL",
    str(ROOT / "model.onnx"),
)
PREFIX = "yolov7_640x640_nv12"
IMAGE_DIR = os.environ.get("YOLOV7_EVAL_IMAGE_DIR", str(ROOT / "images" / "val"))
LABEL_DIR = os.environ.get("YOLOV7_EVAL_LABEL_DIR", str(ROOT / "labels" / "val"))
CAL_DIR = Path(os.environ.get("YOLOV7_CAL_DIR", str(ROOT / "calibration_data_rgb_f32")))
EVAL_SCRIPT = Path(
    os.environ.get(
        "YOLOV7_EVAL_SCRIPT",
        str(ROOT.parent / "yolov7_detection" / "yolov7_eval.py"),
    )
)
SEGMENT05_REFERENCE = Path(
    os.environ.get(
        "YOLOV7_SEGMENT05_REFERENCE",
        str(ROOT / "segment_sweep_kl_5parts" / "segment_05_int16"),
    )
)


GROUPS = {
    "head3_conv_int16": [
        "/model.77/m.0/Conv",
        "/model.77/m.1/Conv",
        "/model.77/m.2/Conv",
    ],
    "model73_77_int16": [
        "/model.73/conv/Conv",
        "/model.73/act/LeakyRelu",
        "/model.74/conv/Conv",
        "/model.74/act/LeakyRelu",
        "/model.75/conv/Conv",
        "/model.75/act/LeakyRelu",
        "/model.76/conv/Conv",
        "/model.76/act/LeakyRelu",
        "/model.77/m.0/Conv",
        "/model.77/m.1/Conv",
        "/model.77/m.2/Conv",
    ],
    "model76_head_int16": [
        "/model.76/conv/Conv",
        "/model.76/act/LeakyRelu",
        "/model.77/m.0/Conv",
        "/model.77/m.1/Conv",
        "/model.77/m.2/Conv",
    ],
}


def run_stream(cmd: list[str], cwd: Path, log_path: Path) -> None:
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("w", encoding="utf-8", errors="replace") as log_file:
        log_file.write(f"[cwd] {cwd}\n")
        log_file.write("[cmd] " + " ".join(cmd) + "\n\n")
        proc = subprocess.Popen(
            cmd,
            cwd=str(cwd),
            env=os.environ.copy(),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            bufsize=1,
        )
        assert proc.stdout is not None
        for line in proc.stdout:
            log_file.write(line)
        code = proc.wait()
    if code != 0:
        raise subprocess.CalledProcessError(code, cmd)


def parse_json_perf(json_path: Path) -> dict[str, str]:
    if not json_path.exists():
        return {}
    summary = json.loads(json_path.read_text(encoding="utf-8"))["summary"]
    return {
        "latency_us": str(summary.get("latency (us)", "-")),
        "fps": str(summary.get("FPS", "-")),
        "ddr_mb_run": str(summary.get("DDR megabytes per run", "-")),
    }


def parse_eval(log_path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    text = log_path.read_text(encoding="utf-8", errors="replace") if log_path.exists() else ""
    counts = re.search(r"images=(\d+), gt=(\d+), preds=(\d+)", text)
    if counts:
        data["images"] = counts.group(1)
        data["gt"] = counts.group(2)
        data["preds"] = counts.group(3)
    map50 = re.search(r"mAP@0\.50 = ([0-9.]+)", text)
    if map50:
        data["map50"] = map50.group(1)
    map5095 = re.search(r"mAP@0\.50:0\.95 = ([0-9.]+)", text)
    if map5095:
        data["map5095"] = map5095.group(1)
    return data


def write_files(run_dir: Path, nodes: list[str], calibration_type: str) -> Path:
    run_dir.mkdir(parents=True, exist_ok=True)
    work_dir = run_dir / "model_output"
    quant_config = run_dir / "quant_config.json"
    quant_config.write_text(
        json.dumps(
            {
                "model_config": {"all_node_type": "int8"},
                "node_config": {node: {"qtype": "int16"} for node in nodes},
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )

    config = run_dir / "config.yaml"
    config.write_text(
        "\n".join(
            [
                "model_parameters:",
                f"  onnx_model: '{ONNX_MODEL}'",
                '  march: "nash-m"',
                f"  working_dir: '{work_dir}'",
                f"  output_model_file_prefix: '{PREFIX}'",
                '  remove_node_type: "Dequantize"',
                "",
                "input_parameters:",
                '  input_name: ""',
                "  input_type_rt: 'nv12'",
                "  input_type_train: 'rgb'",
                "  input_layout_train: 'NCHW'",
                "  input_shape: ''",
                "  norm_type: 'data_scale'",
                "  mean_value: ''",
                "  scale_value: 0.003921568627451",
                "",
                "calibration_parameters:",
                f"  cal_data_dir: '{CAL_DIR}'",
                f"  calibration_type: '{calibration_type}'",
                f"  quant_config: '{quant_config}'",
                "",
                "compiler_parameters:",
                "  optimize_level: 'O2'",
                "",
            ]
        ),
        encoding="utf-8",
    )
    return config


def run_group(sweep_dir: Path, name: str, nodes: list[str], calibration_type: str, max_images: int, force: bool) -> dict[str, str]:
    run_dir = sweep_dir / name
    config = write_files(run_dir, nodes, calibration_type)
    model_path = run_dir / "model_output" / f"{PREFIX}_quantized_model.bc"
    build_log = run_dir / "build.log"
    eval_log = run_dir / "eval.log"

    if force or not model_path.exists():
        run_stream(["hb_compile", "--config", str(config)], run_dir, build_log)
    if force or not eval_log.exists():
        run_stream(
            [
                "python3",
                "-u",
                str(EVAL_SCRIPT),
                "--model",
                str(model_path),
                "--image-dir",
                IMAGE_DIR,
                "--label-dir",
                LABEL_DIR,
                "--input-layout",
                "NHWC",
                "--max-images",
                str(max_images),
                "--score-thres",
                "0.001",
                "--nms-thres",
                "0.50",
            ],
            run_dir,
            eval_log,
        )

    row = {
        "run": name,
        "node_count": str(len(nodes)),
        "first_node": nodes[0],
        "last_node": nodes[-1],
        "calibration_type": calibration_type,
    }
    row.update(parse_json_perf(run_dir / "model_output" / f"{PREFIX}.json"))
    row.update(parse_eval(eval_log))
    return row


def reference_row() -> dict[str, str]:
    if not (SEGMENT05_REFERENCE / "quant_config.json").exists():
        return {
            "run": "segment05_int16_reference",
            "node_count": "-",
            "first_node": "-",
            "last_node": "-",
            "calibration_type": "kl",
            "map5095": "missing reference; set YOLOV7_SEGMENT05_REFERENCE",
        }
    nodes = list(json.loads((SEGMENT05_REFERENCE / "quant_config.json").read_text(encoding="utf-8"))["node_config"])
    row = {
        "run": "segment05_int16_reference",
        "node_count": str(len(nodes)),
        "first_node": nodes[0],
        "last_node": nodes[-1],
        "calibration_type": "kl",
    }
    row.update(parse_json_perf(SEGMENT05_REFERENCE / "model_output" / f"{PREFIX}.json"))
    row.update(parse_eval(SEGMENT05_REFERENCE / "eval.log"))
    return row


def write_summary(sweep_dir: Path, rows: list[dict[str, str]]) -> None:
    fields = [
        "run",
        "images",
        "gt",
        "preds",
        "map50",
        "map5095",
        "latency_us",
        "fps",
        "ddr_mb_run",
        "node_count",
        "first_node",
        "last_node",
        "calibration_type",
    ]
    summary = sweep_dir / "summary.tsv"
    with summary.open("w", encoding="utf-8") as f:
        f.write("\t".join(fields) + "\n")
        for row in rows:
            f.write("\t".join(str(row.get(field, "-")) for field in fields) + "\n")
    print(summary)
    print(summary.read_text(encoding="utf-8"))


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--workers", type=int, default=3)
    parser.add_argument("--max-images", type=int, default=0)
    parser.add_argument("--calibration-type", default="kl")
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()

    sweep_dir = ROOT / "segment05_custom_sweep_kl"
    if args.force and sweep_dir.exists():
        shutil.rmtree(sweep_dir)
    sweep_dir.mkdir(parents=True, exist_ok=True)
    (sweep_dir / "groups.json").write_text(json.dumps(GROUPS, indent=2) + "\n", encoding="utf-8")

    rows: list[dict[str, str]] = []
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        futures = {
            executor.submit(run_group, sweep_dir, name, nodes, args.calibration_type, args.max_images, args.force): name
            for name, nodes in GROUPS.items()
        }
        for future in as_completed(futures):
            name = futures[future]
            try:
                row = future.result()
                print(f"[done] {name}: mAP50:95={row.get('map5095', '-')}")
                rows.append(row)
            except Exception as exc:
                print(f"[error] {name}: {exc}", file=sys.stderr)
                rows.append({"run": name, "map5095": f"FAILED: {exc}"})

    rows.append(reference_row())
    order = {name: idx for idx, name in enumerate(list(GROUPS) + ["segment05_int16_reference"])}
    rows.sort(key=lambda row: order.get(row["run"], 999))
    write_summary(sweep_dir, rows)


if __name__ == "__main__":
    main()
