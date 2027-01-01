# Modbus 驱动（扩展功能）

你的 PLC、功率表或仿真器在端口 502 上应答，而你想把它的寄存器放到看板上。SerialAgent 作为 Modbus 主站（master），通过 **Modbus TCP**（以太网）或 **Modbus RTU**（串口）轮询设备，并把每个应答转换成供帧解析器使用的二进制帧。[寄存器映射导入器](Auto-Generating-Projects.md)可以根据厂商的 CSV/XML/JSON 文件构建整个项目。Modbus 是 PLC 和仪表暴露带编号寄存器的方式。如果你的开发板只打印文本行，请改用[串口驱动](Drivers-UART.md)。

Modbus 属于扩展功能，SerialAgent 按开源路线图逐步实现。

## 快速开始

本例从一台 Modbus TCP 服务器读取四个保持寄存器。如果你还没有设备，可以在本机运行任意 Modbus TCP 仿真器（大多数绑定端口 5020）。

1. 在 **Setup（设置）** 面板中，打开 **Connection（连接）** 下拉框并选择 **Modbus**。
2. 保持 **Protocol（协议）** 为 Modbus TCP，**Host（主机）** 为 `127.0.0.1`，**Port（端口）** 为 `5020`。真实设备通常监听 502。
3. 点击 **Configure Register Groups…（配置寄存器组…）** 并添加一个组：Holding Registers（保持寄存器，见下文“四种寄存器表”），起始地址 `0`，**Register Count（寄存器数量）** 为 `4`。
4. 点击 **Connect（连接）**。

现在每次轮询都会产生一个二进制帧 `[slave address, function code, byte count, data...]`，但在有数据集之前看板仍是空的。在项目编辑器中选中数据源，打开其 **Frame Parser（帧解析器）** 选项卡，把解码器设为 **Binary (Direct)**，粘贴类似下面的解析器，并添加四个数据集，每个返回值对应一个。该帧是字节值数组，解析器把每两个数据字节拼成一个 16 位值：

```javascript
function parse(frame) {
  const out = [];
  for (let i = 3; i + 1 < frame.length; i += 2)
    out.push((frame[i] << 8) | frame[i + 1]);
  return out;
}
```

要省去手写解析器，请使用寄存器组对话框中的 **Generate Project（生成项目）**，或 **Import Register Map…（导入寄存器映射…）**（见下文“自动生成”）。解析器细节见[帧解析器脚本](Frame-Parser.md)。

## SerialAgent 如何使用它

如果你想旁听另一条 Modbus RTU 线路上由别的主站发出的轮询而不自己轮询，请使用串口驱动连接并打开[总线监视器](Bus-Monitor.md)。它会列出每个请求和响应，并标出失败的项。

SerialAgent 作为主站（Modbus 客户端）工作。每个连接都有一个从站地址（在 TCP 上称为 Unit ID），其寄存器组默认遵循该地址。任何组都可以指定自己的从站，这就是用一个连接读取共享同一总线的多台设备的方式。

来自[输出控件](Output-Controls.md)的写入以该连接自身的从站的保持寄存器为目标。写入有效载荷是一个大端起始地址，后跟每个寄存器一个 16 位值，因此它涵盖从单个寄存器到 Write Multiple Registers 请求最多可携带的 123 个寄存器。`modbusWriteRegister` 和 `modbusWriteRegisters` 辅助函数（见 [SDK](SerialStudio-SDK.md)）会为你构造该有效载荷。

> **写入会立即到达设备。** 保持寄存器常保存设定值、模式或运行命令，设备会直接按新值动作而不另行询问。在把输出控件接到正在运行的设备上之前，请对照厂商文档核对每个地址和比例。该驱动没有线圈写入：`modbusWriteCoil` 以及为线圈行生成的开关写入的是相同地址处的保持寄存器（见[输出控件](Output-Controls.md)）。

### 配置模型

设置是一个层级结构，全部位于 **Setup** 面板的 **Connection: Modbus** 下：

1. **Protocol（协议）。** Modbus RTU 或 Modbus TCP（默认：TCP）。
   - RTU：**Serial Port（串口）**、**Baud Rate（波特率）**（默认 9600）、**Parity（校验位）**（默认 None）、**Data Bits（数据位）**（默认 8）、**Stop Bits（停止位）**（默认 1）。它们必须与设备匹配。
   - TCP：**Host**（默认 `127.0.0.1`）和 **Port**（默认 5020，本机仿真器常绑定的非特权端口）。真实设备监听 502，所以要改端口。未给端口时，`--modbus-tcp` 命令行参数回退到 502。
