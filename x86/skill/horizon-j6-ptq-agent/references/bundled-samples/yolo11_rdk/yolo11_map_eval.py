#!/usr/bin/env python3
# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.

import argparse
import json
import logging
from pathlib import Path
from typing import Iterable, List, Tuple

import cv2
import numpy as np
from horizon_tc_ui import HB_ONNXRuntime, HBRuntime
from pycocotools.coco import COCO
from pycocotools.cocoeval import COCOeval
from pycocotools import mask as mask_utils

from preprocess import infer_image_preprocess
from postprocess import (DEFAULT_NAMES, DEFAULT_STRIDES, _decode_predictions,
                         _make_masks, _nms, _prepare_origin_image,
                         _scale_boxes_to_original, _scale_masks_to_original)


def nv12_split_yuv(target_size: Iterable, input_shapes: list,
                   input_data: np.ndarray) -> list:
    width, height = target_size
    image = input_data.flatten()
    y_data = image[:width * height].reshape(input_shapes[0])
    uv_data = image[width * height:].reshape(input_shapes[1])
    return [y_data, uv_data]


def collect_images(image_dir: Path) -> List[Path]:
    exts = {".jpg", ".jpeg", ".png", ".bmp", ".webp"}
    files = [p for p in image_dir.iterdir() if p.is_file() and p.suffix.lower() in exts]
    return sorted(files)


def parse_strides(raw: str) -> Tuple[int, int, int]:
    if not raw:
        return tuple(int(x) for x in DEFAULT_STRIDES)
    vals = [int(x.strip()) for x in raw.split(",") if x.strip()]
    if len(vals) != 3 or any(v <= 0 for v in vals):
        raise ValueError(f"Invalid --strides={raw}, expected like 16,32,64")
    return tuple(vals)


def polygon_area(xs: np.ndarray, ys: np.ndarray) -> float:
    # Shoelace formula.
    return float(0.5 * np.abs(np.dot(xs, np.roll(ys, -1)) - np.dot(ys, np.roll(xs, -1))))


def parse_yolo_seg_label(label_file: Path, width: int, height: int):
    anns = []
    if not label_file.exists():
        return anns

    with label_file.open("r", encoding="utf-8") as f:
        lines = f.readlines()

    for line in lines:
        line = line.strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) < 7:
            continue

        try:
            cls_id = int(float(parts[0]))
            coords = np.array([float(x) for x in parts[1:]], dtype=np.float32)
        except ValueError:
            continue

        if coords.size % 2 == 1:
            coords = coords[:-1]
        if coords.size < 6:
            continue

        xs = np.clip(coords[0::2] * float(width), 0.0, float(width - 1))
        ys = np.clip(coords[1::2] * float(height), 0.0, float(height - 1))
        area = polygon_area(xs, ys)
        if area <= 1e-6:
            continue

        x_min = float(np.min(xs))
        y_min = float(np.min(ys))
        x_max = float(np.max(xs))
        y_max = float(np.max(ys))
        w = max(0.0, x_max - x_min)
        h = max(0.0, y_max - y_min)
        if w <= 0.0 or h <= 0.0:
            continue

        poly = np.stack([xs, ys], axis=1).reshape(-1).tolist()
        anns.append({
            "class_id": cls_id,
            "segmentation": [poly],
            "bbox": [x_min, y_min, w, h],
            "area": area,
        })
    return anns


def decode_dets(model_output,
                origin_image,
                conf_thres: float,
                iou_thres: float,
                mask_thres: float,
                max_det: int,
                strides: Tuple[int, int, int]):
    origin = _prepare_origin_image(origin_image)
    orig_h, orig_w = origin.shape[:2]

    boxes, scores, cls_ids, coeff, proto = _decode_predictions(
        model_output, conf_thres, strides)
    keep = _nms(boxes, scores, cls_ids, iou_thres, max_det)
    if len(keep) == 0:
        return []

    boxes = boxes[keep]
    scores = scores[keep]
    cls_ids = cls_ids[keep]
    coeff = coeff[keep]

    masks_input = _make_masks(proto, coeff, boxes, mask_thres)
    boxes_ori = _scale_boxes_to_original(boxes, orig_h, orig_w)
    masks_ori = _scale_masks_to_original(masks_input, orig_h, orig_w)

    dets = []
    for i in range(len(boxes_ori)):
        dets.append({
            "bbox": boxes_ori[i].astype(np.float32),
            "score": float(scores[i]),
            "class_id": int(cls_ids[i]),
            "mask": masks_ori[i].astype(np.uint8),
        })
    return dets


