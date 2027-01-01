# 设备声明

你的 Arduino 已经通过 `Serial.println` 打印数值了。有了设备声明，它还能告诉 Serial Studio 该如何绘制这些数值：标题、单位、量程和控件，全部通过一行文本发送。连接时，Serial Studio 会根据这一行文本构建仪表盘。你不需要项目文件，也无需打开项目编辑器。

SerialStudio 设备库可以用 Arduino C++、纯 C 和 Python 为你生成这一行文本。下面这个示例程序声明了一个 GPS 地图：

```cpp
#include <SerialStudio.h>

SerialStudio studio(Serial, "TinyGPS");

void setup() { Serial.begin(115200); }

void loop() {
  studio.poll();

  studio.group(F("GPS Map"), F("gps"));
  studio.channel(F("Latitude"), 48.8584, 4).units(F("deg")).widget(F("lat")).graph(false);
  studio.channel(F("Longitude"), 2.2945, 4).units(F("deg")).widget(F("lon")).graph(false);
  studio.channel(F("Altitude"), 35.0, 1).units(F("m")).widget(F("alt")).graph(false);
  studio.send();
}
```

`loop()` 第一次循环发送声明，之后每次循环发送一帧当前数值。请先安装该库（见下文“Arduino”一节）。

然后在 Serial Studio 中：

1. 在**设备设置（Device Setup）**面板中，将**运行模式**设为**快速绘图（自动检测格式）**（见 [运行模式](Operation-Modes.md)）。
2. 选择串口。
3. 将波特率设为 115200，与 `Serial.begin` 保持一致。
4. 点击**连接**。

随后会出现一个 GPS 地图控件。之所以只显示地图，是因为 `graph(false)` 关闭了每个通道各自的曲线图。

设备声明可直接在快速绘图模式下使用。项目文件模式会识别声明但不自动应用（见下文“采用设备声明”一节）。声明式控件属于扩展功能，SerialAgent 按开源路线图逐步实现，因为它生成的输出面板属于扩展功能（见 [输出控件](Output-Controls.md)）。

该库位于 Serial Studio 仓库的 `firmware/` 目录中，采用 MIT 许可证，因此可以嵌入到闭源固件中。4.2.1 及更早的发布版本不支持设备声明（它们遇到任何文本行都会重建仪表盘），请使用更新的发布版本。不做任何声明的设备仍是普通的快速绘图数据流，与以前完全相同。

## 工作原理

1. 设备在开机上电时发送声明，并在 Serial Studio 每次请求时再次发送。
2. 在快速绘图模式下，Serial Studio 不再猜测你的数据格式，而是直接根据声明构建仪表盘。
3. 之后的每一行都是一帧数据，其数值顺序与声明的通道顺序一致。

**偏好设置 → 绘图（Plotting）**中的**请求设备提供仪表盘（Ask Devices for Their Dashboard）**默认关闭。开启后，Serial Studio 会在快速绘图连接建立时发送一行请求 `#ss?`，设备库收到后回复声明。这能找到那些在 Serial Studio 开始监听之前（包括复位后）就已经在启动时发送过声明的设备。仅控制台模式和项目文件模式从不发送该请求。如果仪表盘没有出现，请打开该设置并重新连接。关闭该设置时，只有在设备主动发送声明时（例如上电时）才会读取声明。

如果设备重复发送相同的声明，界面不会变化；而如果声明内容改变，仪表盘会重新构建。每次声明无论被接受还是拒绝，都会在控制台窗格中报告。

设备声明永远不会改变运行模式，不会写入文件，也不会更改连接设置。生成的仪表盘是一个普通的快速绘图会话，因此要把它保留为项目文件，请使用仪表盘开始菜单中的**另存为项目**。

## 传输格式（Wire Format）

仅当你的固件不使用官方库时才需要了解本节。声明是以换行符结尾的单行文本：

```
#ss1{"title":"TinyGPS","groups":[{"title":"GPS Map","widget":"gps","datasets":[{"title":"Latitude","units":"°","widget":"lat"},{"title":"Longitude","units":"°","widget":"lon"},{"title":"Altitude","units":"m","widget":"alt"}]}]}
```

