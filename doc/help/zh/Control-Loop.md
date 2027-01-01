# 控制循环（setup / loop）

你的 Arduino 只有收到你发来的 `READ` 后才打印一次读数。无需修改固件，控制循环就能替你发送：

```javascript
function loop() {
  io.writeData("READ\r\n", SerialStudio.Text);   // the host-side Serial.println("READ")
  delay(500);                                    // twice a second
}
```

`io.writeData` 把字节 `READ` 加上 CR LF 发送到当前打开的连接，回复会像其他数据一样通过[帧解析器](Frame-Parser.md)返回。要试一试，把脚本粘贴到项目编辑器的**项目脚本 > 控制循环**中，然后连接设备。

控制循环是一段最多包含三个函数的脚本，由 SerialAgent 在连接生命周期内调用。`setup()` 在设备连接后运行一次；`loop()` 在保持连接期间反复运行；可选的 `onConnect()` 在连接即将打开之前运行一次。借助它们，你可以发送唤醒握手、按定时器发送命令、发送保活包，或对设备打印的内容做出反应。

控制循环本身是开源功能，脚本内部不做任何授权检查。脚本可调用的三类能力属于扩展功能（SerialAgent 按开源路线图逐步实现）：`notify*()` 通知函数、变量表，以及由 `ensureDashboard()` 创建瀑布图、3D 曲线图或图像控件，参见功能对比。

它以前叫控制脚本（Control Script），API 保留了旧名称（`controlScript.*` 命令）。

它用于自动化一台你**已经配置好并已连接**的设备。它不是用来创建或连接设备的地方，请先在设备设置面板中选择连接方式、设备及其参数。

一个项目有一个控制循环。如果项目有多个设备，与设备通信的调用接受可选参数 `{ sourceId: n }`，默认是数据源 0。

适用场景：

- 设备需要一串命令序列才开始输出数据流（许多 BLE 探头和实验室仪器只有在收到“开始测量”握手后才会上报数据）。
- 你想按定时器轮询设备：读取 Modbus 寄存器、发送 `AT` 查询、请求下一个样本。
- 设备需要周期性保活信号保持唤醒。
- 仪表盘应根据设备发送的内容自动构建（见下文自构建仪表盘）。

## 在哪里配置

打开项目编辑器，在左侧树中选择**项目脚本 > 控制循环**。它位于两个转换库旁边，选中后会打开一个代码编辑器。

```
Project
├─ Project Scripts
│   ├─ Control Loop        <-- here
│   ├─ Lua Library
│   └─ JavaScript Library
├─ Actions
├─ Device 1 (Bluetooth LE)
├─ Groups
└─ ...
```

编辑器工具栏的布局与帧解析器编辑器相同。**重置（Reset）**加载入门模板，**打开（Open）**导入 `.js` 文件。之后是常规的撤销 / 重做 / 剪贴板操作。**帮助（Help）**打开本页。**验证（Validate）**只编译脚本而不运行它，报告第一个语法错误，或确认脚本无误。错误显示在编辑器下方的横幅中。

控制循环只在加载了项目文件且设备已连接时运行。它在快速绘图或仅控制台模式下不运行，在打开 CSV、MDF4 或会话文件进行回放时也不运行。

## 生命周期函数

```javascript
function onConnect() {
  // Optional. Runs once, just BEFORE the connection opens.
}

function setup() {
  // Runs once, right AFTER the device connects.
}

function loop() {
  // Runs repeatedly while the device stays connected. Pace it with delay().
}
```

定义 `setup()`、`loop()` 或两者都定义。如果设备在一次握手后自行输出数据流，只需要 `setup()`。必须轮询的设备则需要 `loop()`。`onConnect()` 是可选的，不能单独存在：既没有 `setup()` 也没有 `loop()` 的脚本会报错“Script must define setup() and/or loop().”。每次新建连接脚本都会重新启动，因此每次重连 `setup()` 都会再次运行。

每次调用 `setup()` 和 `loop()` 必须在 2000 ms 内返回，`onConnect()` 也有独立的 2000 ms 限制。超时会让脚本停止，并在编辑器状态栏显示 `Control script loop() exceeded 2000 ms budget; stopped.`（`setup()` 的超时消息为 `Control script setup() exceeded 2000 ms budget.`）。一旦停止，脚本直到下一次连接前都不会重启。花在 `delay()` 中的时间不计入该限额。

