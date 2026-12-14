#!/usr/bin/env python3
"""The test writer's independent reference for P6-04, sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md
r3; generator 0.46.0, schema 23, world report v5). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_04_sites_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py vectors
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py inputs [--cli PATH] [--out DIR]
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py identity [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py fixture-tuning
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py check-world DB [--tuning shipped|small|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py dump DB [--tuning shipped|small|DIR]
    python3 -B worldgen/tests/reference/p6_04_sites_reference.py selfcheck [--inputs DIR]

What it holds:
  - the tuning `derive.sites` (10) with its bounds and the data check `sites_rings`;
  - the intents and ids of 5, the placement of 6 (taken and near masks, the four levels, anchors and weights by
    kind, streams 163 and 164), resting places and `event_site` (7), dungeons (8), `site_layout` (4), the reader
    checks S1 to E1 with r3's S8, D1a and D1b (14), the `[derived_sites]` block of world report v5 (15) and the
    glyphs and pixels of 16; r3 (section 31): burial grounds (6.5), the restless dead (8.2a), dungeon rows of tombs
    and barrows only with something inside (8.1, L-S7), one hoard one dungeon (8.3 item 4), levels (8.4), glyphs
    without plates (16.1) and invariants 10 to 13 (20);
  - the hand-made grids of worldgen/tests/data/sites/grids.txt (23.4) and the vectors of 24 in
    worldgen/tests/golden/p6-04-sites.txt;
  - `check-world DB`: on a 0.45.0 world (no `sites` stage) it computes the four tables, runs its own reader on them
    and the invariants of 20; on a 0.46.0 world it compares every stored row of the four tables (and, with --cli, the
    `[derived_sites]` lines of `report`) with the recomputation. History is never changed by this stage, so a 0.45.0
    world is the stage's exact input (S-R9).
Readings where the spec is open are R-1 to R-n in docs/reviews/p6-04-tests-notes.md (marked `R-n` below); the
readings of r3 are R3-1 to R3-n there (marked `R3-n`).
Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import os
import sqlite3
import struct
import subprocess
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import core_reference as cr  # noqa: E402
import p0_world_check as pw  # noqa: E402
import p3_names_reference as nr  # noqa: E402
import p6_03_routes_reference as r3  # noqa: E402  (the points codec of P6-03 13.2 and the P6-02 fixture roots)

VERSION = "0.46.0"
SCHEMA = 23
REPORT_HEADER = "# worldgen report v5"
STREAM_PLACE = "derive.sites.place"
STREAM_LAYOUT = "derive.sites.layout"
STREAM_PLACE_NUMBER, STREAM_LAYOUT_NUMBER, STREAM_COUNT = 163, 164, 164
LEVELS_MAX = 4
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-04-sites.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-04-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "sites")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-04", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_045 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-04-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

TAG_HIST = cr.tag_value("UNM:HIST")

# 12.2: codes
SITE_BATTLEFIELD, SITE_BARROW, SITE_TOMB, SITE_GRAVE, SITE_RUIN = 11, 12, 13, 14, 15
SITE_WORDS = {11: "battlefield", 12: "barrow", 13: "tomb", 14: "grave", 15: "ruin"}
ORIGIN_TOMB, ORIGIN_MINE, ORIGIN_FORTRESS, ORIGIN_SANCTUM, ORIGIN_LAIR = 1, 2, 3, 4, 5
ORIGIN_WORDS = {1: "tomb", 2: "mine", 3: "fallen fortress", 4: "cult sanctum", 5: "lair"}
INHABITANT_WORDS = {0: "", 1: "monster", 2: "horror awake", 3: "horror sealed", 4: "cult", 5: "restless dead"}   # r3: 5
GOAL_WORDS = {0: "", 1: "artifact", 2: "hoard", 3: "book", 4: "seal"}
LINK_ORIGIN, LINK_RESTING, LINK_LAID = 1, 2, 3
BATTLE_KINDS = (22, 23, 71, 85)
EV_FELL, EV_HERO_SLAIN, EV_TOWER, EV_TOWER_TAKEN, EV_DEEPENED = 86, 89, 90, 109, 93
EV_WOKEN, EV_SEALED, EV_WARREN_SEALED, EV_BURIED, EV_ROAD = 94, 95, 99, 116, 142
EV_CORRUPTED, EV_BEARER, EV_CAST_OUT = 117, 118, 119   # r3, 2 and 8.2a
META_BARROW, META_FALLBACKS = "sites.barrow_min_dead", "sites.fallbacks"

# 10: (field, lo, hi, shipped), in file order
FIELDS = (
    ("field_min_cells", 0, 64, 3),
    ("field_max_cells", 1, 128, 24),
    ("pass_field_cells", 1, 64, 6),
    ("road_permille", 1000, 20000, 3000),
    ("barrow_min_dead", 1, 1000000, 400),
    ("barrow_max_cells", 1, 32, 4),
    ("tomb_min_cells", 0, 64, 4),
    ("tomb_max_cells", 1, 128, 16),
    ("caster_tomb_max_cells", 1, 64, 6),
    ("grave_max_cells", 1, 64, 8),
    ("settlement_gap_cells", 0, 16, 2),
    ("fallback_factor", 1, 4, 2),
)
FIELD_NAMES = tuple(f[0] for f in FIELDS)
SMALL_EDITS = {"barrow_min_dead": 50, "field_max_cells": 8, "fallback_factor": 1}   # 23.4

# 15: the keys of [derived_sites], in order
DERIVED_KEYS = ("battles", "battlefields", "battlefields_at_pass", "battlefields_beside_road_permille", "barrows",
                "tombs", "burial_grounds", "graves", "ruins", "placement_fallbacks", "resting_artifacts", "dungeons",
                "dungeons_with_content", "dungeons_by_origin", "dungeon_inhabitants", "dungeon_goals", "dungeon_levels_p50", "event_site_rows")

# 16.1 (r3, L-S12): glyphs and colours; a body of class 2 and a 4-connected outline of class 3, no halo
GLYPH_IDS = {11: 28, 12: 29, 13: 30, 14: 31}
GLYPH_NAMES = {28: "battlefield", 29: "barrow", 30: "tomb", 31: "grave"}
MARKER_HALO, MARKER_INK = (240, 240, 240), (0, 0, 0)
MARKER_BATTLE, MARKER_BARROW, MARKER_TOMB = (170, 30, 30), (112, 132, 82), (165, 165, 175)
GLYPH_COUNTS = {28: (0, 12, 23), 29: (0, 13, 14), 30: (0, 13, 14), 31: (0, 3, 8)}   # (halo, fill, ink), 16.1
GLYPH_ART = {   # 16.1's reference drawings, F fill, K ink, . nothing (no halo)
    28: (".K...K.", "KFK.KFK", ".KFKFK.", "KFKFKFK", ".KFKFK.", "KFKFKFK", ".K.K.K."),
    29: (".......", "..KKK..", ".KFFFK.", "KFFFFFK", "KFFFFFK", ".KKKKK.", "......."),
    30: ("...K...", "..KFK..", ".KFFFK.", ".KFFFK.", ".KFFFK.", ".KFFFK.", "..KKK.."),
    31: ("..K..", ".KFK.", ".KFK.", ".KFK.", "..K.."),
}

# world cases of 24: (name, tuning name, data root of the 0.45.0 input, seed, size)
GOLDEN_CASES = ([("sites-small-%d-512" % s, "small", "roads-small", s, 512) for s in range(5)] +
                [("shipped-0-1024", "shipped", "shipped", 0, 1024), ("shipped-1-1024", "shipped", "shipped", 1, 1024)])
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))
EXTRA_INPUTS = ([("sites-small-%d-512" % s, "roads-small", s, 512) for s in range(5, 10)] +
                [("shipped-%d-512" % s, "shipped", s, 512) for s in range(10)] +
                [("shipped-%d-1024" % s, "shipped", s, 1024) for s in range(2, 10)])


class Fatal(Exception):
    pass


def fatal(msg):
    raise SystemExit("p6_04_sites_reference: " + msg)


# ---------------------------------------------------------------------------
# 10: tuning
# ---------------------------------------------------------------------------

def shipped_tuning():
    return {n: v for n, _lo, _hi, v in FIELDS}


def small_tuning():
    t = shipped_tuning()
    t.update(SMALL_EDITS)
    return t


def read_tuning_file(path):
    with open(path, "rb") as f:
        doc = tomllib.load(f)
    t = doc.get("derive", {}).get("sites")
    if t is None:
        fatal("%s has no [derive.sites]" % path)
    return dict(t)


def tuning_of_root(root):
    """derive.sites of a data root: its derive/sites.toml when present, else the spec's shipped values (R-1: the
    shipped file is the engineer's; until it exists the spec's table of 10 stands in)."""
    p = os.path.join(root, "derive", "sites.toml")
    return read_tuning_file(p) if os.path.exists(p) else shipped_tuning()


def tuning_for(name):
    if name == "shipped":
        return tuning_of_root(os.path.join(REPO, "game", "data"))
    if name == "small":
        return tuning_of_root(DATA_DIR)
    if os.path.isdir(name):
        return tuning_of_root(name)
    fatal("unknown tuning %s" % name)


def tuning_messages(t):
    """10's bounds in the loader's form, then the data check `sites_rings` (both messages, in that order)."""
    out = []
    for name, lo, hi, _v in FIELDS:
        if name not in t:
            out.append("missing required field \"%s\"" % name)
        elif not (lo <= t[name] <= hi):
            out.append("'derive.sites.%s' is %d; expected an integer from %d to %d" % (name, t[name], lo, hi))
    if out:
        return out
    if t["field_min_cells"] > t["field_max_cells"]:
        out.append("field_min_cells %d is above field_max_cells %d" % (t["field_min_cells"], t["field_max_cells"]))
    if t["tomb_min_cells"] > t["tomb_max_cells"]:
        out.append("tomb_min_cells %d is above tomb_max_cells %d" % (t["tomb_min_cells"], t["tomb_max_cells"]))
    return out


def tuning_text(t, head):
    lines = [head, "# Written by worldgen/tests/reference/p6_04_sites_reference.py (never from C++ output).",
             "[derive.sites]"]
    lines += ["%s = %d" % (n, t[n]) for n in FIELD_NAMES]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# 2, 4, 11: draws, layout seeds
# ---------------------------------------------------------------------------

def draw(key, w0, a, b, k):
    return cr.hash_words(TAG_HIST, [cr.u64(key), cr.u64(w0), cr.u64(a), cr.u64(b), cr.u64(k)])


def as_i64(u):
    """4: the stored two's-complement value of a 64-bit draw."""
    assert 0 <= u < (1 << 64)
    return u if u < (1 << 63) else u - (1 << 64)


def layout_seed(seed, sid):
    return as_i64(draw(cr.stream_key(seed, STREAM_LAYOUT), 0, sid, 0, 0))


def place_key(seed):
    return cr.stream_key(seed, STREAM_PLACE)


def height_mm(e):
    return 40 * e if e > 0 else 100 * e   # P1-07 3.2


def octile5(dx, dy):
    ax, ay = abs(dx), abs(dy)
    return 5 * max(ax, ay) + 2 * min(ax, ay)


