# 原版菜单 MOD 开关 / Native MOD Menu · 0.5.4

`native-menu` · MHGU 1.4.0 · Relink Native ABI 17 (992 bytes) · Windows x64 / Android ARM64

## 中文

从 `relink/` 运行命令。先按 [RUNTIME.md](RUNTIME.md) 准备 SDK 和工具链。将 `$sdk` 指向包含 `runtime/mod_native.h` 的 SDK 根目录，`$run` 指向 `02_build/latest/runs/` 下带 `.mhgu-task` 文件的新目录。重新生成内部 ARM32 输入还需将 `arm-none-eabi-gcc` 加入 PATH。

双端共用同一个菜单输入。运行版本由 `native_mod_menu_standalone` 的清单指定为 `0.5.4`。ELF 转换器保留内部标识 `0.5.1`，与此版留存输入一致。

将 `02_build/latest/native_mod_menu/native_mod_menu.nro` 放在此输入的 `romfs/nativeNX/plugins/` 下。菜单只能发现已导出控制接口的模块。Windows 金手指功能另需与宿主版本相符的可选 `gu_native_cheat_menu` 引擎模块。这里仅提供该接口的声明。

## English

Run the commands from `relink/`. Follow [RUNTIME.md](RUNTIME.md) for the SDK and toolchains. Set `$sdk` to the SDK root containing `runtime/mod_native.h` and `$run` to a fresh directory under `02_build/latest/runs/` with a `.mhgu-task` file. Rebuilding the internal ARM32 input also requires `arm-none-eabi-gcc` on PATH.

Both targets use the same menu input. The manifest for `native_mod_menu_standalone` sets the runtime version to `0.5.4`. The ELF converter retains the internal `0.5.1` label used by that release's guest input.

Place `02_build/latest/native_mod_menu/native_mod_menu.nro` in this input's `romfs/nativeNX/plugins/`. The menu discovers modules that expose a control interface. Windows cheat support also needs the optional `gu_native_cheat_menu` engine module for the exact host build. Only its interface declarations are included here.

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
