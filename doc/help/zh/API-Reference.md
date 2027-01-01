# API 参考

你的 Arduino 通过 `Serial.println` 打印数值，Serial Studio 将其绘制成图表。API 服务器允许另一个程序（例如 Python 脚本）配置 Serial Studio、连接到设备、开始 CSV 日志记录并读取相同的数值。

“完整命令参考”是一张速查表，而不是教程。

## 目录

- 概述
- 快速上手
- 启用 API 服务器
- 安全注意事项
- 自动化用例
- 连接详情
- 协议规范
- 完整命令参考
- 使用示例
- 从帧解析器、变换和画布小组件中调用 API
- 客户端工具与库
- 最佳实践
- 故障排除
- 高级主题
- MCP 集成
- 其他资源

## 概述

### API 服务器

API 服务器是内置于 Serial Studio 中的 TCP 服务器。它默认关闭，除非修改端口，否则监听 7777 端口。你每发送一行 JSON 消息，每个命令就会返回一行 JSON 响应。开启服务器后（见下文“快速开始”），以下 shell 命令可向 Serial Studio 查询其连接状态：

```bash
echo '{"type":"command","id":"1","command":"io.getStatus"}' | nc localhost 7777
```

```json
{"type":"response","id":"1","success":true,"result":{"isConnected":false,"paused":false,"busType":0,"configurationOk":false}}
```

此处的回复已裁剪为仅保留前几个字段。`id` 可任选字符串；响应会原样回显该 `id`，这就是你将响应对应到请求的方式。如果设备正在传输数据流，帧也会作为额外的行到达同一套接字上，而这些行并非由任何命令请求（见下文“服务器推送消息”）。响应是带有 `"type":"response"` 的那一行。

> **标识符约定。** 大多数 API 命令通过 `sourceId`、`groupId`、`datasetId`、`index` 和 `uniqueId` 的某种组合来定位对象。它们看起来可以互换，但实际上不能。有关经验法则（按 `(groupId, datasetId)` 修改，按 `uniqueId` 读取，按 `index` 定位），请参阅 [数据集标识模型](Identity-Model.md)。

### 免费版与 Pro 版命令

API 服务器包含在每个版本中。免费驱动程序和功能的命令（UART、网络、低功耗蓝牙、CSV 导出与回放、控制台、仪表盘、项目、I/O 管理器）在所有版本中均可用。Pro 驱动程序的命令（Modbus、CAN Bus、MQTT、MDF4 导出与回放、音频、USB、HID、Process I/O）属于上游 Serial Studio 的商业扩展模块。在 GPL 构建中，它们不会注册并返回 `UNKNOWN_COMMAND`。免费部分中的少数命令（例如 `project.source.add`）在 GPL 构建中返回 `COMMERCIAL_REQUIRED`。在上游官方二进制版本中，每项商业功能都需要有效的许可证或首次启动时开始的 14 天试用；缺少这两者时，`io.connect` 将被拒绝并显示指明许可证原因的提示。SerialAgent 仅采用 GPLv3 许可并完全免费，其实现不包含商业许可门槛。

在目录中，绿色圆圈表示在所有构建中均可用的命令，蓝色圆圈表示上游商业构建专属的命令。SerialAgent 仅提供 GPLv3 版本且完全免费，扩展协议正在其开源路线图上逐步实装。

### 查找实时命令列表

下文的命令章节按领域逐一介绍 API，但正在运行的服务器才是你所用构建实际支持命令的权威依据。以下任一方式均可列出其命令：

- **基于 TCP 的 JSON**：发送 `api.getCommands`（无参数）。它返回每个已注册命令的 `{name, description}`。
- **MCP**：通过 JSON-RPC 2.0 发送 `tools/list`（见 [MCP 客户端](../../examples/MCP%20Client/)），可获得相同的命令集合以及每个命令的输入架构（input schema）。
- **Python 客户端**：在 [examples/API Test/](../../examples/API%20Test/) 目录下运行 `python test_api.py list`。
- **AI 助手**：先调用 `meta.listCategories`，再调用 `meta.listCommands` 和 `meta.describeCommand`。
- **在应用中**： [宏](Macros.md)窗口列出实时命令目录及参数，并可在进程内运行命令和脚本，无需 API 服务器。

## 快速上手

### 快速开始

1. 启动 Serial Studio。服务器存在于正在运行的应用内，因此应用关闭时以下任何操作均无效。
2. 点击工具栏上的**首选项**，进入**常规**选项卡，找到 **API 与插件**，并打开**启用 API 服务器**。服务器会立即启动，且该设置会在重启后保留。
3. 发送一条命令。在 Linux 和 macOS 上，运行概述中提到的 `nc`（netcat）命令行。Serial Studio 会返回该处所示的 `"type":"response"` 行。
4. 没有 `nc`（例如在 Windows 上）？任何装有 Python 3 的系统都可以使用这个小型客户端，后面的示例会重复用到它：

```python
import json
import socket


class Api:
    def __init__(self, host="127.0.0.1", port=7777):
        self.sock = socket.create_connection((host, port))
        self.lines = self.sock.makefile("r", encoding="utf-8")
        self.next_id = 0

    def send(self, command, **params):
        self.next_id += 1
        msg = {"type": "command", "id": str(self.next_id), "command": command}
        if params:
            msg["params"] = params
        self.sock.sendall((json.dumps(msg) + "\n").encode())
        for line in self.lines:
            reply = json.loads(line)
            if reply.get("type") == "response" and reply.get("id") == msg["id"]:
                return reply
        raise ConnectionError("server closed the connection")


api = Api()
print(api.send("io.getStatus"))
```

它会以 Python 字典的形式打印与 `nc` 示例相同的响应。`send` 会跳过推送行，并返回 `id` 匹配的响应。

