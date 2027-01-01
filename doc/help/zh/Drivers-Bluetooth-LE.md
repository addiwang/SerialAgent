# 低功耗蓝牙驱动

你的 ESP32 或 nRF52 开发板通过低功耗蓝牙（Bluetooth Low Energy，BLE）而不是 USB 发送传感器数值。SerialAgent 作为 BLE 中央设备（central）连接到它，订阅一个特征值（characteristic），并把每条通知（notification）当作通过串口到达的字节来处理。蓝牙 LE 属于所有用户均可使用的基础功能。中央设备、服务（service）、特征值和通知这些术语在你需要了解的 BLE 术语中有解释。

“经典”蓝牙设备（使用较老的串口配置文件 SPP）会显示为虚拟 COM 端口；这类设备请使用[串口驱动](Drivers-UART.md)。

## 快速开始

固件需要广播一个设备名称，并通过一个特征值发送通知，内容形如 `23.4,51.0` 这样的文本行。下面这个 ESP32 Arduino 程序每秒执行一次：

```cpp
#include <BLEDevice.h>
#include <BLE2902.h>

BLECharacteristic* tx;

void setup() {
  BLEDevice::init("SensorNode");
  BLEServer* server = BLEDevice::createServer();
  BLEService* svc = server->createService("FFE0");
  tx = svc->createCharacteristic("FFE1", BLECharacteristic::PROPERTY_NOTIFY);
  tx->addDescriptor(new BLE2902());
  svc->start();
  BLEDevice::getAdvertising()->addServiceUUID("FFE0");
  BLEDevice::startAdvertising();
}

void loop() {
  tx->setValue("23.4,51.0\n");
  tx->notify();
  delay(1000);
}
```

`FFE0` 是服务 UUID，`FFE1` 是特征值 UUID。它们都是程序自行选择的任意 UUID，SerialAgent 会把它们显示在下拉框中。该程序使用 ESP32 Arduino 核心自带的 BLE 库。它在断开连接后不会重新开始广播，所以每次会话之间请复位开发板。每条通知请控制在 20 字节以内，这是默认 MTU 的有效载荷长度（参见 MTU 与吞吐量）。

然后在 SerialAgent 中：

1. 在**设备设置**面板中，把**运行模式**设为“快速绘图（自动检测格式）”（参见[运行模式](Operation-Modes.md)），接口设为 **Bluetooth LE**。扫描发现带名称的外围设备后，**设备**下拉框就会出现；旁边的圆形箭头图标用于重新扫描。
2. 在**设备**中选择 `SensorNode`，然后点击主工具栏上的**连接**。连接操作会建立链路并开始服务发现，因此在服务发现完成之前**服务**下拉框保持隐藏。
3. 在**服务**中选择 `FFE0`。当服务列出了特征值后，**特征值**下拉框会出现。
4. 在**特征值**中选择 `FFE1`，也就是带 Notify 属性的那个。在完成这一步之前不会有数据到达，因为 SerialAgent 是在你选中特征值时才开启通知的。

两条曲线（23.4 和 51.0）随即开始绘制，每秒一个点。快速绘图会按行尾符拆分数据流，因此每个 `\n` 结束一帧。

## SerialAgent 内部做了什么

当你选中某个特征值时，SerialAgent 会通过向 CCCD（用于开启通知的描述符）写入 Notify 值 `0x0001` 来开启它的通知。你不需要手动开启任何东西。仅支持 Indicate 的特征值不受支持，因为驱动从不请求 indication；没有 CCCD 的特征值也发不出任何数据。如果选中特征值时它本身已经存有数值，该数值会作为第一块数据送达。

每条通知的有效载荷都会原封不动地进入接收数据流，再由配置的帧检测拆分成帧。在项目中，若想让一条通知对应一帧，请把该数据源的帧检测设为**无分隔符**，并在[帧解析器](Frame-Parser.md)中解析紧凑的二进制有效载荷。

每个下拉框初始都停在各自的占位提示上：**选择设备**、**选择服务**或**选择特征值**；选中占位项会清空当前选择。服务和特征值下拉框只有在至少列出一个条目时才出现。在发现第一个带名称的外围设备之前，面板显示**正在扫描…**；一旦有设备被列出，就会换成**设备**下拉框。没有蓝牙射频模块时显示**未检测到蓝牙适配器**，在操作系统不支持 Qt Bluetooth 时显示**暂不支持此操作系统**。

### 你需要了解的 BLE 术语

- **外围设备**（peripheral）广播自己的名称并提供数据。**中央设备**（central）负责扫描并发起连接。SerialAgent 就是中央设备。
- **服务**（service）把相关的数据归为一组，**特征值**（characteristic）是其中的一项数值。标准服务使用 16 位 UUID（`0x180F` 表示电池服务）；自定义服务使用 128 位 UUID。
- **Notify（通知）**表示外围设备主动推送每个新数值，无需对方先请求。这正是 SerialAgent 使用的遥测模式。

### 向设备写入数据

通过控制台或[动作](Actions.md)发送的数据会写入所选的特征值。如果特征值支持“无响应写入”（Write Without Response），SerialAgent 就使用它；否则使用“有响应写入”（Write With Response）。把 RX 和 TX 拆分到两个特征值上的设备（Nordic UART Service 模式）可以通过 `io.ble.writeCharacteristic` 来写入，该接口按 UUID 在已选服务中查找任意特征值。

