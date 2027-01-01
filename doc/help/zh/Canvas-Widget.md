# Canvas 控件（扩展功能）

水位传感器只打印一个数字，而内置控件里没有能画水箱的。Canvas 控件是仪表盘上的一块空白矩形，几行 JavaScript 就能用实时数值把它填满：水箱、自定义表盘、雷达。如果某个内置控件已经能展示你的数据，直接用内置控件即可。内置模板不需要写代码；自定义绘图只需要一点 JavaScript。

Canvas 属于扩展控件（扩展功能，SerialAgent 按开源路线图逐步实现）。（原名 Painter 控件；项目文件中的键名仍为 `"painter"`。）

下面是一个完整脚本。它画一根跟随第一个数值变化的条形。`paint` 每次屏幕刷新时运行，`ctx` 是绘图表面，`w` 和 `h` 是控件的像素尺寸。

```javascript
function paint(ctx, w, h) {
  ctx.fillStyle = theme.widget_base;
  ctx.fillRect(0, 0, w, h);

  if (datasets.length === 0) return;

  const ds = datasets[0];
  const v  = (ds.value - ds.min) / (ds.max - ds.min || 1);

  ctx.fillStyle = theme.widget_highlight;
  ctx.fillRect(8, h - v * (h - 16) - 8, w - 16, v * (h - 16));
}
```

## 向项目添加 Canvas 控件

Canvas 绘制的是数据集，而数据集来自项目的帧解析器。先从一个已经能显示 `Serial.println` 数值的项目开始（参见[快速上手](Getting-Started.md)和[帧解析器脚本](Frame-Parser.md)）。每个数值添加一个数据集：`Serial.println(level);` 需要一个，`Serial.print(a); Serial.print(','); Serial.println(b);` 需要两个。添加数据集的方法见[项目编辑器](Project-Editor.md)。

最快的开始方式是添加分组，点击**模板（Template）**，然后选择**Dial gauge（表盘）**或**Strip chart（滚动曲线）**。如果分组里的数据集少于模板要求的数量，Serial Studio 会询问是否按模板默认值补齐缺少的数据集。

1. 从主工具栏打开**项目编辑器**。
2. 在项目编辑器工具栏中，点击 **Canvas**。项目会添加一个标题为“Canvas Widget”的分组。
3. 向该分组添加数据集。脚本通过全局对象 `datasets` 读取它们。
4. 在树中选中该分组并点击**编辑代码（Edit Code）**，打开 **Canvas 控件代码编辑器**。
5. 点击**模板**加载一个内置模板。当分组中数据集太少时，会弹出**是否为该模板添加数据集？**提示。
6. 编辑脚本。更改会实时编译并重新加载。**Canvas 实时预览**对话框可在不连接设备的情况下显示效果。

## 脚本结构

Canvas 脚本定义 `paint()`（必需）、`onFrame()`（可选）以及可选的指针事件处理函数。`datasets[0]` 是分组中的第一个数据集，例如你的 Arduino 打印的第一个逗号分隔数值。`min` 和 `max` 是在项目编辑器中为该数据集设置的**最小值**和**最大值**；未设置时，脚本看到的是 `datasets` 一节所述的回退范围。时间限制见“时间限制”一节。

## 处理管线

一次仪表盘 tick 就是一次屏幕刷新：默认每秒 60 次，在[首选项](Preferences.md)的**绘图（Plotting）**选项卡中通过 **UI 刷新率（Hz）**设置（1 到 240）。携带数据的 tick 是指携带了新帧的 tick。每个 Canvas 控件绑定到项目中的一个分组。在每次 tick 上：

1. Serial Studio 用最新解析出的数值更新该分组的数据集。
2. 如果自上次 tick 以来有新数据到达，且脚本定义了 `onFrame()`，它会运行一次。把它用于历史缓冲区、峰值保持衰减和累加角度。
3. 只要控件可见，`paint(ctx, w, h)` 就会运行。`ctx` 是一个 Canvas2D 风格的上下文，使用与 HTML canvas 相同的绘图调用；`w` 和 `h` 是控件的像素尺寸。

