# YOLO11 J6M VP Runtime Package

This is an AArch64 Linux package for J6M and OE 3.0.31.  Its input path uses
the UCP VP `hbVPRoiResize` operator on DSP core 0 for NV12 resize/letterbox;
the BPU runs `yolo11_640x640_nv12.hbm` afterwards.

```sh
tar -xzf yolo11_j6m_vp_runtime.tar.gz
cd yolo11_j6m_vp_runtime
chmod +x run_yolo11.sh dsp/vdsp_image_launch.sh
./dsp/vdsp_image_launch.sh
./run_yolo11.sh
```

Use a custom input or export segmentation labels:

```sh
YOLO11_IMAGE_FILE=/userdata/input.jpg YOLO11_OUTPUT_IMAGE=/userdata/result.jpg ./run_yolo11.sh
YOLO11_SAVE_LABELS=true YOLO11_LABEL_OUTPUT_DIR=./labels ./run_yolo11.sh
```

The J6M board image must provide matching OE 3.0.31 UCP/BPU/VP system runtime
and DSP firmware support.  This package includes user-space libraries and DSP
firmware but does not replace BSP drivers.
