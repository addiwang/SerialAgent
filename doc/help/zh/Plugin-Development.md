# 插件开发

## 概述

你的设备不断打印读数，而你希望每一帧都存进数据库，或者想要一个 SerialAgent 本身不绘制的 FFT 窗口。插件就能做这件事：它是一个小程序（用 Python 最容易上手），由 SerialAgent 启动，并通过本机回环（localhost）与 SerialAgent 通信。

你可以用任何语言编写插件（Python、C++、Go、Rust、Node.js）。你在[扩展管理器](Extensions.md)中安装并启动它，点击工具栏上的**扩展**按钮即可打开扩展管理器。本页讲的是如何编写插件；如果只想安装插件，请参见[扩展](Extensions.md)。

插件和默认仓库属于基础功能，所有用户均可使用。添加、列出或移除其他仓库（仓库设置和 `extensions.*Repository` 命令）属于扩展功能（SerialAgent 按开源路线图逐步实现）。

## 插件的工作原理

```mermaid
flowchart LR
    A[Serial Studio] -->|"commands and frames (JSON lines), port 7777"| B[Plugin process]
    A -->|"optional frame streaming (needs grpc: true), port 8888"| B
```

1. 你从扩展管理器安装插件。
2. 在扩展管理器中打开该插件，点击**运行**。
3. 如果 API 服务器处于关闭状态，SerialAgent 会弹出“需要 API 服务器”提示。点击**是**会开启它并启动插件；点击**否**则取消启动。
4. 插件连接到 SerialAgent，开始发送命令或读取数据。
5. 点击**停止**（或退出 SerialAgent）即可结束插件。

设备断开连接时，SerialAgent 还会停止正在运行的插件，并在设备重新连接时再启动它们——但你自己手动停掉的、或自行退出的插件除外。在部署包会话中插件不会运行，参见[操作员部署](Operator-Deployments.md)。

API 服务器是 SerialAgent 对外暴露给脚本的本地服务器。它默认关闭，监听 7777 端口。gRPC 服务器（8888 端口，一种高速流式协议，只有在极高帧率下才需要）只在 API 服务器开启时运行。如果你自己启动脚本，或者用 `nc` 做测试，请先打开**首选项 > 常规 > API 与插件 > 启用 API 服务器**。端口就是它下方的 **API 服务器端口**字段。

## 快速上手

### 最小 Python 插件（TCP/JSON）

创建一个文件夹，放入两个文件。

`info.json`：

```json
{
  "id": "my-first-plugin",
  "type": "plugin",
  "title": "My First Plugin",
  "description": "Prints connection status every second.",
  "author": "Your Name",
  "version": "1.0.0",
  "entry": "plugin.py",
  "runtime": "python3",
  "terminal": true,
  "files": ["info.json", "plugin.py"]
}
```

`plugin.py`：

```python
import json
import socket
import time

sock = socket.create_connection(("127.0.0.1", 7777))
lines = sock.makefile("r")

def send_command(command, params=None):
    msg = {"type": "command", "id": "1", "command": command}
    if params:
        msg["params"] = params
    sock.sendall((json.dumps(msg) + "\n").encode())
    while True:
        msg = json.loads(lines.readline())
        if msg.get("type") == "response" and msg.get("id") == "1":
            return msg

while True:
    result = send_command("io.getStatus")
    print(f"Connected: {result.get('result', {}).get('isConnected')}")
    time.sleep(1)
```

当设备正在传输数据时，服务器还会在同一个套接字上推送帧批次、原始数据和生命周期事件。像上面那样逐行读取并按 `id` 匹配响应，就能把两者区分开。参见[服务器推送消息](API-Reference.md)。

想花两分钟试一下：开启 API 服务器（**首选项 > 常规 > API 与插件 > 启用 API 服务器**），保存 `plugin.py` 并运行 `python3 plugin.py`。在设备连接之前，它会每秒打印一次 `Connected: False`，连接后变成 `True`。虽然功能不多，但它已经是一个插件了。

