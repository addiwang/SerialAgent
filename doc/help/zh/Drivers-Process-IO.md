# Process I/O 驱动（扩展功能）

你有一个 Python 脚本、一个命令行工具或另一个会打印读数的程序，而内置驱动都不适用。Process I/O 会运行该程序并读取它的输出，就像这些字节是从串口收到的一样。如果你的 Arduino 或 ESP32 接在 USB 串口上，请改用 [UART 驱动](Drivers-UART.md)。

Process I/O 属于扩展功能（扩展功能，SerialAgent 按开源路线图逐步实现）。下方保留其完整技术用法说明，供该功能可用时参考。

在设置窗格中选择 Process I/O 驱动，然后设置**模式**（Mode）：

- **Launch Process**（启动进程模式）。SerialAgent 启动一个程序并读取它写入标准输出（stdout）的内容，即 Arduino 上 `Serial.println` 输出到的同一个流。Shell 脚本或 Python 程序都可以。
- **Named Pipe**（命名管道模式）。命名管道是一种类似文件的通道，一个程序向其中写入，另一个程序从中读取。SerialAgent 从其中读取数据，并在管道不存在时创建它。生产者就是打开同一路径进行写入的那个进程。

## 示例：接入 Python 数据生成器

将以下内容保存为 `sine.py`。它每秒约打印 100 次两个 CSV 数值：

```python
import time, math
t = 0
while True:
    t += 0.01
    print(f"{math.sin(t):.3f},{math.cos(t):.3f}", flush=True)
    time.sleep(0.01)
```

1. 在设置窗格中选择 **Process I/O** 驱动，将**模式**设为 **Launch Process**。
2. 将 **Executable**（可执行文件）设为 `python3`（如果在 Windows 上 PATH 中没有 `python3`，请使用 `python` 或 `py`），将 **Arguments**（参数）设为 `sine.py` 的完整路径。
3. 将**运行模式**（Operation Mode）设为快速绘图（Quick Plot），无需项目文件即可绘制逗号分隔的数值（见[运行模式](Operation-Modes.md)）。
4. 点击 Connect。SerialAgent 会询问 **Allow this project to launch programs?**（允许此项目启动程序吗？）；请回答 Yes（见下文“启动许可”）。

两条曲线（一条正弦、一条余弦）随即开始绘制。如果曲线保持平直，说明脚本仍在缓冲输出；`flush=True` 正是用来防止这一点的（见下文“常见陷阱”）。逐步设置说明见[协议设置指南](Protocol-Setup-Guides.md)中的 Process I/O 部分。

## Process I/O 的工作原理

SerialAgent 将程序写入 stdout 的任何内容视为传入字节。你从控制台发送的数据会进入程序的标准输入（stdin）。在 Launch 模式下，stderr 只显示在控制台中，绝不会作为帧被解析，因此向 stderr 输出日志诊断信息的程序不会破坏你的数据。

```mermaid
flowchart LR
    subgraph Launch[Launch mode]
        SS1[Serial Studio] -->|spawns| Child[Child process]
        Child -->|stdout| SS1
    end

    subgraph Pipe[Named pipe mode]
        Producer[Some process] -->|writes to| FIFO["/tmp/mypipe"]
        FIFO -->|reads from| SS2[Serial Studio]
    end
```

当每次连接都应启动一个全新进程时，使用 Launch 模式；当生产者已经在运行时，使用命名管道模式。SerialAgent 在读取每一块数据时为其打上时间戳，因此缓慢的生产者不会扭曲时间轴；参见[线程与计时保证](Threading-and-Timing.md)。

### Launch 模式配置

在设置窗格中，选中 Process I/O 驱动后，将**模式**设为 **Launch Process**。

