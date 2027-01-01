---
spec: 0155-m2-acquisition-workbench-wizard-ai
title: M2 方案 C 采集工作台、两层资产模型与 DeepSeek AI 接入壳
status: done
created: 2027-01-01
author: addiwang / Kimi
---

# Spec 0155 — M2 方案 C 采集工作台、两层资产模型与 AI 接入壳

> 依据已批准总纲 `0151-serialagent-blueprint`（2027-01-01 修订）与维护者对三个讨论点的明确确认（方案 C 主界面、两层资产模型、无 AI 可用的新 M2 范围）。
> 维护者已于 2027-01-01 确认 spec 通过并批准开工；同时确认 crates.io 可访问、后续扩展协议统一用 Rust 实现，并批准方案 2（工作台自管协议会话、原始帧镜像到 Console）。

## 1. Problem / Motivation

现有主界面（`app/qml/MainWindow/MainWindow.qml`）在左栏放纯文本 Console、右栏放 `Panes.Setup`（要求先选“仅控制台/快速绘图/项目文件”三种模式，项目文件模式下连接参数必须去项目编辑器改），并在首帧有效数据到达时（`MainWindow.qml` `Cpp_UI_Dashboard` `onUpdated`）自动 `showDashboardNow()` 整页切走——导致“改参数先断开、做采集先建项目”的割裂体验。

我们要面向“接入设备并采集”的核心目标，改为**先采集、后组态**的工作台：左侧集中完成连接、分步向导与 AI 对话，右侧立即看到数值表、曲线和原始报文；无 DeepSeek Key 也能完整使用向导。

## 2. Goals

- 非运行时主界面默认呈现方案 C 采集工作台：左栏「AI 助手（内嵌向导卡片）/ 参数表单 / 设备档案」三页签，右栏采集控制条 + 「数值表 / 实时曲线 / 原始报文(Console)」三页签。
- 建立两层用户资产：`DeviceProfile`（单设备连接+协议+点位模板 JSON）与 `AcquisitionSession`（当前工作台采集状态与点位模型，可映射导出为兼容的 `ProjectModel` JSON；旧项目文件仍可打开）。
- 确定性 `WizardController` 状态机贯通「参数表单」与「AI 工具调用」：无 AI Key 也能选接口（UART / 232 / 485 参数、TCP）→ 扫描/试采 Modbus RTU/TCP → 确认点位 → 开始周期采集；右侧数值表与曲线实时刷新，Console 在原报文页签正常滚动。
- 自研 GPLv3 AI 内核第一版（`core/Agent/`）：DeepSeek（OpenAI 兼容 `/chat/completions` SSE 流式 + function/tool calling）客户端、API Key 安全存储、工具分级确认门与调用日志，支持配置其它 OpenAI 兼容端点（baseUrl/model 可改）。

## 3. Non-Goals

- 本轮**不做** S7、三菱、CAN、OPC UA、BACnet 驱动（按既定顺序后续里程碑进入同一个 `WizardController` 协议扩展口），不做 Gear WasmEdge 运行器（在 `DeviceProfile` 中预留 `gear` 协议类型和 `gearId` 字段，M3 直接接入不改 Schema）。
- 不删除原 Dashboard、项目编辑器或现有运行模式底层逻辑；只把原 Dashboard 改为通过显式按钮/菜单打开，不再由首帧自动推入。
- 不实现外部 MCP Client（本里程碑 AI 只调内部向导工具；MCP Server 对向导工具的开放放 M3/M5 通过注册进 `CommandRegistry` 自动继承）。
- 不写寄存器（M2 只实现读功能码与受控试采，写入类 Modbus 命令不在 M2 开放）。

## 4. Requirements

