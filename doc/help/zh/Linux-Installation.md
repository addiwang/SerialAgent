# Linux 安装

## 概述

你已经下载了一个文件，终端也准备就绪。不确定该选哪一个？直接选 AppImage：一次 `chmod`、一条命令，无需 root 权限。

```bash
cd ~/Downloads
chmod +x Serial-Studio-Pro-*-Linux-x64.AppImage
./Serial-Studio-Pro-*-Linux-x64.AppImage
```

提示 `No such file`？运行 `uname -m`：`x86_64` 对应 `x64`，`aarch64` 对应 `arm64`（适用于树莓派）。把本页所有文件名中的 `x64` 换成 `arm64` 即可。`*` 是匹配版本号的通配符，因此请先删除旧版本的下载文件。

随后主窗口会打开。要查看 Arduino 通过 `Serial.println` 输出的数值，请按[入门指南](Getting-Started.md)操作。

本页的命令都在文件下载后所在的文件夹中运行，通常是 `~/Downloads`。

如果之后打开串口时报“permission denied”（权限被拒绝），请参阅串口权限一节。

各格式的发布文件：

| 格式     | 文件名                                       | 适用场景 |
|----------|----------------------------------------------|----------|
| AppImage | `Serial-Studio-Pro-<version>-Linux-<arch>.AppImage` | 任何主流桌面发行版（Ubuntu、Fedora、Debian、Arch 等），无需 root 权限 |
| DEB      | `Serial-Studio-Pro-<version>-Linux-<arch>.deb`      | Debian、Ubuntu、Mint 及其衍生发行版 |
| RPM      | `Serial-Studio-Pro-<version>-Linux-<arch>.rpm`      | Fedora、RHEL、openSUSE 及其衍生发行版 |

