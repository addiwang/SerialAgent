# MQTT 发布器（扩展功能）

你的 ESP32 通过 USB 打印 `21.4,43`，而另一台机器上的 Node-RED 流程需要这些数字。MQTT 发布器（MQTT Publisher）把设备的数据发送到 MQTT 代理服务器（broker）——一种把消息转发给所有订阅了某个主题（topic）的客户端的小型服务器——因此第二台机器完全不需要直接和设备通信。它是 SerialAgent MQTT 支持的出站方向，入站方向是 [MQTT 订阅驱动](Drivers-MQTT.md)。如果你刚接触 MQTT，[MQTT 主题与语义](MQTT-Topics.md)用一页篇幅解释主题、QoS 和保留消息（retained message）。

MQTT Publisher 属于扩展功能，SerialAgent 按开源路线图逐步实现。功能可用时，下方描述的连接、发布和测试控件按所述方式工作。

## 发布你的第一帧

你需要一个已经能解析设备帧的项目（见[项目编辑器](Project-Editor.md)）。

1. 安装 [Mosquitto](https://mosquitto.org) 并启动它。它监听 `127.0.0.1:1883`，并附带下文用到的 `mosquitto_sub` 命令。
2. 在项目编辑器中，选中 **Data Export（数据导出）** 下的 **MQTT Publisher**。
3. 保持 **Hostname（主机名）** 和 **Port（端口）** 为默认值（`127.0.0.1`、`1883`），将 **Topic Base（基础主题）** 设为 `sensors/demo`。
4. 将 **Payload（有效载荷）** 设为 `Dashboard Data (JSON)`（默认是 `Raw RX Data`），并打开 **Enable Publishing（启用发布）**。
5. 可选点击 **Test Connection（测试连接）**，然后连接你的设备。

在终端中查看该主题：

```text
mosquitto_sub -t 'sensors/demo' -v
```

每个发布周期（默认每秒 10 次）都会打印一行类似下面的内容。标题和数值来自你的项目，因此你的输出会有所不同。

```text
sensors/demo {"title":"My Project","frameCount":3,"groups":[...]}
```

Test Connection 只能证明代理服务器接受你的连接。终端才能告诉你数据是否在流动。

## 在哪里配置

在项目编辑器中，**MQTT Publisher** 节点位于左侧树的 **Data Export** 下（扩展功能节点），旁边是 InfluxDB Sink。选中它会打开一个表单式编辑器。

表单上方的标题栏显示实时连接状态（连接正常时为绿色 LED + "Connected to broker"，否则为红色 LED + "Not connected"）和五个操作按钮，这些按钮在打开 **Enable Publishing** 之前全部禁用：

- **Test Connection（测试连接）。** 用当前设置打开一个一次性连接，最多等待五秒，并在消息框中报告结果（"MQTT broker reachable"、"MQTT broker unreachable"，或扩展功能不可用时的 "MQTT publisher unavailable"）。它只检查 CONNECT，不发布任何内容，也不测试发布权限。它独立于实时连接，因此在 Publisher 已连接时可以安全运行。探测会强制 **Clean Session（清除会话）** 开启、**Keep Alive（保活）** 设为 5 s，保留你的 **Protocol Version（协议版本）**，并使用加了 `-probe` 后缀的 Client ID。实时连接每次尝试允许 15 s。
- **Edit Script（编辑脚本）。** 仅当 **Payload** 为 `Custom Script` 时可见。打开脚本编辑器对话框（见下文“Custom Script 模式”）。
- **Load CA Certs（加载 CA 证书）。** 仅当 **Use SSL/TLS** 开启时启用。把某个文件夹中的 PEM 证书添加到内存中的信任库；证书不随项目保存。
- **Client Certificate（客户端证书）。** 仅当 **Use SSL/TLS** 开启时启用。选择用于双向 TLS 的 PEM 证书。
- **Private Key（私钥）。** 仅当 **Use SSL/TLS** 开启时启用。选择匹配的 PEM 密钥；默认使用证书文件。

只要 **Enable Publishing** 开启且主机名和端口已填写，Publisher 就会自动连接。如果连接期间修改了任何代理服务器设置，它会断开并用新值重新连接。

同一配置也可以通过 [API](API-Reference.md) 命令 `project.mqtt.publisher.getConfig`、`project.mqtt.publisher.setConfig` 和 `project.mqtt.publisher.getStatus` 用脚本控制。`setConfig` 只修补你传入的键。

## 表单字段

### Publishing（发布）

| 字段 | 作用 |
|-------|--------|
| **Enable Publishing（启用发布）** | 主开关。关闭时 SerialAgent 不发布任何内容。 |
| **Payload（有效载荷）** | 选择线路格式。默认 `Raw RX Data`。四种选项见下文“有效载荷模式”。 |
| **Publish Rate (Hz)（发布速率）** | 每秒消息数，1-30（超出范围的值会被钳制），默认 10。两个发布周期之间到达的帧会合并为一条 MQTT 消息一起发出。代理服务器 I/O 在自己的工作线程上运行，因此慢速网络绝不会阻塞帧解析或看板。 |
| **Topic Base（基础主题）** | 所发布有效载荷的基础主题。发送数据时必填；留空时 Publisher 保持连接但不发布任何内容。 |
| **Script Topic（脚本主题）** | （仅当 **Payload** 为 `Custom Script` 时可见。）用户脚本发布到的主题。留空时默认为 **Topic Base**。 |
| **Publish Notifications（发布通知）** | 开启时，看板通知会同步镜像到 MQTT。 |
| **Notification Topic（通知主题）** | （仅当 **Publish Notifications** 开启时可见。）通知使用的主题。留空时默认为 **Topic Base**。 |

### Sparkplug

| 字段 | 作用 |
|-------|--------|
| **Publish as Edge Node（作为边缘节点发布）** | 在 Sparkplug B 命名空间下发布数据集，并处理出生（birth）、死亡（death）和重生（rebirth）消息，替代你所选的 **Payload**。见 [Sparkplug](Drivers-MQTT.md)。 |
| **Group ID（组 ID）** | （仅当 **Publish as Edge Node** 开启时可见。）边缘节点的逻辑分组。占位符 `Plant1`。 |
| **Edge Node ID（边缘节点 ID）** | （仅当 **Publish as Edge Node** 开启时可见。）在组内标识该节点。占位符 `SerialStudio`。 |
| **Device ID（设备 ID）** | （仅当 **Publish as Edge Node** 开启时可见。）可选。设置后，数据集将作为该节点的一台设备发布。 |

### Broker（代理服务器）

| 字段 | 作用 |
|-------|--------|
| **Hostname（主机名）** | 代理服务器地址（IP 或主机名）。默认 `127.0.0.1`。 |
| **Port（端口）** | TCP 端口。默认 `1883`（明文）；TLS 请用 `8883`。 |
| **Custom Client ID（自定义客户端 ID）** | 默认关闭：每次加载项目都会生成一个新的随机 16 字符 ID。只有当你的代理服务器要求稳定标识符时才打开（例如按客户端 ID 匹配的 ACL，或 `Clean Session = no` 的会话持久化）。开启后会出现 **Client ID** 一行。 |
| **Client ID（客户端 ID）** | （仅当 **Custom Client ID** 开启时可见。）CONNECT 时发送的标识符。该值随项目持久保存；自动生成的 ID 不会保存。 |
| **Username / Password（用户名 / 密码）** | 可选身份验证。密码以混淆形式保存在本机的凭据库中，绝不写入项目文件。凭据库按主机名和端口索引：更改其中任意一项会加载为该组合保存的凭据，而在另一台机器上打开的项目没有密码。 |
| **Protocol Version（协议版本）** | MQTT 3.1、3.1.1 或 5.0。默认 MQTT 5.0。 |
| **Keep Alive (s)（保活秒数）** | 空闲时 PING 数据包之间的间隔秒数。默认 60。 |
| **Clean Session（清除会话）** | CONNECT 时丢弃持久会话状态。默认开启。 |

### SSL / TLS

**Use SSL/TLS** 是主开关。开启后会出现以下字段：

| 字段 | 作用 |
|-------|--------|
| **Protocol（协议）** | 协商的 TLS 协议族：TLS 1.2、TLS 1.3、TLS 1.3 or Later、DTLS 1.2 or Later、Any Protocol，或 Secure Protocols Only（默认）。 |
| **Peer Verify（对端验证）** | `None`、`Query Peer`、`Verify Peer` 或 `Auto Verify Peer`（默认）。 |
| **Verify Depth（验证深度）** | 接受的最大证书链长度。默认 `10`；`0` = 无限制。 |
| **Client Certificate（客户端证书）** | 用于双向 TLS 的可选 PEM 证书（例如 AWS IoT Core）。路径随项目保存。 |
| **Private Key（私钥）** | 与证书匹配的 PEM 密钥。默认为证书文件。 |
| **Key Passphrase（密钥口令）** | 加密私钥的口令。以混淆形式保存在本机凭据库中，绝不写入项目文件。 |
| **ALPN (MQTT over port 443)** | 在 TLS 握手期间通告一个 ALPN 协议，让代理服务器能在防火墙后的 443 端口提供 MQTT 服务。 |
| **ALPN Protocol（ALPN 协议）** | （仅当 **ALPN (MQTT over port 443)** 开启时可见。）要通告的协议名称；AWS IoT 使用 `x-amzn-mqtt-ca`。 |

对于使用私有 CA 的代理服务器，请在启用 TLS 后点击标题栏中的 **Load CA Certs**。

## 有效载荷模式

**Payload** 下拉框在四种模式中选择。先从 `Dashboard Data (JSON)` 开始：它带有数据集标题和值，任何消费者都能读懂。需要紧凑的行时用 CSV，需要原封不动转发字节时用 Raw RX，消费者需要精确格式时用 Custom Script。一帧是设备打印的一行数据，例如 `21.4,43`。开启 **Publish as Edge Node** 时，Sparkplug 通道会取代全部四种模式。

| 模式 | 主题 | 每个周期的一条消息包含 |
|------|-------|----------------------------|
| Raw RX Data | **Topic Base** | 拼接后的设备字节 |
| Custom Script | **Script Topic**，为空则为 **Topic Base** | 拼接后的脚本输出 |
| Dashboard Data (CSV) | **Topic Base**，外加保留消息 `<Topic Base>/header` | 多行 CSV 行 |
| Dashboard Data (JSON) | **Topic Base** | 一份聚合的 JSON 文档 |

### Raw RX Data

在 MQTT Publisher（扩展功能）中，将 **Payload** 设为 `Raw RX Data` 时，从任何活动驱动收到的每一块字节都会原封不动地重新发布到 **Topic Base**。在一个发布速率周期内到达的所有数据块会拼接成一次发布。

这种模式适合想自己做解码的消费者。它也适合把串口设备的数据分流（tee）到现有 MQTT 基础设施，或者下游工具是订阅该主题的另一个 SerialAgent 实例的场合。

### Custom Script

将 **Payload** 设为 `Custom Script`（扩展功能）并编写一个 `mqtt(frame)` 函数（用 JavaScript 或 Lua），它接收一帧的字节（与[帧解析器](Frame-Parser.md)脚本看到的相同字节）并返回要发布的有效载荷，返回 `nil` / `null` 则跳过该帧。如果你的设备每行打印 `21.4,43`，`frame` 里就是这些字节。

```javascript
function mqtt(frame) {
  var parts = String(frame).split(",");
  return JSON.stringify({
    temperature: parseFloat(parts[0]),
    humidity:    parseFloat(parts[1])
  }) + "\n";
}
```

```lua
function mqtt(frame)
  local t, h = string.match(tostring(frame), "([^,]+),([^,]+)")
  if not t then return nil end
  return string.format('{"temperature":%s,"humidity":%s}\n', t, h)
end
```

两个示例发布的是相同的 JSON 行。

在一个发布速率周期内到达的每一帧都会经过脚本处理，返回的有效载荷首尾相接拼接成一次发往 **Script Topic**（若 Script Topic 为空则为 **Topic Base**）的 MQTT 发布。中间不会插入分隔符，因此如果消费者期望逐行读取，请在每个有效载荷末尾加上换行符。

点击标题栏中的 **Edit Script** 打开编辑器对话框。它与数据集转换编辑器布局相同：

- **Language（语言）** 下拉框：JavaScript 或 Lua。选择保存在项目文件中。
- **Template（模板）** 下拉框：常见集成的现成起点：
  - **Home Assistant Discovery + State**：发布自动发现配置消息以及逐帧状态更新。
  - **InfluxDB Line Protocol**：格式化 `measurement,tag=value field=value timestamp` 行，适合 Telegraf 的 `mqtt_consumer` 输入。时间戳来自 `os.time()`。
  - **Sparkplug B (NDATA)**：形状类似 Sparkplug 数据消息的 JSON 有效载荷，适合只需要该结构的消费者。要获得真正的边缘节点（带 protobuf 有效载荷、别名、出生和死亡证书以及重生处理），请勾选 **Publish as Edge Node**，而不是使用这个模板（[Sparkplug](Drivers-MQTT.md)）。时间戳来自 `os.time()`。
  - **AWS IoT / Azure IoT Shadow**：两个云平台都接受的 `{"state":{"reported":{...}}}` 有效载荷。
- 带语法高亮的代码编辑器，Ctrl-I 格式化选中内容，Ctrl-Shift-I 格式化整个文档。
- 底部的测试行：把示例字节粘贴到 **Frame** 中，如果是十六进制编码就勾选 **Hex**，点击 **Test**，对话框会显示脚本将发布的字符串（或错误信息）。这在一个一次性引擎中运行，绝不会触碰实时代理服务器会话。
- **Apply（应用）** 把脚本保存到项目中；**Cancel（取消）** 放弃更改。

限制：

- 脚本惰性编译，在代码更改后第一帧到达时才在工作线程上编译。
- 脚本调用失败的帧会被跳过；批次中的其余部分照常发布。
- JavaScript 和 Lua 调用都在 500 ms 的时间预算内运行；超时的调用会被终止，该帧被跳过。
- Lua 运行在沙箱中，只限于 `table`、`string` 和 `math` 库，外加受限的 `os` 表（`os.time`、`os.date`、`os.clock`、`os.difftime`）；`load`、`loadfile` 和 `dofile` 已被移除。
- **Test** 使用相同的沙箱，因此沙箱错误会在那里显现。它不能证明脚本处理得了每一帧真实数据；请用订阅者确认。

### Dashboard Data (CSV)

在 MQTT Publisher（扩展功能）中，将 **Payload** 设为 `Dashboard Data (CSV)` 时，每个解析后的帧得到一行 CSV，列与项目的数据集布局一致（列顺序与 CSV 导出相同）。在一个发布速率周期内到达的每一帧都会拼接为发往 **Topic Base** 的一次多行发布。

CSV 表头作为一条**保留（retained）**消息发布一次到 `<Topic Base>/header`（Topic Base 为 `sensors/demo` 时即 `sensors/demo/header`），因此之后加入的任何订阅者都会立即收到结构定义，无需事先了解项目就能把列位置映射到数据集标题。当发布器检测到结构变化或代理服务器配置被重新应用时，表头会自动重新发布。

当消费者是支持 CSV 的工具（Telegraf、`mqtt-csv` 桥接器、日志脚本），而你又想要没有 JSON 开销的纯数值流时，使用这种模式。

### Dashboard Data (JSON)

在 MQTT Publisher（扩展功能）中，将 **Payload** 设为 `Dashboard Data (JSON)` 时，每个发布速率周期得到一份 JSON 文档。每个数据集的 `value` 和 `numericValue` 都是**数组**，保存该周期内收集到的所有采样，按到达顺序排列。根部的 `frameCount` 表示聚合了多少帧。

```json
{
  "title": "Audio Test",
  "frameCount": 3,
  "groups": [
    {
      "title": "Sensors",
      "datasets": [
        { "title": "Temperature", "value": ["21.4", "21.5", "21.5"], "numericValue": [21.4, 21.5, 21.5] },
        { "title": "Humidity",    "value": ["43",   "43",   "44"  ], "numericValue": [43, 43, 44] }
      ]
    }
  ]
}
```

当消费者是另一个看板、一个 Node-RED 流程，或是一个已经知道项目数据集布局、按批摄取的时序数据库时，选择这种模式。它的结构镜像了 [API 参考](API-Reference.md)中的 `frame_now` 有效载荷，但采样值是数组形式，便于批量摄取。

### Notifications（通知）

在 MQTT Publisher（扩展功能）中，当 **Publish Notifications** 开启时，发布到[通知中心](Notifications.md)的每个事件（报警状态转换、动作确认、错误消息）也会序列化为 JSON 并发布到 **Notification Topic**（若 Notification Topic 为空则为 **Topic Base**）。告警集成从这个主题向外分发，通知发布独立于 **Payload** 模式。

## 从帧解析器发布

当 MQTT Publisher（扩展功能）已启用并连接时，帧解析器、数据集转换和 [Canvas 控件](Canvas-Widget.md)脚本可以调用 `mqttPublish(topic, payload, qos = 0, retain = false)`，把计算出的值推送到任意主题，无论当前 **Payload** 模式是什么。

```javascript
function parse(frame) {
  mqttPublish("sensors/demo/avg", String(21.4), 0, true);
  return [21.4];
}
```

典型用途包括把派生指标（如滑动平均值）发到独立主题、把高速率数据抽稀后发一份副本给轻量远程看板，以及发布保留的“当前状态”值（`retain = true`，让代理服务器把最后一次读数交给新订阅者）。

一旦发布被排入工作线程队列，调用返回 `1`；如果 Publisher 未连接或扩展功能不可用，则返回 `-1`。实际向代理服务器发送在工作线程上异步进行，所以不要把返回值当作代理服务器的消息 ID。QoS 被钳制在 `0..2`。

当脚本的主要职责是构造发布有效载荷时，选择 **Custom Script** 模式。当主要职责是解析帧、发布只是附带动作时，请在帧解析器中调用 `mqttPublish()`。

## 常见陷阱

- **已连接，但什么都收不到。** **Topic Base** 为空（Publisher 保持连接但不发布）或 **Enable Publishing** 未打开。**Test Connection** 只检查 CONNECT，所以这两种情况下它都会通过。
- **选了 Custom Script 模式但不发布。** 脚本必须定义名称恰好为 `mqtt(frame)` 的函数（不是 `parse`，也不是 `publish`）。用编辑器中的 **Test** 检查示例输入。
- **发布器和订阅者在同一主题上无限循环。** 当订阅驱动监听 Publisher 的 **Topic Base** 时，代理服务器会把你自己的消息送回来，订阅器把它当作设备数据，Publisher 又礼貌地把它发出去。请使用不同的基础主题，或禁用其中一方。
- **不同机器上的两个实例报 "Client ID rejected"。** 两个 Publisher 需要不同的客户端 ID。默认（**Custom Client ID** 关闭）在每次加载时生成新的随机 ID，因此只有在两台机器上都开启 **Custom Client ID** 并输入相同值时才会发生。
- **TLS 上次会话能用，重启 SerialAgent 后失败。** 用 **Load CA Certs** 添加的证书只存在于内存中。每次启动后都要重新加载。
- **CSV 消费者看不到表头。** 它们还必须订阅 `<Topic Base>/header`。表头是保留消息，订阅后立即到达。

## 另请参阅

- [MQTT 主题与语义](MQTT-Topics.md)：主题、通配符、QoS、保留消息、会话。
- [MQTT 驱动（订阅器）](Drivers-MQTT.md)：入站方向，包括 Sparkplug。
- [协议配置指南](Protocol-Setup-Guides.md)：在项目编辑器中逐步配置 MQTT。
