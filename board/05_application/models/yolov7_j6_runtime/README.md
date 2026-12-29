# YOLOv7 J6 Runtime Package

This package contains the AArch64 application binary, application-side shared
libraries, YOLOv7 NV12 HBM model, a sample image, the original sample runner,
and the C++ source used to build the binary.

## Run on J6

Copy and extract the archive on the J6 board, then run:

```sh
cd yolov7_j6_runtime
chmod +x run_yolov7.sh script/run_yolov7.sh
chmod +x dsp/vdsp_image_launch.sh

# Deploy and start the matching DSP image once after copying the package,
# or whenever /sys/class/remoteproc/remoteproc1/state is offline.
./dsp/vdsp_image_launch.sh
./run_yolov7.sh
```

The default result is `yolov7_result.jpg` with detection boxes and labels.

## Common commands

```sh
# Use a custom JPEG/PNG image.
YOLOV7_IMAGE_FILE=/userdata/input.jpg \
YOLOV7_OUTPUT_IMAGE=/userdata/result.jpg \
./run_yolov7.sh

# Save JSON predictions and normalized YOLO labels.
YOLOV7_OUTPUT_JSON=pred.json YOLOV7_SAVE_LABELS=true ./run_yolov7.sh

# Run the three packaged sample images once. The first five inferences warm up
# the model and are excluded from the directory-mode latency summary.
YOLOV7_IMAGE_DIR=./data YOLOV7_OUTPUT_DIR=./results \
  YOLOV7_WARMUP_COUNT=5 YOLOV7_LOOP_COUNT=1 ./run_yolov7.sh

# Use raw NV12 input through the original sample script.
YOLOV7_YUV_FILE=/userdata/frame.nv12 YOLOV7_YUV_WIDTH=1920 YOLOV7_YUV_HEIGHT=1080 \
  script/run_yolov7.sh
```

## Board prerequisites

The board image must provide the matching J6 UCP/BPU runtime and BSP libraries
(for example `libbpu.so.2`, `libhbmem.so.1`, VP/multimedia libraries). This
package deliberately does not replace system-side driver/BSP libraries.

`dsp/vdsp_image_launch.sh` is the official OE 3.0.31 DSP deployment launcher.
It stops any running VDSP core, loads the bundled `dsp/vdsp0` firmware, and
starts the VDSP core. Use only on a board compatible with this OE release.
