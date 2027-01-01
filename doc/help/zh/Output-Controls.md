# 输出控件（扩展功能）

## 概述

你的 Arduino 从串口读取一行并据此设置 LED：`LED 1` 点亮它，`LED 0` 熄灭它。仪表盘上的一个控件就能发送这一行命令。在 Arduino 上：

```cpp
void setup() {
  Serial.begin(9600);
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    if (line.startsWith("LED "))
      digitalWrite(LED_BUILTIN, line.substring(4).toInt());
  }
}
```

波特率必须与你在 Serial Studio 连接中设置的波特率一致。在 Serial Studio 一侧，每个输出控件都会运行一段由你编辑的小型 JavaScript 函数。函数返回的字符串会作为字节发往设备；返回空字符串则不发送任何内容：

```javascript
function transmit(value) {
  return "LED " + value + "\r\n";
}
```

按钮（Button）向 `transmit()` 传入 `1`，因此点击一次会发送 `LED 1`，后面跟着回车和换行。这会把 LED 点亮，却再也不会关掉它。在按钮上启用 **Toggle Button（自锁按钮）** 后，它就会自锁保持：打开时发送 `1`，释放时发送 `0`。滑块（Slider）传入它的数值，文本框（Text Field）传入你输入的内容。创建一个输出控件的步骤：

1. 连接你的设备。只有设备处于连接状态或打开了回放（replay）时，输出控件才会显示在仪表盘的输出面板（Output Panel）中。
2. 打开项目编辑器（主工具栏上的扳手图标），点击其工具栏中的 **Button**。如果项目中还没有输出面板分组，会自动为它创建一个 **Output Panel** 分组。
3. 选中新建的控件，点击 **Edit Code（编辑代码）**，把上面的函数粘贴进去。

输出控件属于扩展功能，SerialAgent 按开源路线图逐步实现。对于发送固定命令的场景，可以使用 [动作](Actions.md)。

## 输出控件的工作原理

```mermaid
flowchart LR
    A["User Interaction<br/>(click, drag, type)"] --> B["Widget passes value<br/>to transmit(value)"]
    B --> C["JavaScript returns<br/>formatted command"]
    C --> D["Serial Studio sends<br/>bytes to device"]
```

函数决定具体的字节，因此同一个滑块既可以驱动纯文本命令，也可以发送 JSON 载荷或二进制数据包。二进制载荷是用 `String.fromCharCode` 拼出来的字节字符串。

拖动滑块或旋钮时，Serial Studio 每 50 ms 最多发送一个值。最新的值会被保留下来，在间隔结束时发出。按下紧急停止（Emergency Stop）则跳过等待立即发送。

## 输出控件类型

### 按钮（Button）

点击时发送一条命令；启用 **Toggle Button** 时，按下和释放自锁切换。普通按钮向 `transmit()` 传入 `1`，自锁时传入 `1` / `0`；见下文“编写发送函数”。单独的 Toggle（开关）控件是一个开关部件；Toggle Button 让按钮具备自锁能力，两者发送的都是 `1` 和 `0`。

| 属性 | 默认值 | 说明 |
|------|--------|------|
| Button Icon（按钮图标） | （无） | 显示在文字标题旁的图标 |
| Colorize Icon（图标着色） | 关 | 用按钮颜色给图标着色 |
| Button Color（按钮颜色） | 自动 | 自定义填充颜色；自动模式使用分组的主题强调色 |
| Button Size（按钮尺寸） | 正常（Normal） | 小、正常、大或超大 |
| Button Style（按钮样式） | 标准（Standard） | 标准、带灯按钮（Illuminated Push Button）、急停（Emergency Stop）或选择开关（Selector Switch） |
| Toggle Button（自锁按钮） | 关 | 在点击之间保持按下状态，并发送 `1`（开）/ `0`（关） |
| On Label（开启标签） | （空） | 自锁时的标题文字；为空时回退为控件标签 |
| Off Label（关闭标签） | （空） | 释放时的标题文字；为空时回退为控件标签 |

自锁按钮在开启时用按钮颜色填充，关闭时画成普通按钮，因此不用打开设备界面就能看清它的状态。它发送的值与 Toggle 相同，所以为一个写的 `transmit` 函数可以直接用于另一个。

Button Size 会同步缩放按钮、图标和标题文字，输出面板（Output Panel）也会为它预留相应更大的格子。

#### 按钮样式（Button Style）

Button Style 决定按钮的物理外观类型。它保存在项目中，在所有主题下都有效；主题只决定标准（Standard）按钮如何绘制。

| 样式 | 行为 |
|------|------|
| Standard（标准） | 上文描述的普通按钮。 |
| Illuminated Push Button（带灯按钮） | 金属环中的一个圆形彩色按钮头。发送的字节与标准按钮相同，自锁按钮处于开启状态时按钮头点亮。 |
| Emergency Stop（急停） | 黄色底座上的红色蘑菇头。按下一次即自锁并发送 `1`。再单独按一次则释放并发送 `0`。 |
| Selector Switch（选择开关） | 把按钮转换为一个设为 **Rotary Selector（旋转选择器）**、具有两个挡位的旋钮（Knob），标签取自 On Label 和 Off Label（为空时为 `OFF` 和 `ON`），Min 为 0、Max 为 1。`transmit()` 收到 `0` 或 `1`；见下文“旋钮样式”。 |