`onFrame()` 在新数据到达时运行，而 `paint()` 在每次刷新时运行，因此无论数据速率是多少，控件都会按刷新率重绘。历史记录和计数器放在 `onFrame()` 里，绘图放在 `paint()` 里。

### `paint(ctx, w, h)`

只要控件可见，每次 tick 都会运行。调用前位图会被清空为透明，路径为空。所有其他上下文状态（`fillStyle`、`strokeStyle`、`font`、`globalAlpha`、变换、线型）都会从上一帧延续下来，因此请在 `paint()` 开头设置每一帧依赖的所有属性，或者把帧中途的修改包在成对的 `save()` / `restore()` 中。

目标定为每次调用不超过 10 ms。硬性限制见“时间限制”一节。

### `onFrame()`

可选。当脚本定义了它时，每个携带数据的 tick 调用一次，紧接在 `paint()` 之前。不带新数据的纯刷新 tick 不会调用它，因此必须每次刷新都推进的状态（比如扫描角度）不能放在这里。这类状态请在 `paint()` 中根据 `Date.now()` 推进。即使控件处于隐藏状态（例如位于另一个工作区标签页），`onFrame()` 仍会运行，因此历史缓冲区会继续填充，`deviceWrite()` / `actionFire()` 调用也仍会发出。而 `paint()` 只在控件可见时运行。

把 `onFrame()` 用于时域上的记账工作，例如向历史缓冲区推入样本、衰减峰值保持值或积分相位角。把这些逻辑移出 `paint()` 后，两个函数都更容易阅读和维护。

```javascript
const HISTORY = 256;
const trace   = [];

function onFrame() {
  if (datasets.length === 0) return;
  trace.push(datasets[0].value);
  if (trace.length > HISTORY) trace.shift();
}

function paint(ctx, w, h) {
  const ds = datasets[0];
  const span = (ds.max - ds.min) || 1;

  ctx.fillStyle = theme.widget_base;
  ctx.fillRect(0, 0, w, h);

  if (trace.length < 2) return;

  ctx.strokeStyle = theme.widget_highlight;
  ctx.lineWidth   = 2;
  ctx.beginPath();
  for (let i = 0; i < trace.length; ++i) {
    const x = (i / (HISTORY - 1)) * w;
    const y = h - ((trace[i] - ds.min) / span) * h;
    i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
  }
  ctx.stroke();
}
```

### 指针事件处理函数

脚本可以定义以下任意可选函数来响应鼠标。坐标以控件像素为单位。

| 处理函数 | 参数 | 触发时机 |
|----------|------|----------|
| `onPress(x, y, button)` | 位置、按键编号（1 左键，2 右键，4 中键） | 鼠标按键按下时。 |
| `onDrag(x, y, dx, dy)` | 位置、相对上一次事件的移动量 | 按住按键移动指针时。 |
| `onRelease(x, y)` | 位置 | 按键松开时。 |
| `onMove(x, y)` | 位置 | 指针悬停在控件上移动时。 |
| `onWheel(x, y, delta)` | 位置、带符号的滚轮格数（一格为 1；触控板给出小数） | 滚轮转动时。 |
| `onDoubleClick(x, y)` | 位置 | 双击时，适合复位类手势。 |

### 持久状态

声明在脚本顶部的变量（`const`、`let`、`var`）与控件同生命周期，在多次调用之间保留数值。以下情况状态会被重置：脚本重新编译（在编辑器中修改后）、用户切换明暗主题，或者控件被销毁（项目关闭、分组删除）。所以切换主题会清空历史缓冲区，而断开再重连会保留它们。

一个控件只有一套变量，它所有的数据集共享这套变量，这意味着顶部的 `let trace = []` 是所有数据集共用的同一个缓冲区。请改用按数据集索引区分的数组：

```javascript
const traces = [];
function onFrame() {
  while (traces.length < datasets.length) traces.push([]);
  for (let i = 0; i < datasets.length; ++i) {
    traces[i].push(datasets[i].value);
  }
}
```

## 全局对象

`paint()` 和 `onFrame()` 内可使用五个全局对象：`datasets`、`group`、`frame`、`theme` 和 `console`。控制函数列在“控制 API — deviceWrite() 与 actionFire()”一节中。