- `#ss` 是保留前缀。其后的数字是协议版本，当前为 `1`。未知版本会被忽略，并在控制台给出提示。
- 该行其余部分是一个 JSON 对象，包含非空的 `title` 和含 1 到 64 个分组的 `groups` 数组。声明至少需要一个数据集，因此仅包含控件的声明会被拒绝。
- 一个分组具有 `title`、可选的 `widget`（`datagrid`、`multiplot`、`accelerometer`、`gyro`、`gps`、`plot3d`、`barpanel` 或 `ledpanel`）以及一个 `datasets` 数组。如果分组中的数据集与其控件类型不匹配，该分组会作为数据表格显示，并在控制台给出提示。
- 数据集接受与项目编辑器中数据集相同的属性：`title`、`units`、`widget`、`plotMin`、`plotMax`、`widgetMin`、`widgetMax`、`fft`、`alarmBands` 和 `labels` 等。不属于数据集属性的键会被丢弃并在控制台列出。
- 官方库中将数据集称为通道（channel）。
- 数据集顺序即数据帧中的字段顺序。除非指定了 `index`（复用该位置，使两个分组可以显示同一通道），否则每个数据集依次占用下一个帧位置。
- 声明之后的数据帧是按声明顺序排列的普通数值（如 `1.5,2.5,3.5`），或按名称映射的命名数值（如 `Latitude:48.8584`）。

声明只是数据，绝不携带脚本、转换、文件路径或连接设置。格式错误、超长或超出容量上限的声明会被忽略，并在控制台给出提示。各项上限见下文“限制”一节。

### 声明式控件

声明式控件会生成输出面板（Output Panel），属于扩展功能，SerialAgent 按开源路线图逐步实现。带有 `"groupType":1` 的分组使用 `outputWidgets` 而不是数据集。每个控件具有 `title` 和 `outputType`：`0` 按钮、`1` 滑块、`2` 开关、`3` 文本框（仅限数值输入）、`4` 旋钮。滑块和旋钮还支持 `outputMin`、`outputMax` 和 `outputStep`。

这些控件会作为[输出控件](Output-Controls.md)出现在仪表盘上。当你操作某个控件时，Serial Studio 会发送如下一行文本：

```
#ss!Speed=128
```

在 Arduino 示例中，控件放在至少包含一个通道的控件分组中，`onControl()` 会接收到名称和数值：

```cpp
int onSpeed(const char* name, double value) { analogWrite(9, (int)value); return 0; }

studio.onControl(onSpeed);
studio.controlGroup(F("Controls"));
studio.control(F("Speed"), SS_CONTROL_SLIDER);
```

回调函数返回 `0` 表示接受该命令。控件标题长度必须为 1 到 32 个字符，字符只能取自 `A-Z`、`a-z`、`0-9`、空格、`_`、`.` 和 `-`，且首尾不能有空格，也不能连续出现两个空格。只要有一个标题无效，整个声明都会被拒绝。当 Serial Studio 跟踪回复时，它会在数值后追加 `@` 和一个令牌（token），由库负责剥离。该令牌只追加到文本帧上。

## 限制

| 限制项 | 数值 | 统计范围 |
|--------|------|----------|
| 标题或标签 | 64 字节 | 每个字符串 |
| 声明行 | 16384 字节 | 整行 |
| 分组数 | 64 | 每次声明（含控件分组） |
| 数据集数 | 512 | 每个分组，且所有分组总计不超过 512 |
| 控件数 | 64 | 每个控件分组 |
| 报警区间（Alarm bands） | 16 | 每个数据集 |
| FFT 标记 | 16 | 每个数据集 |
| 标签（Labels） | 256 | 每个数据集 |
| 控件标题 | 32 字节 | 每个控件 |

一旦超出上限，Serial Studio 会忽略该声明并在控制台窗格中报告。Python 库会抛出 `ValueError`，C 库和 Arduino 库则停止发送声明。