def pq(xs, q):
    """P6-03 16's pQ: the element at (n - 1) q div 100 of the ascending list; 0 for none."""
    xs = sorted(xs)
    return xs[(len(xs) - 1) * q // 100] if xs else 0


# ---------------------------------------------------------------------------
# Inputs (2): a world file or a hand-made grid
# ---------------------------------------------------------------------------

class Event:
    __slots__ = ("id", "year", "kind", "region", "roles", "values", "causes")

    def __init__(self, eid, year, kind, region):
        self.id, self.year, self.kind, self.region = eid, year, kind, region
        self.roles = {}
        self.values = {}
        self.causes = []

    def role(self, name):
        v = self.roles.get(name)
        return v[0] if v else 0


class World:
    def __init__(self):
        self.N = 0
        self.seed = 0
        self.E = 0
        self.stages = []
        self.meta = {}
        self.water = self.walk = self.region = self.elev = None
        self.bounds = {}        # region -> (x0, y0, x1, y1)
        self.rseed = {}         # region -> (seed_x, seed_y)
        self.passes = {}        # id -> (col_x, col_y, [cells])
        self.events = {}        # id -> Event (kind, year, region for every event; roles, values, causes where read)
        self.settlements = {}   # id -> dict(x, y, region, founded, ruined, ruin_event, owner, kind)
        self.sites = {}         # id -> dict(kind, region, x, y, settlement, monster, origin_event, origin_year)
        self.figures = {}       # id -> dict(role, status, civ, died, death_event, death_region, death_settlement)
        self.monsters = {}      # id -> dict(kind, lair, status, hoard)
        self.wake = {}          # monster kind -> wake
        self.holdings = []      # dicts: artifact, seq, to, state, type, holder, region, settlement, site, x, y, event
        self.books = {}         # id -> author
        self.factions = {}      # id -> status
        self.roads = []         # (id, kind, built_year, ended_year, built_event, trace, [cells])
        self.artifact_god = {}  # (r3) artifact -> god
        self.god_camp = {}      # (r3) god -> camp
        self.ruled = []         # (r3) `relation` rows of kind `ruled`, a figure (6) over a civilization (3):
                                #      (figure, civ, since, until or None, since_event, until_event)
        self.stored = None      # dict of the four tables' stored rows (a world with the tables) or None

    def cell(self, x, y):
        return y * self.N + x

    def xy(self, c):
        return c % self.N, c // self.N


NEEDED_KINDS = BATTLE_KINDS + (EV_FELL, EV_HERO_SLAIN, EV_TOWER, EV_TOWER_TAKEN, EV_DEEPENED, 94, 95, 96, 97, 98, 99,
                               108, 131, EV_BURIED, EV_ROAD, EV_CORRUPTED, EV_BEARER, EV_CAST_OUT)


def load_world(path):
    w = World()
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s, a=(): conn.execute(s, a).fetchall()   # noqa: E731
        meta = dict(q("SELECT key, value FROM meta"))
        w.meta = meta
        w.N = int(meta["param.map_size"])
        w.seed = int(meta["seed"])
        w.E = int(meta.get("history_end_year", "0"))
        w.stages = meta.get("stages", "").split(",")
        layers = {}
        for name, data in q("SELECT name, data FROM layer ORDER BY id"):
            if name in ("elevation", "water", "walk_area", "region"):
                layers[name] = pw.decode_blob(bytes(data))[4]
        w.water, w.walk, w.region, w.elev = layers["water"], layers["walk_area"], layers["region"], layers["elevation"]
        tables = {r[0] for r in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        for rid, x0, y0, x1, y1, sx, sy in q("SELECT id, x_min, y_min, x_max, y_max, seed_x, seed_y FROM region ORDER BY id"):
            w.bounds[rid] = (x0, y0, x1, y1)
            w.rseed[rid] = (sx, sy)
        for pid, cx, cy, blob in q("SELECT id, col_x, col_y, path FROM pass ORDER BY id"):
            b = bytes(blob)   # P1-01 9.1: u32 little-endian cell indices
            w.passes[pid] = (cx, cy, [int.from_bytes(b[k:k + 4], "little") for k in range(0, len(b), 4)])
        if "event" in tables:
            role = {(k, s): n for k, s, n in q("SELECT kind, seq, role FROM event_kind_role")}
            vkey = {(k, s): n for k, s, n in q("SELECT kind, seq, key FROM event_kind_value")}
            for eid, year, kind, reg in q("SELECT id, year, kind, region FROM event ORDER BY id"):
                w.events[eid] = Event(eid, year, kind, reg)
            ks = ",".join(str(k) for k in NEEDED_KINDS)
            if "artifact_holding" in tables:   # L-S2: the events of open state-5 holdings (a grave's origin)
                ks += ") OR e.id IN (SELECT event FROM artifact_holding WHERE state = 5 AND to_year IS NULL"
            for eid, _seq, r, ent in q("SELECT p.event, p.seq, p.role, p.entity_id FROM event_participant p JOIN event e "
                                       "ON e.id = p.event WHERE e.kind IN (%s) ORDER BY p.event, p.seq" % ks):
                e = w.events[eid]
                e.roles.setdefault(role[(e.kind, r)], []).append(ent)
            for eid, seq, val in q("SELECT v.event, v.seq, v.value FROM event_value v JOIN event e ON e.id = v.event "
                                   "WHERE e.kind IN (%s) ORDER BY v.event, v.seq" % ks):
                e = w.events[eid]
                e.values[vkey[(e.kind, seq)]] = val
            for eid, cause in q("SELECT c.event, c.cause FROM event_cause c JOIN event e ON e.id = c.event "
                                "WHERE e.kind IN (%s) ORDER BY c.event, c.cause" % ks):
                w.events[eid].causes.append(cause)
        if "settlement" in tables:
            for sid, x, y, reg, f, ry, rev, own, kind in q(
                    "SELECT id, x, y, region, founded_year, ruined_year, ruin_event, owner_civ, kind FROM settlement ORDER BY id"):
                w.settlements[sid] = dict(x=x, y=y, region=reg, founded=f, ruined=ry, ruin_event=rev, owner=own, kind=kind)
        if "site" in tables:
            for sid, kind, reg, x, y, s, civ, mon, oy, oe in q(
                    "SELECT id, kind, region, x, y, settlement, founder_civ, monster, origin_year, origin_event FROM site ORDER BY id"):
                w.sites[sid] = dict(kind=kind, region=reg, x=x, y=y, settlement=s, civ=civ, monster=mon, origin_year=oy,
                                    origin_event=oe)
        if "figure" in tables:
            for fid, rl, st, civ, died, de, dr, ds in q(
                    "SELECT id, role, status, civ, died, death_event, death_region, death_settlement FROM figure ORDER BY id"):
                w.figures[fid] = dict(role=rl, status=st, civ=civ, died=died, death_event=de, death_region=dr,
                                      death_settlement=ds)
        if "monster" in tables:
            for mid, kind, lair, st, hoard in q("SELECT id, kind, lair_site, status, hoard FROM monster ORDER BY id"):
                w.monsters[mid] = dict(kind=kind, lair=lair, status=st, hoard=hoard)
            for kid, wake in q("SELECT id, wake FROM monster_kind ORDER BY id"):
                w.wake[kid] = wake
        if "artifact_holding" in tables:
            for r in q("SELECT artifact, seq, to_year, state, holder_type, holder, region, settlement, site, x, y, event "
                       "FROM artifact_holding ORDER BY artifact, seq"):
                w.holdings.append(dict(zip(("artifact", "seq", "to", "state", "type", "holder", "region", "settlement",
                                            "site", "x", "y", "event"), r)))
        if "book" in tables:
            w.books = dict(q("SELECT id, author FROM book ORDER BY id"))
        if "faction" in tables:
            w.factions = dict(q("SELECT id, status FROM faction ORDER BY id"))
        if "artifact" in tables:   # r3, 2: `artifact.god`
            w.artifact_god = dict(q("SELECT id, god FROM artifact ORDER BY id"))
        if "god" in tables:        # r3, 2: `god.camp`
            w.god_camp = dict(q("SELECT id, camp FROM god ORDER BY id"))
        if "relation" in tables:   # r3, 2: the `ruled` rows (a figure over a civilization)
            w.ruled = [tuple(r) for r in q("SELECT a_id, b_id, since, until, since_event, until_event FROM relation "
                                           "WHERE kind = 'ruled' AND a_type = 6 AND b_type = 3 "
                                           "ORDER BY b_id, since_event, a_id")]
        if "road" in tables:
            for rid, kind, by, ey, be, tr, blob in q(
                    "SELECT id, kind, built_year, ended_year, built_event, trace, points FROM road ORDER BY id"):
                w.roads.append((rid, kind, by, ey, be, tr, r3.decode_points(bytes(blob), w.N)))
        if "derived_site" in tables:
            w.stored = {
                "derived_site": [tuple(r) for r in q("SELECT id, kind, region, x, y, settlement, founder_civ, origin_year, "
                                                     "origin_event FROM derived_site ORDER BY id")],
                "site_layout": [tuple(r) for r in q("SELECT site, layout_seed FROM site_layout ORDER BY site")],
                "dungeon": [tuple(r) for r in q("SELECT site, origin, inhabitant_type, inhabitant, goal_type, goal, levels "
                                                "FROM dungeon ORDER BY site")],
                "event_site": [tuple(r) for r in q("SELECT event, site, link FROM event_site ORDER BY event, site")],
            }
    finally:
        conn.close()
    return w


# ---------------------------------------------------------------------------
# 2, 5: the record's facts
# ---------------------------------------------------------------------------

def battles(w):
    return [e for e in sorted(w.events) if w.events[e].kind in BATTLE_KINDS]


def pass_of(e):
    """2: 23's value `pass`, or the value `pass` of 71 or 85 when non-zero, else 0."""
    if e.kind in (23, 71, 85):
        return e.values.get("pass", 0)
    return 0


def dead_of(e):
    return e.values.get("winner_dead", 0) + e.values.get("loser_dead", 0)


def battle_of(w, eid):
    """2: the smallest cause of the event that is a battle; 0 when it cites none (or when the event is unknown)."""
    e = w.events.get(eid)
    if e is None:
        return 0
    for c in sorted(e.causes):
        ce = w.events.get(c)
        if ce is not None and ce.kind in BATTLE_KINDS:
            return c
    return 0


def tower_of(w, fid):
    """2: the `site` of the 90 or 109 of largest id naming the figure as `figure` with year <= its `died`; 0 none."""
    f = w.figures[fid]
    best = 0
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind in (EV_TOWER, EV_TOWER_TAKEN) and fid in e.roles.get("figure", []) and \
                f["died"] is not None and e.year <= f["died"]:
            best = eid
    return w.events[best].role("site") if best else 0


def died_at_home(w, fid):
    """5.1 (S-R5): 'ruler' a ruler of status 3 with a death settlement; 'caster' a caster of status 3 with a tower."""
    f = w.figures[fid]
    if f["status"] != 3:
        return None
    if f["role"] == 1 and f["death_settlement"] > 0:
        return "ruler"
    if f["role"] == 5 and tower_of(w, fid) > 0:
        return "caster"
    return None


def stands(s, Y):
    return s["founded"] <= Y and (s["ruined"] is None or Y < s["ruined"])


def is_alive(m):
    return m["status"] in (1, 2)


def seal_of(w, mid):
    """2: the event of largest id of kinds 94 to 99 naming the monster as `monster` when it is a 95 or 99; else 0."""
    last = last_deep(w, mid)
    return last if last and w.events[last].kind in (EV_SEALED, EV_WARREN_SEALED) else 0


def last_deep(w, mid):
    cache = w.__dict__.setdefault("_deep", None)
    if cache is None:
        cache = {}
        for eid in sorted(w.events):
            e = w.events[eid]
            if 94 <= e.kind <= 99:
                for m in e.roles.get("monster", []):
                    cache[m] = eid
        w._deep = cache
    return cache.get(mid, 0)


def is_horror(w, mid):
    return w.wake.get(w.monsters[mid]["kind"], 0) == 3


def mine_depth(w, site):
    d = 0
    for e in w.events.values():
        if e.kind == EV_DEEPENED and e.role("site") == site:
            d = max(d, e.values.get("depth", 0))
    return d


def grave_origins(w):
    """L-S2 (2026-12-13): f -> the origin event of f's grave if f needs one: its smallest 116, else (a figure buried
    with an artifact that no 116 names) the event of the open state-5 holding of smallest artifact whose holder is f."""
    out = {f: evs[0] for f, evs in buried_events(w).items()}
    for h in w.holdings:   # ascending (artifact, seq): the first open holding of f is its smallest artifact
        if h["to"] is None and h["state"] == 5 and h["holder"] not in out:
            out[h["holder"]] = h["event"]
    return out


def buried_events(w):
    """f -> the ascending ids of the 116s naming f as `figure`."""
    out = {}
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind == EV_BURIED:
            for f in e.roles.get("figure", []):
                out.setdefault(f, []).append(eid)
    return out


def is_evil(w, a):
    """r3, 2: artifact a is evil when its god is not 0 and that god's camp is 2 (P5-11 6.12)."""
    g = w.artifact_god.get(a, 0)
    return g != 0 and w.god_camp.get(g) == 2


def ruler_of(w, eid):
    """r3, 2: the ruler of an event of kind 117: the smallest `a_id` of the `ruled` rows over its `civilization` c
    with since_event <= e and (until NULL or until_event > e); 0 when none."""
    c = w.events[eid].role("civilization")
    best = 0
    for f, civ, _since, until, se, ue in w.ruled:
        if civ == c and se <= eid and (until is None or ue > eid) and (best == 0 or f < best):
            best = f
    return best


def walkers(w):
    """r3, 2: figure -> its largest corruption (a 118 naming it as `figure`, a 117 whose ruler it is), for the
    figures that walk: no 119 naming it as `figure` has an id greater than that corruption (R3-3: S-R17)."""
    cache = w.__dict__.get("_walk")
    if cache is not None:
        return cache
    last, cast = {}, {}
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind == EV_BEARER:
            for f in e.roles.get("figure", []):
                last[f] = eid
        elif e.kind == EV_CORRUPTED:
            f = ruler_of(w, eid)
            if f:
                last[f] = eid
        elif e.kind == EV_CAST_OUT:
            for f in e.roles.get("figure", []):
                cast[f] = eid
    w._walk = {f: c for f, c in last.items() if cast.get(f, 0) < c}
    return w._walk


def evil_holders(w):
    """r3, 8.2a rule b: the holders of an open state-5 holding of an evil artifact (R3-4: any holder type)."""
    return {h["holder"] for h in w.holdings if h["to"] is None and h["state"] == 5 and is_evil(w, h["artifact"])}


def fallen_in(w, b):
    """r3, 8.2a rule c: the figures of status 4 whose death_event is an 86 whose battle is b, ascending."""
    out = []
    for fid in sorted(w.figures):
        f = w.figures[fid]
        de = w.events.get(f["death_event"])
        if f["status"] == 4 and de is not None and de.kind == EV_FELL and battle_of(w, de.id) == b:
            out.append(fid)
    return out


def butchers_battle(w, b):
    """r3, 8.2a rule c: battle b has a cause of kind 118."""
    e = w.events.get(b)
    return e is not None and any(c in w.events and w.events[c].kind == EV_BEARER for c in e.causes)


# ---------------------------------------------------------------------------
# 5: intents
# ---------------------------------------------------------------------------

def barrow_battles(w, barrow_min_dead):
    """5.1: battles with D_b >= barrow_min_dead, or that are the battle of some 86."""
    of86 = set()
    for e in w.events.values():
        if e.kind == EV_FELL:
            b = battle_of(w, e.id)
            if b:
                of86.add(b)
    return {b for b in battles(w) if dead_of(w.events[b]) >= barrow_min_dead or b in of86}


def intents(w, barrow_min_dead):
    """5.1 and 5.2: (origin_event, kind, key, origin_year, settlement, founder_civ, subject) sorted ascending by
    (origin_event, kind, key)."""
    out = []
    bb = barrow_battles(w, barrow_min_dead)
    for b in battles(w):
        e = w.events[b]
        out.append((b, SITE_BATTLEFIELD, 0, e.year, 0, e.role("winner"), b))
        if b in bb:
            out.append((b, SITE_BARROW, 0, e.year, 0, e.role("winner"), b))
    tombs = set()
    for fid in sorted(w.figures):
        how = died_at_home(w, fid)
        if how is None:
            continue
        f = w.figures[fid]
        s = f["death_settlement"] if how == "ruler" else w.sites[tower_of(w, fid)]["settlement"]
        out.append((f["death_event"], SITE_TOMB, fid, f["died"], s, f["civ"], fid))
        tombs.add(fid)
    barrows = {b for b in bb}
    for fid, oe in sorted(grave_origins(w).items()):
        if fid in tombs:
            continue
        f = w.figures.get(fid)
        if f is not None and f["status"] == 4 and battle_of(w, f["death_event"]) in barrows:
            continue   # 7.1 rule 2: rests in the barrow of its battle
        e = w.events[oe]
        out.append((e.id, SITE_GRAVE, fid, e.year, 0, e.role("civilization"), fid))
    for sid in sorted(w.settlements):
        s = w.settlements[sid]
        if s["ruined"] is not None:
            out.append((s["ruin_event"], SITE_RUIN, sid, s["ruined"], sid, s["owner"], sid))
    out.sort(key=lambda r: (r[0], r[1], r[2]))
    return out


# ---------------------------------------------------------------------------
# 6: placement
# ---------------------------------------------------------------------------

class Masks:
    def __init__(self, w, t):
        N = w.N
        self.taken = bytearray(N * N)
        self.near = bytearray(N * N)
        for s in w.sites.values():
            self.taken[w.cell(s["x"], s["y"])] = 1
        g = t["settlement_gap_cells"] - 1
        for s in w.settlements.values():
            self.taken[w.cell(s["x"], s["y"])] = 1
            if g >= 0:
                for y in range(max(0, s["y"] - g), min(N - 1, s["y"] + g) + 1):
                    for x in range(max(0, s["x"] - g), min(N - 1, s["x"] + g) + 1):
                        self.near[y * N + x] = 1


def road_cells_index(w):
    """cell -> the road rows of kind 1 or 2 through it: (built_year, ended_year)."""
    idx = w.__dict__.get("_roadidx")
    if idx is None:
        idx = {}
        for rid, kind, by, ey, _be, _tr, cells in w.roads:
            if kind in (1, 2):
                for c in cells:
                    idx.setdefault(c, []).append((by, ey))
        w._roadidx = idx
    return idx


def beside(w, c, Y):
    """6.3: a cell within Chebyshev distance 1 of c is a cell of a road row of kind 1 or 2 in force in year Y."""
    idx = road_cells_index(w)
    if not idx:
        return False
    N = w.N
    x, y = c % N, c // N
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            xx, yy = x + dx, y + dy
            if 0 <= xx < N and 0 <= yy < N:
                for by, ey in idx.get(yy * N + xx, ()):
                    if by <= Y and (ey is None or Y < ey):
                        return True
    return False


def is_beach(w, c):
    if w.water[c] != 0:
        return False
    N = w.N
    x, y = c % N, c // N
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dx or dy:
                xx, yy = x + dx, y + dy
                if 0 <= xx < N and 0 <= yy < N and w.water[yy * N + xx] == 3:
                    return True
    return False


def weight_f(w, t, fmode, c, A, year):
    if fmode == "flat":
        return 1000
    if fmode == "road":
        return t["road_permille"] if beside(w, c, year) else 1000
    if fmode == "rise":
        return 2000 if height_mm(w.elev[c]) >= height_mm(w.elev[A]) else 1000
    raise AssertionError(fmode)


def candidates(w, t, masks, R, A, rmin, rmax, walk, extra, fmode, year):
    """6.2 level 0 (or level 1 with walk False, extra None, rmin 0): [(cell, D, w)] in ascending cell index."""
    N = w.N
    ax, ay = A % N, A // N
    Wt = 5 * rmax + 1
    out = []
    for y in range(max(0, ay - rmax), min(N - 1, ay + rmax) + 1):
        for x in range(max(0, ax - rmax), min(N - 1, ax + rmax) + 1):
            c = y * N + x
            if w.region[c] != R or w.water[c] != 0 or masks.taken[c] or masks.near[c]:
                continue
            D = octile5(x - ax, y - ay)
            if not (5 * rmin <= D <= 5 * rmax):
                continue
            if walk and w.walk[c] <= 0:
                continue
            if extra == "beach" and not is_beach(w, c):
                continue
            f = weight_f(w, t, fmode, c, A, year)
            wt = cr.checked_mul(Wt - D, f)
            out.append((c, D, wt))
    return out


def region_cells(w, R):
    N = w.N
    x0, y0, x1, y1 = w.bounds[R]
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            c = y * N + x
            if w.region[c] == R:
                yield c


def place(w, t, masks, kp, kind, key, R, A, rmin, rmax, walk, extra, fmode, year):
    """6.2: (cell, level)."""
    cand = candidates(w, t, masks, R, A, rmin, rmax, walk, extra, fmode, year)
    if cand:
        i = nr.weighted(draw(kp, kind, key, 0, 0), [c[2] for c in cand])
        return cand[i][0], 0
    cand = candidates(w, t, masks, R, A, 0, rmax * t["fallback_factor"], False, None, fmode, year)
    if cand:
        i = nr.weighted(draw(kp, kind, key, 0, 1), [c[2] for c in cand])
        return cand[i][0], 1
    N = w.N
    ax, ay = A % N, A // N
    best = None
    for c in region_cells(w, R):
        if w.water[c] == 0 and not masks.taken[c] and not masks.near[c]:
            k = (octile5(c % N - ax, c // N - ay), c)
            if best is None or k < best:
                best = k
    if best is not None:
        return best[1], 2
    for c in region_cells(w, R):
        if w.water[c] == 0:
            k = (octile5(c % N - ax, c // N - ay), c)
            if best is None or k < best:
                best = k
    if best is not None:
        return best[1], 3
    raise Fatal("sites: region %d has no dry cell" % R)


def default_anchor(w, R, Y):
    """6.3 (S-R4): the oldest settlement of R standing in Y, by (founded_year, id); else the region's seed cell."""
    best = None
    for sid in sorted(w.settlements):
        s = w.settlements[sid]
        if s["region"] == R and stands(s, Y):
            k = (s["founded"], sid)
            if best is None or k < best:
                best = k
    if best is not None:
        s = w.settlements[best[1]]
        return w.cell(s["x"], s["y"]), "town"
    sx, sy = w.rseed[R]
    return w.cell(sx, sy), "seed"


def road_of_event(w, eid):
    """R-5: the road row whose built_event is eid (the smallest id when several)."""
    for r in w.roads:
        if r[4] == eid:
            return r
    return None


def battlefield_spec(w, t, b):
    """6.3: (R, A, rmin, rmax, walk, extra, fmode, anchor word) of a battle's battlefield."""
    e = w.events[b]
    R = e.region
    p = pass_of(e)
    if p > 0:
        A, word = None, None
        cx, cy, path = w.passes[p]
        if w.region[w.cell(cx, cy)] == R:
            A, word = w.cell(cx, cy), "pass-col"
        else:
            for c in path:
                if w.region[c] == R:
                    A, word = c, "pass-path"
                    break
        if A is None:
            A, word = default_anchor(w, R, e.year)
        return R, A, 0, t["pass_field_cells"], False, None, "flat", "pass:" + word
    if e.values.get("gate", 0) >= 1:
        A, word = None, None
        c142 = [c for c in sorted(e.causes) if c in w.events and w.events[c].kind == EV_ROAD]
        r = road_of_event(w, c142[0]) if c142 else None
        if r is not None and r[6]:
            cells = r[6]
            for i in range(1, len(cells)):
                if w.region[cells[i]] == R and w.region[cells[i - 1]] != R:
                    A, word = cells[i], "way-entry"
                    break
            if A is None:
                for c in cells:
                    if w.region[c] == R:
                        A, word = c, "way-first"
                        break
        if A is None:
            A, word = default_anchor(w, R, e.year)
        return R, A, 0, t["field_max_cells"], True, None, "road", "way:" + word
    A, word = default_anchor(w, R, e.year)
    if e.values.get("landing", 0) == 1:
        return R, A, t["field_min_cells"], t["field_max_cells"], True, "beach", "road", "landing:" + word
    return R, A, t["field_min_cells"], t["field_max_cells"], True, None, "road", word


def grave_spec(w, fid, e116):
    """6.3: (R, A, word) of a grave."""
    f = w.figures[fid]
    if f["status"] == 5:
        de = w.events.get(f["death_event"])
        m = de.role("monster") if de is not None else 0
        L = w.monsters[m]["lair"] if m in w.monsters else 0
        if L > 0 and L in w.sites and w.sites[L]["region"] == f["death_region"]:
            s = w.sites[L]
            return s["region"], w.cell(s["x"], s["y"]), "lair"
    hs = [h for h in w.holdings if h["event"] == e116 and h["state"] == 5]
    if not hs:
        # L-S5 (integration, 6.3; I-2 over R-7): no burial holding: the death region's seed cell (else the 116's region)
        de = w.events.get(e116)
        R = f["death_region"] or (de.region if de is not None else 0)
        if R not in w.rseed:
            raise Fatal("sites: the grave of figure f%d has no region" % fid)
        sx, sy = w.rseed[R]
        return R, w.cell(sx, sy), "seed"
    h = min(hs, key=lambda h: h["artifact"])
    return h["region"], w.cell(h["x"], h["y"]), "holding"


class Derived:
    def __init__(self):
        self.rows = []        # derived_site rows (id, kind, region, x, y, settlement, founder_civ, origin_year, origin_event)
        self.keys = {}        # id -> (kind, key subject)
        self.level = {}       # id -> placement level (None for a ruin and for a later tomb of a burial ground)
        self.anchor = {}      # id -> (anchor word, anchor cell)
        self.fallbacks = 0
        self.layout = []
        self.dungeons = []
        self.links = []
        self.rest = {}        # figure -> site (0 none), for every figure


def derive(w, t, barrow_min_dead=None):
    """The whole stage on its inputs (5 to 8): Derived."""
    bmd = t["barrow_min_dead"] if barrow_min_dead is None else barrow_min_dead
    d = Derived()
    H = max(w.sites) if w.sites else 0
    masks = Masks(w, t)
    kp = place_key(w.seed)
    battlefield_cell = {}
    ground = {}   # (r3, 6.5) settlement -> (region, cell) of its first ruler's tomb
    for k, (oe, kind, key, oy, sett, civ, subj) in enumerate(intents(w, bmd)):
        sid = H + 1 + k
        d.keys[sid] = (kind, subj)
        if kind == SITE_TOMB and w.figures[subj]["role"] == 1 and sett in ground:
            # 6.5: a later tomb of a burial ground takes the first tomb's cell and region: no search, no draw, the
            # taken mask unchanged, not a fallback
            R, c = ground[sett]
            x, y = w.xy(c)
            d.rows.append((sid, kind, R, x, y, sett, civ, oy, oe))
            d.level[sid] = None
            d.anchor[sid] = ("ground", c)
            continue
        if kind == SITE_RUIN:
            s = w.settlements[subj]
            d.rows.append((sid, kind, s["region"], s["x"], s["y"], sett, civ, oy, oe))
            d.level[sid] = None
            d.anchor[sid] = ("ruin", w.cell(s["x"], s["y"]))
            continue
        if kind == SITE_BATTLEFIELD:
            R, A, rmin, rmax, walk, extra, fmode, word = battlefield_spec(w, t, oe)
            dkey, year = oe, oy
        elif kind == SITE_BARROW:
            R, A = w.events[oe].region, battlefield_cell[oe]
            rmin, rmax, walk, extra, fmode, word = 1, t["barrow_max_cells"], True, None, "rise", "battlefield"
            dkey, year = oe, oy
        elif kind == SITE_TOMB:
            f = w.figures[subj]
            if f["role"] == 1:
                s = w.settlements[f["death_settlement"]]
                R, A, rmin, rmax, word = s["region"], w.cell(s["x"], s["y"]), t["tomb_min_cells"], t["tomb_max_cells"], "capital"
            else:
                s = w.sites[tower_of(w, subj)]
                R, A, rmin, rmax, word = s["region"], w.cell(s["x"], s["y"]), 1, t["caster_tomb_max_cells"], "tower"
            walk, extra, fmode, dkey, year = True, None, "road", subj, f["died"]
        else:
            R, A, word = grave_spec(w, subj, oe)
            rmin, rmax, walk, extra, fmode, dkey, year = 1, t["grave_max_cells"], True, None, "flat", subj, oy
        c, level = place(w, t, masks, kp, kind, dkey, R, A, rmin, rmax, walk, extra, fmode, year)
        masks.taken[c] = 1
        if kind == SITE_BATTLEFIELD:
            battlefield_cell[oe] = c
        if kind == SITE_TOMB and w.figures[subj]["role"] == 1:
            ground[sett] = (R, c)
        if level >= 1:
            d.fallbacks += 1
        x, y = w.xy(c)
        d.rows.append((sid, kind, R, x, y, sett, civ, oy, oe))
        d.level[sid] = level
        d.anchor[sid] = (word, A)
    finish(w, d, bmd)
    return d


def finish(w, d, bmd):
    """4, 7, 8 on the derived rows of d."""
    d.layout = [(sid, layout_seed(w.seed, sid)) for sid in sorted(w.sites)] + \
               [(r[0], layout_seed(w.seed, r[0])) for r in d.rows]
    d.rest = resting(w, d)
    d.links = links(w, d)
    d.dungeons = dungeons(w, d, bmd)


# ---------------------------------------------------------------------------
# 7: resting places and event_site
# ---------------------------------------------------------------------------

def resting(w, d):
    """7.1 for every figure: tomb (R-4: the tomb whose origin_event is f's death_event), else for status 4 the barrow
    of the battle of its death_event, else its grave; else 0."""
    # L-S6 (integration, 7.1): the tomb keyed on f first, then the first tomb of f's death event (I-4 over R-4)
    tomb_by_event, tomb_by_fig, barrow_by_battle, grave_by_fig = {}, {}, {}, {}
    for r in d.rows:
        kind, subj = d.keys[r[0]]
        if kind == SITE_TOMB:
            tomb_by_event.setdefault(r[8], r[0])
            tomb_by_fig.setdefault(subj, r[0])
        elif kind == SITE_BARROW:
            barrow_by_battle[r[8]] = r[0]
        elif kind == SITE_GRAVE:
            grave_by_fig[subj] = r[0]
    out = {}
    for fid in sorted(w.figures):
        f = w.figures[fid]
        s = 0
        s = tomb_by_fig.get(fid, 0)
        if not s and f["death_event"] and f["death_event"] in tomb_by_event:
            s = tomb_by_event[f["death_event"]]
        if not s and f["status"] == 4:
            b = battle_of(w, f["death_event"])
            s = barrow_by_battle.get(b, 0) if b else 0
        if not s:
            s = grave_by_fig.get(fid, 0)
        out[fid] = s
    return out


def links(w, d):
    kind_of = {r[0]: r[1] for r in d.rows}
    rows = {}
    for r in d.rows:
        rows[(r[8], r[0])] = LINK_ORIGIN
    for fid in sorted(d.rest):
        s = d.rest[fid]
        if s and kind_of[s] in (SITE_BARROW, SITE_GRAVE):
            rows.setdefault((w.figures[fid]["death_event"], s), LINK_RESTING)
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind == EV_BURIED:
            for fid in e.roles.get("figure", []):
                s = d.rest.get(fid, 0)
                if s:
                    rows.setdefault((eid, s), LINK_LAID)
    return [(k[0], k[1], v) for k, v in sorted(rows.items())]


# ---------------------------------------------------------------------------
# 8: dungeons
# ---------------------------------------------------------------------------

def all_sites(w, d):
    """id -> dict(kind, settlement, monster) over both tables."""
    out = {sid: dict(kind=s["kind"], settlement=s["settlement"], monster=s["monster"]) for sid, s in w.sites.items()}
    for r in d.rows:
        out[r[0]] = dict(kind=r[1], settlement=r[5], monster=0)
    return out


def dungeon_origin(w, sites, sid):
    s = sites[sid]
    k = s["kind"]
    if k in (SITE_TOMB, SITE_BARROW):
        return ORIGIN_TOMB
    if k == 3:
        return ORIGIN_MINE
    if k == 1:
        return ORIGIN_FORTRESS if s["settlement"] > 0 else ORIGIN_LAIR
    if k == SITE_RUIN:
        st = w.settlements[s["settlement"]]
        lair_on = any(o["kind"] == 1 and o["settlement"] == s["settlement"] for o in w.sites.values())
        return ORIGIN_FORTRESS if st["kind"] >= 3 and not lair_on else 0
    if k == 7:
        return ORIGIN_SANCTUM
    return 0


def resting_in(d):
    """r3, 8.2a: site -> F(s), the figures f with rest(f) = s, ascending id."""
    out = {}
    for fid in sorted(d.rest):
        if d.rest[fid]:
            out.setdefault(d.rest[fid], []).append(fid)
    return out


def restless(w, d, sites, sid, F=None):
    """r3, 8.2a for a tomb or barrow: (rule word, inhabitant) of the first rule that applies, else (None, 0)."""
    F = (resting_in(d) if F is None else F).get(sid, [])
    walk = walkers(w)
    for f in F:
        if f in walk:
            return "a", f
    evil = evil_holders(w)
    for f in F:
        if f in evil:
            return "b", f
    if sites[sid]["kind"] == SITE_BARROW:
        b = d.keys[sid][1]   # the barrow's origin_event, its battle
        if butchers_battle(w, b):
            fallen = fallen_in(w, b)
            return "c", (fallen[0] if fallen else 0)
    return None, 0


def inhabitant(w, d, sites, sid, F=None):
    s = sites[sid]
    k = s["kind"]
    if k in (SITE_TOMB, SITE_BARROW):   # r3, 8.2a
        rule, f = restless(w, d, sites, sid, F)
        return (5, f) if rule else (0, 0)
    if k == 1:
        ms = [m for m in sorted(w.monsters) if w.monsters[m]["lair"] == sid and is_alive(w.monsters[m])]
        if not ms:
            return 0, 0
        m = ms[0]
        seal = seal_of(w, m)
        if seal and sid in w.events[seal].roles.get("lair", []):
            return 3, m
        return (2, m) if is_horror(w, m) else (1, m)
    if k == 3:
        best = 0
        for eid in sorted(w.events):
            e = w.events[eid]
            if e.kind in (EV_WOKEN, EV_SEALED) and e.role("site") == sid:
                best = eid
        if best:
            m = w.events[best].role("monster")
            if m in w.monsters and is_alive(w.monsters[m]) and last_deep(w, m) == best:
                return (3, m) if w.events[best].kind == EV_SEALED else (2, m)
        return 0, 0
    if k == 7:
        oe = w.sites[sid]["origin_event"]
        e = w.events.get(oe)
        fac = e.role("faction") if e is not None else 0
        if fac and w.factions.get(fac) in (1, 2):
            return 4, fac
        return 0, 0
    return 0, 0


def mine_seal_event(w, sid):
    best = 0
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind in (EV_WOKEN, EV_SEALED) and e.role("site") == sid:
            best = eid
    return best


def goal(w, d, sites, sid, itype, inh):
    s = sites[sid]
    k = s["kind"]
    best = None
    for h in w.holdings:
        if h["to"] is not None:
            continue
        a = h["artifact"]
        hit = False
        if h["state"] in (6, 4) and h["site"] == sid:
            hit = True
        elif h["state"] == 4 and h["type"] == 4 and k in (1, SITE_RUIN) and s["settlement"] > 0 and h["holder"] == s["settlement"]:
            hit = True
        elif h["state"] == 3 and 1 <= itype <= 3 and h["holder"] == inh:
            hit = True
        elif h["state"] == 5 and d.rest.get(h["holder"], 0) == sid:
            hit = True
        if hit and (best is None or a < best):
            best = a
    if best is not None:
        return 1, best
    if itype == 3:
        return 4, (seal_of(w, inh) if k == 1 else mine_seal_event(w, sid))
    if k == SITE_TOMB:
        kind, fid = d.keys[sid]
        if w.figures[fid]["role"] == 5:
            bs = [b for b in sorted(w.books) if w.books[b] == fid]
            if bs:
                return 3, bs[-1]
    if k == 1:   # r3, 8.3 item 4 (L-S10): one hoard, one dungeon: a lair that is its monster's `lair_site` only
        m = 0
        if 1 <= itype <= 3:
            m = inh
        elif itype == 0 and s["monster"] in w.monsters and w.monsters[s["monster"]]["status"] == 4:
            m = s["monster"]
        if m and w.monsters[m]["lair"] == sid and w.monsters[m]["hoard"] > 0:
            return 2, m
    return 0, 0


def levels(w, d, sites, sid, origin, itype, gtype, bmd):
    """8.4 (r3, L-S11), capped at LEVELS_MAX."""
    s = sites[sid]
    k = s["kind"]
    if k == SITE_TOMB:
        v = 1 + (1 if gtype != 0 else 0) + (1 if itype != 0 else 0)
    elif k == SITE_BARROW:
        v = 1 + (1 if dead_of(w.events[d.keys[sid][1]]) >= 2 * bmd else 0) + (1 if itype != 0 else 0)
    elif origin == ORIGIN_MINE:
        v = 1 + mine_depth(w, sid)
    elif origin == ORIGIN_FORTRESS:
        v = 1 + (1 if w.settlements[s["settlement"]]["kind"] >= 4 else 0) + (1 if itype != 0 else 0)
    elif origin == ORIGIN_SANCTUM:
        v = 1 + (1 if itype != 0 else 0)
    elif origin == ORIGIN_LAIR:
        v = 1 + 2 * (1 if itype in (2, 3) else 0)
    else:
        raise AssertionError(origin)
    return min(v, LEVELS_MAX)


def contents(w, d, bmd):
    """8.1 to 8.4 for every site with an origin, the tombs and barrows with nothing inside included:
    [(site, origin, itype, inhabitant, gtype, goal, levels)] ascending site."""
    sites = all_sites(w, d)
    F = resting_in(d)
    out = []
    for sid in sorted(sites):
        o = dungeon_origin(w, sites, sid)
        if not o:
            continue
        it, inh = inhabitant(w, d, sites, sid, F)
        gt, g = goal(w, d, sites, sid, it, inh)
        out.append((sid, o, it, inh, gt, g, levels(w, d, sites, sid, o, it, gt, bmd)))
    return out


def dungeons(w, d, bmd):
    """8.1 (r3, L-S7): a tomb or barrow has a row only when its inhabitant type or goal type is not 0."""
    sites = all_sites(w, d)
    return [r for r in contents(w, d, bmd)
            if not (sites[r[0]]["kind"] in (SITE_TOMB, SITE_BARROW) and r[2] == 0 and r[4] == 0)]


# ---------------------------------------------------------------------------
# 14: the reader checks, on stored rows
# ---------------------------------------------------------------------------

def site_tables_problem(w, stored, t):
    """14: the first failure, or None. `stored` holds the four tables' rows (ascending primary keys)."""
    ds, sl, dg, es = stored["derived_site"], stored["site_layout"], stored["dungeon"], stored["event_site"]
    if "sites" not in w.stages:
        for name in ("derived_site", "site_layout", "dungeon", "event_site"):
            if stored[name]:
                return "%s: rows in a world without sites" % name
        return None
    bmd = int(w.meta[META_BARROW]) if META_BARROW in w.meta else t["barrow_min_dead"]
    H = max(w.sites) if w.sites else 0
    # S1
    for k, r in enumerate(ds):
        if r[0] != H + 1 + k or not (11 <= r[1] <= 15):
            return "derived_site: s%d is out of place" % r[0]
    # S2
    want = sorted(w.sites) + [r[0] for r in ds]
    got = [r[0] for r in sl]
    for k in range(max(len(want), len(got))):
        a = got[k] if k < len(got) else None
        b = want[k] if k < len(want) else None
        if a != b:
            return "site_layout: rows disagree at s%d" % min(x for x in (a, b) if x is not None)   # R-9
    # S3
    for r in sl:
        if r[1] != layout_seed(w.seed, r[0]):
            return "site_layout: s%d has a bad layout seed" % r[0]
    # S4
    N = w.N
    for r in ds:
        sid, kind, reg, x, y = r[:5]
        ok = 0 <= x < N and 0 <= y < N
        if ok and kind == SITE_RUIN:
            s = w.settlements.get(r[5])
            ok = s is not None and (x, y, reg) == (s["x"], s["y"], s["region"])
        elif ok:
            c = y * N + x
            ok = w.region[c] == reg and w.water[c] == 0
        if not ok:
            return "derived_site: s%d has a bad place" % sid
    # S5 (and the key of each row, for S6 and S7)
    bf = buried_events(w)
    go = grave_origins(w)
    go_by_event = {}
    for f, oe in sorted(go.items()):
        go_by_event.setdefault(oe, []).append(f)
    keys = {}
    for r in ds:
        sid, kind, _reg, _x, _y, sett, civ, oy, oe = r
        e = w.events.get(oe)
        fit = False
        if kind in (SITE_BATTLEFIELD, SITE_BARROW):
            fit = e is not None and e.kind in BATTLE_KINDS and oy == e.year and sett == 0 and civ == e.role("winner")
            keys[sid] = (oe, kind, 0, oe)
        elif kind == SITE_TOMB:
            # L-S6 (I-3): the tombs of one death event pair with its figures by ascending id
            used = {k[2] for k in keys.values() if k[0] == oe and k[1] == SITE_TOMB}
            fs = [f for f in sorted(w.figures) if w.figures[f]["death_event"] == oe and died_at_home(w, f) and f not in used]
            if fs:
                f = fs[0]
                how = died_at_home(w, f)
                fr = w.figures[f]
                s = fr["death_settlement"] if how == "ruler" else w.sites[tower_of(w, f)]["settlement"]
                fit = oy == fr["died"] and sett == s and civ == fr["civ"]
                keys[sid] = (oe, kind, f, f)
        elif kind == SITE_GRAVE:
            if e is not None and e.kind == EV_BURIED and e.role("figure"):
                f = e.role("figure")
                fit = bf[f][0] == oe and oy == e.year and sett == 0 and civ == e.role("civilization")
                keys[sid] = (oe, kind, f, f)
            elif e is not None and go_by_event.get(oe):   # L-S2: a holding's event; its first unused figure
                used = {k[2] for k in keys.values() if k[0] == oe and k[1] == SITE_GRAVE}
                fs = [f for f in go_by_event[oe] if f not in used and f not in bf]
                if fs:
                    f = fs[0]
                    fit = oy == e.year and sett == 0 and civ == e.role("civilization")
                    keys[sid] = (oe, kind, f, f)
        elif kind == SITE_RUIN:
            s = w.settlements.get(sett)
            fit = s is not None and s["ruined"] is not None and oe == s["ruin_event"] and oy == s["ruined"] and civ == s["owner"]
            keys[sid] = (oe, kind, sett, sett)
        if not fit:
            return "derived_site: s%d does not fit e%d" % (sid, oe)
    # S6 (R-10: battles ascending, kinds 11 then 12; figures ascending, 13 then 14; settlements ascending)
    count = {}
    for r in ds:
        k = keys[r[0]]
        count[(r[1], k[3])] = count.get((r[1], k[3]), 0) + 1
    bb = barrow_battles(w, bmd)
    for b in battles(w):
        for kind, want_n in ((SITE_BATTLEFIELD, 1), (SITE_BARROW, 1 if b in bb else 0)):
            n = count.get((kind, b), 0)
            if n != want_n:
                return "derived_site: battle e%d has %d sites of kind %d" % (b, n, kind)
    tomb_f = {f for f in w.figures if died_at_home(w, f)}
    for f in sorted(set(w.figures) | set(go)):
        n = count.get((SITE_TOMB, f), 0)
        if n != (1 if f in tomb_f else 0):
            return "derived_site: figure f%d has %d sites of kind %d" % (f, n, SITE_TOMB)
        want_g = 0
        if f in go and f not in tomb_f:
            fr = w.figures.get(f)
            want_g = 0 if (fr is not None and fr["status"] == 4 and battle_of(w, fr["death_event"]) in bb) else 1
        n = count.get((SITE_GRAVE, f), 0)
        if n != want_g:
            return "derived_site: figure f%d has %d sites of kind %d" % (f, n, SITE_GRAVE)
    for s in sorted(w.settlements):
        n = count.get((SITE_RUIN, s), 0)
        if n != (1 if w.settlements[s]["ruined"] is not None else 0):
            return "derived_site: settlement t%d has %d sites of kind %d" % (s, n, SITE_RUIN)
    # S7
    prev = None
    for r in ds:
        k = keys[r[0]][:3]
        if prev is not None and k <= prev:
            return "derived_site: rows out of order at s%d" % r[0]
        prev = k
    # S8 (r3, 6.5): every ruler's tomb has the cell and region of its settlement's ruler tomb of smallest id
    first = {}
    for r in ds:
        if r[1] == SITE_TOMB and w.figures[keys[r[0]][3]]["role"] == 1:
            f0 = first.setdefault(r[5], r)
            if (f0[2], f0[3], f0[4]) != (r[2], r[3], r[4]):
                return "derived_site: s%d is off its burial ground" % r[0]
    # recompute 7 and 8 on the stored derived rows
    d = Derived()
    d.rows = list(ds)
    d.keys = {sid: (k[1], k[3]) for sid, k in keys.items()}
    d.rest = resting(w, d)
    want_links = links(w, d)
    want_dg = dungeons(w, d, bmd)
    # D1
    wd = {r[0]: r for r in want_dg}
    for k in range(max(len(dg), len(want_dg))):
        a = dg[k] if k < len(dg) else None
        b = want_dg[k] if k < len(want_dg) else None
        if a is None or b is None or a[0] != b[0] or a[1] != b[1]:
            return "dungeon: s%d does not fit its site" % min(x[0] for x in (a, b) if x is not None)
    kind_of = {sid: v["kind"] for sid, v in all_sites(w, d).items()}
    for r in dg:   # D1a (r3)
        if r[2] == 5:
            k = kind_of[r[0]]
            f = w.figures.get(r[3])
            if k not in (SITE_BARROW, SITE_TOMB) or not ((r[3] == 0 and k == SITE_BARROW) or
                                                        (r[3] != 0 and f is not None and f["died"] is not None)):
                return "dungeon: s%d has a bad restless dead" % r[0]
    for r in dg:   # D1b (r3, L-S10)
        if r[4] == 2:
            m = w.monsters.get(r[5])
            if kind_of[r[0]] != 1 or m is None or m["lair"] != r[0]:
                return "dungeon: s%d holds the hoard of m%d away from its lair" % (r[0], r[5])
    for r in dg:
        if r[2:4] != wd[r[0]][2:4]:
            return "dungeon: s%d has a bad inhabitant" % r[0]
    for r in dg:
        if r[4:6] != wd[r[0]][4:6]:
            return "dungeon: s%d has a bad goal" % r[0]
    for r in dg:
        if r[6] != wd[r[0]][6]:
            return "dungeon: s%d has bad levels" % r[0]
    # E1
    for k in range(max(len(es), len(want_links))):
        a = es[k] if k < len(es) else None
        b = want_links[k] if k < len(want_links) else None
        if a != b:
            x = min(v[:2] for v in (a, b) if v is not None)
            return "event_site: rows disagree at e%d s%d" % x
    return None


def stored_of(d):
    return {"derived_site": list(d.rows), "site_layout": list(d.layout), "dungeon": list(d.dungeons),
            "event_site": list(d.links)}


# ---------------------------------------------------------------------------
# 15: [derived_sites]
# ---------------------------------------------------------------------------

def derived_lines(w, d, fallbacks):
    kinds = [r[1] for r in d.rows]
    bf = [r for r in d.rows if r[1] == SITE_BATTLEFIELD]
    at_pass = sum(1 for r in bf if pass_of(w.events[r[8]]) > 0)
    beside_n = sum(1 for r in bf if beside(w, w.cell(r[3], r[4]), w.events[r[8]].year))
    tombs = [r for r in d.rows if r[1] == SITE_TOMB]
    tomb_fig = {r[0]: d.keys[r[0]][1] for r in tombs} if d.keys else {}
    rulers = sum(1 for r in tombs if w.figures[tomb_fig.get(r[0], 0)]["role"] == 1) if tomb_fig else 0
    grounds = {}   # r3, 15: settlement -> ruler tombs
    for r in tombs:
        if tomb_fig and w.figures[tomb_fig[r[0]]]["role"] == 1:
            grounds[r[5]] = grounds.get(r[5], 0) + 1
    open5 = [h for h in w.holdings if h["to"] is None and h["state"] == 5]
    arts5 = sorted({h["artifact"] for h in open5})
    rest_arts = sorted({h["artifact"] for h in open5 if d.rest.get(h["holder"], 0)})
    o = [sum(1 for r in d.dungeons if r[1] == k) for k in range(1, 6)]
    i = [sum(1 for r in d.dungeons if r[2] == k) for k in range(0, 6)]
    g = [sum(1 for r in d.dungeons if r[4] == k) for k in range(0, 5)]
    return ["[derived_sites]",
            "battles = %d" % len(battles(w)),
            "battlefields = %d" % len(bf),
            "battlefields_at_pass = %d" % at_pass,
            "battlefields_beside_road_permille = %d" % (beside_n * 1000 // len(bf) if bf else 0),
            "barrows = %d" % kinds.count(SITE_BARROW),
            "tombs = %d/%d/%d" % (len(tombs), rulers, len(tombs) - rulers),
            "burial_grounds = %d/%d" % (len(grounds), max(grounds.values()) if grounds else 0),
            "graves = %d" % kinds.count(SITE_GRAVE),
            "ruins = %d" % kinds.count(SITE_RUIN),
            "placement_fallbacks = %d" % fallbacks,
            "resting_artifacts = %d/%d" % (len(rest_arts), len(arts5)),
            "dungeons = %d" % len(d.dungeons),
            "dungeons_with_content = %d" % sum(1 for r in d.dungeons if r[2] != 0 or r[4] != 0),
            "dungeons_by_origin = %s" % "/".join(str(x) for x in o),
            "dungeon_inhabitants = %s" % "/".join(str(x) for x in i),
            "dungeon_goals = %s" % "/".join(str(x) for x in g),
            "dungeon_levels_p50 = %d" % pq([r[6] for r in d.dungeons], 50),
            "event_site_rows = %d" % len(d.links)]


# ---------------------------------------------------------------------------
# 16: glyphs and pixels
# ---------------------------------------------------------------------------

def glyph_body(gid, dx, dy):
    """16.1 (r3, L-S12): the body (class 2) of each derived glyph."""
    if gid == 28:   # crossed blades: the saltire |dx| = |dy| <= 2 with (-2, 0), (2, 0) and (0, 2)
        return (abs(dx) == abs(dy) <= 2) or (dx, dy) in ((-2, 0), (2, 0), (0, 2))
    if gid == 29:   # a mound
        return (dy in (0, 1) and abs(dx) <= 2) or (dy == -1 and abs(dx) <= 1)
    if gid == 30:   # a headstone
        return (abs(dx) <= 1 and -1 <= dy <= 2) or (dx, dy) == (0, -2)
    if gid == 31:   # a marker stone
        return dx == 0 and abs(dy) <= 1
    raise AssertionError(gid)


def glyph(gid):
    """16.1: (radius, classes row-major) with 0 nothing, 2 fill, 3 ink (class 1, the halo, never occurs): the body,
    then the outline rule (every class-0 cell with a 4-neighbour of class 2 becomes 3)."""
    r = 2 if gid == 31 else 3
    n = 2 * r + 1
    cells = [2 if glyph_body(gid, i - r, j - r) else 0 for j in range(n) for i in range(n)]
    out = list(cells)
    for j in range(n):
        for i in range(n):
            if cells[j * n + i]:
                continue
            for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if 0 <= i + a < n and 0 <= j + b < n and cells[(j + b) * n + i + a] == 2:
                    out[j * n + i] = 3
    return r, out


def glyph_rows(gid):
    r, cells = glyph(gid)
    n = 2 * r + 1
    ch = ".hFK"
    return tuple("".join(ch[cells[j * n + i]] for i in range(n)) for j in range(n))


def glyph_counts(gid):
    _r, cells = glyph(gid)
    return cells.count(1), cells.count(2), cells.count(3)


FILL = {28: MARKER_BATTLE, 29: MARKER_BARROW, 30: MARKER_TOMB, 31: MARKER_TOMB}


class DrawError(Exception):
    pass


def draw_site_markers(rgb, width, height, k, rows, year, battlefields=True, tombs=True):
    """16.2 on rows (id, kind, x, y, origin_year): kinds 11 to 14 with origin_year <= year, ascending id; (r3, L-S9)
    a kind-13 row is skipped when a kind-13 row of smaller id with origin_year <= year has the same cell."""
    if not 1 <= k <= 16:
        raise DrawError("scale")
    if len(rgb) != 3 * width * k * height * k:
        raise DrawError("buffer size")
    W = width * k
    tomb_cells = set()
    for sid, kind, x, y, oy in sorted(rows):
        if kind not in GLYPH_IDS or oy > year:
            continue
        if kind == SITE_TOMB:
            if (x, y) in tomb_cells:
                continue
            tomb_cells.add((x, y))
        if kind == SITE_BATTLEFIELD and not battlefields:
            continue
        if kind in (12, 13, 14) and not tombs:
            continue
        gid = GLYPH_IDS[kind]
        r, cells = glyph(gid)
        n = 2 * r + 1
        for j in range(n):
            for i in range(n):
                c = cells[j * n + i]
                if c == 0:
                    continue
                cx, cy = x + i - r, y + j - r
                if not (0 <= cx < width and 0 <= cy < height):
                    continue
                col = MARKER_HALO if c == 1 else MARKER_INK if c == 3 else FILL[gid]
                for py in range(cy * k, cy * k + k):
                    base = (py * W + cx * k) * 3
                    for px in range(k):
                        rgb[base + 3 * px:base + 3 * px + 3] = bytes(col)


CANVAS_ROWS = ((1, 11, 3, 3, 100), (2, 12, 6, 4, 100), (3, 13, 11, 3, 250), (4, 14, 15, 4, 300), (5, 11, 19, 3, 900),
               (6, 15, 23, 3, 50), (7, 13, 0, 7, 10), (8, 14, 23, 7, 20), (9, 12, 12, 4, 260),
               (10, 13, 11, 3, 120))   # 24 x 8 cells; (r3) s10 a later tomb on s3's cell, under s4 and s9
CANVAS_YEARS = (0, 100, 200, 260, 1000)   # (r3) 200: s10 alone visible on the burial ground
CANVAS_W, CANVAS_H = 24, 8


def canvas_hash(year, k=1, battlefields=True, tombs=True):
    rgb = bytearray(3 * CANVAS_W * k * CANVAS_H * k)
    draw_site_markers(rgb, CANVAS_W, CANVAS_H, k, CANVAS_ROWS, year, battlefields, tombs)
    return hashlib.sha256(bytes(rgb)).hexdigest()


def upscale(img, w, h, k):
    out = bytearray(3 * w * k * h * k)
    for y in range(h * k):
        for x in range(w * k):
            s = ((y // k) * w + x // k) * 3
            o = (y * w * k + x) * 3
            out[o:o + 3] = img[s:s + 3]
    return bytes(out)


# ---------------------------------------------------------------------------
# Table hashes (the `hash --detail` convention: sha256 of the u64 column count, then each value typed)
# ---------------------------------------------------------------------------

def table_hash(ncols, rows):
    h = hashlib.sha256(struct.pack("<Q", ncols))
    for r in rows:
        assert len(r) == ncols
        for v in r:
            h.update(b"\x01" + struct.pack("<q", v))
    return h.hexdigest()


def table_hashes(d):
    return [("derived_site", table_hash(9, d.rows)), ("site_layout", table_hash(2, d.layout)),
            ("dungeon", table_hash(7, d.dungeons)), ("event_site", table_hash(3, d.links))]


# ---------------------------------------------------------------------------
# The hand-made grids (worldgen/tests/data/sites/grids.txt, 23.4)
# ---------------------------------------------------------------------------

def _kv(tokens):
    out = {}
    for tok in tokens:
        if "=" not in tok:
            raise ValueError("token without '=': %s" % tok)
        k, v = tok.split("=", 1)
        out[k] = v
    return out


def _xy_list(v, N):
    if v in ("", "-"):
        return []
    out = []
    for p in v.split(";"):
        x, y = p.split(",")
        out.append(int(y) * N + int(x))
    return out


def _opt(v):
    return None if v in (None, "-") else int(v)


def parse_grids(path=GRIDS):
    """[(name, World, tuning, probes)] in file order. The format is described at the head of grids.txt."""
    grids = []
    cur = None
    block, rows = None, []
    with open(path, encoding="ascii") as f:
        lines = [ln.rstrip("\n") for ln in f]

    def close_block():
        nonlocal block, rows
        if block is None:
            return
        w = cur[1]
        N = w.N
        if len(rows) != N or any(len(r) != N for r in rows):
            raise ValueError("grid %s: block %s is not %d x %d" % (cur[0], block, N, N))
        flat = "".join(rows)
        if block == "regions":
            w.region = [int(ch, 36) for ch in flat]
        elif block == "water":
            w.water = [{".": 0, "r": 1, "o": 2, "~": 3}[ch] for ch in flat]
        elif block == "walk":
            w.walk = [1 if ch == "#" else 0 for ch in flat]
        elif block == "elev":
            w.elev = [10 * int(ch) for ch in flat]
        block, rows = None, []

    def finish_grid():
        if cur is None:
            return
        w = cur[1]
        N = w.N
        if w.walk is None:
            w.walk = [1] * (N * N)
        if w.elev is None:
            w.elev = [0] * (N * N)
        for c, r in enumerate(w.region):
            if r == 0:
                continue
            x, y = c % N, c // N
            b = w.bounds.get(r)
            w.bounds[r] = (x, y, x, y) if b is None else (min(b[0], x), min(b[1], y), max(b[2], x), max(b[3], y))
        for r in w.bounds:
            w.rseed.setdefault(r, w.xy(min(c for c in range(N * N) if w.region[c] == r)))
        grids.append(cur)

    for ln in lines:
        if block is not None:
            rows.append(ln.strip())
            if len(rows) == cur[1].N:
                close_block()
            continue
        s = ln.split("#", 1)[0].strip()
        if not s:
            continue
        tok = s.split()
        head, rest = tok[0], tok[1:]
        if head == "grid":
            finish_grid()
            w = World()
            w.stages = ["history", "routes", "sites"]
            cur = (rest[0], w, shipped_tuning(), [])
            continue
        w, t, probes = cur[1], cur[2], cur[3]
        kv = _kv(rest) if head not in ("regions", "water", "walk", "elev", "size", "seed", "end") else {}
        if head == "size":
            w.N = int(rest[0])
        elif head == "seed":
            w.seed = int(rest[0])
        elif head == "end":
            w.E = int(rest[0])
        elif head in ("regions", "water", "walk", "elev"):
            block, rows = head, []
        elif head == "tuning":
            for k2, v in kv.items():
                if k2 not in t:
                    raise ValueError("unknown tuning field %s" % k2)
                t[k2] = int(v)
        elif head == "region":
            x, y = kv["seed"].split(",")
            w.rseed[int(kv["id"])] = (int(x), int(y))
        elif head == "settlement":
            x, y = int(kv["x"]), int(kv["y"])
            w.settlements[int(kv["id"])] = dict(x=x, y=y, region=w.region[y * w.N + x], founded=int(kv.get("founded", 0)),
                                                ruined=_opt(kv.get("ruined")), ruin_event=int(kv.get("ruin_event", 0)),
                                                owner=int(kv.get("owner", 0)), kind=int(kv.get("kind", 3)))
        elif head == "site":
            x, y = int(kv["x"]), int(kv["y"])
            w.sites[int(kv["id"])] = dict(kind=int(kv["kind"]), region=w.region[y * w.N + x], x=x, y=y,
                                          settlement=int(kv.get("settlement", 0)), civ=int(kv.get("civ", 0)),
                                          monster=int(kv.get("monster", 0)), origin_year=int(kv.get("origin_year", 0)),
                                          origin_event=int(kv.get("origin_event", 0)))
        elif head == "pass":
            x, y = kv["col"].split(",")
            w.passes[int(kv["id"])] = (int(x), int(y), _xy_list(kv.get("path", ""), w.N))
        elif head == "road":
            w.roads.append((int(kv["id"]), int(kv.get("kind", 1)), int(kv.get("built", 0)), _opt(kv.get("ended")),
                            int(kv.get("event", 0)), int(kv.get("trace", 1)), _xy_list(kv.get("cells", ""), w.N)))
        elif head == "event":
            e = Event(int(kv["id"]), int(kv["year"]), int(kv["kind"]), int(kv.get("region", 0)))
            for k2, v in kv.items():
                if k2.startswith("r."):
                    e.roles[k2[2:]] = [int(x) for x in v.split(",")]
                elif k2.startswith("v."):
                    e.values[k2[2:]] = int(v)
                elif k2 == "causes":
                    e.causes = sorted(int(x) for x in v.split(","))
            w.events[e.id] = e
        elif head == "figure":
            w.figures[int(kv["id"])] = dict(role=int(kv["role"]), status=int(kv["status"]), civ=int(kv.get("civ", 0)),
                                            died=_opt(kv.get("died")), death_event=int(kv.get("death_event", 0)),
                                            death_region=int(kv.get("death_region", 0)),
                                            death_settlement=int(kv.get("death_settlement", 0)))
        elif head == "monster":
            w.monsters[int(kv["id"])] = dict(kind=int(kv.get("kind", 1)), lair=int(kv.get("lair", 0)),
                                             status=int(kv["status"]), hoard=int(kv.get("hoard", 0)))
        elif head == "monsterkind":
            w.wake[int(kv["id"])] = int(kv["wake"])
        elif head == "holding":
            w.holdings.append(dict(artifact=int(kv["artifact"]), seq=int(kv.get("seq", 1)), to=_opt(kv.get("to")),
                                   state=int(kv["state"]), type=int(kv.get("type", 0)), holder=int(kv.get("holder", 0)),
                                   region=int(kv.get("region", 0)), settlement=int(kv.get("settlement", 0)),
                                   site=int(kv.get("site", 0)), x=int(kv.get("x", 0)), y=int(kv.get("y", 0)),
                                   event=int(kv.get("event", 0))))
        elif head == "book":
            w.books[int(kv["id"])] = int(kv["author"])
        elif head == "faction":
            w.factions[int(kv["id"])] = int(kv["status"])
        elif head == "artifact":   # r3
            w.artifact_god[int(kv["id"])] = int(kv.get("god", 0))
        elif head == "god":        # r3
            w.god_camp[int(kv["id"])] = int(kv["camp"])
        elif head == "ruled":      # r3: a `relation` row of kind `ruled` (a = figure, b = civilization)
            w.ruled.append((int(kv["figure"]), int(kv["civ"]), int(kv.get("since", 0)), _opt(kv.get("until")),
                            int(kv.get("since_event", 0)), int(kv.get("until_event", 0))))
        elif head == "probe":
            probes.append(kv)
        else:
            raise ValueError("unknown line: %s" % ln)
    close_block()
    finish_grid()
    for _n, w, _t, _p in grids:
        w.holdings.sort(key=lambda h: (h["artifact"], h["seq"]))
        w.ruled.sort(key=lambda r: (r[1], r[4], r[0]))
    return grids


def probe_lines(name, w, t, p):
    """A probe: 6.2's candidates and pick for given arguments on the grid's initial masks."""
    t = dict(t, **{k: int(v) for k, v in p.items() if k in FIELD_NAMES})   # a probe may replace tuning fields
    masks = Masks(w, t)
    ax, ay = (int(v) for v in p["a"].split(","))
    A = w.cell(ax, ay)
    kind, key, R = int(p["kind"]), int(p["key"]), int(p["region"])
    rmin, rmax = int(p["rmin"]), int(p["rmax"])
    walk = p.get("walk", "1") == "1"
    extra = p.get("extra", "none")
    extra = None if extra == "none" else extra
    fmode, year = p.get("f", "flat"), int(p.get("year", 0))
    tag = "grid %s probe %s" % (name, p["name"])
    out = []
    for c, D, wt in candidates(w, t, masks, R, A, rmin, rmax, walk, extra, fmode, year):
        out.append("%s cand %d %d %d %d" % (tag, c % w.N, c // w.N, D, wt))
    try:
        c, level = place(w, t, masks, place_key(w.seed), kind, key, R, A, rmin, rmax, walk, extra, fmode, year)
        out.append("%s pick %d %d level %d" % (tag, c % w.N, c // w.N, level))
    except Fatal as e:
        out.append("%s fatal %s" % (tag, e))
    return out


def grid_result_lines(name, w, t):
    tag = "grid %s" % name
    try:
        d = derive(w, t)
    except Fatal as e:
        return ["%s fatal %s" % (tag, e)], None
    out = []
    for r in d.rows:
        word, A = d.anchor[r[0]]
        lv = d.level[r[0]]
        out.append("%s site %s anchor %s %d %d level %s" % (tag, " ".join(str(v) for v in r), word, A % w.N, A // w.N,
                                                            "-" if lv is None else str(lv)))
    out.append("%s fallbacks %d" % (tag, d.fallbacks))
    for fid in sorted(d.rest):
        out.append("%s rest %d %d" % (tag, fid, d.rest[fid]))
    for r in d.dungeons:
        out.append("%s dungeon %s" % (tag, " ".join(str(v) for v in r)))
    out += ["%s %s" % (tag, ln) for ln in content_lines(w, d)]
    for r in d.links:
        out.append("%s link %d %d %d" % (tag, *r))
    for r in d.layout:
        out.append("%s layout %d %d" % (tag, *r))
    p = site_tables_problem(w, stored_of(d), t)
    if p is not None:
        raise SystemExit("grid %s: the reference's own rows fail its reader: %s" % (name, p))
    out += ["%s report %s" % (tag, ln) for ln in derived_lines(w, d, d.fallbacks)]
    return out, d


def content_lines(w, d):
    """(r3) the tombs and barrows with nothing inside (no dungeon row, L-S7), the burial ground of each later ruler's
    tomb (6.5) and the rule of each restless dead (8.2a): `empty <site>`, `ground <site> <first tomb>`,
    `restless <site> <rule> <figure>`."""
    out = []
    rows = {r[0]: r for r in d.dungeons}
    sites = all_sites(w, d)
    F = resting_in(d)
    first = {}
    for r in d.rows:
        if r[1] == SITE_TOMB and w.figures[d.keys[r[0]][1]]["role"] == 1:
            f0 = first.setdefault(r[5], r[0])
            if f0 != r[0]:
                out.append("ground %d %d" % (r[0], f0))
        if r[1] in (SITE_TOMB, SITE_BARROW) and r[0] not in rows:
            out.append("empty %d" % r[0])
        if r[0] in rows and rows[r[0]][2] == 5:
            rule, f = restless(w, d, sites, r[0], F)
            out.append("restless %d %s %d" % (r[0], rule, f))
    return out


def corruptions(w, d):
    """14 on corrupt copies of a grid's rows: (name, rows) pairs, each one change."""
    base = stored_of(d)
    out = []

    def edit(name, table, fn):
        s = {k: list(v) for k, v in base.items()}
        s[table] = fn(s[table])
        out.append((name, s))
    ds = base["derived_site"]
    if ds:
        edit("S1-gap", "derived_site", lambda r: [(x[0] + 1,) + x[1:] for x in r])
        edit("S1-kind", "derived_site", lambda r: [(r[0][0], 16) + r[0][2:]] + r[1:])
        edit("S1-shared-id", "derived_site", lambda r: [(r[0][0] - 1,) + r[0][1:]] + r[1:])
    if w.sites:
        hid = min(w.sites)
        edit("S2-missing-history-id", "site_layout", lambda r: [x for x in r if x[0] != hid])
    edit("S2-extra", "site_layout", lambda r: r + [(10 ** 6, 0)])
    edit("S3", "site_layout", lambda r: [(r[-1][0], r[-1][1] ^ 1)] if len(r) == 1 else r[:-1] + [(r[-1][0], r[-1][1] ^ 1)])
    for k, x in enumerate(ds):
        if x[1] != SITE_RUIN:
            edit("S4-water-or-region", "derived_site", lambda r, k=k: r[:k] + [(r[k][0], r[k][1], r[k][2] + 1) + r[k][3:]] + r[k + 1:])
            edit("S5-year", "derived_site", lambda r, k=k: r[:k] + [r[k][:7] + (r[k][7] + 1, r[k][8])] + r[k + 1:])
            edit("S5-civ", "derived_site", lambda r, k=k: r[:k] + [r[k][:6] + (r[k][6] + 1,) + r[k][7:]] + r[k + 1:])
            break
    if len(ds) >= 2:
        last = ds[-1][0]
        s6 = {k: list(v) for k, v in base.items()}
        s6["derived_site"] = s6["derived_site"][:-1]
        s6["site_layout"] = [x for x in s6["site_layout"] if x[0] != last]
        out.append(("S6-drop-last", s6))
        if ds[0][1:] != ds[1][1:]:   # (r3) two tombs of one death event on one burial ground are alike: no swap
            edit("S7-swap", "derived_site", lambda r: [r[0][:1] + r[1][1:], r[1][:1] + r[0][1:]] + r[2:])
    if base["dungeon"]:
        edit("D1-gone", "dungeon", lambda r: r[1:])
        edit("D1-neither", "dungeon", lambda r: r + [(10 ** 6, 1, 0, 0, 0, 0, 1)])
        edit("D1-origin", "dungeon", lambda r: [(r[0][0], r[0][1] % 5 + 1) + r[0][2:]] + r[1:])
        edit("D2", "dungeon", lambda r: [r[0][:2] + (r[0][2] + 1,) + r[0][3:]] + r[1:])
        edit("D3", "dungeon", lambda r: [r[0][:4] + (r[0][4] + 1,) + r[0][5:]] + r[1:])
        edit("D4", "dungeon", lambda r: [r[0][:6] + (r[0][6] + 1,)] + r[1:])
    if base["event_site"]:
        edit("E1-gone", "event_site", lambda r: r[1:])
        edit("E1-link", "event_site", lambda r: [(r[0][0], r[0][1], r[0][2] % 3 + 1)] + r[1:])
        edit("E1-neither", "event_site", lambda r: r + [(r[-1][0], 10 ** 6, 1)])
    out += r3_corruptions(w, d, base)
    return out


def r3_corruptions(w, d, base):
    """(r3) 14's S8, D1 (L-S7), D1a and D1b, each by one change where the grid has the row it needs."""
    out = []

    def edit(name, table, fn):
        s = {k: list(v) for k, v in base.items()}
        s[table] = fn(s[table])
        out.append((name, s))
    ds, dg = base["derived_site"], base["dungeon"]
    kind_of = {sid: v["kind"] for sid, v in all_sites(w, d).items()}
    # S8: a later tomb of a burial ground moved to another dry cell of its region, not taken by a site or settlement
    firsts = {}
    for k, r in enumerate(ds):
        if r[1] == SITE_TOMB and w.figures[d.keys[r[0]][1]]["role"] == 1:
            if r[5] in firsts:
                busy = {(x[3], x[4]) for x in ds} | {(v["x"], v["y"]) for v in w.sites.values()} | \
                       {(v["x"], v["y"]) for v in w.settlements.values()}
                c = next(c for c in range(w.N * w.N) if w.region[c] == r[2] and w.water[c] == 0 and w.xy(c) not in busy)
                x, y = w.xy(c)
                edit("S8-off-ground", "derived_site", lambda rr, k=k, x=x, y=y: rr[:k] + [rr[k][:3] + (x, y) + rr[k][5:]] + rr[k + 1:])
                break
            firsts[r[5]] = r
    # D1 (L-S7): a row added for a tomb or barrow with nothing inside
    rows = {r[0] for r in dg}
    for r in ds:
        if r[1] in (SITE_TOMB, SITE_BARROW) and r[0] not in rows:
            edit("D1-empty-tomb", "dungeon", lambda rr, sid=r[0]: sorted(rr + [(sid, ORIGIN_TOMB, 0, 0, 0, 0, 1)]))
            break
    # D1a: type 5 on a lair; inhabitant 0 on a tomb; an unknown figure
    for k, r in enumerate(dg):
        if kind_of[r[0]] == 1:
            edit("D1a-lair", "dungeon", lambda rr, k=k: rr[:k] + [rr[k][:2] + (5, 0) + rr[k][4:]] + rr[k + 1:])
            break
    for k, r in enumerate(dg):
        if kind_of[r[0]] == SITE_TOMB:
            edit("D1a-tomb-zero", "dungeon", lambda rr, k=k: rr[:k] + [rr[k][:2] + (5, 0) + rr[k][4:]] + rr[k + 1:])
            edit("D1a-unknown", "dungeon", lambda rr, k=k: rr[:k] + [rr[k][:2] + (5, 10 ** 6) + rr[k][4:]] + rr[k + 1:])
            break
    # D1b: the hoard of a lair's monster given to a mine row
    hoard = next((r for r in dg if r[4] == 2), None)
    if hoard is not None:
        for k, r in enumerate(dg):
            if r[1] == ORIGIN_MINE:
                edit("D1b-mine", "dungeon", lambda rr, k=k, m=hoard[5]: rr[:k] + [rr[k][:4] + (2, m) + rr[k][6:]] + rr[k + 1:])
                break
    return out


READER_GRIDS = ("rest", "dungeons", "burial", "restless", "hoard")   # r3: the last three


def reader_lines(grids=None):
    grids = grids if grids is not None else parse_grids()
    out = []
    for name, w, t, _p in grids:
        if name not in READER_GRIDS:
            continue
        d = derive(w, t)
        for cname, s in corruptions(w, d):
            out.append("reader %s %s %s" % (name, cname, site_tables_problem(w, s, t)))
        w2 = World()
        w2.__dict__.update(w.__dict__)
        w2.stages = ["history", "routes"]
        for table in ("derived_site", "site_layout", "dungeon", "event_site"):
            s = {k: [] for k in ("derived_site", "site_layout", "dungeon", "event_site")}
            s[table] = stored_of(d)[table]
            out.append("reader %s no-sites-%s %s" % (name, table, site_tables_problem(w2, s, t)))
    return out


def grid_lines(grids=None):
    grids = grids if grids is not None else parse_grids()
    out = []
    for name, w, t, probes in grids:
        for p in probes:
            out += probe_lines(name, w, t, p)
        lines, _d = grid_result_lines(name, w, t)
        out += lines
    return out


# ---------------------------------------------------------------------------
# Vectors
# ---------------------------------------------------------------------------

LAYOUT_SEEDS = (0, 1, 42, 1024, (1 << 64) - 1)
LAYOUT_IDS = (1, 2, 63, 64, 65, 1000, (1 << 31) - 1)


def vector_lines():
    out = []
    for s in LAYOUT_SEEDS:
        for i in LAYOUT_IDS:
            out.append("layout_seed %d %d %d" % (s, i, layout_seed(s, i)))
    for u in (0, (1 << 63) - 1, 1 << 63, (1 << 64) - 1):
        out.append("as_i64 %d %d" % (u, as_i64(u)))
    for s in (0, 42):
        kp = place_key(s)
        for kind, key, level in ((11, 7, 0), (11, 7, 1), (12, 7, 0), (13, 1, 0), (14, 1, 1)):
            out.append("place_draw %d %d %d %d %d" % (s, kind, key, level, draw(kp, kind, key, 0, level)))
    # 6.4 worked example
    W = 5 * 24 + 1
    D = octile5(12, 5)
    out.append("example W %d D %d w %d road %d inside %d" % (W, D, (W - D) * 1000, (W - D) * 3000, octile5(2, 1)))
    out.append("example level1 W %d" % (5 * 24 * 2 + 1))
    for dx, dy in ((0, 0), (1, 0), (1, 1), (3, 1), (-4, 7), (12, 5)):
        out.append("octile5 %d %d %d" % (dx, dy, octile5(dx, dy)))
    out.append("weights_bound %d" % ((5 * 128 * 4 + 1) * 20000 * 1025 * 1025))
    return out


def data_lines():
    out = []
    t = shipped_tuning()
    for name, lo, hi, _v in FIELDS:
        for v in (lo - 1, hi + 1):
            out.append("data %s %d %s" % (name, v, tuning_messages(dict(t, **{name: v}))[0]))
    out.append("data rings-field %s" % tuning_messages(dict(t, field_min_cells=25, field_max_cells=24))[0])
    out.append("data rings-tomb %s" % tuning_messages(dict(t, tomb_min_cells=17))[0])
    both = tuning_messages(dict(t, field_min_cells=25, tomb_min_cells=17))
    out.append("data rings-both %s | %s" % (both[0], both[1]))
    for name in ("field_min_cells", "barrow_min_dead"):
        tt = dict(t)
        del tt[name]
        out.append("data missing-%s %s" % (name, tuning_messages(tt)[0]))
    return out


def glyph_lines():
    out = []
    for gid in (28, 29, 30, 31):
        rows = glyph_rows(gid)
        for k, r in enumerate(rows):
            out.append("glyph %d %s row %d %s" % (gid, GLYPH_NAMES[gid], k, r))
        out.append("glyph %d counts %d %d %d" % (gid, *glyph_counts(gid)))
    for year in CANVAS_YEARS:
        out.append("canvas %d scale 1 %s" % (year, canvas_hash(year)))
    out.append("canvas 1000 scale 3 %s" % canvas_hash(1000, 3))
    out.append("canvas 1000 no-battlefields %s" % canvas_hash(1000, 1, False, True))
    out.append("canvas 1000 no-tombs %s" % canvas_hash(1000, 1, True, False))
    out.append("canvas 1000 none %s" % canvas_hash(1000, 1, False, False))
    return out


def world_lines(name, path, tname):
    t = tuning_for(tname)
    w = load_world(path)
    w.stages = list(w.stages) + (["sites"] if "sites" not in w.stages else [])
    w.meta = dict(w.meta)
    w.meta[META_BARROW] = str(t["barrow_min_dead"])
    d = derive(w, t)
    p = site_tables_problem(w, stored_of(d), t)
    if p:
        fatal("%s: the reference's own rows fail its reader: %s" % (name, p))
    out = ["case %s rows %d %d %d %d" % (name, len(d.rows), len(d.layout), len(d.dungeons), len(d.links))]
    out += ["case %s table %s %s" % (name, n, h) for n, h in table_hashes(d)]
    out += ["case %s %s" % (name, ln) for ln in derived_lines(w, d, d.fallbacks)[1:]]
    out.append("case %s meta %s %d" % (name, META_BARROW, t["barrow_min_dead"]))
    out.append("case %s meta %s %d" % (name, META_FALLBACKS, d.fallbacks))
    return out


def golden_text(inputs=INPUTS):
    L = ["# P6-04 sites and dungeon records: golden vectors (docs/specs/p6-04-sites-dungeon-records.md r3, 24).",
         "# Written by worldgen/tests/reference/p6_04_sites_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.45.0 input worlds (the stage changes no history byte, so a 0.45.0 world is its",
         "# exact input), generated by `p6_04_sites_reference.py inputs`; tuning: the spec's shipped values of 10 and the",
         "# sites-small values of 23.4 (worldgen/tests/data/sites/derive/sites.toml).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant stream %d %s" % (STREAM_PLACE_NUMBER, STREAM_PLACE),
         "constant stream %d %s" % (STREAM_LAYOUT_NUMBER, STREAM_LAYOUT), "constant streams %d" % STREAM_COUNT,
         "constant levels_max %d" % LEVELS_MAX]
    L += ["code site_kind %d %s" % kv for kv in sorted(SITE_WORDS.items())]
    L += ["code origin %d %s" % kv for kv in sorted(ORIGIN_WORDS.items())]
    L += ["code inhabitant %d %s" % kv for kv in sorted(INHABITANT_WORDS.items())]
    L += ["code goal %d %s" % kv for kv in sorted(GOAL_WORDS.items())]
    L += ["code link 1 origin", "code link 2 resting", "code link 3 laid"]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    L += ["derived_key %s" % k for k in DERIVED_KEYS]
    L += data_lines() + vector_lines() + glyph_lines()
    grids = parse_grids()
    L += grid_lines(grids)
    L += reader_lines(grids)
    for name, tname, _root, _seed, _size in GOLDEN_CASES:
        path = os.path.join(inputs, "%s.db" % name)
        if not os.path.exists(path):
            fatal("missing input world %s (run `inputs`)" % path)
        L += world_lines(name, path, tname)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# Input worlds (0.45.0) and the identity golden
# ---------------------------------------------------------------------------

def root_of(name):
    if name == "shipped":
        return os.path.join(REPO, "game", "data")
    return os.path.join(OUT, "roots", name)


def cmd_inputs(argv):
    cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_045
    out = argv[argv.index("--out") + 1] if "--out" in argv else INPUTS
    os.makedirs(out, exist_ok=True)
    r3.OUT = OUT   # the P6-02 fixture roots (roads-small, roads-sea) under this stage's scratch directory
    for name in ("roads-small", "roads-sea"):
        r3.make_root(name)
    cases = [(n, root, s, z) for n, _t, root, s, z in GOLDEN_CASES] + list(EXTRA_INPUTS) + \
        [(n, root, s, z) for n, root, s, z in IDENTITY_CASES]
    for name, root, seed, size in cases:
        p = os.path.join(out, name + ".db")
        if os.path.exists(p):
            continue
        subprocess.run([cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data", root_of(root),
                        "--out", p], check=True, stdout=subprocess.DEVNULL)
    return 0


def detail_lines(path, cli=CLI_045):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    return [ln for ln in r.stdout.splitlines()
            if not (ln.startswith("file ") or ln.startswith("table meta ") or ln.startswith("schema "))]


def identity_text(inputs=INPUTS, cli=CLI_045):
    L = ["# P6-04 identity golden (docs/specs/p6-04-sites-dungeon-records.md 24, invariant 8, ruling L-S1).",
         "# Recorded by the test writer from generator 0.45.0 (schema 22) before the P6-04 change, with worldgen-cli",
         "# 0.45.0 linux-gcc-release, from the input worlds of `p6_04_sites_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# then `hash --db <world> --detail` without the lines that move by design at 0.46.0: `file`, `schema` (the four",
         "# new tables) and `table meta`. A 0.46.0 world gives these lines once its four new tables' lines",
         "# (`derived_site`, `site_layout`, `dungeon`, `event_site`) are left out. `site` and `road` are included.",
         "# Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history --level",
         "# <level>`>. Never re-recorded from a later generator."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        path = os.path.join(inputs, name + ".db")
        for ln in detail_lines(path, cli):
            L.append("%s %s" % (name, ln))
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(r.stdout).hexdigest()))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# Invariants of 20 on computed or stored rows
# ---------------------------------------------------------------------------

def invariants(w, t, d, bmd=None):
    """20 items 1 to 7 and (r3) 10 to 13 on d (rows, levels where known). Returns (hard failures, notes)."""
    bad, notes = [], []
    N = w.N
    kinds = {}
    for r in d.rows:
        kinds.setdefault(r[1], []).append(r)
    bf = {r[8] for r in kinds.get(11, [])}
    if bf != set(battles(w)) or len(kinds.get(11, [])) != len(bf):
        bad.append("1: battlefields do not cover the battles one each")
    if {r[5] for r in kinds.get(15, [])} != {s for s, v in w.settlements.items() if v["ruined"] is not None}:
        bad.append("1: ruins do not cover the ruined settlements")
    home = {f for f in w.figures if died_at_home(w, f)}
    if len(kinds.get(13, [])) != len(home):
        bad.append("1: %d tombs for %d figures that died at home" % (len(kinds.get(13, [])), len(home)))
    for f in buried_events(w):
        if not d.rest.get(f, 0):
            bad.append("1: figure f%d is named by a 116 and has no resting place" % f)
    for h in w.holdings:   # L-S2: a hard check
        if h["to"] is None and h["state"] == 5 and not d.rest.get(h["holder"], 0):
            bad.append("1 (R-6): artifact a%d buried with f%d (holding event e%d, kind %d) has no resting place" % (
                h["artifact"], h["holder"], h["event"], w.events[h["event"]].kind if h["event"] in w.events else 0))
    cells = {}
    site_cells = {w.cell(s["x"], s["y"]) for s in w.sites.values()} | {w.cell(s["x"], s["y"]) for s in w.settlements.values()}
    for r in d.rows:
        c = w.cell(r[3], r[4])
        if r[1] != 15 and (w.water[c] != 0 or w.region[c] != r[2]):
            bad.append("2: s%d off dry ground of its region" % r[0])
        if r[8] not in w.events:
            bad.append("2: s%d origin e%d does not exist" % (r[0], r[8]))
        lv = d.level.get(r[0])
        later = r[1] == SITE_TOMB and d.anchor.get(r[0], ("",))[0] == "ground"
        if r[1] != 15 and not later and lv is not None and lv < 3:
            if c in cells or c in site_cells:
                bad.append("3: s%d shares cell %d,%d" % (r[0], r[3], r[4]))
        if r[1] != 15 and not later:
            cells[c] = r[0]
    for sid, s in w.sites.items():
        if s["origin_event"] and s["origin_event"] not in w.events:
            notes.append("2: history site s%d origin e%d does not exist" % (sid, s["origin_event"]))
        if w.region[w.cell(s["x"], s["y"])] != s["region"]:
            notes.append("2: history site s%d cell outside its region" % sid)
    # 4: rings at level 0 / 1 (the level and anchor come from the replay)
    for r in d.rows:
        lv = d.level.get(r[0])
        if lv is None or r[0] not in d.anchor:
            continue
        word, A = d.anchor[r[0]]
        D = octile5(r[3] - A % N, r[4] - A // N)
        kind = r[1]
        if lv == 0:
            if kind == 11:
                lo, hi = (0, t["pass_field_cells"]) if word.startswith("pass:") else (0, t["field_max_cells"]) if \
                    word.startswith("way:") else (t["field_min_cells"], t["field_max_cells"])
            elif kind == 12:
                lo, hi = 1, t["barrow_max_cells"]
            elif kind == 13:
                lo, hi = (t["tomb_min_cells"], t["tomb_max_cells"]) if word == "capital" else (1, t["caster_tomb_max_cells"])
            else:
                lo, hi = 1, t["grave_max_cells"]
            if not 5 * lo <= D <= 5 * hi:
                bad.append("4: s%d at D %d outside its ring %d..%d" % (r[0], D, lo, hi))
            if word.startswith("landing:") and not is_beach(w, w.cell(r[3], r[4])):
                bad.append("4: landing s%d off the beach" % r[0])
    # 3 and 5 (r3, 6.5): the ruler tombs of one settlement share their first tomb's cell
    grounds = {}
    for r in d.rows:
        if r[1] == SITE_TOMB and w.figures[d.keys[r[0]][1]]["role"] == 1:
            grounds.setdefault(r[5], []).append(r)
    for sett, rs in grounds.items():
        if any((x[2], x[3], x[4]) != (rs[0][2], rs[0][3], rs[0][4]) for x in rs):
            bad.append("3/5: the ruler tombs of t%d are not on one cell" % sett)
    # 10 to 13 (r3)
    bmd = t["barrow_min_dead"] if bmd is None else bmd
    sites = all_sites(w, d)
    rows = {r[0]: r for r in d.dungeons}
    for r in contents(w, d, bmd):
        if sites[r[0]]["kind"] in (SITE_TOMB, SITE_BARROW):
            has = r[2] != 0 or r[4] != 0
            if has != (r[0] in rows):
                bad.append("10: s%d (kind %d) content %d/%d and %s row" % (r[0], sites[r[0]]["kind"], r[2], r[4],
                                                                             "a" if r[0] in rows else "no"))
    hoards = {}
    for r in d.dungeons:
        if r[4] == 2:
            hoards.setdefault(r[5], []).append(r[0])
            if sites[r[0]]["kind"] != 1 or w.monsters[r[5]]["lair"] != r[0]:
                bad.append("11: s%d holds the hoard of m%d away from its lair_site" % (r[0], r[5]))
    for m, ss in hoards.items():
        if len(ss) > 1:
            bad.append("11: the hoard of m%d is the goal of %s" % (m, ss))
    for r in d.dungeons:
        if r[2] != 5:
            continue
        k = sites[r[0]]["kind"]
        if k not in (SITE_TOMB, SITE_BARROW):
            bad.append("12: restless dead on s%d of kind %d" % (r[0], k))
            continue
        f = r[3]
        rests = f != 0 and d.rest.get(f, 0) == r[0]
        fell = k == SITE_BARROW and butchers_battle(w, d.keys[r[0]][1]) and \
            (f in fallen_in(w, d.keys[r[0]][1]) if f else not fallen_in(w, d.keys[r[0]][1]))
        if not (rests or fell):
            bad.append("12: the restless dead f%d of s%d neither rests there nor fell in its battle" % (f, r[0]))
        if f == 0 and k != SITE_BARROW:
            bad.append("12: inhabitant 0 on s%d" % r[0])
    tomb_rows = [(r[0], r[1], r[3], r[4], r[7]) for r in d.rows if r[1] == SITE_TOMB]
    for sett, rs in grounds.items():   # 13: one tomb glyph for a settlement's rulers (the drawing's skip rule)
        if len({(x[3], x[4]) for x in rs}) != 1:
            bad.append("13: the ruler tombs of t%d lie on %d cells" % (sett, len({(x[3], x[4]) for x in rs})))
    drawn = {}
    for sid, _k, x, y, _oy in sorted(tomb_rows):
        drawn.setdefault((x, y), sid)
    for sett, rs in grounds.items():
        if sum(1 for x in rs if drawn.get((x[3], x[4])) == x[0]) > 1:
            bad.append("13: more than one tomb glyph for t%d" % sett)
    # 7
    H = max(w.sites) if w.sites else 0
    if [r[0] for r in d.rows] != list(range(H + 1, H + 1 + len(d.rows))):
        bad.append("7: derived ids are not contiguous from H + 1")
    if [x[0] for x in d.layout] != sorted(w.sites) + [r[0] for r in d.rows]:
        bad.append("7: site_layout ids")
    return bad, notes


# ---------------------------------------------------------------------------
# check-world, dump
# ---------------------------------------------------------------------------

def check_world(path, tname, cli=None):
    t = tuning_for(tname)
    w = load_world(path)
    bad = []
    ran = "sites" in w.stages
    if ran:
        bmd = w.meta.get(META_BARROW)
        if bmd is None or str(int(bmd)) != bmd:
            bad.append("meta %s %r" % (META_BARROW, bmd))
        elif int(bmd) != t["barrow_min_dead"]:
            bad.append("meta %s %s, the tuning %d" % (META_BARROW, bmd, t["barrow_min_dead"]))
    else:
        w.stages = list(w.stages) + ["sites"]
        w.meta = dict(w.meta)
        w.meta[META_BARROW] = str(t["barrow_min_dead"])
    d = derive(w, t)
    if ran:
        st = w.stored
        for name, want in stored_of(d).items():
            got = st[name]
            for a, b in zip(got, want):
                if tuple(a) != tuple(b):
                    bad.append("%s differs: stored %s / reference %s" % (name, a, b))
                    break
            if len(got) != len(want):
                bad.append("%s: %d stored rows, %d by the reference" % (name, len(got), len(want)))
        if w.meta.get(META_FALLBACKS) != str(d.fallbacks):
            bad.append("meta %s %r, the reference %d" % (META_FALLBACKS, w.meta.get(META_FALLBACKS), d.fallbacks))
        p = site_tables_problem(w, st, t)
        if p:
            bad.append("reader: " + p)
    else:
        p = site_tables_problem(w, stored_of(d), t)
        if p:
            bad.append("reader on the reference's rows: " + p)
    hb, notes = invariants(w, t, d)
    bad += hb
    if cli:
        r = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True)
        txt = r.stdout.splitlines()
        if not txt or txt[0] != REPORT_HEADER:
            bad.append("report header %r" % (txt[0] if txt else ""))
        want = derived_lines(w, d, d.fallbacks)
        if "[derived_sites]" not in txt:
            if ran:
                bad.append("report has no [derived_sites]")
        else:
            k = txt.index("[derived_sites]")
            got = txt[k:k + len(want)]
            if got != want:
                bad.append("report [derived_sites] differs: %s" % [x for x in zip(got, want) if x[0] != x[1]][:3])
    for b in bad[:40]:
        print(b)
    for n in notes[:10]:
        print("note " + n)
    print("%s: %d derived rows, %d dungeons, %d links, %d fallbacks, %d differences" % (
        path, len(d.rows), len(d.dungeons), len(d.links), d.fallbacks, len(bad)))
    return 1 if bad else 0


def dump(path, tname):
    t = tuning_for(tname)
    w = load_world(path)
    d = derive(w, t)
    for r in d.rows:
        word, A = d.anchor[r[0]]
        lv = d.level[r[0]]
        print("site %s %s anchor %s %d %d level %s" % (SITE_WORDS[r[1]], " ".join(str(v) for v in r), word, A % w.N,
                                                       A // w.N, "-" if lv is None else lv))
    for r in d.dungeons:
        print("dungeon %s %s %s %s %s" % (" ".join(str(v) for v in r), ORIGIN_WORDS[r[1]],
                                          INHABITANT_WORDS[r[2]] or "-", GOAL_WORDS[r[4]] or "-", r[6]))
    for ln in content_lines(w, d):   # r3, 23.3: the burial ground of each later ruler's tomb, the rule of each restless dead
        print(ln)
    for r in d.links:
        print("link %d %d %d" % r)
    for ln in derived_lines(w, d, d.fallbacks):
        print(ln)
    return 0


def r3_stats(w, d):
    """(r3) per world: dungeon rows, rows with content, tomb-origin rows, restless dead by rule, burial grounds and
    the largest, hoard goals, tombs and barrows without a row."""
    rules = {"a": 0, "b": 0, "c": 0}
    for ln in content_lines(w, d):
        if ln.startswith("restless "):
            rules[ln.split()[2]] += 1
    g = {}
    for r in d.rows:
        if r[1] == SITE_TOMB and w.figures[d.keys[r[0]][1]]["role"] == 1:
            g[r[5]] = g.get(r[5], 0) + 1
    return dict(dungeons=len(d.dungeons), content=sum(1 for r in d.dungeons if r[2] or r[4]),
                tomb=sum(1 for r in d.dungeons if r[1] == ORIGIN_TOMB), a=rules["a"], b=rules["b"], c=rules["c"],
                grounds=len(g), largest=max(g.values()) if g else 0, hoards=sum(1 for r in d.dungeons if r[4] == 2),
                empty=sum(1 for r in d.rows if r[1] in (12, 13)) - sum(1 for r in d.dungeons if r[1] == ORIGIN_TOMB))


def median(xs):
    xs = sorted(xs)
    n = len(xs)
    return 0 if n == 0 else xs[n // 2] if n % 2 else (xs[n // 2 - 1] + xs[n // 2]) / 2


# ---------------------------------------------------------------------------
# selfcheck
# ---------------------------------------------------------------------------

def selfcheck(inputs=INPUTS):
    fails = []

    def ok(c, what):
        if not c:
            fails.append(what)
    t = shipped_tuning()
    ok(tuning_messages(t) == [], "shipped values pass 10")
    ok(tuning_messages(small_tuning()) == [], "sites-small values pass 10")
    ok(tuning_messages(dict(t, field_min_cells=25)) == ["field_min_cells 25 is above field_max_cells 24"], "sites_rings 1")
    ok(tuning_messages(dict(t, tomb_min_cells=17)) == ["tomb_min_cells 17 is above tomb_max_cells 16"], "sites_rings 2")
    ok(tuning_of_root(DATA_DIR) == small_tuning(), "the fixture file holds 23.4's values")
    # 4
    ok(as_i64((1 << 63) - 1) == (1 << 63) - 1 and as_i64(1 << 63) == -(1 << 63), "as_i64 at 2^63")
    # 6.4
    ok((5 * 24 + 1, octile5(12, 5)) == (121, 70), "6.4 W and D")
    ok((121 - 70) * 1000 == 51000 and (121 - 70) * 3000 == 153000, "6.4 weights")
    ok(octile5(2, 1) == 12 and 12 < 15, "6.4 inside the walls")
    # 16.1: the glyph rules give the drawings and counts
    for gid in (28, 29, 30, 31):
        ok(glyph_rows(gid) == GLYPH_ART[gid], "16.1 drawing of glyph %d" % gid)
        ok(glyph_counts(gid) == GLYPH_COUNTS[gid], "16.1 counts of glyph %d: %s" % (gid, glyph_counts(gid)))
    # scale 3 = scale 1 scaled
    rgb1 = bytearray(3 * CANVAS_W * CANVAS_H)
    draw_site_markers(rgb1, CANVAS_W, CANVAS_H, 1, CANVAS_ROWS, 1000)
    rgb3 = bytearray(3 * CANVAS_W * 3 * CANVAS_H * 3)
    draw_site_markers(rgb3, CANVAS_W, CANVAS_H, 3, CANVAS_ROWS, 1000)
    ok(bytes(rgb3) == upscale(bytes(rgb1), CANVAS_W, CANVAS_H, 3), "16.2 scale 3 = scale 1 scaled")
    ok(canvas_hash(1000, 1, False, False) == hashlib.sha256(bytes(3 * CANVAS_W * CANVAS_H)).hexdigest(), "16.2 boxes off")
    # the grids: the reference's own rows pass its reader; each corruption is refused
    grids = parse_grids()
    for name, w, tt, _p in grids:
        try:
            d = derive(w, tt)
        except Fatal:
            continue
        ok(site_tables_problem(w, stored_of(d), tt) is None, "grid %s passes the reader" % name)
        for cname, s in corruptions(w, d):
            ok(site_tables_problem(w, s, tt) is not None, "grid %s corruption %s refused" % (name, cname))
        hb, _notes = invariants(w, tt, d)
        ok(not hb, "grid %s invariants: %s" % (name, hb[:2]))
    # input worlds: invariants 1 to 7 on the reference's own rows
    stats = []
    for name in sorted(os.listdir(inputs)) if os.path.isdir(inputs) else []:
        if not name.endswith(".db") or not (name.startswith("shipped-") or name.startswith("sites-small-")):
            continue
        tname = "small" if name.startswith("sites-small") else "shipped"
        tt = tuning_for(tname)
        w = load_world(os.path.join(inputs, name))
        w.stages = list(w.stages) + ["sites"]
        w.meta = dict(w.meta)
        w.meta[META_BARROW] = str(tt["barrow_min_dead"])
        d = derive(w, tt)
        p = site_tables_problem(w, stored_of(d), tt)
        ok(p is None, "%s reader: %s" % (name, p))
        hb, notes = invariants(w, tt, d)
        ok(not hb, "%s invariants: %s" % (name, hb[:3]))
        stats.append((name, w, d, notes))
        for cname, s in r3_corruptions(w, d, stored_of(d)):   # (r3) the new checks refuse their corrupt copies
            ok(site_tables_problem(w, s, tt) is not None, "%s corruption %s refused" % (name, cname))
    for name, w, d, notes in stats:
        lv = [d.level[r[0]] for r in d.rows if d.level[r[0]] is not None]
        kinds = [r[1] for r in d.rows]
        print("%s: battles %d battlefields %d barrows %d tombs %d graves %d ruins %d | levels 0/1/2/3 %d/%d/%d/%d | "
              "dungeons %d by origin %s inhabitants %s goals %s | links %d | notes %d" % (
                  name, len(battles(w)), kinds.count(11), kinds.count(12), kinds.count(13), kinds.count(14),
                  kinds.count(15), lv.count(0), lv.count(1), lv.count(2), lv.count(3), len(d.dungeons),
                  "/".join(str(sum(1 for r in d.dungeons if r[1] == k)) for k in range(1, 6)),
                  "/".join(str(sum(1 for r in d.dungeons if r[2] == k)) for k in range(5)),
                  "/".join(str(sum(1 for r in d.dungeons if r[4] == k)) for k in range(5)), len(d.links), len(notes)))
        for n in notes[:3]:
            print("   note " + n)
    for size in ("1024", "512"):
        st = [r3_stats(w, d) for name, w, d, _n in stats if name.startswith("shipped-") and name.endswith("-%s.db" % size)]
        if not st:
            continue
        print("r3 shipped at %s, %d worlds (median, max): dungeons %s %d | with content %s%% | tomb-origin %s%% | "
              "restless a/b/c %s/%s/%s (worlds with any %d) | burial grounds %s, largest %s (max %d) | hoards %s | "
              "tombs and barrows without a row %s" % (
                  size, len(st), median([x["dungeons"] for x in st]), max(x["dungeons"] for x in st),
                  median([100 * x["content"] // max(1, x["dungeons"]) for x in st]),
                  median([100 * x["tomb"] // max(1, x["dungeons"]) for x in st]),
                  median([x["a"] for x in st]), median([x["b"] for x in st]), median([x["c"] for x in st]),
                  sum(1 for x in st if x["a"] + x["b"] + x["c"]), median([x["grounds"] for x in st]),
                  median([x["largest"] for x in st]), max(x["largest"] for x in st), median([x["hoards"] for x in st]),
                  median([x["empty"] for x in st])))
        print("   per world restless a/b/c: %s" % " ".join("%d/%d/%d" % (x["a"], x["b"], x["c"]) for x in st))
    for f in fails:
        print("FAIL " + f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    inputs = argv[argv.index("--inputs") + 1] if "--inputs" in argv else INPUTS
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "shipped"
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
    if cmd == "vectors":
        sys.stdout.write("\n".join(data_lines() + vector_lines() + glyph_lines() + grid_lines() + reader_lines()) + "\n")
        return 0
    if cmd == "identity":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_045
        with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
            f.write(identity_text(inputs, cli))
        return 0
    if cmd == "inputs":
        return cmd_inputs(argv[1:])
    if cmd == "fixture-tuning":
        os.makedirs(os.path.join(DATA_DIR, "derive"), exist_ok=True)
        with open(os.path.join(DATA_DIR, "derive", "sites.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write(tuning_text(small_tuning(), "# P6-04 23.4: the sites-small values of derive.sites (barrow_min_dead 50, "
                                                "field_max_cells 8, fallback_factor 1, others shipped)."))
        return 0
    if cmd == "check-world":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
        return check_world(argv[1], tname, cli)
    if cmd == "dump":
        return dump(argv[1], tname)
    if cmd == "selfcheck":
        return selfcheck(inputs)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
