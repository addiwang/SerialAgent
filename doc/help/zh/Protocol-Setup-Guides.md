# 协议配置指南

一块以 115200 波特率运行 `Serial.println("1,2,3")` 的 Arduino 是最快的上手路径：选择 **UART/COM**，选定串口，将 **Baud Rate（波特率）** 设为 115200，并点击工具栏上的 **Connect（连接）**。随后控制台就会显示原始文本；再按[快速上手](Getting-Started.md)中的快速绘图（Quick Plot）教程即可把它变成曲线。快速绘图模式不需要项目文件：它要求以换行符结尾的逗号分隔数值，这正是 `Serial.println("1,2,3")` 发送的格式。

**Setup Panel（设置面板）** 就是窗口右边缘的 **Device Setup（设备设置）** 面板，你在其中选择驱动并填写连接参数。项目级设置（例如 MQTT Publisher 发布器）则位于项目编辑器中。

UART、网络和 Bluetooth LE 是基础驱动；其余驱动属于扩展功能，SerialAgent 按开源路线图逐步实现。OPC UA、EtherNet/IP、S7 和 IEC 104 有各自的专属页面：[OPC UA](Drivers-OPC-UA.md)、[EtherNet/IP](Drivers-EtherNet-IP.md)、[S7](Drivers-S7.md)、[IEC 104](Drivers-IEC-104.md)。协议选型见[通信协议](Communication-Protocols.md)；驱动模型见[设备](Devices.md)。

标注为“扩展功能”的章节对应 SerialAgent 按开源路线图逐步实现的扩展能力。

## 串口 / UART 配置

**功能级别：** 基础

**前提条件：** 设备已通过 USB 或 RS-232/RS-485 适配器连接。如有需要已安装驱动（CH340、FTDI、CP210x）。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **UART/COM**。
2. 从 **COM Port** 下拉框选择 COM 端口（Windows）、`/dev/ttyUSBx` 或 `/dev/ttyACMx`（Linux），或 `/dev/cu.usbserial-*`（macOS）。
3. 将 **Baud Rate** 设为与设备一致。默认：9600。常见值：9600、115200、921600。该输入框可直接编辑，列表中没有的波特率可以直接键入。
4. **Data Bits（数据位）** 默认为 8，**Parity（校验位）** 默认为 None（无），**Stop Bits（停止位）** 默认为 1，**Flow Control（流控制）** 默认为 None；请按需修改以匹配你的设备。
5. 如果你的设备利用 DTR 作为复位信号（Arduino 开发板正是用这根线在连接时复位），保持 **Send DTR Signal** 开启（默认）。如果 DTR 脉冲会导致设备意外复位，请将其关闭。
6. 可选：开启 **Auto Reconnect（自动重连）**（默认关闭），以便设备拔出再插回后自动重连。
7. 点击 **Connect**。

### 故障排除

- **端口未列出：** 在 Linux 上，参见[串口权限说明](Linux-Installation.md)。在 Windows 上，安装对应的 USB 转串口驱动。在任何平台上，都值得换一根 USB 数据线或换一个 USB 口试试。
- **连接后没有数据：** 先确认波特率与设备上的 `Serial.begin()` 一致。如果控制台里有文本显示但没有任何曲线，说明应用没有看到以换行符结尾的逗号分隔行；参见[帧解析器](Frame-Parser.md)。也可以试着切换 **Send DTR Signal**。
- **数据乱码：** 乱码是两端设备说话速度不一致的典型表现。请对照设备文档再次核对波特率。

完整驱动参考：[UART](Drivers-UART.md)。

## TCP 网络配置

**功能级别：** 基础

**前提条件：** 设备与电脑在同一网络中，或设备可通过互联网访问。已知设备 IP 地址和端口号。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Network**。
2. 将 **Socket Type（套接字类型）** 设为 **TCP**。
3. 填写 **Remote Address（远程地址）**（设备的 IP 地址或主机名）。默认：`127.0.0.1`。
4. 填写设备正在监听的 **Remote Port（远程端口）**。默认：23，只是一个占位值；请设为设备实际监听的端口。
5. 点击 **Connect**。

SerialAgent 在发起连接时解析主机名。无法解析的主机会表现为连接错误，而不是 **Connect** 按钮变灰。

SerialAgent 只作为 TCP 客户端：它主动向外连接监听服务器，从不接受入站连接。如果设备预期主动把数据推送给某个监听端，请在应用前面跑一个小型 TCP 中继（relay），或者改用 UDP。

### 故障排除

- **连接被拒绝（Connection refused）：** 检查设备是否正在你输入的端口上监听，`ping` 一下确认网络可达，并检查两端的防火墙规则。
- **连接超时：** 核对 IP 地址。设备也可能位于不同子网或 NAT 之后。

完整驱动参考：[网络](Drivers-Network.md)。

## UDP 网络配置

**功能级别：** 基础

