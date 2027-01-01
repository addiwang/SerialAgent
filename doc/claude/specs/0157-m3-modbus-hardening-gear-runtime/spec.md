---
spec: 0157-m3-modbus-hardening-gear-runtime
title: M3 Modbus 工业强化与 Gear WasmEdge 桌面运行时
status: done
created: 2027-01-01
author: addiwang / Kimi
---

# Spec 0157 — M3 Modbus 工业强化与 Gear WasmEdge 桌面运行时（待批准）

> 依据已批准总纲 `0151-serialagent-blueprint` 的 M3 里程碑定义（维护者 2027-01-01 指示“继续”进入下一里程碑）。本文件在写产品代码前已完成**真机 Premise Spike**（见第 7 节，全部在本机实测通过），状态为 `draft`，经维护者确认后转为 `approved` 开工。
> 协议顺序遵循既定优先级（232 → 485 → Modbus → S7 → 三菱）：M3 聚焦 Modbus 工业强化与 Gear 桌面运行时；**S7/三菱与 Gear 市场远程客户端/网关 OTA 下放 M4**（与 0151 第 9.8 节一致）。

## 1. Problem / Motivation

- 当前 Modbus 采集**逐点单寄存器读**（实测 GUI 周期采集中温度、湿度分两次请求），点位多时总线往返次数线性膨胀；批量读遇单个坏地址时缺乏回退策略；RS-485 半双工帧间时序参数不可配；点位只能手工逐个添加，不能导入 CSV/JSON 寄存器表。
- 用户已有大量在 RightGate 网关现场验证的 **Gear（RightGate 自有 Wasm 协议小程序，非区块链 Gear）** 插件库。SerialAgent 定位为 Gear 生态的**桌面运行器、实时调试器与市场/开发宿主**：让用户把 `.wasm` 直接导入电脑，接 USB 转串口/485 或 TCP 就能看到点位、曲线和原始报文对照，无需先部署网关。
- M2 已把 Gear 接入点在模型层预留好：`DeviceProfile.gearId` 字段已存在，`protocol` 预留 `"gear"`（`validate()` 目前只放行 `modbus-rtu`/`modbus-tcp`，本轮放开并补 Gear 校验）。

## 2. Goals

1. **Modbus 工业强化（Rust 组帧解帧引擎不动接口，调度层强化）**：
   - 同功能码相邻点位按地址连续度**分组合批读**（单批上限 125 寄存器 / 2000 线圈，可配最大跨洞 `groupGap`），大幅减少轮询请求数；
   - 批读失败（如 Modbus 异常码 2 部分地址空洞）时**自动回退批内逐点读取**，一个坏地址不拖死整批正常点；
   - 可配 RTU/485 帧间间隔 `interFrameDelayMs`（默认自动按波特率计算 3.5 字符时间 + 最小余量），半双工收发切换更稳；
   - 支持点位表 **CSV / JSON 导入与 CSV 导出**（中文/英文表头、逗号/分号/Tab 分隔自适应、非法行明确报错且不破坏现有点位）。
2. **Gear WasmEdge 桌面运行时（与 RightGate 网关同版本 0.14.1）**：
   - 新增 Rust crate `sa-gear`（**纯 `std` 零外部 crate，直接 FFI 调 WasmEdge 官方 C API**），编成 `cdylib`（`libsa_gear.dylib`）经 C ABI 供 C++ 调用，沿用 M2 已验证的 CMake cargo 构建方式（不用 Corrosion / staticlib）；
   - 支持 **ABI v2 主力**（`MetaRef`/`PollRef`/`ProcRef` 单 `i32` 描述符返回，`process` 0/1 参按函数签名自适应，≤64KB 分片 `reserve_input` 写内存），对 v1 多值导出给出明确“不支持/需转换”或基础识别提示（v2 为 M3 强制通过项，见 Tradeoffs）；
   - **沙箱安全防线实测闭环**：导入白名单（仅 `extern.epoch_millis` 与 `env.abort`）、内存上限 48 页（3MB）、**指令 cost limit 看门狗**熔断死循环且不卡 UI；
   - **本地 Gear 库与多版本缓存**：导入 `.wasm` 自动读取元数据，存为 `<gearId>/<versionCode>.wasm` + 元数据 JSON，同一 id 多 `versionCode` 并存、可切换/回滚；
   - **接入现有方案 C 工作台**：`DeviceProfile.protocol = "gear"`，`gearId` + 可选 `gearVersionCode`（0 = 跟随最新）绑定本地 Gear；支持串口（232/485 参数）与 TCP 实时字节通道喂给 Gear，也支持**无硬件抓包十六进制回放试采**；点位、曲线、Console 原始收发实时更新，并在「数值表」上方显示 Gear 模式的**协议对照卡片**（最近输入字节 hex ↔ 解析结果/回写串口字节 hex、耗时、统计计数）。保存 `DeviceProfile` 与导出兼容 `ProjectModel` JSON 能力对 Gear 同样可用。

## 3. Non-Goals

