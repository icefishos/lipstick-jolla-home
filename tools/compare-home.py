#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
"""Compare the ARM home build with mapped reference functions."""

import argparse
import csv
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

from fncmp import funcs
from inventory_home import inventory


ARM_REL32 = 3
THUMB_CALL = 10
THUMB_JUMP24 = 30
ARM_BASE_PREL = 25
ARM_GOT_BREL = 26
ARM_GLOB_DAT = 21
ARM_RELATIVE = 23
DATA_RELOCATIONS = {2, ARM_REL32, ARM_BASE_PREL, ARM_GOT_BREL}


def load_mappings(paths):
    mappings = defaultdict(set)
    for path in paths:
        for line in path.read_text().splitlines():
            fields = line.partition("#")[0].split()
            if fields:
                name, address, size = fields
                mappings[name].add((int(address, 16), int(size, 16)))
    return mappings


def plt_targets(elf):
    section = elf.get_section_by_name(".plt")
    relocs = elf.get_section_by_name(".rel.plt")
    symbols = elf.get_section(relocs["sh_link"])
    names = {rel["r_offset"]: symbols.get_symbol(rel["r_info_sym"]).name
             for rel in relocs.iter_relocations()}
    data = section.data()
    start = section["sh_addr"]
    targets = defaultdict(set)

    def immediate(word):
        rotation = ((word >> 8) & 15) * 2
        value = word & 255
        return ((value >> rotation) | (value << (32 - rotation))) & 0xFFFFFFFF

    for offset in range(0, len(data) - 11, 4):
        first, second, third = struct.unpack_from("<III", data, offset)
        if (first & 0xFFFFF000, second & 0xFFFFF000, third & 0xFFFFF000) != (
                0xE28FC000, 0xE28CC000, 0xE5BCF000):
            continue
        address = start + offset
        slot = address + 8 + immediate(first) + immediate(second) + (third & 0xFFF)
        if slot in names:
            targets[names[slot]].add(address)
            if offset >= 4 and data[offset - 4:offset - 2] == b"\x78\x47":
                targets[names[slot]].add(address - 4)
    return targets


def rtti_targets(elf):
    symbols = elf.get_section_by_name(".symtab") or elf.get_section_by_name(".dynsym")
    targets = defaultdict(set)
    type_info_vtables = set()
    for symbol in symbols.iter_symbols():
        if symbol["st_info"]["type"] != "STT_OBJECT" or symbol["st_shndx"] == "SHN_UNDEF":
            continue
        index = symbol["st_shndx"]
        in_writable_data = isinstance(index, int) and elf.get_section(index).name in (".data", ".bss")
        if (in_writable_data or symbol.name.startswith(("_ZTI", "_ZTS", "_ZTV"))
                or symbol.name.endswith("16staticMetaObjectE")):
            targets[symbol.name].add(symbol["st_value"])
        if symbol.name in ("_ZTVN10__cxxabiv117__class_type_infoE",
                           "_ZTVN10__cxxabiv120__si_class_type_infoE",
                           "_ZTVN10__cxxabiv121__vmi_class_type_infoE"):
            type_info_vtables.add(symbol["st_value"] + 8)
    if elf["e_type"] != "ET_EXEC" or not type_info_vtables:
        return targets

    table = elf.get_section_by_name(".data.rel.ro")
    rodata = elf.get_section_by_name(".rodata")
    code = elf.get_section_by_name(".text")
    if table is None or rodata is None or code is None:
        return targets
    words = [value for value, in struct.iter_unpack("<I", table.data())]
    strings = rodata.data()
    types = {}
    for index, value in enumerate(words[:-1]):
        if value not in type_info_vtables:
            continue
        name_address = words[index + 1]
        offset = name_address - rodata["sh_addr"]
        if not 0 <= offset < len(strings):
            continue
        end = strings.find(b"\0", offset)
        if end <= offset:
            continue
        encoded = strings[offset:end]
        if not encoded.isascii() or not all(c.isalnum() or c in "_$" for c in encoded.decode()):
            continue
        name = encoded.decode()
        address = table["sh_addr"] + index * 4
        types[address] = name
        targets["_ZTI" + name].add(address)
        targets["_ZTS" + name].add(name_address)

    possible_vtables = defaultdict(set)
    for index, (top, info, first_slot) in enumerate(zip(words, words[1:], words[2:])):
        if (top == 0 and info in types
                and code["sh_addr"] <= (first_slot & ~1) < code["sh_addr"] + code["sh_size"]):
            possible_vtables["_ZTV" + types[info]].add(table["sh_addr"] + index * 4)
    for name, addresses in possible_vtables.items():
        if len(addresses) == 1:
            targets[name].update(addresses)
    return targets