急停按钮总是自锁的，因此 Toggle Button 固定为开启：

- 按一次自锁并发送 `1`；再单独按一次发送 `0`。
- 按下动作立即发送，不经过其他控件改动所受的 50 ms 节流延迟。
- 按下后的一小段时间内释放操作会被忽略，因此双击不会造成“按下后又立刻释放”。
- 如果发送函数对 `0` 不返回任何内容，释放时不发送任何数据。
- 没有绑定状态源（state source）时，每次打开仪表盘按钮都起始于释放状态；绑定状态源后，它显示设备上报的状态。
- 当没有可用于发送的连接时，按钮头显示 **NOT SENT**。

> **屏幕上的急停是通过数据链路发送的一条命令。** 只有当计算机、Serial Studio、连接以及设备固件全部正常工作时，它才能到达设备。它永远替代不了硬接线的急停回路。

### 滑块（Slider）

从可拖动的滑块发送数值。

| 属性 | 默认值 | 说明 |
|------|--------|------|
| Min | 0 | 滑块范围下限 |
| Max | 100 | 滑块范围上限 |
| Step | 1 | 离散位置之间的步长 |
| Decimals | 自动 | 数值显示的小数位数；自动模式下当 Step 小于 1 时显示两位小数，否则不显示小数 |
| Units | （空） | 显示在数值后的单位后缀，例如 `%` 或 `rpm` |
| Initial Value | 0 | 起始位置 |

传给 `transmit()` 的值是处于 [Min, Max] 范围内的一个数字。拖动时，滑块按上文“输出控件的工作原理”所述的速率连续发送。键盘与滚轮行为见下文“限制”一节。

### 开关（Toggle）

二态开/关切换开关。

| 属性 | 默认值 | 说明 |
|------|--------|------|
| Initial Value | 0 | 起始状态（0 = 关，1 = 开） |
| On Label | （空） | 开启时的标题；为空时回退为控件标签 |
| Off Label | （空） | 关闭时的标题；为空时回退为控件标签 |

打开时向 `transmit()` 传入 `1`，关闭时传入 `0`。

空间足够时，开关画成扳钮开关的样子：手柄朝上表示开、朝下表示关，On 和 Off 标签分别位于上下两侧。采用朴素外观的主题则保留普通开关画法。

### 文本框（Text Field）

接受键入内容并发送。 **Input（输入类型）** 属性决定把键入的文本读作什么。

| 属性 | Text（文本） | Number（数值） |
|------|--------------|----------------|
| 传给 `transmit()` 的值 | 键入的字符串 | 键入的数字 |
| 交互方式 | 按回车或点击 Send | 按回车或点击 Send |
| 范围 | 无 | Min 到 Max，在 `transmit()` 运行前检查 |
| 典型用途 | AT 命令、调试控制台、自定义查询 | 设定值、占空比、舵机角度 |

Number 类型的字段带有与滑块相同的数值属性：

| 属性 | 默认值 | 说明 |
|------|--------|------|
| Min | 0 | 字段接受的最低值 |
| Max | 100 | 字段允许的最高值 |
| Step | 1 | 方向键和鼠标滚轮的步进增量 |
| Decimals | 自动 | 字段显示数值时的小数位数 |
| Units | （空） | 显示在字段旁的单位后缀 |
| Quantize to Step（对齐步长） | 关 | 在范围检查之前，把输入值按 Min 起算的最近 Step 取整对齐 |

超出 Min 到 Max 范围的数值，或者不是数字的文本，都属于超范围：不会发送任何内容，字段保留输入内容，并在字段下方显示一条注明允许范围的信息。下一次有合法值被接受时该信息消失。发送成功后，字段显示被接受的那个值。

Number 字段的键盘与滚轮编辑方式见下文“限制”。Text 模式的字段在发送后仍会清空。

#### 文本框样式（Text Field Style）

Text Field Style 决定字段的外观和使用方式。**Text Field Size（文本框尺寸）** 以按钮相同的四种尺寸缩放字段、文字和它的 Send 按钮。

| 样式 | 输入类型 | 行为 |
|------|----------|------|
| Standard（标准） | Text 或 Number | 上文描述的字段加 Send 按钮。 |
| Readout Display（读数显示） | Number | 在深色显示屏上以大字显示数值及其单位。绑定状态源时显示上报值，否则显示上次发送的值。点击可键入新值；回车发送，Esc 取消。 |
| Keypad Entry（键盘输入） | Number | 点击字段弹出触摸屏用数字键盘。仅当 Min 小于零时显示正负号键，仅当 Decimals 不为 0 时显示小数点。回车通过与键入相同的范围检查发送数值。 |
| Command Line（命令行） | Text | 深色命令提示行。回车发送并清空该行。Up 和 Down 方向键调出本会话中从该字段发出的最近 20 条命令。 |
| Compact（紧凑） | Text 或 Number | 不带 Send 按钮的字段。回车发送。 |

