# 控件扩展开发

## 目录

- 概述
- 软件包结构
- 控件 QML 文件
- 安装与测试
- 信任模型
- info.json 参考
- ExtensionDataModel 参考
- 配置设置
- 软件包加载失败时
- 分发

## 概述

你的储罐液位在数据集 3 上，而你想要一个内置控件不提供的水平条形图。控件扩展让你无需重新编译 Serial Studio 就能添加它：一个 JSON 描述文件加一个 QML 文件（Qt 的界面语言，因此你需要读懂基本的 QML）。如果你只想使用别人写好的控件，请参阅[扩展](Extensions.md)。

数据集是设备帧中的一个数值，例如储罐液位；分组是一组相关的数据集。两者都在[项目管理器](Project-Editor.md)中定义。

安装后，控件会出现在项目管理器的控件列表中，至于出现在数据集还是分组的列表里，取决于软件包声明的作用域。从列表中选用后，它的行为与内置控件一样：你可以把它放进工作区、冻结显示，或者弹出为独立窗口。

**Compass**（指南针）和 **Data Grid**（数据网格）随 Serial Studio 附带，并采用同一种格式，因此是很好的参考示例。它们是随附控件，因此跳过了“信任模型”一节所述的同意提示。

控件扩展完全开放，GPL 开源构建与官方构建均以相同方式加载它们。

控件扩展运行时拥有与 Serial Studio 本身相同的权限，并且没有沙箱隔离。安装不是你编写的软件包之前，请先阅读“信任模型”一节。

## 软件包结构

一个软件包就是一个包含两个文件的文件夹：

```text
com.example.level-bar/
  info.json
  LevelBar.qml
```

