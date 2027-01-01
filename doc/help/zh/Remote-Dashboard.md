# 远程仪表盘

硬件位于另一个房间的测试台上，而你希望在自己的工位上看到它的仪表盘。这正是远程仪表盘（Remote Dashboard）的用途。靠近硬件运行的 SerialAgent 是**发布端**（publisher），你桌面上的 SerialAgent 是**查看端**（viewer），查看端显示与发布端相同的分组、数据集和实时数值。远程仪表盘在所有构建中均内置可用，两侧都无需许可证。

查看端是只读的。你在查看端上的任何操作都不会到达设备，查看端磁盘上自己的项目也绝不会被修改。设备始终插在发布端上；查看端只需要有网络路由能到达发布端。该链路使用 SerialAgent 的 API 服务器（一个网络端口，默认 7777），默认处于关闭状态，需要你手动开启。

## 在一台机器上试用

1. 打开**偏好设置**（Preferences），进入**常规**（General）标签页、**API 与插件**（API & Plugins）分组，开启 **Enable API Server**（启用 API 服务器）。
2. 打开一个项目，以便有仪表盘可供展示。先不要连接设备：在本地已连接设备时，附加（Attach）会被拒绝。
3. 从[命令面板](Command-Palette.md)（**Ctrl+K**，macOS 上为 **Cmd+K**）运行 **Remote Dashboard**（远程仪表盘）命令。
4. 保持 Host 为 `127.0.0.1`、Port 为 `7777`、Token 留空，然后点击 **Attach**（附加）。

本地连接不需要令牌（token）。在未连接设备时，状态栏应显示 `connected, the remote is not producing data`（已连接，远端未产生数据）。单机测试只能展示布局，看不到实时数值。要看到实时数值，请在第二台机器上运行查看端，并阅读接下来两节。

## 发布端：允许外部查看端接入

同一台机器上的查看端只需完成第 1 步；另一台机器还需要第 2 步。

1. 开启 **Enable API Server**（**Preferences** > **General** 标签页 > **API & Plugins** 分组）。它默认关闭。下方的 **API Server Port** 字段用于设置端口（1024–65535，默认 7777）。
2. 开启 **Allow External API Connections**（允许外部 API 连接），并复制下方的 **API Access Token**（API 访问令牌）。此时会弹出确认对话框 **Allow External API Connections?**，点击 **Yes**（**No** 会保持开关关闭）。在该开关开启之前，令牌字段保持禁用且只读。请先阅读下文“信任模型”：该链路不加密。

在 **Allow External API Connections** 关闭时，服务器只监听回环地址（loopback）。关闭 **Enable API Server** 也会同时关闭 **Allow External API Connections**，因此重新开启服务器后需要再把它打开一次。

令牌旁边的刷新按钮会生成一个新令牌，并使旧令牌失效。

查看端需要知道发布端的局域网（LAN）地址（例如 `192.168.1.20`），并且发布端的防火墙需要放行 TCP 端口 7777（或你自定义的端口）。

发布端最多同时接受 32 个查看端，这也是 API 服务器的客户端上限。应用设置中的 `API/MaxViewers` 键只能调低这个上限；设为 `0` 会拒绝所有查看端，同时保留 API 的其余功能。界面中没有对应此项的输入框。

## 查看端：附加连接

在附加之前，发布端必须开启 **Enable API Server**；如果查看端在另一台机器上，还必须开启 **Allow External API Connections** 并提供令牌（见上文“发布端：允许外部查看端接入”）。

1. 从[命令面板](Command-Palette.md)（**Ctrl+K**，macOS 上为 **Cmd+K**）运行 **Remote Dashboard** 命令。此时会打开 **Attach to Remote Dashboard**（附加到远程仪表盘）对话框。
2. 填写连接字段：

| 字段 | 含义 | 默认值 |
|-------|---------|---------|
| Recent（最近使用） | 最近使用过的 12 个 `host:port` 端点；选中一个会自动填入下方字段（包括当时使用的令牌） | 使用过至少一个端点后显示 |
| Host（主机） | 发布端的主机名或 IP 地址 | `127.0.0.1` |
| Port（端口） | 发布端的 API Server Port（**Preferences** > **General** > **API & Plugins**） | `7777` |
| Token（令牌） | 发布端的 API Access Token；仅从另一台机器连接时需要 | 空 |

3. 点击 **Attach**（附加）。

当查看端自身的设备连接或录制正在进行时，无法附加。对话框会显示 `Disconnect the local device or close the open recording first.`（请先断开本地设备或关闭正在进行的录制。），且 **Attach** 保持禁用。

状态行会显示链路状态：

