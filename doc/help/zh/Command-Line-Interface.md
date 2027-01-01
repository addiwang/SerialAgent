# 命令行界面

你的 Arduino 接在 `COM3` 上，想用一条命令把仪表盘跑起来。打开终端，运行可执行文件（使用完整路径，或者当它已加入你的 `PATH` 时直接输入 `serial-studio`），并传入数据源：

```bash
serial-studio --uart COM3 --baud 115200 --quick-plot
serial-studio -p MyProject.ssproj --uart /dev/ttyUSB0
serial-studio --headless --api-server -p plant.ssproj --exit-after 60
```

第一行把 `Serial.println` 打印的内容画成曲线。第二行打开一个项目，并把它的设备指向指定串口（替换项目中原有的串口）。第三行在没有窗口的情况下运行并开启 [API 服务器](API-Reference.md)（它允许其他程序通过 TCP 读取和控制正在运行的应用），然后在一分钟后退出。要查看你的构建支持哪些选项，传入 `--help` 即可。

`--quick-plot` 期望每行是逗号分隔的数字，例如 `Serial.println("12,3.5,7")`。`--baud` 默认是 9600，必须与程序中 `Serial.begin()` 的值一致。首次运行你只需要用到下文“设备”一节的选项，再加上 `-p` 或 `-q`。

标注 **（扩展功能）** 的小节属于扩展功能，SerialAgent 按开源路线图逐步实现；未包含对应模块的源码构建会把这些选项当作未知参数拒绝。其余章节中的选项均可直接使用。

## 常规选项

命令行选项只对当前这次运行生效，不会写入已保存的设置。有两个例外：`--api-token` 会把 API 令牌存储在这台机器上，`--reset` 会删除已保存的设置。

| 选项 | 参数 | 说明 |
|------|------|------|
| `-v`、`--version` | | 打印应用版本并退出。 |
| `-r`、`--reset` | | 清除已保存的应用设置并退出。项目文件不受影响，授权配置也会保留。 |
| `-f`、`--fullscreen` | | 以全屏模式启动仪表盘。 |
| `--headless` | | 无窗口运行，适用于服务器和 CI。 |
| `--dump-api-schema` | `file` | 将 API 命令注册表（每个命令的名称、描述、参数模式）写入 JSON 文件并退出。供 SDK 生成器作为输入。 |
| `-p`、`--project` | `file` | 加载指定的项目文件。把项目文件作为第一个位置参数传入效果相同。 |
| `--profile` | `name` | 在指定名称的[工作区配置](Project-Editor.md)中打开项目，而不是询问显示哪一个。 |
| `--define` | `KEY=VALUE` | 向项目的脚本传递一个命名的文本值（可重复使用）。见下文“启动定义”一节。 |
| `-q`、`--quick-plot` | | 快速绘图模式：无需项目文件，使用自动检测的行格式绘制逗号分隔的数值。 |
| `-t`、`--fps` | `Hz` | 设置可视化刷新率（Hz）。取值会被限制在 1-240。 |
| `-n`、`--points` | `count` | 设置每张曲线图的数据点数量。 |
| `--exit-after` | `seconds` | 在给定秒数后优雅退出（CI 运行、PGO 训练）。上限为 86400（24 小时）。非数字或非正数值会被忽略，应用继续运行。 |
| `--simd` | `level` | 将向量计算内核固定为 `auto`、`scalar`、`sse4`、`avx2` 或 `neon`。未知或不支持的级别会回退到 `auto` 并在应用日志中说明。见[数据热路径](Data-Hotpath.md)中的 SIMD 指令集说明。 |

### 启动定义（Launch defines）

`--define KEY=VALUE` 可以在不修改项目文件的情况下把值交给项目的脚本。它适合传递单次运行特有的信息，例如测试台上是哪台机组，启动器可以这样传入：

```
serial-studio --project cell.ssproj --define engine=2 --define "note=two words"
```

