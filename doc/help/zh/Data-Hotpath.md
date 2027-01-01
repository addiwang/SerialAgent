# 数据采集流水线

你的开发板打印 `23.5,41` 和一个换行符。片刻之后，绘图上的一个数字动了。在两者之间，SerialAgent 把传入的字节流切分成帧，运行你的解析器和转换，并把数值交给看板以及任何已开启的导出功能。完成这条链路的采集流水线每收到一帧运行一次，其设计目标是跟上超过 256 kHz 的帧速率。[Benchmark（基准测试）](Benchmark.md)（关于 > Benchmark）会在你的机器上实测这个数值。

解析这一行数据的解析器只有两行：

```javascript
function parse(frame) {
  return frame.split(",");
}
```

大多数项目不需要阅读本页。如果你在 **Device Setup（设备设置）** 面板中使用 **Quick Plot (Auto-Detected Format)（快速绘图，自动检测格式）**，完全不用写解析器：内置的行分词器会按逗号、空格或制表符拆分。见[运行模式](Operation-Modes.md)。

块（chunk）是一次从设备读取返回的字节，里面可能有半帧，也可能有许多帧。帧（frame）是一条完整的消息。驱动与传输层（UART、TCP/UDP、BLE 等）对话，而数据汇（sink）是看板之外任何消费帧的导出器或服务器。

## 系统概览

采集流水线由帧读取器（frame reader）和帧构建器（frame builder）组成。下图展示了它们的输入来源和输出去向：

```mermaid
flowchart LR
    DEV["Device"] -->|bytes| DRV["Driver"]
    DRV -->|raw bytes| CON["Console"]
    DRV -->|chunks| FR["Frame reader"]
    FR -->|frames| FB["Frame builder<br/>parser and transforms"]
    PRJ["Project file"] -->|delimiters| FR
    PRJ -->|parser, datasets| FB
    FB -->|data blocks| DASH["Dashboard"]
    FB -->|data blocks| OUT["Exports and servers"]
```

- 在任何运行模式下，控制台都会在解析前拿到一份原始字节副本。在 **Console Only (No Parsing)（仅控制台，不解析）** 模式下，链路到此为止。
- 在 **Parse via Project File（通过项目文件解析）** 模式下，项目文件告诉帧读取器帧在哪里结束，并告诉帧构建器如何解析它。**Quick Plot (Auto-Detected Format)** 不使用项目文件：一帧就是一行，由内置分词器拆分。
- 帧构建器的数据块发送到看板，并在导出或服务器开启时发送到下文“阶段 5：扇出”列出的导出器和服务器。

## 故障排查

| 症状 | 处理方法 |
|---|---|
| 日志中出现 `[FrameReader] Frame queue full -- frame dropped (total N)` | 下游某个阶段太慢。`N` 是累计丢弃帧数。运行“关于 > Benchmark”查看哪个阶段最慢（[Benchmark](Benchmark.md)）。解析器或转换（每个数据集的小脚本，见[数据集值转换](Dataset-Transforms.md)）中繁重的字符串操作或大循环通常是原因。 |
| 绘图、CSV 或 Historian 中多帧共享同一时间戳 | 它们在同一块中到达，因此共享该块的到达时间。顺序得以保留，但它们之间的间隔未被测量。只有知道自己节奏的驱动（如音频驱动）才会拉开帧间距。见下文“时间戳归属”。 |
| 解析器似乎跳过了帧 | 在 **Device Setup** 的 **Operation Mode（运行模式）** 下，**Console Only (No Parsing)** 按设计跳过解析器。请选择 **Parse via Project File** 或 **Quick Plot (Auto-Detected Format)**，然后在项目编辑器中检查分隔符。在多数据源项目中，每个数据源有自己的解析引擎；一个数据源的出错不影响其他数据源。 |
| 转换修改未生效 | 转换在项目应用到流水线时重新编译：项目加载时、项目编辑后，以及 Lua 模式或转换库更改时。如果修改仍无效果，请重新加载项目。 |
| CPU 占用高但看板流畅 | 瓶颈在看板上游。运行“关于 > Benchmark”找出慢的阶段。UI 刷新率上限不会降低解析负载。 |

## 各阶段

```mermaid
flowchart TD
    A["Driver<br/>(driver thread or GUI thread)"] -->|one chunk per read| B["Frame reader<br/>finds frame boundaries"]
    B --> Q["Frame queue<br/>65536 slots"]
    Q --> E["Frame builder<br/>decode, parse, transforms"]
    E --> S["Data block<br/>flushed on display tick or sample cap"]
    S --> F["Dashboard (GUI thread)"]
    S -->|if any sink is active| G["Exports and servers"]
```