- 本轮不做 S7 / 三菱内置驱动（M4 用 Rust 继续写在 `sa-protocols` 中），不做 Gear 市场远程 manifests 拉取/上传/网关 OTA（M4），不做 AI 自动生成 Gear 源码闭环（M4）。
- 不在 Gear 沙箱中开放直接串口/网络/TCP 系统调用（Gear 只处理字节与 JSON，硬件 IO 由宿主代理，保持与网关沙箱最小权限一致）。
- 不复制含客户现场隐私名称的 `10015.wasm`（实测含 `爱知锻造-第二台-Q02U` / `AZ-FORGING`）或其他现场 `.wasm` 进 git 仓库；本机存在时只作可选外部测试样本。
- 不向工作台现有 Modbus 之外的旧热路径（`FrameBuilder`/`CircularBuffer`/Dashboard）做任何修改。

## 4. Requirements

### R1 Modbus 分组轮询、异常回退与 485 时序
- `DeviceProfile` 新增字段（带默认值、旧 JSON 反序列化兼容）：`groupGap`（int，默认 16，0–125）、`interFrameDelayMs`（int，默认 -1 = 自动：串口按 `max(2.0ms, 3.5 * 11 / baudRate * 1000)`，TCP 为 0）、`rs485HalfDuplex` 已有字段保留并在表单展示提示说明。
- 调度算法（`WizardController` 试采与周期采集共用）：把点位按 `functionCode` 分组并排序，相邻两点地址间隔 ≤ `groupGap` 且合并后跨度 ≤ 功能码上限（0x03/0x04 为 125 寄存器，0x01/0x02 为 2000 位）的合成一次 `ModbusSession` 批量读；从批缓冲按点位寄存器偏移切片调现有 `decodePointValue` 解码。
- 批读失败（异常码/超时/CRC 错）时对该批内点位**逐点重读**，成功点照常更新，失败点显示具体原因；批与批之间按 `interFrameDelayMs` 休眠（检查 `m_acqStop` 分段 sleep，停止采集立即退出）。
- 曲线历史继续严格按点位索引对齐（M2 已修占位逻辑，分组解码同样写回 `values[i]` 原索引）。

### R2 点位表 CSV / JSON 导入导出
- 新纯函数 `PointTableCodec::importFromFile(path, bool* ok, QString* err)` 与 `exportCsv(points)`（可放 `DeviceProfile.h/.cpp` 或独立小文件）：支持 CSV（UTF-8 BOM 兼容；表头支持 `name/名称`、`function/功能码`、`address/地址`、`dataType/数据类型`、`byteOrder/字节序`、`scale/缩放`、`offset/偏移`、`unit/单位`、`decimals/小数位`；缺省字段用 `PointDef` 默认值；分隔符 `,`/`;`/`\t` 自适应）和 JSON 数组（复用 `PointDef::fromJson`）。
- 导入前完整校验所有行，任一行地址/功能码/数据类型非法则整体不导入并报告行号原因；QML「③ 点位表」加「导入点位表…」「导出 CSV…」按钮（`FileDialog`），导入走 `applyPointsFromJson` 同款入口触发界面刷新。

### R3 Rust `sa-gear` WasmEdge 沙箱 crate（零外部 crate，C API FFI）
- 目录：`rust/gear/`（把 `rust/Cargo.toml` 从单包改为 `members = [".", "gear"]` 工作区，包名 `sa-gear`，lib 名 `sa_gear`，`crate-type = ["cdylib", "rlib"]`，`panic = "abort"`，`Cargo.lock` 仍只含本工作区包）。`build.rs` 从环境变量 `WASMEDGE_LIB_DIR` 或默认缓存目录给 `-l wasmedge` 链接搜索路径。
- C++ 侧通过 `core/Gear/GearFfi.h` 声明接口并 `static_assert` 结构尺寸/偏移（参照 M2 `ModbusFfi.h` 模式）。核心 C ABI：
  - `sa_gear_load(wasm_ptr, len, out_meta_buf, meta_cap, out_meta_needed) -> int64_t`：解析/校验/实例化前完成导入白名单与内存检查，实例化后读取 `name`/`type`/`description`/`id`/`version_code`/`timer_interval`/`process` 参数个数并汇总成 JSON 写入 meta buffer；失败返回负错误码并通过 `sa_gear_last_error()` 取 UTF-8 可读原因。
  - `sa_gear_feed(handle, data_ptr, data_len, out_buf, out_cap, out_needed, res_buf, res_cap, res_needed) -> int32_t`：按 ≤64KB 分片写 `reserve_input`、按导出参数个数调 `process`，读出 `ProcRef` 的 `out`（回写串口字节）与 `res`（结果 UTF-8 字节）拷贝给调用方；返回 `process` 是否产出的状态码与 `out_off` 越界等保护。
  - `sa_gear_poll(handle, now_ms, ...同上 buffer 参数) -> int32_t`：调 `poll_output(now_ms)` 并拷贝 `PollRef` 字节。
  - `sa_gear_unload(handle)`、`sa_gear_last_error()`。
