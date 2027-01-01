---
spec: 0153-m1-console-banner-about-tab-workflow
title: M1 Console 去欢迎横幅、About 新 Tab 收纳与软件工作流程示意
status: done
created: 2027-01-01
author: addiwang / Kimi
---

# Spec 0153 — M1 Console 去横幅、About Tab 与工作流程示意

> 上游总纲 `0151-serialagent-blueprint` 与 M0（`0152`，已 done 并推送）。维护者于 2027-01-01 确认开工 M1。本 spec 只做界面信息架构调整与流程示意图，不动热路径。

## Problem / Motivation

启动时 Console 终端被一整屏欢迎横幅（ASCII 字标 + 版权/GPL + 提示语）占满，看不到数据前的干净屏幕。维护者已明确：**Console 面板保留**，横幅文字从终端移走，放进 About 对话框新增的 Tab 页；同时在 M1 提供一个直观的软件工作流程示意入口。

## Goals

- 主界面 Console 面板照常收发数据，但初始/断连/切语言时不再把欢迎横幅写进终端缓冲区。
- About 对话框分两个 Tab：Tab 1“关于”保持现有品牌/版本/版权/GPL/按钮内容；Tab 2“欢迎横幅”以等宽字体完整展示横幅并支持一键复制。
- 提供清晰的软件工作流程示意视图，展示 SerialAgent 的 AI 优先工作流与 RightGate / Gear / 数字孪生位置。

## Non-Goals

- 不移除 Console 面板或它的顶部工具栏/发送框（本阶段只去掉打印到终端里的横幅文字）。
- 不实现真正的 AI 助手对话与协议驱动（属于 M2/M3），流程示意图只展示目标产品工作流（对当前未实现的环节标注为规划能力或按阶段目标呈现）。
- 不修改 `app/rcc/commands/*.json` 等生成器清单文件。

## Requirements

1. **R1 Console 干净启动**：`Widgets::Terminal` 删除 `loadWelcomeGuide()` 方法、声明与全部调用（构造、`connectedChanged` 断连分支、`LicenseStateChanged` 总线订阅、`languageChanged` 回调），移除不再使用的 `m_licenseWatch` 成员与 `Console/WelcomeText.h` include。连接成功时的 `clear()` 保留；`SilentLinkWatch` 的 `noDataHint` 排障提示保留。`Console/WelcomeText.cpp` 的 `welcomeLogo()` / `welcomeConsoleText()` 函数保留供 About 展示复用。
2. **R2 横幅数据接口**：在 `Console::Handler`（QML 名 `Cpp_Console_Handler`）新增只读 `Q_PROPERTY(QString bannerText READ bannerText NOTIFY welcomeConsoleTextChanged)`，返回 `welcomeLogo() + welcomeConsoleText(language)`，语言切换时随已有 `welcomeConsoleTextChanged` 信号刷新。
3. **R3 About 双 Tab**：`About.qml` 使用与 `Settings.qml` 一致的 `TabBar` + `Widgets.PanelTab` + `StackLayout` 样式：
   - Tab 1「About」：包含现有图标、Serial Agent 名称、0.0.1 版本、Vortek DigiTech 与 Serial Studio 两行版权、GPL 无担保声明、许可协议/报错/致谢/基准/网站按钮，另加“软件工作流程”入口按钮；
   - Tab 2「Welcome Banner」：只读等宽 `TextArea`（macOS 用 Menlo，其他平台用 Monospace，`NoWrap`）完整显示 `Cpp_Console_Handler.bannerText`，并带“复制横幅”按钮（调用 `Cpp_Misc_Utilities.copyText`）；
   - 通用“关闭”按钮放在 Tab 之外底部，两个 Tab 下均可见。
4. **R4 软件工作流程示意**：在 `About.qml` 内嵌一个独立的 `Widgets.SmartDialog` 流程图窗口，点击 Tab 1 的“软件工作流程”按钮以 `show()` 打开；用纯 QML 卡片 + 箭头展示五个阶段：① 意图/手册/模板输入 → ② AI 向导与协议/串口识别 → ③ 设备档案生成与只读试采验证 → ④ 自动看板、受控下发与协议图示 → ⑤ 记录回放、MCP/DSH 协同、Gear 小程序与 RightGate/数字孪生，并配一句话总结“软件永久开源免费，硬件与数字孪生增值”。支持中文界面显示（文本用 `qsTr` 包裹，附清晰默认中英文可读的文本）。

## Acceptance Criteria

- [x] **AC1**：干净编译通过，许可证门禁脚本 `license-boundary-check.py` 通过；应用启动后进程稳定运行，主界面 Console 面板仍在，但终端区域初始为空（无 ASCII 字标、无版权文字、无 Tip 文字），在 `About` 之外不向终端注入横幅。
- [x] **AC2**：打开 About，TabBar 有两个 Tab；默认 Tab 1 显示现有 Serial Agent / 0.0.1 / 两行版权 / GPL 声明与按钮；切到 Tab 2 显示完整 `SERIAL AGENT` ASCII 横幅和版权/GPL 文本，等宽不折行，点击复制按钮成功（不报错）；切回 Tab 1 正常；两个 Tab 底部“关闭”按钮均可用。
- [x] **AC3**：在 Tab 1 点击“软件工作流程”按钮弹出流程示意图窗口，5 个阶段卡片与顺序箭头完整可见，窗口可关闭且不影响 About。

## Design

- C++ 改动小：`Terminal.h/.cpp` 移除欢迎注入；`Handler.h/.cpp` 加 `bannerText` 属性；头文件保留原 SPDX 与版权声明并加修改日期标记。
- QML 全集中在 `About.qml`，避免修改 CMake QML 清单与生成器 JSON。
- 热路径零影响：终端数据 append 路径一行未改，仅去掉初始 welcome 写入；不再在 `languageChanged` 时 clear 终端反而更好地保留用户数据。


## Verification Notes (2027-01-01)

- Release 增量编译 100% 通过（0 编译错误、0 unused 警告），`license-boundary-check.py` 通过（706 个一方编译源全部授予 GPL）。
- 启动 `SerialAgent.app` 二进制稳定运行（PID 存活 >9s），截图确认主界面 Console 面板/工具栏/发送框完整，但终端初始数据区完全空白（无 ASCII 横幅、无版权/提示文字）。
- About 两个 Tab（`关于` 与 `欢迎横幅`）渲染正常：Tab 1 保留图标、Serial Agent、0.0.1、Vortek/Serial Studio 两行版权、GPL 声明及全部按钮（另加“软件工作流程示意”）；Tab 2 等宽（Menlo）不折行显示完整 `SERIAL AGENT` 横幅与版权/GPL/源码链接，底部公共“关闭”按钮始终可见。
- 自动化实测读取 `AXRadioButton` 的 `AXValue` 断言 Tab 选中状态切换成功；点击“复制横幅文字”后用 `pbpaste` 实测剪贴板收到 536 字符、含 `█` 图形字符和 `Copyright` 全文。
- “软件工作流程示意”按钮打开独立窗口，5 个阶段卡片与向下箭头完整显示，窗口居中且底部“关闭”按钮完整露在 Dock 上方；关闭后仅剩主窗口（当前桌面上保留这三个窗口供维护者查看）。
