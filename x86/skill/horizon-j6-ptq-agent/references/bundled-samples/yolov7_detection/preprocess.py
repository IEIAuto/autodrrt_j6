# Copyright (c) 2021 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

import cv2
import numpy as np

try:
    from horizon_tc_ui.data.dataloader import COCODataLoader
    from horizon_tc_ui.data.transformer import (BGR2RGBTransformer,
                                                HWC2CHWTransformer,
                                                PadResizeTransformer,
                                                RGB2NV12Transformer,
                                                ScaleTransformer)
except ImportError:
    COCODataLoader = None
    BGR2RGBTransformer = None
    HWC2CHWTransformer = None
    PadResizeTransformer = None
    RGB2NV12Transformer = None
    ScaleTransformer = None


model_input_height = 640
model_input_width = 640


def compute_affine(from_wh, to_wh):
    from_w, from_h = from_wh
    to_w, to_h = to_wh
    scale = min(to_w / float(from_w), to_h / float(from_h))
    return np.array(
        [
            [scale, 0.0, -scale * from_w * 0.5 + to_w * 0.5 + scale * 0.5 - 0.5],
            [0.0, scale, -scale * from_h * 0.5 + to_h * 0.5 + scale * 0.5 - 0.5],
        ],
        dtype=np.float32,
    )


def _letterbox_bgr(image_bgr, input_shape):
    dst_h, dst_w = input_shape
    src_h, src_w = image_bgr.shape[:2]
    i2d = compute_affine((src_w, src_h), (dst_w, dst_h))
    return cv2.warpAffine(
        image_bgr,
        i2d,
        (dst_w, dst_h),
        flags=cv2.INTER_LINEAR,
        borderMode=cv2.BORDER_CONSTANT,
        borderValue=(114, 114, 114),
    )


def _rgb_to_nv12(rgb):
    height, width = rgb.shape[:2]
    i420 = cv2.cvtColor(rgb, cv2.COLOR_RGB2YUV_I420).reshape(-1)
    y_size = height * width
    uv_size = y_size // 4
    y = i420[:y_size]
    u = i420[y_size:y_size + uv_size].reshape(height // 2, width // 2)
    v = i420[y_size + uv_size:].reshape(height // 2, width // 2)
    uv = np.empty((height // 2, width // 2, 2), dtype=np.uint8)
    uv[:, :, 0] = u
    uv[:, :, 1] = v
    return np.concatenate([y, uv.reshape(-1)])


def _preprocess_for_onnx(image_bgr, input_shape):
    warped = _letterbox_bgr(image_bgr, input_shape)
    rgb = cv2.cvtColor(warped, cv2.COLOR_BGR2RGB)
    chw = rgb.transpose(2, 0, 1).astype(np.float32) * (1.0 / 255.0)
    return np.expand_dims(chw, axis=0)


def _preprocess_for_bc(image_bgr, input_shape):
    warped = _letterbox_bgr(image_bgr, input_shape)
    rgb = cv2.cvtColor(warped, cv2.COLOR_BGR2RGB)
    return _rgb_to_nv12(rgb)


def calibration_transformers():
    """
    Kept for the standard data_preprocess.py entry. The 02_preprocess.sh in
    this sample uses its own simple_yolo-compatible implementation.
    """
    if PadResizeTransformer is None:
        raise ImportError("horizon_tc_ui data transformers are unavailable")
    return [
        PadResizeTransformer(target_size=(model_input_height, model_input_width),
                             pad_value=114.0,
                             pad_position="boundary"),
        HWC2CHWTransformer(),
        BGR2RGBTransformer(data_format="CHW"),
        ScaleTransformer(scale_value=0.003921568627451),
    ]


def infer_transformers(input_shape, input_layout="NHWC"):
    if PadResizeTransformer is None:
        raise ImportError("horizon_tc_ui data transformers are unavailable")
    return [
        PadResizeTransformer(target_size=input_shape,
                             pad_value=114.0,
                             pad_position="boundary"),
        BGR2RGBTransformer(data_format="HWC"),
        RGB2NV12Transformer(data_format="HWC", cvt_mode="opencv"),
    ]


def infer_image_preprocess(image_file, input_layout, input_shape, model_type):
    image_bgr = cv2.imread(image_file, cv2.IMREAD_COLOR)
    if image_bgr is None:
        raise RuntimeError(f"failed to read image: {image_file}")

    origin_image = np.expand_dims(image_bgr, axis=0)
    if len(input_shape) != 2:
        raise ValueError(f"input_shape should be (height, width), got: {input_shape}")
    input_shape = (int(input_shape[0]), int(input_shape[1]))

    if model_type == "bc":
        processed_image = _preprocess_for_bc(image_bgr, input_shape)
    else:
        processed_image = _preprocess_for_onnx(image_bgr, input_shape)
    return origin_image, processed_image


def eval_image_preprocess(image_path, annotation_path, input_shape,
                          input_layout, model_type):
    if COCODataLoader is None:
        raise ImportError("horizon_tc_ui data dataloader is unavailable")
    transformers = infer_transformers(input_shape, input_layout) \
        if model_type == "bc" else calibration_transformers()
    return COCODataLoader(transformers,
                          image_path,
                          annotation_path,
                          imread_mode="opencv")