| 设置项 | 控制内容 |
|---------|----------|
| **Executable**（可执行文件） | 要运行的程序路径，或仅写名称，由系统在 PATH 加上 GUI 应用常遗漏的常见安装目录中解析（Linux 上的 Homebrew、`/usr/local/bin`、`~/.local/bin`、snap 和 Flatpak 导出目录；Windows 上的 `WindowsApps` 和 Scoop shims） |
| **Arguments**（参数） | 命令行参数（以空白分隔；包含空格的参数需用双引号包裹） |
| **Working Dir**（工作目录） | 子进程启动时所在的目录（cwd）；可选 |

这些额外的搜索目录也会追加到子进程的 PATH 中，因此脚本即使由从桌面快捷方式启动的 SerialAgent 拉起，也能找到 `python3` 之类的程序。

### 启动许可（Launch consent）

Process I/O 的 Launch 模式以你的账户权限运行程序，因此在启动前会征得你的同意。当某个项目首次启动其程序时，SerialAgent 会询问 **Allow this project to launch programs?** 并指明程序名称。点击 Yes；该回答会针对该项目文件被记住，此后该项目再次连接时不再询问。无论由什么触发了启动——Connect 按钮、API 连接、重连、项目加载，或通过 API 设置的程序——都会出现该提示。控制回路（Control Loop）的 `system.exec` 也需要相同的按项目许可。

- **Yes** 启动 Process I/O 程序，并会自动重试一次在提示框打开期间被拒绝的那次连接。
- **No** 会阻止 Process I/O 启动，直到你重新打开项目或重启 SerialAgent。
- 在远程 API 客户端修改项目的脚本或程序，或加载项目之后，该项目记住的回答会在每个会话中被清除一次，因此下次启动时会重新询问。一旦你再次回答 Yes，同一会话内后续的远程修改不会改变这个已授予的状态。
- 在无界面（headless）运行时，命令行上指定的项目（`--headless`）可在该次运行中不经提示启动其程序。其他任何形式的无界面启动都会被拒绝，除非设置了 `SERIAL_STUDIO_API_AUTO_CONSENT=1`。

命名管道模式不启动任何程序，因此从不询问。

### 命名管道模式配置

在设置窗格中，选中 Process I/O 驱动后，将**模式**设为 **Named Pipe**。

| 设置项 | 控制内容 |
|---------|----------|
| **Pipe Path**（管道路径） | 文件系统路径（Linux/macOS）或管道名称（Windows） |

命名管道模式是只读的；写入路径（控制台发送）只存在于 Launch 模式。

在 Linux/macOS 上，如果路径尚不存在，SerialAgent 会在你连接时为你创建 FIFO（权限为 `0600`）。如果路径存在但不是 FIFO，连接会失败并弹出 **Pipe Error**（管道错误）对话框。你也可以预先自行创建 FIFO：

```sh
mkfifo /tmp/serialstudio_in
```

在 Windows 上，请使用标准前缀为管道命名：`\\.\pipe\serialstudio_in`。类 Unix 风格的路径会导致管道创建失败并弹出 **Pipe Error** 对话框。在 Windows 上，管道只接受一个写入者；在 Linux/macOS 上多个写入者可以共享一个 FIFO，但应该只有 SerialAgent 一个读取者，因为第二个读取者会抢走字节。在 Windows 上，SerialAgent 充当管道服务器并总是创建命名管道（字节模式、仅入站），然后等待写入者连接。在有写入者打开管道之前，连接一直保持 connecting（连接中）状态。在 Linux/macOS 上，FIFO 一旦以读方式打开就会报告已连接。

在 Named Pipe 模式下，**Pick Running Process…**（选择运行中的进程…）会列出正在运行的进程，并将 **Pipe Path** 填为 `/tmp/ss-<name>.fifo`（Windows 上为 `\\.\pipe\ss-<name>`），其中 `<name>` 是进程名转成小写后，除字母、数字、`_` 和 `-` 以外的字符全部替换为 `_` 得到的字符串。生产者仍必须自行打开该路径。

### 远程 API 命令

在 API 服务器启用时（默认关闭，TCP 端口 7777），TCP API 和应用内 AI 助手通过 `io.process.*` 作用域配置此驱动。路径会根据 [API 参考](API-Reference.md)中描述的 API 路径策略进行检查。

