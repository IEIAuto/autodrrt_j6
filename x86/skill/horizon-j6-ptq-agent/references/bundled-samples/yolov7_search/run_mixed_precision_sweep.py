#!/usr/bin/env python3
import argparse
import json
import os
import re
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SWEEP_DIR = Path(__file__).resolve().parent / "mixed_precision_sweep"
ONNX_MODEL = os.environ.get(
    "YOLOV7_ONNX_MODEL",
    str(ROOT / "yolov7_detection" / "model.onnx"),
)
IMAGE_DIR = os.environ.get("YOLOV7_EVAL_IMAGE_DIR", str(ROOT / "yolov7_detection" / "images" / "val"))
LABEL_DIR = os.environ.get("YOLOV7_EVAL_LABEL_DIR", str(ROOT / "yolov7_detection" / "labels" / "val"))
EVAL_SCRIPT = Path(
    os.environ.get(
        "YOLOV7_EVAL_SCRIPT",
        str(ROOT / "yolov7_detection" / "yolov7_eval.py"),
    )
)
PREFIX = "yolov7_640x640_nv12"
CAL_DIR = Path(
    os.environ.get(
        "YOLOV7_CAL_DIR",
        str(ROOT / "yolov7_detection" / "calibration_data_rgb_f32_random200_seed20260506"),
    )
)


@dataclass
class Variant:
    name: str
    quant_nodes: list[str] = field(default_factory=list)
    notes: str = ""


NODE_TOP10 = [
    "/model.2/conv/Conv",
    "/model.3/conv/Conv",
    "/model.64/Concat",
    "/model.63/act/LeakyRelu",
    "/model.65/conv/Conv",
    "/model.0/act/LeakyRelu",
    "/model.0/conv/Conv",
    "/model.1/conv/Conv",
    "/model.72/Concat",
    "/model.73/conv/Conv",
]

ACTIVATION_TOP10 = [
    "/model.1/act/LeakyRelu",
    "/model.64/Concat",
    "/model.63/act/LeakyRelu",
    "/model.63/conv/Conv",
    "/model.0/conv/Conv",
    "/model.0/act/LeakyRelu",
    "/model.72/Concat",
    "/model.71/conv/Conv",
    "/model.71/act/LeakyRelu",
]

VARIANTS = [
    Variant(
        name="kl_activation_top3_int16",
        quant_nodes=ACTIVATION_TOP10[:3],
        notes="KL random200, activation sensitivity top3 set to INT16.",
    ),
    Variant(
        name="kl_activation_top5_int16",
        quant_nodes=ACTIVATION_TOP10[:5],
        notes="KL random200, activation sensitivity top5 set to INT16.",
    ),
    Variant(
        name="kl_activation_top10_int16",
        quant_nodes=ACTIVATION_TOP10,
        notes="KL random200, activation sensitivity top10 excluding input calibration set to INT16.",
    ),
    Variant(
        name="kl_node_top3_int16",
        quant_nodes=NODE_TOP10[:3],
        notes="KL random200, node sensitivity top3 set to INT16.",
    ),
    Variant(
        name="kl_node_top5_int16",
        quant_nodes=NODE_TOP10[:5],
        notes="KL random200, node sensitivity top5 set to INT16.",
    ),
    Variant(
        name="kl_node_top10_int16",
        quant_nodes=NODE_TOP10,
        notes="KL random200, node sensitivity top10 set to INT16.",
    ),
]


def run_stream(cmd, cwd, log_path, env=None):
    log_path.parent.mkdir(parents=True, exist_ok=True)
    merged_env = os.environ.copy()
    if env:
        merged_env.update(env)
    print(f"\n[run] cwd={cwd}")
    print("[run] " + " ".join(str(x) for x in cmd))
    with log_path.open("w", encoding="utf-8", errors="replace") as log_file:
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
            sys.stdout.write(line)
            log_file.write(line)
        code = proc.wait()
    if code != 0:
        raise subprocess.CalledProcessError(code, cmd)


def write_variant_files(variant):
    variant_dir = SWEEP_DIR / variant.name
    work_dir = variant_dir / "model_output"
    variant_dir.mkdir(parents=True, exist_ok=True)

    quant_config = variant_dir / "quant_config.json"
    payload = {
        "model_config": {"all_node_type": "int8"},
        "node_config": {node: {"qtype": "int16"} for node in variant.quant_nodes},
    }
    quant_config.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")

    config_path = variant_dir / "config.yaml"
    config_path.write_text(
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
                "  calibration_type: 'kl'",
                f"  quant_config: '{quant_config}'",
                "",
                "compiler_parameters:",
                "  optimize_level: 'O2'",
                "",
            ]
        ),
        encoding="utf-8",
    )
    return variant_dir, work_dir, config_path


