# 帧解析器参考

你的 Arduino 打印了 `Serial.println("23.5,1013,45.2")`。这一行就是一帧，它里面三个逗号分隔的值会变成仪表盘上的三个数据集。新建的项目默认已经用内置的 *Delimited text*（分隔符文本）模板解析这种格式，所以对于这类设备你不需要写任何代码。

当设备发送的数据是模板覆盖不了的格式时，你需要编写一个 `parse()` 函数。对同样这一行数据，Lua 写法如下：

```lua
function parse(frame)
  return frame:split(",")
end
```

要运行它，在**设备设置**面板中把**运行模式**设为“通过项目文件解析”，点击工具栏上的**项目编辑器**按钮。选中你的数据源，打开它的**帧解析器**选项卡，把**平台**设为 Lua 并粘贴这段函数。代码会随着你输入自动随项目保存；**验证**按钮会检查它能否编译通过。然后把每个数据集的**帧索引**分别设为 1、2 和 3。快速绘图模式不需要做这些（参见[运行模式](Operation-Modes.md)）。

## 概述

一帧是从设备发来的一条完整报文，一个数据集是仪表盘上的一个数值。帧解析器把每一帧转换成一组数值数组，SerialAgent 再把它映射到你的数据集上。它只在项目文件模式下生效；快速绘图模式自己按行拆分，不需要解析器。你在项目编辑器中数据源的**帧解析器**选项卡上编辑它。三种平台下的帧解析器本身均可直接使用；文中标注的扩展功能会单独说明。

**内置（Built-In）**模板是针对常见格式（分隔符文本、键值对、JSON、NMEA、Modbus、TLV 等）编译好的 C++ 解析器。你只需选一个模板，在表单里调整参数，并查阅随附的说明文档了解线路格式与通道映射。完全不涉及代码，也是速度最快的选择。新建项目默认配置好内置的 *Delimited text* 模板，用于解析逗号分隔值。

**Lua** 是推荐的脚本语言。它比 JavaScript 运行更快，在高数据率下也更稳。**JavaScript** 继续为已有项目提供支持。脚本是处理自定义协议最灵活的方式：你写一个 `parse()` 函数，完全掌控整个帧。

帧解析器工具栏上的**平台**下拉框用来在这三者之间切换。每次切换都会把当前模板转换成新平台上最接近的等价形式：CSV/TSV/竖线/分号分隔的脚本模板会与内置 *Delimited text* 的分隔符设置互转，其他格式按名称对应。

> **切换平台会替换自定义代码。** 与模板不匹配的脚本代码会被替换成默认模板，所以请先复制备份。

|  | 内置（Built-In） | Lua | JavaScript |
|---|---|---|---|
| **编写方式** | 模板 + 参数，无需代码 | `parse()` 脚本 | `parse()` 脚本 |
| **速度** | 最快（无解释器） | 快 | 较慢 |
| **超时** | 不需要（有界解析器） | 每次调用 500 ms（仅安全模式，参见安全与快速执行模式一节） | 每次调用 500 ms |

## 内置模板

在**平台**下拉框中选择**内置**后，代码编辑器会被替换为模板配置器：模板下拉组合框位于编辑器工具栏上，下方是参数表单和该模板的说明文档页。

要测试任何解析器，参见后文的测试解析器一节。

### 可用模板

| 类别 | 模板 |
|---|---|
| 文本 | 分隔符文本（默认 CSV，任意分隔符文本均可）、定宽字段、键值对、INI/配置文件格式、AT 指令响应、NMEA 0183 语句、URL 编码数据、JSON 数据、XML 数据、YAML 数据 |
| 二进制 | 原始字节、十六进制字节、Base64 编码数据、二进制 TLV、COBS 编码帧、SLIP 编码帧、UBX 协议（u-blox）、SiRF 二进制协议、MAVLink 消息、NMEA 2000 消息、RTCM 差分改正数、Modbus 帧、MessagePack 数据、紧凑结构体（Packed struct）、字段布局（Field layout）、VOFA+ JustFloat |
| 多帧 | 批量传感器数据、时间序列二维数组 |

每个模板都暴露带类型的参数。例如 *Delimited text* 接收分隔符文本（默认为逗号；可以输入 `;`、`|` 或 `\t` 这样的制表符转义序列）、可选的引号字符、去除首尾空白以及剔除空字段选项。把命名键映射到通道的模板（键值对、JSON、NMEA 等）接收一个有序键列表：每个键在列表中的位置就是通道索引，缺失的键在帧之间保持上一次的数值。

二进制协议模板要求搭配对应的解码器：TLV、COBS、SLIP、UBX、SiRF、MAVLink、NMEA 2000、RTCM、Modbus、MessagePack、Packed struct、Field layout 和 JustFloat 请选择 **Binary (Direct)**（二进制直接模式）；Hexadecimal bytes 模板选择**十六进制（Hexadecimal）**。帧分隔符、校验和与解码器都按数据源分别配置，和脚本解析器完全一样。

有两个模板无需代码就能描述固定的二进制帧结构：

- **Field layout（字段布局）**接收一张每个通道一行的表格。每行设置字节偏移、字节内的位偏移、位长度、类型（无符号、有符号、32 位浮点或 64 位浮点）、字节序、缩放系数和偏移量。在表格下方粘贴一帧样本数据，就能在连接设备前看到每个字段的值。超出帧末尾的字段在该帧中没有值，其余字段照常解码。
- **VOFA+ JustFloat** 把小端 32 位浮点数组帧解码为每个浮点数一个通道。把帧检测设为**仅末尾分隔符（End Delimiter Only）**，启用十六进制分隔符，并输入 `00 00 80 7F` 作为结束序列。

### 通过 API 使用内置模板

内置模板的配置以每个数据源上的 `frameParserTemplate`（模板 id）和 `frameParserParams`（参数对象）保存在项目文件中。控制 API 与之一一对应：

- `project.frameParser.listTemplates` 返回模板目录（id、名称、描述）。
- `project.frameParser.getTemplateSchema` 返回某个模板的参数结构定义（schema）。
- `project.frameParser.setTemplate` 把模板（及可选参数）应用到数据源，并把它的解析语言切换为内置（Built-In）。
- `project.frameParser.getTemplate` 读取数据源当前的模板和参数。
- `project.frameParser.dryRun` 接受 `language: 2`，并把 JSON 描述 `{"template": "delimited", "params": {"separator": ";"}}` 作为 `code` 负载，用于在不改动项目的情况下预览解析结果。每次 `dryRun` 调用都必须提供 `code`、`language`，以及一个非空输入（`inputBytesHex` 支持任意二进制字节，推荐优先使用；UTF-8 文本可用 `inputBytes`）；流水线参数（检测方式、分隔符、解码器、校验和）是可选的，均有默认值。

