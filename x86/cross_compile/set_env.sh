#!/bin/bash

# ================== 基础目录配置 ==================
BASE_DIR="/map/"
PYTHON_DIR="${BASE_DIR}/Python-3.10.12/install"

# ================== 检查 Python 版本 ==================
python_version=$(python3 --version | awk '{print $2}')

if [ "$python_version" != "3.10.12" ]; then
    echo "Python 版本不是 3.10.12，正在修改..."

    # 清理旧链接
    rm -f /usr/bin/python3
    rm -f /usr/bin/python
    rm -f /usr/lib/libpython3.10.so.1.0

    # 重新建立软链接
    ln -s "${PYTHON_DIR}/bin/python3" /usr/bin/python
    ln -s "${PYTHON_DIR}/bin/python3" /usr/bin/python3
    ln -s "${PYTHON_DIR}/lib/libpython3.10.so.1.0" /usr/lib/libpython3.10.so.1.0
else
    echo "Python 版本: $(python --version)"
    echo "Python3 版本: $(python3 --version)"
fi

# ================== LD_LIBRARY_PATH ==================
export LD_LIBRARY_PATH="${BASE_DIR}/usr/lib:${LD_LIBRARY_PATH}"
export LD_LIBRARY_PATH="${BASE_DIR}/deps:${LD_LIBRARY_PATH}"
export LD_LIBRARY_PATH="${BASE_DIR}/usr/lib/aarch64-linux-gnu:${LD_LIBRARY_PATH}"