def got_targets(elf):
    got = elf.get_section_by_name(".got")
    relocs = elf.get_section_by_name(".rel.dyn")
    if got is None or relocs is None:
        return None
    base = got["sh_addr"]
    end = base + got["sh_size"]
    symbols = elf.get_section(relocs["sh_link"])
    slots = defaultdict(set)
    local = {}
    relocated = set()
    data = got.data()
    for relocation in relocs.iter_relocations():
        address = relocation["r_offset"]
        if not base <= address <= end - 4:
            continue
        offset = address - base
        relocated.add(offset)
        kind = relocation["r_info_type"]
        if kind == ARM_GLOB_DAT:
            name = symbols.get_symbol(relocation["r_info_sym"]).name
            slots[name].add(offset)
        elif kind == ARM_RELATIVE:
            local[offset], = struct.unpack_from("<I", data, offset)

    if elf["e_type"] == "ET_EXEC":
        plt = elf.get_section_by_name(".rel.plt")
        if plt is not None:
            relocated.update(relocation["r_offset"] - base for relocation in plt.iter_relocations())
        for offset, (value,) in enumerate(struct.iter_unpack("<I", data)):
            if offset * 4 not in relocated:
                local[offset * 4] = value
    return base, slots, local, rtti_targets(elf)


def thumb_target(address, first, second):
    sign = (first >> 10) & 1
    j1 = (second >> 13) & 1
    j2 = (second >> 11) & 1
    displacement = ((sign << 24) | ((1 ^ (j1 ^ sign)) << 23)
                    | ((1 ^ (j2 ^ sign)) << 22) | ((first & 0x3FF) << 12)
                    | ((second & 0x7FF) << 1))
    pc = address + 4
    if second & 0xD000 == 0xC000:
        pc &= ~3
    return pc + displacement - (sign << 25)


def thumb_instructions(data, start, end, markers):
    mode = ""
    pos = start
    for boundary, next_mode in [*markers, (end, "")]:
        if boundary <= start:
            mode = next_mode
            continue
        stop = min(boundary, end)
        if mode == "$t":
            while pos + 2 <= stop:
                first, = struct.unpack_from("<H", data, pos)
                width = 4 if first >= 0xE800 else 2
                if pos + width > stop:
                    break
                yield pos, width
                pos += width
        pos = stop
        mode = next_mode
        if pos == end:
            break


def local_branches(data, start, end, markers, relocations, local_symbols):
    branches = []
    for pos, width in thumb_instructions(data, start, end, markers):
        if width != 4 or pos in relocations:
            continue
        first, second = struct.unpack_from("<HH", data, pos)
        opcode = second & 0xD000
        if first & 0xF800 != 0xF000 or opcode not in (0x9000, 0xD000):
            continue
        dest = thumb_target(pos, first, second)
        names = local_symbols.get(dest)
        if names and not start <= dest < end:
            branches.append((pos - start, names))
    return branches


def thumb_string_address(data, start, address):
    load, length, pc_add, offset_add = struct.unpack_from("<HHHH", data, start)
    if (load & 0xFF00 != 0x4800 or length & 0xFF00 != 0x2100
            or pc_add != 0x4478 or offset_add & 0xFF00 != 0x3000):
        return None

    literal = ((address + 4) & ~3) + ((load & 0xFF) * 4)
    return literal, address + 8 + (offset_add & 0xFF), length & 0xFF


def qml_prefix_address(data, start, address):
    if start + 4 > len(data):
        return None
    load, literal = struct.unpack_from("<HH", data, start)
    if load != 0xF8DF or literal >> 12 != 12:
        return None
    # GCC may schedule another instruction between the load and PC add.
    for pc_add_offset in (8, 12):
        if start + pc_add_offset + 42 > len(data):
            continue
        pc_add, add, immediate, words, registers = struct.unpack_from(
            "<5H", data, start + pc_add_offset)
        tail = struct.unpack_from("<HH", data, start + pc_add_offset + 38)
        if (pc_add == 0x44FC and add == 0xF10C and immediate >> 8 == 12
                and (words, registers) == (0xE8BC, 0x000F)
                and tail == (0xF89C, 0x3000)):
            return (((address + 4) & ~3) + (literal & 0xFFF),
                    address + pc_add_offset + 4 + (immediate & 0xFF),
                    pc_add_offset + 4)
    return None