从帧读取器到数据块的一切都在同一条流水线线程上运行。只有两处跨线程交接：来自驱动的块（每次读取一次，而不是每帧一次），以及发往看板的显示节拍。见[线程与时序保证](Threading-and-Timing.md)。

### 阶段 1：驱动

每个驱动封装一种传输层。它发布的块携带字节及其到达时间；当驱动知道帧间距和帧数量时，还会一并携带它们。

### 阶段 2：帧读取器

`IO::FrameReader` 在流水线线程上运行。它扫描帧边界（起始分隔符、结束分隔符、两者兼有或没有分隔符），并一次取出一帧。

- 单分隔符模式使用快速的单模式搜索。
- 多分隔符模式对最多八个模式做单遍扫描，完全不触碰堆内存。
- 可选的校验和验证在提取之后立即运行。算法有 `XOR-8`、`MOD-256`、`CRC-8`、`CRC-16`、`CRC-16-MODBUS`、`CRC-16-CCITT`、`Fletcher-16`、`CRC-32` 和 `Adler-32`。见[项目编辑器](Project-Editor.md)。

每个完成的帧都会进入一个 65536 槽位的无锁队列。队列满时帧会被丢弃，日志记录 `[FrameReader] Frame queue full -- frame dropped (total N)`，其中 `N` 是累计丢弃计数。队列满意味着下游某个阶段跟不上。更改分隔符、解码器或校验和会创建新的读取器。

### 阶段 3：流水线路由

`IO::PipelineHost::routeFrames` 在流水线线程上排空读取器的队列，把每一帧交给帧构建器；对于多数据源项目，则交给该数据源对应的构建器。

### 阶段 4：帧构建器、解析器与转换

`FrameBuilder` 使用项目的解析规则把原始字节变成填充好的 `Frame`。这个 `Frame` 是每个数据源复用的暂存缓冲区；一旦填充完毕，`FrameBuilder` 就把它的值复制到当前的 `DataBlock`（见下文“阶段 5：扇出”）。它依次执行三件事：

1. 选定的**解码器**（Plain Text (UTF8)、Hexadecimal、Base64 或 Binary (Direct)）把原始字节转换为 `parse()` 期望的形式。
2. **帧解析器**（Lua 或 JavaScript 中的 `parse(frame)`）返回一个值数组。见[帧解析器脚本](Frame-Parser.md)。
3. 逐数据集的**转换**（`transform(value)`）按分组顺序、再按数据集顺序运行。见[数据集值转换](Dataset-Transforms.md)。

转换的行为：

- 读取任意数据集的原始值、顺序上更早的数据集的最终值，以及[变量](Variables.md)中的共享变量。排在后面的数据集的最终值是上一帧的值。
- 可以为标签式数据集返回字符串。
- 遇到 `NaN`、`Infinity` 或错误时静默回退到原始值。

在快速绘图模式下，步骤 1 和 2 被内置行分词器取代，它每次连接检测一次分隔符和字段名。在 **Console Only (No Parsing)** 模式下，此阶段不做任何事：字节直接送到终端。

当一个块包含多帧时，会按“时间戳归属”一节所述的方式打时间戳。

你的代码只在两处运行：解析器和转换。抛出的错误或非标量（非有限）返回值会回退到原始值（转换）或空帧（解析器），数据流继续向前。如果 JavaScript 转换对一帧运行时间过长，看门狗会终止它并使用原始值。

解析器每帧运行一次，转换对定义了转换的每个数据集每帧运行一次，所以在 10 kHz 下 50 个数据集都在转换里做繁重工作会很快累积起来。不声明 `info` 参数的转换（`function transform(value)`）不会为它付出任何开销。

计算变量无限期保存其最后写入的值，因此其他转换可以在同一帧或之后任意一帧读取它们。对于单个数据集私有的状态，转换局部闭包变量（Lua 顶层的 `local`，JavaScript 顶层的 `var` 或 `let`）是开销最小的选择。

#### 解析器引擎细节

- 每个数据源一个引擎实例，从不跨数据源共享。
- Lua 运行在嵌入式 LuaJIT 2.1（Lua 5.1 语法）上，加载了 `base`（含协程函数）、`table`、`string`、`math` 和 `bit`。没有 `utf8` 模块。
- JavaScript 运行在 Qt 的 `QJSEngine` 上，启用了 Console 和垃圾回收扩展。
- 每个解析器编译一次，然后被调用许多次。

两个复制同一模板的数据集在两种语言中都保持各自独立的状态。

### 阶段 5：扇出

`FrameBuilder` 不按帧发布。它把每个已解析帧的值作为一行追加到当前每个数据源对应的 `DataBlock` 中——这是一个池化的、预先定好尺寸的槽位。当块达到采样上限（帧数据源为 64，稠密流数据源为 4096）或自上次刷新以来显示节拍已推进（以先到者为准）时，块会被刷新发出：

