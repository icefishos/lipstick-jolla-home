# SPDX-License-Identifier: LGPL-2.1-only
"""Extract the AppBlacklist getter for a Thumb-1 objdiff comparison."""

import struct
import sys
from pathlib import Path

from elftools.elf.elffile import ELFFile

GETTER = "_ZNK12AppBlacklist4listEv"
LIST_COPY = "_ZN5QListI8QVariantEC1ERKS1_"
LINKED_ADDRESS = 0x29138
CALL_OFFSET = 6


def linked_getter(elf):
    text = elf.get_section_by_name(".text")
    start = LINKED_ADDRESS - text["sh_addr"]
    body = text.data()[start:start + 14]
    first, second = struct.unpack_from("<HH", body, CALL_OFFSET)
    if first & 0xF800 != 0xF000 or second & 0xD000 != 0xD000:
        raise ValueError("Expected Thumb BL in linked getter")
    sign = (first >> 10) & 1
    j1, j2 = (second >> 13) & 1, (second >> 11) & 1
    displacement = ((sign << 24) | ((1 ^ j1 ^ sign) << 23)
                    | ((1 ^ j2 ^ sign) << 22) | ((first & 0x3FF) << 12)
                    | ((second & 0x7FF) << 1))
    if sign:
        displacement -= 1 << 25
    if LINKED_ADDRESS + CALL_OFFSET + 4 + displacement != 0x294DC:
        raise ValueError("Unexpected linked call destination")
    return body


def compiled_getter(elf):
    symbols = elf.get_section_by_name(".symtab")
    (symbol,) = symbols.get_symbol_by_name(GETTER)
    section = elf.get_section(symbol["st_shndx"])
    start = symbol["st_value"] & ~1
    relocs = elf.get_section_by_name(".rel" + section.name)
    calls = [(reloc["r_offset"] - start, reloc["r_info_type"],
              symbols.get_symbol(reloc["r_info_sym"]).name)
             for reloc in relocs.iter_relocations()
             if start <= reloc["r_offset"] < start + symbol["st_size"]]
    if calls != [(CALL_OFFSET, 10, LIST_COPY)]:
        raise ValueError(f"Unexpected getter relocations: {calls}")
    return section.data()[start:start + symbol["st_size"]]


def assembly(body):
    if len(body) != 14:
        raise ValueError(f"Unexpected getter size: {len(body)}")
    before = ", ".join(hex(x) for x in struct.unpack_from("<3H", body))
    after = ", ".join(hex(x) for x in struct.unpack_from("<2H", body, 10))
    return f""".syntax unified
.thumb
.text
.global {GETTER}
.type {GETTER}, %function
.thumb_func
{GETTER}:
    .inst.n {before}
    bl {LIST_COPY}
    .inst.n {after}
.size {GETTER}, .-{GETTER}
"""


with open(sys.argv[1], "rb") as reference, open(sys.argv[2], "rb") as candidate:
    output = Path(sys.argv[3])
    (output / "getter-target.s").write_text(assembly(linked_getter(ELFFile(reference))))
    (output / "getter-candidate.s").write_text(assembly(compiled_getter(ELFFile(candidate))))
