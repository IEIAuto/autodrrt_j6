#!/usr/bin/env bash
# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

set -euo pipefail

cd "$(dirname "$0")" || exit

pt_model="${YOLO11_PT_MODEL:-./best.pt}"
float_onnx_model="${YOLO11_FLOAT_ONNX_MODEL:-./model_output/yolo11_640x640_nv12_original_float_model.onnx}"
# Default quant model is BC (what gets deployed on board).
# You can override with YOLO11_QUANT_MODEL (or legacy YOLO11_PTQ_ONNX_MODEL).
quant_model="${YOLO11_QUANT_MODEL:-${YOLO11_PTQ_ONNX_MODEL:-./model_output/yolo11_640x640_nv12_quantized_model.bc}}"
quant_backend="${YOLO11_QUANT_BACKEND:-hb}"

image_dir="${YOLO11_MAP_IMAGE_DIR:-./val/images}"
label_dir="${YOLO11_MAP_LABEL_DIR:-./val/labels}"
max_images="${YOLO11_MAP_MAX_IMAGES:-0}"

strides="${YOLO11_MAP_STRIDES:-8,16,32}"
conf_thres="${YOLO11_MAP_CONF_THRES:-0.001}"
iou_thres="${YOLO11_MAP_IOU_THRES:-0.7}"
mask_thres="${YOLO11_MAP_MASK_THRES:-0.5}"
max_det="${YOLO11_MAP_MAX_DET:-300}"

out_dir="${YOLO11_MAP_OUT_DIR:-./map_eval_results}"
mkdir -p "${out_dir}"

run_eval() {
  local name="$1"
  local model="$2"
  local backend="$3"
  local out_json="$4"

  if [ ! -f "${model}" ]; then
    echo "[ERROR] model file not found: ${model}" >&2
    exit 1
  fi

  echo "================ ${name} ================"
  python3 ./yolo11_map_eval.py \
    --model "${model}" \
    --backend "${backend}" \
    --image_dir "${image_dir}" \
    --label_dir "${label_dir}" \
    --max_images "${max_images}" \
    --conf_thres "${conf_thres}" \
    --iou_thres "${iou_thres}" \
    --mask_thres "${mask_thres}" \
    --max_det "${max_det}" \
    --strides "${strides}" \
    --out_json "${out_json}"
}

pt_json="${out_dir}/map_eval_pt.json"
float_json="${out_dir}/map_eval_float_onnx.json"
quant_json="${out_dir}/map_eval_quant.json"
summary_json="${out_dir}/map_eval_summary.json"

run_eval "PT" "${pt_model}" "pt" "${pt_json}"
run_eval "FLOAT_ONNX" "${float_onnx_model}" "hb" "${float_json}"
run_eval "QUANT" "${quant_model}" "${quant_backend}" "${quant_json}"

python3 - <<PY
import json
from pathlib import Path

pt_path = Path("${pt_json}")
float_path = Path("${float_json}")
quant_path = Path("${quant_json}")
summary_path = Path("${summary_json}")

pt = json.loads(pt_path.read_text(encoding="utf-8"))
fo = json.loads(float_path.read_text(encoding="utf-8"))
qo = json.loads(quant_path.read_text(encoding="utf-8"))

summary = {
    "pt": pt,
    "float_onnx": fo,
    "quant": qo,
    "delta": {
        "pt_vs_float_onnx": {
            "segm_map50_95": pt["segm"]["map50_95"] - fo["segm"]["map50_95"],
            "segm_map50": pt["segm"]["map50"] - fo["segm"]["map50"],
            "bbox_map50_95": pt["bbox"]["map50_95"] - fo["bbox"]["map50_95"],
        },
        "float_onnx_vs_quant": {
            "segm_map50_95": fo["segm"]["map50_95"] - qo["segm"]["map50_95"],
            "segm_map50": fo["segm"]["map50"] - qo["segm"]["map50"],
            "bbox_map50_95": fo["bbox"]["map50_95"] - qo["bbox"]["map50_95"],
        },
    },
}

summary_path.write_text(json.dumps(summary, ensure_ascii=False, indent=2),
                        encoding="utf-8")
print("\\n===== MAP EVAL SUMMARY =====")
print(json.dumps(summary["delta"], ensure_ascii=False, indent=2))
print(f"saved summary json: {summary_path}")
PY

echo "done. results dir: ${out_dir}"
