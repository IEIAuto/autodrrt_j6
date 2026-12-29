#!/bin/bash

# 确保以 root 权限运行
if [ "$EUID" -ne 0 ]; then 
  echo "请使用 sudo 运行此脚本"
  exit
fi

echo "开始配置 Docker 系统服务..."

# 1. 创建必要的目录
mkdir -p /etc/sysconfig
mkdir -p /etc/docker
mkdir -p /usr/lib/systemd/system

# 2. 写入 docker.service 文件
echo "写入 /usr/lib/systemd/system/docker.service ..."
cat > /usr/lib/systemd/system/docker.service <<'EOF'
[Unit]
Description=Docker Application Container Engine
Documentation=https://docs.docker.com
After=network-online.target firewalld.service
Wants=network-online.target

[Service]
Type=notify
EnvironmentFile=-/etc/sysconfig/docker
EnvironmentFile=-/etc/sysconfig/docker-storage
EnvironmentFile=-/etc/sysconfig/docker-network
Environment=GOTRACEBACK=crash

ExecStart=/usr/bin/dockerd $OPTIONS \
                           $DOCKER_STORAGE_OPTIONS \
                           $DOCKER_NETWORK_OPTIONS \
                           $INSECURE_REGISTRY
ExecReload=/bin/kill -s HUP $MAINPID
LimitNOFILE=1048576
LimitNPROC=1048576
LimitCORE=infinity
Delegate=yes
KillMode=process

[Install]
WantedBy=multi-user.target
EOF

# 3. 写入 /etc/sysconfig/docker 配置文件
echo "写入 /etc/sysconfig/docker ..."
cat > /etc/sysconfig/docker <<'EOF'
# /etc/sysconfig/docker
OPTIONS='--live-restore'
DOCKER_CERT_PATH=/etc/docker
# INSECURE_REGISTRY='--insecure-registry'
EOF

# 4. 写入存储配置文件
echo "写入 /etc/sysconfig/docker-storage ..."
cat > /etc/sysconfig/docker-storage <<'EOF'
DOCKER_STORAGE_OPTIONS=
EOF

# 5. 写入网络配置文件
echo "写入 /etc/sysconfig/docker-network ..."
cat > /etc/sysconfig/docker-network <<'EOF'
DOCKER_NETWORK_OPTIONS=
EOF

# 6. 检查并修正 dockerd 二进制文件路径
DOCKERD_PATH=$(which dockerd)
if [ -z "$DOCKERD_PATH" ]; then
    echo "警告: 未找到 dockerd 二进制文件。请确保已安装 Docker 引擎。"
else
    echo "找到 dockerd 路径: $DOCKERD_PATH"
    sed -i "s|/usr/bin/dockerd|$DOCKERD_PATH|g" /usr/lib/systemd/system/docker.service
fi

# 7. 刷新配置并启动服务
echo "正在重新加载服务并启动 Docker..."
systemctl daemon-reload
systemctl enable docker
systemctl restart docker

# 8. 验证状态
if systemctl is-active --quiet docker; then
    echo "========================================"
    echo "🎉 Docker 服务启动成功！"
    docker version | grep -i 'arch'
    echo "========================================"
else
    echo "❌ Docker 启动失败，请检查日志: journalctl -u docker"
fi