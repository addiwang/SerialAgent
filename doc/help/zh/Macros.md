# 宏

你可能希望在每次会话开始时向开发板发送相同的命令，或者无需点开三个面板就能检查链路状态。宏窗口就是为此设计的：输入一条命令并读取回复，或者保存一段简短的 JavaScript 或 Lua 脚本，在需要时运行。

## 概述

SerialAgent 中的每个操作都是一个具名命令，例如 `io.connect` 或 `project.dataset.add`。宏窗口在应用内部运行它们，无需开启 API 服务器。

宏在所有构建中都可用，包括 GPL 构建。窗口只在作者模式下打开：在运行模式（操作员）部署中，宏命令不起作用。命令目录取决于当前运行的构建注册了哪些命令；构建未包含的驱动所提供的命令不会列出，调用它会返回未知命令错误。

按 **Ctrl+K**（macOS 上为 **Cmd+K**）打开[命令面板](Command-Palette.md)，输入 `Macros` 并按 Enter。**宏** 条目位于 **工具** 类别下，从主窗口和仪表盘都能打开命令面板找到它。主工具栏上也有 **宏** 按钮，位于远程附加和问题按钮旁边。

窗口左侧窗格是命令目录：一个搜索框、按作用域分组的命令列表，以及所选命令的文档面板。右侧窗格包含 **终端** 和 **脚本** 两个选项卡。

宏会立即生效：它可以不经确认提示就修改你的项目，并向已连接的设备写入数据。宏在应用中以本地用户身份运行，中间没有远程客户端参与。

## 快速上手

1. 按 **Ctrl+K**，输入 `Macros`，然后按 Enter。
2. 打开 **脚本** 选项卡。其中已预填一个 JavaScript 入门宏，它调用 `api.getCommands` 并打印前五个命令名称（此处缩写为一个）。
3. 点击 **运行宏** 按钮（播放图标）。窗口切换到 **终端** 选项卡并打印如下输出；`N` 是你所用构建中的命令数量。入门宏在每行末尾加 `\n`，因此条目之间会出现空行：

```text
> [macro] run (js)
Hello from Serial Studio! N commands available.

  api.getCommands - Returns every command the live server exposes ...

  ...
[macro] finished
```

4. 切回 **脚本**，编辑宏并再次运行。先点击 **验证宏** 可以在不执行任何代码的情况下发现语法错误。

要与开发板通信，请先在主窗口连接设备，然后将宏替换为下面这段。`apiCall(name, params)` 运行一条命令并返回 `{ ok: true, result: ... }` 或 `{ ok: false, error: "..." }`；这三行检查第二种返回形式。`console.send` 使用控制台的行尾符和编码设置。没有设备连接时它不写入任何内容，但仍会回复 `sent: true`，因此如果这一点很重要，请先检查 `io.getStatus` 的 `isConnected`：

```javascript
const reply = apiCall("console.send", { data: "LED ON" })
if (!reply.ok)
  throw new Error(reply.error)
```

## 终端选项卡

宏窗口的终端选项卡每行运行一条命令。底部的输入行接收一个命令名，后跟一个可选的 JSON 参数对象：

```text
io.getStatus
project.getStatus
project.group.add { "title": "Sensors", "widgetType": 5 }
```

前两行只读取状态。第三行向当前打开的项目添加一个标题为 `Sensors` 的分组；`5` 是 `widgetType` 的 `NoGroupWidget` 值，即一个容纳相关数据集的普通容器。

命令名后的空白字符标志参数的开始。参数必须能解析为 JSON 对象；格式错误的对象或 JSON 数组会在派发任何操作之前，被拒绝并提示 `Invalid parameter JSON` 或 `Parameters must be a JSON object`。按 Enter 或点击 **运行命令** 按钮即可运行该行。滚动缓冲区会先回显带有 `>` 前缀的该行，然后以缩进 JSON 打印回复，其结构与 API 服务器在线路上发送的形状一致，未知命令的错误对象也包含在内。

输入第一个词元时，输入行上方会弹出补全窗口。它先列出所有以该词元开头的目录名称，再列出所有包含该词元的名称。**上** 和 **下** 在弹出列表中移动，**Tab** 或 **Enter** 接受高亮名称，**Esc** 关闭弹出列表。接受补全会插入名称以及参数骨架：每个参数对应一个键，并根据参数类型预填 `""`、`0`、`false`、`[]` 或 `{}`。在目录中双击某个命令也会插入相同的骨架。

弹出列表关闭时，**上** 和 **下** 用于调出更早输入的行。历史记录只在当前会话内保留。**清空输出** 按钮清空滚动缓冲区，右键菜单提供 **复制**、**全选** 和 **清空**。

## 命令目录

