# SDK 参考

你的开发板每秒打印一次 `23.5,1013`，你希望在第一个数值超过 90 时让 Serial Studio 回发 `READ`。这就是一段调用 **Serial Studio SDK** 的脚本：

```javascript
var sent = false;

function parse(frame) {
  var v = frame.split(",");
  var hot = parseFloat(v[0]) > 90;
  if (hot && !sent)
    io.writeData("READ\n", SerialStudio.Text);   // once per crossing, not on every frame
  sent = hot;
  return v;
}
```

项目中的每段脚本都已预加载 SDK，因此 `io.writeData` 无需任何 import。脚本种类包括 [帧解析器](Frame-Parser.md)、[数据集转换](Dataset-Transforms.md)、[控制循环](Control-Loop.md)（在自身定时器上运行的脚本）以及[输出控件](Output-Controls.md)的 `transmit()`。它们在 [项目编辑器](Project-Editor.md) 中编写；控制循环在 **Project Scripts（项目脚本）** 下有自己的节点。纯绘图完全不需要脚本，所以在需要向设备写入数据或根据数值做出响应之前，可以先跳过本页。

通知（`notify*`）、`mqttPublish`、数据集转换、Variables 变量表（`tableGet`/`tableSet` 及句柄）和输出控件（`transmit()`）属于扩展功能，SerialAgent 按开源路线图逐步实现。帧解析器、控制循环、`io.*`、`deviceWrite`、协议编码器和校验和工具在开源构建中均可用。

## 返回结果封装（result envelope）

每个到达命令注册表（command registry）的 SDK 调用都会返回同一个对象。在信任 `result` 之前，先检查 `ok`。

| 字段 | 何时出现 | 含义 |
|---|---|---|
| `ok` | 总是 | 成功时为 `true`，否则为 `false`。 |
| `result` | 成功时 | 命令特定的返回内容。命令无返回值时不存在该字段。 |
| `error` | 失败时 | 人类可读的错误信息。 |
| `errorCode` | 失败时 | 机器可读的错误码，例如 `INVALID_PARAM`、`MISSING_PARAM`、`UNKNOWN_COMMAND` 或 `METHOD_NOT_ALLOWED`。 |

```javascript
var r = io.getStatus();
if (!r.ok) {
  console.log("getStatus failed: " + r.error);
  return;
}
if (r.result.isConnected)
  io.writeData("PING\n", SerialStudio.Text);
```

协议编码器和校验和辅助函数不会进入命令注册表，因此它们直接返回自己的值，而不是封装对象。`deviceWriteAndWait()` 返回它自己的 `{ ok, ... }` 对象（见下文 `` `deviceWrite()` 和 `deviceWriteAndWait()` ``）。

## 字节载荷与编码枚举

任何携带**发往设备字节**的参数都会带一个末尾编码常量，让你永远不必手动做 base64 编码：

| 常量 | 值 | 你传入的内容 | 示例 |
|---|---|---|---|
| `SerialStudio.Text` | 2 | UTF-8 字符串 | `"READ\r\n"` |
| `SerialStudio.Hex` | 1 | 十六进制字符串 | `"5600030C"` |
| `SerialStudio.Base64` | 0 | base64 字符串 | `"VgADDA=="` |

```javascript
io.writeData("READ\r\n", SerialStudio.Text);             // text bytes
io.writeData("DEADBEEF", SerialStudio.Hex);              // 4 raw bytes
io.ble.writeCharacteristic("fff1", "01FF", SerialStudio.Hex);
```

## 封装函数如何映射到命令

SDK 是每种语言一个自动生成的文件：`SerialStudio.js` 和 `SerialStudio.lua`，在启动时加载进每个脚本引擎。它只包装了一个原语 `apiCall(method, params)`，而后者调用的正是[网络 API](API-Reference.md) 通过 TCP 暴露的同一个命令注册表。因此，`io.ble.writeCharacteristic("fff1", "5600030C", SerialStudio.Hex)` 只是下面这段调用更好读的写法：

```javascript
apiCall("io.ble.writeCharacteristic",
        { characteristicUuid: "fff1", data: "<base64 of 5600030C>" });
```

