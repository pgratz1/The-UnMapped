#!/usr/bin/env python3
"""The test writer's independent reference for P6-07a, rock character (docs/specs/p6-07a-rock-character.md r1; generator
0.53.0, schema 29, world report v12). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py identity [--check] [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py vectors
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py fixtures
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py check-world DB [--tuning shipped|plain|forced|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py dump DB [--tuning ...]
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py census DIR [--jobs N] [--tuning ...]
    python3 -B worldgen/tests/reference/p6_07a_rock_reference.py selfcheck [--inputs DIR]

What it holds:
  - the tuning `derive.rock` (8): the 59 fields, their bounds and shipped values, the data check `rock_shares`, the
    fixtures rock-small, rock-plain and rock-forced (18.4);
  - the district field (5): s(t), the warp, the sites, the raw field at any map metre point (a scalar form that takes
    injected node values and sites, for the worked example of 5.4, and a numpy form for whole maps), the speckle pass;
  - the counts (6.1), mid-ranks (6.2), weights and pick (6.3), the draws (6.4), the floor (7);
  - the meta keys (9.3), the reader checks RK0 to RK6 (11), the `[rock]` lines of world report v12 (13);
  - the hand grids of worldgen/tests/data/rock/grids.txt (speckle and draw grids, each with hand-worked `expect`
    lines), and the golden files of 18.3;
  - `check-world DB`: on a 0.52.0 world (no `rock` stage) it computes the layer and the rows, runs its own reader on
    them and checks the invariants of 16; on a 0.53.0 world it compares the stored layer, rows and meta keys (and, with
    --cli, the `[rock]` lines of `report`) with the recomputation. The stage reads only the layers `elevation`, `water`
    and `ore`, which exist at 0.52.0, so a 0.52.0 world is its exact input;
  - `census DIR`: the targets RC3 to RC9 of 17 over the worlds `*.db` of a folder.
Readings where the spec is open are R-1 to R-n in docs/reviews/p6-07a-tests-notes.md (marked `R-n` below).
Integers only: numpy int64 arrays, `//` and `%` are floor division and its non-negative remainder for int64 (as the
spec's div and mod); no value below reaches 2^62. Never regenerate the golden file to make a C++ test pass.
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

import core_reference as core  # noqa: E402  (P0-01 stream_key, hash_at3)
import p0_world_check as pw  # noqa: E402  (the strict layer decoder, used by selfcheck to test the fast one)

VERSION = "0.53.0"
SCHEMA = 29
REPORT_HEADER = "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1) (P6-08d: v17); P6-08d (L-M1) (P6-08a: v16); P6-08a (L-M1) (P6-08c: v15)
STREAM_COUNT = 168
STREAMS = (("derive.rock.site", 166), ("derive.rock.warp", 167), ("derive.rock.draw", 168))
LAYER_ID = 20
LAYER_NAME = "rock_district"
U16 = 3   # P0-02 type code of u16
ALL_COMPOSITES = 5
ROCK_SQUARE_M, ROCK_JITTER_MIN_M, ROCK_JITTER_SPAN_M, ROCK_WARP_M, ROCK_WARP_WAVE_M = 640, 128, 384, 120, 400
CHARACTERS = ("bare", "boulder", "buttress", "pavement", "jointed", "scree")
TYPES = ("granite", "basalt", "banded", "limestone")
CHARACTER_COLOUR = ((200, 190, 170), (150, 120, 90), (170, 60, 50), (220, 210, 110), (70, 90, 170), (125, 125, 125))
TYPE_COLOUR = ((210, 140, 150), (50, 50, 60), (180, 150, 60), (235, 235, 215))
COMPOSITES = (("rock", 3, "rock character by district, shaded by slope"),
              ("rock_type", 4, "rock type by district, shaded by slope"))
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-07a-rock.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-07a-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "rock")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-07a", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_052 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-07b-val", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

# --- 8: the tuning --------------------------------------------------------------------------------------------------
FIELDS = [("steer", 0, 1, 1), ("reroll", 0, 1, 1), ("floor", 0, 1, 1)]   # (name, lo, hi, shipped), the order of 8
FIELDS += [(c + "_share", 0, 1000, v) for c, v in zip(CHARACTERS, (180, 180, 220, 120, 130, 170))]
_ROWS = {"bare": (400, 300, 300, 0), "boulder": (500, 150, 150, 200), "buttress": (250, 350, 300, 100),
         "pavement": (200, 0, 300, 500), "jointed": (250, 300, 350, 100), "scree": (300, 300, 250, 150)}
for _c in CHARACTERS:
    FIELDS += [("%s_%s" % (_c, _t), 0, 1000, v) for _t, v in zip(TYPES, _ROWS[_c])]
FIELDS += [(c + "_steep", -2000, 2000, v) for c, v in zip(CHARACTERS, (-200, -400, 500, -800, 300, 600))]
FIELDS += [(t + "_height", -2000, 2000, v) for t, v in zip(TYPES, (100, 0, 200, -600))]
FIELDS += [(t + "_ore", -2000, 2000, v) for t, v in zip(TYPES, (-200, 600, 0, -300))]
FIELDS += [("steer_min", 1, 1000, 250), ("steer_max", 1000, 10000, 2000), ("dens_low_share", 1, 999, 250),
           ("dens_low_min", 0, 4000, 100), ("dens_low_max", 0, 4000, 350), ("dens_high_min", 0, 4000, 700),
           ("dens_high_max", 0, 4000, 1600), ("rock_rise_mm", 1, 1000000, 6000), ("rock_height_mm", 0, 2000000, 500000),
           ("floor_min_cells", 1, 1600, 64), ("floor_characters", 0, 6, 6), ("floor_types", 0, 4, 4)]
FIELD_NAMES = tuple(f[0] for f in FIELDS)
assert len(FIELDS) == 59
EXTRA_META = ("lattice", "speckle_cells", "floor_applied")
META_KEYS = tuple(sorted("rock." + n for n in FIELD_NAMES + EXTRA_META))   # 9.3: in key order
FIXTURES = {   # 18.4: edits over the shipped values
    "small": {},
    "plain": {"steer": 0, "reroll": 0, "floor": 0},
    "forced": {"bare_share": 1000, "boulder_share": 0, "buttress_share": 0, "pavement_share": 0, "jointed_share": 0,
               "scree_share": 0, "floor_min_cells": 1},
}
FIXTURE_DIRS = {"small": "", "plain": "plain", "forced": "forced"}
REPORT_KEYS = ("districts", "lattice", "land_districts", "rock_districts", "rock_cells_permille", "by_character",
               "character_area_permille", "by_type", "type_area_permille", "same_character_pairs_permille",
               "same_type_pairs_permille", "density_p50", "speckle_cells", "pieces_extra", "floor_applied")


class Fatal(Exception):
    pass


def shipped_tuning():
    return {f[0]: f[3] for f in FIELDS}


def fixture_tuning(name):
    return dict(shipped_tuning(), **FIXTURES[name])


def fixture_path(name):
    sub = FIXTURE_DIRS[name]
    return os.path.join(DATA_DIR, sub, "derive", "rock.toml") if sub else os.path.join(DATA_DIR, "derive", "rock.toml")


def read_tuning_file(path):
    with open(path, "rb") as f:
        doc = tomllib.load(f)
    return {k: int(v) for k, v in doc.items() if k not in ("kind", "id", "schema")}


def tuning_for(name):
    if name in ("shipped",):
        return shipped_tuning()
    if name in FIXTURES:
        return fixture_tuning(name)
    t = read_tuning_file(os.path.join(name, "derive", "rock.toml") if os.path.isdir(name) else name)
    return t


def tuning_text(t, head):
    L = [head, 'kind = "derive"', 'id = "rock"', ""]
    L += ["%s = %d" % (n, t[n]) for n in FIELD_NAMES]
    return "\n".join(L) + "\n"


def rock_shares(t):
    """8: the data check `rock_shares`; '' when it passes, else every failing message joined by '; '."""
    out = []
    s = sum(t[c + "_share"] for c in CHARACTERS)
    if s != 1000:
        out.append("rock: character shares sum to %d, expected 1000" % s)
    for c in CHARACTERS:
        s = sum(t["%s_%s" % (c, ty)] for ty in TYPES)
        if s != 1000:
            out.append("rock: %s types sum to %d, expected 1000" % (c, s))
    if not (t["dens_low_min"] < t["dens_low_max"] <= t["dens_high_min"] < t["dens_high_max"]):
        out.append("rock: density bounds out of order")
    return "; ".join(out)


def bounds_problem(t):
    """The field bounds of 8 (the loader's; its message text is P6-05 8's and not spelled here: R-9)."""
    for n, lo, hi, _v in FIELDS:
        if n not in t:
            return "%s missing" % n
        if not lo <= t[n] <= hi:
            return "%s out of range" % n
    return ""


# --- 2, 5: the district field ---------------------------------------------------------------------------------------
def height_mm(e):
    return 40 * e if e > 0 else 100 * e


def lattice(n):
    L = (16 * n + 639) // 640
    if L * L > 65535:
        raise Fatal("rock: lattice %d too large" % L)
    return L


def keys(seed):
    return tuple(core.stream_key(seed, name) for name, _ in STREAMS)   # K_site, K_warp, K_draw


def s_weight(t):
    """5.1: smoothstep x 4096 for t in 0..399."""
    return (t * t * (1200 - 2 * t) * 4096) // 64000000


def node_value(k_warp, f, a, b):
    return core.hash_at3(k_warp, a, b, f) % 241 - 120


def site_offset(k_site, i, j):
    return 128 + core.hash_at3(k_site, i, j, 0) % 384, 128 + core.hash_at3(k_site, i, j, 1) % 384


def warp_scalar(v, f, X, Y):
    """5.1 with node values v(f, a, b)."""
    a, tx, b, ty = X // 400, X % 400, Y // 400, Y % 400
    sx, sy = s_weight(tx), s_weight(ty)
    A = v(f, a, b) * (4096 - sx) + v(f, a + 1, b) * sx
    B = v(f, a, b + 1) * (4096 - sx) + v(f, a + 1, b + 1) * sx
    W = A * (4096 - sy) + B * sy
    return (W + (1 << 23)) // (1 << 24)


def field_scalar(n, X, Y, v, off):
    """5.2: the raw field at map metres (X, Y), node values v(f, a, b) and site offsets off(i, j) injected.
    Returns (district, P, i0, j0, candidates) with candidates [(id, site, d2)] in id order."""
    L = lattice(n)
    top = 16 * n - 1
    px = min(max(X + warp_scalar(v, 0, X, Y), 0), top)
    py = min(max(Y + warp_scalar(v, 1, X, Y), 0), top)
    i0, j0 = px // 640, py // 640
    cands = []
    for j in (j0 - 1, j0, j0 + 1):
        for i in (i0 - 1, i0, i0 + 1):
            if 0 <= i < L and 0 <= j < L:
                ox, oy = off(i, j)
                sx, sy = 640 * i + ox, 640 * j + oy
                cands.append((j * L + i + 1, (sx, sy), (px - sx) ** 2 + (py - sy) ** 2))
    best = min(cands, key=lambda c: (c[2], c[0]))
    return best[0], (px, py), i0, j0, cands


def world_v(seed):
    kw = keys(seed)[1]
    cache = {}

    def v(f, a, b):
        k = (f, a, b)
        if k not in cache:
            cache[k] = node_value(kw, f, a, b)
        return cache[k]
    return v


def world_off(seed):
    ks = keys(seed)[0]
    cache = {}

    def off(i, j):
        if (i, j) not in cache:
            cache[(i, j)] = site_offset(ks, i, j)
        return cache[(i, j)]
    return off


def field_district(seed, n, X, Y):
    """`rock_field_district(seed, n, X, Y)` of 10."""
    return field_scalar(n, X, Y, world_v(seed), world_off(seed))[0]


def nearest_all_sites(n, X, Y, v, off):
    """The nearest of all L^2 sites to the warped point (the exactness claim of 5.2)."""
    L = lattice(n)
    top = 16 * n - 1
    px = min(max(X + warp_scalar(v, 0, X, Y), 0), top)
    py = min(max(Y + warp_scalar(v, 1, X, Y), 0), top)
    best = None
    for j in range(L):
        for i in range(L):
            ox, oy = off(i, j)
            d2 = (px - 640 * i - ox) ** 2 + (py - 640 * j - oy) ** 2
            if best is None or (d2, j * L + i + 1) < best:
                best = (d2, j * L + i + 1)
    return best[1]


class Field:
    """The whole-map field of one seed and size (numpy, int64)."""

    def __init__(self, seed, n):
        self.seed, self.n, self.L = seed, n, lattice(n)
        ks, kw, kd = keys(seed)
        self.k_draw = kd
        na = (16 * n - 1) // 400 + 2
        self.nodes = np.array([[[node_value(kw, f, a, b) for a in range(na)] for b in range(na)] for f in (0, 1)],
                              dtype=np.int64)   # [f][b][a]
        offs = [[site_offset(ks, i, j) for i in range(self.L)] for j in range(self.L)]
        self.site_x = np.array([[640 * i + offs[j][i][0] for i in range(self.L)] for j in range(self.L)], dtype=np.int64)
        self.site_y = np.array([[640 * j + offs[j][i][1] for i in range(self.L)] for j in range(self.L)], dtype=np.int64)
        self.S = np.array([s_weight(t) for t in range(400)], dtype=np.int64)

    def warp(self, f, X, Y):
        a, tx, b, ty = X // 400, X % 400, Y // 400, Y % 400
        sx, sy = self.S[tx], self.S[ty]
        v = self.nodes[f]
        A = v[b, a] * (4096 - sx) + v[b, a + 1] * sx
        B = v[b + 1, a] * (4096 - sx) + v[b + 1, a + 1] * sx
        W = A * (4096 - sy) + B * sy
        return (W + (1 << 23)) // (1 << 24)

    def raw(self, X, Y):
        """5.2 on arrays of map metres."""
        X = np.asarray(X, dtype=np.int64)
        Y = np.asarray(Y, dtype=np.int64)
        top = 16 * self.n - 1
        px = np.clip(X + self.warp(0, X, Y), 0, top)
        py = np.clip(Y + self.warp(1, X, Y), 0, top)
        i0, j0 = px // 640, py // 640
        L = self.L
        best_d = np.full(px.shape, np.iinfo(np.int64).max, dtype=np.int64)
        best_id = np.zeros(px.shape, dtype=np.int64)
        for dj in (-1, 0, 1):          # candidates in ascending id: j major, then i
            for di in (-1, 0, 1):
                i, j = i0 + di, j0 + dj
                okc = (i >= 0) & (i < L) & (j >= 0) & (j < L)
                ic, jc = np.clip(i, 0, L - 1), np.clip(j, 0, L - 1)
                d2 = (px - self.site_x[jc, ic]) ** 2 + (py - self.site_y[jc, ic]) ** 2
                better = okc & (d2 < best_d)   # strict: an equal d2 keeps the smaller id
                best_d = np.where(better, d2, best_d)
                best_id = np.where(better, j * L + i + 1, best_id)
        return best_id

    def layer(self):
        """5.3: R at the cell centres, then the speckle pass. Returns (F, R, speckle_cells) as (n, n) arrays."""
        n = self.n
        c = 16 * np.arange(n, dtype=np.int64) + 8
        R = self.raw(c[None, :].repeat(n, 0), c[:, None].repeat(n, 1))
        F, changed = speckle(R)
        return F, R, changed


def speckle(R):
    """5.3 (L-R2): a cell none of whose 4-neighbours inside the map holds its R value takes the value that occurs most
    often in R among those neighbours, ties to the smallest id; reads R only, one pass (vectorised over the four
    shifted copies, a missing neighbour outside the map counts nothing)."""
    R = np.asarray(R, dtype=np.int64)
    h, w = R.shape
    NONE = -1
    pad = np.full((h + 2, w + 2), NONE, dtype=np.int64)
    pad[1:-1, 1:-1] = R
    nb = [pad[:-2, 1:-1], pad[2:, 1:-1], pad[1:-1, :-2], pad[1:-1, 2:]]
    has_own = np.zeros(R.shape, dtype=bool)
    for a in nb:
        has_own |= (a == R)
    any_nb = np.zeros(R.shape, dtype=bool)
    for a in nb:
        any_nb |= (a != NONE)
    change = ~has_own & any_nb
    # votes: for each neighbour value, how many neighbours hold it; best = most votes, then smallest id
    best = np.full(R.shape, 1 << 40, dtype=np.int64)
    best_votes = np.zeros(R.shape, dtype=np.int64)
    for a in nb:
        votes = np.zeros(R.shape, dtype=np.int64)
        for b in nb:
            votes += (a == b) & (a != NONE)
        better = (a != NONE) & ((votes > best_votes) | ((votes == best_votes) & (a < best)))
        best = np.where(better, a, best)
        best_votes = np.where(better, votes, best_votes)
    F = np.where(change, best, R)
    return F, int(change.sum())


# --- 6.1: counts ----------------------------------------------------------------------------------------------------
def rock_mask(elev, water, t):
    e = np.asarray(elev, dtype=np.int64)
    hmm = np.where(e > 0, 40 * e, 100 * e)
    rise = np.zeros_like(hmm)
    rise[1:, :] = np.maximum(rise[1:, :], np.abs(hmm[1:, :] - hmm[:-1, :]))
    rise[:-1, :] = np.maximum(rise[:-1, :], np.abs(hmm[:-1, :] - hmm[1:, :]))
    rise[:, 1:] = np.maximum(rise[:, 1:], np.abs(hmm[:, 1:] - hmm[:, :-1]))
    rise[:, :-1] = np.maximum(rise[:, :-1], np.abs(hmm[:, :-1] - hmm[:, 1:]))
    land = (np.asarray(water) <= 1)
    rock = land & ((rise >= t["rock_rise_mm"]) | (hmm >= t["rock_height_mm"]))
    return hmm, land, rock


def counts(F, L, hmm, land, rock, ore):
    """Per district (index id - 1): cells, land_cells, rock_cells, H, O, S (6.1)."""
    k = L * L
    idx = (F - 1).ravel()
    cells = np.bincount(idx, minlength=k).astype(np.int64)
    landc = np.bincount(idx[land.ravel()], minlength=k).astype(np.int64)
    rockc = np.bincount(idx[rock.ravel()], minlength=k).astype(np.int64)
    hsum = np.zeros(k, dtype=np.int64)
    osum = np.zeros(k, dtype=np.int64)
    lm = land.ravel()
    np.add.at(hsum, idx[lm], np.maximum(hmm.ravel()[lm], 0))
    np.add.at(osum, idx[lm], np.asarray(ore, dtype=np.int64).ravel()[lm] * 1000)
    safe = np.maximum(landc, 1)
    H = np.where(landc > 0, hsum // safe, 0)
    O = np.where(landc > 0, osum // safe, 0)
    S = np.where(landc > 0, rockc * 1000 // safe, 0)
    return [dict(cells=int(cells[d]), land=int(landc[d]), rock=int(rockc[d]), H=int(H[d]), O=int(O[d]), S=int(S[d]))
            for d in range(k)]


# --- 6.2 to 7 ------------------------------------------------------------------------------------------------------
def mid_rank(values, v):
    """6.2 over the member values (v one of them)."""
    less = sum(1 for x in values if x < v)
    equal = sum(1 for x in values if x == v)
    return (2 * less + equal) * 1000 // (2 * len(values))


def mid_ranks(values, member):
    """Mid-rank of every entry; 500 for non-members. Counting by sort, the same numbers as mid_rank."""
    vals = sorted(v for v, m in zip(values, member) if m)
    n = len(vals)
    import bisect
    out = []
    for v, m in zip(values, member):
        if not m:
            out.append(500)
            continue
        less = bisect.bisect_left(vals, v)
        equal = bisect.bisect_right(vals, v) - less
        out.append((2 * less + equal) * 1000 // (2 * n))
    return out


def clamp(x, lo, hi):
    return max(lo, min(hi, x))


def char_weights(t, fs):
    out = []
    for c in CHARACTERS:
        fac = clamp(1000 + (t[c + "_steep"] * (fs - 500)) // 1000, t["steer_min"], t["steer_max"]) if t["steer"] else 1000
        out.append(t[c + "_share"] * fac)
    return out


def type_weights(t, c, fh, fo):
    out = []
    for ty in TYPES:
        if t["steer"]:
            fac = clamp(1000 + (t[ty + "_height"] * (fh - 500) + t[ty + "_ore"] * (fo - 500)) // 1000,
                        t["steer_min"], t["steer_max"])
        else:
            fac = 1000
        out.append(t["%s_%s" % (CHARACTERS[c], ty)] * fac)
    return out


def pick(w, h):
    """6.3: r = h mod T; the first index whose running sum exceeds r."""
    T = sum(w)
    if T <= 0:
        raise Fatal("rock: pick over a zero total")
    r = h % T
    run = 0
    for i, x in enumerate(w):
        run += x
        if run > r:
            return i
    raise AssertionError("unreachable")


def density(t, u):
    ls = t["dens_low_share"]
    if u < ls:
        return t["dens_low_min"] + (u * (t["dens_low_max"] - t["dens_low_min"])) // ls
    return t["dens_high_min"] + ((u - ls) * (t["dens_high_max"] - t["dens_high_min"])) // (1000 - ls)


def draws(L, t, feats, rocks, h):
    """6.4 and 7. feats[d] = (f_steep, f_height, f_ore), rocks[d] = rock_cells, h(i, j, k) the draw hash.
    Returns (rows [(character, rock_type, density, joint)], floor_applied)."""
    k = L * L
    ch, ty, de, jo = [0] * k, [0] * k, [0] * k, [0] * k
    for d in range(k):
        i, j = d % L, d // L
        fs, fh, fo = feats[d]
        wc = char_weights(t, fs)
        c = pick(wc, h(i, j, 0))
        if t["reroll"] and ((i >= 1 and c == ch[d - 1]) or (j >= 1 and c == ch[d - L])):
            c = pick(wc, h(i, j, 4))
        ch[d] = c
        wt = type_weights(t, c, fh, fo)
        y = pick(wt, h(i, j, 1))
        if t["reroll"] and ((i >= 1 and y == ty[d - 1]) or (j >= 1 and y == ty[d - L])):
            y = pick(wt, h(i, j, 5))
        ty[d] = y
        de[d] = density(t, h(i, j, 2) % 1000)
        jo[d] = h(i, j, 3) % 360
    applied = 0
    if t["floor"]:
        E = [d for d in range(k) if rocks[d] >= t["floor_min_cells"]]
        # 7.1 characters
        need = t["floor_characters"] - len({ch[d] for d in E})
        for c in range(6):
            if need <= 0:
                break
            if any(ch[d] == c for d in E):
                continue
            cnt = {}
            for d in E:
                cnt[ch[d]] = cnt.get(ch[d], 0) + 1
            donors = [d for d in E if cnt[ch[d]] >= 2]
            if not donors:
                break
            d = min(donors, key=lambda x: (-cnt[ch[x]], -rocks[x], x))
            i, j = d % L, d // L
            ch[d] = c
            ty[d] = pick(type_weights(t, c, feats[d][1], feats[d][2]), h(i, j, 6))
            need -= 1
            applied += 1
        # 7.2 types (R-2: "if there is none, stop" ends the type step, as it ends the character step)
        need = t["floor_types"] - len({ty[d] for d in E})
        for y in range(4):
            if need <= 0:
                break
            if any(ty[d] == y for d in E):
                continue
            cnt = {}
            for d in E:
                cnt[ty[d]] = cnt.get(ty[d], 0) + 1
            donors = [d for d in E if cnt[ty[d]] >= 2 and t["%s_%s" % (CHARACTERS[ch[d]], TYPES[y])] > 0]
            if not donors:
                break
            d = min(donors, key=lambda x: (-cnt[ty[x]], -rocks[x], x))
            ty[d] = y
            need -= 1
            applied += 1
    return [(ch[d], ty[d], de[d], jo[d]) for d in range(k)], applied


def world_hash(seed):
    kd = keys(seed)[2]
    return lambda i, j, k: core.hash_at3(kd, i, j, k)


# --- the stage on a world -------------------------------------------------------------------------------------------
class Result:
    pass


def derive(seed, n, elev, water, ore, t):
    """The whole stage: the layer F (n x n int64), the rows (10 columns), speckle_cells, floor_applied."""
    fld = Field(seed, n)
    L = fld.L
    F, R, speck = fld.layer()
    hmm, land, rock = rock_mask(elev.reshape(n, n), water.reshape(n, n), t)
    cs = counts(F, L, hmm, land, rock, ore.reshape(n, n))
    member = [c["land"] >= 1 for c in cs]
    fs = mid_ranks([c["S"] for c in cs], member)
    fh = mid_ranks([c["H"] for c in cs], member)
    fo = mid_ranks([c["O"] for c in cs], member)
    feats = list(zip(fs, fh, fo))
    picks, applied = draws(L, t, feats, [c["rock"] for c in cs], world_hash(seed))
    rows = []
    for d in range(L * L):
        i, j = d % L, d // L
        c = cs[d]
        rows.append((d + 1, int(fld.site_x[j, i]), int(fld.site_y[j, i]), c["cells"], c["land"], c["rock"]) + picks[d])
    r = Result()
    r.n, r.L, r.F, r.R, r.rows, r.speckle, r.applied, r.counts, r.feats = n, L, F, R, rows, speck, applied, cs, feats
    r.H = [c["H"] for c in cs]
    r.O = [c["O"] for c in cs]
    return r


def meta_values(t, res):
    m = {"rock." + k: t[k] for k in FIELD_NAMES}
    m["rock.lattice"], m["rock.speckle_cells"], m["rock.floor_applied"] = res.L, res.speckle, res.applied
    return [(k, str(m[k])) for k in META_KEYS]


# --- layers of a world file (P0-02 7) -------------------------------------------------------------------------------
def decode_fast(blob):
    """The delta-varint codec, vectorised; returns (tcode, width, height, int64 array). Assumes a valid blob."""
    version, tcode, codec, width, height, plen = struct.unpack("<HBBIIQ", blob[4:24])
    p = np.frombuffer(blob, dtype=np.uint8, offset=24)
    if codec == 0:
        size, signed = pw.TYPES[tcode][1], pw.TYPES[tcode][2]
        dt = {1: "i1" if signed else "u1", 2: "<i2" if signed else "<u2", 4: "<i4" if signed else "<u4"}[size]
        return tcode, width, height, np.frombuffer(blob, dtype=dt, offset=24).astype(np.int64)
    ends = (p & 0x80) == 0
    tok = np.concatenate(([0], np.cumsum(ends)[:-1]))   # token index of each byte
    starts = np.concatenate(([0], np.nonzero(ends)[0][:-1] + 1))
    pos = np.arange(len(p)) - starts[tok]
    if pos.max() > 8:
        raise ValueError("token too long for the fast decoder")
    vals = np.zeros(int(ends.sum()), dtype=np.uint64)
    np.add.at(vals, tok, (p & 0x7F).astype(np.uint64) << (7 * pos).astype(np.uint64))
    z = vals.astype(np.int64)
    prev1 = np.concatenate(([1], z[:-1]))
    prev2 = np.concatenate(([1, 1], z[:-2]))
    is_count = (prev1 == 0) & (prev2 != 0)
    # a zero value token followed by its count token: count + 1 zero deltas; other tokens: one delta
    rep = np.where(is_count, 0, 1)
    zero_tok = (z == 0) & ~is_count
    cnt_of_zero = np.concatenate((z[1:], [0]))
    rep = np.where(zero_tok, cnt_of_zero + 1, rep)
    d = (z >> 1) ^ -(z & 1)
    deltas = np.repeat(np.where(zero_tok, 0, d), rep)
    vals = np.cumsum(deltas)
    if len(vals) != width * height:
        raise ValueError("element count")
    return tcode, width, height, vals


def encoded_size(values):
    """Bytes of the delta-varint payload of an integer sequence (RC9), plus the 24-byte header."""
    v = np.asarray(values, dtype=np.int64).ravel()
    d = np.diff(np.concatenate(([0], v)))
    z = np.where(d >= 0, 2 * d, -2 * d - 1)
    nz = z != 0
    lens = np.ones(len(z), dtype=np.int64)
    for b in range(1, 10):
        lens += (z >> (7 * b)) > 0
    total = int(lens[nz].sum())
    # zero runs: one zero token, then a count token of run-1
    edges = np.diff(np.concatenate(([0], (~nz).astype(np.int8), [0])))
    run_starts, run_ends = np.nonzero(edges == 1)[0], np.nonzero(edges == -1)[0]
    for r in run_ends - run_starts:
        x = int(r) - 1
        total += 1 + max(1, (x.bit_length() + 6) // 7)
    return total + 24


class World:
    pass


def load_world(path):
    c = sqlite3.connect("file:%s?mode=ro&immutable=1" % os.path.abspath(path), uri=True)
    try:
        w = World()
        w.path = path
        w.meta = dict(c.execute("SELECT key, value FROM meta").fetchall())
        w.seed = int(w.meta["seed"])
        w.stages = w.meta.get("stages", "").split(",")
        w.version = w.meta.get("generator_version", "")
        w.layers = {}
        for name, data in c.execute("SELECT name, data FROM layer ORDER BY id"):
            if name in ("elevation", "water", "ore", LAYER_NAME):
                tc, wd, ht, vals = decode_fast(bytes(data))
                w.layers[name] = (tc, wd, ht, vals)
        w.n = w.layers["elevation"][1]
        has_table = c.execute("SELECT count(*) FROM sqlite_schema WHERE name = 'rock_district'").fetchone()[0]
        w.stored_rows = [tuple(r) for r in c.execute("SELECT * FROM rock_district ORDER BY id")] if has_table else None
    finally:
        c.close()
    return w


def world_layers(w):
    return w.layers["elevation"][3], w.layers["water"][3], w.layers["ore"][3]


# --- 11: the reader checks ------------------------------------------------------------------------------------------
P = "rock_district: "


def tuning_from_meta(meta):
    t = {}
    for n in FIELD_NAMES:
        v = meta.get("rock." + n)
        try:
            iv = int(v)
        except (TypeError, ValueError):
            return None
        if str(iv) != v:
            return None
        t[n] = iv
    return t


def tables_problem(seed, n, stages, meta, rows, layer, elev, water, ore):
    """RK0 to RK6 on a model world: rows a list of 10-tuples, layer an int64 array of n*n or None. '' when it passes."""
    ran = "rock" in stages
    if not ran:
        if rows or layer is not None:
            return P + "rows or layer in a world without rock"
        return ""
    if not rows or layer is None:
        return P + "the world ran rock but has no rows or no layer"
    t = tuning_from_meta(meta)
    if t is None:
        return "meta_value_invalid"   # 9.3 (R-8: the reader's own code, not an RK message)
    L = lattice(n)
    if meta.get("rock.lattice") != str(L):
        return "meta_value_invalid"   # R-8
    # RK1
    for k, r in enumerate(rows):
        if r[0] != k + 1 or r[0] > L * L:
            return P + "r%d is out of place" % r[0]
    if len(rows) != L * L:
        return P + "r%d is out of place" % (len(rows) + 1)   # R-7: a missing tail names the first missing id
    # RK2
    for r in rows:
        rid, sx, sy, cells, landc, rockc, ch, ty, de, jo = r
        i, j = (rid - 1) % L, (rid - 1) // L
        okv = (0 <= ch <= 5 and 0 <= ty <= 3 and t["dens_low_min"] <= de < t["dens_high_max"] and 0 <= jo <= 359 and
               640 * i + 128 <= sx <= 640 * i + 511 and 640 * j + 128 <= sy <= 640 * j + 511 and
               0 <= rockc <= landc <= cells)
        if not okv:
            return P + "r%d has a bad value" % rid
    # RK3
    lay = np.asarray(layer, dtype=np.int64)
    if lay.size != n * n:
        return P + "layer has a bad value at (0, 0)"   # R-10: a wrong size names the first cell
    bad = np.nonzero((lay < 1) | (lay > L * L))[0]
    if len(bad):
        c = int(bad[0])
        return P + "layer has a bad value at (%d, %d)" % (c % n, c // n)
    # RK4
    hmm, land, rock = rock_mask(np.asarray(elev).reshape(n, n), np.asarray(water).reshape(n, n), t)
    cs = counts(lay.reshape(n, n), L, hmm, land, rock, np.asarray(ore).reshape(n, n))
    for r in rows:
        c = cs[r[0] - 1]
        if (r[3], r[4], r[5]) != (c["cells"], c["land"], c["rock"]):
            return P + "r%d has bad counts" % r[0]
    # RK5
    res = derive(seed, n, elev, water, ore, t)
    diff = np.nonzero(res.F.ravel() != lay)[0]
    if len(diff):
        c = int(diff[0])
        return P + "layer differs from the field at (%d, %d)" % (c % n, c // n)
    if meta.get("rock.speckle_cells") != str(res.speckle):
        return P + "layer differs from the field at (0, 0)"   # R-11: speckle_cells alone names no cell
    # RK6
    for r, e in zip(rows, res.rows):
        if tuple(r) != tuple(e):
            return P + "r%d has bad values" % r[0]
    if meta.get("rock.floor_applied") != str(res.applied):
        return P + "r1 has bad values"   # R-11
    return ""


# --- 13: the [rock] lines -------------------------------------------------------------------------------------------
def components(F):
    """4-connected components of equal value (label propagation with pointer jumping)."""
    F = np.asarray(F)
    h, w = F.shape
    lab = np.arange(h * w, dtype=np.int64).reshape(h, w)
    while True:
        new = lab.copy()
        same = F[1:, :] == F[:-1, :]
        new[1:, :] = np.where(same, np.minimum(new[1:, :], lab[:-1, :]), new[1:, :])
        new[:-1, :] = np.where(same, np.minimum(new[:-1, :], lab[1:, :]), new[:-1, :])
        same = F[:, 1:] == F[:, :-1]
        new[:, 1:] = np.where(same, np.minimum(new[:, 1:], lab[:, :-1]), new[:, 1:])
        new[:, :-1] = np.where(same, np.minimum(new[:, :-1], lab[:, 1:]), new[:, :-1])
        flat = new.ravel()
        flat = flat[flat]
        new = flat.reshape(h, w)
        if np.array_equal(new, lab):
            break
        lab = new
    return int((lab.ravel() == np.arange(h * w)).sum())


def rock_lines(rows, L, speckle_cells, applied, F):
    rockd = [r for r in rows if r[5] >= 1]
    land_sum = sum(r[4] for r in rows)
    rock_sum = sum(r[5] for r in rows)
    byc = [sum(1 for r in rockd if r[6] == c) for c in range(6)]
    cap = [sum(r[5] for r in rows if r[6] == c) * 1000 // rock_sum if rock_sum else 0 for c in range(6)]
    byt = [sum(1 for r in rockd if r[7] == y) for y in range(4)]
    tap = [sum(r[5] for r in rows if r[7] == y) * 1000 // rock_sum if rock_sum else 0 for y in range(4)]
    pairs = samec = samet = 0
    for r in rows:
        d = r[0] - 1
        i, j = d % L, d // L
        for o in ((d + 1) if i + 1 < L else None, (d + L) if j + 1 < L else None):
            if o is None:
                continue
            q = rows[o]
            if r[5] >= 1 and q[5] >= 1:
                pairs += 1
                samec += r[6] == q[6]
                samet += r[7] == q[7]
    dens = sorted(r[8] for r in rockd)
    p50 = dens[(len(dens) - 1) // 2] if dens else 0
    pieces = components(F) - sum(1 for r in rows if r[3] >= 1)
    j = "/".join
    return ["[rock]", "districts = %d" % (L * L), "lattice = %d" % L,
            "land_districts = %d" % sum(1 for r in rows if r[4] >= 1), "rock_districts = %d" % len(rockd),
            "rock_cells_permille = %d" % (rock_sum * 1000 // land_sum if land_sum else 0),
            "by_character = %s" % j(map(str, byc)), "character_area_permille = %s" % j(map(str, cap)),
            "by_type = %s" % j(map(str, byt)), "type_area_permille = %s" % j(map(str, tap)),
            "same_character_pairs_permille = %d" % (samec * 1000 // pairs if pairs else 0),
            "same_type_pairs_permille = %d" % (samet * 1000 // pairs if pairs else 0),
            "density_p50 = %d" % p50, "speckle_cells = %d" % speckle_cells, "pieces_extra = %d" % pieces,
            "floor_applied = %d" % applied]


# --- hashes ---------------------------------------------------------------------------------------------------------
def table_hash(rows, ncols=10):
    h = hashlib.sha256(struct.pack("<Q", ncols))
    for r in rows:
        for v in r:
            h.update(b"\x01" + struct.pack("<q", v))
    return h.hexdigest()


def layer_hash(F, n):
    h = hashlib.sha256(struct.pack("<IIB", n, n, U16))
    h.update(np.asarray(F, dtype="<u2").ravel().tobytes())
    return h.hexdigest()


# --- hand grids (worldgen/tests/data/rock/grids.txt) ----------------------------------------------------------------
def parse_grids(path=GRIDS):
    grids = []
    g = None
    with open(path, encoding="ascii") as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            tok = line.split()
            if tok[0] == "grid":
                g = {"kind": tok[1], "name": tok[2], "R": [], "F": [], "set": {}, "district": {}, "draw": {},
                     "expect": {}, "speckle": None, "applied": None, "L": None}
                if tok[1] == "draws":
                    g["L"] = int(tok[3])
            elif tok[0] == "R":
                g["R"].append([int(x) for x in tok[1:]])
            elif tok[0] == "F":
                g["F"].append([int(x) for x in tok[1:]])
            elif tok[0] == "speckle":
                g["speckle"] = int(tok[1])
            elif tok[0] == "set":
                g["set"][tok[1]] = int(tok[2])
            elif tok[0] == "district":   # district <id> <rock_cells> <f_steep> <f_height> <f_ore>
                g["district"][int(tok[1])] = tuple(int(x) for x in tok[2:6])
            elif tok[0] == "draw":       # draw <i> <j> <k> <hash>
                g["draw"][(int(tok[1]), int(tok[2]), int(tok[3]))] = int(tok[4])
            elif tok[0] == "expect":     # expect <id> <character> <rock_type> <density> <joint>
                g["expect"][int(tok[1])] = tuple(int(x) for x in tok[2:6])
            elif tok[0] == "applied":
                g["applied"] = int(tok[1])
            elif tok[0] == "end":
                grids.append(g)
                g = None
            else:
                raise ValueError("grids.txt: unknown line %r" % line)
    return grids


def grid_result(g):
    if g["kind"] == "speckle":
        F, n = speckle(np.array(g["R"], dtype=np.int64))
        return [list(map(int, row)) for row in F], n
    L = g["L"]
    t = dict(shipped_tuning(), **g["set"])
    feats = [g["district"].get(d + 1, (0, 500, 500, 500))[1:] for d in range(L * L)]
    rocks = [g["district"].get(d + 1, (0, 500, 500, 500))[0] for d in range(L * L)]
    rows, applied = draws(L, t, feats, rocks, lambda i, j, k: g["draw"].get((i, j, k), 0))
    return rows, applied


def grid_lines(grids=None):
    out = []
    for g in grids if grids is not None else parse_grids():
        if g["kind"] == "speckle":
            F, n = grid_result(g)
            out.append("grid %s speckle %d F %s" % (g["name"], n, " / ".join(" ".join(map(str, r)) for r in F)))
        else:
            rows, applied = grid_result(g)
            out.append("grid %s applied %d rows %s" % (g["name"], applied,
                                                      " / ".join("%d %d %d %d" % r for r in rows)))
    return out


def grid_failures(grids=None):
    fails = []
    for g in grids if grids is not None else parse_grids():
        if g["kind"] == "speckle":
            F, n = grid_result(g)
            if F != g["F"] or n != g["speckle"]:
                fails.append("grid %s: speckle %d F %s, hand %d %s" % (g["name"], n, F, g["speckle"], g["F"]))
        else:
            rows, applied = grid_result(g)
            if applied != g["applied"]:
                fails.append("grid %s: applied %d, hand %d" % (g["name"], applied, g["applied"]))
            for d, e in g["expect"].items():
                if rows[d - 1] != e:
                    fails.append("grid %s: district %d %s, hand %s" % (g["name"], d, rows[d - 1], e))
            if len(g["expect"]) != g["L"] ** 2:
                fails.append("grid %s: not every district has a hand-worked line" % g["name"])
    return fails


# --- vectors ----------------------------------------------------------------------------------------------------------
VECTOR_SEEDS = (0, 42)
VECTOR_SIZES = (512, 1024)
VECTOR_NODES = ((0, 0), (1, 0), (0, 1), (5, 7), (20, 20), (41, 41))
VECTOR_SQUARES = ((0, 0), (1, 0), (0, 1), (12, 12), (25, 25), (7, 19))
VECTOR_POINTS = ((0, 0), (8, 8), (639, 639), (640, 640), (1608, 600), (4000, 4001), (8191, 8191), (8191, 0), (0, 8191),
                 (12345, 6789), (16383, 16383), (16383, 0), (399, 400), (400, 399), (10000, 3))
RANK_VECTORS = ((0, 0, 0, 0, 0, 0, 120, 300, 300, 610), (5,), (7, 7), (3, 1, 2), (-5, 0, 5, 5, 5, 9))
PICK_VECTORS = (((167400, 154800, 258500, 86400, 143650, 205700), (0, 600000, 1016449, 1016450, 167399, 167400)),
                ((0, 5, 0, 5), (0, 4, 5, 9, 10)), ((1,), (0, 7, (1 << 64) - 1)),
                ((400, 300, 300, 0), ((1 << 64) - 1, 699, 700, 999)))
DENSITY_US = (0, 120, 249, 250, 640, 999)
STEER_FS = (0, 1, 250, 499, 500, 501, 850, 999)


def vector_lines():
    t = shipped_tuning()
    L = ["s %d %d" % (x, s_weight(x)) for x in range(400)]
    for seed in VECTOR_SEEDS:
        ks, kw, kd = keys(seed)
        L.append("keys %d %d %d %d" % (seed, ks, kw, kd))
        for a, b in VECTOR_NODES:
            L.append("node %d %d %d %d %d" % (seed, a, b, node_value(kw, 0, a, b), node_value(kw, 1, a, b)))
        for i, j in VECTOR_SQUARES:
            ox, oy = site_offset(ks, i, j)
            L.append("site %d %d %d %d %d" % (seed, i, j, 640 * i + ox, 640 * j + oy))
        v, off = world_v(seed), world_off(seed)
        for n in VECTOR_SIZES:
            for X, Y in VECTOR_POINTS:
                if X > 16 * n - 1 or Y > 16 * n - 1:
                    continue
                d, (px, py), _, _, _ = field_scalar(n, X, Y, v, off)
                L.append("field %d %d %d %d %d %d %d %d %d" % (seed, n, X, Y, warp_scalar(v, 0, X, Y),
                                                            warp_scalar(v, 1, X, Y), px, py, d))
    for n in (1, 40, 41, 512, 1024, 2048, 4096):
        L.append("lattice %d %d" % (n, lattice(n)))
    for vals in RANK_VECTORS:
        L.append("rank %s : %s" % (" ".join(map(str, vals)), " ".join(str(mid_rank(vals, v)) for v in vals)))
    for w, hs in PICK_VECTORS:
        for h in hs:
            L.append("pick %s : %d %d" % (" ".join(map(str, w)), h, pick(w, h)))
    for u in DENSITY_US:
        L.append("density %d %d" % (u, density(t, u)))
    for fs in STEER_FS:
        L.append("weights_character %d %s" % (fs, " ".join(map(str, char_weights(t, fs)))))
    for c in range(6):
        for fh, fo in ((500, 500), (0, 999), (999, 0), (999, 999), (0, 0), (250, 750)):
            L.append("weights_type %d %d %d %s" % (c, fh, fo, " ".join(map(str, type_weights(t, c, fh, fo)))))
    return L


def example_54():
    """5.4: the worked example with the spec's invented draws. Returns (w0, w1, district, P, candidates)."""
    xv = {(4, 1): 30, (5, 1): -60, (4, 2): 90, (5, 2): 0}

    def v(f, a, b):
        return xv[(a, b)] if f == 0 else -45
    offs = {(1, 0): (500, 300), (2, 0): (130, 400), (3, 0): (200, 200), (1, 1): (300, 150), (2, 1): (450, 140),
            (3, 1): (128, 128)}
    X, Y = 16 * 100 + 8, 16 * 37 + 8
    d, P_, i0, j0, cands = field_scalar(1024, X, Y, v, lambda i, j: offs[(i, j)])
    return warp_scalar(v, 0, X, Y), warp_scalar(v, 1, X, Y), d, P_, (i0, j0), cands