仓库中还有一个命令行客户端。从 GitHub 克隆或下载 [Serial-Studio](https://github.com/Serial-Studio/Serial-Studio)，在 `examples/API Test/` 目录中打开终端，并运行 `python test_api.py send io.getStatus`。它只需要 Python 3，不需要其他依赖，作用与上面的客户端相同。

## 启用 API 服务器

API 服务器设置位于“首选项”的**常规**选项卡下的 **API 与插件**中。更改会立即生效，并在重启后保留。

| 设置 | 作用 |
|---------|--------------|
| **启用 API 服务器** | 启动和停止服务器。默认关闭。8888 端口上的 [gRPC 服务器](gRPC-Server.md)随其一并启动和停止。关闭它还会同时关闭**允许外部 API 连接**。如果端口被占用，Serial Studio 会显示“Unable to start API TCP server”，开关会恢复为关闭状态；请另选一个 **API 服务器端口**。 |
| **API 服务器端口** | 监听端口，在此输入框中为 1024 到 65535（`--api-port` 接受 1 到 65535），默认 7777。服务器开启时此项可用。更改它会重新绑定服务器并断开现有连接。 |
| **允许外部 API 连接** | 在弹出是/否警告后接受来自其他计算机的连接（默认为否）。服务器开启时此项可用。更改它会重新绑定服务器并断开现有连接。 |
| **API 访问令牌** | 外部客户端必须发送的 64 字符令牌。见下文“外部连接的认证”。 |

从命令行启动时，`--api-server` 在启动时启用服务器，`--api-port <1-65535>` 设置端口，`--api-external` 允许外部连接。`--api-token <hex>`、`--api-token-file <path>` 或 `SS_API_TOKEN` 环境变量用于设置令牌（至少 32 个十六进制字符）。推荐使用文件或环境变量：其他进程可以读取你的命令行。请参阅 [命令行界面](Command-Line-Interface.md)。

### 验证连接

要检查是否有服务正在监听而不发送命令：

```bash
# Linux/macOS
nc -zv 127.0.0.1 7777
```

在 Windows 上，请使用快速开始中的 Python 客户端。如果你更改了端口，请在此处以及本页所有提到 7777 的地方使用该端口。

## 安全注意事项

### 谁可以连接

API 服务器仅接受本地连接（127.0.0.1 和 ::1），且不要求令牌。机器上的任何进程都可以控制 Serial Studio，包括上个月被你遗忘的脚本。不使用 API 服务器时请将其关闭。

**允许外部 API 连接**会将服务器开放到网络。此后，每个非回环客户端在执行任何命令之前都必须发送访问令牌（见下文“外部连接的认证”）。服务器没有 TLS，因此在不可信网络上请使用 VPN 或 SSH 隧道，切勿将端口暴露到互联网。本地客户端从不需要令牌。同一服务器和令牌也承载 [远程仪表盘](Remote-Dashboard.md)镜像：第二个 Serial Studio 实例可以作为本地仪表盘的只读查看器接入。

如果客户端向你的设备写入数据或更改脚本，Serial Studio 会在屏幕上显示是/否提示，客户端在你回答后重试。“同意提示”一节列出了哪些命令会触发询问。

### 外部连接的认证

访问令牌限制**仅适用于非回环客户端**，且**仅在启用外部连接时生效**。本地（回环）客户端从不需要令牌，因此在同一台机器上运行的脚本不受影响。

**在哪里找到令牌**

1. 打开**首选项 -> 常规 -> API 与插件**。
2. 启用**允许外部 API 连接**。
3. **API 访问令牌**字段会显示一个 64 字符的十六进制令牌。使用旁边的刷新按钮可签发新令牌。重新生成令牌会让已完成认证的会话保持连接；新连接必须使用新令牌。

令牌在首次启用外部连接时自动生成，并在重启后保留。

**客户端如何进行认证**

非回环客户端必须将认证握手作为其**第一行**发送，先于任何其他命令：

```json
{"type":"auth","token":"<your-token>"}
```

成功后服务器会回复，且该连接在其整个生命周期内保持已认证状态：

```json
{"type":"response","success":true,"result":{"authenticated":true}}
```

任何不是有效 `auth` 消息的行都会被计为一次失败尝试。前两次会收到 `EXECUTION_ERROR`（“Authentication required”）；第三次会收到“Authentication failed”并关闭连接。在握手成功之前，连接也不会收到任何帧、原始数据或连接事件广播；它们从成功回复之后的第一次广播开始发送。回环客户端完全跳过此步骤。

**示例（Python）**

```python
import json
import socket

TOKEN = "paste-your-token-here"

sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(("192.168.1.50", 7777))  # the machine running Serial Studio

# Authenticate first (required only for non-loopback connections).
sock.sendall((json.dumps({"type": "auth", "token": TOKEN}) + "\n").encode())
reader = sock.makefile("r", encoding="utf-8")
print(reader.readline())  # {"type":"response","success":true,...}

# Now send commands as usual.
status = {"type": "command", "id": "1", "command": "io.getStatus"}
sock.sendall((json.dumps(status) + "\n").encode())
print(reader.readline())
sock.close()
```

> **令牌存储。** 令牌以明文形式保存在 Serial Studio 的应用程序设置中，与其他首选项放在一起。请像对待密码一样对待它：任何持有它并能访问 7777 端口的人都能控制 Serial Studio。如果怀疑令牌泄露，请重新生成它，并在不需要时保持外部连接关闭。

### 同意提示

四个提示保护可能写入设备、运行代码、驱动界面或启动程序的操作。每个提示都需要屏幕前的人一次性点“是”。提示打开期间，命令会被拒绝并返回 `CONSENT_REQUIRED`，客户端在得到回答后重试。选择“否”会一直保持到 Serial Studio 重启，且绝不会被保存；对启动提示选择“否”还会在项目重新打开时失效。

| 提示 | 触发者 | 涵盖范围 | 记忆时长 |
|--------|-----------------|--------|------------|
| **允许 API 控制设备？** | 远程 API/MCP/gRPC 客户端 | `io.writeData`、`io.ble.writeCharacteristic`、`console.send`、原始模式字节，以及当调用更改操作的负载、目标或启用状态时使用的 `project.action.update` / `project.action.duplicate` | 每次会话 |
| **允许 API 客户端修改项目脚本？** | 远程 API/MCP/gRPC 客户端 | `controlScript.set`/`setCode`、`project.frameParser.setCode`、`project.source.setFrameParserCode`、`project.dataset.setTransformCode`、`project.transformLibrary.set`、`project.painter.setCode`、`extensions.install`、`extensions.addRepository`、每个加载项目的命令（`project.loadJson`、`project.open`、`project.template.apply`、`assistant.restore`、`sessions.regress`、`sessions.verify`、`sessions.replay`），以及当调用携带 `transformCode` / `painterCode` / `transmitFunction` 时的 `project.dataset.update` / `project.group.update` / `project.outputWidget.update` | 每次会话 |
| **允许 API 客户端驱动用户界面？** | 远程 API/MCP/gRPC 客户端 | `ui.automation.click` 和 `ui.automation.key`（像真人一样按下控件并在窗口中输入，因此可以做任何人能做的事：连接、保存、删除），以及将消息框弹到人面前的 `ui.window.showMessageBox`。只读的 `ui.automation.*` 命令无需提示 | 每次会话 |
| **允许此项目启动程序？** | 任何调用 `system.exec` 的脚本（包括项目自身的控制脚本），以及任何启动其程序的 Process I/O 数据源，无论程序由谁选择 | `system.exec` 以及 Process I/O 数据源的启动（Launch）模式启动 | 按项目文件记忆；无文件的项目仅在当前会话有效 |

项目脚本以应用程序的完整权限运行：通过 API 安装的脚本可以作为一方代码调用 `system.exec`，这就是安装脚本需要第二个提示的原因。该限制应用于整个分发调用链，因此转发到这些命令的 `project.batch` 操作或助手命令会受到与直接调用相同的检查。

少数命令会超出项目本身的范围，因此项目自身的脚本（帧解析器、变换、控制脚本和宏）调用它们时会被直接拒绝并返回错误，而不会弹出提示：添加或移除扩展仓库、安装或卸载扩展、激活、停用或更改许可证、开始试用，以及通过另存为对话框（`askPath`，或尚无文件的项目）或向非项目自身文件执行 `project.save`。不带 `filePath` 的 `project.save` 仍会保存已有文件的项目。其他所有操作仍对项目脚本开放，而远程客户端和助手仍受本节所述限制的约束。

加载项目会运行其中的脚本，因此每个加载项目的命令都会要求脚本更改提示，无论项目内容是什么。这包括历史记录（Historian）的 `sessions.regress`、`sessions.verify` 和 `sessions.replay`，它们会加载随录制一起保存的项目。在提示得到回答之前，候选项目的代码绝不会运行，无论是在应用内还是在 `sessions.regress` 和 `sessions.verify` 启动的辅助进程中。

通过 API，`assistant.restore` 只接受 Serial Studio 为当前打开的项目记录的检查点：某个变更操作返回的 `backupPath`，或来自 `assistant.listCheckpoints` 的路径。任何其他文件都会被拒绝并返回 `INVALID_PARAM`，且当前打开项目的文件保持不动。应用内的“备份恢复”对话框保持不变。

启动提示保护程序可能启动的所有途径，而不仅仅是 `system.exec`。Launch 模式下的 Process I/O 数据源在启动前都会请求该提示，无论启动来自“连接”按钮、`io.connect` 调用、重连还是项目加载，也无论程序是在项目编辑器中选择的、通过 `io.process.setExecutable` 选择的，还是通过通用数据源属性命令选择的。一旦项目获得了“是”，后续启动不再重复询问。获得“是”之后，之前被拒绝的连接会被重试一次。请参阅 [Process I/O 驱动](Drivers-Process-IO.md)。

当远程客户端更改项目的脚本或程序，或加载项目时，该项目已记忆的启动许可会在本次会话中第一次发生此类操作时清除，因此下次启动时会再次询问。一旦用户再次授予许可，同一会话中的后续远程更改不会清除该许可。

#### 按命令类别划分的同意要求

远程限制根据命令能做什么来决定，而不是根据名称。每个已注册命令都带有一个分类，未分类的命令会被拒绝提供给远程客户端。只要存在未分类的命令，构建中的测试就会失败，因此新命令不会因被遗忘而暴露给远程客户端。效果取决于参数的命令按所给参数的作用分类：`io.uart.setBaudRate` 从不询问，而 `project.dataset.update` 仅在调用携带 `transformCode` 时请求脚本更改提示。

| 类别 | 示例 | 远程客户端需要什么 |
|-------|----------|----------------------------|
| 读取操作，以及不改变任何运行中内容的设置 | `io.getStatus`、`dashboard.setFps`、`io.uart.setBaudRate` | 无需提示 |
| 安装脚本代码 | `project.frameParser.setCode`、`controlScript.set`、`project.dataset.setTransformCode`、`extensions.install`、`extensions.addRepository` | 脚本更改提示 |
| 加载项目 | `project.open`、`project.loadJson`、`project.template.apply`、`assistant.restore`、`sessions.regress`、`sessions.verify`、`sessions.replay` | 脚本更改提示 |
| 写入设备 | `io.writeData`、`console.send`、`io.ble.writeCharacteristic` | 设备控制提示 |
| 驱动用户界面 | `ui.automation.click`、`ui.automation.key`、`ui.window.showMessageBox` | 界面驱动提示；设备控制提示不涵盖此项，且各项许可从不合并 |
| 选择数据源启动的程序 | `io.process.setExecutable`、`io.process.setArguments`、`io.process.setWorkingDir`、`io.process.setMode`、切换到 Process 的 `io.setBusType`、带有程序键的 `project.source.setProperty` | 调用时无需提示；会话中首次此类更改会清除项目的启动许可，因此下次启动时会询问 |
| 启动程序 | 对 Launch 模式下 Process I/O 数据源调用 `io.connect` | 启动时显示启动提示 |
| 仅限控制脚本 | `system.exec`、`system.kill`、`system.runningProcesses` | 对所有远程客户端拒绝。项目自身的脚本可以调用它们，且 `system.exec` 会先请求启动提示 |
| 运行无副作用的代码 | 下文的试运行和编译检查 | 无需提示，因为它们没有副作用 |
| 运行其他命令 | `project.batch`、`assistant.project.bulkApply`、`assistant.script.apply`、`assistant.workspace.addTile` | 每个内部命令都像被直接调用一样接受检查 |

无界面（Headless）运行无法显示提示，因此远程触发的操作会被拒绝，并有一条警告指出覆盖方法：设置 `SERIAL_STUDIO_API_AUTO_CONSENT=1` 可为该进程授予全部四项许可（CI 中使用）。该授予仅在内存中有效，不会被保存。唯一无需覆盖即可获得启动授权的情况是在 `--headless` 运行的命令行上指定的项目：启动该进程的操作用户选择了它，因此它可以在本次运行中启动其程序。

### 试运行没有副作用

试运行或编译检查会对调用者提供的代码求值，因此它在惰性环境中运行，不需要同意提示。这包括 `project.frameParser.dryCompile`、`project.frameParser.dryRun`、`project.dataset.transform.dryRun`、`project.dryRun.endToEnd`、`project.outputWidget.dryRun`、`project.painter.dryRun`、`project.transformLibrary.dryRun`、`controlScript.dryRun`、`project.validate` 和 `assistant.script.dryRun`（JavaScript 和 Lua 均如此），以及项目编辑器变换编辑器中的预览。代码会运行，但它所做的一切都不会带出试运行：

- `apiCall`、`deviceWrite`、`actionFire` 和仪表盘辅助函数（`clearPlots`、`setActiveWorkspace` 等）永远不会生效。大多数试运行会以 `{ ok: false, error: "dryRun" }` 回应它们；输出小组件试运行会记录这些调用并返回 `judged: true`，因此发送预览仍会运行到结束。不会分发任何命令，不会有任何字节到达设备，也不会启动任何进程。
- `notify*`、`console.*` 和 `print` 输出会被丢弃，`mqttPublish` 返回 `-1`。
- 表格和变量是按项目初始值复制的临时副本，而不是实时数据：写入会随试运行一起被丢弃，因此实时表格绝不会改变，同一段代码的试运行结果无论设备是否连接都相同。
- 无论项目的 Fast Lua 设置如何，Lua 试运行始终使用安全模式看门狗和内存预算。

回复格式保持不变：有效和无效代码报告的诊断信息与以前相同，没有额外字段。

### 限制

| 限制项 | 数值 |
|-------|-------|
| 同时连接的客户端数 | 32；更多连接会被拒绝 |
| 每个客户端的消息数 | 每 1000 毫秒 200 条；每行计一次，一个批处理算一行。服务器回复“API rate limit exceeded”并断开客户端连接 |
| 每个客户端的字节数 | 每 1000 毫秒 128 MiB，超过后同样断开连接 |
| 单条消息大小 | 1 MiB |
| 每个客户端的接收缓冲区 | 4 MiB |
| JSON 嵌套深度 | 64；更深的报文会收到 `EXECUTION_ERROR` |
| 每批命令数 | 256；超过则返回 `INVALID_PARAM`（“Batch size exceeds limit”） |
| 认证失败尝试次数 | 3 次，随后连接关闭 |

连接、断开连接和认证事件都会被记录。服务器从不关闭空闲连接。

### 未实现的功能

- 按命令划分的权限
- TLS/SSL 加密
- 可配置的绑定地址

## 自动化用例

同样少数几条命令即可覆盖硬件在环测试、产线检查、实验室运行和课堂演示：配置数据源、连接、开启导出、等待、关闭导出。此脚本使用快速开始中的 `Api` 客户端，将 Arduino 记录到 CSV 长达 30 秒。

```python
import time

api = Api()
print(api.send("io.uart.listPorts"))

api.send("io.setBusType", busType=0)
api.send("io.uart.setBaudRate", baudRate=9600)
api.send("io.uart.setPortIndex", portIndex=0)
api.send("io.connect")

api.send("csvExport.setEnabled", enabled=True)
time.sleep(30)
api.send("csvExport.close")
api.send("io.disconnect")
```

`busType` 为 0 表示 UART，为 1 表示网络。`portIndex` 是 `io.uart.listPorts` 返回列表中的位置，因此先运行该命令并选择你开发板的索引；`0` 代表列表中的第一个端口。波特率请使用你 sketch 中 `Serial.begin(...)` 设置的值；9600 只是一个示例。CSV 文件会保存在 Serial Studio 工作区的 `CSV/<Project Name>/` 文件夹中（见 [CSV 导出与回放](CSV-Export-Playback.md)）。同样的调用也可以在 shell 中通过 `python test_api.py send <command> -p key=value` 执行，或在带有显示器（或使用 `--headless`，见 [命令行界面](Command-Line-Interface.md)）的机器上由启动 Serial Studio 的 CI 任务执行。

## 连接详情

### 网络协议

- **协议**：TCP
- **主机**：默认为 `127.0.0.1` 和 `::1`；开启**允许外部 API 连接**时为所有网络接口
- **端口**：默认 7777，在 **API 服务器端口**下设置（见上文“启用 API 服务器”）
- **编码**：UTF-8
- **消息格式**：JSON，每行一条消息，以 `\n` 结尾

### 消息流

```mermaid
sequenceDiagram
    participant Client
    participant Server as Serial Studio API Server

    Client->>Server: Connect to 127.0.0.1:7777
    Client->>Server: (non-loopback only) auth line
    Client->>Server: Send JSON command + \n
    Note right of Server: Process
    Server->>Client: JSON response + \n
    Client->>Server: (keep connection open for more)
    Client->>Server: Close connection
```

### 连接生命周期

1. 连接到服务器的主机和端口。
2. 非回环客户端先发送 `auth` 行（见上文“外部连接的认证”）。
3. 以 JSON 对象形式发送命令，每个对象以换行符结尾。
4. 读取响应，每个命令一行 JSON。推送行可能会夹杂在中间到达。
5. 根据需要保持连接打开以发送任意多条命令，完成后关闭连接。服务器从不关闭空闲连接。

服务器最多同时接受 32 个客户端。命令的响应只发送到发送该命令的套接字，而推送消息（帧、原始数据、生命周期事件）会发送给除 MCP 会话之外的每个已认证客户端。一个客户端所做的状态更改对所有客户端均可见。

> **gRPC**：相同的命令也可通过 8888 端口上的 gRPC 使用，并支持二进制流式传输。gRPC 服务器随 API 服务器一起启动和停止，后者默认关闭。请参阅 [gRPC 服务器](gRPC-Server.md)。

## 协议规范

### 消息格式

所有消息都是以换行符（`\n`）结尾的 JSON 对象。连接保持打开，可接收任意数量的消息，每行一条。

### 消息类型

有两种消息类型用于承载命令。非回环客户端首先发送 `auth` 消息（见上文“外部连接的认证”）。

1. **命令（Command）**：执行单个命令
2. **批处理（Batch）**：按顺序执行多个命令

### 命令请求格式

```json
{
  "type": "command",
  "id": "unique-request-id",
  "command": "io.getStatus",
  "params": {
    "key": "value"
  }
}
```

**字段：**
- `type`（字符串，必填）：单个命令始终为 `"command"`
- `id`（字符串，可选）：此请求的唯一标识符（在响应中回显）
- `command`（字符串，必填）：命令名称（例如 `"io.connect"`）
- `params`（对象，可选）：命令的参数

### 批处理请求格式

```json
{
  "type": "batch",
  "id": "batch-request-id",
  "commands": [
    {
      "command": "io.setBusType",
      "id": "cmd-1",
      "params": {"busType": 0}
    },
    {
      "command": "io.uart.setBaudRate",
      "id": "cmd-2",
      "params": {"baudRate": 115200}
    }
  ]
}
```

**字段：**
- `type`（字符串，必填）：批处理请求始终为 `"batch"`
- `id`（字符串，可选）：整个批处理的唯一标识符
- `commands`（数组，必填）：命令对象数组

### 成功响应格式

```json
{
  "type": "response",
  "id": "unique-request-id",
  "success": true,
  "result": {
    "isConnected": false,
    "paused": false
  }
}
```

**字段：**
- `type`（字符串）：始终为 `"response"`
- `id`（字符串）：与请求 ID 匹配
- `success`（布尔值）：命令成功时为 `true`
- `result`（对象）：特定于命令的结果数据

### 错误响应格式

```json
{
  "type": "response",
  "id": "unique-request-id",
  "success": false,
  "error": {
    "code": "INVALID_PARAM",
    "message": "Invalid portIndex: 99. Valid range: 0-3"
  }
}
```

**错误代码：**

| 代码 | 说明 | 示例 |
|------|-------------|---------|
| `INVALID_JSON` | JSON 消息格式错误 | 缺少右花括号、语法无效 |
| `INVALID_MESSAGE_TYPE` | 消息类型未知或缺失 | `"type": "unknown"` 或缺少 `type` 字段 |
| `UNKNOWN_COMMAND` | 命令无法识别 | `"command": "invalid.command"` |
| `INVALID_PARAM` | 参数值超出范围或无效 | 端口索引 99、负波特率 |
| `MISSING_PARAM` | 未提供必需参数 | `setBaudRate` 缺少 `baudRate` |
| `EXECUTION_ERROR` | 命令在执行期间失败 | 未连接时执行断开连接 |
| `COMMERCIAL_REQUIRED` | 该命令需要上游商业构建 | GPL 构建中的 `project.source.add` |
| `OPERATION_FAILED` | 操作无法完成 | 文件 I/O 错误、硬件错误 |
| `CONSENT_REQUIRED` | Serial Studio 屏幕上正为此操作打开提示框 | 在提示得到回答后重试；见上文“同意提示” |

### 批处理响应格式

```json
{
  "type": "response",
  "id": "batch-request-id",
  "success": false,
  "results": [
    {
      "id": "cmd-1",
      "success": true,
      "result": {"busType": 0}
    },
    {
      "id": "cmd-2",
      "success": false,
      "error": {"code": "INVALID_PARAM", "message": "..."}
    }
  ]
}
```

**注意：**
- 如果**任何**命令失败，批处理的 `success` 为 `false`
- 各个结果在 `results` 数组中
- 命令按顺序依次执行
- 即使其中一个失败，所有命令也会执行（不短路）

### 服务器推送消息

除了命令响应之外，服务器还会向除 MCP 会话之外的每个已认证客户端写入主动发来的 JSON 行。回环客户端被视为已认证；外部客户端只有在其认证握手成功后才会收到它们：

| 消息 | 发送时机 |
|---------|-----------------|
| `{"frames": [{"data": {...}}, ...]}` | 解析后的仪表盘帧批次，随数据到达而推送 |
| `{"data": "<base64>"}` | 从设备接收的原始字节，经 base64 编码 |
| `{"event": "connected"}` / `{"event": "disconnected"}` | 设备连接生命周期变化 |

当设备正在传输数据流时，在长连接套接字上发出命令的客户端必须对收到的行进行分类：`type` 字段为 `"response"` 的行是对命令的回答（通过 `id` 与请求匹配）；带有 `frames`、`data` 或 `event` 键的行是推送消息。在 `send()` 之后直接调用一次 `recv()` 的朴素做法可能会收到帧批次而不是响应。

## 完整命令参考

API 在下列模块中提供 **460+ 条命令**。要查看你正在运行的构建实际具备哪些命令，请调用 `api.getCommands`；该列表才是事实来源。

本参考中的每条命令都带有注册它的构建徽章：🟢 表示所有构建均提供，🔵 表示仅上游商业构建提供。少数 🟢 小节中包含单独设限的条目（`project.source.add`、`delete` 和 `update` 在 GPL 构建中返回 `COMMERCIAL_REQUIRED`），它们在该小节内带有 🔵 徽章。SerialAgent 仅采用 GPLv3 许可且免费，商业构建专属命令对应的功能正在其开源路线图上逐步实装。

当命令是通过 AI 助手而不是原始 TCP/JSON 客户端调用时，它还会受到五级安全系统（Safe、Confirm、Always confirm、Device-gated、Blocked）的约束；见 [安全等级](AI-Assistant.md)。批处理（`project.batch`、`assistant.project.bulkApply`）采用其操作中最严格的安全等级：被阻止（Blocked）的操作会在任何操作运行前拒绝整个批处理；始终确认（Always confirm）的操作即使开启了自动批准也需要点击确认；批处理中嵌套批处理会被拒绝；批准卡片会列出每一个操作。

**GPL 构建（281 条命令）：**
- API 内省：1 条命令
- I/O 管理器：8 条命令
- UART 驱动：19 条命令
- 网络驱动：17 条命令
- 低功耗蓝牙驱动：12 条命令
- CSV 导出：4 条命令
- CSV 播放器：6 条命令
- 控制台：16 条命令
- 控制台导出：3 条命令
- 仪表盘配置：14 条命令
- 仪表盘窗口：15 条命令
- UI 自动化：6 条命令
- 项目管理：75 条命令
- 工作区管理：20 条命令
- 数据源：9 条命令
- 数据表：13 条命令
- 控制脚本：6 条命令
- 参考脚本：2 条命令
- 系统：6 条命令
- 采样流：2 条命令
- 远程仪表盘：2 条命令
- 扩展：10 条命令
- 助手护栏：12 条命令
- 问题中心：3 条命令
- 诊断：2 条命令

**Pro 构建新增（170 条命令，扩展功能）：**
- Modbus 驱动：22 条命令
- CAN 总线驱动：12 条命令
- OPC UA 驱动：29 条命令
- S7comm 驱动：7 条命令
- EtherNet/IP 驱动：7 条命令
- IEC 60870-5-104 驱动：6 条命令
- MQTT 客户端：6 条命令
- 历史记录：21 条命令
- InfluxDB：3 条命令
- 通知：8 条命令
- 许可管理：9 条命令
- MDF4 导出：3 条命令
- MDF4 播放器：6 条命令
- 音频驱动：14 条命令
- USB 驱动：7 条命令
- HID 驱动：3 条命令
- Process I/O 驱动：7 条命令

### API 命令（1）

#### 🟢 `api.getCommands`
返回实时服务器公开的所有命令及其说明。

**参数：** 无

**返回：**
```json
{
  "commands": [
    {"name": "io.connect", "description": "Open the configured connection"},
    {"name": "io.uart.setBaudRate", "description": "Set the UART baud rate (params: baudRate)"}
  ]
}
```

**示例：**
```bash
python test_api.py send api.getCommands
```

> 在 MCP 中，等效操作是标准的 `tools/list` JSON-RPC 方法，它返回相同的命令集合以及每个命令的输入架构。

### I/O 管理器命令（8）

连接与总线管理：

#### 🟢 `io.getStatus`
获取当前连接状态和配置。

**参数：** 无

**返回：**
```json
{
  "isConnected": false,
  "paused": false,
  "busType": 0,
  "busTypeLabel": "UART (serial port)",
  "busTypeSlug": "uart",
  "configurationOk": true,
  "readOnly": false,
  "readWrite": true,
  "busTypeName": "UART/COM",
  "_summary": "Not connected. UART (serial port) is configured and ready to open."
}
```

#### 🟢 `io.listBuses`
获取支持的总线类型列表。

**参数：** 无

**返回：**
```json
{
  "buses": [
    {"index": 0, "name": "UART/COM"},
    {"index": 1, "name": "Network Socket"},
    {"index": 2, "name": "Bluetooth LE"}
  ]
}
```

#### 🟢 `io.setBusType`
设置当前活动的总线/驱动类型。

**参数：**
- `busType`（int）：0=UART，1=网络，2=低功耗蓝牙，3=音频，4=Modbus，5=CAN，6=USB，7=HID，8=Process，9=MQTT（3-9 为上游扩展功能）

**示例：**
```bash
python test_api.py send io.setBusType -p busType=0
```

#### 🟢 `io.setPaused`
暂停或恢复数据处理。

**参数：**
- `paused`（bool）：true 表示暂停，false 表示恢复

**示例：**
```bash
python test_api.py send io.setPaused -p paused=true
```

#### 🟢 `io.connect`
打开到已配置设备的连接。

**参数：** 无

**返回：**
```json
{
  "connected": true
}
```

**错误：**
- `EXECUTION_ERROR`：已经连接或配置无效
- `OPERATION_FAILED`：没有许可证或试用授权覆盖此次连接（上游商业版本限制）。消息会说明原因：商业扩展驱动、包含多个数据源的项目，或包含数据集变换或变量的项目。

**示例：**
```bash
python test_api.py send io.connect
```

#### 🟢 `io.disconnect`
关闭当前的设备连接。

**参数：** 无

**返回：**
```json
{
  "connected": false
}
```

**错误：**
- `EXECUTION_ERROR`：未连接

**示例：**
```bash
python test_api.py send io.disconnect
```

#### 🟢 `io.writeData`
向已连接的设备发送数据。

**参数：**
- `data`（string）：要发送的 Base64 编码数据

**返回：**
```json
{
  "bytesWritten": 12
}
```

**示例：**
```bash
# Send "Hello World" (SGVsbG8gV29ybGQ= in Base64)
echo -n "Hello World" | base64  # SGVsbG8gV29ybGQ=
python test_api.py send io.writeData -p data=SGVsbG8gV29ybGQ=
```

**错误：**
- `CONSENT_REQUIRED`：设备写入同意提示已打开；请在用户回答后重试
- `EXECUTION_ERROR`：未连接，或用户拒绝了设备写入
- `MISSING_PARAM`：缺少 `data` 参数
- `INVALID_PARAM`：base64 编码无效

> 由远程 API/MCP 客户端发送的设备写入命令（`io.writeData`、`io.ble.writeCharacteristic`、`console.send`）会触发一次性同意提示；用户的回答会在本次会话的剩余时间内被记住。有关无界面模式下的覆盖方法，见上文“同意提示”。

> 帧检测模式和起始/结束分隔符序列不再是实时运行时命令。它们是按数据源划分的项目设置，在项目编辑器中配置（或通过 `project.source.update` 配置），并持久保存在 `.ssproj` 文件中。

#### 🟢 `io.getLatestFrame`
获取从设备接收到的最新原始帧，包括尚未映射到任何数据集的通道令牌（token）。

**参数：**
- `sourceId`（int，可选）：数据源过滤器；省略则获取所有数据源中最新的一帧
- `encoding`（string，可选，默认 `text`）：负载编码，可选 `text`、`base64` 或 `both`

**返回：**
```json
{
  "hasData": true,
  "sequence": 42,
  "timestampMs": 123456,
  "ageMs": 8,
  "mirrorAgeMs": 3,
  "sourceId": 0,
  "text": "25.3,60\n",
  "valueCount": 2,
  "values": ["25.3", "60"]
}
```

**说明：**
- `timestampMs` 是毫秒级单调时钟，不是 Unix 纪元时间；仅用于计算帧之间的时间差
- `mirrorAgeMs` 是此处提供的副本距今多久前刷新的时间；`ageMs - mirrorAgeMs` 是主机观察到的总线静默时间，因此 GUI 缓慢不会被误读为链路静默
- 只有在控制循环运行时或 API 服务器启用时才会进行捕获；`hasData: false` 表示没有数据或没有活跃的接收方

### UART 驱动命令（19）

串口配置、线路控制和连接序列（Connection Sequence）。设置类命令作用于设置面板中的串口设置。四个实时控制命令（`sendBreak`、`setLiveBaudRate`、`getLineStates`、`runSequence`）则作用于已连接的串口：它们接受一个可选的 `sourceId` 来指定多数据源项目中的设备（默认为 0），当该数据源不是已连接的串口时返回 `EXECUTION_ERROR`。有关连接序列本身的说明，请参阅 [UART 驱动](Drivers-UART.md)。

#### 🟢 `io.uart.getConfig`
获取当前 UART 配置。

**参数：** 无

**返回：**
```json
{
  "portIndex": 1,
  "portName": "/dev/ttyUSB0",
  "baudRate": 115200,
  "parityIndex": 0,
  "parityName": "None",
  "dataBitsIndex": 3,
  "dataBitsValue": 8,
  "stopBitsIndex": 0,
  "stopBitsValue": 1,
  "flowControlIndex": 0,
  "flowControlName": "None",
  "dtrEnabled": true,
  "rtsEnabled": false,
  "autoReconnect": false,
  "isOpen": false,
  "configurationOk": true,
  "liveBaudRate": 115200,
  "sequenceStepCount": 3
}
```

`liveBaudRate` 是数据源 0 的串口在连接期间运行的波特率，可能已被连接序列或 `io.uart.setLiveBaudRate` 更改；`baudRate` 是每次连接打开时使用的已保存波特率。

#### 🟢 `io.uart.listPorts`
获取可用串口列表。

**参数：** 无

**返回：**
```json
{
  "portList": [
    {"index": 0, "name": "COM1"},
    {"index": 1, "name": "COM3"}
  ],
  "currentPortIndex": 0,
  "ports": [
    {"index": 0, "name": "None"},
    {"index": 1, "name": "/dev/ttyUSB0"}
  ]
}
```

#### 🟢 `io.uart.listBaudRates`
获取常用波特率列表。

**参数：** 无

**返回：**
```json
{
  "baudRateList": ["110", "150", "300", "1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200", "230400", "256000", "460800", "576000", "921600"],
  "currentBaudRate": 9600,
  "baudRates": [
    {"index": 0, "value": 1200},
    {"index": 1, "value": 2400}
  ]
}
```

#### 🟢 `io.uart.setDevice`
注册自定义串口设备名称。

**参数：**
- `device`（string）：设备名称（例如 "COM3"、"/dev/ttyUSB0"）

**示例：**
```bash
python test_api.py send io.uart.setDevice -p device=COM3
```

#### 🟢 `io.uart.setPortIndex`
按串口列表中的索引选择串口。

**参数：**
- `portIndex`（int）：来自 getPortList 的索引

**示例：**
```bash
python test_api.py send io.uart.setPortIndex -p portIndex=0
```

#### 🟢 `io.uart.setBaudRate`
设置波特率。

**参数：**
- `baudRate`（int）：波特率（例如 9600、115200）

**示例：**
```bash
python test_api.py send io.uart.setBaudRate -p baudRate=115200
```

#### 🟢 `io.uart.setParity`
设置校验模式。

**参数：**
- `parityIndex`（int）：0=无，1=偶校验，2=奇校验，3=Space（空号），4=Mark（传号）

**示例：**
```bash
python test_api.py send io.uart.setParity -p parityIndex=0
```

#### 🟢 `io.uart.setDataBits`
设置数据位。

**参数：**
- `dataBitsIndex`（int）：0=5 位，1=6 位，2=7 位，3=8 位

**示例：**
```bash
python test_api.py send io.uart.setDataBits -p dataBitsIndex=3
```

#### 🟢 `io.uart.setStopBits`
设置停止位。

**参数：**
- `stopBitsIndex`（int）：0=1 位，1=1.5 位，2=2 位

**示例：**
```bash
python test_api.py send io.uart.setStopBits -p stopBitsIndex=0
```

#### 🟢 `io.uart.setFlowControl`
设置流控制模式。

**参数：**
- `flowControlIndex`（int）：0=无，1=硬件流控，2=软件流控

**示例：**
```bash
python test_api.py send io.uart.setFlowControl -p flowControlIndex=0
```

#### 🟢 `io.uart.setDtrEnabled`
启用或禁用 DTR 信号。

**参数：**
- `dtrEnabled`（bool）：true 表示启用，false 表示禁用

**示例：**
```bash
python test_api.py send io.uart.setDtrEnabled -p dtrEnabled=false
```

#### 🟢 `io.uart.setAutoReconnect`
设置自动重连行为。

**参数：**
- `autoReconnect`（bool）：true 表示启用，false 表示禁用

**示例：**
```bash
python test_api.py send io.uart.setAutoReconnect -p autoReconnect=true
```

#### 🟢 `io.uart.setRtsEnabled`
启用或禁用保持 RTS：串口打开时置位 RTS 并在连接期间保持。在 RTS/CTS 流控制下不适用，因为此时串口驱动程序接管 RTS。

**参数：**
- `rtsEnabled`（bool）：true 表示保持 RTS，false 表示交由串口默认值处理

**示例：**
```bash
python test_api.py send io.uart.setRtsEnabled -p rtsEnabled=true
```

#### 🟢 `io.uart.sendBreak`
发送 BREAK：将已连接线路保持在 BREAK 状态 `durationMs` 毫秒，然后释放。此期间设备发送的字节会被丢弃。当线路已被另一个 BREAK 或连接序列占用时，调用会被拒绝。

**参数：**
- `durationMs`（int）：BREAK 持续时间（毫秒，1-10000）
- `sourceId`（int，可选）：要作用的设备（默认 0）

**返回：**
```json
{"durationMs": 55, "sourceId": 0}
```

**示例：**
```bash
python test_api.py send io.uart.sendBreak -p durationMs=55
```

#### 🟢 `io.uart.setLiveBaudRate`
在不关闭串口的情况下更改已连接串口的波特率。已保存的波特率不变，因此下次连接仍会使用原波特率打开。连接序列运行时此调用会被拒绝。

**参数：**
- `baudRate`（int）：波特率，单位为比特每秒（1-15000000）
- `sourceId`（int，可选）：要作用的设备（默认 0）

**返回：**
```json
{"liveBaudRate": 115200, "baudRate": 9600}
```

**示例：**
```bash
python test_api.py send io.uart.setLiveBaudRate -p baudRate=115200
```

#### 🟢 `io.uart.getLineStates`
读取已连接串口的调制解调器线路状态。

**参数：**
- `sourceId`（int，可选）：要读取的设备（默认 0）

**返回：**
```json
{"cts": true, "dsr": false, "dcd": false, "ri": false, "rts": true, "dtr": true, "sourceId": 0}
```

**示例：**
```bash
python test_api.py send io.uart.getLineStates
```

#### 🟢 `io.uart.runSequence`
在已连接的串口上重新运行连接序列，适用于设备在串口保持打开的情况下断电重启的场景。回复会立即返回；设备保持连接状态，帧数据暂停直到运行结束，结果会写入控制台（失败还会触发通知）。未设置序列、或已有 BREAK 或序列正在运行时，调用会被拒绝。

**参数：**
- `sourceId`（int，可选）：要作用的设备（默认 0）

**返回：**
```json
{"started": true}
```

**示例：**
```bash
python test_api.py send io.uart.runSequence
```

#### 🟢 `io.uart.getSequence`
获取串口设置的连接序列。

**参数：** 无

**返回：**
```json
{
  "sequence": {
    "budgetMs": 10000,
    "steps": [
      {"kind": "break", "ms": 55},
      {"kind": "expect", "patterns": ["55", "5D ??"], "timeoutMs": 100, "optional": false},
      {"kind": "send", "data": "15 15", "hex": true, "eol": "", "checksum": ""},
      {"kind": "baud", "rate": 115200}
    ]
  },
  "stepCount": 4,
  "valid": true
}
```

步骤类型及其字段：`break`（`ms`）、`wait`（`ms`）、`line`（`line`：`dtr` 或 `rts`，`high`）、`send`（`data`、`hex`、以转义文本表示的 `eol`、`checksum` 名称）、`expect`（`patterns`、`timeoutMs`、`optional`）、`discard`、`baud`（`rate`）和 `flow`（`mode`：`none`、`rtscts` 或 `xonxoff`）。

#### 🟢 `io.uart.setSequence`
替换串口设置的连接序列；它在每次打开串口时、数据流动之前运行。未通过验证的序列会被拒绝并返回 `INVALID_PARAM`，消息中指明出错的步骤，错误数据中包含该步骤的从零开始的索引（整个序列出错时为 `-1`）。空的 `steps` 数组会清除序列。项目数据源的序列改用 `project.source.setProperty` 和键 `connectionSequence` 来设置。

**参数：**
- `sequence`（object）：`{budgetMs, steps}`，格式与 `getSequence` 返回的相同

**返回：**
```json
{"stepCount": 4}
```

**示例：**
```bash
python test_api.py send io.uart.setSequence -p '{"sequence": {"budgetMs": 10000, "steps": [{"kind": "break", "ms": 55}, {"kind": "expect", "patterns": ["55"], "timeoutMs": 100}]}}'
```

### 网络驱动命令（17）

TCP、UDP、WebSocket 和 HTTP 客户端配置：

#### 🟢 `io.network.getConfig`
获取当前网络配置。

**参数：** 无

**返回：**
```json
{
  "socketTypeIndex": 0,
  "socketTypeName": "TCP",
  "remoteAddress": "192.168.1.1",
  "tcpPort": 8080,
  "udpLocalPort": 0,
  "udpRemotePort": 8081,
  "udpMulticast": false,
  "webSocketUrl": "ws://127.0.0.1:8080",
  "webSocketFormatIndex": 0,
  "httpUrl": "http://127.0.0.1:8080/",
  "httpMethod": "GET",
  "httpBody": "",
  "httpHeaders": "",
  "httpInterval": 1000,
  "ignoreTlsErrors": false,
  "isOpen": false
}
```

#### 🟢 `io.network.getStatus`
获取链路状态和 HTTP 轮询计数器。计数器仅涵盖当前连接，并在每次连接时重置。

**参数：** 无

**返回：**
```json
{
  "socketTypeIndex": 3,
  "isOpen": true,
  "isConnecting": false,
  "pollsOk": 41,
  "pollsFailed": 2,
  "pollsSkipped": 0,
  "consecutiveFailures": 0
}
```

#### 🟢 `io.network.listSocketTypes`
获取可用套接字类型列表。

**参数：** 无

**返回：**
```json
{
  "socketTypes": [
    {"index": 0, "name": "TCP"},
    {"index": 1, "name": "UDP"},
    {"index": 2, "name": "WebSocket"},
    {"index": 3, "name": "HTTP"}
  ]
}
```

#### 🟢 `io.network.setRemoteAddress`
设置远程主机地址。

**参数：**
- `address`（string）：IP 地址或主机名

**示例：**
```bash
python test_api.py send io.network.setRemoteAddress -p address=192.168.1.100
```

#### 🟢 `io.network.setTcpPort`
设置 TCP 端口号。

**参数：**
- `port`（int）：端口号（1-65535）

**示例：**
```bash
python test_api.py send io.network.setTcpPort -p port=8080
```

#### 🟢 `io.network.setUdpLocalPort`
设置 UDP 本地端口。

**参数：**
- `port`（int）：端口号（0-65535，0=任意可用端口）

**示例：**
```bash
python test_api.py send io.network.setUdpLocalPort -p port=9000
```

#### 🟢 `io.network.setUdpRemotePort`
设置 UDP 远程端口。

**参数：**
- `port`（int）：端口号（1-65535）

**示例：**
```bash
python test_api.py send io.network.setUdpRemotePort -p port=9001
```

#### 🟢 `io.network.setSocketType`
设置套接字类型。

**参数：**
- `socketTypeIndex`（int）：0=TCP，1=UDP，2=WebSocket，3=HTTP。每种传输方式都作为客户端工作；Serial Studio 从不监听传入连接。

**示例：**
```bash
python test_api.py send io.network.setSocketType -p socketTypeIndex=0
```

#### 🟢 `io.network.setUdpMulticast`
启用或禁用 UDP 组播。

**参数：**
- `enabled`（bool）：true 表示启用，false 表示禁用

**示例：**
```bash
python test_api.py send io.network.setUdpMulticast -p enabled=false
```

#### 🟢 `io.network.setWebSocketUrl`
设置 WebSocket 端点。除非协议方案为 `ws` 或 `wss`，否则会被拒绝并返回 `InvalidParam`。

**参数：**
- `url`（string）：`ws://host:port/path` 或 `wss://host:port/path`

**示例：**
```bash
python test_api.py send io.network.setWebSocketUrl -p url=ws://127.0.0.1:8080/feed
```

#### 🟢 `io.network.setHttpUrl`
设置 HTTP 端点。除非协议方案为 `http` 或 `https`，否则会被拒绝并返回 `InvalidParam`。

**参数：**
- `url`（string）：`http://host:port/path` 或 `https://host:port/path`

**示例：**
```bash
python test_api.py send io.network.setHttpUrl -p url=http://127.0.0.1:8080/telemetry
```

#### 🟢 `io.network.setHttpMethod`
设置每个请求使用的 HTTP 方法。

**参数：**
- `method`（string）：`GET`、`POST`、`PUT`、`PATCH` 或 `DELETE`

**示例：**
```bash
python test_api.py send io.network.setHttpMethod -p method=POST
```

#### 🟢 `io.network.setHttpBody`
设置随每个 HTTP 请求发送的请求体。如果服务器不接受所选方法的请求体，则忽略此设置。

**参数：**
- `body`（string）：请求体

**示例：**
```bash
python test_api.py send io.network.setHttpBody -p body='{"probe":1}'
```

#### 🟢 `io.network.setHttpHeaders`
设置自定义 HTTP 请求头。API 密钥、Bearer 令牌和 `Accept` 都放在这里；没有专门的凭据字段。

**参数：**
- `headers`（string）：每行一对 `Name: Value`

**示例：**
```bash
python test_api.py send io.network.setHttpHeaders -p headers='X-Api-Key: secret'
```

#### 🟢 `io.network.setHttpInterval`
设置 HTTP 轮询间隔。`0` 表示禁用轮询：此后数据源仅在向它写入数据时才发出请求。

**参数：**
- `interval`（int）：毫秒数，`0` 或 10-3600000

**示例：**
```bash
python test_api.py send io.network.setHttpInterval -p interval=250
```

#### 🟢 `io.network.setIgnoreTlsErrors`
在 `wss://` 和 `https://` 端点上接受不受信任的证书。默认关闭；每次使用该绕过选项的连接都会在控制台上报告。

**参数：**
- `enabled`（bool）：true 表示跳过证书验证

**示例：**
```bash
python test_api.py send io.network.setIgnoreTlsErrors -p enabled=true
```

#### 🟢 `io.network.lookup`
对主机名执行 DNS 查询。

**参数：**
- `host`（string）：要解析的主机名

**返回：**
```json
{
  "host": "example.com",
  "addresses": ["93.184.216.34"]
}
```

**示例：**
```bash
python test_api.py send io.network.lookup -p host=google.com
```

### 低功耗蓝牙驱动命令（12）

BLE 设备管理：

#### 🟢 `io.ble.getStatus`
获取蓝牙适配器状态。

**参数：** 无

**返回：**
```json
{
  "operatingSystemSupported": true,
  "adapterAvailable": true,
  "isOpen": false,
  "deviceCount": 0
}
```

#### 🟢 `io.ble.getConfig`
获取当前 BLE 配置。

**参数：** 无

**返回：**
```json
{
  "deviceIndex": -1,
  "characteristicIndex": 0,
  "isOpen": false,
  "configurationOk": false,
  "deviceName": "Arduino BLE",
  "characteristicName": "Temperature"
}
```

#### 🟢 `io.ble.listDevices`
获取已发现的 BLE 设备列表。

**参数：** 无

**返回：**
```json
{
  "deviceList": [
    {"index": 0, "name": "My BLE Device"},
    {"index": 1, "name": "Heart Rate Monitor"}
  ],
  "currentDeviceIndex": -1,
  "devices": [
    {"index": 0, "name": "Arduino BLE", "address": "00:11:22:33:44:55"}
  ]
}
```

#### 🟢 `io.ble.listServices`
获取所选设备的服务列表。

**参数：** 无

**返回：**
```json
{
  "serviceList": [
    {"index": 0, "name": "Generic Access"},
    {"index": 1, "name": "Heart Rate"}
  ],
  "services": [
    {"index": 0, "name": "Environmental Sensing", "uuid": "181A"}
  ]
}
```

#### 🟢 `io.ble.listCharacteristics`
获取所选服务的特征（characteristic）列表。

**参数：** 无

**返回：**
```json
{
  "characteristicList": [
    {"index": 0, "name": "Heart Rate Measurement"}
  ],
  "currentCharacteristicIndex": -1,
  "characteristics": [
    {"index": 0, "name": "Temperature", "uuid": "2A6E"}
  ]
}
```

#### 🟢 `io.ble.startDiscovery`
开始扫描 BLE 设备。

**参数：** 无

**示例：**
```bash
python test_api.py send io.ble.startDiscovery
```

#### 🟢 `io.ble.selectDevice`
选择一台已发现的 BLE 设备。

**参数：**
- `deviceIndex`（int）：来自 listDevices 的设备索引

**示例：**
```bash
python test_api.py send io.ble.selectDevice -p deviceIndex=0
```

#### 🟢 `io.ble.selectService`
选择一个 BLE 服务。

**参数：**
- `serviceIndex`（int）：来自 listServices 的服务索引

**示例：**
```bash
python test_api.py send io.ble.selectService -p serviceIndex=0
```

#### 🟢 `io.ble.setCharacteristicIndex`
选择一个 BLE 特征。

**参数：**
- `characteristicIndex`（int）：来自 listCharacteristics 的特征索引

**示例：**
```bash
python test_api.py send io.ble.setCharacteristicIndex -p characteristicIndex=0
```

#### 🟢 `io.ble.selectServiceByUuid`
按 UUID 而不是索引选择 BLE 服务。设备必须已连接。

**参数：**
- `serviceUuid`（string）：服务 UUID（16 位短格式如 `fff0`，或完整的 128 位 UUID）

**示例：**
```bash
python test_api.py send io.ble.selectServiceByUuid -p serviceUuid=fff0
```

#### 🟢 `io.ble.setNotifyCharacteristic`
订阅给定 UUID 的通知特征以接收传入数据。必须先选择一个服务。

**参数：**
- `characteristicUuid`（string）：通知特征 UUID（16 位短格式如 `fff2`，或完整的 128 位 UUID）

**示例：**
```bash
python test_api.py send io.ble.setNotifyCharacteristic -p characteristicUuid=fff2
```

#### 🟢 `io.ble.writeCharacteristic`
向按 UUID 解析出的 BLE 特征写入原始字节，与所选的通知特征无关。与 `io.ble.setNotifyCharacteristic` 配合，适用于读写通道分离的设备。设备必须已连接，且已选择所属服务。

**参数：**
- `characteristicUuid`（string）：目标特征 UUID（16 位短格式如 `fff1`，或完整的 128 位 UUID）
- `data`（string）：要写入的 Base64 编码字节

**错误：**
- `CONSENT_REQUIRED`：设备写入同意提示已打开；请在用户回答后重试
- `EXECUTION_ERROR`：未连接、未选择服务，或用户拒绝了设备写入

> 这是上文 `io.writeData` 下所述同意提示所涵盖的设备写入命令之一；同样的一次性提示和 `SERIAL_STUDIO_API_AUTO_CONSENT=1` 覆盖设置在此处也适用。

### CSV 导出命令（4）

CSV 文件导出控制：

#### 🟢 `csvExport.getStatus`
获取 CSV 导出状态。

**参数：** 无

**返回：**
```json
{
  "enabled": false,
  "isOpen": false
}
```

#### 🟢 `csvExport.setEnabled`
启用或禁用 CSV 导出。

**参数：**
- `enabled`（bool）：true 表示启用，false 表示禁用

**示例：**
```bash
python test_api.py send csvExport.setEnabled -p enabled=true
```

#### 🟢 `csvExport.setInterval`
设置记录频率。默认值 `0` 表示每收到一帧写入一行；正值会将记录器切换为固定间隔的快照日志，每一行都携带每一列的最新值，这正是多数据源或高速率项目为了避免逐帧行数撑爆文件所需要的。该设置应用于当前打开的录制，并在重启后保留。

**参数：**
- `intervalMs`（int）：快照间隔（毫秒），或 `0` 表示每帧一行

#### 🟢 `csvExport.close`
关闭当前 CSV 文件。

**参数：** 无

**示例：**
```bash
python test_api.py send csvExport.close
```

### CSV 播放器命令（6）

CSV 文件回放控制：

#### 🟢 `csvPlayer.open`
打开一个 CSV 文件进行回放。

**参数：**
- `filePath`（string）：CSV 文件路径

**示例：**
```bash
python test_api.py send csvPlayer.open -p filePath=/path/to/data.csv
```

#### 🟢 `csvPlayer.close`
关闭当前 CSV 文件。

**参数：** 无

#### 🟢 `csvPlayer.setPaused`
暂停或恢复回放。

**参数：**
- `paused`（bool）：true 表示暂停，false 表示恢复

**示例：**
```bash
python test_api.py send csvPlayer.setPaused -p paused=true
```

#### 🟢 `csvPlayer.step`
按指定帧数步进播放器。

**参数：**
- `delta`（int，可选，默认 `1`）：要前进的帧数；负数表示向后退

**示例：**
```bash
python test_api.py send csvPlayer.step -p delta=-1
```

#### 🟢 `csvPlayer.setProgress`
跳转到文件中的指定位置。

**参数：**
- `progress`（double）：0.0 到 1.0 之间的位置

**示例：**
```bash
python test_api.py send csvPlayer.setProgress -p progress=0.5
```

#### 🟢 `csvPlayer.getStatus`
获取播放器状态。

**参数：** 无

**返回：**
```json
{
  "isOpen": true,
  "isPlaying": false,
  "frameCount": 1000,
  "framePosition": 500,
  "progress": 0.5,
  "timestamp": "00:05:23.456",
  "filename": "data.csv"
}
```

### 控制台命令（16）

控制台/终端控制：

#### 🟢 `console.setEcho`
启用或禁用回显模式。

**参数：**
- `enabled`（bool）：true 表示启用，false 表示禁用

#### 🟢 `console.setShowTimestamp`
显示或隐藏时间戳。

**参数：**
- `enabled`（bool）：true 表示显示，false 表示隐藏

#### 🟢 `console.setDisplayMode`
设置显示模式。

**参数：**
- `modeIndex`（int）：0=纯文本（PlainText），1=十六进制（Hexadecimal）

#### 🟢 `console.setDataMode`
设置数据模式。

**参数：**
- `modeIndex`（int）：0=UTF8，1=十六进制（Hexadecimal）

#### 🟢 `console.setLineEnding`
设置行尾模式。

**参数：**
- `endingIndex`（int）：0=无，1=LF，2=CR，3=CRLF

#### 🟢 `console.setFontFamily`
设置控制台字体。

**参数：**
- `fontFamily`（string）：字体名称

#### 🟢 `console.setFontSize`
设置控制台字号。

**参数：**
- `fontSize`（int）：以磅为单位的字号

#### 🟢 `console.setChecksumMethod`
设置校验和方法。

**参数：**
- `methodIndex`（int）：校验和方法索引

#### 🟢 `console.clear`
清空控制台输出。

**参数：** 无

#### 🟢 `console.send`
向设备发送数据。

**参数：**
- `data`（string）：要发送的数据

#### 🟢 `console.getConfig`
获取控制台配置。

**参数：** 无

**返回：**
```json
{
  "echo": false,
  "showTimestamp": true,
  "displayMode": 0,
  "dataMode": 0,
  "lineEnding": 1,
  "fontFamily": "Courier New",
  "fontSize": 10,
  "checksumMethod": 0
}
```

#### 🟢 `console.setEncoding`
设置用于解码传入字节的文本编码。

**参数：**
- `encoding`（int）：`console.getConfig` 返回的 `textEncodings` 列表中的索引

#### 🟢 `console.setVt100Emulation`
解析 VT100 / xterm 转义序列。

**参数：**
- `enabled`（bool）：true 表示作为终端模拟器处理光标、清屏和滚动控制码

#### 🟢 `console.setAnsiColorsEnabled`
解析 ANSI / xterm 颜色序列并着色显示，而不是直接打印这些序列。

**参数：**
- `enabled`（bool）：true 表示渲染 SGR 颜色转义序列

#### 🟢 `console.setCollapseDuplicates`
折叠连续重复的行。

**参数：**
- `enabled`（bool）：true 表示折叠

#### 🟢 `console.setSearchCaseSensitive`
使控制台搜索区分大小写。

**参数：**
- `enabled`（bool）：true 表示区分大小写搜索

### 仪表盘配置命令（14）

仪表盘设置与可视化控制：

#### 🟢 `dashboard.getStatus`
获取所有仪表盘配置设置。

**参数：** 无

**返回值：**
```json
{
  "operationMode": 0,
  "operationModeName": "ProjectFile",
  "fps": 60,
  "timeRange": 10.0,
  "widgetCount": 3,
  "datasetCount": 12,
  "running": false,
  "plotMemory": {
    "historyBytes": 2457600,
    "railBytes": 536870912,
    "railBinding": false,
    "timeCurves": 12,
    "inexactCurves": 1,
    "inexact": [
      {"uniqueId": 3, "retainedRateHz": 4000.0, "bytes": 1048576, "reason": "ceiling"}
    ]
  },
  "framePacing": {
    "measured": true,
    "periodMs": 16,
    "total": {
      "ticks": 5400, "lateTicks": 12, "worstTickMs": 41.3,
      "frames": 5318, "lateFrames": 7, "worstFrameMs": 38.9
    },
    "recent": {
      "ticks": 600, "lateTicks": 0, "worstTickMs": 17.2,
      "frames": 596, "lateFrames": 0, "worstFrameMs": 15.8
    }
  }
}
```

`plotMemory.inexact` 列出了历史记录不再保留每一个采样的时间绘图曲线；`reason` 为 `ceiling`（单条曲线限制）、`rail`（绘图内存上限），或在未记录限制原因时为 `none`。

`framePacing` 报告主窗口绘制的均匀程度。`periodMs` 是当前刷新率下显示定时器的周期。`ticks` 统计显示节拍数，`lateTicks` 统计距上一节拍超过 1.5 个周期才到来的节拍数，`worstTickMs` 是两次节拍之间的最长间隔。`frames` 统计改变了仪表盘并随后被显示的节拍数，`lateFrames` 是等待窗口呈现一帧超过 2 个周期的帧数，`worstFrameMs` 是此类等待的最长时间。`total` 涵盖自链接上次打开以来的时间，`recent` 涵盖最近十秒。当应用没有仪表盘窗口（无头运行）时，`measured` 为 `false`，且所有数值均为零。其他仪表盘窗口不在测量范围内。参见[线程与定时](Threading-and-Timing.md)。

**示例：**
```bash
python test_api.py send dashboard.getStatus
```

#### 🟢 `dashboard.setOperationMode`
设置仪表盘运行模式。

**参数：**
- `mode`（int）：0=ProjectFile，1=ConsoleOnly，2=QuickPlot

**返回值：**
```json
{
  "mode": 0,
  "modeName": "ProjectFile"
}
```

**示例：**
```bash
python test_api.py send dashboard.setOperationMode -p mode=1
```

**运行模式：**
- `0` - **ProjectFile**：使用 JSON 项目文件定义仪表盘布局
- `1` - **ConsoleOnly**：不解析。原始字节仅流向终端，无仪表盘。
- `2` - **QuickPlot**：自动绘制传入的数值数据

#### 🟢 `dashboard.getOperationMode`
获取当前仪表盘运行模式。

**参数：** 无

**返回值：**
```json
{
  "mode": 0,
  "modeName": "ProjectFile"
}
```

**示例：**
```bash
python test_api.py send dashboard.getOperationMode
```

#### 🟢 `dashboard.setFps`
设置可视化刷新率。

**参数：**
- `fps`（int）：每秒帧数表示的刷新率（1-240 Hz）

**返回值：**
```json
{
  "fps": 60
}
```

**示例：**
```bash
python test_api.py send dashboard.setFps -p fps=60
```

**注意：**
- 更高的 FPS 可提供更流畅的可视化效果，但会增加 CPU 占用
- 默认为 60 FPS
- 有效范围为 1-240 FPS

#### 🟢 `dashboard.getFps`
获取当前可视化刷新率。

**参数：** 无

**返回值：**
```json
{
  "fps": 60
}
```

**示例：**
```bash
python test_api.py send dashboard.getFps
```

#### 🟢 `dashboard.setTimeRange`
设置可见的绘图时间窗口，单位为秒。

**参数：**
- `seconds`（double）：以秒为单位的可见绘图时间窗口（0.001-300）

**返回值：**
```json
{
  "seconds": 10.0
}
```

**示例：**
```bash
python test_api.py send dashboard.setTimeRange -p seconds=10
```

**注意：**
- 更长的时间窗口可显示更多历史数据，但会增加内存占用
- 绘图基于时间：窗口长度决定保留多久之前的样本
- 影响仪表盘中的所有绘图控件
- 同时以 `project.dashboard.setTimeRange` 形式提供（按项目设置；在项目重新加载后保留）

#### 🟢 `dashboard.getTimeRange`
获取当前可见的绘图时间窗口，单位为秒。

**参数：** 无

**返回值：**
```json
{
  "seconds": 10.0
}
```

**示例：**
```bash
python test_api.py send dashboard.getTimeRange
```

#### 🟢 `project.dashboard.setWidgetTitle`
为具有给定 `uniqueId` 的数据集或分组设置（或清除）显示标题覆盖。

覆盖具有两种作用域之一。不带 `widgetType` 时，它是**实体级**的，该数据集或分组的每个控件都会显示它。带 `widgetType` 时，它是**控件级**的，仅针对该种控件，因此同时显示为 Plot、FFT 和 Waterfall 的数据集可以为每种控件指定各自的名称。控件级优先于实体级，实体级优先于规范标题。

仅影响显示：控件窗口标题栏、冻结模式标题头、绘制的仪表标题（Bar/Gauge/Meter）、任务栏条目和弹出窗口均显示该覆盖标题。CSV/MDF4 导出、`dashboard.getData` 以及所有 `project.*` 响应保持规范标题，因此基于数据集标题的工具不受影响。覆盖标题持久化保存在项目文件的 `widgetDisplay.titles` 下，并在分组/数据集重新排序后保留（以稳定的 `uniqueId` 为键，而非位置索引）。

**参数：**
- `uniqueId`（int）：控件所显示的数据集或分组的稳定 uniqueId
- `title`（string，可选）：显示标题；为空或缺省时清除该覆盖
- `widgetType`（int，可选）：`SerialStudio::DashboardWidget` 枚举值；存在时 = 仅针对该种控件的控件级覆盖

**返回值：**
```json
{
  "uniqueId": 614,
  "title": "Pressure Spectrum",
  "previous": "",
  "canonical": "PT-01-RAW",
  "cleared": false,
  "scope": "widget",
  "widgetType": 7
}
```

**示例：**
```bash
# Rename every widget of the dataset at once (entity-level)
python test_api.py send project.dashboard.setWidgetTitle -p uniqueId=614 -p "title=Chamber Pressure"

# Give only the FFT its own name (widget-level, wins over the entity-level entry)
python test_api.py send project.dashboard.setWidgetTitle -p uniqueId=614 -p widgetType=7 -p "title=Pressure Spectrum"
```

**注意：**
- 需要在已加载项目的 ProjectFile 模式下使用
- 当没有数据集或分组具有给定的 `uniqueId` 时，以 `INVALID_PARAM` 失败
- 所有显示界面实时更新；仪表盘不会重建

#### 🟢 `project.dashboard.getWidgetTitles`
获取每个显示标题覆盖，并附带标注其作用域及其所遮蔽的规范标题。

**参数：** 无

**返回值：**
```json
{
  "titles": [
    { "uniqueId": 614, "title": "Chamber Pressure", "scope": "entity", "canonical": "PT-01-RAW" },
    { "uniqueId": 614, "title": "Pressure Spectrum", "scope": "widget", "widgetType": 7, "canonical": "PT-01-RAW" }
  ],
  "count": 2
}
```

当目标数据集/分组不再存在时，`canonical` 为 `null`（该条目无效且无害）。`widgetType` 仅出现在控件级条目上。

**示例：**
```bash
python test_api.py send project.dashboard.getWidgetTitles
```

#### 🟢 `project.dashboard.setWidgetFreezeTitle`
设置单个控件在仪表盘冻结时的标题显示方式（冻结模式，属扩展功能）。

每个控件通过其 `widgetType`（`SerialStudio::DashboardWidget` 枚举值）加上它所显示的数据集或分组的 `uniqueId` 来寻址，因此同一数据集上的 Bar 和 Gauge 可保持独立的模式。持久化保存在 `widgetDisplay.freezeTitle` 下。

**参数：**
- `widgetType`（int）：控件的 `SerialStudio::DashboardWidget` 枚举值
- `uniqueId`（int）：控件所显示的数据集或分组的稳定 uniqueId
- `mode`（string）：`bar`、`painted`、`both` 或 `hidden`

**模式：**
- `bar`：显示面板式冻结标题头（绘制的仪表标题被抑制，使名称恰好出现一次）；除 Bar、Gauge 和 Meter 外，每个控件的默认模式
- `painted`：标题绘制在仪表盘面上，无冻结标题头；仅对 Bar、Gauge 和 Meter 有效，也是它们的默认模式
- `both`：同时显示面板式冻结标题头和盘面绘制标题；仅对 Bar、Gauge 和 Meter 有效
- `hidden`：冻结时任何地方都不显示标题（盘面无标签）

响应始终携带解析后的模式，而写入控件自身的默认模式会移除其已存储的条目，而不是记录它，因此项目文件只列出偏离默认行为的控件。

**返回值：**
```json
{
  "widgetType": 9,
  "uniqueId": 614,
  "mode": "hidden",
  "previous": "painted"
}
```

**示例：**
```bash
python test_api.py send project.dashboard.setWidgetFreezeTitle -p widgetType=9 -p uniqueId=614 -p mode=hidden
```

**注意：**
- 需要在已加载项目的 ProjectFile 模式下使用
- 仅影响冻结模式；正常模式的界面装饰和标题保持不变

#### 🟢 `dashboard.getData`
获取仪表盘控件计数和最新帧数据。当前值与其某个值标签匹配的数据集，会在 `value` 和 `numericValue`（两者保留数值）旁边携带 `label`（标签文本）。

**参数：** 无

#### 🟢 `dashboard.tailFrames`
返回每个已启用绘图的数据集的最近样本，以时间戳和数值对的形式给出。使用它来检查“数值看起来不对”的问题，而无需轮询 `dashboard.getData`。只返回 plot 标志已开启的数据集；其余数据集可用 `project.dataset.setOption` 打开该标志。

**参数：**
- `count`（int，可选）：每个数据集的样本数，1 到 256，默认 32
- `uniqueIds`（array，可选）：仅返回 uniqueId 或别名在列表中的数据集；无法解析的别名会被跳过

时间轴绘图的条目还携带 `historyBytes`、`retainedRateHz` 和 `exact`（曲线历史被抽稀后变为 false）。

#### 🟢 `dashboard.reprocess`
从最后接收到的数值重新运行每个数据集变换，并将帧重新发布到仪表盘，不产生导出副作用。变换通常仅在设备帧到达时运行，因此在编辑变换后调用此命令。

**参数：** 无

#### 🟢 `dashboard.tick`
强制从当前表格和数据集状态进行渲染，在尚未收到设备帧时合成项目帧结构。与 `dashboard.reprocess` 不同，它在第一个真实帧到达之前即可工作。

**参数：** 无

### 项目管理命令（75）

项目文件与配置管理：

> 项目文件 I/O 以运行时 API 命令形式提供：`project.new`、`project.open` 和 `project.save`（可带可选的 `filePath` 用于无头另存为），以及用于替换内存中模型的 `project.loadJson`。GUI 只是若干入口之一。以编程方式编写项目还可以在内存模型上使用 `project.exportJson`（读取）以及下文文档记载的 `project.group.*`、`project.dataset.*` 和 `project.action.*` 修改器（写入）。`project.workspace.*` 是一个单独注册的命令族（见 `WorkspacesHandler.cpp`）；另见下文的工作区命令。

#### 🟢 `project.getStatus`
获取项目信息。

**返回值：**
```json
{
  "title": "My Project",
  "filePath": "/path/to/project.json",
  "modified": false,
  "groupCount": 3,
  "datasetCount": 12
}
```

#### 🟢 `project.snapshot`
活动项目的组合式读取：一次往返获取标题、数据源、分组 + 数据集、工作区摘要和共享表摘要。优先使用此命令，而不是串联 `project.group.list` / `project.dataset.list` 等。每个层级（顶层、数据源、分组、数据集）都携带一个 `_explanations` 对象，其中包含枚举/位标志字段（`operationMode`、`busType`、`frameDetection`、`frameParserLanguage`、`enabledOptions`、`transformLanguage`）的文字说明以及项目运行形态的一行摘要。

**参数：**
- `verbose`（bool，可选）：为每个数据源包含帧解析器源码和数据源级帧设置（`frameStart`、`frameEnd`、`checksumAlgorithm`、`frameDetection`、`frameParserCode`）。
- `sections`（string 数组，可选）：要包含哪些顶级块：可选 `"sources"`、`"groups"`、`"workspaces"`、`"dataTables"` 中的任意项（默认：全部）。即使省略某个部分，`groupCount`/`datasetCount` 也始终反映整个项目。
- `offset`（int，可选）：返回结果前跳过的分组数（默认 0）；传入上一次响应的 `nextOffset` 可分页遍历大型项目的 `groups` 数组。
- `limit`（int，可选）：最多返回的分组数（默认 0 = 全部）。

**返回值：**
```json
{
  "snapshot": {
    "title": "My Project",
    "pointCount": 512,
    "filePath": "/path/to/project.json",
    "modified": false,
    "sources": [
      {
        "sourceId": 0,
        "title": "Serial Source",
        "busType": 0,
        "frameParserLanguage": 0,
        "frameParserSize": 256,
        "_explanations": {}
      }
    ],
    "groups": [
      {
        "groupId": 0,
        "title": "Sensors",
        "widget": "",
        "datasetCount": 1,
        "datasets": [ { "...": "same shape as project.dataset.list entries" } ],
        "_explanations": {
          "widget": "No group widget (datasets render independently)"
        }
      }
    ],
    "groupCount": 1,
    "datasetCount": 1,
    "workspaces": [
      { "workspaceId": 0, "title": "Default", "widgetCount": 4 }
    ],
    "dataTables": [
      {
        "title": "Calibration",
        "path": "Calibration",
        "registerCount": 6,
        "constantCount": 2,
        "computedCount": 1
      }
    ],
    "operationMode": 1,
    "_explanations": {
      "operationMode": "Project File (full dashboard with parser)",
      "summary": "Project File mode: 1 source(s), 1 group(s), 1 dataset(s), 1 workspace(s), 1 data table(s). Frame parser code is authoritative."
    }
  },
  "hint": "Pass verbose=true to include frame parser source and source-level frame settings. For per-table register details, call project.dataTable.get with the table name.",
  "projectEpoch": 9
}
```
当 `groups` 通过 `offset`/`limit` 分页且还有更多分组时，`snapshot.nextOffset` 携带下一页的偏移量。

#### 🟢 `project.loadJson`
用 JSON 对象替换当前项目，仅在内存中（不关联文件）。该 JSON 必须匹配 `.ssproj` 架构（顶级 `title`、`frameStart`、`frameEnd`、`frameDetection`、`decoder`、`frameParser`、`groups`、`actions` 等）。预制起始模板请优先使用 `project.template.apply`。

**参数：**
- `config`（object）：完整的项目 JSON 文档
- `dryRun`（bool，可选）：若为 `true`，返回 `wouldDiscard`/`wouldApply` 摘要而不实际加载

**返回值：**
```json
{
  "loaded": true,
  "title": "My Project",
  "groupCount": 3,
  "datasetCount": 12
}
```

使用 `dryRun: true` 时，不会加载任何项目，响应改为汇总替换双方的概况：
```json
{
  "dryRun": true,
  "wouldDiscard": {
    "title": "Old Project",
    "groupCount": 3,
    "datasetCount": 12,
    "sourceCount": 1,
    "filePath": "/path/to/old.ssproj",
    "groupTitles": ["Sensors"]
  },
  "wouldApply": {
    "title": "New Project",
    "groupCount": 1,
    "datasetCount": 4,
    "groupTitles": ["Telemetry"],
    "sourceCount": 1
  },
  "warning": "DRY RUN: no project was loaded. wouldDiscard shows what would be lost; wouldApply shows what would replace it. Confirm before re-issuing without dryRun:true."
}
```

**错误：**
- `MISSING_PARAM`：缺少 `config` 参数
- `INVALID_PARAM`：`config` 为空
- `EXECUTION_ERROR`：项目无法从 JSON 加载（验证错误）

#### 🟢 `project.exportJson`
将当前内存中的项目导出为 JSON，使用与磁盘项目文件相同的架构。

**参数：** 无

**返回值：**
```json
{
  "config": {
    "title": "My Project",
    "schemaVersion": "1.0.0",
    "groups": [],
    "actions": [],
    "sources": []
  }
}
```

#### 🟢 `project.setTitle`
重命名项目（仅应用内标题）。不移动或重命名磁盘上的 `.ssproj` 文件；自动保存继续写入现有文件路径。要保存到其他文件，请带 `filePath` 使用 `project.save`。

**参数：**
- `title`（string）：项目标题

**返回值：**
```json
{
  "title": "My Project"
}
```

**错误：**
- `MISSING_PARAM`：缺少 `title` 参数
- `INVALID_PARAM`：`title` 为空

#### 🟢 `project.activate`
将当前内存中的项目加载到 FrameBuilder，使其成为实时的帧解析配置。如果项目没有分组，或既没有数据集也没有图像/画布分组，则失败。

**参数：** 无

**返回值：**
```json
{
  "loaded": true,
  "source": "API",
  "title": "My Project",
  "groupCount": 3,
  "datasetCount": 12
}
```

#### 🟢 `project.validate`
遍历已加载的项目并报告不一致之处：缺失的数据源引用、帧解析器编译错误、空分组、重复的数据集索引及类似问题。在以编程方式构建项目时，请在 `project.save` 之前调用。它运行的编译检查是无副作用的：不产生任何副作用（见“试运行无副作用”一节）。

**参数：** 无

**返回值：**
```json
{
  "ok": true,
  "issues": [
    {
      "level": "warning",
      "location": "group[0]",
      "message": "Group has no datasets; nothing to display"
    }
  ],
  "groupCount": 3,
  "sourceCount": 1,
  "actionCount": 0,
  "issueCount": 1
}
```
`level` 为 `info`、`warning` 或 `error` 之一。当存在任何 `error` 级别的问题时，`ok` 为 `false`。

#### 🟢 `project.template.list`
列出 `project.template.apply` 可用的内置起始项目模板。

**参数：** 无

**返回值：**
```json
{
  "templates": [
    {
      "id": "blank",
      "title": "Blank project",
      "description": "Empty project with one default UART source. Useful as a starting point when the user wants to build from scratch.",
      "file": "blank.json"
    },
    {
      "id": "imu_uart",
      "title": "IMU over UART",
      "description": "Single UART source with a 9-DOF IMU group: accelerometer (X/Y/Z), gyroscope (X/Y/Z), magnetometer (X/Y/Z). Comma-separated frame parser. Plots + accelerometer 3-axis widget.",
      "file": "imu_uart.json"
    }
  ]
}
```
注册了六个模板：`blank`、`imu_uart`、`gps_uart_nmea`、`scope_multichannel_uart`、`telemetry_udp` 和 `mqtt_subscriber`。

#### 🟢 `project.template.apply`
用内置起始模板替换当前项目。丢弃当前项目中任何未保存的状态；应用后自动保存很快会将新模板写入磁盘。

**参数：**
- `templateId`（string）：来自 `project.template.list` 的模板 id（`blank`、`imu_uart`、`gps_uart_nmea`、`scope_multichannel_uart`、`telemetry_udp`、`mqtt_subscriber`）
- `dryRun`（bool，可选）：若为 true，仅汇总该模板而不应用它

**返回值：**
```json
{
  "templateId": "imu_uart",
  "title": "IMU over UART",
  "groupCount": 1,
  "datasetCount": 9
}
```

使用 `dryRun: true` 时，不会替换任何项目；响应改为汇总交换双方的概况：
```json
{
  "dryRun": true,
  "templateId": "imu_uart",
  "wouldDiscard": {
    "title": "My Project",
    "groupCount": 3,
    "datasetCount": 12,
    "sourceCount": 1,
    "filePath": "/path/to/project.json",
    "groupTitles": ["Sensors", "GPS", "Status"]
  },
  "wouldApply": {
    "title": "IMU over UART",
    "groupCount": 1,
    "datasetCount": 9,
    "groupTitles": ["IMU"],
    "sourceCount": 1
  },
  "warning": "DRY RUN: template not applied. wouldDiscard shows what would be lost; wouldApply shows what would replace it. Confirm before re-issuing without dryRun:true."
}
```

**注意：** `mqtt_subscriber` 模板配置 MQTT 订阅者模式的项目。应用它在任何构建中都可工作，但生成的项目只有在配置了 MQTT 连接后才会接收数据，而 MQTT 连接属于（扩展功能）。

#### 🟢 `project.group.add`
添加新分组。

**参数：**
- `title`（string）：分组标题
- `widgetType`（int）：控件类型（0-8）：0=DataGrid，1=Accelerometer，2=Gyroscope，3=GPS，4=MultiPlot，5=NoGroupWidget，6=Plot3D，7=ImageView，8=Painter

#### 🟢 `project.group.delete`
按 id 删除分组。

**参数：**
- `groupId`（int，必填）：要删除的分组 id
- `dryRun`（bool，可选）：若为 true，返回受影响的实体而不提交。无需审批卡片即可自动运行。

**返回值：**
```json
{
  "deleted": {
    "groupId": 0,
    "title": "Sensors",
    "widget": "MultiPlot",
    "datasetCount": 1,
    "datasets": [
      {"datasetId": 0, "uniqueId": 1024, "title": "Temperature"}
    ]
  },
  "renumbered": [
    {"oldGroupId": 1, "newGroupId": 0, "title": "GPS", "datasetCount": 3}
  ],
  "backupPath": "/path/to/backup.ssbak",
  "warnings": [
    "groupId values shifted after deletion; uniqueIds of every dataset in renumbered groups are now stale -- re-read project state before further mutations.",
    "Pre-mutation snapshot saved at backupPath; pass it to assistant.restore to undo."
  ],
  "projectEpoch": 9
}
```
使用 `dryRun: true` 时，响应设置 `"dryRun": true`，省略 `backupPath`，且不写入任何内容。

#### 🟢 `project.group.duplicate`
按 id 复制分组。

**参数：**
- `groupId`（int，必填）：要复制的分组 id

**返回值：**
```json
{
  "groupId": 0,
  "duplicated": true
}
```

#### 🟢 `project.group.update`
按 id 修补分组字段的任意子集。

**参数：**
- `groupId`（int，必填）：目标分组 id
- `title`（string，可选）
- `widget`（string，可选）：分组控件标识符（例如 `"MultiPlot"`）
- `columns`（int，可选）
- `sourceId`（int，可选）
- `painterCode`（string，可选）：与 `project.painter.setCode` 相同，可通过通用修补端点寻址

未知字段会被接受但忽略，并在 `result.warnings[].fields` 中以 `unknown_field` 代码报告。

**返回值：**
```json
{
  "groupId": 0,
  "updated": true
}
```

#### 🟢 `project.group.move`
在项目内重新排序分组。这会为被移动的分组及其跨越的每个分组重新编号 `groupId`。`uniqueId` 是创建时分配的持久 id，不受重新编号影响，因此工作区引用和任何固定了 `uniqueId` 的脚本都能继续不变地工作。传入 `dryRun: true` 可在不提交的情况下预览重新编号。

**参数：**
- `groupId`（int）：要移动的分组 id。
- `newPosition`（int）：新的从 0 开始的位置；会被限制在有效范围内。
- `dryRun`（bool，可选）：若为 true，返回受影响的实体而不提交。无需审批卡片即可自动运行。
- `expectedProjectEpoch`（int，可选）：与 `project.dataset.move` 相同的过期项目检查。

**返回值：**
```json
{
  "oldPosition": 0,
  "newPosition": 1,
  "moved": true,
  "renumbered": [
    {
      "oldGroupId": 1,
      "newGroupId": 0,
      "title": "GPS",
      "datasetCount": 3
    }
  ],
  "warning": "Group reorder renumbers groupId. Dataset uniqueIds and Group.uniqueId stay stable, so workspace refs and xAxisId references survive untouched.",
  "projectEpoch": 9
}
```
使用 `dryRun: true` 时，响应还会设置 `"dryRun": true` 和 `"moved": false`，且不写入任何内容。

**错误：**
- `MISSING_PARAM`：缺少 `groupId` 或 `newPosition` 参数
- `INVALID_PARAM`：`groupId` 超出范围

#### 🟢 `project.search`
跨每种项目实体类型进行不区分大小写的子字符串搜索：数据集（标题、别名、单位）、分组、动作、数据源、工作区和共享表（标题/名称）。返回紧凑的带类型行，绝不返回完整对象。这是在一个大型项目中查找任何内容的起点；使用 `project.dataset.getByUniqueId` / `project.dataset.getByPath` 或 `project.group.get` 深入查看命中项。

**参数：**
- `query`（string，必填）：要查找的子字符串；必须非空
- `type`（string 或 array，可选）：限定为一个或多个 `dataset`、`group`、`action`、`source`、`workspace`、`table`
- `groupId`（int，可选）：仅限此位置分组中的数据集
- `sourceId`（int，可选）：仅限绑定到此数据源的实体
- `offset`（int，可选）：要返回的第一个匹配项（默认 0）
- `limit`（int，可选）：最大行数（默认 20，最大 100）

**返回值：**
```json
{
  "_summary": "3 matches for \"pressure\".",
  "query": "pressure",
  "matchCount": 3,
  "rows": [
    { "type": "group", "groupId": 4, "uniqueId": 614, "title": "Absolute Pressure (psia)", "datasetCount": 8 },
    { "type": "dataset", "uniqueId": 731, "title": "PT-1", "path": "Absolute Pressure (psia)/PT-1", "groupId": 4, "groupTitle": "Absolute Pressure (psia)", "index": 3, "units": "psia", "matchedField": "units" }
  ],
  "window": { "offset": 0, "count": 3, "total": 3 },
  "projectEpoch": 7
}
```

行按类型分组（数据源、分组、数据集、动作、工作区、表），并在每种类型内遵循项目顺序，因此在未改变的项目上用 `offset` 分页是确定性的；当还有更多匹配项时会出现 `nextOffset`。`matchedField` 出现在通过 `alias` 或 `units` 而非标题匹配到的数据集行上。

#### 🟢 `project.group.get`
读取一个分组以及紧凑的逐数据集摘要，而无需拉取整个项目。使用任一 id 空间寻址该分组，切勿同时混用：

**参数：**
- `groupId`（int，可选）：位置 id（0..N-1，重排序时会移动）；`project.group.update` 和数据集 CRUD 接受此 id
- `uniqueId`（int，可选）：稳定的持久 id（稀疏计数器）；工作区控件引用在 `groupId` 键下携带的即此 id
- `offset`（int，可选）：第一个数据集摘要行（默认 0）
- `limit`（int，可选）：数据集摘要最大行数（默认 50，最大 200）

**返回值：**
```json
{
  "groupId": 4,
  "uniqueId": 614,
  "title": "Absolute Pressure (psia)",
  "widget": "",
  "sourceId": 0,
  "datasetCount": 8,
  "datasetSummary": [
    { "datasetId": 0, "uniqueId": 731, "index": 3, "title": "PT-1", "units": "psia" }
  ],
  "window": { "offset": 0, "count": 8, "total": 8 },
  "projectEpoch": 7
}
```

同时传入两个选择器、两个都不传，或传入不匹配任何分组的 id，都会返回明确的错误，其提示会解释这两个 id 空间。

#### 🟢 `project.group.list`
列出所有分组。每个分组行还嵌入了该分组完整的嵌套 `datasets` 数组，因此在数据集密集的分组上单行可能很大；在大型项目上，优先使用 `project.search`（紧凑行）查找分组，并用 `project.group.get` 检查单个分组。行顺序是位置顺序，因此分组的数组位置等于其 `groupId`。

**参数：**
- `offset`（int，可选）：要返回的第一个分组（默认 0）
- `limit`（int，可选）：最多返回的分组数；省略则返回全部

**返回值：**
```json
{
  "groups": [
    {
      "groupId": 0,
      "uniqueId": 12,
      "title": "Sensors",
      "widget": "MultiPlot",
      "datasetCount": 5,
      "datasets": [ "...full dataset objects..." ]
    }
  ],
  "groupCount": 1,
  "window": { "offset": 0, "count": 1, "total": 1 },
  "projectEpoch": 7
}
```

`groupId` 是位置索引（与 `project.group.get` 或 CRUD/更新命令一起使用）；`uniqueId` 是稳定 id。`groupCount` 始终反映整个项目；当 `limit` 对响应分页时，`nextOffset` 给出下一页的偏移量。

#### 🟢 `project.dataset.add`
向分组添加一个数据集。

**参数：**
- `groupId`（int，必填）：要附加数据集的分组
- `options`（int，必填）：数据集选项（位标志 0-127）：1=Plot，2=FFT，4=Bar，8=Gauge，16=Compass，64=Waterfall

**错误：**
- `INVALID_PARAM`：未知的 `groupId`，或控件固定了自身数据集布局的分组（Plot3D、Gyroscope、Accelerometer、GPS Map、输出分组等）。只有普通分组、Multi-Plot 分组、Data Grid 分组和 Bar Panel 分组接受数据集；`project.dataset.addMany` 适用相同规则。

**返回值：**
```json
{
  "groupId": 0,
  "options": 9
}
```

#### 🟢 `project.dataset.addMany`
在一次调用中在一个分组上批量创建多个数据集（1-1024）。

**参数：**
- `groupId`（int）：要附加这些数据集的分组
- `count`（int）：要创建的数据集数量（1-1024）
- `options`（int）：应用于每个新建数据集的可视化位标志（与 `project.dataset.add` 相同的位）：1=Plot，2=FFT，4=Bar，8=Gauge，16=Compass，64=Waterfall
- `titlePattern`（string，可选）：标题模板，例如 `"LED {n}"`。`{n}` 被替换为 `startNumber + i`，`{i}` 被替换为从 0 开始的索引。省略则保留自动生成的标题。
- `startNumber`（int，可选）：首个 `{n}` 值。默认 `1`。
- `startIndex`（int，可选）：要分配的首个解析器槽位索引。默认 `-1`（自动分配下一个空闲槽位）；`0` 使索引保持未设置；`1+` 从该处开始分配连续槽位。

**返回值：**
```json
{
  "groupId": 0,
  "count": 3,
  "created": [
    {"groupId": 0, "datasetId": 4, "title": "LED 1", "index": 5, "uniqueId": "..."},
    {"groupId": 0, "datasetId": 5, "title": "LED 2", "index": 6, "uniqueId": "..."},
    {"groupId": 0, "datasetId": 6, "title": "LED 3", "index": 7, "uniqueId": "..."}
  ]
}
```

#### 🟢 `project.dataset.delete`
按 id 删除数据集。

**参数：**
- `groupId`（int，必填）：所属分组 id
- `datasetId`（int，必填）：分组内的数据集 id
- `dryRun`（bool，可选）：若为 true，返回受影响的实体而不提交。无需审批卡片即可自动运行。

**返回值：**
```json
{
  "deleted": {
    "groupId": 0,
    "groupTitle": "Sensors",
    "datasetId": 0,
    "uniqueId": 1024,
    "title": "Temperature",
    "units": "°C"
  },
  "renumbered": [
    {"groupId": 0, "oldDatasetId": 1, "newDatasetId": 0, "uniqueId": 1025, "title": "Humidity"}
  ],
  "backupPath": "/path/to/backup.ssbak",
  "warnings": [
    "datasetId values in groupId=0 were renumbered; cached uniqueIds for the affected datasets are now stale -- re-read project state before further mutations.",
    "Pre-mutation snapshot saved at backupPath; pass it to assistant.restore to undo."
  ],
  "projectEpoch": 9
}
```
使用 `dryRun: true` 时，响应设置 `"dryRun": true`，省略 `backupPath`，且不写入任何内容。

#### 🟢 `project.dataset.duplicate`
按 id 复制数据集。

**参数：**
- `groupId`（int，必填）：所属分组 id
- `datasetId`（int，必填）：分组内的数据集 id

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 0,
  "duplicated": true
}
```

#### 🟢 `project.dataset.update`
按分组 id 和数据集 id 修补数据集字段的任意子集。将 `transformCode` 修改为非空值属于（扩展功能），在未启用扩展功能时会以 `OPERATION_FAILED` 失败；清空它始终允许。

**参数：**
- `groupId`（int，必填）：目标分组 id
- `datasetId`（int，必填）：目标数据集 id
- `title`、`units`、`widget`（string，可选）：`widget` 是控件标识符字符串（例如 `"bar"`、`"gauge"`）
- `alias`（string，可选）：用于脚本和 API 查找的稳定用户自定义数据集名称。必须在整个项目中唯一；空字符串会清除它
- `graph`、`fft`、`waterfall`（bool，可选）：切换与 `project.dataset.setOption` 相同的标志；需要一次修补多个字段时使用此处的参数
- `index`（int，可选）：从 1 开始的解析器输出槽位（`0` = 未分配）；必须 `>= 0`
- `sourceId`（int，可选）
- `xAxisId`（int，可选），`waterfallYAxis`（int，可选）
- `fftSamples`（int，可选），`fftSamplingRate`（int，可选）
- `fftWindow`（int，可选）：FFT 窗口函数，`0`-`14`（`5` = Blackman-Harris，默认值）；见[控件参考](Widget-Reference.md)中的数据集字段表
- `fftMin`、`fftMax`、`pltMin`、`pltMax`、`wgtMin`、`wgtMax`、`ledHigh`（number，可选）
- `alarmBands`（array，可选）：由 `{min, max, severity, color, label, blink}` 对象组成的数组，`severity` 0-3 分别对应 Info/Ok/Warning/Critical。替换该数据集的整个区间列表。
- `alarmLow`、`alarmHigh`、`alarmEnabled`（可选）：旧版 2 区间简单模式，仅在不存在 `alarmBands` 时使用
- `suppressAlarms`（bool，可选）：保留绘制该数据集的区间，但停止其区间通知、报警点和声音
- `alarmsWhileVisible`（bool，可选）：仅当显示该数据集的控件在屏幕上时（在未最小化的仪表盘窗口的活动标签页上、控件未最小化或关闭、或弹出窗口已打开），该数据集的区间才发送通知、产生报警点并发声；当数值处于某区间内时将其显示出来算作进入该区间，将其隐藏则移除该点。两者都设置时 `suppressAlarms` 优先
- `alarmDeadband`（number，可选，`>= 0`）：以数据集单位表示的滞回；活动区间一直保持到数值离开它的幅度超过该值，且绝不会阻止进入更严重区间的跃迁（0 = 无）
- `alarmDelay`（number，可选，`0` 到 `3600`）：数值在 Warning 或 Critical 区间中必须保持多少秒后该区间才报警；跃迁出区间绝不会被延迟（0 = 无）
- `displayTickCount`（int，可选，限制在 `0..100`）
- `displayFormat`（string，可选）：`""`（自动）、`"0d"` 到 `"3d"`、`"sci"`、`"hex"` 或 `"bin"`。十六进制和二进制渲染四舍五入后的值并带 `0x` / `0b` 前缀；当定点或位域格式声明了 `formatWidth` 时，采用该宽度的二进制补码
- `decimalPoints`（int，可选，限制在 `-1..15`）
- `format`（int，可选）：在变换之前应用的值解码器：`0` 无，`1` 定点，`2` 位域，`3` 缩放。拒绝任何其他值。在计算数据集上，它解码变换的结果
- `formatWidth`（int，可选，限制在 `1..64`），`formatSigned`（bool，可选）：原始整数宽度和二进制补码，用于定点和位域
- `formatFractionBits`（int，可选，限制在 `0..63`）：定点将原始整数除以 `2^N`；除非低于 `formatWidth`，否则拒绝
- `formatBitOffset`（int，可选，限制在 `0..63`），`formatBitWidth`（int，可选，限制在 `1..64`）：位域；当 `formatBitOffset + formatBitWidth` 超过 `formatWidth` 时拒绝
- `formatScale`、`formatOffset`（number，可选）：缩放计算 `raw * formatScale + formatOffset`
- `labels`（array，可选），`labelsDefault`（string，可选）：值标签，同 `project.dataset.setLabels`。格式和标签不属于扩展功能
- `log`（bool，可选）
- `overviewDisplay`（bool，可选），`hideOnDashboard`（bool，可选）
- `transformCode`（string，可选）：每个数据集的值变换源码
- `transformLanguage`（int，可选）：`-1`=继承自数据源，`0`=JavaScript，`1`=Lua
- `virtual`（bool，可选）：当值来自 `transformCode` 而非解析器输出槽位时设为 `true`；不设置时，没有槽位的数据集读取 `channels[index-1]` 并保持为空

任何被应用的字段都会强制重建树，因此受 epoch 门控的仪表盘应用和编辑器重新加载会触发。未知字段会被接受但忽略，并在 `result.warnings[].fields` 中以 `unknown_field` 代码报告。

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 0,
  "updated": true,
  "projectEpoch": 12
}
```
还可能包含 `warnings`（未知字段、过期 epoch）、`warning`（变换语言/代码不匹配）和 `hint`（当设置了 `transformCode` 但 `virtual` 为 `false` 且 `index <= 0` 时）。