[API 参考](API-Reference.md) 中的命令都可以从脚本中调用，只有一小部分会被项目脚本拒绝：安装扩展、修改许可证设置、`ui.automation.click` 和 `ui.automation.key`，以及打开或保存脚本自身以外的任何项目文件（见 [帧解析器脚本](Frame-Parser.md)）。每次调用都可能失败（UUID 错误、设备断开、当前构建未包含的扩展命令，或命令被拒绝），所以请检查 `ok`。`apiCall` 没有白名单、速率限制或载荷大小上限。

## 返回结果封装（result envelope）

每个到达命令注册表的 SDK 调用都会返回同一个对象。在信任 `result` 之前，先检查 `ok`。

| 字段 | 何时出现 | 含义 |
|---|---|---|
| `ok` | 总是 | 成功时为 `true`，否则为 `false`。 |
| `result` | 成功时 | 命令特定的返回内容。命令无返回值时不存在该字段。 |
| `error` | 失败时 | 人类可读的错误信息。 |
| `errorCode` | 失败时 | 机器可读的错误码，例如 `INVALID_PARAM`、`MISSING_PARAM`、`UNKNOWN_COMMAND` 或 `METHOD_NOT_ALLOWED`。 |

```javascript
var r = io.getStatus();
if (!r.ok) {
  console.log("getStatus failed: " + r.error);
  return;
}
if (r.result.isConnected)
  io.writeData("PING\n", SerialStudio.Text);
```

## 调用面总览

### 核心网关

| 函数 | 返回值 | 说明 |
|---|---|---|
| `apiCall(method, params)` | 封装对象（envelope） | 所有封装函数底层经过的原语。用于调用还没有专用封装函数的命令。 |
| `apiCallList()` | 数组 | 当前引擎中可用的所有命令名称。 |
| `delay(ms)` | 无 | 阻塞工作线程而非 GUI 线程，因此当你的脚本等待慢速仪器响应时，仪表盘仍然保持流畅。在控制循环和 [宏](Macros.md) 中有效；在帧解析器、转换或输出控件中虽然已定义，但什么也不做。 |

### 设备 I/O（`io.*`）

这些封装函数对应总线树结构。你最常使用到的有：

| 函数 | 用途 |
|---|---|
| `io.writeData(data, encoding)` | 向当前活动连接（任意总线）写入原始字节。 |
| `io.getStatus()` | `{ isConnected, paused, ... }`。 |
| `io.getLatestFrame(options?)` | 最近一帧原始数据（去重后每次到达只取一次的形式见 `newFrame()`）。 |
| `io.connect()` / `io.disconnect()` | 打开 / 关闭已配置的连接。 |
| `io.setPaused(paused)` | 暂停 / 恢复数据流。 |
| `io.ble.writeCharacteristic(uuid, data, encoding)` | 向指定的 BLE 特征值写入数据。 |
| `io.ble.selectServiceByUuid(uuid)` / `io.ble.setNotifyCharacteristic(uuid)` | 在脚本中按 UUID 配置 BLE 服务 / 通知特征。 |

其他所有 `io.*` 命令（音频、CAN、Modbus、网络、进程、USB、HID 配置）也都是封装函数：在编辑器中输入 `io.`，自动补全会列出这个命名空间。

### `deviceWrite()` 和 `deviceWriteAndWait()`

`deviceWrite(data, sourceId?)` 是 `io.writeData` 的“数据优先”形式。它存在于帧解析器、数据转换和输出控件中，但**不存在于控制循环**中——控制循环改用 `io.writeData`（见下文“各接口所在的脚本环境”）。`sourceId` 默认为第一个数据源。

`deviceWriteAndWait(data, timeoutMs, until, source?)`（控制循环和 [宏](Macros.md) 中可用；在其他环境返回 `{ ok: false, error: "unsupported here" }`）先执行写入，然后**阻塞工作线程**（绝不阻塞 GUI），直到有回复满足 `until` 或经过 `timeoutMs` 毫秒。`timeoutMs` 被限制在 0..30000 范围内。`source` 默认为 `0`。`until` 可以是终止符字符串、期望的字节数（数字），或者传 `undefined` 表示第一份非空回复。它返回 `{ ok, data, bytesRead, timedOut }`；如果写入失败，则返回 `{ ok: false, error }`。用它来驱动请求/响应式仪器，无需自己折腾 `newFrame()` 状态。

