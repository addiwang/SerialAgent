# Tasks — Spec 0154 离线中英文帮助中心

- [x] 1. 核对 `serialstudio.cn` 为不同产品专有文档，确认改走自有 GPLv3 `doc/help/` 翻译离线内置路线。
- [x] 2. 并行翻译 81 篇主文档（含 API-Reference 分 4 片）+ 6 个旧链接中文占位页；统一 QA（fence 数、中文字符、标题、链接清理）。
- [x] 3. `HelpCenter.h/.cpp` 改为纯 qrc 离线加载（`versions` 复用为中英文选择器，默认跟随界面语言，预载缓存支持即时全文搜索，`navigateToPage` 支持别名与路径规整）。
- [x] 4. 等全部翻译子代理完成并通过 `scripts/sync-help-resources.py` 生成 `zh/help.json`、更新 `app/rcc/rcc.qrc`。
- [x] 5. Release 重编与许可证门禁通过；实机打开帮助中心截图验证中文默认页、搜索、跨页跳转和英文切换。
