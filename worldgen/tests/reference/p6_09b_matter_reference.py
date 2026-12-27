#!/usr/bin/env python3
"""The test writer's independent reference for P6-09b, the great matter (docs/specs/p6-09b-great-matter.md r2: generator
0.62.0, schema 37, world report v22, no stream and no draw). Written from the spec alone, never from the engine's code
or output.

    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py check-world DB [--cli PATH] [--out DIR]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py candidates DB [--relaxed]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py census [--dir DIR] [--pattern %d.db] [--seeds 0-199]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py dump DB
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py grids
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py selfcheck [--inputs DIR]

What it holds (section numbers of the spec):
  - the compiled kinds (5, 13.1) with the shipped data, the tuning `derive.matter` (13.2), the meta keys (14.3);
  - the terms of 0 and P6-07 2, loc(a) and the seat place (4.7, 4.8), the thirteen kinds (5), the score (6), the choice,
    the ladder with its floor test and the widening, the lesser matters (7), actors (8), places (9), events, keys,
    record and title (10), great dungeons (11), hook links (12), the row order of 14.2 and the counts of 14.3;
  - the reader checks GM0 to GM8 (15) with their messages, the `[great_matter]` block of world report v22 (17), the
    skeleton of the dossier (17; the reference has no event renderer: reading T-21), the invariants of 19 and the
    census of 22;
  - the hand-made grids of worldgen/tests/data/matter/grids.txt with hand-worked `expect` lines.
The stage takes no draw and reads only stored tables, and it changes no earlier table (20), so a 0.61.0 world is the
stage's exact input: `check-world` on a 0.61.0 world computes the rows, runs the invariants and its own reader on a
stamped copy; on a 0.62.0 world it compares every stored row and meta key and prints each difference (with --cli also
the report block and the dossier's skeleton). Readings where the spec is open are T-1 to T-n in
docs/reviews/p6-09b-tests-notes.md. Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import os
import re
import shutil
import sqlite3
import subprocess
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

VERSION = "0.62.0"
VERSION_INPUT = "0.61.0"
SCHEMA = 37
REPORT_HEADER = "# worldgen report v22"
STREAM_COUNT = 185
STAGE = "matter"
STAGE_INDEX = 20
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09b-matter.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "matter")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
_CACHE = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out")
OUT = os.path.join(_CACHE, "p6-09b", "tests")
INPUTS = os.path.join(_CACHE, "p6-09a", "goldens4", "inputs")   # 0.61.0 worlds of game/data: shipped-<seed>-<size>.db
# the 200 default worlds at 1024 of the calibration (docs/reviews/p6-09b-calibration.md, section 2). They are engine worlds
# of the shipped files, but the reference reads only their earlier tables (the stage changes no earlier byte, section
# 20): on the seeds that p6-09a/calib3/final also holds (0.61.0 worlds) the result is the same, row for row.
SWEEP = os.path.join(_CACHE, "p6-09b", "calib", "final")

# ---------------------------------------------------------------------------
# 5, 13.1: the compiled kinds and the shipped data: number, key, floor_only, base, label, forms
# ---------------------------------------------------------------------------
KINDS = (
    (1, "horror_awake", 0, 520, "A horror awake", ("{subject} Unbound", "The Dark under {heart}", "The Loss of {heart}")),
    (2, "horror_sealed", 0, 420, "A horror sealed",
     ("The Sleeper of {heart}", "The Seal on {subject}", "The Shut Gate of {heart}")),
    (3, "dark_relic", 0, 420, "A dark relic", ("The Shadow of {subject}", "The Curse on {realm}", "The Bane of {heart}")),
    (4, "hoard_regalia", 0, 400, "Regalia in a hoard",
     ("{subject} in the Hoard of {heart}", "The Lost Crown of {realm}", "The Hoard of {heart}")),
    (5, "scourge", 0, 180, "A scourge", ("{subject}, Scourge of {realm}", "The Terror of {heart}")),
    (6, "last_refuge", 0, 480, "A last refuge",
     ("The Last Hearth of {people}", "The Twilight of {people}", "The Last Days of {heart}")),
    (7, "fallen_realm", 0, 200, "A fallen realm", ("The Fall of {subject}", "The Unavenged of {heart}", "The Ashes of {heart}")),
    (8, "long_war", 0, 550, "An open war", ("The Long War of {realm} and {realm2}", "The War for {heart}")),
    (9, "dominion", 0, 240, "A dominion", ("The Yoke of {subject}", "The Bound Crowns of {heart}", "The Dominion of {heart}")),
    (10, "hidden_faith", 0, 520, "A hidden faith", ("The Hidden Fire of {god}", "{subject} in the Dark", "The Whisper in {heart}")),
    (11, "blighted_land", 0, 380, "A blighted land", ("The Blight on {heart}", "The Withering of {heart}")),
    (12, "great_delve", 1, 0, "A great delve", ("The Depths of {heart}",)),
    (13, "elder_seat", 1, 0, "An elder seat", ("The First Seat of {people}", "The Old Seat at {heart}")),
)
KIND_COUNT = 13
KIND_KEY = {k[0]: k[1] for k in KINDS}
KIND_NUM = {k[1]: k[0] for k in KINDS}
PLACEHOLDERS = ("subject", "heart", "realm", "realm2", "people", "god")
FALLBACK_FORM = "The Matter of {heart}"
TITLE_MAX = 96


def shipped_kind_data():
    """number -> dict(label, base, enabled, forms): MatterKindData of 16 with the shipped values of 13.1."""
    return {n: dict(label=label, base=base, enabled=1, forms=list(forms)) for n, _k, _f, base, label, forms in KINDS}


# 13.2: (name, lo, hi, shipped), in file order (`matter_fields()`)
FIELDS = (("enabled", 0, 1, 1), ("allow_unredressed", 0, 1, 1), ("worthy_score", 0, 10000, 300), ("lesser_max", 0, 8, 3),
          ("lesser_min_score", 0, 10000, 300), ("events_w", 0, 1000, 10), ("events_cap", 0, 5000, 200),
          ("realms_w", 0, 1000, 40), ("realms_cap", 0, 5000, 200), ("ruins_w", 0, 1000, 60), ("ruins_cap", 0, 5000, 240),
          ("span_cap", 0, 5000, 100), ("bonus_cap", 0, 5000, 300), ("relic_min_corruptions", 1, 100, 2),
          ("scourge_min_raids", 1, 1000, 3), ("refuge_max_towns", 1, 100, 2), ("refuge_min_lost", 1, 1000, 5),
          ("fallen_min_towns", 0, 1000, 4), ("fallen_min_years", 0, 12000, 800), ("fallen_window_years", 0, 12000, 300),
          ("war_min_years", 0, 12000, 15), ("dominion_min_vassals", 1, 100, 2), ("faith_min_towns", 1, 100, 1),
          ("blight_min_strength", 1, 3, 3), ("witness_max", 0, 16, 4), ("seats_max", 0, 16, 3), ("scars_max", 0, 16, 3),
          ("events_max", 1, 64, 12), ("keys_bound_max", 0, 16, 3), ("keys_floor", 0, 16, 2),
          ("great_reach_permille", 0, 1000, 250))
FIELD_NAMES = tuple(f[0] for f in FIELDS)
# 7.2 step 2: the relaxed thresholds (compiled); `rho_min` is K7's "rho >= 0"
RELAXED = dict(relic_min_corruptions=1, scourge_min_raids=1, refuge_min_lost=2, fallen_min_towns=1, fallen_min_years=0,
               war_min_years=0, dominion_min_vassals=1, faith_min_towns=1, blight_min_strength=1, rho_min=0)
COUNT_KEYS = ("candidates", "floor", "great_free", "great_keyless", "great_tied", "hooks", "keys_short", "kind", "lesser",
              "margin", "score", "skipped", "thin", "title_fallback", "widened")
COUNT_RANGES = dict(floor=(0, 4), kind=(0, 13), thin=(0, 1), widened=(0, 1))
META_KEYS = tuple(sorted(["matter." + n for n in FIELD_NAMES] + ["matter." + n for n in COUNT_KEYS]))
assert len(FIELDS) == 31 and len(META_KEYS) == 46 and not set(FIELD_NAMES) & set(COUNT_KEYS)

STATE_WORDS = ("", "at large", "contained", "unredressed")
ACTOR_WORDS = ("", "threat", "bearer", "heir", "warden", "witness", "patron", "fallen", "people", "party")
PLACE_WORDS = ("", "heart", "approach", "stronghold", "key place", "record", "seat", "scar")
TIE_WORDS = ("free", "heart", "holds a key", "near", "on its land", "kin")
AT_LARGE, CONTAINED, UNREDRESSED = 1, 2, 3
THREAT, BEARER, HEIR, WARDEN, WITNESS, PATRON, FALLEN, PEOPLE, PARTY = range(1, 10)
P_HEART, P_APPROACH, P_STRONGHOLD, P_KEY, P_RECORD, P_SEAT, P_SCAR = range(1, 8)
T_RACE, T_GOD, T_CIV, T_TOWN, T_REGION, T_FIGURE, T_FACTION, T_MONSTER, T_SITE, T_ARTIFACT = range(1, 11)
T_CHRONICLE, T_EVENT, T_PRIZE, T_COPY, T_STRUCTURE = 12, 20, 21, 23, 24
SUBJECT_TYPES = (1, 3, 7, 8, 10, 20, 24)
ACTOR_TYPES = (1, 2, 3, 6, 7, 8)
KEY_TYPES = (10, 12, 21, 23)
VASSAL_KINDS = ("vassal_submitted", "vassal_tribute", "vassal_joined_war", "vassal_refused", "vassal_rebelled",
                "vassal_freed", "vassal_absorbed", "overlord_defended")   # 121 to 128

DDL = (
    "CREATE TABLE matter_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, label TEXT NOT NULL, base INTEGER NOT NULL, "
    "enabled INTEGER NOT NULL, floor_only INTEGER NOT NULL, forms TEXT NOT NULL) STRICT",
    "CREATE TABLE matter (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, state INTEGER NOT NULL, floor INTEGER NOT NULL, "
    "score INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject INTEGER NOT NULL, title TEXT NOT NULL, year INTEGER NOT "
    "NULL, event INTEGER NOT NULL, origin_event INTEGER NOT NULL, chronicle INTEGER NOT NULL) STRICT",
    "CREATE TABLE matter_place (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, form INTEGER NOT NULL, "
    "site INTEGER NOT NULL, settlement INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, "
    "structure INTEGER NOT NULL, ref_type INTEGER NOT NULL, ref_id INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, "
    "WITHOUT ROWID",
    "CREATE TABLE matter_actor (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, type INTEGER NOT NULL, "
    "ref INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_event (matter INTEGER NOT NULL, event INTEGER NOT NULL, role INTEGER NOT NULL, PRIMARY KEY (matter, "
    "event)) STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, "
    "class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT "
    "ROWID",
    "CREATE TABLE matter_dungeon (structure INTEGER PRIMARY KEY, matter INTEGER NOT NULL, tie INTEGER NOT NULL) STRICT",
    "CREATE TABLE matter_hook (matter INTEGER NOT NULL, hook INTEGER NOT NULL, tie INTEGER NOT NULL, PRIMARY KEY (matter, "
    "hook)) STRICT, WITHOUT ROWID",
)
TABLES = ("matter_kind", "matter", "matter_place", "matter_actor", "matter_event", "matter_key", "matter_dungeon",
          "matter_hook")
TABLE_COLUMNS = {
    "matter_kind": ("id", "key", "label", "base", "enabled", "floor_only", "forms"),
    "matter": ("id", "kind", "state", "floor", "score", "subject_type", "subject", "title", "year", "event", "origin_event",
               "chronicle"),
    "matter_place": ("matter", "seq", "role", "form", "site", "settlement", "region", "x", "y", "structure", "ref_type",
                     "ref_id"),
    "matter_actor": ("matter", "seq", "role", "type", "ref", "event"),
    "matter_event": ("matter", "event", "role"),
    "matter_key": ("matter", "seq", "type", "ref", "class", "place", "holder_civ"),
    "matter_dungeon": ("structure", "matter", "tie"),
    "matter_hook": ("matter", "hook", "tie"),
}
TABLE_ORDER = {"matter_kind": "id", "matter": "id", "matter_place": "matter, seq", "matter_actor": "matter, seq",
               "matter_event": "matter, event", "matter_key": "matter, seq", "matter_dungeon": "structure",
               "matter_hook": "matter, hook"}

GOLDEN_CASES = ([("shipped-%d-512" % s, s, 512) for s in range(5)] +
                [("shipped-%d-1024" % s, s, 1024) for s in (0, 1, 7, 42)])
READER_BASE = "shipped-0-512"
# The witnesses after calibration (lead rulings L-B14 and L-B17; calibration report section 5.1): the lowest seed of 200
# whose great matter is of each regular kind, in kind order as the ruling lists them: scourge 0, last_refuge 6,
# fallen_realm 2, dark_relic 4, dominion 25, horror_awake 9, long_war 3, hidden_faith 21, horror_sealed 125,
# hoard_regalia 19. `blighted_land` is the great matter of no world of 200 (L-B14): its witness is a lesser matter.
WITNESS_SEEDS = (0, 6, 2, 4, 25, 9, 3, 21, 125, 19)
# a world on the ladder (step 2), kept from the first census; L-B17 names its matter for the critic
LADDER_SEEDS = (123,)
# (seed, kind): a kind with no great-matter witness, as a lesser matter. Seed 19 is already a witness world, so the
# slow entry generates no world for it (the calibration's lowest such seed is 10).
LESSER_WITNESSES = ((19, 11),)


class Fatal(Exception):
    pass


def fatal(msg):
    raise Fatal(msg)


def shipped_tuning():
    return {f[0]: f[3] for f in FIELDS}


# ---------------------------------------------------------------------------
# The world: the rows of 2
# ---------------------------------------------------------------------------

class World:
    def __init__(self):
        self.E = 0
        self.n = 0
        self.meta = {}
        self.stages = []
        self.path = None
        self.regions = {}        # id -> dict(name, x, y)   (the seed cell)
        self.region_names = {}   # region -> [(from_year, name)] ascending
        self.control = []        # dict(region, from_year, to_year, civ)
        self.races = {}          # id -> dict(name, plural, camp, present)
        self.gods = {}           # id -> dict(name, camp)
        self.civs = {}           # id -> dict(name, race, home_region, capital, founded_year, founding_event, ended, ending_event)
        self.towns = {}          # id -> dict(name, x, y, region, founder_civ, owner_civ, population, ruined, ruin_event)
        self.figures = {}        # id -> dict(name, civ, died)
        self.books = {}          # id -> dict(author)
        self.factions = {}       # id -> dict(name, kind, civ, god, seat, founding_event, ended, status)
        self.monsters = {}       # id -> dict(name, kind, lair_site, born_event, died)
        self.mkinds = {}         # id -> dict(wake, might)
        self.artifacts = {}      # id -> dict(name, kind, civ, maker_kind, maker, god)
        self.akinds = {}         # id -> class
        self.holdings = {}       # artifact -> [dict] ascending seq
        self.sites = {}          # history `site`: id -> dict
        self.dsites = {}         # `derived_site`: id -> dict
        self.events = {}         # id -> dict(year, kind (key), region, settlement, salience)
        self.parts = {}          # event -> [(seq, role, type, id)] ascending seq
        self.values = {}         # event -> {value key: value}
        self.causes = {}         # event -> sorted causes
        self.kids = {}           # cause -> sorted events citing it
        self.esites = []         # (event, site)
        self.relations = []      # dict rows in table order
        self.dungeons = {}       # site -> dict(itype, inh)
        self.prizes = []         # dict(id, site, kind, ref, worth) ascending id
        self.copies = []         # dict(id, book, site, settlement) ascending id
        self.chronicles = []     # dict(id, kind, subject_type, subject, from_year, state, site, settlement)
        self.marks = []          # dict(id, region, x, y, event) ascending id
        self.hooks = []          # dict(id, template, giver_type, giver_id, target_type, target_id, site, settlement)
        self.hparams = {}        # hook -> [(seq, value)]
        self.tparams = {}        # template -> {seq: type}
        self.templates = {}      # template -> title
        self.structures = {}     # id -> dict(owner_type, owner_id, great)
        self.ssites = {}         # site -> (structure, role)
        self.great_first = 0     # structures.great
        self.rest = None         # figure -> resting site (P6-04 7.1)
        self.stored = None       # the eight tables when present
        self._named = None       # (type, id) -> sorted event ids naming it
        self._bykind = None

    # --- lookups of P6-07 2 ---
    def first(self, e, role):
        for _s, r, _t, i in self.parts.get(e, ()):
            if r == role:
                return i
        return 0

    def value(self, e, key):
        return self.values.get(e, {}).get(key, 0)

    def kind(self, e):
        return self.events[e]["kind"] if e in self.events else ""

    def named(self, t, i):
        """The events with a participant (t, i), ascending, each once (21)."""
        if self._named is None:
            d = {}
            for e in sorted(self.parts):
                for k in sorted({(t2, i2) for _s, _r, t2, i2 in self.parts[e]}):
                    d.setdefault(k, []).append(e)
            self._named = d
        return self._named.get((t, i), [])

    def of_kind(self, *keys):
        if self._bykind is None:
            d = {}
            for e in sorted(self.events):
                d.setdefault(self.events[e]["kind"], []).append(e)
            self._bykind = d
        out = []
        for k in keys:
            out += self._bykind.get(k, [])
        return sorted(out)

    def naming(self, keys, role, x):
        """Events of the kinds naming x in the role (first_in_role), ascending."""
        return [e for e in self.of_kind(*keys) if self.first(e, role) == x]

    def ran(self):
        return STAGE in self.stages


def _rows(conn, sql):
    cur = conn.execute(sql)
    names = [c[0] for c in cur.description]
    return [dict(zip(names, r)) for r in cur.fetchall()]


def load_world(path):
    w = World()
    w.path = path
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        w.meta = dict(conn.execute("SELECT key, value FROM meta").fetchall())
        w.E = int(w.meta.get("history_end_year", "0"))
        w.n = int(w.meta.get("param.map_size", "0"))
        w.stages = [s for s in w.meta.get("stages", "").split(",") if s]
        w.great_first = int(w.meta.get("structures.great", "0"))
        tables = {r[0] for r in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if any(t in tables for t in TABLES):
            w.stored = {t: [tuple(r) for r in conn.execute("SELECT %s FROM %s ORDER BY %s" % (
                ", ".join('"%s"' % c for c in TABLE_COLUMNS[t]), t, TABLE_ORDER[t]))] for t in TABLES if t in tables}
        if "event" not in tables:
            return w
        kind_key = dict(conn.execute("SELECT id, key FROM event_kind").fetchall())
        role = {(k, s): n for k, s, n in conn.execute("SELECT kind, seq, role FROM event_kind_role")}
        vkey = {(k, s): n for k, s, n in conn.execute("SELECT kind, seq, key FROM event_kind_value")}
        kid = {}
        for r in _rows(conn, "SELECT id, year, kind, region, settlement, salience FROM event ORDER BY id"):
            kid[r["id"]] = r["kind"]
            w.events[r["id"]] = dict(year=r["year"], kind=kind_key[r["kind"]], region=r["region"],
                                     settlement=r["settlement"], salience=r["salience"])
        for e, seq, r, t, i in conn.execute("SELECT event, seq, role, entity_type, entity_id FROM event_participant "
                                            "ORDER BY event, seq"):
            w.parts.setdefault(e, []).append((seq, role[(kid[e], r)], t, i))
        for e, seq, v in conn.execute("SELECT event, seq, value FROM event_value ORDER BY event, seq"):
            w.values.setdefault(e, {})[vkey[(kid[e], seq)]] = v
        for e, c in conn.execute("SELECT event, cause FROM event_cause ORDER BY event, cause"):
            w.causes.setdefault(e, []).append(c)
            w.kids.setdefault(c, []).append(e)
        w.esites = [tuple(r) for r in conn.execute("SELECT event, site FROM event_site ORDER BY event, site")]
        w.regions = {r["id"]: dict(name=r["name"], x=r["seed_x"], y=r["seed_y"])
                     for r in _rows(conn, "SELECT id, name, seed_x, seed_y FROM region ORDER BY id")}
        for R, fy, name in conn.execute("SELECT region, from_year, name FROM region_name ORDER BY region, from_year"):
            w.region_names.setdefault(R, []).append((fy, name))
        w.control = _rows(conn, "SELECT region, from_year, to_year, civ FROM region_control ORDER BY region, from_year")
        w.races = {r["id"]: r for r in _rows(conn, "SELECT id, name, plural, camp, present FROM race ORDER BY id")}
        w.gods = {r["id"]: r for r in _rows(conn, "SELECT id, name, camp FROM god ORDER BY id")}
        w.civs = {r["id"]: r for r in _rows(conn, "SELECT id, name, race, home_region, capital, founded_year, founding_event, "
                                                  "ended_year AS ended, ending_event FROM civilization ORDER BY id")}
        w.towns = {r["id"]: r for r in _rows(conn, "SELECT id, name, x, y, region, founder_civ, owner_civ, population, "
                                                   "ruined_year AS ruined, ruin_event FROM settlement ORDER BY id")}
        w.figures = {r["id"]: r for r in _rows(conn, "SELECT id, name, civ, died FROM figure ORDER BY id")}
        w.books = {r["id"]: r for r in _rows(conn, "SELECT id, author FROM book ORDER BY id")}
        w.factions = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, civ, god, seat, founding_event, ended_year AS "
                                                      "ended, status FROM faction ORDER BY id")}
        w.monsters = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, lair_site, born_event, died FROM monster "
                                                      "ORDER BY id")}
        w.mkinds = {r["id"]: r for r in _rows(conn, "SELECT id, wake, might FROM monster_kind ORDER BY id")}
        w.artifacts = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, civ, maker_kind, maker, god FROM artifact "
                                                       "ORDER BY id")}
        w.akinds = dict(conn.execute("SELECT id, class FROM artifact_kind ORDER BY id").fetchall())
        for r in _rows(conn, "SELECT artifact, seq, to_year, state, holder_type, holder, region, settlement, site, x, y, "
                             "event FROM artifact_holding ORDER BY artifact, seq"):
            w.holdings.setdefault(r["artifact"], []).append(r)
        w.sites = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, region, x, y, settlement, founder_civ, monster, "
                                                   "origin_event, ended_year AS ended FROM site ORDER BY id")}
        w.dsites = {r["id"]: r for r in _rows(conn, "SELECT id, kind, region, x, y, settlement, founder_civ, origin_event "
                                                    "FROM derived_site ORDER BY id")}
        w.relations = _rows(conn, "SELECT a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event FROM "
                                  "relation ORDER BY a_type, a_id, b_type, b_id, kind, since")
        w.dungeons = {r["site"]: r for r in _rows(conn, "SELECT site, inhabitant_type AS itype, inhabitant AS inh FROM "
                                                        "dungeon ORDER BY site")}
        w.prizes = _rows(conn, "SELECT id, site, kind, ref, worth FROM dungeon_prize ORDER BY id")
        w.copies = _rows(conn, "SELECT id, book, site, settlement FROM spellbook ORDER BY id")
        w.chronicles = _rows(conn, "SELECT id, kind, subject_type, subject, from_year, state, site, settlement FROM "
                                   "chronicle ORDER BY id")
        w.marks = _rows(conn, "SELECT id, region, x, y, event FROM land_mark ORDER BY id")
        w.hooks = _rows(conn, "SELECT id, template, giver_type, giver_id, target_type, target_id, site, settlement FROM "
                              "quest_hook ORDER BY id")
        for h, seq, v in conn.execute("SELECT hook, seq, value FROM quest_hook_param ORDER BY hook, seq"):
            w.hparams.setdefault(h, []).append((seq, v))
        for t, seq, ty in conn.execute("SELECT template, seq, type FROM quest_template_param ORDER BY template, seq"):
            w.tparams.setdefault(t, {})[seq] = ty
        w.templates = dict(conn.execute("SELECT id, title FROM quest_template ORDER BY id").fetchall())
        w.structures = {r["id"]: r for r in _rows(conn, "SELECT id, owner_type, owner_id, great FROM structure ORDER BY id")}
        w.ssites = {s: (x, r) for s, x, r in conn.execute("SELECT site, structure, role FROM structure_site ORDER BY site")}
    finally:
        conn.close()
    return w


def resting(w):
    """rest(f) of P6-04 7.1 for a generated world: through the P6-07 reference (one copy of the rule). Grids give `rest`."""
    if w.rest is None:
        import p6_07_hooks_reference as h7
        w.rest = dict(h7.resting_places(h7.load_world(w.path)))
    return w.rest


# ---------------------------------------------------------------------------
# Terms (0, P6-07 2)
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
    return u in w.towns and w.towns[u]["ruined"] is None


def site_row(w, s):
    return w.sites.get(s) or w.dsites.get(s)


def site_open(w, s):
    if s in w.sites:
        return w.sites[s]["ended"] is None
    return s in w.dsites


def d2(a, b):
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2


def p_site(w, s):
    r = site_row(w, s)
    if not s or r is None:
        return None
    return dict(form=1, site=s, settlement=r["settlement"], region=r["region"], x=r["x"], y=r["y"])


def p_town(w, u):
    r = w.towns.get(u)
    if not u or r is None:
        return None
    return dict(form=2, site=0, settlement=u, region=r["region"], x=r["x"], y=r["y"])


def p_region(w, R):
    r = w.regions.get(R)
    if r is None:
        return None
    return dict(form=3, site=0, settlement=0, region=R, x=r["x"], y=r["y"])


def p_cell(w, R, x, y):
    if R not in w.regions:
        return None
    return dict(form=4, site=0, settlement=0, region=R, x=x, y=y)


def pkey(p):
    """9.1: two places are equal when this is equal."""
    return {1: (1, p["site"]), 2: (2, p["settlement"]), 3: (3, p["region"]), 4: (4, p["region"], p["x"], p["y"])}[p["form"]]


def nearest_town(w, p, X):
    best = None
    for u in sorted(w.towns):
        if u == X or not stands(w, u):
            continue
        k = (d2((w.towns[u]["x"], w.towns[u]["y"]), p), u)
        if best is None or k < best:
            best = k
    return best[1] if best else 0


def cap(w, c):
    u = w.civs[c]["capital"] if c in w.civs else 0
    return u if u and stands(w, u) else 0


def ruin_site_of(w, u):
    for sid in sorted(w.dsites):
        if w.dsites[sid]["kind"] == 15 and w.dsites[sid]["settlement"] == u:
            return sid
    return 0


def seat_place(w, c):
    """4.8: the seat place of realm c, live or ended; None when it cannot be formed."""
    if c not in w.civs:
        return None
    row = w.civs[c]
    if row["ended"] is None:
        u = cap(w, c)
        return p_town(w, u) if u else p_region(w, row["home_region"])
    u = row["capital"]
    if not u or u not in w.towns:
        return p_region(w, row["home_region"])
    if stands(w, u):
        return p_town(w, u)
    r = ruin_site_of(w, u)
    return p_site(w, r) if r else p_town(w, u)


def open_holding(w, a):
    for h in w.holdings.get(a, ()):
        if h["to_year"] is None:
            return h
    return None


def prize_site(w, a):
    for p in w.prizes:
        if p["kind"] == 1 and p["ref"] == a:
            return p["site"]
    return 0


def loc(w, a):
    """4.7: (place, holder realm) of artifact a, or None."""
    h = open_holding(w, a)
    if h is None:
        return None
    st = h["state"]
    if st == 1:
        p = seat_place(w, h["holder"])
        return (p, h["holder"]) if p else None
    if st == 2:
        f = w.figures.get(h["holder"])
        if f is None or not live(w, f["civ"]):
            return None
        p = seat_place(w, f["civ"])
        return (p, 0) if p else None
    if st == 3:
        m = w.monsters.get(h["holder"])
        p = p_site(w, m["lair_site"]) if m else None
        return (p, 0) if p else None
    if st == 4:
        p = p_site(w, prize_site(w, a)) or p_cell(w, h["region"], h["x"], h["y"])
        return (p, 0) if p else None
    if st == 5:
        p = p_site(w, prize_site(w, a)) or p_site(w, resting(w).get(h["holder"], 0))
        return (p, 0) if p else None
    if st == 6:
        p = p_site(w, h["site"])
        return (p, 0) if p else None
    return None


def ruler_at_e(w, c):
    for r in w.relations:
        if r["kind"] == "ruled" and r["a_type"] == 6 and r["b_type"] == 3 and r["b_id"] == c and r["until"] is None:
            return r["a_id"]
    return 0


def order_seats(w, o):
    return [s for s in sorted(w.sites) if w.sites[s]["kind"] == 9 and
            w.kind(w.sites[s]["origin_event"]) in ("order_founded", "order_seat_lost") and
            w.first(w.sites[s]["origin_event"], "order") == o]


def order_place_site(w, o):
    """9.1: an order's open seat, else L(o); 0 none."""
    seats = order_seats(w, o)
    return seats[-1] if seats else 0