```javascript
var reply = deviceWriteAndWait("*IDN?\n", 1000, "\n");   // SCPI query
if (reply.ok && !reply.timedOut)
  console.log("Instrument: " + reply.data);
```

### Variables 变量表（`tableGet` / `tableSet`）

Variables 表是跨脚本的共享黑板（见 [变量](Variables.md)）：存放跨帧保持其值的常量和计算变量。全部四种脚本都使用同样的两个调用来读写它们：

| 函数 | 返回值 | 说明 |
|---|---|---|
| `tableGet(table, variable)` | 值或 `undefined` | 对不存在的变量，`tableGet(t, r) || fallback` 可以生效。 |
| `tableSet(table, variable, value)` | 无 | 将新值暂存到实时运行时中。`undefined`/`nil` 值会被忽略。 |

要读取其他数据集，`datasetGetRaw(uniqueId | alias)` 和 `datasetGetFinal(uniqueId | alias)` 分别返回转换前和转换后的数值。传入数字参数时按 uniqueId 查找；传入字符串参数时按数据集别名（alias）查找。它们在控制循环中不可用。

在控制循环中，这些调用会被封送到 GUI 线程，因此每次调用都要付出一次往返的开销。请在每轮 `loop()` 开始时读取一次，不要放在紧凑的内层循环里反复读。

### 仪表盘控制

在帧解析器、数据转换和输出控件中可用。控制循环通过 `apiCall("dashboard....")` 调用相同命令；下面列出的直接函数在控制循环中并不存在。

| 函数 | 效果 |
|---|---|
| `clearPlots()` | 清空曲线历史。 |
| `setPlotPoints(n)` | 设置曲线可见窗口的点数长度。 |
| `setTerminalVisible(v)` / `setNotificationLogVisible(v)` | 切换仪表盘各面板的显示状态。 |
| `setClockVisible(v)` / `setStopwatchVisible(v)` | 切换时钟 / 秒表的显示状态。 |
| `setActiveWorkspace(idOrName)` | 切换当前活动工作区。 |

仅限 JavaScript 的 See/Decide/Act 辅助函数（见下文对应章节）在所有脚本类型中都可用。

### 动作

`actionFire(actionId)` 按 ID 触发一个已配置的 [动作](Actions.md)（一条保存好的单次命令）。这样你可以复用已经在 UI 中定义好的命令，而不必在脚本里重新拼装字节。它在控制循环中不可用；在控制循环里请改用 `apiCall` 并传入 [API 参考](API-Reference.md) 中的方法名。

### 通知（扩展功能）

`notify(level, ...)`、`notifyInfo(...)`、`notifyWarning(...)`、`notifyCritical(...)` 和 `notifyClear(...)` 向 [通知](Notifications.md) 中心发送消息。每个函数都接受 `(title)`、`(title, subtitle)` 或 `(channel, title, subtitle)` 形式。`level` 为 `Info`、`Warning` 或 `Critical`（全局常量 `0/1/2`）。传入一个或两个参数时，频道（channel）为 `Dashboard`。

在尚未包含该扩展能力的构建中，行为取决于脚本类型：

- JavaScript 帧解析器、数据转换和输出控件：调用抛出 `Error("notify() requires a Pro license. ...")`。如果脚本必须在所有环境中运行，请用 `try`/`catch` 包起来。
- 控制循环：调用返回 `{ ok: false }`，因此请检查 `ok`。
- Lua：调用不执行任何操作，并记录一次警告日志。

```javascript
notifyCritical("Watchdog", "No frames for 2 s");
notifyClear("Watchdog");   // clears the Watchdog title on the Dashboard channel
```

### MQTT（扩展功能）

`mqttPublish(topic, payload, qos, retain)` 从帧解析器、数据转换和输出控件向已配置的代理服务器（broker）发布消息。它在控制循环中不存在。该功能属于扩展功能，SerialAgent 按开源路线图逐步实现；另见 [MQTT 发布器](MQTT-Publisher.md)。

