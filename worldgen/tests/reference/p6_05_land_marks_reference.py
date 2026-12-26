#!/usr/bin/env python3
"""The test writer's independent reference for P6-05, land marks (docs/specs/p6-05-land-marks.md r1; generator 0.47.0,
schema 24, world report v6). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py vectors
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py inputs [--cli PATH] [--out DIR] [--jobs N]
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py identity [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py fixture-tuning
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py check-world DB [--tuning shipped|small|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py dump DB [--tuning shipped|small|DIR]
    python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py selfcheck [--inputs DIR]

What it holds:
  - the tuning `derive.marks` (8) with its bounds and the data check `marks_radii`; `isqrt` and `mark_radius` (2, 4.2);
  - the sources M1 to M15 (4.2), the intents and ids (5), the meta keys (9.3), the reader checks L0 to L5 (11), the
    `[land_marks]` block of world report v6 (13), the cover rule (10), `draw_land_marks` (14.1), the grouped form of
    `draw_site_markers` and `site_groups` (15.1) and `burial_glyph_offset` (15.2);
  - the hand-made grids of worldgen/tests/data/marks/grids.txt (20.4), each with hand-worked expected rows (`expect`
    lines), and the vectors of 21 in worldgen/tests/golden/p6-05-marks.txt;
  - `check-world DB`: on a 0.46.0 world (no `marks` stage) it computes the table, runs its own reader on it and checks
    the invariants of 17; on a 0.47.0 world it compares every stored row and the meta keys (and, with --cli, the
    `[land_marks]` lines of `report`) with the recomputation. The stage reads only rows that exist at 0.46.0 and
    changes none of them, so a 0.46.0 world is its exact input.
Readings where the spec is open are R-1 to R-n in docs/reviews/p6-05-tests-notes.md (marked `R-n` below).
Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import os
import shutil
import sqlite3
import struct
import subprocess
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import p0_world_check as pw  # noqa: E402  (layer blobs)
import p6_04_sites_reference as s4  # noqa: E402  (the derived glyphs of P6-04 16.1 and their colours)
import p6_03_routes_reference as r3  # noqa: E402  (the P6-02 fixture roots)
import p4_markers_reference as p4  # noqa: E402  (the settlement glyphs, for BURIAL_CLEAR)

VERSION = "0.47.0"
SCHEMA = 24
REPORT_HEADER = "# worldgen report v6"
STREAM_COUNT = 164
MARK_RADIUS_MAX = 128
OLD_RUIN_YEARS = 1500
SITE_GROUP_RADIUS = 6
SITE_GROUP_MIN = 7
SITE_GROUP_GLYPH = 32
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-05-marks.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-05-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "marks")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
SITES_FIXTURE = os.path.join(REPO, "worldgen", "tests", "data", "sites", "derive", "sites.toml")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-05", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_046 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-05-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

KIND_WORDS = {1: "battlefield", 2: "plague", 3: "famine", 4: "sacked", 5: "ruin", 6: "ravaged", 7: "refuge", 8: "corrupted"}
SOURCE_WORDS = {1: "battle", 2: "plague", 3: "famine", 4: "sack", 5: "ruin", 6: "raid", 7: "overrun", 8: "ravaged land",
                9: "hidden refuge", 10: "sanctum", 11: "blight", 12: "horror's land", 13: "dark sanctum", 14: "hold lost",
                15: "cursed relic"}
SOURCE_KIND = {1: 1, 2: 2, 3: 3, 4: 4, 5: 5, 6: 6, 7: 6, 8: 6, 9: 7, 10: 7, 11: 8, 12: 8, 13: 8, 14: 8, 15: 8}
SOURCE_GROUP = {1: "battle", 2: "plague", 3: "famine", 4: "sack", 5: "ruin", 6: "ravage", 7: "ravage", 9: "refuge",
                10: "refuge", 13: "dark", 14: "horror"}   # R-7: M8, M11, M12, M15 have no rad group
BATTLE_KINDS = (22, 23, 71, 85)
PRIORITY = (8, 6, 1, 4, 2, 3, 5, 7)   # 14.1
MARK_COLOUR = {1: (170, 30, 30), 2: (120, 160, 40), 3: (170, 150, 60), 4: (120, 40, 20), 5: (110, 100, 90),
               6: (200, 90, 20), 7: (20, 110, 60), 8: (90, 20, 90)}
# P6-06a r2 15.1 (docs/specs/p6-06a-ferries-and-mark-sizes.md r2; drawing only, under use_050): fill 8/16 (old 4/16),
# the corrupted wood (40, 10, 55) at 9/16 (old 5/16) with no ring, an edge ring at 12/16 (old 6/16) with the integer
# contrast rule. Under the P6-05 rules (use_050(False)) the weights 6 and 3 and the colour (90, 20, 90) stay.
MARK_COLOUR_CORRUPTED_047 = (90, 20, 90)
MARK_COLOUR_CORRUPTED = (40, 10, 55)
MARK_TINT, MARK_TINT_OLD, MARK_RING, MARK_RING_OLD = 8, 4, 12, 6
MARK_TINT_CORRUPTED, MARK_TINT_CORRUPTED_OLD = 9, 5
MARK_RING_CONTRAST = 32
GROUPS = ("battle", "plague", "famine", "sack", "ruin", "ravage", "refuge", "dark", "horror")
_B, _U, _M = (1, 64), (1, 100000), (1, 128)
FIELDS = []   # (name, lo, hi, shipped), the order of 8
for _g, _vals in (("battle", (1, 50, 12)), ("plague", (1, 20, 8)), ("famine", (1, 20, 8)), ("sack", (2, 50, 10)),
                  ("ruin", (2, 50, 12))):
    FIELDS += [(_g + "_base",) + _B + (_vals[0],), (_g + "_unit",) + _U + (_vals[1],), (_g + "_max",) + _M + (_vals[2],)]
FIELDS.append(("raid_min_dead", 0, 1000000, 1))
for _g, _vals in (("ravage", (2, 100, 12)), ("refuge", (6, 25, 20))):
    FIELDS += [(_g + "_base",) + _B + (_vals[0],), (_g + "_unit",) + _U + (_vals[1],), (_g + "_max",) + _M + (_vals[2],)]
FIELDS += [("blight_radius_1", 1, 128, 30), ("blight_radius_2", 1, 128, 50), ("blight_radius_3", 1, 128, 80)]
for _g, _vals in (("dark", (6, 50, 24)), ("horror", (4, 100, 20))):
    FIELDS += [(_g + "_base",) + _B + (_vals[0],), (_g + "_unit",) + _U + (_vals[1],), (_g + "_max",) + _M + (_vals[2],)]
FIELDS.append(("relic_radius", 1, 64, 4))
FIELD_NAMES = tuple(f[0] for f in FIELDS)
# 20.4 (R-14): marks-small, small maxima so that the caps are reached, raid_min_dead 50
SMALL_EDITS = {"battle_max": 4, "plague_max": 3, "famine_max": 3, "sack_max": 4, "ruin_max": 5, "raid_min_dead": 50,
               "ravage_max": 4, "refuge_max": 8, "blight_radius_1": 10, "blight_radius_2": 20, "blight_radius_3": 30,
               "dark_max": 9, "horror_max": 6, "relic_radius": 2}
META_KEYS = tuple("marks." + n for n in FIELD_NAMES)
REPORT_KEYS = ("marks", "by_kind", "region_marks", "by_source", "radius_p50", "radius_max", "at_max_permille",
               "battles_marked", "plague_villages_marked", "blights_marked", "refuges_marked", "covered_land_permille")

# P6-06a (docs/specs/p6-06a-ferries-and-mark-sizes.md r1, 3 and 4; generator 0.50.0, schema 27): use_050() switches
# M6 to its dead (`raid_*`, three new fields after raid_min_dead), M9 to the years its town stood, the data check's raid
# group and the drawing's youngest shown mark on. Without it the P6-05 rules run (older worlds, `--version 0.47.0`).
# The golden's constant lines stay at P6-05's values; every other line follows the rules in force.
V050 = False
FIELDS_047 = list(FIELDS)
_k = [f[0] for f in FIELDS_047].index("raid_min_dead") + 1
FIELDS_050 = FIELDS_047[:_k] + [("raid_base",) + _B + (1,), ("raid_unit",) + _U + (4,), ("raid_max",) + _M + (12,)] + \
    FIELDS_047[_k:]
GROUPS_047 = GROUPS
GROUPS_050 = ("battle", "plague", "famine", "sack", "ruin", "raid", "ravage", "refuge", "dark", "horror")
SMALL_EDITS_047 = dict(SMALL_EDITS)
SMALL_EDITS_050 = dict(SMALL_EDITS, raid_base=1, raid_unit=4, raid_max=5)   # 3.2: marks-small takes 1, 4, 5


def use_050(on=True):
    global V050, FIELDS, FIELD_NAMES, GROUPS, SMALL_EDITS, META_KEYS
    V050 = on
    MARK_COLOUR[8] = MARK_COLOUR_CORRUPTED if on else MARK_COLOUR_CORRUPTED_047   # P6-06a r2 15.1
    FIELDS = FIELDS_050 if on else FIELDS_047
    FIELD_NAMES = tuple(f[0] for f in FIELDS)
    GROUPS = GROUPS_050 if on else GROUPS_047
    SMALL_EDITS = SMALL_EDITS_050 if on else SMALL_EDITS_047
    META_KEYS = tuple("marks." + n for n in FIELD_NAMES)
    SOURCE_GROUP[6] = "raid" if on else "ravage"


def years_stood(start, end, E):
    """P6-06a 3.1: max(1, end - start), end the place's end or E when NULL (M9, M10, M13)."""
    return max(1, (end if end is not None else E) - start)


# world cases of 21: (name, tuning name, input root, seed, size)
GOLDEN_CASES = ([("marks-small-%d-512" % s, "small", "sites-small", s, 512) for s in range(5)] +
                [("shipped-0-1024", "shipped", "shipped", 0, 1024), ("shipped-1-1024", "shipped", "shipped", 1, 1024)])
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))
EXTRA_INPUTS = ([("marks-small-%d-512" % s, "sites-small", s, 512) for s in range(5, 10)] +
                [("shipped-%d-512" % s, "shipped", s, 512) for s in range(10)] +
                [("shipped-%d-1024" % s, "shipped", s, 1024) for s in range(2, 10)] +
                [("shipped-%d-2048" % s, "shipped", s, 2048) for s in range(2)])


class Fatal(Exception):
    pass


def fatal(msg):
    raise SystemExit("p6_05_land_marks_reference: " + msg)


# ---------------------------------------------------------------------------
# 8: tuning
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
    t = doc.get("derive", {}).get("marks")
    if t is None:
        fatal("%s has no [derive.marks]" % path)
    return dict(t)


def tuning_of_root(root):
    """derive.marks of a data root: its derive/marks.toml when present, else the spec's shipped values (R-1)."""
    p = os.path.join(root, "derive", "marks.toml")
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
    """8's bounds in the loader's form; when they pass, the data check `marks_radii` (all messages, in field order,
    joined by '; ' into one message)."""
    out = []
    for name, lo, hi, _v in FIELDS:
        if name not in t:
            out.append("missing required field \"%s\"" % name)
        elif not (lo <= t[name] <= hi):
            out.append("'derive.marks.%s' is %d; expected an integer from %d to %d" % (name, t[name], lo, hi))
    if out:
        return out
    radii = marks_radii(t)
    return [radii] if radii else []