如果想改为从扩展管理器运行它，文件夹里还需要一个 `manifest.json`，以及 `plugin.py` 的 SHA-256 摘要；通过扩展管理器安装本地文件夹属于扩展功能（SerialAgent 按开源路线图逐步实现）。上面的 `info.json` 只列了 `plugin.py` 文件名而没有摘要，需要先补上（参见文件摘要和测试你的插件）。从扩展管理器启动时，会打开一个终端窗口，而且插件只在设备连接期间运行，因此它会打印 `Connected: True`。

### 最小 Python 插件（gRPC）

如果需要持续不断地流式传输帧，请使用 gRPC。TCP/JSON 示例已经足够起步，等你确实需要高帧率时再回来看这一节。

你需要 `pip install grpcio grpcio-tools` 以及两个生成的桩文件；生成用的 `protoc` 命令见 [gRPC 服务器](gRPC-Server.md)指南。

`info.json`：

```json
{
  "id": "my-grpc-plugin",
  "type": "plugin",
  "title": "My gRPC Plugin",
  "description": "Streams frames via gRPC.",
  "author": "Your Name",
  "version": "1.0.0",
  "entry": "plugin.py",
  "runtime": "python3",
  "grpc": true,
  "files": [
    "info.json",
    "plugin.py",
    "serialstudio_pb2.py",
    "serialstudio_pb2_grpc.py"
  ]
}
```

`plugin.py`：

```python
import grpc
import serialstudio_pb2 as pb
import serialstudio_pb2_grpc as rpc

channel = grpc.insecure_channel("localhost:8888")
stub = rpc.SerialStudioAPIStub(channel)

print("Streaming frames...")
for batch in stub.StreamFrames(pb.StreamRequest()):
    for frame in batch.frames:
        print(frame.frame)
```

任何 API 命令也可以通过 gRPC 执行：`stub.ExecuteCommand(pb.CommandRequest(id="1", command="io.getStatus"))`。

### 选择传输方式

| 传输方式 | 端口 | 适用场景 | 启用方法 |
|-----------|------|------------|---------------|
| TCP/JSON | 7777 | 命令、生命周期事件和你的第一个插件。 | 开启 API 服务器。参见 [API 参考](API-Reference.md)。 |
| gRPC | 8888 | 持续不断的帧流式传输。 | 开启 API 服务器，并在 `info.json` 中设置 `"grpc": true`。参见 [gRPC 服务器](gRPC-Server.md)。 |

## 插件目录结构

每个插件放在仓库内自己的文件夹里：

```
plugin/my-plugin/
  info.json          # Required: metadata and entry point
  plugin.py          # Entry point script
  requirements.txt   # Optional: Python dependencies
  run.sh             # Optional: launcher for macOS/Linux
  run.cmd            # Optional: launcher for Windows
  serialstudio_pb2.py       # Optional: gRPC stubs
  serialstudio_pb2_grpc.py  # Optional: gRPC stubs
```

### 启动脚本

启动脚本（`run.sh` 或 `run.cmd`）用于把依赖安装到本地虚拟环境（venv）、设置环境变量，或者不依赖运行时直接启动原生二进制文件。这种情况下在 `info.json` 中设置 `"runtime": ""`。如果省略 `runtime`，SerialAgent 会用 `python3` 来运行 `run.sh`。

`run.sh`：

```bash
#!/bin/bash
cd "$(dirname "$0")"

if [ ! -d "venv" ]; then
    python3 -m venv venv
    ./venv/bin/pip install -r requirements.txt
fi

./venv/bin/python plugin.py
```

`run.cmd` 遵循相同的模式，使用 `python -m venv venv`、`venv\Scripts\pip` 和 `venv\Scripts\python`。

## info.json 参考

