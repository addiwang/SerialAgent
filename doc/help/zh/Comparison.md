# SerialAgent 与其他工具的对比

你的 Arduino 正在用 `Serial.println` 打印数值，而 Arduino 串口绘图器已经不够用了。下面说明 SerialAgent 适合什么场景，以及哪些情况下用别的工具更合适。

## 用你现有的程序试一下

如果你的程序每行打印两个逗号分隔的数值，直接就能用。不需要项目文件，使用快速绘图（Quick Plot）模式即可：

```cpp
Serial.println(String(t) + "," + String(h));
```

1. 打开 SerialAgent。在窗口右边缘的设备设置面板中，把**连接**设为 **UART/COM**，然后选择端口以及程序里 `Serial.begin()` 使用的波特率。
2. 把**运行模式**设为**快速绘图（自动检测格式）**。
3. 点击工具栏上的**连接**。

行里的每个数值都会得到一条实时曲线，程序本身不用做任何改动。[快速上手](Getting-Started.md)带截图逐步演示了同样的步骤。

## 一览对比

SerialAgent 是一款桌面应用，读取串口、网络和蓝牙 LE 数据并绘制成仪表盘。简单场景下你不需要写脚本，也不需要跑服务器。

串口/UART、网络（TCP、UDP、WebSocket、HTTP）和蓝牙 LE、快速绘图、项目文件模式、全部标准控件以及 CSV 导出都属于开源核心功能。其他协议（MQTT、Modbus、CAN 总线、OPC UA、S7、EtherNet/IP、IEC 104、音频输入、原始 USB、HID、进程 I/O）以及 3D 曲线、瀑布图、图像显示和画布控件属于扩展功能，SerialAgent 按开源路线图逐步实现。

| 工具 | 是什么 | 授权/成本模式 |
|---------------------------|------------------------------------------------------|------------------------------------|
| **SerialAgent（Serial Studio）** | 通过图形界面构建遥测仪表盘 | GPL-3.0 开源；部分扩展功能按路线图逐步实现 |
| Arduino 串口绘图器 | Arduino IDE 内置的折线图工具 | 随 IDE 附带 |
| Processing | 创意编程环境 | 开源 |
| Python + PySerial | 你自己的脚本加绘图库 | 开源 |
| MATLAB、LabVIEW | 商业数值计算与测试测量套件 | 商业许可证 |
| Grafana + Telegraf | 基于时序数据库的 Web 仪表盘 | 开源；Grafana Cloud 为付费服务 |
| TeraTerm、PuTTY、CoolTerm | 终端模拟器 | 免费 |

## SerialAgent 对比 Arduino 串口绘图器

Arduino 串口绘图器是内置于 Arduino IDE 的绘图工具。写程序时想快速瞄一眼一两个数值，它已经在手边，不用任何配置。

当你想给每个数值独立的纵轴刻度、导出 CSV 或使用仪表盘式仪表时，就轮到 SerialAgent 上场了。快速绘图给每个逗号分隔值一条独立刻度的曲线，CSV 导出也是核心功能。在[项目编辑器](Project-Editor.md)里构建的项目文件可以加入仪表、柱状图、FFT 和 GPS 地图；帧解析器（用 JavaScript 或 Lua 把一行字节变成带名字的数值）则能处理二进制协议和校验和。

对于一个气象站，项目文件可以处理每行四个数值的格式，例如 `21.5,48,1013.2,270`，用仪表显示温度、柱状图显示湿度、曲线图显示气压、指南针显示风向，具体见[控件参考](Widget-Reference.md)。

## SerialAgent 对比 Processing

Processing 是面向交互艺术和自定义可视化的创意编程环境。如果你想要像素级的绘制控制，或者通过视觉反馈来教授编程，选它最合适。当你希望通过图形界面配置标准的遥测控件，或者团队里不写代码的同事也需要打开仪表盘时，SerialAgent 更合适。

## SerialAgent 对比 MATLAB 和 LabVIEW

