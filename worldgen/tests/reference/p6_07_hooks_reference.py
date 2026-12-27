#!/usr/bin/env python3
"""The test writer's independent reference for P6-07, quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md
r2: generator 0.51.0, schema 28, world report v10, no new stream). Written from the spec alone, never from the engine's
code or output.

    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py identity [--check] [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py inputs [--cli PATH] [--out DIR] [--jobs N]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py check-world DB [--tuning shipped|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py dump DB [--tuning shipped|DIR]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py census [--dir DIR] [--pattern w%d.db] [--seeds 0-199]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py claims DB [DB ...]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py selfcheck [--claims N]
    python3 -B worldgen/tests/reference/p6_07_hooks_reference.py grids

What it holds (section numbers of the spec):
  - the compiled template catalogue (6.1), the tuning `derive.hooks` (8.2), the meta keys (9.3), the codes (9.2, 5.1);
  - the terms of 2, the chronicles of 4 with `settlement_fate`, `ruin_site_of` and `place_fate` (10.2, P6-06 5.2);
  - the 25 templates of 6.2, duplicates (5.6), caps (7.1), the floor (7.2), the sort of 9.2 and the meta counts;
  - the reader checks C0 to C6 and H0 to H9 (12) with their messages, both report blocks of world report v10 (13), the
    invariants of 15 and the census of 16 (with Q1 to Q4 of 16.3);
  - `claims DB`: 6.3's cross-check: T18's admitted claims against the claims a whole-history replay holds at E
    (p6_02_serve.run_world, the replay chain of p3_conflict_reference and fa_01_vassalage_reference at 0.44.0, whose
    history equals 0.50.0's);
  - the hand-made grids of worldgen/tests/data/hooks/grids.txt with hand-worked `expect` lines.
History and every earlier table are unchanged by this stage (15 invariant 1), so a 0.50.0 world is the stage's exact
input: `check-world` on a 0.50.0 world computes the rows and runs its own reader and the invariants on a stamped copy; on
a 0.51.0 world it compares every stored row and meta key (and with --cli both report blocks). Readings where the spec is
open are H-T1 to H-Tn in docs/reviews/p6-07-tests-notes.md; where two readings are possible this file takes the most
literal (P6-04a L-P5). Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import math
import os
import shutil
import sqlite3
import struct
import subprocess
import sys
import tempfile
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

VERSION = "0.63.0"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09b (L-M1): 0.62.0, schema 37, v22; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1): schema 35, report v18 (P6-08d: 0.58.0, 34, v17); P6-08d (L-M1): schema 34, report v17 (P6-08a: 0.57.0, 33, v16); P6-08a (L-M1): schema 33, report v16 (P6-08c: 0.56.0, 32, v15); P6-08c (L-M1): schema 32, report v15 (P6-08b: 0.55.0, 31, v14); P6-08b (L-M1): schema 31, report v14 (P6-08: 0.54.0, 30, v13); P6-08 (L-M1): schema 30, report v13; no rule here changes (P6-07a: 0.53.0, 29, v12)
SCHEMA = 30
REPORT_HEADER = "# worldgen report v13"
SCHEMA_REFUSAL = "world schema version 27, this build reads 30"
STREAM_COUNT = 165
EMPTY_WORLD_PAGES = 69
DDL_COUNT = 54
STAGE = "hooks"
STAGE_INDEX = 13
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-07-hooks.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-07-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "hooks")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-07", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_050 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-06a-val", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")
SWEEP = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-06a-val", "sw")
INT64_MAX = 2 ** 63 - 1

# ---------------------------------------------------------------------------
# 6.1 the compiled catalogue: (number, key, class, form, target_type, params [(key, type)], shipped cap)
# ---------------------------------------------------------------------------

R, T, P = 1, 2, 3   # 9.2 class codes: ready, tension, prize talk
CATALOGUE = (
    (1, "relic_lost", R, "recover", 10, (("site", 9), ("cast_out", 0), ("carried", 0), ("monster", 8)), 64),
    (2, "relic_hoarded", R, "recover", 10, (("monster", 8), ("lair", 9)), 64),
    (3, "regalia_held", R, "recover", 10, (("keeper", 3), ("taken", 20)), 64),
    (4, "corrupt_court", R, "recover", 10, (("ruler", 6), ("corruption", 20)), 64),
    (5, "forsworn_hero", R, "find", 6, (("artifact", 10), ("corruption", 20), ("realm", 3)), 64),
    (6, "dark_blade_rest", R, "recover", 9, (("artifact", 10), ("buried", 6), ("corruptions", 0)), 64),
    (7, "sealed_horror", R, "clear", 8, (("lair", 9), ("hold", 4), ("warren", 0)), 64),
    (8, "hidden_cult_town", R, "find", 4, (("faction", 7), ("god", 2)), 64),
    (9, "hidden_cult_sanctum", R, "clear", 9, (("faction", 7), ("god", 2)), 64),
    (10, "cult_exiles", R, "clear", 9, (("faction", 7), ("town", 4), ("refuge", 0)), 64),
    (11, "dark_deed_wrong", R, "deliver", 0, (("deed", 0), ("corruption", 20), ("race", 1)), 64),
    (12, "order_exile", R, "deliver", 9, (("host", 3), ("realm", 3), ("chronicle", 12)), 64),
    (13, "order_watch", R, "deliver", 9, (("sworn_type", 0), ("sworn_id", 0), ("chronicle", 12)), 64),
    (14, "order_disbanded", R, "find", 9, (("order", 7), ("chronicle", 12)), 64),
    (15, "guild_barred", R, "deliver", 3, (("motive", 0), ("town", 4)), 64),
    (16, "lair_near_town", T, "clear", 8, (("lair", 9), ("cells", 0), ("raid", 20)), 24),
    (17, "heir_in_exile", T, "deliver", 3, (("host", 3), ("ruler", 6)), 16),
    (18, "claim_unpressed", T, "deliver", 0, (("holder", 3),), 4),
    (19, "vassal_grievance", T, "deliver", 3, (("grievance", 0), ("submission", 20)), 12),
    (20, "hero_lost", T, "find", 9, (("hero", 6), ("monster", 8), ("artifact", 10)), 16),
    (21, "road_given_up", R, "find", 11, (("from", 4), ("to", 4), ("bridges", 0)), 3),
    (22, "chronicle_sought", R, "recover", 12, (("state", 0),), 12),
    (23, "book_sought", R, "recover", 9, (("copy", 23), ("book", 22), ("author", 6)), 4),
    (24, "restless_dead", R, "clear", 9, (("dead", 6), ("artifact", 10)), 4),
    (25, "prize_talk", P, "recover", 9, (("prize", 21),), 6),
)
TPL = {c[0]: c for c in CATALOGUE}
FORMS = ("recover", "clear", "find", "deliver")
CLASS_WORDS = {0: "", 1: "ready", 2: "tension", 3: "prize talk"}
CHRONICLE_KIND_WORDS = {0: "", 1: "annals", 2: "roll of battles"}
CHRONICLE_STATE_WORDS = {0: "", 1: "kept", 2: "left", 3: "plundered", 4: "carried"}
ANNALS, ROLL = 1, 2
KEPT, LEFT, PLUNDERED, CARRIED = 1, 2, 3, 4
TYPE_ROAD, TYPE_CHRONICLE = 11, 12
PTYPE_EVENT, PTYPE_PRIZE, PTYPE_BOOK, PTYPE_COPY = 20, 21, 22, 23
GIVER_TYPES = (3, 4, 6, 7)

# 8.2: (name, lo, hi, shipped), in file order
FIELDS = (("annals", 0, 1, 1), ("annals_min_years", 0, 12000, 100), ("rolls", 0, 1, 1), ("roll_min_battles", 1, 1000, 1),
          ("plunder", 0, 1, 1), ("near_cells", 1, 1024, 128), ("claim_years", 0, 12000, 500), ("floor", 0, 1, 1),
          ("floor_hooks", 0, 1000, 10), ("floor_templates", 0, 25, 4))
FIELD_NAMES = tuple(f[0] for f in FIELDS)
COUNT_KEYS = ("capped", "fallback", "floor_added", "floor_short", "skipped", "variety_short")
META_KEYS = tuple(sorted(["chronicles.no_place", "chronicles.survived"] + ["hooks." + n for n in FIELD_NAMES] +
                         ["hooks." + n for n in COUNT_KEYS]))

# history codes read
SITE_LAIR, SITE_MINE, SITE_SANCTUM, SITE_HOUSE, SITE_SEAT, SITE_RUIN, SITE_DEN = 1, 3, 7, 8, 9, 15, 16
FACTION_CULT, FACTION_GUILD, FACTION_ORDER = 1, 2, 3
ROLE_CLAIMANT_FIG, ROLE_HERO = 2, 4
HOLD_KEPT, HOLD_BORNE, HOLD_HOARDED, HOLD_LOST, HOLD_BURIED = 1, 2, 3, 4, 5
WAKE_DEEP = 3
INH_MONSTER, INH_RESTLESS = 1, 5

GOLDEN_CASES = ([("hooks-small-%d-512" % s, "hooks-small", s, 512) for s in range(5)] +
                [("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024)])
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))
EXTRA_INPUTS = ([("hooks-small-%d-512" % s, "hooks-small", s, 512) for s in range(5, 10)] +
                [("shipped-%d-512" % s, "shipped", s, 512) for s in range(10)])
READER_BASE = "hooks-small-1-512"


# P6-07b (docs/specs/p6-07b-findable-floor.md r3): use_052()
V052 = False
NEW_052 = ()
FIELDS_052_NEW = (("relic_cast_out_cult", 0, 1, 1), ("lair_raid_first", 0, 1, 1), ("road_one_per_ruin", 0, 1, 1),
                  ("faction_cap", 0, 1000, 3), ("books_oldest_first", 0, 1, 1))


def use_052():
    """P6-07b: 0.52.0, world report v11, the five fields of 7.2 (absent 0) and the rules 6.1 to 6.5 and A1, A2."""
    global V052, NEW_052, VERSION, REPORT_HEADER, FIELDS, FIELD_NAMES, META_KEYS
    if V052:
        return
    V052 = True
    VERSION, REPORT_HEADER = "0.63.0", "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): 0.61.0, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1); P6-08d (L-M1): 0.58.0, v17
    FIELDS = FIELDS + FIELDS_052_NEW
    FIELD_NAMES = tuple(f[0] for f in FIELDS)
    NEW_052 = tuple(f[0] for f in FIELDS_052_NEW)
    META_KEYS = tuple(sorted(["chronicles.no_place", "chronicles.survived"] + ["hooks." + n for n in FIELD_NAMES] +
                             ["hooks." + n for n in COUNT_KEYS]))


# P6-08a r2 (docs/specs/p6-08a-creatures-of-place.md 12a): use_057() adds template 26 `creature_sought` (target type
# 13, a creature place), computed from the world's committed `creature_kind` and `creature_place` rows after the floor
# of 7.2 and outside its counts. A world without those tables (any input before 0.57.0 r2) gives no T26 row.
V057 = False
TYPE_CREATURE_PLACE = 13
T26 = (26, "creature_sought", R, "find", 13, (("kind", 0), ("reason", 0), ("mood", 0), ("site", 9)), 2)


def use_057():
    global V057, CATALOGUE, TPL, SCHEMA, SCHEMA_REFUSAL, STAGE_INDEX
    use_052()
    if V057:
        return
    V057 = True
    SCHEMA, SCHEMA_REFUSAL = 38, "world schema version 27, this build reads 38"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): 36; P6-09 (L-M1); P6-08d (L-M1): 34
    STAGE_INDEX = 17   # P6-08a 3 [r2]: ..., spellbooks 12, rock 13, plans 14, moods 15, creatures 16, hooks 17
    CATALOGUE = CATALOGUE + (T26,)
    TPL = {c[0]: c for c in CATALOGUE}
    ZERO_OK.add((26, 4))


def t26_candidates(ctx):
    """12a.2: one candidate per friendly creature place, ascending id; N(place cell, 0) with fallback 0; N = 0 dropped."""
    w = ctx.w
    out, skipped = [], 0
    for pid in sorted(w.cplaces):
        p = w.cplaces[pid]
        k = w.ckinds.get(p["kind"])
        if k is None or k["temper"] != 3:
            continue
        # P6-08a r4 (lead ruling L-18 (c)): every row after the first takes the nearest standing town other than the
        # first row's giver; with no other standing town it keeps that one (engine reading E-21, integration r4)
        n = nearest_town(w, (p["x"], p["y"]), out[0]["gid"]) if out else 0
        if n == 0:
            n = nearest_town(w, (p["x"], p["y"]), 0)
        if n == 0:
            skipped += 1
            continue
        place = place_site(w, p["site"]) if p["site"] else dict(site=0, settlement=0, region=p["region"], x=p["x"], y=p["y"])
        ev = p["event"] if p["event"] else w.settlements[n]["founding_event"]
        out.append(dict(t=26, gt=4, gid=n, tt=TYPE_CREATURE_PLACE, tid=pid, place=place, event=ev, year=w.year(ev),
                        params=(p["kind"], k["quest"], p["mood"], p["site"]), rank=(pid,), fallback=0, floor=0))
    return out, skipped


def factions_of(c):
    """P6-07b 6.4: the factions of a candidate: its giver when of type 7, and every parameter of type 7."""
    fs = set()
    if c["gt"] == 7:
        fs.add(c["gid"])
    for (_k, ty), v in zip(TPL[c["t"]][5], c["params"]):
        if ty == 7 and v:
            fs.add(v)
    return sorted(fs)


class Fatal(Exception):
    pass


def fatal(msg):
    raise Fatal(msg)


# ---------------------------------------------------------------------------
# Tuning (8.2) and the template data (8.1)
# ---------------------------------------------------------------------------

def shipped_tuning():
    return {n: v for n, _lo, _hi, v in FIELDS}


def shipped_caps():
    return {c[0]: c[6] for c in CATALOGUE}


def read_tuning_file(path):
    """8.2: every field optional (an absent one gives the shipped value); a field out of range or unknown is fatal."""
    with open(path, "rb") as f:
        t = tomllib.load(f)["derive"]["hooks"]
    out = shipped_tuning()
    for n in NEW_052:   # P6-07b 7.2: the five fields read 0 when absent (the ten of P6-07 their shipped value)
        if n in out:
            out[n] = 0
    for k, v in t.items():
        spec = next((f for f in FIELDS if f[0] == k), None)
        if spec is None or not isinstance(v, int) or not (spec[1] <= v <= spec[2]):
            fatal("%s: field %s" % (path, k))
        out[k] = v
    return out


def read_templates(root):
    """8.1: the quest_hook files of a root as {number: (title, form, cap)}; the data checks with their messages."""
    d = os.path.join(root, "quest_hooks")
    out = {}
    msgs = template_data_problems(d)
    if msgs:
        fatal("; ".join(msgs))
    for fn in sorted(os.listdir(d)):
        if fn.endswith(".toml"):
            with open(os.path.join(d, fn), "rb") as f:
                for _k, x in tomllib.load(f)["quest_hook"].items():
                    out[x["number"]] = (x["title"], x["form"], x["cap"])
    return out


def template_data_problems(d):
    """8.1's checks over a directory of quest_hook files, messages `quest_hook <id>: ...` (H-T15: the wording after the
    prefix is the spec's words in brackets)."""
    msgs = []
    seen = {}
    keys = {c[1]: c for c in CATALOGUE}
    have = set()
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".toml"):
            continue
        with open(os.path.join(d, fn), "rb") as f:
            defs = tomllib.load(f).get("quest_hook", {})
        for i, x in sorted(defs.items()):
            msgs += _template_problems(i, x, keys, seen, have)
    for c in CATALOGUE:
        if c[1] not in have:
            msgs.append("quest_hook %s: template %s has no data" % (c[1], c[1]))
    return msgs


def _template_problems(i, x, keys, seen, have):
    msgs = []
    if True:
        if i not in keys:
            msgs.append("quest_hook %s: unknown template" % i)
            return msgs
        have.add(i)
        n = x.get("number")
        if n != keys[i][0]:
            msgs.append("quest_hook %s: number %s differs" % (i, n))
        if n in seen:
            msgs.append("quest_hook %s: duplicate number %s" % (i, n))
        seen[n] = i
        if x.get("form") not in FORMS:
            msgs.append("quest_hook %s: bad form" % i)
        t = x.get("title", "")
        if not (isinstance(t, str) and 1 <= len(t.encode()) <= 48 and all(32 <= ord(ch) < 127 for ch in t)):
            msgs.append("quest_hook %s: title out of range" % i)
        c = x.get("cap")
        if not (isinstance(c, int) and 0 <= c <= 1000):
            msgs.append("quest_hook %s: cap out of range" % i)
    return msgs


def tuning_for(name):
    if name == "shipped":
        return shipped_tuning(), shipped_caps()
    root = name if os.path.isdir(name) else os.path.dirname(os.path.dirname(name))
    t = read_tuning_file(os.path.join(root, "derive", "hooks.toml"))
    caps = {n: v[2] for n, v in read_templates(root).items()}
    return t, caps


# ---------------------------------------------------------------------------
# Inputs: a world file or a hand-made grid
# ---------------------------------------------------------------------------

class World:
    def __init__(self):
        self.ckinds = {}   # P6-08a [r2] creature kind -> temper, quest
        self.cplaces = {}  # P6-08a [r2] creature place -> kind, site, region, x, y, event, mood
        self.E = 0
        self.stages = []
        self.meta = {}
        self.kind_id = {}        # event kind key -> id
        self.kind_key = {}
        self.events = {}         # id -> (year, kind, region, settlement)
        self.parts = {}          # event -> [(seq, role, entity_type, entity_id)] ascending seq
        self.values = {}         # event -> {value key: value}
        self.causes = {}         # event -> sorted causes
        self.kids = {}           # cause -> sorted events citing it
        self.regions = {}        # id -> (seed_x, seed_y)
        self.races = {}          # id -> camp
        self.civs = {}           # id -> dict
        self.settlements = {}    # id -> dict
        self.figures = {}
        self.books = {}          # id -> dict(author, site, year, event)
        self.factions = {}
        self.guild_kinds = {}    # id -> dict(key, side)
        self.monsters = {}
        self.monster_kinds = {}  # id -> dict(key, wake)
        self.artifacts = {}      # id -> dict(kind, civ)
        self.artifact_kinds = {}  # id -> class
        self.holdings = {}       # artifact -> [dict] ascending seq
        self.sites = {}          # history `site`
        self.dsites = {}         # `derived_site`
        self.relations = []      # dict rows in table order
        self.control = []        # (region, from_year, to_year, civ, event)
        self.roads = {}
        self.dungeons = {}       # site -> dict(origin, itype, inh, gtype, goal)
        self.prizes = []         # dict rows ascending id
        self.copies = []         # spellbook dict rows ascending id
        self.rest = None         # figure -> resting site (P6-04 7.1), filled lazily for worlds
        self.path = None
        self.stored = None       # dict of the five tables when present

    def kind(self, key):
        return self.kind_id.get(key, -1)

    def ekind(self, e):
        return self.events[e][1] if e in self.events else 0

    def is_kind(self, e, key):
        return e in self.events and self.events[e][1] == self.kind(key)

    def first(self, e, role):
        """2: first_in_role: the first participant by seq in the role, no test of entity_type; 0 none."""
        for _s, r, _t, i in self.parts.get(e, ()):
            if r == role:
                return i
        return 0

    def value(self, e, key):
        return self.values.get(e, {}).get(key, 0)

    def year(self, e):
        return self.events[e][0]

    def ran(self):
        return STAGE in self.stages


