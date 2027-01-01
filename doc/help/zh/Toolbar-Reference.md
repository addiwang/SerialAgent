# 工具栏与按钮参考

你的开发板每秒打印一次 `23.5,48.1`，而你想把它画成曲线。在右侧的**设置面板**中，在**连接方式**选择器里选 **UART**，从下拉列表中选择串口以及与你程序中 `Serial.begin()` 一致的波特率，选择**快速绘图（自动检测格式）**，然后点击顶部工具栏上的**连接**。第一行数据解析成功后就会立即出现曲线图。如果**连接**按钮是灰色的，说明尚未设置串口或波特率。更完整的入门步骤见 [快速上手](Getting-Started.md)。

快速绘图无需项目文件即可使用。每个按钮都有悬停提示（tooltip），鼠标悬停时即可看到。在 macOS 上，下文快捷键中的 Ctrl 请理解为 Cmd（Command）键。

标注 **（扩展功能）** 的按钮属于扩展功能，SerialAgent 按开源路线图逐步实现。在部分基础构建中，这些扩展功能按钮可能不会显示。

## 主窗口概览

Serial Studio 运行时，其窗口由几个固定区域组成：

| 区域 | 位置 | 参考章节 |
|------|------|----------|
| **主工具栏** | 窗口顶部 | 主工具栏 |
| **设置面板** | 右侧 | 设置面板 |
| **控制台 / 仪表盘** | 中央 | 控制台工具栏、仪表盘控件工具栏 |
| **任务栏** | 仪表盘底部 | 仪表盘任务栏 |
| **开始菜单** | 从任务栏打开 | 仪表盘开始菜单 |

中央视图初始显示**控制台**。当第一帧有效数据（来自设备的一条完整消息）被解析后，视图会自动切换到**仪表盘**。[运行模式](Operation-Modes.md) 说明了这一切换的判定逻辑。

## 主工具栏

工具栏横贯窗口顶部。下文按从左到右的顺序列出各分区。[操作员应用](Operator-Deployments.md)（一种仅显示仪表盘的锁定运行环境）会隐藏整个工具栏。

### 项目分区

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **项目编辑器** | <img src="cmd:app.projectEditor" alt="Project Editor" width="16" height="16"> | 打开[项目编辑器](Project-Editor.md)，创建或修改 JSON 布局。 | |
| **打开项目** | <img src="cmd:project.open" alt="Open Project" width="16" height="16"> | 打开已有的 `.ssproj` / `.json` 项目并切换到项目文件模式（数据帧由你自己的 `.ssproj` 项目解析）。 | |
| **打开 CSV** | <img src="cmd:csv.open" alt="Open CSV" width="16" height="16"> | 回放录制的 CSV 文件，就像实时传感器数据一样。 | 设备已连接或 CSV 播放器已打开时禁用。见 [CSV 导出与回放](CSV-Export-Playback.md)。 |
| **打开 MDF4**（扩展功能） | <img src="cmd:mdf4.open" alt="Open MDF4" width="16" height="16"> | 回放 MDF4 文件，就像实时数据一样。 | 设备已连接或 MDF4 播放器已打开时禁用。见 [MDF4](MDF4.md)。 |

### 助手 / 扩展分区

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **AI 助手**（扩展功能） | <img src="cmd:app.ai" alt="AI Assistant" width="16" height="16"> | 打开 [AI 助手](AI-Assistant.md)，通过对话构建和编辑项目。 | |
| **部署**（扩展功能） | <img src="cmd:app.deploy" alt="Deploy Operator App" width="16" height="16"> | 打开快捷方式生成器，为当前项目构建独立的[操作员应用](Operator-Deployments.md)。 | |
| **历史记录（Historian）**（扩展功能） | <img src="cmd:app.sessions" alt="Historian" width="16" height="16"> | 打开[历史记录](Historian.md)，浏览、回放和导出已录制的会话。 | |
| **扩展** | <img src="cmd:app.extensions" alt="Extensions" width="16" height="16"> | 浏览并安装[扩展](Extensions.md)。 | 所有构建均包含。 |

在基础开源构建中，此分区可能只包含 **扩展** 按钮，并位于第一个位置；包含扩展模块的配置下则依次显示 AI 助手、部署、历史记录和扩展。

### 偏好设置与工具

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **偏好设置** | <img src="cmd:app.preferences" alt="Preferences" width="16" height="16"> | 打开[偏好设置](Preferences.md)对话框。 | |
| **宏** | <img src="cmd:app.macros" alt="Macros" width="16" height="16"> | 交互式运行 API 命令和脚本宏。见 [宏](Macros.md)。 | |
| **远程仪表盘** | <img src="cmd:app.remoteAttach" alt="Remote Dashboard" width="16" height="16"> | 通过网络查看另一个 Serial Studio 实例的仪表盘。 | 附加远程仪表盘时，该按钮会替换最右侧的**连接**按钮。 |
| **游戏手柄**（扩展功能） | <img src="cmd:app.joysticks" alt="Joysticks" width="16" height="16"> | 配置游戏手柄，将其绑定到输出控件并启用手柄控制。见 [游戏手柄](Joysticks.md)。 | |