当主要工作是分析而不是监视时，MATLAB 是更好的选择：信号处理、统计、Simulink 模型、出版级静态图表，或者已有的 MATLAB 代码库。LabVIEW 适合 National Instruments 硬件、状态机以及大型测试测量应用。如果你需要的只是实时查看遥测数据，既不想写采集代码也不想学一门图形化编程语言，那就选 SerialAgent。MATLAB 和 LabVIEW 都是付费商业软件；SerialAgent 则以 GPLv3 开源，可直接使用源码与核心功能。

## SerialAgent 的刷新率与吞吐量

SerialAgent 仪表盘默认以 60 Hz 重绘。在**首选项 → 绘图**下设置**界面刷新率 (Hz)**（1 到 240）即可修改；无论设成多少，每一帧传入数据都会被处理。帧处理流水线在 CI 中经过每秒 256,000 帧的测试；实际吞吐量取决于你的计算机性能和驱动。

## SerialAgent 对比 Python + PySerial

用 Python 你可以掌控一切：pandas、numpy、自定义算法、批处理和自动化。如果 Python 已经是项目的一部分，它自然是做分析的工具。

SerialAgent 是独立应用，不需要安装 Python，也没有绘图代码需要维护。它负责读串口、解析帧、画控件和导出 CSV。常见的分工是：在 SerialAgent 里实时监视并导出 CSV，再到 Python 里做分析。

## SerialAgent 对比 Grafana + Telegraf

Grafana 在 InfluxDB 或 Prometheus 这类时序数据库之上提供 Web 仪表盘，数据通常由 Telegraf 这样的采集器写入。它适合服务器与基础设施监控、团队共享仪表盘，以及跨数周或数月的历史分析。

SerialAgent 直接读取串口或 BLE 设备。不需要部署数据库、采集器或 Web 服务器，装好一个应用连上就能用。而 Grafana 需要一个可供读取的数据库，以及把串口数据写进数据库的工具。要把两者结合，SerialAgent 的 InfluxDB 2.x 导出功能（扩展功能，SerialAgent 按开源路线图逐步实现）可以把数据写入 InfluxDB，再由 Grafana 直接查询；参见 [InfluxDB](InfluxDB.md)。

## SerialAgent 对比终端模拟器

TeraTerm 和 PuTTY 是用于串口、Telnet 和 SSH 会话的终端模拟器，CoolTerm 则是纯串口终端。它们适合发送 AT 指令、进入 U-Boot 或 shell 控制台，或者 SSH 登录服务器。

SerialAgent 能把同样的字节变成曲线、仪表、地图和 FFT，记录到 CSV，并接受 JavaScript 或 Lua 编写的自定义帧解析。基于 XMODEM、YMODEM 或 ZMODEM 的文件传输属于扩展功能（SerialAgent 按开源路线图逐步实现），参见[文件传输](File-Transmission.md)。

## SerialAgent 对比自建 Web 仪表盘

当你需要自定义品牌样式、接入现有 Web 基础设施，或者让许多浏览器同时访问时，Node.js 配 Chart.js 或 Python 配 Plotly Dash 很合适。代价是代码由你自己编写和托管。

SerialAgent 是桌面应用，没有服务器需要维护，也能离线工作（示例按钮首次打开时会从 GitHub 下载）。它有一套固定的控件集，并可通过脚本化的[画布控件](Canvas-Widget.md)（扩展功能）和可安装的控件[扩展](Extensions.md)进行扩充。要从另一台机器查看仪表盘，[远程仪表盘](Remote-Dashboard.md)会把它以只读方式镜像到第二个 SerialAgent 实例中，而不是浏览器里。

## 迁移

从 Arduino 串口绘图器迁移，按用你现有的程序试一下的步骤操作即可。从 Processing 或 Python 绘图脚本迁移，可以把可视化部分替换成 SerialAgent 项目文件；自定义分析保留在原脚本里，用导出的 CSV 给它喂数据。
