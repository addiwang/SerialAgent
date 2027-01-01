# 控件参考

## 概述

你的开发板每秒打印一次 `21.5,48`。在[项目编辑器](Project-Editor.md)中，每个数值都会成为一个**数据集**，而数据集归属于某个**分组**。一个数据集展示单个数值，一个分组则同时展示多个数值。要为第一个数据集添加仪表，请在项目编辑器中选中它，将其**控件**（Widget）设为 Gauge 并配置量程。项目文件会将其存储为下面的 JSON。你完全不需要手动编辑它；本页介绍的键都是项目文件中的键。

```json
{ "title": "Temperature", "units": "C", "widget": "gauge", "widgetMin": 0, "widgetMax": 100 }
```

仪表指针会在 0 到 100 的表盘上指向 21.5，下方显示单位 C。

控件分为三类：

- **分组控件**展示单个分组中的数据集，例如 GPS 地图或数据表格。使用**添加分组**（Add Group）创建分组时选择控件类型。
- **数据集控件**展示单个数值：Plot（曲线图）、FFT Plot（FFT 频谱图）、Waterfall（瀑布图，扩展功能）、Bar（条形图）、Gauge（圆盘仪表）、Compass（罗盘）、Meter（半弧仪表）。在项目编辑器的数据集工具栏上点击 **Plot**、**FFT Plot** 或 **Waterfall**。Bar、Gauge、Compass 和 Meter 则在数据集的**控件**（Widget）设置中选择。
- **实用控件**（时钟 Clock、秒表 Stopwatch、终端 Terminal）不属于任何分组。可从仪表盘任务栏或开始菜单中开启。

初次使用 SerialAgent？[快速上手](Getting-Started.md)会带你从首次连接一步步搭建第一个仪表盘。

## 选择合适的控件

对于 Arduino 输出的单个数值，先从曲线图（Plot）开始；明确量程后再添加仪表（Gauge）。分组控件则需要同一分组中的多个数据集。

| 数据类型 | 推荐控件 |
|-------------------------------------------------------------------------------|----------------------------|
| 温度 | 仪表（Gauge）、曲线图（Plot）或条形图（Bar） |
| 压力、电压、信号电平 | Plot、Gauge、Meter 或 Bar |
| 多条相关信号叠加在同一图表上 | Multi-Plot（分组） |
| GPS 坐标 | GPS Map（分组） |
| 加速度（X、Y、Z） | Accelerometer（分组） |
| 姿态角（偏航角、俯仰角、横滚角）；角速度（deg/s）请见陀螺仪 | Gyroscope（分组） |
| 航向角或方位角 | Compass |
| 音频或振动频率 | FFT Plot |
| 时频图 / 频谱瀑布图 | Waterfall（扩展功能） |
| 布尔状态标志 | LED Panel（分组） |
| 大量相关通道，按严重程度着色 | Bar Panel（分组） |
| 数值与文本混合的值 | Data Grid（分组） |
| 三维轨迹或位置 | 3D Plot（分组，扩展功能） |
| 实时摄像头或图像流 | Image View（分组，扩展功能） |
| 自定义仪表仿制界面或其他控件无法实现的布局 | Canvas（分组，扩展功能） |
| 嵌入网页 / 地图 / 3D 模型 | Web View（分组） |
| 实时时钟 / 会话时间戳 | Clock（实用控件） |
| 手动计时 / 单圈计时 | Stopwatch（实用控件） |
| 原始文本流、向设备输入字符 | Terminal（实用控件） |

## 分组控件

### Data Grid（数据表格）

- 控件键（Widget key）：`"datagrid"`。
- 以表格形式显示分组内所有数据集，包含标题、数值和单位。
- 适用场景：多通道总览、状态监控。
- 配置：除向分组添加数据集外，无需其他配置。
- 暂停（Pause）会冻结表格；恢复（Resume）立即显示当前值，并丢弃暂停期间到达的数据。

### Bar Panel（条形面板）

- 控件键：`"barpanel"`。
- 分组中每个数据集对应一根带标签的条形：标题、按报警区间分段的轨道、实时数值。
- 报警区间始终以弱化底色完整绘制在每条轨道上；填充条采用当前所处区间的颜色（正常时为绿色，数值越过区间边界时变为黄色/红色）。
- 项目编辑器中的**条形样式**（Bar Style，分组键 `barPanelStyle`：空 = 自动，`horizontal` 或 `vertical`）：自动（Auto，默认，根据面板形状选择）、水平（Horizontal，带标签的行）或垂直（Vertical，耙式排列的列）。
- 启用了**保持最小/最大标记**（Hold Min/Max Markers）的数据集会在自上次数据复位以来观测到的最低值和最高值处显示刻度线。
- 适用场景：一目了然地监控大量相关通道（温度、压力、EGT 排气温度耙），让颜色只代表严重程度。
- 配置：为每个数据集设置 `widgetMin`/`widgetMax` 作为轨道范围；定义报警区间以实现按严重程度着色。

### Multi-Plot（多曲线图）

