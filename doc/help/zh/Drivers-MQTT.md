# MQTT 订阅驱动（扩展功能）

你的 ESP32 把读数发布到一台 MQTT 代理服务器（broker），而你希望它显示在仪表盘上。添加一个总线类型（Bus Type）设为 **MQTT Subscriber** 的数据源，输入代理服务器地址和主题过滤器，SerialAgent 就会把每条消息当作串口上到达的一行数据处理。

MQTT 订阅属于扩展功能，SerialAgent 按开源路线图逐步实现。

如果你对 MQTT 还不熟悉，[MQTT 主题与语义](MQTT-Topics.md)能在五分钟内讲清代理服务器、主题和通配符。

## 快速上手

1. 在主窗口的 **Device Setup（设备设置）** 面板中，将总线类型设为 **MQTT Subscriber**。
2. 将 **Hostname（主机名）** 设为 `test.mosquitto.org`，**Port（端口）** 设为 `1883`，**Topic Filter（主题过滤器）** 设为 `yourname/sensor`。请把 `yourname` 换成某个独一无二的字符串：这是一台公共共享的代理服务器，使用相同主题的任何人都能看到你的数据。
3. 在同一面板的 **Operation Mode（运行模式）** 下，选择 **Quick Plot (Auto-Detected Format)**（快速绘图）并连接。快速绘图不需要配置帧检测方式。
4. 在任意一台装有 Mosquitto 命令行工具的电脑上发布一行数据（`mosquitto_pub` 随 Mosquitto 软件包一起提供）：

```bash
mosquitto_pub -h test.mosquitto.org -t yourname/sensor -m "23.5,48.2"
```

随后会出现两条曲线，每个逗号分隔的数值对应一条。在 ESP32 或 Arduino 上，任何 MQTT 客户端库都可以发布同样的数据。使用 PubSubClient 库时，在完成常规的 Wi-Fi 连接设置后：

```cpp
WiFiClient net;
PubSubClient client(net);

client.setServer("test.mosquitto.org", 1883);
client.connect("yourname-esp32");
client.publish("yourname/sensor", "23.5,48.2");
```

## MQTT 订阅者能看到什么

代理服务器维护一张路由表。当发布者向某个主题发布消息时，代理服务器会把有效载荷的一份副本转发给主题过滤器（topic filter）与之匹配的每个客户端。该驱动以 QoS 0 订阅，并把每个匹配的有效载荷交给[帧解析器](Frame-Parser.md)，与 UART 数据源使用的解析器相同。空有效载荷会被丢弃，不匹配过滤器的消息也会被丢弃。

```mermaid
flowchart LR
    Dev1["Device A<br/>publishes to factory/A"] --> Broker
    Dev2["Device B<br/>publishes to factory/B"] --> Broker
    Broker -- "filter: factory/+" --> SS["Serial Studio<br/>MQTT source"]
    SS --> Dash["Dashboard"]
```

代理服务器保留消息边界：一次 200 字节的发布会作为一次 200 字节的读取到达。在项目文件模式下，在数据源上将 **Frame Detection Method（帧检测方式）** 设为 **No Delimiters（无分隔符）**（项目编辑器，数据源设置），每条消息就成为一帧，这适合大多数 MQTT 有效载荷。如果有效载荷自带起始或结束分隔符，请相应地进行设置。

像 `sensors/+/temp` 这样的过滤器允许许多发布者共用一个数据源，而 SerialAgent 仅凭字节本身无法区分它们。当仪表盘必须区分它们时，请把发布者的身份放进有效载荷中（CSV 中的一列 ID，或 JSON 中的一个 `device` 字段），或者为每个发布者使用单独的数据源。

### 对有效载荷的期望

驱动本身不解析有效载荷；它把字节交给该数据源[运行模式](Operation-Modes.md)对应的帧解析器：

- **Quick Plot (Auto-Detected Format)（快速绘图）** 绘制逗号分隔的数字：发布 `23.5,48.2,1013.25`，每个数值都会成为一条曲线。
- **Parse via Project File（通过项目文件解析）** 使用项目解析器支持的任何格式：JSON（配合调用 `JSON.parse(frame)` 的解析器）、CSV、固定字节结构体、二进制数据等。
- **Console Only (No Parsing)（仅控制台，不解析）** 在终端中原样显示有效载荷。