与 Input 设置不匹配的样式会在列表中置灰，字段按 Standard 绘制。样式本身会被保留，因此把 Input 改回去就能恢复它。

### 旋钮（Knob）

用于连续调节设定值的旋转拨盘。它具有与 Slider 相同的数值属性（Min 0、Max 100、Step 1、Decimals 自动、Units 空、Initial Value 0），显示为圆形表盘。传给 `transmit()` 的值是 [Min, Max] 范围内的一个数字。

旋钮画成带指针的旋钮，每个 Step 一个刻度标记（当步数多于 24 时画十一条刻度）。按住转圈拖动，或使用滚轮、方向键，按住 Shift 一次走十步。采用朴素外观的主题保留表盘样式。

#### 旋钮样式（Knob Style）

把 **Knob Style** 设为 **Rotary Selector（旋转选择器）**，旋钮就会画成选择开关，从 Min 到 Max 每个 Step 对应一个有标签的位置。三个位置对应 Min 0、Max 2、Step 1；这些位置的名字填在 **Position Labels（位置标签）** 中，用逗号分隔（`Off, Low, High`）。发送函数收到所选位置的数值，因此对它写一个 `switch` 就能给每个位置指定各自的载荷。

对于像点动开关（jog switch）那样只有按住才保持位置的选择器，打开 **Spring Return（弹簧复位）**。按下时发送指针所在位置（或方向键移动到的位置）的值。松开时，选择器回到 **Initial Value** 对应的位置并发送一次该值。在静止位置松开不发送任何内容，鼠标滚轮也不能移动它。

带状态源的选择器显示设备上报的位置。上报值可以是某个位置的数值（`2`），也可以是位置标签之一（`Hand`，不区分字母大小写）。无法匹配任何位置的上报值会把选择器显示为未知状态，而不是指在两个刻度之间。显示上报的位置永远不会触发发送。

## 创建输出控件

步骤见上文“概述”：打开项目编辑器，点击其工具栏中的 **Button**、**Slider**、**Toggle**、**Text Field** 或 **Knob**（参见 [工具栏与按钮参考](Toolbar-Reference.md)），然后点击 **Edit Code** 编写发送函数。

输出控件放在 **Output Panel（输出面板）** 分组内。你也可以先点击工具栏中的 **Output** 添加一个空的输出面板，再往里面加控件。新控件会进入当前选中的 Output Panel；如果没有选中，则进入项目中的第一个 Output Panel。每个 Output Panel 可容纳多个混类型的控件，并自动紧凑排列到当前宽度能容纳的尽可能多的列中。

## 发送函数

每个输出控件都有一个 JavaScript `transmit(value)` 函数，用于定义用户交互如何变成设备命令。在 `transmit()` 外部声明的变量在多次调用之间保持其值。

### 编写发送函数

在项目中选中控件，点击项目编辑器工具栏中的 **Edit Code**。发送函数会在独立窗口中打开，窗口顶部工具栏集中了模板列表、导入、校验和测试功能；代码旁边是控件的实时预览，底部状态行在你输入时报告脚本能否编译以及是否定义了 `transmit(value)`。

编译不通过、或者从未定义 `transmit(value)` 的脚本不会被保存：项目保留最后一个可用版本；在脚本有错误时关闭窗口，会先询问是否丢弃修改。

预览通过控件自身的范围、步长和标签驱动真实控件，并显示脚本产生的精确字节。预览绝不真正发送：任何字节都不会从预览到达已连接的设备，因此在接着硬件的情况下调试继电器或 PWM 脚本也很安全。

该函数接收 `value` 参数，并可选接收第二个参数 `token`（见下文“应答命令”），返回一个字符串：

```javascript
function transmit(value) {
  return "CMD " + value + "\r\n";
}
```

| 控件 | `value` |
|------|---------|
| Button | `1` |
| Toggle、自锁 Button | `0` 或 `1` |
| Slider、Knob、Number 类型 Text Field | 一个数字 |
| Text 模式 Text Field | 一个字符串 |

返回值必须是字符串。返回空字符串则不发送任何内容。对于二进制协议，用 `String.fromCharCode(...)` 构造字节字符串（见 Binary Packet 模板）；直接返回数字数组不会发送任何内容。载荷上限为 65536 字节；运行超过 500 ms 的 `transmit()` 调用会被看门狗终止。这两种情况都会中止本次发送并让控件闪烁红色边框；把鼠标悬停在控件上即可看到错误信息。

### 内置模板

代码编辑器包含以下模板：Simple command、JSON command、Serial Studio library command、Binary packet、PWM control、PID setpoint、Relay toggle、AT command、Modbus write、CAN Bus frame、G-Code command、GRBL command、NMEA sentence、SCPI command、SLCAN command 和 Default template。从模板下拉框中挑一个，按你的设备修改即可。最常用的四个完整列在下方，其余用表格汇总。