文件中声明的顶层变量在 `loop()` 各次迭代之间保持。这样脚本可以在各个节拍之间维护计数器、缓冲区或小型状态机：

```javascript
var tick = 0;

function loop() {
  tick += 1;
  // ... use tick ...
}
```

只有在极少数情况下才需要 `onConnect()`，例如必须在 SerialAgent 打开连接之前先启动某个辅助进程；见下文启动辅助进程：system API。

### 用 delay() 控制 loop() 节奏

像在 Arduino 草图中一样，在 `loop()` 末尾调用 `delay(ms)`。不加它时，`loop()` 会在每次返回后 1 ms 再次被排入队列。其中的每一次 I/O、表或仪表盘调用都要跨线程到 GUI 线程，因此不加节制的循环如果每轮都写入数据，会让界面变得卡顿。

`delay(ms)` 只阻塞脚本自己的工作线程，绝不会阻塞仪表盘或帧解析。取值被限制在 0 到 3,600,000 ms（一小时）之间。当 `delay()` 返回时，2000 ms 计时重新开始。

## 与设备对话：SerialStudio SDK

每个脚本运行时都加载了 `SerialStudio` SDK。SDK 是封装在 Serial Studio I/O API 之上的一组带命名空间的函数。你用位置参数直接调用它们，编辑器会在自动补全中提供提示。

```javascript
io.writeData("READ\r\n", SerialStudio.Text);          // send text
io.ble.writeCharacteristic("fff1", "5600030C", SerialStudio.Hex);  // send hex bytes
var status = io.getStatus();                           // read connection state
```

规则：

- 函数采用点分隔的命名空间：`io.writeData`、`io.ble.writeCharacteristic`、`io.connect`、`controlScript.getStatus`。
- 必填参数按位置传入。可选参数（如有）放在末尾的对象中。
- 字节负载参数在末尾附带一个**编码**参数：`SerialStudio.Hex`、`SerialStudio.Text` 或 `SerialStudio.Base64`。你直接传十六进制或文本即可，绝不要手动编码，因为 base64 转换由 SDK 完成。
- 每个命名空间调用（`io.*`、`project.*`、`system.*`）返回 `{ ok, result, error, errorCode }`；失败时 `ok` 为 `false`。`newFrame()`、`tableGet()` 和 `delay()` 等辅助函数返回普通值。

```javascript
var r = io.writeData("READ\r\n", SerialStudio.Text);
if (!r.ok)
  console.log("Write failed: " + r.error);
```

你用 `console.log()` 打印的任何内容都会进入控制台面板（如果你从终端启动了 SerialAgent，也会输出到该终端）。

控制循环最常用的 I/O 调用如下：

- `io.writeData(data, encoding)`：向当前活动连接写入字节（任意总线）。
- `io.ble.selectServiceByUuid(uuid)`：选择 BLE 服务（例如 `"fff0"`）。
- `io.ble.setNotifyCharacteristic(uuid)`：订阅传入通知的特征值（例如 `"fff2"`）。
- `io.ble.writeCharacteristic(uuid, data, encoding)`：写入指定的 BLE 特征值（例如 `"fff1"`），与通知特征值相互独立。
- `io.getStatus()`：返回 `{ isConnected, paused, ... }` 以及总线类型、链路状态和每个数据源一项的条目。

## 示例

### 1. 周期性保活

有些设备空闲时会断开连接。下面这个循环每秒发送一个心跳字节。

```javascript
function loop() {
  io.writeData("00", SerialStudio.Hex);   // single 0x00 byte
  delay(1000);
}
```

### 2. 需要间隔的初始化命令

如果设备要求各初始化命令之间留出间隔，就在 `setup()` 内把 `delay()` 放在它们之间。

```javascript
function setup() {
  var cmds = ["BEGIN\n", "MODE 1\n", "START\n"];
  for (var i = 0; i < cmds.length; ++i) {
    io.writeData(cmds[i], SerialStudio.Text);
    delay(250);
  }
}
```

### 3. 仅在链路正常时写入

`loop()` 只在设备已连接时运行，但链路可能在两次节拍之间断开或被暂停。写入前检查 `io.getStatus()`，链路断开时跳过本轮。

```javascript
function loop() {
  var status = io.getStatus();
  if (!status.ok || !status.result.isConnected)
    return;

  io.writeData("POLL", SerialStudio.Text);
  delay(500);
}
```

