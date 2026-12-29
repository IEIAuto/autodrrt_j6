### 05_yolov7

Build output:

- binary: `.../runtime/script/aarch64/bin/run_yolov7`
- script: `.../runtime/script/05_yolov7/run_yolov7.sh`
- sample images: `.../runtime/data/yolov7_val`
- sample labels: `.../runtime/data/yolov7_val_labels`

2. Run on J6

Single image:

```bash
cd /path/to/runtime/script/05_yolov7

YOLOV7_OUTPUT_IMAGE=./yolov7_result.jpg \
sh run_yolov7.sh
```

The default single-image input is
`../../data/yolov7_val/tl#&1_hangzhouwan_normal_traffic_lamp_1001_0.jpg`.

Single image + label/json export:

```bash
YOLOV7_MODEL_FILE=../../model/yolov7/yolov7_640x640_nv12.hbm \
YOLOV7_IMAGE_FILE=../../data/yolov7_val/tl#&1_hangzhouwan_normal_traffic_lamp_1001_0.jpg \
YOLOV7_OUTPUT_IMAGE=./yolov7_result.jpg \
YOLOV7_SAVE_LABELS=true \
YOLOV7_LABEL_OUTPUT_DIR=./labels \
YOLOV7_OUTPUT_JSON=./yolov7_pred.json \
sh run_yolov7.sh
```

Single raw NV12 frame with VP RoiResize preprocessing:

```bash
YOLOV7_MODEL_FILE=../../model/yolov7/yolov7_640x640_nv12.hbm \
YOLOV7_YUV_FILE=./frame_1920x1080.nv12 \
YOLOV7_YUV_WIDTH=1920 \
YOLOV7_YUV_HEIGHT=1080 \
YOLOV7_OUTPUT_IMAGE=./yolov7_nv12_result.jpg \
sh run_yolov7.sh
```

Directory loop inference:

```bash
YOLOV7_MODEL_FILE=../../model/yolov7/yolov7_640x640_nv12.hbm \
YOLOV7_IMAGE_DIR=../../data/yolov7_val \
YOLOV7_OUTPUT_DIR=./results \
YOLOV7_SAVE_LABELS=true \
YOLOV7_LABEL_OUTPUT_DIR=./labels \
YOLOV7_OUTPUT_JSON=./yolov7_pred.json \
YOLOV7_LOOP_COUNT=0 \
YOLOV7_LOG_EVERY=50 \
sh run_yolov7.sh
```

`YOLOV7_LOOP_COUNT`:

- `>0`: run that many rounds on input images
- `<=0`: infinite loop (stop by `Ctrl+C`)

Common env vars:

- `YOLOV7_MODEL_FILE`: model `.hbm` path
- `YOLOV7_YUV_FILE`: optional single-frame raw NV12 file path; when set, VP RoiResize preprocessing is used directly on NV12 input
- `YOLOV7_YUV_WIDTH`: raw NV12 width, required with `YOLOV7_YUV_FILE`
- `YOLOV7_YUV_HEIGHT`: raw NV12 height, required with `YOLOV7_YUV_FILE`
- `YOLOV7_IMAGE_FILE`: single image path
- `YOLOV7_IMAGE_DIR`: image directory path (when set, directory mode is used)
- `YOLOV7_OUTPUT_IMAGE`: output image for single-image mode
- `YOLOV7_OUTPUT_DIR`: output directory for directory/loop mode
- `YOLOV7_OUTPUT_JSON`: optional prediction json path
- `YOLOV7_SAVE_LABELS`: save YOLO detection labels (`true/false`, default `false`)
- `YOLOV7_LABEL_OUTPUT_DIR`: output directory for label `.txt` (default `./labels`)
- `YOLOV7_CLASS_NAMES`: optional class names file
- `YOLOV7_SCORE_THRESHOLD`: score threshold (default `0.20`)
- `YOLOV7_NMS_THRESHOLD`: NMS IoU threshold (default `0.50`)
- `YOLOV7_MAX_DETECTIONS`: max detections (default `300`)
- `YOLOV7_LOOP_COUNT`: loop rounds (default `1`, `<=0` means infinite)
- `YOLOV7_LOOP_SLEEP_MS`: sleep between rounds (default `0`)
- `YOLOV7_WARMUP_COUNT`: warmup runs (default `0`)
- `YOLOV7_LOG_EVERY`: summary print interval (default `20`)
- `YOLOV7_SAVE_VIS`: save visualization (`true/false`, default `true`)
- `YOLOV7_DRAW_BBOX`: draw bbox (`true/false`, default `true`)
- `YOLOV7_DRAW_LABEL`: draw label (`true/false`, default `true`)

Label output note:

- Label file name is `<image_stem>.txt`, for example `labels/demo.txt`.
- Label line format is `class_id cx cy w h score`, where box coordinates are
  normalized to the original image size.

JSON output note:

- JSON records contain `image_path`, `image_name`, `bbox` (`x1,y1,x2,y2` in
  original image pixels), `score`, and `class_id`.
