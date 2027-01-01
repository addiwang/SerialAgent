# 设备

## 选择连接方式（驱动）

驱动负责与硬件通信，并将原始字节交给 SerialAgent 的其余部分处理。你在 **Device Setup（设备设置）** 面板的 **Connection（连接）** 下拉框中选择驱动（下文简称“设置面板”）。

假设某块开发板运行 `Serial.begin(9600)`，并每秒打印一次 `Serial.println(String(temp) + "," + String(hum));`。在 **Device Setup** 中，将 **Operation Mode（运行模式）** 设为“Quick Plot (Auto-Detected Format)”（快速绘图），在 **Connection** 中选择 **UART/COM**，选定串口，将波特率设为 9600，然后点击 **Connect（连接）**。每个逗号分隔的数值都会生成一条曲线。[运行模式](Operation-Modes.md) 介绍了其他模式以及决定一帧结束位置的帧分隔符。

共有十四种驱动类型，其中 UART、网络、Bluetooth LE 三种为基础驱动，其余驱动属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

| 连接选项 | 功能级别 | 适用场景 | 章节 |
|----------|----------|----------|------|
| UART/COM | 基础 | Arduino、ESP32、STM32、USB 转串口适配器、RS-232、RS-485 | 串口（UART） |
| Network（网络） | 基础 | TCP 和 UDP 套接字、WebSocket 与 HTTP 数据源 | 网络套接字（TCP/UDP） |
| Bluetooth LE（低功耗蓝牙） | 基础 | BLE 传感器与自定义 BLE 固件 | 低功耗蓝牙（BLE） |
| Audio（音频） | 扩展功能 | 麦克风、线路输入、压电传感器及其他音频频段信号 | 音频输入 |
| Modbus | 扩展功能 | 通过 RTU 或 TCP 连接的 PLC 与工业传感器 | Modbus（RTU 和 TCP） |
| CAN Bus（CAN 总线） | 扩展功能 | 汽车与工业 CAN 网络 | CAN 总线 |
| USB Device（USB 设备） | 扩展功能 | 基于 libusb 的自定义 USB 固件 | 原始 USB |
| HID Device（HID 设备） | 扩展功能 | 手柄、摇杆、自定义 HID 传感器 | HID 设备 |
| Process（进程） | 扩展功能 | 任何向标准输出打印数据的程序，或命名管道 | 进程 I/O |
| MQTT Subscriber（MQTT 订阅） | 扩展功能 | 已经位于 MQTT 代理服务器上的遥测数据 | MQTT 订阅 |
| OPC UA、西门子 S7、EtherNet/IP、IEC 60870-5-104 | 扩展功能 | PLC、SCADA 服务器与变电站设备 | 工业协议客户端 |

每种驱动都有一篇介绍协议背景的入门指南：[UART](Drivers-UART.md)、[网络](Drivers-Network.md)、[Bluetooth LE](Drivers-Bluetooth-LE.md)、[Modbus](Drivers-Modbus.md)、[CAN 总线](Drivers-CAN-Bus.md)、[音频](Drivers-Audio.md)、[原始 USB](Drivers-USB.md)、[HID](Drivers-HID.md)、[进程 I/O](Drivers-Process-IO.md) 和 [MQTT 订阅](Drivers-MQTT.md)。MQTT 驱动默认的主题、通配符和 QoS 等级说明见 [MQTT 主题与语义](MQTT-Topics.md)；向外发送数据的一侧是项目级的 [MQTT 发布器](MQTT-Publisher.md)。

如果一个项目包含多台设备，请在项目编辑器中为每台设备分别选择驱动；参见“多设备模式”。

## 基础驱动

### 串口（UART）

UART（基础）与物理或虚拟串口通信：Arduino、ESP32、STM32、USB 转串口适配器、RS-232 和 RS-485 链路。RS-485 需要一个能自动处理收发方向切换的适配器。

**配置项**（设置面板 > Connection > UART/COM）：

| 参数 | 选项 / 范围 | 默认值 |
|------|-------------|--------|
| Serial Port（串口） | 自动检测到的可用串口列表（Windows 上标为 COM Port） | 未选择 |
| Baud rate（波特率） | 列表中提供 110 至 921,600；也接受自定义数值 | 9600 |
| Data bits（数据位） | 5、6、7、8 | 8 |
| Parity（校验位） | None（无）、Even（偶校验）、Odd（奇校验）、Space（空号校验）、Mark（传号校验） | None |
| Stop bits（停止位） | 1、1.5、2 | 1 |
| Flow control（流控制） | None（无）、RTS/CTS（硬件）、XON/XOFF（软件） | None |
| Send DTR Signal（发送 DTR 信号） | 开 / 关。打开串口时拉高数据终端就绪（DTR）信号线 | 开 |
| Auto Reconnect（自动重连） | 开 / 关。断开后自动重新连接 | 关 |

