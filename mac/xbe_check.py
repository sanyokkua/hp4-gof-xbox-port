#!/usr/bin/env python3
"""Check that a default.xbe is the Harry Potter and the Goblet of Fire USA build this port is made for.

Every section's raw size and the SHA-1 digest stored in its header must match the reference. Region and
media patches (extract-xiso applies one by default) change the certificate and a few .text bytes but leave the stored digests alone, so they still pass; the
script says whether .text is pristine (its data matches its stored digest) or patched (this disc's image is pristine).
The other sections' data must match their stored digests too.
Exit 0 = supported, 5 = Harry Potter, another build or region, 4 = another game, 2 = not an XBE.
    python3 -I mac/xbe_check.py <default.xbe>     (also imported by mac/import_disc.py: check(data))"""
import hashlib, struct, sys

TITLE_ID = 0x45410077
REF = [  # (name, raw size, stored digest), from the USA default.xbe (SHA-1 494e91e2..., title 0x45410077, XDK 5849)
    (".text", 2632484, "12800aef5f1b2e0774d37da53882a90ab790da0d"),
    ("XGRPH", 8340, "34f1b516ccf3d0d49d8ec61decd11f8d56729aa3"),
    ("D3D", 65584, "d07bd5d6ecfbbe31ee4bae131dc81e67b556a4fa"),
    ("D3DX", 1512, "950158fc2e74f51c10036cf1ca654f2cd0f1ca7b"),
    ("DSOUND", 37220, "04d63f4d9742c1428c444339039bba209d8b9666"),
    ("XPP", 31920, "06e59ac20ebd3e87349d60200d1b43b17a104d46"),
    (".rdata", 307096, "51b6fab56a7ba4d989dc269cdb71edb723e6afac"),
    (".data", 208000, "00fafca23ea9ea93a538d1182c270cabb93191f9"),
    ("DOLBY", 29036, "c8c9142dccbd31bdca9a2d94e0acc47c2048d615"),
    ("$$XTINFO", 772, "ae3480e865504c26c15542b14ec30161a3fb52e2"),
    ("$$XTIMAGE", 10240, "6cf5f87ca6e288587bdd34e0103b55c191403c71"),
    ("$$XSIMAGE", 4096, "fffc316616ffab8f51ca64e5040260545cde296e"),
    (".XTLID", 1304, "b97566756ba60889771a30bd4562295414b243a9"),
]

def check(b):
    """(exit code, message) for the bytes of a default.xbe."""
    if b[:4] != b"XBEH":
        return 2, "not an XBE"
    try:
        base, = struct.unpack_from("<I", b, 0x104)
        cert, = struct.unpack_from("<I", b, 0x118)
        count, at = struct.unpack_from("<II", b, 0x11C)
        tid, = struct.unpack_from("<I", b, cert - base + 8)
    except struct.error:
        return 2, "not an XBE"
    if tid != TITLE_ID:
        return 4, f"title {tid:#x}: not Harry Potter Goblet of Fire"
    if count != len(REF):
        return 5, f"Harry Potter Goblet of Fire with {count} sections: another build or region (only the USA disc is supported; PAL is not yet)"
    text_pristine = True
    for i, (name, size, digest) in enumerate(REF):
        o = at - base + i * 56
        raw, rsz = struct.unpack_from("<II", b, o + 12)
        stored = b[o + 36:o + 56]
        if rsz != size or stored.hex() != digest:
            return 5, f"section {name} differs: another build or region (only the USA disc is supported; PAL is not yet)"
        same = hashlib.sha1(struct.pack("<I", rsz) + b[raw:raw + rsz]).digest() == stored
        if name == ".text":
            text_pristine = same
        elif not same:
            return 5, f"section {name}'s data does not match its digest: a modified executable"
    return 0, f"Harry Potter Goblet of Fire USA ({'pristine' if text_pristine else 'media/region-patched'} .text)"


def main(path):
    code, msg = check(open(path, "rb").read())
    print(f"xbe_check: {'OK, ' if code == 0 else ''}{msg}")
    return code

if __name__ == "__main__":
    if len(sys.argv) != 2: sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
