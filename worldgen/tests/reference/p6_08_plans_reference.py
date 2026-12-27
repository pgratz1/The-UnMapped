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
        if V055:   # P6-08b 12
            k.update({n: v[i] for n, v in _KIT_COLS_055.items()})
            k.update({"civic_%d" % (j + 1): CIVIC_055[key][j] for j in range(6)})
        if V056:   # P6-08c 12
            k.update({f[0]: f[4][i] for f in _K056})
            if key == "orc":
                k["grid"] = 30
            if key == "faerie":   # r4 (10.15): well, market, hall, wayshrine (the market glade)
                k.update({"civic_%d" % (j + 1): v for j, v in enumerate((20, 17, 18, 23, 0, 0))})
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
        if n == "lot_w" and v != 0 and v < 4:   # P6-08b 12: plan_kit_values
            return "lot_w out of range"
        if n == "tunnel" and v == 1:   # B-3: the range "0, 2-8"
            return "tunnel out of range"
        if n.startswith("civic_") and v != 0 and v < 17:
            return "%s out of range" % n
    if V055:
        civ = [k["civic_%d" % i] for i in range(1, 7) if k["civic_%d" % i] != 0]
        if len(set(civ)) != len(civ):
            return "civic entries are not distinct"
    if V056:
        return kit_problem_056(k)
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
        if n == "needle_permille" and 0 < t[n] < 1000:   # P6-08c 13: 0 or 1000..10000
            return "needle_permille out of range"
        lo2 = {"sliver_move_max_m": 48, "sliver_grade_max": 2000, "sliver_floor_permille": 300}.get(n)   # r5 13
        if lo2 is not None and 0 < t[n] < lo2:
            return "%s out of range" % n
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
    if V055 and ABS(t, "centre_step_m") > ABS(t, "centre_max_m"):   # P6-08b 13
        out.append("plans: centre_step_m is above centre_max_m")
    if V056:   # P6-08c r4 13: one check per kind, in kind order
        for k in KINDS:
            if ABS(t, "guild_halls_" + k) > ABS(t, "guild_halls_max_" + k):
                out.append("plans: guild_halls_%s is above guild_halls_max_%s" % (k, k))
        mv = ABS(t, "sliver_move_max_m")   # r5 13: only when the field is above 0
        if mv > 0 and mv < ABS(t, "centre_max_m"):
            out.append("plans: sliver_move_max_m is below centre_max_m")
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
        if V055:   # a data root: [derive.plans]; a new field absent from it takes its absent value (13)
            d = d.get("derive", {}).get("plans", d)
            t.update(TUNING_ABSENT)
        t.update({k: v for k, v in d.items() if k in TUNING_NAMES})
    kd = os.path.join(name, "plan_kits")
    if os.path.isdir(kd):
        for fn in sorted(os.listdir(kd)):
            with open(os.path.join(kd, fn), "rb") as f:
                d = tomllib.load(f)
            for key, v in d.get("plan_kit", {}).items():
                if V055:
                    kits.setdefault(key, {}).update(KIT_ABSENT)
                kits.setdefault(key, {}).update(v)
    return t, kits


# --- P6-08b (docs/specs/p6-08b-richer-race-kits.md r1, the [B] sections): generator 0.55.0, schema 31, report v14 -------
# use_055() switches the module to 0.55.0. Every new field is optional and its absent value gives the 0.54.0 rule (12, 13),
# so one grammar serves both: plan_for reads a new field through ABS/KABS, which give the absent value when the field is
# not in the tuning or kit (the 0.54.0 tables have none of them). Readings B-n are in docs/reviews/p6-08b-tests-notes.md.
V055 = False
KIT_FIELDS_055 = KIT_FIELDS + (("lot_w", 0, 24), ("lot_d", 4, 32)) + tuple(("civic_%d" % i, 0, 23) for i in range(1, 7)) + (
    ("tunnel", 0, 8),)
KIT_ABSENT = dict([("lot_w", 0), ("lot_d", 12), ("tunnel", 0)] + [("civic_%d" % i, 0) for i in range(1, 7)])
_KIT_COLS_055 = {"lot_w": (8, 8, 0, 4, 6, 6), "lot_d": (10, 12, 8, 6, 12, 10),   # calibrated at integration (k3)
                 "tunnel": (4, 0, 0, 2, 0, 0)}
CIVIC_055 = {"dwarf": (18, 21, 17, 22, 20, 19), "elf": (18, 20, 17, 23, 19, 0), "faerie": (20, 18, 23, 17, 0, 0),
             "goblin": (17, 21, 22, 20, 18, 0), "human": (17, 18, 19, 21, 20, 22), "orc": (18, 21, 17, 20, 22, 19)}
CIVIC_WORDS = {17: "market", 18: "hall", 19: "inn", 20: "well", 21: "smithy", 22: "granary", 23: "wayshrine"}
_T055 = [("frontage", 0, 1, 0, 1), ("front_m", 1, 8, 3, 3), ("front_step_m", 2, 16, 4, 4), ("access_max_m", 0, 64, 0, 32)]
_T055 += [("square_floor_" + k, 0, 60, 0, v) for k, v in zip(KINDS, (0, 10, 16, 24, 12))]
_T055 += [("civic_" + k, 0, 6, 0, v) for k, v in zip(KINDS, (0, 1, 3, 5, 2))]
_T055 += [(CIVIC_WORDS[u] + "_m", 6, 48, 6, v) for u, v in zip(range(17, 24), (14, 14, 10, 6, 10, 10, 6))]
_T055 += [("sliver_permille", 0, 1000, 0, 500), ("centre_step_m", 4, 32, 16, 16), ("centre_max_m", 48, 128, 48, 80),
          ("gate_shore_m", 16, 64, 16, 32), ("lot_run_max", 1, 32, 8, 8)]
assert len(_T055) == 26
TUNING_ABSENT = {n: a for n, _lo, _hi, a, _v in _T055}
COUNTERS_055 = ("recentred", "landmarks_by_access", "landmarks_unreached", "civic_unplaced", "floor_missed")
FIXTURES_055 = {   # 25.4 of P6-08b: (tuning edits, kit edits); "054" removes every new field (absent values)
    "small": ({}, {}),
    "054": (dict(TUNING_ABSENT), {key: dict(KIT_ABSENT) for key in RACE_KEYS}),
    "frontage-off": ({"frontage": 0}, {}),
    # narrow towns (B-17): a square floor larger than the room by the main streets, so that 6.1 steps (iii) and (iv) fire
    "floor": ({"square_floor_village": 30, "square_floor_town": 40, "square_floor_city": 48, "square_floor_fortress": 30,
               "access_max_m": 64}, {}),
    # recentring on more plans (B-18): a high sliver bound and a fine candidate step
    "sliver": ({"sliver_permille": 800, "centre_step_m": 8, "centre_max_m": 128}, {}),
}


def ABS(t, name):
    return t[name] if name in t else TUNING_ABSENT[name]


def KABS(k, name):
    return k[name] if name in k else KIT_ABSENT[name]


def use_055():
    """Switch the module to generator 0.55.0 (P6-08b [B])."""
    global V055, VERSION, SCHEMA, REPORT_HEADER, GOLDEN, IDENTITY, OUT, INPUTS, KIT_FIELDS, KIT_NAMES, TUNING_FIELDS
    global TUNING_NAMES, COUNTERS, META_KEYS, FIXTURES, GRIDS, CLI_053
    if V055:
        return
    V055 = True
    VERSION, SCHEMA, REPORT_HEADER = "0.55.0", 31, "# worldgen report v14"
    GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08b-plans.txt")
    IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08b-identity.txt")
    GRIDS = os.path.join(DATA_DIR, "grids-p608b.txt")
    OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-08b", "tests")
    INPUTS = os.path.join(OUT, "in")
    CLI_053 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-08", "linux-gcc-release",
                           "tools", "worldgen-cli", "worldgen-cli")   # the 0.54.0 CLI (read only)
    KIT_FIELDS = KIT_FIELDS_055
    KIT_NAMES = tuple(f[0] for f in KIT_FIELDS)
    TUNING_FIELDS = TUNING_FIELDS + tuple((n, lo, hi, v) for n, lo, hi, _a, v in _T055)
    TUNING_NAMES = tuple(f[0] for f in TUNING_FIELDS)
    COUNTERS = COUNTERS + COUNTERS_055
    META_KEYS = tuple(sorted(set("plans." + n for n in TUNING_NAMES + COUNTERS)))
    FIXTURES = FIXTURES_055
    assert len(KIT_FIELDS) == 42 and len(TUNING_FIELDS) == 100 and len(META_KEYS) == 109


def kit_columns_055(k):
    """15.1: the four new plan_kit columns: lot_w, lot_d, civic (six u16 LE), tunnel."""
    civ = b"".join(struct.pack("<H", KABS(k, "civic_%d" % i)) for i in range(1, 7))
    return (KABS(k, "lot_w"), KABS(k, "lot_d"), civ, KABS(k, "tunnel"))


# --- P6-08c (docs/specs/p6-08b-richer-race-kits.md r3, the [C] sections): generator 0.56.0, schema 32, report v15 --------
# use_056() switches the module to 0.56.0 (it implies use_055()). Every [C] field is optional; its absent value gives the
# 0.55.0 rule (12, 13), so plan_for reads each through ABS/KABS and the 0.55.0 mode never sees a [C] step. Readings C-n
# are in docs/reviews/p6-08c-tests-notes.md.
V056 = False
# (name, lo, hi, absent, dwarf, elf, faerie, goblin, human, orc), the column order of 15.2
# shipped values as calibrated in integration (gate_only_mm 38500 by L-C12, goblin arc_2 350, faerie trunk_gap_m 8;
# fix round L-C17: goblin galleries 4)
_K056 = (("terrace_mm", 0, 20000, 0, (0, 2500, 0, 0, 0, 0)), ("gate_only_mm", 0, 100000, 0, (38500, 0, 0, 0, 0, 0)),
         ("gate_only_m", 4, 32, 8, (8,) * 6), ("court_m2k", 0, 2000, 0, (340, 0, 0, 0, 0, 0)),
         ("court_max", 100, 950, 950, (700, 950, 950, 950, 950, 950)), ("galleries", 0, 16, 0, (8, 0, 0, 4, 0, 0)),
         ("arc", 0, 900, 0, (0, 0, 0, 600, 0, 0)), ("arc_2", 0, 900, 0, (0, 0, 0, 350, 0, 0)),
         ("tunnel_loops", 0, 1, 0, (0, 0, 0, 1, 0, 0)), ("trunk_gap_m", 0, 32, 0, (0, 0, 8, 0, 0, 0)),
         ("trunk_m", 1, 8, 2, (2, 2, 3, 2, 2, 2)), ("tower_every", 0, 8, 0, (0, 0, 0, 0, 4, 2)),
         ("tower_m", 4, 12, 6, (6,) * 6), ("grid_main", 0, 1, 0, (0, 0, 0, 0, 0, 1)),
         ("veil_m", 0, 200, 0, (0, 0, 20, 0, 0, 0)), ("veil_welcome_m", 0, 1000, 0, (0, 0, 150, 0, 0, 0)),
         ("lot_vary", 0, 8, 0, (0, 3, 0, 0, 2, 0)), ("great", 0, 6, 0, (2, 3, 4, 5, 1, 6)),
         ("great_m", 6, 48, 16, (20, 16, 12, 14, 20, 20)),
         # r4 (10.7.5, 10.14, 10.15)
         ("gov_m", 6, 48, 12, (14, 12, 8, 10, 14, 14)), ("guild_halls", 0, 1, 0, (1, 1, 0, 1, 1, 1)),
         ("shops", 0, 1, 0, (1, 1, 0, 1, 1, 1)))
assert len(_K056) == 22
KIT_NAMES_056 = tuple(f[0] for f in _K056)
KIT_ABSENT.update({f[0]: f[3] for f in _K056})   # absent at 0.55.0 too: every [C] step is then a no-op
_T056 = [("terrace_max", 0, 16, 0, 8), ("trunk_keep", 0, 1000, 0, 700)]
_T056 += [(n + "_m", 6, 48, 6, v) for n, v in zip(("shrine", "sanctum", "harbour", "mine", "chapter"), (8, 12, 12, 10, 10))]
_T056 += [("chapter_max", 0, 8, 0, 2)]
_T056 += [("great_" + k, 0, 1, 0, v) for k, v in zip(KINDS, (0, 0, 0, 1, 1))]
_T056 += [("seat_near_permille", 0, 1000, 0, 400), ("needle_permille", 0, 10000, 0, 2500), ("needle_floor_m", 4, 64, 16, 16),
          ("dwelling_floor", 0, 1, 0, 1)]
# r4 (10.7.5, 10.14, 10.15), in the order of 13's table
_T056 += [("gov_" + k, 0, 1, 0, v) for k, v in zip(KINDS, (0, 0, 1, 0, 0))]
_T056 += [("guild_halls_" + k, 0, 4, 0, v) for k, v in zip(KINDS, (0, 0, 1, 2, 1))]
_T056 += [("guild_halls_max_" + k, 0, 8, 0, v) for k, v in zip(KINDS, (0, 0, 2, 4, 2))]
_T056 += [("guild_hall_pop", 500, 20000, 3000, 3000), ("guild_hall_m", 6, 48, 6, 10), ("shop_m", 0, 200, 0, 40)]
_T056 += [("shops_" + k, 0, 8, 0, v) for k, v in zip(KINDS, (0, 0, 1, 3, 1))]
assert len(_T056) == 40
# r5 (10.16): the sliver test and its ladder, in the order of 13's table
_T056 += [("sliver_fill_permille", 0, 1000, 0, 250)]
_T056 += [("sliver_across_" + k, 0, 200, 0, v) for k, v in zip(KINDS, (0, 24, 40, 64, 40))]
_T056 += [("sliver_move_max_m", 0, 400, 0, 240), ("sliver_grade_max", 0, 10000, 0, 4000), ("sliver_old_ruins", 0, 1, 0, 1),
          ("sliver_floor_permille", 0, 1000, 0, 600)]
assert len(_T056) == 50
R5_FIELDS = tuple(f[0] for f in _T056[40:])
TUNING_ABSENT.update({n: a for n, _lo, _hi, a, _v in _T056})
COUNTERS_056 = ("gate_only", "needle_capped", "great_missed", "dwelling_missed", "gov_missed", "guild_hall_unplaced",
                "shop_missed", "needle_undone",   # L-C10, L-C14: needle_undone stored (meta key 157)
                "sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced", "sliver_failed")   # r5 (10.16.6)
SLIVER_WORDS = {1: "moved", 2: "steep", 3: "old ruin", 4: "floor shape", 5: "failed"}   # r5 `plan_sliver_word`
GREAT_WORDS = {1: "keep", 2: "great hall", 3: "high house", 4: "moot tree", 5: "great burrow", 6: "chieftain's hall"}
USE_WORDS_056 = {24: "shrine", 25: "sanctum", 26: "harbour house", 27: "old seat", 28: "mine head", 29: "chapter house",
                 30: "great building", 31: "governing house", 32: "guild hall"}
GOV_WORDS = {1: "reeve's hall", 2: "thane's hall", 3: "warden's house", 4: "elder's bower", 5: "boss's den",
             6: "war chief's lodge"}   # r4 10.7.5 `plan_gov_word`
FORM_WORDS = {1: "hill", 2: "mountain"}   # r4 10.2 (d) `plan_form_word`
M_USES_056 = (11, 12, 13, 27, 30, 31)   # 3: [C] adds the old seat and the great building to M; r4 the governing house
STREAMS_056 = (("derive.plans.trunk", 171), ("derive.plans.lot", 172))
# 25.6 fixtures: (tuning edits, kit edits); "055" removes every [C] field and restores orc grid 24 (goblin above stays 600)
FIXTURES_056 = {
    "small": ({}, {}),
    "055": (dict((n, a) for n, _lo, _hi, a, _v in _T056), dict((key, dict([(f[0], f[3]) for f in _K056] +
                                                                           ([("grid", 24)] if key == "orc" else []) +
                                                                           ([("civic_2", 18), ("civic_3", 23), ("civic_4", 17)]
                                                                            if key == "faerie" else [])))
                                                              for key in RACE_KEYS)),
    # C-21: steeper ground does not exist in a shipped world on demand, so the gate-only fixture lowers the bound until
    # some dwarf holds of the small worlds pass it (and keeps galleries and courts)
    "gate-only": ({}, {"dwarf": {"gate_only_mm": 2000}}),
    # C-22: the veil fixture gives the elf and human kits a veil too, so that a plan held by another people is tested
    "veil": ({}, {"human": {"veil_m": 30, "veil_welcome_m": 60}}),
    # great buildings in towns too, more chapter houses, small landmark sides so that more history rows find room
    # r4: towns keep `great_town` 0, so they take governing houses (10.7.5); villages get great buildings
    "great": ({"great_village": 1, "chapter_max": 8, "shrine_m": 6, "sanctum_m": 6, "harbour_m": 6,
               "mine_m": 6, "chapter_m": 6}, {}),
    # r4 (25.6a) trade: more guild halls per head, shop rows only by the floor in towns (shop_m 1 leaves (s2) almost
    # nothing), larger floors, and halls and shops in villages too
    "trade": ({"guild_hall_pop": 1000, "shop_m": 1, "shops_town": 3, "shops_city": 6, "guild_halls_village": 1,
               "guild_halls_max_village": 1, "shops_village": 1}, {}),
    # the needle cap on every plan of fill below 900 (sliver bound raised, cap tight)
    "needle": ({"sliver_permille": 900, "needle_permille": 1000, "needle_floor_m": 4}, {}),
    # the dwelling floor: lots too long to fit (lot_w 24, lot_d 32) and faerie rings never kept (trunk_keep 0)
    "floor": ({"trunk_keep": 0}, {"human": {"lot_w": 24, "lot_d": 32}, "elf": {"lot_w": 24, "lot_d": 32, "lot_vary": 0},
                                  "orc": {"lot_w": 24, "lot_d": 32}, "goblin": {"lot_w": 24, "lot_d": 32}}),
    # r5 25.6b: the shipped data with the ten r5 fields absent: every plan is the r4 plan as integrated
    "sliver-off": (dict((f[0], f[3]) for f in _T056[40:]), {}),
}
FIXTURE_DIRS_056 = {"small": "p608c-small", "055": "p608c-055", "gate-only": "p608c-gate-only", "veil": "p608c-veil",
                    "great": "p608c-great", "needle": "p608c-needle", "floor": "p608c-floor", "trade": "p608c-trade",
                    "sliver-off": "p608c-sliver-off"}


def use_056():
    """Switch the module to generator 0.56.0 (P6-08c [C])."""
    global V056, VERSION, SCHEMA, REPORT_HEADER, GOLDEN, IDENTITY, OUT, INPUTS, KIT_FIELDS, KIT_NAMES, TUNING_FIELDS
    global TUNING_NAMES, COUNTERS, META_KEYS, FIXTURES, GRIDS, CLI_053, STREAM_COUNT, STREAMS, M_USES
    if V056:
        return
    use_055()
    V056 = True
    VERSION, SCHEMA, REPORT_HEADER, STREAM_COUNT = "0.63.0", 38, "# worldgen report v23", 185   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1) (P6-08d: 0.58.0, 34, v17, 180); P6-08d (L-M1) (P6-08a: 0.57.0, 33, v16, 176); P6-08a (L-M1) (P6-08c: 0.56.0, 32, v15, 172)
    STREAMS = STREAMS + STREAMS_056
    GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08c-plans.txt")
    IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08c-identity.txt")
    GRIDS = os.path.join(DATA_DIR, "grids-p608c.txt")
    OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-08c", "tests")
    INPUTS = os.path.join(OUT, "in")
    CLI_053 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-08b", "linux-gcc-release",
                           "tools", "worldgen-cli", "worldgen-cli")   # the 0.55.0 CLI (read only)
    KIT_FIELDS = KIT_FIELDS + tuple((n, lo, hi) for n, lo, hi, _a, _v in _K056)
    KIT_NAMES = tuple(f[0] for f in KIT_FIELDS)
    TUNING_FIELDS = TUNING_FIELDS + tuple((n, lo, hi, v) for n, lo, hi, _a, v in _T056)
    TUNING_NAMES = tuple(f[0] for f in TUNING_FIELDS)
    COUNTERS = COUNTERS + COUNTERS_056
    META_KEYS = tuple(sorted(set("plans." + n for n in TUNING_NAMES + COUNTERS)))
    FIXTURES = FIXTURES_056
    M_USES = M_USES_056
    assert len(KIT_FIELDS) == 64 and len(TUNING_FIELDS) == 150 and len(META_KEYS) == 172


def kit_problem_056(k):
    """12: the [C] checks of plan_kit_values (messages name the field, `plan_kit: <field> is not ...`)."""
    for n, lo, hi, _a, _v in _K056:
        if not lo <= KABS(k, n) <= hi:
            return "plan_kit: %s is not in range" % n
    for n, lo in (("terrace_mm", 1000), ("gate_only_mm", 500), ("arc", 200), ("arc_2", 200), ("trunk_gap_m", 4),
                  ("court_m2k", 10)):
        if 0 < KABS(k, n) < lo:
            return "plan_kit: %s is not 0 or at least %d" % (n, lo)
    if KABS(k, "arc_2") > 0 and (KABS(k, "arc") == 0 or KABS(k, "arc_2") == KABS(k, "arc")):
        return "plan_kit: arc_2 is not allowed without arc or equal to it"
    if KABS(k, "court_m2k") > 0 and not (k["above"] < 1000 and KABS(k, "court_max") >= k["above"]):
        return "plan_kit: court_m2k is not allowed for this kit"
    if KABS(k, "galleries") not in (0, 1, 2, 4, 8, 16):
        return "plan_kit: galleries is not 0, 1, 2, 4, 8 or 16"
    if KABS(k, "galleries") > 0 and not (k["above"] < 1000 and KABS(k, "tunnel") > 0 and KABS(k, "lot_w") > 0):
        return "plan_kit: galleries is not allowed for this kit"
    if KABS(k, "veil_m") > 0 and KABS(k, "veil_welcome_m") < KABS(k, "veil_m"):
        return "plan_kit: veil_welcome_m is not at least veil_m"
    if KABS(k, "gov_m") > KABS(k, "great_m"):   # r4 12
        return "plan_kit: gov_m is above great_m"
    return ""


def kit_columns_056(k):
    """15.2: the 22 new plan_kit columns after `tunnel` (r4: 19 + gov_m, guild_halls, shops)."""
    return tuple(KABS(k, n) for n in KIT_NAMES_056)


def great_word(code):
    """10.7.4 `plan_great_word`: empty for 0 or out of range."""
    return GREAT_WORDS.get(code, "")


def gov_word(code):
    """r4 10.7.5 `plan_gov_word`: empty for 0 or out of range."""
    return GOV_WORDS.get(code, "")


def form_word(form):
    """r4 10.2 (d) `plan_form_word`: empty for 0 or out of range."""
    return FORM_WORDS.get(form, "")


