# 项目编辑器

## 概述

你的开发板每秒打印一次 `23.5,45.2,1013`。在项目编辑器里，你告诉 SerialAgent 这三个值分别是温度、湿度和压力，以及由哪个控件绘制每个值。如果你只想不做项目就快速画个图，请使用[快速绘图](Operation-Modes.md)，它完全不需要编辑器。

要打开编辑器，请点击主工具栏上的项目编辑器按钮（或设置面板中的扳手按钮）。更改会立即应用到当前打开的项目，**Save（保存）** 会把它们写入 `.ssproj` 文件，该文件是 JSON 格式。一个项目包含三样东西：数据结构（分组和数据集）、如何从字节流切出帧并解析它们，以及看板可以向设备发回的动作（命令）。

## 快速开始：Arduino CSV

一个 sketch（Arduino 草图）每次测量打印一行逗号分隔的数据：

```cpp
void setup() {
  Serial.begin(9600);
}

void loop() {
  Serial.println(String(t) + "," + String(h) + "," + String(p));
  delay(1000);
}
```

这一行就是一个**帧（frame）**，其中每个逗号分隔的值是一个**数据集（dataset）**。数据集位于**分组（group）**中。数据集的 **Frame Index（帧索引）** 是它的值在这一行中的位置，从 1 开始计数。由于新项目已经预期按换行符结尾、逗号分隔的文本，解析方面你什么都不用改。

1. 点击工具栏中的 **New（新建）**，然后选中项目根节点并设置 **Project Title（项目标题）**。
2. 点击 **Group（分组）** 添加一个分组，并设置其 **Group Title（分组标题）**（例如 "Environment"）。
3. 选中该分组，点击 **Dataset（数据集）** 三次。把它们命名为 Temperature（温度）、Humidity（湿度）和 Pressure（压力）。编辑器按你添加的顺序给它们分配帧索引 1、2、3，正好对应草图打印的那一行的顺序。
4. 在每个数据集上，把 **Enable Plot Widget（启用绘图控件）**（是/否选择器）设为 **Yes（是）**。
5. 在设置面板中，把 **Operation Mode（运行模式）** 设为 "Parse via Project File"（通过项目文件解析），选择串口和与草图相同的波特率（9600），然后点击 **Connect（连接）**（见 [UART 驱动](Drivers-UART.md)）。看板会为每个数据集显示一个 Plot 控件。

想看已完成的项目，请使用主工具栏上的 **Examples（示例）** 按钮（见下文“保存和加载”）。所有字段都在后续各节中说明。

## 界面布局

编辑器窗口有三个区域：顶部的工具栏、左侧的树视图和右侧的属性面板。

### 工具栏

文件操作按钮在左边。它们之后全是“添加”按钮，按各自创建的对象分组。

- **New / Open / Save / Save As（新建 / 打开 / 保存 / 另存为）。** 文件操作。**Save**（Ctrl+S / Cmd+S）把项目写入磁盘；**Open** 加载已有的 `.json` 或 `.ssproj` 文件。
- **Protobuf。** 从 Protocol Buffers（`.proto`）架构生成项目。所有构建均可用；它能生成的扩展控件在 SerialAgent 中按开源路线图逐步实现。见[自动生成项目](Auto-Generating-Projects.md)。
- **Restore（恢复）。** 恢复最近的自动快照。见[备份与恢复](Backup-Recovery.md)。
- **Lock（锁定）。** 设置密码并锁定编辑器。见[项目锁定](Project-Lock.md)。
- **Add Device（添加设备，扩展功能）。** 为多设备项目添加另一台设备。
- **Output / Action / Slider / Toggle / Knob / Text Field / Button（输出 / 动作 / 滑块 / 开关 / 旋钮 / 文本框 / 按钮）。** 添加一个[输出控件](Output-Controls.md)面板或一个[动作](Actions.md)。
- **Dataset / Plot / FFT Plot / Gauge / Bar / Compass（数据集 / 绘图 / FFT 绘图 / 仪表 / 柱状图 / 罗盘）。** 向选中的分组添加一个数据集，并预先配置好对应控件。没有 Meter 按钮；请添加 Dataset 并把它的 **Widget（控件）** 设为 Meter。
- **Group / Image / Web View / Canvas / Table / Bar Panel / LED Panel / Multi-Plot / 3D Plot / Accelerometer / Gyroscope / GPS Map。** 添加一个带匹配分组控件的分组（Image、Canvas 和 3D Plot 为扩展功能）。**Table** 按钮创建带 Data Grid 分组控件的分组，**Image** 创建 Image View。

标记为扩展功能的特性在 SerialAgent 中按开源路线图逐步实现。

每个按钮及其图标都可以在[工具栏与按钮参考](Toolbar-Reference.md)中找到。

### 树视图（左侧面板）

树展示项目的层级结构：

```text
Project Root
  Project Scripts
    Control Loop
    Lua Library
    JavaScript Library
  Data Export
    MQTT Publisher
    InfluxDB Sink
  Action: "Reset Device"
  Source: "Main Device"
    Frame Parser
  Dashboard Widgets
    Group: "Sensors"
      Dataset: "Temperature"   [IDX 1]
      Dataset: "Humidity"      [IDX 2]
      Dataset: "Pressure"      [IDX 3]
    Group: "Status"
      Dataset: "Battery"       [IDX 4]
```

方括号中的数字是数据集的帧索引，即它在解析后的数据数组中的位置。点击任意项，其属性就会在右侧面板中打开供编辑。

#### 导航与快捷操作

在树上方标题栏中有 **Back（后退）** 和 **Forward（前进）**。它们像你访问过的条目之间那样按浏览器方式前进后退。已删除的条目会被跳过；如果在后退之后选择了新条目，前进轨迹会被丢弃。两个按钮都响应平台标准的后退和前进按键（Windows 和 Linux 上为 Alt+Left 和 Alt+Right；macOS 上为 Cmd+[ 和 Cmd+]）以及鼠标的侧键后退和前进。

标题栏右侧是 **Move Up（上移）** 和 **Move Down（下移）**，用于在当前选中项的同级之间调整顺序。每个按钮只在适用于当前选中项时启用，作用与右键菜单中对应条目相同。**New Folder（新建文件夹）** 和 **Move to Folder（移动到文件夹）** 不在标题栏上，需要从右键上下文菜单进入。（当选中分支根节点时，New Folder 也可以作为属性面板中的 **Add Folder（添加文件夹）** 按钮使用；见下文“用文件夹组织项目”。）

### 属性面板（右侧面板）