端口名称取决于平台：Windows 上为 `COM3`，Linux 上为 `/dev/ttyUSB0` 或 `/dev/ttyACM0`，macOS 上为 `/dev/cu.usbserial-*`。在 Linux 和 macOS 上，端口输入框可直接编辑：输入设备路径并按回车即可将其加入列表。

**快速上手：**

1. 在 **Serial Port** 下拉框（Windows 上为 **COM Port**）中选择你的串口。
2. 将波特率设为固件中 `Serial.begin(9600)` 调用所使用的数值。波特率不匹配会表现为乱码。
3. 数据位、校验位、停止位和流控制保持默认（8、无、1、无），这也是 Arduino 草图使用的默认配置。
4. 保持 **Send DTR Signal** 开启，除非你的开发板每次连接时都会重启。许多 Arduino 开发板会在 DTR 变化时复位；关闭该选项可在连接时不触发复位。
5. 点击 **Connect**。数值会出现在控制台中；在快速绘图模式下，一秒内就会生成曲线。

### 网络套接字（TCP/UDP）

网络驱动（基础）通过 TCP 或 UDP 套接字通信：WiFi 下的 ESP32 开发板、树莓派、远程遥测服务器、联网仪器。该驱动也支持 WebSocket 和 HTTP 轮询，相关内容见[网络](Drivers-Network.md)。

**配置项**（设置面板 > Connection > Network）。先在 **Socket Type（套接字类型）** 下拉框中选择 TCP 或 UDP；下表列出选择不同类型后各自显示的字段。标为“默认”的端口已预填在输入框中。

| 参数 | TCP | UDP |
|------|-----|-----|
| Remote Address（远程地址） | IP 或主机名 | IP 或主机名（开启 Multicast 组播时为组播地址） |
| Remote Port（远程端口） | TCP 端口（默认：23） | 发送目标端口（默认：53）；开启 Multicast 时隐藏 |
| Local Port（本地端口） | — | 监听端口（默认：0，自动分配） |
| Multicast（组播） | — | 开 / 关 |

端口 23 是 telnet 的默认端口，几乎没有任何固件使用它；53 是 DNS 端口。请设置为你的设备实际使用的端口。

SerialAgent 在 TCP 下始终作为客户端，从不监听入站连接。如果你的 ESP32 运行 WiFi 服务器草图，请选择 TCP，并填写它的 IP 地址（Arduino 串口监视器会打印该地址）和草图中的端口。如果它向你的电脑发送 UDP 数据包，请选择 UDP，并将 **Local Port** 设为草图中的目标端口。

**TCP** 保持持久、可靠的连接，数据按顺序到达，丢失的数据包会重传。主机名解析在建立连接前异步执行。**UDP** 是无连接的，延迟更低但不保证送达，并且可以从组播组接收数据。

**快速上手（TCP）：**

1. 选择 TCP 作为 **Socket Type**。
2. 填写 **Remote Address** 和 **Remote Port**。
3. 点击 **Connect**。

**快速上手（UDP）：**

1. 选择 UDP 作为 **Socket Type**。
2. 填写设备的 **Remote Address** 和 **Remote Port**。
3. 将 **Local Port** 设为设备发送数据的目标端口，或保留为 0 以自动分配。
4. 打开 **Multicast** 以接收组播组的数据，并将组播地址填入 **Remote Address**。开启 Multicast 时 **Remote Port** 输入框会隐藏。
5. 点击 **Connect**。

### 低功耗蓝牙（BLE）

Bluetooth LE（基础）订阅 BLE 外设上的一个 GATT 特征（characteristic）。外设必须在该特征上以通知（notification）形式发送数据。GATT 是 BLE 的服务布局方式，每个服务包含若干特征；[Bluetooth LE](Drivers-Bluetooth-LE.md) 对此有详细解释。

**配置项**（设置面板 > Connection > Bluetooth LE）：

| 参数 | 说明 |
|------|------|
| Device（设备） | 发现的 BLE 外设（自动开始扫描） |
| Service（服务） | 要订阅的 GATT 服务 |
| Characteristic（特征） | 用于数据通知的具体特征 |

