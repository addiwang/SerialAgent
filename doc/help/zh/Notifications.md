# 通知（扩展功能）

你的开发板打印电池电压，当电压降到 11 V 以下时，你想在仪表盘上显示一行提示。一个数据集是每帧一个数值，例如电池电压那一列。它的转换每帧针对该数值运行一次。要放置代码，请在项目编辑器中选中该数据集，点击数据集工具栏中的**转换**，然后选择 Lua 或 JavaScript（参见[数据集数值转换](Dataset-Transforms.md)）。下面两个版本任选其一粘贴，不要同时粘贴。

Lua 版本：

```lua
function transform(value)
  if value < 11.0 then
    notifyWarning("Power", "Battery low", string.format("%.2f V", value))
  end

  return value
end
```

JavaScript 版本：

```javascript
function transform(value) {
  if (value < 11.0) {
    notifyWarning("Power", "Battery low", value.toFixed(2) + " V");
  }

  return value;
}
```

每次调用都会在仪表盘的“通知日志”中添加一行，并且如果你选择开启，还会弹出操作系统桌面通知。在仪表盘上通过 **开始菜单 > 工具 > 通知** 打开通知日志（参见“通知日志控件”一节）。

通知属于扩展功能，SerialAgent 按开源路线图逐步实现。在未启用该扩展能力的构建中，JavaScript 转换会抛出错误，而 Lua 转换会静默不执行任何操作；详情见“规则与限制”一节。

## 概述

任何调用方都可以发布事件，“通知日志”控件按时间顺序列出事件，最旧的排在最上面。一个事件有四个字段：

| 字段 | 类型 | 用途 |
|------|------|------|
| `level` | int | `0` = 信息，`1` = 警告，`2` = 严重。 |
| `channel` | string | 自由文本标签，例如 `"Power"` 或 `"Engine"`。允许包含空格。 |
| `title` | string | 简短标题，在日志中以粗体显示。 |
| `subtitle` | string | 标题下方的可选详情行，自动换行。 |

数据集上的[报警色带](Widget-Reference.md)会自动发布通知（频道为 `Alarms`）；你不需要调用任何函数。来自报警色带的行不会再创建第二个报警指示点，因为该色带本身已经驱动了它。

你不需要预先声明频道。一旦有内容向某个频道发布，该频道即存在。频道名称区分大小写。

## 通知的来源

| 位置 | 在哪里编写 | 入口函数 |
|------|------------|----------|
| 数据集转换 | 项目编辑器、数据集、**转换** | `transform(value)` |
| 帧解析器 | 项目编辑器、数据源、帧解析器 | `parse(frame)` |
| 输出控件 | 输出控件脚本 | `transmit(value)` |
| [控制循环](Control-Loop.md) | 控制循环脚本 | `setup()` 和 `loop()` |
| API 服务器 | 外部程序 | `notifications.post` |

表中的四个脚本位置（转换、解析器、输出控件、控制循环）都提供 `notify`、`notifyInfo`、`notifyWarning`、`notifyCritical` 和 `notifyClear`，详见“通知函数族”一节。你可以在解析器中用它来标记畸形帧，在输出控件中记录被限幅的设定值，或在控制循环中触发通信中断报警。

API 服务器默认关闭。在**首选项**中启用它（端口 7777），然后发送带有 `level`、`channel`、`title` 和 `subtitle` 的 `notifications.post`。其他通知命令有 `notifications.resolve`、`notifications.list`、`notifications.listChannels`、`notifications.getUnreadCount`、`notifications.clearChannel`、`notifications.clearAll` 和 `notifications.markRead`。参见 [API 参考](API-Reference.md)。

## 通知函数族

| 函数 | 级别 | 用途 |
|------|------|------|
| `notify(level, channel, title, subtitle)` | 由调用方指定 | 通用形式。`level` 可以是 `0`、`1` 或 `2`，也可以是 `Info`/`Warning`/`Critical` 常量。 |
| `notifyInfo(channel, title, subtitle)` | `Info` | 信息性事件。 |
| `notifyWarning(channel, title, subtitle)` | `Warning` | 值得关注但不算严重的事件。 |
| `notifyCritical(channel, title, subtitle)` | `Critical` | 报警级事件。 |
| `notifyClear(channel, title, subtitle)` | `Info` | 发布一条标题为 `Resolved: <title>` 的 Info 事件（如果标题为空则仅显示 `Resolved`）。原始行仍保留在日志中。它还会使声光报警器上对应的报警点恢复正常（参见[声音报警](Aural-Alerts.md)）。 |

