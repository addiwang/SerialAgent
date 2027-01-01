---
spec: 0152-m0-brand-license-baseline
title: M0 品牌更名 SerialAgent 与许可证纯净基线
status: done
created: 2027-01-01
author: addiwang / Kimi
---

# Spec 0152 — M0 品牌更名与许可证纯净基线

> 上游总纲：`doc/claude/specs/0151-serialagent-blueprint/spec.md`（已获维护者批准，M0 范围于 2027-01-01 经维护者确认开工）。

## Problem / Motivation

当前构建产物名为 `Serial-Studio-GPL3`、窗口/关于页显示 Serial Studio 名称并直接使用 Serial Studio 商标 Logo，CMake 仍保留 `BUILD_COMMERCIAL` 商业构建开关与商业许可在线校验分支。作为完全开源、永不收费的独立产品 SerialAgent，必须先建立品牌纯净与许可证纯净基线，再在其上改 UI 与协议插件。

## Goals

- 产物与应用身份全部为 SerialAgent，不使用 Serial Studio 名称或商标 Logo（符合 `TRADEMARKS.md`）。
- CMake 移除 `BUILD_COMMERCIAL` 选项；显式传入 `-DBUILD_COMMERCIAL=ON` 时直接报错终止；默认构建只编译 GPL 授权源文件。
- 附带自动化许可证门禁脚本，可离线检查“实际参与编译的每个 C/C++ 源文件的有效许可证均授予 GPL 分支”，并核对品牌与许可配置。
- 符合 GPLv3 §4/§5 的版权与修改声明保留、Appropriate Legal Notice 离线可查看。

## Non-Goals

- 本轮不改主界面 Console/About 布局（横幅移入 About 新 Tab 放到 M1），仅将 Console 的商标 ASCII 字标改为 SerialAgent 并去掉 GPL 欢迎文本中的 Pro 推广内容。
- 不物理删除全部 429 个专有源文件（本轮通过移除 CMake 商业分支保证 100% 不编译、不打包；物理清理在后续独立 spec 做，避免破坏未排查的引用）。
- 不改底层协议/热路径逻辑，不做改名后的大规模重命名重构。

## Requirements

