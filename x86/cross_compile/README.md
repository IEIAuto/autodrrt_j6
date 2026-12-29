# J6 X86 Cross-Compilation Setup

`set_env.sh` configures the cross-compilation environment variables on an X86 host targeting Horizon Journey 6 (ARM64).

## Required Vendor Packages (Obtain Separately from Horizon)

Due to licensing and archive size (~6 GB), Horizon OpenExplorer binaries are not stored in this repository. Prepare the following packages from Horizon's official release channel before running cross-compilation:

1. `docker_open_explorer_ubuntu_22_j6_cpu_v3.0.31.tar.gz` (OpenExplorer Docker image)
2. `horizon_j6_open_explorer_v3.0.31-py310_*.tar.gz` (OpenExplorer toolkit & BPU runtime libraries)
3. Target J6 cross-compile sysroot / toolchain archive
4. `horizon_j6_open_explorer_v3.0.31_doc.zip` (Official OpenExplorer documentation)
