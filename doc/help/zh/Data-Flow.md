# SerialAgent 中的数据流

## 概述

你的开发板打印 `23.5,1013` 并跟一个换行符。SerialAgent 读取这些字节，找到行尾，把它拆成两个数值并画成曲线。一帧（frame）是设备发来的一条完整消息，通常就是一行。如果仪表盘一直是空的，说明字节卡死在了六个阶段中的某一个，文末的数据流故障排除表将各种现象与这些阶段对应起来。

## 流水线

下图展示了数据如何从硬件流向仪表盘的各个控件，以及可选的导出路径。转换（Transforms）和变量（Variables）在第 4 阶段帧构建器（Frame Builder）内部运行。

```mermaid
flowchart TD
    A["1 Device"] -->|bytes| B["1 Driver"]
    B --> C["2 Input Buffer"]
    C --> D["3 Frame Reader"]
    D --> E["4 Frame Builder"]
    E --> T["4 Transforms &<br/>Variables"]
    T --> F["5 Dashboard"]
    T -->|export| G["6 CSV · MDF4 · Historian · InfluxDB"]
```

## 第 1 阶段：设备与驱动

对于 Arduino 或 ESP32，在设置面板中选择 UART（串口），并将波特率设为与 `Serial.begin()` 一致。UART、TCP、UDP、WebSocket、HTTP 和 Bluetooth LE 是基础驱动。音频输入、Modbus RTU/TCP、CAN 总线、MQTT、USB、HID、Process I/O 以及工业协议客户端（OPC UA、西门子 S7、EtherNet/IP、IEC 60870-5-104）属于扩展功能，SerialAgent 按开源路线图逐步实现。完整列表见[设备](Devices.md)。

选定的驱动从操作系统接收字节并交给输入缓冲区。它本身不做任何解析，唯一职责是搬运原始字节。

## 第 2 阶段：输入缓冲区

每个数据源在驱动与帧读取器之间都有一个 1 MB 的输入缓冲区。当设备发送速度短暂快于电脑读取速度时，它用来吸收突发流量。如果缓冲区被填满，SerialAgent 会丢弃溢出的字节、对其计数并写入一条警告日志（每 5 秒最多一次），因此丢失的数据会表现为缺帧。在项目文件模式下使用“无分隔符”（No Delimiters）时，数据块会绕过该缓冲区。

## 第 3 阶段：帧读取器

帧读取器扫描输入缓冲区以寻找帧边界，并提取完整的帧。快速绘图模式无需设置，预期每帧是一行以换行符结尾的文本。在项目文件模式下，你在[项目编辑器](Project-Editor.md)中选择检测模式和分隔符。共有五种检测模式：

| 模式 | 帧边界判定方式 |
|------|----------------|
| End Delimiter Only（仅结束分隔符） | 以结束标记为准；结束标记之前的所有内容即为一帧。 |
| Start + End Delimiter（起始 + 结束分隔符） | 先遇到起始标记，再遇到结束标记；两者之间的内容即为一帧。 |
| Start Delimiter Only（仅起始分隔符） | 以连续出现的起始标记为界；一帧从当前起始标记延续到下一个起始标记。 |
| No Delimiters（无分隔符） | 不检测边界。所有数据直接透传，交由处理带长度前缀或自定界协议的帧解析脚本处理。 |
| Fixed Length（固定长度） | 按 N 字节计数切分。可选的 Header（帧头）和 Body（帧体）规则可在丢失字节后帮助读取器重新对齐；见[项目编辑器](Project-Editor.md)。 |

帧读取器还可以校验校验和（checksum），你可在项目编辑器中按数据源进行选择（默认为不校验）。支持的算法有 `XOR-8`、`MOD-256`、`CRC-8`、`CRC-16`、`CRC-16-MODBUS`、`CRC-16-CCITT`、`Fletcher-16`、`CRC-32` 和 `Adler-32`。通过校验的帧会进入帧构建器；校验失败的帧会被丢弃。

