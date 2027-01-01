# 原始 USB 驱动（扩展功能）

如果你的开发板是通过 USB 线用 `Serial.println` 打印数据，你不需要本页。Arduino 和 ESP32 开发板会显示为串口，请使用 [UART 驱动](Drivers-UART.md)。游戏手柄、操纵杆和 HID 固件请使用 [HID 驱动](Drivers-HID.md)。

原始 USB 面向其余设备：逻辑分析仪、示波器，或数据手册上写着“使用批量端点 0x81”且从不显示为 COM 端口的数据采集板。Serial Studio 通过 **libusb** 打开这类设备，并读取你选择的端点。

原始 USB 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

## 原始 USB 设置

在**设置面板**（Setup Panel）中，从连接（Connection）下拉列表选择 **USB Device**（USB 设备）。默认路径只需四步：

1. 在 **USB Device** 下拉列表中选择你的设备。
2. 保持**传输模式**（Transfer Mode）为 **Bulk/Interrupt Stream**（批量/中断流）。
3. 检查 **IN Endpoint**（IN 端点）。Serial Studio 会选中第一个匹配的端点，例如 `EP 0x81 – Bulk IN (IF0, max 64 B)`，其中 `IF0` 表示接口 0。如果数据手册另有指定，请改选对应的端点。
4. 点击**连接**（Connect）。

从端点到达的是原始字节。与其他任何驱动一样，通过[帧解析器](Frame-Parser.md)或快速绘图即可把它们变成看板数值。

| 设置项 | 显示于 | 取值 | 默认值 |
|---------|----------|--------|---------|
| **USB Device**（USB 设备） | 所有模式 | `VID:PID – Manufacturer Product`；列表随 libusb 热插拔事件更新，不支持热插拔的环境每 2 秒重新扫描一次 | **Select Device**（选择设备） |
| **Transfer Mode**（传输模式） | 所有模式 | **Bulk/Interrupt Stream**、**Advanced (Bulk + Control)**（高级：批量 + 控制）、**Isochronous**（等时） | **Bulk/Interrupt Stream** |
| **IN Endpoint**（IN 端点） | 所有模式 | 设备符合所选传输模式的 IN 端点 | 第一个匹配项 |
| **OUT Endpoint**（OUT 端点） | 所有模式 | 设备符合所选传输模式的 OUT 端点 | **None (Read-only)**（无，只读） |
| **Max Packet Size**（最大包大小） | 等时模式 | 1 到 49152 字节 | 1024，随后由所选端点预填 |

连接期间端点下拉列表和**最大包大小**会锁定。端点标签用 `Bulk`、`Int` 或 `Iso` 表示类型，非零备选接口设置（alternate setting）会附加 `ALT2`（例如 `IF1 ALT2`）。

端点列表跟随传输模式变化。**等时**模式只列出等时端点，另外两种模式只列出批量和中断端点。更改模式时，原选择会被清除并改选第一个匹配项。没有合适类型端点的设备会显示 **No Usable IN Endpoints**（无可用 IN 端点），点击**连接**会提示应切换到哪种模式。通过 OUT 端点的写入在 1 秒后超时。

### 传输模式

| 模式 | 传输类型 | 适用场景 |
|------|----------------|------------|
| **Bulk/Interrupt Stream** | 批量和中断 IN/OUT，由所选端点的类型决定 | 大多数设备：流式数据或小型周期性报告 |
| **Advanced (Bulk + Control)** | 批量，外加厂商自定义控制传输 | 需要先发送厂商命令才能开始流式输出的设备 |
| **Isochronous**（等时） | 异步等时 IN | 允许偶尔丢失少量数据包的固定速率流 |

同一个模式有两种叫法。在 USB 设置窗格中叫 **Advanced (Bulk + Control)**，在驱动的通用属性列表中叫 **Advanced Control**。

选择 **Advanced (Bulk + Control)** 会弹出是/否确认框（默认否），因为厂商控制写入可以做固件允许的任何事，包括把设备刷成砖。该对话框只出现一次，选择“是”后 Serial Studio 会记住。在设置窗格中接受该警告之前，通过加载项目或调用模式为 1 的 `io.usb.setTransferMode` 都会被拒绝，并给出 “Advanced USB mode refused”（高级 USB 模式被拒绝）的警告。API 调用在被拒绝时仍然返回成功，因此请读回 `transferMode` 进行核实。