- 控件键：`"multiplot"`。
- 在共享坐标轴上叠加多条数据集曲线，支持按曲线切换可见性以及 Y 轴自动缩放。
- **Lanes**（泳道）工具栏按钮会将其拆分为每个可见通道一条独立泳道，各自拥有独立的 Y 轴范围，适合幅值差异很大的信号；参见[Lanes](Plots.md)。
- 适用场景：比较相关信号（例如三轴加速度随时间的变化）。
- 配置：为分组中的每个数据集开启 **Plot**（项目文件键 `graph: true`）。

### GPS Map（GPS 地图）

- 控件键：`"map"`（项目编辑器为新 GPS 地图分组写入此值；同时也接受 `"gps"`）。
- 基于瓦片的地图，绘制轨迹路径并显示纬度、经度和海拔。视图跟随最新位置，可用鼠标缩放和平移。
- 适用场景：车辆追踪、无人机遥测、野外测量。
- 需要：表示纬度、经度的数据集，海拔数据集可选。
- 地图瓦片需要互联网连接。此前查看过的区域会被缓存。
- 只有第一种基础底图样式内置可用；**底图**（Base Map）下拉菜单中的其他样式属于扩展功能（扩展功能）。

### Gyroscope（陀螺仪）

- 控件键：`"gyro"`（也接受 `"gyroscope"`）。
- 显示偏航角（yaw）、俯仰角（pitch）、横滚角（roll）的姿态指示器。
- 适用场景：IMU 可视化、无人机姿态、机器人。
- 需要：恰好 3 个数据集，在分组内的顺序依次为偏航、俯仰、横滚。
- 期望输入以度为单位的绝对角度。如果你的传感器只提供角速度（deg/s），请使用**速率积分成角度**（Integrate Rate to Angle）转换模板将其积分。

### Accelerometer（加速度计）

- 控件键：`"accelerometer"`。
- 三轴加速度可视化，并计算总 G 值：在可配置的最大 G 值范围内显示俯仰角、横滚角、峰值 G 和合成幅值。
- 适用场景：振动分析、冲击检测、运动感知。
- 需要：恰好 3 个数据集，在分组内的顺序依次为 X、Y、Z 加速度。

### LED Panel（LED 指示灯面板）

- 控件键：`"ledpanel"`。
- 分组中每个数据集对应一个多状态指示灯，旁边显示数据集标题。
- 定义了报警区间时，每个指示灯呈现数值所在区间的颜色，在标题旁显示该区间的 `label`，并在激活标记了 `blink` 的区间时闪烁。不在任何区间内时，指示灯熄灭（信号报警板行为）。
- 没有区间时，指示灯回退到单一阈值：当数值大于或等于 `ledHigh`（默认 80）时点亮（使用数据集颜色）。
- 分组中的每个数据集都会成为一盏灯，包括启用了**在仪表盘上隐藏**（Hide on Dashboard）的数据集，正如 Bar Panel 分组中的每个数据集都会成为一行。若要同时在数据表格和指示灯中显示一个值，请将其同时加入这两个分组；多个数据集可以共享同一个帧索引（Frame Index）。
- 适用场景：状态标志、限值指示、数字 I/O 状态、信号报警面板。
- 配置：将分组控件设为 **LED Panel**，然后定义 `alarmBands`（见下文“报警区间”），或在每个数据集上设置 `ledHigh`。
- 旧版本保存的项目会用 `led: true` 标记单个数据集。加载时，每个包含此类指示灯的分组后面都会新增一个 `<Group> LEDs` 分组，存放这些数据集的副本；已保存的工作区仍指向原面板，且项目会被标记为已修改，以便你保存新结构。同时被隐藏的标记数据集原本不显示灯，因此不会被复制。

### 3D Plot（三维曲线图，扩展功能）

- 控件键：`"plot3d"`。
- 三维散点与轨迹可视化。
- 支持环绕相机或自由相机导航。
- 可选浮雕立体（红/青 3D 眼镜）效果。
- 支持插值。
- 适用场景：三维位置跟踪、空间数据、点云。
- 推荐配置：标记为 x/y/z 的 3 个数据集；未标记数据集的轴会渲染在 0 处。
- 通过 Qt Quick 场景图绘制，因此由 GPU 使用在[偏好设置](Preferences.md)中选择的**渲染后端**（Rendering Backend）进行渲染。在 **Software (Fallback)**（软件回退）模式下，立体模式会混合左右眼图像，而不是分离颜色通道。
- 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

### Image View（图像视图，扩展功能）

- 控件键：`"image"`。
- 来自设备的 JPEG/PNG/BMP/WebP 实时图像流。
- 支持自动检测或手动配置帧分隔符。
- 每个控件拥有独立的帧读取器。图像帧与 CSV 遥测数据可以共存于同一字节流中。
- 提供导出、缩放和图像滤镜工具栏控件。
- 适用场景：摄像头画面、热成像、视觉检测。
- 分组级配置字段：
  - `imgDetectionMode`：`"autodetect"`（默认，使用格式魔数）或 `"manual"`（用户自定义分隔符）。
  - `imgStartSequence`：十六进制起始分隔符（仅限手动模式）。
  - `imgEndSequence`：十六进制结束分隔符（仅限手动模式）。
- 分组内不需要数据集。控件直接从传输流中读取原始图像字节。
- 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

