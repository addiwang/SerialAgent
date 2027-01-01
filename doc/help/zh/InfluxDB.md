# InfluxDB 导出（扩展功能）

你希望传感器读数出现在一个 Grafana 面板上，在采集运行时持续更新，并且在关闭 Serial Studio 后依然存在。InfluxDB 接收器（sink）在每条解析后的样本到达时将其发送到 InfluxDB 2.x 服务器。它不兼容 InfluxDB 1.x。如果服务器响应缓慢或宕机，接收器会丢弃数据点；解析和仪表盘照常运行。

它通常用于搭建供不在实验台旁的人查看的 Grafana 看板，或者汇聚多个实验台数据的共享历史库。如果要把样本保存在本地文件中，请改用 [CSV 导出](CSV-Export-Playback.md)、[MDF4](MDF4.md) 或[历史记录](Historian.md)。

## 快速配置

接收器写入的是你项目中的数据集，因此请先构建项目（见 [项目编辑器](Project-Editor.md)）。一台打印 `21.5,43,OK` 的设备，如果数据集标题分别为 Temperature、Humidity 和 Status，将产生下文“What gets written（写入内容）”一节中的示例行。

1. 安装 InfluxDB 2.x；它在 `http://localhost:8086` 提供 Web 界面。首次启动表单会要求填写组织（organization）名称和第一个存储桶（bucket）名称。存储桶就是数据点的存放位置。
2. 在 InfluxDB 界面的 API Tokens 下创建一个对该存储桶具有写入权限的令牌（token）。请立即复制它，因为 InfluxDB 只显示一次。
3. 在 Serial Studio 中，打开项目编辑器，在左侧树中选择 **数据导出（Data Export）** > **InfluxDB Sink**。
4. 填写 **Server URL（服务器 URL）**、**Organization（组织）** 和 **Bucket（存储桶）**，然后将令牌粘贴到 **API Token** 中。
5. 打开 **Enabled（启用）** 开关，然后连接你的设备。接收器只在设备连接期间写入。
6. 表单上方的标题栏会显示 **Writing to InfluxDB**，其计数行显示 `<n> written, ...`，且 `<n>` 不断增长。在 InfluxDB Data Explorer 中查找名为 `serial_studio` 的 measurement（测量表）。

## 功能可用性

InfluxDB 导出属于扩展功能，SerialAgent 按开源路线图逐步实现。在未包含该扩展模块的构建中，即使项目文件保存时打开了 **Enabled**，它也会保持关闭状态。

## 配置位置

**InfluxDB Sink** 位于项目编辑器左侧树的 **Data Export** 节点（扩展功能）下，与 **MQTT Publisher** 并列。

```
Project
├─ ...
├─ Data Export
│   ├─ MQTT Publisher
│   └─ InfluxDB Sink       <-- here
└─ ...
```

选中它会打开一个表单，包含 **Publishing** 部分（**Enabled**）和 **Server** 部分（其余字段）。表单上方的标题栏显示实时状态和计数器：

- 端点接受一次写入后显示绿色 LED 和 **Writing to InfluxDB**，否则显示红色 LED 和 **Not writing**。当最近一次写入失败时，失败信息会取代 **Not writing**。失败信息格式为 `Server answered HTTP <status>: <response body, first 1 KiB>` 或 `TLS verification failed: <reason>`。不会跟随重定向，因此请把 URL 指向最终的 `https` 地址。
- 右侧有一行计数器，显示 `<n> written, <n> dropped, <n> errors`。

## 表单字段

| 字段 | 作用 |
|------|------|
| **Enabled** | 总开关。设备连接期间写入数据。扩展功能未启用时保持关闭。 |
| **Server URL** | InfluxDB 服务器的基础 URL，例如 `http://localhost:8086`。写入路径由接收器自行拼接。 |
| **Organization** | 存储桶所属组织的名称，以 InfluxDB 中显示的为准。 |
| **Bucket** | 目标存储桶。它必须已存在；Serial Studio 不会代为创建。 |
| **Measurement** | 数据点存放的测量表名称。默认为 `serial_studio`；除非多个项目共享一个存储桶，否则保持默认即可。名称为空或以 `#` 开头时会回退到默认值，首尾空白会被去除。 |
| **API Token** | 对该存储桶具有写入权限的 InfluxDB API 令牌。只写不读：粘贴令牌后输入框会清空，这是正常现象，占位提示为 `Stored; type a new token to replace it`。 |

`Server URL`、`Organization`、`Bucket` 和 `Measurement` 保存在项目文件中。令牌不会：Serial Studio 将其混淆处理后保存在这台电脑的设置中，以服务器的主机名和端口为键。把项目文件移到另一台机器只会带走端点信息而不会带走令牌；修改 URL 中的主机或端口也会导致找不到已存储的令牌，这两种情况下都需要重新输入令牌。

### URL 规则

Bearer 令牌绝不能通过明文连接发往远程主机，因此接收器只接受：

- 指向任意主机的 `https`。
- 仅指向 `127.0.0.1`、`localhost` 或 `::1` 的 `http`。

其他地址在字段提交时会被拒绝，标题栏会报告 `Refused an insecure InfluxDB URL: use https, or http only for a loopback host`。输入的值不会被保留。即使是放在自己办公桌上的局域网地址，使用明文 `http` 也会被拒绝，因此请为它加上 TLS（或放在反向代理之后）。

