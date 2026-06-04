#!/bin/bash
# 创建 SocketCAN 虚拟网卡 vcan0（需 root）
set -e
IFACE="${1:-vcan0}"

if ! lsmod | grep -q vcan; then
    sudo modprobe vcan
fi

if ip link show "$IFACE" &>/dev/null; then
    echo "接口 $IFACE 已存在"
else
    sudo ip link add dev "$IFACE" type vcan
fi

sudo ip link set "$IFACE" up
echo "已启动 $IFACE"
echo "调试: candump $IFACE"
echo "发送: cansend $IFACE 123#DEADBEEF"