此面板为选中的树条目显示一个表单。每次更改都立即应用到当前打开的项目，你使用 **Save** 把它写入磁盘。看到哪些字段取决于你选中的是什么：项目根节点、分组、数据集、动作还是数据源。

## 一步步创建项目

### 第 1 步：新建项目

1. 打开项目编辑器。
2. 点击工具栏中的 **New**。
3. 点击树中的项目根节点。**Project Title** 字段在面板顶部的横条中；其下方是项目概览图。
4. 设置 **Project Title**（显示在看板标题栏中）。

Project Title 旁边的 **Settings（设置）** 按钮（扳手图标）打开适用于整个项目的选项：绘图的 **Time Range（时间范围）** 和 **Point Count（点数）**（见[绘图](Plots.md)）、[变更驱动转换](Dataset-Transforms.md)、**Fast Lua Execution（快速 Lua 执行）**（见[帧解析器](Frame-Parser.md)）、报警序列和通道声音，以及在支持 Historian 的构建中描述于 [Historian](Historian.md) 的两个 Historian 开关 **Compact Session Storage** 和 **32-Bit Session Samples**。所有这些都会保存在项目文件中。

### 第 2 步：配置帧解析

对于 `Serial.println` 输出，你什么都不用改。新项目默认使用 End Delimiter Only（仅结束分隔符），分隔符为 `\n`，Plain Text (UTF8) 解码，以及按逗号拆分的内置（Built-In）分隔文本解析器。只有当你的设备发送二进制数据或用其他方式结束帧时，才需要改这些设置。

每个项目都有一个数据源，默认名为 "Device A"。在树中选中它来配置字节流如何被切分为帧、每帧如何解码，以及由哪个解析器把它变成数值。这些都在数据源表单上。如果选中的是项目根节点，你只会看到 Project Title 字段。

#### 检测、解码与完整性校验

这些设置在解析器*之前*运行，适用于所有解析器类型（Built-In、Lua 和 JavaScript 皆然）：

| 设置 | 说明 | 选项 |
|---------|-------------|---------|
| 帧检测方法 | SerialAgent 如何在字节流中找到帧边界。 | *End Delimiter Only*（帧以已知序列结尾，如 `\n`；最常见选择）；*Start + End Delimiter*（由起始和结束标记限定，例如 `/*` 和 `*/`）；*Start Delimiter Only*（帧头开始一帧，下一个帧头结束上一帧）；*No Delimiters*（整个捕获块就是一帧；用于长度前缀协议）；*Fixed Length*（每帧字节数相同：设置 Frame Length，并可选地把 Header Rule 和 Body Rule 设为某一个字节的掩码和值；分隔符字段隐藏）。Frame Length 为 1 到 524288 字节，含校验和；超范围的值回退到 No Delimiters。 |
| 起始分隔符 / 结束分隔符 | 实际的分隔符字符串。哪些生效取决于检测方法。 | 任意字符串，例如 `\n`、`/*`、`*/`。 |
| Hex delimiters（十六进制分隔符） | 当分隔符字符串以十六进制书写时勾选。 | 例如换行符写作 `0A`。 |
| Data conversion / decoder（数据转换 / 解码器） | 分隔符内的字节在交给解析器之前如何解码。 | *Plain Text (UTF8)*（默认文本模式）；*Hexadecimal*（每对字节按十六进制值读取）；*Base64*（先经 Base64 解码）；*Binary (Direct)*（原始字节作为字节数组/表直接传给解析器）。 |
| Checksum algorithm（校验和算法） | 附加在每帧末尾的可选完整性检查；校验失败的帧被丢弃。 | XOR-8、MOD-256、CRC-8、CRC-16、CRC-16-MODBUS、CRC-16-CCITT、Fletcher-16、CRC-32、Adler-32。 |

如果选错解码器/检测方法组合，二进制字节会悄悄变成乱码字符，或者根本产生不了帧。记住：**Plain Text 会把字节按 UTF-8 解码**。任何不是合法 UTF-8 的字节（大多数二进制有效载荷都包含 `0x00` 或大于 `0x7F` 的值）都会被替换为 `U+FFFD`，原始字节随之丢失。对于任何非文本数据，请选择 **Binary (Direct)**。

**校验和参数。** 各算法的名称区别在多项式、初始值和字节序上。如果设备要求特定参数配置而你选错了，每一帧都会静默地校验失败。

| 算法 | 宽度 | 多项式 | 初始值 | 输入/输出反射 | 字节序 | 校验值（`"123456789"`） |
|-----------|-------|------------|------|-----------------|------------|------------------------|
| XOR-8 | 8 位 | - | 0x00 | - | 单字节 | `0x31` |
| MOD-256 | 8 位 | -（模加和） | 0x00 | - | 单字节 | `0xDD` |
| CRC-8（CRC-8/NRSC-5） | 8 位 | 0x31 | 0xFF | 否 / 否 | 单字节 | `0xF7` |
| CRC-16（CRC-16/IBM-3740，别名 CCITT-FALSE） | 16 位 | 0x1021 | 0xFFFF | 否 / 否 | 大端 | `0x29B1` |
| CRC-16-MODBUS | 16 位 | 0x8005（反射 0xA001） | 0xFFFF | 是 / 是 | **小端** | `0x4B37` |
| CRC-16-CCITT（CRC-16/XMODEM） | 16 位 | 0x1021 | 0x0000 | 否 / 否 | 大端 | `0x31C3` |
| Fletcher-16 | 16 位 | -（模加和） | 0 | - | 大端 | `0x1EDE` |
| CRC-32（CRC-32/ISO-HDLC） | 32 位 | 0x04C11DB7（反射 0xEDB88320） | 0xFFFFFFFF | 是 / 是 | 大端 | `0xCBF43926` |
| Adler-32 | 32 位 | -（模加和） | 1 | - | 大端 | `0x091E01DE` |

“校验值”列是 ASCII 字符串 `123456789` 的校验和，你可以用它确认设备使用的是相同的参数配置。**CRC-16** 和 **CRC-16-CCITT** 共用 `0x1021` 多项式但初始值不同，所以对相同输入会产生不同的字节。**CRC-16-MODBUS** 是大端打包规则的唯一例外：SerialAgent 先写最低有效字节。CRC-32 是这里唯一带最终异或（XorOut 为 0xFFFFFFFF）的 CRC；其他每一行 CRC 的 XorOut 都是 0。使用不带修饰的名称 **CRC-8** 和 **CRC-16** 时要小心：在这里它们不代表 CRC-8/SMBUS（多项式 0x07，校验值 `0xF4`）或 CRC-16/ARC（反射多项式 0x8005，校验值 `0xBB3D`），而其他工具常用这两个名字称呼后者。请核对校验值，而不是名称。

