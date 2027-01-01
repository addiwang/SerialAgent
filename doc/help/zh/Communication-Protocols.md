# 通信协议

你的 Arduino 以 115200 波特率打印 `Serial.println(temperature)`。在**设置面板**（Setup Panel）中，从**连接**（Connection）下拉菜单选择 **UART/COM**，选中串口，将**波特率**（Baud Rate）设为你 `Serial.begin()` 调用中的数值，然后点击**连接**（Connect）。默认波特率是 9600，因此使用 115200 的固件在你修改之前只会显示乱码。如果你的设备使用其他通信方式，这里列出的其他协议中就有适合你的那一个。逐步点击操作说明见[协议设置指南](Protocol-Setup-Guides.md)，第一个仪表盘的搭建见[快速上手](Getting-Started.md)。

## 选择合适的协议

| 场景 | 连接下拉菜单项 | 可用性 | 驱动页面 |
|---|---|---|---|
| 通过 USB 线连接的微控制器 | UART/COM | 开源内置 | [驱动：UART](Drivers-UART.md) |
| 位于同一 WiFi 或以太网网络中的设备（TCP、UDP、WebSocket、HTTP） | Network | 开源内置 | [驱动：网络](Drivers-Network.md) |
| 附近的电池供电无线传感器 | Bluetooth LE | 开源内置 | [驱动：Bluetooth LE](Drivers-Bluetooth-LE.md) |
| 向 MQTT 代理发布消息的设备 | MQTT Subscriber | （扩展功能） | [MQTT Subscriber](Drivers-MQTT.md) |
| 带 Modbus 寄存器的工业设备（RTU 或 TCP） | Modbus | （扩展功能） | [驱动：Modbus](Drivers-Modbus.md) |
| 汽车 CAN 总线或 OBD-II 接口 | CAN Bus | （扩展功能） | [驱动：CAN Bus](Drivers-CAN-Bus.md) |
| 带 OPC UA 服务器的 PLC 或 SCADA 服务器 | OPC UA | （扩展功能） | [驱动：OPC UA](Drivers-OPC-UA.md) |
| 不带 OPC UA 的西门子 S7 控制器（S7comm） | Siemens S7 | （扩展功能） | [驱动：S7](Drivers-S7.md) |
| Allen-Bradley 或 Omron 控制器 | EtherNet/IP | （扩展功能） | [驱动：EtherNet/IP](Drivers-EtherNet-IP.md) |
| 变电站、RTU 或电力 SCADA 网关 | IEC 60870-5-104 | （扩展功能） | [驱动：IEC 104](Drivers-IEC-104.md) |
| 分析音频信号或振动（音频输入） | Audio | （扩展功能） | [驱动：音频](Drivers-Audio.md) |
| 带批量或等时端点的自定义 USB 设备（Raw USB） | USB Device | （扩展功能） | [驱动：USB](Drivers-USB.md) |
| 游戏手柄、操纵杆或 HID 类传感器 | HID Device | （扩展功能） | [驱动：HID](Drivers-HID.md) |
| 向标准输出或管道写入数据的脚本或仿真器（Process I/O） | Process | （扩展功能） | [驱动：Process I/O](Drivers-Process-IO.md) |

SerialAgent 共有 14 个驱动。不带 `BUILD_COMMERCIAL` 的源码构建默认包含 UART/COM、Network 和 Bluetooth LE，其余驱动属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。要选择协议，请使用**设置面板**中的**连接**下拉菜单；所选协议的选项会显示在其下方。功能可用性说明列出了各功能的归属。

## 开源内置协议

### Serial/UART

运行 `Serial.begin(115200); Serial.println(temperature);` 的 Arduino 本身就在使用 UART。在**连接**下拉菜单中选择 **UART/COM**，选中串口，设为 115200 并连接。USB 转串口适配器（CH340、FTDI、CP210x、PL2303）、原生硬件 UART 以及 RS-232/RS-485 收发器都使用同一个驱动。完整参考：[驱动：UART](Drivers-UART.md)。通常唯一需要修改的参数就是波特率，其余保持默认值即可。

