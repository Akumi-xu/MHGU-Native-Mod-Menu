## [当前源码 / Current source · v0.5.4-Relink](relink/BUILD.md)

`native-menu` · [源码 / Code](relink/01_plugins/native_mod_menu/src/menu.c) · [构建说明 / Build guide](relink/BUILD.md)

本次更新仅同步 Relink 正式版源码和构建资料。安装包与 Release 保持原样，下方既有下载对应各自标注的版本。构建所需的游戏资源、工具链和私有输入请在本地准备。

This update adds the current Relink source and build notes only. Existing packages and releases retain their listed versions. Supply the required game assets, toolchain and private inputs locally.

---

# 原版菜单 MOD 开关 / Native Mod Menu · v0.5.4-Recomp

[下载 / Download](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.4-Recomp/MHGU-Native-Mod-Menu-v0.5.4-Recomp.zip) · [发布页 / Release](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/tag/v0.5.4-Recomp)

新增 Windows Recomp 0.23.4 桥接支持，允许 SDK 已接管的已知暂停菜单更新入口。仍检查模块 API 1、导出和显伤 v0.5 特征。版本名单为 0.18.1、0.21.1、0.21.7、0.22.2、0.23.4。Android 预览版保持不变。

Adds the Windows 0.23.4 bridge and supports the known SDK pause-menu update hook. Module API 1, export and damage-display v0.5 checks remain. Supported host versions are 0.18.1, 0.21.1, 0.21.7, 0.22.2 and 0.23.4. The Android preview is unchanged.

## 安装与使用 / Installation and use

Windows 版。退出游戏，将 mods 和 engine_modules 合并到 Recomp 根目录。在 engine_modules/enabled.txt 单独一行写入 gu_native_cheat_menu，只保留一次。升级时同时替换 NRO 和 DLL。按 + 翻到第 3 页，A 切换，X 打开支持的参数页，左右调整。只显示有兼容接口的 MOD。卸载时退出游戏，移除该 MOD、模块目录及启用行。

Windows only. Close the game, merge mods and engine_modules into the Recomp root and add gu_native_cheat_menu once on its own line in engine_modules/enabled.txt. Update both the NRO and DLL. Open + page 3, press A to toggle supported mods, X for available settings and left/right to adjust. To uninstall, close the game and remove both folders for this mod and its enable line.

## 验证 / Testing

Windows Recomp 0.23.4 · Forge 2.0.0 · MHGU 1.4.0 · 60 fps

43 个 MOD 混装进村，桥接就绪，第 3 页出现 MOD 和金手指开关。未重新逐项测试所有插件参数。

With 43 mods installed the bridge initialized and page 3 showed mod and cheat controls in town. Individual settings were not exhaustively retested.

仅单人验证，未测试本版联机或 Android。

Single-player only. Multiplayer and Android were not tested for this release.

[Android 预览版 / Android preview](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/tag/v0.5.2-Recomp)

### Android

退出游戏，从 Recomp 设置的「Android」页查看文件目录。把 `MHGU_Native_Mod_Menu` 放进该目录的 `mods/`，或用 Recomp 导入该文件夹。实测设备的目录是 `/sdcard/MHGU/mods/`。卸载时退出游戏并移出该 MOD 文件夹。

Retroid Pocket 5（Android 13）离线村庄已验证自动识别、太刀参数保存及重启读回、兼容血条版本开关状态。血条战斗渲染与联机未验证。此预览版没有原版金手指子菜单和显伤 v0.5 专用适配，旧插件也需提供对应菜单接口才能出现。

Exit the game and check its files directory in the Android tab of the Recomp settings. Put `MHGU_Native_Mod_Menu` in that directory's `mods/` folder or import it through Recomp. The test device used `/sdcard/MHGU/mods/`. To uninstall, exit the game and remove the mod folder.

Offline village testing on a Retroid Pocket 5 (Android 13) covered discovery, saving and reloading a Long Sword setting after restart, and toggling the state of a compatible HP overlay. In-hunt HP rendering and multiplayer were outside this test. The preview lacks the native cheat submenu and damage display v0.5 adapter. Older plugins need a compatible menu API to appear.

## 构建 · Build

需要 Python 3 和 ARM GNU Toolchain。Windows 构建额外需要 Windows x64 MinGW GCC。可将编译器加入 PATH，或设置 `ARM_CC` 和 `MHGU_HOST_CC`。要复现 Windows 发布附件，请使用 `v0.5.4-Recomp` 标签的源码。

Requires Python 3 and the ARM GNU Toolchain. Windows also requires an x64 MinGW GCC. Add the compilers to PATH or set `ARM_CC` and `MHGU_HOST_CC`. Build from the `v0.5.4-Recomp` tag to reproduce the published Windows release.

```powershell
python 01_plugins/native_mod_menu/build.py --android
python 01_plugins/native_mod_menu/build.py
```

[详细说明与插件接口 · Detailed documentation and plugin API](01_plugins/native_mod_menu/README.md)

感谢 MHGU Recomp 和 Forge。开发与验证使用了 Codex 辅助。  
Thanks to MHGU Recomp and Forge. Codex assisted with development and verification.
