# 数据集数值转换

你的压力传感器打印出 `2048`，但 ADC 读数 2048 并不是压力。数据集转换会在它到达看板之前把它变成 PSI（磅/平方英寸）。用 Lua 编写时，整个转换只有三行：

```lua
function transform(value)
  return value * 100 / 4095
end
```

把它粘贴到项目管理器中某个数据集的**转换**（Transform）对话框里（见下文“使用转换对话框”）。你需要先有一个项目；添加数据集的方法见[项目管理器](Project-Editor.md)。**数据集**是数据的一个通道，例如 `pressure`。**原始值**是[帧解析器](Frame-Parser.md)为该通道提取出的数值；默认情况下，像 `2048,3.3` 这样的逗号分隔行会在每个逗号处拆出一个原始值。转换函数返回的任何东西，都会替换所有曲线、控件、导出和报警中使用的原始值。

数据集转换可以用 **Lua**、**JavaScript** 或 **Expression**（表达式）编写。表达式是一条单一的算术公式，例如 `v * 0.01 + 273.15`，外面不包函数。如果不确定选哪种，做缩放和限幅选表达式，带记忆逻辑（滤波器、计数器）选 Lua。Lua 和 JavaScript 转换使用 `transform(value)` 函数；表达式转换没有函数，见下文“表达式转换”。

三种语言的数据集转换均为扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。在 SerialAgent 的开源路线图中，相关编辑与连接支持将逐步实现并开放。

如果需要在项目中停用转换，可在项目管理器中右键点击该数据集并选择**移除转换**（Remove Transform）。移除转换始终可用，且操作可以撤销。

## 概述

帧解析器（`parse(frame)`）生成一个原始值数组，每个值按帧索引（Frame Index，即数值在解析后数组中的位置）映射到一个数据集。可选的转换位于解析器与看板之间：

```mermaid
flowchart LR
    A["parse(frame)"] --> B["Raw Value"]
    B --> C["transform(value)"]
    C --> D["Dashboard"]
```

标定、单位换算、滤波和派生量（变化率、累加值、分贝）适合放在这里完成，而协议解码应留在帧解析器中。没有转换的数据集原样显示解析出的原始值。通过只修改各数据集的转换，你可以在多个项目间复用同一个解析器，而各自采用不同的标定参数。

### 何时格式设置就已足够

简单的线性缩放和偏移不需要写脚本。在数据集页面的**数值格式**（Value Format）下设置斜率和偏移即可（见[项目管理器](Project-Editor.md)）。同一页面还提供定点数与位域解码、十六进制和二进制显示（**标签格式**，Label Format）以及数值到文本的**标签**（Labels）映射。格式和标签是基础功能，未使用转换的项目可直接连接运行。

一个数据集可以同时组合格式、转换和标签。格式先解码解析出的数值，转换接收到的是解码后的数字。对于以转换结果作为唯一来源的计算数据集（computed dataset），格式改为解码转换的结果。标签以及十六进制或二进制表示最后应用，且只作用于屏幕上的文本。每条曲线、每个报警和每次导出读取的都是经过格式和转换处理后的数值。

转换还可以读写[变量](Variables.md)表：在项目时定义的常量，以及跨帧保持数值的计算变量（computed variable）。借助它们，你可以把同一个标定参数传给多个通道，让一个转换的结果供给另一个转换使用，或者为积分器、滤波器或锁存器保存状态。

## `transform()` 函数

Lua 和 JavaScript 转换使用此函数。表达式转换没有函数。

### 转换函数签名

**Lua：**

```lua
function transform(value)
  return value * 0.01 + 273.15
end
```

**JavaScript：**

```javascript
function transform(value) {
    return value * 0.01 + 273.15;
}
```

### 转换函数输入

`value` 参数是已经从帧中解析出来并按帧索引映射到此数据集的数值。数值型输入以浮点数形式传入（Lua `number` / JS `number`）。其他任何内容以字符串形式传入（Lua `string` / JS `string`）。

因此，非数值的数据集值也会以字符串形式进入转换。如果转换返回数字，数据集就变为数值型；如果返回字符串，则保留该字符串值。

### 转换函数输出

在 Lua 和 JavaScript 中，函数返回一个数字；对于文本数据集则返回字符串。返回值在所有地方替换原始值：看板控件、曲线、CSV 导出、MDF4 导出和 API。

| 情况 | 结果 |
|-----------|--------|
| 返回数字 | 数据集值为该数字。 |
| 返回字符串 | 该字符串作为数据集值保留。 |
| 返回 `nil`（Lua）或 `undefined`（JavaScript），或在任一语言中返回 `NaN` 或无穷大数 | 保留原始值。 |
| 抛出异常、报错，或运行时间超过 100 ms | 保留原始值，并向应用日志写入一条包含错误消息和数据集 ID 的警告。 |

## 使用转换对话框