2. **Slave Address（从站地址）**（在 TCP 上称为 Unit ID）。两种协议下都是 1 到 247。默认 1。除非寄存器组指定自己的从站，否则就用这个地址。
3. **Register groups（寄存器组）**（**Configure Register Groups…** 按钮）。要读取的每段连续同类型寄存器块对应一个组。每组包含：
   - 寄存器类型（Holding Registers 保持寄存器、Input Registers 输入寄存器、Coils 线圈、Discrete Inputs 离散输入）。
   - 起始地址（0 起始，协议编号，0-65535）。
   - **Register Count（寄存器数量）**，一次请求读取的条目数。对话框对所有类型都接受 1 到 125。通过 API 添加的组，保持寄存器和输入寄存器接受 1 到 125，线圈和离散输入接受 1 到 2000。
   - **Slave Address（从站地址）**，可选。留空则从连接自身的从站读取该组；设为 1 到 247 则从同一总线上的另一台设备读取该块。这就是为什么一对 RS-485 总线（例如地址 1 上的 PLC 和地址 2 上的功率表）可以成为一个连接。每个应答的第一字节都标明发送它的设备，所以帧解析器按这个字节区分设备，而不是靠数帧。
4. **Poll Interval (ms)（轮询间隔）**。SerialAgent 重新启动读取周期的频率。默认 100 ms，钳制在 50-60000 ms。`io.modbus.setPollInterval` 接受 10 及以上，但驱动会把任何小于 50 的值提高到 50。串行线路更慢：9600 波特下读 60 个寄存器仅线路传输时间就要约 140 ms（约 133 字节的往返），还不包括设备处理时间。

在每个轮询周期，SerialAgent 依次读取各组：发送第一组的请求，等待应答，然后进入下一组。每个应答都作为独立的二进制帧按 RTU 布局发布给帧解析器：`[slave address, function code, byte count, data...]`，末尾不附 CRC；TCP 连接也使用相同布局。寄存器数据按大端（高字节在前）到达，而线圈和离散输入数据按打包位到达，最低有效位在前。报告错误的应答不会产生帧。

如果定时器再次触发时应答仍未返回，该周期会被跳过，因此慢从站会降低有效轮询速率，而不是让请求排队。请求在 1000 ms 后超时，重试 3 次。轮询和应答处理是事件驱动的；[线程与时序保证](Threading-and-Timing.md)说明了在哪个线程处理应答。

请配合 **Binary (Direct)** 解码器使用，不设帧分隔符。各组作为独立帧到达，所以手写解析器必须按首字节（从站地址）和功能码区分它们。自动生成的解析器按应答携带的单元、功能码和字节数路由每个应答。见[帧解析器脚本](Frame-Parser.md)。

### 自动生成

如果你的设备有文档化的寄存器映射，请从 [Modbus 映射导入器](Auto-Generating-Projects.md)开始。它读取厂商的 CSV/XML/JSON 文件，并生成寄存器组、数据集和一个完整的 Lua 帧解析器：

1. 在 **Setup** 面板选中 **Connection: Modbus**，点击 **Import Register Map…**。
2. 选择 CSV、XML 或 JSON 文件。
3. 在预览对话框中检查寄存器并确认。这些组会加载到驱动中。

如果没有厂商文件，寄存器组对话框中的 **Generate Project** 按钮可以根据你手动配置的组构建等价项目。

一张映射表可以描述整条总线：`slave` 列把每个寄存器放到对应单元上，于是一个连接就能轮询多台设备，生成的解析器按应答携带的单元、功能码和字节数路由每个应答，而不是按轮询顺序（丢了一个应答也不会让后面的应答错位）。`bit` 行把寄存器中的一位作为 LED Panel 组里的一盏灯暴露出来，`rw` 行变成输出控件，`order` 则固定设备的字顺序。完整列参考见[协议配置指南](Protocol-Setup-Guides.md)。

**写入另一台单元。** 写入有效载荷通常以连接的单元为目标。在它前面加上 `0xFF 0x83 <unit>` 前缀（`[0xFF, 0x83, unit, addr_hi, addr_lo, value_hi, value_lo]`）即可写入同一总线上的另一台设备；SDK 辅助函数把该单元作为可选的最后一个参数，例如 `modbusWriteRegister(0x0010, value, 2)`。任何其他奇数长度的有效载荷都会被拒绝。