### 什么时候该写脚本

当设备讲的是模板覆盖不到的自定义协议、需要在解析器内计算通道数值，或者需要脚本特有的扩展能力（`tableGet`/`tableSet`、`deviceWrite`、通知）时，请使用 Lua 或 JavaScript。对于模板能覆盖的格式，内置模板能用更少的配置和更高的性能余量解析同样的帧。

## 解析流水线

```mermaid
flowchart LR
    F["Frame detection"] --> B["Decoder"]
    B --> C["parse(frame)"]
    C --> D["Values Array"]
    D --> E["Dashboard"]
```

帧检测（数据源的**帧检测方法**）利用**帧起始分隔符**和**帧结束分隔符**（对 `Serial.println` 来说就是换行符）把收到的字节流切成一帧帧数据。随后，数据源的**数据转换方法**决定 `frame` 的类型。默认的纯文本（UTF8）会给出字符串。

## `parse()` 函数

### `parse()` 函数签名

**Lua：** `function parse(frame) ... return {value1, value2, value3} end`

**JavaScript：** `function parse(frame) { ... return [value1, value2, value3]; }`

### 输入参数

`frame` 参数的类型取决于你在项目编辑器中为数据源选择的**数据转换方法**：

| 数据转换方法 | Lua 中 `frame` 的类型 | JS 中 `frame` 的类型 | 示例值 |
|------------------------|------------------------------|------------------------------|------------------------------------|
| 纯文本（UTF8） | 字符串 | 字符串 | `"23.5,1013,45.2"` |
| 十六进制 | 字符串（十六进制字节对） | 字符串（十六进制字节对） | `"03ff020035a0"` |
| Base64 | 字符串（Base64 编码） | 字符串（Base64 编码） | `"A/8CADWg"` |
| Binary (Direct) | 数字表（0--255） | 数字数组（0--255） | `{3, 255, 2, 0, 53, 160}` |

**纯文本**是默认方式。帧字符串包含设备发来的内容，按 UTF-8 解码，并且起始/结束分隔符已经被剥掉。

**Binary (Direct)** 直接传入字节数值。在 Lua 中是索引从 1 开始的表；在 JavaScript 中是索引从 0 开始的数组。

### Binary (Direct) 帧

使用 Binary (Direct) 时，`frame` **不是字符串**，所以字符串函数在它上面都会失败。在 Lua 里，`string.byte(frame, 1)` 会报错 `bad argument #1 to 'byte' (string expected, got table)`，`frame:match(...)` 会报错 `attempt to call a nil value (method 'match')`（表没有 `match` 方法）；在 JavaScript 里，`frame.split(",")` 会抛出 `frame.split is not a function`。请通过索引读取字节（Lua 用 `frame[1]`，JavaScript 用 `frame[0]`），如后文示例 2 所示。

LuaJIT 没有 `string.pack`/`string.unpack`：请用 `bit` 库和手动算术来解码多字节或浮点字段，直接从字节表读取。下面两段代码都读取一个大端 32 位浮点数，紧跟一个大端无符号 16 位整数，因此同样六个字节在两种语言里会得到相同的数字。对于小端数据，在 Lua 中把字节顺序倒过来即可；在 JavaScript 中则给 `DataView` 的读取函数最后一个参数传 `true`。

**Lua:**
```lua
local function readFloat32(b1, b2, b3, b4)
  local sign = bit.band(b1, 0x80) ~= 0 and -1 or 1
  local expo = bit.band(b1, 0x7F) * 2 + bit.rshift(b2, 7)
  local mant = bit.band(b2, 0x7F) * 65536 + b3 * 256 + b4
  if expo == 0 then return sign * mant * 2 ^ (-126 - 23) end
  return sign * (1 + mant / 2 ^ 23) * 2 ^ (expo - 127)
end

function parse(frame)
  if #frame < 6 then return {} end
  local temp  = readFloat32(frame[1], frame[2], frame[3], frame[4])
  local flags = bit.lshift(frame[5], 8) + frame[6]
  return { temp, flags }
end
```

**JavaScript:**
```javascript
function parse(frame) {
    if (frame.length < 6) return [];
    var view = new DataView(Uint8Array.from(frame).buffer);
    return [view.getFloat32(0, false), view.getUint16(4, false)];
}
```

### 保存时的验证探针

即使你的代码本身没问题，编辑器也可能报 *"parse function contains an error"*（parse 函数包含错误）并拒绝保存。保存时它会用一个极短或空的帧试运行 `parse()`，如果你的函数不检查帧长度就直接读固定偏移，就会因 `index out of range`（索引越界）之类的运行时错误而失败。当帧太短时应返回 `{}`（Lua）或 `[]`（JavaScript）；上面示例里的长度保护做的就是这件事。在实时链路上同样的保护也很重要，因为迟早会收到被截断的帧。

探针输入依次是 `"0"` 和 `""`（Lua），若两者都失败则回退到单元素表 `{0}`；JavaScript 下依次是 `"0"`、单字节数组，然后是 `""`。只有数据源 0 会被探测。其他数据源上的解析器错误只有靠实际帧或**使用样本数据测试**才能发现。

### 返回值

`parse()` 返回一个表（Lua）或数组（JavaScript）。每个位置映射到你在[项目编辑器](Project-Editor.md)中为数据集设置的**帧索引**：

| Lua | JavaScript | 数据集帧索引 |
|---|---|---|
| `result[1]` | `result[0]` | 1 |
| `result[2]` | `result[1]` | 2 |
| `result[3]` | `result[2]` | 3 |

Lua 表索引从 1 开始，JavaScript 数组索引从 0 开始，而帧索引在两种语言中都从 1 开始计数。无效或不完整的帧请返回空表 `{}`（Lua）或空数组 `[]`（JavaScript）。

#### 一维数组（最常见）

**Lua:**
```lua
function parse(frame)
  return frame:split(",")
end
-- Input:  "23.5,1013,45.2"
-- Output: {"23.5", "1013", "45.2"}  (one frame, three datasets)
```

`string.split` 是 SerialAgent 提供的原生辅助函数：它按字面分隔符拆分并保留空字段（`"1,,3"` -> `{"1", "", "3"}`），行为与 JavaScript 的 `String.split` 完全一致。处理分隔符帧时优先用它而不是 `gmatch`/`find` 循环；它在 C 代码里执行，是最快的路径。

SerialAgent 会把数字文本自动转成数字，所以直接返回字符串 `"23.5"` 和 `"1013"` 也能正常工作，不需要 `tonumber()`。

**JavaScript:**
```javascript
function parse(frame) {
    return frame.split(",");
}
```

#### 二维数组（批量 / 多帧）

