---
spec: 0151-serialagent-blueprint
title: SerialAgent 产品定位与 AI 优先总体设计（SDD 总纲）
status: approved
created: 2027-01-01
author: addiwang / Kimi
---

# SDD 0151 — SerialAgent 产品定位与总体设计

> **本文档性质**：产品级总体设计说明（SDD 总纲），用于在写任何功能代码前对齐“做什么、为什么、边界在哪、分几步走”。
> 本文件通过评审后标记为 `approved`；随后每个里程碑拆分为独立的子 spec（走仓库 `spec-driven.md` 的“一次批准”门禁）和 `tasks.md` 再开工。
> **本轮只产出本文档，不修改任何产品代码。**

## 1. 问题与动机（Problem / Motivation）

上游 Serial Studio 是一个以“项目文件 + 手工配置”为中心的串口/遥测上位机。真实使用中暴露四组矛盾：

1. **上手链路偏手工**：用户先建项目、建分组、建数据集、配帧格式与解析脚本，再拼仪表盘。对现场工程师和初学者，理解成本高于接设备本身；我们希望反过来——先说“我接的是什么设备、想看到什么”，由 AI 和向导把项目建出来。
2. **界面信息密度高**：主界面 Console 终端启动时会打印一整屏欢迎横幅（ASCII 艺术字 + 版权行 + GPL/Pro 许可说明 + “专业功能”推广列表 + 快捷键提示），挤压了真实数据的显示。已明确方向：**Console 数据面板本身保留**，把这段启动横幅文字从终端里拿走，移入“关于（About）”对话框新增的 Tab 页中。
3. **高级协议被商业版锁定**：Modbus、CAN、OPC UA、S7comm、MQTT 等模块在上游属于 Pro，源码标注 `LicenseRef-SerialStudio-Commercial`。我们希望做**永久免费、完全开源（GPLv3）**的软件，功能逐步对标 Serial Studio Pro 的协议广度，并额外补齐 **BACnet**，覆盖 RS-232、RS-485、CAN、以太网现场总线。
4. **AI 应当是主入口而非附属面板**：现有内置 AI 助手同样属于商业模块（`core/Ui/AI/`、`app/qml/AI/`），GPL 构建中并不存在。SerialAgent 需要自己的开源 AI 内核，把自然语言建模、设备自动识别、协议解释、控制指令生成和 MCP / DeepSeek Harness（DSH）外部 Agent 接入做成一等公民。

商业逻辑也同步改变：**软件本身永远不收费、不设商业解锁版**。若未来收费，只来自与软件解耦的 **RightGate 边缘网关硬件** 以及 **数字孪生（场景建模、行业模型、部署/运维服务）**，不来自软件许可证或功能开关。

## 2. 产品定位（Product Positioning）

**一句话定位**：SerialAgent 是面向工业现场与嵌入式设备的 **AI 原生开源遥测与控制平台**——你说设备，它来连接、建模和生成看板。

三根支柱：

1. **完全开源、永久免费**：软件统一采用 `GPL-3.0-or-later`，**100% 基于上游 GPLv3 代码开发，不使用任何商业部分**（维护者已确认）。仓库构建中只存在可随 GPL 自由分发的代码，不设置 `BUILD_COMMERCIAL` 解锁墙、不做试用到期限制。

   > **关于“商业部分是不是不开源”的事实澄清**：上游商业文件在 GitHub 仓库里能看到源码（source-available），但**许可证不是开源许可证**。其文件头声明 `LicenseRef-SerialStudio-Commercial`，对应 `LICENSES/LicenseRef-SerialStudio-Commercial.txt`（Serial Studio Commercial Source License）：只在持有有效付费 License 的期限内授予编译和使用权利。许可证原文同时明确：纯 `GPL-3.0-or-later` 且不包含任何 Pro Modules 的构建，完全按 GPLv3 享有自由使用、修改和再分发的权利。因此“只用 GPL、不碰商业模块”在法律和技术上都成立。
2. **AI 优先、向导驱动**：默认工作流是“对话/向导 → 自动探测与协议解释 → 生成设备档案与仪表盘 → 试采验证”。项目文件（Project JSON）退居底层持久化格式；手工项目编辑器保留为高级用户的“专家模式”，不再是必经之路。
3. **软件免费、硬件与数字孪生增值**：
   - 软件层：连接、协议解析、看板、AI 助手、MCP、录制回放全部免费开源。
   - RightGate 网关：承载多路 RS-485/232/CAN/以太网接入、边缘采集与协议网关转发，SerialAgent 原生识别和接入 RightGate。
   - 数字孪生：在设备点位和遥测模型之上构建 2D/3D 场景、设备影子、产线映射与行业应用，按项目/部署/服务收费。

> **Gear 的产品类比（维护者定义）**：**Gear 就是 RightGate 网关上的“小程序”**。SerialAgent 在生态中相当于“小程序开发者工具 + 模拟器 + 运行宿主 + 应用商店客户端”四合一：用户在电脑上写（或让 AI 写）一个协议小程序（Gear），用真实串口或抓包在桌面模拟器里跑通看效果，既能直接在本机运行连接硬件，也能安装到 RightGate 网关的小程序容器里长期运行，或通过 Gear 市场分发给其他用户。

> **为什么基于 GPLv3 的 Serial Studio 开发并沿用其项目格式（维护者决策 2027-01-01）**：原 `ProjectModel` 项目 JSON 格式把连接、解析与控件模型结合得成熟合理，没有必要推倒重造一套私有格式；我们明确选择留在上游 **GPLv3 衍生作品**体系内开发（软件永久 GPLv3 开源），商业模式建立在 RightGate 网关硬件与数字孪生服务上。补充法律事实校准：使软件承担 GPLv3 义务的根本原因是复用了 GPLv3 源码（构成衍生作品），而非仅使用相同的 JSON 文件格式；沿用兼容项目格式带来的额外价值是**现有项目、导入导出和 API 生态可以直接继承**。

> **两层用户资产模型 + 方案 C 采集工作台（维护者已批准）**：用户不再以“新建项目”为起点。前台两个概念是 **设备档案（Device Profile：单设备的物理接口参数 + 协议/Gear 引用 + 点位表）** 和 **采集会话（Acquisition Session：1 台或多台设备档案在当前工作台上的实时采集现场）**；底层由它们自动映射生成兼容的 `ProjectModel` JSON。主界面采用**方案 C**：左侧“接入助手栏”（含内嵌分步卡片向导的 AI 对话页签、纯参数表单向导页签、设备档案页签），右侧“采集工作台”（顶部采集控制条 + 下方 `数值表 / 实时曲线 / 原始报文(Console)` 三个页签，Console 收进“原始报文”页签保留）；**取消收到首帧数据就强制跳转到独立 Dashboard 页的行为**，原大屏仪表盘与项目编辑器保留为显式按钮入口（专家/看板模式）。

### 与上游 Serial Studio 的关系与命名

- 代码基于上游 **GPLv3** 部分继续开发（fork 仓库：`addiwang/SerialAgent`）。
- 遵守上游 `TRADEMARKS.md`：修改版对外分发使用 **SerialAgent** 自有名称与图标，不使用 Serial Studio 名称、Logo 或近似商业外观；仅在文档中做“基于 / 兼容 Serial Studio 项目文件格式”的事实性指称。
- 保留原有 GPL 文件的版权与 SPDX 头，新增代码统一标注 `SPDX-License-Identifier: GPL-3.0-or-later`；按 REUSE 规范维护第三方库许可证清单。

## 3. 目标（Goals）

- 用户无需手工建项目即可接入常见设备：最少输入一句话或选择设备类型，AI 完成端口/网络参数建议、协议参数推导、数据点提取和看板生成。
- 提供直观的**软件工作流程示意**与**协议图示**（物理层 → 协议帧 → 数据点 → 看板控件的链路可视化），让用户理解每一步发生了什么，并能在关键节点干预。
- 免费版持续覆盖并超越 Pro 的核心协议面：RS-232、RS-485、Modbus RTU/TCP、OPC UA、BACnet（IP 与 MS/TP）、CAN Bus（含 DBC），以及西门子 S7comm 等 PLC 协议。
- AI 能力可内嵌使用，也可对外开放：支持 MCP（Server 供外部 Agent 调用，Client 供助手调用外部工具），并提供 DeepSeek Harness 接入方案（MCP 直连 + 原生 DSH 插件）。
- 架构为 RightGate 网关与数字孪生预留标准接口（设备模型、点位元数据、实时流推送），软硬件解耦。

## 4. 非目标（Non-Goals）

- 不销售软件许可证，不保留任何“Pro 解锁 / 14 天试用 / 许可证服务器”逻辑（移除相关入口与商业构建分支，简化代码库）。
- 不把上游商业许可源码直接搬进开源仓库（详见第 7 节约束）。
- 不在总纲阶段一次性自研全部工业协议的每一个子标准（如 OPC UA 不做服务器端完整地址空间，优先做客户端读写与订阅；BACnet 优先监控与常用对象读写）。
- 不把 RightGate 固件或数字孪生云平台闭源部分链接进 GPLv3 桌面进程（边界见第 7.4 节）。
- 不在 AI 向导中跳过安全确认自动向 PLC/现场总线写入危险值或刷写固件。

## 5. 需求（Requirements）

1. **R1 品牌与许可纯净**：默认 CMake 配置即 SerialAgent 全功能开源构建（`BUILD_GPL3=ON`，无 `BUILD_COMMERCIAL` 路径）；产物名、窗口标题、About、安装包标识均为 SerialAgent；仓库内不再编译或分发 `LicenseRef-SerialStudio-Commercial` 源文件。
2. **R2 主界面信息收敛（Console 保留，欢迎横幅移入 About 新 Tab）**：主界面保留 Console 数据面板与收发、清空、Text/Hex 切换能力；Console 终端**不再在启动或断开连接时打印欢迎横幅**（即 `Widgets::Terminal::loadWelcomeGuide()` 追加的 ASCII Logo、`Welcome_<lang>.txt` 版权/许可/功能推广文本及快捷键提示），终端区域只用于真实收发数据和必要的连接异常短提示。在 About 对话框中新增 Tab 栏（页签一：“关于”，保留现有 Logo、版本、许可证摘要和按钮；页签二：如“欢迎与版权”/“运行信息”），将 ASCII 横幅（改为 SerialAgent 字样，不用 Serial Studio 商标造型）、上游作者版权致谢、GPLv3 许可说明与支持信息放进该新 Tab 以等宽字体完整展示；原 `Welcome_*.txt` 中的 Pro 试用说明和 Pro 付费功能推广列表在 SerialAgent 中删除，不再展示。
3. **R3 软件工作流程示意**：在欢迎页/向导入口与 About/帮助中提供清晰的软件工作流程图（物理连接 → 协议识别 → 数据建模 → 看板与孪生映射），并在当前连接会话中以协议图示展示“字节流/报文 → 解析字段 → 点位值”的实时映射。
4. **R4 AI 助手为默认入口**：首次启动与空项目状态主行动按钮为“告诉 SerialAgent 你要接什么设备”（AI 助手）与“设备向导”；AI 助手原生支持 DeepSeek（`deepseek-chat` / `deepseek-reasoner` 等）作为默认推荐提供方，同时兼容任意 OpenAI 兼容 API 与本地 OpenAI 兼容服务（如 Ollama）。
5. **R5 向导式设备类型定义**：内置设备类型与场景模板（如温湿度变送器、电表/PLC、变频器、振动传感器、CAN 节点、BACnet 控制器、Modbus 仪表等），向导按“设备类型 → 物理接口（USB 串口 / RS-485 / RS-232 / CAN / 以太网）→ 协议 → 参数与点位”逐步收敛，支持导入设备手册片段/寄存器表（CSV/Excel/PDF 文本/图片文字）辅助建模。
6. **R6 AI 自动生成并试采验证**：AI 能生成连接参数、帧检测规则、解析器（Built-In 模板优先，Lua/JS 兜底）或协议点位表（Modbus 寄存器表、OPC UA 节点、BACnet 对象、CAN DBC 信号），先在沙箱/历史数据上验证，再对真实设备**只读试采**；用户确认数据合理后才落成正式设备配置与看板。
7. **R7 协议覆盖（全部开源可用，按指定顺序推进）**：
   - 已有 GPLv3 基础：RS-232 / RS-485 串口（UART）、TCP/UDP/WebSocket、BLE。
   - **第一批协议顺序（维护者指定）**：**RS-232 → RS-485（半双工方向控制/终端电阻参数）→ Modbus（RTU over 232/485 + Modbus TCP）→ Siemens S7comm（S7-200 SMART/300/1200/1500 常用读写）→ 三菱 PLC（优先 MC/SLMP 协议 3E/4E 帧，以太网与串口；FX 编程口串口协议视具体型号补入）**。
   - 第二批及后续协议（对标 Pro 其余广度 + BACnet）：CAN Bus（含 DBC 与 USB-CAN 接口）、OPC UA 客户端、BACnet（IP 与 MS/TP），以及 MQTT 等。具体排期结合 RightGate 网关硬件接口需求微调。
   - 实现语言允许并鼓励使用 **Rust 或 Wasm 插件**（见 R13、R14），严禁调用上游商业许可源码。 **扩展协议统一使用 Rust 编写（维护者 2027-01-01 铁律）**：所有新增协议栈以 Rust clean-room 原创代码实现于 `rust/` workspace（经薄 C ABI 与 C++ 桥接），严禁复制上游 C++ 商业源码表达；所有 Cargo 依赖经许可证白名单审计（crates.io 已确认可访问）。