#### 🟢 `project.dataset.move`
在分组内重新排序数据集。这会为被移动的数据集及其跨越的每个数据集重新编号 `datasetId`。`uniqueId` 是创建时分配的持久 id，不受重新编号影响，因此工作区引用和任何固定了 `uniqueId` 的脚本都能继续不变地工作。传入 `dryRun: true` 可在不提交的情况下预览重新编号。

**参数：**
- `uniqueId`（int 或 string）：要移动的数据集的 uniqueId。字符串值会作为数据集的别名解析。
- `newPosition`（int）：分组内新的从 0 开始的位置；会被限制在有效范围内。
- `dryRun`（bool，可选）：若为 true，返回受影响的实体而不提交。无需审批卡片即可自动运行。
- `expectedProjectEpoch`（int，可选）：此调用假定为当前值的 `projectEpoch`（来自先前的 `project.snapshot`/列表读取）。当它不再匹配时，响应会携带 `stale_project` 警告，而不是使调用失败。

**返回值：**
```json
{
  "uniqueId": 1024,
  "groupId": 0,
  "oldPosition": 0,
  "newPosition": 2,
  "moved": true,
  "renumbered": [
    {
      "groupId": 0,
      "oldDatasetId": 0,
      "newDatasetId": 2,
      "uniqueId": 1024,
      "title": "Temperature"
    }
  ],
  "warning": "Dataset reorder renumbers datasetId within the group. uniqueId stays stable across reorders, so workspace refs and xAxisId references survive untouched.",
  "projectEpoch": 8
}
```
使用 `dryRun: true` 时，响应还会设置 `"dryRun": true` 和 `"moved": false`，且不写入任何内容。