- **线程契约（强制）**：每个 `handle` 内部状态（`Executor`/`ModuleInstance`/`Statistics`/`Store` 上下文及插件 `static mut` 缓冲）非线程安全，C++ 侧必须保证**同一 handle 的所有 FFI 调用都在同一个固定 worker `std::thread` 上串行发起**（`GearSession` 用一个常驻 worker 线程跑加载→轮询循环→停止回收的完整生命周期，不能每次开临时线程调用同一实例）。

### R4 沙箱防护（与网关规则对齐，全部经实测验证）
- **导入白名单**：实例化前枚举 `ASTModuleListImports`，仅允许 `extern.epoch_millis`（签名 `() -> i64`）和 `env.abort`（兼容 0 或 4 个 i32 参数，no-op）；其它任何导入（含 `wasi_snapshot_preview1.*`、内存/表导入、`serial.*`）一律拒绝加载并报中文原因。
- **Host 时钟单调性**：`extern.epoch_millis` 回调返回宿主单调毫秒（`QElapsedTimer`/`steady_clock` 锚定 Unix 毫秒，保证严格不减——Spike 实测时钟回退会被 Gear 限流逻辑吞数据）。
- **内存上限**：`WasmEdge_ConfigureSetMaxMemoryPage(conf, 48)` + 实例化后 `MemoryInstanceGetPageSize <= 48` 断言，超限拒绝并销毁实例。
- **Cost 看门狗**：开启 `CostMeasuring` + `InstructionCounting`，每次 `process`/`poll_output` 前 `StatisticsClear` + `SetCostLimit`（默认 50,000,000 gas，约百毫秒级）；触发 `CostLimitExceeded` 后按配置销毁重建干净实例（防止插件内部状态跑飞），主线程/UI 无任何阻塞。`WasmEdge_LogOff()` 全局关闭 WasmEdge 统计输出日志，避免刷屏。

### R5 GearOutput 归一与桌面工作台接入
- `GearSession`（`core/Gear/`，C++ RAII worker 会话，模式仿照 M2 `WizardController` 内部采集线程）支持两种数据通道：
  1. **实时硬件通道**：`transport == "serial"`（`QSerialPort`，波特率/数据位/校验/停止位/485 参数）或 `"tcp"`（`QTcpSocket` 客户端），收到字节即喂给当前实例；`process` 返回的 `out` 非空时写入同一物理通道，并把 `TX`（下发/回写）与 `RX`（收到原始帧）镜像到 Console（经 `rawTrafficLogged` → `displayDebugData`）。
  2. **离线回放通道**（不打开任何串口/TCP）：用户在 QML 输入一段十六进制抓包（或点击内置样例字节）点「回放试采」，直接 `feed` 进 Gear 看解析 JSON 和回写 `out`——不需要真实硬件就能调试 Gear。
- 定时器：按 `timer_interval()`（最小间隔保护 ≥100ms；≤0 不启定时器）在 worker 循环到点调用 `poll_output(now_ms)`。
- `poll_output` 输出语义自适应（**Spike 实测发现**）：`timer_demo` 与 `10015` 的 `poll_output` 返回的是文本/心跳 JSON 而非串口字节，因此：
  - 去除前导空白后以 `{` 或 `[` 开头 → 当 JSON 解析结果处理；
  - 其它非空字节：仅当 `DeviceProfile` 新增布尔 `gearPollWritesSerial`（默认 **false**）为真时才写入串口，否则只记入协议对照日志。防止把 `"ping #1..."` 这类文本误刷到 485 总线上。
- JSON → 点位映射（C++ `QJsonDocument` 解析，不把 JSON parser 引到零依赖 Rust crate）支持三种常见形态：
  1. 嵌套工业数组：`{"values":[{"tag":"D300","v":400,"unit":"..."}],"bits":[{"tag":"X314","v":1}],"states":[...]}` → 每个 `{tag, v}`（兼容 `name` 字段）生成一个点位；
  2. 扁平键值对象：`{"temp":26.5,"run":true}` → 每个数值/布尔/字符串键生成一个点位；
  3. 数组顶层 `[...]` 每项带 `tag/name` 与 `v/value`。
  点位按 `tag` 稳定索引维护 `pointRows`（当前值、单位、原始摘要、状态）和按 `tag` 的 300 点环形曲线缓冲（最多追踪前 256 个 tag 防内存膨胀，`curvePointIndex` 选曲线点位），同时更新 `lastGearTrace`（输入 hex 摘要、回写 hex、结果 JSON 美化摘要、单次耗时 ms、帧计数）。