## 字段说明

同样的设置可以在两个地方找到：项目编辑器（数据源的 **Connection Settings（连接设置）**）和主窗口的 **Setup（设置）** 面板。下表使用项目编辑器中的标签名。首次连接只需端口和主题过滤器即可。

| 字段 | 说明 |
|------|------|
| **Hostname** | 代理服务器地址（IP 或主机名）。默认 `127.0.0.1`。 |
| **Port** | 代理服务器 TCP 端口。默认 `1883`。TLS 代理服务器请自行设为 `8883`；切换 TLS 开关不会改变端口号。 |
| **Topic Filter** | 要订阅的主题。支持 `+`（单层）和 `#`（剩余所有层级）通配符。必填；不填写则数据源无法打开。开启 Sparkplug 时忽略此项。 |
| **Client ID** | CONNECT 时发送的标识符。留空时自动生成（16 个随机字符）。 |
| **Username / Password** | 可选的代理服务器身份验证凭据。 |
| **MQTT Version** | MQTT 3.1、3.1.1 或 5.0。默认 MQTT 5.0。 |
| **Clean Session（清除会话）** | 每次连接时请求代理服务器忘记此客户端之前的订阅和排队消息。默认开启。 |
| **Keep Alive (s)（保活间隔）** | 连接时发送给代理服务器的保活间隔秒数。默认 60。 |
| **Auto Keep Alive（自动保活）** | 自动替你发送保活 PING 包；请保持开启。默认开启。 |

TLS 相关字段：

| 字段 | 说明 |
|------|------|
| **SSL/TLS Enabled（启用 SSL/TLS）** | TLS 总开关。默认关闭；开启后会显示以下字段。 |
| **SSL Protocol（SSL 协议）** | TLS 协议族。可选 Any Protocol、DTLS 1.2 or Later、Secure Protocols Only、TLS 1.2、TLS 1.3 或 TLS 1.3 or Later。默认 Secure Protocols Only（仅安全协议）。 |
| **Peer Verify Mode（对端验证模式）** | 可选 Auto Verify Peer、None、Query Peer 或 Verify Peer。默认 Auto Verify Peer（自动验证对端）。 |
| **Peer Verify Depth（对端验证深度）** | 接受的最大证书链长度。默认 `10`。 |
| **Client Certificate（客户端证书）** | PEM 客户端证书的路径，用于双向 TLS。可选；普通的仅 CA（服务器认证）TLS 请留空。 |
| **Private Key（私钥）** | 客户端证书对应私钥的路径。留空时默认与证书文件相同。 |
| **Key Passphrase（密钥口令）** | 加密私钥的口令（仅当私钥需要口令时填写）。 |
| **ALPN (MQTT over port 443)** | 在 TLS 握手期间提供 ALPN 协议名，这是代理服务器把 MQTT 复用到 443 端口的方式。默认关闭。 |
| **ALPN Protocol（ALPN 协议）** | 要提供的协议名称，仅在 ALPN 开启时显示。默认 `x-amzn-mqtt-ca`，这是 AWS IoT Core 在 443 端口上期望的名称；其他代理服务器有其各自的文档说明。 |

ALPN 只作用于握手阶段。如果你提供了错误的协议名，握手期间就会被拒绝，因此这里的失败会表现为 TLS 错误，而不是 MQTT 错误。

Setup 面板在 **Client ID** 旁多一个 **Regenerate（重新生成）** 按钮，多一行 **CA Certificates**（其 **Load From Folder…** 按钮用于导入自签名代理服务器的 PEM 证书），并在 **Client Certificate** 和 **Private Key** 旁各有 **Browse…** 按钮（这两个字段仅在 **Use SSL/TLS** 开启时显示）。它不提供 **Auto Keep Alive** 选项，并把四个标签名简写为 **Version**、**Use SSL/TLS**、**Peer Verify** 和 **Verify Depth**。

当 **Hostname** 为空、**Port** 为 `0` 或 **Topic Filter** 为空时，应用会拒绝连接，只写入一条日志警告而不弹出对话框。

