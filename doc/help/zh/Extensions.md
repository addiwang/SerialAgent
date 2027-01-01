# 扩展

你的开发板已经在打印数值了。现在你想要一个整个团队都喜欢的配色主题、一个常见传感器的现成 `.ssproj` 文件，或者一个把帧记录到数据库的 Python 脚本——而别人很可能已经写好了。扩展就是获取它们的途径：打开**扩展管理器**，挑一个，点击**安装**。

扩展共有五种类型：

- **主题（Themes）**改变整个应用程序的外观，包括代码编辑器的语法配色。
- **帧解析器**是解码自定义二进制或文本协议的 JavaScript 函数。只有当你的设备发送的不是纯文本行时才需要它。
- **项目模板**是常见传感器配置下可直接使用的 `.ssproj` 项目文件。
- **控件**是 QML 仪表盘可视化组件，像内置控件一样渲染实时数据。控件在 Serial Studio 内部以应用程序自身的权限运行，因此渲染前会征求你的同意（参见[控件扩展开发](Widget-Extension-Development.md)）。
- **插件（Plugins）**是连接到 API 服务器以处理或显示实时数据的外部程序（Python 脚本或原生二进制文件）。

最快的体验方式：**扩展** > 筛选 **主题** > 任选一个 > **安装** > 在**首选项 > 常规**中选用它。

扩展从在线仓库下载并安装到本地。浏览和安装需要互联网连接，因为每次点击**刷新**都会从仓库重新拉取目录清单。

## 打开扩展管理器

点击工具栏中的**扩展**按钮。扩展管理器有三种视图：

- **网格视图**列出可用的扩展，带有搜索框和类型过滤器。网格为空说明目录尚未加载，请检查网络连接并点击**刷新**。
- **详情视图**显示 README、元数据、截图以及安装和卸载按钮。
- **仓库视图**管理仓库 URL。它通过**仓库（Repos）**按钮打开；该按钮仅在部分构建中提供（扩展功能，SerialAgent 按开源路线图逐步实现；参见“管理仓库”一节）。

## 安装扩展

1. 打开扩展管理器。
2. 点击**刷新**以获取最新目录清单。
3. 浏览或搜索扩展。使用类型下拉框按主题、插件等类别筛选。
4. 点击扩展卡片打开详情视图。
5. 点击**安装**。进度条会显示下载状态。
6. Serial Studio 会根据扩展类型使其生效：

| 类型 | 安装后 |
|------|--------|
| 主题 | 出现在**首选项 > 常规**的主题下拉框中。下拉框旁的**获取主题…**会打开筛选为仅主题的本目录。 |
| 插件 | 在详情视图中点击**运行**。 |
| 帧解析器 | 作为 `.js` 文件复制到扩展文件夹（见“已安装扩展的位置”）。在项目编辑器的帧解析器编辑器中，点击其工具栏上的**打开**（用于导入脚本文件）并选择该文件。 |
| 项目模板 | 作为 `.ssproj` 文件复制到“已安装扩展的位置”一节所述的文件夹。点击工具栏中的**打开项目**即可加载它。 |
| 控件 | 重启 Serial Studio。之后控件会出现在项目编辑器的控件列表中，供你为分组或数据集选用。第一次渲染时会弹出对话框请求你允许，因为控件以 Serial Studio 自身的权限运行。选择结果按软件包版本保存，因此更新后的控件会再次询问。 |

## 卸载扩展

1. 打开扩展管理器，找到已安装的扩展（它会显示**已安装**徽标）。
2. 对于插件：如果正在运行，请先点击**停止**。仍在向自己的文件夹写入数据的进程可不喜欢被删除。
3. 点击卡片，然后点击**卸载**。
4. 如果你正在使用刚卸载的主题，Serial Studio 会回退到 **Breeze**。

## 更新扩展

有新版本可用时，卡片会显示**更新**徽标。要更新，点击卡片并按**安装**。

Serial Studio 也可以替你检查。在**首选项 > 启动**中，**检查扩展更新**会查找已安装扩展的新版本，而**自动安装扩展更新**则省去询问步骤。未开启后者时，弹窗会列出扩展并提供**是**、**否**和**始终更新**三个选项，其中**始终更新**会开启**自动安装扩展更新**。关闭**检查扩展更新**则不做任何检查。如果你拒绝更新，Serial Studio 在你重启它之前不会再就这些扩展询问你。

## 插件

