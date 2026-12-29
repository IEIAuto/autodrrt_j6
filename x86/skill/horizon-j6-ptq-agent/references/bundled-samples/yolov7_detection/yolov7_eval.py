#!/usr/bin/env python3

import argparse
import logging
from collections import defaultdict
from pathlib import Path

import cv2
import numpy as np
from horizon_tc_ui import HB_ONNXRuntime, HBRuntime
from horizon_tc_ui.utils.tool_utils import init_root_logger

from postprocess import YOLOV7_NAMES, postprocess
from preprocess import infer_image_preprocess


IMAGE_EXTS = {".jpg", ".jpeg", ".png", ".bmp", ".webp"}


def nv12_split_yuv(target_size, input_shapes, input_data):
    width, height = target_size
    image = input_data.flatten()
    y_data = image[:width * height].reshape(input_shapes[0])
    uv_data = image[width * height:].reshape(input_shapes[1])
    return [y_data, uv_data]


def collect_images(image_dir):
    image_dir = Path(image_dir)
    images = sorted(p for p in image_dir.iterdir()
                    if p.is_file() and p.suffix.lower() in IMAGE_EXTS)
    if not images:
        raise RuntimeError(f"no images found in validation dir: {image_dir}")
    return images


def load_yolo_labels(label_file, image_shape):
    height, width = image_shape
    boxes = []
    labels = []
    if not label_file.exists():
        return np.zeros((0, 4), dtype=np.float32), np.zeros((0, ), dtype=np.int64)

    with label_file.open("r") as f:
        for line_no, line in enumerate(f, 1):
            parts = line.strip().split()
            if not parts:
                continue
            if len(parts) < 5:
                raise ValueError(f"invalid label line {label_file}:{line_no}: {line!r}")
            cls, cx, cy, bw, bh = int(float(parts[0])), *map(float, parts[1:5])
            x1 = (cx - bw * 0.5) * width
            y1 = (cy - bh * 0.5) * height
            x2 = (cx + bw * 0.5) * width
            y2 = (cy + bh * 0.5) * height
            boxes.append([x1, y1, x2, y2])
            labels.append(cls)

    return np.asarray(boxes, dtype=np.float32), np.asarray(labels, dtype=np.int64)


def box_iou(box, boxes):
    if boxes.size == 0:
        return np.zeros((0, ), dtype=np.float32)
    x1 = np.maximum(box[0], boxes[:, 0])
    y1 = np.maximum(box[1], boxes[:, 1])
    x2 = np.minimum(box[2], boxes[:, 2])
    y2 = np.minimum(box[3], boxes[:, 3])
    inter = np.maximum(x2 - x1, 0.0) * np.maximum(y2 - y1, 0.0)
    area1 = np.maximum(box[2] - box[0], 0.0) * np.maximum(box[3] - box[1], 0.0)
    area2 = np.maximum(boxes[:, 2] - boxes[:, 0], 0.0) * np.maximum(boxes[:, 3] - boxes[:, 1], 0.0)
    return inter / np.maximum(area1 + area2 - inter, np.finfo(np.float32).eps)


def compute_ap(recall, precision):
    mrec = np.concatenate(([0.0], recall, [1.0]))
    mpre = np.concatenate(([1.0], precision, [0.0]))
    mpre = np.flip(np.maximum.accumulate(np.flip(mpre)))
    x = np.linspace(0, 1, 101)
    return float(np.trapz(np.interp(x, mrec, mpre), x))


def evaluate_class(preds, gts, class_id, iou_threshold):
    class_preds = [p for p in preds if p["class_id"] == class_id]
    class_preds.sort(key=lambda p: p["score"], reverse=True)

    gt_by_image = {}
    total_gt = 0
    for image_id, gt in gts.items():
        mask = gt["labels"] == class_id
        boxes = gt["boxes"][mask]
        gt_by_image[image_id] = {
            "boxes": boxes,
            "matched": np.zeros((len(boxes), ), dtype=bool),
        }
        total_gt += len(boxes)

    if total_gt == 0:
        return None
    if not class_preds:
        return 0.0, 0.0, 0.0, total_gt, 0

    tp = np.zeros((len(class_preds), ), dtype=np.float32)
    fp = np.zeros((len(class_preds), ), dtype=np.float32)

    for idx, pred in enumerate(class_preds):
        gt = gt_by_image[pred["image_id"]]
        gt_boxes = gt["boxes"]
        if len(gt_boxes) == 0:
            fp[idx] = 1.0
            continue

        ious = box_iou(pred["bbox"], gt_boxes)
        best = int(np.argmax(ious))
        if ious[best] >= iou_threshold and not gt["matched"][best]:
            tp[idx] = 1.0
            gt["matched"][best] = True
        else:
            fp[idx] = 1.0

    tp_cum = np.cumsum(tp)
    fp_cum = np.cumsum(fp)
    recall = tp_cum / (total_gt + 1e-16)
    precision = tp_cum / (tp_cum + fp_cum + 1e-16)
    ap = compute_ap(recall, precision)
    return ap, float(recall[-1]), float(precision[-1]), total_gt, len(class_preds)