### Canvas（画布控件，扩展功能）

- 控件键：`"painter"`。
- 由用户脚本驱动的仪表盘控件。脚本定义 JavaScript `paint(ctx, w, h)` 回调（以及可选的 `onFrame()` 回调），在每个仪表盘刷新周期直接绘制到控件位图中。
- 内置 18 个模板（其中 1 个为空白模板）。示例包括：示波器（Oscilloscope）、圆盘仪表（Dial gauge）、极坐标图（Polar plot）、雷达扫描（Radar sweep）、人工地平线（Artificial horizon）和热力图（Heatmap）；完整列表见[内置模板](Canvas-Widget.md)。
- 脚本通过全局对象 `datasets` 读取分组的数据集，并通过 `frame.number` / `frame.timestampMs` 获取仪表盘帧元数据。
- 适用场景：内置控件未涵盖的可视化，如仿制仪器、项目专用布局、实验室仪器风格的读数面板。
- 按仪表盘刷新率重绘（默认 60 Hz，可配置 1–240 Hz）。250 ms 看门狗会在单次调用未返回时终止脚本。
- 完整 API 参见 [Canvas 控件](Canvas-Widget.md)参考文档。
- 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

### Web View（网页视图）

- 控件键：`"webview"`。
- 在仪表盘分组中嵌入网页，由 Qt WebEngine（Chromium）提供支持。
- 唯一的配置是一个 URL，在项目编辑器的分组设置中填写。
- 分组级配置字段：
  - `webViewUrl`：要加载的网址。
- 分组内不需要数据集。
- 适用场景：在遥测数据旁嵌入实时地图、3D 模型查看器、硬件厂商的网页仪表盘或任何 HTML 内容。ISS Tracker（国际空间站跟踪）示例用它展示空间站的 NASA glTF 模型。
- 需要编译时启用了 Qt WebEngine。在未启用它的构建中，控件会显示“Web View Unavailable”占位提示，而不会导致项目加载失败。

## 数据集控件

Bar、Gauge、Compass 和 Meter 各自都有两页视图；详见各自的小节。

### Plot（曲线图）

- 在项目中每个于项目编辑器开启 **Plot** 的数据集对应一个（项目文件键 `graph: true`）。
- 单曲线二维时间序列折线图，Y 轴自动缩放，或通过 `plotMin` 和 `plotMax` 固定范围。
- 可选使用另一个数据集的自定义 X 轴（`xAxis`），从而实现 XY/散点图。
- 暂停（Pause）会停止追加样本，并保留已有的历史曲线。
- 适用场景：单信号监控、趋势分析。

### FFT Plot（FFT 频谱图）

- 在项目中每个于项目编辑器开启 **FFT Plot** 的数据集对应一个（`fft: true`）。
- 通过快速傅里叶变换（KissFFT）进行实时频谱分析。
- 可配置 FFT 窗口大小：8 到 262144 个样本（2 的幂）。默认 256。
- 可选择在变换前应用窗函数以减少频谱泄漏（15 种选项，从 Rectangular 矩形窗到 Flat Top 平顶窗）。默认 Blackman-Harris。瀑布图控件使用相同的窗函数。
- 可配置采样率以确定频率轴（默认 100 Hz）。
- 可选输入范围 `fftMin` 和 `fftMax`：样本在变换前会从 [`fftMin`, `fftMax`] 映射到 [-1, 1]。当两者相等（默认 0 和 0）时，改用数据集的 `plotMin` / `plotMax`；若它们也相等，则样本不缩放直接进入变换。填反的最小/最大值会自动交换顺序。这些键不设置频率轴，频率轴始终从 0 Hz 到 `fftSamplingRate` 的一半。
- 频率标记（Frequency markers）可在图上标出特定频率或频段并显示其实时电平。
- 适用场景：振动频率分析、音频频谱、信号质量评估。
- 配置字段：`fftSamples`（窗口大小）、`fftWindow`（窗函数）、`fftSamplingRate`（Hz）、`fftMin`、`fftMax`。

### Waterfall（瀑布图，扩展功能）

- 在项目中每个于项目编辑器开启 **Waterfall** 的数据集对应一个（`waterfall: true`）。
- 滚动式时频图（频谱瀑布图）。每一行是一幅 FFT 幅值谱，最新的一行绘制在顶部，旧行向下滚动。
- 复用数据集的 FFT Plot 设置（`fftSamples`、`fftWindow`、`fftSamplingRate`、`fftMin`、`fftMax`）。瀑布图的变换上限为 65536 个样本，超出上限的 `fftSamples` 会被钳制。若希望在瀑布图旁同时显示 FFT 频谱图，请同时启用 `fft: true` 和 `waterfall: true`。
- 幅值会转换为 dB。动态范围（`minDb` / `maxDb`）可通过控件工具栏调节。
- 内置色图——顺序色图：Viridis、Inferno、Magma、Plasma、Turbo、Jet、Hot、Cividis、Cubehelix、SDR Classic、Grayscale、Grayscale (Inverted)；发散色图（中间色阶为中性色，因此静止时的频谱呈现低端颜色而非纯黑）：Spectral、Red/Blue、Coolwarm。
- 鼠标滚轮缩放，拖动平移，悬停显示频率/时间读数。可从工具栏重置视图。
- 可配置历史深度：存储 16 到 4096 行。
- 绘制与 FFT 频谱图相同的频率标记。
- **Y 轴来源。** 默认为经过时间。将 `waterfallYAxis` 设为另一个数据集的 `uniqueId`，即可用该数据集的数值驱动 Y 轴，通常用于阶次跟踪图（例如转速 RPM 与频率的关系图）。
- 适用场景：振动阶次跟踪、音频频谱图、射频（RF）频段监测、瞬态频率事件。
- 配置字段：`waterfall: true`、`waterfallYAxis`（0 = 时间；否则为用作 Y 轴的数据集的 `uniqueId`），以及本节列出的 FFT 字段。
- 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。