[问题中心](Problem-Center.md)位于**工具（Tools）**菜单和项目编辑器工具栏中。

### 驱动选择

主工具栏上没有驱动按钮。要选择驱动，请使用设置面板顶部的**连接方式**选择器（见下方“连接”一节）。每个驱动在[命令面板](Command-Palette.md)中也是一个开关命令（按 **Ctrl+K** 打开）。

| 驱动 | 扩展功能 | 文档页面 |
|------|----------|----------|
| UART（串口） | 否 | [UART](Drivers-UART.md) |
| 网络（TCP / UDP） | 否 | [网络](Drivers-Network.md) |
| 低功耗蓝牙（Bluetooth LE） | 否 | [低功耗蓝牙](Drivers-Bluetooth-LE.md) |
| 音频输入 | 是 | [音频](Drivers-Audio.md) |
| 原始 USB（Raw USB） | 是 | [USB](Drivers-USB.md) |
| Modbus | 是 | [Modbus](Drivers-Modbus.md) |
| HID | 是 | [HID](Drivers-HID.md) |
| CAN 总线 | 是 | [CAN 总线](Drivers-CAN-Bus.md) |
| 进程输入输出（Process I/O） | 是 | [进程 I/O](Drivers-Process-IO.md) |
| OPC UA | 是 | [OPC UA](Drivers-OPC-UA.md) |
| 西门子 S7 | 是 | [S7](Drivers-S7.md) |
| EtherNet/IP | 是 | [EtherNet/IP](Drivers-EtherNet-IP.md) |
| IEC 60870-5-104 | 是 | [IEC 104](Drivers-IEC-104.md) |

在连接处于活动状态或文件播放器打开时，无法更改驱动。对于包含多个设备的项目，驱动也会锁定（项目文件固定了数据源列表）。见 [设备](Devices.md)。

### 帮助与关于

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **关于** | <img src="cmd:app.about" alt="About" width="16" height="16"> | 显示应用信息和许可证详情。 | |
| **示例** | <img src="cmd:app.examples" alt="Examples" width="16" height="16"> | 浏览示例项目，首次打开时从 GitHub 下载（需要联网）。 | |
| **帮助中心** | <img src="cmd:app.helpCenter" alt="Help Center" width="16" height="16"> | 打开本文档、常见问题（FAQ）和 Wiki。 | 也位于开始菜单中。 |
| **命令面板** | <img src="cmd:palette.open" alt="Command Palette" width="16" height="16"> | 打开[命令面板](Command-Palette.md)。 | **Ctrl+K**。 |

### 连接（固定在右侧）

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **连接 / 断开连接** | <img src="cmd:io.toggleConnection:checked" alt="Connect" width="16" height="16"> <img src="cmd:io.disconnect" alt="Disconnect" width="16" height="16"> | 打开或关闭到已配置设备的连接。这是一个切换按钮：第一个图标对应连接，连接成功后图标和文字都会变为**断开连接**。 | 连接未完整配置以及 CSV / MDF4 / 会话播放器打开时禁用。 |

## 设置面板

设置面板停靠在窗口右边缘。在这里选择数据解析方式、使用的驱动以及要记录的内容。如果仪表盘需要更大空间，可拖动面板左边缘调整其宽度。

### 运行模式

在运行模式分组中选择[运行模式](Operation-Modes.md)：

| 选项 | 功能 |
|------|------|
| **仅控制台（不解析）** | 原始字节直接送入终端显示。无控件，不解析。 |
| **快速绘图（自动检测格式）** | 无需设置即可绘制设备发送的每一行数据。自动识别逗号、制表符或空格分隔的数值、名称与数值对、单位以及单行 JSON。 |
| **通过项目文件解析** | 使用 `.ssproj` 项目解析数据帧并构建自定义仪表盘。点击**选择项目文件**选取文件。连接期间或文件播放器打开时禁用。 |

### 连接

- **连接方式**选择器：选择当前驱动，上方驱动表中的每个驱动对应一个选项。选择不同驱动会在下方切换为该驱动专属的设置面板（UART 为串口与波特率，网络为主机与端口，以此类推）。见[通信协议](Communication-Protocols.md)以及 [驱动](Drivers-UART.md)下的各驱动页面。
- 当启用 [TCP API](API-Reference.md) 时，面板标题栏会出现 **API 服务器**状态指示器，显示是否有客户端已连接。

如果项目包含两个或更多设备，单驱动控件会替换为**打开项目编辑器**按钮，因为数据源列表由项目文件定义。见 [设备](Devices.md)。

### 数据导出

这些开关用于在会话中启用记录。每个开关写入各自的文件或存储，可独立切换。在仅控制台模式下，CSV 表格、历史记录数据库和 MDF4 记录被禁用，而控制台日志开关仍可用：

| 开关 | 记录内容 | 参考文档 |
|------|----------|----------|
| **CSV 表格** | 包含每一帧已解析数据的 `.csv` 文件。 | [CSV 导出与回放](CSV-Export-Playback.md) |
| **历史记录数据库**（扩展功能） | 数据库中的一个 SQLite 会话。 | [历史记录](Historian.md) |
| **MDF4 记录**（扩展功能） | ASAM MDF4 测量文件。 | [MDF4](MDF4.md) |
| **控制台日志**（扩展功能） | 原始控制台数据流的完整文本记录。 | 下文“控制台日志文件位置” |

