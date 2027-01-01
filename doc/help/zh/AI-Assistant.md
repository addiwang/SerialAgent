# AI 助手

你的 Arduino 打印 `23.5,1013`，而你想在学习项目编辑器之前就先看到曲线图。打开助手（Assistant），输入：

> 添加一个波特率为 115200 的 UART 数据源，并绘制两个逗号分隔的数值。

助手会用一张卡片回复，卡片显示它想要执行的命令（`project.source.add` 及其参数）以及两个按钮：**Approve**（批准）和 **Deny**（拒绝）。点击 **Approve** 后，该数据源就会出现在项目编辑器中。读取项目信息是自动进行的；任何会修改项目的操作都会先等你确认。之后仍需要由你选择串口并在工具栏上点击连接，随后曲线就会填充起来。

AI 助手是内置于 Serial Studio 的聊天面板。它调用与 API 所暴露的相同命令，并用这些命令设置数据源、曲线图和控件，以及编写把每一行传入数据拆分成数值的小脚本。模型服务由你自己选择：可以是某个服务商的 API 密钥（付费或免费额度，费用由该服务商收取），也可以是你本机上的模型服务器。

> **路线图功能（M2）。** AI 助手面板是 SerialAgent 开源路线图的规划功能（M2），SerialAgent 按开源路线图逐步实现。以下保留其完整技术说明，供功能可用及了解设计时使用。操作员部署模式（`--runtime`）会隐藏该面板。

## 首次运行

1. 打开助手：点击仪表盘任务栏上的 **AI Assistant**（AI 助手）项，或使用**项目编辑器**工具栏上的 AI 命令。
2. 在顶部栏选择一个服务商（provider）。如果你没有偏好，可选择 Anthropic。密钥来自你在该服务商自己的账户，费用由服务商收取，与 SerialAgent 无关；“获取密钥”一节列出了注册链接。**Local model**（本地模型）选项不需要密钥。
3. 点击空对话卡片上的 **Open API Key Setup**（打开 API 密钥设置），粘贴密钥并保存。详情见下文“获取密钥”。
4. 输入请求并按 **Enter**。
5. 在每张卡片上点击 **Approve**（批准）。

## 它能做什么

项目编辑器能做的大多数事情，助手都能代劳，但有两点例外：

- **它不触碰正在运行的连接。** 除非你在顶部栏设置菜单中勾选了 **Allow device control**（允许设备控制），否则打开或关闭端口、修改驱动设置、向设备写入字节，以及在窗口本身执行点击或键入（`ui.automation.click`、`ui.automation.key`）都会被拒绝。规则见下文“安全分级”。
- **它不能修改许可或授权状态。** `licensing.*` 变更类命令以及进程启动/结束命令 `system.exec` 和 `system.kill` 被彻底阻止。

当你询问它尚不了解的功能时，它会读取对应的手册页面（见下文“文档查询”）。

典型请求示例：

- “列出这个项目中的数据源。”
- “为 Arduino 添加一个 UART 数据源，波特率 115200，帧结束符设为 `\n`。”
- “写一个 CSV 帧解析器（把设备发来的每一行拆分成数值的小脚本），包含三个浮点数和一个状态字节。”
- “为这些遥测数据推荐合适的仪表盘控件。”
- “帮我搭一个名为 *Engine*（发动机）的工作区，包含转速表、油压曲线和报警面板。”
- “给数据集 *Speed* 添加一个滑动平均转换。”
- “打开画布控件的文档，带我一步步写一个罗盘绘制脚本。”

空对话卡片上的四个标签（chip）是入门提示词，每次显示卡片时都会重新洗牌排列。点击其中一个即可发送该提示词。

## 选择服务商

内置接入了八个服务商。你在顶部栏的下拉框中选择一个，每个服务商各自保留自己的模型选择。