TABLE_COLUMNS = {
    "quest_template": ("id", "key", "title", "form", "class", "target_type", "cap"),
    "quest_template_param": ("template", "seq", "key", "type"),
    "chronicle": ("id", "kind", "subject_type", "subject", "from_year", "to_year", "events", "state", "site", "settlement",
                  "from_site", "event"),
    "quest_hook": ("id", "template", "giver_type", "giver_id", "target_type", "target_id", "site", "settlement", "region",
                   "x", "y", "year", "event", "fallback", "floor"),
    "quest_hook_param": ("hook", "seq", "value"),
}
TABLE_ORDER = {"quest_template": "id", "quest_template_param": "template, seq", "chronicle": "id", "quest_hook": "id",
               "quest_hook_param": "hook, seq"}


def load_world(path):
    w = World()
    w.path = path
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s, a=(): conn.execute(s, a).fetchall()   # noqa: E731
        w.meta = dict(q("SELECT key, value FROM meta"))
        w.E = int(w.meta.get("history_end_year", "0"))
        w.stages = [s for s in w.meta.get("stages", "").split(",") if s]
        tables = {r[0] for r in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if any(t in tables for t in TABLE_COLUMNS):
            w.stored = {t: [tuple(r) for r in q("SELECT %s FROM %s ORDER BY %s" % (", ".join(TABLE_COLUMNS[t]), t,
                                                                                  TABLE_ORDER[t]))]
                        for t in TABLE_COLUMNS if t in tables}
        if "event" not in tables:
            return w
        w.kind_id = {k: i for i, k in q("SELECT id, key FROM event_kind")}
        w.kind_key = {i: k for k, i in w.kind_id.items()}
        role = {(k, s): n for k, s, n in q("SELECT kind, seq, role FROM event_kind_role")}
        vkey = {(k, s): n for k, s, n in q("SELECT kind, seq, key FROM event_kind_value")}
        for eid, year, kind, reg, sett in q("SELECT id, year, kind, region, settlement FROM event ORDER BY id"):
            w.events[eid] = (year, kind, reg, sett)
        for eid, seq, r, t, ent in q("SELECT event, seq, role, entity_type, entity_id FROM event_participant "
                                     "ORDER BY event, seq"):
            w.parts.setdefault(eid, []).append((seq, role[(w.events[eid][1], r)], t, ent))
        for eid, seq, v in q("SELECT event, seq, value FROM event_value ORDER BY event, seq"):
            w.values.setdefault(eid, {})[vkey[(w.events[eid][1], seq)]] = v
        for eid, c in q("SELECT event, cause FROM event_cause ORDER BY event, cause"):
            w.causes.setdefault(eid, []).append(c)
            w.kids.setdefault(c, []).append(eid)
        for k in w.kids:
            w.kids[k].sort()
        w.regions = {i: (x, y) for i, x, y in q("SELECT id, seed_x, seed_y FROM region ORDER BY id")}
        w.races = dict(q("SELECT id, camp FROM race ORDER BY id"))
        for r in q("SELECT id, race, home_region, capital, founded_year, founding_event, ended_year, ending_event FROM "
                   "civilization ORDER BY id"):
            w.civs[r[0]] = dict(zip(("race", "home_region", "capital", "founded_year", "founding_event", "ended",
                                     "ending_event"), r[1:]))
        for r in q("SELECT id, x, y, region, owner_civ, ruined_year, ruin_event, founding_event FROM settlement ORDER BY id"):
            w.settlements[r[0]] = dict(zip(("x", "y", "region", "owner_civ", "ruined", "ruin_event", "founding_event"), r[1:]))
        for r in q("SELECT id, role, race, civ, start_event, died, death_event, status FROM figure ORDER BY id"):
            w.figures[r[0]] = dict(zip(("role", "race", "civ", "start_event", "died", "death_event", "status"), r[1:]))
        if "book" in tables:
            for r in q("SELECT id, author, site, year, event FROM book ORDER BY id"):
                w.books[r[0]] = dict(zip(("author", "site", "year", "event"), r[1:]))
        if "faction" in tables:
            for r in q("SELECT id, kind, civ, god, founder, seat, founded_year, founding_event, ended_year, ending_event, "
                       "ending, status, subkind FROM faction ORDER BY id"):
                w.factions[r[0]] = dict(zip(("kind", "civ", "god", "founder", "seat", "founded_year", "founding_event",
                                             "ended", "ending_event", "ending", "status", "subkind"), r[1:]))
        if "guild_kind" in tables:
            for i, k, side in q("SELECT id, key, side FROM guild_kind ORDER BY id"):
                w.guild_kinds[i] = dict(key=k, side=side)
        for r in q("SELECT id, kind, lair_site, died FROM monster ORDER BY id"):
            w.monsters[r[0]] = dict(zip(("kind", "lair_site", "died"), r[1:]))
        for i, k, wake in q("SELECT id, key, wake FROM monster_kind ORDER BY id"):
            w.monster_kinds[i] = dict(key=k, wake=wake)
        if "artifact" in tables:
            for i, k, c, gd in q("SELECT id, kind, civ, god FROM artifact ORDER BY id"):
                w.artifacts[i] = dict(kind=k, civ=c, god=gd)
            w.artifact_kinds = dict(q("SELECT id, class FROM artifact_kind ORDER BY id"))
            for r in q("SELECT artifact, seq, from_year, to_year, state, holder_type, holder, region, settlement, site, x, "
                       "y, event FROM artifact_holding ORDER BY artifact, seq"):
                w.holdings.setdefault(r[0], []).append(dict(zip(("seq", "from_year", "to_year", "state", "holder_type",
                                                                 "holder", "region", "settlement", "site", "x", "y",
                                                                 "event"), r[1:])))
        for r in q("SELECT id, kind, region, x, y, settlement, founder_civ, monster, origin_event, ended_year, "
                   "ending_event, ending FROM site ORDER BY id"):
            w.sites[r[0]] = dict(zip(("kind", "region", "x", "y", "settlement", "founder_civ", "monster",
                                      "origin_event", "ended", "ending_event", "ending"), r[1:]))
        if "derived_site" in tables:
            for r in q("SELECT id, kind, region, x, y, settlement, founder_civ, origin_event FROM derived_site ORDER BY id"):
                w.dsites[r[0]] = dict(zip(("kind", "region", "x", "y", "settlement", "founder_civ", "origin_event"), r[1:]))
        for r in q("SELECT a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event FROM relation "
                   "ORDER BY a_type, a_id, b_type, b_id, kind, since"):
            w.relations.append(dict(zip(("a_type", "a_id", "b_type", "b_id", "kind", "since", "until", "since_event",
                                         "until_event"), r)))
        w.control = [tuple(r) for r in q("SELECT region, from_year, to_year, civ, event FROM region_control "
                                         "ORDER BY region, from_year")]
        if "road" in tables:
            for r in q("SELECT id, kind, from_settlement, to_settlement, built_event, ended_year, ending_event FROM road "
                       "ORDER BY id"):
                w.roads[r[0]] = dict(zip(("kind", "from", "to", "built_event", "ended", "ending_event"), r[1:]))
        if "dungeon" in tables:
            for r in q("SELECT site, origin, inhabitant_type, inhabitant, goal_type, goal FROM dungeon ORDER BY site"):
                w.dungeons[r[0]] = dict(zip(("origin", "itype", "inh", "gtype", "goal"), r[1:]))
        if "dungeon_prize" in tables:
            for r in q("SELECT id, site, kind, subkind, ref, quality, worth, civ, figure, source_event FROM dungeon_prize "
                       "ORDER BY id"):
                w.prizes.append(dict(zip(("id", "site", "kind", "subkind", "ref", "quality", "worth", "civ", "figure",
                                          "source_event"), r)))
        if "spellbook" in tables:
            for r in q("SELECT id, book, place, state, site, settlement, from_site, event FROM spellbook ORDER BY id"):
                w.copies.append(dict(zip(("id", "book", "place", "state", "site", "settlement", "from_site", "event"), r)))
        if "creature_place" in tables:   # P6-08a 12a [r2]: T26 reads the committed creature rows
            cols = {r[1] for r in q("PRAGMA table_info(creature_kind)")}
            if "quest" in cols:
                for kid, temper, quest in q("SELECT id, temper, quest FROM creature_kind ORDER BY id"):
                    w.ckinds[kid] = dict(temper=temper, quest=quest)
            for r in q("SELECT id, kind, site, region, x, y, event, mood FROM creature_place ORDER BY id"):
                w.cplaces[r[0]] = dict(zip(("kind", "site", "region", "x", "y", "event", "mood"), r[1:]))
    finally:
        conn.close()
    return w


def resting_places(w):
    """P6-04 7.1 rest(f) of every figure (T6's fallback place), from the stored derived sites: the subjects of P6-04's
    intents in id order (p6_04_sites_reference.intents, no placement), then its `resting` rule. Grids give `rest`."""
    if w.rest is not None:
        return w.rest
    import p6_04_sites_reference as s4
    w4 = s4.load_world(w.path)
    bmd = int(w.meta.get("sites.barrow_min_dead", "400"))
    d = s4.Derived()
    H = max(w4.sites) if w4.sites else 0
    for k, (oe, kind, _key, _oy, _sett, _civ, subj) in enumerate(s4.intents(w4, bmd)):
        sid = H + 1 + k
        d.keys[sid] = (kind, subj)
        ds = w.dsites.get(sid)
        if ds is None or ds["kind"] != kind:
            fatal("rest: derived site s%d is not the P6-04 intent %d" % (sid, k))
        d.rows.append((sid, kind, ds["region"], ds["x"], ds["y"], ds["settlement"], ds["founder_civ"], 0,
                       ds["origin_event"]))
    w.rest = s4.resting(w4, d)
    return w.rest


# ---------------------------------------------------------------------------
# Terms (2)
# ---------------------------------------------------------------------------

def live(w, c):
    return c in w.civs and w.civs[c]["ended"] is None


def alive(w, f):
    return f in w.figures and w.figures[f]["died"] is None


def living(w, m):
    return m in w.monsters and w.monsters[m]["died"] is None


def not_ended(w, g):
    return g in w.factions and w.factions[g]["ended"] is None


def stands(w, u):
    s = w.settlements.get(u)
    return s is not None and s["ruined"] is None


def site_open(w, s):
    if s in w.sites:
        return w.sites[s]["ended"] is None
    return s in w.dsites


def site_row(w, s):
    return w.sites.get(s) or w.dsites.get(s)


def d2(a, b):
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2


def site_cell(w, s):
    r = site_row(w, s)
    return (r["region"], r["x"], r["y"])


def settlement_cell(w, u):
    r = w.settlements[u]
    return (r["region"], r["x"], r["y"])


def region_cell(w, R):
    x, y = w.regions.get(R, (0, 0))
    return (R, x, y)


def nearest_town(w, p, X):
    """2: N(p, X), p = (x, y)."""
    best = None
    for u in sorted(w.settlements):
        if u == X or not stands(w, u):
            continue
        k = (d2((w.settlements[u]["x"], w.settlements[u]["y"]), p), u)
        if best is None or k < best:
            best = k
    return best[1] if best else 0


def cap(w, c):
    if c not in w.civs:
        return 0
    u = w.civs[c]["capital"]
    return u if u and stands(w, u) else 0


def seat_place(w, c):
    """2: the seat cell of c as a place (5.3): settlement cap(c), else the region home_region (H-T3)."""
    u = cap(w, c)
    if u:
        return place_settlement(w, u)
    return place_region(w, w.civs[c]["home_region"] if c in w.civs else 0)


def place_site(w, s):
    r = site_row(w, s)
    return dict(site=s, settlement=r["settlement"], region=r["region"], x=r["x"], y=r["y"])


def place_settlement(w, u):
    r = w.settlements[u]
    return dict(site=0, settlement=u, region=r["region"], x=r["x"], y=r["y"])


def place_region(w, R):
    _r, x, y = region_cell(w, R)
    return dict(site=0, settlement=0, region=R, x=x, y=y)


def open_holding(w, a):
    for h in w.holdings.get(a, ()):
        if h["to_year"] is None:
            return h
    return None


def art_class(w, a):
    return w.artifact_kinds.get(w.artifacts[a]["kind"], 0)


def events_of(w, key):
    k = w.kind(key)
    return [e for e in sorted(w.events) if w.events[e][1] == k]


def naming(w, key, role, x):
    """Events of a kind naming x in a role (first_in_role, H-T1), ascending id."""
    return [e for e in events_of(w, key) if w.first(e, role) == x]


def is_dark(w, a):
    return bool(naming(w, "artifact_corrupted", "artifact", a) or naming(w, "bearer_corrupted", "artifact", a))


def prize_site(w, a):
    """2: the site of the dungeon_prize row of kind 1 with ref = a (smallest id, H-T4); 0 none."""
    for p in w.prizes:
        if p["kind"] == 1 and p["ref"] == a:
            return p["site"]
    return 0


def ruler_at_e(w, c):
    for r in w.relations:
        if r["kind"] == "ruled" and r["a_type"] == 6 and r["b_type"] == 3 and r["b_id"] == c and r["until"] is None:
            return r["a_id"]
    return 0


def in_force_at_event(r, x):
    return r["since_event"] < x and (r["until"] is None or r["until_event"] > x)


def order_seats(w, o):
    out = []
    for sid in sorted(w.sites):
        s = w.sites[sid]
        if s["kind"] == SITE_SEAT and w.ekind(s["origin_event"]) in (w.kind("order_founded"), w.kind("order_seat_lost")) \
                and w.first(s["origin_event"], "order") == o:
            out.append(sid)
    return out


def last_seat(w, o):
    s = order_seats(w, o)
    return s[-1] if s else 0


def side_of_race(w, r):
    return 2 if w.races.get(r) == 2 else 1


def guilds_of_learning(w):
    keys = {i for i, g in w.guild_kinds.items() if g["key"] in ("college", "coven")}
    return [g for g in sorted(w.factions) if w.factions[g]["kind"] == FACTION_GUILD and w.factions[g]["subkind"] in keys]


def house_of(w, g):
    for sid in sorted(w.sites):
        s = w.sites[sid]
        if s["kind"] != SITE_HOUSE or s["ended"] is not None:
            continue
        oe = s["origin_event"]
        if w.ekind(oe) in (w.kind("guild_founded"), w.kind("guild_house_moved")) and w.first(oe, "guild") == g:
            return sid
    return 0


def serves_host(w, o):
    """o's `serves` row in force at E (the first in table order, H-T5): its b_id; 0 none."""
    for r in w.relations:
        if r["kind"] == "serves" and r["a_type"] == 7 and r["a_id"] == o and r["until"] is None:
            return r["b_id"]
    return 0


def latest_bereft(w, o, outcome):
    xs = [e for e in naming(w, "order_bereft", "order", o) if w.value(e, "outcome") == outcome]
    return xs[-1] if xs else 0


# ---------------------------------------------------------------------------
# 10.2 and P6-06 5: the fate of a place
# ---------------------------------------------------------------------------

LOST = "lost"


def plunder_target(w, u):
    s = w.settlements.get(u)
    if s is None or s["ruined"] is None:
        return None
    re = s["ruin_event"]
    if not re or not w.is_kind(re, "sacked"):
        return None
    S = w.first(re, "attacker")
    civ = w.civs.get(S)
    if civ is None:
        return LOST
    C = civ["capital"]
    if civ["ended"] is None and C != 0 and C != u and stands(w, C):
        return C
    return LOST


def ruin_site_of(w, u):
    for sid in sorted(w.dsites):
        if w.dsites[sid]["kind"] == SITE_RUIN and w.dsites[sid]["settlement"] == u:
            return sid
    return 0


def settlement_fate(w, u, event, plunder):
    """10.2: (rule, state, site, settlement, from_site, event, lost)."""
    if u not in w.settlements:
        fatal("places: settlement u%d does not exist" % u)
    if plunder:
        C = plunder_target(w, u)
        if C is not None and C != LOST:
            return ("S1", PLUNDERED, 0, C, ruin_site_of(w, u), w.settlements[u]["ruin_event"], False)
        if C == LOST:
            re = w.settlements[u]["ruin_event"] or event
            return ("S2", LEFT, ruin_site_of(w, u), u, 0, re, True)
    if stands(w, u):
        return ("S3", KEPT, 0, u, 0, event, False)
    return ("S4", LEFT, ruin_site_of(w, u), u, 0, w.settlements[u]["ruin_event"] or event, False)


def place_fate(w, s, e, plunder, keeper_ended):
    """P6-06 5.2 (site form): (rule, state, site, settlement, from_site, event); F2 gives state None."""
    r = site_row(w, s)
    if r is None:
        fatal("places: site s%d does not exist" % s)
    u = r["settlement"]
    if plunder and u != 0:
        C = plunder_target(w, u)
        if C == LOST:
            return ("F2", None, s, u, 0, e)
        if C is not None:
            return ("F1", PLUNDERED, 0, C, s, w.settlements[u]["ruin_event"])
    if site_open(w, s) and (u == 0 or stands(w, u)) and not keeper_ended:
        return ("F3", KEPT, s, u, 0, e)
    return ("F4", LEFT, s, u, 0, e)


# ---------------------------------------------------------------------------
# 4 chronicles: rows (id, kind, subject_type, subject, from_year, to_year, events, state, site, settlement, from_site,
# event)
# ---------------------------------------------------------------------------

class Chronicles:
    def __init__(self):
        self.rows = []
        self.no_place = 0
        self.survived = 0
        self.rules = {}     # (kind, subject) -> rule word, for the grids


def order_battles(w, o):
    return naming(w, "order_fought", "order", o)


def derive_chronicles(w, t):
    res = Chronicles()
    rows = []
    if t["annals"] == 1:
        for c in sorted(w.civs):
            cv = w.civs[c]
            if cv["capital"] == 0:
                continue
            fy, ty = cv["founded_year"], (cv["ended"] if cv["ended"] is not None else w.E)
            if ty - fy < t["annals_min_years"]:
                continue
            n = 0
            for e in sorted(w.parts):
                if fy <= w.year(e) <= ty and any(p[2] == 3 and p[3] == c for p in w.parts[e]):
                    n += 1
            # 4.2 as amended by L-H7: annals are never plundered, whatever `plunder` says, so only S3 and S4 apply
            # and `chronicles.survived` counts rolls only.
            rule, st, site, sett, frm, ev, lost = settlement_fate(w, cv["capital"], cv["founding_event"], False)
            assert not lost
            rows.append((ANNALS, 3, c, fy, ty, n, st, site, sett, frm, ev))
            res.rules[(ANNALS, c)] = rule
    if t["rolls"] == 1:
        for o in sorted(w.factions):
            f = w.factions[o]
            if f["kind"] != FACTION_ORDER:
                continue
            bs = order_battles(w, o)
            if len(bs) < t["roll_min_battles"]:
                continue
            L = last_seat(w, o)
            if L == 0:
                res.no_place += 1
                continue
            fy, ty = f["founded_year"], (f["ended"] if f["ended"] is not None else w.E)
            h = serves_host(w, o) if f["status"] == 4 else 0
            if f["ended"] is None and site_open(w, L):
                row, rule = (KEPT, L, site_row(w, L)["settlement"], 0, site_row(w, L)["origin_event"]), "R1"
            elif f["status"] == 4 and h and cap(w, h):
                row, rule = (CARRIED, 0, cap(w, h), L, latest_bereft(w, o, 1)), "R2"
            else:
                Ls = site_row(w, L)
                e = Ls.get("ending_event", 0) or f["ending_event"] or Ls["origin_event"]
                fr, st, site, sett, frm, ev = place_fate(w, L, e, t["plunder"] == 1, f["ended"] is not None)
                if st is None:
                    res.survived += 1
                    st, site, sett, frm, ev = LEFT, L, Ls["settlement"], 0, e
                row, rule = (st, site, sett, frm, ev), "R3" + fr
            rows.append((ROLL, 7, o, fy, ty, len(bs)) + row)
            res.rules[(ROLL, o)] = rule
    rows.sort(key=lambda r: (r[0], r[2]))
    res.rows = [(i + 1,) + r for i, r in enumerate(rows)]
    return res


# ---------------------------------------------------------------------------
# 5, 6, 7: hooks. A candidate: dict(t, gt, gid, tt, tid, place, event, params, rank, fallback, floor)
# ---------------------------------------------------------------------------

class Hooks:
    def __init__(self):
        self.rows = []      # (id, template, gt, gid, tt, tid, site, settlement, region, x, y, year, event, fallback, floor)
        self.params = []    # (hook, seq, value)
        self.capped = 0
        self.fallback = 0
        self.floor_added = 0
        self.floor_short = 0
        self.skipped = 0
        self.variety_short = 0
        self.capped_by = {}     # template -> count (HK6)
        self.unspecified = {}   # drops the spec does not name (H-T7), by template
        self.cands = {}         # template -> candidates after duplicates (the census)
        self.t25_dropped = 0    # T25 candidates dropped for want of a standing settlement (invariant 6)


def giver_ok(w, gt, gid):
    if gt == 3:
        return live(w, gid)
    if gt == 4:
        return stands(w, gid)
    if gt == 6:
        return alive(w, gid)
    if gt == 7:
        return not_ended(w, gid)
    return False


class Ctx:
    def __init__(self, w, t, chron, caps):
        self.w, self.t, self.chron, self.caps = w, t, chron, caps
        self.res = Hooks()
        self.rows = {}      # template -> final candidates (after cap), regular
        self.roll_of = {r[3]: r[0] for r in chron.rows if r[1] == ROLL}
        self.faction_count = {}   # P6-07b 6.4: faction -> regular rows kept so far
        self.chron_by_id = {r[0]: r for r in chron.rows}

    def cand(self, out, tno, natural, target, place, event, params, rank=None, force_fallback=False, no_fallback=False):
        """5.2: the giver, fallback, drop; appends to out."""
        w = self.w
        X = target[1] if target[0] == 4 else 0
        fb = 0
        if natural is not None and not force_fallback and giver_ok(w, natural[0], natural[1]):
            g = natural
        else:
            n = nearest_town(w, (place["x"], place["y"]), X)
            if n == 0:
                self.res.skipped += 1
                return
            g = (4, n)
            fb = 0 if no_fallback else 1
        if g == target:
            fatal("t%d: giver equals target %s" % (tno, g))
        year = w.year(event)
        out.append(dict(t=tno, gt=g[0], gid=g[1], tt=target[0], tid=target[1], place=place, event=event,
                        year=year, params=tuple(params), rank=rank if rank is not None else (-year, -event),
                        fallback=fb, floor=0))

    def unspec(self, tno):
        self.res.unspecified[tno] = self.res.unspecified.get(tno, 0) + 1

    def finish(self, tno, cands):
        """5.6 then 7.1."""
        best = {}
        order = []
        for c in cands:
            k = (c["gt"], c["gid"], c["tt"], c["tid"])
            if k not in best:
                best[k] = c
                order.append(k)
            elif tno == 23 and V052 and self.t.get("books_oldest_first", 0) == 1:
                if c["event"] < best[k]["event"]:   # P6-07b 6.5: T23 keeps the smallest event id
                    best[k] = c
            elif c["event"] > best[k]["event"]:   # H-T6: an equal event id keeps the first in scan order
                best[k] = c
        cs = [best[k] for k in order]
        cs.sort(key=lambda c: (c["rank"], c["tt"], c["tid"], c["gt"], c["gid"]))
        self.res.cands[tno] = cs
        dropped = 0
        if tno == 21 and V052 and self.t.get("road_one_per_ruin", 0) == 1:   # P6-07b 6.3 (F5)
            w = self.w
            ruins, events, keep = set(), set(), []
            for c in cs:
                a, b = c["params"][0], c["params"][1]
                ruin = 0 if stands(w, a) and stands(w, b) else (b if stands(w, a) else a)
                if (ruin != 0 and ruin in ruins) or c["event"] in events:
                    dropped += 1
                    continue
                if ruin:
                    ruins.add(ruin)
                events.add(c["event"])
                keep.append(c)
            cs = keep
        k = self.caps.get(tno, 0)
        fcap = self.t.get("faction_cap", 0) if V052 else 0
        if fcap >= 1:   # P6-07b 6.4 (F6): walk in rank order, a cap per faction over the regular rows of templates <= n
            kept, rest = [], []
            for c in cs:
                fs = factions_of(c)
                if len(kept) < k and all(self.faction_count.get(f, 0) < fcap for f in fs):
                    kept.append(c)
                    for f in fs:
                        self.faction_count[f] = self.faction_count.get(f, 0) + 1
                else:
                    rest.append(c)
        else:
            kept, rest = cs[:k], cs[k:]
        self.res.capped += len(rest) + dropped
        self.res.capped_by[tno] = len(rest) + dropped
        self.rows[tno] = kept
        return kept, rest


def points_at(ctx, c):
    """2: the sites a candidate or row points at."""
    out = set()
    if c["place"]["site"]:
        out.add(c["place"]["site"])
    if c["tt"] == 9:
        out.add(c["tid"])
    for (key, ty), v in zip(TPL[c["t"]][5], c["params"]):
        if ty == 9 and v:
            out.add(v)
    if c["tt"] == TYPE_CHRONICLE:
        k = ctx.chron_by_id.get(c["tid"])
        if k and k[8]:
            out.add(k[8])
    return out


def t1(ctx):
    w, out = ctx.w, []
    for a in sorted(w.artifacts):
        h = open_holding(w, a)
        if h is None or h["state"] != HOLD_LOST:
            continue
        nat = None
        civ = w.artifacts[a]["civ"]
        if live(w, civ):
            nat = (3, civ)
        else:
            ks = [x for x in w.holdings[a] if x["state"] == HOLD_KEPT]
            if ks and live(w, ks[-1]["holder"]):
                nat = (3, ks[-1]["holder"])
        s = prize_site(w, a)
        if s:
            place = place_site(w, s)
        else:
            if V052 and h["region"] not in w.regions:   # P6-07b audit A2: an unresolved region skips
                ctx.res.skipped += 1
                continue
            place = dict(site=0, settlement=h["settlement"], region=h["region"], x=h["x"], y=h["y"])
        cast = 1 if w.is_kind(h["event"], "artifact_cast_out") else 0
        force = False
        if V052 and ctx.t.get("relic_cast_out_cult", 0) == 1 and cast == 1:   # P6-07b 6.1 (F1)
            gd = w.artifacts[a].get("god", 0)
            cults = [f for f in sorted(w.factions) if gd != 0 and w.factions[f]["kind"] == FACTION_CULT and
                     w.factions[f]["god"] == gd and w.factions[f]["ended"] is None]
            nat = (7, cults[0]) if cults else None
            force = not cults
        carried = 1 if s in w.sites and w.sites[s]["kind"] == SITE_LAIR else 0
        dg = w.dungeons.get(s)
        mon = dg["inh"] if dg and dg["itype"] == INH_MONSTER else 0
        ctx.cand(out, 1, nat, (10, a), place, h["event"], (s, cast, carried, mon), force_fallback=force)
    return out


def t2(ctx):
    w, out = ctx.w, []
    for a in sorted(w.artifacts):
        h = open_holding(w, a)
        if h is None or h["state"] != HOLD_HOARDED or not living(w, h["holder"]):
            continue
        m = h["holder"]
        civ = w.artifacts[a]["civ"]
        c1 = w.first(h["event"], "civilization")
        nat = (3, civ) if live(w, civ) else ((3, c1) if live(w, c1) else None)
        L = w.monsters[m]["lair_site"]
        if not site_row(w, L):
            ctx.unspec(2)
            continue
        ctx.cand(out, 2, nat, (10, a), place_site(w, L), h["event"], (m, L))
    return out


def t3(ctx):
    w, out = ctx.w, []
    for a in sorted(w.artifacts):
        h = open_holding(w, a)
        if h is None or h["state"] != HOLD_KEPT or art_class(w, a) not in (3, 4):
            continue
        k, civ = h["holder"], w.artifacts[a]["civ"]
        if k == civ or not live(w, civ) or not live(w, k):
            continue
        xs = [e for e in naming(w, "artifact_taken", "artifact", a)
              if w.first(e, "taker") == k and w.year(e) <= h["from_year"]]
        ev = xs[-1] if xs else h["event"]
        ctx.cand(out, 3, (3, civ), (10, a), seat_place(w, k), ev, (k, ev))
    return out


def t4(ctx):
    w, out = ctx.w, []
    for a in sorted(w.artifacts):
        h = open_holding(w, a)
        if h is None or h["state"] != HOLD_KEPT or not live(w, h["holder"]):
            continue
        r = h["holder"]
        xs = [e for e in naming(w, "artifact_corrupted", "artifact", a)
              if w.first(e, "civilization") == r and w.year(e) >= h["from_year"]]
        if not xs:
            continue
        ctx.cand(out, 4, (3, r), (10, a), seat_place(w, r), xs[-1], (ruler_at_e(w, r), xs[-1]))
    return out


def t5(ctx):
    w, out = ctx.w, []
    for f in sorted(w.figures):
        x = w.figures[f]
        if x["role"] != ROLE_HERO or x["status"] != 2 or x["died"] is not None:
            continue
        cs = naming(w, "bearer_corrupted", "figure", f)
        if not cs:
            continue
        R = 0
        for e in sorted(w.parts, reverse=True):
            if w.events[e][2] != 0 and any(p[2] == 6 and p[3] == f for p in w.parts[e]):
                R = w.events[e][2]
                break
        if R == 0:
            ctx.unspec(5)
            continue
        arts = [a for a in sorted(w.artifacts) if (lambda h: h is not None and h["state"] == HOLD_BORNE and
                                                   h["holder"] == f)(open_holding(w, a))]
        ctx.cand(out, 5, (3, x["civ"]), (6, f), place_region(w, R), cs[-1], (arts[0] if arts else 0, cs[-1], x["civ"]))
    return out


def t6(ctx):
    w, out = ctx.w, []
    for a in sorted(w.artifacts):
        cs = naming(w, "bearer_corrupted", "artifact", a)
        h = open_holding(w, a)
        if not cs or h is None or h["state"] != HOLD_BURIED:
            continue
        g = h["holder"]
        s = prize_site(w, a) or resting_places(w).get(g, 0)
        if s == 0:
            ctx.res.skipped += 1
            continue
        ctx.cand(out, 6, None, (9, s), place_site(w, s), h["event"], (a, g, len(cs)), force_fallback=True)
    return out


def t7(ctx):
    w, out = ctx.w, []
    keys = ("deep_woken", "deep_sealed", "hold_lost", "warren_sealed")
    kids = {w.kind(k) for k in keys}
    by_m = {}
    for e in sorted(w.events):
        if w.events[e][1] in kids:
            m = w.first(e, "monster")
            if m:
                by_m[m] = e
    for m in sorted(w.monsters):
        if not living(w, m) or w.monster_kinds.get(w.monsters[m]["kind"], {}).get("wake") != WAKE_DEEP:
            continue
        x = by_m.get(m)
        if not x or not (w.is_kind(x, "deep_sealed") or w.is_kind(x, "warren_sealed")):
            continue
        L = w.monsters[m]["lair_site"]
        if not L or not site_open(w, L):
            continue
        c1 = w.first(x, "civilization")
        u = w.events[x][3]
        nat = None
        if live(w, c1):
            nat = (3, c1)
        elif stands(w, u) and live(w, w.settlements[u]["owner_civ"]):
            nat = (3, w.settlements[u]["owner_civ"])
        ctx.cand(out, 7, nat, (8, m), place_site(w, L), x, (L, u, 1 if w.is_kind(x, "warren_sealed") else 0))
    return out


def t8(ctx):
    w, out = ctx.w, []
    for r in w.relations:
        if r["kind"] != "hidden_in" or r["until"] is not None:
            continue
        f, u = r["a_id"], r["b_id"]
        if not stands(w, u) or not not_ended(w, f):
            continue
        ctx.cand(out, 8, (3, w.settlements[u]["owner_civ"]), (4, u), place_settlement(w, u), r["since_event"],
                 (f, w.factions[f]["god"]))
    return out


def t9(ctx):
    w, out = ctx.w, []
    for s in sorted(w.sites):
        x = w.sites[s]
        if x["kind"] != SITE_SANCTUM or not w.is_kind(x["origin_event"], "cult_suppressed"):
            continue
        f = w.first(x["origin_event"], "faction")
        if not not_ended(w, f):
            continue
        ctx.cand(out, 9, (3, x["founder_civ"]), (9, s), place_site(w, s), x["origin_event"], (f, w.factions[f]["god"]))
    return out


def t10(ctx):
    w, out = ctx.w, []
    for x in events_of(w, "cult_uncovered"):
        ref = w.value(x, "refuge")
        if ref not in (1, 2):
            continue
        S, f, u, r = w.first(x, "site"), w.first(x, "faction"), w.first(x, "settlement"), w.first(x, "civilization")
        if S == 0 or not site_open(w, S) or not not_ended(w, f) or not live(w, r):
            continue
        ctx.cand(out, 10, (3, r), (9, S), place_site(w, S), x, (f, u, ref))
    return out


DEED_KINDS = {3: "alliance_betrayed", 4: "people_expelled", 5: "cult_suppressed", 6: "exiled"}


def t11(ctx):
    w, out = ctx.w, []
    for k in events_of(w, "artifact_corrupted"):
        d = w.value(k, "deed")
        if d not in DEED_KINDS:
            continue
        r = w.first(k, "civilization")
        D = next((e for e in w.kids.get(k, ()) if w.is_kind(e, DEED_KINDS[d])), 0)
        if D == 0:
            ctx.res.skipped += 1
            continue
        if not live(w, r):
            continue
        Rr = 0
        if d == 3:
            b = w.first(D, "betrayed")
            if not live(w, b):
                continue
            ctx.cand(out, 11, (3, b), (3, r), seat_place(w, r), D, (d, k, 0))
        elif d == 4:
            u, Rr = w.first(D, "settlement"), w.first(D, "race")
            if not stands(w, u):
                continue
            uc = (w.settlements[u]["x"], w.settlements[u]["y"])
            best = None
            for c in sorted(w.civs):
                if live(w, c) and w.civs[c]["race"] == Rr and cap(w, c):
                    cu = w.settlements[cap(w, c)]
                    key = (d2((cu["x"], cu["y"]), uc), c)
                    if best is None or key < best:
                        best = key
            ctx.cand(out, 11, (3, best[1]) if best else None, (4, u), place_settlement(w, u), D, (d, k, Rr))
        elif d == 5:
            f = w.first(D, "faction")
            if not not_ended(w, f):
                continue
            ctx.cand(out, 11, (7, f), (3, r), seat_place(w, r), D, (d, k, 0))
        elif d == 6:
            g = w.first(D, "figure")
            if not alive(w, g):
                continue
            ctx.cand(out, 11, (6, g), (3, r), seat_place(w, r), D, (d, k, 0))
    return out


def orders(w):
    return [o for o in sorted(w.factions) if w.factions[o]["kind"] == FACTION_ORDER]


def t12(ctx):
    w, out = ctx.w, []
    for o in orders(w):
        f = w.factions[o]
        if f["status"] != 4:
            continue
        h = serves_host(w, o)
        L = last_seat(w, o)
        if not live(w, h) or L == 0:
            continue
        e = latest_bereft(w, o, 1)
        if e == 0:
            ctx.unspec(12)
            continue
        ctx.cand(out, 12, (7, o), (9, L), place_site(w, L), e, (h, f["civ"], ctx.roll_of.get(o, 0)))
    return out


def t13(ctx):
    w, out = ctx.w, []
    for o in orders(w):
        f = w.factions[o]
        if f["status"] != 5:
            continue
        L = last_seat(w, o)
        H = L if L and site_open(w, L) else 0
        if H == 0:
            continue
        e = latest_bereft(w, o, 0)
        if e == 0:
            ctx.unspec(13)
            continue
        st, si = 0, 0
        for r in w.relations:
            if r["kind"] == "sworn" and r["a_type"] == 7 and r["a_id"] == o and r["until"] is None:
                st, si = r["b_type"], r["b_id"]
                break
        ctx.cand(out, 13, (7, o), (9, H), place_site(w, H), e, (st, si, ctx.roll_of.get(o, 0)))
    return out


def t14(ctx):
    w, out = ctx.w, []
    for o in orders(w):
        f = w.factions[o]
        if f["ending"] != 3:
            continue
        L = last_seat(w, o)
        if L == 0:
            continue
        if not f["ending_event"]:
            ctx.unspec(14)
            continue
        ctx.cand(out, 14, (3, f["civ"]), (9, L), place_site(w, L), f["ending_event"], (o, ctx.roll_of.get(o, 0)))
    return out


def t15(ctx):
    w, out = ctx.w, []
    opened = events_of(w, "chapter_opened")
    for x in events_of(w, "guild_driven_out"):
        r, g = w.first(x, "civilization"), w.first(x, "guild")
        if not live(w, r):
            continue
        if any(w.first(e, "guild") == g and w.first(e, "civilization") == r and w.year(e) > w.year(x) for e in opened):
            continue
        ctx.cand(out, 15, (7, g), (3, r), seat_place(w, r), x, (w.value(x, "motive"), w.first(x, "settlement")))
    return out


def t16(ctx):
    w, out = ctx.w, []
    t7m = {c["tid"] for c in ctx.rows.get(7, ())}
    near = ctx.t["near_cells"]
    for m in sorted(w.monsters):
        if not living(w, m) or m in t7m:
            continue
        L = w.monsters[m]["lair_site"]
        if not L or not site_open(w, L):
            continue
        Ls = site_row(w, L)
        best = None
        for u in sorted(w.settlements):
            if u == Ls["settlement"] or not stands(w, u):
                continue
            k = (d2((Ls["x"], Ls["y"]), (w.settlements[u]["x"], w.settlements[u]["y"])), u)
            if best is None or k < best:
                best = k
        if best is None or best[0] > near * near:
            continue
        dd, u = best
        raids = [e for e in naming(w, "monster_raid", "monster", m) if w.events[e][3] == u]
        raid = raids[-1] if raids else 0
        rank = ((1 if raid == 0 else 0), dd, m) if V052 and ctx.t.get("lair_raid_first", 0) == 1 else (dd, m)
        ctx.cand(out, 16, (4, u), (8, m), place_site(w, L), Ls["origin_event"], (L, math.isqrt(dd), raid), rank=rank)
    return out


def t17(ctx):
    w, out = ctx.w, []
    for f in sorted(w.figures):
        x = w.figures[f]
        if x["role"] != ROLE_CLAIMANT_FIG or x["status"] != 2 or x["died"] is not None:
            continue
        c = x["civ"]
        if not live(w, c):
            continue
        xs = naming(w, "exiled", "figure", f)
        ev = xs[-1] if xs else x["start_event"]
        h = w.first(ev, "host")   # H-T12: x's host, also when x is the start event
        place = place_settlement(w, cap(w, h)) if live(w, h) and cap(w, h) else seat_place(w, c)
        ctx.cand(out, 17, (6, f), (3, c), place, ev, (h, ruler_at_e(w, c)))
    return out


def pair_rows(w, kind, a, b):
    return [r for r in w.relations if r["kind"] == kind and r["a_type"] == 3 and r["b_type"] == 3 and
            {r["a_id"], r["b_id"]} == {a, b} and r["a_id"] != r["b_id"]]


def claim_conditions(w, t, C, c, h):
    """6.2 T18 (a) to (g): a dict of the conditions' truth values."""
    E = w.E
    out = {}
    out["a"] = live(w, c) and live(w, h)
    out["b"] = E - w.year(C) <= t["claim_years"]
    out["c"] = not any(w.is_kind(e, "claim_dropped") for e in w.kids.get(C, ()))
    out["d"] = not any(r["since_event"] > C for r in pair_rows(w, "war", c, h))
    al = pair_rows(w, "alliance", c, h)
    out["e"] = not any(r["since_event"] > C for r in al) and not any(r["until"] is None for r in al)
    ok = True
    for X in events_of(w, "vassal_submitted"):
        if X <= C:
            continue
        v, o = w.first(X, "vassal"), w.first(X, "overlord")
        zs = {o}
        for r in w.relations:
            if r["a_type"] != 3 or r["b_type"] != 3 or not in_force_at_event(r, X):
                continue
            if r["kind"] == "alliance" and o in (r["a_id"], r["b_id"]):
                z = r["b_id"] if r["a_id"] == o else r["a_id"]
                if z != v:
                    zs.add(z)
            elif r["kind"] == "vassal" and r["b_id"] == o and r["a_id"] != v:
                zs.add(r["a_id"])
        if any({c, h} == {v, z} for z in zs):
            ok = False
            break
    out["f"] = ok
    out["g"] = not bound_at_e(w, c, h)
    return out


def overlord_at_e(w, c):
    for r in w.relations:
        if r["kind"] == "vassal" and r["a_type"] == 3 and r["a_id"] == c and r["until"] is None:
            return r["b_id"]
    return 0


def bound_at_e(w, c, h):
    """(g): FA-01 8.1 at E."""
    vs = [r for r in w.relations if r["kind"] == "vassal" and r["until"] is None and r["a_type"] == 3]
    if any({r["a_id"], r["b_id"]} == {c, h} for r in vs):
        return True
    oc, oh = overlord_at_e(w, c), overlord_at_e(w, h)
    if oc and oc == oh:
        return True
    for o, other in ((oc, h), (oh, c)):
        if o and any(r["until"] is None for r in pair_rows(w, "alliance", o, other)):
            return True
    return False


def claim_target(w, C):
    """T18's target and place: ((type, id), place) or None."""
    h = w.first(C, "holder")
    if w.is_kind(C, "claim"):
        R = w.events[C][2]
        if any(x[0] == R and x[2] is None and x[3] == h for x in w.control):
            return (5, R), place_region(w, R)
        return None
    for _s, role, _t, u in w.parts.get(C, ()):
        if role == "settlement" and stands(w, u) and w.settlements[u]["owner_civ"] == h:
            return (4, u), place_settlement(w, u)
    return None


def claims_admitted(w, t, conds="abcdefg"):
    out = []
    for C in sorted(set(events_of(w, "claim")) | set(events_of(w, "claim_settlements"))):
        c, h = w.first(C, "claimant"), w.first(C, "holder")
        k = claim_conditions(w, t, C, c, h)
        if all(k[x] for x in conds):
            out.append(C)
    return out


def t18(ctx):
    w, out = ctx.w, []
    for C in claims_admitted(w, ctx.t):
        tg = claim_target(w, C)
        if tg is None:
            continue
        c, h = w.first(C, "claimant"), w.first(C, "holder")
        ctx.cand(out, 18, (3, c), tg[0], tg[1], C, (h,))
    return out


def t19(ctx):
    w, out = ctx.w, []
    for r in w.relations:
        if r["kind"] != "vassal" or r["until"] is not None or r["a_type"] != 3:
            continue
        v, o = r["a_id"], r["b_id"]
        if not live(w, v) or not live(w, o):
            continue
        G, gr = 0, 0
        for key, g, test in (("vassal_tribute", 1, lambda e: w.first(e, "payer") == v and w.first(e, "payee") == o),
                             ("vassal_refused", 2, lambda e: w.first(e, "vassal") == v and w.first(e, "overlord") == o
                              and w.value(e, "counted") == 1),
                             ("vassal_rebelled", 3, lambda e: w.first(e, "rebel") == v and w.first(e, "overlord") == o)):
            for e in events_of(w, key):
                if w.year(e) >= r["since"] and test(e) and e > G:
                    G, gr = e, g
        if G == 0:
            continue
        ctx.cand(out, 19, (3, v), (3, o), seat_place(w, o), G, (gr, r["since_event"]))
    return out


def t20(ctx):
    w, out = ctx.w, []
    for x in events_of(w, "hero_slain"):
        f, m = w.first(x, "figure"), w.first(x, "monster")
        if not living(w, m):
            continue
        L = w.monsters[m]["lair_site"]
        if not L or not site_open(w, L):
            continue
        art = 0
        for a in sorted(w.artifacts):
            h = open_holding(w, a)
            if h is not None and h["state"] == HOLD_HOARDED and h["holder"] == m and \
                    any(y["seq"] < h["seq"] and y["state"] == HOLD_BORNE and y["holder"] == f for y in w.holdings[a]):
                art = a
                break
        civ = w.figures[f]["civ"] if f in w.figures else 0
        ctx.cand(out, 20, (3, civ), (9, L), place_site(w, L), x, (f, m, art))
    return out


def t21(ctx):
    w, out = ctx.w, []
    for rid in sorted(w.roads):
        r = w.roads[rid]
        if r["kind"] not in (1, 2) or r["ended"] is None:
            continue
        a, b = r["from"], r["to"]
        if not stands(w, a) and not stands(w, b):
            continue
        g = a if stands(w, a) else b
        ev = r["ending_event"] or r["built_event"]
        br = w.value(r["built_event"], "bridges") if w.is_kind(r["built_event"], "road_built") else 0
        ctx.cand(out, 21, (4, g), (11, rid), place_settlement(w, g), ev, (a, b, br), rank=(-br, -r["ended"], rid))
    return out


def chronicle_giver(ctx, k):
    return (3, k[3]) if k[1] == ANNALS else (7, k[3])


def chronicle_place(ctx, k):
    return place_site(ctx.w, k[8]) if k[8] else place_settlement(ctx.w, k[9])


def t22(ctx):
    out = []
    for k in ctx.chron.rows:
        if k[7] not in (LEFT, PLUNDERED):
            continue
        ctx.cand(out, 22, chronicle_giver(ctx, k), (12, k[0]), chronicle_place(ctx, k), k[11], (k[7],))
    return out


def t23(ctx):
    w, out = ctx.w, []
    guilds = [g for g in guilds_of_learning(w) if not_ended(w, g)]
    houses = {g: house_of(w, g) for g in guilds}
    for k in w.copies:
        s = k["site"]
        if k["state"] not in (2, 4) or s == 0 or s not in w.dungeons:
            continue
        b = k["book"]
        f = w.books[b]["author"]
        fg = w.figures.get(f, {})
        g = next((g for g in guilds if w.factions[g]["founder"] == f), 0)
        if not g and fg:
            r = w.civs[fg["civ"]]["race"] if fg["civ"] else fg["race"]
            sd = side_of_race(w, r)
            g = next((g for g in guilds if w.guild_kinds[w.factions[g]["subkind"]]["side"] == sd), 0)
        if not g:
            sc = site_row(w, s)
            best = None
            for x in guilds:
                H = houses[x]
                if not H:
                    continue
                hr = w.sites[H]
                key = (d2((hr["x"], hr["y"]), (sc["x"], sc["y"])), x)
                if best is None or key < best:
                    best = key
            g = best[1] if best else 0
        rank = (w.year(k["event"]), k["event"]) if V052 and ctx.t.get("books_oldest_first", 0) == 1 else None
        ctx.cand(out, 23, (7, g) if g else None, (9, s), place_site(w, s), k["event"], (k["id"], b, f), rank=rank)
    return out


def t24(ctx):
    w, out = ctx.w, []
    t6s = {c["tid"] for c in ctx.rows.get(6, ())}
    for s in sorted(w.dungeons):
        d = w.dungeons[s]
        if d["itype"] != INH_RESTLESS or s in t6s:
            continue
        dead = d["inh"]
        art = 0
        if dead:
            for a in sorted(w.artifacts):
                h = open_holding(w, a)
                if h is not None and h["state"] == HOLD_BURIED and h["holder"] == dead:
                    art = a
                    break
        ctx.cand(out, 24, None, (9, s), place_site(w, s), site_row(w, s)["origin_event"], (dead, art), no_fallback=True)
    return out


def prize_q(kind):
    return 0 if kind in (1, 3) else (1 if kind == 2 else 2)


def prize_dungeons(w):
    out = {}
    for p in w.prizes:
        if p["site"] in w.dungeons:
            out.setdefault(p["site"], []).append(p)
    return out


def t25_candidates(ctx, pointed):
    """6.2 T25 over the prize dungeons not in `pointed`, ranked; drops for want of a giver are counted by the caller."""
    w = ctx.w
    out = []
    drops = 0
    for s, ps in sorted(prize_dungeons(w).items()):
        if s in pointed:
            continue
        p = min(ps, key=lambda p: (prize_q(p["kind"]), -p["worth"], p["id"]))
        if V052 and p["source_event"] not in w.events:   # P6-07b audit A1: an unresolved event drops the candidate
            drops += 1
            continue
        before = ctx.res.skipped
        ctx.cand(out, 25, None, (9, s), place_site(w, s), p["source_event"], (p["id"],),
                 rank=(prize_q(p["kind"]), -p["worth"], s), no_fallback=True)
        drops += ctx.res.skipped - before
        ctx.res.skipped = before
    out.sort(key=lambda c: (c["rank"], c["tt"], c["tid"], c["gt"], c["gid"]))
    return out, drops


RULES = (t1, t2, t3, t4, t5, t6, t7, t8, t9, t10, t11, t12, t13, t14, t15, t16, t17, t18, t19, t20, t21, t22, t23, t24)


def derive_hooks(w, chron, t, caps):
    ctx = Ctx(w, t, chron, caps)
    for i, rule in enumerate(RULES):
        ctx.finish(i + 1, rule(ctx))
    pointed = set()
    for n in range(1, 25):
        for c in ctx.rows[n]:
            pointed |= points_at(ctx, c)
    c25, drops = t25_candidates(ctx, pointed)
    ctx.res.skipped += drops
    ctx.res.t25_dropped = drops
    kept, rest = c25[:caps.get(25, 0)], c25[caps.get(25, 0):]
    ctx.res.capped += len(rest)
    ctx.res.capped_by[25] = len(rest)
    ctx.res.cands[25] = c25
    ctx.rows[25] = kept
    rows = [c for n in range(1, 26) for c in ctx.rows[n]]
    # 7.2 the floor
    if t["floor"] == 1:
        rows = floor(ctx, rows)
    for c in rows:
        ctx.res.fallback += c["fallback"]
    if V057:   # P6-08a 12a.1: T26 after the floor, not in its counts
        c26, drops = t26_candidates(ctx)
        ctx.res.skipped += drops
        cap26 = caps.get(26, 0)
        ctx.res.capped += max(0, len(c26) - cap26)
        ctx.res.capped_by[26] = max(0, len(c26) - cap26)
        ctx.res.cands[26] = c26
        ctx.rows[26] = c26[:cap26]
        rows = rows + c26[:cap26]
    rows.sort(key=lambda c: (c["t"], c["tt"], c["tid"], c["gt"], c["gid"]))
    for i, c in enumerate(rows):
        hid = i + 1
        p = c["place"]
        ctx.res.rows.append((hid, c["t"], c["gt"], c["gid"], c["tt"], c["tid"], p["site"], p["settlement"], p["region"],
                             p["x"], p["y"], c["year"], c["event"], c["fallback"], c["floor"]))
        for seq, v in enumerate(c["params"]):
            ctx.res.params.append((hid, seq + 1, v))
    return ctx.res, ctx


def floor(ctx, rows):
    w, t = ctx.w, ctx.t
    have = lambda n: any(c["t"] == n for c in rows)   # noqa: E731
    K = len({c["t"] for c in rows})

    def pointed():
        s = set()
        for c in rows:
            s |= points_at(ctx, c)
        return s

    def next25():
        cs, drops = t25_candidates(ctx, pointed())
        taken = {c["tid"] for c in rows if c["t"] == 25}
        cs = [c for c in cs if c["tid"] not in taken]
        return cs[0] if cs else None, drops

    def chron_list():
        targets = {c["tid"] for c in rows if c["tt"] == TYPE_CHRONICLE}
        ks = [k for k in ctx.chron.rows if k[7] == KEPT and k[0] not in targets]
        ks.sort(key=lambda k: (-k[6], k[0]))
        return ks

    def chron_row(k):
        out = []
        ctx.cand(out, 22, chronicle_giver(ctx, k), (12, k[0]), chronicle_place(ctx, k), k[11], (k[7],))
        return out[0] if out else None

    def add(c):
        c = dict(c, floor=1)
        rows.append(c)
        ctx.res.floor_added += 1

    # step 1: variety
    done25 = done22 = False
    while K < t["floor_templates"]:
        if not have(25) and not done25:
            done25 = True
            c, _d = next25()
            if c is not None:
                add(c)
                K += 1
                continue
        if not have(22) and not done22:
            done22 = True
            for k in chron_list():
                c = chron_row(k)
                if c is not None:
                    add(c)
                    K += 1
                    break
            continue
        break
    ctx.res.variety_short = max(0, t["floor_templates"] - K)
    # step 2: count, prize talk
    while len(rows) < t["floor_hooks"]:
        c, _d = next25()
        if c is None:
            break
        add(c)
    # step 3: count, chronicles
    while len(rows) < t["floor_hooks"]:
        ks = chron_list()
        added = False
        for k in ks:
            c = chron_row(k)
            if c is not None:
                add(c)
                added = True
                break
        if not added:
            break
    ctx.res.floor_short = max(0, t["floor_hooks"] - len(rows))
    return rows


def meta_of(t, chron, res):
    m = {"chronicles.no_place": str(chron.no_place), "chronicles.survived": str(chron.survived)}
    for n in FIELD_NAMES:
        m["hooks." + n] = str(t[n])
    for n in COUNT_KEYS:
        m["hooks." + n] = str(getattr(res, n))
    return {k: m[k] for k in META_KEYS}


def tuning_from_meta(meta):
    return {n: int(meta.get("hooks." + n, "0")) if n in NEW_052 else int(meta["hooks." + n]) for n in FIELD_NAMES}


def template_rows(titles_forms_caps):
    """9.2: quest_template rows (id, key, title, form, class, target_type, cap) and quest_template_param rows."""
    tr, pr = [], []
    for c in CATALOGUE:
        title, form, cp = titles_forms_caps[c[0]]
        tr.append((c[0], c[1], title, form, c[2], c[4], cp))
        for i, (k, ty) in enumerate(c[5]):
            pr.append((c[0], i + 1, k, ty))
    return tr, pr


def run(w, t, caps):
    chron = derive_chronicles(w, t)
    res, ctx = derive_hooks(w, chron, t, caps)
    return chron, res, ctx


# ---------------------------------------------------------------------------
# World report v10 (13)
# ---------------------------------------------------------------------------

def hook_points(w, chron, row, params):
    """2 for a stored row: the sites it points at."""
    out = set()
    if row[6]:
        out.add(row[6])
    if row[4] == 9:
        out.add(row[5])
    for (key, ty), v in zip(TPL[row[1]][5], params):
        if ty == 9 and v:
            out.add(v)
    if row[4] == TYPE_CHRONICLE:
        k = next((k for k in chron if k[0] == row[5]), None)
        if k and k[8]:
            out.add(k[8])
    return out


def params_by_hook(params):
    out = {}
    for h, _s, v in params:
        out.setdefault(h, []).append(v)
    return out


def findables(w, chron):
    """16.3 Q3: (site) of each findable F: artifact and item prizes, copies at a dungeon, left chronicles at a dungeon."""
    out = [p["site"] for p in w.prizes if p["kind"] in (1, 3)]
    out += [k["site"] for k in w.copies if k["site"] in w.dungeons]
    out += [k[8] for k in chron if k[7] == LEFT and k[8] in w.dungeons]
    return out


def pointed_sites(w, chron, rows, params):
    pb = params_by_hook(params)
    s = set()
    for r in rows:
        s |= hook_points(w, chron, r, pb.get(r[0], []))
    return s


def chronicle_block(w, chron, survived):
    return ["[chronicles]", "chronicles = %d" % len(chron),
            "by_kind = %d/%d" % tuple(sum(1 for k in chron if k[1] == x) for x in (1, 2)),
            "by_state = %d/%d/%d/%d" % tuple(sum(1 for k in chron if k[7] == x) for x in (1, 2, 3, 4)),
            "in_dungeons = %d" % sum(1 for k in chron if k[8] in w.dungeons), "survived = %d" % survived]


def hooks_block(w, chron, rows, params, meta, ntemplates=None):
    if ntemplates is None:
        ntemplates = len(CATALOGUE)
    ps = pointed_sites(w, chron, rows, params)
    pd = set(prize_dungeons(w))
    F = findables(w, chron)
    cls = lambda r: TPL[r[1]][2]   # noqa: E731
    return ["[quest_hooks]", "templates = %d" % ntemplates, "hooks = %d" % len(rows),
            "templates_present = %d" % len({r[1] for r in rows}),
            "by_template = %s" % "/".join(str(sum(1 for r in rows if r[1] == n)) for n in range(1, ntemplates + 1)),
            "by_class = %d/%d/%d" % tuple(sum(1 for r in rows if cls(r) == x) for x in (1, 2, 3)),
            "givers = %d/%d/%d/%d" % tuple(sum(1 for r in rows if r[2] == x) for x in (3, 4, 7, 6)),
            "fallback = %s" % meta["hooks.fallback"], "capped = %s" % meta["hooks.capped"],
            "floor_added = %s" % meta["hooks.floor_added"], "floor_short = %s" % meta["hooks.floor_short"],
            "variety_short = %s" % meta["hooks.variety_short"],
            "dungeons_hooked = %d" % len(ps & set(w.dungeons)), "prize_dungeons = %d" % len(pd),
            "prize_dungeons_unhooked = %d" % len(pd - ps), "findables = %d" % len(F),
            "findables_hooked = %d" % sum(1 for s in F if s in ps)] + \
        (["findable_prizes_hooked = %d/%d" % (sum(1 for p in w.prizes if p["kind"] in (1, 3) and p["site"] in ps),
                                              sum(1 for p in w.prizes if p["kind"] in (1, 3)))] if V052 else [])


def report_block(text, name):
    lines = text.splitlines()
    if "[%s]" % name not in lines:
        return None
    i = lines.index("[%s]" % name)
    out = [lines[i]]
    for ln in lines[i + 1:]:
        if not ln or ln.startswith("["):
            break
        out.append(ln)
    return out


# ---------------------------------------------------------------------------
# Reader checks (12): the first error, or "" (H-T8: check by check over all rows, rows in id order)
# ---------------------------------------------------------------------------

def canonical(v):
    return isinstance(v, str) and v.isdigit() and (v == "0" or not v.startswith("0")) and int(v) <= INT64_MAX


def resolves(w, ty, v, chron_ids, extra):
    if ty == 1:
        return v in w.races
    if ty == 2:
        return v in extra["gods"]
    if ty == 3:
        return v in w.civs
    if ty == 4:
        return v in w.settlements
    if ty == 5:
        return v in w.regions
    if ty == 6:
        return v in w.figures
    if ty == 7:
        return v in w.factions
    if ty == 8:
        return v in w.monsters
    if ty == 9:
        return site_row(w, v) is not None
    if ty == 10:
        return v in w.artifacts
    if ty == TYPE_ROAD:
        return v in w.roads
    if ty == TYPE_CHRONICLE:
        return v in chron_ids
    if ty == TYPE_CREATURE_PLACE:   # P6-08a 12a.4 H4
        return v in w.cplaces
    if ty == PTYPE_EVENT:
        return v in w.events
    if ty == PTYPE_PRIZE:
        return any(p["id"] == v for p in w.prizes)
    if ty == PTYPE_BOOK:
        return v in w.books
    if ty == PTYPE_COPY:
        return any(k["id"] == v for k in w.copies)
    return ty == 0


# H-T9: the parameters whose value 0 6.2 allows ("else 0")
ZERO_OK = {(1, 1), (1, 4), (3, 2), (4, 1), (5, 1), (5, 3), (7, 2), (10, 2), (11, 3), (12, 3), (13, 3), (14, 2), (15, 2),
           (16, 3), (17, 1), (17, 2), (20, 3), (24, 1), (24, 2)}
TARGET_TYPES = {11: (3, 4), 18: (5, 4)}


def gods_of(w):
    if w.path is None:
        return set(getattr(w, "gods", set()))
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % w.path, uri=True)
    try:
        return {r[0] for r in conn.execute("SELECT id FROM god")}
    finally:
        conn.close()