代理服务器的用户名和密码以混淆（obfuscated）形式存储在应用设置中，而不是存储在操作系统钥匙串中。

这些字段也可通过 API Server（默认关闭，端口 7777）访问：`project.mqtt.subscriber.getConfig`、`setConfig` 和 `getStatus`。参见 [API 参考](API-Reference.md)。另一份分步操作指南见[协议配置指南](Protocol-Setup-Guides.md)中的 MQTT 章节。

## 一个项目中的多个 MQTT 订阅者

每个 MQTT 数据源都有自己独立的代理服务器会话、TLS 设置和订阅，因此一个项目包含两批 ESP32（一批连本地代理服务器，一批连云端代理服务器）就是一个普通的多数据源项目：

1. 在项目编辑器中添加一个数据源，将其 **Bus Type** 设为 **MQTT Subscriber**。
2. 为第一批设备设置 **Hostname**、**Port**、**Topic Filter** 以及所需的凭据。
3. 以同样方式添加第二个数据源，指向第二台代理服务器，或同一代理服务器上的另一个主题。

每个数据源有自己的帧解析器，其数据集也绑定在各自的数据源上。

同一台代理服务器上的两个数据源可以直接工作：各自有随机生成的 **Client ID**，除非你手动把一个数据源的 ID 复制给另一个，否则不会冲突。两个客户端共用一个 ID 就像走廊里挂着同一张姓名牌：代理服务器会保留较新的连接并踢掉较旧的，开启自动重连后它们甚至会互相反复踢下线。在项目编辑器中手动输入不同的 **Client ID** 即可；Setup 面板旁边的 **Regenerate** 按钮也能重新生成。

## TLS

对于在你本地网络之外也能访问到的代理服务器，请使用 TLS：

1. 将 **Port** 设为 `8883`，这是 MQTT-over-TLS 的标准端口。
2. 打开 **SSL/TLS Enabled**（Setup 面板中称为 **Use SSL/TLS**）。
3. 保持 **Peer Verify Mode**（Setup 面板中称为 **Peer Verify**）为 Auto Verify Peer。仅在测试自签名代理服务器时才将其设为 None，绝不要对公共代理服务器设为 None。
4. 如果代理服务器使用私有 CA，在 Setup 面板的 **CA Certificates** 下点击 **Load From Folder…**，并选择存放 PEM 证书链的目录。

对于双向 TLS，请填写 **Client Certificate**、**Private Key** 和 **Key Passphrase**。对于在 443 端口提供 MQTT 服务的代理服务器，请开启 **ALPN**。各项默认值见上文“字段说明”表格。

TLS 设置归属于各个数据源，因此同一项目中的两个订阅者可以使用信任根（trust root）不同的不同代理服务器。

## 常见陷阱

- **已订阅但没有数据。** 主题区分大小写：`Sensors/Temp` 与 `sensors/temp` 不同。层级数不对的过滤器会静默地漏掉所有消息。如果想看代理服务器实际收到了什么，请在你自己的代理服务器上运行 `mosquitto_sub -h <broker> -t '#' -v`；在公共代理服务器上则应缩小过滤器范围。
- **最先出现的是一个旧数值。** 你一订阅，代理服务器就会重放该主题的保留消息（retained message），因此你会在实时数据到来之前先看到上一次存储的数值。
- **TLS 握手失败。** 代理服务器的证书链不受信任。按上文“TLS”一节所述，用 **Load From Folder…** 导入 CA 证书。
- **同一过滤器收到混杂格式的有效载荷。** `sensors/+/temp` 过滤器如果同时抓到 `room1`（CSV）和 `room2`（JSON），单个帧解析器无法干净地解析两者。请统一格式，或每种格式单独使用一个数据源。
- **高发布速率。** 公共代理服务器会引入抖动，高速发布者会在代理服务器端排队积压。请把多次读数打包成一条消息，在帧解析器中再拆开。

## Sparkplug

除非你的设备已经使用 Sparkplug 协议，否则请跳过本节。