返回表组成的表（Lua）或数组组成的数组（JavaScript）。每个内层表/数组会成为单独的一帧：

**Lua:**
```lua
function parse(frame)
  local result = {}
  for _, line in ipairs(frame:split(";")) do
    result[#result + 1] = line:split(",")
  end
  return result
end
-- Input:  "23.5,1013;24.0,1012"
-- Output: {{"23.5","1013"}, {"24.0","1012"}}  (two frames)
```

#### 标量与向量混合数组

用法不多见，但很适合“一个头部加一串连续读数”的格式：把标量值与子表/子数组混在返回值里。标量会复制到生成的每一帧中；向量则展开，每帧取一个元素。如果有多个长度不同的向量，较短的向量会重复自己的最后一个元素补齐长度。

**Lua:**
```lua
function parse(frame)
  local parts = {}
  for _, field in ipairs(frame:split(",")) do
    parts[#parts + 1] = tonumber(field) or field
  end

  local timestamp = parts[1]
  local sensorId  = parts[2]
  local readings  = {}
  for i = 3, #parts do
    readings[#readings + 1] = parts[i]
  end

  return {timestamp, sensorId, readings}
end
-- Input:  "100.0,7,1.1,2.2,3.3"
-- Generates three frames:
--   {100.0, 7, 1.1}
--   {100.0, 7, 2.2}
--   {100.0, 7, 3.3}
```

## 测试你的解析器

在连接设备之前，打开项目编辑器中数据源的**帧解析器**选项卡，点击**使用样本数据测试**。测试帧解析器对话框支持所有平台（JavaScript、Lua 和内置模板）。粘贴一段样本（例如 `23.5,1013,45.2`），它会以树形展示提取出的帧、解码器输出和解析后的行。你可以在对话框中调整提取流水线（检测方式、分隔符、解码器、校验和）。同一工具栏上的**验证**按钮用于检查脚本能否编译。

## 调试

添加 `print` 调用可以查看 `parse()` 收到了什么。输出会通过 Qt 的消息系统进入 SerialAgent 的应用日志。在**使用样本数据测试**内部，`print` 和 `console` 的输出会被丢弃（原因见后文试运行章节）；要看到这些输出需要在实时链路上运行。

**Lua:**
```lua
function parse(frame)
  print("Frame:", frame, "| Type:", type(frame), "| Length:", #frame)
  local result = frame:split(",")
  print("Parsed " .. #result .. " fields")
  return result
end
```

**JavaScript:**
```javascript
function parse(frame) {
    console.log("Frame:", frame, "| Type:", typeof frame, "| Length:", frame.length);
    var values = frame.split(",");
    console.log("Parsed:", JSON.stringify(values));
    return values;
}
```

两种语言都提供 `console.log`、`console.debug`、`console.info`、`console.warn` 和 `console.error`；`print()` 是 Lua 里 `console.log()` 的简写。在两者中，`console.error` 都会触发一条应用通知；如果设置中开启了**将警告路由到通知中心**（默认关闭），`console.warn` 也会触发通知。Lua 中多个参数之间用制表符连接。

## 可用的 API

### Lua 标准库

Lua 引擎加载了标准库的安全子集，包含以下模块：

| 模块 | 主要函数 |
|--------|--------------|
| **base** | `print`, `type`, `tonumber`, `tostring`, `pairs`, `ipairs`, `select`, `error`, `pcall`, `xpcall`, `assert`, `rawget`, `rawset`, `rawlen`, `rawequal`, `next`, `setmetatable`, `getmetatable` |
| **string** | `string.byte`, `string.char`, `string.find`, `string.format`, `string.gmatch`, `string.gsub`, `string.len`, `string.lower`, `string.upper`, `string.match`, `string.rep`, `string.reverse`, `string.sub` |
| **table** | `table.concat`, `table.insert`, `table.remove`, `table.sort`, `table.move`, `table.pack`, `table.unpack` |
| **math** | `math.abs`, `math.ceil`, `math.floor`, `math.max`, `math.min`, `math.sqrt`, `math.sin`, `math.cos`, `math.tan`, `math.pi`, `math.huge`, `math.log`, `math.exp`, `math.random` |
| **bit** | `bit.band`, `bit.bor`, `bit.bxor`, `bit.bnot`, `bit.lshift`, `bit.rshift`, `bit.tobit`, `bit.tohex` |

**SerialAgent 扩展**（在标准库之上额外添加）：

- `string.split(s, sep)`：原生实现；按字面分隔符拆分并保留空字段，类似 JavaScript 的 `String.split`。
- `string.trim`、`string.startswith`、`string.endswith`，以及 `string.gfind`（`string.gmatch` 的别名）。
- Lua 5.1/5.2 兼容名称：`math.log10`、`math.pow`、`math.atan2`、`bit32.*` 和 `unpack`。

**不可用**（沙箱隔离）：`io`、`os`、`debug`、`package`、`require`、`dofile`、`loadfile`、`load`。

**位运算**：LuaJIT 的 5.1 语法没有 `& | ~ << >>` 运算符。请改用 `bit` 库：`bit.band(a, b)`（与）、`bit.bor(a, b)`（或）、`bit.bxor(a, b)`（异或）、`bit.bnot(a)`（非）、`bit.lshift(a, n)`（左移）、`bit.rshift(a, n)`（右移）。如果编辑器在代码位置检测到 `& | ~ << >> //`，会主动提议自动把脚本改写成 `bit.*` 调用（参见后文从 JavaScript 迁移到 Lua 一节）。

**整数除法**：同样没有 `//` 运算符。请使用 `math.floor(a / b)`。

### 安全与快速执行模式

仅限 Lua。每个项目只有一种 Lua 执行模式，通过项目编辑器项目视图中的**快速 Lua 执行（Fast Lua Execution）**开关设置。它默认关闭（即安全模式）。

**安全模式（默认）**：Lua 状态机以解释方式运行，并安装了一个强制执行以下限制的调试钩子：

| 限制项 | 数值 |
|---|---|
| 每次调用超时 | 500 ms，每执行 10,000 条 VM 指令检查一次 |
| 内存 | 每个 Lua 状态机 256 MiB（解析器、转换和编辑器测试各自拥有独立的状态机） |
| 自动禁用条件 | 同一数据源连续超时 3 次 |

超出截止时间的调用会被以 `execution timed out after 500 ms` 中断。被禁用的解析器会一直停着，直到你修好脚本并重新加载项目。让内存超出预算的代码块会报错 `Lua memory budget exceeded (N MiB in use, limit 256 MiB)`，该帧被丢弃，状态机则继续运行——因此把数据攒在全局变量里的脚本会一直失败，直到释放这些内存。单次申请 256 MiB 或以上的内存会直接被拒绝。