def evil_god(w, g):
    return g in w.gods and w.gods[g]["camp"] == 2


def region_name(w, R):
    names = w.region_names.get(R)
    if names:
        return names[-1][1]
    return w.regions[R]["name"] if R in w.regions else ""


def sworn_names(w, o, pairs):
    return any(r["kind"] == "sworn" and r["until"] is None and r["a_type"] == 7 and r["a_id"] == o and
               (r["b_type"], r["b_id"]) in pairs for r in w.relations)


def orders(w):
    return [f for f in sorted(w.factions) if w.factions[f]["kind"] == 3 and not_ended(w, f)]


def great_structures(w):
    return [x for x in sorted(w.structures) if w.structures[x]["great"] == 1]


def covering(w, s):
    """0: the structure covering site s (role 1 or 2); 0 none."""
    x = w.ssites.get(s)
    return x[0] if s and x and x[1] in (1, 2) else 0


def covered_sites(w, x):
    return [s for s in sorted(w.ssites) if w.ssites[s][0] == x and w.ssites[s][1] in (1, 2)]


def hold_structure(w, u):
    for x in sorted(w.structures):
        if w.structures[x]["owner_type"] == 4 and w.structures[x]["owner_id"] == u:
            return x
    return 0


# ---------------------------------------------------------------------------
# 5: the kinds. A candidate: dict(kind, st, sid, state, heart, event, X, core [(role, type, id)], B)
# ---------------------------------------------------------------------------

DEEP_KINDS = ("deep_woken", "deep_sealed", "hold_lost", "warren_sealed")
CORRUPTIONS = ("artifact_corrupted", "bearer_corrupted")


def _cand(kind, st, sid, state, heart, event, X, core, B):
    return dict(kind=kind, st=st, sid=sid, state=state, heart=heart, event=event, X=sorted(set(X)),
                core=[c for c in core if c[2]], B=B)


def _realm_role(w, c, live_role):
    """`c when live, else that realm as fallen`."""
    return (live_role if live(w, c) else FALLEN, T_CIV, c)


def k1_k2(w, th):
    out = []
    for m in sorted(w.monsters):
        row = w.monsters[m]
        if not living(w, m) or w.mkinds.get(row["kind"], {}).get("wake") != 3:
            continue
        xs = w.naming(DEEP_KINDS, "monster", m)
        if not xs:
            continue
        x = xs[-1]
        L = row["lair_site"]
        X = w.named(T_MONSTER, m)
        if w.kind(x) in ("deep_woken", "hold_lost"):
            if site_row(w, L) is None:
                continue
            lost = w.naming(("hold_lost",), "monster", m)
            c = w.first(lost[-1] if lost else x, "civilization")
            core = [(THREAT, T_MONSTER, m)] + ([_realm_role(w, c, HEIR)] if c else [])
            out.append(_cand(1, T_MONSTER, m, UNREDRESSED if lost else AT_LARGE, p_site(w, L), x, X, core, 150 * len(lost)))
        else:
            if not (L and site_open(w, L)):
                continue
            core = [(THREAT, T_MONSTER, m)]
            warden = w.first(x, "civilization")
            if live(w, warden):
                core.append((WARDEN, T_CIV, warden))
            u = w.events[x]["settlement"]
            if stands(w, u) and live(w, w.towns[u]["owner_civ"]) and not (live(w, warden) and w.towns[u]["owner_civ"] == warden):
                core.append((HEIR, T_CIV, w.towns[u]["owner_civ"]))
            pairs = {(T_SITE, L)} | ({(T_TOWN, u)} if u else set())
            B = 100 if any(sworn_names(w, o, pairs) for o in orders(w)) else 0
            out.append(_cand(2, T_MONSTER, m, CONTAINED, p_site(w, L), x, X, core, B))
    return out


def k3_data(w, a, th):
    cs = w.naming(CORRUPTIONS, "artifact", a)
    if len(cs) < th["relic_min_corruptions"]:
        return None
    place = loc(w, a)
    if place is None:
        return None
    return cs, place


def k3(w, th):
    out = []
    for a in sorted(w.artifacts):
        got = k3_data(w, a, th)
        if got is None:
            continue
        cs, (heart, _holder) = got
        h = open_holding(w, a)
        row = w.artifacts[a]
        at_large = ((h["state"] == 1 and live(w, h["holder"])) or h["state"] in (2, 3) or
                    (h["state"] == 6 and site_open(w, h["site"])))
        X = list(w.named(T_ARTIFACT, a))
        for c in cs:
            X += w.kids.get(c, [])
        core = []
        if h["state"] == 1:
            core.append((BEARER, T_CIV, h["holder"]))
            core.append((BEARER, T_FIGURE, ruler_at_e(w, h["holder"])))
        elif h["state"] == 2:
            core.append((BEARER, T_FIGURE, h["holder"]))
        elif h["state"] == 3:
            core.append((BEARER, T_MONSTER, h["holder"]))
        if live(w, row["civ"]) and not (h["state"] == 1 and h["holder"] == row["civ"]):
            core.append((HEIR, T_CIV, row["civ"]))
        dead = [w.first(c, "figure") for c in reversed(cs)]
        dead = [f for f in dead if f in w.figures and not alive(w, f)]   # T-6: the three latest whose figure is dead
        core += [(FALLEN, T_FIGURE, f) for f in dead[:3]]
        if row["god"]:
            core.append((PATRON, T_GOD, row["god"]))
        out.append(_cand(3, T_ARTIFACT, a, AT_LARGE if at_large else CONTAINED, heart, cs[-1], X, core,
                         80 * len(cs) + (60 if at_large else 0)))
    return out