### Bar（条形图）

- 控件键：`"bar"`。
- 水平条形仪表，具有最小/最大范围、当前数值与单位，以及按报警区间着色的区域（每个区间有严重程度：Info / OK / Warning / Critical）。
- 两页视图：模拟显示和大号数字读数。水平滑动或使用底部圆点翻页；每个卡片会在项目文件中记住其所在页。
- 适用场景：有界数值，如液位或电池百分比。
- 配置字段（项目文件键）：`widgetMin`（默认 0）、`widgetMax`（默认 0）、`alarmBands`（数组；见下文“报警区间”）。填反的最小/最大值会自动交换顺序。

### Gauge（圆盘仪表）

- 控件键：`"gauge"`。
- 圆形或弧形仪表显示，外圈弧段按各报警区间着色。
- 两页视图：模拟显示和大号数字读数；滑动或使用圆点翻页。
- 配置字段（项目文件键）：`widgetMin`（默认 0）、`widgetMax`（默认 0）、`alarmBands`。

### Compass（罗盘）

- 控件键：`"compass"`。
- 航向指示器（0 到 360 度），将数值航向转换为方位名称（N、NE、E、SE、S、SW、W、NW）。
- 两页视图：模拟显示和大号数字读数（额外显示方位名称）；滑动或使用圆点翻页。
- 配置：除数值本身（0 到 360）外无需其他配置。

### Meter（半弧仪表）

- 控件键：`"meter"`。
- 模拟半弧仪表，带摆动指针、刻度线、彩色弧段和数值读数。
- 两页视图：模拟显示和大号数字读数；滑动或使用圆点翻页。
- 配置字段（项目文件键）：`widgetMin`（默认 0）、`widgetMax`（默认 0）、`alarmBands`。

## 报警区间

报警区间是一个带有颜色和严重程度的数值范围。下面这个仪表在表盘上绘制一个 80 到 100 的 Warning 区域，并在数值到达该区域时触发 Warning：

```json
{ "title": "Coolant", "widget": "gauge", "widgetMin": 0, "widgetMax": 120,
  "alarmBands": [ { "min": 80, "max": 100, "severity": 2, "label": "Hot" } ] }
```

你可以通过数据集工具栏上的**报警区间**（Alarm Bands，位于**转换** Transform 旁边）按钮来编辑区间，它会打开一个对话框，提供预设（Tachometer 转速表、Speedometer 速度表、Engine Temperature 发动机温度、Pressure 压力、Battery Voltage 电池电压、Fuel Level 燃油液位、Signal Strength 信号强度、CPU / System Load CPU / 系统负载、OK / Warning / Critical、Indicator (On / Off) 指示（开 / 关）、Fault Indicator 故障指示）、逐区间颜色选择器、严重程度选择器、闪烁开关以及实时预览条。

Bar、Gauge、Meter、Bar Panel 和 LED Panel 控件都会渲染报警区间。区间始终以弱化底色完整绘制：条形轨道上的底色区域（Bar / Bar Panel）或表盘外缘的弧段（Gauge / Meter）。填充条或指针采用当前区间的颜色，因此正常范围内的数值呈现绿色信号。超出所有区间的数值会取最近区间的严重程度，因此超量程数据会渲染为严重（Critical）而非未分类。LED 面板条目点亮当前区间的颜色。转速表惯例（正常以下白色、工作区间绿色、警告黄色、红线红色）只是一种预设；允许任意组合范围和颜色。

区间只在由上述控件之一展示的数据集上生效：即设置了 Bar、Gauge 或 Meter 控件的数据集，或 Bar Panel / LED Panel 分组中的任意数据集。对于第一种情况，**在仪表盘上隐藏**（Hide on Dashboard）会使其失效，因为隐藏的数据集没有属于自己的控件；Bar Panel 的行和 LED Panel 的灯不受影响。在其他数据集上（例如仅绘图的数据集），区间会保留在项目文件中但不绘制、不发送通知，也不会触发[报警点](Aural-Alerts.md)。重新分配上述控件之一即可恢复它们的作用。

控件设置（Widget Settings）中的三个数据集选项控制区间何时告警：