| 字段 | 必填 | 说明 |
|-------|----------|-------------|
| `id` | 是 | 唯一标识符（小写字母、连字符）。在所有扩展中必须唯一。 |
| `type` | 是 | 必须为 `"plugin"`。 |
| `title` | 是 | 在扩展管理器中显示的名称。 |
| `description` | 是 | 显示在卡片上的简短描述。 |
| `author` | 是 | 作者姓名或组织名称。 |
| `version` | 是 | 语义化版本号字符串（例如 `"1.0.0"`）。 |
| `license` | 否 | 许可证标识符（例如 `"MIT"`、`"GPL-3.0"`）。 |
| `category` | 否 | 用于在扩展管理器中筛选的分类。 |
| `screenshot` | 否 | 预览图片的相对路径。 |
| `files` | 是 | 要安装的相对文件路径数组，必须包含 `info.json` 本身。除 `info.json` 外的每个文件还需要 SHA-256 摘要，参见打包与分发。 |
| `entry` | 是 | 脚本或二进制入口点（例如 `"plugin.py"`、`"run.sh"`）。 |
| `runtime` | 否 | 运行 `entry` 的程序（例如 `"python3"`）。默认值：`python3`。原生二进制文件和启动脚本请用 `""`。 |
| `terminal` | 否 | 设为 `true` 时，在系统终端窗口中启动插件，方便你在调试时查看输出和错误；此时输出去向是该窗口而不是插件日志。默认值：`false`。在 macOS 上会在“终端”应用中打开入口文件，`runtime` 不生效，因此请提供一个带 shebang 的启动脚本。在 Linux 上，SerialAgent 依次尝试 `x-terminal-emulator`、`gnome-terminal`、`konsole`、`xfce4-terminal` 和 `xterm`，若都未安装则无终端运行。 |
| `grpc` | 否 | 插件使用 gRPC（8888 端口）时设为 `true`。不支持 gRPC 的构建会拒绝启动该插件。默认值：`false`。 |
| `platforms` | 否 | 按平台覆盖的配置（参见平台特定构建）。 |
| `dependencies` | 否 | `{name, executables, url, pip}` 对象数组。SerialAgent 在启动前检查 `executables` 是否存在于 `PATH` 中。 |
| `icon` | 否 | 图片的相对路径，显示在扩展管理器已安装插件列表中插件名称旁边。 |

启动前，SerialAgent 会在 `PATH` 中查找每个 `executables` 条目；如果一个都找不到，会显示“缺少依赖”对话框并附上指向 `url` 的链接（点击**是**会打开该网页，但无论点哪个启动都会被取消）。带 `pip` 键的条目会跳过这项检查；SerialAgent 自己并不会运行 `pip`，它只在不存在 `venv` 文件夹时记录一条“[Setup] Installing required packages”日志，因此请在你的启动脚本里安装依赖包：

```json
"dependencies": [
  { "name": "Python", "executables": ["python3", "python"], "url": "https://www.python.org/downloads/" }
]
```

### 完整示例

```json
{
  "id": "signal-analyzer",
  "type": "plugin",
  "title": "Signal Analyzer",
  "description": "Real-time FFT and spectral analysis of incoming data.",
  "author": "Example Corp",
  "version": "2.1.0",
  "license": "MIT",
  "category": "Analysis",
  "screenshot": "screenshot.png",
  "entry": "plugin.py",
  "runtime": "python3",
  "grpc": true,
  "files": [
    "info.json",
    "plugin.py",
    "analyzer.py",
    "serialstudio_pb2.py",
    "serialstudio_pb2_grpc.py",
    "requirements.txt",
    "screenshot.png"
  ],
  "platforms": {
    "darwin/*":    { "entry": "run.sh",  "runtime": "", "files": ["run.sh"] },
    "linux/*":     { "entry": "run.sh",  "runtime": "", "files": ["run.sh"] },
    "windows/*":   { "entry": "run.cmd", "runtime": "", "files": ["run.cmd"] }
  }
}
```

## 平台特定构建

一个插件可以为不同的操作系统和架构设置不同的入口点。在 `info.json` 的 `platforms` 字段中进行配置：

```json
"platforms": {
  "darwin/*":        { "entry": "run.sh",  "runtime": "", "files": ["run.sh"] },
  "linux/x86_64":   { "entry": "run.sh",  "runtime": "", "files": ["run.sh", "bin/analyzer-linux-x64"] },
  "linux/arm64":    { "entry": "run.sh",  "runtime": "", "files": ["run.sh", "bin/analyzer-linux-arm64"] },
  "windows/*":      { "entry": "run.cmd", "runtime": "", "files": ["run.cmd", "bin/analyzer.exe"] }
}
```

平台键使用 `os/arch` 或 `os/*`（用于通用构建）格式。`darwin` 代表 macOS。