### 协议编码器（纯辅助函数）

这些函数构造线上格式的字节字符串并**直接返回**（不带封装对象）。输出控件和解析器用它们构建 Modbus/CAN 帧，而不必手动做位运算。与 `deviceWrite()` / `io.writeData(..., SerialStudio.Base64)` 搭配即可发送，或者从输出控件的 `transmit()` 中直接 `return` 它们。

| 函数 | 生成的内容 |
|---|---|
| `modbusWriteRegister(address, value, unit?)` | 16 位保持寄存器写入（4 字节）。`value` 会被四舍五入并截断为 16 位。 |
| `modbusWriteRegisters(address, values, unit?)` | 多个连续寄存器写入：先是地址，随后每个值占 2 字节。 |
| `modbusWriteCoil(address, on, unit?)` | 线圈 ON=`0xFF00` / OFF=`0x0000`（4 字节）。 |
| `modbusWriteFloat(address, value, unit?)` | 横跨两个寄存器的大端 IEEE-754 浮点数（6 字节）。 |
| `canSendFrame(id, payload)` | 由字节数组或字符串载荷构造 CAN 帧。`id` 不超过 `0x7FF` 时生成标准帧：2 字节 ID、1 字节长度、载荷。更大的 `id` 生成 29 位扩展帧：4 字节 ID（第一个字节置位 `0x80`）、1 字节长度、载荷。扩展 `id` 会被掩码为 29 位。载荷长度不做检查：最多由你提供 8 字节。 |
| `canSendValue(id, value, bytes?)` | 携带大端数值的 CAN 帧，数值四舍五入为整数（默认 2 字节；超过 4 字节时高字节结果不正确）。 |

可选的 `unit`（1 到 247）会在前面加上 3 字节 `FF 83 <unit>` 前缀，让这次写入发往该 Modbus 从站单元，而不是连接自身的默认单元。超出范围的 `unit` 会被忽略。上述字节计数不含该前缀。

### 校验和（纯辅助函数）

帧读取器的校验和库对所有引擎开放，因此脚本永远不必自带 CRC 表。`data` 是二进制字符串（每个字节对应一个字符，与上面编码器返回的约定相同）或字节值数组；在 Lua 中普通字符串本身就是字节串，数字组成的 table 也可以。

| 函数 | 生成的内容 |
|---|---|
| `checksum(algorithm, data)` | 以线上字节顺序排列的摘要字节（二进制字符串）：`CRC-16-MODBUS` 为小端序，其他所有多字节算法为大端序。可按原样附加到载荷末尾。 |
| `checksumHex(algorithm, data)` | 同一摘要的小写十六进制形式，便于与文本帧尾部的校验字符串比较。 |
| `checksumAlgorithms()` | 算法名称列表：`XOR-8`、`MOD-256`、`CRC-8`、`CRC-16`、`CRC-16-MODBUS`、`CRC-16-CCITT`、`Fletcher-16`、`CRC-32`、`Adler-32`。 |

未知算法，或者 `data` 参数既不是字符串也不是数组，都会在脚本中引发错误（JavaScript 中为 `TypeError`，Lua 中为 Lua 错误）。超过 1 MiB（1048576 字节）的数据也会以同样方式被拒绝。

```js
// Output widget: Modbus RTU write with its CRC appended
function transmit(value) {
  var pdu = String.fromCharCode(0x01, 0x06) + modbusWriteRegister(0x10, value);
  return pdu + checksum('CRC-16-MODBUS', pdu);
}
```

```lua
-- Frame parser: drop a frame whose "*XX" trailer does not match
function parse(frame)
  local body, trailer = frame:match("^(.+)%*(%x%x)$")
  if not body or checksumHex("XOR-8", body) ~= trailer:lower() then return {} end
  return body:split(",")   -- string.split is built into every Lua script engine
end
```

## 各接口所在的脚本环境

某种脚本类型不支持的函数表现为 `undefined`，而不是抛出异常，因此用 `typeof` 判断（JS）或 `if name then`（Lua）做守卫，可以让一段共享代码片段在不同环境间保持可移植性。`delay` 和 `deviceWriteAndWait` 是例外：它们总是被定义，所以对它们做存在性守卫永远为真。