def example_lines():
    w0, w1, d, P_, ij, cands = example_54()
    out = ["example54 warp %d %d point %d %d square %d %d district %d" % (w0, w1, P_[0], P_[1], ij[0], ij[1], d)]
    out += ["example54 candidate %d %d %d %d" % (c[0], c[1][0], c[1][1], c[2]) for c in cands]
    return out


def data_lines():
    L = []
    t = shipped_tuning()
    cases = [("shipped", {}), ("character_sum", {"bare_share": 181}), ("type_sum", {"scree_limestone": 151}),
             ("two_rows", {"bare_granite": 0, "pavement_banded": 299}), ("density_equal", {"dens_low_min": 350}),
             ("density_touch", {"dens_low_max": 700}), ("density_order", {"dens_high_min": 1600}),
             ("all_three", {"boulder_share": 0, "jointed_basalt": 0, "dens_high_max": 100})]
    for name, edits in cases:
        L.append("rock_shares %s : %s" % (name, rock_shares(dict(t, **edits)) or "ok"))
    return L


# --- the reader lines (11) on a corrupt copy of rock-small seed 0 at 512 ----------------------------------------------
def corruption_targets(res):
    """Where each corruption of 18.1 lands on a world: the first rock district, cell (3, 2), and the first cell in
    index order whose east neighbour lies in another district (R-12)."""
    rid = next(r[0] for r in res.rows if r[5] >= 1)
    F = res.F.ravel()
    n = res.n
    k = next(c for c in range(n * n) if c % n < n - 1 and F[c] != F[c + 1])
    return rid, k


