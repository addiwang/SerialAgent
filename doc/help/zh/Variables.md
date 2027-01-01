# 变量（扩展功能）

你的 Arduino 打印一个原始 ADC 码值，三个数据集都需要同一个“每码值对应多少伏”的斜率，而你不想把这个数字复制粘贴到三个脚本里。变量（Project Editor > Variables，项目编辑器中的变量功能）属于扩展功能，SerialAgent 按开源路线图逐步实现。它把这个数值保存在一张随项目一起存储的表格里，只存一份。每个变量有一个名称和一个默认值，存储一个数字或一个字符串：

| 表格 `calibration` | 权限 | 默认值 |
|--------------------|------|--------|
| `slope`            | 只读（Read-Only） | `0.01` |

**转换（transform）** 是你附着在数据集上的一小段 Lua 或 JavaScript 函数（在项目编辑器中配置）。它接收解析后的数值，并返回要显示的数值（见[数据集数值转换](Dataset-Transforms.md)）。下面这个转换会把每个数值乘以斜率：

```lua
function transform(value)
  return value * tableGet("calibration", "slope")
end
```

你在项目编辑器中创建表格和变量（步骤见下文“在项目编辑器中定义表格”），然后把这段函数粘贴到某个数据集的转换中。变量是各个转换之间共享数据的载体。有些变量是项目级常量（标定系数、阈值）；另一些是在转换之间流动的数值，可以在同一帧内或跨帧传递（滑动滤波、积分器、锁存状态）。

**可用性。** 变量表功能（包括创建、复制或导入表格，添加变量，以及连接使用定义了表格的项目）属于扩展功能，SerialAgent 按开源路线图逐步实现。表格的删除属于基础项目编辑操作。

## 在项目编辑器中定义表格

变量（扩展功能），路径：项目编辑器 > Variables。通过 **Add Variables Table（添加变量表）** 和 **Add Variable（添加变量）** 创建（可用性见上文）。

1. 在项目编辑器中打开项目。
2. 选中树中的 **Variables（变量）** 节点。
3. 点击 **Add Variables Table** 并为表格命名，例如 `calibration` 或 `runtime`。
4. 选中该表格并点击 **Add Variable**。输入名称；新变量的权限默认为 Read/Write（读写），默认值是 `0`。随后设置：

| 字段 | 可填内容 | 作用 |
|------|----------|------|
| **Variable Name（变量名）** | 文本；重名时自动加 `_2` 后缀 | 转换中传给 `tableGet()` 和 `tableSet()` 的名称。 |
| **Permissions（权限）** | Read-Only（只读）、Read/Write（读写） | Read-Only 是常量；Read/Write 是计算变量（见下文“变量类型”）。 |
| **Default Value（默认值）** | 一个数字或字符串 | 项目加载时的取值。常量在整个会话期间保持该值；计算变量从这里起步，随后保持转换函数写入的值。 |

表格随项目文件一起保存，因此任何打开该项目的人都能得到相同的表格和默认值。

表格工具栏上还有几个按钮。**Insert Constant（插入常量）** 会把物理常数（光速、标准重力加速度、气体常数）添加为只读变量。**Import（导入）** 和 **Export（导出）** 用于在 CSV 与表格之间双向转换。CSV 文件首行必须是表头 `name,permissions,value`，Permissions 列接受 `read-only` 或 `read-write`（也接受 `read/write`、`rw`、`computed`）。Import（导入）属于扩展功能。

你也可以通过脚本执行相同的编辑。`project.dataTable.*` 系列命令可以增、删、重命名表格和变量，也能在转换函数之外读取或写入变量的实时运行值。参见 [API 参考](API-Reference.md)。

### 命名规则

- 表格名和变量名区分大小写，格式自由。
- 连续空白字符会合并为一个空格，因此如果你输入的名字带两个空格，它将与脚本里的字符串不匹配。建议使用无空格的简短 ASCII 名称，让脚本更易读。
- 重名的表格名会加上数字后缀（如 `Calibration 2`）。重名的变量名会加上 `_2`。
- 新表格名称中的任何 `/` 都会被删除，因为完整路径中用 `/` 连接文件夹与表格。
- 不要把表格命名为 `__datasets__`，那是系统保留表格的名称。