| 键 | 匹配范围 |
|-----|---------|
| `darwin/*` | macOS（任意架构） |
| `darwin/arm64` | 仅限 macOS Apple Silicon |
| `linux/x86_64` | Linux x86_64 |
| `linux/arm64` | Linux ARM64（树莓派等） |
| `windows/*` | Windows（任意架构） |
| `windows/x86_64` | 仅限 Windows x86_64 |
| `*` | 任意平台（通用回退） |

匹配顺序：先找精确的 `os/arch` 键，再找 `os/*`，最后找 `*`。

- 安装时，平台特定的 `files` 会与基础 `files` 数组**合并**。
- 如果插件没有匹配的平台条目，**安装**按钮会被禁用，并显示**不可用**徽标。
- 如果没有 `platforms` 字段，则假定插件在所有平台上都能工作。

## 状态持久化

插件状态（窗口位置、设置、配置）会与控件布局数据一起保存在项目文件中。不同项目可以有不同的插件配置。

SerialAgent 自己绝不会主动调用 `extensions.saveState`。在有值得恢复的改动之后，请从你的插件里调用它，不要只在 `disconnected` 事件里保存：设备断开时 SerialAgent 会停止运行插件，在断开事件里保存可能与关闭流程发生竞争。插件启动时以及设备连接时都应调用 `extensions.loadState`，因为项目可能已经变了。在 API 安全分级表中，这两条命令都属于确认级（Confirm-tier），因此由 AI 驱动的插件可能会遇到确认提示。

`send_command` 是快速上手里的辅助函数：

```python
send_command("extensions.saveState", {
    "pluginId": "my-plugin",
    "state": {"windowX": 100, "windowY": 200, "zoom": 1.5}
})

result = send_command("extensions.loadState", {"pluginId": "my-plugin"})
state = result.get("result", {}).get("state", {})
```

### 自动重启

设备断开时正在运行的插件，会在下次连接时重新启动——你自己手动停掉的除外。在设备保持连接期间自行退出的插件，也不会被自动重启。

## 生命周期事件

API 服务器会把事件作为独立的 JSON 行广播给所有已连接的 TCP/JSON 客户端。gRPC 客户端收不到这些事件；它们可以改为轮询 `io.getStatus` 或观察流活动。

| 事件 | 触发时机 | 插件典型动作 |
|-------|------|----------------------|
| `{"event": "connected"}` | I/O 连接建立 | 开始处理、恢复状态 |
| `{"event": "disconnected"}` | I/O 连接断开 | 暂停处理 |

断开连接时 SerialAgent 也会终止插件进程，所以把 `disconnected` 当作一个短促的预警，而不是单纯的暂停钩子。从套接字的行读取器里读取这些事件（`lines = sock.makefile("r")`，如最小 Python 插件所示）：

```python
for line in lines:
    msg = json.loads(line)
    if msg.get("event") == "connected":
        on_device_connected()
    elif msg.get("event") == "disconnected":
        on_device_disconnected()
```

## 扩展管理器 API

插件也可以用下面这组 API 命令来驱动扩展管理器：

| 命令 | 说明 |
|---------|-------------|
| `extensions.list` | 列出所有可用扩展。 |
| `extensions.getInfo` | 获取指定扩展的详细信息（`extensionId`）。 |
| `extensions.install` | 按索引安装扩展（`addonIndex`）。 |
| `extensions.uninstall` | 按索引卸载扩展（`addonIndex`）。 |
| `extensions.refresh` | 从所有仓库刷新目录。 |
| `extensions.saveState` | 把插件状态保存到项目（`pluginId`、`state`）。 |
| `extensions.loadState` | 从项目读取插件状态（`pluginId`）。 |
| `extensions.listRepositories` | 列出仓库 URL（扩展功能）。 |
| `extensions.addRepository` | 添加仓库（`url`；扩展功能）。 |
| `extensions.removeRepository` | 移除仓库（`index`；扩展功能）。 |

## 测试你的插件

### 手动测试

开发过程中，开启 API 服务器并自己运行 `python3 plugin.py` 即可调试。下面的步骤通过扩展管理器安装插件，其中通过仓库设置添加本地仓库属于扩展功能（SerialAgent 按开源路线图逐步实现）。