def n_guild_halls(kit_gh, gh_kind, gh_max, P, pop):
    """r4 10.14: n_g, no draw."""
    return 0 if kit_gh == 0 else min(gh_max, gh_kind + P // pop)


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


LAYERS = ("elevation", "water", "river", "flow_dir", "rock_district", "region")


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
        try:   # P6-08b A4: the history tables' end year (one past the last phase's end year), for PL0
            r_ = c.execute("SELECT MAX(end_year) FROM phase").fetchone()
            w.E_tables = None if r_ is None or r_[0] is None else int(r_[0]) + 1
        except sqlite3.Error:
            w.E_tables = None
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
        # P6-08c 10.7.1: factions (id, kind, seat) and the chapter rows (faction, settlement, since, until)
        w.factions = q("SELECT id, kind, seat FROM faction ORDER BY id") if tab("faction") else []
        w.chapters = q("SELECT a_id, b_id, since, until FROM relation WHERE kind = 'chapter' AND a_type = 7 AND "
                       "b_type = 4 ORDER BY a_id, b_id, since")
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
        p.fy = fy   # r5 10.16.2: an old ruin for p fell in or before this year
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
        reach = max(48, ABS(t, "centre_max_m"), ABS(t, "sliver_move_max_m") if V056 else 0)
        lim = 2 * (p.Rcap + reach) + gap   # P6-08b 4.1 and r5 10.16.2: the wider filter
        nb = []
        for j in np.nonzero(d2 < (lim + 1) ** 2)[0]:
            if j == i:
                continue
            D = isqrt(int(d2[j]))
            if D < lim:
                q = S[j]
                nb.append((q.O, D, q.ruined_year is not None and q.ruined_year <= p.fy))   # r5: an old ruin for p
        p.nb = nb
        # r5 10.16.2 test 4: the plans whose nominal disc a candidate within the move bound could reach (an exact
        # skip: |P| <= move + 2 for every candidate, so a plan farther than R_t + move + 2 cannot bind)
        mv = ABS(t, "sliver_move_max_m") if V056 else 0
        p.discs = []
        if mv > 0:
            for j in range(len(S)):
                if j != i and isqrt(int(d2[j])) <= S[j].R + mv + 2:
                    q = S[j]
                    p.discs.append((q.O, q.R, q.ruined_year is not None and q.ruined_year <= p.fy))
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
    if V056:
        ctx.K_trunk = core.stream_key(w.seed, STREAMS[2][0])
        ctx.K_lot = core.stream_key(w.seed, STREAMS[3][0])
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


def allowed(p, X, Y, gap, skip_old=False):
    """6; r5 10.16.2: in a ruin-relaxed mode the old ruins for p are left out."""
    X = np.asarray(X, dtype=np.int64)
    Y = np.asarray(Y, dtype=np.int64)
    ok = np.ones(X.shape, dtype=bool)
    ds = (X - p.O[0]) ** 2 + (Y - p.O[1]) ** 2
    for O, D, old in p.nb:
        if skip_old and old:
            continue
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


# --- P6-08b primitives (2, 7) -----------------------------------------------------------------------------------------
M_USES = (11, 12, 13)   # P6-08b 3: seat, temple, guild house


def within(P, A, B, n):
    """P6-08b 2: P is within D (2D = n) of the segment (A, B)."""
    L2 = norm2(sub(B, A))
    tt = (P[0] - A[0]) * (B[0] - A[0]) + (P[1] - A[1]) * (B[1] - A[1])
    if tt <= 0:
        return 4 * norm2(sub(P, A)) <= n * n
    if tt >= L2:
        return 4 * norm2(sub(P, B)) <= n * n
    return 4 * cross(sub(B, A), sub(P, A)) ** 2 <= n * n * L2


def within_arr(X, Y, A, B, n):
    ux, uy = B[0] - A[0], B[1] - A[1]
    L2 = ux * ux + uy * uy
    qx, qy = X - A[0], Y - A[1]
    tt = qx * ux + qy * uy
    pa = qx * qx + qy * qy
    pb = (X - B[0]) ** 2 + (Y - B[1]) ** 2
    cr = ux * qy - uy * qx
    return np.where(tt <= 0, 4 * pa <= n * n, np.where(tt >= L2, 4 * pb <= n * n, 4 * cr * cr <= n * n * L2))


def within_poly_arr(X, Y, Q, n, closed=True):
    m = np.zeros(np.asarray(X).shape, dtype=bool)
    k = len(Q)
    for i in range(k if closed else k - 1):
        m |= within_arr(X, Y, Q[i], Q[(i + 1) % k], n)
    return m


def plan_fill(C, V, R):
    """P6-08b 2: fill(C) of a footprint about C."""
    if R == 0:
        return 1000
    a2 = sum(cross(sub(V[k], C), sub(V[(k + 1) % 16], C)) for k in range(16))
    return a2 * 1000000 // (6284 * R * R)


def midpoints(cs):
    return [(rnd(cs[j][0] + cs[(j + 1) % 4][0], 2), rnd(cs[j][1] + cs[(j + 1) % 4][1], 2)) for j in range(4)]


def strictly_in_arr(cs, X, Y):
    """P6-08b 2: inside the closed quadrilateral and not within 1.5 of its boundary."""
    m = in_plot(cs, X, Y)
    if not m.any():
        return m
    return m & ~within_poly_arr(X, Y, cs, 3)


def fronts_line(cs, S, w, fm):
    """P6-08b 3 (distance part): some sample of S within (w + 2 front_m)/2 of the quadrilateral's boundary."""
    S = np.asarray(S, dtype=np.int64).reshape(-1, 2)
    if len(S) == 0:
        return False
    return bool(within_poly_arr(S[:, 0], S[:, 1], cs, w + 2 * fm).any())


def fronts_square(cs, sq, fm):
    """P6-08b 3: two quadrilaterals within front_m of each other (corner against side, both ways)."""
    n = 2 * fm
    for a, b in ((cs, sq), (sq, cs)):
        for c in a:
            for i in range(4):
                if within(c, b[i], b[(i + 1) % 4], n):
                    return True
    return False


def in_quad3(cs, X, Y):
    """7: the closed test with the orientation taken from the first three corners."""
    a2 = cross(sub(cs[1], cs[0]), sub(cs[2], cs[0]))
    sg = 1 if a2 > 0 else -1
    m = np.ones(np.asarray(X).shape, dtype=bool)
    for i in range(4):
        a, b = cs[i], cs[(i + 1) % 4]
        m &= ((b[0] - a[0]) * (Y - a[1]) - (b[1] - a[1]) * (X - a[0])) * sg >= 0
    return m


def lot_quads(pts, n):
    """P6-08b 7 (`PlanIndex::lot_quads`): lot i of a row of n, front and back edges split by rnd-interpolation."""
    fs, fe, be, bs = pts
    out = []
    for i in range(n):
        f0 = (fs[0] + rnd((fe[0] - fs[0]) * i, n), fs[1] + rnd((fe[1] - fs[1]) * i, n))
        f1 = (fs[0] + rnd((fe[0] - fs[0]) * (i + 1), n), fs[1] + rnd((fe[1] - fs[1]) * (i + 1), n))
        b0 = (bs[0] + rnd((be[0] - bs[0]) * i, n), bs[1] + rnd((be[1] - bs[1]) * i, n))
        b1 = (bs[0] + rnd((be[0] - bs[0]) * (i + 1), n), bs[1] + rnd((be[1] - bs[1]) * (i + 1), n))
        out.append([f0, f1, b1, b0])
    return out


def chords(pts):
    """P6-08b 7 step 1: maximal runs of consecutive non-zero segments of equal bearing, as (A, B)."""
    segs = [(pts[i], pts[i + 1]) for i in range(len(pts) - 1) if pts[i] != pts[i + 1]]
    out, i = [], 0
    while i < len(segs):
        bb = bearing(sub(segs[i][1], segs[i][0]))
        j = i
        while j + 1 < len(segs) and bearing(sub(segs[j + 1][1], segs[j + 1][0])) == bb:
            j += 1
        out.append((segs[i][0], segs[j][1]))
        i = j + 1
    return out


def lot_geometry(A, B, lw, ld, w, sg):
    """P6-08b 7 step 2 for one side sg (+4, -4): (F list, d, lot quads)."""
    v = sub(B, A)
    d = bearing(v)
    L = isqrt(norm2(v))
    ns = L // lw
    F = [add(A, (rnd(v[0] * l * lw, L), rnd(v[1] * l * lw, L))) for l in range(ns + 1)] if ns else []
    e = (w + 1) // 2 + 1
    o1, o2 = off(e, d + sg), off(e + ld, d + sg)
    lots = [[add(F[l], o1), add(F[l + 1], o1), add(F[l + 1], o2), add(F[l], o2)] for l in range(ns)]
    return F, d, o1, o2, lots


def split_runs_closed_short(pts):
    """Audit A2: a closed line with fewer than two samples comes back unchanged (the reference's split_closed is only
    called on rings of 17 points; this is the rule the C++ unit test asks of `split_runs`)."""
    S, _ = samples(pts)
    if len(S) < 2:
        return [list(pts)]
    return None


def geometry(ctx, p, C, gm=1000, skip_old=False, Rf=None):
    """7.2 entries and axis, 7.3 rays (walk, spikes) at centre C (P6-08b 4.1 calls it at every candidate).
    r5 10.16.3: gm the grade multiplier per mille (modes G and R), skip_old the ruin relaxation, Rf the floor shape's
    radius (mode F: walk to Rf with no grade test, no jitter, spikes or guard; every nominal is Rf)."""
    t, g = ctx.t, ctx.ground
    kF = kit_of(ctx, p.F)
    O = p.O
    OC = add(O, C)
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
    jit = kF["jitter"]
    gap = t["gap_m"]
    walk, Rk_l = [], []
    if Rf is not None:   # mode F
        for k in range(16):
            wk = 0
            if Rf >= 2:
                rs = np.arange(2, Rf + 1, 2, dtype=np.int64)
                ox, oy = off_arr(rs, k)
                X, Y = O[0] + C[0] + ox, O[1] + C[1] + oy
                ok = g.in_map(X, Y) & ~g.open_water(X, Y) & allowed(p, X, Y, gap, skip_old)
                bad = np.nonzero(~ok)[0]
                wk = 2 * (len(rs) if len(bad) == 0 else int(bad[0]))
            walk.append(wk)
            Rk_l.append(Rf)
        V = [add(C, off(walk[k], k)) for k in range(16)]
        return gate_list, k0, walk, list(walk), Rk_l, V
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
            ok = g.in_map(X, Y) & ~g.open_water(X, Y) & allowed(p, X, Y, gap, skip_old) & \
                (np.abs(hh - hprev) <= 2 * kF["max_grade"] * gm // 1000)
            bad = np.nonzero(~ok)[0]
            nok = len(rs) if len(bad) == 0 else int(bad[0])
            wk = 2 * nok
        walk.append(wk)
    r_k = spikes(walk, t["spike"])
    V = [add(C, off(r_k[k], k)) for k in range(16)]
    return gate_list, k0, walk, r_k, Rk_l, V


def l_street(G, C, k0):
    """P6-08c 10.6: the L-street's points (G, Q, C with equal points dropped) and the a2 of PC1."""
    v = sub(C, G)
    lst = [(k0 + 4 * i) % 16 for i in range(4)]
    dot = {a: v[0] * DX[a] + v[1] * DY[a] for a in range(16)}
    a1 = lst[0]
    for a in lst[1:]:
        if dot[a] > dot[a1]:
            a1 = a
    L1 = rnd(dot[a1], 1024)
    Q = add(G, off(L1, a1))
    pts = [G]
    if Q != G and Q != C:
        pts.append(Q)
    if C != G:
        pts.append(C)
    return pts


def l_street_a2(G, C, k0):
    v = sub(C, G)
    lst = [(k0 + 4 * i) % 16 for i in range(4)]
    dot = {a: v[0] * DX[a] + v[1] * DY[a] for a in range(16)}
    a1 = lst[0]
    for a in lst[1:]:
        if dot[a] > dot[a1]:
            a1 = a
    b1, b2 = (a1 + 4) % 16, (a1 + 12) % 16
    return a1, (b2 if dot[b2] > dot[b1] else b1)


# --- r5 10.16: no sliver plans --------------------------------------------------------------------------------------
def sliver_measure(V, C, R, across_kind, fill_min):
    """10.16.1 `plan_sliver_test`: (fill, across, need, passes)."""
    fill = plan_fill(C, V, R)
    across = min(isqrt(norm2(sub(V[k], V[k + 8]))) for k in range(8))
    need = min(across_kind, R)
    return fill, across, need, fill >= fill_min and across >= need


def sliver_test(p, t, C, V):
    return sliver_measure(V, C, p.R, ABS(t, "sliver_across_" + KINDS[p.kind - 1]), ABS(t, "sliver_fill_permille"))


def sliver_candidates(t, C1):
    """10.16.2: index 0 is C_1, then off(r, k) by ring and ray, an equal point skipped."""
    L = [C1]
    seen = {C1}
    st, mv = ABS(t, "centre_step_m"), ABS(t, "sliver_move_max_m")
    if mv > 0:
        r = st
        while r <= mv:
            for k in range(16):
                P = off(r, k)
                if P not in seen:
                    seen.add(P)
                    L.append(P)
            r += st
    return L


def region_of(ctx, X, Y):
    rl = ctx.w.layers.get("region")
    if rl is None:
        return 0
    return int(rl[(Y // 16) * ctx.n + X // 16])


def sliver_placeable(ctx, p, P, relaxed):
    """10.16.2 tests 1 to 4 for a candidate of index >= 1."""
    g = ctx.ground
    X, Y = p.O[0] + P[0], p.O[1] + P[1]
    a = np.array([X]), np.array([Y])
    if not bool(g.in_map(*a)[0]) or bool(g.wet(*a)[0]):
        return False
    if region_of(ctx, X, Y) != region_of(ctx, p.O[0], p.O[1]):
        return False
    if not bool(allowed(p, *a, ctx.t["gap_m"], relaxed)[0]):
        return False
    for O2, R2, old in p.discs:
        if relaxed and old:
            continue
        if (X - O2[0]) ** 2 + (Y - O2[1]) ** 2 <= R2 * R2:
            return False
    return True


def sliver_frame(ctx, p, C, r_k, V):
    """10.16.3: the build ring of 8 with 10.2 (a) and (b) and the dry test of 8.1 with 4.2, for the link: (Wr, b, dry).
    Nothing is stored."""
    t, g = ctx.t, ctx.ground
    kF, kW = kit_of(ctx, p.F), kit_of(ctx, p.W)
    O = p.O
    above = kF["above"]
    a_s = above
    if above < 1000 and KABS(kF, "court_m2k") > 0:
        Rc = isqrt(p.pop * KABS(kF, "court_m2k") // 3142)
        a_s = min(max(Rc * 1000 // max(p.R, 1), above), KABS(kF, "court_max"))
    b = [r_k[k] if above == 1000 else (r_k[k] * a_s // 1000) // 2 * 2 for k in range(16)]
    if p.walled:
        b = [max(0, x - kW["wall_inset"]) for x in b]
    if above < 1000 and KABS(kF, "gate_only_mm") > 0:
        hs = [g.h1(O[0] + C[0], O[1] + C[1])] + [g.h1(O[0] + V[k][0], O[1] + V[k][1]) for k in range(16)]
        if max(hs) - min(hs) >= KABS(kF, "gate_only_mm"):
            b = [min(x, KABS(kF, "gate_only_m")) for x in b]
    Wr = [add(C, off(b[k], k)) for k in range(16)]
    gs = ABS(t, "gate_shore_m")

    def one(P, f):
        return bool(f(np.array([O[0] + P[0]], dtype=np.int64), np.array([O[1] + P[1]], dtype=np.int64))[0])
    dryW = []
    for k in range(16):
        d = not one(Wr[k], g.wet)
        if d:
            Pq = add(C, off(b[k] + gs, k))
            d = one(Pq, g.in_map) and not one(Pq, g.open_water)
            if d and gs > 16:
                d = not any(one(q, g.open_water) for q in samples([Wr[k], Pq])[0])
        dryW.append(d)
    return Wr, b, dryW


def sliver_link_gate(ctx, p, C, Wr, gates):
    """10.16.4: the valid gate of the smallest (|G_g|^2, ray), or None. gates: (ray, ref)."""
    g = ctx.ground
    O = p.O
    best = None
    for ray, ref in gates:
        G = Wr[ray]
        S = samples([G, (0, 0)])[0]
        X = np.array([q[0] for q in S], dtype=np.int64)
        Y = np.array([q[1] for q in S], dtype=np.int64)
        if g.open_water(O[0] + X, O[1] + Y).any():
            continue
        far = 4 * ((X - G[0]) ** 2 + (Y - G[1]) ** 2) > 36
        if (far & inside_arr(Wr, C, X, Y)).any():
            continue
        key = (norm2(G), ray)
        if best is None or key < best[0]:
            best = (key, ray, ref)
    return best


def sliver_ladder(ctx, p, C1, geom1):
    """10.16.5: (value, C, geometry) of the first step that accepts a candidate, or None (failed)."""
    t = ctx.t
    kF = kit_of(ctx, p.F)
    L = sliver_candidates(t, C1)

    def evaluate(i, mode, m):
        relaxed = mode == "R" or (mode == "F" and ABS(t, "sliver_old_ruins") == 1)
        P = L[i]
        if i > 0 and not sliver_placeable(ctx, p, P, relaxed):
            return None
        if mode == "F":
            Rf = ((p.R * ABS(t, "sliver_floor_permille") // 1000) // 2) * 2
            gg = geometry(ctx, p, P, 1000, relaxed, Rf)
        else:
            gm = m if mode == "G" else ((ABS(t, "sliver_grade_max") or 1000) if mode == "R" else 1000)
            gg = list(geometry(ctx, p, P, gm, relaxed))
            r_k, V = gg[3], gg[5]
            if ABS(t, "needle_permille") > 0 and ABS(t, "sliver_permille") > 0 and \
                    plan_fill(P, V, p.R) < ABS(t, "sliver_permille"):   # 10.9 on the candidate, never undone
                m_ = sorted(r_k)[7]
                cap = max(m_ * ABS(t, "needle_permille") // 1000, ABS(t, "needle_floor_m")) // 2 * 2
                r2 = [min(x, cap) for x in r_k]
                gg[3], gg[5] = r2, [add(P, off(r2[k], k)) for k in range(16)]
            gg = tuple(gg)
        V = gg[5]
        fill, _a, _n, ok = sliver_test(p, t, P, V)
        if not ok:
            return None
        if not (inside1(V, P, (0, 0)) or near_boundary(V, (0, 0))):   # 10.16.4: needs a link
            if not sliver_link_ok(ctx, p, P, gg):
                return None
        return (-fill, norm2(P), i), gg

    steps = []
    if ABS(t, "sliver_move_max_m") > 0:
        steps.append((1, "N", 1000, 1))
    if ABS(t, "sliver_grade_max") > 0:
        m = 2000
        while m <= ABS(t, "sliver_grade_max"):
            steps.append((2, "G", m, 0))
            m += 1000
    if ABS(t, "sliver_old_ruins") == 1:
        steps.append((3, "R", 1000, 0))
    if ABS(t, "sliver_floor_permille") > 0:
        steps.append((4, "F", 1000, 0))
    for value, mode, m, first in steps:
        best = None
        for i in range(first, len(L)):
            e = evaluate(i, mode, m)
            if e is not None and (best is None or e[0] < best[0]):
                best = e
        if best is not None:
            return value, L[best[0][2]], best[1]
    return None


def sliver_link_ok(ctx, p, C, gg):
    gate_list, k0, _walk, r_k, _Rk, V = gg
    Wr, b, dryW = sliver_frame(ctx, p, C, r_k, V)
    kn = KINDS[p.kind - 1]
    rays = [gt["ray"] for gt in gate_list]
    gates = [(gt["ray"], gt["ref"]) for gt in gate_list]
    gates += [(k, 0) for k in field_gate_rays(rays, b, dryW, r_k, k0, ctx.t["gates_min_" + kn])]
    return sliver_link_gate(ctx, p, C, Wr, gates) is not None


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
    # P6-08b
    pl.C0, pl.f0, pl.fill, pl.recentred = None, None, None, 0
    pl.by_access, pl.civic_unplaced, pl.floor_missed, pl.floor_step = 0, 0, 0, 0
    pl.cut_streets, pl.seat_stage, pl.plot_log = 0, 0, []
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
    pl.C0 = C
    gate_list, k0, walk, r_k, Rk_l, V = geometry(ctx, p, C)
    # P6-08b 4.1 recentring
    if not all(x == 0 for x in r_k):
        f0 = plan_fill(C, V, p.R)
        pl.f0 = pl.fill = f0
        sl_ = ABS(t, "sliver_permille")
        if sl_ > 0 and f0 < sl_:
            best = (f0, C, (gate_list, k0, walk, r_k, Rk_l, V), 0)
            step_c, cmax = ABS(t, "centre_step_m"), ABS(t, "centre_max_m")
            idx, r = 0, step_c
            while r <= cmax:
                for k in range(16):
                    idx += 1
                    P = off(r, k)
                    if P == C or not okpt(P):
                        continue
                    gg = geometry(ctx, p, P)
                    Vp = gg[5]
                    if not (inside1(Vp, P, (0, 0)) or near_boundary(Vp, (0, 0))):
                        continue
                    f = plan_fill(P, Vp, p.R)
                    if f > best[0]:
                        best = (f, P, gg, idx)
                r += step_c
            if best[1] != C:
                C = best[1]
                gate_list, k0, walk, r_k, Rk_l, V = best[2]
                pl.recentred, pl.fill, pl.recentre_idx = 1, best[0], best[3]
    pl.needle_capped = 0
    if V056 and pl.fill is not None and ABS(t, "needle_permille") > 0 and ABS(t, "sliver_permille") > 0 and \
            pl.fill < ABS(t, "sliver_permille"):   # P6-08c 10.9
        m_ = sorted(r_k)[7]
        cap = max(m_ * ABS(t, "needle_permille") // 1000, ABS(t, "needle_floor_m")) // 2 * 2
        r2 = [min(x, cap) for x in r_k]
        if r2 != list(r_k):
            V2 = [add(C, off(r2[k], k)) for k in range(16)]
            if inside1(V2, C, (0, 0)) or near_boundary(V2, (0, 0)):
                pl.needle_capped = 1
                r_k = r2
                V = V2
            else:   # L-C9 (reading C-25): the cap may never put the anchor outside its footprint; undone and counted
                pl.needle_undone = 1
    pl.sliver = 0
    if V056 and not all(x == 0 for x in r_k) and not sliver_test(p, t, C, V)[3]:   # r5 10.16: the ladder
        ch = sliver_ladder(ctx, p, C, (gate_list, k0, walk, r_k, Rk_l, V))
        if ch is None:
            pl.sliver = 5
        else:
            pl.sliver, C, (gate_list, k0, walk, r_k, Rk_l, V) = ch
    pl.C = C
    OC = add(O, C)
    pl.k0 = k0
    pl.cut = sum(1 for k in range(16) if r_k[k] < Rk_l[k])   # cut after spikes (7.3)
    pl.w, pl.r, pl.Rk = walk, r_k, Rk_l
    pl.V = V
    if all(r == 0 for r in r_k):
        pl.empty = True
        pl.spike_emptied = any(x > 0 for x in walk)
        return finish(ctx, pl)
    parts = pl.parts   # [kind, use, race, width, ref, points]
    parts.append([1, 0, p.F, 0, 0, V])
    above = kF["above"]
    a_s = above   # P6-08c 10.2 (a): the court by population replaces `above` in 7.4 and 8
    if above < 1000 and KABS(kF, "court_m2k") > 0:
        Rc = isqrt(p.pop * KABS(kF, "court_m2k") // 3142)
        a_s = min(max(Rc * 1000 // max(p.R, 1), above), KABS(kF, "court_max"))
    pl.a_s = a_s
    if above < 1000:
        parts.append([2, 0, p.F, 0, 0, [add(C, off((r_k[k] * a_s // 1000) // 2 * 2, k)) for k in range(16)]])
    Kp = [add(C, off(r_k[k] * kF["core"] // 1000, k)) for k in range(16)]   # 7.4 core polygon
    # 8 build ring
    b = [r_k[k] if above == 1000 else (r_k[k] * a_s // 1000) // 2 * 2 for k in range(16)]
    if p.walled:
        b = [max(0, x - kW["wall_inset"]) for x in b]
    Wr = [add(C, off(b[k], k)) for k in range(16)]
    pl.gate_only = 0
    pl.form = 0
    if above < 1000 and KABS(kF, "gate_only_mm") > 0:   # P6-08c 10.2 (b), r4: relief over C and the 16 V_k (after 10.9)
        hs = [g.h1(O[0] + C[0], O[1] + C[1])] + [g.h1(O[0] + V[k][0], O[1] + V[k][1]) for k in range(16)]
        pl.relief = max(hs) - min(hs)
        pl.form = 1   # r4 10.2 (d): hill unless gate-only
        if pl.relief >= KABS(kF, "gate_only_mm"):
            pl.form = 2
            pl.gate_only = 1
            b = [min(x, KABS(kF, "gate_only_m")) for x in b]
            Wr = [add(C, off(b[k], k)) for k in range(16)]
            parts[1] = [2, 0, p.F, 0, 0, list(Wr)]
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
    # 8.1 field gates (P6-08b 4.2: gate_shore_m; B-1: the segment test only when it is above 16)
    gs = ABS(t, "gate_shore_m")
    dryW = [not box.at(box.wet, Wr[k], True) for k in range(16)]
    for k in range(16):   # L-P19: dry land beyond the build ring (inside the map, not open water)
        if dryW[k]:
            Pq = add(C, off(b[k] + gs, k))
            xq, yq = np.array([O[0] + Pq[0]], dtype=np.int64), np.array([O[1] + Pq[1]], dtype=np.int64)
            dryW[k] = bool(g.in_map(xq, yq)[0]) and not bool(g.open_water(xq, yq)[0])
            if dryW[k] and gs > 16:
                dryW[k] = not any(ow_s(samples([Wr[k], Pq])[0]))
    for k in field_gate_rays([gt["ray"] for gt in gate_list], b, dryW, r_k, k0, t["gates_min_" + kn]):
        gate_list.append({"ray": k, "cls": 1, "ref": 0, "field": True, "harbours": []})
    gate_list.sort(key=lambda gt: gt["ray"])
    pl.gates = gate_list
    pl.link_ray = None   # r5 10.16.4: the link gate of a moved plan whose anchor is off its footprint
    if V056 and 1 <= pl.sliver <= 4 and not (inside1(V, C, (0, 0)) or near_boundary(V, (0, 0))):
        lg = sliver_link_gate(ctx, p, C, Wr, [(gt["ray"], gt["ref"]) for gt in gate_list])
        assert lg is not None, "r5: the chosen candidate's link gate"
        pl.link_ray = lg[1]
    entry_rays = [gt["ray"] for gt in gate_list if not gt["field"]]
    # walls
    walls = []
    if p.walled and not pl.gate_only and not all(q == C for q in Wr):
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
        gt["seq"], gt["half"] = len(parts), half
    # 9.1 main streets
    sq = (t["square_" + kn] * kF["square"] // 1000) // 2 * 2
    if sq < 6:
        sq = 0   # R-7: no square, stop = max(step, 2)
    step = t["step_m"]
    stop = max(step, sq // 2 + 2)
    sm = t["straight_m"]
    raw = []   # (points, width, use, ref, closed)
    pl.lstreets = []
    for gt in gate_list:
        k = gt["ray"]
        P0 = Wr[k]
        lpts = l_street(P0, C, k0) if KABS(kF, "grid_main") == 1 and kF["grid"] > 0 else None   # P6-08c 10.6
        if lpts is not None:
            if len(lpts) < 2:
                lpts = None
            else:
                SL = samples(lpts)[0]
                ax_, ay_ = arr(SL)
                if not (built(ax_ - O[0], ay_ - O[1]).all() and not g.open_water(ax_, ay_).any()):
                    lpts = None
        if lpts is not None:
            pl.lstreets.append((k, lpts))
            raw.append((lpts, wid(gt["cls"]), 1, gt["ref"], False))
            for sid, Q in gt["harbours"]:
                Qh = sub(Q, O)
                if not inside1(V, C, Qh):
                    raw.append(([Qh, P0], st, 4, sid, False))
            if k == pl.link_ray:   # r5 10.16.4: the link, after the gate's main street and quay leads
                raw.append(([P0, (0, 0)], wid(gt["cls"]), 8, gt["ref"], False))
            continue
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
        if k == pl.link_ray:   # r5 10.16.4: the link, after the gate's main street and quay leads
            raw.append(([P0, (0, 0)], wid(gt["cls"]), 8, gt["ref"], False))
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
    plots = []   # [use, ref, race, corners, mask, extra]
    towers = []  # P6-08c 10.5: [use, ref seq, race, corners, mask]
    acc = []     # P6-08b 5.3: access lanes in placement order
    tunnels = []  # P6-08b 5.4: tunnels in placement order
    sqh = [None]  # the square plot, if placed
    # Lead ruling L-C16: the governing building searched again in 10.0 step 13, after the grid, lanes, arcs, galleries
    # and lots: every laid piece counts, lot rows are obstacles, and a below plot holds no gallery sample
    late = {"on": False, "pieces": [], "gal": [], "lots": [], "owner": None}
    frontage = ABS(t, "frontage") == 1
    fm, fstep, amax = ABS(t, "front_m"), ABS(t, "front_step_m"), ABS(t, "access_max_m")
    tun_w = KABS(kF, "tunnel")
    below_ok = above < 1000 and tun_w > 0   # P6-08b 2: only such a kit places below plots under frontage 1

    def res_arr(X, Y):
        return reserved_mask(ctx, p, O[0] + X, O[1] + Y)
    _sc = {}

    def samp(part):
        e = _sc.get(id(part))
        if e is None or e[0] is not part or e[1] != part[5]:
            e = (part, list(part[5]), np.array(samples(part[5])[0], dtype=np.int64).reshape(-1, 2))
            _sc[id(part)] = e
        return e[2]

    def plot_mask():
        m = np.zeros(RX.shape, dtype=bool)
        for pq in plots + towers:   # P6-08c 10.5: stored towers are marked as plots
            m |= pq[4]
        return m

    def free_now():
        f_ = r_inside & r_dry & ~r_res & ~line & ~plot_mask()
        if late["on"]:
            f_ &= late["owner"] == 0
        return f_

    def gal_clear(cs):
        if not late["on"]:
            return True
        for gl in late["gal"]:
            S = samp(gl)
            if strictly_in_arr(cs, S[:, 0], S[:, 1]).any():
                return False
        return True

    def sub_mask(cs, quad3=False):
        xs = [c[0] for c in cs]
        ys = [c[1] for c in cs]
        i0 = max(0, -((C[0] - min(xs)) // 2) + M2)
        i1 = min(2 * M2, (max(xs) - C[0]) // 2 + M2)
        j0 = max(0, -((C[1] - min(ys)) // 2) + M2)
        j1 = min(2 * M2, (max(ys) - C[1]) // 2 + M2)
        if i0 > i1 or j0 > j1:
            return None
        sl = (slice(j0, j1 + 1), slice(i0, i1 + 1))
        return sl, (in_quad3 if quad3 else in_plot)(cs, RX[sl], RY[sl])

    def raster_free(cs, free):
        r_ = sub_mask(cs)
        return r_ is None or not (r_[1] & ~free[r_[0]]).any()

    def inmap1(cs):
        """r4 L-C1: every integer metre point of the closed quadrilateral is inside the map."""
        x0, x1 = min(c[0] for c in cs), max(c[0] for c in cs)
        y0, y1 = min(c[1] for c in cs), max(c[1] for c in cs)
        XX, YY = np.meshgrid(np.arange(x0, x1 + 1, dtype=np.int64), np.arange(y0, y1 + 1, dtype=np.int64))
        m = in_quad3(cs, XX, YY)
        return not m.any() or bool(g.in_map(O[0] + XX[m], O[1] + YY[m]).all())

    def dry1(cs):
        """Integration reading R-3 (lead ruling L-B6): no integer point of the closed quadrilateral is wet."""
        x0, x1 = min(c[0] for c in cs), max(c[0] for c in cs)
        y0, y1 = min(c[1] for c in cs), max(c[1] for c in cs)
        XX, YY = np.meshgrid(np.arange(x0, x1 + 1, dtype=np.int64), np.arange(y0, y1 + 1, dtype=np.int64))
        m = in_quad3(cs, XX, YY)
        return not (m.any() and g.wet(O[0] + XX[m], O[1] + YY[m]).any())

    def laid_now():
        return (late["pieces"] if late["on"] else streets_a) + acc

    def street_clear(cs, pieces):
        x0, x1 = min(c[0] for c in cs), max(c[0] for c in cs)
        y0, y1 = min(c[1] for c in cs), max(c[1] for c in cs)
        for pc in pieces:
            S = samp(pc)
            sel = (S[:, 0] >= x0) & (S[:, 0] <= x1) & (S[:, 1] >= y0) & (S[:, 1] <= y1)
            if sel.any() and strictly_in_arr(cs, S[sel, 0], S[sel, 1]).any():
                return False
        return True

    def fronts_direct(cs, use, pieces):
        uses = (1,) if use in M_USES else (1, 2, 3, 5, 6, 7)   # 7: arcs (laid only by L-C16's time)
        for pc in pieces:
            if pc[1] in uses and fronts_line(cs, samp(pc), pc[3], fm):
                return True
        return sqh[0] is not None and fronts_square(cs, sqh[0][3], fm)

    def seg_arr(A, B):
        S = samples([A, B])[0]
        return np.array([q[0] for q in S], dtype=np.int64), np.array([q[1] for q in S], dtype=np.int64)

    def access_lane(cs, uses, excl, with_square=True):
        """5.3: the first valid pair (edge midpoint, target sample), or None."""
        if amax <= 0:
            return None
        mids = midpoints(cs)
        tgt = []
        if with_square and sqh[0] is not None:
            q4 = sqh[0][3]
            tgt.append((0, np.array(samples(q4 + [q4[0]])[0], dtype=np.int64)))
        for i, pc in enumerate(late["pieces"] if late["on"] else streets_a):   # piece order; access lanes are never targets
            if pc[1] in uses:
                tgt.append((i + 1, samp(pc)))
        rows = []
        for j, m in enumerate(mids):
            for sq_, S in tgt:
                d2 = (S[:, 0] - m[0]) ** 2 + (S[:, 1] - m[1]) ** 2
                for i_ in np.nonzero((d2 > 0) & (d2 <= amax * amax))[0].tolist():   # R-11: a lane of length 0 is none
                    rows.append((int(d2[i_]), j, sq_, i_))
        rows.sort()
        tdict = dict(tgt)
        for d2, j, sq_, i_ in rows:
            q = (int(tdict[sq_][i_][0]), int(tdict[sq_][i_][1]))
            X, Y = seg_arr(mids[j], q)
            if not built(X, Y).all() or g.wet(O[0] + X, O[1] + Y).any() or res_arr(X, Y).any():
                continue
            if any(strictly_in_arr(pq[3], X, Y).any() for pq in plots + towers if pq is not excl):   # C-1: towers too
                continue
            if strictly_in_arr(cs, X, Y).any():   # R-4 (integration): not through the plot it serves (invariant 10)
                continue
            if late["on"] and any(strictly_in_arr(lq, X, Y).any() for lq in late["lots"]):   # L-C16: nor a lot row
                continue
            return [5, 6, p.F, max(2, st - 2), None, [mids[j], q]]
        return None

    def tunnel_for(cs):
        """5.4: the first valid pair (edge midpoint, C or a sample of an earlier tunnel), or None."""
        mids = midpoints(cs)
        tg = [C]
        for tn in tunnels:
            tg += samples(tn[5])[0]
        T = np.array(tg, dtype=np.int64)
        rows = []
        for j, m in enumerate(mids):
            d2 = (T[:, 0] - m[0]) ** 2 + (T[:, 1] - m[1]) ** 2
            rows += [(int(d2[i_]), j, i_) for i_ in range(len(T))]
        rows.sort()
        belows = [pq for pq in plots if pq[5].get("below")]
        for d2, j, i_ in rows:
            q = tg[i_]
            X, Y = seg_arr(mids[j], q)
            if not (inside_arr(V, C, X, Y) | within_poly_arr(X, Y, V, 3)).all():
                continue
            if g.open_water(O[0] + X, O[1] + Y).any():
                continue
            if any(strictly_in_arr(pq[3], X, Y).any() for pq in belows):
                continue
            return [11, 1, p.F, tun_w, None, [mids[j], q]]
        return None

    def place(use, ref, race, cs, ex):
        m = np.zeros(RX.shape, dtype=bool)
        r_ = sub_mask(cs)
        if r_ is not None:
            m[r_[0]] = r_[1]
        pq = [use, ref, race, cs, m, ex]
        plots.append(pq)
        return pq

    def accept(use, ref, race, cs, bel, lane, tn, **extra):
        ex = {"below": bel, "lane": lane, "tunnel": tn}
        ex.update(extra)
        pq = place(use, ref, race, cs, ex)
        if lane is not None:
            lane[4] = pq
            acc.append(lane)
            mark(samples(lane[5])[0], lane[3])
        if tn is not None:
            tn[4] = pq
            tunnels.append(tn)
        pl.plot_log.append((use, ref, "below" if bel else "surface", "lane" if lane else ("tunnel" if tn else "direct")))
        return pq

    def square_fits(cs):   # 11.1 (also the seat at the square's slot)
        if not all(built1(c) for c in cs):
            return None
        m = in_plot(cs, RX, RY)
        if (m & ~(r_built & r_dry & ~r_res & ~plot_mask())).any():
            return None
        if frontage and not dry1(cs):   # R-3 (L-B6)
            return None
        return m

    def surface_fit(cs, free):
        """5.2: corners built, raster free, street-clear (street-clear only under frontage 1, B-5)."""
        return all(built1(c) for c in cs) and raster_free(cs, free) and \
            (not frontage or (street_clear(cs, laid_now()) and dry1(cs)))

    def beta(S):
        v = sub(S, C)
        return bearing(v) if v != (0, 0) else 0

    def hS(S):
        return g.h1(O[0] + S[0], O[1] + S[1])

    def gdist(k):   # entry gates only (r3, 11.2)
        return min(cyc(k, kg) for kg in entry_rays) if entry_rays else 8

    cur_lm = {}   # P6-08c 10.7.2: the landmark's gate (26) or mine bearing (28)
    near_n = ABS(t, "seat_near_permille") if V056 else 0

    def band(S, sqf):
        """P6-08c 10.7.3: 0 a square-front slot, 1 within n per mille of R_s, 2 otherwise (all 0 with n = 0)."""
        if near_n == 0 or sqf:
            return 0
        return 1 if norm2(sub(S, C)) * 10 ** 6 <= (near_n * p.R) ** 2 else 2

    def front_key(use, S, idx, sqf):
        """5.2.2 and 6.2 keys of a frontage slot."""
        d2 = norm2(sub(S, C))
        sk = 0 if sqf else 1
        if use in (11, 27, 30, 31) and V056:
            return (band(S, sqf), -hS(S), d2, idx)
        if use == 11:
            return (-hS(S), d2, idx)
        if use == 24:
            return (d2, idx)
        if use == 25:
            return (-d2, idx)
        if use == 26:
            return (cyc(beta(S), cur_lm["kg"]), norm2(sub(S, cur_lm["G"])), idx)
        if use == 28:
            return (cyc(beta(S), cur_lm["km"]), -d2, idx)
        if use == 29:
            return (gdist(beta(S)), d2, idx)
        if use in (12, 10):
            return (d2, idx)
        if use == 13:
            return (gdist(beta(S)), d2, idx)
        if use in (14, 19, 21, 23):
            return (gdist(beta(S)), -d2, idx)
        if use in (15, 22):
            return (-d2, idx)
        if use in (17, 20, 32):   # r4 10.14: a guild hall takes the market's keys
            return (sk, d2, idx)
        if use == 18:
            return (sk, -hS(S), idx)
        raise Fatal("no key for use %d" % use)

    def ray_key(use, sl):
        """P6-08 11.2 keys of a ray slot (uses 11 to 15); 6.2 with rho for |S - C|^2 and k for beta (17 to 23); the slot's
        list index last (B-8)."""
        k, rho, S, i = sl
        if use in (11, 30, 31) and V056:
            return (band(S, False), -hS(S), rho, k, i)
        if use == 11:
            return (-hS(S), rho, k, i)
        if use == 27:
            return (band(S, False), -hS(S), rho, k, k, i)
        if use == 24:
            return (rho, k, k, i)
        if use == 25:
            return (-rho, k, k, i)
        if use == 26:
            return (cyc(k, cur_lm["kg"]), norm2(sub(S, cur_lm["G"])), k, k, i)
        if use == 28:
            return (cyc(k, cur_lm["km"]), -rho, k, k, i)
        if use == 29:
            return (gdist(k), rho, k, k, i)
        if use == 12:
            return (norm2(sub(S, C)), k, rho, i)
        if use == 13:
            return (gdist(k), norm2(sub(S, C)), k, rho, i)
        if use == 14:
            return (gdist(k), -rho, k, i)
        if use == 15:
            return (-rho, k, i)
        if use in (17, 20, 32):
            return (1, rho, k, k, i)
        if use == 18:
            return (1, -hS(S), k, i)
        if use in (19, 21, 23):
            return (gdist(k), -rho, k, k, i)
        if use == 22:
            return (-rho, k, k, i)
        raise Fatal("no key for use %d" % use)

    def frontage_slots(a, uses, square_front=True):
        """5.2.1: (centre, axis, source) in candidate order; source None for a square front."""
        out = []
        sqr = sqh[0]
        if square_front and sqr is not None:
            sq_p, Cq = sqr[5]["side"], sqr[5]["C"]
            lim = max(0, (sq_p - a) // 2)
            taus, m_ = [0], 1
            while m_ * fstep <= lim:
                taus += [m_ * fstep, -m_ * fstep]
                m_ += 1
            aq = sqr[5]["axis"]   # R-1 (integration): the placed square's own axis (spec 5.2.1 names k0)
            for j in range(4):
                s_ = aq + 4 * j
                for tau in taus:
                    out.append((add(add(Cq, off(sq_p // 2 + 1 + a // 2, s_)), off(tau, s_ + 4)), aq % 16, None))
        for pc in laid_now():
            if pc[1] not in uses:
                continue
            Sx = samples(pc[5])[0]
            m = len(Sx) - 1
            if m < 4:
                continue
            e = (pc[3] + 1) // 2 + 1 + a // 2
            for tt in range(0, m + 1, fstep):
                v = sub(Sx[min(tt + 2, m)], Sx[max(tt - 2, 0)])
                if v == (0, 0):
                    continue
                d = bearing(v)
                for sg in (4, -4):
                    out.append((add(Sx[tt], off(e, d + sg)), d, pc))
        return out

    def frontage_pick(use, a, uses, free, square_front=True):
        best = None
        for idx, (S, ax, src) in enumerate(frontage_slots(a, uses, square_front)):
            cs = plot_corners(S, a // 2, ax)
            if not surface_fit(cs, free):
                continue
            if src is None:
                if not fronts_square(cs, sqh[0][3], fm):
                    continue
            elif not fronts_line(cs, samp(src), src[3], fm):
                continue
            kk = front_key(use, S, idx, src is None)
            if best is None or kk < best[0]:
                best = (kk, cs, S, ax)
        return best

    def ray_pick(use, slots, sizes, lane_uses):
        """5.2 stage 2 under frontage 1: fitting slots in key order, the first that fronts, gets a lane or a tunnel."""
        for a in sizes:
            free = free_now()
            fit = []
            for sl in slots:
                cs = plot_corners(sl[2], a // 2, sl[0])
                if all(built1(c) for c in cs):
                    bel = False
                elif below_ok and all(inside1(V, C, c) for c in cs):
                    bel = True
                else:
                    continue
                if not raster_free(cs, free) or not street_clear(cs, laid_now()) or not dry1(cs):
                    continue
                if bel and not gal_clear(cs):
                    continue
                fit.append((ray_key(use, sl), cs, bel))
            fit.sort(key=lambda f: f[0])
            for _kk, cs, bel in fit:
                if not bel:
                    if fronts_direct(cs, use, laid_now()):
                        return cs, bel, None, None
                    lane = access_lane(cs, lane_uses, None)
                    if lane is not None:
                        return cs, bel, lane, None
                else:
                    tn = tunnel_for(cs)
                    if tn is not None:
                        return cs, bel, None, tn
        return None

    def search054(use, slots, sizes):
        """P6-08 11.2 stages 1 and 2 (frontage 0): the preferred fitting slot at the first size that has one."""
        for a in sizes:
            free = free_now()
            fit = []
            for sl in slots:
                cs = plot_corners(sl[2], a // 2, sl[0])
                if above == 1000:
                    if not all(built1(c) for c in cs):
                        continue
                elif not all(inside1(V, C, c) for c in cs):
                    continue
                if not raster_free(cs, free):
                    continue
                fit.append((ray_key(use, sl), cs))
            if fit:
                return min(fit, key=lambda f: f[0])[1]
        return None

    def sizes_of(a0):
        return [a for a in (a0, (3 * a0 // 4) // 2 * 2, (a0 // 2) // 2 * 2) if a >= 6]

    def slot_list(rhos):
        out = []
        for rho in rhos:
            for k in range(16):
                out.append((k, rho, add(C, off(r_k[k] * rho // 1000, k)), len(out)))
        return out
    slots1 = slot_list((t["slot_1"], t["slot_2"], t["slot_3"]))
    slots2 = slot_list(range(100, 901, 50))

    def find_plot(use, a0, lane_uses):
        """5.2 stages 1 and 2 (6.2 likewise): (cs, below, lane, tunnel) or None."""
        sizes = sizes_of(a0)
        if not frontage:
            cs, stg = search054(use, slots1, sizes), 1
            if cs is None and t["landmark_search"] == 1:
                cs, stg = search054(use, slots2, sizes), 2
            if cs is None:
                return None
            bel = not all(built1(c) for c in cs)
            tn = tunnel_for(cs) if bel and tun_w > 0 else None   # B-21: 5.4 at each placement, not binding
            return cs, bel, None, tn, stg
        fuses = (1,) if use in M_USES else (1, 2)
        for a in sizes:
            got = frontage_pick(use, a, fuses, free_now())
            if got is not None:
                return got[1], False, None, None, 1
        got = ray_pick(use, slots1, sizes, lane_uses)
        if got is not None:
            return got + (2,)
        if t["landmark_search"] == 1:
            got = ray_pick(use, slots2, sizes, lane_uses)
            if got is not None:
                return got + (2,)
        return None

    def place_square(cs, S, a, ax, step_no, lane=None, tn=None):
        pq = accept(10, 0, p.F, cs, tn is not None, lane, tn, C=S, side=a, axis=ax % 16, floor=step_no)
        sqh[0] = pq
        return pq

    sq_below = V056 and frontage and below_ok   # P6-08c 10.2 (c): squares below in steps (iii) and (iv)

    def below_fit(cs, free):
        return not all(built1(c) for c in cs) and all(inside1(V, C, c) for c in cs) and raster_free(cs, free) and \
            street_clear(cs, laid_now()) and dry1(cs) and gal_clear(cs)

    def floor_square(after_cut):
        """6.1: the square floor; after_cut skips step (i)."""
        fl = ABS(t, "square_floor_" + kn)
        if fl < 6:
            return
        a0 = max(sq, fl)
        sizes = [a0]
        for x in ((3 * a0 // 4) // 2 * 2, (a0 // 2) // 2 * 2):
            if x >= fl // 2 and x >= 6 and x not in sizes:
                sizes.append(x)
        if 6 not in sizes:
            sizes.append(6)
        if not after_cut:   # (i)
            for a in sizes:
                cs = plot_corners(C, a // 2, k0)
                if square_fits(cs) is not None:
                    place_square(cs, C, a, k0, 1)
                    pl.floor_step = 1
                    return
        for a in sizes:   # (ii)
            got = frontage_pick(10, a, (1,), free_now(), square_front=False)
            if got is not None:
                place_square(got[1], got[2], a, got[3], 2)
                pl.floor_step = 2
                return
        for a in sizes:   # (iii)
            free = free_now()
            fit = []
            for k_, rho, S, i_ in slots2:
                cs = plot_corners(S, a // 2, k_)
                if surface_fit(cs, free):
                    fit.append(((norm2(sub(S, C)), k_, rho, i_), cs, S, k_, False))
                elif sq_below and below_fit(cs, free):
                    fit.append(((norm2(sub(S, C)), k_, rho, i_), cs, S, k_, True))
            fit.sort(key=lambda f: f[0])
            for _kk, cs, S, k_, bel in fit:
                if bel:
                    tn = tunnel_for(cs)
                    if tn is not None:
                        place_square(cs, S, a, k_, 3, None, tn)
                        pl.floor_step = 3
                        return
                    continue
                lane = access_lane(cs, (1,), None, with_square=False)
                if lane is not None:
                    place_square(cs, S, a, k_, 3, lane)
                    pl.floor_step = 3
                    return
        free = free_now()   # (iv): side 6, every raster point in (j, i) order
        order = sorted(((int((RX[j_, i_] - C[0]) ** 2 + (RY[j_, i_] - C[1]) ** 2), j_ * RX.shape[1] + i_, j_, i_)
                        for j_, i_ in zip(*np.nonzero(free))), key=lambda x: (x[0], x[1]))
        for _d2, _o, j_, i_ in order:
            S = (int(RX[j_, i_]), int(RY[j_, i_]))
            cs = plot_corners(S, 3, k0)
            if not surface_fit(cs, free):
                if sq_below and below_fit(cs, free):
                    tn = tunnel_for(cs)
                    if tn is not None:
                        place_square(cs, S, 6, k0, 4, None, tn)
                        pl.floor_step = 4
                        return
                continue
            lane = access_lane(cs, (1,), None, with_square=False)
            if lane is not None:
                place_square(cs, S, 6, k0, 4, lane)
                pl.floor_step = 4
                return
        pl.floor_missed += 1

    def cut_main(seat_cs):
        """5.5: every main street is cut at the seat."""
        out = []
        for pc in streets_a:
            if pc[1] != 1:
                out.append(pc)
                continue
            Sx, idx = samples(pc[5])
            ins = in_plot(seat_cs, np.array([q[0] for q in Sx], dtype=np.int64), np.array([q[1] for q in Sx], dtype=np.int64))
            hits = np.nonzero(ins)[0]
            if len(hits) == 0:
                out.append(pc)
                continue
            i0 = int(hits[0])
            pl.cut_streets += 1
            new = [pc[5][v] for v in range(len(pc[5])) if idx[v] < i0 - 1]
            if i0 >= 1:
                new.append(Sx[i0 - 1])
            ded = []
            for q in new:
                if not ded or q != ded[-1]:
                    ded.append(q)
            if len(set(ded)) >= 2:
                out.append([5, 1, pc[2], pc[3], pc[4], ded])
        streets_a[:] = out

    # P6-08c 10.5 wall towers (after the main and ring streets are laid and marked)
    n_tw = KABS(kW, "tower_every")
    pl.tower_log = []
    if n_tw > 0 and walls:
        tm = KABS(kW, "tower_m")
        wall_samp = [(wl, samples(wl[5])[0]) for wl in walls]
        gate_parts = [(gt, parts[gt["seq"] - 1]) for gt in gate_list]
        cand = []
        for gt in gate_list:
            G = Wr[gt["ray"]]
            if any(4 * norm2(sub(G, q)) <= 9 for _wl, S in wall_samp for q in S):
                for sg in (1, -1):
                    o = off(gt["half"] + tm // 2, gt["ray"] + 4)
                    cand.append((2, gt["seq"], add(G, o) if sg > 0 else sub(G, o), gt["ray"], gt["seq"]))
        gate_rays_t = {gt["ray"] for gt in gate_list}
        for k in range(16):
            if (k - k0) % n_tw or k in gate_rays_t or b[k] <= 0:
                continue
            wseq = next((parts.index(wl) + 1 for wl, S in wall_samp if Wr[k] in S), None)
            if wseq is not None:
                cand.append((1, wseq, Wr[k], k, None))
        for use_t, ref_t, S, ax, own_gate in cand:
            cs = plot_corners(S, tm // 2, ax)
            # r4 L-C1: corners need not lie inside the footprint; every metre point inside the map and dry
            if not inmap1(cs) or not dry1(cs) or not street_clear(cs, streets_a):
                pl.tower_log.append((use_t, ax, "map" if not inmap1(cs) else ("wet" if not dry1(cs) else "street")))
                continue
            r_ = sub_mask(cs)
            if r_ is not None and (r_[1] & (r_res[r_[0]] | plot_mask()[r_[0]])).any():
                pl.tower_log.append((use_t, ax, "owned"))
                continue
            if any(gt_["seq"] != own_gate and within(S, gpart[5][0], gpart[5][1], 2 * tm) for gt_, gpart in gate_parts):
                pl.tower_log.append((use_t, ax, "gate"))
                continue
            pl.tower_log.append((use_t, ax, "stored"))
            m = np.zeros(RX.shape, dtype=bool)
            if r_ is not None:
                m[r_[0]] = r_[1]
            towers.append([use_t, ref_t, p.W, cs, m])
    pl.towers = towers
    # 11.1 square
    if sq >= 6:
        for a in (sq, (3 * sq // 4) // 2 * 2, (sq // 2) // 2 * 2):
            if a < 6:
                continue
            cs = plot_corners(C, a // 2, k0)
            if square_fits(cs) is not None:
                place_square(cs, C, a, k0, 0)
                break
    # P6-08b 6.1 square floor
    if sqh[0] is None:
        floor_square(False)
    # 11.2 landmarks (P6-08b 5.2)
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
    if V056:   # P6-08c 10.7.2: the extended landmark list
        use_of.update({"shrine": 24, "sanctum": 25, "harbour": 26, "oldseat": 27, "mine": 28, "chapter": 29})
        side_of.update({"shrine": ABS(t, "shrine_m"), "sanctum": ABS(t, "sanctum_m"), "harbour": ABS(t, "harbour_m"),
                        "oldseat": (t["seat_" + kn] * 3 // 4) // 2 * 2, "mine": ABS(t, "mine_m"),
                        "chapter": ABS(t, "chapter_m")})
        for kind, name in ((5, "shrine"), (7, "sanctum")):
            for s_ in ctx.sites_of.get(p.id, []):
                if s_[1] == kind and in_force_site(s_, p.Y):
                    lms.append((name, s_[0], None))
        hb = sorted((sid, gt["ray"]) for gt in gate_list if not gt["field"] for sid, _Q in gt["harbours"])
        for sid, kg in hb:
            lms.append(("harbour", sid, {"kg": kg, "G": Wr[kg]}))
        sid_seat = seat[0][0] if seat else None
        olds = [c for c in ctx.w.civs if c[2] == p.id and c[0] != sid_seat and
                ((c[3] is not None and c[3] <= p.Y) or (p.standing and c[0] != p.owner))]
        if olds:
            lms.append(("oldseat", olds[0][0], {"race": olds[0][1]}))
        for s_ in ctx.sites_of.get(p.id, []):
            if s_[1] == 3 and in_force_site(s_, p.Y):
                v_ = sub((16 * s_[2] + 8, 16 * s_[3] + 8), OC)
                lms.append(("mine", s_[0], {"km": bearing(v_) if v_ != (0, 0) else 0}))
        site_by = {s_[0]: s_ for s_ in ctx.w.sites}
        fac = {f_[0]: f_ for f_ in getattr(ctx.w, "factions", [])}
        chs = []
        for a_, b_, since, until in getattr(ctx.w, "chapters", []):
            if b_ != p.id or not (since <= p.Y and (until is None or p.Y < until)):
                continue
            f_ = fac.get(a_)
            if f_ is None or f_[1] not in (2, 3):
                continue
            ss = site_by.get(f_[2])
            if ss is not None and ss[4] == p.id:
                continue
            if a_ not in chs:
                chs.append(a_)
        for a_ in sorted(chs)[:ABS(t, "chapter_max")]:
            lms.append(("chapter", a_, None))
    for name, ref, cc in lms:
        race = p.F if name == "burial" else p.W
        if name == "oldseat":
            race = cc["race"]
        cur_lm.clear()
        if isinstance(cc, dict):
            cur_lm.update(cc)
        use = use_of[name]
        if name == "burial":
            cs = plot_corners(cc, 8, 0)   # R-16
            bur_pieces = laid_now() + [b6 for bl in br_a for b6 in bl]   # R-6: the bridges laid so far count
            def on_tower(c2):   # integration reading R-3 (impl note 5): a stored tower is a plot (C-1); never under it
                smk = sub_mask(c2)
                return smk is not None and any((smk[1] & tw[4][smk[0]]).any() for tw in towers)
            if frontage and not (street_clear(cs, bur_pieces) and dry1(cs) and not on_tower(cs)):   # L-B1, R-3
                bs = 16   # R-2 (integration): shifts r = 2, 4, ..., 16 m: the burial ground stands at or beside its tomb cell
                found = None
                pm = plot_mask()
                for r_ in range(2, bs + 1, 2):
                    for k_ in range(16):
                        c2 = plot_corners(add(cc, off(r_, k_)), 8, 0)
                        smk = sub_mask(c2)
                        if all(built1(c) for c in c2) and street_clear(c2, bur_pieces) and dry1(c2) and \
                                (smk is None or not (smk[1] & pm[smk[0]]).any()):
                            found = c2
                            break
                    if found:
                        break
                if found is None:
                    pl.unplaced += 1
                    pl.plot_log.append((16, ref, "surface", "unplaced"))
                    continue
                cs = found
            pq = place(16, ref, race, cs, {"below": False, "lane": None, "tunnel": None})
            lane = access_lane(cs, (1, 2), pq)   # 5.3: reported, not bound
            if lane is not None:
                lane[4] = pq
                pq[5]["lane"] = lane
                acc.append(lane)
                mark(samples(lane[5])[0], lane[3])
            pl.plot_log.append((16, ref, "surface", "lane" if lane else "none"))
            continue
        lane_uses = (1,) if use in M_USES else (1, 2)
        got = find_plot(use, side_of[name], lane_uses)
        done = got is not None
        stage = 1
        if done:
            accept(use, ref, race, got[0], got[1], got[2], got[3])
            stage = got[4]
        elif name == "seat" and (sqh[0] is not None or t["landmark_search"] == 1):   # stage 3
            sizes = sizes_of(side_of[name])
            removed, at = None, None
            sqr = sqh[0]
            if sqr is not None and (not frontage or (sqr[5]["C"] == C and sqr[5]["axis"] == k0 % 16)):
                removed, at = sqr, plots.index(sqr)   # B-6: under frontage 1 only a square at the square's slot
                plots.remove(sqr)
                sqh[0] = None
                if sqr[5].get("lane") is not None:   # its lane goes with it (a lane serves a placed plot)
                    acc.remove(sqr[5]["lane"])
                if sqr[5].get("tunnel") is not None:   # P6-08c audit A4: and its tunnel
                    t_at = tunnels.index(sqr[5]["tunnel"])
                    tunnels.remove(sqr[5]["tunnel"])
            for a in sizes:
                cs = plot_corners(C, a // 2, k0)
                if square_fits(cs) is not None:
                    accept(11, ref, race, cs, False, None, None)
                    done, stage = True, 3
                    break
            if frontage:
                if done:
                    cut_main(cs)   # 5.5
                    if removed is not None:
                        floor_square(True)
                elif removed is not None:   # 5.5: restored at C with its old size and re-marked
                    plots.insert(at, removed)
                    sqh[0] = removed
                    if removed[5].get("lane") is not None:
                        acc.append(removed[5]["lane"])
                    if removed[5].get("tunnel") is not None:
                        tunnels.insert(t_at, removed[5]["tunnel"])
        if name == "seat" and done:
            pl.seat_stage = stage
        if not done:
            pl.unplaced += 1
    def gov_search(use, a0):
        """r4 10.7.6: 5.2 stages 1 and 2 as a use in M with the seat's keys and bands, then (frontage 1, reading C-26)
        the last resort at side 6 over every raster point; no stage 3."""
        got = find_plot(use, a0, (1,))
        if got is not None or not frontage:
            return got
        free = free_now()
        order = sorted((band((int(RX[j_, i_]), int(RY[j_, i_])), False),
                        int((RX[j_, i_] - C[0]) ** 2 + (RY[j_, i_] - C[1]) ** 2), j_ * RX.shape[1] + i_, j_, i_)
                       for j_, i_ in zip(*np.nonzero(free)))
        for _b, _d2, _o, j_, i_ in order:
            S = (int(RX[j_, i_]), int(RY[j_, i_]))
            cs = plot_corners(S, 3, k0)
            if surface_fit(cs, free):
                lane = access_lane(cs, (1,), None)
                if lane is not None:
                    return cs, False, lane, None, 4
            elif below_ok and below_fit(cs, free):
                tn = tunnel_for(cs)
                if tn is not None:
                    return cs, True, None, tn, 4
        return None
    pl.great_missed = pl.gov_missed = 0
    pl.gov_stage = 0
    pl.gov_pending = 0
    gov_have = any(pq[0] in (11, 27) for pq in plots)   # r4 10.7.4: the governing building is a seat or an old seat
    g_code = KABS(kF, "great")
    if V056 and ABS(t, "great_" + kn) == 1 and g_code > 0 and not gov_have:   # P6-08c 10.7.4 (r4)
        got = gov_search(30, KABS(kF, "great_m"))
        if got is None and frontage:   # L-C16: the miss waits for 10.0 step 13
            pl.gov_pending = 30
        elif got is None:
            pl.great_missed = 1
            pl.plot_log.append((30, g_code, "-", "unplaced"))
        else:
            accept(30, g_code, p.F, got[0], got[1], got[2], got[3])
            pl.gov_stage = got[4]
    elif V056 and ABS(t, "gov_" + kn) == 1 and ABS(t, "great_" + kn) == 0 and g_code > 0 and not gov_have:   # r4 10.7.5
        got = gov_search(31, KABS(kF, "gov_m"))
        if got is None and frontage:   # L-C16
            pl.gov_pending = 31
        elif got is None:
            pl.gov_missed = 1
            pl.plot_log.append((31, g_code, "-", "unplaced"))
        else:
            accept(31, g_code, p.F, got[0], got[1], got[2], got[3])
            pl.gov_stage = got[4]
    # P6-08b 6.2 civic plots
    civ_list = [KABS(kF, "civic_%d" % i) for i in range(1, 7)]
    civ_list = [u for u in civ_list if u != 0]
    for u in civ_list[:min(ABS(t, "civic_" + kn), len(civ_list))]:
        got = find_plot(u, ABS(t, CIVIC_WORDS[u] + "_m"), (1, 2))
        if got is None:
            pl.civic_unplaced += 1
            pl.plot_log.append((u, 0, "-", "unplaced"))
        else:
            accept(u, 0, p.F, got[0], got[1], got[2], got[3])
    pl.guild_hall_unplaced, pl.n_g = 0, 0
    if V056:   # r4 10.14: local guild halls, searched as civic plots with the market's keys
        pl.n_g = n_guild_halls(KABS(kF, "guild_halls"), ABS(t, "guild_halls_" + kn), ABS(t, "guild_halls_max_" + kn),
                               p.pop, ABS(t, "guild_hall_pop"))
        for i_g in range(1, pl.n_g + 1):
            got = find_plot(32, ABS(t, "guild_hall_m"), (1, 2))
            if got is None:
                pl.guild_hall_unplaced += 1
                pl.plot_log.append((32, i_g, "-", "unplaced"))
            else:
                accept(32, i_g, p.F, got[0], got[1], got[2], got[3])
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
                for pq in plots + towers:   # P6-08c 10.5: the grid avoids towers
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
    for s5 in streets_g:   # 10 (1): grid samples marked once laid (L-P15)
        mark(samples(s5[5])[0], s5[3])
    if V056:   # integration: 10 (1) marks the bridge samples of 9.3 too, the grid's included (as the generator does)
        for s5 in streets_g:
            for b6 in bridges_of(s5):
                mark(samples(b6[5])[0], b6[3])
    # 9.4 lanes (computed after 11.2; they see the plots and the grid)
    lanes = []
    lane_k = []   # P6-08c 10.3: the ray of each kept lane's P_0
    nl = kF["lanes"]
    if nl > 0:
        wl = max(2, st - 2)
        warren = kF["ring"] == 0
        pp = np.array([(int(x), int(y)) for x, y in zip(RX[plot_mask()], RY[plot_mask()])],
                      dtype=np.int64).reshape(-1, 2)
        plot_near = box.disc([tuple(q) for q in pp], wl)   # not plot-clear
        meet = np.zeros(box.U.shape, dtype=bool)
        for s5 in streets_a + streets_g:   # the laid pieces (R-24: street parts, not bridges; not access lanes)
            if s5[1] == 8:
                continue   # r5 10.16.4: the link is not a laid street for lanes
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
                    # P6-09a (lead ruling L-A36; P6-08 9.3, 9.4: a lane is dry by construction): "dry" is tested on
                    # the stored piece's own samples. The closing piece (Pi, end) is shorter than the step tested
                    # above and its samples round onto other metres; with a river sample among them the lane ends
                    # at its last point Pi and has not joined (a warren keeps it blind, any other kit drops it).
                    if any(riv_s(samples([Pi, end])[0])):
                        end, joined = None, False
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
                lane_k.append(k)
                meet |= box.disc(samples(lane)[0], wl, 3)
                mark(samples(lane)[0], wl)   # 10 (1): a kept lane is marked
                pl.lane_log.append((i, "kept" if joined else "kept_blind", lane))
            else:
                pl.lane_log.append((i, "short" if not longe else "blind", lane))
    pl.lanes = lanes
    # P6-08c 10.3 warren arcs
    arcs = []
    aw = max(2, st - 2)
    alphas = [a for a in (KABS(kF, "arc"), KABS(kF, "arc_2")) if a > 0] if KABS(kF, "arc") > 0 else []
    if alphas:
        spokes = sorted({gt["ray"] for gt in gate_list} | set(lane_k))
        for alpha in alphas:
            if len(spokes) < 2:
                break
            pmask = plot_mask()
            pp_ = np.array([(int(x), int(y)) for x, y in zip(RX[pmask], RY[pmask])], dtype=np.int64).reshape(-1, 2)
            near_p = box.disc([tuple(q) for q in pp_], aw)   # not plot-clear (9.4)
            ok_a = box.built & ~box.wet & ~near_p
            for ia, ka in enumerate(spokes):
                kb = spokes[(ia + 1) % len(spokes)]
                gap_ = (kb - ka) % 16
                if not 1 <= gap_ <= 4:
                    continue
                vert = []
                for o_ in range(gap_ + 1):
                    k_ = (ka + o_) % 16
                    q = add(C, off((b[k_] * alpha // 1000) // 2 * 2, k_))
                    if not vert or vert[-1] != q:
                        vert.append(q)
                if len(vert) < 2:
                    continue
                Sx, idx = samples(vert)
                valid = [box.at(ok_a, q) for q in Sx]
                i = 0
                while i < len(Sx):
                    if not valid[i]:
                        i += 1
                        continue
                    j = i
                    while j + 1 < len(Sx) and valid[j + 1]:
                        j += 1
                    if j - i + 1 >= 4:
                        pts = [Sx[i]] + [vert[v] for v in range(len(vert)) if i < idx[v] < j] + [Sx[j]]
                        ded = []
                        for q in pts:
                            if not ded or ded[-1] != q:
                                ded.append(q)
                        # P6-09a (lead ruling L-A36; P6-08c 10.3: arcs are dry): an arc piece with a river sample
                        # among the samples of the stored piece itself is not laid
                        if len(set(ded)) >= 2 and not any(riv_s(samples(ded)[0])):
                            arcs.append([5, 7, p.F, aw, 0, ded])
                            mark(samples(ded)[0], aw)
                    i = j + 1
    pl.arcs = arcs
    # 12 districts (before the lots: a lot row's race is the district race at its front midpoint)
    nsec = t["sectors_" + kn]
    districts = []
    sec_races, wsec = [], 16
    if nsec == 0:
        districts.append([8, kF["home_use"], p.F, 0, 0, list(V)])
    else:
        districts.append([8, 5 if p.kind == 5 else 1, p.F, 0, 0, list(Kp)])
        wsec = 16 // nsec
        sec_races = sector_races(p.shares, nsec)
        for j in range(nsec):
            aj = k0 + j * wsec
            poly = [V[(aj + q) % 16] for q in range(wsec + 1)] + [Kp[(aj + wsec - q) % 16] for q in range(wsec + 1)]
            race = sec_races[j]
            use = 3 if any((kg - aj) % 16 < wsec for kg in entry_rays) else kit_of(ctx, race)["home_use"]
            districts.append([8, use, race, 0, 0, poly])
    districts = [dd for dd in districts if any(q != dd[5][0] for q in dd[5])]

    def district_race(P):
        if nsec == 0 or P == C or inside1(Kp, C, P):
            return p.F
        return sec_races[((bearing(sub(P, C)) - k0) % 16) // wsec]
    # P6-08c 10.10.1 galleries
    galleries = []
    ng = KABS(kF, "galleries")
    if ng > 0 and below_ok and KABS(kF, "lot_w") > 0:
        wg = 16 // ng
        bel_plots = [pq for pq in plots if pq[5].get("below")]
        for jg in range(ng):
            best = None
            for o_ in range(wg):
                k = (k0 + jg * wg + o_) % 16
                A = Wr[k]
                ek = ((r_k[k] - 2) // 2) * 2
                if ek <= b[k] + KABS(kF, "lot_w"):
                    continue
                E_ = add(C, off(ek, k))
                Sx = samples([A, E_])[0]

                def bad_g(q):
                    X1, Y1 = np.array([q[0]], dtype=np.int64), np.array([q[1]], dtype=np.int64)
                    return (not inside1(V, C, q) and not near_boundary(V, q)) or \
                        bool(g.open_water(O[0] + X1, O[1] + Y1)[0]) or \
                        any(strictly_in_arr(pq[3], X1, Y1)[0] for pq in bel_plots)
                good = 0
                while good < len(Sx) and not bad_g(Sx[good]):
                    good += 1
                # integration reading R-4: the end steps back until the stored segment's own samples are all good
                end = next((Sx[i] for i in range(good - 1, -1, -1)
                            if not any(bad_g(q) for q in samples([A, Sx[i]])[0])), None)
                if end is None:
                    continue
                L = isqrt(norm2(sub(end, A)))
                if best is None or L > best[0]:
                    best = (L, A, end)
            if best is not None and best[0] >= KABS(kF, "lot_w"):
                galleries.append([11, 3, p.F, tun_w, 0, [best[1], best[2]]])
    pl.galleries = galleries
    # P6-08b 7 lots (P6-08c 10.11 sizes that vary, 10.10.2 lots below)
    lot_rows, below_rows, floor_rows = [], [], []
    lw, ld = KABS(kF, "lot_w"), KABS(kF, "lot_d")
    vary = KABS(kF, "lot_vary")
    pl.lot_runs = []
    owner = np.zeros(RX.shape, dtype=np.int64)
    nid = [1]
    runmax = ABS(t, "lot_run_max")
    line_pieces = streets_a + arcs + streets_g + lanes   # the kind-5 order of 14 (access lanes come last)
    basec = [r_inside & r_dry & ~r_res & ~line & ~plot_mask()]
    all_laid = line_pieces + acc

    def sizes_for(pkey, c_, side):
        if vary == 0:
            return lw, ld
        x = draw(ctx.K_lot, p.id, pkey, c_, side)
        m_ = 2 * vary + 1
        return max(4, lw + x % m_ - vary), max(4, ld + (x // m_) % m_ - vary)

    def lot_ok(q, line_pc, below, cur, in_run):
        """7 step 3 (surface) or 10.10.2 (below) on quadrilateral q; returns (ok, slice, mask)."""
        if below:
            if not all(inside1(V, C, c) for c in q):
                return False, None, None
        elif not all(built1(c) for c in q):
            return False, None, None
        if not street_clear(q, all_laid):
            return False, None, None
        r_ = sub_mask(q, quad3=True)
        sl_ = m = None
        if r_ is not None:
            sl_, m = r_
            own = owner[sl_]
            basep = basec[0] & ~r_built if below else basec[0]
            allow = basep[sl_] & ((own == 0) | ((own == cur) if in_run else False))
            if (m & ~allow).any():
                return False, None, None
        if not dry1(q):
            return False, None, None
        wq = line_pc[3]
        if not fronts_line(q, samples(line_pc[5])[0], wq, ABS(t, "front_m")):
            return False, None, None
        return True, sl_, m

    def lot_line(pc, pkey, chs, below, out_rows):
        for c_, (A, B) in enumerate(chs):
            for side, sg in enumerate((4, -4)):
                lw_, ld_ = sizes_for(pkey, c_, side)
                F, _d, o1, o2, lots = lot_geometry(A, B, lw_, ld_, pc[3], sg)
                run, cur = [], 0

                def flush(run):
                    for c0 in range(0, len(run), runmax):
                        ch = run[c0:c0 + runmax]
                        l0, l1 = ch[0], ch[-1]
                        pts = [add(F[l0], o1), add(F[l1 + 1], o1), add(F[l1 + 1], o2), add(F[l0], o2)]
                        mid = (rnd(pts[0][0] + pts[1][0], 2), rnd(pts[0][1] + pts[1][1], 2))
                        out_rows.append([12, len(ch), district_race(mid), 0, pc, pts])
                for l, _q in enumerate(lots):
                    rs = run[0] + len(run) // runmax * runmax if run else l
                    q = [add(F[rs], o1), add(F[l + 1], o1), add(F[l + 1], o2), add(F[rs], o2)]
                    ok, sl_, m = lot_ok(q, pc, below, cur, bool(run))
                    if ok:
                        if not run:
                            cur = nid[0]
                            nid[0] += 1
                        if sl_ is not None:
                            owner[sl_][m] = cur
                        run.append(l)
                    else:
                        if run:
                            pl.lot_runs.append(list(run))
                        flush(run)
                        run = []
                if run:
                    pl.lot_runs.append(list(run))
                flush(run)
    if lw > 0:
        for pi, pc in enumerate(line_pieces):   # seq order; access lanes come after and carry no lots
            if pc[1] not in (1, 2, 3, 5, 7):
                continue
            lot_line(pc, pi, chords(pc[5]), False, lot_rows)
        for gi, gl in enumerate(galleries):   # 10.10.2
            lot_line(gl, 4096 + gi, [(gl[5][0], gl[5][1])] if gl[5][0] != gl[5][1] else [], True, below_rows)
    # P6-08c 10.4 trunk rings
    trunk_rings = []
    tg_, tw_ = KABS(kF, "trunk_gap_m"), KABS(kF, "trunk_m")

    def ring_positions(j):
        A_ = [add(C, off(j * tg_, i)) for i in range(16)]
        if j < 3:
            return A_
        out = []
        for i in range(16):
            out.append(A_[i])
            n_ = A_[(i + 1) % 16]
            out.append((rnd(A_[i][0] + n_[0], 2), rnd(A_[i][1] + n_[1], 2)))
        return out

    def trunk_points(P):
        """the raster indices (j, i) a trunk at P tests and marks."""
        out = []
        R_ = tw_ // 2 + 2
        ci, cj = (P[0] - C[0]) // 2, (P[1] - C[1]) // 2
        for dj in range(-R_, R_ + 1):
            for di in range(-R_, R_ + 1):
                i_, j_ = ci + di, cj + dj
                if 4 * ((C[0] + 2 * i_ - P[0]) ** 2 + (C[1] + 2 * j_ - P[1]) ** 2) <= tw_ * tw_:
                    out.append((j_, i_))
        nn = (rnd(P[0] - C[0], 2), rnd(P[1] - C[1], 2))
        if (nn[1], nn[0]) not in out:
            out.append((nn[1], nn[0]))
        return [(j_ + M2, i_ + M2) for j_, i_ in out if abs(i_) <= M2 and abs(j_) <= M2]

    def trunk_free(P):
        X1, Y1 = np.array([O[0] + P[0]], dtype=np.int64), np.array([O[1] + P[1]], dtype=np.int64)
        if not built1(P) or bool(g.wet(X1, Y1)[0]) or bool(reserved_mask(ctx, p, X1, Y1)[0]):
            return None
        pm = plot_mask()
        pts = trunk_points(P)
        for jj, ii in pts:
            if line[jj, ii] or pm[jj, ii] or owner[jj, ii] != 0:
                return None
        return pts

    def trunk_rings_of(keep):
        rings = []
        j = 1
        while tg_ > 0 and j * tg_ <= max(b):
            kept = []
            for ip, P in enumerate(ring_positions(j)):
                pts = trunk_free(P)
                if pts is None:
                    continue
                if keep and draw(ctx.K_trunk, p.id, j, ip, 0) % 1000 >= ABS(t, "trunk_keep"):
                    continue
                for jj, ii in pts:
                    line[jj, ii] = True
                kept.append(P)
            if kept:
                rings.append([14, j, p.F, tw_, 0, kept])
                if not keep:
                    break
            j += 1
        return rings
    if tg_ > 0:
        trunk_rings = trunk_rings_of(True)
    # P6-08c 10.12 dwelling floor, with lead ruling L-C16 (10.0 step 13)
    pl.dwelling_missed = 0
    floor_ring = []
    dwell = sum(lr[1] for lr in lot_rows + below_rows) + sum(len(tr[5]) for tr in trunk_rings)
    dw_due = V056 and ABS(t, "dwelling_floor") == 1 and 2 <= p.kind <= 5 and (lw > 0 or tg_ > 0)

    def floor_once():
        nonlocal floor_ring
        found = None
        basec[0] = r_inside & r_dry & ~r_res & ~line & ~plot_mask()
        if lw > 0:
            sizes_f = [(lw, ld), (max(4, (lw // 2) // 2 * 2), max(4, ld // 2))]
            lines_f = [(pc, False) for pc in line_pieces if pc[1] in (1, 2, 3, 5, 7)] + [(gl, True) for gl in galleries]
            for lw_, ld_ in sizes_f:
                for pc, below in lines_f:
                    Sx = samples(pc[5])[0]
                    m_ = len(Sx) - 1
                    if m_ < 4:
                        continue
                    e = (pc[3] + 1) // 2 + 1
                    for tt in range(0, m_ + 1, 2):
                        v_ = sub(Sx[min(tt + 2, m_)], Sx[max(tt - 2, 0)])
                        if v_ == (0, 0):
                            continue
                        d = bearing(v_)
                        for sg in (4, -4):
                            Fa = add(Sx[tt], off(-(lw_ // 2), d))
                            Fb = add(Fa, off(lw_, d))
                            q = [add(Fa, off(e, d + sg)), add(Fb, off(e, d + sg)), add(Fb, off(e + ld_, d + sg)),
                                 add(Fa, off(e + ld_, d + sg))]
                            ok, sl_, mk = lot_ok(q, pc, below, 0, False)
                            if ok:
                                found = (q, pc, sl_, mk)
                                break
                        if found:
                            break
                    if found:
                        break
                if found:
                    break
            if found:
                q, pc, sl_, mk = found
                if sl_ is not None:
                    owner[sl_][mk] = nid[0]
                    nid[0] += 1
                mid = (rnd(q[0][0] + q[1][0], 2), rnd(q[0][1] + q[1][1], 2))
                floor_rows.append([12, 1, district_race(mid), 0, pc, q])
        elif tg_ > 0:
            floor_ring = trunk_rings_of(False)
            found = floor_ring or None
        return bool(found)

    def removable(v):
        """L-C16 (fix round R-7): not while a plot that stays fronts its access lane or a tunnel that stays ends on its
        tunnel."""
        mine = set()
        for tn in tunnels:
            if tn[4] is v:
                mine |= set(samples(tn[5])[0])
        for tn in tunnels:
            if tn[4] is not v and tn[5][-1] != C and tn[5][-1] in mine:
                return False
        for ln in acc:
            if ln[4] is v:
                S = samples(ln[5])[0]
                if any(pq is not v and not pq[5].get("below") and fronts_line(pq[3], S, ln[3], fm) for pq in plots):
                    return False
        return True

    def drop_plot(gone, why):
        """A removed plot's lane and tunnel leave with it; their marks stay in `line` (17 (A4)); R-8: the pieces a lot
        must keep clear of are those that stay."""
        nonlocal all_laid
        del plots[next(i for i, pq in enumerate(plots) if pq is gone)]
        acc[:] = [ln for ln in acc if ln[4] is not gone]
        tunnels[:] = [ln for ln in tunnels if ln[4] is not gone]
        all_laid = line_pieces + acc
        pl.plot_log.append((gone[0], gone[1], "-", why))

    def room_victim(full_):
        """L-C16: 1. local guild halls, last placed first; for a town, city or hold 2. civic plots, last placed first,
        down to one; 3. landmarks other than seat, old seat and temple, last placed first."""
        for pq in reversed(list(plots)):
            if pq[0] == 32 and removable(pq):
                drop_plot(pq, "removed for room")
                pl.guild_hall_unplaced += 1
                return True
        if not full_:
            return False
        if sum(1 for pq in plots if 17 <= pq[0] <= 23) > 1:
            for pq in reversed(list(plots)):
                if 17 <= pq[0] <= 23 and removable(pq):
                    drop_plot(pq, "removed for room")
                    pl.civic_unplaced += 1
                    return True
        for pq in reversed(list(plots)):
            if pq[0] in (13, 14, 15, 16, 24, 25, 26, 28, 29) and removable(pq):
                drop_plot(pq, "removed for room")
                pl.unplaced += 1
                return True
        return False

    def gov_resort(use):
        """L-C16's last resort: side 6 at the free raster points, keys (|p - C_q|^2, raster order), C_q the placed
        square's centre (10.15) or C; the first that fits and fronts as a plot not in M, gets a lane to a main or ring
        street or the square, or below a tunnel."""
        free = free_now()
        sq_ = sqh[0]
        Cq = C if sq_ is None else (rnd(sq_[3][0][0] + sq_[3][2][0], 2), rnd(sq_[3][0][1] + sq_[3][2][1], 2))
        order = sorted((int((RX[j_, i_] - Cq[0]) ** 2 + (RY[j_, i_] - Cq[1]) ** 2), j_ * RX.shape[1] + i_, j_, i_)
                       for j_, i_ in zip(*np.nonzero(free)))
        for _d2, _o, j_, i_ in order:
            S = (int(RX[j_, i_]), int(RY[j_, i_]))
            cs = plot_corners(S, 3, k0)
            if surface_fit(cs, free):
                if fronts_direct(cs, 17, laid_now()):
                    return cs, False, None, None, 6
                lane = access_lane(cs, (1, 2), None)
                if lane is not None:
                    return cs, False, lane, None, 6
            elif below_ok and below_fit(cs, free):
                tn = tunnel_for(cs)
                if tn is not None:
                    return cs, True, None, tn, 6
        return None

    dw_short = dw_due and dwell == 0 and not floor_once()
    full = frontage and 3 <= p.kind <= 5
    if pl.gov_pending:
        use_g = pl.gov_pending
        late.update({"on": True, "pieces": line_pieces, "gal": list(galleries),
                     "lots": [lr[5] for lr in lot_rows + below_rows + floor_rows], "owner": owner})
        got = None
        while got is None and room_victim(full):
            got = gov_search(use_g, KABS(kF, "great_m" if use_g == 30 else "gov_m"))
            if got is not None:
                got = got[:4] + (5,)
        if got is None:
            got = gov_resort(use_g)
        late["on"] = False
        if got is None:
            if use_g == 30:
                pl.great_missed = 1
            else:
                pl.gov_missed = 1
            pl.plot_log.append((use_g, g_code, "-", "unplaced"))
        else:
            accept(use_g, g_code, p.F, got[0], got[1], got[2], got[3])
            pl.gov_stage = got[4]
        pl.below = [pq[0] for pq in plots if not all(built1(c) for c in pq[3])]
    if dw_short:
        while not floor_once():
            if not room_victim(full):
                pl.dwelling_missed = 1
                break
    # P6-08c 10.8 loops
    loops = []
    if KABS(kF, "tunnel_loops") == 1 and below_ok:
        bp = [pq for pq in plots if pq[5].get("below")]
        if len(bp) >= 3:
            joined = set()

            def ends_on(a_, b_):
                ta, tb = a_[5].get("tunnel"), b_[5].get("tunnel")
                return ta is not None and tb is not None and ta[5][-1] in samples(tb[5])[0]
            for P_ in bp:
                rows = []
                for Q_ in bp:
                    if Q_ is P_ or (id(P_), id(Q_)) in joined or ends_on(Q_, P_) or ends_on(P_, Q_):
                        continue
                    qs = plots.index(Q_)
                    for j_, mj in enumerate(midpoints(P_[3])):
                        for i_, mi in enumerate(midpoints(Q_[3])):
                            d2 = norm2(sub(mj, mi))
                            if 0 < d2 <= amax * amax:
                                rows.append((d2, qs, j_, i_, Q_, mj, mi))
                rows.sort(key=lambda r_: r_[:4])
                for _d2, _qs, _j, _i, Q_, mj, mi in rows:
                    X, Y = seg_arr(mj, mi)
                    if not (inside_arr(V, C, X, Y) | within_poly_arr(X, Y, V, 3)).all():
                        continue
                    if g.open_water(O[0] + X, O[1] + Y).any():
                        continue
                    if any(strictly_in_arr(pq[3], X, Y).any() for pq in bp if pq is not P_ and pq is not Q_):
                        continue
                    loops.append([11, 2, p.F, tun_w, P_, [mj, mi]])
                    joined.add((id(P_), id(Q_)))
                    joined.add((id(Q_), id(P_)))
                    break
    # P6-08c 10.1 terraces
    terraces = []
    T_ = KABS(kF, "terrace_mm")
    if T_ > 0:
        h0 = g.h1(O[0] + C[0], O[1] + C[1])
        cross_at = {}   # j -> {k: point}
        for k in range(16):
            if b[k] <= 0:
                continue
            hp = h0
            seen = set()
            for r_ in range(2, b[k] + 1, 2):
                P_ = add(C, off(r_, k))
                hr = g.h1(O[0] + P_[0], O[1] + P_[1])
                lo, hi = min(hp, hr), max(hp, hr)
                for jl in range(-((h0 - lo) // T_) - 1, (hi - h0) // T_ + 2):
                    Lj = h0 + jl * T_
                    if jl == 0 or jl in seen:
                        continue
                    if (hp - Lj) * (hr - Lj) < 0 or hr == Lj:
                        seen.add(jl)
                        cross_at.setdefault(jl, {})[k] = P_
                hp = hr
        cand = []
        for jl, ks in cross_at.items():
            if len(ks) == 16:
                runs = [list(range(16))]
            else:
                runs = []
                starts = [k for k in ks if (k - 1) % 16 not in ks]
                for k in sorted(starts):
                    run = [k]
                    while (run[-1] + 1) % 16 in ks:
                        run.append((run[-1] + 1) % 16)
                    runs.append(run)
            for run in runs:
                if len(run) < 3:
                    continue
                pts = []
                for k in run:
                    if not pts or pts[-1] != ks[k]:
                        pts.append(ks[k])
                if len(run) == 16:
                    if len(pts) > 1 and pts[-1] == pts[0]:
                        pts.pop()
                    if len(set(pts)) >= 3:
                        pts.append(pts[0])
                if len(set(pts)) < 3:
                    continue
                cand.append(((abs(jl), 0 if jl < 0 else 1, run[0]), jl, pts))
        cand.sort(key=lambda c_: c_[0])
        for _k, jl, pts in cand[:ABS(t, "terrace_max")]:
            terraces.append([13, 1, p.F, 0, jl, pts])
    # bridges, from the final street pieces (5.1: after a 5.5 cut)
    streets = streets_a + arcs + streets_g + lanes + acc
    bridges = []
    for si, s5 in enumerate(streets):
        if s5[1] in (5, 6, 7):
            continue   # lanes skip 9.3; access lanes and arcs are dry
        for b6 in bridges_of(s5):
            bridges.append((si, b6))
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
    # order and seq (13; P6-08b 14)
    seq0 = len(parts)
    street_seq = {id(s5): seq0 + 1 + i for i, s5 in enumerate(streets)}
    plot_seq = {id(pq): seq0 + len(streets) + len(bridges) + 1 + i for i, pq in enumerate(plots)}
    for s5 in streets:
        if s5[1] == 6:
            s5[4] = plot_seq[id(s5[4])]
    parts += streets
    for si, b6 in bridges:
        b6[4] = street_seq[id(streets[si])]
        parts.append(b6)
    for pq in plots:
        parts.append([7, pq[0], pq[2], 0, pq[1], pq[3]])
    parts += districts + quays + landings
    for tn in tunnels + loops:
        tn[4] = plot_seq[id(tn[4])]
        parts.append(tn)
    gal_seq = {}
    for gl in galleries:
        parts.append(gl)
        gal_seq[id(gl)] = len(parts)
    for lr in lot_rows + below_rows + floor_rows:
        lr[4] = street_seq[id(lr[4])] if id(lr[4]) in street_seq else gal_seq[id(lr[4])]
        parts.append(lr)
    parts += terraces + trunk_rings + floor_ring
    for tw in towers:
        parts.append([15, tw[0], tw[2], 0, tw[1], tw[3]])
    # r4 10.15 shop rows: a mark on lot rows already stored (it moves no geometry and changes no parts order, so it is
    # applied here, on the final order of 14)
    pl.shop_missed = 0
    f_sh = ABS(t, "shops_" + kn) if V056 else 0
    shm = ABS(t, "shop_m") if V056 else 0
    if V056 and KABS(kF, "shops") == 1 and shm > 0 and f_sh >= 1:
        sq_ = sqh[0][3] if sqh[0] is not None else None
        Cq = (rnd(sq_[0][0] + sq_[2][0], 2), rnd(sq_[0][1] + sq_[2][1], 2)) if sq_ is not None else C
        rows_ = [(i, pt) for i, pt in enumerate(parts) if pt[0] == 12]
        rest = []
        n_s = 0
        for pos, (i, pt) in enumerate(rows_):
            ref_pt = parts[pt[4] - 1]
            Mf = (rnd(pt[5][0][0] + pt[5][1][0], 2), rnd(pt[5][0][1] + pt[5][1][1], 2))
            d2 = norm2(sub(Mf, Cq))
            main_or_gal = (ref_pt[0] == 5 and ref_pt[1] == 1) or (ref_pt[0] == 11 and ref_pt[1] == 3)
            s1 = ref_pt[0] == 5 and sq_ is not None and fronts_square(pt[5], sq_, fm)
            s2 = main_or_gal and d2 <= shm * shm
            if s1 or s2:
                pt[3] = 1
                n_s += 1
            else:
                rest.append((0 if main_or_gal else 1, d2, pos, pt))
        rest.sort(key=lambda x: x[:3])
        for _c, _d, _p, pt in rest:
            if n_s >= f_sh:
                break
            pt[3] = 1
            n_s += 1
        if n_s < f_sh:
            pl.shop_missed = 1
    pl.loops, pl.below_rows, pl.floor_rows, pl.terraces = loops, below_rows, floor_rows, terraces
    pl.trunk_rings, pl.floor_ring = trunk_rings, floor_ring
    pl.streets, pl.bridges, pl.districts, pl.quays, pl.landings = streets, bridges, districts, quays, landings
    pl.tunnels, pl.access, pl.lot_rows = tunnels, acc, lot_rows
    pl.Kp = Kp
    pl.by_access = sum(1 for i, pt in enumerate(parts) if pt[0] == 7 and (11 <= pt[1] <= 15 or 24 <= pt[1] <= 32)
                       and part_fronts(parts, i, C, Wr, fm) and not part_fronts(parts, i, C, Wr, fm, no_access=True)
                       and any(q[0] == 5 and q[1] == 6 and q[4] == i + 1 for q in parts))
    pl.unreached = sum(1 for i, pt in enumerate(parts) if pt[0] == 7 and (11 <= pt[1] <= 15 or 17 <= pt[1] <= 32)
                       and not part_fronts(parts, i, C, Wr, fm))
    return finish(ctx, pl)


def part_fronts(parts, i, C, Wr, fm, no_access=False):
    """P6-08b 3 on stored parts (`PlanIndex::fronts`): parts as [kind, use, race, width, ref, points], seq = index + 1."""
    pt = parts[i]
    seq = i + 1
    if pt[0] == 12:
        st = parts[pt[4] - 1] if 1 <= pt[4] <= len(parts) else None
        streets = [q for q in parts if q[0] == 5]
        return st is not None and (st[0] == 5 or (st[0] == 11 and st[1] == 3)) and fronts_line(pt[5], samples(st[5])[0], st[3], fm) and \
            _clear(pt[5], streets)
    if pt[0] != 7:
        return False
    use, cs = pt[1], pt[5]
    if use in (10, 16):
        return True
    if not all(inside1(Wr, C, c) for c in cs):   # a below plot: a tunnel chain to C
        tn = [q for q in parts if q[0] == 11 and q[1] == 1 and q[4] == seq]
        if not tn:
            return False
        cur = parts.index(tn[0])
        for _ in range(len(parts)):
            end = parts[cur][5][-1]
            if end == C:
                return True
            nxt = next((j for j in range(cur) if parts[j][0] == 11 and end in samples(parts[j][5])[0]), None)
            if nxt is None:
                return False
            cur = nxt
        return False
    streets = [q for q in parts if q[0] == 5]
    if not _clear(cs, streets):
        return False
    if no_access:   # B-12: fronting with the plot's own access lane taken away
        streets = [q for q in streets if not (q[1] == 6 and q[4] == seq)]
    mcls = use in M_USES and use not in (30, 31)   # L-C16 (fix round R-6): 30 and 31 front as plots not in M
    uses = (1,) if mcls else (1, 2, 3, 5, 6, 7)
    for q in streets:
        if q[1] in uses and fronts_line(cs, samples(q[5])[0], q[3], fm):
            return True
    sqs = [q for q in parts if q[0] == 7 and q[1] == 10]
    if sqs and fronts_square(cs, sqs[0][5], fm):
        return True
    if mcls and not no_access:
        for q in streets:
            if q[1] == 6 and q[4] == seq:
                far = q[5][-1]
                if any(far in samples(m[5])[0] for m in streets if m[1] == 1):
                    return True
                if sqs and near_boundary(sqs[0][5], far):
                    return True
    return False


def _clear(cs, streets):
    for q in streets:
        S = np.array(samples(q[5])[0], dtype=np.int64).reshape(-1, 2)
        if strictly_in_arr(cs, S[:, 0], S[:, 1]).any():
            return False
    return True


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
    if V056:   # P6-08c 11: the faerie veil of the owner kit, standing plans only
        veil = KABS(kW, "veil_m") if decay == 0 and not pl.empty else 0
        pl.row += [veil, max(veil, KABS(kW, "veil_welcome_m")) if veil > 0 else 0]
        pl.row += [0 if pl.empty else getattr(pl, "form", 0)]   # r4 10.2 (d)
        pl.row += [0 if pl.empty else getattr(pl, "sliver", 0)]   # r5 10.16.6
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
            if V055:   # P6-08b 15.1: 24 columns (P6-08c 15.2: 43)
                res.kit_rows.append((rid, key, k["size"], rays) + tuple(k[n] for n in KIT_NAMES[17:33]) +
                                    kit_columns_055(k) + (kit_columns_056(k) if V056 else ()))
            else:
                res.kit_rows.append((rid, key, k["size"], rays) + tuple(k[n] for n in KIT_NAMES[17:]))
    res.used_races = used
    res.counters = {"empty": sum(1 for pl in plans if pl.empty),
                    "landmarks_unplaced": sum(pl.unplaced for pl in plans),
                    "floor_applied": ctx.floor_applied, "rays_cut": sum(pl.cut for pl in plans)}
    if V055:
        res.counters.update({"recentred": sum(pl.recentred for pl in plans),
                             "landmarks_by_access": sum(getattr(pl, "by_access", 0) for pl in plans),
                             "landmarks_unreached": sum(getattr(pl, "unreached", 0) for pl in plans),
                             "civic_unplaced": sum(pl.civic_unplaced for pl in plans),
                             "floor_missed": sum(pl.floor_missed for pl in plans)})
    if V056:
        res.counters.update({"gate_only": sum(getattr(pl, "gate_only", 0) for pl in plans),
                             "needle_capped": sum(getattr(pl, "needle_capped", 0) for pl in plans),
                             "great_missed": sum(getattr(pl, "great_missed", 0) for pl in plans),
                             "dwelling_missed": sum(getattr(pl, "dwelling_missed", 0) for pl in plans),
                             "gov_missed": sum(getattr(pl, "gov_missed", 0) for pl in plans),
                             "guild_hall_unplaced": sum(getattr(pl, "guild_hall_unplaced", 0) for pl in plans),
                             "shop_missed": sum(getattr(pl, "shop_missed", 0) for pl in plans),
                             "needle_undone": sum(getattr(pl, "needle_undone", 0) for pl in plans)})   # L-C10
        res.needle_undone = res.counters["needle_undone"]
        for v, name in enumerate(("sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced", "sliver_failed"), 1):
            res.counters[name] = sum(1 for pl in plans if not pl.empty and getattr(pl, "sliver", 0) == v)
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
            "point_bytes = %d" % sum(len(pt[7]) for pt in parts)] + (plans_lines_v14(res, rows, parts, kinds_at)
                                                                    if V055 else []) + \
        (plans_lines_v15(res, rows, parts, kinds_at) if V056 else [])


def plans_lines_v14(res, rows, parts, kinds_at):
    """P6-08b 19: the lines appended to [plans] in report v14."""
    c = res.counters
    cnt = lambda k, u=None: sum(1 for pt in parts if pt[2] == k and (u is None or pt[3] == u))  # noqa: E731
    lots = {}
    for pt in parts:
        if pt[2] == 12:
            lots[pt[0]] = lots.get(pt[0], 0) + pt[3]
    town = sorted(lots.get(r[0], 0) for r in rows if r[14] == 0 and kinds_at[r[0]] == 3)
    return ["recentred = %d" % c["recentred"], "squares = %d" % cnt(7, 10),
            "civic = %s" % "/".join(str(cnt(7, u)) for u in range(17, 24)),
            "civic_unplaced = %d" % c["civic_unplaced"], "floor_missed = %d" % c["floor_missed"],
            "access_lanes = %d" % cnt(5, 6), "landmarks_by_access = %d" % c["landmarks_by_access"],
            "landmarks_unreached = %d" % c["landmarks_unreached"], "tunnels = %d" % cnt(11),
            "lot_rows = %d" % cnt(12), "lots = %d" % sum(lots.values()),
            "lots_p50_town = %d" % (town[(len(town) - 1) // 2] if town else 0)]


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
    if V055 and getattr(w, "E_tables", None) is not None and w.E != w.E_tables:   # PL0 (A4; B-16)
        return P + "end year differs"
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
    kmax = 10
    if V055:   # P6-08b 14, 17 PL3
        kmax = 12
        uses[5] = (1, 2, 3, 4, 5, 6)
        uses[7] = tuple(range(10, 17)) + tuple(range(17, 24))
        uses[11] = (1,)
        uses[12] = tuple(range(1, t["lot_run_max"] + 1)) if "lot_run_max" in t else (1, 2, 3, 4, 5, 6, 7, 8)
    byplan = {}
    for pt in parts:
        byplan.setdefault(pt[0], []).append(pt)
    for r in rows:
        ps = byplan.get(r[0], [])
        for i, pt in enumerate(ps):
            ok = pt[1] == i + 1 and 1 <= pt[2] <= kmax and pt[3] in uses.get(pt[2], ()) and \
                ((pt[5] > 0) if (3 <= pt[2] <= 6 or pt[2] == 11) else pt[5] == 0)
            pts = decode_points(pt[7]) if ok else None
            if pts is None:
                ok = False
            else:
                n = len(pts)
                if pt[2] in (1, 2):
                    ok = n == 16
                elif pt[2] in (7, 12):
                    ok = n == 4
                elif pt[2] == 8:
                    ok = n >= 3
                elif pt[2] in (4, 6, 9, 10, 11):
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
                elif u == 6:   # P6-08b PL5: an access lane names a plot of its plan
                    good = ref in seqs and seqs[ref][2] == 7
                else:
                    good = ref == 0
            elif k == 6:
                good = ref in seqs and seqs[ref][2] == 5
            elif k == 7:
                good = {10: ref == 0, 11: ref in civ_ids, 12: ref in site_ids and site_ids[ref][1] == 6,
                        13: ref in site_ids and site_ids[ref][1] == 8, 14: ref in site_ids and site_ids[ref][1] == 9,
                        15: ref in site_ids and site_ids[ref][1] == 4,
                        16: any(d[0] == ref and d[1] == 13 for d in w.dsites)}[u] if u <= 16 else ref == 0
            elif k == 9:
                good = ref in site_ids and site_ids[ref][1] == 10
            elif k == 10:
                good = ref in road_ids and road_ids[ref][7] == 4
            elif k == 11:
                good = ref in seqs and seqs[ref][2] == 7
            elif k == 12:
                good = ref in seqs and seqs[ref][2] == 5 and seqs[ref][3] in (1, 2, 3, 5)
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
        if good and V055:
            good = len(kr) == 24 and isinstance(kr[22], (bytes, bytearray)) and len(kr[22]) == 12
        if good:
            k.update({"ray_%d" % i: v for i, v in enumerate(struct.unpack("<16H", kr[3]))})
            k.update(kit_dict_of_row(kr))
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
        if V055 and (len(kr) != (46 if V056 else 24) or len(kr[22]) != 12):
            return None
        rays = struct.unpack("<16H", kr[3])
        k = {"size": kr[2]}
        k.update({"ray_%d" % i: rays[i] for i in range(16)})
        k.update(kit_dict_of_row(kr))
        kits[kr[1]] = k
    return t, kits


def kit_dict_of_row(kr):
    """The kit fields after the rays from a plan_kit row (20 columns at schema 30, 24 at 31)."""
    if not V055:
        return dict(zip(KIT_NAMES[17:], kr[4:]))
    d = dict(zip(KIT_NAMES[17:33], kr[4:20]))
    d["lot_w"], d["lot_d"], d["tunnel"] = kr[20], kr[21], kr[23]
    civ = struct.unpack("<6H", bytes(kr[22]))
    d.update({"civic_%d" % (i + 1): civ[i] for i in range(6)})
    if V056 and len(kr) == 46:
        d.update(dict(zip(KIT_NAMES_056, kr[24:46])))
    return d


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
            if kind in (1, 2, 8) or (kind == 6 and use != 8) or (kind == 5 and use in (1, 2, 3, 5)) or \
                    (kind == 7 and use != 16):   # r5: the link and its bridges are exempt, as quay leads
                for q in pts:
                    if not inside1(V, C, q) and not near_boundary(V, q):
                        f.append("4: p%d part %d kind %d use %d point %d,%d leaves the footprint" % (
                            pid, seq, kind, use, q[0], q[1]))
                        break
            below_sq = V056 and kind == 7 and use == 10 and not all(inside1(Wr, C, q) for q in pts)   # 10.2 (c)
            if ((kind == 5 and use in (1, 2, 3, 5)) or (kind == 6 and use not in (4, 8)) or (kind == 7 and use == 10)) and \
                    not below_sq:   # L-A75: the bridge of a quay lead (use 4) lies outside the ring with its lead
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
            if use != 11 or (V055 and ABS(t, "frontage") == 1):   # P6-08b 5.5: the exemption is withdrawn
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
                if su in (3, 5, 6, 7):   # P6-08b: an access lane ends on its plot's edge (B-22); C-11: arcs as lanes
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
            gsh = ABS(t, "gate_shore_m")   # P6-08b 4.2

            def seg_ow(A, B):
                S_ = samples([A, B])[0]
                return bool(g.open_water(np.array([q[0] for q in S_], dtype=np.int64) + O[0],
                                         np.array([q[1] for q in S_], dtype=np.int64) + O[1]).any())
            free = [k for k in range(16) if k not in gate_rays and pl.b[k] > 0 and
                    not bool(g.wet(np.array([O[0] + Wr[k][0]]), np.array([O[1] + Wr[k][1]]))[0]) and
                    bool(g.in_map(np.array([O[0] + add(C, off(pl.b[k] + gsh, k))[0]]),
                                  np.array([O[1] + add(C, off(pl.b[k] + gsh, k))[1]]))[0]) and
                    not bool(g.open_water(np.array([O[0] + add(C, off(pl.b[k] + gsh, k))[0]]),
                                          np.array([O[1] + add(C, off(pl.b[k] + gsh, k))[1]]))[0]) and
                    not (gsh > 16 and seg_ow(Wr[k], add(C, off(pl.b[k] + gsh, k))))]   # L-P19
            if free:
                f.append("9: p%d has %d gates and a free ray %d" % (pid, len(mids), free[0]))
    # 2: footprints disjoint with a gap: every footprint point (vertex) is allowed for its own plan only
    for pid, (p, pl) in fps.items():
        for q in pl.V:
            X, Y = p.O[0] + q[0], p.O[1] + q[1]
            for O2, D, old in p.nb:
                if V056 and old and (pl.row[23] == 3 or (pl.row[23] == 4 and ABS(t, "sliver_old_ruins") == 1)):
                    continue   # r5: P6-08 invariant 2 amended (an old ruin's footprint may be overlapped)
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
           "case %s table plan_kit %s" % (name, table_hash(res.kit_rows, (46 if V056 else 24) if V055 else 20)),
           "case %s table site_plan %s" % (name, table_hash(res.rows, 24 if V056 else 20)),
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


def identity_text(inputs=INPUTS, cli=None):
    cli = cli or CLI_053
    if V056:
        L = ["# P6-08c identity golden (docs/specs/p6-08b-richer-race-kits.md r3, 25.6).",
             "# Recorded from generator 0.55.0 (schema 31) before the P6-08c change, with worldgen-cli 0.55.0",
             "# linux-gcc-release built from the p6-08b worktree: generate --seed S --map-size 1024 --data game/data,",
             "# S = 0 and 1, then `hash --db <world> --detail` without `file`, `schema`, `table meta`, `table plan_kit`,",
             "# `table site_plan` and `table plan_part`. A 0.56.0 world gives these lines once those six are left out.",
             "# Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history --level",
             "# <level>` without its generator_version line>. Never re-recorded from a later generator."]
    elif V055:
        L = ["# P6-08b identity golden (docs/specs/p6-08b-richer-race-kits.md 23 PN2, 25.3).",
             "# Recorded from generator 0.54.0 (schema 30) before the P6-08b change, with worldgen-cli 0.54.0",
             "# linux-gcc-release built from the p6/08 worktree: generate --seed S --map-size 1024 --data game/data,",
             "# S = 0 and 1, then `hash --db <world> --detail` without `file`, `schema`, `table meta`, `table plan_kit`,",
             "# `table site_plan` and `table plan_part`. A 0.55.0 world gives these lines once those six are left out.",
             "# Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history --level",
             "# <level>` without its generator_version line>. Never re-recorded from a later generator."]
    else:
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
def parse_grids(path=None):
    """Blocks `grid <name>` ... `end`; see the file's head for the format."""
    path = path or GRIDS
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
            elif tok[0] in ("elevation", "water", "river", "flow_dir", "region"):   # r5: region rows (10.16.2)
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
            elif tok[0] == "faction":   # P6-08c: id kind seat
                cur.setdefault("factions", []).append(tuple(int(x) for x in tok[1:]))
            elif tok[0] == "chapter":   # P6-08c: faction settlement since until|-
                cur.setdefault("chapters", []).append(tuple(None if x == "-" else int(x) for x in tok[1:]))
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
    for name in ("elevation", "water", "river", "flow_dir", "region"):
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
    w.factions = gd.get("factions", [])
    w.chapters = gd.get("chapters", [])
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
        for kind in range(1, (16 if V056 else 13) if V055 else 11):
            out.append("s%d count kind %d %d" % (s, kind, sum(1 for pt in pl.parts if pt[0] == kind)))
        if V055 and not pl.empty:
            for pt in pl.parts:
                out.append("s%d has kind %d use %d race %d width %d ref %d pts %s" % (
                    s, pt[0], pt[1], pt[2], pt[3], pt[4], ";".join("%d,%d" % q for q in pt[5])))
            out.append("s%d fill f0 %s fill %s recentred %d" % (s, pl.f0, pl.fill, pl.recentred))
            out.append("s%d floor_step %d floor_missed %d civic_unplaced %d cut_streets %d" % (
                s, pl.floor_step, pl.floor_missed, pl.civic_unplaced, pl.cut_streets))
            for e in pl.plot_log:
                out.append("s%d plot %d %d %s %s" % ((s,) + e))
            out.append("s%d lot_runs %s" % (s, " ".join(",".join(map(str, r)) for r in getattr(pl, "lot_runs", []))
                                            or "-"))
        out.append("s%d below %s" % (s, ",".join(map(str, pl.below)) or "-"))
        out.append("s%d cut %d unplaced %d" % (s, pl.cut, pl.unplaced))
        if hasattr(pl, "b"):
            out.append("s%d b %s" % (s, " ".join(map(str, pl.b))))
        for i, pt in enumerate(pl.parts):
            out.append("s%d part %d kind %d use %d race %d width %d ref %d pts %s" % (
                s, i + 1, pt[0], pt[1], pt[2], pt[3], pt[4], ";".join("%d,%d" % q for q in pt[5])))
        out.append("s%d row %s" % (s, " ".join(str(v) for v in pl.row[:19])))
        if V056:
            out += grid_facts_056(s, pl)
    out.append("meta empty %d landmarks_unplaced %d floor_applied %d rays_cut %d" % (
        res.counters["empty"], res.counters["landmarks_unplaced"], res.counters["floor_applied"],
        res.counters["rays_cut"]))
    if V055 and "recentred" in res.counters:
        out.append("meta " + " ".join("%s %d" % (k, res.counters[k]) for k in COUNTERS_055))
    if V056 and "gate_only" in res.counters:
        out.append("meta " + " ".join("%s %d" % (k, res.counters[k]) for k in COUNTERS_056))
    return out


def grid_facts_056(s, pl):
    """P6-08c facts of one plan (25.6 hand grids)."""
    out = ["s%d a_s %d" % (s, getattr(pl, "a_s", 0)), "s%d gate_only %d" % (s, getattr(pl, "gate_only", 0)),
           "s%d needle_capped %d" % (s, getattr(pl, "needle_capped", 0)),
           "s%d needle_undone %d" % (s, getattr(pl, "needle_undone", 0)),
           "s%d great_missed %d" % (s, getattr(pl, "great_missed", 0)),
           "s%d dwelling_missed %d" % (s, getattr(pl, "dwelling_missed", 0)),
           "s%d veil %d %d" % (s, pl.row[20], pl.row[21]), "s%d sliver %d" % (s, pl.row[23]),
           "s%d link %d" % (s, sum(1 for pt in ([] if pl.empty else pl.parts) if pt[0] == 5 and pt[1] == 8))]
    parts = [] if pl.empty else pl.parts
    plots = getattr(pl, "plots", [])
    below_rows = [pt for pt in parts if pt[0] == 12 and 1 <= pt[4] <= len(parts) and parts[pt[4] - 1][0] == 11]
    tags = (("wall", any(pt[0] == 3 for pt in parts)), ("tower", any(pt[0] == 15 for pt in parts)),
            ("arc", any(pt[0] == 5 and pt[1] == 7 for pt in parts)),
            ("gallery", any(pt[0] == 11 and pt[1] == 3 for pt in parts)),
            ("loop", any(pt[0] == 11 and pt[1] == 2 for pt in parts)), ("terrace", any(pt[0] == 13 for pt in parts)),
            ("trunk", any(pt[0] == 14 for pt in parts)), ("great", any(pt[0] == 7 and pt[1] == 30 for pt in parts)),
            ("below_square", any(pq[0] == 10 and pq[5].get("below") for pq in plots)),
            ("lot_below", bool(below_rows)), ("lstreet", bool(getattr(pl, "lstreets", []))))
    out += ["s%d present %s %d" % (s, k, int(v)) for k, v in tags]
    out.append("s%d dwellings %d" % (s, sum(pt[1] for pt in parts if pt[0] == 12) +
                                     sum(len(pt[5]) for pt in parts if pt[0] == 14)))
    out.append("s%d towers gate %d wall %d" % (s, sum(1 for pt in parts if pt[0] == 15 and pt[1] == 2),
                                               sum(1 for pt in parts if pt[0] == 15 and pt[1] == 1)))
    out.append("s%d arcs %d" % (s, sum(1 for pt in parts if pt[0] == 5 and pt[1] == 7)))
    V_ = getattr(pl, "V", None)
    out.append("s%d part_beyond_footprint %d" % (s, int(V_ is not None and any(
        not inside1(V_, pl.C, c) and not near_boundary(V_, c) for pt in parts if pt[0] == 15 for c in pt[5]))))
    out += ["s%d tower %d ray %d %s" % ((s,) + e) for e in getattr(pl, "tower_log", [])]
    sizes = set()
    for pt in parts:   # axis-aligned street lot rows: lot width and depth
        if pt[0] == 12 and pt not in below_rows and pt[1] > 0:
            a, b, _c, d = pt[5]
            if (a[0] == b[0] or a[1] == b[1]) and (a[0] == d[0] or a[1] == d[1]):
                sizes.add((isqrt(norm2(sub(b, a))) // pt[1], isqrt(norm2(sub(d, a)))))
    out.append("s%d lot_sizes %s" % (s, " ".join("%d,%d" % z for z in sorted(sizes)) or "-"))
    sqs = [pt for pt in parts if pt[0] == 7 and pt[1] == 10]
    for pt in parts:
        if pt[0] == 7 and pt[1] in (11, 27, 30, 31):
            out.append("s%d seat %d by_square %d" % (s, pt[1], int(bool(sqs) and fronts_square(pt[5], sqs[0][5], 3))))
    # r4 facts
    out.append("s%d form %d relief %d" % (s, pl.row[22], getattr(pl, "relief", -1)))
    out.append("s%d gov_stage %d gov_missed %d" % (s, getattr(pl, "gov_stage", 0), getattr(pl, "gov_missed", 0)))
    out.append("s%d guild_halls n_g %d placed %d unplaced %d" % (s, getattr(pl, "n_g", 0),
                                                                 sum(1 for pt in parts if pt[0] == 7 and pt[1] == 32),
                                                                 getattr(pl, "guild_hall_unplaced", 0)))
    lr_ = [(i + 1, pt) for i, pt in enumerate(parts) if pt[0] == 12]
    out.append("s%d shop_rows %s shop_missed %d" % (s, ",".join(str(q) for q, pt in lr_ if pt[3] == 1) or "-",
                                                    getattr(pl, "shop_missed", 0)))
    sqp = [pt for pt in parts if pt[0] == 7 and pt[1] == 10]
    sq_ = sqp[0][5] if sqp else None
    Cq = (rnd(sq_[0][0] + sq_[2][0], 2), rnd(sq_[0][1] + sq_[2][1], 2)) if sq_ is not None else pl.C
    for q, pt in lr_:
        rp = parts[pt[4] - 1]
        Mf = (rnd(pt[5][0][0] + pt[5][1][0], 2), rnd(pt[5][0][1] + pt[5][1][1], 2))
        cls = 0 if (rp[0] == 5 and rp[1] == 1) or (rp[0] == 11 and rp[1] == 3) else 1
        s1 = int(rp[0] == 5 and sq_ is not None and fronts_square(pt[5], sq_, 3))
        out.append("s%d lot_row %d class %d d2 %d s1 %d shop %d" % (s, q, cls, norm2(sub(Mf, Cq)), s1, pt[3]))
    for k_, pts in getattr(pl, "lstreets", []):
        out.append("s%d lstreet %d %s" % (s, k_, ";".join("%d,%d" % q for q in pts)))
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
    fails = invariant_failures(res) + (invariant_failures_055(res) if V055 else []) + \
        (invariant_failures_056(res) if V056 else [])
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
    c.execute("CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL, lanes INTEGER NOT NULL%s) STRICT" % (
        (", lot_w INTEGER NOT NULL, lot_d INTEGER NOT NULL, civic BLOB NOT NULL, tunnel INTEGER NOT NULL" if V055 else "") +
        "".join(", %s INTEGER NOT NULL" % n for n in (KIT_NAMES_056 if V056 else ()))))  # noqa: E501
    c.execute("CREATE TABLE site_plan (id INTEGER PRIMARY KEY, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, kit INTEGER NOT NULL, owner_kit INTEGER NOT NULL, year INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, cx INTEGER NOT NULL, cy INTEGER NOT NULL, radius INTEGER NOT NULL, axis INTEGER NOT NULL, walled INTEGER NOT NULL, decay INTEGER NOT NULL, ruin INTEGER NOT NULL, stone INTEGER NOT NULL, clear_inner INTEGER NOT NULL, clear_outer INTEGER NOT NULL, layout_seed INTEGER NOT NULL%s) STRICT" % (", veil INTEGER NOT NULL, veil_welcome INTEGER NOT NULL, form INTEGER NOT NULL, sliver INTEGER NOT NULL" if V056 else ""))  # noqa: E501
    c.execute("CREATE TABLE plan_part (plan INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, use INTEGER NOT NULL, race INTEGER NOT NULL, width INTEGER NOT NULL, ref INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (plan, seq)) STRICT, WITHOUT ROWID")  # noqa: E501
    c.commit()
    base = c.execute("PRAGMA page_count").fetchone()[0]
    c.executemany("INSERT INTO plan_kit VALUES (%s)" % ",".join("?" * len(res.kit_rows[0] if res.kit_rows else [0] * 20)), res.kit_rows)
    c.executemany("INSERT INTO site_plan VALUES (%s)" % ",".join("?" * len(res.rows[0] if res.rows else [0] * 20)),
                  res.rows)
    c.executemany("INSERT INTO plan_part VALUES (?,?,?,?,?,?,?,?)", res.parts)
    c.commit()
    pages = c.execute("PRAGMA page_count").fetchone()[0]
    c.close()
    os.remove(p)
    os.rmdir(d)
    return (pages - base + 3) * 4096   # + the three root pages


def census_one(args):
    path, tname = args[:2]
    if len(args) > 2 and args[2]:   # a worker process starts from the module's defaults (forkserver)
        use_055()
    if len(args) > 3 and args[3]:
        use_056()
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
    if V055:
        out["b"] = census_one_055(res, w)
    if V056:
        out["c56"] = census_one_056(res, w)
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
        res = pool.map(census_one, [(p, tname, V055, V056) for p in paths])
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
        if V055:
            o += census_block_055(ws)
        if V056:
            o += census_block_056(ws)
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


# --- P6-08b: invariants 10 to 15 (22) -------------------------------------------------------------------------------
def invariant_failures_055(res):
    """P6-08b 22 invariants 10 to 15 on a computed result, scanned from the parts (the builder's masks are not read).
    10, 11 and 14 bind only with `frontage` 1 (B-21: with 0 the landmark stages are P6-08's)."""
    f = []
    ctx = res.ctx
    g, t = ctx.ground, ctx.t
    fm = ABS(t, "front_m")
    front = ABS(t, "frontage") == 1
    floor_short, civ_short = 0, 0
    for pl in res.plans:
        if pl.empty:
            continue
        pid, p = pl.row[0], pl.p
        O, C, V, Wr = p.O, pl.C, pl.V, pl.Wr
        parts = pl.parts
        kn = KINDS[p.kind - 1]
        # L-B1 (withdraws B-28): invariant 10 binds the burial ground too; only the square is exempt
        quads = [(i, pt) for i, pt in enumerate(parts) if (pt[0] == 7 and pt[1] != 10) or pt[0] in (12, 15)]
        lines_ = [(i, np.array(samples(pt[5])[0], dtype=np.int64).reshape(-1, 2)) for i, pt in enumerate(parts)
                  if pt[0] == 6 or (pt[0] == 5 and 1 <= pt[1] <= 7)]
        # 10
        if front:
            for i, q in quads:
                cs = q[5]
                x0, x1 = min(c[0] for c in cs), max(c[0] for c in cs)
                y0, y1 = min(c[1] for c in cs), max(c[1] for c in cs)
                for j, S in lines_:
                    sel = (S[:, 0] >= x0) & (S[:, 0] <= x1) & (S[:, 1] >= y0) & (S[:, 1] <= y1)
                    if sel.any() and strictly_in_arr(cs, S[sel, 0], S[sel, 1]).any():
                        f.append("10: p%d part %d (kind %d use %d) holds a sample of part %d" % (
                            pid, i + 1, q[0], q[1], j + 1))
                        break
        # 11
        if front:
            for i, pt in enumerate(parts):
                if pt[0] == 7 and (11 <= pt[1] <= 15 or 17 <= pt[1] <= 32) and not part_fronts(parts, i, C, Wr, fm):
                    f.append("11: p%d plot %d (use %d) does not front" % (pid, i + 1, pt[1]))
        # 12
        lots = [(i, pt) for i, pt in enumerate(parts) if pt[0] == 12]
        if lots:
            M2 = (max(pl.r) + 8) // 2
            ii = np.arange(-M2, M2 + 1, dtype=np.int64)
            JJ, II = np.meshgrid(ii, ii, indexing="ij")
            RX, RY = C[0] + 2 * II, C[1] + 2 * JJ
            bad = g.wet(O[0] + RX, O[1] + RY) | reserved_mask(ctx, p, O[0] + RX, O[1] + RY)
            cnt = np.zeros(RX.shape, dtype=np.int64)
            lot_any = np.zeros(RX.shape, dtype=bool)
            for i, pt in enumerate(parts):
                if (pt[0] == 7 and pt[1] != 16) or pt[0] == 15:
                    cnt += strictly_in_arr(pt[5], RX, RY)
            r_built = inside_arr(Wr, C, RX, RY)
            for i, pt in lots:
                sm_ = strictly_in_arr(pt[5], RX, RY)
                cnt += sm_
                lot_any |= sm_
                if (in_quad3(pt[5], RX, RY) & bad).any():
                    f.append("12: p%d lot row %d on wet ground or a reserved cell" % (pid, i + 1))
                if not part_fronts(parts, i, C, Wr, fm):
                    f.append("12: p%d lot row %d does not front its line" % (pid, i + 1))
                below_row = 1 <= pt[4] <= len(parts) and parts[pt[4] - 1][0] == 11
                if below_row:   # P6-08c: a below lot row's corners are in the footprint and none of its points is built
                    if not all(inside1(V, C, c) for c in pt[5]):
                        f.append("12: p%d below lot row %d has a corner outside the footprint" % (pid, i + 1))
                    if (in_quad3(pt[5], RX, RY) & r_built).any():
                        f.append("12: p%d below lot row %d has a built point" % (pid, i + 1))
                elif not all(inside1(Wr, C, c) for c in pt[5]):
                    f.append("12: p%d lot row %d has a corner not built" % (pid, i + 1))
            if (lot_any & (cnt >= 2)).any():
                f.append("12: p%d lot rows overlap" % pid)
        # 13
        uses = [pt[1] for pt in parts if pt[0] == 7]
        if ABS(t, "square_floor_" + kn) >= 6 and 10 not in uses:
            floor_short += 1
        civ_list = [KABS(kit_of(ctx, p.F), "civic_%d" % i) for i in range(1, 7)]
        civ_list = [u for u in civ_list if u]
        civ_short += min(ABS(t, "civic_" + kn), len(civ_list)) - sum(1 for u in uses if 17 <= u <= 23)
        # 14
        for i, pt in enumerate(parts):
            if pt[0] == 11:
                for q in samples(pt[5])[0]:
                    if not inside1(V, C, q) and not near_boundary(V, q):
                        f.append("14: p%d tunnel %d leaves the footprint" % (pid, i + 1))
                        break
            if front and pt[0] == 7 and pt[1] != 16 and not all(inside1(Wr, C, c) for c in pt[5]) and \
                    not part_fronts(parts, i, C, Wr, fm):
                f.append("14: p%d below plot %d has no tunnel chain to C" % (pid, i + 1))
        # 15
        if pl.recentred and (not V056 or pl.row[23] in (0, 5)):   # r5: half (i) binds sliver 0 and 5 only
            # L-C9: no exemption (the reading C-24 skip is withdrawn; the cap is undone where it would lose the anchor)
            if not (inside1(V, C, (0, 0)) or near_boundary(V, (0, 0))):
                f.append("15: p%d recentred off its anchor" % pid)
            if not pl.fill > pl.f0:
                f.append("15: p%d fill did not grow" % pid)
    c = res.counters
    if floor_short > c.get("floor_missed", 0):
        f.append("13: %d plans of a floor kind without a square, floor_missed %d" % (floor_short, c.get("floor_missed", 0)))
    if civ_short != c.get("civic_unplaced", 0):
        f.append("13: civic shortfall %d, civic_unplaced %d" % (civ_short, c.get("civic_unplaced", 0)))
    if front and c.get("landmarks_unreached", 0):
        f.append("11: landmarks_unreached %d" % c["landmarks_unreached"])
    return f


# --- P6-08b vectors and the worked example (24) -----------------------------------------------------------------------
def vector_lines_055():
    L = []
    for P, A, B, n in (((-3, 4), (0, 0), (10, 0), 10), ((-3, 4), (0, 0), (10, 0), 9), ((13, 4), (0, 0), (10, 0), 10),
                       ((13, 4), (0, 0), (10, 0), 9), ((5, 3), (0, 0), (10, 0), 6), ((5, 3), (0, 0), (10, 0), 5),
                       ((0, 0), (0, 0), (10, 0), 0), ((40, 0), (32, -4), (48, -4), 12), ((40, 0), (32, -4), (48, -4), 7),
                       ((7, 7), (0, 0), (0, 0), 20), ((7, 7), (0, 0), (0, 0), 19), ((3, 9), (0, 0), (8, 8), 6)):
        L.append("within %d,%d %d,%d %d,%d %d %d" % (P + A + B + (n, int(within(P, A, B, n)))))
    st = samples([(60, 0), (20, 0)])[0]
    for y in (4, 6, 7):   # a plot whose near edge is y m from a street of width 6, front_m 3 (n 12: bound y = 6)
        cs = plot_corners((40, -(y + 8)), 8, 12)
        L.append("fronts_line edge %d %s %d" % (y, ";".join("%d,%d" % q for q in cs), int(fronts_line(cs, st, 6, 3))))
    sq = plot_corners((0, 0), 4, 0)
    for gap in (2, 3, 4):
        cs = plot_corners((4 + gap + 4, 0), 4, 0)
        L.append("fronts_square gap %d %d" % (gap, int(fronts_square(cs, sq, 3))))
    cs = plot_corners((4 + 3 + 4, 9), 4, 0)   # corner of one against a side of the other, offset along the side
    L.append("fronts_square offset %d" % int(fronts_square(cs, sq, 3)))
    for R in (16, 46, 80, 140):
        full = [off(R, k) for k in range(16)]
        half = [off(R if k <= 8 else 0, k) for k in range(16)]
        L.append("fill R %d full %d half %d zeroR %d" % (R, plan_fill((0, 0), full, R), plan_fill((0, 0), half, R),
                                                          plan_fill((0, 0), full, 0)))
    for cs in ([(32, -20), (32, -4), (48, -4), (48, -20)], [(0, 0), (3, 0), (3, 5), (0, 5)], [(-7, -3), (7, -3), (7, 3), (-7, 3)]):
        L.append("midpoints %s %s" % (";".join("%d,%d" % q for q in cs), ";".join("%d,%d" % q for q in midpoints(cs))))
    cs = [(32, -20), (32, -4), (48, -4), (48, -20)]
    for P in ((40, -12), (40, -4), (40, -5), (40, -6), (31, -12), (33, -12), (34, -12)):
        L.append("strictly_inside %d,%d %d" % (P + (int(strictly_in_arr(cs, np.array([P[0]]), np.array([P[1]]))[0]),)))
    for pts in ([(0, 0), (8, 0), (16, 0), (16, 8)], [(0, 0), (0, 0), (5, 0), (9, 0), (9, 0), (9, 3)],
                [(0, 0), (10, 4), (20, 8), (20, 8), (30, 12)], [(4, 4)]):
        L.append("chords %s %s" % (";".join("%d,%d" % q for q in pts),
                                   " ".join("%d,%d>%d,%d" % (a + b) for a, b in chords(pts)) or "-"))
    for A, B, lw, ld, w, sg in (((60, 0), (20, 0), 8, 14, 6, -4), ((60, 0), (20, 0), 8, 14, 6, 4),
                                ((0, 0), (30, 30), 8, 10, 4, 4), ((0, 0), (7, 0), 8, 10, 4, 4)):
        F, d, o1, o2, lots = lot_geometry(A, B, lw, ld, w, sg)
        L.append("lots %d,%d %d,%d w %d d %d street %d side %d | d %d e %d,%d %d,%d F %s | %s" % (
            A + B + (lw, ld, w, sg, d) + o1 + o2 + (";".join("%d,%d" % q for q in F) or "-",
                                                    " ".join(";".join("%d,%d" % q for q in lt) for lt in lots) or "-")))
    for pts, n in (([(60, 4), (44, 4), (44, 18), (60, 18)], 2), ([(0, 0), (-25, 0), (-25, 12), (0, 12)], 3),
                   ([(0, 0), (17, 7), (13, 17), (-4, 10)], 4), ([(5, 5), (13, 5), (13, 15), (5, 15)], 1)):
        L.append("lot_quads %s n %d | %s" % (";".join("%d,%d" % q for q in pts), n,
                                              " ".join(";".join("%d,%d" % q for q in lt) for lt in lot_quads(pts, n))))
    for key in RACE_KEYS:
        L.append("kit_civic %s %s" % (key, kit_columns_055(shipped_kits()[key])[2].hex()))
    L.append("split_runs_closed_one_sample %s" % ("unchanged" if split_runs_closed_short([(3, 3), (3, 3)]) == [[(3, 3), (3, 3)]]
                                                    else "changed"))
    return L


def example24_lines():
    """P6-08b 24, every stated number recomputed."""
    L = []
    A, B = (60, 0), (20, 0)
    S, idx = samples([A, B])
    L.append("example24 samples n %d q0 %d,%d q20 %d,%d q39 %d,%d last %d,%d" % (
        (len(S) - 1,) + S[0] + S[20] + S[39] + S[-1]))
    m = len(S) - 1
    d = bearing(sub(S[min(22, m)], S[max(18, 0)]))
    a, w = 16, 6
    e = (w + 1) // 2 + 1 + a // 2
    Sc = add(S[20], off(e, d + 4))
    cs = plot_corners(Sc, a // 2, d)
    L.append("example24 slot d %d e %d off %d,%d S %d,%d corners %s" % (
        (d, e) + off(e, d + 4) + Sc + (";".join("%d,%d" % q for q in cs),)))
    L.append("example24 offs %d,%d %d,%d %d,%d %d,%d" % (off(8, 12) + off(-8, 12) + off(8, 0) + off(-8, 0)))
    P_, A_, B_ = S[20], cs[1], cs[2]
    L2 = norm2(sub(B_, A_))
    tt = (P_[0] - A_[0]) * (B_[0] - A_[0]) + (P_[1] - A_[1]) * (B_[1] - A_[1])
    cr = cross(sub(B_, A_), sub(P_, A_))
    n = w + 2 * 3
    L.append("example24 fronting L2 %d t %d cross %d lhs %d rhs %d fronts %d clear %d" % (
        L2, tt, cr, 4 * cr * cr, n * n * L2, int(fronts_line(cs, S, w, 3)),
        int(not strictly_in_arr(cs, np.array([q[0] for q in S]), np.array([q[1] for q in S])).any())))
    F, dd, o1, o2, lots = lot_geometry(A, B, 8, 14, w, -4)
    L.append("example24 lots L %d ns %d e %d o1 %d,%d o2 %d,%d lot0 %s" % (
        (isqrt(norm2(sub(B, A))), len(lots), (w + 1) // 2 + 1) + o1 + o2 + (";".join("%d,%d" % q for q in lots[0]),)))
    row1 = [add(F[0], o1), add(F[2], o1), add(F[2], o2), add(F[0], o2)]
    row2 = [add(F[3], o1), add(F[5], o1), add(F[5], o2), add(F[3], o2)]
    q52 = (52, 0)
    L.append("example24 row1 %s row2 %s fronts %d within %d" % (
        ";".join("%d,%d" % q for q in row1), ";".join("%d,%d" % q for q in row2), int(fronts_line(row1, S, w, 3)),
        int(within(q52, row1[0], row1[1], n))))
    blob = encode_points(row1)
    L.append("example24 blob %s bytes %d" % (blob.hex(" ").upper(), len(blob)))
    L.append("example24 lot_quads %s" % " ".join(";".join("%d,%d" % q for q in lt) for lt in lot_quads(row1, 2)))
    return L


EXAMPLE24 = {   # the numbers spec 24 states
    "samples": "example24 samples n 40 q0 60,0 q20 40,0 q39 21,0 last 20,0",
    "slot": "example24 slot d 12 e 12 off 0,-12 S 40,-12 corners 32,-20;32,-4;48,-4;48,-20",
    "offs": "example24 offs -8,0 8,0 0,-8 0,8",
    "fronting": "example24 fronting L2 256 t 128 cross 64 lhs 16384 rhs 36864 fronts 1 clear 1",
    "lots": "example24 lots L 40 ns 5 e 4 o1 0,4 o2 0,18 lot0 60,4;52,4;52,18;60,18",
    "rows": "example24 row1 60,4;44,4;44,18;60,18 row2 36,4;20,4;20,18;36,18 fronts 1 within 1",
    "blob": "example24 blob 04 78 08 1F 00 00 1C 20 00 bytes 9",
    "quads": "example24 lot_quads 60,4;52,4;52,18;60,18 52,4;44,4;44,18;52,18",
}


# --- P6-08b reader corruptions (17) ---------------------------------------------------------------------------------
def corruptions_055(w, res):
    out = []
    for c in corruptions(w, res):
        if c[0] == "kind_11":   # kind 11 is a tunnel at schema 31
            continue
        out.append((c[0], w) + c[1:])
    meta = dict(meta_values(res.ctx.t, res))
    stages = list(w.stages) + ["plans"]
    rows = [tuple(r) for r in res.rows]
    parts = [list(p) for p in res.parts]
    kr = [tuple(k) for k in res.kit_rows]

    def add_(name, ww=None, mt=None, kt=None, pt=None):
        out.append((name, ww or w, stages, mt or meta, kt or kr, rows, [tuple(p) for p in (pt or parts)]))

    class W2:
        pass
    w2 = W2()
    w2.__dict__.update(w.__dict__)
    w2.E_tables = w.E + 1
    add_("end_year", ww=w2)
    nz = next(i for i, p in enumerate(parts) if p[2] == 4)
    p2 = [list(p) for p in parts]
    p2[nz][2] = 13
    add_("kind_13", pt=p2)
    lr = next((i for i, p in enumerate(parts) if p[2] == 12), None)
    tn = next((i for i, p in enumerate(parts) if p[2] == 11), None)
    al = next((i for i, p in enumerate(parts) if p[2] == 5 and p[3] == 6), None)
    cv = next((i for i, p in enumerate(parts) if p[2] == 7 and 17 <= p[3] <= 23), None)
    if lr is not None:
        p2 = [list(p) for p in parts]
        p2[lr][3] = res.ctx.t["lot_run_max"] + 1
        add_("lot_use_high", pt=p2)
        p2 = [list(p) for p in parts]
        p2[lr][5] = 2
        add_("lot_width", pt=p2)
        p2 = [list(p) for p in parts]
        plan = parts[lr][0]
        p2[lr][6] = next(p[1] for p in parts if p[0] == plan and p[2] == 7)
        add_("lot_ref_plot", pt=p2)
        p2 = [list(p) for p in parts]
        q = decode_points(p2[lr][7])
        p2[lr][7] = encode_points([(x + 2, y) for x, y in q])
        add_("lot_moved", pt=p2)
    if tn is not None:
        p2 = [list(p) for p in parts]
        p2[tn][5] = 0
        add_("tunnel_width0", pt=p2)
        p2 = [list(p) for p in parts]
        q = decode_points(p2[tn][7])
        p2[tn][7] = encode_points(q + [q[-1]])
        add_("tunnel_three_points", pt=p2)
        p2 = [list(p) for p in parts]
        plan = parts[tn][0]
        p2[tn][6] = next(p[1] for p in parts if p[0] == plan and p[2] == 5)
        add_("tunnel_ref_street", pt=p2)
    if al is not None:
        p2 = [list(p) for p in parts]
        plan = parts[al][0]
        p2[al][6] = next(p[1] for p in parts if p[0] == plan and p[2] == 1)
        add_("access_ref_footprint", pt=p2)
    if cv is not None:
        p2 = [list(p) for p in parts]
        p2[cv][6] = 1
        add_("civic_ref", pt=p2)
    k2 = [tuple(k) for k in kr]
    k2[0] = k2[0][:22] + (bytes(k2[0][22])[:10],) + k2[0][23:]
    add_("kit_civic_short", kt=k2)
    k2 = [tuple(k) for k in kr]
    k2[0] = k2[0][:23] + (1,)
    add_("kit_tunnel_1", kt=k2)
    k2 = [tuple(k) for k in kr]
    civ = list(struct.unpack("<6H", bytes(k2[0][22])))
    civ[1] = civ[0] if civ[0] else 17
    civ[0] = civ[0] or 17
    k2[0] = k2[0][:22] + (struct.pack("<6H", *civ),) + k2[0][23:]
    add_("kit_civic_dup", kt=k2)
    m2 = dict(meta)
    m2["plans.r_min_town"], m2["plans.r_max_town"] = str(int(meta["plans.r_max_town"]) + 2), meta["plans.r_max_town"]
    add_("meta_rmin_above_rmax", mt=m2)
    m2 = dict(meta)
    m2["plans.centre_step_m"] = "33"
    add_("meta_centre_step_range", mt=m2)
    m2 = dict(meta)
    m2["plans.recentred"] = str(int(m2["plans.recentred"]) + 1)
    add_("meta_recentred", mt=m2)
    m2 = dict(meta)
    m2["plans.lot_run_max"] = "33"
    add_("meta_lot_run_max_range", mt=m2)
    return out


def reader_lines_055(w, res):
    out = []
    for name, ww, st, mt, kt, rw, pt in corruptions_055(w, res):
        def rec():
            tk = tuning_from_meta(mt, kt, None)
            if tk is None:
                return None
            return derive(ww, tk[0], tk[1])
        out.append("reader %s %s" % (name, tables_problem(ww, st, mt, kt, rw, pt, rec)))
    return out


# --- P6-08b golden ----------------------------------------------------------------------------------------------------
GOLDEN_CASES_055 = ([("plans-small-%d-512" % s, "small", "shipped-%d-512" % s) for s in range(5)] +
                    [("shipped-%d-1024" % s, "small", "shipped-%d-1024" % s) for s in range(2)] +
                    [("plans-054-0-512", "054", "shipped-0-512"), ("plans-frontage-off-0-512", "frontage-off", "shipped-0-512"),
                     ("plans-floor-0-512", "floor", "shipped-0-512"), ("plans-sliver-1-512", "sliver", "shipped-1-512"),
                     ("plans-ferry-251-512", "small", "ferry-251-512")])
FIXTURE_DIRS_055 = {"small": "p608b-small", "054": "p608b-054", "frontage-off": "p608b-frontage-off",
                    "floor": "p608b-floor", "sliver": "p608b-sliver"}


def golden_text_055(inputs=INPUTS):
    L = ["# P6-08b richer race kits [B]: golden vectors (docs/specs/p6-08b-richer-race-kits.md r1, 25.3).",
         "# Written by worldgen/tests/reference/p6_08_plans_reference.py --055 golden from the spec alone; never from",
         "# C++ output. World cases from 0.54.0 input worlds (the stage reads only tables and layers that exist at",
         "# 0.54.0): `generate --seed S --map-size Z --data game/data` (plans-ferry: --data worldgen/tests/data/ferry).",
         "# plans-small holds the shipped 0.55.0 values (data root worldgen/tests/data/plans/p608b-small); plans-054",
         "# holds every new field absent and must equal 0.54.0 (25.4). Readings B-n: docs/reviews/p6-08b-tests-notes.md.",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT]
    L += ["kit_field %s %d %d" % f for f in KIT_FIELDS]
    sk = shipped_kits()
    for key in RACE_KEYS:
        L.append("kit %s %s" % (key, " ".join(str(sk[key][n]) for n in KIT_NAMES)))
    L += ["field %s %d %d %d" % f for f in TUNING_FIELDS]
    L += ["absent %s %d" % (n, TUNING_ABSENT[n]) for n, *_ in _T055]
    L += ["absent_kit %s %d" % (n, KIT_ABSENT[n]) for n in KIT_NAMES[33:]]
    for fx in ("frontage-off", "floor", "sliver"):
        L += ["fixture %s %s %d" % (fx, k, v) for k, v in sorted(FIXTURES[fx][0].items())]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += vector_lines_055() + example24_lines() + grid_lines()
    for name, tname, inp in GOLDEN_CASES_055:
        path = os.path.join(inputs, inp + ".db")
        if not os.path.exists(path):
            raise Fatal("missing input world %s" % path)
        w = load_world(path)
        t, kits = tuning_for(tname)
        lines, res = world_lines(name, w, t, kits)
        L += lines
        if name == READER_CASE:
            L += reader_lines_055(w, res)
        if name == "plans-054-0-512":   # 25.4: equal to the stored 0.54.0 tables
            kr, rows, parts = w.stored
            norm = lambda xs: [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x)  # noqa
                               for x in xs]
            L.append("case %s equals_054 site_plan %d plan_part %d" % (
                name, int(norm(rows) == norm(res.rows)), int(norm(parts) == norm(res.parts))))
    return "\n".join(L) + "\n"


# --- P6-08b census (23) -----------------------------------------------------------------------------------------------
def census_one_055(res, w):
    """PB1 to PB11, PN11 for one world."""
    ctx, t = res.ctx, res.ctx.t
    o = {"unreached": res.counters["landmarks_unreached"], "inv055": invariant_failures_055(res),
         "recentred": res.counters["recentred"], "floor_missed": res.counters["floor_missed"],
         "civic_unplaced": res.counters["civic_unplaced"]}
    sq = {}       # kind -> [standing plans, with a square]
    civ = {}      # kind -> [standing plans, with enough civic plots]
    direct, by_lane = 0, 0
    fill_lt500, fill_lt250, nplans, fell = 0, 0, 0, 0
    lots_by = {}  # (kit, kind) -> [lots per standing plan]
    poor_plan = [0, 0]   # PB8 [plans tested, plans at the floor]
    poor_min = {}
    civ_uses = set()
    largest = None
    for pl in res.plans:
        if pl.empty:
            continue
        p = pl.p
        nplans += 1
        f_ = plan_fill(pl.C, pl.V, p.R)
        fill_lt500 += f_ < 500
        fill_lt250 += f_ < 250
        fell += pl.recentred and pl.fill <= pl.f0
        uses = [pt[1] for pt in pl.parts if pt[0] == 7]
        civ_uses |= {u for u in uses if 17 <= u <= 23}
        nlots = sum(pt[1] for pt in pl.parts if pt[0] == 12)
        if p.standing:
            e = sq.setdefault(p.kind, [0, 0])
            e[0] += 1
            e[1] += 10 in uses
            need = {2: 1, 3: 3, 4: 5}.get(p.kind)
            if need is not None:
                cl = [KABS(kit_of(ctx, p.F), "civic_%d" % i) for i in range(1, 7)]
                need = min(need, len([u for u in cl if u]))
                e = civ.setdefault(p.kind, [0, 0])
                e[0] += 1
                e[1] += sum(1 for u in uses if 17 <= u <= 23) >= need
            lots_by.setdefault((pl.row[3], p.kind), []).append(nlots)
            fl = {2: 4, 3: 12, 4: 30}.get(p.kind)
            if fl is not None and KABS(kit_of(ctx, p.F), "lot_w") > 0:
                poor_plan[0] += 1
                poor_plan[1] += nlots >= fl
                k_ = (pl.row[3], p.kind)
                poor_min[k_] = min(poor_min.get(k_, nlots), nlots)
            if largest is None or (p.R, -p.id) > (largest.p.R, -largest.p.id):
                largest = pl
        for i, pt in enumerate(pl.parts):
            if pt[0] == 7 and pt[1] in (11, 12, 13):
                if part_fronts(pl.parts, i, pl.C, pl.Wr, ABS(t, "front_m"), no_access=True):
                    direct += 1
                else:
                    by_lane += 1
    o.update({"sq": sq, "civ": civ, "direct": direct, "by_lane": by_lane, "fill500": fill_lt500, "fill250": fill_lt250,
              "nplans": nplans, "fell": fell, "lots_by": lots_by, "poor_plan": poor_plan, "poor_min": poor_min,
              "civ_uses": len(civ_uses)})
    if largest is not None:
        uses = [pt[1] for pt in largest.parts if pt[0] == 7]
        o["largest"] = (int(10 in uses), len({u for u in uses if 17 <= u <= 23}),
                        sum(pt[1] for pt in largest.parts if pt[0] == 12))
    else:
        o["largest"] = (0, 0, 0)
    sh = 0   # PB10: field gates with open water within gate_shore_m beyond the ring
    gsh = ABS(t, "gate_shore_m")
    for pl in res.plans:
        if pl.empty:
            continue
        for gt in pl.gates:
            if not gt["field"]:
                continue
            k = gt["ray"]
            Pq = add(pl.C, off(pl.b[k] + gsh, k))
            S_ = samples([pl.Wr[k], Pq])[0]
            if ctx.ground.open_water(np.array([q[0] for q in S_], dtype=np.int64) + pl.p.O[0],
                                     np.array([q[1] for q in S_], dtype=np.int64) + pl.p.O[1]).any():
                sh += 1
    o["shore_gates"] = sh
    # integration (L-B1, L-B6, L-B7): burial grounds due and unplaced; floor misses by founder kit; parts on wet ground
    bur_due, bur_un, fmiss, wet = 0, 0, {}, {}
    for pl in res.plans:
        if pl.empty:
            continue
        p = pl.p
        bur_due += sum(1 for e in pl.plot_log if e[0] == 16)
        bur_un += sum(1 for e in pl.plot_log if e[0] == 16 and e[3] == "unplaced")
        uses = [pt[1] for pt in pl.parts if pt[0] == 7]
        kn = KINDS[p.kind - 1]
        if ABS(t, "square_floor_" + kn) >= 6 and 10 not in uses:
            k_ = (pl.row[3], p.kind, int(p.standing))
            fmiss[k_] = fmiss.get(k_, 0) + 1
        for pt in pl.parts:
            if pt[0] not in (7, 12):
                continue
            cs = pt[5]
            x0, x1 = min(c[0] for c in cs), max(c[0] for c in cs)
            y0, y1 = min(c[1] for c in cs), max(c[1] for c in cs)
            XX, YY = np.meshgrid(np.arange(x0, x1 + 1, dtype=np.int64), np.arange(y0, y1 + 1, dtype=np.int64))
            m = in_quad3(cs, XX, YY)
            cat = "lot" if pt[0] == 12 else ("burial" if pt[1] == 16 else ("civic" if 17 <= pt[1] <= 23 else
                                                                            ("square" if pt[1] == 10 else "plot")))
            e = wet.setdefault(cat, [0, 0, 0])
            e[0] += 1
            if m.any():
                ww = ctx.ground.wet(p.O[0] + XX[m], p.O[1] + YY[m])
                if ww.any():
                    e[1] += 1
                    e[2] += int(ww.sum())
    o.update({"bur_due": bur_due, "bur_un": bur_un, "fmiss": fmiss, "wet": wet})
    return o


def census_block_055(ws):
    o = []
    rr = [r["b"] for r in ws]
    o.append("PN1/PB2 invariants 10-15: worlds failing %d, failures %d%s" % (
        sum(1 for r in rr if r["inv055"]), sum(len(r["inv055"]) for r in rr),
        (" (first %s)" % next(r["inv055"][:2] for r in rr if r["inv055"])) if any(r["inv055"] for r in rr) else ""))
    o.append("PB1 landmarks_unreached total %d, worlds with any %d" % (
        sum(r["unreached"] for r in rr), sum(1 for r in rr if r["unreached"])))
    sq, civ = {}, {}
    for r in rr:
        for k, v in r["sq"].items():
            e = sq.setdefault(k, [0, 0])
            e[0] += v[0]
            e[1] += v[1]
        for k, v in r["civ"].items():
            e = civ.setdefault(k, [0, 0])
            e[0] += v[0]
            e[1] += v[1]
    o.append("PB3 standing plans with a square by kind: %s; floor_missed total %d" % (
        ", ".join("%d: %d of %d" % (k, e[1], e[0]) for k, e in sorted(sq.items())), sum(r["floor_missed"] for r in rr)))
    o.append("PB4 standing plans with enough civic plots by kind: %s; civic_unplaced total %d" % (
        ", ".join("%d: %d of %d" % (k, e[1], e[0]) for k, e in sorted(civ.items())), sum(r["civic_unplaced"] for r in rr)))
    d_, l_ = sum(r["direct"] for r in rr), sum(r["by_lane"] for r in rr)
    o.append("PB5 seats, temples, guild houses fronting directly %d of %d (%.1f%%)" % (d_, d_ + l_, 100 * d_ / max(1, d_ + l_)))
    n_ = sum(r["nplans"] for r in rr)
    o.append("PB6 plans with fill < 500: %d of %d (%.2f%%), < 250: %d (%.2f%%)" % (
        sum(r["fill500"] for r in rr), n_, 100 * sum(r["fill500"] for r in rr) / max(1, n_), sum(r["fill250"] for r in rr),
        100 * sum(r["fill250"] for r in rr) / max(1, n_)))
    lb = {}
    for r in rr:
        for k, v in r["lots_by"].items():
            lb.setdefault(k, []).extend(v)
    o.append("PB7 lots per standing plan (kit, kind): %s" % ", ".join(
        "%d/%d median %s min %d" % (k[0], k[1], median(v), min(v)) for k, v in sorted(lb.items())))
    pp = [sum(r["poor_plan"][0] for r in rr), sum(r["poor_plan"][1] for r in rr)]
    pm = {}
    for r in rr:
        for k, v in r["poor_min"].items():
            pm[k] = min(pm.get(k, v), v)
    o.append("PB8 plans at their lot floor %d of %d (%.2f%%); minimum by (kit, kind) %s" % (
        pp[1], pp[0], 100 * pp[1] / max(1, pp[0]), ", ".join("%d/%d %d" % (k + (v,)) for k, v in sorted(pm.items()))))
    o.append("PB9 poorest world: largest plan square min %d, civic uses min %d, lots min %d; distinct civic uses in a "
             "world min %d" % (min(r["largest"][0] for r in rr), min(r["largest"][1] for r in rr),
                               min(r["largest"][2] for r in rr), min(r["civ_uses"] for r in rr)))
    o.append("PB10 field gates with open water within gate_shore_m: %d" % sum(r["shore_gates"] for r in rr))
    o.append("PB11 recentred plans %d; fill fell %d" % (sum(r["recentred"] for r in rr), sum(r["fell"] for r in rr)))
    bd, bu = sum(r["bur_due"] for r in rr), sum(r["bur_un"] for r in rr)
    o.append("L-B1 burial grounds due %d, unplaced %d (%.2f%%)" % (bd, bu, 100 * bu / max(1, bd)))
    fm = {}
    for r in rr:
        for k, v in r["fmiss"].items():
            fm[k] = fm.get(k, 0) + v
    o.append("L-B7 plans of a floor kind without a square (kit, kind, standing): %s" % (
        ", ".join("%d/%d/%d %d" % (k + (v,)) for k, v in sorted(fm.items())) or "none"))
    wt = {}
    for r in rr:
        for k, v in r["wet"].items():
            e = wt.setdefault(k, [0, 0, 0])
            for i in range(3):
                e[i] += v[i]
    o.append("L-B6 parts with a wet 1 m point (parts, wet parts, wet points): %s" % ", ".join(
        "%s %d/%d/%d" % ((k,) + tuple(v)) for k, v in sorted(wt.items())))
    lt = {}
    for r in rr:
        for k, v in r["lots_by"].items():
            lt.setdefault(k, []).extend(v)
    o.append("LOTS12 standing towns (kind 3) with >= 12 lots by kit: %s" % ", ".join(
        "%d: %d of %d, median %s" % (k[0], sum(1 for x in v if x >= 12), len(v), median(v))
        for k, v in sorted(lt.items()) if k[1] == 3))
    return o


# --- P6-08b fixtures (25.4) -----------------------------------------------------------------------------------------
def write_fixtures_055():
    for fx, dname in FIXTURE_DIRS_055.items():
        base = os.path.join(DATA_DIR, dname)
        os.makedirs(os.path.join(base, "derive"), exist_ok=True)
        os.makedirs(os.path.join(base, "plan_kits"), exist_ok=True)
        t, kits = fixture_tuning(fx), fixture_kits(fx)
        names = TUNING_NAMES[:74] if fx == "054" else TUNING_NAMES
        knames = KIT_NAMES[:33] if fx == "054" else KIT_NAMES
        with open(os.path.join(base, "derive", "plans.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write("# P6-08b 25.4 plans-%s: derive.plans (P6-08 15, P6-08b 13), written by p6_08_plans_reference.py "
                    "--055 fixtures.\n" % fx)
            f.write('[derive.plans]\n')
            for n in names:
                f.write("%s = %d\n" % (n, t[n]))
        for key in RACE_KEYS:
            with open(os.path.join(base, "plan_kits", key + ".toml"), "w", encoding="ascii", newline="\n") as f:
                f.write("# P6-08b 25.4 plans-%s: the %s kit (P6-08 14, P6-08b 12), written by p6_08_plans_reference.py "
                        "--055 fixtures.\n" % (fx, key))
                f.write("[plan_kit.%s]\n" % key)
                for n in knames:
                    f.write("%s = %d\n" % (n, kits[key][n]))
    return 0


# --- P6-08b selfcheck -------------------------------------------------------------------------------------------------
def selfcheck_055(inputs=INPUTS):
    fails = []

    def ok(c, what):
        if not c:
            fails.append(what)
    ex = example24_lines()
    for k, want in EXAMPLE24.items():
        ok(want in ex, "24 %s: want '%s', got %s" % (k, want, [x for x in ex if x.startswith(want.split(" ")[0] + " " +
                                                                                        want.split(" ")[1])]))
    ok(within((-3, 4), (0, 0), (10, 0), 10) and not within((-3, 4), (0, 0), (10, 0), 9), "within t <= 0")
    ok(within((13, 4), (0, 0), (10, 0), 10) and not within((13, 4), (0, 0), (10, 0), 9), "within t >= L2")
    ok(within((5, 3), (0, 0), (10, 0), 6) and not within((5, 3), (0, 0), (10, 0), 5), "within between")
    for R in (16, 46, 80, 140):
        ok(abs(plan_fill((0, 0), [off(R, k) for k in range(16)], R) - 974) <= 6, "2: full 16-gon fill near 974 at %d" % R)
    ok(plan_fill((0, 0), [off(46, k) for k in range(16)], 0) == 1000, "fill R 0")
    ok(len(KIT_FIELDS) == 42 and len(TUNING_FIELDS) == 100 and len(META_KEYS) == 109, "12, 13: field counts")
    ok(plans_order(dict(shipped_tuning(), centre_step_m=60, centre_max_m=48)) ==
       "plans: centre_step_m is above centre_max_m", "13: order check (B-23: unreachable inside the ranges)")
    ok(kit_problem(dict(shipped_kits()["dwarf"], tunnel=1)) != "", "B-3: tunnel 1 refused")
    ok(kit_problem(dict(shipped_kits()["dwarf"], civic_2=18)) != "", "12: civic entries distinct")
    ok(kit_problem(dict(shipped_kits()["dwarf"], lot_w=3)) != "", "12: lot_w 3 refused")
    ok(split_runs_closed_short([(3, 3), (3, 3)]) == [[(3, 3), (3, 3)]], "A2")
    path = os.path.join(inputs, "shipped-0-512.db")
    if os.path.exists(path):
        w = load_world(path)
        t, kits = tuning_for("054")
        res = derive(w, t, kits)
        kr, rows, parts = w.stored
        norm = lambda xs: [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x)  # noqa
                           for x in xs]
        ok(norm(rows) == norm(res.rows) and norm(parts) == norm(res.parts), "25.4: plans-054 equals 0.54.0")
        t, kits = tuning_for("small")
        res = derive(w, t, kits)
        inv = [x for x in invariant_failures(res) + invariant_failures_055(res) if not x.startswith("R-")]
        ok(not inv, "shipped-0-512 invariants at 0.55.0: %s" % inv[:6])
        msg = tables_problem(w, list(w.stages) + ["plans"], dict(meta_values(t, res)), res.kit_rows, res.rows,
                             res.parts, lambda: res)
        ok(msg == "", "own rows pass the reader: %s" % msg)
    else:
        fails.append("no input %s" % path)
    fails += grid_failures() if os.path.exists(GRIDS) else ["no grids file %s" % GRIDS]
    for f in fails[:60]:
        print("FAIL " + f)
    print("selfcheck 0.55.0: %d failures" % len(fails))
    return 1 if fails else 0


# --- P6-08c reader (17): load runs PL0 to PL6, verify runs PL7 ----------------------------------------------------------
def meta_tuning_056(meta):
    """PL0 A2 (17): the plans.* tuning keys of meta as integers; None when any present key is not an integer in its range
    or the order check fails (C-4: a missing key is PL6's)."""
    t = {}
    for n, lo, hi, _v in TUNING_FIELDS:
        v = meta.get("plans." + n)
        if v is None:
            continue
        try:
            iv = int(v)
        except (TypeError, ValueError):
            return None
        if str(iv) != v or not lo <= iv <= hi:
            return None
        t[n] = iv
    full = dict(shipped_tuning())
    full.update(t)
    if tuning_problem(full) or plans_order(full):
        return None
    return full


def plan_kind(w, st):
    """The plan's settlement kind: the settlement's, or for a ruin its last census row before the ruin year (7.1)."""
    if st[8] is None:
        return st[6]
    prev = [r for r in w.census if r[0] == st[0] and r[1] < st[8]]
    return prev[-1][3] if prev else st[6]


def plan_stone(w, st):
    if w.rock_rows is not None and "rock_district" in w.layers:
        n = isqrt(len(w.layers["rock_district"]))
        d = int(w.layers["rock_district"][st[2] * n + st[1]])
        return w.rock_rows[d][1] if d in w.rock_rows else 0
    return 0


def tables_problem_056(w, stages, meta, kit_rows, rows, parts, recompute, verify=False):
    """P6-08c 17: `PlanIndex::load` (PL0 to PL6) and, with verify, `PlanIndex::verify` (PL7) after it."""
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
    if getattr(w, "E_tables", None) is not None and w.E != w.E_tables:   # PL0 (A4; B-16)
        return P + "end year differs"
    t = meta_tuning_056(meta)   # PL0 A2
    if t is None:
        return P + "meta differs"
    # PL1
    S = [st[0] for st in w.settlements if st[4] <= w.E and (st[8] is None or st[4] < st[8])]
    for i, r in enumerate(rows):
        if r[0] != i + 1 or r[1] != 4 or i >= len(S) or r[2] != S[i]:
            return P + "p%d is out of place" % r[0]
    if len(rows) != len(S):
        return P + "p%d is out of place" % (len(rows) + 1)
    # PL2 (C-7: decay and stone from the meta tuning, the history and the rock layer, without recomputing a plan)
    st_by = {st[0]: st for st in w.settlements}
    races = {r[0] for r in w.races}
    kit_by = {kr[0]: kit_dict_of_row(kr) for kr in kit_rows if len(kr) == 46}   # r4 PL2: form (a short row is PL6's)
    byplan0 = {}
    for pt in parts:
        byplan0.setdefault(pt[0], []).append(pt)
    for r in rows:
        st = st_by[r[2]]
        standing = st[8] is None
        Y = w.E if standing else st[8] - 1
        bad = len(r) != 24 or r[8] != 1000 or not 0 <= r[12] <= 15 or r[13] not in (0, 1) or r[5] != Y or \
            r[3] not in races or r[4] not in races or not 0 <= r[15] <= 6
        bad = bad or (standing and (r[14] != 0 or r[15] != 0)) or (not standing and (r[14] < 1 or r[15] != st[9]))
        if not bad and not standing:
            bad = r[14] != decay_band(t, w.E - st[8])
        if not bad:
            bad = r[16] != plan_stone(w, st)
        if not bad:   # [C] veil
            bad = r[20] < 0 or r[21] < r[20] or (r[14] > 0 and (r[20] or r[21])) or (r[20] == 0 and r[21] != 0)
        if not bad:   # r4 form in 0..2
            bad = not 0 <= r[22] <= 2
        if bad:
            return P + "p%d has a bad value" % r[0]
        kf = kit_by.get(r[3])
        if kf is not None and r[22] > 0 and (kf.get("gate_only_mm", 0) == 0 or kf["above"] >= 1000):
            return P + "p%d form differs" % r[0]
        if r[22] == 2 and any(pt[2] in (3, 15) for pt in byplan0.get(r[0], [])):
            return P + "p%d gate-only plan has a wall" % r[0]
    for r in rows:   # r5 PL2: sliver (a footprint PL3 cannot read is left to it)
        ps = byplan0.get(r[0], [])
        ok = 0 <= r[23] <= 5 and (ps or r[23] == 0)
        if ok and 1 <= r[23] <= 4:
            lim = max(t["sliver_move_max_m"], t["centre_max_m"], 48) + 1   # R-15
            ok = r[9] * r[9] + r[10] * r[10] <= lim * lim
        if ok and ps and ps[0][2] == 1:
            V = decode_points(ps[0][7])
            if V is not None and len(V) == 16:
                kd = plan_kind(w, st_by[r[2]])
                m = sliver_measure(V, (r[9], r[10]), r[11], t["sliver_across_" + KINDS[kd - 1]],
                                   t["sliver_fill_permille"])
                ok = m[3] == (r[23] != 5)
        if not ok:
            return P + "p%d sliver differs" % r[0]
    # PL3, PL4
    lim = 2 * t["r_max_city"] + 256
    uses = {1: (0,), 2: (0,), 3: (1, 2, 3, 4), 4: (1, 2, 3), 5: (1, 2, 3, 4, 5, 6, 7, 8), 6: (1, 2, 3, 4, 8),
            7: tuple(range(10, 33)), 8: (1, 2, 3, 5, 6, 7, 8), 9: (0,), 10: (0,), 11: (1, 2, 3),
            12: tuple(range(1, t["lot_run_max"] + 1)), 13: (1,), 15: (1, 2)}
    byplan = {}
    for pt in parts:
        byplan.setdefault(pt[0], []).append(pt)
    for r in rows:
        ps = byplan.get(r[0], [])
        for i, pt in enumerate(ps):
            k = pt[2]
            ok = pt[1] == i + 1 and 1 <= k <= 15 and (pt[3] >= 1 if k == 14 else pt[3] in uses.get(k, ())) and \
                ((pt[5] > 0) if (3 <= k <= 6 or k in (11, 14)) else (pt[5] in (0, 1) if k == 12 else pt[5] == 0))
            pts = decode_points(pt[7]) if ok else None
            if pts is None:
                ok = False
            else:
                n = len(pts)
                if k in (1, 2):
                    ok = n == 16
                elif k in (7, 12, 15):
                    ok = n == 4
                elif k == 8:
                    ok = n >= 3
                elif k in (4, 6, 9, 10, 11):
                    ok = n == 2
                elif k == 13:
                    ok = len(set(pts)) >= 3
                elif k == 14:
                    ok = n >= 1
                else:
                    ok = n >= 2
                ok = ok and all(abs(u) <= lim and abs(v) <= lim for u, v in pts)
                if ok and k == 5 and pt[3] == 8:   # r5: two points ending at (0, 0), sliver 1..4, one per plan
                    ok = n == 2 and pts[1] == (0, 0) and 1 <= r[23] <= 4 and \
                        sum(1 for q in ps[:i] if q[2] == 5 and q[3] == 8) == 0
            if not ok:
                return P + "p%d part %d is malformed" % (r[0], pt[1] if pt[1] == i + 1 else i + 1)
        if ps and (ps[0][2] != 1 or any(pt[2] == 1 for pt in ps[1:])):
            return P + "p%d has no footprint" % r[0]
    # PL5 (A3: every ref is tested against 1..(parts of the plan) before it is used as an index)
    road_ids = {rd[0]: rd for rd in w.roads}
    site_ids = {s_[0]: s_ for s_ in w.sites}
    civ_ids = {c[0] for c in w.civs}
    fac_ids = {f_[0] for f_ in getattr(w, "factions", [])}
    kit_great = {kr[0]: kr[41] for kr in kit_rows if len(kr) == 46}
    for r in rows:
        ps = byplan.get(r[0], [])
        npart = len(ps)
        gh_max = t["guild_halls_max_" + KINDS[plan_kind(w, st_by[r[2]]) - 1]]
        gh_seen = set()
        chap = {a_ for a_, b_, _s, _u in getattr(w, "chapters", []) if b_ == r[2]}

        def part(ref):
            return ps[ref - 1] if 1 <= ref <= npart else None

        def site_is(ref, kind, here=False):
            s_ = site_ids.get(ref)
            return s_ is not None and s_[1] == kind and (not here or s_[4] == r[2])
        for pt in ps:
            k, u, ref = pt[2], pt[3], pt[6]
            good = True
            if k == 4:
                good = ref == 0 if u == 3 else (ref in road_ids or site_is(ref, 10))
            elif k == 5:
                if u == 1:
                    good = ref == 0 or ref in road_ids or site_is(ref, 10)
                elif u == 4:
                    good = site_is(ref, 10)
                elif u == 8:   # r5: 0, or a road or harbour of the plan's settlement
                    rd = road_ids.get(ref)
                    good = ref == 0 or (rd is not None and r[2] in (rd[3], rd[4])) or site_is(ref, 10, here=True)
                elif u == 6:
                    good = part(ref) is not None and part(ref)[2] == 7
                else:
                    good = ref == 0
            elif k == 6:
                good = part(ref) is not None and part(ref)[2] == 5 and part(ref)[3] == u   # P6-08 9.3: use the street's use
            elif k == 7:
                if u <= 16:
                    good = {10: ref == 0, 11: ref in civ_ids, 12: site_is(ref, 6), 13: site_is(ref, 8),
                            14: site_is(ref, 9), 15: site_is(ref, 4),
                            16: any(d[0] == ref and d[1] == 13 for d in w.dsites)}[u]
                elif u <= 23:
                    good = ref == 0
                elif u in (24, 25, 26, 28):
                    good = site_is(ref, {24: 5, 25: 7, 26: 10, 28: 3}[u], here=True)
                elif u == 27:
                    good = ref in civ_ids
                elif u == 29:
                    good = ref in fac_ids and ref in chap
                elif u == 32:   # r4: 1..guild_halls_max_<kind>, each at most once per plan
                    good = 1 <= ref <= gh_max and ref not in gh_seen
                    gh_seen.add(ref)
                else:   # 30, r4 31: the founder kit's `great` (>= 1)
                    good = ref >= 1 and ref == kit_great.get(r[3], -1)
            elif k == 9:
                good = site_is(ref, 10)
            elif k == 10:
                good = ref in road_ids and road_ids[ref][7] == 4
            elif k == 11:
                good = ref == 0 if u == 3 else (part(ref) is not None and part(ref)[2] == 7)
            elif k == 12:
                q = part(ref)
                good = q is not None and ((q[2] == 5 and q[3] in (1, 2, 3, 5, 7)) or (q[2] == 11 and q[3] == 3))
            elif k == 13:
                good = ref != 0
            elif k == 15:
                q = part(ref)
                good = q is not None and q[2] == (3 if u == 1 else 4)
            else:
                good = ref == 0
            if not good:
                return P + "p%d part %d names a bad ref" % (r[0], pt[1])
    # PL6
    rkey = dict(w.races)
    for kr in kit_rows:
        k = {"size": kr[2]}
        good = rkey.get(kr[0]) == kr[1] and isinstance(kr[3], (bytes, bytearray)) and len(kr[3]) == 32
        good = good and len(kr) == 46 and isinstance(kr[22], (bytes, bytearray)) and len(kr[22]) == 12
        if good:
            k.update({"ray_%d" % i: v for i, v in enumerate(struct.unpack("<16H", kr[3]))})
            k.update(kit_dict_of_row(kr))
            good = kit_problem(k) == ""
        if not good:
            return P + "kit %d differs" % kr[0]
    if any(("plans." + n) not in meta for n in TUNING_NAMES + COUNTERS):
        return P + "meta differs"
    for n in TUNING_NAMES:
        if meta["plans." + n] != str(t[n]):
            return P + "meta differs"
    # C-5: of the counters, load compares only `plans.empty` (the plans with no parts); the rest need the recomputation
    if meta["plans.empty"] != str(sum(1 for r in rows if not byplan.get(r[0]))):
        return P + "meta differs"
    if meta["plans.gate_only"] != str(sum(1 for r in rows if r[22] == 2)):   # r4 PL6
        return P + "meta differs"
    for v, name in enumerate(("sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced", "sliver_failed"), 1):
        if meta["plans." + name] != str(sum(1 for r in rows if r[23] == v)):   # r5 PL6
            return P + "meta differs"
    if not verify:
        return ""
    # PL7 (verify)
    ref_res = recompute()
    if ref_res is None:
        return P + "meta differs"
    for k_, v in meta_values(ref_res.ctx.t, ref_res):
        if meta.get(k_) != v:
            return P + "meta differs"
    for r in rows:
        want = ref_res.rows[r[0] - 1]
        mine = [tuple(pt) for pt in parts if pt[0] == r[0]]
        theirs = [tuple(pt) for pt in ref_res.parts if pt[0] == r[0]]
        if tuple(r) != tuple(want) or mine != theirs:
            return P + "p%d differs from the rules" % r[0]
    return ""


# --- P6-08c invariants 16 to 23 (22) ----------------------------------------------------------------------------------
def dry_quad(g, O, cs):
    x0, x1 = min(c[0] for c in cs), max(c[0] for c in cs)
    y0, y1 = min(c[1] for c in cs), max(c[1] for c in cs)
    XX, YY = np.meshgrid(np.arange(x0, x1 + 1, dtype=np.int64), np.arange(y0, y1 + 1, dtype=np.int64))
    m = in_quad3(cs, XX, YY)
    return not (m.any() and g.wet(O[0] + XX[m], O[1] + YY[m]).any())


def invariant_failures_056(res):
    f = []
    ctx = res.ctx
    g, t = ctx.ground, ctx.t
    front = ABS(t, "frontage") == 1
    missing_dw, missing_great, missing_gov, gh_short, shop_short, form2 = 0, 0, 0, 0, 0, 0
    for pl in res.plans:
        pid, p = pl.row[0], pl.p
        kW, kF = kit_of(ctx, p.W), kit_of(ctx, p.F)
        # 17 (r4): the stored form
        form_kit = KABS(kF, "gate_only_mm") > 0 and kF["above"] < 1000
        if pl.row[22] not in ((1, 2) if (form_kit and not pl.empty) else (0,)):
            f.append("17: p%d form %d" % (pid, pl.row[22]))
        form2 += int(pl.row[22] == 2)
        # 16
        vw = KABS(kW, "veil_m") if (pl.row[14] == 0 and not pl.empty) else 0
        want = (vw, max(vw, KABS(kW, "veil_welcome_m")) if vw > 0 else 0)
        if (pl.row[20], pl.row[21]) != want:
            f.append("16: p%d veil %d %d, want %d %d" % (pid, pl.row[20], pl.row[21], want[0], want[1]))
        if pl.empty:
            continue
        O, C, V, Wr = p.O, pl.C, pl.V, pl.Wr
        parts = pl.parts
        kn = KINDS[p.kind - 1]
        walls = [pt for pt in parts if pt[0] == 3]
        # 17
        if pl.row[22] == 2 and any(pt[0] in (3, 15) for pt in parts):
            f.append("17: p%d mountain plan with a wall or tower" % pid)
        f += sliver_invariants(ctx, pl)
        if getattr(pl, "gate_only", 0):
            if walls:
                f.append("17: p%d gate-only with a wall" % pid)
            if any(x > KABS(kF, "gate_only_m") for x in pl.b):
                f.append("17: p%d gate-only build ring beyond gate_only_m" % pid)
        # 18
        for i, pt in enumerate(parts):
            below_row = pt[0] == 12 and 1 <= pt[4] <= len(parts) and parts[pt[4] - 1][0] == 11
            if pt[0] == 15 or below_row or pt[0] == 12 or (front and pt[0] == 7):
                if not dry_quad(g, O, pt[5]):
                    f.append("18: p%d part %d (kind %d) has a wet metre" % (pid, i + 1, pt[0]))
        # 19
        # integration: the burial ground is a surface plot by rule (R-20), never a hall below (as the C++ check)
        bel = [pt for pt in parts if pt[0] == 7 and pt[1] != 16 and not all(inside1(Wr, C, c) for c in pt[5])]
        for i, pt in enumerate(parts):
            if pt[0] == 11 and pt[1] == 3:
                A, E_ = pt[5]
                ks = [k for k in range(16) if Wr[k] == A]   # C-12: the end is a sample of (W_k, C + off(e_k, k))
                if not ks or not any(E_ in samples([A, add(C, off(((pl.r[k] - 2) // 2) * 2, k))])[0] for k in ks):
                    f.append("19: p%d gallery %d does not run out along a ray from W_k" % (pid, i + 1))
                for q in samples(pt[5])[0]:
                    X1, Y1 = np.array([q[0]]), np.array([q[1]])
                    if (not inside1(V, C, q) and not near_boundary(V, q)) or bool(g.open_water(O[0] + X1, O[1] + Y1)[0]) \
                            or any(strictly_in_arr(b_[5], X1, Y1)[0] for b_ in bel):
                        f.append("19: p%d gallery %d sample %d,%d out, wet or in a hall" % (pid, i + 1, q[0], q[1]))
                        break
        # 20
        tws = [(i, pt) for i, pt in enumerate(parts) if pt[0] == 15]
        if tws and not walls:
            f.append("20: p%d towers with no wall" % pid)
        streets = [pt for pt in parts if pt[0] == 5]
        for i, pt in tws:   # r4 L-C1: every metre point inside the map (dry is 18); corners may leave the footprint
            x0, x1 = min(c[0] for c in pt[5]), max(c[0] for c in pt[5])
            y0, y1 = min(c[1] for c in pt[5]), max(c[1] for c in pt[5])
            XX, YY = np.meshgrid(np.arange(x0, x1 + 1, dtype=np.int64), np.arange(y0, y1 + 1, dtype=np.int64))
            mq = in_quad3(pt[5], XX, YY)
            if mq.any() and not g.in_map(O[0] + XX[mq], O[1] + YY[mq]).all():
                f.append("20: p%d tower %d leaves the map" % (pid, i + 1))
            if not _clear(pt[5], streets):
                f.append("20: p%d tower %d crossed by a street" % (pid, i + 1))
        if len(tws) >= 2:
            M2 = (max(pl.r) + 8) // 2
            ii = np.arange(-M2, M2 + 1, dtype=np.int64)
            JJ, II = np.meshgrid(ii, ii, indexing="ij")
            RX, RY = C[0] + 2 * II, C[1] + 2 * JJ
            cnt = np.zeros(RX.shape, dtype=np.int64)
            for i, pt in tws:
                cnt += strictly_in_arr(pt[5], RX, RY)
            if (cnt >= 2).any():
                f.append("20: p%d towers overlap" % pid)
        # 21
        if ABS(t, "dwelling_floor") == 1 and 2 <= p.kind <= 5 and (KABS(kF, "lot_w") > 0 or KABS(kF, "trunk_gap_m") > 0):
            dw = sum(pt[1] for pt in parts if pt[0] == 12) + sum(len(pt[5]) for pt in parts if pt[0] == 14)
            if dw == 0:
                missing_dw += 1
        # 22 (r4): the governing building is a seat or an old seat
        uses = [pt[1] for pt in parts if pt[0] == 7]
        govb = 11 in uses or 27 in uses
        g_code = KABS(kF, "great")
        great_k = ABS(t, "great_" + kn) == 1 and g_code > 0
        gov_k = ABS(t, "gov_" + kn) == 1 and ABS(t, "great_" + kn) == 0 and g_code > 0
        if great_k and not govb and 30 not in uses:
            missing_great += 1
        if uses.count(30) > 1 or (30 in uses and (not great_k or govb)):
            f.append("22: p%d great building on a plan that may not have one" % pid)
        for pt in parts:
            if pt[0] == 7 and pt[1] == 30 and pt[4] != g_code:
                f.append("22: p%d great building with ref %d" % (pid, pt[4]))
        # 24 (r4) governing house
        if gov_k and not govb and 31 not in uses:
            missing_gov += 1
        if uses.count(31) > 1 or (31 in uses and (not gov_k or govb)):
            f.append("24: p%d governing house on a plan that may not have one" % pid)
        if 30 in uses and 31 in uses:
            f.append("24: p%d both a great building and a governing house" % pid)
        for pt in parts:
            if pt[0] == 7 and pt[1] == 31 and pt[4] != g_code:
                f.append("24: p%d governing house with ref %d" % (pid, pt[4]))
        # 25 (r4) guild halls
        n_g = n_guild_halls(KABS(kF, "guild_halls"), ABS(t, "guild_halls_" + kn), ABS(t, "guild_halls_max_" + kn), p.pop,
                            ABS(t, "guild_hall_pop"))
        gh = [pt[4] for pt in parts if pt[0] == 7 and pt[1] == 32]
        if len(set(gh)) != len(gh) or any(not 1 <= x <= n_g for x in gh):
            f.append("25: p%d guild hall refs %s, n_g %d" % (pid, gh, n_g))
        gh_short += n_g - len(gh)
        # 26 (r4) shop rows
        rows_ = [(i, pt) for i, pt in enumerate(parts) if pt[0] == 12]
        f_sh = ABS(t, "shops_" + kn)
        applies = KABS(kF, "shops") == 1 and ABS(t, "shop_m") > 0 and f_sh >= 1
        if not applies:
            if any(pt[3] != 0 for _i, pt in rows_):
                f.append("26: p%d shop row where 10.15 does not apply" % pid)
        else:
            sqp = [pt for pt in parts if pt[0] == 7 and pt[1] == 10]
            sq_ = sqp[0][5] if sqp else None
            Cq = (rnd(sq_[0][0] + sq_[2][0], 2), rnd(sq_[0][1] + sq_[2][1], 2)) if sq_ is not None else C
            shm = ABS(t, "shop_m")
            place, rest = [], []
            for pos, (i, pt) in enumerate(rows_):
                rp = parts[pt[4] - 1]
                Mf = (rnd(pt[5][0][0] + pt[5][1][0], 2), rnd(pt[5][0][1] + pt[5][1][1], 2))
                d2 = norm2(sub(Mf, Cq))
                mg = (rp[0] == 5 and rp[1] == 1) or (rp[0] == 11 and rp[1] == 3)
                if (rp[0] == 5 and sq_ is not None and fronts_square(pt[5], sq_, ABS(t, "front_m"))) or (mg and d2 <= shm * shm):
                    place.append(i)
                else:
                    rest.append(((0 if mg else 1, d2, pos), i))
            rest.sort()
            want = set(place) | {i for _k, i in rest[:max(0, f_sh - len(place))]}
            got = {i for i, pt in rows_ if pt[3] == 1}
            if got != want:
                f.append("26: p%d shop rows %s, want %s" % (pid, sorted(got), sorted(want)))
            if len(want) < f_sh:
                shop_short += 1
        # 23
        for i, pt in enumerate(parts):
            if pt[0] == 5 and pt[1] == 7:
                if len(set(pt[5])) < 2:
                    f.append("23: p%d arc %d has fewer than 2 points" % (pid, i + 1))
                S = samples(pt[5])[0]
                X, Y = np.array([q[0] for q in S]), np.array([q[1] for q in S])
                if not inside_arr(Wr, C, X, Y).all() or g.wet(O[0] + X, O[1] + Y).any():
                    f.append("23: p%d arc %d leaves the built ground or is wet" % (pid, i + 1))
    c = res.counters
    if missing_dw != c.get("dwelling_missed", 0):
        f.append("21: %d plans without a dwelling, dwelling_missed %d" % (missing_dw, c.get("dwelling_missed", 0)))
    if missing_great != c.get("great_missed", 0):
        f.append("22: %d plans without a great building, great_missed %d" % (missing_great, c.get("great_missed", 0)))
    if missing_gov != c.get("gov_missed", 0):
        f.append("24: %d plans without a governing house, gov_missed %d" % (missing_gov, c.get("gov_missed", 0)))
    if gh_short != c.get("guild_hall_unplaced", 0):
        f.append("25: guild halls short %d, guild_hall_unplaced %d" % (gh_short, c.get("guild_hall_unplaced", 0)))
    if shop_short != c.get("shop_missed", 0):
        f.append("26: plans short of shop rows %d, shop_missed %d" % (shop_short, c.get("shop_missed", 0)))
    if form2 != c.get("gate_only", 0):
        f.append("17: form-2 plans %d, gate_only %d" % (form2, c.get("gate_only", 0)))
    return f


def sliver_invariants(ctx, pl):
    """r5: invariant 15 half (ii), 28 (the test) and 29 (the link) for one non-empty plan."""
    f = []
    t, g, p = ctx.t, ctx.ground, pl.p
    pid, sv = pl.row[0], pl.row[23]
    C, V, Wr = pl.C, pl.V, pl.Wr
    O = p.O
    parts = pl.parts
    if not 0 <= sv <= 5:
        f.append("28: p%d sliver %d" % (pid, sv))
    if sliver_test(p, t, C, V)[3] == (sv == 5):
        f.append("28: p%d sliver %d and the test %s" % (pid, sv, "passes" if sv == 5 else "fails"))
    anchor_in = inside1(V, C, (0, 0)) or near_boundary(V, (0, 0))
    links = [i for i, pt in enumerate(parts) if pt[0] == 5 and pt[1] == 8]
    if 1 <= sv <= 4:   # 15 (ii); the bound as read in R-15 (off(r, k) may lie up to 1 m beyond r)
        lim = max(ABS(t, "sliver_move_max_m"), ABS(t, "centre_max_m"), 48) + 1
        if not inside1(V, C, C):
            f.append("15: p%d C outside its footprint" % pid)
        if norm2(C) > lim * lim:
            f.append("15: p%d moved %d m" % (pid, isqrt(norm2(C))))
        if region_of(ctx, O[0] + C[0], O[1] + C[1]) != region_of(ctx, O[0], O[1]):
            f.append("15: p%d C in another region" % pid)
        if not anchor_in and not links:
            f.append("15: p%d anchor off its footprint with no link" % pid)
    want = 1 if (1 <= sv <= 4 and not anchor_in) else 0
    if len(links) != want:   # 29
        f.append("29: p%d links %d, want %d" % (pid, len(links), want))
    for i in links:
        pts = parts[i][5]
        gates = [pt for pt in parts if pt[0] == 4]
        mids = {(rnd(q[5][0][0] + q[5][1][0], 2), rnd(q[5][0][1] + q[5][1][1], 2)): q[4] for q in gates}
        if len(pts) != 2 or pts[1] != (0, 0) or pts[0] not in mids or mids[pts[0]] != parts[i][4]:
            f.append("29: p%d link %d malformed" % (pid, i + 1))
            continue
        G = pts[0]
        S = samples(pts)[0]
        X = np.array([q[0] for q in S], dtype=np.int64)
        Y = np.array([q[1] for q in S], dtype=np.int64)
        if g.open_water(O[0] + X, O[1] + Y).any():
            f.append("29: p%d link on open water" % pid)
        if ((4 * ((X - G[0]) ** 2 + (Y - G[1]) ** 2) > 36) & inside_arr(Wr, C, X, Y)).any():
            f.append("29: p%d link crosses the town" % pid)
    return f


# --- P6-08c report v15 (19) --------------------------------------------------------------------------------------------
def dwellings_of(ps):
    """10.10 on stored part tuples (plan, seq, kind, use, race, width, ref, blob)."""
    return sum(pt[3] for pt in ps if pt[2] == 12) + sum(len(decode_points(pt[7])) for pt in ps if pt[2] == 14)


def plans_lines_v15(res, rows, parts, kinds_at):
    c = res.counters
    cnt = lambda k, u=None: sum(1 for pt in parts if pt[2] == k and (u is None or pt[3] == u))  # noqa: E731
    byplan = {}
    for pt in parts:
        byplan.setdefault(pt[0], []).append(pt)
    below = 0
    for pid, ps in byplan.items():
        seqs = {pt[1]: pt for pt in ps}
        below += sum(pt[3] for pt in ps if pt[2] == 12 and pt[6] in seqs and seqs[pt[6]][2] == 11)
    town = sorted(dwellings_of(byplan.get(r[0], [])) for r in rows if r[14] == 0 and kinds_at[r[0]] == 3)
    return ["terraces = %d" % cnt(13), "trunks = %d" % sum(len(decode_points(pt[7])) for pt in parts if pt[2] == 14),
            "towers = %d" % cnt(15), "arcs = %d" % cnt(5, 7), "galleries = %d" % cnt(11, 3),
            "lots_below = %d" % below, "dwellings_p50_town = %d" % (town[(len(town) - 1) // 2] if town else 0),
            "gate_only = %d" % c["gate_only"], "needle_capped = %d" % c["needle_capped"],
            "great_missed = %d" % c["great_missed"], "dwelling_missed = %d" % c["dwelling_missed"],
            "veiled = %d" % sum(1 for r in rows if r[20] > 0),
            "landmarks_more = %s" % "/".join(str(cnt(7, u)) for u in range(24, 31))] + plans_lines_r4(res, rows, parts,
                                                                                                         kinds_at)


def plans_lines_r4(res, rows, parts, kinds_at):
    """r4 19: ten lines after `landmarks_more`."""
    c = res.counters
    cnt = lambda k, u=None: sum(1 for pt in parts if pt[2] == k and (u is None or pt[3] == u))  # noqa: E731
    sf = [r for r in rows if r[14] == 0 and 3 <= kinds_at[r[0]] <= 5 and r[22] > 0]
    return ["hill = %d" % sum(1 for r in rows if r[22] == 1), "mountain = %d" % sum(1 for r in rows if r[22] == 2),
            "mountain_p_standing = %d" % (sum(1 for r in sf if r[22] == 2) * 1000 // len(sf) if sf else 0),
            "governing = %d" % cnt(7, 31), "gov_missed = %d" % c["gov_missed"], "guild_halls = %d" % cnt(7, 32),
            "guild_hall_unplaced = %d" % c["guild_hall_unplaced"],
            "shop_rows = %d" % sum(1 for pt in parts if pt[2] == 12 and pt[5] == 1),
            "shops = %d" % sum(pt[3] for pt in parts if pt[2] == 12 and pt[5] == 1), "shop_missed = %d" % c["shop_missed"],
            "needle_undone = %d" % c["needle_undone"]] + plans_lines_r5(res, rows, parts)   # L-C10


def plans_lines_r5(res, rows, parts):
    """r5 19: eight lines at the end of [plans]."""
    c = res.counters
    moved = [isqrt(r[9] * r[9] + r[10] * r[10]) for r in rows if 1 <= r[23] <= 4]
    return ["%s = %d" % (k, c[k]) for k in ("sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced",
                                            "sliver_failed")] + \
        ["links = %d" % sum(1 for pt in parts if pt[2] == 5 and pt[3] == 8),
         "moved_far = %d" % sum(1 for r in rows if r[9] * r[9] + r[10] * r[10] > 6400),
         "moved_max = %d" % (max(moved) if moved else 0)]


# --- P6-08c vectors and the 24.1 example ------------------------------------------------------------------------------
def court_a_s(P, R, m2k, above, cmax):
    if above >= 1000 or m2k == 0:
        return above
    Rc = isqrt(P * m2k // 3142)
    return min(max(Rc * 1000 // max(R, 1), above), cmax)


def band_of(S, C, n, R, sqf):
    if n == 0 or sqf:
        return 0
    return 1 if norm2(sub(S, C)) * 10 ** 6 <= (n * R) ** 2 else 2


def needle_cap(r_k, permille, floor_m):
    m_ = sorted(r_k)[7]
    cap = max(m_ * permille // 1000, floor_m) // 2 * 2
    return cap, [min(x, cap) for x in r_k]


def vary_sizes(x, lw, ld, v):
    m_ = 2 * v + 1
    return max(4, lw + x % m_ - v), max(4, ld + (x // m_) % m_ - v)


def vector_lines_056():
    L = []
    for P_, R, m2k, above, cmax in ((5770, 50, 340, 300, 700), (100, 50, 340, 300, 700), (200000, 50, 340, 300, 700),
                                    (5770, 0, 340, 300, 700), (5770, 50, 0, 300, 700), (4000, 40, 340, 300, 700),
                                    (0, 30, 340, 300, 700), (5770, 50, 340, 1000, 950)):
        a_s = court_a_s(P_, R, m2k, above, cmax)
        L.append("court P %d R %d m2k %d above %d max %d a_s %d b52 %d" % (
            P_, R, m2k, above, cmax, a_s, (52 * a_s // 1000) // 2 * 2 - 4))
    for S, n, R, sqf in (((0, 0), 400, 50, False), ((20, 0), 400, 50, False), ((21, 0), 400, 50, False),
                         ((12, 16), 400, 50, False), ((30, 0), 400, 50, True), ((30, 0), 0, 50, False),
                         ((14, 15), 400, 50, False), ((0, 40), 1000, 40, False), ((0, 41), 1000, 40, False)):
        L.append("band %d,%d n %d R %d square %d band %d" % (S + (n, R, int(sqf), band_of(S, (0, 0), n, R, sqf))))
    for G, Cc, k0 in (((30, -40), (0, 0), 0), ((40, 0), (0, 0), 0), ((30, 30), (0, 0), 0), ((-25, 10), (0, 0), 4),
                      ((17, -33), (2, 1), 2), ((0, 0), (0, 0), 0), ((0, -24), (0, 0), 0)):
        pts = l_street(G, Cc, k0)
        a1, a2 = l_street_a2(G, Cc, k0)
        L.append("lstreet G %d,%d C %d,%d k0 %d a1 %d a2 %d pts %s" % (G + Cc + (k0, a1, a2, ";".join("%d,%d" % q
                                                                                                  for q in pts))))
    for r_k, pm, fl in (([40] * 8 + [6] * 8, 2500, 16), ([100, 12, 12, 10, 8, 8, 6, 6, 6, 6, 8, 8, 10, 12, 12, 14], 2500, 16),
                        ([30] * 16, 2500, 16), ([4] * 16, 2500, 16), ([60, 2] * 8, 1000, 4)):
        cap, out = needle_cap(r_k, pm, fl)
        L.append("needle %s permille %d floor %d cap %d r %s" % (",".join(map(str, r_k)), pm, fl, cap,
                                                                 ",".join(map(str, out))))
    K_lot = core.stream_key(0, "derive.plans.lot")
    K_trunk = core.stream_key(0, "derive.plans.trunk")
    for s_, p_, c_, side in ((1, 0, 0, 0), (1, 0, 0, 1), (7, 3, 2, 1), (34, 4096, 0, 0), (34, 4097, 0, 1), (250, 12, 5, 0)):
        x = draw(K_lot, s_, p_, c_, side)
        L.append("lot_draw seed 0 s %d p %d c %d side %d x %d elf %d,%d human %d,%d" % (
            (s_, p_, c_, side, x) + vary_sizes(x, 8, 12, 3) + vary_sizes(x, 6, 12, 2)))
    for s_, j, ip in ((1, 1, 0), (1, 1, 15), (1, 3, 31), (91, 2, 7), (300, 4, 20)):
        x = draw(K_trunk, s_, j, ip, 0)
        L.append("trunk_draw seed 0 s %d j %d i %d x %d mod %d kept700 %d" % (s_, j, ip, x, x % 1000, int(x % 1000 < 700)))
    for code in range(0, 8):
        L.append("great_word %d %s" % (code, great_word(code) or "-"))
    for code in range(0, 8):   # r4
        L.append("gov_word %d %s" % (code, gov_word(code) or "-"))
    for fm_ in range(0, 4):
        L.append("form_word %d %s" % (fm_, form_word(fm_) or "-"))
    st = shipped_tuning()
    for kn in KINDS:   # r4 10.14 n_g with the shipped tuning, kit guild_halls 1 and 0
        for P_ in (0, 2999, 3000, 5999, 6000, 9000, 100000):
            L.append("guild_halls %s P %d n_g %d kit0 %d" % (
                kn, P_, n_guild_halls(1, st["guild_halls_" + kn], st["guild_halls_max_" + kn], P_, st["guild_hall_pop"]),
                n_guild_halls(0, st["guild_halls_" + kn], st["guild_halls_max_" + kn], P_, st["guild_hall_pop"])))
    for Mf, Cq, shm in (((24, 32), (0, 0), 40), ((24, 33), (0, 0), 40), ((0, 0), (0, 0), 40), ((-40, 0), (0, 0), 40),
                        ((-41, 0), (0, 0), 40), ((10, 10), (3, -5), 1), ((50, 0), (10, 0), 40)):
        L.append("shop_s2 M %d,%d Cq %d,%d shop_m %d d2 %d s2 %d" % (Mf + Cq + (shm, norm2(sub(Mf, Cq)),
                                                                           int(norm2(sub(Mf, Cq)) <= shm * shm))))
    for c0, c2 in (((10, 10), (20, 20)), ((-7, 3), (6, -8)), ((-1, -1), (0, 0)), ((5, 5), (-6, -6))):
        L.append("square_centre c0 %d,%d c2 %d,%d Cq %d,%d" % (c0 + c2 + (rnd(c0[0] + c2[0], 2), rnd(c0[1] + c2[1], 2))))
    for key in RACE_KEYS:
        L.append("kit_c %s %s" % (key, " ".join(str(v) for v in kit_columns_056(shipped_kits()[key]))))
    # r5 10.16: plan_sliver_test on footprints about C = (0, 0) (24.2: rays 16 and 30 of a town with R 50), the bounds
    # of fill and across, need capped at R, all fields 0; and the candidate list
    for name, rays, R, acr, fmin in (("r16", [16] * 16, 50, 40, 250), ("r30", [30] * 16, 50, 40, 250),
                                     ("r30_fill349", [30] * 16, 50, 40, 349), ("r30_fill350", [30] * 16, 50, 40, 350),
                                     ("r30_across59", [30] * 16, 59, 59, 0), ("r30_across60", [30] * 16, 60, 60, 0),
                                     ("need_cap", [12] * 16, 20, 64, 0), ("need_cap_r21", [12] * 16, 21, 64, 0),
                                     ("off", [2, 0] * 8, 50, 0, 0), ("thin", [40, 40, 4, 4, 4, 4, 4, 4] * 2, 50, 40, 250)):
        V = [off(rays[k], k) for k in range(16)]
        fl, ac, nd, ok = sliver_measure(V, (0, 0), R, acr, fmin)
        L.append("sliver_test %s c 0 0 r %d across %d fill_min %d v %s -> %d %d %d %d" % (
            name, R, acr, fmin, ";".join("%d,%d" % q for q in V), fl, ac, nd, int(ok)))
    for st, mv in ((16, 240), (16, 0), (4, 400), (32, 48), (16, 48)):
        cl = sliver_candidates({"centre_step_m": st, "sliver_move_max_m": mv}, (0, 0))
        cl8 = sliver_candidates({"centre_step_m": st, "sliver_move_max_m": mv}, off(16, 0))
        L.append("sliver_candidates step %d move %d count %d first %s last %d,%d count_c1_on_ring %d" % (
            st, mv, len(cl), ";".join("%d,%d" % q for q in cl[:4]), cl[-1][0], cl[-1][1], len(cl8)))
    return L


def example24c_lines():
    """P6-08c 24.1, every stated number recomputed."""
    a_s = court_a_s(5770, 50, 340, 300, 700)
    Rc = isqrt(5770 * 340 // 3142)
    b = (52 * a_s // 1000) // 2 * 2 - 4
    b055 = (52 * 300 // 1000) // 2 * 2 - 4
    lw, ld = vary_sizes(1000003, 8, 12, 3)
    pts = l_street((30, -40), (0, 0), 0)
    a1, a2 = l_street_a2((30, -40), (0, 0), 0)
    dots = [(-30) * DX[a] + 40 * DY[a] for a in (0, 4, 8, 12)]
    return ["example24c court Rc %d a_s %d b %d b055 %d" % (Rc, a_s, b, b055),
            "example24c vary lw %d ld %d" % (lw, ld),
            "example24c lstreet dots %s a1 %d a2 %d L1 %d pts %s" % (",".join(map(str, dots)), a1, a2, rnd(40960, 1024),
                                                                  ";".join("%d,%d" % q for q in pts))]


EXAMPLE24C = {
    "court": "example24c court Rc 24 a_s 480 b 20 b055 10",
    "vary": "example24c vary lw 9 ld 10",
    "lstreet": "example24c lstreet dots -40960,-30720,40960,30720 a1 8 a2 12 L1 40 pts 30,-40;30,0;0,0",
}


# --- P6-08c reader corruptions (17, 25.6) -----------------------------------------------------------------------------
def corruptions_056(w, res):
    """(name, world, stages, meta, kit rows, rows, parts): models whose first load and verify errors the golden records.
    The C++ reader test makes the same edit, named alike, on a world file (adapter `corrupt`)."""
    meta = dict(meta_values(res.ctx.t, res))
    stages = list(w.stages) + ["plans"]
    rows = [tuple(r) for r in res.rows]
    parts = [tuple(p) for p in res.parts]
    kr = [tuple(k) for k in res.kit_rows]
    out = []

    def add_(name, ww=None, mt=None, kt=None, rw=None, pt=None):
        out.append((name, ww or w, stages, mt or meta, kt or kr, rw or rows, pt or parts))

    def with_part(i, **kv):
        p2 = [list(p) for p in parts]
        for k, v in kv.items():
            p2[i][{"kind": 2, "use": 3, "race": 4, "width": 5, "ref": 6, "points": 7}[k]] = v
        return [tuple(p) for p in p2]

    def first(cond):
        return next((i for i, p in enumerate(parts) if cond(p)), None)

    def with_row(i, col, v):
        r2 = [list(r) for r in rows]
        r2[i][col] = v
        return [tuple(r) for r in r2]
    stand = next(i for i, r in enumerate(rows) if r[14] == 0 and any(p[0] == r[0] for p in parts))
    ruin = next((i for i, r in enumerate(rows) if r[14] > 0), None)
    add_("veil_negative", rw=with_row(stand, 20, -1))
    r2 = [list(r) for r in rows]
    r2[stand][20], r2[stand][21] = 30, 20
    add_("veil_welcome_below", rw=[tuple(r) for r in r2])
    add_("welcome_without_veil", rw=with_row(stand, 21, 5) if rows[stand][20] == 0 else with_row(stand, 20, 0))
    if ruin is not None:
        r2 = [list(r) for r in rows]
        r2[ruin][20], r2[ruin][21] = 10, 10
        add_("veil_on_ruin", rw=[tuple(r) for r in r2])
    i_gate = first(lambda p: p[2] == 4)
    add_("kind_16", pt=with_part(i_gate, kind=16))
    i_st = first(lambda p: p[2] == 5 and p[3] == 1)
    add_("street_use_8", pt=with_part(i_st, use=8))
    add_("arc_ref", pt=with_part(i_st, use=7, ref=parts[i_st][1]))
    i_pl = first(lambda p: p[2] == 7 and 17 <= p[3] <= 23)
    if i_pl is not None:
        add_("plot_use_33", pt=with_part(i_pl, use=33))   # r4: 31 and 32 are valid uses now
        add_("gov_ref", pt=with_part(i_pl, use=31, ref=99))
        add_("guild_ref_0", pt=with_part(i_pl, use=32, ref=0))
        add_("guild_ref_above_max", pt=with_part(i_pl, use=32, ref=9))
        add_("great_ref", pt=with_part(i_pl, use=30, ref=99))
        add_("chapter_ref", pt=with_part(i_pl, use=29, ref=10 ** 6))
        add_("shrine_ref", pt=with_part(i_pl, use=24, ref=10 ** 6))
        add_("old_seat_ref", pt=with_part(i_pl, use=27, ref=10 ** 6))
        add_("civic_use_changed", pt=with_part(i_pl, use=17 if parts[i_pl][3] != 17 else 18))
        q = decode_points(parts[i_pl][7])
        add_("plot_moved", pt=with_part(i_pl, points=encode_points([(x + 2, y) for x, y in q])))
    # r4: a repeated guild hall ref (two plots of one plan named hall 1)
    pl_two = next((pid for pid in sorted({p[0] for p in parts})
                   if sum(1 for p in parts if p[0] == pid and p[2] == 7 and (17 <= p[3] <= 23 or p[3] == 32)) >= 2), None)
    if pl_two is not None:
        ii = [i for i, p in enumerate(parts) if p[0] == pl_two and p[2] == 7 and (17 <= p[3] <= 23 or p[3] == 32)][:2]
        p2 = [list(p) for p in parts]
        for i in ii:
            p2[i][3], p2[i][6] = 32, 1
        add_("guild_ref_repeat", pt=[tuple(p) for p in p2])
    i_lw = first(lambda p: p[2] == 12)
    if i_lw is not None:
        add_("lot_width_2", pt=with_part(i_lw, width=2))
    i_sh = first(lambda p: p[2] == 12 and p[5] == 1)
    if i_sh is not None:   # a verify-only corruption: load passes, verify fails
        add_("shop_width_cleared", pt=with_part(i_sh, width=0))
    i_ns = first(lambda p: p[2] == 12 and p[5] == 0)
    if i_ns is not None:   # a shop flag on a row that may not be one
        add_("shop_width_set", pt=with_part(i_ns, width=1))
    # r4 form (PL2)
    add_("form_3", rw=with_row(stand, 22, 3))
    flat_i = next((i for i, r in enumerate(rows) if r[22] == 0 and any(p[0] == r[0] for p in parts)), None)
    if flat_i is not None:
        add_("form_on_flat_kit", rw=with_row(flat_i, 22, 1))
    hill_i = next((i for i, r in enumerate(rows) if r[22] == 1), None)
    if hill_i is not None:
        pid = rows[hill_i][0]
        ig = first(lambda p: p[0] == pid and p[2] in (3, 15))
        if ig is None:   # no wall: its first gate made a wall part; PL2 runs before PL3
            ig = first(lambda p: p[0] == pid and p[2] == 4)
        add_("form_2_with_wall", rw=with_row(hill_i, 22, 2), pt=with_part(ig, kind=3) if ig is not None else None)
    i_tn = first(lambda p: p[2] == 11)
    if i_tn is not None:
        add_("tunnel_use_4", pt=with_part(i_tn, use=4))
        add_("gallery_ref", pt=with_part(i_tn, use=3, ref=parts[i_tn][6] or 1))
    i_al = first(lambda p: p[2] == 5 and p[3] == 6)
    if i_al is None:   # no access lane in the reader world: a lot row's ref (A3)
        i_al = first(lambda p: p[2] == 12)
    if i_al is not None:
        add_("ref_huge", pt=with_part(i_al, ref=2 ** 62))
    i_tw = first(lambda p: p[2] == 15)
    if i_tw is not None:
        add_("tower_ref_street", pt=with_part(i_tw, ref=parts[i_st][1] if parts[i_st][0] == parts[i_tw][0] else 1))
        add_("tower_width", pt=with_part(i_tw, width=2))
    i_tr = first(lambda p: p[2] == 14)
    if i_tr is not None:
        add_("trunk_width0", pt=with_part(i_tr, width=0))
        add_("trunk_use0", pt=with_part(i_tr, use=0))
    i_te = first(lambda p: p[2] == 13)
    if i_te is not None:
        q = decode_points(parts[i_te][7])
        add_("terrace_two_points", pt=with_part(i_te, points=encode_points([q[0], q[1], q[0]])))
        add_("terrace_ref0", pt=with_part(i_te, ref=0))
    i_lr = first(lambda p: p[2] == 12)
    if i_lr is not None:
        add_("lot_ref_plot", pt=with_part(i_lr, ref=next(p[1] for p in parts if p[0] == parts[i_lr][0] and p[2] == 7)))
    m2 = dict(meta)
    m2["plans.r_max_city"] = "9223372036854775000"
    add_("meta_rmax_huge", mt=m2)
    m2 = dict(meta)
    m2["plans.needle_permille"] = "500"
    add_("meta_needle_500", mt=m2)
    m2 = dict(meta)
    m2["plans.r_min_town"], m2["plans.r_max_town"] = str(int(meta["plans.r_max_town"]) + 2), meta["plans.r_max_town"]
    add_("meta_rmin_above_rmax", mt=m2)
    m2 = dict(meta)
    del m2["plans.great_missed"]
    add_("meta_key_missing", mt=m2)
    m2 = dict(meta)
    m2["plans.empty"] = str(int(meta["plans.empty"]) + 1)
    add_("meta_empty", mt=m2)
    for cn in ("gate_only", "needle_capped", "great_missed", "dwelling_missed", "recentred", "gov_missed",
               "guild_hall_unplaced", "shop_missed", "needle_undone"):
        m2 = dict(meta)
        m2["plans." + cn] = str(int(meta["plans." + cn]) + 1)
        add_("meta_" + cn, mt=m2)

    def kit_edit(race_i, col, v):
        k2 = [list(k) for k in kr]
        k2[race_i][col] = v
        return [tuple(k) for k in k2]
    m2 = dict(meta)
    m2["plans.guild_halls_town"] = str(int(meta["plans.guild_halls_max_town"]) + 1)
    add_("meta_guild_halls_order", mt=m2)
    di = next(i for i, k in enumerate(kr) if k[1] == "dwarf")
    hi = next(i for i, k in enumerate(kr) if k[1] == "human")
    add_("kit_gov_above_great", kt=kit_edit(hi, 43, kr[hi][42] + 2))
    add_("kit_gate_only_499", kt=kit_edit(di, 25, 499))
    add_("kit_gate_only_500", kt=kit_edit(di, 25, 500))
    add_("kit_guild_halls_2", kt=kit_edit(hi, 44, 2))
    add_("kit_shops_2", kt=kit_edit(hi, 45, 2))
    add_("kit_galleries_3", kt=kit_edit(di, 29, 3))
    add_("kit_court_above_1000", kt=kit_edit(hi, 27, 340))
    add_("kit_arc_2_alone", kt=kit_edit(hi, 31, 500))
    add_("kit_terrace_500", kt=kit_edit(hi, 24, 500))
    add_("kit_veil_welcome_low", kt=kit_edit(hi, 38, 50))
    add_("kit_great_7", kt=kit_edit(hi, 41, 7))
    add_("kit_short", kt=[k[:42] if i == hi else k for i, k in enumerate(kr)])
    i_gr = first(lambda p: p[2] == 7 and p[3] == 30)
    if i_gr is not None:   # the founder kit of a great building names another word: PL5 sees the ref
        gi = next(i for i, k in enumerate(kr) if k[0] == parts[i_gr][4])
        add_("kit_great_changed", kt=kit_edit(gi, 41, kr[gi][41] % 6 + 1))

    class W2:
        pass
    w2 = W2()
    w2.__dict__.update(w.__dict__)
    w2.E_tables = w.E + 1
    add_("end_year", ww=w2)
    return out


def corruptions_r5(w, res):
    """r5 (25.6b): the sliver and link corruptions, on the r5 reader world (a plan with sliver 1 and a link). The C++
    reader test makes the same edits, named alike."""
    meta = dict(meta_values(res.ctx.t, res))
    stages = list(w.stages) + ["plans"]
    rows = [tuple(r) for r in res.rows]
    parts = [tuple(p) for p in res.parts]
    kr = [tuple(k) for k in res.kit_rows]
    out = []

    def add_(name, mt=None, rw=None, pt=None):
        out.append((name, w, stages, mt or meta, kr, rw or rows, pt or parts))

    def with_row(i, **kv):
        r2 = [list(r) for r in rows]
        for col, v in kv.items():
            r2[i][{"cx": 9, "cy": 10, "sliver": 23}[col]] = v
        return [tuple(r) for r in r2]

    def with_part(i, **kv):
        p2 = [list(p) for p in parts]
        for col, v in kv.items():
            p2[i][{"use": 3, "ref": 6, "points": 7}[col]] = v
        return [tuple(p) for p in p2]
    i_link = next(i for i, p in enumerate(parts) if p[2] == 5 and p[3] == 8)
    lp = parts[i_link]
    i_row = lp[0] - 1
    sid = rows[i_row][2]
    G = decode_points(lp[7])[0]
    i_stand = next(i for i, r in enumerate(rows) if r[23] == 0 and any(p[0] == r[0] for p in parts))
    add_("sliver_6", rw=with_row(i_row, sliver=6))
    i_empty = next((i for i, r in enumerate(rows) if not any(p[0] == r[0] for p in parts)), None)
    if i_empty is not None:
        add_("sliver_on_empty", rw=with_row(i_empty, sliver=1))
    add_("sliver_far", rw=with_row(i_row, cx=242, cy=0))
    i_fp = next(i for i, p in enumerate(parts) if p[0] == rows[i_stand][0] and p[2] == 1)
    c0 = (rows[i_stand][9], rows[i_stand][10])
    thin = [(c0[0] + (2 if k in (4, 12) else 0) * (1 if k == 4 else -1), c0[1]) for k in range(16)]
    add_("sliver0_fails", pt=with_part(i_fp, points=encode_points(thin)))
    add_("link_use_9", pt=with_part(i_link, use=9))
    add_("link_3_points", pt=with_part(i_link, points=encode_points([G, (G[0] // 2, G[1] // 2), (0, 0)])))
    add_("link_not_origin", pt=with_part(i_link, points=encode_points([G, (1, 0)])))
    i_main = next(i for i, p in enumerate(parts) if p[0] == lp[0] and p[2] == 5 and p[3] == 1)
    add_("two_links", pt=with_part(i_main, use=8, points=lp[7]))
    add_("link_on_sliver_0", rw=with_row(i_row, sliver=0))
    road = next((rd[0] for rd in w.roads if sid not in (rd[3], rd[4])), None)
    if road is not None:
        add_("link_foreign_road", pt=with_part(i_link, ref=road))
    m2 = dict(meta)
    m2["plans.sliver_moved"] = str(int(meta["plans.sliver_moved"]) + 1)
    add_("meta_sliver_moved", mt=m2)
    add_("link_point_moved", pt=with_part(i_link, points=encode_points([(G[0] + 2, G[1]), (0, 0)])))   # verify only
    i_br = next((i for i, p in enumerate(parts) if p[2] == 6 and p[3] != 8), None)
    if i_br is not None:   # a bridge of use 8 under a street of another use: PL5 (P6-08 9.3, the street's use)
        add_("bridge_use_8", pt=with_part(i_br, use=8))
    return out


READER5_CASE = "plans-small-1-512"


def reader_lines_056(w, res, r5=False):
    out = []

    def memo_key(ww, tk):
        return (id(ww), tuple(sorted(tk[0].items())),
                tuple((k, tuple(sorted(v.items()))) for k, v in sorted(tk[1].items())))
    tk0 = tuning_from_meta(dict(meta_values(res.ctx.t, res)), res.kit_rows, None)
    memo = {memo_key(w, tk0): res} if tk0 is not None else {}
    for name, ww, st, mt, kt, rw, pt in (corruptions_r5(w, res) if r5 else corruptions_056(w, res)):
        def rec(mt=mt, kt=kt, ww=ww):
            tk = tuning_from_meta(mt, kt, None)
            if tk is None:
                return None
            key = memo_key(ww, tk)
            if key not in memo:
                memo[key] = derive(ww, tk[0], tk[1])
            return memo[key]
        lm = tables_problem_056(ww, st, mt, kt, rw, pt, rec, verify=False)
        vm = lm if lm else tables_problem_056(ww, st, mt, kt, rw, pt, rec, verify=True)
        tag = "reader5" if r5 else "reader"
        out.append("%s %s load %s" % (tag, name, lm or "-"))
        out.append("%s %s verify %s" % (tag, name, vm or "-"))
    return out


# --- P6-08c golden ----------------------------------------------------------------------------------------------------
GOLDEN_CASES_056 = ([("plans-small-%d-512" % s, "small", "shipped-%d-512" % s) for s in range(5)] +
                    [("shipped-%d-1024" % s, "small", "shipped-%d-1024" % s) for s in range(2)] +
                    [("plans-055-0-512", "055", "shipped-0-512"), ("plans-gate-only-0-512", "gate-only", "shipped-0-512"),
                     ("plans-veil-0-512", "veil", "shipped-0-512"), ("plans-great-0-512", "great", "shipped-0-512"),
                     ("plans-needle-4-512", "needle", "shipped-4-512"), ("plans-floor-0-512", "floor", "shipped-0-512"),
                     ("plans-trade-1-512", "trade", "shipped-1-512"),
                     ("plans-sliver-off-1-512", "sliver-off", "shipped-1-512"),
                     ("plans-ferry-251-512", "small", "ferry-251-512")])
READER_CASE_056 = "plans-small-0-512"


def golden_text_056(inputs=INPUTS):
    L = ["# P6-08c kit character and the faerie veil [C]: golden vectors (docs/specs/p6-08b-richer-race-kits.md r4, 25.6,",
         "# 25.6a; lead rulings L-C1 to L-C9).",
         "# Written by worldgen/tests/reference/p6_08_plans_reference.py --056 golden from the spec alone; never from",
         "# C++ output. World cases from 0.55.0 input worlds (the stage reads only tables and layers that do not change):",
         "# `generate --seed S --map-size Z --data game/data` with the 0.55.0 CLI (plans-ferry: --data worldgen/tests/data/",
         "# ferry). plans-small holds the shipped 0.56.0 values (data root worldgen/tests/data/plans/p608c-small); plans-055",
         "# holds every [C] field absent and must equal 0.55.0's plan rows (25.6). Readings C-n:",
         "# docs/reviews/p6-08c-tests-notes.md.",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT]
    L += ["stream %s %d" % s_ for s_ in STREAMS]
    L += ["kit_field %s %d %d" % f_ for f_ in KIT_FIELDS]
    sk = shipped_kits()
    for key in RACE_KEYS:
        L.append("kit %s %s" % (key, " ".join(str(sk[key][n]) for n in KIT_NAMES)))
    L += ["field %s %d %d %d" % f_ for f_ in TUNING_FIELDS]
    L += ["absent %s %d" % (n, TUNING_ABSENT[n]) for n, *_ in _T056]
    L += ["absent_kit %s %d" % (n, KIT_ABSENT[n]) for n in KIT_NAMES_056]
    for fx in ("gate-only", "veil", "great", "needle", "floor", "trade"):
        L += ["fixture %s %s %d" % (fx, k, v) for k, v in sorted(FIXTURES[fx][0].items())]
        L += ["fixture %s kit %s %s %d" % (fx, key, k, v) for key, e in sorted(FIXTURES[fx][1].items())
              for k, v in sorted(e.items())]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += vector_lines_056() + example24c_lines() + grid_lines()
    for name, tname, inp in GOLDEN_CASES_056:
        path = os.path.join(inputs, inp + ".db")
        if not os.path.exists(path):
            raise Fatal("missing input world %s" % path)
        w = load_world(path)
        t, kits = tuning_for(tname)
        lines, res = world_lines(name, w, t, kits)
        L += lines
        if name == READER_CASE_056:
            L += reader_lines_056(w, res)
        if name == READER5_CASE:
            L += reader_lines_056(w, res, r5=True)
        if name == "plans-055-0-512":   # 25.6: equal to the stored 0.55.0 tables but for the two veil columns
            kr, rows, parts = w.stored
            norm = lambda xs: [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x)  # noqa
                               for x in xs]
            dd = diff_055(w, res)
            L.append("case %s equals_055 plans %d differ %d veil_zero %d" % (
                name, len(res.rows), len(dd), int(all(r[20] == 0 and r[21] == 0 for r in res.rows))))
            L += ["case %s differs_055 p%d %s" % (name, pid, why) for pid, why in dd]
    return "\n".join(L) + "\n"


def diff_055(w, res):
    """C-9: the plans of a p608c-055 result whose rows or parts differ from the stored 0.55.0 tables, each with its
    reason: `below_square` (10.2 (c)), `landmark` (a plot of uses 24 to 28 of 10.7.2) or `other` (a defect)."""
    _kr, rows, parts = w.stored
    norm = lambda xs: [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x)  # noqa: E731
                       for x in xs]
    rows, parts, mine = norm(rows), norm(parts), norm(res.parts)
    by_a, by_b = {}, {}
    for p_ in parts:
        by_a.setdefault(p_[0], []).append(p_)
    for p_ in mine:
        by_b.setdefault(p_[0], []).append(p_)
    out = []
    for pl in res.plans:
        pid = pl.row[0]
        if by_a.get(pid, []) == by_b.get(pid, []) and tuple(rows[pid - 1]) == tuple(pl.row[:20]):
            continue
        if any(pq[0] == 10 and pq[5].get("below") for pq in getattr(pl, "plots", [])):
            out.append((pid, "below_square"))
        elif any(pt[0] == 7 and 24 <= pt[1] <= 28 for pt in pl.parts):
            out.append((pid, "landmark"))
        else:
            out.append((pid, "other"))
    return out


def write_fixtures_056():
    for fx, dname in FIXTURE_DIRS_056.items():
        base = os.path.join(DATA_DIR, dname)
        os.makedirs(os.path.join(base, "derive"), exist_ok=True)
        os.makedirs(os.path.join(base, "plan_kits"), exist_ok=True)
        t, kits = fixture_tuning(fx), fixture_kits(fx)
        names = TUNING_NAMES[:100] if fx == "055" else \
            tuple(n for n in TUNING_NAMES if n not in R5_FIELDS) if fx == "sliver-off" else TUNING_NAMES
        knames = KIT_NAMES[:42] if fx == "055" else KIT_NAMES
        with open(os.path.join(base, "derive", "plans.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write("# P6-08c 25.6 plans-%s: derive.plans (P6-08 15, P6-08b 13), written by p6_08_plans_reference.py "
                    "--056 fixtures.\n" % fx)
            f.write('[derive.plans]\n')
            for n in names:
                f.write("%s = %d\n" % (n, t[n]))
        for key in RACE_KEYS:
            with open(os.path.join(base, "plan_kits", key + ".toml"), "w", encoding="ascii", newline="\n") as f:
                f.write("# P6-08c 25.6 plans-%s: the %s kit (P6-08 14, P6-08b 12), written by p6_08_plans_reference.py "
                        "--056 fixtures.\n" % (fx, key))
                f.write("[plan_kit.%s]\n" % key)
                for n in knames:
                    f.write("%s = %d\n" % (n, kits[key][n]))
    return 0


# --- P6-08c census (23.1, PC1 to PC21) --------------------------------------------------------------------------------
def census_one_056(res, w):
    ctx, t = res.ctx, res.ctx.t
    g = ctx.ground
    o = {"inv056": invariant_failures_056(res)}
    c = {}

    def inc(k, v=1):
        c[k] = c.get(k, 0) + v
    acr = {}
    dw_town = {}
    poor = None
    civ_uses = set()
    for pl in res.plans:
        p = pl.p
        kf = ctx.race_key.get(p.F, "?")
        kw = ctx.race_key.get(p.W, "?")
        stand = pl.row[14] == 0
        parts = [] if pl.empty else pl.parts
        uses = [pt[1] for pt in parts if pt[0] == 7]
        civ_uses |= {u for u in uses if 17 <= u <= 23}
        dw = sum(pt[1] for pt in parts if pt[0] == 12) + sum(len(pt[5]) for pt in parts if pt[0] == 14)
        hist = any(11 <= u <= 15 or 24 <= u <= 30 for u in uses)
        across = max(pl.b[k] + pl.b[k + 8] for k in range(8)) if hasattr(pl, "b") else 0
        if stand:
            if p.kind in (3, 4):
                inc("tc")
                if dw == 0:
                    o.setdefault("tc_nodw", []).append(p.id)
                inc("tc_sq", int(10 in uses))
            if p.kind == 2:
                inc("vil")
                inc("vil_dw", int(dw >= 1))
            if p.kind == 3:
                dw_town.setdefault(kf, []).append(dw)
            if kf == "dwarf" and p.kind == 5:
                inc("dfort")
                if 10 not in uses:
                    o.setdefault("dfort_nosq", []).append(p.id)
            if kf == "dwarf" and 3 <= p.kind <= 5 and not pl.empty:   # r4 PC6: kinds 3 to 5, form 2
                inc("dhold")
                inc("dhold_gate", int(pl.row[22] == 2))
                o.setdefault("dwarf_relief", []).append(getattr(pl, "relief", 0))
                if pl.row[22] == 2:   # PC6 r4: a mountain plan has a square, a governing building, civic plots, a dwelling
                    inc("mtn")
                    inc("mtn_full", int(10 in uses and any(u in uses for u in (11, 27, 30, 31)) and dw >= 1))
                    if p.kind in (3, 5):
                        inc("mtn_tf")
                        inc("mtn_tf_shop", int(any(pt[0] == 12 and pt[3] == 1 and parts[pt[4] - 1][0] == 11
                                                   for pt in parts)))
            if kf == "dwarf" and p.pop >= 4000 and pl.row[22] == 1:   # r4 PC14: hill plans
                o.setdefault("dwarf_big_across", []).append(across)
            if p.kind in (4, 5) and not pl.empty:
                inc("cf")
                inc("cf_lm", int(hist))
                if not any(u in uses for u in (11, 27, 30)):   # r4 PC15 (hard)
                    o.setdefault("cf_nogov", []).append(p.id)
                inc("cf_seat", int(11 in uses or 27 in uses))
            if p.kind == 3 and not pl.empty:   # r4 PC22 (hard)
                inc("town")
                if not any(u in uses for u in (11, 27, 31)):
                    o.setdefault("town_nogov", []).append((p.id, int(10 in uses)))
            kF_ = kit_of(ctx, p.F)
            if KABS(kF_, "guild_halls") == 1 and 3 <= p.kind <= 5 and not pl.empty:   # r4 PC23
                need = 2 if p.kind == 4 else 1
                gh = uses.count(32)
                inc("gh_%d" % p.kind)
                inc("gh_ok_%d" % p.kind, int(gh >= need))
                if gh < need and p.kind in (3, 4):
                    inc("gh_short_tc")
                o.setdefault("ng_dist", []).append((p.kind, getattr(pl, "n_g", 0), gh))
            if KABS(kF_, "shops") == 1 and 3 <= p.kind <= 5 and not pl.empty:   # r4 PC24
                need = 3 if p.kind == 4 else 1
                nrows = sum(1 for pt in parts if pt[0] == 12)
                nsh = sum(1 for pt in parts if pt[0] == 12 and pt[3] == 1)
                inc("sh_%d" % p.kind)
                inc("sh_ok_%d" % p.kind, int(nsh >= min(need, nrows)))
                inc("sh_full_%d" % p.kind, int(nsh >= need))
                if nrows < need:
                    o.setdefault("sh_fewrows", []).append(p.id)
                inc("shop_lots", sum(pt[1] for pt in parts if pt[0] == 12 and pt[3] == 1))
                inc("all_lots", sum(pt[1] for pt in parts if pt[0] == 12))
            if kf == "faerie" and p.kind in (3, 4) and not pl.empty:   # r4 PC25
                inc("fae_tc")
                inc("fae_market", int(17 in uses))
            if kf == "goblin" and p.kind in (3, 4):
                inc("gob_tc")
                inc("gob_arc", int(any(pt[0] == 5 and pt[1] == 7 for pt in parts)))
            if kf == "goblin" and p.kind == 4:
                inc("gob_city")
                inc("gob_city60", int(across >= 60))
            if kf == "faerie" and 2 <= p.kind <= 4:
                inc("fae")
                inc("fae6", int(sum(len(pt[5]) for pt in parts if pt[0] == 14) >= 6))
            if p.kind == 3 and kf in ("faerie", "human") and not pl.empty:
                acr.setdefault(kf, []).append(across)
            if kf in ("human", "orc") and p.kind == 4:
                o.setdefault("ho_city_uses", []).append(len({u for u in uses if 11 <= u <= 15 or 17 <= u <= 32}))
            if kw == "faerie" and not pl.empty:
                inc("fae_held")
            olds = [c_ for c_ in w.civs if c_[2] == p.id and ((c_[3] is not None and c_[3] <= p.Y) or c_[0] != p.owner)]
            seat = [c_ for c_ in w.civs if c_[2] == p.id and c_[3] is None and c_[0] == p.owner]
            if [c_ for c_ in olds if not seat or c_[0] != seat[0][0]] and not pl.empty:
                inc("old_q")
                inc("old_placed", int(27 in uses))
            if any(s_[1] == 3 and in_force_site(s_, p.Y) for s_ in ctx.sites_of.get(p.id, [])) and not pl.empty:
                inc("mine_q")
                inc("mine_head", int(28 in uses))
            if not pl.empty and (poor is None or (p.pop, -p.id) > (poor[0], -poor[1])):
                poor = (p.pop, p.id, 10 in uses, len({u for u in uses if 17 <= u <= 23}), dw, hist,
                        any(u in uses for u in (11, 27, 30, 31)), uses.count(32),
                        sum(1 for pt in parts if pt[0] == 12 and pt[3] == 1), 17 in uses, kf)
        if kf == "elf" and not pl.empty and KABS(kit_of(ctx, p.F), "terrace_mm") > 0:
            O, C = p.O, pl.C
            hs = [g.h1(O[0] + C[0], O[1] + C[1])] + [g.h1(O[0] + pl.Wr[k][0], O[1] + pl.Wr[k][1])
                                                     for k in range(16) if pl.b[k] > 0]
            if max(hs) - min(hs) >= 2 * KABS(kit_of(ctx, p.F), "terrace_mm"):
                inc("elf_relief")
                inc("elf_terrace", int(any(pt[0] == 13 for pt in parts)))
        if not pl.empty and kit_of(ctx, p.F)["grid"] > 0:
            for pt in parts:
                if pt[0] == 5 and pt[1] == 1:
                    segs = [(pt[5][i], pt[5][i + 1]) for i in range(len(pt[5]) - 1) if pt[5][i] != pt[5][i + 1]]
                    grid_dirs = {(pl.k0 + 4 * i) % 16 for i in range(4)}
                    ok_ = all(bearing(sub(b_, a_)) in grid_dirs for a_, b_ in segs[:-1]) and segs and \
                        min(cyc(bearing(sub(segs[-1][1], segs[-1][0])), d_) for d_ in grid_dirs) <= 1
                    inc("pc1_n")
                    inc("pc1_ok", int(bool(ok_)))
        if not pl.empty:
            for pt in parts:
                if pt[0] == 7 and pt[1] in (11, 27, 30, 31):
                    inc("seat_n")
                    sqs = [q for q in parts if q[0] == 7 and q[1] == 10]
                    cx = sum(q[0] for q in pt[5]) // 4, sum(q[1] for q in pt[5]) // 4
                    near = norm2(sub(cx, pl.C)) * 10 ** 6 <= (ABS(t, "seat_near_permille") * p.R) ** 2
                    nr = int(near or bool(sqs and fronts_square(pt[5], sqs[0][5], ABS(t, "front_m"))))
                    inc("seat_near", nr)
                    if pt[1] == 31:
                        inc("gov_n")
                        inc("gov_near", nr)
            if kf in ("elf", "human"):
                kk = kit_of(ctx, p.F)
                for pt in parts:
                    if pt[0] == 12 and 1 <= pt[4] <= len(parts) and parts[pt[4] - 1][0] == 5:
                        inc("vary_n")
                        fl = isqrt(norm2(sub(pt[5][1], pt[5][0])))
                        dp = isqrt(norm2(sub(pt[5][3], pt[5][0])))
                        inc("vary_diff", int(fl // pt[1] != KABS(kk, "lot_w") or dp != KABS(kk, "lot_d")))
            walls = any(pt[0] == 3 for pt in parts)
            if walls and kw in ("orc", "human"):
                inc("walled_" + kw)
                inc("towers_" + kw, int(sum(1 for pt in parts if pt[0] == 15) >= (4 if kw == "orc" else 2)))
            if pl.fill is not None:
                inc("fill_n")
                inc("fill250", int(pl.fill < 250))
            if kf == "orc" and p.kind == 3 and stand:
                o.setdefault("orc_town_lots", []).append(sum(pt[1] for pt in parts if pt[0] == 12))
    o["c"] = c
    o["acr"] = acr
    o["dw_town"] = dw_town
    o["poor"] = poor
    o["civ_uses"] = len(civ_uses)
    o["counters"] = {k: res.counters[k] for k in COUNTERS_056}
    o["veiled"] = sum(1 for r in res.rows if r[20] > 0)
    o["needle_undone"] = getattr(res, "needle_undone", 0)
    o["form"] = (sum(1 for r in res.rows if r[22] == 1), sum(1 for r in res.rows if r[22] == 2))
    # r5 PC27 to PC29: plans by ladder step and founder kit, moved plans, links, final fill below the sliver bound
    sv = {}
    o["sliver_plans"] = []
    o["moved_far"], o["moved_max"], o["nonempty"], o["links"], o["link_miss"], o["fill_low"] = 0, 0, 0, 0, [], []
    for pl in res.plans:
        if pl.empty:
            continue
        o["nonempty"] += 1
        v = pl.row[23]
        kf = ctx.race_key.get(pl.p.F, "?")
        sv[(v, kf)] = sv.get((v, kf), 0) + 1
        d2 = pl.C[0] ** 2 + pl.C[1] ** 2
        o["moved_far"] += int(d2 > 6400)
        if 1 <= v <= 4:
            o["moved_max"] = max(o["moved_max"], isqrt(d2))
        if v:
            o["sliver_plans"].append((pl.p.id, v, isqrt(d2), kf))
        nl = sum(1 for pt in pl.parts if pt[0] == 5 and pt[1] == 8)
        o["links"] += nl
        need = 1 <= v <= 4 and not (inside1(pl.V, pl.C, (0, 0)) or near_boundary(pl.V, (0, 0)))
        if need and nl != 1:
            o["link_miss"].append(pl.p.id)
        if v != 5 and plan_fill(pl.C, pl.V, pl.p.R) < ABS(t, "sliver_fill_permille"):
            o["fill_low"].append(pl.p.id)
    o["sv"] = sv
    return o


def census_block_056(ws):
    def tot(k):
        return sum(r["c56"]["c"].get(k, 0) for r in ws)

    def pct(a, b):
        return "%d/%d (%.1f%%)" % (tot(a), tot(b), 100.0 * tot(a) / max(1, tot(b)))
    o = []
    bad = [r for r in ws if r["c56"]["inv056"]]
    o.append("PC-inv invariants 16 to 27: worlds failing %d%s" % (
        len(bad), (" (first: seed %d %s)" % (bad[0]["seed"], bad[0]["c56"]["inv056"][:3])) if bad else ""))
    nodw = [(r["seed"], s_) for r in ws for s_ in r["c56"].get("tc_nodw", [])]
    o.append("PC12 standing towns and cities with no dwelling %d (hard 0)%s; villages with a dwelling %s" % (
        len(nodw), (" " + str(nodw[:10])) if nodw else "", pct("vil_dw", "vil")))
    for kf in RACE_KEYS:
        xs = [d for r in ws for d in r["c56"]["dw_town"].get(kf, [])]
        if xs:
            o.append("PC12 %s towns with >= 12 dwellings %d/%d (%.1f%%), median %s, min %d" % (
                kf, sum(1 for x in xs if x >= 12), len(xs), 100.0 * sum(1 for x in xs if x >= 12) / len(xs), median(xs),
                min(xs)))
    nosq = [(r["seed"], s_) for r in ws for s_ in r["c56"].get("dfort_nosq", [])]
    o.append("PC6 standing dwarven fortresses without a square %d of %d%s; worlds with more than one %d; gate-only "
             "(form 2) of standing dwarf kinds 3-5 %s (65-85%%); per world %s" % (
                 len(nosq), tot("dfort"), (" " + str(nosq[:10])) if nosq else "",
                 sum(1 for r in ws if len(r["c56"].get("dfort_nosq", [])) > 1), pct("dhold_gate", "dhold"),
                 " ".join("s%d:%d/%d" % (r["seed"], r["c56"]["c"].get("dhold_gate", 0), r["c56"]["c"].get("dhold", 0))
                          for r in ws)))
    o.append("PC6 mountain plans with square, governing building and a dwelling %s; mountain towns and holds with a below "
             "shop row %s (95%%)" % (pct("mtn_full", "mtn"), pct("mtn_tf_shop", "mtn_tf")))
    rl = sorted(x for r in ws for x in r["c56"].get("dwarf_relief", []))
    if rl:
        qi = len(rl) * 250 // 1000
        o.append("10.13 quantile: relief of standing dwarf plans kinds 3-5 N %d, R_%d = %d -> gate_only_mm %d; deciles %s" % (
            len(rl), qi, rl[qi], min(max(rl[qi] // 500 * 500, 500), 100000),
            ",".join(str(rl[len(rl) * d // 10]) for d in range(10))))
    o.append("PC1 grid-kit main streets along the grid %s" % pct("pc1_ok", "pc1_n"))
    o.append("PC2 goblin towns and cities with an arc %s" % pct("gob_arc", "gob_tc"))
    o.append("PC3 faerie plans kind 2-4 with >= 6 trunks %s" % pct("fae6", "fae"))
    fa = [x for r in ws for x in r["c56"]["acr"].get("faerie", [])]
    hu = [x for r in ws for x in r["c56"]["acr"].get("human", [])]
    o.append("PC4 across median faerie towns %s, human towns %s" % (median(fa), median(hu)))
    o.append("PC5 veiled plans %d; worlds with a faerie-held plan and no veil %d" % (
        sum(r["c56"]["veiled"] for r in ws), sum(1 for r in ws if r["c56"]["c"].get("fae_held") and not r["c56"]["veiled"])))
    o.append("PC7 human and orc cities: distinct uses median %s" % median([x for r in ws for x in r["c56"].get("ho_city_uses",
                                                                                                             [])]))
    o.append("PC8 elf plans with relief >= 2 terrace_mm that have a terrace %s" % pct("elf_terrace", "elf_relief"))
    o.append("PC9 plans qualifying for an old seat that have one %s" % pct("old_placed", "old_q"))
    o.append("PC10 walled orc plans with >= 4 towers %s; walled human plans with >= 2 towers %s" % (
        pct("towers_orc", "walled_orc"), pct("towers_human", "walled_human")))
    o.append("PC11 not computed by the reference (C-19)")
    o.append("PC13 goblin cities across >= 60 m %s" % pct("gob_city60", "gob_city"))
    hb = [x for r in ws for x in r["c56"].get("dwarf_big_across", [])]
    o.append("PC14 dwarven hill plans (form 1) of population >= 4000: %d, across median %s" % (len(hb), median(hb)))
    cfn = [(r["seed"], s_) for r in ws for s_ in r["c56"].get("cf_nogov", [])]
    o.append("PC15 standing cities and fortresses without a plot of use 11, 27 or 30: %d (hard 0)%s; with a history "
             "landmark %s; governed from a seat or old seat %s; great_missed %d" % (
                 len(cfn), (" " + str(cfn[:10])) if cfn else "", pct("cf_lm", "cf"), pct("cf_seat", "cf"),
                 sum(r["c56"]["counters"]["great_missed"] for r in ws)))
    o.append("PC16 seats, old seats, great buildings and governing houses by the square %s; governing houses alone %s" % (
        pct("seat_near", "seat_n"), pct("gov_near", "gov_n")))
    o.append("PC17 plans with a mine that have a mine head %s" % pct("mine_head", "mine_q"))
    o.append("PC18 elf and human lot rows of varied size %s" % pct("vary_diff", "vary_n"))
    o.append("PC19 plans with fill < 250 %s; needle_capped %d" % (pct("fill250", "fill_n"),
                                                                  sum(r["c56"]["counters"]["needle_capped"] for r in ws)))
    named = {32: 123, 40: 67, 53: 27, 85: 21, 58: 132, 108: 96, 126: 99, 146: 116}
    fl = [(r["seed"], x) for r in ws for x in r["c56"].get("fill_low", [])]
    o.append("PC19 (r5) plans with final fill below sliver_fill_permille and sliver != 5: %d (hard 0)%s" % (
        len(fl), (" " + str(fl[:10])) if fl else ""))
    failed = [(r["seed"], x[0]) for r in ws for x in r["c56"].get("sliver_plans", []) if x[1] == 5]
    o.append("PC27 plans with sliver 5: %d (hard 0)%s" % (len(failed), (" " + str(failed[:20])) if failed else ""))
    for r in ws:
        if r["seed"] in named:
            x = [y for y in r["c56"].get("sliver_plans", []) if y[0] == named[r["seed"]]]
            o.append("PC27 named plan %d/%d: %s" % (r["seed"], named[r["seed"]],
                                                    ("sliver %d (%s), moved %d m" % (x[0][1], SLIVER_WORDS[x[0][1]], x[0][2]))
                                                    if x else "sliver 0"))
    ne = sum(r["c56"].get("nonempty", 0) for r in ws)
    mf = sum(r["c56"].get("moved_far", 0) for r in ws)
    o.append("PC28 plans with cx^2 + cy^2 > 80^2: %d of %d non-empty (%.2f%%, bound 1%%); moved_max %d" % (
        mf, ne, 100.0 * mf / max(1, ne), max([r["c56"].get("moved_max", 0) for r in ws] or [0])))
    for v in range(1, 6):
        byk = {}
        for r in ws:
            for (v2, kf), n in r["c56"].get("sv", {}).items():
                if v2 == v:
                    byk[kf] = byk.get(kf, 0) + n
        o.append("PC28 sliver %d (%s): %d plans; by founder kit %s" % (
            v, SLIVER_WORDS[v], sum(byk.values()), " ".join("%s %d" % kv for kv in sorted(byk.items())) or "-"))
    o.append("PC28 plans by step: %s" % (" ".join("s%d/%d:%d(%dm)" % (r["seed"], x[0], x[1], x[2])
                                                    for r in ws for x in r["c56"].get("sliver_plans", [])) or "-"))
    o.append("PC28 sliver_forced per world: %s" % (" ".join("s%d:%d" % (r["seed"], r["c56"]["counters"]["sliver_forced"])
                                                             for r in ws if r["c56"]["counters"]["sliver_forced"]) or "-"))
    lm = [(r["seed"], x) for r in ws for x in r["c56"].get("link_miss", [])]
    o.append("PC29 plans that need a link and lack it: %d (hard 0)%s; links per world %s" % (
        len(lm), (" " + str(lm[:10])) if lm else "",
        " ".join("s%d:%d" % (r["seed"], r["c56"].get("links", 0)) for r in ws if r["c56"].get("links", 0)) or "-"))
    pw2 = [(r["c56"]["poor"], r["seed"]) for r in ws if r["c56"]["poor"]]
    if pw2:
        x, sd = min(pw2, key=lambda a: (a[0][2], a[0][3], a[0][4], a[1]))
        o.append("PC21 poorest largest plan: seed %d settlement %d (square %d, civic uses %d, dwellings %d)" % (
            sd, x[1], int(x[2]), x[3], x[4]))
    o.append("PC20 orc town lots median %s" % median([x for r in ws for x in r["c56"].get("orc_town_lots", [])]))
    pw = [r["c56"]["poor"] for r in ws if r["c56"]["poor"]]
    if pw:
        o.append("PC21 largest standing plans: with a square %d/%d, civic uses min %d, dwellings min %d, landmark %d/%d; "
                 "distinct civic uses per world min %d; governing building %d/%d, a guild hall %d/%d, a shop row or "
                 "(faerie) a market %d/%d" % (
                     sum(1 for x in pw if x[2]), len(pw), min(x[3] for x in pw), min(x[4] for x in pw),
                     sum(1 for x in pw if x[5]), len(pw), min(r["c56"]["civ_uses"] for r in ws),
                     sum(1 for x in pw if x[6]), len(pw), sum(1 for x in pw if x[7] >= 1), len(pw),
                     sum(1 for x in pw if (x[9] if x[10] == "faerie" else x[8] >= 1)), len(pw)))
    tn = [(r["seed"], s_) for r in ws for s_ in r["c56"].get("town_nogov", [])]
    o.append("PC22 standing towns without a plot of use 11, 27 or 31: %d of %d (hard 0)%s; gov_missed per sample %s" % (
        len(tn), tot("town"), (" " + str(tn[:10]) + " (id, has square)") if tn else "",
        " ".join(str(r["c56"]["counters"]["gov_missed"]) for r in ws)))
    o.append("PC23 guild halls (kits with guild_halls 1): towns >= 1 %s, cities >= 2 %s, fortresses >= 1 %s; worlds with "
             "more than one town or city short %d; guild_hall_unplaced %d" % (
                 pct("gh_ok_3", "gh_3"), pct("gh_ok_4", "gh_4"), pct("gh_ok_5", "gh_5"),
                 sum(1 for r in ws if r["c56"]["c"].get("gh_short_tc", 0) > 1),
                 sum(r["c56"]["counters"]["guild_hall_unplaced"] for r in ws)))
    dist = {}
    for r in ws:
        for kd, ng, gh in r["c56"].get("ng_dist", []):
            dist[(kd, ng, gh)] = dist.get((kd, ng, gh), 0) + 1
    o.append("PC23 (kind, n_g, placed): %s" % " ".join("%d,%d,%d:%d" % (k + (v,)) for k, v in sorted(dist.items())))
    few = [(r["seed"], s_) for r in ws for s_ in r["c56"].get("sh_fewrows", [])]
    o.append("PC24 shop rows (kits with shops 1): where lot rows allow towns %s, cities %s, fortresses %s (hard); with the "
             "full floor towns %s, cities %s, fortresses %s; plans with fewer lot rows than the floor %d%s; shop lots %s; "
             "shop_missed %d" % (
                 pct("sh_ok_3", "sh_3"), pct("sh_ok_4", "sh_4"), pct("sh_ok_5", "sh_5"), pct("sh_full_3", "sh_3"),
                 pct("sh_full_4", "sh_4"), pct("sh_full_5", "sh_5"), len(few), (" " + str(few[:10])) if few else "",
                 pct("shop_lots", "all_lots"), sum(r["c56"]["counters"]["shop_missed"] for r in ws)))
    o.append("PC25 faerie towns and cities with a market %s" % pct("fae_market", "fae_tc"))
    o.append("PC26 forms hill %d mountain %d (invariant 17 above)" % (sum(r["c56"]["form"][0] for r in ws),
                                                                     sum(r["c56"]["form"][1] for r in ws)))
    o.append("L-C9 needle caps undone for the anchor %d" % sum(r["c56"]["needle_undone"] for r in ws))
    o.append("counters " + " ".join("%s %d" % (k, sum(r["c56"]["counters"][k] for r in ws)) for k in COUNTERS_056))
    return o


# --- P6-08c selfcheck -------------------------------------------------------------------------------------------------
def selfcheck_056(inputs=INPUTS):
    fails = []

    def ok(c_, what):
        if not c_:
            fails.append(what)
    ex = example24c_lines()
    for k, want in EXAMPLE24C.items():
        ok(want in ex, "24.1 %s: want '%s', got %s" % (k, want, ex))
    ok(len(KIT_FIELDS) == 64 and len(TUNING_FIELDS) == 150 and len(META_KEYS) == 172, "12, 13: field counts (r5)")
    ok(kit_problem(dict(shipped_kits()["dwarf"], gate_only_mm=500)) == "", "r4 12: gate_only_mm 500 accepted")
    ok("gate_only_mm" in kit_problem(dict(shipped_kits()["dwarf"], gate_only_mm=499)), "r4 12: gate_only_mm 499 refused")
    ok(kit_problem(dict(shipped_kits()["human"], gov_m=22)) == "plan_kit: gov_m is above great_m", "r4 12: gov_m order")
    ok(plans_order(dict(shipped_tuning(), guild_halls_town=3)) == "plans: guild_halls_town is above guild_halls_max_town",
       "r4 13: guild hall order check")
    ok([n_guild_halls(1, 2, 4, P_, 3000) for P_ in (2999, 3000, 5999, 6000, 9000)] == [2, 3, 3, 4, 4], "r4 10.14 city")
    ok([n_guild_halls(1, 1, 2, P_, 3000) for P_ in (0, 2999, 3000, 10 ** 6)] == [1, 1, 2, 2], "r4 10.14 town")
    ok(n_guild_halls(0, 1, 2, 9000, 3000) == 0, "r4 10.14 faerie kit")
    ok(shipped_kits()["faerie"]["civic_2"] == 17, "r4 12: faerie market second")
    dw = shipped_kits()["dwarf"]
    ok(kit_problem(dw) == "", "shipped dwarf kit passes: %s" % kit_problem(dw))
    for key in RACE_KEYS:
        ok(kit_problem(shipped_kits()[key]) == "", "shipped %s kit passes" % key)
    for edit, field in (({"galleries": 3}, "galleries"), ({"terrace_mm": 999}, "terrace_mm"), ({"arc": 100}, "arc"),
                        ({"arc_2": 600, "arc": 0}, "arc_2"), ({"court_max": 200}, "court_m2k"),
                        ({"veil_m": 30, "veil_welcome_m": 20}, "veil_welcome_m"), ({"great": 7}, "great"),
                        ({"trunk_gap_m": 3}, "trunk_gap_m"), ({"gate_only_mm": 499}, "gate_only_mm")):
        msg = kit_problem(dict(dw, **edit))
        ok(field in msg, "12: %s refused naming the field: '%s'" % (edit, msg))
    ok(kit_problem(dict(shipped_kits()["human"], galleries=8)) != "", "12: galleries only for a below kit")
    ok(tuning_problem(dict(shipped_tuning(), needle_permille=500)) != "", "13: needle_permille 500 refused")
    ok(court_a_s(5770, 50, 340, 300, 700) == 480, "10.2 (a) example")
    ok(court_a_s(100, 50, 340, 300, 700) == 300 and court_a_s(10 ** 6, 50, 340, 300, 700) == 700, "10.2 (a) clamps")
    ok(l_street((30, -40), (0, 0), 0) == [(30, -40), (30, 0), (0, 0)], "10.6 example")
    ok(needle_cap([40] * 8 + [6] * 8, 2500, 16) == (16, [16] * 8 + [6] * 8), "10.9 cap")
    path = os.path.join(inputs, "shipped-0-512.db")
    if os.path.exists(path):
        w = load_world(path)
        t, kits = tuning_for("055")
        res = derive(w, t, kits)
        kr, rows, parts = w.stored
        norm = lambda xs: [tuple(bytes(v) if isinstance(v, (bytes, bytearray, memoryview)) else v for v in x)  # noqa
                           for x in xs]
        odd = [x for x in diff_055(w, res) if x[1] == "other"]
        ok(not odd, "25.6 (C-9): plans-055 differs from 0.55.0 beyond 10.2 (c) and 10.7.2: %s" % odd[:5])
        t, kits = tuning_for("small")
        res = derive(w, t, kits)
        inv = [x for x in invariant_failures(res) + invariant_failures_055(res) + invariant_failures_056(res)
               if not x.startswith("R-")]
        ok(not inv, "shipped-0-512 invariants at 0.56.0: %s" % inv[:6])
        msg = tables_problem_056(w, list(w.stages) + ["plans"], dict(meta_values(t, res)), res.kit_rows, res.rows,
                                 res.parts, lambda: res, verify=True)
        ok(msg == "", "own rows pass load and verify: %s" % msg)
    else:
        fails.append("no input %s" % path)
    fails += grid_failures() if os.path.exists(GRIDS) else ["no grids file %s" % GRIDS]
    for f_ in fails[:60]:
        print("FAIL " + f_)
    print("selfcheck 0.56.0: %d failures" % len(fails))
    return 1 if fails else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    if "--055" in argv:   # P6-08b: generator 0.55.0
        use_055()
        argv = [a for a in argv if a != "--055"]
    if "--056" in argv:   # P6-08c: generator 0.56.0
        use_056()
        argv = [a for a in argv if a != "--056"]
    cmd = argv[0]
    inputs = argv[argv.index("--inputs") + 1] if "--inputs" in argv else INPUTS
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "small"
    try:
        if cmd == "golden":
            text = golden_text_056(inputs) if V056 else (golden_text_055(inputs) if V055 else golden_text(inputs))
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
            extra = vector_lines_055() + example24_lines() if V055 else []
            if V056:
                extra = vector_lines_056() + example24c_lines()
            sys.stdout.write("\n".join(vector_lines() + example_lines() + extra + grid_lines()) + "\n")
            return 0
        if cmd == "fixtures":
            return write_fixtures_056() if V056 else (write_fixtures_055() if V055 else write_fixtures())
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
            return selfcheck_056(inputs) if V056 else (selfcheck_055(inputs) if V055 else selfcheck(inputs))
    except Fatal as e:
        print("fatal: %s" % e)
        return 3
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