def qml_prefix_references(data, start, end, markers, pools):
    instructions = list(thumb_instructions(data, start, end, markers))
    loads = Counter()
    for pos, width in instructions:
        load = thumb_literal_load(data, 0, pos, width)
        if load is not None:
            loads[load[1]] += 1
    for pos, width in instructions:
        if width != 4:
            continue
        location = qml_prefix_address(data, pos, pos)
        if location is None:
            continue
        literal, base, immediate = location
        pool = pools.get(literal)
        if pool is None or literal + 4 > len(data):
            continue
        displacement, = struct.unpack_from("<i", data, literal)
        offset = displacement + base - literal
        prefix = b"QQmlListProperty<"
        if offset >= 0 and pool[offset:offset + len(prefix)] == prefix:
            yield pos - start, immediate, prefix, loads[literal] == 1


def string_references(data, start, end, markers, relocations, pools):
    instructions = dict(thumb_instructions(data, start, end, markers))
    for pos in instructions:
        if not all(instructions.get(pos + i) == 2 for i in (0, 2, 4, 6)):
            continue
        call = relocations.get(pos + 8)
        if not call or call[:2] not in (
                (THUMB_CALL, "_ZN7QString16fromAscii_helperEPKci"),
                (THUMB_CALL, "_ZN7QString17fromLatin1_helperEPKci"),
                (THUMB_CALL, "_ZN7QString15fromUtf8_helperEPKci")):
            continue
        ref = thumb_string_address(data, pos, pos)
        if ref is None:
            continue

        literal, base, length = ref
        pool = pools.get(literal)
        if pool is None or literal + 4 > len(data):
            continue
        displacement, = struct.unpack_from("<i", data, literal)
        offset = displacement + base - literal
        if length and 0 <= offset < len(pool) - length and pool[offset + length] == 0:
            yield pos - start, pool[offset:offset + length]


def pooled_string_address(data, address, load_offset, pc_offset, use_offset):
    if not (0 <= load_offset < pc_offset <= len(data) - 2 and 0 <= use_offset <= len(data) - 4):
        return None
    load, = struct.unpack_from("<H", data, load_offset)
    if load & 0xF800 == 0x4800:
        register = (load >> 8) & 7
        displacement = (load & 255) * 4
    elif load == 0xF8DF:
        operand, = struct.unpack_from("<H", data, load_offset + 2)
        register, displacement = operand >> 12, operand & 0xFFF
    else:
        return None

    pc_add, = struct.unpack_from("<H", data, pc_offset)
    if pc_add != (0x4478 | (register & 7) | ((register & 8) << 4)):
        return None

    if use_offset == pc_offset:
        operands = (0, register)
        immediate = 0
    else:
        first, = struct.unpack_from("<H", data, use_offset)
        if first & 0xF800 == 0x3000 and (first >> 8) & 7 == register:
            operands = (2, first & 0xFF00)
            immediate = first & 255
        elif (load & 0xF800 == 0x4800 and pc_offset == load_offset + 6
              and use_offset == pc_offset + 2 and first & 0xFF87 == 0x4400 | register):
            # GCC reuses the string length as the offset into the pool.
            source = (first >> 3) & 15
            move, intervening = struct.unpack_from("<HH", data, load_offset + 2)
            if (source == register or move >> 8 != 0x20 | source
                    or intervening & 0xF800 != 0x6800
                    or intervening & 7 in (source, register)):
                return None
            operands = (2, first)
            immediate = move & 255
        else:
            second, = struct.unpack_from("<H", data, use_offset + 2)
            opcode = first & 0xFBF0
            if first & 15 != register or second & 0x8000 or opcode not in (0xF100, 0xF200):
                return None
            operands = (4, opcode, register, (second >> 8) & 15)
            immediate = ((first & 0x400) << 1) | ((second >> 4) & 0x700) | (second & 255)
            if opcode == 0xF100 and immediate < 0x400:
                byte = immediate & 255
                immediate = (byte, byte * 0x10001, byte * 0x1000100,
                             byte * 0x1010101)[immediate >> 8]
            elif opcode == 0xF100:
                rotation = immediate >> 7
                value = (immediate & 127) | 128
                immediate = ((value >> rotation) | (value << (32 - rotation))) & 0xFFFFFFFF

    word = ((address + load_offset + 4) & ~3) + displacement - address
    if not 0 <= word <= len(data) - 4:
        return None
    relative, = struct.unpack_from("<i", data, word)
    return word, address + pc_offset + 4 + relative + immediate, operands