1. 创建一个文件夹，放入你的 `info.json` 和插件文件，并在旁边放一个 `manifest.json`（参见打包与分发）。
2. 在仓库设置中用**浏览**把这个文件夹添加为仓库，然后点击插件上的**安装**。
3. 在扩展管理器详情视图中点击**运行**。
4. 在扩展管理器详情视图的日志里查看插件输出和错误，或者设置 `"terminal": true` 在弹出的终端窗口里查看。

手动把文件复制进 Extensions 文件夹是行不通的：扩展管理器拒绝运行未经 SerialAgent 正式安装的插件。

### 测试 API 连接

在动手写完整插件之前，先单独测一下连接。macOS 和 Linux 自带 `nc`（netcat）；在 Windows 上，改用 `python plugin.py` 运行前面的最小 Python 插件即可。

```bash
# TCP/JSON
echo '{"type":"command","id":"1","command":"io.getStatus"}' | nc localhost 7777

# gRPC (grpcurl is a command-line gRPC client)
grpcurl -plaintext localhost:8888 serialstudio.SerialStudioAPI/ListCommands
```

### 常见问题

| 问题 | 原因 | 解决办法 |
|---------|-------|-----|
| 连接被拒绝 | 脚本在 SerialAgent 之外自行启动，而 API 服务器处于关闭状态 | 打开**首选项 > 常规 > API 与插件 > 启用 API 服务器**。端口在它下方的 API 服务器端口字段里（默认 7777）。 |
| `grpcio` 导入错误 | 未安装依赖包 | `pip install grpcio grpcio-tools` |
| 插件立即退出 | 未捕获的异常，不看输出根本发现不了 | 查看扩展管理器详情视图上的日志，或设置 `"terminal": true` 在终端窗口里观察。 |
| 没有帧流过来 | 设备未连接、API 服务器未开启，或 gRPC 插件漏写了 `"grpc": true` | 连接设备。对 gRPC 插件，确认 API 服务器已开启且 `info.json` 中有 `"grpc": true`。 |

## 打包与分发

### 仓库结构

```
my-extensions-repo/
  manifest.json
  plugin/my-plugin/
    info.json
    plugin.py
    run.sh
    run.cmd
    requirements.txt
    screenshot.png
```

### manifest.json

```json
{
  "version": 1,
  "repository": "My Extensions",
  "extensions": [
    "plugin/my-plugin/info.json"
  ]
}
```

### 文件摘要

SerialAgent 拒绝安装任何无法验证的文件，本地文件夹也不例外。`files` 中除 `info.json` 之外的每个文件都需要一个 64 字符十六进制 SHA-256 摘要（大写会归一化为小写）。可以直接内联写：

```json
"files": [
  "info.json",
  { "path": "plugin.py", "sha256": "<64 lowercase hex characters>", "size": 1234 }
]
```

也可以让 `files` 保持为纯字符串列表，在旁边加一个 `sha256` 表：

```json
"sha256": { "plugin.py": { "sha256": "<64 lowercase hex characters>", "size": 1234 } }
```

如果 `info.json` 之外的任何文件缺少摘要或摘要格式错误，SerialAgent 会拒绝整个扩展，问题中心会显示“Extension ... cannot be verified”（扩展……无法验证）警告。

### 托管方式

仓库设置和 `extensions.addRepository` 属于扩展功能（SerialAgent 按开源路线图逐步实现）。

- **GitHub**：推送到一个仓库，分享原始 manifest URL，例如 `https://raw.githubusercontent.com/your-org/extensions/main/manifest.json`。
- **本地文件夹**：开发期间在仓库设置中用**浏览**指向一个本地文件夹。
- **任意 https:// Web 服务器**：`files` 中的相对路径会相对于 `info.json` 的 URL 解析。普通的 `http://` 会被拒绝，提示“仓库必须是本地文件夹或 https:// URL”。

### 安装路径

已安装的插件位于 SerialAgent 工作区文件夹下的 `Extensions/plugin/your-plugin/` 目录中，工作区文件夹默认为 `Documents/Serial Studio`（Windows：`Documents\Serial Studio`）。