def infer_one(sess: HBRuntime,
              image_path: Path,
              input_layout: str,
              conf_thres: float,
              iou_thres: float,
              mask_thres: float,
              max_det: int,
              strides: Tuple[int, int, int]):
    if input_layout is None or input_layout == "":
        # HBRuntime API differs across versions:
        # - newer: runtime.input_layouts
        # - older: runtime.sess.layout
        if hasattr(sess, "input_layouts") and sess.input_layouts:
            input_layout = sess.input_layouts[0]
        elif hasattr(sess, "sess") and hasattr(sess.sess, "layout") and sess.sess.layout:
            input_layout = sess.sess.layout[0]
        else:
            input_layout = "NCHW"

    input_shape = sess.sess.get_hw(layout=input_layout)
    input_names = sess.input_names
    output_names = sess.output_names

    origin_image, image_data = infer_image_preprocess(str(image_path), input_layout,
                                                      input_shape, sess.model_type)
    if isinstance(sess.sess, HB_ONNXRuntime):
        feed_data = {input_names[0]: image_data}
    else:
        image_data_processed = nv12_split_yuv(target_size=sess.sess.get_hw(),
                                              input_shapes=sess.input_shapes,
                                              input_data=image_data)
        feed_data = dict(zip(input_names, image_data_processed))
    output = sess.run(output_names, feed_data)

    origin = _prepare_origin_image(origin_image)
    dets = decode_dets(output, origin, conf_thres, iou_thres, mask_thres, max_det,
                       strides)
    return origin.shape[1], origin.shape[0], dets


def infer_one_pt(pt_net,
                 image_path: Path,
                 input_layout: str,
                 conf_thres: float,
                 iou_thres: float,
                 mask_thres: float,
                 max_det: int,
                 strides: Tuple[int, int, int]):
    # Keep exactly the same preprocess pipeline from preprocess.py for non-bc:
    # pad-resize + HWC2CHW + BGR2RGB + scale(1/255).
    if not input_layout:
        input_layout = "NCHW"
    input_shape = (640, 640)
    origin_image, image_data = infer_image_preprocess(str(image_path), input_layout,
                                                      input_shape, "onnx")

    try:
        import torch
    except Exception as exc:  # noqa: BLE001
        raise ImportError("torch is required for .pt evaluation") from exc

    x = np.asarray(image_data)
    if x.ndim == 3:
        x = np.expand_dims(x, axis=0)
    x = x.astype(np.float32, copy=False)
    x_t = torch.from_numpy(x)

    device = next(pt_net.parameters()).device
    x_t = x_t.to(device)

    with torch.no_grad():
        y = pt_net(x_t)

    # yolo11-seg .pt forward output is usually:
    #   ( [pred(1,52,8400), proto(1,32,160,160)], aux_dict )
    if isinstance(y, (list, tuple)):
        if len(y) > 0 and isinstance(y[0], (list, tuple)) and len(y[0]) >= 2:
            pred_t, proto_t = y[0][0], y[0][1]
        elif len(y) >= 2 and hasattr(y[0], "shape") and hasattr(y[1], "shape"):
            pred_t, proto_t = y[0], y[1]
        else:
            raise ValueError(f"Unsupported .pt output structure: {type(y)}")
    else:
        raise ValueError(f"Unsupported .pt output type: {type(y)}")

    output = [pred_t.detach().cpu().numpy(), proto_t.detach().cpu().numpy()]
    origin = _prepare_origin_image(origin_image)
    dets = decode_dets(output, origin, conf_thres, iou_thres, mask_thres, max_det,
                       strides)
    return origin.shape[1], origin.shape[0], dets