宏窗口左侧窗格是命令目录。其搜索框按命令名称和描述筛选列表。列表按作用域分组，作用域即名称中第一个点之前的部分；每行显示点后面的动词，下方显示描述。选中某一行，或在终端选项卡的输入行中输入精确的命令名，会在列表下方的文档面板中填入完整名称、描述，以及每个参数的 `name (type)` 形式，命令必需的参数后面带星号。没有参数的命令显示 `No parameters`。

## 脚本选项卡

脚本选项卡包含宏编辑器（针对所选语言提供语法高亮的代码编辑器）和一个工具栏。工具栏按钮是图标；将鼠标悬停在上面可看到下文使用的名称。

| 控件 | 作用 |
|------|------|
| **JavaScript** / **Lua** | 选择宏语言和语法高亮器。切换时，如果编辑器为空或仍保留着未编辑的入门宏，则用另一种语言的入门宏替换；已编辑的文本会保留。 |
| **加载宏** | 将 `.js` 或 `.lua` 文件打开到编辑器中。文件后缀决定语言。 |
| **保存宏** | 将编辑器文本写入文件。默认后缀跟随所选语言。 |
| **验证宏** | 编译文本但不运行，并将验证结果打印到终端选项卡。 |
| **运行宏** | 运行文本，并切换到终端选项卡查看输出。宏运行期间禁用。 |
| **停止宏** | 中断正在运行的 JavaScript 宏。Lua 运行期间以及没有宏运行时不启用。 |
| **清空编辑器** | 清空编辑器及其撤销历史。 |

当编辑器中有未保存的修改时，**加载宏** 和 **清空编辑器** 会询问 `Discard changes?`。关闭窗口会在会话剩余时间内保留编辑器文本和语言，因此再次打开窗口时草稿仍在。退出应用程序会丢弃草稿。

### 一次运行会打印什么

每次运行都会在终端滚动缓冲区以一行标题开头：`> [macro] run (js)` 或 `> [macro] run (lua)`。随后产生 `console.log()` 和 `print()` 的输出。脚本结束时，滚动缓冲区显示脚本最后一个表达式的值（JavaScript）或其 `return` 语句的值（Lua）；不产生值的脚本以 `[macro] finished` 结束。

失败的运行会打印一行以 `[macro]` 为前缀的信息：

| 消息 | 含义 |
|------|------|
| `[macro] Line 4: Error: boom` | JavaScript 宏在第 4 行抛出异常或遇到运行时错误。 |
| `[macro] [string "macro"]:4: boom` | Lua 宏在第 4 行引发错误。 |
| `[macro] Macro stopped by user` | **停止宏** 中断了 JavaScript 宏。 |
| `[macro] Macro exceeded the 5000 ms script budget between API calls and was interrupted` | JavaScript 宏在未调用宿主环境的情况下，脚本代码执行时间超过 5 s。 |
| `[macro] macro exceeded the 30000 ms safety deadline` | Lua 宏总运行时间超过 30 s。 |
| `[macro] Macro is empty` | 编辑器中只有空白字符。 |

**验证宏** 打印 `[macro] verify: no syntax errors` 或 `[macro] verify failed: <error>`。两种语言都会给出所在行：JavaScript 为 `Line 3: SyntaxError: Expected token ';'`，Lua 为 `[string "macro"]:3: '=' expected near 'x'`。验证只编译文本而不运行。JavaScript 源码会在函数包装器内以 2 s 预算编译，因此顶层 `return` 能通过验证，但运行时失败。

## JavaScript 与 Lua 宏

除非宏需要 `actionFire()` 或仪表盘设置器，否则请使用 JavaScript。Lua 宏在主窗口线程上运行，在返回之前会冻结窗口，因此死循环的 Lua 宏会把整个应用程序卡住三十秒。宿主调用是任何 `apiCall`、`delay` 或 `deviceWriteAndWait`；它会把控制权交还给 SerialAgent。两种语言在不同的执行模型下运行：

| | JavaScript | Lua |
|---|---|---|
| 运行位置 | 独立的 worker 线程。窗口和仪表盘保持响应。 | 主窗口线程。其他所有操作等待宏返回。 |
| **停止宏** | 在下一次宿主调用、休眠或设备等待时中断，纯脚本代码最长 5 s 内中断。 | 不可用。 |
| 时间限制 | 两次宿主调用之间 5 s 脚本执行时间。每次 `apiCall`、`delay` 和 `deviceWriteAndWait` 都会重置预算。 | 整个运行共 30 s。 |
| `delay(ms)` | 让宏休眠而不阻塞界面；上限为 1 小时。 | 不可用。 |
| 输出 | `console.log()`、`console.info()`、`console.warn()`、`console.error()` 和 `print()` 各向滚动缓冲区写入一行，参数之间用空格连接。 | `print()` 写入一行，参数之间用制表符连接。 |
| 引擎 | 每次运行使用全新引擎；没有变量能保留到下一次运行。 | 每次运行使用全新状态。移除 `ffi` 和 `jit` 模块，并关闭 JIT 编译器。 |