支持 macOS（CoreBluetooth）、Windows 10+（WinRT）和 Linux（BlueZ 5+）。设备列表为空通常意味着适配器未开启、设备超出范围或未在广播，或者操作系统拒绝了应用的蓝牙权限。

**快速上手：**

1. 在 **Connection** 中选择 Bluetooth LE，扫描会自动开始。
2. 在 **Device** 下拉框中选择一台外设。
3. 等待服务发现完成，然后选择一个 **Service**。
4. 选择固件用于发送通知的 **Characteristic**，例如 ESP32 BLE 草图中定义的那个特征。
5. 点击 **Connect**。

## 扩展驱动

本节中的驱动以及后面的工业协议客户端属于扩展功能，SerialAgent 按开源路线图逐步实现。它们与基础驱动在同一个位置选择：设置面板 > **Connection**。

### 音频输入

音频（扩展功能）通过 miniaudio 库从系统输入设备采集样本：麦克风、声学传感器、压电振动拾音器，以及音频频率范围内的任何模拟信号。

**配置项**（设置面板 > Connection > Audio）：

| 参数 | 选项 |
|------|------|
| Input device（输入设备） | 系统音频输入（麦克风、线路输入等） |
| Sample rate（采样率） | 取决于设备，8 kHz 至 384 kHz（常见：44.1、48、96、192 kHz） |
| Sample format（采样格式） | PCM 无符号 8 位、有符号 16/24/32 位、32 位浮点 |
| Channel config（声道配置） | 单声道、立体声或设备支持的任意声道布局 |
| Output device（输出设备） | 可选的播放设备；写入其中的数据会作为音频播放出来 |

选择设备、采样率、格式和声道后，点击 **Connect**。音频样本以 CSV 行的形式进入帧处理流水线；当连续流通道（stream lane）激活时，也可以原始样本流的形式进入。

使用线路输入（line-in）而不是麦克风输入以避免自动增益控制（AGC），并关闭操作系统层面的降噪和音效处理以获得干净的信号。如果操作系统请求麦克风权限，请予以授权。

### Modbus（RTU 和 TCP）

Modbus（扩展功能）轮询 PLC、传感器和工业控制器的寄存器。*从站*（或单元，unit）是被轮询的设备，*寄存器*是设备上带编号的存储单元。串行链路（RS-485 或 RS-232）使用 Modbus RTU，以太网设备使用 Modbus TCP。协议背景见 [Modbus](Drivers-Modbus.md)。

**通用配置**（设置面板 > Connection > Modbus）：

| 参数 | 范围 / 选项 | 默认值 |
|------|-------------|--------|
| Protocol（协议） | Modbus RTU、Modbus TCP | Modbus TCP |
| Slave address（从站地址） | 1 至 247 | 1 |
| Poll interval（轮询间隔） | 50 至 60,000 ms | 100 |
| Register groups（寄存器分组） | 类型 + 起始地址 + 数量（可配置多个分组） | — |

**寄存器类型：** 线圈（coil，读写位）、离散输入（discrete input，只读位）、保持寄存器（holding register，读写 16 位）、输入寄存器（input register，只读 16 位）。

**RTU 参数。** 串口、波特率、数据位、校验位和停止位，设置方法与 UART 相同。波特率默认为 9600。

**TCP 参数。** 主机地址和 TCP 端口。端口默认为 5020 而不是标准的 Modbus 端口 502，因此大多数 PLC 都需要修改它。

**快速上手（RTU）：**

1. 将 RS-485 适配器连接到 Modbus 设备和电脑。
2. 选择 Modbus RTU，并配置串口及线路参数。
3. 设置从站地址和轮询间隔，然后点击 **Configure Register Groups…**，用 **Add Group** 添加一个或多个分组。一个分组由寄存器类型、起始地址和数量组成，例如保持寄存器、地址 0、数量 4。
4. 点击 **Connect**。寄存器值会按定时器周期轮询并以帧的形式送达。

**快速上手（TCP）：** 选择 Modbus TCP，输入设备 IP 地址和端口，设置从站地址（单元 ID）和寄存器分组，然后点击 **Connect**。

### CAN 总线

CAN 总线（扩展功能）通过 CAN 接口插件收发 CAN 帧。CAN 是汽车和工业机械中的双绞线总线；帧携带一个标识符和最多 8 字节数据（CAN FD 下最多 64 字节）。协议背景见 [CAN Bus](Drivers-CAN-Bus.md)。

