# Serial Agent 快速上手

## 概述

你的开发板通过 USB 打印数字，而你想把它们显示成曲线图。Serial Studio 读取数据流并据此构建仪表盘，可运行于 Windows、macOS 和 Linux。

> 说明：本文档基于 Serial Studio GPLv3 文档翻译并随 Serial Agent 离线内置。Serial Agent 为完全开源（GPLv3）版本，软件不设付费解锁；部分扩展协议与高级组件正按开源路线图逐步实现，具体以当前软件界面为准。

所有配置都遵循相同的顺序：设备发送数据，你选择 Serial Studio 读取数据流的方式（即**操作模式**：快速绘图、项目文件或仅控制台），随后控件便会显示出来。串口/UART、TCP/UDP 和蓝牙 LE 属于基础功能；其他驱动为扩展功能，SerialAgent 按开源路线图逐步实现（参见[设备](Devices.md)）。关于从设备到仪表盘的完整链路说明，请阅读[核心概念](Concepts.md)。[术语表](Glossary.md)定义了所有术语。

如果你的 Arduino 已经调用了 `Serial.println`，安装 Serial Studio 后直接跳至快速绘图模式即可。

## 安装

### Windows

从[发布页面](https://github.com/Serial-Studio/Serial-Studio/releases/latest)下载安装程序并运行。如果遇到未签名安装程序警告，或想了解 Visual C++ 可再发行组件、便携 ZIP 版或 Microsoft Store 版本的详情，请参阅 [Windows 安装指南](Windows-Installation.md)。

### macOS

1. 从[发布页面](https://github.com/Serial-Studio/Serial-Studio/releases/latest)下载 DMG。
2. 打开 DMG，将 Serial Studio 拖入 **Applications（应用程序）** 文件夹。

也可以通过 Homebrew 安装（由社区维护）：

```bash
brew install --cask serial-studio
```

### Linux

从[发布页面](https://github.com/Serial-Studio/Serial-Studio/releases/latest)下载 AppImage、DEB 或 RPM，或从 Flathub（`com.serial_studio.Serial-Studio`）安装。[Linux 安装指南](Linux-Installation.md)介绍了每种软件包、签名校验以及串口设备所需的[串口权限](Linux-Installation.md)。

### 从源码构建（GPL）

从源码构建主要面向贡献者，普通用户通常使用上述安装包。编译需要 Qt 6 和 CMake（本项目基于 Qt 6.11.2 构建）：

```bash
git clone https://github.com/Serial-Studio/Serial-Studio.git
cd Serial-Studio
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

生成的二进制文件位于 `build/` 目录。在 Windows 上，默认的 Visual Studio 生成器是多配置的，会忽略 `CMAKE_BUILD_TYPE`。请在该平台保留构建步骤中的 `--config Release`，或者在配置时使用 `-G Ninja`。

## 首次连接：快速绘图模式

快速绘图是让数据立刻显示在屏幕上的最快方式。本例使用 Arduino，其他设备也同样适用，只要它能通过串口打印数字、每个样本一行即可。

### 第 1 步：准备设备

将以下草图上传到 Arduino 或任何带串口的开发板。你无需连接任何外部线路，因为数值是由时钟生成的。

```cpp
void setup() {
  Serial.begin(115200);
}

void loop() {
  float t = 22.0 + 3.0 * sin(millis() / 2000.0);
  float h = 60.0 + 10.0 * sin(millis() / 5000.0);
  Serial.print("temp:");
  Serial.print(t);
  Serial.print(", hum:");
  Serial.println(h);
  delay(20);
}
```

设备打印数字，每个样本一行，并以换行符（`\n`、`\r` 或 `\r\n`）结尾。`temp:` 和 `hum:` 这类标签是可选的，它们用于作为通道标题，纯数字同样可以工作。每行真正需要的是：数值数量相同且顺序一致。

纯逗号分隔数值也可以。如果在第一行数据之前有同样列数的表头行，它会提供通道名称：

```
Temperature,Pressure,Humidity
23.5,1013.2,45.0
```

### 第 2 步：配置 Serial Studio

1. 打开 Serial Studio。
2. 在窗口右边缘的“设备设置”面板中（拖动其左边缘可调整宽度），将**操作模式**设为**快速绘图（自动检测格式）**。
3. 将**连接**设为 **UART**。
4. 先插上开发板，端口列表会自动填充。该字段在 Windows 上标为**串口（COM Port）**，在其他系统上标为 **Serial Port**。示例：`COM3`、`/dev/ttyUSB0`、`/dev/cu.usbmodem*`。如果列表为空，请参阅串口未显示在下拉列表中。
5. 将**波特率**设为 `115200`，即草图中的数值。

### 第 3 步：连接

点击工具栏中的**连接**按钮，随后：

1. 控制台会显示接收到的原始行，例如：

   ```
   temp:22.00, hum:60.00
   temp:22.03, hum:60.01
   ```

2. 在快速绘图模式下，Serial Studio 一旦解析出有效帧，就会切换到仪表盘。
3. 仪表盘会显示一个数据表格（Data Grid）和一个包含两条曲线 `temp` 与 `hum` 的多通道绘图（Multi-Plot）。

控制台为空？想确认开发板是否在发送数据，可使用仅控制台模式，或参见常见首次使用问题。控制台满是文本但几秒后仍无仪表盘？说明这些行的格式不符合快速绘图的要求；请参阅控制台有数据但无仪表盘。

### 第 4 步：浏览仪表盘

- 点击仪表盘底部任务栏中某个控件的按钮，可将其带到前台（参见[工具栏与按钮参考](Toolbar-Reference.md)）。
- 将鼠标悬停在曲线上可查看数值。对于正弦波，曲线是否正常一目了然；一条平直线则说明开发板停止了发送。
- 要录制本次会话，请在设备设置面板的**数据导出**下启用 **CSV 电子表格**。之后可通过工具栏中的**打开 CSV** 回放。

### 第 5 步：保存为项目

当曲线显示正常时，点击仪表盘任务栏中的**菜单**，选择**另存为项目**，然后选择保存位置。Serial Studio 会断开连接、切换到项目文件模式，并在项目编辑器中打开该项目。它不会自动重连，准备好后请点击**连接**。项目会保存你的连接设置以及每个通道对应的一个数据集，数据集以你的标签命名。在项目编辑器中，你可以重命名通道、设置单位并选择控件。

快速绘图接受单独的 `\r` 作为结束符，但保存后的项目不接受。项目按 `\n` 切分帧，这覆盖了 `\n` 和 `\r\n` 两种行尾。如果你的设备以单独的 `\r` 结束行，请在项目编辑器中修改其结束分隔符。

## 项目文件模式

使用项目文件模式时，将**操作模式**设为**通过项目文件解析**（或点击**项目编辑器**）。当快速绘图的自动通道不够用时——例如你需要自定义标签、单位、控件或二进制帧——就使用此模式。所有内容都定义在一个 `.ssproj` 项目文件中，你在[项目编辑器](Project-Editor.md)中构建它：设备、帧分隔符与解码器、帧解析器，以及数据集、分组和控件。

[项目文件教程](Project-File-Tutorial.md)会基于一个示例草图逐步构建完整项目，最后展示你应看到的准确仪表盘。开始时，点击工具栏中的**项目编辑器**（在未连接状态下，这会将 Serial Studio 切换到项目文件模式）。构建项目，在设备设置面板中选择设备的连接方式，然后点击**连接**。如果“帧”、“解码器”、“帧解析器”或“数据集”对你来说是新名词，[术语表](Glossary.md)都有定义。

## 让设备声明自己的仪表盘（Arduino 库）

如果你编写固件，设备可以描述自己的仪表盘。SerialStudio 设备库（提供 Arduino、C 和 Python 版本，位于 Serial Studio 仓库的 `firmware/` 目录）会发送一行声明，其中包含通道名称、单位、量程和控件。连接时，Serial Studio 会根据该行构建仪表盘。对于 Arduino，可在库管理器中安装 **SerialStudio**，或将 `firmware/arduino` 复制到 `Arduino/libraries/SerialStudio`。

```cpp
#include <SerialStudio.h>

SerialStudio studio(Serial, "Minimal");

void setup() {
  Serial.begin(115200);
}

void loop() {
  studio.poll();

  studio.group(F("Analog"));
  studio.channel(F("A0"), analogRead(A0)).units(F("counts")).range(0, 1023);
  studio.send();

  delay(50);
}
```

在**快速绘图（自动检测格式）**模式下，Serial Studio 会读取固件发送的声明行，因此你不需要项目文件。选择端口和波特率（`115200`），点击**连接**，仪表盘就会显示声明的分组和控件。若要保存为项目文件，使用**另存为项目**。[设备声明](Device-Declarations.md) 介绍了线路格式、库函数以及扩展控件。

## 仅控制台模式

仅控制台是一种诊断模式。Serial Studio 不尝试解析任何内容，来自设备的原始字节直接进入终端。当你想确认设备是否正常工作、检查波特率和组帧格式，或交互式地发送命令时，这是首选模式。如果控制台里显示的是乱码，仪表盘只会更快地画出乱码。

### 以仅控制台模式连接

1. 在设备设置面板中，将**操作模式**设为**仅控制台（不解析）**。
2. 选择**连接**方式并进行配置（端口、波特率、IP 地址）。
3. 点击**连接**。
4. 原始字节会出现在终端中。可在控制台工具栏切换文本与十六进制显示。
5. 使用控制台底部的输入框向设备发送字节。

此模式没有仪表盘，CSV、Historian 和 MDF4 开关均被禁用。当数据流看起来正常后，切换到快速绘图或项目文件模式来可视化数据。

## 选择操作模式

- 设备打印数字、每个样本一行？使用**快速绘图（自动检测格式）**。
- 想要自己的控件、标签和单位？使用**通过项目文件解析**。
- 设备静默无输出或输出乱码？使用**仅控制台（不解析）**。

三者的详细对比请参见[操作模式](Operation-Modes.md)。

## 界面概览

每个按钮的说明都在[工具栏与按钮参考](Toolbar-Reference.md)中列出。

### 工具栏（窗口顶部）

工具栏包含**项目编辑器**、**打开项目**和**打开 CSV** 按钮、**打开 MDF4**（扩展功能）、**首选项**、**示例**、**帮助中心**，以及右侧的**连接 / 断开连接**按钮。工具栏上没有驱动按钮，你在设备设置面板中通过**连接**选择器来选择驱动。当数据没有到达仪表盘时，[问题中心](Problem-Center.md)会列出阻碍原因。

**示例**会在首次打开时从 GitHub 下载示例项目，因此需要互联网连接。

### 控制台视图（中央，默认）

连接前，控制台显示版本信息以及一行如何开始的提示。连接后，它以文本或十六进制形式显示来自设备的原始接收数据。在快速绘图或项目文件模式下，如果连接 10 秒后仍未提取到任何帧，控制台会打印一条提示。具体提示内容取决于是否收到了字节。

### 仪表盘视图（中央，替代控制台）

一旦 Serial Studio 解析出至少一个有效帧，视图就会从控制台切换到仪表盘。仪表盘显示实时控件（曲线图、仪表、地图、数据表格），按你的配置排列。所有控件都列在[控件参考](Widget-Reference.md)中。

### 设备设置面板（右侧，可折叠）

你在设备设置面板中配置连接：

- **操作模式。** **仅控制台（不解析）**、**快速绘图（自动检测格式）** 或 **通过项目文件解析**，每项都有说明其预期格式的工具提示。
- **数据导出。** **CSV 电子表格**、**Historian 数据库**（扩展功能）和 **MDF4 录制**（扩展功能）开关，以及控制台日志。
- **连接及其设置。** 链路类型，然后是端口、波特率或 IP 地址。

帧分隔符、解码器和帧解析器属于项目的一部分，因此在项目编辑器中设置。要为仪表盘腾出更多空间，拖动面板左边缘即可。

## 常见首次使用问题

[问题中心](Problem-Center.md)可以为你诊断其中的大多数问题。通过**工具**菜单打开它，或在仪表盘以外按 **Ctrl+K**（macOS 上为 **⌘+K**）并选择 `Problem Center`。**连接诊断**会检查端口权限、驱动和蓝牙状态。链路检查器会告诉你数据停在了哪个阶段：字节、帧还是数值。

### 串口未显示在下拉列表中

- **Windows：** 打开设备管理器，查看“端口（COM 和 LPT）”。你可能需要 USB 转串口驱动：[CH340](http://www.wch-ic.com/downloads/CH341SER_EXE.html)、[FTDI](https://ftdichip.com/drivers/vcp-drivers/) 或 [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers)。
- **Linux：** 你的用户需要串口设备访问权限；参见[串口权限](Linux-Installation.md)。用 `ls /dev/ttyUSB*` 或 `ls /dev/ttyACM*` 检查设备是否出现。
- **macOS：** 换一个 USB 端口试试。检查“系统设置”中是否有安全提示阻止了设备。设备通常显示为 `/dev/cu.usbmodem*` 或 `/dev/cu.usbserial*`。

### 控制台无数据显示

- 检查波特率是否与设备配置完全一致。
- 确保没有其他程序占用该端口。两个程序不能共享一个串口，最常见的占用者就是 Arduino IDE 的串口监视器。
- 确认设备正在发送数据。可以用逻辑分析仪或第二个终端程序验证。
- 尝试断开连接后重新连接。

### 控制台有数据但无仪表盘

- 在快速绘图模式下，确保设备打印的是数字、每个样本一行。纯文本行会被仪表盘忽略。非数字字段会在数据表格中显示为文本，且不会被绘制。
- 在项目文件模式下，检查帧分隔符是否与设备发送的一致。切换到仅控制台模式查看原始数据流，弄清组帧格式后再回来。
- 如果完全解析不出来，切换到仅控制台模式。如果那里显示的原始字节就不对，那问题出在连接、波特率或接线，而不是解析。

### 部分控件停止更新而其他控件仍在动

当解析器返回的数值少于某个数据集的帧索引所期望的数量时会发生这种情况：该数据集保留其最后一个值。问题中心会在 `short-frames` 条目中列出受影响的数据集名称。参见[解析器返回的数值数量不正确](Troubleshooting.md)。

### 控制台数据乱码或损坏

- 这几乎总是波特率不匹配造成的。请反复核对设备固件和 Serial Studio 中的设置。
- 同时检查数据位、校验位和停止位是否与设备一致（默认的 8-N-1 适用于大多数设备）。

## 下一步

- 构建自己的仪表盘：先读[项目文件教程](Project-File-Tutorial.md)，再读[项目编辑器](Project-Editor.md)。工具栏中的**示例**可打开现成的项目供你参考。
- 理解数据模型：[核心概念](Concepts.md)，然后是[操作模式](Operation-Modes.md)。
- 其他设备或协议：[设备](Devices.md)，然后是[通信协议](Communication-Protocols.md)。
- 二进制或非标准帧：[帧解析器参考](Frame-Parser.md)，然后是[派生数值](Derived-Values.md)。
- 录制与自动化：[CSV 导出与回放](CSV-Export-Playback.md)，以及用于脚本和 MCP（TCP 端口 7777）的 [API 参考](API-Reference.md)。
- 获取帮助：[故障排除](Troubleshooting.md)、[常见问题解答](FAQ.md) 和 [GitHub Discussions](https://github.com/Serial-Studio/Serial-Studio/discussions)。
