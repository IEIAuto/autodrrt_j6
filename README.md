# AutoDRRT J6 Platform (`autodrrt_j6`)

[English](README.md) | [简体中文](README.zh-CN.md)

Horizon Journey 6 (J6E / J6M) platform adaptation, sensor drivers, middleware tooling, system services, BPU runtime samples, and X86 toolchain overview for **AutoDRRT 4.0**.

---

## Repository Layout

Aligned with the AutoDRRT 4.0 5-layer architecture (`board/` on J6 Debian domain controller + `x86/` toolchain overview):

```text
autodrrt_j6/
├── board/
│   ├── 01_drivers/               # Layer 1: Camera (ISX031/AR0233 GMSL), CAN, GNSS/IMU (CGI610), LiDAR sync
│   ├── 02_middleware/            # Layer 2: J6 ROS Melodic Docker/interface workspace (Cyber RT lives in IEIAuto/autodrrt_middleware)
│   ├── 03_system/                # Layer 3: Bootstrap init, env, resource monitor, network bench, PTP/PPS time sync
│   ├── 04_accel/                 # Layer 4: Performance acceleration integration notes (autodrrt_comm & autodrrt_sched)
│   └── 05_application/           # Layer 5: J6 BPU model runtime demos (YOLO11/YOLOv7) & Autoware helper scripts
└── x86/
    └── README.md                 # J6 X86 SDK, cross-compile, quantization & CUDA migration toolchain overview
```

---

## Quick Start

1. **System Bootstrap & Time Sync (Layer 3)**
   ```bash
   cd board/03_system
   ./runtime/check_environment.sh
   sudo ./boot/init_once.sh
   ```
2. **Sensor Drivers (Layer 1)**
   - Camera: `board/01_drivers/camera/camera.sh`
   - GNSS / IMU: `board/01_drivers/gnss_imu/start_gnss_imu.sh`
   - LiDAR: `board/01_drivers/lidar/start_lidar.sh`
   - CAN interface: Build `board/01_drivers/can/interface/`
3. **Middleware (Layer 2)**
   - J6 ROS Melodic bridge: `board/02_middleware/ros_melodic/start_ros.sh`
   - Cyber RT (`cyberrt_host`): Maintained in [`IEIAuto/autodrrt_middleware`](https://github.com/IEIAuto/autodrrt_middleware)
4. **BPU Runtime Demos (Layer 5)**
   - Place the J6 BSP / OpenExplorer `lib/`, `dsp/`, and `model/*.hbm` assets into `board/05_application/models/yolo11_j6_runtime/` or `yolov7_j6_runtime/`, then run `run_yolo11.sh` / `run_yolov7.sh`.

---

## External Dependencies & Prebuilt Assets (Not Stored in Git)

Large binary archives, vendor SDKs, compiled libraries, and model weights are intentionally excluded from Git:

- **J6 X86 SDK & Toolchain** (algorithm APIs, cross-compilation, quantization, CUDA migration): See [`x86/README.md`](x86/README.md) to contact us for full access.
- **BPU runtime libraries & `.hbm` model weights** (`yolo11_j6_runtime`, `yolov7_j6_runtime`): Obtain from the J6 BSP / OpenExplorer release.
- **RoboSense LiDAR SDK (`rslidar_msg`, `rslidar_sdk`)**: Managed via [`AutoDRRT/repos/third_party.repos`](https://github.com/IEIAuto/AutoDRRT/blob/main/repos/third_party.repos).
- **Vendor CAN / Camera shared libraries** (`libhbipcfhal.so`, `libalog.so`, OpenCV): Provided by the J6 Debian BSP / OpenExplorer sysroot.

---

## Maintainer Team

Owned by `@IEIAuto/maintainers` (see [`.github/CODEOWNERS`](.github/CODEOWNERS)). All changes must be submitted via feature branches and Pull Requests.