8. **R8 双向 MCP**：
   - MCP Server：外部 AI 客户端（Claude Code、DSH、自研脚本）可通过 MCP 发现连接方式、扫描串口/总线、读写数据点、生成/加载项目配置、读取实时帧与控制台内容。现有 TCP 7777 JSON-RPC MCP 保留并增强，补充外部桌面 Agent 常用的 stdio 或 Streamable HTTP 接入桥。
   - MCP Client：SerialAgent 内置助手可把外部 MCP 服务器（如数字孪生平台、数据库、RightGate 管理工具）注册为工具来源。
9. **R9 DeepSeek Harness（DSH）支持**：
   - 路径 A（零安装桥接）：SerialAgent 开启 MCP 服务后，DSH 用户把 SerialAgent MCP 地址加入 DSH 的 MCP 配置即可驱动设备接入与读取。
   - 路径 B（原生插件包）：提供独立可发布的 DSH 插件包（Cordis/dsh 插件规范，TypeScript），通过 `dsh plugin` 安装，封装 SerialAgent 连接管理、设备引导技能（skill）、常用工具快捷调用与结果卡片，发布仓库带 `dsh-plugin` / `deepseek-harness-plugin` topic 便于 DSH 插件市场发现。
10. **R10 配置资产与项目格式兼容**：AI/向导生成的结果可保存为标准项目文件与可复用的“设备档案（Device Profile）模板”；现有 `.json` 项目导入不回归，Quick Plot / Console Only / Project File 三种底层运行模式继续可用。
11. **R11 RightGate 与数字孪生接口预留**：设备档案与数据模型中预留设备类型标识、测点语义标签（单位、物理量、告警阈值、设备/产线归属）和网关路由元数据；RightGate 网关通过标准 TCP/MQTT/Modbus TCP/MCP 暴露采集数据或接收下发配置，不要求桌面软件链接网关私有闭源库。
12. **R12 安全护栏**：默认只读探测；Modbus 写寄存器、CAN 发送帧、PLC（S7/三菱）写软元件或批量执行危险 API 前，UI 必须弹出明确的目标地址与数值确认；AI 工具调用记录可审计（工具名、参数摘要、结果状态）。
13. **R13 Rust 协议栈与 Gear 运行时（与 RightGate 网关一致）**：原 Pro 协议（Modbus、S7、三菱等）可用 **Rust** 独立实现（优先选用 MIT/Apache-2.0 许可 crate，如 `tokio-modbus`）。协议代码既可作为原生 Rust 静态库经 C ABI 编入 SerialAgent（CMake 用 Corrosion 集成），也可编译为 Gear Wasm 插件在沙箱中运行。**Gear 插件运行时统一采用 WasmEdge**（官方 Rust 绑定 `wasmedge-sdk` 及 WasmEdge 运行库均为 Apache-2.0，宽松许可证），且版本与 RightGate 网关对齐（参考后端现有 `wasmedge-sdk 0.14.0` + WasmEdge `0.14.1` 锁定组合），保证“桌面调试通过的 Gear，原封不动下发到 RightGate 网关也能跑”。桌面宿主优先复用你们已有的 `rightgear-runner` / `rightiot` 后端 `protocol_runtime/host` 的宿主实现（版权自有，以 GPLv3 并入本仓库，经 C ABI 供 Qt/C++ 调用）。
    - **版本边界评估（维护者 2027-01-01 拍板）**：WasmEdge `0.20.0-alpha.1`（2026-12-29 发布，当前仍非正式版，正式版最新为 `0.19.0`）含三处硬破坏变更——AOT 二进制版本 `4→5`（旧 AOT 产物须重编）、插件 `API_VERSION` `6→7`（含 C 插件须重编）、WASI/插件内存改为查找导出名为 `memory` 的内存而非索引 0。因此：①**Gear 工控沙箱桌面端继续锁定与 RightGate 网关一致的 `0.14.1`**，等网关升级正式版并完成全量回归后，两端**同步升级**；升级仅需改 `sa-gear` 封装与 CMake 版本/sha256，上层接口不变。②**本地大模型不走 WasmEdge/WASI-NN 沙箱路径**，由 Serial Agent 通过 OpenAI 兼容 HTTP 接口直连云端 API 或本地 `Ollama`/`llama-server` 独立进程（与网关 WasmEdge 版本彻底解耦）。
14. **R14 Gear 插件规范、兼容多代 ABI 与 Gear 市场对接**：**Gear 是 RightGate 网关自有的 Wasm 协议插件规范（`wasm32`），开发语言支持 AssemblyScript（`asc`）和 Rust（`no_std` / `wasm32`）**。SerialAgent 作为 Gear 生态的**桌面运行器、实时调试器、AI 辅助开发工具和市场客户端**：
    - **以已实测的 ABI v2 为主、兼容存量 v1**：`rightgears.zip` 工程库中 Rust/AssemblyScript/C 三类模板与已发布 Gear 均采用 **ABI v2**（规范原文为 `d7linker/WASM_STANDARD.md`）：
      - **导入**：`extern.epoch_millis() -> i64`（宿主时钟）；AssemblyScript 的 `--runtime stub` 会导入 `env.abort`，宿主注册 no-op 实现（不提供 `env.trace`）。
      - **导出**：`memory`（48 页 = 3MB，AS 模板 `initialMemory/maximumMemory` 均为 48，Rust 链接参数配 3MB）；标量 `id() -> u32`、`version_code() -> u32`、`timer_interval() -> i64`（毫秒）；`reserve_input(size: u32) -> u32`（返回可写内存地址，`0` = 拒绝，宿主按 ≤64KB 分片写入）；元数据 `name()/type()/description() -> i32` 返回 `MetaRef{off:u32,len:u32}` 地址或 `-1`。
      - **业务**：`process`（支持 0 参或 1 参 `len` 形式，宿主按导出参数个数自适应）返回 `ProcRef{out_off,out_len,res_off,res_len}` 描述符地址或 `-1`，其中 `out` 为回写串口的原始字节、`res` 为 UTF-8 JSON 解析结果；`poll_output(now_ms: i64) -> i32` 返回 `PollRef{out_off,out_len}` 地址或 `-1`（宿主在 `timer_interval()` 到期时调用，其输出可用于主站轮询/收尾）。
      - **v1/v2 自动识别**：按导出函数返回值个数区分——v2 为单 `i32` 返回，v1 legacy 为 2/4 个多值（Wasm multivalue）返回。选择 WasmEdge 作为运行时也能完整支持这一多值约定并与网关一致。
      - 后端另有一种 `alloc/free/parse_frame` JSON ABI（Phase A 笔记提及），作为后续扩展适配项，优先级放在已大规模现场使用的 ABI v2 之后。
    - **Host API 权限最小集**：默认只注入与后端共享子集一致的宿主函数（如 `epoch_millis`、日志/时间类），**声明 serial/tcp 硬件 IO 的 Gear 默认拒绝加载**（或仅在用户明确授权的调试模式下由宿主代理执行），确保一个 Gear 同时满足后端沙箱和网关运行约束。
    - **Gear 市场对接**：客户端对接你们的 Gear 库/市场接口（`rightgears` 仓 README 记录的生产清单地址为 `.../prod-api/rightgear/ota/manifests`；上传为 `POST /prod-api/rightgear/gears`（`wasmBase64`）+ `POST /rightgear/gears/<id>/publish`；早期笔记还记录过 WASM OTA Console `/api/ota/manifests`，具体默认基址与鉴权以你们确认的生产环境为准），支持浏览、按 sha256 下载校验安装、本地多版本缓存与回滚（解决台账 `version_code` 覆盖问题）、本地 `.wasm` 离线导入、源码（AssemblyScript / Rust）与编译产物关联管理；后续支持将验证通过的 Gear 按网关已验证 OTA 流程推送到在线 RightGate 网关（清 `{id}_aot.so` AOT 缓存 → `wasmDownload` → 等待落盘 → `registerWasmInstance` 核对 versionCode → `setProtocolStack` 重挂；可参考工程内 `devkit/d7t.py` 的 dry-run/check/verify 安全思路，默认先只读核对与 dry-run，写网关需用户确认）。若市场平台后续切换到 GearStar 新平台，以适配层隔离接口差异。
    - **AI 生成 Gear 闭环（核心差异化能力）**：支持在 SerialAgent 内编写/由 AI 根据抓包或协议文档生成 AssemblyScript（或 Rust）Gear 源码 → 本地 `asc`（或 cargo）编译为 `.wasm` → 在桌面沙箱中用真实串口数据或历史抓包回放试采 → 在协议图示中对照“原始字节 → Gear 输出 JSON/点位 → 看板控件” → 用户确认后保存、上传 Gear 市场或下发 RightGate 网关。
    - **沙箱约束**：加载前校验 Wasm 内存上限（沿用 48 页校验）、sha256 与导出函数白名单；单次执行设置超时看门狗与独立 worker 线程，防止死循环卡死 UI。
15. **R15 商业与受限许可证强制披露（维护者红线）**：任何包含 `LicenseRef-SerialStudio-Commercial`、SSPL、BUSL（未到期转换期）、Commons Clause、纯付费商业许可或其他非 OSI 批准许可证的代码、C/C++ 库、Rust crate、npm 包，**必须先显式向维护者报告并取得确认，否则禁止引入**。CI 用 C++ SPDX 扫描 + `cargo deny check licenses` 自动拦截；例外获批项须在 spec 和第三方声明中点名记录。

16. **R16 方案 C 采集工作台与无 AI 可用向导（维护者批准）**：非运行时模式主界面默认显示方案 C 采集工作台：左栏提供「AI 助手（内嵌分步卡片向导）」「参数表单（确定性分步向导）」「设备档案」三个页签；右栏为采集控制条（连接/采集状态、开始/暂停、记录 CSV、保存设备档案、打开大屏看板）及 `数值表 / 实时曲线 / 原始报文(Console)` 三个页签。收到首帧数据不再强制把主页面换成独立 Dashboard。**未配置 DeepSeek API Key 时**，「参数表单」与向导卡片的扫描、参数配置、试采、点位编辑、开始采集全流程依然可完整使用；AI Chat 只是同一向导状态机上的自然语言驱动入口。两层资产（DeviceProfile JSON + 采集会话映射 `ProjectModel`）保证保存后可导出兼容项目文件并打开旧 `.ssproj`/JSON 项目。

## 6. 验收标准（Acceptance Criteria）

