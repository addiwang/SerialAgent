# EtherNet/IP 驱动（扩展功能）

一台 CompactLogix 正在控制传送带，它的程序里有一个名为 `MotorSpeed` 的标签。把这个名字告诉 SerialAgent，数值就会绘制成曲线。EtherNet/IP 在普通以太网上承载 CIP（Common Industrial Protocol，通用工业协议）；该驱动是一个客户端，按列表轮询标签名称并把数值流式送入仪表盘。

该驱动面向网络上的 Rockwell/Allen-Bradley 和 Omron 控制器。如果设备通过 USB 串口打印数据，请改用 [UART 驱动](Drivers-UART.md)。该驱动是只读的：它不能改变机器状态，因此连接到正在运行的产线也是安全的。

EtherNet/IP 驱动属于扩展功能，SerialAgent 按开源路线图逐步实现。未包含该扩展模块的构建版本（例如配置为 `SS_ENABLE_EIP=OFF` 的构建）不包含 EtherNet/IP 客户端。

## 快速上手

1. 在设置面板中打开 **Connection** 下拉框，选择 **EtherNet/IP**，并填写 **Gateway（网关）**：控制器的 IP 地址或主机名。
2. ControlLogix 和 CompactLogix 保持 **CIP Path** 为 `1,0`；MicroLogix 和 PLC-5 需要清空该字段（见下文“连接设置”）。选择与控制器铭牌上印刷型号相符的 **Controller（控制器系列）**（见下文“控制器系列”）。
3. 打开 **Configure Tags…（配置标签…）**，填入通道名、标签名和类型（对于 `MotorSpeed` 填 `f32`），点击 **Add Tag（添加标签）**，然后关闭对话框。在添加任何一行之前，面板会显示 **No tags configured（未配置标签）**。
4. 点击 **Connect**。点击 **Create Project from Tags（根据标签创建项目）** 可为该列表生成一个仪表盘；`MotorSpeed` 会显示为一条名为 `MotorSpeed` 的曲线。

在终端中执行同样的配置（`--ethernetip-plc` 后面的标识符来自下文“控制器系列”）：

```bash
SerialStudio --ethernetip 192.168.0.10 --ethernetip-plc controllogix --ethernetip-tag "MotorSpeed:f32"
```

## 地址与类型

驱动不会从控制器读取标签的数据类型，因此你必须告诉 SerialAgent 它是什么类型。请选择与控制器一致的类型：`DINT` 对应 `i32`，`REAL` 对应 `f32`，`BOOL` 对应 `bool`，`STRING` 对应 `str`。类型选错会得到错误的数值，而不是报错，所以请对照编程软件中控制器标签列表的“数据类型”列逐一核对。

标签名称必须与控制器中的名称完全一致：

| 示例 | 读取内容 |
|------|----------|
| `MotorSpeed` | 控制器作用域的标签 |
| `Program:MainProgram.Counter` | 程序作用域的标签 |
| `Tank.Level` | 类型为 UDT（用户自定义结构体）的标签中的某个成员 |
| `Temperatures`，元素 `3` | 数组标签中的一个元素；标量标签请将 **Element（元素索引）** 留空 |

可声明的类型有 `bool`、`i8`、`u8`、`i16`、`u16`、`i32`、`u32`、`i64`、`u64`、`f32`、`f64` 和 `str`。标签名长度限制为 256 个字符，且不能包含 `&`、`=` 或空白字符；SerialAgent 会在连接前拒绝这类名称。`str` 类型的值会被截断为 255 字节。Gateway 和 CIP Path 同样不能包含 `&` 或 `=`；如果包含，点击 **Connect** 会失败并提示“The connection is not configured: check the host and the tag list”（连接未正确配置：请检查主机和标签列表）。

## 连接设置

1. **Gateway（网关）。** 应答 EtherNet/IP 通信的设备的 IP 地址或主机名：在 CompactLogix 上就是控制器本身，在 ControlLogix 机架上则是以太网桥接模块。
2. **CIP Path（CIP 路径）。** 从网关到 CPU 的路由，以逗号分隔的 CIP 路径表示。默认 `1,0`：背板端口 1、插槽 0。清空该字段表示直接寻址网关本身，MicroLogix 和 PLC-5 控制器需要的正是这种配置。
3. **Controller（控制器）。** 客户端所使用的控制器系列，从“控制器系列”一节中选择。默认 ControlLogix。系列选错会导致连接时所有标签都失败。
4. **Poll Interval (ms)（轮询间隔）。** 整个标签列表的读取周期，也是该数据源的帧率。默认 250 ms；界面和 API 会将其限制在 50–60000 ms 范围内。
5. **Tags（标签）。** **Configure Tags…** 对话框中保存标签列表：每行包含一个通道名、控制器的标签名、声明的类型以及可选的 **Element** 索引。通道名是仪表盘上显示的名字；留空则使用标签名。最多可配置 2048 个标签。连接期间列表处于锁定状态，因为帧布局在会话启动时已经确定；请断开连接后再编辑。
6. **Create Project from Tags。** 根据标签列表构建项目（见下文“生成的项目”）。