**快速模式**：强制开启 JIT 编译器，并且从不安装指令计数钩子——因为 JIT 编译出的执行轨迹不会触发调试钩子，装了看门狗也只是一个静默失效的安全装置。Lua 解析器和转换会快很多（可以用[性能测试对话框](Benchmark.md)在你的硬件上实测），但陷入死循环的脚本会卡住该设备的数据处理流水线，直到你断开连接，没有任何东西能打断它。开启快速模式需要在确认对话框中确认你理解这一权衡。请先在安全模式下测试脚本，确认可靠后再切换。

### JavaScript 标准 API

JavaScript 引擎提供标准 ECMAScript 内建对象。没有浏览器 DOM，也没有 Node.js 模块。

| 类别 | 可用内容 |
|----------|-----------|
| **String** | `split`, `substring`, `indexOf`, `trim`, `replace`, `toUpperCase`, `toLowerCase`, `charAt`, `charCodeAt`, `startsWith`, `endsWith`, `includes`, `match`, `search`, `slice`, `padStart`, `padEnd` |
| **Array** | `length`, `push`, `pop`, `shift`, `unshift`, `slice`, `splice`, `reverse`, `sort`, `join`, `concat`, `map`, `filter`, `forEach`, `reduce`, `find`, `findIndex`, `indexOf`, `includes`, `every`, `some`, `fill`, `Array.from`, `Array.isArray` |
| **Number** | `parseInt`, `parseFloat`, `isNaN`, `isFinite`, `Number()`, `.toFixed()`, `.toString(radix)` |
| **Math** | `abs`, `min`, `max`, `round`, `floor`, `ceil`, `sqrt`, `pow`, `sin`, `cos`, `tan`, `atan2`, `log`, `exp`, `PI`, `E`, `random` |
| **JSON** | `JSON.parse()`, `JSON.stringify()` |
| **RegExp** | `/pattern/flags`, `.test()`, `.exec()`, `String.match()`, `String.replace()` |
| **Console** | `console.log()`, `console.debug()`, `console.info()`, `console.warn()`, `console.error()` |

### 全局状态

在 `parse()` 之外声明的变量会在同一个引擎会话的多次调用之间保持。可以用它们来做帧计数器、状态机、滑动平均和协议状态跟踪。

**Lua:**
```lua
local frameCount = 0
local history = {}

function parse(frame)
  frameCount = frameCount + 1
  -- ...
end
```

**JavaScript:**
```javascript
var frameCount = 0;
var history = [];

function parse(frame) {
    frameCount++;
    // ...
}
```

在以下三种情况下全局变量会被重置：重新加载项目、编辑并重新应用解析器代码、重启 SerialAgent。数据源的断开重连会保留它们，因此除非发生上述三件事之一，旧的计数器或状态机状态都会延续下来。

### 使用句柄快速访问表

如果你的解析器每帧都要写很多[表变量](Variables.md)，用 `tableSet(table, variable, value)` 按名字查找每个变量会成为性能瓶颈。可以在全局状态里一次性把名字解析成**句柄（handle）**，之后在每帧的执行路径上按句柄写入：

```javascript
// Runs once at load: resolve variable names to handles.
var H = tableHandleMany("DAQ/BRD-1", ["ch1", "ch2", "ch3", "ch4"]);

function parse(frame) {
  for (var i = 0; i < H.length; i++)
    tableSetH(H[i], frame[i]);   // no name lookup per write
  return [0];
}
```

`tableHandle(table, variable)` 解析单个变量（不存在时返回 `-1`）；`tableHandleMany` 一次解析一个表里的多个变量；`tableGetH(handle)` / `tableSetH(handle, value)` 按句柄读写。失效的句柄（例如编辑了表定义之后）是安全的空操作，脚本会在下次加载时重新解析。完整参考：[SDK 参考](SerialStudio-SDK.md)。

## 脚本模板（Lua 与 JavaScript）

在 Lua 或 JavaScript 平台下，帧解析器编辑器工具栏上的**选择模板…** 按钮会打开一个包含 28 个现成脚本模板的选择器，两种语言的模板格式相同。在内置平台下，位置换成了模板组合框，提供的是内置模板（参见前文内置模板一节）。

脚本模板选择器包含：AT 指令、Base64 编码、批量传感器数据、二进制 TLV、COBS 编码、逗号分隔、定宽字段、十六进制字节、INI 配置、JSON 数据、键值对、MAVLink、MessagePack、Modbus、NMEA 0183、NMEA 2000、竖线分隔、原始字节、RTCM 改正数、分号分隔、SiRF 二进制、SLIP 编码、制表符分隔、时间序列二维、UBX（u-blox）、URL 编码、XML 数据和 YAML 数据。

> **MessagePack 解码子集：** 该模板解码 fixint（正、负）、uint8/16/32、int8/16/32、float32、`nil`、布尔值和 fixstr（最长 31 字节），并支持用 fixarray/array16 和 fixmap/map16 路由到各通道。它**不**解码 float64（`0xCB`）、64 位整数（`0xCF`/`0xD3`）或 str8/str16/str32；遇到使用这些标记的值就会停止解码。Python 的 `msgpack` 库默认把浮点数打包成 float64，因此直接用标准 Python 模拟器调用 `msgpack.packb(value)` 产生的帧，这个模板在遇到第一个浮点字段后就无法继续解码。
>
> **COBS 解码范围：** 该模板只还原字节填充（byte-stuffing），并为还原出的每个字节输出一个十进制通道；如果 COBS 帧内部的有效载荷打包了浮点数、uint16 字段或其他多字节值，仍需再写一个脚本解析器（配合 Binary Direct 解码器）把这些字段拆出来。

当你在 Lua 和 JavaScript 之间切换时，SerialAgent 会自动在新语言中加载同一个模板。

## 实战示例

最简单的情形——CSV 行——见前文“一维数组”一节。示例 2 到示例 5 用 Lua 展示；后文的 JavaScript 到 Lua 迁移对照表给出了每种写法的 JavaScript 等价形式。

### 示例 1：JSON 负载

下面两个版本故意写法不同。Lua 版本按键出现的顺序返回扁平对象中每个数值型的值；JavaScript 版本通过 `JSON.parse` 读取三个指定名称的键。

**Lua:**
```lua
function parse(frame)
  local result = {}
  for key, value in frame:gmatch('"([^"]+)"%s*:%s*([%d%.%-]+)') do
    result[#result + 1] = tonumber(value)
  end
  return result
end
```

**JavaScript:**
```javascript
function parse(frame) {
    try {
        var obj = JSON.parse(frame);
        return [obj.temperature, obj.humidity, obj.pressure];
    } catch (e) {
        return [];
    }
}
```

### 示例 2：带帧头的二进制协议（Binary Direct）