| 状态文本 | 处理方法 |
|-------------|------------|
| `Not attached.`（未附加） | 尚未连接；点击 **Attach**。 |
| `Attached to host:port - live, N datasets at N Hz.`（已附加到 host:port - 实时传输中，N 个数据集，N Hz） | 数值正在正常流动。 |
| `Attached to host:port - connected, the remote is not producing data.`（已连接，远端未产生数据） | 链路已建立，但发布端没有产生数据。请在发布端连接设备或打开项目。 |
| `Attached to host:port - no response, the link may be down.`（无响应，链路可能已断开） | 心跳已停止。检查发布端是否正在运行，以及主机、端口和令牌是否正确。查看端会保留最后一组数值，并在链路恢复后自动恢复。 |

如果附加失败，状态行会直接显示失败原因。

在附加状态下，工具栏上的 **Connect** 按钮会被 **Remote Dashboard** 按钮取代。点击它可重新打开对话框，然后点击 **Detach**（分离）。分离会恢复查看端之前的状态：它自己的项目、运行模式和连接状态。

查看端请求 60 Hz 的刷新率，发布端会在该请求值与自身仪表盘刷新率之间取较小值，范围在 1 到 60 Hz 之间。协商后的速率会显示在状态行中。

端点及其令牌会保存在查看端的应用设置中，重新打开对话框时会自动填入上次使用的发布端。

## 无界面（Headless）发布端

只有无显示器的主机（例如嵌入式 PC）才需要这样做。`serial-studio` 是已安装应用程序的可执行文件名（见[命令行界面](Command-Line-Interface.md)）。从命令行配置发布端：

```bash
serial-studio --headless --api-server --api-external --api-token-file /etc/serial-studio/token
```

`--api-external` 是 **Allow External API Connections** 开关的非交互式形式，会跳过确认对话框。令牌必须至少包含 32 个十六进制字符；可用 `openssl rand -hex 16` 生成一个。`--api-port <port>` 会替代默认的 7777，接受 1–65535（比设置字段的 1024–65535 范围更宽）。未提供令牌来源时，发布端会自动生成一个令牌。

通过 `--api-token-file <path>` 或 `SS_API_TOKEN` 环境变量传递令牌。`--api-token <token>` 也可以使用，但它会在该机器的进程列表中暴露令牌。

## 远程仪表盘查看端能收到什么

发布端会发送它的项目文档（分组、数据集、标题、单位）以及仪表盘上显示的实时数值。它不发送原始帧。在查看端上，控制台为空，CSV/MDF4 导出、MQTT 发布端和 Historian（历史记录器）都不会记录任何内容；如需记录，请在发布端上进行。如果发布端的项目在附加期间发生变化，查看端会自动采用新的布局。

FFT Plot、Waterfall 和 3D Plot 在查看端上不可用：它们需要每一个原始样本，而链路只传输用于显示的数值。这些控件会显示 `Not available on a Remote Dashboard.`（在远程仪表盘上不可用）。

项目会完整发送，但查看端在加载时会剥离其中的逻辑代码（见下文“信任模型”）。

## 信任模型

在家庭或实验室网络中可以直接使用；跨互联网使用时，请通过隧道传输。该链路不加密，因此请在可信网络上使用远程仪表盘；如果必须经过不可信网络，请通过 SSH 隧道或 VPN 传输。在没有远程查看端需要接入时，请保持 **Allow External API Connections** 关闭。

查看端只负责显示。伪造的发布端可以让它显示错误的数值，但无法让它执行任何代码。在加载发布端的项目之前，查看端会移除帧解析器、数据集转换及转换库、控制回路（Control Loop）、输出控件的传输函数、每个数据源的连接设置，以及 MQTT 发布端和 InfluxDB 配置块。查看端不解析任何数据、不向任何设备写入数据，也不自行发起任何连接。

Canvas 控件（用户编写的绘图脚本）仍会绘制，但它们的脚本运行在仅限绘制的沙箱环境中，无法调用 API，也无法访问设备、文件或进程。参见 [Canvas 控件](Canvas-Widget.md)。

已知风险点：

- 任何能截获流量的人都可以读取遥测数据和项目文档，包括其中的脚本和连接设置。令牌用于授权连接，但不保护传输中的内容。
- 持有令牌的人还可以在发布端上执行 API 命令。目前没有只读令牌。
- 记住的令牌存储在查看端的应用设置中，使用机器相关的密钥进行加密（混淆保护）。这只是混淆而非保险库：任何以查看端用户身份运行的人仍可以使用它们进行附加。把设置文件复制到另一台机器上则无法得到可用的令牌。

## 另请参阅

- [API 参考](API-Reference.md)：API 服务器、令牌处理和外部访问。
- [命令行界面](Command-Line-Interface.md)：无界面运行与配置参数。
- [操作员部署](Operator-Deployments.md)：锁定监控工作站。