def holds_at_e(w, t, chron, row, params, rows, pb):
    """H6: the template's condition at E for a stored row (6.2; T18 all of (a) to (g)); H-T10."""
    tn, gt, gid, tt, tid = row[1], row[2], row[3], row[4], row[5]
    P = params
    if tn == 26:   # P6-08a 12a.4 H6: the target is a place of a friendly kind
        p = w.cplaces.get(tid)
        return p is not None and w.ckinds.get(p["kind"], {}).get("temper") == 3
    if tn in (1, 2, 3, 4):
        a = tid
        h = open_holding(w, a) if a in w.artifacts else None
        if h is None:
            return False
        if tn == 1:
            return h["state"] == HOLD_LOST
        if tn == 2:
            return h["state"] == HOLD_HOARDED and living(w, h["holder"]) and h["holder"] == P[0]
        if tn == 3:
            civ = w.artifacts[a]["civ"]
            return (h["state"] == HOLD_KEPT and art_class(w, a) in (3, 4) and h["holder"] == P[0] != civ and
                    live(w, civ) and live(w, P[0]))
        return (h["state"] == HOLD_KEPT and live(w, h["holder"]) and w.is_kind(P[1], "artifact_corrupted") and
                w.first(P[1], "artifact") == a and w.first(P[1], "civilization") == h["holder"] and
                w.year(P[1]) >= h["from_year"])
    if tn == 5:
        x = w.figures.get(tid)
        return bool(x and x["role"] == ROLE_HERO and x["status"] == 2 and x["died"] is None and
                    naming(w, "bearer_corrupted", "figure", tid))
    if tn == 6:
        h = open_holding(w, P[0]) if P[0] in w.artifacts else None
        return bool(h and h["state"] == HOLD_BURIED and naming(w, "bearer_corrupted", "artifact", P[0]))
    if tn == 7:
        m = tid
        if not living(w, m) or w.monster_kinds.get(w.monsters[m]["kind"], {}).get("wake") != WAKE_DEEP:
            return False
        L = w.monsters[m]["lair_site"]
        return L == P[0] and site_open(w, L) and (w.is_kind(row[12], "deep_sealed") or w.is_kind(row[12], "warren_sealed"))
    if tn == 8:
        return stands(w, tid) and not_ended(w, P[0]) and any(
            r["kind"] == "hidden_in" and r["until"] is None and r["a_id"] == P[0] and r["b_id"] == tid for r in w.relations)
    if tn == 9:
        return not_ended(w, P[0])
    if tn == 10:
        return site_open(w, tid) and not_ended(w, P[0]) and gt == 3 and live(w, gid)
    if tn == 11:
        d = P[0]
        r = w.first(P[1], "civilization")
        if not live(w, r):
            return False
        D = row[12]
        if d == 3:
            return live(w, w.first(D, "betrayed"))
        if d == 4:
            return stands(w, w.first(D, "settlement"))
        if d == 5:
            return not_ended(w, w.first(D, "faction"))
        if d == 6:
            return alive(w, w.first(D, "figure"))
        return False
    if tn in (12, 13, 14):
        o = gid if tn in (12, 13) else P[0]
        f = w.factions.get(o)
        if not f:
            return False
        if tn == 12:
            return f["status"] == 4 and live(w, serves_host(w, o)) and serves_host(w, o) == P[0] and last_seat(w, o) == tid
        if tn == 13:
            return f["status"] == 5 and last_seat(w, o) == tid and site_open(w, tid)
        return f["ending"] == 3 and last_seat(w, o) == tid
    if tn == 15:
        r = tid
        return live(w, r) and not any(w.first(e, "guild") == gid and w.first(e, "civilization") == r and
                                      w.year(e) > w.year(row[12]) for e in events_of(w, "chapter_opened"))
    if tn == 16:
        m = tid
        L = P[0]
        if not living(w, m) or not site_open(w, L) or not stands(w, gid):
            return False
        Ls = site_row(w, L)
        return d2((Ls["x"], Ls["y"]), (w.settlements[gid]["x"], w.settlements[gid]["y"])) <= t["near_cells"] ** 2
    if tn == 17:
        x = w.figures.get(gid)
        return bool(x and x["role"] == ROLE_CLAIMANT_FIG and x["status"] == 2 and x["died"] is None and live(w, tid))
    if tn == 18:
        C = row[12]
        c, h = w.first(C, "claimant"), w.first(C, "holder")
        k = claim_conditions(w, t, C, c, h)
        tg = claim_target(w, C)
        return all(k.values()) and tg is not None and tg[0] == (tt, tid)
    if tn == 19:
        return live(w, gid) and live(w, tid) and any(r["kind"] == "vassal" and r["until"] is None and r["a_id"] == gid
                                                     and r["b_id"] == tid for r in w.relations)
    if tn == 20:
        m = P[1]
        return living(w, m) and w.monsters[m]["lair_site"] == tid and site_open(w, tid)
    if tn == 21:
        r = w.roads.get(tid)
        return bool(r and r["kind"] in (1, 2) and r["ended"] is not None and (stands(w, r["from"]) or stands(w, r["to"])))
    if tn == 22:
        k = next((k for k in chron if k[0] == tid), None)
        return bool(k) and (k[7] == KEPT if row[14] else k[7] in (LEFT, PLUNDERED))
    if tn == 23:
        k = next((k for k in w.copies if k["id"] == P[0]), None)
        return bool(k) and k["state"] in (2, 4) and k["site"] == tid and tid in w.dungeons
    if tn == 24:
        d = w.dungeons.get(tid)
        t6 = {r[5] for r in rows if r[1] == 6}
        return bool(d) and d["itype"] == INH_RESTLESS and tid not in t6
    if tn == 25:
        if tid not in prize_dungeons(w):
            return False
        other = set()
        for r in rows:
            if r[1] <= 24:
                other |= hook_points(w, chron, r, pb.get(r[0], []))
        return tid not in other
    return False