1. **R1 方案 C 主界面与布局常驻**：
   - `MainWindow.qml` 的 `consoleSetupLoader` 内容换成新的 `Panes.AcquisitionWorkbench`（保留该 Loader 的 `id` 与 `contentMinWidth`/`contentMinHeight` 属性，使 `stack` 最小尺寸绑定不悬空；保留 `dashboardLoader` 及 `stack` 栈导航，「打开大屏看板」调用现有 `showDashboardNow()`）。
   - **移除非运行时首帧 `onUpdated` 中的自动 `showDashboardNow()` 调用**（改为通知工作台接收首帧/更新状态；`runtimeMode` 运行时行为不变）。断开连接时 `onDataReset` 不再把用户正在看的工作台强制弹栈（仅当处于被推送的 Dashboard 且配置要求时才返回，或直接留在工作台显示“已断开”状态——选择“保留工作台页面、状态置为断开，从大屏看板断连时返回工作台”）。
   - 左栏默认宽度约 380px（允许拖拽调整），顶部三个页签：`AI 助手`、`参数表单`、`设备档案`；右栏顶部采集控制条（状态灯、只读试采、开始采集/停止采集、CSV 记录开关、大屏看板入口），保存/加载设备档案与导出兼容项目文件在「设备档案」页签完成，下方三个页签：`数值表`、`实时曲线`、`原始报文`。
   - 大屏看板打开后，左下角提供显式悬浮按钮「← 返回采集工作台」（仅非运行时且 `stack.depth > 1` 时可见），点击弹栈回到工作台且草稿不丢失。
2. **R2 原 Console 完整收进「原始报文」页签**：复用现有 `Panes.Console` 组件（M1 已改为初始空白、无横幅）放在第三个页签中，收发、Hex/Text、工具栏全部可用；不在工作台里复制一套终端控件。
3. **R3 确定性向导状态机（无 AI Key 完整可用）**：新建纯 C++ `WizardController`（QObject，暴露给 QML 的上下文名 `Cpp_Acquisition`，注意同步加入 `ContextRegistry.cpp` 的 `buildObjectNames()` 白名单），阶段为 `Interface → LinkParams → Protocol → Probe → Ready`：
   - 支持选择物理接口：UART/RS-232/RS-485（复用 `Cpp_IO_Serial` 的 `portList`、`baudRateList`、数据位/停止位/校验位绑定，485 模式记录半双工参数写入 `DeviceProfile`）与 TCP（复用 `Cpp_IO_Network` 参数）；模式设定为不与旧三模式按钮冲突的内部采集连接（沿用底层 ConnectionManager/UART 或工作台自管只读连接）。
   - 「参数表单」页签提供与五个阶段对应的完整表单控件与「下一步/上一步/扫描串口/只读试采/开始采集」按钮，所有状态读写都调 `WizardController`。
4. **R4 Modbus RTU / TCP 只读试采与周期采集**（Rust 协议栈路线）：
   - 按既定 Rust 路线新增 `rust/` Cargo workspace（首 crate `sa-modbus`，使用 `tokio-modbus`（MIT OR Apache-2.0）或纯 Rust 阻塞 socket/串口实现，所有依赖经 `cargo deny` 白名单审计），通过 Corrosion（MIT）编译为 `staticlib`，暴露极薄 `extern "C"` C ABI（同步阻塞式单次读函数，参数为连接参数与功能码/起始地址/数量，返回状态码与原始数据字节），C++ 侧放在 **专用 worker 线程**（QThreadPool/`QtConcurrent` 或 `std::thread` + 信号）调用，不阻塞 UI 线程，也不触碰现有热路径。
   - 支持 Modbus 只读功能码 `0x03`（保持寄存器）、`0x04`（输入寄存器）、`0x01`/`0x02`（线圈/离散输入可选纳入）；地址、站号（Unit ID 1–247）、数据类型（UINT16/INT16/UINT32/INT32/FLOAT32、ABCD/CDAB/BADC/DCBA 字节序）与线性缩放（`scale`、`offset`）及单位在 `PointDef` 中定义。
   - 「只读试采」在配置连接上执行一次读取并把原始响应字节与解析后的数值对照展示；「开始采集」按设定周期（默认 500ms）循环读取并更新 `PointModel`（`QAbstractTableModel` 驱动右侧 `数值表`）及点位环形历史缓冲（驱动 `实时曲线`）。
   - 连接与串口互斥：试采/采集期间锁定当前串口配置，避免与旧 Console 自动发送冲突；停止采集或断开时释放串口并允许用户修改参数（解决旧 UI “改参先断开跳页”问题的同时，提供明确的「停止采集」状态切换）。
