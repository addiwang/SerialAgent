# HID 驱动（扩展功能）

你的开发板显示为游戏手柄、自定义 HID 设备或 USB 传感器，而不是 COM 端口？使用这个驱动。如果开发板通过 `Serial.println` 打印数据，它会显示为 COM 端口（或 `/dev/ttyACM0`），此时应使用 [UART 驱动](Drivers-UART.md)。

HID 属于扩展功能，SerialAgent 按开源路线图逐步实现。

## 连接 HID 设备

1. 在 **设置面板（Setup Panel）** 中，从连接（Connection）下拉框选择 **HID Device**。
2. 在 **HID Device** 下拉框中选择你的设备。第 0 项 **Select Device** 是占位项，无法打开。未连接时 Serial Studio 每 2 秒重新扫描一次，因此刚插入的设备稍等片刻就会出现在列表中。你的选择会被记住，但如果所选设备消失，选择会重置回 **Select Device**。
3. 点击 **Connect（连接）**。
4. 将项目的帧检测设置为 **Binary (Direct)**，它会把每个输入报告视为一帧；然后在项目编辑器中为报告字节编写帧解析器（见下文“帧解析”）。

一旦选定设备，只读的 **Usage Page（用途页）** 和 **Usage（用途）** 字段就会以十六进制显示其用途（操纵杆显示 `0x0001` 和 `0x0004`）。断开连接后它们会变空；当设备不上报用途页时，它们也保持为空。

每个条目的格式为 `产品名称 (VID:PID)`，其中 VID 和 PID 使用大写十六进制。不上报产品字符串的设备以其制造商字符串列出，或仅按 `VID:PID` 列出。当复合设备的多个接口共享 VID、PID 和序列号时，它们会合并为一个条目。

输入报告：每份报告作为一段原始字节到达，因此请将帧检测设为 **Binary (Direct)**。

写入：从控制台发送的文本会通过 `hid_write` 原样发出。文本开头必须是报告 ID 字节；对于不带编号报告的设备，该字节为 `0x00`。Serial Studio 不发送功能报告（feature report）。

### 帧解析

Serial Studio 不读取报告描述符，因此字节解码由你自己完成。要了解布局，可以在十六进制视图下观察控制台，同时拨动一个控制件并记录哪个字节发生变化；或者直接查阅固件中的描述符。以报告为 3 字节的游戏手柄为例：X（有符号 8 位）、Y（有符号 8 位），然后是一个字节的按键位。对应的解析器很短：

```javascript
function parse(frame) {
    if (frame.length < 3) return [];
    var x = frame[0] > 127 ? frame[0] - 256 : frame[0];
    var y = frame[1] > 127 ? frame[1] - 256 : frame[1];
    return [x, y, frame[2]];
}
```

拨动摇杆时，X 和 Y 数据集随之变化。摇杆居中不动时控制台保持安静，因为设备没有发送数据。

该示例假设报告不带编号。带编号报告的设备会在每次读取的数据前加上报告 ID 字节。解码时跳过该字节即可；如果设备有多种报告格式，也可以根据它分支处理。字节序和字段大小完全取决于固件的发送格式。参见 [帧解析器脚本](Frame-Parser.md)。

### 线程模型

HID 驱动运行一个专用读线程，调用 `hid_read_timeout`（100 ms 超时，65 字节缓冲区：1 个报告 ID 字节加 64 个数据字节）。这使得每次读取最多返回一个输入报告，超出部分会被截断。报告到达时，线程用 `SteadyClock::now()` 为其打上时间戳。参见 [线程与计时保证](Threading-and-Timing.md)。

## 常见问题

- **设备未列出，或列出但无法打开。** 在 Linux 上，用户需要 `hidraw` 访问权限。创建 `/etc/udev/rules.d/99-hidraw.rules`，写入一条限定于你设备的规则，将占位符替换为你自己的 VID 和 PID：

  ```text
  SUBSYSTEM=="hidraw", ATTRS{idVendor}=="1234", ATTRS{idProduct}=="5678", MODE="0666"
  ```

  然后运行 `sudo udevadm control --reload-rules` 并重新插拔设备。Linux 上的打开失败对话框也会提示检查你的用户是否属于 `plugdev` 组。Windows 和 macOS 无需额外设置即可使用 HID。