| 参数 | 说明 |
|----------------|-------------|
| 波特率（Baud Rate） | 必须等于固件中 `Serial.begin()` 的值。默认：9600。常见值：9600、115200、921600。 |
| 数据位（Data bits） | 5、6、7 或 8。默认：8。 |
| 校验位（Parity） | 无（None）、偶校验（Even）、奇校验（Odd）、Space 或 Mark。默认：无。 |
| 停止位（Stop bits） | 1、1.5 或 2。默认：1。 |
| 流控制（Flow control） | 无、RTS/CTS（硬件）或 XON/XOFF（软件）。除非设备需要，否则使用“无”。 |
| 发送 DTR 信号（Send DTR Signal） | 默认开启。Uno 等 Arduino 开发板会在 DTR 线拉高时重启，因此每次连接都重启的开发板正是在响应这一信号。关闭 DTR 可在不触发复位的情况下连接。 |
| 自动重连（Auto Reconnect） | 默认关闭。开启后，设备拔出再插回时 SerialAgent 会自动重新连接。 |

- **Linux：** 无需 root 读取 `/dev/ttyUSBx` 和 `/dev/ttyACMx` 取决于用户组归属；参见[串口权限](Linux-Installation.md)。
- **Windows 和 macOS：** 如果串口不出现，请安装适配器厂商的驱动程序（CH340、PL2303、CP210x 和 FTDI 各有对应驱动）。

### Network（TCP、UDP、WebSocket、HTTP）

网络驱动通过 TCP 或 UDP 套接字、WebSocket 或 SerialAgent 轮询的 HTTP 端点连接设备。这四种都是客户端连接，SerialAgent 不会监听传入的 TCP 连接。在**连接**下拉菜单中选择 **Network**（开源内置）。如果你的 ESP32 或 ESP8266 程序打开了 `WiFiServer`，请选择 TCP，它会按顺序送达每一个字节。UDP 更快，但可能丢包或乱序，适用于组播或低延迟数据报场景。完整参考：[驱动：网络](Drivers-Network.md)。

| 参数 | 说明 |
|-----------------|-------------|
| 套接字类型（Socket type） | TCP、UDP、WebSocket 或 HTTP。 |
| 远程地址（Remote address） | 设备的 IP 地址或主机名。 |
| TCP 端口（TCP port） | TCP 连接的远程端口。默认：23（占位值；请使用固件中的端口）。 |
| UDP 远程端口（UDP remote port） | 设备监听或发送所用的端口。默认：53（占位值）。 |
| UDP 本地端口（UDP local port） | SerialAgent 绑定用于接收的本地端口。默认：0，表示由操作系统随机选择端口，这样外部数据将无法送达；请将其设为设备发送目标的端口。 |
| UDP 组播（UDP multicast） | 加入由远程地址指定的组播组。 |

WebSocket 和 HTTP 各自有独立的 URL 字段，HTTP 还有轮询间隔设置（默认 1000 ms）；参见[驱动：网络](Drivers-Network.md)。

连接失败时，请检查防火墙是否放行 SerialAgent。macOS 可能会在首次网络连接时显示系统权限对话框，请点击允许。

### Bluetooth Low Energy（低功耗蓝牙）

正在广播传感器数据的 BLE 模块（如 HM-10、nRF52 或 ESP32 BLE）会出现在**连接**下拉菜单的 **Bluetooth LE** 项下（开源内置）。先选择设备，再选择发送通知（notification）的特征值。驱动会查找正在广播的设备，并列出它们的 GATT 服务和特征值（GATT 是 BLE 的数据配置规范）。随后通知数据会流式进入数据流水线。完整参考：[驱动：Bluetooth LE](Drivers-Bluetooth-LE.md)。

| 参数 | 说明 |
|----------------|-------------|
| 设备（Device） | 从发现的设备列表中选择。选择 Bluetooth LE 时会开始扫描。列表由所有使用 BLE 的数据源共享。 |
| 服务（Service） | 承载你数据的 GATT 服务（当设备暴露多个服务时选择）。 |
| 特征值（Characteristic） | 发送你的遥测数据的通知（notification）或指示（indication）特征值。 |