def read_pooled_string(data, offset, wide):
    if wide:
        # QStringLiteral on this target stores a 32-bit QArrayData header.
        if not 0 <= offset <= len(data) - 16:
            return None
        refcount, size, allocation, displacement = struct.unpack_from("<iiIi", data, offset)
        end = offset + 16 + size * 2
        if (refcount, allocation, displacement) != (-1, 0, 16) or size < 0 or end + 2 > len(data):
            return None
        if data[end:end + 2] != b"\0\0":
            return None
        return data[offset:end + 2]

    if not 0 <= offset < len(data):
        return None
    end = data.find(b"\0", offset, offset + 256)
    if end < offset:
        return None
    value = data[offset:end]
    return value if all(32 <= byte < 127 for byte in value) else None


def pooled_string_references(data, address, groups, pools):
    resolved = []
    incomplete_loads = set()
    for load, pc_add, uses, wide, complete in groups:
        references = []
        for use in uses:
            location = pooled_string_address(data, address, load, pc_add, use)
            if location is None:
                break
            word, target, operands = location
            pool = pools.get(address + word)
            if pool is None:
                break
            value = read_pooled_string(pool, target - address - word, wide)
            if value is None:
                break
            references.append((use, operands, value))
        else:
            resolved.append((load, pc_add, word, wide, complete, tuple(references)))
            continue
        incomplete_loads.add(load)

    for load, pc_add, word, wide, complete, references in resolved:
        yield load, pc_add, word, wide, complete and load not in incomplete_loads, references


def thumb_literal_load(data, base, offset, width):
    first, = struct.unpack_from("<H", data, offset)
    pc = (base + offset + 4) & ~3
    if width == 2 and first & 0xF800 == 0x4800:
        return first & 0xFF00, pc - base + (first & 255) * 4
    if width == 4:
        second, = struct.unpack_from("<H", data, offset + 2)
        if first == 0xF8DF:
            return (first, second & 0xF000), pc - base + (second & 0xFFF)
        if first == 0xEDDF and second & 0x0F00 in (0x0A00, 0x0B00):
            return (first, second & 0xFF00), pc - base + (second & 255) * 4
    return None


def normalize_pool_alignment(code, reference, address, layout):
    if layout is None or len(code) - len(reference) != 4:
        return None
    base, pool = layout
    pad = pool - 4
    if (pad < 4 or (base + pool) % 8 or (address + pad) % 8
            or code[pad:pool] != b"\xaf\xf3\x00\x80"):
        return None

    # The extra padding follows the last unconditional Thumb branch.
    last_offset = pad - 2
    last, = struct.unpack_from("<H", code, last_offset)
    if last == 0xBF00:
        last_offset -= 2
        last, = struct.unpack_from("<H", code, last_offset)
    if last & 0xF800 != 0xE000:
        return None
    displacement = ((last & 0x7FF) ^ 0x400) - 0x400
    if not 0 <= last_offset + 4 + displacement * 2 < pad:
        return None

    normalized = bytearray(code[:pad] + code[pool:])
    shifted_loads = 0
    for offset, width in thumb_instructions(code, 0, pad, [(0, "$t")]):
        original = thumb_literal_load(code, base, offset, width)
        if original is None:
            continue
        opcode, target = original
        if not pool <= target <= len(code) - 4:
            return None
        if thumb_literal_load(reference, address, offset, width) != (opcode, target - 4):
            return None
        normalized[offset:offset + width] = reference[offset:offset + width]
        shifted_loads += 1
    return (normalized, pool) if shifted_loads else None


