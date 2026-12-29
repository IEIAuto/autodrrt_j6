#!/bin/bash
# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

set -v -e
cd $(dirname $0) || exit

#for converted quanti model evaluation
quanti_model_file="${YOLOV7_QUANT_MODEL:-./model_output/yolov7_640x640_nv12_quantized_model.bc}"
quanti_input_layout="NHWC"

original_model_file="${YOLOV7_ORIGINAL_MODEL:-./model_output/yolov7_640x640_nv12_original_float_model.onnx}"
original_input_layout="NCHW"

if [[ "${1:-}" =~ "origin" ]];  then
  model=$original_model_file
  layout=$original_input_layout
else
  model=$quanti_model_file
  layout=$quanti_input_layout
fi

image_path="${YOLOV7_EVAL_IMAGE_DIR:-./images/val}"
label_path="${YOLOV7_EVAL_LABEL_DIR:-./labels/val}"
eval_script="${YOLOV7_EVAL_SCRIPT:-./yolov7_eval.py}"
score_thres="${YOLOV7_EVAL_SCORE_THRESHOLD:-0.001}"
nms_thres="${YOLOV7_EVAL_NMS_THRESHOLD:-0.50}"


if [ -z "${2:-}" ]; then 
  total_image_number=0
else
  total_image_number=$2
fi

# -------------------------------------------------------------------------------------------------------------
# shell command "sh 05_evaluate.sh" runs quanti full evaluation by default 
# If quanti model eval is intended, please run the shell via command "sh 05_evaluate.sh quanti"
# If float  model eval is intended, please run the shell via command "sh 05_evaluate.sh origin"#
# If quanti model quick eval test is intended, please run the shell via command "sh 05_evaluate.sh quanti 20"
# If float  model quick eval test is intended, please run the shell via command "sh 05_evaluate.sh origin 20"
# -------------------------------------------------------------------------------------------------------------
python3 -u "${eval_script}" \
  --model "${model}" \
  --image-dir "${image_path}" \
  --label-dir "${label_path}" \
  --input-layout "${layout}" \
  --max-images "${total_image_number}" \
  --score-thres "${score_thres}" \
  --nms-thres "${nms_thres}"
