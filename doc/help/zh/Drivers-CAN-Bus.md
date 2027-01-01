# CAN 总线驱动（扩展功能）

你的 CAN 适配器插在汽车、电机控制器或两块开发板上，你希望把总线上的数值显示在仪表盘上。CAN 总线驱动从总线读取帧并交给 Serial Studio。如果你手头有说明各信号含义的 DBC 文件，甚至可以完全跳过手写解析器。

使用该驱动需要 CAN 适配器（或带收发器的 CAN 开发板）以及一条活跃的总线。只会调用 `Serial.println` 的 Arduino 或 ESP32 是 UART 设备而不是 CAN 设备，那种情况请使用 [UART 驱动](Drivers-UART.md)。

CAN 总线驱动属于扩展功能，SerialAgent 按开源路线图逐步实现。

## 快速上手

1. 打开设置面板（左侧边栏），在顶部的连接（Connection）下拉框中选择 **CAN Bus**。
2. 选择与你的适配器匹配的 **CAN Driver**（见下表）。
3. 选择 **Interface（接口）**，然后把 **Bitrate（波特率）** 设为总线当前运行的速率。如果接口列表为空，说明 Serial Studio 没有看到适配器：参见下文“常见问题”。在 Linux SocketCAN 上，需要先把接口启用（见下文“设置项”）。
4. 在 CAN Bus Setup 面板中，点击 **Import DBC File…** 并选择你的 `.dbc` 文件。DBC 文件是车辆或设备厂商提供的一种文本文件，标明了 CAN 报文中每个信号的含义（见下文“DBC：信号数据库”）。Serial Studio 会根据它生成项目（见 [自动生成项目](Auto-Generating-Projects.md)）。
5. 连接。

如果没有 DBC 文件，跳过第 4 步并手写解析器（见下文“帧解析”）。暂时没有硬件？把 CAN Driver 选为 `virtualcan` 并勾选 **Loopback（回环）**，即可在没有适配器的情况下试用驱动。

| 你的适配器 | CAN Driver |
|------------|------------|
| Linux 内置或 USB 适配器 | `socketcan` |
| CANable 及其他 gs_usb 设备 | `canable_gsusb` |
| 串口（slcan）适配器 | `slcan` |
| Seeed / Waveshare USB-CAN Analyzer | `seeed_usbcan` |
| PEAK PCAN | `peakcan` |
| CSS Electronics CANsub（USB 或以太网） | `CANsub` |
| 无硬件，仅测试 | `virtualcan` |

Qt 自带的插件还提供 `vectorcan`、`systeccan` 和 `tinycan`。三个 Serial Studio 自有后端（`canable_gsusb`、`slcan`、`seeed_usbcan`）直接与适配器通信，不需要厂商 SDK；而 PCAN、Vector、SysTec 和 Tiny-CAN 插件需要安装厂商驱动。`CANsub` 插件随 Serial Studio 一并提供于 Windows、macOS 和 Linux，无需驱动。首次刷新其接口列表预计耗时约两秒，因为它正在网络中搜索设备。

## CAN 基础

理解三个概念就足以使用此驱动。

- **仲裁 ID（Arbitration ID）。** 标识报文本身，而不是目的地。11 位称为“标准帧”，29 位称为“扩展帧”。当两个节点同时发送时，数值较小的 ID 胜出，因此 ID 越小优先级越高。你的解析器通过比较 ID 挑出想要的报文。
- **数据（Data）。** 经典 CAN 为 0 到 8 字节，CAN FD 最多 64 字节。字节含义由厂商定义，因此要知道报文 `0x7E8` 的第 3 个字节是什么意思，需要查 DBC 文件或 OEM 规范。帧通过 DLC（数据长度码，data length code）字段携带字节数。
- **波特率（Bit rate）。** 总线上每个节点必须使用相同速率，例如 125 kbps、250 kbps、500 kbps 或 1 Mbps。CAN FD 为每帧的数据阶段增加了第二个更快的速率以及最多 64 字节的载荷，而仲裁阶段仍保持较慢速率。