def marks_radii(t):
    """8: the data check's one message ('' when it passes)."""
    ms = []
    for g in GROUPS:
        if t[g + "_base"] > t[g + "_max"]:
            ms.append("%s_base %d is above %s_max %d" % (g, t[g + "_base"], g, t[g + "_max"]))
    if t["blight_radius_1"] > t["blight_radius_2"]:
        ms.append("blight_radius_1 %d is above blight_radius_2 %d" % (t["blight_radius_1"], t["blight_radius_2"]))
    if t["blight_radius_2"] > t["blight_radius_3"]:
        ms.append("blight_radius_2 %d is above blight_radius_3 %d" % (t["blight_radius_2"], t["blight_radius_3"]))
    return "; ".join(ms)


def tuning_text(t, head):
    L = [head, "# Written by worldgen/tests/reference/p6_05_land_marks_reference.py (never from C++ output).", "[derive.marks]"]
    L += ["%s = %d" % (n, t[n]) for n in FIELD_NAMES]
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# 2, 4.2: isqrt and the radius rule
# ---------------------------------------------------------------------------

def isqrt(n):
    if n < 0:
        raise ValueError("isqrt of a negative value")
    import math
    return math.isqrt(n)


def mark_radius(base, unit, mx, s):
    return min(mx, base + isqrt(s // unit))


def rad(t, g, s):
    return mark_radius(t[g + "_base"], t[g + "_unit"], t[g + "_max"], s)


# ---------------------------------------------------------------------------
# The world: the inputs of 2
# ---------------------------------------------------------------------------

class Event:
    __slots__ = ("id", "year", "end", "kind", "region", "settlement", "parts", "values", "causes")

    def __init__(self, eid, year, end, kind, region, settlement):
        self.id, self.year, self.end, self.kind, self.region, self.settlement = eid, year, end, kind, region, settlement
        self.parts = []     # (seq, role name, entity type, entity id), ascending seq
        self.values = {}
        self.causes = []    # ascending

    def role(self, name):
        for _s, r, _t, ent in self.parts:
            if r == name:
                return ent
        return 0

    def value(self, key):   # R-4: a missing value row reads as 0
        return self.values.get(key, 0)


class World:
    def __init__(self):
        self.N = 0
        self.seed = 0
        self.E = 0
        self.has_history = False
        self.stages = []
        self.meta = {}
        self.region = None      # region layer, row-major
        self.water = None       # water layer (0 dry)
        self.rseed = {}         # region -> (seed_x, seed_y)
        self.events = {}
        self.settlements = {}   # id -> dict(x, y, ruined, ruin_event, peak)
        self.sites = {}         # id -> dict(kind, x, y, origin_year, origin_event, ended)
        self.monster_kind = {}  # monster -> kind
        self.might = {}         # monster kind -> might
        self.artifact_god = {}
        self.god_camp = {}
        self.holdings = []      # dicts: artifact, seq, from, to, state, x, y, event
        self.battlefield = {}   # battle -> (x, y), the derived_site of kind 11 (P6-04 battlefield_of)
        self.stored = None      # land_mark rows or None (no table)

    def cell(self, x, y):
        return y * self.N + x


def max_phase_end(path):
    c = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    try:
        return c.execute("SELECT MAX(end_year) FROM phase").fetchone()[0]
    finally:
        c.close()


def load_world(path):
    w = World()
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s, a=(): conn.execute(s, a).fetchall()   # noqa: E731
        w.meta = dict(q("SELECT key, value FROM meta"))
        w.N = int(w.meta["param.map_size"])
        w.seed = int(w.meta["seed"])
        w.stages = w.meta.get("stages", "").split(",")
        for name, data in q("SELECT name, data FROM layer ORDER BY id"):
            if name in ("region", "water"):
                setattr(w, name, pw.decode_blob(bytes(data))[4])
        tables = {r[0] for r in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        for rid, sx, sy in q("SELECT id, seed_x, seed_y FROM region ORDER BY id"):
            w.rseed[rid] = (sx, sy)
        if "phase" in tables:   # 2: E from the history tables (R-2: meta history_end_year, the history tables reader's
            r = q("SELECT MAX(end_year) FROM phase")   # end_year, one past the last phase's end year)
            if r and r[0][0] is not None:
                w.E = int(w.meta["history_end_year"]) if "history_end_year" in w.meta else r[0][0] + 1
                w.has_history = True
        if "event" in tables:
            role = {(k, s): n for k, s, n in q("SELECT kind, seq, role FROM event_kind_role")}
            vkey = {(k, s): n for k, s, n in q("SELECT kind, seq, key FROM event_kind_value")}
            for eid, year, end, kind, reg, sett in q("SELECT id, year, end_year, kind, region, settlement FROM event ORDER BY id"):
                w.events[eid] = Event(eid, year, end, kind, reg, sett)
            for eid, seq, r, et, ent in q("SELECT event, seq, role, entity_type, entity_id FROM event_participant ORDER BY event, seq"):
                e = w.events[eid]
                e.parts.append((seq, role[(e.kind, r)], et, ent))
            for eid, seq, val in q("SELECT event, seq, value FROM event_value ORDER BY event, seq"):
                e = w.events[eid]
                e.values[vkey[(e.kind, seq)]] = val
            for eid, cause in q("SELECT event, cause FROM event_cause ORDER BY event, cause"):
                w.events[eid].causes.append(cause)
        if "settlement" in tables:
            peak = {}
            for sid, pop in q("SELECT settlement, MAX(population) FROM settlement_census GROUP BY settlement"):
                peak[sid] = pop
            for sid, x, y, pop, ry, rev in q("SELECT id, x, y, population, ruined_year, ruin_event FROM settlement ORDER BY id"):
                w.settlements[sid] = dict(x=x, y=y, ruined=ry, ruin_event=rev, peak=peak.get(sid, pop))
        if "site" in tables:
            for sid, kind, x, y, oy, oe, ey in q("SELECT id, kind, x, y, origin_year, origin_event, ended_year FROM site ORDER BY id"):
                w.sites[sid] = dict(kind=kind, x=x, y=y, origin_year=oy, origin_event=oe, ended=ey)
        if "monster" in tables:
            w.monster_kind = dict(q("SELECT id, kind FROM monster ORDER BY id"))
            w.might = dict(q("SELECT id, might FROM monster_kind ORDER BY id"))
        if "artifact" in tables:
            w.artifact_god = dict(q("SELECT id, god FROM artifact ORDER BY id"))
        if "god" in tables:
            w.god_camp = dict(q("SELECT id, camp FROM god ORDER BY id"))
        if "artifact_holding" in tables:
            for r in q("SELECT artifact, seq, from_year, to_year, state, x, y, event FROM artifact_holding ORDER BY artifact, seq"):
                w.holdings.append(dict(zip(("artifact", "seq", "from", "to", "state", "x", "y", "event"), r)))
        if "derived_site" in tables:
            for _id, oe, x, y in q("SELECT id, origin_event, x, y FROM derived_site WHERE kind = 11 ORDER BY id"):
                w.battlefield.setdefault(oe, (x, y))
        if "land_mark" in tables:
            w.stored = [tuple(r) for r in q("SELECT id, kind, region, x, y, radius, year, event, strength FROM land_mark ORDER BY id")]
    finally:
        conn.close()
    return w


# ---------------------------------------------------------------------------
# 4.2, 5: sources, intents, ids
# ---------------------------------------------------------------------------

def is_evil(w, a):
    g = w.artifact_god.get(a, 0)
    return g != 0 and w.god_camp.get(g) == 2


def might_of(w, m):
    return w.might.get(w.monster_kind.get(m, 0), 0)


def monster_cause(w, e):
    """4.2: among e's causes, ascending id, the first with a participant of entity type 8; its first such (by seq)."""
    for c in e.causes:
        ce = w.events.get(c)
        if ce is None:
            continue
        for _s, _r, et, ent in ce.parts:
            if et == 8:
                return ent
    return 0


def span_of(w, s):
    end = s["ended"] if s["ended"] is not None else w.E
    return max(1, end - s["origin_year"])


def sanctum_god(w, s, sid):
    """4.2: the origin event's `god` participant; fatal when there is none (or the event is unknown)."""
    e = w.events.get(s["origin_event"])
    g = e.role("god") if e is not None else 0
    if not g:
        raise Fatal("marks: sanctum s%d has no god" % sid)
    return g


def blight_radius(t, strength, eid):
    if strength not in (1, 2, 3):   # R-11
        raise Fatal("marks: e%d has a bad strength" % eid)
    return t["blight_radius_%d" % strength]


class Intent:
    __slots__ = ("event", "kind", "key", "source", "region", "x", "y", "radius", "year", "strength")

    def __init__(self, **kw):
        for k, v in kw.items():
            setattr(self, k, v)

    def sort_key(self):
        return (self.event, self.kind, self.key)


def intents(w, t):
    """4.2 and 5: every intent, sorted by (event, kind, key)."""
    N = w.N
    out = []

    def point(source, eid, key, x, y, radius, year, strength):
        if not (0 <= x < N and 0 <= y < N):
            raise Fatal("marks: e%d has no place" % eid)
        out.append(Intent(event=eid, kind=SOURCE_KIND[source], key=key, source=source, region=w.region[y * N + x], x=x, y=y,
                          radius=radius, year=year, strength=strength))

    def region_mark(source, e, strength):
        if e.region not in w.rseed:
            raise Fatal("marks: e%d has no place" % e.id)
        sx, sy = w.rseed[e.region]
        out.append(Intent(event=e.id, kind=SOURCE_KIND[source], key=0, source=source, region=e.region, x=sx, y=sy,
                          radius=0, year=e.year, strength=strength))

    def at_settlement(source, e, strength, radius):
        s = w.settlements.get(e.settlement)   # R-3: the event's `settlement` column
        if s is None:
            raise Fatal("marks: e%d has no place" % e.id)
        point(source, e.id, 0, s["x"], s["y"], radius, e.year, strength)

    for eid in sorted(w.events):
        e = w.events[eid]
        k = e.kind
        if k in BATTLE_KINDS:   # M1
            bf = w.battlefield.get(eid)
            if bf is None:
                raise Fatal("marks: e%d has no place" % eid)
            D = e.value("winner_dead") + e.value("loser_dead")
            point(1, eid, 0, bf[0], bf[1], rad(t, "battle", D), e.year, D)
        elif k in (37, 13, 12):   # M2
            dead = e.value("dead")
            if dead > 0:
                at_settlement(2, e, dead, rad(t, "plague", dead))
        elif k == 11:   # M3
            dead = e.value("dead")
            if dead > 0:
                at_settlement(3, e, dead, rad(t, "famine", dead))
        elif k == 25:   # M4
            dead = e.value("dead")
            at_settlement(4, e, dead, rad(t, "sack", dead))
        elif k == 48:   # M6
            if e.value("dead") >= t["raid_min_dead"]:
                if V050:   # P6-06a 3.1: sized by its dead, like a battlefield
                    dead = e.value("dead")
                    at_settlement(6, e, dead, rad(t, "raid", dead))
                else:
                    m = might_of(w, e.role("monster"))
                    at_settlement(6, e, m, rad(t, "ravage", m))
        elif k == 49:   # M7
            m = might_of(w, e.role("monster"))
            at_settlement(7, e, m, rad(t, "ravage", m))
        elif k == 43:   # M8, M12
            rule = e.value("rule")
            if rule in (7, 8):
                mc = monster_cause(w, e)
                region_mark(8 if rule == 7 else 12, e, might_of(w, mc) if mc else 0)
        elif k == 42:   # M9
            if V050:   # P6-06a 3.1 (K-R1): the years its town stood, from the hiding to its ruin or E
                s9 = w.settlements.get(e.settlement)
                years = years_stood(e.year, s9["ruined"] if s9 is not None else None, w.E)
            else:
                years = e.end - e.year + 1
            at_settlement(9, e, years, rad(t, "refuge", years))
        elif k == 92:   # M11
            sid = e.role("site")
            s = w.sites.get(sid)
            if s is None:
                raise Fatal("marks: e%d has no place" % eid)
            st = e.value("strength")
            point(11, eid, 0, s["x"], s["y"], blight_radius(t, st, eid), e.year, st)
        elif k == 96:   # M14
            m = might_of(w, e.role("monster"))
            at_settlement(14, e, m, rad(t, "horror", m))
    for sid in sorted(w.settlements):   # M5
        s = w.settlements[sid]
        if s["ruined"] is not None:
            point(5, s["ruin_event"], sid, s["x"], s["y"], rad(t, "ruin", s["peak"]), s["ruined"], s["peak"])
    for sid in sorted(w.sites):   # M10, M13
        s = w.sites[sid]
        if s["kind"] != 7:
            continue
        g = sanctum_god(w, s, sid)
        sp = span_of(w, s)
        if w.god_camp.get(g) == 2:
            point(13, s["origin_event"], sid, s["x"], s["y"], rad(t, "dark", sp), s["origin_year"], sp)
        else:
            point(10, s["origin_event"], sid, s["x"], s["y"], rad(t, "refuge", sp), s["origin_year"], sp)
    N_ = w.N
    for h in w.holdings:   # M15
        if h["to"] is None and h["state"] == 4 and is_evil(w, h["artifact"]) and 0 <= h["x"] < N_ and 0 <= h["y"] < N_:
            point(15, h["event"], h["artifact"], h["x"], h["y"], t["relic_radius"], h["from"], 0)
    out.sort(key=Intent.sort_key)
    for a, b in zip(out, out[1:]):
        if a.sort_key() == b.sort_key():
            raise Fatal("marks: two intents share e%d kind %d key %d" % a.sort_key())
    return out


def rows_of(ints):
    """5: ids 1, 2, ... in intent order. A row: (id, kind, region, x, y, radius, year, event, strength)."""
    return [(i + 1, m.kind, m.region, m.x, m.y, m.radius, m.year, m.event, m.strength) for i, m in enumerate(ints)]


def derive(w, t):
    ints = intents(w, t)
    return ints, rows_of(ints)


# ---------------------------------------------------------------------------
# 10: cover
# ---------------------------------------------------------------------------

def mark_covers(m, x, y, region_layer, n):
    """m: a row tuple. A point mark: inside the disc and the map; a region mark: the region layer value."""
    if not (0 <= x < n and 0 <= y < n):
        return False
    if m[5] == 0:
        return region_layer[y * n + x] == m[2]
    dx, dy = x - m[3], y - m[4]
    return dx * dx + dy * dy <= m[5] * m[5]


def coverage(w, rows):
    """A bytearray of N*N, 1 where some mark covers the cell (all rows; at E every mark exists)."""
    N = w.N
    cov = bytearray(N * N)
    regions = set()
    for m in rows:
        if m[5] == 0:
            regions.add(m[2])
            continue
        r, mx, my = m[5], m[3], m[4]
        for y in range(max(0, my - r), min(N - 1, my + r) + 1):
            dy = y - my
            span = isqrt(r * r - dy * dy)
            x0, x1 = max(0, mx - span), min(N - 1, mx + span)
            cov[y * N + x0:y * N + x1 + 1] = b"\x01" * (x1 - x0 + 1)
    if regions:
        for c, v in enumerate(w.region):
            if v in regions:
                cov[c] = 1
    return cov


# ---------------------------------------------------------------------------
# 11: reader checks
# ---------------------------------------------------------------------------

def source_of_row(w, m):
    """10: the source decided at load from the event's kind (and the god's camp for a sanctum)."""
    e = w.events.get(m[7])
    k = e.kind if e is not None else 0
    if m[1] == 1:
        return 1
    if m[1] == 2:
        return 2
    if m[1] == 3:
        return 3
    if m[1] == 4:
        return 4
    if m[1] == 5:
        return 5
    if m[1] == 6:
        return {48: 6, 49: 7, 43: 8}.get(k, 0)
    if m[1] == 7:
        return 9 if k == 42 else 10
    if m[1] == 8:
        if k == 92:
            return 11
        if k == 43:
            return 12
        if k == 96:
            return 14
        if k in (108, 131):
            return 13
        return 15
    return 0


def row_key(w, m, nth=0):
    """R-9: the key of a stored row (5), found from its event and its cell. P6-09a (lead ruling L-A37): a relic mark
    (M15) is named with M15's own conditions (4.2: evil, lost, open, inside the map), and the nth stored row of one
    event, kind and cell names the nth such artifact in key order: several artifacts may be lost in one event on one
    cell, and not every one of them is evil."""
    kind, x, y, eid = m[1], m[3], m[4], m[7]
    e = w.events.get(eid)
    ek = e.kind if e is not None else 0
    if kind == 5:
        c = [s for s, v in sorted(w.settlements.items()) if v["ruin_event"] == eid and v["ruined"] is not None and (v["x"], v["y"]) == (x, y)]
        return c[0] if c else 0
    if kind in (7, 8) and ek in (108, 131):
        c = [s for s, v in sorted(w.sites.items()) if v["kind"] == 7 and v["origin_event"] == eid and (v["x"], v["y"]) == (x, y)]
        return c[0] if c else 0
    if kind == 8 and ek not in (43, 92, 96):
        c = sorted({h["artifact"] for h in w.holdings if h["to"] is None and h["state"] == 4 and h["event"] == eid and
                    (h["x"], h["y"]) == (x, y) and is_evil(w, h["artifact"]) and 0 <= x < w.N and 0 <= y < w.N})
        return c[nth] if nth < len(c) else 0
    return 0


def row_keys(w, rows):
    """The keys of the stored rows in order (row_key with nth = the row's place among the rows of its event, kind
    and cell)."""
    seen, out = {}, []
    for m in rows:
        k = (m[7], m[1], m[3], m[4])
        out.append(row_key(w, m, seen.get(k, 0)))
        seen[k] = seen.get(k, 0) + 1
    return out


def subject(kind, event, key, ek):
    if kind == 1:
        return "battle e%d" % event
    if kind == 5:
        return "settlement t%d" % key
    if kind in (7, 8) and ek in (108, 131):
        return "site s%d" % key
    if kind == 8 and ek not in (43, 92, 96, 0):
        return "artifact a%d" % key
    return "event e%d" % event


def allowed(w, kind, ek, eid):
    if kind == 1:
        return ek in BATTLE_KINDS
    if kind == 2:
        return ek in (12, 13, 37)
    if kind == 3:
        return ek == 11
    if kind == 4:
        return ek == 25
    if kind == 5:
        return any(v["ruin_event"] == eid and v["ruined"] is not None for v in w.settlements.values())
    if kind == 6:
        return ek in (43, 48, 49)
    if kind == 7:
        return ek in (42, 108, 131)
    if kind == 8:
        return ek in (43, 92, 96, 108, 131) or any(h["state"] == 4 and h["event"] == eid for h in w.holdings)
    return False


def tuning_from_meta(w):
    """9.3: the run's tuning from `marks.<field>`; None when a key is missing or not canonical (meta_value_invalid)."""
    t = {}
    for n in FIELD_NAMES:
        v = w.meta.get("marks." + n)
        if v is None:
            return None
        try:
            iv = int(v)
        except ValueError:
            return None
        if str(iv) != v:
            return None
        t[n] = iv
    return t


def land_mark_tables_problem(w, rows, t):
    """11: the first failure of L0 to L5 on `rows` (row tuples) with the run's tuning t, or None."""
    if rows and "marks" not in w.stages:
        return "land_mark: rows in a world without marks"
    if rows and not w.has_history:
        return "land_mark: the table has rows but the world has no history"
    for i, m in enumerate(rows):   # L1
        if m[0] != i + 1:
            return "land_mark: m%d is out of place" % m[0]
    N = w.N
    for m in rows:   # L2
        if not (1 <= m[1] <= 8) or not (0 <= m[5] <= MARK_RADIUS_MAX) or m[8] < 0 or not (0 <= m[3] < N and 0 <= m[4] < N) \
                or m[2] not in w.rseed:
            return "land_mark: m%d has a bad value" % m[0]
    for m in rows:   # L3
        e = w.events.get(m[7])
        if e is None or not allowed(w, m[1], e.kind, m[7]) or m[6] != e.year:
            return "land_mark: m%d does not fit e%d" % (m[0], m[7])
    for m in rows:   # L4 (R-8: a mark from a kind-43 event is a region mark, every other a point mark)
        e = w.events[m[7]]
        if e.kind == 43:
            if m[5] != 0 or (m[3], m[4]) != w.rseed[m[2]]:
                return "land_mark: m%d has a bad place" % m[0]
        elif m[5] < 1 or w.region[m[4] * N + m[3]] != m[2]:
            return "land_mark: m%d has a bad place" % m[0]
    # L5
    try:
        want = intents(w, t)
    except Fatal as f:
        return str(f)
    wkeys = [m.sort_key() for m in want]
    skeys = [(m[7], m[1], k) for m, k in zip(rows, row_keys(w, rows))]
    count = {}
    for k in skeys:
        count[k] = count.get(k, 0) + 1
    wset = {}
    for k in wkeys:
        wset[k] = wset.get(k, 0) + 1
    for k in sorted(set(count) | set(wset)):   # R-10
        if count.get(k, 0) != wset.get(k, 0):
            e = w.events.get(k[0])
            return "land_mark: %s has %d marks of kind %d" % (subject(k[1], k[0], k[2], e.kind if e else 0), count.get(k, 0), k[1])
    wrows = rows_of(want)
    for m, k, wk, wr in zip(rows, skeys, wkeys, wrows):
        if k != wk:
            return "land_mark: rows out of order at m%d" % m[0]
        if tuple(m) != tuple(wr):
            return "land_mark: m%d has bad values" % m[0]
    return None


# ---------------------------------------------------------------------------
# 13: the [land_marks] block
# ---------------------------------------------------------------------------

def p50(xs):
    xs = sorted(xs)
    return xs[(len(xs) - 1) // 2] if xs else 0


def frac(a, b):
    return "%d/%d" % (a, b)


def land_mark_lines(w, rows, t):
    sources = [source_of_row(w, m) for m in rows]
    point = [(m, s) for m, s in zip(rows, sources) if m[5] > 0]
    by_kind = [sum(1 for m in rows if m[1] == k) for k in range(1, 9)]
    by_source = [sources.count(s) for s in range(1, 16)]
    at_max = sum(1 for m, s in point if s in SOURCE_GROUP and m[5] == t[SOURCE_GROUP[s] + "_max"])   # R-7
    battles = [e for e in sorted(w.events) if w.events[e].kind in BATTLE_KINDS]
    marked_events = {}
    for m in rows:
        marked_events.setdefault(m[7], set()).add(m[1])
    b_marked = sum(1 for b in battles if 1 in marked_events.get(b, ()))
    m2 = {}   # R-12: settlement -> marked
    for e in sorted(w.events):
        ev = w.events[e]
        if ev.kind in (37, 13, 12) and ev.value("dead") > 0:
            m2[ev.settlement] = m2.get(ev.settlement, False) or (2 in marked_events.get(e, ()))
    blights = [e for e in sorted(w.events) if w.events[e].kind == 92]
    bl_marked = sum(1 for e in blights if 8 in marked_events.get(e, ()))
    refuges = [e for e in sorted(w.events) if w.events[e].kind == 42]
    sanctums = [s for s in sorted(w.sites) if w.sites[s]["kind"] == 7]
    r_marked = sum(1 for e in refuges if 7 in marked_events.get(e, ()))
    site_rows = {(m[7], m[3], m[4], m[1]) for m in rows}
    r_marked += sum(1 for s in sanctums if any((w.sites[s]["origin_event"], w.sites[s]["x"], w.sites[s]["y"], k) in site_rows for k in (7, 8)))
    cov = coverage(w, rows)
    land = covered = 0
    for c, rv in enumerate(w.region):
        if rv > 0:   # L-K2 (integration, replaces R-6): land = region layer > 0, lakes inside a region included
            land += 1
            covered += cov[c]
    return ["[land_marks]",
            "marks = %d" % len(rows),
            "by_kind = %s" % "/".join(str(v) for v in by_kind),
            "region_marks = %d/%d/%d" % (sum(1 for m in rows if m[5] == 0), sum(1 for m in rows if m[5] == 0 and m[1] == 6),
                                         sum(1 for m in rows if m[5] == 0 and m[1] == 8)),
            "by_source = %s" % "/".join(str(v) for v in by_source),
            "radius_p50 = %d" % p50([m[5] for m, _s in point]),
            "radius_max = %d" % max([m[5] for m in rows] or [0]),
            "at_max_permille = %d" % (at_max * 1000 // len(point) if point else 0),
            "battles_marked = %s" % frac(b_marked, len(battles)),
            "plague_villages_marked = %s" % frac(sum(1 for v in m2.values() if v), len(m2)),
            "blights_marked = %s" % frac(bl_marked, len(blights)),
            "refuges_marked = %s" % frac(r_marked, len(refuges) + len(sanctums)),
            "covered_land_permille = %d" % (covered * 1000 // land if land else 0)]


# ---------------------------------------------------------------------------
# 17: invariants
# ---------------------------------------------------------------------------

def invariants(w, t, rows):
    bad = []
    N = w.N
    src = [source_of_row(w, m) for m in rows]
    by = {}
    for m, s in zip(rows, src):
        by.setdefault((m[7], m[1]), []).append(m)
    # 1 coverage
    for e in sorted(w.events):
        ev = w.events[e]
        k = ev.kind
        need = None
        if k in BATTLE_KINDS:
            need = 1
        elif k in (37, 13, 12) and ev.value("dead") > 0:
            need = 2
        elif k == 11 and ev.value("dead") > 0:
            need = 3
        elif k == 25:
            need = 4
        elif k == 48 and ev.value("dead") >= t["raid_min_dead"]:
            need = 6
        elif k == 49:
            need = 6
        elif k == 42:
            need = 7
        elif k == 92 or k == 96:
            need = 8
        elif k == 43 and ev.value("rule") in (7, 8):
            need = 6 if ev.value("rule") == 7 else 8
            if len([m for m in by.get((e, need), []) if m[5] == 0]) != 1:
                bad.append("1: e%d (43 rule %d) has no single region mark" % (e, ev.value("rule")))
            continue
        if need is not None and len(by.get((e, need), [])) != 1:
            bad.append("1: e%d (kind %d) has %d marks of kind %d" % (e, k, len(by.get((e, need), [])), need))
    for sid, s in w.settlements.items():
        if s["ruined"] is not None and not [m for m in by.get((s["ruin_event"], 5), []) if (m[3], m[4]) == (s["x"], s["y"])]:
            bad.append("1: ruined t%d has no ruin mark" % sid)
    for sid, s in w.sites.items():
        if s["kind"] == 7 and not [m for k in (7, 8) for m in by.get((s["origin_event"], k), []) if (m[3], m[4]) == (s["x"], s["y"])]:
            bad.append("1: kind-7 site s%d has no mark" % sid)
    for h in w.holdings:
        if h["to"] is None and h["state"] == 4 and is_evil(w, h["artifact"]) and 0 <= h["x"] < N and 0 <= h["y"] < N:
            if not [m for m in by.get((h["event"], 8), []) if (m[3], m[4]) == (h["x"], h["y"])]:
                bad.append("1: lost evil artifact a%d has no mark" % h["artifact"])
    expected = len(intents(w, t))
    if expected != len(rows):
        bad.append("1: %d rows, %d intents" % (len(rows), expected))
    # 2 place
    for m in rows:
        e = w.events.get(m[7])
        if e is None or not allowed(w, m[1], e.kind, m[7]):
            bad.append("2: m%d event e%d" % (m[0], m[7]))
        if m[5] == 0:
            if (m[3], m[4]) != w.rseed.get(m[2]):
                bad.append("2: region mark m%d off its seed" % m[0])
        elif not (1 <= m[5] <= MARK_RADIUS_MAX and 0 <= m[3] < N and 0 <= m[4] < N and w.region[m[4] * N + m[3]] == m[2]):
            bad.append("2: point mark m%d" % m[0])
    # 3 battlefields on P6-04's cells
    for m in rows:
        if m[1] == 1 and w.battlefield.get(m[7]) != (m[3], m[4]):
            bad.append("3: m%d off its battlefield" % m[0])
    # 4 values and order
    p = land_mark_tables_problem(w, rows, t)
    if p:
        bad.append("4: " + p)
    return bad


# ---------------------------------------------------------------------------
# 14.1: draw_land_marks; 15.1: groups; 15.2: the burial offset
# ---------------------------------------------------------------------------

class DrawError(Exception):
    pass


def tint(c, t, a):
    return (c * (16 - a) + t * a + 8) // 16


def shown_key(rank, m):
    """14.1: (priority, id); P6-06a 4: (priority, larger year, larger id), the youngest first."""
    return (rank[m[1]], -m[6], -m[0]) if V050 else (rank[m[1]], m[0])


def shown_mark(rows, x, y, region_layer, n, year):
    """14.1: the shown mark of a cell (a row) or None; R-5: a cell of region value 0 (the sea) is never tinted."""
    if region_layer[y * n + x] == 0:
        return None
    rank = {k: i for i, k in enumerate(PRIORITY)}
    best = None
    for m in rows:
        if m[6] > year or m[5] == 0 or not mark_covers(m, x, y, region_layer, n):
            continue
        key = shown_key(rank, m)
        if best is None or key < best[0]:
            best = (key, m)
    if best is not None:
        return best[1]
    if (x + y) % 4 != 0:
        return None
    for m in rows:
        if m[6] > year or m[5] != 0 or not mark_covers(m, x, y, region_layer, n):
            continue
        key = shown_key(rank, m)
        if best is None or key < best[0]:
            best = (key, m)
    return best[1] if best else None


def luma(c):
    """P4-03 r4 7.5: L(c) = floor((77 R + 150 G + 29 B) / 256)."""
    return (77 * c[0] + 150 * c[1] + 29 * c[2]) // 256


def blend(c, t, a):
    """P6-06a r2 15: (c (16 - a) + t a + 8) div 16 per channel, a in sixteenths."""
    return tuple(tint(c[i], t[i], a) for i in range(3))


def land_mark_pixel(base, kind, old, ring):
    """P6-06a r2 15.1 land_mark_pixel(base, kind, old, ring). Reading R2-3: the ring branch is applied as written for
    any kind (shown_land_marks never sets a ring on kind 8)."""
    t = MARK_COLOUR[kind]
    if not ring:
        if kind == 8:
            return blend(base, t, MARK_TINT_CORRUPTED_OLD if old else MARK_TINT_CORRUPTED)
        return blend(base, t, MARK_TINT_OLD if old else MARK_TINT)
    p = blend(base, t, MARK_RING_OLD if old else MARK_RING)
    if abs(luma(p) - luma(base)) >= MARK_RING_CONTRAST:
        return p
    if luma(base) >= 128:
        return tuple(c * 8 // 16 for c in p)
    return tuple(c + (255 - c) * 8 // 16 for c in p)


def point_covers(m, x, y):
    """The disc of a point mark, whatever the map (15.1: `mark_covers` of a neighbour on the map)."""
    dx, dy = x - m[3], y - m[4]
    return dx * dx + dy * dy <= m[5] * m[5]


def shown_land_marks(rows, region_layer, width, height, year):
    """P6-06a r2 15.1 shown_land_marks: (id per cell, ring per cell, {id: row}), row-major. id: the shown mark of 4
    (point marks first, by (priority, larger year, larger id); a region mark only on a hatch cell, (x + y) mod 4 = 0,
    with no point mark), 0 when none or on an ocean cell (region value 0). ring: 1 when id names a point mark of radius
    2 or more and kind other than 8 with a 4-neighbour on the map that the mark does not cover (off the map counts as
    covered). Visits each mark's disc once (the form of p4_markers_reference.draw_land_marks before r2)."""
    rank = {kd: i for i, kd in enumerate(PRIORITY)}
    n = width * height
    best = [None] * n
    regbest = {}
    for m in rows:
        if m[6] > year:
            continue
        key = shown_key(rank, m)
        if m[5] == 0:
            if m[2] not in regbest or key < regbest[m[2]][0]:
                regbest[m[2]] = (key, m)
            continue
        r = m[5]
        for y in range(max(0, m[4] - r), min(height - 1, m[4] + r) + 1):
            for x in range(max(0, m[3] - r), min(width - 1, m[3] + r) + 1):
                if not point_covers(m, x, y):
                    continue
                c = y * width + x
                if region_layer[c] == 0:
                    continue
                b = best[c]
                if b is None or key < b[0]:
                    best[c] = (key, m)
    point = [b is not None for b in best]
    if regbest:
        for y in range(height):
            for x in range((4 - y % 4) % 4, width, 4):   # (x + y) mod 4 = 0
                c = y * width + x
                if point[c] or region_layer[c] == 0 or region_layer[c] not in regbest:
                    continue
                best[c] = regbest[region_layer[c]]
    ids = [0] * n
    ring = bytearray(n)
    marks = {}
    for c, b in enumerate(best):
        if b is None:
            continue
        m = b[1]
        ids[c] = m[0]
        marks[m[0]] = m
        if not point[c] or m[5] < 2 or m[1] == 8:
            continue
        y, x = divmod(c, width)
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= nx < width and 0 <= ny < height and not point_covers(m, nx, ny):
                ring[c] = 1
                break
    return ids, ring, marks


def draw_land_marks(rgb, width, height, k, rows, region_layer, year, on=True):
    """14.1 on a buffer of width*k x height*k RGB pixels; the map is width x height cells (width = n). Under use_050
    the drawing of P6-06a r2 15.1: every cell with a shown mark, in ascending cell index, every pixel of its block
    becomes land_mark_pixel(pixel, kind, old, ring), read and written once."""
    if not 1 <= k <= 16:
        raise DrawError("scale")
    if len(rgb) != 3 * width * k * height * k:
        raise DrawError("buffer size")
    if not on:
        return
    W = width * k
    if V050:
        ids, ring, marks = shown_land_marks(rows, region_layer, width, height, year)
        for c, i in enumerate(ids):
            if i == 0:
                continue
            m = marks[i]
            y, x = divmod(c, width)
            old = year - m[6] >= OLD_RUIN_YEARS
            for py in range(y * k, y * k + k):
                for px in range(x * k, x * k + k):
                    o = (py * W + px) * 3
                    rgb[o:o + 3] = bytes(land_mark_pixel(tuple(rgb[o:o + 3]), m[1], old, ring[c] == 1))
        return
    for y in range(height):
        for x in range(width):
            m = shown_mark(rows, x, y, region_layer, width, year)
            if m is None:
                continue
            a = 3 if year - m[6] >= OLD_RUIN_YEARS else 6
            col = MARK_COLOUR[m[1]]
            for py in range(y * k, y * k + k):
                for px in range(x * k, x * k + k):
                    o = (py * W + px) * 3
                    for ch in range(3):
                        rgb[o + ch] = tint(rgb[o + ch], col[ch], a)


# ---------------------------------------------------------------------------
# P6-06a r2 15.6: the hand canvases at the end of worldgen/tests/data/marks/grids.txt
# ---------------------------------------------------------------------------

def _xy(t):
    a, b = t.split(",")
    return int(a), int(b)


def parse_canvases(path=None):
    """[{name, W, H, year, region, base (list of rgb per cell), rows, ring (set or None), ringcount, shown, pixel}] of
    the `canvas` blocks (format at the file's head)."""
    path = path or GRIDS
    out = []
    cur = None
    on = False
    with open(path, encoding="ascii") as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            tok = line.split()
            head, rest = tok[0], tok[1:]
            if head == "canvas":
                kv = _kv(rest[1:])
                W, H = int(kv["W"]), int(kv["H"])
                base = tuple(int(v) for v in kv["base"].split(","))
                cur = dict(name=rest[0], W=W, H=H, year=int(kv["year"]), region=[1] * (W * H), base=[base] * (W * H),
                           rows=[], ring=None, ringcount=None, shown=[], pixel=[])
                out.append(cur)
                on = True
                continue
            if not on:
                continue
            W = cur["W"]
            if head in ("sea", "colour"):
                x0, y0, x1, y1 = (int(v) for v in rest[0].split(","))
                for y in range(y0, y1 + 1):
                    for x in range(x0, x1 + 1):
                        if head == "sea":
                            cur["region"][y * W + x] = 0
                        else:
                            cur["base"][y * W + x] = tuple(int(v) for v in rest[1].split(","))
            elif head == "mark":
                kv = _kv(rest[1:])
                cur["rows"].append((int(rest[0]), int(kv["kind"]), int(kv.get("region", 1)), int(kv["x"]), int(kv["y"]),
                                    int(kv["radius"]), int(kv["year"]), int(rest[0]), 0))
            elif head == "ring":
                cur["ring"] = (cur["ring"] or set()) | set(_xy(t) for t in rest)
            elif head == "ringcount":
                cur["ringcount"] = int(rest[0])
            elif head == "shown":
                cur["shown"].append((_xy(rest[0]), int(rest[1])))
            elif head == "pixel":
                cur["pixel"].append((_xy(rest[0]), tuple(int(v) for v in rest[1].split(","))))
            else:
                fatal("grids.txt: unknown canvas line %s" % line)
    return out


def canvas_buffer(cv, k=1):
    """The canvas drawn by draw_land_marks at scale k over its base colours."""
    W, H = cv["W"], cv["H"]
    rgb = bytearray(3 * W * k * H * k)
    for c, col in enumerate(cv["base"]):
        y, x = divmod(c, W)
        for py in range(y * k, y * k + k):
            for px in range(x * k, x * k + k):
                o = (py * W * k + px) * 3
                rgb[o:o + 3] = bytes(col)
    draw_land_marks(rgb, W, H, k, cv["rows"], cv["region"], cv["year"])
    return rgb


def canvas_lines(canvases=None):
    """Golden lines of the 15.6 mark canvases: ring count and hash, shown ids hash, the drawing at scales 1 and 2."""
    L = []
    for cv in canvases or parse_canvases():
        ids, ring, _m = shown_land_marks(cv["rows"], cv["region"], cv["W"], cv["H"], cv["year"])
        L.append("canvas %s rings %d %s" % (cv["name"], sum(ring), sha(bytes(ring))))
        L.append("canvas %s shown %s" % (cv["name"], sha(" ".join(str(i) for i in ids).encode("ascii"))))
        L.append("canvas %s scale 1 %s" % (cv["name"], sha(canvas_buffer(cv, 1))))
        L.append("canvas %s scale 2 %s" % (cv["name"], sha(canvas_buffer(cv, 2))))
    return L


def canvas_selfcheck(canvases=None):
    """The hand values of the 15.6 canvases against this reference; a list of failures."""
    fails = []
    for cv in canvases or parse_canvases():
        W = cv["W"]
        ids, ring, _m = shown_land_marks(cv["rows"], cv["region"], W, cv["H"], cv["year"])
        got = set((c % W, c // W) for c, v in enumerate(ring) if v)
        if cv["ring"] is not None and got != cv["ring"]:
            fails.append("canvas %s ring: extra %s missing %s" % (cv["name"], sorted(got - cv["ring"]), sorted(cv["ring"] - got)))
        if cv["ringcount"] is not None and len(got) != cv["ringcount"]:
            fails.append("canvas %s ring count %d, hand %d" % (cv["name"], len(got), cv["ringcount"]))
        for (x, y), want in cv["shown"]:
            if ids[y * W + x] != want:
                fails.append("canvas %s shown %d,%d %d, hand %d" % (cv["name"], x, y, ids[y * W + x], want))
        buf = canvas_buffer(cv)
        for (x, y), want in cv["pixel"]:
            o = (y * W + x) * 3
            if tuple(buf[o:o + 3]) != want:
                fails.append("canvas %s pixel %d,%d %s, hand %s" % (cv["name"], x, y, tuple(buf[o:o + 3]), want))
    return fails


def settlement_glyph_radius():
    """15.2: r_s, the largest radius of any settlement glyph key of P4-04 5 (bases 1 to 5, declining or capital;
    the ruin bases 8 and 9)."""
    p4.use_rules("p4-05")
    r = 0
    for base in (1, 2, 3, 4, 5):
        for dec in (False, True):
            for cap in (False, True):
                r = max(r, p4.glyph(base, dec, cap)[0])
    for base in (8, 9):
        r = max(r, p4.glyph(base)[0])
    return r


BURIAL_CLEAR = None


def burial_clear():
    global BURIAL_CLEAR
    if BURIAL_CLEAR is None:
        BURIAL_CLEAR = settlement_glyph_radius() + 3 + 1
    return BURIAL_CLEAR


def burial_glyph_offset(tomb, settlement):
    """15.2: the centre at which a burial ground's tomb glyph is drawn."""
    C = burial_clear()
    dx, dy = tomb[0] - settlement[0], tomb[1] - settlement[1]
    d = max(abs(dx), abs(dy))
    if d >= C:
        return tomb
    if d == 0:
        return (settlement[0] - C, settlement[1] + C)

    def q(v):
        s = 1 if v > 0 else -1 if v < 0 else 0
        return s * ((abs(v) * C + d // 2) // d)
    return (settlement[0] + q(dx), settlement[1] + q(dy))


def site_groups(rows, year, battlefields=True, tombs=True):
    """15.1: rows (id, kind, x, y, origin_year, burial or None) of derived sites; returns [(seed, (cx, cy), members)]."""
    S = [r for r in sorted(rows) if r[4] <= year and ((r[1] == 11 and battlefields) or (r[1] in (12, 14) and tombs))]
    grouped = set()
    out = []
    for s in S:
        if s[0] in grouped:
            continue
        G = [t for t in S if t[0] not in grouped and max(abs(t[2] - s[2]), abs(t[3] - s[3])) <= SITE_GROUP_RADIUS]
        if len(G) >= SITE_GROUP_MIN:
            for t in G:
                grouped.add(t[0])
            cx = sum(t[2] for t in G) // len(G)
            cy = sum(t[3] for t in G) // len(G)
            out.append((s[0], (cx, cy), [t[0] for t in G]))
    return out


def group_glyph():
    """15.1 glyph 32: radius 4, body max(|dx|,|dy|) = 3 and |dx| = |dy| <= 2; outline P6-04 16.1's rule."""
    r = 4
    n = 2 * r + 1
    cells = [2 if (max(abs(i - r), abs(j - r)) == 3 or abs(i - r) == abs(j - r) <= 2) else 0 for j in range(n) for i in range(n)]
    out = list(cells)
    for j in range(n):
        for i in range(n):
            if cells[j * n + i]:
                continue
            for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if 0 <= i + a < n and 0 <= j + b < n and cells[(j + b) * n + i + a] == 2:
                    out[j * n + i] = 3
    return r, out


def glyph_rows(r, cells):
    n = 2 * r + 1
    return tuple("".join(".hFK"[cells[j * n + i]] for i in range(n)) for j in range(n))


def _stamp(rgb, width, height, k, cx, cy, r, cells, fill):
    W = width * k
    n = 2 * r + 1
    for j in range(n):
        for i in range(n):
            c = cells[j * n + i]
            if c == 0:
                continue
            x, y = cx + i - r, cy + j - r
            if not (0 <= x < width and 0 <= y < height):
                continue
            col = s4.MARKER_HALO if c == 1 else s4.MARKER_INK if c == 3 else fill
            for py in range(y * k, y * k + k):
                base = (py * W + x * k) * 3
                for px in range(k):
                    rgb[base + 3 * px:base + 3 * px + 3] = bytes(col)


def draw_site_markers_grouped(rgb, width, height, k, rows, year, battlefields=True, tombs=True, grouped=True):
    """P6-04 16.2 with 15.1 (groups first, ascending seed, then the free sites ascending id) and 15.2 (a burial ground's
    tomb at burial_glyph_offset). rows: (id, kind, x, y, origin_year, burial settlement cell or None)."""
    if not 1 <= k <= 16:
        raise DrawError("scale")
    if len(rgb) != 3 * width * k * height * k:
        raise DrawError("buffer size")
    groups = site_groups(rows, year, battlefields, tombs) if grouped else []
    member = set()
    gr, gcells = group_glyph()
    byid = {r[0]: r for r in rows}
    for seed, (cx, cy), members in groups:
        member.update(members)
        fill = s4.MARKER_BATTLE if any(byid[m][1] == 11 for m in members) else s4.MARKER_BARROW
        _stamp(rgb, width, height, k, cx, cy, gr, gcells, fill)
    tomb_cells = set()
    for sid, kind, x, y, oy, burial in sorted(rows):
        if kind not in s4.GLYPH_IDS or oy > year or sid in member:
            continue
        if kind == 13:
            if (x, y) in tomb_cells:
                continue
            tomb_cells.add((x, y))
        if kind == 11 and not battlefields:
            continue
        if kind in (12, 13, 14) and not tombs:
            continue
        gid = s4.GLYPH_IDS[kind]
        r, cells = s4.glyph(gid)
        if kind == 13 and burial is not None:
            x, y = burial_glyph_offset((x, y), burial)
        _stamp(rgb, width, height, k, x, y, r, cells, s4.FILL[gid])


# The land-mark canvas (20.2 item 7): 24 x 16 cells; region 1 at x < 12, region 2 at x >= 12, the bottom row the sea
# (region 0). Rows: (id, kind, region, x, y, radius, year, event, strength).
LM_W, LM_H = 24, 16
LM_REGION = [0 if y == LM_H - 1 else (1 if x < 12 else 2) for y in range(LM_H) for x in range(LM_W)]
LM_ROWS = ((1, 7, 1, 4, 4, 3, 100, 1, 0),      # a refuge under the battlefield and the ravaged land
           (2, 1, 1, 5, 5, 2, 200, 2, 0),      # a battlefield over the refuge (priority 1 before 7)
           (3, 6, 1, 6, 4, 1, 300, 3, 0),      # ravaged over both (priority 6)
           (4, 8, 2, 18, 6, 4, 0, 4, 0),       # an old corrupted mark at year 1600
           (5, 2, 2, 18, 14, 3, 100, 5, 0),    # a plague by the sea (the sea row untouched)
           (6, 6, 2, 12, 0, 0, 50, 6, 0),      # a region mark: hatching of region 2 where no point mark shows
           (7, 5, 1, 2, 12, 2, 1700, 7, 0),    # a ruin of year 1700 (absent before)
           (8, 3, 1, 9, 9, 2, 100, 8, 0),      # a famine under a sacked mark of larger id but higher priority
           (9, 4, 1, 10, 9, 2, 100, 9, 0))
LM_YEARS = (0, 100, 300, 1600, 1700)
LM_BASE = 64   # the buffer is filled with this grey before drawing


def lm_canvas(year, k=1, on=True, rows=LM_ROWS):
    rgb = bytearray([LM_BASE]) * (3 * LM_W * k * LM_H * k)
    draw_land_marks(rgb, LM_W, LM_H, k, rows, LM_REGION, year, on)
    return rgb


# The group canvas (20.2 item 7): 64 x 24 cells; rows (id, kind, x, y, origin_year, burial settlement cell or None).
GR_W, GR_H = 64, 24
GR_ROWS = (
    # A: six barrows within 6 cells: no group
    (1, 12, 2, 2, 0, None), (2, 12, 3, 3, 0, None), (3, 12, 4, 2, 0, None), (4, 14, 5, 4, 0, None), (5, 12, 6, 2, 0, None),
    (6, 12, 7, 3, 0, None),
    # B: seven with a battlefield: one group, battle fill; centre floor((14+15+16+17+18+19+21)/7, ...) = (17, 3)
    (7, 11, 14, 2, 0, None), (8, 12, 15, 3, 0, None), (9, 12, 16, 2, 0, None), (10, 14, 17, 4, 0, None),
    (11, 12, 18, 2, 0, None), (12, 12, 19, 3, 0, None), (13, 12, 21, 4, 0, None),
    # C: two overlapping candidates: s14 at x 30 gathers 30..36 (7 sites) first; s21 at 37..42 stays free with 5 more
    (14, 12, 30, 12, 0, None), (15, 12, 31, 12, 0, None), (16, 12, 32, 13, 0, None), (17, 12, 33, 12, 0, None),
    (18, 14, 34, 13, 0, None), (19, 12, 35, 12, 0, None), (20, 12, 36, 12, 0, None), (21, 12, 37, 12, 0, None),
    (22, 12, 38, 13, 0, None), (23, 12, 39, 12, 0, None), (24, 14, 40, 12, 0, None), (25, 12, 41, 13, 0, None),
    (26, 12, 42, 12, 0, None),
    # D: a burial ground (settlement at (54, 12)): tombs at d = 0, 1 and C - 1 and one at d = C; a later year
    (27, 13, 54, 12, 0, (54, 12)), (28, 13, 55, 13, 10, (54, 12)), (29, 13, 54, 21, 20, (54, 12)),
    (30, 13, 44, 2, 30, (54, 12)),
    # E: seven barrows of which one comes later (year 500): a group only from year 500
    (31, 12, 2, 18, 0, None), (32, 12, 3, 18, 0, None), (33, 12, 4, 19, 0, None), (34, 12, 5, 18, 0, None),
    (35, 12, 6, 19, 0, None), (36, 12, 7, 18, 0, None), (37, 12, 8, 20, 500, None))
GR_YEARS = (0, 100, 500)


def gr_canvas(year, k=1, battlefields=True, tombs=True, grouped=True):
    rgb = bytearray(3 * GR_W * k * GR_H * k)
    draw_site_markers_grouped(rgb, GR_W, GR_H, k, GR_ROWS, year, battlefields, tombs, grouped)
    return rgb


def sha(b):
    return hashlib.sha256(bytes(b)).hexdigest()


# ---------------------------------------------------------------------------
# Table hash (the `hash --detail` convention: sha256 of the u64 column count, then each value typed)
# ---------------------------------------------------------------------------

def table_hash(rows, ncols=9):
    h = hashlib.sha256(struct.pack("<Q", ncols))
    for r in rows:
        assert len(r) == ncols
        for v in r:
            h.update(b"\x01" + struct.pack("<q", v))
    return h.hexdigest()


# ---------------------------------------------------------------------------
# The hand-made grids (worldgen/tests/data/marks/grids.txt, 20.4)
# ---------------------------------------------------------------------------

def _kv(tokens):
    out = {}
    for tok in tokens:
        if "=" not in tok:
            raise ValueError("token without '=': %s" % tok)
        k, v = tok.split("=", 1)
        out[k] = v
    return out


def _opt(v):
    return None if v in (None, "-") else int(v)


def parse_grids(path=GRIDS):
    """[(name, World, tuning, expected rows or None, expected fatal or None)] in file order (format at the file's head)."""
    out = []
    cur = None
    with open(path, encoding="ascii") as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            tok = line.split()
            head, rest = tok[0], tok[1:]
            if head == "canvas":   # P6-06a r2 15.6: the drawing canvases close the file (parse_canvases)
                break
            if head == "grid":
                kv = _kv(rest[1:])
                w = World()
                w.N = int(kv["N"])
                w.E = int(kv["E"])
                w.has_history = True
                w.stages = ["elevation", "history", "routes", "sites", "marks"]
                w.region = [0] * (w.N * w.N)
                w.water = [0] * (w.N * w.N)
                tname = kv.get("tuning", "shipped")
                t = shipped_tuning() if tname == "shipped" else small_tuning()
                cur = [rest[0], w, t, [], None]
                out.append(cur)
                continue
            w = cur[1]
            N = w.N
            if head == "set":   # set <field>=<v> ...
                for k, v in _kv(rest).items():
                    cur[2] = dict(cur[2])
                    cur[2][k] = int(v)
            elif head == "region":
                rid = int(rest[0])
                kv = _kv(rest[1:])
                x0, y0, x1, y1 = (int(v) for v in kv["rect"].split(","))
                for y in range(y0, y1 + 1):
                    for x in range(x0, x1 + 1):
                        w.region[y * N + x] = rid
                sx, sy = (int(v) for v in kv["seed"].split(","))
                w.rseed[rid] = (sx, sy)
            elif head == "water":
                x0, y0, x1, y1 = (int(v) for v in rest[0].split(","))
                for y in range(y0, y1 + 1):
                    for x in range(x0, x1 + 1):
                        w.water[y * N + x] = 1
            elif head == "settlement":
                kv = _kv(rest[1:])
                cen = [int(v) for v in kv["census"].split(";")] if "census" in kv else []
                pop = int(kv.get("pop", "0"))
                w.settlements[int(rest[0])] = dict(x=int(kv["x"]), y=int(kv["y"]), ruined=_opt(kv.get("ruined")),
                                                   ruin_event=int(kv.get("ruin_event", "0")), peak=max(cen) if cen else pop)
            elif head == "site":
                kv = _kv(rest[1:])
                w.sites[int(rest[0])] = dict(kind=int(kv["kind"]), x=int(kv["x"]), y=int(kv["y"]), origin_year=int(kv["oy"]),
                                             origin_event=int(kv["oe"]), ended=_opt(kv.get("ended")))
            elif head == "mkind":
                w.might[int(rest[0])] = int(_kv(rest[1:])["might"])
            elif head == "monster":
                w.monster_kind[int(rest[0])] = int(_kv(rest[1:])["kind"])
            elif head == "god":
                w.god_camp[int(rest[0])] = int(_kv(rest[1:])["camp"])
            elif head == "artifact":
                w.artifact_god[int(rest[0])] = int(_kv(rest[1:])["god"])
            elif head == "holding":
                kv = _kv(rest)
                w.holdings.append(dict(artifact=int(kv["a"]), seq=int(kv["seq"]), **{"from": int(kv["from"])},
                                       to=_opt(kv["to"]), state=int(kv["state"]), x=int(kv["x"]), y=int(kv["y"]),
                                       event=int(kv["event"])))
            elif head == "battlefield":
                kv = _kv(rest[1:])
                w.battlefield[int(rest[0])] = (int(kv["x"]), int(kv["y"]))
            elif head == "event":
                eid = int(rest[0])
                kv = {}
                parts = []
                for tk in rest[1:]:
                    k, v = tk.split("=", 1)
                    if k == "p":   # p=<role>:<entity type>:<id>, in seq order
                        r, et, ent = v.split(":")
                        parts.append((len(parts) + 1, r, int(et), int(ent)))
                    else:
                        kv[k] = v
                y = int(kv["year"])
                e = Event(eid, y, int(kv.get("end", str(y))), int(kv["kind"]), int(kv.get("region", "0")),
                          int(kv.get("settlement", "0")))
                e.parts = parts
                for k, v in kv.items():
                    if k.startswith("v."):
                        e.values[k[2:]] = int(v)
                if "causes" in kv:
                    e.causes = sorted(int(c) for c in kv["causes"].split(";"))
                w.events[eid] = e
            elif head == "expect":   # expect <id> <kind> <region> <x> <y> <radius> <year> <event> <strength>
                cur[3].append(tuple(int(v) for v in rest))
            elif head == "fatal":
                cur[4] = " ".join(rest)
            else:
                raise ValueError("unknown grid line: %s" % line)
    return [tuple(g) for g in out]


def grid_result(w, t):
    """(rows, fatal message or None)."""
    try:
        return rows_of(intents(w, t)), None
    except Fatal as f:
        return [], str(f)


P606A_GRIDS = ("raid-dead", "refuge-years", "stack")   # P6-06a 9: in the P6-06a golden, not in P6-05's


def grid_lines(grids=None, p606a=False):
    L = []
    for name, w, t, _exp, _fat in grids or parse_grids():
        if (name in P606A_GRIDS) != p606a:
            continue
        rows, fat = grid_result(w, t)
        if fat:
            L.append("grid %s fatal %s" % (name, fat))
            continue
        for r in rows:
            L.append("grid %s row %s source %d" % (name, " ".join(str(v) for v in r), source_of_row(w, r)))
        L += ["grid %s report %s" % (name, ln) for ln in land_mark_lines(w, rows, t)[1:]]
        L.append("grid %s table %s" % (name, table_hash(rows)))
    return L


def corruptions(w, rows):
    """20.2 item 5: (name, rows, stages) copies, each refused by one of L0 to L5."""
    out = []
    if not rows:
        return out
    R = [list(r) for r in rows]

    def mod(i, col, v):
        c = [list(r) for r in R]
        c[i][col] = v
        return [tuple(r) for r in c]
    out.append(("L0-no-marks", rows, [s for s in w.stages if s != "marks"]))
    out.append(("L1-gap", [tuple(r) for r in R[:-1]] + [tuple([R[-1][0] + 1] + R[-1][1:])], None))
    out.append(("L2-kind", mod(0, 1, 9), None))
    out.append(("L2-radius", mod(0, 5, MARK_RADIUS_MAX + 1), None))
    out.append(("L2-strength", mod(0, 8, -1), None))
    out.append(("L2-x", mod(0, 3, w.N), None))
    out.append(("L2-region", mod(0, 2, max(w.rseed) + 1), None))
    out.append(("L3-event", mod(0, 7, max(w.events) + 1), None))
    out.append(("L3-year", mod(0, 6, R[0][6] + 1), None))
    for i, r in enumerate(R):   # a mark kind with a disallowed event: a battlefield's kind as plague
        if r[1] == 1:
            out.append(("L3-kind", mod(i, 1, 2), None))
            break
    for i, r in enumerate(R):   # a point mark of radius 0
        if r[5] > 0:
            out.append(("L4-radius0", mod(i, 5, 0), None))
            break
    for i, r in enumerate(R):   # a region mark moved off its seed
        if r[5] == 0:
            out.append(("L4-seed", mod(i, 3, (r[3] + 1) % w.N), None))
            break
    for i, r in enumerate(R):   # a wrong radius (still in range)
        if 1 <= r[5] < MARK_RADIUS_MAX:
            out.append(("L5-radius", mod(i, 5, r[5] + 1), None))
            break
    out.append(("L5-strength", mod(0, 8, R[0][8] + 1), None))
    out.append(("L5-missing", [tuple([k + 1] + list(r[1:])) for k, r in enumerate(R[1:])], None))
    for i in range(len(R) - 1):   # two rows swapped (ids kept)
        if (R[i][1:] != R[i + 1][1:]):
            c = [list(r) for r in R]
            c[i][1:], c[i + 1][1:] = c[i + 1][1:], c[i][1:]
            out.append(("L5-swap", [tuple(r) for r in c], None))
            break
    return out


def reader_lines(grids=None, p606a=False):
    L = []
    for name, w, t, _exp, _fat in grids or parse_grids():
        if (name in P606A_GRIDS) != p606a:
            continue
        rows, fat = grid_result(w, t)
        if fat:
            continue
        for cname, rs, stages in corruptions(w, rows):
            ww = w
            if stages is not None:
                ww = World()
                ww.__dict__.update(w.__dict__)
                ww.stages = stages
            L.append("reader %s %s %s" % (name, cname, land_mark_tables_problem(ww, rs, t)))
        ww = World()
        ww.__dict__.update(w.__dict__)
        ww.has_history = False
        L.append("reader %s L0-no-history %s" % (name, land_mark_tables_problem(ww, rows, t)))
    return L


# ---------------------------------------------------------------------------
# Golden vectors
# ---------------------------------------------------------------------------

ISQRT_VECTORS = (0, 1, 2, 3, 4, 8, 9, 15, 16, 24, 25, 99, 100, 10 ** 12, 1 << 62, (1 << 62) + 1, (1 << 63) - 1)


def radius_vectors(t, tag):
    L = []
    for g in GROUPS:
        b, u, mx = t[g + "_base"], t[g + "_unit"], t[g + "_max"]
        # s at 0, 1, unit - 1, unit, the first s that reaches the cap and the one below it, 10^9
        need = (mx - b) ** 2 * u   # the smallest s with base + isqrt(s div unit) >= max
        for s in sorted({0, 1, max(0, u - 1), u, max(0, need - 1), need, 10 ** 9}):
            L.append("radius %s %s %d %d" % (tag, g, s, rad(t, g, s)))
    return L


ORDER_INTENTS = ((7, 8, 3), (7, 8, 1), (5, 5, 9), (5, 5, 2), (7, 2, 0), (3, 1, 0), (7, 8, 2), (5, 1, 0))


def order_lines():
    """5: (event, kind, key) triples sorted, numbered."""
    return ["order %d %d %d %d" % ((i + 1,) + k) for i, k in enumerate(sorted(ORDER_INTENTS))]


def data_lines():
    L = []
    t = shipped_tuning()
    L.append("data shipped %s" % ("ok" if not tuning_messages(t) else "; ".join(tuning_messages(t))))
    L.append("data small %s" % ("ok" if not tuning_messages(small_tuning()) else "; ".join(tuning_messages(small_tuning()))))
    for g in GROUPS:
        L.append("data radii %s %s" % (g, marks_radii(dict(t, **{g + "_base": t[g + "_max"] + 1}))))
    L.append("data radii blight12 %s" % marks_radii(dict(t, blight_radius_1=51)))
    L.append("data radii blight23 %s" % marks_radii(dict(t, blight_radius_2=81)))
    allbad = dict(t)
    for g in GROUPS:
        allbad[g + "_base"] = 64
        allbad[g + "_max"] = 1
    allbad.update(blight_radius_1=100, blight_radius_2=90, blight_radius_3=80)
    L.append("data radii all %s" % marks_radii(allbad))
    for name, lo, hi, _v in FIELDS:
        L.append("data bound %s %s" % (name, tuning_messages(dict(t, **{name: hi + 1}))[0]))
        L.append("data bound %s %s" % (name, tuning_messages(dict(t, **{name: lo - 1}))[0]))
    return L


def vector_lines():
    L = ["isqrt %d %d" % (n, isqrt(n)) for n in ISQRT_VECTORS]
    L += radius_vectors(shipped_tuning(), "shipped") + radius_vectors(small_tuning(), "small")
    L += ["blight %s %d %d" % (tag, s, blight_radius(tt, s, 0)) for tag, tt in (("shipped", shipped_tuning()), ("small", small_tuning()))
          for s in (1, 2, 3)]
    # 6: the worked example
    t = shipped_tuning()
    L.append("example battle 1000 %d" % rad(t, "battle", 380 + 620))
    L.append("example battle 9000 %d" % rad(t, "battle", 9000))
    L.append("example blight 2 %d" % blight_radius(t, 2, 0))
    L += order_lines()
    return L


def drawing_lines():
    L = ["glyph 32 radius %d" % group_glyph()[0]]
    r, cells = group_glyph()
    L += ["glyph 32 row %s" % row for row in glyph_rows(r, cells)]
    L.append("glyph 32 counts %d %d %d" % (cells.count(1), cells.count(2), cells.count(3)))
    L.append("burial r_s %d clear %d" % (settlement_glyph_radius(), burial_clear()))
    C = burial_clear()
    for tomb in ((50, 50), (51, 50), (50, 51), (51, 51), (50 + C - 1, 50), (50 - C + 1, 50 + 2), (50 + C, 50), (50 + C, 50 + C),
                 (53, 47), (49, 52)):
        L.append("burial %d %d %d %d" % (tomb + burial_glyph_offset(tomb, (50, 50))))
    for y in LM_YEARS:
        L.append("landmarks canvas %d scale 1 %s" % (y, sha(lm_canvas(y))))
    L.append("landmarks canvas 1600 scale 3 %s" % sha(lm_canvas(1600, 3)))
    L.append("landmarks canvas 1600 off %s" % sha(lm_canvas(1600, 1, False)))
    for x, y in ((5, 5), (4, 4), (6, 4), (3, 4), (18, 6), (18, 14), (18, 15), (13, 3), (14, 3), (9, 9), (2, 12), (0, 0)):
        for year in (100, 1600, 1700):
            m = shown_mark(LM_ROWS, x, y, LM_REGION, LM_W, year)
            L.append("landmarks shown %d %d %d %s" % (x, y, year, "-" if m is None else "m%d" % m[0]))
    for y in GR_YEARS:
        for seed, (cx, cy), members in site_groups(GR_ROWS, y):
            L.append("groups %d seed %d centre %d %d members %s" % (y, seed, cx, cy, ",".join(str(m) for m in members)))
        L.append("groups canvas %d scale 1 %s" % (y, sha(gr_canvas(y))))
    L.append("groups canvas 500 scale 2 %s" % sha(gr_canvas(500, 2)))
    L.append("groups canvas 500 nobattlefields %s" % sha(gr_canvas(500, 1, False, True)))
    L.append("groups canvas 500 notombs %s" % sha(gr_canvas(500, 1, True, False)))
    L.append("groups canvas 500 ungrouped %s" % sha(gr_canvas(500, 1, True, True, False)))
    return L


def world_lines(name, path, tname):
    t = tuning_for(tname)
    w = load_world(path)
    if "marks" not in w.stages:
        w.stages = list(w.stages) + ["marks"]
    _ints, rows = derive(w, t)
    p = land_mark_tables_problem(w, rows, t)
    if p:
        fatal("%s: the reference's own rows fail its reader: %s" % (name, p))
    out = ["case %s rows %d" % (name, len(rows)), "case %s table land_mark %s" % (name, table_hash(rows))]
    out += ["case %s %s" % (name, ln) for ln in land_mark_lines(w, rows, t)[1:]]
    return out


def golden_text(inputs=INPUTS):
    L = ["# P6-05 land marks: golden vectors (docs/specs/p6-05-land-marks.md r1, 21).",
         "# Written by worldgen/tests/reference/p6_05_land_marks_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.46.0 input worlds (the stage reads only rows that exist at 0.46.0 and changes none,",
         "# so a 0.46.0 world is its exact input), generated by `p6_05_land_marks_reference.py inputs`; tuning: the spec's",
         "# shipped values of 8 and the marks-small values (worldgen/tests/data/marks/derive/marks.toml).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant mark_radius_max %d" % MARK_RADIUS_MAX,
         "constant old_ruin_years %d" % OLD_RUIN_YEARS, "constant site_group_radius %d" % SITE_GROUP_RADIUS,
         "constant site_group_min %d" % SITE_GROUP_MIN, "constant site_group_glyph %d" % SITE_GROUP_GLYPH,
         "constant burial_clear %d" % burial_clear()]
    L += ["code kind %d %s" % kv for kv in sorted(KIND_WORDS.items())]
    L += ["code source %d %s %d" % (s, SOURCE_WORDS[s], SOURCE_KIND[s]) for s in sorted(SOURCE_WORDS)]
    L += ["code colour %d %d %d %d" % ((k,) + MARK_COLOUR[k]) for k in sorted(MARK_COLOUR)]
    L.append("code priority %s" % " ".join(str(k) for k in PRIORITY))
    L += ["field %s %d %d %d" % f for f in FIELDS]
    L += ["small %s %d" % (n, small_tuning()[n]) for n in FIELD_NAMES]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += ["report_key %s" % k for k in REPORT_KEYS]
    L += data_lines() + vector_lines() + drawing_lines()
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
# Input worlds (0.46.0) and the identity golden
# ---------------------------------------------------------------------------

def root_of(name):
    if name == "shipped":
        return os.path.join(REPO, "game", "data")
    return os.path.join(OUT, "roots", name)


def make_roots():
    r3.OUT = OUT
    for name in ("roads-small", "roads-sea"):
        r3.make_root(name)
    dst = root_of("sites-small")   # the sites-small world (P6-04 23.4): roads-small with the sites fixture tuning
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(root_of("roads-small"), dst)
    shutil.copyfile(SITES_FIXTURE, os.path.join(dst, "derive", "sites.toml"))


def cmd_inputs(argv):
    cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_046
    out = argv[argv.index("--out") + 1] if "--out" in argv else INPUTS
    jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else 6
    os.makedirs(out, exist_ok=True)
    make_roots()
    cases = [(n, root, s, z) for n, _t, root, s, z in GOLDEN_CASES] + list(EXTRA_INPUTS) + \
        [(n, root, s, z) for n, root, s, z in IDENTITY_CASES]
    todo = []
    for name, root, seed, size in cases:
        p = os.path.join(out, name + ".db")
        if not os.path.exists(p) and p not in [x[0] for x in todo]:
            todo.append((p, [cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data", root_of(root), "--out", p]))
    todo.sort(key=lambda x: "2048" not in x[0])   # the large ones first
    running = []
    bad = 0
    while todo or running:
        while todo and len(running) < jobs:
            p, cmd = todo.pop(0)
            running.append((p, subprocess.Popen(cmd, stdout=subprocess.DEVNULL)))
        p, proc = running.pop(0)
        if proc.wait() != 0:
            print("generate failed: %s" % p)
            bad += 1
    return 1 if bad else 0


def detail_lines(path, cli=CLI_046):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    return [ln for ln in r.stdout.splitlines()
            if not (ln.startswith("file ") or ln.startswith("table meta ") or ln.startswith("schema "))]


def identity_text(inputs=INPUTS, cli=CLI_046):
    L = ["# P6-05 identity golden (docs/specs/p6-05-land-marks.md 21, invariant 5, target LM2).",
         "# Recorded from generator 0.46.0 (schema 23) before the P6-05 change, with worldgen-cli 0.46.0",
         "# linux-gcc-release, from the input worlds of `p6_05_land_marks_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# then `hash --db <world> --detail` without the lines that move by design at 0.47.0: `file`, `schema` and",
         "# `table meta`. A 0.47.0 world gives these lines once its new table's line (`table land_mark`) is left out.",
         "# Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history --level",
         "# <level>`> (R-15: the history reports compared without their generator_version line). Never re-recorded",
         "# from a later generator."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        path = os.path.join(inputs, name + ".db")
        for ln in detail_lines(path, cli):
            L.append("%s %s" % (name, ln))
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True)
            txt = b"\n".join(x for x in r.stdout.split(b"\n") if b"generator_version" not in x)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(txt).hexdigest()))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world, dump
# ---------------------------------------------------------------------------

def world_version(path):
    c = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        r = c.execute("SELECT value FROM meta WHERE key = 'generator_version'").fetchone()
    finally:
        c.close()
    return tuple(int(x) for x in r[0].split(".")) if r else (0, 0, 0)


def check_world(path, tname, cli=None, version=None):
    """version: the rules to replay with; by default the world's own (0.50.0 or later: P6-06a). A world without the
    `marks` stage (an input world) is checked with the rules in force."""
    if version is not None:
        use_050(version >= (0, 50, 0))
    else:
        v = world_version(path)
        if v >= (0, 47, 0):
            use_050(v >= (0, 50, 0))
    t = tuning_for(tname)
    names = set(f[0] for f in FIELDS)   # under the 0.47.0 rules a 0.50.0 data root's raid fields are not read
    t = {k: v for k, v in t.items() if k in names}
    w = load_world(path)
    bad = []
    ran = "marks" in w.stages
    if ran:
        mt = tuning_from_meta(w)
        if mt is None:
            bad.append("meta: a marks.<field> key is missing or not canonical")
        elif mt != t:
            bad.append("meta tuning differs from --tuning %s: %s" % (tname, sorted((k, mt[k], t[k]) for k in t if mt[k] != t[k])[:4]))
    else:
        w.stages = list(w.stages) + ["marks"]
    try:
        _ints, rows = derive(w, t)
    except Fatal as f:
        print("fatal: %s" % f)
        return 1
    if ran:
        st = w.stored or []
        for a, b in zip(st, rows):
            if tuple(a) != tuple(b):
                bad.append("land_mark differs: stored %s / reference %s" % (a, b))
                break
        if len(st) != len(rows):
            bad.append("land_mark: %d stored rows, %d by the reference" % (len(st), len(rows)))
        p = land_mark_tables_problem(w, st, tuning_from_meta(w) or t)
        if p:
            bad.append("reader: " + p)
    bad += invariants(w, t, rows)
    if cli:
        r = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True)
        txt = r.stdout.splitlines()
        want = land_mark_lines(w, rows, t)
        if ran and (not txt or txt[0] not in (REPORT_HEADER, "# worldgen report v7", "# worldgen report v8",
                                              "# worldgen report v9")):
            bad.append("report header %r" % (txt[0] if txt else ""))
        if "[land_marks]" not in txt:
            if ran:
                bad.append("report has no [land_marks]")
        else:
            k = txt.index("[land_marks]")
            got = txt[k:k + len(want)]
            if got != want:
                bad.append("report [land_marks] differs: %s" % [x for x in zip(got, want) if x[0] != x[1]][:3])
    for b in bad[:40]:
        print(b)
    kinds = [sum(1 for r in rows if r[1] == k) for k in range(1, 9)]
    print("%s: %d marks, by kind %s, %d differences" % (path, len(rows), "/".join(str(k) for k in kinds), len(bad)))
    return 1 if bad else 0


def dump(path, tname):
    t = tuning_for(tname)
    w = load_world(path)
    if "marks" not in w.stages:
        w.stages = list(w.stages) + ["marks"]
    ints, rows = derive(w, t)
    for m, r in zip(ints, rows):
        print("mark %s source M%d %s key %d" % (" ".join(str(v) for v in r), m.source, SOURCE_WORDS[m.source], m.key))
    for ln in land_mark_lines(w, rows, t):
        print(ln)
    return 0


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
    ok(tuning_messages(t) == [], "shipped values pass 8")
    ok(tuning_messages(small_tuning()) == [], "marks-small values pass 8")
    nf = 35 if V050 else 32   # P6-06a 3.2: 35 fields and 35 meta keys
    ok(len(FIELDS) == nf and len(META_KEYS) == nf, "%d fields (R-13)" % nf)
    if V050:   # P6-06a 3.3: the example radii
        ok([rad(t, "raid", d) for d in (15, 30, 54, 90, 165, 304, 1007, 484, 483)] == [2, 3, 4, 5, 7, 9, 12, 12, 11],
           "3.3 raid radii")
        ok([rad(t, "refuge", y) for y in (222, 426, 825, 1445, 2224, 2579)] == [8, 10, 11, 13, 15, 16], "3.3 refuge radii")
        ok(rad(t, "ravage", 7000) == 10, "3.4: 7,000 might gives 10 of 12")
        ok(marks_radii(dict(t, raid_base=13)) == "raid_base 13 is above raid_max 12", "3.2 marks_radii raid")
        # P6-06a r2 15.1, 15.6: the hand canvases, and shown_land_marks against the cell-by-cell shown_mark
        for f in canvas_selfcheck():
            ok(False, f)
        for year in LM_YEARS:
            ids, _r, _m = shown_land_marks(LM_ROWS, LM_REGION, LM_W, LM_H, year)
            slow = [0] * (LM_W * LM_H)
            for c in range(LM_W * LM_H):
                m = shown_mark(LM_ROWS, c % LM_W, c // LM_W, LM_REGION, LM_W, year)
                slow[c] = 0 if m is None else m[0]
            ok(ids == slow, "15.1 shown_land_marks is shown_mark on the LM canvas at %d" % year)
    ok(tuning_of_root(DATA_DIR) == small_tuning(), "the fixture file holds the marks-small values")
    # 6: the worked example
    ok(rad(t, "battle", 1000) == 5 and rad(t, "battle", 9000) == 12 and t["blight_radius_2"] == 50, "6 worked example")
    ok(rad(t, "ruin", 200) == 4 and rad(t, "ruin", 5000) == 12, "8 ruin examples")
    ok(rad(t, "ravage", 200) == 3 and rad(t, "horror", 7000) == 12 and rad(t, "refuge", 100) == 8, "8 examples")
    ok(isqrt((1 << 63) - 1) == 3037000499 and isqrt(1 << 62) == 1 << 31, "isqrt at the top")
    # 15.1 glyph 32 and 15.2
    ok(burial_clear() == settlement_glyph_radius() + 4, "BURIAL_CLEAR")
    for tomb in ((50, 50), (51, 50), (53, 47)):
        g = burial_glyph_offset(tomb, (50, 50))
        ok(max(abs(g[0] - 50), abs(g[1] - 50)) >= burial_clear(), "15.2 the glyph is clear of the plate for %s" % (tomb,))
    # scale 3 of the land-mark canvas = scale 1 scaled
    ok(bytes(lm_canvas(1600, 3)) == s4.upscale(bytes(lm_canvas(1600)), LM_W, LM_H, 3), "14.1 scale 3 = scale 1 scaled")
    ok(bytes(lm_canvas(1600, 1, False)) == bytes([LM_BASE]) * (3 * LM_W * LM_H), "14.1 off draws nothing")
    ok(bytes(gr_canvas(500, 2)) == s4.upscale(bytes(gr_canvas(500)), GR_W, GR_H, 2), "15.1 scale 2 = scale 1 scaled")
    for y in GR_YEARS:   # invariant 7
        seen = set()
        for seed, _c, members in site_groups(GR_ROWS, y):
            byid = {r[0]: r for r in GR_ROWS}
            ok(len(members) >= SITE_GROUP_MIN, "7: group of %d has %d members" % (seed, len(members)))
            ok(not (seen & set(members)), "7: a site in two groups")
            seen |= set(members)
            ok(all(max(abs(byid[m][2] - byid[seed][2]), abs(byid[m][3] - byid[seed][3])) <= SITE_GROUP_RADIUS for m in members),
               "7: a member beyond the radius")
    # the grids: hand values, the reader on its own rows, the corruptions refused, the invariants
    grids = parse_grids()
    for name, w, tt, exp, fat in grids:
        rows, got_fat = grid_result(w, tt)
        if fat is not None:
            ok(got_fat == fat, "grid %s fatal %r, expected %r" % (name, got_fat, fat))
            continue
        ok(got_fat is None, "grid %s: %s" % (name, got_fat))
        if exp and V050:   # the hand values of grids.txt are those of the rules in force (0.50.0)
            ok(rows == exp, "grid %s rows differ from the hand values: %s" % (name, [(a, b) for a, b in zip(rows, exp) if a != b][:3] or
                                                                            (len(rows), len(exp))))
        ok(land_mark_tables_problem(w, rows, tt) is None, "grid %s passes the reader: %s" % (name, land_mark_tables_problem(w, rows, tt)))
        for cname, rs, stages in corruptions(w, rows):
            ww = w
            if stages is not None:
                ww = World()
                ww.__dict__.update(w.__dict__)
                ww.stages = stages
            ok(land_mark_tables_problem(ww, rs, tt) is not None, "grid %s corruption %s refused" % (name, cname))
        hb = invariants(w, tt, rows)
        ok(not hb, "grid %s invariants: %s" % (name, hb[:2]))
    # the input worlds: invariants 1 to 4 on the reference's own rows, and their statistics
    stats = []
    for name in sorted(os.listdir(inputs)) if os.path.isdir(inputs) else []:
        if not name.endswith(".db") or not (name.startswith("shipped-") or name.startswith("marks-small-")):
            continue
        tname = "small" if name.startswith("marks-small") else "shipped"
        tt = tuning_for(tname)
        w = load_world(os.path.join(inputs, name))
        ok(w.E == max_phase_end(os.path.join(inputs, name)) + 1, "%s: E (meta history_end_year) is one past the last phase's end" % name)
        w.stages = list(w.stages) + ["marks"]
        try:
            _i, rows = derive(w, tt)
        except Fatal as f:
            ok(False, "%s fatal: %s" % (name, f))
            continue
        hb = invariants(w, tt, rows)
        ok(not hb, "%s invariants: %s" % (name, hb[:3]))
        for cname, rs, stages in corruptions(w, rows):
            if stages is None:
                ok(land_mark_tables_problem(w, rs, tt) is not None, "%s corruption %s refused" % (name, cname))
        stats.append((name, w, rows, land_mark_lines(w, rows, tt)))
    for name, w, rows, lines in stats:
        print("%s: %s" % (name, " | ".join(lines[1:])))
    for size in ("512", "1024", "2048"):
        st = [(n, l) for n, _w, _r, l in stats if n.startswith("shipped-") and n.endswith("-%s.db" % size)]
        if not st:
            continue
        kinds = [[int(v) for v in l[2].split(" = ")[1].split("/")] for _n, l in st]
        cov = [int(l[12].split(" = ")[1]) for _n, l in st]
        print("shipped at %s, %d worlds: marks by kind median %s, worlds with each kind %s, covered_land_permille median %s max %d" % (
            size, len(st), "/".join(str(median([k[i] for k in kinds])) for i in range(8)),
            "/".join(str(sum(1 for k in kinds if k[i])) for i in range(8)), median(cov), max(cov)))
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
    # P6-06a: the 0.50.0 rules unless --version 0.47.0 (P6-05's, which reproduce the golden of before P6-06a);
    # check-world and dump read the world's version
    use_050("--version" not in argv or argv[argv.index("--version") + 1] >= "0.50.0")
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
        sys.stdout.write("\n".join(data_lines() + vector_lines() + drawing_lines() + grid_lines() + reader_lines()) + "\n")
        return 0
    if cmd == "identity":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_046
        with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
            f.write(identity_text(inputs, cli))
        return 0
    if cmd == "inputs":
        return cmd_inputs(argv[1:])
    if cmd == "fixture-tuning":
        os.makedirs(os.path.join(DATA_DIR, "derive"), exist_ok=True)
        with open(os.path.join(DATA_DIR, "derive", "marks.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write(tuning_text(small_tuning(), "# P6-05 20.4: the marks-small values of derive.marks (small maxima so that "
                                                "the caps are reached, raid_min_dead 50, others shipped)."))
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