def k4(w, th):
    out = []
    for a in sorted(w.artifacts):
        row = w.artifacts[a]
        h = open_holding(w, a)
        if w.akinds.get(row["kind"]) not in (3, 4) or h is None or h["state"] != 3 or not row["civ"]:
            continue
        m = h["holder"]
        if not living(w, m) or k3_data(w, a, th) is not None or site_row(w, w.monsters[m]["lair_site"]) is None:
            continue
        X = list(w.named(T_ARTIFACT, a)) + list(w.named(T_MONSTER, m))
        might = w.mkinds.get(w.monsters[m]["kind"], {}).get("might", 0)
        core = [(THREAT, T_MONSTER, m), _realm_role(w, row["civ"], HEIR)]
        out.append(_cand(4, T_ARTIFACT, a, AT_LARGE, p_site(w, w.monsters[m]["lair_site"]), h["event"], X, core,
                         (150 if live(w, row["civ"]) else 0) + min(150, might // 40)))
    return out


def k5(w, th):
    out = []
    for m in sorted(w.monsters):
        row = w.monsters[m]
        mk = w.mkinds.get(row["kind"], {})
        L = row["lair_site"]
        if not living(w, m) or mk.get("wake") == 3 or site_row(w, L) is None:
            continue
        raids = w.naming(("monster_raid",), "monster", m)
        slain = w.naming(("hero_slain",), "monster", m)
        driven = w.naming(("monster_driven_off",), "monster", m)
        r, h = len(raids), len(slain)
        wd = 1 if any(w.value(e, "maimed") == 1 for e in driven) else 0
        u = site_row(w, L)["settlement"]
        o = 1 if u else 0
        if not (r >= th["scourge_min_raids"] or h >= 1 or wd == 1 or o == 1):
            continue
        named = sorted(raids + slain + driven)
        event = named[-1] if named else row["born_event"]
        core = [(THREAT, T_MONSTER, m)]
        if o and u in w.towns and live(w, w.towns[u]["founder_civ"]):
            core.append((HEIR, T_CIV, w.towns[u]["founder_civ"]))
        if w.kind(row["born_event"]) == "divine_monster":
            core.append((PATRON, T_GOD, w.first(row["born_event"], "actor")))   # T-7: the god's role is `actor`
        B = 100 * min(2, h) + 100 * wd + 100 * o + min(100, mk.get("might", 0) // 60)
        out.append(_cand(5, T_MONSTER, m, UNREDRESSED if o else AT_LARGE, p_site(w, L), event, w.named(T_MONSTER, m), core, B))
    return out


def k6(w, th):
    out = []
    for r in sorted(w.races):
        if w.races[r]["present"] != 1:
            continue
        C = [c for c in sorted(w.civs) if w.civs[c]["race"] == r]
        Lr = [c for c in C if live(w, c)]
        if len(Lr) != 1:
            continue
        c = Lr[0]
        lost = [u for u in sorted(w.towns) if w.towns[u]["founder_civ"] in C and
                (not stands(w, u) or w.towns[u]["owner_civ"] not in Lr)]
        own = [u for u in sorted(w.towns) if stands(w, u) and w.towns[u]["owner_civ"] == c]
        if not (1 <= len(own) <= th["refuge_max_towns"]) or len(lost) < th["refuge_min_lost"]:
            continue
        heart = p_town(w, min(own, key=lambda u: (-w.towns[u]["population"], u)))
        ruins = [w.towns[u]["ruin_event"] for u in lost if not stands(w, u) and w.towns[u]["ruin_event"]]
        ends = [w.civs[x]["ending_event"] for x in C if not live(w, x) and w.civs[x]["ending_event"]]
        event = max(ruins) if ruins else (max(ends) if ends else 0)
        X = [w.towns[u]["ruin_event"] for u in lost if w.towns[u]["ruin_event"]] + ends
        X += [e for e in w.of_kind("people_expelled") if e in w.named(T_RACE, r)]
        X = sorted({e for e in X if e in w.events})
        held = {}
        for u in lost:
            o = w.towns[u]["owner_civ"]
            if stands(w, u) and live(w, o) and o not in C:
                held[o] = held.get(o, 0) + 1
        foe = 0
        if held:
            foe = min(held, key=lambda o: (-held[o], o))
        else:
            cnt = {}
            for e in X:
                for o in {i for _s, _r, t, i in w.parts.get(e, ()) if t == T_CIV}:
                    if live(w, o) and o not in C:
                        cnt[o] = cnt.get(o, 0) + 1
            if cnt:
                foe = min(cnt, key=lambda o: (-cnt[o], o))
        core = [(PEOPLE, T_RACE, r), (HEIR, T_CIV, c)] + ([(THREAT, T_CIV, foe)] if foe else [])
        out.append(_cand(6, T_RACE, r, UNREDRESSED, heart, event, X, core, 200 if len(own) == 1 else 0))
    return out


def k7(w, th):
    out = []
    for c in sorted(w.civs):
        row = w.civs[c]
        e = row["ending_event"]
        if row["ended"] is None or not e:
            continue
        k = next((i for _s, _r, t, i in w.parts.get(e, ()) if t == T_CIV and i != c), 0)
        ra = rb = False
        for a in sorted(w.artifacts):
            if w.artifacts[a]["civ"] != c:
                continue
            h = open_holding(w, a)
            if h is None:
                continue
            ra = ra or (h["state"] == 1 and live(w, h["holder"]) and h["holder"] != c)
            rb = rb or h["state"] in (3, 4, 5)
        ords = [f for f in orders(w) if w.factions[f]["civ"] == c]
        rd = any(k2["kind"] == 1 and k2["subject_type"] == T_CIV and k2["subject"] == c and k2["state"] == 2
                 for k2 in w.chronicles)
        rho = int(ra) + int(rb) + int(bool(ords)) + int(rd)
        T = [u for u in sorted(w.towns) if w.towns[u]["founder_civ"] == c]
        if not (k and live(w, k)) or rho < th.get("rho_min", 1):
            continue
        if not (len(T) >= th["fallen_min_towns"] or row["ended"] - row["founded_year"] >= th["fallen_min_years"]):
            continue
        X = [x for x in w.named(T_CIV, c) if w.events[x]["year"] >= row["ended"] - th["fallen_window_years"]]
        core = [(FALLEN, T_CIV, c), (THREAT, T_CIV, k), (PEOPLE, T_RACE, row["race"])] + [(HEIR, T_FACTION, o) for o in ords[:2]]
        u = row["capital"]
        B = 80 * rho + (60 if stands(w, u) and w.towns[u]["owner_civ"] == k else 0)
        out.append(_cand(7, T_CIV, c, UNREDRESSED, seat_place(w, c), e, X, core, B))
    return out


def k8(w, th):
    out = []
    seen = set()
    for r in w.relations:
        if r["kind"] != "war" or r["until"] is not None or r["a_type"] != 3 or r["b_type"] != 3:
            continue
        wev = r["since_event"]
        if w.kind(wev) != "war_declared" or wev in seen:
            continue
        a, b = r["a_id"], r["b_id"]
        if not (live(w, a) and live(w, b)) or w.E - r["since"] < th["war_min_years"]:
            continue
        seen.add(wev)   # T-9: one candidate per (kind, subject): the first row in table order
        nb = set(w.named(T_CIV, b))
        X = [wev] + [e for e in w.named(T_CIV, a) if e > wev and e in nb]
        withreg = [e for e in sorted(set(X)) if w.events[e]["region"]]
        heart = p_region(w, w.events[withreg[-1]]["region"]) if withreg else seat_place(w, b)
        first = next((i for _s, _r, t, i in w.parts.get(wev, ()) if t == T_CIV), 0)   # T-8: the attacker
        if first not in (a, b):
            first = a
        core = [(PARTY, T_CIV, first), (PARTY, T_CIV, b if first == a else a)]
        out.append(_cand(8, T_EVENT, wev, AT_LARGE, heart, wev, X, core, min(200, (w.E - r["since"]) // 5)))
    return out


def k9(w, th):
    out = []
    for o in sorted(w.civs):
        if not live(w, o):
            continue
        V = [r for r in w.relations if r["kind"] == "vassal" and r["until"] is None and r["a_type"] == 3 and
             r["b_type"] == 3 and r["b_id"] == o and live(w, r["a_id"])]
        if not V:
            continue
        q = 0
        for r in V:
            for e in w.of_kind("vassal_rebelled"):
                if w.first(e, "rebel") == r["a_id"] and w.first(e, "overlord") == o and e > r["since_event"]:
                    q = 1
        if not (len(V) >= th["dominion_min_vassals"] or q == 1):
            continue
        X = [e for e in w.named(T_CIV, o) if w.events[e]["kind"] in VASSAL_KINDS]
        # L-B2 (lead ruling; replaces the literal reading T-10): the ruler at E is the bearer when a bearer_corrupted
        # (118) names that figure, or an artifact_corrupted (117) names o as `civilization` with an id above the
        # since_event of that ruler's open `ruled` row.
        ruled = next((r for r in w.relations if r["kind"] == "ruled" and r["a_type"] == 6 and r["b_type"] == 3 and
                      r["b_id"] == o and r["until"] is None), None)
        ruler = ruled["a_id"] if ruled else 0
        bearer = 0
        if ruler:
            by118 = any((6, ruler) in {(t, i) for _s, role, t, i in w.parts.get(e, ()) if role == "figure"}
                        for e in w.of_kind("bearer_corrupted"))
            by117 = any(e > ruled["since_event"] and
                        any(role == "civilization" and i == o for _s, role, _t, i in w.parts.get(e, ()))
                        for e in w.of_kind("artifact_corrupted"))
            bearer = ruler if by118 or by117 else 0
        core = [(THREAT, T_CIV, o)] + ([(BEARER, T_FIGURE, bearer)] if bearer else [])
        core += [(HEIR, T_CIV, r["a_id"]) for r in sorted(V, key=lambda r: (r["since"], r["a_id"]))[:4]]
        B = 80 * min(3, len(V)) + 80 * q + (80 if bearer else 0)
        out.append(_cand(9, T_CIV, o, AT_LARGE, seat_place(w, o), max(r["since_event"] for r in V), X, core, B))
    return out


def k10(w, th):
    out = []
    for f in sorted(w.factions):
        row = w.factions[f]
        if row["kind"] != 1 or not not_ended(w, f) or row["status"] != 2:
            continue
        H = sorted({r["b_id"] for r in w.relations if r["kind"] == "hidden_in" and r["until"] is None and
                    r["a_type"] == 7 and r["a_id"] == f and r["b_type"] == 4 and stands(w, r["b_id"])})
        S = 0
        for s in sorted(w.sites):
            srow = w.sites[s]
            if srow["kind"] == 7 and srow["ended"] is None and \
                    w.kind(srow["origin_event"]) in ("cult_suppressed", "cult_uncovered") and \
                    w.first(srow["origin_event"], "faction") == f:
                S = s
                break
        if not (len(H) >= th["faith_min_towns"] or S):
            continue
        heart = p_site(w, S) if S else p_town(w, min(H, key=lambda u: (-w.towns[u]["population"], u)))
        X = w.named(T_FACTION, f)
        ev = [e for e in X if w.events[e]["kind"] in ("cult_suppressed", "cult_hidden", "cult_uncovered")]
        event = ev[-1] if ev else row["founding_event"]
        evil = evil_god(w, row["god"])
        core = [(THREAT if evil else PARTY, T_FACTION, f), (PATRON, T_GOD, row["god"])]
        sup = [e for e in X if w.events[e]["kind"] == "cult_suppressed"]
        if sup and live(w, w.first(sup[-1], "civilization")):
            core.append((WARDEN, T_CIV, w.first(sup[-1], "civilization")))
        out.append(_cand(10, T_FACTION, f, CONTAINED, heart, event, X, core, (100 if evil else 0) + 60 * min(3, len(H))))
    return out


def k11(w, th):
    out = []
    mark_of = {}
    for k in w.marks:
        if k["event"] and k["event"] not in mark_of:
            mark_of[k["event"]] = k
    for b in w.of_kind("blight"):
        s = w.value(b, "strength")
        if s < th["blight_min_strength"] or b not in mark_of:
            continue
        k = mark_of[b]
        f = w.first(b, "figure")
        core = [(THREAT if alive(w, f) else FALLEN, T_FIGURE, f)] if f else []
        ctl = next((r["civ"] for r in w.control if r["region"] == k["region"] and r["to_year"] is None), 0)
        if live(w, ctl):
            core.append((HEIR, T_CIV, ctl))
        out.append(_cand(11, T_EVENT, b, AT_LARGE if alive(w, f) else UNREDRESSED, p_cell(w, k["region"], k["x"], k["y"]), b,
                         [b] + w.kids.get(b, []), core, 100 * (s - 1)))
    return out


def k12(w):
    G = w.great_first
    if not G or G not in w.structures or w.structures[G]["owner_type"] != 9:
        return []
    s = w.structures[G]["owner_id"]
    row = site_row(w, s)
    if row is None:
        return []
    dg = w.dungeons.get(s)
    cov = set(covered_sites(w, G))
    X = [e for e, site in w.esites if site in cov]
    core = []
    if dg and dg["itype"] in (1, 2, 3):
        core.append((THREAT, T_MONSTER, dg["inh"]))
    if row["founder_civ"]:
        core.append(_realm_role(w, row["founder_civ"], HEIR))
    return [_cand(12, T_STRUCTURE, G, CONTAINED if dg and dg["itype"] else UNREDRESSED, p_site(w, s), row["origin_event"], X,
                  core, 0)]


def k13(w):
    ended = [c for c in sorted(w.civs) if not live(w, c)]
    pool = ended or sorted(w.civs)
    if not pool:
        return []
    c = min(pool, key=lambda c: (w.civs[c]["founded_year"], c))
    row = w.civs[c]
    is_ended = row["ended"] is not None
    core = [(FALLEN if is_ended else HEIR, T_CIV, c), (PEOPLE, T_RACE, row["race"])]
    return [_cand(13, T_CIV, c, UNREDRESSED if is_ended else CONTAINED, seat_place(w, c),
                  row["ending_event"] or row["founding_event"], w.named(T_CIV, c), core, 0)]


def score_terms(w, cand):
    X = cand["X"]
    n_e = len(X)
    n_r = len({i for e in X for _s, _r, t, i in w.parts.get(e, ()) if t == T_CIV})
    xs = set(X)
    ruined = [u for u in sorted(w.towns) if not stands(w, u) and w.towns[u]["ruin_event"] in xs]
    years = [w.events[e]["year"] for e in X]
    span = max(years) - min(years) if years else 0
    return n_e, n_r, ruined, span


def score(w, tun, data, cand):
    n_e, n_r, ruined, span = score_terms(w, cand)
    return (data[cand["kind"]]["base"] + min(tun["events_cap"], tun["events_w"] * n_e) +
            min(tun["realms_cap"], tun["realms_w"] * n_r) + min(tun["ruins_cap"], tun["ruins_w"] * len(ruined)) +
            span * tun["span_cap"] // max(1, w.E) + min(tun["bonus_cap"], cand["B"]))


def order_key(c):
    return (-c["S"], c["kind"], c["st"], c["sid"])


def finish(w, tun, data, raw):
    """4.4 to 4.6, 6: drop what cannot be formed, score, sort in the total order. Returns (candidates, skipped)."""
    out, skipped, seen = [], 0, set()
    for c in raw:
        if not data[c["kind"]]["enabled"]:
            continue
        if (c["kind"], c["st"], c["sid"]) in seen:
            continue
        seen.add((c["kind"], c["st"], c["sid"]))
        c["X"] = [e for e in c["X"] if e in w.events]
        if c["heart"] is None or not c["event"] or c["event"] not in w.events:
            skipped += 1
            continue
        c["S"] = score(w, tun, data, c)
        out.append(c)
    out.sort(key=order_key)
    return out, skipped


def candidates(w, tun, data, relaxed=False):
    """7.1 step 1 (or 7.2 step 2 with relaxed): K1 to K11 in the total order, and the count of drops."""
    th = dict(tun)
    th["rho_min"] = 1
    if relaxed:
        th.update(RELAXED)
    raw = k1_k2(w, th)
    raw = [c for c in raw if c["kind"] == 1] + [c for c in raw if c["kind"] == 2]
    for f in (k3, k4, k5, k6, k7, k8, k9, k10, k11):
        raw += f(w, th)
    return finish(w, tun, data, raw)


# ---------------------------------------------------------------------------
# 8 to 12: composition
# ---------------------------------------------------------------------------

class Matter:
    def __init__(self, cand):
        self.c = cand
        self.actors = []     # dict(role, type, ref, event)
        self.places = []     # dict(role, form, site, settlement, region, x, y, structure, ref_type, ref_id)
        self.events = []     # (event, role)
        self.keys = []       # dict(type, ref, cls, place, holder)
        self.chronicle = 0
        self.ties = {}       # rank 1: great structure -> tie (1 to 5)
        self.great_keyless = 0
        self.keys_short = 0
        self.title = ""
        self.title_fallback = 0
        self.widened = 0
        self.hooks = []      # (hook, tie)

    def actor_set(self, roles=None):
        return {(a["type"], a["ref"]) for a in self.actors if roles is None or a["role"] in roles}

    def counts(self):
        """The five counts of invariant 9: places, regions, actors, keys, events."""
        return (len(self.places), len({p["region"] for p in self.places}), len(self.actors), len(self.keys), len(self.events))

    def rich(self):
        p, r, a, k, e = self.counts()
        return p >= 3 and r >= 2 and a >= 2 and k >= 2 and e >= 3


def exists(w, t, i):
    return i in {T_RACE: w.races, T_GOD: w.gods, T_CIV: w.civs, T_TOWN: w.towns, T_REGION: w.regions, T_FIGURE: w.figures,
                 T_FACTION: w.factions, T_MONSTER: w.monsters, T_ARTIFACT: w.artifacts, T_EVENT: w.events,
                 T_STRUCTURE: w.structures}.get(t, ()) if i else False


def add_actor(w, M, role, t, i):
    if not exists(w, t, i) or (t, i) in M.actor_set():
        return False
    X = set(M.c["X"])
    named = [e for e in w.named(t, i) if e in X]
    M.actors.append(dict(role=role, type=t, ref=i, event=named[-1] if named else M.c["event"]))
    return True


def add_place(w, M, role, p, ref=(0, 0)):
    """9.1: lays the place unless an equal one is there; returns its seq."""
    for k, q in enumerate(M.places):
        if pkey(q) == pkey(p):
            return k + 1
    row = dict(p)
    row["role"] = role
    row["structure"] = covering(w, p["site"]) if p["site"] else (hold_structure(w, p["settlement"]) if p["settlement"] else 0)
    row["ref_type"], row["ref_id"] = ref
    M.places.append(row)
    return len(M.places)


def participants_by_count(w, X, t):
    cnt = {}
    for e in X:
        for i in {i for _s, _r, t2, i in w.parts.get(e, ()) if t2 == t}:
            cnt[i] = cnt.get(i, 0) + 1
    return sorted(cnt, key=lambda i: (-cnt[i], i))


def compose_actors(w, tun, M):
    c = M.c
    for role, t, i in c["core"]:
        add_actor(w, M, role, t, i)
    heart = c["heart"]
    pairs = {(c["st"], c["sid"])}
    if heart["site"]:
        pairs.add((T_SITE, heart["site"]))
    if heart["settlement"]:
        pairs.add((T_TOWN, heart["settlement"]))
    for o in orders(w):
        if sworn_names(w, o, pairs):
            add_actor(w, M, WARDEN, T_FACTION, o)
    n = 0
    for g in participants_by_count(w, c["X"], T_GOD):   # T-11: the cap counts the rows added
        if n < 2 and add_actor(w, M, PATRON, T_GOD, g):
            n += 1
    n = 0
    for r in participants_by_count(w, c["X"], T_CIV):
        if n < tun["witness_max"] and live(w, r) and add_actor(w, M, WITNESS, T_CIV, r):
            n += 1


def stronghold(w, a):
    t, i = a["type"], a["ref"]
    if t == T_CIV:
        return seat_place(w, i) if live(w, i) else None
    if t == T_FACTION:
        f = w.factions[i]
        if f["kind"] == 3:
            return p_site(w, order_place_site(w, i))
        if f["kind"] == 1:
            return p_site(w, f["seat"]) if f["seat"] and site_open(w, f["seat"]) else None
        return None
    if t == T_MONSTER:
        return p_site(w, w.monsters[i]["lair_site"]) if living(w, i) else None
    if t == T_FIGURE:
        return seat_place(w, w.figures[i]["civ"]) if alive(w, i) and live(w, w.figures[i]["civ"]) else None
    return None


def seat_of(w, a):
    t, i = a["type"], a["ref"]
    if t == T_CIV:
        return seat_place(w, i)
    if t == T_FACTION:
        return p_site(w, order_place_site(w, i)) if w.factions[i]["kind"] == 3 else None
    if t == T_FIGURE:
        return p_site(w, resting(w).get(i, 0)) if not alive(w, i) else None
    return None


def compose_places(w, tun, M):
    c = M.c
    heart = c["heart"]
    add_place(w, M, P_HEART, heart)
    u = nearest_town(w, (heart["x"], heart["y"]), heart["settlement"] if heart["form"] == 2 else 0)
    if u:
        add_place(w, M, P_APPROACH, p_town(w, u))
    for a in M.actors:
        if a["role"] in (THREAT, BEARER, PARTY):
            p = stronghold(w, a)
            if p:
                add_place(w, M, P_STRONGHOLD, p, (a["type"], a["ref"]))
    n = 0
    for a in M.actors:
        if a["role"] in (HEIR, WARDEN, FALLEN) and n < tun["seats_max"]:
            p = seat_of(w, a)
            if p:
                before = len(M.places)
                add_place(w, M, P_SEAT, p, (a["type"], a["ref"]))
                n += len(M.places) - before   # T-12: the cap counts the rows laid
    _ne, _nr, ruined, _span = score_terms(w, c)
    n = 0
    for u in sorted(ruined, key=lambda u: (-w.towns[u]["ruin_event"], u)):
        if n >= tun["scars_max"]:
            break
        r = ruin_site_of(w, u)
        before = len(M.places)
        add_place(w, M, P_SCAR, p_site(w, r) if r else p_town(w, u), (T_TOWN, u))
        n += len(M.places) - before


def compose_events(w, tun, M):
    c = M.c
    X, d = c["X"], c["event"]
    if not X:
        M.events = [(d, 4)]
        return
    o, l = X[0], X[-1]
    held = {o, l, d}
    for e in sorted((e for e in X if e not in held), key=lambda e: (-w.events[e]["salience"], e)):
        if len(held) >= tun["events_max"]:
            break
        held.add(e)
    M.events = [(e, 4 if e == d else 3 if e == l else 1 if e == o else 2) for e in sorted(held)]


def item_location(w, t, ref):
    """10.2: (place, holder realm) of an item, or None."""
    if t == T_ARTIFACT:
        got = loc(w, ref)
        if got is None:
            return None
        p, holder = got
    else:
        if t == T_PRIZE:
            row = next(p for p in w.prizes if p["id"] == ref)
            p = p_site(w, row["site"])
        else:
            row = next(r for r in (w.copies if t == T_COPY else w.chronicles) if r["id"] == ref)
            p = p_site(w, row["site"]) if row["site"] else p_town(w, row["settlement"])
        holder = 0
        if p is None:
            return None
    if not holder:
        u = p["settlement"]
        if u and stands(w, u) and live(w, w.towns[u]["owner_civ"]):
            holder = w.towns[u]["owner_civ"]
    return p, holder


def record_of(w, M):
    A = M.actor_set()
    best = None
    for k in w.chronicles:
        if (k["subject_type"], k["subject"]) in A and ((k["kind"] == 1 and k["subject_type"] == T_CIV) or
                                                       (k["kind"] == 2 and k["subject_type"] == T_FACTION)):
            if best is None or (k["from_year"], k["id"]) < (best["from_year"], best["id"]):
                best = k
    return best["id"] if best else 0


def bound_items(w, M):
    A = M.actor_set()
    c = M.c
    out = []
    for a in sorted(w.artifacts):
        if c["st"] == T_ARTIFACT and c["sid"] == a:
            continue
        row = w.artifacts[a]
        refs = {(T_CIV, row["civ"]), (T_GOD, row["god"])}
        if row["maker_kind"] in (1, 2, 3):
            refs.add((T_FIGURE, row["maker"]))
        refs |= {(h["holder_type"], h["holder"]) for h in w.holdings.get(a, ())}
        if {r for r in refs if r[1]} & A:
            out.append((T_ARTIFACT, a))
    for k in w.copies:
        if (T_FIGURE, w.books.get(k["book"], {}).get("author", 0)) in A:
            out.append((T_COPY, k["id"]))
    for k in w.chronicles:
        if (k["subject_type"], k["subject"]) in A and k["id"] != M.chronicle:
            out.append((T_CHRONICLE, k["id"]))
    return [(t, r) for t, r in out if item_location(w, t, r) is not None]


def great_ties_34_5(w, M, x):
    c = M.c
    heart = c["heart"]
    st = w.structures[x]
    s = st["owner_id"] if st["owner_type"] == 9 else 0
    row = site_row(w, s)
    if row is None:
        return 0
    r = w.n * M.tun["great_reach_permille"] // 1000
    if d2((row["x"], row["y"]), (heart["x"], heart["y"])) <= r * r:
        return 3
    ctl = next((q["civ"] for q in w.control if q["region"] == row["region"] and q["to_year"] is None), 0)
    if ctl and (T_CIV, ctl) in M.actor_set((THREAT, BEARER, HEIR, WARDEN, PARTY)):
        return 4
    if row["founder_civ"] and (T_CIV, row["founder_civ"]) in M.actor_set():
        return 5
    if s in w.sites and w.sites[s]["monster"] and (T_MONSTER, w.sites[s]["monster"]) in M.actor_set():
        return 5
    return 0


def findables(w, M, sites=None):
    """10.2: (q, worth, type, ref) of the findable prizes (at the sites given), each item once, not the subject."""
    out, seen = [], set()
    for p in w.prizes:
        if sites is not None and p["site"] not in sites:
            continue
        if p["kind"] == 1:
            item = (T_ARTIFACT, p["ref"])
            if (M.c["st"], M.c["sid"]) == item:
                continue
        elif p["kind"] == 3:
            item = (T_PRIZE, p["id"])
        else:
            continue
        if item in seen or item_location(w, *item) is None:
            continue
        seen.add(item)
        out.append((0 if p["kind"] == 1 else 1, p["worth"], item[0], item[1]))
    return out


def compose_keys_and_great(w, tun, M):
    """10.2 and 11 for rank 1."""
    c = M.c
    M.tun = tun
    heart = c["heart"]
    regions = {heart["region"]}
    holders = set()
    taken = set()
    greats = great_structures(w)
    great_cov = {s for x in greats for s in covered_sites(w, x)}

    def take(item, cls):
        p, holder = item_location(w, *item)
        seq = add_place(w, M, P_KEY, p)
        M.keys.append(dict(type=item[0], ref=item[1], cls=cls, place=seq, holder=holder, site=p["site"]))
        taken.add(item)
        regions.add(p["region"])
        if holder:
            holders.add(holder)

    bound = bound_items(w, M)
    for _ in range(tun["keys_bound_max"]):
        best = None
        for item in bound:
            if item in taken:
                continue
            p, holder = item_location(w, *item)
            k = (1 if p["region"] in regions else 0, 1 if holder and holder in holders else 0,
                 -(1 if p["site"] in great_cov else 0), item[0], item[1])
            if best is None or k < best[0]:
                best = (k, item)
        if best is None:
            break
        take(best[1], 1)
    for x in greats:
        cov = set(covered_sites(w, x))
        if heart["site"] and heart["site"] in cov:
            M.ties[x] = 1
        elif any(k["site"] and k["site"] in cov for k in M.keys):
            M.ties[x] = 2
        else:
            t = great_ties_34_5(w, M, x)
            if t:
                M.ties[x] = t
    for x in greats:
        if M.ties.get(x, 0) not in (3, 4, 5):
            continue
        cov = set(covered_sites(w, x))
        items = findables(w, M, cov) + [(2, 0, T_COPY, k["id"]) for k in w.copies if k["site"] in cov]
        items = [i for i in items if (i[2], i[3]) not in taken]
        if not items:
            M.great_keyless += 1
            continue
        q, worth, t, r = min(items, key=lambda i: (i[0], -i[1], i[2], i[3]))
        take((t, r), 2)
    while len(M.keys) < tun["keys_floor"]:
        best = None
        for _q, worth, t, r in findables(w, M):
            if (t, r) in taken:
                continue
            p, _holder = item_location(w, t, r)
            k = (1 if p["region"] in regions else 0, -worth, t, r)
            if best is None or k < best[0]:
                best = (k, (t, r))
        if best is None:
            M.keys_short = tun["keys_floor"] - len(M.keys)
            break
        take(best[1], 3)


def the_rule(text, name):
    """10.4: a substituted name that starts with `The ` after the title's first byte is written `the `."""
    return "the " + name[4:] if text and name.startswith("The ") else name


def fill(form, names):
    out, used, i = "", [], 0
    for m in re.finditer(r"\{([a-z0-9_]*)\}", form):
        out += form[i:m.start()]
        used.append(m.group(1))
        out += the_rule(out, names.get(m.group(1), ""))
        i = m.end()
    return out + form[i:], used


def title_names(w, M):
    c = M.c
    st, sid = c["st"], c["sid"]
    subject = {T_MONSTER: lambda: w.monsters[sid]["name"], T_ARTIFACT: lambda: w.artifacts[sid]["name"],
               T_CIV: lambda: w.civs[sid]["name"], T_FACTION: lambda: w.factions[sid]["name"],
               T_RACE: lambda: w.races[sid]["plural"]}.get(st, lambda: "")()
    h = c["heart"]
    heart = ""
    if h["site"] and h["site"] in w.sites:
        heart = w.sites[h["site"]]["name"]
    if not heart and h["settlement"] in w.towns:
        heart = w.towns[h["settlement"]]["name"]
    if not heart:
        heart = region_name(w, h["region"])
    realms = [a["ref"] for a in M.actors if a["type"] == T_CIV]
    people = next((w.races[a["ref"]]["plural"] for a in M.actors if a["role"] == PEOPLE and a["type"] == T_RACE), "")
    if not people and realms and w.civs[realms[0]]["race"] in w.races:
        people = w.races[w.civs[realms[0]]["race"]]["plural"]
    god = next((a for a in M.actors if a["role"] == PATRON), None)
    return dict(subject=subject, heart=heart, realm=w.civs[realms[0]]["name"] if realms else "",
                realm2=w.civs[realms[1]]["name"] if len(realms) > 1 else "", people=people,
                god=w.gods[god["ref"]]["name"] if god and god["type"] == T_GOD and god["ref"] in w.gods else "")


def compose_title(w, tun, data, M):
    """10.4, with lead ruling L-B18: the first form of K8 is used only when the war is at least `war_min_years` (the
    shipped threshold) old at E; a younger war takes the next form."""
    names = title_names(w, M)
    young = M.c["kind"] == 8 and w.E - w.events[M.c["sid"]]["year"] < tun["war_min_years"]
    forms = data[M.c["kind"]]["forms"]
    F = len(forms)
    i0 = (M.c["sid"] + 31 * M.c["heart"]["region"]) % F
    for k in range(F):
        if young and (i0 + k) % F == 0:
            continue
        text, used = fill(forms[(i0 + k) % F], names)
        if all(names.get(u, "") for u in used) and len(text.encode()) <= TITLE_MAX:
            M.title = text
            return
    M.title_fallback = 1
    text, _used = fill(FALLBACK_FORM, names)
    b = text.encode()
    while len(b) > TITLE_MAX:
        b = b[:-1]
        while b and (b[-1] & 0xC0) == 0x80:
            b = b[:-1]
        if b and b[-1] >= 0xC0:
            b = b[:-1]
    M.title = b.decode()


def hook_points(w, h):
    """P6-07 2: the sites hook h points at."""
    out = set()
    if h["site"]:
        out.add(h["site"])
    if h["target_type"] == T_SITE:
        out.add(h["target_id"])
    for seq, v in w.hparams.get(h["id"], ()):
        if w.tparams.get(h["template"], {}).get(seq) == T_SITE and v:
            out.add(v)
    if h["target_type"] == T_CHRONICLE:
        k = next((k for k in w.chronicles if k["id"] == h["target_id"]), None)
        if k and k["site"]:
            out.add(k["site"])
    return out


def hook_tie(w, M, h):
    c = M.c
    typed = [(w.tparams.get(h["template"], {}).get(seq, 0), v) for seq, v in w.hparams.get(h["id"], ())]
    typed = [(t, v) for t, v in typed if t and v]
    target = (h["target_type"], h["target_id"])
    subject = (c["st"], c["sid"])
    if target == subject or subject in typed:
        return 1
    if c["st"] == T_STRUCTURE and hook_points(w, h) & set(covered_sites(w, c["sid"])):
        return 1
    core = M.actor_set((THREAT, BEARER, HEIR, WARDEN, PARTY))
    if (h["giver_type"], h["giver_id"]) in core or target in core or core & set(typed):
        return 2
    sites = {p["site"] for p in M.places if p["role"] in (P_HEART, P_KEY) and p["site"]}
    if hook_points(w, h) & sites:
        return 3
    if not h["site"] and h["settlement"] and h["settlement"] == M.places[0]["settlement"]:
        return 3
    return 0


def compose(w, tun, data, cand, rank):
    M = Matter(cand)
    M.tun = tun
    compose_actors(w, tun, M)
    compose_places(w, tun, M)
    compose_events(w, tun, M)
    M.chronicle = record_of(w, M)
    if rank == 1:
        compose_keys_and_great(w, tun, M)
    if M.chronicle:
        got = item_location(w, T_CHRONICLE, M.chronicle)
        if got:
            add_place(w, M, P_RECORD, got[0])
    return M


def widen(w, tun, M):
    """7.2: the widening of a K13 that fails the floor test, and by L-B3 of the first eligible candidate of 7.1 when
    none passes. Actors, places and events only (T-17)."""
    M.widened = 1
    c = M.c["sid"] if M.c["st"] == T_CIV else 0   # L-B3: a regular candidate's subject need not be a realm
    X = set(M.c["X"])

    def short(*names):
        p, r, a, _k, e = M.counts()
        return any({"places": p < 3, "regions": r < 2, "actors": a < 2, "events": e < 3}[n] for n in names)

    for o in sorted(w.civs, key=lambda o: (w.civs[o]["founded_year"], o)):
        if not short("places", "regions", "actors"):
            break
        if o == c:
            continue
        p = seat_place(w, o)
        if p is None or any(pkey(q) == pkey(p) for q in M.places):
            continue
        if not short("places", "actors") and p["region"] in {q["region"] for q in M.places}:
            continue
        add_actor(w, M, WITNESS if live(w, o) else FALLEN, T_CIV, o)
        add_place(w, M, P_SEAT, p, (T_CIV, o))
    for R in sorted(w.regions):
        if not short("places", "regions"):
            break
        if R in {q["region"] for q in M.places}:
            continue
        add_place(w, M, P_SEAT, p_region(w, R))
    stored = {e for e, _r in M.events}
    race_events = list(w.named(T_RACE, w.civs[c]["race"])) if c else []   # L-B3: no realm subject, no race step
    for e in race_events + sorted(w.events):
        if len(stored) >= 3:
            break
        if e not in stored and e in w.events:
            stored.add(e)
            M.events.append((e, 2))
    M.events.sort()
    del X


class Result:
    def __init__(self):
        self.matters = []        # Matter, rank order
        self.floor = 0
        self.candidates = 0
        self.skipped = 0
        self.margin = 0
        self.dungeons = []       # (structure, matter, tie)
        self.cands = []          # the candidates of 7.1 step 1


def derive(w, tun, data):
    """3: the stage. Returns a Result (no matter when the stage is disabled or the world has no realm)."""
    res = Result()
    if not tun["enabled"]:
        return res
    cands, res.skipped = candidates(w, tun, data)
    res.cands = cands
    res.candidates = len(cands)
    great = None
    eligible = [c for c in cands if c["S"] >= tun["worthy_score"] and (tun["allow_unredressed"] or c["state"] != UNREDRESSED)]
    if eligible:
        # L-B3 (lead ruling): walk the eligible set in the total order and take the first candidate that passes the
        # floor test; when none passes, take the first and widen it (matter.widened 1, matter.floor 0).
        for c in eligible:
            M = compose(w, tun, data, c, 1)
            if M.rich():
                great = M
                break
        if great is None:
            great = compose(w, tun, data, eligible[0], 1)
            widen(w, tun, great)
    else:
        def walk(pool):
            for c in pool:
                M = compose(w, tun, data, c, 1)
                if M.rich():
                    return M
            return None
        great = walk(cands)
        res.floor = 1
        if great is None:
            relaxed, _sk = candidates(w, tun, data, relaxed=True)
            great = walk(relaxed)
            res.floor = 2
        if great is None:
            great = walk(finish(w, tun, data, k12(w))[0])
            res.floor = 3
        if great is None:
            last = finish(w, tun, data, k13(w))[0]
            res.floor = 4
            if last:
                great = compose(w, tun, data, last[0], 1)
                if not great.rich():
                    widen(w, tun, great)
        if great is None:
            res.floor = 0
            return res
    res.matters.append(great)
    if res.floor in (0, 1):
        i = next(k for k, c in enumerate(cands) if c is great.c)
        res.margin = great.c["S"] - cands[i + 1]["S"] if i + 1 < len(cands) else 0

    def core_set(c):
        return {(c["st"], c["sid"])} | {(t, i) for role, t, i in c["core"] if role in (THREAT, BEARER, HEIR) and exists(w, t, i)}

    taken = [great.c]
    for q in cands:
        if len(taken) - 1 >= tun["lesser_max"]:
            break
        if q["S"] < tun["lesser_min_score"] or any(q["kind"] == t["kind"] for t in taken):
            continue
        if any(core_set(q) & core_set(t) for t in taken) or any(pkey(q["heart"]) == pkey(t["heart"]) for t in taken):
            continue
        taken.append(q)
        res.matters.append(compose(w, tun, data, q, len(taken)))
    for M in res.matters:
        M.hooks = [(h["id"], t) for h in w.hooks for t in [hook_tie(w, M, h)] if t]
        compose_title(w, tun, data, M)
    for x in great_structures(w):
        if x in great.ties:
            res.dungeons.append((x, 1, great.ties[x]))
            continue
        cov = set(covered_sites(w, x))
        rank = next((k + 1 for k, M in enumerate(res.matters) if k and M.c["heart"]["site"] and M.c["heart"]["site"] in cov), 0)
        res.dungeons.append((x, rank, 1 if rank else 0))
    return res


# ---------------------------------------------------------------------------
# 14.2, 14.3: rows and meta
# ---------------------------------------------------------------------------

def kind_rows(data):
    return [(n, key, data[n]["label"], data[n]["base"], data[n]["enabled"], fo, "|".join(data[n]["forms"]))
            for n, key, fo, _b, _l, _f in KINDS]


def tables_of(w, res, data):
    t = {name: [] for name in TABLES}
    t["matter_kind"] = kind_rows(data)
    for k, M in enumerate(res.matters):
        mid = k + 1
        c = M.c
        t["matter"].append((mid, c["kind"], c["state"], res.floor if mid == 1 else 0, c["S"], c["st"], c["sid"], M.title,
                            w.events[c["event"]]["year"], c["event"], c["X"][0] if c["X"] else c["event"], M.chronicle))
        for s, p in enumerate(M.places):
            t["matter_place"].append((mid, s + 1, p["role"], p["form"], p["site"], p["settlement"], p["region"], p["x"],
                                      p["y"], p["structure"], p["ref_type"], p["ref_id"]))
        for s, a in enumerate(M.actors):
            t["matter_actor"].append((mid, s + 1, a["role"], a["type"], a["ref"], a["event"]))
        for e, role in M.events:
            t["matter_event"].append((mid, e, role))
        for s, key in enumerate(M.keys):
            t["matter_key"].append((mid, s + 1, key["type"], key["ref"], key["cls"], key["place"], key["holder"]))
        for h, tie in M.hooks:
            t["matter_hook"].append((mid, h, tie))
    t["matter_dungeon"] = list(res.dungeons)
    return t


def counts_of(res):
    g = res.matters[0] if res.matters else None
    return dict(candidates=res.candidates, floor=res.floor, great_free=sum(1 for d in res.dungeons if d[1] == 0),
                great_keyless=g.great_keyless if g else 0, great_tied=sum(1 for d in res.dungeons if d[1] == 1),
                hooks=len(g.hooks) if g else 0, keys_short=g.keys_short if g else 0, kind=g.c["kind"] if g else 0,
                lesser=max(0, len(res.matters) - 1), margin=res.margin, score=g.c["S"] if g else 0, skipped=res.skipped,
                thin=0 if g is None or g.rich() else 1, title_fallback=sum(M.title_fallback for M in res.matters),
                widened=g.widened if g else 0)


def meta_of(tun, res):
    m = {"matter." + n: str(tun[n]) for n in FIELD_NAMES}
    m.update({"matter." + k: str(v) for k, v in counts_of(res).items()})
    return m


def tuning_from_meta(meta):
    return {n: int(meta["matter." + n]) for n in FIELD_NAMES}


def data_from_rows(rows):
    return {r[0]: dict(label=r[2], base=r[3], enabled=r[4], forms=r[6].split("|")) for r in rows}


# ---------------------------------------------------------------------------
# 13.1: the data kind's checks
# ---------------------------------------------------------------------------

def form_problem(i, f, last):
    if "|" in f:
        return "forms[%d] holds '|'" % i
    depth, names, cur = 0, [], ""
    for ch in f:
        if ch == "{":
            if depth:
                return "forms[%d]: unbalanced braces" % i
            depth, cur = 1, ""
        elif ch == "}":
            if not depth:
                return "forms[%d]: unbalanced braces" % i
            depth = 0
            names.append(cur)
        elif depth:
            cur += ch
    if depth:
        return "forms[%d]: unbalanced braces" % i
    for nm in names:
        if nm not in PLACEHOLDERS:
            return "forms[%d]: unknown placeholder '%s'" % (i, nm)
    if last and any(nm != "heart" for nm in names):
        return "the last form may use only {heart}"
    return None


def kind_data_problems(defs):
    """13.1 `matter_catalogue`: defs = {key: dict(number, label, base, enabled, forms)}; messages in key order, then the
    missing kinds in number order (T-19)."""
    out = []
    for key in sorted(defs):
        d = defs[key]
        pre = "matter %s: " % key
        if key not in KIND_NUM:
            out.append(pre + "unknown kind")
            continue
        if d["number"] != KIND_NUM[key]:
            out.append(pre + "number %d differs from the compiled number %d" % (d["number"], KIND_NUM[key]))
            continue
        if KIND_NUM[key] >= 12 and d["enabled"] == 0:
            out.append(pre + "a floor kind cannot be disabled")
            continue
        for i, f in enumerate(d["forms"]):
            p = form_problem(i, f, i == len(d["forms"]) - 1)
            if p:
                out.append(pre + p)
                break
    for n, key, _fo, _b, _l, _f in KINDS:
        if key not in defs:
            out.append("matter %s: kind %s has no data" % (key, key))
    return out


def read_kind_files(root):
    defs = {}
    d = os.path.join(root, "matters")
    for name in sorted(os.listdir(d)):
        if not name.endswith(".toml"):
            continue
        with open(os.path.join(d, name), "rb") as f:
            for key, rec in tomllib.load(f)["matter"].items():
                defs[key] = rec
    return defs


def read_tuning_file(path):
    with open(path, "rb") as f:
        rec = tomllib.load(f)["derive"]["matter"]
    t = shipped_tuning()
    t.update(rec)
    return t


# ---------------------------------------------------------------------------
# 17: the report block and the dossier's skeleton
# ---------------------------------------------------------------------------

def block_lines(tables, meta):
    g = lambda k: meta["matter." + k]   # noqa: E731
    m1 = tables["matter"][0] if tables["matter"] else None
    places = [r for r in tables["matter_place"] if r[0] == 1]
    actors = [r for r in tables["matter_actor"] if r[0] == 1]
    events = [r for r in tables["matter_event"] if r[0] == 1]
    keys = [r for r in tables["matter_key"] if r[0] == 1]
    hooks = [r for r in tables["matter_hook"] if r[0] == 1]
    slash = lambda xs: "/".join(str(x) for x in xs)   # noqa: E731
    # [integration] An empty value is printed `<key> =` with no trailing space (P0-04 7, P3-07 6; replaces T-18's
    # second half): the lines are stripped on the right.
    return [l.rstrip(" ") for l in [
        "[great_matter]",
        "kind = " + (KIND_KEY[m1[1]] if m1 else "none"),
        "title = " + (m1[7] if m1 else ""),
        "state = " + (STATE_WORDS[m1[2]] if m1 else ""),
        "floor = " + g("floor"),
        "score = " + (str(m1[4]) if m1 else "0"),
        "margin = " + g("margin"),
        "candidates = " + g("candidates"),
        "subject = " + ("%d/%d" % (m1[5], m1[6]) if m1 else "0/0"),
        "places = %d/%d" % (len(places), len({r[6] for r in places})),
        "places_by_role = " + slash(sum(1 for r in places if r[2] == k) for k in range(1, 8)),
        "actors = %d" % len(actors),
        "actors_by_role = " + slash(sum(1 for r in actors if r[2] == k) for k in range(1, 10)),
        "realms = %d" % len({r[4] for r in actors if r[3] == T_CIV}),
        "events = %d" % len(events),
        "keys = %d" % len(keys),
        "keys_by_class = " + slash(sum(1 for r in keys if r[4] == k) for k in range(1, 4)),
        "key_holders = %d" % len({r[6] for r in keys if r[6]}),
        "keys_short = " + g("keys_short"),
        "great = %s/%s" % (g("great_tied"), g("great_free")),
        "great_ties = " + ",".join("%d:%d:%d" % r for r in tables["matter_dungeon"]),
        "hooks = " + g("hooks"),
        "hooks_by_tie = " + slash(sum(1 for r in hooks if r[2] == k) for k in range(1, 4)),
        "lesser = %d" % max(0, len(tables["matter"]) - 1),
        "lesser_kinds = " + ",".join(KIND_KEY[r[1]] for r in tables["matter"][1:]),
        "thin = " + g("thin"),
        "widened = " + g("widened"),
    ]]


def dossier_skeleton(tables):
    """17 `report --matter` without the texts the reference cannot render (T-21): per matter the heading, the line of
    label, state and score, and each block's header with its number of rows."""
    data = data_from_rows(tables["matter_kind"])
    out = []
    for m in tables["matter"]:
        mid = m[0]
        out.append(("great matter: %s" % m[7]) if mid == 1 else ("lesser matter %d: %s" % (mid, m[7])))
        out.append("%s; %s; score %d%s" % (data[m[1]]["label"], STATE_WORDS[m[2]], m[4], "; floor %d" % m[3] if m[3] else ""))
        out.append("actors: %d" % sum(1 for r in tables["matter_actor"] if r[0] == mid))
        out.append("places: %d" % sum(1 for r in tables["matter_place"] if r[0] == mid))
        out.append("events: %d" % sum(1 for r in tables["matter_event"] if r[0] == mid))
        if mid == 1:
            out.append("keys: %d" % len(tables["matter_key"]))
            out.append("great dungeons: %d" % len(tables["matter_dungeon"]))
        out.append("hooks: %d" % sum(1 for r in tables["matter_hook"] if r[0] == mid))
    return out


def skeleton_of_text(text):
    """The same skeleton read from the CLI's dossier: a block header is a line ending in ':' at column 0, its rows the
    indented lines after it."""
    out, n, head = [], 0, None
    for line in text.split("\n") + [""]:
        if line.startswith((" ", "\t")) and line.strip():
            n += 1
            continue
        if head is not None:
            out.append("%s %d" % (head, n))
            head = None
        if not line.strip():
            continue
        if line.endswith(":") and line[:-1] in ("actors", "places", "events", "keys", "great dungeons", "hooks"):
            head, n = line, 0
        else:
            out.append(line)
    return out


def report_block(text, name="great_matter"):
    out, on = [], False
    for l in text.split("\n"):
        if l == "[%s]" % name:
            on = True
        elif on and (not l or l[0] == "["):
            break
        if on:
            out.append(l)
    return out


# ---------------------------------------------------------------------------
# 15: the reader checks
# ---------------------------------------------------------------------------

def canonical(v):
    return isinstance(v, str) and re.fullmatch(r"0|-?[1-9][0-9]*", v) is not None


def reader_problem(w):
    """15: the first error of MatterIndex::load on world w (w.stored holds the eight tables), or ''."""
    st = w.stored or {}
    for t in TABLES:
        st.setdefault(t, [])
    if not w.ran():
        return "matter: rows in a world without the stage" if any(st[t] for t in TABLES) else ""
    # GM1
    for key in META_KEYS:
        v = w.meta.get(key)
        name = key[7:]
        ok = canonical(v)
        if ok:
            lo, hi = next(((f[1], f[2]) for f in FIELDS if f[0] == name), COUNT_RANGES.get(name, (0, 2 ** 62)))
            ok = lo <= int(v) <= hi
        if not ok:
            return "meta: %s is missing or not valid" % key
    tun = tuning_from_meta(w.meta)
    # GM2
    rows = st["matter_kind"]
    for i, (n, key, fo, _b, _l, _f) in enumerate(KINDS):
        r = rows[i] if i < len(rows) else None
        bad = r is None or r[0] != n or r[1] != key or r[5] != fo or not (1 <= len(r[2].encode()) <= 48) or \
            not all(32 <= ord(ch) < 127 for ch in r[2]) or not (0 <= r[3] <= 5000) or r[4] not in (0, 1) or \
            (fo and r[4] == 0)
        if not bad:
            forms = r[6].split("|")
            bad = not (1 <= len(forms) <= 8) or any(not (1 <= len(f.encode()) <= 96) for f in forms) or \
                any(form_problem(j, f, j == len(forms) - 1) for j, f in enumerate(forms))
        if bad:
            return "matter_kind: k%d does not match the catalogue" % (r[0] if r is not None and i < len(rows) else n)
    if len(rows) > KIND_COUNT:
        return "matter_kind: k%d does not match the catalogue" % rows[KIND_COUNT][0]
    data = data_from_rows(rows)
    # GM3
    ms = st["matter"]
    for i, m in enumerate(ms):
        if m[0] != i + 1 or not (1 <= m[1] <= 13) or not (1 <= m[2] <= 3) or not (0 <= m[3] <= 4) or (i and m[3]) or \
                m[5] not in SUBJECT_TYPES:
            return "matter: m%d is out of place" % m[0]
    ids = {m[0] for m in ms}
    codes = {"matter_place": lambda r: 1 <= r[2] <= 7 and 1 <= r[3] <= 4,
             "matter_actor": lambda r: 1 <= r[2] <= 9 and r[3] in ACTOR_TYPES,
             "matter_key": lambda r: r[2] in KEY_TYPES and 1 <= r[4] <= 3 and r[0] == 1}
    for t in ("matter_place", "matter_actor", "matter_key"):
        last = {}
        for r in st[t]:
            if r[0] not in ids or r[1] != last.get(r[0], 0) + 1 or not codes[t](r):
                return "%s: m%d is out of place" % (t, r[0])
            last[r[0]] = r[1]
        if t == "matter_place":
            for m in ms:
                first = next((r for r in st[t] if r[0] == m[0]), None)
                if first is None or first[2] != 1:
                    return "matter_place: m%d is out of place" % m[0]
    for r in st["matter_event"]:
        if r[0] not in ids or not (1 <= r[2] <= 4):
            return "matter_event: m%d is out of place" % r[0]
    for m in ms:
        if not any(r[0] == m[0] for r in st["matter_event"]):
            return "matter_event: m%d is out of place" % m[0]
    for r in st["matter_dungeon"]:
        if not ((r[1] == 0 and r[2] == 0) or (r[1] == 1 and 1 <= r[2] <= 5) or (r[1] in ids and r[1] >= 2 and r[2] == 1)):
            return "matter_dungeon: m%d is out of place" % r[1]
    for r in st["matter_hook"]:
        if r[0] not in ids or not (1 <= r[2] <= 3):
            return "matter_hook: m%d is out of place" % r[0]
    # GM4
    chron = {k["id"] for k in w.chronicles}
    for m in ms:
        if not exists(w, m[5], m[6]):
            return "matter: m%d names a missing subject" % m[0]
        for col, v in (("event", m[9]), ("origin_event", m[10])):
            if v not in w.events:
                return "matter: m%d names a missing %s" % (m[0], col)
        if m[11] and m[11] not in chron:
            return "matter: m%d names a missing chronicle" % m[0]
    for r in st["matter_place"]:
        _m, _s, _role, form, site, town, region, x, y, struct = r[:10]
        want = {1: p_site(w, site), 2: p_town(w, town), 3: p_region(w, region), 4: p_cell(w, region, x, y)}[form]
        if form == 1 and want is None:
            return "matter_place: m%d names a missing site" % r[0]
        if town and town not in w.towns:
            return "matter_place: m%d names a missing settlement" % r[0]
        if region not in w.regions:
            return "matter_place: m%d names a missing region" % r[0]
        if struct and struct not in w.structures:
            return "matter_place: m%d names a missing structure" % r[0]
        if want is None or (site, town, region, x, y) != (want["site"], want["settlement"], want["region"], want["x"], want["y"]):
            return "matter_place: m%d names a missing %s" % (r[0], {1: "site", 2: "settlement", 3: "region", 4: "region"}[form])
    for r in st["matter_actor"]:
        if not exists(w, r[3], r[4]):
            return "matter_actor: m%d names a missing ref" % r[0]
        if r[5] not in w.events:
            return "matter_actor: m%d names a missing event" % r[0]
    for r in st["matter_event"]:
        if r[1] not in w.events:
            return "matter_event: m%d names a missing event" % r[0]
    nplaces = {}
    for r in st["matter_place"]:
        nplaces[r[0]] = r[1]
    for r in st["matter_key"]:
        have = {T_ARTIFACT: set(w.artifacts), T_CHRONICLE: chron, T_PRIZE: {p["id"] for p in w.prizes},
                T_COPY: {k["id"] for k in w.copies}}[r[2]]
        if r[3] not in have:
            return "matter_key: m%d names a missing ref" % r[0]
        if not (1 <= r[5] <= nplaces.get(r[0], 0)):
            return "matter_key: m%d names a missing place" % r[0]
    greats = great_structures(w)
    stored_x = [r[0] for r in st["matter_dungeon"]]
    # [integration] 13.2: with `enabled` 0 the stage writes matter_kind only, so no great structure has a row
    stage_on = w.meta.get("matter.enabled") != "0"
    # lead ruling L-B9: the spec's single form `m<matter>`; a great structure without a row has no matter, so m0
    matter_of_x = {r[0]: r[1] for r in st["matter_dungeon"]}
    for x in sorted(set(stored_x) | set(greats)):
        if x not in greats or (stage_on and x not in stored_x):
            return "matter_dungeon: m%d names a missing structure" % matter_of_x.get(x, 0)
    hook_ids = {h["id"] for h in w.hooks}
    for r in st["matter_hook"]:
        if r[1] not in hook_ids:
            return "matter_hook: m%d names a missing hook" % r[0]
    # GM5
    shipped_c, _sk = candidates(w, tun, data)
    relaxed_c = None
    for m in ms:
        if m[1] == 12:
            pool = finish(w, tun, data, k12(w))[0]
        elif m[1] == 13:
            pool = finish(w, tun, data, k13(w))[0]
        elif m[0] == 1 and m[3] == 2:
            if relaxed_c is None:
                relaxed_c = candidates(w, tun, data, relaxed=True)[0]
            pool = relaxed_c
        else:
            pool = shipped_c
        if not any((c["kind"], c["st"], c["sid"]) == (m[1], m[5], m[6]) for c in pool):
            return "matter: m%d does not hold at E" % m[0]
    # GM6
    res = derive(w, tun, data)
    if ms and (not res.matters or res.floor != ms[0][3]):
        return "matter: m1 has floor %d" % ms[0][3]
    for m in ms[1:]:
        if m[1] >= 12:
            return "matter: m%d has floor %d" % (m[0], m[3])
    # GM7
    want = tables_of(w, res, data)
    for t in ("matter", "matter_place", "matter_actor", "matter_event", "matter_key", "matter_dungeon", "matter_hook"):
        a, b = st[t], want[t]
        for i in range(max(len(a), len(b))):
            if i >= len(a) or i >= len(b) or tuple(a[i]) != tuple(b[i]):
                r = a[i] if i < len(a) else b[i]
                if i < len(a) and i < len(b):
                    r = min(a[i], b[i], key=lambda q: q[:2])
                if t == "matter_dungeon":
                    return "matter_dungeon: rows disagree at x%d" % r[0]
                return "%s: rows disagree at m%d" % (t, r[0])
    # GM8
    cm = counts_of(res)
    for k in COUNT_KEYS:
        if int(w.meta["matter." + k]) != cm[k]:
            return "meta: matter.%s is %s and does not fit the matters" % (k, w.meta["matter." + k])
    return ""


# ---------------------------------------------------------------------------
# 19: the invariants, by a scan of the result rows (not by the rules that built them)
# ---------------------------------------------------------------------------

def invariants(w, tun, data, tables, meta, cands=None):
    out = []
    bad = out.append
    ms = tables["matter"]
    of = lambda t, mid: [r for r in tables[t] if r[0] == mid]   # noqa: E731
    if w.civs and not (ms and ms[0][0] == 1):
        bad("2: no great matter")
    if [m[0] for m in ms] != list(range(1, len(ms) + 1)):
        bad("2: matter ids")
    if not ms:
        return out
    if cands is None:
        cands = candidates(w, tun, data)[0]
    m1 = ms[0]
    floor = m1[3]
    elig = [c for c in cands if c["S"] >= tun["worthy_score"] and (tun["allow_unredressed"] or c["state"] != UNREDRESSED)]
    if (floor > 0) != (not elig):
        bad("4: floor %d with %d eligible candidates" % (floor, len(elig)))
    if floor == 0:
        # L-B3: the great matter is the first eligible candidate that passes the floor test, or the first of all,
        # widened, when none passes.
        me = (-m1[4], m1[1], m1[5], m1[6])
        if not any(order_key(c) == me for c in elig):
            bad("4: the great matter is not an eligible candidate")
        else:
            before = [c for c in elig if order_key(c) < me]
            if meta["matter.widened"] == "1":
                if before or any(compose(w, tun, data, c, 1).rich() for c in elig):
                    bad("4: widened although a candidate passes the floor test, or not the first eligible candidate")
            elif any(compose(w, tun, data, c, 1).rich() for c in before):
                bad("4: an eligible candidate that passes the floor test precedes the great matter")
    if len(ms) - 1 > tun["lesser_max"]:
        bad("5: more lesser matters than lesser_max")
    kinds = [m[1] for m in ms]
    if len(set(kinds)) != len(kinds) or any(k >= 12 for k in kinds[1:]):
        bad("5: kinds of the lesser matters")
    hearts = []
    for m in ms:
        mid = m[0]
        places, actors, events, keys = of("matter_place", mid), of("matter_actor", mid), of("matter_event", mid), of("matter_key", mid)
        if not places or places[0][2] != 1:
            bad("6: m%d place 1 is not the heart" % mid)
            continue
        pk = [pkey(dict(form=p[3], site=p[4], settlement=p[5], region=p[6], x=p[7], y=p[8])) for p in places]
        hearts.append(pk[0])
        if len(set(pk)) != len(pk):
            bad("6: m%d has two equal places" % mid)
        if len({(a[3], a[4]) for a in actors}) != len(actors):
            bad("6: m%d has an entity twice among its actors" % mid)
        if [e[1] for e in events] != sorted({e[1] for e in events}) or len(events) > tun["events_max"] + (3 if meta["matter.widened"] == "1" else 0):
            bad("6: m%d events" % mid)
        if m[9] not in {e[1] for e in events}:
            bad("6: m%d defining event is not stored" % mid)
        for k in keys:
            if not (1 <= k[5] <= len(places)):
                bad("6: m%d key %d has no place" % (mid, k[1]))
            elif places[k[5] - 1][2] == P_RECORD:   # role 4, or an earlier row the place equalled (9.1); never the record
                bad("6: m%d key %d place role" % (mid, k[1]))
        if mid > 1 and keys:
            bad("7: keys on a lesser matter")
        for p in places:   # GM4 by scan: the cell is the entity's
            want = {1: p_site(w, p[4]), 2: p_town(w, p[5]), 3: p_region(w, p[6]), 4: p_cell(w, p[6], p[7], p[8])}[p[3]]
            if want is None or (p[4], p[5], p[6], p[7], p[8]) != (want["site"], want["settlement"], want["region"], want["x"], want["y"]):
                bad("3: m%d place %d does not resolve" % (mid, p[1]))
        for a in actors:
            if not exists(w, a[3], a[4]):
                bad("3: m%d actor %d does not resolve" % (mid, a[1]))
        if not exists(w, m[5], m[6]):
            bad("3: m%d subject does not resolve" % mid)
    if len(set(hearts)) != len(hearts):
        bad("5: two matters share a heart")
    keys = of("matter_key", 1)
    short = int(meta["matter.keys_short"])
    if len(keys) < tun["keys_floor"] and short == 0:
        bad("7: fewer keys than keys_floor with keys_short 0")
    if len({(k[2], k[3]) for k in keys}) != len(keys):
        bad("7: an item is a key twice")
    if (m1[5], m1[6]) in {(k[2], k[3]) for k in keys}:
        bad("7: the subject artifact is a key")
    n12 = sum(1 for k in keys if k[4] in (1, 2))
    if any(k[4] == 3 for k in keys) and n12 >= tun["keys_floor"]:
        bad("7: a floor key beside enough bound and great keys")
    if [k[4] for k in keys] != sorted(k[4] for k in keys):
        bad("7: keys are not in the order taken (classes 1, 2, 3)")
    greats = great_structures(w)
    if [r[0] for r in tables["matter_dungeon"]] != greats:
        bad("8: matter_dungeon is not one row per great structure")
    heart_sites = {m[0]: of("matter_place", m[0])[0][4] for m in ms if of("matter_place", m[0])}
    for x, rank, tie in tables["matter_dungeon"]:
        cov = set(covered_sites(w, x))
        if rank >= 2 and (tie != 1 or heart_sites.get(rank, 0) not in cov or not heart_sites.get(rank, 0)):
            bad("8: x%d is not at the heart of m%d" % (x, rank))
        if rank == 1 and tie == 1 and heart_sites.get(1, 0) not in cov:
            bad("8: x%d tie 1 without the heart" % x)
        if rank != 1 and heart_sites.get(1, 0) and heart_sites[1] in cov:
            bad("8: x%d covers the heart and is not tied" % x)
        if rank == 0 and any(h and h in cov for r, h in heart_sites.items() if r >= 2):
            bad("8: x%d is free at a lesser heart" % x)
        if rank == 1 and tie == 3 or rank != 1:
            s = w.structures[x]["owner_id"]
            row = site_row(w, s)
            hp = of("matter_place", 1)[0]
            r = w.n * tun["great_reach_permille"] // 1000
            near = row is not None and d2((row["x"], row["y"]), (hp[7], hp[8])) <= r * r
            if rank == 1 and not near:
                bad("8: x%d tie 3 out of reach" % x)
            if rank != 1 and near:
                bad("8: x%d is within reach and not tied" % x)
    p, r, a, k, e = (len(of("matter_place", 1)), len({q[6] for q in of("matter_place", 1)}), len(of("matter_actor", 1)),
                     len(keys), len(of("matter_event", 1)))
    rich = p >= 3 and r >= 2 and a >= 2 and k >= 2 and e >= 3
    if (meta["matter.thin"] == "1") == rich:
        bad("9: matter.thin %s with counts %d/%d/%d/%d/%d" % (meta["matter.thin"], p, r, a, k, e))
    if floor in (1, 2, 3) and not rich:
        bad("9: floor %d below the richness floor" % floor)
    if meta["matter.widened"] == "1" and floor not in (0, 4):   # L-B3: also the widened regular choice
        bad("9: widened without floor 0 or 4")
    if floor == 0 and not rich and meta["matter.widened"] != "1":
        bad("9: a regular choice below the richness floor that was not widened (L-B3)")
    hook_by = {h["id"]: h for h in w.hooks}
    for mid, h, tie in tables["matter_hook"]:
        M = _matter_from_rows(tables, mid)
        if hook_tie(w, M, hook_by[h]) != tie:
            bad("10: m%d hook %d tie %d" % (mid, h, tie))
    for m in ms:
        M = _matter_from_rows(tables, m[0])
        linked = {h for mid, h, _t in tables["matter_hook"] if mid == m[0]}
        for h in w.hooks:
            if h["id"] not in linked and hook_tie(w, M, h):
                bad("10: m%d hook %d is not linked" % (m[0], h["id"]))
    return out


def _matter_from_rows(tables, mid):
    m = next(r for r in tables["matter"] if r[0] == mid)
    M = Matter(dict(kind=m[1], st=m[5], sid=m[6]))
    M.actors = [dict(role=r[2], type=r[3], ref=r[4]) for r in tables["matter_actor"] if r[0] == mid]
    M.places = [dict(role=r[2], site=r[4], settlement=r[5]) for r in tables["matter_place"] if r[0] == mid]
    return M


# ---------------------------------------------------------------------------
# Grids: hand-made worlds (worldgen/tests/data/matter/grids.txt)
# ---------------------------------------------------------------------------

# the event kinds a grid may use: key -> (id, roles "name:type,...", values), from the compiled catalogue at 0.61.0
GRID_KINDS = {
    "civ_founded": (2, "civilization:3,race:1", ""),
    "civ_ended": (18, "civilization:3", ""),
    "civ_conquered": (30, "civilization:3,conqueror:3", ""),
    "settlement_founded": (3, "settlement:4,founder:3", "population"),
    "settlement_abandoned": (16, "settlement:4,civilization:3", "survivors"),
    "sacked": (25, "attacker:3,defender:3", "dead,survivors"),
    "settlement_overrun": (49, "monster:8,civilization:3,lair:9", "survivors"),
    "battle": (22, "winner:3,loser:3,order:7", "winner_dead,loser_dead,ordered,landing,gate"),
    "deep_woken": (94, "monster:8,civilization:3,site:9,lair:9", "depth,telling"),
    "deep_sealed": (95, "civilization:3,monster:8,site:9,lair:9", "telling"),
    "hold_lost": (96, "monster:8,civilization:3,lair:9,site:9", "dead,survivors,telling"),
    "warren_sealed": (99, "civilization:3,monster:8,lair:9", "telling"),
    "artifact_made": (111, "artifact:10,civilization:3,maker:6,god:2,maker_realm:3,site:9", "maker_kind,deep,gift"),
    "artifact_hoarded": (114, "artifact:10,monster:8,civilization:3,figure:6", "how"),
    "artifact_lost": (113, "artifact:10,civilization:3,figure:6", ""),
    "artifact_corrupted": (117, "artifact:10,civilization:3,god:2", "temper,deed"),
    "bearer_corrupted": (118, "artifact:10,figure:6,civilization:3,god:2", "role"),
    "artifact_cast_out": (119, "artifact:10,civilization:3,god:2,figure:6", "role"),
    "monster_appeared": (44, "monster:8,lair:9", "floor"),
    "monster_raid": (48, "monster:8,civilization:3", "dead,plunder,curse"),
    "monster_slain": (50, "monster:8,slayer:3", "hunters"),
    "hero_slain": (89, "figure:6,civilization:3,monster:8", ""),
    "monster_driven_off": (51, "monster:8,civilization:3", "maimed,moved"),
    "people_expelled": (62, "settlement:4,civilization:3,race:1", "people,standing,years,turned"),
    "war_declared": (21, "attacker:3,defender:3", ""),
    "vassal_submitted": (121, "vassal:3,overlord:3", "how,telling"),
    "vassal_tribute": (122, "payer:3,payee:3", "people,periods,forfeit,telling"),
    "vassal_joined_war": (123, "vassal:3,overlord:3,enemy:3", "side,telling"),
    "vassal_refused": (124, "vassal:3,overlord:3,enemy:3", "motive,counted"),
    "vassal_rebelled": (125, "rebel:3,overlord:3", "motive,telling"),
    "vassal_freed": (126, "vassal:3,overlord:3", "how,telling"),
    "vassal_absorbed": (127, "vassal:3,overlord:3", "years,telling"),
    "overlord_defended": (128, "overlord:3,vassal:3,enemy:3", "telling"),
    "cult_founded": (105, "faction:7,god:2,civilization:3,founder:6,site:9", "telling"),
    "cult_suppressed": (108, "faction:7,god:2,civilization:3,sanctum:9", "hidden"),
    "cult_hidden": (129, "faction:7,god:2,civilization:3,settlement:4", "telling"),
    "cult_uncovered": (131, "faction:7,god:2,civilization:3,settlement:4,site:9", "telling,refuge"),
    "blight": (92, "figure:6,civilization:3,site:9", "dead,strength"),
    "divine_monster": (103, "actor:2,monster:8,civilization:3,lair:9", "telling,divine_script"),
    "order_founded": (136, "order:7,founder:6,civilization:3,site:9,god:2,guarded:9,artifact:10,foe:3,monster:8",
                      "charge,fit,record,telling,war"),
    "order_seat_lost": (138, "order:7,civilization:3,former:9,site:9,taker:3", "how,outcome,telling,ruin"),
}


class Grid:
    def __init__(self, name):
        self.name = name
        self.recs = []       # (head, [(k, v)])
        self.tuning = shipped_tuning()
        self.data = shipped_kind_data()
        self.end = 1000
        self.size = 1000
        self.expects = []
        self.comment = ""


def _ident(head, kv):
    d = dict(kv)
    return d.get("id", d.get("site", ""))


def parse_grids(path=GRIDS):
    grids, cur = [], None
    with open(path, encoding="utf-8") as f:
        for raw in f:
            line = raw.split("#")[0].split()
            if not line:
                continue
            head = line[0]
            if head == "grid":
                cur = Grid(line[1])
                if len(line) > 2 and line[2].startswith("from="):
                    base = next(g for g in grids if g.name == line[2][5:])
                    cur.recs = [(h, list(kv)) for h, kv in base.recs]
                    cur.tuning = dict(base.tuning)
                    cur.data = {n: dict(d, forms=list(d["forms"])) for n, d in base.data.items()}
                    cur.end, cur.size = base.end, base.size
                grids.append(cur)
                continue
            if head == "expect":
                cur.expects.append(" ".join(line[1:]))
                continue
            kv = [tuple(t.split("=", 1)) for t in line[1:]]
            if head == "end":
                cur.end = int(line[1])
            elif head == "size":
                cur.size = int(line[1])
            elif head == "tuning":
                for k, v in kv:
                    if k not in FIELD_NAMES:
                        fatal("grid %s: no tuning field %s" % (cur.name, k))
                    cur.tuning[k] = int(v)
            elif head == "kind":
                d = dict(kv)
                rec = cur.data[KIND_NUM[d["key"]]]
                for k in ("base", "enabled"):
                    if k in d:
                        rec[k] = int(d[k])
                if "forms" in d:
                    rec["forms"] = [f.replace("~", " ") for f in d["forms"].split("|")]
            elif head == "drop":
                d = dict(kv)
                cur.recs = [(h, k2) for h, k2 in cur.recs if not (h == d["head"] and _ident(h, k2) == d["id"])]
            elif head == "set":
                d = dict(kv)
                hit = False
                for h, k2 in cur.recs:
                    if h == d["head"] and _ident(h, k2) == d["id"]:
                        hit = True
                        for k, v in kv:
                            if k in ("head", "id"):
                                continue
                            for i, (a, _b) in enumerate(k2):
                                if a == k:
                                    k2[i] = (k, v)
                                    break
                            else:
                                k2.append((k, v))
                if not hit:
                    fatal("grid %s: set finds no %s %s" % (cur.name, d["head"], d["id"]))
            else:
                cur.recs.append((head, kv))
    return grids


def grid_world(g):
    w = World()
    w.E, w.n = g.end, g.size
    w.stages = [STAGE]
    w.rest = {}

    def I(d, k, dflt=0):   # noqa: E743
        return int(d[k]) if k in d else dflt

    def N(d, k):
        return None if d.get(k, "-") == "-" else int(d[k])

    def S(d, k, dflt=""):
        return d[k].replace("~", " ") if k in d else dflt

    for head, kv in g.recs:
        d = dict(kv)
        if head == "region":
            w.regions[I(d, "id")] = dict(name=S(d, "name", "Region %s" % d["id"]), x=I(d, "x"), y=I(d, "y"))
        elif head == "rname":
            w.region_names.setdefault(I(d, "region"), []).append((I(d, "from"), S(d, "name")))
        elif head == "race":
            w.races[I(d, "id")] = dict(name=S(d, "name", "Race %s" % d["id"]), plural=S(d, "plural", "Folk %s" % d["id"]),
                                       camp=I(d, "camp"), present=I(d, "present", 1))
        elif head == "god":
            w.gods[I(d, "id")] = dict(name=S(d, "name", "God %s" % d["id"]), camp=I(d, "camp"))
        elif head == "civ":
            w.civs[I(d, "id")] = dict(name=S(d, "name", "Realm %s" % d["id"]), race=I(d, "race", 1), home_region=I(d, "home", 1),
                                      capital=I(d, "capital"), founded_year=I(d, "founded"),
                                      founding_event=I(d, "founding_event"), ended=N(d, "ended"),
                                      ending_event=I(d, "ending_event"))
        elif head == "town":
            w.towns[I(d, "id")] = dict(name=S(d, "name", "Town %s" % d["id"]), x=I(d, "x"), y=I(d, "y"), region=I(d, "region", 1),
                                       founder_civ=I(d, "founder", I(d, "owner")), owner_civ=I(d, "owner"),
                                       population=I(d, "pop", 100), ruined=N(d, "ruined"), ruin_event=I(d, "ruin_event"))
        elif head == "figure":
            w.figures[I(d, "id")] = dict(name=S(d, "name", "Figure %s" % d["id"]), civ=I(d, "civ"), died=N(d, "died"))
        elif head == "book":
            w.books[I(d, "id")] = dict(author=I(d, "author"))
        elif head == "faction":
            w.factions[I(d, "id")] = dict(name=S(d, "name", "Faction %s" % d["id"]), kind=I(d, "kind"), civ=I(d, "civ"),
                                          god=I(d, "god"), seat=I(d, "seat"), founding_event=I(d, "founding_event"),
                                          ended=N(d, "ended"), status=I(d, "status", 1))
        elif head == "monster":
            w.monsters[I(d, "id")] = dict(name=S(d, "name", "Monster %s" % d["id"]), kind=I(d, "kind", 1), lair_site=I(d, "lair"),
                                          born_event=I(d, "born_event"), died=N(d, "died"))
        elif head == "mkind":
            w.mkinds[I(d, "id")] = dict(wake=I(d, "wake"), might=I(d, "might"))
        elif head == "artifact":
            w.artifacts[I(d, "id")] = dict(name=S(d, "name", "Artifact %s" % d["id"]), kind=I(d, "kind", 1), civ=I(d, "civ"),
                                           maker_kind=I(d, "mkind"), maker=I(d, "maker"), god=I(d, "god"))
        elif head == "akind":
            w.akinds[I(d, "id")] = I(d, "class")
        elif head == "hold":
            w.holdings.setdefault(I(d, "artifact"), []).append(dict(
                seq=I(d, "seq", 1), to_year=N(d, "to"), state=I(d, "state"), holder_type=I(d, "htype"), holder=I(d, "holder"),
                region=I(d, "region"), settlement=I(d, "settlement"), site=I(d, "site"), x=I(d, "x"), y=I(d, "y"),
                event=I(d, "event")))
        elif head == "site":
            w.sites[I(d, "id")] = dict(name=S(d, "name", "Site %s" % d["id"]), kind=I(d, "kind"), region=I(d, "region", 1),
                                       x=I(d, "x"), y=I(d, "y"), settlement=I(d, "settlement"), founder_civ=I(d, "founder"),
                                       monster=I(d, "monster"), origin_event=I(d, "origin_event"), ended=N(d, "ended"))
        elif head == "dsite":
            w.dsites[I(d, "id")] = dict(kind=I(d, "kind"), region=I(d, "region", 1), x=I(d, "x"), y=I(d, "y"),
                                        settlement=I(d, "settlement"), founder_civ=I(d, "founder"),
                                        origin_event=I(d, "origin_event"))
        elif head == "event":
            e = I(d, "id")
            if d["kind"] not in GRID_KINDS:
                fatal("grid %s: event kind %s is not in GRID_KINDS" % (g.name, d["kind"]))
            _id, roles, _vals = GRID_KINDS[d["kind"]]
            rtype = dict((r.split(":")[0], int(r.split(":")[1])) for r in roles.split(","))
            w.events[e] = dict(year=I(d, "year"), kind=d["kind"], region=I(d, "region"), settlement=I(d, "settlement"),
                               salience=I(d, "sal"))
            seq = 0
            for k, v in kv:
                if k.startswith("r."):
                    if k[2:] not in rtype:
                        fatal("grid %s: event %d: no role %s" % (g.name, e, k))
                    for item in v.split(","):
                        seq += 1
                        t, i = (item.split(":") + [None])[:2] if ":" in item else (rtype[k[2:]], item)
                        w.parts.setdefault(e, []).append((seq, k[2:], int(t), int(i)))
                elif k.startswith("v."):
                    if k[2:] not in _vals.split(","):
                        fatal("grid %s: event %d: no value %s" % (g.name, e, k))
                    w.values.setdefault(e, {})[k[2:]] = int(v)
                elif k == "c":
                    for c in v.split(","):
                        w.causes.setdefault(e, []).append(int(c))
                        w.kids.setdefault(int(c), []).append(e)
        elif head == "esite":
            w.esites.append((I(d, "event"), I(d, "site")))
        elif head == "rel":
            w.relations.append(dict(a_type=I(d, "at", 3), a_id=I(d, "a"), b_type=I(d, "bt", 3), b_id=I(d, "b"), kind=d["kind"],
                                    since=I(d, "since"), until=N(d, "until"), since_event=I(d, "se"), until_event=I(d, "ue")))
        elif head == "control":
            w.control.append(dict(region=I(d, "region"), from_year=I(d, "from"), to_year=N(d, "to"), civ=I(d, "civ")))
        elif head == "dungeon":
            w.dungeons[I(d, "site")] = dict(itype=I(d, "itype"), inh=I(d, "inh"))
        elif head == "prize":
            w.prizes.append(dict(id=I(d, "id"), site=I(d, "site"), kind=I(d, "kind"), ref=I(d, "ref"), worth=I(d, "worth")))
        elif head == "copy":
            w.copies.append(dict(id=I(d, "id"), book=I(d, "book"), site=I(d, "site"), settlement=I(d, "settlement")))
        elif head == "chron":
            w.chronicles.append(dict(id=I(d, "id"), kind=I(d, "kind", 1), subject_type=I(d, "stype", 3), subject=I(d, "subject"),
                                     from_year=I(d, "from"), state=I(d, "state", 1), site=I(d, "site"),
                                     settlement=I(d, "settlement")))
        elif head == "mark":
            w.marks.append(dict(id=I(d, "id"), region=I(d, "region", 1), x=I(d, "x"), y=I(d, "y"), event=I(d, "event")))
        elif head == "hook":
            w.hooks.append(dict(id=I(d, "id"), template=I(d, "template", 1), giver_type=I(d, "gt"), giver_id=I(d, "g"),
                                target_type=I(d, "tt"), target_id=I(d, "t"), site=I(d, "site"), settlement=I(d, "settlement")))
        elif head == "hparam":
            w.hparams.setdefault(I(d, "hook"), []).append((I(d, "seq"), I(d, "value")))
        elif head == "tparam":
            w.tparams.setdefault(I(d, "template"), {})[I(d, "seq")] = I(d, "type")
        elif head == "struct":
            w.structures[I(d, "id")] = dict(owner_type=I(d, "otype", 9), owner_id=I(d, "owner"), great=I(d, "great"))
        elif head == "ssite":
            w.ssites[I(d, "site")] = (I(d, "struct"), I(d, "role", 1))
        elif head == "rest":
            w.rest[I(d, "figure")] = I(d, "site")
        elif head == "great":
            w.great_first = I(d, "id")
        else:
            fatal("grid %s: unknown head %s" % (g.name, head))
    for e in w.parts:
        w.parts[e].sort()
    for e in w.causes:
        w.causes[e].sort()
    for c in w.kids:
        w.kids[c].sort()
    w.esites.sort()
    w.relations.sort(key=lambda r: (r["a_type"], r["a_id"], r["b_type"], r["b_id"], r["kind"], r["since"]))
    w.control.sort(key=lambda r: (r["region"], r["from_year"]))
    for name in ("prizes", "copies", "chronicles", "marks", "hooks"):
        getattr(w, name).sort(key=lambda r: r["id"])
    for a in w.holdings:
        w.holdings[a].sort(key=lambda h: h["seq"])
    for R in w.region_names:
        w.region_names[R].sort()
    return w


def heart_text(p):
    return {1: "site:%d" % p["site"], 2: "town:%d" % p["settlement"], 3: "region:%d" % p["region"],
            4: "cell:%d,%d,%d" % (p["region"], p["x"], p["y"])}[p["form"]]


def cand_line(w, c):
    n_e, n_r, ruined, span = score_terms(w, c)
    return "cand k%d %d:%d state %d score %d heart %s e%d B %d n %d/%d/%d/%d core %s" % (
        c["kind"], c["st"], c["sid"], c["state"], c["S"], heart_text(c["heart"]), c["event"], c["B"], n_e, n_r, len(ruined),
        span, ",".join("%d=%d:%d" % x for x in c["core"]) or "-")


def result_lines(tables, meta):
    out = []
    for r in tables["matter"]:
        out.append("matter m%d kind %d state %d floor %d score %d subject %d:%d y%d e%d o%d k%d title %s" % (
            r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[8], r[9], r[10], r[11], r[7]))
    for r in tables["matter_place"]:
        out.append("place m%d %d role %d form %d site %d town %d cell %d,%d,%d x%d ref %d:%d" % r)
    for r in tables["matter_actor"]:
        out.append("actor m%d %d role %d %d:%d e%d" % r)
    for r in tables["matter_event"]:
        out.append("event m%d e%d role %d" % r)
    for r in tables["matter_key"]:
        out.append("key m%d %d %d:%d class %d place %d holder %d" % r)
    for r in tables["matter_dungeon"]:
        out.append("dungeon x%d m%d tie %d" % r)
    for r in tables["matter_hook"]:
        out.append("hook m%d h%d tie %d" % r)
    out.append("counts " + " ".join("%s %s" % (k, meta["matter." + k]) for k in COUNT_KEYS))
    return out


def run_grid(g):
    w = grid_world(g)
    res = derive(w, g.tuning, g.data)
    tables = tables_of(w, res, g.data)
    meta = meta_of(g.tuning, res)
    return w, res, tables, meta


def grid_result_lines(g):
    w, res, tables, meta = run_grid(g)
    lines = [cand_line(w, c) for c in res.cands]
    if any(e.startswith("relaxed ") for e in g.expects) or res.floor >= 2:
        lines += ["relaxed " + cand_line(w, c) for c in candidates(w, g.tuning, g.data, relaxed=True)[0]]
    lines += result_lines(tables, meta)
    return lines, (w, res, tables, meta)


def check_grids(grids=None):
    """Every hand-worked `expect` line of the grids must be a result line; every grid's result must pass the invariants
    and the reference's own reader. Returns the failures."""
    out = []
    for g in grids or parse_grids():
        lines, (w, res, tables, meta) = grid_result_lines(g)
        for e in g.expects:
            if e.startswith("order "):
                have = ["k%d:%d:%d" % (c["kind"], c["st"], c["sid"]) for c in res.cands]
                if have != e.split()[1:]:
                    out.append("%s: order: have %s" % (g.name, " ".join(have)))
            elif e.startswith("no "):
                if any(l.startswith(e[3:]) for l in lines):
                    out.append("%s: unexpected: %s" % (g.name, e[3:]))
            elif e not in lines:
                near = [l for l in lines if l.split()[:2] == e.split()[:2]]
                out.append("%s: missing: %s%s" % (g.name, e, "".join("\n      have: " + l for l in near[:4])))
        for p in invariants(w, g.tuning, g.data, tables, meta, res.cands):
            out.append("%s: invariant %s" % (g.name, p))
        w.stored, w.meta = tables, meta
        p = reader_problem(w)
        if p:
            out.append("%s: reader: %s" % (g.name, p))
    return out


# ---------------------------------------------------------------------------
# Worlds: hashes, stamped copies, the golden file
# ---------------------------------------------------------------------------

def table_text(rows):
    """The text a table is hashed by: one line per row, the columns as text joined by '|', each line ended by LF."""
    return "".join("|".join(str(v) for v in r) + "\n" for r in rows)


def table_hash(rows):
    return hashlib.sha256(table_text(rows).encode()).hexdigest()


def lines_hash(lines):
    return hashlib.sha256("".join(l + "\n" for l in lines).encode()).hexdigest()


def world_result(path, tun=None, data=None):
    w = load_world(path)
    tun = tun or shipped_tuning()
    data = data or shipped_kind_data()
    res = derive(w, tun, data)
    return w, res, tables_of(w, res, data), meta_of(tun, res)


# The sha256 of the full dossier text (`worldgen-cli report --matter`) of each golden world. The reference has no event
# renderer (reading T-21), so these nine values are not computed here: validation recorded them at 0.62.0 from the
# engine's worlds after linux-gcc-release and linux-clang-release printed the same text (docs/reviews, P6-09b
# validation). A world without a value is written as PENDING-VALIDATION and the test does not compare it.
RECORDED_DOSSIER = {
    "shipped-0-512": "958f6e39a747d93f8538dd5c24f24f39c5d78aba77654db8af1233760427bf2a",
    "shipped-1-512": "9f80b5df0ea1c61ba4075cc53fefebd06dd60e16844072a2dccdaf806e9d49c6",
    "shipped-2-512": "98e06e2ce9acf75dcfe7b6810261a930cd76be07b78d2370b2d97ae6b7e2dde4",
    "shipped-3-512": "31e8087cb75f67905b661bef21f7df4ec5ff202325963c5fe5a5372a7e11118f",
    "shipped-4-512": "f10f22ad6772e22e59d7b71082889d6ccaf342271c2bf1cfd4c1a47d52f6f89f",
    "shipped-0-1024": "3da6977b15b7c4ada0c09d5bb2e5b70fce47bf96cfe98e771916054f9b57feda",
    "shipped-1-1024": "c22eaa24b4f126bf445b2bc189cc2c8d27d4b8f7697aee82b702cd6121f9bdd6",
    "shipped-7-1024": "e70cf47f7fa105fb6a895d69ed0c3ef2859349628b040214ab7f572f9e779578",
    "shipped-42-1024": "695e2bfb841aabf4794f70d2e2e4f564a4a9be814598ac9959e60e0e0c18d0d3",
}

def world_lines(name, path):
    w, res, tables, meta = world_result(path)
    out = []
    for t in TABLES:
        out.append("world %s table %s %d %s" % (name, t, len(tables[t]), table_hash(tables[t])))
    for k in COUNT_KEYS:
        out.append("world %s meta matter.%s %s" % (name, k, meta["matter." + k]))
    blk = block_lines(tables, meta)
    out.append("world %s block %d %s" % (name, len(blk), lines_hash(blk)))
    for l in blk[1:4]:
        out.append("world %s line %s" % (name, l))
    sk = dossier_skeleton(tables)
    out.append("world %s dossier_skeleton %d %s" % (name, len(sk), lines_hash(sk)))
    out.append("world %s dossier %s" % (name, RECORDED_DOSSIER.get(name, "PENDING-VALIDATION")))
    return out


def stamped_copy(src, dst, tables, meta):
    """A copy of a 0.61.0 world with the stage's tables and meta keys written (schema 37, generator 0.62.0). Used for the
    reference's own reader cases; it is not a world file of the engine (page layout and content hash differ)."""
    shutil.copyfile(src, dst)
    conn = sqlite3.connect(dst)
    try:
        for ddl in DDL:
            conn.execute(ddl)
        for t in TABLES:
            if tables[t]:
                conn.executemany("INSERT INTO %s VALUES (%s)" % (t, ", ".join("?" * len(TABLE_COLUMNS[t]))), tables[t])
        for k, v in meta.items():
            conn.execute("INSERT INTO meta (key, value) VALUES (?, ?)", (k, v))
        stages = conn.execute("SELECT value FROM meta WHERE key = 'stages'").fetchone()[0]
        conn.execute("UPDATE meta SET value = ? WHERE key = 'stages'", (stages + "," + STAGE,))
        conn.execute("UPDATE meta SET value = ? WHERE key = 'schema_version'", (str(SCHEMA),))
        conn.execute("UPDATE meta SET value = ? WHERE key = 'generator_version'", (VERSION,))
        conn.execute("PRAGMA user_version = %d" % SCHEMA)
        conn.commit()
    finally:
        conn.close()


# 15: the reader cases. (name, sql, message, query). `{q}` in a message is the first value of `query` on the corrupt
# world. Every case is written so that its message is the same in every world that has a great matter with floor 0 or 1,
# two keys, two actors and (for the cases marked `great`, `hook`) a great structure or a linked hook; a case whose
# `needs` query gives 0 on a world is skipped there.
READER_CASES = (
    ("GM1-missing", "DELETE FROM meta WHERE key = 'matter.floor'", "meta: matter.floor is missing or not valid", "", ""),
    ("GM1-canonical", "UPDATE meta SET value = '0' || value WHERE key = 'matter.score'",
     "meta: matter.score is missing or not valid", "", ""),
    ("GM1-range", "UPDATE meta SET value = '10001' WHERE key = 'matter.worthy_score'",
     "meta: matter.worthy_score is missing or not valid", "", ""),
    ("GM1-first-key", "DELETE FROM meta WHERE key IN ('matter.widened', 'matter.allow_unredressed')",
     "meta: matter.allow_unredressed is missing or not valid", "", ""),
    ("GM2-key", "UPDATE matter_kind SET key = 'dark_relics' WHERE id = 3", "matter_kind: k3 does not match the catalogue", "", ""),
    ("GM2-floor-only", "UPDATE matter_kind SET floor_only = 0 WHERE id = 12", "matter_kind: k12 does not match the catalogue", "", ""),
    ("GM2-base", "UPDATE matter_kind SET base = 5001 WHERE id = 7", "matter_kind: k7 does not match the catalogue", "", ""),
    ("GM2-forms", "UPDATE matter_kind SET forms = 'The {hart}' WHERE id = 11", "matter_kind: k11 does not match the catalogue", "", ""),
    ("GM2-row", "DELETE FROM matter_kind WHERE id = 13", "matter_kind: k13 does not match the catalogue", "", ""),
    ("GM3-state", "UPDATE matter SET state = 4 WHERE id = 1", "matter: m1 is out of place", "", ""),
    ("GM3-heart", "UPDATE matter_place SET role = 2 WHERE matter = 1 AND seq = 1", "matter_place: m1 is out of place", "", ""),
    ("GM3-seq", "UPDATE matter_actor SET seq = seq + 1 WHERE matter = 1 AND seq = (SELECT max(seq) FROM matter_actor WHERE matter = 1)",
     "matter_actor: m1 is out of place", "", ""),
    ("GM3-events", "DELETE FROM matter_event WHERE matter = 1", "matter_event: m1 is out of place", "", ""),
    ("GM3-key-class", "UPDATE matter_key SET class = 4 WHERE matter = 1 AND seq = 1", "matter_key: m1 is out of place", "", ""),
    ("GM3-hook-tie", "UPDATE matter_hook SET tie = 4 WHERE matter = 1 AND hook = (SELECT min(hook) FROM matter_hook WHERE matter = 1)",
     "matter_hook: m1 is out of place", "", "SELECT count(*) FROM matter_hook WHERE matter = 1"),
    ("GM4-chronicle", "UPDATE matter SET chronicle = 999999 WHERE id = 1", "matter: m1 names a missing chronicle", "", ""),
    ("GM4-structure", "UPDATE matter_place SET structure = 999999 WHERE matter = 1 AND seq = 1",
     "matter_place: m1 names a missing structure", "", ""),
    ("GM4-actor", "UPDATE matter_actor SET ref = 999999 WHERE matter = 1 AND seq = 2", "matter_actor: m1 names a missing ref", "", ""),
    ("GM4-event", "INSERT INTO matter_event VALUES (1, 99999999, 2)", "matter_event: m1 names a missing event", "", ""),
    ("GM4-key-place", "UPDATE matter_key SET place = 99 WHERE matter = 1 AND seq = 1", "matter_key: m1 names a missing place", "", ""),
    ("GM4-hook", "INSERT INTO matter_hook VALUES (1, 999999, 1)", "matter_hook: m1 names a missing hook", "", ""),
    ("GM5-live-realm", "UPDATE matter SET kind = 7, subject_type = 3, subject = (SELECT min(id) FROM civilization WHERE ended_year "
     "IS NULL) WHERE id = 1", "matter: m1 does not hold at E", "", "SELECT count(*) FROM matter WHERE id = 1 AND kind <> 13"),
    ("GM6-floor", "UPDATE matter SET floor = 1 - floor WHERE id = 1", "matter: m1 has floor {q}",
     "SELECT floor FROM matter WHERE id = 1", "SELECT count(*) FROM matter WHERE id = 1 AND floor < 2"),
    ("GM7-title", "UPDATE matter SET title = title || 'x' WHERE id = 1", "matter: rows disagree at m1", "", ""),
    ("GM7-score", "UPDATE matter SET score = score + 1 WHERE id = 1", "matter: rows disagree at m1", "", ""),
    ("GM7-place-ref", "UPDATE matter_place SET ref_id = ref_id + 1 WHERE matter = 1 AND seq = 1",
     "matter_place: rows disagree at m1", "", ""),
    ("GM7-actor-event", "UPDATE matter_actor SET event = (SELECT min(id) FROM event WHERE id <> matter_actor.event) WHERE matter = 1 "
     "AND seq = 1", "matter_actor: rows disagree at m1", "", ""),
    ("GM7-event-role", "UPDATE matter_event SET role = CASE role WHEN 2 THEN 4 ELSE 2 END WHERE matter = 1 AND event = (SELECT "
     "min(event) FROM matter_event WHERE matter = 1)", "matter_event: rows disagree at m1", "", ""),
    ("GM7-key-class", "UPDATE matter_key SET class = 1 + class % 3 WHERE matter = 1 AND seq = 1", "matter_key: rows disagree at m1", "", ""),
    ("GM7-dungeon", "UPDATE matter_dungeon SET tie = CASE matter WHEN 1 THEN 1 + tie % 5 ELSE 3 END, matter = 1 WHERE structure = "
     "(SELECT min(structure) FROM matter_dungeon)", "matter_dungeon: rows disagree at x{q}",
     "SELECT min(structure) FROM matter_dungeon", "SELECT count(*) FROM matter_dungeon"),
    ("GM7-hook", "DELETE FROM matter_hook WHERE matter = 1 AND hook = (SELECT min(hook) FROM matter_hook WHERE matter = 1)",
     "matter_hook: rows disagree at m1", "", "SELECT count(*) FROM matter_hook WHERE matter = 1"),
    ("GM8-candidates", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'matter.candidates'",
     "meta: matter.candidates is {q} and does not fit the matters", "SELECT value FROM meta WHERE key = 'matter.candidates'", ""),
    ("GM8-hooks", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'matter.hooks'",
     "meta: matter.hooks is {q} and does not fit the matters", "SELECT value FROM meta WHERE key = 'matter.hooks'", ""),
)
GM0_CASE = ("GM0-rows", "INSERT INTO matter_hook VALUES (1, 1, 1)", "matter: rows in a world without the stage")


def run_reader_case(base, d, case):
    """Applies a case to a stamped copy; returns (message of the reference's reader, expected message) or None when the
    case does not apply to the world."""
    name, sql, message, query, needs = case
    path = os.path.join(d, name + ".db")
    shutil.copyfile(base, path)
    conn = sqlite3.connect(path)
    try:
        if needs and conn.execute(needs).fetchone()[0] == 0:
            return None
        conn.execute(sql)
        conn.commit()
        if query:
            message = message.replace("{q}", str(conn.execute(query).fetchone()[0]))
    finally:
        conn.close()
    w = load_world(path)
    return reader_problem(w), message


def reader_check(src, d):
    """The reader cases on one world: the list of failures (a clean stamped copy must read clean)."""
    os.makedirs(d, exist_ok=True)
    base = os.path.join(d, "base.db")
    w, res, tables, meta = world_result(src)
    stamped_copy(src, base, tables, meta)
    out = []
    p = reader_problem(load_world(base))
    if p:
        out.append("clean copy: %s" % p)
    for case in READER_CASES:
        got = run_reader_case(base, d, case)
        if got is not None and got[0] != got[1]:
            out.append("%s: reader says %r, the case %r" % (case[0], got[0], got[1]))
    return out


DATA_CASES = (
    ("number", "dark_relic", dict(number=4), "matter dark_relic: number 4 differs from the compiled number 3"),
    ("floor-disabled", "elder_seat", dict(enabled=0), "matter elder_seat: a floor kind cannot be disabled"),
    ("placeholder", "scourge", dict(forms=["{monster} Unbound", "The Terror of {heart}"]),
     "matter scourge: forms[0]: unknown placeholder 'monster'"),
    ("braces", "long_war", dict(forms=["The War for {heart", "The War for {heart}"]), "matter long_war: forms[0]: unbalanced braces"),
    ("last-form", "dominion", dict(forms=["The Dominion of {heart}", "The Yoke of {subject}"]),
     "matter dominion: the last form may use only {heart}"),
    ("bar", "blighted_land", dict(forms=["The Blight|{heart}", "The Withering of {heart}"]),
     "matter blighted_land: forms[0] holds '|'"),
)


def toml_of(key, rec):
    forms = ", ".join('"%s"' % f for f in rec["forms"])
    return "[matter.%s]\nnumber = %d\nlabel = \"%s\"\nbase = %d\nenabled = %d\nforms = [%s]\n" % (
        key, rec["number"], rec["label"], rec["base"], rec["enabled"], forms)


def shipped_defs():
    return {key: dict(number=n, label=label, base=base, enabled=1, forms=list(forms)) for n, key, _fo, base, label, forms in KINDS}


def data_lines():
    out = []
    base = shipped_defs()
    if kind_data_problems(base):
        fatal("the shipped kind data has problems")
    for name, key, edit, message in DATA_CASES:
        defs = {k: dict(v) for k, v in base.items()}
        defs[key].update(edit)
        got = kind_data_problems(defs)
        if got != [message]:
            fatal("data case %s: %r" % (name, got))
        out.append("data %s | %s | %s | %s" % (name, key, toml_of(key, defs[key]).replace("\n", "\\n"), message))
    defs = {k: dict(v) for k, v in base.items()}
    del defs["hidden_faith"]
    out.append("data missing | hidden_faith |  | %s" % kind_data_problems(defs)[0])
    defs = {k: dict(v) for k, v in base.items()}
    defs["lost_cause"] = dict(defs["scourge"], number=14)
    out.append("data unknown | lost_cause | %s | %s" % (toml_of("lost_cause", defs["lost_cause"]).replace("\n", "\\n"),
                                                         kind_data_problems(defs)[0]))
    return out


def golden_text(inputs=INPUTS):
    L = ["# P6-09b the great matter: golden values (docs/specs/p6-09b-great-matter.md r2, section 23).",
         "# Written by worldgen/tests/reference/p6_09b_matter_reference.py golden, the test writer's reference, from the spec",
         "# alone and from 0.61.0 worlds of game/data (the stage changes no earlier byte, section 20). Never regenerate this",
         "# file from the C++ engine to make a test pass. Lines `... PENDING-VALIDATION` are recorded by validation.",
         "constant version " + VERSION, "constant schema %d" % SCHEMA, "constant report_header " + REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant stage %s %d" % (STAGE, STAGE_INDEX),
         "constant title_max %d" % TITLE_MAX, "constant fallback_form " + FALLBACK_FORM]
    for i, ddl in enumerate(DDL):
        L.append("ddl %d %s" % (i + 1, ddl))
    for n, key, fo, base, label, forms in KINDS:
        L.append("kind %d %s floor_only %d base %d label %s | %s" % (n, key, fo, base, label, "|".join(forms)))
    for name, lo, hi, shipped in FIELDS:
        L.append("field %s %d %d %d" % (name, lo, hi, shipped))
    L.append("relaxed " + " ".join("%s=%d" % kv for kv in sorted(RELAXED.items())))
    L.append("meta_keys %d %s" % (len(META_KEYS), " ".join(META_KEYS)))
    L.append("words state " + "|".join(STATE_WORDS))
    L.append("words actor " + "|".join(ACTOR_WORDS))
    L.append("words place " + "|".join(PLACE_WORDS))
    L.append("words tie " + "|".join(TIE_WORDS))
    L += data_lines()
    grids = parse_grids()
    bad = check_grids(grids)
    if bad:
        fatal("grids:\n  " + "\n  ".join(bad))
    for g in grids:
        lines, _r = grid_result_lines(g)
        L.append("grid %s lines %d" % (g.name, len(lines)))
        L += ["grid %s %s" % (g.name, l) for l in lines]
    # 15: the reader cases, resolved on the reader base (a stamped copy of the 0.61.0 world: the stage changes no earlier
    # byte, so the SQL and the messages fit the engine's world of the same seed). Every case must apply there and the
    # reference's own reader must give the case's message.
    L.append("reader_base " + READER_BASE)
    L.append("reader %s | %s | %s" % GM0_CASE)
    d = os.path.join(OUT, "reader", READER_BASE)
    os.makedirs(d, exist_ok=True)
    base = os.path.join(d, "base.db")
    _w, _res, tables, meta = world_result(os.path.join(inputs, READER_BASE + ".db"))
    stamped_copy(os.path.join(inputs, READER_BASE + ".db"), base, tables, meta)
    for case in READER_CASES:
        got = run_reader_case(base, d, case)
        if got is None or got[0] != got[1]:
            fatal("reader case %s on %s: %r" % (case[0], READER_BASE, got))
        L.append("reader %s | %s | %s" % (case[0], case[1], got[1]))
    # 23 (slow entry): one witness world per regular kind that is a great matter in the calibration's 200 worlds
    # (lowest seed), and a ladder world; each a default world at 1024.
    for seed in WITNESS_SEEDS + LADDER_SEEDS:
        path = os.path.join(SWEEP, "%d.db" % seed)
        if not os.path.exists(path):
            fatal("no witness world %s" % path)
        _w, _res, tables, meta = world_result(path)
        m = tables["matter"][0]
        L.append("witness %d kind %s floor %s thin %s score %d title %s" % (seed, KIND_KEY[m[1]], meta["matter.floor"],
                                                                        meta["matter.thin"], m[4], m[7]))
    # L-B14: a kind that is the great matter of no world, as a lesser matter: its rank, score and stored events
    for seed, k in LESSER_WITNESSES:
        _w, _res, tables, meta = world_result(os.path.join(SWEEP, "%d.db" % seed))
        ms = [m for m in tables["matter"][1:] if m[1] == k]
        if len(ms) != 1:
            fatal("seed %d holds no lesser matter of kind %s" % (seed, KIND_KEY[k]))
        m = ms[0]
        L.append("witness_lesser %d kind %s rank %d score %d events %d title %s" % (
            seed, KIND_KEY[k], m[0], m[4], sum(1 for e in tables["matter_event"] if e[0] == m[0]), m[7]))
    for name, seed, size in GOLDEN_CASES:
        path = os.path.join(inputs, "%s.db" % name)
        if not os.path.exists(path):
            fatal("no input world %s" % path)
        L += world_lines(name, path)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

def check_world(path, cli=None, out_dir=None):
    """Prints each difference; returns their number."""
    w = load_world(path)
    diffs = []
    if w.ran():
        tun = tuning_from_meta(w.meta)
        data = data_from_rows(w.stored["matter_kind"])
        res = derive(w, tun, data)
        tables, meta = tables_of(w, res, data), meta_of(tun, res)
        for t in TABLES:
            a, b = w.stored.get(t, []), tables[t]
            for i in range(max(len(a), len(b))):
                x = a[i] if i < len(a) else None
                y = tuple(b[i]) if i < len(b) else None
                if x != y:
                    diffs.append("%s row %d: world %r, reference %r" % (t, i + 1, x, y))
        for k in META_KEYS:
            if w.meta.get(k) != meta[k]:
                diffs.append("meta %s: world %r, reference %r" % (k, w.meta.get(k), meta[k]))
        p = reader_problem(w)
        if p:
            diffs.append("reader: " + p)
        if cli:
            rep = subprocess.run([cli, "report", "--db", path], capture_output=True, text=True).stdout
            if report_block(rep) != block_lines(tables, meta):
                diffs.append("report block differs:\n  world     %r\n  reference %r" % (report_block(rep), block_lines(tables, meta)))
            dos = subprocess.run([cli, "report", "--db", path, "--matter"], capture_output=True, text=True).stdout
            if skeleton_of_text(dos) != dossier_skeleton(tables):
                diffs.append("dossier skeleton differs:\n  world     %r\n  reference %r" % (skeleton_of_text(dos), dossier_skeleton(tables)))
    else:
        tun, data = shipped_tuning(), shipped_kind_data()
        res = derive(w, tun, data)
        tables, meta = tables_of(w, res, data), meta_of(tun, res)
        d = out_dir or os.path.join(OUT, "check", os.path.basename(path))
        diffs += ["reader case " + p for p in reader_check(path, d)]
    diffs += ["invariant " + p for p in invariants(w, tun, data, tables, meta, res.cands)]
    for dline in diffs:
        print(dline)
    print("%s: %d differences (%s world; great matter %s, floor %d, %d lesser)" % (
        path, len(diffs), "0.62.0" if w.ran() else "0.61.0", KIND_KEY.get(counts_of(res)["kind"], "none"), res.floor,
        max(0, len(res.matters) - 1)))
    return len(diffs)


def pq(xs, q):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, len(xs) * q // 100)] if xs else 0


def census(directory, pattern, seeds):
    """22: every row, over the worlds found."""
    rows = []
    for s in seeds:
        path = os.path.join(directory, pattern % s)
        if not os.path.exists(path):
            continue
        w, res, tables, meta = world_result(path)
        bad = invariants(w, shipped_tuning(), shipped_kind_data(), tables, meta, res.cands)
        rows.append((s, w, res, tables, meta, bad))
    n = len(rows)
    print("census: %d worlds in %s" % (n, directory))
    if not n:
        return 1
    share = lambda k: "%d (%d%%)" % (k, 100 * k // n)   # noqa: E731
    inv = [(s, b) for s, _w, _r, _t, _m, b in rows if b]
    print("invariants 2 to 10: %d worlds with a failure%s" % (len(inv), "".join("\n  seed %d: %s" % (s, "; ".join(b)) for s, b in inv)))
    print("GM1 a great matter: %s" % share(sum(1 for r in rows if r[2].matters)))
    fl = [r[2].floor for r in rows]
    print("GM2 floor: " + ", ".join("%d: %s" % (k, share(fl.count(k))) for k in range(5)) +
          "; widened %d" % sum(int(r[4]["matter.widened"]) for r in rows))
    for s, w, res, tables, meta, _b in rows:
        if res.floor:
            M = res.matters[0]
            print("  ladder world seed %d: step %d, %s, \"%s\", counts %s" % (s, res.floor, KIND_KEY[M.c["kind"]], M.title, "/".join(map(str, M.counts()))))
    first = [r[2].matters[0].c["kind"] for r in rows if r[2].matters]
    anyk = [{M.c["kind"] for M in r[2].matters} for r in rows]
    print("GM3 kinds (great; great or lesser; worlds with a candidate):")
    for k in range(1, 14):
        print("  %-14s %-10s %-10s %s" % (KIND_KEY[k], share(first.count(k)), share(sum(1 for a in anyk if k in a)),
                                         share(sum(1 for r in rows if any(c["kind"] == k for c in r[2].cands)))))
    sc = [r[2].matters[0].c["S"] for r in rows if r[2].matters]
    low = min(rows, key=lambda r: (r[2].matters[0].c["S"], r[0]))
    tie0 = sum(1 for r in rows if r[2].floor == 0 and r[2].margin == 0 and len(r[2].cands) > 1)
    onbase = 0
    for r in rows:
        M = r[2].matters[0]
        if M.c["S"] - shipped_kind_data()[M.c["kind"]]["base"] < 100:
            onbase += 1
    print("GM4 score: median %d, p10 %d, p90 %d; margin 0 with floor 0: %s; won on base alone: %s; lowest %d (seed %d)" % (
        pq(sc, 50), pq(sc, 10), pq(sc, 90), share(tie0), share(onbase), low[2].matters[0].c["S"], low[0]))
    cn = [r[2].matters[0].counts() for r in rows]
    print("GM5 places: median %d (min %d); regions median %d (min %d)" % (pq([c[0] for c in cn], 50), min(c[0] for c in cn),
                                                                         pq([c[1] for c in cn], 50), min(c[1] for c in cn)))
    realms = [len({a["ref"] for a in r[2].matters[0].actors if a["type"] == T_CIV}) for r in rows]
    print("GM6 actors: median %d (min %d); at least 2 realms: %s" % (pq([c[2] for c in cn], 50), min(c[2] for c in cn),
                                                                    share(sum(1 for x in realms if x >= 2))))
    spread = 0
    cls3 = 0
    for r in rows:
        M = r[2].matters[0]
        hs = {k["holder"] for k in M.keys if k["holder"]}
        rg = {M.places[k["place"] - 1]["region"] for k in M.keys}
        spread += 1 if len(hs) >= 2 or len(rg) >= 2 else 0
        cls3 += 1 if any(k["cls"] == 3 for k in M.keys) else 0
    print("GM7 keys: median %d (min %d, max %d); 2 holders or regions: %s; class-3 keys: %s; keys_short > 0: %d" % (
        pq([c[3] for c in cn], 50), min(c[3] for c in cn), max(c[3] for c in cn), share(spread), share(cls3),
        sum(1 for r in rows if int(r[4]["matter.keys_short"]))))
    tied = [sum(1 for d in r[2].dungeons if d[1] == 1) for r in rows]
    tot = [len(r[2].dungeons) for r in rows]
    ties = [d[2] for r in rows for d in r[2].dungeons if d[1] == 1]
    print("GM8 great dungeons: one tied %s; all tied %s; tie 1 in %s; ties 1..5: %s of %d rows (%d free, %d lesser); none tied: seeds %s" % (
        share(sum(1 for t in tied if t)), share(sum(1 for t, a in zip(tied, tot) if a and t == a)),
        share(sum(1 for r in rows if any(d[1] == 1 and d[2] == 1 for d in r[2].dungeons))),
        "/".join(str(ties.count(k)) for k in range(1, 6)), sum(tot), sum(1 for r in rows for d in r[2].dungeons if d[1] == 0),
        sum(1 for r in rows for d in r[2].dungeons if d[1] >= 2), [r[0] for r, t in zip(rows, tied) if not t]))
    hk = [len(r[2].matters[0].hooks) for r in rows]
    hshare = [100 * len(r[2].matters[0].hooks) // max(1, len(r[1].hooks)) for r in rows]
    print("GM9 hooks: linked in %s; median %d; median share of the world's hooks %d%%; none: seeds %s" % (
        share(sum(1 for h in hk if h)), pq(hk, 50), pq(hshare, 50), [r[0] for r, h in zip(rows, hk) if not h]))
    ls = [len(r[2].matters) - 1 for r in rows]
    print("GM10 lesser: median %d; at least one %s; 0/1/2/3: %s" % (pq(ls, 50), share(sum(1 for x in ls if x)),
                                                                   "/".join(str(ls.count(k)) for k in range(4))))
    states = [r[2].matters[0].c["state"] for r in rows]
    print("GM11 state: at large %s, contained %s, unredressed %s" % tuple(share(states.count(k)) for k in (1, 2, 3)))
    for s, w, res, tables, meta, _b in rows:
        M = res.matters[0]
        if M.c["state"] == 3 and not M.hooks and not any(a["role"] in (THREAT, HEIR) for a in M.actors):
            print("  unredressed with neither hook nor threat or heir: seed %d \"%s\"" % (s, M.title))
    rich = [(c[0] + c[2] + c[3] + c[4], r[0]) for c, r in zip(cn, rows)]
    poor = min(rich)
    pr = next(r for r in rows if r[0] == poor[1])
    M = pr[2].matters[0]
    print("GM12 richness: median %d; thin worlds %d; poorest %d: seed %d \"%s\" (%s, %s, floor %d; places %d, actors %d, keys %d, events %d)" % (
        pq([x[0] for x in rich], 50), sum(int(r[4]["matter.thin"]) for r in rows), poor[0], poor[1], M.title, KIND_KEY[M.c["kind"]],
        STATE_WORDS[M.c["state"]], pr[2].floor, len(M.places), len(M.actors), len(M.keys), len(M.events)))
    titles = [r[2].matters[0].title for r in rows]
    dup = sorted({t for t in titles if titles.count(t) > 1})
    print("thin worlds (invariant 9 fails; GM12 wants none): %s" % ", ".join(
        "seed %d (%s, counts %s)" % (r[0], KIND_KEY[r[2].matters[0].c["kind"]], "/".join(map(str, r[2].matters[0].counts())))
        for r in rows if int(r[4]["matter.thin"])))
    print("GM13 titles: title_fallback worlds %d; repeated titles %s" % (sum(1 for r in rows if int(r[4]["matter.title_fallback"])), dup))
    for s, w, res, tables, meta, _b in rows:
        M = res.matters[0]
        print("  seed %3d  %-14s %-11s S %4d f%d  p%d r%d a%d k%d e%d  g %s  l %s  \"%s\"" % (
            s, KIND_KEY[M.c["kind"]], STATE_WORDS[M.c["state"]], M.c["S"], res.floor, *M.counts(),
            ",".join("%d:%d:%d" % d for d in res.dungeons) or "-", ",".join(KIND_KEY[x.c["kind"]] for x in res.matters[1:]) or "-",
            M.title))
    return 0


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    cmd = argv[1]
    opt = lambda name, dflt=None: argv[argv.index(name) + 1] if name in argv else dflt   # noqa: E731
    if cmd == "golden":
        text = golden_text(opt("--inputs", INPUTS))
        if "--check" in argv:
            with open(GOLDEN, encoding="utf-8") as f:
                same = f.read() == text
            print("golden: %s" % ("identical" if same else "DIFFERS"))
            return 0 if same else 1
        with open(GOLDEN, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote %s (%d lines)" % (GOLDEN, text.count("\n")))
        return 0
    if cmd == "check-world":
        return 1 if check_world(argv[2], opt("--cli"), opt("--out")) else 0
    if cmd == "candidates":
        w = load_world(argv[2])
        cands, skipped = candidates(w, shipped_tuning(), shipped_kind_data(), relaxed="--relaxed" in argv)
        for c in cands:
            print(cand_line(w, c))
        for c in finish(w, shipped_tuning(), shipped_kind_data(), k12(w) + k13(w))[0]:
            print("floor " + cand_line(w, c))
        print("candidates %d skipped %d" % (len(cands), skipped))
        return 0
    if cmd == "dump":
        w, res, tables, meta = world_result(argv[2])
        for c in res.cands:
            print(cand_line(w, c))
        print("\n".join(result_lines(tables, meta)))
        print("\n".join(block_lines(tables, meta)))
        print("\n".join(dossier_skeleton(tables)))
        return 0
    if cmd == "census":
        a, b = (opt("--seeds", "0-199").split("-") + ["0"])[:2]
        return census(opt("--dir", SWEEP), opt("--pattern", "%d.db"), range(int(a), int(b) + 1))
    if cmd == "grids":
        bad = check_grids()
        for b in bad:
            print(b)
        grids = parse_grids()
        print("grids: %d grids, %d expect lines, %d failures" % (len(grids), sum(len(g.expects) for g in grids), len(bad)))
        if "--print" in argv:
            for g in grids:
                if opt("--print") in (g.name, "all"):
                    print("\n".join("%s %s" % (g.name, l) for l in grid_result_lines(g)[0]))
        return 1 if bad else 0
    if cmd == "selfcheck":
        bad = check_grids()
        inputs = opt("--inputs", INPUTS)
        for name, _seed, _size in GOLDEN_CASES:
            bad += ["%s: %s" % (name, p) for p in reader_check(os.path.join(inputs, name + ".db"), os.path.join(OUT, "reader", name))]
        for b in bad:
            print(b)
        print("selfcheck: %d failures" % len(bad))
        return 1 if bad else 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except Fatal as e:
        print("fatal: %s" % e)
        sys.exit(1)
