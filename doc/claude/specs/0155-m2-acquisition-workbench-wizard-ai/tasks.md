# Tasks — Spec 0155 M2 方案 C 采集工作台、两层资产与 DeepSeek 接入壳

> 状态：已完成（`spec.md` 验证记录与偏差说明见第 10 节）。

- [x] 0. Premise Spike：实测 `tuna` git 索引 SSL 失败、`rsproxy` `.crate` 包超时；改零第三方 crate 纯 `std` Rust `cdylib`（避开 Corrosion FetchContent 与 macOS compact unwind personality 溢出），验证 CMake 链入 `libsa_protocols.dylib` 运行成功；Cargo.lock 无外部包，许可证纯净。
- [x] 1. Rust crate `rust/`（`sa-protocols`，零依赖）Modbus 只读 C ABI（0x01/0x02/0x03/0x04、CRC16、RTU/TCP MBAP 组帧、异常码校验），`ModbusFfi.h` 静态断言 ABI 尺寸；`cargo test --offline` 5/5 通过。
- [x] 2. `core/Acquisition/`：`DeviceProfile`/`PointDef` JSON 序列化与校验、`DeviceProfileStore`（含内置温湿度 RTU/TCP 模板）、数值表 `pointRows` + 曲线环形缓冲（300 点）、`ModbusSession`（worker 线程调 Rust C ABI，经 C 回调走 `QSerialPort`/`QTcpSocket`，原始帧镜像 Console）。
- [x] 3. `WizardController` 五阶段状态机、串口枚举与参数绑定、试采互斥与取消；`ModuleManager` + `ContextRegistry` 白名单注册 `Cpp_Acquisition`。
- [x] 4. 方案 C QML：`AcquisitionWorkbench.qml`（左三页签/右控制条 + 数值表/实时曲线/原始报文 `Console`）、`AIChatTab.qml`、`WizardFormTab.qml`（Flickable 滚动 + 点位编辑卡片）、`ProfilesTab.qml`、`CurveCanvas.qml`；`MainWindow.qml` 接入并移除首帧自动跳 Dashboard；加「← 返回采集工作台」悬浮按钮；`QML_SOURCES` 更新。
- [x] 5. 兼容导出：`DeviceProfile::toCompatibleProjectJson` 映射 `ProjectModel` 分组与数据集，`DataModel::read` 验证通过，导出落盘有效；旧项目打开入口与 `大屏看板` 保留。
- [x] 6. `core/Agent/`：`KeyStore`（macOS Keychain `SecItem*`，测试环境变量隔离）、`SseParser`、`LlmClient`（SSE 流式 + `tool_calls` 增量拼接，修复 abort 重入崩溃）、工具确认门 + 审计日志 + 最多 6 轮循环 `AgentController`；`Cpp_Agent` 白名单注册。
- [x] 7. `AIChatTab.qml`：消息流、工具状态与确认卡（允许/拒绝）、Key 设置栏（baseUrl/model/保存/清除）、无 Key 引导与「切到参数表单向导」；本地 mock HTTP SSE 分片服务器测试允许/拒绝/只读路径全过。
- [x] 8. 端到端验证：Python `pty` Modbus RTU（试采 + 周期采集 + CSV 落盘）与本地 Modbus TCP（C++ + GUI 双重）模拟器全过；C++ 22/22、Rust 5/5、`license-boundary-check.py` 通过；实机 GUI 自动化 9 项断言通过并人工复核截图（含修复曲线被背景子项遮挡、点位卡片 `cfg` 作用域 ReferenceError 两处实测缺陷）；测试临时档案与 CSV 已清理。