1. 打开项目管理器，在树中选中一个数据集（添加数据集的方法见[项目管理器](Project-Editor.md)）。
2. 点击数据集工具栏中的**转换**（Transform）按钮。
3. 打开标题为 “Dataset Value Transform”（数据集数值转换）的对话框，其中包含：
   - **语言选择器。** Lua、JavaScript 或 Expression。默认为该数据源帧解析器的语言，但每个数据集可以单独选择。
   - **模板下拉列表。** 34 个常用操作的现成转换模板。选择表达式时禁用。
   - **代码编辑器。** 带语法高亮和自动补全。
   - **清除**（Clear）按钮。把编辑器重置为占位内容。
   - **参数表**（Parameters）。转换以 `params.<name>` 形式读取的命名值；见下文“数据集参数”。
   - **测试区**（Test area）。输入原始值，点击 Test（测试），查看转换后的输出。测试会先加载共享库和参数表，因此调用库函数的转换在测试时的表现与实际运行一致。
4. 编写或选取一个 `transform(value)` 函数。
5. 点击**应用**（Apply）把转换保存到数据集。

如果数据集还没有转换，编辑器会预填一段解释 `transform(value)` 的注释。这段注释是占位符，不是转换；**应用**的行为取决于编辑器中的内容：

| 编辑器内容 | 点击“应用”的结果 |
|----------------|--------------|
| 只有占位注释，或内容为空 | 不保存任何内容，数据集继续显示原始值，对话框关闭。 |
| 没有 `transform()` 函数的文本或注释 | 被拒绝并提示 “The value transform must define a transform(value) function.”（数值转换必须定义 transform(value) 函数）；对话框保持打开，直到你定义 `transform()` 或点击**清除**。 |
| 有效的转换 | 保存到数据集。 |

### 切换语言

切换语言下拉列表时，如果当前代码与某个已知模板一致，编辑器会自动加载新语言中对应的模板。自定义代码保持原样，不会被自动翻译，因此你需要自己为新语言重写它。

## 实用示例

开头的压力示例是最简单的情况。再看三个例子：

### 示例 1：有噪声的温度传感器

PT100/RTD 传感器的读数在真实值附近波动 ±0.5 °C。用指数移动平均（EMA）可以平滑它：

```lua
local alpha = 0.15
local ema

function transform(value)
  if ema == nil then
    ema = value
  end

  ema = alpha * value + (1 - alpha) * ema
  return ema
end
```

状态保留规则见下文“持久化状态”。

### 示例 2：罗盘航向归一化

磁力计以弧度报告航向，而你希望转换为角度并归一化到 0 到 360 之间：

```lua
function transform(value)
  local degrees = value * 180 / math.pi
  return degrees % 360
end
```

### 示例 3：带死区的电池电压

电池监测器断开时在 0 V 附近波动。这个转换抑制 0.5 V 以下的噪声：

```lua
function transform(value)
  if value < 0.5 then
    return 0
  end

  return value
end
```

## 表达式转换

**表达式**（Expression）是转换对话框语言下拉列表中继 Lua 和 JavaScript 之后的第三种语言，同样属于扩展功能。它没有函数、没有语句，也不使用脚本引擎。编辑器中只保存一条算术表达式，其计算结果就是数据集的新读数：

```text
v * 0.01 + 273.15
```

表达式会编译成一个扁平的程序，运行时无需分配内存，因此在最常见的缩放、限幅和多通道组合场景中是开销最小的选择。当转换需要保存状态、跨多行分支判断、访问表（table）或调用 `deviceWrite` 时，再改用 Lua 或 JavaScript。

以 `#` 开头的行是注释，一直延续到行尾。

### 表达式输入

| 名称 | 取值 |
|------|-------|
| `v`  | 本次采样的原始值 |
| `t`  | 该帧在应用单调时钟上的时间戳（秒），与 JS 转换中 `info.timestampMs` 使用同一时钟。流开始时不从 0 起算：如需经过时长，请使用 `dt`，或减去第一个采样的 `t`。 |
| `dt` | 距上一次采样的秒数；连接后或重新编译后的第一个采样为 0 |
| `n`  | 采样索引，从 0 开始 |
| `pi`、`e`、`nan`、`inf` | 常量 |

要读取同一数据源的另一个数据集，请使用它的**脚本别名**（Script Alias），也就是 `datasetGetRaw` 和 API 所接受的标识符。在项目管理器中数据集的“脚本别名”字段里设置别名。数据集标题不会被解析：标题只是显示文本，可以随时更改，而别名保持稳定。

```text
v * shunt_current
```

没有别名的数据集通过其**数据集 ID** 引用，并用花括号包起来，因为裸数字会被当成数字常量：

```text
v * {12}
```

花括号也可以包裹包含空格的别名。

同级数据集的取值是它最近发布的值，因此树中靠后处理的数据集引用它时，拿到的是它上一帧的采样值。请据此在项目管理器中安排数据集的先后顺序。