### DBC：信号数据库

**DBC**（CAN Database，CAN 数据库）文件描述报文内部字节的意义。一个典型条目：

```
BO_ 256 EngineData: 8 ECU
 SG_ EngineRPM : 0|16@1+ (0.25,0) [0|16383] "rpm" Dashboard
 SG_ ThrottlePosition : 16|8@1+ (0.392,0) [0|100] "%" Dashboard
 SG_ EngineTemp : 24|8@1+ (1,-40) [-40|215] "°C" Dashboard
```

它声明了报文 ID 为 256（`0x100`），长度 8 字节，由 `ECU`（发送设备）发送，`Dashboard` 接收。该报文包含三个信号：

- **EngineRPM** 起始于比特 0，宽 16 位，小端字节序，无符号，系数 0.25，偏移 0，范围 0-16383，单位 rpm。
- **ThrottlePosition** 起始于比特 16，宽 8 位，系数 0.392，偏移 0，单位 %。
- **EngineTemp** 起始于比特 24，宽 8 位，系数 1，偏移 -40，单位 °C。

Serial Studio 的导入器读取该文件并生成项目（见 [自动生成项目](Auto-Generating-Projects.md)）。带有 `VAL_` 值表且缩放为简单形式（系数 1、偏移 0）的信号，导入时会带着这些描述作为 [标签](Project-Editor.md)，这样一个挡位信号在仪表盘上显示为名称，而其曲线图仍保持数值。

## 设置项（扩展功能）

在设置面板的连接（Connection）下拉框中选择 **CAN Bus** 时，会出现以下字段。在检测到接口之前，除 **CAN Driver** 以外的所有项均隐藏。

| 设置项 | 作用 | 默认值 |
|--------|------|--------|
| **CAN Driver** | 使用哪个 CAN 后端（见上文“快速上手”中的驱动表）。 | 第一个可用项 |
| **Interface** | 该后端内使用哪个物理接口，例如 `can0` 或 `PCAN_USBBUS1`。 | 第一个可用项 |
| **Bitrate** | 必须与总线完全一致。可选择预设值（10、20、50、100、125、250、500、800 kbps 或 1 Mbps），或以 bit/s 为单位输入自定义值。 | 500000 bit/s |
| **Flexible Data-Rate** | 是否使用 CAN FD 帧格式。当接口不支持 FD 时呈灰色不可选，提示“The selected adapter does not support CAN FD”。 | 关 |
| **Data Bitrate** | CAN FD 数据阶段速率。仅在 **Flexible Data-Rate** 开启时显示。预设值为 1、2、4、5 和 8 Mbps。 | 2000000 bit/s |
| **Loopback** | 将发送的帧回显给应用（自接收）。 | 关 |
| **Listen-Only** | 只听监控：只接收帧，不应答也不发送。仅由 `canable_gsusb` 后端实际应用；见下文“Listen-Only（只听）支持”。 | 关 |
| **Multi-Frame Reassembly** | 在解析前将 J1939 传输协议和 ISO-TP 的多帧报文拼接为一个长帧。见下文“多帧重组”。 | 关 |
| **DBC Database** | **Import DBC File…** 根据信号数据库生成项目（见 [自动生成项目](Auto-Generating-Projects.md)）。 | 无 |

该驱动在主线程上运行，由 Qt 异步 I/O 通过信号投递帧；参见 [线程与计时保证](Threading-and-Timing.md)。

在 Linux SocketCAN 上，必须在 Serial Studio 连接*之前*从终端启用接口：

```sh
sudo ip link set can0 type can bitrate 500000
sudo ip link set up can0
```

对于 CAN FD，这里的 `dbitrate` 与 **Data Bitrate** 默认值对应：

```sh
sudo ip link set can0 type can bitrate 500000 dbitrate 2000000 fd on
sudo ip link set up can0
```

