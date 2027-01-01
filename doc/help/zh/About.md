# 关于 Serial Studio 与 SerialAgent

如果你的 Arduino 或 ESP32 用 `Serial.println` 打印 `21.5,48,1013` 这样的数据行，Serial Studio 在快速绘图（Quick Plot）模式下无需任何配置就能把它们画成曲线。想画下你的第一行数据，请打开 [快速上手](Getting-Started.md)。本页介绍项目的由来以及 4.x 系列的功能面貌。SerialAgent 是 Vortek DigiTech 基于 Serial Studio 开源成果构建、完全遵循 GPL-3.0 的离线中文版本，按开源路线图逐步实现各项扩展功能。

## 作者

Serial Studio 由 **Alex Spataru** 创建。该项目最初是他为卫星与漫游车地面站工作开发的个人工具，至今主要由 Alex 开发，同时有 [GitHub](https://github.com/Serial-Studio/Serial-Studio) 上开源社区的贡献。任何人都可以在 GPL-3.0 下阅读源代码、提交问题（issue）和提交补丁。上游可选的 Pro 版本为开发提供资金支持。

## 项目起源的问题

在创造 Serial Studio 之前，Alex 在大学期间参与过 [CanSat 竞赛](https://cansatcompetition.com/)，后来还参加了 [NASA 人类探索漫游车挑战赛（NASA Human Exploration Rover Challenge）](https://www.nasa.gov/learning-resources/nasa-human-exploration-rover-challenge/)。CanSat 项目自带了为那次比赛遥测格式专门定制的地面站软件。每一次协议调整都意味着又一个深夜耗在仪表盘代码里，而不是花在硬件上。其他队伍和之后的几届学生也遇到了同样的事：微控制器通过串口线打印传感器数值，而总得有人围着这些数据写一个定制的图形界面。

第一个通用化的尝试是一个名为 **SigLAB** 的个人项目。它跑通了，而且在当时它的数据模型就已经与协议无关，仪表盘也已经是数据驱动的。后来它改名并迁移到了自己独立的 GitHub 组织下，为外部贡献者留出了空间。

2020 年 10 月 18 日，SigLAB 的代码库被导入到 [github.com/Serial-Studio](https://github.com/Serial-Studio) 下的一个新仓库。本仓库字面意义上的第一个提交信息是 *"Initial commit from SigLAB codebase"*，项目也由此启用了现在的名字。

发布博文 *Introducing Serial Studio*（2020 年 12 月 29 日）开篇那句话至今仍准确地描述着这个项目：

> *你是否曾需要把微控制器的数据显示在仪表盘上，结果花在开发（和修补）仪表盘软件上的时间，比花在 MCU 项目本身上的时间还多？*

## 理念

自 2020 年以来，有三个理念从未改变：

1. **一个工具，适配多种设备。** 每换一种微控制器就重写一套仪表盘，实在不应该。在项目文件（在 Project Editor 中构建的 `.ssproj`）里把数据描述一次，每个逗号分隔的值就会成为一个数据集：一个有名字的数值，并配上曲线图、仪表或柱状条。
2. **让微控制器保持简单。** 最初的博文提供了两种模式：设备发送自描述的 JSON 帧，或者发送裸 CSV 而把仪表盘布局放在 PC 端。Serial Studio 保留了第二种思路（如今已没有 Auto/Manual 开关），并且帧解析现在完全由项目文件在 PC 端配置。帧解析器是一段小脚本，把设备发来的一行文字变成数值，这意味着你的固件可以继续打印逗号分隔的值。
3. **GPL 核心，上游另有可选 Pro。** Serial Studio 的源代码是 GPL-3.0。从源码编译的 GPL 构建包含开源功能集：串口/UART、TCP、UDP、WebSocket、HTTP、Bluetooth LE、标准控件（见 [控件参考](Widget-Reference.md)）、快速绘图、完整的项目编辑器、CSV 导出、API 服务器以及 Lua/JavaScript 帧解析器。上游官方二进制还附加了商业 Pro 功能，按上游的许可与试用条款提供；GPL 构建则始终保持免费。SerialAgent 专注于 GPLv3 开源形态，不包含商业授权或付费版本。

## 项目的演进

随着用户带着新硬件找上门来，Serial Studio 一个驱动一个驱动地成长起来。大多数新增功能都不是事先规划好的：有人提出一个具体需求，而它一旦跑通，就被泛化成了通用能力。

### 连接能力（按落地顺序）

这张表并不完整。其余部分（包括免费的 WebSocket 和 HTTP，以及 Pro 的 OPC UA）见 [通信协议](Communication-Protocols.md)。Edition（版本）列标出了每个驱动在上游属于 Free 还是 Pro（SerialAgent 中的对应扩展功能按开源路线图推进）。

| 驱动 | 落地时间 | 上游版本 | 推动它的需求 |
|------|----------|----------|--------------|
| Serial/UART | 2020 年 10 月 | Free | 最初继承自 SigLAB 的传输方式。 |
| TCP 和 UDP | 2021 年初（UDP 组播为 2021 年 10 月） | Free | 让 Serial Studio 跑在与设备不同的机器上。从这时起，“Serial Studio”这个名字在字面上不再局限于串口。 |
| MQTT | 2021 年 2–3 月 | Pro | 希望经由代理服务器（broker）桥接一批设备的物联网用户。包含发布者与订阅者。 |
| Bluetooth Low Energy | 2022 年 2 月 | Free | 无需 USB 线的无线传感器与开发板（ESP32、nRF52）。基于 GATT 服务和特征值。 |
| 音频输入 | 2025 年 7 月 | Pro | 作为高速模拟输入的麦克风与线路输入。它引入了仪表盘其他部分也复用的 FFT 流水线。 |
| Modbus 和 CAN Bus | 2025 年 12 月 | Pro | 首批工业驱动。带寄存器映射导入器的 Modbus TCP 与 RTU；带 DBC 导入器的 CAN 总线。 |
| Raw USB (libusb) | 2026 年 2 月 | Pro | 使用厂商自定义 USB 端点而非 CDC 串口描述符的设备，例如逻辑分析仪和自定义采集板。 |
| HID 与 Process I/O | 2026 年 3 月 | Pro | 面向游戏控制器和自定义 HID 固件的 HID；用于接入 `socat`、`nc` 或 Python 脚本输出的 Process I/O。 |

### 可视化与分析

2020 年底的控件集只有折线图、仪表、柱状图和 GPS 地图。它慢慢扩充成今天的控件集，沿途较大的新增项有：

- **XY 图**（2024 年 11 月，免费），用于任意的 x/y 映射，而不以时间为横轴。
- **3D 图**（2025 年 5 月，Pro）。它在 CPU 上渲染而非使用 Qt3D，因此不需要独立显卡。
- **Image View（图像视图）**（Pro）：实时摄像头画面。
- **Canvas 控件**（Pro，2026 年 5 月）：由 JavaScript `paint(ctx, w, h)` 回调驱动、可用脚本编程的 Canvas2D 风格画布，用于任何标准控件都不适合的定制可视化。
- **FFT Plot**（免费）与 **Waterfall / 频谱图**（Pro），2026 年 4 月。它们共用同一套按数据集配置的 FFT 设置。

### 1.0 到 2.0 的重写

Serial Studio 1.x 是一个能用的仪表盘，但架构上有明显局限。帧解析围绕最初博文里的 JSON 与 CSV 之分写死在代码里，任何新的帧格式都意味着要改 C++ 再发一个新版本。UI 由最初的 SigLAB 控件拼成，随着新可视化形式不断增加，扩展起来并不干净。

2.0 版本实际上是一个与旧版同名的全新应用，整个 UI 基于 Qt Quick 从零重建。不过最大的变化是 **JavaScript 帧解析器**：每个项目携带一小段 `parse(frame)` 函数，任何分帧约定（分隔符、定长、键值对、自定义二进制）都能处理而无需重新编译。这把 Serial Studio 从一个 CSV/JSON 查看器变成了通用遥测工具。

### 2.0 到 3.0 的重写

3.0 版本为追求速度重建了数据通路，可见的功能集几乎没变。帧管道经过重新设计，使仪表盘能处理 256 kHz 以上的帧率，CI 基准测试也以这一数字为门槛。

随后的 3.x 系列（2024 年 10 月的 v3.0.0 到 2026 年 3 月的 v3.2.7）以增量为主：上文提到的连接与可视化增长都落在了这一阶段。2025 年中加入了任务栏和窗口管理器，仪表盘控件像应用窗口一样浮动、吸附和平铺；API 服务器（基于 TCP 的 MCP，2025 年 7 月）则向外部程序开放了项目与实时数据。

### 3.0 到 4.0 的重写

4.0 版本（当前发布线）把定位从“展示遥测数据”拓宽为“支撑一个操作员可以值守一整班的测控站”。它新增了：

- 共享数据总线（Variables，变量）和按数据集配置的转换（transform），让标定和派生数值保存在项目里而不是固件里；并在 JavaScript 之外为帧解析和转换引入了 Lua 引擎（LuaJIT 2.1，5.1 语法）。
- 带回放和 PDF 报告的历史记录（Historian）功能。
- 输出（控制）控件和控制循环（Control Loop）脚本 SDK，使 Serial Studio 既能读取设备，也能驱动设备。
- 操作员部署（Operator deployments）与项目锁（Project Lock），让工程师能把固定的仪表盘交给操作员而不暴露编辑器。
- AI 集成：外部代理通过 MCP 和 gRPC 访问同一组命令，应用内助手也使用这些命令。

3.x 的项目文件可以直接原样加载。

## 项目现状

### Variables：共享数据总线（Pro）

每个项目都带有一张自动生成的**系统表**，为每个数据集提供 `raw:<id>` 和 `final:<id>` 变量；此外还可以有用户自定义表，存放 `Constant`（项目期常量）和 `Computed`（逐帧计算）变量。帧解析器、数值转换和输出控件都读写同一组变量，因此一次传感器标定只需写一处。见 [变量](Variables.md)。

### 按数据集配置数值转换（Pro）

每个数据集都可以携带一小段 Lua 或 JavaScript 代码，定义返回数值的 `transform(value)` 函数。转换在项目加载时编译一次，此后逐帧运行。转换还可以派生出计算数据集（没有帧索引，完全由其他变量算出），滑动平均、变化率和派生 KPI 就是这样成为独立数据集的。见 [数据集数值转换](Dataset-Transforms.md)。

### 输出（控制）控件（Pro）

按钮、开关、滑块、旋钮、文本框和自由形式的输出面板（Output Panel）把数据*发回*给设备。每个控件运行一段 JavaScript 模板，把 UI 状态转换成字节，无论设备讲的是 GCode、Modbus、CAN 还是自定义二进制格式。发送测试对话框（Transmit Test Dialog）会在发出真实命令前预览线上输出。见 [输出控件](Output-Controls.md)。

### 控制循环与脚本 SDK（免费开源）

控制循环是一段 `setup()` / `loop()` 脚本，模型与 Arduino sketch 相同，由 Serial Studio 在设备连接期间放到工作线程上运行。你可以在项目编辑器的 **Project Scripts > Control Loop** 下找到它；每个项目携带一个。通过 `io.*` 脚本 SDK，循环可以发送唤醒序列、按定时器轮询寄存器或步进状态机，而无需改动固件。看门狗为每次调用设定了时间上限，因此慢脚本不会卡住解析或 UI。该循环本身不需要许可证；其中部分调用（通知、Variables 表）在上游属于 Pro。见 [控制循环](Control-Loop.md)。

### Historian（历史记录，Pro）

Serial Studio 可以把会话记录到 SQLite `.db` 文件中，解析后的帧、原始字节、表格快照和项目元数据都放在这一个文件里。你在 Historian 中浏览、打标签和导出会话。SQLite Player 沿与实时数据相同的路径回放存储的会话，因此仪表盘和报告在录制数据上的表现完全一致。Session Reports 把同一个数据库变成排版好的 PDF，包含封面、测试信息、摘要和各参数图表章节。见 [历史记录](Historian.md) 和 [会话报告](Session-Reports.md)。

### 文件传输（Pro）

内置了 XMODEM、YMODEM 和 ZMODEM，用于固件上传与日志提取。ZMODEM 支持在中断后恢复传输。上游将文件传输列为 Pro 功能；仅用 GPL 模块从源码编译的构建不包含它（SerialAgent 按开源路线图逐步实现）。见 [文件传输](File-Transmission.md)。

### 操作员部署（Operator deployments，Pro）

部署是一个保存好的原生启动器（`.lnk` / `.app` / `.desktop`），用固定的运行时参数（隐藏工具栏、可选自动连接和全屏）打开指定项目。操作员面对的是一个图标，而不必到处找正确的 `.ssproj`。上游生成部署需要 Pro 许可证，目标机器也需要 Pro 构建：GPL 构建会拒绝这些运行时参数并启动失败。见 [操作员部署](Operator-Deployments.md)。

### 项目锁（Project Lock，所有构建）

项目锁在项目编辑器前加了一道密码门（加盐 PBKDF2-SHA256，存储在项目文件中），让操作员能运行仪表盘，却不能在值守中途改接解析器或挪动控件。它不受许可证门槛限制。项目锁和部署并不是安全边界；它们只是区分操作员与工程师的角色。见 [项目锁](Project-Lock.md)。

### AI 集成

- **API 服务器，基于 TCP 的 MCP（GPL 构建和上游 Pro 均有）。** API 服务器默认关闭。在 **Preferences > General > API & Plugins** 下启用后，它监听 TCP 端口 7777。它是一个带大型命令集的 JSON-RPC API（GPL 构建为子集），外层封装了 Model Context Protocol，因此任何 MCP 宿主（Claude Desktop、自定义代理、自动化脚本）都能读取实时数值、编辑项目和管理会话。gRPC 服务器（端口 8888）仅在 API 服务器启用时启动。见 [API 参考](API-Reference.md) 和 [gRPC 服务器](gRPC-Server.md)。
- **应用内 AI 助手（上游 Pro）。** 一个自带密钥（bring-your-own-key）的聊天面板，替你修改项目。接入了多家提供商：Anthropic、OpenAI、Google Gemini、DeepSeek、Groq、OpenRouter 和 Mistral，外加任何兼容 OpenAI 的本地服务器（Ollama、llama.cpp、LM Studio、vLLM），支持完全离线使用。见 [AI 助手](AI-Assistant.md)。

应用内 AI 助手调用的命令与 API 服务器相同。只读命令直接执行不询问。默认情况下，任何会修改项目的操作都会显示批准/拒绝卡片；助手面板顶部工具栏设置菜单中的 **Auto-approve edits（自动批准编辑）** 开关允许可逆修改不经询问直接执行（默认关闭）。连接控制（连接/断开、`io.*` 设备设置）保持阻止状态，直到你在同一菜单中勾选 **Allow device control（允许设备控制）**；即使勾选后，每次此类调用仍会要求确认，因此错误的回答不会让你在值守中途掉线。

## 去哪里进一步了解

源代码与发布版本位于 [GitHub](https://github.com/Serial-Studio/Serial-Studio)，问题讨论在 [Discussions](https://github.com/Serial-Studio/Serial-Studio/discussions)，缺陷反馈在 [Issues](https://github.com/Serial-Studio/Serial-Studio/issues)，[快速上手](Getting-Started.md) 则会带你完成第一个项目。

SerialAgent 由 Vortek DigiTech 维护，遵循 GPL-3.0 开源协议发布；上游 Serial Studio 的版权与署名归原作者 Alex Spataru 及社区贡献者所有。