#### 解析器语言

**解析器**把解码后的帧变成值数组，每个元素对应一个数据集帧索引。在解析器编辑器工具栏的 Platform 下拉框中选择语言：

| 语言 | 你配置的内容 | 最适合 |
|----------|--------------------|----------|
| Built-In（内置） | 无需代码。选一个模板并填写其参数表单。新项目的默认选项（逗号分隔行开箱即用）。 | 免配置的常见线路格式：分隔/CSV、定宽、键值、NMEA 0183/2000、JSON、XML、YAML、MessagePack、Modbus、UBX、MAVLink、COBS/SLIP，以及批量/时间序列多帧数据。 |
| Lua | 一个 `parse(frame)` 函数（推荐的脚本语言）。 | 模板未覆盖的自定义逻辑。 |
| JavaScript | 一个 `parse(frame)` 函数。 | 你偏好 JavaScript 或需要 `JSON.parse` 式便利性的自定义逻辑。 |

使用 Built-In 时，每个模板有自己的参数表单。例如 *Delimited text（分隔文本）* 提供分隔符、可选引号字符以及裁剪/跳过空字段开关。*Modbus frames* 提供通道数、寄存器偏移和有符号寄存器开关。完整模板目录及其参数见[帧解析器脚本](Frame-Parser.md)。

下文“第 7 步：编写帧解析器脚本（可选）”说明如何编写 Lua 或 JavaScript `parse()` 函数。Built-In 模板不需要脚本，因为参数表单*就是*配置，所以你可以直接跳到下文“第 3 步：添加分组”。

### 第 3 步：添加分组

分组容纳相关数据集，并决定看板为它们使用哪个分组级控件。

1. 点击工具栏中的一个分组按钮（普通容器点 **Group**，或点 **Table**、**Multi-Plot**、**Accelerometer**、**Gyroscope**、**GPS Map** 等预配置按钮）。
2. 在树中选中新建的分组以配置它。
3. 设置 **Group Title**（例如 "Environmental Sensors"）。
4. 设置 **Group Widget（分组控件）**（分组的控件类型选择器）：

| 控件          | 说明                        | 数据集要求 |
|-----------------|------------------------------------|----------------------|
| Data Grid       | 所有数值的表格视图         | 任意数量           |
| Bar Panel       | 每个数据集一根报警色带颜色的柱条 | 任意数量        |
| LED Panel       | 每个数据集一个状态灯       | 任意数量           |
| Multi-Plot      | 叠加的时间序列曲线        | 一个或多个          |
| Accelerometer   | 3D 加速度可视化      | 恰好 3 个（X、Y、Z）  |
| Gyroscope       | 3D 姿态可视化       | 恰好 3 个（X、Y、Z）  |
| GPS Map         | 地图上的地理位置跟踪       | 2 或 3 个（纬度、经度、可选海拔） |
| 3D Plot（扩展功能）   | 3D 散点/轨迹              | 恰好 3 个（X、Y、Z）  |
| Image View（扩展功能）| 二进制图像流                | 无（帧中含图像数据） |
| Canvas Widget（扩展功能）| 自定义 JavaScript 绘制画布 | 任意数量          |
| Web View        | 嵌入式网页                  | 任意数量           |
| None            | 无分组控件。单独显示各数据集 | 任意数量 |

### 第 4 步：添加数据集

每个数据集映射到设备输出中的一个数据字段。要绘制一个值，需要三个字段：**Dataset Title（数据集标题）**、**Frame Index（帧索引）** 以及把 **Enable Plot Widget（启用绘图控件）** 设为 Yes。下面其余内容都是可选的。

1. 在树中选中一个分组。
2. 点击工具栏中的 **Dataset**（或它旁边的数据集控件按钮之一：**Plot**、**FFT Plot**、**Gauge**、**Bar**、**Compass**）。
3. 配置数据集属性：

**General（常规）**

- **Dataset Title（数据集标题）。** 显示标签（例如 "Temperature"）。
- **Measurement Unit（测量单位）。** 测量单位后缀（例如 "deg C"、"hPa"、"%"）。
- **Frame Index（帧索引）。** 在解析后的数据数组中的 1 起始位置。如果设备发送 `23.5,1013,45.2`，那么温度 = 1，压力 = 2，湿度 = 3。在草图里调换这些值的顺序，索引也跟着变。
- **Widget（控件）。** 逐数据集可视化控件：Bar、Gauge、Compass、Meter 或 None。这四种都在看板上渲染为双页滑动视图：第一页是模拟表盘可视化，第二页是大号等宽数字读数。当前活动页按控件保存在项目文件中。
- **Minimum Value / Maximum Value（最小值 / 最大值）。** 数据集的基础数值范围。两者默认均为 0。当控件和 FFT 自身的最小/最大值留空时，会回退到这个范围。

**Value Format（数值格式）**

- **Format（格式）。** 在转换运行之前解码解析出的值：**None**（默认）、**Fixed point（定点数）**、**Bit field（位域）** 或 **Scale（比例缩放）**。转换、绘图、报警和导出都会收到解码后的数值；文本值按原样保留。对于转换是其唯一来源的计算数据集，格式应用于转换的结果。
- **Integer Width (bits)（整数位宽）。** 仅定点数和位域可用。原始整数的位宽，1 到 64（默认 16）：数值先四舍五入为整数，再截取为该位数。超过 53 位的整数会损失精度，因为数值以 double 传递。
- **Signed（有符号）。** 仅定点数和位域可用。按声明位宽把原始整数读作二进制补码。
- **Fraction Bits（小数位数）。** 仅定点数可用。解码后的值是原始整数除以 2^N，N 从 0 到整数位宽减 1。Q15 样本是位宽 16、有符号、15 个小数位：原始字 16384（0x4000）读作 0.5，32768（0x8000）读作 -1。
- **Bit Offset / Bit Count（位偏移 / 位数）。** 仅位域可用。从 **Bit Offset** 开始（0 为最低有效位）从原始整数中切出 **Bit Count** 位；该字段绝不做符号扩展。状态字的第 3 位是偏移 3、位数 1，读出 0 或 1，适合 LED。多个数据集可以共享一个帧索引并切出同一个字的不同字段。
- **Scale / Offset（比例 / 偏移）。** 仅比例缩放可用。解码后的值为 `raw * Scale + Offset`（默认 1 和 0），不做整数重新解释。

**Plot Settings（绘图设置）**

- **Enable Plot Widget（启用绘图控件）。** 是/否选择器（不是复选框）；**Yes** 会把此数据集绘成时间序列。

**FFT（频率分析）**

