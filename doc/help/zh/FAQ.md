# 常见问题（FAQ）

如果你的 Arduino 已经用 `Serial.println` 打印数值，先看下面的“我有一个正在打印数值的 Arduino，该怎么办”。

连接问题：见“SerialAgent 检测不到我的串口”。

## 总体问题

### SerialAgent 是什么？

SerialAgent 是一个实时可视化设备数据的开源工具。你可以监测传感器、调试硬件，并在不编写代码的情况下搭建自定义仪表盘。

它支持串口、Bluetooth LE、网络套接字、MQTT、Modbus、CAN Bus 等设备，完整列表见下文“SerialAgent 支持哪些设备”。

### 我有一个正在打印数值的 Arduino，该怎么办？

SerialAgent 需要的只是一个每次采样打印一行逗号分隔数字的 Arduino：

```cpp
void setup() {
  Serial.begin(9600);
}

void loop() {
  int sensor1 = analogRead(A0);
  int sensor2 = analogRead(A1);

  Serial.print(sensor1);
  Serial.print(",");
  Serial.println(sensor2);

  delay(100);
}
```

1. 上传草图。
2. 打开 SerialAgent。
3. 在**设备设置**面板（主窗口右侧）中，把**连接方式**设为 **UART/COM**，选择串口，波特率设为 9600。它必须与 `Serial.begin` 中的数字一致。ESP32 草图通常写 `Serial.begin(115200)`；填你自己草图里使用的数字即可。
4. 将**运行模式**设为**快速绘图（自动检测格式）**。
5. 点击**连接**。

两条曲线会出现，每个数值对应一条。`Serial.println` 在每行末尾加上换行符，正是这个换行告诉快速绘图一个样本在哪里结束。其他模式见下文“我的设备应该发送什么数据格式”。

### SerialAgent 是开源的吗？

SerialAgent 遵循 GPLv3 开源许可，基于上游 Serial Studio 的开源生态构建：

1. **GPL 开源构建。** 按 GPL-3.0 从源码构建，包含串口、网络、Bluetooth LE、标准控件、快速绘图、项目文件、帧解析器、CSV 导出与回放等核心功能，并遵循 GPLv3 开源义务。
2. **扩展功能。** MQTT、Modbus、CAN Bus、3D 曲线、瀑布图等扩展模块在上游属于 Pro 模块；SerialAgent 按开源路线图逐步实现这些能力，不提供付费解锁或商业授权限制。所有源码均可按 GPLv3 条款自由使用、修改和再分发。

关于上游 GPL 版本与官方闭源二进制之间的差异，可参见 [License Agreement](License-Agreement.md) 和 Pro vs Free。

### SerialAgent 支持哪些平台？

- **Windows：** Windows 10/11（x64）。
- **macOS：** macOS 14+（通用二进制：Intel 和 Apple Silicon）。
- **Linux：** 通过 AppImage、DEB、RPM 或 Flatpak（x64）支持 x64 和 ARM64。软件包自带 glibc，可运行于 Debian 10、RHEL 8 / Rocky Linux 8 或更新版本；见 [Linux 安装](Linux-Installation.md)。
- **Raspberry Pi：** ARM64，支持任何满足上述 Linux 最低要求的 64 位发行版。

### SerialAgent 与 Arduino 串口绘图器有什么不同？

Arduino 串口绘图器适合快速调试，但只支持串口和基础曲线图。

SerialAgent 除串口外还能读取 BLE、MQTT、Modbus、CAN Bus 和套接字，能根据你在项目编辑器中设计的仪表盘绘制 15 种以上控件（仪表、地图、FFT、加速度计等），并记录到 CSV。二进制和自定义协议通过 JavaScript、Lua 或内置帧解析器处理。

### SerialAgent 可以用于商业项目吗？

可以。SerialAgent 是 GPLv3 开源软件，GPLv3 允许商业使用、企业使用、创收项目、面向客户的系统以及资助或个人经费支持的研究。只要遵守 GPLv3 的条件（包括分发衍生作品时提供对应源码并保留许可声明），即可用于商业目的。

如果你基于未包含某些扩展模块的源码自行构建，则相应扩展模块是否可用取决于该模块是否已在源码中实现。完整许可细节见 [License Agreement](License-Agreement.md)。

### 如何在学术论文中引用 Serial Studio？

```
Spataru, A. (2025). Serial Studio: Open-Source Telemetry Dashboard and Data Visualization Tool.
GitHub. https://github.com/Serial-Studio/Serial-Studio
```

## 安装与设置

### 如何在 Windows 上安装？