- 键（key）长度为 1 到 64 个字符，只能取自 `A-Z a-z 0-9 _ . -`。
- 值（value）是第一个 `=` 之后的所有内容，按字面理解。可以为空，可以包含 `=`，最长 256 个字符。
- 同一个键给出两次时，以最后一个值为准。
- 没有 `=` 的定义、非法的键或过长的值会终止启动：Serial Studio 向标准错误打印一行信息并以非零退出码退出。

定义只存在于内存中，随进程运行而存在。它们不会保存到项目文件或你的设置里，因此下次启动只能看到其自身命令行给出的定义。

脚本通过 `system.getDefine` 读取数值。返回结果始终是文本：

```javascript
var r = system.getDefine("engine");
var engine = r.ok && r.result.defined ? parseInt(r.result.value, 10) : -1;
```

要一次获取所有定义，调用 `system.listDefines`。这两条命令也对 API 客户端开放，因此不要把密码或令牌作为定义传入。见 [API 参考](API-Reference.md)中的系统命令部分。

## API 服务器

API 服务器默认关闭。传入 `--api-server` 可在启动时打开它；gRPC 服务器（端口 8888）会随之一起启动（见 [API 参考](API-Reference.md)和 [gRPC 服务器](gRPC-Server.md)）。除非你同时传入 `--api-external`，否则它只接受来自本机的连接。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--api-server` | | 启动时启用 API 服务器（除非给出 `--api-port`，否则端口为 7777）。 |
| `--api-port` | `port` | 在该端口监听，代替 7777。超出 1-65535 的值会记录一条警告并保留 7777。 |
| `--api-external` | | 允许来自其他主机的连接，即“允许外部 API 连接”确认框的非交互式形式。客户端仍需提供令牌，且传输不加密：请在可信网络上或通过隧道使用。 |
| `--api-token` | `hex` | 设置外部客户端必须出示的令牌（至少 32 个十六进制字符）。令牌存储在本机，运行结束后仍然保留。该值对机器上所有进程可见；优先使用 `--api-token-file` 或环境变量 `SS_API_TOKEN`。 |
| `--api-token-file` | `path` | 从文件读取令牌。优先级为：文件高于 `SS_API_TOKEN`，`SS_API_TOKEN` 高于 `--api-token`。 |

## 设备

这些选项在启动时选定设备并立即连接，因此需要把它们与 `-p` 或 `-q` 搭配使用。每次运行只选一种总线（涵盖本页所有总线小节）。以下总线属于扩展功能：Modbus、CAN Bus、OPC UA、西门子 S7、EtherNet/IP 和 IEC 60870-5-104（见下文对应小节）。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--uart` | `port` | 串口（如 `/dev/ttyUSB0`、`COM3`）。 |
| `--baud` | `rate` | 串口波特率（默认 9600）。 |
| `--tcp` | `host:port` | 连接 TCP 服务器（如 `192.168.1.100:8080`）。 |
| `--udp` | `port` | 监听本地 UDP 端口（如 `8080`）。 |
| `--udp-remote` | `host:port` | 发送到指定的 UDP 远程目标（如 `192.168.1.100:8080`）。 |
| `--udp-multicast` | | 为 UDP 启用组播模式。 |
| `--ws` | `url` | 连接 WebSocket 端点（如 `ws://192.168.1.100:8080/feed`）。 |
| `--http` | `url` | 轮询 HTTP 端点（如 `https://api.example.com/telemetry`）。 |
| `--http-method` | `verb` | HTTP 方法（默认 `GET`）。 |
| `--http-interval` | `ms` | HTTP 轮询间隔（ms）；`0` 表示仅在写入时发送（默认 1000）。 |
| `--http-header` | `name: value` | 添加 HTTP 请求头（可重复使用）。 |
| `--insecure-tls` | | 接受 `wss://` 和 `https://` 端点上不受信任的证书。 |

## 采集流水线基准测试

```bash
serial-studio --benchmark-hotpath --min-fps 256000 --benchmark-output report.txt
```