| 服务商 | 默认模型 | 说明 |
|---|---|---|
| **Anthropic**（Claude） | Haiku 4.5 | 也可选择 Sonnet 4.6、Sonnet 5、Opus 4.7、Opus 4.8 和 Fable 5。Sonnet/Opus 支持扩展思考（extended thinking）。 |
| **OpenAI** | GPT-5 mini | 也可选择 GPT-5.2 和 GPT-5.2 Chat、GPT-4.1、GPT-4.1 mini、GPT-4o 和 GPT-4o mini。具备推理能力的模型以 `reasoning_effort: none` 运行。 |
| **Google Gemini** | 2.5 Flash（免费档） | 可选：2.5 Flash（免费档）、2.5 Pro、2.0 Flash（免费档）。免费档模型运行在 AI Studio 免费额度上；2.5 Pro 按服务商资费计费。 |
| **DeepSeek** | deepseek-chat（V3） | 也可选择 `deepseek-reasoner`（R1）。 |
| **Groq** | llama-3.3-70b-versatile | 免费额度，有每日限额。 |
| **Mistral** | mistral-large-latest | 模型选择器列出其他 Mistral 模型。 |
| **OpenRouter** | anthropic/claude-haiku-4.5 | 一个密钥即可访问 Anthropic、OpenAI、Google、Meta、DeepSeek、Mistral 和 Qwen 的模型路由；部分路由带 `:free` 标记。 |
| **Local model**（本地模型） | （你的服务器已加载的任何模型） | 兼容 OpenAI 接口的本地端点。数据不会离开你的机器。 |

每个服务商都会流式输出回复并支持工具调用（tool calling）。Anthropic 和 Gemini 2.5 还会显示模型的思考过程。

### 本地模型

AI 助手的 Local（本地）服务商只需要基础 URL（base URL），不需要 API 密钥。默认是 `http://localhost:11434/v1` 上的 Ollama。要指向其他服务器，请打开 **Manage API keys…**（管理 API 密钥…），编辑 Local 卡片上的 URL 字段，然后点击 **Apply**（应用）。卡片上还有一个 **Context window**（上下文窗口）字段（模型可接受的 token 数；对话框接受 1024 到 1048576）。请将其设为模型实际标称的上下文长度，因为大于服务器已加载上下文长度的数值可能会把系统提示词挤出每次请求。常见的其他本地服务地址：

- LM Studio：`http://localhost:1234/v1`
- llama.cpp `llama-server`：`http://localhost:8080/v1`
- vLLM：`http://localhost:8000/v1`

模型选择器会列出服务器上已安装的所有模型；拉取新模型后，点击 URL 字段旁边的刷新图标可重新查询列表。工具调用在任何支持 OpenAI 函数调用（function-calling）格式的模型上都可用。小模型在较长的工具调用链上容易丢失上下文主线。

### 获取密钥

空对话卡片上有一个 **Get a key from <provider>**（从 <provider> 获取密钥）链接，点击可打开该服务商的注册页面。注册并复制密钥后，打开 API 密钥对话框粘贴进去。你可以从空对话卡片上的 **Open API Key Setup** 进入该对话框，也可以从顶部栏扳手图标设置菜单中的 **Manage API keys…** 进入；两条路径打开的是同一个对话框。它只显示 **Key set**（已设置密钥）/ **No key**（无密钥）的状态标签，从不显示密钥本身。密钥如何存储见下文“隐私与发送内容”。

在同一个对话框中，你还可以更换服务商或模型，或撤销（revoke）某个密钥。撤销当前服务商的密钥会让你退回欢迎界面，直到粘贴一个新密钥。

## 一轮对话如何运行

助手通过执行命令来修改你的项目。读取命令自动执行；任何修改项目的命令都会弹出带 **Approve** 和 **Deny** 按钮的卡片。
```mermaid
flowchart TD
    A["You type a message"] --> B["Assistant streams its reply<br/>(text + tool calls)"]
    B --> C{"Tool call?"}
    C -- "Read-only<br/>(safe)" --> D["Auto-executed,<br/>result fed back to model"]
    C -- "Mutating<br/>(confirm)" --> E["Card shows in chat<br/>with Approve / Deny buttons"]
    C -- "Always confirm<br/>(destructive)" --> E
    C -- "Device-gated<br/>or blocked" --> F["Refused unless<br/>device control is on.<br/>Model is told and continues."]
    E -- "Approve" --> D
    E -- "Deny" --> G["Reported back to model;<br/>turn continues"]
    D --> B
    G --> B
    B --> H["Final answer in chat"]
```

每次工具调用都会在聊天中显示为一张可展开的小卡片：包含命令名称、参数，以及运行后的结果。点击卡片可查看发送了什么、返回了什么。

一轮对话最多运行 25 次工具调用。第 26 次会显示为 **Blocked**（已阻止）卡片，不再运行后续工具，并强制助手进行总结；发送一条后续消息即可继续。

### 安全分级

读取命令自行运行，修改命令先询问你。少数几类操作（设备连接、许可管理、启动程序）保持限制，除非下文另有说明。每个命令在 `app/rcc/ai/command_safety.json` 中带有五种分级之一：