### 4. BLE 唤醒握手

许多 BLE 设备暴露一个服务（这里是 `FFF0`），带有分开的写特征值（`FFF1`）和通知特征值（`FFF2`），只有写入一串命令后才开始输出数据流。你在 BLE 数据源上选择服务和通知特征值，它们随项目保存。驱动在连接时完成挂载，控制循环只剩一项工作：写入使能序列。此后读数会像其他数据一样通过帧解析器到达。

```javascript
function setup() {
  var cmds = ["0102030405", "0607080900", "0A0B0C0D0E"];
  for (var i = 0; i < cmds.length; ++i) {
    var r = io.ble.writeCharacteristic("fff1", cmds[i], SerialStudio.Hex);
    if (!r.ok)
      console.log("Handshake step " + i + " failed: " + r.error);
  }
}
```

特征值 UUID 是普通字符串，负载是用 `SerialStudio.Hex` 标注的十六进制字符串。不要把参数包在对象里，也不要手动编码 base64。对于二进制 BLE 设备，把数据源的解码器设为**二进制（原始字节）**并设为**无分隔符（整块）**，使帧解析器把每次通知作为字节值数组接收；读取字节和解码浮点数的方法见[帧解析器参考](Frame-Parser.md)。

### 5. 重新拉起串口设备（高级）

这个用法只针对需要特殊启动序列的 UART 设备。带有[连接序列](Drivers-UART.md)的 UART 数据源在每次连接时都会执行该序列，且在 `setup()` 之前。但设备可能在端口保持打开的情况下自行复位，例如电源电压跌落时，随后就陷入静默直到被重新拉起。下面的循环监视帧龄，并在已打开的端口上重新运行该序列。如果设备只需要 BREAK 复位，单独用 `io.uart.sendBreak(55)` 就够了。

```javascript
function loop() {
  var latest = io.getLatestFrame();
  if (latest.ok && latest.result.hasData && latest.result.ageMs > 3000) {
    var r = io.uart.runSequence();
    if (!r.ok)
      console.log("Re-run refused: " + r.error);

    delay(5000);
    return;
  }

  delay(500);
}
```

`io.uart.runSequence()` 在序列开始运行后立即返回，因此从不占用那 2000 ms 限额。序列的执行结果会在控制台报告。在再次检查之前，用一个长于序列时间预算的 `delay()` 给它留出执行时间。`io.uart.runSequence()` 和 `io.uart.sendBreak()` 各自接受可选的 `{ sourceId: n }`，用于第一个设备（数据源 0）以外的其他设备。

### 6. 自构建仪表盘

本例使用 `newFrame()` 和 `ensureDashboard()`，两者都在下文“读取数据：观察、判断、行动”中说明。假设一台记录仪输出数量不定的逗号分隔通道。脚本为每个通道创建一个带曲线的数据集，在该通道第一次出现时创建。它不会改动已有的控件，因此可以一直运行下去。

```javascript
function loop() {
  var f = newFrame();
  if (!f) { delay(100); return; }

  var spec = { title: "Telemetry", widget: "multiplot", datasets: [] };
  for (var i = 0; i < f.values.length; ++i)
    spec.datasets.push({ title: "Channel " + (i + 1), index: i + 1, plot: true });

  ensureDashboard([spec]);
  delay(100);
}
```

## 读取数据：观察、判断、行动

控制循环也能读取设备发来的内容并采取行动。你**观察（see）**最新数据，用纯 JavaScript **判断（decide）**，再通过 SDK **行动（act）**。

```javascript
function loop() {
  var f = newFrame();
  if (f && f.values[0] > 80)
    io.writeData("FAN ON\n", SerialStudio.Text);

  delay(200);
}
```

- **观察**：`newFrame()` 返回从设备收到的最新一帧；如果自上次调用以来没有新帧到达，则返回 `null`。连接的第一帧到来之前也返回 `null`，因此读取 `values` 前要先判空。`newFrame(sourceId)` 接受可选的数据源参数，但 SDK 为所有数据源只记一个序列号。要么每个脚本只轮询单个数据源，要么用 `io.getLatestFrame({ sourceId })` 自己比较 `f.sequence`。
- **判断**：纯 JavaScript。比较、计数、分支。顶层变量在 `loop()` 调用之间保持。
- **行动**：向设备写入（`io.writeData`）、发布通知，或重塑仪表盘（用 `ensureDashboard()` 或任何 `project.*` 调用）。