**配置项**（设置面板 > Connection > CAN Bus）：

| 参数 | 选项 |
|------|------|
| Plugin（插件） | SocketCAN、PEAK PCAN、Vector CAN、Systec、CSS Electronics CANsub 等 |
| Interface（接口） | can0、can1、PCAN_USBBUS1 等（取决于插件） |
| Bitrate（比特率） | 10K 至 1M（常见：125K、250K、500K、1M） |
| CAN FD | 开 / 关。启用可变数据速率帧（最多 64 字节） |

**平台支持：**

- **Linux：** SocketCAN 内置于内核。用 `ip link set can0 type can bitrate 500000 && ip link set can0 up` 启用接口。
- **Windows：** 需要配备 Qt CAN Bus 插件的 CAN 适配器（PEAK、Vector、Systec），或下列适配器之一。
- **Windows、macOS 和 Linux：** CSS Electronics CANsub（USB 或以太网）通过随应用附带的插件工作，无需额外安装任何组件。
- **macOS 和 Windows：** CANable（gs_usb）、slcan 串口以及 Seeed/Waveshare USB-CAN 适配器通过内置后端工作，无需厂商 SDK。

**帧格式。** 不超过 0x7FF 的标识符为标准 11 位帧；更大的标识符以 29 位扩展帧发送。接收时由帧自身的扩展标志位决定帧类型，而不是由 ID 数值决定。驱动将每一帧作为一个字节数组交付，并在前面补零，使其长度至少为 11 字节（标准帧）或 13 字节（扩展帧）：

- 标准帧：`[ID_high, ID_low, DLC, data...]`
- 扩展帧：`[0x80|ID_28..24, ID_23..16, ID_15..8, ID_7..0, DLC, data...]`，其中第一个字节的第 7 位标记扩展格式。

DLC 是数据长度码，即有效载荷的字节数。

**快速上手：**

1. 连接 CAN 适配器并安装其驱动。
2. 在 Connection 中选择 CAN Bus，挑选与硬件匹配的插件，并选择接口。
3. 将比特率设置为与 CAN 网络完全一致。比特率不匹配会导致总线错误。
4. 如果网络使用 CAN FD，请开启 CAN FD。
5. 点击 **Connect**。

### 原始 USB

原始 USB（扩展功能）通过 libusb 直接打开 USB 设备，绕过操作系统的串口和 HID 层。适用于自定义 USB 固件和高带宽传感器。Connection 下拉框中的条目名为 **USB Device**。

**配置项**（设置面板 > Connection > USB Device）：

| 参数 | 选项 |
|------|------|
| Device（设备） | 枚举到的 USB 设备（VID:PID、产品名称） |
| Transfer mode（传输模式） | Bulk/Interrupt Stream（默认）、Advanced (Bulk + Control)、Isochronous（等时） |
| IN endpoint（IN 端点） | 用于读取数据的 USB 端点 |
| OUT endpoint（OUT 端点） | 用于写入数据的 USB 端点 |
| Max packet size（最大包大小） | 数据包大小（字节，仅等时模式使用） |

VID:PID 是标识设备的厂商 ID 与产品 ID 组合。**Bulk/Interrupt Stream** 模式下的标准批量 IN/OUT 传输足以覆盖大多数自定义固件。**Advanced (Bulk + Control)** 额外支持控制传输，适合需要厂商特定命令的设备。**Isochronous** 用于实时音视频等固定速率流式设备。[原始 USB](Drivers-USB.md) 介绍了设备枚举（热插拔事件与 2 秒轮询回退机制）和端点。

**快速上手：**

1. 插入 USB 设备，并在 Connection 中选择 USB Device。
2. 从枚举列表中选择你的设备。
3. 除非设备需要其他模式，否则保持 Bulk/Interrupt Stream 传输模式。
4. 选择与固件匹配的 IN 和 OUT 端点，然后点击 **Connect**。

**平台说明：**

- **Linux：** 需要配置 `udev` 规则（例如 `SUBSYSTEM=="usb", ATTR{idVendor}=="1234", MODE="0666"`）或以 root 权限运行。
- **macOS：** 在 libusb 接管设备之前，可能需要先分离内核的 HID 或串口驱动。
- **Windows：** 必须安装 WinUSB 或兼容 libusb 的驱动（例如使用 Zadig 安装）。

### HID 设备

HID Device（扩展功能）通过 hidapi 连接人机接口设备（手柄、摇杆、自定义 HID 传感器）。在 Windows、macOS 和 Linux 上，大多数设备无需额外驱动。

