# 问题中心

你点击 **Connect**，字节在控制台里不断滚动，但仪表盘一片空白。问题中心（Problem Center）会指出原因。它是一份持续更新的当前会话问题清单：导致控件空白的项目配置错误、破坏或丢弃帧的链路状况、使解析停止的脚本错误，以及加载失败的扩展包。问题中心在所有构建中均内置可用；少数音频和 MQTT 代理诊断属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

## 概述

每条发现都来自一个检查器（每个检查器都有类似 `link.statistics` 的 id），并说明状况、具体原因以及需要修改什么。大多数发现带有 **Go To**（前往）按钮，点击可在项目编辑器中打开相关的数据集、分组、动作或数据源。每运行一次检查器，其此前的发现都会被整体替换，因此已经修复的状况会自动从列表中消失。

按 **Ctrl+K**（macOS 上为 **Cmd+K**）打开[命令面板](Command-Palette.md)，输入 `Problem Center`，然后按回车。下面两个条目在主窗口、仪表盘和项目编辑器中都能使用：

| 面板条目 | 作用 |
|---------------|--------|
| **Problem Center**（问题中心） | 打开窗口，显示当前仍然存在的问题。 |
| **Connection Diagnostics**（连接诊断） | 运行当前构建支持的所有连接检查，然后打开同一个窗口显示结果。 |

当某次运行发现了新问题时，会弹出 **Problems detected**（检测到问题）通知，说明发现了多少个问题。当 SerialAgent 正在跳过部分传入数据时，仪表盘任务栏会显示一个红点，并由 `parse-thinning` 发现解释原因。

### 一个例子

一帧（frame）是来自设备的一条消息，例如 `1,2,3` 加一个换行符。Arduino 执行 `Serial.println("1,2,3")`，但项目等待的帧结束分隔符是 `;`。字节不断到达，却没有一帧能完整拼成，三秒后列表会显示：

- **严重程度（Severity）**：Error（错误），来自检查器 `link.statistics`。
- **标题（Title）**：Data is arriving but no frames are extracted.（数据正在到达，但未提取出任何帧。）
- **原因（Cause）**：链路在过去几秒内接收了若干字节，但没有完成任何一帧。
- **处理建议（Remedy）**：检查帧检测模式以及数据源的起始/结束分隔符；它们必须与设备实际发送的内容匹配。

**Go To** 会在项目编辑器中打开该数据源。修正分隔符后，下一次检查时这一行就会消失。你不需要手动关闭这一行，因为下一次检查会将它移除。

## 窗口界面

标题栏统计当前存在的问题数量（按错误、警告和通知分类），过滤器可将列表缩小到单一严重程度。通知（notice）在其所在行显示为 **Information**（信息）。三个按钮作用于整个列表：

| 按钮 | 作用 |
|--------|--------|
| **Run Diagnostics**（运行诊断） | 对所有支持的总线启动一次连接诊断运行。按钮文字变为 **Running Diagnostics...**，在探测完成前保持禁用。 |
| **Refresh**（刷新） | 立即重新运行所有检查器，无论它们平时由什么触发，包括按需运行的连接检查。 |
| **Clear**（清除） | 清除所有现存发现，不重新运行任何检查。仍然存在的状况会在其下一次触发时重新出现。 |

每一行显示严重程度图标、标题、产生该发现的检查器、解释说明和处理建议。指向具体项目实体的发现会带有 **Go To** 按钮。首次运行后，底部显示 `Last checked at <time>`（上次检查时间）。

## 当仪表盘空白时如何看列表

1. 打开问题中心。来自 `link.statistics` 或 `script.parser` 的错误级发现会指出数据停在哪一环。控制台在滚动而仪表盘始终空白的场景，几乎总是分隔符不匹配。
   - `link.statistics` 报告 **Data is arriving but no frames are extracted**：分隔符与设备发送的内容不匹配。
   - 有帧无值的发现：帧解析器没有返回任何值。
   - `script.parser`：解析器因运行时间过长而被关闭。
2. 如果没有链路方面的发现，查看 `project.*` 错误：悬空的坐标轴或未设置帧位置的数据集会导致控件空白，且在其他地方没有任何提示。
3. 如果完全没有发现且控制台也没有数据，点击 **Run Diagnostics**，或从命令面板运行 **Connection Diagnostics**。串口权限失败或主机名无法解析会显示在这里，并给出可修复问题的命令或设置。
4. 修复原因后，点击 **Refresh**。已消除的状况会离开列表。

## 检查器及其触发时机

本页剩余部分是参考资料：在列表中看到代码时来查阅即可。一帧是来自设备的一条消息，例如 `12.5,40.1` 加一个换行符。解析器把它转换成一个数值列表，每个数据集读取列表中的一个位置，即它的帧索引（Frame Index，数据集在解析结果列表中的位置）。

| 触发时机 | 检查器 |
|---------|----------|
| 项目加载、编辑或保存 | `project.*`、`extension.catalog`、`alarms.sounds` |
| 连接期间每秒一次 | `link.statistics`、`script.*`、`alarms.sounds`、`project.licensing` |
| 点击 **Refresh**，或调用 API 命令 `problems.run` | 所有检查器，包括 `diagnostics.*` |
| 点击 **Run Diagnostics**，或连接尝试失败时 | 仅 `diagnostics.*` |