## 第 4 阶段：帧构建器

帧构建器根据当前运行模式，把每一帧完整数据转换成由分组和数据集组成的结构化记录。

### 快速绘图模式

在 **Device Setup** 面板中将 **Operation Mode** 设为“Quick Plot (Auto-Detected Format)”。你不需要项目文件。如果你有一块正在打印逗号分隔数值的 Arduino，就从这里开始：选择该模式、点击连接，数值就会显示为曲线。帧构建器会执行以下步骤：

1. 按检测到的格式（逗号、分号、制表符、空格、`名称:数值` 或 JSON）拆分该行。
2. 如果第一行全是文本，且字段数与后续数据行相同，就把它用作列标题。
3. 自动生成数值表格（Data Grid 分组）以及每个通道的曲线（Multi-Plot 分组）。
4. 将数值分配给自动创建的数据集。

### 项目文件模式

在 **Device Setup** 面板中将 **Operation Mode** 设为“Parse via Project File”。用 JavaScript 拆分一个逗号分隔行只需一行代码，你在[项目编辑器](Project-Editor.md)中把它填入该数据源的帧解析器：

```javascript
function parse(frame) { return frame.split(","); }
```

随后帧构建器会执行以下步骤：

1. 应用配置的解码器（Plain Text (UTF-8)、Hexadecimal、Base64 或 Binary (Direct)），将原始字节转换成可供解析的形式。
2. 调用数据源脚本引擎（Lua 或 JavaScript；见[帧解析器脚本编写](Frame-Parser.md)）中的 `parse(frame)` 函数。使用内置（Built-In）解析器模板时跳过脚本执行。
3. 函数返回一个数值列表（多帧输出时返回二维列表）。
4. 按 Frame Index（帧索引）将返回的数值映射到各个数据集。
5. 扩展功能（SerialAgent 按开源路线图逐步实现）：对每个数据集应用其可选的 `transform(value)` 函数，将原始值转换为工程值。排序规则见[数据集数值转换](Dataset-Transforms.md)，共享常量见[变量](Variables.md)。
6. 用填充完毕的数据集数值构建最终帧。计算数据集（没有 Frame Index 的数据集）完全在此步由各自的转换函数生成。

帧以小批次的形式送达仪表盘和导出模块：在每次显示刷新周期或攒满 64 帧（连续流为 4096 个样本）时刷新发送，以先到者为准。没有任何一帧会被跳过，分批只影响数据交付的分组方式。

### 多源项目（扩展功能）

多设备项目属于扩展功能（SerialAgent 按开源路线图逐步实现）。每台设备（数据源）独立解析，拥有各自的帧读取器和相互隔离的脚本引擎，各数据源的帧也独立发布到仪表盘。参见[线程与定时保证](Threading-and-Timing.md)。

## 第 5 阶段：仪表盘

仪表盘在新数值到达时用它们更新所有活动控件。时间序列控件（曲线、FFT、GPS 轨迹）会把新样本追加到固定长度的历史记录中，并在历史记录满后丢弃最老的样本。

默认情况下控件每秒最多重绘 60 次。打开 **Preferences（偏好设置）→ Plotting（绘图）** 设置 **UI Refresh Rate (Hz)**（1 至 240），或通过 API Server 调用 `dashboard.setFps`。调大可使动画更流畅，调小可降低 CPU 和 GPU 负载。每一帧到达的数据仍会被处理和导出，只有重绘频率受到限制。

## 第 6 阶段：导出（可选并行路径）

当 CSV 导出、MDF4 导出、Historian（历史数据库）或 InfluxDB 导出开启时，每一帧也会交给一个导出工作线程。每个工作线程在后台写入，因此磁盘和网络 I/O 永远不会阻塞仪表盘。