#### 简单命令（Simple Command）

发送带行结束符的纯文本，并自动适配控件类型。

```javascript
function transmit(value) {
  if (typeof value === "string")
    return value + "\r\n";

  if (value === 1)
    return "ON\r\n";

  if (value === 0)
    return "OFF\r\n";

  return "SET " + value + "\r\n";
}
```

#### Serial Studio 库命令（Serial Studio Library Command）

发送 `#ss!<control>=<value>` 加换行符，即 SerialStudio 设备库解析的命令格式。声明了控件的 [设备声明](Device-Declarations.md) 会生成一个 Output Panel，其控件使用此模板，并把 `CONTROL` 设为声明的控件名称。设备库把名称和数值交给 sketch。传入回复令牌（reply token）时，值后面会跟上 `@<token>`。

```javascript
const CONTROL = "control";

function transmit(value, token) {
  const command = "#ss!" + CONTROL + "=" + value;
  if (token === undefined || token === null)
    return command + "\n";

  return command + "@" + token + "\n";
}
```

#### JSON 命令（JSON Command）

发送结构化的 JSON 对象。适用于解析 JSON 输入的固件。

```javascript
function transmit(value) {
  var obj = {
    cmd: "set",
    value: value,
    ts: Date.now()
  };
  return JSON.stringify(obj) + "\n";
}
```

#### 二进制数据包（Binary Packet）

发送带 STX/ETX 分隔符、并对命令与数值字节做 XOR 校验和的二进制成帧数据。

```javascript
function transmit(value) {
  var STX = String.fromCharCode(0x02);
  var ETX = String.fromCharCode(0x03);
  var cmd = String.fromCharCode(0x01);
  var val = String.fromCharCode(Math.round(value) & 0xFF);
  var chk = String.fromCharCode(0x01 ^ (Math.round(value) & 0xFF));
  return STX + cmd + val + chk + ETX;
}
```

#### 其他模板

下拉框中其余模板遵循相同的模式：选一个，在编辑器里读一遍，改掉里面的常量。

| 模板 | 发送的内容 |
|------|------------|
| PWM control | `PWM <CHANNEL> <duty>`；把控件的 Max 设为 255 |
| PID setpoint | 保留 2 位小数的 `SP <value>` |
| Relay toggle | 根据 `0` / `1` 值发送 `RELAY <CHANNEL> ON` 或 `OFF` |
| AT command | 对输入字符串发送 `AT+<text>`，否则发送纯 `AT` |
| Modbus write | `modbusWriteRegister(0x0001, value)`；见下文“Modbus 辅助函数” |
| CAN Bus frame | `canSendValue(0x100, value, 2)`；见下文“CAN 总线辅助函数” |
| G-Code、GRBL、NMEA、SCPI、SLCAN | 这些协议的入门起点模板 |
| Default template | 新控件初始使用的默认模板 |

### 从文件导入

点击发送函数窗口顶部的 **Import（导入）**，从磁盘加载一个 `.js` 文件。这样你可以在不同项目之间共享同一个发送函数，或者把它单独纳入版本控制。

## 示例

### 电机转速控制器

用一个滑块和一个停止按钮控制电机转速。

| 控件 | 类型 | 属性 |
|------|------|------|
| Speed（转速） | Slider | Min: 0, Max: 100, Units: "%" |
| Stop（停止） | Button | Button Style: Emergency Stop |

Speed 的发送函数：
```javascript
function transmit(value) {
  return "SPD " + Math.round(value) + "\r\n";
}
```

Stop 的发送函数。释放（`0`）时不发送任何内容。屏幕上的停止按钮永远替代不了硬接线停止按钮；见上文“按钮样式”：
```javascript
function transmit(value) {
  return value === 1 ? "ESTOP\r\n" : "";
}
```

### 继电器控制面板

独立切换 3 个继电器。

| 控件 | 类型 | 属性 |
|------|------|------|
| Relay 1 | Toggle | On Label: "Closed", Off Label: "Open" |
| Relay 2 | Toggle | On Label: "Closed", Off Label: "Open" |
| Relay 3 | Toggle | On Label: "Closed", Off Label: "Open" |

三个继电器使用同一个函数；Relay 2 和 Relay 3 只需修改 `RELAY`：
```javascript
var RELAY = 1;

function transmit(value) {
  return "R" + RELAY + (value ? " ON" : " OFF") + "
";
}
```

### 传感器标定界面

把用于发送命令的文本框与用于微调的旋钮结合起来。

| 控件 | 类型 | 属性 |
|------|------|------|
| Command（命令） | Text Field | Input: Text |
| Offset（偏移量） | Knob | Min: -10, Max: 10, Step: 0.1, Units: "mV" |

Command 的发送函数：
```javascript
function transmit(value) {
  return "CAL " + value + "\r\n";
}
```