def read_objects(directory, names, string_groups):
    candidates = defaultdict(list)
    for path in sorted(directory.glob("*.o")):
        with path.open("rb") as stream:
            elf = ELFFile(stream)
            relocs = defaultdict(dict)
            pools = defaultdict(dict)
            thumb_relatives = defaultdict(set)
            for section in elf.iter_sections():
                if not isinstance(section, RelocationSection):
                    continue
                target = elf.get_section(section["sh_info"])
                if not target["sh_flags"] & 4:
                    continue
                symbols = elf.get_section(section["sh_link"])
                for rel in section.iter_relocations():
                    symbol = symbols.get_symbol(rel["r_info_sym"])
                    name = symbol.name
                    index = symbol["st_shndx"]
                    if (rel["r_info_type"] == ARM_REL32 and symbol["st_info"]["type"] == "STT_SECTION"
                            and isinstance(index, int)):
                        data_section = elf.get_section(index)
                        if data_section.name.startswith(".bss"):
                            # A unique object at offset zero identifies the section base.
                            section_objects = {obj.name for obj in symbols.iter_symbols()
                                     if obj["st_shndx"] == index and obj["st_info"]["type"] == "STT_OBJECT"
                                     and obj["st_value"] == 0 and obj["st_size"]}
                            if len(section_objects) == 1:
                                name = section_objects.pop()
                    relocs[section["sh_info"]][rel["r_offset"]] = (
                        rel["r_info_type"], name, index == "SHN_UNDEF")
                    index = symbol["st_shndx"]
                    if (rel["r_info_type"] == ARM_REL32 and symbol["st_info"]["type"] == "STT_FUNC"
                            and symbol["st_value"] & 1 and isinstance(index, int)):
                        thumb_relatives[section["sh_info"]].add(rel["r_offset"])
                    if (rel["r_info_type"] == ARM_REL32 and symbol["st_info"]["type"] == "STT_SECTION"
                            and isinstance(index, int)):
                        data_section = elf.get_section(index)
                        if data_section.name.startswith(".rodata"):
                            pools[section["sh_info"]][rel["r_offset"]] = data_section.data()
            symbols = funcs(elf)
            local_symbols = defaultdict(lambda: defaultdict(set))
            for symbol in symbols:
                if symbol["st_value"] & 1:
                    local_symbols[symbol["st_shndx"]][symbol["st_value"] & ~1].add(symbol.name)
            mapping_symbols = defaultdict(list)
            for symbol in elf.get_section_by_name(".symtab").iter_symbols():
                mode = symbol.name.split(".", 1)[0]
                if mode in ("$t", "$a", "$d"):
                    mapping_symbols[symbol["st_shndx"]].append((symbol["st_value"], mode))
            for markers in mapping_symbols.values():
                markers.sort()

            for symbol in symbols:
                if symbol.name not in names:
                    continue
                index = symbol["st_shndx"]
                start = symbol["st_value"] & ~1
                end = start + symbol["st_size"]
                section = elf.get_section(index).data()
                data = section[start:end]
                strings = list(string_references(section, start, end, mapping_symbols[index],
                                                 relocs[index], pools[index]))
                prefixes = list(qml_prefix_references(section, start, end, mapping_symbols[index],
                                                      pools[index]))
                branches = local_branches(section, start, end, mapping_symbols[index],
                                          relocs[index], local_symbols[index])
                relocations = [(offset - start, kind, name, external)
                               for offset, (kind, name, external) in relocs[index].items()
                               if start <= offset < end]
                pooled_strings = tuple(pooled_string_references(
                    data, start, string_groups.get(symbol.name, ()), pools[index]))
                relative_functions = frozenset(offset - start for offset in thumb_relatives[index]
                                               if start <= offset < end)
                markers = [(offset, mode) for offset, mode in mapping_symbols[index]
                           if start < offset < end]
                pool_layout = None
                if len(markers) == 1 and markers[0][1] == "$d":
                    pool_layout = (start, markers[0][0] - start)
                candidates[symbol.name].append((
                    path.name, data, sorted(relocations), branches, strings, prefixes,
                    pooled_strings, relative_functions, pool_layout))
    return candidates