- 界面集成：
  - `WizardFormTab` 协议下拉新增 `"gear"`（`setProtocol("gear")` 允许并把默认 `transport` 保持 serial，可自由切 serial/tcp）；选中 `gear` 时显示 Gear 面板：本地库下拉选择、从文件导入 `.wasm`、版本选择/回滚按钮、元数据标签、离线十六进制回放输入框与「回放喂给 Gear」按钮、`poll_output 字节写回串口` 复选框。Modbus 站号/寄存器专有输入在 Gear 模式下隐藏或禁用。
  - `ProfilesTab` 下半区新增「本地 Gear 库」分组：列出本地已导入 Gear（名称、id、versionCode、类型），支持「导入 .wasm…」「加载到向导」「删除当前版本」。
  - 「数值表」页签顶部在 `protocol === "gear"` 时显示协议对照卡片（最近输入、回写串口字节、解析结果摘要、耗时），与下方数值表/曲线联动；「原始报文」页签继续看 Console。
  - `DeviceProfile::validate()` 接受 `"gear"`（要求 `gearId` 非空且在本地库存在；保存草稿仍允许未选全）；`toCompatibleProjectJson()` 在 Gear 模式下用动态采集到的点位或占位数据集分组生成兼容 JSON（验证仍过 `DataModel::read`）。

### R6 WasmEdge 运行库获取与打包集成
- **不把 153MB dylib 提交进 git**。CMake 在 `SerialAgent` 构建前准备固定版本 WasmEdge `0.14.1`：
  - 默认 URL：`https://github.com/WasmEdge/WasmEdge/releases/download/0.14.1/WasmEdge-0.14.1-darwin_arm64.tar.gz`（x86_64 构建机自动选 `darwin_x86_64.tar.gz` 对应 sha256），下载并核对 sha256（本机实测 arm64 包 sha256 = `38dd10f4e78d339be91e0c3501055d4dad9bf08c3dc648e07a30df9bea2d6c4a`）后解压到 `${CMAKE_BINARY_DIR}/wasmedge-sdk/`；支持 `-DWASMEDGE_ROOT=<已解压目录>` 完全离线覆盖（本轮开发优先复用缓存目录中的包，无需重复下载）。
  - 用 `build.rs` 传 `WASMEDGE_LIB_DIR` 让 `cargo build --release --offline` 产出 `libsa_gear.dylib`；POST_BUILD 把 `libsa_gear.dylib`、`libwasmedge.0.dylib`（软链到 `libwasmedge.0.1.0.dylib`）拷到 `SerialAgent.app/Contents/MacOS/`（与 `libsa_protocols.dylib` 同目录，已有 `@executable_path` rpath 生效），并设置/确认 `libsa_gear.dylib` 的 `install_name` 为 `@rpath/libsa_gear.dylib`（顺带把 M2 记录的 `libsa_protocols.dylib` `install_name` 也一起规范成 `@rpath/...`，消除绝对构建路径依赖）。记录已知后续打包签名事项。

## 5. Acceptance Criteria

- [x] **AC1（Modbus 分组与回退）**：用本地模拟器/PTY 造 6 个相邻寄存器点位（其中混合 32 位点），验证批量合并后请求数显著少于逐点次数且数值全部正确；模拟器对某个地址返回异常码 2 时，同批其它点依然读到正确值、仅该点报错；RTU 帧间间隔参数可读取并作用于两次请求之间。
- [x] **AC2（点位导入导出）**：CSV（中文表头、分号分隔、BOM、默认列）与 JSON 导入测试通过；含非法地址行导入被拒绝且不改动原有点位列表；导出 CSV 再导入值等价。
- [x] **AC3（沙箱 ABI v2 双语言实测）**：在固定 worker 线程内通过 `sa_gear` C ABI 加载运行 ①自写/模板编译的 **Rust `no_std` ABI v2 Gear**（含 `process(len)` 或 `process()`、回写 `out` 字节与 JSON `res`）②用 `asc 0.28.20 --runtime stub` 编译的 **AssemblyScript ABI v2 Gear**，以及外部样本 `timer_demo.wasm`（若本机存在）：元数据、`reserve_input`→`process`→`ProcRef`、`timer_interval`→`poll_output` 均符合预期；并在 C++ 测试中确认同 handle 调用线程一致。
- [x] **AC4（安全防线）**：导入 `serial.open`（或 WASI 函数）的恶意 `.wasm` 被加载拒绝；声明初始内存 >48 页不被实例化为超限内存（≤48 页）；死循环 Gear 在 cost limit 下于 **1 秒内**返回熔断错误且不卡 QML 事件循环（主线程计时器心跳持续），熔断后策略正确（重建/清理可继续工作）。
- [x] **AC5（工作台 Gear 端到端与多版本）**：本地导入测试 Gear（自写干净示例：解析自定义串口帧如 `AA 55 <temp> <humi> CRC` 输出点位 JSON，并在需要时回写应答 `out` 字节）→ 在 GUI 选择 Gear 协议 + 离线回放 hex 试采看到点位与对照卡片 → 用 Python PTY 模拟串口设备跑周期采集验证数值表、实时曲线、Console TX/RX 与回写应答均工作 → 导入同 id 两个 `versionCode` 并在界面切换回滚生效 → 保存 `DeviceProfile` 重载恢复 `gearId`/版本/接口参数，导出兼容项目 JSON 通过 `DataModel::read`。
- [x] **AC6（合规与纯净）**：`license-boundary-check.py` 通过；新增 C++ 源文件全部 `GPL-3.0-or-later`，Gear 测试模板源码放独立 `tests/fixtures/gears/` 标 `MIT OR Apache-2.0` 且不含 SerialAgent GPL 代码；WasmEdge Apache-2.0 许可文本（`LICENSES/Apache-2.0.txt` + 对应版权说明）随构建产物拷入 bundle Resources；git 中无 `libwasmedge` 大文件、无含客户站点名的现场 `.wasm`；`cargo test --offline` 与 `cargo build --offline` 在无 crates.io 连接下成功（零外部 crate）。