- **Enable FFT Analysis（启用 FFT 分析）。** 是/否选择器；**Yes** 为该数据集增加频谱绘图。
- **FFT Window Size（FFT 窗口大小）。** 窗口大小（64、128、256、512、1024 等）。
- **FFT Window Function（FFT 窗函数）。** 变换前应用的窗函数，用于减少频谱泄漏；同时影响 FFT 绘图和瀑布图。默认是 **Blackman-Harris**。选项：Rectangular（None，矩形窗）、Bartlett（Triangular，三角窗）、Hann、Hamming、Blackman、Blackman-Harris、Nuttall、Blackman-Nuttall、Flat Top、Welch、Bartlett-Hann、Bohman、Cosine（Sine）、Lanczos、Parzen。
- **FFT Sampling Rate (Hz, required)（FFT 采样率，必填）。** 必须与真实数据速率匹配，频率轴标签才正确。
- **Minimum Value (optional) / Maximum Value (optional)（最小值 / 最大值，可选）。** FFT 绘图的 Y 轴范围；留空时回退到 General 部分的最小值 / 最大值。
- **Freq. Markers（频率标记）**（数据集工具栏，或数据集右键菜单和命令面板中的 **Edit Frequency Markers**）。在 FFT 绘图和瀑布图上命名频率或频段，并可指定电平颜色。见[控件参考](Widget-Reference.md)中的频率标记部分。

**Waterfall（瀑布图，扩展功能）**

- **Enable Waterfall Plot（启用瀑布图）。** 为此数据集显示滚动的时频图（频谱图）。复用上面的 FFT 设置（样本数、采样率、范围）。
- **Waterfall Y Axis（瀑布图 Y 轴）。** 纵轴的来源。默认是 **Time（时间）**（较旧的频谱向下滚动）。在这里选择另一个数据集即可改用该数据集的数值驱动 Y 轴，例如用于阶次跟踪的转速（RPM）对频率。

**LED Panel**

- **LED On Threshold（LED 点亮阈值，必填）。** 显示给位于没有报警色带的 LED Panel 分组中的数据集：数值达到该电平时灯亮起。一旦定义了色带，就改由色带驱动灯的颜色、标签和闪烁状态。数据集通过身处 LED Panel 分组而成为一盏灯；没有逐数据集的开关。

**Alarm bands（报警色带）**

- **Alarm Bands**（数据集工具栏，紧挨 **Transform**；或数据集右键菜单和命令面板中的 **Edit Alarm Bands**）。打开一个对话框，为 Bar、Gauge 和 Meter 数据集以及 Bar Panel 或 LED Panel 分组中的任何数据集定义带严重级别分层的彩色数值区间。对其他所有数据集该按钮禁用；对开启了 **Hide on Dashboard（在看板上隐藏）** 且不在 Bar Panel 或 LED Panel 中的数据集也禁用，因为那里的色带会被忽略（见[控件参考](Widget-Reference.md)中的报警色带部分）。选中多个数据集时，按钮把一组色带应用到符合条件的数据集上，其余保持不变。每个色带有最小/最大范围、严重级别（Info / OK / Warning / Critical）、可选颜色覆盖与标签，以及 LED 面板的闪烁开关。为尚无条带的 LED Panel 成员打开对话框时，会从 **LED On Threshold** 预填一条色带，使现有设置就地迁移。要让数据集保留色带显示而不发出告警，请在 **Widget Settings** 下打开 **Suppress Alarms（抑制报警）**。

**Labels（数值标签）**

- **Labels**（数据集工具栏，紧挨 **Transform**；或数据集右键菜单和命令面板中的 **Edit Value Labels**）。打开一个两列表格，列出整数值及对应显示的文本，外加一行 **Any other（其他所有值）**，其文本代表所有未列出的值（留空时，未列出的值显示其数字）。查找前数值先四舍五入到最近的整数。点击 **Apply** 时，文本为空或数值已在列表中的行会被丢弃。凡是数值以文本形式出现的地方，标签都会替换它：Data Grid、Bar、Gauge、Meter 和 Compass 标题、Bar Panel 标题、LED Panel 状态文本、绘图提示框、报警通知和控件扩展。所有读取数字本身的地方保持数值不变：绘图曲线、指针与填充、报警色带、FFT、导出和 Historian。对于一个状态字节标签为 0 Idle、1 Running、2 Fault，且 **Any other** 设为 Unknown 的情况，当数值为 1 时 Data Grid 显示 Running，而绘图继续画 1。Value Format 和 Labels 在开源版本中可用。

**Widget Settings（控件设置）**

- **Label Format（标签格式）。** 对每个数据集都可编辑。Bar、Gauge 或 Meter 刻度与数值框的记数法：Auto、Integer（0 位小数）、1 到 3 位小数、Scientific（科学计数）、Hexadecimal（十六进制）或 Binary（二进制）。十六进制和二进制也会替换控件标题、Data Grid 和控件扩展中的数字：带 `0x` 或 `0b` 前缀，十六进制字母大写；当 Fixed point 或 Bit field 格式声明了整数位宽时，按该位宽做二进制补码零填充，否则用最少位数并带负号。非整数值先四舍五入，设置了 **Decimal Points（小数位数）** 时会覆盖 Label Format。
- **Minimum Value (optional) / Maximum Value (optional)（最小值 / 最大值，可选）。** Bar、Gauge 和 Meter 显示的范围；留空时回退到 General 部分的最小值 / 最大值。
- **Suppress Alarms（抑制报警）。** 当数据集拥有由控件绘出的报警色带时显示。保留控件上的色带，但停止该数据集的色带通知、报警点和声音。选中多个数据集时，该行跟随第一个数据集，更改应用到所有选中的数据集。
- **Alarms only while visible（仅在可见时报警）。** 在相同条件下显示，位于 Suppress Alarms 旁边。数据集色带只在展示它的控件位于屏幕上时发出通知、产生报警点和发声：即未最小化的看板窗口的活动选项卡、控件本身未最小化也未关闭，或处于打开的弹出窗口中。在它显示时值正处于色带内算作进入色带；隐藏它会移除该报警点。两者同时开启时 Suppress Alarms 优先。多选行为与 Suppress Alarms 相同。
- **Alarm Deadband（报警死区）。** 在相同条件下显示。以数据集单位表示的迟滞：色带一旦激活就会保持，直到数值离开它超过这个量，因此在阈值附近徘徊的读数只会触发一次报警，而不是每帧一次。死区绝不会挡住进入更严重色带的跳变。0（默认）禁用它。
- **Alarm Delay (s)（报警延迟，秒）。** 在相同条件下显示。数值必须在 Warning 或 Critical 色带中持续多少秒该色带才报警，从而让短暂尖峰不触发报警。每次严重级别上调都等待各自的延迟；下调或离开色带立即生效。0（默认）禁用它，最大值是 3600。