`sample(name, k)` 读取数据集往前第 `k` 个采样的值，最大为 256：

```text
v - sample(shunt_current, 1)
```

名称写裸标识符或花括号形式，从不加引号。

### 表达式：读取变量表

表达式用 `table(name, variable)` 读取表变量，与 `tableGet` 在 Lua 和 JavaScript 中读取的是同一批常量和计算变量：

```text
v * table(calibration, voltage_scale)
```

两个名称都写裸标识符；包含空格时用花括号。变量在表达式编译时解析为句柄，因此每次采样读取只需一次数组查找。未知变量会产生编译错误，错误消息中给出对应的名称组合。

访问是**只读**的。在表达式中写入变量会引入执行顺序依赖；需要写入时应改用 Lua 或 JavaScript 转换中的 `tableSet`。计算变量与同级数据集一样需要注意处理顺序：表达式看到的是最后写入的值；如果某个变量在同一帧中靠后写入，表达式读到的是上一帧的值。

在音频数据源或任何运行在流通道（stream lane）上的数据源中，`table()` 无法通过编译，因为变量存储属于另一个线程。

### 表达式运算符与函数

运算符按结合优先级从低到高排列：`||`、`&&`、`==` `!=`、`<` `<=` `>` `>=`、`+` `-`、`*` `/` `%`、`^`（右结合）、一元 `-` 和 `!`，以及条件运算符 `condition ? a : b`。

| 参数个数 | 函数 |
|-------|-----------|
| 一元（一个参数） | `abs` `floor` `ceil` `round` `sqrt` `cbrt` `exp` `log` `log10` `log2` `sin` `cos` `tan` `asin` `acos` `atan` `sinh` `cosh` `tanh` `deg` `rad` |
| 二元（两个参数） | `min` `max` `pow` `atan2` `hypot` |
| 三元（三个参数） | `clamp` `lerp` |

`log` 是自然对数。`deg` 和 `rad` 在弧度与角度之间换算。

### 表达式示例

```text
# Scale and offset an ADC reading
v * 0.01 + 273.15
```

```text
# Limit to a range
clamp(v, 0, 100)
```

```text
# Ratio of two channels, guarding the divide
bus_voltage == 0 ? 0 : v / bus_voltage
```

```text
# Difference from one sample ago
v - sample(flow, 1)
```

```text
# Rate per second, guarding the first sample where dt is 0
dt == 0 ? 0 : (v - sample(flow, 1)) / dt
```

### 表达式限制

一个表达式转换（扩展功能）最多编译为 512 个节点，每个运算符、函数调用、数字或名称各计为一个节点。超出的表达式会被拒绝并报 `expression too long`。`sample(name, k)` 中的 `k` 最大接受 256。编译错误只报告一次，之后数据集发布原始值。

选择表达式时，模板下拉列表会被禁用，因为内置模板都是 Lua 和 JavaScript 代码，没有对应的表达式版本。

## 持久化状态

在 Lua 或 JavaScript 数据集转换（扩展功能）中，声明在转换代码顶层、`transform()` 函数之外的变量会在帧与帧之间保持数值。滤波器正是这样记住上一次输出的，计数器也正是这样记住计数值的。每个数据集都有自己独立的一份副本，因此两个通道上的两个 EMA 绝不会共享同一个变量。记住上一次读数的滤波器就是一个带有短暂记忆的转换；当你断开连接时，它会把一切都忘掉。

有状态的变量请在文件顶部用 `local`（Lua）或 `var`（JavaScript）声明，让翻看转换代码开头的人一眼就能看出哪些变量承载状态。两种语言对未声明的全局变量处理不同：

| 语言 | 顶层 `local` / `var` | 未声明的全局变量（无声明） |
|----------|--------------------------|------------------------------|
| Lua | 仅当前数据集私有 | 也是数据集私有；但仍建议写 `local` |
| JavaScript | 仅当前数据集私有 | 写入共享引擎，会跨数据集泄漏 |

**Lua：在文件顶部声明 `local`：**

```lua
local alpha = 0.1
local ema

function transform(value)
  if ema == nil then
    ema = value
  end

  ema = alpha * value + (1 - alpha) * ema
  return ema
end
```

`alpha` 和 `ema` 在多次调用之间保持，且仅属于当前数据集。同一数据源上的另一个数据集即使也有自己的 `local ema`，既看不到也不会覆盖它们。

**JavaScript：在文件顶部声明 `var`：**

```javascript
var alpha = 0.1;
var ema;

function transform(value) {
  if (ema === undefined)
    ema = value;

  ema = alpha * value + (1 - alpha) * ema;
  return ema;
}
```

Serial Studio 会包装每个 JavaScript 转换，使顶层 `var` 声明属于该数据集，而不是共享引擎。

### JavaScript 中的未声明全局变量

JavaScript 中的隐式全局变量会写入共享引擎的全局对象，因此另一个犯了同样错误的数据集会把它的值覆盖掉：