**已知限制。** 导入器把连续的同类型寄存器分进一个组，且块超过 125 个寄存器时不会拆分——125 是驱动对寄存器表单次请求读取的上限。生成的超过 125 个寄存器的组会被静默丢弃且从不轮询：它不会出现在 **Configure Register Groups…** 中，其数据集也始终为空。如果厂商寄存器映射中有这么长的连续段，请把它拆成不超过 125 个寄存器的组：可以在导入前改映射文件（把该段列为独立行），也可以在事后通过 **Configure Register Groups…** 修改。

### API 控制

[Socket API](API-Reference.md) 和应用内的 [AI 助手](AI-Assistant.md)通过 `io.modbus.*` 命令域配置此驱动。

| 命令 | 参数 | 取值 |
|---------|-----------|--------|
| `setProtocolIndex` | `protocolIndex` | 0 = RTU，1 = TCP |
| `setSlaveAddress` | `address` | 1-247 |
| `setPollInterval` | `intervalMs` | 10 及以上；驱动把小于 50 的值提高到 50 |
| `setHost`, `setPort` | `host`, `port` | TCP 目标 |
| `setSerialPortIndex`, `setBaudRate`, `setParityIndex`, `setDataBitsIndex`, `setStopBitsIndex` | `portIndex`, `baudRate`, `parityIndex`, `dataBitsIndex`, `stopBitsIndex` | RTU 线路设置 |
| `addRegisterGroup` | `type`, `startAddress`, `count`, `slaveAddress` | `type`：0 = 保持寄存器，1 = 输入寄存器，2 = 线圈，3 = 离散输入；`startAddress`：0-65535；`count`：1-125（线圈和离散输入为 1-2000）；`slaveAddress`：可选，1-247，或填 0 / 省略以跟随连接自身的从站 |
| `removeRegisterGroup` | `groupIndex` | 组列表中的索引 |
| `clearRegisterGroups` | 无 | 移除所有组 |

只读命令：`getConfig`、`listProtocols`、`listSerialPorts`、`listParities`、`listDataBits`、`listStopBits`、`listBaudRates`、`listRegisterTypes`、`listRegisterGroups`。对 AI 助手而言，设置类命令受设备门控：在用户勾选 **Allow device control（允许设备控制）** 之前均被阻止，而且每次调用仍需确认。

逐步设置方法见[协议配置指南](Protocol-Setup-Guides.md)的 Modbus 部分。

## 常见陷阱

以下是 SerialAgent 中 Modbus 驱动最常出问题的地方及修复方法：

| 症状 | 原因 | 解决方法 |
|---------|-------|-----|
| 从站无响应 | 从站地址错误（各厂商不同；1 常见但并非通用），或 RS-485 接线问题。 | 检查 **Setup** 中的 **Slave Address**。A 接 A、B 接 B，总线跨电源域时接上公共地。 |
| 数值差一个寄存器 | PLC 编号与协议编号不一致。“Holding register 40101”的协议地址是 100。 | 输入 0 起始的协议地址。 |
| RTU 上的 CRC 错误 | 接线或终端匹配问题。 | 主干两端都用 120 Ω 电阻端接，并保持支线短促。见[串口驱动](Drivers-UART.md)和[故障排查](Troubleshooting.md)。 |
| 32 位数值不对 | 字序或字节序与解码器不一致。浮点读出 `1.234e-23` 是典型迹象。 | 把原始字节与厂商文档对比，并设置映射表的 `order` 列。 |
| 帧速率低或不规则 | 从站跟不上轮询速率，有应答未决时周期被跳过。 | 调大 **Poll Interval (ms)**；见上文“配置模型”。 |
| TCP 能用但 RTU 不行 | 电缆过长、缺少地线、终端匹配，或适配器在总线空闲时没有偏置电阻。 | 先修电气层；用示波器看线路是最快的检查方法。 |
| 报 "Illegal data address" 且无帧 | 从站存储映射中没有那个寄存器。SerialAgent 丢弃错误应答，所以该组不产生任何输出。 | 对照厂商文档检查组起始地址和 **Register Count**。有些 PLC 只应答其程序配置过的地址。 |

## Modbus 概述

