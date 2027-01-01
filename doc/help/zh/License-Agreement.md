# 许可证协议

Serial Studio 采用双许可证模式，以平衡开源协作与商业可持续性。本页说明两种许可证类型、各自允许的范围，以及在哪里可以找到完整法律文本。SerialAgent 为完全基于 GPLv3 的开源版本。

## 双许可证

### GNU General Public License v3.0（GPLv3）

GPLv3 涵盖 SPDX 头部包含 `GPL-3.0-or-later` 的每个文件。只包含这些文件的构建（默认构建配置）是 GPLv3 软件，可用于任何用途，包括商业使用。分发此类构建需要兼容 GPL 的依赖项，包括兼容 GPL 的 Qt 版本。

在 GPLv3 下，你可以自由使用、研究、修改和再分发 Serial Studio，但任何衍生作品也必须以 GPLv3 发布。不提供任何担保。

完整文本：`LICENSES/GPL-3.0-or-later.txt`
参考：<https://www.gnu.org/licenses/gpl-3.0.html>

### Serial Studio Commercial License（Serial Studio 商业许可证）

商业许可证涵盖 Pro 模块源代码以及包含 Pro 模块的构建；官方预编译二进制文件由 EULA 管辖。超出 14 天试用期后，以下情形需要商业许可证：

- 在任何环境中使用 Pro 功能。
- 再分发官方构建。
- 访问 Pro 专属功能（MQTT、Modbus、CAN Bus、MDF4 导出、3D 可视化以及许可子系统）。

商业许可证在 <https://serial-studio.com> 按用户或席位出售。它允许你在专有项目中使用 Serial Studio，而无义务公开项目的源代码。包含优先支持。

完整文本：`LICENSES/LicenseRef-SerialStudio-Commercial.txt`

### 完整许可协议

项目根目录下的 `LICENSE.md` 指向完整法律文件：

- GPL 构建对应 `LICENSES/GPL-3.0-or-later.txt`。
- Pro 模块源代码对应 `LICENSES/LicenseRef-SerialStudio-Commercial.txt`。
- 官方二进制文件（包括每次发布的 14 天试用期）对应 `EULA.md`。
- 名称和徽标政策对应 `TRADEMARKS.md`。
- 贡献者许可协议（CLA）对应 `CONTRIBUTING.md`。

## 你可以做什么

- 根据 GPLv3 条款，将 GPL 版本用于任何用途，包括商业使用。
- 在 14 天试用期内评估官方二进制文件，所有功能均已解锁。试用期结束后，它们需要许可证才能连接设备。
- 根据 GPLv3 修改和再分发源代码。
- 持有有效商业许可证时，在商业用途上使用 Pro 版本。
- 根据 CLA 条款贡献代码。

## 你不可以做什么

- 在没有 Pro 许可证的情况下将官方二进制文件用于商业用途。
- 移除或绕过许可证检查或激活机制。
- 未经书面授权再分发 Pro 二进制文件。
- 将 Pro 模块包含进或链接进 GPL 构建。
- 在没有商业许可证或有效试用期的情况下使用 Pro 功能。

## 贡献者许可协议（CLA）

所有贡献者在拉取请求（pull request）合并之前都需要签署 CLA。CLA：

- 授予维护者权利，使其可以同时按 GPLv3 和商业许可证对你的贡献进行授权。
- 确认你拥有对自己贡献的法律权利。
- 允许你的代码同时出现在开源构建和专有构建中。

## 功能对比

有关各许可证层级可用功能的明细，请参阅 Pro 与免费版对比。

## 许可证文件

- `LICENSE.md`：双许可证结构概述。
- `LICENSES/GPL-3.0-or-later.txt`：GPLv3 许可证文本。
- `LICENSES/LicenseRef-SerialStudio-Commercial.txt`：商业源代码许可证条款。
- `EULA.md`：官方二进制文件的最终用户许可协议。
- `TRADEMARKS.md`：商标政策。

有关商业许可或法律问题，请联系版权持有人 Alex Spataru：alex@serial-studio.com。

## 另请参阅

- Pro 与免费版对比：详细功能对比。
- 获取 Pro 许可证：通过贡献代码免费获取使用权限。
- 支持 Serial Studio：其他帮助项目的方式。