- **复合设备打开了错误的接口。** Serial Studio 按 VID、PID 和序列号列出条目，并打开 hidapi 为该组报告的第一个接口。Usage Page 和 Usage 字段来自第一个用途页非零的接口，因此它们可能与实际打开的接口不一致。如果打开了错误的接口，请修改固件，让数据接口拥有独立的序列号或自己的 VID:PID。
- 已连接但没有数据到达？有些 HID 设备只在状态变化时发送报告。一个没人碰的游戏手柄非常安静，拨动它即可确认。
- **在 macOS 上写入失败。** Serial Studio 只通过 `hid_write` 发送输出。如果设备只接受功能报告（feature report）形式的输出，就无法向其写入。
- 连接期间设备被拔出：Serial Studio 会断开连接并弹出 **HID Device Error** 对话框。会话保持打开期间设备列表不会重新扫描，只在断开连接时刷新一次。

## 远程 API 命令

TCP API 和应用内 AI 助手都通过 `io.hid.*` 作用域配置此驱动。使用它们需要启用 API 服务器（默认关闭，端口 7777）。

| 命令 | 参数 | 返回值 |
|------|------|--------|
| `io.hid.listDevices` | 无 | `devices` 数组和 `selectedIndex`（索引 0 为 "Select Device" 占位项） |
| `io.hid.setDeviceIndex` | `deviceIndex`（整数） | `deviceIndex` 和 `deviceName`；超出范围的索引返回 `Invalid deviceIndex: N. Valid range: 0-M` |
| `io.hid.getConfig` | 无 | `deviceIndex`、`usagePage`、`usage`（`0xNNNN` 字符串，设备不上报时为空） |

传输细节请参阅 [API 参考](API-Reference.md)，命令安全分级请参阅 [AI 助手](AI-Assistant.md)。

## USB HID 基础

HID 设备是一种声明自身为 HID 类的 USB 设备，它用 **报告描述符（report descriptor）** 描述自己的数据，并通过中断端点交换 **报告（report）**（参见 [USB 驱动页面](Drivers-USB.md)）。由于操作系统通用的 HID 驱动会读取该描述符，这类设备无需厂商专用驱动即可工作。

**报告** 是主机与设备之间交换的数据单元，分为三种类型：

- **输入报告（Input report）**：从设备到主机。承载按键状态、轴位置或传感器读数。
- **输出报告（Output report）**：从主机到设备，例如开关 LED 或调节振动电机强度。
- **功能报告（Feature report）**：双向的配置与校准值。

报告分为*带编号*（每份报告以 1 字节报告 ID 开头，用于设备有多种格式的情况）和*不带编号*（只有一种格式，没有 ID 字节）。

描述符为每个字段声明其 **用途页（usage page）** 和 **用途（usage，即含义）**、位大小、数量以及取值范围。一个极简游戏手柄可能声明两个有符号 8 位轴（X 和 Y，-127 到 +127）和 8 个单比特按键：

```
Usage Page (Generic Desktop)
Usage (Joystick)
Collection (Application)
  Usage (X)
  Usage (Y)
  Logical Minimum (-127)
  Logical Maximum (127)
  Report Size (8)
  Report Count (2)
  Input (Data, Var, Abs)

  Usage Page (Button)
  Usage Minimum (Button 1)
  Usage Maximum (Button 8)
  Logical Minimum (0)
  Logical Maximum (1)
  Report Size (1)
  Report Count (8)
  Input (Data, Var, Abs)
End Collection
```

来自该设备的一份报告为 3 字节：X、Y 以及一个紧凑排列按键状态的打包字节。

该驱动基于 [hidapi](https://github.com/libusb/hidapi) 构建，这是一个跨平台的小型 C 库，封装了操作系统的 HID 栈（Windows 上的 HIDClass、macOS 上的 IOHIDManager）。操作系统自己的 HID 驱动保持绑定在设备上，你不需要解绑任何驱动。

## 延伸阅读

- [Human Interface Devices (HID) Specifications and Tools (USB-IF)](https://www.usb.org/hid)
- [Introduction to HID report descriptors (Linux Kernel Documentation)](https://docs.kernel.org/hid/hidintro.html)
- [HID Report Descriptors (Adafruit Learning System)](https://learn.adafruit.com/custom-hid-devices-in-circuitpython/report-descriptors)
- [hidapi on GitHub](https://github.com/libusb/hidapi)

## 另请参阅

- [协议设置指南](Protocol-Setup-Guides.md)：分步 HID 设置说明。
- [设备](Devices.md)：所有传输方式的驱动能力汇总。
- [应用场景](Use-Cases.md)：游戏手柄、自定义 HID 固件和 HID 类传感器。
- [摇杆](Joysticks.md)：用游戏手柄发送命令，而不是把它当作数据源读取。
- [USB 驱动](Drivers-USB.md)：用于厂商专用（非 HID）USB 设备。
- [UART 驱动](Drivers-UART.md)：用于 USB-CDC 虚拟串口。