5. **R5 两层资产模型与项目格式兼容**：
   - `DeviceProfile` JSON Schema（UTF-8 文件，默认扩展名 `.saprofile.json`，放在应用数据目录 `profiles/` 下管理，也可另存到用户路径）：字段含 `schemaVersion`（`1`）、`id`、`name`、`transport`（`serial`/`tcp`）、`serial`（`port`/`baudRate`/`dataBits`/`parity`/`stopBits`/`flowControl`/`rs485HalfDuplex`）、`network`（`host`/`port`）、`protocol`（M2 为 `"modbus-rtu"` 或 `"modbus-tcp"`，预留 `"s7"`/`"mitsubishi-mc"`/`"gear"`）、`pollIntervalMs`、`points`（数组：`name`/`function`/`address`/`count`/`dataType`/`byteOrder`/`scale`/`offset`/`unit`）、`gearId`（可空字符串，M3 使用）。
   - 「设备档案」页签展示本地已存档案列表（内置 2–3 个纯自建通用示例模板，如“通用 Modbus 温湿度（保持寄存器 0–1）”，不打包任何客户私有数据），支持加载、重命名另存、删除（带确认）。
   - 导出兼容项目文件：把当前档案点位映射为 `ProjectModel` 分组与数据集（或经现有 QuickPlot/Project JSON 导出结构）写出标准 `.ssproj.json`/JSON，可用现有项目打开；旧项目文件打开入口仍可用（打开后进入原项目/Dashboard 逻辑）。
6. **R6 AI Chat 与 DeepSeek 接入壳（自研 GPLv3 `core/Agent/`）**：
   - 新静态库 `SerialAgentAgent`（全 `SPDX-License-Identifier: GPL-3.0-or-later` 原创代码）包含：
     - `LlmClient`：`QNetworkAccessManager` 发送 `POST {baseUrl}/chat/completions`（默认 baseUrl `https://api.deepseek.com`、默认模型 `deepseek-chat`，均可在设置中修改），支持 `Authorization: Bearer`、`stream: true` SSE 按行缓冲解析 `data:` / `[DONE]`、`tools` JSON Schema 定义与流式 `tool_calls` 增量拼接（按 `index` 合并 function name 与 arguments 片段）；严禁 `ignoreSslErrors` 静默忽略证书错误；网络请求在后台/非阻塞完成，信号回主线程。
     - `KeyStore`：macOS 使用系统钥匙串（Security.framework `SecItem*` C API，`CMake` 链接 `"-framework Security"`），其他平台先用权限收紧的 `QSettings`（配置文件 `0600`）过渡；提供“设置/清除 DeepSeek API Key”对话框，Key 不写入普通 `Settings` QML、不打日志。
     - `AgentController`：维护会话历史（system prompt 明确 Serial Agent 定位、当前向导阶段、可用接口与协议摘要）、驱动最多 N=6 轮的 tool-calling 循环（防止模型死循环），流式文本增量用节流（约 40ms 合并一次）推给 QML 显示，思考/工具执行状态可见。
     - `AgentToolBridge` + 确认门：把 `WizardController` 的能力暴露为 LLM tools，**只读/无副作用工具自动执行**（`get_wizard_state`、`list_serial_ports`、`read_connection_form`、`parse_modbus_response_hex`），**改变状态或连接设备类工具返回待确认请求，在左栏对话流中渲染确认卡（[允许执行] [拒绝]）经用户点击后才执行**（`set_transport_params`、`run_modbus_probe`、`apply_point_list`、`start_acquisition`、`stop_acquisition`、`load_device_profile`）；写设备寄存器类工具 M2 根本不存在。所有工具调用（名称、参数摘要、批准/拒绝、结果摘要）写入可查看的会话审计列表。
   - AI Chat 页签界面：消息气泡列表（用户/助手/工具状态/确认卡）、底部多行输入框（Enter 发送、Shift+Enter 换行）、发送/停止按钮、顶部模型与 Key 状态指示 + 「设置 Key」小按钮、无 Key 时显示友好提示及「去配置 Key」与「切到参数表单向导」快捷按钮（不阻塞界面其它功能）。

## 5. Acceptance Criteria