- **Windows：** Windows 10 1803 或更高版本，以及蓝牙 4.0+ 适配器。
- **macOS：** macOS 14 或更高版本。首次扫描会弹出蓝牙权限提示，请点击允许。
- **Linux：** BlueZ 5.44 或更高版本，以及蓝牙 4.0+ 适配器。如果找不到设备，请将自己加入 `bluetooth` 用户组，并检查 `bluetoothd` 是否正在运行。
- **所有平台：** 设备必须正在广播，且未连接到其他主机。

## 扩展协议

以下驱动属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。下方保留其完整技术配置说明，供相关功能可用时参考；各功能的当前可用性见功能可用性说明。

### MQTT

MQTT 驱动（扩展功能；下拉菜单项 **MQTT Subscriber**）订阅一个代理（broker），并将收到的消息送入数据流水线。订阅端是按数据源配置的传输总线类型。发布端用于将帧转发给代理，它是项目级的导出配置，需要单独设置。

| 参数 | 说明 |
|----------------------|-------------|
| 主机名（Hostname） | 代理地址。默认：`127.0.0.1`。 |
| 端口（Port） | 代理端口。默认：1883。TLS 代理通常使用 8883，请自行设置。 |
| 客户端 ID（Client ID） | 随机 16 字符小写字符串；按钮可重新生成一个。 |
| 用户名 / 密码 | 代理身份验证凭据。 |
| MQTT 版本（MQTT version） | 3.1、3.1.1 或 5.0。默认：5.0。 |
| 主题过滤器（Topic filter） | 订阅端监听的主题。支持通配符 `+`（单层）和 `#`（所有剩余层级）。发布端使用按项目配置的独立主题前缀；见 [MQTT 发布](MQTT-Publisher.md)。 |
| TLS/SSL | 默认关闭。开启后可配置：协议版本、对端验证模式、验证深度和 CA 证书。 |
| 保活（Keep alive） | PING 数据包之间的间隔秒数。默认：60。自动保活默认开启。 |

订阅使用 QoS 0，且不暴露遗嘱消息（Last Will）设置。TLS 连接需要有效的 CA 证书，可来自系统证书库或自定义证书包。

[MQTT 主题与语义](MQTT-Topics.md)解释了相关术语。入站方向见 [MQTT 订阅](Drivers-MQTT.md)，出站方向见 [MQTT 发布](MQTT-Publisher.md)。

### Modbus

Modbus 驱动（扩展功能；下拉菜单项 **Modbus**）通过 Modbus RTU（RS-485 串行）或 Modbus TCP 从 PLC、电力仪表及其他工业设备读取寄存器。你的设备必须附带书面的寄存器映射表（register map）。完整参考：[驱动：Modbus](Drivers-Modbus.md)。

| 参数 | 说明 |
|-----------------|-------------|
| 协议（Protocol） | Modbus RTU 或 Modbus TCP。 |
| 从站地址（Slave address） | 设备在总线上的地址，1 到 247。默认：1。 |
| 寄存器分组（Register groups） | 一个或多个分组，每个分组包含寄存器类型、起始地址和数量。 |
| 轮询间隔（Poll interval） | 查询之间的毫秒数。默认：100。 |
| RTU 设置 | 串口、波特率、数据位、校验位、停止位。 |
| TCP 设置 | 主机地址和端口。默认端口是 5020，而不是标准的 502；大多数实际设备请设为 502。 |

| 寄存器类型 | 读取功能码 | 访问权限 | 大小 |
|-------------------|--------------------|-------------|---------|
| 线圈（Coil） | 01 | 读/写 | 1 bit |
| 离散输入（Discrete input） | 02 | 只读 | 1 bit |
| 保持寄存器（Holding register） | 03 | 读/写 | 16 bits |
| 输入寄存器（Input register） | 04 | 只读 | 16 bits |

使用 Modbus RTU 时，你需要一个 RS-485 转 USB 适配器、正确的 A/B 线极性，以及总线两端各一个 120 欧姆终端电阻。Modbus TCP 只需要网络连通。在 Linux 上，请确保你有权访问 `/dev/ttyUSBx`。

### CAN Bus

CAN Bus 驱动（扩展功能；下拉菜单项 **CAN Bus**）通过主机的 CAN 接口层读写 CAN 帧，包括 CAN FD。完整参考：[驱动：CAN Bus](Drivers-CAN-Bus.md)。