def place_of_row(w, row, params):
    """H4: the cell (region, x, y) the row's place has (H-T11)."""
    if row[6]:
        return site_cell(w, row[6])
    if row[1] == 26:   # P6-08a 12a.4 H4: the creature place's cell
        p = w.cplaces.get(row[5])
        return (p["region"], p["x"], p["y"]) if p else (None, None, None)
    if row[1] == 1:
        h = open_holding(w, row[5]) if row[5] in w.artifacts else None
        if h is not None:
            return (h["region"], h["x"], h["y"])
    if row[7]:
        return settlement_cell(w, row[7])
    return region_cell(w, row[8])


def reader_problem(w, stored, meta, templates_ref=None):
    """12: the first error; stored = dict of the five tables (as load_world reads them)."""
    ran = STAGE in [s for s in meta.get("stages", "").split(",") if s]
    ch = stored.get("chronicle", [])
    if not ran:
        if ch:
            return "chronicle: rows in a world without hooks"
        if any(stored.get(x) for x in ("quest_hook", "quest_hook_param", "quest_template", "quest_template_param")):
            return "quest_hook: rows in a world without hooks"
        return ""
    # C1
    for k in META_KEYS:
        if k.startswith("chronicles.") or k[6:] in FIELD_NAMES:
            v = meta.get(k)
            if v is None and k[6:] in NEW_052:   # P6-07b 9.2 C1: may be absent (reads 0)
                continue
            ok = v is not None and canonical(v)
            if ok and k.startswith("hooks."):
                f = next(f for f in FIELDS if f[0] == k[6:])
                ok = f[1] <= int(v) <= f[2]
            if not ok:
                return "meta: %s is missing or not valid" % k
    t = tuning_from_meta(meta)
    # C2
    prev = None
    seen = set()
    for i, k in enumerate(ch):
        key = (k[1], k[3])
        if k[0] != i + 1 or (prev is not None and key <= prev) or key in seen:
            return "chronicle: k%d is out of place" % k[0]
        prev = key
        seen.add(key)
    # C3
    for k in ch:
        kid, kind, st, subj, _fy, _ty, _n, state, site, sett, frm, ev = k
        for col, ok in (("kind", kind in (1, 2)), ("subject_type", st == {1: 3, 2: 7}.get(kind)),
                        ("subject", subj in w.civs if kind == 1 else (subj in w.factions and
                                                                      w.factions[subj]["kind"] == FACTION_ORDER)),
                        ("state", 1 <= state <= 4), ("site", site == 0 or site_row(w, site) is not None),
                        ("settlement", sett == 0 or sett in w.settlements),
                        ("from_site", frm == 0 or site_row(w, frm) is not None), ("event", ev in w.events)):
            if not ok:
                return "chronicle: k%d names a missing %s" % (kid, col)
    # C4
    for k in ch:
        state, site, frm = k[7], k[8], k[10]
        ok = True
        # 12 C4 as amended by L-H7: exactly the two rules of its parenthesis (state 3 => kind 2 and site 0; state 4 =>
        # kind 2 and site 0); the from_site rule of 9.2 is left to C5 (the engineer's reading 14).
        if state in (PLUNDERED, CARRIED):
            ok = k[1] == ROLL and site == 0
        if not ok:
            return "chronicle: k%d has state %d" % (k[0], state)
    # C5, C6
    chron = derive_chronicles(w, t)
    want = {(r[1], r[3]): r[1:] for r in chron.rows}
    got = {(r[1], r[3]): r[1:] for r in ch}
    for key in sorted(set(want) | set(got)):
        if want.get(key) != got.get(key):
            return "chronicle: rows disagree at %d/%d" % key
    for k, v in (("chronicles.no_place", chron.no_place), ("chronicles.survived", chron.survived)):
        if int(meta[k]) != v:
            return "meta: %s is %s and does not fit the chronicles" % (k, meta[k])
    # H1
    for n in COUNT_KEYS:
        k = "hooks." + n
        v = meta.get(k)
        if v is None or not canonical(v):
            return "meta: %s is missing or not valid" % k
    # H2
    qt = stored.get("quest_template", [])
    qtp = stored.get("quest_template_param", [])
    for i, c in enumerate(CATALOGUE):
        r = qt[i] if i < len(qt) else None
        ok = (r is not None and r[0] == c[0] and r[1] == c[1] and r[4] == c[2] and r[5] == c[4] and r[3] in FORMS and
              isinstance(r[2], str) and 1 <= len(r[2].encode()) <= 48 and all(32 <= ord(x) < 127 for x in r[2]) and
              0 <= r[6] <= 1000)
        want_p = [(c[0], j + 1, k, ty) for j, (k, ty) in enumerate(c[5])]
        if ok:
            ok = [p for p in qtp if p[0] == c[0]] == want_p
        if not ok:
            return "quest_template: t%d does not match the catalogue" % c[0]
    if len(qt) != len(CATALOGUE) or any(p[0] not in TPL for p in qtp):
        return "quest_template: t%d does not match the catalogue" % (qt[len(CATALOGUE)][0] if len(qt) > len(CATALOGUE)
                                                                       else qtp[-1][0])
    caps = {r[0]: r[6] for r in qt}
    # H3
    hk = stored.get("quest_hook", [])
    hp = stored.get("quest_hook_param", [])
    pb = {}
    for h, s, v in hp:
        pb.setdefault(h, []).append((s, v))
    hook_ids = {r[0] for r in hk}
    prev = None
    for i, r in enumerate(hk):
        key = (r[1], r[4], r[5], r[2], r[3])
        seqs = [s for s, _v in pb.get(r[0], [])]
        np_ = len(TPL[r[1]][5]) if r[1] in TPL else -1
        if r[0] != i + 1 or (prev is not None and key <= prev) or seqs != list(range(1, np_ + 1)) or \
                r[13] not in (0, 1) or r[14] not in (0, 1):
            return "quest_hook: h%d is out of place" % r[0]
        prev = key
    for h in sorted(pb):
        if h not in hook_ids:
            return "quest_hook: h%d is out of place" % h
    params = {h: [v for _s, v in pb[h]] for h in pb}
    # H4
    gods = gods_of(w)
    chron_ids = {k[0] for k in ch}
    extra = dict(gods=gods)
    for r in hk:
        hid, tn, gt, gid, tt, tid, site, sett, reg, x, y, year, ev = r[:13]
        P = params.get(hid, [])
        tgt_ok = (tt == TPL[tn][4] if TPL[tn][4] else tt in TARGET_TYPES[tn]) and resolves(w, tt, tid, chron_ids, extra)
        checks = [("template", tn in TPL), ("giver_type", gt in GIVER_TYPES),
                  ("giver_id", resolves(w, gt, gid, chron_ids, extra)), ("target_id", tgt_ok),
                  ("site", site == 0 or site_row(w, site) is not None), ("settlement", sett == 0 or sett in w.settlements),
                  ("region", reg in w.regions), ("event", ev in w.events)]
        for j, (k, ty) in enumerate(TPL[tn][5]):
            v = P[j]
            checks.append((k, (v == 0 and ((tn, j + 1) in ZERO_OK or ty == 0)) or (v != 0 and resolves(w, ty, v, chron_ids,
                                                                                                        extra))))
        for col, ok in checks:
            if not ok:
                return "quest_hook: h%d names a missing %s" % (hid, col)
        cell = place_of_row(w, r, P)
        for col, a, b in (("region", reg, cell[0]), ("x", x, cell[1]), ("y", y, cell[2]), ("year", year, w.year(ev))):
            if a != b:
                return "quest_hook: h%d names a missing %s" % (hid, col)
    # H5
    for r in hk:
        if not giver_ok(w, r[2], r[3]):
            return "quest_hook: h%d has a giver gone at E" % r[0]
    # H6
    for r in hk:
        if not holds_at_e(w, t, ch, r, params.get(r[0], []), hk, params):
            return "quest_hook: h%d does not hold at E" % r[0]
    # H7
    reg_rows = [r for r in hk if r[14] == 0]
    n, K = len(reg_rows), len({r[1] for r in reg_rows})
    for r in hk:
        if r[14] == 1 and not (t["floor"] == 1 and (n < t["floor_hooks"] or K < t["floor_templates"])):
            return "quest_hook: h%d is a floor row it should not be" % r[0]
    # H8, H9
    res, _ctx = derive_hooks(w, chron, t, caps)
    want = {}
    rp = params_by_hook(res.params)
    for r in res.rows:
        want.setdefault(r[1], []).append(r[1:] + tuple(rp.get(r[0], [])))
    got = {}
    for r in hk:
        got.setdefault(r[1], []).append(r[1:] + tuple(params.get(r[0], [])))
    for tn in sorted(set(want) | set(got)):
        if want.get(tn) != got.get(tn):
            return "quest_hook: rows disagree at t%d" % tn
    for n_ in COUNT_KEYS:
        k = "hooks." + n_
        if int(meta[k]) != getattr(res, n_):
            return "meta: %s is %s and does not fit the hooks" % (k, meta[k])
    return ""