### `datasets`

分组数据集的类数组视图。`datasets.length` 返回数量，`datasets[i]` 返回第 i 个数据集。每个数据集是一个冻结对象，包含以下字段。它们是 getter，因此总是返回当前值。

| 字段 | 类型 | 说明 |
|------|------|------|
| `index` | number | 数据集在帧中的位置（不是 `frame.number`）。 |
| `uniqueId` | number | 跨项目编辑保持稳定的唯一 ID。 |
| `title` | string | 显示名称。 |
| `units` | string | 测量单位（`"degC"`、`"rpm"` 等）。 |
| `widget` | string | 数据集的控件类型（如果有），如 `"bar"`、`"gauge"`、`"compass"`、`"meter"`。 |
| `value` | number | 转换后的数值。数据集无效时为 `NaN`。 |
| `rawValue` | number | 转换前的数值。 |
| `text` | string | 转换后的字符串值。 |
| `rawText` | string | 转换前的字符串值。 |
| `min`, `max` | number | 有效量程。依次回退查找控件上下限、曲线上下限，再到 FFT 上下限。 |
| `widgetMin`, `widgetMax`, `plotMin`, `plotMax`, `fftMin`, `fftMax` | number | `min` / `max` 回退查找时使用的控件、曲线和 FFT 上下限。 |
| `alarmLow`, `alarmHigh` | number | 报警阈值。取自 `alarmBands`：第一个及最后一个 Warning 及以上级别的报警色带的下边缘与上边缘。不存在这类色带时为 `NaN`。 |
| `alarmBands` | object 数组 | 数据集的报警色带：`{min, max, severity, color, label, blink}`。`severity` 为 0=Info、1=OK、2=Warning、3=Critical。`alarmLow`/`alarmHigh` 是同一组数据的旧式视图。 |
| `ledHigh`, `hasPlot`, `hasFft` | number、boolean | LED 激活阈值，以及来自项目的曲线和 FFT 可视化标志。 |

`datasets` 通过 Proxy 实现。超出范围的索引返回 `undefined`；不能添加或删除条目。

### `group`

绑定到此 Canvas 的分组的元数据。

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | number | 分组 ID。 |
| `title` | string | 分组标题。 |
| `columns` | number | 为分组配置的列数。 |
| `sourceId` | number | 为该分组提供数据的数据源 ID（用于多数据源项目）。 |

### `frame`

上一次携带数据的 tick 的元数据。

| 字段 | 类型 | 说明 |
|------|------|------|
| `number` | number | 单调递增的帧计数器，从 1 开始。 |
| `timestampMs` | number | 自 Unix 纪元以来的墙上时钟毫秒时间戳。 |

这两个字段只在新数据到达时才推进；在纯刷新 tick 上，`paint()` 看到的是上一次的数值。在 `onFrame()` 中读取 `frame.timestampMs` 可获得与数据匹配的时间戳。对于必须在每次刷新都推进的动画，请在 `paint()` 中读取 `Date.now()`，否则它会在帧与帧之间冻结。

### `theme`

当前激活的调色板，每当用户切换主题时自动刷新。每个随附模板都从 `theme` 读取颜色，而不是硬编码十六进制色值。

| 字段 | 类型 | 说明 |
|------|------|------|
| `widget_base` | string | Canvas / 卡片背景。 |
| `widget_border` | string | 网格线、边框与描边。 |
| `alternate_base` | string | 卡片主体 / 内凹面板填充色。 |
| `widget_text` | string | 主要数值标签和标题。 |
| `placeholder_text` | string | 柔和的次要标签。 |
| `widget_highlight` | string | 主信号 / 数值颜色。 |
| `accent` | string | 次要强调色。 |
| `alarm` | string | 报警颜色。 |
| `widget_colors` | string 数组 | 按通道划分的调色板；用 `theme.widget_colors[i % theme.widget_colors.length]` 索引。 |