- [ ] **AC1（方案 C 布局与常驻）**：启动 `SerialAgent.app`（非运行时）默认显示左栏三页签与右栏三页签工作台；开始采集收到实时数据后**主页面不跳走**，右侧数值表数值按周期刷新；点击「打开大屏看板」能进入原 Dashboard，且从看板返回或断连时回到工作台（不丢失档案草稿）。切到「原始报文」页签可看到 Console 收到字节流。
- [ ] **AC2（无 Key 纯向导闭环）**：在未配置任何 AI Key 的情况下，仅通过「参数表单」页签完成 Modbus RTU 串口参数设置 → 只读试采（显示原始字节与解析值）→ 添加/编辑点位 → 开始采集；右侧数值表与曲线实时更新，停止采集后可修改参数再启动。
- [ ] **AC3（两层模型与兼容导出）**：将当前 Modbus 配置保存为 DeviceProfile 文件并在「设备档案」列表重新加载，点位与串口参数完全还原；导出的兼容 `ProjectModel` JSON 能被项目模型成功读取且包含对应分组和数据集。
- [ ] **AC4（模拟器端到端）**：使用 Python 标准库 `pty` 创建虚拟串口对运行 Modbus RTU 模拟从站脚本（CRC16 校验），并把 `pty` 从设备路径填入工作台，真实走完串口连接→试采→周期采集并断言读到的模拟寄存器数值正确；Modbus TCP 用本地模拟服务器完成同样验证。测试脚本放入 `tests/scripts/` 或 `tests/integration/`（可重复运行）。
- [ ] **AC5（AI 壳离线单测与实机可选验证）**：用本地 mock HTTP 服务器（Python `http.server` 或 C++ `QTcpServer`）按脚本返回 DeepSeek 格式的 SSE 分片（含跨 chunk 截断的 `tool_calls` JSON 片段），断言 `LlmClient` 正确拼出工具名与参数，只读工具自动执行、改变状态工具弹出确认卡且**点击允许前 `WizardController` 状态完全不变**、点击拒绝后向模型回灌拒绝结果并终止本轮。工具审计列表记录完整。若测试时提供有效 DeepSeek Key，另做一次真实 `api.deepseek.com` 冒烟验证；无 Key 也不阻塞编译与 CI。
- [ ] **AC6（GPL 与许可证纯净）**：新增 C++/ObjC++ 源文件全部标 `SPDX-License-Identifier: GPL-3.0-or-later` 且无任何 `core/Ui/AI/` 或商业头文件引用；`license-boundary-check.py` 通过；Rust `cargo deny check licenses`（或等价白名单脚本）通过，`rust/` Cargo.lock 提交跟踪。

## 6. Constraints & Invariants

- 100% 基于 GPLv3 源码新增开发；不 `#include` 任何 `LicenseRef-SerialStudio-Commercial` 单独许可的头文件（尤其 `core/Ui/AI/**`、`Crypto/CredentialVault.h`、Modbus/CAN 商业驱动头）。用 `ContextRegistry` 时同步注册 `objectNames()` 白名单，避免触发 `SS_ASSERT_LOG` 拒注册。
- 现有热路径（`FrameBuilder`/`CircularBuffer` 等）零修改；Modbus 轮询在 worker 线程执行，跨线程投递使用 Qt 信号（QueuedConnection），不在 UI 线程做 socket/serial 阻塞 read。
- API Key 不进日志、不进 git、不进崩溃转储文本；SSE 请求尊重 TLS 校验。

## 7. Premise Check

- **Question 1**：无 Rust 默认构建接入经验的项目能否在不污染现有 CMake 的前提下把 Rust 静态库编进 Qt C++ 主程序，并满足 Cargo 依赖许可证白名单？
  - **方案与核查**：引入 `lib/corrosion`（FetchContent 固定 tag，MIT 许可证，`FetchContent_MakeAvailable(Corrosion)`），Cargo workspace 放在仓库 `rust/`（独立于 Qt CMake 目录），`cargo metadata`/`Cargo.lock` 可审计。Corrosion 构建的 `staticlib` 通过 `target_link_libraries` 链入，Rust `std` 与 `tokio-modbus`（MIT OR Apache-2.0）均与 GPLv3 兼容。**M2 开工第 1 步先做最小 spike**：在临时 `/tmp` 建最小 `sa-modbus` crate + Corrosion 链入一个 hello-world Qt/C++ 调用并执行一次本地 TCP Modbus 请求，同时跑 `cargo deny check licenses`（若工具未装则 `cargo install cargo-deny --locked` 或先用锁定 Cargo.lock + Python SPDX 扫描脚本代替，结果记入 spec 附录）。若 Corrosion 在 macOS Xcode/Homebrew 混链上有阻塞问题，回退方案为纯 C++ Qt `QSerialPort`/`QTcpSocket` clean-room Modbus 主站（同为 GPLv3，接口不变），并在 spec 记录原因。
