# Modbus RTU/TCP 与 CAN 总线使用说明

## 第三步：Modbus + RS485 串口

### 模块说明

| 文件 | 作用 |
|------|------|
| `ModbusCrc` | CRC16 校验 |
| `ModbusMaster` | RTU 主站组帧：0x01/0x03/0x06/0x10 |
| `ModbusTcpCodec` | MBAP 编解码 |
| `ModbusBridge` | **TCP ↔ RTU** 透明转发 |
| `ModbusParser` | 从机应答解析入库 |
| `SerialPort` | 串口 + RS485 turnaround 延时 |

### 配置 `conf/gateway.ini`

```ini
[serial]
dev_path = /dev/ttyUSB0
baud_rate = 9600
parity = E
rs485_turnaround_us = 2000

[modbus]
tcp_rtu_bridge_enable = true
poll_enable = true
poll_slave_id = 1
poll_start_addr = 0
poll_quantity = 4

[tcp_server]
enable = true
port = 8888
```

### 调试步骤

1. Linux 连接 USB-RS485，`chmod 666 /dev/ttyUSB0`
2. 用 **Modbus Slave / diagslave** 仿真 RTU 从机接在 RS485 上
3. 编译运行：`make && ./bin/data_gateway -c conf/gateway.ini`
4. PC 上用 **Modbus Poll** 选 **Modbus TCP**，连网关 `IP:8888`，读写寄存器
5. 网关将 TCP 帧转 RTU 发到串口，从机应答再封装为 TCP 返回

### 主站轮询

`poll_enable=true` 时，网关按间隔发送 **功能码 0x03** 读保持寄存器，结果解析后写入 SQLite。

---

## 第四步：CAN / CANFD（SocketCAN）

### 创建虚拟 can0

```bash
chmod +x scripts/setup_vcan.sh
sudo ./scripts/setup_vcan.sh vcan0
```

真机 CAN 适配器示例：

```bash
sudo ip link set can0 type can bitrate 500000
sudo ip link set can0 up
```

### 配置

```ini
[can]
enable = true
interface = can0
canfd_enable = false
forward_to_tcp = true

[tcp_client]
enable = true
server_ip = <云端IP>
server_port = 9999
```

### can-utils 调试

```bash
candump can0
cansend can0 123#DEADBEEF
cansend can0 123##1DEADBEEF   # CANFD 需接口支持
```

### 数据流

`CanBus` 收帧 → `CanParser` 入库 → 可选 ASCII 行转发到 TCP 客户端。

---

## 编译

仅 **Linux** 下可完整使用 SocketCAN / epoll / termios。

```bash
make clean && make
```