开始菜单的导出子菜单与这些开关相对应。在那里控制台日志开关称为**控制台文本记录（Console Transcript）**，但对应的是同一个记录器。

### 控制台日志文件位置

控制台日志属于扩展功能。每份记录保存在工作区的 `Console/<subfolder>/` 目录下，其中 `<subfolder>` 为项目标题（项目文件模式）、`Quick Plot` 或 `Console`（仅控制台模式）。文件命名为 `yyyy_MMM_dd HH_mm_ss.txt`。多设备仅控制台会话会在文件名后追加 `_deviceN`。写入前会剔除 ANSI 转义序列，文件编码为带字节顺序标记（BOM）的 UTF-8。

## 控制台工具栏

控制台工具栏可直接使用，其中**附加（Attach）**按钮用于打开文件传输功能（扩展功能）。[控制台](Operation-Modes.md)是你首先看到的界面，输出区上方有一排功能区工具栏，下方有一行发送栏。

### 功能区工具栏

| 控件 | 分组 | 功能 |
|------|------|------|
| **清空（Clear）** | 工具 | 清除控制台输出内容。 |
| **查找（Find）** | 工具 | 打开控制台内搜索栏（区分大小写、上一个与下一个匹配项、关闭）。 |
| **折叠（Collapse）** | 工具 | 将重复的行合并为单条显示。 |
| **注释（Annotations）** | 工具 | 打开字节注释面板：用解码器标注接收到的字节并进行检查。 |
| **自动回复（Auto Reply）** | 工具 | 打开[自动回复规则表](Console-Automation.md)：当接收到的消息匹配某条规则时发送回复。在密封部署会话中隐藏。 |
| **颜色（Colors）** | 工具 | 打开[颜色规则](Console-Automation.md)：用指定颜色显示 `ERROR` 等关键词。 |
| **总线监视器（Bus Monitor）** | 工具 | 打开[总线监视器](Bus-Monitor.md)（扩展功能）：显示总线上的报文及其时间信息，并提供 Modbus RTU 故障诊断。 |
| **暂停 / 继续（Pause / Resume）** | 工具 | 冻结控制台显示，后台仍继续记录数据。 |
| **文本（Text）/ Hex（Hex）** | 格式 | 切换显示模式。 |
| **设置（Settings）** | （无） | 打开下方说明的弹出窗口。 |

**设置**弹出窗口包含 **显示时间戳（Show Timestamp）**、**回显（Echo）**、**模拟 VT-100（Emulate VT-100）** 和 **ANSI 颜色（ANSI Colors）** 复选框（仅开启 VT-100 模拟时可启用 ANSI 颜色），一个**回滚行数（Scrollback Lines）**输入框（默认 1000，范围 100 到 100000），以及一个**循环发送间隔（ms，Cyclic Send Interval）**输入框。

开启**模拟 VT-100** 后，控制台变为交互式终端。你在控制台视图中输入的按键会被转换为 VT-100 转义序列（shell 和菜单式固件使用的终端协议）并发送给已连接的设备。

### 发送栏

| 控件 | 功能 |
|------|------|
| **附加（Attach）** | 通过[文件传输](File-Transmission.md)发送文件（扩展功能）。 |
| 输入框和 **发送（Send）** | 按 Enter 键或点击发送按钮发送文本。 |
| **HEX** 开关 | 将输入内容按十六进制发送。 |
| 行尾符下拉框 | **无行尾符**（默认）、**换行（New Line）**、**回车（Carriage Return）** 或 **CR + NL**。 |
| 校验和下拉框 | **无校验和**（默认）或可选的校验和方法之一。 |
| 命令库 | 历史记录、置顶命令和动作。勾选的置顶命令可以作为[命令列表](Console-Automation.md)，通过**运行列表（Run List）**或**循环（Loop）**按顺序发送。 |
| 循环发送 | 每隔“循环发送间隔”毫秒重复发送当前命令。 |

在多设备项目中，通过设备选择器选择目标设备。右键点击终端会弹出**复制**、**全选**和**清空**菜单项。

## 仪表盘开始菜单

要打开开始菜单，点击仪表盘任务栏最左侧的**菜单（Menu）**按钮。这是仪表盘的主菜单，包含工作区、动作、插件、工具和会话控制项。

