#!/usr/bin/env python3
"""The test writer's independent reference for P6-08d, the sky table (docs/specs/p6-08d-sky-table.md r1, Paul's
Q-P6-08d-1 to 6 as recommended; generator 0.58.0, schema 34, world report v17, streams 177 to 180). Written from the
spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py vectors
    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py identity [--inputs DIR] [--cli PATH] [--check]
    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py check-world DB [--tuning shipped|DIR] [--data DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py dump DB [--tuning shipped|DIR] [--data DIR]
    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py census DIR [--tuning shipped|DIR]
    python3 -B worldgen/tests/reference/p6_08d_sky_reference.py selfcheck

What it holds:
  - the integer sine of 2.1 (`sin_q30`, `cos_q30`, `sin_q14`, `cos_q14`) and `rdiv`;
  - the season table of 4 and the moon of 4.1;
  - the order of the tides of 5 (full pantheon, enumeration with H1 to H5, spread, sort, keyed pick, fill, ladder);
  - the asterisms of 9.1 transcribed (or read from a data root's `asterisms/`), their checks (9) and the tuning check
    `sky_ranges` (8);
  - the constellations of 6 (centre, rotation, scale, figure, loose and field stars, ids) and the separation of 7;
  - the meta keys of 11.3, the `[sky]` block of world report v17 (15) and the `render --sky` pixels of 16 (hashed as
    the raw RGBA buffer, row-major, 1024 x 1024 x 4 bytes);
  - the reader checks SK0 to SK10 (13) as `tables_problem`;
  - `check-world DB`: on a 0.57.0 world (no sky tables) it computes the five tables from its `god` and `race` rows and
    its seed and checks the invariants of 19; on a 0.58.0 world it also compares every stored row, the meta keys and
    (with --cli) the `[sky]` block and runs `tables_problem` on the stored rows;
  - `selfcheck`: the spec's 5.4 claim on all 63 presence sets (level 1 never empty; spread gaps 2 and 4 with all six),
    the sine's symmetry and accuracy, the day table's named days, the golden's reproducibility.
Readings where the spec is open are S-1 to S-n in docs/reviews/p6-08d-tests-notes.md (marked `S-n` below).
Integer arithmetic only; Python's // and % are the spec's div and mod.
Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import itertools
import os
import sqlite3
import subprocess
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import core_reference as cr  # noqa: E402  (stream keys)
import p3_names_reference as nr  # noqa: E402  (keyed draws, pick)

VERSION = "0.63.0"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09b (L-M1): 0.62.0, schema 37, v22; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1): the golden carries the current version (P6-08d: 0.58.0, 34, v17)
VERSION_BEFORE = "0.57.0"
SCHEMA = 38   # P6-09e (L-M1): 0.63.0, schema 38, v23
REPORT_HEADER = "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18)
STREAM_COUNT = 180
STREAMS = ((177, "derive.sky.tides"), (178, "derive.sky.stars"), (179, "derive.sky.moon"), (180, "derive.sky.field"))
K_T, K_S, K_M, K_F = (s[1] for s in STREAMS)
NEW_TABLES = ("sky_day", "sky_tide", "sky_constellation", "sky_star", "sky_line")
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08d-sky.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08d-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "sky")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-08d-tests")
INPUTS = os.path.join(OUT, "in")
CLI_057 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-08a", "sweep-r4", "worldgen-cli")

# --- constants (2, 8 "Not tuning") ----------------------------------------------------------------------------------------
HALF_PI_Q30 = 1686629713
Q30 = 1 << 30
TURN = 25200            # su per turn
DAYS = 210
TIDES = 15
TIDE_DAYS = 14
FIXED_TIDES = {8: 4, 12: 3, 13: 9}   # tide -> domain (harvest, death, ruin)
WAR_TIDES = (4, 5, 6, 7)
RUN_LIMIT = 2
DOMAIN_WORDS = ("any", "creation", "war", "death", "harvest", "craft", "wild", "oaths", "lore", "ruin")   # enum order 9
CAMP_WORDS = ("any", "good", "neutral", "evil")
CAMP_NAMES = ("good", "neutral", "evil")
SEASON_WORDS = ("spring", "summer", "autumn", "winter")
KIND_WORDS = {1: "fixed", 2: "war", 3: "creator", 4: "free"}
IMG = 1024

# --- tuning derive.sky (8): name, lo, hi, shipped. 36 fields: the 34 of r1's table and, after dec_max_su, `bands` and
# `band_step_su` (round 2, docs/reviews/p6-08d-round2-notes.md 1; shipped dec 140 to 420, scale_min 850, unit_su 105) ----
FIELDS = [
    ("latitude_su", 0, 5600, 3640), ("tilt_su", 0, 3500, 1494), ("day_amp_min", 0, 360, 240), ("warm_lag_days", 0, 52, 12),
    ("moon_period", 0, 60, 30), ("moon_new", 0, 60, 0), ("spread", 0, 1, 1),
    ("dec_min_su", -2000, 4200, 140), ("dec_max_su", -2000, 4200, 420), ("bands", 1, 3, 3), ("band_step_su", 0, 3000, 1960),
    ("rot_max", 0, 180, 25),
    ("scale_min", 500, 1000, 850), ("scale_max", 500, 1000, 1000), ("unit_su", 10, 120, 105), ("jitter_su", 0, 30, 8),
    ("heart_mag_min", 0, 60, 5), ("heart_mag_max", 0, 60, 15), ("star_mag_min", 0, 60, 16), ("star_mag_max", 0, 60, 40),
    ("loose_mag_min", 0, 60, 35), ("loose_mag_max", 0, 60, 55),
    ("loose_good_min", 0, 8, 1), ("loose_good_max", 0, 8, 2), ("loose_neutral_min", 0, 8, 2), ("loose_neutral_max", 0, 8, 3),
    ("loose_evil_min", 0, 8, 3), ("loose_evil_max", 0, 8, 5), ("loose_r_units", 1, 9, 8),
    ("star_gap_su", 1, 100, 14), ("gap_min_su", 0, 700, 105),
    ("field_stars", 0, 2000, 0), ("field_mag_min", 0, 60, 40), ("field_mag_max", 0, 60, 60), ("field_gap_su", 0, 700, 35),
    ("field_dec_min_su", -6300, 0, -2660),
]
FIELD_NAMES = [f[0] for f in FIELDS]
PAIRS = [("dec_min_su", "dec_max_su"), ("scale_min", "scale_max"), ("heart_mag_min", "heart_mag_max"),
         ("star_mag_min", "star_mag_max"), ("loose_mag_min", "loose_mag_max"), ("loose_good_min", "loose_good_max"),
         ("loose_neutral_min", "loose_neutral_max"), ("loose_evil_min", "loose_evil_max"),
         ("field_mag_min", "field_mag_max")]
EXTRA_META = ("pantheon_full", "order_level", "order_skeletons", "order_pick", "creator_gap_min", "creator_gap_max",
              "moon_new_day", "loose_dropped", "field_dropped")


DEC_TOP_MAX_SU = 4900   # round 2 notes 1: the highest band's top declination


def band_of(t, tide):
    """Round 2 notes 1: the band of tide t is t mod bands (bands 1: every tide band 0, the r1 rule)."""
    return tide % t["bands"]


def band_dec_min(t, tide):
    return t["dec_min_su"] + band_of(t, tide) * t["band_step_su"]


def band_dec_max(t, tide):
    return t["dec_max_su"] + band_of(t, tide) * t["band_step_su"]


def dec_top(t):
    return t["dec_max_su"] + (t["bands"] - 1) * t["band_step_su"]


def shipped_tuning():
    return {n: v for n, _lo, _hi, v in FIELDS}


def meta_keys():
    """11.3: sky.<field> and the nine others, in key order (bytewise)."""
    return sorted("sky." + k for k in FIELD_NAMES + list(EXTRA_META))


def fatal(msg):
    sys.stderr.write("p6_08d_sky_reference: %s\n" % msg)
    sys.exit(2)


class SkyFatal(Exception):
    pass


# --- 2: integer functions ---------------------------------------------------------------------------------------------------

def rdiv(a, b):
    return (2 * a + b) // (2 * b)


def series(x):
    s = x
    t = x
    for k in range(1, 7):
        t = (((t * x) // Q30) * x) // Q30
        t = t // ((2 * k) * (2 * k + 1))
        s = s + t if k % 2 == 0 else s - t
    return s


def sin_q30(n, m):
    if m < 1:
        raise ValueError("sin_q30: m < 1")
    n1 = n % m
    q = (4 * n1) // m
    r = 4 * n1 - q * m

    def S(rr):
        return series((rr * HALF_PI_Q30) // m)
    if q == 0:
        return S(r)
    if q == 1:
        return S(m - r)
    if q == 2:
        return -S(r)
    return -S(m - r)


def cos_q30(n, m):
    return sin_q30(4 * n + m, 4 * m)


def sin_q14(n, m):
    return (sin_q30(n, m) + (1 << 15)) // (1 << 16)


def cos_q14(n, m):
    return (cos_q30(n, m) + (1 << 15)) // (1 << 16)


def isqrt(n):
    if n < 0:
        raise ValueError("isqrt of a negative")
    x = 0
    b = 1 << ((n.bit_length() + 1) // 2 * 2)
    while b:
        if n >= x + b:
            n -= x + b
            x = (x >> 1) + b
        else:
            x >>= 1
        b >>= 2
    return x


def key(seed, name):
    return cr.stream_key(seed, name)


def draw(K, w0, a, b, k):
    return nr.draw(K, w0, a, b, k)


def pick(u, n):
    return nr.pick(u, n)


# --- 4: the season table -----------------------------------------------------------------------------------------------------

def moon_new_day(t, seed):
    P = t["moon_period"]
    if P <= 0:
        return 0
    if t["moon_new"] != 0:
        return t["moon_new"]
    return 1 + pick(draw(key(seed, K_M), 1, 0, 0, 0), P)


def day_row(t, d, M):
    P = t["moon_period"]
    sun = sin_q14(d, DAYS)
    sun_dec = rdiv(t["tilt_su"] * sun, 16384)
    noon_alt = (6300 - t["latitude_su"]) + sun_dec
    day_minutes = 720 + rdiv(t["day_amp_min"] * sun, 16384)
    warmth = sin_q14(d - t["warm_lag_days"], DAYS)
    midnight_ra = (120 * d + 12660) % TURN
    if P > 0:
        age = (d - M) % P
        lit = (1000 * (16384 - cos_q14(age, P)) + 16384) // 32768
    else:
        age, lit = 0, 0
    return (d, (d - 1) // TIDE_DAYS + 1, (d - 1) % TIDE_DAYS + 1, (2 * d - 1) // 105 + 1, sun, sun_dec, noon_alt,
            day_minutes, warmth, midnight_ra, age, lit)


def day_rows(t, seed):
    M = moon_new_day(t, seed)
    return [day_row(t, d, M) for d in range(1, DAYS + 1)], M


def lst(day, minute):
    return (120 * (day - 1) + 12660 + (minute * 25320) // 1440) % TURN


# --- 5: the order of the tides -----------------------------------------------------------------------------------------------
# gods: list of dicts {id, camp, domain, race}; races: dict id -> {id, key, present, awakening}

def full_pantheon(gods):
    if len(gods) != 15:
        return False
    cnt = {}
    for g in gods:
        cnt[g["domain"]] = cnt.get(g["domain"], 0) + 1
    return cnt.get(4, 0) == 1 and cnt.get(3, 0) == 1 and cnt.get(9, 0) == 1 and cnt.get(2, 0) == 2


def ordered_creators(gods, races):
    cs = [g for g in gods if g["domain"] == 1 and g["race"] in races and races[g["race"]]["present"] == 1]
    return sorted(cs, key=lambda g: (races[g["race"]]["awakening"], g["race"]))


def _triples_ok(camps, t):
    """H5 for every cyclic triple that holds tide t and is fully known (camps index 1..15, None unknown)."""
    for s in (t - 2, t - 1, t):
        idx = [((s - 1 + i) % TIDES) + 1 for i in range(3)]
        cs = [camps[i] for i in idx]
        if None in cs:
            continue
        if cs[0] == cs[1] == cs[2]:
            return False
    return True


def h5_first_violation(camps):
    """The first t (1..15) whose tides t, t+1, t+2 (wrapping) share a camp, or 0."""
    for t in range(1, TIDES + 1):
        idx = [((t - 1 + i) % TIDES) + 1 for i in range(3)]
        if camps[idx[0]] == camps[idx[1]] == camps[idx[2]]:
            return t
    return 0


def creator_gaps(ts):
    p = len(ts)
    g = [ts[i + 1] - ts[i] for i in range(p - 1)]
    g.append(ts[0] + TIDES - ts[p - 1])
    return min(g), max(g)


def enumerate_skeletons(gods, races, level):
    """Every skeleton of level `level` (5.3 step 1; 1: H1-H5, 2: no H4, 3: no H4 and no H5). Returns a list of
    (key tuple, creator tides tuple)."""
    gid = {g["id"]: g for g in gods}
    fixed = {t: next(g for g in gods if g["domain"] == dom) for t, dom in FIXED_TIDES.items()}
    war = sorted((g for g in gods if g["domain"] == 2), key=lambda g: g["id"])
    creators = ordered_creators(gods, races) if level == 1 else []
    placed_ids = {g["id"] for g in fixed.values()} | {g["id"] for g in war} | {g["id"] for g in creators}
    free = [g for g in gods if g["id"] not in placed_ids]
    need = [sum(1 for g in free if g["camp"] == c) for c in range(3)]
    check_h5 = level <= 2
    out = []
    p = len(creators)
    for a, b in itertools.permutations(WAR_TIDES, 2):
        base = {t: g["id"] for t, g in fixed.items()}
        base[a] = war[0]["id"]
        base[b] = war[1]["id"]
        rest = [t for t in range(1, TIDES + 1) if t not in base]
        for comb in itertools.combinations(rest, p):
            placed = dict(base)
            for c, t in zip(creators, comb):
                placed[t] = c["id"]
            camps = [None] * (TIDES + 1)
            for t, g in placed.items():
                camps[t] = gid[g]["camp"]
            if check_h5:
                ok = True
                for t in range(1, TIDES + 1):
                    if camps[t] is not None and not _triples_ok(camps, t):
                        ok = False
                        break
                if not ok:
                    continue
            free_tides = [t for t in rest if t not in comb]
            left = list(need)
            word = [None] * (TIDES + 1)

            def rec(i):
                if i == len(free_tides):
                    k = tuple(placed[t] if t in placed else 1000 + word[t] for t in range(1, TIDES + 1))
                    out.append((k, comb))
                    return
                t = free_tides[i]
                for c in range(3):
                    if left[c] == 0:
                        continue
                    camps[t] = c
                    word[t] = c
                    if not check_h5 or _triples_ok(camps, t):
                        left[c] -= 1
                        rec(i + 1)
                        left[c] += 1
                    camps[t] = None
                    word[t] = None
            rec(0)
    return out, creators, free


def tide_order(gods, races, seed, t):
    """5.3. Returns None when not a full pantheon, else a dict with level, skeletons, pick, gap_min, gap_max,
    god_of_tide[1..15] (index 0 unused), kind[1..15]."""
    if not full_pantheon(gods):
        return None
    gid = {g["id"]: g for g in gods}
    for level in (1, 2, 3):
        sk, creators, free = enumerate_skeletons(gods, races, level)
        if not sk:
            continue
        p = len(creators)
        if level == 1 and p >= 2 and t["spread"] == 1:
            gs = [(s, creator_gaps(s[1])) for s in sk]
            best_min = max(g[0] for _s, g in gs)
            gs = [x for x in gs if x[1][0] == best_min]
            best_max = min(g[1] for _s, g in gs)
            sk = [s for s, g in gs if g[1] == best_max]
        sk.sort(key=lambda s: s[0])
        C = len(sk)
        KT = key(seed, K_T)
        ix = pick(draw(KT, 1, 0, 0, 0), C)
        k, comb = sk[ix]
        god_of = [0] * (TIDES + 1)
        kind = [0] * (TIDES + 1)
        for tt in range(1, TIDES + 1):
            if k[tt - 1] < 1000:
                god_of[tt] = k[tt - 1]
        for c in range(3):
            F = sorted((g["id"] for g in free if g["camp"] == c))
            for i in range(len(F) - 1, 0, -1):
                j = pick(draw(KT, 2, c, i, 0), i + 1)
                F[i], F[j] = F[j], F[i]
            ft = [tt for tt in range(1, TIDES + 1) if k[tt - 1] == 1000 + c]
            assert len(ft) == len(F)
            for r, tt in enumerate(ft):
                god_of[tt] = F[r]
        creator_ids = {c["id"] for c in creators}
        for tt in range(1, TIDES + 1):
            g = gid[god_of[tt]]
            if tt in FIXED_TIDES:
                kind[tt] = 1
            elif g["domain"] == 2:
                kind[tt] = 2
            elif g["id"] in creator_ids:
                kind[tt] = 3
            else:
                kind[tt] = 4
        gmin = gmax = 0
        # S-4, settled at integration (I-1): spec 11.3 gives 0 only when p <= 1; at every level the gaps are the cyclic
        # gaps between the tides of the present creators (as the engine reads it; at level 1 these are comb's)
        present = sorted(tt for tt in range(1, TIDES + 1) if god_of[tt] in {c["id"] for c in ordered_creators(gods, races)})
        if len(present) >= 2:
            gmin, gmax = creator_gaps(present)
        return dict(level=level, skeletons=C, pick=ix, gap_min=gmin, gap_max=gmax, god_of_tide=god_of, kind=kind,
                    creators=[c["id"] for c in creators])
    raise AssertionError("level 3 is never empty")


def skeleton_count(gods, races, level=1, spread=1):
    sk, creators, _free = enumerate_skeletons(gods, races, level)
    p = len(creators)
    if sk and level == 1 and p >= 2 and spread == 1:
        gs = [creator_gaps(s[1]) for s in sk]
        bm = max(g[0] for g in gs)
        bx = min(g[1] for g in gs if g[0] == bm)
        return sum(1 for g in gs if g == (bm, bx)), bm, bx
    return len(sk), 0, 0


# --- 9: asterisms -------------------------------------------------------------------------------------------------------------

def _a(name, dom, camp, race, stars, heart, lines):
    return dict(name=name, domain=dom, camp=camp, race=race, heart=heart, stars=[dict(x=x, y=y) for x, y in stars],
                lines=[dict(a=a, b=b) for a, b in lines])


# Round 2 (P-3, notes 4): the sixteen figures are the data's (`game/data/asterisms/`, the data is the source). The reference
# reads them and holds the notes' table of counts and hearts, which the data must match (`selfcheck`, `golden`).
NOTES_ASTERISMS = {   # id: (name, stars, lines, heart)
    "sheaf": ("the Sheaf", 13, 13, 13), "ring": ("the Ring", 10, 11, 10), "lamp": ("the Lamp", 12, 16, 10),
    "hammer": ("the Hammer", 11, 13, 9), "stag": ("the Stag", 15, 15, 7), "shield": ("the Shield", 11, 14, 11),
    "banner": ("the Banner", 11, 11, 6), "hourglass": ("the Hourglass", 13, 16, 9),
    "broken_tower": ("the Broken Tower", 15, 16, 7), "tree": ("the Tree", 14, 13, 7), "claw": ("the Claw", 14, 13, 2),
    "mountain": ("the Mountain", 11, 12, 4), "moth": ("the Moth", 14, 17, 2), "crown": ("the Crown", 11, 12, 6),
    "axe": ("the Axe", 11, 12, 8), "wanderer": ("the Wanderer", 11, 10, 1),
}
ASTERISM_STARS_MAX = 16   # round 2 notes 3: stars 3 to 16, lines 2 to 24, heart and line ends 1 to 16
ASTERISM_LINES_MAX = 24


def asterism_table_problems(defs):
    """The shipped figures against the notes' table (4): counts, heart, name, at most 16 stars and 24 lines, and the
    nearest two grid points at least 2 units apart (the basis of the within-figure gap of notes 2)."""
    out = []
    if sorted(defs) != sorted(NOTES_ASTERISMS):
        out.append("ids %s" % sorted(defs))
    for aid, (name, ns, nl, heart) in sorted(NOTES_ASTERISMS.items()):
        a = defs.get(aid)
        if a is None:
            continue
        got = (a["name"], len(a["stars"]), len(a["lines"]), a["heart"])
        if got != (name, ns, nl, heart):
            out.append("%s: %s, notes %s" % (aid, got, (name, ns, nl, heart)))
        if not (3 <= ns <= ASTERISM_STARS_MAX and 2 <= nl <= ASTERISM_LINES_MAX):
            out.append("%s: counts outside the limits" % aid)
        st = [(p["x"], p["y"]) for p in a["stars"]]
        d2 = min((st[i][0] - st[j][0]) ** 2 + (st[i][1] - st[j][1]) ** 2
                 for i in range(len(st)) for j in range(i + 1, len(st)))
        if d2 < 4:
            out.append("%s: grid points closer than 2" % aid)
    return out


def read_asterism_dir(root):
    """9: `<root>/asterisms/*.toml`, tables `[asterism.<id>]`; None when the root has none (S-9)."""
    d = os.path.join(root, "asterisms")
    if not os.path.isdir(d):
        return None
    out = {}
    for fn in sorted(os.listdir(d)):
        if fn.endswith(".toml"):
            with open(os.path.join(d, fn), "rb") as f:
                for k, rec in tomllib.load(f).get("asterism", {}).items():
                    out[k] = rec
    return out


SHIPPED_ASTERISMS = read_asterism_dir(os.path.join(REPO, "game", "data"))


def asterisms_of(data_root=None):
    a = read_asterism_dir(data_root) if data_root else None
    return a if a is not None else SHIPPED_ASTERISMS


def asterism_messages(defs):
    """9: `asterism_shape`; messages in id order, then the duplicate fits."""
    out = []
    ids = sorted(defs)
    for aid in ids:
        a = defs[aid]
        st = [(s["x"], s["y"]) for s in a["stars"]]
        n = len(st)
        pre = "asterism %s: " % aid
        for i, (x, y) in enumerate(st, 1):
            if x * x + y * y > 81:
                out.append(pre + "star %d lies outside radius 9" % i)
        for i in range(n):
            for j in range(i + 1, n):
                if st[i] == st[j]:
                    out.append(pre + "stars %d and %d coincide" % (i + 1, j + 1))
        if not 1 <= a["heart"] <= n:
            out.append(pre + "heart %d is not a star" % a["heart"])
        seen = set()
        good = []
        for k, ln in enumerate(a["lines"], 1):
            p, q = ln["a"], ln["b"]
            if p == q or p > n or q > n or p < 1 or q < 1:
                out.append(pre + "line %d is bad" % k)
                continue
            e = (min(p, q), max(p, q))
            if e in seen:
                out.append(pre + "line %d repeats" % k)
                continue
            seen.add(e)
            good.append(e)
        if not connected(n, good):
            out.append(pre + "the figure is not connected")
    for i, p in enumerate(ids):
        for q in ids[i + 1:]:
            if (defs[p]["domain"], defs[p]["camp"], defs[p]["race"]) == (defs[q]["domain"], defs[q]["camp"], defs[q]["race"]):
                out.append("asterisms %s and %s fit the same gods" % (p, q))
    return out


def connected(n, edges):
    if n == 0:
        return True
    adj = {i: set() for i in range(1, n + 1)}
    for a, b in edges:
        adj[a].add(b)
        adj[b].add(a)
    seen = {1}
    stack = [1]
    while stack:
        v = stack.pop()
        for w in adj[v]:
            if w not in seen:
                seen.add(w)
                stack.append(w)
    return len(seen) == n


def tuning_messages(t):
    """8: `sky_ranges` (range checks are the loader's; S-2: in field order)."""
    out = []
    for lo_name, hi_name in PAIRS:
        if t[lo_name] > t[hi_name]:
            out.append("sky: %s above %s" % (lo_name, hi_name))
    if t["heart_mag_max"] >= t["star_mag_min"]:
        out.append("sky: heart_mag_max must be below star_mag_min")
    if t["moon_new"] > t["moon_period"]:
        out.append("sky: moon_new above moon_period")
    if dec_top(t) > DEC_TOP_MAX_SU:   # round 2 notes 1: after the moon check, before the spacing check
        out.append("sky: dec_max_su + (bands - 1) * band_step_su must be at most %d" % DEC_TOP_MAX_SU)
    if t["unit_su"] * t["scale_min"] // 1000 < 3 * t["jitter_su"] + t["star_gap_su"] + 3:
        out.append("sky: unit_su × scale_min div 1000 must be at least 3 × jitter_su + star_gap_su + 3")
    return out


def choose_asterism(defs, god, race_key):
    """6.1: the highest specificity, ties to the smaller canonical id (S-3: ids in bytewise order)."""
    best = None
    for aid in sorted(defs):
        a = defs[aid]
        if a["domain"] != "any" and DOMAIN_WORDS.index(a["domain"]) != god["domain"]:
            continue
        if a["camp"] != "any" and CAMP_WORDS.index(a["camp"]) - 1 != god["camp"]:
            continue
        if a["race"] != "any" and (race_key is None or a["race"] != race_key):
            continue
        spec = sum(1 for f in ("domain", "camp", "race") if a[f] != "any")
        if best is None or spec > best[0]:
            best = (spec, aid)
    if best is None:
        raise SkyFatal("sky: no asterism fits god %d" % god["id"])
    return best[1]


# --- 6: constellations --------------------------------------------------------------------------------------------------------

def to_sphere(rc, dc, e, n):
    dec = dc + n
    ra = (rc + rdiv(e * 16384, cos_q14(dec, TURN))) % TURN
    return ra, dec


def centre_ra(tide):
    return (1680 * tide + 11820) % TURN


def constellations(gods, races, order, seed, t, defs):
    """6. Returns (rows, stars, lines, loose_dropped, field_dropped). rows: sky_constellation tuples; stars: sky_star
    tuples (id, god, role, seq, gx, gy, ra, dec, mag, colour); lines: (a, b, god) ascending."""
    KS = key(seed, K_S)
    u = t["unit_su"]
    J = t["jitter_su"]
    rows, stars, lines = [], [], []
    loose_dropped = 0
    tide_of = {order["god_of_tide"][tt]: tt for tt in range(1, TIDES + 1)}
    sid = 0
    for g in sorted(gods, key=lambda x: x["id"]):
        gi = g["id"]
        tt = tide_of[gi]
        rk = races[g["race"]]["key"] if g["race"] in races else None
        aid = choose_asterism(defs, g, rk)
        a = defs[aid]
        rc = centre_ra(tt)
        dc = band_dec_min(t, tt) + pick(draw(KS, 1, gi, 0, 0), t["dec_max_su"] - t["dec_min_su"] + 1)   # round 2: the band
        rot = pick(draw(KS, 1, gi, 1, 0), 2 * t["rot_max"] + 1) - t["rot_max"]
        C = cos_q14(70 * rot, TURN)
        S = sin_q14(70 * rot, TURN)
        s = t["scale_min"] + pick(draw(KS, 1, gi, 2, 0), t["scale_max"] - t["scale_min"] + 1)
        local = []
        ids = {}
        for i, p in enumerate(a["stars"], 1):
            x, y = p["x"], p["y"]
            e0 = x * u * s
            n0 = y * u * s
            e = rdiv(e0 * C - n0 * S, 1000 * 16384) + pick(draw(KS, 2, gi, i, 0), 2 * J + 1) - J
            n = rdiv(e0 * S + n0 * C, 1000 * 16384) + pick(draw(KS, 2, gi, i, 1), 2 * J + 1) - J
            heart = i == a["heart"]
            if heart:
                mag = t["heart_mag_min"] + pick(draw(KS, 3, gi, i, 0), t["heart_mag_max"] - t["heart_mag_min"] + 1)
            else:
                mag = t["star_mag_min"] + pick(draw(KS, 3, gi, i, 0), t["star_mag_max"] - t["star_mag_min"] + 1)
            ra, dec = to_sphere(rc, dc, e, n)
            sid += 1
            ids[i] = sid
            local.append((e, n))
            stars.append((sid, gi, 1 if heart else 2, i, x, y, ra, dec, mag, (g["camp"] + 1) if heart else 0))
        cw = CAMP_NAMES[g["camp"]]
        L = t["loose_%s_min" % cw] + pick(draw(KS, 4, gi, 0, 0), t["loose_%s_max" % cw] - t["loose_%s_min" % cw] + 1)
        Rl = t["loose_r_units"] * u * s // 1000
        gap2 = (2 * t["star_gap_su"]) ** 2
        nloose = 0
        for j in range(1, L + 1):
            got = None
            for att in range(8):
                e = pick(draw(KS, 4, gi, j, 1 + 2 * att), 2 * Rl + 1) - Rl
                n = pick(draw(KS, 4, gi, j, 2 + 2 * att), 2 * Rl + 1) - Rl
                if e * e + n * n > Rl * Rl:
                    continue
                if all((e - e2) ** 2 + (n - n2) ** 2 >= gap2 for e2, n2 in local):
                    got = (e, n)
                    break
            if got is None:
                loose_dropped += 1
                continue
            local.append(got)
            mag = t["loose_mag_min"] + pick(draw(KS, 5, gi, j, 0), t["loose_mag_max"] - t["loose_mag_min"] + 1)
            ra, dec = to_sphere(rc, dc, got[0], got[1])
            sid += 1
            nloose += 1
            stars.append((sid, gi, 3, j, 0, 0, ra, dec, mag, 0))
        gl = sorted({(min(ids[ln["a"]], ids[ln["b"]]), max(ids[ln["a"]], ids[ln["b"]])) for ln in a["lines"]})
        for p, q in gl:
            lines.append((p, q, gi))
        rows.append((gi, tt, aid, a["name"], rc, dc, rot, s, len(a["stars"]) + nloose, len(gl)))
    field, field_dropped = field_stars(stars, seed, t, sid)
    stars += field
    lines.sort()
    return rows, stars, lines, loose_dropped, field_dropped


def unit_vec(ra, dec):
    cd = cos_q30(dec, TURN)
    sd = sin_q30(dec, TURN)
    return ((cd * cos_q30(ra, TURN)) // Q30, (cd * sin_q30(ra, TURN)) // Q30, sd)


def closer(v1, v2, theta):
    return v1[0] * v2[0] + v1[1] * v2[1] + v1[2] * v2[2] > cos_q30(theta, TURN) * Q30


def field_stars(con_stars, seed, t, last_id):
    if t["field_stars"] <= 0:
        return [], 0
    KF = key(seed, K_F)
    zmin = sin_q30(t["field_dec_min_su"], TURN)
    vs = [unit_vec(s[6], s[7]) for s in con_stars]
    out = []
    dropped = 0
    sid = last_id
    for j in range(1, t["field_stars"] + 1):
        got = None
        for att in range(8):
            ra = pick(draw(KF, 1, j, 0, att), TURN)
            z = zmin + pick(draw(KF, 1, j, 1, att), Q30 - zmin + 1)
            lo, hi = t["field_dec_min_su"], 6300
            if sin_q30(hi, TURN) < z:   # S-6: no d in range reaches z (sin_q30 at 90 degrees is below 2^30): take 6300
                dec = hi
            else:
                while lo < hi:
                    mid = (lo + hi) // 2
                    if sin_q30(mid, TURN) >= z:
                        hi = mid
                    else:
                        lo = mid + 1
                dec = lo
            v = unit_vec(ra, dec)
            if not any(closer(v, w, t["field_gap_su"]) for w in vs):
                got = (ra, dec)
                break
        if got is None:
            dropped += 1
            continue
        mag = t["field_mag_min"] + isqrt(pick(draw(KF, 2, j, 0, 0), (t["field_mag_max"] - t["field_mag_min"]) ** 2 + 1))
        sid += 1
        out.append((sid, 0, 4, j, 0, 0, got[0], got[1], mag, 0))
    return out, dropped


def separation_problem(stars, t):
    """7, the stage's fatal (S-5: within-god pairs of every god first, gods ascending, pairs by id; then pairs of
    different gods by (a, b) id; field stars excepted)."""
    con = [s for s in stars if s[2] != 4]
    vec = {s[0]: unit_vec(s[6], s[7]) for s in con}
    by_god = {}
    for s in con:
        by_god.setdefault(s[1], []).append(s)
    for g in sorted(by_god):
        ss = by_god[g]
        for i in range(len(ss)):
            for j in range(i + 1, len(ss)):
                if closer(vec[ss[i][0]], vec[ss[j][0]], t["star_gap_su"]):
                    return "sky: stars of god %d are too close" % g
    for i in range(len(con)):
        for j in range(i + 1, len(con)):
            a, b = con[i], con[j]
            if a[1] != b[1] and closer(vec[a[0]], vec[b[0]], t["gap_min_su"]):
                return "sky: constellations of gods %d and %d overlap" % (min(a[1], b[1]), max(a[1], b[1]))
    return None


def min_cross_gap(stars):
    """The smallest separation between stars of different constellations, as the largest dot (Q60)."""
    con = [s for s in stars if s[2] != 4]
    vec = [unit_vec(s[6], s[7]) for s in con]
    best = None
    for i in range(len(con)):
        for j in range(i + 1, len(con)):
            if con[i][1] != con[j][1]:
                d = vec[i][0] * vec[j][0] + vec[i][1] * vec[j][1] + vec[i][2] * vec[j][2]
                if best is None or d > best:
                    best = d
    return best


def dot_to_su(dot):
    """The largest theta in su with cos_q30(theta)*2^30 >= dot (a report helper; binary search on the integer cosine)."""
    lo, hi = 0, 12600
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if cos_q30(mid, TURN) * Q30 >= dot:
            lo = mid
        else:
            hi = mid - 1
    return lo


# --- the whole stage -----------------------------------------------------------------------------------------------------------

def derive(world, t, defs):
    """world: dict seed, gods, races. Returns a dict of the five tables, meta values and the order."""
    seed = world["seed"]
    days, M = day_rows(t, seed)
    order = tide_order(world["gods"], world["races"], seed, t)
    res = dict(sky_day=days, sky_tide=[], sky_constellation=[], sky_star=[], sky_line=[], order=order, moon_new_day=M,
               loose_dropped=0, field_dropped=0)
    if order is not None:
        gid = {g["id"]: g for g in world["gods"]}
        res["sky_tide"] = [(tt, order["god_of_tide"][tt], TIDE_DAYS * (tt - 1) + 1, gid[order["god_of_tide"][tt]]["camp"],
                            order["kind"][tt]) for tt in range(1, TIDES + 1)]
        rows, stars, lines, ld, fd = constellations(world["gods"], world["races"], order, seed, t, defs)
        prob = separation_problem(stars, t)
        if prob:
            raise SkyFatal(prob)
        res.update(sky_constellation=rows, sky_star=stars, sky_line=lines, loose_dropped=ld, field_dropped=fd)
    res["meta"] = meta_values(t, res)
    return res


def meta_values(t, res):
    o = res["order"]
    m = {"sky." + k: t[k] for k in FIELD_NAMES}
    m.update({"sky.pantheon_full": 1 if o else 0, "sky.order_level": o["level"] if o else 0,
              "sky.order_skeletons": o["skeletons"] if o else 0, "sky.order_pick": o["pick"] if o else 0,
              "sky.creator_gap_min": o["gap_min"] if o else 0, "sky.creator_gap_max": o["gap_max"] if o else 0,
              "sky.moon_new_day": res["moon_new_day"], "sky.loose_dropped": res["loose_dropped"],
              "sky.field_dropped": res["field_dropped"]})
    return {k: m[k] for k in meta_keys()}


def sky_block(res):
    """15: the [sky] block (S-7: without a full pantheon the order lines order_level, order_skeletons, tides,
    tide_camps and creator_gaps print `-`)."""
    o = res["order"]
    days = res["sky_day"]
    st = res["sky_star"]
    L = ["[sky]", "pantheon_full = %d" % (1 if o else 0)]
    if o:
        L += ["order_level = %d" % o["level"], "order_skeletons = %d" % o["skeletons"],
              "tides = %s" % "/".join(str(r[1]) for r in res["sky_tide"]),
              "tide_camps = %s" % "/".join(str(r[3]) for r in res["sky_tide"]),
              "creator_gaps = %d/%d" % (o["gap_min"], o["gap_max"])]
    else:
        L += ["order_level = -", "order_skeletons = -", "tides = -", "tide_camps = -", "creator_gaps = -"]
    cnt = [sum(1 for s in st if s[2] == r) for r in (1, 2, 3, 4)]
    L += ["constellations = %d" % len(res["sky_constellation"]), "stars = %d/%d/%d/%d" % tuple(cnt),
          "lines = %d" % len(res["sky_line"]), "loose_dropped = %d" % res["loose_dropped"],
          "field_dropped = %d" % res["field_dropped"],
          "moon = %d/%d" % (res["meta"]["sky.moon_period"], res["moon_new_day"])]
    dm = [r[7] for r in days]
    na = [r[6] for r in days]
    wm = [r[8] for r in days]
    L += ["day_minutes = %d/%d" % (min(dm), max(dm)), "noon_alt_su = %d/%d" % (min(na), max(na)),
          # L-2 (lead): midsummer 52 and midwinter 157 are named by definition; the line names them when their day
          # length is the year's maximum and minimum, else the first day with the extreme
          "longest_day = %d" % (52 if len(dm) >= 157 and dm[51] == max(dm) else dm.index(max(dm)) + 1),
          "shortest_day = %d" % (157 if len(dm) >= 157 and dm[156] == min(dm) else dm.index(min(dm)) + 1),
          "warmest_day = %d" % (wm.index(max(wm)) + 1), "coldest_day = %d" % (wm.index(min(wm)) + 1)]
    return L


# --- round 2 (notes 5): chart labels -----------------------------------------------------------------------------------------
# The 5 x 7 font: rows of 5 bits, bit 4 the left column. Capitals are the sky chart's own table; small letters, digits,
# apostrophe and hyphen are the plan font's (P6-08); anything else, the space included, is blank. Data copied from the
# two tables the notes name (a font has no rule to derive it from).
FONT_CAPS = (
    (0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11), (0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E),
    (0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E), (0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C),
    (0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F), (0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10),
    (0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F), (0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11),
    (0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E), (0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C),
    (0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11), (0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F),
    (0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11), (0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11),
    (0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E), (0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10),
    (0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D), (0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11),
    (0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E), (0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04),
    (0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E), (0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04),
    (0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A), (0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11),
    (0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04), (0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F))
FONT_SMALL = (
    (0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F), (0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E),
    (0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E), (0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F),
    (0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E), (0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08),
    (0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x0E), (0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11),
    (0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E), (0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C),
    (0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12), (0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E),
    (0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11), (0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11),
    (0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E), (0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10),
    (0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x01), (0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10),
    (0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E), (0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06),
    (0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D), (0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04),
    (0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A), (0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11),
    (0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E), (0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F))
FONT_DIGITS = (
    (0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E), (0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E),
    (0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F), (0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E),
    (0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02), (0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E),
    (0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E), (0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08),
    (0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E), (0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C))
LABEL_SCALE = 2
LABEL_GAP = 8
LABEL_RADIUS = 496
LABEL_HALO = (8, 10, 24)


def glyph(ch):
    if "A" <= ch <= "Z":
        return FONT_CAPS[ord(ch) - 65]
    if "a" <= ch <= "z":
        return FONT_SMALL[ord(ch) - 97]
    if "0" <= ch <= "9":
        return FONT_DIGITS[ord(ch) - 48]
    if ch == "'":
        return (0x04, 0x04, 0x08, 0, 0, 0, 0)
    if ch == "-":
        return (0, 0, 0, 0x1F, 0, 0, 0)
    return (0,) * 7


def draw_label(put, text, pts, colour):
    """Notes 5: below the visible figure stars' box, above it when the box's bottom corners leave the disc of 496 and
    the top ones do not, then clamped across at the text's middle row; halo pass, then glyph pass; pixels only within
    radius 499 (and on the canvas, which `put` checks)."""
    f = LABEL_SCALE
    x0 = min(p[0] for p in pts)
    x1 = max(p[0] for p in pts)
    y0 = min(p[1] for p in pts)
    y1 = max(p[1] for p in pts)
    n = len(text)
    w = (6 * n - 1) * f
    h = 7 * f

    def inside(x, y):
        return (x - 512) ** 2 + (y - 512) ** 2 <= LABEL_RADIUS ** 2
    lx = (x0 + x1) // 2 - w // 2
    ly = y1 + LABEL_GAP
    if not (inside(lx, ly + h) and inside(lx + w, ly + h)):
        a = y0 - LABEL_GAP - h
        if inside(lx, a) and inside(lx + w, a):
            ly = a
    m = ly + h // 2 - 512
    if m * m < LABEL_RADIUS ** 2:
        half = isqrt(LABEL_RADIUS ** 2 - m * m)
        lx = min(max(lx, 512 - half), 512 + half - w)
    for pas in (0, 1):
        for k, ch in enumerate(text):
            g = glyph(ch)
            for gy in range(7):
                for gx in range(5):
                    if not (g[gy] >> (4 - gx)) & 1:
                        continue
                    bx = lx + (6 * k + gx) * f
                    by = ly + gy * f
                    lo, hi = (-1, f) if pas == 0 else (0, f - 1)
                    for py in range(by + lo, by + hi + 1):
                        for px in range(bx + lo, bx + hi + 1):
                            if (px - 512) ** 2 + (py - 512) ** 2 <= 499 * 499:
                                put(px, py, LABEL_HALO if pas == 0 else colour)


# --- 16: render --sky ---------------------------------------------------------------------------------------------------------

def render_sky(res, tide, t):
    """The RGBA buffer of `render --sky <tide>` (S-8 for the readings of the ring, the ticks and the disc)."""
    W = IMG
    buf = bytearray(W * W * 4)
    for y in range(W):
        dy2 = (y - 512) ** 2
        for x in range(W):
            d2 = (x - 512) ** 2 + dy2
            o = (y * W + x) * 4
            if d2 > 500 * 500:
                c = (0, 0, 0)
            elif d2 > 499 * 499:
                c = (90, 90, 100)
            else:
                c = (8, 10, 24)
            buf[o:o + 4] = bytes((c[0], c[1], c[2], 255))

    def put(x, y, c):
        if 0 <= x < W and 0 <= y < W:
            o = (y * W + x) * 4
            buf[o:o + 4] = bytes((c[0], c[1], c[2], 255))
    # 12 px inward from the ring: the ring pixel itself (y = 12) is not one of them (settled at integration, I-4,
    # as the engine reads spec 16)
    for i in range(1, 13):
        put(512, 12 + i, (90, 90, 100))      # N (top)
        put(512, 1012 - i, (90, 90, 100))    # S (bottom)
        put(12 + i, 512, (90, 90, 100))      # E (left)
        put(1012 - i, 512, (90, 90, 100))    # W (right)
    L = (1680 * tide + 11820) % TURN
    lat = t["latitude_su"]
    cp, sp = cos_q30(lat, TURN), sin_q30(lat, TURN)
    pos = {}
    for s in res["sky_star"]:
        ra, dec = s[6], s[7]
        cd, sd = cos_q30(dec, TURN), sin_q30(dec, TURN)
        H = L - ra
        ch, sh = cos_q30(H, TURN), sin_q30(H, TURN)
        q = (cd * ch) // Q30
        up = (sp * sd + cp * q) // Q30
        north = (cp * sd - sp * q) // Q30
        east = -((cd * sh) // Q30)
        if up > 0:
            pos[s[0]] = (512 - (500 * east) // (Q30 + up), 512 - (500 * north) // (Q30 + up))
    own = res["order"]["god_of_tide"][tide]

    def line(p0, p1, c):
        x0, y0 = p0
        x1, y1 = p1
        dx = abs(x1 - x0)
        sx = 1 if x0 < x1 else -1
        dy = -abs(y1 - y0)
        sy = 1 if y0 < y1 else -1
        err = dx + dy
        while True:
            put(x0, y0, c)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 >= dy:
                err += dy
                x0 += sx
            if e2 <= dx:
                err += dx
                y0 += sy
    # round 2 (notes 5): other lines 1 px in (90, 105, 160); the tide's own four times, offsets (0,0), (1,0), (0,1), (1,1)
    for want_own in (False, True):
        for a, b, g in res["sky_line"]:
            if (g == own) != want_own:
                continue
            if a in pos and b in pos:
                if want_own:
                    for ox, oy in ((0, 0), (1, 0), (0, 1), (1, 1)):
                        line((pos[a][0] + ox, pos[a][1] + oy), (pos[b][0] + ox, pos[b][1] + oy), (230, 190, 90))
                else:
                    line(pos[a], pos[b], (90, 105, 160))
    # labels (notes 5): constellations with a visible figure or heart star, others first then the own, god ascending
    for want_own in (False, True):
        for c in res["sky_constellation"]:
            g = c[0]
            if (g == own) != want_own:
                continue
            pts = [pos[s[0]] for s in res["sky_star"] if s[1] == g and s[2] in (1, 2) and s[0] in pos]
            if pts:
                draw_label(put, c[3], pts, (255, 220, 140) if want_own else (150, 165, 215))
    colours = {0: (235, 235, 235), 1: (255, 210, 120), 2: (170, 200, 255), 3: (255, 110, 90)}
    for s in res["sky_star"]:
        if s[0] not in pos:
            continue
        px, py = pos[s[0]]
        r = max(1, (60 - s[8]) // 12)
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r:
                    put(px + dx, py + dy, colours[s[9]])
    return bytes(buf)


def render_hash(res, tide, t):
    return hashlib.sha256(render_sky(res, tide, t)).hexdigest()


# --- world files ------------------------------------------------------------------------------------------------------------

def connect(path):
    return sqlite3.connect("file:%s?mode=ro" % path, uri=True)


def has_table(conn, name):
    return conn.execute("SELECT 1 FROM sqlite_schema WHERE type='table' AND name=?", (name,)).fetchone() is not None


def load_world(path):
    conn = connect(path)
    w = load_conn(conn)
    conn.close()
    return w


def load_conn(conn):
    meta = dict(conn.execute("SELECT key, value FROM meta"))
    gods = [dict(id=r[0], camp=r[1], domain=r[2], race=r[3]) for r in
            conn.execute("SELECT id, camp, domain, race FROM god ORDER BY id")]
    races = {r[0]: dict(id=r[0], key=r[1], present=r[2], awakening=r[3]) for r in
             conn.execute("SELECT id, key, present, awakening_year FROM race ORDER BY id")}
    stored = {}
    for tname in NEW_TABLES:
        if has_table(conn, tname):
            order = "a, b" if tname == "sky_line" else "1"
            stored[tname] = [tuple(r) for r in conn.execute("SELECT * FROM %s ORDER BY %s" % (tname, order))]
    return dict(seed=int(meta["seed"]), meta=meta, gods=gods, races=races, stored=stored)


def tuning_from_meta(meta):
    t = {}
    for k in FIELD_NAMES:
        v = meta.get("sky." + k)
        if v is None or str(int(v)) != v:
            return None
        t[k] = int(v)
    return t


def tuning_from_file(path):
    with open(path, "rb") as f:
        d = tomllib.load(f)
    rec = d.get("derive", {}).get("sky", d)
    t = shipped_tuning()
    for k in FIELD_NAMES:
        if k in rec:
            t[k] = rec[k]
    return t


def tuning_of(name):
    if name in (None, "shipped"):
        return shipped_tuning()
    if os.path.isdir(name):
        return tuning_from_file(os.path.join(name, "derive", "sky.toml"))
    return tuning_from_file(os.path.join(DATA_DIR, name, "derive", "sky.toml"))


def table_hash(rows):
    h = hashlib.sha256()
    for r in rows:
        h.update(("|".join("NULL" if v is None else str(v) for v in r) + "\n").encode())
    return h.hexdigest()


# --- 13: reader checks on stored rows ----------------------------------------------------------------------------------------

def tables_problem(w, stages_has_sky, t, defs=None):
    """SK0 to SK10 on stored rows (w from load_world). `t`: the meta tuning (None when the world did not run sky).
    Returns the first message or None. S-10: the order of checks is the table's, SK0 first."""
    st = w["stored"]
    days = st.get("sky_day", [])
    tides = st.get("sky_tide", [])
    cons = st.get("sky_constellation", [])
    stars = st.get("sky_star", [])
    lines = st.get("sky_line", [])
    meta = w["meta"]
    P = "sky: "
    if not stages_has_sky:
        if days or tides or cons or stars or lines:
            return P + "rows in a world without sky"
        return None
    if len(days) != DAYS:
        return P + "the world ran sky but has %d day rows" % len(days)
    full = meta.get("sky.pantheon_full") == "1"
    if bool(tides) != full or bool(cons) != full or bool(stars) != full:
        return P + "tide rows do not match pantheon_full"
    # SK1 (from the meta tuning and the seed; the stored sky.moon_new_day is SK10's)
    M = moon_new_day(t, w["seed"])
    for i, r in enumerate(days, 1):
        if tuple(r) != day_row(t, i, M):
            return P + "day %d has bad values" % (r[0] if r else i)
    if not full:
        return None
    gid = {g["id"]: g for g in w["gods"]}
    # SK2
    seen = set()
    creators = {g["id"] for g in ordered_creators(w["gods"], w["races"])}
    level = int(meta.get("sky.order_level", "0"))
    for i, r in enumerate(tides, 1):
        tt, g, fd, camp, kind = r
        bad = tt != i or fd != TIDE_DAYS * (i - 1) + 1 or g not in gid or g in seen or camp != gid[g]["camp"]
        if not bad:
            dom = gid[g]["domain"]
            want = 1 if i in FIXED_TIDES else 2 if dom == 2 else 3 if (level == 1 and g in creators) else 4
            bad = kind != want or (i in FIXED_TIDES and dom != FIXED_TIDES[i])
        if bad:
            return P + "tide %d has a bad value" % i
        seen.add(g)
    if len(tides) != TIDES or len(seen) != len(gid):
        return P + "tide %d has a bad value" % (len(tides) + 1 if len(tides) < TIDES else TIDES)
    # SK3
    god_of = [0] + [r[1] for r in tides]
    war_tides = [i for i in range(1, TIDES + 1) if gid[god_of[i]]["domain"] == 2]
    if any(x not in WAR_TIDES for x in war_tides):
        return P + "tide %d has a bad value" % next(x for x in war_tides if x not in WAR_TIDES)
    camps = [None] + [r[3] for r in tides]
    if level <= 2:
        v = h5_first_violation(camps)
        if v:
            idx = [((v - 1 + i) % TIDES) + 1 for i in range(3)]
            return P + "tides %d, %d, %d share camp %s" % (idx[0], idx[1], idx[2], CAMP_NAMES[camps[v]])
    # SK4
    if level == 1:
        last = 0
        for c in ordered_creators(w["gods"], w["races"]):
            tt = god_of.index(c["id"])
            if tt < last:
                return P + "creators out of awakening order at tide %d" % tt
            last = tt
    # SK5
    o = tide_order(w["gods"], w["races"], w["seed"], t)
    for i in range(1, TIDES + 1):
        if o["god_of_tide"][i] != god_of[i]:
            return P + "tide order differs from the rule at tide %d" % i
    for k, v in (("order_level", o["level"]), ("order_skeletons", o["skeletons"]), ("order_pick", o["pick"]),
                 ("creator_gap_min", o["gap_min"]), ("creator_gap_max", o["gap_max"])):
        if meta.get("sky." + k) != str(v):
            return P + "meta: sky.%s is %s and does not fit the order" % (k, meta.get("sky." + k))
    # SK6
    tide_of = {god_of[i]: i for i in range(1, TIDES + 1)}
    nstars = {}
    nlines = {}
    for s in stars:
        nstars[s[1]] = nstars.get(s[1], 0) + 1
    for ln in lines:
        nlines[ln[2]] = nlines.get(ln[2], 0) + 1
    gods_sorted = sorted(gid)
    if len(cons) != len(gods_sorted):
        g = gods_sorted[min(len(cons), len(gods_sorted) - 1)]
        return P + "constellation of god %d has a bad value" % g
    for r, g in zip(cons, gods_sorted):
        god, tide, _aid, _name, ra, dec, rot, scale, ns, nl = r
        if (god != g or tide != tide_of[g] or ra != centre_ra(tide) or not band_dec_min(t, tide) <= dec <= band_dec_max(t, tide)
                or not -t["rot_max"] <= rot <= t["rot_max"] or not t["scale_min"] <= scale <= t["scale_max"]
                or ns != nstars.get(g, 0) or nl != nlines.get(g, 0)):
            return P + "constellation of god %d has a bad value" % (god if god in gid else g)
    # SK7
    prev = 0
    figure = {}
    for s in stars:
        sid, g, role, seq, gx, gy, ra, dec, mag, col = s
        ok = (sid == prev + 1 and 0 <= ra < TURN and -6300 <= dec <= 6300 and role in (1, 2, 3, 4)
              and col in (0, 1, 2, 3) and 0 <= mag <= 60)
        # SK7 tests colour only for range (spec 13: "role, colour and mag in range"); a colour that is in range but
        # not the rule's is SK10's "differs from the rule" (settled at integration, I-2, as the engine reads it)
        if ok and role == 4:
            ok = g == 0
        elif ok:
            ok = g in gid
        if not ok:
            return P + "star s%d has a bad value" % sid
        prev = sid
        if role in (1, 2):
            figure.setdefault(g, []).append(s)
    for g in gods_sorted:
        fs = figure.get(g, [])
        hearts = [s for s in fs if s[2] == 1]
        if len(hearts) != 1 or any(s[8] <= hearts[0][8] for s in fs if s[2] == 2):
            return P + "star s%d has a bad value" % (hearts[1][0] if len(hearts) > 1 else fs[0][0] if fs else 0)
    vec = {s[0]: unit_vec(s[6], s[7]) for s in stars}
    for g in gods_sorted:
        ss = [s for s in stars if s[1] == g and s[2] != 4]
        for i in range(len(ss)):
            for j in range(i + 1, len(ss)):
                if closer(vec[ss[i][0]], vec[ss[j][0]], t["star_gap_su"]):
                    return P + "stars s%d and s%d are too close" % (ss[i][0], ss[j][0])
    # SK8
    by_id = {s[0]: s for s in stars}
    for a, b, g in lines:
        sa, sb = by_id.get(a), by_id.get(b)
        if not (a < b and sa and sb and sa[2] in (1, 2) and sb[2] in (1, 2) and sa[1] == sb[1] == g):
            return P + "line s%d-s%d has a bad value" % (a, b)
    for g in gods_sorted:
        fs = sorted(s[0] for s in figure.get(g, []))
        ix = {sid: i + 1 for i, sid in enumerate(fs)}
        if not connected(len(fs), [(ix[a], ix[b]) for a, b, gg in lines if gg == g]):
            return P + "figure of god %d is not connected" % g
    # SK9
    con = [s for s in stars if s[2] != 4]
    for i in range(len(con)):
        for j in range(i + 1, len(con)):
            a, b = con[i], con[j]
            if a[1] != b[1] and closer(vec[a[0]], vec[b[0]], t["gap_min_su"]):
                return P + "constellations of gods %d and %d overlap at s%d and s%d" % (a[1], b[1], a[0], b[0])
    # SK10: positions from gx, gy, the role and seq (S-11: the asterism is not needed: figure count and heart from rows)
    res = recompute_stars_from_rows(w, t, o, cons, stars)
    for s, r in zip(stars, res["stars"]):
        if tuple(s) != tuple(r):
            return P + "star s%d differs from the rule" % s[0]
    if len(stars) != len(res["stars"]):
        return P + "stars differ from the rule at the end"
    for k, v in (("loose_dropped", res["loose_dropped"]), ("field_dropped", res["field_dropped"]),
                 ("moon_new_day", moon_new_day(t, w["seed"]))):
        if meta.get("sky." + k) != str(v):
            return P + "meta: sky.%s is %s and does not fit the stars" % (k, meta.get("sky." + k))
    return None


def recompute_stars_from_rows(w, t, o, cons, stars):
    """SK10: 6 from the stored figure grid points (gx, gy; the heart from role 1) instead of the asterism."""
    defs = {}
    gid = {g["id"]: g for g in w["gods"]}
    for g in sorted(gid):
        fs = [s for s in stars if s[1] == g and s[2] in (1, 2)]
        fs.sort(key=lambda s: s[3])
        heart = next((s[3] for s in fs if s[2] == 1), 1)
        lines = [dict(a=1, b=2)]
        defs["g%06d" % g] = dict(name="", domain=DOMAIN_WORDS[gid[g]["domain"]], camp="any", race="g%d" % g, heart=heart,
                                 stars=[dict(x=s[4], y=s[5]) for s in fs], lines=lines)
    races = {g: dict(id=g, key="g%d" % g, present=0, awakening=None) for g in gid}
    gods = [dict(g, race=g["id"]) for g in w["gods"]]
    rows, st, _l, ld, fd = constellations(gods, races, o, w["seed"], t, defs)
    return dict(stars=st, loose_dropped=ld, field_dropped=fd)


# --- 13: corrupt copies (the C++ test applies the same SQL to its sky-small-0 world) -------------------------------------

STAGES_058 = ("elevation,hydrology,climate,biomes,resources,regions,chronology,history,routes,sites,marks,spellbooks,rock,"
              "plans,moods,creatures,sky,hooks")
DDL = {"sky_day": "day INTEGER PRIMARY KEY, tide INTEGER, tide_day INTEGER, season INTEGER, sun INTEGER, sun_dec INTEGER, "
                  "noon_alt INTEGER, day_minutes INTEGER, warmth INTEGER, midnight_ra INTEGER, moon_age INTEGER, moon_lit INTEGER",
       "sky_tide": "tide INTEGER PRIMARY KEY, god INTEGER, first_day INTEGER, camp INTEGER, kind INTEGER",
       "sky_constellation": "god INTEGER PRIMARY KEY, tide INTEGER, asterism TEXT, name TEXT, ra INTEGER, dec INTEGER, "
                            "rotation INTEGER, scale INTEGER, stars INTEGER, lines INTEGER",
       "sky_star": "id INTEGER PRIMARY KEY, god INTEGER, role INTEGER, seq INTEGER, gx INTEGER, gy INTEGER, ra INTEGER, "
                   "dec INTEGER, mag INTEGER, colour INTEGER",
       "sky_line": "a INTEGER, b INTEGER, god INTEGER, PRIMARY KEY (a, b)"}


def model_conn(w, res):
    """An in-memory database holding what the reader checks read: meta (with `stages` of 0.58.0 and the sky keys), god,
    race and the five tables of `res`."""
    c = sqlite3.connect(":memory:")
    c.execute("CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT)")
    meta = dict(w["meta"], stages=STAGES_058, **{k: str(v) for k, v in res["meta"].items()})
    c.executemany("INSERT INTO meta VALUES (?, ?)", sorted(meta.items()))
    c.execute("CREATE TABLE god (id INTEGER PRIMARY KEY, camp INTEGER, domain INTEGER, race INTEGER)")
    c.executemany("INSERT INTO god VALUES (?, ?, ?, ?)", [(g["id"], g["camp"], g["domain"], g["race"]) for g in w["gods"]])
    c.execute("CREATE TABLE race (id INTEGER PRIMARY KEY, key TEXT, present INTEGER, awakening_year INTEGER)")
    c.executemany("INSERT INTO race VALUES (?, ?, ?, ?)", [(r["id"], r["key"], r["present"], r["awakening"])
                                                            for r in w["races"].values()])
    for tn in NEW_TABLES:
        c.execute("CREATE TABLE %s (%s)" % (tn, DDL[tn]))
        if res[tn]:
            c.executemany("INSERT INTO %s VALUES (%s)" % (tn, ",".join("?" * len(res[tn][0]))), res[tn])
    return c


def corruptions(res, w):
    """(name, sql) in check order; each meant for the check its name gives (S-15)."""
    tides = res["sky_tide"]
    stars = res["sky_star"]
    lines = res["sky_line"]
    gid = {g["id"]: g for g in w["gods"]}
    out = [("sk0-no-stage", "UPDATE meta SET value = replace(value, ',sky,', ',') WHERE key = 'stages'"),
           ("sk0-days", "DELETE FROM sky_day WHERE day = 210"),
           ("sk0-full", "UPDATE meta SET value = '0' WHERE key = 'sky.pantheon_full'"),
           ("sk1-day", "UPDATE sky_day SET warmth = warmth + 1 WHERE day = 17"),
           ("sk2-first-day", "UPDATE sky_tide SET first_day = 2 WHERE tide = 1"),
           ("sk2-camp", "UPDATE sky_tide SET camp = (camp + 1) % 3 WHERE tide = 5"),
           ("sk2-kind", "UPDATE sky_tide SET kind = 4 WHERE tide = 8")]

    def swap(a, b):
        ga, gb = tides[a - 1][1], tides[b - 1][1]
        ca, cb = tides[a - 1][3], tides[b - 1][3]
        return ("UPDATE sky_tide SET god = CASE tide WHEN %d THEN %d ELSE %d END, camp = CASE tide WHEN %d THEN %d ELSE %d END "
                "WHERE tide IN (%d, %d)" % (a, gb, ga, a, cb, ca, a, b))
    free = [r for r in tides if r[4] == 4]
    camps = [None] + [r[3] for r in tides]
    h5 = None
    for i, x in enumerate(free):
        for y in free[i + 1:]:
            if x[3] != y[3]:
                c2 = list(camps)
                c2[x[0]], c2[y[0]] = c2[y[0]], c2[x[0]]
                if h5_first_violation(c2) and h5 is None:
                    h5 = (x[0], y[0])
    if h5:
        out.append(("sk3-run", swap(*h5)))
    cre = [r for r in tides if r[4] == 3]
    pair = next(((x[0], y[0]) for i, x in enumerate(cre) for y in cre[i + 1:] if x[3] == y[3]), None)
    if pair:
        out.append(("sk4-creators", swap(*pair)))
    same = next(((x[0], y[0]) for i, x in enumerate(free) for y in free[i + 1:] if x[3] == y[3]), None)
    if same:
        out.append(("sk5-order", swap(*same)))
    out.append(("sk5-meta", "UPDATE meta SET value = '999999' WHERE key = 'sky.order_pick'"))
    out.append(("sk6-scale", "UPDATE sky_constellation SET scale = 1001 WHERE god = 3"))
    # round 2 (SK6 amended): a centre inside [dec_min_su, dec_max_su] but outside its own tide's band (the first god whose
    # tide is not in band 0 moved to band 0's lowest declination)
    m = res["meta"]
    if m["sky.bands"] > 1:
        c = next(c for c in res["sky_constellation"] if c[1] % m["sky.bands"] != 0)
        out.append(("sk6-band", "UPDATE sky_constellation SET dec = %d WHERE god = %d" % (m["sky.dec_min_su"], c[0])))
    fig2 = next(s for s in stars if s[2] == 2)
    out.append(("sk7-colour", "UPDATE sky_star SET colour = 3 WHERE id = %d" % fig2[0]))
    g1 = [s for s in stars if s[1] == stars[0][1] and s[2] in (1, 2)]
    out.append(("sk7-close", "UPDATE sky_star SET ra = %d, dec = %d WHERE id = %d" % (g1[0][6], g1[0][7], g1[1][0])))
    loose = next(s for s in stars if s[2] == 3)
    ln = next(x for x in lines if x[2] == loose[1])
    out.append(("sk8-line", "UPDATE sky_line SET b = %d WHERE a = %d AND b = %d" % (loose[0], ln[0], ln[1])))
    # a figure star with one line: move that line to another pair of its figure, which leaves the star alone
    for g in sorted(gid):
        gl = [x for x in lines if x[2] == g]
        figs = [s[0] for s in stars if s[1] == g and s[2] in (1, 2)]
        deg = {f: sum(1 for x in gl if f in x[:2]) for f in figs}
        leaf = next((f for f in figs if deg[f] == 1), None)
        if leaf is None:
            continue
        x = next(x for x in gl if leaf in x[:2])
        other = x[0] if x[1] == leaf else x[1]
        cand = next((c for c in figs if c not in (leaf, other) and (min(other, c), max(other, c)) not in
                     {(y[0], y[1]) for y in gl}), None)
        if cand is None:
            continue
        out.append(("sk8-connected", "UPDATE sky_line SET a = %d, b = %d WHERE a = %d AND b = %d" % (
            min(other, cand), max(other, cand), x[0], x[1])))
        break
    l2 = next(s for s in stars if s[2] == 3)
    tgt = next(s for s in stars if s[1] != l2[1] and s[2] == 1)
    out.append(("sk9-overlap", "UPDATE sky_star SET ra = %d, dec = %d WHERE id = %d" % (tgt[6], tgt[7], l2[0])))
    l3 = [s for s in stars if s[2] == 3][-1]
    out.append(("sk10-mag", "UPDATE sky_star SET mag = %d WHERE id = %d" % (l3[8] + 1 if l3[8] < 60 else l3[8] - 1, l3[0])))
    M = res["moon_new_day"]
    out.append(("sk10-moon", "UPDATE meta SET value = '%d' WHERE key = 'sky.moon_new_day'" % (M % 30 + 1)))
    out.append(("sk10-loose", "UPDATE meta SET value = '1' WHERE key = 'sky.loose_dropped'"))
    return out


def reader_lines(w, res, t):
    """`reader <name> : <first message or ok>` and `reader_sql <name> <sql>` for each corruption of `res`."""
    L = []
    c0 = model_conn(w, res)
    base = load_conn(c0)
    p0 = tables_problem(base, True, t)
    L.append("reader base : %s" % (p0 or "ok"))
    for name, sql in corruptions(res, w):
        c = model_conn(w, res)
        c.executescript(sql)
        cw = load_conn(c)
        has = "sky" in stages_of(cw["meta"])
        tm = tuning_from_meta(cw["meta"]) if has else None
        L.append("reader_sql %s %s" % (name, sql))
        L.append("reader %s : %s" % (name, tables_problem(cw, has, tm) or "ok"))
    return L


# --- golden ------------------------------------------------------------------------------------------------------------------

# The shipped pantheon as 5.4 describes it (S-12: ids as chronology writes them, creators 1 to 6 by race id, then the nine
# domain gods; the god ids are read from a shipped world by `selfcheck` and must agree).
SHIPPED_RACES = ((1, "elf", 0), (2, "goblin", 2), (3, "dwarf", 1), (4, "faerie", 0), (5, "human", 1), (6, "orc", 2))


def shipped_pantheon(present_mask=63, god_rows=None):
    """gods, races of the shipped data with the races of `present_mask` (bit r-1 for race r) present; awakening years
    ascend with race id (chronology C3)."""
    races = {}
    for rid, k, _camp in SHIPPED_RACES:
        pres = 1 if present_mask & (1 << (rid - 1)) else 0
        races[rid] = dict(id=rid, key=k, present=pres, awakening=100 * rid if pres else None)
    gods = god_rows if god_rows is not None else SHIPPED_GODS
    return [dict(g) for g in gods], races


SHIPPED_GODS = None   # filled from a shipped world by `_shipped_gods()` (the reference needs the ids chronology writes)


def _shipped_gods(inputs=INPUTS):
    global SHIPPED_GODS
    if SHIPPED_GODS is None:
        p = os.path.join(inputs, "chron-0-512.db")
        if not os.path.exists(p):
            fatal("missing input world %s (run worldgen-cli %s generate --seed 0 --map-size 512 --until chronology)" % (
                p, VERSION_BEFORE))
        SHIPPED_GODS = load_world(p)["gods"]
    return SHIPPED_GODS


def hand_pantheons():
    """The unit test's hand pantheons (22.1): name -> (gods, races, tuning edits)."""
    def G(i, camp, dom, race=0):
        return dict(id=i, camp=camp, domain=dom, race=race)

    def R(i, k, pres, aw):
        return dict(id=i, key=k, present=pres, awakening=aw)
    H = {}
    # level 2: present creators awaken G, E, G, E, G; ten evil gods force EE.EE.EE.EE.EE with 12, 13 evil (S-13)
    g2 = [G(1, 0, 1, 1), G(2, 2, 1, 2), G(3, 0, 1, 3), G(4, 2, 1, 4), G(5, 0, 1, 5), G(6, 0, 4), G(7, 1, 2), G(8, 2, 2),
          G(9, 2, 3), G(10, 2, 9), G(11, 2, 5), G(12, 2, 6), G(13, 2, 7), G(14, 2, 8), G(15, 2, 8)]
    r2 = {i: R(i, "r%d" % i, 1, 10 * i) for i in range(1, 6)}
    H["level2"] = (g2, r2, {})
    # level 3: one more evil god (god 5 evil): eleven evil gods cannot avoid three running
    g3 = [dict(g) for g in g2]
    g3[4]["camp"] = 2
    H["level3"] = (g3, r2, {})
    # 14 gods: not a full pantheon
    gs, rs = shipped_pantheon(63, _shipped_gods())
    H["fourteen"] = (gs[:14], rs, {})
    H["all6"] = (gs, rs, {})
    H["all6-spread0"] = (gs, rs, {"spread": 0})
    gs0, rs0 = shipped_pantheon(0, _shipped_gods())
    H["p0"] = (gs0, rs0, {})
    gs1, rs1 = shipped_pantheon(1 << 5, _shipped_gods())
    H["p1-orc"] = (gs1, rs1, {})
    gs2, rs2 = shipped_pantheon((1 << 0) | (1 << 5), _shipped_gods())
    H["p2-elf-orc"] = (gs2, rs2, {})
    # a pantheon with no domain-4 god: not full
    gn = [dict(g) for g in gs]
    for g in gn:
        if g["domain"] == 4:
            g["domain"] = 7
    H["no-harvest"] = (gn, rs, {})
    return H


HAND_SEED = 7

GOLDEN_CASES = (
    # name, input world, tuning name
    ("sky-small-0-512", "chron-0-512", "sky-small"), ("sky-small-1-512", "chron-1-512", "sky-small"),
    ("sky-small-2-512", "chron-2-512", "sky-small"), ("sky-small-3-512", "chron-3-512", "sky-small"),
    ("sky-small-4-512", "chron-4-512", "sky-small"), ("sky-field-0-512", "chron-0-512", "sky-field"),
    ("shipped-0-1024", "shipped-0-1024", "shipped"), ("shipped-1-1024", "shipped-1-1024", "shipped"),
)
SLOW_CASES = ("shipped-0-1024", "shipped-1-1024")
RENDER_TIDES = (1, 8)


def vector_lines():
    L = ["constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant half_pi_q30 %d" % HALF_PI_Q30,
         "constant tables %s" % " ".join(NEW_TABLES)]
    L += ["constant stream %d %s" % s for s in STREAMS]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    L.append("meta_keys %d %s" % (len(meta_keys()), " ".join(meta_keys())))
    # sine vectors (22.1): every day of 210, m = 25200 at quadrant edges, negative n, other m
    for d in range(-3, DAYS + 4):
        L.append("sin 210 %d %d %d %d %d" % (d, sin_q30(d, DAYS), cos_q30(d, DAYS), sin_q14(d, DAYS), cos_q14(d, DAYS)))
    for n in (0, 1, 6299, 6300, 6301, 12599, 12600, 12601, 18899, 18900, 18901, 25199, 25200, 25201, -1, -6300, -12600,
              -25199, 1540, 2800, 3640, 1494, 70 * 25, -70 * 25, 105, 14, 35, -2660, 4200, 50400 + 17, -50400 - 17):
        L.append("sin 25200 %d %d %d %d %d" % (n, sin_q30(n, TURN), cos_q30(n, TURN), sin_q14(n, TURN), cos_q14(n, TURN)))
    for n, m in ((0, 1), (1, 2), (1, 3), (7, 28), (15, 30), (1, 4), (3, 4), (2147483647, 2147483647),
                 (1, 2147483647), (536870912, 2147483647)):
        L.append("sin %d %d %d %d" % (m, n, sin_q30(n, m), sin_q14(n, m)))
    for a, b in ((1, 2), (-1, 2), (3, 2), (-3, 2), (5, 10), (-5, 10), (4, 10), (-4, 10), (-6, 10), (0, 7), (7, 7), (-7, 7)):
        L.append("rdiv %d %d %d" % (a, b, rdiv(a, b)))
    for d in (1, 52, 53, 64, 105, 157, 158, 169, 210):
        for m in (0, 720, 1439):
            L.append("lst %d %d %d" % (d, m, lst(d, m)))
    for n in (0, 1, 2, 3, 4, 15, 16, 99, 100, 400, 401, 1000000):
        L.append("isqrt %d %d" % (n, isqrt(n)))
    # keyed draws (seed 7, the four streams)
    for _num, name in STREAMS:
        for k in ((1, 0, 0, 0), (2, 0, 3, 0), (2, 2, 1, 0), (1, 5, 2, 0), (4, 9, 3, 7), (1, 3, 1, 2)):
            L.append("draw 7 %s %d %d %d %d %d" % ((name,) + k + (draw(key(7, name), *k),)))
    # day table (shipped tuning, seed 7: moon_new_day drawn)
    t = shipped_tuning()
    rows, M = day_rows(t, HAND_SEED)
    L.append("moon_new_day 7 %d" % M)
    for r in rows:
        L.append("day %s" % " ".join(map(str, r)))
    L.append("day_table %s" % table_hash(rows))
    for name in ("sky-field",):
        tt = tuning_of(name)
        rows2, M2 = day_rows(tt, HAND_SEED)
        L.append("day_table %s %d %s" % (name, M2, table_hash(rows2)))
    tnm = dict(t, moon_period=0)
    rows3, M3 = day_rows(tnm, HAND_SEED)
    L.append("day_table no-moon %d %s" % (M3, table_hash(rows3)))
    # 63 presence sets (SY3)
    for mask in range(1, 64):
        gs, rs = shipped_pantheon(mask, _shipped_gods())
        o = tide_order(gs, rs, HAND_SEED, t)
        L.append("presence %d level %d skeletons %d pick %d gaps %d %d tides %s kinds %s" % (
            mask, o["level"], o["skeletons"], o["pick"], o["gap_min"], o["gap_max"],
            "/".join(map(str, o["god_of_tide"][1:])), "".join(map(str, o["kind"][1:]))))
    # hand pantheons
    for name, (gs, rs, edits) in hand_pantheons().items():
        tt = dict(t, **edits)
        o = tide_order(gs, rs, HAND_SEED, tt)
        if o is None:
            L.append("hand %s full 0" % name)
            continue
        L.append("hand %s full 1 level %d skeletons %d pick %d gaps %d %d tides %s kinds %s" % (
            name, o["level"], o["skeletons"], o["pick"], o["gap_min"], o["gap_max"],
            "/".join(map(str, o["god_of_tide"][1:])), "".join(map(str, o["kind"][1:]))))
    # asterism choice on the shipped gods
    gs, rs = shipped_pantheon(63, _shipped_gods())
    for g in gs:
        rk = rs[g["race"]]["key"] if g["race"] in rs else None
        L.append("asterism god %d %s" % (g["id"], choose_asterism(SHIPPED_ASTERISMS, g, rk)))
    for dom, camp, rk in ((2, 0, None), (1, 0, "gnome"), (5, 2, None), (2, 2, None), (2, 1, None), (1, 1, "orc")):
        g = dict(id=99, camp=camp, domain=dom, race=0)
        L.append("asterism hand %d %d %s %s" % (dom, camp, rk or "-", choose_asterism(SHIPPED_ASTERISMS, g, rk)))
    L += ["asterism_messages shipped %d" % len(asterism_messages(SHIPPED_ASTERISMS))]
    # round 2: the figures' counts (notes 4) and the bands (notes 1) of the shipped tuning and of two hand tunings
    for aid in sorted(SHIPPED_ASTERISMS):
        a = SHIPPED_ASTERISMS[aid]
        L.append("asterism shape %s %d %d %d" % (aid, len(a["stars"]), len(a["lines"]), a["heart"]))
    for name, edits in (("shipped", {}), ("bands2", dict(bands=2, band_step_su=700)), ("bands1", dict(bands=1, band_step_su=3000))):
        tb = dict(t, **edits)
        L.append("dec_top %s %d" % (name, dec_top(tb)))
        for tide in range(1, TIDES + 1):
            L.append("band %s %d %d %d %d" % (name, tide, band_of(tb, tide), band_dec_min(tb, tide), band_dec_max(tb, tide)))
    for name, defs in bad_asterisms().items():
        for m in asterism_messages(defs):
            L.append("asterism_message %s %s" % (name, m))
    for name, edits in bad_tunings().items():
        for m in tuning_messages(dict(t, **edits)):
            L.append("tuning_message %s %s" % (name, m))
    return L


def bad_asterisms():
    """Hand definitions for the data check `asterism_shape` (22.1)."""
    base = dict(name="x", domain="ruin", camp="good", race="dwarf", heart=1, stars=[dict(x=0, y=0), dict(x=3, y=0),
                dict(x=0, y=3)], lines=[dict(a=1, b=2), dict(a=1, b=3)])
    out = {}
    out["outside"] = {"a": dict(base, stars=[dict(x=0, y=0), dict(x=9, y=1), dict(x=0, y=3)])}
    out["coincide"] = {"a": dict(base, stars=[dict(x=0, y=0), dict(x=3, y=0), dict(x=3, y=0)])}
    out["heart"] = {"a": dict(base, heart=4)}
    out["line_bad"] = {"a": dict(base, lines=[dict(a=1, b=1), dict(a=1, b=4), dict(a=1, b=2), dict(a=1, b=3)])}
    out["line_repeats"] = {"a": dict(base, lines=[dict(a=1, b=2), dict(a=2, b=1), dict(a=1, b=3)])}
    out["not_connected"] = {"a": dict(base, stars=base["stars"] + [dict(x=-3, y=-3)])}
    out["same_fit"] = {"a": dict(base), "b": dict(base)}
    return out


def bad_tunings():
    # round 2: `spacing` needs jitter 30 with unit_su 105 and scale_min 850 (89 < 3 x 30 + 14 + 3); `dec_top` is the band
    # check of notes 1 (420 + 2 x 3000 > 4900); `dec_top_moon` gives the moon message before it
    return {"dec": dict(dec_min_su=3000, dec_max_su=2000), "heart": dict(heart_mag_max=16),
            "moon": dict(moon_period=28, moon_new=29), "spacing": dict(jitter_su=30),
            "dec_top": dict(band_step_su=3000), "dec_top_moon": dict(band_step_su=2241, moon_new=31),
            "tight": dict(dec_max_su=4200, scale_min=1000, jitter_su=20),
            "several": dict(scale_min=900, scale_max=800, field_mag_min=61 - 2, field_mag_max=40)}


def world_lines(name, res, t):
    L = []
    for tn in NEW_TABLES:
        rows = res[tn]
        L.append("case %s table %s %d %s" % (name, tn, len(rows), table_hash(rows)))
    L += ["case %s meta %s %d" % (name, k, v) for k, v in res["meta"].items() if k[4:] in EXTRA_META]
    L += ["case %s report %s" % (name, ln) for ln in sky_block(res)]
    if res["order"] is not None:
        for tide in RENDER_TIDES:
            L.append("case %s render %d %s" % (name, tide, render_hash(res, tide, t)))
    return L


def golden_text(inputs=INPUTS):
    _shipped_gods(inputs)
    L = ["# P6-08d the sky table: golden vectors (docs/specs/p6-08d-sky-table.md r1, 22.3, with the round 2 rules of",
         "# docs/reviews/p6-08d-round2-notes.md: bands, the sixteen figures of game/data/asterisms, the labelled chart).",
         "# Written by worldgen/tests/reference/p6_08d_sky_reference.py golden from the spec alone; never from C++ output.",
         "# World cases read the god and race rows and the seed of 0.57.0 worlds (the stage reads nothing else, 2.2):",
         "# sky-small-S-512 seeds 0 to 4 at 512 (shipped data, worldgen/tests/data/sky/sky-small), sky-field-0-512 (seed 0",
         "# at 512 with worldgen/tests/data/sky/sky-field), shipped-S-1024 seeds 0 and 1 at 1024. Table hashes: each row",
         "# its columns joined by `|`, LF after each, sha256. `render` lines hash the raw RGBA buffer of `render --sky`.",
         "# Hand pantheons and presence sets use seed 7; `presence <mask>`: bit r-1 for race r present."]
    if asterism_table_problems(SHIPPED_ASTERISMS):
        fatal("the shipped asterisms differ from the round 2 notes: %s" % asterism_table_problems(SHIPPED_ASTERISMS)[0])
    L += vector_lines()
    for name, inp, tname in GOLDEN_CASES:
        p = os.path.join(inputs, inp + ".db")
        if not os.path.exists(p):
            fatal("missing input world %s (generate it with worldgen-cli %s)" % (p, VERSION_BEFORE))
        t = tuning_of(tname)
        res = derive(load_world(p), t, SHIPPED_ASTERISMS)
        bad = invariants(res, load_world(p), t)
        if bad:
            fatal("%s: the reference's own rows break an invariant: %s" % (name, bad[0]))
        L += world_lines(name, res, t)
    # reader checks on corrupt copies of sky-small-0 (13)
    w0 = load_world(os.path.join(inputs, "chron-0-512.db"))
    t0 = tuning_of("sky-small")
    L += reader_lines(w0, derive(w0, t0, SHIPPED_ASTERISMS), t0)
    # the tight fixtures (22.4, S-14): sky-tight as written is refused by sky_ranges; sky-overlap reaches the fatal of 7
    for m in tuning_messages(tuning_of("sky-tight")):
        L.append("tight sky-tight %s" % m)
    t = tuning_of("sky-overlap")
    for seed in range(5):
        p = os.path.join(inputs, "chron-%d-512.db" % seed)
        try:
            derive(load_world(p), t, SHIPPED_ASTERISMS)
            L.append("tight sky-overlap %d none" % seed)
        except SkyFatal as e:
            L.append("tight sky-overlap %d %s" % (seed, e))
    return "\n".join(L) + "\n"


# --- invariants (19) ----------------------------------------------------------------------------------------------------------

def invariants(res, w, t):
    bad = []
    if len(res["sky_day"]) != DAYS:
        bad.append("not 210 day rows")
    o = res["order"]
    if o is None:
        return bad
    gods = {g["id"]: g for g in w["gods"]}
    tides = res["sky_tide"]
    god_of = [0] + [r[1] for r in tides]
    if sorted(god_of[1:]) != sorted(gods):
        bad.append("H3")
    for tt, dom in FIXED_TIDES.items():
        if gods[god_of[tt]]["domain"] != dom:
            bad.append("H1 tide %d" % tt)
    for tt in range(1, TIDES + 1):
        if gods[god_of[tt]]["domain"] == 2 and tt not in WAR_TIDES:
            bad.append("H2 tide %d" % tt)
    camps = [None] + [r[3] for r in tides]
    if o["level"] <= 2 and h5_first_violation(camps):
        bad.append("H5 at %d" % h5_first_violation(camps))
    if o["level"] == 1:
        ts = [god_of.index(c["id"]) for c in ordered_creators(w["gods"], w["races"])]
        if ts != sorted(ts):
            bad.append("H4")
    if separation_problem(res["sky_star"], t):
        bad.append(separation_problem(res["sky_star"], t))
    for c in res["sky_constellation"]:
        if not band_dec_min(t, c[1]) <= c[5] <= band_dec_max(t, c[1]):
            bad.append("god %d dec %d outside its band" % (c[0], c[5]))
    for g in gods:
        fs = [s for s in res["sky_star"] if s[1] == g and s[2] in (1, 2)]
        hearts = [s for s in fs if s[2] == 1]
        if len(fs) < 3 or len(hearts) != 1 or any(s[8] <= hearts[0][8] for s in fs if s[2] == 2):
            bad.append("figure of god %d" % g)
    return bad


def floor_problems(res):
    """SY5 and SY6 on one world."""
    bad = []
    cons = res["sky_constellation"]
    if len(cons) != 15:
        bad.append("constellations %d" % len(cons))
    names = {c[3] for c in cons}
    if len(names) != 15:
        bad.append("names %d" % len(names))
    for c in cons:
        fig = sum(1 for s in res["sky_star"] if s[1] == c[0] and s[2] in (1, 2))
        loose = sum(1 for s in res["sky_star"] if s[1] == c[0] and s[2] == 3)
        nl = sum(1 for ln in res["sky_line"] if ln[2] == c[0])
        if fig < 5 or nl < 5 or loose < 1:
            bad.append("god %d figure %d lines %d loose %d" % (c[0], fig, nl, loose))
        # round 2 (notes 1, 2): the centre in its tide's band of the shipped tuning, culminating at least 40 degrees
        # (2800 su) at the shipped latitude
        t = shipped_tuning()
        if not band_dec_min(t, c[1]) <= c[5] <= band_dec_max(t, c[1]):
            bad.append("god %d dec %d outside the band of tide %d" % (c[0], c[5], c[1]))
        if 6300 - abs(t["latitude_su"] - c[5]) < 2800:
            bad.append("god %d culminates below 40 degrees" % c[0])
    if sum(1 for s in res["sky_star"] if s[2] != 4) < 90:
        bad.append("stars below 90")
    return bad


# --- identity (22.3) -----------------------------------------------------------------------------------------------------------

IDENTITY_CASES = (("shipped-0-1024", 0, 1024), ("shipped-1-1024", 1, 1024))
IDENTITY_SKIP = ("file ", "schema ", "table meta ") + tuple("table %s " % t for t in NEW_TABLES)


def identity_lines(path, cli):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    out = [ln for ln in r.stdout.splitlines() if not ln.startswith(IDENTITY_SKIP)]
    for level in ("summary", "full"):
        r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True,
                           text=True)
        txt = "\n".join(ln for ln in r.stdout.split("\n") if "generator_version" not in ln)
        out.append("history %s %s" % (level, hashlib.sha256(txt.encode()).hexdigest()))
    return out


def identity_text(inputs=INPUTS, cli=CLI_057):
    L = ["# P6-08d identity golden (docs/specs/p6-08d-sky-table.md 11.4, 19 invariant 5, 22.3).",
         "# Recorded by the test writer from generator 0.57.0 (schema 33) before the P6-08d change, with worldgen-cli 0.57.0",
         "# (linux-gcc-release, the P6-08a sweep build) and this worktree's game/data at d000f093:",
         "#   shipped-S-1024 (S = 0, 1): generate --seed S --map-size 1024 --data game/data",
         "# then `hash --db <world> --detail` without `file`, `schema`, `table meta` (and the five new sky tables, absent",
         "# at 0.57.0). Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history",
         "# --level <level>` without its generator_version line, lines joined by LF>. A 0.58.0 world gives these lines once",
         "# its five `table sky_*` lines are left out. Never re-recorded from a later generator."]
    for name, _seed, _size in IDENTITY_CASES:
        for ln in identity_lines(os.path.join(inputs, name + ".db"), cli):
            L.append("%s %s" % (name, ln))
    return "\n".join(L) + "\n"


# --- commands -----------------------------------------------------------------------------------------------------------------

def stages_of(meta):
    return [s for s in meta.get("stages", "").replace(",", " ").split() if s]


def check_world(path, tname=None, data_root=None, cli=None):
    w = load_world(path)
    has = "sky" in stages_of(w["meta"])
    if has:
        t = tuning_from_meta(w["meta"]) if tname is None else tuning_of(tname)
        if t is None:
            print("FAIL %s: meta sky.* keys missing or not canonical" % path)
            return 1
    else:
        t = tuning_of(tname)
    defs = asterisms_of(data_root)
    try:
        res = derive(w, t, defs)
    except SkyFatal as e:
        print("FATAL %s: %s" % (path, e))
        return 1
    fails = invariants(res, w, t)
    if has:
        for tn in NEW_TABLES:
            got = w["stored"].get(tn, [])
            want = res[tn] if data_root or tn != "sky_constellation" else res[tn]
            if [tuple(r) for r in got] != [tuple(r) for r in want]:
                for i, (a, b) in enumerate(zip(got, want)):
                    if tuple(a) != tuple(b):
                        fails.append("%s row %d: stored %s, rule %s" % (tn, i + 1, a, b))
                        break
                else:
                    fails.append("%s: %d rows stored, %d by the rule" % (tn, len(got), len(want)))
        for k, v in res["meta"].items():
            if w["meta"].get(k) != str(v):
                fails.append("meta %s: stored %s, rule %d" % (k, w["meta"].get(k), v))
        missing = [k for k in w["meta"] if k.startswith("sky.") and k not in res["meta"]]
        if missing:
            fails.append("meta keys not in 11.3: %s" % " ".join(missing))
        prob = tables_problem(w, True, t)
        if prob:
            fails.append("tables_problem: %s" % prob)
        if cli:
            r = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True)
            lines = r.stdout.splitlines()
            got = lines[lines.index("[sky]"):][:len(sky_block(res))] if "[sky]" in lines else []
            if got != sky_block(res):
                fails.append("report [sky] differs: %s" % got)
            if not r.stdout.startswith(REPORT_HEADER):
                fails.append("report header is not v17")
    for f in fails:
        print("FAIL %s: %s" % (path, f))
    o = res["order"]
    print("%s: %s level %s skeletons %s tides %s stars %d loose_dropped %d field_dropped %d" % (
        path, "ok" if not fails else "%d failures" % len(fails), o["level"] if o else "-", o["skeletons"] if o else "-",
        "/".join(map(str, o["god_of_tide"][1:])) if o else "-", len(res["sky_star"]), res["loose_dropped"],
        res["field_dropped"]))
    return 1 if fails else 0


def census(dirpath, tname=None):
    tides_lines = set()
    pos = {}
    war_at = {}
    worst = None
    dropped0 = 0
    n = 0
    for fn in sorted(os.listdir(dirpath)):
        if not fn.endswith(".db"):
            continue
        w = load_world(os.path.join(dirpath, fn))
        t = tuning_of(tname)
        res = derive(w, t, SHIPPED_ASTERISMS)
        n += 1
        o = res["order"]
        if o is None:
            continue
        tides_lines.add(tuple(o["god_of_tide"][1:]))
        gid = {g["id"]: g for g in w["gods"]}
        for tt in range(1, TIDES + 1):
            g = gid[o["god_of_tide"][tt]]
            pos.setdefault(g["domain"], set()).add(tt) if g["domain"] in (5, 6, 7, 8) else None
            if g["domain"] == 2:
                war_at[(g["id"], tt)] = war_at.get((g["id"], tt), 0) + 1
        d = min_cross_gap(res["sky_star"])
        worst = d if worst is None or d > worst else worst
        dropped0 += 1 if res["loose_dropped"] == 0 else 0
        fp = floor_problems(res)
        if fp:
            print("FLOOR %s: %s" % (fn, "; ".join(fp)))
    print("worlds %d distinct_tides %d" % (n, len(tides_lines)))
    for dom in sorted(pos):
        print("domain %s tides %d" % (DOMAIN_WORDS[dom], len(pos[dom])))
    for k in sorted(war_at):
        print("war god %d tide %d worlds %d" % (k[0], k[1], war_at[k]))
    if worst is not None:
        print("smallest_gap_su %d" % dot_to_su(worst))
    print("loose_dropped_zero %d of %d" % (dropped0, n))
    return 0


def selfcheck(inputs=INPUTS):
    fails = []
    _shipped_gods(inputs)
    # 2.1 claims
    if sin_q30(52, 210) != sin_q30(53, 210):
        fails.append("sin(52/210) != sin(53/210)")
    import math   # a check of the reference only (never in an output path)
    worst = 0.0
    for m in (210, 25200, 30, 28, 4):
        for n in range(-m, 2 * m + 1, max(1, m // 300)):
            worst = max(worst, abs(sin_q30(n, m) / Q30 - math.sin(2 * math.pi * n / m)))
    if worst >= 1e-8:
        fails.append("sine error %g" % worst)
    t = shipped_tuning()
    rows, _M = day_rows(t, 0)
    sun = [r[4] for r in rows]
    if sun[104] != 0 or sun.index(max(sun)) + 1 != 52 or sun.index(min(sun)) + 1 != 157 or sun[51] != sun[52]:
        fails.append("named days of the sun")
    wm = [r[8] for r in rows]
    if wm.index(max(wm)) + 1 != 64 or wm.index(min(wm)) + 1 != 169:
        fails.append("warmest/coldest")
    dm = [r[7] for r in rows]
    if min(dm) != 480 or max(dm) != 960 or min(r[6] for r in rows) != 1166 or max(r[6] for r in rows) != 4154:
        fails.append("day_minutes or noon_alt range: %d %d" % (min(dm), max(dm)))
    if {r[11] for r in rows} >= {0, 1000} is False:
        pass
    if 0 not in [r[11] for r in rows] or 1000 not in [r[11] for r in rows]:
        fails.append("moon_lit 0 and 1000")
    for d in range(1, DAYS + 1):
        if lst(d, 720) != (120 * d) % TURN:
            fails.append("lst at noon of day %d" % d)
            break
    # 5.4: level 1 for all 63 presence sets
    for mask in range(1, 64):
        gs, rs = shipped_pantheon(mask, _shipped_gods())
        o = tide_order(gs, rs, 0, t)
        if o is None or o["level"] != 1:
            fails.append("presence %d: level %s" % (mask, o and o["level"]))
    gs, rs = shipped_pantheon(63, _shipped_gods())
    o = tide_order(gs, rs, 0, t)
    if (o["gap_min"], o["gap_max"]) != (2, 4):
        fails.append("all six: gaps %d %d, 5.4 says 2 and 4" % (o["gap_min"], o["gap_max"]))
    # the witness skeleton of 5.4 satisfies H5
    word = "GENNGENGNGGEENE"
    camps = [None] + ["GNE".index(c) for c in word]
    if h5_first_violation(camps):
        fails.append("5.4 witness breaks H5")
    # the example order of 5.4 satisfies H1 to H5 with gaps 2, 2, 3, 2, 4, 2
    ex_camps = [None] + ["GNE".index(c) for c in "NGGEENNGGNNEEGE"]
    if h5_first_violation(ex_camps):
        fails.append("5.4 example breaks H5")
    # the shipped asterisms: every shipped god its own, checks clean, the notes' counts (round 2, 4)
    if asterism_messages(SHIPPED_ASTERISMS):
        fails.append("shipped asterisms: %s" % asterism_messages(SHIPPED_ASTERISMS))
    names = set()
    for g in gs:
        rk = rs[g["race"]]["key"] if g["race"] in rs else None
        names.add(choose_asterism(SHIPPED_ASTERISMS, g, rk))
    if len(names) != 15 or "wanderer" in names:
        fails.append("shipped gods' asterisms: %s" % sorted(names))
    fails += ["asterism table: %s" % m for m in asterism_table_problems(SHIPPED_ASTERISMS)]
    if tuning_messages(t):
        fails.append("shipped tuning: %s" % tuning_messages(t))
    for name in ("sky-small", "sky-field"):
        if tuning_messages(tuning_of(name)):
            fails.append("%s tuning: %s" % (name, tuning_messages(tuning_of(name))))
    # the hand pantheons reach the levels they are made for
    H = hand_pantheons()
    for name, want in (("level2", 2), ("level3", 3), ("fourteen", None), ("no-harvest", None), ("all6", 1), ("p0", 1),
                       ("p1-orc", 1)):
        gs2, rs2, ed = H[name]
        o = tide_order(gs2, rs2, HAND_SEED, dict(t, **ed))
        if (o["level"] if o else None) != want:
            fails.append("hand %s level %s, want %s" % (name, o and o["level"], want))
    # every world case: invariants, floor, the tables_problem of its own rows, SK10's grid recompute
    for name, inp, tname in GOLDEN_CASES:
        p = os.path.join(inputs, inp + ".db")
        w = load_world(p)
        tt = tuning_of(tname)
        res = derive(w, tt, SHIPPED_ASTERISMS)
        fails += ["%s: %s" % (name, b) for b in invariants(res, w, tt)]
        if tname != "sky-field":
            fails += ["%s floor: %s" % (name, b) for b in floor_problems(res)]
        w2 = dict(w, stored={tn: res[tn] for tn in NEW_TABLES},
                  meta=dict(w["meta"], **{k: str(v) for k, v in res["meta"].items()}))
        prob = tables_problem(w2, True, tt)
        if prob:
            fails.append("%s: tables_problem on the reference's rows: %s" % (name, prob))
    # golden reproducible
    a = golden_text(inputs)
    b = golden_text(inputs)
    if a != b:
        fails.append("golden text differs between two runs")
    for f in fails:
        print("FAIL %s" % f)
    print("selfcheck %s (%d failures)" % ("ok" if not fails else "FAILED", len(fails)))
    return 1 if fails else 0


def opt(argv, name, default=None):
    if name in argv:
        i = argv.index(name)
        return argv[i + 1]
    return default


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    inputs = opt(argv, "--inputs", INPUTS)
    if cmd == "golden":
        txt = golden_text(inputs)
        if "--check" in argv:
            with open(GOLDEN, encoding="utf-8") as f:
                same = f.read() == txt
            print("golden %s" % ("matches" if same else "DIFFERS"))
            return 0 if same else 1
        with open(GOLDEN, "w", encoding="utf-8", newline="\n") as f:
            f.write(txt)
        print("wrote %s" % GOLDEN)
        return 0
    if cmd == "vectors":
        _shipped_gods(inputs)
        print("\n".join(vector_lines()))
        return 0
    if cmd == "identity":
        txt = identity_text(inputs, opt(argv, "--cli", CLI_057))
        if "--check" in argv:
            with open(IDENTITY, encoding="utf-8") as f:
                same = f.read() == txt
            print("identity %s" % ("matches" if same else "DIFFERS"))
            return 0 if same else 1
        with open(IDENTITY, "w", encoding="utf-8", newline="\n") as f:
            f.write(txt)
        print("wrote %s" % IDENTITY)
        return 0
    if cmd == "check-world":
        return check_world(argv[1], opt(argv, "--tuning"), opt(argv, "--data"), opt(argv, "--cli"))
    if cmd == "dump":
        w = load_world(argv[1])
        t = tuning_of(opt(argv, "--tuning")) if opt(argv, "--tuning") or "sky" not in stages_of(w["meta"]) \
            else tuning_from_meta(w["meta"])
        res = derive(w, t, asterisms_of(opt(argv, "--data")))
        for tn in NEW_TABLES:
            for r in res[tn]:
                print("%s %s" % (tn, "|".join(map(str, r))))
        for k, v in res["meta"].items():
            print("meta %s %d" % (k, v))
        print("\n".join(sky_block(res)))
        return 0
    if cmd == "census":
        return census(argv[1], opt(argv, "--tuning"))
    if cmd == "selfcheck":
        return selfcheck(inputs)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