还存在其他调色板键（`text`、`window`、`mid`、`groupbox_background`、`groupbox_border`、`highlighted_text`、`pane_section_label` 等）。它们对应 QML 仪表盘控件绘制的调色板，但上面的字段已覆盖 Canvas 脚本的需要。`theme` 是一个普通对象且未被冻结，因此请避免修改它。切换主题会替换全局 `theme` 对象并重新编译脚本，从而重置脚本状态（见“持久状态”）。

### `console`

`console.log`、`console.info`、`console.debug`、`console.warn` 和 `console.error` 会输出到 Canvas 控件的日志，可在脚本编辑器中查看。每次调用的签名与浏览器控制台相同。`paint()` 里的 `console.log` 每个 tick 都会输出一行（默认刷新率下每秒 60 行）。开发时这很有用，但发布项目时请把它删掉。

## 控制 API — `deviceWrite()` 与 `actionFire()`

Canvas 脚本可以向设备回写数据，或触发项目中任何已有的[动作](Actions.md)：

```javascript
deviceWrite(data, sourceId?)     // -> { ok: true } | { ok: false, error: "..." }
actionFire(actionId)             // -> { ok: true } | { ok: false, error: "..." }
```

两者都是同步、发后即忘且从不抛异常的。`deviceWrite` 默认把 `sourceId` 设为 Canvas 控件所在分组的 `sourceId`；传入明确的 ID 可指向另一个数据源。

**重要提示：** `paint()` 按刷新率运行，默认每秒 60 次。在 `paint()` 中调用 `deviceWrite` 或 `actionFire` 会以每秒 60 次的频率向只想收到一次命令的设备写入。`onFrame()` 在每个携带数据的 tick 上最多运行一次（高速率下帧会合并批处理），在不含新数据的纯刷新 tick 上从不运行，因此请把这类调用移到 `onFrame()` 中，并只在状态变化时加以触发。`actionFire` 接受项目中已有动作的数字 ID（即下面的 `7`）：

```javascript
var alarmRaised = false;
function onFrame() {
  var high = datasets[0].value > 100;
  if (high && !alarmRaised) actionFire(7);   // existing "Alarm" action
  alarmRaised = high;
}
```

仪表盘辅助函数（`clearPlots()`、`setPlotPoints(n)`、`setTerminalVisible(bool)`、`setNotificationLogVisible(bool)`、`setClockVisible(bool)`、`setStopwatchVisible(bool)`、`setActiveWorkspace(idOrName)`）同样可用，返回结构同样是 `{ ok, error }`，同样遵循“仅在状态变化时触发一次”的建议。不要在 `paint()` 中调用它们。

跨解析器、转换和 Canvas 脚本共用的完整函数签名与失败模式，请参见[帧解析器脚本](Frame-Parser.md)。

## 远程仪表盘上的 Canvas 代码

在从另一实例镜像过来的仪表盘上（参见[远程仪表盘](Remote-Dashboard.md)），发布者的 Canvas 控件仍然会在查看端绘制，但它们的代码只能绘图。脚本运行在一个只绘图的受限环境中：`apiCall()`、`deviceWrite()`、`actionFire()` 和仪表盘辅助函数都会返回 `{ ok: false, error: "dryRun" }`，`console` 输出被丢弃，脚本所做的任何事情都不会触及查看端的设备、文件或进程。`datasets`、`group`、`frame`、`theme` 和 `ctx` 照常工作，因此 `paint()` 和 `onFrame()` 画出的图与在发布者端画出的相同。

## 绘图 API

上下文提供了一套由 Qt 的 QPainter 支撑的 Canvas2D 风格 API，绘制到离屏位图中。下面介绍常用的方法和属性。其他 Canvas2D 成员也已实现（`roundRect`、`arcTo`、`ellipse`、`transform` / `setTransform` / `getTransform`、`setLineDash` / `getLineDash`、`isPointInPath`、`isPointInStroke`、`measureText`、`globalCompositeOperation`、`miterLimit`、`lineDashOffset`、`shadow*` 属性以及图像平滑控制）。调用不存在的成员会抛出异常。

### 状态

不支持 CSS 的 `rgb()` 和 `rgba()` 字符串。要表示透明度，请使用 alpha 在前的十六进制形式（`"#80ff0000"` 表示 50% 的红色）。