### Listen-Only（只听）支持

只有 `canable_gsusb` 后端会把适配器设为只听模式。`slcan`、`seeed_usbcan` 以及 Qt 插件后端（`socketcan`、`peakcan`、`vectorcan`、`systeccan`、`tinycan`）无论如何勾选该复选框，都会以正常模式打开适配器，因此它会应答总线上的每一帧。在 Linux SocketCAN 上，请在接口本身设置只听模式：`sudo ip link set can0 type can bitrate 500000 listen-only on`。注意该复选框也不会阻止发送：输出控件、动作和脚本仍然可以发送帧。

> **连接到运行着设备的总线。** 处于正常模式的适配器是总线上的一个节点。如果波特率设置错误，它会把正常流量标记为错误并发出错误帧，这可能把其他节点推入错误被动（error-passive）或总线关闭（bus-off）状态，导致机器停机。请先确认波特率；只想旁观时，请使用确实会应用 Listen-Only 的后端；并把每一个会发送帧的输出控件、动作和脚本都视为发往该设备的命令。

### 帧解析

Serial Studio 把每个接收到的 CAN 帧作为二进制字节数组发布给帧解析器。

| 帧类型 | 布局 | 填充至 |
|--------|------|--------|
| 标准帧（11 位） | `[ID_hi, ID_lo, DLC, payload...]` | 11 字节 |
| 扩展帧（29 位） | `[0x80 \| (ID >> 24 & 0x1F), ID23..16, ID15..8, ID7..0, DLC, payload...]` | 13 字节 |

首字节的第 7 位标记扩展帧。该字节只有低 5 位承载 ID 比特，因此 29 位 ID 按 5 + 8 + 8 + 8 拆分。发送时使用相同的布局：你写出帧头与载荷字节，由驱动组装成 CAN 帧。

要在 `parse(frame)` 中接收这些原始字节，请打开项目编辑器，将数据源的 **Frame Detection（帧检测）** 设为 **No Delimiters（无分隔符）**，并将其 **Data Conversion（数据转换）** 设为 **Binary (Direct)**（项目文件中为 `decoder: 3`）。一个标准帧 `01 00 08 11 22 ...` 表示 ID 为 `0x100`、8 个数据字节、第一个数据字节为 `0x11`：

```js
function parse(frame) {
  const id  = ((frame[0] & 0x07) << 8) | frame[1];
  const dlc = frame[2];
  if (id !== 0x100 || dlc < 1)
    return [];
  return [frame[3]];
}
```

第一个字节保存 ID 的第 10 到第 8 位，所以用 `0x07` 掩码。返回的数组成为数据集 1，你需要在项目编辑器中添加它。

在从 DBC 导入的项目中，自动生成的解析器是一个基于 DBC 构建的 Lua 帧解析器。它采用声明式的逐报文规范加通用解码器，按 CAN ID 分发，在文档给定的比特偏移处提取每个信号，应用系数与偏移，并把数值发布到对应的数据集。导入的数据源默认使用 Lua 平台。如果你手动构建项目，也可以用 Lua 或 JavaScript 编写分发逻辑；参见 [帧解析器脚本](Frame-Parser.md)。

### 多帧重组

高级功能：除非你的报文超过 8 字节，否则可跳过本节。诊断回复往往长于 8 字节，会分片到达。经典 CAN 帧最多携带 8 个数据字节，CAN FD 为 64 字节，因此传输更长报文的协议会把它拆分到多帧中。J1939-21 先用 `TP.CM` 数据包（PGN `0xEC00`）宣告一次传输，再以 `TP.DT` 数据包（PGN `0xEB00`）流式发送主体。ISO-TP（ISO 15765-2，UDS 和 OBD-II 底层的传输层）则先发送 FirstFrame，随后发送多个 ConsecutiveFrames。若想在帧解析器中解码二者，就得自己在帧与帧之间维护会话状态。

