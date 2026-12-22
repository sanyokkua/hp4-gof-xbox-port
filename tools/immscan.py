#!/usr/bin/env python3
"""tools/immscan.py: missed functions referenced only by an immediate (push imm32 / mov eax, imm32) in code: static initializers
that fill state tables with member-function pointers, callbacks pushed as arguments. Lists targets after int3/ret padding
(or `ret N`) that are no function start in functions.json ("free" = no lifted code at all, a sure [ICALL] miss). Check with seedcheck.py; .venv.
Also lists every `push func; push name` pair (a script engine's C function registered by pointer, e.g. Lua
`lua_register`) whose function is no function start, whatever the byte before it: FlatOut's Settings `__newindex`
followed a jump table, so the padding rule missed it, and every Options change failed as an ICALL miss.
A hit can be a string kept in a library code section (FlatOut: 0x1C8B04, a printf argument): look before seeding.
A `ret N` before a target inside a lifted function must be an instruction of that function's linear decode (c2 xx xx
can be the tail of a longer one); before a target in no lifted function it is a byte heuristic, as int3/ret are.
Usage: tools/immscan.py [repo root, default this one]."""
import sys, os, json, struct, re, bisect
sys.path.insert(0,os.path.dirname(__file__)); from sigmatch import load, read
from capstone import Cs, CS_ARCH_X86, CS_MODE_32


def before(secs, a, n=3):
    """Up to n bytes before a, from the section a is in (fewer at its start)."""
    for nm, v, vs, b in secs:
        if v <= a <= v + len(b):
            lo = max(v, a - n)
            return b[lo - v:a - v]
    return b""


def follows_end(p):
    """p: the (up to) 3 bytes before a target. A function can start after int3 padding, a ret, or a ret N (c2 xx xx:
    a thiscall/stdcall body's end; HP4 GoF's timer callback 0x1EE939 follows a `ret 4`)."""
    return bool(p) and (p[-1] in (0xcc, 0xc3) or (len(p) == 3 and p[0] == 0xc2))


def ret_n_ends_at(secs, rng, a, md=Cs(CS_ARCH_X86, CS_MODE_32)):
    """For a target after c2 xx xx: inside a lifted function, true only if that function's linear decode (from its
    start, as the lifter decodes it) has a `ret N` ending at a; in no lifted function, true (a byte heuristic)."""
    i = bisect.bisect_right([r[0] for r in rng], a) - 1
    if i < 0 or not rng[i][0] < a < rng[i][1]:
        return True
    start = rng[i][0]
    for x in md.disasm(read(secs, start, a - start) or b"", start):
        if x.address + x.size == a:
            return x.mnemonic == "ret" and x.size == 3
    return False


def main():
    R = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..')   # another port's root: read only
    secs=load(os.environ.get('GAME_XBE', os.path.join(R,'game/extracted/default.xbe')))
    fs=json.load(open(os.path.join(R,'engine/xboxrecomp/tools/disasm/output/functions.json')))
    rng=sorted((int(f['start'],16),int(f['end'],16)) for f in fs); st=[r[0] for r in rng]; starts=set(st)
    CODE=('.text','D3D','D3DX','XGRPH','DSOUND','XPP','WMADEC','XACTENG','XNET','XONLINE','XMV')
    code=[(v,v+len(b)) for nm,v,vs,b in secs if nm in CODE]
    def incode(a): return any(s<=a<e for s,e in code)
    tot=0; out={}
    for nm,v,vs,b in secs:
        if nm not in CODE: continue
        for m in re.finditer(rb'(?=(\xb8|\x68)(....))', b, re.S):
            a,=struct.unpack('<I',m.group(2)); 
            if not incode(a): continue
            tot+=1
            if a in starts: continue
            p=before(secs,a)
            if follows_end(p) and (p[-1] in (0xcc,0xc3) or ret_n_ends_at(secs,rng,a)):
                out.setdefault(a,[]).append(v+m.start())
    print('imm refs to code',tot)
    for a in sorted(out): 
        i=bisect.bisect_right(st,a)-1; ins= rng[i][0]<=a<rng[i][1]
        print(hex(a),[hex(x) for x in out[a][:3]], 'inside' if ins else 'free')
    datas=[(v,v+len(b)) for nm,v,vs,b in secs if nm not in CODE]
    def indata(a): return any(s<=a<e for s,e in datas)
    reg={}; nreg=0
    for nm,v,vs,b in secs:
        if nm not in CODE: continue
        for m in re.finditer(rb'(?=\x68(....)\x68(....))', b, re.S):
            f,n=struct.unpack('<II',m.group(1)+m.group(2))
            if not (incode(f) and indata(n)): continue
            nreg+=1
            if f not in starts: reg.setdefault(f,[]).append(v+m.start())
    print('push func; push name pairs',nreg)
    for a in sorted(reg):
        i=bisect.bisect_right(st,a)-1; ins= rng[i][0]<=a<rng[i][1]
        print('registered',hex(a),[hex(x) for x in reg[a][:3]], 'inside' if ins else 'free')


if __name__ == '__main__':
    main()