**Lua:**
```lua
function parse(frame)
  if #frame < 8 then return {} end
  if frame[1] ~= 0xAA or frame[2] ~= 0x55 then return {} end

  local temp     = bit.bor(bit.lshift(frame[3], 8), frame[4]) / 100.0
  local pressure = bit.bor(bit.lshift(frame[5], 8), frame[6]) / 10.0
  local humidity = frame[7]
  return {temp, pressure, humidity}
end
```

**JavaScript:**
```javascript
function parse(frame) {
    if (frame.length < 8) return [];
    if (frame[0] !== 0xAA || frame[1] !== 0x55) return [];

    var temp = (frame[2] << 8 | frame[3]) / 100.0;
    var pressure = (frame[4] << 8 | frame[5]) / 10.0;
    var humidity = frame[6];
    return [temp, pressure, humidity];
}
```

### 示例 3：带状态的帧计数器

**Lua:**
```lua
local frameCount = 0

function parse(frame)
  frameCount = frameCount + 1
  local result = {frameCount}
  for _, field in ipairs(frame:split(",")) do
    result[#result + 1] = field
  end
  return result
end
```

### 示例 4：XOR 校验和验证

**Lua:**
```lua
-- Frame format: "1023,512,850*AB"
function parse(frame)
  local data, checkHex = frame:match("^(.+)%*(%x+)$")
  if not data then return {} end

  local checksumReceived = tonumber(checkHex, 16)
  local checksumCalc = 0
  for i = 1, #data do
    checksumCalc = bit.bxor(checksumCalc, data:byte(i))
  end

  if checksumCalc ~= checksumReceived then return {} end

  return data:split(",")
end
```

这个循环展示了基本原理；内置辅助函数一行调用就能完成同样的事，两种语言通用：`if checksumHex("XOR-8", data) ~= checkHex:lower() then return {} end`。参见后文校验和辅助函数一节。

### 示例 5：多报文状态机

**Lua:**
```lua
-- Device sends "A:temp,humidity" and "B:voltage,current"
local envValues   = {0, 0}
local powerValues = {0, 0}

function parse(frame)
  local msgType = frame:sub(1, 1)
  local data = frame:sub(3)

  if msgType == "A" then
    local fields = data:split(",")
    for i = 1, #fields do
      envValues[i] = tonumber(fields[i]) or 0
    end
  elseif msgType == "B" then
    local fields = data:split(",")
    for i = 1, #fields do
      powerValues[i] = tonumber(fields[i]) or 0
    end
  end

  return {envValues[1], envValues[2], powerValues[1], powerValues[2]}
end
```

## 校验和辅助函数

当设备在帧尾附带了你想要验证的 CRC 或 XOR 校验值，或者当你要拼一帧数据发出去时，可以用下面这些函数。每个脚本引擎在两种语言中都暴露了帧读取器用来做尾部校验的同一套校验和库，因此解析器、转换、输出控件、画布或控制回路都不需要自己维护 CRC 表：

| 函数 | 说明 |
|----------|-------------|
| `checksum(algorithm, data)` | 按线路字节序返回二进制字符串形式的摘要字节（`CRC-16-MODBUS` 为小端，其余为大端），可直接拼在有效载荷后面 |
| `checksumHex(algorithm, data)` | 返回相同摘要的小写十六进制字符串，用于与文本形式的帧尾比较 |
| `checksumAlgorithms()` | 算法名称列表：`XOR-8`、`MOD-256`、`CRC-8`、`CRC-16`、`CRC-16-MODBUS`、`CRC-16-CCITT`、`Fletcher-16`、`CRC-32`、`Adler-32` |

`data` 可以是字符串（JavaScript 中每个字符代表一个字节，Lua 中是原始字节），也可以是字节值数组（Lua 的数字表）。未知算法或其他类型的参数都会抛出脚本错误。在 Lua 中摘要就是普通字符串，因此 `checksum("CRC-16", body):byte(1, -1)` 能得到数字形式的各个字节；在 JavaScript 中请使用 `charCodeAt`。

```lua
-- Validate a "payload*HH" frame with an XOR-8 trailer
function parse(frame)
  local body, trailer = frame:match("^(.+)%*(%x%x)$")
  if not body or checksumHex("XOR-8", body) ~= trailer:lower() then return {} end
  return body:split(",")
end
```

## 按数据源配置解析器

包含多个数据源的项目会在项目编辑器中为每个数据源提供各自的**帧解析器**选项卡和各自的引擎，因此一个数据源里的全局变量不会影响另一个数据源。

没有自己解析器代码的数据源会使用数据源 0 的解析器，但前提是两个数据源使用同一个平台（Lua、JavaScript 或内置）。平台不同则它的帧会被丢弃。回退使用其他解析器的数据源在数据源 0 的引擎中运行，并共享它的全局变量。

## 规则与限制

1. 函数**必须**命名为 `parse`（区分大小写）。
2. `parse` 接收一个参数，即帧数据。
3. 它必须返回一个表（Lua）或数组（JavaScript），不能返回字符串、数字或 nil；无效或不完整的帧返回空表/空数组。
4. **仅限同步执行。** 引擎绝不会向宿主环境让出执行权，因此结果必须在 `parse()` 返回时就已经准备好。Lua 的协程函数虽然存在，但无法让 `parse()` 异步化；JavaScript 的 Promise/async 同理。
5. **每次解析调用 500 ms 执行超时**：JavaScript 始终生效，Lua 仅在安全模式下生效（参见前文安全与快速执行模式一节）。超时的调用会被中断并丢弃该帧。同一数据源连续三次超时会禁用该数据源的解析器。
6. 不能直接从脚本访问文件系统或网络，也不能导入模块；`deviceWrite` 和 `apiCall` 是唯一对外的出口。被排除的库列在前文 Lua 标准库一节；JavaScript 没有 DOM、`window` 或 `require`。
7. 无限制增长的全局表/数组会泄漏内存。请务必给历史缓冲区设上限。
8. **运行时环境。** Lua 为 LuaJIT 2.1（5.1 语法加兼容垫片），带 `base`（含协程函数）、`table`、`string`、`math` 和 `bit` 库。JavaScript 为 ECMAScript 7（ES2016）外加 `console`。两者的数字都是 IEEE 754 双精度浮点数，因此没有原生 64 位整数。

## 从 JavaScript 迁移到 Lua

如果你已有一个 JavaScript 解析器，想换成 Lua 以获得更好的性能，对应关系如下：