| 菜单项 | 图标 | 功能 | 备注 |
|--------|------|------|------|
| **工作区** | <img src="icon:commands/workspaces" alt="workspaces" width="16" height="16"> | 选择当前工作区、显示隐藏的工作区，或编辑和删除用户工作区。底部的**新建工作区…**用于创建工作区（自定义工作区为扩展功能）。 | 子菜单。在操作员应用中隐藏**新建工作区…**。 |
| **动作** | <img src="icon:commands/actions" alt="actions" width="16" height="16"> | 列出项目的[动作](Actions.md)；点击其中一个即可执行。 | 项目未定义动作时隐藏。 |
| **插件** | <img src="cmd:app.extensions" alt="Extensions" width="16" height="16"> | 列出已安装的[插件](Plugin-Development.md)，以及**管理插件…**。 | 未安装插件时隐藏。 |
| **自动布局** | <img src="cmd:dashboard.autoLayout" alt="Auto Layout" width="16" height="16"> | 切换仪表盘窗口的自动平铺排列。 | 开关。**Ctrl+Shift+L**。 |
| **冻结仪表盘** | <img src="icon:commands/freeze" alt="freeze" width="16" height="16"> | 冻结或解冻仪表盘。启用冻结属于扩展功能；取消冻结始终可用。 | 开关。**Ctrl+Shift+F**。 |
| **另存为项目** | <img src="icon:editor/save-as" alt="save as" width="16" height="16"> | 将当前正在运行的快速绘图会话转换为可编辑的项目。 | |
| **全屏** | <img src="cmd:app.fullScreen" alt="Full Screen" width="16" height="16"> | 在主窗口全屏与窗口模式之间切换。 | 开关。 |
| **添加外部窗口** | <img src="cmd:window.external" alt="Add External Window" width="16" height="16"> | 打开第二个仪表盘窗口（用于多显示器布局）。 | |
| **关闭窗口** | <img src="cmd:window.close" alt="Close Window" width="16" height="16"> | 关闭该菜单所属的外部仪表盘窗口。 | 仅在外部窗口中出现；也是在信息亭（kiosk）模式下关闭铺满全屏窗口的方式。 |
| **导出** | <img src="icon:commands/export" alt="export" width="16" height="16"> | 记录开关子菜单：CSV 文件、MDF4 文件（扩展功能）、控制台文本记录（扩展功能）和历史记录（扩展功能）。 | 对应设置面板中的数据导出开关。控制台文本记录即设置面板中的控制台日志。 |
| **标记**（扩展功能） | <img src="cmd:session.mark" alt="Mark" width="16" height="16"> | 在当前正在录制的历史记录会话中的当前时间处添加一个[标记](Historian.md)。 | 会话开始录制前禁用。快捷键：Ctrl+Shift+B。 |
| **工具** | <img src="cmd:dashboard.startMenu" alt="Tools" width="16" height="16"> | 实用工具子菜单。开关类（显示或隐藏工具控件）：控制台、通知（扩展功能）、时钟、秒表。打开窗口类：偏好设置、历史记录（扩展功能）、文件传输（扩展功能）、AI 助手（扩展功能）。 | 任务栏上固定的**设置**快捷方式也会打开同一个偏好设置对话框。 |
| **帮助中心** | <img src="cmd:app.helpCenter" alt="Help Center" width="16" height="16"> | 打开本文档。 | |
| **关于** | <img src="cmd:app.about" alt="About" width="16" height="16"> | 显示应用信息和许可证详情。 | |
| **暂停 / 继续** | <img src="cmd:io.pause" alt="Pause" width="16" height="16"> <img src="cmd:io.pause:checked" alt="Resume" width="16" height="16"> | 暂停或恢复整个会话的数据接收。暂停还会关闭任何已打开的 CSV 或 MDF4 导出文件；继续时会新建一个文件。 | 开关。 |
| **重置** | <img src="cmd:dashboard.reset" alt="Reset" width="16" height="16"> | 清除仪表盘已绘制的历史数据，并轮换所有活动记录器（CSV、MDF4、控制台、数据库），使下一帧从新的文件或会话开始写入。 | |
| **断开连接 / 退出** | <img src="cmd:io.disconnect" alt="Disconnect" width="16" height="16"> <img src="cmd:app.quit" alt="Quit" width="16" height="16"> | 断开设备连接。在操作员应用中，此菜单项显示第二个图标**退出**，点击后直接关闭应用。 | |

## 仪表盘任务栏

任务栏横贯仪表盘底部。

| 控件 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **菜单** | <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/doc/brand/logo.svg" alt="Serial Studio logo" width="16" height="16"> | 打开开始菜单。 | 始终是最左侧的按钮。 |
| **搜索** | <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/app/rcc/icons/buttons/search.svg" alt="Search" width="16" height="16"> | 筛选已打开的控件和开始菜单项；结果显示在下拉列表中。 | 在**偏好设置 > 任务栏 > 显示搜索框**开启时显示。 |
| **固定快捷方式** | 各异 | 设置、控制台、通知、时钟、秒表、暂停 / 继续、文件传输和 AI 助手的快速开关。 | 在**偏好设置 > 任务栏 > 固定按钮**中选择显示哪些；在任务栏上拖动固定按钮可调整顺序。扩展功能工具在未包含该模块的构建中隐藏。 |
| **窗口按钮** | 每个控件一个 | 每个已打开的仪表盘控件对应一个按钮；点击可显示、聚焦或恢复该控件。中央区域溢出时可通过 **<** / **>** 箭头滚动。 | 反映当前画布上的控件。 |
| **工作区切换器** | 当前工作区名称 | 以粗体显示当前工作区。点击可打开命令面板的工作区网格。 | **Ctrl+K** 打开同一面板。切换工作区在各类构建中均可用；新建工作区属于扩展功能，且仅限项目文件模式。 |
| **布局** | <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/app/rcc/icons/buttons/auto-layout.svg" alt="Layout" width="16" height="16"> | 打开布局库：选择平铺模式（网格、主区 + 堆叠、主区 + 网格、行、列、螺旋），设置分割比例，或切换为**手动放置**。 | 应用平铺模式时高亮显示。仪表盘冻结时禁用。 |
| **冻结**（扩展功能） | <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/app/rcc/icons/buttons/freeze.svg" alt="Freeze Dashboard" width="16" height="16"> | 冻结或解冻仪表盘（提示文字为**冻结仪表盘** / **解冻仪表盘**）。 | 仅在项目文件模式下显示。 |
| **编辑工作区** | <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/app/rcc/icons/buttons/workspace-settings.svg" alt="Edit workspace" width="16" height="16"> | 编辑当前工作区。 | 仅对用户创建的工作区启用。 |
| **MQTT 状态**（扩展功能） | <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/app/rcc/icons/buttons/mqtt-on.svg" alt="MQTT connected" width="16" height="16"> <img src="https://raw.githubusercontent.com/Serial-Studio/Serial-Studio/refs/heads/master/app/rcc/icons/buttons/mqtt-off.svg" alt="MQTT disconnected" width="16" height="16"> | 显示 [MQTT 发布器](MQTT-Publisher.md)连接状态；点击查看包含代理服务器（broker）、模式和消息计数的状态弹窗。 | 仅在启用 MQTT 发布器时显示。 |