- [ ] **AC1（对应 R1）**：干净构建默认开启 `BUILD_GPL3=ON` 且不存在 `BUILD_COMMERCIAL` 选项；`grep` 构建目标源文件列表无 `LicenseRef-SerialStudio-Commercial` 文件；应用标题、可执行文件/bundle 名为 SerialAgent。
- [ ] **AC2（对应 R2）**：启动应用并断开/重连设备观察主界面：Console 面板仍在且能正常收发数据，终端中**不出现** ASCII 艺术字、`Copyright (c) 2020–2026 Alex Spataru` 欢迎块、“专业功能”列表或 Pro 试用推广文字；打开 About 对话框能看到两个 Tab 页，切换到新 Tab 后能看到完整横幅与版权/GPL 说明，切回原 Tab 现有 About 内容和按钮均正常。
- [ ] **AC3（对应 R3、R5）**：新用户在欢迎/向导页能看到软件工作流程示意；选择一种内置设备类型（如 Modbus 温湿度变送器）能进入逐步向导并看到物理层—协议—点位—控件的协议图示。
- [ ] **AC4（对应 R4、R6）**：仅配置 DeepSeek API Key 后，用一句自然语言（例如“COM3/串口 ttyUSB0 接了一个 Modbus RTU 温湿度计，站号 1，读取 0x0000 两个保持寄存器”）可生成 Modbus 配置与温度/湿度控件，试采数据真实刷新；过程中未经确认不发生写寄存器操作。
- [ ] **AC5（对应 R7）**：按第一批顺序在模拟器/真机验证：RS-232/RS-485 串口参数与 485 半双工收发 → Modbus RTU（虚拟串口对）与 Modbus TCP（模拟服务器）→ S7comm（Snap7 Server 模拟器读写 DB 块）→ 三菱 PLC（本地 MC/SLMP 3E 模拟服务器收发软元件批量读写帧）均可发现并读取预设点位；后续批次补充 CAN（DBC 解码）、OPC UA、BACnet 验收。
- [ ] **AC6（对应 R8）**：外部 MCP 客户端通过 MCP 调用 `tools/list` 能看到 SerialAgent 设备与数据点工具，并成功执行一次只读查询与一次需确认保护的写请求拦截。
- [ ] **AC7（对应 R9）**：DSH 环境分别验证路径 A（仅改 MCP 配置即可让 DSH 列出并调用 SerialAgent 工具）与路径 B（`dsh plugin --profile <p> add ...` 安装插件后注册出 SerialAgent 命令/工具与引导技能）。
- [ ] **AC8（对应 R10、R12）**：导入上游示例项目文件正常显示；AI 尝试写寄存器/发 PLC 写请求未获确认时，设备侧收不到写入帧，审计日志记录一条被拒绝/待确认记录。
- [ ] **AC9（对应 R13、R14）**：①至少一个用 AssemblyScript（`asc`，`--runtime stub`）编译和一个用 Rust（`no_std`）编译的 **ABI v2 Gear** 在 SerialAgent 桌面 WasmEdge 沙箱中加载运行，均能正确处理 `extern.epoch_millis` 与 `env.abort` 导入，通过 `reserve_input` → `process` → `ProcRef` 输出正确点位 JSON，并能按 `timer_interval()` 周期触发 `poll_output` 取回轮询字节；②故意超过 48 页（3MB）内存上限或包含死循环的测试 Gear 被拒绝加载或被超时看门狗终止，UI 不卡死；③从模拟市场 manifests 接口拉取 Gear 列表并按 `sha256` 下载安装成功，本地保留两个不同 `versionCode` 并可切换回滚；④开启串口数据源将真实/虚拟串口数据喂给已装 Gear，在协议图示中显示原始帧与解析点位对应关系。
- [ ] **AC10（对应 R15）**：在测试分支故意向 Cargo 添加一个 SSPL/BUSL 或许可证不在白名单的 crate，`cargo deny check licenses` 在 CI 中报错失败；C++ SPDX 扫描脚本对 `LicenseRef-SerialStudio-Commercial` 命中构建清单时报错退出。
- [ ] **AC11（对应 R16）**：启动非运行时主界面即见方案 C 双栏工作台；无 AI Key 状态下可通过「参数表单」完成串口选择、Modbus RTU/TCP 只读试采并开启采集，右侧数值表实时刷新、曲线有数据点、切到「原始报文」可见 Console 报文流；点击「打开大屏看板」能打开原 Dashboard；保存 DeviceProfile 并导出兼容项目文件可重新加载。

## 7. 约束与不变量（Constraints & Invariants）

### 7.1 许可证铁律（本 SDD 最重要的硬约束）

已实测上游源码 SPDX 头，`core/` 下 1391 个 C++ 文件中有 **429 个仅商业许可（无 GPL 授权）**。以下模块**禁止**直接编入 SerialAgent 开源发行版，也**禁止**复制其代码改写：

| 商业许可代码位置 | 规模/范围 | 开源替代策略 |
|------------------|-----------|--------------|
| `core/Ui/AI/`（96 个 C++ 文件）及 `app/qml/AI/` | 内置 AI 助手、Provider、工具调度、AI QML 面板 | **全新编写 GPLv3 模块** `core/Agent/` 与 `app/qml/Agent/`，架构思想参考产品需求，代码独立实现 |
| `core/Protocols/` 下 Modbus、CAN、OpcUa、S7、Iec104、Sparkplug、部分 Tls | 31 个 C++ 文件 | 基于开源第三方协议栈（MPL/LGPL/宽松许可）**新写 GPLv3 适配层**，或基于公开协议规范 clean-room 实现 |
| `core/Devices/IO/Drivers/` 下 Modbus、CANBus、OpcUa、MQTT、USB、Audio 及对应 TCP 驱动 | 驱动封装类 | 新建 `SerialAgent` 自有驱动类接入统一 I/O 接口 |
| `core/Storage/MQTT`、`core/Storage/InfluxDB` | 存储 sink | 如需对应功能，用 Qt MQTT（GPLv3）或 libmosquitto（BSD-3-Clause 双许可）/ libcurl 新写封装 |
| `app/src/Licensing/`、Polar 许可验证、Trial 逻辑 | 商业授权与试用 | **整体移除**，不保留后门或隐藏开关 |

可直接复用的 GPLv3 资产（已验证 SPDX 为 `GPL-3.0-or-later OR ...`）：

- UART、Network（TCP/UDP/WebSocket）、BluetoothLE 驱动，设备管理 `DeviceManager` / `ConnectionManager`。
- 数据模型与解析管线 `ProjectModel`、`FrameBuilder`、`TextCodec`、帧检测、Lua/JS 解析沙箱、QuickPlot、Console/Terminal 控件与 15+ 仪表盘 Widget。
- **API Server（TCP 7777）与 `MCPHandler`、`CommandRegistry`**：已在默认 GPL 构建内编译，可直接作为 AI 工具调用的底座。
- Qt 自带 LGPLv3/GPLv3 模块（QtCore/Gui/Qml/Quick/Graphs/SerialPort/Network 等）。若使用 Qt SerialBus（Modbus / CAN Bus 抽象层），其开源许可为 **GPL-3.0-only**，与 SerialAgent 的 `GPL-3.0-or-later` 兼容（合集按 GPL-3.0-only 部分条款约束，分发时整体满足 GPLv3）。

### 7.2 第三方协议库许可证白名单（选型须逐一核对锁定版本 SPDX）

