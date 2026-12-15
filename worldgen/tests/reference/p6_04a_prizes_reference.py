#!/usr/bin/env python3
"""The test writer's independent reference for P6-04a, dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1, with the
lead's rulings L-P1 to L-P5: generator 0.48.0, schema 25, world report v7, stream 165 `derive.sites.prize`, den site
kind 16, glyph 33). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py vectors
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py inputs [--cli PATH] [--out DIR] [--jobs N]
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py identity [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py fixture-tuning
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py check-world DB [--tuning shipped|small|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py dump DB [--tuning shipped|small|DIR]
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py selfcheck [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py census [--inputs DIR] [--pattern shipped-%d-1024] [--seeds 0-19]

Round 2 (lead rulings of 2026-12-15, ~/.cache/the-unmapped/out/p6-04a/r2-rulings.md): L-P11 neighbouring lairs
(`lure_neighbours`, a lair in a region that shares a `region_border` row with the relic's), L-P10 the floor item
(`floor_item`, meta `prizes.floor_applied`, report line `floor_item`), the 36 `prizes.*` meta keys, the reader check
on `prizes.floor_applied`, and the shipped values after the calibration with the rulings' five differences.

What it holds (section numbers of the spec):
  - the tuning `derive.prizes` (10) and its loader messages;
  - qualifying, laid and loose artifacts (4.1), groups (4.2), the lair rule (4.3), fallen temples (4.4), dens and their
    placement on P6-04's final taken mask with stream 163 (5), the tenant rule T1 to T4 (6), goals and the prize rows of
    artifacts and hoards (7), the lesser prizes of sources 1 to 15 (8), levels (9), the meta key `sites.den_fallbacks`
    (12.3), the `[derived_sites]` lines of world report v7 (15), glyph 33 (16), invariants 3 to 7 (17);
  - P6-04's rules (5 to 8.3 of P6-04 r4) are imported from p6_04_sites_reference.py unchanged: this stage adds rows only;
  - the hand-made grids of worldgen/tests/data/prizes/grids.txt and their `expect` lines (hand-worked);
  - `check-world DB`: on a 0.47.0 world (no prizes) it replays P6-04 (and requires the stored P6-04 rows to equal the
    replay), computes this stage's rows and checks its own invariants; on a 0.48.0 world it compares every stored row
    of `derived_site`, `site_layout`, `dungeon`, `event_site` and `dungeon_prize` and the meta key with the recomputation.
    History is never changed by this stage (invariant 1), so a 0.47.0 world is its exact input.
Readings where the spec is open are PR-T1 to PR-Tn in docs/reviews/p6-04a-tests-notes.md (marked `T-n` below).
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
import p3_names_reference as nr  # noqa: E402
import p6_04_sites_reference as s4  # noqa: E402

VERSION = "0.48.0"                           # L-P1
SCHEMA = 25
REPORT_HEADER = "# worldgen report v7"
STREAM_PRIZE = "derive.sites.prize"
STREAM_PRIZE_NUMBER, STREAM_COUNT = 165, 165
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-04a-prizes.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-04a-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "prizes")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
SITES_FIXTURE = os.path.join(REPO, "worldgen", "tests", "data", "sites", "derive", "sites.toml")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-04a", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_047 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-05", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

# 12.2: codes
SITE_DEN, GLYPH_DEN = 16, 33
MARKER_DEN = (139, 90, 43)
INHABITANT_WORDS = {**s4.INHABITANT_WORDS, 6: "beasts", 7: "drawn"}
GOAL_WORDS = {**s4.GOAL_WORDS, 5: "item", 6: "cache"}
LINK_CARRIED = 4
PRIZE_ARTIFACT, PRIZE_HOARD, PRIZE_ITEM, PRIZE_CACHE = 1, 2, 3, 4
PRIZE_WORDS = {1: "artifact", 2: "hoard", 3: "item", 4: "cache"}
LAID, CARRIED, DENNED = 1, 2, 3
CLASS_WORDS = {1: "arms", 2: "armour", 3: "regalia", 4: "relic", 5: "staff"}
QUALITY_WORDS = {0: "", 1: "fine", 2: "rare", 3: "masterwork"}
CACHE_WORDS = {1: "coin", 2: "jewels", 3: "plate", 4: "ore", 5: "offerings"}
SOURCE_WORDS = {1: "town", 2: "order_arms", 3: "tower_staff", 4: "temple_relic", 5: "smithwork", 6: "leavings",
                7: "spoils", 8: "ore", 9: "mine_smith", 10: "offerings", 11: "sanctum_relic", 12: "grave_goods",
                13: "regalia", 14: "caster_staff", 15: "barrow_arms"}
META_DEN = "sites.den_fallbacks"
META_FLOOR_APPLIED = "prizes.floor_applied"   # L-P10
# L-P9 and round 2: every derive.prizes field is a `prizes.<field>` meta key, and `prizes.floor_applied`: 36 keys
META_PRIZES = tuple("prizes." + f for f in ("lure_cells", "lure_neighbours", "den_max_cells", "den_menace_min",
                    "ended_temple_relics", "lesser_max", "cache_sacked", "cache_overrun", "cache_plague", "cache_famine",
                    "cache_left", "cache_fled", "order_arms", "tower_staff", "temple_relic", "smithwork", "leavings",
                    "spoils", "ore", "ore_lost", "mine_smith", "offerings", "sanctum_relic", "grave_goods", "regalia",
                    "caster_staff", "barrow_arms", "town_worth_permille", "leavings_worth_permille", "ore_worth_per_level",
                    "offerings_worth", "grave_worth_permille", "worth_max", "long_reign_years", "floor_item")) + \
    (META_FLOOR_APPLIED,)
ITEM_SOURCES = (2, 3, 4, 5, 7, 9, 11, 13, 14, 15)   # 8.2: the sources whose prize is an item (kind 3)
FIGURE_HOLDER = 6   # P5-11: holder_type 6 is a figure (states 2 and 5)
EV_RAID, EV_SLAIN_BY_HERO, EV_HERO_SLAIN, EV_DEEPENED, EV_ADOPTED, EV_FELL = 48, 88, 89, 93, 107, 86

# 10: (field, lo, hi, shipped), in file order. Shipped: the calibrated values of efdb44b9 with round 2's five
# differences (lure_cells 192, lure_neighbours 1 new after lure_cells, ore 500, ore_lost 900, floor_item 1 new last).
FIELDS = (
    ("lure_cells", 0, 256, 192),
    ("lure_neighbours", 0, 1, 1),          # L-P11
    ("den_max_cells", 1, 64, 8),
    ("den_menace_min", 0, 1000, 10),
    ("ended_temple_relics", 0, 1, 1),
    ("lesser_max", 0, 4, 3),
    ("cache_sacked", 0, 1000, 500),
    ("cache_overrun", 0, 1000, 800),
    ("cache_plague", 0, 1000, 800),
    ("cache_famine", 0, 1000, 550),
    ("cache_left", 0, 1000, 350),
    ("cache_fled", 0, 1000, 650),
    ("order_arms", 0, 1000, 900),
    ("tower_staff", 0, 1000, 1000),
    ("temple_relic", 0, 1000, 1000),
    ("smithwork", 0, 1000, 1000),
    ("leavings", 0, 1000, 800),
    ("spoils", 0, 1000, 1000),
    ("ore", 0, 1000, 500),
    ("ore_lost", 0, 1000, 900),
    ("mine_smith", 0, 1000, 1000),
    ("offerings", 0, 1000, 200),
    ("sanctum_relic", 0, 1000, 1000),
    ("grave_goods", 0, 1000, 100),
    ("regalia", 0, 1000, 1000),
    ("caster_staff", 0, 1000, 1000),
    ("barrow_arms", 0, 1000, 800),
    ("town_worth_permille", 0, 1000, 50),
    ("leavings_worth_permille", 0, 1000, 250),
    ("ore_worth_per_level", 1, 100000, 400),
    ("offerings_worth", 1, 100000, 150),
    ("grave_worth_permille", 0, 1000, 20),
    ("worth_max", 1, 1000000000, 1000000),
    ("long_reign_years", 1, 1000, 50),
    ("floor_item", 0, 1, 1),               # L-P10
)
# Round 2: the two new fields are optional; absent = 0 = the earlier rule (the copies of prizes.toml in the test data
# roots and the prizes-small fixture gain no field).
OPTIONAL = {"lure_neighbours": 0, "floor_item": 0}
# The spec r1 table of 10 (the shipped column before the calibration): the base of the hand-made grids, whose expect
# lines were worked out with it, and of the prizes-small fixture's "others shipped" (20.4). The new fields: absent.
SPEC_R1 = {"lure_cells": 48, "den_max_cells": 8, "den_menace_min": 10, "ended_temple_relics": 1, "lesser_max": 2,
           "cache_sacked": 300, "cache_overrun": 700, "cache_plague": 800, "cache_famine": 400, "cache_left": 150,
           "cache_fled": 600, "order_arms": 600, "tower_staff": 500, "temple_relic": 500, "smithwork": 300,
           "leavings": 600, "spoils": 700, "ore": 500, "ore_lost": 900, "mine_smith": 300, "offerings": 700,
           "sanctum_relic": 400, "grave_goods": 700, "regalia": 300, "caster_staff": 600, "barrow_arms": 600,
           "town_worth_permille": 50, "leavings_worth_permille": 250, "ore_worth_per_level": 400, "offerings_worth": 150,
           "grave_worth_permille": 20, "worth_max": 1000000, "long_reign_years": 50}
FIELD_NAMES = tuple(f[0] for f in FIELDS)
CHANCE_FIELDS = tuple(n for n, lo, hi, _v in FIELDS if (lo, hi) == (0, 1000) and n not in
                      ("den_menace_min", "town_worth_permille", "leavings_worth_permille", "grave_worth_permille"))
SMALL_EDITS = dict({n: 1000 for n in CHANCE_FIELDS}, lure_cells=96)   # 20.4: every chance 1000, lure_cells 96

# 15: [derived_sites] of report v7, in order
DERIVED_KEYS = ("battles", "battlefields", "battlefields_at_pass", "battlefields_beside_road_permille", "barrows",
                "tombs", "burial_grounds", "graves", "ruins", "placement_fallbacks", "resting_artifacts", "dungeons",
                "dungeons_with_content", "dungeons_by_origin", "dungeon_inhabitants", "dungeon_goals",
                "dungeon_levels_p50", "dens", "lost_artifacts", "fallen_temples", "prizes", "prizes_by_kind",
                "prize_items_by_class", "prize_items_by_quality", "prize_caches_by_kind", "prize_cache_worth",
                "dungeons_with_prize", "floor_item", "event_site_rows")   # floor_item: round 2 (L-P10), reading R2-3

# world cases of 20.5: (name, tuning name, input root, seed, size)
GOLDEN_CASES = ([("prizes-small-%d-512" % s, "small", "sites-small", s, 512) for s in range(5)] +
                [("shipped-0-1024", "shipped", "shipped", 0, 1024), ("shipped-1-1024", "shipped", "shipped", 1, 1024)])
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))
EXTRA_INPUTS = ([("prizes-small-%d-512" % s, "sites-small", s, 512, ()) for s in range(5, 10)] +
                [("shipped-%d-512" % s, "shipped", s, 512, ()) for s in range(10)] +
                [("shipped-%d-1024" % s, "shipped", s, 1024, ()) for s in range(2, 20)] +
                [("shipped-%d-2048" % s, "shipped", s, 2048, ()) for s in (0, 1, 3)] +
                [("high-7-1024", "shipped", 7, 1024, ("--monster-pressure", "high"))])


class Fatal(Exception):
    pass


def fatal(msg):
    raise SystemExit("p6_04a_prizes_reference: " + msg)


# ---------------------------------------------------------------------------
# 10: tuning
# ---------------------------------------------------------------------------

def shipped_tuning():
    return {n: v for n, _lo, _hi, v in FIELDS}


def r1_tuning():
    """The spec r1 table with the round-2 fields absent (0): the grids' base."""
    return dict(SPEC_R1, **OPTIONAL)