def coco_eval(coco_gt: COCO, predictions: list, iou_type: str):
    if len(predictions) == 0:
        logging.warning("No predictions for iou_type=%s, return all-zero metrics.",
                        iou_type)
        return [0.0] * 12
    coco_dt = coco_gt.loadRes(predictions)
    evaluator = COCOeval(coco_gt, coco_dt, iou_type)
    # Use standard COCO maxDets so AP@[.50:.95] is valid and comparable.
    evaluator.params.maxDets = [1, 10, 100]
    evaluator.evaluate()
    evaluator.accumulate()
    evaluator.summarize()
    return [float(x) for x in evaluator.stats]


def main():
    parser = argparse.ArgumentParser(
        description="Evaluate yolo11_yc *.bc/*.onnx/*.pt model with COCO-style AP.")
    parser.add_argument("--model", required=True, type=str, help="Model path.")
    parser.add_argument("--backend",
                        default="auto",
                        choices=["auto", "hb", "pt"],
                        help="Runtime backend: auto/hb/pt.")
    parser.add_argument("--image_dir", required=True, type=str, help="Val image dir.")
    parser.add_argument("--label_dir", required=True, type=str, help="Val label dir.")
    parser.add_argument("--input_layout",
                        default="",
                        type=str,
                        help="Input layout, default from model.")
    parser.add_argument("--max_images",
                        default=0,
                        type=int,
                        help="0 means all images.")
    parser.add_argument("--conf_thres", default=0.001, type=float)
    parser.add_argument("--iou_thres", default=0.7, type=float)
    parser.add_argument("--mask_thres", default=0.5, type=float)
    parser.add_argument("--max_det", default=300, type=int)
    parser.add_argument("--strides", default="16,32,64", type=str)
    parser.add_argument("--out_json", default="", type=str, help="Save metrics json.")
    parser.add_argument("--progress_every", default=20, type=int)
    args = parser.parse_args()

    logging.basicConfig(format="%(asctime)s %(levelname)s %(message)s",
                        level=logging.INFO)

    image_dir = Path(args.image_dir)
    label_dir = Path(args.label_dir)
    images = collect_images(image_dir)
    if args.max_images > 0:
        images = images[:args.max_images]
    if not images:
        raise FileNotFoundError(f"No images found in {image_dir}")

    strides = parse_strides(args.strides)
    model_path = str(args.model)
    model_suffix = Path(model_path).suffix.lower()
    use_pt = (args.backend == "pt") or (args.backend == "auto" and model_suffix == ".pt")

    sess = None
    pt_net = None
    if use_pt:
        try:
            import torch
            from ultralytics import YOLO
        except Exception as exc:  # noqa: BLE001
            raise ImportError("ultralytics+torch are required for .pt evaluation") from exc

        yolo = YOLO(model_path)
        pt_net = yolo.model
        pt_net.eval()
        pt_net.to(torch.device("cpu"))
        logging.info("Use PT backend on CPU for model: %s", model_path)
    else:
        sess = HBRuntime(model=model_path)
        logging.info("Use HB backend for model: %s", model_path)

    num_classes = max(16, len(DEFAULT_NAMES))
    categories = [{
        "id": i + 1,
        "name": DEFAULT_NAMES[i] if i < len(DEFAULT_NAMES) else f"class_{i}"
    } for i in range(num_classes)]

    coco_images = []
    coco_annotations = []
    dt_bbox = []
    dt_segm = []
    ann_id = 1

    for idx, img_path in enumerate(images, start=1):
        if use_pt:
            width, height, dets = infer_one_pt(pt_net, img_path, args.input_layout,
                                               args.conf_thres, args.iou_thres,
                                               args.mask_thres, args.max_det, strides)
        else:
            width, height, dets = infer_one(sess, img_path, args.input_layout,
                                            args.conf_thres, args.iou_thres,
                                            args.mask_thres, args.max_det, strides)
        image_id = idx
        coco_images.append({
            "id": image_id,
            "file_name": img_path.name,
            "width": int(width),
            "height": int(height),
        })

        label_path = label_dir / f"{img_path.stem}.txt"
        gt_objs = parse_yolo_seg_label(label_path, width, height)
        for g in gt_objs:
            cls_id = int(g["class_id"])
            if cls_id < 0:
                continue
            if cls_id >= num_classes:
                # Expand unseen class id safely.
                for i in range(num_classes, cls_id + 1):
                    categories.append({"id": i + 1, "name": f"class_{i}"})
                num_classes = cls_id + 1
            coco_annotations.append({
                "id": ann_id,
                "image_id": image_id,
                "category_id": cls_id + 1,
                "segmentation": g["segmentation"],
                "bbox": g["bbox"],
                "area": float(g["area"]),
                "iscrowd": 0,
            })
            ann_id += 1

        for d in dets:
            cls_id = int(d["class_id"])
            if cls_id < 0:
                continue
            if cls_id >= num_classes:
                for i in range(num_classes, cls_id + 1):
                    categories.append({"id": i + 1, "name": f"class_{i}"})
                num_classes = cls_id + 1

            x1, y1, x2, y2 = [float(v) for v in d["bbox"]]
            w = max(0.0, x2 - x1)
            h = max(0.0, y2 - y1)
            if w <= 0.0 or h <= 0.0:
                continue

            dt_bbox.append({
                "image_id": image_id,
                "category_id": cls_id + 1,
                "bbox": [x1, y1, w, h],
                "score": float(d["score"]),
            })

            m = (d["mask"] > 0).astype(np.uint8)
            if m.sum() == 0:
                continue
            rle = mask_utils.encode(np.asfortranarray(m))
            if isinstance(rle["counts"], bytes):
                rle["counts"] = rle["counts"].decode("ascii")
            dt_segm.append({
                "image_id": image_id,
                "category_id": cls_id + 1,
                "segmentation": rle,
                "score": float(d["score"]),
            })

        if args.progress_every > 0 and (idx % args.progress_every == 0):
            logging.info("processed %d/%d images, dt_bbox=%d dt_segm=%d gt_ann=%d",
                         idx, len(images), len(dt_bbox), len(dt_segm),
                         len(coco_annotations))

    coco_gt = COCO()
    coco_gt.dataset = {
        "images": coco_images,
        "annotations": coco_annotations,
        "categories": categories,
    }
    coco_gt.createIndex()

    logging.info("Start COCOeval bbox...")
    bbox_stats = coco_eval(coco_gt, dt_bbox, "bbox")
    logging.info("Start COCOeval segm...")
    segm_stats = coco_eval(coco_gt, dt_segm, "segm")

    result = {
        "model": str(args.model),
        "images": len(coco_images),
        "gt_annotations": len(coco_annotations),
        "dt_bbox": len(dt_bbox),
        "dt_segm": len(dt_segm),
        "bbox": {
            "map50_95": bbox_stats[0],
            "map50": bbox_stats[1],
            "map75": bbox_stats[2],
            "aps": bbox_stats[3],
            "apm": bbox_stats[4],
            "apl": bbox_stats[5],
        },
        "segm": {
            "map50_95": segm_stats[0],
            "map50": segm_stats[1],
            "map75": segm_stats[2],
            "aps": segm_stats[3],
            "apm": segm_stats[4],
            "apl": segm_stats[5],
        },
    }

    print("\n===== COCO MAP SUMMARY =====")
    print(json.dumps(result, ensure_ascii=False, indent=2))

    if args.out_json:
        out_path = Path(args.out_json)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(result, ensure_ascii=False, indent=2),
                            encoding="utf-8")
        logging.info("Saved metrics json: %s", out_path)


if __name__ == "__main__":
    main()