### 第 5 步：添加动作（可选）

动作在看板上放一个按钮，向已连接的设备发送命令。

1. 点击工具栏中的 **Action**。
2. 配置动作：

- **Action Title（动作标题）。** 按钮标签（例如 "Reset Device"）。
- **Action Icon（动作图标）。** 从内置图标集中选择。
- **Send as Binary（作为二进制发送）。** 勾选后，有效载荷以十六进制字节输入，而不是文本。
- **Transmit Data（发送数据）。** 要传输的字符串或十六进制字节（例如 `RST`）。
- **End-of-Line Sequence（行尾序列）。** 追加行尾符：New Line（`\n`）、Carriage Return（`\r`）、CRLF（`\r\n`）或 None。仅在 **Send as Binary** 关闭时可编辑；如果切换到二进制模式前已经配置了序列，它仍会作为原始字节附加在十六进制有效载荷之后。
- **Auto-Execute on Connect（连接时自动执行）。** 设备连接时自动发送命令。
- **Timer Mode（定时器模式）：**

| 模式               | 行为 |
|--------------------|----------|
| Off                | 仅手动点击（默认）。 |
| Auto Start         | 连接时定时器自动启动。命令按配置间隔重复发送。 |
| Start on Trigger   | 首次点击时启动定时器。命令重复发送直到停止。 |
| Toggle on Trigger  | 每次点击切换重复定时器的开或关。 |
| Repeat N Times     | 每次点击按配置间隔发送固定次数的命令（Repeat Count）。 |

- **Interval (ms)（间隔）。** 重复间隔毫秒数（默认 100 ms）。模式为 Off 时禁用。
- **Repeat Count（重复次数）。** Repeat N Times 模式下的发送次数（默认 3）。

完整的动作参考（包括多数据源目标和实例演示）见[动作](Actions.md)页面。

### 第 6 步：添加数据源（多设备项目）

数据源定义数据从哪里来。每个项目都有一个数据源 Device A，可在树中选中它。**Add Device**（扩展功能）为多设备项目添加更多数据源。开源单数据源构建的上限是一个数据源。

要配置数据源，在树中选中它，或点击工具栏中的 **Add Device** 再创建一个：

- **Title（标题）。** 描述性标签（例如 "Arduino Uno"）。
- **Bus Type（总线类型）。** 基础总线：Serial Port、Network、Bluetooth LE。扩展总线（按开源路线图逐步实现）：Audio Input、Modbus、CAN Bus、Raw USB、HID Device、Process、MQTT Subscriber、OPC UA、Siemens S7、EtherNet/IP、IEC 60870-5-104。
- **Connection Settings（连接设置）。** 特定于总线的参数（串口、波特率、IP 地址等），随项目保存。串口设备见 [UART 驱动](Drivers-UART.md)。
- **Framing and decoding（成帧与解码）。** 帧检测、分隔符、数据转换和校验和与上文“检测、解码与完整性校验”中的字段相同，按数据源分别设置。
- **No-Data Alarm (s)（无数据报警，秒）。** 链路打开期间你容忍此设备静默的最长时间，单位秒，范围 0 到 86400。超过后数据源产生一个 Caution 报警点，下一帧到来时清除。默认值 0 表示关闭。见[声音告警](Aural-Alerts.md)中的无数据报警说明。

每个数据源都有自己的 Frame Parser 选项卡，用于按数据源的解析器脚本。

### 第 7 步：编写帧解析器脚本（可选）

本步骤适用于 **Lua** 和 **JavaScript** 解析器。新项目默认使用 **Built-In**，其参数表单就是解析器（没有脚本可写）。除非需要自定义逻辑，否则请跳过。

如果没有合适的 Built-In 模板，你可以编写一个 `parse()` 函数，把每帧转换成一个值数组。Lua 是推荐的脚本语言，JavaScript 工作方式相同。在解析器编辑器工具栏的 Platform 下拉框中选择语言。

1. 在树中选中数据源，再选中其 **Frame Parser** 节点。
2. 打开 Frame Parser 视图。
3. 从 Platform 下拉框选择脚本语言。
4. 编写函数：

**Lua：**

```lua
function parse(frame)
  -- 'frame' is a string (PlainText/Hex/Base64) or byte table (Binary (Direct)).
  -- Return a table of values matching dataset frame indices.
  local result = {}
  for field in (frame .. ","):gmatch("([^,]*),") do
    result[#result + 1] = tonumber(field)
  end
  return result
end
```

**JavaScript：**

```javascript
function parse(frame) {
  // 'frame' is a string (PlainText/Hex/Base64) or byte array (Binary (Direct)).
  // Return an array of values matching dataset frame indices.
  return frame.split(",");
}
```

5. 解析器代码会在你输入时自动存入项目。使用 **Validate（验证）** 按钮检查脚本（语法检查，并对第一个数据源做运行时探测；见下文“用示例数据测试解析器”），使用 **Test With Sample Data（用示例数据测试）** 针对一帧样本运行它。

**规则：**

- 函数必须命名为 `parse` 并且必须接受**至少一个参数**（帧有效载荷）。JavaScript 明确拒绝已弃用的双参数 `parse(frame, separator)` 形式，但除此之外允许声明多余的未使用参数。Lua 完全不做参数个数检查。
- 它必须返回一个表（Lua）或数组（JavaScript）。每个元素映射到一个数据集帧索引。
- 在 `parse()` 之外声明的全局变量在多次调用之间持久存在，这对有状态协议很有用。
- 使用 `console.log()`（两种语言均可）或 `print()`（Lua 简写）向 SerialAgent 终端打印调试消息。完整的 `console` 表（`log`、`debug`、`info`、`warn`、`error`）在 JavaScript 和 Lua 中都可用；`error` 还会触发应用通知，当设置中启用了 **Route Warnings to Notifications（将警告路由到通知）**（默认关闭）时，`warn` 也会。

**示例：二进制协议（Lua）。**

```lua
function parse(frame)
  -- frame is a byte table in Binary (Direct) mode (1-indexed)
  local temp     = (frame[1] << 8) | frame[2]
  local humidity = (frame[3] << 8) | frame[4]
  return {temp / 10.0, humidity / 10.0}
end
```

### 用示例数据测试解析器

