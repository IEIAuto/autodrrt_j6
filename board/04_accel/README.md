# Layer 4: J6 Performance Acceleration (`04_accel`)

This directory holds J6-specific performance acceleration configurations and integration scripts:

- **Zero-copy Communication**: Uses [`IEIAuto/autodrrt_comm`](https://github.com/IEIAuto/autodrrt_comm) (ARM64 consistent virtual address window, compatible with POSIX `mqueue`, Fast DDS, and Cyclone DDS).
- **CPU / Real-Time Scheduling**: Uses [`IEIAuto/autodrrt_sched`](https://github.com/IEIAuto/autodrrt_sched) (`custom_pointcloud_container`, `custom_planning_container`, `custom_control_container`) and real-time `SCHED_RR`/`SCHED_FIFO` CPU pinning configs.

> Precompiled ARM64 `install/` binaries (`libekf_localizer_lib.so`, `ndt_scan_matcher`, etc.) are not tracked in Git; build from source using the J6 cross-compile toolchain or directly on the J6 Debian board.