| 分级 | 行为 | 示例 |
|---|---|---|
| **Safe**（安全） | 自动运行，无提示。只读检查。 | `project.group.list`、`dashboard.getStatus`、`io.uart.listPorts`，以及所有 `get*` 和 `*.list`；`fs.write` 和 `fs.append` 也算在内，但仅限工作区的 `AI/` 文件夹 |
| **Confirm**（确认） | 弹出带 **Approve** / **Deny** 按钮的卡片。任何修改项目的命令都归入此类。开启 **Auto-approve edits**（自动批准编辑）时跳过（见下方开关表）。 | `project.group.add`、`project.dataset.update`、`project.workspace.add`、`project.template.apply` |
| **Always confirm**（始终确认） | 与 Confirm 类似，但**即使开启 Auto-approve edits 也仍然会询问**。破坏性敏感类别：删除 / 清空 / 新建 / 打开并替换 / 安装 / 卸载，外加 MQTT 凭据 + TLS 配置和控制回路安装。 | `project.new`、`project.group.delete`、`fs.delete`、`sessions.delete`、`controlScript.setCode`、`project.mqtt.publisher.setConfig` |
| **Device-gated**（设备门控） | 默认阻止；只有在勾选 **Allow device control** 后才会变为 **Always confirm**。包括驱动设置、连接状态，以及任何向设备写入字节的操作。 | `io.connect`、`io.disconnect`、`io.setPaused`、`io.writeData`、`console.send`、所有驱动的 `set*`，以及像用户一样操作窗口的 `ui.automation.click` / `ui.automation.key` |
| **Blocked**（阻止） | 直接拒绝；没有任何开关能解除阻止。模型会被告知该命令不可用。若要运行进程，助手会编写一个控制回路脚本（`controlScript.setCode`，Always confirm 级别），由你先阅读代码。 | `licensing.activate`、`licensing.enableTrial`、`licensing.setLicense` 及其他 `licensing.*` 变更命令，外加 `system.exec` 和 `system.kill` |

助手执行的破坏性操作有自动快照兜底；参见[备份与恢复](Backup-Recovery.md)恢复快照，或直接要求助手撤销更改。

助手的修改作用于当前打开的项目，而不是你的 `.ssproj` 文件。需要点击保存项目才能保留这些修改。在你保存之前，该项目的自动保存保持关闭，因此你自己的手动修改也会等待同一次保存。

你可以批准单次调用（**Approve**），或者在助手连续排入多个修改时一次性批准整批（**Approve all**，批准全部）。拒绝操作会被记录并告知助手。助手通常会提出替代方案或后退一步，而不是盲目重试。

新命令在显式打标签之前默认为 **Confirm** 级别，因此新增一个 API 方法不会悄悄赋予助手新的能力。顶部栏扳手图标设置菜单中的两个开关用于微调这些分级：

| 开关 | 作用 |
|---|---|
| **Auto-approve edits**（自动批准编辑） | 不经询问直接运行 **Confirm** 级别的项目修改。Always confirm、Device-gated 和 Blocked 命令不受影响。 |
| **Allow device control**（允许设备控制） | 在经过一次性警告提示后，解除 Device-gated 命令的封锁。每次调用仍然需要批准，即使开启了 Auto-approve edits 也一样。 |

## 输入框（Composer）

底部的横条就是输入区：输入提示词并按 **Enter** 发送。最右侧的圆形按钮是 **Send**（发送）。在模型生成回复期间，它会变成 **Cancel**（取消），点击可停止流式输出；已经输出的内容会保留在聊天中。消息列表下方的一条细动画条纹表示它仍在工作。

回形针图标（悬停提示 **Attach files**，附加文件）会打开文件选择器；把文件或文件夹拖入聊天窗口效果相同，而文件夹只能通过拖拽添加。每个附件在输入框上方显示为一个标签，标明类型和大小。点击标签上的关闭按钮即可移除它，助手随之失去读取该文件的权限。附件会随你的下一条消息一起发出，发出的消息会按名称列出它们。

助手实际收到的内容取决于文件类型：