- `open62541`：**MPL-2.0**，源码已随仓库 `lib/open62541` 附带（用于后续 OPC UA 批次）。
- `tokio-modbus`（Rust）：**`MIT OR Apache-2.0`**（已核实 crates.io 与 Cargo.toml 元数据），纯 Rust 异步 Modbus RTU/TCP，无 C 动态库打包负担，作为 Modbus 的优先 Rust 选型。其它候选 Rust crate 逐一用 `cargo deny` 核 SPDX。
- `libmodbus`（C，备选）：**LGPL-2.1-or-later**，需动态链接并附源码/许可证；选 Rust `tokio-modbus` 后可不引入。
- **WasmEdge 运行时与 `wasmedge-sdk`（Gear 沙箱运行时，主力）**：WasmEdge 运行库与官方 `wasmedge-rust-sdk`（含 `wasmedge-sdk`）均为 **Apache-2.0**（已核实 [wasmedge-rust-sdk GitHub](https://github.com/WasmEdge/wasmedge-rust-sdk) 与 WasmEdge 官方许可声明），宽松许可证，与 GPLv3 主程序兼容。桌面端固定与 RightGate 网关一致的组合版本（参考你们后端已验证的 `wasmedge-sdk 0.14.0` + `WasmEdge 0.14.1` 动态库配对，打包时附带对应 LICENSE 与 NOTICE 文本，不混装系统里其他版本的 `libwasmedge`）。
- Corrosion（CMake ↔ Cargo 集成，Rust 静态库路线用）：MIT；`cxx` 桥（若用）：MIT OR Apache-2.0。Rust 标准库为 MIT/Apache-2.0，rustc 编译器运行时无额外 copyleft 负担。
- **Gear ABI 规范与 Gear SDK（你们自有资产）**：Gear ABI（导出函数签名、内存/JSON 约定、Host API 集合）是你们团队定义并维护的接口规范，**不属于任何第三方 GPL/商业许可**；官方 Rust 编译模板与 AssemblyScript 模板/声明文件统一用 **`MIT OR Apache-2.0`**（或你们自有的宽松许可）发布，确保第三方开发者写的 Gear 插件可以闭源或商业分发而不触发 GPL。移植你们 `rightgear-runner` / `protocol_runtime/host` 的 Rust 代码进本仓库时，确认其由你们持有版权且未混入上游 SS 商业代码后，按 `GPL-3.0-or-later` 并入并标注来源。
- `bacnet-stack`（后续批次）：**`GPL-2.0-or-later WITH GCC-exception-2.0`**（含链接例外），与 GPLv3 组合兼容；引入时锁定 commit 并逐文件核对 SPDX。
- CAN / DBC（后续批次）：SocketCAN（Linux 内核 UAPI）、自写 SLCAN 与 candleLight(gs_usb) 实现及自写精简 DBC 解析器（Rust 或 C++ GPLv3）。
- 所有新依赖必须记录版本、commit 哈希、LICENSE 文件并纳入 `REUSE.toml` 与第三方声明页。

### 7.3 上游同步策略

因为我们会删除商业构建分支并新增自有模块，长期与上游 `Serial-Studio/Serial-Studio` 合并必然产生冲突。策略：

- 不追求持续跟随上游 `master` 的所有提交；以当前对齐的基线提交 `deb0f00` 为起点独立演进。
- 对共享热路径文件（`FrameBuilder`、`CircularBuffer`、`ProjectModel` 等）**少改或只做追加式接口扩展**，降低合并成本；新功能优先放在新目录和新类中。
- 保留 `upstream` 远程仅用于按需挑选 GPL 安全修复（cherry-pick 前核对该文件为 GPL 双许可）。

### 7.4 商业模式边界（RightGate 硬件与数字孪生收费）

- GPLv3 允许用户自由使用、修改和再分发软件；因此“软件本身永不收费”完全成立，商业模式必须建立在硬件、托管服务、行业模型与工程交付上。
- RightGate 网关固件若需闭源，应与桌面软件**运行在不同进程/设备上，通过标准网络协议（TCP/MQTT/Modbus TCP/MCP）通信**，不得静态链接 SerialAgent 的 GPLv3 代码；网关侧如使用 SerialAgent 代码须单独评估开源义务或另获版权授权。
- 数字孪生云服务/渲染器与桌面端通过开放 API（WebSocket/MQTT/HTTP/gRPC）交换设备模型与实时数据，闭源孪生平台不链接 GPLv3 代码，不触发 GPL 传染；桌面端内置的轻量预览组件仍为 GPLv3。

### 7.5 热路径与安全

- 协议轮询（Modbus 超时重试、OPC UA 订阅、BACnet 轮询、CAN 总线接收）在各自驱动线程/异步 IO 中完成，通过队列进入 `FrameBuilder`；不得在 GUI 线程阻塞读写 PLC。
- AI 推理网络请求（SSE 流式）在后台线程处理，UI 只消费增量信号；任何工具调用不得直接跨线程触碰 GUI 对象。

### 7.6 GPL 合规专项核查结论与强制清单（2027-01-01 逐条核对权威文件）

**核查依据原文**：`LICENSE.md`、`LICENSES/LicenseRef-SerialStudio-Commercial.txt`、`LICENSES/GPL-3.0-or-later.txt`（§1 定义、§4、§5、§6、§7、§10）与 `TRADEMARKS.md`、`REUSE.toml`。

**总判定**：在本节 7 条强制约束全部执行的前提下，本 SDD 的整体方案（100% 基于 GPLv3 分支开发 + Rust 自写原 Pro 协议 + Gear 小程序插件与 WasmEdge 沙箱 + About 新 Tab 收纳横幅 + RightGate 硬件/数字孪生收费）**不违反上游 GPLv3，也不触发上游商业许可证（Commercial Source License）的任何义务**。

权威原文中的直接支持点：
- `LICENSE.md` 明确：SPDX 为 `GPL-3.0-or-later OR LicenseRef-SerialStudio-Commercial` 的文件由用户**任选**许可；`BUILD_GPL3=ON` 纯 GPL 构建是 GPLv3 软件，“receive every right the GPL grants — use for any purpose, including commercial use; private and distributed modification; and redistribution in source or binary form — subject only to the GPL's own conditions. **No additional terms apply to GPL builds.**”
- 商业许可证正文（`LicenseRef-SerialStudio-Commercial.txt` 第 6 条）亦明确：“Termination of this License does not affect any rights the Licensee holds under the GPL for GPL builds.”
- 只有 SPDX **单独**为 `LicenseRef-SerialStudio-Commercial` 的文件才是专有 Pro 文件（`LICENSE.md` Proprietary files 节）；双许可文件中附带 `OR` 即用户有权走 GPL 分支。

**7 条强制合规规则（进入 CI 与评审检查单）：**

1. **许可证判定与隔离（§4/§5）**：
   - 判定优先级与 `LICENSE.md` / `REUSE.toml` 第 81 行规则一致：**文件自身 SPDX 头优先**，无头文件查 `REUSE.toml` 注释（注意部分注释带 `precedence = "override"`，以及 `AND` / `OR` 组合，例如 `(GPL-3.0-or-later OR LicenseRef-SerialStudio-Commercial) AND MIT` 整体仍含 GPL 授权）。有效许可证含 `GPL-3.0-or-later`（或 MIT/BSD/Apache 等宽松许可）即可用；**仅**为 `LicenseRef-SerialStudio-Commercial` 的文件不得编译、复制或改写进产品。
   - 商业文件绝不改标 GPL 许可头；可从源码树删除或在 git 中原样保留但彻底排除于构建与发布包（删除商业文件本身合法；在 fork 的 GitHub 历史里保留上游原有许可头与文本不算侵权分发，前提是它们不作为我们 GPL 产品的一部分被编译或授权为 GPL）。
2. **版权声明与修改声明（§4、§5a/b/c）**：
   - 所有沿用 GPL 文件的原始 `Copyright`、许可证与无担保声明保持完整；
   - 修改过的文件在头部加上显著的修改声明与相关日期（如 `// Modified for SerialAgent, 2027-01-01 (or later)`），明确该作品以 GPLv3 授权；
   - SerialAgent 整体源码公开（fork 公开仓），`LICENSE.md` 更新为 SerialAgent GPLv3 路由说明（同时注明基于 Serial Studio GPLv3 代码修改、原作者为 Alex Spataru 等），完整附带 `LICENSES/GPL-3.0-or-later.txt`。
3. **交互界面法律声明 Appropriate Legal Notice（§5d 与 §1 定义）**：
   - GPLv3 要求交互界面有一个方便且显著可见的入口展示：(a) 适当版权声明，(b) 无担保声明（no warranty）、可按本许可传达、以及如何查看许可证副本。
   - 将横幅从 Console 移入 About 新 Tab **完全合法**，前提是 About 继续保留：`Copyright (c) 2020–2026 Alex Spataru`（及贡献者）、GPL 再分发说明、`WITHOUT ANY WARRANTY` 无担保免责声明，并把“查看许可证副本”从仅打开外部网页链接增强为**支持离线查看本地打包的 `GPL-3.0-or-later.txt` 全文**（防止离线/内网用户无法查看）。About 在菜单栏中位置明显可达。
4. **商标与品牌（`TRADEMARKS.md`）**：
   - 修改版对外名称、窗口标题、bundle 名、ASCII 艺术字全部使用 SerialAgent，不用 Serial Studio 名称或近似商业外观；
   - **特别注意**：`app/rcc/logo/` 等图片在 `REUSE.toml` 里虽标 GPL 许可，但 **GPL 版权许可不授予商标权**。Serial Studio 主 Logo 不得作为修改版 SerialAgent 的品牌图标继续使用，M0 必须替换为自有 SerialAgent 图标（非商业图标主题 `iconpacks/basic` 按 `REUSE.toml` 的 GPL/MIT 条款可继续合法使用，去角标或保留按 provenance 核对）。
5. **二进制分发对应源码（§6）与禁止行为**：
   - 若对外分发编译好的 `.app`/DMG/Windows/Linux 安装包，随附 GPLv3 许可证全文，并提供与该二进制对应的 **Corresponding Source**（含全部 GPL 源码、Rust crate 源码、`Cargo.lock`、构建脚本，及所需的 `libwasmedge` 对应源码/获取方式）和构建/安装说明（公开仓库与二进制版本严格对应的 tag/commit 可解决）；
   - **不反编译/反汇编官方 Pro 二进制**来提取协议或 AI 代码逻辑（商业许可与 EULA 禁止/限制此类行为），协议实现只依据公开协议规范与自主设计；绝不破解或绕过官方 Pro 二进制的许可证校验（`LicenseRef-SerialStudio-Commercial.txt` 列为不可补救违约）。
6. **软件权利不设额外限制（§7/§10）与硬件/插件商业边界**：
   - 软件内**不设置 License Key、设备绑定锁或付费解锁墙**；所有基于 GPLv3 的协议与功能对所有兼容硬件（含非 RightGate 设备）同样可用。RightGate 硬件和数字孪生服务靠独立硬件交付、云/私有化部署与工程服务收费（不限制用户行使 GPLv3 权利）。
   - RightGate 闭源固件/数字孪生云服务不链接 SerialAgent GPLv3 代码，通过标准网络协议/MCP 通信。
   - Gear 小程序插件通过公开 ABI 与 WasmEdge 独立沙箱运行，不链接 SerialAgent GPL 库：第三方插件可闭源、可在 Gear 市场定价收费（属于独立作品授权，不限制 SerialAgent 的 GPL 权利）。官方 Gear 模板用 `MIT OR Apache-2.0` 授权（GPLv3 §7 允许附带更宽松权限的额外材料），模板内不含 SerialAgent GPLv3 代码；若第三方插件自行复制了 GPLv3 代码，该插件须按 GPLv3 开源分发。
7. **第三方依赖全树许可证白名单（R15）**：
   - C/C++/QML/资源：许可证扫描同时解析文件头 SPDX 与 `REUSE.toml`；
   - Rust：`cargo deny check licenses` 白名单放行 `MIT`、`Apache-2.0`、`MIT OR Apache-2.0`、`Apache-2.0 WITH LLVM-exception`、`BSD-2/3-Clause`、`ISC`、`Zlib` 等，**明确拒绝 `GPL-2.0-only`**（与 GPLv3 不兼容，不得链进同一二进制）、`BUSL`、`SSPL`、专有商业许可；`MPL-2.0` 或带链接例外的许可证走 `exceptions` 显式审批；
   - 任何商业或非 OSI 开源许可证依赖未经维护者确认不得合入（R15）。

## 8. 前提核查（Premise Check）

- **问题 1：能否靠直接打开 `BUILD_COMMERCIAL` 获得免费 Pro 与 AI 助手？**
  - **实测**：对 `core/` 的 SPDX 头扫描显示 1391 个 C++ 文件中 429 个仅含 `LicenseRef-SerialStudio-Commercial`（其中 `core/Ui/AI` 96/96 全为商业许可，`core/Protocols` 31 个为商业许可）；CMake 中 `BUILD_COMMERCIAL` 明确将 `AI/`、`qml/AI/`、Modbus/CAN/OPC UA 等源文件排除在 GPL 构建之外。
  - **结论**：不能简单“打开开关”。要做完全开源软件，AI 内核与这些协议驱动必须基于 GPL 兼容第三方库独立实现（除非上游版权人另行授予 GPL 兼容授权——列为开放问题，默认假设为拿不到）。
- **问题 2：开源底座（不含商业模块）在本机是否可构建并运行，MCP 是否已在 GPL 版中？**
  - **实测**：2027-01-01 本机（macOS arm64，Homebrew Qt 6.11.2，CMake 4.4.3）按默认 `BUILD_GPL3=ON` 配置编译成功（约 3 分 02 秒，`Serial-Studio-GPL3.app` 正常启动）。`core/Api/CMakeLists.txt` 第 53 行显示 `API/MCPHandler.cpp` 位于基础源文件集而非 `BUILD_COMMERCIAL` 块内，SPDX 为 GPL 双许可。
  - **结论**：GPL 基线可用，API 7777 / MCPHandler / CommandRegistry 可以直接作为新 AI 助手和外部 Agent 的工具底座。
- **问题 4（插件合规与 Gear ABI 现状核查）——ABI v2 已完成源码核实与真机 `.wasm` 实测**：
  - **已核实（直接读取你们 `rightgears.zip` 内的官方模板源码、Node harness 与已发布 `.wasm`）**：ABI v2 签名为单 `i32` 描述符返回（`MetaRef` / `PollRef` / `ProcRef` 小端 `u32` 字段），导入仅 `extern.epoch_millis`（AS 另加 `env.abort` no-op），内存 48 页（3MB），宿主按 ≤64KB 分片调 `reserve_input(size)` 写内存后调 `process`，定时器按 `timer_interval()` 调 `poll_output(now_ms)`。宿主根据导出返回值个数区分 v2（1 个返回值）与 v1 legacy（2/4 个多值返回），根据参数个数区分 `process()` 与 `process(len)`。WasmEdge 运行库与 `wasmedge-sdk` 均为 Apache-2.0，兼容 GPLv3。
  - **实测数字（2027-01-01，Node v24.18.0 纯宿主模拟，仅注入 `extern.epoch_millis`）**：
    - 已解压到仓库外 `~/Documents/开发/rightgears/` 作为本地参考与测试来源（zip 原件在 `~/Documents/开发/rightgears.zip`，不进开源仓库）。
    - **三菱 Q02U Gear `10015.wasm`**（11,454 字节，Rust `no_std` 零第三方 crate 依赖）+ 官方 `harness_v2.js`：**20 项断言全部通过（ALL PASS）**，正确解析 752 个位 + 208 个字（共 960 点）、小端字值（`D300=400`、`D301=0x1234`）及 5s 限流/30s 心跳。
    - **三菱 FX5U Gear `10014.wasm`**（Rust，Modbus TCP）+ 官方 `harness_v2.js`：**全部断言通过（全部通过）**，正确解析 14 个模拟量（如出料温度 600 ℃）与 X/Y 状态位、心跳与去重逻辑。
    - 导出签名实测：`timer_demo.wasm`、`10014.wasm`、`10015.wasm` 三个预编译 Gear 的导入均只有 `extern.epoch_millis:function`，且 `process` 实际导出均为 **0 个参数**（`process.length === 0`），`poll_output` 为 1 个参数——印证了宿主必须按导出参数个数自适应 0 参/1 参（模板源码另有 `process(len)` 版本）。
    - AS 模板静态核查：`package.json` 已声明 `"license": "MIT"`，`asconfig.json` 配好 `runtime: stub`、`initialMemory/maximumMemory: 48`、无 `exportRuntime`。**尚未跑通的本地工具链项**：①npm 访问 `registry.npmjs.org` 与 lockfile 指向的 `registry.npmmirror.com` 均被当前网络拒绝（实测 `ECONNREFUSED`，本地 `~/.npm` 也无 `assemblyscript` 缓存），故 AS 模板的本地 `asc` 编译待有可用 npm 源/离线缓存后补跑 `wasm_as_harness.js`；②Rust 的 `wasm32-unknown-unknown` target 未装（当前仅 `aarch64-apple-darwin`），到 Rust Gear 编译阶段执行 `rustup target add wasm32-unknown-unknown` 即可（预编译 `.wasm` 运行不受影响）。Rust 模板 `Cargo.toml` 暂未写 `license` 字段，后续对外发布 SDK 模板时补上宽松许可声明。
  - **对产品架构的直接指导**：①Gear 本身不碰网络/串口（源码注释明确“齿轮自己不碰网络，宿主保持稳定”），与 Wasm 沙箱最小权限模型天然吻合；②`q02u` 这类工业主站 Gear 由宿主协议栈（网关中的 `attachedMCClient` 三菱主站）先完成网络轮询，再按 `MC<软元件><起始号>+<字节数>\n<负载>` 块帧格式投喂给 Gear；因此 SerialAgent 在复用此类 Gear 时由宿主适配器负责主站轮询与帧封装。同时，Modbus/S7/三菱这类标准协议在 SerialAgent 中仍提供**内置原生 Rust 驱动**（开箱即用、点位直接驱动看板），Gear 插件主要承担**厂商私有协议与存量协议库扩展**，两条路线并行互补。
- **问题 3：DeepSeek 与 DeepSeek Harness 的接入通道是否存在？**
  - **核查**：DeepSeek 提供 OpenAI 兼容 Chat Completions API（`/chat/completions`，SSE 流式、function/tool calling 标准字段），自写客户端无需依赖上游商业 `OpenAICompatibleProvider`。DSH（`deepseek-ai/deepseek-harness`）基于 Cordis“一切皆插件”架构，原生支持 MCP 客户端配置，并提供 `dsh plugin --profile <profile> add <pkg-or-path>` 与 `dsh-plugin` GitHub topic 的插件分发机制。
  - **结论**：MCP 直连 + TypeScript 原生 DSH 插件双路径技术可行；原生插件的精确 manifest 字段在实现 M5 子 spec 时以锁定版本的官方模板实测为准（Premise Check 再跑一次 hello-world 插件安装）。

## 9. 设计（Design）

### 9.1 总体方案（Approach）

以已验证可编译的 GPLv3 代码为底座，剥离商业构建开关与商业专用源码的耦合入口，形成纯开源的 SerialAgent 核心。在其上新建两大 GPLv3 引擎：一是**自有的 `core/Agent/` AI 内核与设备向导引擎**（DeepSeek/OpenAI 兼容协议、工具调用循环、安全确认门），二是**基于开源协议栈的新协议驱动层**（统一注册进现有 `ConnectionManager` / 数据模型管线）。用户侧以“设备档案 + AI 向导 + 协议图示”取代手工项目管理主流程；对外通过现有 MCPHandler/CommandRegistry 与新增桥接层同时服务 MCP 客户端和 DeepSeek Harness 插件。RightGate 网关与数字孪生作为外部标准协议对端接入。

### 9.2 软件工作流程示意（产品主流程）

下图既是产品的**设计工作流**，也是未来直接画进欢迎页/向导页（`R3`）的**用户可见流程图**：

```mermaid
flowchart LR
    subgraph Input["① 意图与现场输入"]
        A1["自然语言描述设备<br/>例：RS485 电表 Modbus RTU"]
        A2["设备手册 / 寄存器表<br/>CSV · PDF · 截图 · DBC"]
        A3["已知设备模板库<br/>电表 · 温湿度 · PLC · 传感器"]
    end

    subgraph Wizard["② AI 向导与协议识别"]
        B1["推荐物理接口<br/>RS-232 / RS-485 / USB / 以太网 / CAN"]
        B2["自动发现与扫描<br/>串口波特率 · Modbus 站号 · 网络发现"]
        B3["协议帧/地址解析<br/>帧头帧尾 · 寄存器映射 · DBC 信号"]
    end

    subgraph Model["③ 建模与试采验证"]
        C1["生成设备档案与点位模型<br/>变量 · 单位 · 缩放 · 数据类型"]
        C2["只读试采 + 沙箱验证<br/>原始字节 ↔ 解析值对照"]
        C3{"用户确认<br/>数据正确？"}
    end

    subgraph Runtime["④ 运行、控制与联动"]
        D1["自动生成仪表盘与控制台<br/>曲线 · 表计 · 组态面板"]
        D2["受控下发命令<br/>按钮/滑块 · 写寄存器需确认"]
        D3["协议图示实时映射<br/>报文 → 字段 → 点位"]
    end

    subgraph Ecosystem["⑤ 记录与生态（免费软件 + 硬件/孪生增值）"]
        E1["本地记录回放<br/>CSV · 会话数据库"]
        E2["MCP / DSH 外部 Agent<br/>AI 自动化测试与诊断"]
        E3["RightGate 网关<br/>多通道边缘采集接入"]
        E4["数字孪生平台<br/>场景映射 · 设备影子"]
    end

    A1 --> B1
    A2 --> B3
    A3 --> B1
    B1 --> B2 --> B3 --> C1 --> C2 --> C3
    C3 -- "重新调整参数" --> B3
    C3 -- "确认" --> D1 --> D2
    D1 --> D3
    D1 --> E1
    D1 --> E2
    D2 --> E3
    D1 --> E4
```

配套原则：**每一步都看得见、可改回**。AI 不是黑盒——协议图示面板实时显示“当前这条曲线/读数来自哪条报文的哪几个字节、经过了什么缩放公式”，出错时用户或 AI 都能定位到解析层、点位层还是物理层。

### 9.3 协议与分层架构

```mermaid
flowchart TB
    subgraph UI["表现与交互层 (QML / Qt Quick)"]
        P1["AI 助手对话面板<br/>(app/qml/Agent)"]
        P2["设备向导 + 协议图示视图"]
        P3["仪表盘 / Console / 项目编辑器(专家模式)"]
    end

    subgraph Core["SerialAgent 核心服务层 (C++ GPLv3)"]
        AG["core/Agent：AI 会话引擎<br/>DeepSeek/OpenAI 兼容 SSE · 工具循环 · 确认门"]
        WF["DeviceProfile / 设备档案库<br/>向导状态机 · 手册/表格导入 · 模板匹配"]
        DS["点位与数据模型<br/>复用 ProjectModel / Dataset / FrameBuilder"]
        API["自动化与开放层<br/>CommandRegistry · API 7777 · MCPHandler"]
    end

    subgraph Drv["驱动与协议层（全部开源实现）"]
        IO0["已有 GPL 驱动<br/>UART(232/485) · TCP/UDP/WS · BLE"]
        MOD["Modbus RTU/TCP<br/>(libmodbus 或自研)"]
        CAN["CAN Bus + DBC<br/>SLCAN / candleLight / SocketCAN"]
        UA["OPC UA 客户端<br/>(open62541 新 GPL 封装)"]
        BAC["BACnet/IP + MS/TP<br/>(bacnet-stack 或自研)"]
        PLC["S7comm / EtherNet-IP<br/>(clean-room / libplctag)"]
        GW["RightGate 接入适配<br/>TCP / MQTT / MCP 标准协议"]
    end

    EXT["外部 Agent 与平台<br/>DeepSeek Harness · Claude Code · DSH 插件 · 数字孪生"]

    UI --> Core
    AG --> WF
    AG --> API
    API --> Drv
    WF --> DS
    DS --> IO0 & MOD & CAN & UA & BAC & PLC
    EXT <-- "MCP (TCP / Streamable HTTP / stdio 桥)" --> API
    GW --> DS
```

### 9.4 协议实现选型表（对标 Pro + BACnet）

按第一批 `RS-232 → RS-485 → Modbus → S7 → 三菱` 排列，后续批次排在其后：

| 批次 / 顺序 | 协议 / 接口 | 选型建议（推荐项加粗） | 许可证 | 说明与验证方式 |
|-------------|-------------|------------------------|--------|----------------|
| 1 | RS-232 | **复用现有 GPLv3 UART 驱动**（Qt SerialPort） | Qt LGPLv3 / GPLv3 | 已有，补齐与上层协议插件的数据帧对接 |
| 2 | RS-485 | **复用现有 GPLv3 UART 驱动 + 新写 485 收发控制** | Qt LGPLv3 / 新写 GPLv3 | RTS/DTR 方向切换或 USB-485 自动流控识别、3.5 字符帧间隔（Modbus RTU t3.5）与超时策略 |
| 3 | Modbus RTU / TCP | **首选 Rust `tokio-modbus` 独立实现 + 新写 GPLv3 驱动适配**（也可抽成 Wasm 协议插件）；备选 clean-room 主站 | `tokio-modbus` MIT OR Apache-2.0；自写代码 GPLv3 | 自写轮询组、站号扫描与寄存器映射，不复制上游 `core/Protocols/Modbus` 代码 |
| 4 | Siemens S7comm | **Rust 自写 S7comm 客户端**（基于公开 RFC1006/COTP/S7 规范，tokio 异步或阻塞 socket） | 自写代码 GPLv3（或 MIT SDK 内核按项目需要定） | 支持 DB/M/I/Q 绝对地址读写（REAL/INT/DWORD 等）；用 python-snap7 / Snap7 Server 做自动化对测 |
| 5 | 三菱 PLC（MC/SLMP 优先） | **Rust 自写 MC/SLMP 协议栈**（3E/4E 二进制与 ASCII 帧，TCP/UDP 与串口透传） | 自写代码 GPLv3 | 软元件 X/Y/M/D/W 批量读写；FX 系列串口编程协议视具体型号另加；用本地 Python/Rust MC 模拟器对测 |
| 后续批次 | CAN Bus | **自写 SLCAN（串口 USB-CAN）+ SocketCAN（Linux）优先**；再补 candleLight(gs_usb) | 自写代码 GPLv3 | SLCAN 跨平台即插即用；自写精简 DBC 解析器 |
| 后续批次 | OPC UA | **open62541（仓库已内置 `lib/open62541`）+ 新写 GPLv3 客户端封装**（或评估纯 Rust `opcua` crate 许可证后择优） | MPL-2.0 / 待核 crate SPDX | 客户端连接、节点浏览、读写与订阅 |
| 后续批次 | BACnet | **bacnet-stack 新封装**（锁定 commit 核 SPDX）；备选自写 BACnet/IP | GPL-2.0+ with GCC-exception-2.0 | BACnet/IP 常用对象读取与 COV；后续补 MS/TP |
| 后续批次 | EtherNet/IP | **libplctag + 新写 GPLv3 封装**（或 Rust CIP 栈 clean-room） | MPL-2.0 / 自写 GPLv3 | 对标 Pro 补充项，排在第一批主协议稳定之后 |
| 后续批次 | MQTT | Qt MQTT（GPLv3）或 Rust `rumqttc`（Apache-2.0，引入前核 SPDX） | GPLv3 / Apache-2.0 | 遥测接入、RightGate 数据上报与后续扩展 |

### 9.5 自有 AI 内核与设备档案设计（不复用商业 AI 代码）

- 新目录：`core/Agent/`（C++，全 GPLv3），`app/qml/Agent/`（QML 面板）。
  - `LlmClient`：基于 `QNetworkAccessManager` 的 OpenAI 兼容 `/chat/completions` 客户端，支持 `baseUrl`、API Key（存系统钥匙串 `QKeychain` 或沿用 GPL 可复用的安全存储方案）、model 名、`stream=true` SSE 解析、`tools` / `tool_calls` 增量拼接。默认预置 DeepSeek（`https://api.deepseek.com`），用户可一键改填 Moonshot、通义、Ollama 等兼容端点。
  - `AgentToolBridge`：把现有 GPLv3 `API::CommandRegistry` 中的命令注册为 LLM tools，并新增面向向导的高层工具（`scan_serial_ports`、`probe_modbus_devices`、`draft_device_profile`、`validate_parser_on_sample`、`apply_profile_to_project`、`read_live_values`），避免让模型直接拼底层几百条 TCP API 命令。
  - `ConfirmationGate`：所有写入类工具与连接配置变更按 `CommandSafety` 分级（只读自动执行；写设备/断连/覆盖配置弹确认卡），结果回灌给模型继续推理。
- **两层资产与向导状态机**：`DeviceProfile`（设备档案，独立 JSON 文件）描述单台设备的物理接口（UART/485 参数或 TCP）+ 协议参数（协议类型，预留 `gear_id`/`protocolRef` 字段供 M3 Gear 接入）+ 点位定义（地址、类型、缩放、单位）+ 默认显示偏好；`AcquisitionSession`（采集会话）绑定 1..N 个设备档案并持有实时轮询状态与点位模型，可映射导出为兼容的 `ProjectModel` JSON（保留打开旧项目文件能力）。**确定性 `WizardController`（纯 C++ 状态机）** 负责阶段推进（选接口 → 参数/扫描 → 选协议 → 试采 → 确认采集），界面「参数表单」与「AI Chat 工具调用」都调用同一个 `WizardController`，保证无 Key 可用、AI 操作可审计且不会绕过确认直接乱写配置。

### 9.6 MCP 与 DeepSeek Harness 设计

- **MCP Server 增强**：现有 `MCPHandler` 通过 TCP 7777 处理 JSON-RPC（`tools/list`、`tools/call`、`resources/read`、`prompts/*`）。补齐两点：
  1. 把设备向导/协议工具与点位资源（`serialagent://profiles`、`serialagent://devices/{id}/points`、`serialagent://telemetry/latest`）纳入 MCP 列表，自动继承 `CommandSafety` 权限策略。
  2. 提供轻量桥接方式供标准桌面 MCP 客户端使用：优先提供 `serialagent-mcp-bridge` 小工具（stdio ↔ TCP 7777 JSON-RPC，或 Streamable HTTP ↔ 内部 MCPHandler），方便 Claude Code / Cursor / DSH 用一条命令配置。
- **MCP Client**：`core/Agent/` 内置 `McpClient`（支持 Streamable HTTP / SSE），让用户在设置里添加外部 MCP 服务器地址，工具经合并和去前缀冲突后供内置助手调用。
- **DeepSeek Harness 原生插件**（放在独立目录 `integrations/dsh-serialagent/`，独立 `package.json`）：
  - 类型：TypeScript Cordis/dsh 插件，采用 `dsh plugin --profile <profile> add ./integrations/dsh-serialagent` 或 npm 包名安装。
  - 职责：启动/发现本机 SerialAgent MCP 端点（或 TCP 7777 桥），向 DSH 注册 `serialagent_*` 工具子集（防止一次性注入几十个工具撑爆上下文，参考 DSH 社区对工具数量的反馈做按需暴露）、注册“工业设备接入”引导 skill（SKILL 文档，教 DSH Agent 按 SerialAgent 工作流提问与验证）和常用斜杠命令（如 `/serialagent status`）。
  - 不在桌面进程内嵌 Node 运行时；插件作为外部进程/包独立分发（MIT 或 GPL-3.0-or-later，建议 MIT 便于 DSH 生态传播）。

### 9.7 主界面与 About 收敛设计（文字来源已在代码中定位，回应前期 UI 讨论）

- **已定位的代码链路**（全部为 GPL 双许可或 GPL 资源，可直接修改）：
  - `core/Ui/UI/Widgets/Terminal.cpp` 的 `loadWelcomeGuide()` 在构造时、断开连接且缓冲区为空时、切换语言时、许可状态变化时，向终端 `clear()` 后依次 `append(Console::welcomeLogo())`、`append(Console::welcomeConsoleText(lang))`、`append(Console::commandPaletteTip())`。
  - `core/Ui/Console/WelcomeText.cpp` 中：`welcomeLogo()` 是写死的 3 行 `SERIAL STUDIO` ASCII 艺术字；`welcomeConsoleText()` 按构建类型读 qrc 资源 `:/messages/gpl3/Welcome_<lang>.txt`、`:/messages/trial/Welcome_*.txt` 或 `:/messages/pro/Welcome_*.txt`（对应 `app/rcc/messages/` 目录），并追加试用剩余天数行；`commandPaletteTip()` 是连接操作提示。
  - 用户看到并贴出的“Pro 试用版 / 专业功能列表”来自机器上已安装的官方 `Serial Studio Pro.app`（trial 分支）；SerialAgent 的 GPL 构建原本会打印 `gpl3/Welcome_ZH.txt`（同样含一大段 Pro 推广内容），两者都属于要移除的 Console 文字。
- **改动方式**：
  1. Console 侧：删除 `Widgets::Terminal` 中构造、断连、切语言、许可状态回调里的 `loadWelcomeGuide()` 触发（方法本身移除或改为不再向终端追加横幅），让 Console 初始为干净的空白终端，只显示真实收发数据。`SilentLinkWatch` 发出的 `noDataHint`（连上设备但长时间无数据/无完整帧时的排障提示）属于故障诊断信息，保留。
  2. About 侧：在 `app/qml/Dialogs/About.qml`（`Widgets.SmartDialog`）顶部加 `TabBar` + `StackLayout`（或等效组件），页签一为现有内容不动；新增页签二放置只读等宽文本视图（支持复制），内容由 `Console::welcomeLogo()`（改为 SerialAgent ASCII 字标）与 `Console::welcomeConsoleText()`（精简为 SerialAgent 版权/原作者致谢/GPLv3 许可与支持链接，不再含 Pro 试用或付费功能列表）拼接提供。M0 阶段顺手清理 `app/rcc/messages/trial`、`app/rcc/messages/pro` 商业宣传文本资源与 `BUILD_COMMERCIAL` 分支，`rcc.qrc` 只保留 GPL/SerialAgent 需要的文案。
- 欢迎页/空状态页增加 9.2 节的**软件工作流程示意**与“AI 助手建项目 / 向导建项目 / 打开已有项目 / 专家模式”四个清晰入口。

### 9.8 里程碑路线图（每个里程碑独立出子 spec，经确认后再写代码）

> **路线优先级调整（维护者 2027-01-01 拍板）**：先把 **RS-232、RS-485 串口本身做细**到市面主流专业串口调试助手（如野人 UartAssist）的水准，紧接着**优先把 Gear 生态做扎实**（Gear 本地开发调试与 AI 生成闭环 → Gear 市场与 RightGate 网关下发/OTA），**PLC 及其它协议（S7、三菱、CAN、OPC UA、BACnet 等）一律推迟到串口和 Gear 搞定后再慢慢加**。已实现的 Modbus RTU/TCP 采集保持可用不删，本轮不再扩张 Modbus 专属复杂功能；多串口多会话并发暂放后续（先把单会话串口体验做透）。

| 阶段 | 内容 | 可验证出口 |
|------|------|-----------|
| **M0 品牌与许可证基线** | 改名为 SerialAgent（CMake target、bundle、标题、图标占位）；移除/隔离 `BUILD_COMMERCIAL` 与 Licensing/Trial UI；清理 QML 中对商业组件的残留引用；建立 CI 许可证扫描脚本（禁止 `LicenseRef-SerialStudio-Commercial` 进入构建清单） | 干净构建出 `SerialAgent.app` 并运行；仓库许可证扫描测试通过 |
| **M1 信息架构、Console 收敛与流程示意** | 按你确认的文字清单把冗余说明移入 About（Console 面板保留）；落地欢迎页/向导首页的软件工作流程示意（9.2 图）与四大入口；改分支名/整理基线分支 | AC2、AC3 的流程示意部分 |
| **M2 方案 C 采集工作台 + 两层模型 + 无 AI 可用向导 + DeepSeek 接入壳**（维护者批准调整） | 重构非运行时主界面为方案 C（左侧 AI/参数表单/设备档案三页签，右侧控制条 + 数值表/实时曲线/原始报文(Console) 三页签，取消首帧强制跳 Dashboard，Console 面板嵌入“原始报文”页签）；`DeviceProfile` 两层模型与导出兼容 `ProjectModel` JSON；确定性 `WizardController`（串口枚举、232→485 参数、扫描、Modbus RTU/TCP 只读试采与周期采集）；自研 GPLv3 `LlmClient`（DeepSeek OpenAI 兼容 SSE + tool calling）+ 向导工具桥与确认门、Key 安全存储；无 Key 完整降级纯向导 | 新 AC11、AC4 中的对话与工具调用部分；Python 虚拟串口 Modbus RTU 模拟器与 Modbus TCP 模拟器端到端测试 |
| **M3 Modbus 工业强化 + Gear WasmEdge 运行时落地（已完成）**（Rust 栈） | Modbus 轮询组、寄存器表导入、RS-485 半双工时序完善；**搭建与网关同版本的 WasmEdge Gear 宿主**：跑通 ABI v2（含 v1 多值识别），本地 `.wasm` 导入、多版本缓存与回放试采；把 Gear 解析结果以 `DeviceProfile.protocol = gear` 接入同一采集工作台与协议图示；把 Corrosion/Rust-C ABI 桥进一步复用 | AC5 的 Modbus 完整部分、AC9 的沙箱与兼容加载部分 |
| **M3.5 RS-232 / RS-485 串口精细调试台**（当前最优先，子 spec：`0158-serial-232-485-deep-assistant`） | 界面拆出独立「RS-232 串口」「RS-485 串口」透传入口（区别于 Modbus/Gear，纯字节流无需填寄存器点位）；串口参数全配（含 RTS/CTS、XON/XOFF 流控、DTR/RTS 手动控制与 CTS/DSR 状态灯、热插拔刷新）；发送区支持 Hex/ASCII/UTF-8/GBK 与转义符、帧头帧尾 + 和校验/异或/CRC16-Modbus/CCITT 组帧、快捷指令库（增删改/导入导出/随档案保存）、定时与批量顺序发送；自动应答规则（模拟下位机、可配延时与自动补 CRC、命中计数）；接收静默切帧（一帧一行+时间戳）、收发字节统计与原始 bin/带时间戳日志导出、一键喂给 AI 分析报文；485 专属本地回显滤除（仅滤与 TX 完全匹配的前缀）与总线发送前静默保护；AI 发串口帧走确认卡门（写设备必确认） | `0158` 的 AC1–AC7（PTY 虚拟串口真实收发/切帧/回显滤除/自动应答/定时批量/组帧校验测试 + 确认门测试 + QML 渲染与实机检查） |
| **M4 Gear 本地开发调试台 + AI 生成 Gear 闭环**（提前到 PLC 之前） | Gear 源码（AssemblyScript / Rust no_std）导入与编辑、本地一键编译（`asc --runtime stub` / `cargo build --target wasm32-unknown-unknown`，工具链已在 M3 前提核查中实测打通）、单帧/序列抓包回放调试（输入历史帧列表、逐帧喂入、输出 JSON/回写 diff 对比）、协议图示对照增强；AI 根据协议文档/串口抓包生成 Gear 源码 → 自动编译 → 沙箱回放试采 → 报错回灌修错（有界重试）→ 保存 Gear 版本与设备档案 | `0158` 之后的 Gear 开发台子 spec AC（编译真实 AS/Rust 样例、回放 diff 正确、AI 修错闭环 mock/在线验证） |
| **Gear 市场客户端 + RightGate 网关下发/OTA**（紧随 Gear 开发台，在 PLC 之前） | 对接生产 Gear 市场 manifests HTTP 接口（开工前确认生产基址与鉴权方式），浏览/搜索、按 sha256 强制校验下载安装进 M3 本地多版本库、版本切换/回滚界面打通；RightGate 网关连接与只读核对、OTA 下发 dry-run 预览 → 用户确认后下发（清 `{id}_aot.so` 缓存、`wasmDownload`、版本核对、`setProtocolStack`）与安全回滚 | 模拟市场 manifests 端到端 + 网关 dry-run/确认门测试（真实网关验证由维护者现场配合） |
| **M4 S7 → 三菱（MC 3E 优先）原生 PLC 驱动**（**推迟**：待串口与 Gear 做扎实后再排期） | 按第一批顺序用 Rust 实现 S7comm 与三菱 MC/SLMP（3E）并接入同一工作台与 `WizardController`（用户可继续沿 232→485→Modbus→S7→三菱 向导顺序扩展）；**Gear 市场客户端**（浏览、sha256 下载、多版本回滚）；AI 根据抓包/协议文档生成 Gear 源码、编译试采修错并保存为设备档案 | AC5 的 S7/三菱模拟器部分、AC9 完整通过 |
| **M5 后续 PLC/总线协议批次（推迟至串口与 Gear 之后）+ DSH 深化 + 数字孪生对接** | 按 RightGate 出货优先级接入 CAN、OPC UA、BACnet；开放 MCP 向导/设备工具与 DSH 原生插件（`integrations/dsh-serialagent`）使外部 Agent 驱动工作台；按需打通 RightGate OTA 下发与数字孪生 WebSocket/MQTT 数据出口 | AC5 后续批次、AC6/AC7、RightGate 或模拟网关数据进入看板 |
| **本地大模型推理后端插件（独立可选里程碑，排在 M3 或 M4 之后执行）**（维护者 2027-01-01 同意纳入） | AI 设置支持「云端 API（Key）」与「本地模型」双模式；本地模式复用 `LlmClient` OpenAI 兼容接口外接 Ollama / `llama-server`（**不在主进程内链接推理引擎**，不把模型权重打进安装包）；支持本地模型探测、下载进度与 sha256 校验、可选独立子进程托管；8B Q4 推荐在 32GB 内存机器运行，定位内网离线/隐私轻助手，所有写操作仍走确认门，参数表单始终兜底（子 spec：`0156-local-llm-backend`） | `0156-local-llm-backend` 的 AC1–AC5（本地 mock OpenAI 服务 + 真实本地推理冒烟 + 确认门兜底 + 权重不分发合规检查） |

### 9.9 预计影响文件（仅说明未来范围，本轮不修改）

本 SDD 总纲阶段仅新增一个文件：

| 文件 | 变更 | 行数估计 |
|------|------|---------|
| `doc/claude/specs/0151-serialagent-blueprint/spec.md` | 新建 SDD 总纲（本文件） | +约 380 |

后续里程碑预计新增/涉及的主要目录（详细逐文件清单在各里程碑子 spec 的 Affected files 表中列出并经单独批准）：

- 新增：`core/Agent/`、`app/qml/Agent/`、`core/ProtocolsSa/`（或 `drivers/sa_*`，命名在 M0 定）、`integrations/dsh-serialagent/`、`scripts/license-boundary-check.py`。
- 修改：`CMakeLists.txt`、`core/*/CMakeLists.txt`、`app/CMakeLists.txt`、`app/qml/main.qml`、`app/qml/MainWindow/MainWindow.qml`、`app/qml/MainWindow/Panes/Console.qml`、`app/qml/Dialogs/About.qml`、欢迎/向导相关 QML。

### 9.10 热路径与线程影响（Hotpath & Threading）

- **是否触碰现有 hotpath**：总纲本身否。后续 Modbus/CAN/OPC UA/BACnet 驱动数据进入现有 `FrameBuilder` 时遵守现有 SPSC、`Qt::QueuedConnection`（跨线程投递帧/信号）与不分配原则，不改动 `CircularBuffer` 核心算法。
- **跨线程信号**：新增协议工作线程 → 主线程的数据模型更新一律使用排队连接或投递到现有 Pipeline 队列；AI SSE 流解析在 worker 线程累积，向 UI 发送节流后的增量文本（如每 30–50ms 一批），避免每个 token 触发一次完整 QML 布局。
- **时间戳**：协议数据帧在驱动边界打时间戳，AI/上层不重打。

### 9.11 关键取舍（Tradeoffs）

| 决策点 | 备选方案 | 推荐与理由 |
|--------|----------|------------|
| Pro 协议与 AI 代码来源 | A. 向上游买商业授权闭源使用；B. 直接复制后开源（侵权不可行）；C. 用开源协议栈 + 新写 GPL 代码 | **选 C**。符合“完全开源、永不收费”定位；除非上游版权人书面同意将这些模块以 GPLv3 双许可放出（见开放问题 1） |
| Modbus 实现 | A. libmodbus 动态链接（LGPL-2.1+）；B. 自研精简 GPLv3 主站 | **倾向 A 快速起步**，B 作为零外部动态库打包备选。Modbus 主站 RTU/TCP 本身代码量不大，若打包跨平台动态库麻烦可在 M3 子 spec 切换 B |
| AI 入口形态 | A. 独立聊天页；B. 侧边常驻助手 + 主画布随 AI 生成的看板联动 | **推荐 B（侧边助手 + 主画布联动）**。看板和协议图示始终可见，AI 修改配置后用户立即看到右侧结果变化，比纯聊天窗口更适合工业调试 |
| 项目模型 | A. 废弃现有 ProjectModel 另起炉灶；B. 保留为底层存储，上面加 DeviceProfile + 向导 | **选 B**。保留 CSV 回放、仪表盘、Lua/JS 解析等成熟资产，不炸毁现有项目兼容性 |
| DSH 接入 | A. 只做 MCP 配置说明；B. 只做原生插件；C. MCP 先行，原生插件封装增强 | **选 C**。MCP 几乎零成本立刻可用，原生插件再补技能引导、命令与工具裁剪体验 |

### 9.12 风险（Risks）

1. **协议自研工作量与正确性风险**：OPC UA 安全策略、BACnet MS/TP、S7 变种细节多。缓解：优先使用 open62541 / bacnet-stack / libmodbus 成熟栈，自写部分用 Python 模拟器与回环测试做 CI，先只读后写。
2. **商业许可证残留风险**：QML、资源文件（`app/rcc`）、翻译文件或 CMake 片段中残留商业专属引用或图标，导致 GPL 构建失败或误打包。缓解：M0 建自动扫描脚本 + 干净机器从零 configure/build 验证。
3. **AI 误写现场设备风险**：幻觉生成的寄存器地址或 CAN ID 可能造成设备误动作。缓解：默认只读、写入白名单与数值上下限、强制人工确认卡、所有写操作进审计日志。
4. **上游分叉漂移风险**：自写协议驱动走独立管线接口，若上游大改 I/O 接口，手工同步成本上升。缓解：锁定基线，不为追新而追新；用 `upstream` 仅同步 GPL 安全补丁。
5. **商标风险**：对外发布改名后的软件若沿用 Serial Studio 图标或名称会被商标政策禁止。缓解：M0 替换名称、Logo 与 trade dress，仅保留事实性兼容说明。

### 9.13 测试策略（Tests）

- **静态/构建门禁**：`scripts/license-boundary-check.py` 检查 CMake 编译源文件列表无商业 SPDX 文件，QML/资源无商业独占资源依赖；`BUILD_GPL3=ON` 从零干净构建（macOS 先行，后续 Linux/Windows CI）。
- **C++ 单元测试**：开启 `SS_BUILD_TESTS` 为 DeviceProfile 校验、DBC 解析、Modbus 帧封装、S7 地址解析、OpenAI SSE 解析器（喂录制的 DeepSeek 流式 chunk 样本）写纯逻辑测试，不依赖真实设备。
- **协议模拟器集成测试**：Python 脚本启动 Modbus TCP server、open62541 server、BACnet/IP 模拟服务、虚拟串口对 Modbus RTU，驱动运行中的应用（通过 TCP 7777 API 或 MCP）读取点位并断言数值。
- **MCP / DSH 验证**：用标准 JSON-RPC 客户端断言 MCP `tools/list` 与 `tools/call` 安全分级；在 CI 或干净目录用锁定版本 `dsh` 执行 `plugin add` 验证插件加载与工具注册（不污染用户日常 profile）。
- **UI 人工验收**：每个里程碑对照其 AC 清单启动 SerialAgent 实机走一遍“对话 → 向导 → 协议图示 → 试采 → 看板”流程。

### 9.14 Rust 与 Gear（RightGate 自有 Wasm）插件平台详细设计

> **定义校准（2027-01-01 维护者确认）**：本文中的 **Gear 指 RightGate 网关自有的 Wasm 协议插件规范与生态**，不是外部区块链 Gear Protocol；**不涉及 `gstd` 或链上 `gr_*` 系统调用**。Gear 插件用 AssemblyScript（`asc`）或 Rust（`no_std`/`wasm32`）编写，在网关侧由 **WasmEdge** 执行。本机资料核对来源：`Documents/产品/硬件/协议与设备支持清单-20261113.md`、`Documents/addi2026/共享/技术开发/开发环境/未命名 2.md`、`未命名 4.md`、`Documents/addi2026/如朋/物联网/未命名.md`、`rightiot新测试.md`。

1. **SerialAgent 在 Gear 生态中的角色（核心价值）**：
   你们此前的技术笔记里已经提出“桌面端本质就是把 `rightgear-runner` 的能力包装成服务 + 前端界面，作为本地网关或调试器”。SerialAgent 正好把这个定位做成成熟的开源桌面产品，并补上三块拼图：
   - **存量 Gear 直接跑**：已在 RightGate 上现场闭环的消防/工业主机解析 Gear（如 Tyco、海湾、蓝天、松江、青鸟等 RS-232/RS-485 协议），装进 SerialAgent 后，用户直接在本机电脑插 USB 转串口/485 就能连接设备看数据、出曲线、看告警，不必先部署网关。
   - **Gear 的开发与调试台**：提供源码编辑（AssemblyScript / Rust）、一键编译（本地 `asc` / cargo）、串口/TCP 真实数据源或抓包文件回放、单帧断点/输入输出历史、字节到点位的**协议图示**对照。
   - **AI 驱动的协议插件工厂**：AI 根据用户粘贴的厂商协议文档、串口抓包片段或现有寄存器表，自动生成符合 Gear ABI 的 AssemblyScript（首选，模板成熟、编译快）或 Rust 源码，自动编译进沙箱试采验证，失败时把解析异常/JSON 差异回灌给 AI 自动修错，直到试采结果正确，再由用户一键发布到 Gear 市场或下发到 RightGate 网关。

2. **架构分层（保证“桌面与网关行为一致”）**：

   ```mermaid
   flowchart TB
       subgraph GearSource["Gear 插件开发侧"]
           S1["AssemblyScript 源码<br/>(asc 编译)"]
           S2["Rust 源码 no_std/wasm32<br/>(cargo build --target wasm32-unknown-unknown)"]
           AI["SerialAgent AI 助手<br/>抓包/文档 → 生成源码 → 编译 → 自动试采修错"]
       end

       subgraph Desktop["SerialAgent 桌面端 (GPLv3)"]
           H0["Qt/QML 表现层<br/>编辑器 · 协议图示 · 实时看板 · Gear 市场页"]
           H1["宿主适配层 Host Adapter<br/>数据源：串口(RS232/485) · TCP/UDP · 抓包回放 · 模拟器<br/>帧输入 → 调用 Gear → 输出点位/JSON 入库与上图表"]
           H2["Gear 运行时服务 (Rust staticlib + C ABI)<br/>复用 rightgear-runner / 后端 protocol_runtime/host 逻辑<br/>内嵌 WasmEdge 0.14.x（版本与 RightGate 网关锁定一致）"]
           H3["Gear ABI 适配层<br/>主力：ABI v2（单 i32 描述符 ProcRef/PollRef + reserve_input/poll_output/timer_interval）<br/>兼容：v1 legacy（2/4 多值导出自动识别）· 后续按需接后端 parse_frame JSON ABI"]
           H4["Gear 本地仓库与市场客户端<br/>多版本缓存 · sha256 校验 · 版本回滚 · 源码版本关联"]
       end

       subgraph Eco["RightGate 生态（你们自有）"]
           M["Gear 市场 / WASM OTA Console<br/>GET /api/ota/manifests<br/>(id, name, type, versionCode, sha256, url)"]
           G["RightGate 网关 (iG200 / D7Linker)<br/>WasmEdge 运行时 + OTA wasmDownload"]
       end

       S1 & S2 --> H2
       AI --> S1
       H0 --> H1 --> H2 --> H3
       H2 --> H4
       H4 <-- "manifest 拉取 / sha256 下载 (后续上传发布)" --> M
       H4 -->|"验证通过一键推送 OTA / 网关绑定"| G
   ```

3. **Rust ↔ Qt/C++ 集成方式**：
   - 新增 Rust workspace 子工程（如 `integrations/gear-runtime/`），编译为 `staticlib`（crate 名 `serialagent_gear`），内部调用 `wasmedge-sdk`（锁定与 `libwasmedge` 动态库严格匹配的版本，参考你们后端 `0.14.0` sdk + `0.14.1` runtime），并移植/复用你们自有的 `host.rs` 与 ABI 适配代码。
   - 对外只暴露少量 `extern "C"` 函数（例如 `sa_gear_runtime_init`、`sa_gear_load(wasm_ptr, len)` 返回实例句柄、`sa_gear_feed(...)`、`sa_gear_poll(...)`、`sa_gear_last_error()`、`sa_gear_unload(handle)`），C++ 侧用一个小型 RAII 包装类（QObject 子类 `GearInstance`）调用；CMake 通过 Corrosion 构建该 Rust target。
   - 每次解析调用放在专用 Rust worker 线程池执行，结果通过 Qt 元类型信号排队投递回 UI；防止插件死循环阻塞界面（WasmEdge 支持执行中断/超时配置或看门狗终止实例后重建干净沙箱）。

4. **Gear ABI 适配与点位落地细节**：
   - **v1/v2 探测顺序（依据官方模板 README 与 harness 实证）**：实例化后检查 `process` 与 `name` 等导出函数的 Wasm 函数签名：返回值为 1 个 `i32` 即 **ABI v2**（按 `MetaRef/PollRef/ProcRef` 小端 u32 描述符读取）；返回值为 2 或 4 个值即 **v1 legacy 多值 ABI**（宿主直接按多值返回参数取 ptr/len）。`process` 若声明 1 个 i32 参数则传写入字节数 `len`，若为 0 参则不传参（实测 `10015.wasm` 的 harness 即直接调 `process()`）。加载前校验初始/最大内存 ≤48 页（3MB），注入 `extern.epoch_millis` 与 `env.abort` no-op。
   - **串口回写与轮询时序**：`process` 输出 `ProcRef` 时，`out`（`out_off/out_len`）是插件要求**回写到串口/下位机的字节**（如应答帧），`res`（`res_off/res_len`）是 UTF-8 解析结果 JSON；宿主先把 `out` 写入对应物理通道，再把 `res` 解析进点位模型。定时器按 `timer_interval()`（>0 且达到宿主最小粒度，如 ≥1000ms）调用 `poll_output(now_ms)`，其返回字节可用于主动轮询或收尾半帧。这样 Modbus 主站轮询、消防主机 3 秒轮询都能在桌面完整复现，而 Gear 自身仍不直接打开硬件句柄。
   - **统一内部输出模型 `GearOutput`**：把 `res` JSON 统一归一成内部结构（点位键值、数值/布尔/字符串类型、可选单位与时间戳、原始告警状态、统计信息），并提供两条展示路径：
     a) **快速通道（推荐初版）**：解析出的点位直接映射为 SerialAgent 仪表盘 Dataset/控件（对消防火警事件、Modbus 点位集合、三菱软元件包等非标准分隔符输出比强转文本行更直接）；
     b) **传统通道（兼容 QuickPlot/回放）**：把点位编码为 JSON 单行或键值对喂给现有 `FrameBuilder`，复用现成的曲线、CSV 导出与历史记录。两条通道底层共用同一份解析输出，用户切换无感。
   - **主站型 Gear（如 `10015` Q02U）的兼容**：针对依赖宿主 MC 主站投喂 `MC<软元件><起始号>+<字节数>\n<负载>` 帧的 Gear，SerialAgent 的宿主侧提供可选的“主站轮询桥”（先用内置 Rust 三菱 MC 主站读软元件块，再封装成该约定格式喂给 Gear），或直接走内置原生三菱驱动解析。第一版优先把通用原始串口型 Gear（消防、仪表私有协议）做扎实，主站桥作为适配器选项实现。