## 6. Design & 受影响文件预估

```mermaid
flowchart LR
    subgraph UI["QML 工作台（沿用方案 C 三页签）"]
        WF["WizardFormTab（Modbus点位导入导出 / Gear选择与回放面板）"]
        PT["ProfilesTab（设备档案 + 本地 Gear 库多版本）"]
        NT["数值表（顶部 Gear 协议对照卡）/ 实时曲线 / 原始报文 Console"]
    end

    subgraph CPP["core/Acquisition + core/Gear（GPLv3 C++）"]
        WC["WizardController<br/>分组批读·异常回退·485帧间隔·Gear会话调度"]
        GS["GearSession（固定单 worker 线程串行持有实例）<br/>串口/TCP字节通道 + 离线回放 + JSON点位归一"]
        GL["GearLibrary（<id>/<versionCode>.wasm 缓存·sha256·回滚）"]
        MS["ModbusSession（复用 M2）"]
    end

    subgraph R["rust/ 工作区（零外部 crate）"]
        RP["sa-protocols（已有 Modbus 组解帧）"]
        RG["sa-gear（新增：WasmEdge 0.14.1 C API FFI 宿主沙箱）"]
    end

    subgraph WE["外部运行时（构建期下载校验）"]
        DY["libwasmedge.0.dylib 0.14.1（Apache-2.0，@rpath）"]
    end

    WF --> WC & GL
    PT --> GL
    WC --> MS --> RP
    WC --> GS --> RG --> DY
    GS -->|"pointRows / curveValues / lastGearTrace / rawTrafficLogged"| NT
```

| 文件 / 目录 | 变更 |
|-------------|------|
| `rust/Cargo.toml`、`rust/gear/Cargo.toml`、`rust/gear/build.rs`、`rust/gear/src/lib.rs` | 工作区加 `gear` 成员；`sa-gear` 纯 `std` FFI 沙箱实现与 Rust 侧测试（加载/描述符/内存/白名单） |
| `app/CMakeLists.txt` | WasmEdge 0.14.1 下载/sha256 校验或 `WASMEDGE_ROOT` 覆盖、`sa-gear` cargo 构建与 `install_name` 规范化、拷 dylib 与许可证、编译 `core/Gear` 源文件并链入 `sa_gear_tests` 测试目标 |
| `core/Gear/`（新建 `GearFfi.h`、`GearLibrary.h/.cpp`、`GearSession.h/.cpp`） | C++ RAII 封装、本地多版本库、固定 worker 串口/TCP/回放会话、JSON 归一与协议对照数据 |
| `core/Acquisition/DeviceProfile.h/.cpp` | `validate()` 支持 `gear` 与 `gearVersionCode`/`groupGap`/`interFrameDelayMs`/`gearPollWritesSerial` 字段、点位 CSV/JSON 导入导出、兼容导出适配 Gear |
| `core/Acquisition/ModbusSession.h/.cpp`、`WizardController.h/.cpp` | 分组批读 + 批失败逐点回退 + 帧间延迟；接入 `GearSession`（`protocol=="gear"` 分支），暴露 Gear 元数据/库列表/回放/切换版本等 Q_INVOKABLE 与属性，`ModuleManager`/`ContextRegistry` 不变（沿用 `Cpp_Acquisition`） |
| `app/qml/MainWindow/Acquisition/WizardFormTab.qml`、`ProfilesTab.qml`、`AcquisitionWorkbench.qml` | 点位导入导出按钮、Gear 配置与离线回放面板、本地 Gear 库管理列表、Gear 协议对照卡片 |
| `tests/fixtures/gears/`（自写源码 + 编译的小 `.wasm` 夹具，MIT OR Apache-2.0） | 干净串口帧解析 Gear（Rust `no_std` 与 AS 各一）和回滚版本测试夹具；无客户隐私数据 |
| `tests/integration/`（扩 `sa_m2_tests.cpp` 或新增 `sa_m3_tests.cpp` + Python PTY/模拟器脚本） | AC1–AC5 自动化验证脚本（外部样本路径用环境变量可选传入） |
| `doc/claude/specs/0157-...` | 本 spec、`tasks.md`（批准后生成/确认）及验证记录回填 |

## 7. Premise Check（已在本机实测完成，非纸面假设）