**错误：**
- `MISSING_PARAM`：缺少 `uniqueId` 或 `newPosition` 参数
- `INVALID_PARAM`：没有数据集具有此 `uniqueId`

#### 🟢 `project.dataset.setOption`
切换单个数据集选项标志。

> **已弃用。** 优先使用 `project.dataset.setOptions`，它一次接收完整位域，并消除单数/复数歧义。保留此命令是为了与现有脚本向后兼容。

**参数：**
- `groupId`（int，必填）：所属分组 id
- `datasetId`（int，必填）：分组内的数据集 id
- `option`（string 或 int，必填）：首选形式是短标识符（`"plot"`、`"fft"`、`"bar"`、`"gauge"`、`"compass"`、`"waterfall"`）。也接受整数 `DatasetOption` 位标志（1、2、4、8、16、32、64）。
- `enabled`（bool，必填）：启用或禁用

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 2,
  "option": 8,
  "optionSlug": "gauge",
  "enabled": true
}
```

#### 🟢 `project.dataset.setOptions`
一次应用多个 `DatasetOption` 标志（`project.dataset.setOption` 的复数形式）。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id
- `options`（array 或 int）：首选形式是短标识符数组，例如 `["plot", "fft", "waterfall"]`。也接受整数位域：1=Plot，2=FFT，4=Bar，8=Gauge，16=Compass，64=Waterfall（扩展功能）。

未出现在 `options` 中的任何标志都会在该数据集上被禁用。Bar/Gauge/Compass 互斥；如果设置了多个，最高位胜出。立即更新分组的 `compatibleWidgetTypes`。注意：这些是 `DatasetOption` 位标志，不是 `DashboardWidget` 枚举值；这些数字与 `project.workspace.addWidget` 的 `widgetType` 并不对应。

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 2,
  "options": 9,
  "optionsSlugs": ["plot", "gauge"]
}
```

#### 🟢 `project.dataset.setVirtual`
切换数据集的虚拟标志。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id
- `virtual`（bool）：将该数据集标记为虚拟（由变换计算得出，在解析器输出数组中没有槽位）

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 2,
  "virtual": true,
  "updated": true
}
```

#### 🟢 `project.dataset.setTransformCode`
设置数据集的逐值变换代码。设置非空代码属于（扩展功能），在未启用扩展功能时会以 `OPERATION_FAILED` 失败；清空它始终允许。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id
- `code`（string）：变换源码（Lua 或 JS，必须与 `language` 匹配）。传入空字符串以清除它。
- `language`（int，可选）：0=JavaScript，1=Lua。省略时，数据集继承数据源的 `frameParserLanguage`（Built-In 数据源继承 Lua）。

如果此数据集仅用于计算（在解析器输出数组中没有槽位），还需通过 `project.dataset.setVirtual` 或 `project.dataset.update` 设置 `virtual: true`。否则该数据集读取到的是空通道数据。变换可以读取任何数据集的 RAW（原始）值，但只能读取在 `project.dataset.getExecutionOrder` 中排在它之前的数据集的 FINAL（最终）值。

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 2,
  "codeLength": 42,
  "language": 1,
  "updated": true
}
```
当省略了 `language` 时，响应还包含 `languageInherited: true` 和一个 `inheritNotice` 字符串。当代码的语法看起来与 `language` 不匹配时，响应包含一个 `warning` 字符串。当 `code` 非空但数据集不是虚拟的且没有解析器槽位（`index <= 0`）时，响应包含一个 `hint` 字符串。

#### 🟢 `project.dataset.transform.dryRun`
针对示例数值编译并运行值变换脚本，而不触及实时项目或任何数据集。无副作用：不产生任何副作用（见“试运行无副作用”一节）。

**参数：**
- `code`（string）：变换源码。必须定义 `transform(value)`。
- `language`（int）：0=JavaScript，1=Lua
- `values`（number|string 数组）：要通过 `transform()` 传递的示例值。每一项可以是数字或字符串。

**返回值：**
```json
{
  "ok": true,
  "outputs": [50.6, "on", null],
  "hint": "outputs[i] is the result of transform(values[i]). null means transform returned a non-finite value -- the live runtime falls back to the raw value in that case."
}
```
如果脚本编译失败或未定义 `transform(value)`，则返回错误响应（而不是 `ok:false`）。

#### 🟢 `project.dataset.getLabels`
获取数据集的值标签。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id

**返回值：**
```json
{
  "groupId": 3,
  "datasetId": 0,
  "labels": [
    {"value": 0, "text": "Park/Neutral"},
    {"value": 255, "text": "Reverse"}
  ],
  "labelsDefault": "",
  "count": 2
}
```
`labels` 按 `value` 排序。`labelsDefault` 是没有条目列出的值所显示的文本；为空时显示数字。

#### 🟢 `project.dataset.setLabels`
原子地替换数据集的值标签。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id
- `labels`（array）：完整替换列表。每个条目：
  - `value`（int）：四舍五入后的数据集数值要与之匹配的整数。非整数的 `value` 会使整个调用以 `INVALID_PARAM` 失败
  - `text`（string）：代替数字显示的文本；文本为空的条目会被丢弃
- `labelsDefault`（string，可选）：未列出值的兜底文本

文本为空的条目和重复已列出值的条目（第一个胜出）会被丢弃并计入 `droppedInvalid`。凡是以文本显示值的地方，匹配的标签会替换它；绘图、报警、导出和每个数值字段保留数字。标签不属于扩展功能。传入空数组可清除所有标签。

**返回值：**
```json
{
  "groupId": 3,
  "datasetId": 0,
  "count": 8,
  "updated": true
}
```

#### 🟢 `project.dataset.getAlarmBands`
获取数据集的彩色报警区间。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 2,
  "alarmBands": [
    {"min": 80, "max": 100, "severity": 3, "color": "#ff0000", "label": "Overheat", "blink": true}
  ],
  "count": 1,
  "rangeMin": 0,
  "rangeMax": 100
}
```
`rangeMin`/`rangeMax` 是数据集的 `wgtMin`/`wgtMax`，返回它们以便调用方在写回前验证区间范围。空项目（未配置区间）返回空的 `alarmBands` 数组。只有当数据集具有 Bar、Gauge 或 Meter 控件（且未在仪表盘上隐藏），或属于 Bar Panel 或 LED Panel 分组时，区间才会被绘制、通知和报警。在任何其他数据集上，它们会被存储但忽略，而此调用仍会返回它们。设置了 `suppressAlarms` 的数据集仍会绘制其区间，但绝不通知或报警；设置了 `alarmsWhileVisible` 的数据集仅在显示它的控件位于屏幕上时报警（`suppressAlarms` 优先）。

#### 🟢 `project.dataset.setAlarmBands`
原子地替换数据集的报警区间数组。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id
- `alarmBands`（array）：完整替换列表。每个条目：
  - `min`（number）：下界（含）
  - `max`（number）：上界（在范围顶端不含）；`max <= min` 的条目会被丢弃
  - `severity`（int）：0=Info，1=OK，2=Warning，3=Critical
  - `color`（string，可选）：`"#rrggbb"` 覆盖；为空/省略时使用该严重程度的主题颜色
  - `label`（string，可选）：区间名称，显示在区间边界通知中
  - `blink`（bool，可选）：区间激活时 LED 面板闪烁该 LED

区间可以有空隙，也可以重叠；渲染时按数组顺序绘制在数值指示器后面。当数值进入区间时，严重度为 Warning 或更高会触发通知和报警点（每数据集 3 秒冷却抑制重复刷屏），无论控件是否在屏幕上。这仅在该数据集的区间适用（见[报警区间](Widget-Reference.md)）且其 `suppressAlarms` 关闭时发生。写入任何其他数据集的区间会被存储但绝不通知或报警，而被抑制的数据集仍会绘制它们。设置了 `alarmsWhileVisible` 的数据集仅在显示它的控件位于屏幕上时报警：显示进入区间算作进入它，隐藏会移除该点，且隐藏期间 `alarms.state` 不为它列出任何点。传入空数组可清除所有报警。

**返回值：**
```json
{
  "groupId": 0,
  "datasetId": 2,
  "count": 1,
  "updated": true
}
```
如果有任何条目因 `max <= min` 被丢弃，响应还包含 `droppedInvalid`，给出被丢弃的条目数。

#### 🟢 `project.dataset.getByPath`
通过 `"Group/Dataset"` 或 `"Source/Group/Dataset"` 标题路径解析数据集（路径段是标题，以 `/` 分隔）。对于人类可读的寻址，优先于 `getByTitle`，因为路径在位置 id（`groupId`/`datasetId`）重新编号后依然有效。

**参数：**
- `path`（string）：`'Group/Dataset'` 或 `'Source/Group/Dataset'`。

**返回值：** 与 `project.dataset.list` 的一个条目相同的对象结构，外加 `groupId`、`groupTitle`、`sourceId`、`uniqueId`、`enabledFeatures`、`enabledOptions`/`enabledOptionsSlugs`、`enabledWidgetTypes`/`enabledWidgetTypesSlugs`、`hasTransform`、`isVirtual` 以及一个 `_explanations` 对象。
```json
{
  "groupId": 0,
  "groupTitle": "Sensors",
  "sourceId": 0,
  "datasetId": 1,
  "uniqueId": 1024,
  "index": 1,
  "title": "Temperature",
  "value": "25.3",
  "units": "°C",
  "widget": "bar",
  "enabledFeatures": "plot, bar",
  "enabledOptions": 3,
  "enabledOptionsSlugs": ["plot", "bar"],
  "hasTransform": false,
  "isVirtual": false
}
```

**错误：**
- `MISSING_PARAM`：缺少 `path` 参数
- `INVALID_PARAM`：`path` 不是 2 或 3 个以 `/` 分隔的段，数据源段（三段路径）不匹配任何数据源标题，或没有匹配的数据集

#### 🟢 `project.dataset.getByTitle`
通过精确标题匹配解析数据集。当同一标题在不同分组或数据源中重复使用时，传入 `sourceId` 和/或 `groupId` 以消除歧义。

**参数：**
- `title`（string）：数据集标题（精确匹配）。
- `sourceId`（int，可选）：将搜索限制在此数据源。
- `groupId`（int，可选）：将搜索限制在此分组。

**返回值：** 与上面的 `project.dataset.getByPath` 相同的对象结构。

**错误：**
- `MISSING_PARAM`：缺少 `title` 参数
- `INVALID_PARAM`：`title` 为空、没有数据集匹配，或标题有歧义（多个匹配）；有歧义的匹配会返回带有 `matches` 数组（完整数据集对象）的 `errorData`，以及一个 `hint`，建议使用 `sourceId`/`groupId` 缩小搜索范围或改用 `getByPath`

#### 🟢 `project.dataset.getByUniqueId`
通过持久化的 `uniqueId` 解析数据集。

**参数：**
- `uniqueId`（int 或 string）：数据集创建时分配的不透明持久句柄；在重排序后保持稳定。从 `project.dataset.list` 或 `project.snapshot` 响应中读取它；切勿自行计算它。字符串值会改为作为数据集的别名解析。

**返回值：** 与上面的 `project.dataset.getByPath` 相同的对象结构。

**错误：**
- `MISSING_PARAM`：缺少 `uniqueId` 参数
- `INVALID_PARAM`：没有数据集具有此 `uniqueId`

#### 🟢 `project.dataset.getExecutionOrder`
返回变换处理期间数据集的执行顺序（即 `FrameBuilder` 遍历分组/数据集的同一顺序）。变换可以读取任何数据集的原始值，但只能读取在此列表中排在它前面的数据集的最终（变换后）值。

**参数：**
- `offset`（int，可选）：要返回的第一个执行位置（默认 0）
- `limit`（int，可选）：最大返回行数；省略则返回全部

**返回值：**
```json
{
  "order": [
    {
      "position": 0,
      "uniqueId": 1024,
      "title": "Temperature",
      "sourceId": 0,
      "groupId": 0,
      "datasetId": 1,
      "hasTransform": false,
      "isVirtual": false,
      "transformLanguage": 0
    }
  ],
  "count": 1,
  "window": { "offset": 0, "count": 1, "total": 1 },
  "_explanations": {
    "summary": "Datasets execute in (group-array, dataset-array) order. A transform may read raw values of ALL datasets via datasetGetRaw(uid), but only final values of datasets EARLIER in this list via datasetGetFinal(uid)."
  },
  "projectEpoch": 7
}
```

#### 🟢 `project.dataset.list`
列出所有数据集。

**参数：**
- `offset`（int，可选）：要返回的第一个数据集（默认 0）
- `limit`（int，可选）：最多返回的数据集数；省略则返回全部

**返回值：**
```json
{
  "datasets": [
    {
      "groupId": 0,
      "groupTitle": "Sensors",
      "index": 0,
      "title": "Temperature",
      "units": "°C",
      "widget": "bar",
      "value": "25.3"
    }
  ],
  "datasetCount": 5,
  "window": { "offset": 0, "count": 5, "total": 5 },
  "projectEpoch": 7
}
```

`datasetCount` 始终反映整个项目；当 `limit` 对响应分页时，`nextOffset` 给出下一页的偏移量。在大型项目上，优先使用 `project.search` 查找数据集，并对该列表分页而不是一次性拉取全部。

#### 🟢 `project.action.add`
添加新动作。

**参数：** 无

#### 🟢 `project.action.delete`
按 id 删除动作。

**参数：**
- `actionId`（int，必填）：要删除的动作 id

**返回值：**
```json
{
  "actionId": 0,
  "deleted": true
}
```

#### 🟢 `project.action.duplicate`
按 id 复制动作。

**参数：**
- `actionId`（int，必填）：要复制的动作 id

**返回值：**
```json
{
  "actionId": 0,
  "duplicated": true
}
```

#### 🟢 `project.action.update`
按 id 修补动作字段。

**参数：**
- `actionId`（int，必填）：目标动作 id
- `title`（string，可选）
- `icon`（string，可选）
- `txData`（string，可选）：要发送的数据
- `eolSequence`（string，可选）：附加到 `txData` 的行尾序列
- `timerMode`（int，可选）：定时器模式枚举
- `timerIntervalMs`（int，可选）
- `repeatCount`（int，可选）
- `sourceId`（int，可选）
- `txEncoding`（int，可选）
- `binaryData`（bool，可选）
- `autoExecuteOnConnect`（bool，可选）
- `checksum`（string，可选）：来自应用注册表的校验和名称（例如 `CRC-16`、`CRC-16-MODBUS`、`CRC-32`；为空 = 无），在 EOL 之后附加到发送的负载上。未知名称会被拒绝，并返回列出有效名称的错误。

未知字段会被接受但忽略，并在 `result.warnings[].fields` 中以 `unknown_field` 代码报告。

**返回值：**
```json
{
  "actionId": 0,
  "updated": true
}
```

#### 🟢 `project.action.list`
列出所有动作。

**返回值：**
```json
{
  "actions": [],
  "actionCount": 0
}
```

#### 🟢 `project.outputWidget.add`
向分组添加输出控件。输出控件附加到分组的输出面板；它们属于仪表盘（扩展功能），但此命令在 GPL 构建中也会运行（控件存储在项目文件中），只是在这些构建中无法渲染为交互控件。

**参数：**
- `groupId`（int）：要添加控件的分组 id
- `type`（int）：OutputWidgetType 枚举：0=Button，1=Slider，2=Toggle，3=TextField，4=Knob

**返回值：**
```json
{
  "groupId": 0,
  "type": 0,
  "added": true
}
```

#### 🟢 `project.outputWidget.delete`
按 id 删除输出控件。

**参数：**
- `groupId`（int）：所属分组 id
- `widgetId`（int）：分组内的控件 id

**返回值：**
```json
{
  "groupId": 0,
  "widgetId": 0,
  "deleted": true
}
```

#### 🟢 `project.outputWidget.duplicate`
按 id 复制输出控件。

**参数：**
- `groupId`（int）：所属分组 id
- `widgetId`（int）：分组内的控件 id

**返回值：**
```json
{
  "groupId": 0,
  "widgetId": 0,
  "duplicated": true
}
```

#### 🟢 `project.outputWidget.get`
按 id 读取输出控件的配置。在重写 `transmitFunction` 之前使用此命令，以保留控件当前的范围和标签。

**参数：**
- `groupId`（int）：所属分组 id
- `widgetId`（int）：分组内的控件 id

**返回值：**
```json
{
  "groupId": 0,
  "widgetId": 0,
  "type": 2,
  "title": "Relay",
  "icon": "toggle-power",
  "monoIcon": false,
  "checkable": false,
  "color": "",
  "size": 1,
  "onLabel": "",
  "offLabel": "",
  "minValue": 0,
  "maxValue": 100,
  "stepSize": 1,
  "initialValue": 0,
  "inputKind": 0,
  "decimals": -1,
  "units": "",
  "quantize": false,
  "sourceId": 0,
  "txEncoding": 0,
  "transmitFunction": "function transmit(value) { return value ? [0x01] : [0x00]; }",
  "stateSource": 0
}
```
`inputKind` 对于文本字段为 0，对于数字字段为 1；`decimals` 为 -1 表示自动。在 `transmit(value)` 运行之前，滑块、旋钮和数字字段会拒绝超出 `minValue` 到 `maxValue` 范围的值，视为超范围。绑定到反馈的控件还会报告 `stateConfirmMs`、`stateOnValue`，以及 `stateDatasetId`（`stateSource` 为 1）或 `stateTable` 和 `stateVariable`（`stateSource` 为 2）。具有回复绑定的控件会报告 `replyTokenDatasetId`、`replyCodeDatasetId`、`replyMessageDatasetId`（设置时）和 `stateConfirmMs`。

#### 🟢 `project.outputWidget.update`
按 id 修补输出控件字段的任意子集。

**参数：**
- `groupId`（int）：目标分组 id
- `widgetId`（int）：分组内目标控件的索引
- `title`（string，可选）：控件标题
- `icon`（string，可选）：图标标识符
- `transmitFunction`（string，可选）：定义 `transmit(value)` 或 `transmit(value, token)` 的 JavaScript 源码，将 UI 状态转换为设备字节。先用 `project.outputWidget.dryRun` 验证。
- `sourceId`（int，可选）：目标数据源/设备 id
- `txEncoding`（int，可选）：字符串负载的文本编码（SerialStudio::TextEncoding 枚举，0=UTF-8）
- `monoIcon`（bool，可选）：使用单色图标样式
- `checkable`（bool，可选）：按钮锁定在开启/关闭状态，并发送 1（开）/ 0（关），而不是在单击时脉冲发送单个值
- `color`（string，可选）：控件填充色的十六进制覆盖；为空时使用分组强调色
- `size`（int，可选）：尺寸等级（0 = 小，1 = 正常，2 = 大，3 = 特大）
- `onLabel`（string，可选）：锁定按钮或开关处于开启时显示的标题
- `offLabel`（string，可选）：锁定按钮或开关处于关闭时显示的标题
- `minValue`（double，可选）：允许的最小值
- `maxValue`（double，可选）：允许的最大值
- `stepSize`（double，可选）：数值递增步长
- `initialValue`（double，可选）：控件初始值
- `inputKind`（int，可选）：文本字段输入类型，0 = 文本，1 = 数字。数字字段会在 `transmit(value)` 之前强制执行 `minValue` 到 `maxValue` 的范围检查
- `decimals`（int，可选）：数值显示的小数位数，-1 = 自动
- `units`（string，可选）：显示在数值旁边的后缀
- `quantize`（bool，可选）：仅限数字字段：在范围检查之前，将输入的值对齐到 `stepSize`（从 `minValue` 起算）
- `stateSource`（int，可选）：控件从何处读取其显示的状态（0 = 无，1 = 数据集，2 = 变量）
- `stateDatasetId`（int，可选）：当 `stateSource` 为 1 时驱动显示的数据集唯一 id
- `stateTable`（string，可选）：当 `stateSource` 为 2 时保存状态变量的数据表
- `stateVariable`（string，可选）：`stateTable` 内的变量
- `stateOnValue`（string，可选）：被读取为开启的值；为空表示任何非零值
- `stateConfirmMs`（int，可选）：在显示状态回退到反馈值之前，一个请求保持未决状态的时间（毫秒）
- `replyTokenDatasetId`（int，可选）：设备回显传递给 `transmit(value, token)` 的令牌所在的数据集唯一 id；-1 = 无
- `replyCodeDatasetId`（int，可选）：携带结果代码的数据集唯一 id（0 表示确认，其他值表示拒绝）；-1 = 无。回复需要令牌和代码两者
- `replyMessageDatasetId`（int，可选）：携带回复文本的数据集唯一 id；-1 = 无

**返回值：**
```json
{
  "groupId": 0,
  "widgetId": 0,
  "updated": true
}
```
无法识别的参数名会被忽略，并作为 `warnings` 数组（`code: "unknown_field"`）报告回来，而不是使命令失败。

#### 🟢 `project.outputWidget.dryRun`
编译输出控件的发送函数，而不触及实时项目。验证脚本能够编译并定义 `transmit(value)`；可选的第二个参数（回复令牌）在试运行中始终为 1。无副作用：不产生任何副作用（见“试运行无副作用”一节）。`transmitFunction` 仅限 JavaScript，并与实时控件一样使用相同的表 API（以及在扩展功能构建中注入的 Modbus/CAN 辅助全局对象）运行。在 `project.outputWidget.update` 之前先在此处验证。

**参数：**
- `code`（string）：发送源码。必须定义 `transmit(value)`
- `inputValue`（string，可选）：用于运行 `transmit()` 的示例值
- `hex`（bool，可选）：将 `inputValue` 视为以空格分隔的十六进制字节。默认 false。

**返回值（编译错误）：**
```json
{
  "ok": false,
  "compileError": "SyntaxError: Expected token `}`",
  "line": 3
}
```

**返回值（已编译，未运行示例）：**
```json
{
  "ok": true,
  "hasTransmit": true,
  "hint": "Compiled and transmit(value) is defined. Pass inputValue (and hex:true for hex byte input) to also execute it and see the produced bytes."
}
```

**返回值（带 `inputValue`）：**
```json
{
  "ok": true,
  "hasTransmit": true,
  "sampleRun": {
    "ok": true,
    "byteCount": 4,
    "outputHex": "01 02 03 04"
  }
}
```
失败的示例运行会报告 `sampleRun.ok: false` 以及 `runtimeError` 和 `line`，而不是 `outputHex`/`byteCount`。

#### 🟢 `project.painter.getCode`
获取分组的 Canvas 控件 JavaScript。

**参数：**
- `groupId`（int，必填）：目标分组 id

**返回值：**
```json
{
  "groupId": 0,
  "code": "function paint(ctx, w, h) { ... }"
}
```

#### 🟢 `project.painter.setCode`
设置分组的 Canvas 控件代码。仅限 JavaScript：Canvas 脚本在 `QJSEngine` 中运行，而不是 Lua。入口点是 `paint(ctx, w, h)`，全局对象包括 `ctx`（2D 画布上下文，类似 QPainter）、`w`、`h`（画布尺寸）、`datasetGetFinal(uid)`/`datasetGetRaw(uid)`，以及可选的无参数 `onFrame()` 回调。设置前请用 `project.painter.dryRun` 验证。Canvas 控件本身属于（扩展功能），但此命令不受扩展功能门控。

**参数：**
- `groupId`（int，必填）：目标分组 id（来自 `project.group.list`）
- `code`（string，必填）：Canvas 控件 JS 源码。替换该分组现有的任何代码。

**返回值：**
```json
{
  "groupId": 0,
  "codeLength": 256
}
```

#### 🟢 `project.painter.dryRun`
编译画布程序，而不触及实时项目或向画布渲染。无副作用：不产生任何副作用（见“试运行无副作用”一节）。

**参数：**
- `code`（string）：Canvas 源码。必须定义 `paint(ctx, w, h)`。

**返回值：**
```json
{
  "ok": true,
  "hasPaint": true,
  "hasOnFrame": false,
  "hint": "Compile + paint() lookup succeeded. Note: dry-run does NOT actually render -- runtime errors inside paint() (out-of-bounds reads, missing moveTo before arc, etc.) only surface when the live widget mounts."
}
```
失败时，`ok` 为 `false`，响应携带 `compileError`（以及引擎报告时的 `line`），而不是 `hasPaint`/`hasOnFrame`/`hint`；这可能是因为脚本编译失败，或者编译成功但未定义 `paint(ctx, w, h)`。

#### 🟢 `project.frameParser.setCode`
设置帧解析器代码。

**参数：**
- `code`（string）：帧解析器源代码
- `language`（int，可选）：0=JavaScript，1=Lua，2=Built-In。传入它以锁定运行时引擎；不匹配会静默导致编译失败。

#### 🟢 `project.frameParser.getCode`
获取帧解析器代码。

**返回值：**
```json
{
  "sourceId": 0,
  "language": 0,
  "code": "function parse(frame) { ... }",
  "codeLength": 256
}
```
Built-In（`language: 2`）数据源还会返回 `template` 和 `params`，且 `code` 携带 JSON 描述符。

#### 🟢 `project.frameParser.getConfig`
获取项目级帧解析器配置（分隔符、校验和、运行模式、帧检测）。

**参数：** 无

**返回值：**
```json
{
  "startSequence": "/*",
  "endSequence": "*/",
  "startSequences": ["/*"],
  "endSequences": ["*/"],
  "checksumAlgorithm": "CRC-16",
  "operationMode": 0,
  "frameDetection": 0
}
```
`startSequence`/`endSequence` 是主（第一个）分隔符；`startSequences`/`endSequences` 列出所有已配置的分隔符。`operationMode` 为 0=ProjectFile，1=ConsoleOnly，2=QuickPlot。`frameDetection` 为 0-4（仅结束分隔符、开始和结束分隔符、无分隔符、仅开始分隔符、固定长度）。

#### 🟢 `project.frameParser.update`
配置帧解析器分隔符、校验和、帧检测和运行模式。

**参数：**
- `sourceId`（int，可选）：数据源索引（默认 0）
- `startSequence`（string，可选）：帧开始分隔符
- `endSequence`（string，可选）：帧结束分隔符
- `checksumAlgorithm`（string，可选）：校验和算法名称
- `frameDetection`（int，可选）：帧检测模式（0-4；4 为固定长度）
- `frameLength`（int，可选）：仅固定长度模式，每帧字节数（1 到 524288）
- `frameHeaderMask`、`frameHeaderValue`、`frameBodyMask`、`frameBodyValue`（int，可选）：仅固定长度模式，头部规则（Header Rule）和主体规则（Body Rule）的字节 0-255；掩码为 0 会禁用其规则
- `operationMode`（int，可选）：运行模式（0-2）

**返回值：**
```json
{
  "updated": true,
  "sourceId": 0
}
```
无论 `sourceId` 是什么，`operationMode` 始终在整个项目范围内应用（通过 `AppState`）。对于 `sourceId: 0`，`startSequence`/`endSequence`/`checksumAlgorithm`/`frameDetection` 是全局帧解析器设置，立即生效，并重置帧读取器。对于非零 `sourceId`，这些相同字段配置存储在该数据源上的按数据源覆盖，而不是全局设置。超出范围的 `frameDetection`/`operationMode` 值会被忽略，而不是被拒绝。

#### 🟢 `project.frameParser.getLanguage`
获取给定数据源的帧解析器使用的脚本语言。

**参数：**
- `sourceId`（int，可选）：数据源标识符（默认 0）

**返回值：**
```json
{
  "sourceId": 0,
  "language": 0
}
```
`language` 为 0=JavaScript，1=Lua，2=Built-In。如果 `sourceId` 不匹配现有数据源，则以 `InvalidParam` 错误失败。

#### 🟢 `project.frameParser.setLanguage`
在 JavaScript、Lua 和 Built-In 帧解析器之间切换数据源。

**参数：**
- `language`（int）：脚本语言：0=JavaScript，1=Lua，2=Built-In
- `sourceId`（int，可选）：数据源标识符（默认 0）

**返回值：**
```json
{
  "sourceId": 0,
  "language": 1
}
```
切换到 JavaScript 或 Lua 会**清空**数据源现有的帧解析器代码：新语言的默认模板会替换它。要保留原代码，请先用 `project.frameParser.getCode` 读取它，切换语言，然后用 `project.frameParser.setCode` 写回翻译后的代码。切换到 Built-In（2）会保留该数据源之前保存的任何模板/参数（如果不存在，则植入默认的 `delimited` 模板），并保持数据源的 JS/Lua 代码完整以备日后往返切换。对于未知的 `sourceId` 或超出范围的 `language`，会以 `InvalidParam` 错误失败。

#### 🟢 `project.frameParser.listTemplates`
列出可用的 Built-In（C++）帧解析器模板。

**参数：** 无

**返回值：**
```json
{
  "templates": [
    {
      "id": "delimited",
      "name": "Delimited",
      "description": "Splits a frame on a separator character."
    }
  ],
  "count": 1
}
```
Built-In 模板无需用户代码即可解析。先用 `project.frameParser.getTemplateSchema` 检查模板的参数，再用 `project.frameParser.setTemplate` 应用它。

#### 🟢 `project.frameParser.getTemplate`
获取数据源的 Built-In 帧解析器配置。

**参数：**
- `sourceId`（int，可选）：数据源索引（默认 0）

**返回值：**
```json
{
  "sourceId": 0,
  "language": 2,
  "template": "delimited",
  "params": {}
}
```
当数据源从未使用过 Built-In 语言时，`template` 为空，`params` 也为空。如果 `sourceId` 不匹配现有数据源，则以 `InvalidParam` 错误失败。

#### 🟢 `project.frameParser.getTemplateSchema`
获取 Built-In 帧解析器模板的参数架构。

**参数：**
- `template`（string）：来自 `project.frameParser.listTemplates` 的模板 id

**返回值：**
```json
{
  "id": "delimited",
  "name": "Delimited",
  "description": "Splits a frame on a separator character.",
  "params": [
    {
      "key": "separator",
      "type": "char",
      "label": "Separator",
      "description": "Character used to split the frame",
      "default": ","
    }
  ]
}
```
参数 `type` 为 `string`、`char`、`int`、`float`、`bool`、`enum` 之一（枚举选项来自 `options[].value`）；数值参数还可能携带 `min`/`max`。对于未知的模板 id，以 `InvalidParam` 错误失败。

#### 🟢 `project.frameParser.setTemplate`
为数据源选择一个 Built-In 帧解析器模板，并将该数据源切换到 Built-In 语言。

**参数：**
- `template`（string）：来自 `project.frameParser.listTemplates` 的模板 id
- `sourceId`（int，可选）：数据源索引（默认 0）
- `params`（object，可选）：模板参数（见 `project.frameParser.getTemplateSchema`）；省略的键使用架构默认值

**返回值：**
```json
{
  "sourceId": 0,
  "language": 2,
  "template": "delimited",
  "params": { "separator": "," }
}
```
参数在变更应用之前会根据模板的架构进行验证。对于未知的模板 id、无效参数或未知的 `sourceId`，会以 `InvalidParam` 错误失败。在应用之前或之后，使用 `project.frameParser.dryRun`（语言 2，JSON 描述符作为 `code`）预览解析输出。

#### 🟢 `project.frameParser.dryCompile`
帧解析器代码的仅编译检查。在不执行解析器的情况下捕获语法错误和“语言不符”的不匹配。无副作用：不产生任何副作用（见“试运行无副作用”一节）。

**参数：**
- `code`（string）：帧解析器源码。
- `language`（int）：0=JavaScript，1=Lua，2=Built-In。

**返回值：**
```json
{
  "ok": false,
  "language": "javascript",
  "error": "Compile failed or parse(frame) is not defined.",
  "warning": "Code looks like Lua but language is set to JavaScript."
}
```
`ok:true` 省略 `error` 和 `warning`。`warning` 仅在 JavaScript/Lua 代码的形态表明它像另一种语言时产生；对于 Built-In（`language: 2`），`error` 则指出期望的 `{"template": id, "params": {...}}` 描述符结构。

#### 🟢 `project.frameParser.dryRun`
针对原始流字节编译并执行帧解析器代码，驱动完整管线（提取、解码器、`parse()`），而不触及实时项目。无副作用：不产生任何副作用（见“试运行无副作用”一节）。

**参数：**
- `code`（string）：帧解析器源码。
- `language`（int）：0=JavaScript，1=Lua。
- `inputBytes`（string，可选）：以 UTF-8 文本表示的原始流字节。对二进制负载有损耗。
- `inputBytesHex`（string，可选）：以宽容空白的十六进制字符串表示的原始流字节。二进制安全。`inputBytes` / `inputBytesHex` 之一为必填，且必须解码为非空字节数组。
- `decoderMethod`（int，可选）：0=PlainText（默认），1=Hexadecimal，2=Base64，3=Binary。Binary 是唯一对非文本协议（COBS、Modbus、自定义二进制）安全的模式。
- `frameDetection`（int，可选）：0=EndDelimiterOnly（默认），1=StartAndEndDelimiter，2=NoDelimiters，3=StartDelimiterOnly，4=FixedLength。
- `frameLength`、`frameHeaderMask`、`frameHeaderValue`、`frameBodyMask`、`frameBodyValue`（int，可选）：固定长度设置，同 `project.frameParser.update`。
- `frameStart`（string，可选）：开始分隔符。当 `hexadecimalDelimiters` 为 true 时为十六进制。
- `frameEnd`（string，可选）：结束分隔符。当 `hexadecimalDelimiters` 为 true 时为十六进制。
- `hexadecimalDelimiters`（bool，可选）：将 `frameStart`/`frameEnd` 解析为十六进制字节。默认值：false。
- `checksumAlgorithm`（string，可选）：用于验证尾部字节的校验和名称。默认值：无。
- `operationMode`（int，可选）：0=ProjectFile（默认；运行解码器 + 解析器），2=QuickPlot（行提取器，自动检测字段分割，绕过解析器）。1=ConsoleOnly 对此命令无效。

**返回值：**
```json
{
  "ok": true,
  "frames": [
    {
      "rawHex": "32 35 2e 33 2c 36 30 0a",
      "rawByteCount": 8,
      "decoderOutput": "25.3,60",
      "decoderIsBinary": false,
      "rows": [["25.3", "60"]],
      "rowCount": 1
    }
  ],
  "frameCount": 1,
  "extractedCount": 1,
  "consumedBytes": 8,
  "remainingBytes": 0,
  "droppedFrames": 0,
  "totalRows": 1,
  "hint": "Bytes flow through extraction (delimiters / detection) -> decoder method -> parser, the same path the live FrameBuilder uses. Pick the Binary decoder for non-text streams (COBS, Modbus, custom binary) -- PlainText / Hex / Base64 route through QString::fromUtf8 and mojibake non-ASCII bytes."
}
```
如果提取、解码或解析器编译/执行失败，则返回错误响应。

#### 🟢 `project.batch`
就自动保存而言原子地运行多个项目变更：所有操作在一个挂起自动保存的窗口下按顺序执行，并在最后统一写入一次保存。当需要超过约 5 个连续变更（重命名、更改类型、重新索引）时，请使用此命令，而不是逐个执行：N 次往返要付出 N 倍延迟和 N 次自动保存/树重建开销。

**参数：**
- `ops`（array，必填）：最多 1024 个 `{command, params}` 对象，按顺序执行。`command` 是已注册的命令名（例如 `project.dataset.update`）；拒绝嵌套 `project.batch`。`params` 是与在该命令顶层传入时完全相同的参数对象。
- `stopOnError`（bool，可选，默认 `false`）：在第一个操作失败时中止批次。默认为尽力而为：无论先前是否失败，都会尝试每个操作。
- `dryRun`（bool，可选，默认 `false`）：预览每个操作而不提交。当任何操作的命令不在感知 dry-run 的集合（`project.dataset.delete`、`project.group.delete`、`project.dataset.move`、`project.group.move`、`project.workspace.delete`、`project.workspace.clearAll`、`project.new`、`project.open`、`project.loadJson`、`project.template.apply`、`project.batch`、`assistant.project.bulkApply`）之内时，会被拒绝。补丁式命令如 `project.dataset.update`、`project.group.update`、`project.action.update` 和 `project.painter.setCode` 不在该集合中，因此将 `dryRun:true` 与它们混合的批次会被直接拒绝。

**非事务性：** 如果后续操作失败，已经应用的操作不会回滚。这是一个挂起保存的包装器，不是数据库事务。

**返回值：**
```json
{
  "results": [
    {"index": 0, "command": "project.dataset.update", "success": true, "result": {}}
  ],
  "total": 1,
  "succeeded": 1,
  "failed": 0,
  "aborted": false,
  "autoSaveMode": "flushed"
}
```
每个结果条目携带 `index`、`command`、`success`，以及 `result`（被包装命令的成功负载）或 `error`（`code`、`message`、可选的 `data`）之一。当 `dryRun` 为 true 时，顶级响应还包含 `"dryRun": true`，`autoSaveMode` 为 `"none"`，并有一条指出未提交任何操作的 `warning`。

`autoSaveMode` 说明编辑是否已到达项目文件：
- `"flushed"`：文件保存了当前项目。
- `"blocked"`：另一个程序更改了该文件，因此未写入任何内容。包含一条 `warning`。调用 `project.save` 覆盖该文件，或用相同路径调用 `project.open` 加载另一个程序的版本并丢弃你的编辑。
- `"unsaved"`：编辑仅在内存中，例如项目尚无文件、被锁定，或包含尚未有人保存的 AI 助手编辑。调用 `project.save` 写入它们。
- `"none"`：试运行。

**示例：**
```json
{
  "ops": [
    {"command": "project.dataset.update", "params": {"groupId": 0, "datasetId": 0, "title": "LED 1", "index": 1}},
    {"command": "project.dataset.update", "params": {"groupId": 0, "datasetId": 1, "title": "LED 2", "index": 2}}
  ]
}
```

#### 🟢 `project.dryRun.endToEnd`
让一个或多个示例帧通过项目的帧解析器，然后按执行顺序应用每个数据集的变换，而不触及实时状态。无副作用：不产生任何副作用（见“试运行无副作用”一节）。

**参数：**
- `sampleFrame`（string，可选）：单个帧主体（无分隔符）。`sampleFrame` / `sampleFrames` 之一为必填。
- `sampleFrames`（string 数组，可选）：多个帧主体，按顺序通过同一个解析器引擎实例运行。
- `sourceId`（int，可选）：用于解析器和数据集变换的数据源索引。默认值：0。
- `code`（string，可选）：帧解析器源码覆盖。默认值：`sourceId` 的实时项目解析器。
- `language`（int，可选）：解析器语言覆盖，0=JavaScript，1=Lua。默认值：实时数据源的语言。
- `verbose`（bool，可选）：在变换后的值旁边包含每行的原始单元格值。默认值：false。

**返回值：**
```json
{
  "ok": true,
  "sourceId": 0,
  "frameCount": 1,
  "frames": [
    {
      "rowCount": 1,
      "rows": [
        {
          "rawCells": ["25.3", "60"],
          "datasets": [
            {
              "uniqueId": 1001,
              "title": "Temperature",
              "groupId": 0,
              "datasetId": 0,
              "index": 1,
              "isVirtual": false,
              "final": 25.3,
              "transformApplied": false
            }
          ]
        }
      ]
    }
  ]
}
```
`rawCells[i]` 对应 `dataset.index = i + 1`。表 API（`tableGet`/`tableSet`/`datasetGetRaw`/`datasetGetFinal`）在表格的临时副本上运行，并使用项目的初始值：写入随试运行一起丢弃，其他数据集读取为它们的初始值。如果一个或多个数据集变换编译失败，响应仍会成功：它们的 `final` 值为 `null`，其 `uniqueId` 列在 `transformCompileFailures` 中，并添加顶级 `warning`。帧解析器编译失败、缺少 `sampleFrame`/`sampleFrames` 或 `sourceId` 超出范围则返回错误响应。

#### 🟢 `project.transformLibrary.get`
读取项目的共享变换库之一：一个代码块，其顶级函数可供该语言的所有数据集变换按名称调用。当项目没有共享库时返回空字符串。参见[数据集变换](Dataset-Transforms.md)中的“共享库”一节。

**参数：**
- `language`（string，可选）：`"lua"`（默认）或 `"js"`

**返回值：**
```json
{"language": "lua", "code": "function rtd(raw, p)\n  return (raw * p.scale + p.offset) / p.r0\nend\n"}
```
对于任何其他 `language`，返回 `INVALID_PARAM`。

#### 🟢 `project.transformLibrary.set`
替换一个共享库。持久化保存在项目文件中（Lua 为 `transformLibrary`，JavaScript 为 `transformLibraryJs`）；该语言的每个变换引擎立即重新编译。加载失败的库会通过问题中心（Problem Center）报告，并且变换在没有它的情况下编译。先用 `project.transformLibrary.dryRun` 验证。空的 `code` 会清除该库。

**参数：**
- `code`（string，必填）：库源码
- `language`（string，可选）：`"lua"`（默认）或 `"js"`

**返回值：**
```json
{"language": "lua", "length": 71}
```

#### 🟢 `project.transformLibrary.dryRun`
在一次性沙盒引擎中加载并运行库源码（带截止时间钩子的 Lua 解释器，或带看门狗的 `QJSEngine`），而不安装它。项目中的任何内容都不会改变。无副作用：不产生任何副作用（见“试运行无副作用”一节）。

**参数：**
- `code`（string，必填）：库源码
- `language`（string，可选）：`"lua"`（默认）或 `"js"`

**返回值：**
```json
{"language": "lua", "valid": false, "error": "[string \"library\"]:3: '=' expected near 'end'"}
```
`error` 仅在 `valid` 为 false 时存在（JavaScript 错误显示为 `Line N: message`）；超出试运行预算的代码块报告 `"library timed out"`。

#### 🟢 `project.new`
重置为空白项目：一个默认 UART 数据源，无分组、数据集、动作或工作区。会丢弃已加载的项目，因此仅在用户要求重新开始时使用。对于特定类型的起点，`project.template.apply` 提供可用的骨架而不是空画布。

**参数：**
- `dryRun`（bool，可选）：返回当前项目持有的内容（`wouldDiscard`）而不清空它

#### 🟢 `project.open`
打开 `.ssproj` 或 `.json` 文件，替换当前项目。当运行模式原为 QuickPlot 或 ConsoleOnly 时，会切换到 ProjectFile。重新打开已经加载的项目是无操作，会保留未保存的编辑，并报告为 `reloaded: false`。

**参数：**
- `filePath`（string）：项目文件的绝对路径
- `dryRun`（bool，可选）：解析文件并返回 `wouldDiscard` 和 `wouldApply`，而不加载它

#### 🟢 `project.save`
将当前项目写入磁盘。AI 助手不会自行写入项目文件：成功的变更型工具调用会创建检查点，而不是保存。

**参数：**
- `filePath`（string，可选）：用于无头另存为的绝对路径。省略则保存到项目现有路径
- `askPath`（bool，可选）：打开保存对话框而不是直接写入

#### 🟢 `project.undo`
撤销最近的一次项目文档变更，无论它来自哪个界面：编辑器 UI、API 还是批次。共享同一个历史记录，一个批次或级联操作作为一个步骤原子地回退。当历史记录为空时，返回 `{"performed": false, "reason": ...}` 而不是错误。加载或创建项目时历史记录清空。

**参数：** 无

#### 🟢 `project.redo`
重放最近撤销的步骤。当没有可重做的内容时，返回 `{"performed": false, "reason": ...}`。撤销之后的任何新变更都会丢弃重做尾部。

**参数：** 无

#### 🟢 `project.dataset.getFFTMarkers`
以数组形式返回数据集的 FFT 频率标记。每个条目携带 `freq`（Hz）、`endFreq`（仅限频段标记）、`label`、`color`（`#rrggbb`，为空则使用主题强调色）以及可选的 `warningDb` / `alarmDb` 显示阈值。回复还携带 `nyquist`（FFT 采样率的一半），以便调用方在写回前验证频率。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id