**前提条件：** 已知设备 IP 地址和端口号。若要接收数据，设备必须向电脑的 IP 发送数据。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Network**。
2. 将 **Socket Type** 设为 **UDP**。
3. 填写 **Remote Address**（设备 IP 地址或组播地址）。默认：`127.0.0.1`。
4. 填写 **Remote Port**（SerialAgent 回写数据时的目标端口）。默认：53，只是一个占位值；请设为设备接收数据的端口。勾选 **Multicast（组播）** 时此字段隐藏。
5. 将 **Local Port（本地端口）** 设为电脑用于接收数据的绑定端口。使用 `0`（默认）表示自动分配端口；当设备发往固定已知的目标端口时，请绑定固定端口。
6. 如果远程地址是组播组地址（例如 `239.x.x.x`），可选开启 **Multicast**。SerialAgent 会在连接时加入该组播组。
7. 点击 **Connect**。

### 故障排除

- **收不到数据：** 检查设备是否发往电脑的 IP 和正确的本地端口，然后查看防火墙规则，因为 UDP 默认经常被拦截。如果使用组播，请确认设备与电脑位于同一支持组播的网络网段。
- **收到来自错误来源的数据：** UDP 是无连接的，因此任何发往你绑定端口的数据都会被接收。如有需要，请用防火墙规则或应用层过滤加以限制。

完整驱动参考：[网络](Drivers-Network.md)。

## Bluetooth LE 配置

**功能级别：** 基础

**前提条件：** 电脑配有 Bluetooth 4.0+ 适配器。BLE 设备已上电并处于广播模式（未连接到其他主机）。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Bluetooth LE**。
2. 确保电脑蓝牙已开启。一旦选中该驱动，SerialAgent 就会开始扫描 BLE 设备。
3. 你的设备会在几秒内出现在 **Device** 下拉框中；如果没有出现，见下方“故障排除”。
4. 从下拉框中选择你的设备。
5. 如果设备暴露了多个 GATT 服务，从 **Service** 下拉框中选择合适的服务。
6. 选择承载遥测数据的 **Characteristic（特征）**（通常是通知型特征，即主动向 SerialAgent 推送新值的特征）。固件文档或 BLE 扫描类 App 会列出哪个特征负责通知；发送你读数的那个特征就是目标。
7. 点击 **Connect**。

### 故障排除

- **找不到设备：** 确认设备正在广播且未与另一台主机配对，然后试着移近一些，并重启电脑上的蓝牙。在 macOS 上，在“系统设置”中授予应用蓝牙权限。
- **已连接但没有数据：** 检查是否选对了服务和特征；该特征必须支持通知（notifications）或指示（indications）。之后再确认设备确实在主动发送数据。
- **适配器不可用：** 在 Linux 上，确认 `bluetoothd` 正在运行，且当前用户属于 `bluetooth` 组。

完整驱动参考：[Bluetooth LE](Drivers-Bluetooth-LE.md)。

## MQTT 配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** 可访问一台 MQTT 代理服务器。已知代理服务器主机名、端口和凭据（如果有的话）。已知主题过滤器（订阅方）或基础主题（发布方）。

要么是你的传感器已经在向代理服务器发布数据，要么是你希望本应用向代理服务器发布数据。MQTT 在 SerialAgent 中有两个界面入口，分别对应这两种场景，并且二者可以在同一个项目中同时运行。

- **Subscriber（订阅者，按数据源配置的驱动）。** 把代理服务器上的一个主题当作串口或网络设备来对待。你在项目编辑器的 **Devices（设备）** 下配置它，方式与 UART 或 Network 完全相同。当数据已经在代理服务器上时使用它。
- **Publisher（发布者，项目级功能）。** 把解析后的帧、原始字节或通知推送到代理服务器。它在项目编辑器中有自己的 **MQTT Publisher** 节点（紧邻 Devices 下方）；当 SerialAgent 是数据生产方、下游工具订阅其数据时，使用的就是它。

### 订阅者：添加一个 MQTT 数据源

单设备配置时，在 **Setup Panel** 的 Connection 下拉框中选择 **MQTT Subscriber**，并在那里填写相同的字段即可。多设备项目则按以下步骤：

1. 打开项目编辑器。
2. 在 **Devices** 下添加一个新数据源（或选中现有数据源），把它的 **Bus Type（总线类型）** 设为 **MQTT Subscriber**。
3. 在 **Connection Settings** 下填写：
   - **Hostname** 和 **Port**（`1883` 为明文端口，`8883` 为 TLS 端口；默认 `1883`）。
   - 如果代理服务器要求身份验证，填写 **Username** / **Password**。
   - **Client ID**（自动生成；点击 **Regenerate** 重新生成一个）。
   - **Topic Filter（主题过滤器）**。示例：`sensors/#`、`device/+/telemetry`、`mydevice/data`。该字段为空时会阻止连接（启用了 Sparkplug 的情况除外）。
   - **Version**（MQTT 3.1、3.1.1 或 5.0）。
   - **Clean Session（清除会话）** 开启（默认）适合交互式使用。
