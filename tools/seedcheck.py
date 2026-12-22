#!/usr/bin/env python3
"""Is a VA a safe seed? tools/seedcheck.py <va> ...  (.venv: capstone)
Prints the byte before it, its first instructions, and the lifted function it falls inside, then a
`PROBLEM <va>: <reason>` line for each VA that is no plausible entry, and exits 1 if there is any:
outside executable code, no decode, padding or zero fill, inside an instruction of the lifted function it falls in
(decoded linearly from that function's start, as the lifter does), or splitting that function in mid-flow (a seed
inside a function is fine only after a ret, jmp or padding). Env: GAME_XBE (default game/extracted/default.xbe),
FUNCTIONS_JSON (default the toolkit's tools/disasm/output/functions.json)."""
import bisect, json, os, struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
XBE_EXEC = 0x4                         # XBE section flag: executable


def load(path):
    """Sections of an XBE as (name, va, size, raw bytes, executable)."""
    d = open(path, "rb").read()
    base, = struct.unpack_from("<I", d, 0x104)
    n, sa = struct.unpack_from("<II", d, 0x11C)
    secs = []
    for i in range(n):
        fl, va, vs, ra, rs, na = struct.unpack_from("<IIIIII", d, sa - base + i * 56)
        name = d[na - base:na - base + 12].split(b"\0")[0].decode()
        secs.append((name, va, vs, d[ra:ra + rs], bool(fl & XBE_EXEC)))
    return secs


def _section(secs, va):
    for s in secs:
        if s[1] <= va < s[1] + s[2]:
            return s
    return None


def _read(secs, va, n):
    s = _section(secs, va)
    return s[3][va - s[1]:va - s[1] + n] if s else b""


def check(secs, funcs, va, md=Cs(CS_ARCH_X86, CS_MODE_32)):
    """(info line, [problems]) for one VA. funcs: sorted (start, end) of the lifted functions."""
    starts = [f[0] for f in funcs]
    i = bisect.bisect_right(starts, va) - 1
    inside = i >= 0 and funcs[i][0] <= va < funcs[i][1]
    prev = _read(secs, va - 1, 1)
    ins = [f"{x.mnemonic} {x.op_str}".strip() for x, _ in zip(md.disasm(_read(secs, va, 32), va), range(3))]
    where = "START" if inside and funcs[i][0] == va else ("inside %#x-%#x" % funcs[i] if inside else "free")
    info = f"{va:#x}: prev={prev.hex() if prev else None} {where} | {' ; '.join(ins)}"

    sec = _section(secs, va)
    if sec is None or not sec[4]:
        return info, ["outside executable code" + (f" ({sec[0]})" if sec else "")]
    head = _read(secs, va, 2)
    if head[:1] == b"\xcc" or head == b"\0\0":
        return info, ["starts with padding or zero fill"]
    if not ins:
        return info, ["no instruction decodes here"]
    if not inside or funcs[i][0] == va:
        return info, []
    start, end = funcs[i]
    last = None
    for x in md.disasm(_read(secs, start, va - start + 16), start):
        if x.address == va:
            break
        if x.address + x.size > va:
            return info, [f"inside the instruction at 0x{x.address:08X} ({x.mnemonic} {x.op_str})".replace(" )", ")")]
        last = x
    else:
        return info, [f"no linear decode of 0x{start:08X}-0x{end:08X} reaches it"]
    if last is not None and not (last.mnemonic.startswith(("ret", "jmp")) or last.mnemonic in ("int3", "nop")):
        return info, [f"splits 0x{start:08X}-0x{end:08X} after {last.mnemonic} {last.op_str}".rstrip()
                      + " (not after ret/jmp/padding)"]
    return info, []


def run(secs, funcs, vas, out=print):
    bad = 0
    lines = []
    for va in vas:
        info, probs = check(secs, funcs, va)
        out(info)
        for p in probs:
            lines.append(f"PROBLEM 0x{va:08X}: {p}")
        bad += bool(probs)
    for line in lines:
        out(line)
    return 1 if bad else 0


def main(argv):
    secs = load(os.environ.get("GAME_XBE", os.path.join(R, "game/extracted/default.xbe")))
    fpath = os.environ.get("FUNCTIONS_JSON",
                           os.path.join(R, "engine/xboxrecomp/tools/disasm/output/functions.json"))
    funcs = sorted((int(f["start"], 16), int(f["end"], 16)) for f in json.load(open(fpath)))
    return run(secs, funcs, [int(x, 16) for x in argv])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