#### 🟢 `project.dataset.setFFTMarkers`
原子地替换数据集的标记数组。标记同时驱动 FFT 绘图和瀑布图。每个条目需要一个高于 0 的有限 `freq`；无效条目会被丢弃并计入 `droppedInvalid`。高于 `freq` 的 `endFreq` 会使该条目成为频段而不是点标记，而 `warningDb` / `alarmDb` 会针对渲染的频谱求值，顺序颠倒时会交换。传入空数组可清除所有标记。

**参数：**
- `groupId`（int）：所属分组 id
- `datasetId`（int）：分组内的数据集 id
- `fftMarkers`（array）：完整替换标记列表

#### 🟢 `project.dashboard.getTimeRange`
获取可见的绘图时间窗口。`dashboard.getTimeRange` 的别名。

**参数：** 无

#### 🟢 `project.dashboard.setTimeRange`
设置可见的绘图时间窗口。`dashboard.setTimeRange` 的别名；该值按项目设置，并在项目重新加载后保留。

**参数：**
- `seconds`（number）：窗口长度（秒）

### 工作区命令（20）

> `project.workspace.*` 是独立于上文“项目管理”的一组注册命令族
> （`WorkspacesHandler.cpp`）。它管理仪表盘工作区（任务栏标签页）以及固定到其上的
> 小部件磁贴。每个会修改状态的命令都要求 `ProjectFile` 操作模式；`delete`、
> `rename`、`update`、`addWidget` 和 `removeWidget` 还要求先通过
> `project.workspace.setCustomizeMode` 启用 `customizeWorkspaces`。工作区 ID：
> `1000`-`1001` 是自动生成的“概览”/“全部数据”工作区，`1002`-`4999` 是
> 自动生成的按分组/按文件夹划分的工作区，`5000` 及以上是用户创建的工作区。
> `Group.uniqueId`（不是位置数组索引，也不是 `Group.groupId`）是将小部件附加到分组时使用的稳定标识符；它在分组重新排序时绝不会改变。

#### 🟢 `project.workspace.list`
列出所有工作区及其小部件数量。

**参数：** 无

**返回值：**
```json
{
  "workspaces": [
    {"id": 1000, "title": "Overview", "icon": "qrc:/icons/panes/overview.svg", "description": "", "widgetCount": 4}
  ],
  "count": 1,
  "customizeEnabled": false
}
```

#### 🟢 `project.workspace.get`
返回单个工作区的小部件引用列表。

**参数：**
- `id` (int, 必填): 工作区 ID

**返回值：**
```json
{
  "id": 1000,
  "title": "Overview",
  "icon": "qrc:/icons/panes/overview.svg",
  "description": "",
  "widgets": [
    {
      "widgetType": 9,
      "widgetTypeSlug": "plot",
      "groupId": 1024,
      "relativeIndex": 0,
      "widgetId": "ws1000:plot:g1024:0"
    }
  ]
}
```
如果 `id` 不匹配任何当前存在的工作区，则返回 `INVALID_PARAM`。

#### 🟢 `project.workspace.add`
创建一个新工作区。需要 `ProjectFile` 模式。

**参数：**
- `title` (string, optional, default `"Workspace"`): 工作区标题

**返回值：**
```json
{
  "id": 5000,
  "title": "Workspace",
  "added": true
}
```

#### 🟢 `project.workspace.delete`
按 ID 删除工作区。需要 `ProjectFile` 模式并启用 `customizeWorkspaces`（参见 `project.workspace.setCustomizeMode`）。

**参数：**
- `id` (int, 必填): 工作区 ID
- `dryRun` (bool, 可选): 如果为 true，返回将被移除的工作区及其 widgetCount，但不实际执行。无需审批卡片即可自动运行。

**返回值：**
```json
{
  "id": 5000,
  "deleted": true,
  "workspace": {"id": 5000, "title": "My Layout", "widgetCount": 3}
}
```
当 `dryRun: true` 时，响应会增加 `"dryRun": true` 和一个 `warning`，并将
`"deleted": false`，不会写入任何内容。

#### 🟢 `project.workspace.clearAll`
在一次调用中清空所有工作区。强制开启 `customizeWorkspaces` 并留下空列表。请用它替代循环调用 `project.workspace.delete`：只需一张审批卡片、一次自动保存刷盘。之后可调用 `project.workspace.autoGenerate` 恢复默认的“概览”/“全部数据”/按分组布局，或调用 `project.workspace.add` + `addWidget` 构建自定义布局。需要 `ProjectFile` 模式；不要求 `customizeWorkspaces` 事先已开启。

**参数：**
- `dryRun` (bool, 可选): 如果为 true，返回将被清空的工作区列表。无需审批卡片即可自动运行。

**返回值：**
```json
{
  "cleared": 3,
  "remaining": 0,
  "deleted": [
    {"id": 1000, "title": "Overview", "widgetCount": 4}
  ],
  "hint": "All workspaces removed; customize mode is on. Call project.workspace.autoGenerate to recreate the default Overview/AllData/per-group layout, or build a custom layout with project.workspace.add + project.workspace.addWidget."
}
```
当 `dryRun: true` 时，响应改为携带 `"dryRun": true`、`"cleared": 0`、`"remaining"`（未改变的工作区数量），并以 `"wouldDelete"` 代替 `"deleted"`。

#### 🟢 `project.workspace.rename`
重命名工作区。需要 `ProjectFile` 模式并启用 `customizeWorkspaces`。

**参数：**
- `id` (int, 必填): 工作区 ID
- `title` (string, 必填): 新的工作区标题（不能为空或纯空白字符）

**返回值：**
```json
{
  "id": 5000,
  "title": "New Title",
  "renamed": true
}
```

#### 🟢 `project.workspace.update`
更新工作区的 `title`、`icon` 和/或 `description`。需要 `ProjectFile` 模式并启用 `customizeWorkspaces`。至少需要一个可选字段。

**参数：**
- `id` (int, 必填): 工作区 ID
- `title` (string, 可选): 新标题（不能为空或纯空白字符）
- `icon` (string, 可选): 新图标路径，例如 `"qrc:/icons/panes/overview.svg"`
- `description` (string, 可选): 自由文本的用途/受众说明

**返回值：**
```json
{
  "id": 5000,
  "title": "New Title",
  "updated": true
}
```
只有已设置的字段才会与 `id` 和 `updated` 一起回显。

#### 🟢 `project.workspace.reorder`
在任务栏中重新排序用户定义的工作区（`id >= 5000`）。系统工作区（自动生成的，ID 为 `1000`-`4999`）保持原有位置。需要 `ProjectFile` 模式。

**参数：**
- `workspaceIds` (array of int, 必填): 所有当前用户工作区 ID（`>= 5000`），按期望的顺序排列。必须与当前用户工作区的集合完全匹配；为避免静默数据损坏，部分重排会被拒绝。

**返回值：**
```json
{
  "ok": true,
  "newOrder": [5001, 5000, 5002]
}
```
如果任何 ID 小于 5000，或者 ID 集合与当前用户工作区不完全匹配，则返回 `INVALID_PARAM`。

#### 🟢 `project.workspace.autoGenerate`
将合成的“概览”/“全部数据”/按分组工作区物化为自定义集合。如果已经是自定义状态，则为无操作。需要 `ProjectFile` 模式。

**参数：** 无

**返回值：**
```json
{
  "firstWorkspaceId": 1000,
  "generated": true
}
```
当项目已经处于自定义状态时，`generated` 为 `false`，`firstWorkspaceId` 为 `-1`（无操作）。

#### 🟢 `project.workspace.getCustomizeMode`
返回 `customizeWorkspaces` 标志的状态。

**参数：** 无

**返回值：**
```json
{
  "enabled": false
}
```

#### 🟢 `project.workspace.setCustomizeMode`
切换 `customizeWorkspaces` 标志。需要 `ProjectFile` 模式。大多数其他 `project.workspace.*` 修改命令都要求此标志先为 `true`。

**参数：**
- `enabled` (bool, 必填)：启用（true）或禁用（false）

**返回值：**
```json
{
  "enabled": true,
  "updated": true
}
```

#### 🟢 `project.workspace.addWidget`
将小部件磁贴固定到工作区：该磁贴渲染由给定 `groupId` 数据提供的、指定 `widgetType` 的仪表盘小部件。需要 `ProjectFile` 模式并启用 `customizeWorkspaces`。调用此命令前，请先调用 `project.group.list`（获取 `groupId` 和 `compatibleWidgetTypes`）以及 `project.workspace.list`（获取 `workspaceId`）。

**参数：**
- `workspaceId` (int, 必填)：来自 `project.workspace.list` 的工作区 ID
- `groupId` (int, 必填)：来自 `project.group.list` 的 `Group.uniqueId`（跨重排保持稳定），不是位置数组索引，也不是 `Group.groupId`
- `widgetType` (string 或 int, 必填)：小部件类型。推荐形式是字符串别名：`"plot"`、`"fft"`、`"bar"`、`"gauge"`、`"compass"`、`"datagrid"`、`"multiplot"`、`"accelerometer"`、`"gyroscope"`、`"gps"`、`"plot3d"`、`"imageview"`（扩展功能）、`"output-panel"`（扩展功能）、`"notification-log"`（扩展功能）、`"waterfall"`（扩展功能）、`"painter"`（扩展功能）。为向后兼容，也接受整数形式的 `DashboardWidget` 枚举。
- `datasetId` (int, 可选)：对于按数据集划分的小部件（plot/fft/bar/gauge/meter/compass/waterfall），将磁贴固定到 `groupId` 内的此数据集。省略时，使用分组内第一个启用了匹配选项的数据集。对于分组级小部件会被忽略。
- `relativeIndex` (int, 可选，不推荐)：项目中此类型所有小部件的全局仪表盘级索引。省略它，命令会根据 `groupId`（以及按数据集小部件的 `datasetId`）计算正确的索引。

**返回值：**
```json
{
  "workspaceId": 5000,
  "widgetType": 9,
  "widgetTypeSlug": "plot",
  "groupId": 1024,
  "relativeIndex": 0,
  "relativeIndexAutoAssigned": true,
  "widgetId": "ws5000:plot:g1024:0",
  "added": true
}
```
当提供了 `datasetId` 时，`datasetId` 和 `datasetUniqueId` 会被回显。磁贴按标识存储（`groupId` 加上 `datasetUniqueId`），每当分组被添加、删除或重排时，`relativeIndex` 都会从中重新推导，因此保存的工作区始终指向同一数据集。`widgetId` 是传递给 `project.workspace.removeWidget` 的不透明标识符。如果工作区或分组不存在、`widgetType` 未知或为哨兵值（`0`=Terminal、`17`=NoWidget）、`widgetType` 不在分组的 `compatibleWidgetTypes` 中，或者 `datasetId` 不在 `groupId` 内，则返回 `INVALID_PARAM`。

#### 🟢 `project.workspace.removeWidget`
从工作区分离一个小部件引用。需要 `ProjectFile` 模式并启用 `customizeWorkspaces`。

**参数：**
- `widgetId` (string, 可选)：形式为 `"ws<workspaceId>:<slug>:g<groupId>:<relativeIndex>"` 的不透明标识符（由 `project.workspace.addWidget` 和 `project.workspace.get` 返回）。提供 `widgetId` 或下面全部四个元组字段之一即可。
- `workspaceId` (int, 可选)：工作区 ID（元组形式）
- `widgetType` (string 或 int, 可选)：`DashboardWidget` 别名或枚举（元组形式）
- `groupId` (int, 可选)：源分组的 `Group.uniqueId`（元组形式）
- `relativeIndex` (int, 可选)：小部件相对索引（元组形式）

**返回值：**
```json
{
  "workspaceId": 5000,
  "widgetType": 9,
  "widgetTypeSlug": "plot",
  "groupId": 1024,
  "relativeIndex": 0,
  "widgetId": "ws5000:plot:g1024:0",
  "removed": true
}
```
对于格式错误的 `widgetId` 返回 `INVALID_PARAM`；如果既未提供 `widgetId` 也未提供完整元组，则返回 `MISSING_PARAM`。

#### 🟢 `project.workspace.validate`
遍历工作区小部件引用，报告孤立引用（分组/数据集/widgetType 组合已不存在）以及未固定到任何工作区的分组。只读：不修改项目状态，也不切换 `customizeWorkspaces`，且不要求 `ProjectFile` 模式。可搭配 `project.workspace.cleanup` 进行修复。

**参数：**
- `workspaceId` (int, 可选)：将验证范围限制为单个工作区；省略则验证所有工作区

**返回值：**
```json
{
  "ok": true,
  "issues": [],
  "workspaceCount": 3,
  "orphanedCount": 0,
  "unreferencedGroups": [],
  "issueCount": 0
}
```
`issues` 中的每个条目包含 `level`（孤立引用为 `"error"`，未引用的分组为 `"warning"`）、`location` 和 `message`；孤立条目还包含 `workspaceId`、`widgetType`、`widgetTypeSlug`、`groupId`、`relativeIndex` 和 `widgetId`。`unreferencedGroups`（仅在省略 `workspaceId` 时检查）在验证范围限定为单个工作区时会跳过。

#### 🟢 `project.workspace.cleanup`
删除不再能解析为现有分组/数据集/widgetType 的工作区小部件引用。范围仅限孤立引用：不会触碰分组仍然存在但 `compatibleWidgetTypes` 已改变的引用。除非 `dryRun` 为 true，否则需要 `ProjectFile` 模式。

**参数：**
- `workspaceId` (int, 可选)：将清理范围限制为单个工作区
- `dryRun` (bool, 可选，默认 `false`)：报告将被移除的内容而不修改状态

**返回值：**
```json
{
  "ok": true,
  "dryRun": false,
  "removed": 2,
  "removedRefs": [
    {
      "workspaceId": 5000,
      "widgetType": 9,
      "widgetTypeSlug": "plot",
      "groupId": 1024,
      "relativeIndex": 0,
      "widgetId": "ws5000:plot:g1024:0"
    }
  ]
}
```
当 `dryRun` 为 true 时，`removed` 是 `removedRefs` 的数量，且不写入任何内容。

#### 🟢 `project.workspace.profile.list`
列出项目的工作区配置文件（工作区文件夹和工作区的命名子集，参见[项目编辑器](Project-Editor.md)中的“工作区配置文件”）以及当前激活的配置文件。当显示所有工作区时，`activeProfile` 为 `-1`。

**参数：** 无

**返回值：**
```json
{
  "profiles": [
    {"profileId": 1, "title": "Engine A", "folderIds": [3, 4], "workspaceIds": [5002]},
    {"profileId": 2, "title": "Engine B", "folderIds": [3, 6], "workspaceIds": []}
  ],
  "activeProfile": 1
}
```

#### 🟢 `project.workspace.profile.add`
添加一个空的配置文件。需要 `ProjectFile` 模式。使用 `project.workspace.profile.update` 填充内容。

**参数：**
- `title` (string, 必填)：配置文件标题。标题不强制唯一；但应保持唯一，因为 `select{title}` 和 `--profile` 按标题匹配

**返回值：**
```json
{"profileId": 3, "title": "Engine C", "added": true}
```

#### 🟢 `project.workspace.profile.update`
编辑配置文件的标题和/或它显示的文件夹与工作区。需要 `ProjectFile` 模式。列出的文件夹会显示其整个子树；每个 ID 数组都会替换存储的列表，因此请发送完整集合。

**参数：**
- `profileId` (int, 必填)：来自 `project.workspace.profile.list` 的配置文件 ID
- `title` (string, 可选)：新标题
- `folderIds` (array of int, 可选)：配置文件显示的工作区文件夹 ID
- `workspaceIds` (array of int, 可选)：配置文件显示的单个工作区 ID

**返回值：**
```json
{"profileId": 3, "title": "Engine C", "folderIds": [3, 8], "workspaceIds": [], "updated": true}
```
当配置文件不存在时返回 `INVALID_PARAM`。

#### 🟢 `project.workspace.profile.remove`
删除一个配置文件。需要 `ProjectFile` 模式。如果删除的是当前激活的配置文件，则会重新显示所有工作区。

**参数：**
- `profileId` (int, 必填)：配置文件 ID

**返回值：**
```json
{"profileId": 3, "removed": true}
```

#### 🟢 `project.workspace.profile.select`
在仪表盘上仅显示一个配置文件的工作区。运行时状态：在本机上按项目文件记忆，不写入项目。启动时也可以通过 `--profile <title>` 进行相同的选择（[命令行界面](Command-Line-Interface.md)）。

**参数：**
- `profileId` (int, 可选)：配置文件 ID，`-1` 显示所有工作区
- `title` (string, 可选)：配置文件标题；当与 `profileId` 同时给出时优先生效，空标题显示所有工作区

**返回值：**
```json
{"activeProfile": 1, "selected": true}
```
当 ID 和标题都不匹配任何配置文件时返回 `INVALID_PARAM`。

### 问题命令（3）

只读诊断。Serial Studio 对已加载的项目、实时链路计数器以及解析器/转换脚本运行一组检查器，并将结果维护为常驻列表：发现项会一直保留到其成因被修复，然后在下一次运行中消失。当仪表盘空白、小部件一直为空或数值看起来不对时，从这里开始排查。应用内查看同一列表的界面是[问题中心](Problem-Center.md)窗口。

每个发现项包含：

| 字段 | 含义 |
|-------|---------|
| `severity` | `info`、`warning` 或 `error` |
| `checkerId` | 产生该发现项的检查器（见 `problems.listCheckers`） |
| `code` | 该状况的稳定标识符，例如 `duplicate-frame-index` |
| `title` | 单行摘要 |
| `explanation` | 一两句话说明具体原因 |
| `remedy` | 需要修改什么来修复（可能为空） |
| `entityUniqueId` | 需要修复的项目实体，没有则为 `-1` |
| `jump` | `dataset`、`group`、`action`、`source` 或空 |

#### 🟢 `problems.list`
列出当前报告的诊断发现项。

**参数：**
- `severity` (string, 可选)：仅返回 `info`、`warning` 或 `error` 发现项
- `checkerId` (string, 可选)：仅返回来自此检查器的发现项
- `limit` (int, 可选)：返回的最大发现项数量（默认 50，最大 200）

**返回值：**
```json
{
  "findings": [
    {
      "severity": "warning",
      "checkerId": "project.frame-index",
      "code": "duplicate-frame-index",
      "title": "Two datasets share a frame index",
      "explanation": "\"Altitude\" and \"Speed\" both read frame index 2 of the same source, so they will always show the same value.",
      "remedy": "Give one of them the frame index of its own value, or delete the duplicate if the repetition is intentional.",
      "entityUniqueId": 1025,
      "jump": "dataset"
    }
  ],
  "counts": {"info": 0, "warning": 1, "error": 0},
  "total": 1,
  "matchCount": 1,
  "lastRun": "14:03:11"
}
```

`total` 和 `counts` 描述整个列表；`matchCount` 是匹配过滤条件的发现项数量，当 `limit` 截断结果时，它可能大于实际返回的数量。

**示例：**
```bash
python test_api.py send problems.list -p severity=error
```

#### 🟢 `problems.run`
重新运行所有已注册的检查器，并以与 `problems.list` 相同的结构返回刷新后的列表。编辑后可用它确认某个发现项已消除。检查器只读取项目、链路计数器和脚本引擎，不会修改任何内容。

**参数：** 无

**示例：**
```bash
python test_api.py send problems.run
```

#### 🟢 `problems.listCheckers`
列出已注册的检查器及各自响应的触发器。

**参数：** 无

**返回值：**
```json
{
  "checkers": [
    {"id": "project.frame-index", "triggers": ["projectChanged", "onDemand"]},
    {"id": "link.statistics", "triggers": ["linkSample", "onDemand"]}
  ],
  "total": 2
}
```