### 关于工作区的说明

自定义工作区（扩展功能，仅限项目文件模式）：**工作区（workspace）** 是保存的一组仪表盘窗口排布方式。每个项目都包含一个默认工作区。你可以添加自己的工作区，以便为同一组数据保留不同视图（例如总览界面、诊断界面），然后从开始菜单或任务栏的工作区切换器在它们之间切换。只有用户创建的工作区才能重命名或删除。

基础构建使用自动生成的布局工作区。

按 **Ctrl+K** 打开[命令面板](Command-Palette.md)，其中有一个可搜索的网格，列出所有工作区以及仪表盘的工具和已打开的控件。输入文字可筛选，使用方向键移动，Enter 键切换，Escape 键关闭面板。

## 项目编辑器工具栏

[项目编辑器](Project-Editor.md)有自己的工具栏，用于构建项目树。左侧是文件操作，其后是按创建对象分组的一系列“添加”按钮。每组中，大按钮添加常用对象，旁边的小按钮添加具体变体。

### 文件

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **新建** | <img src="cmd:editor.new" alt="New Project" width="16" height="16"> | 新建一个空项目。 | |
| **打开** | <img src="cmd:editor.open" alt="Open Project" width="16" height="16"> | 打开现有项目。 | |
| **保存** | <img src="cmd:editor.save" alt="Save Project" width="16" height="16"> | 将项目保存到磁盘。 | 仅在有未保存更改且允许保存时启用。 |
| **另存为** | <img src="cmd:editor.saveAs" alt="Save Project As" width="16" height="16"> | 以新名称保存。 | |

### 导入与恢复

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **Protobuf** | <img src="cmd:editor.importProto" alt="Import Protobuf Schema" width="16" height="16"> | 从 Protocol Buffers `.proto` 模式文件生成项目。 | 见 [自动生成项目](Auto-Generating-Projects.md)。 |
| **恢复** | <img src="cmd:editor.restoreBackup" alt="Restore Backup" width="16" height="16"> | 恢复项目最近一次的自动快照。 | 见 [备份与恢复](Backup-Recovery.md)。 |
| **锁定** | <img src="cmd:editor.lock" alt="Lock Project Editor" width="16" height="16"> | 设置密码并锁定编辑器。 | 见 [项目锁定](Project-Lock.md)。 |
| **添加设备**（扩展功能） | <img src="cmd:editor.addDevice" alt="Add Device" width="16" height="16"> | 向项目添加另一个[设备](Devices.md)。 | |

### 添加输出控件

| 按钮 | 图标 | 添加内容 |
|------|------|----------|
| **输出** | <img src="cmd:editor.addOutputPanel" alt="Add Output Panel" width="16" height="16"> | 一个[输出控件](Output-Controls.md)面板。 |
| **动作** | <img src="cmd:editor.addAction" alt="Add Action" width="16" height="16"> | 一个[动作](Actions.md)。 |
| **滑块** | <img src="cmd:editor.addOutputSlider" alt="Add Output Slider" width="16" height="16"> | 一个滑块[输出控件](Output-Controls.md)。 |
| **开关** | <img src="cmd:editor.addOutputToggle" alt="Add Output Toggle" width="16" height="16"> | 一个开关输出控件。 |
| **旋钮** | <img src="cmd:editor.addOutputKnob" alt="Add Output Knob" width="16" height="16"> | 一个旋钮输出控件。 |
| **文本框** | <img src="cmd:editor.addOutputTextField" alt="Add Output Text Field" width="16" height="16"> | 一个文本框输出控件。 |
| **按钮** | <img src="cmd:editor.addOutputButton" alt="Add Output Button" width="16" height="16"> | 一个按钮输出控件。 |

### 添加数据集