| 附件类型 | 发送方式 |
|---|---|
| PDF | 整个文件发送给服务商，由服务商读取其文字、表格和图形。仅限 Anthropic、OpenAI、Gemini 和 OpenRouter。 |
| 图片（PNG、JPEG、GIF、WebP） | 整个文件发送给服务商。支持 Anthropic、OpenAI 和 Gemini；在 OpenRouter 上支持 Anthropic、OpenAI 和 Google 的模型。 |
| 不超过 256 KB 的文本文件 | 其内容直接放入你的消息正文中，支持所有服务商。 |
| 文件夹，或更大的文本文件 | 只把它的路径放进你的消息中。助手在需要时会用自己的文件工具分段读取。 |
| 其他文件（音频、视频、办公文档、压缩包） | 不发送。面板会指出需要移除的是哪个文件。 |

如果所选服务商无法接收某个待发送的附件，面板会以红色显示原因，消息不会被发出。请移除该文件或更换服务商。附件限制为每条消息总计不超过 12 MB。

关于 PDF 的注意事项：

- **长度。** 服务商对页数和上下文有限制。很长的参考手册可能被拒绝；错误会返回到聊天中。当整份文档放不下时，请只附加你需要的章节。
- **费用。** 该文件会随后续的每条消息再次发送，直到较早的对话轮次被从历史记录中裁剪。用完一份文档后请新建聊天。
- **重新打开聊天。** 保存的聊天只保留附件的名称，不保留文件本身。当你重新打开聊天，或切换到无法读取该文件的服务商时，助手会被告知该文件已不再附加；重新附加后即可继续。

附加的文件是只读的，当你新建聊天或切换到另一个聊天时，读取权限即告结束。

## 聊天与记忆

聊天侧边栏列出你的聊天记录。你可以从这里新建聊天或在聊天之间切换，也可以重命名（**Rename...**）、在新聊天中继续（**Continue in new chat**）或删除（**Delete**）某条聊天。

顶部栏设置菜单中的 **Assistant memory**（助手记忆）项默认开启。助手可以提议记住一条简短事实，存储前会有一个标签向你确认。同一菜单中的 **Manage memory…**（管理记忆…）会打开 **Assistant Memory**（助手记忆）对话框，你可以在其中添加和删除事实。已记住的事实会随对话轮次一起发送给你的服务商。

## 隐私与发送内容

你发送的每条消息都会发给你选择的服务商，因此在粘贴任何敏感内容之前请先阅读本节。

- **每轮都发送的内容**：你的消息、截至目前的对话历史、工具目录、开启记忆时的已记住事实，以及实时项目状态的快照（数据源、分组、数据集、帧解析器代码、转换脚本等；与你的 `.ssproj` 将包含的 JSON 相同）。帧解析器脚本和转换脚本都是该快照的一部分。在进入模型上下文之前，密钥/凭据等秘密信息会从快照和工具负载中被抹除。
- **不发送的内容**：实时遥测数据、原始串口字节、仪表盘曲线帧、CSV/MDF4 日志、Historian 数据库，以及任何*其他*服务商的 API 密钥。
- **随你的消息一起发送的内容**：你附加的每个 PDF、图片和小文本文件的完整内容，且不会像工具结果那样经过凭据清洗。附加文件前请先检查其中是否含有秘密信息。
- **在工具读取时发送的内容**：助手打开的任意文件的内容，包括附加的文件夹、大文本文件，以及它在 `source/` 下读取的应用源码。
- **存储：API 密钥。** 在本机设置中经过混淆处理，使用由机器指纹派生的密钥进行加扰。这样它不会以明文出现在设置文件中，在另一台机器上也无法使用；但它不是严格的加密，因此不能保护密钥免于已掌握你用户账户的人读取。
- **存储：对话历史。** 应用数据目录中的本地 JSON 文件（每个聊天一个文件，外加一个索引）；重启应用后依然存在。在聊天侧边栏中删除聊天会同时删除其文件。

如果你的项目文件在帧解析器或转换脚本中包含商业固件代码或专有协议笔记，这些文本会随每一轮对话传到服务商那里。此时应以服务商的数据处理政策为准，而不是以 Serial Studio 的政策为准。

## 文档查询

当你询问某个功能时，助手会用 `meta.fetchHelp` 读取对应的手册页面（只读，Safe 级别）。页面来自 Serial Studio GitHub 仓库中该构建所对应的提交，因此需要互联网连接；本地编译且不带提交信息的构建会回退到 `master` 分支。如果猜测的页面名称返回 404，它会先抓取 `help.json`（页面索引）再重试。

