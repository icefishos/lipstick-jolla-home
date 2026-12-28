#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
"""Compare the rebuilt Sailfish.Lipstick plugin with the shipped one, function by function.

Functions are matched by symbol name. File-local functions, which the shipped plugin
does not name, are listed in map/lipstickplugin-locals.
"""

import argparse
import importlib.util
import re
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

from elftools.elf.elffile import ELFFile

from fncmp import funcs
from inventory_home import inventory

spec = importlib.util.spec_from_file_location(
    "compare_home", Path(__file__).with_name("compare-home.py"))
home = importlib.util.module_from_spec(spec)
spec.loader.exec_module(home)

REFERENCE = Path("orig/usr/lib/qt5/qml/Sailfish/Lipstick/libsailfishlipstickplugin.so")
OUTPUT = Path("build/lipstickplugin")
LOCALS = Path("map/lipstickplugin-locals")


class Image:
    def __init__(self, path):
        with path.open("rb") as stream:
            self.elf = ELFFile(stream)
            self.sections = [(s["sh_addr"], s["sh_size"], s.name,
                              b"" if s["sh_type"] == "SHT_NOBITS" else s.data())
                             for s in self.elf.iter_sections() if s["sh_flags"] & 2]
            self.functions = [(s.name, s["st_value"] & ~1, s["st_size"]) for s in funcs(self.elf)]
            self.plt = home.plt_targets(self.elf)
            self.got = home.got_targets(self.elf)
            self.inventory = inventory(self.elf, [])
            self.names = defaultdict(set)
            for table in (".dynsym", ".symtab"):
                section = self.elf.get_section_by_name(table)
                for symbol in section.iter_symbols() if section else ():
                    if symbol.name and symbol["st_info"]["type"] == "STT_OBJECT":
                        self.names[symbol["st_value"]].add(symbol.name)

    def locate(self, address):
        for start, size, name, data in self.sections:
            if start <= address < start + size:
                return name, data[address - start:]
        return None, b""

    def text(self):
        return next((start, data) for start, _, name, data in self.sections if name == ".text")


def qstring(image, address):
    """Bytes of the static QString or QByteArray data at address."""
    name, data = image.locate(address)
    if name != ".rodata" or len(data) < 16:
        return None
    ref, size, flags, offset = struct.unpack_from("<iiIi", data)
    if ref != -1 or flags or offset != 16 or not 0 <= size < 4096:
        return None
    return data[:16 + 2 * size + 2]


def same_data(ours, theirs, our_address, their_address):
    """True, False, or None when only the section can be checked."""
    our_section, our_data = ours.locate(our_address)
    their_section, their_data = theirs.locate(their_address)
    if our_section != their_section or our_section is None:
        return False
    names = ours.names.get(our_address, set()) & theirs.names.get(their_address, set())
    if names:
        return True
    if our_section != ".rodata":
        return None
    literal = qstring(theirs, their_address)
    if literal is not None:
        return our_data.startswith(literal)
    end = their_data.find(b"\0")
    size = end + 1 if end > 0 else 16
    return our_data[:size] == their_data[:size]


def immediate12(first, second):
    """Value of a Thumb-2 modified immediate."""
    value = ((first >> 10) & 1) << 11 | ((second >> 12) & 7) << 8 | second & 255
    if value >> 10 == 0:
        byte = value & 255
        return (byte, byte * 0x10001, byte * 0x1000100, byte * 0x1010101)[value >> 8]
    rotation, byte = value >> 7, 0x80 | value & 127
    return ((byte >> rotation) | (byte << (32 - rotation))) & 0xFFFFFFFF


