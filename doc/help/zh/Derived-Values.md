# 派生数值

你的传感器以百分之一摄氏度为单位发送数据，例如用 `2531` 表示 25.31 C，而你想在仪表盘上显示开尔文温度。一个数据集是设备输出中的一个通道，比如 `Serial.println` 打印的一行中的一个逗号分隔值。在项目编辑器中选中该数据集，打开它的转换编辑器，在语言下拉框中选择**表达式（Expression）**，然后输入：

```text
v * 0.01 + 273.15
```

`v` 就是该数据集的数值。如果一行表达式不够用，请从下表选择下一种机制。

| 机制 | 适用场景 | 运行时机 | 可用性 |
|------|---------|----------|--------|
| 值转换 | 校准、换算或过滤单个数据集自身的数值 | 每帧一次，按数据集执行 | 扩展功能 |
| 计算数据集 | 由其他数据集构建的新通道，例如平均值或比值 | 每帧一次 | 扩展功能 |
| 变量 | 在数据集之间共享的常量和状态：校准表、积分器、标志位 | 由转换和脚本读写 | 扩展功能 |
| 控制循环 | 在帧周期之外驱动设备并随时间响应数据 | 在独立线程上运行，由 `delay()` 控制节奏；使用 JavaScript | 基础功能；从中读写变量属于扩展功能 |
| `dashboardTick()` | 脚本自己生成、没有设备帧但必须被记录的数值 | 由控制循环或 JavaScript 宏调用时 | 基础功能；其读取的变量属于扩展功能 |

来自单个数据集的数值适合用转换；来自多个数据集的数值适合用计算数据集。当数值必须在帧与帧之间保留或共享时，使用变量。控制循环则用于依赖时间的数值，或必须先询问才会发数据的设备。

包含转换或变量表的项目，相关扩展能力正按 SerialAgent 的开源路线图逐步实现。

## 值转换

值转换为扩展功能（SerialAgent 按开源路线图逐步实现）。在项目编辑器中选中一个数据集，使用转换编辑器的语言下拉框：**Lua**、**JavaScript** 或**表达式**。转换在解析之后、显示和导出之前改写该数据集的数值。表达式是一行不带脚本引擎的算术式，`v` 代表数据集数值，如本页顶部的例子所示。

Lua 或 JavaScript 转换则定义 `transform(value)` 函数，并且可以在帧与帧之间保留状态：

```lua
local avg = nil
function transform(value)
  avg = (avg == nil) and value or (0.9 * avg + 0.1 * value)
  return avg
end
```

参见[数据集数值转换](Dataset-Transforms.md)。

## 计算数据集

计算数据集属于扩展功能：它没有帧索引（其数值在解析帧中的位置），其值完全由转换函数产生，通常取自其他数据集的转换后最终值。Serial Studio 会自动把数据集标记为计算数据集，你也可以在项目编辑器中勾选“计算”复选框。最终值是数据集经过自身转换后保存的值。`datasetGetFinal()` 接受项目编辑器中数据集旁边显示的整数唯一 ID，或它的**脚本别名**；把下面的 10 和 11 替换成你两个通道的对应值，也可以传入别名字符串，如 `datasetGetFinal("temp1")`：

```lua
function transform(value)
  return (datasetGetFinal(10) + datasetGetFinal(11)) / 2
end
```

一个从不读取 `value` 的 Lua 或 JavaScript 转换会在项目加载时使其数据集成为计算数据集，同时帧索引字段变灰。在计算数据集内，`value` 始终为 `0`。转换按项目树的顺序运行，因此请把计算数据集放在它所读取的数据集之后。参见[计算数据集](Dataset-Transforms.md)。

## 变量

变量属于扩展功能。变量表保存跨帧保留的命名数值，例如累计总量或校准常数，并由解析器、转换和脚本共享。**只读**（常量）变量在项目编辑器中设定，在会话期间固定不变；**读写**（计算）变量用 `tableSet()` 写入，并保留上一次的值。计算变量保存的是一个数值；而计算数据集是显示在仪表盘上的一个通道。

先定义变量表。本例需要一个名为 `energy` 的表，其中包含一个名为 `total` 的读写变量，因为对不存在的变量调用 `tableSet()` 会被忽略：

```lua
function transform(value)
  local total = (tableGet("energy", "total") or 0) + value * 0.1
  tableSet("energy", "total", total)
  return total
end
```

变量适合存放随部署环境变化的校准常数，以及被多个数据集读取的状态。参见[变量](Variables.md)。

## 控制循环

控制循环是基础功能：每个项目有一个 `setup()` / `loop()` JavaScript 脚本，位于项目编辑器树的**项目脚本**下。`setup()` 运行一次，`loop()` 循环运行直到你断开连接。它与帧处理管线并行运行，因此适合处理不绑定于单个帧的工作：让静默设备开始发送数据的握手、轮询、看门狗，以及依赖时间的数值。下面的示例只写一个变量，不与设备交互；要向设备发送命令，请参见[控制循环](Control-Loop.md)。

```javascript
function loop() {
  tableSet("sim", "temp", 20 + 5 * Math.sin(Date.now() / 5000));
  refreshDashboard();
  delay(100);
}
```

转换只在帧到达时重新运行。`refreshDashboard()` 用最近接收到的数值重新运行转换并仅重绘仪表盘。这意味着在设备至少发送一帧之前它什么也不做，而且不会有任何数据进入 CSV、MDF4、Historian 或 MQTT。如果设备从未发送过帧，请使用 `dashboardTick()`。`delay(100)` 等待 100 ms。`refreshDashboard()` 和 `dashboardTick()` 没有对应的 Lua 版本。参见[控制循环](Control-Loop.md)。

## dashboardTick()

当数值由脚本产生时——例如设备不发送有效数据，而模拟脚本持续写入变量——请在控制循环中调用 `dashboardTick()`，而不是 `refreshDashboard()`：

```javascript
function loop() {
  tableSet("sim", "temp", 20 + 5 * Math.sin(Date.now() / 5000));
  dashboardTick();
  delay(100);
}
```

它会重新运行转换，把结果发布到仪表盘，并将该帧发送到所有已启用的导出目标（CSV、MDF4、Historian、MQTT、InfluxDB、API 流），因此脚本的数值会像设备数据一样被记录下来。未开启的导出目标不会记录任何内容。`dashboardTick()` 仅支持 JavaScript，可在控制循环和 JavaScript 宏中使用。它只在至少包含一个分组的项目文件会话中发布；在快速绘图或仅控制台模式下，或自上次触发以来没有任何数据集数值变化时，它会返回 `published: false` 且不记录任何内容。

在这种配置下，请让帧解析器（项目编辑器中的帧解析器脚本）返回空列表 `[]` 或 `{}`，否则设备的帧和脚本触发的帧都会被导出。参见[读取数据：观察、决策、执行](Control-Loop.md)和[帧解析器参考](Frame-Parser.md)。

## 另请参阅

- [核心概念](Concepts.md)：这些机制在从设备到仪表盘的链路中所处的位置。
- [帧解析器参考](Frame-Parser.md)：当正确的做法是改变解析器返回的内容时。