解析器工具栏上的 **Test With Sample Data** 按钮打开 **Test Frame Parser（测试帧解析器）** 对话框。对话框运行与实时看板相同的字节到通道流水线，因此对相同输入，你会看到看板所看到的东西。（代码编辑器工具栏中单独的 **Validate** 按钮做的事比检查语法更多。它先编译脚本，再用运行时探测帧调用 `parse()`，依次尝试 `"0"`、单字节数组和 `""`，以捕获只在函数运行时才暴露的错误。在多数据源项目中，探测只对第一个数据源执行；其余数据源只做语法检查。）

对话框有三个部分：

1. **Pipeline configuration（流水线配置）。** 检测模式、起始/结束分隔符、十六进制分隔符开关、解码器方法和校验和算法。它们与当前数据源绑定。如果你在对话框里修改它们，项目数据源会立即被改写，实时帧读取器也会采用新值。没有单独的“应用”步骤。
2. **Frame data input（帧数据输入）。** 一个单行输入框，用于输入你想测试的原始流字节。勾选 **Hex** 可以按空格分隔的十六进制对输入字节（`01 A2 FF 3C`），这是给二进制协议喂数据的安全方式。纯文本模式把该字段按 UTF-8 读取。在字段中按 **Return**，或点击对话框底部的 **Evaluate（求值）**，运行流水线并填充下方的结果。
3. **Pipeline results（流水线结果）。** 一行统计信息显示 `frames extracted | bytes consumed | bytes buffered | dropped`。下方一棵树把每个提取出的帧展开为其原始字节（十六进制）、解码器输出（解析器收到的内容），以及每个通道一个节点的解析结果行。

从上到下读这棵树来找出出问题的阶段：

- **提取到零帧。** 分隔符 / 检测模式与输入不匹配。重新检查起始/结束字段。
- **提取到帧但结果行为空。** 解析器运行了但没有返回数组：`parse()` 返回了 `nil`、`undefined` 或非数组值。
- **有结果行但数量不对。** `parse()` 中的索引映射有误。把结果行索引与各数据集的 **Frame Index** 字段对照。
- **对话框中结果行存在且正确，但看板上缺失。** 要么数据集上的转换拒绝了该值（返回 `nil` / `NaN`），要么控件的 min/max 把它裁剪掉了。

### 解码器与检测设置如何到达解析器

来自上文“检测、解码与完整性校验”的解码器决定 `parse(frame)` 收到什么：Plain Text 得到 UTF-8 字符串，Hexadecimal 或 Base64 得到相应字符串，Binary (Direct) 得到原始字节缓冲区（Lua 中是 1 起始表，JavaScript 中是以长度作键的对象）。

## 帧索引映射

设备发送一串值，帧解析器（或默认逗号拆分器）把它们变成一个数组。每个数据集的 **Frame Index** 告诉 SerialAgent 读取哪个数组位置：

```text
Device sends:  23.5,45.2,1013
Parser returns: ["23.5", "45.2", "1013"]
                  ^        ^       ^
               Index 1  Index 2  Index 3
```

- 帧索引从 1 开始。索引 1 对应数组元素 0。
- 每个索引只使用一次，例外是位域数据集：它们从同一个字中切出不同字段并共享其索引。如果草图把湿度打印在温度之前，湿度就会被画成温度，而看板不会提出异议。
- 当你添加数据集时，项目编辑器分配的索引是当前最高在用索引加一。它不会填补已删除数据集留下的空号。

## 数据集值转换

数据集可以定义一个可选的 `transform(value)` 函数。该函数在原始解析值到达看板之前把它转换成工程值。标定、单位换算、滤波和信号调理都要用到转换。

要添加转换，选中一个数据集并点击工具栏中的 **Transform** 按钮。会打开一个专用编辑器，带语法高亮、内置模板和实时测试区。

完整文档见[数据集值转换](Dataset-Transforms.md)。

## 项目层级结构

SerialAgent 项目文件具有如下树结构，每个元素按图所示映射到看板：

```mermaid
flowchart TD
    Root["Project Root"]
    Root --> PS["Project Scripts"]
    PS --> CL["Control Loop"]
    PS --> LL["Lua Library"]
    PS --> JL["JavaScript Library"]
    Root --> DE["Data Export (Pro)"]
    DE --> MQ["MQTT Publisher"]
    DE --> IF["InfluxDB Sink"]
    Root --> A["Action: ..."]
    Root --> S["Source: ..."]
    Root --> DW["Dashboard Widgets"]
    S --> FP["Frame Parser"]
    DW --> G["Group → Datasets"]
```

脚本、Data Export 和 Control Loop 节点都是可选的，第一个项目不需要它们。动作和数据源直接位于项目根节点下，所以找不到 "Actions" 或 "Sources" 节点。其余内容放在三个节点里：Project Scripts（Control Loop、Lua Library、JavaScript Library）、Data Export（MQTT Publisher 和 InfluxDB Sink，扩展功能）以及 Dashboard Widgets（所有分组）。数值如何映射到数据集，见上文“帧索引映射”。

## 项目概览（Project Overview）图

在树中选中项目根节点，右侧面板会显示 **Project Summary（项目摘要）** 窗格。顶部横条中是 **Project Title** 字段。其下方是 **Project Overview**，一张整个项目配置的图示，你也可以直接在图上搭建项目。它从左到右排成四列：

1. **Sources（数据源/设备）。** 每台设备一张卡片，标有其总线类型、帧检测和解码器。
2. **Frame parsers and actions（帧解析器与动作）。** 附加到每个数据源的解析器脚本，以及所有全局动作按钮。
3. **Groups（分组）。** 数据集容器和分组级控件（Multi-Plot、GPS、Accelerometer 等）。
4. **Datasets（数据集）。** 每个数据集一个胶囊块，其转换块（如果有）画在分组和数据集胶囊之间。

变量表、输出控件和工作区也有各自的卡片，并排绘制。箭头展示解析后的字节如何流入数据集，以及转换如何馈给下游消费者。

你可以与这张图交互：

- **双击任意块**跳到对应的配置表单。双击数据源卡片打开该数据源设置；分组卡片打开分组表单；数据集胶囊打开数据集表单；帧解析器卡片打开脚本编辑器；动作卡片打开动作表单；共享表卡片打开表格编辑器；输出控件卡片打开输出编辑器。
- **右键任意块**打开针对该节点定制的上下文菜单：添加同级分组、向该分组添加数据集、重命名、上移或下移、复制、删除、编辑帧解析器或画布代码，以及打开数据集的转换、报警色带、数值标签或频率标记。右键空白背景会打开“添加数据源 / 添加表 / 添加动作”快捷方式。一旦项目的高层轮廓就位，你就可以从这里继续扩展它，而不用反复回到左侧树里找节点。
- **Ctrl+滚轮**缩放图示，普通滚动平移视图（Shift+滚动水平平移）。工具栏上有重置缩放按钮。