| 属性 | 说明 |
|------|------|
| `fillStyle` | 颜色字符串：十六进制（`"#22c55e"`，或 alpha 字节在前的 `"#80ff0000"`）以及命名颜色。 |
| `strokeStyle` | 与 `fillStyle` 相同的语法。 |
| `lineWidth` | 像素宽度。 |
| `lineCap` | `"butt"`、`"round"`、`"square"`。 |
| `lineJoin` | `"miter"`、`"round"`、`"bevel"`。 |
| `font` | CSS 字体简写（`"bold 14px monospace"`、`"12px sans-serif"`）。 |
| `textAlign` | `"left"` / `"start"`、`"center"`、`"right"` / `"end"`。 |
| `textBaseline` | `"alphabetic"`、`"top"`、`"middle"`、`"bottom"`、`"hanging"`。 |
| `globalAlpha` | 0.0 到 1.0。 |

`save()` 和 `restore()` 将完整状态（包括当前变换矩阵）压栈和出栈。

支持渐变和图案对象。`createLinearGradient(x0, y0, x1, y1)`、`createRadialGradient(x0, y0, r0, x1, y1, r1)`、`createConicGradient(startRad, cx, cy)` 和 `createPattern(src, repetition)` 各自返回一个可赋给 `fillStyle` 或 `strokeStyle` 的句柄；渐变句柄通过 `addColorStop(offset, color)` 添加色标。渐变至少需要两个 `addColorStop()` 色标才能显示可见颜色；而图案的 `src` 如果落在图像沙箱之外，会解析为空白图块。随附模板偏好用纯色矩形或圆弧叠加来实现扁平外观，但当你想要平滑过渡时也完全可以使用渐变。

### 变换

`translate(x, y)`、`rotate(radians)`、`scale(sx, sy)`、`resetTransform()`。旋转角度以弧度为单位，从角度制转换请乘以 `* Math.PI / 180`。

### 路径

`beginPath()`、`closePath()`、`moveTo(x, y)`、`lineTo(x, y)`、`rect(x, y, w, h)`、`arc(x, y, r, startRad, endRad, counterClockwise=false)`、`quadraticCurveTo(cpx, cpy, x, y)`、`bezierCurveTo(c1x, c1y, c2x, c2y, x, y)`。用 `fill()`、`stroke()` 或 `clip()` 提交绘制。

`arc()` 之前需要先向圆弧起点做一次 `moveTo()`。底层实现映射到 `QPainterPath::arcTo`，它会用一条隐式直线把路径当前游标连到圆弧起点。如果漏掉 `moveTo`，游标位于原点 (0, 0)，这条弦就会成为路径的一部分。之后，`stroke()` 会把弦描出来，`fill()` 会把它包进填充区，`clip()` 则会从裁剪区域中削去一块楔形。

```javascript
ctx.beginPath();
ctx.moveTo(cx + Math.cos(startA) * r, cy + Math.sin(startA) * r);
ctx.arc(cx, cy, r, startA, endA);
ctx.stroke();
```

画整圆时，`moveTo(cx + r, cy)` 就够了。

像素坐标指向像素之间的边界。整数 Y 位置上的 1 像素线会被拆分到相邻两行，渲染成一条 2 像素宽的抗锯齿带。偏移 0.5 像素（`ctx.moveTo(x, y + 0.5)`）可以得到清晰锐利的线条。

### 直接形状

`fillRect(x, y, w, h)`、`strokeRect(x, y, w, h)`、`clearRect(x, y, w, h)`。它们绕过路径直接绘制，适合背景和网格。

### 文本

`fillText(text, x, y)`、`strokeText(text, x, y)`、`measureTextWidth(text)`、`measureText(text)`。遵循当前的 `font`、`textAlign` 和 `textBaseline`。`measureTextWidth` 返回纯数字形式的步进宽度（advance width）；`measureText` 返回一个度量对象，包含 `width`、`actualBoundingBoxAscent`、`actualBoundingBoxDescent`、`fontBoundingBoxAscent` 和 `fontBoundingBoxDescent`。居中文本优先使用 `textAlign = "center"`，不要靠测量宽度来对齐。