5. **Gear 市场与本地版本管理**：
   - 用 `MarketProvider` 接口抽象市场源（首版适配你们现有 Gear 库 manifests HTTP 接口，预留 GearStar 新平台适配）：
     - 拉取市场清单 → 列表展示（名称、类型 parser/codec/filter、描述、`versionCode`）；
     - 安装时按 `url` 下载，强制核对 `sha256`，不符拒绝安装；
     - 本地存储布局按 `<gear_id>/<versionCode>.wasm` 保留历史版本与元数据，并关联源码/协议文档 URL（若用户本地有源码则关联本地源码路径），支持一键切换/回滚版本，避免笔记中提到的 `rightiot_gear` 台账单份 `source_code` 覆盖丢历史的问题。
   - 向市场发布（需要账号/权限时走你们后端现有发布接口，认证方式开工前确认）；下发到网关复用 RightGate 现有 OTA 机制（manifest + sha256 + 网关 `wasmDownload` / 网关远程控制协议）。

### 9.15 会不会违反上游/其 GPL 协议？（直接结论与边界）

针对“用 Rust 自研原商业协议 + 做成 Rust / AssemblyScript Gear Wasm 插件放到你们的 Gear 市场”是否违反 GPLv3，分四种情形给出明确结论：

| 情形 | 是否违反 GPLv3 | 原因与必须遵守的条件 |
|------|----------------|----------------------|
| **1. 我们用 Rust 从零自写 Modbus/S7/三菱实现，编进 GPLv3 的 SerialAgent** | **不违反** | GPLv3 不限制开发语言，也不限制实现与上游 Pro 相同的协议功能（协议规范与功能思想不受版权保护，保护的是代码表达）。只要代码是我们原创或来自 GPL 兼容 crate（如 `tokio-modbus` 的 MIT/Apache-2.0），不复制上游 `LicenseRef-SerialStudio-Commercial` 源码即可。 |
| **2. Gear 插件（Rust 或 AssemblyScript 编写，符合你们自有 Gear ABI），不链接 SerialAgent 的 GPL 代码，由 WasmEdge 沙箱动态加载运行** | **不违反，插件可以闭源、可以在市场收费** | Gear ABI 是你们自己的规范，不是上游 Serial Studio 的代码。插件只与公开的 ABI / 字节缓冲区 / JSON 消息接口交互，属于独立作品在运行时由宿主加载执行（GPLv3 第 5 条的独立作品聚合/组合边界）。上游 GPLv3 **管不到你们的 Gear 插件**。 |
| **3. 我们把你们自有的 Gear 宿主执行器代码（`rightgear-runner` / `protocol_runtime/host`）并入 SerialAgent 作为 GPLv3 运行时，并用它加载第三方闭源 Gear 插件** | **不违反** | ①你们对自己拥有版权的宿主代码以 GPLv3 授权发布完全合法；②宿主运行时本身是 Apache-2.0 的 WasmEdge，宽松许可证与 GPLv3 兼容；③闭源第三方 Gear 插件通过 Wasm 实例的导出函数被宿主调用，并不链接宿主的 `.a`/`.so` 代码，不构成 GPL 衍生作品（正如闭源 Python 脚本在 GPL 程序解释器里运行不自动变成 GPL，前提是没有内嵌 GPL 代码且只走公开 ABI）。为边界更稳，插件声明的导入函数仅限公开的最小 Host API（`epoch_millis` 等），不开放宿主内部 C++ 对象指针给插件调用。 |
| **4. 危险红线情形（这些才会违反 GPL 或商业许可证）** | **会违反！严禁** | (a) 复制上游 `LicenseRef-SerialStudio-Commercial` 的 C++/QML 源码进 SerialAgent 或进 Gear 插件；(b) 某个 Gear 插件直接静态链接 SerialAgent 的 GPLv3 Rust/C++ 静态库、或直接复制 `SerialAgent` GPLv3 源码进插件代码——此时该插件成为 GPL 衍生作品，**闭源分发该插件违反 GPLv3**；(c) 把 GPLv3 代码与上游 SS 商业源码混编后对外分发；(d) 插件内直接内嵌 GPL 许可的第三方 C/Rust 代码（例如把某个 GPLv3-only 的 Rust crate 编进 `no_std` Wasm 插件）却声明闭源许可。 |