- **Question 2**：DeepSeek 接口格式与流式工具调用增量是否可由本地 mock 确定性验证？
  - DeepSeek 遵循 OpenAI Chat Completions 格式（`/chat/completions`、`choices[0].delta.content` 与 `choices[0].delta.tool_calls[]`（`index`/`id`/`function.name`/`function.arguments` 增量），`data: [DONE]` 结束）。本地 Python HTTP 服务按分片字节流回放即可完整测试解析器与确认门，无需真实扣费 Key。

## 8. Design

### 8.1 架构与数据流

```mermaid
flowchart LR
    subgraph UI["QML 层 (app/qml/MainWindow/Acquisition/)"]
        WB["AcquisitionWorkbench.qml<br/>左三页签 + 右三页签"]
        W1["AIChatTab.qml<br/>消息流 · 内嵌向导卡 · 确认卡"]
        W2["WizardFormTab.qml<br/>确定性参数表单向导"]
        W3["ProfilesTab.qml<br/>设备档案库与模板"]
        V1["数值表 / 实时曲线 / Console(复用 Panes.Console)"]
        WB --> W1 & W2 & W3 & V1
    end

    subgraph CppCore["自研 GPLv3 C++ 层"]
        WC["WizardController (Cpp_Acquisition)<br/>五阶段状态机 · 连接与轮询调度 · 点位模型"]
        DP["DeviceProfileStore<br/>档案读写/模板库 · 导出兼容 ProjectModel JSON"]
        AB["AgentToolBridge + ConfirmationGate"]
        AC["AgentController (Cpp_Agent)<br/>会话历史 · 工具循环 ≤6 轮 · 审计"]
        LC["LlmClient + KeyStore<br/>OpenAI兼容 SSE · macOS Keychain"]
    end

    subgraph R["Rust 协议栈 (rust/, MIT/Apache deps)"]
        RM["sa-modbus staticlib<br/>C ABI 只读请求接口 (tokio-modbus / 纯Rust)"]
    end

    W2 --> WC
    WC --> DP
    W1 --> AC
    AC --> LC
    AC --> AB --> WC
    WC --> RM
    WC -->|"QAbstractTableModel + 环形历史"| V1
```

### 8.2 Affected files（车道清单，预估规模）

| 文件 / 目录 | 变更 | ± 行估计 |
|-------------|------|---------|
| `app/qml/MainWindow/MainWindow.qml` | `consoleSetupLoader` 指向 `Panes.AcquisitionWorkbench`；首帧 `onUpdated` 不再自动 `showDashboardNow()`；加打开大屏看板入口方法 | +15/-25 |
| `app/qml/MainWindow/Panes/AcquisitionWorkbench.qml` | 新建方案 C 双栏容器与三页签布局、复用 `Panes.Console` | +180 |
| `app/qml/MainWindow/Acquisition/AIChatTab.qml`、`WizardFormTab.qml`、`ProfilesTab.qml` | 新建三个左栏页签组件与确认卡组件 | +520 合计 |
| `app/CMakeLists.txt` | `QML_SOURCES` 加 4 个 QML 文件；链接新 C++ 库与 Corrosion/Rust 静态库；macOS Security framework | +20 |
| `core/CMakeLists.txt` | `add_subdirectory(Acquisition)`、`add_subdirectory(Agent)`（或并入现有核心库源文件列表，开工时按最少改动选定并锁定） | +6 |
| `core/Acquisition/`（新建：`WizardController.*`、`DeviceProfile.*`、`DeviceProfileStore.*`、`PointModel.*`、`ModbusBridge.*`） | 自研 GPLv3 向导状态机、两层模型、只读 Modbus 桥与点位模型 | +1400 |
| `core/Agent/`（新建：`LlmClient.*`、`SseParser.*`、`KeyStore.*`、`AgentController.*`、`AgentToolBridge.*`） | 自研 GPLv3 DeepSeek/OpenAI 客户端、Key 存储、工具循环与确认门 | +1100 |
| `rust/Cargo.toml`、`rust/sa-modbus/`、`deny.toml`、`CMakeLists.txt`（FetchContent Corrosion） | Rust workspace 与 Modbus 只读 C ABI crate、许可证白名单、CMake 集成 | +500 |
| `app/src/Misc/ModuleManager.cpp`、`core/Ui/Misc/ContextRegistry.cpp` | 注册 `Cpp_Acquisition`、`Cpp_Agent`（同步加白名单） | +12 |
| `scripts/license-boundary-check.py` | 保持通过；Rust 侧用 `cargo deny`（若工具安装受限用脚本校验锁定 Cargo.lock 与已知依赖许可清单并记录） | +0~40 |
| `tests/integration/test_modbus_workbench.py`、`tests/unit/...`（AI SSE 解析测试数据） | 虚拟串口 Modbus RTU / TCP 模拟测试与 SSE/确认门测试 | +450 |
| `doc/claude/specs/0155-m2-acquisition-workbench-wizard-ai/*` | 本 spec 与 `tasks.md` | docs |