| 选项 | 参数 | 说明 |
|------|------|------|
| `--benchmark-hotpath` | | 运行进程内帧提取吞吐量基准测试并退出。 |
| `--min-fps` | `fps` | 基准测试必须维持的最低帧率（默认 256000）。 |
| `--benchmark-frames` | `count` | 要推入基准测试的帧数（默认 1000000）。 |
| `--benchmark-seconds` | `seconds` | 基准测试必须维持的墙上时钟秒数（默认 10）。 |
| `--benchmark-output` | `file` | 基准测试报告写入的文件（默认：只输出到标准输出，不写文件）。 |
| `--benchmark-channels` | `count` | 合成基准测试项目中的数值通道数（默认 8，最大 4096）。 |

- 传入 `--min-fps`、`--benchmark-frames`、`--benchmark-seconds` 或 `--benchmark-channels` 中的任意一个也会启动基准测试。单独传 `--benchmark-hotpath` 时使用表中的默认值。
- 吞吐量目标按 8 通道校准。在其他通道宽度下，目标值仅供参考地打印出来，不会导致本次运行判定失败。
- 运行未达标时进程以非零退出码退出，因此 CI 可以据此设置门禁。
- 非数字或超出范围的值会回退到默认值且不报错。`--benchmark-channels` 超过 4096 时会被截断为 4096。

基准测试使用合成项目，因此不需要真实设备。在**关于（About）> 基准测试（Benchmark）**下还有一个带分阶段结果表格的交互式版本；见[基准测试对话框](Benchmark.md)。

## 操作员运行时与导出（扩展功能）

操作员模式是一种锁定会话，供那些只查看仪表盘而不编辑它的人员使用。完整说明见[操作员部署](Operator-Deployments.md)。