帧对象包含以下字段：

| 字段 | 含义 |
|-------|---------|
| `text` | 原始负载。 |
| `values` | 解析器提取出的数值，按解析器顺序排列。当解析器尚未为本帧产出通道时为空数组，因此用下标访问前先检查 `values.length`。 |
| `sourceId` | 帧来自哪个设备。 |
| `timestampMs` | 一个只增不减的毫秒时钟。用它计算帧间差值；它不是墙上时钟时间。 |
| `ageMs` | 自该帧被捕获以来经过的毫秒数。 |
| `sequence` | 每帧递增一次的数字。 |

即使还没有数据集读取这些原始通道，`newFrame()` 也会返回它们。这正是检测新通道并为它创建控件所需要的。（`dashboard.getData()` 只返回已经映射到数据集的数据。）底层原始命令是 `io.getLatestFrame`，它还接受 `{ encoding: "base64" }` 用于二进制负载。任何轮询循环都要用 `delay()` 控制节奏。做通道检测时，50-250 ms 就足够了。

接下来三部分属于高级内容。变量表、刷新与节拍调用以及看门狗，对自行计算数值的脚本很重要。如果你的设备流式发送真实数据，可以直接跳到下文 ensureDashboard() 一节。

### 变量表：tableGet() / tableSet()

控制循环可以读写帧解析器和数据集转换使用的同一批表变量（见[变量](Variables.md)；变量属于扩展功能，SerialAgent 按开源路线图逐步实现）。`tableGet(table, variable)` 返回当前运行时值，表或变量不存在时返回 `undefined`，因此 `tableGet(t, r) || fallback` 这种写法可行。`tableSet(table, variable, value)` 写入一个值。两者都封送到 GUI 线程执行，每次调用都要付出一次线程往返的代价。每轮 `loop()` 把你需要的值一次读好，不要放在紧凑的内层循环里反复读。

### refreshDashboard() 与 dashboardTick()

数据集转换只在帧到达时重新运行。假设设备静默时你的脚本写入了变量表（例如通信丢失看门狗把传感器标记为无效）。仪表盘会一直显示上次渲染的数值，直到下一帧到来。两个调用填补这个空档，它们的区别在于结果是否被导出：

- **`refreshDashboard()` 只刷新视图。** 它用最近收到的数值重新运行每个数据集的转换并重新发布到仪表盘。不会追加到 CSV/MDF4/历史记录/MQTT。只想要视觉刷新、不想要导出时使用它。
- **`dashboardTick()` 既渲染又导出。** 它运行同一套转换流程，还会把合成帧通过导出分发链发布出去。这让由脚本（表驱动）控制的仿真能像真实设备数据一样被记录到 CSV/MDF4/历史记录/MQTT。如果还没有收到任何设备帧，它会先播种帧结构，因此从第一次 `loop()` 起就能工作。导出仍以已启用某个导出目标为前提。

> **如何选择，以及解析器的角色。**
>
> | 数值由谁写入 | 从脚本调用 | `parse()` 返回 |
> |---------------------|----------------------|-------------------|
> | 脚本写表；设备静默或是虚拟数据源 | `dashboardTick()` | 空列表 `[]` 或 `{}`，使解析器不导出任何帧 |
> | `parse()` 写表；真实帧持续到达 | 无需额外调用 | 正常帧，例如 `[23.5, 1013]` |
>
> 绝不要两者同时做。如果 `parse()` 返回非空帧，而脚本又调用 `dashboardTick()`，每个值都会被导出两次，而且两条路径会在导出记录里互相竞争。把 `refreshDashboard()` 留给你明确*不想*导出的刷新。

### 数据过期看门狗

有了 `ageMs`，写一个通信丢失看门狗只需很短代码。你不需要混用不同时钟，解析器也不用做时间戳记账。在变量表里标记故障状态，再用 `refreshDashboard()` 不等帧到达就把它渲染出来：