在设置面板中勾选 **Multi-Frame Reassembly**（扩展功能，CAN 总线驱动），改由驱动完成这项工作。该选项默认关闭，因为在不说 J1939 协议的总线上解析 J1939 传输参数组，会把普通流量合成为人为的长帧。开启后，它只认领两类流量：

- **J1939**：参数组为 `TP.CM` 或 `TP.DT` 的扩展（29 位）帧。
- **ISO-TP**：ISO 15765-4 诊断标识符（11 位 `0x7E0` 至 `0x7EF`，29 位 `0x18DAxxyy` 和 `0x18DBxxyy`），且仅当载荷第一个半字节（nibble）是多帧 PCI 时。SingleFrame 会原样到达解析器。

总线上其他所有内容都完全按照未开启该选项时的样子发布。

一条完整报文以一个扩展格式帧到达，其 DLC 字节为 `0xFF`，作为重组载荷的标记：`[0x80|ID28..24, ID23..16, ID15..8, ID7..0, 0xFF, payload...]`。载荷整体附加，因此重组帧的长度超过原始扩展帧的 13 字节（见上文“帧解析”），且不受 64 个数据字节上限约束。对于 J1939，标识符由本次传输的优先级、PGN 和源地址重建；对于 ISO-TP，标识符就是该会话到达时使用的标识符。时间戳取报文**第一个**数据包的捕获时间，而不是完成重组的那个分片的时间，因此一次长传输的日期按它的开始时刻计算。

重组是只读的。FlowControl（流控）帧会被消费而绝不发出；J1939 会话在收到宣告时即开启，不会等待 Serial Studio 永远不会发送的 CTS。正因如此，当你搭线监听另外两个节点之间的总线时，此功能依然有效。

各项限制是固定的。超出任一限制的会话会被整体丢弃并计数，绝不会截断成一条解了一半的报文：

| 限制项 | 数值 |
|--------|------|
| 并发会话数（每种协议） | 16 |
| J1939 传输大小 | 1785 字节，255 个数据包 |
| ISO-TP 报文大小 | 4095 字节 |
| 距上一个分片的会话超时 | 750 ms |

`io.canbus.getConfig` 会报告当前状态和分协议计数器（`completed`、`timeouts`、`aborted`、`malformed`、`sizeOverruns`、`sequenceErrors`、`sessionOverruns`）。要同时清除计数器和任何收集到一半的会话，取消勾选 **Multi-Frame Reassembly** 再重新勾选即可。参见 [API 参考](API-Reference.md)。

### API 控制

`io.canbus.*` 命令仅在启用 API 服务器时可用（默认关闭，端口 7777）。 [套接字 API](API-Reference.md) 和应用内 [AI 助手](AI-Assistant.md) 通过这些命令配置此驱动。

| 命令 | 参数 | 说明 |
|------|------|------|
| `setPluginIndex` | `pluginIndex` | `listPlugins` 中的索引。 |
| `setInterfaceIndex` | `interfaceIndex` | `listInterfaces` 中的索引。 |
| `setBitrate` | `bitrate` | 单位 bit/s。小于 10000 的值会被读作 `listBitrates` 中的索引，而不是速率。 |
| `setCanFd` | `enabled` | 开启或关闭 Flexible Data-Rate。 |
| `setDataBitrate` | `dataBitrate` | CAN FD 数据阶段速率。 |
| `setLoopback` | `enabled` | 开启或关闭回环（Loopback）。 |
| `setListenOnly` | `enabled` | 开启或关闭只听模式（Listen-Only）。 |

只读命令：`getConfig`、`listPlugins`、`listInterfaces`、`listBitrates`、`getInterfaceError`。多帧重组在 API 中没有设置接口，请在设置面板中勾选，然后从 `getConfig` 读回 `tpReassembly` 及其计数器。对于 AI 助手，这些设置命令受设备控制门槛保护：在用户勾选 **Allow device control（允许设备控制）** 之前一律被阻止，且每次调用仍需确认。