`projectChanged` 在项目加载、编辑和保存时运行；`linkSample` 在共享的 1 Hz 诊断节拍上运行；`onDemand` 仅通过 `problems.run` 运行。

### 诊断命令（2）

连接自检：检查本机是否具备建立连接的条件。当连接失败、“连接”按钮无反应，或在插入任何设备之前运行它们。检查绝不会打开数据链路、更改设置或执行修复。当修复方法是 shell 命令时，命令会原样打印出来供你运行。

检查分为两类：

| 类别 | 覆盖范围 | 耗时 |
|-------|----------------|--------|
| 即时检查 | 串口与设备节点权限、蓝牙适配器电源与权限、音频后端与输入设备、主机/端口配置 | 在 `diagnostics.run` 返回前完成 |
| 探测检查 | 主机名解析，以及向配置的网络或 MQTT 端点发起有界超时的 TCP 连接 | 在后台完成，时间不超过 `estimatedMs` |

由于一次运行可能比发起它的调用持续更久，`diagnostics.run` 会立即确认，你需要轮询 `diagnostics.status`。发现项本身通过 `problems.list` 读取，并按 `checkerId` 过滤：`diagnostics.serial`、`diagnostics.bluetooth`、`diagnostics.network`、`diagnostics.broker` 或 `diagnostics.audio`。`broker` 和 `audio` 仅存在于包含扩展功能的构建中。

#### 🟢 `diagnostics.run`
启动一次诊断运行并返回已经完成的即时检查结果。

**参数：**
- `bus` (string, 可选)：仅检查 `serial`、`bluetooth`、`network`、`broker` 或 `audio`。省略表示此构建支持的所有总线。未知或不支持的别名会返回 `INVALID_PARAM`，并指出有效取值。

**返回值：**
```json
{
  "started": true,
  "running": true,
  "buses": ["serial", "bluetooth", "network"],
  "probing": ["network"],
  "instant": [
    {
      "bus": "serial",
      "verdict": "failure",
      "code": "port-not-writable",
      "title": "The serial port cannot be opened by this account",
      "explanation": "/dev/ttyUSB0 belongs to the group dialout, and the account alex is not a member of it.",
      "remedy": "Run sudo usermod -aG dialout alex, then log out and back in."
    }
  ],
  "estimatedMs": 5000,
  "hint": "..."
}
```

如果请求的范围没有探测工作，`running` 为 false；`probing` 列出仍在进行中的总线；`estimatedMs` 是所启动范围声明的最坏情况耗时。`verdict` 为 `pass`、`info`、`warning` 或 `failure`。

**示例：**
```bash
python test_api.py send diagnostics.run -p bus=serial
```

#### 🟢 `diagnostics.status`
报告一次运行是否仍在探测，以及当前累计的结果汇总。

**参数：** 无

**返回值：**
```json
{
  "running": false,
  "lastRun": "14:03:11",
  "buses": ["serial", "bluetooth", "network"],
  "counts": {"info": 0, "warning": 1, "failure": 1},
  "hint": "..."
}
```

`running` 为 false 表示所有探测均已结束。在 `diagnostics.run` 之后轮询此命令，然后用 `problems.list` 读取发现项。

**示例：**
```bash
python test_api.py send diagnostics.status
```

### 数据源命令（9）

项目中的每条数据链路对应一个数据源。这些命令枚举数据源、修补其组帧设置和驱动属性，并承载按数据源划分的帧解析器。添加、删除和更新数据源属于扩展功能，因为拥有多个数据源的项目属于扩展功能；每个只读命令在所有构建中都可用。参见[项目编辑器](Project-Editor.md)。

#### 🟢 `project.source.list`
列出项目中的每个数据源，包含其 ID、标题、总线类型、组帧字段和 `noDataTimeout`（秒，关闭无数据报警时为 `0`）。

**参数：** 无

#### 🟢 `project.source.getConfig`
获取一个数据源的完整配置：标题、总线类型、帧检测、分隔符、校验和与解码器。

**参数：**
- `sourceId` (int)：数据源 ID

#### 🟢 `project.source.getFrameParserCode`
获取该数据源的 JavaScript 帧解析器。

**参数：**
- `sourceId` (int)：数据源 ID

#### 🟢 `project.source.setFrameParserCode`
替换该数据源的 JavaScript 帧解析器。

**参数：**
- `sourceId` (int)：数据源 ID
- `code` (string)：JavaScript 帧解析器源代码

#### 🟢 `project.source.setProperty`
按驱动发布的键名，设置数据源上的一个驱动连接属性。

**参数：**
- `sourceId` (int)：数据源 ID
- `key` (string)：驱动属性键
- `value` (string|int|bool)：新值

#### 🟢 `project.source.setProperties`
在一次调用中设置多个驱动属性。

**参数：**
- `sourceId` (int)：数据源 ID
- `settings` (object)：以键/值对表示的驱动属性

#### 🔵 `project.source.add`
追加一个新数据源。返回其 `sourceId`。属于扩展功能，在 GPL 构建中返回 `COMMERCIAL_REQUIRED`。

**参数：** 无

#### 🔵 `project.source.delete`
删除一个数据源及其下归档的所有内容。数据源 `0` 不能删除。

**参数：**
- `sourceId` (int)：数据源 ID（>= 1）

#### 🔵 `project.source.update`
修补数据源字段。只传需要更改的字段。

**参数：**
- `sourceId` (int)：数据源 ID
- `title`、`busType`、`frameStart`、`frameEnd`、`checksumAlgorithm`、`frameDetection` (0-4)、`frameLength`、`frameHeaderMask`、`frameHeaderValue`、`frameBodyMask`、`frameBodyValue`、`decoderMethod`、`hexadecimalDelimiters`（可选）：要更改的字段
- `noDataTimeout` (number, 可选, `0` 到 `86400`)：在打开的连接上静默多少秒后触发该数据源的无数据报警点；`0` 将其关闭。超出范围的值会被拒绝。项目文件仅在该值大于零时存储此键，因此在免费构建中可在项目编辑器或项目 JSON 中设置它。参见[无数据报警](Aural-Alerts.md)。

### 数据表命令（13）

数据表保存项目的变量（Variables）：解析器、转换、控制脚本和输出小部件共享的命名值。`*Register` 命令编辑表的**定义**（存在哪些变量，保存在项目中）；值命令读取和写入**实时运行时存储**，不改动磁盘上的任何内容。每个值命令都对应一个脚本全局函数，因此 API 和脚本看到的是同一个存储。参见[数据表](Variables.md)。

位于文件夹内的表，可以用其裸名称或以 `/` 连接的完整路径来寻址。

#### 🟢 `project.dataTable.list`
列出每个表及其裸 `name`、完整 `path` 和 `registerCount`。

**参数：** 无

#### 🟢 `project.dataTable.get`
返回一个表的变量列表。

**参数：**
- `name` (string)：表名或完整文件夹路径

#### 🟢 `project.dataTable.add`
创建一个空表。重名会自动唯一化。属于扩展功能；否则失败并返回 `OPERATION_FAILED`。

**参数：**
- `name` (string, 可选)：期望的表名（默认 `Shared Table`）

#### 🟢 `project.dataTable.rename`
重命名一个表。属于扩展功能；否则失败并返回 `OPERATION_FAILED`。

**参数：**
- `oldName` (string)：当前表名
- `newName` (string)：新表名

#### 🟢 `project.dataTable.delete`
删除一个表及其所有变量。

**参数：**
- `name` (string)：表名
- `dryRun` (bool, 可选)：返回将被删除的内容而不实际提交

#### 🟢 `project.dataTable.addRegister`
向表追加一个变量。属于扩展功能；否则失败并返回 `OPERATION_FAILED`。

**参数：**
- `table` (string)：所属表名
- `name` (string)：变量名
- `computed` (bool, 可选)：计算变量（默认）或常量
- `defaultValue` (number|string, 可选)：初始值（默认 `0`）

#### 🟢 `project.dataTable.updateRegister`
更新变量的名称、类型或默认值。属于扩展功能；否则失败并返回 `OPERATION_FAILED`。

**参数：**
- `table` (string)：所属表名
- `name` (string)：当前变量名
- `newName` (string, 可选)：新变量名
- `computed` (bool, 可选)：切换为计算变量（true）或常量
- `defaultValue` (number|string, 可选)：新的默认值

#### 🟢 `project.dataTable.deleteRegister`
删除一个变量。

**参数：**
- `table` (string)：所属表名
- `name` (string)：变量名
- `dryRun` (bool, 可选)：返回将被删除的内容而不实际提交

#### 🟢 `project.dataTable.getValue`
读取变量的实时运行时值。与解析器/转换脚本中的 `tableGet()` 使用同一存储。

**参数：**
- `table` (string)：表名
- `name` (string)：变量名

#### 🟢 `project.dataTable.setValue`
写入变量的实时运行时值。效果与 `tableSet()` 相同。常量变量会拒绝写入。

**参数：**
- `table` (string)：表名
- `name` (string)：变量名
- `value` (number|string)：新的运行时值

#### 🟢 `project.dataTable.handle`
将变量解析为可复用的数值句柄，用于快速值路径。未知变量返回 `handle: -1`。对应 `tableHandle()`。

**参数：**
- `table` (string)：表名
- `name` (string)：变量名

#### 🟢 `project.dataTable.getValueH`
按句柄读取实时值。过期或无效的句柄返回 `found: false`。对应 `tableGetH()`。

**参数：**
- `handle` (number)：来自 `project.dataTable.handle` 的句柄

#### 🟢 `project.dataTable.setValueH`
按句柄写入实时值。过期、无效或指向常量变量的句柄返回 `written: false`。对应 `tableSetH()`。

**参数：**
- `handle` (number)：来自 `project.dataTable.handle` 的句柄
- `value` (number|string)：新的运行时值

### 控制脚本命令（6）

控制脚本是项目的 `setup()` / `loop()` 自动化脚本。安装前先用 `dryRun` 验证源代码：当设备已连接时，`set` 会立即重新编译并重启实时运行时。参见[控制脚本](Control-Loop.md)。

#### 🟢 `controlScript.get`
获取项目的控制脚本源代码。

**参数：** 无

#### 🟢 `controlScript.getCode`
`controlScript.get` 的别名，命名方式与 `project.frameParser.getCode` 一致。

**参数：** 无

#### 🟢 `controlScript.set`
替换控制脚本源代码。脚本会持久化到项目中，并应用到实时运行时。

**参数：**
- `code` (string)：控制脚本源代码

#### 🟢 `controlScript.setCode`
`controlScript.set` 的别名。

**参数：**
- `code` (string)：控制脚本源代码

#### 🟢 `controlScript.dryRun`
在沙箱引擎中编译源代码，不安装也不运行。报告带行号的语法错误，并检查是否定义了 `setup()` 和/或 `loop()`。惰性无影响：无副作用（见“干运行无副作用”）。

**参数：**
- `code` (string)：要验证的控制脚本源代码

#### 🟢 `controlScript.getStatus`
报告控制脚本是否正在运行。

**参数：** 无

### 参考脚本命令（2）

内置的参考脚本是编辑器提供的模板。在编写画布小部件、帧解析器、转换或输出小部件代码之前先读取其中一个，并在此基础上修改，而不是从空白编辑器开始。

#### 🟢 `scripts.list`
列出内置参考脚本。

**参数：**
- `kind` (string, 可选)：过滤为单一类型：`painter`、`frame_parser_js`、`frame_parser_lua`、`transform_js`、`transform_lua` 或 `output_widget_js`

#### 🟢 `scripts.get`
读取一个脚本的内容。

**参数：**
- `kind` (string)：脚本类型，如 `scripts.list` 所报告的
- `id` (string)：`scripts.list` 中的 `file` 字段，去掉扩展名

### 系统命令（6）

为控制脚本提供的启动信息与辅助进程控制。`system.exec`、`system.kill` 和 `system.runningProcesses` 仅限**控制脚本**：它们通过网络或通过 SDK 调用会被拒绝，因为远程客户端不应能通过 API 令牌启动进程。`system.exec` 还受一次性的**按项目同意提示**管控，提示中会指明程序名称：首次调用会返回 `CONSENT_REQUIRED`，同时向用户询问；选择“是”后控制脚本会重启以便 `setup()` 再次运行；选择“否”则会一直保持拒绝状态，直到项目重新打开或 Serial Studio 重启。相同的提示也管控 Process I/O（进程 I/O）数据源的启动。通过 API 安装的脚本仍被视为第一方代码，因此安装脚本仍需要先获得脚本安装同意（见“同意提示”）。当设备断开连接或项目关闭时，已启动的进程会被自动终止。

#### 🟢 `system.projectDir`
返回已加载项目的目录、文件路径和文件名。在调用 `system.exec` 之前，可用它解析相对于 `.ssproj` 的路径。

**参数：** 无

#### 🟢 `system.getDefine`
返回通过 `--define KEY=VALUE` 在命令行传入的一个值。回复为 `{key, defined, value}`。`value` 始终是文本，未知键返回 `defined: false` 和空的 `value`，而不是报错。只读且从不弹出提示。参见[启动定义](Command-Line-Interface.md)。

**参数：**
- `key` (string)：定义的名称

#### 🟢 `system.listDefines`
返回通过 `--define` 传入的所有值，格式为 `{defines: {key: value}}`。未使用该选项时对象为空。

**参数：** 无

#### 🟢 `system.exec`
启动一个辅助进程并返回其 `processId`。仅限控制脚本；需要按项目的启动同意。

**参数：**
- `program` (string)：要运行的可执行文件
- `args` (array, 可选)：参数
- `workingDir` (string, 可选)：工作目录（默认为项目目录）

#### 🟢 `system.kill`
终止一个受管理的辅助进程。仅限控制脚本。

**参数：**
- `processId` (int)：来自 `system.exec` 的进程 ID

#### 🟢 `system.runningProcesses`
列出当前由 `system.exec` 管理的辅助进程。仅限控制脚本。

**参数：** 无

### 样本流命令（2）

样本流承载带类型的数据块而非渲染后的帧，面向需要直接获取数值的客户端。订阅本身是连接级作用域；这两个命令用于描述该接口。

#### 🟢 `stream.getInfo`
报告流接口信息：有多少流数据源处于活动状态、`streamBlock` 行的线格式编码（base64 float32le）、在丢弃并计数最旧数据块之前的每订阅者队列深度，以及连接级订阅命令的名称。

**参数：** 无

#### 🟢 `stream.getSources`
列出每个活动的流数据源：`sourceId`、通道数、采样率，以及其数据块携带的数据集 `uniqueId` 列表。

**参数：** 无

### 远程仪表盘命令（2）

远程查看器跟随本实例之前所需的信息。参见[远程仪表盘](Remote-Dashboard.md)。

#### 🟢 `mirror.getInfo`
报告本实例是否可被观看：镜像线协议版本、应用版本、当前结构纪元（epoch）与布局哈希、数据集和数据源数量、查看器上限与当前查看器数量、结构分块数量，以及连接级镜像命令的名称（`mirror.subscribe`、`mirror.setRate`、`mirror.unsubscribe`）。

**参数：** 无

#### 🟢 `mirror.getStructure`
返回当前纪元的镜像结构：每个快照据其按位置对齐的有序 `(sourceId, uniqueId)` 数据集列表、其上的布局哈希、远端的操作模式、绘图窗口与冻结标志，以及序列化后的项目。大型项目会被拆分为 `mirror.getInfo` 所报告的 `structureParts`；按索引逐块获取。序列化项目是完整的项目文档，查看器在加载前会移除发布者的脚本和连接设置（参见[信任模型](Remote-Dashboard.md)）。

**参数：**
- `part` (int, 可选)：要获取的结构分块，当项目跨多个分块时使用

### 控制台导出命令（3）

将控制台日志记录到文本文件，独立于 CSV 导出。参见[控制台](Toolbar-Reference.md)。

#### 🟢 `consoleExport.getStatus`
获取控制台导出状态。

**参数：** 无

#### 🟢 `consoleExport.setEnabled`
启用或禁用控制台导出。

**参数：**
- `enabled` (bool)：true 启用，false 禁用

#### 🟢 `consoleExport.close`
关闭当前的控制台导出文件。

**参数：** 无

### 扩展命令（10）

可安装的扩展小部件包及其来源仓库。参见[扩展](Extensions.md)。

#### 🟢 `extensions.list`
列出配置仓库中所有可用的扩展。

**参数：** 无

#### 🟢 `extensions.getInfo`
获取一个扩展的详情。

**参数：**
- `extensionId` (string)：扩展标识符

#### 🟢 `extensions.install`
从目录（catalog）安装一个扩展。

**参数：**
- `addonIndex` (int)：在插件列表中的索引

#### 🟢 `extensions.uninstall`
卸载一个扩展。不可逆地删除其文件。

**参数：**
- `addonIndex` (int)：在插件列表中的索引
- `dryRun` (bool, 可选)：返回将被移除的内容而不实际提交

#### 🟢 `extensions.refresh`
刷新每个已配置仓库的目录。

**参数：** 无

#### 🟢 `extensions.listRepositories`
列出已配置的仓库 URL。

**参数：** 无

#### 🟢 `extensions.addRepository`
添加仓库 URL。

**参数：**
- `url` (string)：仓库 URL

#### 🟢 `extensions.removeRepository`
按位置移除一个仓库。

**参数：**
- `index` (int)：要移除的仓库索引

#### 🟢 `extensions.saveState`
将插件的状态保存到项目文件中。

**参数：**
- `pluginId` (string)：插件标识符
- `state` (object)：要持久化的状态

#### 🟢 `extensions.loadState`
从项目文件加载插件的状态。

**参数：**
- `pluginId` (string)：插件标识符

### 仪表盘窗口命令（15）

仪表盘下方的窗口层：屏幕上显示哪个分组、其窗口如何排列，以及随布局保存的各小部件设置。布局操作放在这里；工作区自身的内容通过 `project.workspace.*` 命令编辑。

#### 🟢 `ui.window.getStatus`
获取仪表盘窗口状态：`activeGroupId`、`groupCount`、`autoLayoutEnabled`。

**参数：** 无

#### 🟢 `ui.window.listGroups`
以 `[{id, text, icon}]` 形式列出各分组。

**参数：** 无

#### 🟢 `ui.window.setActiveGroup`
按 ID 显示一个分组。

**参数：**
- `groupId` (int)：要激活的分组 ID

#### 🟢 `ui.window.setActiveGroupIndex`
按位置显示一个分组。

**参数：**
- `index` (int)：要激活的分组索引

#### 🟢 `ui.window.listWindowStates`
以 `[{id, state}]` 形式获取当前分组的窗口状态。

**参数：** 无

#### 🟢 `ui.window.setWindowState`
设置一个窗口的状态。

**参数：**
- `id` (int)：窗口 ID
- `state` (int)：`0` = 正常，`1` = 最小化，`2` = 关闭

#### 🟢 `ui.window.setAutoLayout`
启用或禁用自动布局。

**参数：**
- `enabled` (bool)：是否启用自动布局

#### 🟢 `ui.window.setLayoutPattern`
设置屏幕上的工作区或分组的自动布局模式。与该工作区的窗口几何信息一起存储，因此不会改动工作区列表。

**参数：**
- `pattern` (string)：空字符串（Grid）、`master-stack`、`master-grid`、`row`、`column` 或 `spiral`
- `ratio` (int, 可选)：主区域分割比例，以十六分之一为单位，1 到 15，默认 8。仅适用于有主区域的模式

#### 🟢 `ui.window.getLayout`
获取序列化后的布局。

**参数：** 无

#### 🟢 `ui.window.setLayout`
应用一个布局。

**参数：**
- `layout` (object)：要应用的布局对象

#### 🟢 `ui.window.saveLayout`
将当前窗口布局保存到项目中。

**参数：** 无

#### 🟢 `ui.window.loadLayout`
加载存储在项目中的窗口布局。

**参数：** 无

#### 🟢 `ui.window.getWidgetSettings`
获取一个小部件保存的设置。

**参数：**
- `widgetId` (string)：小部件标识符

#### 🟢 `ui.window.setWidgetSetting`
设置一个小部件设置项。

**参数：**
- `widgetId` (string)：小部件标识符
- `key` (string)：设置名称
- `value` (any)：新值

#### 🟢 `ui.window.showMessageBox`
显示一个带图标的消息框。默认立即返回。当 `wait: true` 时，它会保持打开直到点击某个按钮，并返回该按钮，因此控制脚本或宏可以向操作员提问并根据答案采取行动。只有控制脚本的 `setup()` 和 `loop()` 以及 JavaScript 宏可以等待。帧解析器或转换运行在处理数据的路径上，`onConnect()` 在连接打开期间运行，而 Lua 宏在界面线程上运行，因此阻塞其中任何一个在对话框上都会导致其停滞。这些调用方和外部客户端传入 `wait: true` 会得到错误。宏花在等待上的时间不计入其时间限制。文本按纯文本显示；标记代码会被直接显示而不渲染。

每个消息框末尾都有一行固定文字，说明它来自项目的脚本或 API 客户端而非 Serial Studio 本身；`none` 表示不显示图标，而不是显示应用图标。同一时间只显示一个消息框；在已有消息框打开时再发起请求会返回错误。停止脚本（断开连接、更改项目或停止宏）会关闭其消息框，等待中的调用会抛出异常而不是正常返回，因此脚本就此停止。在没有显示器的运行环境中，等待请求会得到错误，非等待请求会被写入日志。远程客户端需要先获得界面操控提示同意（见“同意提示”）；项目自身的脚本不需要。通过 UI 自动化，打开的消息框会由 `ui.automation.listWindows` 列出，其 ID 为 `dialog`，使用 `ui.automation.key` 传入 `keys: "Escape"` 会以 `cancel` 答案关闭它。

**参数：**
- `text` (string)：标题文字
- `informativeText` (string, 可选)：标题下方的详细说明
- `title` (string, 可选)：窗口标题
- `icon` (string, 可选)：`info`（默认）、`warning`、`critical`、`question` 或表示无图标的 `none`
- `wait` (bool, 可选)：阻塞直到点击某个按钮并返回它。仅限控制脚本和 JavaScript 宏
- `buttons` (array of string, 可选，需要 `wait`)：`ok`、`cancel`、`yes`、`no`、`retry`、`abort`、`ignore`、`close`、`save`、`discard`、`apply`、`reset` 中的任意组合。默认 `["ok"]`
- `defaultButton` (string, 可选，需要 `wait`)：按 Enter 键触发的按钮；必须是 `buttons` 之一
- `buttonLabels` (object, 可选，需要 `wait`)：以按钮名称为键的显示文字，例如 `{"yes": "Start engine"}`

**返回值：** `waited` (bool)，以及当发生了等待时的 `button`：被点击按钮的名称；如果消息框未点击按钮即关闭，则为 `none`。

```javascript
const reply = apiCall("ui.window.showMessageBox", {
  text: "Start the engine?",
  informativeText: "Oil pressure is within limits.",
  icon: "question",
  wait: true,
  buttons: ["yes", "no"],
  defaultButton: "no",
  buttonLabels: { yes: "Start" }
});
if (reply.ok && reply.result.button === "yes")
  console.log("Operator confirmed the start");
```

### UI 自动化命令（6）

将界面作为命令接口：列出可见窗口、编目其中的控件、像人一样点击和输入、截取窗口图像，以及切换减少动态效果。每个控件都通过稳定标识符寻址，绝不通过其翻译后的文本寻址：由清单驱动的控件携带其命令 ID（`io.toggleConnection`、`app.preferences`），手工构建的控件使用小写点分字面量（`console.send`、`setup.uart.baudRate`、`settings.general.language`），重复出现的委托项会合并其所展示内容的标识（`dashboard.tile.3.close`、`taskbar.window.7`），窗口则以其文件名命名（`main`、`settings`、`projectEditor`、`external.<widgetIndex>`）。角色遵循无障碍词汇表：`button`、`checkbox`、`radiobutton`、`switch`、`pagetab`、`menuitem`、`combobox`、`editabletext`、`spinbox`、`slider`、`tile`，以及表示其他未归类命名控件的 `item`。几何坐标使用窗口坐标系；乘以窗口的 `scale` 即为像素。无头运行没有窗口：`listWindows` 返回空列表，其他命令返回 `EXECUTION_ERROR`。

通过 AI 助手调用时，两个界面操控命令受设备门控，截图属于确认级（Confirm-tier）；参见[安全级别](AI-Assistant.md)。

#### 🟢 `ui.automation.listWindows`
以 `[{id, title, x, y, width, height, scale, active, modal, focusedId}]` 形式列出可见窗口。当该窗口中有模态弹窗打开时，`modal` 为 true；`focusedId` 是持有键盘焦点的控件名称。

**参数：** 无

#### 🟢 `ui.automation.listElements`
按绘制顺序以 `[{id, role, label, text, x, y, width, height, enabled, checked, focused, state}]` 形式列出窗口中的交互控件。可编辑字段、下拉框、数字输入框和滑块带有 `text`；具有该属性的控件带有 `checked`。被掩码的字段（密码或密钥处于非普通回显模式）不报告 `text`，也不报告取自其内容的 `label`。发布状态的控件带有 `state`：输出控制单元格（`dashboard.output.<groupId>.<widgetId>`）报告 `outcome`（`none`、`waiting`、`acknowledged`、`refused` 或 `unanswered`）、`token`、`code`、`message`、`waiting`、`known`、`holding` 和 `outOfRange`。在操控控件前后读取 `token`，以确认结果是对你自己命令的应答。被掩码的字段绝不报告 `state`。

**参数：**
- `window` (string, 可选)：窗口 ID，默认 `main`
- `id` (string, 可选)：标识符的子字符串（不区分大小写）
- `label` (string, 可选)：标签的子字符串（不区分大小写）

#### 🟢 `ui.automation.click`
按 ID 点击一个控件，或点击窗口坐标系中的一个点，方式与真人操作一致。隐藏、禁用或没有尺寸的控件会以 `EXECUTION_ERROR` 拒绝；窗口外的点返回 `INVALID_PARAM`。回复为 `{hit, id, x, y, delivered}`：`hit` 表示派发后该点下方确实存在一个控件，`id` 给出其名称，`delivered` 确认事件已派发。来自远程客户端时需要界面操控同意。打开原生文件对话框的控件会阻塞应用，直到有人关闭对话框，因此应改为操控接收路径参数的命令。任何处理器会打开模态消息框的控件也是如此：命令会停留在该对话框的事件循环中直到有人应答，而在此期间服务的命令会以嵌套派发的方式运行，不会进行变更前检查点。一个命令 ID 可能出现在多个控件上（功能区的按钮、菜单项、开始菜单条目）；点击会落在绘制顺序的第一个上——除非菜单已打开，否则是功能区按钮——而带 `id` 过滤器的 `listElements` 会列出所有承载者。

**参数：**
- `window` (string, 可选)：窗口 ID，默认 `main`
- `id` (string, 可选)：要点击的元素 ID；或者改为提供 `x` 和 `y`
- `x` (number, 可选)：窗口坐标系中的 X
- `y` (number, 可选)：窗口坐标系中的 Y
- `button` (string, 可选)：`left`（默认）、`right` 或 `middle`
- `modifiers` (array of string, 可选)：按住的修饰键，取自 `ctrl`、`shift`、`alt`、`meta`
- `double` (boolean, 可选)：双击而非单击

#### 🟢 `ui.automation.key`
在将焦点放到可选的 `target` 之后，逐字符输入 `text` 并按下 `keys`（采用 `QKeySequence` 记法的按键序列，如 `Ctrl+S`、`Down`、`Backspace`）。回复为 `{delivered, focusedId}`。来自远程客户端时需要界面操控同意。

**参数：**
- `window` (string, 可选)：窗口 ID，默认 `main`
- `target` (string, 可选)：先获得焦点的元素 ID
- `text` (string, 可选)：要输入的文本（最多 4096 个字符）
- `keys` (string, 可选)：要按下的按键序列

#### 🟢 `ui.automation.screenshot`
将窗口或其某个控件截取为 base64 PNG：`{png, width, height, scale}`。当 HDR 输出激活时，截图会转换回标准动态范围。缩放比例会不断减半直到回复小于 4 MiB，并返回实际应用的缩放比例。

**参数：**
- `window` (string, 可选)：窗口 ID，默认 `main`
- `id` (string, 可选)：要裁剪到的元素 ID
- `scale` (number, 可选)：缩小因子，0.1 到 1，默认 1

#### 🟢 `ui.automation.setReduceMotion`
切换“减少动态效果”偏好设置，与偏好设置中的开关相同，并返回 `{enabled, previous}` 以便客户端恢复。开启后，弹窗和菜单出现时不带进入动画，使点击后立即截取的截图具有确定性。

**参数：**
- `enabled` (boolean)：是否减少界面动态效果

### 助手轨道命令（12）

应用内 [AI 助手](AI-Assistant.md)使用的便捷命令，每条都是建立在普通 `project.*` 命令之上的、有文档记录的调用链。脚本或 socket 客户端也可以调用它们：它们按名称而非索引解析实体，写入前先验证，并报告失败的步骤。这些名称统一归组在 `assistant.` 下，使助手自身的技能文档可以引用一条轨道而非一长串调用序列。

#### 🟢 `assistant.snapshot`
节省令牌的项目快照。载荷与 `project.snapshot` 相同。

**参数：**
- `verbose` (bool, 可选)：包含解析器代码和各数据源的组帧设置

#### 🟢 `assistant.dataset.resolve`
按路径、标题或 uniqueId 解析数据集，并分派到匹配的 `project.dataset.get*` 命令。必须恰好给定一个键。

**参数：**
- `path` (string)：`Group/Dataset` 或 `Source/Group/Dataset`，跨重排保持稳定
- `title` (string)：数据集标题
- `uniqueId` (int|string)：唯一 ID，或字符串别名

#### 🟢 `assistant.workspace.resolve`
按 ID 或不区分大小写的标题解析工作区。匹配有歧义或找不到时返回 `candidates[]`。

**参数：**
- `workspaceId` (int)：工作区 ID（1000-4999 自动分配，>= 5000 为用户创建）
- `workspace` (string)：工作区标题

#### 🟢 `assistant.workspace.plan`
返回一个工作区可以容纳的 `(groupId, widgetType)` 元组，可选地过滤到一种小部件类型。在调用 `assistant.workspace.addTile` 之前运行它。

**参数：**
- `workspaceId` (int) 或 `workspace` (string)：目标工作区
- `widgetType` (string, 可选)：过滤到单一可视化类型

#### 🟢 `assistant.workspace.addTile`
在一次调用中添加磁贴：解析数据集、解析或创建工作区、进入自定义模式、启用匹配的数据集选项、修补量程范围并添加小部件。返回 `steps[]`。对于分组级小部件可省略数据集。

**参数：**
- `widgetType` (string|int)：小部件别名（`plot`、`fft`、`gauge` 等）或其整数 ID
- `workspaceId` (int) 或 `workspace` (string)：目标工作区
- `createWorkspace` (bool, 可选)：当标题不存在时创建工作区
- `dataset` (string) 或 `uniqueId` (int)：用于按数据集小部件的数据集
- `groupId` (int)：分组 ID，在未给定数据集时，分组级小部件必填
- `ranges` (object, 可选)：`pltMin`、`pltMax`、`wgtMin`、`wgtMax`、`fftMin`、`fftMax`、`ledHigh`；仅写入存在的键

#### 🟢 `assistant.script.dryRun`
验证脚本而不写入，按 `kind` 路由到匹配的 `dryRun` 命令。其他参数原样转发。

**参数：**
- `kind` (string)：`frame_parser`、`transform`、`painter`、`output_widget` 或 `end_to_end`
- `code` (string)：脚本源代码，以及该类型的干运行所需的输入参数

#### 🟢 `assistant.script.apply`
对脚本做干运行，然后通过匹配的 `setCode` 命令写入。干运行失败则不写入任何内容。返回 `steps[]`。

**参数：**
- `kind` (string)：`frame_parser`、`transform` 或 `painter`
- `code` (string)：脚本源代码，以及该类型的目标 ID

#### 🟢 `assistant.project.bulkApply`
在一次自动保存下执行多项项目变更。契约与 `project.batch` 相同（最多 1024 个操作，`stopOnError` 默认为 false，不是数据库事务），并且会立即拒绝嵌套批处理。

**参数：**
- `ops` (array)：要执行的操作
- `dryRun` (bool, 可选)：预览每个操作而不提交

#### 🟢 `assistant.checkpoint`
立即创建项目快照并返回其绝对路径。快照在应用数据备份目录下按每个项目保留最近 50 个滚动覆盖。

**参数：**
- `label` (string, 可选)：用于按名称检索的标签

#### 🟢 `assistant.listCheckpoints`
列出已加载项目的滚动快照，最新的在前。