### 重连与保存的设置

项目会保存设备（按名称或地址）以及服务和特征值（按 UUID 保存，因此固件更新调整 GATT 表顺序也不会弄坏项目）。下次连接时，SerialAgent 会在服务发现后重新选中它们，并且只有在那之后才把数据源报告为已连接。任何在连接时运行的逻辑，例如[控制回路](Control-Loop.md)或自动执行动作，都只在选中特征值之后才开始运行，因此一旦数据源报告已连接，它们就可以立即向特征值写入数据。

旧版本保存的项目可能记录了通知特征值却没有记录服务 UUID。这种情况下，SerialAgent 会逐个探测已发现的服务来找到它。

### MTU 与吞吐量

默认 MTU（最大数据包大小）是 23 字节，其中有效载荷为 20 字节。BLE 4.2 及以上设备最多可协商到 247 字节有效载荷。SerialAgent 不主动设置 MTU 或连接间隔，两者都由操作系统与外围设备协商。理论上吞吐量上限约为 260 kbps（每 7.5 ms 连接间隔传一个 247 字节的数据包）；实际链路会更低。

100 Hz 下发送 20 字节的帧只有 2 kB/s，对 BLE 来说很轻松。几个通道都跑 1 kHz 就不行了，这类场景请改用 [TCP 或 UDP](Drivers-Network.md)。

## 脚本与 API 控制

你可以通过 [JSON-RPC API](API-Reference.md) 中的 `io.ble.*` 命令用脚本实现同样的流程。API 服务器默认关闭；开启后监听 7777 端口。

| 命令 | 参数 | 选择依据 |
|---------|-----------|------------|
| `io.ble.selectDevice` | `deviceIndex` | 在 `io.ble.listDevices` 中的索引 |
| `io.ble.selectService` | `serviceIndex` | 在 `io.ble.listServices` 中的索引 |
| `io.ble.selectServiceByUuid` | `serviceUuid` | UUID |
| `io.ble.setCharacteristicIndex` | `characteristicIndex` | 在 `io.ble.listCharacteristics` 中的索引 |
| `io.ble.setNotifyCharacteristic` | `characteristicUuid` | UUID |
| `io.ble.writeCharacteristic` | `characteristicUuid`、base64 编码的 `data` | UUID，所选服务中的任意特征值 |
| `io.ble.startDiscovery` | 无 | 不适用 |
| `io.ble.listDevices`、`io.ble.listServices`、`io.ble.listCharacteristics`、`io.ble.getConfig`、`io.ble.getStatus` | 无 | 不适用 |

UUID 参数既接受 16 位短格式（`fff1`、`0xFFF1`），也接受完整的 128 位格式，带不带花括号均可。按索引选择依赖列表顺序；按 UUID 选择则不受 GATT 表顺序调整的影响。

当应用内的 AI 助手发送这些命令时，除了列表查询和获取配置的命令之外，其余每条命令都需要开启**允许控制设备**，而且每次调用仍会征求你的确认。该开关位于 AI 助手面板中顶栏扳手图标（**设置**）按钮下方。

## 常见问题与陷阱

| 现象 | 原因与解决办法 |
|---------|---------------|
| 扫描不到设备 | SerialAgent 只列出广播了名称的外围设备；请在固件中设置名称。否则请给外围设备断电重启并点击重新扫描图标。在 macOS 上，请在**系统设置 > 隐私与安全性 > 蓝牙**中授予 SerialAgent 蓝牙权限。 |
| 已连接，但不出现特征值 | 只有在你选好服务并发现其特征值之后，**特征值**下拉框才会显示；请先选择服务。有些外围设备只有在操作系统的蓝牙设置中完成配对后才公开服务（Windows 蓝牙设置、macOS 系统设置，或 Linux 上的 `bluetoothctl`）。 |
| 已连接，但没有数据到达 | 特征值必须具有 Notify 属性（程序中的 `PROPERTY_NOTIFY`）和 CCCD（`BLE2902` 描述符）；无 Notify 和仅 Indicate 的特征值都收不到数据。SerialAgent 不显示特征值属性，请在固件中确认。 |
| 吞吐量低于预期 | 连接间隔由外围设备和操作系统设定，它限制了每秒的数据包数量。参见 MTU 与吞吐量；可以修改固件要求更短的连接间隔。 |
| 连接几秒后断开 | 有些要求加密的外围设备在你在操作系统蓝牙设置中完成配对之前会断开链路。请先配对，再重新连接。 |
| 第二个窗口无法连接 | 大多数外围设备同一时间只接受一个中央设备连接。你昨天配对过它的手机也算一个。 |
| Linux 上显示没有适配器 | 运行 `bluetoothctl list`；如果没有打印出控制器，说明 BlueZ 没有看到蓝牙适配器。 |

## 延伸阅读

- [Bluetooth Low Energy Fundamentals (Nordic Developer Academy)](https://academy.nordicsemi.com/courses/bluetooth-low-energy-fundamentals/)

## 另请参阅

- [协议配置指南](Protocol-Setup-Guides.md)：各协议在设备设置面板中的选项说明。
- [故障排除](Troubleshooting.md)：配对、权限和适配器检测的诊断方法。