每个检查器每次运行最多列出 50 条发现；超出的部分会在最后一行以一条统计被隐藏条数的通知来提示。

### 项目检查器

| 检查器 | 报告内容 |
|---------|---------|
| `project.frame-index` | 错误：帧索引为零或负值的数据集，它永远无法读到数值。警告：同一数据源的两个数据集以相同的分组控件和相同的数据集控件读取相同的帧索引，从而完全重复显示同一值。为了用两种方式显示同一个值而读取它两次（例如在 Data Grid 和 Multi-Plot 中各显示一次）是受支持的，不会报告。 |
| `project.empty-group` | 警告：既没有数据集也没有输出控件的分组。 |
| `project.group-widget` | 警告：分组控件无法使用其数据集。加速度计（Accelerometer）或陀螺仪（Gyroscope）需要恰好三个标记为 X、Y 和 Z 的数据集；3D Plot 需要 X、Y 和 Z；GPS Map 需要纬度和经度；Data Grid、Multi-Plot 或 Bar Panel 至少需要一个已启用的数据集。控件按标签（tag）绑定数据集，而不是按顺序绑定。 |
| `project.reference` | 曲线 X 轴、瀑布图坐标轴、工作区卡片、动作或输出控件指向了已不存在的数据集或数据源。坐标轴、动作和输出报错误（Error）；卡片报警告（Warning）。 |
| `project.numeric-range` | 警告：最小值大于最大值的曲线、控件或 FFT 范围；超出数据集范围的 LED 阈值；或上下限颠倒的报警区间。 |
| `project.alias` | 警告：两个数据集共享同一个别名（alias），因此脚本和 API 按名称只能访问到其中一个。 |
| `project.licensing` | 警告：数据源依赖的驱动属于扩展功能，在当前会话中不可用，因此无法连接（扩展功能，SerialAgent 按开源路线图逐步实现）。它也会在每秒定时器上运行，因此可用性状态变化时无需编辑项目也会作出反应。 |
| `extension.catalog` | 警告：扩展目录（extension catalog）条目列出了没有 sha256 摘要的文件，导致安装时无法区分真实下载包和被替换过的包。 |

### 链路检查器

`link.statistics` 每秒采样一次帧读取器的计数器。标记为“持续”（sustained）的状况必须连续 3 次采样都成立才会报告。校验和与丢帧总数从链路建立的那一刻起累计，因此早期的一次异常突发会让其警告一直保留。

| 发现代码 | 严重程度 | 条件 |
|---------|----------|-----------|
| `bytes-without-frames` | Error | 有字节到达但未检测到帧（持续）。分隔符或帧检测模式与数据流不匹配。 |
| `frames-without-values` | Error | 检测到了帧，但解析器没有产生数值（持续）。当所有数据集都是计算数据集（computed）时不会触发，因为那种解析器只填充变量表（Variables Tables），按设计本就不返回数值。 |
| `short-frames` | Warning | 帧携带的数值少于项目为该数据源映射的最高帧索引（持续）。超出已接收数量的数据集保持上一次的数值，看起来像卡住不动。每个受影响的数据源一条发现；**Go To** 会打开第一个缺数据的数据集。 |
| `checksum-failures` | Warning | 至少观察到 20 个带校验和的帧，且其中 5% 或以上校验失败。 |
| `dropped-frames` | Warning | 帧队列溢出，帧被丢弃。请降低数据速率、简化帧解析器，或减少仪表盘上的控件数量。 |
| `stream-blocks-lost` | Warning | 音频源或任何运行在流式通道（stream lane）上的数据源在样本到达仪表盘或记录器之前丢弃了整块样本。每个受影响的数据源一条发现，从链路建立时起计数。请将数据表（data-table）调用移出该数据源的按块转换，简化转换逻辑，或降低块速率。 |
| `recorder-blocks-lost` | Warning | 文件记录器（CSV、MDF4 或会话记录器）跟不上速度、队列被填满并丢弃了成块样本，导致文件中出现缺口。每个记录器一条发现，从其文件打开时起计数，显示到文件关闭为止。请改用更快的磁盘记录、减少记录的数据集数量，或降低数据速率。会话文件也会保存丢失记录；见[丢失记录](Historian.md)。 |
| `parse-thinning` | Warning | 数据到达的速度超过脚本处理的速度，因此 SerialAgent 正在跳过部分传入数据以跟上进度。请简化帧解析器或降低数据速率。 |
| `buffer-overflow` | Warning | 在字节被读取之前接收缓冲区已满，导致字节被丢弃。请降低数据速率，或确认帧以配置的分隔符结尾。 |

### 脚本与扩展检查器