# ---------------------------------------------------------------------------
# Invariants (15: 2 to 7 on one world)
# ---------------------------------------------------------------------------

def invariants(w, t, chron, res, caps):
    bad = []
    ch = chron.rows
    E = w.E
    # 4 chronicles
    for c in sorted(w.civs):
        cv = w.civs[c]
        meets = t["annals"] == 1 and cv["capital"] != 0 and \
            (cv["ended"] if cv["ended"] is not None else E) - cv["founded_year"] >= t["annals_min_years"]
        n = sum(1 for k in ch if k[1] == ANNALS and k[3] == c)
        if n != (1 if meets else 0):
            bad.append("4: civilization c%d has %d annals" % (c, n))
    for k in ch:
        if k[1] == ANNALS and k[7] not in (KEPT, LEFT):   # L-H7: never plundered, never lost
            bad.append("4: annals k%d lost" % k[0])
    for o in orders(w):
        meets = t["rolls"] == 1 and len(order_battles(w, o)) >= t["roll_min_battles"] and last_seat(w, o) != 0
        n = sum(1 for k in ch if k[1] == ROLL and k[3] == o)
        if n != (1 if meets else 0):
            bad.append("4: order o%d has %d rolls" % (o, n))
    # 3 floor
    rows = res.rows
    if t["floor"] == 1:
        if len(rows) < t["floor_hooks"] and res.floor_short == 0:
            bad.append("3: %d hooks and floor_short 0" % len(rows))
        if len({r[1] for r in rows}) < t["floor_templates"] and res.variety_short == 0:
            bad.append("3: %d templates and variety_short 0" % len({r[1] for r in rows}))
    # 5 caps
    for n in range(1, 26):
        reg = sum(1 for r in rows if r[1] == n and r[14] == 0)
        if reg > caps.get(n, 0):
            bad.append("5: t%d has %d regular rows over cap %d" % (n, reg, caps.get(n, 0)))
    # 6, 7 prize dungeons
    pb = params_by_hook(res.params)
    pd = set(prize_dungeons(w))
    ps = set()
    for r in rows:
        ps |= hook_points(w, ch, r, pb.get(r[0], []))
    k25 = caps.get(25, 0)
    if len(pd & ps) < min(len(pd), k25) and not res.t25_dropped:
        bad.append("6: %d of %d prize dungeons hooked (cap %d)" % (len(pd & ps), len(pd), k25))
    others = set()
    for r in rows:
        if r[1] <= 24:
            others |= hook_points(w, ch, r, pb.get(r[0], []))
    t25 = [r[5] for r in rows if r[1] == 25]
    if set(t25) & others:
        bad.append("7: T25 rows at dungeons other rows point at: %s" % sorted(set(t25) & others)[:5])
    if len(t25) != len(set(t25)):
        bad.append("7: two T25 rows share a target")
    return bad


