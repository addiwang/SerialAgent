# 故障排除

控制台有文本显示而仪表盘一直空白，或者数值不对。请从[问题中心](Problem-Center.md)入手：按 **Ctrl+K**，然后输入 `Problem Center`。它会列出 Serial Studio 检测到的项目配置错误、链路状态和脚本错误，并附上对应的解决办法。**连接诊断**（同样位于 **Ctrl+K**）会为你检查端口权限、蓝牙状态和主机可达性。

## Arduino 打印了数值但仪表盘为空

先看最简单的例子：一个每条读数都以换行符结尾的草图。

```cpp
void setup() { Serial.begin(115200); }
void loop() { Serial.println("1.5,2.5,3.5"); delay(100); }
```

按下面的清单逐项排查，在第一个不通过的步骤停下来。

1. 在**设置面板**中，选择 **UART/COM** 作为连接方式，在**串口**（Windows 上为**串口（COM Port）**）下选中你的开发板，并把**波特率**设为 `Serial.begin()` 中的数值。默认是 9600。
2. 将**操作模式**设为**快速绘图（自动检测格式）**。这样草图里的逗号分隔行无需项目文件就能直接绘图。
3. 点击**连接**并观察控制台。如果文本出现在那里而仪表盘仍然空白，说明链路是通的，问题出在组帧或解析：继续查看“未检测到帧”和“数据显示为 0 或 NaN”。
4. 如果控制台保持空白，说明字节根本没到达：继续查看“已连接但无数据显示”。

以 `\n` 结尾的一行就是一帧，其中的逗号分隔数值就是数据集数值。[快速上手](Getting-Started.md)指南在快速绘图模式下端到端演示了这一过程，而[数据流](Data-Flow.md)定义了帧、解码器和解析器。

## 安装问题

### Windows：“Missing VCRUNTIME140.dll”或类似错误

Windows 报告缺少 Visual C++ 运行时。请从[微软下载页面](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist)安装 **Microsoft Visual C++ Redistributable**，然后重新启动 Serial Studio。

### macOS：“App is damaged and can't be opened”或“Unidentified developer”

macOS 因隔离属性（quarantine flag）阻止了该应用。对于“已损坏”错误，在终端中清除该标志后再次打开应用。把路径中的包名替换成 /Applications 中实际显示的名称（例如 GPL 构建对应 `Serial-Studio-GPL3.app`）。

```bash
xattr -cr "/Applications/Serial-Studio-Pro.app"
```

对于“无法识别的开发者”，打开**系统设置 > 隐私与安全性**，点击 Serial Studio 提示旁边的**仍要打开**，或者右键点击该应用并选择**打开**。

### Linux：AppImage 无法运行（“Permission denied”）

下载的文件还没有被标记为可执行。给它加上执行权限并运行：

```bash
chmod +x Serial-Studio-*.AppImage
./Serial-Studio-*.AppImage
```

### Linux：AppImage 报错“fuse: failed to exec fusermount”

AppImage 通过 FUSE 挂载自身，而主机没有可用的 FUSE 环境。把它解压后直接运行其中的内容：

```bash
./Serial-Studio-*.AppImage --appimage-extract
./squashfs-root/AppRun
```

### Linux：串口权限被拒绝

打开端口失败并提示“permission denied”。你的用户必须属于拥有串口设备的用户组：大多数发行版是 `dialout`，Arch 系系统是 `uucp`。

```bash
sudo usermod -a -G dialout $USER
```

注销后重新登录，然后运行 `groups` 确认。[串口权限](Linux-Installation.md)一文有详细说明。

## 连接问题

先运行**连接诊断**（**Ctrl+K**，然后输入 `Connection Diagnostics`）。它会报告被拒绝的串口权限并给出要执行的确切命令、关闭或未授权的蓝牙适配器，以及无法解析或拒绝连接端口的网络主机。参见[问题中心](Problem-Center.md)。

### 串口

#### 下拉列表中看不到端口

先在**设置面板**中选择 **UART/COM** 作为连接方式；端口列表属于这个驱动。如果仍然看不到开发板，说明操作系统也没看到它：

