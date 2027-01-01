# 数据集标识模型

你的开发板打印 `25.3,1013.2,42`。SerialAgent 把这行数据拆成三个值，并分别显示为一个数据集。第一个的 `index = 1`，第二个 `index = 2`，第三个 `index = 3`。大多数项目只需要这些，项目编辑器会自动为你设置。

本页其余内容只在你编写转换脚本或调用 API 时才有用。在这种情况下，如果把 `datasetId` 和 `uniqueId` 混淆，你会读到错误的数据集，或者什么都读不到。下面是一个通过稳定 ID 读取数据集的转换脚本：

```js
var t = datasetGetRaw(4137);
```

## 标识符

数据集位于分组内，分组位于数据源内。三个标识符 `sourceId`、`groupId` 和 `datasetId` 按位置定位数据集。另外三个（`index`、`uniqueId` 和 `alias`）各有其他用途。

### `index`

对于普通看板，`index` 是你唯一需要设置的标识符。它是数据集的值在解析后帧中的 1 起始位置，因此对于 `25.3,1013.2,42`，三个数据集的索引分别为 `index = 1`、`2` 和 `3`。计数从 1 开始，因为 `0` 不是有效的帧位置。如果数据集的 `index` 为 0、负数或大于解析后帧中的字段数，该数据集会被跳过并保持上一次的值。

要修改它，请在项目编辑器中选中该数据集并编辑其索引。多个数据集可以共享同一个 `index`，这样你就能以不同方式呈现同一个原始值。`index` 与 `datasetId` 无关，两者通常不同。

帧过短绝不会清除数据集或使其报错，只会停止更新。如果某个控件一直卡住不动而其他控件在更新，说明它的 `index` 超出了帧的末尾。

### `sourceId`

`sourceId` 是数据集所读取数据源的 0 起始索引。在单数据源项目中，唯一的数据源是 `0`。多数据源项目（扩展功能）按数据源添加的顺序将其编号为 `0`、`1`、`2`……

### `groupId`

`groupId` 是分组在项目中的位置索引：第一个分组为 `0`，第二个为 `1`，依此类推。每次添加、删除或重新排序分组时它都会重新编号，因此不是稳定的标识。分组还有一个在重排后保持不变的 `uniqueId`（见 `uniqueId`），而 `project.group.get` 两种值都接受。

### `datasetId`

`datasetId` 是数据集在分组内的槽位。拥有三个数据集的分组具有 `datasetId = 0, 1, 2`。删除第一个数据集后，你之前缓存为 `datasetId` 1 的压力数据集现在变为 0，因此每次变更后都要从 API 重新获取。

调用修改项目的 API（更新、删除）时，你要把 `datasetId` 连同 `groupId` 一起传入。连接到 API 服务器（默认关闭；在 **偏好设置 > 常规 > API 与插件** 下启用，端口 7777）并发送 JSON，后跟一个换行符。传输方式见 [API 参考](API-Reference.md)：

```json
{
  "method": "project.dataset.update",
  "params": { "groupId": 5, "datasetId": 0, "title": "Pressure" }
}
```

`project.dataset.update` 直接在 `params` 中接收 `groupId`、`datasetId` 和要修改的字段，而不是放在 `options` 对象里。

### `uniqueId`

数据集在创建、复制或导入时会从项目级计数器获得 `uniqueId`，该值保存在项目文件中。重新排序、重命名或在数据源之间移动数据集都绝不会改变它。把它当作不透明值对待：你无法从它推算出 `(sourceId, groupId, datasetId)`，也无法预测下一个值。旧版本保存的项目会在加载时一次性补齐这些 ID。

复制或剪贴板粘贴的数据集会获得新的 `uniqueId`，因此你仍然可以区分原数据集和副本。