**落地防线（写进工程流程，不靠口头保证）：**

1. **Gear 编译模板与声明文件独立授权**：官方 Gear AssemblyScript 模板（`.ts` 声明/入口模板）和 Rust Gear 模板 crate 采用 **`MIT OR Apache-2.0`** 双许可（放在仓库独立目录或单独模板仓库，文件头明确 SPDX），并在 README 写明：“本模板/SDK 可自由用于开源或闭源商业 Gear 插件，不要求插件开源。”模板里**绝不包含** `core/` 下的任何 SerialAgent GPLv3 代码。
2. **Gear ABI 公开文档化**：把三代 Gear ABI 导出函数签名、内存约定、Host API 列表和 `ProtocolParseRequest`/`ProtocolParseResult` JSON Schema 整理成公开规范文档（文档本身可用 CC-BY-4.0 或宽松许可），第三方用任何语言按规范实现即可。
3. **Gear 市场条目增加许可证字段**：现有 `OtaManifest` 字段（`id/name/type/versionCode/sha256/url`）之外，在市场与本地台账扩展可选字段 `license`（SPDX，默认如 `Proprietary` 或 `MIT`）与 `sourceUrl`（若许可证为 GPL/LGPL 则必填，提供对应源码下载地址），尊重插件作者自主选择的授权方式。
4. **Cargo / C++ 许可证 CI 门禁（对应 R15）**：所有仓库内 Rust workspace（含 Gear 运行时 `staticlib`）配 `cargo deny`（`licenses.allow` 白名单含 `MIT`、`Apache-2.0`、`MIT OR Apache-2.0`、`Apache-2.0 WITH LLVM-exception`、`BSD-2-Clause`、`BSD-3-Clause`、`ISC`、`Zlib` 等），白名单外的许可证在 CI 构建时报错并通知维护者审批确认。