Modbus 是一种请求/响应、主/从协议，用于读写远程设备上的存储位置。主站轮询，从站应答。没有任何流式或推送机制，所以想要连续数据就必须连续轮询。

### 四种寄存器表

每台设备都暴露一块平坦的存储映射，分为四张表：

| 表              | 宽度    | 访问权限 | 典型用途                           |
|--------------------|----------|--------|---------------------------------------|
| **Coils（线圈）**          | 1 位    | 读/写    | 数字量输出（继电器、阀门）      |
| **Discrete inputs（离散输入）**| 1 位    | 只读 | 数字量输入（开关、传感器）    |
| **Input registers（输入寄存器）**| 16 位  | 只读 | 模拟量输入（传感器读数）       |
| **Holding registers（保持寄存器）**| 16 位 | 读/写   | 通用存储（设定值、配置、暂存值） |

厂商会把同一个物理量放在任一种表里，所以请查阅设备手册确定选哪张表。

每张表内的地址从 0 到 65535。厂商用两种方式记录它们：

- **PLC 编号**（1 起始，带表前缀）：保持寄存器 `40001`-`49999`，输入寄存器 `30001`-`39999`，依此类推。
- **协议编号**（0 起始，无前缀）：每张表 `0`-`65535`。

线路上的 Modbus 使用协议编号，SerialAgent 也一样。PLC 编号中的保持寄存器 `40100` 在协议编号中是 *地址 99*，而这个差一错误是最常见的 Modbus 调试问题。

### 功能码

每个请求都携带一个单字节功能码：

| 代码 | 功能 | 涉及的表 |
|------|----------|-------------------|
| 1    | Read Coils（读线圈） | 线圈 |
| 2    | Read Discrete Inputs（读离散输入） | 离散输入 |
| 3    | Read Holding Registers（读保持寄存器） | 保持寄存器 |
| 4    | Read Input Registers（读输入寄存器） | 输入寄存器 |
| 5    | Write Single Coil（写单线圈） | 线圈 |
| 6    | Write Single Register（写单寄存器） | 保持寄存器 |
| 15   | Write Multiple Coils（写多线圈） | 线圈 |
| 16   | Write Multiple Registers（写多寄存器） | 保持寄存器 |

还存在其他功能码（组合读写、文件记录、诊断）。寄存器组发出代码 1 到 4。

### 多寄存器数据类型

一个 Modbus 寄存器是 16 位。更宽的类型跨连续寄存器：

- `uint32`、`int32`、`float32`：2 个寄存器（4 字节）。
- `uint64`、`int64`、`float64`：4 个寄存器（8 字节）。

字节序和字顺序因设备而异：

| 名称 | `order` 值 | 寄存器 A | 寄存器 B |
|------|---------------|------------|------------|
| 大端（默认） | `abcd` | `0x1234` | `0x5678` |
| 字交换（Word swap） | `cdab` | `0x5678` | `0x1234` |
| 每个寄存器内字节交换 | `badc` | `0x3412` | `0x7856` |
| 完全倒序 | `dcba` | `0x7856` | `0x3412` |

表中展示了 `0x12345678` 如何落入两个寄存器；厂商文档说明你的设备使用哪种顺序。寄存器映射导入器假定大端（`order` 单元格为空）。映射表可以用 `order` 列按条目声明另一种顺序，生成的解析器会在解码前把它还原。

### RTU 与 TCP 对比

Modbus RTU 运行在 RS-232 或 RS-485 上，附加 CRC-16，从站地址为 1 到 247（0 为广播）。Modbus TCP 运行在以太网上，不需要 CRC；它的 **Unit ID** 等于从站地址，用于选择 TCP 转 RTU 网关后面的目标。SerialAgent 对两者都发出相同 RTU 布局的帧。

## 另请参阅

- [Modbus（维基百科）](https://en.wikipedia.org/wiki/Modbus)和 [modbus.org](https://modbus.org/)：协议本身。
- [协议配置指南](Protocol-Setup-Guides.md)：逐步配置 Modbus。
- [设备](Devices.md)：所有传输方式的驱动能力汇总。
- [通信协议](Communication-Protocols.md)：所有受支持传输方式概述。
- [使用场景](Use-Cases.md)：工业监控和 PLC 集成示例。
- [网络驱动](Drivers-Network.md)：TCP 传输细节。
- [CAN 总线驱动](Drivers-CAN-Bus.md)：另一种主要的工业协议。