要把数值和单位标签并排摆放，请用数值自身的字体测量数值：

```javascript
ctx.font = "bold 18px sans-serif";
const valueW = ctx.measureTextWidth(value);
ctx.fillText(value, x, y);

ctx.fillStyle = theme.placeholder_text;
ctx.font      = "10px sans-serif";
ctx.fillText(units, x + valueW + 6, y);
```

### 图像

`drawImage(src, x, y)` 和 `drawImageScaled(src, x, y, w, h)`。`src` 字符串会在沙箱中解析：接受 `qrc:/` 资源以及项目文件所在目录内的路径。其他路径会被拒绝，而被拒绝的路径会被静默跳过：既不绘制任何东西，也不抛出异常。

```javascript
ctx.drawImage("logo.png", 12, 12);                                // relative to the project
ctx.drawImage("qrc:/iconpacks/fine-line/widgets/48/painter.svg",  // bundled resource
              0, 0);
```

## 内置模板

Serial Studio 随附 18 个模板，可从代码编辑器中的**模板（Template）**按钮加载。每个模板都通过全局对象 `theme` 取色绘制。仪器风格的模板（示波器、雷达扫描、人工地平仪）会在同一卡片外框内使用带扫描网格的内凹屏幕。

| 模板 | 所需数据集数 | 绘制内容 |
|------|--------------|----------|
| 默认模板（Default template） | 3 (X, Y, Z) | 带平面投影点和 Z 轴条形的位置指示器。 |
| 音频 VU 表（Audio VU meter） | 1+ | 每通道 VU 条形带峰值标记，支持任意通道数。 |
| 峰值保持条形图（Bars with peak hold） | 1+ | 带衰减峰值保持线的垂直条形图。 |
| 时钟表盘（Clock face） | 0 或 1（秒数值） | 由数据集数值驱动的模拟时钟；没有数据集时回退到墙上时钟时间。 |
| 表盘（Dial gauge） | 1 | 带指针的单弧形仪表。 |
| 热力图（Heatmap） | N | 颜色映射网格，每个数据集对应一格。 |
| 人工地平仪（Artificial horizon） | 2（俯仰 pitch、横滚 roll） | 航空姿态指示器。 |
| LED 矩阵（LED matrix） | N | 由每行数值驱动的离散 LED 网格。 |
| 示波器（Oscilloscope） | 1+ | 荧光屏风格曲线配 CRT 背景。 |
| 极坐标图（Polar plot） | 每条曲线 2 个（角度、幅值） | 多曲线极坐标图。 |
| 进度环（Progress rings） | 1+ | 同心圆环仪表。 |
| 雷达扫描（Radar sweep） | 每个目标 2 个（方位 az、距离 range） | 带目标光点的扫描雷达 PPI。 |
| 七段数码管（7-segment display） | 1+ | 分段式数字读数。 |
| 迷你曲线网格（Sparkline grid） | N | 每个数据集一张迷你折线图。 |
| 状态网格（Status grid） | 1+ | 带数值与颜色编码状态的瓦片网格。 |
| 滚动曲线（Strip chart） | 1+ | 多曲线滚动折线图。 |
| 向量场（Vector field） | 每个向量 2 个（Vx、Vy） | 网格上的向量箭头。 |
| XY 示波器 / 李萨如（XY scope (Lissajous)） | 每对 2 个 | XY 模式示波器。 |

N 表示任意数量的数据集，模板会自适应分组大小。1+ 表示至少一个。模板以普通 `.js` 文件形式存放在 `app/rcc/scripts/painter/` 下。

## 布局技巧

引擎并不强制执行下面任何一条，但遵循它们能让自定义控件看起来像内置控件一样精致。

用一张带柔和阴影和 1 像素边框的卡片容纳内容。`strokeRect` 上的 0.5 像素偏移能让描边精确对齐到单个像素列。