| 命令 | 参数 | 备注 |
|---------|------------|-------|
| `io.process.setMode` | `mode`（0 = Launch，1 = NamedPipe） | |
| `io.process.setExecutable` | `executable`（string） | 路径按 API 路径策略校验 |
| `io.process.setArguments` | `arguments`（string） | Shell 风格的参数字符串；双引号内的子串作为一个参数 |
| `io.process.setWorkingDir` | `workingDir`（string） | 路径按 API 路径策略校验 |
| `io.process.setPipePath` | `pipePath`（string） | 路径按 API 路径策略校验 |
| `io.process.listRunning` | 无 | 刷新并以 `name [pid]` 形式返回正在运行的进程 |
| `io.process.getConfig` | 无 | 返回 mode、executable、arguments、workingDir、pipePath |

这些命令只负责配置驱动；没有任何一个会启动程序。启动程序始终需要经过“启动许可”（见上文），无论是谁设置的程序，因此将数据源指向某个程序的远程客户端在未得到你的同意前仍无法运行它。

传输细节见 [API 参考](API-Reference.md)；命令安全分级见 [AI 助手](AI-Assistant.md)中的“安全分级”一节。

## 常见陷阱

- **有子进程在运行但没有曲线。** 子进程正在缓冲自己的输出。大多数运行时（C stdio、Python `print`）在 stdout 是管道而非终端时会采用块缓冲，因此缓冲区填满之前没有任何数据到达。请在每行后强制刷新：Python 中使用 `print(..., flush=True)`；C 中使用 `fflush(stdout)`；对于无法修改的程序，可用 `stdbuf -oL my_program`（Linux coreutils）强制按行缓冲输出。
- **提示 "Waiting for permission to launch" 或 "was denied for this project"。** “启动许可”提示框正处于打开状态，或者刚才回答了否。请回答该提示（回答“是”会重试连接），或者重新打开项目以便在拒绝后再次被询问。
- **提示 "Failed to start process" 或 `Executable "X" not found in PATH.`** 名称未能解析。请提供可执行文件的完整路径。
- **子进程立即退出。** SerialAgent 会排空剩余输出，显示标题为 `Process "<name>" stopped` 并附带退出码的对话框，然后断开连接。请先在普通终端中运行该程序以确认它能够启动。
- **参数包含空格。** Arguments 字段按空白分隔：包含空格的参数请用双引号包裹；单引号没有特殊作用。有些程序相对于工作目录读取文件，如果你的程序如此，请设置 **Working Dir**。
- **管道权限不足（Permission denied）。** 在 Linux/macOS 上，FIFO 继承文件系统权限。`chmod 666 /tmp/mypipe` 会向所有用户开放；更严格的权限要求读写双方共享同一个用户或用户组。
- **写入者退出后数据停止。** 当写入者关闭管道时，SerialAgent 会断开连接并显示 **Pipe Closed**（管道已关闭）对话框。再次点击 Connect 即可等待下一个写入者。写入者规则见上文“命名管道模式配置”。
- **管道缓冲区被填满。** Linux 管道默认缓冲 64 KB，写入速度超过 SerialAgent 处理速度的写入者会阻塞，直到读取者追上进度。如果生产者绝不能阻塞，请使用 TCP 套接字（见[驱动：网络](Drivers-Network.md)）。

## 延伸阅读

- [subprocess（Python 标准库）](https://docs.python.org/3/library/subprocess.html)

## 另请参阅

- [协议设置指南](Protocol-Setup-Guides.md)：分步的 Process I/O 设置，包含 Launch 和命名管道两种示例。
- [运行模式](Operation-Modes.md)：快速绘图是将脚本产生的临时 CSV 可视化的最简便方式。
- [帧解析器脚本](Frame-Parser.md)：用于解析生产者输出的任何内容。
- [驱动：网络](Drivers-Network.md)：当管道不够用时，用于更高速率的流式传输。