## 变量类型

变量分为两类，通过 **Permissions** 字段选择。本文档分别称之为 **常量**（Read-Only，只读）和 **计算变量**（Read/Write，读写）。编辑器界面只显示 Read-Only 和 Read/Write 字样。计算变量与[计算数据集](Dataset-Transforms.md)没有任何关系。

常量在项目加载时写入，并在整个会话期间固定不变。适合存放配置参数：传感器斜率、偏移量、阈值、满量程范围。`tableSet()` 无法修改常量。

计算变量就像普通内存一样工作。转换函数一旦写入一个值，该值会一直保持到下一次写入。这与嵌入式系统中的状态存活方式一致：滤波器状态、积分器、边沿计数器、锁存标志位。如果你希望每一帧都从一个已知数值开始，可以在靠前的某个转换开头用 `tableSet()` 主动写入初值。

## 转换 API

有四个函数用于读写变量。函数名称和语义在 Lua 和 JavaScript 中相同，只是不存在的值在 Lua 中返回 `nil`，在 JavaScript 中返回 `undefined`。如果转换每次都要访问同一批变量，`tableGetH` 和 `tableSetH` 可以把名称一次性解析为句柄（handle）；参见[使用句柄实现高速表格访问](SerialStudio-SDK.md)。

| 函数 | 参数 | 返回值 |
|------|------|--------|
| `tableGet(table, variable)` | 表格名、变量名 | 变量值；变量不存在时返回 nil/undefined |
| `tableSet(table, variable, value)` | 表格名、变量名、数字或字符串 | 无返回值；若变量是常量或不存在则忽略 |
| `datasetGetRaw(uniqueId \| alias)` | 整数 uniqueId 或别名字符串 | 数据集原始值；数据集未知时返回 nil/undefined |
| `datasetGetFinal(uniqueId \| alias)` | 整数 uniqueId 或别名字符串 | 数据集最终值；数据集未知时返回 nil/undefined |

`uniqueId` 是项目编辑器树中每个数据集旁边显示的整数；见[数据集标识模型](Identity-Model.md)。

- 如果表格放在某个文件夹下，请使用完整路径访问：`tableGet("sensors/calibration", "slope")`。
- 传给 `datasetGetRaw` 和 `datasetGetFinal` 的字符串参数一律视为别名，即使它看起来像数字，所以 `datasetGetFinal("10")` 查找的是名为 `10` 的别名。
- 未知的 ID、别名或变量会返回 nil，并在日志中记录一次警告。

下面示例中，一个转换发布数值，另一个转换消费它：

```lua
-- Earlier dataset writes a shared value
function transform(value)
  tableSet("runtime", "pack_current", value)
  return value
end
```

```lua
-- Later dataset reads it
function transform(value)
  local i = tableGet("runtime", "pack_current")
  return value * i
end
```

包含 JavaScript 对应写法在内的分语言参考见[数据集数值转换](Dataset-Transforms.md)。

## 处理顺序与可见性

一个数据集能看到项目编辑器树中排在它上方的数据集的“最终值”——先按分组先后顺序排列，再按同一分组内数据集的先后顺序排列。对于排在它下方的数据集，它读到的是上一帧留下的结果。因此如果数据集 B 依赖数据集 A，请把 A 排在 B 前面。

每个数据集按一遍顺序处理完毕后，下一个数据集才开始处理：先将其原始值写入系统表格，再运行其转换函数，最后写入最终值。这就是为什么 `datasetGetRaw(uid)` 只对当前正在处理的数据集以及排在它上方的数据集返回当前帧的值。当靠前的转换写入一个计算变量后，同帧靠后的转换以及后续所有帧中的转换都会看到它，直到下一次写入。

## 系统表格

SerialAgent 会根据你的项目自动构建一张名为 `__datasets__` 的表格，你不需要手动定义它。在项目编辑器中，它显示为 Variables 下只读的 **Dataset Values（数据集数值）** 节点，列出每个数据集的唯一 ID 及其 `datasetGetFinal()` 访问代码。该表格把每个数据集映射为两个变量：

