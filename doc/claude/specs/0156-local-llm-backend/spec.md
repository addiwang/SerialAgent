---
spec: 0156-local-llm-backend
title: 本地大模型推理后端插件（云端 Key / 本地 8B 双模式）
status: draft
created: 2027-01-01
author: addiwang / Kimi
---

# Spec 0156 — 本地大模型推理后端插件（草稿，待排期确认后批准开工）

> 来源：维护者 2027-01-01 询问“是否引入 8B 大模型插件（配置时可以选 Key，也可以远程下载模型运行），一般 32G 内存的电脑就可以跑？”，讨论后回复“好的”同意纳入后续独立里程碑。
> **当前状态为 `draft`（设计提案）**，排在 M3 或 M4 之后按维护者优先级开工；本文件不授权直接改代码。

## 1. Problem / Motivation

- 目标场景（PLC 车间、Modbus RTU/TCP、S7、三菱现场）经常处于**工厂内网物理隔离外网**或无 DeepSeek 额度的环境；纯云端 AI 在内网下不可用，而“无 AI 参数表单”虽已完整可用，但自然语言快速预填参数、解释报文仍依赖云端模型。
- 32GB 内存的电脑运行 8B Q4_K_M GGUF 模型非常宽裕（权重约 4.9–5.5GB，含 KV cache 与运行时总占用约 **7–10GB**）；Apple Silicon 走 Metal 约 20–50 tokens/s，x86 纯 CPU 约 8–20 tokens/s，独显 CUDA offload 可达 60–120+ tokens/s。16GB 内存亦可跑 8B Q4（较紧），32GB 还能跑 14B Q4。
- 本地 8B 的中文复杂组态与多步 `tool_calls` 稳定性低于 DeepSeek 云端模型，因此必须沿用现有「工具确认门 + 无 AI 参数表单兜底」双保险。

## 2. Goals

- AI 设置支持两种模式并一键切换：
  - **云端 API**：DeepSeek 或其它 OpenAI 兼容端点 + API Key（M2 已有）。
  - **本地模型**：外接本地推理服务（Ollama 或 llama.cpp `llama-server`），OpenAI 兼容 `/chat/completions`，无需 API Key。
- 支持在应用内探测本地模型、查看/下载模型（带进度、断点/取消、sha256 校验与磁盘空间检查）。
- 可选托管本地推理服务：支持启动/连接 Ollama；也支持将 `llama-server` 作为**独立子进程**由应用拉起、健康检查、分配本地端口并在退出/停止时干净回收。
- 复用现有 `LlmClient`、`AgentController`、工具确认门与审计日志；不削弱「参数表单无 AI 完整可用」底线。

## 3. Non-Goals（边界）

- **不把推理引擎（llama.cpp/ggml）静态或动态链接进 SerialAgent 主进程**（避免 Metal/CUDA 编译链复杂化、打包体积膨胀、推理异常拖垮采集 UI）。llama.cpp 为 MIT 许可，以独立子进程方式调用。
- **不把模型权重打包进仓库或安装包**。模型由用户通过应用内下载入口从官方模型源自行下载，下载页展示对应模型许可证链接与说明。
- **不通过 Wasm Gear 沙箱或 WasmEdge WASI-NN 插件运行 LLM 推理**（维护者 2027-01-01 确认由 Serial Agent 直接 HTTP 调用大模型更优）：① macOS 原生 `llama-server`/Ollama 直接用 Metal GPU 加速，WASI-NN ggml 插件跨 Wasm 内存拷贝且官方预编译以 CPU 为主；② WASM32 线性内存 4GB 寻址天花板与模型张量交换不适合桌面 8B+ 推理；③ 0.20 alpha 插件 `API_VERSION` 刚升到 7、部分插件强依赖宿主 OpenSSL 3.5，会引入不必要的插件 ABI 与第三方动态库耦合；④ LLM 推理走外部 HTTP 进程可与网关锁定的 WasmEdge 0.14.1 Gear 沙箱完全解耦，网关后续升级不影响本地 AI。
- 本地模型功能本身永久免费开源；模型权重本身的许可遵循各模型发布方条款，应用只做获取通道。

## 4. Hardware & Model Baseline

- 推荐配置基线：**32GB RAM**。8B Q4_K_M 权重约 5GB，KV cache 建议默认上下文限制在 **8192**（约 1GB 级 KV），总占用控制在 8GB 以内，给多设备采集与仪表盘留足内存。
- 推荐默认模型：**Qwen3-8B（GGUF Q4_K_M）** 或 **Qwen2.5-7B-Instruct（GGUF Q4_K_M）**（中文好、function calling 支持相对成熟；具体型号发布时核对其 Apache-2.0 或其它许可文本）。不推荐 DeepSeek-R1-Distill-7B 作为向导 function calling 主力（推理链风格输出与结构化工具调用兼容性较差）。
- 提供参数：`n_ctx`（默认 8192，可选 16384/32768，内存估算提示）、`n_gpu_layers`（默认自动/Metal 全 offload，可改纯 CPU）。

## 5. Requirements

1. **R1 后端配置面板（QML，扩展 AI 设置区）**：
   - 后端下拉：`云端 API（OpenAI 兼容）` / `Ollama（本地）` / `llama.cpp 本地服务` / `自定义本地 OpenAI 端点`。
   - 选择本地预设时自动填 baseUrl（Ollama：`http://127.0.0.1:11434/v1`；llama-server：`http://127.0.0.1:8080/v1`），Key 输入框变为可选（留空不发送 `Authorization` 头）。
   - 「测试连接」按钮：GET `{baseUrl}/models` 拉取模型列表并填充 model 下拉框，显示服务可达与延迟状态；失败时给出明确指引（如提示启动 Ollama 或一键拉起内置/本机 `llama-server`）。