- 看板在 `Dashboard::onDisplayTick` 中从 SPSC（单生产者单消费者）环形缓冲区排空池化块，不做复制。
- 异步数据汇共享同一个块的一份分离（detached）、裁剪后的副本，该副本每次刷新只制作一次，且仅在至少一个数据汇激活时制作：
  - CSV 导出（开源内置；**Device Setup** 中 **Data Export** 下的 **CSV Spreadsheet**；在 **Console Only (No Parsing)** 模式下不可用）。
  - MDF4 导出（扩展功能；**Data Export** 下的 **MDF4 Recording**）。
  - Historian（扩展功能；**Data Export** 下的 **Historian Database**）。
  - MQTT 发布器（扩展功能；项目编辑器 **MQTT Publisher** 节点中的 **Enable Publishing**，见 [MQTT 发布器](MQTT-Publisher.md)）。
  - API 服务器（默认关闭；端口 7777；见 [API 参考](API-Reference.md)）。
  - gRPC 服务器（端口 8888；仅在 API 服务器启用且构建包含 gRPC 时运行）。

流水线线程是所有消费者的唯一生产者。数据汇拿到裁剪副本，使慢速导出的积压不会钉住看板正在读取的池槽位。导出工作线程在专用线程上运行并从无锁队列消费，因此写磁盘或网络绝不会阻塞看板或流水线。

## 时间戳归属

每个块在驱动处被打上到达时刻的时间戳。下游没有任何环节调用 `steady_clock::now()` 事后给帧打时间戳。

当一次读取返回多帧时（例如 UART 在高速率下），它们几乎得到相同的时间戳。`frameStep` 默认为 1 ns，并钳制为至少 1 ns，只有知道自己节奏的驱动才会设置真实值。音频驱动会：它按采样率拉开一个缓冲区内各帧的间距，并回溯块的起始时间，使每个采样对齐到它被采集的时刻。在 UART、网络、BLE、CAN、Modbus 和 MQTT 上，来自同一个块的所有帧都落在到达时刻的几纳秒之内。

如果图表或导出中的时间戳看起来不对，请先检查驱动如何给块打时间戳，因为解析器和转换从不修改时间。

## 性能特征

稳态下帧不分配任何内存，看板也不复制池化块就直接读取它。

每帧的大部分开销来自你的代码：解析器调用，加上定义了转换的每个数据集各一次转换调用。看板控件更新路径受 UI 刷新率限速（**Preferences > Plotting > UI Refresh Rate (Hz)**，默认 60，范围 1 到 240）。每一帧仍然会被解析和导出；被节流的只是视觉刷新。

[Benchmark](Benchmark.md)（关于 > Benchmark）驱动真实的 `FrameReader`、`FrameBuilder` 和消费者链路，并按阶段和解析器语言报告持续每秒帧数。同一引擎也能在无界面模式下为 CI 运行；见[命令行界面](Command-Line-Interface.md)。

### SIMD 指令集

扫描字节流寻找帧分隔符、归约绘图最小值和最大值以及计算 FFT 幅值和瀑布图行的向量内核，每种指令集编写一份并在启动时挑选。它们在所有构建中都可用。在 x86-64 上候选为 Scalar、SSE4 和 AVX2；在 ARM64 上为 Scalar 和 NEON。SerialAgent 检测处理器支持的指令集并运行最宽的那一档。

**Preferences > Startup > System > SIMD Instruction Set** 可以覆盖这一选择。列表包含 `Auto`（标注其当前解析到的级别），以及本机支持的所有级别。选中某一级会立即应用并持久保存，无需重启。机器无法运行的级别绝不会列出；从另一台机器带来的偏好设置若不受支持，会回退到 `Auto` 而不改写该设置。

`--simd <level>` 只为单次运行固定级别，不改动保存的偏好设置。可用它比较不同档位，或在诊断数值差异时排除内核因素。见[命令行界面](Command-Line-Interface.md)。

## 另请参阅

- [数据流](Data-Flow.md)：同一流水线的通俗概述。
- [线程与时序保证](Threading-and-Timing.md)：为什么流水线在自己的线程上运行。
- [帧解析器脚本](Frame-Parser.md)：完整的 Lua 和 JavaScript `parse()` 参考。
- [数据集值转换](Dataset-Transforms.md)：逐数据集的标定、滤波和单位换算。
- [变量](Variables.md)：转换使用的共享常量和计算变量。
- [运行模式](Operation-Modes.md)：项目文件、快速绘图和仅控制台模式如何塑造流水线。
- [Benchmark](Benchmark.md)：驱动这条流水线并按 256 kHz 门槛报告持续吞吐量的交互式工具。
- [通信协议](Communication-Protocols.md)：协议对比和各驱动设置。
- [API 参考](API-Reference.md)：API 服务器如何消费同一个共享帧对象。
