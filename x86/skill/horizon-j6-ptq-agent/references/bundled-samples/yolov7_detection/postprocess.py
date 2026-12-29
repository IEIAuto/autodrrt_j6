# Copyright (c) 2021 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

import colorsys
import logging
import os

import cv2
import numpy as np


YOLOV7_NAMES = [
    "green_circle",
    "green_arrow_left",
    "green_arrow_straight",
    "green_arrow_right",
    "red_circle",
    "red_arrow_left",
    "red_arrow_straight",
    "red_arrow_right",
    "yellow_circle",
    "yellow_arrow_left",
    "yellow_arrow_straight",
    "yellow_arrow_right",
    "off",
    "unkonwn",
    "traffic_lamp",
    "parking_pole",
    "traffic_cone",
    "fence",
    "person",
    "red_pedestrian",
    "green_pedestrian",
    "red_bicycle",
    "green_bicycle",
    "pipeline",
    "Prohibition_sign",
    "cordon",
    "leaf",
    "bottle",
    "fall_person",
    "traffic_sign",
    "smoke",
    "cable",
    "confetti",
    "trash_bag",
    "shit",
    "bicycle",
    "stool",
    "manhole_cover",
    "manhole_cover_broken",
    "manhole_cover_lost",
    "manhole_cover_moved",
    "paper_ball",
]

YOLOV7_ANCHORS = np.array(
    [
        [10, 13],
        [16, 30],
        [33, 23],
        [30, 61],
        [62, 45],
        [59, 119],
        [116, 90],
        [156, 198],
        [373, 326],
    ],
    dtype=np.float32,
).reshape(3, 3, 2)
YOLOV7_STRIDES = np.array([8, 16, 32], dtype=np.float32)
YOLOV7_NUM_CLASSES = len(YOLOV7_NAMES)


def _env_float(name, default):
    try:
        return float(os.environ.get(name, default))
    except (TypeError, ValueError):
        logging.warning("Invalid %s=%r, fallback to %s",
                        name, os.environ.get(name), default)
        return float(default)


def _env_int(name, default):
    try:
        return int(os.environ.get(name, default))
    except (TypeError, ValueError):
        logging.warning("Invalid %s=%r, fallback to %s",
                        name, os.environ.get(name), default)
        return int(default)


def _sigmoid(x):
    x = np.clip(x, -80.0, 80.0)
    return 1.0 / (1.0 + np.exp(-x))


def _compute_affine(from_wh, to_wh):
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
    return i2d, cv2.invertAffineTransform(i2d)


def _affine_project(matrix, xyxy):
    out = xyxy.copy()
    out[:, 0] = matrix[0, 0] * xyxy[:, 0] + matrix[0, 1] * xyxy[:, 1] + matrix[0, 2]
    out[:, 1] = matrix[1, 0] * xyxy[:, 0] + matrix[1, 1] * xyxy[:, 1] + matrix[1, 2]
    out[:, 2] = matrix[0, 0] * xyxy[:, 2] + matrix[0, 1] * xyxy[:, 3] + matrix[0, 2]
    out[:, 3] = matrix[1, 0] * xyxy[:, 2] + matrix[1, 1] * xyxy[:, 3] + matrix[1, 2]
    return out


def _normalize_output(output):
    output = np.asarray(output)
    output = np.squeeze(output, axis=0) if output.ndim == 5 and output.shape[0] == 1 else output
    if output.ndim != 4:
        raise ValueError(f"Unsupported YOLOv7 output shape: {output.shape}")
    if output.shape[0] == 3:
        output = output.transpose(1, 2, 0, 3)
    elif output.shape[2] != 3:
        raise ValueError(f"Unsupported YOLOv7 output shape: {output.shape}")
    return output.astype(np.float32, copy=False)


