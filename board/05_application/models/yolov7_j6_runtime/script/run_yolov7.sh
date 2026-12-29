#!/usr/bin/env sh
# Copyright (c) 2026 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

set -e

SCRIPTS_DIR=$(readlink -f "$(dirname "$0")")
BIN="${SCRIPTS_DIR}/../aarch64/bin/run_yolov7"
LIB="${SCRIPTS_DIR}/../aarch64/lib"

export LD_LIBRARY_PATH=${LIB}:${LD_LIBRARY_PATH}
export BMEM_CACHEABLE=true

MODEL_FILE=${YOLOV7_MODEL_FILE:-${SCRIPTS_DIR}/../../model/yolov7/yolov7_640x640_nv12.hbm}
IMAGE_FILE=${YOLOV7_IMAGE_FILE:-${SCRIPTS_DIR}/../../data/yolov7_val/tl#&1_hangzhouwan_normal_traffic_lamp_1001_0.jpg}
IMAGE_DIR=${YOLOV7_IMAGE_DIR:-}
YUV_FILE=${YOLOV7_YUV_FILE:-}
YUV_WIDTH=${YOLOV7_YUV_WIDTH:-0}
YUV_HEIGHT=${YOLOV7_YUV_HEIGHT:-0}
OUTPUT_IMAGE=${YOLOV7_OUTPUT_IMAGE:-./yolov7_result.jpg}
OUTPUT_DIR=${YOLOV7_OUTPUT_DIR:-./results}
OUTPUT_JSON=${YOLOV7_OUTPUT_JSON:-}
LABEL_OUTPUT_DIR=${YOLOV7_LABEL_OUTPUT_DIR:-./labels}
CLASS_NAMES_FILE=${YOLOV7_CLASS_NAMES:-}

SCORE_THRESHOLD=${YOLOV7_SCORE_THRESHOLD:-0.20}
NMS_THRESHOLD=${YOLOV7_NMS_THRESHOLD:-0.50}
MAX_DETECTIONS=${YOLOV7_MAX_DETECTIONS:-300}
LOOP_COUNT=${YOLOV7_LOOP_COUNT:-1}
LOOP_SLEEP_MS=${YOLOV7_LOOP_SLEEP_MS:-0}
WARMUP_COUNT=${YOLOV7_WARMUP_COUNT:-0}
LOG_EVERY=${YOLOV7_LOG_EVERY:-20}
SAVE_VIS=${YOLOV7_SAVE_VIS:-true}
SAVE_LABELS=${YOLOV7_SAVE_LABELS:-false}
DRAW_BBOX=${YOLOV7_DRAW_BBOX:-true}
DRAW_LABEL=${YOLOV7_DRAW_LABEL:-true}

set -- \
  "--model_file=${MODEL_FILE}" \
  "--class_names_file=${CLASS_NAMES_FILE}" \
  "--output_image=${OUTPUT_IMAGE}" \
  "--output_dir=${OUTPUT_DIR}" \
  "--output_json=${OUTPUT_JSON}" \
  "--label_output_dir=${LABEL_OUTPUT_DIR}" \
  "--score_threshold=${SCORE_THRESHOLD}" \
  "--nms_threshold=${NMS_THRESHOLD}" \
  "--max_detections=${MAX_DETECTIONS}" \
  "--loop_count=${LOOP_COUNT}" \
  "--loop_sleep_ms=${LOOP_SLEEP_MS}" \
  "--warmup_count=${WARMUP_COUNT}" \
  "--log_every=${LOG_EVERY}" \
  "--save_visualization=${SAVE_VIS}" \
  "--save_labels=${SAVE_LABELS}" \
  "--draw_bbox=${DRAW_BBOX}" \
  "--draw_label=${DRAW_LABEL}"

if [ -n "${YUV_FILE}" ]; then
  set -- "$@" \
    "--yuv_file=${YUV_FILE}" \
    "--yuv_width=${YUV_WIDTH}" \
    "--yuv_height=${YUV_HEIGHT}"
elif [ -n "${IMAGE_DIR}" ]; then
  set -- "$@" "--image_dir=${IMAGE_DIR}"
else
  set -- "$@" "--image_file=${IMAGE_FILE}"
fi

exec "${BIN}" "$@"