def compare(candidate, reference, address, targets, imports, rodata, got=None):
    (_, code, relocs, branches, strings, prefixes, pooled_strings,
     relative_functions, pool_layout) = candidate
    alignment_note = ""
    if len(code) != len(reference):
        result = normalize_pool_alignment(code, reference, address, pool_layout)
        original_size = len(code)
        if result is None:
            return "size-diff", f"{original_size} != {len(reference)}"
        code, pool = result
        complete_words = {word for _, _, word, _, complete, _ in pooled_strings if complete}
        if (strings or prefixes or any(pool - 4 <= offset < pool for offset, *_ in relocs)
                or any(offset >= pool and (kind != ARM_REL32 or offset not in complete_words)
                       for offset, kind, _, _ in relocs)):
            return "size-diff", f"{original_size} != {len(reference)}"
        relocs = [(offset - 4 if offset >= pool else offset, kind, name, external)
                  for offset, kind, name, external in relocs]
        pooled_strings = [(load, pc_add, word - 4 if word >= pool else word, wide, complete, refs)
                          for load, pc_add, word, wide, complete, refs in pooled_strings]
        alignment_note = "literal-pool alignment"
    normalized = bytearray(code)
    unresolved = Counter()
    unresolved_data = set()
    got_base_difference = None
    for offset, kind, name, external in relocs:
        if offset + 4 > len(code):
            return "unsupported-relocation", f"type {kind} at +0x{offset:x}"
        if kind in (THUMB_CALL, THUMB_JUMP24):
            first, second = struct.unpack_from("<HH", reference, offset)
            obj_first, obj_second = struct.unpack_from("<HH", code, offset)
            opcode_mask = 0xC000 if kind == THUMB_CALL else 0xD000
            if first & 0xF800 != obj_first & 0xF800 or second & opcode_mask != obj_second & opcode_mask:
                return "instruction-diff", f"branch opcode at +0x{offset:x}"
            known = set(targets.get(name, ()))
            if external:
                known.update(imports.get(name, ()))
            destination = thumb_target(address + offset, first, second)
            if known and destination not in known:
                return "target-diff", f"{name} at +0x{offset:x} goes to 0x{destination:x}"
            if not known:
                unresolved["branch"] += 1
        elif got is not None and kind == ARM_BASE_PREL and name == "_GLOBAL_OFFSET_TABLE_":
            addend, = struct.unpack_from("<i", code, offset)
            displacement, = struct.unpack_from("<i", reference, offset)
            if address + offset + displacement - addend != got[0]:
                # The encoded addend depends on the position of the PC add.
                got_base_difference = f"GOT base differs at +0x{offset:x}"
        elif got is not None and kind == ARM_GOT_BREL:
            addend, = struct.unpack_from("<i", code, offset)
            displacement, = struct.unpack_from("<i", reference, offset)
            slot = displacement - addend
            if name in got[1]:
                if slot not in got[1][name]:
                    return "data-target-diff", f"GOT slot for {name} differs at +0x{offset:x}"
            elif name in got[3] and slot in got[2]:
                target = got[2][slot]
                if target not in got[3][name]:
                    return "data-target-diff", f"GOT slot for {name} points to 0x{target:x} at +0x{offset:x}"
            elif name in targets and slot in got[2]:
                target = got[2][slot]
                if not (target & 1) or (target & ~1) not in targets[name]:
                    return "data-target-diff", f"GOT slot for {name} points to 0x{target:x} at +0x{offset:x}"
            else:
                unresolved_data.add(offset)
        elif kind == ARM_REL32 and offset in relative_functions and name in targets:
            addend, = struct.unpack_from("<i", code, offset)
            displacement, = struct.unpack_from("<i", reference, offset)
            pointer = address + offset + displacement
            destination = ((pointer & ~1) - addend) & 0xFFFFFFFF
            if not pointer & 1 or destination not in targets[name]:
                return "data-target-diff", f"relative Thumb target for {name} differs at +0x{offset:x}"
        elif got is not None and kind == ARM_REL32 and name in got[3]:
            addend, = struct.unpack_from("<i", code, offset)
            displacement, = struct.unpack_from("<i", reference, offset)
            target = (address + offset + displacement - addend) & 0xFFFFFFFF
            if target not in got[3][name]:
                return "data-target-diff", f"relative data target for {name} differs at +0x{offset:x}"
        elif kind in DATA_RELOCATIONS:
            unresolved_data.add(offset)
        else:
            return "unsupported-relocation", f"type {kind} at +0x{offset:x}"
        normalized[offset:offset + 4] = reference[offset:offset + 4]

    for offset, names in branches:
        known = set().union(*(targets.get(name, ()) for name in names))
        first, second = struct.unpack_from("<HH", reference, offset)
        obj_first, obj_second = struct.unpack_from("<HH", code, offset)
        if first & 0xF800 != obj_first & 0xF800 or second & 0xD000 != obj_second & 0xD000:
            return "instruction-diff", f"local branch opcode at +0x{offset:x}"
        dest = thumb_target(address + offset, first, second)
        if known and dest not in known:
            return "target-diff", f"{min(names)} at +0x{offset:x} goes to 0x{dest:x}"
        if known:
            normalized[offset:offset + 4] = reference[offset:offset + 4]
        else:
            unresolved["local branch"] += 1

    rodata_address, rodata_bytes = rodata
    for offset, value in strings:
        original = thumb_string_address(reference, offset, address + offset)
        if original is None:
            continue
        literal, base, length = original
        word = literal - address
        if not 0 <= word <= len(reference) - 4:
            continue
        displacement, = struct.unpack_from("<i", reference, word)
        start = base + displacement - rodata_address
        if not 0 <= start < len(rodata_bytes) - length:
            continue
        if rodata_bytes[start + length] != 0:
            continue
        if rodata_bytes[start:start + length] != value:
            return "data-target-diff", f"string bytes differ at +0x{offset:x}"
        normalized[offset + 6:offset + 8] = reference[offset + 6:offset + 8]

    for offset, immediate, prefix, sole_load in prefixes:
        location = qml_prefix_address(reference, offset, address + offset)
        if location is None:
            continue
        literal, base, reference_immediate = location
        if immediate != reference_immediate:
            continue
        word = literal - address
        if not 0 <= word <= len(reference) - 4:
            continue
        displacement, = struct.unpack_from("<i", reference, word)
        start = base + displacement - rodata_address
        if start < 0 or rodata_bytes[start:start + len(prefix)] != prefix:
            return "data-target-diff", f"QML list type prefix differs at +0x{offset:x}"
        normalized[offset + immediate] = reference[offset + immediate]
        if sole_load:
            unresolved_data.discard(word)

    verified_pools = set()
    incomplete_pools = set()
    for load, pc_add, word, wide, complete, references in pooled_strings:
        for use, operands, value in references:
            original = pooled_string_address(reference, address, load, pc_add, use)
            if original is None or original[0] != word or original[2] != operands:
                incomplete_pools.add(word)
                break
            _, target, _ = original
            if read_pooled_string(rodata_bytes, target - rodata_address, wide) != value:
                return "data-target-diff", f"pooled string bytes differ at +0x{use:x}"
            width = operands[0]
            normalized[use:use + width] = reference[use:use + width]
        else:
            if complete:
                verified_pools.add(word)

    unresolved_data.difference_update(verified_pools - incomplete_pools)
    if unresolved_data:
        unresolved["data"] = len(unresolved_data)
    for offset, (actual, expected) in enumerate(zip(normalized, reference)):
        if actual != expected:
            return "instruction-diff", f"first difference at +0x{offset:x}"
    if got_base_difference is not None:
        return "data-target-diff", got_base_difference
    if unresolved:
        return "masked-match", ", ".join(f"{n} {kind}" for kind, n in sorted(unresolved.items()))
    return "verified-match", alignment_note


