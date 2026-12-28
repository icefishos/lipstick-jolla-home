#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
"""fncmp.py OBJ REF [REFSYMS | @MAP]: compare each function in OBJ with REF's bytes, masking relocated words.
MAP has lines "symbol address size" for stripped references."""
import sys
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
def funcs(e, dyn=False):
    s = e.get_section_by_name('.symtab') or e.get_section_by_name('.dynsym')
    return [x for x in s.iter_symbols() if x['st_info']['type'] == 'STT_FUNC' and x['st_size'] and x['st_shndx'] != 'SHN_UNDEF']
def main():
    obj, ref = ELFFile(open(sys.argv[1], 'rb')), ELFFile(open(sys.argv[2], 'rb'))
    third = sys.argv[3] if len(sys.argv) > 3 else None
    symf = ELFFile(open(third, 'rb')) if third and third[0] != '@' else ref
    text = ref.get_section_by_name('.text'); base, data = text['sh_addr'], text.data()
    want = {}
    if third and third[0] == '@':
        for l in open(third[1:]):
            fields = l.partition("#")[0].split()
            if fields:
                n, a, z = fields
                want.setdefault(n, []).append((int(a, 16), int(z, 16)))
    else:
        for s in funcs(symf): want.setdefault(s.name, []).append((s['st_value'] & ~1, s['st_size']))
    mask = {}
    for r in obj.iter_sections():
        if isinstance(r, RelocationSection):
            mask[r['sh_info']] = {x['r_offset'] + i for x in r.iter_relocations() for i in range(4)}
    ok = bad = miss = 0
    for s in funcs(obj):
        if s.name not in want: miss += 1; continue
        n = s['st_shndx']; off = s['st_value'] & ~1; b = obj.get_section(n).data()[off:off + s['st_size']]; m = mask.get(n, ())
        good = False; why = ''
        for a, z in want[s.name]:
            c = data[a - base:a - base + z]
            if z != len(b): why = 'size %d want %d' % (len(b), z); continue
            d = [i for i in range(z) if b[i] != c[i] and off + i not in m]
            if not d: good = True; break
            why = '%d bytes differ, first at +0x%x' % (len(d), d[0])
        if good: ok += 1
        else: bad += 1; print('DIFF', s.name, why)
    print('%d equal, %d differ, %d not in reference' % (ok, bad, miss)); return bad
if __name__ == "__main__":
    sys.exit(1 if main() else 0)