1. **WasmEdge 0.14.1 官方 macOS arm64 运行库可用且与网关同版本**：
   - 官方 GitHub Release `WasmEdge-0.14.1-darwin_arm64.tar.gz`（55MB）下载解压成功，含 `lib/libwasmedge.0.1.0.dylib`（`install_name` 已为 `@rpath/libwasmedge.0.dylib`）与完整 C 头文件；版本宏 `0.14.1`。许可证为 Apache-2.0（包内未带 LICENSE 文本，采用本仓库 `LICENSES/Apache-2.0.txt` 并补版权行）。
   - **不需要 `wasmedge-sdk` crate 和 crates.io 拉包**：直接用纯 `std` Rust FFI 调 C API（Loader/Validator/Store/Executor/Statistics）即可完整工作。
2. **C 语言宿主原型实测全过（`spike` exit 0）**：
   - `timer_demo.wasm` 与 `10015.wasm` 在沙箱成功实例化：读取元数据正常；`10015` 的 `MCX300+64` 位块解析出 `X314=1`（JSON 20.5KB）、5 秒限流生效、`timer_interval` 下 `poll_output` 10s 不发/31s 心跳带全量 values、`MCD300+4` 字块正确还原 `D300=400`（验证时发现 X 起始地址按十六进制字符串、D 按十进制字符串的 Gear 业务约定，属 Gear 内部约定，宿主只透传字节）。
   - **导入白名单**：枚举 AST 导入函数检查模块名+函数名，导入 `serial.open` 的测试模块在实例化前被拒绝。
   - **内存页**：`SetMaxMemoryPage(48)` 会把初始 50 页钳制到 48 页（实测实例化后 `GetPageSize == 48`），运行时 `grow` 同样受限。
   - **Cost 死循环熔断**：`SetCostLimit(50,000,000)` 下死循环 Wasm 在 **0.213s** 返回 `CostLimitExceeded (code=0x3)`，同一实例随后调 `ping()` 仍正确返回 42；`WasmEdge_LogOff()` 可彻底消除 WasmEdge 每次调用打印的统计日志（否则刷屏）。
   - **Host 时钟单调性**：实测若宿主 `epoch_millis` 时钟回退（先给 poll 传了未来时间戳再回退 feed），插件限流会把数据吞掉——正式宿主必须用单调时钟。
3. **双语言 Gear 编译链本机实测跑通**：
   - **AssemblyScript**：`npm install --registry=https://registry.npmmirror.com assemblyscript@0.28.20` 7 秒完成（npmmirror 现在 HTTP 200，不再 ECONNREFUSED），`npx asc assembly/index.ts --target release` 编出 **1890 字节** `release.wasm`，放入我们的 C 沙箱跑出 `name=AS Template Plugin`、`{"reversed":"jihgfedcba9876543210"}`、`poll=Hello from AS plugin!`。
   - **Rust `no_std`**：`rustup target add` 默认走用户环境的 tuna rustup 镜像（`mirrors.tuna` TLS handshake EOF 失败），但**官方直链组件 `https://static.rust-lang.org/dist/rust-std-1.97.0-wasm32-unknown-unknown.tar.xz` 直连 200**，已下载并用官方 `install.sh` 装入本机 rustup sysroot（本机 `wasm32-unknown-unknown` target 现已可用）。模板 `cargo build --release --target wasm32-unknown-unknown --offline` 1.5 秒编出，C 沙箱验证 `{"reversed":"jihgfedcba9876543210"}` 与 `poll` 正常。
4. **运行库体积说明**：官方 `libwasmedge.0.1.0.dylib` 约 153MB（含 AOT 编译器 LLVM 静态库，`strip -x` 去不掉）。开发期放构建产物目录和缓存毫无压力；后续做分发 `.dmg` 时压缩包内体积会大幅缩小，如需极致瘦身可再自编译关闭 AOT 的 interpreter-only 0.14.1（不改 C API 接口，列为后续可选优化）。

## 8. Tradeoffs

| 决策点 | 选项 | 建议与理由 |
|--------|------|-----------|
| 如何调用 WasmEdge | A. `wasmedge-sdk` crate（需 crates.io 拉几十个依赖） B. 纯 `std` Rust 直接 FFI 官方 C API | **选 B**：已在 C 层实测跑通全部所需 API，零外部 crate、`cargo build --offline` 永远可用，无 Cargo 依赖许可证包袱 |
| 构建链接形态 | A. Rust `staticlib` + Corrosion B. Rust `cdylib` 动态库（与 M2 一致） | **选 B**：M2 已证明 `staticlib` 触发 macOS compact unwind personality 上限错误，`cdylib` 一次通过且隔离 Rust panic 运行时 |
| v1 legacy 多值返回兼容 | A. M3 一并完整支持 v1 2/4 多值导出 B. M3 先把 ABI v2 做扎实，遇到多值导出在导入检查后给出清晰错误提示 | **建议 B（v1 识别报错并给出说明）**：Spike 与现场主力样本全是 v2；v1 多值返回到 C API `WasmEdge_ExecutorInvoke` 的 Returns 数组映射不难，但缺乏现网 v1 测试夹具，放 M3 末或 M4 有夹具再补，避免盲写未测代码 |
| Gear 协议图示呈现位置 | A. 在「数值表」顶部显示最近帧协议对照卡片 B. 给右栏再加第 4 个页签「协议图示」 | **建议 A**：不破坏已批准方案 C 右三页签结构，采集中数值与原始帧对应关系同屏可见；M4 做深度断点/字节着色时再独立成编辑器视图 |
| 本地 Gear 库缓存位置 | A. 应用数据目录 `gear-library/<id>/<versionCode>.wasm` B. 直接读用户导入原文件不复制 | **选 A**：复制入库 + 记 sha256 保证版本可回滚、原文件被删/改名也不影响已存档案运行 |

