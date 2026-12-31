#!/usr/bin/env python3
"""Build data/world.amap from Natural Earth 10m GeoJSON (public domain).

usage: make_map.py <folder with ne_10m_*.json> <output file>
Needs: admin_0_countries_ind (India point-of-view borders), admin_1_states_provinces_lines,
rivers_lake_centerlines, lakes, populated_places_simple.

Format, little endian: b"AMAP", u32 line count, u32 place count, then
  line : u8 layer, u8 level, u16 n, f32 minx miny maxx maxy, n * (f32 x, f32 y)
  place: u8 rank, u8 name length, f32 x, f32 y, name
x and y are Web Mercator, 0..1, y down. Levels run from 0 (far) to 4 (near).
"""
import json, math, struct, sys
from collections import Counter

SRC, OUT = sys.argv[1], sys.argv[2]
COAST, BORDER, STATE, RIVER, LAKE = range(5)
TOL = {0: 2.4e-4, 1: 6e-5, 2: 1.5e-5, 3: 3.8e-6, 4: 1e-6}   # mercator units, about half a pixel
MIN_SIZE = {0: 1.5e-3, 1: 3e-4, 2: 8e-5, 3: 1e-5, 4: 0}      # drop tiny islands far out

def load(n): return json.load(open(f"{SRC}/ne_10m_{n}.json"))["features"]
def merc(p):
    la = max(-85.0, min(85.0, p[1]))
    return ((p[0] + 180) / 360, (1 - math.asinh(math.tan(math.radians(la))) / math.pi) / 2)
def parts(g):
    if not g or not g["coordinates"]: return []
    t, c = g["type"], g["coordinates"]
    return {"LineString": lambda: [c], "MultiLineString": lambda: c, "Polygon": lambda: c,
            "MultiPolygon": lambda: [r for p in c for r in p]}[t]()

def simplify(pts, tol):
    if len(pts) < 3: return pts
    keep = [False] * len(pts); keep[0] = keep[-1] = True; st = [(0, len(pts) - 1)]
    while st:
        a, b = st.pop(); ax, ay = pts[a]; dx, dy = pts[b][0] - ax, pts[b][1] - ay
        L = math.hypot(dx, dy); best, at = tol, -1
        for i in range(a + 1, b):
            px, py = pts[i][0] - ax, pts[i][1] - ay
            d = abs(px * dy - py * dx) / L if L > 1e-12 else math.hypot(px, py)
            if d > best: best, at = d, i
        if at > 0: keep[at] = True; st += [(a, at), (at, b)]
    return [p for p, k in zip(pts, keep) if k]

raw = []
rings = [r for f in load("admin_0_countries_ind") for r in parts(f["geometry"])]
key = lambda a, b: (a, b) if a < b else (b, a)
rnd = lambda p: (round(p[0], 6), round(p[1], 6))
rings = [[rnd(p) for p in r] for r in rings]
cnt = Counter(key(a, b) for r in rings for a, b in zip(r, r[1:]))
done = set()
for r in rings:                                  # an edge used by two countries is a border
    run, kind = [], None
    for a, b in zip(r, r[1:]):
        k = key(a, b); t = BORDER if cnt[k] > 1 else COAST
        if k in done or t != kind:
            if len(run) > 1: raw.append((kind, run))
            run, kind = [], None
        if k in done: continue
        done.add(k)
        if not run: run, kind = [a], t
        run.append(b)
    if len(run) > 1: raw.append((kind, run))
raw += [(STATE, p) for f in load("admin_1_states_provinces_lines") for p in parts(f["geometry"])]
raw += [(RIVER, p) for f in load("rivers_lake_centerlines") for p in parts(f["geometry"])]
raw += [(LAKE, p) for f in load("lakes") for p in parts(f["geometry"])]

body, nl, npts = bytearray(), 0, Counter()
for layer, line in raw:
    m = [merc(p) for p in line]
    size = max(max(c) - min(c) for c in zip(*m))
    for lv in TOL:
        if lv == 0 and layer not in (COAST, BORDER): continue
        if layer in (COAST, LAKE) and size < MIN_SIZE[lv]: continue
        s = simplify(m, TOL[lv])
        for i in range(0, len(s) - 1, 48):
            c = s[i:i + 49]; xs, ys = zip(*c)
            body += struct.pack("<BBH4f", layer, lv, len(c), min(xs), min(ys), max(xs), max(ys))
            for p in c: body += struct.pack("<2f", *p)
            nl += 1; npts[lv] += len(c)
places = []
for f in load("populated_places_simple"):
    p = f["properties"]; n = (p.get("nameascii") or p["name"]).encode("ascii", "ignore")[:40]
    places.append((p["scalerank"], n, merc(f["geometry"]["coordinates"])))
places.sort(key=lambda t: t[0])
for r, n, (x, y) in places: body += struct.pack("<BB2f", r, len(n), x, y) + n
open(OUT, "wb").write(b"AMAP" + struct.pack("<II", nl, len(places)) + body)
print("lines", nl, "points", dict(npts), "places", len(places), "bytes", len(body))