# ---------------------------------------------------------------------------
# Hand-made grids (worldgen/tests/data/hooks/grids.txt)
# ---------------------------------------------------------------------------

GRID_KINDS = {
    "claim": 20, "war_declared": 21, "sacked": 25, "claim_settlements": 39, "claim_dropped": 41, "monster_raid": 48,
    "people_expelled": 62, "alliance_formed": 63, "alliance_betrayed": 67, "exiled": 82, "hero_slain": 89,
    "deep_woken": 94, "deep_sealed": 95, "hold_lost": 96, "warren_sealed": 99, "cult_suppressed": 108,
    "artifact_made": 111, "artifact_taken": 112, "artifact_lost": 113, "artifact_hoarded": 114, "artifact_buried": 116,
    "artifact_corrupted": 117, "bearer_corrupted": 118, "artifact_cast_out": 119, "vassal_submitted": 121,
    "vassal_tribute": 122, "vassal_refused": 124, "vassal_rebelled": 125, "cult_hidden": 129, "cult_uncovered": 131,
    "guild_founded": 132, "chapter_opened": 133, "guild_driven_out": 134, "guild_house_moved": 135,
    "order_founded": 136, "order_fought": 137, "order_seat_lost": 138, "order_bereft": 139, "road_built": 142,
    "civ_founded": 2, "settlement_founded": 3, "figure_died": 80, "came_to_rule": 79, "tower_founded": 90,
    "settlement_overrun": 49, "monster_slain": 50, "order_master": 140, "monster_appeared": 44, "ally_joined_war": 68,
    "road_abandoned": 148, "settlement_abandoned": 16, "battle": 22, "book_written": 91, "civ_ended": 18,
    "civ_conquered": 30, "succession_disputed": 81,
}
ROLE_TYPES = {"claimant": 3, "holder": 3, "settlement": 4, "attacker": 3, "defender": 3, "monster": 8, "civilization": 3,
              "race": 1, "betrayer": 3, "betrayed": 3, "figure": 6, "host": 3, "site": 9, "lair": 9, "faction": 7,
              "god": 2, "sanctum": 9, "artifact": 10, "taker": 3, "from": 3, "vassal": 3, "overlord": 3, "payer": 3,
              "payee": 3, "enemy": 3, "rebel": 3, "guild": 7, "order": 7, "founder": 6, "former": 9, "builder": 3,
              "partner": 3, "to": 4, "region": 5, "master": 6, "ally": 3, "winner": 3, "loser": 3}


def _kv(tokens):
    out = {}
    for t in tokens:
        k, v = t.split("=", 1)
        out[k] = v
    return out


def _opt(v):
    return None if v in (None, "-") else int(v)


def parse_grids(path=GRIDS):
    grids = []
    cur = None
    with open(path, encoding="ascii") as f:
        for raw in f:
            ln = raw.split("#", 1)[0].strip()
            if not ln:
                continue
            tk = ln.split()
            h = tk[0]
            if h == "grid":
                base = None
                if len(tk) > 2 and tk[2].startswith("from="):
                    base = next(g for g in grids if g["name"] == tk[2][5:])
                cur = dict(name=tk[1], lines=list(base["lines"]) if base else [],
                           tuning=dict(base["tuning"]) if base else dict(shipped_tuning(), floor=0, **{n: 0 for n in NEW_052}),
                           caps=dict(base["caps"]) if base else shipped_caps(),
                           end=base["end"] if base else 1000, expects=[])
                grids.append(cur)
            elif h == "expect":
                cur["expects"].append(" ".join(tk[1:]))
            elif h == "expectfate":
                cur.setdefault("fates", []).append(" ".join(tk[1:]))
            elif h == "end":
                cur["end"] = int(tk[1])
            elif h == "tuning":
                for k, v in _kv(tk[1:]).items():
                    if k not in FIELD_NAMES:
                        fatal("grid %s: unknown field %s" % (cur["name"], k))
                    cur["tuning"][k] = int(v)
            elif h == "cap":
                for k, v in _kv(tk[1:]).items():
                    cur["caps"][int(k)] = int(v)
            elif h == "drop":
                kv = _kv(tk[1:])
                cur["lines"] = [x for x in cur["lines"] if not (x[0] == kv["head"] and x[1].get("id", x[1].get("site")) == kv["id"])]
            elif h == "set":
                kv = _kv(tk[1:])
                hit = False
                for i, (hh, kk) in enumerate(cur["lines"]):
                    if hh == kv["head"] and kk.get("id", kk.get("site")) == kv["id"]:
                        cur["lines"][i] = (hh, dict(kk, **{k: v for k, v in kv.items() if k not in ("head", "id")}))
                        hit = True
                if not hit:
                    fatal("grid %s: set on a missing record %s" % (cur["name"], kv))
            else:
                cur["lines"].append((h, _kv(tk[1:])))
    return grids


def grid_world(g):
    """A World from a grid's records. Heads: region race civ town figure book faction guildkind monster mkind artifact
    akind hold site dsite event rel control road dungeon prize copy rest god."""
    w = World()
    w.E = g["end"]
    w.stages = [STAGE]
    w.kind_id = dict(GRID_KINDS)
    w.kind_key = {v: k for k, v in GRID_KINDS.items()}
    w.gods = set()
    w.rest = {}
    for h, kv in g["lines"]:
        i = lambda k, d=0: int(kv.get(k, d))   # noqa: E731
        if h == "region":
            w.regions[i("id")] = (i("x"), i("y"))
        elif h == "race":
            w.races[i("id")] = i("camp")
        elif h == "god":
            w.gods.add(i("id"))
        elif h == "civ":
            w.civs[i("id")] = dict(race=i("race", 1), home_region=i("home", 1), capital=i("capital"),
                                   founded_year=i("founded"), founding_event=i("founding_event"),
                                   ended=_opt(kv.get("ended")), ending_event=i("ending_event"))
        elif h == "town":
            w.settlements[i("id")] = dict(x=i("x"), y=i("y"), region=i("region", 1), owner_civ=i("owner"),
                                          ruined=_opt(kv.get("ruined")), ruin_event=i("ruin_event"))
        elif h == "figure":
            w.figures[i("id")] = dict(role=i("role"), race=i("race", 1), civ=i("civ"), start_event=i("start_event"),
                                      died=_opt(kv.get("died")), death_event=i("death_event"), status=i("status", 1))
        elif h == "book":
            w.books[i("id")] = dict(author=i("author"), site=i("site"), year=i("year"), event=i("event"))
        elif h == "faction":
            w.factions[i("id")] = dict(kind=i("kind"), civ=i("civ"), god=i("god"), founder=i("founder"), seat=i("seat"),
                                       founded_year=i("founded"), founding_event=i("founding_event"),
                                       ended=_opt(kv.get("ended")), ending_event=i("ending_event"), ending=i("ending"),
                                       status=i("status", 1), subkind=i("subkind"))
        elif h == "guildkind":
            w.guild_kinds[i("id")] = dict(key=kv["key"], side=i("side"))
        elif h == "monster":
            w.monsters[i("id")] = dict(kind=i("kind", 1), lair_site=i("lair"), died=_opt(kv.get("died")))
        elif h == "mkind":
            w.monster_kinds[i("id")] = dict(key=kv.get("key", "m%s" % kv["id"]), wake=i("wake"))
        elif h == "artifact":
            w.artifacts[i("id")] = dict(kind=i("kind", 1), civ=i("civ"), god=i("god"))
        elif h == "akind":
            w.artifact_kinds[i("id")] = i("class")
        elif h == "hold":
            w.holdings.setdefault(i("artifact"), []).append(dict(
                seq=i("seq"), from_year=i("from"), to_year=_opt(kv.get("to")), state=i("state"),
                holder_type=i("htype"), holder=i("holder"), region=i("region"), settlement=i("settlement"),
                site=i("site"), x=i("x"), y=i("y"), event=i("event")))
        elif h == "site":
            w.sites[i("id")] = dict(kind=i("kind"), region=i("region", 1), x=i("x"), y=i("y"), settlement=i("settlement"),
                                    founder_civ=i("founder"), monster=i("monster"), origin_event=i("origin_event"),
                                    ended=_opt(kv.get("ended")), ending_event=i("ending_event"), ending=i("ending"))
        elif h == "dsite":
            w.dsites[i("id")] = dict(kind=i("kind"), region=i("region", 1), x=i("x"), y=i("y"),
                                     settlement=i("settlement"), founder_civ=i("founder"),
                                     origin_event=i("origin_event"))
        elif h == "event":
            eid = i("id")
            w.events[eid] = (i("year"), GRID_KINDS[kv["kind"]], i("region"), i("settlement"))
            seq = 0
            for k, v in kv.items():
                if k.startswith("r."):
                    role = k[2:]
                    for x in v.split(","):
                        seq += 1
                        ty = int(x.split(":")[0]) if ":" in x else ROLE_TYPES[role]
                        w.parts.setdefault(eid, []).append((seq, role, ty, int(x.split(":")[-1])))
                elif k.startswith("v."):
                    w.values.setdefault(eid, {})[k[2:]] = int(v)
                elif k == "c":
                    for x in v.split(","):
                        w.causes.setdefault(eid, []).append(int(x))
                        w.kids.setdefault(int(x), []).append(eid)
        elif h == "rel":
            w.relations.append(dict(a_type=i("at", 3), a_id=i("a"), b_type=i("bt", 3), b_id=i("b"), kind=kv["kind"],
                                    since=i("since"), until=_opt(kv.get("until")), since_event=i("se"),
                                    until_event=i("ue")))
        elif h == "control":
            w.control.append((i("region"), i("from"), _opt(kv.get("to")), i("civ"), i("event")))
        elif h == "road":
            w.roads[i("id")] = dict(kind=i("kind", 1), **{"from": i("from")}, to=i("to"), built_event=i("built"),
                                    ended=_opt(kv.get("ended")), ending_event=i("ending_event"))
        elif h == "dungeon":
            w.dungeons[i("site")] = dict(origin=i("origin"), itype=i("itype"), inh=i("inh"), gtype=i("gtype"),
                                         goal=i("goal"))
        elif h == "prize":
            w.prizes.append(dict(id=i("id"), site=i("site"), kind=i("kind"), subkind=0, ref=i("ref"), quality=0,
                                 worth=i("worth"), civ=0, figure=0, source_event=i("event")))
        elif h == "copy":
            w.copies.append(dict(id=i("id"), book=i("book"), place=i("place", 1), state=i("state"), site=i("site"),
                                 settlement=i("settlement"), from_site=0, event=i("event")))
        elif h == "rest":
            w.rest[i("figure")] = i("site")
        else:
            fatal("grid %s: unknown head %s" % (g["name"], h))
    for k in w.kids:
        w.kids[k].sort()
    for k in w.causes:
        w.causes[k].sort()
    for a in w.holdings:
        w.holdings[a].sort(key=lambda h: h["seq"])
    w.prizes.sort(key=lambda p: p["id"])
    w.copies.sort(key=lambda k: k["id"])
    w.relations.sort(key=lambda r: (r["a_type"], r["a_id"], r["b_type"], r["b_id"], r["kind"], r["since"]))
    w.control.sort()
    return w


def row_text(r, params):
    return "hook t%d g%d:%d t%d:%d site %d town %d cell %d,%d,%d y%d e%d fb%d fl%d p %s" % (
        r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9], r[10], r[11], r[12], r[13], r[14],
        ",".join(str(v) for v in params) or "-")


def chron_text(k, rule):
    return "chronicle k%d kind %d subject %d years %d-%d events %d state %d site %d town %d from %d e%d rule %s" % (
        k[0], k[1], k[3], k[4], k[5], k[6], k[7], k[8], k[9], k[10], k[11], rule)


def grid_result_lines(g):
    w = grid_world(g)
    chron, res, _ctx = run(w, g["tuning"], g["caps"])
    out = [chron_text(k, chron.rules[(k[1], k[3])]) for k in chron.rows]
    pb = params_by_hook(res.params)
    out += [row_text(r, pb.get(r[0], [])) for r in res.rows]
    out.append("counts capped %d fallback %d floor_added %d floor_short %d skipped %d variety_short %d no_place %d "
               "survived %d" % (res.capped, res.fallback, res.floor_added, res.floor_short, res.skipped,
                                res.variety_short, chron.no_place, chron.survived))
    bad = invariants(w, g["tuning"], chron, res, g["caps"])
    if bad:
        fatal("grid %s: invariants: %s" % (g["name"], bad))
    stored = stored_tables(chron, res, {n: ("Title %d" % n, TPL[n][3], g["caps"][n]) for n in TPL})
    p = reader_problem(w, stored, dict(meta_of(g["tuning"], chron, res), stages=STAGE))
    if p:
        fatal("grid %s: own reader: %s" % (g["name"], p))
    return out


def check_expects(grids=None):
    grids = grids if grids is not None else parse_grids()
    bad = []
    fates = [x for g in grids for x in g.get("fates", [])]
    if fates != fate_lines(grids):
        bad.append("fate:\n  expect %s\n  got    %s" % ("\n         ".join(fates), "\n         ".join(fate_lines(grids))))
    for g in grids:
        got = grid_result_lines(g)
        if got != g["expects"]:
            bad.append("grid %s:\n  expect %s\n  got    %s" % (g["name"], "\n         ".join(g["expects"]),
                                                               "\n         ".join(got)))
    return bad


def grid_lines(grids=None):
    grids = grids if grids is not None else parse_grids()
    out = []
    for g in grids:
        out += ["grid %s %s" % (g["name"], ln) for ln in grid_result_lines(g)]
    return out