```javascript
var commLost = false;

function loop() {
  var r = io.getLatestFrame();
  var stale = r.ok && r.result.hasData && r.result.ageMs > 1000;

  if (stale && !commLost) {
    commLost = true;
    tableSet("BRD-1", "boot_selftest", 0xCC);  // project-specific: this project's transforms treat 0xCC as comm loss
    refreshDashboard();
    notifyCritical("Watchdog", "No frames for " + r.result.ageMs + " ms");
  } else if (!stale && commLost) {
    commLost = false;
    notifyInfo("Watchdog", "Communication restored");
  }

  delay(100);
}
```

`notifyInfo()`、`notifyWarning()` 和 `notifyCritical()` 属于扩展功能（SerialAgent 按开源路线图逐步实现）。若当前环境未实现这些通知接口，调用会抛出错误；在未实现通知扩展的环境下运行本例时，请去掉两处 notify 调用。

### ensureDashboard(spec)：声明式控件

`ensureDashboard(spec)` 让所描述的仪表盘存在。你说明自己想要什么，它只创建缺失的部分，绝不修改已经存在的东西。最后一次满足的 spec 会被记住，因此每轮 `loop()` 用同一个 spec 调用它是零开销的，你也不需要自己写状态记账：

```javascript
ensureDashboard([
  {
    title: "Telemetry",            // group, matched by title
    widget: "multiplot",           // datagrid | multiplot | gps | none | ...
    datasets: [
      { title: "Temperature", index: 1, plot: true, units: "C" },
      { title: "Pressure",    index: 2, plot: true, gauge: true }
    ]
  }
]);
```

- 分组按 `title` 匹配，数据集按其在组内解析器输出中的 `index` 匹配。`index` 是数值在解析器输出中的位置（从 1 开始），与数据集的**帧索引**相同。如果你在项目编辑器中重命名了自动生成的分组，脚本就找不到它，并会按原名称重新创建一个。请把 spec 视为项目自动生成部分的事实来源。
- 数据集标志映射到控件：`plot`、`fft`、`bar`、`gauge`、`compass`、`waterfall`（也可以传原始的 `options` 位掩码，请求 LED 也用这个办法）。`waterfall` 属于扩展功能。
- 分组 `widget` 接受 `datagrid`、`accelerometer`、`gyroscope`、`gps`、`multiplot`、`none`、`plot3d`、`image`、`painter`、`webview`、`barpanel` 或 `ledpanel`。`plot3d` 和 `image` 属于扩展功能；在支持它们的扩展未启用的构建中，`plot3d` 分组会渲染为标题为“*(title)* (Fallback)”的多曲线图。见功能对比。
- 创建的分组和数据集是对项目的真实修改。它们会像在项目编辑器中做的改动一样随项目保存，下次打开项目时脚本搭建的仪表盘仍然在那里。

## 启动辅助进程：system.* API

控制循环可以启动一个辅助程序，并让 SerialAgent 管理它的生命周期。示例项目就是这样启动它们的 Python 数据生成器的：你点击**连接**，生成器就跑起来了，不用在终端敲任何命令。示例项目在第一次点击工具栏的**示例（Examples）**按钮时下载，需要联网。这些调用位于 `system.` 命名空间下，对进程内脚本（包括控制循环）可用。出于安全考虑，网络 API 会拒绝 `system.exec`、`system.kill` 和 `system.runningProcesses`；`system.projectDir` 在所有地方都允许。

- `system.projectDir()`：返回已加载项目的 `{ directory, filePath, fileName }`。用 `directory` 拼出与 `.ssproj` 文件放在同一目录下的脚本路径。
- `system.exec(program, { args, workingDir })`：启动 `program`，可带可选的 `args`（数组）和 `workingDir`（默认是项目目录）。返回 `{ processId }`。
- `system.kill(processId)`：停止一个已启动的进程。
- `system.runningProcesses()`：列出 SerialAgent 当前正在管理的进程。

设备断开连接、项目切换以及应用退出时，SerialAgent 会停止它启动的每一个进程，因此辅助进程绝不会在你用完后残留。

当项目脚本第一次请求运行某个程序时，SerialAgent 会弹窗列出程序名和参数，询问是否允许该项目的脚本启动程序。在你回答之前，`system.exec` 返回 `ok: false` 并带 `errorCode: "CONSENT_REQUIRED"`。

- **是**：控制循环重新启动，使 `setup()` 在权限就位后再次运行，并且这个回答会按项目文件记住。在获得允许后，从 `onConnect()` 发起的启动还需要再点一次**连接**。
- **否**：在你重启 SerialAgent 之前，启动一直被拒绝。
- **未保存的项目**：SerialAgent 每次会话只问一次，不记住回答。

