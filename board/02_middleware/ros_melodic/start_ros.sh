#!/bin/bash
set -euo pipefail

CONTAINER_NAME="${CONTAINER_NAME:-melodic}"
ROS_SETUP="${ROS_SETUP:-/opt/ros/melodic/setup.bash}"
ROS_MASTER_URI="${ROS_MASTER_URI:-http://127.0.0.1:11311}"
ROS_IP="${ROS_IP:-127.0.0.1}"

if ! docker inspect -f '{{.State.Running}}' "${CONTAINER_NAME}" 2>/dev/null | grep -qx true; then
  echo "[ros] 容器未运行：${CONTAINER_NAME}" >&2
  echo "[ros] 请先执行：bash start.sh" >&2
  exit 1
fi

run_in_container() {
  docker exec -it "${CONTAINER_NAME}" bash -lc '
    source "$1"
    export ROS_MASTER_URI="$2"
    export ROS_IP="$3"
    shift 3
    exec "$@"
  ' bash "${ROS_SETUP}" "${ROS_MASTER_URI}" "${ROS_IP}" "$@"
}

case "${1:---shell}" in
  --shell)
    # 默认进入已加载 ROS 环境的容器 Shell。
    run_in_container bash -i
    ;;
  --check)
    # 检查容器能否连接 ROS Master。
    run_in_container bash -c '
      echo "ROS_MASTER_URI=${ROS_MASTER_URI}"
      rosversion -d
      rosnode list
      rostopic list
    '
    ;;
  --roscore)
    # 仅在宿主机尚未启动 roscore 时使用；--net=host 下不能重复启动。
    run_in_container roscore
    ;;
  *)
    echo "用法：$0 [--shell|--check|--roscore]" >&2
    exit 1
    ;;
esac