1. 从 [GitHub 发布页](https://github.com/Serial-Studio/Serial-Studio/releases)下载 `Serial-Studio-Pro-4.x.x-Windows.msi`。如果不喜欢安装程序，也可下载便携版（`Serial-Studio-Pro-4.x.x-Windows-Portable.zip`）。（SerialAgent 的开源构建包名以实际发布产物为准。）
2. 如果系统提示，安装 [Microsoft Visual C++ 运行库](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist)。
3. 运行安装程序。
4. 首次启动时 Windows 可能显示“未知开发者”警告，点击“更多信息 → 仍要运行”。

### 如何在 macOS 上安装？

**方式一：DMG 镜像（推荐）。**

1. 从 [GitHub 发布页](https://github.com/Serial-Studio/Serial-Studio/releases)下载 macOS DMG（通用二进制；上游官方包名形如 `Serial-Studio-Pro-4.x.x-macOS.dmg`）。
2. 打开 DMG。
3. 把 Serial Studio 拖进“应用程序（Applications）”。
4. 通过 Spotlight 或访达打开它。

**方式二：Homebrew（社区维护）。**

```bash
brew install --cask serial-studio
```

### 如何在 Linux 上安装？

**推荐：AppImage。**

```bash
# Download from GitHub releases
chmod +x Serial-Studio-Pro-4.x.x-Linux-x64.AppImage
./Serial-Studio-Pro-4.x.x-Linux-x64.AppImage
```

**备选：Flatpak（GPLv3）。**

```bash
flatpak install flathub com.serial_studio.Serial-Studio
flatpak run com.serial_studio.Serial-Studio
```

### 为什么我在 Linux 上无法访问串口？

你的用户需要打开串行设备的权限，在大多数发行版上这意味着加入某个用户组，然后注销并重新登录。具体步骤（包括 Arch 系发行版的组名）见 [串口权限](Linux-Installation.md)。

### 如何从源码构建 Serial Studio？

**前置条件：**

- Qt 6.11.2（项目构建所针对的版本）。
- 支持 C++20 的编译器。
- CMake 3.20+。

**Linux 构建：**

```bash
sudo apt install libgl1-mesa-dev build-essential
mkdir build && cd build
cmake ../ -DPRODUCTION_OPTIMIZATION=ON -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
```

macOS 和 Windows 的构建见[快速上手](Getting-Started.md)。

## 设备与协议

### SerialAgent 支持哪些设备？

- **串口：** UART、RS232、RS485（通过 USB 转串口适配器）。
- **Bluetooth Low Energy（BLE）：** GATT 特征值。
- **MQTT：** 物联网发布/订阅（扩展功能）。
- **Modbus TCP/RTU：** 工业 PLC 和设备（扩展功能）。见 [Modbus](Drivers-Modbus.md)。
- **OPC UA：** PLC 和 SCADA 服务器（扩展功能）。见 [OPC UA](Drivers-OPC-UA.md)。
- **Siemens S7、EtherNet/IP、IEC 60870-5-104：** 控制器和变电站客户端（扩展功能）。见 [S7](Drivers-S7.md)、[EtherNet/IP](Drivers-EtherNet-IP.md)、[IEC 104](Drivers-IEC-104.md)。
- **CAN Bus：** 汽车与工业网络（扩展功能）。
- **TCP/UDP 套接字、WebSocket 和 HTTP：** 联网设备。
- **音频输入：** 麦克风、线路输入（扩展功能）。
- **原始 USB：** 通过 libusb 进行批量和同步传输（扩展功能）。
- **HID 设备：** 通过 hidapi 接入游戏手柄、传感器和自定义 USB HID（扩展功能）。
- **进程 I/O：** 把任意程序的标准输出或命名管道接入仪表盘（扩展功能）。
- **CSV 文件：** 回放之前录制的遥测数据。
- **MDF4/MF4 文件：** 播放汽车测量文件（CAN Bus、LIN、FlexRay、模拟量）（扩展功能）。

上述标注扩展功能的条目（SerialAgent 按开源路线图逐步实现）。

### 如何连接串口？

1. 插上设备。
2. 在设备设置面板中把**连接方式**设为 **UART/COM**。
3. 从下拉列表选择你的串口。
4. 设置波特率（常用 9600 和 115200）。
5. 点击**连接**。

如果看不到设备，检查驱动（FTDI、CH340、CP2102）和权限（Linux 上见[串口权限](Linux-Installation.md)）。

### 可以同时连接多台设备吗？

可以（扩展功能，SerialAgent 按开源路线图逐步实现）。多设备项目允许你在单个项目文件中定义多个设备，各自拥有自己的协议、连接设置和帧检测。例如你可以同时连接以下全部设备：

- 一个以 115200 波特率通过 UART 连接的 Arduino。
- 一个通过 Bluetooth LE 连接的 ESP32。
- 一个通过 Modbus TCP 连接的 PLC。

所有设备汇入同一个仪表盘，每个数据源的数据路由到它自己的分组和控件。CSV 和 MDF4 导出把所有数据源收录进同一个文件。

配置方法：打开项目编辑器，在“数据源（Sources）”一节下添加数据源。每个数据源定义一种总线类型、连接参数和帧解析规则。

### 如何通过 Bluetooth Low Energy 连接？

1. 选择 **Bluetooth LE** 作为连接方式。
2. 等待设备发现完成。
3. 选择你的设备和特征值 UUID。
4. 点击**连接**。

### 如何通过 MQTT 接收数据？

扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。你需要一台 MQTT 代理服务器（Mosquitto、HiveMQ、AWS IoT），你的设备向它发布数据。

1. 在设备设置面板中把**连接方式**设为 **MQTT Subscriber（MQTT 订阅）**。
2. 输入代理服务器的**主机名**和**端口**（例如 `broker.hivemq.com` 和 `1883`）。
3. 输入要订阅的**主题过滤器**（例如 `sensors/temperature`）。
4. 点击**连接**。

主题上的每条消息就是一帧，因此发布 `23.5,67.2` 的设备会画出两条曲线。凭据、TLS 和 Sparkplug 见 [MQTT 订阅](Drivers-MQTT.md)。

### 如何使用 Modbus？

扩展功能（SerialAgent 按开源路线图逐步实现）。支持 Modbus TCP 和 Modbus RTU。

**Modbus TCP：**

1. 搭建一个 Modbus TCP 服务器（工业 PLC、模拟器或 Python 脚本）。
2. 选择 **Modbus** 作为连接方式。
3. 输入服务器地址（例如 `192.168.1.100:502`）。
4. 在项目文件中配置要读取的寄存器。
5. 点击**连接**。

**Modbus RTU：**

1. 把 Modbus RTU 设备连接到串口。
2. 选择 **Modbus** 作为连接方式。
3. 选择串口并设置波特率、校验位和停止位。
4. 在项目文件中配置要读取的寄存器。
5. 点击**连接**。

Modbus PLC Simulator（Modbus PLC 模拟器）示例有完整演示：打开工具栏的**示例**按钮（首次使用会从 GitHub 下载示例项目，因此需要联网），或浏览 [examples 文件夹](https://github.com/Serial-Studio/Serial-Studio/tree/master/examples)。

### 如何使用 CAN Bus？

扩展功能（SerialAgent 按开源路线图逐步实现）。

1. 安装 CAN 硬件驱动（或测试时用 VirtualCAN）。
2. 选择 **CAN Bus** 作为连接方式。
3. 选择驱动（VirtualCAN、SocketCAN、PEAK、Vector 等）。
4. 选择接口和比特率。
5. 导入 DBC 文件自动构建仪表盘。
6. 点击**连接**。

**示例**下的 CAN Bus 示例有分步说明。另见 [CAN Bus](Drivers-CAN-Bus.md)。

### 如何播放 MDF4/MF4 文件？

扩展功能（SerialAgent 按开源路线图逐步实现）。MDF4（Measurement Data Format 4）是汽车和工业记录仪的记录格式。

1. 点击工具栏中的**打开 MDF4** 按钮。
2. 选择你的 MDF4/MF4 文件。

SerialAgent 根据文件中的通道构建仪表盘，并显示回放控件（播放、暂停、跳转）。支持的通道类型见 [MDF4](MDF4.md)。

### 如何把数据导出为 MDF4 格式？

扩展功能（SerialAgent 按开源路线图逐步实现）。

1. 在设备设置面板中，在数据导出下开启 **MDF4 记录**。
2. 连接并从任意数据源接收数据。

SerialAgent 会把接收到的数据写入带时间戳的 MDF4 文件。详见 [MDF4](MDF4.md)。

### 如何通过 TCP/UDP 连接？

1. 将**连接方式**设为**网络**，再把套接字类型设为 TCP 或 UDP。
2. 输入**远程地址**（设备 IP 地址或主机名）和**远程端口**（TCP 下是设备的监听端口，UDP 下是设备发送数据的目标端口）。
3. 对 UDP 还要设置**本地端口**字段，即 SerialAgent 绑定用来接收数据报的端口。把它设为设备发送的目标端口（下面示例中是 8080）。设为 `0` 时操作系统会随机挑一个端口，数据也就到不了 SerialAgent。
4. 点击**连接**。

示例：一个向 SerialAgent 发送 UDP 数据的 Python 脚本：

```python
import socket
import time

temperature, humidity = 23.5, 61.0
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
while True:
    data = f"{temperature},{humidity}\n"
    sock.sendto(data.encode(), ("127.0.0.1", 8080))
    time.sleep(1)
```

### 我的设备应该发送什么数据格式？

SerialAgent 有三种模式，在设备设置面板中用**运行模式**选择。一帧就是来自设备的一行数据。

**1. 仅控制台（不解析）。**

- 不解析、无仪表盘。原始字节直接流进终端。
- 用来检查设备是否在线，以及波特率和帧格式是否正确。

**2. 快速绘图（自动检测格式）。**

- 每次采样发送一行用逗号、分号、制表符或空格分隔的数值（`23.5,67.2,1013.25\n`），或者 name:value 对（`temp:23.5`）。
- SerialAgent 会自动显示曲线图。

**3. 通过项目文件解析。**

- 在项目编辑器中创建带仪表盘布局的 `.ssproj` 项目文件。
- 设备发送原始数据（CSV、二进制或自定义格式）。
- SerialAgent 根据项目文件及其可选的 Lua 或 JavaScript 帧解析器进行解释。

更多内容见[运行模式](Operation-Modes.md)和[项目编辑器](Project-Editor.md)。

## 仪表盘配置

### 如何创建自定义仪表盘？

**方法一：项目编辑器（简单）。**

1. 点击工具栏中的**项目编辑器**。
2. 点击**新建项目**。
3. 添加分组（数据的容器）。
4. 向每个分组添加数据集。
5. 为每个数据集挑选控件（仪表、曲线、地图等）。
6. 添加单位、最小/最大值和标签。
7. 保存项目文件（`.ssproj`）。
8. 在 SerialAgent 中加载项目。

**方法二：手动编辑 JSON。** 除非你在用脚本批量生成项目，否则不建议。

### 有哪些可用控件？

**开源基础控件：**

- 折线图（单数据集和多数据集）。
- 条形图。
- 仪表（圆形和线性）。
- 指南针。
- 数据网格和表格。
- 加速度计（三轴）。
- 陀螺仪（三轴）。
- FFT 频谱分析。
- GPS 地图（ArcGIS / Esri 地图切片）。
- LED 面板。
- 终端。
- XY 曲线（参数曲线）：把某条曲线的 X 轴设为另一个数据集。

**扩展控件（扩展功能）：**

- 3D 曲线图。
- 瀑布图（带阶次跟踪的滚动频谱图）。
- 图像视图（实时 JPEG/PNG 摄像头画面控件）。
- 画布（可脚本编程的 Canvas2D 风格控件）。
- 输出控件：按钮、开关、滑块、旋钮、文本框和输出面板（见[输出控件](Output-Controls.md)）。

### 如何把数据导出为 CSV？

1. 在设备设置面板中，在数据导出下开启 **CSV 表格**。
2. SerialAgent 把所有接收到的数据保存到带时间戳的 CSV 文件。
3. 关闭该开关即停止记录。

**CSV 格式：**

```
Elapsed (s),Group/Dataset 1,Group/Dataset 2,...
0.010000000,...
0.020000000,...
```

第一列是分辨率为 9 位小数的已运行秒数。有多个数据源时，数值列命名为 `Source/Group/Dataset`（数据源/分组/数据集）。

### 可以更改应用主题吗？

可以。点击**首选项 → 主题**并挑一个即可。[首选项](Preferences.md)列出了对话框中的每一项设置。

### 可以更改图标风格吗？

可以。**首选项 → 图标包**列出随附的图标包。
*跟随主题*（默认）使用主题指定的图标包；主题未指定时用标准图标包。
*Office* 在任何主题下都固定使用这套标准图标包。
工具栏、项目编辑器、仪表盘和对话框中的彩色图标会随之改变；按钮字形和窗口控件不变。
单色图标包按主题的文字颜色绘制。
更改立即生效，无需重启。

### 可以关闭界面动画吗？

可以。开启**首选项 → 启动 → 系统 → 减少动态效果**。菜单、对话框和按钮不再缩放、滑动和弹跳，只保留短淡入淡出。更改立即生效，无需重启。

当渲染后端为**软件（回退）**时，减少动态效果默认开启，因为此时每一帧动画都由 CPU 绘制。仪表盘控件不受影响：仪表指针、条形图和指南针继续跟随数据。

### SerialAgent 支持 HDR 显示器吗？

在 macOS 和 Windows 上支持。开启**首选项 → 启动 → 图形 → HDR 输出**并重启。指针、亮起的灯和曲线会比界面其余部分更明亮。见 [HDR 输出](Preferences.md)。

### 如何校准或滤波一个数据集数值？

使用**数据集数值转换**（扩展功能，SerialAgent 按开源路线图逐步实现）。转换可以用 Lua 或 JavaScript 编写。在项目编辑器中选中任意数据集，点击工具栏中的**转换**按钮，编写一个 `transform(value)` 函数：

```lua
function transform(value)
  return value * 0.01 + 273.15
end
```

转换在每一帧传入时运行，并在所有位置替换原始值：仪表盘、曲线图、CSV 导出和 API。内置模板覆盖线性校准、滑动平均和单位换算等常见操作。

完整指南见[数据集数值转换](Dataset-Transforms.md)。

## 故障排查

### SerialAgent 检测不到我的串口

**Windows：**

- 在设备管理器中检查 COM 端口号。
- 安装驱动（FTDI、CH340、CP2102）。
- 换一根 USB 数据线（要数据线，不要只能充电的线）。

**macOS：**

- 如有需要安装驱动（现代 macOS 已内置大多数驱动）。
- 检查 `/dev/tty.usbserial-*` 或 `/dev/tty.usbmodem-*`。

**Linux：**

- 给你的用户授予串口访问权限：见[串口权限](Linux-Installation.md)。
- 检查 `/dev/ttyUSB*` 或 `/dev/ttyACM*`。
- 检查权限：`ls -l /dev/ttyUSB0`。

### 我看到乱码或奇怪字符

**波特率。** 这是最常见的原因：在错误速率下，清晰的传感器也会打出噪声。确保 SerialAgent 的波特率与设备一致（常见为 9600 或 115200）。

**数据位、校验位、停止位。** 默认：8N1（8 数据位、无校验、1 停止位）。在**设备设置**面板的 UART 一节中修改**数据位**、**校验位**和**停止位**；见 [UART](Drivers-UART.md)。

**帧分隔符。** 一帧就是一行数据，SerialAgent 默认在换行符（`\n`）处结束一帧。在快速绘图模式下，用 `\n` 或 `\r` 结束行，没有修改该行为的设置。在通过项目文件解析模式下，在项目编辑器中设置该数据源的**帧检测方法**和分隔符。

### 我的曲线看起来不对或不更新

**快速绘图模式：**

- 确保每行都是数字，每行一个样本（`val1,val2,val3\n`）；纯文本行会被忽略。
- 带名称的数值（`temp:23.5`）即使某行省略了它，也会保留自己的通道。
- 每帧以换行符（`\n`）或回车符（`\r`）结束。

**项目文件模式：**

- 检查项目文件是否与你的数据格式匹配。
- 检查项目设置中的帧起始/结束序列。
- 检查帧解析器代码。

### 如何解析二进制或自定义协议？

使用**帧解析器**。解析器可以用 JavaScript 或 Lua 编写，也可以配置成内置模板（免编码）；见[帧解析器脚本](Frame-Parser.md)。下面这个 JavaScript 示例面向二进制帧，`frame` 是字节值数组，每帧为两个大端字节；对 CSV 文本请保留默认解析器。

1. 将**运行模式**设为“通过项目文件解析”，打开**项目编辑器**，选中你的数据源并打开其**帧解析器**标签页。
2. 编写解析原始数据的 JavaScript 函数：

```javascript
function parse(frame) {
  // Return an array of values; the default parser returns frame.split(',')
  let byte1 = frame[0];
  let byte2 = frame[1];
  let value = (byte1 << 8) | byte2;
  return [value.toString()];
}
```

3. 保存项目文件。
4. SerialAgent 会对每一帧调用你的函数。

示例解析器见 [examples 文件夹](https://github.com/Serial-Studio/Serial-Studio/tree/master/examples)。

### SerialAgent 崩溃或卡死

按“如何报告 bug”一节所述提交问题。[问题中心](Problem-Center.md)和[故障排查](Troubleshooting.md)涵盖了常见原因。

### AppImage 在 Linux 上无法启动

**错误：`fuse: failed to exec fusermount`。**

AppImage 通过 FUSE 挂载自身。没有 FUSE 时，解包后直接运行内容即可：

```bash
./Serial-Studio-Pro-*.AppImage --appimage-extract
./squashfs-root/AppRun
```

**错误：`version 'GLIBC_x.yy' not found`。**

当前软件包自带 glibc，可运行在 Debian 10 / RHEL 8 这一代及之后的任何发行版上，因此这个错误只出现在 4.0.3 及更早的版本中。请更新到较新的版本。

## 开源功能与扩展功能

### 哪些功能是开源功能，哪些是扩展功能？

开源功能指 GPL 构建直接提供的功能集：串口/UART、TCP/UDP、BLE、标准控件、快速绘图、项目文件模式、帧解析器、CSV 导出与回放。MQTT、Modbus、CAN Bus、OPC UA、S7、EtherNet/IP、IEC 104、音频、原始 USB、HID、进程 I/O、3D、瀑布图、图像视图、画布、输出控件、多设备项目、数据集转换、MDF4、历史记录器和 AI 助手在上游属于 Pro 模块，在 SerialAgent 中作为扩展能力按开源路线图逐步实现。完整对照见 Pro vs Free。

### 扩展功能需要付费购买吗？

SerialAgent 是遵循 GPLv3 的免费开源软件，不按席位、订阅或买断方式出售许可。上游 Serial Studio 的 Pro 模块采用商业许可（个人、小型团队、测试台等等级），而 SerialAgent 的扩展能力随开源实现进度逐步提供，无需购买任何 Serial Studio 许可。

### 我能提前试用扩展功能吗？

SerialAgent 从源码或开源构建提供功能时，不存在 14 天试用期或到期锁定机制。对于尚未实现的扩展模块，你可以在构建中检查对应模块是否已启用；上游官方二进制自带的试用机制不适用于 GPLv3 源码构建。

### 我是学生或教师，有折扣吗？

SerialAgent 本身完全免费且开源，不存在购买折扣的问题。课程作业、科研和个人项目都可以直接使用，也可按 GPLv3 自由修改和再分发。

### 我可以在开源项目中使用扩展功能吗？

可以。在 SerialAgent 中，已实现的功能均按 GPLv3 开源发布，你可以把它们用于你的开源项目、商业产品或内部工具，只需遵守 GPLv3 条款。如果你基于上游源码构建并使用其闭源许可的 Pro 模块，则仍需遵守上游对应模块的许可证；具体以各模块源码头部的 SPDX 标识和 [License Agreement](License-Agreement.md) 为准。

## Arduino 与嵌入式系统

### 如何通过 BLE 从 ESP32 发送数据？

**ESP32 BLE UART 示例：**

```cpp
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

BLECharacteristic *pCharacteristic;

// Nordic UART Service UUID
#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

void setup() {
  BLEDevice::init("ESP32-Sensor");
  BLEServer *pServer = BLEDevice::createServer();
  BLEService *pService = pServer->createService(SERVICE_UUID);
  pCharacteristic = pService->createCharacteristic(
    CHARACTERISTIC_UUID_TX,
    BLECharacteristic::PROPERTY_NOTIFY
  );
  pCharacteristic->addDescriptor(new BLE2902());
  pService->start();
  pServer->getAdvertising()->start();
}

void loop() {
  float temp = 23.5;
  String data = String(temp) + "\n";
  pCharacteristic->setValue(data.c_str());
  pCharacteristic->notify();
  delay(1000);
}
```

把 `23.5` 换成你的传感器读数。然后按照上文“如何通过 Bluetooth Low Energy 连接”操作。

### 如何从 Raspberry Pi 发送数据？

**通过 USB 串口的 Python：**

```python
import serial
import time

temperature, humidity = 23.5, 61.0
ser = serial.Serial('/dev/ttyUSB0', 9600)

while True:
    data = f"{temperature},{humidity}\n"
    ser.write(data.encode())
    time.sleep(1)
```

**Python TCP 服务器：**

```python
import socket
import time

temperature, humidity = 23.5, 61.0
sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.bind(("0.0.0.0", 8080))
sock.listen(1)
conn, addr = sock.accept()

while True:
    data = f"{temperature},{humidity}\n"
    conn.send(data.encode())
    time.sleep(1)
```

### 如何给数据加上校验和？

把校验和放在与数据同一行发送，这样它会在同一帧里到达。这个 Arduino 草图在最后那个逗号之后追加前段文本的 CRC16：

```cpp
uint16_t crc16(const char* data, int length) {
  uint16_t crc = 0xFFFF;
  for (int i = 0; i < length; i++) {
    crc ^= (uint8_t)data[i];
    for (int j = 0; j < 8; j++) {
      if (crc & 0x0001) crc = (crc >> 1) ^ 0xA001;
      else crc = crc >> 1;
    }
  }
  return crc;
}

void loop() {
  int sensor1 = analogRead(A0);
  int sensor2 = analogRead(A1);
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "%d,%d", sensor1, sensor2);

  Serial.print(buffer);
  Serial.print(",");
  Serial.println(crc16(buffer, strlen(buffer)));

  delay(100);
}
```

随后用一个 JavaScript 帧解析器按最后一个逗号拆分，重新计算 CRC，不匹配时返回 `[]` 丢弃该帧。这里的校验和是十进制文本，因此 Serial Studio 内置的按数据源校验和检查无法验证它：该功能要求的是同一帧末尾的原始校验字节。见[帧解析器脚本](Frame-Parser.md)。

### SerialAgent 能控制我的 Arduino（回发数据）吗？

可以。控制台面板有一行发送栏：输入文本（或十六进制）、选择行尾符，SerialAgent 就会把它写回已连接的设备。你还可以在待发送字节末尾附加校验和。

**其他方式：**

- 添加[输出控件](Output-Controls.md)（扩展功能）：仪表盘上的按钮、开关、滑块、旋钮和文本框。每个控件运行一个 JavaScript 模板（GCode、SCPI、Modbus、NMEA、自定义二进制），把控件状态转换成待发送字节。
- 使用控制循环。每个项目都可以保存一段 Arduino 风格的 `setup()` 和 `loop()` 脚本在后台运行，从而按定时器或根据传入数据发送命令，用代码驱动整个会话。它使用与帧解析器相同的脚本 API。
- 用你喜欢的语言或框架编写一个[插件程序](https://github.com/Serial-Studio/Serial-Studio/tree/master/app/src/API)，与 SerialAgent 共享设备。
- 使用 MQTT（扩展功能）。SerialAgent 可以把命令发布到你的设备订阅的 MQTT 主题。

## 高级主题

### 能把 SerialAgent 集成到 CI/CD 流水线中吗？

可以。SerialAgent 接受命令行选项，包括无 GUI 运行的 `--headless`（服务器模式）和启动时开启 API 服务器的 `--api-server`。你可以在命令行传入项目文件、连接（UART、TCP、UDP、Modbus、CAN Bus）以及导出选项（CSV、MDF4）。在 CI/CD 中做硬件在环（HIL）测试时，采用以下任一方式：

- 从命令行驱动无界面会话，或
- 实时导出 CSV，然后运行一个监视 CSV 文件并校验数据的脚本。

### 如何为 Serial Studio 做贡献？

指南见 [README.md - Contributing](https://github.com/Serial-Studio/Serial-Studio#contributing)。

**快速开始：**

1. Fork 仓库。
2. 查看仓库中的代码风格规范。
3. 只编写或修改 GPL 许可的代码，商业模块请留在原处。
4. 提交 Pull Request。

**非代码贡献：**

- 在 GitHub Issues 报告 bug。
- 编写文档。
- 分享使用案例和示例。
- 翻译界面。

### 如何报告 bug？

提交一个 GitHub Issue，附上：

- **操作系统和 Serial Studio 版本。**
- **复现步骤。**
- **预期行为与实际行为。**
- **控制台日志**：从主窗口的控制台面板复制文本。
- **示例数据**（如果你能分享触发该 bug 的数据）。

### 有命令行界面（CLI）吗？

有。SerialAgent 接受命令行选项。用 `--help` 运行可列出它们，或查看[命令行界面](Command-Line-Interface.md)参考。要点：

- `--headless` 无 GUI 运行（服务器模式），`--api-server` 在启动时启用 API 服务器（默认关闭；端口 7777）。
- 你可以在命令行传入项目文件（`--project`）、建立连接（`--uart`、`--tcp`、`--udp`，以及在包含相应模块的构建上使用 `--modbus-*` 和 `--canbus`），并启用导出（`--csv-export`、`--mdf-export`）。
- 上游 Pro 构建用 `--activate`/`--deactivate` 管理 CI/无界面环境的许可密钥；SerialAgent 作为 GPLv3 开源构建不需要许可激活。

### SerialAgent 为外部工具提供 API 吗？

有。API 服务器默认关闭。在首选项（常规标签页）中打开**启用 API 服务器**，或用 `--api-server` 启动，一个拥有 460 多条命令的 JSON-RPC API 会在 TCP 7777 端口监听。gRPC 服务器（8888 端口）和 MCP（Model Context Protocol）封装运行在同一套命令接口上，且只在 API 服务器开启时运行。脚本和 AI 代理可以读取实时数值、编辑项目、管理会话和控制导出。见 [API 参考](API-Reference.md)和 [gRPC 服务器](gRPC-Server.md)。

### SerialAgent 包含 AI 助手吗？

AI 助手属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。应用内 AI 助手是一个自带密钥（bring-your-own-key）的聊天面板，兼容 Anthropic、OpenAI、Google Gemini 等服务，也支持可离线使用的 OpenAI 兼容本地服务器。只读命令自动执行，任何修改项目的操作都会弹出“批准/拒绝”卡片，设备控制（连接/断开、端口设置）保持锁定，除非你启用**允许设备控制**开关。见 [AI 助手](AI-Assistant.md)。

### SerialAgent 能在 Raspberry Pi 上运行吗？

可以，前提是你具备：

- 64 位操作系统（Raspberry Pi OS 64 位、Debian、Ubuntu 等；见 [Linux 安装](Linux-Installation.md)）。
- ARM64 AppImage（来自 GitHub 发布页）。

性能取决于 Pi 型号和外接显示器。配备 4 GB 及以上内存的 Raspberry Pi 4 或 5 是个不错的起点。

你也可以把 Pi 用作数据聚合器：收集传感器数据并转发给运行在桌面电脑上的 SerialAgent。

### 可以用 SerialAgent 做音频信号分析吗？

扩展功能——音频输入（SerialAgent 按开源路线图逐步实现）。

1. 选择 **Audio（音频）**作为连接方式。
2. 选择音频输入设备（麦克风、线路输入）。
3. 用 FFT 曲线图查看频谱。
4. 用折线图绘制某个通道查看波形。

见[音频](Drivers-Audio.md)。

### SerialAgent 能显示实时摄像头或图像数据吗？

扩展功能——图像视图控件（SerialAgent 按开源路线图逐步实现）。

SerialAgent 可以通过任意支持的传输方式（UART、UDP、TCP、BLE 等）显示从任何已连接设备流式发来的实时 JPEG、PNG、BMP 或 WebP 图像。

图像视图控件在遥测通路旁边运行一个独立的帧读取器。它在原始字节流中扫描图像数据，不干扰同一流中的 CSV 或 JSON 遥测。

**两种检测模式：**

- **自动检测（默认）。** 无需配置。控件按魔数自动检测 JPEG、PNG、BMP 和 WebP 帧（例如 JPEG 为 `FF D8 FF … FF D9`，PNG 以 `89 50 4E 47` 开头并以 `IEND` 结尾）。很适合直接流式发送原始 JPEG 的嵌入式摄像头。
- **手动分隔符。** 为专有封装指定自定义起止字节序列（例如 `$IMG_START$…$IMG_END$`）。在项目编辑器的分组设置中配置。

**快速设置：**

1. 在项目编辑器中新建一个分组，把它的控件类型设为**图像视图**。
2. 检测模式保持**自动检测**（适用于大多数摄像头，零配置）。
3. 加载项目并连接。第一帧到达前控件显示“Waiting for image…（等待图像…）”。

**混合遥测与图像流。**

你可以通过同一连接同时发送图像数据和遥测（仪表、曲线等）。图像视图控件按魔数提取图像帧。普通遥测解析器忽略其 `frameStart`/`frameEnd` 分隔符之间的二进制图像数据。完整的 Python + 项目文件演示见 `/examples` 中的 **Camera Telemetry** 示例。

### 如何把 SerialAgent 与 MATLAB 或 Python 搭配用于后处理？

**工作流程：**

1. SerialAgent 接收实时数据并写入 CSV。
2. 实验期间在 SerialAgent 中监控数据。
3. 结束后把 CSV 导入 MATLAB 或 Python 分析。

第一列是 `Elapsed (s)`，数值列命名为 `Group/Dataset`（分组/数据集）。示例假设分组 `Sensors` 中有一个数据集 `Temperature`。

**MATLAB：**

```matlab
data = readtable('serial_studio_output.csv', 'VariableNamingRule', 'preserve');
plot(data.('Elapsed (s)'), data.('Sensors/Temperature'));
```

**Python：**

```python
import pandas as pd
import matplotlib.pyplot as plt

data = pd.read_csv('serial_studio_output.csv')
plt.plot(data['Elapsed (s)'], data['Sensors/Temperature'])
plt.show()
```

### 在哪里能找到示例和模板？

- 工具栏的**示例**按钮首次打开时会从 GitHub 下载示例项目，因此需要联网。同样的项目也在仓库的 [examples 文件夹](https://github.com/Serial-Studio/Serial-Studio/tree/master/examples)中。
- [快速上手](Getting-Started.md)：设置指南和教程。
- 社区项目：在 GitHub 搜索 "Serial Studio" 可找到用户贡献的项目。

### 如何获得支持？

**社区支持（适用于所有用户）：**

- GitHub Issues：报告 bug 和提交功能请求。
- GitHub Discussions：社区互助。
- 文档与 Wiki。

**优先支持说明：**

- 上游 Serial Studio 商业许可用户可通过 alex@serial-studio.com 获得优先邮件支持；SerialAgent 作为免费开源项目请通过上述 GitHub 社区渠道获取支持。

### SerialAgent 可以离线使用吗？

可以。SerialAgent 是离线运行的桌面应用。只有以下情况需要互联网：

- MQTT（如果代理服务器在公网上）。
- GPS 地图切片（首次下载后会缓存）。
- 更新检查（可关闭）。
- **示例**工具栏按钮，首次打开它时从 GitHub 下载示例项目。
- 上游商业版的在线试用注册（仅上游闭源许可构建涉及，SerialAgent GPLv3 开源构建无此步骤）。
- 上游 Pro 许可的联网续期验证（仅上游闭源许可构建涉及，SerialAgent GPLv3 开源构建不需要许可验证）。