### 在图中搭建项目

Project Overview 左侧有一个块调色板，右侧有一个检查器，所以你可以不离开图示就组装整个项目。上方横条中的三个开关 **Palette**、**Links** 和 **Inspector** 分别显示或隐藏各部分，项目文件会记住它们。三个默认都关闭，因此新项目打开时只有图示：打开 **Palette** 和 **Inspector** 即可在图上搭建。

一个典型的第一个项目是这样搭起来的：

1. 从调色板把 **Group** 拖到设备卡片上。会出现一个新分组，并连线到那台设备。
2. 把 **Dataset** 拖到分组上。如果拖到已有数据集上，新数据集也会落在那个数据集所在的分组里。
3. 点击新数据集。它的设置会在检查器中打开，与数据集页面显示的是同一表单。在那里设置标题、帧索引和控件。
4. 对其余通道重复操作，然后保存。

图示支持以下操作：

- **从调色板添加。** 把调色板条目拖到将拥有它的块上，或点击该条目把它加到当前选中块上。调色板列出的条目与右键菜单相同，顺序也相同。需要扩展功能的条目在 GPL 构建中带有 **Pro** 标签，在 SerialAgent 中按开源路线图逐步实现。
- **拖动移动。** 把数据集拖到另一个分组上即可移过去；它保留标题、帧索引、控件和所有看板引用，并采用新分组的设备。把分组、输出面板或动作拖到设备卡片上即可指向那台设备。把输出控件拖到另一个输出面板上即可移动它；一个面板至少保留一个控件。具有固定数据集集合的分组（GPS、加速度计等）会保留它们，而 Multi-Plot、Data Grid、Bar 或 LED 分组会保留其最后一个。拖到同级上可调整顺序，把分组或表拖到文件夹上则将其归档进去。
- **放不下的拖放会说明原因。** 只有当放置有效时，指针下方的块才会高亮。如果放在别处，图示底部会显示一条简短提示说明原因，项目保持原样。
- **在检查器中编辑。** 单击选中一个设备、分组、数据集、输出控件或动作并显示其表单；双击仍打开该块自己的页面。帧解析器、Variables 表、Control Loop 和 MQTT 发布器在各自页面上编辑，所以单击只会标记选中它们。点击空白背景取消选中。
- **键盘。** **Delete** 删除选中块（带常规确认），**Ctrl+D**（macOS 上 Cmd+D）复制它，**Esc** 取消正在进行的拖动。
- **Links（连线）。** 打开 **Links** 时，虚线显示实线箭头省略的关系：按名称读写 Variables 表的转换、帧解析器或 Control Loop，以及用 `datasetGetRaw` 或 `datasetGetFinal` 读取另一个数据集的转换。只有脚本中以普通字面量写出的名称和 ID 才会被找到，运行时拼出来的名字画不出连线。

你在这里做的每次更改都走与树相同的撤销历史，这意味着 **Ctrl+Z**（macOS 上 Cmd+Z）可以撤回一次放置。锁定的项目只显示图示，不接受拖动。

### 排列调色板和检查器

调色板和检查器是停靠在图示周围的窗格，你可以按窗口大小调整它们的布置：

- **调整大小。** 拖动窗格与图示之间的边框。窗格最小宽度以其内容需要为准，图示至少保留 240 像素。
- **移动。** 抓住窗格标题拖动。图示左侧、右侧和底部会出现高亮区域；在某个区域上方松开即可把窗格停靠到那里。在其他地方松开则窗格留在原处。
- **堆叠。** 把一个窗格拖到另一个上面，两者就在那个位置共享标签页。点击标签页把其窗格提到前面，或把标签页拖到另一个高亮区域重新分开两个窗格。
- **小窗口。** 当窗口窄到放不下侧边窗格和图示时，窗格折叠成所在边缘的一排按钮，把空间让给图示。点击按钮让窗格浮在图示上方打开；再次点击它、点击图示或按 **Esc** 关闭它。把窗口拉宽后，窗格会以之前的尺寸回来。

SerialAgent 会记住这台电脑上的布置并用于每个项目。**Palette** 和 **Inspector** 开关仍然分别显示或隐藏各窗格。当你重新打开一个窗格时，它会回到离开时的位置。

## 用文件夹组织项目

当一个项目的分组超过寥寥几个时，扁平的树会拉得很长。有了文件夹，你可以把条目归档到命名的、可折叠的容器下，让树保持可读。文件夹在所有版本中可用。它们纯粹用于组织，绝不改变数据的解析方式。

有三棵独立的文件夹树，每个分支一棵：

- **分组文件夹**组织分组。
- **表格文件夹**组织[变量表](Variables.md)。
- **工作区文件夹**组织[工具栏与按钮参考](Toolbar-Reference.md)中的工作区。

一个分支中的文件夹不能容纳另一个分支的条目（分组文件夹装分组，不装表格）。留在文件夹外的任何条目都在其分支的顶层。

```text
Groups
  Folder: "Powertrain"
    Folder: "Battery"
      Group: "Cell Voltages"
      Group: "Pack Temps"
    Group: "Motor"
  Group: "Cabin"          (top level, no folder)
```

### 创建和填充文件夹

- **添加文件夹。** 选中分支根节点（Groups、Variables 或 Workspaces）；属性面板会在它自己的小工具栏中显示 **Add Folder** 按钮，也可以右键分支并选择 **New Folder**。
- **嵌套文件夹。** 选中已有文件夹并点击 **Add Sub-folder**，或右键它并选择 **New Sub-Folder**。文件夹可以任意深度嵌套。
- **把条目移进去。** 右键分组、表格、工作区或文件夹，使用 **Move to Folder** 子菜单。它镜像文件夹树，因此你可以把条目放到任意深度的任何文件夹，或放回顶层。
- **直接向文件夹中添加条目。** 选中文件夹时，对应的添加按钮（**Add Group**、**Add Variables Table**、**Add Workspace**）会把新条目直接创建在该文件夹内。

### 工作区配置档案（Workspace profiles）

工作区配置档案是工作区文件夹的一个命名子集：某位操作员、实验台或机型变体应该看到的那组工作区。设想一个服务多种发动机变体的项目。它把每个分组和每个工作区都保存在一个文件里，并为每个变体声明一个配置档案。

- **定义它们**在 Workspaces 视图中（仅限自定义工作区）：点击 **Add Profile**，然后勾选它要显示的文件夹。勾选的文件夹显示其整个子树；什么都没勾的配置档案显示全部内容。配置档案随项目保存。
- **加载时选择一个。** 有两个或更多配置档案的项目打开时会询问显示哪一个，并记住该文件的选择。用 `--profile <name>` 启动应用可跳过询问，或在运行时用 `project.workspace.profile.select` 选择一个。
- **它改变什么。** 只改变任务栏的工作区列表和切换器。项目编辑器始终显示整个项目，按分组自动生成的各工作区保持可见，项目数据的任何方面都不受影响。