4. 如需使用 TLS，开启 **Use SSL/TLS**，并选择 **SSL Protocol** 和 **Peer Verify** 模式。如果使用私有 CA，将 **CA Certificates** 设为 **Load From Folder…**，并选择存放 PEM 文件的目录。
5. 配置该数据源的帧检测方式。每条 MQTT 消息保留自己的有效载荷边界，因此请将数据源的帧检测方式设为 **No Delimiters（无分隔符）**：每条 MQTT 消息就成为一帧。
6. 保存项目并点击工具栏上的 **Connect**。

重复上述步骤再添加一个设为 **MQTT Subscriber** 的数据源，即可增加第二个代理服务器连接（或同一代理服务器上的第二个主题）。每个 MQTT 数据源都有自己独立的代理服务器会话、凭据和 TLS 配置。

完整的协议入门说明见 [MQTT 订阅驱动](Drivers-MQTT.md)。

### 发布者：配置项目级发布器

1. 打开项目编辑器，在左侧树中选中 **MQTT Publisher**。
2. 在 **Publishing（发布）** 下打开 **Enable Publishing（启用发布）**。
3. 选择 **Payload（有效载荷格式）**：
   - **Dashboard Data (JSON)** 把每一帧解析后的数据以紧凑 JSON 发布。
   - **Dashboard Data (CSV)** 把每一帧解析后的数据以 CSV 行发布。
   - **Raw RX Data（原始接收数据）** 把任意活动驱动收到的字节原样转发出去。
   - **Custom Script（自定义脚本）** 发布 `mqtt(frame)` 脚本钩子返回的值。
4. 设置 **Publish Rate (Hz)（发布速率）**，即发布器的发送频率（1–30 Hz，默认 10）。
5. 设置 **Topic Base（基础主题）**。如果此项为空，发布器会静默地不产生任何流量。
6. 开启 **Publish Notifications（发布通知）** 可把仪表盘事件同步到 MQTT；如果你希望通知与数据帧流使用不同主题，请设置 **Notification Topic**（留空时默认使用 Topic Base）。
7. 在 **Broker（代理服务器）** 下填写主机名、端口、凭据、协议版本和保活间隔。
8. 如需 TLS，开启 **Use SSL/TLS**，并选择协议、对端验证模式和验证深度。使用标题栏中的 **Load CA Certs** 添加私有 CA 的 PEM 证书。
9. 点击标题栏中的 **Test Connection** 探测代理服务器，而不会干扰当前活动会话。结果会显示在消息框中。
10. 点击标题栏中的 **Connect** 打开发布会话。

完整参考（包括帧解析器的 `mqtt(frame)` 脚本钩子）见 [MQTT 发布器](MQTT-Publisher.md)。

### 故障排除

- **连接失败：** 检查代理服务器地址和端口，然后用独立 MQTT 客户端（例如 MQTT Explorer、`mosquitto_sub`）测试，确认代理服务器可达。在发布器表单上，**Test Connection** 也能在应用内部执行同样的探测。
- **已订阅但没有消息：** 主题名区分大小写，请检查主题过滤器是否与设备发布的主题一致。调试时可临时把 `#` 作为主题过滤器来接收全部消息。
- **TLS 握手失败：** CA 证书必须与代理服务器的证书链匹配，请先核实这一点。加载新的 CA 后，断开并重新连接（或运行 **Test Connection**）使其生效。
- **发布者与订阅者在同一主题上形成回环：** 向项目自身订阅的主题发布数据会造成回声（echo）。请使用不同的基础主题，或关闭其中一侧。

## Modbus RTU 配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** RS-485 转 USB 适配器已连接到电脑。设备已按正确极性（A 接 A，B 接 B）接入 RS-485 总线，且两端各装有 120 欧姆终端电阻。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Modbus**。
2. 将 **Protocol** 设为 **Modbus RTU**。
3. 选择与你的 RS-485 适配器对应的 **Serial Port**。
4. 将 **Baud Rate** 设为与设备一致（常见：9600、19200、115200）。
5. 设置 **Parity**（Modbus 常用 Even 偶校验）、**Data Bits**（通常 8）和 **Stop Bits**（通常 1）。
6. 设置 **Slave Address（从站地址）**（设备在总线上的地址，1–247；默认 1）。
7. 点击 **Configure Register Groups…** 并添加一个或多个分组，每个分组指定：
   - **Register Type（寄存器类型）**：保持寄存器（Holding Registers，功能码 0x03，编号地址上的 16 位读写值）、输入寄存器（Input Registers，0x04，16 位只读值）、线圈（Coils，0x01，单个读写位）或离散输入（Discrete Inputs，0x02，单个只读位）。
   - **Start Address（起始地址）**：要读取的第一个寄存器（0–65535）。
   - **Register Count（寄存器数量）**：连续读取多少个寄存器（1–125）。
   - **Slave Address**：可选的分组级从站地址（1–247）。留空则使用 Setup Panel 中的 Slave Address，这也是在一条总线上轮询多台设备的方法。