转换脚本和[变量](Variables.md)表使用 `uniqueId`，因为它们需要一个跨数据源稳定的键。在 `dashboard.getData` 响应中，每个数据集都列有其 `uniqueId`。系统表（`__datasets__`）用它来表示 `raw:<uniqueId>` 变量（解析后的原始值）和 `final:<uniqueId>` 变量（经过数据集[转换](Dataset-Transforms.md)后的值）。

### `alias`

`alias` 是你在项目编辑器数据集表单的 **脚本别名（Script Alias）** 字段中设置的可选名称。默认留空，且必须在整个项目中唯一。六个月后，`datasetGetRaw(4137)` 不会告诉你任何信息，而 `datasetGetRaw("ATAM1-CH1")` 会。字符串参数始终是别名，数字始终是 `uniqueId`，两者绝不会相互强制转换。转换脚本和帧解析器脚本在任何接受 `uniqueId` 的地方都接受别名。`datasetGetRaw("ATAM1-CH1")` 和 `datasetGetFinal("ATAM1-CH1")` 按别名查找，`__datasets__` 表也在数字变量旁边提供 `raw:<alias>` 和 `final:<alias>` 变量。`uniqueId` 仍然是已存储交叉引用所指向的持久化标识。

如果你输入了重复的别名，它会在你停止输入 800 ms 后被清除，并由编辑器报告。纯数字别名（如 `123`）会触发警告，因为带引号的 `"123"` 仍按别名查找，而不是查找 `uniqueId` 123。

在项目编辑器树右键菜单中有一个 **从标题生成别名（Seed Aliases from Titles）** 操作。它会用数据集标题填充所有空别名并去重，已有别名保持不变。

## 工作区引用：“groupId”在那里是分组 `uniqueId`

工作区控件引用在 JSON 键 `groupId` 下存储分组的 `uniqueId`。因此当你读取工作区数据（`project.workspace.get`）并看到一个远大于分组数量的 "groupId" 时，你看到的是分组的 `uniqueId`，而不是位置索引。这些值与数据集 `uniqueId` 来自同一个计数器，所以 `groupId` 大于分组数量是正常的。如果把它传给使用位置 ID 的命令（`project.group.update`、`project.dataset.update`、`project.dataset.delete`），它会命中错误的分组或失败。请先用 `project.group.get` 和 `uniqueId` 解析它。

工作区 ID 是独立的号段。概览（Overview）为 `1000`，全部数据（All Data）为 `1001`。按分组自动生成的看板从 `1002` 开始，按文件夹自动生成的看板从 `3000` 开始，用户看板从 `5000` 开始。

## 各 ID 的使用位置

| ID          | 使用方                                                                       |
|-------------|-------------------------------------------------------------------------------|
| `sourceId`  | `project.source.update`、`project.source.setFrameParserCode`（多数据源：扩展功能） |
| `groupId`   | `project.group.update`、`project.dataset.update`、`project.dataset.delete`    |
| `datasetId` | `project.dataset.update`、`project.dataset.setOptions`、`project.dataset.delete` |
| `index`     | 将解析器返回数组的每个槽位映射到数据集                    |
| `uniqueId`  | `dashboard.getData`、`dashboard.tailFrames`、`datasetGetRaw`、`datasetGetFinal`、`raw:<uniqueId>`、`final:<uniqueId>` |
| `alias`     | `datasetGetRaw("name")`、`datasetGetFinal("name")`、`raw:<alias>`、`final:<alias>` |

## 经验法则

> **修改用 `(groupId, datasetId)`。读取用 `uniqueId` 或别名。选帧内值用 `index`。**

## 另请参阅

- [项目编辑器](Project-Editor.md)：创建数据集、分组和数据源以及它们 ID 来源的地方。
- [帧解析器脚本](Frame-Parser.md)：从帧中取出值并按 `index` 分配给数据集的解析器。
- [数据集值转换](Dataset-Transforms.md)：按 `uniqueId` 读写变量的逐数据集脚本。
- [API 参考](API-Reference.md)：暴露按 `(groupId, datasetId)` 进行增删改、按 `uniqueId` 进行实时读取的 JSON-RPC 接口。