Offset 的发送函数：
```javascript
function transmit(value) {
  return "OFFSET " + Number(value).toFixed(1) + "\r\n";
}
```

### Modbus PID 控制器

通过向保持寄存器写入设定值、Kp 和启用/禁用标志来控制一个 Modbus PID 回路。

| 控件 | 类型 | 属性 |
|------|------|------|
| Setpoint（设定值） | Slider | Min: 0, Max: 500, Step: 0.5, Units: "°C" |
| Kp Gain（Kp 增益） | Knob | Min: 0, Max: 10, Step: 0.01 |
| Enable（启用） | Toggle | On Label: "Running", Off Label: "Stopped" |

Setpoint 的发送函数（32 位浮点数写入寄存器 0x0010–0x0011）：
```javascript
function transmit(value) {
  return modbusWriteFloat(0x0010, value);
}
```

Kp Gain 的发送函数（32 位浮点数写入寄存器 0x0012–0x0013）：
```javascript
function transmit(value) {
  return modbusWriteFloat(0x0012, value);
}
```

Enable 的发送函数（通过 `modbusWriteCoil` 别名写保持寄存器 0x0000，并在下游映射到继电器）：
```javascript
function transmit(value) {
  return modbusWriteCoil(0x0000, value);
}
```

### CAN 总线电机控制器

通过 CAN 总线控制电机，带速度设定值和停止命令。

| 控件 | 类型 | 属性 |
|------|------|------|
| Speed（速度） | Slider | Min: 0, Max: 10000, Units: "RPM" |
| Direction（方向） | Toggle | On Label: "Forward", Off Label: "Reverse" |
| Stop（停止） | Button | Button Style: Emergency Stop |

Speed 的发送函数（CAN ID 0x100 上的 16 位数值）：
```javascript
function transmit(value) {
  return canSendValue(0x100, value, 2);
}
```

Direction 的发送函数（CAN ID 0x101 上的单字节）：
```javascript
function transmit(value) {
  return canSendFrame(0x101, [value ? 0x01 : 0x00]);
}
```

Stop 的发送函数（CAN ID 0x1FF 上的固定命令帧，释放时不发送内容）：
```javascript
function transmit(value) {
  return value === 1 ? canSendFrame(0x1FF, [0xFF, 0x00]) : "";
}
```

## 协议辅助函数

每个输出控件的 JavaScript 引擎都内置了 Modbus 和 CAN 总线协议的辅助函数。它们替你完成二进制字节打包，不必手工拼装原始字节。校验和辅助函数（`checksum`、`checksumHex`、`checksumAlgorithms`）同样可用，因此对于在载荷末尾附带 CRC 的协议，直接附加 `checksum('CRC-16-MODBUS', payload)` 即可，不必自带查找表；参见 [校验和辅助函数](Frame-Parser.md)。

### Modbus 辅助函数

每个 Modbus 辅助函数都接受一个可选的末尾参数 `unit`（1 到 247）。传入该参数时，载荷前会加上 `0xFF 0x83 <unit>` 前缀，Modbus 驱动就会写入该指定设备，而不是连接自身的单元号——这就是让控件去控制共享 RS-485 总线上第二台设备的方法。超出 1 到 247 范围的 `unit` 会被忽略，写入发往连接自身的单元。

#### `modbusWriteRegister(address, value, unit)`

向单个保持寄存器写入一个 16 位整数。

| 参数 | 类型 | 说明 |
|------|------|------|
| `address` | Number | 寄存器地址（0x0000–0xFFFF） |
| `value` | Number | 要写入的值；先四舍五入，再按 16 位回绕（-1 会发出 65535）。不做范围截断（clamp）。 |
| `unit` | Number | 可选，1 到 247 |

```javascript
function transmit(value) {
  return modbusWriteRegister(0x0001, value);
}
```

#### `modbusWriteCoil(address, on, unit)`

把 ON/OFF 约定（ON = 0xFF00，OFF = 0x0000）写入一个保持寄存器。该辅助函数目前是 `modbusWriteRegister()` 的别名。它打包的是同样的 4 字节保持寄存器写入，并不会发出原生 Modbus 线圈写入（功能码 5/15）；驱动始终针对保持寄存器（功能码 6/16）。当你下游的 PLC 程序把该保持寄存器映射到物理继电器或线圈时，使用它很合适。对于要求真正线圈写入的设备，它不会生效。

| 参数 | 类型 | 说明 |
|------|------|------|
| `address` | Number | 保持寄存器地址（0x0000–0xFFFF） |
| `on` | Boolean/Number | 真值 = ON，假值 = OFF |
| `unit` | Number | 可选，1 到 247 |

```javascript
// Toggle widget writing ON/OFF to a holding register a PLC maps to a relay
function transmit(value) {
  return modbusWriteCoil(0x0000, value);
}
```

#### `modbusWriteFloat(address, value, unit)`

把 IEEE-754 32 位浮点数写入两个连续的保持寄存器（大端字节序）。

