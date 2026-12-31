# AutoDRRT J6 平台支持（`autodrrt_j6`）

[English](README.md) | [简体中文](README.zh-CN.md)

面向 **AutoDRRT 4.0** 的地平线征程 6（J6E / J6M）平台适配仓库，包含板端五层软件栈（传感器驱动、中间件工具、系统服务、性能加速对接、BPU 模型运行时示例）以及 X86 开发与迁移工具链说明。

---

## 目录结构

严格对齐 AutoDRRT 4.0 五层架构（`board/` 用于 J6 Debian 域控板端，`x86/` 用于 X86 侧开发与迁移说明）：

```text
autodrrt_j6/
├── board/
│   ├── 01_drivers/               # 第 1 层：数据驱动层（ISX031/AR0233 GMSL 相机、CAN、CGI610 惯导、激光雷达同步）
│   ├── 02_middleware/            # 第 2 层：中间件层（J6 ROS Melodic 容器与接口工作空间；Cyber RT 位于 IEIAuto/autodrrt_middleware）
│   ├── 03_system/                # 第 3 层：系统功能层（开机初始化、环境配置、资源监控、网络测速、PTP/PPS 时间同步）
│   ├── 04_accel/                 # 第 4 层：性能加速层（对接 autodrrt_comm 与 autodrrt_sched 的集成说明）
│   └── 05_application/           # 第 5 层：应用开发层（YOLO11/YOLOv7 J6 BPU 运行时示例与 Autoware 辅助脚本）
└── x86/
    └── README.md                 # J6 X86 侧算法 API、交叉编译、模型量化与 CUDA 迁移工具链说明
```

---

## 快速开始

1. **系统初始化与环境检查（第 3 层）**
   ```bash
   cd board/03_system
   ./runtime/check_environment.sh
   sudo ./boot/init_once.sh
   ```
2. **启动板端传感器驱动（第 1 层）**
   - 相机：`board/01_drivers/camera/camera.sh`
   - 惯导（GNSS/IMU）：`board/01_drivers/gnss_imu/start_gnss_imu.sh`
   - 激光雷达：`board/01_drivers/lidar/start_lidar.sh`
   - CAN 接口：编译 `board/01_drivers/can/interface/`
3. **中间件（第 2 层）**
   - J6 ROS Melodic 桥接：`board/02_middleware/ros_melodic/start_ros.sh`
   - Cyber RT（`cyberrt_host`）：统一由 [`IEIAuto/autodrrt_middleware`](https://github.com/IEIAuto/autodrrt_middleware) 提供
4. **BPU 推理示例（第 5 层）**
   - 从 J6 BSP / OpenExplorer 发布包获取 `lib/`、`dsp/` 与 `model/*.hbm` 放入 `board/05_application/models/yolo11_j6_runtime/` 或 `yolov7_j6_runtime/`，然后运行 `run_yolo11.sh` / `run_yolov7.sh`。

---

## 外部依赖与预编译资产（不纳入 Git）

大体积二进制包、厂商 SDK、预编译库与模型权重均未存入 Git：

- **J6 X86 SDK 与迁移工具链**（算法 API、交叉编译、模型量化、CUDA 迁移）：详见 [`x86/README.md`](x86/README.md) 联系我们获取完整资料。
- **BPU 运行时库与 `.hbm` 模型权重**：从地平线 J6 BSP / OpenExplorer 发布包获取。
- **速腾激光雷达 SDK（`rslidar_msg`、`rslidar_sdk`）**：由主仓 [`AutoDRRT/repos/third_party.repos`](https://github.com/IEIAuto/AutoDRRT/blob/main/repos/third_party.repos) 管理。
- **板端 CAN / 相机动态库**（`libhbipcfhal.so`、`libalog.so`、OpenCV）：由 J6 Debian BSP / OpenExplorer sysroot 提供。

---

## 维护团队

由 `@IEIAuto/maintainers` 维护（见 [`.github/CODEOWNERS`](.github/CODEOWNERS)）。所有变更请通过功能分支与 Pull Request 提交。