1. **R1 品牌与可执行身份**：CMake `PROJECT_DISPNAME` 为 `SerialAgent`；macOS/Linux/Windows 可执行文件与 bundle 名分别为 `SerialAgent` / `serialagent`（macOS bundle 为 `SerialAgent.app`）；`info-gpl3.plist` 的 `CFBundleExecutable`、`CFBundleName`、`CFBundleDisplayName`（如有）、`CFBundleIdentifier`、`CFBundleIconFile` 与权限说明同步更新；`AppInfo.h` 的 `APP_EXECUTABLE` 更新。
2. **R2 自有图标与 ASCII 字标**：新增原创 SerialAgent SVG/PNG 图标（新文件，不覆盖原有 Logo 文件）与 `SerialAgent.icns`，接入 `main.cpp` 应用图标、About、Welcome 对话框与 macOS bundle；`welcomeLogo()` 改为 SerialAgent ASCII 艺术字；`MainWindow` 标题显示带 `SerialAgent` 后缀。
3. **R3 彻底禁用商业构建路径**：删除根 `CMakeLists.txt` 的 `option(BUILD_COMMERCIAL ...)` 与商业许可在线验证逻辑；若外部传入 `BUILD_COMMERCIAL=ON` 则 `FATAL_ERROR`；清理 `BUILD_GPL3` 强制改回 `BUILD_COMMERCIAL` 的旧分支；移除商业欢迎文本资源（`messages/pro`、`messages/trial`）及 `rcc.qrc` 引用，`WelcomeText.cpp` 固定走 GPL 欢迎文本路径并去掉商业许可状态行逻辑。
4. **R4 GPL 许可合规细节**：`About.qml` 的 `appName` 为 SerialAgent，保留原作者版权与 GPL 无担保免责声明，“License Agreement”按钮支持离线查看随包资源中的 `GPL-3.0-or-later.txt` 全文；更新 `LICENSE.md` 为 SerialAgent GPLv3 说明（注明基于 Serial Studio GPLv3 源码及原作者版权）；保留修改过的 GPL 文件原版权与 SPDX 头，并在头部标注 SerialAgent 修改日期说明。所有 `gpl3/Welcome_*.txt` 保留原版权行与 GPL 说明、去掉 Pro 推广段落并指向 SerialAgent 仓库。
5. **R5 自动许可证门禁脚本**：新增 `scripts/license-boundary-check.py`（兼容 Python 3.9，不依赖第三方包）：
   - 读取 `compile_commands.json`（配置时开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON`）获取实际参与编译的 C/C++ 源文件；
   - 按规则解析每个文件的有效 SPDX：文件头 `SPDX-License-Identifier` 优先，无头文件查 `REUSE.toml`（正确处理 `precedence = "override"` 与路径匹配优先级，遵守仓库 `REUSE.toml` 第 81 行 closest 优先约定）；
   - 若任何编译源文件的有效许可证不授予 GPL（例如单独为 `LicenseRef-SerialStudio-Commercial`）则非零退出并列出文件；
   - 同时断言根 CMake 无 `option(BUILD_COMMERCIAL`、生成产物 bundle/可执行名为 SerialAgent、`info-gpl3.plist` 的 `CFBundleExecutable` 正确。

## Acceptance Criteria

- [x] **AC1**：干净重新 `cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/homebrew -DCMAKE_EXPORT_COMPILE_COMMANDS=ON` 成功，`CMakeCache.txt` 中不存在 `BUILD_COMMERCIAL:BOOL` 选项，配置输出无商业许可校验步骤。
- [x] **AC2**：额外测试 `cmake -B /tmp/ss-test-commercial -DBUILD_COMMERCIAL=ON ...` 在 configure 阶段立即以 FATAL_ERROR 失败（测完删除临时目录）。
- [x] **AC3**：`cmake --build build --config Release -j...` 编译 100% 通过，生成 `build/app/SerialAgent.app`，bundle 内可执行文件为 `Contents/MacOS/SerialAgent`，`Info.plist` 的 `CFBundleName` 为 SerialAgent，图标为 `SerialAgent.icns`。
- [x] **AC4**：`python3 scripts/license-boundary-check.py --build-dir build` 返回 0；自测脚本对故意构造的“仅商业许可源文件列表”负例能返回非零。
- [x] **AC5**：启动 `SerialAgent.app`，进程运行正常，窗口标题含 `SerialAgent`；About 对话框名称与图标为 SerialAgent、版权与无担保声明保留、离线许可证全文可打开查看；Console 不再出现 Serial Studio ASCII 字标或 Pro 推广文案。

## Constraints & Invariants

- 不覆盖或删除 `app/rcc/logo/` 原有文件（新增独立 `serialagent.*` 资源文件，切换引用），不动用户本地 `~/Library/Preferences` 中 Serial Studio Pro 的设置（`APP_EXECUTABLE` 改为 `SerialAgent` 后配置路径自然隔离）。
- 保留 GPL 文件头部原始版权与 `SPDX-License-Identifier`；`PROJECT_VENDOR` 保留 `"Alex Spataru"` 以延续 About 版权归属。
- 热路径零改动；不触碰 `FrameBuilder` / `CircularBuffer` / `Dashboard` 代码。

## Premise Check

- **Question**：当前默认 GPL 构建是否已经排除了全部专有源文件、可否在不改商业 `#ifdef` 的前提下通过 CMake 强制禁用商业模块？
- **Measured**：上一轮已实测默认配置编译成功并生成 GPL bundle，构建日志显示 `Icon art: free tree`；`app/CMakeLists.txt` 中商业源文件（`qml/AI/`、`src/Licensing/`、Modbus/CAN/OPC UA 等）均位于 `if(BUILD_COMMERCIAL...)` 条件块内（未编译时宏 `BUILD_COMMERCIAL` 未定义）。
- **Verdict**：可行。CMake 移除 `BUILD_COMMERCIAL` 定义并拦截外部开启后，剩余 C++ 文件中的 `#ifdef BUILD_COMMERCIAL` 分支永不编译（且这些宿主文件本身是 GPL 双许可文件，代码 GPL 可用），再通过 `compile_commands.json` 实测验证零专有文件进入编译。

## Design

### Approach

保留现有目标内部变量名（如 `${PROJECT_EXECUTABLE}` 变量引用），只改 `PROJECT_EXECUTABLE` 的值与 plist 元数据，最小化对 `app/CMakeLists.txt` 上千行内部引用的破坏。图标用纯 Python（标准库 zlib/struct 生成抗锯齿位图 PNG）绘制原创几何图案（圆角深色底 + 串口波形脉冲 + `SA` 意象色块），再生成 SVG 与 macOS `iconutil` 的 `.icns`。许可证脚本按文件头 + `REUSE.toml` 解析。

### Hotpath & threading impact

- **Touches the hotpath?** No（仅 CMake、图标资源、品牌字符串、Welcome 文本与 About QML）。
- **New cross-thread signal/slot?** No。
- **Timestamp ownership** 无变化。

### Affected files（估计）

| 文件 | Change | ± lines |
|------|--------|---------|
| `CMakeLists.txt` | 移除 BUILD_COMMERCIAL option 与校验，品牌变量改 SerialAgent | -90/+35 |
| `app/CMakeLists.txt` | ICON_MACOSX 改新 icns，清理 if(BUILD_COMMERCIAL) 中 plist 分支等少量引用（或直接保留未触发分支） | -6/+3 |
| `app/deploy/macOS/info-gpl3.plist` | SerialAgent 名称、bundle id、图标与权限文案 | -12/+12 |
| `core/Core/AppInfo.h` | APP_EXECUTABLE 改 SerialAgent | -2/+2 |
| `app/src/main.cpp` | QIcon 资源改 serialagent.svg | -1/+1 |
| `core/Ui/Console/WelcomeText.cpp` | ASCII 字标改 SerialAgent，去 BUILD_COMMERCIAL 文本分支 | -40/+15 |
| `app/rcc/messages/gpl3/Welcome_*.txt`（21 个） | 去 Pro 推广段，指向 SerialAgent 源码 | 重写尾部 |
| `app/rcc/rcc.qrc` | 加 serialagent 图标与 GPL 全文 alias，去 pro/trial welcome 引用 | -42/+4 |
| `app/qml/Dialogs/About.qml` | appName、图标、离线查看 GPL 全文弹窗 | +45/-6 |
| `app/qml/Dialogs/Welcome.qml` | 图标改 serialagent.svg | -1/+1 |
| `app/qml/MainWindow/MainWindow.qml` | 标题后缀与默认标题改 SerialAgent | -3/+6 |
| `app/CMakeLists.txt` / 其他 CMake | 保持 `if(BUILD_COMMERCIAL)` 不执行或清理多余分支（验证不报错） | 小 |
| `LICENSE.md` | 更新为 SerialAgent GPLv3 说明 | 重写约 30 行 |
| `scripts/license-boundary-check.py` | 新建门禁脚本（含 REUSE.toml 最小解析） | +220 |
| `app/rcc/logo/serialagent.svg`、`serialagent.png`、`app/deploy/macOS/SerialAgent.icns` | 新增原创图标 | 二进制/新文件 |

### Tradeoffs

| Decision | Options | Chosen + why |
|----------|---------|--------------|
| 是否本轮物理删除 429 个专有源文件 | A. 全部删掉；B. CMake 彻底排除 + 编译清单扫描验证 | **选 B**。本轮零编译零打包已满足 GPL 纯净且可自动证明，避免未排查的 qrc/脚本引用导致构建崩坏；物理删除随后独立进行 |
| 修改过的 CMake `if(BUILD_COMMERCIAL)` 残留块 | A. 脚本批量重写 14 个 CMake 文件；B. 移除 `option` 并 `unset(BUILD_COMMERCIAL CACHE)` 使其恒为假 | **选 B + 清理关键块**。CMake 对未定义变量 `if()` 恒假，语法风险为零，行为由编译命令实测保证 |

### Risks

- `info-gpl3.plist` 中 `CFBundleExecutable` 若与 target 输出名不一致会导致启动失败 → 两者统一改为 `SerialAgent` 并在编译后直接运行二进制验证。
- `REUSE.toml` 解析简化版若不准确会误报 → 仅用于无文件头 SPDX 的资源/文本文件；C/C++ 编译单元基本都有文件头 SPDX，负例测试覆盖验证。
- `Python 3.9` 无 `tomllib` → 脚本内写针对本仓库 `REUSE.toml` 结构（`[[annotations]]`、`path = [...]` 多行数组、`precedence`、`SPDX-License-Identifier`）的轻量解析器，无需第三方依赖。


## Implementation & Verification Notes (2027-01-01)

1. **上游商业源文件漏进 GPL 编译列表的发现与处理（已按 R15 向维护者报告）**：
   - 门禁脚本首轮扫描 `compile_commands.json` 发现上游默认 `BUILD_GPL3=ON` 编译列表里混入了 5 个 SPDX 仅为 `LicenseRef-SerialStudio-Commercial` 的 `.cpp`：
     - `core/Core/Crypto/CredentialVault.cpp`、`core/Ui/ProjectEditor/Editors/PublisherScriptEditor.cpp`：整个函数体包在 `#ifdef BUILD_COMMERCIAL` 内（GPL 构建为空编译单元）→ 直接从基础 CMake 源列表移除。
     - `core/Ui/ProjectEditor/EditorForms/OutputJoystickRows.cpp`、`OutputStateRows.cpp`、`OutputValueRows.cpp`：被 GPL 文件 `EditorForms.cpp`、`EditorMultiSelect.cpp`、`EditorCommit.cpp` 直接链接 → 不编译、不包含其商业头文件，新写 GPLv3 干净替代 `SaOutputRows.h/.cpp`（覆盖全部 14 个导出函数与 `OutputReplyRole`），4 个 GPL 调用方改包含 `SaOutputRows.h`（其中 `Joysticks.cpp` 本身是商业文件未参与编译，未做任何改动）。
2. **Qt 6.11 (Homebrew) QML 导入修复**：打包后首次运行报 `DialogLoader.qml:24: Loader is not a type`（Qt 内置 `qrc:/qt-project.org/imports` 的 `qmldir` 优先于磁盘 QML 目录，qrc 内找不到插件文件导致 `QtQuick` 缓存为无插件空壳）。在 `app/src/Misc/ModuleManager.cpp` 构造 `m_engine` 时将 `QLibraryInfo::path(QLibraryInfo::QmlImportsPath)` 置顶并移除 `qrc:/qt-project.org/imports` 后，窗口正常加载。
3. **离线 GPL 全文读取**：QML `XMLHttpRequest` 默认拒绝 GET 本地 `qrc` 文件，且 `ContextRegistry` 有名称白名单。改为在 `ModuleManager` 用 `QFile` 从 `:/legal/GPL-3.0-or-later.txt` 读取字符串，经 `ContextRegistry` 白名单 `Cpp_GplLicenseText` 注册给 QML 直接绑定。
4. **实测验证结果**：
   - `cmake -B build` 干净配置通过，`CMakeCache.txt` 无 `BUILD_COMMERCIAL:BOOL`；`cmake -B ... -DBUILD_COMMERCIAL=ON` 在 configure 阶段立即 FATAL_ERROR（exit 1）。
   - Release 编译 100% 通过，生成 `build/app/SerialAgent.app`（`Contents/MacOS/SerialAgent`、`Contents/Resources/SerialAgent.icns`、plist 名称与图标均为 SerialAgent）。
   - `scripts/license-boundary-check.py --self-test` 通过；`--build-dir build` 通过（985 个唯一 C/C++ 单元：706 个一方编译源全部授予 GPL 权利，40 个第三方 `_deps` 无商业许可，239 个生成文件跳过）。
   - 实机运行 `open build/app/SerialAgent.app` 进程稳定存活，截图确认：窗口标题 `Quick Plot Mode - SerialAgent`、菜单栏应用名 `SerialAgent`、Dock 新波形图标、Console 显示 `SERIAL AGENT` 字标与版权/GPL 说明（无 Pro 推广）、About 显示新图标与 SerialAgent 名称并保留版权/无担保声明、License Agreement 弹出窗口显示离线 GPLv3 全文。测试弹窗已全部关闭，测试过程误打开的系统“关于本机”窗口已关闭。

- **维护者后续微调（2027-01-01）**：About 页产品名显示为 `Serial Agent`（带空格），版本号统一改为 `0.0.1`（CMake `PROJECT_VERSION` 与 `info-gpl3.plist` 同步），版权行明确归属上游 `Copyright © 2020–2026 Serial Studio (Alex Spataru)`；可执行文件与 bundle 名仍为 `SerialAgent`。
