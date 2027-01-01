# gRPC 服务器

## gRPC 在 SerialAgent 中的作用

gRPC 服务器内置在开源版本中，可直接使用。

你的 Arduino 打印数值，SerialAgent 将它们绘成曲线。gRPC 用于下一步：用你自己的程序（用 Python、Go、C++ 或任何其他语言编写）读取这些帧（设备打印的一行数值，解析为各个字段）或控制 SerialAgent。构建看板并不需要它。

SerialAgent 通过 gRPC（一种二进制协议）在端口 8888 上公开其全部命令集。命令是具名操作，例如报告设备是否已连接的 `io.getStatus`。[TCP/JSON API](API-Reference.md)（端口 7777）上能运行的任何命令，也可以通过 gRPC 运行。

## 开启 gRPC

在 API 服务器开启之前，端口 8888 一直处于关闭状态，而 API 服务器默认关闭。在那之前，客户端会得到 "connection refused"（连接被拒绝）。

1. 点击工具栏上的 **Preferences（偏好设置）**。
2. 在 **General（常规）** 选项卡中，向下滚动到 **API & Plugins（API 与插件）** 部分。
3. 打开 **Enable API Server（启用 API 服务器）**。

该开关立即生效：TCP/JSON 服务器在 **API Server Port** 设置的端口（1024-65535，默认 7777）上打开，gRPC 服务器同时也在端口 8888 上打开。gRPC 端口是固定的，不随 **API Server Port** 变化。关闭该开关，两者都会关闭。如果另一个程序已经占用端口 8888，SerialAgent 会显示 "Unable to start gRPC server" 对话框（"Failed to bind to ..."），gRPC 服务器保持关闭。

> **从源码构建？** 只有使用 `-DENABLE_GRPC=ON` 时才会编译进 gRPC，而 CMake 默认为 `OFF`。没有它，端口 8888 永远不会打开，**API & Plugins** 中也没有 **Export Protobuf File** 一行。8888 端口出现 "Connection refused" 表示 API 服务器开关未打开，或者该构建未包含 gRPC。

## 快速开始（grpcurl）