这三种格式都可以在[发布页面](https://github.com/Serial-Studio/Serial-Studio/releases/latest)找到 x86_64（`x64`）和 ARM64（`arm64`）版本，包含的应用程序相同。软件包可在 Debian 10、RHEL 8 或更新版本上运行（见受支持的发行版一节）。

发布页的安装包采用 Serial Studio Pro 构建命名，因此文件名中带有 Pro，安装后的二进制文件为 `serial-studio-pro`。GPL-3.0 开源版本可从源码编译（见[入门指南](Getting-Started.md)），也可以通过 Flathub 安装：`flatpak install flathub com.serial_studio.Serial-Studio`（[Flathub 软件包](https://flathub.org/apps/com.serial_studio.Serial-Studio)），其签名和更新遵循 Flatpak 自身的机制。部分扩展功能在 SerialAgent 中按开源路线图逐步实现。

## RPM（Fedora、RHEL、openSUSE）

`rpm`、`dnf` 和 `zypper` 会校验独立 `.rpm` 文件的头部签名。在首次安装前，先导入一次下文“签名密钥”一节给出的发布密钥文件：

```bash
sudo rpm --import https://serial-studio.com/gpg-key.asc
```

校验下载的文件：

```bash
rpm -K Serial-Studio-Pro-*-Linux-x64.rpm
```

预期输出：

```text
Serial-Studio-Pro-<version>-Linux-x64.rpm: digests signatures OK
```

如果输出中没有 `OK`，请勿安装：重新下载文件并再次校验。

使用包管理器安装，以便自动解决依赖关系：

```bash
sudo dnf install ./Serial-Studio-Pro-*-Linux-x64.rpm     # Fedora, RHEL
sudo zypper install ./Serial-Studio-Pro-*-Linux-x64.rpm  # openSUSE
```

卸载命令为 `sudo dnf remove serial-studio-pro` 或 `sudo zypper remove serial-studio-pro`。启动时，在应用菜单中打开 **Serial Studio Pro**，或运行 `serial-studio-pro`。

## DEB（Debian、Ubuntu、Mint）

```bash
sudo apt install ./Serial-Studio-Pro-*-Linux-x64.deb
```

开头的 `./` 很重要：它告诉 `apt` 安装本地文件，而不是在已配置的软件源中搜索。卸载命令为 `sudo apt remove serial-studio-pro`。

启动时，在应用菜单中打开 **Serial Studio Pro**，或运行 `serial-studio-pro`。

`.deb` 带有内嵌的来源签名，而 `apt` 和 `dpkg` 会忽略它。你不需要做任何额外操作；审计工具所需的详细信息见签名密钥一节。

## AppImage

AppImage 无需安装即可运行：按概述一节的命令运行即可。

如果程序打印了提及 FUSE 或 `libfuse.so.2` 的信息后退出，说明系统缺少 `libfuse2`（Ubuntu 22.04 及更新版本不再默认附带；执行 `sudo apt install libfuse2` 即可修复）。AppImage 也可以不依赖 FUSE，通过自解压方式运行，解压目录为 `./squashfs-root`：

```bash
./Serial-Studio-Pro-*-Linux-x64.AppImage --appimage-extract
./squashfs-root/AppRun
```

如果不想保留额外的文件夹，可以设置 `APPIMAGE_EXTRACT_AND_RUN=1`，让运行时每次启动时解压到临时位置：

```bash
APPIMAGE_EXTRACT_AND_RUN=1 ./Serial-Studio-Pro-*-Linux-x64.AppImage
```

AppImage 内嵌了发布密钥的 GPG 签名。`--appimage-signature` 只会打印该签名，不会执行验证：

```bash
./Serial-Studio-Pro-*-Linux-x64.AppImage --appimage-signature
```

## 串口权限

适配器已插好，端口显示为 `/dev/ttyACM0` 或 `/dev/ttyUSB0`，但打开时报“permission denied”。Linux 默认你无意与硬件通信，除非你加入了允许访问串口的用户组：你的用户尚未加入 `dialout` 组（基于 Arch 的系统上为 `uucp` 组）。

用 `ls /dev/ttyACM* /dev/ttyUSB*` 确认端口，然后把自己加入该组：

```bash
sudo usermod -a -G dialout $USER
```

注销并重新登录（或重启），然后用 `groups` 检查：列表中应包含 `dialout`。

## 受支持的发行版

Serial Studio 可在 Debian 10、RHEL 8、Rocky Linux 8 或更新版本上运行，支持 x86_64 和 ARM64 架构。不支持基于 Musl 的系统（如 Alpine）。每次发布都会在 RHEL 8 / Rocky Linux 8 和 Debian 10 上进行冒烟测试。

每个安装包都自带 glibc，并通过它启动 Serial Studio，因此系统上的 glibc 版本没有影响。由 Serial Studio 启动的外部程序（例如通过 Process 驱动启动的进程）仍然使用系统自身的库。

错误 `version 'GLIBC_2.34' not found`：说明你使用的是 4.0.3 或更早的发布版本，该版本依赖宿主机的 glibc。请下载最新发布版本。

## 签名密钥

可选步骤：安装前不必检查密钥。RPM、DEB 和 AppImage 下载文件都使用 Serial Studio 发布密钥签名。`.deb` 的签名位于 `debsigs` 的 `_gpgorigin` 成员中，可用 `debsig-verify` 校验：

| 字段        | 值 |
|-------------|-------|
| 所有者      | Alex Spataru \<alex@serial-studio.com\> |
| 类型        | RSA 4096 |
| 指纹        | `3303 D913 F9F1 2D5F 2BC3 9852 EBB9 68D7 47D1 1692` |
| 下载地址    | [https://serial-studio.com/gpg-key.asc](https://serial-studio.com/gpg-key.asc) |

检查下载的密钥是否正确：

```bash
curl -O https://serial-studio.com/gpg-key.asc
gpg --show-keys --fingerprint gpg-key.asc
```

输出中必须显示上面列出的指纹。

## 另请参阅

- [入门指南](Getting-Started.md)：适用于所有平台的首次连接操作指引。
- [故障排除](Troubleshooting.md)：常见连接与解析问题的修复方法。