`--csv-export`、`--mdf-export`、`--session-export`、`--session-db`、`--session-storage` 和 `--console-export` 无论是否搭配 `--runtime` 都可使用。另外五个选项只影响 `--runtime`：`--actions-panel`、`--file-transmission`、`--taskbar-mode`、`--taskbar-buttons` 和 `--no-taskbar-search`。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--no-toolbar` | | 启动时隐藏主窗口工具栏。 |
| `--runtime` | | 操作员运行时模式：隐藏工具栏、自动连接、操作员断开时退出。设备意外掉线时显示重新配置对话框而不是退出。 |
| `--kiosk` | | 信息亭（kiosk）显示模式，仅与 `--runtime` 一起使用。主窗口无边框铺满其所在屏幕，保存在其他屏幕上的每个外部仪表盘窗口或控件窗口也同样如此（位于主窗口屏幕上的一个窗口保持浮动窗口）。在 macOS 上，当 Serial Studio 是最前台的 App 时，程序坞（Dock）和菜单栏被隐藏，且应用切换、强制退出、隐藏、Apple 菜单和注销被禁用。断开连接仍会退出应用，因此请把它与自身已锁定的启动器搭配使用。在 Windows 和 Linux 上仅应用无边框窗口。取代 `--fullscreen`。 |
| `--kiosk-screen` | `name` | 仅与 `--kiosk` 一起使用。将信息亭限制在指定名称的屏幕内：主窗口铺满该屏幕，另一块屏幕上不出现任何 Serial Studio 内容。不带 `--kiosk-control` 时，项目中保存的外部仪表盘窗口停靠在主窗口内；带上它时，这些窗口保持独立窗口，各自铺满一块屏幕（见下文“信息亭控制通道”）。控件窗口浮动在该屏幕内。未知屏幕名会带一条警告回退到主屏幕。当两台屏幕报告相同名称时，使用系统顺序中的第一台。 |
| `--kiosk-reserve-left` | `pixels` | 仅与 `--kiosk` 一起使用。在最左侧屏幕的左边缘留出指定像素数，供启动器自身的停靠栏使用。其他屏幕上的信息亭窗口使用整块屏幕。默认 0；上限为屏幕宽度的一半。 |
| `--kiosk-control` | `server-name` | 仅与 `--kiosk` 一起使用。连接到该名称的本地服务器，以便启动器可以置顶、移动和关闭信息亭。见下文“信息亭控制通道”。 |
| `--deployment` | `file` | 在密封运行时会话中打开部署包（`.ssdeploy`）。把 `.ssdeploy` 文件作为第一个位置参数传入效果相同。部署包中的运行时选项会取代 `--fullscreen`、`--no-toolbar`、四个导出开关、`--session-db`、`--session-storage`、`--actions-panel`、`--file-transmission`、`--taskbar-*` 各开关、`--no-taskbar-search` 和 `--theme`，这些选项会被忽略并给出警告；总线选项（`--uart`、`--tcp` 等）和 `--api-*` 仍然生效。不能与 `--headless` 组合。见[操作员部署](Operator-Deployments.md)。 |
| `--shortcut-path` | `path` | 启动该进程的快捷方式路径。由 Serial Studio 创建的启动器自动设置；极少需要手动传入。 |
| `--csv-export` | | 启动时启用 CSV 导出。 |
| `--mdf-export` | | 启动时启用 MDF4 导出。 |
| `--session-export` | | 启动时启用历史记录（Historian）录制。 |
| `--session-db` | `file` | 把本次运行记录到指定的历史记录数据库，而不是[项目自身的文件](Historian.md)，并启用历史记录录制。缺失的文件夹会自动创建，已存在的数据库会新增一个会话。如果文件不可写或不是历史记录数据库，Serial Studio 会向标准错误打印一行信息并以非零退出码退出。 |
| `--session-storage` | `list` | 为本次运行设置历史记录的[紧凑存储](Historian.md)布局，替换项目中的两个选项：`plain` 将两者都关闭；`fold`、`float32` 或 `fold,float32` 打开其中点名的选项。它本身不会启用录制；需与 `--session-export` 或 `--session-db` 组合使用。传入任何其他值时，Serial Studio 会向标准错误打印一行信息并以非零退出码退出。 |
| `--console-export` | | 启动时启用控制台日志导出。 |
| `--actions-panel` | | 在操作员运行时模式下显示动作面板。 |
| `--file-transmission` | | 允许在操作员运行时模式下使用文件传输对话框。 |
| `--taskbar-mode` | `mode` | 操作员任务栏可见性：`shown`、`autohide` 或 `hidden`。 |
| `--taskbar-buttons` | `ids` | 操作员模式下的任务栏固定按钮 ID，逗号分隔：`settings`、`console`、`notifications`、`clock`、`stopwatch`、`pause`、`file_transmission`、`ai_assistant`。 |
| `--no-taskbar-search` | | 在操作员运行时模式下隐藏任务栏搜索框。 |
| `--theme` | `name` | 按名称覆盖应用主题：`Breeze`（也接受旧名称 `Default`）、`Fluent Dark`、`Fluent Light`、`Millennium Light`、`Millennium Dark`、`Starliner`、`California Light` 或 `California Dark`。未知名称会在日志中记录一条包含可选主题的警告，并保持主题不变。 |

### 信息亭控制通道

`--kiosk-control <server-name>` 供在一台机器上管理多个全屏程序的启动器使用。启动器运行一个本地服务器（`QLocalServer`，在 macOS 和 Linux 上是 Unix 域套接字，在 Windows 上是命名管道），Serial Studio 在主窗口显示后连接到它。如果服务器不存在或断开，Serial Studio 会继续运行并每 2 秒重试一次。

双向都传输 UTF-8 文本，每行一个 JSON 对象。未知的键和未知的命令会被忽略，但单行超过 64 KiB 会关闭连接。

每次连接后 Serial Studio 发送一条问候消息，随后是一条状态事件。主窗口切换屏幕或应用变为活动/非活动状态时，也会发出一条状态事件：

```json
{"hello": 1, "id": "dashboard", "title": "Serial Studio", "pid": 1234, "screen": "DELL U2723QE", "can": ["raise", "screen", "close"]}
{"event": "state", "screen": "DELL U2723QE", "active": true}
```

`hello` 是协议版本，`title` 是窗口显示的名称（其当前工作区，否则为窗口标题），`screen` 是主窗口所在屏幕的名称。状态事件也携带 `title`，并且在窗口切换工作区时会发送一次，因此启动器可以用它来标注窗口。

启动器可以发送三条命令：

| 命令 | 效果 |
|------|------|
| `{"cmd": "raise"}` | 让 Serial Studio 成为活动应用并把主窗口带到最前。在 macOS 14 及更高版本上，启动器必须先向 Serial Studio 进程让渡激活权限。 |
| `{"cmd": "screen", "name": "LG HDR 4K", "reserve_left": 64}` | 将信息亭移到指定名称的屏幕，就像 `--kiosk-screen` 所做的定位一样。`reserve_left` 替换 `--kiosk-reserve-left` 的值；省略则保持当前值。信息亭在本次运行剩余时间里都限定在一块屏幕内。未知名称不做任何操作；已知名称会以一条状态事件回应。 |
| `{"cmd": "close"}` | 退出，等同于运行时模式下操作员断开连接。录制和导出会先完成收尾写入。 |

每个外部仪表盘窗口会向同一个服务器打开它自己的连接，并以 `dashboard-1`、`dashboard-2` 等作为问候 id，附带窗口标题。编号取自窗口标题中的数字并保存在项目中。在该连接上，`raise`、`screen` 和 `close` 只作用于那个窗口，其状态事件报告它自己的屏幕以及是否持有焦点。关闭窗口会断开该连接。如果你的启动器为每个 `id` 保留一个条目，它就能自动列出所有仪表盘窗口。

预留宽度对进程的所有信息亭窗口是同一个值，只应用于最左侧屏幕。在每条 `screen` 命令中都带上启动器侧栏的宽度，包括发往另一块屏幕的窗口。

用 `--kiosk-screen` 启动或被 `screen` 命令移动过的运行，不会改变普通 `--kiosk` 运行打开时的窗口位置。

## 许可证管理（商业授权构建扩展选项）

<!-- doc-verify off -->
这两个激活相关选项都不需要先激活许可证即可运行。
<!-- doc-verify on -->

| 选项 | 参数 | 说明 |
|------|------|------|
| `--activate` | `key` | 激活许可证密钥并退出。激活失败时以非零退出码退出。 |
| `--deactivate` | | 停用当前许可证实例并退出。 |
| `--selftest-offline-license` | | 诊断用：运行离线证书验证器的自检测试向量并退出。 |
| `--validate-guards` | | 诊断用：验证当前二进制文件中所有内嵌许可证守卫（license guard）均通过并退出。 |

## 会话验证（扩展功能）

这些选项用于检查已保存的[历史记录](Historian.md)会话是否仍能产生相同的数据。它们都会打印 JSON 判定结果，因此部署流程可以在没有 GUI 的情况下根据结果设置门禁，并且可以搭配 `--headless` 离屏运行。同样的功能也可通过 API 的 `sessions.verify` 和 `sessions.regress` 使用。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--verify-session` | `file` | 在子进程中重新回放归档的历史记录数据库并检查是否重现相同数据；打印 JSON 判定结果并退出。 |
| `--verify-session-id` | `id` | `--verify-session` 归档内的会话 id（默认：最近完成的会话）。 |
| `--verify-keep-regen` | | 保留临时重新生成的数据库以供检查。 |
| `--regress-session` | `file` | 将归档会话与 `--regress-project` 对比并打印 JSON 漂移报告。 |
| `--regress-session-id` | `id` | `--regress-session` 归档内的会话 id（默认：最近完成的会话）。 |
| `--regress-project` | `file` | 供 `--regress-session` 对比的候选项目文件。 |
| `--regress-keep-regen` | | 保留两份临时重新生成的数据库以供检查。 |