8. 设置 **Poll Interval (ms)（轮询间隔）**。默认：100 ms，即以 10 Hz 轮询；取值范围为 50–60000 ms，超出范围的值会被限制到边界。
9. 点击 **Connect**。

### 根据寄存器分组生成项目

配置好寄存器分组后，SerialAgent 可以根据它们直接生成项目文件，省去手工搭建的工作：

1. 在选中 **Modbus** 的 Setup Panel 中，点击 **Configure Register Groups…** 并添加你的分组。
2. 在 **Modbus Register Groups（Modbus 寄存器分组）** 对话框中点击 **Generate Project（生成项目）**。
3. SerialAgent 会提示你保存 `.ssproj` 文件。
4. 随后自动打开项目编辑器，方便进一步定制。

生成的项目包含：每个寄存器块一个分组、每个寄存器/线圈一个数据集，以及一个自动生成的 Lua 帧解析器。帧解析器细节见下文“多分组轮询原理”一节。

### 故障排除

- **无响应：** 检查从站地址是否与设备匹配，波特率和校验位是否与设备设置一致。接线方面，检查 RS-485 极性并确认终端电阻已安装到位。
- **超时错误：** 增大轮询间隔或减少每组寄存器数量。同时检查物理总线是否存在干扰或线缆过长。
- **CRC 错误：** 几乎都是接线问题：A/B 线接反、缺少终端电阻或地环路。

完整驱动参考：[Modbus](Drivers-Modbus.md)。

## Modbus TCP 配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** 设备已连接到网络，且已知 IP 地址和 Modbus TCP 端口。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Modbus**。
2. 将 **Protocol** 设为 **Modbus TCP**。
3. 填写 **Host（主机）**（设备 IP 地址或主机名）。
4. 填写 **Port（端口）**（SerialAgent 预填 5020；标准 Modbus TCP 设备监听 502 端口）。
5. 设置 **Slave Address**（TCP 网关通常为 1，但可能有所不同）。
6. 点击 **Configure Register Groups…** 并添加一个或多个分组：**Register Type**（保持寄存器 Holding、输入寄存器 Input、线圈 Coils 或离散输入 Discrete Inputs）、**Start Address**（0–65535）、**Register Count**（1–125）以及可选的分组级 **Slave Address**。
7. 设置 **Poll Interval (ms)**。默认：100 ms；范围 50–60000 ms，超出范围的值会被限制到边界。
8. 点击 **Connect**。

### 故障排除

- **连接被拒绝：** 确认 IP 地址正确且设备正在你输入的端口上监听，然后检查防火墙规则。
- **连接超时：** 连接尝试在 5 秒后放弃；请检查 IP 地址和路由。
- **没有数据：** 核对从站地址、寄存器类型、起始地址和数量是否与设备的寄存器映射文档一致。

## Modbus 寄存器映射导入（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

寄存器映射文件描述了设备的每一个寄存器。SerialAgent 可以根据它生成包含寄存器分组、数据集、Lua 帧解析器和仪表盘控件的项目。

### 支持的格式

SerialAgent 根据文件扩展名自动识别格式，接受 **CSV**、**XML** 和 **JSON** 文件。

### 如何导入

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Modbus**。
2. 点击 **Import Register Map…（导入寄存器映射…）**。
3. 选择一个 CSV、XML 或 JSON 寄存器映射文件。
4. 在 **Modbus Register Map Preview（Modbus 寄存器映射预览）** 对话框中检查寄存器列表。
5. 点击 **Create Project（创建项目）**。SerialAgent 会提示你保存 `.ssproj` 文件。
6. 寄存器分组也会同时自动加载到 Modbus 驱动中。

### CSV 格式

CSV 是 Modbus 寄存器映射最常见的格式。大多数 PLC 厂商、SCADA 工具和设备数据手册都能导出或转换为这种格式。

**列说明**（必须有表头行，列顺序灵活；只有 `address` 必填，建议第二个添加 `name`）：

| 列名 | 别名 | 必填 | 默认值 |
|------|------|------|--------|
| `address` | `addr`、`register`、`reg` | 是 | 无 |
| `name` | `label`、`tag` | 否 | Register N |
| `type` | `register_type`、`function`、`fc` | 否 | holding |
| `dataType` | `data_type`、`format` | 否 | uint16 |
| `units` | `unit`、`eng_units` | 否 | 无 |
| `min` | `minimum`、`range_min` | 否 | 0 |
| `max` | `maximum`、`range_max` | 否 | 65535 |
| `scale` | `factor`、`multiplier` | 否 | 1.0 |
| `offset` | | 否 | 0.0 |
| `description` | `desc`、`comment`（没有 name 列时用作名称） | 否 | 无 |
| `slave` | `unit_id`、`unitid`、`device` | 否 | 连接的从站地址 |
| `bit` | `bit_index` | 否 | 整个字 |
| `rw` | `access`、`writable` | 否 | read-only |
| `order` | `word_order`、`byte_order` | 否 | abcd |

最后四列描述的是设备的硬件映射方式，而不是寄存器里存的内容：