| 参数 | 类型 | 说明 |
|------|------|------|
| `address` | Number | 起始寄存器地址 |
| `value` | Number | 浮点数值 |
| `unit` | Number | 可选，1 到 247 |

```javascript
// Slider writing a temperature setpoint as a 32-bit float
function transmit(value) {
  return modbusWriteFloat(0x0010, value);
}
```

#### `modbusWriteRegisters(address, values, unit)`

把 16 位整数数组写入从 `address` 开始的连续保持寄存器。每个元素都像上面的 `value` 一样经过四舍五入并回绕到 16 位。`unit` 可选，范围 1 到 247。

```javascript
function transmit(value) {
  return modbusWriteRegisters(0x0020, [1, Math.round(value)]);
}
```

### CAN 总线辅助函数

#### `canSendFrame(id, payload)`

以给定的标识符和载荷发送任意 CAN 帧。

| 参数 | 类型 | 说明 |
|------|------|------|
| `id` | Number | CAN 标识符。0 到 0x7FF 作为 11 位标准 ID 发送；更高值被掩码为 29 位（0x1FFFFFFF）并作为扩展 ID 发送 |
| `payload` | Array 或 String | 载荷字节，可以是由数字（0–255）组成的数组，也可以是原始字符串。辅助函数会在 ID 后加上长度字节 |

```javascript
// Button sending a fixed command frame
function transmit(value) {
  return canSendFrame(0x200, [0x01, 0x00, 0xFF]);
}
```

```javascript
// Slider packing its value into a 3-byte payload
function transmit(value) {
  var v = Math.round(value);
  return canSendFrame(0x100, [0x01, (v >> 8) & 0xFF, v & 0xFF]);
}
```

#### `canSendValue(id, value, bytes)`

发送一个按大端字节序打包进 CAN 帧的数值。

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `id` | Number | 必填 | CAN 标识符 |
| `value` | Number | 必填 | 数值（四舍五入为整数） |
| `bytes` | Number | 2 | 载荷字节数，1 到 4 可得到正确数值。JavaScript 位移按 32 位进行，字节数更高时会重复低字节 |

```javascript
// Slider sending a 16-bit value on CAN ID 0x100
function transmit(value) {
  return canSendValue(0x100, value, 2);
}
```

```javascript
// Knob sending a 32-bit value on CAN ID 0x300
function transmit(value) {
  return canSendValue(0x300, value, 4);
}
```

### 将辅助函数与自定义逻辑结合

辅助函数返回的是字符串，因此可以拼接，也可以按条件选择：

```javascript
// Write different registers based on a toggle state
function transmit(value) {
  if (value)
    return modbusWriteRegister(0x0010, 1);  // Enable
  else
    return modbusWriteRegister(0x0010, 0);  // Disable
}
```

```javascript
// Send a CAN frame with a header byte and the widget value
function transmit(value) {
  return canSendFrame(0x150, [0xAA, Math.round(value) & 0xFF]);
}
```

## 输出面板布局

仪表盘在一个 Output Panel（输出面板）控件中显示输出控件，面板按自适应方式排布它们：

- 根据每个控件的最小宽度计算，控件自动紧凑排列进当前可用宽度能容纳的尽可能多的列中。
- 更大的 Button Size 以及旋钮（Knob）这类较高的控件会分到相应更大的格子。
- 如果控件超出可见区域，面板支持垂直滚动。

## 用摇杆驱动控件

操纵杆或游戏手柄可以替你操作滑块、旋钮、按钮和开关：摇杆推一下移动滑块，手柄按键按一下按钮。操纵杆直接作用于控件本身，因此控件的范围、发送函数和发送速率都与用鼠标操作时完全一样。你可以在项目编辑器中该控件页面的 **Joystick（摇杆）** 区域绑定，或者在 Joysticks 窗口中用 **Learn（学习）** 功能绑定。见 [摇杆](Joysticks.md)。

## 多数据源项目

在包含多台设备的项目中，目标设备来自该控件所属的 Output Panel 分组的数据源，而不是某个按控件设置的属性。分组中的每个控件都发往该分组对应的数据源。要向另一台设备发送，请把控件放进分配给那个数据源的 Output Panel 分组。

## 输出控件与动作的对比

输出控件和 [动作](Actions.md) 都会向已连接设备发送数据：

| 特性 | 输出控件 | 动作 |
|------|----------|------|
| 控件类型 | 5 种（按钮、滑块、开关、文本、旋钮） | 仅按钮 |
| 数据格式化 | JavaScript `transmit()` 函数 | 固定的 TX Data + EOL |
| 连续数值 | 支持（滑块、旋钮） | 不支持 |
| 定时器/自动重复 | 不支持 | 支持（5 种定时器模式） |
| 连接时自动执行 | 不支持 | 支持 |
| 版本属性 | （扩展功能） | 开源免费 |

## 限制

在输出控件中，滑块（Slider）、旋钮（Knob）或 Number 类型的 Text Field 会在发送函数运行前强制执行项目编辑器中设置的 Min 和 Max。无论数值来自指针、键盘还是驱动仪表盘的 API 客户端，`transmit()` 收到的值都不会超出该范围，因此函数内部无需自己再做范围检查。滑块和旋钮不能被拖过两端；Number 字段会拒绝越界值并给出提示。

