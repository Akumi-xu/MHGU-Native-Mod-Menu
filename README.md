# MHGU 原版菜单开关 · MHGU Native Mod Menu

**v0.5.1-Recomp** · Windows Recomp 0.18.1 / Forge 2.0.0 / MHGU 1.4.0

[安装包 · Installer](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.1-Recomp/MHGU-Native-Mod-Menu-v0.5.1-Recomp.zip) · [源码包 · Source](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/download/v0.5.1-Recomp/MHGU-Native-Mod-Menu-v0.5.1-Recomp-source.zip) · [发布页 · Release](https://github.com/Akumi-xu/MHGU-Native-Mod-Menu/releases/tag/v0.5.1-Recomp)

## 中文

退出游戏，把包内 `mods` 和 `engine_modules` 合并到 Recomp 目录。在 `engine_modules/enabled.txt` 新增一行 `gu_native_cheat_menu`，保留已有项。重新启动后按 `+` 打开原版菜单并翻到第 3 页。按 A 开关，按 X 调带 `[X]` 的项目。开关和参数由已加载且兼容的 MOD 提供。显伤适配 Attack Damage Display v0.5。

卸载时退出游戏，移出 `mods/MHGU_Native_Mod_Menu`，删除引擎模块启用行并移出对应引擎模块目录。验证覆盖 Windows 的离线单人菜单和 NRO 重定位检查。详细配置见[菜单说明](01_plugins/native_mod_menu/README.md)。

## English

Exit the game. Merge the archive's `mods` and `engine_modules` folders into the Recomp directory. Add `gu_native_cheat_menu` on its own line in `engine_modules/enabled.txt` and keep existing entries. Restart, press `+` to open the native menu, and go to page 3. Press A to toggle a mod and X to configure an entry marked `[X]`. Loaded compatible mods supply the available switches and settings. The damage display adapter supports Attack Damage Display v0.5.

To uninstall, exit the game, remove `mods/MHGU_Native_Mod_Menu` and remove the engine module's enable line and directory. Verification covers the offline single-player menu on Windows and NRO relocation checks. See the [menu documentation](01_plugins/native_mod_menu/README.md) for configuration details.

## 构建 · Build

需要 Python 3、ARM GNU Toolchain 和 Windows x64 MinGW GCC。编译器可加入 PATH，或设置 `ARM_CC` 和 `MHGU_HOST_CC`。

Requires Python 3, ARM GNU Toolchain and Windows x64 MinGW GCC. Add the compilers to PATH or set `ARM_CC` and `MHGU_HOST_CC`.

```powershell
python 01_plugins/native_mod_menu/build.py
```

感谢 MHGU Recomp 和 Forge。开发与验证使用了 Codex 辅助。
Thanks to MHGU Recomp and Forge. Codex assisted with development and verification.