分步设置说明见 [协议设置指南](Protocol-Setup-Guides.md) 的 CAN Bus 章节。

## 常见问题

| 现象 | 原因 | 解决方法 |
|------|------|----------|
| 收不到任何帧 | 波特率不匹配。每个节点的速率必须一致；例如总线是 250 kbps 而设成 500 kbps 之类的错误，会导致一片死寂或只有错误帧。 | 与总线负责人核对速率或查阅设备文档，并用 CAN 分析仪（PCAN-View、`candump`、BusMaster）确认总线上确实有流量。 |
| 只有错误帧 | 终端电阻缺失或不正确。 | 一条 CAN 总线需要在主干物理两端各接一个 120 Ω 终端电阻，不能多也不能少——第三个电阻并不是多一层保障。在总线断电状态下测量 CAN-H 与 CAN-L 之间的电阻，应约为 60 Ω。其他数值都指向接线问题。 |
| 接口未列出（Linux） | 内核模块未加载。 | 运行 `ip link show can0`；如果不存在，运行 `sudo modprobe can_dev`；测试虚拟 CAN 再运行 `sudo modprobe vcan`。 |
| 接口无法启用（Linux） | `ip link set` 需要 root 权限或 `CAP_NET_ADMIN`。打开一个已配置好的 SocketCAN 接口不需要特权。 | 先用 `sudo` 把接口启用一次，再以普通用户身份连接。对于 `slcan` 等串口适配器，用户必须有权打开串口设备（Debian 系发行版上的 `dialout` 组）。 |
| DBC 导入后数值不对 | 信号的字节序错误。DBC 支持同一报文内混用 little-endian（Intel）和 big-endian（Motorola）；手动编辑的 DBC 若写错字节序，得到的数值看起来就像被乘了系数或加了固定偏移。 | 在 DBC 中更正字节序后重新导入。 |
| 复用（MUX）信号无法解码 | 不支持扩展复用（`SG_MUL_VAL_`、`SwitchAndSignal` 中间信号、取值范围）；这些信号会被跳过，导入后对话框会报告跳过的数量。简单复用可用：导入器按 `MultiplexorSwitch` 的值对每个复用信号设门控，并将数据集命名为 `Foo (mux 3)`。 | 把数据源切换为 Lua 或 JavaScript 帧解析器并手动解码。 |
| 长报文以碎片形式到达 | 长于单帧的诊断响应和 J1939 传输，会以独立的 `TP.DT` 或 ConsecutiveFrame 载荷到达解析器。 | 勾选 **Multi-Frame Reassembly**。拼接后的报文会作为一个携带 `0xFF` DLC 标记的帧到达，针对原始帧编写的解析器需要按该字节分支处理。 |
| CAN FD 帧被丢弃 | 总线、适配器和 Serial Studio 必须都处于 CAN FD 模式，而且仅支持经典 CAN 的节点会对 FD 帧报错。 | 只有当所有节点都支持 FD 时才打开 **Flexible Data-Rate**；否则保持关闭并将适配器设为经典模式。 |
| 找不到 PCAN/Vector/SysTec 驱动（Windows） | 厂商驱动和运行时是需要单独安装的组件；Qt 的 CAN 插件只是一层封装。 | 安装厂商驱动。CANable、slcan 和 Seeed/Waveshare 后端是例外：Serial Studio 直接与这些适配器通信。 |

## 延伸阅读

- [CAN Bus Explained: A Simple Intro (CSS Electronics)](https://www.csselectronics.com/pages/can-bus-simple-intro-tutorial)

## 另请参阅

- [自动生成项目](Auto-Generating-Projects.md)：DBC 文件导入。
- [协议设置指南](Protocol-Setup-Guides.md)：分步 CAN 设置。
- [帧解析器脚本](Frame-Parser.md)：用于手动编辑自动生成的解析器。
- [故障排除](Troubleshooting.md)：波特率、终端电阻与适配器检测问题的诊断。