# 10.1, 10.2 vectors: settlement_fate, ruin_site_of and check_place_world on the grid `fate` (in grids.txt)
def fate_lines(grids=None):
    grids = grids if grids is not None else parse_grids()
    g = next((g for g in grids if g["name"] == "fate"), None)
    if g is None:
        return []
    w = grid_world(g)
    out = []
    for u in sorted(w.settlements):
        for plunder in (1, 0):
            r = settlement_fate(w, u, 1, plunder == 1)
            out.append("fate u%d plunder %d rule %s state %d site %d town %d from %d e%d lost %d" % (
                (u, plunder) + r[:6] + (1 if r[6] else 0,)))
        out.append("ruin_site_of u%d %d" % (u, ruin_site_of(w, u)))
    return out


PLACE_TABLES = ("settlement", "civilization", "event", "event_participant", "site", "derived_site")


def check_place_world_message(table):
    """10.1: the message of check_place_world for a table out of key order."""
    return "places: %s rows are not in key order" % table


# ---------------------------------------------------------------------------
# Golden file, identity golden, inputs
# ---------------------------------------------------------------------------

def table_hash(ncols, rows):
    """The integer-table hash of the earlier goldens: sha256 of <Q ncols, then 0x01 + <q value per cell."""
    h = hashlib.sha256(struct.pack("<Q", ncols))
    for r in rows:
        assert len(r) == ncols
        for v in r:
            h.update(b"\x01" + struct.pack("<q", v))
    return h.hexdigest()


def stored_tables(chron, res, tfc):
    tr, tp = template_rows(tfc)
    return {"quest_template": tr, "quest_template_param": tp, "chronicle": list(chron.rows), "quest_hook": list(res.rows),
            "quest_hook_param": list(res.params)}


def world_lines(name, path, t, caps, tfc, titles):
    w = load_world(path)
    chron, res, _ctx = run(w, t, caps)
    bad = invariants(w, t, chron, res, caps)
    if bad:
        fatal("%s: invariants: %s" % (name, bad[:5]))
    m = meta_of(t, chron, res)
    stored = stored_tables(chron, res, tfc)
    prob = reader_problem(w, stored, dict(m, stages=",".join(w.stages + [STAGE])))
    if prob:
        fatal("%s: own reader: %s" % (name, prob))
    tr, tp = template_rows(tfc)
    out = ["case %s rows chronicle %d quest_hook %d quest_hook_param %d" % (name, len(chron.rows), len(res.rows),
                                                                         len(res.params))]
    out.append("case %s table quest_template_ints %s" % (name, table_hash(4, [(r[0], r[4], r[5], r[6]) for r in tr])))
    out.append("case %s table quest_template_param_ints %s" % (name, table_hash(3, [(r[0], r[1], r[3]) for r in tp])))
    if titles:
        out += ["case %s template %d %s %s %s" % (name, r[0], r[1], r[3], r[2].replace(" ", "_")) for r in tr]
    out.append("case %s table chronicle %s" % (name, table_hash(12, chron.rows)))
    out.append("case %s table quest_hook %s" % (name, table_hash(15, res.rows)))
    out.append("case %s table quest_hook_param %s" % (name, table_hash(3, res.params)))
    out += ["case %s %s" % (name, ln) for ln in chronicle_block(w, chron.rows, chron.survived)]
    out += ["case %s %s" % (name, ln) for ln in hooks_block(w, chron.rows, res.rows, res.params, m)]
    out += ["case %s meta %s %s" % (name, k, v) for k, v in m.items()]
    return out


DDL = (
    "CREATE TABLE quest_template (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, form TEXT NOT "
    "NULL, class INTEGER NOT NULL, target_type INTEGER NOT NULL, cap INTEGER NOT NULL) STRICT",
    "CREATE TABLE quest_template_param (template INTEGER NOT NULL, seq INTEGER NOT NULL, key TEXT NOT NULL, type INTEGER "
    "NOT NULL, PRIMARY KEY (template, seq)) STRICT, WITHOUT ROWID",
    "CREATE TABLE chronicle (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject "
    "INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER NOT NULL, events INTEGER NOT NULL, state INTEGER NOT "
    "NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT NULL) STRICT",
    "CREATE TABLE quest_hook (id INTEGER PRIMARY KEY, template INTEGER NOT NULL, giver_type INTEGER NOT NULL, giver_id "
    "INTEGER NOT NULL, target_type INTEGER NOT NULL, target_id INTEGER NOT NULL, site INTEGER NOT NULL, settlement "
    "INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, year INTEGER NOT NULL, event "
    "INTEGER NOT NULL, fallback INTEGER NOT NULL, floor INTEGER NOT NULL) STRICT",
    "CREATE TABLE quest_hook_param (hook INTEGER NOT NULL, seq INTEGER NOT NULL, value INTEGER NOT NULL, PRIMARY KEY "
    "(hook, seq)) STRICT, WITHOUT ROWID",
)


def stamped_copy(src, dst, t, caps, tfc):
    """A 0.50.0 world with this stage's rows, meta keys and stage name added (the reference's 0.51.0 stand-in)."""
    shutil.copyfile(src, dst)
    w = load_world(src)
    chron, res, _ctx = run(w, t, caps)
    tr, tp = template_rows(tfc)
    conn = sqlite3.connect(dst)
    try:
        # P6-08a integration r2: an input world that already ran `hooks` (0.57.0 r2 inputs, needed for T26's creature
        # rows) has the tables and keys; they are emptied and rewritten
        have = {r[0] for r in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table'")}
        for s in DDL:
            name = s.split()[2]
            if name in have:
                conn.execute("DELETE FROM %s" % name)
            else:
                conn.execute(s)
        ran = "hooks" in conn.execute("SELECT value FROM meta WHERE key = 'stages'").fetchone()[0].split(",")
        conn.execute("DELETE FROM meta WHERE key LIKE 'hooks.%' OR key LIKE 'chronicles.%'")
        conn.executemany("INSERT INTO quest_template VALUES (?, ?, ?, ?, ?, ?, ?)", tr)
        conn.executemany("INSERT INTO quest_template_param VALUES (?, ?, ?, ?)", tp)
        conn.executemany("INSERT INTO chronicle VALUES (%s)" % ",".join("?" * 12), chron.rows)
        conn.executemany("INSERT INTO quest_hook VALUES (%s)" % ",".join("?" * 15), res.rows)
        conn.executemany("INSERT INTO quest_hook_param VALUES (?, ?, ?)", res.params)
        conn.executemany("INSERT INTO meta (key, value) VALUES (?, ?)", list(meta_of(t, chron, res).items()))
        if not ran:
            conn.execute("UPDATE meta SET value = value || ',hooks' WHERE key = 'stages'")
        conn.commit()
    finally:
        conn.close()
    return chron, res


# 18.1 item 3: one failing copy per reader check on the base world (the C++ test applies the same SQL to its 0.51.0
# world). The names give the check; the messages are the golden's.
CORRUPTIONS = (
    ("C0", "UPDATE meta SET value = replace(value, ',hooks', '') WHERE key = 'stages'; DELETE FROM quest_hook_param; "
           "DELETE FROM quest_hook; DELETE FROM quest_template_param; DELETE FROM quest_template"),
    ("H0", "UPDATE meta SET value = replace(value, ',hooks', '') WHERE key = 'stages'; DELETE FROM chronicle"),
    ("C1-missing", "DELETE FROM meta WHERE key = 'chronicles.survived'"),
    ("C1-range", "UPDATE meta SET value = '2' WHERE key = 'hooks.annals'"),
    ("C1-noncanonical", "UPDATE meta SET value = '0128' WHERE key = 'hooks.near_cells'"),
    ("C2", "UPDATE chronicle SET id = 1000 WHERE id = 2"),
    ("C3-subject", "UPDATE chronicle SET subject = 99999 WHERE id = (SELECT max(id) FROM chronicle)"),
    ("C3-event", "UPDATE chronicle SET event = 99999999 WHERE id = 1"),
    ("C4", "UPDATE chronicle SET state = 4 WHERE id = 1"),
    ("C5", "UPDATE chronicle SET events = events + 1 WHERE id = 1"),
    ("C6", "UPDATE meta SET value = '7' WHERE key = 'chronicles.no_place'"),
    ("H1", "DELETE FROM meta WHERE key = 'hooks.skipped'"),
    ("H2-key", "UPDATE quest_template SET key = 'relic_found' WHERE id = 1"),
    ("H2-param", "UPDATE quest_template_param SET type = 0 WHERE template = 2 AND seq = 1"),
    ("H2-form", "UPDATE quest_template SET form = 'slay' WHERE id = 7"),
    ("H3", "UPDATE quest_hook SET id = 9999 WHERE id = 3"),
    ("H4-giver", "UPDATE quest_hook SET giver_id = 999999 WHERE id = 1"),
    ("H4-cell", "UPDATE quest_hook SET x = x + 1 WHERE id = 1"),
    ("H4-year", "UPDATE quest_hook SET year = year + 1 WHERE id = 1"),
    ("H5", "UPDATE quest_hook SET giver_type = 4, giver_id = (SELECT id FROM settlement WHERE ruined_year IS NOT NULL "
           "ORDER BY id LIMIT 1) WHERE id = (SELECT id FROM quest_hook WHERE giver_type = 4 ORDER BY id LIMIT 1)"),
    # H6: the first T4 row takes the last T4 row's corruption (event, year and parameter), a 117 of another artifact, so
    # the condition of 6.2 fails whether H6 reads the row's event (the engineer's reading 13) or its parameter (H-T10).
    ("H6", "UPDATE quest_hook SET event = (SELECT event FROM quest_hook WHERE template = 4 ORDER BY id DESC LIMIT 1), "
           "year = (SELECT year FROM quest_hook WHERE template = 4 ORDER BY id DESC LIMIT 1) "
           "WHERE id = (SELECT id FROM quest_hook WHERE template = 4 ORDER BY id LIMIT 1); "
           "UPDATE quest_hook_param SET value = (SELECT event FROM quest_hook WHERE template = 4 ORDER BY id DESC LIMIT 1) "
           "WHERE seq = 2 AND hook = (SELECT id FROM quest_hook WHERE template = 4 ORDER BY id LIMIT 1)"),
    ("H7", "UPDATE meta SET value = '0' WHERE key = 'hooks.floor'"),
    ("H8", "UPDATE quest_hook SET fallback = 1 - fallback WHERE id = (SELECT max(id) FROM quest_hook)"),
    ("H9", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'hooks.capped'"),
)


def corrupt(base, d, name, sql):
    path = os.path.join(d, name + ".db")
    shutil.copyfile(base, path)
    conn = sqlite3.connect(path)
    try:
        conn.executescript(sql)
        conn.commit()
    finally:
        conn.close()
    return path


def reader_lines(inputs=INPUTS):
    src = os.path.join(inputs, READER_BASE + ".db")
    t, caps = tuning_for(DATA_DIR)
    tfc = read_templates(DATA_DIR)
    out = []
    with tempfile.TemporaryDirectory() as d:
        base = os.path.join(d, "base.db")
        stamped_copy(src, base, t, caps, tfc)
        w = load_world(base)
        p = reader_problem(w, w.stored, w.meta)
        if p:
            fatal("reader base: %s" % p)
        for name, sql in CORRUPTIONS:
            w = load_world(corrupt(base, d, name, sql))
            msg = reader_problem(w, w.stored or {}, w.meta)
            if not msg:
                fatal("corruption %s is not refused" % name)
            want = name.split("-")[0]
            pre = {"C0": "chronicle: rows in a world", "H0": "quest_hook: rows in a world", "C1": "meta: ",
                   "C2": "chronicle: k", "C3": "chronicle: k", "C4": "chronicle: k", "C5": "chronicle: rows disagree",
                   "C6": "meta: chronicles.", "H1": "meta: hooks.", "H2": "quest_template: ", "H3": "quest_hook: h",
                   "H4": "quest_hook: h", "H5": "quest_hook: h", "H6": "quest_hook: h", "H7": "quest_hook: h",
                   "H8": "quest_hook: rows disagree", "H9": "meta: hooks."}[want]
            tail = {"C2": "out of place", "C3": "names a missing", "C4": "has state", "H3": "out of place",
                    "H4": "names a missing", "H5": "giver gone", "H6": "does not hold", "H7": "floor row",
                    "C6": "does not fit", "H9": "does not fit", "C1": "missing or not valid", "H1": "missing or not valid"}
            if not msg.startswith(pre) or (want in tail and tail[want] not in msg):
                fatal("corruption %s fires %s" % (name, msg))
            out.append("reader %s | %s | %s" % (name, sql, msg))
    return out


def golden_text(inputs=INPUTS):
    t, caps = tuning_for(DATA_DIR)
    tfc = read_templates(DATA_DIR)
    want = dict(shipped_tuning(), floor_hooks=200, floor_templates=25, **{n: 0 for n in NEW_052})
    if t != want or {n: c for n, c in caps.items() if c != TPL[n][6]} != {16: 2, 18: 2, 25: 2}:
        fatal("worldgen/tests/data/hooks is not the fixture of 18.3")
    L = ["# P6-07 quest hooks and placed chronicles: golden vectors (docs/specs/p6-07-quest-hooks.md r2, 18.4).",
         "# Written by worldgen/tests/reference/p6_07_hooks_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.50.0 input worlds (the stage changes no earlier byte, so a 0.50.0 world is its exact",
         "# input), generated by `p6_07_hooks_reference.py inputs`; hooks-small is the spellbooks-small world (P6-06 16.3)",
         "# with worldgen/tests/data/hooks (18.3). Table hashes as the earlier goldens (sha256 of <Q columns, then 0x01 and",
         "# <q per cell); quest_template's text columns are left out of its hash (titles are data: the shipped titles are",
         "# the engineer's, so shipped cases print no `template` lines).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant empty_world_pages %d" % EMPTY_WORLD_PAGES,
         "constant ddl_statements %d" % DDL_COUNT, "constant stage %s" % STAGE, "constant stage_index %d" % STAGE_INDEX,
         "constant template_count %d" % len(CATALOGUE), "constant schema_refusal %s" % SCHEMA_REFUSAL]
    for c in CATALOGUE:
        L.append("template %d %s class %d form %s target %d cap %d params %s" % (
            c[0], c[1], c[2], c[3], c[4], c[6], ",".join("%s:%d" % p for p in c[5])))
    L += ["code class %d %s" % (k, v.replace(" ", "_")) for k, v in sorted(CLASS_WORDS.items()) if k]
    L += ["code chronicle_kind %d %s" % (k, v.replace(" ", "_")) for k, v in sorted(CHRONICLE_KIND_WORDS.items()) if k]
    L += ["code chronicle_state %d %s" % (k, v) for k, v in sorted(CHRONICLE_STATE_WORDS.items()) if k]
    L += ["code type %d %s" % x for x in ((11, "road"), (12, "chronicle"), (20, "event"), (21, "prize"), (22, "book"),
                                          (23, "copy"))]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    L += ["meta_key %s" % k for k in META_KEYS]
    L += ["place_message %s %s" % (tb, check_place_world_message(tb)) for tb in PLACE_TABLES]
    L += fate_lines()
    L += grid_lines()
    L.append("reader_base %s" % READER_BASE)
    L += reader_lines(inputs)
    for name, root, _seed, _size in GOLDEN_CASES:
        path = os.path.join(inputs, "%s.db" % name)
        if not os.path.exists(path):
            fatal("missing input world %s (run `inputs`)" % path)
        if root == "hooks-small":
            L += world_lines(name, path, t, caps, tfc, True)
        else:
            L += world_lines(name, path, shipped_tuning(), shipped_caps(),
                             {n: ("-", TPL[n][3], TPL[n][6]) for n in TPL}, False)
    return "\n".join(L) + "\n"


def root_of(name):
    return os.path.join(OUT, "roots", name)


def make_roots():
    """roads-sea (P6-03's), and spellbooks-small = prizes-small (roads-small with the sites and prizes fixtures, P6-04a
    20.4) with the spellbooks fixture, as 0.50.0 data roots under OUT/roots."""
    import p6_03_routes_reference as r3
    r3.OUT = OUT
    for name in ("roads-small", "roads-sea"):
        r3.make_root(name)
    dst = root_of("spellbooks-small")
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(root_of("roads-small"), dst)
    for sub in ("sites", "prizes", "spellbooks"):
        shutil.copyfile(os.path.join(REPO, "worldgen", "tests", "data", sub, "derive", sub + ".toml"),
                        os.path.join(dst, "derive", sub + ".toml"))
    dst = root_of("shipped")
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(os.path.join(REPO, "game", "data"), dst)


ROOT_FOR = {"hooks-small": "spellbooks-small", "shipped": "shipped", "roads-sea": "roads-sea"}


def cmd_inputs(argv):
    cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_050
    out = argv[argv.index("--out") + 1] if "--out" in argv else INPUTS
    jobs = int(argv[argv.index("--jobs") + 1]) if "--jobs" in argv else 4
    os.makedirs(out, exist_ok=True)
    make_roots()
    cases = list(GOLDEN_CASES) + list(EXTRA_INPUTS) + list(IDENTITY_CASES)
    todo, names = [], set()
    for name, root, seed, size in cases:
        p = os.path.join(out, name + ".db")
        if os.path.exists(p) or p in names:
            continue
        names.add(p)
        todo.append((p, [cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data",
                         root_of(ROOT_FOR[root]), "--out", p]))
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


IDENTITY_SKIP = ("file ", "schema ", "table meta ", "table quest_template ", "table quest_template_param ",
                 "table chronicle ", "table quest_hook ", "table quest_hook_param ")
IDENTITY_BLOCKS_FIRST, IDENTITY_BLOCKS_LAST = "routes", "spellbooks"


def detail_lines(path, cli=CLI_050):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    return [ln for ln in r.stdout.splitlines() if not ln.startswith(IDENTITY_SKIP)]


def blocks_routes_to_spellbooks(text):
    """The names of the report blocks from [routes] to [spellbooks] in report order."""
    names = [ln[1:-1] for ln in text.splitlines() if ln.startswith("[") and ln.endswith("]")]
    i, j = names.index(IDENTITY_BLOCKS_FIRST), names.index(IDENTITY_BLOCKS_LAST)
    return names[i:j + 1]


def identity_text(inputs=INPUTS, cli=CLI_050):
    L = ["# P6-07 identity golden (docs/specs/p6-07-quest-hooks.md 18.4, invariant 1).",
         "# Recorded by the test writer from generator 0.50.0 (schema 27) before the P6-07 change, with worldgen-cli",
         "# 0.50.0 linux-gcc-release, from the input worlds of `p6_07_hooks_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# Lines: <case> <hash --detail line> without the lines of spec 9.4 (`file`, `schema`, `table meta` and the five",
         "# new tables); then <case> history <level> <sha256 of `report --history --level <level>` without its",
         "# generator_version line>; then <case> block <name> <sha256 of the `report` block: its lines, each ended by LF>",
         "# for every block from [routes] to [spellbooks]. Never re-recorded."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        path = os.path.join(inputs, name + ".db")
        L += ["%s %s" % (name, ln) for ln in detail_lines(path, cli)]
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True)
            txt = b"\n".join(x for x in r.stdout.split(b"\n") if b"generator_version" not in x)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(txt).hexdigest()))
        rep = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True).stdout
        for blk in blocks_routes_to_spellbooks(rep):
            lines = report_block(rep, blk)
            L.append("%s block %s %s" % (name, blk, hashlib.sha256("".join(x + "\n" for x in lines).encode()).hexdigest()))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world, dump, claims, census, selfcheck