**配置项**（设置面板 > Connection > HID Device）：

| 参数 | 说明 |
|------|------|
| Device（设备） | 枚举到的 HID 设备（VID:PID、产品名称） |
| Usage page（用途页） | 只读。设备上报的 HID Usage Page |
| Usage（用途） | 只读。设备上报的 HID Usage |

连接时，选中设备并点击 **Connect**。对于具有多个接口的设备，可核对 Usage Page 和 Usage 以找到正确的接口。

设备列表每 2 秒刷新一次。每次读取返回一份报告（report）：1 字节的报告 ID 加上最多 64 字节的数据（读取缓冲区为 65 字节）。如果设备被拔出或读取失败，应用会断开连接并显示提示信息。

在 Linux 上，添加允许访问 `hidraw` 的 `udev` 规则（例如 `SUBSYSTEM=="hidraw", GROUP="plugdev", MODE="0664"`）。在 macOS 和 Windows 上，大多数设备无需配置。

### 进程 I/O

Process（扩展功能）读取子进程的输出或命名管道。只要 Python 脚本能打印出来，SerialAgent 就能绘制它。Connection 下拉框中的条目名为 **Process**。

**模式**（设置面板 > Connection > Process）：

| 模式 | 说明 |
|------|------|
| Launch（启动） | 启动一个子进程并读取其合并后的标准输出和标准错误 |
| Named pipe（命名管道） | 从命名管道或 FIFO 读取。在 POSIX 系统上，如果 FIFO 不存在，驱动会创建它；在 Windows 上，外部进程必须先创建命名管道。 |

| 启动参数 | 说明 |
|----------|------|
| Executable（可执行文件） | 要启动的程序路径 |
| Arguments（参数） | 命令行参数 |
| Working dir（工作目录） | 子进程的工作目录 |

命名管道模式只接受一个参数 **Pipe path（管道路径）**，例如 `/tmp/mydata` 或 `\\.\pipe\mydata`。用它连接一个长期运行、生命周期不应由本应用管理的进程。

**快速上手（启动模式）：** 选择 Launch 模式，输入脚本或可执行文件的路径以及所需参数，然后点击 **Connect**。应用会启动该进程并读取其输出。

**快速上手（命名管道模式）：** 选择 Named pipe 模式，输入管道路径，然后点击 **Connect**。

子进程必须输出应用能够解析的数据，例如 CSV 行或带分隔符的帧。当标准输出不是终端时，Python 会对 stdout 进行缓冲，因此看起来没有输出的脚本通常只是在等待刷新缓冲区：请使用 `-u` 运行脚本，或在每次 `print()` 后调用 `flush()`。如果子进程崩溃，应用会打印警告并断开连接。

### MQTT 订阅

MQTT Subscriber（扩展功能）订阅一个 MQTT 代理服务器的主题过滤器，并将每个收到的有效载荷送入帧处理流水线，就好像这些字节是通过 UART 或 TCP 到达的一样。当遥测数据已经存在于代理服务器上，或者多个 SerialAgent 实例需要共享同一份数据而不必各自直连设备时，可以使用它。

**配置项**（设置面板 > Connection > MQTT Subscriber）：

| 参数 | 说明 |
|------|------|
| Hostname（主机名） | 代理服务器地址（IP 或主机名）。默认 `127.0.0.1`。 |
| Port（端口） | 代理服务器端口。默认 `1883`；使用 TLS 时为 `8883`。 |
| Client ID（客户端 ID） | CONNECT 时发送的标识符。自动生成；**Regenerate** 可重新生成一个。 |
| Username/Password（用户名/密码） | 可选的代理服务器身份验证。 |
| Topic filter（主题过滤器） | 要订阅的主题。支持 `+`（单层）和 `#`（剩余所有层级）通配符。 |
| MQTT version（MQTT 版本） | 3.1、3.1.1 或 5.0。 |
| Clean session（清除会话） | 在 CONNECT 时丢弃持久会话状态。默认开启。 |
| Keep alive（保活间隔） | 空闲时发送 PING 包的间隔秒数。默认 60。 |
| SSL / TLS | 总开关、协议族、对端验证模式、对端验证深度。 |
| CA certificates（CA 证书） | 加载额外的 PEM 证书，用于自签名代理服务器。 |

**快速上手：**