| 按钮 | 图标 | 以何种形式添加数据集 |
|------|------|----------------------|
| **数据集** | <img src="cmd:editor.addDataset" alt="Add Dataset" width="16" height="16"> | 普通数据集（无控件）。 |
| **绘图** | <img src="cmd:editor.addPlot" alt="Add Plot" width="16" height="16"> | 时间序列[曲线图](Plots.md)。 |
| **FFT 绘图** | <img src="cmd:editor.addFFT" alt="Add FFT Plot" width="16" height="16"> | FFT 频谱图。 |
| **仪表（Gauge）** | <img src="cmd:editor.addGauge" alt="Add Gauge" width="16" height="16"> | 指针式仪表盘。 |
| **条形图（Bar）** | <img src="cmd:editor.addBar" alt="Add Bar" width="16" height="16"> | 条形图。 |
| **罗盘（Compass）** | <img src="cmd:editor.addCompass" alt="Add Compass" width="16" height="16"> | 罗盘。 |

### 添加分组

| 按钮 | 图标 | 以何种形式添加分组 |
|------|------|--------------------|
| **分组** | <img src="cmd:editor.addGroup" alt="Add Group" width="16" height="16"> | 通用数据集分组。 |
| **LED 面板** | <img src="cmd:editor.addLEDPanel" alt="Add LED Panel" width="16" height="16"> | 每个数据集对应一个指示灯的面板。 |
| **图像** | <img src="icon:widgets/image" alt="image" width="16" height="16"> | [图像视图](Widget-Reference.md)（扩展功能）。 |
| **Web 视图** | <img src="cmd:editor.addWebView" alt="Add Web View" width="16" height="16"> | 网页查看器。 |
| **画布（Canvas）** | <img src="cmd:editor.addPainter" alt="Add Canvas" width="16" height="16"> | [画布](Canvas-Widget.md)控件（扩展功能）。 |
| **表格** | <img src="cmd:editor.addDataGrid" alt="Add Data Table" width="16" height="16"> | 数据表格（Data Grid）控件。 |
| **多曲线图** | <img src="cmd:editor.addMultiPlot" alt="Add Multi-Plot" width="16" height="16"> | [多曲线图（Multi-Plot）](Plots.md)。 |
| **3D 绘图** | <img src="cmd:editor.addPlot3D" alt="Add 3D Plot" width="16" height="16"> | 3D 曲线图（扩展功能）。 |
| **加速度计** | <img src="cmd:editor.addAccelerometer" alt="Add Accelerometer" width="16" height="16"> | 加速度计分组。 |
| **陀螺仪** | <img src="cmd:editor.addGyroscope" alt="Add Gyroscope" width="16" height="16"> | 陀螺仪分组。 |
| **GPS 地图** | <img src="cmd:editor.addGPS" alt="Add GPS Map" width="16" height="16"> | GPS 地图。 |

### 助手与帮助

| 按钮 | 图标 | 功能 | 备注 |
|------|------|------|------|
| **AI 助手**（扩展功能） | <img src="cmd:app.ai" alt="AI Assistant" width="16" height="16"> | 打开 [AI 助手](AI-Assistant.md)。 | |
| **帮助中心** | <img src="cmd:editor.helpCenter" alt="Help Center" width="16" height="16"> | 打开项目编辑器文档。 | |

完整的数据集与控件配置字段说明，请参阅[控件参考](Widget-Reference.md)和[项目编辑器](Project-Editor.md)页面。

## 仪表盘控件工具栏

大多数可视化控件的上边缘都有一排小图标工具栏。只有当控件卡片足够大、放得下工具栏时才会显示。缩小卡片时工具栏会自动隐藏，为数据显示留出空间。每张卡片会将自身的开关设置保存在项目文件中，因此会记住其状态。

绘图类控件共用以下按钮：

- **暂停 / 继续** 停止该控件向自身缓冲区接收新样本。暂停期间到达的样本会被丢弃，点击继续后也不会补显。其他控件和设备不受影响。图标在暂停与播放符号之间切换。
- **显示十字准星** 叠加一个跟随光标移动的跟踪十字线。
- **重置视图** 将平移和缩放恢复为默认值。在未缩放或平移前禁用。
- **坐标轴范围设置**（齿轮图标）打开**坐标轴范围配置**对话框，可在其中固定 X 轴和 Y 轴的最小值与最大值。其**重置**按钮使坐标轴恢复自动缩放。

### 曲线图（Plot）

曲线图工具栏位于每张曲线图卡片顶部。除扫描（Sweep）和触发按钮（扩展功能）外，其余按钮可直接使用。