| 辅助函数组 | 帧解析器 | 数据转换 | 控制循环 | 输出控件 |
|---|---|---|---|---|
| `apiCall` / `apiCallList` | 是 | 是 | 是 | 是 |
| `delay` | 空操作 | 空操作 | 是 | 空操作 |
| `deviceWriteAndWait` | 返回 `{ ok: false }` | 返回 `{ ok: false }` | 是 | 返回 `{ ok: false }` |
| See/Decide/Act（仅 JavaScript） | 是 | 是 | 是 | 是 |
| `io.*` | 是 | 是 | 是 | 是 |
| `deviceWrite` | 是 | 是 | 否 | 是 |
| `tableGet` / `tableSet`、句柄 | 是 | 是 | 是（封送到 GUI 线程） | 是 |
| `datasetGetRaw` / `datasetGetFinal` | 是 | 是 | 否 | 是 |
| 仪表盘控制、`actionFire` | 是 | 是 | 否 | 是 |
| `notify*`（扩展功能） | 是 | 是 | 是（返回封装对象） | 是 |
| `mqttPublish`（扩展功能） | 是 | 是 | 否 | 是 |
| 协议编码器（`modbus*`、`can*`） | 是 | 是 | 是 | 是 |
| 校验和（`checksum`、`checksumHex`、`checksumAlgorithms`） | 是 | 是 | 是 | 是 |

控制循环在独立的工作线程上运行，因此它只能通过 `apiCall` 访问应用，而 `apiCall` 会被封送到 GUI 线程。这就是为什么它缺少那些直接辅助函数；请改用 `io.writeData` 和 `apiCall`。[宏](Macros.md) 拥有与控制循环相同的工作线程调用面。

### 输出控件脚本

- `transmit()` 由用户在控件上的交互动作（转动旋钮、按下按钮）触发，而不是由到达的数据帧触发，因此 `newFrame()` 在这里读不到新数据。
- `delay()` 什么也不做，`deviceWriteAndWait()` 返回 `{ ok: false, error: "unsupported here" }`。
- `transmit()` 始终是 JavaScript。Lua/JavaScript 的选择只适用于帧解析器。

## See/Decide/Act 辅助函数

四个仅限 JavaScript 的辅助函数用于闭环自动化：读取最新数据，用普通代码做决策，再通过 SDK 执行动作。它们在 Lua 中没有对应函数。[控制循环](Control-Loop.md) 页面完整介绍了该模型；SDK 接口如下：

| 函数 | 返回值 | 用途 |
|---|---|---|
| `newFrame(sourceId?)` | 帧或 `null` | 最新一帧，**每次到达只返回一次**（没有新数据时为 `null`）。带有 `text`、`values`、`sourceId`、`timestampMs`、`ageMs`、`sequence` 字段。 |
| `refreshDashboard()` | 封装对象 | 根据上一次的数值重新运行数据集转换并重绘界面（**仅更新视图**，不触发导出）。 |
| `dashboardTick()` | 封装对象 | 执行相同的渲染，但还会把合成出的帧分发到各导出目标（CSV/MDF4/Session/MQTT）。可在第一个设备帧到来之前先把界面结构填充出来。 |
| `ensureDashboard(spec)` | 摘要信息 | 按声明式规范创建 `spec` 中尚不存在的任意分组/数据集；已有条目保持不变，重复提交相同的 spec 不产生额外开销。 |

## 实战示例

### 1. 控制循环：轮询 SCPI 仪器，无需解析器状态机

粘贴到 **Project Scripts** 下的 **Control Loop** 节点中。`deviceWriteAndWait` 把一次请求/响应交互变成工作线程上的单次阻塞调用。

```javascript
function loop() {
  var r = deviceWriteAndWait("MEAS:VOLT:DC?\n", 1000, "\n");
  if (r.ok && !r.timedOut)
    tableSet("DMM", "voltage", parseFloat(r.data));   // feed a computed dataset
  refreshDashboard();
  delay(500);                                          // about 2 Hz plus the reply wait
}
```

