#!/usr/bin/env python3
"""Are any of the lifter's stubs real code? tools/stubcheck.py  (.venv: capstone)

engine/gen/recomp_stubs_unresolved.c gives every direct call or jump target the disassembler did not
detect as a function a body that only returns (`g_esp += 4 + N`: a ret, or `ret N` when the target's
bytes end in one -- those count too). For bytes the lifter decoded out of alignment that is harmless:
nothing reaches them. For a real instruction start -- typically a function's shared exit
(`pop esi; pop ebp; pop edi; ret`) that another path jumps to -- it is a silent bug: the pops never
happen, the caller gets its registers and stack back wrong (HP2 port: the bean pick-up at 0x721C0
tail-jumped to 0x72510, the entity update's loop registers became pointers, and the game froze or
crashed at the next door). Each stub is classed:
  code      outside every function but in .text: real code, seed it (a gap function)
  BOUNDARY  an instruction start inside a function, reached from outside it: a lifter/disasm gap.
            Do NOT seed it: a seed inside a body splits it, and its own branches past the split become
            stubs (GoF: 118 such seeds; the split sub_0008FFD0 lost its epilogue -> boot crash).
            Make the disassembler alias it instead (tools/disasm/functions.py).
  alias     the back-edge of an alias entry (a second entry into a body, lifted from that address on)
            into the part of its body before it: harmless unless that alias runs. Not counted.
  mid-insn  inside an instruction of a detected function: a misdecode, harmless
  data      outside .text: harmless
Exits 1 when any stub is real code (code or BOUNDARY)."""
import bisect, glob, json, os, re, sys
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(R, "tools"))
from sigmatch import load, read
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

TEXT = (0x11000, 0x2BAD90)  # .text 0x11000 (+0x282B24) through the XDK code sections XGRPH 0x293B40, D3D 0x295BE0 (+0x13B04), D3DX 0x2A9700, DSOUND 0x2A9D00 (+0x93D4), XPP 0x2B30E0 (+0x7CB0), up to .rdata (0x2BADA0); gaps between sections and bytes past a section's raw data are data (read() below finds no file bytes there)
secs = load(os.path.join(R, "game/extracted/default.xbe"))
fs = json.load(open(os.path.join(R, "engine/xboxrecomp/tools/disasm/output/functions.json")))
rng = sorted((int(f["start"], 16), int(f["end"], 16)) for f in fs)
starts = [r[0] for r in rng]
alias = {int(f["start"], 16) for f in fs if f.get("detection_method") == "tail_jump_alias"}
own = [r for r in rng if r[0] not in alias]          # bodies; an alias is a second entry into one
own_starts = [r[0] for r in own]
md = Cs(CS_ARCH_X86, CS_MODE_32)
refs = {}
for path in glob.glob(os.path.join(R, "engine/gen/recomp_0*.c")):
    cur = None
    for line in open(path, errors="ignore"):
        m = re.match(r"^void (sub_[0-9A-F]{8})(_gen)?\(void\)", line)
        if m:
            cur = m.group(1)
        for t in re.findall(r"\b(sub_[0-9A-F]{8})\(\)", line):
            refs.setdefault(t, set()).add(cur or "?")
stubs = re.findall(r"0x([0-9A-F]+): (?:not detected|ret \d+)", open(os.path.join(R, "engine/gen/recomp_stubs_unresolved.c")).read())
real = 0
for a in (int(x, 16) for x in stubs):
    i = bisect.bisect_right(starts, a) - 1
    if i >= 0 and rng[i][0] <= a < rng[i][1]:
        s = rng[i][0]
        kind = "BOUNDARY" if a in {x.address for x in md.disasm(read(secs, s, a - s + 16) or b"", s)} else "mid-insn"
        j = bisect.bisect_right(own_starts, a) - 1
        body = own[j] if j >= 0 and own[j][0] < a < own[j][1] else None
        src = [int(n[4:], 16) for n in refs.get("sub_%08X" % a, []) if n.startswith("sub_")]
        if kind == "BOUNDARY" and body and src and all(x in alias and body[0] <= x < body[1] for x in src):
            kind = "alias"
    else:
        # bytes past a section's raw data (zero fill, nothing in the file) are not code
        kind = "code" if TEXT[0] <= a < TEXT[1] and read(secs, a, 1) else "data"
    real += kind in ("BOUNDARY", "code")
    ins = [f"{x.mnemonic} {x.op_str}" for x, _ in zip(md.disasm(read(secs, a, 16) or b"", a), range(2))]
    print(f"{a:#010x} {kind:8} from {','.join(sorted(refs.get('sub_%08X' % a, [])))} | {' ; '.join(ins)}")
print(f"stubcheck: {len(stubs)} stubs, {real} real code" + (" -- seed them" if real else ""))
sys.exit(1 if real else 0)