### 参数重载形式

`notifyInfo`、`notifyWarning`、`notifyCritical` 和 `notifyClear` 接受一个、两个或三个参数。只有一个参数时，它是标题；有两个参数时，分别是标题和副标题，此时频道默认为 `"Dashboard"`。有三个参数时，第一个参数是频道。`notifyInfo("Ready", "System armed")` 会发布到 `"Dashboard"` 频道，标题为 `"Ready"`，副标题为 `"System armed"`。

通用的 `notify()` 以级别作为第一个参数，其余字段遵循相同的重载规则。级别常量是全局变量（`Info = 0`、`Warning = 1`、`Critical = 2`），因此 `notify(Critical, "Engine", "EGT exceeded", "1052 C")` 等价于 `notifyCritical("Engine", "EGT exceeded", "1052 C")`。

## 示例

把下面的代码粘贴到数据集的**转换**字段中（在转换编辑器里选择 Lua 或 JavaScript）。帧解析器和输出控件中的函数签名完全相同。电池电压示例见本页开头介绍。

### 带锁存与解除的严重报警

转换每帧都会运行，因此如果不加锁存，数值持续高于 900 就会每次都发布一行。否则一个 10 kHz 的转换会让日志以每秒一万条的速度充满相同的行。正确做法是锁存状态：进入条件时只发布一次，条件解除时再发布一条 `Resolved` 事件：

```lua
local latched = false

function transform(value)
  if value > 900 and not latched then
    notifyCritical("Engine", "EGT critical",
                   string.format("%.1f C", value))
    latched = true
  elseif value < 870 and latched then
    notifyClear("Engine", "EGT critical",
                string.format("Back to %.1f C", value))
    latched = false
  end

  return value
end
```

```javascript
var latched = false;

function transform(value) {
  if (value > 900 && !latched) {
    notifyCritical("Engine", "EGT critical",
                   value.toFixed(1) + " C");
    latched = true;
  } else if (value < 870 && latched) {
    notifyClear("Engine", "EGT critical",
                "Back to " + value.toFixed(1) + " C");
    latched = false;
  }

  return value;
}
```

### 在帧解析器中使用单参数简写

下面的解析器会丢弃字段数不足的帧，并向默认的 `"Dashboard"` 频道发布一行简短提示：

```lua
function parse(frame)
  local parts = {}
  for token in string.gmatch(frame, "([^,]+)") do
    table.insert(parts, token)
  end

  if #parts < 3 then
    notifyWarning("Frame dropped: too few fields")
    return {}
  end

  return parts
end
```

```javascript
function parse(frame) {
  var parts = frame.split(",");
  if (parts.length < 3) {
    notifyWarning("Frame dropped: too few fields");
    return [];
  }

  return parts;
}
```

如果数据流持续畸形，这行提示大约每秒发布十次（100 ms 去重窗口只会合并该时间跨度内完全相同的行）；如果这会造成困扰，请像 EGT 示例那样加上锁存。

### 输出控件记录发送的命令

输出控件是向设备发送命令的仪表盘控件（参见[输出控件](Output-Controls.md)）。这个例子格式化一条设定值命令，并记录发出的数值，让操作员看到实际发送了什么：

```javascript
function transmit(value) {
  notifyInfo("Setpoint", "Sent",
             "Target = " + value.toFixed(1));
  return "SET " + value.toFixed(1) + "\r\n";
}
```

## 通知日志控件

通知日志是扩展功能仪表盘控件（SerialAgent 按开源路线图逐步实现）。在仪表盘上通过 **开始菜单 > 工具 > 通知** 打开它，或通过任务栏上的 **通知** 固定快捷方式打开（固定快捷方式在**首选项 > 任务栏 > 固定按钮**中选择）。

