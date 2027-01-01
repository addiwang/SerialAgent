# MDF4 导出与回放（扩展功能）

打开 **MDF4 Recording**（MDF4 录制）开关，连接设备并运行十分钟，一个名为 `2026-03-17_15-30-05.mf4` 的文件就会出现在 `Documents/Serial Studio/MDF4/<project name>/` 目录中。你可以稍后用 `asammdf` 之类的工具打开它，也可以在 SerialAgent 中回放，回放走的流水线与实时连接完全相同。MDF4 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

MDF4（Measurement Data Format 4，`.mf4`）是一种 [ASAM](https://www.asam.net/standards/detail/mdf/) 二进制日志格式，广泛应用于汽车与测试工具。每个项目分组拥有自己独立的一组列和自己的时间戳，因此 10 kHz 的振动信号和 1 Hz 的 GPS 信号可以共存于同一个文件中而无需填充对齐。SerialAgent 写出时不对文件进行压缩。

文本日志记录以及“该选哪种文件格式”的对比，见 [CSV 导出与回放](CSV-Export-Playback.md)。可查询的、以项目为作用域的会话存储，见 [Historian](Historian.md)。

## MDF4 导出

### 开启导出

MDF4 导出（扩展功能）是设置面板中 **Data Export**（数据导出）下的 **MDF4 Recording** 开关，位于 CSV 开关旁边。

1. 连接你的设备。
2. 在设置面板的 **Data Export** 下开启 **MDF4 Recording**。也可以在连接设备之前就开启它。
3. 让数据流动一段时间，然后断开连接。
4. 打开下文“文件位置”中说明的 MDF4 文件夹，找到 `.mf4` 文件。

在仅控制台（Console Only）模式下，该开关呈灰色不可用状态。该功能属于扩展功能，在其可用之前不会创建文件（扩展功能，SerialAgent 按开源路线图逐步实现）。此设置会在多次运行之间记住。

### 文件位置

SerialAgent 默认将 MDF4 文件写入 `Documents/Serial Studio/MDF4/<Project Name>/`，并以会话开始时间命名。要移动工作区位置，见 [CSV 导出与回放](CSV-Export-Playback.md)。

```text
Serial Studio/MDF4/<Project Name>/<yyyy-MM-dd_HH-mm-ss>.mf4
```

对于 2026 年 3 月 17 日下午 3:30:05 启动、名为 "Vehicle Test" 的项目会话：

```text
Serial Studio/MDF4/Vehicle Test/2026-03-17_15-30-05.mf4
```

如果该文件名已被占用，SerialAgent 会追加 `_2`、`_3` 等后缀，最多尝试 64 次。因此，如果你在同一秒内暂停又恢复，会得到 `..._2.mf4`，而第一个文件不会被覆盖。

使用 Python 将文件转换为 CSV：

```python
# pip install asammdf
from asammdf import MDF
MDF("2026-03-17_15-30-05.mf4").export(fmt="csv", filename="out.csv")
```

### 通道与元数据

每个项目分组会成为一个通道组（channel group），每个数据集成为一个通道（channel），但 Image View 分组除外，它们不会被导出。Sensors 分组中名为 Temperature 的数据集会在通道组 `Sensors` 中显示为 `Temperature`，此外还会多出一个 `Temperature (raw)` 通道，保存任何[数据集转换](Dataset-Transforms.md)之前的原始数值。通道名称以 UTF-8 编码写入。

| 项目 | 文件中的内容 |
|------|-------------|
| 通道组名称 | 分组的标题；多源项目中为 `SourceName / GroupName` |
| 单位（Unit） | 数据集的 `units` 字段 |
| 数据类型 | 数值型数据集为 64 位浮点数（8 字节）；文本型数据集为定长 256 字节 UTF-8 字符串 |
| 时间（Time） | 时间戳通道（`Time`，MDF4 主通道）：从文件开始时间起算的秒数，每个分组一个 |
| 文件头 | 作者（`Serial Studio`）、描述、主题（项目标题）、项目字段（`Telemetry Data`）以及开始时间 |

SerialAgent 只写入这些内容。MDF4 本身支持转换公式（conversion formulas）和注释，但导出器不会写入它们，这意味着标定缩放关系不会随文件一起保存。

### 文件生命周期

一个文件对应一段连续连接且未暂停的时间。SerialAgent 在开启导出后收到第一帧时创建文件，并在断开连接、暂停或关闭导出开关时关闭文件。恢复连接或重新连接会开始一个带新时间戳的新文件。如果没有帧到达，就不会产生文件。

### 后台写入

写入在后台线程中进行，以免拖慢仪表盘。写入队列可容纳 8192 个条目，并每 1000 ms 或在达到 1024 个条目时刷新落盘。导出路径绝不会重新为帧打时间戳，因此 CSV 和 MDF4 携带相同的源时间戳（见[线程与计时保证](Threading-and-Timing.md)）。

### API 与命令行

要从脚本启动 MDF4 导出，可用 `--mdf-export` 参数运行（扩展功能；见[命令行界面](Command-Line-Interface.md)），或启用 API 服务器（默认关闭，端口 7777）。随后 [API](API-Reference.md) 会提供 `mdf4Export.getStatus`、`mdf4Export.setEnabled` 和 `mdf4Export.close`。

## MDF4 回放

### 打开 MDF4 文件

MDF4 回放（扩展功能）无需连接设备即可重播已录制的文件。

1. 点击工具栏上的 **Open MDF4**（打开 MDF4）。在已连接设备、已打开文件或处于操作员（runtime）模式时，该按钮不可用。该功能为扩展功能，需在其可用时方可使用。
2. 选择一个 `.mf4`（或 `.dat`）文件。对话框默认打开工作区中的 `MDF4` 文件夹。
3. **MDF4 Player**（MDF4 播放器）对话框随即打开。

### 回放工作原理

MDF4 Player（扩展功能）将每一帧送入与实时连接相同的数据流水线（帧构建器 Frame Builder，然后是仪表盘及控件），并保留帧与帧之间的原始时间间隔。

只要有播放器处于打开状态，文件导出（CSV 和 MDF4）都会被抑制，因此回放文件不会导致它被重新录制。

### 播放器控件

在 MDF4 Player 对话框中，空格键播放或暂停，左右方向键逐帧步进，进度滑块用于跳转位置。当前时间戳以 `HH:MM:SS.mmm` 格式显示在滑块上方。

### 播放来自其他工具的文件

对于由 SerialAgent 录制的文件，MDF4 回放无需任何配置：`Time` 通道就是时钟，而 `(raw)` 通道会被跳过。其他工具采集的文件则不同。播放器按文件中的顺序将每个通道组的数据通道分配给已加载项目的数据集，即第一个通道送入第一个数据集，因此你需要加载一个数据集顺序与文件通道顺序一致的项目。

## 常见陷阱

| 现象 | 原因与解决方法 |
|---------|---------------|
| 没有生成文件 | 导出需要活动的实时连接；文件在第一帧到达时创建，而不是在拨动开关时创建。仅控制台模式会禁用该开关；若扩展功能尚未在构建中启用，也不会创建文件。 |
| 文件体积增长很快 | 48 kHz 的音频源或满载的 CAN 总线每小时会产生数 GB 数据。请留意磁盘空间；暂停或断开连接会关闭当前文件，下一帧会开启新文件。 |
| 非 ASCII 标题显示乱码 | 通道名称采用 UTF-8 编码；将名称按 ASCII 解码的工具会显示乱码。`asammdf` 可以正确读取它们。 |

## 延伸阅读

- [ASAM MDF 标准（官方网站）](https://www.asam.net/standards/detail/mdf/)
- [asammdf Python 库文档](https://asammdf.readthedocs.io/)

## 另请参阅

- [CSV 导出与回放](CSV-Export-Playback.md)：基于文本的日志记录与回放。
- [Historian](Historian.md)：基于 SQLite 的项目归档，内置回放功能。
- [驱动：CAN Bus](Drivers-CAN-Bus.md)：连接实时 CAN 总线。
- 功能可用性说明：MDF4 导出与回放的功能归属说明。
