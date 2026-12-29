#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

BASE_DIR="${SCRIPT_DIR}"
DATA_DIR="${BASE_DIR}/docker-data"
BIN_SOURCE="${BASE_DIR}/docker"
DAEMON_JSON_SOURCE="${BASE_DIR}/daemon.json"
IMAGE_ARCHIVE="${BASE_DIR}/melodic.tar"

# 以下为系统路径，必须使用绝对路径。
BIN_TARGET="/usr/bin"
DOCKER_CONFIG_DIR="/etc/docker"
SYSTEMD_SERVICE="/usr/lib/systemd/system/docker.service"

# 可由外部环境覆盖。
HOST_USERDATA="${HOST_USERDATA:-/userdata}"
HOST_WORKDIR="${HOST_WORKDIR:-${HOST_USERDATA}/nvme}"
CONTAINER_NAME="${CONTAINER_NAME:-melodic}"
IMAGE_NAME="${IMAGE_NAME:-melodic:v1.0}"

if [ "$(id -u)" -ne 0 ]; then
  echo "[docker] 请使用 root 或 sudo 执行。" >&2
  exit 1
fi

if [ ! -d "${BIN_SOURCE}" ]; then
  echo "[docker] 缺少 Docker 二进制目录：${BIN_SOURCE}" >&2
  exit 1
fi

if [ ! -f "${DAEMON_JSON_SOURCE}" ]; then
  echo "[docker] 缺少 daemon.json：${DAEMON_JSON_SOURCE}" >&2
  exit 1
fi

echo "[docker] 安装 Docker 二进制文件"
cp -pf "${BIN_SOURCE}"/* "${BIN_TARGET}/"
chmod 755 "${BIN_TARGET}/docker" "${BIN_TARGET}/dockerd" 2>/dev/null || true

mkdir -p /etc/sysconfig "${DOCKER_CONFIG_DIR}" "$(dirname "${SYSTEMD_SERVICE}")"

cat > "${SYSTEMD_SERVICE}" <<EOF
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
ExecStart=${BIN_TARGET}/dockerd \$OPTIONS \\
  \$DOCKER_STORAGE_OPTIONS \\
  \$DOCKER_NETWORK_OPTIONS \\
  \$INSECURE_REGISTRY
ExecReload=/bin/kill -s HUP \$MAINPID
LimitNOFILE=1048576
LimitNPROC=1048576
LimitCORE=infinity
Delegate=yes
KillMode=process

[Install]
WantedBy=multi-user.target
EOF

cp -f "${DAEMON_JSON_SOURCE}" "${DOCKER_CONFIG_DIR}/daemon.json"

cat > /etc/sysconfig/docker <<'EOF'
OPTIONS='--live-restore'
DOCKER_CERT_PATH=/etc/docker
EOF

touch /etc/sysconfig/docker-storage /etc/sysconfig/docker-network

if ! getent group docker >/dev/null; then
  groupadd docker
fi

mkdir -p "${DATA_DIR}"
chmod -R u+rwX,g+rwX "${DATA_DIR}"

systemctl daemon-reload
systemctl enable docker
systemctl restart docker

if ! systemctl is-active --quiet docker; then
  echo "[docker] Docker 启动失败：" >&2
  journalctl -u docker --no-pager -n 100 >&2
  exit 1
fi

echo "[docker] Docker 已启动，数据根目录：$(docker info -f '{{.DockerRootDir}}')"

if ! docker image inspect "${IMAGE_NAME}" >/dev/null 2>&1; then
  if [ ! -f "${IMAGE_ARCHIVE}" ]; then
    echo "[docker] 缺少镜像且未找到镜像包：${IMAGE_ARCHIVE}" >&2
    exit 1
  fi
  echo "[docker] 导入镜像：${IMAGE_ARCHIVE}"
  docker load -i "${IMAGE_ARCHIVE}"
fi

docker rm -f "${CONTAINER_NAME}" >/dev/null 2>&1 || true

DOCKER_ARGS=(
  run -d -it
  --net=host
  --privileged
  -e "DISPLAY=${DISPLAY:-}"
  -v "${HOST_USERDATA}:${HOST_USERDATA}"
  -v /dev:/dev
  -v /dev/shm:/dev/shm
  -w "${HOST_WORKDIR}"
  --name "${CONTAINER_NAME}"
)

[ -d /tmp/.X11-unix ] && DOCKER_ARGS+=(-v /tmp/.X11-unix:/tmp/.X11-unix)
[ -e /tmp/argus_socket ] && DOCKER_ARGS+=(-v /tmp/argus_socket:/tmp/argus_socket)

docker "${DOCKER_ARGS[@]}" "${IMAGE_NAME}"

echo "[docker] 完成。进入容器：docker exec -it ${CONTAINER_NAME} bash"