| 元素 | 行为 |
|------|------|
| 行 | 图标、标题、频道标签胶囊和时间戳，副标题在第二行自动换行。警告和严重标题使用报警颜色。除非你向上滚动过，否则日志会自动跟随新事件。 |
| 未读徽标 | 统计未读的警告和严重事件数量，上限显示为 `99+`。信息事件不计入。 |
| **按频道筛选** | 对频道名称进行区分大小写的子字符串匹配，随输入实时生效。 |
| **清除所有通知** | 清空内存中的历史记录和去重窗口。 |

每个仪表盘只有一个通知日志。它不绑定任何数据集分组，其位置和尺寸随项目布局一起保存。没有事件时，它显示“No notifications yet”。

每次重置仪表盘（断开连接、重新加载项目、停止回放）时历史记录都会被清空。上一会话的事件不会混入新会话。

## 操作系统桌面通知

系统桌面通知属于扩展功能。打开**首选项**，选择**通知**选项卡并开启**系统通知**。它默认是关闭的。

开启后，即使 Serial Studio 不在前台，警告和严重事件也会弹出系统托盘通知。通知第一行显示频道和标题，第二行显示副标题。信息事件永远不会产生弹窗。

它需要一个系统托盘，前提是平台报告支持系统托盘。在报告不支持系统托盘的平台上不会出现弹窗，但日志仍会记录该事件。某些 Linux 桌面环境（例如原生 GNOME）需要扩展才能显示托盘图标。

## 路由 Qt 日志消息

Serial Studio 自身的严重错误会出现在日志的 `System` 频道中，标题为 `Critical`，错误消息作为副标题。如果你也想让警告出现在这里，请在同一个**通知**选项卡上开启**将警告路由到通知**（标题为 `Warning`）。此选项位于通知选项卡上（扩展功能）。它默认关闭，因为 Qt 和 QML 在正常运行中经常会发出警告。如果同时开启了**系统通知**，被路由的事件会像其他警告或严重事件一样弹出托盘通知。

`System` 和 `Problems` 频道上的事件永远不会变成声光报警器上的报警点，因此被路由过来的警告不会拉响警报。

## 规则与限制

| 规则 | 取值/说明 |
|------|-----------|
| 环形缓冲区 | 最多保留最近 1024 条事件。随着新事件到达，更旧的事件会被丢弃。 |
| 去重 | 如果过去 100 ms 内已经发布过相同的 `(level, channel, title, subtitle)`，则丢弃该事件，即使中间夹杂了其他事件。副标题中的数值递增（例如 `"1049 C"` 然后 `"1050 C"`）永远不会被合并。 |
| 规范化 | 频道和标题会去除首尾空白。两者都为空的事件会被忽略。超出 `0` 到 `2` 范围的级别会被钳位到 Info 或 Critical。 |
| 线程 | `notify*` 可以在任何引擎中工作。在非 GUI 线程调用时，事件会被排入 GUI 线程队列；控制循环脚本则通过 `notifications.post` 和 `notifications.resolve` 命令到达同一个事件总线。 |

在未启用通知扩展能力的构建中（例如未包含通知模块的开源构建），各引擎的表现如下：

| 引擎 | 结果 |
|------|------|
| JavaScript（解析器、转换、输出控件） | 在脚本引擎创建时检查。调用会抛出 `notify() requires a Pro license. See https://serial-studio.com/pricing`。 |
| Lua | 每次调用时检查。调用不执行任何操作，且 Serial Studio 会在控制台中为每个会话记录一条警告：`Script notify*() ignored: requires an active Serial Studio Pro license or trial`。 |
| 控制循环与 API 服务器 | `notifications.post` 和 `notifications.resolve` 被拒绝执行。 |

级别常量 `Info`、`Warning` 和 `Critical` 在所有构建中都有定义，因此项目文件始终能够正常加载。

## 另请参阅

- [数据集数值转换](Dataset-Transforms.md)：`notify*` 最常用的位置。
- [帧解析器脚本](Frame-Parser.md)：`parse(frame)` 拥有相同的通知 API。
- [声音报警](Aural-Alerts.md)：警告和严重通知会成为报警点，使主声光报警器鸣响并闪烁，而 `notifyClear()` 可将其恢复正常。
- [API 参考](API-Reference.md)：`notifications.post`、`notifications.list` 等命令，供外部驱动使用。
- [MQTT 发布器](MQTT-Publisher.md)：**发布通知**选项可以把该总线上的每个事件重新发布到 MQTT。