| 选项（项目文件键） | 作用 | 默认值 |
|------------------------------------------------|--------|---------|
| **抑制告警**（`suppressAlarms`） | 区间仍然绘制，但数据集不发送通知、不触发报警点、不播放声音。典型场景是需要看到红线状态但不想听到声音。 | 关闭 |
| **仅在可见时告警**（`alarmsWhileVisible`） | 数据集仅在展示它的控件位于屏幕上时告警。两者同时开启时，**抑制告警**优先。 | 关闭 |
| **报警死区**（`alarmDeadband`） | 以数据集单位计的迟滞量：激活的区间会一直保持，直到数值离开该区间的幅度超过死区。 | 0 |
| **报警延迟 (s)**（`alarmDelay`） | 数值必须保持在 Warning 或 Critical 区间中达到该秒数后，该区间才告警。 | 0 |

**仅在可见时告警。** 区间保持绘制，数据集也继续记录，但通知、报警点和声音只在展示该数据集的控件位于屏幕上时发生。满足以下全部条件时，展示数据集的控件被视为在屏幕上：

- 它位于主仪表盘的活动标签页（显示仪表盘窗格）或外部仪表盘窗口的活动标签页上。
- 窗口未最小化。
- 控件本身既未最小化也未关闭。

弹出的独立窗口算在屏幕上，冻结的仪表盘也算。当数据集在数值已处于 Warning 或 Critical 区间时被重新显示，视为进入该区间，报警点和通知会同时触发。隐藏它会移除报警点，隐藏期间不记录任何内容。这样，一个项目就可以在其各自的工作区中携带多套设备配置：只有操作员正在查看的配置会告警。

**报警死区。** 在区间边界附近波动的数值会在每一帧进出该区间，导致每次进入都触发报警点。保持（迟滞）只会延迟向严重程度降低方向的切换：死区绝不会推迟进入更严重区间的动作。一个温度的 Warning 区间设为 80、死区设为 1 时，会在 80.0 告警，在 78.9 解除告警，而不是在 79.9。

**报警延迟。** 单次异常读数或阀门开启时的瞬态会让数值短暂进入某个区间并触发完整告警。设置延迟后，只有数值在整个延迟时间内持续处于该严重程度或更高等级时，区间才会告警，延迟按仪表盘的刷新率计时。每次等级上升都会等待：从正常到 Warning、从正常到 Critical、从 Warning 到 Critical，且在 Critical 中停留的时间也计入 Warning。等级下降或退出所有区间会立即生效，并取消正在等待的升级过程。如果设备在数值处于区间内时停止发送数据，延迟结束时仍会触发告警。在连接打开时已经处于区间内的数值，或带**仅在可见时告警**的数据集刚显示到屏幕上时，从那一刻开始计时延迟。延迟只会推迟报警点、声音和通知：数值一进入区间，控件就会立即显示该区间的颜色。需要立即触发 Critical 的项目应将延迟保持为 0。

**区间数据结构（Band schema）。** 在数据集的 `alarmBands` 数组下，每个条目是一个对象：

| 字段 | 类型 | 必填 | 说明 |
|------------|--------|----------|-------|
| `min` | double | 是 | 区间下界（含边界）。 |
| `max` | double | 是 | 区间上界（含边界：当 `min <= value <= max` 时数值处于该区间内）。 |
| `severity` | int | 是 | `0` = Info，`1` = OK，`2` = Warning，`3` = Critical。决定默认颜色。只有 `2` 和 `3` 在进入时触发通知。 |
| `color` | string | 否 | 十六进制颜色覆盖（`"#rrggbb"`）。为空时使用该严重程度对应的主题颜色（切换主题时会实时重新着色）。 |
| `label` | string | 否 | 可选的可读名称。显示在区间边界通知的副标题中，以及 LED 面板上数据集标题旁边。 |
| `blink` | bool | 否 | 为 `true` 时，数值处于该区间期间 LED 面板上的灯会闪烁。默认为 `false`。 |
| `sound` | string | 否 | 数值进入该区间时播放的 WAV 文件，用于替代该严重程度的默认提示音（参见[声音告警](Aural-Alerts.md)）。相对路径相对于项目文件所在文件夹解析。为空时省略该字段。 |

严重程度是与[通知](Notifications.md) `level`（`0` = Info，`1` = Warning，`2` = Critical）不同的独立标度：区间严重程度 2 发布 level `Warning`（1）的通知，严重程度 3 发布 level `Critical`（2）的通知。

区间可以有间隙、可以重叠，也不需要覆盖完整范围。重叠时按列表顺序取**第一个**匹配的区间，而不是最后一个。间隙只会让绘制的轨道/背景不着色：条形填充或指针本身仍取某个区间的颜色，钳制到最近的那个区间。

**通知与声音告警。** 进入 Warning 或 Critical 区间还会在总信号报警器——任务栏托盘中的小铃铛（参见[声音告警](Aural-Alerts.md)）——上触发一个报警点；离开区间后该报警点恢复正常。当数值进入严重程度 ≥ Warning 的区间时，SerialAgent 会在 "Alarms"（报警）频道发布一条通知，副标题为该区间的 `label`。报警跟踪在仪表盘层面按数据集独立运行，因此即使显示该数据集的控件被隐藏或未实例化，通知仍会触发。3 秒冷却时间按数据集、按严重程度等级分别跟踪：某个数据集的 Warning 会被其自身在 3 秒内发生的 Warning 或 Critical 抑制，而 Critical 只被其自身的 Critical 抑制，因此从 Warning 升级到 Critical 时一定会发布通知。