1. 在 Connection 中选择 MQTT Subscriber（或在项目编辑器中将某个设备的总线类型设为 MQTT Subscriber）。
2. 输入代理服务器主机名、端口和凭据。
3. 将主题过滤器设为设备发布的主题，或覆盖该主题的通配符模式。
4. 点击 **Connect**。收到的消息会进入项目的帧解析器。

由于代理服务器保留消息边界，一条 MQTT 消息就是一段字节块。选择 **No Delimiters（无分隔符）** 时，每次发布就是完整的一帧。像 `sensors/+/temp` 这样的通配符过滤器会把许多发布者的消息合并到一个数据源中；如需区分它们，请在有效载荷中包含发布者身份，或为每个发布者单独设置一个数据源。[MQTT Subscriber](Drivers-MQTT.md) 有完整的入门说明，主题、通配符和 QoS 参考见 [MQTT Topics & Semantics](MQTT-Topics.md)。

### 工业协议客户端

以下每个扩展驱动都会以表中所示的名称出现在 Connection 下拉框中，并且各自有专门的说明页面。

| 连接选项 | 连接对象 | 页面 |
|----------|----------|------|
| OPC UA | 发布可浏览命名标签地址空间的服务器：PLC、SCADA 服务器、网关 | [OPC UA](Drivers-OPC-UA.md) |
| Siemens S7 | 西门子 S7-300、S7-400、S7-1200 和 S7-1500 控制器，按内存区域和偏移量轮询 | [Siemens S7](Drivers-S7.md) |
| EtherNet/IP | Allen-Bradley 及兼容控制器，按符号标签名轮询 | [EtherNet/IP](Drivers-EtherNet-IP.md) |
| IEC 60870-5-104 | 主动上送自发报告的变电站、RTU 和 SCADA 网关 | [IEC 60870-5-104](Drivers-IEC-104.md) |

## 多设备模式

多设备模式（扩展功能，SerialAgent 按开源路线图逐步实现）可同时运行多台设备。当项目文件定义了多个设备时即启用该模式（项目编辑器将每个设备称为一个数据源，并在 Devices 下列出）。每个设备设置自己的总线类型、连接参数、帧分隔符，以及可选的 Lua 或 JavaScript 帧解析器。

点击 **Connect** 后，所有已配置的设备会同时连接，每台设备的数据分别进入仪表盘上属于自己的分组和数据集。你在项目编辑器中添加设备并分别配置连接。在此模式下，设置面板会显示“Multi-Device Project”提示和 **Open Project Editor** 按钮，而不再显示单一驱动的设置项，因为每个数据源各自携带自己的连接设置。

## 故障排除

| 驱动 | 现象与解决方法 |
|------|----------------|
| UART | 端口被占用：关闭 Arduino IDE 串口监视器或任何其他占用该串口的程序。出现乱码说明波特率不对。在 Linux 上，当前用户需要有打开该设备的权限（Debian 系系统上的 `dialout` 组）。 |
| Network | 无数据：防火墙可能拦截了端口。检查 IP 地址和端口是否可达，并确认已替换预填的默认端口（TCP 为 23，UDP 为 53）。 |
| BLE | 设备未列出：超出范围或未在广播。检查蓝牙适配器是否已启用。 |
| Audio | 无声：输入设备被静音或权限被拒绝。检查系统音频和隐私设置。 |
| Modbus | 无数值：从站地址或寄存器地址不匹配。RTU 下检查接线和终端电阻；TCP 下检查端口（默认 5020）。 |
| CAN Bus | 总线错误：比特率不匹配。检查 CAN-H/CAN-L 接线和终端电阻。 |
| USB Device | 设备无法打开：缺少 `udev` 规则（Linux）或内核驱动占用了设备（macOS）。检查端点设置。 |
| HID Device | 设备无法打开：被其他应用程序占用，或缺少 Linux `udev` 规则。 |
| Process | 没有数据到达：找不到可执行文件，或 stdout 被缓冲。Python 请加 `-u` 参数并检查路径。 |
| MQTT | 没有消息：代理服务器不可达、主题过滤器错误或客户端 ID 冲突。为排除代理服务器本身的问题，[MQTT Publisher](MQTT-Publisher.md) 页面提供了 **Test Connection** 按钮，可用该处填写的参数探测代理服务器。 |
| OPC UA、西门子 S7、EtherNet/IP、IEC 60870-5-104 | 从“工业协议客户端”中链接的各驱动专属页面入手。[OPC UA](Drivers-OPC-UA.md) 页面还列出了常见陷阱。 |