def check_data(ours, theirs, our_code, their_code, our_start, their_start, wanted):
    """Follow PC-relative data pointers through both copies of a matching function.

    Returns (checked literal offsets, reason of the first mismatch or None).
    """
    loads, pointers, checked = {}, {}, {}
    offset = 0

    def note(literal, ours_at, theirs_at):
        result = same_data(ours, theirs, ours_at, theirs_at)
        checked.setdefault(literal, []).append((result, ours_at, theirs_at))

    while offset + 2 <= len(their_code):
        first, = struct.unpack_from("<H", their_code, offset)
        wide = first >> 11 in (0b11101, 0b11110, 0b11111)
        second = struct.unpack_from("<H", their_code, offset + 2)[0] if wide and offset + 4 <= len(their_code) else 0
        if first & 0xF800 == 0x4800 or first == 0xF8DF:
            if wide:
                register, displacement = second >> 12, second & 0xFFF
            else:
                register, displacement = (first >> 8) & 7, (first & 255) * 4
            word = ((their_start + offset + 4) & ~3) + displacement - their_start
            pointers.pop(register, None)
            loads.pop(register, None)
            if word in wanted and word + 4 <= min(len(our_code), len(their_code)):
                loads[register] = word
        elif first & 0xFF78 == 0x4478:
            register = first & 7 | (first >> 4) & 8
            if register in loads:
                word = loads.pop(register)
                our_value, = struct.unpack_from("<i", our_code, word)
                their_value, = struct.unpack_from("<i", their_code, word)
                pointers[register] = (word, our_start + offset + 4 + our_value,
                                      their_start + offset + 4 + their_value)
                checked.setdefault(word, [])
                note(*pointers[register])
        elif wide and first & 0xFBE0 == 0xF100 and first & 15 in pointers:
            word, ours_at, theirs_at = pointers[first & 15]
            their_step = immediate12(first, second)
            our_first, our_second = struct.unpack_from("<HH", our_code, offset)
            our_step = immediate12(our_first, our_second)
            checked[word] = [entry for entry in checked[word] if entry[1:] != (ours_at, theirs_at)]
            note(word, ours_at + our_step, theirs_at + their_step)
        offset += 4 if wide else 2

    for word, results in checked.items():
        for result, ours_at, theirs_at in results:
            if result is False:
                return checked, f"data at +0x{word:x} differs (0x{ours_at:x}, shipped 0x{theirs_at:x})"
    verified = {word for word, results in checked.items()
                if results and all(result for result, _, _ in results)}
    return verified, None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--diff-only", action="store_true", help="hide matching functions")
    parser.add_argument("pattern", nargs="?", default="", help="regular expression on the mangled name")
    args = parser.parse_args()
    library = OUTPUT / "libsailfishlipstickplugin.so"
    if not library.exists():
        parser.error("run tools/build-lipstickplugin.sh first")

    theirs, ours = Image(REFERENCE), Image(library)
    entries = defaultdict(set)
    wanted = {}
    for name, address, size in theirs.functions:
        entries[(address, size)].add(name)
    if LOCALS.exists():
        for name, places in home.load_mappings([LOCALS]).items():
            for place in places:
                entries[place].add(name)
    text_start, text = theirs.text()
    entries = {place: names for place, names in entries.items()
               if text_start <= place[0] < text_start + len(text)}
    targets = defaultdict(set)
    for (address, _), names in entries.items():
        for name in names:
            targets[name].add(address)
            wanted[name] = True
    # Exported functions are called through the PLT, even inside the plugin.
    for name, addresses in theirs.plt.items():
        targets[name] |= addresses

    order = {name: index for index, name in
             enumerate((OUTPUT / "obj/link-order").read_text().split())}
    candidates = home.read_objects(OUTPUT / "obj", wanted, defaultdict(list))
    for found in candidates.values():
        found.sort(key=lambda candidate: order.get(candidate[0], len(order)))
    linked = {name: (address, size) for name, address, size in ours.functions}
    our_text_start, our_text = ours.text()
    rodata = next((start, data) for start, _, name, data in theirs.sections if name == ".rodata")

    totals = Counter()
    matched_bytes = total_bytes = 0
    print("address\tsize\tstatus\tobject\tsymbol\tdetail")
    for (address, size), names in sorted(entries.items()):
        code = text[address - text_start:address - text_start + size]
        available = sorted(name for name in names if name in candidates)
        source = detail = ""
        if not available:
            status = "missing"
        else:
            name = available[0]
            candidate = candidates[name][0]
            source = candidate[0]
            result, detail = home.compare(candidate, code, address, targets, targets, rodata, theirs.got)
            status = {"verified-match": "match", "masked-match": "masked"}.get(result, "differ")
            if status == "differ":
                detail = f"{result}: {detail}"
            elif name in linked:
                our_address, our_size = linked[name]
                our_code = our_text[our_address - our_text_start:our_address - our_text_start + our_size]
                literals = {offset for offset, kind, _, _ in candidate[2] if kind in home.DATA_RELOCATIONS}
                verified, problem = check_data(ours, theirs, our_code, code, our_address, address, literals)
                pending = {offset for offset, kind, symbol, _ in candidate[2]
                           if kind == home.ARM_REL32}
                if problem:
                    status, detail = "differ", problem
                elif status == "masked" and "branch" not in detail and "call" not in detail \
                        and pending <= set(verified):
                    status, detail = "match", "data checked"
        totals[status] += 1
        total_bytes += size
        if status in ("match", "masked"):
            matched_bytes += size
        if not re.search(args.pattern, " ".join(names)):
            continue
        if not args.diff_only or status not in ("match", "masked"):
            print(f"0x{address:x}\t{size}\t{status}\t{source}\t{available[0] if available else min(names)}\t{detail}")

    known = sorted(entries)
    unnamed = [address for address, (sources, _) in sorted(theirs.inventory.items())
               if "unwind" in sources and not any(start <= address < start + size for start, size in known)]
    for address in unnamed:
        if not args.pattern:
            print(f"0x{address:x}\t\tunnamed\t\t\tfile-local function without a map entry")
    print(f"{len(entries)} functions: {totals['match']} match, {totals['masked']} masked, "
          f"{totals['differ']} differ, {totals['missing']} missing; {len(unnamed)} unnamed; "
          f"{matched_bytes} of {total_bytes} bytes matched", file=sys.stderr)


if __name__ == "__main__":
    main()