def parse_eval(log_path):
    data = {}
    text = log_path.read_text(encoding="utf-8", errors="replace")
    match = re.search(r"images=(\d+), gt=(\d+), preds=(\d+)", text)
    if match:
        data.update({"images": match.group(1), "gt": match.group(2), "preds": match.group(3)})
    match = re.search(r"mAP@0\.50 = ([0-9.]+)", text)
    if match:
        data["map50"] = match.group(1)
    match = re.search(r"mAP@0\.50:0\.95 = ([0-9.]+)", text)
    if match:
        data["map5095"] = match.group(1)
    return data


def parse_build(log_path):
    data = {}
    text = log_path.read_text(encoding="utf-8", errors="replace")
    match = re.search(r"FPS=([0-9.]+), latency = ([0-9.]+) us", text)
    if match:
        data["fps"] = match.group(1)
        data["latency_us"] = match.group(2)
    for name in ["output", "286", "298"]:
        match = re.search(rf"\|\s*{re.escape(name)}\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)", text)
        if match:
            data[f"cos_{name}"] = match.group(2)
    return data


def run_variant(variant, max_images, force):
    variant_dir, work_dir, config_path = write_variant_files(variant)
    build_log = variant_dir / "build.log"
    eval_log = variant_dir / "eval.log"
    model_path = work_dir / f"{PREFIX}_quantized_model.bc"

    if force or not model_path.exists():
        run_stream(["hb_compile", "--config", str(config_path)], cwd=variant_dir, log_path=build_log)
    else:
        print(f"[skip] build exists for {variant.name}: {model_path}")

    if force or not eval_log.exists():
        eval_cmd = [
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
        ]
        run_stream(eval_cmd, cwd=variant_dir, log_path=eval_log)
    else:
        print(f"[skip] eval exists for {variant.name}: {eval_log}")

    row = {
        "run": variant.name,
        "quant_nodes": str(len(variant.quant_nodes)),
        "quant_node_list": ",".join(variant.quant_nodes),
        "notes": variant.notes,
    }
    row.update(parse_build(build_log))
    row.update(parse_eval(eval_log))
    return row


def write_summary(rows):
    fields = [
        "run",
        "images",
        "gt",
        "preds",
        "map50",
        "map5095",
        "latency_us",
        "fps",
        "quant_nodes",
        "cos_output",
        "cos_286",
        "cos_298",
        "notes",
        "quant_node_list",
    ]
    SWEEP_DIR.mkdir(parents=True, exist_ok=True)
    summary = SWEEP_DIR / "summary.tsv"
    with summary.open("w", encoding="utf-8") as f:
        f.write("\t".join(fields) + "\n")
        for row in rows:
            f.write("\t".join(str(row.get(field, "-")) for field in fields) + "\n")
    print(f"\n[summary] {summary}")
    print(summary.read_text(encoding="utf-8"))


def parse_args():
    parser = argparse.ArgumentParser(description="Run KL random200 mixed-precision sweep.")
    parser.add_argument("--list", action="store_true", help="list variants and exit")
    parser.add_argument("--variants", nargs="*", help="variant names to run; default runs all")
    parser.add_argument("--force", action="store_true", help="rebuild and reevaluate even if outputs exist")
    parser.add_argument("--max-images", type=int, default=0, help="0 means all validation images")
    return parser.parse_args()


def main():
    args = parse_args()
    variants_by_name = {variant.name: variant for variant in VARIANTS}
    if args.list:
        for variant in VARIANTS:
            print(f"{variant.name}\t{len(variant.quant_nodes)}\t{variant.notes}")
        return

    if args.variants:
        missing = [name for name in args.variants if name not in variants_by_name]
        if missing:
            raise SystemExit(f"unknown variants: {missing}")
        selected = [variants_by_name[name] for name in args.variants]
    else:
        selected = VARIANTS

    rows = []
    for variant in selected:
        print(f"\n========== {variant.name} ==========")
        try:
            rows.append(run_variant(variant, args.max_images, args.force))
        except Exception as exc:
            print(f"[error] {variant.name}: {exc}", file=sys.stderr)
            rows.append({
                "run": variant.name,
                "quant_nodes": str(len(variant.quant_nodes)),
                "quant_node_list": ",".join(variant.quant_nodes),
                "notes": f"FAILED: {exc}",
            })
    write_summary(rows)


if __name__ == "__main__":
    main()
