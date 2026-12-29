# AutoDRRT J6 Platform (`autodrrt_j6`)

Horizon Journey 6 (J6E / J6M) platform adaptation, sensor drivers, middleware tooling, system services, BPU runtime samples, and X86 development/quantization skills for **AutoDRRT 4.0**.

---

## Repository Layout

Aligned with the AutoDRRT 4.0 5-layer architecture (`board/` on J6 Debian domain controller + `x86/` on X86 development host):

```text
autodrrt_j6/
├── board/
│   ├── 01_drivers/               # Layer 1: Camera (ISX031/AR0233 GMSL), CAN, GNSS/IMU (CGI610), LiDAR sync
│   ├── 02_middleware/            # Layer 2: J6 ROS Melodic Docker/interface workspace (Cyber RT lives in IEIAuto/autodrrt_middleware)
│   ├── 03_system/                # Layer 3: Bootstrap init, env, resource monitor, network bench, PTP/PPS time sync
│   ├── 04_accel/                 # Layer 4: Performance acceleration integration notes (autodrrt_comm & autodrrt_sched)
│   └── 05_application/           # Layer 5: J6 BPU model runtime demos (YOLO11/YOLOv7) & Autoware helper scripts
└── x86/
    ├── cross_compile/            # Horizon J6 OpenExplorer cross-compilation environment script & setup guide
    └── skill/                    # Agent skills for J6 BPU quantization (horizon-j6-ptq-agent) & UCP migration (horizon-j6-ucp-agent)
```

---

## External Dependencies & Prebuilt Assets (Not Stored in Git)

Large binary archives, vendor SDKs, compiled libraries, and model weights are intentionally excluded from Git:

- **Horizon OpenExplorer SDK & Docker image** (`v3.0.31`): See [`x86/cross_compile/README.md`](x86/cross_compile/README.md).
- **BPU runtime libraries & `.hbm` model weights** (`yolo11_j6_runtime`, `yolov7_j6_runtime`): Obtain from the J6 BSP / OpenExplorer release and place `lib/`, `dsp/`, and `model/*.hbm` into the respective sample directories before running `run_yolo11.sh` / `run_yolov7.sh`.
- **RoboSense LiDAR SDK (`rslidar_msg`, `rslidar_sdk`)**: Managed via the meta-repository [`AutoDRRT/repos/third_party.repos`](https://github.com/IEIAuto/AutoDRRT/blob/main/repos/third_party.repos).
- **Vendor CAN / Camera shared libraries** (`libhbipcfhal.so`, `libalog.so`, OpenCV): Provided by the J6 Debian BSP / OpenExplorer sysroot.

---

## Maintainer Team

Owned by `@IEIAuto/maintainers` (see `.github/CODEOWNERS`). All changes must be submitted via feature branches and Pull Requests.