Step 也作用于键盘对控件的调节。滑块、旋钮或 Number 字段获得焦点时，方向键和鼠标滚轮每次让数值移动一个 Step，按住 Shift 则移动十步。在 Number 字段中它们编辑文本，按回车发送。滚轮只作用于获得焦点的控件，因此滚动面板绝不会误动设定值。

这些限制是项目的一部分，`project.outputWidget.get` 会报告它们（`inputKind`、`minValue`、`maxValue`、`stepSize`、`units`），让远程客户端在驱动控件前先知道范围。控制台和 API 的原始写入不属于控件，因此不受这些限制约束。这些限制防的是输入失误，并不检查设备本身能接受什么。

## 状态反馈（State Feedback）

输出控件可以显示设备上报的状态。在项目编辑器中，选中控件，打开 **State Feedback（状态反馈）** 并设置 **State Source（状态源）**。默认情况下，输出控件显示的是**你**上次把它设置到的状态。设备却可能自行发生变化：联锁保护跳闸、有人用了现场面板、命令被拒绝。一旦发生这种情况，控件还在显示你上次点击的结果，而它传达的机器状态就不再真实。

把控件绑定到一个**状态源（state source）**后，它显示的就是设备上报的状态。将 **State Source** 设为一个数据集（设备帧里的一个具名数值）或一个表变量，然后选定具体的数据源。

以负载箱（load bank）为例。停止负载箱也会停掉它的冷却风扇，因为二者是在设备内部联锁的，而不是在 Serial Studio 中联锁的。把风扇的控制绑定到携带风扇状态的数据集上，负载箱一停机，控件就不会再声称风扇还在运转。

### On Value（开启值）

对于开关（Toggle）或自锁按钮，**On Value** 决定哪些读数算作“开”。

留空时，任何非零数字都算开。这对于上报 `1` 和 `0` 的数据集有效；但如果设备上报的是 `RUN`、`STOP` 这类文本，里面根本没有数字，那么即使设备正在运行也会被读成关。填上 `RUN` 后，控件就会精确匹配它，并自动按文本或按数值进行比较。

更复杂的判断（状态字中的某一位、阈值、迟滞回差）属于数据集自身的 [转换](Dataset-Transforms.md)，那正是它的职责所在。在那里算出一个干净的 `0` 或 `1`，然后把 **On Value** 留空即可。

### 等待与无数据（Waiting and No Data）

绑定了状态源的控件显示三种状态，而不是两种。

**live（实时）**：状态源正在上报，控件显示它报告的内容。

**waiting…（等待中…）**：你执行了操作，设备尚未确认。**Confirm Within (ms)（确认时限）** 设置这段等待持续多久（默认 3000，上限 120000）；接触器可能远不到一秒就吸合，而风扇可能要几秒。在这个窗口内，控件继续显示你要求的状态，反馈不会覆盖它。一旦状态源报告了你要求的状态，等待立即结束；否则等到 **Confirm Within** 超时结束——即使设备已经停止发送数据，也会按超时结束。

**no data（无数据）**：状态源还没有上报过，或者已经沉寂。控件变暗并明确标示这一点，因为当真实情况只是“我们没收到消息”时却显示“关”，正是这个功能要避免的故障。

反馈永远不会触发发送。反映设备状态不是操作员动作，因此绑定了反馈的控件不会陷入自我命令的循环。拖动绑定了反馈的滑块也绝不会被打断：反馈会被挂起，直到你松手。

如果你删掉了控件绑定的数据集或变量，项目仍会正常加载，控件也仍然能用，只是不再自动校正自己，同时问题列表（Problems）会报告这一情况。

## 应答命令（Acknowledged Commands）

输出控件可以为每条命令等待设备的回复。在项目编辑器中，选中控件并打开 **State Feedback**。状态反馈展示的是设备上报的状态，而**应答命令（acknowledged command）**回答的是一个更聚焦的问题：设备接受了我刚发出的这条命令吗？控件随每条命令发送一个编号，设备把它连同结果一起回传，控件据此显示该命令是已被确认（acknowledged）、被拒绝（refused），还是始终没有回应（unanswered）。

`transmit` 函数把该编号作为第二个参数接收：

```javascript
function transmit(value, token) {
  return "SP " + value + " " + token + "\n";
}
```

token 从 1 开始递增，到 32767 后回绕，永远不会为 0。忽略 `token` 的脚本照旧正常工作。

### 回复约定（The Reply Convention）

文本帧把回复放在最后三个字段中，并且在下一条命令到来之前，设备会在每一帧里重复最新一条回复：

```
42,18,0,OK
42,19,2,above limit
```

| 字段 | 含义 |
|------|------|
| Token | 命令携带的编号。携带其他 token 的回复会被忽略。 |
| Code | `0` 表示确认该命令；任何其他数字表示拒绝。 |
| Message | 显示在拒绝信息旁的可选文本，内部不含分隔符。 |