打开你不信任的项目时请牢记这一点：控制循环以你的用户账户权限运行。无界面运行无法显示提示框；设置环境变量 `SERIAL_STUDIO_API_AUTO_CONSENT=1` 可为该进程授予许可。

程序名按跨平台方式解析。单独的 `"python3"` 或 `"python"` 会在系统 `PATH` 以及 GUI 应用通常看不到的常见安装位置（Homebrew、pyenv 和用户本地目录）中查找，因此实际运行的解释器是你安装了依赖包的那个。SerialAgent 会捕获所启动程序的标准输出和标准错误并写入控制台，打上进程 ID 标签。要看辅助程序打印了什么，就去那里找。

典型的启动器把 `system.projectDir()` 和 `system.exec()` 搭配使用，先试 `python3`，失败再回退到 `python`：

```javascript
function startHelper() {
  var dir = system.projectDir();
  if (!dir.ok)
    return;

  var script = dir.result.directory + "/generator.py";
  var r = system.exec("python3", { args: ["-u", script], workingDir: dir.result.directory });
  if (!r.ok)
    r = system.exec("python", { args: ["-u", script], workingDir: dir.result.directory });
}
```

启动 Python 时，如上例所示传入 `-u`。这样输出不带缓冲，会一行接一行地出现在控制台，而不是成批涌出。

启动代码放在哪个函数里，取决于谁连接谁。如果 SerialAgent 监听辅助程序产生的数据（如 UDP 数据源），把启动放在 `setup()`。如果 SerialAgent 作为客户端去连接辅助程序（如 TCP 套接字或 Modbus 主站），把启动放在 `onConnect()`：连接打开之前服务器必须已经在监听，而 `setup()` 只有连接打开后才会运行。`onConnect()` 在任何设备接入之前运行，因此它不能读帧或向设备写数据。

## 从命令行读取值

启动器启动 SerialAgent 时可以用 `--define KEY=VALUE` 把值传给脚本。读取时调用 `system.getDefine(key)`。它在脚本第一行、任何帧到达之前就能用：

```javascript
var r = system.getDefine("engine");
var engine = r.ok && r.result.defined ? parseInt(r.result.value, 10) : -1;
```

值始终是文本。没传过的键返回 `defined: false`，`system.listDefines()` 返回全部键值。这些值一直保留到 SerialAgent 退出，绝不会随项目保存。见 [启动参数定义](Command-Line-Interface.md)。

## 保存与生命周期

脚本保存在项目文件内部，随项目一起流转。如果你在连接状态下编辑它，它会立即重启；否则它在下次设备连接时启动，在设备断开时停止。连接前用**验证（Validate）**提前发现语法错误。运行时错误（`setup()` 或 `loop()` 内的异常）会显示在编辑器状态栏并停止脚本。

每次连接都会启动全新的脚本引擎，所有顶层变量重置，就像 Arduino 复位一样。不要围绕跨连接/断开周期保留状态来设计逻辑。最新帧存储也在每次连接边沿清空，因此在当前连接的第一帧到达之前，`io.getLatestFrame()` 报告无数据。基于 `ageMs` 的看门狗绝不会被上一次连接的帧误触发。

工具和脚本可以通过 API 管理控制循环。`controlScript.get`/`controlScript.getCode` 读取源码。`controlScript.dryRun` 只做编译检查而不安装或运行，语法错误带行号返回。`controlScript.set`/`controlScript.setCode` 安装脚本，`controlScript.getStatus` 报告是否正在运行。每一条都在 [API 参考](API-Reference.md)中列出。

## 相关文档

- [SDK 参考](SerialStudio-SDK.md)：控制循环可调用的完整接口面：`io.*`、`tableGet`/`tableSet`、`deviceWriteAndWait`、仪表盘控制、通知，以及观察/判断/行动辅助函数。
- [帧解析器参考](Frame-Parser.md)：把设备流出的字节转换为数据集数值。
- [动作](Actions.md)：用户手动触发的单次命令，是与自动化控制循环相对应的手动手段。
- [Bluetooth Low Energy](Drivers-Bluetooth-LE.md)：选择设备、服务以及脚本配合写入的通知特征值。
- [API 参考](API-Reference.md)：`system.exec` 以及控制循环可启动的辅助进程命令。