| 按钮 | 图标 | 功能 |
|------|------|------|
| **插值** | <img src="icon:commands/interpolate-on" alt="interpolate on" width="16" height="16"> <img src="icon:commands/interpolate-off" alt="interpolate off" width="16" height="16"> | 循环切换曲线平滑方式：无（原始点）、线性、阶梯（零阶保持 ZOH）或茎状图。 |
| **显示曲线下方面积** | <img src="icon:commands/area" alt="area" width="16" height="16"> | 填充曲线下方区域。仅在启用线性插值时可用。 |
| **显示 X 轴标签** | <img src="icon:commands/x" alt="x" width="16" height="16"> | 显示或隐藏 X 轴标签。 |
| **显示 Y 轴标签** | <img src="icon:commands/y" alt="y" width="16" height="16"> | 显示或隐藏 Y 轴标签。 |
| **显示十字准星** | <img src="icon:commands/crosshair" alt="crosshair" width="16" height="16"> | 跟随光标移动的跟踪十字线。 |
| **暂停 / 继续** | <img src="icon:commands/pause" alt="pause" width="16" height="16"> <img src="icon:commands/resume" alt="resume" width="16" height="16"> | 停止该控件接收样本；见上文“仪表盘控件工具栏”中的暂停 / 继续说明。 |
| **扫描 / 触发模式**（扩展功能） | <img src="icon:commands/sweep" alt="sweep" width="16" height="16"> | 开启或关闭示波器风格的[扫描 / 触发模式](Plots.md)。仅限时间轴曲线图。 |
| **触发设置**（扩展功能） | <img src="icon:commands/trigger" alt="trigger" width="16" height="16"> | 打开**触发设置**对话框（模式、电平、斜率、保持时间、时基）。仅在扫描开启时启用。 |
| **重置视图** | <img src="icon:commands/return" alt="return" width="16" height="16"> | 将平移和缩放恢复为默认值。 |
| **坐标轴范围设置** | <img src="cmd:app.preferences" alt="Preferences" width="16" height="16"> | 齿轮图标。固定坐标轴的最小值和最大值。 |

### 多曲线图（Multi-Plot）

多曲线图工具栏可直接使用，但扫描和触发按钮属于扩展功能。按钮包括：插值、显示 X 轴标签、显示 Y 轴标签、显示十字准星、暂停 / 继续、扫描 / 触发模式、触发设置、重置视图、坐标轴范围设置。它们与上文“曲线图”一节一致，只是没有**显示曲线下方面积**（该功能不适用于叠加的多条曲线）。触发设置对话框有一个**来源（Source）**选项，用于选择触发监视哪条曲线。图表旁边有按曲线划分的图例，带显示 / 隐藏开关。[曲线图](Plots.md)页面完整介绍了这些按钮和扫描 / 触发模式。

### FFT 绘图

FFT 绘图工具栏可直接使用。按钮包括：插值、显示曲线下方面积、显示 X 轴标签、显示 Y 轴标签、显示十字准星、暂停 / 继续、重置视图、坐标轴范围设置（即上述曲线图按钮集合去掉扫描 / 触发模式和触发设置）。**插值**在原始点和插值曲线之间切换频谱显示。这里的坐标轴标签是频率（X）和幅值（Y）标签。窗口大小和采样率配置见[控件参考](Widget-Reference.md)中的 FFT 绘图条目。

### 瀑布图（Waterfall，扩展功能）

瀑布图工具栏位于每张瀑布图卡片的顶部边缘。

| 控件 | 图标 | 功能 |
|------|------|------|
| **色图（Color map）** | （下拉框） | 选择色图。顺序色图：Viridis、Inferno、Magma、Plasma、Turbo、Jet、Hot、Cividis、Cubehelix、SDR Classic、灰度、灰度（反相）。发散色图：Spectral、红/蓝、Coolwarm。 |
| **动态范围** | （双滑块） | 设置映射到色图上的 dB 下限和上限（-120 到 +20 dB）。 |
| **显示色标** | <img src="icon:commands/color" alt="color" width="16" height="16"> | 显示或隐藏颜色标尺。 |
| **显示坐标轴与网格** | <img src="icon:commands/abscissa" alt="abscissa" width="16" height="16"> | 显示或隐藏坐标轴和网格。 |
| **显示十字准星** | <img src="icon:commands/crosshair" alt="crosshair" width="16" height="16"> | 显示光标下方的频率 / 时间读数。 |
| **暂停 / 继续** | <img src="icon:commands/pause" alt="pause" width="16" height="16"> <img src="icon:commands/resume" alt="resume" width="16" height="16"> | 停止该控件接收样本；见上文“仪表盘控件工具栏”中的暂停 / 继续说明。 |

详情见[控件参考](Widget-Reference.md)中的瀑布图条目。

### GPS 地图

GPS 地图工具栏位于每张地图卡片的顶部边缘。除额外底图样式（扩展功能）外可直接使用。

| 按钮 | 图标 | 功能 |
|------|------|------|
| **自动居中** | <img src="icon:commands/crosshair" alt="crosshair" width="16" height="16"> | 让地图始终居中于最新位置。 |
| **绘制轨迹** | <img src="icon:commands/poliline" alt="poliline" width="16" height="16"> | 绘制经过的路径。 |
| **放大 / 缩小** | <img src="icon:commands/zoom-in" alt="zoom in" width="16" height="16"> <img src="icon:commands/zoom-out" alt="zoom out" width="16" height="16"> | 更改地图缩放级别。 |
| **显示天气** | <img src="icon:commands/weather" alt="weather" width="16" height="16"> | 叠加实时天气图层。 |
| **NASA 天气叠加层** | <img src="icon:commands/nasa" alt="nasa" width="16" height="16"> | 叠加 NASA GIBS 影像图层。 |
| **底图** | <img src="icon:commands/map" alt="map" width="16" height="16"> | 选择地图样式的下拉框（街道、卫星、地形等）。第一种样式默认可用；其余附加样式属于扩展功能。 |