**参数：** 无

#### 🟢 `assistant.restore`
恢复一个检查点，替换当前项目状态。未保存的状态会被覆盖，因此会先创建一个保护性的恢复前快照，并作为 `reverseSnapshotPath` 返回。通过 API 仅接受当前打开项目的检查点（任何其他文件返回 `INVALID_PARAM`），并且远程客户端需要脚本更改提示同意，因为恢复后的项目脚本会运行。

**参数：**
- `path` (string)、`timestamp` (string) 或 `label` (string)：要恢复哪个检查点

#### 🟢 `assistant.memory.propose`
提议为未来的对话记住一条持久事实。用户会看到一个确认提示并决定是否确认；调用本身绝不会自行存储任何内容。

**参数：**
- `category` (string)：`user`、`feedback`、`project` 或 `reference`
- `text` (string)：要记住的事实

### Modbus 驱动命令 - 扩展功能（22）

**注意：** 这些命令属于扩展功能。

#### 🔵 `io.modbus.getConfig`
获取当前的 Modbus 配置。

**参数：** 无

#### 🔵 `io.modbus.listProtocols`
获取支持的 Modbus 协议列表。

**返回值：**
```json
{
  "protocolList": [
    {"index": 0, "name": "Modbus RTU"},
    {"index": 1, "name": "Modbus TCP"}
  ]
}
```

#### 🔵 `io.modbus.setProtocolIndex`
设置 Modbus 协议。

**参数：**
- `protocolIndex` (int)：0=RTU，1=TCP

#### 🔵 `io.modbus.setSlaveAddress`
设置 Modbus 从站地址。

**参数：**
- `address` (int)：从站地址（1-247）

#### 🔵 `io.modbus.setPollInterval`
设置轮询间隔。

**参数：**
- `intervalMs` (int)：间隔毫秒数（最小 10）

#### 🔵 `io.modbus.setHost`
设置 Modbus TCP 主机地址。

**参数：**
- `host` (string)：IP 地址或主机名

#### 🔵 `io.modbus.setPort`
设置 Modbus TCP 端口。

**参数：**
- `port` (int)：端口号（1-65535）

#### 🔵 `io.modbus.setSerialPortIndex`
设置 RTU 串口。

**参数：**
- `portIndex` (int)：串口索引

#### 🔵 `io.modbus.setBaudRate`
设置 RTU 波特率。

**参数：**
- `baudRate` (int)：波特率

#### 🔵 `io.modbus.setParityIndex`
设置 RTU 校验位。

**参数：**
- `parityIndex` (int)：校验位索引

#### 🔵 `io.modbus.setDataBitsIndex`
设置 RTU 数据位。

**参数：**
- `dataBitsIndex` (int)：数据位索引

#### 🔵 `io.modbus.setStopBitsIndex`
设置 RTU 停止位。

**参数：**
- `stopBitsIndex` (int)：停止位索引

#### 🔵 `io.modbus.addRegisterGroup`
添加一个要轮询的寄存器组。

**参数：**
- `type` (int)：寄存器类型（0=保持寄存器，1=输入寄存器，2=线圈，3=离散量）
- `startAddress` (int)：起始寄存器地址（0-65535）
- `count` (int)：要读取的寄存器数量（1-125）

**示例：**
```bash
python test_api.py send io.modbus.addRegisterGroup -p type=2 startAddress=0 count=10
```

#### 🔵 `io.modbus.removeRegisterGroup`
移除一个寄存器组。

**参数：**
- `groupIndex` (int)：要移除的组索引

#### 🔵 `io.modbus.clearRegisterGroups`
清除所有寄存器组。

**参数：** 无

#### 🔵 `io.modbus.listSerialPorts`
获取可用的串口列表。

**参数：** 无

#### 🔵 `io.modbus.listParities`
获取校验位选项。

**参数：** 无

#### 🔵 `io.modbus.listDataBits`
获取数据位选项。

**参数：** 无

#### 🔵 `io.modbus.listStopBits`
获取停止位选项。

**参数：** 无

#### 🔵 `io.modbus.listBaudRates`
获取波特率选项。

**参数：** 无

#### 🔵 `io.modbus.listRegisterTypes`
获取寄存器类型名称。

**参数：** 无

#### 🔵 `io.modbus.listRegisterGroups`
获取所有已配置的寄存器组。

**参数：** 无

### CAN 总线驱动命令 - 扩展功能（12）

**注意：** 这些命令属于扩展功能。

#### 🔵 `io.canbus.getConfig`
获取当前的 CAN 总线配置。

**参数：** 无

**返回值：** 所选插件和接口、波特率对、`loopback`、`listenOnly` 和 `tpReassembly` 标志、`isOpen`、`configurationOk`，以及上次打开失败时的 `interfaceError`。`reassembly` 包含拉取的多帧计数器，每种协议一个子对象：

```json
{
  "tpReassembly": true,
  "reassembly": {
    "enabled": true,
    "j1939": {"completed": 128, "timeouts": 0, "aborted": 1, "malformed": 0,
              "sizeOverruns": 0, "sequenceErrors": 2, "sessionOverruns": 0},
    "isotp": {"completed": 44, "timeouts": 3, "aborted": 0, "malformed": 0,
              "sizeOverruns": 0, "sequenceErrors": 0, "sessionOverruns": 0}
  }
}
```

这些计数器自上次切换该选项以来累计：取消勾选并重新勾选复选框会将其清零，并丢弃任何尚未收集完整的会话。多帧重组本身在“设置”面板中启用；请参阅 [CAN 总线驱动](Drivers-CAN-Bus.md)。

#### 🔵 `io.canbus.listPlugins`
获取可用的 CAN 插件列表。

**返回值：**
```json
{
  "pluginList": [
    {"index": 0, "name": "socketcan", "displayName": "SocketCAN"},
    {"index": 1, "name": "peakcan", "displayName": "PEAK PCAN"}
  ]
}
```

#### 🔵 `io.canbus.listInterfaces`
获取可用的 CAN 接口列表。

**返回值：**
```json
{
  "interfaceList": [
    {"index": 0, "name": "can0"},
    {"index": 1, "name": "can1"}
  ]
}
```

#### 🔵 `io.canbus.listBitrates`
获取支持的波特率列表。

**返回值：**
```json
{
  "bitrateList": ["10000", "20000", "50000", "100000", "125000", "250000", "500000", "800000", "1000000"]
}
```

#### 🔵 `io.canbus.getInterfaceError`
获取接口错误消息（如有）。

**参数：** 无

#### 🔵 `io.canbus.setPluginIndex`
选择 CAN 插件。

**参数：**
- `pluginIndex` (int)：来自 listPlugins 的插件索引

#### 🔵 `io.canbus.setInterfaceIndex`
选择 CAN 接口。

**参数：**
- `interfaceIndex` (int)：来自 listInterfaces 的接口索引

#### 🔵 `io.canbus.setBitrate`
设置 CAN 波特率。

**参数：**
- `bitrate` (int)：波特率，单位为比特/秒（例如 250000）

#### 🔵 `io.canbus.setCanFd`
启用或禁用 CAN FD。

**参数：**
- `enabled` (bool)：true 启用 CAN FD，false 使用标准 CAN

#### 🔵 `io.canbus.setDataBitrate`
设置 CAN FD 数据段波特率。

**参数：**
- `dataBitrate` (int)：数据段波特率，单位为比特/秒

#### 🔵 `io.canbus.setLoopback`
启用或禁用回环模式，该模式会将发送的帧回显给应用程序。

**参数：**
- `enabled` (bool)：true 启用回环

#### 🔵 `io.canbus.setListenOnly`
启用或禁用只听模式，该模式下只接收而不确认或发送。只有 `canable_gsusb` 后端支持此模式；请参阅 [只听模式支持](Drivers-CAN-Bus.md)。

**参数：**
- `enabled` (bool)：true 启用只听模式

### OPC UA 驱动命令 - 扩展功能（29）

**注意：** 这些命令属于扩展功能。

发现与浏览是异步的：命令启动请求，然后轮询对应的列表命令以获取结果。请参阅 [OPC UA 驱动](Drivers-OPC-UA.md)。

#### 🔵 `io.opcua.getConfig`
获取当前的 OPC UA 配置。

**参数：** 无

#### 🔵 `io.opcua.getStatus`
获取会话状态和拉取的诊断计数器。

**参数：** 无

#### 🔵 `io.opcua.setEndpointUrl`
设置端点 URL。

**参数：**
- `url` (string)：`opc.tcp://` 端点 URL，例如 `opc.tcp://192.168.1.10:4840/server`

#### 🔵 `io.opcua.discoverEndpoints`
请求服务器的端点。轮询 `io.opcua.listEndpoints` 获取结果。

**参数：** 无

#### 🔵 `io.opcua.listEndpoints`
获取发现的端点及其策略、模式和可选择性。

**参数：** 无

#### 🔵 `io.opcua.setEndpointIndex`
按行选择一个已发现的端点。

**参数：**
- `index` (int)：`io.opcua.listEndpoints` 中的行索引，或 `-1` 表示使用输入的 URL

#### 🔵 `io.opcua.setSecurityPolicy`
设置安全策略。

**参数：**
- `policy` (string)：`None`、`Basic128Rsa15`、`Basic256`、`Basic256Sha256`、`Aes128_Sha256_RsaOaep` 或 `Aes256_Sha256_RsaPss`（也接受完整 URI）

#### 🔵 `io.opcua.setSecurityMode`
设置消息安全模式。

**参数：**
- `mode` (int)：`1` = 无，`2` = 签名，`3` = 签名并加密

#### 🔵 `io.opcua.setAuthMode`
设置身份验证模式。

**参数：**
- `mode` (int)：`0` = 匿名，`1` = 用户名/密码，`2` = X.509 证书

#### 🔵 `io.opcua.setIdentityType`
`io.opcua.setAuthMode` 的别名。

**参数：**
- `type` (int)：`0` = 匿名，`1` = 用户名/密码，`2` = X.509 证书

#### 🔵 `io.opcua.setUsername`
设置身份验证模式 `1` 使用的用户名。

**参数：**
- `username` (string)：用户名

#### 🔵 `io.opcua.setPassword`
设置身份验证模式 `1` 使用的密码。密码会存入本机的凭据库，以混淆形式保存在本机设置中，且永远不会被返回。

**参数：**
- `password` (string)：密码

#### 🔵 `io.opcua.setUserCertificate`
设置身份验证模式 `2` 使用的 X.509 身份文件。只保存路径。

**参数：**
- `certificate` (string)：用户证书路径（DER 或 PEM）
- `key` (string)：私钥路径

#### 🔵 `io.opcua.setPublishingInterval`
设置发布间隔。

**参数：**
- `intervalMs` (int)：间隔毫秒数（10-60000）

#### 🔵 `io.opcua.startBrowse`
打开浏览会话。当浏览状态为 true 后，轮询 `io.opcua.browse`。

**参数：** 无

#### 🔵 `io.opcua.browse`
获取地址空间的一层。

**参数：**
- `nodeId` (string)：文件夹节点 ID；留空表示 Objects 文件夹

#### 🔵 `io.opcua.stopBrowse`
关闭浏览会话，并将选择器中的选择提交到标签列表。

**参数：** 无

#### 🔵 `io.opcua.listTags`
获取已配置的标签列表和线路模式（wire schema）。

**参数：** 无

#### 🔵 `io.opcua.setTags`
替换整个标签列表。

**参数：**
- `tags` (array)：标签对象：`id`（节点 ID）、`name`、`path`、`unit`、`t`（类型代码）、`n`（数组长度）

#### 🔵 `io.opcua.addTag`
追加一个标签。

**参数：**
- `id` (string)：变量节点 ID
- `name` (string)：显示名称
- `t` (string)：类型代码：`bool`、`i8`、`u8`、`i16`、`u16`、`i32`、`u32`、`i64`、`u64`、`f32`、`f64`、`str`
- `path`、`unit`、`n`（可选）：浏览路径、工程单位、数组长度

#### 🔵 `io.opcua.removeTag`
按位置移除标签。

**参数：**
- `index` (int)：从 0 开始的标签位置

#### 🔵 `io.opcua.clearTags`
移除所有标签。

**参数：** 无

#### 🔵 `io.opcua.generateProject`
根据标签列表生成项目并加载到编辑器中。

**参数：** 无

#### 🔵 `io.opcua.getCertificate`
获取本安装的 OPC UA 客户端证书。

**参数：** 无

#### 🔵 `io.opcua.exportCertificate`
将客户端证书写入文件。私钥永远不会被导出。

**参数：**
- `path` (string)：DER 证书的目标路径

#### 🔵 `io.opcua.regenerateCertificate`
替换客户端证书和密钥。每台服务器都必须重新信任新证书。

**参数：** 无

#### 🔵 `io.opcua.listTrusted`
列出已接受的服务器证书。

**参数：** 无

#### 🔵 `io.opcua.trustServer`
接受上次尝试连接时因被拒绝而报告的服务器证书。

**参数：**
- `fingerprint` (string)：失败尝试报告的 SHA-256 指纹

#### 🔵 `io.opcua.revokeTrust`
撤销之前已接受的服务器证书。

**参数：**
- `fingerprint` (string)：来自 `io.opcua.listTrusted` 的 SHA-256 指纹

### S7comm 驱动命令 - 扩展功能（7）

**注意：** 这些命令属于扩展功能。

该驱动是只读客户端：它轮询 PLC，从不向其写入数据。请参阅 [Siemens S7 驱动](Drivers-S7.md)。

#### 🔵 `io.s7.getConfig`
获取 S7comm 驱动配置。

**参数：** 无

#### 🔵 `io.s7.getStatus`
获取会话状态和拉取的计数器：成功读取次数、失败读取次数、被拒绝的项目数及最后一个被拒绝项目的名称、已发布帧数和链路断开次数。

**参数：** 无

#### 🔵 `io.s7.setProperty`
设置一个驱动属性。

**参数：**
- `key` (string)：`host`、`rack`、`slot` 或 `pollInterval`
- `value` (string|int)：新值

#### 🔵 `io.s7.addVariable`
向轮询列表添加一个变量。

**参数：**
- `address` (string)：绝对 S7 地址，例如 `DB5.DBD20:REAL`
- `name` (string，可选)：仪表盘上显示的通道名称

#### 🔵 `io.s7.removeVariable`
按位置移除一个变量。

**参数：**
- `index` (int)：从 0 开始的位置

#### 🔵 `io.s7.clearVariables`
移除所有已配置的变量。

**参数：** 无

#### 🔵 `io.s7.generateProject`
根据已配置的变量构建项目。

**参数：** 无

### EtherNet/IP 驱动命令 - 扩展功能（7）

**注意：** 这些命令属于扩展功能。

该驱动是只读客户端。请参阅 [EtherNet/IP 驱动](Drivers-EtherNet-IP.md)。

#### 🔵 `io.eip.getConfig`
获取 EtherNet/IP 驱动配置。`plcType` 始终以短标识（slug）形式报告。

**参数：** 无

#### 🔵 `io.eip.getStatus`
获取会话状态和拉取的计数器：成功读取次数、失败读取次数、已发布帧数和链路断开次数。

**参数：** 无

#### 🔵 `io.eip.setProperty`
设置一个驱动属性。

**参数：**
- `key` (string)：`host`、`cipPath`、`plcType` 或 `pollInterval`
- `value` (string|int)：新值。`plcType` 接受控制器系列短标识或行号

#### 🔵 `io.eip.addTag`
向轮询列表添加一个 CIP 标签。

**参数：**
- `tag` (string)：CIP 符号标签名
- `type` (string)：线路类型代码（`bool`、`i16`、`i32`、`f32`、`str` 等）
- `name` (string，可选)：仪表盘上显示的通道名称
- `element` (int，可选)：数组元素索引，或 `-1` 表示标量（-1 到 65535）

#### 🔵 `io.eip.removeTag`
按位置移除 CIP 标签。

**参数：**
- `index` (int)：在标签列表中从 0 开始的位置

#### 🔵 `io.eip.clearTags`
移除所有已配置的 CIP 标签。

**参数：** 无

#### 🔵 `io.eip.generateProject`
根据已配置的 CIP 标签构建项目。

**参数：** 无

### IEC 60870-5-104 驱动命令 - 扩展功能（6）

**注意：** 这些命令属于扩展功能。

该驱动是只读控制站：从不向变电站发送控制命令。请参阅 [IEC 60870-5-104 驱动](Drivers-IEC-104.md)。

#### 🔵 `io.iec104.getConfig`
获取 IEC 60870-5-104 驱动配置。

**参数：** 无

#### 🔵 `io.iec104.getStatus`
获取链路状态和拉取的计数器：质量不良的点数、跳过的 ASDU 数、测试帧超时次数、序列错误次数、格式错误帧数、已发布帧数和链路断开次数。

**参数：** 无

#### 🔵 `io.iec104.getPoints`
按线路顺序列出站点已报告的信息对象，这也是数据集读取它们的顺序。

**参数：** 无

#### 🔵 `io.iec104.setProperty`
设置一个驱动属性。

**参数：**
- `key` (string)：`host`、`port`、`commonAddress`、`windowK`、`windowW`、`timeoutT1`、`timeoutT2` 或 `timeoutT3`
- `value` (string|int)：新值

#### 🔵 `io.iec104.clearPoints`
清除所有已发现的信息对象。

**参数：** 无

#### 🔵 `io.iec104.generateProject`
根据已发现的点构建项目。

**参数：** 无

### MQTT 命令 - 扩展功能（6）

**注意：** 这些命令属于扩展功能。

MQTT 分为两个相互独立的界面，各自使用单个补丁式 `setConfig` 命令进行配置，而不是每个字段一条命令。**发布者（publisher）** 将仪表盘数据转发到代理服务器，并可与任何数据源并行运行。**订阅者（subscriber）** 是 MQTT 数据源驱动：在此处配置后，像其他驱动一样使用 `io.setBusType` + `io.connect` 打开它。

两个 `setConfig` 命令的共享规则：

- 只传递你想更改的键；省略的键保留其当前值。
- 设置 `password` 时必须在同一次调用中提供 `username`。该凭据对保存在本机的凭据库中，以混淆形式存放在本机设置里，绝不写入项目文件，也绝不会被 `getConfig` 返回（请改为检查 `hasCredentials`）。两个都传空字符串可清除已保存的凭据对。
- 枚举值字段（`mqttVersion`、`sslProtocol`、`peerVerifyMode`）接受整数索引；`getConfig` 返回规范的查找表（`mqttVersions`、`sslProtocols`、`peerVerifyModes`）。

#### 🔵 `project.mqtt.publisher.getConfig`
读取发布者配置（代理服务器、模式、TLS）。包含枚举查找表和 `hasCredentials`。

**参数：** 无

#### 🔵 `project.mqtt.publisher.setConfig`
修补一个或多个发布者字段。设置 `enabled: true` 会开始发布。

**参数（均可选）：**
- `enabled` (bool)：开始或停止发布
- `hostname` (string)、`port` (int)：代理服务器端点
- `clientId` (string)、`customClientId` (bool)：客户端标识；当 `customClientId: false` 时，ID 自动生成
- `username`、`password` (string)：凭据对（见上述凭据库规则）
- `topicBase` (string)：发布主题根路径
- `mode` (int)：0=RawRxData，1=ScriptDriven，2=DashboardCsv，3=DashboardJson
- `publishFrequency` (int)：发布频率，单位 Hz（1-30）
- `publishNotifications` (bool)、`notificationTopic` (string)：将应用通知转发到 MQTT
- `cleanSession` (bool)、`keepAlive` (int)：会话设置
- `mqttVersion`、`sslEnabled`、`sslProtocol`、`peerVerifyMode`、`peerVerifyDepth`：协议与 TLS 设置

#### 🔵 `project.mqtt.publisher.getStatus`
发布者实时状态快照（`connected`、`messagesSent`、代理服务器端点）。不会触发连接尝试。

**参数：** 无

#### 🔵 `project.mqtt.subscriber.getConfig`
读取订阅者驱动配置，即下次以 MQTT 总线类型运行 `io.connect` 时使用的配置。密码永远不会被返回。

**参数：** 无

#### 🔵 `project.mqtt.subscriber.setConfig`
修补一个或多个订阅者驱动字段。在已连接状态下更改字段会安排重新连接。

**参数（均可选）：**
- `hostname` (string)、`port` (int)：代理服务器端点
- `clientId` (string)：客户端标识
- `username`、`password` (string)：凭据对（见上述凭据库规则）
- `topicFilter` (string)：订阅过滤器；支持 `+` 和 `#` 通配符
- `cleanSession` (bool)、`keepAlive` (int)、`autoKeepAlive` (bool)：会话设置
- `mqttVersion`、`sslEnabled`、`sslProtocol`、`peerVerifyMode`、`peerVerifyDepth`：协议与 TLS 设置

#### 🔵 `project.mqtt.subscriber.getStatus`
订阅者驱动实时状态快照（`isOpen`、`hostname`、`port`）。

**参数：** 无

### Historian（历史记录）命令 - 扩展功能（21）

**注意：** 这些命令属于扩展功能。

录制控制、数据库浏览，以及跨已存储会话共享的标签词汇表。`verify` 和 `regress` 在子进程中运行并立即响应；轮询对应的获取命令以获取结果。请参阅 [历史记录](Historian.md)。

#### 🔵 `sessions.getStatus`
返回录制状态：`exportEnabled`、`isOpen`、`writeFailed`、`currentSessionId`，以及记录器未能接收的数据的三个计数器：`queueOverruns`（自应用启动以来，因记录器队列已满而丢弃的已发布块）、`rawOverruns`（本次会话的原始字节块）和 `droppedBlocks`（本次会话因数据库写入失败而未存储的块）。

**参数：** 无

#### 🔵 `sessions.setExportEnabled`
开启或关闭会话录制。

**参数：**
- `enabled` (bool)：是否录制

#### 🔵 `sessions.close`
完成并关闭当前打开的会话。如果没有打开的会话，则不执行任何操作。

**参数：** 无

#### 🔵 `sessions.getDbPath`
返回记录器为给定项目标题使用的规范 `.db` 路径。

**参数：**
- `projectTitle` (string)：项目标题

#### 🔵 `sessions.openDatabase`
打开一个历史记录数据库文件以供浏览。

**参数：**
- `filePath` (string)：`.db` 文件路径

#### 🔵 `sessions.list`
列出当前打开数据库中存储的所有会话。

**参数：** 无

#### 🔵 `sessions.get`
返回一个已存储会话的元数据和标签，以及它在录制期间丢失的数据：`losses` 是一个 `{site, sourceId, amount, unit, records}` 数组，每个丢失位置和来源对应一个条目（当丢失位置不属于任何来源时，`sourceId` 为 `-1`），而 `lossRecords` 是这些条目背后的丢失记录行数。对于没有丢失任何数据的会话，以及在引入丢失记录功能之前录制的会话，两者分别为空数组和 0。请参阅 [丢失记录](Historian.md)。

**参数：**
- `sessionId` (int)：会话 ID

#### 🔵 `sessions.delete`
删除一个已存储的会话。

**参数：**
- `sessionId` (int)：会话 ID

#### 🔵 `sessions.setNotes`
在已存储的会话上设置自由格式的备注。

**参数：**
- `sessionId` (int)：会话 ID
- `notes` (string)：备注文本

#### 🔵 `sessions.addMark`
在当前时间于正在录制的会话上放置一个[标记](Historian.md)。当没有会话正在录制时（包括从连接到录制首个样本之间的时间段），失败并返回 `EXECUTION_ERROR`。

**参数：**
- `label` (string，可选)：标记名称，1 到 128 个字符。默认为 `Mark N`，在会话内计数
- `note` (string，可选)：备注，最多 4096 个字符

**返回值：** `label`、`sessionId` 和 `placed`。记录器会在约一秒内写入标记；`sessions.listMarks` 会在历史记录重新加载会话列表后显示它。

#### 🔵 `sessions.listMarks`
按时间顺序列出已存储会话的标记。

**参数：**
- `sessionId` (int)：会话 ID

**返回值：** `sessionId`、`count` 和 `marks`。每个标记包含 `markId`、`timestampNs` 和 `seconds`（距会话开始的时间）、`label`、`note` 和 `origin`（`operator`、`api` 或 `data`）。

#### 🔵 `sessions.updateMark`
重命名标记或替换其备注。省略的字段保留原值。对于正在录制的会话，失败并返回 `SESSION_LIVE`。

**参数：**
- `markId` (int)：标记 ID
- `label` (string，可选)：新名称
- `note` (string，可选)：新备注

#### 🔵 `sessions.deleteMark`
删除一个标记。对于正在录制的会话失败并返回 `SESSION_LIVE`，数据库被锁定期间也会失败。

**参数：**
- `markId` (int)：标记 ID

#### 🔵 `sessions.markValueChanges`
在已存储会话中某个数据集每次更改为指定值的时刻各添加一个标记。扫描在后台运行；使用 `sessions.listMarks` 读取结果。若一次扫描发现超过 1,000 个标记，则一个也不添加。

**参数：**
- `sessionId` (int)：会话 ID
- `uniqueId` (int)：会话内数据集的唯一 ID
- `value` (string，可选)：要查找的值，可以是数字或文本。省略它则标记所有更改

#### 🔵 `sessions.getOverview`
将已存储会话的一个数据集在一个时间范围内归约为最小值、最大值、均值和样本数列。这就是会话浏览器绘制的内容。正在录制的会话会被拒绝，使用旧版块格式存储的会话也会被拒绝。

**参数：**
- `sessionId` (int)：会话 ID
- `uniqueId` (int)：会话内数据集的唯一 ID
- `columns` (int，可选)：列数，1 到 4096（默认 1024）
- `fromNs` (int，可选)：会话时间基准上的范围起点，单位 ns（默认：数据集的第一个样本）
- `toNs` (int，可选)：范围终点，单位 ns；时间戳恰好等于该值的样本会被包含（默认：刚好在数据集最后一个样本之后）

**返回值：** `sessionId`、`uniqueId`、`fromNs`、`toNs`、`samples`（数据集的总样本数）以及 `columns`（按时间顺序排列的 `{tNs, min, max, mean, count}` 数组）。`tNs` 是该列的起点。没有样本的列其 `min`、`max` 和 `mean` 设为 `null`。当范围足够宽以致一列包含完整的存储块时，每个块的样本都计入该块起始所在的列，因此计数总和始终等于范围内的样本数；若一个块比一列更长，它会在其跨过的每一列中显示其范围，且首列之后的列 `count` 为 0。

#### 🔵 `sessions.replay`
在已存储的会话上启动播放器。它会加载随录制保存的项目，因此远程客户端需要通过脚本更改提示。

**参数：**
- `sessionId` (int)：会话 ID

#### 🔵 `sessions.exportToCsv`
将已存储的会话导出为 CSV。异步运行。

**参数：**
- `sessionId` (int)：会话 ID

#### 🔵 `sessions.verify`
在子进程中验证已存储会话的可重现性。轮询 `sessions.getVerification` 获取结论。它会加载随录制保存的项目，因此远程客户端需要通过脚本更改提示。

**参数：**
- `sessionId` (int)：会话 ID

#### 🔵 `sessions.getVerification`
返回会话最新的已存储验证结论。

**参数：**
- `sessionId` (int)：会话 ID

#### 🔵 `sessions.regress`
在子进程中将一个已存储会话或带有某个标签的所有会话与候选项目进行比较。轮询 `sessions.getRegression` 获取偏差报告。候选项目的代码会在该进程中运行，因此远程客户端需要先通过脚本更改提示。

**参数：**
- `sessionId` (int) 或 `tag` (string)：要比较的对象
- `projectPath` (string，可选)：候选项目文件
- `projectJson` (object，可选)：内联的候选项目

#### 🔵 `sessions.getRegression`
返回运行标志、最近的偏差报告和扫描状态。

**参数：** 无

#### 🔵 `sessions.listTags`
列出当前打开数据库中定义的所有标签。

**参数：** 无

#### 🔵 `sessions.addTag`
创建标签。

**参数：**
- `label` (string)：标签文本

#### 🔵 `sessions.renameTag`
重命名标签。

**参数：**
- `tagId` (int)：标签 ID
- `newLabel` (string)：新标签文本

#### 🔵 `sessions.deleteTag`
从数据库中删除标签。

**参数：**
- `tagId` (int)：标签 ID

#### 🔵 `sessions.assignTag`
将标签分配给已存储的会话。

**参数：**
- `sessionId` (int)：会话 ID
- `tagId` (int)：标签 ID

#### 🔵 `sessions.removeTag`
从已存储的会话中移除标签。

**参数：**
- `sessionId` (int)：会话 ID
- `tagId` (int)：标签 ID

### InfluxDB 命令 - 扩展功能（3）

**注意：** 这些命令属于扩展功能。

该数据汇（sink）将每个发布的块以行协议（line protocol）写入 InfluxDB 2.x。请参阅 [InfluxDB](InfluxDB.md)。

#### 🔵 `influx.setConfig`
配置数据汇。每个字段都是可选的，因此一次调用只更改指定的字段。令牌是只写的：它会进入本机的凭据库，绝不进入项目文件，也没有任何命令能将其读回。

**参数：**
- `url` (string，可选)：服务器 URL
- `org` (string，可选)：组织
- `bucket` (string，可选)：存储桶
- `measurement` (string，可选)：每个点写入时使用的测量名称
- `token` (string，可选)：API 令牌

#### 🔵 `influx.setEnabled`
为当前项目启用或禁用数据汇。未启用扩展功能的构建会报告 `enabled: false`。

**参数：**
- `enabled` (bool)：是否将数据点写入 InfluxDB

#### 🔵 `influx.getStatus`
数据汇快照：`enabled` / `isOpen`、端点字段、是否存储了令牌、拉取的计数器（`pointsWritten`、`pointsDropped`、`fieldsSkipped`、`httpErrors`）以及上次写入错误。

**参数：** 无

### 操纵杆命令 - 扩展功能（1）

**注意：** 这些命令属于扩展功能。

操作用户用来控制仪表盘控件的操纵杆。没有任何命令可以打开“操纵杆控制”：那是用户自己的开关。请参阅 [操纵杆](Joysticks.md)。

#### 🔵 `joysticks.rumble`
让操纵杆震动。仅在“操纵杆控制”开启时有效。

**参数：**
- `slot` (int，可选)：哪个操纵杆，`0` 到 `15`。`0` 是操纵杆 1，为默认值
- `strength` (number)：`0` 到 `1`；超出范围的值会被收敛到该区间内。`0` 停止震动
- `durationMs` (int)：持续时间，须大于 `0`。超过上限时截断为 `2000`

**返回值：** 实际使用的 `sent` (bool)、`slot`、`strength` 和 `durationMs`。每个操纵杆每 50 ms 接受一次请求；更早到来的请求也会成功返回，但 `sent: false` 并附带 `reason`。当“操纵杆控制”关闭，或没有已开启且编号匹配的操纵杆时，命令失败并返回 `OPERATION_FAILED`。没有震动电机的操纵杆会忽略该请求。

```javascript
apiCall("joysticks.rumble", { slot: 0, strength: 0.8, durationMs: 250 });
```

### 通知命令 - 扩展功能（8）

**注意：** 这些命令属于扩展功能。

通知面板背后的事件日志。控制脚本或外部客户端在此发布事件，而面板、托盘通知和未读徽标都从中读取数据。请参阅 [通知](Notifications.md)。

#### 🔵 `notifications.post`
发布一个事件。

**参数：**
- `level` (int)：`0` = 信息，`1` = 警告，`2` = 严重
- `channel` (string，可选)：频道 ID，自由格式
- `title` (string，可选)：事件标题
- `subtitle` (string，可选)：事件详情

#### 🔵 `notifications.resolve`
为较早的一个事件发出一条对应的“已解决”信息事件。

**参数：**
- `channel` (string，可选)：频道 ID
- `title` (string，可选)：事件标题
- `subtitle` (string，可选)：事件详情

#### 🔵 `notifications.list`
列出历史事件，最新的在前。

**参数：**
- `channel` (string，可选)：按频道筛选
- `limit` (int，可选)：最大条目数（`0` 为默认值，表示全部）

#### 🔵 `notifications.listChannels`
列出历史中存在的频道 ID。

**参数：** 无

#### 🔵 `notifications.getUnreadCount`
返回未读警告和严重事件的数量。

**参数：** 无

#### 🔵 `notifications.markRead`
清除未读徽标计数器。

**参数：** 无

#### 🔵 `notifications.clearChannel`
清除发布到某一个频道的所有事件。

**参数：**
- `channel` (string)：要清除的频道

#### 🔵 `notifications.clearAll`
清除整个通知历史记录。

**参数：** 无

### 许可证管理命令 - 扩展功能（9）

**注意：** 这些命令存在于商业构建版本中，属于扩展功能。它们报告和更改本机的激活状态；免费试用期也通过同一组接口启动。

