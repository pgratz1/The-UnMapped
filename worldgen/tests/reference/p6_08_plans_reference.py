#!/usr/bin/env python3
"""The test writer's independent reference for P6-08, settlement plans (docs/specs/p6-08-settlement-plans.md r3a;
generator 0.54.0, schema 30, world report v13, 170 streams). Written from the spec text alone, never from the engine's
code or output.

    python3 -B worldgen/tests/reference/p6_08_plans_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py identity [--check] [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py vectors
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py fixtures
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py check-world DB [--tuning small|crowd|nowall|ferry|r2|shipped|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py census DIR [--jobs N] [--no-stone]
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py dump DB SETTLEMENT [--tuning ...]
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py draw DB SETTLEMENT OUT.png [--scale S]
    python3 -B worldgen/tests/reference/p6_08_plans_reference.py selfcheck [--inputs DIR]

What it holds:
  - D16, rnd, off, bearing (2); the kit fields of 14 and the tuning of 15 with their shipped values; the fixtures of 27.4;
  - the ground at sub-cell points (6): bilinear heights, open water, the river test (L-P3), separation;
  - the pre-pass (5), centre, entries, axis, rays, footprint, surface (7), build ring, walls and gates (8), streets,
    ring, grid, splitting and bridges (9), the raster (10), the square and landmarks (11), districts (12), the row values,
    quays and landing stages (13), the blob codec (4), the kit rows, the meta keys and the `[plans]` lines (16, 20);
  - the reader checks PL0 to PL7 on model worlds (18);
  - the hand grids of worldgen/tests/data/plans/grids.txt (inputs injected, each with hand-worked expects);
  - `check-world DB`: on a 0.53.0 or earlier world (no `plans` stage) it computes every plan and checks the invariants of
    24; on a 0.54.0 world it also compares the stored rows, parts, kits and meta with the recomputation;
  - `census DIR`: the targets PN1, PN3 to PN11 and PN13 of 25 over the worlds `*.db` of a folder (`--no-stone` for worlds without the
    rock stage: stone is then 0 and not compared).
Readings where the spec is open are R-1 to R-n in docs/reviews/p6-08-tests-notes.md (marked `R-n` below); r3a wrote
R-1 to R-23 into its text, and R-24 on are the r3 section of the notes.
Integers only. Scalars are Python ints; numpy int64 arrays use `//` and `%` (floor division and its non-negative
remainder, as the spec's div and mod); no value below reaches 2^62. Never regenerate a golden file to make a C++ test pass.
"""

import hashlib
import os
import sqlite3
import struct
import subprocess
import sys
import tomllib

import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import core_reference as core  # noqa: E402  (P0-01 stream_key, hash_words)
import p6_07a_rock_reference as rk  # noqa: E402  (decode_fast, the layer codec)

VERSION = "0.54.0"
SCHEMA = 30
REPORT_HEADER = "# worldgen report v13"
STREAM_COUNT = 170
STREAMS = (("derive.plans.shape", 169), ("derive.plans.layout", 170))
TAG_HIST = None   # set below from p3_names_reference
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08-plans.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "plans")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-08", "tests-r3")
INPUTS = os.path.join(OUT, "in")
CLI_053 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-08-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

import p3_names_reference as names  # noqa: E402  (P3-02 4.1 draw)


def draw(key, w0, a, b, k):
    return names.draw(key, w0, a, b, k)


def as_i64(u):
    u &= (1 << 64) - 1
    return u - (1 << 64) if u >= (1 << 63) else u


class Fatal(Exception):
    pass


# --- 2: D16, rnd, off, bearing --------------------------------------------------------------------------------------
DX = (0, 392, 724, 946, 1024, 946, 724, 392, 0, -392, -724, -946, -1024, -946, -724, -392)
DY = (-1024, -946, -724, -392, 0, 392, 724, 946, 1024, 946, 724, 392, 0, -392, -724, -946)
DXa = np.array(DX, dtype=np.int64)
DYa = np.array(DY, dtype=np.int64)
D8 = ((1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1))   # P1-00 2.3: E, SE, S, SW, W, NW, N, NE


def rnd(a, n):
    return (2 * a + n) // (2 * n)


def off(r, k):
    k %= 16
    return (rnd(r * DX[k], 1024), rnd(r * DY[k], 1024))


def off_arr(r, k):
    """off for an int64 array of radii and one k."""
    k %= 16
    return (2 * r * DX[k] + 1024) // 2048, (2 * r * DY[k] + 1024) // 2048


def add(a, b):
    return (a[0] + b[0], a[1] + b[1])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1])


def norm2(a):
    return a[0] * a[0] + a[1] * a[1]


def cross(a, b):
    return a[0] * b[1] - a[1] * b[0]


def bearing(v):
    if v == (0, 0):
        raise Fatal("bearing of the zero vector")
    best, bk = None, 0
    for k in range(16):
        d = v[0] * DX[k] + v[1] * DY[k]
        if best is None or d > best:
            best, bk = d, k
    return bk


def isqrt(n):
    import math
    return math.isqrt(n)


def cyc(a, b):
    d = (a - b) % 16
    return min(d, 16 - d)


# --- 14: kits; 15: tuning -------------------------------------------------------------------------------------------
RACE_KEYS = ("dwarf", "elf", "faerie", "goblin", "human", "orc")
KIT_FIELDS = (("size", 100, 1500), ) + tuple(("ray_%d" % i, 100, 2000) for i in range(16)) + (
    ("jitter", 0, 500), ("max_grade", 50, 3000), ("above", 50, 1000), ("weave", 0, 1), ("ring", 0, 900),
    ("grid", 0, 64), ("street", 2, 12), ("wall_kind", 0, 4), ("walled", 0, 31), ("wall_inset", 0, 16),
    ("core", 100, 900), ("home_use", 2, 8), ("clear", 0, 1000), ("thin", 0, 96), ("square", 0, 2000), ("lanes", 0, 8))
assert len(KIT_FIELDS) == 33   # 14: 16 rays and 17 others
KIT_NAMES = tuple(f[0] for f in KIT_FIELDS)
_KIT_COLS = {   # 14, columns dwarf elf faerie goblin human orc
    "size": (900, 1000, 600, 900, 1000, 1000), "jitter": (60, 200, 100, 300, 80, 20),
    "max_grade": (1500, 600, 600, 800, 400, 350), "above": (300, 1000, 1000, 600, 1000, 1000),
    "weave": (0, 1, 1, 1, 1, 0), "ring": (0, 525, 500, 0, 500, 0), "grid": (0, 0, 0, 0, 0, 24),
    "street": (6, 5, 3, 4, 6, 8), "wall_kind": (2, 4, 0, 3, 2, 1), "walled": (28, 8, 0, 16, 28, 30),
    "wall_inset": (4, 6, 0, 2, 4, 2), "core": (500, 350, 500, 300, 350, 300), "home_use": (6, 2, 7, 8, 2, 2),
    "clear": (1000, 600, 0, 1000, 1000, 1000), "thin": (24, 48, 16, 24, 32, 40),
    "square": (500, 800, 600, 0, 1000, 1200), "lanes": (0, 2, 0, 1, 1, 0)}
ORC_RAYS = (750, 812, 1061, 812) * 4


def shipped_kits():
    kits = {}
    for i, key in enumerate(RACE_KEYS):
        k = {n: v[i] for n, v in _KIT_COLS.items()}
        rays = ORC_RAYS if key == "orc" else (1000,) * 16
        for j in range(16):
            k["ray_%d" % j] = rays[j]
        kits[key] = k
    return kits


def kit_problem(k):
    """The loader bounds of 14 (R-9: messages not spelled by the spec; the test asks that a message names the field)."""
    for n, lo, hi in KIT_FIELDS:
        if n not in k:
            return "%s missing" % n
        v = k[n]
        if not lo <= v <= hi:
            return "%s out of range" % n
        if n == "grid" and v != 0 and v < 12:
            return "grid out of range"
        if n == "home_use" and v not in (2, 6, 7, 8):
            return "home_use out of range"
    return ""


KINDS = ("hamlet", "village", "town", "city", "fortress")
_T = [("r_min_" + k, 4, 200, v) for k, v in zip(KINDS, (16, 25, 50, 90, 30))]
_T += [("r_max_" + k, 4, 200, v) for k, v in zip(KINDS, (28, 46, 92, 140, 56))]
_T += [("area_m2", 1, 100, 8), ("ray_cap", 1000, 1500, 1080), ("gap_m", 2, 32, 4), ("step_m", 4, 16, 8)]
_T += [("sectors_" + k, 0, 8, v) for k, v in zip(KINDS, (0, 4, 4, 8, 4))]
_T += [("square_" + k, 0, 60, v) for k, v in zip(KINDS, (0, 12, 20, 30, 16))]
_T += [("seat_" + k, 0, 60, v) for k, v in zip(KINDS, (12, 16, 24, 32, 24))]
_T += [("temple_m", 6, 48, 16), ("guild_m", 6, 48, 12), ("order_m", 6, 48, 16), ("library_m", 6, 48, 12)]
_T += [("slot_1", 100, 900, 250), ("slot_2", 100, 900, 450), ("slot_3", 100, 900, 650)]
_T += [("wall_m", 1, 8, 3), ("ring_min_m", 0, 200, 30), ("grid_min_run", 2, 40, 4), ("reach_m", 0, 200, 64)]
_T += [("river_hw_%d" % i, 0, 32000, v) for i, v in zip(range(1, 12), (1400, 2000, 2850, 4000, 5650, 8000, 11300,
                                                                       16000, 22650, 32000, 32000))]
_T += [("decay_years_%d" % i, 0, 100000, v) for i, v in zip((1, 2, 3), (100, 500, 1500))]   # R-10: no range in 15
_T += [("decay_inner_%d" % i, 0, 1000, v) for i, v in zip((1, 2, 3, 4), (1000, 500, 0, 0))]
_T += [("decay_outer_%d" % i, 0, 1000, v) for i, v in zip((1, 2, 3, 4), (1000, 700, 300, 0))]
_T += [("floor_walled", 0, 1, 1)]
_T += [("gates_min_" + k, 0, 8, v) for k, v in zip(KINDS, (0, 2, 3, 4, 2))]   # r3: 8.1
_T += [("river_step_mm", 0, 100000, 5000), ("turn_mm", 0, 10000, 85), ("straight_m", 0, 64, 24),
       ("spike", 0, 2000, 1350), ("grid_river_stop", 0, 1, 1), ("landmark_search", 0, 1, 1)]
TUNING_FIELDS = tuple(_T)
TUNING_NAMES = tuple(f[0] for f in TUNING_FIELDS)
assert len(TUNING_FIELDS) == 74   # 15: 63 of r2 and 11 new
R3_FIELDS = tuple(n for n in TUNING_NAMES[63:])
COUNTERS = ("empty", "landmarks_unplaced", "floor_applied", "rays_cut")   # 16: the counter is separate (R-1)
META_KEYS = tuple(sorted(set("plans." + n for n in TUNING_NAMES + COUNTERS)))
assert len(META_KEYS) == 78


def shipped_tuning():
    return {n: v for n, _lo, _hi, v in TUNING_FIELDS}


def tuning_problem(t):
    for n, lo, hi, _v in TUNING_FIELDS:
        if n not in t:
            return "%s missing" % n
        if not lo <= t[n] <= hi:
            return "%s out of range" % n
        if n.startswith("sectors_") and t[n] not in (0, 4, 8):
            return "%s out of range" % n
        if n == "spike" and 0 < t[n] < 1000:
            return "spike out of range"
    return ""


def plans_order(t):
    """Data check `plans_order` (15): every failing message, joined by '; '."""
    out = []
    for k in KINDS:
        if t["r_min_" + k] > t["r_max_" + k]:
            out.append("plans: r_min_%s is above r_max_%s" % (k, k))
    if not t["slot_1"] < t["slot_2"] < t["slot_3"]:
        out.append("plans: slots are not ascending")
    if not t["decay_years_1"] < t["decay_years_2"] < t["decay_years_3"]:
        out.append("plans: decay years are not ascending")
    if any(t["river_hw_%d" % i] > t["river_hw_%d" % (i + 1)] for i in range(1, 11)):
        out.append("plans: river half widths descend")
    return "; ".join(out)


FIXTURES = {   # 27.4: (tuning edits, kit edits); plans-ferry is the shipped values on the ferry data root
    "small": ({}, {}),
    "crowd": (dict([("gap_m", 2)] + [("r_min_" + k, v) for k, v in zip(KINDS, (28, 46, 92, 140, 56))]), {}),
    "nowall": ({}, {key: {"walled": 0} for key in RACE_KEYS}),
    "ferry": ({}, {}),
    # 27.4 plans-r2: every field new in r3 at 0, every kit's lanes 0 and the human ring 0: the r2 rules (but see R-24)
    "r2": (dict((n, 0) for n in R3_FIELDS), dict([(key, {"lanes": 0}) for key in RACE_KEYS if key != "human"] +
                                                [("human", {"lanes": 0, "ring": 0})])),
}


def fixture_tuning(name):
    t = shipped_tuning()
    t.update(FIXTURES[name][0])
    return t


def fixture_kits(name):
    kits = shipped_kits()
    for key, e in FIXTURES[name][1].items():
        kits[key].update(e)
    return kits


def tuning_for(name):
    if name in FIXTURES:
        return fixture_tuning(name), fixture_kits(name)
    t = shipped_tuning()
    kits = shipped_kits()
    p = os.path.join(name, "derive", "plans.toml")
    if os.path.exists(p):
        with open(p, "rb") as f:
            d = tomllib.load(f)
        t.update({k: v for k, v in d.items() if k in TUNING_NAMES})
    kd = os.path.join(name, "plan_kits")
    if os.path.isdir(kd):
        for fn in sorted(os.listdir(kd)):
            with open(os.path.join(kd, fn), "rb") as f:
                d = tomllib.load(f)
            for key, v in d.get("plan_kit", {}).items():
                kits.setdefault(key, {}).update(v)
    return t, kits


