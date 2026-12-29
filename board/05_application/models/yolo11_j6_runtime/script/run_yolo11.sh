#!/usr/bin/env sh
# Copyright (c) 2026 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

set -e

bin=../aarch64/bin/run_yolo11
lib=../aarch64/lib

export LD_LIBRARY_PATH=${lib}:${LD_LIBRARY_PATH}
export BMEM_CACHEABLE=true

MODEL_FILE=${YOLO11_MODEL_FILE:-../../model/runtime/yolo11/yolo11_640x640_nv12.hbm}
IMAGE_FILE=${YOLO11_IMAGE_FILE:-../../data/cls_images/zebra_cls.jpg}
IMAGE_DIR=${YOLO11_IMAGE_DIR:-}
OUTPUT_IMAGE=${YOLO11_OUTPUT_IMAGE:-./yolo11_result.jpg}
OUTPUT_DIR=${YOLO11_OUTPUT_DIR:-./results}
LABEL_OUTPUT_DIR=${YOLO11_LABEL_OUTPUT_DIR:-./labels}
CLASS_NAMES_FILE=${YOLO11_CLASS_NAMES:-}

SCORE_THRESHOLD=${YOLO11_SCORE_THRESHOLD:-0.25}
NMS_THRESHOLD=${YOLO11_NMS_THRESHOLD:-0.70}
MASK_THRESHOLD=${YOLO11_MASK_THRESHOLD:-0.50}
MAX_DETECTIONS=${YOLO11_MAX_DETECTIONS:-300}
STRIDES=${YOLO11_STRIDES:-8,16,32}

LOOP_COUNT=${YOLO11_LOOP_COUNT:-1}
LOOP_SLEEP_MS=${YOLO11_LOOP_SLEEP_MS:-0}
WARMUP_COUNT=${YOLO11_WARMUP_COUNT:-0}
LOG_EVERY=${YOLO11_LOG_EVERY:-20}
PROFILE_DETAIL=${YOLO11_PROFILE_DETAIL:-true}

SAVE_VIS=${YOLO11_SAVE_VIS:-true}
SAVE_LABELS=${YOLO11_SAVE_LABELS:-false}
DRAW_BBOX=${YOLO11_DRAW_BBOX:-false}
DRAW_LABEL=${YOLO11_DRAW_LABEL:-false}
DRAW_CONTOUR=${YOLO11_DRAW_CONTOUR:-false}
VIS_MASK_ALPHA=${YOLO11_VIS_MASK_ALPHA:-0.35}

set -- \
  "--model_file=${MODEL_FILE}" \
  "--class_names_file=${CLASS_NAMES_FILE}" \
  "--output_image=${OUTPUT_IMAGE}" \
  "--output_dir=${OUTPUT_DIR}" \
  "--label_output_dir=${LABEL_OUTPUT_DIR}" \
  "--score_threshold=${SCORE_THRESHOLD}" \
  "--nms_threshold=${NMS_THRESHOLD}" \
  "--mask_threshold=${MASK_THRESHOLD}" \
  "--max_detections=${MAX_DETECTIONS}" \
  "--strides=${STRIDES}" \
  "--loop_count=${LOOP_COUNT}" \
  "--loop_sleep_ms=${LOOP_SLEEP_MS}" \
  "--warmup_count=${WARMUP_COUNT}" \
  "--log_every=${LOG_EVERY}" \
  "--profile_detail=${PROFILE_DETAIL}" \
  "--save_visualization=${SAVE_VIS}" \
  "--save_labels=${SAVE_LABELS}" \
  "--draw_bbox=${DRAW_BBOX}" \
  "--draw_label=${DRAW_LABEL}" \
  "--draw_contour=${DRAW_CONTOUR}" \
  "--vis_mask_alpha=${VIS_MASK_ALPHA}"

if [ -n "${IMAGE_DIR}" ]; then
  set -- "$@" "--image_dir=${IMAGE_DIR}"
else
  set -- "$@" "--image_file=${IMAGE_FILE}"
fi

exec "${bin}" "$@"
