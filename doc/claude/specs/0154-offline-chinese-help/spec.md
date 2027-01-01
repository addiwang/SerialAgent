---
spec: 0154-offline-chinese-help
title: 离线中英文帮助中心（内置自有 GPLv3 中文翻译文档）
status: done
created: 2027-01-01
author: addiwang / Kimi
---

# Spec 0154 — 离线中英文帮助中心

> 维护者于 2027-01-01 确认：翻译我们自己的 `doc/help/` 文档并离线内置到应用里（不采用 `serialstudio.cn/docs/zh/` 上另一款同名产品的专有中文文案）。

## Problem / Motivation

1. 上游 `Misc::HelpCenter` 原本完全不读本地 `doc/help/`，而是联网依次请求 `serial-studio.com/help/versions.json` 和 `raw.githubusercontent.com` 上的 `help.json` 与英文 `.md` 页面。在离线、内网或无法直连 GitHub 的环境下帮助中心打不开或长时间转圈，且内容跟随上游包含大量 Pro 销售口径。
2. 本机帮助中心用户界面为中文，希望默认看到匹配本软件真实功能的中文文档，同时可切换英文，并可离线全文搜索。

## Goals

- 帮助中心 100% 从应用内置 Qt 资源（`qrc:/help/...`）读取，断网秒开、页面切换即时、全文搜索本地即时完成。
- 默认语言跟随界面语言：中文界面默认「中文（简体）」，非中文界面默认 English；左上角原“版本下拉框”改为“语言下拉框”，切换中英文时若当前页面对应相同 `id` 则停留在同一篇文章。
- 中文文档基于本仓库 GPLv3 `doc/help/` 真实文档翻译（不是第三方网站文案），保持英文文件名与页面 `id` 不变以确保交叉链接稳定，清除 Pro 购买促销文案与纯商业购买页。
- 保留所有 GPL 文档与翻译作品的 GPL 授权属性（`doc/**` 已由 `REUSE.toml` 覆盖 GPL 授权）。

## Non-Goals

- 不翻译上游 4 个纯商业销售/激活页面（`pro-vs-free`、`offline-activation`、`earn-pro-license`、`support-serial-studio`），它们不出现在中文侧边栏清单里（英文模式下仍完整保留全部 85 条原文清单供参考）。
- 不照搬 `serialstudio.cn` 的任何文案或虚构其独有功能（JustFloat、Python 帧处理等）。

## Requirements & Acceptance Criteria

- **R1 / AC1**：`HelpCenter` 不再发出 `serial-studio.com` 或 `raw.githubusercontent.com` 网络请求（源码中删除网络 manifest/page URL 构造与 `QNetworkAccessManager` 依赖）；启动帮助中心在无网络环境下正常显示文档列表与正文，进程无报错。
- **R2 / AC2**：中文界面启动时默认语言为中文，侧边栏显示中文章节分类与中文标题；搜索中文关键词能命中标题/章节/正文；点击另一篇文章可正常切换正文；切换语言下拉为 `English` 后英文页面正常加载。
- **R3 / AC3**：正文中点击指向其它 `.md` 页面的相对链接时通过 `navigateToPage` 在应用内打开对应页面（旧别名页链接有映射处理），不会误打开外部浏览器。
- **R4 / AC4**：`scripts/sync-help-resources.py` 生成中文 `help.json` 并更新 `app/rcc/rcc.qrc`；脚本 `--check` 模式下对漏文件、代码块 fence 数不匹配、无中文内容或无标题报错退出；`license-boundary-check.py` 保持通过；Release 编译通过并实机截图验证。

## Design

- 语言下拉复用 `HelpCenter` 现有 `versions` / `versionIndex` / `versionLabel` 属性（QML 的 `ComboBox` 零布局改动）：`versions` 固定为 `[{slug:"zh", label:"中文（简体）"}, {slug:"en", label:"English"}]`，`versionNotice()` 返回空字符串使原版本提示条自动隐藏；`onlineUrl()` 指向本仓库 `addiwang/SerialAgent` 的 `doc/help` 目录。
- `fetchManifest()` 读 `:/help/<slug>/help.json`；`preloadAllPages()` 直接从 qrc 同步预读全部页面进 `m_pageContents`（约 1–2 MB 内存，几毫秒完成），使搜索正文和翻页无需任何异步等待；`fetchPage()` 从缓存取文，中文缺失时回退英文。
- 中文翻译并行生成写入 `doc/help/zh/<SameEnglishFilename>.md`，中文首行 `# 标题` 作为侧边栏标题；超大 `API-Reference.md` 按 `###` 边界切 4 片分别翻译后拼合，QA 校验代码块 fence 数量与原文一致。

## Verification Notes

- **实现内容**：`HelpCenter.h/.cpp` 移除全部网络拉取（不再请求 `serial-studio.com/help/versions.json` 或 GitHub `raw`），改为从 `qrc:/help/zh/` 与 `qrc:/help/en/` 本地读取；左上角原版本下拉复用为中英文选择器（`中文（简体）` / `English`），默认跟随界面语言；预载全部页面到内存缓存以支持即时全文搜索与秒切页面；`navigateToPage` 兼容路径前缀与 6 个旧跳转页别名。`scripts/sync-help-resources.py` 生成中文 `help.json`（81 篇）并把中英文共 180 个资源项写入 `app/rcc/rcc.qrc` 的 `/help` 前缀。
- **翻译规模与 QA**：中文 81 篇主文档（含 243KB `API-Reference.md` 分 4 片拼接、524 对代码块 fence 与原文完全一致）+ 6 个旧链接占位中文页；剔除 4 个纯 Pro 销售/激活页（英文模式仍保留全部 85 篇原文）。`sync-help-resources.py --check` 通过 0 问题（检查漏文件、fence 不匹配、中文长度与字数、无标题）；英文 85 篇原文一并打包为离线参考。
- **实测验证（2027-01-01）**：Release 编译通过、`license-boundary-check.py` 通过。实机打开帮助中心离线秒开中文《Serial Agent 快速上手》（含 GPLv3 说明与排版、代码块），左上角默认显示 `中文（简体）`、底部显示 `81 页`。键盘粘贴搜索 `波特率` 后列表从 81 页筛到 `25 页`，清空恢复 `81 页`；点击侧边栏《核心概念》正确加载中文页面与示例代码块；点击正文内绿色链接《运行模式》正确跳转到《运行模式》页并同步侧边栏高亮；切换下拉为 `English` 后显示 85 篇英文目录且停留在同一篇《Operation modes》正文；最后已切回中文保持在桌面供查看。