def small_tuning():
    """20.4: every chance 1000, lure_cells 96, others the r1 table; the round-2 fields absent (the fixture gains none)."""
    t = r1_tuning()
    t.update(SMALL_EDITS)
    return t


def with_absent(t):
    """Round 2: an absent optional field is 0 (the earlier rule)."""
    return dict(t, **{n: t.get(n, v) for n, v in OPTIONAL.items()})


def read_tuning_file(path):
    with open(path, "rb") as f:
        doc = tomllib.load(f)
    t = doc.get("derive", {}).get("prizes")
    if t is None:
        fatal("%s has no [derive.prizes]" % path)
    return dict(t)


def tuning_of_root(root):
    """T-1: derive.prizes of a data root: its derive/prizes.toml when present, else the spec's shipped values of 10."""
    p = os.path.join(root, "derive", "prizes.toml")
    return with_absent(read_tuning_file(p)) if os.path.exists(p) else shipped_tuning()


def tuning_for(name):
    """(derive.sites, derive.prizes) of a tuning name: shipped (game/data), small (the sites-small and prizes-small
    fixtures) or a data root."""
    if name == "shipped":
        return s4.tuning_for("shipped"), tuning_of_root(os.path.join(REPO, "game", "data"))
    if name == "small":
        return s4.tuning_for("small"), tuning_of_root(DATA_DIR)
    if os.path.isdir(name):
        return s4.tuning_of_root(name), tuning_of_root(name)
    fatal("unknown tuning %s" % name)


def tuning_messages(t):
    """10's bounds in the loader's form (P6-04 10's wording); no cross-field check."""
    out = []
    for name, lo, hi, _v in FIELDS:
        if name not in t and name in OPTIONAL:
            continue   # round 2: absent = the earlier rule
        if name not in t:
            out.append("missing required field \"%s\"" % name)
        elif not (lo <= t[name] <= hi):
            out.append("'derive.prizes.%s' is %d; expected an integer from %d to %d" % (name, t[name], lo, hi))
    return out


def tuning_text(t, head):
    lines = [head, "# Written by worldgen/tests/reference/p6_04a_prizes_reference.py (never from C++ output).",
             "[derive.prizes]"]
    lines += ["%s = %d" % (n, t[n]) for n in FIELD_NAMES if n not in OPTIONAL or t[n] != OPTIONAL[n]]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# 2, 11: draws
# ---------------------------------------------------------------------------

def prize_key(seed):
    return cr.stream_key(seed, STREAM_PRIZE)


def chance(u, p):
    """2: chance(u, p) = pick(u, 1000) < p."""
    return nr.pick(u, 1000) < p


def weighted(u, w):
    return nr.weighted(u, w)


def cap(t, v):
    return min(t["worth_max"], max(1, v))


# ---------------------------------------------------------------------------
# Inputs: a world file (P6-04's World plus the rows this stage reads) or a hand-made grid
# ---------------------------------------------------------------------------

def extend(w):
    """The rows P6-04's World does not hold, empty (a grid fills them)."""
    w.beasts = {}           # id -> dict(menace, plural)
    w.pops = {}             # (region, beast) -> [(year, count)] ascending year
    w.kind_name = {}        # monster kind -> name
    w.artifacts = {}        # id -> dict(civ, god, maker_civ, made_event)
    w.census = {}           # settlement -> [(year, population)] ascending year
    w.pop = {}              # settlement -> population, ending
    w.sending = {}          # settlement -> ending
    w.site_end = {}         # history site -> (ended_year or None, ending_event, ending)
    w.mdeath = {}           # monster -> death_event
    w.hfrom = {}            # (artifact, seq) -> from_year
    w.figure_role8 = {}     # civ -> smallest smith id (built by facts())
    w.borders = set()       # round 2 (L-P11): region_border pairs (a, b), a < b
    return w