### 控制器系列

请选择控制器铭牌上印刷的系列名称。**Controller** 选择器按厂商的命名方式列出各个系列。命令行和 API 使用旁边对应的标识符（slug）：

| 选择器显示项 | `--ethernetip-plc` 和 `plcType` |
|--------------|----------------------------------|
| ControlLogix | `controllogix` |
| CompactLogix | `compactlogix` |
| MicroLogix | `micrologix` |
| Micro800 | `micrologix800` |
| PLC-5 | `plc5` |
| SLC 500 | `slc500` |
| Logix PCCC | `logixpccc` |
| Omron NJ/NX | `omron-njnx` |

### 轮询与增量帧

读取操作在驱动自有的线程上运行，绝不在 UI 线程上执行，因此控制器停止响应时只会拖慢轮询速率，而不会冻结窗口。

打开会话时，驱动会为每个已配置的标签创建一个 libplctag 句柄。如果控制器无法识别某个标签，连接尝试会失败并指出被拒绝的标签名，因此拼写错误会在连接时立即报告，而不是表现为某条曲线永远不动。

每一轮轮询按列表顺序读取每个标签，并与上一轮存储的值比较。只有变化的数值才会编码进一个二进制帧中。未变化的标签不会重发，仪表盘继续显示它们上次的值。

超时的读取会被计数，相关通道保持上次的值，因为 libplctag 会自行重连。在连续三轮轮询中没有任何标签应答后，链路会被判定为丢失，SerialAgent 随之断开连接。

每一帧都在轮询线程上于本轮开始时打上时间戳。因此录像和 CSV 导出携带的是轮询自身的时间，且时间戳绝不会倒退。

### 生成的项目

**Create Project from Tags** 会生成一个包含以下内容的项目：

- 一个 EtherNet/IP 类型的数据源，携带网关、CIP 路径、控制器系列、轮询间隔和标签列表，重新打开项目时无需重填标签即可重连。
- 每个程序作用域一个分组（如 `Program:MainProgram`），外加一个 **Controller Tags（控制器标签）** 分组用于控制器作用域的标签。
- 每个标签一个数据集：以通道名作为标题；布尔值在独立的 LED Panel 分组中显示为指示灯，数值类型绘制成曲线，字符串进入数据表格（Data Grid）。
- 一个使用 **EtherNet/IP tags** 模板的内置（Built-In）帧解析器。其 schema 参数随项目重新生成；请修改标签列表后重新生成项目，而不要手工编辑 schema。

生成的项目会在项目编辑器中打开，你可以自行定制。无界面（headless）API 命令 `io.eip.generateProject` 可以不弹出保存对话框直接完成同样的生成过程。

### 连接生命周期

按下 **Connect** 会在轮询线程上启动会话，并在控制器应答后报告一次结果。连接失败时会指出被拒绝的标签名及原因。如果已建立的会话中途断开，它会以正常断开流程结束；再次按下 **Connect** 会重新轮询同一批标签。

## 命令行

`--ethernetip-path` 默认为 `1,0`，`--ethernetip-plc` 默认为 `controllogix`。命令行会拒绝超出 50–60000 范围的 `--ethernetip-interval` 值并保留默认值 250。

```bash
SerialStudio --ethernetip 192.168.0.10 --ethernetip-path 1,0 \
  --ethernetip-plc controllogix \
  --ethernetip-tag "MotorSpeed:f32" \
  --ethernetip-tag "Temperatures:f32:3" \
  --ethernetip-interval 250
```

`--ethernetip-tag` 接受 `tag[:type[:element]]` 格式，可以重复使用。类型代码默认为 `f32`，标量标签请省略元素索引。不带 `--project` 参数时，SerialAgent 会根据标签列表自动生成项目，以便正确解码数据帧。

## API

API Server 默认关闭；启用后它监听 7777 端口，Socket API 在 `io.eip.*` 命名空间下暴露该驱动：`getConfig`、`getStatus`、`setProperty`、`addTag`、`removeTag`、`clearTags` 和 `generateProject`。`setProperty` 接受 `key` 和 `value`，支持的键为 `host`、`cipPath`、`plcType` 和 `pollInterval`。`plcType` 既接受“控制器系列”表中的标识符（slug），也接受该系列在上表中的行序号（从 0 开始计数，`controllogix` 为 0）；由于 API 面向机器调用，`getConfig` 和 `getStatus` 始终返回标识符（slug）。`getStatus` 返回会话状态和拉取的计数器：成功读取次数、失败读取次数、已发布帧数和链路断开次数。每条命令及其参数的说明见 [API 参考](API-Reference.md)中的 EtherNet/IP 驱动命令章节。