- **`slave`**：寄存器所在的从站单元。来自不同单元的寄存器会变成各自独立的轮询块，分别从所属单元读取，生成的解析器通过响应携带的单元字节来区分它们。单设备总线请留空。（单独写 `unit` 仍然指 units 工程单位列。）
- **`bit`**：保持寄存器或输入寄存器内部的位索引（0 表示最低有效位）。该行会在所在块的 LED Panel 分组中生成一盏跟随该位的指示灯；字的其余部分不受影响。
- **`rw`**：填入 `w`、`rw`、`write`、`yes` 或 `true` 会把寄存器标记为可写。可写行还会在自动生成的 Controls（控制）面板中产生一个用于写入该寄存器的输出控件（线圈和位行用开关 toggle，数值寄存器用滑块 slider），并从该块的表格中读回状态。单次写入最多覆盖 123 个寄存器。每个控件都写保持寄存器（功能码 6 或 16）：线圈行的开关写入的是与线圈同地址的保持寄存器的 `0xFF00` 或 `0x0000`，而不是直接写线圈。只有当设备确实把该保持寄存器映射到该线圈时，才给线圈行标 `rw`。
- **`order`**：32 位或 64 位值的字/字节序：`abcd`（大端序，默认）、`cdab`（字交换）、`badc`（字节交换）或 `dcba`（小端序）。也接受别名 `big`/`little`/`swap`。

**寄存器类型取值：** `holding`（或 `0x03`、`3`、`hr`）、`input`（或 `0x04`、`4`、`ir`）、`coil`（或 `0x01`、`1`）、`discrete`（或 `0x02`、`2`、`di`）。

**数据类型取值：** `uint16`、`int16`、`uint32`、`int32`、`uint64`、`int64`、`float32`、`float64`、`bool`。未知类型回退为 `uint16`；`bool` 默认范围为 0–1。

这四个可选字段在 XML 中同样作为属性、在 JSON 中作为同名键（`slave`、`bit`、`rw`、`order`）被支持。

以 `#` 开头的行会被视为注释并跳过。

完整的映射示例见下文“示例文件”一节。

### 将厂商数据转换为 CSV

大多数 Modbus 设备文档以 PDF 或 Excel 表格形式提供寄存器映射。转换方法：

1. **识别各列：** 找出寄存器地址、名称/描述、数据类型和单位对应的列。
2. **映射寄存器类型：** 保持寄存器（功能码 03）、输入寄存器（04）、线圈（01）、离散输入（02）。
3. **注意多寄存器数值。** 一个 32 位值（`float32`、`uint32`、`int32`）占两个连续的 16 位寄存器；64 位值占四个。把地址设为第一个寄存器的地址，SerialAgent 会把后续部分一并读出作为单个数值。
4. **按需添加缩放系数：** 如果设备把温度存为原始值 × 0.1，在 CSV 中加上 `scale,0.1`。
5. **以 UTF-8 编码保存为 `.csv`**。

### XML 格式

支持两种布局：

**扁平式（类型作为属性）：**

```xml
<modbus>
  <register address="0" type="holding" name="Temperature" dataType="uint16" units="°C" min="0" max="150" scale="0.1"/>
  <register address="0" type="coil" name="E-Stop"/>
</modbus>
```

**嵌套式（类型取自父元素）：**

```xml
<modbus>
  <holding-registers>
    <register address="0" name="Temperature" dataType="uint16" units="°C"/>
  </holding-registers>
  <coils>
    <register address="0" name="E-Stop"/>
  </coils>
</modbus>
```

支持的父标签：`holding-registers`、`input-registers`、`coils`、`discrete-inputs`（带连字符或不带连字符均可）。

### JSON 格式

支持两种布局：

**扁平式（每个寄存器带类型）：**

```json
{
  "registers": [
    {"address": 0, "type": "holding", "name": "Temperature", "dataType": "uint16", "units": "°C", "min": 0, "max": 150, "scale": 0.1},
    {"address": 0, "type": "coil", "name": "E-Stop", "dataType": "bool"}
  ]
}
```

**分组式（类型取自键名）：**

```json
{
  "holdingRegisters": [
    {"address": 0, "name": "Temperature", "dataType": "uint16", "units": "°C"}
  ],
  "coils": [
    {"address": 0, "name": "E-Stop"}
  ]
}
```

支持的分组键：`holdingRegisters`、`holding_registers`、`holding`、`inputRegisters`、`input_registers`、`input`、`coils`、`discreteInputs`、`discrete_inputs`、`discrete`。

### 会生成什么内容

导入器会生成：

