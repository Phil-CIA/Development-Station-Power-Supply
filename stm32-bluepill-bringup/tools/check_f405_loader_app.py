#!/usr/bin/env python3
"""Verify that an opt-in F405 application is confined to its loader slot."""

import argparse
import pathlib
import re
import struct
import sys

from check_stm32_size_budget import BudgetCheckError, parse_elf_flash_span

FLASH_BASE = 0x08000000
APP_BASE = 0x08020000
APP_SIZE = 0x60000
RAM_BASE = 0x20000000
RAM_END = 0x20020000


def check_layout(build_dir: pathlib.Path, slot_base: int = APP_BASE,
                 slot_size: int = APP_SIZE) -> int:
    elf = build_dir / "firmware.elf"
    image = (build_dir / "firmware.bin").read_bytes()
    map_text = (build_dir / "firmware.map").read_text(encoding="utf-8")
    region = re.search(r"^FLASH\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\b",
                       map_text, re.MULTILINE)
    vector = re.search(r"^\.isr_vector\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\b",
                       map_text, re.MULTILINE)
    if not region or (int(region[1], 16), int(region[2], 16)) != (slot_base, slot_size):
        raise BudgetCheckError("linker FLASH region does not match the expected slot")
    if not vector or int(vector[1], 16) != slot_base or int(vector[2], 16) < 8:
        raise BudgetCheckError("vector table is missing or not at the slot base")
    if not 8 <= len(image) <= slot_size:
        raise BudgetCheckError("binary image does not fit the slot")

    slot_span = parse_elf_flash_span(
        elf, flash_base=slot_base, flash_capacity_bytes=slot_size,
        require_flash_base_start=True,
    )
    full_span = parse_elf_flash_span(
        elf, flash_base=FLASH_BASE, flash_capacity_bytes=slot_base + slot_size - FLASH_BASE,
        require_flash_base_start=False,
    )
    if slot_span != full_span or slot_span != len(image):
        raise BudgetCheckError("ELF load segments and binary do not match the active slot")
    elf_data = elf.read_bytes()
    phoff = struct.unpack_from("<I", elf_data, 28)[0]
    phentsize, phnum = struct.unpack_from("<HH", elf_data, 42)
    for index in range(phnum):
        kind, offset, _, address, filesz, _, _, _ = struct.unpack_from(
            "<IIIIIIII", elf_data, phoff + index * phentsize
        )
        if kind != 1 or not filesz or not FLASH_BASE <= address < FLASH_BASE + 0x100000:
            continue
        start = address - slot_base
        if start < 0 or start + filesz > len(image) or (
            image[start:start + filesz] != elf_data[offset:offset + filesz]
        ):
            raise BudgetCheckError("binary bytes differ from ELF flash load segments")
    stack, reset = struct.unpack_from("<II", image)
    reset_address = reset & ~1
    if not RAM_BASE < stack <= RAM_END or stack & 7:
        raise BudgetCheckError("initial stack is outside aligned F405 main RAM")
    if not reset & 1 or not slot_base + 8 <= reset_address <= slot_base + len(image) - 2:
        raise BudgetCheckError("reset vector is not Thumb code inside the image")
    return len(image)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=pathlib.Path)
    parser.add_argument("--loader", action="store_true", help="check the 64 KiB loader slot")
    args = parser.parse_args()
    base, capacity = (FLASH_BASE, 0x10000) if args.loader else (APP_BASE, APP_SIZE)
    try:
        size = check_layout(args.build_dir, base, capacity)
    except (BudgetCheckError, OSError, ValueError, struct.error) as exc:
        print(f"F405 loader-app layout check failed: {exc}", file=sys.stderr)
        return 1
    print(f"F405 layout OK: {size} bytes at 0x{base:08X}, limit {capacity}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