### 3D 绘图（扩展功能）

3D 绘图工具栏位于每张 3D 曲线图卡片的顶部边缘。

| 按钮 | 图标 | 功能 |
|------|------|------|
| **插值** | <img src="icon:commands/interpolate-on" alt="interpolate on" width="16" height="16"> <img src="icon:commands/interpolate-off" alt="interpolate off" width="16" height="16"> | 平滑点与点之间的轨迹。 |
| **轨道导航（Orbit Navigation）** | <img src="icon:commands/orbit" alt="orbit" width="16" height="16"> | 拖动以围绕数据中心旋转相机视角。 |
| **平移导航（Pan Navigation）** | <img src="icon:commands/pan" alt="pan" width="16" height="16"> | 拖动以平移相机（与轨道导航互斥）。 |
| **正交视角** | <img src="icon:commands/orthogonal-view" alt="orthogonal view" width="16" height="16"> | 将相机切换到等轴测视角。 |
| **顶视 / 左视 / 前视图** | <img src="icon:commands/top-view" alt="top view" width="16" height="16"> <img src="icon:commands/left-view" alt="left view" width="16" height="16"> <img src="icon:commands/front-view" alt="front view" width="16" height="16"> | 将相机切换到标准正交视图。 |
| **自动居中** | <img src="icon:commands/center" alt="center" width="16" height="16"> | 新点到达时保持点云居中。 |
| **红蓝 3D（Anaglyph 3D）** | <img src="icon:commands/anaglyph" alt="anaglyph" width="16" height="16"> | 渲染供 3D 眼镜观看的红 / 青立体图像。 |
| **反转左右眼位置** | <img src="icon:commands/invert" alt="invert" width="16" height="16"> | 交换左 / 右眼画面（仅在开启红蓝 3D 时启用）。 |
| **瞳距（Eye Separation）** | （滑块） | 设置立体分离度（仅在开启红蓝 3D 时启用）。 |

### 图像视图（Image View，扩展功能）

图像视图工具栏位于每张图像视图卡片的顶部边缘。

| 按钮 | 图标 | 功能 |
|------|------|------|
| **导出图像** | <img src="icon:commands/camcoder" alt="camcoder" width="16" height="16"> | 将每一帧接收到的图像保存到磁盘。 |
| **打开导出文件夹** | <img src="icon:commands/pictures-folder" alt="pictures folder" width="16" height="16"> | 在文件管理器中打开导出文件夹。 |
| **放大 / 缩小** | <img src="icon:commands/zoom-in" alt="zoom in" width="16" height="16"> <img src="icon:commands/zoom-out" alt="zoom out" width="16" height="16"> | 放大图像（最小 1 倍，最大 5 倍），支持拖动平移。 |
| **显示十字准星** | <img src="icon:commands/crosshair" alt="crosshair" width="16" height="16"> | 带像素坐标的光标十字线。 |
| **滤镜** | <img src="icon:commands/color" alt="color" width="16" height="16"> | 显示滤镜下拉框（正常、灰度、高对比度、鲜艳、夜视、红外、深蓝、琥珀色）。 |

### 数据表格（Data Grid）

| 按钮 | 图标 | 功能 |
|------|------|------|
| **暂停 / 继续** | <img src="icon:commands/pause" alt="pause" width="16" height="16"> <img src="icon:commands/resume" alt="resume" width="16" height="16"> | 停止表格用新值刷新；点击继续会立即拉取最新快照，跳过暂停期间到达的数据。 |

### 加速度计

| 按钮 | 图标 | 功能 |
|------|------|------|
| **设置** | <img src="cmd:app.preferences" alt="Preferences" width="16" height="16"> | 打开配置对话框（最大 G 值量程）。 |

### 无工具栏的控件

以下控件没有工具栏，直接与它们交互即可：

- **条形图、仪表、读数表（Meter）、罗盘、时钟** 是双页滑动视图，设置项不藏在菜单里。左右滑动，或点击底部的页面指示圆点，即可在模拟表盘与大字数字读数之间切换。当前页按控件各自保存。
- **陀螺仪** 和 **LED 面板** 仅用于显示：没有可点击项，只负责呈现数据。
- **秒表** 自带 **开始 / 停止**、**计圈（Lap）** 和 **重置** 按钮以及计圈表格；见[控件参考](Widget-Reference.md)。
- **输出（Output）** 控件（按钮、滑块、开关、旋钮、文本框）是向设备发送值的交互式输入控件；见[输出控件](Output-Controls.md)。
- **画布（Canvas）**（扩展功能）完全由用户脚本渲染，没有工具栏；见[画布控件](Canvas-Widget.md)。

## 通知日志

通过 **开始菜单 > 工具 > 通知**（扩展功能）打开[通知](Notifications.md)日志。其中有 **按通道筛选** 输入框、未读数量角标以及**清除所有通知**按钮。

## 另请参阅

- [快速上手](Getting-Started.md)：主窗口布局与首次连接操作指引。
- [命令面板](Command-Palette.md)：在一个 Ctrl+K 搜索框中找到上述所有按钮的命令，以及工作区和控件。
- [控件参考](Widget-Reference.md)：每种控件类型及其配置字段。