| 变量 | 内容 |
|------|------|
| `raw:<uniqueId>` | 来自帧解析器的原始值，尚未运行该数据集的转换 |
| `final:<uniqueId>` | 运行该数据集的转换之后的最终值 |

带有 **Script Alias（脚本别名）** 的数据集还会额外暴露为 `raw:<alias>` 和 `final:<alias>`。在转换函数之外，可以用 `tableGet("__datasets__", "final:ATAM1-CH1")` 读取；在转换内部则用 `datasetGetFinal("ATAM1-CH1")`，返回值相同。

## 常见用例

### 传感器标定常量

假设几个数据集共用同一套标定参数。如果没有常量，每次固件修订、实验室重新标定或现场更换传感器，都意味着要手工逐个修改转换脚本。如果把标定参数存成常量，重新标定就只需在项目编辑器里改一处。部署环境相关的单位换算系数（如 `m_to_ft` 或 `counts_per_rev`）也可以用同样方式处理。这套写法也是随应用附带的标定转换模板：打开转换编辑器的模板选择器即可找到。

表格 `calibration`：

| 变量 | 权限 | 默认值 | 用途 |
|------|------|--------|------|
| `slope` | 只读 | `0.01` | 每 ADC 码值对应的电压（V） |
| `offset` | 只读 | `0.0` | 零点偏移（伏特） |

```lua
function transform(value)
  local slope  = tableGet("calibration", "slope")
  local offset = tableGet("calibration", "offset")
  return slope * value + offset
end
```

### 阈值与报警限值

把预警和危险限值存成常量，让一个转换返回状态码（0 正常，1 预警，2 危险），供绘图或显示使用。如果你想要的是按等级变色的控件，参见[报警色带](Widget-Reference.md)。

表格 `limits`：

| 变量 | 权限 | 默认值 |
|------|------|--------|
| `warn_lo` | 只读 | `10` |
| `warn_hi` | 只读 | `80` |
| `crit_lo` | 只读 | `0` |
| `crit_hi` | 只读 | `95` |

```lua
function transform(value)
  local wl = tableGet("limits", "warn_lo")
  local wh = tableGet("limits", "warn_hi")
  local cl = tableGet("limits", "crit_lo")
  local ch = tableGet("limits", "crit_hi")
  if value <= cl or value >= ch then return 2  -- critical
  elseif value <= wl or value >= wh then return 1  -- warning
  else return 0 end  -- ok
end
```

配合一个[计算数据集](Dataset-Transforms.md)使用，状态码就会拥有独立的通道，而不占用帧索引。

### 由其他数据集推导物理量

要根据电压和电流计算功率，可以创建一个计算数据集，在其转换中用 `datasetGetFinal()` 同时读取两个通道。两个源数据集都必须在项目编辑器树中排在它上方（见上文“处理顺序与可见性”）。这里电压的唯一 ID 为 10，电流的唯一 ID 为 11：

```lua
function transform(value)
  local v = datasetGetFinal(10)
  local i = datasetGetFinal(11)
  if v == nil or i == nil then return 0 end
  return v * i
end
```

如果源数据集设置了别名，转换就可以按名称读取：`datasetGetFinal("voltage")` 和 `datasetGetFinal("current")`。在大型项目中，名称的可读性更好。同样结构的转换还能计算 IMU 加速度幅值、三相电流有效值（RMS），或者转矩乘以角速度得到的功率。

### 跨数据集草稿板

有时两个转换都需要同一个计算开销较大的结果（例如 FFT 峰值、滤波值或 CRC）。可以在靠前的数据集里算一次，发布到计算变量中，再由靠后的数据集读取。写入方数据集必须排在所有读取方数据集上方。由于数值会持续保留，读取方看到的是靠前的转换最后一次写入的结果——可能是当前帧刚写入的，也可能是上一帧留下来的。

“数据有效”标志位也是同样的用法。一个转换在范围检查后把 `probe_ok` 设为 0 或 1，其他转换据此分支判断，这样一个越界的通道就能让多个派生通道获知状态。请把 `probe_ok` 的默认值声明为 `1`，否则在探头转换第一次运行之前，所有读取方都会读到“无效数据”。