在等时模式下，**最大包大小**会根据所选端点预填，包含高带宽乘数（高速设备上最高为 3 x 1024 B）。只有数据手册另有说明时才需要修改它。

### 控制传输

选中 **Advanced (Bulk + Control)** 并连接设备后，USB 设置窗格中会出现**控制传输**（Control Transfer）编辑区。它适用于逻辑分析仪这类在收到厂商命令前一直保持静默的设备。

| 字段 | 格式 |
|-------|--------|
| **Request Type**（`bmRequestType`） | 十六进制。第 7 位表示方向：`0x80` 及以上为 IN，以下为 OUT |
| **Request**（`bRequest`）、**wValue**、**wIndex** | 十六进制 |
| **Data**（数据） | OUT：十六进制字节，例如 `EF BE 00 00` |
| **Read Length**（读取长度） | IN：要读取的字节数 |

数据长度为 0 到 4096 字节，同一时间只执行一次控制传输。厂商的“开始流式输出”写入可以是 Request Type `40`、Request `01`、wValue `0001`、wIndex `0000` 且无数据。点击**发送控制传输**（Send Control Transfer）后，结果会显示在该编辑区中。

## 权限与操作系统相关说明

每个操作系统以各自的方式控制 USB 访问。

- **Linux。** 默认只有 `root` 能打开任意 USB 设备。用 `lsusb`（查看 `ID` 字段）或在 **USB Device** 下拉列表中找到设备的 ID，然后创建 `/etc/udev/rules.d/99-myusbdevice.rules`，填入下面这条规则（换成你自己的 VID 和 PID）。`MODE="0666"` 允许所有本地用户打开该设备。

  ```
  SUBSYSTEM=="usb", ATTR{idVendor}=="1234", ATTR{idProduct}=="5678", MODE="0666"
  ```

  然后用 `sudo udevadm control --reload-rules && sudo udevadm trigger` 重新加载规则，并拔插一次设备。

  内核驱动：Serial Studio 在 Linux 上启用了 libusb 的自动分离（auto-detach）功能，因此绑定到接口上的内核类驱动（例如 `cdc_acm`）会在认领接口时自动分离，释放接口时重新挂载。