```javascript
ctx.fillStyle = theme.widget_base;
ctx.fillRect(0, 0, w, h);

const pad = 14;
ctx.fillStyle = theme.widget_border;      // shadow
ctx.fillRect(pad + 1, pad + 2, w - pad * 2, h - pad * 2);
ctx.fillStyle = theme.alternate_base;     // card body
ctx.fillRect(pad, pad, w - pad * 2, h - pad * 2);
ctx.strokeStyle = theme.widget_border;
ctx.lineWidth = 1;
ctx.strokeRect(pad + 0.5, pad + 0.5, w - pad * 2 - 1, h - pad * 2 - 1);
```

尺寸根据可用区域计算。先算出可用宽高，把内容适配到较短的那一边，并水平居中。像 `cy = h * 0.55` 这种固定比例只适配一种宽高比，换种比例就会错位。

```javascript
const labelH = 36;                          // reserved for bottom labels
const margin = 12;
const availW = w - margin * 2;
const availH = h - margin * 2 - labelH;
const r      = Math.max(8, Math.min(availW, availH) * 0.5 - 8);
const cx     = w / 2;
const cy     = margin + r + 8;
```

## 示例

### 带报警变色的液位水箱

当数值接近量程顶部时，填充色从高亮色切换为强调色；一旦数值达到数据集的 `alarmHigh`，则切换为报警色。

```javascript
function paint(ctx, w, h) {
  ctx.fillStyle = theme.widget_base;
  ctx.fillRect(0, 0, w, h);

  if (datasets.length === 0) return;

  const ds   = datasets[0];
  const v    = Number.isFinite(ds.value) ? ds.value : ds.min;
  const span = (ds.max - ds.min) || 1;
  const norm = Math.max(0, Math.min(1, (v - ds.min) / span));

  let color = theme.widget_highlight;
  if (Number.isFinite(ds.alarmHigh) && v >= ds.alarmHigh) color = theme.alarm;
  else if (norm > 0.85) color = theme.accent;

  const pad = 16;
  const th  = h - pad * 2 - 24;
  ctx.fillStyle = theme.alternate_base;
  ctx.fillRect(pad, pad, w - pad * 2, th);

  ctx.fillStyle = color;
  ctx.fillRect(pad, pad + th * (1 - norm), w - pad * 2, th * norm);

  ctx.fillStyle    = theme.widget_text;
  ctx.font         = "bold 16px sans-serif";
  ctx.textAlign    = "center";
  ctx.textBaseline = "alphabetic";
  ctx.fillText(v.toFixed(1) + " " + (ds.units || ""), w / 2, h - 8);
}
```

### 极坐标目标指示器

两个数据集：角度制的方位角，以及 0..1 范围内的距离，在极坐标网格上绘成一个标记点。每个 `arc()` 前面都先有一次指向圆弧起点的 `moveTo()`。

```javascript
function paint(ctx, w, h) {
  ctx.fillStyle = theme.widget_base;
  ctx.fillRect(0, 0, w, h);

  if (datasets.length < 2) return;

  const cx = w / 2;
  const cy = h / 2;
  const r  = Math.min(w, h) * 0.42;

  // Concentric range rings.
  ctx.strokeStyle = theme.widget_border;
  ctx.lineWidth   = 1;
  for (let i = 1; i <= 4; ++i) {
    const rr = (r * i) / 4;
    ctx.beginPath();
    ctx.moveTo(cx + rr, cy);
    ctx.arc(cx, cy, rr, 0, Math.PI * 2);
    ctx.stroke();
  }

  // Bearing spokes every 30 degrees.
  ctx.strokeStyle = theme.widget_border;
  for (let deg = 0; deg < 360; deg += 30) {
    const a = (deg - 90) * Math.PI / 180;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(a) * r, cy + Math.sin(a) * r);
    ctx.stroke();
  }

  // Marker.
  const bearing = datasets[0].value;
  const range   = Math.max(0, Math.min(1, datasets[1].value));
  const a       = (bearing - 90) * Math.PI / 180;
  const x       = cx + Math.cos(a) * r * range;
  const y       = cy + Math.sin(a) * r * range;

  ctx.fillStyle = theme.widget_highlight;
  ctx.beginPath();
  ctx.moveTo(x + 6, y);
  ctx.arc(x, y, 6, 0, Math.PI * 2);
  ctx.fill();

  // Readout.
  ctx.fillStyle    = theme.widget_text;
  ctx.font         = "bold 12px sans-serif";
  ctx.textAlign    = "center";
  ctx.textBaseline = "alphabetic";
  ctx.fillText(bearing.toFixed(0) + "°  /  " + (range * 100).toFixed(0) + "%",
               cx, h - 10);
  ctx.textAlign = "start";
}
```