- **寄存器分组**：加载到 Modbus 驱动中（可立即连接）。
- **项目分组**：每一段连续且同类型的寄存器块对应一个 Data Grid 分组，外加每个分组一个工作区，以及一个 Overview（总览）工作区。
- **变量表**：每个块一张表，每个条目一个变量；解析器把数值发布到这些表格中，每个数据集通过一小段 Lua 转换把值读回来，因此数据集绝不依赖解析器通道顺序。
- **数据集**：每个寄存器条目一个，带有名称、单位、最小/最大值、绘图开关和控件类型（布尔量用带报警色带的 LED，温度/压力用仪表 Gauge，百分比用柱状条 Bar）。曲线和仪表按需从 Data Grid 行打开，而不是一开始就挤满仪表盘。
- **帧解析器**：一份带注释、可编辑的 Lua 解析器，每个寄存器对应一行声明式规格（spec）。它从 Modbus 协议帧中提取数值，处理各种数据类型（uint16、int16、float32 等），并应用缩放/偏移。解析器如何处理多个寄存器分组的细节见下文“多分组轮询原理”一节。

### 示例文件

一份液压测试台的 CSV 寄存器映射：

```csv
address,name,type,dataType,units,min,max,scale,offset
0,Temperature,holding,uint16,°C,0,150,0.1,0
1,Pressure,holding,uint16,PSI,0,5000,1,0
2,RPM,holding,uint16,RPM,0,3000,1,0
3,Valve Position,holding,uint16,%,0,100,0.1,0
4,Flow Rate,holding,float32,GPM,0,50,1,0
6,Motor Load,holding,uint16,%,0,100,0.1,0
7,Vibration,holding,uint16,mm/s,0,50,0.1,0
0,Pump Inlet Temp,input,int16,°C,-40,150,0.1,0
1,Pump Outlet Temp,input,int16,°C,-40,150,0.1,0
2,Ambient Temp,input,int16,°C,-40,80,0.1,0
0,E-Stop,coil,bool,,0,1,,
1,Motor Run,coil,bool,,0,1,,
2,Valve Open,coil,bool,,0,1,,
3,Alarm Active,coil,bool,,0,1,,
0,Door Sensor,discrete,bool,,0,1,,
1,Level Switch,discrete,bool,,0,1,,
```

同一份映射用 JSON 表示时采用扁平式布局（`"registers": [...]`），每行对应一个对象，例如 `{"address": 4, "type": "holding", "name": "Flow Rate", "dataType": "float32", "units": "GPM", "min": 0, "max": 50}`。用 XML 表示时采用嵌套式布局，每行对应 `<holding-registers>`、`<input-registers>`、`<coils>` 和 `<discrete-inputs>` 下的一个 `<register .../>` 元素。

## 多分组轮询原理

Modbus（扩展功能）按顺序轮询各寄存器分组，生成的 Lua 帧解析器负责解码每一份响应。

### 驱动侧

每个轮询周期，Modbus 驱动按列表顺序依次轮询分组 0，然后 1，然后 2，依此类推，并为每一份响应发出一帧。

### 解析器侧

Modbus 帧解析器通过响应的功能码（响应的第二个字节）把每份响应对应到某个寄存器块，并把其他块的最近数值保留在各自的变量表中。以两个分组为例，保持寄存器使用功能码 `0x03`、线圈使用 `0x01`，因此每份响应只更新自己那个块的数据集。如果某次响应超时，解析器保留该块之前的数值，并在下一次匹配的响应到达时重新同步。

### 实践注意事项

生成的 Modbus 解析器是可编辑的 Lua 脚本，每个寄存器对应 `BLOCKS` 规格中的一行（`name`、`offset`、`type`，以及可选的 `scale`/`shift`）。要添加一个寄存器，在那里加一行，再加上一个对应的表格变量和一个用 `tableGet()` 把它读回来的数据集。需要较大的结构调整时，请调整寄存器分组并重新生成项目。

## CAN 总线配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** CAN 转 USB 适配器（PEAK PCAN、Kvaser、CANable、SocketCAN 兼容设备等）已连接并安装好驱动。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **CAN Bus**。
2. 选择 **CAN Driver**（后端）。Qt 插件有 `socketcan`（Linux）、`peakcan`、`vectorcan`、`systeccan`、`tinycan` 和 `virtualcan`；CSS Electronics 的 `CANsub` 插件随应用附带；此外还内置了 `canable_gsusb`（CANable USB）、`slcan`（串口 CAN）和 `seeed_usbcan`（Seeed / Waveshare）后端。
3. 从下拉框选择 **Interface（接口）**（例如 `can0`、`PCAN_USBBUS1`）。
4. 将 **Bitrate（比特率）** 设置为与 CAN 网络完全一致。默认：500000。常见值：125000、250000、500000、1000000 bps。
5. 如果网络使用 CAN FD 帧，可选开启 **Flexible Data-Rate（可变数据速率）**。**Listen-Only（只听模式）**（被动监听；仅由 `canable_gsusb` 后端应用，见[只听模式支持说明](Drivers-CAN-Bus.md)）和 **Loopback（回环）**（自测）默认关闭。
6. 点击 **Connect**。

如果想省去手写项目文件的步骤，点击 **DBC Database** 下的 **Import DBC File…（导入 DBC 文件…）**：导入器会根据 CAN 信号数据库生成完整项目（见[自动生成项目](Auto-Generating-Projects.md)）。没有 DBC 时，帧会以二进制记录（ID、DLC、有效载荷）的形式交给[帧解析器](Frame-Parser.md)；请用 **Binary (Direct)** 解码器和你自己的解析函数来解码。

