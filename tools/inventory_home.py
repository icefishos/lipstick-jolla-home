#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
"""List known entry addresses in the stripped home executable."""

import csv
import struct
import sys
from pathlib import Path

from elftools.elf.elffile import ELFFile


def inventory(elf, maps):
    text = elf.get_section_by_name(".text")
    start = text["sh_addr"]
    end = start + text["sh_size"]
    entries = {}

    def record(address, source, name=None):
        address &= ~1
        if start <= address < end:
            sources, names = entries.setdefault(address, (set(), set()))
            sources.add(source)
            if name:
                names.add(name)

    index = elf.get_section_by_name(".ARM.exidx")
    for offset, (word, _) in enumerate(struct.iter_unpack("<II", index.data())):
        displacement = word & 0x7FFFFFFF
        if displacement & 0x40000000:
            displacement -= 0x80000000
        record(index["sh_addr"] + offset * 8 + displacement, "unwind")

    for sym in elf.get_section_by_name(".dynsym").iter_symbols():
        if sym["st_info"]["type"] == "STT_FUNC" and sym["st_shndx"] != "SHN_UNDEF":
            record(sym["st_value"], "dynsym", sym.name)

    record(elf.header["e_entry"], "elf-entry", "_start")
    for mapping in maps:
        for line in mapping.read_text().splitlines():
            if line and not line.startswith("#"):
                symbol, address, _ = line.split()
                record(int(address, 16), mapping.name, symbol)

    return entries


def main():
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} LIPSTICK")
    maps = sorted(Path(__file__).resolve().parents[1].joinpath("map").glob("home-*"))
    with open(sys.argv[1], "rb") as binary:
        entries = inventory(ELFFile(binary), maps)

    output = csv.writer(sys.stdout, dialect="excel-tab", lineterminator="\n")
    output.writerow(("address", "sources", "symbols"))
    for address, (sources, names) in sorted(entries.items()):
        output.writerow((f"0x{address:x}", ",".join(sorted(sources)), ",".join(sorted(names))))


if __name__ == "__main__":
    main()