## 写入内容

每个样本变成一个数据点，以一行 InfluxDB 行协议（line protocol）写入：

```
serial_studio,source=0 Temperature=21.5,Humidity=43,Status="OK" 1757001600123456789
```

`Temperature`、`Humidity` 和 `Status` 是项目中的数据集标题。末尾的数字是以纳秒为单位的时间戳。

- 测量表名取自 **Measurement** 字段，`source` 是唯一的标签（tag）。它携带数字形式的数据源 id，因此一个项目中的多台设备在同一个测量表内也能彼此区分。
- **字段键（Field keys）** 是数据集标题。空标题或被两个数据集共用的标题会加上数据集唯一 id 作为后缀（`Temperature_7`），因此两个数据集绝不会合并到同一个字段键上互相覆盖。
- 字段类型：数值一律写为浮点数，绝不写为整数或布尔值；文本写为字符串。在接收器重新打开之前，数据集保持其首个样本的类型。某个点没有某字符串数据集的文本时，该数据集会从该点中省略。NaN 和无穷大无法写入，因此会被跳过并计入 `fieldsSkipped`。
- **时间戳** 是驱动采集时间转换后的墙上时钟纳秒值，以 `precision=ns` 发送。转换偏移量在接收器打开或端点变更时采样，因此采集中途系统时钟跳变会影响之后的数据点，直到下次重采偏移量。

数据点会累积成批次，并通过 POST 发送到 `<Server URL>/api/v2/write`，组织、存储桶和精度作为查询参数，令牌放在 `Authorization: Token …` 请求头中。每次排空一组数据块最多发送一次 POST；当批次达到 512 KiB 时也会立即发送。

同一时刻最多只有一个请求在途。如果上一个请求仍在发送时新批次已就绪，该批次会被丢弃并计数。接收器宁可丢弃也不等待：为了数据库而卡住采集，比曲线上出现一个缺口更糟糕。挂起的请求会在 30 秒后被放弃，以免一直占住发送槽位。

## 统计信息

标题栏计数器和 API 数值按一秒周期拉取，而不是逐点推送：

| 计数器（API 键） | 含义 |
|------------------|------|
| **written**（`pointsWritten`） | 服务器接受的数据点数。 |
| **dropped**（`pointsDropped`） | 从未到达存储桶的数据点：上一个请求仍在途时渲染出的批次、被服务器拒绝的写入中的数据点，以及接收器关闭时仍在队列中的数据点。 |
| **errors**（`httpErrors`） | HTTP 失败次数。最近一次失败信息（响应正文截断到 1 KiB）显示在标题栏中。 |
| `fieldsSkipped`（仅 API） | 因值为 NaN 或无穷大而从一个点中省略的字段数。不显示在标题栏中。 |

## API 命令

有三条 [API](API-Reference.md) 命令控制该接收器，使用前需要开启 API 服务器（默认关闭，端口 7777）。

- `influx.setConfig` 用 `url`、`org`、`bucket`、`measurement` 和 `token` 部分更新端点配置。每个字段都是可选的，因此一次调用只修改点名的字段。令牌会写入与表单字段相同的按机器存储位置；没有任何命令能把它读回来。类型错误的字段或不安全的 URL 会被整体拒绝，而不是强制转换。
- `influx.setEnabled` 接收 `enabled`（布尔值）来开关接收器。如果扩展模块在当前构建中不可用，则报告 `enabled=false`。
- `influx.getStatus` 返回启用与打开状态快照、端点各字段、是否已存储令牌、四个计数器（`pointsWritten`、`pointsDropped`、`fieldsSkipped`、`httpErrors`）以及最近一次写入错误。

## 常见问题

- URL 被拒绝。`http` 只对回环主机开放。请使用 `https`，或通过 SSH 隧道转到回环地址。
- **Enabled 无法保持开启。** 该功能属于扩展功能；如果当前构建尚未包含该扩展模块，开关会保持关闭，标题栏显示 **Not writing**，计数器不变。
- 某个字段缺失或带有 `_<id>` 后缀。空标题或与其他数据集重复的标题会带上 `_<id>` 后缀写入（如 `Temperature_7`）。否则就是数值为 NaN 或无穷大，已计入 `fieldsSkipped`。
- 数据点以 HTTP 422 失败。存储桶中该字段已存在且类型不同，因此这些数据点计入 `dropped` 和 `errors`。
- **`dropped` 持续增长而 `errors` 不变。** 服务器比采集速度慢。请降低采样率、检查网络路径或换用更快的服务器。
- 移动项目或修改 URL 后不再写入数据。令牌按机器保存，并以主机和端口为键。请重新输入令牌。

## 另请参阅

- [MQTT 发布器](MQTT-Publisher.md)：另一种实时外发接收器，文中还提供了通过 Telegraf 接入 InfluxDB 的行协议模板。
- [CSV 导出与回放](CSV-Export-Playback.md)、[MDF4 导出与回放](MDF4.md)、[历史记录](Historian.md)：本地记录接收器。
- [API 参考](API-Reference.md)：`influx.*` 命令。
- [故障排除](Troubleshooting.md)：常见连接与数据问题。
