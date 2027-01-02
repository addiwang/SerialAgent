# Tasks — Spec 0158 M3.5 RS-232 / RS-485 串口精细调试台

> 状态：已完成（`spec.md` `status: done`，验证记录见第 11 节）。

- [x] 1. Rust `rust/src/serial_frame.rs`：Sum8、XOR8、CRC16-CCITT-FALSE 与复用 CRC16-Modbus 组帧 C ABI `sa_serial_build_frame`（含帧头帧尾、含帧头校验开关、CRC 字节序），标准向量单测通过（7/7），0 外部 crate。
- [x] 2. `core/Acquisition/SerialFrameCodec`：Hex/`\x` 解析、UTF-8/ASCII/GBK/GB18030（系统 iconv 分段编码 + 转义独立处理）与显示解码、调 Rust 组帧生成实时预览与实际发送字节；20 项串口 C++ 单测全过。
- [x] 3. `DeviceProfile` 扩展：`serial-232`/`serial-485` 免点位校验、`flowControl`、`rawConfig`（默认值合并）、`quickPresets`、`autoReplyRules` 序列化往返，新增 2 个内置串口透传模板（原模板索引不变）。
- [x] 4. `core/Acquisition/SerialRawSession`（固定 worker `std::thread` 独占 `QSerialPort`）：命令队列、静默切帧与 >64KB 强切、485 精确前缀回显滤除（失配立即停本轮匹配防误吞回复）、发送前总线静默保护、RTS 方向建立/释放延时、定时/批量调度队列、首条命中延时自动应答（可补 CRC16）与命中计数、流控与 RTS/DTR 设置及 CTS/DSR/DCD/RI 状态轮询、统计回调。5 个独立 PTY 场景全部实测通过（含 40ms 静默实测 40.8ms、70007 字节 bin 逐字节一致）。
- [x] 5. `WizardController` 透传桥接与 AI 门：与 Modbus/Gear 互斥、30ms 合批推 Console、统计与状态属性、原始 `.bin` 与日志导出、`recentSerialHexForAi` 与 `buildFramePreview`、快捷库/规则 CRUD 与 JSON 导入导出；`AgentController` 新增 1 个只读与 4 个需确认串口工具 Schema 与确认卡中文文案；`isMutatingWizardTool` 强制门测试通过。
- [x] 6. R0 界面骨架：`AcquisitionWorkbench.qml` 去左 TabBar 改 44px 图标轨道（参/AI/档 + 高亮条 + Tooltip）+ SplitView 可拖宽左面板（默认参数表单展开、点当前项收起、自动收起勾选默认开启并经真实 `startAcquisition` 信号验证、档案加载/AI 切表单联动）；`Toolbar.qml` + `MainWindow.qml` T1 48px 紧凑条（当前档案下拉、打开▾、保存档案、另存▾、专家工具▾、帮助▾、只读状态胶囊；工作台隐藏旧右上连接，进入 Dashboard 恢复原缎带与 80px 高度）。真实应用窗口截图人工复核通过。
- [x] 7. QML 串口 232/485 表单六组紧凑面板（链路参数+流控+RTS/DTR+状态灯、组帧预览+发送/定时/批量、快捷指令库、自动应答、485 专属组、串口试听）与「原始报文」透传统计/底部常驻快捷发送栏/导出 bin/导出日志/喂给 AI 分析按钮；`AIChatTab.prefillPrompt` 预填输入。离屏渲染 0 绑定警告，人工看图修掉占位反斜杠转义与 TabBar 宽度重叠两处细节。
- [x] 8. 测试与验收：`sa_serial_tests`（20/20）+ `test_serial_pty.py`（5 场景全过）；全套回归通过（Rust workspace 12 项、M2 22、M3 29/30、Modbus/Gear PTY、许可证门禁）；发现并修复**钥匙串卡死阻塞 UI 启动**重大隐患（非交互查询 + 内存缓存 + 后台异步加载 + `AfterFirstUnlock`），测试临时文件与设置已清理。未收到用户提交 M3.5 指令前保持未提交状态。