| JavaScript | Lua |
|---|---|
| `frame.split(",")` | `frame:split(",")` |
| `frame.length` | `#frame` |
| `frame.indexOf("x")` | `frame:find("x", 1, true)` |
| `parseInt(s, 16)` | `tonumber(s, 16)` |
| `parseFloat(s)` | `tonumber(s)` |
| `Math.floor(x)` | `math.floor(x)` |
| `array.push(v)` | `table[#table + 1] = v` |
| `array[0]`（0 起始索引） | `table[1]`（1 起始索引） |
| `var x = 0;` | `local x = 0` |
| `for (var i = 0; ...)` | `for i = 1, n do ... end` |
| `0xFF & mask` | `bit.band(0xFF, mask)` |
| `value << 8` | `bit.lshift(value, 8)` |
| `JSON.parse(frame)` | 按示例 1 用模式匹配提取，或使用内置 *JSON data* 模板 |
| `try { } catch(e) { }` | `pcall(function() ... end)` |
| `console.log(x)` | `console.log(x)` 或 `print(x)` |

## 从解析器调用 SerialAgent

解析器可以回复设备、触发动作、操控仪表盘或调用任意 API 命令。解析一行数据并不需要这些功能。下面四个辅助函数在帧解析器中均可直接调用；在数据集转换和画布（Canvas）控件中调用它们属于扩展功能（SerialAgent 按开源路线图逐步实现）。

### 向设备回写数据：`deviceWrite()`

当你刚解析完一帧的脚本需要回复设备时，使用 `deviceWrite`：确认收到一帧、提高报警设定值、把设备切换到新模式，或者在一个请求引脚上打脉冲。帧解析器可以直接调用它；在数据集转换中调用它属于扩展功能（SerialAgent 按开源路线图逐步实现）。

#### deviceWrite() 函数签名

```text
deviceWrite(data, sourceId?)
  data:     string (Lua) or string / array of bytes (JavaScript)
  sourceId: optional number; defaults to the source the parser belongs to
  returns:  { ok = true }                  on success
            { ok = false, error = "..." }  on failure
```

`deviceWrite` 是**同步且发送后不管（fire-and-forget）**的：它把字节交给驱动后立刻返回。它不等待回复、不重试，也不会阻塞解析。

调用会写入应用日志，格式为 `[deviceWrite] source=<id> bytes=<n> written=<n>`，方便调试。每秒写入超过一次的源每秒只记一行日志，行尾附上 `(+N more)` 表示合并了多少次调用。成功与失败状态发生变化时会立即记一条日志。

#### deviceWrite() Lua 示例

```lua
function parse(frame)
  local values = {}
  for _, field in ipairs(frame:split(",")) do
    values[#values + 1] = tonumber(field) or field
  end

  -- Raise alarm if temperature exceeds threshold
  if (tonumber(values[1]) or 0) > 80 then
    local r = deviceWrite("ALARM=1\n")
    if not r.ok then
      print("alarm write failed:", r.error)
    end
  end

  return values
end
```

#### deviceWrite() JavaScript 示例

```javascript
function parse(frame) {
  const values = frame.split(",");

  // Acknowledge every frame we successfully parsed
  if (values.length === 4) {
    const r = deviceWrite("ACK\n");
    if (!r.ok) console.warn("ack failed:", r.error);
  }

  return values;
}
```

#### 用 deviceWrite() 指定特定数据源

在多数据源项目中，省略 `sourceId` 会回写到该解析器所属的数据源。传入明确的 `sourceId` 可以写到另一个数据源，例如一个数据源负责命令通道、另一个负责遥测通道时：

```lua
function parse(frame)
  -- read telemetry on source 1, write commands to source 0
  deviceWrite("STATUS?\n", 0)
  return parseTelemetry(frame)
end
```

#### deviceWrite() 失败情况

`{ ok = false, error = ... }` 涵盖所有失败情况（`deviceWrite` 从不抛异常）。最常见的原因有：

- `"device not connected or write failed"`：该数据源没有活跃的驱动，或者驱动的 `write()` 返回了 0 或负数。
- `"deviceWrite: data is empty"`：有效载荷为 0 字节。
- `"deviceWrite: data must be a string"`（Lua）/ `"... string or byte array"`（JS）：参数类型不对。
- `"deviceWrite: sourceId must be a number"`：可选的第二个参数不是数字。
- `"dryRun"`：脚本正在测试或试运行环境中运行，这种环境下从不向设备写数据（参见后文试运行章节）。

#### 什么时候不要用 deviceWrite()

对于由用户单次触发的命令（按按钮、拖滑块），请改用**输出控件**：输出控件自带界面、参数校验和协议辅助函数（CRC、Modbus、NMEA 等）。当*解析器本身*需要对收到的数据做出反应时，`deviceWrite` 才是合适的工具。

不要在单次 `parse()` 调用里循环调用 `deviceWrite`，因为解析器阶段对每一帧都会运行，失控的写入会塞满链路。

### 触发动作：`actionFire()`

当解析器本身需要触发项目中已有的某个[动作](Actions.md)时，使用 `actionFire`，传入它的整数 `actionId`。返回格式与 `deviceWrite` 相同：成功返回 `{ ok = true }`，失败返回 `{ ok = false, error = "..." }`。调用日志格式为 `[actionFire] id=N index=M ok`。

```lua
function parse(frame)
  local values = frame:split(",")
  if tonumber(values[1]) and tonumber(values[1]) < 5 then
    actionFire(3)   -- "Emergency Shutdown"
  end
  return values
end
```

`actionId` 是动作稳定的标识符（来自 `project.action.list` 或项目编辑器），**不是**它在动作列表里的位置序号。

`actionFire` 在数据集转换和画布脚本中也可用，但在这两处调用它属于扩展功能（SerialAgent 按开源路线图逐步实现）。帧解析器可直接调用它。

### 控制仪表盘：`clearPlots()` 等辅助函数

解析器和数据集转换可以调用一小组仪表盘辅助函数，它们会影响用户在当前活动窗口里看到的画面。当数据应该改变视图时可以用它们：例如收到有效定位的瞬间清掉陈旧的 GPS 轨迹、设备通信正常后隐藏终端面板，或者设备报告进入新工作模式时切换到另一个工作区。这些函数**不会**修改项目文件，**不会**改动控件、数据集或动作，也**不会**向控制台写日志。

它们全都返回与 `deviceWrite` / `actionFire` 相同的结构：

```text
{ ok = true }
{ ok = false, error = "..." }
```

仪表盘辅助函数从不抛异常，也从不阻塞。帧解析器可以直接调用它们；在数据集转换和画布控件中调用它们属于扩展功能（SerialAgent 按开源路线图逐步实现）。

#### 仪表盘辅助函数参考