## 9. Open Questions（已于 2027-01-01 经维护者“好的，继续”确认：三项全部按推荐默认执行，另确认 Gear 锁 0.14.1、本地 LLM 走 HTTP 直连）

1. **M3 范围与排序**：按本 spec 做「Modbus 分组/回退/485 时序/点位表导入 + Gear WasmEdge 桌面运行时与本地多版本」，S7/三菱与 Gear 市场 HTTP/网关 OTA 放 M4 —— 是否同意？
2. **v1 legacy 多值 Gear**：M3 先只对 v1 做清晰识别与拒绝提示（v2 全量支持并实测），v1 多值兼容等有样例或到 M4 再补 —— 是否接受？（如果你手上就有必须在电脑跑的 v1 Gear 文件，告诉我，我们直接纳入 AC 一起测）
3. **WasmEdge 库准备方式**：默认由 CMake 首次从 GitHub 官方 URL 下载 0.14.1 tar.gz 并按本 spec 固定 sha256 校验（也可传 `-DWASMEDGE_ROOT=` 离线指定），不进 git —— 是否同意？

## 10. 实现验证记录与说明（2027-01-01）

### 自动化与实测结果汇总

- **Rust workspace 单测**：`cargo test --offline --workspace`（`sa-gear` 5 个 + `sa-protocols` 5 个）→ **全部通过、0 编译警告**。`sa-gear` 单测包含内联字节码的导入白名单拒绝、死循环 cost limit 熔断并自动重建、50 次加载卸载无泄漏崩溃，以及直接通过 `sa_gear_*` C ABI 加载运行 `serial_frame_v1.wasm`（断言 `{"temp":25,"humi":60}` 与 ACK `55 AA 80`）和 `as_counter_v1.wasm`（断言 `{"sum":6}` 与 ACK `55 06`）。`rust/Cargo.lock` 中仅有 `sa-gear` 与 `sa-protocols` 两个本仓库包，零外部 crate。
- **M2 回归**：`./build/app/sa_m2_tests` → **22 passed, 0 failed**（分组轮询改造后原有用例不受影响；串口 PTY 测试因合批生效每次轮询由 2 次请求降为 1 次请求，模拟器服务总请求数阈值由 ≥8 调整为 ≥4，数值 25.6/48.2 与 CSV 落盘断言不变）。
- **M3 C++ 集成测试**（`sa_m3_tests`，新增独立测试目标）：离线运行 **29 passed, 0 failed**；传入 `SA_EXTERNAL_GEAR_DIR` 读取本机外部现场样本 `10015.wasm`（只读、不入库）后 **30 passed, 0 failed**（其 `values`+`bits` 嵌套 JSON 正确归一出 **960 个点位**且含 `X314=1`）。覆盖：连续点位合并为 1 次 `qty` 批请求、异常地址空洞导致批失败自动回退逐点且好坏点按原索引对齐（坏点 `QVariant` 无效不串曲线）、CSV 中文表头/分号/BOM/带引号逗号解析与坏行拒导入且不改动原列表、导入→导出 CSV→再解析往返、v1 多值返回明确报错提示、经 `sa_gear_feed` C ABI 的死循环 0.215s 熔断、版本台账拒绝同 versionCode 不同 sha256、v1/v2 数值差异回滚、跨线程调用 `GearSession` 被运行时拒绝而同线程正常、`GearSession` 串口回写 ACK、Wizard 离线 hex 回放更新点位与 trace、Gear 档案保存/重载恢复 `gearId` 与版本、Gear 兼容 `ProjectModel` 过 `DataModel::read`、`WizardController` 的 `importGearWasm`/`importPointsFile`/`exportPointsToFile`/按索引切换版本接口。
- **真实串口 PTY 端到端**（`tests/integration/test_gear_pty.py`）：Python 虚拟串口模拟器每 100ms 发送 `AA 55 19 3C 7F` 帧，`WizardController` Gear 周期采集读到 `temp=25`、`humi=60` 且曲线样本 ≥4，同时 Python 串口模拟器真实收到 Gear 回写到串口的 ACK `55 AA 80`（本轮收到 3 个 ACK）→ **PASS**。
- **QML 离屏渲染测试**（`sa_m3_qml_render`，`QT_QPA_PLATFORM=offscreen` + software backend 直接渲染源码目录真实 `WizardFormTab.qml` 与 `ProfilesTab.qml`）：3 张页面（Gear 模式表单、Modbus 点位表与导入导出按钮、设备档案 + 本地 Gear 多版本列表）全部渲染成功，自定义 Qt 消息钩子检查 **0 条 `ReferenceError`/`TypeError`/绑定警告**；人工查看渲染 PNG 确认下拉框回显与 `gearMetaText` 一致、按钮状态正常、点位卡片与导入导出按钮不挤压。离屏渲染过程中抓到并修复了 3 个真实 UI 缺陷：①离线回放完成后 `m_busy` 未复位导致按钮卡在禁用状态；②`WizardController` 漏注册 `gearVersionCode` Q_PROPERTY 导致版本选择拿到 `undefined`；③QVariantList 在 QML JS 里做 `.length`/`model.indexOf` 不稳定，改为 C++ 计算 `selectedGearIndex/Label` 与按索引选择方法。
- **真实打包应用启动检查**：完整构建 `SerialAgent.app` 后启动，用 WindowServer 窗口 ID 截图（`screencapture -l`）人工复核：主窗口 1047×703 正常显示方案 C 工作台，无 QML 报错，`libsa_gear.dylib`、`libsa_protocols.dylib`（`install_name` 均已规范为 `@rpath`）与 `libwasmedge.0.dylib` 在 `.app/Contents/MacOS` 内随包加载成功，`Resources/licenses/WasmEdge-Apache-2.0.txt` 已拷入 bundle。测试结束后已重置 SerialAgent 的 `Crash.Running/ConsecutiveCount` 状态键并正常退出测试实例。
- **许可证门禁**：`license-boundary-check.py` **PASSED**（新增 C++ 全部 `GPL-3.0-or-later`；`tests/fixtures/gears/` 下自研 Gear 源码与预编译小 `.wasm` 明确标 `MIT OR Apache-2.0`，不含客户站点名、不含 SerialAgent GPL 代码；仓库内无 WasmEdge 153MB 大文件、无现场客户 `.wasm`）。
- **交互式鼠标点击自动化说明（环境限制，如实记录）**：验收期间 Mac 屏幕进入锁屏状态，唤醒后系统全局 AX 桥出现持续异常——Python `AXIsProcessTrusted()` 为 True，但连未改动的 VS Code、上游 `Serial Studio Pro` 和 `SerialAgent` 的窗口 `AXSize` 查询均统一返回 `kAXErrorCannotComplete (-25205)`，原生 `System Events` 对所有进程返回 `0` 个窗口。因此未使用 AX 完成整窗鼠标点击脚本，改用上述「离屏 QML 渲染检查 + 按钮后端 `WizardController` 接口全测 + 真实串口 PTY 采集回写闭环 + 真实打包窗口截图」四层证据交叉验证，所有按钮对应的 C++ 槽/方法路径均已直接执行通过。