```javascript
// WRONG: ema has no var, so it is a global on the shared engine.
function transform(value) {
  if (typeof ema === 'undefined') ema = value;
  ema = 0.1 * value + 0.9 * ema;
  return ema;
}
```

请改为在顶部声明 `var ema;`。Lua 没有这个问题；见上表。

### 辅助函数

在 JavaScript 中，定义在文件顶部的辅助函数（例如 `function clamp(x, lo, hi) { ... }`）同样按数据集私有，因此可以放心使用。

在 Lua 中，辅助函数请写成 `local function`：

```lua
local function clamp(x, lo, hi)
  if x < lo then return lo end
  if x > hi then return hi end
  return x
end

function transform(value)
  return clamp(value, 0, 100)
end
```

在 Lua 中，顶层的普通 `function foo() end` 同样保持数据集私有。`local function` 是更清晰的写法。

### 状态何时重置

持久化状态（顶层的 Lua 和 JavaScript 变量，以及表中的计算变量）在以下时刻被清除：

- 设备断开连接（转换引擎被销毁）。
- 用户在转换编辑器中点击**应用**（引擎带着全新状态重新编译）。
- 项目被重新加载，或在有修改的情况下保存。

因此滤波器和累加器在每次连接时都会从头开始。在同一次连接内，帧与帧之间没有任何机制会清除它们。

## 计算数据集

在项目管理器中，如果一个 Lua 或 JavaScript 转换从不读取 `value`，Serial Studio 会在项目加载时把它的数据集标记为**计算**（computed），并将帧索引（Frame Index）输入框置灰。检查查找的是独立的标识符 `value`，不包括 `something.value` 或 `obj:value`。如果某个转换忽略 `value`，但本意是由传入帧按帧驱动的列来驱动，就会因此失去帧索引。要让数据集继续由传入帧驱动，至少读取一次 `value`。

计算数据集没有帧索引，因此传入帧中的任何内容都不会直接喂给它。你也可以在项目管理器中自己勾选计算复选框。转换完全自行计算数值（通常通过读取其他数据集或表变量），此时 `value` 参数恒为 `0`。

```lua
function transform(value)
  local a = datasetGetFinal(10)   -- final value of the dataset with ID 10
  local b = datasetGetFinal(11)
  return (a + b) / 2              -- average of two channels
end
```

计算数据集用于派生指标（平均值、比值、总和、占总量的百分比）——这些指标需要出现在看板和导出数据中，但本身不在线上的传输格式里。计算数据集仍然按树中的顺序在每一帧执行，因此请把它放在它所读取的数据集之后。

## 共享库与参数

大型项目会在许多数据集中重复同一个公式。想象四十个 RTD 通道，每个都携带同一份转换代码的副本，只有三个常量不同。两个项目级功能可以消除这些重复副本。

### 共享库

项目可以保存一段所有 Lua 转换都能调用的 Lua 代码块，以及一段所有 JavaScript 转换都能调用的 JavaScript 代码块。它们位于项目管理器树顶部的**项目脚本**（Project Scripts）下，紧挨着控制回路（Control Loop），名称分别是 **Lua Library** 和 **JavaScript Library**。转换编辑器里也有 **Open Lua Library**（打开 Lua 库）/ **Open JavaScript Library**（打开 JavaScript 库）按钮，会直接跳转到当前语言所用的那个库。API 同样暴露它们（`project.transformLibrary.get`、`project.transformLibrary.set`、`project.transformLibrary.dryRun`，每个都接受可选参数 `language`，取值为 `lua` 或 `js`）。

```lua
-- Shared library
function rtd(raw, p)
  return (raw * p.scale + p.offset) / p.r0
end
```

在各数据集转换编译之前，这段代码块会针对每个数据源的转换状态执行一次，写入其全局表。它的顶层函数通过普通的全局查找对每个 Lua 转换可见，而转换自身的 `local` 值仍然保持私有。由于库是在编译时求值的，调用其中一个库函数的开销与调用本地辅助函数相同。

JavaScript 库的工作方式相同：它会针对每个数据源转换引擎的全局对象求值一次，因此其顶层函数对该数据源的每个 JavaScript 转换闭包都可见。每个库只对本语言的转换可见，而表达式转换没有可调用的函数。

如果库编译或运行失败，各转换仍会在没有库的情况下编译。调用了缺失函数的转换会回退使用原始值，失败信息会显示在问题中心（Problem Center）的 “the shared Lua library”（共享 Lua 库）或 “the shared JavaScript library”（共享 JavaScript 库）条目下。修好库之后，点击“应用”引擎就会重新编译，无需重新连接。

### 数据集参数

每个数据集都可以携带命名参数，供其转换以 `params` 读取。在转换对话框的**参数**（Parameters）表中添加，每行一个名称和值；也可以通过 API 添加（`project.dataset.update {transformParams: {...}}`）。值有类型区分：数字文本变成数字，`true` 和 `false` 变成布尔值，其他内容保持字符串。

