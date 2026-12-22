#!/usr/bin/env python3
"""Is a VA a safe seed? tools/seedcheck.py [--observed] <va> ...  (.venv: capstone)
Prints the byte before it, its first instructions, and the lifted function it falls inside, then a
`PROBLEM <va>: <reason>` line for each VA that is no plausible entry, and exits 1 if there is any:
outside executable code, no decode, padding or zero fill, inside an instruction of the lifted function it falls in
(decoded linearly from that function's start, as the lifter does), splitting that function in mid-flow (a seed
inside a function is fine only after a ret, jmp or padding), an alias entry into another body's shared tail, inside a
string run of strings.json (XBE data sections can be flagged executable), or a free address with no plausible
prologue (push reg, sub esp, mov reg, [esp+N], mov edi, edi) unless --observed (a run called it).
The disasm output must have been made from GAME_XBE (summary.json binary_sha1), else it exits 2.
Env: GAME_XBE (default game/extracted/default.xbe), FUNCTIONS_JSON (default the toolkit's
tools/disasm/output/functions.json; summary.json and strings.json are read next to it)."""
import bisect, hashlib, json, os, struct, sys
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


def _plausible_prologue(x):
    ops = x.op_str.replace(" ", "")
    return ((x.mnemonic == "push" and x.op_str in ("ebp", "esi", "edi", "ebx", "ecx"))
            or (x.mnemonic == "sub" and ops.startswith("esp,"))
            or (x.mnemonic == "mov" and "[esp" in ops and not ops.startswith("dwordptr["))
            or (x.mnemonic == "mov" and ops == "edi,edi"))


def check(secs, funcs, va, data_runs=(), observed=False, md=Cs(CS_ARCH_X86, CS_MODE_32)):
    """(info line, [problems]) for one VA. funcs: sorted (start, end[, detection_method]) of the lifted functions;
    data_runs: (start, length) of known data (strings.json); observed: a run reached it (seed_icalls)."""
    aliases = {f[0] for f in funcs if len(f) > 2 and f[2] == "tail_jump_alias"}
    bodies = sorted((f[0], f[1]) for f in funcs if f[0] not in aliases)
    starts = [f[0] for f in bodies]
    i = bisect.bisect_right(starts, va) - 1
    inside = i >= 0 and bodies[i][0] <= va < bodies[i][1]
    prev = _read(secs, va - 1, 1)
    decoded = [x for x, _ in zip(md.disasm(_read(secs, va, 32), va), range(3))]
    ins = [f"{x.mnemonic} {x.op_str}".strip() for x in decoded]
    where = ("START" if inside and bodies[i][0] == va else ("inside %#x-%#x" % bodies[i] if inside else "free")
             ) + (" alias" if va in aliases else "")
    info = f"{va:#x}: prev={prev.hex() if prev else None} {where} | {' ; '.join(ins)}"

    sec = _section(secs, va)
    if sec is None or not sec[4]:
        return info, ["outside executable code" + (f" ({sec[0]})" if sec else "")]
    for d_start, d_len in data_runs:
        if d_start <= va < d_start + d_len:
            return info, [f"inside the string at 0x{d_start:08X} ({d_len} bytes)"]
    head = _read(secs, va, 2)
    if head[:1] == b"\xcc" or head == b"\0\0":
        return info, ["starts with padding or zero fill"]
    if not ins:
        return info, ["no instruction decodes here"]
    if not inside:
        if va in aliases or observed or _plausible_prologue(decoded[0]):
            return info, []
        return info, [f"free code with no plausible prologue ({ins[0]}), not observed"]
    start, end = bodies[i]
    if start == va:
        return info, []
    if va in aliases:
        # Seeding the alias splits the body at its shared epilogue: the body above then ends without its tail.
        return info, [f"an alias entry into the shared tail of 0x{start:08X}-0x{end:08X}"]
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


def run(secs, funcs, vas, out=print, data_runs=(), observed=False):
    bad = 0
    lines = []
    for va in vas:
        info, probs = check(secs, funcs, va, data_runs=data_runs, observed=observed)
        out(info)
        for p in probs:
            lines.append(f"PROBLEM 0x{va:08X}: {p}")
        bad += bool(probs)
    for line in lines:
        out(line)
    return 1 if bad else 0


def pairing_problem(xbe_path, functions_path):
    """None if the disasm output next to functions_path was made from xbe_path (summary.json binary_sha1)."""
    try:
        with open(os.path.join(os.path.dirname(functions_path), "summary.json")) as fh:
            recorded = json.load(fh).get("binary_sha1")
    except (OSError, ValueError):
        recorded = None
    if not recorded:
        return "the disasm output records no binary_sha1: re-run tools.disasm on this XBE"
    with open(xbe_path, "rb") as fh:
        have = hashlib.sha1(fh.read()).hexdigest()
    if have != recorded.lower():
        return f"the disasm output was made from another XBE (sha1 {recorded}, this one {have})"
    return None


def main(argv):
    observed = "--observed" in argv
    argv = [a for a in argv if a != "--observed"]
    xbe = os.environ.get("GAME_XBE", os.path.join(R, "game/extracted/default.xbe"))
    fpath = os.environ.get("FUNCTIONS_JSON",
                           os.path.join(R, "engine/xboxrecomp/tools/disasm/output/functions.json"))
    bad = pairing_problem(xbe, fpath)
    if bad:
        print(f"seedcheck: {bad}", file=sys.stderr)
        return 2
    funcs = sorted((int(f["start"], 16), int(f["end"], 16), f.get("detection_method", ""))
                   for f in json.load(open(fpath)))
    try:
        with open(os.path.join(os.path.dirname(fpath), "strings.json")) as fh:
            data_runs = [(int(e["address"], 16), int(e["length"])) for e in json.load(fh)]
    except OSError:
        data_runs = []
    return run(load(xbe), funcs, [int(x, 16) for x in argv], data_runs=data_runs, observed=observed)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
