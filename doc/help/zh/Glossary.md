# 术语表

以下是你在 SerialAgent 和本文档中会遇到的术语，按英文字母顺序排列。如果某个概念有专门页面，词条会附上链接。刚开始接触？建议先阅读快速绘图（Quick Plot）、帧（Frame）和数据集（Dataset）。

## 采集流水线（Acquisition pipeline）

字节从端口到仪表盘控件所经过的路径，也称数据热路径（data hotpath）。它的设计目标是在无需逐帧内存分配的情况下跟上 256 kHz 以上的速率。参见[采集流水线](Data-Hotpath.md)。

## 动作（Action）

你定义并绑定到仪表盘按钮或传入触发条件上的命令。动作可以向设备回发字节、按定时器执行，或在满足条件时触发。参见[动作](Actions.md)。

## 标注（Annotation）

控制台数据流中带标签的一段字节范围。它来自标注解码器，而不是帧解析器。每条标注包含一行、一个类别和一段文本，显示在控制台的标注视图中。参见[控制台标注](Console-Annotations.md)。

## API 服务器（API server）

默认运行在 7777 端口的本地 TCP 服务器。外部程序和插件通过它发送 JSON 命令并读取实时数据。默认关闭，需你在首选项中启用。参见 [API 参考](API-Reference.md)。

## 波特率（Baud Rate）

UART 链路的速率，单位为比特每秒（bps）。如果通信两端使用的波特率不一致，控制台会显示乱码。在设备设置面板中通过**波特率（Baud Rate）**设置。参见[设备](Devices.md)。

## 内置解析器（Built-In parser / Native）

无需编写代码的帧解析器。你用 JSON 描述符描述帧布局，SerialAgent 用参数化的 C++ 模板进行解析，无需编写 Lua 或 JavaScript。"Built-In（内置）"是界面中显示的名称，内部标识符称之为 *Native*。参见[帧解析器参考](Frame-Parser.md)。

## 计算数据集（Computed dataset）

其数值取自数值转换（value transform）而非直接取自帧的数据集，这意味着它不读取帧索引。如果某个转换从不读取 `value`，其数据集就是计算数据集。旧版本称之为虚拟数据集（virtual datasets）。参见[派生数值](Derived-Values.md)。

## 连接方式（Connection）

设备使用的链路类型（UART、网络、Bluetooth LE，或 Modbus、CAN Bus 等扩展连接），在设备设置面板中通过**连接方式（Connection）**选择器选择。参见[设备](Devices.md)。

## 控制台（Console）

在任何解析之前以 ASCII 或十六进制显示原始传入字节的面板。在仅控制台模式下，它就是完整视图。你可以在这里确认设备正在发送数据、波特率正确以及帧分隔符匹配。参见[运行模式](Operation-Modes.md)。

## 控制循环（Control Loop）

与项目并行运行的可选 `setup()` / `loop()` 脚本，用于驱动输出、自动化设备或计算派生数值。参见[控制循环](Control-Loop.md)。

## CSV

逗号分隔值（Comma-separated values）。`1,2,3` 这一行就是 `Serial.println("1,2,3")` 发送的内容，在快速绘图中它会变成三条曲线。参见[运行模式](Operation-Modes.md)。

## 仪表盘（Dashboard）

一旦帧被解析出至少一个数据集数值，就取代控制台的实时控件网格。项目文件决定控件的排列方式；在快速绘图中它们会自动生成。参见[控件参考](Widget-Reference.md)。

## 数据集（Dataset）

单个具名数据通道，例如一路温度或加速度计的一个轴。它把帧中的一个位置映射为数值、标题、单位、范围和控件。数据集位于分组内部。参见[数据集标识模型](Identity-Model.md)。

## 数据集 ID / 唯一 ID（Dataset ID / Unique ID）

一个数据集携带三个容易混淆的数字，混淆它们是最常见的项目编辑陷阱。**数据集 ID（dataset ID）**是它在所属分组中的槽位（0、1、2……）。变更类 API 调用用它定位，且在数据集重排、插入或删除时会重新分配。**唯一 ID（unique ID）**是一个稳定的标识符，编辑项目时不会改变；脚本和变量表把它用作键。**帧索引（frame index）**指明数值从帧的哪个字段读取。参见[数据集标识模型](Identity-Model.md)。

## 设备（Device）