def add_thumb_veneers(symbols, text_index, text_start, data, targets):
    veneers = defaultdict(set)
    for symbol in symbols:
        if (symbol.name or symbol["st_size"] != 4 or symbol["st_shndx"] != text_index
                or not symbol["st_value"] & 1):
            continue
        address = symbol["st_value"] & ~1
        first, second = struct.unpack_from("<HH", data, address - text_start)
        if first & 0xF800 == 0xF000 and second & 0xD000 == 0x9000:
            veneers[thumb_target(address, first, second)].add(address)
    for addresses in targets.values():
        addresses.update(set().union(*(veneers.get(address, ()) for address in addresses)))


def linked_definitions(path, candidates):
    selected = defaultdict(list)
    failures = {}
    with path.open("rb") as stream:
        elf = ELFFile(stream)
        symbols = funcs(elf)
        targets = plt_targets(elf)
        text = elf.get_section_by_name(".text")
        text_start = text["sh_addr"]
        data = text.data()
        rodata_section = elf.get_section_by_name(".rodata")
        rodata = (rodata_section["sh_addr"], rodata_section.data())
        got = got_targets(elf)
        for symbol in symbols:
            if elf.get_section(symbol["st_shndx"]).name == ".text":
                targets.setdefault(symbol.name, set()).add(symbol["st_value"] & ~1)

        add_thumb_veneers(symbols, elf.get_section_index(".text"), text_start, data, targets)

        for symbol in symbols:
            name = symbol.name
            if name not in candidates or elf.get_section(symbol["st_shndx"]).name != ".text":
                continue
            address = symbol["st_value"] & ~1
            offset = address - text_start
            linked = data[offset:offset + symbol["st_size"]]
            for candidate in candidates[name]:
                status, detail = compare(candidate, linked, address, targets, targets, rodata, got)
                if status in ("verified-match", "masked-match"):
                    if candidate in selected[name]:
                        continue
                    selected[name].append(candidate)
                else:
                    failures.setdefault(name, set()).add(f"{candidate[0]} {status} {detail}")
    return selected, failures