**旧版兼容。** 旧版 Serial Studio 写入的项目文件带有 `alarmEnabled` / `alarmLow` / `alarmHigh`，而不是 `alarmBands`。加载时，它们会被转换为两个 `Warning` 严重程度的区间（`[widgetMin..alarmLow]` 和 `[alarmHigh..widgetMax]`）。旧键不会被写回；重新保存的项目只包含 `alarmBands`。对于画布脚本，在相关支持启用后，`dataset.alarmLow` 和 `dataset.alarmHigh` 仍作为派生值可读（首个 / 末个 `Warning+` 区间的边界），因此现有脚本可以继续工作。

## 频率标记

频率标记在数据集的 FFT 频谱图和瀑布图上标出一个频率或频段并显示其实时电平，让已知的信号谱线保持在视野内：例如工频干扰、共振频率，或轴承缺陷出现的频段。FFT 频谱图上的频率标记内置可用。瀑布图属于扩展功能。

在[项目编辑器](Project-Editor.md)中，选中一个启用了 FFT 或 Waterfall 的数据集，点击数据集工具栏上的 **Freq. Markers**（频率标记）。**Frequency Markers** 对话框中每个标记占一行，底部的预览条从 0 Hz 到量程上限展示它们的效果。

| 列 | 含义 |
|--------|---------|
| **Start (Hz)**（起始） | 点标记的频率，或频段的低边界。保持在 0 的行会在点击 **Apply**（应用）时被丢弃。 |
| **End (Hz)**（结束） | 频段的高边界。留空或不大于 **Start (Hz)** 时，该行作为点标记。 |
| **Warn (dB)**（警告电平）、**Alarm (dB)**（报警电平） | 标记改变颜色所对应的电平，范围从 -200 到 100。留空则关闭电平判断。 |
| **Color**（颜色） | 点击选择颜色；右键单击恢复自动颜色。 |
| **Label**（标签） | 显示在标记上的名称。不填写时，标记显示其频率。 |

频率上限为 FFT 采样率的一半，显示在对话框顶部的 **Frequency range**（频率范围）处。**Preset**（预设）下拉菜单会用监控列表替换表格内容，并跳过超出该频率范围的任何条目：可选 **Mains Hum (50 Hz + harmonics)**（工频干扰 50 Hz 及谐波）、**Mains Hum (60 Hz + harmonics)**（工频干扰 60 Hz 及谐波）或 **Octave Bands (31.5 Hz - 16 kHz)**（倍频程频段）。

在仪表盘上，点标记是一条竖线，频段是一块阴影区域。每个标记带有一个显示其名称和峰值电平（dB）的小标签，电平在实际显示的频谱上测量：频段标记测整个频段内的峰值，点标记测其两侧各两个 FFT 频点（bin）以内的峰值。在 FFT 频谱图上，点击标签会高亮该标记并调暗其他标记。控件工具栏上的 **Show Frequency Markers**（显示频率标记）可隐藏或显示全部标记；只有数据集定义了标记时，FFT 频谱图才提供此按钮。

**这些电平只改变颜色。** 峰值达到或超过 **Warn (dB)** 时，标记以主题的 Warning 颜色绘制；达到或超过 **Alarm (dB)** 时，以主题的 Critical 颜色绘制。标记本身不会触发报警点、通知或声音。若需要可听到的告警，请在 Bar、Gauge 或 Meter 上使用报警区间。

在项目文件中，标记存储在数据集的 `fftMarkers` 数组中。下面这个数据集以 2000 Hz 采样，因此频率范围到 1000 Hz 为止：

```json
"fftMarkers": [
  { "freq": 50, "label": "Mains", "color": "#ffb300" },
  { "freq": 120, "endFreq": 180, "label": "Bearing", "warningDb": -40, "alarmDb": -20 }
]
```

加载时，`freq` 不大于 0 的条目会被丢弃，`endFreq` 不大于 `freq` 时作为点标记，而 `warningDb` 大于 `alarmDb` 时两者会交换。API 命令为 `project.dataset.getFFTMarkers` 和 `project.dataset.setFFTMarkers`，详见 [API 参考](API-Reference.md)。

## 实用控件

Terminal、Clock 和 Stopwatch 是仪表盘级的实用控件，在所有构建中均内置可用，且不依附于任何分组或数据集。使用仪表盘任务栏上的 **Console**（控制台）、**Clock**（时钟）和 **Stopwatch**（秒表）按钮，或从**开始菜单**（Start menu）切换它们的开关。每个控件都会在会话之间记住开关状态；默认三者均为关闭。

### Terminal（终端）

- 显示来自设备的原始文本流，支持 VT-100 仿真和 ANSI 颜色。
- 在其中键入的按键会发送到已连接的设备。
- 任务栏上称其为 **Console**（控制台）。

### Clock（时钟）