## Modbus（扩展功能）

驱动说明见 [Modbus](Drivers-Modbus.md)。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--modbus-rtu` | `port` | 连接 Modbus RTU 设备。 |
| `--modbus-tcp` | `host[:port]` | 连接 Modbus TCP 服务器。端口默认 502（标准 Modbus 端口）；无效端口会记录一条警告并使用 502。设置面板中的 Modbus 驱动默认端口则是 5020。 |
| `--modbus-slave` | `address` | 从站地址（1-247，默认 1）。 |
| `--modbus-poll` | `interval` | 轮询间隔，单位 ms（50-60000，默认 100）。 |
| `--modbus-baud` | `rate` | RTU 波特率（默认 9600）。 |
| `--modbus-parity` | `type` | RTU 校验位：`none`、`even`、`odd`、`space`、`mark`（默认 `none`）。 |
| `--modbus-databits` | `bits` | RTU 数据位：`5`、`6`、`7`、`8`（默认 8）。 |
| `--modbus-stopbits` | `bits` | RTU 停止位：`1`、`1.5`、`2`（默认 1）。 |
| `--modbus-register` | `spec` | 添加寄存器组 `type:start:count[:slave]`；type 为 `holding`、`input`、`coils` 或 `discrete`；start 0-65535，count 1-125；可选的 slave（1-247）从同一总线上的另一台设备读取该块（可重复使用）。 |

## CAN Bus（扩展功能）

驱动说明见 [CAN Bus](Drivers-CAN-Bus.md)。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--canbus` | `plugin:interface` | 连接 CAN 总线（如 `socketcan:can0`、`peakcan:pcan0`）。 |
| `--canbus-bitrate` | `rate` | CAN 总线比特率，单位 bps（默认 500000）。 |
| `--canbus-fd` | | 启用 CAN-FD 模式。 |