[grpcurl](https://github.com/fullstorydev/grpcurl) 是一个命令行 gRPC 客户端。运行它之前，请把 [`serialstudio.proto`](https://github.com/Serial-Studio/Serial-Studio/blob/master/doc/grpc/serialstudio.proto) 下载到当前文件夹。服务器不提供反射（reflection），所以 grpcurl 需要该文件来了解服务定义。

```bash
# List available commands
grpcurl -plaintext -import-path . -proto serialstudio.proto \
  -d '{}' localhost:8888 serialstudio.SerialStudioAPI/ListCommands

# Execute a command
grpcurl -plaintext -import-path . -proto serialstudio.proto \
  -d '{"command":"io.getStatus","id":"1"}' \
  localhost:8888 serialstudio.SerialStudioAPI/ExecuteCommand

# Stream frames (Ctrl+C to stop)
grpcurl -plaintext -import-path . -proto serialstudio.proto \
  -d '{}' localhost:8888 serialstudio.SerialStudioAPI/StreamFrames
```

`ListCommands` 返回你可以传给 `ExecuteCommand` 的所有命令名称，[API 参考](API-Reference.md)对每个命令都有说明。`io.getStatus` 报告设备是否已连接。在设备发送数据之前，`StreamFrames` 不会打印任何内容。

## 快速开始（Python）

在运行流式循环之前，先连接一台设备，或启动一个会产生帧的项目（见[快速入门](Getting-Started.md)）。按照 grpcurl 快速开始中的方法下载 `serialstudio.proto`，然后安装软件包并生成存根（stub）：

```bash
pip install grpcio grpcio-tools
python -m grpc_tools.protoc -I. --python_out=. --grpc_python_out=. serialstudio.proto
```

```python
import grpc
import serialstudio_pb2 as pb
import serialstudio_pb2_grpc as rpc

channel = grpc.insecure_channel('localhost:8888')
stub = rpc.SerialStudioAPIStub(channel)

resp = stub.ExecuteCommand(pb.CommandRequest(id="1", command="io.getStatus"))
print(resp.result)

# Each message is a FrameBatch
for batch in stub.StreamFrames(pb.StreamRequest()):
    for frame in batch.frames:
        print(frame.timestamp_ms, frame.frame)
```

## 服务定义

该服务是包 `serialstudio` 中的 `SerialStudioAPI`，定义在 [`doc/grpc/serialstudio.proto`](https://github.com/Serial-Studio/Serial-Studio/blob/master/doc/grpc/serialstudio.proto) 中。

| RPC               | 说明 |
|-------------------|-------------|
| `ExecuteCommand`  | 执行单个 API 命令并获取结果。 |
| `ExecuteBatch`    | 在一个请求中执行多个命令。 |
| `StreamFrames`    | 实时推送已解析帧的服务器流式 RPC。 |
| `StreamRawData`   | 推送设备原始字节的服务器流式 RPC。每条消息是一个 `RawBatch`，其 `packets` 包含 `data`（字节）和 `timestamp_ms`（单调时钟，同 `FrameData`）。 |
| `WriteRawData`    | 向已连接的设备发送原始字节。 |
| `ListCommands`    | 列出所有可用的 API 命令。 |

**限制**

| 限制 | 数值 |
|-------|-------|
| 每个 `FrameBatch` 的帧数 | 4096 |
| 单次 `WriteRawData` 的有效载荷 | 1 MiB |
| 帧和原始数据各自的服务器端队列 | 各 4096 条；队列满时丢弃新条目 |

## 生成客户端存根

从 SerialAgent 仓库下载 `doc/grpc/serialstudio.proto`，然后为你的语言生成存根。Python 命令见上文“Python 快速开始”：

```bash
# C++
protoc -I. --cpp_out=. --grpc_out=. --plugin=protoc-gen-grpc=grpc_cpp_plugin serialstudio.proto

# Go
protoc -I. --go_out=. --go-grpc_out=. serialstudio.proto

# Java
protoc -I. --java_out=. --grpc-java_out=. serialstudio.proto

# C# / .NET
protoc -I. --csharp_out=. --grpc_out=. --plugin=protoc-gen-grpc=grpc_csharp_plugin serialstudio.proto
```

## 帧流

gRPC 服务器中的 `StreamFrames` 为每个客户端提供独立的流，而 TCP/JSON 服务器向每个已连接客户端广播 JSON 行。服务器只在至少有一个客户端正在流式接收时才为帧排队，因此晚连接的客户端会错过更早的帧，你的流中断期间发出的帧也不会重发。

```python
import time
import grpc
import serialstudio_pb2 as pb

def stream_with_retry(stub):
    while True:
        try:
            for batch in stub.StreamFrames(pb.StreamRequest()):
                for frame in batch.frames:
                    print(frame.timestamp_ms, frame.frame)
        except grpc.RpcError as e:
            if e.code() == grpc.StatusCode.UNAVAILABLE:
                time.sleep(1)
                continue
            raise
```

每条流消息是一个 `FrameBatch`，其 `frames` 字段包含一个或多个 `FrameData` 条目：

| 字段          | 类型            | 含义 |
|----------------|-----------------|---------|
| `frame`        | protobuf `Struct` | 解析后的帧，等价于一个 JSON 对象。 |
| `timestamp_ms` | integer         | 帧在单调时钟上的毫秒时间戳。它不是墙上时钟时间；请用它计算间隔，而不是日期。 |

## 外部连接

gRPC 服务器没有自己的外部访问设置。它遵循 **Preferences → General → API & Plugins** 中的 **Allow External API Connections（允许外部 API 连接）**：

| Allow External API Connections | TCP/JSON (7777)  | gRPC (8888)      |
|--------------------------------|------------------|------------------|
| 关闭（默认）                  | `127.0.0.1:7777` | `127.0.0.1:8888` |
| 开启                             | `0.0.0.0:7777`   | `0.0.0.0:8888`   |

打开该开关会弹出 "Allow External API Connections?" 确认框，提供 Yes 和 No，默认 No。更改它会重启 gRPC 监听器，从而结束所有已打开的流。

> **安全提示。** 外部连接会把 API 暴露给你的网络，而且通道是明文的：没有 TLS，令牌在网络上明文传输。不需要时请保持外部访问关闭，需要时请使用可信网络或隧道。
>
> 非回环客户端必须在 `x-serial-studio-token` 请求元数据中发送访问令牌；请从 **API Access Token** 字段复制。回环客户端（`127.0.0.1` / `::1`）免除此要求。缺少或错误的令牌会得到 gRPC 状态 `UNAUTHENTICATED`（"Authentication required"）。

**API Access Token** 字段为只读，且仅在 **Allow External API Connections** 开启时有效。它旁边的刷新按钮会生成新令牌。

```bash
grpcurl -plaintext -H "x-serial-studio-token: <token>" -import-path . -proto serialstudio.proto \
  -d '{}' <host>:8888 serialstudio.SerialStudioAPI/ListCommands
```

```python
resp = stub.ListCommands(empty, metadata=(("x-serial-studio-token", token),))
```

这里的 `empty` 是 `google.protobuf.empty_pb2.Empty()`。

## 类型化架构导出

**Preferences → General → API & Plugins → Export Protobuf File → Export…** 会写出一份自动生成的类型化架构（包 `serialstudio.typed`，服务 `SerialStudioTypedAPI`），为每个已注册命令提供一个请求消息和一个 RPC。可把它当作每个命令参数的可机读文档。正在运行的服务器只实现 `SerialStudioAPI` 服务，因此请用 `serialstudio.proto` 而不是类型化文件来生成客户端存根。

同一架构也已检入仓库：[`doc/grpc/serialstudio-typed.proto`](https://github.com/Serial-Studio/Serial-Studio/blob/master/doc/grpc/serialstudio-typed.proto)。字段编号在各版本间保持稳定，停用的编号会标为 `reserved`。

## 与 TCP/JSON API 的对比

| 特性            | TCP/JSON（端口 7777）        | gRPC（端口 8888）               |
|--------------------|-----------------------------|--------------------------------|
| 编码           | JSON 文本                   | Protobuf 二进制                |
| 代码生成    | 手动解析              | 自动生成的存根           |
| 浏览器支持    | 不支持                          | 需要 grpc-web 代理         |
| 工具生态            | `nc`、`curl`、任意 TCP 客户端 | gRPC 工具链                  |

当你需要生成的类型化客户端代码时，选择 gRPC。使用 `nc`、`curl` 或临时脚本，以及通过 MCP 接入 AI 助手时，请使用端口 7777（见 [API 参考](API-Reference.md)）。

完整命令列表见 [API 参考](API-Reference.md)。