| 参数 | 说明 |
|-----------|-------------|
| 插件（Plugin） | CAN 后端。Linux 使用 `socketcan`；Windows 使用 `peakcan`、`vectorcan` 或 `systeccan`；随附的 `CANsub` 插件在 Windows、macOS 和 Linux 上均可使用；其他 macOS 适配器需要第三方驱动。 |
| 接口（Interface） | 接口名称，例如 `can0` 或 `PCAN_USBBUS1`。 |
| 位速率（Bitrate） | 必须与网络设置完全一致。常见值：125、250、500 kbps，1 Mbps。 |
| CAN FD | 启用灵活数据速率（Flexible Data-rate）帧（每帧最多 64 个数据字节）。 |

你的帧解析器会以字节数组的形式收到每个接收到的帧，并用零填充到固定长度。真实的有效载荷长度在 DLC 字节中，因此应读取 DLC 而不是数组长度。

| 帧类型 | 布局 | 填充后大小 |
|---|---|---|
| 标准帧（11 位标识符） | `[ID_high, ID_low, DLC, data_0, data_1, ...]` | 11 字节 |
| 扩展帧（29 位标识符） | 4 个标识符字节（第一个字节最高位置位，表示扩展帧），随后是 `DLC, data_0, ...` | 13 字节 |

对于长度超过填充大小的 FD 帧以及重组规则，参见[驱动：CAN Bus](Drivers-CAN-Bus.md)。

- **Linux：** SocketCAN 内置于内核。使用 `ip link set can0 type can bitrate 500000 && ip link set up can0` 启用接口。
- **Windows：** 连接适配器前先安装厂商驱动（PEAK、Vector、Systec）。

### OPC UA、S7comm、EtherNet/IP 和 IEC 60870-5-104

这四个驱动（下拉菜单项 **OPC UA**、**Siemens S7**、**EtherNet/IP** 和 **IEC 60870-5-104**）均为通过以太网读取工业控制器的客户端，属于扩展功能。它们都不向机器写入数据。

- **OPC UA** 浏览服务器的标签（tag）并订阅你选中的标签，因此任何附带 OPC UA 服务器的控制器或网关都适用。参见[驱动：OPC UA](Drivers-OPC-UA.md)。
- **S7comm** 轮询西门子 S7-300、S7-400、S7-1200 和 S7-1500 控制器上的绝对地址（端口 102）；当控制器没有 OPC UA 服务器时使用它。参见[驱动：S7](Drivers-S7.md)。
- **EtherNet/IP** 通过符号标签名轮询 Allen-Bradley Logix、MicroLogix、Micro800、SLC 500 控制器以及 Omron NJ/NX 控制器。参见[驱动：EtherNet/IP](Drivers-EtherNet-IP.md)。
- **IEC 60870-5-104** 在连接后执行一次总召唤，随后通过 TCP 端口 2404 接收变电站或 RTU 的监视方向数据。参见[驱动：IEC 104](Drivers-IEC-104.md)。

### Audio input（音频输入）

音频输入驱动（扩展功能；下拉菜单项 **Audio**）使用 miniaudio 库从麦克风、线路输入（line-in）或音频接口采集原始 PCM 音频。完整参考：[驱动：音频](Drivers-Audio.md)。

| 参数 | 说明 |
|-----------------------|-------------|
| 输入设备（Input device） | 从枚举出的采集设备中选择。 |
| 采样率（Sample rate） | 取决于设备。常见：44100、48000 Hz。 |
| 采样格式（Sample format） | 位深，例如 16 位整数或 32 位浮点。 |
| 声道配置（Channel configuration） | 单声道或立体声。 |

- **macOS：** 在“系统设置 > 隐私与安全性 > 麦克风”中允许麦克风访问权限。
- **Windows：** 要录制电脑播放的声音，请在“声音设置”中启用“立体声混音”（Stereo Mix）或选择正确的输入设备。
- **Linux：** 支持 ALSA 和 PulseAudio。`arecord -l` 可列出采集设备。
- 用于传感器测量时，请使用线路输入（line-in）而不是麦克风输入，因为麦克风输入会应用自动增益控制。