- **Windows：** 打开设备管理器（Win+X，然后选设备管理器），查看“端口（COM 和 LPT）”。黄色警告图标表示缺少驱动。常见的有：[CH340/CH341](https://www.wch-ic.com/downloads/CH341SER_EXE.html)、[FTDI](https://ftdichip.com/drivers/vcp-drivers/) 和 [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers)。
- **Linux：** 运行 `ls /dev/tty* | grep -E 'ttyUSB|ttyACM'`。如果端口在列表里但打不开，参见“Linux 串口权限被拒绝”。
- **macOS：** 运行 `ls /dev/tty.*`，查找 `usbmodem` 或 `usbserial`。

另外换一根线、换一个 USB 口试试。仅能充电的线只能给开发板供电，不会传输任何数据。

#### “Failed to open port”错误

另一个程序占用了这个端口，并且会一直占着直到你关闭它：Arduino IDE 串口监视器、PuTTY、Screen、Minicom、Tera Term，或者另一个 Serial Studio 实例。把它们全部关掉。如果没有其他程序在运行，拔掉设备，等几秒再插回去，然后重新选择端口。在 Linux 上请检查串口权限的修复方法。

#### 已连接但无数据显示

按顺序检查以下各项：

1. **波特率**与设备一致。默认是 9600；写有 `Serial.begin(115200)` 的草图需要设为 115200。如果不知道波特率，试试 9600、19200、38400、57600 和 115200。
2. 选中的端口是对的。拔掉设备，看哪一项消失了。
3. 设备确实在发送数据。在另一个终端中打开同一端口，或检查草图是否调用了 `Serial.println()`。
4. 在 UART 设置中，**Send DTR Signal（发送 DTR 信号）**默认开启。如果打开端口会导致你的开发板复位，请取消勾选它；许多 Arduino 开发板会在 DTR 变化时复位。如果原生 USB 开发板反而因此静默，就保持开启。
5. 控制台显示文本但仪表盘仍空白：帧分隔符不匹配。参见“未检测到帧”。

#### 控制台输出乱码或无法辨认

有数据到达，但控制台显示的是乱码而非可读文本。随机出现的带重音符号字符，或者散布的 `?` 和菱形符号，意味着 UART 时钟与设备在位时序上不一致：请把**波特率**调成与设备一致。

如果文本基本可读，只是每隔固定位置就有同样几个字符不对（例如度数符号每次都显示成两个奇怪字符），说明字节是完整到达的，设备发送了非 ASCII 字符，改波特率没有用。运行 **Ctrl+K** 中的 **Hex Display（十六进制显示）**查看原始字节。

### 网络套接字（TCP/UDP）

各字段说明请参见[网络套接字](Drivers-Network.md)。

#### 无法连接到 TCP 套接字

1. 确认**远程地址**和**远程端口**与设备一致，且**套接字类型**是 TCP 而不是 UDP。用 `ping <ip-address>` 检查地址。
2. 从终端测试监听端口：`telnet <ip-address> <port>`。“Connection refused”（连接被拒绝）表示设备没有在监听；卡住不动通常意味着防火墙丢弃了连接。
3. 放行 Serial Studio 通过防火墙：Windows Defender 防火墙（允许应用通过防火墙）、macOS 系统设置 > 隐私与安全性 > 防火墙，或 Linux 上的 `sudo ufw allow <port>`。
4. 检查电脑和设备是否处于同一网络。

#### UDP 收不到数据

最常见的原因是**本地端口**：它默认为 `0`，此时操作系统会随机挑一个端口，导致发往目标端口的数据到不了 Serial Studio。把它设为设备发送的目标端口。

如果这一项已经正确：

- 检查设备是发往这台电脑当前的 IP。DHCP 可能已经改掉了它（Windows 用 `ipconfig`，Linux 和 macOS 用 `ip addr`）。
- 放行 Serial Studio 通过防火墙；UDP 被拦的概率比 TCP 更高。
- 运行 Wireshark，看看数据报到底有没有到达本机。

### 蓝牙 LE

各字段说明请参见[蓝牙 LE](Drivers-Bluetooth-LE.md)。蓝牙 LE 属于基础功能。

#### 扫描时找不到 BLE 设备

许多 BLE 外设一旦与手机或其他应用连接，就会停止广播。先在别处断开该设备，给它断电重上电，并让它保持在电脑一两米范围内。然后确认电脑的蓝牙已开启，并运行**连接诊断**（**Ctrl+K**），它会报告蓝牙适配器是否关闭或未授权。

#### 已连接 BLE 但无数据

先选择**服务（Service）**，再选择承载遥测数据的**特征值（Characteristic）**——也就是带有 Notify（通知）属性的那个。Serial Studio 会在你选中特征值时启用其通知（写入 CCCD 描述符），因此不需要手动打开什么开关。仅支持 Indicate（指示）或没有 CCCD 的特征值不会送来任何数据。Serial Studio 不显示特征值的属性，因此你需要在固件代码里确认它们。

## 仪表盘与可视化问题

[问题中心](Problem-Center.md)会列出导致大多数控件空白或数值错误的项目配置问题：数据集缺少帧位置、两个数据集读取同一个索引、绘图坐标轴指向已删除的数据集，或者量程上下限颠倒。每条问题都带有**前往（Go To）**按钮，可直接在项目编辑器中打开待修改项。

### 数据显示为“0”或“NaN”

当数据集的帧索引超出解析器的输出范围或指向了错误的数值时，数据集就会显示 0 或 NaN。解析器返回的第一个值供给帧索引为 1 的数据集，第二个值供给索引 2，以此类推。“解析器返回的数值数量不正确”一节展示了如何定位这种不匹配。

如果索引没问题，那就是解析器本身出错了。解析器的错误会出现在控制台中，“解析器函数不工作”一节展示了如何记录它收到的内容。同时检查控制台中的原始帧是否与解析器预期的格式一致。

### 控件不显示或显示错误

- **控件的数据类型不对：** 加速度计控件恰好需要 3 个数据集（X、Y、Z），GPS 控件需要纬度和经度。仪表（Gauge）无法显示文本，条形图（Bar）也不适合无界数值。[控件参考](Widget-Reference.md)列出了每个控件的要求。
- **控件损坏：** 从项目中删除该控件，重新添加并重新配置。

### 更新后仪表盘布局错乱

加载由旧版 Serial Studio 保存的项目时，自定义的工作区布局会被有意重置为自动布局：空白残缺的自定义布局不如自动布局好用。重新排列好工作区并保存项目即可。如果是数据集或控件丢失（而不是移动了位置），请作为缺陷报告反馈。

## 帧解析问题

连接期间，[问题中心](Problem-Center.md)能区分两个不同的失败阶段：`bytes-without-frames` 表示分隔符与数据流不匹配，`frames-without-values` 表示有帧到达但解析器没有返回任何内容，而 `script.parser` 条目显示的是解析器自身的报错，或看门狗因其超出时间预算而将其关闭。

### 未检测到帧

控制台显示有字节到达，但仪表盘收不到帧。这通常是因为项目里的分隔符与设备发送的不一致。

1. 打开控制台查看字节。分隔符区分大小写，多一个空格也算不匹配；控制台的**Hex Display（十六进制显示）**命令（**Ctrl+K**）能显示隐藏字符。
2. 普通 `Serial.println` 以 `\r\n` 结尾，项目的默认结束分隔符 `\n` 可以覆盖它。以单独的 `\r` 结束行的设备需要在项目编辑器中修改结束分隔符。
3. 帧分隔符、解码器和解析器都在项目编辑器中按数据源设置（点击设置面板中的**项目编辑器**）：**帧检测方式**、**帧起始分隔符**和**帧结束分隔符**字段。**使用示例数据测试（Test With Sample Data）**让你粘贴一帧并调整检测设置，直到切分正确为止。
4. 对于二进制协议，**无分隔符（No Delimiters）**把每次捕获到的数据块当作一帧，这适合带长度前缀的协议；边界需要由解析器在内部找出。

### 解析器返回的数值数量不正确

**现象：** 部分控件停止更新而其他控件还在动，或者某个控件始终不显示数值，尽管有帧到达。

**原因：** 每个数据集读取一个帧索引，即其数值在解析器输出中的 1 起始位置。当解析器返回的数值少于某个数据集的索引时，该数据集什么都收不到并保留上一次的值，因此看起来像是卡住了而不是空白。常见原因包括：设备发送的字段数少于项目预期、分隔符不匹配，或者帧索引差了 1（第一个值的索引是 1，不是 0）。

**如何定位：**

1. 打开[问题中心](Problem-Center.md)。`short-frames` 警告会列出每个受影响的设备、其帧携带的数值数量、项目映射的最高帧索引，以及收不到数值的数据集。点击**前往**可打开第一个受影响项。
2. 在项目编辑器中打开该设备的帧解析器页面，点击**使用示例数据测试**。粘贴一帧真实数据。展开某一行：每个值都标有它的帧索引和读取它的数据集，而索引超出该帧范围的数据集会列为不在本帧中。

**修复方法：** 让设备发送所有预期数值，修正解析器或其分隔符，或者把受影响数据集的帧索引改为其数值在帧中的正确位置。

### 解析器函数不工作

控制台出现 `SyntaxError`、`TypeError` 或 Lua 报错，或者解析器返回了错误的数据。在项目编辑器中编辑解析器（点击设置面板中的**项目编辑器**），进入该设备的帧解析器页面，并在控制台查看其输出。

1. **记录解析器收到的内容。** `console.log()` 在 JavaScript 和 Lua 中都能用；输出会出现在控制台。

   ```javascript
   function parse(frame) {
       console.log("Type:", typeof frame, "Length:", frame.length, "Content:", frame);
       let result = frame.split(',');
       console.log("Result:", result);
       return result;
   }
   ```

2. **返回数组**（Lua 中为 table），而不是字符串：`return [1, 2, 3];` 可以，`return "1,2,3";` 不行。
3. **匹配解码器。** 数据源的**解码器**（项目编辑器、数据源设置；默认纯文本）决定了 `frame` 的类型。纯文本、十六进制和 Base64 给出字符串；Binary (Direct) 给出字节数组，在 JavaScript 中从 0 开始索引，在 Lua 中从 1 开始索引。对照表见[帧解析器脚本](Frame-Parser.md)。对字节数组调用字符串函数会产生“解析错误：string expected, got table / frame.split is not a function”一节中的报错。

### 解析错误：“string expected, got table”/“frame.split is not a function”

控制台在每一帧上反复打印以下错误之一：

- Lua：`bad argument #1 to 'byte' (string expected, got table)`
- Lua：`attempt to index a table value (local 'frame')`
- JavaScript：`TypeError: frame.split is not a function`（或 `frame.match`、`frame.charCodeAt`）

该数据源使用了 **Binary (Direct)** 解码器，它把原始字节值交给 `parse()`（Lua 中为 1 起始索引的 table，JavaScript 中为数组），但解析器代码却是按字符串输入编写的。

1. 直接按下标索引字节，不要使用字符串函数：

   ```lua
   -- Lua: frame[1] is the first byte (1-indexed)
   function parse(frame)
     if #frame < 4 then return {} end
     return {
       bit.bor(bit.lshift(frame[1], 8), frame[2]),
       bit.bor(bit.lshift(frame[3], 8), frame[4])
     }
   end
   ```

   ```javascript
   // JavaScript: frame[0] is the first byte (0-indexed)
   function parse(frame) {
       if (frame.length < 4) return [];
       return [(frame[0] << 8) | frame[1], (frame[2] << 8) | frame[3]];
   }
   ```

2. 对于多字节字段，用 `bit` 库和算术运算从字节表中解码，因为 LuaJIT 没有 `string.pack` 或 `string.unpack`：

   ```lua
   function parse(frame)
     if #frame < 4 then return {} end
     local value = bit.lshift(frame[1], 8) + frame[2]  -- big-endian uint16
     return { value }
   end
   ```

3. 如果设备发送的是文本，也可以在项目编辑器中把解码器切换为纯文本或十六进制。解码器和解析器必须对帧类型保持一致；解码器对照表见[帧解析器脚本](Frame-Parser.md)。

### 数据集转换不生效

**现象：** 你添加了 `transform(value)` 函数，但仪表盘仍然显示原始数值。

**调试步骤：**

1. **检查函数名是否为 `transform`。** 必须严格写成 `function transform(value)`（Lua）或 `function transform(value) {`（JavaScript）。名称区分大小写。

2. **在转换编辑器中点击应用（Apply）。** 只有点击“应用”后更改才会保存；不点应用直接关闭对话框会丢弃更改。

3. **使用内置测试区域测试。** 在输入字段输入一个原始值并点击测试。这里出现的错误必须先在函数里修好再应用。

4. **处理非数值数据集。** 当原始值能解析为数字时，转换收到的是数值，否则收到的是字符串。像 `"N/A"` 这样的非数值会以字符串形式传给 `transform()`，而不会被跳过，因此请确保你的函数能处理字符串情况。

5. **检查问题中心。** 产生错误的转换会在问题中心触发 `script.transform` 警告（[问题中心](Problem-Center.md)）。编译器自身的报错信息会进入应用程序日志，只有从终端启动 Serial Studio 时才能在终端里看到它。

6. **保存并重新加载项目。** 如果转换是在实时会话中应用的，保存可确保它持久保留。重新加载后，转换会自动重新编译。

完整参考请参见[数据集数值转换](Dataset-Transforms.md)。

### 解析缓慢/卡顿

超出时间预算的解析器会被看门狗关闭（在问题中心显示为 `script.parser` 条目）。要保持速度，请用 `split(",")` 代替正则表达式，返回扁平数组，并避免每帧都创建新对象。要测量耗时，可以对调用计时：

```javascript
function parse(frame) {
    let start = Date.now();
    let result = frame.split(',');
    let elapsed = Date.now() - start;
    if (elapsed > 1)
        console.log("Parse took", elapsed, "ms");
    return result;
}
```

对于 Lua 解析器，[帧解析器脚本](Frame-Parser.md)中介绍的 Fast（快速）模式运行快得多，但会禁用看门狗保护。

## CSV 播放器问题

### 无法打开 CSV 文件

Serial Studio 自己导出的文件总能打开，所以先录制一小段会话，把你的文件与它的导出文件对比。播放器要求有表头行，且第一列保存的是经过时间或它能识别的时间戳：例如 Serial Studio 导出中的 `Elapsed (s)`、名称里带单位的列（如 `time(ms)`），或者日期/时间字符串。导出文件是带字节顺序标记的 UTF-8。多数据源文件还需要先加载生成它的项目。可接受的格式详见 [CSV 导出与回放](CSV-Export-Playback.md)。

### 回放卡顿

CSV 播放器按原始采集速度回放，没有播放倍速控制。对于非常大或采样率很高的文件，请把文件拆分成较小的片段，或者只保留你需要的列。

## 扩展功能问题

### MQTT 连接失败

MQTT 属于扩展功能（SerialAgent 按开源路线图逐步实现），参见 [MQTT 订阅者](Drivers-MQTT.md)和 [MQTT 发布器](MQTT-Publisher.md)。在发布器表单中运行**测试连接**可在不影响实时发布的情况下探测代理服务器的可达性。

两个实例或两个数据源共用同一个客户端 ID 会互相把对方踢下线。如果 ID 不同，请检查代理服务器地址和端口、账号密码凭证以及 TLS 证书。

### Modbus 连接失败

Modbus 属于扩展功能。按顺序检查：

- **从站地址**与设备一致（1-247，默认 1）。
- **寄存器类型**、**起始地址**和**寄存器数量**与设备手册一致。
- RTU：波特率、校验位以及 RS-485 接线极性。TCP：IP 地址和端口。

参见[Modbus RTU 设置](Protocol-Setup-Guides.md)和[Modbus TCP 设置](Protocol-Setup-Guides.md)。

### CAN 总线问题

CAN 总线属于扩展功能。请对照总线检查波特率、两端的终端电阻、适配器是否被识别，以及 DBC 文件是否无格式错误地加载。参见 [CAN 总线设置](Protocol-Setup-Guides.md)。

### 关于扩展功能可用性的说明

Serial Agent 是完全开源（GPLv3）的版本，不设付费解锁，也没有试用期或许可证激活流程。本文标注为“扩展功能”的协议与组件（如 MQTT、Modbus、CAN 等）正按开源路线图逐步实现，具体以当前软件界面为准。如果项目引用了当前构建尚未启用的模块，相关连接或功能可能无法运行；你可以移除对应的扩展配置项后，使用基础串口、网络或快速绘图功能继续工作。

## 性能问题

### CPU 占用过高

常见原因是数据速率高、解析器繁重、控件太多，以及在较慢的 CPU 上使用 3D 控件。减少曲线图数量，在平面控件就能胜任的地方替换掉 3D 控件，并让解析器只做 `split(",")` 这类简单操作。降低曲线图的点数也有帮助（该设置在设置对话框的绘图页面）。

### 内存占用随时间不断增长

解析器如果维护一个全局数组而不限制其长度，它就会无界增长：

```javascript
let history = [];
function parse(frame) {
    history.push(frame);
    if (history.length > 1000)
        history.shift();
    return frame.split(',');
}
```

没有 `shift()` 这样的截断限制，`history` 会无限增长。长时间的会话以及很长的曲线历史保留点数也会占用更多内存。

### 帧率缓慢 / 仪表盘卡顿

3D Plot 是唯一渲染真实 3D 场景的控件，因此在不需要完整 3D 视图的地方，把它换成普通曲线图（Plot）或仪表（Gauge）。

仪表盘默认按 60 Hz 重绘，设置对话框绘图页面上的**UI 刷新率（Hz）**接受 1 到 240 的值。极高的数据速率仍会在两次重绘之间增加解析和更新数据集的 CPU 开销。

### Serial Studio 启动耗时很长

启动后超过 10 秒才显示窗口时，Serial Studio 会保存一份启动报告。打开[问题中心](Problem-Center.md)（**Ctrl+K**，然后输入 `Problem Center`）。其中一条信息级条目会给出本次启动耗时、最慢的启动阶段以及报告的完整路径。

报告是一个名为 `startup-<date>-<time>.txt` 的文本文件，保存在 Serial Studio 应用数据目录下的 `Diagnostics` 文件夹中，永远不会放在你的工作区文件夹里。它列出每个启动阶段及其耗时、Serial Studio 版本和操作系统，不包含任何你的数据。在 macOS 上，旁边还会保存一份 `.sample.txt` 调用栈采样文件。报告是在启动仍然卡住时写出的，因此被迫强制退出的启动也会留下报告。Serial Studio 只保留最新的五份报告。

提交缺陷报告时，请附上该报告以及（如果存在的）采样文件。

工作区文件夹位于外置硬盘或网络驱动器上时值得优先检查：当驱动器无响应时，操作系统可能会让启动一直等待它。当该文件夹完全无法使用时，Serial Studio 会在本次会话中改用临时文件夹工作，并在问题中心显示一条同时指明这两个文件夹的警告。本次会话的录制和导出文件都在临时文件夹中。重新连接驱动器并重启 Serial Studio，或者在设置对话框的**工作区文件夹**下选择另一个文件夹。

## 获取更多帮助

在 [GitHub Discussions](https://github.com/Serial-Studio/Serial-Studio/discussions) 上提问。如果是缺陷，先搜索[议题列表](https://github.com/Serial-Studio/Serial-Studio/issues)（包括已关闭的），然后按“高效报告缺陷”一节列出的细节[新建一个议题](https://github.com/Serial-Studio/Serial-Studio/issues/new)。[DeepWiki](https://deepwiki.com/Serial-Studio/Serial-Studio) 能根据代码仓库回答问题，不过它的回答可能与手册有出入。你也可以通过邮件联系开发者：alex@serial-studio.com。

## 高效报告缺陷

在议题中包含以下信息：

**系统信息：**
- [ ] Serial Studio 版本与构建信息。工具栏的**关于**按钮显示 `Version 4.0.3 (abcdef1)`；点击该行可复制包含提交哈希在内的完整构建标识。本地自行编译的构建会显示 `local build` 而不是提交哈希。
- [ ] 操作系统及版本
- [ ] 安装方式（官方二进制、从源码编译、AppImage 等）

**问题描述：**
- [ ] 问题的清晰描述
- [ ] 复现步骤（编号列表）
- [ ] 预期行为
- [ ] 实际行为

**附加信息：**
- [ ] 截图或屏幕录制（如适用）
- [ ] 控制台输出（从控制台面板复制）
- [ ] 示例项目文件（如果是特定项目的问题）
- [ ] 示例数据（几帧数据或 CSV 文件）

**优秀缺陷报告示例：**

```text
## Problem
Dashboard widgets show "NaN" instead of values

## System
- Serial Studio v4.0.3 (a1b2c3d)
- Windows 11 Pro
- Official binary installer

## Steps to Reproduce
1. Connect Arduino Uno via USB (COM3)
2. Configure: Baud 115200, delimiter: \n
3. Load attached project file
4. Open dashboard

## Expected
Gauges should show temperature values (20-30 C)

## Actual
All gauges show "NaN"

## Additional Info
- Console shows the parser error text
- Attached: project.json, sample_data.csv
- Screenshot: screenshot.png
```

## 另请参阅

- [快速上手](Getting-Started.md)：首次设置指南
- [设备](Devices.md)：连接配置
- [数据流](Data-Flow.md)：解析如何工作
- [帧解析器参考](Frame-Parser.md)：内置模板、Lua 和 JavaScript 解析器参考
- [控件参考](Widget-Reference.md)：控件要求与用法
- [常见问题解答](FAQ.md)：常见问题