2. **R2 远程下载模型**：
   - 路径 A（对接 Ollama）：检测 `127.0.0.1:11434` 是否在线，在线时列出内置推荐模型清单（如 `qwen3:8b`）+ 自定义模型名输入，调 `POST /api/pull`（`stream: true`）流式读取进度并渲染进度条与已下载字节/总字节。
   - 路径 B（GGUF 直接下载）：支持从 HuggingFace / ModelScope 下载 `.gguf` 到 `AppLocalDataLocation/models/`，显示进度、支持取消、**sha256 校验**（与官方页给出的 hash 核对或首次下载后记录 manifest 摘要）与下载前剩余磁盘空间检查（要求 ≥ 模型大小 × 1.2）。
   - 下载过程只写 `.part` 临时文件，完成后原子重命名，失败不留下半截 `.gguf` 被误加载。
3. **R3 可选 `llama-server` 子进程托管**：
   - 若用户选择 llama.cpp 且希望免手动操作：可单独下载官方 `llama.cpp` 发布版可执行文件（或随桌面安装包可选附带，体积约几十 MB 级，二选一在开工前由维护者拍板，见第 8 节），存于 `AppLocalDataLocation/llm-runtime/` 并校验来源摘要。
   - 应用用 `QProcess` 启动 `llama-server -m <model.gguf> --port <空闲本地端口> --host 127.0.0.1 -c 8192 [-ngl N]`，监听健康检查直至就绪后把 `LlmClient` baseUrl 指到该端口。
   - 只绑定 `127.0.0.1`（不对局域网开放）；应用退出或切换回云端时必须终止该子进程并回收；崩溃只影响本地 AI 页提示，不影响采集工作台。
4. **R4 向导兼容与 8B 能力兜底**：
   - `AgentController` 针对本地小模型 system prompt 做精简（减少 token 占用、给出 2–3 个参数填写示例）。
   - 若本地服务返回 4xx 不支持 `tools`、或模型未产生工具调用而是纯文本给参数建议：AI 页正常显示文本建议，并提供「打开参数表单核对并应用」入口，**不得**把模型文本里的数值静默写进设备参数。
   - 所有改变状态的工具继续走 M2 确认卡（允许/拒绝 + 审计），本地 8B 绝不绕过确认直连设备。

## 6. Acceptance Criteria（开工后执行）

- [ ] **AC1（双模式切换）**：不重启应用即可在「云端 API」与「本地模型」间切换；切到本地且 baseUrl 指向本地 mock OpenAI 服务时，对话流式输出正常、Key 留空不报鉴权错误，切回云端后原 Key 从钥匙串正常读取。
- [ ] **AC2（本地 mock + 确认门）**：本地 mock OpenAI 服务返回 8B 风格（含误填参数或不规范 tool_calls）响应时，`LlmClient` 稳健处理，未点「允许」前 `WizardController` 状态零变化，拒绝后审计记录完整；返回纯文本建议时提供「去参数表单核对」入口且不静默改参。
- [ ] **AC3（真实本地推理冒烟）**：在测试机运行 Ollama 或 `llama-server`（Qwen 7B/8B Q4_K_M）实测完成：只读工具查询向导状态 → 请求修改站号/TCP 端口并弹确认卡 → 点允许后生效 → 点拒绝后不生效；单轮响应延迟与内存占用记录在 spec 验证节。
- [ ] **AC4（下载与校验）**：对本地 HTTP 文件服务下载测试 GGUF 文件，进度回调准确、取消后不残留正式文件、sha256 不符时拒绝启用；`Ollama /api/pull` 流程用本地模拟 NDJSON 流验证进度渲染。
- [ ] **AC5（合规）**：仓库与构建产物不含模型权重文件；`license-boundary-check.py` 通过；若附带或下载 llama.cpp 二进制，MIT 许可证文本随附且版本与 sha256 记录在 `THIRD_PARTY_NOTICES` 或等价文档中。

## 7. Tradeoffs

| 决策点 | 选项 | 建议 |
|--------|------|------|
| 推理引擎集成方式 | A. 主进程内嵌 llama.cpp 库；B. 外接 Ollama / `llama-server` OpenAI HTTP 服务 | **选 B**：复用现有 `LlmClient` 与 SSE 解析，隔离崩溃与 GPU 依赖，改代码量最小 |
| llama.cpp 分发方式 | A. 默认对接用户自装 Ollama；B. 应用内自动下载 `llama-server` 子进程 | **两者兼容**：优先探测本机 Ollama（零子进程维护），也提供 llama-server 子进程托管选项；是否预置下载清单在 M3 排期后拍板 |
| 模型下载源 | HuggingFace / ModelScope | 默认源做成可配置下拉（ModelScope 国内直连更稳，HuggingFace 走用户代理）；权重一律不打包 |

## 8. Open Questions（开工前需维护者确认）

1. 本机已有 Ollama 时优先直接复用；对没有 Ollama 的用户，是否由我们提供**一键下载 `llama-server` 二进制**并在应用内托管？还是只做“下载模型 + 引导启动”？
2. 国内用户默认模型下载源优先 **ModelScope** 还是 **HuggingFace（走代理）**？建议两者都放、ModelScope 排第一。