### 2. 控制循环：信号变化时加快轮询

同样是控制循环脚本。看见帧、用 JavaScript 决策、通过 SDK 执行动作：唯一改变的只有延迟，因此 `READ` 每一轮都会发出——信号活跃时发得快，信号平静时发得慢。`notifyWarning` 属于扩展功能；在未包含该扩展的构建上它返回 `{ ok: false }`，循环继续运行。

```javascript
var last = null;

function loop() {
  var f = newFrame();
  if (!f) { delay(50); return; }

  var v = parseFloat(f.values[0]);
  var fast = last !== null && Math.abs(v - last) > 1.0;
  last = v;

  if (fast && v > 90)
    notifyWarning("Telemetry", "Channel 1 high and rising: " + v.toFixed(1));

  io.writeData("READ\n", SerialStudio.Text);
  delay(fast ? 20 : 200);
}
```

### 3. 帧解析器：在 parse() 内部完成闭环

这段代码放在帧解析器中。解析器不只是只写输出的角色，它还可以在解码出帧之后向设备下达命令。下面这个例子解析两个通道，如果温度越过阈值，就触发一个预先配置好的冷却动作并发出一条严重级别通知，每次越过阈值只执行一次。

```javascript
var hot = false;

function parse(frame) {
  var v = frame.split(",");          // "temp,rpm"
  var temp = parseFloat(v[0]);

  if (temp > 80 && !hot) {
    hot = true;
    actionFire(7);                    // 7 stands for the actionId of an Action you defined
    notifyCritical("Thermal", "Over-temp: " + temp.toFixed(1) + " C");
  } else if (temp < 70 && hot) {
    hot = false;
    notifyClear("Thermal");
  }

  return v;                          // datasets still get both channels
}
```

> `notifyCritical` 和 `notifyClear` 属于扩展功能。在未包含通知扩展的构建中，它们会抛出异常（见上文“通知”），因此请用 `try`/`catch` 包起来，或者直接去掉。
>
> 只在**状态发生跃迁**时（`if` 分支内）调用 SDK，绝不要在每一帧上都调用。`parse()` 运行在采集管道的处理线程上，每次 `apiCall` 都会给每一帧增加耗时，并可能导致数据流跟不上。这里没有速率限制替你兜底，一个在每帧都触发调用的解析器，是迅速把处理管道拖满的最快办法。

### 4. 数据集转换：对照实时表变量做标定

在数据集的转换脚本中，`transform(value)` 读取另一个脚本写入 Variables 表的标定斜率，这样常量只由一处维护，所有通道保持同步。

```javascript
function transform(value) {
  var slope = tableGet("Calibration", "adc_slope") || 1.0;   // missing -> 1.0
  return value * slope;
}
```

### 5. 输出控件：驱动 Modbus 寄存器的旋钮

需要输出控件扩展功能（见 [输出控件](Output-Controls.md)）。`transmit(value)` 返回线上字节，由协议编码器构造。这里不需要 `io.*`，因为 Serial Studio 会把你的返回值直接发出去。

```javascript
var SETPOINT_REGISTER = 0x0040;

function transmit(value) {
  // value is the knob position, within the widget's Min and Max
  return modbusWriteFloat(SETPOINT_REGISTER, value);   // float over two registers
}
```

### 6. 输出控件：发出 CAN 帧的开关

与所有输出控件一样，属于扩展功能。

```javascript
var RELAY_CAN_ID = 0x200;

function transmit(value) {
  // Toggle hands value as 0 or 1
  return canSendFrame(RELAY_CAN_ID, [0x01, value ? 0xFF : 0x00]);
}
```

### 7. 调用没有专用封装函数的命令

如果你需要的操作没有对应的辅助函数，就退回 `apiCall`，传入原始方法名和参数。`apiCallList()` 列出当前引擎中可达的所有命令。

```javascript
var fps = apiCall("dashboard.getFps", {});
if (fps.ok)
  console.log("Dashboard at " + fps.result.fps + " FPS");
```

## Lua 注意事项

Lua 的接口与 JavaScript 一致，只有以下几点不同。