表格 `runtime`：

| 变量 | 权限 | 默认值 |
|------|------|--------|
| `filtered_v` | 读写 | `0` |

在第一次写入之前，变量读到的永远是默认值，绝不会是 nil。这意味着不能用 nil 判断来决定何时给它赋初值。请在 `info.frameNumber == 1` 时赋初值。`info.frameNumber` 按数据源分别计数帧数，因此在多源项目中，共享变量只应从一个数据源赋初值。

```lua
-- Earlier dataset: compute and publish
function transform(value, info)
  local f = tableGet("runtime", "filtered_v")
  if info.frameNumber == 1 then f = value end
  local smoothed = 0.9 * f + 0.1 * value
  tableSet("runtime", "filtered_v", smoothed)
  return smoothed
end
```

```lua
-- Later dataset: consume without recomputing
function transform(value)
  return value - tableGet("runtime", "filtered_v")
end
```

### 可调滤波器与跨帧状态

把调节旋钮（截止频率、alpha、窗口大小）放在常量中，把滤波器的运行状态放在计算变量中。这样配置与状态分离，你可以在不改动代码的情况下重新调整滤波参数。由于计算变量在帧与帧之间保留数值，同样的分工也适用于积分器、微分器、边沿计数器、峰值检测器和锁存报警器。

下面是一个指数滑动平均（EMA）示例，在表格 `filters` 中设置 `ema_alpha` 为只读（默认 `0.1`），`ema_state` 为读写：

```lua
function transform(value, info)
  local alpha = tableGet("filters", "ema_alpha")
  local ema   = tableGet("filters", "ema_state")
  if info.frameNumber == 1 then ema = value end
  ema = alpha * value + (1 - alpha) * ema
  tableSet("filters", "ema_state", ema)
  return ema
end
```

下一个例子计算唯一 ID 为 2 的数据集（温度）的离散时间导数 `dT/dt`。它用到 `info.timestampMs` 和 `info.frameNumber`（断开后重新连接时，后者会从 1 重新计数；见[数据集数值转换](Dataset-Transforms.md)）。表格 `runtime` 中存放 `last_temp` 和 `last_t_ms`，二者均为读写权限，默认值 `0`：

```lua
function transform(_, info)
  local T = datasetGetFinal(2)
  if T == nil then return 0 end

  local prevT  = tableGet("runtime", "last_temp")
  local prevTs = tableGet("runtime", "last_t_ms")

  tableSet("runtime", "last_temp", T)
  tableSet("runtime", "last_t_ms", info.timestampMs)

  if info.frameNumber == 1 then return 0 end
  local dt = info.timestampMs - prevTs
  if dt <= 0 then return 0 end
  return (T - prevT) / (dt / 1000)
end
```

## 规则与限制

1. 对常量调用 `tableSet()` 会被忽略，同时 SerialAgent 会向应用日志写入一条 `[DataTableStore]` 警告。常量在项目加载时即被冻结。
2. 一个变量只保存一个数字或一个字符串，例如设备序列号。如果需要向量，请使用多个变量或多个数据集。
3. 变量表不是设置对话框。如果你要的是一个边看数据边调节的旋钮，请使用输出控件（Output widget）。
4. 表格在一个项目内的所有数据源之间共享。每个数据源各自处理自己的帧。如果一个转换读取了另一个数据源写入的数值，它拿到的是最近一次写入的结果，不同数据源之间没有先后顺序保证。
5. 变量在改名之前称为 Data Tables（数据表）。因此你仍会在 API 命名空间 `project.dataTable.*` 中见到旧名称，项目文件也仍将它们存储在 `registers` 键下。

## 另请参阅

- [数据集数值转换](Dataset-Transforms.md)：如何编写 `transform(value)` 函数并调用表格 API。
- [项目编辑器](Project-Editor.md)：定义表格的位置。
- [数据流](Data-Flow.md)：转换和表格在整体流水线中的位置。
- [帧解析器脚本编写](Frame-Parser.md)：`parse(frame)` 产生供转换消费的原始数值。
- [API 参考](API-Reference.md)：`project.dataTable.*` 系列命令。
