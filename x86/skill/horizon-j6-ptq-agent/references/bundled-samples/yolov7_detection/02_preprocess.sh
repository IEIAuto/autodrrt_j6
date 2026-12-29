#!/usr/bin/env bash
# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

set -e -v
cd $(dirname $0) || exit

src_dir="${YOLOV7_CAL_SRC_DIR:-./images/tl}"
dst_dir="${YOLOV7_CAL_DST_DIR:-./calibration_data_rgb_f32}"
imgsz="${YOLOV7_CAL_IMGSZ:-640}"
sample_num="${YOLOV7_CAL_SAMPLE_NUM:-200}"
sample_mode="${YOLOV7_CAL_SAMPLE_MODE:-head}"
random_seed="${YOLOV7_CAL_RANDOM_SEED:-0}"

export YOLOV7_CAL_SRC_DIR="$src_dir"
export YOLOV7_CAL_DST_DIR="$dst_dir"
export YOLOV7_CAL_IMGSZ="$imgsz"
export YOLOV7_CAL_SAMPLE_NUM="$sample_num"
export YOLOV7_CAL_SAMPLE_MODE="$sample_mode"
export YOLOV7_CAL_RANDOM_SEED="$random_seed"

python3 -u - <<'PY'
import os
import random
import shutil
from pathlib import Path

import cv2
import numpy as np


def compute_affine(from_wh, to_wh):
    from_w, from_h = from_wh
    to_w, to_h = to_wh
    scale = min(to_w / float(from_w), to_h / float(from_h))
    i2d = np.array(
        [
            [scale, 0.0, -scale * from_w * 0.5 + to_w * 0.5 + scale * 0.5 - 0.5],
            [0.0, scale, -scale * from_h * 0.5 + to_h * 0.5 + scale * 0.5 - 0.5],
        ],
        dtype=np.float32,
    )
    return i2d


def simple_yolov7_preprocess(image_bgr, dst_hw):
    dst_h, dst_w = dst_hw
    src_h, src_w = image_bgr.shape[:2]
    i2d = compute_affine((src_w, src_h), (dst_w, dst_h))

    warped = cv2.warpAffine(
        image_bgr,
        i2d,
        (dst_w, dst_h),
        flags=cv2.INTER_LINEAR,
        borderMode=cv2.BORDER_CONSTANT,
        borderValue=(114, 114, 114),
    )
    rgb = cv2.cvtColor(warped, cv2.COLOR_BGR2RGB)
    chw = rgb.transpose(2, 0, 1).astype(np.float32) * (1.0 / 255.0)
    return chw


src_dir = Path(os.environ["YOLOV7_CAL_SRC_DIR"]).resolve()
dst_dir = Path(os.environ["YOLOV7_CAL_DST_DIR"]).resolve()
imgsz = int(os.environ["YOLOV7_CAL_IMGSZ"])
sample_num = int(os.environ["YOLOV7_CAL_SAMPLE_NUM"])
sample_mode = os.environ["YOLOV7_CAL_SAMPLE_MODE"].strip().lower()
random_seed = int(os.environ["YOLOV7_CAL_RANDOM_SEED"])

if not src_dir.exists():
    raise FileNotFoundError(f"calibration source dir not found: {src_dir}")
if imgsz <= 0:
    raise ValueError(f"YOLOV7_CAL_IMGSZ must be > 0, got: {imgsz}")
if sample_num < 0:
    raise ValueError(f"YOLOV7_CAL_SAMPLE_NUM must be >= 0, got: {sample_num}")

exts = {".jpg", ".jpeg", ".png", ".bmp", ".webp"}
images = sorted(p for p in src_dir.iterdir() if p.is_file() and p.suffix.lower() in exts)
if not images:
    raise RuntimeError(f"no image files found in calibration source dir: {src_dir}")

if sample_num == 0 or sample_num >= len(images):
    selected = images
elif sample_mode == "random":
    rng = random.Random(random_seed)
    selected = sorted(rng.sample(images, sample_num))
else:
    selected = images[:sample_num]

if dst_dir.exists():
    shutil.rmtree(dst_dir)
dst_dir.mkdir(parents=True, exist_ok=True)

for index, image_path in enumerate(selected, 1):
    image = cv2.imread(str(image_path), cv2.IMREAD_COLOR)
    if image is None:
        raise RuntimeError(f"failed to read image: {image_path}")

    tensor = simple_yolov7_preprocess(image, (imgsz, imgsz))
    save_path = dst_dir / f"{image_path.stem}.rgb.npy"
    np.save(save_path, tensor)
    print(f"[{index:04d}/{len(selected):04d}] write: {save_path}")

print(f"source_images={len(images)}")
print(f"calibration_images={len(selected)}")
print(f"calibration_dir={dst_dir}")
print("preprocess=simple_yolo Type::V7: affine letterbox, fill=114, BGR->RGB, CHW, float32 / 255")
PY