### 8.3 Hotpath & Threading Impact

- **不触碰现有 hotpath**（`FrameBuilder`/`CircularBuffer`/Dashboard 绘制热通道零修改）。采集工作台在 M2 走独立的 `PointModel`（轻量 `QAbstractTableModel`）与环形缓冲直读通道；只有导出兼容项目文件时才生成 `ProjectModel` JSON 配置。
- Modbus 读写（Rust C ABI 同步短调用，内部带超时）在专用 worker 线程池执行，结果通过 `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` 回主线程更新模型；停止采集时通过原子标志取消循环并等待当前单轮超时结束（单次请求超时设 ≤1500ms）。
- `LlmClient` 的 `QNetworkReply` 挂在主线程事件循环（异步非阻塞），SSE 字节缓冲在主线程增量解析（CPU 极轻），流式显示通过 40ms 定时器节流刷新 QML。

### 8.4 Tradeoffs

| 决策 | 选项 | 选择与理由 |
|------|------|-----------|
| M2 Modbus 协议栈语言 | A. Rust `tokio-modbus` + Corrosion（延续用户 Rust 方向）；B. 纯 C++ clean-room Modbus 主站 | **推荐 A**，一次把 Corrosion 与 Cargo 白名单接好，M3 的 Gear Rust 宿主也能直接复用同一 Rust 静态库通道；若 spike 发现 CMake/链接阻碍超半天，允许按 8.1 回退 B（接口对上层不变） |
| 工作台数值与曲线数据源 | A. 直接把 Modbus 数据包装成文本帧塞进旧 `FrameBuilder`；B. 独立点位模型直驱表格/曲线，另提供导出 `ProjectModel` JSON | **选 B**：协议轮询天然输出结构化点位，塞进文本解析器反而多一层转义和丢精度；导出时再映射成兼容 `ProjectModel` JSON 兼得两边好处 |
| AI Key 存储 | A. 第三方 QtKeychain；B. macOS 原生 Security.framework `SecItem*` C API | **选 B**：系统原生、无新增第三方依赖与许可证审查成本 |

### 8.5 Risks

- Corrosion 首次引入 Rust 静态链接增加 CI/本地首次编译时长（首次拉取 tokio 等 crate 需要 crates.io 网络可达——本机之前直连 crates.io 超时过，需要配置 Cargo 走 HTTP 代理 `http.proxy` 或 rsproxy 镜像！**必须在 M2 第 1 步 spike 实测 Cargo 下载 crates.io 的连通性，并优先在项目级 `.cargo/config.toml` 配置 rsproxy/镜像或 http 代理而不污染用户全局配置**）。若 crates.io 在本环境完全不可达且缓存没有 tokio-modbus，直接采用回退 B（纯 C++ Qt clean-room Modbus 主站），保证里程碑不被外部网络卡死。
- 首帧不再跳 Dashboard 可能影响依赖原有跳转行为的上游功能（如 `DeclarationWatch`、CSV 回放自动上图）→ 仅非运行时改此行为；CSV/MDF 播放器触发或用户打开项目文件时仍显式走原 `showDashboardNow()`（在打开项目动作中显式调用而非依赖首帧回调）。
- `Panes.Console` 同时在工作台「原始报文」页签与原大屏/ConsoleOnly 中存在，注意 C++ `Console::Handler` 是单例共享输出（内容一致、无冲突），QML `Dashboard.Terminal` 的字体/暂停设置共享属正常。