```lua
-- Dataset transform: the same three lines on every RTD channel
function transform(value)
  return rtd(value, params)
end
```

当一个数据集的 `transformParams` 设为 `{"scale": 0.1, "offset": -40, "r0": 100}`，下一个设为 `{"scale": 0.1, "offset": -40, "r0": 1000}` 时，两个通道共享同一个公式，区别只在于各自的表行。

`params` 在 Lua 和 JavaScript 中都可用。在 Lua 中它是转换环境里的一个表（`params.r0`）；在 JavaScript 中它是传给转换闭包的对象（`params.r0`）。两者都在编译时固定，因此编辑参数会触发转换重新编译。表达式转换不读取 `params`，在表达式中请改用变量表。

## 表 API

Lua 和 JavaScript 数据集转换（扩展功能）有四个内置函数，用于读写项目的变量表。表达式转换改用 `table(name, variable)` 读取变量，且不能写入。关于这些表本身的说明见[变量](Variables.md)。以下是转换视角看到的 API。

| 函数                       | 返回值                        | 作用 |
|--------------------------------|--------------------------------|---------|
| `tableGet(table, reg)`         | number、string 或 nil/undefined | 读取用户定义的变量 |
| `tableSet(table, reg, value)`  | 无 | 写入一个**计算**变量（常量只读） |
| `datasetGetRaw(id_or_alias)`   | number、string 或 nil/undefined | 当前帧中任意数据集的原始值（转换前） |
| `datasetGetFinal(id_or_alias)` | number、string 或 nil/undefined | 当前帧中已经处理过的任意数据集的最终值（转换后） |

这套 API 在 Lua 和 JavaScript 中完全一致。`table` 和 `reg` 是字符串。数据集查找既接受项目管理器中每个数据集旁边显示的整数数据集 ID（即 API 中的 `uniqueId`），也接受数据集的别名字符串（**脚本别名**字段）。数字参数一律按数据集 ID 处理，字符串参数一律按别名处理，因此 `datasetGetRaw(128)` 和 `datasetGetRaw("128")` 是两种不同的查找。未知别名会返回 `nil`/`undefined`，并发出一次性的控制台警告，与未知数据集 ID 的处理相同。

如果你的转换每次处理数值都要访问同一批变量，可以把名称一次性解析为**句柄**（handle），然后使用 `tableGetH` / `tableSetH`，省去每次调用的名称查找。见[使用句柄快速访问表](SerialStudio-SDK.md)。

**Lua 示例：用全项目统一的标定系数缩放电压读数：**

```lua
function transform(value)
  local k = tableGet("calibration", "voltage_scale")  -- constant
  return value * (k or 1.0)
end
```

**JavaScript 示例：同样的思路。**

```javascript
function transform(value) {
  var k = tableGet("calibration", "voltage_scale");
  return value * (k !== undefined ? k : 1.0);
}
```

**写入计算变量：一个转换发布，另一个转换消费：**

```lua
-- Dataset 10 (processed first): publish the total current
function transform(value)
  tableSet("runtime", "total_current", value)
  return value
end
```

```lua
-- Dataset 20 (processed later): compute power from current × voltage
function transform(value)
  local i = tableGet("runtime", "total_current") or 0
  return value * i
end
```

### 处理顺序

转换按顺序应用：分组按帧顺序，组内数据集按分组顺序。在单帧内部：

- `datasetGetRaw(uid)` 只对当前数据集以及在它之前已处理的数据集返回当前帧的原始值。靠后的数据集仍保存上一帧的原始值，因为原始值和最终值都是按数据集逐个增量写入的，而不是先统一做一遍预处理。
- `datasetGetFinal(uid)` 只对已经完成转换的数据集有效（同一分组中靠前的数据集，或更早分组中的任意数据集）。
- 计算变量保存最后一次写入的值，因此在一帧中写入的值在下一帧仍然可见，这很适合积分器、微分器和锁存标志。如果希望某个变量每帧都从头开始，请在靠前的转换开头自己写入重置值。

实践中：如果数据集 B 必须消费数据集 A 的最终值，请在项目管理器树中把 A 放在 B 前面。

## 变化驱动转换（可选开启）

**变化驱动转换**（Change-Driven Transforms）是数据集转换（扩展功能）的一项项目设置。默认情况下，每个数据集的转换在每一帧都会运行。在大型表驱动项目中，帧解析器写入表变量，许多计算数据集各自读取一个变量，这意味着某一设备的帧会重新运行*每一个*数据集的转换——哪怕它的数据根本没有变。

该开关只为计算数据集开启更快模式，非计算数据集仍然每帧运行。开启后，只有当计算数据集读取的某个变量（或数据集）自上次运行以来发生变化时，它的转换才会运行；否则在该帧保留上一次的输出。Serial Studio 会自动检测对表变量和数据集的读取，因此你不需要修改脚本。两种模式下看板显示的数值完全相同。该选项唯一做的就是跳过没有变化的数值重算。

