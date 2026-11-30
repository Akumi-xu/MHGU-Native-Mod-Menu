"""Build the ARM32 Forge menu and the Windows Recomp cheat bridge."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
from nro import convert

PROJECT = Path(__file__).resolve().parent
ROOT = PROJECT.parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--android", action="store_true", help="build the Forge-only Android menu")
    android = parser.parse_args().android
    cc = os.environ.get("ARM_CC") or shutil.which("arm-none-eabi-gcc")
    if cc is None:
        cc = next((ROOT / ".cache/arm-embedded-gcc").glob("*/bin/arm-none-eabi-gcc.exe"), None)
    if cc is None:
        raise FileNotFoundError("Set ARM_CC to the workspace's ARM GCC")
    output = ROOT / "02_build/latest/native_mod_menu"
    if android:
        output /= "android"
    output.mkdir(parents=True, exist_ok=True)
    elf = output / "native_mod_menu.elf"
    nro = output / "native_mod_menu.nro"
    source = PROJECT / "src"
    platform_sources = ["-DMENU_ANDROID", str(source / "forge_discovery.c")] if android else []
    subprocess.run([
        str(cc), "-std=c11", "-mcpu=cortex-a57", "-marm", "-mfpu=neon", "-mfloat-abi=softfp",
        "-O2", "-fPIC", "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
        "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-fvisibility=hidden",
        "-nostdlib", "-shared", "-Wall", "-Wextra", "-Werror",
        str(source / "menu.c"), str(source / "nro_start.S"),
        *platform_sources,
        "-Wl,-T," + str(source / "nro.ld"), "-Wl,--hash-style=both",
        "-Wl,--version-script=" + str(PROJECT / "src/exports.map"),
        "-Wl,--build-id=none", "-Wl,-z,noexecstack", "-Wl,-init,init,-fini,fini",
        "-o", str(elf),
    ], check=True)
    nro.write_bytes(convert(elf.read_bytes(), android=android))
    if android:
        return

    host_cc = os.environ.get("MHGU_HOST_CC") or shutil.which("x86_64-w64-mingw32-gcc")
    if host_cc is None and Path("C:/msys64/ucrt64/bin/gcc.exe").is_file():
        host_cc = "C:/msys64/ucrt64/bin/gcc.exe"
    if host_cc is None:
        raise FileNotFoundError("Set MHGU_HOST_CC to the Windows x64 MinGW GCC")
    env = os.environ.copy()
    env["PATH"] = str(Path(host_cc).resolve().parent) + os.pathsep + env.get("PATH", "")
    subprocess.run([
        host_cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-shared", "-static-libgcc",
        str(PROJECT / "src/cheat_bridge_win.c"), str(PROJECT / "src/damage_prefs_win.c"),
        "-o", str(output / "gu_native_cheat_menu.dll"),
    ], check=True, env=env)


if __name__ == "__main__":
    main()