## 9. Open Questions（已解决）

1. ~~Rust Modbus 实施顺序~~ → **已拍板**：crates.io 可访问，扩展协议统一用 Rust 原创实现（clean-room 公开协议规范，不复制上游 C++ 商业代码；Cargo crate 仍需许可证白名单审计）。
2. ~~Modbus 轮询与旧 UART 连接的关系~~ → **已批准**：工作台自管协议会话 + 原始帧镜像到 Console 显示。

## 10. 验证记录与实现偏差说明（2027-01-01）

### 已通过的验收（AC1–AC6 全部勾选）

- **AC1（布局常驻与返回）**：真实启动 `SerialAgent.app`，默认进入方案 C 双栏工作台（左三页签、右三页签）。Modbus TCP 周期 300ms 采集时状态栏显示「采集中：2/2 点位正常」，主页面留在工作台不跳走；点「大屏看板」推入原 Dashboard，再点左下角「← 返回采集工作台」成功弹栈回到工作台且草稿保留。「原始报文」页签内嵌的原生 `Console` 持续滚动 `TX ... | RX ... (值)` 十六进制与解析值。
- **AC2（无 Key 纯向导闭环）**：无 API Key 下仅用「参数表单」完成切以太网接口、填写主机/端口/采集周期、只读试采（数值表与卡片同时显示解析值和原始十六进制、错误状态红字可读提示）、周期采集更新数值表与曲线、停止后可改参。串口 Modbus RTU 走 `QSerialPort` 真实串口协议栈在 PTY 测试中完成试采与周期采集（25.6 °C / 48.2 %）。点位卡片修复后正确回显名称/功能码/地址/类型/缩放/偏移/单位，日志零 `ReferenceError`/`TypeError`。
- **AC3（两层模型与兼容导出）**：GUI 实测「设备档案」页输入名称 → 保存 → 列表出现 → 加载到向导并显示确认提示（测试产生的临时档案已清理）。兼容 `ProjectModel` 导出经原生 `DataModel::read` 校验可读且含分组与数据集，并验证落盘 JSON 有效。
- **AC4（模拟器端到端）**：
  - `tests/integration/test_modbus_pty.py`：Python `pty` + `tty.setraw` + 自实现 CRC16 RTU 从站，调用 `sa_m2_tests --probe-pty <slave> 9600` 完成真实串口打开、试采（25.6 / 48.2）、200ms 周期采集（≥3 个曲线样本）与 CSV 落盘断言（PTY 从站服务 8 个 RTU 请求后 PASS）。
  - 本地 Modbus TCP 模拟器：C++ 集成测试内 `QTcpServer` 模拟器与真实 GUI 测试 Python TCP 模拟器均通过试采、周期采集与异常码（功能码异常返回中文可读错误）验证。
- **AC5（AI 壳离线验证）**：`sa_m2_tests` 用本地 `QTcpServer` mock HTTP SSE 服务器按 13–42 字节随机碎片发送（含跨 chunk 截断的 `tool_calls`），验证 `SseParser` 多行 `data`/CRLF/分片重组、`LlmClient` `tool_calls` 拼接、只读工具自动执行、写工具未经用户允许绝不改变 `WizardController`（`unitId` 不变）、拒绝路径回灌拒绝并写审计、允许路径生效并由模型总结。**未做真实 `api.deepseek.com` 在线冒烟**（未提供 DeepSeek API Key；AC5 明确无 Key 不阻塞）。另修复了 `LlmClient::abortRequest` 因 `abort()` 同步发 `finished` 信号导致的重入崩溃。
- **AC6（许可证纯净）**：`python3 scripts/license-boundary-check.py --build-dir build` 通过（999 个 C/C++ 编译单元全部扫描，`BUILD_COMMERCIAL` 关闭，无商业头引用；新增 C++ 文件全部 `SPDX-License-Identifier: GPL-3.0-or-later`）。Rust crate 零外部依赖（`Cargo.lock` 仅含自身 `sa-protocols` 包），无第三方 crate 许可证风险，`Cargo.lock` 跟踪在 git 中。