# ---------------------------------------------------------------------------

def check_world(path, tname, cli=None):
    w = load_world(path)
    t, caps = tuning_for(tname)
    stored_ran = w.ran() and w.stored is not None
    if stored_ran:
        t = tuning_from_meta(w.meta)
        caps = {r[0]: r[6] for r in w.stored.get("quest_template", [])}
    chron, res, _ctx = run(w, t, caps)
    bad = invariants(w, t, chron, res, caps)
    m = meta_of(t, chron, res)
    if stored_ran:
        for tb, rows in (("chronicle", chron.rows), ("quest_hook", res.rows), ("quest_hook_param", res.params)):
            got = w.stored.get(tb, [])
            if list(got) != list(rows):
                bad.append("stored %s rows differ (%d stored, %d recomputed)" % (tb, len(got), len(rows)))
                for a, b in zip(got, rows):
                    if a != b:
                        bad.append("  first difference: stored %s, reference %s" % (a, b))
                        break
        for k, v in m.items():
            if w.meta.get(k) != v:
                bad.append("meta %s: stored %s, reference %s" % (k, w.meta.get(k), v))
        p = reader_problem(w, w.stored, w.meta)
        if p:
            bad.append("reader: %s" % p)
        if cli:
            r = subprocess.run([cli, "report", "--db", path], capture_output=True, text=True)
            if r.returncode != 0:
                bad.append("report failed: %s" % r.stderr.strip())
            else:
                if not r.stdout.startswith(REPORT_HEADER):
                    bad.append("report header is not %s" % REPORT_HEADER)
                if report_block(r.stdout, "chronicles") != chronicle_block(w, chron.rows, chron.survived):
                    bad.append("[chronicles] block differs: %s" % report_block(r.stdout, "chronicles"))
                if report_block(r.stdout, "quest_hooks") != hooks_block(w, chron.rows, res.rows, res.params, m):
                    bad.append("[quest_hooks] block differs: %s" % report_block(r.stdout, "quest_hooks"))
    else:
        tfc = {n: ("Title %d" % n, TPL[n][3], caps.get(n, 0)) for n in TPL}
        p = reader_problem(w, stored_tables(chron, res, tfc), dict(m, stages=",".join(w.stages + [STAGE])))
        if p:
            bad.append("own reader: %s" % p)
    print("%s: %d chronicles, %d hooks of %d templates, floor_added %d: %s" % (
        os.path.basename(path), len(chron.rows), len(res.rows), len({r[1] for r in res.rows}), res.floor_added,
        "ok" if not bad else "FAIL"))
    for b in bad[:20]:
        print("  " + b)
    return 1 if bad else 0


def dump(path, tname):
    w = load_world(path)
    t, caps = tuning_for(tname)
    if w.ran() and w.stored is not None:
        t = tuning_from_meta(w.meta)
    chron, res, _ctx = run(w, t, caps)
    for k in chron.rows:
        print(chron_text(k, chron.rules[(k[1], k[3])]))
    pb = params_by_hook(res.params)
    for r in res.rows:
        print("h%d %s %s" % (r[0], TPL[r[1]][1], row_text(r, pb.get(r[0], []))))
    m = meta_of(t, chron, res)
    print("\n".join(chronicle_block(w, chron.rows, chron.survived)))
    print("\n".join(hooks_block(w, chron.rows, res.rows, res.params, m)))
    for k, v in m.items():
        print("%s = %s" % (k, v))
    if res.unspecified:
        print("unspecified drops: %s" % res.unspecified)
    return 0


def claims_check(path):
    """6.3: the claims T18 admits against the replay's claims_ at E. Returns (lines, mismatch count)."""
    import p6_02_serve as s
    import p3_conflict_reference as pc
    w = load_world(path)
    t = shipped_tuning()
    diffs, rep = s.replay_differences(path)
    held = set(pc.open_claims_at_end(rep))
    full = claims_admitted(w, t)                    # (a) to (g)
    hist = claims_admitted(w, t, "acdefg")          # the rules of history only, no claim_years
    lines = []
    if diffs:
        lines.append("%s: replay differs from the file: %s" % (os.path.basename(path), diffs[:2]))
    bad = [C for C in hist if C not in held]
    for C in bad:
        c, h = w.first(C, "claimant"), w.first(C, "holder")
        lines.append("%s: MISMATCH claim e%d (kind %s, c%d on c%d, year %d) admitted by T18 (a),(c)-(g) and not held "
                     "by the replay at E" % (os.path.basename(path), C, w.kind_key[w.ekind(C)], c, h, w.year(C)))
    extra = sorted(held - set(hist))
    lines.append("%s: T18 admits %d (with claim_years %d), %d without (b); replay holds %d at E with both alive; "
                 "admitted and not held %d; held and excluded %d %s" % (
                     os.path.basename(path), len(full), t["claim_years"], len(hist), len(held), len(bad), len(extra),
                     ["e%d" % x for x in extra[:10]]))
    return lines, len(bad) + (1 if diffs else 0), extra, w


def cmd_claims(paths):
    total = 0
    for p in paths:
        lines, n, _extra, _w = claims_check(p)
        total += n
        for ln in lines:
            print(ln)
    print("claims: %d worlds, %d mismatches" % (len(paths), total))
    return 1 if total else 0


def pq(xs, q):
    xs = sorted(xs)
    return xs[(len(xs) - 1) * q // 100] if xs else 0


def undead_kinds(w):
    """Q4: the monster kinds of the risen dead (`monster_kind.wake` 2, the shipped kind `undead`)."""
    return {i for i, k in w.monster_kinds.items() if k["wake"] == 2}


def world_stats(path):
    w = load_world(path)
    t, caps = shipped_tuning(), shipped_caps()
    chron, res, ctx = run(w, t, caps)
    rows = res.rows
    pb = params_by_hook(res.params)
    ps = pointed_sites(w, chron.rows, rows, res.params)
    pd = prize_dungeons(w)
    F = findables(w, chron.rows)
    by_t = {n: sum(1 for r in rows if r[1] == n) for n in range(1, 26)}
    share = max(by_t.values()) * 1000 // max(1, len(rows))
    und = undead_kinds(w)
    dens = [s for s in w.dsites if w.dsites[s]["kind"] == SITE_DEN and s in w.dungeons]

    def undead_dungeon(s):
        d = w.dungeons.get(s)
        if not d:
            return False
        if d["itype"] == INH_RESTLESS:
            return True
        if d["itype"] == INH_MONSTER:
            return w.monsters.get(d["inh"], {}).get("kind") in und
        if d["itype"] == 7:
            return d["inh"] in und
        return False
    carried = [r for r in rows if r[1] == 1 and pb[r[0]][2] == 1]
    return dict(
        hooks=len(rows), templates=len({r[1] for r in rows}), by_t=by_t, share=share,
        fallback=res.fallback, floor_added=res.floor_added, floor_short=res.floor_short,
        variety_short=res.variety_short, capped_by=dict(res.capped_by), skipped=res.skipped,
        unspecified=dict(res.unspecified),
        dungeons=len(w.dungeons), dungeons_hooked=len(ps & set(w.dungeons)), P=len(pd), P_hooked=len(set(pd) & ps),
        P_unhooked=len(set(pd) - ps),
        P_unhooked13=len([s for s in set(pd) - ps if any(p["kind"] in (1, 3) for p in pd[s])]),
        k13=sum(1 for p in w.prizes if p["kind"] in (1, 3)), F=len(F), F_hooked=sum(1 for s in F if s in ps),
        annals=sum(1 for k in chron.rows if k[1] == 1), rolls=sum(1 for k in chron.rows if k[1] == 2),
        annals_left=any(k[1] == 1 and k[7] in (2, 3) for k in chron.rows),
        chron_dungeon=any(k[8] in w.dungeons for k in chron.rows),
        dens=len(dens), dens_hooked=len([s for s in dens if s in ps]),
        dens_hooked_undead=len([s for s in dens if s in ps and undead_dungeon(s)]),
        dens_undead=len([s for s in dens if undead_dungeon(s)]),
        carried=len(carried), carried_undead=len([r for r in carried if pb[r[0]][3] and
                                                  w.monsters.get(pb[r[0]][3], {}).get("kind") in und]),
        hooked_undead=len([s for s in ps & set(w.dungeons) if undead_dungeon(s)]),
        bad=invariants(w, t, chron, res, caps))


def census(directory, pattern, seeds):
    stats = {}
    for s in seeds:
        p = os.path.join(directory, pattern % s)
        if os.path.exists(p):
            stats[s] = world_stats(p)
    sets = [("A", [s for s in stats if s < 100]), ("B", [s for s in stats if s >= 100]), ("pooled", sorted(stats))]
    for name, ss in sets:
        if not ss:
            continue
        n = len(ss)
        S = lambda k: [stats[s][k] for s in ss]   # noqa: E731
        mm = lambda xs: "%d / %d / %d / %d" % (min(xs), pq(xs, 5), pq(xs, 50), max(xs))   # noqa: E731
        pct = lambda k: 100.0 * k / n   # noqa: E731
        print("set %s: %d worlds" % (name, n))
        print("  invariant failures: %d %s" % (sum(1 for s in ss if stats[s]["bad"]),
                                               [(s, stats[s]["bad"][:2]) for s in ss if stats[s]["bad"]][:3]))
        print("  HK1 hooks min/5th/median/max %s; worlds below 10: %s" % (mm(S("hooks")),
                                                                         [s for s in ss if stats[s]["hooks"] < 10]))
        print("  HK2 floor applied in %d worlds (%.1f%%); floor_short>0 %s; variety_short>0 %s" % (
            sum(1 for s in ss if stats[s]["floor_added"]), pct(sum(1 for s in ss if stats[s]["floor_added"])),
            [s for s in ss if stats[s]["floor_short"]], [s for s in ss if stats[s]["variety_short"]]))
        print("  HK3 worlds with each template: %s" % " ".join(
            "T%d:%d" % (t, sum(1 for s in ss if stats[s]["by_t"][t])) for t in range(1, 26)))
        print("  HK4 templates min/5th/median/max %s; with 6 or more %.1f%%; below 4: %s" % (
            mm(S("templates")), pct(sum(1 for s in ss if stats[s]["templates"] >= 6)),
            [s for s in ss if stats[s]["templates"] < 4]))
        hk = sum(S("hooks"))
        print("  HK5 fallback givers %d of %d hooks (%.1f%%)" % (sum(S("fallback")), hk, 100.0 * sum(S("fallback")) / max(1, hk)))
        print("  HK6 capped in worlds: %s" % " ".join(
            "T%d:%d(med %d)" % (t, sum(1 for s in ss if stats[s]["capped_by"].get(t, 0)),
                                pq([stats[s]["capped_by"].get(t, 0) for s in ss], 50)) for t in range(1, 26)
            if any(stats[s]["capped_by"].get(t, 0) for s in ss)))
        print("  HK7 T16 %.1f%%, T18 %.1f%%, T18 or T19 %.1f%%" % (
            pct(sum(1 for s in ss if stats[s]["by_t"][16])), pct(sum(1 for s in ss if stats[s]["by_t"][18])),
            pct(sum(1 for s in ss if stats[s]["by_t"][18] or stats[s]["by_t"][19]))))
        worst = max(ss, key=lambda s: (stats[s]["share"], -s))
        print("  HK8 median of max template share %d per mille; worst %d (seed %d)" % (
            pq(S("share"), 50), stats[worst]["share"], worst))
        P, Ph = sum(S("P")), sum(S("P_hooked"))
        print("  HK9 prize dungeons hooked %d of %d (%.1f%%); worlds below min(P, 6): %s" % (
            Ph, P, 100.0 * Ph / max(1, P), [s for s in ss if stats[s]["P_hooked"] < min(stats[s]["P"], 6)]))
        print("  HK10 T24 %.1f%%, T23 %.1f%%" % (pct(sum(1 for s in ss if stats[s]["by_t"][24])),
                                                pct(sum(1 for s in ss if stats[s]["by_t"][23]))))
        print("  CH1 annals %s; a left or plundered annals in %.1f%%" % (mm(S("annals")),
                                                                        pct(sum(1 for s in ss if stats[s]["annals_left"]))))
        print("  CH2 rolls %s; worlds with a roll %.1f%%" % (mm(S("rolls")), pct(sum(1 for s in ss if stats[s]["rolls"]))))
        print("  CH3 a chronicle in a dungeon %.1f%%" % pct(sum(1 for s in ss if stats[s]["chron_dungeon"])))
        print("  poorest: fewest hooks seed %d (%d); fewest templates seed %d (%d); fewest prize dungeons hooked seed %d "
              "(%d of %d); largest share seed %d (%d per mille)" % (
                  min(ss, key=lambda s: (stats[s]["hooks"], s)), min(S("hooks")),
                  min(ss, key=lambda s: (stats[s]["templates"], s)), min(S("templates")),
                  min(ss, key=lambda s: (stats[s]["P_hooked"], s)), min(S("P_hooked")),
                  stats[min(ss, key=lambda s: (stats[s]["P_hooked"], s))]["P"], worst, stats[worst]["share"]))
        q = lambda k: "median %d, min %d, at 0 in %d" % (pq(S(k), 50), min(S(k)), sum(1 for x in S(k) if x == 0))   # noqa: E731
        print("  Q1 dungeons hooked: %s (dungeons %s)" % (q("dungeons_hooked"), mm(S("dungeons"))))
        print("  Q2 prize dungeons unhooked: %s; with a kind 1 or 3 prize: %s" % (q("P_unhooked"), q("P_unhooked13")))
        print("  Q3 F: %s; worlds F<=3 %d, kinds 1 and 3 <=3 %d, hooked findables <=3 %d" % (
            q("F"), sum(1 for x in S("F") if x <= 3), sum(1 for x in S("k13") if x <= 3),
            sum(1 for x in S("F_hooked") if x <= 3)))
        print("  Q4 dens hooked %d, of them undead %d; dens %d, undead %d; carried relics hooked %d, by undead %d; "
              "hooked dungeons undead %d of %d" % (
                  sum(S("dens_hooked")), sum(S("dens_hooked_undead")), sum(S("dens")), sum(S("dens_undead")),
                  sum(S("carried")), sum(S("carried_undead")), sum(S("hooked_undead")), sum(S("dungeons_hooked"))))
        un = {}
        for s in ss:
            for k, v in stats[s]["unspecified"].items():
                un[k] = un.get(k, 0) + v
        print("  skipped %d; unspecified drops %s" % (sum(S("skipped")), un))
    return 0


def selfcheck(nclaims):
    bad = check_expects()
    for b in bad:
        print(b)
    # 10.2 hand vectors of the fate grid (see grids.txt)
    n = 0
    for name, _r, _s, _z in GOLDEN_CASES + EXTRA_INPUTS + list(IDENTITY_CASES):
        p = os.path.join(INPUTS, name + ".db")
        if os.path.exists(p):
            n += 1
            w = load_world(p)
            t, caps = (tuning_for(DATA_DIR) if name.startswith("hooks-small") else (shipped_tuning(), shipped_caps()))
            chron, res, _ctx = run(w, t, caps)
            b = invariants(w, t, chron, res, caps)
            if b:
                bad.append(name)
                print(name, b[:5])
    ncl = 0
    for s in range(nclaims):
        p = os.path.join(SWEEP, "w%d.db" % s)
        lines, k, _x, _w = claims_check(p)
        ncl += k
        for ln in lines:
            if "MISMATCH" in ln or "differs" in ln:
                print(ln)
    if ncl:
        bad.append("claims")
    print("selfcheck: grids, %d worlds, claims on %d worlds (%d mismatches): %s" % (n, nclaims, ncl,
                                                                                   "ok" if not bad else "FAIL"))
    return 1 if bad else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    if "--052" in argv:   # P6-07b 14.4: the golden at 0.52.0 (the shipped cases under 6.1 to 6.5, the rest as P6-07)
        use_052()
        argv = [a for a in argv if a != "--052"]
    if "--057" in argv:   # P6-08a 12a: template 26 from the world's creature rows (needs 0.57.0 r2 input worlds)
        use_057()
        argv = [a for a in argv if a != "--057"]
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
    if cmd == "identity":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_050
        text = identity_text(inputs, cli)
        if "--check" in argv:
            with open(IDENTITY, encoding="ascii") as f:
                same = f.read() == text
            print("identity: %s" % ("same" if same else "DIFFERS"))
            return 0 if same else 1
        with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        return 0
    if cmd == "inputs":
        return cmd_inputs(argv[1:])
    if cmd == "check-world":
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
        return check_world(argv[1], tname, cli)
    if cmd == "dump":
        return dump(argv[1], tname)
    if cmd == "claims":
        return cmd_claims([a for a in argv[1:] if a.endswith(".db")])
    if cmd == "census":
        d = argv[argv.index("--dir") + 1] if "--dir" in argv else SWEEP
        pattern = argv[argv.index("--pattern") + 1] if "--pattern" in argv else "w%d.db"
        lo, hi = (argv[argv.index("--seeds") + 1] if "--seeds" in argv else "0-199").split("-")
        return census(d, pattern, range(int(lo), int(hi) + 1))
    if cmd == "selfcheck":
        nclaims = int(argv[argv.index("--claims") + 1]) if "--claims" in argv else 20
        return selfcheck(nclaims)
    if cmd == "grids":
        sys.stdout.write("\n".join(grid_lines()) + "\n")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Fatal as e:
        print("fatal: %s" % e, file=sys.stderr)
        sys.exit(2)
