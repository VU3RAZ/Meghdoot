#!/usr/bin/env python3
"""Build data/symbols.bin from Xastir's symbols/symbols.dat (GPLv2, The Xastir Group).

usage: make_symbols.py <symbols.dat> <output>
Format: u32 count, then per symbol: u8 table ('/' or '\\'), u8 code, 40*40 RGBA.
The 20x20 originals get a light outline (the map is dark) and are doubled, so they stay crisp.
"""
import struct, sys
PAL = dict(q=0x000000, m=0xFFFFFF, c=0xCCCCCC, j=0xEE0000, h=0x00BFFF, l=0x0000CD, k=0x00CD00, g=0x00008B,
           p=0x454545, i=0x006400, n=0x878787, a=0xCD6500, o=0x5A5A5A, f=0xCD3333, b=0xA020F0, e=0xFF4040,
           d=0xCD0000, r=0x32CD32); PAL["#"] = 0xFFFF00
lines = open(sys.argv[1], encoding="latin1").read().split("\n"); table = ""; out = {}; i = 0
while i < len(lines):
    l = lines[i]; i += 1
    if l.startswith("DONE"): break
    if l.startswith("TABLE "): table = l[6]
    elif l.startswith("APRS ") and table in "/\\" and len(l) > 5:
        rows = [(r + "." * 20)[:20] for r in lines[i:i + 20]]; i += 20
        g = [[PAL.get(c) for c in r] for r in rows]; px = bytearray()
        for y in range(40):
            for x in range(40):
                a, b = y // 2, x // 2; c = g[a][b]
                if c is None:
                    edge = any(0 <= a + u < 20 and 0 <= b + v < 20 and g[a + u][b + v] is not None
                               for u in (-1, 0, 1) for v in (-1, 0, 1))
                    px += b"\xd8\xd2\xc6\xff" if edge else b"\0\0\0\0"
                else: px += bytes([c >> 16, c >> 8 & 255, c & 255, 255])
        out.setdefault((table, l[5]), bytes(px))
with open(sys.argv[2], "wb") as f:
    f.write(struct.pack("<I", len(out)))
    for (t, c), p in out.items(): f.write(bytes([ord(t), ord(c)]) + p)
print(len(out), "symbols")