def _decode_one(output, anchors, stride):
    output = _normalize_output(output)
    height, width, num_anchor, num_output = output.shape
    if num_anchor != 3 or num_output != YOLOV7_NUM_CLASSES + 5:
        raise ValueError(
            f"Unexpected YOLOv7 head shape: {output.shape}, "
            f"expected anchors=3 and channels={YOLOV7_NUM_CLASSES + 5}"
        )

    pred = _sigmoid(output)
    grid_y, grid_x = np.meshgrid(np.arange(height), np.arange(width), indexing="ij")
    grid = np.stack((grid_x, grid_y), axis=-1).astype(np.float32)
    grid = grid[:, :, None, :]

    xy = (pred[..., 0:2] * 2.0 - 0.5 + grid) * stride
    wh = (pred[..., 2:4] * 2.0) ** 2 * anchors.reshape(1, 1, 3, 2)
    decoded = np.concatenate([xy, wh, pred[..., 4:]], axis=-1)
    return decoded.reshape(-1, num_output)


def _decode_outputs(model_output):
    if len(model_output) != 3:
        raise ValueError(f"YOLOv7 expects 3 output heads, got {len(model_output)}")

    decoded = []
    # The exported model outputs are small, medium, large heads in stride order.
    for output, anchors, stride in zip(model_output, YOLOV7_ANCHORS, YOLOV7_STRIDES):
        decoded.append(_decode_one(output, anchors, stride))
    return np.concatenate(decoded, axis=0)


def _xywh_to_xyxy(xywh):
    return np.concatenate(
        [xywh[:, :2] - xywh[:, 2:4] * 0.5, xywh[:, :2] + xywh[:, 2:4] * 0.5],
        axis=-1,
    )


def _box_iou(box, boxes):
    x1 = np.maximum(box[0], boxes[:, 0])
    y1 = np.maximum(box[1], boxes[:, 1])
    x2 = np.minimum(box[2], boxes[:, 2])
    y2 = np.minimum(box[3], boxes[:, 3])
    inter = np.maximum(x2 - x1, 0.0) * np.maximum(y2 - y1, 0.0)
    area1 = np.maximum(box[2] - box[0], 0.0) * np.maximum(box[3] - box[1], 0.0)
    area2 = np.maximum(boxes[:, 2] - boxes[:, 0], 0.0) * np.maximum(boxes[:, 3] - boxes[:, 1], 0.0)
    return inter / np.maximum(area1 + area2 - inter, np.finfo(np.float32).eps)


def _nms(boxes, scores, class_ids, iou_threshold, max_det):
    keep = []
    for class_id in np.unique(class_ids):
        inds = np.where(class_ids == class_id)[0]
        inds = inds[np.argsort(scores[inds])[::-1]]
        while inds.size > 0:
            current = inds[0]
            keep.append(current)
            if len(keep) >= max_det or inds.size == 1:
                break
            ious = _box_iou(boxes[current], boxes[inds[1:]])
            inds = inds[1:][ious <= iou_threshold]
        if len(keep) >= max_det:
            break
    return np.array(keep, dtype=np.int64)


def _prepare_origin_image(origin_image):
    image = np.asarray(origin_image)
    if image.ndim == 4:
        image = image[0]
    if image.ndim != 3:
        raise ValueError(f"Unsupported origin image shape: {image.shape}")
    if image.dtype != np.uint8:
        image = np.clip(image, 0, 255).astype(np.uint8)
    return image


def _draw_bboxs(image, detections, out_path):
    canvas = image.copy()
    colors = []
    for i in range(YOLOV7_NUM_CLASSES):
        color = colorsys.hsv_to_rgb(i / max(YOLOV7_NUM_CLASSES, 1), 1.0, 1.0)
        colors.append(tuple(int(c * 255) for c in color))

    for det in detections:
        x1, y1, x2, y2 = [int(round(v)) for v in det["bbox"]]
        score = det["score"]
        class_id = det["class_id"]
        color = colors[class_id % len(colors)]
        cv2.rectangle(canvas, (x1, y1), (x2, y2), color, 2)
        label = YOLOV7_NAMES[class_id] if 0 <= class_id < len(YOLOV7_NAMES) else f"class_{class_id}"
        text = f"{label}: {score:.2f}"
        text_size = cv2.getTextSize(text, cv2.FONT_HERSHEY_SIMPLEX, 0.5, 1)[0]
        top = max(0, y1 - text_size[1] - 4)
        cv2.rectangle(canvas, (x1, top), (x1 + text_size[0] + 4, top + text_size[1] + 4), color, -1)
        cv2.putText(canvas, text, (x1 + 2, top + text_size[1] + 1),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 0, 0), 1, cv2.LINE_AA)
        logging.info("%s confidence: %.4f", label, score)

    cv2.imwrite(out_path, canvas)
    return canvas