带有可运行的 `config` 代码块和 QML 注释的同一软件包随源码树提供，位于 [`examples/widget-extension/`](https://github.com/Serial-Studio/Serial-Studio/tree/master/examples/widget-extension)（包含 `info.json`、`LevelBar.qml`、`README.md`）。

已安装的软件包存放在工作区文件夹中，位于应用程序包之外，因此更新或移动 Serial Studio 都不会影响它们。使用默认工作区文件夹时，路径为：

- macOS 和 Linux：`~/Documents/Serial Studio/Extensions/widget/com.example.level-bar/`
- Windows：`Documents\Serial Studio\Extensions\widget\com.example.level-bar\`

如果文件夹尚不存在，请自行创建。工作区文件夹即 Serial Studio 设置中所指定的那一个。`info.json` 在“info.json 参考”一节介绍；QML 文件则是下一节的内容。

## 控件 QML 文件

下面是一个完整的 `LevelBar.qml`。将它与“info.json 参考”一节中的 `info.json` 放在同一目录，这两个文件就构成一个可安装的软件包。它绘制一条按数据集声明的最小值和最大值缩放的条形，标题位于条形上方：

```qml
import QtQuick
import QtQuick.Controls
import SerialStudio

Item {
  id: root

  required property color color
  required property string widgetId
  required property var windowRoot
  required property ExtensionDataModel model

  readonly property real span: Math.max(model.maxValue - model.minValue, 1)
  readonly property real fill: Math.max(0, Math.min(1, (model.value - model.minValue) / span))

  Column {
    anchors.fill: parent
    anchors.margins: 8
    spacing: 6

    Label {
      text: model.title + ": " + model.text
      color: root.color
      width: parent.width
      elide: Text.ElideRight
    }

    Rectangle {
      width: parent.width
      height: 24
      color: "#20000000"
      border.color: root.color

      Rectangle {
        height: parent.height
        color: root.color
        width: parent.width * root.fill
      }
    }
  }
}
```

把它选给储罐液位数据集，条形就会随液位上升而填充。

入口文件声明了四个必需属性，Serial Studio 在创建控件时会为这四个属性全部赋值：

| 属性 | 承载内容 |
|----------|-----------------|
| `model` | 实时数据；见“ExtensionDataModel 参考”一节。 |
| `color` | 看板为此控件设定的主题强调色。 |
| `windowRoot` | 控件所在的窗口，用于对话框和弹出窗口。 |
| `widgetId` | 控件的持久化键。 |

你不需要轮询或订阅。`model` 的属性会自行更新，任何读取这些属性的绑定都会在它们更新时重绘。

**可导入范围。** 软件包可以导入 `QtQuick`、`QtQuick.Controls` 和 `SerialStudio`。Serial Studio 自身的 QML 组件编译在应用程序内部，无法从软件包文件夹导入；你需要的其他组件请打包在你的软件包内提供。

## 安装与测试

1. 将软件包文件夹复制到工作区的 `Extensions/widget/` 文件夹中（路径见“软件包结构”一节）。
2. 重启 Serial Studio，或更改工作区文件夹，以触发目录重新扫描。每次编辑 QML 或 `info.json` 后都要做同样操作。通过扩展管理器安装软件包（见[扩展](Extensions.md)）则会自动重新扫描。
3. 打开包含储罐液位数据集的项目，在项目管理器中选中该数据集，并从其**控件**（Widget）列表中选择 **Level Bar**。分组作用域的软件包则出现在分组的列表中。
4. 连接设备，或播放 CSV 文件，观察控件变化。软件包第一次运行时会弹出同意对话框；请选择允许（Allow）。它在运行你自己编写的代码前请求许可，虽然稍显多余，但出于安全考虑是合理的。

本节之后的内容供查阅使用。做第一个控件的话，看到这里就可以动手了。

## 信任模型

**控件扩展在 Serial Studio 内部运行，拥有与 Serial Studio 本身相同的权限。** 它的 QML 与应用程序共享同一个 QML 引擎，因此可以读取你的文件并使用网络。这里没有沙箱，也没有权限清单。

Serial Studio 会对已安装的软件包隐藏其内部 QML 名称（`Cpp_*` 开头的名称），但由于引擎是共享的，这只能防止误用，无法防范恶意代码。

Serial Studio 采用的办法是征求同意。你安装的软件包首次运行前，对话框会说明它是什么、由谁发布、位于磁盘上的哪个位置，以及它将以应用程序的权限运行。拒绝后，软件包仍保持已安装但不活动的状态；它在看板上的卡片会显示 “This widget is installed but has not been allowed to run.”（此控件已安装，但尚未获准运行），并提供 **Review and Allow…**（查看并允许…）按钮。该决定按软件包版本记忆，因此更新后会再次询问。随应用程序附带的软件包跳过该对话框。

安装控件软件包的方式应与安装任何程序相同：只从你信任的来源安装。

## info.json 参考

```json
{
  "id": "com.example.level-bar",
  "type": "widget",
  "title": "Level Bar",
  "description": "A horizontal level bar for a single numeric dataset.",
  "author": "Your Name",
  "version": "1.0.0",
  "license": "MIT",
  "category": "Instruments",
  "files": ["info.json", "LevelBar.qml"],
  "widget": {
    "apiVersion": "1.0",
    "hostCompat": ">=1.0 <2.0",
    "scope": "dataset",
    "qml": "LevelBar.qml",
    "icon": "widgets/bar",
    "readsStringValues": false,
    "accepts": {
      "datasets": { "min": 1, "max": 1 },
      "value": "numeric"
    },
    "defaultSize": { "width": 360, "height": 120 },
    "config": [],
    "dependencies": { "required": [], "optional": [] },
    "experimental": false
  }
}
```

`widget` 代码块之外的键是标准扩展元数据，见[扩展](Extensions.md)。控件清单（manifest）必须具有非空的 `id` 和 `title`、`"type": "widget"` 以及 `widget` 代码块，否则会被拒绝。`widget` 代码块是该类型特有的：

| 键 | 必需 | 说明 |
|-----|----------|-------------|
| `apiVersion` | 否 | 软件包编写时针对的清单格式版本。声明的主版本号高于宿主（host），或版本号无法解析的软件包不会被加载。宿主的控件 API 版本为 1.0。 |
| `hostCompat` | 否 | 软件包支持的宿主控件 API 范围，写作以空格分隔的比较器（如 `">=1.0 <2.0"`）。省略或写成 `"*"` 表示兼容任意版本。 |
| `scope` | 否 | `"dataset"`（默认）或 `"group"`。其他任何值都按 `"dataset"` 处理。决定软件包出现在项目管理器的哪个控件列表中。 |
| `qml` | 是 | 入口文件，相对于软件包文件夹的路径。不允许指向文件夹之外。 |
| `icon` | 否 | 内置图标标识符（如 `"widgets/bar"`），或软件包内的文件（如 `"icon.svg"`）。指向软件包之外的路径会被忽略，改用内置备用图标。 |
| `accepts` | 否 | `datasets.min`（默认 1）和 `datasets.max`（默认无上限）限定数据集数量；`max` 小于 `min` 时按 `min` 提升。缺失或为负的 `max` 表示无上限；负的 `min` 按 0 处理。`value` 为 `"numeric"`、`"string"` 或 `"any"`（默认）。不匹配的数据集或分组不会提供此控件。 |
| `readsStringValues` | 否 | 当控件渲染的是文本值而非数值时设为 `true`。Serial Studio 只向主动请求字符串值的控件推送字符串。 |
| `defaultSize` | 否 | 弹出窗口的宽度和高度，单位为像素。默认为 400 x 300；每个轴限制在 48–8192 之间。 |
| `config` | 否 | 声明的设置项，最多 128 个；见“配置设置”一节。 |
| `dependencies` | 否 | 本软件包依赖的其他扩展软件包，最多 64 个。缺少**必需**依赖会阻止控件加载并予以报告；缺少可选依赖只会报告。 |
| `experimental` | 否 | 将软件包标记为正在开发中的实验性作品。 |
| `replaces` | 否 | 保留给随 Serial Studio 附带的软件包使用。任何其他声明了该键的软件包都会被拒绝。 |

`id` 也是存储在项目分组或数据集 `widget` 字段中的值，因此请让它在各版本间保持稳定。请使用反向域名格式的标识符。以下内置控件标识符已被保留，声明它们会被拒绝：`datagrid`、`map`、`gps`、`gyro`、`gyroscope`、`multiplot`、`accelerometer`、`plot3d`、`image`、`painter`、`webview`、`barpanel`、`terminal`、`clock`、`stopwatch`、`notification-log`、`led-panel`、`ledpanel`、`bar`、`gauge`、`compass` 和 `meter`。占用其中任何一个标识符的软件包在所有构建中都会被拒绝，软件包也永远不能替换或解锁扩展控件（扩展功能）。

## ExtensionDataModel 参考

模型在看板自身的更新节拍上重新发布看板已经解析好的数据，因此它按看板的速率更新，而不是每帧更新一次。软件包从不直接触碰应用对象来读取数据。大多数控件只需要 `title`、`value`、`text`、`units`、`minValue` 和 `maxValue`；表格中的其余属性留给有额外需求的场景。

| 属性 | 类型 | 说明 |
|----------|------|-------------|
| `title` | string | 数据集或分组的显示标题，包含用户的重命名。 |
| `value` | double | 数据集的数值（分组时取第一个数据集）。 |
| `text` | string | 按看板格式格式化的同一个值：有匹配的值标签时显示标签，否则显示数值加单位。 |
| `label` | string | 数据集当前值对应的值标签；数据集没有为该值配置标签时为空。`value` 始终保持数值。 |
| `stringValue` | string | 以文本表示的原始值。 |
| `units` | string | 声明的单位。 |
| `isNumeric` | bool | 当前值是否能解析为数值。 |
| `minValue`、`maxValue` | double | 声明的显示范围。 |
| `decimalPoints`、`displayFormat` | int, string | 声明的格式设置。 |
| `alarmsDefined`、`alarmTriggered`、`alarmSeverity` | bool, bool, int | 报警分段状态。 |
| `datasetCount` | int | 该控件背后的数据集数量。 |
| `datasets` | model | 分组作用域控件的分数据集行模型；角色（role）列于下表。 |
| `groupId`、`sourceId`、`uniqueId` | int | 控件所渲染实体的标识。 |
| `groupScope` | bool | 分组作用域的软件包为 true。 |
| `extensionId` | string | 软件包自身的标识符。 |
| `config` | map | 已声明设置项的当前值。 |
| `paused` | bool | 可写。为 true 时，模型停止发布新值。软件包用它来冻结自己的显示；随附的 Data Grid 就是这样做的。 |

`datasets` 模型为每个数据集提供一行，包含以下角色：

| 角色 | 含义 |
|------|---------|
| `title`、`text`、`label` | 显示标题、格式化后的数值和值标签，含义同上。 |
| `value`、`numericValue` | 数据集的数值；需要纯数值时请使用 `numericValue`。 |
| `isNumeric`、`units`、`minValue`、`maxValue`、`decimalPoints`、`displayFormat` | 与同名的模型属性含义相同。 |
| `uniqueId`、`index` | 数据集的标识和位置。 |
| `alarmsDefined`、`alarmSeverity` | 报警分段状态。 |
| `widgets` | 显示同一数据集的其他看板控件，形式为 `{ windowId, icon, title }` 映射。 |

当数值变化时，模型会发出 `updated()` 信号，QML 属性绑定会随之更新。

## 配置设置

控件扩展在 `info.json` 的 `widget.config` 数组中声明可由用户编辑的设置项，由 Serial Studio 负责渲染设置表单，因此你不需要编写任何界面代码：

```json
"config": [
  { "id": "barColor", "type": "choice", "label": "Bar colour",
    "default": "green", "options": ["green", "amber", "red"] },
  { "id": "showValue", "type": "bool", "label": "Show numeric value", "default": true },
  { "id": "smoothing", "type": "double", "label": "Smoothing",
    "default": 0.25, "min": 0, "max": 1 }
]
```

每个条目支持以下键：

| 键 | 必需 | 说明 |
|-----|----------|-------------|
| `id` | 是 | 你读取该值时使用的名称。 |
| `type` | 是 | `bool`、`int`、`double`、`string` 或 `choice`。 |
| `label` | 否 | 表单中显示的文本。默认为 `id`。 |
| `description` | 否 | 对该设置项的更详细解释。 |
| `default` | 否 | 初始值。 |
| `min`、`max` | 否 | 数值型设置的上下限。 |
| `options` | `choice` 类型必需 | 允许的值列表。不能为空。 |

没有 `id`、`type` 不受支持，或 `choice` 没有 options 的条目会被报告为 “Widget extension declares an unusable setting”（控件扩展声明了不可用的设置项）。

用 `model.config["barColor"]` 读取值，用 `model.setConfigValue("barColor", "amber")` 写入值。

设置值按项目存储，与每个控件的其他设置放在一起，并随项目文件一起保存。用户可以从看板上控件的标题栏菜单（**Widget Settings…**，控件设置…）打开该表单；对于数据集作用域的控件，也可以在项目管理器的数据集表单中的**控件设置**（Widget Settings）部分打开。对于分组作用域的控件，入口是标题栏菜单。如果软件包没有声明任何设置，标题栏菜单中的该条目会被隐藏。

## 软件包加载失败时

无法渲染的软件包绝不会无声消失。控件位置会显示一个占位图，说明原因并提供 **Open Problem Center**（打开问题中心）按钮，同时[问题中心](Problem-Center.md)会列出对应标题的条目：

| 问题中心标题 | 原因 |
|----------------------|-------|
| 控件扩展清单无法读取（Widget extension manifest cannot be read） | 无法打开 `info.json` 文件。 |
| 控件扩展清单不是有效的 JSON（Widget extension manifest is not valid JSON） | 清单无法解析。 |
| 控件扩展清单不可用（Widget extension manifest is not usable） | 清单缺少 `id`、`title`、`"type": "widget"` 或 `widget` 代码块。 |
| 控件扩展声明了不可用的设置项（Widget extension declares an unusable setting） | `config` 条目缺少 `id`、`type` 不受支持，或 `choice` 列表为空。 |
| 控件扩展使用了保留标识符（Widget extension uses a reserved identifier） | 软件包的 `id` 是内置控件标识符。 |
| 控件扩展不得替换内置控件（Widget extension may not replace a built-in widget） | 非随附软件包声明了 `replaces`（该键保留给随附软件包）。 |
| 控件扩展需要更新的清单格式（Widget extension needs a newer manifest format） | `apiVersion` 无法解析，或主版本号高于宿主版本。 |
| 控件扩展与此版本不兼容（Widget extension is not compatible with this version） | `hostCompat` 排除了当前构建版本。 |
| 控件扩展没有可用的 QML 文件（Widget extension has no usable QML file） | 声明的入口文件不存在，或指向软件包之外。 |
| 控件扩展已经注册（Widget extension is already registered） | 另一个具有相同 `id` 的软件包已加载，因此这份副本被忽略。 |
| 控件扩展缺少必需的扩展（Widget extension is missing a required extension） | 某个必需依赖未安装，或其版本不在兼容范围内。 |
| 控件扩展缺少可选的扩展（Widget extension is missing an optional extension） | 某个可选依赖未安装。控件仍会加载。 |
| 控件扩展加载失败（Widget extension failed to load） | QML 编译失败，或在创建过程中出错。消息中会附带 QML 错误信息。 |

有两种原因只显示在占位卡片上。“The package is not installed, or has not been allowed to run.”（软件包未安装，或尚未获准运行）表示项目引用了一个在这台机器上缺失或尚未获准的软件包。“This widget is installed but has not been allowed to run.”（此控件已安装，但尚未获准运行）旁边会带有 **Review and Allow…**（查看并允许…）按钮，点击可重新打开同意对话框。

## 分发

控件软件包的托管和安装方式与其他所有扩展类型完全相同：把 `widget/<id>/info.json` 加入仓库的 `manifest.json`，并将扩展管理器指向该仓库。仓库布局、托管和各平台专属文件见[扩展](Extensions.md)。

Serial Studio 对扩展下载既不校验签名，也不校验校验和。由于控件软件包是在应用程序内部运行的代码，请从你用户已经信任的地方发布它，并清楚说明它的用途。