### Raw USB（原始 USB）

Raw USB 驱动（扩展功能；下拉菜单项 **USB Device**）通过 libusb 直接读写 USB 设备端点，绕过操作系统的串口和 HID 驱动。适用于带批量（bulk）端点的自定义固件（STM32、TinyUSB、PIC）以及等时（isochronous）流式传输设备。完整参考：[驱动：USB](Drivers-USB.md)。

| 参数 | 说明 |
|------------------|-------------|
| 设备（Device） | 从枚举列表中选择（按 VID:PID 和产品字符串显示）。 |
| IN 端点（IN endpoint） | 用于读取数据的端点。 |
| OUT 端点（OUT endpoint） | 用于写入数据的端点。 |
| 传输模式（Transfer mode） | 批量/中断流（Bulk/Interrupt Stream，默认）、高级模式 Advanced（Bulk + Control，批量加厂商控制传输；会显示一次“是/否”确认，因为厂商控制写操作可能使设备变砖）或等时（Isochronous）。 |
| ISO 包大小（ISO packet size） | 等时传输的数据包大小。仅在等时模式下使用。 |

- **Linux：** 需要配置允许你的用户访问该设备的 `udev` 规则，或以 root 权限运行。
- **macOS：** 如果系统内核驱动占用了该设备，libusb 会尝试将其分离。
- **Windows：** 需要为设备安装 WinUSB 或兼容 libusb 的驱动，例如使用 Zadig 安装。

### HID

HID 驱动（扩展功能；下拉菜单项 **HID Device**）使用 hidapi 库读取游戏手柄、操纵杆、自定义 USB HID 固件和 HID 类传感器的中断报告（interrupt report），无需自定义操作系统驱动。完整参考：[驱动：HID](Drivers-HID.md)。

从列表中选择一个设备。每个设备显示为 `Product Name (VID:PID)`，如果设备没有产品字符串，则只显示 `VID:PID`。选中后，SerialAgent 会显示其 Usage Page（用途页）和 Usage（用途）。由于列表每 2 秒刷新一次，设备的插入和拔出会自动反映在列表中。一份报告为 65 字节（1 字节报告 ID 加 64 字节数据），驱动会完整转发全部字节。

- **Windows 和 macOS：** 无需额外驱动。
- **Linux：** 使用 `hidraw` 接口。为 `/dev/hidrawX` 添加 `udev` 规则可避免以 root 权限运行。

### Process I/O（进程输入/输出）

一个打印 CSV 的 Python 脚本可以扮演传感器的角色。Process I/O 驱动（扩展功能；下拉菜单项 **Process**）从子进程或命名管道读取数据。这也使其非常适合在测试仪表盘时充当仿真器和合成数据生成器。完整参考：[驱动：Process I/O](Drivers-Process-IO.md)。

| 模式 | 说明 |
|------------|-------------|
| Launch（启动进程） | SerialAgent 启动进程，读取其合并后的 stdout 和 stderr，并可向其 stdin 写入数据。 |
| Named pipe（命名管道） | SerialAgent 从命名管道或 FIFO 读取数据。在 Linux 和 macOS 上，如果 FIFO 不存在，会用 `mkfifo` 创建它。在 Windows 上，它充当命名管道服务器，遵循 `\\.\pipe\PipeName` 命名约定。外部进程向管道写入数据；请在设置窗格中设置管道路径。 |

| Launch 参数 | 说明 |
|-------------------|-------------|
| 可执行文件（Executable） | 程序路径，带文件选择对话框。 |
| 参数（Arguments） | 命令行参数。 |
| 工作目录（Working directory） | 进程运行时所在的目录。 |

stdout 和 stderr 会合并，因此若要干净地解析数据，请只向 stdout 写入数据帧。如果子进程意外退出，SerialAgent 会显示警告并断开连接。

## 另请参阅

- [协议设置指南](Protocol-Setup-Guides.md)：每种协议的分步操作说明。
- [快速上手](Getting-Started.md)：首次设置教程。
- [故障排除](Troubleshooting.md)：常见连接问题的解决方法。
- 功能可用性说明：各协议的功能可用性划分。