def load_world(path):
    w = extend(s4.load_world(path))
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s, a=(): conn.execute(s, a).fetchall()   # noqa: E731
        tables = {r[0] for r in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if "event" in tables:
            role = {(k, s): n for k, s, n in q("SELECT kind, seq, role FROM event_kind_role")}
            extra = (EV_RAID, EV_SLAIN_BY_HERO, EV_ADOPTED)   # kinds P6-04's loader does not read
            for eid, _seq, r, ent in q("SELECT p.event, p.seq, p.role, p.entity_id FROM event_participant p JOIN event e "
                                       "ON e.id = p.event WHERE e.kind IN (%s) ORDER BY p.event, p.seq" %
                                       ",".join(str(k) for k in extra)):
                e = w.events[eid]
                e.roles.setdefault(role[(e.kind, r)], []).append(ent)
        if "beast" in tables:
            for bid, menace, plural in q("SELECT id, menace, plural FROM beast ORDER BY id"):
                w.beasts[bid] = dict(menace=menace, plural=plural)
            for reg, b, y, c in q("SELECT region, beast, year, count FROM beast_population ORDER BY region, beast, year"):
                w.pops.setdefault((reg, b), []).append((y, c))
        if "monster_kind" in tables:
            w.kind_name = dict(q("SELECT id, name FROM monster_kind ORDER BY id"))
        if "monster" in tables:
            w.mdeath = dict(q("SELECT id, death_event FROM monster ORDER BY id"))
        if "artifact" in tables:
            for aid, civ, god, mc, me in q("SELECT id, civ, god, maker_civ, made_event FROM artifact ORDER BY id"):
                w.artifacts[aid] = dict(civ=civ, god=god, maker_civ=mc, made_event=me)
        if "settlement" in tables:
            for sid, pop, ending in q("SELECT id, population, ending FROM settlement ORDER BY id"):
                w.pop[sid] = pop
                w.sending[sid] = ending
            for sid, y, pop in q("SELECT settlement, year, population FROM settlement_census ORDER BY settlement, year"):
                w.census.setdefault(sid, []).append((y, pop))
        if "site" in tables:
            for sid, ey, ee, en in q("SELECT id, ended_year, ending_event, ending FROM site ORDER BY id"):
                w.site_end[sid] = (ey, ee, en)
        if "artifact_holding" in tables:
            for a, sq, fy in q("SELECT artifact, seq, from_year FROM artifact_holding ORDER BY artifact, seq"):
                w.hfrom[(a, sq)] = fy
        if "region_border" in tables:   # L-P11: read in a sorted, defined order
            for a, b in q("SELECT a, b FROM region_border ORDER BY a, b"):
                w.borders.add((min(a, b), max(a, b)))
        if "dungeon_prize" in tables:
            w.stored_prizes = [tuple(r) for r in q("SELECT id, site, kind, subkind, ref, quality, worth, civ, figure, "
                                                   "source_event FROM dungeon_prize ORDER BY id")]
    finally:
        conn.close()
    return w


def has_table(w, name):
    return getattr(w, "stored_prizes", None) is not None if name == "dungeon_prize" else False


# ---------------------------------------------------------------------------
# Facts of the record (2)
# ---------------------------------------------------------------------------

class Facts:
    """Indexes over the record, built once per world."""

    def __init__(self, w):
        self.open = {}   # artifact -> its open holding
        for h in w.holdings:
            if h["to"] is None:
                self.open[h["artifact"]] = h
        self.depth = {}
        self.last93 = {}   # mine site -> largest 93 naming it
        self.adopted = {}  # faction -> number of 107 naming it
        self.raid = {}     # monster -> largest 48 naming it
        self.hero88 = set()
        self.slain89 = {}  # lair site -> largest 89 whose monster lairs there
        for eid in sorted(w.events):
            e = w.events[eid]
            if e.kind == EV_DEEPENED:
                s = e.role("site")
                self.depth[s] = max(self.depth.get(s, 0), e.values.get("depth", 0))
                self.last93[s] = eid
            elif e.kind == EV_ADOPTED:
                for f in e.roles.get("faction", []):
                    self.adopted[f] = self.adopted.get(f, 0) + 1
            elif e.kind == EV_RAID:
                for m in e.roles.get("monster", []):
                    self.raid[m] = eid
            elif e.kind == EV_SLAIN_BY_HERO:
                for f in e.roles.get("hero", []):
                    self.hero88.add(f)
            elif e.kind == EV_HERO_SLAIN:
                for m in e.roles.get("monster", []):
                    if m in w.monsters:
                        self.slain89[w.monsters[m]["lair"]] = eid
        self.smith = {}
        for fid in sorted(w.figures):
            f = w.figures[fid]
            if f["role"] == 8:
                self.smith.setdefault(f["civ"], fid)
        self.first_made = {}   # maker_civ -> made_event of the artifact of smallest id
        for aid in sorted(w.artifacts):
            a = w.artifacts[aid]
            self.first_made.setdefault(a["maker_civ"], a["made_event"])


def site_ended(w, sid):
    return w.site_end.get(sid, (None, 0, 0))[0] is not None


def is_evil(w, aid):
    g = w.artifacts.get(aid, {}).get("god", w.artifact_god.get(aid, 0))
    return g != 0 and w.god_camp.get(g) == 2


def beasts_at(w, R, E):
    """2: the beasts of region R at E: [(beast, count)] ascending beast id, count of the row of largest year <= E."""
    out = []
    for b in sorted(w.beasts):
        c = 0
        for y, n in w.pops.get((R, b), ()):
            if y <= E:
                c = n
        out.append((b, c))
    return out


def living_near(w, m):
    """2: a living monster: status 1 or 2, wake not 3, its lair a site of kind 1 that has not ended."""
    mo = w.monsters[m]
    L = mo["lair"]
    return (mo["status"] in (1, 2) and w.wake.get(mo["kind"], 0) != 3 and L in w.sites and w.sites[L]["kind"] == 1
            and not site_ended(w, L))


# ---------------------------------------------------------------------------
# The stage (3 to 9)
# ---------------------------------------------------------------------------

class Stage:
    def __init__(self):
        self.d = None            # P6-04's Derived (rows of kinds 11 to 15)
        self.L = 0
        self.dens = []           # derived_site rows of kind 16
        self.den_level = {}      # den -> placement level
        self.den_anchor = {}     # den -> anchor cell
        self.den_fallbacks = 0
        self.layout = []
        self.links = []
        self.dungeons = []
        self.prizes = []
        self.qualifying = []     # artifact ids
        self.laid = {}           # artifact -> site (every laid artifact, any state)
        self.carried = {}        # artifact -> lair
        self.denned = {}         # artifact -> den
        self.tenant_rule = {}    # site -> T1..T4
        self.yielded = {}        # site -> [(source, yielded)]
        self.temples = []
        self.floor = None        # round 2 (L-P10): (site, source) of the floor item
        self.floor_applied = 0
        self.floor_state = "off"

    def rows(self):
        return list(self.d.rows) + list(self.dens)


def site_info(w, d, dens):
    """id -> dict(kind, region, x, y, settlement, monster) over history sites, P6-04's rows and the dens."""
    out = {}
    for sid, s in w.sites.items():
        out[sid] = dict(kind=s["kind"], region=s["region"], x=s["x"], y=s["y"], settlement=s["settlement"],
                        monster=s["monster"], civ=s["civ"], origin_event=s["origin_event"])
    for r in list(d.rows) + list(dens):
        out[r[0]] = dict(kind=r[1], region=r[2], x=r[3], y=r[4], settlement=r[5], monster=0, civ=r[6],
                         origin_event=r[8])
    return out


def laid_hits(w, d, sites, sid, itype, inh, fx):
    """P6-04 8.3 item 1 for every open holding (not only the smallest): the artifacts it places at site sid."""
    s = sites[sid]
    k = s["kind"]
    out = []
    for a in sorted(fx.open):
        h = fx.open[a]
        hit = False
        if h["state"] in (6, 4) and h["site"] == sid:
            hit = True
        elif h["state"] == 4 and h["type"] == 4 and k in (1, s4.SITE_RUIN) and s["settlement"] > 0 and h["holder"] == s["settlement"]:
            hit = True
        elif h["state"] == 3 and 1 <= itype <= 3 and h["holder"] == inh:
            hit = True
        elif h["state"] == 5 and d.rest.get(h["holder"], 0) == sid:
            hit = True
        if hit:
            out.append(a)
    return out


def hoard_monster(w, sites, sid, itype, inh):
    """P6-04 8.3 item 4 alone (L-S10), with P6-04's inhabitant (T-4): the monster whose hoard it would give, else 0."""
    s = sites[sid]
    if s["kind"] != 1:
        return 0
    m = 0
    if 1 <= itype <= 3:
        m = inh
    elif itype == 0 and s["monster"] in w.monsters and w.monsters[s["monster"]]["status"] == 4:
        m = s["monster"]
    if m and w.monsters[m]["lair"] == sid and w.monsters[m]["hoard"] > 0:
        return m
    return 0


def tenant(w, st, sid, sites, arts, tp, KZ):
    """6: (rule, inhabitant_type, inhabitant)."""
    if any(is_evil(w, a) for a in arts):
        dead = sorted({w.monsters[m]["kind"] for m in w.monsters if w.wake.get(w.monsters[m]["kind"], 0) == 2})
        if dead:
            return "T1", 7, dead[0]
    R = sites[sid]["region"]
    bs = [(b, c) for b, c in beasts_at(w, R, w.E) if w.beasts[b]["menace"] >= tp["den_menace_min"] and c > 0]
    if bs:
        i = weighted(s4.draw(KZ, 3, sid, 0, 0), [cr.checked_mul(c, w.beasts[b]["menace"]) for b, c in bs])
        return "T2", 6, bs[i][0]
    counts = {}
    for m in sorted(w.monsters):
        mo = w.monsters[m]
        L = mo["lair"]
        if L in w.sites and w.sites[L]["region"] == R and w.wake.get(mo["kind"], 0) in (1, 2):
            counts[mo["kind"]] = counts.get(mo["kind"], 0) + 1
    if counts:
        ks = sorted(counts)
        i = weighted(s4.draw(KZ, 3, sid, 0, 1), [counts[k] for k in ks])
        return "T3", 7, ks[i]
    return "T4", 0, 0


def held(w, sites, sid, d):
    """2: a held dungeon: a mine whose site has not ended, or a tomb whose settlement stands at E."""
    s = sites[sid]
    if s["kind"] == 3:
        return not site_ended(w, sid)
    if s["kind"] == s4.SITE_TOMB:
        st = w.settlements.get(s["settlement"])
        return st is not None and s4.stands(st, w.E)
    return False


def forge(w, fx, c):
    """8.3: (depth, smith, event) or None."""
    mines = [sid for sid in sorted(w.sites) if w.sites[sid]["kind"] == 3 and w.sites[sid]["civ"] == c]
    dpt = max([fx.depth.get(m, 0) for m in mines] + [0])
    smith = fx.smith.get(c, 0)
    if dpt < 1 and smith == 0:
        return None
    ev = fx.first_made.get(c, 0)
    if not ev:
        ev = max([fx.last93[m] for m in mines if m in fx.last93] + [0])
    return dpt, smith, ev


def cache_kind(u, weights):
    ks = [k for k in range(1, 6) if weights[k - 1] > 0]
    return ks[weighted(u, [weights[k - 1] for k in ks])]


def census_pop(w, sid, year=None):
    rows = [(y, p) for y, p in w.census.get(sid, ()) if year is None or y <= year]
    if year is None:
        return max(p for _y, p in rows) if rows else w.pop.get(sid, 0)
    return rows[-1][1] if rows else w.pop.get(sid, 0)


def reign_of(w, f):
    """8.2: f's `died` minus the year of the since_event of f's `ruled` row of smallest since_event; 0 when none."""
    rows = [r for r in w.ruled if r[0] == f]
    if not rows:
        return 0
    se = min(r[4] for r in rows)
    y = w.events[se].year if se in w.events else min(r[2] for r in rows if r[4] == se)
    return w.figures[f]["died"] - y


def sources_of(w, st, fx, sid, sites, origin, itype, tp, KZ):
    """8.1, 8.2: [(source, yields, prize row without id, chance p_i)], in source order, every source of the site's class
    whose condition holds (yields False when the draw fails)."""
    s = sites[sid]
    k = s["kind"]
    out = []

    def aa(i):
        return 1 + weighted(s4.draw(KZ, 2, sid, i, 0), [1, 1])

    def tryit(i, p, row):
        if row is None:
            return
        out.append((i, chance(s4.draw(KZ, 1, sid, i, 0), p), row, p))

    if origin == s4.ORIGIN_FORTRESS:
        sett = s["settlement"]
        S = w.settlements[sett]
        end = w.sending.get(sett, 0)
        p1 = tp[{1: "cache_sacked", 2: "cache_overrun", 3: "cache_plague", 4: "cache_famine", 6: "cache_fled"}.get(end, "cache_left")]
        wt = [3, 2 if S["kind"] >= 4 else 0, 2, 0, 0]
        P = census_pop(w, sett)
        worth = cap(tp, cr.checked_mul(P, tp["town_worth_permille"]) // 1000 * (2 if S["kind"] >= 4 else 1))
        tryit(1, p1, (PRIZE_CACHE, cache_kind(s4.draw(KZ, 2, sid, 1, 0), wt), 0, 0, worth, S["owner"], 0, S["ruin_event"]))
        seats = [h for h in sorted(w.sites) if w.sites[h]["kind"] == 9 and w.sites[h]["settlement"] == sett and site_ended(w, h)]
        if seats:
            h = seats[0]
            ee = w.site_end[h][1]
            tryit(2, tp["order_arms"], (PRIZE_ITEM, aa(2), 0, 2, 0, w.sites[h]["civ"], 0, ee if ee else w.sites[h]["origin_event"]))
        towers = [h for h in sorted(w.sites) if w.sites[h]["kind"] == 4 and w.sites[h]["settlement"] == sett]
        if towers:
            h = towers[0]
            tryit(3, tp["tower_staff"], (PRIZE_ITEM, 5, 0, 2, 0, w.sites[h]["civ"], 0, w.sites[h]["origin_event"]))
        temples = [h for h in sorted(w.sites) if w.sites[h]["kind"] == 6 and w.sites[h]["settlement"] == sett]
        if temples:
            h = temples[0]
            tryit(4, tp["temple_relic"], (PRIZE_ITEM, 4, 0, 1, 0, w.sites[h]["civ"], 0, w.sites[h]["origin_event"]))
        c = S["owner"]
        fg = forge(w, fx, c)
        if fg is not None and fg[2] != 0:   # an event of 0: the source does not yield (8.3)
            dpt, smith, ev = fg
            tryit(5, tp["smithwork"], (PRIZE_ITEM, aa(5), 0, 1 + (dpt >= 2) + (dpt >= 3), 0, c, smith, ev))
    if k == 1:
        slain = [m for m in sorted(w.monsters) if w.monsters[m]["lair"] == sid and w.monsters[m]["status"] == 3]
        total = sum(w.monsters[m]["hoard"] for m in slain)
        if total > 0:
            worth = cap(tp, cr.checked_mul(total, tp["leavings_worth_permille"]) // 1000)
            tryit(6, tp["leavings"], (PRIZE_CACHE, cache_kind(s4.draw(KZ, 2, sid, 6, 0), [2, 1, 2, 0, 0]), 0, 0, worth, 0, 0,
                                      w.mdeath.get(slain[0], 0)))
        e89 = fx.slain89.get(sid, 0)
        if e89:
            hero = w.events[e89].role("figure")
            hc = w.figures[hero]["civ"] if hero in w.figures else 0
            tryit(7, tp["spoils"], (PRIZE_ITEM, aa(7), 0, 1 + (hero in fx.hero88), 0, hc, hero, e89))
    if origin == s4.ORIGIN_MINE:
        dpt = fx.depth.get(sid, 0)
        ev = fx.last93.get(sid, 0) or w.sites[sid]["origin_event"]
        civ = w.sites[sid]["civ"]
        p8 = tp["ore_lost"] if w.site_end.get(sid, (None, 0, 0))[2] == 4 else tp["ore"]
        worth = cap(tp, cr.checked_mul(tp["ore_worth_per_level"], max(1, dpt)))
        tryit(8, p8, (PRIZE_CACHE, cache_kind(s4.draw(KZ, 2, sid, 8, 0), [0, 2 if dpt >= 2 else 0, 0, 3, 0]), 0, 0, worth, civ, 0, ev))
        if dpt >= 1:
            tryit(9, tp["mine_smith"], (PRIZE_ITEM, aa(9), 0, 1 + (dpt >= 2) + (dpt >= 3), 0, civ, 0, ev))
    if k == 7:
        oe = w.sites[sid]["origin_event"]
        e = w.events.get(oe)
        fac = e.role("faction") if e is not None else 0
        worth = cap(tp, cr.checked_mul(tp["offerings_worth"], 1 + fx.adopted.get(fac, 0)))
        tryit(10, tp["offerings"], (PRIZE_CACHE, 5, 0, 0, worth, 0, 0, oe))
        tryit(11, tp["sanctum_relic"], (PRIZE_ITEM, 4, 0, 1 + (itype == 4), 0, 0, 0, oe))
    if k == s4.SITE_TOMB:
        f = st.d.keys[sid][1]
        fr = w.figures[f]
        if fr["role"] == 1:
            pf = census_pop(w, fr["death_settlement"], fr["died"])
            worth = cap(tp, cr.checked_mul(pf, tp["grave_worth_permille"]) // 1000)
            tryit(12, tp["grave_goods"], (PRIZE_CACHE, cache_kind(s4.draw(KZ, 2, sid, 12, 0), [1, 2, 2, 0, 0]), 0, 0, worth,
                                          fr["civ"], f, fr["death_event"]))
            tryit(13, tp["regalia"], (PRIZE_ITEM, 3, 0, 1 + (reign_of(w, f) >= tp["long_reign_years"]), 0, fr["civ"], f,
                                      fr["death_event"]))
        elif fr["role"] == 5:
            tryit(14, tp["caster_staff"], (PRIZE_ITEM, 5, 0, 1, 0, fr["civ"], f, fr["death_event"]))
    if k == s4.SITE_BARROW:
        b = st.d.keys[sid][1]
        cand = []
        for fid in sorted(w.figures):
            fr = w.figures[fid]
            de = w.events.get(fr["death_event"])
            if fr["role"] in (3, 4, 6) and fr["status"] == 4 and de is not None and de.kind == EV_FELL and \
                    s4.battle_of(w, de.id) == b:
                cand.append(fid)
        if cand:
            f = cand[0]
            fr = w.figures[f]
            tryit(15, tp["barrow_arms"], (PRIZE_ITEM, aa(15), 0, 1 + (fr["role"] in (4, 6)), 0, fr["civ"], f, fr["death_event"]))
    return out


def derive(w, ts, tp, d=None):
    """The whole stage on its inputs: Stage."""
    st = Stage()
    fx = Facts(w)
    bmd = ts["barrow_min_dead"]
    st.d = d = s4.derive(w, ts) if d is None else d
    H = max(w.sites) if w.sites else 0
    st.L = max([r[0] for r in d.rows] + [H])   # T-2: L is H when P6-04 writes no row
    KZ = prize_key(w.seed)
    sites0 = site_info(w, d, [])
    base = s4.dungeons(w, d, bmd)              # P6-04 8.1 to 8.4 (the provisional rows, L-S7 kept)
    p604 = {r[0]: r for r in base}
    # 4.4: fallen temples
    if tp["ended_temple_relics"] == 1:
        st.temples = sorted({h["site"] for h in fx.open.values() if h["state"] == 6 and h["site"] in w.sites and
                             w.sites[h["site"]]["kind"] == 6 and site_ended(w, h["site"])})
    for t in st.temples:
        p604[t] = (t, s4.ORIGIN_SANCTUM, 0, 0, 0, 0, 0)
    # 2, 4.1: laid artifacts (every state) and the qualifying ones
    for sid in sorted(p604):
        r = p604[sid]
        for a in laid_hits(w, d, sites0, sid, r[2], r[3], fx):
            st.laid.setdefault(a, sid)   # T-3: an artifact placed in two dungeons is laid in the smaller site
    for a in sorted(fx.open):
        h = fx.open[a]
        if h["state"] == 4 or (h["state"] == 6 and h["site"] in st.temples):
            st.qualifying.append(a)
    loose = [a for a in st.qualifying if a not in st.laid]
    # 4.2: groups by anchor cell, ascending key
    groups = {}
    for a in loose:
        h = fx.open[a]
        groups.setdefault((h["x"], h["y"]), []).append(a)
    glist = sorted(groups.values(), key=lambda g: g[0])
    # 4.3: the lair rule
    links = {(e, s): k for e, s, k in d.links}
    to_den = []
    for g in glist:
        h = fx.open[g[0]]
        R, ax, ay = h["region"], h["x"], h["y"]
        best = None
        if tp["lure_cells"] > 0:   # T-5: 0 turns the rule off (10), even for a lair at the anchor itself
            near = {R}
            if tp.get("lure_neighbours", 0) == 1:   # L-P11: and every region sharing a region_border row with R
                near |= {b for a, b in w.borders if a == R} | {a for a, b in w.borders if b == R}
            lairs = {w.monsters[m]["lair"] for m in w.monsters if living_near(w, m)}
            for L in sorted(lairs):
                s = w.sites[L]
                if s["region"] not in near:
                    continue
                D = s4.octile5(s["x"] - ax, s["y"] - ay)
                if D <= 5 * tp["lure_cells"] and (best is None or (D, L) < best):
                    best = (D, L)
        if best is None:
            to_den.append(g)
            continue
        L = best[1]
        if L not in p604:   # audit A2 (round 2): a carried relic's lair without a dungeon row is fatal
            fatal("lair s%d takes a%d but has no dungeon row" % (L, g[0]))
        for a in g:
            st.carried[a] = L
            links.setdefault((fx.open[a]["event"], L), LINK_CARRIED)
    # 5: dens, ids L + 1 upward in (origin_event, key) order, on P6-04's final taken mask
    masks = s4.Masks(w, ts)
    for r in d.rows:
        masks.taken[w.cell(r[3], r[4])] = 1
    kp = s4.place_key(w.seed)
    to_den.sort(key=lambda g: (fx.open[g[0]]["event"], g[0]))
    for k, g in enumerate(to_den):
        sid = st.L + 1 + k
        h = fx.open[g[0]]
        R = h["region"]
        A = w.cell(h["x"], h["y"])
        if w.region[A] == R and w.water[A] == 0 and not masks.taken[A] and not masks.near[A]:
            c, level = A, 0
        else:
            c, level = s4.place(w, ts, masks, kp, SITE_DEN, g[0], R, A, 0, tp["den_max_cells"], False, None, "flat", 0)
        masks.taken[c] = 1
        if level >= 1:
            st.den_fallbacks += 1
        x, y = w.xy(c)
        st.dens.append((sid, SITE_DEN, R, x, y, 0, 0, w.hfrom[(g[0], h["seq"])], h["event"]))
        st.den_level[sid] = level
        st.den_anchor[sid] = A
        for a in g:
            st.denned[a] = sid
        links.setdefault((h["event"], sid), s4.LINK_ORIGIN)
        p604[sid] = (sid, s4.ORIGIN_LAIR, 0, 0, 0, 0, 0)
    st.layout = list(d.layout) + [(r[0], s4.layout_seed(w.seed, r[0])) for r in st.dens]
    st.links = [(e, s, k) for (e, s), k in sorted(links.items())]
    sites = site_info(w, d, st.dens)
    # artifact prizes per site
    arts = {}
    for a, s in st.laid.items():
        arts.setdefault(s, []).append((a, LAID))
    for a, s in st.carried.items():
        arts.setdefault(s, []).append((a, CARRIED))
    for a, s in st.denned.items():
        arts.setdefault(s, []).append((a, DENNED))
    for s in arts:
        arts[s].sort()
    # 6, 7, 8, 9 per dungeon, ascending site
    qual = set(st.qualifying)
    all4 = s4.all_sites(w, d)
    draft = []   # (site, origin, itype, inh, gtype, goal or prize rank, levels, [prize rows without id])
    for sid in sorted(p604):
        _s, origin, itype, inh, _g, _gg, _lv = p604[sid]
        p_itype, p_inh = itype, inh
        a_here = [a for a, _sk in arts.get(sid, [])]
        needs = sites[sid]["kind"] == SITE_DEN or sid in st.temples or any(
            a in qual and a in st.laid and fx.open[a]["state"] == 4 for a in a_here)
        if needs and itype == 0:
            rule, itype, inh = tenant(w, st, sid, sites, a_here, tp, KZ)
            st.tenant_rule[sid] = rule
        rows = []
        for a, sk in arts.get(sid, []):
            h = fx.open[a]
            rows.append((PRIZE_ARTIFACT, sk, a, 0, 0, w.artifacts.get(a, {}).get("civ", 0),
                         h["holder"] if h["type"] == FIGURE_HOLDER else 0, h["event"]))
        m = hoard_monster(w, sites0 if sid in sites0 else sites, sid, p_itype, p_inh)
        if m:
            rows.append((PRIZE_HOARD, 0, m, 0, w.monsters[m]["hoard"], 0, 0, fx.raid.get(m, 0)))
        if a_here:
            gtype, goal = 1, min(a_here)
        else:
            gtype, goal = s4.goal(w, d, all4, sid, p_itype, p_inh) if sid in sites0 else (0, 0)
            if gtype == 1:
                raise AssertionError("P6-04's goal found an artifact the laid rule did not")
        lesser_at = None
        tried = None
        pre = len(rows)
        if gtype == 0 and not held(w, sites, sid, d) and tp["lesser_max"] > 0:
            tried = sources_of(w, st, fx, sid, sites, origin, itype, tp, KZ)
            st.yielded[sid] = [(i, y) for i, y, _r, _p in tried]
            got = [r for _i, y, r, _p in tried if y][:tp["lesser_max"]]
            if got:
                lesser_at = len(rows)
                rows += got
        elif gtype == 0 and not held(w, sites, sid, d):
            st.yielded[sid] = []
        draft.append([sid, origin, itype, inh, gtype, goal, lesser_at, rows, tried, pre])
    floor_item(w, st, tp, draft, sites, KZ)
    pid = 0
    for dr in draft:
        sid, origin, itype, inh, gtype, goal, lesser_at, rows = dr[:8]
        ids = []
        for r in rows:
            pid += 1
            ids.append(pid)
            st.prizes.append((pid, sid) + r)
        if lesser_at is not None:
            r = rows[lesser_at]
            gtype, goal = (5 if r[0] == PRIZE_ITEM else 6), ids[lesser_at]
        a = 1 if any(r[0] == PRIZE_ARTIFACT for r in rows) else 0
        st.dungeons.append((sid, origin, itype, inh, gtype, goal, levels(w, st, fx, sites, sid, origin, itype, gtype, a, bmd)))
    return st


def w_town(w, tp, sett):
    """8.3 W-town of a fallen fortress's settlement (the worth source 1 computes, whether or not it yields)."""
    S = w.settlements[sett]
    return cap(tp, cr.checked_mul(census_pop(w, sett), tp["town_worth_permille"]) // 1000 * (2 if S["kind"] >= 4 else 1))


def floor_item(w, st, tp, draft, sites, KZ):
    """L-P10 (round 2), after every rule of 4 to 8: when `floor_item` is 1 and no draft row is an artifact or a lesser
    item (caches and hoards do not count), the (dungeon, item source) pair of 8.2 whose condition held, whose draw
    failed and whose dungeon is below `lesser_max` (reading R2-4: a dungeon at `lesser_max` is not eligible, so a pair
    cut by the cap never is), of highest chance p_i, then smallest site id, then source order, lays its item as if its
    draw had succeeded; the dungeon's lesser rows are then the first `lesser_max` that yield, in source order (goal and
    levels follow by the normal rules in the caller). At most one per world. st.floor_state: off, not_needed, no_pair
    or applied; st.floor: (site, source) or None.

    L-P10a (round 2, the floor's second step): when step 1 finds no eligible pair, source 16 "arms of the fallen" is
    laid at the fallen-fortress dungeon (origin 3, both site kinds) that is not held and holds fewer than `lesser_max`
    lesser prizes, of largest W-town, ties by smallest site id. Reading R2a-1: such a dungeon must also be eligible by
    8.1 (its goal after 7.1 items 1 and 2 is none), since 8.1 and invariant 5 allow no lesser prize beside a goal; in
    the draft that is `tried` not None (which also excludes held dungeons and `lesser_max` 0). Reading R2a-2: the row
    goes after the dungeon's lesser rows (source 16 is above every fortress source, 1 to 7); the goal is the first
    lesser row when the dungeon had none (it may stay a cache), else unchanged. Reading R2a-3: `sources` result lines
    do not list 16 (it is never tried), the `floor` line names it. st.floor_state: fallen when step 2 laid it,
    no_pair when neither step laid anything."""
    st.floor, st.floor_applied = None, 0
    if tp.get("floor_item", 0) != 1:
        st.floor_state = "off"
        return
    if any(r[0] in (PRIZE_ARTIFACT, PRIZE_ITEM) for dr in draft for r in dr[7]):
        st.floor_state = "not_needed"
        return
    best = None
    for k, dr in enumerate(draft):
        tried = dr[8]
        if tried is None or sum(1 for t in tried if t[1]) >= tp["lesser_max"]:
            continue
        for i, y, row, p in tried:
            if y or row[0] != PRIZE_ITEM:
                continue
            key = (-p, dr[0], i)
            if best is None or key < best[0]:
                best = (key, k, i)
    if best is None:
        floor_fallen(w, st, tp, draft, sites, KZ)
        return
    _key, k, i = best
    dr = draft[k]
    dr[8] = [(ii, y or ii == i, row, p) for ii, y, row, p in dr[8]]
    got = [row for _ii, y, row, _p in dr[8] if y][:tp["lesser_max"]]
    dr[7] = dr[7][:dr[9]] + got
    dr[6] = dr[9]
    st.floor, st.floor_applied, st.floor_state = (dr[0], i), 1, "applied"


def fallen_candidates(w, tp, draft, sites, goal_none=True):
    """L-P10a step 2's dungeons, best first: [(-W-town, site, draft index)]. goal_none False: the literal reading
    without 8.1's goal condition (census comparison only)."""
    out = []
    for k, dr in enumerate(draft):
        if dr[1] != s4.ORIGIN_FORTRESS or tp["lesser_max"] <= 0:
            continue
        if goal_none and dr[8] is None:
            continue
        if not goal_none and held(w, sites, dr[0], None):
            continue
        if len(dr[7]) - dr[9] >= tp["lesser_max"]:
            continue
        sett = sites[dr[0]]["settlement"]
        wt = w_town(w, tp, sett)
        if dr[8] is not None and dr[8] and dr[8][0][0] == 1:
            assert dr[8][0][2][4] == wt, "W-town differs from source 1's worth"
        out.append((-wt, dr[0], k))
    return sorted(out)


def floor_fallen(w, st, tp, draft, sites, KZ):
    """L-P10a: source 16 at the best fallen fortress, or nothing (state no_pair)."""
    cands = fallen_candidates(w, tp, draft, sites)
    if not cands:
        st.floor_state = "no_pair"
        return
    _wt, sid, k = cands[0]
    dr = draft[k]
    S = w.settlements[sites[sid]["settlement"]]
    row = (PRIZE_ITEM, 1 + weighted(s4.draw(KZ, 2, sid, 16, 0), [1, 1]), 0, 1, 0, S["owner"], 0, S["ruin_event"])
    if dr[6] is None:
        dr[6] = len(dr[7])
    dr[7] = dr[7] + [row]
    st.floor, st.floor_applied, st.floor_state = (sid, 16), 1, "fallen"


def levels(w, st, fx, sites, sid, origin, itype, gtype, a, bmd):
    """9 (amends P6-04 8.4), capped at LEVELS_MAX."""
    k = sites[sid]["kind"]
    if k == s4.SITE_TOMB:
        v = 1 + (gtype != 0) + (itype != 0)
    elif k == s4.SITE_BARROW:
        v = 1 + (s4.dead_of(w.events[st.d.keys[sid][1]]) >= 2 * bmd) + (itype != 0)
    elif origin == s4.ORIGIN_MINE:
        v = 1 + fx.depth.get(sid, 0)
    elif origin == s4.ORIGIN_FORTRESS:
        v = 1 + (w.settlements[sites[sid]["settlement"]]["kind"] >= 4) + (itype != 0) + a
    elif origin == s4.ORIGIN_SANCTUM:
        v = 1 + (itype != 0) + a
    elif origin == s4.ORIGIN_LAIR:
        v = 1 + 2 * (itype in (2, 3)) + (itype in (6, 7)) + a
    else:
        raise AssertionError(origin)
    return min(int(v), s4.LEVELS_MAX)


# ---------------------------------------------------------------------------
# 14: reader checks on stored rows (the new and amended ones this reference can state without the C++)
# ---------------------------------------------------------------------------

def prize_problem(w, st_rows, tp, ts, meta=None):
    """P1, P2, P3, P5 and the amended S1 on stored rows, then round 2's meta check: the first failure or None. st_rows:
    dict of the five tables; meta: the world's meta (default w.meta)."""
    ds, dg, pz = st_rows["derived_site"], st_rows["dungeon"], st_rows["dungeon_prize"]
    meta = w.meta if meta is None else meta
    if "sites" not in w.stages:
        for name in ("derived_site", "site_layout", "dungeon", "event_site"):
            if st_rows[name]:
                return "%s: rows in a world without sites" % name
        return "dungeon_prize: rows in a world without sites" if pz else None
    H = max(w.sites) if w.sites else 0
    seen_den = False
    for k, r in enumerate(ds):   # S1 (amended): kinds 11 to 16, every den id above every kind 11 to 15 id
        seen_den = seen_den or r[1] == SITE_DEN
        if r[0] != H + 1 + k or not (11 <= r[1] <= 16) or (seen_den and r[1] != SITE_DEN):
            return "derived_site: s%d is out of place" % r[0]
    dsites = {r[0] for r in dg}
    prev = None
    for k, r in enumerate(pz):   # P1: ids from 1, ascending (site, rank: artifacts, hoard, lesser prizes)
        pid, site, kind, sub, ref, q, worth, civ, fig, se = r
        ok = pid == k + 1 and site in dsites and 1 <= kind <= 4
        ok = ok and ((kind == 1 and 1 <= sub <= 3) or (kind == 2 and sub == 0) or (kind in (3, 4) and 1 <= sub <= 5))
        ok = ok and ((kind == 3 and 1 <= q <= 3) or (kind != 3 and q == 0))
        ok = ok and ((kind in (2, 4) and worth >= 1) or (kind in (1, 3) and worth == 0))
        key = (site, min(kind, 3), ref if kind == 1 else 0)
        ok = ok and (prev is None or key > prev or (kind in (3, 4) and key[:2] == prev[:2]))
        if not ok:
            return "dungeon_prize: p%d is out of place" % pid
        prev = key
    count = {}
    for r in pz:
        if r[2] == 1:
            count[r[4]] = count.get(r[4], 0) + 1
    fx = Facts(w)
    qual = []
    for a in sorted(fx.open):
        h = fx.open[a]
        if h["state"] == 4 or (tp["ended_temple_relics"] == 1 and h["state"] == 6 and h["site"] in w.sites and
                               w.sites[h["site"]]["kind"] == 6 and site_ended(w, h["site"])):
            qual.append(a)
    for a in qual:
        if count.get(a, 0) != 1:
            return "dungeon_prize: artifact a%d is a prize %d times" % (a, count.get(a, 0))
    for a, n in sorted(count.items()):
        if n != 1:
            return "dungeon_prize: artifact a%d is a prize %d times" % (a, n)
    for r in pz:
        if r[2] == 2:
            m = w.monsters.get(r[4])
            if m is None or m["lair"] != r[1]:
                return "dungeon_prize: p%d holds the hoard of m%d away from its lair" % (r[0], r[4])
    for r in dg:
        if r[4] in (5, 6):
            less = [p for p in pz if p[1] == r[0] and p[2] in (3, 4)]
            if not less or r[5] != less[0][0] or (r[4] == 5) != (less[0][2] == 3):
                return "dungeon: s%d has a bad lesser goal" % r[0]
    # round 2 (L-P10): prizes.floor_applied is 0 or 1, and 1 only when prizes.floor_item is 1 (reading R2-5: the
    # message is the reference's; the C++ tests require a refusal, not its text)
    fa = meta.get(META_FLOOR_APPLIED)
    if fa is not None and (fa not in ("0", "1") or (fa == "1" and meta.get("prizes.floor_item") != "1")):
        return "meta: %s is %s with prizes.floor_item %s" % (META_FLOOR_APPLIED, fa, meta.get("prizes.floor_item"))
    return None


def meta_of(tp, st):
    """The 36 `prizes.*` meta keys this reference expects (L-P9, round 2)."""
    m = {"prizes." + n: str(tp.get(n, OPTIONAL.get(n, 0))) for n, _lo, _hi, _v in FIELDS}
    m[META_FLOOR_APPLIED] = str(st.floor_applied)
    return m


def stored_of(st):
    return {"derived_site": st.rows(), "site_layout": list(st.layout), "dungeon": list(st.dungeons),
            "event_site": list(st.links), "dungeon_prize": list(st.prizes)}


# ---------------------------------------------------------------------------
# 15: [derived_sites] of report v7
# ---------------------------------------------------------------------------

def derived_lines(w, st):
    d = s4.Derived()
    d.rows, d.keys, d.rest = st.rows(), st.d.keys, st.d.rest
    d.dungeons, d.links = st.dungeons, st.links
    base = s4.derived_lines(w, d, st.d.fallbacks)
    out = []
    i = [sum(1 for r in st.dungeons if r[2] == k) for k in range(0, 8)]
    g = [sum(1 for r in st.dungeons if r[4] == k) for k in range(0, 7)]
    for ln in base:
        if ln.startswith("dungeon_inhabitants = "):
            ln = "dungeon_inhabitants = %s" % "/".join(str(x) for x in i)
        elif ln.startswith("dungeon_goals = "):
            ln = "dungeon_goals = %s" % "/".join(str(x) for x in g)
        if ln.startswith("event_site_rows = "):
            pz = st.prizes
            items = [p for p in pz if p[2] == PRIZE_ITEM]
            caches = [p for p in pz if p[2] == PRIZE_CACHE]
            worths = [p[6] for p in caches]
            q = st.qualifying
            out += ["dens = %d/%d" % (len(st.dens), st.den_fallbacks),
                    "lost_artifacts = %d/%d/%d/%d" % (len(q), sum(1 for a in q if a in st.laid),
                                                      sum(1 for a in q if a in st.carried), sum(1 for a in q if a in st.denned)),
                    "fallen_temples = %d" % sum(1 for r in st.dungeons if r[0] in st.temples),
                    "prizes = %d" % len(pz),
                    "prizes_by_kind = %s" % "/".join(str(sum(1 for p in pz if p[2] == k)) for k in range(1, 5)),
                    "prize_items_by_class = %s" % "/".join(str(sum(1 for p in items if p[3] == k)) for k in range(1, 6)),
                    "prize_items_by_quality = %s" % "/".join(str(sum(1 for p in items if p[5] == k)) for k in range(1, 4)),
                    "prize_caches_by_kind = %s" % "/".join(str(sum(1 for p in caches if p[3] == k)) for k in range(1, 6)),
                    "prize_cache_worth = %d/%d/%d" % (sum(worths), s4.pq(worths, 50), max(worths) if worths else 0),
                    "dungeons_with_prize = %d" % (sum(1 for r in st.dungeons if r[4] != 0) * 1000 // len(st.dungeons)
                                                  if st.dungeons else 0),
                    "floor_item = %d" % st.floor_applied]
        out.append(ln)
    return out


# ---------------------------------------------------------------------------
# 16: glyph 33
# ---------------------------------------------------------------------------

def den_body(dx, dy):
    return (abs(dx) == 2 and dy in (0, 1)) or (dy == -1 and abs(dx) <= 1)


def den_glyph():
    """16: radius 3, the body, then P6-04 16.1's outline rule (a class-0 cell with a 4-neighbour of class 2 is ink)."""
    r = 3
    n = 2 * r + 1
    cells = [2 if den_body(i - r, j - r) else 0 for j in range(n) for i in range(n)]
    out = list(cells)
    for j in range(n):
        for i in range(n):
            if cells[j * n + i]:
                continue
            for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if 0 <= i + a < n and 0 <= j + b < n and cells[(j + b) * n + i + a] == 2:
                    out[j * n + i] = 3
    return r, out


def den_rows():
    r, cells = den_glyph()
    n = 2 * r + 1
    return tuple("".join(".hFK"[cells[j * n + i]] for i in range(n)) for j in range(n))


def glyph_lines():
    out = ["glyph %d den row %d %s" % (GLYPH_DEN, k, row) for k, row in enumerate(den_rows())]
    _r, cells = den_glyph()
    out.append("glyph %d counts %d %d %d" % (GLYPH_DEN, cells.count(1), cells.count(2), cells.count(3)))
    out.append("glyph %d colour %d %d %d" % ((GLYPH_DEN,) + MARKER_DEN))
    return out


# ---------------------------------------------------------------------------
# Table hashes (the `hash --detail` convention)
# ---------------------------------------------------------------------------

def table_hash(ncols, rows):
    return s4.table_hash(ncols, [tuple(r) for r in rows])


def table_hashes(st):
    return [("derived_site", table_hash(9, st.rows())), ("site_layout", table_hash(2, st.layout)),
            ("dungeon", table_hash(7, st.dungeons)), ("event_site", table_hash(3, st.links)),
            ("dungeon_prize", table_hash(10, st.prizes))]


def range_hashes(w, rows_ds, rows_sl, rows_es, L):
    """Invariant 2's row ranges: derived_site ids <= L, site_layout sites <= L, event_site links 1 to 3 at sites <= L
    (reading R-8: a den's own link-1 row is new, so 17 item 2 is read for P6-04's sites only)."""
    return [("derived_site", table_hash(9, [r for r in rows_ds if r[0] <= L])),
            ("site_layout", table_hash(2, [r for r in rows_sl if r[0] <= L])),
            ("event_site", table_hash(3, [r for r in rows_es if 1 <= r[2] <= 3 and r[1] <= L]))]


# ---------------------------------------------------------------------------
# The hand-made grids (worldgen/tests/data/prizes/grids.txt)
# ---------------------------------------------------------------------------

def _kv(tokens):
    out = {}
    for tok in tokens:
        k, v = tok.split("=", 1)
        out[k] = v
    return out


def _opt(v):
    return None if v in (None, "-") else int(v)


def parse_grids(path=GRIDS):
    """[(name, World, sites tuning, prizes tuning, expects)] in file order; format at the head of grids.txt."""
    grids = []
    cur = None
    block, rows = None, []
    with open(path, encoding="ascii") as f:
        lines = [ln.rstrip("\n") for ln in f]

    def close_block():
        nonlocal block, rows
        w = cur[1]
        flat = "".join(rows)
        if len(rows) != w.N or len(flat) != w.N * w.N:
            raise ValueError("grid %s: block %s is not %d x %d" % (cur[0], block, w.N, w.N))
        if block == "regions":
            w.region = [int(ch, 36) for ch in flat]
        elif block == "water":
            w.water = [{".": 0, "r": 1, "o": 2, "~": 3}[ch] for ch in flat]
        block, rows = None, []

    def finish():
        if cur is None:
            return
        w = cur[1]
        if getattr(w, "derived_from", False):
            grids.append(cur)
            return
        N = w.N
        if w.water is None:
            w.water = [0] * (N * N)
        w.walk = [1] * (N * N)
        w.elev = [0] * (N * N)
        for c, r in enumerate(w.region):
            if r == 0:
                continue
            x, y = c % N, c // N
            b = w.bounds.get(r)
            w.bounds[r] = (x, y, x, y) if b is None else (min(b[0], x), min(b[1], y), max(b[2], x), max(b[3], y))
        for r in w.bounds:
            w.rseed.setdefault(r, w.xy(min(c for c in range(N * N) if w.region[c] == r)))
        w.holdings.sort(key=lambda h: (h["artifact"], h["seq"]))
        w.ruled.sort(key=lambda r: (r[1], r[4], r[0]))
        for (_r, _b), v in w.pops.items():
            v.sort()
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
            finish()
            kvg = _kv(rest[1:])
            if "from" in kvg:   # a variant: a copy of an earlier grid's world and tunings, its own expects
                import copy
                base = [g for g in grids if g[0] == kvg["from"]][0]
                cur = (rest[0], copy.deepcopy(base[1]), dict(base[2]), dict(base[3]), [])
                cur[1].derived_from = True
            else:
                w = extend(s4.World())
                w.stages = ["history", "routes", "sites"]
                cur = (rest[0], w, s4.shipped_tuning(), r1_tuning(), [])   # round 2: the grids' base is the r1 table
            continue
        w, ts, tp, expects = cur[1], cur[2], cur[3], cur[4]
        if head == "size":
            w.N = int(rest[0])
            continue
        if head == "seed":
            w.seed = int(rest[0])
            continue
        if head == "end":
            w.E = int(rest[0])
            continue
        if head in ("regions", "water"):
            block, rows = head, []
            continue
        if head == "expect":
            expects.append(" ".join(rest))
            continue
        kv = _kv(rest)
        g = lambda k, dft=0: int(kv.get(k, dft))   # noqa: E731
        if head == "tuning":
            for k, v in kv.items():
                if k in tp:
                    tp[k] = int(v)
                elif k in ts:
                    ts[k] = int(v)
                else:
                    raise ValueError("unknown tuning field %s" % k)
        elif head == "settlement":
            sid, x, y = g("id"), g("x"), g("y")
            w.settlements[sid] = dict(x=x, y=y, region=w.region[y * w.N + x], founded=g("founded"),
                                      ruined=_opt(kv.get("ruined")), ruin_event=g("ruin_event"), owner=g("owner"),
                                      kind=g("kind", 3))
            w.pop[sid] = g("population")
            w.sending[sid] = g("ending")
        elif head == "census":
            w.census.setdefault(g("settlement"), []).append((g("year"), g("population")))
            w.census[g("settlement")].sort()
        elif head == "site":
            sid, x, y = g("id"), g("x"), g("y")
            w.sites[sid] = dict(kind=g("kind"), region=w.region[y * w.N + x], x=x, y=y, settlement=g("settlement"),
                                civ=g("civ"), monster=g("monster"), origin_year=g("origin_year"),
                                origin_event=g("origin_event"))
            w.site_end[sid] = (_opt(kv.get("ended")), g("ending_event"), g("ending"))
        elif head == "event":
            e = s4.Event(g("id"), g("year"), g("kind"), g("region"))
            for k2, v in kv.items():
                if k2.startswith("r."):
                    e.roles[k2[2:]] = [int(x) for x in v.split(",")]
                elif k2.startswith("v."):
                    e.values[k2[2:]] = int(v)
                elif k2 == "causes":
                    e.causes = sorted(int(x) for x in v.split(","))
            w.events[e.id] = e
        elif head == "figure":
            w.figures[g("id")] = dict(role=g("role"), status=g("status"), civ=g("civ"), died=_opt(kv.get("died")),
                                      death_event=g("death_event"), death_region=g("death_region"),
                                      death_settlement=g("death_settlement"))
        elif head == "monster":
            w.monsters[g("id")] = dict(kind=g("kind", 1), lair=g("lair"), status=g("status"), hoard=g("hoard"))
            w.mdeath[g("id")] = g("death_event")
        elif head == "monsterkind":
            w.wake[g("id")] = g("wake")
            w.kind_name[g("id")] = kv.get("name", "k%d" % g("id"))
        elif head == "beast":
            w.beasts[g("id")] = dict(menace=g("menace"), plural=kv.get("plural", "b%d" % g("id")))
        elif head == "pop":
            w.pops.setdefault((g("region"), g("beast")), []).append((g("year"), g("count")))
        elif head == "holding":
            a, sq = g("artifact"), g("seq", 1)
            w.holdings.append(dict(artifact=a, seq=sq, to=_opt(kv.get("to")), state=g("state"), type=g("type"),
                                   holder=g("holder"), region=g("region"), settlement=g("settlement"), site=g("site"),
                                   x=g("x"), y=g("y"), event=g("event")))
            w.hfrom[(a, sq)] = g("from")
        elif head == "artifact":
            w.artifacts[g("id")] = dict(civ=g("civ"), god=g("god"), maker_civ=g("maker_civ"), made_event=g("made_event"))
            w.artifact_god[g("id")] = g("god")
        elif head == "god":
            w.god_camp[g("id")] = g("camp")
        elif head == "faction":
            w.factions[g("id")] = g("status")
        elif head == "book":
            w.books[g("id")] = g("author")
        elif head == "border":   # round 2 (L-P11): a region_border row
            a, b = g("a"), g("b")
            w.borders.add((min(a, b), max(a, b)))
        elif head == "ruled":
            w.ruled.append((g("figure"), g("civ"), g("since"), _opt(kv.get("until")), g("since_event"), g("until_event")))
        else:
            raise ValueError("unknown line: %s" % ln)
    finish()
    return grids


def grid_result_lines(name, w, ts, tp):
    tag = "grid %s" % name
    st = derive(w, ts, tp)
    out = ["%s L %d" % (tag, st.L)]
    for r in st.dens:
        out.append("%s den %s level %d" % (tag, " ".join(str(v) for v in r), st.den_level[r[0]]))
    out.append("%s den_fallbacks %d" % (tag, st.den_fallbacks))
    for a in st.qualifying:
        how = ("laid %d" % st.laid[a]) if a in st.laid else ("carried %d" % st.carried[a]) if a in st.carried else \
            ("denned %d" % st.denned[a])
        out.append("%s lost %d %s" % (tag, a, how))
    for sid in sorted(st.tenant_rule):
        out.append("%s tenant %d %s" % (tag, sid, st.tenant_rule[sid]))
    for sid in sorted(st.yielded):
        out.append("%s sources %d %s" % (tag, sid, " ".join("%d%s" % (i, "+" if y else "-") for i, y in st.yielded[sid]) or "-"))
    for r in st.dungeons:
        out.append("%s dungeon %s" % (tag, " ".join(str(v) for v in r)))
    for r in st.prizes:
        out.append("%s prize %s" % (tag, " ".join(str(v) for v in r)))
    for r in st.links:
        if r[1] > st.L or r[2] == LINK_CARRIED:
            out.append("%s link %d %d %d" % ((tag,) + tuple(r)))
    out.append("%s floor %s" % (tag, ("%d %d" % st.floor) if st.floor else "- " + st.floor_state))
    p = prize_problem(w, stored_of(st), tp, ts, meta_of(tp, st))
    if p is not None:
        raise SystemExit("grid %s: the reference's own rows fail its reader: %s" % (name, p))
    for b in invariants(w, ts, tp, st):
        raise SystemExit("grid %s: invariant: %s" % (name, b))
    out += ["%s report %s" % (tag, ln) for ln in derived_lines(w, st)[DERIVED_KEYS.index("dungeon_inhabitants") + 1:]]
    return out


def expect_match(line, pattern):
    """An `expect` line against a result line (without its `grid <name> ` prefix): tokens equal, `*` matches any."""
    a, b = line.split(), pattern.split()
    return len(a) == len(b) and all(y == "*" or x == y for x, y in zip(a, b))


def grid_lines(grids=None):
    grids = grids if grids is not None else parse_grids()
    out = []
    for name, w, ts, tp, _e in grids:
        out += grid_result_lines(name, w, ts, tp)
    return out


def check_expects(grids=None):
    """Every `expect` line of a grid matches exactly one of its result lines; returns the failures."""
    grids = grids if grids is not None else parse_grids()
    bad = []
    for name, w, ts, tp, expects in grids:
        res = [ln[len("grid %s " % name):] for ln in grid_result_lines(name, w, ts, tp)]
        for e in expects:
            if e.startswith("!"):
                t = e[1:].split()
                if any(expect_match(" ".join(r.split()[:len(t)]), e[1:]) for r in res):
                    bad.append("grid %s: expect '%s' matched" % (name, e))
                continue
            if sum(1 for r in res if expect_match(r, e)) != 1:
                bad.append("grid %s: expect '%s' not matched (results: %s)" % (name, e, [r for r in res if r.split()[0] == e.split()[0]]))
    return bad


# ---------------------------------------------------------------------------
# 17: invariants on the stage's rows
# ---------------------------------------------------------------------------

def invariants(w, ts, tp, st):
    bad = []
    fx = Facts(w)
    N = w.N
    pz = st.prizes
    kinds = {}
    for p in pz:
        if p[2] == PRIZE_ARTIFACT:
            kinds.setdefault(p[4], []).append(p)
    # 3: every lost relic is a prize, once
    for a in st.qualifying:
        if len(kinds.get(a, [])) != 1:
            bad.append("3: artifact a%d is a prize %d times" % (a, len(kinds.get(a, []))))
            continue
        p = kinds[a][0]
        h = fx.open[a]
        if p[3] == CARRIED:
            L = p[1]
            s = w.sites.get(L)
            near = {h["region"]}
            if tp.get("lure_neighbours", 0) == 1:
                near |= {b for a2, b in w.borders if a2 == h["region"]} | {a2 for a2, b in w.borders if b == h["region"]}
            if s is None or s["kind"] != 1 or s["region"] not in near or \
                    s4.octile5(s["x"] - h["x"], s["y"] - h["y"]) > 5 * tp["lure_cells"] or \
                    not any(w.monsters[m]["lair"] == L and living_near(w, m) for m in w.monsters):
                bad.append("3: carried a%d not at a living monster's lair within lure_cells" % a)
        elif p[3] == DENNED:
            den = [r for r in st.dens if r[0] == p[1]][0]
            lv = st.den_level[den[0]]
            if lv <= 0 and s4.octile5(den[3] - h["x"], den[4] - h["y"]) > 5 * tp["den_max_cells"]:
                bad.append("3: den s%d of a%d beyond den_max_cells" % (den[0], a))
    for a, ps in kinds.items():
        if len(ps) != 1:
            bad.append("6: artifact a%d in %d dungeons" % (a, len(ps)))
    # 4: tenants (reported, not failed, when T4)
    # 5: lesser prizes
    dg = {r[0]: r for r in st.dungeons}
    for sid, r in dg.items():
        less = [p for p in pz if p[1] == sid and p[2] in (PRIZE_ITEM, PRIZE_CACHE)]
        other = [p for p in pz if p[1] == sid and p[2] in (PRIZE_ARTIFACT, PRIZE_HOARD)]
        if len(less) > tp["lesser_max"]:
            bad.append("5: s%d holds %d lesser prizes" % (sid, len(less)))
        if less and (other or r[4] not in (5, 6)):
            bad.append("5: s%d holds lesser prizes beside a goal" % sid)
        if r[4] in (5, 6) and (not less or r[5] != less[0][0] or (r[4] == 5) != (less[0][2] == PRIZE_ITEM)):
            bad.append("5: s%d has a bad lesser goal" % sid)
    # 6: one hoard, one dungeon
    hoards = {}
    for p in pz:
        if p[2] == PRIZE_HOARD:
            hoards[p[4]] = hoards.get(p[4], 0) + 1
            if w.monsters[p[4]]["lair"] != p[1]:
                bad.append("6: hoard of m%d away from its lair" % p[4])
    for m, n in hoards.items():
        if n != 1:
            bad.append("6: hoard of m%d in %d dungeons" % (m, n))
    # 7: ranges
    for p in pz:
        if p[6] > tp["worth_max"]:
            bad.append("7: p%d worth above worth_max" % p[0])
    for r in st.dungeons:
        if not 1 <= r[6] <= s4.LEVELS_MAX:
            bad.append("7: s%d levels %d" % (r[0], r[6]))
        if r[2] not in range(0, 8) or r[4] not in range(0, 7):
            bad.append("7: s%d codes" % r[0])
    for r in st.dens:
        c = w.cell(r[3], r[4])
        if w.water[c] != 0 or w.region[c] != r[2]:
            bad.append("S4: den s%d off dry ground of its region" % r[0])
        if r[0] <= st.L:
            bad.append("S1: den s%d not above L" % r[0])
    # round 2 (L-P10): the floor item
    arts_items = [p for p in pz if p[2] in (PRIZE_ARTIFACT, PRIZE_ITEM)]
    if st.floor_applied and (tp.get("floor_item", 0) != 1 or len(arts_items) != 1 or arts_items[0][2] != PRIZE_ITEM):
        bad.append("floor: applied but the world holds %d artifact or item rows" % len(arts_items))
    if tp.get("floor_item", 0) == 1 and not arts_items and st.floor_state != "no_pair":
        bad.append("floor: no artifact or item and the floor did not apply (%s)" % st.floor_state)
    if tp.get("floor_item", 0) == 1 and not arts_items:   # L-P10a: then no fallen fortress could take source 16
        for r in st.dungeons:
            nl = sum(1 for p in pz if p[1] == r[0] and p[2] in (PRIZE_ITEM, PRIZE_CACHE))
            if r[1] == s4.ORIGIN_FORTRESS and r[4] in (0, 6) and nl < tp["lesser_max"]:
                bad.append("floor: s%d is a fallen fortress below lesser_max and no item was laid" % r[0])
    meta = meta_of(tp, st)
    if prize_problem(w, stored_of(st), tp, ts, meta) is not None:
        bad.append("reader: " + prize_problem(w, stored_of(st), tp, ts, meta))
    _ = N
    return bad


# ---------------------------------------------------------------------------
# Golden file and vectors
# ---------------------------------------------------------------------------

DRAW_SEEDS = (0, 42)


def vector_lines():
    out = []
    for s in DRAW_SEEDS:
        kz = prize_key(s)
        out.append("prize_key %d %d" % (s, kz))
        for w0, a, b, k in ((1, 100, 1, 0), (1, 100, 15, 0), (2, 100, 1, 0), (2, 7, 9, 0), (3, 100, 0, 0), (3, 100, 0, 1)):
            u = s4.draw(kz, w0, a, b, k)
            out.append("prize_draw %d %d %d %d %d %d pick1000 %d" % (s, w0, a, b, k, u, nr.pick(u, 1000)))
        kp = s4.place_key(s)
        for key, level in ((1, 0), (1, 1), (17, 0)):
            out.append("den_place_draw %d %d %d %d" % (s, key, level, s4.draw(kp, SITE_DEN, key, 0, level)))
    for u in (0, (1 << 32) - 1, 1 << 63, (1 << 64) - 1):
        out.append("chance %d %s %s %s" % (u, *("1" if chance(u, p) else "0" for p in (0, 500, 1000))))
    return out


def data_lines():
    out = []
    t = shipped_tuning()
    for name, lo, hi, _v in FIELDS:
        for v in (lo - 1, hi + 1):
            out.append("data %s %d %s" % (name, v, tuning_messages(dict(t, **{name: v}))[0]))
    for name in ("lure_cells", "long_reign_years"):
        tt = dict(t)
        del tt[name]
        out.append("data missing-%s %s" % (name, tuning_messages(tt)[0]))
    return out


def world_lines(name, path, tname):
    ts, tp = tuning_for(tname)
    w = load_world(path)
    st = derive(w, ts, tp)
    check_p604(w, st, name)
    out = ["case %s rows %d %d %d %d %d" % (name, len(st.rows()), len(st.layout), len(st.dungeons), len(st.links), len(st.prizes))]
    out += ["case %s table %s %s" % (name, n, h) for n, h in table_hashes(st)]
    out += ["case %s %s" % (name, ln) for ln in derived_lines(w, st)]
    out.append("case %s meta %s %d" % (name, META_DEN, st.den_fallbacks))
    m = meta_of(tp, st)
    out += ["case %s meta %s %s" % (name, k, m[k]) for k in ("prizes.lure_neighbours", "prizes.floor_item", META_FLOOR_APPLIED)]
    return out


def check_p604(w, st, name):
    """A 0.47.0 world's stored P6-04 rows must be P6-04's replay (the input of this stage); a 0.48.0 world's rows up to
    L, its site_layout rows up to L and its event_site rows of links 1 to 3 (invariant 2)."""
    if w.stored is None:
        return
    d = st.d
    L = st.L
    if [tuple(r) for r in w.stored["derived_site"] if r[0] <= L] != [tuple(r) for r in d.rows]:
        fatal("%s: the stored P6-04 derived_site rows differ from P6-04's replay" % name)
    if [tuple(r) for r in w.stored["site_layout"] if r[0] <= L] != [tuple(r) for r in d.layout]:
        fatal("%s: the stored P6-04 site_layout rows differ from P6-04's replay" % name)
    if [tuple(r) for r in w.stored["event_site"] if 1 <= r[2] <= 3 and r[1] <= L] != [tuple(r) for r in d.links]:
        fatal("%s: the stored P6-04 event_site rows differ from P6-04's replay" % name)


def golden_text(inputs=INPUTS):
    L = ["# P6-04a dungeon prizes: golden vectors (docs/specs/p6-04a-dungeon-prizes.md r1, 20.5; rulings L-P1 to L-P5).",
         "# Written by worldgen/tests/reference/p6_04a_prizes_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.47.0 input worlds (the stage changes no history byte and no P6-04 row, so a 0.47.0",
         "# world is its exact input), generated by `p6_04a_prizes_reference.py inputs`; tuning: the spec's shipped values",
         "# of 10 and the prizes-small values of 20.4 (worldgen/tests/data/prizes/derive/prizes.toml).",
         "# Round 2 (2026-12-15): L-P10 and L-P11, the shipped values of the rulings; grids on the r1 table of 10.",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant stream %d %s" % (STREAM_PRIZE_NUMBER, STREAM_PRIZE), "constant streams %d" % STREAM_COUNT,
         "constant site_kind_den %d" % SITE_DEN, "constant glyph_den %d" % GLYPH_DEN, "constant meta %s" % META_DEN,
         "constant meta_floor %s" % META_FLOOR_APPLIED, "constant meta_prizes %d" % len(META_PRIZES)]
    L += ["code inhabitant %d %s" % (k, v or "-") for k, v in sorted(INHABITANT_WORDS.items())]
    L += ["code goal %d %s" % (k, v or "-") for k, v in sorted(GOAL_WORDS.items())]
    L += ["code link %d carried" % LINK_CARRIED]
    L += ["code prize %d %s" % kv for kv in sorted(PRIZE_WORDS.items())]
    L += ["code class %d %s" % kv for kv in sorted(CLASS_WORDS.items())]
    L += ["code quality %d %s" % (k, v or "-") for k, v in sorted(QUALITY_WORDS.items())]
    L += ["code cache %d %s" % kv for kv in sorted(CACHE_WORDS.items())]
    L += ["code source %d %s" % kv for kv in sorted(SOURCE_WORDS.items())]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    if tuning_of_root(DATA_DIR) != small_tuning():
        fatal("worldgen/tests/data/prizes/derive/prizes.toml is not the prizes-small tuning of 20.4")
    L += ["absent %s %d" % (n, OPTIONAL[n]) for n in FIELD_NAMES if n in OPTIONAL]
    L += ["small %s %d" % (n, small_tuning()[n]) for n in FIELD_NAMES]
    L += ["derived_key %s" % k for k in DERIVED_KEYS]
    L += data_lines() + vector_lines() + glyph_lines()
    L += grid_lines()
    for name, tname, _root, _seed, _size in GOLDEN_CASES:
        path = os.path.join(inputs, "%s.db" % name)
        if not os.path.exists(path):
            fatal("missing input world %s (run `inputs`)" % path)
        L += world_lines(name, path, tname)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# Input worlds (0.47.0) and the identity golden
# ---------------------------------------------------------------------------

def root_of(name):
    if name == "shipped":
        return os.path.join(REPO, "game", "data")
    return os.path.join(OUT, "roots", name)


def make_roots():
    import shutil
    import p6_03_routes_reference as r3
    r3.OUT = OUT
    for name in ("roads-small", "roads-sea"):
        r3.make_root(name)
    dst = root_of("sites-small")   # P6-04 23.4: roads-small with the sites fixture tuning
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(root_of("roads-small"), dst)
    shutil.copyfile(SITES_FIXTURE, os.path.join(dst, "derive", "sites.toml"))


def cmd_inputs(argv):
    cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_047
    out = argv[argv.index("--out") + 1] if "--out" in argv else INPUTS
    jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else 5
    os.makedirs(out, exist_ok=True)
    make_roots()
    cases = [(n, root, s, z, ()) for n, _t, root, s, z in GOLDEN_CASES] + list(EXTRA_INPUTS) + \
        [(n, root, s, z, ()) for n, root, s, z in IDENTITY_CASES]
    todo = []
    for name, root, seed, size, extra in cases:
        p = os.path.join(out, name + ".db")
        if not os.path.exists(p) and p not in [x[0] for x in todo]:
            todo.append((p, [cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data", root_of(root),
                             "--out", p] + list(extra)))
    todo.sort(key=lambda x: "2048" not in x[0])
    running, bad = [], 0
    while todo or running:
        while todo and len(running) < jobs:
            p, cmd = todo.pop(0)
            running.append((p, subprocess.Popen(cmd, stdout=subprocess.DEVNULL)))
        p, proc = running.pop(0)
        if proc.wait() != 0:
            print("generate failed: %s" % p)
            bad += 1
    return 1 if bad else 0


MOVED_TABLES = ("derived_site", "site_layout", "dungeon", "event_site", "dungeon_prize")


def detail_lines(path, cli=CLI_047):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    out = []
    for ln in r.stdout.splitlines():
        if ln.startswith("file ") or ln.startswith("table meta ") or ln.startswith("schema "):
            continue
        if any(ln.startswith("table %s " % t) for t in MOVED_TABLES):
            continue
        out.append(ln)
    return out


def identity_text(inputs=INPUTS, cli=CLI_047):
    L = ["# P6-04a identity golden (docs/specs/p6-04a-dungeon-prizes.md 20.5, invariants 1 and 2, ruling L-P4).",
         "# Recorded by the test writer from generator 0.47.0 (schema 24) before the P6-04a change, with worldgen-cli",
         "# 0.47.0 linux-gcc-release, from the input worlds of `p6_04a_prizes_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# Lines: <case> <hash --detail line> without `file`, `schema`, `table meta` and the tables this stage writes",
         "# (`derived_site`, `site_layout`, `dungeon`, `event_site`, `dungeon_prize`): every history table, every layer,",
         "# `land_mark` (P6-05) and `road` (P6-03); then <case> range <table> <sha256> of P6-04's rows of invariant 2 in the",
         "# `hash --detail` convention (`derived_site` ids <= L, `site_layout` sites <= L, `event_site` rows of links 1 to",
         "# 3 at sites <= L; L the largest id of kinds 11 to 15, else the largest `site` id); then <case> L <L>; then <case> history <level>",
         "# <sha256 of `report --history --level <level>` without its generator_version line>. Never re-recorded."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        path = os.path.join(inputs, name + ".db")
        for ln in detail_lines(path, cli):
            L.append("%s %s" % (name, ln))
        w = s4.load_world(path)
        ds = w.stored["derived_site"]
        H = max(w.sites) if w.sites else 0
        Lid = max([r[0] for r in ds if 11 <= r[1] <= 15] + [H])
        for t, h in range_hashes(w, ds, w.stored["site_layout"], w.stored["event_site"], Lid):
            L.append("%s range %s %s" % (name, t, h))
        L.append("%s L %d" % (name, Lid))
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True)
            txt = b"\n".join(x for x in r.stdout.split(b"\n") if b"generator_version" not in x)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(txt).hexdigest()))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world, dump, selfcheck
# ---------------------------------------------------------------------------

def stats(w, st):
    q = st.qualifying
    fx = Facts(w)
    own = sum(1 for a, L in st.carried.items() if w.sites[L]["region"] == fx.open[a]["region"])
    tenants = [r for r in st.dungeons if r[0] in st.tenant_rule]
    return dict(dens=len(st.dens), den_fb=st.den_fallbacks, qualifying=len(q),
                laid=sum(1 for a in q if a in st.laid), carried=sum(1 for a in q if a in st.carried),
                denned=sum(1 for a in q if a in st.denned),
                t1=sum(1 for s in st.tenant_rule.values() if s == "T1"), t2=sum(1 for s in st.tenant_rule.values() if s == "T2"),
                t3=sum(1 for s in st.tenant_rule.values() if s == "T3"), t4=sum(1 for s in st.tenant_rule.values() if s == "T4"),
                tenanted=len(tenants), temples=len(st.temples),
                dungeons=len(st.dungeons), with_prize=sum(1 for r in st.dungeons if r[4] != 0),
                content=sum(1 for r in st.dungeons if r[2] != 0 or r[4] != 0),
                art_goal=sum(1 for r in st.dungeons if r[4] == 1),
                items=sum(1 for p in st.prizes if p[2] == PRIZE_ITEM), caches=sum(1 for p in st.prizes if p[2] == PRIZE_CACHE),
                goals=[sum(1 for r in st.dungeons if r[4] == k) for k in range(7)],
                lvl3=sum(1 for r in st.dungeons if r[6] >= 3),
                carried_own=own, carried_nb=len(st.carried) - own, floor=st.floor_state)


def check_world(path, tname, cli=None):
    ts, tp = tuning_for(tname)
    w = load_world(path)
    bad = []
    ran = getattr(w, "stored_prizes", None) is not None
    st = derive(w, ts, tp)
    if w.stored is not None:
        try:
            check_p604(w, st, path)
        except SystemExit as e:
            bad.append(str(e))
    if ran:
        want = stored_of(st)
        got = dict(w.stored, dungeon_prize=w.stored_prizes)
        for name in MOVED_TABLES:
            a, b = [tuple(r) for r in got[name]], [tuple(r) for r in want[name]]
            for x, y in zip(a, b):
                if x != y:
                    bad.append("%s differs: stored %s / reference %s" % (name, x, y))
                    break
            if len(a) != len(b):
                bad.append("%s: %d stored rows, %d by the reference" % (name, len(a), len(b)))
        if w.meta.get(META_DEN) != str(st.den_fallbacks):
            bad.append("meta %s %r, the reference %d" % (META_DEN, w.meta.get(META_DEN), st.den_fallbacks))
        m = meta_of(tp, st)
        for k in META_PRIZES:
            if w.meta.get(k) != m[k]:
                bad.append("meta %s %r, the reference %s" % (k, w.meta.get(k), m[k]))
        stray = sorted(k for k in w.meta if k.startswith("prizes.") and k not in META_PRIZES)
        if stray:
            bad.append("meta: unexpected keys %s" % stray)
        p = prize_problem(w, got, tp, ts)
        if p:
            bad.append("reader: " + p)
    bad += invariants(w, ts, tp, st)
    if cli and ran:
        r = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True)
        txt = r.stdout.splitlines()
        if not txt or txt[0] != REPORT_HEADER:
            bad.append("report header %r" % (txt[0] if txt else ""))
        want = derived_lines(w, st)
        if "[derived_sites]" not in txt:
            bad.append("report has no [derived_sites]")
        else:
            k = txt.index("[derived_sites]")
            got = txt[k:k + len(want)]
            if got != want:
                bad.append("report [derived_sites] differs: %s" % [x for x in zip(got, want) if x[0] != x[1]][:3])
    for b in bad[:40]:
        print(b)
    s = stats(w, st)
    print("%s: dens %d (fallback %d), lost %d (laid %d, carried %d, denned %d), tenants T1/T2/T3/T4 %d/%d/%d/%d, "
          "fallen temples %d, dungeons %d with a goal %d, items %d, caches %d, %d differences" % (
              path, s["dens"], s["den_fb"], s["qualifying"], s["laid"], s["carried"], s["denned"], s["t1"], s["t2"],
              s["t3"], s["t4"], s["temples"], s["dungeons"], s["with_prize"], s["items"], s["caches"], len(bad)))
    return 1 if bad else 0


def dump(path, tname):
    ts, tp = tuning_for(tname)
    w = load_world(path)
    st = derive(w, ts, tp)
    fx = Facts(w)
    for a in st.qualifying:
        h = fx.open[a]
        if a in st.laid:
            print("relic a%d laid in s%d" % (a, st.laid[a]))
        elif a in st.carried:
            s = w.sites[st.carried[a]]
            print("relic a%d carried to lair s%d, distance %d" % (a, st.carried[a], s4.octile5(s["x"] - h["x"], s["y"] - h["y"])))
        else:
            den = [r for r in st.dens if r[0] == st.denned[a]][0]
            print("relic a%d denned in s%d level %d, distance %d" % (a, den[0], st.den_level[den[0]],
                                                                    s4.octile5(den[3] - h["x"], den[4] - h["y"])))
    for sid in sorted(st.tenant_rule):
        print("tenant s%d %s" % (sid, st.tenant_rule[sid]))
    for sid in sorted(st.yielded):
        print("sources s%d %s" % (sid, " ".join("%s%s" % (SOURCE_WORDS[i], "+" if y else "-") for i, y in st.yielded[sid]) or "-"))
    for r in st.dungeons:
        print("dungeon %s" % " ".join(str(v) for v in r))
    for p in st.prizes:
        print("prize %s" % " ".join(str(v) for v in p))
    for ln in derived_lines(w, st):
        print(ln)
    return 0


def selfcheck(inputs=INPUTS):
    fails = check_expects()
    rows = []
    names = sorted(f[:-3] for f in os.listdir(inputs) if f.endswith(".db")) if os.path.isdir(inputs) else []
    for name in names:
        tname = "small" if name.startswith("prizes-small") else "shipped"
        ts, tp = tuning_for(tname)
        w = load_world(os.path.join(inputs, name + ".db"))
        st = derive(w, ts, tp)
        try:
            check_p604(w, st, name)
        except SystemExit as e:
            fails.append(str(e))
        for b in invariants(w, ts, tp, st):
            fails.append("%s: %s" % (name, b))
        # determinism: a second derivation gives the same rows
        if stored_of(derive(w, ts, tp)) != stored_of(st):
            fails.append("%s: two derivations differ" % name)
        s = stats(w, st)
        rows.append((name, s))
    print("world | dens (fb) | lost/laid/carried/denned | T1/T2/T3/T4 | temples | dungeons/with goal | art goal | items/caches | lvl>=3 | goals 0..6")
    for name, s in rows:
        print("%s | %d (%d) | %d/%d/%d/%d | %d/%d/%d/%d | %d | %d/%d | %d | %d/%d | %d | %s" % (
            name, s["dens"], s["den_fb"], s["qualifying"], s["laid"], s["carried"], s["denned"], s["t1"], s["t2"],
            s["t3"], s["t4"], s["temples"], s["dungeons"], s["with_prize"], s["art_goal"], s["items"], s["caches"],
            s["lvl3"], "/".join(str(x) for x in s["goals"])))
    for f in fails[:60]:
        print("FAIL " + f)
    print("selfcheck: %d worlds, %d failures" % (len(rows), len(fails)))
    return 1 if fails else 0


def floor_lacks(w, tp, st):
    """Census text for a world where neither floor step laid anything: what it lacks."""
    fort = [r for r in st.dungeons if r[1] == s4.ORIGIN_FORTRESS]
    pz = {}
    for p in st.prizes:
        pz.setdefault(p[1], []).append(p)
    if not fort:
        return "no fallen-fortress dungeon (dungeons %d: %s)" % (len(st.dungeons), " ".join(
            "s%d/o%d/g%d" % (r[0], r[1], r[4]) for r in st.dungeons))
    parts = []
    for r in fort:
        less = [p for p in pz.get(r[0], []) if p[2] in (PRIZE_ITEM, PRIZE_CACHE)]
        why = "goal %d" % r[4] if r[4] not in (0, 5, 6) else "%d lesser (max %d)" % (len(less), tp["lesser_max"])
        parts.append("s%d %s" % (r[0], why))
    return "fallen fortresses none eligible: " + ", ".join(parts)


def census(inputs, pattern, seeds):
    """Round 2 self-check (task 5): the reference's own model (shipped tuning of the rulings) on the history tables of
    the given input worlds; per world the carried relics by own or neighbouring region, dens and the floor state."""
    ts, tp = tuning_for("shipped")
    rows = []
    for seed in seeds:
        path = os.path.join(inputs, (pattern % seed) + ".db")
        w = load_world(path)
        st = derive(w, ts, tp)
        bad = invariants(w, ts, tp, st)
        s = stats(w, st)
        s["lacks"] = floor_lacks(w, tp, st) if st.floor_state == "no_pair" else ""
        rows.append((seed, s, bad))
        print("seed %d: lost %d (laid %d, carried %d: own %d, neighbour %d; denned %d), dens %d, floor %s%s, "
              "invariant failures %d" % (seed, s["qualifying"], s["laid"], s["carried"], s["carried_own"], s["carried_nb"],
                                          s["denned"], s["dens"], s["floor"],
                                          (" s%d source %d" % st.floor) if st.floor else "", len(bad)))
        if s["lacks"]:
            print("  no artifact and no lesser item: " + s["lacks"])
        for b in bad[:5]:
            print("  FAIL " + b)
    n = len(rows)
    cnt = lambda f: sum(1 for _s, x, _b in rows if f(x))   # noqa: E731
    print("census: %d worlds; a carried relic in %d (own region %d, neighbouring region %d); a den in %d; "
          "floor step 1 (L-P10) in %d; step 2 (L-P10a) in %d; nothing laid in %d; floor not needed in %d; "
          "invariant failures %d" % (
              n, cnt(lambda x: x["carried"] > 0), cnt(lambda x: x["carried_own"] > 0), cnt(lambda x: x["carried_nb"] > 0),
              cnt(lambda x: x["dens"] > 0), cnt(lambda x: x["floor"] == "applied"), cnt(lambda x: x["floor"] == "fallen"),
              cnt(lambda x: x["floor"] == "no_pair"),
              cnt(lambda x: x["floor"] == "not_needed"), sum(len(b) for _s, _x, b in rows)))
    return 1 if any(b for _s, _x, b in rows) else 0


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
        sys.stdout.write("\n".join(data_lines() + vector_lines() + glyph_lines() + grid_lines()) + "\n")
        return 0
    if cmd == "identity":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_047
        with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
            f.write(identity_text(inputs, cli))
        return 0
    if cmd == "inputs":
        return cmd_inputs(argv[1:])
    if cmd == "fixture-tuning":
        os.makedirs(os.path.join(DATA_DIR, "derive"), exist_ok=True)
        with open(os.path.join(DATA_DIR, "derive", "prizes.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write(tuning_text(small_tuning(), "# P6-04a 20.4: the prizes-small values of derive.prizes (every chance 1000, "
                                                "lure_cells 96, others shipped)."))
        return 0
    if cmd == "check-world":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
        return check_world(argv[1], tname, cli)
    if cmd == "dump":
        return dump(argv[1], tname)
    if cmd == "selfcheck":
        return selfcheck(inputs)
    if cmd == "census":
        pattern = argv[argv.index("--pattern") + 1] if "--pattern" in argv else "shipped-%d-1024"
        lo, hi = (argv[argv.index("--seeds") + 1] if "--seeds" in argv else "0-19").split("-")
        return census(inputs, pattern, range(int(lo), int(hi) + 1))
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