## OPC UA（扩展功能）

驱动说明见 [OPC UA](Drivers-OPC-UA.md)。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--opcua` | `url` | 连接 OPC UA 服务器（如 `opc.tcp://192.168.1.10:4840`）。 |
| `--opcua-user` | `name` | 用户名；启用用户名/密码认证。 |
| `--opcua-pass` | `password` | 密码。 |
| `--opcua-interval` | `ms` | 发布间隔，单位 ms（10-60000，默认 100）。 |
| `--opcua-tag` | `spec` | 订阅一个标签，`nodeId[:type[:name]]`（type 默认 `f64`；可重复使用）。 |

## 西门子 S7（扩展功能）

驱动说明见 [西门子 S7](Drivers-S7.md)。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--s7` | `host` | 连接西门子 S7 控制器（如 `192.168.0.1`）。 |
| `--s7-rack` | `rack` | 机架号（0-7，默认 0）。 |
| `--s7-slot` | `slot` | 插槽号（0-31，默认 1）。 |
| `--s7-interval` | `ms` | 轮询间隔，单位 ms（50-60000，默认 200）。 |
| `--s7-variable` | `spec` | 轮询一个变量，`address[:name]`（如 `DB5.DBD20:REAL`；可重复使用）。 |

## EtherNet/IP（扩展功能）

驱动说明见 [EtherNet/IP](Drivers-EtherNet-IP.md)。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--ethernetip` | `host` | 连接 EtherNet/IP 网关（如 `192.168.0.10`）。 |
| `--ethernetip-path` | `path` | CIP 路由路径（默认 `1,0`）。 |
| `--ethernetip-plc` | `family` | 控制器系列（默认 `controllogix`）。 |
| `--ethernetip-interval` | `ms` | 轮询间隔，单位 ms（50-60000，默认 250）。 |
| `--ethernetip-tag` | `spec` | 轮询一个标签，`tag[:type[:element]]`（type 默认 `f32`；可重复使用）。 |

## IEC 60870-5-104（扩展功能）

驱动说明见 [IEC 60870-5-104](Drivers-IEC-104.md)。

| 选项 | 参数 | 说明 |
|------|------|------|
| `--iec104` | `host` | 连接 IEC 60870-5-104 站（如 `192.168.0.20`）。 |
| `--iec104-port` | `port` | TCP 端口（默认 2404）。 |
| `--iec104-ca` | `address` | ASDU 公共地址（0-65535，默认 1）。 |
| `--iec104-k` | `frames` | 发送窗口 k（默认 12）。 |
| `--iec104-w` | `frames` | 确认窗口 w（默认 8）。 |
| `--iec104-t1` | `ms` | 发送/确认超时，单位 ms（默认 15000）。 |
| `--iec104-t2` | `ms` | 确认超时，单位 ms（默认 10000）。 |
| `--iec104-t3` | `ms` | 空闲测试超时，单位 ms（默认 20000）。 |
