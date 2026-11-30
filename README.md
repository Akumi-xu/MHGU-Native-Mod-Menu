# MHGU 原版菜单开关 · MHGU Native Mod Menu

| 平台 · Platform | 验证环境 · Verified environment | 下载 · Downloads |
| --- | --- | --- |
| Windows **v0.5.1-Recomp** | Recomp 0.18.1 · Forge 2.0.0 · MHGU 1.4.0 | [安装包 · Installer](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.1-Recomp/MHGU-Native-Mod-Menu-v0.5.1-Recomp.zip) · [源码包 · Source](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.1-Recomp/MHGU-Native-Mod-Menu-v0.5.1-Recomp-source.zip) · [发布页 · Release](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/tag/v0.5.1-Recomp) |
| Android **v0.5.2-Recomp** · 预览版 / Preview | Recomp 0.20.9 · Forge 2.0.0 · MHGU 1.4.0 | [安装包 · Installer](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.2-Recomp/MHGU-Native-Mod-Menu-Android-v0.5.2-Recomp.zip) · [源码包 · Source](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.2-Recomp/MHGU-Native-Mod-Menu-v0.5.2-Recomp-source.zip) · [发布页 · Release](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/tag/v0.5.2-Recomp) |

## 使用 · Usage

安装后，按 `+` 打开原版菜单并翻到第 3 页。A 切换支持的项目，X 进入带 `[X]` 的参数页，左右调整。菜单识别已加载且支持对应接口的 MOD，参数由各插件应用和保存。

After installation, press `+` and go to page 3 of the native menu. Press A to toggle a supported entry and X to open settings marked `[X]`. Use left and right to adjust values. Compatible loaded mods supply the entries and apply and save their own settings.

### Windows

退出游戏，把安装包里的 `mods` 和 `engine_modules` 合并到 Recomp 目录，并在 `engine_modules/enabled.txt` 另起一行加入 `gu_native_cheat_menu`。Windows 版提供原版金手指开关及 Attack Damage Display v0.5 适配。离线单人菜单及 NRO 重定位已验证。卸载时退出游戏，移出菜单 MOD 与对应模块目录，删除启用行。

Exit the game, merge the installer's `mods` and `engine_modules` into the Recomp directory and add `gu_native_cheat_menu` on its own line in `engine_modules/enabled.txt`. The Windows version includes the native cheat submenu and adapter for Attack Damage Display v0.5. Verified with an offline menu test and NRO relocation checks. To uninstall, exit the game, remove the menu mod and engine module folders and delete the enable line.

### Android

退出游戏，从 Recomp 设置的「Android」页查看文件目录。把 `MHGU_Native_Mod_Menu` 放进该目录的 `mods/`，或用 Recomp 导入该文件夹。实测设备的目录是 `/sdcard/MHGU/mods/`。卸载时退出游戏并移出该 MOD 文件夹。

Retroid Pocket 5（Android 13）离线村庄已验证自动识别、太刀参数保存及重启读回、兼容血条版本开关状态。血条战斗渲染与联机未验证。此预览版没有原版金手指子菜单和显伤 v0.5 专用适配，旧插件也需提供对应菜单接口才能出现。

Exit the game and check its files directory in the Android tab of the Recomp settings. Put `MHGU_Native_Mod_Menu` in that directory's `mods/` folder or import it through Recomp. The test device used `/sdcard/MHGU/mods/`. To uninstall, exit the game and remove the mod folder.

Offline village testing on a Retroid Pocket 5 (Android 13) covered discovery, saving and reloading a Long Sword setting after restart, and toggling the state of a compatible HP overlay. In-hunt HP rendering and multiplayer were outside this test. The preview lacks the native cheat submenu and damage display v0.5 adapter. Older plugins need a compatible menu API to appear.

## 构建 · Build

需要 Python 3 和 ARM GNU Toolchain。Windows 构建额外需要 Windows x64 MinGW GCC。可将编译器加入 PATH，或设置 `ARM_CC` 和 `MHGU_HOST_CC`。要复现 Windows 发布附件，请使用 `v0.5.1-Recomp` 标签的源码。

Requires Python 3 and the ARM GNU Toolchain. Windows also requires an x64 MinGW GCC. Add the compilers to PATH or set `ARM_CC` and `MHGU_HOST_CC`. Build from the `v0.5.1-Recomp` tag to reproduce the published Windows release.

```powershell
python 01_plugins/native_mod_menu/build.py --android
python 01_plugins/native_mod_menu/build.py
```

[详细说明与插件接口 · Detailed documentation and plugin API](01_plugins/native_mod_menu/README.md)

感谢 MHGU Recomp 和 Forge。开发与验证使用了 Codex 辅助。  
Thanks to MHGU Recomp and Forge. Codex assisted with development and verification.