- 封装对象是一个 Lua table：`local r = io.getStatus(); if r.ok then ... end`。
- 编码枚举是 `SerialStudio.Hex` / `.Text` / `.Base64`，与 JavaScript 中的常量相同。
- 封装函数是带点小数点名称的全局函数（`io.writeData`、`io.ble.writeCharacteristic`）；可选参数放在一个末尾的 table 中传入。
- See/Decide/Act 辅助函数（`newFrame`、`refreshDashboard`、`dashboardTick`、`ensureDashboard`）在 Lua 中不存在。
- 校验和辅助函数是每个 Lua 引擎中内置的原生全局函数：`checksum(algorithm, data)` 以字节字符串返回摘要（用 `s:byte(1, -1)` 解包），`checksumHex` 返回十六进制形式；`data` 可以是字符串，也可以是字节值组成的 table。

```lua
function transform(value)
  local slope = tableGet("Calibration", "adc_slope") or 1.0
  return value * slope
end
```

## 句柄（Handle）：表格密集型解析器的快速通道

`tableGet` 和 `tableSet` 每次调用都按名字查找变量。**句柄（handle）** 是一个直接指向该变量的数字，因此把名字只解析一次、之后复用句柄，就能在每次读写时省掉查找开销。

| 函数 | 返回值 | 说明 |
|---|---|---|
| `tableHandle(table, variable)` | 句柄（数字），或 `-1` | 在脚本加载时解析一次。`-1` 表示该变量不存在。 |
| `tableHandleMany(table, variables)` | 句柄数组 | 在一次调用中解析同一张表里的多个变量。 |
| `tableGetH(handle)` | 值或 `undefined` | 按句柄读取。过期或无效的句柄返回 `undefined`。 |
| `tableSetH(handle, value)` | 无 | 按句柄写入。过期、无效或指向常量变量的句柄会被忽略，`undefined`/`nil` 值同样被忽略。 |

请在脚本顶层主体中（项目加载时执行）只解析一次句柄，然后在 `parse()` / `transform()` / `loop()` 内部只用 `tableGetH`/`tableSetH`：

```javascript
var H = tableHandleMany("DAQ/BRD-1", ["ch1", "ch2", "ch3", "ch4"]);

function parse(frame) {
  var v = frame.split(",");
  for (var i = 0; i < H.length; i++)
    tableSetH(H[i], parseFloat(v[i]));
  return [0];   // the values live in the table, so the parser hands back one placeholder
}
```

如果顶层拿到的句柄是 `-1`，说明脚本第一次运行时表存储还没构建好。改为在第一次 `parse()` / `transform()` 调用时解析并缓存它。句柄只在项目加载期间有效；编辑表定义之后，旧句柄会变成安全的空操作。在控制循环中，每次句柄调用仍要付出一次到 GUI 线程的往返开销，所以在那里省下的只是名字查找的时间。

## SDK 是如何构建的

`SerialStudio.js` 和 `SerialStudio.lua` 由 `scripts/generate-sdk.py` 根据实时命令注册表自动生成，并在前面拼接手写的辅助代码 `app/rcc/api/prelude.js` 和 `prelude.lua`。向注册表添加命令后重新生成，脚本中就会多出对应的封装函数。

## 相关文档

- [帧解析器参考](Frame-Parser.md)：把设备字节转换为数据集数值；`parse()` 的运行位置。
- [数据集数值转换](Dataset-Transforms.md)：按数据集做数值调理；`transform()` 的运行位置。
- [控制循环](Control-Loop.md)：`setup()`/`loop()` 自动化与 See/Decide/Act 模型的深入介绍。
- [输出控件](Output-Controls.md)：按钮/滑块/开关/旋钮控件及其 `transmit()` 函数。
- [变量](Variables.md)：`tableGet`/`tableSet` 背后的共享黑板。
- [API 参考](API-Reference.md)：SDK 所包装的完整命令目录，以及网络侧相同的接口。
- [宏](Macros.md)：应用内的终端与脚本编辑器，用于在任意项目之外交互式运行 `apiCall` 和各封装函数。
- [动作](Actions.md) 和 [通知](Notifications.md)：`actionFire()` 和 `notify*()` 所驱动的对象。
