# Tasks — Spec 0153 M1 Console 横幅移入 About Tab 与流程示意

- [x] 1. `Terminal.h/.cpp` 删除 `loadWelcomeGuide` 及其调用/订阅/字段/头引用，加修改声明。
- [x] 2. `Handler.h/.cpp` 增加 `bannerText` Q_PROPERTY 与 getter 实现。
- [x] 3. `About.qml` 改为 `TabBar + PanelTab + StackLayout` 双 Tab；Tab 2 等宽显示并复制 `bannerText`；公共关闭按钮在 Tab 外；Tab 1 加“软件工作流程”按钮打开内嵌纯 QML 流程图 `SmartDialog`。
- [x] 4. 重编、跑许可证门禁、启动应用实机截图验证主窗口 Console 干净、About 两 Tab 与流程示意图正常。
