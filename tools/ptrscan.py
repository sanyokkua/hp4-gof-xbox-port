#!/usr/bin/env python3
"""tools/ptrscan.py [--add]: dwords in .rdata/.data (and the XDK sections) that point at code which is no function start
in functions.json and sits after a ret, int3/nop padding, zero fill or a section start: function tables, vtables and
callbacks the static pass missed. Prints seedcheck-style lines; --add seeds them (review first). .venv: capstone."""
import json, os, struct, sys, bisect
R = os.path.join(os.path.dirname(__file__), '..')
sys.path.insert(0, os.path.dirname(__file__)); from sigmatch import load, read
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
xbe = os.path.join(R, 'game/extracted/default.xbe')
secs = load(xbe)
code = [(n, v, len(b), b) for n, v, vs, b in secs if n in ('.text', 'XGRPH', 'D3D', 'D3DX', 'DSOUND', 'XPP')]
fj = os.path.join(R, 'engine/xboxrecomp/tools/disasm/output/functions.json')
funcs = json.load(open(fj)); funcs = funcs.get('functions', funcs) if isinstance(funcs, dict) else funcs
starts = sorted(int(f['start'], 16) if isinstance(f['start'], str) else f['start'] for f in funcs)
S = set(starts)
md = Cs(CS_ARCH_X86, CS_MODE_32)
# A plausible first instruction, and none of the shapes a sweep reads out of tables and strings.
OK_FIRST = {'push', 'mov', 'sub', 'xor', 'cmp', 'test', 'lea', 'call', 'jmp', 'movzx', 'movsx', 'fld', 'fldz', 'fld1',
            'movss', 'movaps', 'and', 'or', 'inc', 'dec', 'ret', 'xorps', 'pushal', 'mov ', 'neg', 'shl', 'shr'}
BAD = ('byte ptr [eax], al', 'retf', ' in ', ' out ', 'dword ptr [eax], eax', 'ss:', 'fs:', 'arpl', 'bound', 'les ', 'lds ')
def in_code(va):
    for n, v, ln, b in code:
        if v <= va < v + ln: return n, v, b
    return None
CODE_NAMES = {'.text', 'XGRPH', 'D3D', 'D3DX', 'DSOUND', 'XPP'}
cands = {}
for n, v, vs, b in secs:
    if n not in ('.rdata', '.data', 'D3D', 'XPP', 'DSOUND', 'XGRPH'): continue
    for i in range(0, len(b) - 3, 4):
        va, = struct.unpack_from('<I', b, i)
        c = in_code(va)
        if not c or va in S: continue
        cn, cv, cb = c; off = va - cv
        prev = cb[off - 1] if off > 0 else None
        if prev not in (None, 0xC3, 0xCC, 0x90, 0x00) and not (off >= 3 and cb[off - 3] == 0xC2): continue
        ins = list(md.disasm(cb[off:off + 24], va))
        if len(ins) < 2 or ins[0].mnemonic in ('int3', 'add') and ins[0].op_str.startswith('byte ptr [eax], al'): continue
        if ins[0].mnemonic == 'int3': continue
        txt = ' ; '.join(f'{x.mnemonic} {x.op_str}' for x in ins[:3])
        if not ins[0].mnemonic in OK_FIRST or any(bad in txt for bad in BAD): continue
        ref = v + i
        # A switch's jump table sits right after its function in the code section: its targets are case labels,
        # and seeding one would split the function. SEH scope-table funclets ([ebp-..] first) are not entries either.
        if n in CODE_NAMES and abs(ref - va) < 0x2000: continue
        if txt.split(' ; ')[0].endswith(('[ebp - 0x14]', '[ebp - 0x18]')): continue
        cands.setdefault(va, set()).add(f'{n}+{ref:#x}')
for va in sorted(cands):
    k = bisect.bisect_right(starts, va) - 1
    ins = list(md.disasm(read(secs, va, 16), va))[:3]
    print(f'{va:#x} in {starts[k]:#x} refs {sorted(cands[va])[:2]} | ' + ' ; '.join(f'{x.mnemonic} {x.op_str}' for x in ins))
if '--add' in sys.argv:
    p = os.path.join(R, 'engine/config/seed_functions.json'); s = json.load(open(p)); have = {int(e['start'], 16) for e in s}
    for va in sorted(cands):
        if va not in have: s.append({'start': '0x%08X' % va, 'note': 'ptrscan: pointed at from data'})
    json.dump(s, open(p, 'w'), indent=1); print(len(cands), 'candidates; seeds now', len(s))
