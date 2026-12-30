"""Build the common ARM32 menu input for the Relink runtime bridge."""

import os
from pathlib import Path
import shutil
import subprocess
from nro import convert

PROJECT = Path(__file__).resolve().parent
ROOT = PROJECT.parents[1]


def main():
    cc = os.environ.get("ARM_CC") or shutil.which("arm-none-eabi-gcc")
    if cc is None:
        cc = next((ROOT / ".tools/arm-embedded-gcc").glob("*/bin/arm-none-eabi-gcc.exe"), None)
    if cc is None:
        raise FileNotFoundError("Set ARM_CC to the workspace's ARM GCC")
    output = ROOT / "02_build/latest/native_mod_menu"
    output.mkdir(parents=True, exist_ok=True)
    elf = output / "native_mod_menu.elf"
    nro = output / "native_mod_menu.nro"
    source = PROJECT / "src"
    subprocess.run([
        str(cc), "-std=c11", "-mcpu=cortex-a57", "-marm", "-mfpu=neon", "-mfloat-abi=softfp",
        "-O2", "-fPIC", "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
        "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-fvisibility=hidden",
        "-nostdlib", "-shared", "-Wall", "-Wextra", "-Werror",
        str(source / "menu.c"), str(source / "nro_start.S"),
        "-Wl,-T," + str(source / "nro.ld"), "-Wl,--hash-style=both",
        "-Wl,--version-script=" + str(PROJECT / "src/exports.map"),
        "-Wl,--build-id=none", "-Wl,-z,noexecstack", "-Wl,-init,init,-fini,fini",
        "-o", str(elf),
    ], check=True)
    nro.write_bytes(convert(elf.read_bytes()))


if __name__ == "__main__":
    main()