| 检查器 | 报告内容 |
|---------|---------|
| `script.parser` | 帧解析器在连续太多帧上超出其时间预算后，被看门狗关闭，在脚本修复并重新加载之前该数据源不产生任何数据（错误）；或者解析器持续报错（警告）。 |
| `script.transform` | 数据集数值转换正在产生错误（警告）。 |
| `script.filter` | 某个[数据集滤波器](Dataset-Filters.md)未能运行，因此其数据集显示未滤波的数值：当前版本不认识该滤波器，或其参数在实测采样率下无法工作（警告）。 |
| `script.control` | 项目的[控制回路](Control-Loop.md)因运行时错误停止，在你修复并重新连接之前不驱动任何输出（警告）。它保持打开状态的任何告警都需要确认（acknowledge）。 |
| `extension.widget` | 无法加载的控件扩展包。[控件扩展开发](Widget-Extension-Development.md)页面列出了每种原因。 |
| `alarms.sounds` | 无法使用的告警声音文件；项目定义了告警但声音告警被关闭；或者没有可用的音频输出设备（警告）。参见[声音告警](Aural-Alerts.md)。 |

## 连接诊断

连接诊断是问题中心的一部分。可通过 **Connection Diagnostics** 面板条目或 **Run Diagnostics** 按钮打开。它回答的是“这台机器到底能不能连上”，而不是“项目配置对不对”。这些检查只看不改：它们从不打开数据链路，也不更改任何设置。当修复方法是一条 shell 命令时，发现里会直接给出该命令，方便你复制。

检查分为两类：

| 类别 | 覆盖范围 | 耗时 |
|-------|--------|--------|
| 即时（Instant） | 串口是否存在与设备节点权限、蓝牙适配器电源与权限、音频后端与输入设备、主机和端口配置 | 在窗口打开前完成 |
| 探测（Probing） | 主机名解析，以及对配置的网络或 MQTT 端点做有界超时的 TCP 连接 | 在后台运行，每个端点域名解析限时 2 秒、连接限时 3 秒，整轮限时 15 秒 |

连接尝试失败时也会自动开始诊断运行：即时检查立即执行，探测检查每个总线每 30 秒最多运行一次，以免重试循环淹没代理服务器。连接成功会清除该总线的相关发现。

结果显示在问题中心中，对应的检查器为 `diagnostics.serial`、`diagnostics.bluetooth`、`diagnostics.network`、`diagnostics.broker`（扩展功能）和 `diagnostics.audio`（扩展功能）。MQTT 代理探测和音频检查属于扩展功能；其他发现内置可用。失败的检查在窗口中显示为 **Error**（错误）。

| 发现代码 | 严重程度 | 含义 |
|---------|----------|---------|
| `port-access-denied` | Error | 当前账户无法读写该串口。在 Linux 上，处理建议会给出所属用户组和要运行的 `usermod` 命令；如果原因不在用户组，则给出要添加的 udev 规则。 |
| `no-serial-ports` | Warning | 系统报告没有任何串口。处理建议会按平台指出适配器芯片需要安装的 USB 转串口驱动。 |
| `selected-port-missing` | Warning | 在设备设置中选中的串口已不再被系统报告。 |
| `ble-permission-denied` | Error | 系统拒绝向 SerialAgent 授予使用蓝牙的权限。 |
| `ble-adapter-off` | Error | 未找到处于开启状态的蓝牙适配器。 |
| `ble-unsupported` | Warning | 当前操作系统构建不提供低功耗蓝牙（BLE）支持。 |
| `host-not-configured` | Warning | 网络或 MQTT 数据源未填写主机名或地址。 |
| `port-not-configured` | Warning | 主机未填写端口号。 |
| `host-not-resolved` | Error | 主机名未能解析为地址。 |
| `connection-refused` | Error | 主机有响应但拒绝了该端口，说明该端口上没有服务在监听。 |
| `endpoint-timed-out` | Error | 主机未能在检查允许的时间内作出响应。 |
| `audio-permission-denied`（扩展功能） | Error | 系统拒绝向 SerialAgent 授予录制音频的权限。 |
| `audio-input-missing`（扩展功能） | Warning | 选定的音频输入设备已不再被后端报告。 |
| `audio-backend-failed`（扩展功能） | Error | 系统音频后端未能初始化。 |
| `no-audio-inputs`（扩展功能） | Warning | 音频后端报告没有任何采集设备。 |

## 通过 API 使用

同一份问题列表可以通过 API 服务器读取（默认关闭，端口 7777；请先启用）：`problems.list` 返回带代码的发现列表，`problems.run` 重新运行检查器，`problems.listCheckers` 列出每个检查器及其触发条件，而 `diagnostics.run` / `diagnostics.status` 用于发起一次连接检查并轮询其状态。详见 [API 参考](API-Reference.md)中的 Problems 和 Diagnostics 章节。

## 另请参阅

- [故障排除](Troubleshooting.md)：同样的问题，按症状分类组织。
- [项目编辑器](Project-Editor.md)：**Go To** 跳转到达的位置，也是修复项目类问题的地方。
- [通知](Notifications.md)：**Problems detected**（检测到问题）事件所发布的通知频道。
- [通信协议](Communication-Protocols.md)：帧检测与分隔符，这是引发 `bytes-without-frames` 发现的常见原因。