在项目管理器中开启方法：

1. 选中项目根节点。
2. 点击项目标题（Project Title）旁的**设置**（Settings）按钮（扳手图标）。
3. 在弹出窗口中，与时间范围（Time Range）、点数（Point Count）并排找到并切换**变化驱动转换**。

它**默认关闭**，按项目保存。对于因重计算而丢帧的大型表驱动看板，可以开启它，但请记住两点：

- 逐采样工作的滤波器（EMA、死区）将按输入的*真实新采样*步进一次，而不是按全局帧步进一次。
- Serial Studio 无法检测时钟读取。读取时钟（`Date.now()`、`os.time()`）的计算数据集只会在某个输入变化时重新运行，因此这类项目请保持该选项关闭，或者让这类数据集保持非计算状态。

## 帧元数据：第二个 `frameInfo` 参数

每个转换都可以声明第二个参数，用来接收该值所属帧的元数据。单参数转换（`function transform(value)`）照常工作，且不付出额外开销。引擎在编译时检查每个转换的参数个数；如果没有使用第二个参数，就完全不构建信息表或对象。

```lua
function transform(value, info)
  -- info.frameNumber : integer, monotonic counter per source (starts at 1)
  -- info.sourceId    : integer, the source the dataset belongs to
  -- info.timestampMs : integer, monotonic milliseconds (steady clock)
  return value
end
```

```javascript
function transform(value, info) {
  // info.frameNumber : number
  // info.sourceId    : number
  // info.timestampMs : number
  return value;
}
```

`info.timestampMs` 是一个取自操作系统稳定时钟的**单调**毫秒计数器。它在相邻帧之间递增，但它不是墙上时钟时间，也不等于 `Date.now()`。请把它用于计算差值（`info.timestampMs - lastTs`），而不是“现在几点”。

`info.frameNumber` 按数据源分别计数。断开连接或重新加载项目后从 1 重新计数。

### 示例：限制控制指令的下发频率

这个转换微调设备的设定值，但不管帧率多高，每秒最多下发十次：

```lua
local lastTs = 0
function transform(temperature, info)
  if info.timestampMs - lastTs >= 100 then
    lastTs = info.timestampMs
    local sp = tableGet("Control", "setpoint") or 25.0
    deviceWrite(string.format("SP=%.2f\n", sp))
  end
  return temperature
end
```

### 示例：每 50 帧请求一次状态推送

```javascript
function transform(value, info) {
  if (info.frameNumber % 50 === 0) deviceWrite("STATUS?\n");
  return value;
}
```

## 回写到设备：`deviceWrite()`

Lua 和 JavaScript 数据集转换（扩展功能）可以用 `deviceWrite(data, sourceId?)` 向已连接的设备回发字节。`deviceWrite` 面向**闭环控制**：读取传感器数值，计算出设定值或修正量，并一步之内推回设备。

这仅在 Lua 和 JavaScript 中可用。表达式转换不能调用 `deviceWrite`。

### deviceWrite 函数签名

```text
deviceWrite(data, sourceId?)
  data:     string (Lua) or string / array of bytes (JavaScript)
  sourceId: optional number; defaults to the source the transform's dataset belongs to
  returns:  { ok = true }                  on success
            { ok = false, error = "..." }  on failure
```

`deviceWrite` 是**同步且发后即忘**（fire-and-forget）的：它立即把字节推给驱动。它不会阻塞等待回复，也不会抛出异常。所有失败都会变成 `{ ok = false, error = "..." }` 返回。

要检查控制指令是否按预期发出，查看应用日志，其中调用记录格式为 `[deviceWrite] source=<id> bytes=<n> written=<n>`。每秒写入超过一次的 source 每秒记录一行，行尾带有 `(+N more)` 表示还合并了多少次调用。成功与失败之间的状态切换会立即记录。

### Lua 示例：PWM 控制器

```lua
local kp = 4.0
local setpoint = 25.0

function transform(sensor_temp)
  local error = setpoint - sensor_temp
  local pwm = math.max(0, math.min(255, kp * error + 128))
  deviceWrite(string.format("PWM=%d\n", math.floor(pwm + 0.5)))
  return sensor_temp
end
```

该转换原样返回原始温度，因此看板仍显示测量值，同时在每一帧把算出的 PWM 占空比回写到设备。

### JavaScript 示例：报警锁存

```javascript
var triggered = false;

function transform(value) {
  if (!triggered && value > 100) {
    var r = deviceWrite("ALARM=1\n");
    if (r.ok) triggered = true;
    else console.warn("alarm write failed:", r.error);
  }
  return value;
}
```

报警一旦锁存，`triggered` 变量就会阻止 `deviceWrite` 在后续帧中再次发出。

### 指定另一个数据源

要向另一个数据源写入，显式传入 `sourceId`。当遥测数据在一个数据源上到达，而设备的命令通道在另一个数据源上时，这很有用：