### Linux SocketCAN 准备

在应用中连接之前，先在终端里把 CAN 接口启用：

```bash
sudo ip link set can0 type can bitrate 500000
sudo ip link set up can0
```

对于 CAN FD，加上数据段比特率：

```bash
sudo ip link set can0 type can bitrate 500000 dbitrate 2000000 fd on
sudo ip link set up can0
```

### 故障排除

- **收不到消息：** 比特率必须与网络完全一致，哪怕只有轻微不匹配也会导致所有帧被拒绝。同时检查 CAN-H/CAN-L 接线和终端电阻（总线两端各 120 欧姆；在断电情况下测 CAN-H 与 CAN-L 之间电阻应约为 60 欧姆）。
- **接口未列出：** 确认适配器驱动已安装。在 Linux 上，用 `ip link show can0` 验证接口是否已启用。在 Windows 上，在设备管理器中检查 CAN 适配器。
- **只有错误帧：** 比特率不匹配、缺少终端电阻或总线竞争。检查所有物理连接。

完整驱动参考：[CAN Bus](Drivers-CAN-Bus.md)。

## 音频输入配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** 音频输入设备（麦克风、线路输入、声卡）已连接并被操作系统识别。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Audio**。
2. 从下拉框选择 **Input Device（输入设备）**（列出所有检测到的音频采集设备）。
3. 选择 **Sample Rate（采样率）**。常见：44100 Hz、48000 Hz。可用采样率取决于设备。
4. 保持 **Normalization（归一化）** 勾选（默认），即可得到 -1.0 到 1.0 范围内的浮点样本；此时驱动会自行选择采样格式，**Sample Format** 选择器隐藏。
5. 如果取消勾选 **Normalization**，请选择 **Sample Format（采样格式）**。选项视设备支持情况而定：Unsigned 8-bit（无符号 8 位）、Signed 16-bit（有符号 16 位）、Signed 24-bit（有符号 24 位）、Signed 32-bit（有符号 32 位）、Float 32-bit（32 位浮点）。
6. 选择 **Channels（声道）** 布局（Mono 单声道、Stereo 立体声或设备支持的多声道布局）。
7. 点击 **Connect**。

音频数据以 PCM 样本形式流入流水线，你可以用 Plot（曲线）、FFT Plot（FFT 曲线）和 Waterfall（瀑布图）控件查看它们。

### 故障排除

- **检测不到音频：** 检查下拉框中是否选对了输入设备，然后打开系统音频设置，确认输入未被静音且电平足够。在 macOS 上，授予麦克风权限。
- **信号失真：** 在系统音频设置中降低输入增益。连接传感器时请用线路输入（line-in）代替麦克风输入。
- **采样率选项不对：** 可用采样率由硬件上报；如果找不到你需要的采样率，请换用另一个声卡/音频接口。

完整驱动参考：[音频](Drivers-Audio.md)。

## 原始 USB 配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** USB 设备具有可访问的批量（bulk）、控制（control）或等时（isochronous）端点。Linux 上需要合适的 `udev` 规则；Windows 上需要 WinUSB 兼容驱动（可用 Zadig 安装）。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **USB Device**。
2. 从 **USB Device** 下拉框中挑选设备。设备显示格式为 `VID:PID – 厂商 产品名`。
3. 选择 **Transfer Mode（传输模式）**：
   - **Bulk/Interrupt Stream**（默认）：标准同步批量或中断 IN/OUT 传输。适用于大多数设备。
   - **Advanced (Bulk + Control)**：批量传输加上厂商特定的控制传输。启用前会弹出确认对话框，因为错误的控制请求可能导致硬件崩溃或损坏。
   - **Isochronous（等时）**：用于固定速率流式传输的异步等时传输。
4. 选择 **IN Endpoint（IN 端点）**（用于从设备读取数据）。
5. 选择 **OUT Endpoint（OUT 端点）**（用于向设备写入数据，如适用）。
6. 对于等时模式，将 **Max Packet Size（最大包大小）** 设为所选端点上报的最大传输大小（会根据端点描述符预填）。
7. 点击 **Connect**。

### 故障排除

- **设备未列出：** 在 Linux 上，添加允许你的用户访问该设备 VID/PID 的 `udev` 规则，然后运行 `sudo udevadm control --reload-rules && sudo udevadm trigger`。在 Windows 上，用 Zadig 为设备安装 WinUSB 驱动。在 macOS 上，只要没有内核驱动占用该设备，它就应该会出现。
- **权限被拒绝（Permission denied）：** 在 Linux 上，检查 `udev` 规则是否正确、当前用户是否在对应用户组中。用 root 身份运行可快速验证，但不建议在生产环境中这样做。
- **没有数据：** 检查是否选对了 IN 端点，以及设备固件是否正在向该端点发送数据。