| 函数 | 参数 | 作用 |
|----------------------------------------|--------------------------------------|-------------------------------------------------------------------------------------------------------|
| `clearPlots()` | 无 | 清空所有时间序列缓冲区：折线图、多曲线图、FFT、GPS 轨迹、3D 曲线、瀑布图。 |
| `setPlotPoints(n)` | 整数，>= 1 | 修改所有折线图的横向样本窗口。效果等同于工具栏上的**点数（Points）**微调框。 |
| `setTerminalVisible(visible)` | 布尔值 | 显示或隐藏仪表盘终端面板。 |
| `setNotificationLogVisible(visible)` | 布尔值 | 显示或隐藏通知日志。 |
| `setClockVisible(visible)` | 布尔值 | 显示或隐藏仪表盘时钟。 |
| `setStopwatchVisible(visible)` | 布尔值 | 显示或隐藏仪表盘秒表。 |
| `setActiveWorkspace(idOrName)` | 整数工作区 id，或字符串名称 | 切换到指定名称（或编号）的工作区选项卡。字符串匹配不区分大小写。 |

`clearPlots` 只重置绘图数据缓冲区。控件设置、数据集定义、FFT 配置、坐标轴范围和动作都保持原样。调用之后，曲线会像往常一样继续绘制下一个进来的样本。

`setPlotPoints` 的效果与用户修改**点数（Points）**值完全相同：每条折线图都会重新配置它的滚动缓冲区。请在检测到工况切换后调用一次，不要每帧都调。

四个可见性辅助函数与用户界面上“显示终端 / 通知 / 时钟 / 秒表”这几个开关一一对应。作用范围是按窗口划分的：只影响当前活动的那个仪表盘窗口。

`setActiveWorkspace` 接受工作区的数字 `workspaceId`（>= 1000）或它的标题字符串。如果没有工作区匹配该名称，它会返回 `{ ok = false, error = "setActiveWorkspace: no workspace named \"X\"" }`。

#### 示例：收到有效定位后重置 GPS 曲线

很多 GPS 接收机在第一次真实定位之前的几秒内会输出 `0, 0`（或上次已知的位置旧值）。这会在曲线上画出一条从原点拉到第一个有效样本的垃圾线。监听从未定位到定位的状态跳变，然后只清空一次。

**Lua:**
```lua
local hadValidFix = false

function parse(frame)
  -- Frame: "lat,lon,quality"  (quality 1 = GPS fix, 0 = no fix)
  local lat, lon, quality = frame:match("([^,]+),([^,]+),([^,]+)")
  lat     = tonumber(lat)
  lon     = tonumber(lon)
  quality = tonumber(quality) or 0

  if not hadValidFix and quality > 0 then
    clearPlots()
    hadValidFix = true
  end

  return {lat, lon, quality}
end
```

**JavaScript:**
```javascript
var hadValidFix = false;

function parse(frame) {
  const parts   = frame.split(",");
  const lat     = parseFloat(parts[0]);
  const lon     = parseFloat(parts[1]);
  const quality = parseInt(parts[2], 10) || 0;

  if (!hadValidFix && quality > 0) {
    clearPlots();
    hadValidFix = true;
  }

  return [lat, lon, quality];
}
```

#### 示例：设备切换模式时切换工作区

多模式设备（例如在*待机*、*校准*和*飞行*之间切换的飞控）可以让解析器来驱动仪表盘布局，使用户看到的始终是与当前设备模式对应的工作区。

**Lua:**
```lua
local lastMode = nil

function parse(frame)
  -- Frame: "MODE=Flight,alt=120,speed=42"
  local mode = frame:match("MODE=([^,]+)")
  if mode and mode ~= lastMode then
    setActiveWorkspace(mode)
    lastMode = mode
  end

  local alt   = tonumber(frame:match("alt=([%-%d%.]+)"))   or 0
  local speed = tonumber(frame:match("speed=([%-%d%.]+)")) or 0
  return {alt, speed}
end
```

**JavaScript:**
```javascript
var lastMode = null;

function parse(frame) {
  const modeMatch  = frame.match(/MODE=([^,]+)/);
  const mode       = modeMatch ? modeMatch[1] : null;
  if (mode && mode !== lastMode) {
    setActiveWorkspace(mode);
    lastMode = mode;
  }

  const alt   = parseFloat((frame.match(/alt=([\-\d.]+)/)   || [])[1] || 0);
  const speed = parseFloat((frame.match(/speed=([\-\d.]+)/) || [])[1] || 0);
  return [alt, speed];
}
```

#### 什么时候不要用仪表盘辅助函数

这些是粗粒度的界面命令，所以每次调用都应该由一个状态跳变来触发（比如 `hadValidFix`、`lastMode`），每个事件只触发一次：每帧都调 `clearPlots` 会得到一张空图，每帧都调 `setActiveWorkspace` 会把用户的视图扯得来回跳。

脚本驱动的界面变化是临时的。用户在工具栏上的开关、**点数（Points）**微调框和活动工作区会持久保存到 QSettings 或项目文件中，而脚本的职责是响应数据，不应覆盖用户的选择。这些辅助函数只影响当前活动的仪表盘窗口；在多窗口布局中脚本无法指定某一个特定窗口。

### 调用任意 API 命令：`apiCall()`

当专用辅助函数（`deviceWrite`、`actionFire` 以及前文介绍的仪表盘辅助函数）都覆盖不了你的需求时，请使用 `apiCall`。它就是通过 TCP 7777 端口对外部客户端暴露的同一套命令接口。帧解析器可以直接调用它；在数据集转换和画布控件中调用它属于扩展功能（SerialAgent 按开源路线图逐步实现）；控制回路也可以调用它。

项目自带的脚本属于第一方脚本，因此网关对它们不设白名单、不限速率，也不限制负载大小。授权确认环节设在网络一侧。远程 TCP 客户端在执行任何设备写入、安装或替换项目脚本之前，仍然必须先通过用户授权提示。

由于项目文件可能来自别人，有一小批命令会被拒绝提供给项目脚本和[宏](Macros.md)使用。调用时不会弹窗询问：它直接返回 `ok: false`，并在 `error` 中说明该命令不对项目脚本开放。

| 对脚本拒绝的命令 | 原因 |
|-----------------------|-----|
| `extensions.addRepository`, `extensions.removeRepository`, `extensions.install`, `extensions.uninstall` | 安装代码由你决定，而不是由项目决定。 |
| `licensing.activate`, `licensing.activateOffline`, `licensing.deactivate`, `licensing.enableTrial`, `licensing.setLicense` | 更改授权状态由你决定，而不是由项目决定。 |
| `ui.automation.click`, `ui.automation.key` | 能点击和打字的脚本可以做出你能在窗口里做的任何事。只读取界面的命令（`ui.automation.listWindows`、`ui.automation.listElements`、`ui.automation.screenshot`）仍然可用。 |
| `project.open` 打开本项目自身以外的任何文件 | “允许此项目启动程序吗？”的回答是按项目文件分别记住的，如果脚本打开了另一个项目，就能借用那个项目的授权回答。 |
| `project.save` 保存到本项目自身以外的文件，或经由保存对话框保存 | 把另一个项目的文件覆盖保存的脚本会接管那个项目的启动授权回答。 |