```lua
function transform(value)
  if value < 5 then
    deviceWrite("REQ_FULL_REPORT\n", 0)  -- ask source 0 for a full status frame
  end
  return value
end
```

### deviceWrite 失败情形

`deviceWrite` 从不抛出异常。可能的 `error` 取值：

- `"device not connected or write failed"`：目标数据源没有活动的驱动，或驱动的 `write()` 返回了 0 或负数。
- `"deviceWrite: data is empty"`：负载为 0 字节。
- `"deviceWrite: data must be a string"`（Lua）/ `"... string or byte array"`（JS）。
- `"deviceWrite: sourceId must be a number"`。

### 何时不要使用 deviceWrite

- 对于用户点击的按钮或滑块，请使用**输出控件**（Output Widget）。转换在每一帧都运行，而输出控件只在用户操作时运行。
- 计算数据集也可以调用 `deviceWrite`，但它和其他数据集一样按树顺序执行，并不排在最后；除非开启变化驱动转换（此时只在输入变化时运行），否则每帧都会触发。请把它放在所读取的数据集之后。
- 保持负载简短。`deviceWrite` 在转换内部运行，而运行超过 100 ms 的转换会被中止，对应数据集保留原始值。

## 触发动作：`actionFire()`

Lua 和 JavaScript 数据集转换（扩展功能）还可以触发项目中已经定义的任何**动作**（Action，见[动作](Actions.md)）。这样你就能复用现有动作及其预置负载、编码和定时器模式，而不必在 `deviceWrite` 中硬编码字节。

```text
actionFire(actionId)
  actionId: integer (the action's stable identifier)
  returns:  { ok = true } | { ok = false, error = "..." }
```

`actionId` 是动作的 `actionId` 字段：即项目文件存储、API 返回的那个固定不变的整数。**不是**它在动作列表中的位置。你可以用 `project.action.list`（MCP）查到它，或在项目管理器的动作（Actions）面板上读取。

```lua
local triggered = false
function transform(value, info)
  if not triggered and value > 100 then
    local r = actionFire(7)
    if r.ok then triggered = true end
  end
  return value
end
```

调用行为等同于用户按下该动作的按钮，包括运行动作的定时器（`AutoStart`、`RepeatNTimes` 等）。调用记录格式为 `[actionFire] id=N index=M ok`。

`actionFire` 在帧解析器和 Canvas 脚本中同样可用。

## 控制看板

转换还可以驱动一小组看板辅助函数：`clearPlots()`、`setPlotPoints(n)`、`setTerminalVisible(bool)`、`setNotificationLogVisible(bool)`、`setClockVisible(bool)`、`setStopwatchVisible(bool)` 和 `setActiveWorkspace(idOrName)`。它们在转换中的行为与在解析器中相同，返回同样的 `{ ok, error }` 结构。在转换中，你通常在一次状态跃迁时只调用其中一个一次：

```lua
function transform(value)
  if value >= 9999 then    -- device reboot sentinel
    clearPlots()
    return 0
  end
  return value
end
```

参数类型和更多示例（GPS 定位重置、按模式切换工作区、专注模式）见帧解析器脚本参考中的[控制看板](Frame-Parser.md)。

## 内置模板

转换编辑器为 Lua 和 JavaScript 提供 34 个即用模板。从模板下拉列表中选取一个后，它会加载进编辑器，你可以在此基础上调参。

### 标定与换算

| 模板                | 说明 |
|-------------------------|-------------|
| 线性标定（Linear Calibration） | `y = slope × value + offset`。传感器标定。 |
| 多项式（二阶，Polynomial (2nd order)） | `y = a×x² + b×x + c`。非线性响应曲线。 |
| 区间映射（Map Range） | 从 `[inMin, inMax]` 重缩放到 `[outMin, outMax]`。 |
| ADC 转电压（ADC to Voltage） | `value * v_ref / resolution`，其中 `v_ref = 3.3`、`resolution = 1024`，两者都是代码中的常量。请按你的 ADC 修改；10 位满量程对应 1023 个计数。 |
| 从变量表标定（Calibration from a Variables table） | 从表变量读取斜率/偏移并应用。 |

### 平滑滤波

这些模板的平滑参数按每个采样步进设置。如果你想要一个以赫兹或秒为单位整定、跟随设备采样率且无需写代码的滤波器，见[数据集滤波器](Dataset-Filters.md)。

| 模板                         | 说明 |
|----------------------------------|-------------|
| 滑动平均（Moving Average） | 通过循环缓冲区对最近 N 个采样求平均。 |
| 指数移动平均（Exponential Moving Average, EMA） | 加权平均，可调响应速度（alpha）。 |
| 低通滤波器（Low-Pass Filter） | 一阶 IIR，通过 alpha 调整截止特性。 |
| 高通滤波器（High-Pass Filter） | 一阶 IIR。去除直流漂移和慢速偏移。 |
| 中值滤波器（Median Filter） | 滚动窗口中值。对异常尖峰稳健。 |
| 卡尔曼滤波器（一维，Kalman Filter (1D)） | 标量卡尔曼滤波，可调过程噪声 Q 和测量噪声 R。 |