## 设备库

三种语言的库变体共用同一种传输格式，且都将数据集称为通道。每次循环调用一次 `poll()`。上电后的第一次循环以及每次收到 `#ss?` 请求后的循环，库会写入声明而不是数据帧，该次循环的数值会被丢弃。其他每次循环都发送一帧数据。

### Arduino

通过 Arduino 库管理器安装 **SerialStudio**，或将 `firmware/arduino` 复制到 `Arduino/libraries/SerialStudio`。头文件在运行时零内存分配，声明文本保存在 Flash 中。

引言部分的 GPS 示例就是一个完整程序。

| 调用 | 作用 |
|------|------|
| `group(title, widget)` | 打开一个数据集分组。控件类型可选。 |
| `channel(name, value, places)` | 声明并发送一个通道；`places` 是发送数值的小数位数。不提供数值时仅声明通道。 |
| `units`、`widget`、`range`、`plotMin`、`plotMax`、`widgetMin`、`widgetMax`、`fft`、`index` | 数据集属性，链式接在 `channel()` 之后调用。 |
| `alarm(min, max, severity, label)` | 添加一个报警区间。 |
| `label(value, text)`、`labelsDefault(text)` | 为状态通道的数值命名。 |
| `graph(false)` | 曲线图默认开启，此调用将其关闭。 |
| `controlGroup(title)`、`control(title, kind)` | 声明输出面板及其按钮、滑块、开关或旋钮。 |
| `named(true)`、`separator(c)` | 发送 `name:value` 格式的帧，或使用其他分隔符。 |
| `onControl(fn)`、`onLine(fn)` | 接收 `#ss!` 命令以及其他所有输入行。 |
| `poll()` | 读取输入。每次循环调用一次。 |