### 重命名和删除

要修改文件夹标题，选中它并使用 **Rename（重命名）**。**Delete（删除）** 移除文件夹但绝不移除其内容。文件夹里的条目和子文件夹会上移到被删文件夹的父级（如果该文件夹本来就在顶层，则上移到顶层）。确认对话框会说明这一点，例如 "The folder is removed; its groups and sub-folders move up to the parent."。对于表格文件夹，它还会指出被移动表格的访问器路径会相应改变。

### 分组文件夹如何塑造看板

在自动看板布局中，任务栏 Start 菜单上的工作区树镜像你的分组文件夹树，呈现为层叠菜单（文件夹变成子菜单，工作区变成可点击条目）。两条规则决定分组如何变成工作区：

- **叶子**分组文件夹（没有子文件夹的）折叠成**单个工作区**，聚合其中每个分组的所有控件。工作区采用该文件夹的名称。
- **容器**文件夹（有子文件夹的）中的分组或**顶层**分组获得**各自独立的工作区**，以分组命名。

所以要把几个小组放在同一个看板屏幕上，把它们放进一个叶子文件夹；较大的分组可以留在各自的屏幕上。表格文件夹和工作区文件夹只起组织作用，对看板没有副作用。

### 持久化与兼容性

文件夹以附加方式保存在 `.ssproj` 文件中，存为 `groupFolders`、`tableFolders` 和 `workspaceFolders` 数组，每个分组、表格和工作区携带一个 `parentFolderId`（位于顶层时省略）。早于文件夹功能的旧项目加载时保持不变。它们没有文件夹数组，因此每个条目都按顶层处理。反过来也成立：使用文件夹的项目仍能在旧构建中打开，旧构建忽略未知键并显示扁平的树。

## 多数据源架构

在多数据源项目中，每个数据源是一台独立的物理设备。它有自己的连接、总线类型、帧检测和解析器（Built-In、Lua 或 JavaScript）。

1. 在树中为每台设备添加一个数据源。
2. 通过分组或数据集属性中的 **Input Device（输入设备）** 下拉框把分组分配给数据源。
3. 点击主窗口中的 "Connect" 时，所有设备同时连接。
4. 每台设备的数据独立路由到分配给它的分组和数据集。

## 保存和加载

- 点击 **Save**（Ctrl+S / Cmd+S）把项目作为 `.ssproj` 文件写入磁盘。
- 之后可以用 **Open** 重新打开；如果把它设为默认项目，也可以自动加载。
- 关闭编辑器或打开另一个文件时，SerialAgent 会提示保存未保存的更改。
- 主工具栏上的 **Examples** 按钮第一次打开时会从 GitHub 下载示例项目，因此需要互联网连接。

### 如果磁盘上的项目文件发生变化

SerialAgent 监视当前打开的项目文件。它比较文件内容而不是时间戳，所以应用自己的保存绝不会触发检查。只有外部更改才会。

- **被另一个程序修改**（文本编辑器、git checkout、同步工具）：弹出 "Project file changed on disk" 提示询问是否重新加载。当你有未保存更改时，提示会警告重新加载会丢弃它们。回答 **No** 保留内存中的项目并把它标为已修改，因此下次保存会覆盖外部编辑。
- **被删除或重命名**：发布一条警告通知，项目被标为已修改。保存项目可在原路径重新创建该文件。

重新加载会替换内存中的项目。[备份与恢复](Backup-Recovery.md)中的 **Restore** 对话框仍列出重新加载之前拍摄的快照，因此你可以撤销一次不想要的重新加载。

## 常见错误

| 症状 | 原因 | 修复方法 |
|---------|-------|-----|
| 控件显示 "0"、错误数据或无数据。 | 数据集的帧索引与其在解析器数组中的位置不匹配。 | 索引 1 是第一个元素，索引 2 是第二个。见上文“帧索引映射”。 |
| 控制台显示 "undefined" 或解析错误。 | `parse()` 函数抛错或返回了非数组内容。 | 检查控制台，加 `console.log()` 检查帧，让 `parse()` 始终返回数组，编辑后运行 **Validate**。 |
| 检测不到帧，或数据乱码。 | 分隔符或解码器与设备发送的内容不匹配。 | 打开控制台视图并打开十六进制视图，以发现 `\r` 或 `\0` 之类的隐藏字节。常见分隔符有 `\n`、`\r\n`，或 `/*`、`*/` 之类的标记。 |
| 控件出现了但显示不对。 | 数据不适合该控件。 | Gauge、Bar 和 Meter 需要有界数值：在 Widget Settings 中设置最小值 / 最大值。Compass 期望 0 到 360。 |
| 分组控件没有出现在看板上。 | 分组缺少其控件需要的数据集。 | Accelerometer 和 Gyroscope 恰好需要 3 个，GPS Map 需要 2 或 3 个。见上文第 3 步的表格。 |

## 提示

- 用**右键菜单的 Duplicate（复制）**快速创建相似的分组或数据集。
- 在切换到看板之前，先用控制台视图测试你的配置。
- 把会话记录为 CSV。之后无需连接硬件，就能在 CSV Player 里迭代看板布局。

## 文件格式说明

这些只对手工编辑或非常旧的项目文件有影响。当项目的 `sources` 数组完全不存在（旧单数据源格式）时，帧检测方法默认为 **Start + End Delimiter**。当 `sources` 数组中单个条目省略该键时，默认为 **End Delimiter Only**。编辑器总会写入该键，所以你只会在手工制作或早于多数据源功能的文件上遇到这两种默认值。

每个保存的数据源同时写入短 JSON 别名（`checksum`、`decoder`）和长名称（`checksumAlgorithm`、`decoderMethod`）。加载时如果两者都在，长名称优先。短别名是遗留的仅加载字段，因此手工编辑项目文件时绝不要写它们。

## 另请参阅

- [控件参考](Widget-Reference.md)：所有控件类型的完整指南。
- [帧解析器脚本](Frame-Parser.md)：完整的 Lua 和 JavaScript 解析器参考。
- [数据集值转换](Dataset-Transforms.md)：逐数据集的标定、滤波和单位换算。
- [数据流](Data-Flow.md)：数据如何在 SerialAgent 中流动。
- [运行模式](Operation-Modes.md)：仅控制台、快速绘图和项目文件模式。
- [故障排查](Troubleshooting.md)：常见问题的修复方法。