def postprocess(model_output,
                model_hw_shape,
                origin_image=None,
                origin_img_shape=None,
                score_threshold=None,
                nms_threshold=None,
                dump_image=True):
    score_threshold = _env_float("YOLOV7_SCORE_THRESHOLD", 0.20) \
        if score_threshold is None else score_threshold
    nms_threshold = _env_float("YOLOV7_NMS_THRESHOLD", 0.50) \
        if nms_threshold is None else nms_threshold
    max_det = _env_int("YOLOV7_MAX_DET", 300)
    out_path = os.environ.get("YOLOV7_VIS_PATH", "demo.jpg")

    if origin_image is not None:
        origin = _prepare_origin_image(origin_image)
        org_h, org_w = origin.shape[:2]
    elif origin_img_shape is not None:
        origin = None
        org_h, org_w = origin_img_shape
    else:
        raise ValueError("origin_image or origin_img_shape is required")

    input_h, input_w = int(model_hw_shape[0]), int(model_hw_shape[1])
    _i2d, d2i = _compute_affine((org_w, org_h), (input_w, input_h))

    pred = _decode_outputs(model_output)
    objectness = pred[:, 4]
    class_prob = pred[:, 5:]
    class_ids = np.argmax(class_prob, axis=1)
    class_scores = class_prob[np.arange(class_prob.shape[0]), class_ids]
    scores = objectness * class_scores

    mask = np.logical_and(objectness >= score_threshold, scores >= score_threshold)
    if not np.any(mask):
        if dump_image and origin is not None:
            cv2.imwrite(out_path, origin)
            logging.info("No detections, saved %s", out_path)
        return []

    boxes = _xywh_to_xyxy(pred[mask, :4])
    boxes = _affine_project(d2i, boxes)
    scores = scores[mask]
    class_ids = class_ids[mask]

    boxes[:, 0::2] = np.clip(boxes[:, 0::2], 0, org_w - 1)
    boxes[:, 1::2] = np.clip(boxes[:, 1::2], 0, org_h - 1)
    valid = np.logical_and(boxes[:, 2] > boxes[:, 0], boxes[:, 3] > boxes[:, 1])
    boxes = boxes[valid]
    scores = scores[valid]
    class_ids = class_ids[valid]

    if boxes.size == 0:
        if dump_image and origin is not None:
            cv2.imwrite(out_path, origin)
            logging.info("No valid detections, saved %s", out_path)
        return []

    keep = _nms(boxes, scores, class_ids, nms_threshold, max_det)
    detections = [
        {
            "bbox": boxes[i].astype(np.float32),
            "score": float(scores[i]),
            "class_id": int(class_ids[i]),
        }
        for i in keep
    ]

    if dump_image and origin is not None:
        _draw_bboxs(origin, detections, out_path)
        logging.info("Detected %d objects, saved %s", len(detections), out_path)
    return [[*det["bbox"], det["score"], det["class_id"]] for det in detections]


def eval_postprocess(model_output,
                     model_hw_shape,
                     entry_dict,
                     score_threshold=0.001,
                     nms_threshold=0.65):
    bboxes_pr = postprocess(model_output,
                            model_hw_shape,
                            origin_img_shape=entry_dict[0]["origin_shape"],
                            score_threshold=score_threshold,
                            nms_threshold=nms_threshold,
                            dump_image=False)
    pred_result = []
    for one_bbox in bboxes_pr:
        pred_result.append({"bbox": one_bbox, "mask": False})
    return pred_result, entry_dict[0]["image_name"]


def calc_accuracy(annotation_path, accuracy):
    raise NotImplementedError("YOLOv7 custom dataset metric is not wired in this sample yet.")


def gen_report(metric_result):
    logging.info("metric_result: %s", metric_result)
