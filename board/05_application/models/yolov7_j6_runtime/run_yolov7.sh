#!/usr/bin/env sh
set -eu

PACKAGE_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export LD_LIBRARY_PATH="${PACKAGE_DIR}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export BMEM_CACHEABLE=true

MODEL_FILE=${YOLOV7_MODEL_FILE:-"${PACKAGE_DIR}/model/yolov7_640x640_nv12.hbm"}
IMAGE_FILE=${YOLOV7_IMAGE_FILE:-"${PACKAGE_DIR}/data/tl#&1_hangzhouwan_normal_traffic_lamp_1001_0.jpg"}
IMAGE_DIR=${YOLOV7_IMAGE_DIR:-}
YUV_FILE=${YOLOV7_YUV_FILE:-}
YUV_WIDTH=${YOLOV7_YUV_WIDTH:-0}
YUV_HEIGHT=${YOLOV7_YUV_HEIGHT:-0}

set -- \
  "${PACKAGE_DIR}/bin/run_yolov7" \
  --model_file="${MODEL_FILE}" \
  --output_image="${YOLOV7_OUTPUT_IMAGE:-${PACKAGE_DIR}/yolov7_result.jpg}" \
  --output_dir="${YOLOV7_OUTPUT_DIR:-${PACKAGE_DIR}/results}" \
  --output_json="${YOLOV7_OUTPUT_JSON:-}" \
  --label_output_dir="${YOLOV7_LABEL_OUTPUT_DIR:-${PACKAGE_DIR}/labels}" \
  --class_names_file="${YOLOV7_CLASS_NAMES:-}" \
  --score_threshold="${YOLOV7_SCORE_THRESHOLD:-0.20}" \
  --nms_threshold="${YOLOV7_NMS_THRESHOLD:-0.50}" \
  --max_detections="${YOLOV7_MAX_DETECTIONS:-300}" \
  --loop_count="${YOLOV7_LOOP_COUNT:-1}" \
  --loop_sleep_ms="${YOLOV7_LOOP_SLEEP_MS:-0}" \
  --warmup_count="${YOLOV7_WARMUP_COUNT:-0}" \
  --log_every="${YOLOV7_LOG_EVERY:-20}" \
  --save_visualization="${YOLOV7_SAVE_VIS:-true}" \
  --save_labels="${YOLOV7_SAVE_LABELS:-false}" \
  --draw_bbox="${YOLOV7_DRAW_BBOX:-true}" \
  --draw_label="${YOLOV7_DRAW_LABEL:-true}"

if [ -n "${YUV_FILE}" ]; then
  set -- "$@" --yuv_file="${YUV_FILE}" --yuv_width="${YUV_WIDTH}" --yuv_height="${YUV_HEIGHT}"
elif [ -n "${IMAGE_DIR}" ]; then
  set -- "$@" --image_dir="${IMAGE_DIR}"
else
  set -- "$@" --image_file="${IMAGE_FILE}"
fi

exec "$@"