- **Windows。** 标准类驱动（HID、CDC 等）会一直占用设备并阻止 libusb 认领，因此需要给设备安装 WinUSB 驱动。在 [Zadig](https://zadig.akeo.ie) 中选中该设备，选择 **WinUSB** 并点击 **Replace Driver**（替换驱动）。此后该设备不再显示为普通 COM 端口或 HID 设备，直到你恢复原始驱动。
- **macOS。** 未被操作系统类驱动认领的设备可以直接打开。如果 macOS 已经绑定了内核驱动，打开或认领接口会失败，而 Serial Studio 不会分离系统驱动。

分步配置请见[协议配置指南](Protocol-Setup-Guides.md)中的原始 USB 章节。

## 常见问题

- **设备未列出。** 如果 `lsusb` 也看不到它，问题出在数据线、集线器或供电上。`lsusb -v -d VID:PID` 可打印设备描述符。
- **设备已列出但打不开。** 另一个驱动或应用程序已经认领了它，或者你缺少权限。请按你的操作系统执行上文“权限与操作系统相关说明”中的步骤。在 Linux 上，`dmesg | grep usb` 可查看内核提示。
- **IN 端点没有数据。** 请选择厂商文档指定的端点号。有些设备在收到厂商控制写入前不发送任何数据，这类设备请使用上文“控制传输”中的编辑区。
- **批量读取超时。** 超时不算错误：读取循环每 100 ms 重试一次。如果连接保持打开但一直没有数据到达，说明设备没有在选定的 IN 端点上发送。任何其他读取错误（拔出、停滞 stall、溢出）都会关闭连接，并显示 “The USB device was disconnected or encountered a fatal read error.”（USB 设备已断开连接或发生致命读取错误）。
- **等时模式丢样本。** **最大包大小**由端点预填，因此默认值下丢样本通常意味着有人手动改过该值，或者主机因为集线器上共享带宽的其他等时设备而无法分配足够的带宽。

## 参考

### 线程模型

驱动运行两个专用线程：

- **事件线程。** 驱动 libusb 的事件循环，libusb 的异步 API 和热插拔回调都需要它。
- **读取线程。** 在批量/中断流和高级（批量 + 控制）模式下发起同步批量或中断读取（64 KB 缓冲区，100 ms 超时）。在等时模式下，数据通过一个由八个异步传输（每个含八个数据包）组成的池到达，其完成回调在事件线程上运行。

数据块打时间戳的位置取决于模式。批量和中断数据块在传输返回的那一刻打时间戳并从读取线程发布；等时数据块在完成回调中打时间戳，跳转到主线程后发布。无论哪种方式，帧处理流水线都会从那里接手。见[线程与时序保证](Threading-and-Timing.md)。

### 远程 API 命令

启用 API 服务器（默认关闭，端口 7777）后，应用内 AI 助手和外部客户端可通过 `io.usb.*` 作用域配置此驱动：

| 命令 | 参数 | 说明 |
|---------|------------|-------|
| `io.usb.listDevices` | 无 | 返回 `devices` 数组和 `selectedIndex`（索引 0 是“Select Device”占位项） |
| `io.usb.setDeviceIndex` | `deviceIndex`（0 到设备数量；0 = **Select Device**） | 超出范围的值返回 `InvalidParam` 错误 |
| `io.usb.setTransferMode` | `mode`（0 = Bulk/Interrupt Stream，1 = Advanced (Bulk + Control)，2 = Isochronous） | 模式 1 在设置窗格中接受过一次警告之前会被拒绝（见“传输模式”）；请用 `io.usb.getConfig` 核实 |
| `io.usb.setInEndpointIndex` | `endpointIndex`（0 = **Select IN Endpoint** 占位项，1.. = 各端点） | 选中设备后端点列表才会填充；索引 0 无法连接；超出范围返回 `InvalidParam` |
| `io.usb.setOutEndpointIndex` | `endpointIndex`（0 = **None (Read-only)**，1.. = 各端点） | 超出范围返回 `InvalidParam` |
| `io.usb.setIsoPacketSize` | `size`（1 到 49152 字节） | |
| `io.usb.getConfig` | 无 | 返回模式、索引、包大小以及两个端点列表 |

传输层细节见 [API 参考](API-Reference.md)；命令安全分级见 [AI 助手](AI-Assistant.md)。

## USB 背景知识

在 USB 上永远由主机发问，设备从不主动开口。每个设备都有若干**端点**（endpoint）：按编号和方向标识的单向缓冲区（IN = 设备到主机，OUT = 主机到设备）。端点 0 是控制端点，每个设备都有。Serial Studio 从设备描述符中读取其余端点，你只需从列表中选择。

每个端点属于四种**传输类型**之一：

- **控制**（Control）：通过端点 0 传输配置和厂商命令。
- **批量**（Bulk）：传输大数据量，带错误校验和交付保证，但不保证带宽。大多数原始数据采集设备使用它。
- **中断**（Interrupt）：传输保证最大延迟的小型周期性数据。并没有真正的硬件中断，由主机轮询。
- **等时**（Isochronous）：传输保证带宽、不重传的实时流。损坏的数据包直接丢失。

设备由 16 位**厂商 ID（VID）**和**产品 ID（PID）**标识，合写为 `VID:PID`，例如 `1234:5678 – Acme Logic Analyzer`。VID 由 USB-IF 分配，各厂商自行选择自己的 PID。

标准类设备（CDC、HID、大容量存储）使用操作系统自带的通用驱动，这就是为什么 USB-CDC 微控制器无需安装即可显示为 COM 端口。厂商专用设备不属于这些类。对于它们，libusb 允许应用程序直接与端点通信。

## 延伸阅读

- [Beyond Logic: USB in a NutShell](https://www.beyondlogic.org/usbnutshell/usb1.shtml)
- [USB 端点类型（Beyond Logic 第 4 章）](https://www.beyondlogic.org/usbnutshell/usb4.shtml)
- [libusb-1.0 API 参考](https://libusb.sourceforge.io/api-1.0/)

## 另请参阅

- [协议配置指南](Protocol-Setup-Guides.md)：原始 USB 的分步设置。
- [故障排除](Troubleshooting.md)：WinUSB、udev 和权限诊断。
- [驱动：UART](Drivers-UART.md)：用于 USB-CDC 虚拟串口。
- [驱动：HID](Drivers-HID.md)：用于 HID 类设备。
- [设备](Devices.md)：所有传输方式的驱动能力汇总。
- [使用场景](Use-Cases.md)：逻辑分析仪、科学仪器和批量端点设备。