每个字段都是普通的数据集；如果不希望显示，可以用 **Hide on Dashboard（不在仪表盘显示）** 隐藏它们。在 **State Feedback** 下，依次选择 **Reply Token**、**Result Code**，以及可选的 **Reply Message**。一条回复必须同时具备 token 和 code。**Confirm Within (ms)** 设置控件的等待时长，回复等待的最低时限为 100 ms。

仪表盘在每个显示节拍（display tick）读取一次数据集，因此只发一次、不重发的回复在负载较重时可能被漏掉，随后就会被判定为未回应。

### 三种结果

| 读数显示 | 含义 |
|----------|------|
| acknowledged | 设备回传了该 token，且代码为 0。 |
| refused: *message* | 设备回传了该 token，但代码为其他数值。控件同时显示红色边框和提示气泡。 |
| unanswered | **Confirm Within** 时限耗尽仍没有携带该 token 的回复，无论是帧还在持续到达，还是设备已陷入沉寂。 |

在回复尚未返回期间，控件显示 **waiting…**。如果控件同时还绑定了状态源，那么在收到确认后，它会继续保持你要求的状态，直到状态源确认该状态或等待窗口结束；而在收到拒绝后，它立即回到设备上报的状态。

共享同一个 Reply Token 数据集的控件共用一个 token 计数器，因此两个控件绝不会等待同一个编号。结果的显示持续时间与该控件卡片（tile）的生命周期一致：切换工作区会将其丢弃，下一条命令重新开始计数。

`examples/Acknowledged Commands` 示例把一个 Arduino sketch 与一个 Blink 按钮和一个 Setpoint 输入框配对：尽管控件接受最高 100 的值，超过 80 的设定值会被 sketch 拒绝。

## 常见错误

### 仪表盘上没有出现控件

**现象：** 已在项目编辑器中配置了输出控件，但仪表盘上没有显示。

**解决方法：** 连接设备。输出面板仅在设备处于连接状态或打开了回放时才会出现在仪表盘上。同时检查这些控件是否位于某个 Output Panel 分组内。

### 设备收不到命令

**现象：** 控件可见且能交互，但设备不响应。

**解决方法：**
1. 检查 **控制台（Console）** 视图，确认有数据正在发出。
2. 确认发送函数返回的是带正确结束符的字符串（大多数设备期望 `\r\n`）。
3. 在多数据源项目中，确认控件位于分配给正确设备的 Output Panel 分组中。
4. 确认 sketch 确实在读取串口，且其波特率与连接一致；sketch 从不读取的一行数据，看起来就像一个坏死的控件。
5. 确认当前构建已包含输出控件扩展功能；若尚未实现，控件不会执行实际写入。

### 滑块发送命令过多

**现象：** 拖动滑块时设备不堪重负，或者串口缓冲区溢出。

**解决方法：** 滑块每秒最多发送 20 个值，即每 50 ms 一个。如果你的设备仍然跟不上，增大 Step，这样一次拖动产生的不同离散值数量就会减少。`transmit()` 调用无法拖延发送时机；返回空字符串则跳过这一次值。

### 发送函数未保存

**现象：** 关闭发送函数窗口时弹出提示 “No transmit function is defined.”（未定义发送函数）。

**解决方法：** 脚本无法编译，或者没有定义 `transmit(value)`。请定义返回字符串的 `function transmit(value)`；窗口底部的状态行会在满足条件时给出提示。

### 控件出现红色边框

**现象：** 一次发送之后，控件闪烁红色边框。

**解决方法：** 发送期间引发的运行时错误（看门狗超时、脚本异常或载荷超限）会让控件闪烁红色边框几秒钟；将鼠标悬停在上面即可阅读错误信息。

## 提示

对于内置“协议辅助函数”以外的协议，可以在同一脚本里紧挨着 `transmit()` 定义自己的辅助函数。辅助函数终究只是函数：如果仪表盘发出的字节不对，控制台会比设备更早把它们显示出来。

## 另请参阅

- [SDK 参考](SerialStudio-SDK.md)：`transmit()` 函数可返回的协议编码器（`modbusWriteRegister`、`canSendFrame`……）以及更广泛的脚本接口。
- [摇杆](Joysticks.md)：用摇杆或游戏手柄驱动滑块、旋钮、按钮和开关。
- [动作](Actions.md)：支持定时器的简单命令按钮。
- [项目编辑器](Project-Editor.md)：创建和配置项目的完整指南。
- [工具栏与按钮参考](Toolbar-Reference.md)：项目编辑器的添加控件按钮以及应用其余界面元素。
- [控件参考](Widget-Reference.md)：所有输入与可视化控件类型。
- [帧解析器脚本](Frame-Parser.md)：Lua 和 JavaScript 解析器参考。
- [设备](Devices.md)：配置设备连接。
- [设备声明](Device-Declarations.md)：由设备固件声明的控件。
