# MQTT 主题与语义（扩展功能）

你的 ESP32 把读数发布到一个代理服务器（broker），Serial Studio 订阅该主题并绘制曲线：

```text
topic:   home/esp32-001/temperature
publish: mosquitto_pub -t home/esp32-001/temperature -m 23.5
filter:  home/esp32-001/#        (or home/+/temperature)
```

代理服务器是位于中间的 MQTT 服务器，`mosquitto_pub` 是 Mosquitto 的命令行工具，在这里代替你的 ESP32 发消息（在开发板本身上，通常由 PubSubClient 这类 MQTT 客户端库负责发布）。

要亲手试一下，请在电脑上安装 [Eclipse Mosquitto](https://mosquitto.org/)。在主窗口的**设置（Setup）**面板中，把总线类型设为 **MQTT 订阅者（MQTT Subscriber）**，**主机名**设为 `localhost`，**端口**设为 `1883`，**主题过滤器**设为 `home/esp32-001/#`，选择**快速绘图**并连接，然后运行 `mosquitto_pub` 那一行。负载 `23.5` 是一个数字，因此会生成一条曲线。

MQTT 订阅驱动（扩展功能，参见 [MQTT 订阅驱动](Drivers-MQTT.md)）把数据从代理服务器取入 Serial Studio，MQTT 发布器（扩展功能，参见 [MQTT 发布器](MQTT-Publisher.md)）则反方向把数据从 Serial Studio 发送到代理服务器。本页定义两者共用的 MQTT 术语。

## MQTT 概述

MQTT 是一种发布/订阅协议。当前版本是 5.0；3.1.1 仍然很常见。Serial Studio 在两处 MQTT 功能上都支持 3.1、3.1.1 和 5.0，并默认使用 5.0。

发布者和订阅者互不直接连接。各自都连接到一个**代理服务器（broker）**——一台 Serial Studio 和你的设备都能通过网络访问的服务器——由代理服务器负责路由。

```mermaid
flowchart LR
    P1[Publisher: Sensor A] -- "topic: factory/temp/A" --> Broker
    P2[Publisher: Sensor B] -- "topic: factory/temp/B" --> Broker
    P3[Publisher: Pump 1] -- "topic: factory/pumps/1" --> Broker
    Broker -- "subscribed: factory/temp/+" --> S1[Subscriber: Dashboard]
    Broker -- "subscribed: factory/#" --> S2[Subscriber: Logger]
    Broker -- "subscribed: factory/pumps/1" --> S3[Subscriber: Alarm]
```

发布者向某个主题发送消息，订阅者注册一个匹配模式。双方都不知道对方的存在，因此你可以增删任意一方而不影响其他部分。

## 主题

主题是用 `/` 分隔的分层字符串：

```text
factory/floor1/zone3/temperature
home/livingroom/sensors/humidity
serial-studio/devices/esp32-001/data
```

代理服务器不强制任何模式结构（schema），对它来说主题只是一个字符串。把较宽泛的范围放在前面、具体名称放在最后，这样一个通配符就能选中整个分支。

主题名称区分大小写。`Sensors/Temperature` 和 `sensors/temperature` 是两个不同的主题，代理服务器不会在它们之间转发。

### 通配符

只有订阅者才能在订阅过滤器中使用**通配符**。在订阅驱动的**主题过滤器**字段中输入（项目编辑器：数据源的连接设置；主窗口：**设置**面板）：

- `+` 恰好匹配一层。`factory/+/temperature` 匹配 `factory/floor1/temperature` 和 `factory/floor2/temperature`，但不匹配 `factory/floor1/zone3/temperature`。
- `#` 匹配当前父层及其下方的所有层级。`factory/#` 匹配 `factory`、`factory/a` 和 `factory/a/b`。它必须是过滤器的最后一个字符。

两个通配符都不匹配第一级以 `$` 开头的主题，例如 `$SYS/#`。一个常用的诊断技巧是临时订阅 `#`（或 `your/prefix/#`），观察代理服务器转发的所有非 `$` 主题。在终端里运行 `mosquitto_sub -t '#' -v` 可以达到同样效果。

在订阅者中开启 **Sparkplug** 会用 Sparkplug 命名空间替换过滤器，此时**主题过滤器**会被忽略。

## 给自己的主题命名

Serial Studio 不会创建下面的子主题。发布器写入你设定的**主题基名（Topic Base）**，外加一个保留消息 `<TopicBase>/header` 用于存放 CSV 列名。这里的结构只是给你自己设备的一个建议：

```text
<project>/<device>/data
<project>/<device>/notify
```

把项目放在最顶层，可以方便地按项目限定订阅者和 ACL（代理服务器上按用户划分的权限规则）的范围。设备放在下一级，这样一个订阅者既能用 `myproject/esp32-001/#` 跟踪单台设备，也能用 `myproject/+/data` 监控整个设备群。

给项目中的每个 MQTT 数据源分配各自的主题过滤器。如果一个过滤器匹配多台设备，除非设备在负载里自带身份标识，否则 Serial Studio 无法区分它们。

## 服务质量（QoS）

MQTT 发布可以携带三种 QoS 级别之一：

| QoS | 名称 | 保证 |
|-----|------|------|
| 0 | 至多一次 | 发完即忘。消息发出去就结束，不重传、无确认。可能丢失。 |
| 1 | 至少一次 | 发布者不断重发直到收到代理服务器确认。订阅者可能收到重复消息。 |
| 2 | 恰好一次 | 四步握手：PUBLISH、PUBREC、PUBREL、PUBCOMP。保证送达且不重复。速度最慢。 |

对于遥测数据，QoS 0 已经足够：丢了一个温度读数，下一个已经在路上了。当丢消息有问题但重复消息无所谓时选择 QoS 1，由你的应用程序忽略重复项。QoS 2 用于“必须恰好到达一次”的场合（例如计费事件），对连续数据流来说通常不值得付出它的开销。

订阅驱动（扩展功能）以 QoS 0 订阅。MQTT 发布器（扩展功能）的内置负载模式也以 QoS 0 发布。在 Sparkplug 边缘节点模式下（**作为边缘节点发布**），它还会以 QoS 1 注册遗嘱证书，并以 QoS 1 订阅其命令主题。在发布器的脚本模式下，`mqttPublish()` 钩子可以为每条消息请求 0 到 2 之间的任意 QoS 并设置保留标志。

```mermaid
sequenceDiagram
    participant P as Publisher
    participant B as Broker

    Note over P,B: QoS 0
    P-)B: PUBLISH

    Note over P,B: QoS 1
    P->>B: PUBLISH
    B-->>P: PUBACK

    Note over P,B: QoS 2
    P->>B: PUBLISH
    B-->>P: PUBREC
    P->>B: PUBREL
    B-->>P: PUBCOMP
```

## 保留消息

发布者可以把消息标记为**保留（retained）**。之后代理服务器会记住每个主题上最后一条保留消息，并在任何新订阅者订阅时立即投递给它。这是表达“当前状态”而非“事件”的方式：

- `home/heating/setpoint` 设为保留：当前设定值，任何订阅者都能立即拿到。
- `home/heating/events/setpoint-changed` 不设保留：变更事件，只有当时正在监听的客户端才能看到。

保留消息不会过期，除非设置了 MQTT 5 的消息过期时间。向某主题发布一条空负载并带上保留标志，即可清除该主题的保留消息。

Serial Studio 的发布器对 `<TopicBase>/header` 上的 CSV 表头使用保留消息，因此后加入的订阅者也能收到列结构（参见 [MQTT 发布器](MQTT-Publisher.md)）。

保留消息会在订阅时最先投递，在下一次正常发布到达之前看起来就像实时数据。订阅端不会给保留消息加特殊标记，所以刚连接时出现的陈旧数值就是一条保留消息。要清除它，向该主题发布一条带保留标志的空负载即可。

## 最后遗嘱

客户端连接时可以注册一条**遗嘱（Last Will）**消息：由主题、负载和 QoS 组成，如果客户端非正常断开，代理服务器就会代为发布。设备常用它来做在线状态指示：连接时发布一条保留的“在线”消息，并注册一条同一主题的“离线”遗嘱。

订阅驱动（扩展功能）不注册遗嘱。MQTT 发布器只在 Sparkplug 边缘节点模式下（**作为边缘节点发布**）注册一条遗嘱：一条 QoS 1、不保留的 NDEATH 消息。

## 会话与干净会话

除非你需要代理服务器在客户端离线时替它保存消息，否则请保持**干净会话（Clean Session）**开启。持久会话意味着代理服务器会按客户端 ID 记住客户端的订阅和排队的消息，即使断开重连也不会丢。**干净会话**在订阅驱动（设置面板）和 MQTT 发布器（项目编辑器，MQTT 发布器）中都默认开启，因此代理服务器在连接断开后就会忘记该客户端。

要让代理服务器为离线客户端缓存消息，请关闭**干净会话**，设置固定的客户端 ID，并从你自己的设备或通过发布器的 `mqttPublish()` 钩子以 QoS 1 或 2 向其发布（内置模式均为 QoS 0）。订阅驱动本身以 QoS 0 订阅，所以无论怎么设置，订阅数据源都收不到排队缓存的消息。

## 保持连接（Keep Alive）

在 CONNECT 报文中设定的保持连接间隔，是代理服务器等待客户端数据包的最长时间。客户端空闲时会发送 ping，从而重置计时器。订阅驱动只在**自动保持连接（Auto Keep Alive）**开启时（默认开启；仅在项目编辑器中提供）发送 ping。如果代理服务器在 1.5 倍保持连接时间内没有听到任何动静，就会断开连接，并在设置了遗嘱的情况下发布遗嘱。

**Keep Alive (s)** 在订阅驱动（设置面板）和 MQTT 发布器（项目编辑器，MQTT 发布器）中默认均为 60，取值范围为 0 到 65535。请选择一个比链路中最短空闲超时（路由器、企业防火墙、移动网络）更短的值；在信号不稳定的蜂窝链路上，使用 30 或 15。`0` 会禁用该机制，此后只有 TCP 层发现死连接时代理服务器才会察觉。

## 客户端 ID

同一代理服务器上的每个 MQTT 客户端都需要唯一的客户端 ID。Serial Studio 为两处功能分别生成随机的 16 字符 ID：

| 界面位置 | ID 规则 | 修改位置 |
|----------|---------|----------|
| MQTT 订阅驱动（扩展功能） | 一直保留，直到你手动更改 | 设置面板，**重新生成（Regenerate）** |
| MQTT 发布器（扩展功能） | 每次加载项目都会重新生成，除非开启**自定义客户端 ID** | 项目编辑器，MQTT 发布器，**自定义客户端 ID** |

如果两个客户端用相同的客户端 ID 连接同一代理服务器，代理服务器会踢掉较早连接的那个。连接同一代理服务器的两个 Serial Studio 实例需要不同的客户端 ID，同一项目中的两个 MQTT 数据源同样如此。

## 常用代理服务器软件

第一次测试时，在电脑上使用 [Eclipse Mosquitto](https://mosquitto.org/)：单个二进制文件，配置简单。规模更大时，[EMQX](https://www.emqx.io/) 和 [VerneMQ](https://vernemq.com/) 支持横向扩展，而 AWS IoT Core、Azure IoT Hub、HiveMQ Cloud 和 EMQX Cloud 属于托管云服务。

像 `test.mosquitto.org` 和 `broker.hivemq.com` 这样的公共测试代理服务器只适合开发调试；具体端口请查看各网站当前说明。不要把任何需要保密的内容发到上面——它们是公开的。

## 延伸阅读

- [HiveMQ MQTT 指南](https://www.hivemq.com/mqtt/)
- [mqtt.org，MQTT 官方网站](https://mqtt.org/)

## 另请参阅

- [MQTT 驱动（订阅者）](Drivers-MQTT.md)：订阅端的配置字段与行为（扩展功能）。
- [MQTT 发布器](MQTT-Publisher.md)：项目级出站发布端及其负载模式（扩展功能）。
- [协议配置指南](Protocol-Setup-Guides.md)：在项目编辑器中逐步配置 MQTT。
- [通信协议](Communication-Protocols.md)：所有支持的传输方式概览。
- [驱动：网络](Drivers-Network.md)：原始 TCP / UDP，即 MQTT 底层运行的传输层。