## 性能

对于中等复杂度的场景——每帧几百条线段、几百个填充形状和大约十个文本标签——Canvas 管线的目标是跟上仪表盘刷新率（默认 60 Hz）。

### 时间限制

| 限制 | 适用对象 | 超出后结果 |
|------|----------|------------|
| 10 ms | `paint()` | 目标参考值，不强制执行。 |
| 30 ms | `paint()`，连续两次 tick | 控件旁会显示消息 `warning: paint() took N ms (>30 ms budget)`，每次脚本编译只显示一次。 |
| 250 ms | `paint()`、`onFrame()` 及初始编译，每次调用 | 该次调用被中止，控件停止更新并显示错误。见“控件只渲染一次然后卡住”。 |

绘制变慢的常见原因：

- **在绘制路径上分配内存。** 用 `for (const ds of datasets)` 遍历没问题。而 `datasets.map(d => d.value)` 每帧都会分配一个新数组。紧凑循环里的 `ds.title.toUpperCase()` 也一样。如果开销不小，把这类工作移到 `onFrame()` 并缓存结果。
- **每次标签都调用 `measureTextWidth()`。** 每次调用都会真正进入 Qt 做文本度量。固定标签的宽度在编译时测量一次并缓存起来。
- **每个点调用一次 `stroke()`。** 一次 `beginPath()` 后接多次 `lineTo()` 再执行一次 `stroke()` 只是一次路径描边调用。而每个点都执行 `beginPath()`、`lineTo()`、`stroke()` 就是 N 次调用。
- **每帧从磁盘 `drawImage`。** `drawImage` 每次调用都会从磁盘重新加载图像，没有内部缓存，因此每帧读盘并不免费。请预先解析为 `qrc:/` 路径，或者在脚本顶部只读一次图像并复用它。

## 常见错误

### 控件只渲染一次然后卡住

`paint()` 或 `onFrame()` 抛出了异常。控件停止更新并在旁边显示错误信息。常见原因：分组为空时索引 `datasets[0]`；当 `ds.max - ds.min` 两者都为零时做除法；对 `undefined` 调用 `.toFixed()`。单次调用超过 250 ms 限制也会让控件以同样方式停止。

### 一条斜线穿过圆弧

`arc()` 前面没有 `moveTo()` 会从 (0, 0) 画一条弦过去。加上 `moveTo()`；见“路径”一节。

### 渐变或图案填充什么都不显示

句柄必须在绘图前赋给 `fillStyle` 或 `strokeStyle`，而且渐变需要两个色标。见“状态”一节。

### 线条看起来发虚

整数坐标上的 1 像素线会渲染成 2 像素宽的带。把它偏移 0.5 像素；见“路径”一节。

### 颜色与设置的不一致

上下文状态会在多次 `paint()` 调用之间延续。如果上一帧结束时是 `globalAlpha = 0.5`，下一帧开始时仍是这个值。见 `paint(ctx, w, h)` 一节。

### 状态在通道之间串扰

顶部的 `let trace = []` 被所有数据集共享。见“持久状态”一节。

### `drawImage` 什么都不显示

位于 `qrc:/` 和项目文件目录之外的路径会被静默跳过。见“图像”一节。

## 另请参阅

- [控件参考](Widget-Reference.md)：内置仪表盘控件的完整列表。
- [帧解析器脚本](Frame-Parser.md)：数据处理管线接收端的 JavaScript 引擎。
- [输出控件](Output-Controls.md)：向设备发送数据的用户脚本控件。
- [数据集数值转换](Dataset-Transforms.md)：用于校准和过滤的单数据集脚本。
- [项目编辑器](Project-Editor.md)：向项目添加分组、数据集和 Canvas 控件。
- [首选项](Preferences.md)：UI 刷新率设置。