SerialAgent 读取数据的任何对象：串口上的开发板、网络套接字、Bluetooth LE 外设、PLC、MQTT 代理服务器、进程或正在回放文件。项目可以有一个设备，或通过扩展功能支持多个设备（扩展功能，SerialAgent 按开源路线图逐步实现）。每个设备有自己的连接、帧检测、解码器和帧解析器。参见[设备](Devices.md)。

## 驱动（Driver）

与单个设备通信的组件（UART、TCP/UDP、Bluetooth LE、MQTT、Modbus、CAN Bus、音频、USB、HID、进程 I/O）。驱动在源边界为每一帧打上到达时间戳。参见[设备](Devices.md)。

## 扩展（Extension）

扩展 SerialAgent 的附加组件：主题、帧解析器、项目模板或插件（见插件）。你在**扩展管理器**对话框中浏览、安装、更新和卸载扩展。参见[扩展](Extensions.md)。

## 文件夹（Folder）

项目编辑器中可命名的可折叠容器，用于组织分组、变量表或工作区。文件夹可以任意深度嵌套。它们纯粹用于组织管理，在所有构建中都可用。叶子分组文件夹还可以折叠为单个聚合的仪表盘工作区。参见[使用文件夹组织项目](Project-Editor.md)。

## 帧（Frame）

来自设备的一个完整数据单元，由帧检测设置界定边界。当你的 Arduino 打印 `21.5,48` 这一行时，那就是一帧。SerialAgent 将每帧解析为数据集数值，进而更新仪表盘。参见[数据流](Data-Flow.md)。

## 帧检测 / 分隔符（Frame detection / Delimiters）

SerialAgent 判定一帧在哪里结束、下一帧在哪里开始的方式：仅结束分隔符、仅起始分隔符、起始 + 结束分隔符、无分隔符，或固定长度（每帧字节数相同）。`Serial.println("21.5,48")` 以换行符结尾，因此使用仅结束分隔符并设为 `\n`，就能得到每行一帧。参见[数据流](Data-Flow.md)。

## 帧索引（Frame index）

字段在已解析帧中的位置，从 1 开始计数。一个数据集从一个帧索引读取数值。索引 0 为保留值。参见[数据集标识模型](Identity-Model.md)。

## 帧解析器（Frame parser）

把原始帧转换为有序数值列表的逻辑。它可以是内置解析器、JavaScript `parse(frame)` 函数，或等价的 Lua 函数。参见[帧解析器参考](Frame-Parser.md)。

## 分组（Group）

容纳相关数据集、并可通过分组控件将其一起显示的容器。分组用于组织项目树。参见[项目编辑器](Project-Editor.md)。

## 分组控件（Group Widget）

分组用来一起显示其数据集的控件，例如数据网格（Data Grid）、多曲线图（Multi-Plot）、加速度计（Accelerometer）、GPS 地图（GPS Map）或 3D 曲线图。部分分组控件需要带有特定标签的数据集，例如加速度计恰好需要三个标签为 X、Y 和 Z 的数据集。旧版本称之为复合控件（composite widgets）。参见[控件参考](Widget-Reference.md)。

## 历史记录器（Historian）

将每次会话记录到数据库中，以便浏览、搜索和回放的扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。旧版本称之为会话数据库（Session Database）。参见[历史记录器](Historian.md)。

## 宏（Macro）

从宏窗口针对正在运行的应用程序执行的临时 JavaScript 或 Lua 脚本，或单条手动输入的命令。宏无需通过 API 服务器即可在进程内调用所有已注册的 API 命令，并且不绑定到某个项目。参见[宏](Macros.md)。

## 通知（Notification）

级别为 Info、Warning 或 Critical 的仪表盘事件扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现），由脚本（帧解析器、转换、控制循环）、报警区间或 API 发布。事件按自由命名的通道分组，显示在通知日志控件中，并可选用操作系统原生桌面通知。参见[通知](Notifications.md)。

## 运行模式（Operation mode）

连接如何处理传入数据：**仅控制台（Console Only）**（不解析）、**快速绘图（Quick Plot）**（自动绘制按 SerialAgent 检测到的格式的每行数值），或**项目文件（Project File）**（使用 `.ssproj` 解析）。参见[运行模式](Operation-Modes.md)。

## 插件（Plugin）

