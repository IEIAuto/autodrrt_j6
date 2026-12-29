#!/usr/bin/env sh
# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

set -e -v
cd $(dirname $0) || exit

onnx_model="${YOLOV7_ONNX_MODEL:-${ONNX_MODEL:-./model.onnx}}"
march="${J6_MARCH:-nash-m}"
export ESTIMATION_ENABLE=1
export CODEGEN_ENABLE=0

hb_compile --model "${onnx_model}" --march "${march}"