插件是一个独立程序，在 Serial Studio 运行时与其通信：它接收实时数据、计算统计量、绘制自己的窗口。它可以通过两种方式连接，两者都属于 API 服务器——Serial Studio 打开的一个本地网络端口，让其他程序读取你的数据。API 服务器默认关闭。通过**首选项 > 常规 > API 与插件 > 启用 API 服务器**开启它，或者在点击**运行**时按提示让它代为开启。

- **gRPC（端口 8888）**是高吞吐二进制流式传输，推荐用于实时帧数据。gRPC 服务器只在 API 服务器启用期间、且在支持 gRPC 的构建中运行。参见 [gRPC 服务器](gRPC-Server.md)文档。
- **TCP/JSON（端口 7777）**是一种基于 JSON 的协议。详情请参见 [API 参考](API-Reference.md)。

### 运行插件

1. 从扩展管理器安装插件。
2. 点击插件卡片打开详情视图。
3. 点击**运行**。插件启动后，其输出会显示在日志面板中。
4. 点击**停止**结束它。

### 插件要求

- 必须启用 API 服务器。如果点击**运行**时它处于关闭状态，Serial Studio 会弹出**需要 API 服务器**提示并询问是否开启。回答**否**会取消启动。
- Python 插件需要电脑已安装 Python。
- 使用 gRPC 的插件需要 `grpcio` Python 包。仓库中的插件自带启动脚本，会在首次运行时把它安装到本地虚拟环境中。
- 正在运行的插件会在仪表盘消失（设备断开连接或文件播放器关闭）以及 Serial Studio 退出时停止。当仪表盘再次出现时它们会自动重新启动，除非你手动停止过它们。

### 平台支持

不支持你当前平台的插件会显示**不可用**徽标，其**安装**按钮被禁用。

> 想开发自己的插件？请阅读[插件开发](Plugin-Development.md)指南，其中包含完整的 `info.json` 参考、代码示例、状态持久化和分发说明。

## 仓库

仓库是指向 `manifest.json` 文件的 URL，该文件列出可用的扩展。Serial Studio 内置了一个默认社区仓库，**刷新**会通过互联网下载它的目录清单。所有构建都可以从该仓库安装扩展。添加自定义仓库属于扩展功能（SerialAgent 按开源路线图逐步实现）。

### 管理仓库（扩展功能）

扩展管理器工具栏中的**Repos** 按钮在部分构建中提供（扩展功能，SerialAgent 按开源路线图逐步实现）。有了它你可以添加：

- 公司内网（通过 HTTPS 提供）或私有 GitHub 上的企业内部仓库。
- 托管在任何地方的第三方扩展集合。
- 开发扩展时的本地文件夹。

管理仓库的步骤：

1. 打开扩展管理器。
2. 点击工具栏中的 **Repos** 按钮。
3. 添加 URL，点击**浏览…**选择本地文件夹，或移除现有条目。接受的值是本地文件夹或 `https://` URL；普通 `http://` 会被拒绝并提示 "Repositories must be a local folder or an https:// URL."。添加或删除条目会立即刷新目录清单。
4. 点击**重置**恢复默认社区仓库。这还会卸载所有已安装的扩展、停止运行中的插件并删除你的自定义仓库；操作前会弹出 **Reset Extensions** 确认框。

## 插件状态持久化

插件状态（例如打开的窗口和设置）会与控件布局数据一起保存在项目文件中。不同项目可以有不同的插件配置。

插件必须主动请求保存自己的状态：Serial Studio 永远不会自行调用 `extensions.saveState`。状态会在插件启动或连接新设备时恢复。如果你关闭 Serial Studio 时某些插件正在运行，下次连接设备或打开文件时它们会再次启动，除非你之前手动停止过它们。

[插件开发](Plugin-Development.md)指南从代码角度介绍了状态持久化 API。

## API 访问

你可以通过 [API 服务器](API-Reference.md)驱动扩展管理器。服务器默认关闭，请先在**首选项 > 常规 > API 与插件**中启用它。通过 TCP 端口 7777 连接，或在支持 gRPC 的构建中通过 [gRPC](gRPC-Server.md) 端口 8888 连接：