没有宿主调用而无限循环的 JavaScript 宏会被 5 s 预算自行中断。处于同样循环中的 Lua 宏会冻结界面，直到 30 s 截止期结束运行，而且宿主调用也无法延长它。请将长任务拆成多次运行，或者用 JavaScript 编写。

### 宏内的 SDK 辅助函数

两种语言都会预加载 `apiCall(method, params)`、`apiCallList()` 和自动生成的包装函数（`api.getCommands()`、`io.getStatus()`、`project.dataset.add(...)` 以及 [SDK 调用接口](SerialStudio-SDK.md)中的其余部分）。`apiCall` 在两种语言中返回相同封装：`{ ok: true, result: ... }` 或 `{ ok: false, error: "..." }`。

并非所有直接的宿主辅助函数都同时安装在两种语言中：

| 辅助函数组 | JavaScript 宏 | Lua 宏 |
|------------|---------------|--------|
| `apiCall`、`apiCallList`、生成的包装函数 | 是 | 是 |
| `delay`、`deviceWriteAndWait` | 是 | 否 |
| `newFrame`、`refreshDashboard`、`dashboardTick`、`ensureDashboard` | 是 | 否 |
| `tableGet` / `tableSet` 及句柄变体 | 是，通过 `apiCall` 路由 | 是 |
| `notify*`（扩展功能） | 是，通过 `apiCall` 路由 | 是 |
| `deviceWrite`、`actionFire`、仪表盘设置器（`clearPlots`、`setActiveWorkspace` 等） | 否 | 是 |

在 JavaScript 中，`apiCall("console.send", { data: "..." })` 代替 `deviceWrite()`。需要 `actionFire()` 或仪表盘设置器的宏要在 Lua 中运行。调用不存在的辅助函数会引发 `ReferenceError`。

### 示例

每秒轮询一次链路状态，持续五秒（JavaScript）：

```javascript
for (let i = 0; i < 5; ++i) {
  const reply = apiCall("io.getStatus")
  if (!reply.ok)
    throw new Error(reply.error)

  console.log(reply.result.isConnected ? "link up" : "link down")
  delay(1000)
}
```

统计各作用域中的命令数量（Lua）：

```lua
local reply = apiCall("api.getCommands")
if not reply.ok then
  error(reply.error)
end

local scopes = {}
for _, cmd in ipairs(reply.result.commands) do
  local scope = cmd.name:match("^[^.]+")
  scopes[scope] = (scopes[scope] or 0) + 1
end

for scope, count in pairs(scopes) do
  print(scope, count)
end
```

## 宏文件

宏是带 `.js` 或 `.lua` 后缀的普通文本文件。宏窗口的 **加载宏** 和 **保存宏** 对话框默认打开应用程序数据目录下的 `Macros` 文件夹（首次使用时创建），你也可以在对话框中选择任何其他文件夹。加载时根据后缀选择语言：`.lua` 选择 Lua，其他后缀选择 JavaScript。保存采用原子写入方式写文件，并打印 `[macro] saved <name>`；加载打印 `[macro] loaded <name>`。

## 限制

| 限制 | 数值 |
|------|------|
| 两次宿主调用之间的 JavaScript 脚本预算 | 5000 ms |
| Lua 运行截止期 | 30000 ms |
| `delay()` 上限 | 3600000 ms（1 小时） |
| 验证预算（JavaScript） | 2000 ms |

宏可以调用目录中列出的命令，包括会修改状态的 `project.*` 命令。与项目脚本一样，宏也被拒绝执行同一组很短的命令：扩展安装、许可证变更、`ui.automation.click` 和 `ui.automation.key`，以及打开或保存当前已打开项目之外的任何项目文件（完整表格见[帧解析器脚本编写](Frame-Parser.md)）。提供 `dryRun` 参数的命令在宏中也遵循该参数。

## 参见

- [API 服务器](API-Reference.md)与 [SDK](SerialStudio-SDK.md)：远程程序通过 API 服务器访问相同的命令；帧解析器、转换和控制循环通过 SDK 访问。
- [SDK 参考](SerialStudio-SDK.md)：`apiCall` 封装、自动生成的包装函数和辅助函数组。
- [API 参考](API-Reference.md)：每条命令、其参数以及终端选项卡打印的回复结构。
- [控制循环](Control-Loop.md)：在连接存续期间运行的项目级脚本，与临时宏相对应。