#### 🔵 `licensing.getStatus`
获取当前的激活状态。

**参数：** 无

#### 🔵 `licensing.setLicense`
存储许可证密钥但不激活它。

**参数：**
- `licenseKey` (string)：许可证密钥

#### 🔵 `licensing.activate`
使用服务器激活已存储的许可证密钥。

**参数：** 无

#### 🔵 `licensing.validate`
通过服务器重新验证当前许可证。

**参数：** 无

#### 🔵 `licensing.deactivate`
停用本机，释放一个席位。

**参数：** 无

#### 🔵 `licensing.activateOffline`
使用离线许可证证书激活。请参阅 离线激活。

**参数：**
- `path` (string)：证书文件路径

#### 🔵 `licensing.getTrialStatus`
获取本机的试用状态。

**参数：** 无

#### 🔵 `licensing.enableTrial`
为本机启动试用期。

**参数：** 无

#### 🔵 `licensing.getGuardStatus`
运行所有构建时许可证保护检查并报告结果。

**参数：** 无

### MDF4 导出命令 - 扩展功能（3）

**注意：** 这些命令属于扩展功能。

#### 🔵 `mdf4Export.getStatus`
获取 MDF4 导出状态。

**参数：** 无

**返回值：**
```json
{
  "enabled": false,
  "isOpen": false
}
```

#### 🔵 `mdf4Export.setEnabled`
启用或禁用 MDF4 导出。

**参数：**
- `enabled` (bool)：true 启用，false 禁用

#### 🔵 `mdf4Export.close`
关闭当前的 MDF4 文件。

**参数：** 无

### MDF4 播放器命令 - 扩展功能（6）

MDF4 文件播放控制（与 CSV 播放器相同的接口）：

#### 🔵 `mdf4Player.open`
打开 MDF4/MF4 文件进行播放。

**参数：**
- `filePath` (string)：MDF4 文件路径

**示例：**
```bash
python test_api.py send mdf4Player.open -p filePath=/path/to/data.mf4
```

#### 🔵 `mdf4Player.close`
关闭当前的 MDF4 文件。

**参数：** 无

#### 🔵 `mdf4Player.setPaused`
暂停或恢复播放。

**参数：**
- `paused` (bool)：true 暂停，false 恢复

**示例：**
```bash
python test_api.py send mdf4Player.setPaused -p paused=true
```

#### 🔵 `mdf4Player.step`
按指定帧数步进播放器。

**参数：**
- `delta` (int，可选，默认 `1`)：要前进的帧数；负数则向后步退

**示例：**
```bash
python test_api.py send mdf4Player.step -p delta=-1
```

#### 🔵 `mdf4Player.setProgress`
跳转到文件中的位置。

**参数：**
- `progress` (double)：0.0 到 1.0 之间的位置

**示例：**
```bash
python test_api.py send mdf4Player.setProgress -p progress=0.25
```

#### 🔵 `mdf4Player.getStatus`
获取播放器状态。

**返回值：**
```json
{
  "isOpen": true,
  "isPlaying": true,
  "frameCount": 5000,
  "framePosition": 1250,
  "progress": 0.25,
  "timestamp": "00:01:15.678",
  "filename": "data.mf4"
}
```

### 音频驱动命令 - 扩展功能（14）

**注意：** 这些命令属于扩展功能。

#### 🔵 `io.audio.setInputDevice`
选择音频输入设备。

**参数：**
- `deviceIndex` (int)：设备索引

#### 🔵 `io.audio.setOutputDevice`
选择音频输出设备。

**参数：**
- `deviceIndex` (int)：设备索引

#### 🔵 `io.audio.setSampleRate`
设置采样率。

**参数：**
- `rateIndex` (int)：采样率索引

#### 🔵 `io.audio.setNormalization`
将样本发布为 -1.0 到 1.0 范围内的浮点数。默认开启。启用时驱动会自行选择 PCM 格式，因此 `setInputSampleFormat` 和 `setOutputSampleFormat` 不会产生持久效果。

**参数：**
- `enabled` (bool)：是否归一化样本

**返回值：**
```json
{
  "enabled": true
}
```

#### 🔵 `io.audio.setInputSampleFormat`
设置输入样本格式。在启用归一化时会被忽略。

**参数：**
- `formatIndex` (int)：格式索引

#### 🔵 `io.audio.setInputChannelConfig`
设置输入声道配置。

**参数：**
- `channelIndex` (int)：声道配置索引

#### 🔵 `io.audio.setOutputSampleFormat`
设置输出样本格式。在启用归一化时会被忽略。

**参数：**
- `formatIndex` (int)：格式索引

#### 🔵 `io.audio.setOutputChannelConfig`
设置输出声道配置。

**参数：**
- `channelIndex` (int)：声道配置索引

#### 🔵 `io.audio.listInputDevices`
获取输入设备列表。

**返回值：**
```json
{
  "devices": ["Microphone", "Line In"],
  "selectedIndex": 0
}
```

#### 🔵 `io.audio.listOutputDevices`
获取输出设备列表。

**返回值：**
```json
{
  "devices": ["Speakers", "Headphones"],
  "selectedIndex": 0
}
```

#### 🔵 `io.audio.listSampleRates`
获取采样率列表。

**返回值：**
```json
{
  "sampleRates": ["8000", "44100", "48000"],
  "selectedIndex": 2
}
```

#### 🔵 `io.audio.listInputFormats`
获取输入样本格式列表。

**返回值：**
```json
{
  "formats": ["Unsigned 8-bit", "Signed 16-bit", "Signed 24-bit", "Signed 32-bit", "Float 32-bit"],
  "selectedIndex": 0
}
```

#### 🔵 `io.audio.listOutputFormats`
获取输出样本格式列表。

**返回值：**
```json
{
  "formats": ["Unsigned 8-bit", "Signed 16-bit", "Signed 24-bit", "Signed 32-bit", "Float 32-bit"],
  "selectedIndex": 0
}
```

#### 🔵 `io.audio.getConfig`
获取完整的音频配置。

**返回值：**
```json
{
  "normalization": true,
  "selectedInputDevice": 0,
  "selectedOutputDevice": 0,
  "selectedSampleRate": 2,
  "selectedInputSampleFormat": 0,
  "selectedInputChannelConfig": 0,
  "selectedOutputSampleFormat": 0,
  "selectedOutputChannelConfig": 0
}
```

### USB 驱动命令 - 扩展功能（7）

**注意：** 这些命令属于扩展功能。USB 是基于 libusb 的驱动（`BusType::RawUsb`）；在配置之前，先通过 `io.setBusType` 设置 `busType=6` 来选择它。

#### 🔵 `io.usb.setDeviceIndex`
按索引选择 USB 设备。

**参数：**
- `deviceIndex` (int)：USB 设备索引（0 = 占位符）

#### 🔵 `io.usb.setTransferMode`
设置传输模式。

**参数：**
- `mode` (int)：0=Bulk（批量），1=Advanced（高级），2=Isochronous（同步）

#### 🔵 `io.usb.setInEndpointIndex`
连接后选择 IN 端点。

**参数：**
- `endpointIndex` (int)：IN 端点索引

#### 🔵 `io.usb.setOutEndpointIndex`
连接后选择 OUT 端点。

**参数：**
- `endpointIndex` (int)：OUT 端点索引

#### 🔵 `io.usb.setIsoPacketSize`
设置同步（ISO）传输数据包大小，单位为字节。

**参数：**
- `size` (int)：同步传输数据包大小（字节，1-49152）

#### 🔵 `io.usb.listDevices`
获取可用的 USB 设备列表。

**参数：** 无

**返回值：**
```json
{
  "devices": ["USB Device 0"],
  "selectedIndex": 0
}
```

#### 🔵 `io.usb.getConfig`
获取完整的 USB 驱动配置。

**参数：** 无

**返回值：**
```json
{
  "deviceIndex": 0,
  "transferMode": 0,
  "inEndpointIndex": 0,
  "outEndpointIndex": 0,
  "isoPacketSize": 512,
  "inEndpoints": [],
  "outEndpoints": []
}
```

### HID 驱动命令 - 扩展功能（3）

**注意：** 这些命令属于扩展功能。HID 是基于 hidapi 的驱动（`BusType::HidDevice`）；在配置之前，先通过 `io.setBusType` 设置 `busType=7` 来选择它。

#### 🔵 `io.hid.setDeviceIndex`
按索引选择 HID 设备。

**参数：**
- `deviceIndex` (int)：HID 设备索引（0 = 占位符）

#### 🔵 `io.hid.listDevices`
获取可用的 HID 设备列表。

**参数：** 无

**返回值：**
```json
{
  "devices": ["HID Device 0"],
  "selectedIndex": 0
}
```

#### 🔵 `io.hid.getConfig`
获取完整的 HID 驱动配置。

**参数：** 无

**返回值：**
```json
{
  "deviceIndex": 0,
  "usagePage": 0,
  "usage": 0
}
```

### Process I/O（进程输入/输出）驱动命令 - 扩展功能（7）

**注意：** 这些命令属于扩展功能。Process I/O（`BusType::Process`）要么启动一个外部可执行程序，要么附加到命名管道/FIFO；在配置之前，先通过 `io.setBusType` 设置 `busType=8` 来选择它。可执行文件和路径参数会根据与其他面向文件系统命令相同的允许列表进行检查。这些命令只设置程序：启动程序时会弹出项目启动确认提示，无论是谁选择了该程序（见“授权确认提示”）。

#### 🔵 `io.process.setMode`
设置驱动模式。

**参数：**
- `mode` (int)：0=Launch（启动程序），1=NamedPipe（命名管道）

#### 🔵 `io.process.setExecutable`
设置启动模式下使用的可执行文件路径。

**参数：**
- `executable` (string)：可执行文件的绝对路径

#### 🔵 `io.process.setArguments`
设置启动模式下使用的命令行参数。

**参数：**
- `arguments` (string)：Shell 风格的参数字符串

#### 🔵 `io.process.setWorkingDir`
设置启动模式下使用的工作目录。

**参数：**
- `workingDir` (string)：工作目录的绝对路径

#### 🔵 `io.process.setPipePath`
设置命名管道模式下使用的命名管道 / FIFO 路径。

**参数：**
- `pipePath` (string)：命名管道或 FIFO 路径

#### 🔵 `io.process.listRunning`
刷新并返回正在运行的进程列表。

**参数：** 无

**返回值：**
```json
{
  "processes": [],
  "count": 0
}
```

#### 🔵 `io.process.getConfig`
获取完整的进程驱动配置。

**参数：** 无

**返回值：**
```json
{
  "mode": 0,
  "executable": "",
  "arguments": "",
  "workingDir": "",
  "pipePath": ""
}
```

## 使用示例

### 示例 1：检查连接状态

**请求：**
```json
{
  "type": "command",
  "id": "status-1",
  "command": "io.getStatus"
}
```

**响应：**
```json
{
  "type": "response",
  "id": "status-1",
  "success": true,
  "result": {
    "isConnected": false,
    "paused": false,
    "busType": 0,
    "configurationOk": false
  }
}
```

### 示例 2：配置 UART 并连接

`busType` 0 是 UART，1 是网络。`portIndex` 是 `io.uart.listPorts` 返回的列表中的位置，因此请先运行该命令并选择你的开发板索引。`dataBitsIndex` 3 表示 8 个数据位（列表为 5、6、7、8）。

**请求（批量）：**
```json
{
  "type": "batch",
  "id": "uart-setup",
  "commands": [
    {"command": "io.setBusType", "id": "1", "params": {"busType": 0}},
    {"command": "io.uart.setBaudRate", "id": "2", "params": {"baudRate": 115200}},
    {"command": "io.uart.setParity", "id": "3", "params": {"parityIndex": 0}},
    {"command": "io.uart.setDataBits", "id": "4", "params": {"dataBitsIndex": 3}},
    {"command": "io.uart.setStopBits", "id": "5", "params": {"stopBitsIndex": 0}},
    {"command": "io.uart.setPortIndex", "id": "6", "params": {"portIndex": 0}},
    {"command": "io.connect", "id": "7"}
  ]
}
```

### 示例 3：向设备发送数据

首先，将数据编码为 Base64：
```bash
echo -n "Hello World" | base64
# Output: SGVsbG8gV29ybGQ=
```

**请求：**
```json
{
  "type": "command",
  "id": "send-1",
  "command": "io.writeData",
  "params": {
    "data": "SGVsbG8gV29ybGQ="
  }
}
```

### 示例 4：配置网络（TCP 客户端）

```json
{
  "type": "batch",
  "id": "network-setup",
  "commands": [
    {"command": "io.setBusType", "id": "1", "params": {"busType": 1}},
    {"command": "io.network.setSocketType", "id": "2", "params": {"socketTypeIndex": 0}},
    {"command": "io.network.setRemoteAddress", "id": "3", "params": {"address": "192.168.1.100"}},
    {"command": "io.network.setTcpPort", "id": "4", "params": {"port": 8080}},
    {"command": "io.connect", "id": "5"}
  ]
}
```

### 示例 5：启用 CSV 导出

```json
{
  "type": "command",
  "id": "csv-1",
  "command": "csvExport.setEnabled",
  "params": {
    "enabled": true
  }
}
```

### 示例 6：配置仪表盘设置

**请求（批量）：**
```json
{
  "type": "batch",
  "id": "dashboard-setup",
  "commands": [
    {"command": "dashboard.setOperationMode", "id": "1", "params": {"mode": 1}},
    {"command": "dashboard.setFps", "id": "2", "params": {"fps": 60}},
    {"command": "dashboard.setTimeRange", "id": "3", "params": {"seconds": 10}},
    {"command": "dashboard.getStatus", "id": "4"}
  ]
}
```

**Shell 示例：**
```bash
python test_api.py send dashboard.setOperationMode -p mode=1
python test_api.py send dashboard.setFps -p fps=60
python test_api.py send dashboard.setTimeRange -p seconds=10
python test_api.py send dashboard.getStatus
```

### 示例 7：查询可用命令

```json
{
  "type": "command",
  "id": "list-1",
  "command": "api.getCommands"
}
```

返回：
```json
{
  "type": "response",
  "id": "list-1",
  "success": true,
  "result": {
    "commands": [
      {"name": "io.connect", "description": "Open the configured connection"},
      {"name": "io.uart.setBaudRate", "description": "Set UART baud rate"}
    ]
  }
}
```

通过 MCP 调用时，等效请求是 `{"jsonrpc": "2.0", "id": 1, "method": "tools/list"}`，可获得相同的命令界面以及输入模式（input schemas）。

### 快速参考卡

#### 常见工作流程

**配置 UART 连接：**
```bash
python test_api.py send io.setBusType -p busType=0
python test_api.py send io.uart.setBaudRate -p baudRate=115200
python test_api.py send io.uart.setPortIndex -p portIndex=0
python test_api.py send io.connect
```

**配置网络（TCP）连接：**
```bash
python test_api.py send io.setBusType -p busType=1
python test_api.py send io.network.setSocketType -p socketTypeIndex=0
python test_api.py send io.network.setRemoteAddress -p address=192.168.1.100
python test_api.py send io.network.setTcpPort -p port=8080
python test_api.py send io.connect
```

**启用数据导出：**
```bash
python test_api.py send csvExport.setEnabled -p enabled=true
```

**配置仪表盘设置：**
```bash
python test_api.py send dashboard.setOperationMode -p mode=1
python test_api.py send dashboard.setFps -p fps=60
python test_api.py send dashboard.setTimeRange -p seconds=10
python test_api.py send dashboard.getStatus
```

## 从帧解析器、转换脚本和 Canvas 控件中调用 API

Lua 和 JavaScript 项目脚本可以通过 `apiCall()` 调用本参考文档中的命令，无需 TCP 套接字：调用在仪表盘线程上以进程内方式分发。项目自身的脚本属于第一方代码，因此网关对它们不设允许列表、速率限制或负载大小上限。相反，有一小部分操作会拒绝脚本和宏调用：扩展安装、许可证更改、`ui.automation.click` 和 `ui.automation.key`，以及打开或保存非脚本自身的任何项目文件（相关表格见 [帧解析器脚本编写](Frame-Parser.md)）。授权确认提示仅适用于远程客户端，但启动程序除外：无论是谁触发，每个项目都会询问一次。请参阅“授权确认提示”和 [帧解析器脚本编写](Frame-Parser.md)。

```lua
local r = apiCall("project.dataset.list")
if r.ok then
  print("Got " .. #r.result.datasets .. " datasets")
end
```

```javascript
const r = apiCall("dashboard.getStatus");
if (!r.ok) console.warn(r.error);
```

返回结构：`{ ok, result?, error?, errorCode?, errorData? }`。在干运行（dry-run）代码中，`apiCall` 不分发调用，而是返回 `{ ok: false, error: "dryRun" }`（见“干运行无副作用”）。[帧解析器脚本编写 -> apiCall](Frame-Parser.md) 提供了完整的函数签名以及封装 `apiCall` 的专用辅助函数（`clearPlots`、`deviceWrite`、`actionFire`、`setActiveWorkspace` 等）。

`apiCall` 同步运行且从不抛出异常。请在事件发生时将其作为一次性触发器调用；不要每帧都调用它。

## 客户端工具与库

### 官方 Python 客户端

`examples/API Test/test_api.py` 脚本是一个现成的客户端。

**位置：** `examples/API Test/test_api.py`

**功能特性：**
- 用于单条命令的命令行界面
- 交互式 REPL 模式
- 从 JSON 文件批量执行命令
- 测试套件（95+ 个测试）
- 用于脚本编写的 JSON 输出
- 无外部依赖

**用法：**
```bash
# Single command
python test_api.py send io.getStatus

# With parameters
python test_api.py send io.uart.setBaudRate -p baudRate=115200

# Interactive mode
python test_api.py interactive

# Run tests
python test_api.py test

# List all commands
python test_api.py list
```

**安装：**
```bash
cd examples/API\ Test/
python test_api.py --help
```

### 自定义客户端（Python）

```python
#!/usr/bin/env python3
import socket
import json
import time

class SerialStudioAPI:
    def __init__(self, host="127.0.0.1", port=7777):
        self.host = host
        self.port = port

    def send_command(self, command, params=None):
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.connect((self.host, self.port))

        msg = {
            "type": "command",
            "id": f"cmd-{time.time()}",
            "command": command
        }
        if params:
            msg["params"] = params

        sock.sendall((json.dumps(msg) + "\n").encode())
        response = json.loads(sock.recv(65536).decode())
        sock.close()

        return response

    def connect_uart(self, baud=115200, port_index=0):
        self.send_command("io.setBusType", {"busType": 0})
        self.send_command("io.uart.setBaudRate", {"baudRate": baud})
        self.send_command("io.uart.setPortIndex", {"portIndex": port_index})
        return self.send_command("io.connect")

# Usage
api = SerialStudioAPI()
status = api.send_command("io.getStatus")
print(f"Connected: {status['result']['isConnected']}")
```

### 自定义客户端（Node.js）

```javascript
const net = require('net');

class SerialStudioAPI {
    constructor(host = '127.0.0.1', port = 7777) {
        this.host = host;
        this.port = port;
    }

    sendCommand(command, params = {}) {
        return new Promise((resolve, reject) => {
            const client = net.createConnection({ host: this.host, port: this.port });

            const msg = {
                type: 'command',
                id: `cmd-${Date.now()}`,
                command: command,
                params: params
            };

            client.on('connect', () => {
                client.write(JSON.stringify(msg) + '\n');
            });

            client.on('data', (data) => {
                const response = JSON.parse(data.toString());
                client.end();
                resolve(response);
            });

            client.on('error', (err) => {
                reject(err);
            });
        });
    }
}

// Usage
const api = new SerialStudioAPI();
api.sendCommand('io.getStatus')
    .then(response => console.log(response))
    .catch(err => console.error(err));
```

### 自定义客户端（Bash）

```bash
#!/bin/bash

API_HOST="127.0.0.1"
API_PORT="7777"

send_command() {
    local command=$1
    local params=${2:-"{}"}

    local msg=$(cat <<EOF
{
  "type": "command",
  "id": "bash-cmd",
  "command": "$command",
  "params": $params
}
EOF
)

    echo "$msg" | nc $API_HOST $API_PORT
}

# Usage
send_command "io.getStatus"
send_command "io.uart.setBaudRate" '{"baudRate": 115200}'
```

### 其他语言

#### 使用 netcat
```bash
# The API server speaks newline-delimited JSON over a raw TCP socket, not HTTP --
# curl cannot talk to it. Use nc or a language's raw socket API instead.
echo '{"type":"command","id":"1","command":"io.getStatus"}' | nc localhost 7777
```

#### Python（原始套接字）
```python
import socket
import json

sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(("127.0.0.1", 7777))

request = {
    "type": "command",
    "id": "test-1",
    "command": "io.getStatus"
}

sock.sendall((json.dumps(request) + "\n").encode())
response = json.loads(sock.recv(65536).decode())
print(response)

sock.close()
```

#### C# (.NET)
```csharp
using System;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;

var client = new TcpClient("127.0.0.1", 7777);
var stream = client.GetStream();

var request = new {
    type = "command",
    id = "test-1",
    command = "io.getStatus"
};

var json = JsonSerializer.Serialize(request) + "\n";
var data = Encoding.UTF8.GetBytes(json);
stream.Write(data, 0, data.Length);

var buffer = new byte[65536];
var bytes = stream.Read(buffer, 0, buffer.Length);
var response = Encoding.UTF8.GetString(buffer, 0, bytes);
Console.WriteLine(response);

client.Close();
```

## 最佳实践

### 复用同一个连接

打开一次套接字，并在其上发送所有命令。每条命令都新建一个套接字也能工作，但每次都要付出握手开销。每秒轮询一次 `io.getStatus` 的监控循环应该使用一个长连接。

### 批量发送相关命令

批量请求在一行中发送多条命令，并在一个响应中返回所有结果，从而节省往返次数。即使其中一条命令失败，批次中的每条命令仍会执行，因此请阅读 `results` 中的每一个条目。

```json
{
  "type": "batch",
  "commands": [
    {"command": "io.setBusType", "id": "1", "params": {"busType": 0}},
    {"command": "io.uart.setBaudRate", "id": "2", "params": {"baudRate": 115200}},
    {"command": "io.connect", "id": "3"}
  ]
}
```

### 检查每个响应

```python
response = api.send("io.connect")
if not response.get("success"):
    error = response.get("error", {})
    print(f"{error.get('code')}: {error.get('message')}")
```

`EXECUTION_ERROR` 表示命令本身有效，但无法在当前状态下运行，例如未选择端口就发起连接。请使用列表命令（`io.uart.listPorts`、`io.uart.listBaudRates`）查询有效值，而不要硬编码它们。

### 在 finally 块中进行清理

```python
try:
    api.send("io.connect")
    api.send("csvExport.setEnabled", enabled=True)
    # ... do the work ...
finally:
    api.send("csvExport.close")
    api.send("io.disconnect")
```

导出如果保持打开状态，其文件也会一直处于打开状态；连接如果保持打开状态，会让端口在下一次运行时仍处于占用状态。

## 故障排除

### 无法连接到 API 服务器

1. 检查 Serial Studio 是否正在运行，以及**启用 API 服务器**是否已开启（偏好设置，**常规**选项卡，**API 与插件**）。
2. 检查端口。默认端口是 7777；**API 服务器端口**设置或 `--api-port` 可能已更改它。
3. 从另一台机器连接时，检查**允许外部 API 连接**是否已开启、防火墙是否放行该端口，以及客户端是否将访问令牌作为第一行发送。
4. 使用 `nc localhost 7777`（Linux 和 macOS）或“快速入门”中的 Python 客户端进行测试。

### 命令返回错误

`UNKNOWN_COMMAND` 表示命令名拼写错误（名称区分大小写），或者该命令属于扩展功能驱动而你的构建是 GPL 版本。`INVALID_PARAM` 表示某个值超出范围或类型错误。使用 `api.getCommands` 列出当前在线的命令，并使用 `io.uart.listBaudRates`、`io.uart.listPorts` 及其他列表命令查询有效值。

### CONSENT_REQUIRED

Serial Studio 正在为该操作显示“是/否”提示，例如向设备发送数据。请在 Serial Studio 窗口中点击“是”，然后重新发送命令。请参阅“授权确认提示”。

### 批量命令失败

检查该行是否是有效的 JSON、`commands` 是否为非空数组，并先单独测试每条命令。命令的 `id` 是可选的。

### 连接断开

服务器从不主动关闭空闲连接。当你在 1 秒内发送超过 200 条消息、身份验证失败 3 次、发送超过 1 MiB 的单行数据，或者有人更改了 **API 服务器端口**或关闭服务器时，它会关闭你的连接。请参阅“限制”。

### 响应 ID 不匹配

带有 `frames`、`data` 或 `event` 键的行是推送消息，不是响应。请跳过它们，并按 `id` 匹配 `"type":"response"`。请参阅“服务器推送消息”。

### 扩展功能命令不可用

Modbus、CAN 总线、MQTT、MDF4、音频、USB、HID 和 Process I/O 的命令不会注册到 GPL 构建中，GPL 构建会返回 `UNKNOWN_COMMAND`。在官方二进制程序中，扩展功能需要处于有效授权或 14 天试用期内（试用期在首次启动时开始，需要互联网连接）。请参阅 Pro 与免费版对比。

### 执行错误

`EXECUTION_ERROR` 表示命令在当前状态下执行失败。请检查前置条件（更改总线类型前必须先断开连接）、设备配置是否有效，以及硬件是否存在（串口是否已接入）。

## 高级主题

### 集成示例

**LabVIEW：** 使用 LabVIEW 的 TCP/IP VI 与 API 服务器通信。

**MATLAB：**
```matlab
t = tcpclient('127.0.0.1', 7777);

request = struct('type', 'command', 'id', 'matlab-1', 'command', 'io.getStatus');
write(t, [jsonencode(request), newline]);

response = read(t);
data = jsondecode(char(response));

clear t;
```

**Docker：**
```bash
docker run -it --network host my-automation-script
```

在容器内部，连接到 127.0.0.1:7777。

## MCP（Model Context Protocol，模型上下文协议）集成

Serial Studio 内置了一个 **MCP（Model Context Protocol，模型上下文协议）服务器**，将 API 服务器功能暴露给 Claude 和 ChatGPT 等 AI 模型。随后，AI 助手可以直接根据自然语言指令控制 Serial Studio：连接设备、读取传感器数据、发送命令和管理导出。

### 工作原理

MCP 处理程序将 Serial Studio TCP API（端口 7777）封装在符合 MCP 规范的接口中。任何支持 MCP 的客户端都可以将 460 多个 API 命令作为工具进行发现和调用。同一个套接字同时服务两种协议：JSON-RPC 2.0 消息按 MCP 回应，`{"command": ...}` 信封按 TCP API 回应。

每个工具都带有 `title` 以及遵循应用内助手安全级别的 MCP 注解：读取和查询类带 `readOnlyHint`，删除、清除、打开并替换、凭据和设备控制类带 `destructiveHint`，可逆的项目或应用设置则两者都不带。许可证变更和进程启动器不会列出。注解只是对工具的描述；它从不授权调用，因为每次调用都要经过与 TCP API 相同的远程门禁和授权确认提示。服务器支持协议修订版本 2024-11-05、2025-03-26 和 2025-06-18：对于客户端在 `initialize` 中提供的版本号，若是上述版本则原样回显，否则统一回应 2025-06-18。

### 会话规则

第一条 JSON-RPC 消息会将一个连接变为 MCP 会话。此后它只接收回复：不会再有帧广播、原始设备数据或连接事件到达该连接，因此客户端可以按行以 JSON-RPC 格式读取流。遥测数据通过请求读取：对 `serialstudio://frame/current` 使用 `resources/read`，或者轮询 `dashboard.getData` 或 `dashboard.tailFrames`。

五个连接级推送命令（`mirror.subscribe`、`mirror.setRate`、`mirror.unsubscribe`、`stream.subscribe` 和 `stream.unsubscribe`）在 MCP 会话上会被拒绝。作为工具调用时，它们返回一个指出拉取路径的 `isError` 结果；作为 `{"type":"command"}` 行发送时，它们返回带有相同文本的 `EXECUTION_ERROR`。从不发送 JSON-RPC 的普通 TCP 客户端会继续接收广播。

### 错误

失败的工具调用（包括被门禁拒绝的调用）会返回成功的 JSON-RPC 响应，其结果的 `isError: true`。第一个文本块包含消息。第二个文本块包含紧凑 JSON，其中有 `error`（`code`、`message`，以及存在时的 `data`）、`tool`、`providedArguments`，并且当原因是参数错误时，还包含 `parameter`、`receivedValue`、`receivedType` 和 `suggestion`。`receivedType` 使用 JSON 名称 `string`、`number`、`boolean`、`object`、`array` 和 `null`。

只有协议错误才是 JSON-RPC 错误：解析错误、无效请求、`initialize` 之前的调用、未知方法、缺少工具名、未知工具，以及 `arguments` 不是对象（`-32602`）。

### 资源

`resources/list` 和 `resources/read` 暴露当前帧。不支持资源订阅：`initialize` 不宣告 `subscribe` 能力，且 `resources/subscribe` 和 `resources/unsubscribe` 回应 `-32601`。

### 使用场景

- 让 Claude “连接到串口并开始记录日志”，无需编写任何代码
- 让 AI 助手自动化测试序列（连接 → 配置 → 导出 → 断开）
- 使用 ChatGPT 分析实时传感器数据并建议配置更改
- 编写由 AI 模型驱动的硬件在环（HIL）测试脚本

### MCP 快速上手

1. 在 Serial Studio 中启用 API 服务器（偏好设置 → 常规 → API 与插件 → 启用 API 服务器）。
2. **Claude Code 或 Cowork：** 从 Claude 目录安装 **Serial Studio** 插件（`serial-studio`）。该插件会启动桥接程序、列出工具，并捆绑一个技能包，说明前置条件、先读取的工作流程以及授权确认提示；无需编辑任何配置文件。其源代码位于 https://github.com/Serial-Studio/claude-plugin。
3. **Claude Desktop 或其他 MCP 宿主程序：** 按照 MCP Client 示例 README 的说明，将宿主程序指向桥接脚本 `examples/MCP Client/claude_desktop_bridge.py`，或者将支持 TCP 的 MCP 客户端直接连接到 7777 端口。
4. 现在模型可以将任何列出的 API 命令作为 MCP 工具调用。当 Serial Studio 未运行或 API 服务器关闭时，桥接程序会在十秒内退出，并在最后一行日志中写明需要在偏好设置中开启的选项。

示例目录中的 **[MCP Client 示例](https://github.com/Serial-Studio/Serial-Studio/tree/master/examples/MCP%20Client)** 是一个完整可运行的客户端。

### 相关链接

- [API Test 示例](https://github.com/Serial-Studio/Serial-Studio/tree/master/examples/API%20Test)：覆盖所有 API 命令的 Python 测试套件。
- “自动化使用场景”（非 AI 自动化模式）。

## 更多资源

- **示例代码**：`examples/API Test/`（客户端、REPL 和冒烟测试位于 `test_api.py`）
- **测试套件**：`examples/API Test/test_api.py test`
- **MCP 客户端**：`examples/MCP Client/`
- **帮助中心**：[入门指南](Getting-Started.md)
- **获取帮助**：阅读 [常见问题](FAQ.md) 和 [故障排除](Troubleshooting.md)，然后在 [GitHub](https://github.com/Serial-Studio/Serial-Studio/issues) 上搜索或提交议题，并附上你的使用场景详情。对于安全问题，请私下联系维护者，不要提交公开议题。

## 更新日志

### 版本 4.1.0（2026 年 9 月）
- **变更**：MCP 连接只接收回复；帧、原始数据和连接事件广播不再发送到该连接，且在该连接上拒绝 `stream.subscribe` / `mirror.subscribe`
- **变更**：MCP 工具失败现在返回带诊断信息的 `isError` 结果，而不再是 JSON-RPC 错误；不再宣告 `resources/subscribe`，且该请求回应 `-32601`
- **新增**：用于共享 Lua 和 JavaScript 库的 `project.transformLibrary.get` / `set` / `dryRun`（`language` 参数）
- **新增**：`project.workspace.profile.list` / `add` / `update` / `remove` / `select`
- **变更**：`project.workspace.addWidget` 按数据集标识存储磁贴并回显 `datasetUniqueId`；分组移动时会重新计算 `relativeIndex`

## 许可证

API 服务器遵循其所在构建版本的许可证：开源构建遵循 GPL-3.0-or-later，扩展功能部分遵循相应的商业许可条款。请参阅 Pro 与免费版对比 和 LICENSE 文件。

## 贡献

欢迎在 [GitHub](https://github.com/Serial-Studio/Serial-Studio/issues) 提交错误报告、客户端库、封装库和文档修正。