| 命令 | 说明 |
|------|------|
| `extensions.list` | 列出所有可用扩展。 |
| `extensions.getInfo` | 获取特定扩展的详情（`extensionId`）。 |
| `extensions.install` | 按索引安装扩展（`addonIndex`）。 |
| `extensions.uninstall` | 按索引卸载扩展（`addonIndex`）。具有破坏性：不可逆地删除扩展文件。传入 `dryRun:true` 可仅预览移除内容而不真正执行。 |
| `extensions.refresh` | 从所有仓库刷新目录清单。 |
| `extensions.saveState` | 将插件状态保存到项目（`pluginId`、`state`）。 |
| `extensions.loadState` | 从项目加载插件状态（`pluginId`）。 |
| `extensions.listRepositories` | 列出仓库 URL。仅限扩展功能。 |
| `extensions.addRepository` | 添加仓库 URL（`url`）。仅限扩展功能。 |
| `extensions.removeRepository` | 按索引移除仓库（`index`）。仅限扩展功能。 |

在未包含仓库管理模块的构建中，这三条仓库命令根本不会被注册。

## 已安装扩展的位置

扩展安装在工作区文件夹下的 `Extensions/` 中，工作区默认是 `Documents/Serial Studio`。要更改该文件夹，请使用**首选项 > 常规**中的**工作区文件夹**。每个扩展都有自己的文件夹，格式为 `<type>/<id>/`：

```text
Documents/Serial Studio/Extensions/
  installed.json
  theme/my-theme/
    info.json
    my-theme.json
    code-editor/my-theme.xml
  plugin/my-plugin/
    info.json
    plugin.py
    run.sh
    run.cmd
```

## 创建扩展

本部分面向扩展作者。如果你只是安装扩展，读到这里就可以了。

### 仓库目录结构

目录名称只是一种约定。一个扩展的类型由它 `info.json` 中的 `type` 字段决定。

```text
my-repo/
  manifest.json
  theme/my-theme/
    info.json
    my-theme.json
    code-editor/my-theme.xml
  plugin/my-plugin/
    info.json
    plugin.py
    run.sh
    run.cmd
  frame-parser/my-parser/
    info.json
    my-parser.js
  project-template/my-template/
    info.json
    my-template.ssproj
  widget/com.example.level-bar/
    info.json
    LevelBar.qml
```

### `manifest.json`

清单文件列出每个扩展 `info.json` 的路径：

```json
{
  "version": 1,
  "repository": "My Extensions",
  "extensions": [
    "theme/my-theme/info.json",
    "plugin/my-plugin/info.json"
  ]
}
```

### `info.json` 格式

每个扩展都有一个包含元数据的 `info.json`：

```json
{
  "id": "my-theme",
  "type": "theme",
  "title": "My Custom Theme",
  "description": "A dark theme with company branding.",
  "author": "Your Name",
  "version": "1.0.0",
  "license": "MIT",
  "category": "Dark",
  "screenshot": "screenshot.png",
  "files": [
    "info.json",
    "my-theme.json",
    "code-editor/my-theme.xml"
  ]
}
```

#### 插件 `info.json`

插件会增加 `entry`、`runtime` 字段，并可选增加 `platforms` 和 `grpc` 字段。

插件在 `platforms` 字段中列出支持的平台，Serial Studio 会选择匹配的条目。它先尝试精确的 `os/arch` 键，然后是覆盖某系统所有架构的 `os/*`，最后是不带系统名的 `*`，并把 `aarch64` 读作 `arm64`、`amd64` 读作 `x86_64`。有效键包括：`darwin/*`（始终为通用二进制）、`linux/x86_64`、`linux/arm64`、`windows/*`、`windows/x86_64`。

完整参考和示例请参见[插件开发](Plugin-Development.md)指南。

#### 控件 `info.json`

控件会增加一个 `widget` 块，声明作用实体范围、QML 入口文件、控件接受的数据类型及其设置。完整参考、数据模型和信任模型请参见[控件扩展开发](Widget-Extension-Development.md)指南。

#### 字段参考

| 字段 | 是否必填 | 说明 |
|------|----------|------|
| `id` | 是 | 唯一标识符（小写字母、连字符；控件示例使用了点号，如 `com.example.level-bar`）。 |
| `type` | 是 | `theme`、`frame-parser`、`project-template`、`widget` 或 `plugin`。 |
| `title` | 是 | 在扩展管理器中显示的名称。 |
| `description` | 是 | 显示在卡片上的简短描述。 |
| `author` | 是 | 作者姓名或组织。 |
| `version` | 是 | 语义化版本字符串（例如 `"1.0.0"`）。 |
| `license` | 否 | 许可证标识符（例如 `"MIT"`）。 |
| `category` | 否 | 用于筛选的分类。 |
| `screenshot` | 否 | 预览图片的相对路径。 |
| `files` | 是 | 要下载/安装的相对文件路径数组。 |
| `entry` | 插件必填 | 脚本或二进制入口文件。 |
| `runtime` | 插件必填 | 解释器命令（例如 `"python3"`）。原生二进制留空。 |
| `terminal` | 插件可选 | 为 `true` 时在系统终端窗口中启动。 |
| `grpc` | 插件可选 | 如果插件使用 gRPC 流（端口 8888）而不是 TCP/JSON，则为 `true`。 |
| `platforms` | 插件可选 | 按平台覆盖 `entry`、`runtime` 和 `files`。 |