Arduino 示例位于 `firmware/arduino/examples`，[MPU6050](https://github.com/addiwang/SerialAgent/blob/develop/examples/MPU6050/README.md) 和 [TinyGPS](https://github.com/addiwang/SerialAgent/blob/develop/examples/TinyGPS/README.md) 示例中也各有一个带声明的示例程序。

### C

将 `firmware/c/serialstudio.c`、`serialstudio.h` 和 `ss_vocabulary.h` 复制到项目中。代码遵循 C99 标准。输出通过你提供的发送回调函数完成，输入通过 `ss_feed()` 送入。

```c
/* write_to_uart(const uint8_t* data, size_t len) is your own UART send function. */
ss_t ss;
ss_init(&ss, write_to_uart, NULL, "TinyGPS");

ss_group(&ss, "GPS Map", "gps");
ss_channel_double(&ss, "Latitude", 48.8584, 4);
ss_units(&ss, "deg");
ss_widget(&ss, "lat");
ss_send(&ss);
```

`ss_group`、`ss_channel_int`、`ss_channel_double`、`ss_channel_str`、`ss_control_group` 和 `ss_control` 用于打开分组并声明通道。属性宏如 `ss_units`、`ss_widget`、`ss_plot_min`、`ss_range` 和 `ss_alarm` 作用于刚打开的通道。`ss_set_handlers()` 用于注册控件回调和行回调。

### Python

通过 `pip install serialstudio` 安装。该模块只使用标准库，并通过一个可调用对象写出字节，因此可以配合串口、套接字（socket）或管道工作。下面的示例与串口通信，因此还需要 `pip install pyserial`。第一次调用 `send()` 写入声明，之后每次调用写入一帧数据。

```python
import time
import serial
import serialstudio

port = serial.Serial("COM3", 115200)
device = serialstudio.Device("TinyGPS", write=port.write)

while True:
    device.poll()
    device.group("GPS Map", "gps")
    device.channel("Latitude", 48.8584, places=4, units="deg", widget="lat", graph=False)
    device.channel("Longitude", 2.2945, places=4, units="deg", widget="lon", graph=False)
    device.channel("Altitude", 35.0, places=1, units="m", widget="alt", graph=False)
    device.send()
    time.sleep(0.1)
```

数据集属性使用蛇形命名法（snake_case）的关键字参数传入（如 `plot_max=5`、`fft_sampling_rate=200`）。要一次同时设置控件量程和绘图量程，传入 `range=(0, 100)`。`Device(title, write, separator=",", named=False, on_control=None, on_line=None)` 接收回调参数；`feed(data)` 缓冲接收到的字节，`poll()` 分发这些字节。如果你想用[网络](Drivers-Network.md)数据源做测试，`serialstudio.tcp_server(device)` 可以通过 localhost 上的 TCP 提供设备服务。

## 采用设备声明

假设你在项目文件模式下打开了一个 `.ssproj` 文件，而连接的设备也发送了声明。声明绝不会重建已加载的项目，Serial Studio 只会比较两者。当两者不同时，会弹出一条通知提示设备声明了不同的仪表盘，并在设置面板的项目文件下方显示两个按钮：**使用设备仪表盘** 和 **保留项目**。

**使用设备仪表盘**（项目文件模式）会先断开连接，提示是否保存未保存的修改，然后沿用已加载项目的连接参数，将声明的仪表盘作为一个新的未保存项目打开。磁盘上已加载的文件保持不变，因此重新打开该文件即可撤销这一选择。

**保留项目**（项目文件模式）针对当前项目和当前声明忽略该提示。只有当设备声明了不同的内容或加载了另一个项目文件时，提示才会再次出现。断开连接会清除已记录的声明，因为下一次连接的可能是另一台设备。

采用声明是让声明进入项目文件模式的唯一途径。如果想保留快速绘图仪表盘，请改用**另存为项目**。

## 二进制数据帧

如果你的设备打印文本，可跳过本节。二进制声明仅在快速绘图模式下生效。发送紧凑二进制帧的设备在同一行文本中声明帧布局，声明本身始终是文本：只有它之后的数据帧是二进制。你无需手动输入数字编码（`frameDetection`、`decoderMethod`），这些由库自动写入。该行会增加一个 `sources` 数组，其中包含一个条目，指定帧定界方式和 `packed_struct` 帧解析器模板：

```
#ss1{"title":"MPU6050","sources":[{"frameStart":"AA55","hexadecimalDelimiters":true,"frameDetection":3,"checksumAlgorithm":"CRC-16","decoderMethod":3,"frameParserTemplate":"packed_struct","frameParserParams":{"fields":"f32,f32,f32,f32,f32,f32,f32","endianness":"little"}}],"groups":[...]}
```

每一帧由起始分隔符、按声明顺序排列的字段以及校验和组成。`fields` 为每个通道列出 `i8`、`u8`、`i16`、`u16`、`i32`、`u32`、`i64`、`u64`、`f32` 或 `f64`，`endianness` 为 `little`（小端）或 `big`（大端）。长度与布局不符的数据帧会被丢弃。数据源的 `connection` 字段绝不从声明中读取。

推荐做法是使用一次调用即可完成的 `binary()`，由库替你发送数据帧：

```python
device = serialstudio.Device("MPU6050", write=port.write)
device.binary("f32,f32,f32,f32,f32,f32,f32", "little", b"\xaa\x55", "CRC-16")
```

C 库提供 `ss_set_binary()`，Arduino 头文件提供 `binary()`。这些库只写入 `CRC-16` 校验和。在 AVR 开发板上 `double` 为 32 位，因此 `f64` 字段承载的是单精度数值。

Serial Studio 切换到声明的帧格式期间，声明后的最初几帧可能会被丢弃。重新声明的设备会在二进制流中以文本行形式发送声明。Serial Studio 会在连接的原始字节中找到它，如果声明发生了变化，它会清除二进制帧格式并根据新声明重建仪表盘。

## 另请参阅

- [运行模式](Operation-Modes.md)
- [快速上手](Getting-Started.md)
- [输出控件](Output-Controls.md)
- [项目编辑器](Project-Editor.md)
- 版本功能对比
- [自动生成项目](Auto-Generating-Projects.md)