在编写或修改脚本之前，它会调用 `meta.fetchScriptingDocs`，该命令返回九类参考文档之一的 API 说明：七种脚本类型（`frame_parser_js`、`frame_parser_lua`、`transform_js`、`transform_lua`、`output_widget_js`、`painter_js`、`control_script_js`）以及 `sdk_js` 和 `sdk_lua`（返回生成的 SerialStudio SDK 源码本身）。这就是为什么它写出的帧解析器使用的是真实存在的 API，而不是凭空编造的函数名。

`meta.searchDocs` 搜索随附的帮助文档和脚本文档。`meta.loadSkill` 加载十八个专题技能简报之一，例如 `frame_parsers`、`transforms`、`mqtt`、`can_modbus` 或 `alarms`。

## 阅读应用源码

AI 助手可以读取 Serial Studio 自身的源码，该源码包随支持它的构建打包在可执行文件中。询问驱动为什么重连，或者某个项目键映射到哪个字段，答案直接来自你正在运行的构建的代码。源码包位于虚拟只读前缀 `source/` 下（使用 `fs.read` 读取 `source/core/Devices/IO/Drivers/CANBus.cpp`，使用 `fs.search` 搜索 `path: "source/core"`）；不带 `path` 的 `fs.search` 绝不会遍历它。源码不会解包或下载到磁盘，未打包源码的构建会回答 `source_unavailable`。助手打开的文件会成为对话的一部分，随之发送给你的服务商。

## 项目模板

在 AI 助手中，让它“使用一个模板”时，它会先调用 `project.template.list`（Safe 级别），再调用 `project.template.apply`（Confirm 级别）。**应用模板会替换当前打开的项目**并丢弃未保存的状态；传入 `dryRun:true` 可先预览将会丢弃哪些内容。

| 模板 id | 得到的内容 |
|---|---|
| `blank` | 一个默认的 UART 数据源，别无其他。 |
| `imu_uart` | 通过 UART 的 9-DOF IMU（加速度计、陀螺仪、磁力计），逗号分隔解析器。 |
| `gps_uart_nmea` | 通过 UART 的 GPS，NMEA 0183（`$GPGGA`），带地图控件。 |
| `scope_multichannel_uart` | 通过 UART 的 8 个数值通道，每个通道一条曲线。 |
| `telemetry_udp` | 带 5 个通道的 CSV 解析器。它不会配置 UDP 监听端；需要你自己设置。 |
| `mqtt_subscriber` | MQTT 订阅端骨架，带一个占位分组。需要随后自行配置代理服务器。 |

## 常见问题

**助手能离线工作吗？**
使用 **Local model**（本地模型）服务商（Ollama、llama.cpp、LM Studio 或 vLLM；base URL 可配置，因此任何兼容 OpenAI 接口的服务器都行）时可以离线工作。通过 `meta.fetchHelp` 获取文档需要互联网连接；其余功能均可离线运行。云端服务商则需要网络连接。

**它能向我的设备写入数据吗？**
不能直接写入。`console.send` 和 `io.writeData` 属于设备门控命令（在你勾选 **Allow device control** 之前被阻止，勾选后每次调用仍需批准）。助手可以编写调用 `deviceWrite()` 或 `actionFire()` 的帧解析器、转换或画布脚本；批准前你会阅读代码，连接后这些脚本会在收到传入帧时运行，因此请仔细检查逻辑，特别是每收到一帧就写一次设备的脚本。对于一次性发送的命令，请使用[输出控件](Output-Controls.md)。MQTT 代理凭据属于 Always confirm 级别，且 `getConfig` 从不返回已存储的密码。

**为什么我的项目状态会出现在提示词中？**
AI 助手会发送一份当前打开项目的快照，以便回答“配置了哪些数据源？”、“哪些数据集接入这个分组？”或“帧解析器做的是不是我想的那样？”之类的问题，而无需先运行十次只读工具调用。

**助手建议了一个不存在的 API 调用。**
直接告诉它。它会通过 `meta.listCommands` 或 `meta.describeCommand` 自行纠正。同一服务商下更大规模的模型编造命令的情况更少。

**我在哪里报告 bug 或错误回答？**
在 Serial Studio GitHub 仓库提交 issue（问题报告），附上提示词、回复内容，最好再附上项目文件（或精简后的复现样例）。服务商名称和所用模型也有助于排查。

## 另请参阅

- [API 参考](API-Reference.md)：助手所调用的命令集合。
- [项目编辑器](Project-Editor.md)：助手代你编辑的编辑器。
- [备份与恢复](Backup-Recovery.md)：支撑每次恢复与撤销的滚动快照。
- 功能可用性说明：功能可用性对照表。