通过 TCP/JSON 或 gRPC 连接到 SerialAgent API 服务器的外部程序（Python 脚本或原生二进制文件），用于提供自定义实时数据处理、可视化或分析。你从扩展管理器安装插件，并用其运行按钮启动。参见[扩展](Extensions.md)。

## Pro / 免费版（Pro / Free）

上游 Serial Studio 分为 GPL 开源版本和闭源 Pro 版本；SerialAgent 是遵循 GPLv3 的开源项目，按开源路线图逐步实现扩展功能。原 Pro 模块涉及输出控件、Modbus、CAN Bus、MDF4、3D、图像视图、瀑布图、文件传输协议和历史记录器等。参见功能对比。

## 问题中心（Problem Center）

列出当前会话持续性诊断信息的窗口：项目配置错误、链路状况、脚本错误和加载失败的扩展，每条都附有原因和解决办法。**连接诊断**还在同一列表中加入对计算机的自检（端口权限、蓝牙状态、主机可达性、音频访问）。参见[问题中心](Problem-Center.md)。

## 项目文件（`.ssproj`）

定义仪表盘的 JSON 文档：帧检测、分组、数据集、控件、解析器脚本和转换。你在项目编辑器中创建和编辑它。参见[项目编辑器](Project-Editor.md)。

## 快速绘图（Quick Plot）

零配置模式：把每一行视为一帧，把该行中的每个字段视为一个数据集，为每个字段自动创建一条曲线。`Serial.println("21.5,48")` 无需任何设置就能生成两条曲线。参见[运行模式](Operation-Modes.md)。

## 设置面板（Setup panel）

标题为**设备设置（Device Setup）**的可折叠面板，在其中选择运行模式、配置 I/O 接口、选择设备的连接方式与参数，以及启用导出。参见[设备](Devices.md)。

## 数值转换（Value transform）

作用于单个数据集的脚本（JavaScript 或 Lua），在解析之后、显示之前对数值进行校准、滤波或转换。参见[数据集数值转换](Dataset-Transforms.md)。

## 变量（Variables）

按变量表（Variables tables）分组的具名数值，由帧解析器、数值转换和脚本读写，用于校准常量和跨数据集共享的数值（扩展功能，SerialAgent 按开源路线图逐步实现）。旧版本称之为数据表（data tables）或共享内存。参见[变量](Variables.md)。

## 控件（Widget）

仪表盘上的可视化元素，例如曲线图、仪表、指南针、GPS 地图或数据网格。数据集和分组决定用哪个控件来渲染自己。参见[控件参考](Widget-Reference.md)。

## 工作区（Workspace）

已保存的控件可见性及仪表盘布局排列。有了工作区，一个项目可以针对不同任务呈现不同视图。参见[工具栏参考](Toolbar-Reference.md)。

## 界面名称与 API 名称（User names and API names）

如果你手动编辑 `.ssproj` 文件或调用 API，就需要这张表。界面和本手册使用左侧的名称；项目文件、API 和脚本保留右侧较早的内部名称，以便现有项目和集成继续正常工作。

| 界面和手册中的名称 | 项目文件、API 和脚本中的名称 |
|---------------------------|--------------------------------------------|
| 设备（Device） | source（`sources`、`sourceId`、`project.source.*`） |
| 内置解析器（Built-In parser） | Native（`frameParserLanguage` 2，原生模板；完整编号为 0 JavaScript、1 Lua、2 Native、3 Expression） |
| 分组控件（Group Widget） | group `widget` |
| 变量、变量表、变量项（Variables, Variables table, variable） | data tables、table、register（`tableGet()`、`tableSet()`） |
| 计算数据集（Computed dataset） | virtual dataset（`virtual`） |
| 画布控件（Canvas Widget） | painter（`"painter"`、`project.painter.*`） |
| 历史记录器（Historian） | sessions（`sessions.*`，"Session Databases" 文件夹） |
| 控制循环（Control Loop） | control script |

## 另请参阅

- [快速上手](Getting-Started.md)：安装、连接并读取你的第一帧。
- [概念](Concepts.md)：在一页内看懂从设备到仪表盘的完整链条。
- [数据集标识模型](Identity-Model.md)：深入讲解索引与 ID 的区别。
- [数据流](Data-Flow.md)：从原始字节到控件的完整路径。
- [常见问题](FAQ.md)：常见疑问解答。
