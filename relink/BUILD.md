# 原版菜单 MOD 开关 / Native MOD Menu · 0.5.4

`native-menu` · MHGU 1.4.0 · Relink Native ABI 17 (992 bytes) · Windows x64 / Android ARM64

## 中文

从 `relink/` 运行命令。先按 [RUNTIME.md](RUNTIME.md) 准备 SDK 和工具链。将 `$sdk` 指向包含 `runtime/mod_native.h` 的 SDK 根目录，`$run` 指向 `02_build/latest/runs/` 下带 `.mhgu-task` 文件的新目录。重新生成内部 ARM32 输入还需将 `arm-none-eabi-gcc` 加入 PATH。

双端共用同一个菜单输入。运行版本由 `native_mod_menu_standalone` 的清单指定为 `0.5.4`。ELF 转换器保留内部标识 `0.5.1`，与此版留存输入一致。

将 `02_build/latest/native_mod_menu/native_mod_menu.nro` 放在此输入的 `romfs/nativeNX/plugins/` 下。菜单只能发现已导出控制接口的模块。不再提供金手指或旧插件发现桥接。

## English

Run the commands from `relink/`. Follow [RUNTIME.md](RUNTIME.md) for the SDK and toolchains. Set `$sdk` to the SDK root containing `runtime/mod_native.h` and `$run` to a fresh directory under `02_build/latest/runs/` with a `.mhgu-task` file. Rebuilding the internal ARM32 input also requires `arm-none-eabi-gcc` on PATH.

Both targets use the same menu input. The manifest for `native_mod_menu_standalone` sets the runtime version to `0.5.4`. The ELF converter retains the internal `0.5.1` label used by that release's guest input.

Place `02_build/latest/native_mod_menu/native_mod_menu.nro` in this input's `romfs/nativeNX/plugins/`. The menu discovers modules that expose a control interface. The legacy discovery and cheat bridge is no longer bundled.

## 构建命令 / Build commands

1. 需要重建内部输入时执行以下命令。Run this step to regenerate the internal input.

```powershell
python -B -X utf8 01_plugins/native_mod_menu/build.py
```

2. 按 [RUNTIME.md](RUNTIME.md) 暂存私有输入和清单，选择 `native_mod_menu_standalone`。Stage the private input and manifest as described in [RUNTIME.md](RUNTIME.md), using `native_mod_menu_standalone`.

```powershell
python -B -X utf8 01_plugins/_shared/runtime_batch/build.py $run $sdk Windows Android native_mod_menu_standalone
```

两端输出位于 `$run/<platform>/runtime_mods/native-menu/`。ARM32 中间文件只用于构建，请勿安装。公开源码未附私有输入，本次整理未重建完整成品或复测游戏。

Both targets write to `$run/<platform>/runtime_mods/native-menu/`. The ARM32 intermediate is for build use only. Do not install it. Private inputs are excluded. The full release and in-game tests were not rerun for this source snapshot.

## Runtime 服务 / Runtime services

使用 ABI 17 的 Runtime 回调和游戏原生接口。构建时仅映射明确支持的导入，运行时不再查询 Forge 服务。存档接口使用相对路径 save_0/。Linux 构建需将 MinGW-w64 放入 PATH，并用 MHGU_ANDROID_CLANG 指向 NDK Clang。ARM 输入、工具链与游戏资源由构建者在本地准备。

The ABI 17 adapter binds an explicit list of imports to Runtime callbacks and game functions. It no longer queries Forge at runtime. Save paths are relative to save_0. For Linux builds put MinGW-w64 on PATH and set MHGU_ANDROID_CLANG to the NDK Clang executable. Supply the ARM inputs, toolchains and game resources locally.

Windows x64 在 Linux Wine 下用 15 个模块正反序进任务并正常退出。覆盖设置回读、菜单关联、显隐和结算减速。未覆盖全部玩法分支。Android ARM64 仅交叉编译。

Windows x64 ran under Wine with 15 modules in both orders. Tests covered quest entry, normal exit, settings reload, menu discovery, visibility and quest slowdown. Some gameplay branches remain untested. Android ARM64 was cross-compiled only.