### 与原设计说明的实现细节

1. Modbus 合批调度放在 C++ 侧新文件 `core/Acquisition/ModbusPoller`（每次批读仍调用 Rust `sa_modbus_read` C ABI 组帧解帧），按功能码分组、地址排序后按 `groupGap` 与 125 寄存器 / 2000 位上限合并，试采与周期采集共用；串口帧间延迟用分段可中断 sleep 实现。`ModbusSession` 新增 `readBlock`（批量原始字节）与 `writeRaw`/`readRaw`（供 Gear 字节通道复用）。
2. `sa-gear` crate 位于 `rust/gear/`（`cdylib` `libsa_gear.dylib`），直接 FFI 到 WasmEdge 0.14.1 官方 C API，强制解释器模式执行并以 `QElapsedTimer`/单调时钟锚定的非递减宿主毫秒注入 `epoch_millis`；触发 trap/cost limit 时自动重建干净实例并在状态里提示“沙箱已自动重置”。`cmake/WasmEdgeRuntime.cmake` 管理官方包下载（内置官方 `SHA256SUM` 的 arm64/x86_64 sha256 固定值）或离线 `WASMEDGE_ROOT` 缓存；`cmake/FixRustDylibs.cmake` 在 cargo 构建后统一改 `@rpath` install_name 并 ad-hoc 重签。
3. Gear `poll_output` 非 JSON 字节只有在 `gearPollWritesSerial`（默认 false）勾选时才写入串口；串口留空的 Gear 档案在「开始采集」时进入纯定时模式（不打开硬件、仅按 `timer_interval`/`pollIntervalMs` 调 `poll_output`），方便用户在无硬件时调试定时心跳类 Gear。点位列表展示最多 1000 个 tag（按 tag 名稳定行序，不随到达顺序跳动），曲线历史跟踪前 256 个 tag（每个 300 点环形缓冲），CSV 在首批点位到达时按实际 tag 表头懒创建写入。
4. v1 legacy 多值导出在加载时识别并返回明确中文错误提示（`sa_m3_tests` 已用 2 返回值 `process` 模块断言错误文本含 `v1`）。
