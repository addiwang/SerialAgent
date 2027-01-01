# Tasks — Spec 0152 M0 品牌更名与许可证纯净基线

- [x] 1. CMake：移除 `option(BUILD_COMMERCIAL)`、商业许可在线校验块、`BUILD_GPL3` 联动块；加入 `-DBUILD_COMMERCIAL=ON` 硬报错与 `unset`；`PROJECT_DISPNAME`/`PROJECT_EXECUTABLE`/`PROJECT_CONTACT`/`PROJECT_APPCAST` 改为 SerialAgent。
- [x] 2. plist 与 `AppInfo.h`：`info-gpl3.plist` 与 `APP_EXECUTABLE` 同步 SerialAgent 命名、bundle id 和图标名。
- [x] 3. 原创图标：生成 `serialagent.svg`、`serialagent.png`、`SerialAgent.icns`；更新 `rcc.qrc`（加新图标与 GPL 全文 alias、去 pro/trial welcome）；`main.cpp`、`About.qml`、`Welcome.qml` 切换图标。
- [x] 4. 欢迎文本：`WelcomeText.cpp` 换 SerialAgent ASCII 字标并固定读 gpl3 文本；21 个 `gpl3/Welcome_*.txt` 去 Pro 推广保留版权/GPL 说明；删除 `messages/pro` 与 `messages/trial` 目录。
- [x] 5. About 与标题：`About.qml` 名称/图标/离线 GPL 全文查看弹窗（保留版权与无担保声明）；`MainWindow.qml` 标题含 SerialAgent；修改过的 GPL 文件头补修改日期说明；更新 `LICENSE.md`。
- [x] 6. 编写 `scripts/license-boundary-check.py`（解析 SPDX 头 + `REUSE.toml`，核对编译源与品牌约束）并自测正负例。
- [x] 7. 干净配置与 Release 编译、验证 `BUILD_COMMERCIAL=ON` 拦截、跑门禁脚本、启动 `SerialAgent.app` 验证运行。