### 命令与结果汇总

- Rust：`cd rust && cargo test --offline` → **5 passed, 0 failed**。
- C++ 集成测试：`cmake --build build --target sa_m2_tests` + `./build/app/sa_m2_tests` → **22 passed, 0 failed**。
- PTY RTU + CSV：`python3 tests/integration/test_modbus_pty.py` → **PASS**。
- 许可证门禁：`python3 scripts/license-boundary-check.py --build-dir build` → **PASSED**。
- 真实 GUI 端到端脚本（临时脚本，测试后清理）：Modbus TCP 模拟器 + `SerialAgent.app` 实机 AX/CGEvent 驱动 9 项断言全过（参数表单切换、切以太网菜单、试采数值、周期采集常驻、曲线选中绘制、原始报文 Console、CSV 写 29 行、设备档案保存/加载、大屏看板往返），应用日志 0 条 QML 绑定错误，截图人工复核通过。

### 与原计划的实现偏差（均已在代码中落地）

1. **Rust crate 形态**：本机 `~/.cargo/config.toml` 配置的 `tuna` git 索引 `libgit2` SSL 拉取失败、`rsproxy` 的 `.crate` 包下载超时，故首 crate 改为 `rust/` 根 crate **`sa-protocols`（`libsa_protocols`，纯 `std` 零第三方 crate，`crate-type = ["cdylib", "rlib"]`，`panic = "abort"`）**，后续 S7/三菱协议仍在此 crate 内 clean-room 扩展。构建由 `app/CMakeLists.txt` 直接调 `cargo build --release --offline --target-dir ...` 产出 **`cdylib`**（未用 Corrosion，避免 FetchContent 网络拉取；也不用 `staticlib`，因为 `staticlib` 带出的 `_rust_eh_personality` 会与 LuaJIT/gxx/ObjC 叠加超出 macOS compact unwind 的 personality 数量上限导致链接失败）。IO 通过 `SaByteTransport` C 回调由 worker 线程上的 Qt `QSerialPort`/`QTcpSocket` 执行，ABI 结构体尺寸与偏移在 C++ `ModbusFfi.h` 用 `static_assert` 锁定（Request 16B、Response 624B、tx_frame 偏移 24）。
2. **点位模型与 CSV 记录**：右侧数值表与曲线采用轻量 `QVariantList` 属性（`pointRows`、`curveValues`）+ QML `ListView`/`Canvas`（未单独建 `QAbstractTableModel` 子类）。CSV 记录未复用 `Cpp_CSV_Export`（它只消费原生 `FrameBuilder` 文本帧，接不到工作台结构化点位），改由 `WizardController` 直接写 UTF-8 BOM CSV（含 `epoch_ms`、`ISO 时间`、各点位列；失败点写空值不错位）到 `Documents/SerialAgent/csv/session-*.csv`，采集中途勾选即时开文件。修复了此前失败点不追加 `values` 导致曲线历史错位的隐患。
3. **代码组织**：`core/Acquisition`（含 `ModbusFfi.h`、`ModbusSession.*`、`DeviceProfile.*`、`WizardController.*`）与 `core/Agent`（含 `SseParser.*`、`KeyStore.*`、`LlmClient.*`、`AgentController.*`）源文件直接加入 `SerialAgent` 可执行目标编译，未另建独立 `SerialAgentAgent` 静态库；`core/CMakeLists.txt` 无需改动。注册上下文名为 `Cpp_Acquisition`、`Cpp_Agent`，`ContextRegistry` 白名单已同步。
4. **表单滚动与档案保存提示**：`WizardFormTab` 外层用显式 `Flickable` + `ScrollBar.vertical`（`ScrollView.contentY` 在 Qt 6.11 不可直接赋值），「上一步/下一步」与阶段推进联动滚动定位。「保存档案」按真实 `saveCurrentProfile` 返回值提示成败。
5. **后续打包注意项**：当前 `libsa_protocols.dylib` 拷到 `SerialAgent.app/Contents/MacOS/` 旁边，`install_name` 仍是构建目录绝对路径（本机运行正常）。后续做 `.dmg`/分发包时需执行 `install_name_tool -id @rpath/libsa_protocols.dylib` 并加入签名流程。