| 目标 | 功能级别 | 输出内容 |
|------|----------|----------|
| CSV | 基础 | 每个会话一个文件，路径为 `Documents/Serial Studio/CSV/<项目标题>/<yyyy-MM-dd_HH-mm-ss>.csv`（项目无标题时文件夹名为 `Untitled`）。在设置面板的 **Data Export** 下通过 **CSV Spreadsheet** 开启。见 [CSV 导出与回放](CSV-Export-Playback.md)。 |
| MDF4 | 扩展功能 | 适合汽车和高采样率工作流的二进制测量文件。见 [MDF4](MDF4.md)。 |
| Historian | 扩展功能 | 按项目保存的 SQLite 数据库文件，包含每一帧、原始字节和表格快照，可浏览、打标签和回放。见 [Historian](Historian.md)。 |
| InfluxDB 2.x | 扩展功能 | 将实时样本写入一个 bucket（存储桶）。见 [InfluxDB](InfluxDB.md)。 |

API Server 是另一条独立路径。它默认关闭，可在偏好设置中通过 **Enable API Server** 启用。启用后，它会把每一帧序列化为 JSON，通过 TCP 7777 端口发送给已连接的客户端。8888 端口上的 gRPC 服务器只在 API Server 启用时运行。参见 [API 参考](API-Reference.md)。

## 数据流故障排除

| 现象 | 可能原因与解决方法 |
|------|--------------------|
| 控制台没有数据 | 检查设置面板中的驱动设置：串口、波特率、IP 地址或 BLE 特征。 |
| 数据乱码 | 波特率不对、解码器不对（在项目编辑器中设置）或分隔符不匹配。打开控制台，将原始输出与你预期的格式对比。 |
| 帧不完整 | 分隔符不匹配。如果设备发送 `\r\n` 而你只配置了 `\n`（或反过来），切出来的帧就会被截断或带多余字符。对照控制台原始输出检查配置的分隔符。 |
| 控制台有数据，但仪表盘为空或不更新 | 检查 Device Setup 面板中的 **Operation Mode**，以及分隔符是否与设备发送的一致。在项目文件模式下，检查每个数据集的 Frame Index 是否与 `parse()` 返回数组中的位置对应（索引 1 表示第一个元素），并确认解析器返回了有效的数组。 |
| 某个控件卡住不动，但不是空白 | 当一帧返回的元素个数少于数据集索引所需的数量时，数据集保留上一次的值。说明解析器在某些帧返回了更短的数组。 |
| 未打开仪表盘却 CPU 占用很高 | 过短或易误匹配的噪声分隔符（例如单个 `\n`）可能出现在有效载荷字节内部，切出大量极小的碎帧。请使用更长的起止标记或启用校验和。 |
| 仪表盘动画卡顿或 CPU 占用高 | 在 **Preferences → Plotting** 下调整 **UI Refresh Rate (Hz)**：调大更流畅，调小减少重绘开销。无论怎么调都不会丢失输入数据。 |
| 导出文件为空 | 导出只在设备连接时写入数据，且文件在收到第一帧时才创建。请先连接再开启导出，或在连接前就开启导出。 |

## 另请参阅

- [快速上手](Getting-Started.md)：首次配置与快速绘图教程。
- [运行模式](Operation-Modes.md)：快速绘图与项目文件模式。
- [项目编辑器](Project-Editor.md)：配置帧解析与仪表盘布局。
- [帧解析器脚本编写](Frame-Parser.md)：完整的 Lua 与 JavaScript 解析器参考。
- [数据集数值转换](Dataset-Transforms.md)：逐数据集的标定、滤波和单位换算。
- [故障排除](Troubleshooting.md)：常见问题解决方法。
- [线程与定时保证](Threading-and-Timing.md)：各阶段运行在哪个线程上，以及有哪些定时保证。
- [采集流水线](Data-Hotpath.md)：面向高级用户和插件作者的本流水线技术深入剖析。
