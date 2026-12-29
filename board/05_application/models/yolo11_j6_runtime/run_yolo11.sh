#!/usr/bin/env sh
set -eu
PACKAGE_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export LD_LIBRARY_PATH="${PACKAGE_DIR}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export BMEM_CACHEABLE=true
exec "${PACKAGE_DIR}/bin/run_yolo11" \
  --model_file="${YOLO11_MODEL_FILE:-${PACKAGE_DIR}/model/yolo11_640x640_nv12.hbm}" \
  --image_file="${YOLO11_IMAGE_FILE:-${PACKAGE_DIR}/data/demo.jpg}" \
  --output_image="${YOLO11_OUTPUT_IMAGE:-${PACKAGE_DIR}/yolo11_result.jpg}" \
  --output_dir="${YOLO11_OUTPUT_DIR:-${PACKAGE_DIR}/results}" \
  --label_output_dir="${YOLO11_LABEL_OUTPUT_DIR:-${PACKAGE_DIR}/labels}" \
  --score_threshold="${YOLO11_SCORE_THRESHOLD:-0.25}" \
  --nms_threshold="${YOLO11_NMS_THRESHOLD:-0.70}" \
  --mask_threshold="${YOLO11_MASK_THRESHOLD:-0.50}" \
  --max_detections="${YOLO11_MAX_DETECTIONS:-300}" \
  --strides="${YOLO11_STRIDES:-8,16,32}" \
  --loop_count="${YOLO11_LOOP_COUNT:-1}" \
  --warmup_count="${YOLO11_WARMUP_COUNT:-0}" \
  --save_visualization="${YOLO11_SAVE_VIS:-true}" \
  --save_labels="${YOLO11_SAVE_LABELS:-false}"