完整驱动参考：[USB](Drivers-USB.md)。

## HID 配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** USB HID 类设备（手柄、摇杆、自定义 HID 固件、传感器）已连接。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **HID Device**。
2. 等待设备枚举。HID 设备每 2 秒自动重新枚举一次。
3. 从 **HID Device** 下拉框中挑选设备。设备显示格式为 `产品名称 (VID:PID)`。
4. 点击 **Connect**。
5. 连接成功后，**Usage Page** 和 **Usage** 字段会显示当前激活的 HID 集合（collection），这在设备暴露多个接口时很有帮助。

### 故障排除

- **设备未列出：** 在 Linux 上，为 `hidraw` 访问添加 `udev` 规则：在 `/etc/udev/rules.d/` 中创建一个文件，内容为 `KERNEL=="hidraw*", SUBSYSTEM=="hidraw", MODE="0666"`（或针对你的 VID/PID 的更严格规则）。在 Windows 和 macOS 上，HID 设备通常无需额外配置即可访问。
- **没有数据：** 检查设备是否正在主动发送 HID 报告（report）。有些 HID 设备只在状态变化时才发送报告（例如手柄按键按下时）。

完整驱动参考：[HID](Drivers-HID.md)。

## 进程 I/O 启动模式配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** 一个向标准输出（stdout）写出本应用可解析格式数据的脚本或可执行程序。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Process**。
2. 将 **Mode** 设为 **Launch Process（启动进程）**。
3. 输入 **Executable（可执行文件）** 路径，或点击 **Browse** 选择。不带路径的裸命令名会通过 PATH 环境变量解析。
4. 如有需要，输入 **Arguments（参数）**（进程的命令行参数）。
5. 可选设置进程的 **Working Dir（工作目录）**。
6. 点击 **Connect**。

应用会启动该进程，读取其合并后的 stdout 和 stderr，并把输出送入数据流水线。你还可以通过控制台向该进程的 stdin 写入数据。

### 故障排除

- **找不到进程（Process not found）：** 检查可执行文件路径。在 Linux/macOS 上，脚本还需要可执行权限（`chmod +x script.py`）。对于 Python 脚本，可能需要把 `python3` 指定为可执行文件，并把脚本路径作为参数传入。
- **没有数据：** 确保脚本刷新了 stdout（Python：在 `print()` 中使用 `flush=True`，或以 `python3 -u` 运行），因为缓冲的输出在缓冲区填满之前不会显示出来。
- **进程立即崩溃：** 检查工作目录和参数，并查看控制台输出中的进程报错信息。

完整驱动参考：[进程 I/O](Drivers-Process-IO.md)。

## 进程 I/O 命名管道配置（扩展功能）

**功能级别：** 扩展功能（SerialAgent 按开源路线图逐步实现）

**前提条件：** 一个外部进程正在向命名管道写入数据（Linux/macOS 上为 FIFO，Windows 上为 `\\.\pipe\Name`）。

### 步骤

1. 在 **Setup Panel** 中，从 Connection 下拉框选择 **Process**。
2. 将 **Mode** 设为 **Named Pipe（命名管道）**。
3. 输入 **Pipe Path（管道路径）**，或点击 **Browse** 选择。
   - Linux/macOS：`/tmp/myfifo`。如果 FIFO 尚不存在，SerialAgent 会自动创建它。
   - Windows：`\\.\pipe\MyPipeName`。外部进程必须在你连接之前就创建好命名管道。
4. 可选点击 **Pick Running Process…（选择正在运行的进程…）** 从列表中挑选一个正在运行的进程。
5. 点击 **Connect**。

SerialAgent 以只读方式打开命名管道，并把数据流式送入流水线。外部进程必须以写入方式打开管道。

### 故障排除

- **无法打开管道：** 在 Windows 上，写入方进程必须在应用连接之前就创建管道。在 Linux/macOS 上，管道缺失时应用会自行创建 FIFO；如果仍然打不开，请检查路径是否可写，以及是否已被其他进程占用。
- **没有数据：** 确保外部进程正在主动写入管道。在写端打开管道之前，管道不会交付任何数据。

完整驱动参考：[进程 I/O](Drivers-Process-IO.md)。

## 另请参阅

- [通信协议](Communication-Protocols.md)：协议概览与对比。
- [设备](Devices.md)：驱动模型、多设备项目以及各驱动摘要。
- [自动生成项目](Auto-Generating-Projects.md)：DBC、Modbus 映射和 Protobuf 导入器。
- [帧解析器脚本编写](Frame-Parser.md)：为自定义数据格式编写 `parse(frame)` 函数。
- [MQTT 主题与语义](MQTT-Topics.md)：MQTT 两个功能面共用的协议术语。
- [MQTT 订阅驱动](Drivers-MQTT.md)：深入讲解订阅驱动。
- [MQTT 发布器](MQTT-Publisher.md)：项目级发布器文档。
- [快速上手](Getting-Started.md)：初次配置教程。
- [故障排除](Troubleshooting.md)：通用故障排除指南。