### 主题材质与字体排印

如果你只是想用主题而不想写主题，请查看**首选项 > 常规**或本页顶部的快速体验步骤。

Serial Studio 主题扩展（类型 `theme`）是一张 JSON 颜色表：`title`、`translations`、`parameters` 和 `colors`。五个可选部分对它进行扩展（`fonts`、`materials`、`surfaces`、`styles`、`widgets`），`parameters` 还接受一个新键 `icon-pack`。不带这些部分的主题外观与过去完全一样。旧版 Serial Studio 会把同一个文件当作纯颜色主题读取，因此请保持颜色表完整。

```json
{
  "fonts": {
    "engraving": { "family": "DIN Alternate", "scale": 0.9, "capitals": true, "spacing": 0.8 }
  },
  "materials": {
    "panel": { "recipe": "brushed-metal", "color": "#B7BDB7", "grain": 0.6 },
    "frame": { "recipe": "gradient", "top": "#7A8189", "bottom": "#5C636B" },
    "well":  { "recipe": "glass", "top": "#0C0E10", "bottom": "#1C2025" }
  },
  "surfaces": { "dashboard": "frame", "widget": "panel" },
  "widgets": { "led": "lamp", "output": "hardware" }
}
```

| 部分 | 作用 |
|------|------|
| `fonts` | 命名字体角色。`engraving` 用于仪表盘控件标题和控制图例。字体族必须已安装在电脑上；未安装或该字体缺少对应字符字形时，使用界面字体。省略这一部分则保留界面字体。 |
| `materials` | 命名表面材质。`recipe` 可以是 `flat`（`color`）、`gradient`（`top`、`bottom`）、`brushed-metal`（`color`、0 到 1 的 `grain`、0 到 1 的 `shade` 表示从上到下受光、布尔值 `bevel` 表示边缘线）或 `glass`（`top`、`bottom`）。 |
| `surfaces` | 窗口某部分使用哪种材质：`dashboard`（控件背后的区域）和 `widget`（仪表盘控件的主体）。 |
| `styles` | 按控件生效的规则。`instrument.face` 是表盘和条形凹槽的颜色，绘图区除外。`instrument.band-opacity`（0 到 1）是条形控件上报警色带的强度。`instrument.marker` 是条形值刻度的颜色（`"level"` 取条形当前颜色的更深色调）。`caption.active-lift`（例如 1.14）使当前聚焦的仪表盘窗口标题栏顶部更亮；两种状态共用底部颜色。 |
| `widgets` | `"led": "lamp"` 把 LED 面板指示灯画成面板灯。标准输出按钮画成面板按钮；`"output": "plain"` 保持扁平按钮。`"toolbutton": "flat"` 让选中状态的控件工具栏按钮使用工具栏的选中填充色，替代标准按下态按钮。`"plot": "frameless"` 隐藏绘图区周围的边框线。 |
| `parameters` | 除了 `code-editor-theme` 和 `start-icon`，可选的 `"icon-pack"` 指定与该主题搭配最佳的随附图标包（`fluent`、`glass`、`outline`）。它只在用户的图标包偏好设为*跟随主题*时生效；本构建未随附的名称会回退到标准图标集。主题本身不携带任何图标图案。 |

主题是纯数据。它只能选择 Serial Studio 已有的材质配方，不能加载文件或运行任何代码。如果它使用了 Serial Studio 不认识的名称，该名称会被跳过并在日志中给出警告。

### 托管

在 GitHub 上创建仓库，分享清单文件的原始 URL：

```text
https://raw.githubusercontent.com/your-org/extensions/main/manifest.json
```

对于本地文件夹，点击扩展管理器工具栏中的 **Repos**（扩展功能），然后点击**浏览…**选择包含 `manifest.json` 的文件夹。任何 Web 服务器也都可以，只要它通过 HTTPS 提供服务（普通 `http://` URL 会被拒绝），且 `files` 中的相对路径会相对于 `info.json` 的 URL 解析。
