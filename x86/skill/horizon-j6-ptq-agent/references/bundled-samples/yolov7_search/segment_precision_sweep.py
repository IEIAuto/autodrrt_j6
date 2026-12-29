#!/usr/bin/env python3
"""Split YOLOv7 quantizable nodes into ordered segments and test each as INT16."""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path

import onnx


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
QUANTIZABLE_OPS = {"Conv", "LeakyRelu", "Concat", "MaxPool"}


@dataclass
class Segment:
    index: int
    nodes: list[tuple[int, str, str]]


def ordered_quantizable_nodes() -> list[tuple[int, str, str]]:
    model = onnx.load(ONNX_MODEL)
    nodes: list[tuple[int, str, str]] = []
    for graph_index, node in enumerate(model.graph.node):
        if node.op_type in QUANTIZABLE_OPS and node.name:
            nodes.append((graph_index, node.name, node.op_type))
    return nodes


def split_segments(nodes: list[tuple[int, str, str]], segment_count: int) -> list[Segment]:
    segments: list[Segment] = []
    total = len(nodes)
    start = 0
    for index in range(segment_count):
        end = round(total * (index + 1) / segment_count)
        segments.append(Segment(index=index, nodes=nodes[start:end]))
        start = end
    return segments


def run_stream(cmd: list[str], cwd: Path, log_path: Path, env: dict[str, str] | None = None) -> None:
    log_path.parent.mkdir(parents=True, exist_ok=True)
    merged_env = os.environ.copy()
    if env:
        merged_env.update(env)

    with log_path.open("w", encoding="utf-8", errors="replace") as log_file:
        log_file.write(f"[cwd] {cwd}\n")
        log_file.write("[cmd] " + " ".join(cmd) + "\n\n")
        proc = subprocess.Popen(
            cmd,
            cwd=str(cwd),
            env=merged_env,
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


def parse_build(log_path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    text = log_path.read_text(encoding="utf-8", errors="replace")
    perf = re.search(r"FPS=([0-9.]+), latency = ([0-9.]+) us", text)
    if perf:
        data["fps"] = perf.group(1)
        data["latency_us"] = perf.group(2)
    cosine_lines = re.findall(r"\|\s*output\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)", text)
    if cosine_lines:
        data["output_calibrated_cos"] = cosine_lines[-1][0]
        data["output_quantized_cos"] = cosine_lines[-1][1]
    return data


def parse_eval(log_path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    text = log_path.read_text(encoding="utf-8", errors="replace")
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


def write_variant_files(segment: Segment, sweep_dir: Path, calibration_type: str) -> tuple[Path, Path, Path]:
    variant_dir = sweep_dir / f"segment_{segment.index + 1:02d}_int16"
    work_dir = variant_dir / "model_output"
    variant_dir.mkdir(parents=True, exist_ok=True)

    quant_config = variant_dir / "quant_config.json"
    payload = {
        "model_config": {"all_node_type": "int8"},
        "node_config": {node_name: {"qtype": "int16"} for _, node_name, _ in segment.nodes},
    }
    quant_config.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")

    config = variant_dir / "config.yaml"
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
    return variant_dir, work_dir, config


def run_segment(segment: Segment, sweep_dir: Path, calibration_type: str, max_images: int, force: bool) -> dict[str, str]:
    variant_dir, work_dir, config = write_variant_files(segment, sweep_dir, calibration_type)
    build_log = variant_dir / "build.log"
    eval_log = variant_dir / "eval.log"
    model_path = work_dir / f"{PREFIX}_quantized_model.bc"

    if force or not model_path.exists():
        run_stream(["hb_compile", "--config", str(config)], cwd=variant_dir, log_path=build_log)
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
            cwd=variant_dir,
            log_path=eval_log,
        )

    row = {
        "run": variant_dir.name,
        "segment": str(segment.index + 1),
        "node_count": str(len(segment.nodes)),
        "first_graph_index": str(segment.nodes[0][0]) if segment.nodes else "-",
        "last_graph_index": str(segment.nodes[-1][0]) if segment.nodes else "-",
        "first_node": segment.nodes[0][1] if segment.nodes else "-",
        "last_node": segment.nodes[-1][1] if segment.nodes else "-",
        "calibration_type": calibration_type,
    }
    row.update(parse_build(build_log))
    row.update(parse_eval(eval_log))
    return row


def write_manifest(sweep_dir: Path, segments: list[Segment]) -> None:
    manifest = {
        "onnx_model": ONNX_MODEL,
        "quantizable_ops": sorted(QUANTIZABLE_OPS),
        "segments": [
            {
                "segment": segment.index + 1,
                "node_count": len(segment.nodes),
                "nodes": [
                    {"graph_index": graph_index, "name": name, "op_type": op_type}
                    for graph_index, name, op_type in segment.nodes
                ],
            }
            for segment in segments
        ],
    }
    (sweep_dir / "segments_manifest.json").write_text(
        json.dumps(manifest, indent=2),
        encoding="utf-8",
    )


def write_summary(sweep_dir: Path, rows: list[dict[str, str]]) -> None:
    fields = [
        "run",
        "segment",
        "images",
        "gt",
        "preds",
        "map50",
        "map5095",
        "latency_us",
        "fps",
        "output_quantized_cos",
        "node_count",
        "first_graph_index",
        "last_graph_index",
        "first_node",
        "last_node",
        "calibration_type",
    ]
    summary = sweep_dir / "summary.tsv"
    with summary.open("w", encoding="utf-8") as f:
        f.write("\t".join(fields) + "\n")
        for row in sorted(rows, key=lambda item: int(item.get("segment", "0"))):
            f.write("\t".join(str(row.get(field, "-")) for field in fields) + "\n")
    print(summary)
    print(summary.read_text(encoding="utf-8"))


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--segments", type=int, default=5)
    parser.add_argument("--workers", type=int, default=5)
    parser.add_argument("--max-images", type=int, default=0)
    parser.add_argument("--calibration-type", default="default")
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()

    sweep_dir = ROOT / f"segment_sweep_{args.calibration_type}_{args.segments}parts"
    sweep_dir.mkdir(parents=True, exist_ok=True)

    nodes = ordered_quantizable_nodes()
    segments = split_segments(nodes, args.segments)
    write_manifest(sweep_dir, segments)

    print(f"Quantizable nodes: {len(nodes)}")
    print(f"Sweep dir: {sweep_dir}")
    for segment in segments:
        print(
            f"segment {segment.index + 1}: {len(segment.nodes)} nodes, "
            f"{segment.nodes[0][1]} -> {segment.nodes[-1][1]}"
        )

    rows: list[dict[str, str]] = []
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        futures = {
            executor.submit(run_segment, segment, sweep_dir, args.calibration_type, args.max_images, args.force): segment
            for segment in segments
        }
        for future in as_completed(futures):
            segment = futures[future]
            try:
                row = future.result()
                print(f"[done] segment {segment.index + 1}: mAP50:95={row.get('map5095', '-')}")
                rows.append(row)
            except Exception as exc:
                print(f"[error] segment {segment.index + 1}: {exc}", file=sys.stderr)
                rows.append(
                    {
                        "run": f"segment_{segment.index + 1:02d}_int16",
                        "segment": str(segment.index + 1),
                        "node_count": str(len(segment.nodes)),
                        "first_graph_index": str(segment.nodes[0][0]) if segment.nodes else "-",
                        "last_graph_index": str(segment.nodes[-1][0]) if segment.nodes else "-",
                        "first_node": segment.nodes[0][1] if segment.nodes else "-",
                        "last_node": segment.nodes[-1][1] if segment.nodes else "-",
                        "calibration_type": args.calibration_type,
                        "map5095": f"FAILED: {exc}",
                    }
                )

    write_summary(sweep_dir, rows)


if __name__ == "__main__":
    main()