def compute_metrics(preds, gts, num_classes):
    iou_thresholds = np.arange(0.50, 0.96, 0.05)
    ap_table = defaultdict(list)
    summary_50 = {}

    for cls in range(num_classes):
        for iou_thres in iou_thresholds:
            result = evaluate_class(preds, gts, cls, float(iou_thres))
            if result is None:
                continue
            ap, recall, precision, total_gt, total_pred = result
            ap_table[cls].append(ap)
            if abs(iou_thres - 0.50) < 1e-9:
                summary_50[cls] = {
                    "ap50": ap,
                    "recall50": recall,
                    "precision50": precision,
                    "gt": total_gt,
                    "pred": total_pred,
                }

    ap50_values = [v["ap50"] for v in summary_50.values()]
    map_values = [np.mean(values) for values in ap_table.values() if values]
    return {
        "map50": float(np.mean(ap50_values)) if ap50_values else 0.0,
        "map5095": float(np.mean(map_values)) if map_values else 0.0,
        "per_class": summary_50,
    }


def run_model(sess, image_path, input_layout, score_threshold, nms_threshold):
    model_hw_shape = sess.sess.get_hw(layout=input_layout)
    input_names = sess.input_names
    output_names = sess.output_names

    origin_image, image_data = infer_image_preprocess(
        str(image_path), input_layout, model_hw_shape, sess.model_type)

    if isinstance(sess.sess, HB_ONNXRuntime):
        feed_data = {input_names[0]: image_data}
    else:
        image_data_processed = nv12_split_yuv(target_size=sess.sess.get_hw(),
                                              input_shapes=sess.input_shapes,
                                              input_data=image_data)
        feed_data = dict(zip(input_names, image_data_processed))

    output = sess.run(output_names, feed_data)
    detections = postprocess(list(output),
                             model_hw_shape,
                             origin_image,
                             score_threshold=score_threshold,
                             nms_threshold=nms_threshold,
                             dump_image=False)
    preds = []
    for det in detections:
        preds.append({
            "bbox": np.asarray(det[:4], dtype=np.float32),
            "score": float(det[4]),
            "class_id": int(det[5]),
        })
    return preds


def parse_args():
    parser = argparse.ArgumentParser(description="Evaluate YOLOv7 HB model on YOLO-format val set.")
    parser.add_argument("--model", required=True, help="model_output/*.bc or float ONNX")
    parser.add_argument("--image-dir", required=True, help="YOLO validation image directory")
    parser.add_argument("--label-dir", required=True, help="YOLO validation label directory")
    parser.add_argument("--input-layout", default="", help="NHWC for bc, NCHW for ONNX")
    parser.add_argument("--max-images", type=int, default=0, help="0 means all images")
    parser.add_argument("--score-thres", type=float, default=0.001)
    parser.add_argument("--nms-thres", type=float, default=0.50)
    parser.add_argument("--log-every", type=int, default=10)
    return parser.parse_args()


def main():
    args = parse_args()
    init_root_logger("yolov7_eval", console_level=logging.INFO, file_level=logging.DEBUG)

    image_dir = Path(args.image_dir)
    label_dir = Path(args.label_dir)
    if not label_dir.exists():
        raise FileNotFoundError(f"label dir not found: {label_dir}")

    images = collect_images(image_dir)
    if args.max_images > 0:
        images = images[:args.max_images]

    sess = HBRuntime(model=args.model)
    input_layout = args.input_layout or sess.sess.layout[0]

    all_preds = []
    all_gts = {}
    total_gt = 0
    for idx, image_path in enumerate(images, 1):
        image = cv2.imread(str(image_path), cv2.IMREAD_COLOR)
        if image is None:
            raise RuntimeError(f"failed to read image: {image_path}")
        gt_boxes, gt_labels = load_yolo_labels(label_dir / f"{image_path.stem}.txt",
                                               image.shape[:2])
        total_gt += len(gt_labels)
        all_gts[str(image_path)] = {"boxes": gt_boxes, "labels": gt_labels}

        preds = run_model(sess, image_path, input_layout,
                          args.score_thres, args.nms_thres)
        for pred in preds:
            pred["image_id"] = str(image_path)
        all_preds.extend(preds)

        if idx == 1 or idx % args.log_every == 0 or idx == len(images):
            logging.info("evaluated %d/%d images, preds=%d, gt=%d",
                         idx, len(images), len(all_preds), total_gt)

    metrics = compute_metrics(all_preds, all_gts, len(YOLOV7_NAMES))
    logging.info("images=%d, gt=%d, preds=%d", len(images), total_gt, len(all_preds))
    logging.info("mAP@0.50 = %.6f", metrics["map50"])
    logging.info("mAP@0.50:0.95 = %.6f", metrics["map5095"])

    logging.info("Per-class AP@0.50:")
    for cls, item in sorted(metrics["per_class"].items()):
        name = YOLOV7_NAMES[cls] if 0 <= cls < len(YOLOV7_NAMES) else f"class_{cls}"
        logging.info("  %-28s AP50=%.6f R=%.6f P=%.6f gt=%d pred=%d",
                     name, item["ap50"], item["recall50"], item["precision50"],
                     item["gt"], item["pred"])


if __name__ == "__main__":
    main()