## 10. 待确认问题（Open Questions — 开工前请你拍板）

**已确认关闭的问题：**

- ~~上游商业代码授权~~ → **已拍板**：完全基于上游 GPLv3 部分开发，不使用任何商业部分（见第 2 节与第 7.1 节）。
- ~~M1 移入 About 的“文字”具体指什么~~ → **已确认**：即 Console 终端的启动欢迎横幅（ASCII 艺术字 + 版权 + 许可/Pro 试用与功能推广文字 + 快捷键提示），Console 面板保留，文字移入 About 新增 Tab（见 R2 与 9.7 节）。
- ~~协议优先级确认~~ → **已拍板第一批顺序**：**RS-232 → RS-485 → Modbus → S7 → 三菱**，其后为 CAN/OPC UA/BACnet 等批次（见 R7 与 9.8 路线图）。
- ~~Rust 工具链环境~~ → **已自查本机**：`cargo`/`rustc` 1.97.0（rustup 管理，`~/.cargo/bin`），`node` v24.18.0、`npm` 已安装；AssemblyScript 编译器 `asc` 作为项目 devDependency 本地安装即可，无需全局安装。
- ~~Gear 是什么 / Gear 市场是什么~~ → **已确认（并经本机产品文档核实）**：Gear 是 RightGate 网关自有的 Wasm 插件规范（`wasm32`），可用 AssemblyScript（`asc`）或 Rust 编写，网关侧运行时 WasmEdge；Gear 市场是你们的 Gear 市场 / WASM OTA Console（`/api/ota/manifests`）生态，与区块链 Gear Protocol 无关（此前误关联的 `gstd` 内容已全部从 SDD 移除）。