有一个例外对所有调用者都适用：启动外部程序（`system.exec`，或进程 I/O 数据源启动其程序）每个项目只会询问一次（参见[控制回路](Control-Loop.md)和[进程 I/O](Drivers-Process-IO.md)）。

```text
apiCall(method, params?) -> { ok, result?, error?, errorCode?, errorData? }
```

`method` 是点分格式的命令名（例如 `"dashboard.snapshot"`、`"ui.window.setActiveGroup"`、`"console.send"`）。`params` 是可选的对象/表，对应 TCP API 接受的同一套 JSON 参数。完整命令目录见 [API 参考](API-Reference.md)。

另一个辅助函数 `apiCallList()` 会返回包含所有已注册命令名的数组，方便在解析器控制台里快速摸索可用命令。

#### apiCall() 返回结构

| 字段 | 何时存在 | 说明 |
|--------------|--------------|------------------------------------------------------------------------------|
| `ok` | 总是存在 | 命令执行成功为 `true`，否则为 `false`。 |
| `result` | 成功时 | 命令特定的结果对象。命令无返回值时不存在该字段。 |
| `error` | 失败时 | 人类可读的错误消息。 |
| `errorCode` | 失败时 | `INVALID_PARAM`、`MISSING_PARAM`、`UNKNOWN_COMMAND` 等之一。 |
| `errorData` | 失败时 | 可选的结构化诊断信息（例如最接近的命令名建议）。 |

`apiCall` 从不抛异常。每一种失败情况（未知命令、参数错误、内部异常）都返回结构化的 `{ ok = false, ... }` 表。

#### 在试运行代码中（测试对话框与 dryRun 命令）

**使用样本数据测试**对话框、转换编辑器的测试功能，以及试运行 API 命令（`project.frameParser.dryRun`、`project.dataset.transform.dryRun` 以及 [API 参考](API-Reference.md)中列出的其他试运行命令）都在无副作用的隔离环境里运行你的脚本，因此测试不会留下任何痕迹。在这种代码里：

- `apiCall()`、`deviceWrite()`、`actionFire()` 以及仪表盘辅助函数直接返回 `{ ok = false, error = "dryRun" }`，不会分发任何实际操作。
- `notify*`、`console` 和 `print` 的输出会被丢弃。
- `mqttPublish` 返回 `-1`。
- 对表的写入落到一份用完即弃的临时副本上：读取能看到当前值，但运行中的真实表绝不会改变。

检查 `ok` 的脚本在试运行中的表现，就和没接设备时一样。

#### apiCall() 示例

**Lua（故障标志位变高时切到对应的工作区）：**

```lua
local lastFaultBit = 0

function parse(frame)
  local values = frame:split(",")

  local fault = tonumber(values[4] or "0") or 0
  if fault ~= 0 and lastFaultBit == 0 then
    apiCall("ui.window.setActiveGroup", { groupId = 1002 })
    print("[FAULT] code=" .. fault)
  end
  lastFaultBit = fault

  return values
end
```

**JavaScript（收到告警时检查仪表盘状态）：**

```javascript
function parse(frame) {
    const values = frame.split(",");
    if (values[0] === "ALERT") {
        const status = apiCall("dashboard.getStatus");
        if (status.ok && status.result.running)
            console.warn("ALERT received, dashboard at " + status.result.fps + " fps");
    }
    return values;
}
```

**Lua（列出可用命令）：**

```lua
function parse(frame)
  if not _G.__listed then
    _G.__listed = true
    local cmds = apiCallList()
    print("Registered commands: " .. #cmds)
    for i = 1, math.min(5, #cmds) do
      print("  " .. cmds[i])
    end
  end
  return { frame }
end
```

#### 什么时候不要用 apiCall()

`apiCall` 在解析器调用内同步执行：它在流水线线程上一直阻塞，直到命令在 GUI 线程上执行完毕。繁重的工作（批量修改、保存项目、MDF4 导出）会卡住帧处理，所以每次调用都要由事件状态跳变触发，绝不要每帧都调用。

对于清空曲线、切换面板显隐或切换工作区这类操作，直接用专用的 `clearPlots()`、`setPlotPoints()` 和 `setActiveWorkspace()` 更清楚也更便宜。会改动项目的命令（`project.save`、`project.batch`、`groups.delete`）放在一次性的初始化钩子里没问题，但不该从数据流处理流水线里触发。

在未编译扩展模块的构建中，对应的扩展命令处理程序（Modbus、CAN、会话、MDF4、MQTT 等）不会注册，此时 `apiCall` 会返回 `{ ok = false, errorCode = "UNKNOWN_COMMAND" }`。在假定成功之前请先检查 `ok`。

## 性能建议

- **有内置模板覆盖格式时就用内置模板；否则处理高频数据请用 Lua。** Lua 基于栈的接口避免了 QJSValue 装箱开销。可以用[性能测试对话框](Benchmark.md)在你的硬件上实测差别。
- 对无效帧优先提前返回，跳过昂贵的逻辑。
- 给全局历史缓冲区设一个固定的最大容量上限。
- 尽可能复用同一个全局结果表，减少内存分配。
- 在 Lua 中搜索字面字符串时，使用带 `plain=true`（第三个参数）的 `string.find`，不要用模式匹配。

## 另请参阅

- [SDK 参考](SerialStudio-SDK.md)：解析器可用来处理解码结果的 `deviceWrite`/`actionFire`/`apiCall`/`tableGet` 接口。
- [数据集数值转换](Dataset-Transforms.md)：用于校准、滤波和单位换算的按数据集 `transform(value)` 函数。
- [控制台标注](Console-Annotations.md)：为原始控制台字节添加标签以便检查的一种解码器，独立于解析流水线。
- [数据流](Data-Flow.md)：数据如何从设备经过解析流向仪表盘。
- [输出控件](Output-Controls.md)：输出控件在独立的 JavaScript 引擎中运行 `transmit(value)`（扩展功能）；那并不是解析器代码。
- [项目编辑器](Project-Editor.md)：编写和配置解析器代码的地方。
- [运行模式](Operation-Modes.md)：项目文件模式（以及自定义解析器）在何时生效。
- [性能测试对话框](Benchmark.md)：在你的硬件上测量每种语言 `parse()` 的吞吐量（Lua 对比 JavaScript，纯数值对比混合数据）。
- [故障排除](Troubleshooting.md)：常见解析器问题及解决办法。