- 第 0 页为模拟表盘，第 1 页为数字读数（12 小时制时间和日期）。由系统时钟驱动，每秒跳动一次。
- 当前页码会在会话之间记住。
- 适用场景：屏幕录像、实验室/操作员仪表盘中可见的会话时间戳。

### Stopwatch（秒表）

- 单页控件：大号 `HH:MM:SS.mmm` 读数、**Start/Stop**（开始/停止）、**Lap**（单圈）、**Reset**（复位）按钮，以及可滚动的单圈记录表。
- 仅在本地计时；数据不持久化到项目中，也不传输或发送到设备。
- 适用场景：台架测试、会话期间的单次运行/测试计时。

## 控件配置汇总

| 控件 | 类型 | 键 | 可用性 | 数据集数 | 主要设置 |
|---------------|---------|-----------------|---------------------------|----------|------------------------------------------------------------|
| Data Grid | 分组 | `datagrid` | 开源内置 | 1+ | （无） |
| Bar Panel | 分组 | `barpanel` | 开源内置 | 1+ | `widgetMin`/`widgetMax`、`alarmBands[]`、`barPanelStyle` |
| Multi-Plot | 分组 | `multiplot` | 开源内置 | 1+ | 数据集上的 `graph: true` |
| GPS Map | 分组 | `map` | 基础样式开源内置；额外底图（扩展功能） | 2-3 | 纬度、经度、（海拔）数据集 |
| Gyroscope | 分组 | `gyro` | 开源内置 | 3 | 偏航、俯仰、横滚 |
| Accelerometer | 分组 | `accelerometer` | 开源内置 | 3 | x、y、z 加速度 |
| LED Panel | 分组 | `ledpanel` | 开源内置 | 1+ | 每个数据集的 `alarmBands[]` 或 `ledHigh` |
| 3D Plot | 分组 | `plot3d` | （扩展功能） | 0+ | x、y、z 坐标 |
| Image View | 分组 | `image` | （扩展功能） | 0 | 二进制流 |
| Canvas | 分组 | `painter` | （扩展功能） | 0+ | 用户 `paint(ctx, w, h)` JS 脚本 |
| Web View | 分组 | `webview` | 开源内置 | 0 | `webViewUrl`（需 Qt WebEngine 构建） |
| Plot | 数据集 | 标志 `graph` | 开源内置 | 任意 | `graph: true`、`plotMin`/`plotMax` |
| FFT Plot | 数据集 | 标志 `fft` | 开源内置 | 任意 | `fft: true`、`fftSamples`、`fftSamplingRate` |
| Waterfall | 数据集 | 标志 `waterfall` | （扩展功能） | 任意 | `waterfall: true`、FFT 字段、`waterfallYAxis` |
| Bar | 数据集 | `bar` | 开源内置 | 任意 | `widgetMin`/`widgetMax`、`alarmBands[]` |
| Gauge | 数据集 | `gauge` | 开源内置 | 任意 | `widgetMin`/`widgetMax`、`alarmBands[]` |
| Compass | 数据集 | `compass` | 开源内置 | 任意 | 数值 0-360 |
| Meter | 数据集 | `meter` | 开源内置 | 任意 | `widgetMin`/`widgetMax`、`alarmBands[]` |
| Terminal | 实用控件 | （开关切换） | 开源内置 | 0 | 支持 VT-100 仿真的原始文本流；任务栏 **Console** |
| Clock | 实用控件 | （开关切换） | 开源内置 | 0 | 系统时钟；模拟表盘 / 数字读数 |
| Stopwatch | 实用控件 | （开关切换） | 开源内置 | 0 | 开始/停止/单圈/复位及单圈记录表 |

## 数据集字段参考

项目文件中的每个数据集都支持以下可视化相关字段：