**仍需你确认的问题：**

1. **三菱 PLC 具体系列型号**：第一批的三菱主要是指 **Q / L / iQ-R / iQ-F（FX5U）系列走 MC（SLMP）协议**（3E/4E 帧，以太网或串口模块），还是也包含老款 **FX0N/FX1N/FX2N/FX3U 串口编程口协议**（RS-422/485 上的专用串口帧）？建议先支持 MC/SLMP 3E 二进制帧（覆盖面最广、规范清晰），FX 串口协议作为同批次的补充项。现场若方便请给一个目标 PLC 型号和通信接口（网口 / RS-485 模块）。
2. **Gear 源码版权与模板许可确认**：`rightgears` 已解压到仓库外 `~/Documents/开发/rightgears/`（zip 也已在仓库外，不会误进开源仓库）。AS 模板 `package.json` 已标 MIT，Rust 模板未写 `license` 字段。请确认：这些 Gear 模板与你们自有的宿主代码版权完全归你们公司所有，允许我们在模板文件头补 `MIT OR Apache-2.0` 宽松声明、并将宿主运行器代码并入 GPLv3 的 SerialAgent？另外 v1 legacy 多值 ABI 的精确字段若能提供 `d7linker` 的 `WASM_STANDARD.md` 最好（没有也不影响首版 ABI v2）。
3. **Gear 市场的生产基址与桌面端写权限**：`rightgears/README.md` 写的生产清单地址是 `http://210.22.163.107:9080/prod-api/rightgear/ota/manifests`（上传走 `POST /prod-api/rightgear/gears` + `/publish`），早期笔记写的是 `18081` 端口的 `/api/ota/manifests`，另外本机还有一个空的 `Documents/产品/GearStar` 目录。请问 SerialAgent 默认对接哪一个市场？第一版市场功能建议先做**只读“浏览 + sha256 下载安装 + 本地多版本回滚”**（无鉴权风险、不碰生产网关），上传发布和一键推送 OTA 到 RightGate 放到 M4/M5 确认鉴权后再做——你同意这个切法吗？
4. **DeepSeek Harness 插件定位**：确认 DSH 插件以“连接并驱动本机正在运行的 SerialAgent”为主（推荐，插件轻量），还是希望 DSH 插件能脱离桌面 GUI 直接无头连接网关？（如无异议按前者。）
5. **软件 Logo 与分支命名**：SerialAgent 是否已有想要的图标或配色方向，还是先沿用简洁占位图标完成 M0？另外当前分支名 `ui/console-cleanup` 已不再贴切，是否改为 `develop` 作为长期开发分支？