# --- 4: the blob ----------------------------------------------------------------------------------------------------
def leb(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            out.append(b | 0x80)
        else:
            out.append(b)
            return bytes(out)


def zz(a):
    return 2 * a if a >= 0 else -2 * a - 1


def unzz(z):
    return z >> 1 if z % 2 == 0 else -((z + 1) >> 1)


def encode_points(pts):
    out = bytearray(leb(len(pts)))
    if pts:
        out += leb(zz(pts[0][0])) + leb(zz(pts[0][1]))
        for i in range(1, len(pts)):
            out += leb(zz(pts[i][0] - pts[i - 1][0])) + leb(zz(pts[i][1] - pts[i - 1][1]))
    return bytes(out)


def decode_points(b):
    """The strict decoder: refuses a non-minimal varint and trailing bytes (PL3). Returns None when refused."""
    pos = 0

    def var():
        nonlocal pos
        v, sh, start = 0, 0, pos
        while True:
            if pos >= len(b):
                raise ValueError("short")
            c = b[pos]
            pos += 1
            v |= (c & 0x7F) << sh
            sh += 7
            if not c & 0x80:
                break
        if pos - start > 1 and b[pos - 1] == 0:
            raise ValueError("not minimal")
        return v
    try:
        n = var()
        pts = []
        if n:
            u, v = unzz(var()), unzz(var())
            pts.append((u, v))
            for _ in range(n - 1):
                u += unzz(var())
                v += unzz(var())
                pts.append((u, v))
        if pos != len(b):
            return None
        return pts
    except ValueError:
        return None


# --- the world file -------------------------------------------------------------------------------------------------
class World:
    pass


def decode_chain(blob):
    """P6-03 13.2."""
    pos = 0

    def var():
        nonlocal pos
        v, sh = 0, 0
        while True:
            c = blob[pos]
            pos += 1
            v |= (c & 0x7F) << sh
            sh += 7
            if not c & 0x80:
                return v
    n = var()
    if n == 0:
        return []
    x, y = var(), var()
    cells = [(x, y)]
    codes = []
    for byte in blob[pos:]:
        codes += [byte & 15, byte >> 4]
    for c in codes[:n - 1]:
        x, y = x + D8[c][0], y + D8[c][1]
        cells.append((x, y))
    return cells


LAYERS = ("elevation", "water", "river", "flow_dir", "rock_district")


def load_world(path):
    c = sqlite3.connect("file:%s?mode=ro&immutable=1" % os.path.abspath(path), uri=True)
    try:
        w = World()
        w.path = path
        w.meta = dict(c.execute("SELECT key, value FROM meta").fetchall())
        w.seed = int(w.meta["seed"])
        w.stages = w.meta.get("stages", "").split(",")
        w.version = w.meta.get("generator_version", "")
        w.E = int(w.meta["history_end_year"])   # P6-05 L-K3
        w.layers = {}
        for name, data in c.execute("SELECT name, data FROM layer ORDER BY id"):
            if name in LAYERS:
                w.layers[name] = rk.decode_fast(bytes(data))[3]
        w.n = isqrt(len(w.layers["elevation"]))

        def tab(name):
            return c.execute("SELECT count(*) FROM sqlite_schema WHERE name = ?", (name,)).fetchone()[0] > 0
        q = lambda s: [tuple(r) for r in c.execute(s)]  # noqa: E731
        w.races = q("SELECT id, key FROM race ORDER BY id")
        w.settlements = q("SELECT id, x, y, founder_civ, founded_year, owner_civ, kind, population, ruined_year, "
                          "ending FROM settlement ORDER BY id")
        w.census = q("SELECT settlement, year, owner_civ, kind, population FROM settlement_census "
                     "ORDER BY settlement, year")
        w.shares = q("SELECT settlement, race, year, share FROM settlement_race ORDER BY settlement, race, year")
        w.civs = q("SELECT id, race, capital, ended_year FROM civilization ORDER BY id")
        w.sites = q("SELECT id, kind, x, y, settlement, origin_year, ended_year FROM site ORDER BY id")
        w.dsites = q("SELECT id, kind, x, y, settlement, origin_year, origin_event FROM derived_site ORDER BY id") \
            if tab("derived_site") else []
        w.figures = q("SELECT id, role, death_event, death_settlement FROM figure ORDER BY id") if tab("figure") else []
        w.roads = []
        if tab("road"):
            for r in c.execute("SELECT id, kind, width, from_settlement, to_settlement, built_year, ended_year, trace, "
                               "points FROM road ORDER BY id"):
                w.roads.append(tuple(r[:8]) + (decode_chain(bytes(r[8])),))
        w.rock_rows = {r[0]: r for r in q("SELECT id, rock_type FROM rock_district")} if tab("rock_district") else None
        w.stored = None
        if tab("site_plan"):
            w.stored = (q("SELECT * FROM plan_kit ORDER BY race"), q("SELECT * FROM site_plan ORDER BY id"),
                        q("SELECT * FROM plan_part ORDER BY plan, seq"))
    finally:
        c.close()
    return w


# --- 6: the ground --------------------------------------------------------------------------------------------------
class Ground:
    def __init__(self, n, elev, water, river, flow, t):
        self.n = n
        e = np.asarray(elev, dtype=np.int64).reshape(n, n)
        self.hmm = np.where(e > 0, 40 * e, 100 * e)   # P1-07 height_mm
        self.water = np.asarray(water, dtype=np.int64).reshape(n, n)
        rv = np.asarray(river, dtype=np.int64).reshape(n, n)
        fl = np.asarray(flow, dtype=np.int64).reshape(n, n)
        ys, xs = np.mgrid[0:n, 0:n]
        bx, by = xs.copy(), ys.copy()
        for code, (dx, dy) in enumerate(D8):
            m = (fl == code) & (xs + dx >= 0) & (xs + dx < n) & (ys + dy >= 0) & (ys + dy < n)
            bx[m] += dx
            by[m] += dy
        self.bx, self.by = 16 * bx + 8, 16 * by + 8
        hw = np.array([0] + [t["river_hw_%d" % i] for i in range(1, 12)], dtype=np.int64)
        self.hw = hw[np.clip(rv, 1, 11)]   # R-11: a class below 1 on a water-1 cell reads as class 1
        self.M = 16 * n - 1

    def h(self, X, Y):
        X = np.asarray(X, dtype=np.int64)
        Y = np.asarray(Y, dtype=np.int64)
        n = self.n
        x0, fx = (X - 8) // 16, (X - 8) % 16
        y0, fy = (Y - 8) // 16, (Y - 8) % 16
        xa, xb = np.clip(x0, 0, n - 1), np.clip(x0 + 1, 0, n - 1)
        ya, yb = np.clip(y0, 0, n - 1), np.clip(y0 + 1, 0, n - 1)
        H = self.hmm
        return (H[ya, xa] * (16 - fx) * (16 - fy) + H[ya, xb] * fx * (16 - fy) + H[yb, xa] * (16 - fx) * fy +
                H[yb, xb] * fx * fy) // 256

    def h1(self, X, Y):
        return int(self.h(np.array([X]), np.array([Y]))[0])

    def in_map(self, X, Y):
        return (X >= 0) & (Y >= 0) & (X <= self.M) & (Y <= self.M)

    def open_water(self, X, Y):
        X = np.asarray(X, dtype=np.int64)
        Y = np.asarray(Y, dtype=np.int64)
        cx = np.clip(X // 16, 0, self.n - 1)
        cy = np.clip(Y // 16, 0, self.n - 1)
        wv = self.water[cy, cx]
        return (wv >= 2) | ~self.in_map(X, Y)

    def river(self, X, Y):
        X = np.asarray(X, dtype=np.int64)
        Y = np.asarray(Y, dtype=np.int64)
        n = self.n
        px, py = X // 16, Y // 16
        out = np.zeros(X.shape, dtype=bool)
        if X.size == 0:
            return out
        x0, x1 = max(0, int(px.min()) - 3), min(n - 1, int(px.max()) + 3)
        y0, y1 = max(0, int(py.min()) - 3), min(n - 1, int(py.max()) + 3)
        if x0 > x1 or y0 > y1 or not (self.water[y0:y1 + 1, x0:x1 + 1] == 1).any():
            return out   # no river cell within reach (a shortcut only: the test below would find none)
        ys, xs = np.nonzero(self.water[y0:y1 + 1, x0:x1 + 1] == 1)
        for cy_, cx_ in zip((ys + y0).tolist(), (xs + x0).tolist()):   # each river cell, the points within 3 cells
            sel = (np.abs(px - cx_) <= 3) & (np.abs(py - cy_) <= 3)
            if not sel.any():
                continue
            Xs, Ys = X[sel], Y[sel]
            ax, ay = 16 * cx_ + 8, 16 * cy_ + 8
            bx, by = int(self.bx[cy_, cx_]), int(self.by[cy_, cx_])
            hw = int(self.hw[cy_, cx_])
            ux, uy = bx - ax, by - ay
            L2 = ux * ux + uy * uy
            qx, qy = Xs - ax, Ys - ay
            if L2 == 0:
                hit = (qx * qx + qy * qy) * 1000000 <= hw * hw
            else:
                t = qx * ux + qy * uy
                pa = qx * qx + qy * qy
                pb = (Xs - bx) ** 2 + (Ys - by) ** 2
                cr = qx * uy - qy * ux
                d2m = np.where(t <= 0, pa * L2, np.where(t >= L2, pb * L2, cr * cr))
                hit = d2m * 1000000 <= hw * hw * L2
            out[sel] |= hit
        return out

    def wet(self, X, Y):
        return self.open_water(X, Y) | self.river(X, Y)


def river_scalar(P, A, B, hw):
    """6, river test for one channel (A, B, hw in mm): for the vectors and the unit tests."""
    L2 = norm2(sub(B, A))
    if L2 == 0:
        return norm2(sub(P, A)) * 1000000 <= hw * hw
    t = (P[0] - A[0]) * (B[0] - A[0]) + (P[1] - A[1]) * (B[1] - A[1])
    if t <= 0:
        d2m = norm2(sub(P, A)) * L2
    elif t >= L2:
        d2m = norm2(sub(P, B)) * L2
    else:
        d2m = cross(sub(P, A), sub(B, A)) ** 2
    return d2m * 1000000 <= hw * hw * L2


# --- 7.4: the inside test (vectorised over points) ------------------------------------------------------------------
def inside_arr(V, C, PX, PY):
    """PX, PY int64 arrays of plan units; V the 16 ring points, C the centre."""
    out = np.zeros(np.asarray(PX).shape, dtype=bool)
    for k in range(16):
        a, b = V[k], V[(k + 1) % 16]
        a2 = cross(sub(a, C), sub(b, C))
        if a2 == 0:
            continue
        sg = 1 if a2 > 0 else -1
        c1 = (a[0] - C[0]) * (PY - C[1]) - (a[1] - C[1]) * (PX - C[0])
        c2 = (b[0] - a[0]) * (PY - a[1]) - (b[1] - a[1]) * (PX - a[0])
        c3 = (C[0] - b[0]) * (PY - b[1]) - (C[1] - b[1]) * (PX - b[0])
        out |= (c1 * sg >= 0) & (c2 * sg >= 0) & (c3 * sg >= 0)
    return out


def on_ring_arr(V, PX, PY):
    """P on an edge V_k V_{k+1} of the ring (the polygon's boundary, also where the triangles are degenerate)."""
    out = np.zeros(np.asarray(PX).shape, dtype=bool)
    for k in range(16):
        a, b = V[k], V[(k + 1) % 16]
        c = (b[0] - a[0]) * (PY - a[1]) - (b[1] - a[1]) * (PX - a[0])
        out |= (c == 0) & (np.minimum(a[0], b[0]) <= PX) & (PX <= np.maximum(a[0], b[0])) & \
            (np.minimum(a[1], b[1]) <= PY) & (PY <= np.maximum(a[1], b[1]))
    return out


def inside1(V, C, P):
    """7.4 for one point (Python integers)."""
    for k in range(16):
        a, b = V[k], V[(k + 1) % 16]
        a2 = (a[0] - C[0]) * (b[1] - C[1]) - (a[1] - C[1]) * (b[0] - C[0])
        if a2 == 0:
            continue
        c1 = (a[0] - C[0]) * (P[1] - C[1]) - (a[1] - C[1]) * (P[0] - C[0])
        c2 = (b[0] - a[0]) * (P[1] - a[1]) - (b[1] - a[1]) * (P[0] - a[0])
        c3 = (C[0] - b[0]) * (P[1] - b[1]) - (C[1] - b[1]) * (P[0] - b[0])
        if a2 > 0:
            if c1 >= 0 and c2 >= 0 and c3 >= 0:
                return True
        elif c1 <= 0 and c2 <= 0 and c3 <= 0:
            return True
    return False


# --- 8: samples of a polyline ---------------------------------------------------------------------------------------
def samples(Q):
    """Returns (samples, index of each point of Q in the samples)."""
    out, idx = [], []
    for i in range(len(Q) - 1):
        idx.append(len(out))
        dx, dy = Q[i + 1][0] - Q[i][0], Q[i + 1][1] - Q[i][1]
        ni = max(abs(dx), abs(dy))
        if ni < 1:
            continue
        for t in range(ni):
            out.append((Q[i][0] + rnd(dx * t, ni), Q[i][1] + rnd(dy * t, ni)))
    idx.append(len(out))
    out.append(Q[-1])
    return out, idx


def split_open(Q, bad):
    """9.3 for an open polyline: bad[i] per sample. Returns the parts (lists of points)."""
    S, idx = samples(Q)
    if not any(bad):
        return [list(Q)]
    parts = []
    i = 0
    while i < len(S):
        if bad[i]:
            i += 1
            continue
        j = i
        while j + 1 < len(S) and not bad[j + 1]:
            j += 1
        if j - i + 1 >= 2:
            pts = [S[i]] + [Q[q] for q in range(len(Q)) if i < idx[q] < j] + [S[j]]
            parts.append(pts)
        i = j + 1
    return parts


def split_closed(Q, bad_fn):
    """8 wall runs (and a ring street, R-14): Q closed (first = last). bad_fn(samples) -> list of bools."""
    S, idx = samples(Q)
    bad = bad_fn(S)
    if not any(bad):
        return [list(Q)]
    T = len(S) - 1   # the last sample repeats the first
    S, bad = S[:T], bad[:T]
    first = bad.index(True)
    order = [(first + 1 + i) % T for i in range(T)]
    parts = []
    i = 0
    while i < T:
        if bad[order[i]]:
            i += 1
            continue
        j = i
        while j + 1 < T and not bad[order[j + 1]]:
            j += 1
        if j - i + 1 >= 2:
            lo = first + 1 + i
            hi = first + 1 + j
            inner = []
            for q in range(len(Q) - 1):   # each W_k once, in ring order from the run's start (R-6)
                pos = idx[q]
                for base in (pos, pos + T):
                    if lo < base < hi:
                        inner.append((base, q))
            inner.sort()
            parts.append([S[order[i]]] + [Q[q] for _b, q in inner] + [S[order[j]]])
        i = j + 1
    return parts


# --- the pre-pass (5) -----------------------------------------------------------------------------------------------
class Pre:
    pass


class Ctx:
    pass


def kit_of(ctx, race):
    key = ctx.race_key.get(race)
    if key is None or key not in ctx.kits:
        raise Fatal("no kit for race %s" % race)
    return ctx.kits[key]


def prepass(w, t, kits, draws=None):
    ctx = Ctx()
    ctx.w, ctx.t, ctx.kits, ctx.n, ctx.E = w, t, kits, w.n, w.E
    ctx.race_key = {r[0]: r[1] for r in w.races}
    ctx.draws = draws
    civ = {c[0]: c for c in w.civs}
    ctx.civ = civ
    census = {}
    for r in w.census:
        census.setdefault(r[0], []).append(r)
    shares = {}
    for r in w.shares:
        shares.setdefault(r[0], []).append(r)
    S = []
    for st in w.settlements:
        sid, x, y, fciv, fy, owner, kind, pop, ry, ending = st
        if not (fy <= w.E and (ry is None or fy < ry)):
            continue
        p = Pre()
        p.id, p.x, p.y = sid, x, y
        p.O = (16 * x + 8, 16 * y + 8)
        p.standing = ry is None
        p.Y = w.E if p.standing else ry - 1
        p.ruined_year, p.ending = ry, ending
        p.kind, p.pop, p.owner = kind, pop, owner
        if not p.standing:
            prev = [r for r in census.get(sid, []) if r[1] < ry]
            if prev:
                last = prev[-1]
                p.owner, p.kind, p.pop = last[2], last[3], last[4]
        p.F = civ[fciv][1] if fciv in civ else None
        p.W = civ[p.owner][1] if p.owner in civ else p.F
        if p.F is None:   # R-12: a settlement with no founder civilization takes its owner's race
            p.F = p.W
        sh = {}
        for r in shares.get(sid, []):
            if r[2] <= p.Y:
                sh[r[1]] = r[3]
        p.shares = sorted(((r, v) for r, v in sh.items() if v > 0), key=lambda a: (-a[1], a[0]))
        if p.F is None:   # 2 (r3): no founder and no owner: the first share race, else the smallest race id with a kit
            if p.shares:
                p.F = p.shares[0][0]
            else:
                p.F = min(r for r, key in ctx.race_key.items() if key in kits)
            p.W = p.F
        if not p.shares:
            p.shares = [(p.W, 1000)]
        kn = KINDS[p.kind - 1]
        R0 = min(max(isqrt(p.pop * t["area_m2"] * 1000 // 3142), t["r_min_" + kn]), t["r_max_" + kn])
        p.R = R0 * kit_of(ctx, p.F)["size"] // 1000
        p.Rcap = p.R * t["ray_cap"] // 1000
        kw = kit_of(ctx, p.W)
        p.walled = 1 if kw["wall_kind"] > 0 and (kw["walled"] >> (p.kind - 1)) & 1 else 0
        S.append(p)
    ctx.S = S
    ctx.floor_applied = 0
    if t["floor_walled"] == 1 and not any(p.walled for p in S):
        cands = [p for p in S if p.standing and kit_of(ctx, p.W)["wall_kind"] > 0]
        if cands:
            best = min(cands, key=lambda p: (-p.R, p.id))
            best.walled = 1
            ctx.floor_applied = 1
    # separation neighbours (6)
    gap = t["gap_m"]
    Os = np.array([p.O for p in S], dtype=np.int64).reshape(-1, 2)
    for i, p in enumerate(S):
        d2 = (Os[:, 0] - p.O[0]) ** 2 + (Os[:, 1] - p.O[1]) ** 2
        lim = 2 * (p.Rcap + 48) + gap
        nb = []
        for j in np.nonzero(d2 < (lim + 1) ** 2)[0]:
            if j == i:
                continue
            D = isqrt(int(d2[j]))
            if D < lim:
                nb.append((S[j].O, D))
        p.nb = nb
    # reserved cells (5.4) and burial grounds (P6-04 6.5)
    at = {}
    for s_ in w.sites:
        at.setdefault((s_[2], s_[3]), []).append((s_[1], s_[4]))
    for d in w.dsites:
        at.setdefault((d[2], d[3]), []).append((d[1], d[4]))
    ctx.site_at = at
    ruler_death = {}
    for f in w.figures:
        if f[1] == 1:
            ruler_death.setdefault((f[2], f[3]), True)
    ctx.burial = {}
    for d in w.dsites:   # R-13: a tomb is a ruler's when a ruler died in its origin event at its settlement
        if d[1] == 13 and d[4] != 0 and (d[6], d[4]) in ruler_death and d[4] not in ctx.burial:
            ctx.burial[d[4]] = d
    ctx.by_id = {p.id: p for p in S}
    ctx.roads_of = {}
    for r in w.roads:
        ctx.roads_of.setdefault(r[3], []).append(r)
        if r[4] != r[3]:
            ctx.roads_of.setdefault(r[4], []).append(r)
    ctx.sites_of = {}
    for s_ in w.sites:
        ctx.sites_of.setdefault(s_[4], []).append(s_)
    water = w.layers["water"]
    ctx.ground = Ground(w.n, w.layers["elevation"], water, w.layers["river"], w.layers["flow_dir"], t)
    ctx.K_shape = core.stream_key(w.seed, STREAMS[0][0])
    ctx.K_lay = core.stream_key(w.seed, STREAMS[1][0])
    return ctx


def reserved_mask(ctx, p, X, Y):
    """5.4 for map points (arrays)."""
    cx = np.clip(X // 16, 0, ctx.n - 1)
    cy = np.clip(Y // 16, 0, ctx.n - 1)
    cells = set()
    x0, x1, y0, y1 = int(cx.min()), int(cx.max()), int(cy.min()), int(cy.max())
    for (x, y), lst in ctx.site_at.items():
        if x0 <= x <= x1 and y0 <= y <= y1 and any(k != 11 and st != p.id for k, st in lst):
            cells.add((x, y))
    b = ctx.burial.get(p.id)
    if b is not None:
        cells.add((b[2], b[3]))
    m = np.zeros(X.shape, dtype=bool)
    for (x, y) in cells:
        m |= (cx == x) & (cy == y)
    return m


def allowed(p, X, Y, gap):
    X = np.asarray(X, dtype=np.int64)
    Y = np.asarray(Y, dtype=np.int64)
    ok = np.ones(X.shape, dtype=bool)
    ds = (X - p.O[0]) ** 2 + (Y - p.O[1]) ** 2
    for O, D in p.nb:
        f = (X - O[0]) ** 2 + (Y - O[1]) ** 2 - ds
        ok &= f >= gap * D
    return ok


def in_force_site(s_, Y):
    return s_[5] <= Y and (s_[6] is None or Y < s_[6])


def in_force_road(r, Y):
    return r[5] <= Y and (r[6] is None or Y < r[6])


# --- one plan (7 to 13) ---------------------------------------------------------------------------------------------
class Plan:
    pass


def plot_corners(S, h, ax):
    out = []
    for a, b in ((1, 1), (1, -1), (-1, -1), (-1, 1)):
        u = off(a * h, ax)
        v = off(b * h, ax + 4)
        out.append((S[0] + u[0] + v[0], S[1] + u[1] + v[1]))
    return out


def in_plot(cs, PX, PY):
    sg = 0
    for i in range(4):
        sg += cross(cs[i], cs[(i + 1) % 4])
    sg = 1 if sg > 0 else -1
    m = np.ones(np.asarray(PX).shape, dtype=bool)
    for i in range(4):
        a, b = cs[i], cs[(i + 1) % 4]
        c = (b[0] - a[0]) * (PY - a[1]) - (b[1] - a[1]) * (PX - a[0])
        m &= c * sg >= 0
    return m


def spikes(w, spike):
    """7.3 (L-P9): one pass over the walked values, all rays at once; `spike` 0 leaves them."""
    if spike == 0:
        return list(w)
    tr = [min(w[k], ((w[(k - 1) % 16] + w[(k + 1) % 16]) * spike // 2000) // 2 * 2) for k in range(16)]
    # guard (L-P16): a trim that cuts the across-extent to under 3/5 is dropped for the whole plan
    if 5 * max(tr[k] + tr[k + 8] for k in range(8)) < 3 * max(w[k] + w[k + 8] for k in range(8)):
        return list(w)
    return tr


def field_gate_rays(entry_rays, b, dry, r, k0, gmin):
    """8.1 (L-P5): the rays of the field gates in the order they are added. dry[k]: W_k is dry."""
    rays = list(entry_rays)
    added = []
    while len(rays) < gmin:
        free = [k for k in range(16) if k not in rays and b[k] > 0 and dry[k]]
        if not free:
            break
        if not rays:
            k = min(free, key=lambda k: (cyc(k, k0), -r[k], k))
        else:
            k = min(free, key=lambda k: (-min(cyc(k, q) for q in rays), -r[k], k))
        rays.append(k)
        added.append(k)
    return added


def near_boundary(Q, P, closed=True):
    """2: P is near (1.5 m) the boundary of the polygon (closed) or polyline Q."""
    n = len(Q)
    sides = [(Q[0], Q[0])] if n == 1 else [(Q[i], Q[(i + 1) % n]) for i in range(n if closed else n - 1)]
    for A, B in sides:
        L2 = norm2(sub(B, A))
        tt = (P[0] - A[0]) * (B[0] - A[0]) + (P[1] - A[1]) * (B[1] - A[1])
        if tt <= 0:
            if 4 * norm2(sub(P, A)) <= 9:
                return True
        elif tt >= L2:
            if 4 * norm2(sub(P, B)) <= 9:
                return True
        elif 4 * cross(sub(B, A), sub(P, A)) ** 2 <= 9 * L2:
            return True
    return False


class Box:
    """Per-plan masks over the integer plan points of the box C +- M (M = max r + 24): open water, river, built (8) and
    the footprint. Only lookups: every value is the spec's test at that point (6, 7.4, 8)."""

    def __init__(self, g, O, C, V, Wr, M):
        self.x0, self.y0, self.M = C[0] - M, C[1] - M, M
        u = np.arange(C[0] - M, C[0] + M + 1, dtype=np.int64)
        v = np.arange(C[1] - M, C[1] + M + 1, dtype=np.int64)
        UU, VV = np.meshgrid(u, v)
        self.U, self.V = UU, VV
        self.ow = g.open_water(O[0] + UU, O[1] + VV)
        self.riv = g.river(O[0] + UU, O[1] + VV)
        self.wet = self.ow | self.riv
        self.built = inside_arr(Wr, C, UU, VV)
        self.n = 2 * M + 1

    def at(self, mask, P, out=False):
        i, j = P[1] - self.y0, P[0] - self.x0
        if 0 <= i < self.n and 0 <= j < self.n:
            return bool(mask[i, j])
        return out

    def disc(self, S, width, extra=0):
        """Box points q with 4|q - s|^2 <= (width + extra)^2 for a sample s of S."""
        m = np.zeros(self.U.shape, dtype=bool)
        if not S:
            return m
        ww = width + extra
        R = ww // 2 + 1
        q = np.array(S, dtype=np.int64)
        for dy in range(-R, R + 1):
            for dx in range(-R, R + 1):
                if 4 * (dx * dx + dy * dy) > ww * ww:
                    continue
                i = q[:, 1] + dy - self.y0
                j = q[:, 0] + dx - self.x0
                ok = (i >= 0) & (i < self.n) & (j >= 0) & (j < self.n)
                m[i[ok], j[ok]] = True
        return m


def plan_for(ctx, p):
    t, g, w = ctx.t, ctx.ground, ctx.w
    kF, kW = kit_of(ctx, p.F), kit_of(ctx, p.W)
    O = p.O
    kn = KINDS[p.kind - 1]
    pl = Plan()
    pl.p = p
    pl.parts = []
    pl.cut = 0
    pl.unplaced = 0
    pl.empty = False
    pl.spike_emptied = False
    pl.C = (0, 0)
    pl.k0 = 0
    pl.r = [0] * 16
    pl.w = [0] * 16
    pl.weave_turns = []
    pl.placed = {}
    pl.below = []
    pl.gates = []
    pl.lane_log = []
    pl.grid_river_stops = 0
    gap = t["gap_m"]

    def okpt(P):
        X, Y = O[0] + P[0], O[1] + P[1]
        a = np.array([X]), np.array([Y])
        return bool(g.in_map(*a)[0] and not g.wet(*a)[0] and allowed(p, *a, gap)[0])
    # 7.1
    C = None
    for P in [(0, 0)] + [off(r, k) for r in range(4, 49, 4) for k in range(16)]:
        if okpt(P):
            C = P
            break
    if C is None:
        pl.empty = True
        return finish(ctx, pl)
    pl.C = C
    OC = add(O, C)
    # 7.2 entries
    entries = []   # (ray, cls, is_site, id, Q)
    for r in sorted(ctx.roads_of.get(p.id, []), key=lambda r: r[0]):
        if r[1] not in (1, 2, 3) or not in_force_road(r, p.Y) or not r[8]:
            continue   # R-2: a road with no cells (trace 0) gives no entry
        chain = r[8] if r[3] == p.id else r[8][::-1]
        Xe = None
        for c in chain[1:]:
            cc = (16 * c[0] + 8, 16 * c[1] + 8)
            if norm2(sub(cc, OC)) >= (p.Rcap + 16) ** 2:
                Xe = cc
                break
        if Xe is None:
            Xe = (16 * chain[-1][0] + 8, 16 * chain[-1][1] + 8)
        v = sub(Xe, OC)
        ray = bearing(v) if v != (0, 0) else 0   # R-3
        entries.append((ray, r[2], 0, r[0], None))
    for s_ in ctx.sites_of.get(p.id, []):
        if s_[1] == 10 and in_force_site(s_, p.Y):
            Q = (16 * s_[2] + 8, 16 * s_[3] + 8)
            v = sub(Q, OC)
            entries.append((bearing(v) if v != (0, 0) else 0, 2, 1, s_[0], Q))
    gates = {}
    for e in entries:
        gates.setdefault(e[0], []).append(e)
    gate_list = []
    for ray in sorted(gates):
        es = gates[ray]
        roads = [e[3] for e in es if e[2] == 0]
        sites = [e for e in es if e[2] == 1]
        ref = min(roads) if roads else min(e[3] for e in sites)
        gate_list.append({"ray": ray, "cls": max(e[1] for e in es), "ref": ref, "field": False,
                          "harbours": sorted((e[3], e[4]) for e in sites)})
    k0 = min(entries, key=lambda e: (-e[1], e[2], e[3]))[0] if entries else 0   # R-4
    pl.k0 = k0
    # 7.3 rays: walk, then spikes
    jit = kF["jitter"]
    walk, Rk_l = [], []
    for k in range(16):
        dv = ctx.draws(p.id, k) if ctx.draws else draw(ctx.K_shape, p.id, k, 0, 0)
        jk = dv % (2 * jit + 1) - jit
        fk = min(max(kF["ray_%d" % ((k - k0) % 16)] + jk, 100), t["ray_cap"])
        Rk = (p.R * fk // 1000) // 2 * 2
        Rk_l.append(Rk)
        wk = 0
        if Rk >= 2:
            rs = np.arange(2, Rk + 1, 2, dtype=np.int64)
            ox, oy = off_arr(rs, k)
            X, Y = O[0] + C[0] + ox, O[1] + C[1] + oy
            hh = g.h(X, Y)
            hprev = np.concatenate(([g.h1(O[0] + C[0], O[1] + C[1])], hh[:-1]))
            ok = g.in_map(X, Y) & ~g.open_water(X, Y) & allowed(p, X, Y, gap) & \
                (np.abs(hh - hprev) <= 2 * kF["max_grade"])
            bad = np.nonzero(~ok)[0]
            nok = len(rs) if len(bad) == 0 else int(bad[0])
            wk = 2 * nok
        walk.append(wk)
    r_k = spikes(walk, t["spike"])
    pl.cut = sum(1 for k in range(16) if r_k[k] < Rk_l[k])   # cut after spikes (7.3)
    pl.w, pl.r, pl.Rk = walk, r_k, Rk_l
    V = [add(C, off(r_k[k], k)) for k in range(16)]
    pl.V = V
    if all(r == 0 for r in r_k):
        pl.empty = True
        pl.spike_emptied = any(x > 0 for x in walk)
        return finish(ctx, pl)
    parts = pl.parts   # [kind, use, race, width, ref, points]
    parts.append([1, 0, p.F, 0, 0, V])
    above = kF["above"]
    if above < 1000:
        parts.append([2, 0, p.F, 0, 0, [add(C, off((r_k[k] * above // 1000) // 2 * 2, k)) for k in range(16)]])
    Kp = [add(C, off(r_k[k] * kF["core"] // 1000, k)) for k in range(16)]   # 7.4 core polygon
    # 8 build ring
    b = [r_k[k] if above == 1000 else (r_k[k] * above // 1000) // 2 * 2 for k in range(16)]
    if p.walled:
        b = [max(0, x - kW["wall_inset"]) for x in b]
    Wr = [add(C, off(b[k], k)) for k in range(16)]
    pl.b, pl.Wr = b, Wr
    box = Box(g, O, C, V, Wr, max(r_k) + 24)

    def built(PX, PY):
        return inside_arr(Wr, C, PX, PY)

    def built1(P):
        return inside1(Wr, C, P)

    def arr(S):
        return np.array([q[0] for q in S], dtype=np.int64) + O[0], np.array([q[1] for q in S], dtype=np.int64) + O[1]

    def wet_s(S):
        return list(g.wet(*arr(S)))

    def ow_s(S):
        return list(g.open_water(*arr(S)))

    def riv_s(S):
        return list(g.river(*arr(S)))
    # 8.1 field gates
    dryW = [not box.at(box.wet, Wr[k], True) for k in range(16)]
    for k in range(16):   # L-P19: dry land 16 m beyond the build ring (inside the map, not open water)
        if dryW[k]:
            Pq = add(C, off(b[k] + 16, k))
            xq, yq = np.array([O[0] + Pq[0]], dtype=np.int64), np.array([O[1] + Pq[1]], dtype=np.int64)
            dryW[k] = bool(g.in_map(xq, yq)[0]) and not bool(g.open_water(xq, yq)[0])
    for k in field_gate_rays([gt["ray"] for gt in gate_list], b, dryW, r_k, k0, t["gates_min_" + kn]):
        gate_list.append({"ray": k, "cls": 1, "ref": 0, "field": True, "harbours": []})
    gate_list.sort(key=lambda gt: gt["ray"])
    pl.gates = gate_list
    entry_rays = [gt["ray"] for gt in gate_list if not gt["field"]]
    # walls
    walls = []
    if p.walled and not all(q == C for q in Wr):
        for run in split_closed(Wr + [Wr[0]], wet_s):
            walls.append([3, kW["wall_kind"], p.W, t["wall_m"], 0, run])
    parts += walls
    st = kF["street"]

    def wid(cls):
        return st if cls == 2 else max(2, st - 2)
    for gt in gate_list:   # 8.2
        k = gt["ray"]
        G = Wr[k]
        width = wid(gt["cls"])
        half = width // 2 + 1
        o = off(half, k + 4)
        parts.append([4, 3 if gt["field"] else gt["cls"], p.W, width, gt["ref"], [sub(G, o), add(G, o)]])   # R-5
    # 9.1 main streets
    sq = (t["square_" + kn] * kF["square"] // 1000) // 2 * 2
    if sq < 6:
        sq = 0   # R-7: no square, stop = max(step, 2)
    step = t["step_m"]
    stop = max(step, sq // 2 + 2)
    sm = t["straight_m"]
    raw = []   # (points, width, use, ref, closed)
    for gt in gate_list:
        k = gt["ray"]
        P0 = Wr[k]
        pts = [P0]
        Pi, d = P0, (k + 8) % 16
        i = 0
        dirs = []
        while True:
            dd = norm2(sub(C, Pi))
            if dd <= stop * stop or i >= p.Rcap // 4 + 8:
                break
            if sm > 0 and dd <= sm * sm and not any(ow_s(samples([Pi, C])[0])):
                break   # L-P8: straight into the centre
            ks = bearing(sub(C, Pi))
            cands = [ks] + ([ks - 1, ks + 1] if kF["weave"] == 1 else [])
            best = None
            hP = g.h1(O[0] + Pi[0], O[1] + Pi[1])
            for kk in cands:
                kk %= 16
                Q = add(Pi, off(step, kk))
                if not box.at(box.built, Q) or box.at(box.ow, Q, True):
                    continue
                if norm2(sub(C, Q)) > dd - step * step // 4:
                    continue
                key = abs(g.h1(O[0] + Q[0], O[1] + Q[1]) - hP) + t["turn_mm"] * cyc(kk, d) + \
                    (t["river_step_mm"] if box.at(box.riv, Q) else 0)
                if best is None or key < best[0]:
                    best = (key, Q, kk)
            if best is None:
                break
            Pi, d = best[1], best[2]
            dirs.append(d)
            pts.append(Pi)
            i += 1
        if pts[-1] != C:
            pts.append(C)
        if kF["weave"] == 1 and len(dirs) >= 4:
            prev = [(k + 8) % 16] + dirs[:-1]
            pl.weave_turns.append(any(dirs[a] != prev[a] for a in range(len(dirs))))
        if len(pts) >= 2:
            raw.append((pts, wid(gt["cls"]), 1, gt["ref"], False))
        for sid, Q in gt["harbours"]:   # R-8: one quay lead per harbour of the gate, ref the harbour site
            Qh = sub(Q, O)
            if not inside1(V, C, Qh):
                raw.append(([Qh, P0], st, 4, sid, False))
    # 9.2 ring
    sw = max(2, st - 2)
    if kF["ring"] > 0 and p.R >= t["ring_min_m"]:
        rp = [add(C, off((b[k] * kF["ring"] // 1000) // 2 * 2, k)) for k in range(16)] + [None]
        rp[16] = rp[0]
        ded = [rp[0]]
        for q in rp[1:]:
            if q != ded[-1]:
                ded.append(q)
        raw.append((ded, sw, 2, 0, True))

    # 9.3 split by open water
    def split_street(pts, width, use, ref, closed):
        if closed:
            runs = split_closed(pts, ow_s) if len(pts) >= 2 else []
        else:
            S0, _ = samples(pts)
            runs = split_open(pts, ow_s(S0))
        out = []
        for run in runs:
            if len(samples(run)[0]) < 2:
                continue   # a run under 2 samples is dropped (also a piece of equal points, R-14)
            out.append([5, use, p.F, width, ref, run])
        return out

    def bridges_of(s5):
        out = []
        Sx, _ = samples(s5[5])
        rv = riv_s(Sx)
        i = 0
        while i < len(Sx):
            if not rv[i]:
                i += 1
                continue
            j = i
            while j + 1 < len(Sx) and rv[j + 1]:
                j += 1
            a = Sx[i - 1] if i > 0 else Sx[0]
            bb = Sx[j + 1] if j + 1 < len(Sx) else Sx[-1]
            out.append([6, s5[1], s5[2], s5[3], 0, [a, bb]])
            i = j + 1
        return out
    streets_a = []
    for pts, width, use, ref, closed in raw:
        streets_a += split_street(pts, width, use, ref, closed)
    br_a = [bridges_of(s5) for s5 in streets_a]
    # 10 raster
    M2 = (max(r_k) + 8) // 2
    ii = np.arange(-M2, M2 + 1, dtype=np.int64)
    JJ, II = np.meshgrid(ii, ii, indexing="ij")
    RX, RY = C[0] + 2 * II, C[1] + 2 * JJ
    r_inside = inside_arr(V, C, RX, RY)
    r_built = built(RX, RY)
    r_dry = ~g.wet(O[0] + RX, O[1] + RY)
    r_res = reserved_mask(ctx, p, O[0] + RX, O[1] + RY)
    line = np.zeros(RX.shape, dtype=bool)

    def mark(samp, width):
        if not samp:
            return
        q = np.array(samp, dtype=np.int64)
        i0 = (q[:, 0] - C[0]) // 2
        j0 = (q[:, 1] - C[1]) // 2
        R = width // 4 + 2
        for dj in range(-R, R + 1):
            for di in range(-R, R + 1):
                i_, j_ = i0 + di, j0 + dj
                px, py = C[0] + 2 * i_, C[1] + 2 * j_
                hit = (4 * ((px - q[:, 0]) ** 2 + (py - q[:, 1]) ** 2) <= width * width) & \
                    (np.abs(i_) <= M2) & (np.abs(j_) <= M2)
                line[j_[hit] + M2, i_[hit] + M2] = True
    for s5, bl in zip(streets_a, br_a):   # (1) the streets of 9.1 and the ring, with their bridges
        mark(samples(s5[5])[0], s5[3])
        for b6 in bl:
            mark(samples(b6[5])[0], b6[3])
    for wl in walls:   # (2)
        mark(samples(wl[5])[0], t["wall_m"])
    plots = []   # [use, ref, race, corners, mask]

    def plot_mask():
        m = np.zeros(RX.shape, dtype=bool)
        for pq in plots:
            m |= pq[4]
        return m

    def square_fits(cs):   # 11.1 (also the seat at the square's slot)
        if not all(built1(c) for c in cs):
            return None
        m = in_plot(cs, RX, RY)
        if (m & ~(r_built & r_dry & ~r_res & ~plot_mask())).any():
            return None
        return m
    square = None
    if sq >= 6:
        for a in (sq, (3 * sq // 4) // 2 * 2, (sq // 2) // 2 * 2):
            if a < 6:
                continue
            cs = plot_corners(C, a // 2, k0)
            m = square_fits(cs)
            if m is not None:
                square = [10, 0, p.F, cs, m]
                plots.append(square)
                break
    # 11.2
    lms = []
    bt = ctx.burial.get(p.id)
    if bt is not None and bt[5] <= p.Y:
        cc = (16 * bt[2] + 8 - O[0], 16 * bt[3] + 8 - O[1])
        if inside1(V, C, cc):
            lms.append(("burial", bt[0], cc))
    seat = [c for c in ctx.w.civs if c[2] == p.id and (not p.standing or (c[3] is None and c[0] == p.owner))]
    if seat:
        lms.append(("seat", seat[0][0], None))   # R-15: the smallest such civilization
    for kind, name in ((6, "temple"), (8, "guild"), (9, "order"), (4, "library")):
        for s_ in ctx.sites_of.get(p.id, []):
            if s_[1] == kind and in_force_site(s_, p.Y):
                lms.append((name, s_[0], None))
    use_of = {"burial": 16, "seat": 11, "temple": 12, "guild": 13, "order": 14, "library": 15}
    side_of = {"seat": t["seat_" + kn], "temple": t["temple_m"], "guild": t["guild_m"], "order": t["order_m"],
               "library": t["library_m"]}

    def slot_list(rhos):
        return [(k, rho, add(C, off(r_k[k] * rho // 1000, k))) for rho in rhos for k in range(16)]
    slots1 = slot_list((t["slot_1"], t["slot_2"], t["slot_3"]))
    slots2 = slot_list(range(100, 901, 50))

    def gdist(k):   # entry gates only (r3, 11.2)
        return min(cyc(k, kg) for kg in entry_rays) if entry_rays else 8

    def key(name, sl):
        k, rho, S = sl
        if name == "seat":
            return (-g.h1(O[0] + S[0], O[1] + S[1]), rho, k)
        if name == "temple":
            return (norm2(sub(S, C)), k, rho)
        if name == "guild":
            return (gdist(k), norm2(sub(S, C)), k, rho)
        if name == "order":
            return (gdist(k), -rho, k)
        return (-rho, k)

    def search(name, slots, sizes):
        for a in sizes:
            free = r_inside & r_dry & ~r_res & ~line & ~plot_mask()
            fit = []
            for sl in slots:
                cs = plot_corners(sl[2], a // 2, sl[0])
                if above == 1000:
                    if not all(built1(c) for c in cs):
                        continue
                elif not all(inside1(V, C, c) for c in cs):
                    continue
                m = in_plot(cs, RX, RY)
                if (m & ~free).any():
                    continue
                fit.append((key(name, sl), sl, cs, m))
            if fit:
                return min(fit, key=lambda f: f[0])
        return None
    pl.seat_stage = 0
    for name, ref, cc in lms:
        race = p.F if name == "burial" else p.W
        if name == "burial":
            cs = plot_corners(cc, 8, 0)   # R-16
            plots.append([16, ref, race, cs, in_plot(cs, RX, RY)])
            continue
        a0 = side_of[name]
        sizes = [a for a in (a0, (3 * a0 // 4) // 2 * 2, (a0 // 2) // 2 * 2) if a >= 6]
        best = search(name, slots1, sizes)
        stage = 1
        if best is None and t["landmark_search"] == 1:   # L-P10: the wide search
            best = search(name, slots2, sizes)
            stage = 2
        done = best is not None
        if done:
            plots.append([use_of[name], ref, race, best[2], best[3]])
        elif name == "seat" and (square is not None or t["landmark_search"] == 1):   # stage 3
            if square is not None:
                plots.remove(square)
                square = None
            for a in sizes:
                cs = plot_corners(C, a // 2, k0)
                m = square_fits(cs)
                if m is not None:
                    plots.append([11, ref, race, cs, m])
                    done = True
                    stage = 3
                    break
        if name == "seat" and done:
            pl.seat_stage = stage
        if not done:
            pl.unplaced += 1
    for pq in plots:
        if not all(built1(c) for c in pq[3]):
            pl.below.append(pq[0])
    pl.plots = plots
    # 9.2 grid (L-P15: after the landmarks; it stops at plots and reserved cells), with 9.3 for its streets
    raw_g = []
    if kF["grid"] > 0:
        gg = kF["grid"]
        M = max(b)
        J = M // gg
        Me = M // 2 * 2
        ts = np.arange(-Me, Me + 1, 2, dtype=np.int64)
        for a in (k0, k0 + 4):
            for j in range(-J, J + 1):
                B = add(C, off(j * gg, a + 4))
                ox, oy = off_arr(ts, a)
                SX, SY = B[0] + ox, B[1] + oy
                good = built(SX, SY) & ~g.open_water(O[0] + SX, O[1] + SY)
                for pq in plots:
                    good &= ~in_plot(pq[3], SX, SY)
                good &= ~reserved_mask(ctx, p, O[0] + SX, O[1] + SY)
                if t["grid_river_stop"] == 1 and j != 0:
                    rv = g.river(O[0] + SX, O[1] + SY)
                    if (good & rv).any():
                        pl.grid_river_stops += 1
                    good &= ~rv
                i = 0
                L = len(ts)
                while i < L:
                    if not good[i]:
                        i += 1
                        continue
                    jj = i
                    while jj + 1 < L and good[jj + 1]:
                        jj += 1
                    if jj - i + 1 >= t["grid_min_run"]:
                        raw_g.append(([(int(SX[i]), int(SY[i])), (int(SX[jj]), int(SY[jj]))], sw, 3, 0, False))
                    i = jj + 1
    streets_g = []
    for pts, width, use, ref, closed in raw_g:
        streets_g += split_street(pts, width, use, ref, closed)
    # 9.4 lanes (computed after 11.2; they see the plots and the grid)
    lanes = []
    nl = kF["lanes"]
    if nl > 0:
        wl = max(2, st - 2)
        warren = kF["ring"] == 0
        pp = np.array([(int(x), int(y)) for x, y in zip(RX[plot_mask()], RY[plot_mask()])],
                      dtype=np.int64).reshape(-1, 2)
        plot_near = box.disc([tuple(q) for q in pp], wl)   # not plot-clear
        meet = np.zeros(box.U.shape, dtype=bool)
        for s5 in streets_a + streets_g:   # the laid pieces (R-24: street parts, not bridges)
            meet |= box.disc(samples(s5[5])[0], s5[3], 3)
        ok_b = box.built & ~box.wet & ~plot_near

        def ok1(q):
            return box.at(ok_b, q)

        def seg_ok(A, B):
            return all(ok1(q) for q in samples([A, B])[0])
        gate_rays = {gt["ray"] for gt in gate_list}
        for i in range(16):
            if i % nl:
                continue
            k = (k0 + i) % 16
            if k in gate_rays or b[k] <= 0:
                continue
            r0 = ((b[k] - t["wall_m"] - wl) // 2) * 2
            P0 = add(C, off(r0, k))
            if r0 <= 0 or not ok1(P0) or box.at(meet, P0) or (warren and inside1(Kp, C, P0)):
                pl.lane_log.append((i, "start", []))
                continue
            pts, Pi, d = [P0], P0, (k + 8) % 16
            end, joined = None, False
            ii_ = 0
            while True:
                if ii_ >= p.Rcap // 4 + 8:
                    break
                dd = norm2(sub(C, Pi))
                if sm > 0 and dd <= sm * sm and seg_ok(Pi, C):
                    seg_end, kk = C, d
                else:
                    ks = bearing(sub(C, Pi))
                    cands = [ks] + ([ks - 1, ks + 1] if kF["weave"] == 1 else [])
                    best = None
                    hP = g.h1(O[0] + Pi[0], O[1] + Pi[1])
                    for c_ in cands:
                        c_ %= 16
                        Q = add(Pi, off(step, c_))
                        if norm2(sub(C, Q)) > dd - step * step // 4 or not seg_ok(Pi, Q):
                            continue
                        kq = abs(g.h1(O[0] + Q[0], O[1] + Q[1]) - hP) + t["turn_mm"] * cyc(c_, d)
                        if best is None or kq < best[0]:
                            best = (kq, Q, c_)
                    if best is None:
                        break
                    seg_end, kk = best[1], best[2]
                for q in samples([Pi, seg_end])[0][1:]:
                    if box.at(meet, q):
                        end, joined = q, True
                        break
                    if warren and inside1(Kp, C, q):
                        end = q
                        break
                if end is not None:
                    break
                pts.append(seg_end)
                Pi, d = seg_end, kk
                ii_ += 1
                if seg_end == C:
                    break
            lane = pts + ([end] if end is not None else [])
            longe = norm2(sub(lane[-1], P0)) >= (2 * step) ** 2
            if longe and (joined or warren):
                lanes.append([5, 5, p.F, wl, 0, lane])
                meet |= box.disc(samples(lane)[0], wl, 3)
                pl.lane_log.append((i, "kept" if joined else "kept_blind", lane))
            else:
                pl.lane_log.append((i, "short" if not longe else "blind", lane))
    pl.lanes = lanes
    streets = streets_a + streets_g + lanes
    bridges = []
    for si, s5 in enumerate(streets):
        if s5[1] == 5:
            continue   # lanes skip 9.3
        for b6 in (br_a[si] if si < len(streets_a) else bridges_of(s5)):
            bridges.append((si, b6))
    # 12 districts
    nsec = t["sectors_" + kn]
    districts = []
    if nsec == 0:
        districts.append([8, kF["home_use"], p.F, 0, 0, list(V)])
    else:
        districts.append([8, 5 if p.kind == 5 else 1, p.F, 0, 0, list(Kp)])
        wsec = 16 // nsec
        races = sector_races(p.shares, nsec)
        for j in range(nsec):
            aj = k0 + j * wsec
            poly = [V[(aj + q) % 16] for q in range(wsec + 1)] + [Kp[(aj + wsec - q) % 16] for q in range(wsec + 1)]
            race = races[j]
            use = 3 if any((kg - aj) % 16 < wsec for kg in entry_rays) else kit_of(ctx, race)["home_use"]
            districts.append([8, use, race, 0, 0, poly])
    districts = [dd for dd in districts if any(q != dd[5][0] for q in dd[5])]
    # 13 quays, landings
    quays = []
    for gt in gate_list:
        for sid, Q in gt["harbours"]:
            qx, qy = (Q[0] - 8) // 16, (Q[1] - 8) // 16
            for dx, dy in D8:
                x2, y2 = qx + dx, qy + dy
                if 0 <= x2 < ctx.n and 0 <= y2 < ctx.n and ctx.ground.water[y2, x2] == 3:
                    Qh = sub(Q, O)
                    quays.append([9, 0, p.W, 0, sid, [Qh, add(Qh, (8 * dx, 8 * dy))]])   # R-17: race W_s
                    break
    landings = []
    mr = max(r_k)
    for r in sorted(ctx.roads_of.get(p.id, []), key=lambda r: r[0]):
        if r[7] != 4 or not in_force_road(r, p.Y) or not r[8]:
            continue
        fc = ferry_cells(ctx, r[8])
        if fc is None:
            continue
        La, Wa, Wb, Lb = fc
        L, Wc = (La, Wa) if r[3] == p.id else (Lb, Wb)   # R-18: the b side faces last_water
        cL = (16 * L[0] + 8, 16 * L[1] + 8)
        if norm2(sub(cL, OC)) <= (mr + t["reach_m"]) ** 2:
            c0 = sub(cL, O)
            landings.append([10, 0, p.W, 0, r[0], [c0, add(c0, (8 * (Wc[0] - L[0]), 8 * (Wc[1] - L[1])))]])
    # order and seq (13)
    seq0 = len(parts)
    street_seq = [seq0 + 1 + i for i in range(len(streets))]
    parts += streets
    for si, b6 in bridges:
        b6[4] = street_seq[si]
        parts.append(b6)
    for pq in plots:
        parts.append([7, pq[0], pq[2], 0, pq[1], pq[3]])
    parts += districts + quays + landings
    pl.streets, pl.bridges, pl.districts, pl.quays, pl.landings = streets, bridges, districts, quays, landings
    pl.Kp = Kp
    return finish(ctx, pl)


def ferry_cells(ctx, chain):
    wat = ctx.ground.water
    idx = [i for i, (x, y) in enumerate(chain) if wat[y, x] >= 2]
    if not idx or idx[0] == 0 or idx[-1] == len(chain) - 1:
        return None
    return chain[idx[0] - 1], chain[idx[0]], chain[idx[-1]], chain[idx[-1] + 1]


def sector_races(shares, n):
    q = [(r, v * n) for r, v in shares]
    base = {r: x // 1000 for r, x in q}
    left = n - sum(base.values())
    order = sorted(range(len(q)), key=lambda i: (-(q[i][1] % 1000), i))
    extra = {r: 0 for r, _ in q}
    i = 0
    while left > 0:   # R-19: more sectors left than races: the order repeats
        extra[q[order[i % len(order)]][0]] += 1
        left -= 1
        i += 1
    out = []
    for r, _ in q:
        out += [r] * (base[r] + extra[r])
    return out[:n]


def decay_band(t, age):
    return 1 + sum(1 for i in (1, 2, 3) if t["decay_years_%d" % i] <= age)


def finish(ctx, pl):
    p, t = pl.p, ctx.t
    kW = kit_of(ctx, p.W)
    if p.standing:
        decay = 0
    else:
        decay = decay_band(t, ctx.E - p.ruined_year)
    di = 1000 if decay == 0 else t["decay_inner_%d" % decay]
    do = 1000 if decay == 0 else t["decay_outer_%d" % decay]
    stone = 0
    w = ctx.w
    if w.rock_rows is not None and "rock_district" in w.layers:
        d = int(w.layers["rock_district"][p.y * ctx.n + p.x])
        stone = w.rock_rows[d][1] if d in w.rock_rows else 0
    pl.row = [None, 4, p.id, p.F, p.W, p.Y, p.x, p.y, 1000, pl.C[0], pl.C[1], p.R, pl.k0, p.walled, decay,
              0 if p.standing else p.ending, stone, kW["clear"] * di // 1000, kW["thin"] * do // 1000,
              as_i64(draw(ctx.K_lay, 0, p.id, 0, 0))]
    return pl


# --- the whole stage ------------------------------------------------------------------------------------------------
class Result:
    pass


def derive(w, t, kits, draws=None):
    ctx = prepass(w, t, kits, draws)
    plans = []
    for i, p in enumerate(ctx.S):
        pl = plan_for(ctx, p)
        pl.row[0] = i + 1
        plans.append(pl)
    res = Result()
    res.ctx, res.plans = ctx, plans
    res.rows = [tuple(pl.row) for pl in plans]
    res.parts = []
    for pl in plans:
        for s, pt in enumerate(pl.parts):
            res.parts.append((pl.row[0], s + 1, pt[0], pt[1], pt[2], pt[3], pt[4], encode_points(pt[5])))
    used = sorted({p.F for p in ctx.S} | {p.W for p in ctx.S})
    res.kit_rows = []
    for rid, key in ctx.w.races:
        if key in kits:
            k = kits[key]
            rays = b"".join(struct.pack("<H", k["ray_%d" % i]) for i in range(16))
            res.kit_rows.append((rid, key, k["size"], rays) + tuple(k[n] for n in KIT_NAMES[17:]))
    res.used_races = used
    res.counters = {"empty": sum(1 for pl in plans if pl.empty),
                    "landmarks_unplaced": sum(pl.unplaced for pl in plans),
                    "floor_applied": ctx.floor_applied, "rays_cut": sum(pl.cut for pl in plans)}
    return res


def meta_values(t, res):
    m = {"plans." + k: v for k, v in t.items() if k in TUNING_NAMES}
    for k, v in res.counters.items():
        m["plans." + k] = v
    return [(k, str(m[k])) for k in META_KEYS]


# --- 20: the [plans] lines ------------------------------------------------------------------------------------------
def across_of(pts):
    return max(isqrt(norm2(sub(pts[k], pts[k + 8]))) for k in range(8))


def plans_lines(w, res):
    rows, parts = res.rows, res.parts
    byplan = {}
    for pt in parts:
        byplan.setdefault(pt[0], []).append(pt)
    kinds_at = {pl.row[0]: pl.p.kind for pl in res.plans}
    cnt = lambda k, u=None: sum(1 for pt in parts if pt[2] == k and (u is None or pt[3] == u))  # noqa: E731
    mixed = sum(1 for pid, ps in byplan.items() if len({pt[4] for pt in ps if pt[2] == 8}) >= 2)
    walled = sum(1 for pid, ps in byplan.items() if any(pt[2] == 3 for pt in ps))
    acr = {}
    for pid, ps in byplan.items():
        fp = [pt for pt in ps if pt[2] == 1]
        if fp:
            acr[pid] = across_of(decode_points(fp[0][7]))
    stand = sorted(acr[r[0]] for r in rows if r[14] == 0 and kinds_at[r[0]] in (3, 4) and r[0] in acr)
    nonempty = sum(1 for r in rows if r[0] in byplan)
    kit_races = [kr[0] for kr in res.kit_rows]
    c = res.counters
    return ["[plans]", "plans = %d" % len(rows), "standing = %d" % sum(1 for r in rows if r[14] == 0),
            "ruins = %d" % sum(1 for r in rows if r[14] >= 1),
            "by_kit = %s" % "/".join(str(sum(1 for r in rows if r[3] == k)) for k in kit_races),
            "two_kit = %d" % sum(1 for r in rows if r[3] != r[4]), "mixed = %d" % mixed, "walled = %d" % walled,
            "gates = %d" % cnt(4), "field_gates = %d" % cnt(4, 3), "streets = %d" % cnt(5), "lanes = %d" % cnt(5, 5),
            "bridges = %d" % cnt(6),
            "landmarks = %s" % "/".join(str(cnt(7, u)) for u in (10, 11, 12, 13, 14, 15, 16)),
            "landmarks_unplaced = %d" % c["landmarks_unplaced"],
            "across_p50 = %d" % (stand[(len(stand) - 1) // 2] if stand else 0),
            "across_max = %d" % (max(acr.values()) if acr else 0),
            "rays_cut_permille = %d" % (c["rays_cut"] * 1000 // (16 * nonempty) if nonempty else 0),
            "quays = %d" % cnt(9), "landings = %d" % cnt(10), "empty = %d" % c["empty"],
            "floor_applied = %d" % c["floor_applied"], "parts = %d" % len(parts),
            "point_bytes = %d" % sum(len(pt[7]) for pt in parts)]


# --- table hashes as `hash --detail` (P0-04) ------------------------------------------------------------------------
def enc(v):
    if v is None:
        return b"\x00"
    if isinstance(v, int):
        return b"\x01" + struct.pack("<q", v)
    if isinstance(v, str):
        b = v.encode()
        return b"\x03" + struct.pack("<Q", len(b)) + b
    return b"\x04" + struct.pack("<Q", len(v)) + bytes(v)


def table_hash(rows, ncols):
    h = hashlib.sha256(struct.pack("<Q", ncols))
    for r in rows:
        assert len(r) == ncols
        for v in r:
            h.update(enc(v))
    return h.hexdigest()


def plan_hash(plan_id, parts):
    return table_hash([pt for pt in parts if pt[0] == plan_id], 8)


# --- 18: reader checks on a model world -----------------------------------------------------------------------------
P = "site_plan: "


def tables_problem(w, stages, meta, kit_rows, rows, parts, recompute):
    """PL0 to PL7. recompute() -> (t, kits) tuning from the meta and the kit rows -> Result (or None: refused)."""
    ran = "plans" in stages
    if not ran:
        if kit_rows or rows or parts:
            return P + "rows in a world without plans"
        return ""
    have = {kr[0] for kr in kit_rows}
    for r in rows:
        for race in (r[3], r[4]):
            if race not in have:
                return P + "no kit for race %d" % race
    # PL1
    S = [st[0] for st in w.settlements if st[4] <= w.E and (st[8] is None or st[4] < st[8])]
    for i, r in enumerate(rows):
        if r[0] != i + 1 or r[1] != 4 or i >= len(S) or r[2] != S[i]:
            return P + "p%d is out of place" % r[0]
    if len(rows) != len(S):
        return P + "p%d is out of place" % (len(rows) + 1)
    # PL2
    st_by = {st[0]: st for st in w.settlements}
    races = {r[0] for r in w.races}
    ref_res = recompute()
    for r in rows:
        st = st_by[r[2]]
        standing = st[8] is None
        Y = w.E if standing else st[8] - 1
        bad = r[8] != 1000 or not 0 <= r[12] <= 15 or r[13] not in (0, 1) or r[5] != Y or \
            r[3] not in races or r[4] not in races or not 0 <= r[15] <= 6
        bad = bad or (standing and (r[14] != 0 or r[15] != 0)) or (not standing and (r[14] < 1 or r[15] != st[9]))
        if not bad and ref_res is not None:
            want = ref_res.rows[r[0] - 1]
            bad = r[14] != want[14] or r[16] != want[16]
        if bad:
            return P + "p%d has a bad value" % r[0]
    # PL3, PL4
    t = ref_res.ctx.t if ref_res is not None else shipped_tuning()
    lim = 2 * t["r_max_city"] + 256
    uses = {1: (0,), 2: (0,), 3: (1, 2, 3, 4), 4: (1, 2, 3), 5: (1, 2, 3, 4, 5), 6: (1, 2, 3, 4),
            7: (10, 11, 12, 13, 14, 15, 16), 8: (1, 2, 3, 5, 6, 7, 8), 9: (0,), 10: (0,)}
    byplan = {}
    for pt in parts:
        byplan.setdefault(pt[0], []).append(pt)
    for r in rows:
        ps = byplan.get(r[0], [])
        for i, pt in enumerate(ps):
            ok = pt[1] == i + 1 and 1 <= pt[2] <= 10 and pt[3] in uses.get(pt[2], ()) and \
                ((pt[5] > 0) if 3 <= pt[2] <= 6 else pt[5] == 0)
            pts = decode_points(pt[7]) if ok else None
            if pts is None:
                ok = False
            else:
                n = len(pts)
                if pt[2] in (1, 2):
                    ok = n == 16
                elif pt[2] == 7:
                    ok = n == 4
                elif pt[2] == 8:
                    ok = n >= 3
                elif pt[2] in (4, 6, 9, 10):
                    ok = n == 2
                else:
                    ok = n >= 2
                ok = ok and all(abs(u) <= lim and abs(v) <= lim for u, v in pts)
            if not ok:
                return P + "p%d part %d is malformed" % (r[0], pt[1] if pt[1] == i + 1 else i + 1)
        if ps and (ps[0][2] != 1 or any(pt[2] == 1 for pt in ps[1:])):
            return P + "p%d has no footprint" % r[0]
    # PL5
    road_ids = {rd[0]: rd for rd in w.roads}
    site_ids = {s_[0]: s_ for s_ in w.sites}
    civ_ids = {c[0] for c in w.civs}
    for r in rows:
        ps = byplan.get(r[0], [])
        seqs = {pt[1]: pt for pt in ps}
        for pt in ps:
            k, u, ref = pt[2], pt[3], pt[6]
            good = True
            if k == 4:   # a field gate (use 3) names 0
                good = ref == 0 if u == 3 else (ref in road_ids or (ref in site_ids and site_ids[ref][1] == 10))
            elif k == 5:   # a main street names its gate's ref, 0 from a field gate; a quay lead its harbour
                if u == 1:
                    good = ref == 0 or ref in road_ids or (ref in site_ids and site_ids[ref][1] == 10)
                elif u == 4:
                    good = ref in site_ids and site_ids[ref][1] == 10
                else:
                    good = ref == 0
            elif k == 6:
                good = ref in seqs and seqs[ref][2] == 5
            elif k == 7:
                good = {10: ref == 0, 11: ref in civ_ids, 12: ref in site_ids and site_ids[ref][1] == 6,
                        13: ref in site_ids and site_ids[ref][1] == 8, 14: ref in site_ids and site_ids[ref][1] == 9,
                        15: ref in site_ids and site_ids[ref][1] == 4,
                        16: any(d[0] == ref and d[1] == 13 for d in w.dsites)}[u]
            elif k == 9:
                good = ref in site_ids and site_ids[ref][1] == 10
            elif k == 10:
                good = ref in road_ids and road_ids[ref][7] == 4
            else:
                good = ref == 0
            if not good:
                return P + "p%d part %d names a bad ref" % (r[0], pt[1])
    # PL6 (R-23: a kit row is canonical when its key is a race's, its rays blob is 32 bytes and every field is in the
    # range of 14; the reader has no data to compare it with, so a kit edited in range shows only through PL7)
    rkey = dict(w.races)
    for kr in kit_rows:
        k = {"size": kr[2]}
        good = rkey.get(kr[0]) == kr[1] and isinstance(kr[3], (bytes, bytearray)) and len(kr[3]) == 32
        if good:
            k.update({"ray_%d" % i: v for i, v in enumerate(struct.unpack("<16H", kr[3]))})
            k.update(dict(zip(KIT_NAMES[17:], kr[4:])))
            good = kit_problem(k) == ""
        if not good:
            return P + "kit %d differs" % kr[0]
    if ref_res is None:
        return P + "meta differs"
    for k, v in meta_values(ref_res.ctx.t, ref_res):
        if meta.get(k) != v:
            return P + "meta differs"
    # PL7
    for r in rows:
        want = ref_res.rows[r[0] - 1]
        mine = [pt for pt in parts if pt[0] == r[0]]
        theirs = [pt for pt in ref_res.parts if pt[0] == r[0]]
        if tuple(r) != tuple(want) or mine != theirs:
            return P + "p%d differs from the rules" % r[0]
    return ""


def tuning_from_meta(meta, kit_rows, race_key):
    t = {}
    for n in TUNING_NAMES:
        v = meta.get("plans." + n)
        try:
            iv = int(v)
        except (TypeError, ValueError):
            return None
        if str(iv) != v:
            return None
        t[n] = iv
    if tuning_problem(t) or plans_order(t):
        return None
    kits = {}
    for kr in kit_rows:
        if len(kr[3]) != 32:
            return None
        rays = struct.unpack("<16H", kr[3])
        k = {"size": kr[2]}
        k.update({"ray_%d" % i: rays[i] for i in range(16)})
        k.update(dict(zip(KIT_NAMES[17:], kr[4:])))
        kits[kr[1]] = k
    return t, kits


# --- invariants (24) ------------------------------------------------------------------------------------------------
def tolerant(bad_fn, S):
    """24 invariant 3 (R-22): the samples of S that fail bad_fn and have no integer neighbour (of the eight) that passes."""
    if not S:
        return []
    X = np.array([q[0] for q in S], dtype=np.int64)
    Y = np.array([q[1] for q in S], dtype=np.int64)
    bad = bad_fn(X, Y)
    if not bad.any():
        return []
    rescued = np.zeros(X.shape, dtype=bool)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            if dx or dy:
                rescued |= ~bad_fn(X + dx, Y + dy)
    return [S[i] for i in np.nonzero(bad & ~rescued)[0]]


def invariant_failures(res):
    """24 invariants 1 to 9 on a computed result, scanned from the stored parts (not the builder's own masks), with the
    tolerances of 2 (near, 1.5 m) and 24.3 (eight neighbours)."""
    f = []
    ctx = res.ctx
    g = ctx.ground
    t = ctx.t
    S = ctx.S
    if [r[2] for r in res.rows] != [p.id for p in S]:
        f.append("1: plans are not the settlements that ever stood")
    byplan = {}
    for pt in res.parts:
        byplan.setdefault(pt[0], []).append((pt[1], pt[2], pt[3], decode_points(pt[7]), pt[5]))
    fps = {}
    for pl in res.plans:
        pid = pl.row[0]
        ps = byplan.get(pid, [])
        if not ps:
            continue
        p = pl.p
        O, C, V, Wr = p.O, pl.C, pl.V, pl.Wr
        fps[pid] = (p, pl)

        def owf(X, Y):
            return g.open_water(O[0] + X, O[1] + Y)

        def wetf(X, Y):
            return g.wet(O[0] + X, O[1] + Y)
        street_samples = {}
        for seq, kind, use, pts, width in ps:
            # 4: inside the footprint or near it; built or near the build ring
            if kind in (1, 2, 6, 8) or (kind == 5 and use in (1, 2, 3, 5)) or (kind == 7 and use != 16):
                for q in pts:
                    if not inside1(V, C, q) and not near_boundary(V, q):
                        f.append("4: p%d part %d kind %d use %d point %d,%d leaves the footprint" % (
                            pid, seq, kind, use, q[0], q[1]))
                        break
            if (kind == 5 and use in (1, 2, 3, 5)) or kind == 6 or (kind == 7 and use == 10):
                for q in pts:
                    if not inside1(Wr, C, q) and not near_boundary(Wr, q):
                        f.append("4: p%d part %d kind %d use %d point %d,%d is not built" % (
                            pid, seq, kind, use, q[0], q[1]))
                        break
            # 3
            if kind == 3 and tolerant(wetf, samples(pts)[0]):
                f.append("3: p%d wall %d on wet ground" % (pid, seq))
            if kind == 6 and use == 5:
                f.append("3: p%d bridge %d of a lane" % (pid, seq))
            if kind == 5:
                S5 = samples(pts)[0]
                street_samples[seq] = (S5, width, use)
                if use == 5:
                    if tolerant(wetf, S5):
                        f.append("3: p%d lane %d on wet ground" % (pid, seq))
                    continue
                if tolerant(owf, S5):
                    f.append("3: p%d street %d on open water" % (pid, seq))
                X = np.array([q[0] for q in S5], dtype=np.int64)
                Y = np.array([q[1] for q in S5], dtype=np.int64)
                rv = g.river(O[0] + X, O[1] + Y) & ~g.open_water(O[0] + X, O[1] + Y)
                if rv.any():   # every river sample between the two points of a bridge of this street
                    spans = []
                    for seq2, k2, u2, p2, w2 in ps:
                        if k2 != 6 or len(p2) != 2:
                            continue
                        a = [i for i, q in enumerate(S5) if q == p2[0]]
                        z = [i for i, q in enumerate(S5) if q == p2[1]]
                        if a and z:
                            spans.append((a[0], z[-1]))
                    if any(rv[i] and not any(a <= i <= z for a, z in spans) for i in range(len(S5))):
                        f.append("3: p%d street %d on a river without a bridge" % (pid, seq))
        # 3, 5 on the raster points of the plots (10)
        plots = [(seq, use, pts) for seq, kind, use, pts, _w in ps if kind == 7]
        M2 = (max(pl.r) + 8) // 2
        ii = np.arange(-M2, M2 + 1, dtype=np.int64)
        JJ, II = np.meshgrid(ii, ii, indexing="ij")
        RX, RY = C[0] + 2 * II, C[1] + 2 * JJ
        res_m = reserved_mask(ctx, p, O[0] + RX, O[1] + RY)
        wet = g.wet(O[0] + RX, O[1] + RY)
        k0 = pl.row[12]

        def at_square_slot(use, pts):   # a seat placed at the square's slot (11.2 stage 3), and the square itself
            if use == 10:
                return True
            if use != 11:
                return False
            sx, sy = sum(q[0] for q in pts), sum(q[1] for q in pts)
            if (sx, sy) != (4 * C[0], 4 * C[1]):
                return False
            return any(plot_corners(C, h, k0) == pts for h in range(3, 40))
        masks = []
        for seq, use, pts in plots:
            m = in_plot(pts, RX, RY)
            if use != 16:   # R-20: the burial ground lies on its reserved cell by rule
                if (m & wet).any():
                    f.append("3: p%d plot %d wet" % (pid, use))
                if (m & res_m).any():
                    f.append("5: p%d plot %d on a reserved cell" % (pid, use))
            masks.append((use, m, pts))
        for i in range(len(masks)):
            for j in range(i + 1, len(masks)):
                if 16 in (masks[i][0], masks[j][0]):
                    continue
                if (masks[i][1] & masks[j][1]).any():
                    f.append("5: p%d plots %d and %d overlap" % (pid, masks[i][0], masks[j][0]))
        # 5: plots and streets (R-25): the raster points of a plot are not marked (10 (1)) by a street of 9.1 or the
        # ring; no grid or lane sample lies inside a plot farther than 1.5 m from its edge. The square and a seat at
        # the square's slot are exempt (streets meet there), and the burial ground.
        for use, m, pts in masks:
            if use == 16 or at_square_slot(use, pts) or not m.any():
                continue
            PX, PY = RX[m], RY[m]
            for seq, (S5, width, su) in street_samples.items():
                if su in (3, 5):
                    for q in S5:
                        if bool(in_plot(pts, np.array([q[0]]), np.array([q[1]]))[0]) and not near_boundary(pts, q):
                            f.append("5: p%d plot %d holds a sample of street %d (use %d)" % (pid, use, seq, su))
                            break
                else:
                    q = np.array(S5, dtype=np.int64)
                    hit = False
                    for a in range(len(PX)):
                        if (4 * ((q[:, 0] - PX[a]) ** 2 + (q[:, 1] - PY[a]) ** 2) <= width * width).any():
                            hit = True
                            break
                    if hit:
                        f.append("5: p%d plot %d overlaps street %d (use %d)" % (pid, use, seq, su))
        # 6
        kn = KINDS[p.kind - 1]
        lim = 2 * t["r_max_" + kn] * t["ray_cap"] // 1000
        if max(pl.r[k] + pl.r[k + 8] for k in range(8)) > lim:
            f.append("6: p%d across" % pid)
        # 8: lanes join (a kit with a ring) and are at least two steps long
        kF = kit_of(ctx, p.F)
        step = t["step_m"]
        for seq, (S5, width, su) in street_samples.items():
            if su != 5:
                continue
            pts = next(x[3] for x in ps if x[0] == seq)
            if norm2(sub(pts[-1], pts[0])) < (2 * step) ** 2:
                f.append("8: p%d lane %d is short" % (pid, seq))
            if kF["ring"] > 0:
                q = pts[-1]
                if not any(4 * norm2(sub(q, pp)) <= (w2 + 3) ** 2 for s2, (S2, w2, u2) in street_samples.items()
                           if s2 < seq for pp in S2):
                    f.append("8: p%d lane %d ends blind" % (pid, seq))
        # 9: gates (from the gate parts: a gate's middle is W_k)
        mids = [((pts[0][0] + pts[1][0]) // 2, (pts[0][1] + pts[1][1]) // 2) for _s, kind, _u, pts, _w in ps if kind == 4]
        gate_rays = [k for k in range(16) if Wr[k] in mids and pl.b[k] > 0]
        off_c = [m for m in mids if m != C]   # R-30: gates on rays with b_k 0 all lie at C
        if len(set(off_c)) != len(off_c):
            f.append("9: p%d two gates share a ray" % pid)
        if len(mids) < t["gates_min_" + kn]:
            free = [k for k in range(16) if k not in gate_rays and pl.b[k] > 0 and
                    not bool(g.wet(np.array([O[0] + Wr[k][0]]), np.array([O[1] + Wr[k][1]]))[0]) and
                    not bool(g.open_water(np.array([O[0] + add(C, off(pl.b[k] + 16, k))[0]]),
                                          np.array([O[1] + add(C, off(pl.b[k] + 16, k))[1]]))[0])]   # L-P19
            if free:
                f.append("9: p%d has %d gates and a free ray %d" % (pid, len(mids), free[0]))
    # 2: footprints disjoint with a gap: every footprint point (vertex) is allowed for its own plan only
    for pid, (p, pl) in fps.items():
        for q in pl.V:
            X, Y = p.O[0] + q[0], p.O[1] + q[1]
            for O2, D in p.nb:
                d1 = (X - p.O[0]) ** 2 + (Y - p.O[1]) ** 2
                d2 = (X - O2[0]) ** 2 + (Y - O2[1]) ** 2
                if d2 - d1 < t["gap_m"] * D:
                    f.append("2: p%d vertex too near a neighbour" % pid)
    return f


# --- golden files ---------------------------------------------------------------------------------------------------
GOLDEN_CASES = ([("plans-small-%d-512" % s, "small", "shipped-%d-512" % s) for s in range(5)] +
                [("shipped-%d-1024" % s, "small", "shipped-%d-1024" % s) for s in range(2)] +
                [("plans-crowd-0-512", "crowd", "shipped-0-512"), ("plans-nowall-0-512", "nowall", "shipped-0-512"),
                 ("plans-ferry-251-512", "ferry", "ferry-251-512"), ("plans-r2-0-512", "r2", "shipped-0-512")])
IDENTITY_CASES = ("shipped-0-1024", "shipped-1-1024")
READER_CASE = "plans-small-0-512"


def world_lines(name, w, t, kits):
    res = derive(w, t, kits)
    out = ["case %s plans %d parts %d" % (name, len(res.rows), len(res.parts)),
           "case %s table plan_kit %s" % (name, table_hash(res.kit_rows, 20)),
           "case %s table site_plan %s" % (name, table_hash(res.rows, 20)),
           "case %s table plan_part %s" % (name, table_hash(res.parts, 8))]
    out += ["case %s meta plans.%s %d" % (name, k, v) for k, v in sorted(res.counters.items())]
    out += ["case %s %s" % (name, ln) for ln in plans_lines(w, res)[1:]]
    for pl in res.plans:
        pid = pl.row[0]
        out.append("case %s plan %d s%d %s" % (name, pid, pl.p.id, plan_hash(pid, res.parts)))
    for pl in res.plans:
        out.append("case %s row %s" % (name, " ".join(str(v) for v in pl.row)))
    return out, res


def corruptions(w, res):
    """Corrupt models of a world (rows, parts, kit rows, meta, stages) with the first error the reader must give."""
    meta = dict(meta_values(res.ctx.t, res))
    stages = list(w.stages) + ["plans"]
    rows = [list(r) for r in res.rows]
    parts = [list(p) for p in res.parts]
    kr = [tuple(k) for k in res.kit_rows]
    out = []

    def add(name, st=None, mt=None, kt=None, rw=None, pt=None):
        out.append((name, st or stages, mt or meta, kt or kr, [tuple(r) for r in (rw or rows)],
                    [tuple(p) for p in (pt or parts)]))
    add("no_plans_stage_rows", st=[s for s in stages if s != "plans"])
    add("kit_missing", kt=[k for k in kr if k[0] != rows[0][3]])
    r2 = [list(r) for r in rows]
    del r2[2]
    add("row_deleted", rw=r2)
    r2 = [list(r) for r in rows]
    r2[1][1] = 9
    add("owner_type", rw=r2)
    for col, val, nm in ((8, 999, "unit"), (12, 16, "axis"), (13, 2, "walled"), (5, 1, "year")):
        r2 = [list(r) for r in rows]
        r2[0][col] = val
        add("bad_" + nm, rw=r2)
    nz = next(i for i, p in enumerate(parts) if p[2] == 4)
    p2 = [list(p) for p in parts]
    p2[nz][7] = p2[nz][7] + b"\x00"
    add("blob_trailing", pt=p2)
    p2 = [list(p) for p in parts]
    p2[nz][2] = 11
    add("kind_11", pt=p2)
    p2 = [list(p) for p in parts]
    p2[nz][3] = 7
    add("gate_use", pt=p2)
    p2 = [list(p) for p in parts]
    p2[nz][7] = encode_points(decode_points(p2[nz][7])[:1])
    add("gate_one_point", pt=p2)
    p2 = [list(p) for p in parts]
    first = next(i for i, p in enumerate(parts) if p[2] == 1)
    p2[first][2], p2[first][3] = 8, 2
    add("no_footprint", pt=p2)
    p2 = [list(p) for p in parts]
    p2[nz][6] = 999999
    add("gate_ref", pt=p2)
    fg = next((i for i, p in enumerate(parts) if p[2] == 4 and p[3] == 3), None)
    if fg is not None:
        p2 = [list(p) for p in parts]
        p2[fg][6] = 1
        add("field_gate_ref", pt=p2)
    m2 = dict(meta)
    m2["plans.rays_cut"] = str(int(m2["plans.rays_cut"]) + 1)
    add("meta_counter", mt=m2)
    k2 = [tuple(k) for k in kr]
    k2[0] = k2[0][:3] + (k2[0][3][:30],) + k2[0][4:]
    add("kit_rays_short", kt=k2)
    k2 = [tuple(k) for k in kr]
    k2[0] = k2[0][:2] + (500,) + k2[0][3:]
    add("kit_size_in_range", kt=k2)
    p2 = [list(p) for p in parts]
    sid = next(i for i, p in enumerate(parts) if p[2] == 5)
    pts = decode_points(p2[sid][7])
    pts[-1] = (pts[-1][0] + 2, pts[-1][1])
    p2[sid][7] = encode_points(pts)
    add("street_moved", pt=p2)
    return out


def reader_lines(w, res):
    out = []
    t, kits = res.ctx.t, res.ctx.kits
    for name, st, mt, kt, rw, pt in corruptions(w, res):
        def rec():
            tk = tuning_from_meta(mt, kt, None)
            if tk is None:
                return None
            return derive(w, tk[0], tk[1])
        msg = tables_problem(w, st, mt, kt, rw, pt, rec)
        out.append("reader %s %s" % (name, msg))
    del t, kits
    return out


def golden_text(inputs=INPUTS):
    L = ["# P6-08 settlement plans: golden vectors (docs/specs/p6-08-settlement-plans.md r3a, 27.3).",
         "# Written by worldgen/tests/reference/p6_08_plans_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.53.0 input worlds (the stage reads only tables and layers that exist at 0.53.0):",
         "# `generate --seed S --map-size Z --data game/data` (plans-ferry: --data worldgen/tests/data/ferry).",
         "# plans-small holds the shipped values, so its worlds are the shipped worlds at 512. The lines `table",
         "# site_plan`, `row` and the reader lines that recompute stone read the 0.53.0 rock_type (notes, integration).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT]
    L += ["stream %s %d" % s for s in STREAMS]
    L += ["d16 %d %d %d" % (k, DX[k], DY[k]) for k in range(16)]
    L += ["kit_field %s %d %d" % f for f in KIT_FIELDS]
    sk = shipped_kits()
    for key in RACE_KEYS:
        L.append("kit %s %s" % (key, " ".join(str(sk[key][n]) for n in KIT_NAMES)))
    L += ["field %s %d %d %d" % f for f in TUNING_FIELDS]
    for fx in ("crowd", "nowall", "r2"):
        L += ["fixture %s %s %d" % (fx, k, v) for k, v in sorted(FIXTURES[fx][0].items())]
        L += ["fixture %s kit %s %s %d" % (fx, key, k, v) for key, e in sorted(FIXTURES[fx][1].items())
              for k, v in sorted(e.items())]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += vector_lines() + example_lines() + grid_lines()
    for name, tname, inp in GOLDEN_CASES:
        path = os.path.join(inputs, inp + ".db")
        if not os.path.exists(path):
            raise Fatal("missing input world %s" % path)
        w = load_world(path)
        t, kits = tuning_for(tname)
        lines, res = world_lines(name, w, t, kits)
        L += lines
        if name == READER_CASE:
            L += reader_lines(w, res)
    return "\n".join(L) + "\n"


def detail_lines(path, cli):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    drop = ("file ", "schema ", "table meta ", "table plan_kit ", "table site_plan ", "table plan_part ")
    return [ln for ln in r.stdout.splitlines() if not ln.startswith(drop)]


def identity_text(inputs=INPUTS, cli=CLI_053):
    L = ["# P6-08 identity golden (docs/specs/p6-08-settlement-plans.md 24 invariant 7, 25 PN2, 27.3).",
         "# Recorded from generator 0.53.0 (schema 29) before the P6-08 change, with worldgen-cli 0.53.0",
         "# linux-gcc-release built from the p6/08-tests worktree: generate --seed S --map-size 1024 --data game/data,",
         "# S = 0 and 1, then `hash --db <world> --detail` without `file`, `schema` and `table meta`. A 0.54.0 world gives",
         "# these lines once its three new lines (`table plan_kit`, `table site_plan`, `table plan_part`) are left out.",
         "# Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history --level",
         "# <level>` without its generator_version line>. Never re-recorded from a later generator. The lines `table",
         "# rock_district` and `layer rock_district` move if the rock stage's speckle rule changes before P6-08 merges."]
    for name in IDENTITY_CASES:
        path = os.path.join(inputs, name + ".db")
        for ln in detail_lines(path, cli):
            L.append("%s %s" % (name, ln))
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True,
                               capture_output=True)
            txt = b"\n".join(x for x in r.stdout.split(b"\n") if b"generator_version" not in x)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(txt).hexdigest()))
    return "\n".join(L) + "\n"


# --- vectors and the worked example (26) ----------------------------------------------------------------------------
def vector_lines():
    L = []
    for a, n in ((5, 2), (-5, 2), (3, 2), (-3, 2), (1, 2), (-1, 2), (7, 4), (-7, 4), (11760, 1024), (-28380, 1024),
                 (512, 1024), (-512, 1024), (1536, 1024), (-1536, 1024), (0, 7)):
        L.append("rnd %d %d %d" % (a, n, rnd(a, n)))
    for r in (0, 1, 2, 3, 8, 30, -8, -30, 46, 151, -151):
        for k in range(16):
            L.append("off %d %d %d %d" % ((r, k) + off(r, k)))
    for v in ((1, 0), (0, 1), (-1, 0), (0, -1), (-40, 0), (40, 0), (392, -946), (1, -2), (2, -1), (1, 1), (-1, -1),
              (5, 12), (-5, 12), (100, 41), (3, 7), (-7, -3), (946, 392)):
        L.append("bearing %d %d %d" % (v + (bearing(v),)))
    for P, A, B, hw in (((0, 0), (0, 0), (16, 0), 1400), ((8, 1), (0, 0), (16, 0), 1400), ((8, 2), (0, 0), (16, 0), 1400),
                        ((-1, 1), (0, 0), (16, 0), 1400), ((-1, 1), (0, 0), (16, 0), 1415), ((17, 1), (0, 0), (16, 0), 1414),
                        ((17, 1), (0, 0), (16, 0), 1415), ((48, 0), (0, 0), (0, 0), 32000), ((32, 0), (0, 0), (0, 0), 32000),
                        ((33, 0), (0, 0), (0, 0), 32000), ((8, 8), (0, 0), (16, 16), 0), ((9, 8), (0, 0), (16, 16), 707),
                        ((9, 8), (0, 0), (16, 16), 708), ((40, 30), (8, 8), (24, 24), 16000)):
        L.append("river %d %d %d %d %d %d %d %d" % (P + A + B + (hw, int(river_scalar(P, A, B, hw)))))
    for pts in ([(-3, 5), (4, 5)], [], [(0, 0)], [(63, -64)], [(64, -65)], [(0, 0), (8, 0), (8, 8), (-120, 300)],
                [(1000, -1000), (1000, -1000)]):
        L.append("blob %s %s" % (";".join("%d,%d" % q for q in pts) or "-", encode_points(pts).hex()))
    for b in ("0205", "02050a0e0000", "01800000", "0100", "00", "0180", "0280010000"):
        r = decode_points(bytes.fromhex(b))
        L.append("unblob %s %s" % (b, "refused" if r is None else (";".join("%d,%d" % q for q in r) or "-")))
    for sh, n in (([(5, 610), (1, 390)], 4), ([(1, 500), (2, 500)], 4), ([(3, 334), (1, 333), (2, 333)], 4),
                  ([(2, 1000)], 8), ([(4, 400), (1, 300), (6, 300)], 8), ([(1, 250), (2, 250), (3, 250), (4, 250)], 8),
                  ([(1, 600), (2, 200)], 4)):
        L.append("sectors %s %d %s" % (",".join("%d:%d" % a for a in sh), n, ",".join(map(str, sector_races(sh, n)))))
    t = shipped_tuning()
    for age in (0, 99, 100, 499, 500, 1499, 1500, 5999):
        L.append("decay %d %d" % (age, decay_band(t, age)))
    for pts in ([(0, 0), (5, 0)], [(0, 0), (3, 7)], [(0, 0), (0, 0), (2, -2)], [(4, 4), (-4, 4), (-4, -4)]):
        S, idx = samples(pts)
        L.append("samples %s %s | %s" % (";".join("%d,%d" % q for q in pts), ";".join("%d,%d" % q for q in S),
                                         ",".join(map(str, idx))))
    for a, b in ((0, 0), (0, 8), (0, 9), (15, 0), (3, 12), (12, 3), (4, 13)):
        L.append("dist16 %d %d %d" % (a, b, cyc(a, b)))
    for Q, P, cl in (([(0, 0), (10, 0)], (5, 1), 0), ([(0, 0), (10, 0)], (5, 2), 0), ([(0, 0), (10, 0)], (11, 1), 0),
                     ([(0, 0), (10, 0)], (12, 0), 0), ([(4, 4), (-4, 4), (-4, -4), (4, -4)], (0, 0), 1),
                     ([(4, 4), (-4, 4), (-4, -4), (4, -4)], (5, 0), 1), ([(4, 4), (-4, 4), (-4, -4), (4, -4)], (3, 0), 1),
                     ([(4, 4), (-4, 4), (-4, -4), (4, -4)], (2, 0), 1), ([(0, 0)], (1, 1), 0)):
        L.append("near %s %d,%d %d %d" % (";".join("%d,%d" % q for q in Q), P[0], P[1], cl, int(near_boundary(Q, P, cl == 1))))
    for wv, sp in (([46] * 16, 1350), ([44, 30, 46] + [46] * 13, 1350), ([46] * 8 + [20, 46, 22] + [46] * 5, 1350),
                   ([16, 16, 16, 4, 16, 4] + [16] * 10, 1350), ([40, 0, 40] + [40] * 13, 1000), ([40, 0, 40] + [40] * 13, 2000),
                   ([40, 0, 40] + [40] * 13, 0), ([10, 2] * 8, 1350),
                   ([40] + [0] * 7 + [40] + [0] * 7, 1350), ([40, 4, 0, 0, 0, 0, 0, 0, 40] + [0] * 7, 1350),
                   ([30, 30, 0, 30, 0, 30, 0, 30] + [30, 0, 30, 0, 30, 0, 30, 30], 1350)):
        L.append("spike %d %s | %s" % (sp, " ".join(map(str, wv)), " ".join(map(str, spikes(wv, sp)))))
    full = [46] * 16
    for entry, b, dry, r, k0, gm in (([4], full, [True] * 16, full, 4, 2), ([4], full, [True] * 16, full, 4, 3),
                                     ([], full, [True] * 16, full, 5, 4), ([4], full, [k != 12 for k in range(16)],
                                     [46] * 11 + [40, 46, 44] + [46] * 2, 4, 2), ([0, 8], full, [True] * 16, full, 0, 0),
                                     ([2], [0] * 8 + [46] * 8, [True] * 16, full, 2, 4), ([], full, [False] * 16, full, 0, 3),
                                     ([], full, [True] * 16, full, 0, 16)):
        L.append("fieldgates %s k0 %d min %d dry %s b0 %d r %s | %s" % (
            ",".join(map(str, entry)) or "-", k0, gm, "".join("1" if d else "0" for d in dry), b[0],
            " ".join(map(str, r)), ",".join(map(str, field_gate_rays(entry, b, dry, r, k0, gm))) or "-"))
    for seed in (0, 42):
        for s in (1, 7, 100):
            for k in (0, 1, 15):
                L.append("draw %d %d %d %d" % (seed, s, k, draw(core.stream_key(seed, STREAMS[0][0]), s, k, 0, 0)))
            L.append("layout_seed %d %d %d" % (seed, s, as_i64(draw(core.stream_key(seed, STREAMS[1][0]), 0, s, 0, 0))))
    return L


def example_lines():
    """26: the shipped human kit; draws injected; arithmetic exact."""
    t = shipped_tuning()
    L = []
    R0 = min(max(isqrt(900 * 8 * 1000 // 3142), t["r_min_village"]), t["r_max_village"])
    L.append("example26 R0 %d isqrt %d R %d Rcap %d" % (R0, isqrt(900 * 8 * 1000 // 3142), R0 * 1000 // 1000,
                                                        R0 * 1000 // 1000 * t["ray_cap"] // 1000))
    j = 120 - 80
    f = min(max(1000 + j, 100), t["ray_cap"])
    L.append("example26 ray1 j %d f %d R1 %d off30 %d %d" % ((j, f, (46 * f // 1000) // 2 * 2) + off(30, 1)))
    w = [44, 30, 46] + [46] * 5 + [20, 46, 22] + [46] * 5
    rr = spikes(w, t["spike"])
    L.append("example26 spike r1 %d r9 %d" % (rr[1], rr[9]))
    dry = [k != 12 for k in range(16)]
    rg = [46] * 16
    rg[11], rg[13] = 40, 44
    L.append("example26 fieldgate %s" % ",".join(map(str, field_gate_rays([4], [46] * 16, dry, rg, 4, t["gates_min_village"]))))
    P = (40, 0)
    ks = bearing(sub((0, 0), P))
    c = [add(P, off(8, kk)) for kk in (ks, ks - 1, ks + 1)]
    L.append("example26 street kstar %d cands %s progress %d dists %s" % (
        ks, " ".join("%d,%d" % q for q in c), norm2(P) - 64 // 4, " ".join(str(norm2(q)) for q in c)))
    dh = (400, 150, 150)
    keys = [dh[i] + t["turn_mm"] * cyc(bearing(sub(c[i], P)), 12) for i in range(3)]
    best = min(range(3), key=lambda i: (keys[i], i))
    L.append("example26 street keys %s P1 %d,%d" % ((" ".join(map(str, keys)),) + c[best]))
    L.append("example26 straight %d %d" % (norm2((24, 0)), t["straight_m"] ** 2))
    b6 = 44
    L.append("example26 lane r0 %d ring %d" % (((b6 - t["wall_m"] - 4) // 2) * 2, (b6 * 500 // 1000) // 2 * 2))
    L.append("example26 sectors %s" % ",".join(map(str, sector_races([(5, 610), (1, 390)], 4))))
    L.append("example26 blob %s" % encode_points([(-3, 5), (4, 5)]).hex())
    return L


# --- hand grids -----------------------------------------------------------------------------------------------------
def parse_grids(path=GRIDS):
    """Blocks `grid <name>` ... `end`; see the file's head for the format."""
    grids, cur = [], None
    with open(path, encoding="ascii") as f:
        for raw in f:
            ln = raw.split("#", 1)[0].rstrip()
            if not ln.strip():
                continue
            tok = ln.split()
            if tok[0] == "grid":
                cur = {"name": tok[1], "n": 0, "layers": {}, "rows": {}, "settlements": [], "census": [],
                       "shares": [], "civs": [], "sites": [], "dsites": [], "figures": [], "roads": [], "kits": {},
                       "tuning": {}, "draws": {}, "expect": [], "E": 6000, "races": []}
                grids.append(cur)
            elif tok[0] == "end":
                cur = None
            elif tok[0] in ("elevation", "water", "river", "flow_dir"):
                cur["rows"].setdefault(tok[0], []).append([int(x) for x in tok[1:]])
            elif tok[0] == "fill":
                cur["layers"][tok[1]] = int(tok[2])
            elif tok[0] == "n":
                cur["n"] = int(tok[1])
            elif tok[0] == "E":
                cur["E"] = int(tok[1])
            elif tok[0] == "race":
                cur["races"].append((int(tok[1]), tok[2]))
            elif tok[0] == "settlement":   # id x y founder_civ founded_year owner kind pop ruined_year|- ending
                v = [None if x == "-" else int(x) for x in tok[1:]]
                cur["settlements"].append(tuple(v))
            elif tok[0] == "census":
                cur["census"].append(tuple(int(x) for x in tok[1:]))
            elif tok[0] == "share":
                cur["shares"].append(tuple(int(x) for x in tok[1:]))
            elif tok[0] == "civ":   # id race capital ended|-
                cur["civs"].append(tuple(None if x == "-" else int(x) for x in tok[1:]))
            elif tok[0] == "site":   # id kind x y settlement origin ended|-
                cur["sites"].append(tuple(None if x == "-" else int(x) for x in tok[1:]))
            elif tok[0] == "dsite":   # id kind x y settlement origin_year origin_event
                cur["dsites"].append(tuple(int(x) for x in tok[1:]))
            elif tok[0] == "figure":   # id role death_event death_settlement
                cur["figures"].append(tuple(int(x) for x in tok[1:]))
            elif tok[0] == "road":   # id kind width from to built ended|- trace x,y;x,y;...
                v = [None if x == "-" else int(x) for x in tok[1:8]]
                cells = [tuple(int(a) for a in c.split(",")) for c in tok[9].split(";")] if len(tok) > 9 else []
                cur["roads"].append(tuple(v) + (int(tok[8]), cells))
            elif tok[0] == "kit":   # kit <race key> field value ...
                for i in range(2, len(tok), 2):
                    cur["kits"].setdefault(tok[1], {})[tok[i]] = int(tok[i + 1])
            elif tok[0] == "tuning":
                for i in range(1, len(tok), 2):
                    cur["tuning"][tok[i]] = int(tok[i + 1])
            elif tok[0] == "draw":   # draw <settlement> <k> <value mod anything> (value used as the draw)
                cur["draws"][(int(tok[1]), int(tok[2]))] = int(tok[3])
            elif tok[0] == "expect":
                cur["expect"].append(" ".join(tok[1:]))
            else:
                raise Fatal("grids: unknown line %s" % ln)
    return grids


def grid_world(gd):
    n = gd["n"]
    w = World()
    w.seed, w.E, w.n = 0, gd["E"], n
    w.stages = []
    w.races = gd["races"] or [(i + 1, k) for i, k in enumerate(RACE_KEYS)]
    w.layers = {}
    for name in ("elevation", "water", "river", "flow_dir"):
        if name in gd["rows"]:
            a = np.array(gd["rows"][name], dtype=np.int64)
            assert a.shape == (n, n), (gd["name"], name, a.shape)
        else:
            a = np.full((n, n), gd["layers"].get(name, 8 if name == "flow_dir" else 0), dtype=np.int64)
        w.layers[name] = a.ravel()
    w.settlements = gd["settlements"]
    w.census = gd["census"]
    w.shares = gd["shares"]
    w.civs = gd["civs"]
    w.sites = gd["sites"]
    w.dsites = gd["dsites"]
    w.figures = gd["figures"]
    w.roads = gd["roads"]
    w.rock_rows = None
    w.meta = {}
    return w


def grid_result(gd):
    w = grid_world(gd)
    t = shipped_tuning()
    t.update(gd["tuning"])
    kits = shipped_kits()
    for key, e in gd["kits"].items():
        kits[key].update(e)
    dr = gd["draws"]

    def draws(s, k):
        return dr.get((s, k), 0)   # an unlisted draw is 0 (j = -jitter)
    return derive(w, t, kits, draws)


def grid_facts(gd, res):
    """Text lines a grid's expects are compared against."""
    out = []
    for pl in res.plans:
        s = pl.p.id
        out.append("s%d R %d Rcap %d walled %d empty %d" % (s, pl.p.R, pl.p.Rcap, pl.p.walled, int(pl.empty)))
        out.append("s%d C %d,%d k0 %d" % (s, pl.C[0], pl.C[1], pl.k0))
        out.append("s%d r %s" % (s, " ".join(map(str, pl.r))))
        out.append("s%d w %s" % (s, " ".join(map(str, pl.w))))
        out.append("s%d gates %s" % (s, " ".join("%d:%s" % (gt["ray"], "f" if gt["field"] else gt["cls"])
                                                 for gt in pl.gates) or "-"))
        out.append("s%d lanes %s" % (s, " ".join("%d:%s" % e[:2] for e in pl.lane_log) or "-"))
        for e in pl.lane_log:
            out.append("s%d lane %d %s %s" % (s, e[0], e[1], ";".join("%d,%d" % q for q in e[2]) or "-"))
        out.append("s%d gridstops %d spike_emptied %d seat_stage %d" % (
            s, pl.grid_river_stops, int(pl.spike_emptied), getattr(pl, "seat_stage", 0)))
        for k in range(16):
            out.append("s%d ray %d r %d Rk %d" % (s, k, pl.r[k], pl.Rk[k] if hasattr(pl, "Rk") else 0))
        for kind in range(1, 11):
            out.append("s%d count kind %d %d" % (s, kind, sum(1 for pt in pl.parts if pt[0] == kind)))
        out.append("s%d below %s" % (s, ",".join(map(str, pl.below)) or "-"))
        out.append("s%d cut %d unplaced %d" % (s, pl.cut, pl.unplaced))
        if hasattr(pl, "b"):
            out.append("s%d b %s" % (s, " ".join(map(str, pl.b))))
        for i, pt in enumerate(pl.parts):
            out.append("s%d part %d kind %d use %d race %d width %d ref %d pts %s" % (
                s, i + 1, pt[0], pt[1], pt[2], pt[3], pt[4], ";".join("%d,%d" % q for q in pt[5])))
        out.append("s%d row %s" % (s, " ".join(str(v) for v in pl.row[:19])))
    out.append("meta empty %d landmarks_unplaced %d floor_applied %d rays_cut %d" % (
        res.counters["empty"], res.counters["landmarks_unplaced"], res.counters["floor_applied"],
        res.counters["rays_cut"]))
    return out


def grid_failures(grids=None):
    fails = []
    for gd in grids or parse_grids():
        res = grid_result(gd)
        facts = grid_facts(gd, res)
        for e in gd["expect"]:
            if not any(f == e or f.startswith(e + " ") for f in facts):
                fails.append("grid %s: expect '%s' not found" % (gd["name"], e))
    return fails


def grid_lines(grids=None):
    L = []
    for gd in grids or (parse_grids() if os.path.exists(GRIDS) else []):
        res = grid_result(gd)
        for f in grid_facts(gd, res):
            L.append("grid %s %s" % (gd["name"], f))
    return L


# --- check-world, dump, draw ----------------------------------------------------------------------------------------
def check_world(path, tname, cli=None):
    w = load_world(path)
    t, kits = tuning_for(tname)
    res = derive(w, t, kits)
    fails = invariant_failures(res)
    if w.stored is not None:
        kr, rows, parts = w.stored
        mine = (res.kit_rows, res.rows, res.parts)
        for name, a, b in (("plan_kit", kr, mine[0]), ("site_plan", rows, mine[1]), ("plan_part", parts, mine[2])):
            a = [tuple(x) for x in a]
            b = [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x) for x in b]
            a = [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x) for x in a]
            if a != b:
                first = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), min(len(a), len(b)))
                fails.append("table %s differs at row %d: stored %s, reference %s" % (
                    name, first, a[first] if first < len(a) else None, b[first] if first < len(b) else None))
        for k, v in meta_values(t, res):
            if w.meta.get(k) != v:
                fails.append("meta %s stored %s reference %s" % (k, w.meta.get(k), v))
        if cli:
            r = subprocess.run([cli, "report", "--db", path], capture_output=True, text=True, check=True)
            txt = r.stdout.splitlines()
            got = txt[txt.index("[plans]"):] if "[plans]" in txt else []
            want = plans_lines(w, res)
            if got[:len(want)] != want:
                fails.append("[plans] lines differ")
    for ln in plans_lines(w, res):
        print(ln)
    hard = [f for f in fails if not f.startswith("R-")]
    for f in fails[:40]:
        print(("NOTE " if f.startswith("R-") else "FAIL ") + f)
    print("check-world %s: %d failures, %d notes (R-21, R-22)" % (path, len(hard), len(fails) - len(hard)))
    return 1 if hard else 0


def dump(path, sid, tname):
    w = load_world(path)
    t, kits = tuning_for(tname)
    res = derive(w, t, kits)
    pl = next(pl for pl in res.plans if pl.p.id == sid)
    for f in grid_facts(None, type("R", (), {"plans": [pl], "counters": res.counters})()):
        print(f)
    return 0


RACE_RGB = {"dwarf": (150, 110, 80), "elf": (90, 160, 90), "faerie": (190, 120, 200), "goblin": (120, 130, 60),
            "human": (190, 150, 110), "orc": (160, 70, 60)}


def draw_plan(w, res, sid, out, scale=2):
    """An approximation of 21 (the background is coloured by height and water, not the `map` composite)."""
    from PIL import Image
    ctx = res.ctx
    pl = next(pl for pl in res.plans if pl.p.id == sid)
    g, O, C = ctx.ground, pl.p.O, pl.C
    half = max(pl.r) + 48
    size = (2 * half + 1) * scale
    us = (np.arange(size) // scale - half + C[0]).astype(np.int64)
    vs = (np.arange(size) // scale - half + C[1]).astype(np.int64)
    U, Vv = np.meshgrid(us, vs)
    X, Y = O[0] + U, O[1] + Vv
    hh = g.h(X, Y)
    shade = np.clip(110 + hh // 2000, 60, 220)
    img = np.stack([shade * 0.7, shade * 0.85, shade * 0.6], axis=-1)
    ow = g.open_water(X, Y)
    rv = g.river(X, Y)
    img[ow] = (60, 100, 160)
    img[rv & ~ow] = (40, 90, 170)

    def blend(m, rgb, a):
        img[m] = img[m] * (16 - a) / 16 + np.array(rgb) * a / 16

    def poly_mask(pts):
        m = np.zeros(U.shape, dtype=bool)
        p0 = pts[0]
        for i in range(1, len(pts) - 1):
            cs = [p0, pts[i], pts[i + 1]]
            a2 = cross(sub(cs[1], cs[0]), sub(cs[2], cs[0]))
            if a2 == 0:
                continue
            sg = 1 if a2 > 0 else -1
            mm = np.ones(U.shape, dtype=bool)
            for j in range(3):
                a, b = cs[j], cs[(j + 1) % 3]
                mm &= ((b[0] - a[0]) * (Vv - a[1]) - (b[1] - a[1]) * (U - a[0])) * sg >= 0
            m |= mm
        return m

    def line(pts, width, rgb):
        for q in samples(pts)[0]:
            rr = max(1, width * scale // 2)
            m = (((U - q[0]) * scale) ** 2 + ((Vv - q[1]) * scale) ** 2) <= rr * rr
            img[m] = rgb
    # roads (L-P12): kinds 1 to 3 in force at Y_s, segments between chain cells not open water, across the whole box (L-P18)
    lox, hix, loy, hiy = O[0] + C[0] - half, O[0] + C[0] + half, O[1] + C[1] - half, O[1] + C[1] + half
    for rd in ctx.w.roads:
        if rd[1] not in (1, 2, 3) or not in_force_road(rd, pl.p.Y) or not rd[8]:
            continue
        ch = rd[8]
        if not any(lox - 16 <= 16 * c[0] + 8 <= hix + 16 and loy - 16 <= 16 * c[1] + 8 <= hiy + 16 for c in ch):
            continue
        rw = 4 if rd[2] >= 2 else 2
        for a, b2 in zip(ch, ch[1:]):
            A = (16 * a[0] + 8 - O[0], 16 * a[1] + 8 - O[1])
            B = (16 * b2[0] + 8 - O[0], 16 * b2[1] + 8 - O[1])
            if g.open_water(np.array([A[0] + O[0], B[0] + O[0]]), np.array([A[1] + O[1], B[1] + O[1]])).any():
                continue
            for q in samples([A, B])[0]:
                rr = max(1, rw * scale // 2)
                m = ((((U - q[0]) * scale) ** 2 + ((Vv - q[1]) * scale) ** 2) <= rr * rr)
                img[m] = (130, 100, 70)
    rkey = dict(ctx.w.races)
    for pt in pl.parts:
        k, use, race, width, pts = pt[0], pt[1], pt[2], pt[3], pt[5]
        if k == 1:
            blend(poly_mask(pts), (230, 220, 190), 3)
        elif k == 2:
            blend(poly_mask(pts), (200, 180, 140), 6)
    for pt in pl.parts:
        if pt[0] == 8:
            m = poly_mask(pt[5])
            blend(m, RACE_RGB.get(rkey.get(pt[2]), (128, 128, 128)), 5)
            if pt[1] in (6, 8):
                img[m & (((U + Vv) * scale) % 4 == 0)] = (60, 60, 60)
    for pt in pl.parts:
        if pt[0] == 5:
            line(pt[5], pt[3], (90, 70, 50))
    for pt in pl.parts:
        if pt[0] == 6:
            line(pt[5], pt[3], (60, 60, 60))
    for pt in pl.parts:
        if pt[0] == 3:
            line(pt[5], pt[3], (40, 35, 30))
    for pt in pl.parts:
        if pt[0] == 4:
            line(pt[5], 2, (230, 200, 60))
    for pt in pl.parts:
        if pt[0] == 7:
            rgb = {10: (210, 200, 170), 11: (140, 40, 40), 12: (120, 70, 160), 13: (210, 120, 40),
                   14: (30, 110, 110), 15: (200, 90, 140), 16: (90, 90, 100)}.get(pt[1], (110, 60, 40))  # L-P20
            img[poly_mask(pt[5])] = rgb
        if pt[0] in (9, 10):
            line(pt[5], 2, (120, 90, 60))
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(out)
    return pl


# --- census (25: PN3 to PN11) ---------------------------------------------------------------------------------------
def table_bytes(res):
    import tempfile
    d = tempfile.mkdtemp(prefix="p608-")
    p = os.path.join(d, "t.db")
    c = sqlite3.connect(p)
    c.execute("PRAGMA page_size = 4096")
    c.execute("CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL, lanes INTEGER NOT NULL) STRICT")  # noqa: E501
    c.execute("CREATE TABLE site_plan (id INTEGER PRIMARY KEY, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, kit INTEGER NOT NULL, owner_kit INTEGER NOT NULL, year INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, cx INTEGER NOT NULL, cy INTEGER NOT NULL, radius INTEGER NOT NULL, axis INTEGER NOT NULL, walled INTEGER NOT NULL, decay INTEGER NOT NULL, ruin INTEGER NOT NULL, stone INTEGER NOT NULL, clear_inner INTEGER NOT NULL, clear_outer INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT")  # noqa: E501
    c.execute("CREATE TABLE plan_part (plan INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, use INTEGER NOT NULL, race INTEGER NOT NULL, width INTEGER NOT NULL, ref INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (plan, seq)) STRICT, WITHOUT ROWID")  # noqa: E501
    c.commit()
    base = c.execute("PRAGMA page_count").fetchone()[0]
    c.executemany("INSERT INTO plan_kit VALUES (%s)" % ",".join("?" * 20), res.kit_rows)
    c.executemany("INSERT INTO site_plan VALUES (%s)" % ",".join("?" * 20), res.rows)
    c.executemany("INSERT INTO plan_part VALUES (?,?,?,?,?,?,?,?)", res.parts)
    c.commit()
    pages = c.execute("PRAGMA page_count").fetchone()[0]
    c.close()
    os.remove(p)
    os.rmdir(d)
    return (pages - base + 3) * 4096   # + the three root pages


def census_one(args):
    path, tname = args
    w = load_world(path)
    t, kits = tuning_for(tname)
    res = derive(w, t, kits)
    ctx = res.ctx
    kv = dict(ln.split(" = ", 1) for ln in plans_lines(w, res)[1:])
    inv = invariant_failures(res)
    out = {"seed": w.seed, "plans": len(res.rows), "empty": res.counters["empty"],
           "inv_hard": inv[:3], "inv_n": len(inv),
           "unplaced": res.counters["landmarks_unplaced"], "cut": res.counters["rays_cut"],
           "cut_permille": int(kv["rays_cut_permille"]), "floor": res.counters["floor_applied"],
           "bytes": table_bytes(res), "point_bytes": int(kv["point_bytes"])}
    towns, cities, slim, near = [], [], [0, 0], 0
    seats_cap, seats_placed, lm_total, cut_plans, nonempty = 0, 0, 0, 0, 0
    mixed_need, mixed_ok, two_kit = 0, 0, 0
    walled_any, seat_any, tg_any, ruin_exists, ruin_plan = 0, 0, 0, 0, 0
    weave = []
    smallest = {3: None, 4: None}
    fg = {}        # PN13: kind -> [plans, field gates]
    lanes = {}     # kit -> [standing towns and cities, lanes kept, dropped short, dropped blind]
    gstops, spike_empty = 0, 0
    for pl in res.plans:
        p = pl.p
        gstops += pl.grid_river_stops
        spike_empty += int(pl.spike_emptied)
        e = fg.setdefault(p.kind, [0, 0])
        e[0] += 1
        e[1] += sum(1 for gt in pl.gates if gt["field"])
        if p.kind in (3, 4):
            le = lanes.setdefault(pl.row[3], [0, 0, 0, 0])
            le[1] += sum(1 for x in pl.lane_log if x[1] in ("kept", "kept_blind"))
            le[2] += sum(1 for x in pl.lane_log if x[1] == "short")
            le[3] += sum(1 for x in pl.lane_log if x[1] == "blind")
            le[0] += int(p.standing and not pl.empty)
        if p.F != p.W:
            two_kit += 1
        if pl.empty:
            continue
        nonempty += 1
        cut_plans += pl.cut > 0
        acr = across_of(pl.V)
        if p.standing and p.kind in (3, 4):
            (towns if p.kind == 3 else cities).append(acr)
            slim[0] += 1
            slim[1] += acr * 10 >= 6 * 2 * p.R
            if smallest[p.kind] is None or acr < smallest[p.kind][0]:
                smallest[p.kind] = (acr, p.id)
        uses = [pt[1] for pt in pl.parts if pt[0] == 7]
        has_seat_lm = any(c[2] == p.id and (not p.standing or (c[3] is None and c[0] == p.owner)) for c in w.civs)
        if has_seat_lm:
            seats_cap += 1
            seats_placed += 11 in uses
        lm_total += sum(1 for u in uses if u in (11, 12, 13, 14, 15)) + pl.unplaced
        big = [s for s, sh in p.shares if sh >= 250]
        if len(big) >= 2:
            mixed_need += 1
            mixed_ok += len({pt[2] for pt in pl.parts if pt[0] == 8}) >= 2
        walled_any |= any(pt[0] == 3 for pt in pl.parts)
        seat_any |= 11 in uses
        tg_any |= (12 in uses) or (13 in uses)
        weave += pl.weave_turns
    for p in ctx.S:
        if not p.standing:
            ruin_exists = 1
    ruin_plan = int(any(not pl.p.standing and not pl.empty for pl in res.plans))
    largest = max((pl for pl in res.plans if not pl.empty), key=lambda pl: (pl.p.R, -pl.p.id), default=None)
    out.update({"towns": towns, "cities": cities, "slim": slim, "smallest": smallest, "seats": (seats_cap, seats_placed),
                "lm_total": lm_total, "cut_plans": cut_plans, "nonempty": nonempty, "mixed": (mixed_need, mixed_ok),
                "two_kit": two_kit, "walled": walled_any, "seat": seat_any, "tg": tg_any,
                "gates_largest": len(largest.gates) if largest else 0, "ruin_exists": ruin_exists,
                "ruin_plan": ruin_plan, "weave": weave, "fg": fg, "lanes": lanes, "gstops": gstops,
                "spike_empty": spike_empty,
                "founding_races": len({p.F for p in ctx.S}), "kits": len({pl.row[3] for pl in res.plans})})
    Os = [(p.O, p.id) for p in ctx.S]
    for i in range(len(Os)):
        for j in range(i + 1, len(Os)):
            if norm2(sub(Os[i][0], Os[j][0])) < 300 * 300:
                near += 1
    out["near"] = near
    return out


def median(xs):
    xs = sorted(xs)
    if not xs:
        return 0
    m = len(xs) // 2
    return xs[m] if len(xs) % 2 else (xs[m - 1] + xs[m]) / 2


def census(folder, tname="shipped", jobs=3):
    import multiprocessing
    paths = sorted((os.path.join(folder, f) for f in os.listdir(folder) if f.endswith(".db") and f.startswith("w")),
                   key=lambda p: (len(p), p))
    with multiprocessing.Pool(jobs) as pool:
        res = pool.map(census_one, [(p, tname) for p in paths])
    A = [r for r in res if r["seed"] < 100]
    B = [r for r in res if r["seed"] >= 100]

    def block(name, ws):
        if not ws:
            return []
        o = ["## %s: %d worlds (seeds %d to %d)" % (name, len(ws), min(r["seed"] for r in ws), max(r["seed"] for r in ws))]
        hw_ = [r for r in ws if r["inv_hard"]]
        o.append("PN1 worlds with an invariant failure %d, failures %d%s" % (
            len(hw_), sum(r["inv_n"] for r in ws),
            (" (first: seed %d %s)" % (hw_[0]["seed"], hw_[0]["inv_hard"])) if hw_ else ""))
        o.append("PN3 empty plans: total %d, worlds with any %d" % (sum(r["empty"] for r in ws),
                                                                     sum(1 for r in ws if r["empty"])))
        tw = [x for r in ws for x in r["towns"]]
        ci = [x for r in ws for x in r["cities"]]
        sl = [sum(r["slim"][0] for r in ws), sum(r["slim"][1] for r in ws)]
        st = [(r["smallest"][3], r["seed"]) for r in ws if r["smallest"][3]]
        sc = [(r["smallest"][4], r["seed"]) for r in ws if r["smallest"][4]]
        o.append("PN4 across towns median %s (n %d), cities median %s (n %d); reach 60%% of 2R: %d of %d (%.1f%%, bound 90); "
                 "smallest town %s, smallest city %s; anchor pairs < 300 m: %d" % (
                     median(tw), len(tw), median(ci), len(ci), sl[1], sl[0], 100 * sl[1] / max(1, sl[0]),
                     min(st) if st else None, min(sc) if sc else None, sum(r["near"] for r in ws)))
        sc_ = sum(r["seats"][0] for r in ws)
        sp_ = sum(r["seats"][1] for r in ws)
        lt = sum(r["lm_total"] for r in ws)
        un = sum(r["unplaced"] for r in ws)
        o.append("PN5 seats placed %d of %d (%.2f%%); landmarks unplaced %d of %d (%.2f%%)" % (
            sp_, sc_, 100 * sp_ / max(1, sc_), un, lt, 100 * un / max(1, lt)))
        pn6 = [r for r in ws if r["founding_races"] >= 3]
        o.append("PN6 worlds with >= 3 founding races %d, of them with >= 3 kits %d" % (
            len(pn6), sum(1 for r in pn6 if r["kits"] >= 3)))
        mn = sum(r["mixed"][0] for r in ws)
        mo = sum(r["mixed"][1] for r in ws)
        o.append("PN7 mixed plans shown %d of %d (%.1f%%)" % (mo, mn, 100 * mo / max(1, mn)))
        o.append("PN8 plans with F != W (kit != owner_kit): %d" % sum(r["two_kit"] for r in ws))
        fl = ["walled", "seat", "tg"]
        o.append("PN9 worlds failing: walled %d, seat %d, temple-or-guild %d, gates<3 in largest %d, ruin plan "
                 "missing %d; minimum gates in the largest plan %d (seed %d); floor_applied in %d" % (
                     sum(1 for r in ws if not r["walled"]), sum(1 for r in ws if not r["seat"]),
                     sum(1 for r in ws if not r["tg"]), sum(1 for r in ws if r["gates_largest"] < 3),
                     sum(1 for r in ws if r["ruin_exists"] and not r["ruin_plan"]),
                     min(r["gates_largest"] for r in ws), min(ws, key=lambda r: (r["gates_largest"], r["seed"]))["seed"],
                     sum(r["floor"] for r in ws)))
        del fl
        poor = min(ws, key=lambda r: (r["walled"] + r["seat"] + r["tg"] + min(r["gates_largest"], 3) + r["ruin_plan"],
                                      r["gates_largest"], r["seed"]))
        o.append("PN9 poorest world seed %d: walled %d seat %d temple-or-guild %d gates %d ruin plan %d (ruin exists %d)"
                 % (poor["seed"], poor["walled"], poor["seat"], poor["tg"], poor["gates_largest"], poor["ruin_plan"],
                    poor["ruin_exists"]))
        cp = [r["cut_permille"] for r in ws]
        wv = [x for r in ws for x in r["weave"]]
        o.append("PN10 rays_cut_permille median %s (min %d, max %d); plans with a cut ray %d of %d (%.1f%%); weaving "
                 "main streets of >= 4 steps that turn %d of %d (%.1f%%)" % (
                     median(cp), min(cp), max(cp), sum(r["cut_plans"] for r in ws), sum(r["nonempty"] for r in ws),
                     100 * sum(r["cut_plans"] for r in ws) / max(1, sum(r["nonempty"] for r in ws)), sum(wv), len(wv),
                     100 * sum(wv) / max(1, len(wv))))
        fgk = {}
        for r in ws:
            for k, (n_, g_) in r["fg"].items():
                e = fgk.setdefault(k, [0, 0])
                e[0] += n_
                e[1] += g_
        o.append("PN13 field gates per plan by kind: %s" % ", ".join(
            "%d: %.2f (%d plans)" % (k, e[1] / max(1, e[0]), e[0]) for k, e in sorted(fgk.items())))
        lk = {}
        for r in ws:
            for k, v in r["lanes"].items():
                e = lk.setdefault(k, [0, 0, 0, 0])
                for i in range(4):
                    e[i] += v[i]
        o.append("PN13 lanes per standing town and city by kit: %s" % (", ".join(
            "%s: %.2f kept, dropped short %d, blind %d (%d plans)" % (k, e[1] / max(1, e[0]), e[2], e[3], e[0])
            for k, e in sorted(lk.items())) or "-"))
        o.append("PN13 grid streets stopped at a river %d; plans emptied by spikes %d (expected 0)" % (
            sum(r["gstops"] for r in ws), sum(r["spike_empty"] for r in ws)))
        by = [r["bytes"] for r in ws]
        o.append("PN11 three tables bytes median %s, max %d; point bytes median %s; plans median %s" % (
            median(by), max(by), median([r["point_bytes"] for r in ws]), median([r["plans"] for r in ws])))
        return o
    print("\n".join(block("A", A) + block("B", B) + block("pooled", res)))
    return 0


# --- fixtures -------------------------------------------------------------------------------------------------------
def write_fixtures():
    for fx in ("small", "crowd", "nowall", "ferry", "r2"):
        base = os.path.join(DATA_DIR, fx)
        os.makedirs(os.path.join(base, "derive"), exist_ok=True)
        os.makedirs(os.path.join(base, "plan_kits"), exist_ok=True)
        t, kits = fixture_tuning(fx), fixture_kits(fx)
        with open(os.path.join(base, "derive", "plans.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write("# P6-08 27.4 plans-%s: derive.plans (15), written by p6_08_plans_reference.py fixtures.\n" % fx)
            f.write('[derive.plans]\n')
            for n in TUNING_NAMES:
                f.write("%s = %d\n" % (n, t[n]))
        for key in RACE_KEYS:
            with open(os.path.join(base, "plan_kits", key + ".toml"), "w", encoding="ascii", newline="\n") as f:
                f.write("# P6-08 27.4 plans-%s: the %s kit (14), written by p6_08_plans_reference.py fixtures.\n"
                        % (fx, key))
                f.write("[plan_kit.%s]\n" % key)
                for n in KIT_NAMES:
                    f.write("%s = %d\n" % (n, kits[key][n]))
    return 0


# --- selfcheck ------------------------------------------------------------------------------------------------------
def selfcheck(inputs=INPUTS):
    fails = []

    def ok(c, what):
        if not c:
            fails.append(what)
    # 26
    ok(rnd(11760, 1024) == 11 and rnd(-28380, 1024) == -28, "26: off(30, 1)")
    ok(off(30, 1) == (11, -28), "26: off(30, 1) as a pair")
    ok(bearing((-40, 0)) == 12, "26: bearing(-40, 0)")
    ok(off(8, 11) == (-7, 3) and off(8, 13) == (-7, -3), "26: off(8, 11), off(8, 13)")
    ok(add((40, 0), off(8, 12)) == (32, 0), "26: candidate k*")
    ok(isqrt(900 * 8 * 1000 // 3142) == 47, "26: isqrt 2291 = 47")
    ok((46 * 1040 // 1000) // 2 * 2 == 46, "26: R1")
    ok(encode_points([(-3, 5), (4, 5)]) == bytes.fromhex("02050a0e00"), "26: blob")
    ok(sector_races([(5, 610), (1, 390)], 4) == [5, 5, 1, 1], "26: sectors")
    st = shipped_tuning()
    wv = [44, 30, 46] + [46] * 5 + [20, 46, 22] + [46] * 5
    ok(spikes(wv, st["spike"])[1] == 30 and spikes(wv, st["spike"])[9] == 28, "26: spikes r_1 30, r_9 28")
    rg = [46] * 16
    rg[11], rg[13] = 40, 44
    ok(field_gate_rays([4], [46] * 16, [k != 12 for k in range(16)], rg, 4, st["gates_min_village"]) == [13],
       "26: field gate on ray 13")
    ok([150 + st["turn_mm"] * cyc(bearing(sub(q, (40, 0))), 12) for q in ((33, 3), (33, -3))] == [150 + st["turn_mm"]] * 2 and
       cyc(bearing((-8, 0)), 12) == 0, "26: street keys 400 450 450")
    ok(norm2((24, 0)) <= st["straight_m"] ** 2 and norm2((32, 0)) > st["straight_m"] ** 2, "26: straight at (24, 0)")
    ok(((44 - st["wall_m"] - 4) // 2) * 2 == 36 and (44 * 500 // 1000) // 2 * 2 == 22, "26: lane r0 36, ring 22")
    ok(spikes([5, 0, 7], 0) == [5, 0, 7], "spike 0 leaves the values")
    sl = [40] + [0] * 7 + [40] + [0] * 7   # L-P16: a sliver between two waters keeps its length
    ok(spikes(sl, 1350) == sl, "L-P16: sliver kept (trim would give across 0)")
    ok(spikes([40, 4, 0, 0, 0, 0, 0, 0, 40] + [0] * 7, 1350) == [40, 4, 0, 0, 0, 0, 0, 0, 40] + [0] * 7,
       "L-P16: trim dropped when 5 across(trimmed) < 3 across(w)")
    ok(len(TUNING_FIELDS) == 74 and len(KIT_FIELDS) == 33 and len(META_KEYS) == 78, "15, 14, 16: field counts")
    # blob round trips
    import random
    rng = random.Random(1)
    for _ in range(500):
        pts = [(rng.randint(-600, 600), rng.randint(-600, 600)) for _ in range(rng.randint(0, 20))]
        ok(decode_points(encode_points(pts)) == pts, "blob round trip %s" % pts)
    ok(decode_points(bytes.fromhex("0180")) is None, "blob short")
    ok(decode_points(bytes.fromhex("01800000")) is None, "blob non-minimal")
    ok(decode_points(bytes.fromhex("02050a0e0000")) is None, "blob trailing")
    # bearing against a brute force over all vectors in a box
    for x in range(-12, 13):
        for y in range(-12, 13):
            if (x, y) == (0, 0):
                continue
            k = bearing((x, y))
            ok(all(x * DX[k] + y * DY[k] > x * DX[j] + y * DY[j] for j in range(k)) and
               all(x * DX[k] + y * DY[k] >= x * DX[j] + y * DY[j] for j in range(16)), "bearing %d %d" % (x, y))
    # off_arr equals off
    for r in range(-60, 61):
        for k in range(16):
            a, b = off_arr(np.array([r]), k)
            ok((int(a[0]), int(b[0])) == off(r, k), "off_arr %d %d" % (r, k))
    # vectorised river against the scalar on a real world
    path = os.path.join(inputs, "shipped-0-512.db")
    if os.path.exists(path):
        w = load_world(path)
        t = shipped_tuning()
        g = Ground(w.n, w.layers["elevation"], w.layers["water"], w.layers["river"], w.layers["flow_dir"], t)
        rv = np.nonzero(g.water == 1)
        pts = []
        for i in range(0, len(rv[0]), max(1, len(rv[0]) // 60)):
            cy, cx = int(rv[0][i]), int(rv[1][i])
            for dx in range(-40, 41, 7):
                for dy in range(-40, 41, 9):
                    pts.append((16 * cx + 8 + dx, 16 * cy + 8 + dy))
        X = np.array([q[0] for q in pts], dtype=np.int64)
        Y = np.array([q[1] for q in pts], dtype=np.int64)
        vec = g.river(X, Y)
        n = w.n
        for i, (x, y) in enumerate(pts):
            want = False
            px, py = x // 16, y // 16
            for cy in range(py - 3, py + 4):
                for cx in range(px - 3, px + 4):
                    if 0 <= cx < n and 0 <= cy < n and g.water[cy, cx] == 1:
                        A = (16 * cx + 8, 16 * cy + 8)
                        B = (int(g.bx[cy, cx]), int(g.by[cy, cx]))
                        want |= river_scalar((x, y), A, B, int(g.hw[cy, cx]))
            ok(bool(vec[i]) == want, "river vector vs scalar at %d %d" % (x, y))
        # heights: bilinear at the cell centres equals the cell's height
        for (x, y) in ((10, 10), (100, 37), (511, 511), (0, 0)):
            ok(g.h1(16 * x + 8, 16 * y + 8) == int(g.hmm[y, x]), "h at centre %d %d" % (x, y))
        res = derive(w, t, shipped_kits())
        inv = [x for x in invariant_failures(res) if not x.startswith("R-")]
        ok(not inv, "shipped-0-512 invariants: %s" % inv[:5])
        msg = tables_problem(w, list(w.stages) + ["plans"], dict(meta_values(t, res)), res.kit_rows, res.rows,
                             res.parts, lambda: res)
        ok(msg == "", "own rows pass the reader: %s" % msg)
    fails += grid_failures() if os.path.exists(GRIDS) else ["no grids file"]
    for f in fails[:60]:
        print("FAIL " + f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    inputs = argv[argv.index("--inputs") + 1] if "--inputs" in argv else INPUTS
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "small"
    try:
        if cmd == "golden":
            text = golden_text(inputs)
            if "--check" in argv:
                with open(GOLDEN, encoding="ascii") as f:
                    same = f.read() == text
                print("golden: %s" % ("same" if same else "DIFFERS"))
                return 0 if same else 1
            with open(GOLDEN, "w", encoding="ascii", newline="\n") as f:
                f.write(text)
            return 0
        if cmd == "identity":
            cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_053
            text = identity_text(inputs, cli)
            if "--check" in argv:
                with open(IDENTITY, encoding="ascii") as f:
                    same = f.read() == text
                print("identity: %s" % ("same" if same else "DIFFERS"))
                return 0 if same else 1
            with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
                f.write(text)
            return 0
        if cmd == "vectors":
            sys.stdout.write("\n".join(vector_lines() + example_lines() + grid_lines()) + "\n")
            return 0
        if cmd == "fixtures":
            return write_fixtures()
        if cmd == "check-world":
            cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
            return check_world(argv[1], tname, cli)
        if cmd == "dump":
            return dump(argv[1], int(argv[2]), tname)
        if cmd == "draw":
            w = load_world(argv[1])
            t, kits = tuning_for(tname)
            res = derive(w, t, kits)
            sc = int(argv[argv.index("--scale") + 1]) if "--scale" in argv else 2
            draw_plan(w, res, int(argv[2]), argv[3], sc)
            return 0
        if cmd == "census":
            jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else 3
            return census(argv[1], tname, jobs)
        if cmd == "selfcheck":
            return selfcheck(inputs)
    except Fatal as e:
        print("fatal: %s" % e)
        return 3
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