| 字段 | 类型 | 默认值 | 说明 |
|--------------------|--------|---------|-------------|
| `index` | int | 0 | 帧偏移索引（CSV 数据中的列位置）。 |
| `title` | string | （无） | 可读的显示名称。 |
| `units` | string | （无） | 测量单位（例如 `"m/s"`、`"degC"`）。 |
| `widget` | string | `""` | 数据集控件类型：`"bar"`、`"gauge"`、`"compass"` 或 `"meter"`。 |
| `graph` | bool | false | 启用时间序列曲线图。 |
| `fft` | bool | false | 启用 FFT 频谱图。 |
| `waterfall` | bool | false | 启用瀑布图（频谱瀑布图）。（扩展功能） |
| `waterfallYAxis` | int | 0 | 瀑布图 Y 轴来源：0 = 时间，否则为另一个数据集的 `uniqueId`（用于阶次跟踪）。 |
| `log` | bool | false | 启用记录到文件。 |
| `overviewDisplay` | bool | false | 在概览/状态栏中显示。 |
| `plotMin` | double | 0 | 曲线图 Y 轴最小值（0 = 自动缩放）。 |
| `plotMax` | double | 0 | 曲线图 Y 轴最大值（0 = 自动缩放）。 |
| `widgetMin` | double | 0 | 控件（条形/仪表/半弧仪表）最小值。 |
| `widgetMax` | double | 0 | 控件（条形/仪表/半弧仪表）最大值。 |
| `displayTickCount` | int | 5 | 表盘刻度主刻度数量，0 到 100（0 = 根据控件大小自动适配）。编辑器标签为“Tick Count”（刻度数）。 |
| `displayFormat` | string | `"0d"` | 模拟控件刻度与标签的小数位数；十六进制和二进制在数值以文本显示的任何位置生效。编辑器标签为“Label Format”（标签格式）。 |
| `decimalPoints` | int | -1 | 数值显示的固定小数位数；覆盖 `displayFormat`（-1 = 自动）。编辑器标签为“Decimal Points”（小数位数）。 |
| `extremeHold` | bool | false | 在自上次数据复位以来观测到的最低和最高值处显示刻度线。编辑器标签为“Hold Min/Max Markers”（保持最小/最大标记）。 |
| `ledHigh` | double | 80 | LED Panel 分组中数据集的点亮阈值（仅在 `alarmBands` 为空时使用）。 |
| `alarmBands` | array | `[]` | 用于条形/仪表/半弧仪表控件、LED 面板和条形面板的彩色数值区间；在其他数据集上会被忽略。每个条目：`{min, max, severity, color?, label?, blink?}`；见上文“报警区间”。旧版发布的 `alarmEnabled` / `alarmLow` / `alarmHigh` 键仍会被读取并在加载时迁移为区间，但不再写出。 |
| `suppressAlarms` | bool | false | 保持数据集的报警区间绘制，但停止其区间通知、报警点和声音。仅在 true 时写出。编辑器标签为“Suppress Alarms”（抑制告警）。 |
| `alarmsWhileVisible` | bool | false | 数据集的报警区间只在展示它的控件位于屏幕上时才通知、触发报警点和发出声音（见上文“报警区间”）；两者同时设置时 `suppressAlarms` 优先。仅在 true 时写出。编辑器标签为“Alarms only while visible”（仅在可见时告警）。 |
| `alarmDeadband` | double | 0 | 以数据集单位计的迟滞量：激活的报警区间一直保持到数值离开它的幅度超过此值；绝不延迟严重程度升级。必须 >= 0；仅在大于 0 时写出。编辑器标签为“Alarm Deadband”（报警死区）。 |
| `alarmDelay` | double | 0 | 数值必须保持在 Warning 或 Critical 区间中达到该秒数后区间才告警；离开区间绝不延迟。必须在 0 到 3600 之间；仅在大于 0 时写出。编辑器标签为“Alarm Delay (s)”（报警延迟）。 |
| `fftSamples` | int | 256 | FFT 窗口大小（2 的幂，8 到 262144）。瀑布图会将其钳制为 65536。 |
| `fftWindow` | int | 5 | FFT 窗函数，同时应用于 FFT 频谱图和瀑布图：0 = Rectangular，1 = Bartlett，2 = Hann，3 = Hamming，4 = Blackman，5 = Blackman-Harris，6 = Nuttall，7 = Blackman-Nuttall，8 = Flat Top，9 = Welch，10 = Bartlett-Hann，11 = Bohman，12 = Cosine，13 = Lanczos，14 = Parzen。 |
| `fftSamplingRate` | int | 100 | FFT 采样率，单位 Hz。 |
| `fftMin` | double | 0 | 预期最低信号值；与 `fftMax` 配合，在 FFT 前将输入映射到 [-1, 1]。两者相等时回退到 `plotMin` / `plotMax`。这不是频率。 |
| `fftMax` | double | 0 | 预期最高信号值；见 `fftMin`。这不是频率。 |
| `fftMarkers` | array | 无 | 绘制在 FFT 频谱图和瀑布图上的频率标记。仅在非空时写出。 |
| `labels` | array | 无 | 数值到文本的映射表，条目格式为 `{"value": <integer>, "text": <string>}`。编辑器按钮“Labels”（标签）；见[项目编辑器](Project-Editor.md)。 |
| `labelsDefault` | string | "" | 对未列入任何 `labels` 条目的数值显示的文本；为空时显示数字。编辑器行“Any other”（其他值）。 |
| `xAxis` | int | -2 | X 轴来源：`-2` = 时间（默认），`-1` = 样本计数（X-Axis Source 下拉框中的 **Samples** 选项），或用于 XY 图的另一个数据集的 `uniqueId`。 |

## 仪表盘布局

控件是仪表盘画布上的窗口。拖动标题栏可移动位置，拖动边缘和角落可调整大小；可最小化到任务栏，或最大化以填满画布。右键单击画布可平铺窗口或设置壁纸。位置和大小通过 `widgetSettings` 按项目保存。关于动作（Actions）面板，参见[动作](Actions.md)。

大多数控件在顶部边缘带有一小排图标按钮工具栏，当控件大到足以容纳它时就会出现。每个控件工具栏上的每个按钮都列在[工具栏与按钮参考](Toolbar-Reference.md)中。

## 另请参阅

- [项目编辑器](Project-Editor.md)：如何在项目中配置控件。
- [工具栏与按钮参考](Toolbar-Reference.md)：每个控件工具栏以及整个应用中的每个按钮。
- [运行模式](Operation-Modes.md)：仪表盘模式与帧检测。
- [数据流](Data-Flow.md)：数据如何从驱动经过流水线到达控件。