def startup_entry(elf, main_addresses):
    entry = elf["e_entry"]
    text = elf.get_section_by_name(".text")
    address = entry & ~1
    offset = address - text["sh_addr"]
    if not entry & 1 or offset < 0:
        return None
    code = text.data()[offset:offset + 0x34]
    if len(code) != 0x34:
        return None
    # Scrt1 uses a PC-relative GOT base and a separate offset for main.
    if code[0x10:0x24] != bytes.fromhex("df f8 18 a0 05 a3 9a 44 4f f0 00 03 08 b4 04 48 5a f8 00 00"):
        return None
    imports = plt_targets(elf)
    for offset, name in ((0x24, "__libc_start_main"), (0x28, "abort")):
        first, second = struct.unpack_from("<HH", code, offset)
        if (first & 0xF800 != 0xF000 or second & 0xD001 != 0xC000
                or thumb_target(address + offset, first, second) not in imports.get(name, ())):
            return None
    got_delta, main_slot = struct.unpack_from("<II", code, 0x2c)
    got = got_targets(elf)
    if (got is None or (address + 0x2c + got_delta) & 0xffffffff != got[0]
            or got[2].get(main_slot) not in main_addresses):
        return None
    return code[:0x24]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--objects", type=Path, default=Path("build/home/full"))
    parser.add_argument("--reference", type=Path, default=Path("orig/usr/bin/lipstick"))
    parser.add_argument("--linked", type=Path,
                        help="compare only object definitions identified in this linked ELF")
    args = parser.parse_args()
    paths = sorted(Path("map").glob("home-*"))
    mappings = load_mappings(paths)
    if not mappings or not args.objects.is_dir():
        parser.error("run from the project root after building the home objects")

    string_groups = defaultdict(list)
    for line in Path("map/pc-strings").read_text().splitlines():
        fields = line.partition("#")[0].split()
        if fields:
            name, encoding, load, pc_add, *uses = fields
            complete = encoding.endswith("!")
            encoding = encoding.removesuffix("!")
            if encoding not in ("ascii", "qstring") or not uses:
                parser.error(f"invalid pooled string entry for {name}")
            string_groups[name].append((int(load, 16), int(pc_add, 16),
                                        tuple(int(use, 16) for use in uses),
                                        encoding == "qstring", complete))
    candidates = read_objects(args.objects, mappings, string_groups)
    link_failures = {}
    if args.linked:
        candidates, link_failures = linked_definitions(args.linked, candidates)
    targets = {name: {start for start, _ in entries} for name, entries in mappings.items()}
    with args.reference.open("rb") as stream:
        elf = ELFFile(stream)
        known = inventory(elf, paths)
        imports = plt_targets(elf)
        text = elf.get_section_by_name(".text")
        text_start = text["sh_addr"]
        reference = text.data()
        rodata_section = elf.get_section_by_name(".rodata")
        rodata = (rodata_section["sh_addr"], rodata_section.data())
        got = got_targets(elf)
        data_map = Path("map/data-targets")
        if got is not None and data_map.exists():
            data_sections = [section for section in elf.iter_sections()
                             if section.name in (".data", ".data.rel.ro", ".bss")]
            for name, entries in load_mappings([data_map]).items():
                for address, size in entries:
                    if not any(section["sh_addr"] <= address < address + size
                               <= section["sh_addr"] + section["sh_size"] for section in data_sections):
                        parser.error(f"{name} map entry 0x{address:x} is outside mapped data sections")
                    got[3][name].add(address)
        for symbol in funcs(elf):
            if symbol["st_shndx"] != "SHN_UNDEF":
                targets.setdefault(symbol.name, set()).add(symbol["st_value"] & ~1)

        original_entry = elf["e_entry"]
        original_startup = startup_entry(elf, {address | 1 for address in targets.get("main", ())})

    startup_verified = False
    if args.linked and original_startup is not None:
        with args.linked.open("rb") as stream:
            elf = ELFFile(stream)
            linked_main = {symbol["st_value"] for symbol in funcs(elf) if symbol.name == "main"}
            startup_verified = startup_entry(elf, linked_main) == original_startup

    output = csv.writer(sys.stdout, dialect="excel-tab", lineterminator="\n")
    output.writerow(("address", "size", "symbol", "object", "status", "detail"))
    totals = Counter()
    for name in sorted(mappings):
        for address, size in sorted(mappings[name]):
            offset = address - text_start
            if offset < 0 or offset + size > len(reference):
                parser.error(f"{name} map entry 0x{address:x} is outside .text")
            original = reference[offset:offset + size]
            if name not in candidates:
                failures = link_failures.get(name)
                status = ("linked-object-diff" if failures else
                          "missing-linked-candidate" if args.linked else "missing-candidate")
                detail = "; ".join(sorted(failures)) if failures else ""
                output.writerow((f"0x{address:x}", size, name, "", status, detail))
                totals[status] += 1
                continue
            for candidate in candidates[name]:
                status, detail = compare(candidate, original, address, targets, imports, rodata, got)
                output.writerow((f"0x{address:x}", size, name, candidate[0], status, detail))
                totals[status] += 1
    if startup_verified:
        output.writerow((f"0x{original_entry & ~1:x}", 0x34, "_start", "Scrt1.o",
                         "verified-match", "startup imports and main GOT slot"))
        totals["verified-match"] += 1
    for address, (sources, names) in sorted(known.items()):
        if startup_verified and address == original_entry & ~1:
            continue
        if not any(source.startswith("home-") for source in sources):
            output.writerow((f"0x{address:x}", "", ",".join(sorted(names)), "",
                             "unmapped-entry", ",".join(sorted(sources))))
            totals["unmapped-entry"] += 1
    print(", ".join(f"{n} {status}" for status, n in sorted(totals.items())), file=sys.stderr)


if __name__ == "__main__":
    main()