def corruptions(w, res, t):
    """(name, target text, stages, meta, rows, layer) for each corrupt copy; the C++ test builds the same copies."""
    rid, k = corruption_targets(res)
    n, L = res.n, res.L
    rows = [list(r) for r in res.rows]
    meta = dict(meta_values(t, res))
    stages = list(w.stages) + (["rock"] if "rock" not in w.stages else [])
    F = res.F.ravel().copy()
    out = []

    def add(name, target, st=None, mt=None, rw=None, ly=None):
        out.append((name, target, st if st is not None else stages, mt if mt is not None else meta,
                    rw if rw is not None else [tuple(r) for r in rows], ly if ly is not None else F))

    def row_edit(col, value, at=rid):
        rw = [list(r) for r in rows]
        rw[at - 1][col] = value
        return [tuple(r) for r in rw]
    add("pass", "-")
    add("rk0_no_stage", "-", st=[s for s in stages if s != "rock"])
    add("rk0_no_rows", "-", rw=[])
    add("rk1_gap", "r5", rw=[tuple(r) for r in rows if r[0] != 5])
    add("rk1_tail", "r%d" % (L * L), rw=[tuple(r) for r in rows if r[0] != L * L])
    add("rk2_character", "r%d" % rid, rw=row_edit(6, 6))
    add("rk2_type", "r%d" % rid, rw=row_edit(7, -1))
    add("rk2_density_high", "r%d" % rid, rw=row_edit(8, t["dens_high_max"]))
    add("rk2_density_low", "r%d" % rid, rw=row_edit(8, t["dens_low_min"] - 1))
    add("rk2_joint", "r%d" % rid, rw=row_edit(9, 360))
    i = (rid - 1) % L
    add("rk2_site", "r%d" % rid, rw=row_edit(1, 640 * i + 127))
    add("rk2_rock_over_land", "r%d" % rid, rw=row_edit(5, rows[rid - 1][4] + 1))
    ly = F.copy()
    ly[2 * n + 3] = 0
    add("rk3_zero", "(3, 2)", ly=ly)
    ly = F.copy()
    ly[2 * n + 3] = L * L + 1
    add("rk3_over", "(3, 2)", ly=ly)
    add("rk4_cells", "r%d" % rid, rw=row_edit(3, rows[rid - 1][3] + 1))
    # RK5: cell k takes its east neighbour's district, and both rows' counts follow
    hmm, land, rock = rock_mask(world_layers(w)[0].reshape(n, n), world_layers(w)[1].reshape(n, n), t)
    a, b = int(F[k]), int(F[k + 1])
    ly = F.copy()
    ly[k] = b
    rw = [list(r) for r in rows]
    lk, rk = int(land.ravel()[k]), int(rock.ravel()[k])
    rw[a - 1][3] -= 1
    rw[a - 1][4] -= lk
    rw[a - 1][5] -= rk
    rw[b - 1][3] += 1
    rw[b - 1][4] += lk
    rw[b - 1][5] += rk
    add("rk5_cell", "(%d, %d)" % (k % n, k // n), rw=[tuple(r) for r in rw], ly=ly)
    add("rk6_joint", "r%d" % rid, rw=row_edit(9, (rows[rid - 1][9] + 1) % 360))
    add("rk6_meta_steer", "-", mt=dict(meta, **{"rock.steer": "0"}))
    return out


def reader_lines(w, res, t):
    out = []
    e, wa, o = world_layers(w)
    for name, target, st, mt, rw, ly in corruptions(w, res, t):
        msg = tables_problem(w.seed, res.n, st, mt, rw, ly, e, wa, o)
        out.append("reader %s %s : %s" % (name, target, msg or "ok"))
    return out


# --- world lines and the golden files -------------------------------------------------------------------------------
GOLDEN_CASES = ([("rock-small-%d-512" % s, "small", "shipped-%d-512" % s) for s in range(5)] +
                [("shipped-%d-1024" % s, "shipped", "shipped-%d-1024" % s) for s in range(2)])
IDENTITY_CASES = ("shipped-0-1024", "shipped-1-1024")
READER_CASE = "rock-small-0-512"


def world_lines(name, w, t):
    e, wa, o = world_layers(w)
    res = derive(w.seed, w.n, e, wa, o, t)
    p = tables_problem(w.seed, w.n, list(w.stages) + ["rock"], dict(meta_values(t, res)), res.rows, res.F.ravel(), e, wa, o)
    if p:
        raise Fatal("%s: the reference's own rows fail its reader: %s" % (name, p))
    out = ["case %s rows %d" % (name, len(res.rows)), "case %s table rock_district %s" % (name, table_hash(res.rows)),
           "case %s layer rock_district %s" % (name, layer_hash(res.F, w.n))]
    out += ["case %s meta %s %s" % (name, k, v) for k, v in meta_values(t, res) if k in
            ("rock.lattice", "rock.speckle_cells", "rock.floor_applied")]
    out += ["case %s %s" % (name, ln) for ln in rock_lines(res.rows, res.L, res.speckle, res.applied, res.F)[1:]]
    for d in (1, res.L + 2, res.L * res.L // 2, res.L * res.L):
        out.append("case %s row %s" % (name, " ".join(map(str, res.rows[d - 1]))))
    return out, res


def golden_text(inputs=INPUTS):
    L = ["# P6-07a rock character: golden vectors (docs/specs/p6-07a-rock-character.md r1, 18.3).",
         "# Written by worldgen/tests/reference/p6_07a_rock_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.52.0 input worlds (the stage reads only the layers elevation, water and ore, which",
         "# exist at 0.52.0, so a 0.52.0 world is its exact input): `generate --seed S --map-size Z --data game/data`.",
         "# rock-small (18.4) holds the shipped values, so its worlds are the shipped worlds at 512.",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant layer_id %d" % LAYER_ID,
         "constant all_composites %d" % ALL_COMPOSITES, "constant square_m %d" % ROCK_SQUARE_M,
         "constant jitter_min_m %d" % ROCK_JITTER_MIN_M, "constant jitter_span_m %d" % ROCK_JITTER_SPAN_M,
         "constant warp_m %d" % ROCK_WARP_M, "constant warp_wave_m %d" % ROCK_WARP_WAVE_M]
    L += ["stream %s %d" % s for s in STREAMS]
    L += ["code character %d %s %d %d %d" % ((c, CHARACTERS[c]) + CHARACTER_COLOUR[c]) for c in range(6)]
    L += ["code type %d %s %d %d %d" % ((y, TYPES[y]) + TYPE_COLOUR[y]) for y in range(4)]
    L += ["code composite %s %d %s" % c for c in COMPOSITES]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    for fx in ("plain", "forced"):
        L += ["fixture %s %s %d" % (fx, k, v) for k, v in sorted(FIXTURES[fx].items())]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += ["report_key %s" % k for k in REPORT_KEYS]
    L += data_lines() + vector_lines() + example_lines() + grid_lines()
    for name, tname, inp in GOLDEN_CASES:
        path = os.path.join(inputs, inp + ".db")
        if not os.path.exists(path):
            raise Fatal("missing input world %s" % path)
        w = load_world(path)
        t = tuning_for(tname)
        lines, res = world_lines(name, w, t)
        L += lines
        if name == READER_CASE:
            L += reader_lines(w, res, t)
    return "\n".join(L) + "\n"


def detail_lines(path, cli):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    drop = ("file ", "schema ", "table meta ", "table layer ", "table rock_district ", "layer rock_district ")
    return [ln for ln in r.stdout.splitlines() if not ln.startswith(drop)]


def identity_text(inputs=INPUTS, cli=CLI_052):
    L = ["# P6-07a identity golden (docs/specs/p6-07a-rock-character.md 16 invariant 4, 17 RC2, 18.3).",
         "# Recorded from generator 0.52.0 (schema 28) before the P6-07a change, with worldgen-cli 0.52.0",
         "# linux-gcc-release: generate --seed S --map-size 1024 --data game/data, S = 0 and 1, then",
         "# `hash --db <world> --detail` without the lines that move by design at 0.53.0: `file`, `schema`, `table meta`",
         "# and `table layer` (R-13: the table that holds every layer's blob gains the new layer's row). A 0.53.0 world",
         "# gives these lines once its new lines (`table rock_district`, `layer rock_district`) are left out.",
         "# Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history --level",
         "# <level>` without its generator_version line>. Never re-recorded from a later generator."]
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


# --- check-world, dump ----------------------------------------------------------------------------------------------
def invariant_failures(res):
    """16 invariants 1 and 3 on a computed result (2 is RK5 and RK6, 5 needs two runs)."""
    f = []
    n, L = res.n, res.L
    F = res.F
    if not ((F >= 1) & (F <= L * L)).all():
        f.append("1: a cell outside 1..L^2")
    if sum(r[3] for r in res.rows) != n * n:
        f.append("1: cells do not sum to N^2")
    if [r[0] for r in res.rows] != list(range(1, L * L + 1)):
        f.append("1: rows not 1..L^2")
    if n >= 3:
        c = F[1:-1, 1:-1]
        up, dn, lf, rt = F[:-2, 1:-1], F[2:, 1:-1], F[1:-1, :-2], F[1:-1, 2:]
        if ((up == dn) & (up == lf) & (up == rt) & (up != c)).any():
            f.append("3: a cell whose four neighbours share another district")
    return f


def check_world(path, tname, cli=None):
    w = load_world(path)
    t = tuning_for(tname)
    e, wa, o = world_layers(w)
    res = derive(w.seed, w.n, e, wa, o, t)
    fails = invariant_failures(res)
    if "rock" in w.stages:
        stored = w.layers.get(LAYER_NAME)
        p = tables_problem(w.seed, w.n, w.stages, w.meta, w.stored_rows or [], stored[3] if stored else None, e, wa, o)
        if p:
            fails.append("reader: " + p)
        if stored is None or not np.array_equal(stored[3], res.F.ravel()):
            fails.append("layer differs from the reference")
        if [tuple(r) for r in (w.stored_rows or [])] != res.rows:
            fails.append("rows differ from the reference")
        for k, v in meta_values(t, res):
            if w.meta.get(k) != v:
                fails.append("meta %s = %r, reference %s" % (k, w.meta.get(k), v))
        if cli:
            r = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True).stdout
            got = r.split("\n[rock]\n", 1)
            want = rock_lines(res.rows, res.L, res.speckle, res.applied, res.F)
            if len(got) != 2 or ["[rock]"] + got[1].rstrip("\n").split("\n")[:len(want) - 1] != want:
                fails.append("report [rock] lines differ from the reference")
            if not r.startswith(REPORT_HEADER + "\n"):
                fails.append("report header is not %s" % REPORT_HEADER)
    else:
        p = tables_problem(w.seed, w.n, w.stages + ["rock"], dict(meta_values(t, res)), res.rows, res.F.ravel(), e, wa, o)
        if p:
            fails.append("own reader: " + p)
    for x in fails:
        print("FAIL %s: %s" % (path, x))
    print("%s: %s (%d districts, speckle %d, floor %d)" % (path, "ok" if not fails else "FAILED", len(res.rows),
                                                          res.speckle, res.applied))
    return 1 if fails else 0


def dump(path, tname):
    w = load_world(path)
    t = tuning_for(tname)
    e, wa, o = world_layers(w)
    res = derive(w.seed, w.n, e, wa, o, t)
    print("# id site_x site_y cells land_cells rock_cells character rock_type density joint | f_steep f_height f_ore")
    for r, fe in zip(res.rows, res.feats):
        print(" ".join(map(str, r)), "|", " ".join(map(str, fe)))
    for k, v in meta_values(t, res):
        print("%s = %s" % (k, v))
    print("\n".join(rock_lines(res.rows, res.L, res.speckle, res.applied, res.F)))
    return 0


# --- census (17: RC3 to RC9) ----------------------------------------------------------------------------------------
def census_one(args):
    path, tname = args
    w = load_world(path)
    t = tuning_for(tname)
    e, wa, o = world_layers(w)
    res = derive(w.seed, w.n, e, wa, o, t)
    lines = rock_lines(res.rows, res.L, res.speckle, res.applied, res.F)
    kv = dict(ln.split(" = ", 1) for ln in lines[1:])
    rows = res.rows
    rockd = [r for r in rows if r[5] >= 1]
    # RC6: thirds of the rock districts by H and by O (R-14: per world, sorted by (value, id), n div 3 at each end)
    def thirds(vals):
        order = sorted(rockd, key=lambda r: (vals[r[0] - 1], r[0]))
        k = len(order) // 3
        return order[:k], order[len(order) - k:] if k else []
    loH, hiH = thirds(res.H)
    loO, hiO = thirds(res.O)

    def area(ds, ty):
        return sum(r[5] for r in ds if r[7] == ty), sum(r[5] for r in ds)
    E = [r for r in rows if r[5] >= 64]
    out = {"seed": w.seed, "n": w.n, "pieces_extra": int(kv["pieces_extra"]),
           "land_sizes": [r[3] for r in rows if r[4] >= 1],
           "char_area": [sum(r[5] for r in rows if r[6] == c) for c in range(6)],
           "type_area": [sum(r[5] for r in rows if r[7] == y) for y in range(4)],
           "same_c": 0, "same_t": 0, "pairs": 0,
           "lime_lo": area(loH, 3), "lime_hi": area(hiH, 3), "bas_lo": area(loO, 1), "bas_hi": area(hiO, 1),
           "chars64": len({r[6] for r in E}), "types64": len({r[7] for r in E}), "applied": res.applied,
           "rock_permille": int(kv["rock_cells_permille"]), "speckle": res.speckle,
           "layer_bytes": encoded_size(res.F), "rows": len(rows), "rock_districts": len(rockd)}
    L = res.L
    for r in rows:
        d = r[0] - 1
        for o2 in ((d + 1) if d % L + 1 < L else None, (d + L) if d // L + 1 < L else None):
            if o2 is not None and r[5] >= 1 and rows[o2][5] >= 1:
                out["pairs"] += 1
                out["same_c"] += r[6] == rows[o2][6]
                out["same_t"] += r[7] == rows[o2][7]
    return out


def median(xs):
    xs = sorted(xs)
    if not xs:
        return 0
    m = len(xs) // 2
    return xs[m] if len(xs) % 2 else (xs[m - 1] + xs[m]) / 2


def census(folder, tname="shipped", jobs=3):
    import multiprocessing
    paths = sorted((os.path.join(folder, f) for f in os.listdir(folder) if f.endswith(".db")),
                   key=lambda p: (len(p), p))
    with multiprocessing.Pool(jobs) as pool:
        res = pool.map(census_one, [(p, tname) for p in paths])
    A = [r for r in res if r["seed"] < 100]
    B = [r for r in res if r["seed"] >= 100]

    def pooled(ws, key, k):
        tot = sum(sum(r[key]) for r in ws)
        return sum(r[key][k] for r in ws) * 1000 // tot if tot else 0

    def share_max(r, key):
        tot = sum(r[key])
        return max(r[key]) * 1000 // tot if tot else 0

    def block(name, ws):
        if not ws:
            return []
        out = ["## %s: %d worlds (seeds %d to %d)" % (name, len(ws), min(r["seed"] for r in ws),
                                                    max(r["seed"] for r in ws))]
        pe = [r["pieces_extra"] for r in ws]
        out.append("RC3 pieces_extra median %s max %d (worlds > 5: %d); land district size median pooled %s, per world "
                   "%s to %s" % (median(pe), max(pe), sum(1 for x in pe if x > 5),
                                 median([s for r in ws for s in r["land_sizes"]]),
                                 min(median(r["land_sizes"]) for r in ws), max(median(r["land_sizes"]) for r in ws)))
        out.append("RC4 character area permille pooled %s; type %s" % (
            "/".join(str(pooled(ws, "char_area", c)) for c in range(6)),
            "/".join(str(pooled(ws, "type_area", y)) for y in range(4))))
        mc = [share_max(r, "char_area") for r in ws]
        mt = [share_max(r, "type_area") for r in ws]
        out.append("RC4 worlds with largest character <= 450: %d of %d (%.1f%%), largest type <= 450: %d (%.1f%%); "
                   "max %d and %d" % (sum(x <= 450 for x in mc), len(ws), 100 * sum(x <= 450 for x in mc) / len(ws),
                                      sum(x <= 450 for x in mt), 100 * sum(x <= 450 for x in mt) / len(ws), max(mc),
                                      max(mt)))
        P_ = sum(r["pairs"] for r in ws)
        out.append("RC5 same character pairs %d permille, same type %d permille (pooled, %d pairs)" % (
            sum(r["same_c"] for r in ws) * 1000 // P_, sum(r["same_t"] for r in ws) * 1000 // P_, P_))
        ll = [sum(r["lime_lo"][0] for r in ws), sum(r["lime_lo"][1] for r in ws)]
        lh = [sum(r["lime_hi"][0] for r in ws), sum(r["lime_hi"][1] for r in ws)]
        bl = [sum(r["bas_lo"][0] for r in ws), sum(r["bas_lo"][1] for r in ws)]
        bh = [sum(r["bas_hi"][0] for r in ws), sum(r["bas_hi"][1] for r in ws)]
        s = lambda x: x[0] * 1000 / x[1] if x[1] else 0  # noqa: E731
        out.append("RC6 limestone share low-H third %.1f, high-H third %.1f permille: ratio %.2f (>= 1.3); basalt "
                   "high-O third %.1f, low-O third %.1f: ratio %.2f (>= 1.2)" % (
                       s(ll), s(lh), s(ll) / s(lh) if s(lh) else float("inf"), s(bh), s(bl),
                       s(bh) / s(bl) if s(bl) else float("inf")))
        out.append("RC7 worlds with all 6 characters among >= 64-cell districts: %d of %d; all 4 types: %d; "
                   "floor_applied > 0 in %d (%.1f%%), max %d" % (
                       sum(r["chars64"] == 6 for r in ws), len(ws), sum(r["types64"] == 4 for r in ws),
                       sum(r["applied"] > 0 for r in ws), 100 * sum(r["applied"] > 0 for r in ws) / len(ws),
                       max(r["applied"] for r in ws)))
        poor = min(ws, key=lambda r: (r["chars64"] + r["types64"], r["seed"]))
        out.append("RC7 poorest world seed %d: %d characters, %d types" % (poor["seed"], poor["chars64"],
                                                                       poor["types64"]))
        rp = [r["rock_permille"] for r in ws]
        out.append("RC8 rock_cells_permille median %s (bound 30 to 220; min %d, max %d)" % (median(rp), min(rp), max(rp)))
        lb = [r["layer_bytes"] for r in ws]
        out.append("RC9 layer blob bytes median %s (max %d); table rows %d (about 20 bytes each)" % (
            median(lb), max(lb), ws[0]["rows"]))
        out.append("speckle_cells median %s; rock districts median %s" % (median([r["speckle"] for r in ws]),
                                                                         median([r["rock_districts"] for r in ws])))
        return out
    text = block("A", A) + block("B", B) + block("pooled", res)
    print("\n".join(text))
    return 0


# --- selfcheck ------------------------------------------------------------------------------------------------------
def lcg_points(n, count, seed=12345):
    x = seed
    out = []
    for _ in range(count):
        x = (x * 6364136223846793005 + 1442695040888963407) % (1 << 64)
        X = (x >> 20) % (16 * n)
        x = (x * 6364136223846793005 + 1442695040888963407) % (1 << 64)
        Y = (x >> 20) % (16 * n)
        out.append((X, Y))
    return out


def selfcheck(inputs=INPUTS):
    fails = []

    def ok(c, what):
        if not c:
            fails.append(what)
    t = shipped_tuning()
    ok(len(FIELDS) == 59 and len(META_KEYS) == 62, "59 fields and 62 meta keys")
    ok(rock_shares(t) == "" and bounds_problem(t) == "", "the shipped values pass 8")
    for fx in FIXTURES:
        ok(bounds_problem(fixture_tuning(fx)) == "", "fixture %s within the bounds" % fx)
        ok(rock_shares(fixture_tuning(fx)) == "", "fixture %s passes rock_shares" % fx)
        p = fixture_path(fx)
        ok(os.path.exists(p) and read_tuning_file(p) == fixture_tuning(fx), "fixture file %s holds its values" % p)
    # 5.1
    ok([s_weight(x) for x in (0, 1, 8, 200, 399)] == [0, 0, 4, 2048, 4095], "s(t) at 0, 1, 8, 200, 399")
    ok(all(s_weight(x) <= s_weight(x + 1) for x in range(399)), "s(t) rises")
    ok(lattice(512) == 13 and lattice(1024) == 26 and lattice(2048) == 52, "L at 512, 1024, 2048")
    # rounding at +-0.5: W = +-2^23 exactly
    ok(((1 << 23) + (1 << 23)) // (1 << 24) == 1 and ((-(1 << 23)) + (1 << 23)) // (1 << 24) == 0 and
       ((-(1 << 23) - 1) + (1 << 23)) // (1 << 24) == -1, "round half up with floor division")
    # 5.4
    w0, w1, d, P_, ij, cands = example_54()
    ok((w0, w1) == (60, -45), "5.4 warp 60, -45 (got %d, %d)" % (w0, w1))
    ok(P_ == (1668, 555) and ij == (2, 0), "5.4 P (1668, 555), square (2, 0)")
    ok([c[2] for c in cands] == [343809, 90589, 330329, 585209, 54469, 189769], "5.4 the six d^2")
    ok(d == 29, "5.4 district 29")
    # 6.2, 6.3, 6.4 examples
    vals = [0, 0, 0, 0, 0, 0, 120, 300, 300, 610]
    ok(mid_rank(vals, 300) == 800 and mid_rank(vals, 0) == 300, "6.2 example")
    ok(mid_ranks(vals, [True] * 10) == [mid_rank(vals, v) for v in vals], "mid_ranks equals mid_rank")
    wc = char_weights(t, 850)
    ok(wc == [167400, 154800, 258500, 86400, 143650, 205700], "6.3 example weights")
    ok(pick(wc, 600000) == 3, "6.3 example picks pavement")
    ok(density(t, 120) == 220 and density(t, 640) == 1168 and density(t, 0) == 100 and density(t, 999) == 1598,
       "6.4 densities")
    # 5.2 exactness: the 3 x 3 rule equals the nearest of all sites (random points, two seeds, two sizes)
    for seed in (0, 42):
        for n in (64, 512):
            v, off = world_v(seed), world_off(seed)
            for X, Y in lcg_points(n, 150, seed + n):
                ok(field_scalar(n, X, Y, v, off)[0] == nearest_all_sites(n, X, Y, v, off),
                   "exactness seed %d n %d at (%d, %d)" % (seed, n, X, Y))
    # adversarial offsets: own site far corner, neighbour two squares away near corner
    ok(511 ** 2 * 2 == 522242 and 769 ** 2 == 591361, "the bounds of 5.2")
    # numpy field equals the scalar field
    for seed in (0, 42):
        for n in (64, 512):
            fld = Field(seed, n)
            pts = lcg_points(n, 300, seed * 7 + n)
            got = fld.raw([p[0] for p in pts], [p[1] for p in pts])
            v, off = world_v(seed), world_off(seed)
            ok(all(int(g) == field_scalar(n, X, Y, v, off)[0] for g, (X, Y) in zip(got, pts)),
               "numpy field equals scalar seed %d n %d" % (seed, n))
    # ties go to the smaller id: two sites at the same distance
    offs = {(0, 0): (320, 320), (1, 0): (320, 320), (0, 1): (320, 320), (1, 1): (320, 320)}
    v0 = lambda f, a, b: 0  # noqa: E731
    ok(field_scalar(80, 640, 320, v0, lambda i, j: offs[(i, j)])[0] == 1, "a tie goes to the smaller id")
    ok(field_scalar(80, 0, 0, lambda f, a, b: -120, lambda i, j: offs[(i, j)])[1] == (0, 0), "edge clamp at 0")
    ok(field_scalar(80, 1279, 1279, lambda f, a, b: 120, lambda i, j: offs[(i, j)])[1] == (1279, 1279),
       "edge clamp at 16N - 1")
    # grids
    for f in grid_failures():
        ok(False, f)
    # the fast decoder equals the strict one, and the reader on own rows
    p = os.path.join(inputs, "shipped-0-512.db")
    if os.path.exists(p):
        c = sqlite3.connect("file:%s?mode=ro&immutable=1" % p, uri=True)
        for name in ("elevation", "water", "ore", "region"):
            blob = bytes(c.execute("SELECT data FROM layer WHERE name = ?", (name,)).fetchone()[0])
            ok(list(decode_fast(blob)[3]) == pw.decode_blob(blob)[4], "fast decoder on %s" % name)
        c.close()
        w = load_world(p)
        lines, res = world_lines("x", w, t)
        ok(invariant_failures(res) == [], "invariants on seed 0 at 512")
        e, wa, o = world_layers(w)
        ok(encoded_size(res.F) == len(encode_blob(res.F, w.n)), "encoded_size equals the codec")
        for name, target, st, mt, rw, ly in corruptions(w, res, t):
            msg = tables_problem(w.seed, w.n, st, mt, rw, ly, e, wa, o)
            want = {"pass": "", "rk0_no_stage": P + "rows or layer in a world without rock",
                    "rk0_no_rows": P + "the world ran rock but has no rows or no layer",
                    "rk1_gap": P + "r6 is out of place", "rk3_zero": P + "layer has a bad value at (3, 2)",
                    "rk3_over": P + "layer has a bad value at (3, 2)", "rk6_meta_steer": None}.get(name)
            if name.startswith("rk2"):
                want = P + "%s has a bad value" % target
            elif name == "rk1_tail":
                want = P + "%s is out of place" % target
            elif name == "rk4_cells":
                want = P + "%s has bad counts" % target
            elif name == "rk5_cell":
                want = P + "layer differs from the field at %s" % target
            elif name == "rk6_joint":
                want = P + "%s has bad values" % target
            if want is not None:
                ok(msg == want, "reader %s: %r, expected %r" % (name, msg, want))
            else:
                ok(msg.startswith(P + "r") and msg.endswith(" has bad values"), "reader %s: %r" % (name, msg))
        # determinism of the numpy pass: row blocks equal the whole
        fld = Field(w.seed, w.n)
        F, R, _ = fld.layer()
        c16 = 16 * np.arange(w.n, dtype=np.int64) + 8
        half = w.n // 2
        Rb = np.concatenate([fld.raw(c16[None, :].repeat(half, 0), c16[:half, None].repeat(w.n, 1)),
                             fld.raw(c16[None, :].repeat(w.n - half, 0), c16[half:, None].repeat(w.n, 1))])
        ok(np.array_equal(R, Rb), "row blocks give the same field")
    else:
        print("note: %s missing; world checks skipped" % p)
    for f in fails:
        print("FAIL", f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def encode_blob(values, n):
    payload = pw.encode_delta_varint([int(x) for x in np.asarray(values).ravel()])
    return b"UMLY" + struct.pack("<HBBIIQ", 1, U16, 1, n, n, len(payload)) + payload


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    inputs = argv[argv.index("--inputs") + 1] if "--inputs" in argv else INPUTS
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "shipped"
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
            cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_052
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
            sys.stdout.write("\n".join(data_lines() + vector_lines() + example_lines() + grid_lines()) + "\n")
            return 0
        if cmd == "fixtures":
            for fx in FIXTURES:
                p = fixture_path(fx)
                os.makedirs(os.path.dirname(p), exist_ok=True)
                head = {"small": "# P6-07a 18.4 rock-small: the shipped values of derive.rock (8).",
                        "plain": "# P6-07a 18.4 rock-plain: steer 0, reroll 0, floor 0, the others shipped.",
                        "forced": "# P6-07a 18.4 rock-forced: bare_share 1000, the other shares 0, floor_min_cells 1, "
                                  "the others shipped;\n# the floor must fire for five characters."}[fx]
                with open(p, "w", encoding="ascii", newline="\n") as f:
                    f.write(tuning_text(fixture_tuning(fx), head))
            return 0
        if cmd == "check-world":
            cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
            return check_world(argv[1], tname, cli)
        if cmd == "dump":
            return dump(argv[1], tname)
        if cmd == "census":
            jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else 3
            return census(argv[1], tname, jobs)
        if cmd == "selfcheck":
            return selfcheck(inputs)
    except Fatal as e:
        print("fatal: %s" % e)
        return 1
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