### 统计

| 模板              | 说明 |
|-----------------------|-------------|
| 滚动均方根（Rolling RMS） | 最近 N 个采样的均方根。适用于交流信号、振动、音频。 |
| 运行最小值（Running Minimum） | 转换启动以来观测到的最小值。 |
| 运行最大值（Running Maximum） | 转换启动以来观测到的最大值。 |
| 累加器（Running Accumulator） | 离散积分（累加求和）。 |
| 变化率（Rate of Change） | 离散导数（`value - previous`）。 |

### 信号整形

| 模板             | 说明 |
|----------------------|-------------|
| 限幅（Clamp） | 将输出限制在 `[min, max]` 内。 |
| 死区（Dead Zone） | 抑制零点附近的小数值。 |
| 压摆率限制器（Slew-Rate Limiter） | 限制相邻采样之间数值的最大变化量。 |
| 自动归零 / 去皮（Auto-Zero / Tare） | 对前 N 个采样求平均，之后从每个数值中减去该偏置。 |
| 施密特触发器（Schmitt Trigger） | 带迟滞的比较器。以独立的上升和下降阈值输出 0/1。 |

### 角度运算

| 模板                  | 说明 |
|---------------------------|-------------|
| 角度解缠绕（Unwrap Angle） | 消除 ±360° 跳变，使输出跨边界连续。 |
| 角速率积分为角度（Integrate Rate to Angle） | 在固定采样率下把角速率（deg/s）积分为绝对角度。 |
| 弧度转角度（Radians to Degrees） | deg = rad × 180/π。 |
| 角度转弧度（Degrees to Radians） | rad = deg × π/180。 |

### 单位换算

| 模板                  | 说明 |
|---------------------------|-------------|
| 摄氏转华氏（Celsius to Fahrenheit） | °F = °C × 9/5 + 32。 |
| 华氏转摄氏（Fahrenheit to Celsius） | °C = (°F - 32) × 5/9。 |
| 开尔文转摄氏（Kelvin to Celsius） | °C = K - 273.15。 |
| 对数（dB，Logarithmic） | 把线性幅度转换为分贝。 |

### 逻辑与位运算

| 模板             | 说明 |
|----------------------|-------------|
| 位提取（Bit Extract） | 从打包的状态字中返回单个位（0 或 1）。 |
| 绝对值（Absolute Value） | 无符号幅值。 |
| 符号取反（Invert Sign） | 将数值取负。 |
| 四舍五入到 N 位小数（Round to N Decimals） | 精度控制。 |

### 传感器

| 模板                    | 说明 |
|-----------------------------|-------------|
| Steinhart-Hart 热敏电阻 | NTC 电阻值转温度（°C）。 |

## 规则与限制

1. 函数名必须叫 `transform`（区分大小写）。
2. 它接受一个必需参数（`value`），外加一个可选的第二个参数（`info`）携带帧元数据（`frameNumber`、`sourceId`、`timestampMs`）。
3. 它必须返回数字，或对文本数据集返回字符串（返回的字符串会作为数据集值保留）。
4. 每个数据集自选转换语言（Lua、JavaScript 或 Expression）；同一数据源上的数据集可以混用不同语言。只有未选择语言时，数据源的帧解析器语言才作为默认值。规则 1 到 3 描述的是 `transform()` 函数，适用于 Lua 和 JavaScript；表达式数据集没有函数，直接发布其单一表达式的计算值。
5. 引擎在沙箱中运行：无文件读写、无网络、无操作系统命令。
6. 转换在每一帧到达时运行，因此请保持快速，避免无界循环或重计算。每次调用的看门狗会在 100 ms 后终止转换（Lua：调用前设定截止时间；JavaScript：每帧布防一次中断）；超时的转换会记录一条警告并回退到原始值。表达式转换则限制为最多 512 个节点（见上文“表达式限制”）。

## 另请参阅

- [SDK 参考](SerialStudio-SDK.md)：转换可调用的完整辅助函数集合（`tableGet`/`tableSet`、`deviceWrite`、`actionFire`、通知、协议编码器）。
- [帧解析器脚本](Frame-Parser.md)：为转换提供输入值的 `parse(frame)` 函数。
- [数据集滤波器](Dataset-Filters.md)：在转换之后对数值运行的内置滤波器。
- [变量](Variables.md)：对每个转换都可用的共享常量和计算变量。
- [数据流](Data-Flow.md)：数据如何从设备流经解析、转换进入看板。
- [项目管理器](Project-Editor.md)：配置数据集、转换和变量的位置。
- [控件参考](Widget-Reference.md)：显示转换后数值的看板控件。
