# Windows 安装指南

## 概述

你的开发板通过 USB 线连接，电脑运行 Windows。MSI 安装程序是标准安装方式；如果不确定该选哪个，就用它。便携版 ZIP 无需安装或管理员权限即可运行。商店版（Store）安装时不会弹出提权提示，并通过 Microsoft Store 更新。

| 渠道 | 文件名 / 来源 | 适用场景 |
|------|---------------|----------|
| MSI 安装程序 | `Serial-Studio-Pro-<version>-Windows.msi` | 标准安装，附带开始菜单快捷方式 |
| 便携版 ZIP | `Serial-Studio-Pro-<version>-Windows-Portable.zip` | 免安装、无需管理员权限运行 |
| Microsoft Store | 商店页面（无下载文件） | 通过 Microsoft Store 自动更新 |

`<version>` 是发布版本号，例如 `4.2.1`。MSI 和 ZIP 可从 [releases 页面](https://github.com/Serial-Studio/Serial-Studio/releases/latest) 的 **Assets** 中下载。这三种构建均为 64 位（x64），没有 32 位或 ARM64 构建。商店包要求 Windows 10 1809 或更高版本。

这些构建源自 Serial Studio 上游发行包。SerialAgent 是完全遵循 GPLv3 的开源发行版，按开源路线图逐步实现各项扩展功能。

## MSI 安装程序

1. 在 [releases 页面](https://github.com/Serial-Studio/Serial-Studio/releases/latest) 打开 **Assets**，下载以 `-Windows.msi` 结尾的文件。
2. 双击该文件并按安装向导操作。
3. 如果 Windows 弹出蓝色的“Windows 已保护你的电脑”对话框（SmartScreen，针对其不认识的下载安装程序），点击 **More info（更多信息）**，然后点击 **Run anyway（仍要运行）**。
4. 按 Windows 键，输入 `Serial Studio Pro` 并按回车，主窗口即会打开。

安装程序会将应用放到 `C:\Program Files\Serial Studio Pro` 下，并直接在开始菜单中添加 **Serial Studio Pro** 快捷方式。安装更新的 MSI 时，会原地升级现有安装。卸载请前往 **设置 → 应用 → 安装的应用**。

如需不使用向导进行部署，可运行 `msiexec /i Serial-Studio-Pro-<version>-Windows.msi /qn /norestart` 进行安装，并使用相同文件加 `msiexec /x` 卸载。这两条命令均经过发布 CI 测试。

## 便携版 ZIP

右键点击 `Serial-Studio-Pro-<version>-Windows-Portable.zip`，选择 **全部解压**，将文件夹放到任意位置（U 盘也可以）。要启动应用，双击根目录下的 `Serial Studio Pro.bat`。此处 Windows 也可能弹出“Windows 已保护你的电脑”对话框，若出现，按 MSI 安装程序中的 SmartScreen 步骤处理。

```text
Serial Studio Pro.bat                launcher: double-click this
License.rtf                          license text
Serial-Studio-Pro-v<version>\
  bin\Serial-Studio-Pro.exe          the application
  bin\ss-config.json                 package stamp used by the update check
  (everything else)                  Qt runtime
```

解压不需要管理员权限，也不会在文件夹之外写入任何内容。运行应用则会在文件夹之外写入数据。设置和激活信息通过 `QSettings` 存储，在 Windows 上即当前 Windows 用户的注册表。因此，把文件夹复制到另一台电脑后，它以未激活状态启动，需要在那台电脑上重新激活。

如果删除该文件夹，程序即被卸载，但其设置仍保留在注册表中。复制文件夹只会复制程序，不会复制激活状态。

## Microsoft Store

通过 Microsoft Store 安装商店版应用。它是同一个应用程序，打包为 MSIX。Windows 安装它时不会弹出提权提示，并通过商店保持更新。卸载方式与其他商店应用相同。

## 首次启动

### 应用无法启动

如果在全新的 Windows 系统上，Serial Studio 的 MSI 或 ZIP 构建一启动就立即关闭，请安装 [Microsoft Visual C++ 可再发行组件包（64 位）](https://aka.ms/vs/17/release/vc_redist.x64.exe)，然后再次启动。

### 没有出现 COM 端口

插上开发板，右键点击“开始”，打开 **设备管理器**，查看 **端口（COM 和 LPT）**。正常工作的开发板会显示为类似 `USB Serial Device (COM3)` 的条目，你在串口工具中选择的就是这个 COM 号。直接使用 USB 通信的开发板（如 Leonardo 或 Pico）通常会自动出现。如果找不到开发板，或者它位于 **其他设备** 下并带有黄色警告图标，请为其 USB 转串口芯片安装驱动：

- [CH340](http://www.wch-ic.com/downloads/CH341SER_EXE.html)：许多 Arduino 兼容板和 ESP32 开发板使用。
- [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers)：许多 ESP32 开发板使用。
- [FTDI](https://ftdichip.com/drivers/vcp-drivers/)：FTDI 适配器和部分原装 Arduino 开发板使用。

通常可以在开发板本身或其商品页面找到芯片型号。如果不知道型号，可搜索开发板名称加“USB 串口驱动”，或依次尝试 CP210x 和 CH340。端口出现后，继续阅读 [快速上手](Getting-Started.md)。若之后仍存在连接问题，请参阅 [故障排除](Troubleshooting.md)。

## 更新

应用在启动时检查新版本，提供的更新取决于安装方式。MSI 安装会提示新的 MSI；便携版安装会提示新的 ZIP，下载后解压到旧文件夹旁边即可；商店版通过商店更新。你可以在 **设置 → 启动 → 更新与资讯 → 自动检查更新**（默认开启）中开关该检查，关于对话框中也有 **检查更新** 按钮。

应用会从 `bin\ss-config.json` 读取包类型，其中 `"packageType"` 为 `msi`、`portable` 或 `msix`。如果该标记缺失、不可读或无法识别，它会检查商店包标识（`msix`）。若仍失败，则不设置包类型，更新程序使用通用的 Windows 入口。

## 另请参阅

- [快速上手](Getting-Started.md)：各平台的首次连接演练。
- [故障排除](Troubleshooting.md)：常见连接与解析问题的修复方法。
- [Linux 安装指南](Linux-Installation.md)：适用于 Linux 的相同步骤。
- [命令行界面](Command-Line-Interface.md)：无界面（headless）运行。
