# Tasks — Spec 0157 M3 Modbus 工业强化与 Gear WasmEdge 桌面运行时

> 状态：已完成（`spec.md` `status: done`，验证记录与偏差说明见第 10 节）。

- [x] 1. Rust `rust/gear/`（`sa-gear`，纯 `std` 零外部 crate FFI 到 WasmEdge 0.14.1 C API）：导入白名单、48 页内存上限、单调 `epoch_millis`、cost limit 熔断并自动重建、ABI v2 描述符读取与 `process` 0/1 参自适应、v1 多值识别中文报错；Rust 单测 5/5 通过（含自研 Rust/AS 夹具 C ABI 直测），0 编译警告。
- [x] 2. CMake WasmEdge 0.14.1 准备（`cmake/WasmEdgeRuntime.cmake` 官方 URL + 双架构固定 sha256 + `WASMEDGE_ROOT` 离线缓存，不提交 dylib 入 git），`sa-gear` 编译链接与 `install_name` 统一 `@rpath`（`cmake/FixRustDylibs.cmake` 改 ID 并 ad-hoc 重签），Apache-2.0 许可证拷入 bundle Resources。
- [x] 3. Modbus 分组批读（`core/Acquisition/ModbusPoller`：同功能码合并、`groupGap` 跨洞上限、125 寄存器/2000 位上限）+ 批失败自动回退逐点 + 原索引对齐 + RTU/485 帧间延迟 `interFrameDelayMs`；`DeviceProfile` 新字段与 `validate()` 支持 `gear`。
- [x] 4. 点位表 CSV/JSON 导入与 CSV 导出（中英文表头、`;`/`,`/Tab 分隔自适应、BOM 与引号转义、全量校验失败不改原列表）+ QML「导入点位表…」「导出 CSV…」对话框按钮。
- [x] 5. `core/Gear/`：`GearFfi.h`、`GearLibrary`（沙箱试加载校验、sha256、`<id>/<versionCode>.wasm` 多版本缓存与版本台账冲突拒绝）、`GearSession`（固定单线程契约运行时强制、串口/TCP 通道或离线/纯定时模式、`out` 回写、`poll_output` JSON/非 JSON 区分、扁平/嵌套/数组三种 JSON 点位归一）。
- [x] 6. `WizardController` Gear 分支（周期采集、硬件试采、离线 `replayGearHex`、Gear 库/元数据/版本列表属性、`selectGearAtIndex`/`selectGearVersionAt` 下拉接口），`ProfilesTab` 本地 Gear 多版本管理，数值表上方 Gear 协议对照卡片；自写 MIT OR Apache-2.0 Rust 与 AS 夹具源码及小 `.wasm` 入 `tests/fixtures/gears/`（不含客户隐私）。
- [x] 7. 测试与验证：M2 22/22 回归无损、M3 `sa_m3_tests` 29/29（含外部 `10015.wasm` 30/30，960 点含 `X314=1`）、两个 PTY 串口测试（Modbus RTU 合批 + Gear 串口回写 ACK）通过、`cargo test --offline --workspace` 全过 0 警告、`license-boundary-check.py` 通过；离屏 QML 渲染测试 0 绑定警告并修复 3 处实测 UI 缺陷；真实 `SerialAgent.app` 启动窗口截图确认；测试临时产物与临时档案/CSV 已清理（交互式 AX 点击受 macOS 27.3 锁屏后全局 AX 异常限制，已在 spec 如实说明并用四层替代证据覆盖）。