Sparkplug 是叠加在 MQTT 之上的一套规范：以 `spBv1.0` 为根的固定主题命名空间（例如 `spBv1.0/Plant/NDATA/Line1`）、protobuf 编码的有效载荷、声明节点发布内容的生命证书（birth certificate），以及节点掉线时由代理服务器发布的死亡证书（death certificate）。作为订阅方时，MQTT 驱动扮演主机应用程序（host application）的角色，把命名空间转换为数据集。作为生产方时，[MQTT 发布器](MQTT-Publisher.md)扮演边缘节点（edge node）的角色，边缘节点字段在那一页有专门说明。有效载荷遵循 Sparkplug B v1.0 规范，采用 Eclipse Tahu schema。

### 订阅

在 Setup 面板的 MQTT 区域勾选 **Sparkplug**；项目编辑器不为订阅方提供该选项。随后驱动会自行订阅 `spBv1.0` 命名空间，**Topic Filter** 不再生效。此时会多出两行：

| 字段 | 说明 |
|------|------|
| **Group ID（组 ID）** | 将订阅限制在一个分组内。留空表示代理服务器上的所有分组。不允许使用通配符和 `/`，因为组 ID 只是单个主题层级。 |
| **Create Project from Births（根据生命证书创建项目）** | 位于 **Sparkplug Project** 行中的一个按钮。根据迄今为止发现的指标生成项目。数据源连接后可用。 |

生命证书驱动解码过程。节点的生命证书列出它的各个指标（metric）名称，并分配后续数据消息所携带的数字别名。在生命证书到达之前收到的数据消息，或者带有生命证书从未声明过的别名的数据消息，会被暂时挂起，直到生命证书到达；无法解析的会被计数。每个边缘节点还会得到一个合成的 `Online` 指标，承载其上线与掉线状态，因此死机的节点会显示为离线，而不只是数值停止更新。序列号按节点进行检查，出现跳号会被计数，而不是用插值掩盖过去。

超出以下上限的流量会被拒绝并计数。

| 限制项 | 上限值 |
|--------|--------|
| 指标（Metrics） | 2048 |
| 节点（Nodes） | 256 |
| 每节点的设备数 | 64 |
| 生命证书到达前挂起的消息数 | 256 |

`project.mqtt.subscriber.getStatus` 会在连接状态旁返回一个 `sparkplug` 块，包含组 ID、已发现指标的数量以及各项计数器（序列号跳号、超限丢弃、解码错误等）。参见 [API 参考](API-Reference.md)。

### 根据生命证书创建项目

先连接，让生命证书到达，然后点击 **Create Project from Births**。按钮生成的项目包含：一个携带代理服务器设置和组 ID 的 MQTT Subscriber 数据源；每个发布作用域一个分组（一个边缘节点，或者当节点发布了下属设备时为一个设备）；每个发现的指标一个数据集；以及一个使用 **Sparkplug** 模板的内置帧解析器。该模板的 schema 参数由程序自动管理：请重新连接以发现更多指标并重新生成，而不要手工编辑它。在任何生命证书到达之前就点击生成，会提示没有发现任何指标，而不会写入一个空项目。

随后项目会在项目编辑器中打开，你可以自行定制。

### 作为边缘节点发布

如果你想把数据集作为 Sparkplug 边缘节点发布出去，请打开项目编辑器，进入 MQTT 发布器的 **Sparkplug** 区域并开启 **Publish as Edge Node（作为边缘节点发布）**。相关字段（**Group ID**、**Edge Node ID**、**Device ID**）以及生命证书、数据与重生（rebirth）行为在 [MQTT 发布器](MQTT-Publisher.md)中有详细说明。

## 另请参阅

- [MQTT 主题与语义](MQTT-Topics.md)：主题、通配符、QoS、保留消息、会话。
- [MQTT 发布器](MQTT-Publisher.md)：向外发布的一侧，以及 Sparkplug 章节中边缘节点字段的配置位置。
- [协议配置指南](Protocol-Setup-Guides.md)：在项目编辑器中分步配置 MQTT。
- [驱动：网络](Drivers-Network.md)：原始 TCP/UDP，适用于不需要代理服务器的场景。
- [故障排除](Troubleshooting.md)
- [Eclipse Mosquitto](https://mosquitto.org/)：适合自托管和测试的轻量级代理服务器。
