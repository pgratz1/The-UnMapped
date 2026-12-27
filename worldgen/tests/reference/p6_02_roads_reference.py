#!/usr/bin/env python3
"""The test writer's independent reference for P6-02 roads, passes and the sea (docs/specs/p6-02-roads-passes-sea.md
r2; generator 0.44.0, schema 21, history report v23). Written from the spec, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_02_roads_reference.py golden [--check]
    python3 -B worldgen/tests/reference/p6_02_roads_reference.py vectors [NAME]
    python3 -B worldgen/tests/reference/p6_02_roads_reference.py fixtures [--check]
    python3 -B worldgen/tests/reference/p6_02_roads_reference.py check-world DB [--tuning shipped|small|sea|zero]
                                                                              [--data ROOT] [--replay]
    python3 -B worldgen/tests/reference/p6_02_roads_reference.py selfcheck

What it holds (reading T-1 of docs/reviews/p6-02-tests-notes.md):
  - the spec's constants, streams (10.1), race fields (10.2), the tuning `history.roads` with its bounds and four named
    checks (10.3), the catalogue (11.1: kinds 142 to 148 and the values `landing` and `gate` appended to 22, 71, 85),
    the templates, salience and summary flags (11.2), the stats keys (14.1 item 6);
  - the rules as pure functions: border classes and the river test (2), warmth and every chance of 6 and 7 (T2 and
    Q4), the land path search of 6.4 (multi-source Dijkstra on (cost, borders, id) with the predecessor tie-break, the
    works and the four refusals), the quay and the lane list of 7.1 (8-connected ocean BFS), the harbour motive, the
    voyage candidates of 7.2, the open-graph merge of 5.2, enrichment (9.2), the idle rule and the ending reasons (8),
    the gate of 9.7 (approach conditions 1 to 3, F, the siege's g_g and floored chance, the sack's floored sack_g and
    the value `gate`), the summary pins P_R (11.2);
  - the formula vectors of 20 (`vector <name> <count> <sha256>` in the golden; the C++ port
    worldgen/tests/history/p6_02_checks.hpp recomputes each);
  - the reader checks R1 to R13 (13.2) and the row invariants of 16 (items 1, 3, 4, 5, 7a in its property form, 8 and
    I0's rows) on a world file: `check-world`.
Not built (reading T-1): `check-world --replay` and the world cases of 20, which need the roads subsystem installed in
p3_conflict_reference.World's chain with the graph rebuild feeding peoples, conflict, alliances, relations and figures;
`--replay` exits 2 with a message and the golden's world cases read `case <name> PENDING`.
"""
import hashlib
import heapq
import os
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

# P6-03 (L-M1 of P1-07): the golden's constants are stamped with the current generator, which adds the road table
# (schema 22, one more page in an empty world) and stream 162 (derive.routes.wander); no rule here changes.
STAMP_045 = True
STAMP_046 = True   # P6-04 (L-M1): schema 23 (four derived tables), streams 163 and 164; no rule here changes
STAMP_047 = True   # P6-05 (L-M1): schema 24 (the table land_mark), one more page in an empty world; no rule here changes
STAMP_048 = True   # P6-04a (L-M1): schema 25 (the table dungeon_prize), one more page in an empty world; stream 165
STAMP_049 = True   # P6-06 (L-M1): schema 26 (the table spellbook), one more page in an empty world; no new stream
STAMP_050 = True   # P6-06a (L-M1): schema 27 (road.trace 4), no DDL change, the empty world's pages unchanged
STAMP_051 = True   # P6-07 (L-M1): schema 28 (five hook tables); no rule here changes
STAMP_053 = True   # P6-07a (L-M1): schema 29 (the table rock_district), one more page in an empty world, three more streams; no rule here changes
STAMP_060 = True   # P6-09d (L-M1): schema 35 unchanged, the version only
STAMP_063 = True   # P6-09e (L-M1): 0.63.0, schema 38
STAMP_062 = True   # P6-09b (L-M1): 0.62.0, schema 37
STAMP_061 = True   # P6-09a (L-M1 as L-A1): 0.61.0, schema 36
STAMP_059 = True   # P6-09 (L-M1): schema 35 (nine structure tables, two indexes), 98 pages in an empty world; no rule here changes
STAMP_058 = True   # P6-08d (L-M1): schema 34 (five sky tables), 86 pages in an empty world; no rule here changes
STAMP_057 = True   # P6-08a (L-M1): schema 33 (four new tables), six more pages in an empty world (81); no rule here changes
STAMP_056 = True   # P6-08c (L-M1): schema 32 (plan_kit columns), no new page; no rule here changes
STAMP_055 = True   # P6-08b (L-M1): schema 31 (plan_kit columns), no new page; no rule here changes
STAMP_054 = True   # P6-08 (L-M1): schema 30 (the tables plan_kit, plan_part, site_plan), four more pages in an empty world (75); no rule here changes
STAMP_052 = True   # P6-07b (L-M1): schema 28 unchanged; no rule here changes
VERSION = "0.63.0" if STAMP_063 else "0.62.0" if STAMP_062 else "0.61.0" if STAMP_061 else "0.60.0" if STAMP_060 else "0.59.0" if STAMP_059 else "0.58.0" if STAMP_058 else "0.57.0" if STAMP_057 else "0.56.0" if STAMP_056 else "0.55.0" if STAMP_055 else "0.54.0" if STAMP_054 else "0.53.0" if STAMP_053 else "0.52.0" if STAMP_052 else "0.51.0" if STAMP_051 else "0.50.0" if STAMP_050 else "0.49.0" if STAMP_049 else "0.48.0" if STAMP_048 else "0.47.0" if STAMP_047 else "0.46.0" if STAMP_046 else "0.45.0" if STAMP_045 else "0.44.0"
SCHEMA = 38 if STAMP_063 else 37 if STAMP_062 else 36 if STAMP_061 else 35 if STAMP_059 else 34 if STAMP_058 else 33 if STAMP_057 else 32 if STAMP_056 else 31 if STAMP_055 else 30 if STAMP_054 else 29 if STAMP_053 else 28 if STAMP_051 else 27 if STAMP_050 else 26 if STAMP_049 else 25 if STAMP_048 else 24 if STAMP_047 else 23 if STAMP_046 else 22 if STAMP_045 else 21
HEADER = "# worldgen history v24"   # P6-09a (L-M1 as L-A1): v24 (P6-02: v23)
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-02-roads.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "roads")

ONE = 1 << 32
CIV, SETTLEMENT, REGION, SITE = 3, 4, 5, 9
P31 = 1 << 31                       # 11.1's "2^31"

STREAMS = ("hist.roads.build", "hist.roads.harbour", "hist.roads.voyage")   # 10.1: 159 to 161
STREAM_COUNT = 165 if STAMP_048 else 164 if STAMP_046 else 162 if STAMP_045 else 161
KIND_COUNT = 149   # P6-09a 8.1 (L-M1 as L-A1): 148 until 0.60.0
SITE_HARBOUR = 10
SITE_ENDING_LOST, SITE_ENDING_FELL = 4, 5
GLYPH_HARBOUR = 28 - 1              # 14.4: glyph 27; the next free is 28
GROUP_ROADS = 12
ALL_GROUPS = 0x1FFF
NEXT = dict(site_kind=11, glyph=28, group=13)
SUMMARY_ROADS_PINNED = 8            # 11.2 (L-R13: was 6)
SUMMARY_FIRST_ROADS_PINNED = 4      # L-R13: each realm's first road, after the sea and rare works
SUMMARY_ROADS_MAX = 8               # 14.1 item 2
SUMMARY_LINES_MAX = 800             # 14.1 item 7
ROAD_EVENTS_MAX = 250               # 16 item 8
EMPTY_WORLD_PAGES = 112 if STAMP_063 else 108 if STAMP_062 else 98 if STAMP_059 else 86 if STAMP_058 else 81 if STAMP_057 else 75 if STAMP_054 else 71 if STAMP_053 else 70 if STAMP_051 else 63 if STAMP_049 else 62 if STAMP_048 else 61 if STAMP_047 else 60 if STAMP_046 else 56 if STAMP_045 else 55   # 13.1 (P6-03: the road table; P6-04: four tables)
GATE_FLOOR_FIXED = 200              # 10.3: Paul's floor, not a calibration lever

MOTIVE_WORDS = ("trade", "opening", "realm", "pass")          # 6.1 codes 1 to 4
HARBOUR_MOTIVES = ("alone", "trade", "sea")                    # 7.1 codes 1 to 3
REASON_WORDS = ("ruined", "lost", "ended", "idle")             # 8: reason 0 to 3
EDGE_BORDER, EDGE_ROAD, EDGE_SEA_ROUTE, EDGE_LANE = 0, 1, 2, 3

# 11.1: (id, key, region, settlement, roles (role, type, min, max), values (key, lo, hi))
KINDS = (
    (142, "road_built", 1, 1,
     (("builder", CIV, 1, 1), ("partner", CIV, 0, 1), ("from", SETTLEMENT, 1, 1), ("to", SETTLEMENT, 1, 1),
      ("region", REGION, 2, 16)),
     (("motive", 1, 4), ("borders", 1, 15), ("bridges", 0, 15), ("passes", 0, 15), ("cuts", 0, 15), ("works", 0, 3),
      ("telling", 0, 2), ("opener", 0, 10))),   # L-R12: opener seq 8
    (143, "pass_improved", 1, 0, (("builder", CIV, 1, 1), ("region", REGION, 2, 2)),
     (("pass", 1, P31), ("capped", 0, 1), ("telling", 0, 2))),
    (144, "harbour_built", 1, 1, (("civilization", CIV, 1, 1), ("settlement", SETTLEMENT, 1, 1), ("site", SITE, 1, 1)),
     (("motive", 1, 3), ("telling", 0, 2))),
    (145, "voyage", 1, 0,
     (("civilization", CIV, 1, 1), ("site", SITE, 1, 1), ("settlement", SETTLEMENT, 1, 1), ("met", CIV, 0, 4)),
     (("landmass", 1, P31), ("distance", 1, 4096), ("peopled", 0, 1), ("telling", 0, 2))),
    (146, "landfall", 1, 1, (("civilization", CIV, 1, 1), ("settlement", SETTLEMENT, 1, 1), ("site", SITE, 1, 1)),
     (("landmass", 1, P31), ("peopled", 0, 1), ("telling", 0, 2))),
    (147, "sea_route_opened", 1, 1,
     (("builder", CIV, 1, 1), ("partner", CIV, 1, 1), ("from", SETTLEMENT, 1, 1), ("to", SETTLEMENT, 1, 1),
      ("site", SITE, 2, 2)),
     (("distance", 1, 4096), ("telling", 0, 2))),
    (148, "road_abandoned", 1, 1,
     (("builder", CIV, 1, 1), ("partner", CIV, 0, 1), ("from", SETTLEMENT, 1, 1), ("to", SETTLEMENT, 1, 1)),
     (("reason", 0, 3), ("way", 1, 2), ("years", 0, P31), ("telling", 0, 2))),
)
KEY = {k[0]: k[1] for k in KINDS}
K = {k[1]: k[0] for k in KINDS}
ROAD_KEYS = tuple(k[1] for k in KINDS)
# 11.1: (kind, key, seq, value, lo, hi), landing first then gate on each
APPENDED = ((22, "battle", 4, "landing", 0, 1), (71, "allied_battle", 5, "landing", 0, 1),
            (85, "battle_led", 5, "landing", 0, 1), (22, "battle", 5, "gate", 0, 6),
            (71, "allied_battle", 6, "gate", 0, 6), (85, "battle_led", 6, "gate", 0, 6))
BATTLE_KEYS = ("battle", "battle_at_pass", "allied_battle", "battle_led")   # 22, 23, 71, 85
GATE_KEYS = ("battle", "allied_battle", "battle_led")                       # 22, 71, 85
PROMOTION_KEYS = ("became_village", "became_town", "became_city")           # 7, 8, 9

SALIENCE = {142: 30, 143: 35, 144: 30, 145: 40, 146: 55, 147: 30, 148: 15}
SUMMARY = {142: True, 143: True, 144: True, 145: True, 146: True, 147: True, 148: False}
# L-R12: the two eleven-word choices of 142, word i for value `opener` i
OPENER_WORDS = ("for the trade between them, ", "as goods began to pass between them, ",
                "that its merchants might travel in safety, ", "for the trade between them, ",
                "to carry the wares of its forges to market, ", "seeking trade beyond the heights, ",
                "to open its hold to the world beyond, ", "to bind its realm together, ",
                "to join its halls beneath the mountains, ", "to master the pass, ", "to hold the high pass, ")
OPENER_VERBS = ("built a road", "laid a road", "raised a road", "hewed a road of cut stone", "laid a way of fitted stone",
                "built a road", "delved a way", "built a road", "cut a road of stone", "raised a road",
                "hewed a road of cut stone")
TEMPLATES = {
    142: "{opener?" + "|".join(OPENER_WORDS) + "}{builder}{partner:with} {opener?" + "|".join(OPENER_VERBS) +
         "} from {from} to {to}{works?|, bridging the rivers on its way|, over the pass|, cutting a way through the "
         "heights}.",   # L-R10, L-R12
    143: "{builder} {telling?made a road over|widened the way over|paved the way over} the pass between "
         "{region:all}{capped?, high among the peaks|}.",
    144: "{motive?|alone on its shores, |for its trade across the water, |looking to the sea, }{civilization} "
         "{telling?built|raised|founded} {site} at {settlement}.",
    145: "{telling?ships|sailors|a fleet} of {civilization} sailed from {site} to {@region}{peopled?, and met |, and "
         "found an empty shore}{met:all}.",
    146: "{telling?landing from |coming ashore from |crossing the sea from }{site}, {civilization} founded "
         "{settlement}{peopled? on a shore where others dwelt|, the first of its people in those lands}.",
    147: "{builder} and {partner} opened a sea route between {from} and {to}{telling?, their ships plying the water| "
         "for their trade|}.",
    148: "{way?the road|the sea route} between {from} and {to} {reason?was abandoned when its town fell|was given up "
         "when its town was lost|fell out of use when its realm ended|fell into disuse}.",
}
LANDING_CLAUSE = "{landing?, having crossed the sea|}"
GATE_CLAUSE = ("{gate?|, holding the gates of the hold|, and the delved gates stood|, forcing the gates of the hold|, "
               "and the delved gates were broken||}")
PROMO_OPENER = "{@causes:road_built=trade on its road,sea_route_opened=trade by sea|With |, }"
# 11.2: (choice key, words) of each template; a choice of two words renders word 1 for value 1, word 2 otherwise
STRUCTURE = {142: (("opener", 11), ("works", 4)), 143: (("telling", 3), ("capped", 2)),
             144: (("motive", 4), ("telling", 3)), 145: (("telling", 3), ("peopled", 2)),
             146: (("telling", 3), ("peopled", 2)), 147: (("telling", 3),), 148: (("way", 2), ("reason", 4))}

# 10.2: (field, lo, hi, dwarf, human, elf, orc, goblin, faerie)
RACE_ORDER = ("dwarf", "human", "elf", "orc", "goblin", "faerie")
RACE_FIELDS = (("road_permille", 0, 1000, (1000, 600, 300, 300, 150, 50)),
               ("sea_permille", 0, 1000, (50, 700, 500, 300, 150, 100)),
               ("gate_defense_permille", 0, 1000, (350, 0, 0, 0, 0, 0)))
GATE_DWARF_RANGE = (200, 600)       # 17.3: calibration keeps the dwarves' value within this; other races stay 0

# 10.3: (name, lo, hi, start), all required, in this order; harbour_forms last
FIELDS = (
    ("enabled", 0, 1, 1), ("road_cost", 1, 10, 1), ("bridge_build", 1, 100, 3), ("pass_build", 1, 100, 4),
    ("cut_build", 1, 100, 8), ("cut_max_height", 0, 1000000, 12500), ("cuts_max", 0, 15, 2),
    ("road_max_borders", 1, 15, 6), ("road_max_cost", 1, 1000, 24), ("road_min_disposition", -2000, 2000, -100),
    ("road_full_disposition", -2000, 2000, 150), ("road_after_war_years", 0, 100000, 50),
    ("trade_road_permille", 0, 1000, 30), ("opening_permille", 0, 1000, 10), ("realm_road_permille", 0, 1000, 4),
    ("pass_road_permille", 0, 1000, 10), ("realm_road_hops", 1, 16, 3), ("realm_roads_max", 0, 16, 2),
    ("roads_max", 0, 16, 6), ("idle_years", 1, 100000, 300), ("road_memory", 0, 1000, 20),
    ("rich_permille", 0, 1000, 150), ("rich_max_permille", 0, 1000, 300), ("coast_min_cells", 1, 100000000, 32),
    ("sail_cells", 1, 4096, 160), ("sea_cost", 1, 100, 3), ("harbour_permille", 0, 1000, 8),
    ("harbour_alone_permille", 0, 10000, 3000), ("harbour_trade_permille", 0, 10000, 2000),
    ("harbour_kind_min", 1, 5, 2), ("harbour_min_years", 0, 100000, 100), ("harbours_max", 0, 8, 2), ("voyages_first", 0, 8, 2),
    ("voyage_permille", 0, 1000, 20), ("landing_defense", 0, 10000, 600), ("gate_floor_permille", 0, 500, 200),
)
FIELD_NAMES = tuple(f[0] for f in FIELDS) + ("harbour_forms",)
HARBOUR_FORMS = ("{settlement} Harbour", "The Quays of {settlement}", "{settlement} Haven")
FORMS_MIN, FORMS_MAX, FORM_LEN = 1, 4, 64

STATS_KEYS = ("roads_built", "roads_open_at_end", "roads_abandoned", "passes_improved", "cuts", "bridges",
              "roads_by_race", "routes_working_at_end", "harbours_built", "harbours_at_end", "voyages", "landfalls",
              "sea_routes", "landings", "battles_citing_roads", "gate_battles", "gate_battles_won_by_attacker",
              "built_way_battles_other", "built_way_battles_other_won_by_attacker", "gate_sieges", "gate_sacks",
              "promotions_by_trade", "enriched_settlements_at_end", "landmasses_peopled_at_end", "road_events",
              "road_summary_pinned")

# 19.4: the fixtures, edits over game/data/history/roads.toml (reading T-2: over the shipped content, as FA-04's)
SMALL_EDITS = dict(trade_road_permille=300, opening_permille=200, realm_road_permille=150, pass_road_permille=300,
                   realm_road_hops=2, idle_years=100, harbour_permille=200, voyage_permille=200, voyages_first=4)
SEA_EDITS = dict(SMALL_EDITS, sail_cells=600, harbour_alone_permille=10000, coast_min_cells=8)
ZERO_EDITS = dict(enabled=0)
FIXTURES = {"roads-small": SMALL_EDITS, "roads-sea": SEA_EDITS, "zero": ZERO_EDITS}
FIXTURE_HEAD = {
    "roads-small": "19.4 roads-small: roads of every motive, passes, cuts and harbours in 512 worlds",
    "roads-sea": "19.4 roads-sea: roads-small with a long sailing range, for voyages, landfalls, landings and sea routes",
    "zero": "19.4 zero: the shipped tuning with the roads off (I0, 16 item 9)",
}
ROADS_SEA_W = 8   # 19.4: the roads-sea seed W (round two: harbours, peopled voyages, a landfall, sea routes, landings)
GOLDEN_CASES = ([("roads-small-%d-512" % s, "roads-small", s, 512) for s in range(5)] +
                [("roads-sea-W-512", "roads-sea", ROADS_SEA_W, 512), ("zero-0-512", "zero", 0, 512),
                 ("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024)])


def defaults():
    t = {n: s for n, _lo, _hi, s in FIELDS}
    t["harbour_forms"] = list(HARBOUR_FORMS)
    return t


def tuning_named(name):
    t = defaults()
    if name != "shipped":
        t.update(FIXTURES[name])
    return t


# ---------------------------------------------------------------------------
# 10.3: the checks
# ---------------------------------------------------------------------------

def tuning_messages(t):
    """10.3's bounds and the four named checks, in the loader's forms (integration G-2: `'history.roads.<f>' is <x>;
    expected an integer from <lo> to <hi>`, and the named checks with no `roads ` prefix)."""
    out = []
    for name, lo, hi, _s in FIELDS:
        if name not in t:
            out.append("history.roads %s is missing" % name)
        elif not (lo <= t[name] <= hi):
            # integration G-2: the loader's form
            out.append("'history.roads.%s' is %d; expected an integer from %d to %d" % (name, t[name], lo, hi))
    forms = t.get("harbour_forms")
    if forms is None:
        out.append("history.roads harbour_forms is missing")
        forms = []
    elif not (FORMS_MIN <= len(forms) <= FORMS_MAX):
        out.append("history.roads harbour_forms holds %d strings" % len(forms))
    if t.get("road_min_disposition", 0) >= t.get("road_full_disposition", 1):
        out.append("road_min_disposition %d is not below road_full_disposition %d"
                   % (t["road_min_disposition"], t["road_full_disposition"]))
    for i, f in enumerate(forms):
        if f.count("{settlement}") != 1:
            out.append("harbour_forms[%d] '%s' must contain {settlement} once" % (i, f))
    if t.get("pass_build", 0) > t.get("road_max_cost", 1000):
        out.append("pass_build %d is above road_max_cost %d" % (t["pass_build"], t["road_max_cost"]))
    if t.get("rich_permille", 0) > t.get("rich_max_permille", 1000):
        out.append("rich_permille %d is above rich_max_permille %d" % (t["rich_permille"], t["rich_max_permille"]))
    return out


def _tv(v):
    if isinstance(v, (list, tuple)):
        return "[" + ", ".join('"%s"' % x for x in v) + "]"
    return str(v)


def toml_text(name, edits):
    lines = ["# P6-02 %s." % FIXTURE_HEAD[name],
             "# Edits over game/data/history/roads.toml (history.roads); written by",
             "# worldgen/tests/reference/p6_02_roads_reference.py fixtures (never from C++ output)."]
    for k in FIELD_NAMES:
        if k in edits:
            lines.append("%s = %s" % (k, _tv(edits[k])))
    return "\n".join(lines) + "\n"


def read_fixture(path):
    with open(path, "rb") as f:
        return tomllib.load(f)


def data_tuning(root):
    """history.roads of a data root (None when the root has no roads.toml) and the race fields by race key."""
    p = os.path.join(root, "history", "roads.toml")
    t = None
    if os.path.exists(p):
        with open(p, "rb") as f:
            d = tomllib.load(f)
        t = d.get("history", {}).get("roads", d)
    races = {}
    rd = os.path.join(root, "races")
    if os.path.isdir(rd):
        for fn in sorted(os.listdir(rd)):
            if fn.endswith(".toml"):
                with open(os.path.join(rd, fn), "rb") as f:
                    d = tomllib.load(f)
                rec = d.get("race", d)
                if isinstance(rec, dict) and len(rec) == 1 and isinstance(next(iter(rec.values())), dict):
                    rec = next(iter(rec.values()))
                races[fn[:-5]] = {k: rec.get(k, 0) for k, *_r in RACE_FIELDS}
    return t, races


# ---------------------------------------------------------------------------
# Draws and chances (P5-04 3)
# ---------------------------------------------------------------------------

def D(seed, stream, year, a, b, k):
    import p3_names_reference as pnr
    return pnr.draw_named(seed, stream, year, a, b, k)


def chance_pm(u, p):
    return (u >> 32) < min(ONE, p * ONE // 1000)


def q4(p, L):
    """6.2: min(1000, p x L) in a quiet step of L years; p in a tick step (L None)."""
    return p if L is None else min(1000, p * L)


def clamp(x, lo, hi):
    return max(lo, min(hi, x))


def warmth(d, dmin, dfull):
    """2: wr(x, y)."""
    return clamp((d - dmin) * 1000 // (dfull - dmin), 0, 1000)


def trade_p(t, road_pm, wr, L=None):
    return q4(t["trade_road_permille"] * road_pm // 1000 * wr // 1000, L)


def opening_p(t, road_pm, wr, L=None):
    return q4(t["opening_permille"] * road_pm // 1000 * wr // 1000, L)


def realm_p(t, road_pm, L=None):
    return q4(t["realm_road_permille"] * road_pm // 1000, L)


def pass_p(t, road_pm, L=None):
    return q4(t["pass_road_permille"] * road_pm // 1000, L)


def harbour_p(t, sea_pm, factor, L=None):
    return q4(min(1000, t["harbour_permille"] * sea_pm // 1000 * factor // 1000), L)


def voyage_p(t, sea_pm, L=None):
    return q4(t["voyage_permille"] * sea_pm // 1000, L)


def telling(a, Y, n=3):
    return (a + Y) % n


def road_opener(motive, tell, hewn):
    """L-R12: the 142's `opener` from its motive, its telling and whether the builder's race delves (hewn: the race's
    gate_defense_permille > 0). Motive 1: telling (hewn: 3 + telling mod 2); motive m of 2 to 4: 2m + 1 (+1 hewn)."""
    if motive == 1:
        return 3 + tell % 2 if hewn else tell
    return 2 * motive + 1 + (1 if hewn else 0)


# ---------------------------------------------------------------------------
# 2, 6.4: borders and the land path
# ---------------------------------------------------------------------------

def border_class(b):
    """2: 'walk', 'pass' or 'closed' of a border dict (walk_pairs, pass_id)."""
    if b["walk_pairs"] > 0:
        return "walk"
    return "pass" if b["pass_id"] > 0 else "closed"


def is_river(b, share_pm):
    """2: P3-05's large-river test."""
    return b["length_m"] > 0 and b["river_pairs"] * 16 * 1000 >= share_pm * b["length_m"]


def base_cost(b, pt):
    """4.1: P3-05's border_cost (None: no edge). pt: pass_cost, river_cost, river_border_share_permille."""
    c = border_class(b)
    if c == "closed":
        return None
    cost = 1 if c == "walk" else pt["pass_cost"]
    if is_river(b, pt["river_border_share_permille"]):
        cost += pt["river_cost"]
    return cost


def build_arc(b, in_b, t, share_pm):
    """6.4's table: (w, works) with works None, 'bridge', 'pass' or 'cut'; None when there is no arc."""
    if in_b:
        return t["road_cost"], None
    c = border_class(b)
    if c == "walk":
        return (t["bridge_build"], "bridge") if is_river(b, share_pm) else (t["road_cost"], None)
    if c == "pass":
        return t["pass_build"], "pass"
    if b["low_dm"] <= t["cut_max_height"]:
        return t["cut_build"], "cut"
    return None


def works_of(cuts, passes, bridges):
    return 3 if cuts > 0 else 2 if passes > 0 else 1 if bridges > 0 else 0


def search(borders, owner, allowed, S, T, B, t, share_pm):
    """6.4: multi-source Dijkstra. borders: {(a, b): dict}, a < b; owner: {region: civ}; allowed: the owners a region may
    have to be entered; S, T: region sets; B: the set of built (a, b). Returns a dict with `refused` (None, 'none',
    'zero', 'borders', 'cost' or 'cuts'), the path and its counts."""
    adj = {}
    for (a, b), row in sorted(borders.items()):
        arc = build_arc(row, (a, b) in B, t, share_pm)
        if arc is None:
            continue
        adj.setdefault(a, []).append((b, arc[0]))
        adj.setdefault(b, []).append((a, arc[0]))
    best = {}
    heap = []
    for s in sorted(S):
        best[s] = (0, 0, 0)
        heapq.heappush(heap, (0, 0, s))
    settled = set()
    end = None
    while heap:
        c, n, v = heapq.heappop(heap)
        if v in settled or best[v][:2] != (c, n):
            continue
        settled.add(v)
        if v in T:
            end = v
            break
        for w, wt in sorted(adj.get(v, [])):
            if w in settled or owner.get(w, 0) not in allowed:
                continue
            cand = (c + wt, n + 1, v)
            if w not in best or cand < best[w]:
                old = best.get(w)
                best[w] = cand
                if old is None or old[:2] != cand[:2]:
                    heapq.heappush(heap, (cand[0], cand[1], w))
    out = dict(refused=None, path=[], cost=0, borders=0, bridges=0, passes=0, cuts=0, works=0)
    if end is None:
        out["refused"] = "none"
        return out
    path = [end]
    while best[path[-1]][2] != 0:
        path.append(best[path[-1]][2])
    path.reverse()
    out["path"] = path
    out["cost"] = best[end][0]
    out["borders"] = len(path) - 1
    for u, v in zip(path, path[1:]):
        k = (min(u, v), max(u, v))
        _w, wk = build_arc(borders[k], k in B, t, share_pm)
        if wk == "bridge":
            out["bridges"] += 1
        elif wk == "pass":
            out["passes"] += 1
        elif wk == "cut":
            out["cuts"] += 1
    out["works"] = works_of(out["cuts"], out["passes"], out["bridges"])
    if out["borders"] == 0:
        out["refused"] = "zero"
    elif out["borders"] > t["road_max_borders"]:
        out["refused"] = "borders"
    elif out["cost"] > t["road_max_cost"]:
        out["refused"] = "cost"
    elif out["cuts"] > t["cuts_max"]:
        out["refused"] = "cuts"
    return out


def end_town(towns):
    """6.4 Ends: the largest population, then the smaller id. towns: [(id, population)]."""
    return min(towns, key=lambda s: (-s[1], s[0]))[0] if towns else 0


# ---------------------------------------------------------------------------
# 7.1, 7.2: quays, lane lists, harbour motives, voyages
# ---------------------------------------------------------------------------

OCEAN = 3


def nb8(N, i):
    x, y = i % N, i // N
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if (dx or dy) and 0 <= x + dx < N and 0 <= y + dy < N:
                yield (y + dy) * N + x + dx


def quay(N, water, cell, port_radius):
    """7.1: the land cell with an ocean 8-neighbour within Chebyshev port_radius + 1 of the town's cell, of smallest
    (distance, index); -1 when none."""
    cx, cy = cell % N, cell // N
    r = port_radius + 1
    best = None
    for y in range(max(0, cy - r), min(N, cy + r + 1)):
        for x in range(max(0, cx - r), min(N, cx + r + 1)):
            i = y * N + x
            if water[i] != 0 or not any(water[j] == OCEAN for j in nb8(N, i)):
                continue
            k = (max(abs(x - cx), abs(y - cy)), i)
            if best is None or k < best:
                best = k
    return -1 if best is None else best[1]


def lane_list(N, water, region, q, sail, coastal):
    """7.1 Λ(q): [(C, reach)] ascending C, C coastal and != R(q)."""
    dist = {}
    queue = []
    for j in sorted(nb8(N, q)):
        if water[j] == OCEAN and j not in dist:
            dist[j] = 1
            queue.append(j)
    h = 0
    while h < len(queue):
        o = queue[h]
        h += 1
        if dist[o] < sail:
            for j in sorted(nb8(N, o)):
                if water[j] == OCEAN and j not in dist:
                    dist[j] = dist[o] + 1
                    queue.append(j)
    reach = {}
    for o, dd in dist.items():
        for j in nb8(N, o):
            c = region[j]
            if c != 0 and (c not in reach or dd < reach[c]):
                reach[c] = dd
    rq = region[q]
    return sorted((c, r) for c, r in reach.items() if c != rq and coastal(c))


def harbour_motive(alone, other_landmass, trade_event):
    """7.1: (motive, factor key) or None. alone: no other realm on H(c); other_landmass: Λ holds a region of another
    landmass; trade_event: the smallest such pair's trade_opened, or 0."""
    if alone and other_landmass:
        return 1, "harbour_alone_permille"
    if trade_event:
        return 2, "harbour_trade_permille"
    if other_landmass:
        return 3, None
    return None


def voyage_candidates(lanes, landmass_of, home, voyaged):
    """7.2: the candidate landmasses ordered by (min reach, label), and for each C* = the region of smallest (reach, id)."""
    best = {}
    for c, r in lanes:
        L = landmass_of[c]
        if L == home or L in voyaged:
            continue
        if L not in best or (r, c) < best[L]:
            best[L] = (r, c)
    return [(L, best[L][1], best[L][0]) for L in sorted(best, key=lambda L: (best[L][0], L))]


# ---------------------------------------------------------------------------
# 5.2: the open graph
# ---------------------------------------------------------------------------

def merge_graph(edges):
    """5.2: edges [(u, v, cost, kind, event)] both directions; per ordered pair the smallest (cost, kind, event);
    lists sorted by v. Returns {u: [(v, cost, kind, event)]}."""
    best = {}
    for u, v, c, k, e in edges:
        for a, b in ((u, v), (v, u)):
            x = (c, k, e)
            if (a, b) not in best or x < best[(a, b)]:
                best[(a, b)] = x
    g = {}
    for (a, b), (c, k, e) in sorted(best.items()):
        g.setdefault(a, []).append((b, c, k, e))
    return g


# ---------------------------------------------------------------------------
# 8, 9.1, 9.2: endings, idle, enrichment
# ---------------------------------------------------------------------------

def ending_reason(ended, ruined, lost, idle_due):
    """8: the first reason that holds, or None."""
    if ended:
        return 2
    if ruined:
        return 0
    if lost:
        return 1
    if idle_due:
        return 3
    return None


def idle_due(start, Y, idle_years):
    return start is not None and Y - start >= idle_years


def enrich(W, rich, rich_max):
    return min(rich_max, rich * W)


def enriched_share(share, e):
    return share * (1000 + e) // 1000


# ---------------------------------------------------------------------------
# 9.7: the gate
# ---------------------------------------------------------------------------

def win_p(A, D_, dv, mx, my):
    """FA-04a 1.3: led_battle_permille_of."""
    a2 = A * mx // 1000
    d1 = D_ * dv // 1000
    d2 = d1 * my // 1000
    return a2 * 1000 // (a2 + d2) if a2 + d2 > 0 else 500


def gate_battle(A, D_, dv, G, mx, my, floor):
    """9.7: (p_0, p_g, F)."""
    p0 = win_p(A, D_, dv, mx, my)
    pg = win_p(A, D_, dv + G, mx, my)
    return p0, pg, max(pg, min(p0, floor))


def siege_p(left, garrison):
    s = left + garrison
    return left * 1000 // s if s > 0 else 0


def gate_siege(left, garrison, G, floor):
    """9.7: (g_g, ps)."""
    gg = garrison * (1000 + G) // 1000
    return gg, max(siege_p(left, gg), min(siege_p(left, garrison), floor))


def gate_sack(sack_pm, G, floor):
    """9.7: (sack_g, chance); sack_pm already capped at 1000."""
    sg = sack_pm * 1000 // (1000 + G)
    return sg, max(sg, min(sack_pm, floor))


def over_built_way(frm, region, edge_kind, edge_event, cls, base_reach_cost):
    """9.7 conditions 1 to 3 (cls: the class of the (from, region) border row, None when none;
    base_reach_cost: reach_from(base graph, presence(x), h).cost of the region, -1 unreachable)."""
    if frm == region:
        return False
    if not (edge_kind == EDGE_ROAD or (edge_kind == EDGE_BORDER and edge_event > 0 and cls == "closed")):
        return False
    return base_reach_cost == -1


def gate_value(over, G, y_won, region, Y):
    if not over:
        return 0
    t = (region + Y) % 2
    if G > 0:
        return 1 + t if y_won else 3 + t
    return 5 if y_won else 6


def reach_within(adj, presence, h):
    """P3-06 5.1 reach_from's reachability: a region reachable from `presence` within h borders (cost -1 otherwise)."""
    seen = set(presence)
    frontier = sorted(presence)
    for _ in range(h):
        nxt = []
        for u in frontier:
            for v in adj.get(u, ()):
                if v not in seen:
                    seen.add(v)
                    nxt.append(v)
        frontier = sorted(nxt)
    return seen


# ---------------------------------------------------------------------------
# 11.2: summary pins
# ---------------------------------------------------------------------------

def summary_pins(evs):
    """11.2 P_R as amended by L-R13. evs [(id, key, civ, cuts)], civ the builder of a 142 (the civilization or builder
    otherwise), cuts the 142's `cuts` (0 for other kinds). Part 1: every 146, 147, 143 and 142 with cuts > 0 in
    ascending id while fewer than SUMMARY_ROADS_PINNED are taken; part 2: in ascending id each realm's earliest 142 (a
    builder's later 142 is never a candidate), skipped when taken in part 1, while fewer than
    SUMMARY_FIRST_ROADS_PINNED are added by part 2."""
    out = []
    evs = sorted(evs)
    for e, k, _c, cuts in evs:
        if len(out) >= SUMMARY_ROADS_PINNED:
            break
        if k in ("landfall", "sea_route_opened", "pass_improved") or (k == "road_built" and (cuts or 0) > 0):
            out.append(e)
    seen = set()
    added = 0
    for e, k, c, _cuts in evs:
        if k != "road_built" or c in seen:
            continue
        seen.add(c)
        if e in out:
            continue
        if added >= SUMMARY_FIRST_ROADS_PINNED:
            break
        out.append(e)
        added += 1
    return out


def choice_words(t, key):
    a = t.find("{" + key + "?")
    if a < 0:
        return 0
    depth, n = 0, 1
    for ch in t[a:]:
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return n
        elif ch == "|" and depth == 1:
            n += 1
    return -1


def battle_template_044(t):
    """11.2: the 0.43.0 template of 22, 71 or 85 with `landing` then `gate` before the final full stop."""
    if LANDING_CLAUSE in t:
        return t
    assert t.endswith(".")
    return t[:-1] + LANDING_CLAUSE + GATE_CLAUSE + "."


def promotion_template_044(t):
    return t if t.startswith(PROMO_OPENER) else PROMO_OPENER + t


def data_templates(root=None):
    with open(os.path.join(root or os.path.join(REPO, "game", "data"), "history", "report.toml"), "rb") as f:
        return {x["kind"]: x["template"] for x in tomllib.load(f)["history"]["report"]["events"]}


def templates_044(root=None):
    """The templates this stage sets or amends: 142 to 148 (11.2); 7, 8, 9, 22, 71, 85 from the 0.43.0 root's rows."""
    ev = data_templates(root)
    out = dict(TEMPLATES)
    for kid, key in ((7, "became_village"), (8, "became_town"), (9, "became_city")):
        out[kid] = promotion_template_044(ev[key])
    for kid, key in ((22, "battle"), (71, "allied_battle"), (85, "battle_led")):
        out[kid] = battle_template_044(ev[key])
    return out


# ---------------------------------------------------------------------------
# Vectors (20): hand-made inputs, each generator also in the C++ port (p6_02_checks.hpp)
# ---------------------------------------------------------------------------

VEC_SEED = 42
PT = dict(pass_cost=3, river_cost=2, river_border_share_permille=500)   # P3-05's shipped values, as the vectors' input


def _j(xs):
    return " ".join(str(x) for x in xs)


def vec_border(a, b, k):
    """The hand-made border (a, b) of variant k: class by (7a + 3b + k) mod 6: 0, 1 walk; 2 walk on a river; 3 pass;
    4 pass on a river; 5 closed, low (k even) or high (k odd); pass ids 10a + b; low_dm 12500 or 12501."""
    c = (7 * a + 3 * b + k) % 6
    row = dict(length_m=1000, low_dm=0, walk_pairs=0, river_pairs=0, pass_id=0)
    if c in (0, 1, 2):
        row["walk_pairs"] = 5
    if c in (3, 4):
        row["pass_id"] = 10 * a + b
    if c in (2, 4):
        row["river_pairs"] = 32          # 32 x 16 x 1000 >= 500 x 1000
    elif c in (0, 3):
        row["river_pairs"] = 31          # 31 x 16000 = 496000 < 500000: not a river
    if c == 5:
        row["low_dm"] = 12500 if k % 2 == 0 else 12501
    return row


def vec_grid(W, H, k):
    borders = {}
    for y in range(H):
        for x in range(W):
            r = y * W + x + 1
            if x + 1 < W:
                borders[(r, r + 1)] = vec_border(r, r + 1, k)
            if y + 1 < H:
                borders[(r, r + W)] = vec_border(r, r + W, k)
    return borders


def vec_owner(n, k):
    """Owners of 1..n: (5r + k) mod 4 -> 0 nobody, 1 builder, 2 partner, 3 another realm."""
    return {r: (5 * r + k) % 4 for r in range(1, n + 1)}


SEARCH_LIMITS = ((6, 24, 2), (3, 10, 0), (15, 1000, 15), (15, 6, 15))
SEARCH_GRIDS = ((3, 3), (4, 3), (5, 4), (6, 5))


def search_cases():
    """(label, borders, owner, allowed, S, T, B, t)."""
    out = []
    for W, H in SEARCH_GRIDS:
        n = W * H
        for k in range(6):
            borders = vec_grid(W, H, k)
            owner = vec_owner(n, k)
            B = {key for key in borders if (key[0] + key[1] + k) % 7 == 0}
            for li, (mb, mc, mx) in enumerate(SEARCH_LIMITS):
                t = dict(defaults(), road_max_borders=mb, road_max_cost=mc, cuts_max=mx)
                for mode in (0, 1, 2):
                    if mode == 0:     # motives 1 and 2: S = 1 (and 2), T = n (and n - 1)
                        S, T, allowed = {1, 2} if k % 2 else {1}, {n, n - 1} if k % 3 == 0 else {n}, {0, 1, 2}
                    elif mode == 1:   # motive 3: own or nobody's land
                        S, T, allowed = {1}, {n}, {0, 1}
                    else:             # S meets T: 0 borders
                        S, T, allowed = {1, n}, {n}, {0, 1, 2}
                    out.append(("%d %d %d %d %d" % (W, H, k, li, mode), borders, owner, allowed, S, T, B, t))
    return out


def _search_line(label, res):
    if res["refused"] == "none":
        return "%s -> none" % label
    return "%s -> %s path %s cost %d borders %d bridges %d passes %d cuts %d works %d" % (
        label, res["refused"] or "ok", _j(res["path"]), res["cost"], res["borders"], res["bridges"], res["passes"],
        res["cuts"], res["works"])


def tie_cases():
    """Hand-made ties: (label, borders, S, T). walk borders cost 1, river walk 3 (bridge), pass 4."""
    walk = dict(length_m=1000, low_dm=0, walk_pairs=5, river_pairs=0, pass_id=0)
    river = dict(walk, river_pairs=40)
    pas = dict(length_m=1000, low_dm=0, walk_pairs=0, river_pairs=0, pass_id=7)
    return [
        ("diamond", {(1, 2): walk, (1, 3): walk, (2, 4): walk, (3, 4): walk}, {1}, {4}),
        ("late-smaller-pred", {(1, 2): river, (1, 3): walk, (2, 4): walk, (3, 4): river}, {1}, {4}),
        ("cheaper-longer", {(1, 2): pas, (2, 5): walk, (1, 3): walk, (3, 4): walk, (4, 5): walk}, {1}, {5}),
        ("fewer-borders", {(1, 2): river, (2, 5): walk, (1, 3): walk, (3, 4): walk, (4, 6): walk, (5, 6): walk}, {1},
         {5}),
        ("two-sources", {(1, 3): walk, (2, 3): walk, (3, 4): walk}, {1, 2}, {4}),
        ("two-targets", {(1, 2): walk, (2, 3): walk, (2, 4): walk}, {1}, {3, 4}),
    ]


# The 32 x 32 map of 19.2 item 5: two islands and an islet.
LANE_N = 32


def lane_map():
    N = LANE_N
    water = [OCEAN] * (N * N)
    region = [0] * (N * N)
    for y in range(N):
        for x in range(N):
            i = y * N + x
            if 3 <= x <= 12 and 4 <= y <= 14:
                water[i], region[i] = 0, 1 if x < 8 else 2
            elif 20 <= x <= 28 and 6 <= y <= 20:
                water[i], region[i] = 0, 3 if y < 13 else 4
            elif 16 <= x <= 17 and 25 <= y <= 26:
                water[i], region[i] = 0, 5
    # a lake cell inside island A and a river cell on island B (not ocean: never sailed)
    water[9 * N + 5] = 2
    water[15 * N + 24] = 1
    return N, water, region


def lane_coast(N, water, region):
    coast = {}
    for i in range(N * N):
        if water[i] != OCEAN and region[i] and any(water[j] == OCEAN for j in nb8(N, i)):
            coast[region[i]] = coast.get(region[i], 0) + 1
    return coast


LANE_TOWNS = ((5, 5), (12, 14), (8, 9), (20, 6), (28, 20), (24, 13), (16, 25), (14, 14))
LANE_SAILS = (1, 2, 4, 7, 8, 12, 40)


def lane_lines():
    N, water, region = lane_map()
    coast = lane_coast(N, water, region)
    landmass = {1: 1, 2: 1, 3: 2, 4: 2, 5: 3}
    out = ["coast " + _j("%d:%d" % (r, coast.get(r, 0)) for r in range(1, 6))]
    for cmin in (8, 32):
        def coastal(c, cmin=cmin):
            return coast.get(c, 0) >= cmin and c != 5     # region 5 is the islet
        for tx, ty in LANE_TOWNS:
            q = quay(N, water, ty * N + tx, 3)
            if q < 0:
                out.append("%d %d %d -> no quay" % (cmin, tx, ty))
                continue
            for sail in LANE_SAILS:
                lanes = lane_list(N, water, region, q, sail, coastal)
                cands = voyage_candidates(lanes, landmass, landmass[region[q]], set())
                out.append("%d %d %d %d -> quay %d lanes %s cands %s" % (
                    cmin, tx, ty, sail, q, _j("%d:%d" % x for x in lanes) or "-",
                    _j("%d/%d/%d" % x for x in cands) or "-"))
    return out


def merge_lines():
    out = []
    for k in range(8):
        edges = []
        for u in range(1, 7):
            for v in range(u + 1, 7):
                m = (u * 5 + v * 3 + k) % 9
                if m < 4:
                    edges.append((u, v, 1 + (m + k) % 3, m, 0 if m == 0 and (u + k) % 2 else 100 + u * 10 + v))
                if m == 1 and k % 2 == 0:   # a second edge of the pair: a lane against the road
                    edges.append((v, u, 1 + (m + k + 1) % 3, 3, 200 + u * 10 + v))
                if m == 2 and k % 3 == 0:   # the same (cost, kind), another event
                    edges.append((u, v, 1 + (m + k) % 3, m, 50 + u))
        g = merge_graph(edges)
        for u in sorted(g):
            out.append("%d %d -> %s" % (k, u, _j("%d:%d:%d:%d" % x for x in g[u])))
    return out


def vectors():
    v = {}
    v["warmth"] = ["%d %d %d -> %d" % (d, lo, hi, warmth(d, lo, hi)) for lo, hi in ((-100, 150), (0, 1000), (-2000, 2000))
                   for d in (-3000, -300, -101, -100, -99, 0, 25, 149, 150, 151, 400, 999, 3000)]
    t = defaults()
    v["chances"] = []
    for L in (None, 1, 7, 40, 1000):
        Ls = "-" if L is None else str(L)
        for rp in (0, 50, 150, 300, 600, 1000):
            for wr in (0, 1, 333, 1000):
                v["chances"].append("trade %s %d %d -> %d" % (Ls, rp, wr, trade_p(t, rp, wr, L)))
                v["chances"].append("opening %s %d %d -> %d" % (Ls, rp, wr, opening_p(t, rp, wr, L)))
            v["chances"].append("realm %s %d -> %d" % (Ls, rp, realm_p(t, rp, L)))
            v["chances"].append("pass %s %d -> %d" % (Ls, rp, pass_p(t, rp, L)))
            v["chances"].append("voyage %s %d -> %d" % (Ls, rp, voyage_p(t, rp, L)))
            for fk in ("harbour_alone_permille", "harbour_trade_permille", None):
                f = 1000 if fk is None else t[fk]
                v["chances"].append("harbour %s %d %d -> %d" % (Ls, rp, f, harbour_p(t, rp, f, L)))
    v["chances"] += ["harbour-max %d -> %d" % (f, harbour_p(dict(t, harbour_permille=1000), 1000, f)) for f in (999, 10000)]
    v["chance_pm"] = []
    for p in (0, 1, 30, 500, 999, 1000):
        q = min(p * ONE // 1000, ONE - 1)
        for u in (0, q << 32, ((q - 1) << 32) if q else 0, (ONE - 1) << 32):
            v["chance_pm"].append("%d %d -> %d" % (u, p, chance_pm(u, p)))
    v["draws"] = []
    for s in STREAMS:
        for y, a, b, k in ((0, 1, 2, 1), (1999, 2, 1, 2), (4000, 7, 31, 3), (4000, 7, 1234567, 4), (12000, 3, 9, 0)):
            u = D(VEC_SEED, s, y, a, b, k)
            v["draws"].append("%s %d %d %d %d -> %d %d" % (s, y, a, b, k, u, chance_pm(u, 300)))
    v["borders"] = []
    for k in range(6):
        for a, b in ((1, 2), (1, 4), (2, 3), (5, 9), (7, 8), (11, 12), (13, 17)):
            row = vec_border(a, b, k)
            arc = build_arc(row, False, t, PT["river_border_share_permille"])
            v["borders"].append("%d %d %d -> %s %d %s %s %s" % (
                k, a, b, border_class(row), 1 if is_river(row, 500) else 0,
                "-" if base_cost(row, PT) is None else base_cost(row, PT),
                "-" if arc is None else arc[0], "-" if arc is None or arc[1] is None else arc[1]))
    v["search"] = [_search_line(lb, search(bs, ow, al, S, T, B, tt, PT["river_border_share_permille"]))
                   for lb, bs, ow, al, S, T, B, tt in search_cases()]
    v["ties"] = [_search_line(lb, search(bs, {}, {0}, S, T, set(), t, 500)) for lb, bs, S, T in tie_cases()]
    v["ends"] = ["%s -> %d" % (_j("%d:%d" % s for s in ts), end_town(ts)) for ts in
                 ([(4, 100), (2, 100), (9, 50)], [(7, 10)], [(3, 5), (1, 6)], [(5, 0), (6, 0)], [])]
    v["lanes"] = lane_lines()
    v["harbour_motive"] = []
    for alone in (0, 1):
        for other in (0, 1):
            for te in (0, 17):
                m = harbour_motive(alone, other, te)
                v["harbour_motive"].append("%d %d %d -> %s" % (alone, other, te, "-" if m is None else
                                                                "%d %s" % (m[0], m[1] or "1000")))
    v["voyages"] = []
    lanes = [(2, 5), (3, 9), (4, 2), (6, 9), (7, 1), (8, 30)]
    lm = {2: 1, 3: 2, 4: 3, 6: 2, 7: 4, 8: 3}
    for home in (1, 2, 5):
        for voy in ((), (3,), (2, 4), (1, 2, 3, 4)):
            c = voyage_candidates(lanes, lm, home, set(voy))
            v["voyages"].append("%d %s -> %s" % (home, _j(voy) or "-", _j("%d/%d/%d" % x for x in c) or "-"))
    v["merge"] = merge_lines()
    v["enrich"] = []
    for rich, rmax in ((150, 300), (0, 300), (150, 0), (400, 1000), (1000, 1000)):
        for W in range(5):
            e = enrich(W, rich, rmax)
            v["enrich"].append("%d %d %d -> %d %s" % (rich, rmax, W, e, _j(enriched_share(s, e) for s in (0, 1, 7, 999, 1000, 123456))))
    v["idle"] = ["%s %d %d -> %d" % ("-" if s is None else s, Y, iy, idle_due(s, Y, iy)) for iy in (1, 100, 300)
                 for s in (None, 0, 4000) for Y in (0, 99, 100, 299, 300, 4100, 4299, 4300, 4301)]
    v["ending"] = ["%d %d %d %d -> %s" % (a, b, c, d, "-" if ending_reason(a, b, c, d) is None else ending_reason(a, b, c, d))
                   for a in (0, 1) for b in (0, 1) for c in (0, 1) for d in (0, 1)]
    v["gate_table"] = []
    for dv, my in ((1000, 1000), (1500, 1000), (2000, 1000), (1000, 2320), (1500, 2320), (2000, 2320)):
        p0, pg, F = gate_battle(1000, 1000, dv, 350, 1000, my, 200)
        v["gate_table"].append("%d %d -> %d %d %d" % (dv, my, p0, pg, F))
    v["gate_grid"] = []
    for A in (0, 500, 1000, 2000):
        for D_ in (500, 1000, 2000):
            for dv in (1000, 1500, 2000, 2350):
                for G in (0, 200, 350, 600):
                    for mx in (1000, 1300, 2320):
                        for my in (1000, 1300, 2320):
                            for fl in (0, 200, 500):
                                v["gate_grid"].append("%d %d %d %d %d %d %d -> %d %d %d" % (
                                    A, D_, dv, G, mx, my, fl, *gate_battle(A, D_, dv, G, mx, my, fl)))
    v["siege"] = ["%d %d %d %d -> %d %d" % (left, g, G, fl, *gate_siege(left, g, G, fl)) for left in (0, 1, 100, 500, 2000)
                  for g in (0, 1, 100, 700, 5000) for G in (0, 350, 600, 1000) for fl in (0, 200, 500)]
    v["sack"] = ["%d %d %d -> %d %d" % (pm, G, fl, *gate_sack(pm, G, fl)) for pm in (0, 1, 100, 199, 200, 270, 500, 1000)
                 for G in (0, 350, 600, 1000) for fl in (0, 200, 500)]
    v["approach"] = []
    for same in (0, 1):
        for ek in (0, 1, 2, 3):
            for ee in (0, 9):
                for cls in ("walk", "pass", "closed", None):
                    for bc in (-1, 0, 4):
                        frm, reg = (3, 3) if same else (3, 4)
                        v["approach"].append("%d %d %d %s %d -> %d" % (same, ek, ee, cls or "-", bc,
                                                                      over_built_way(frm, reg, ek, ee, cls, bc)))
    v["gate_value"] = ["%d %d %d %d %d -> %d" % (o, G, yw, r, Y, gate_value(o, G, yw, r, Y)) for o in (0, 1)
                       for G in (0, 350) for yw in (0, 1) for r in (4, 5) for Y in (100, 101)]
    v["reach"] = []
    adj = {1: [2], 2: [1, 3, 5], 3: [2, 4], 4: [3, 6], 5: [2], 6: [4]}
    for pres in ((1,), (5,), (1, 6), (3, 5)):
        for h in (0, 1, 2, 3, 5):
            v["reach"].append("%s %d -> %s" % (_j(pres), h, _j(sorted(reach_within(adj, pres, h)))))
    v["pins"] = []
    keys = ("road_built", "pass_improved", "voyage", "landfall", "harbour_built", "sea_route_opened", "road_built",
            "road_abandoned")
    for n in (0, 3, 7, 12, 30):   # L-R13: civ 1 + (e + n) mod 7, cuts (e + n) mod 3 (0 for kinds other than 142)
        evs = [(e, keys[(e * 3 + n) % len(keys)], 1 + (e + n) % 7,
                (e + n) % 3 if keys[(e * 3 + n) % len(keys)] == "road_built" else 0) for e in range(1, n + 1)]
        v["pins"].append("%d -> %s" % (n, _j(summary_pins(evs)) or "-"))
    v["opener"] = ["%d %d %d -> %d" % (m, tl, h, road_opener(m, tl, h)) for m in (1, 2, 3, 4) for tl in (0, 1, 2)
                   for h in (0, 1)]   # L-R12
    v["telling"] = ["%d %d -> %d %d" % (a, Y, telling(a, Y), telling(a, Y, 2)) for a in (0, 1, 7, 123) for Y in (0, 1, 2, 4999)]
    v["structure"] = ["%d %s %d" % (kid, key, choice_words(TEMPLATES[kid], key)) for kid in sorted(STRUCTURE)
                      for key, _n in STRUCTURE[kid]]
    v["structure"] += ["clause landing %d" % choice_words(LANDING_CLAUSE, "landing"),
                       "clause gate %d" % choice_words(GATE_CLAUSE, "gate")]
    return v


def vec_hash(lines):
    return hashlib.sha256("".join(ln + "\n" for ln in lines).encode()).hexdigest()


def sha(s):
    return hashlib.sha256(s.encode()).hexdigest()


# ---------------------------------------------------------------------------
# Rows of a world file and the reader checks of 13.2
# ---------------------------------------------------------------------------

def _f3():
    import fa_03_guilds_reference as f3
    return f3


def ev_at(e):
    return "corrupt table 'event': row %d: " % e


def rel_at(q):
    return "corrupt table 'relation': row (%d, %d, %d, %d, %s, %d): " % (q[0], q[1], q[2], q[3], q[4], q[5])


def site_at(s):
    return "corrupt table 'site': row %d: " % s


class World:
    """The rows R1 to R13 read: f3.Rows plus the region, region_border and pass tables."""

    def __init__(self, res):
        self.w = _f3().Rows(res)
        self.res = res
        self.region = {r[0]: r for r in res.get("region", [])}
        self.border = {(b[0], b[1]): b for b in res.get("region_border", [])}
        self.pass_row = {p[0]: p for p in res.get("pass", [])}
        self.harbours = {s[0]: s for s in res.get("site", []) if s[2] == SITE_HARBOUR}
        self.rel = sorted(res.get("relation", []), key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))

    def landmass(self, r):
        return self.region[r][9] if r in self.region else None

    def bord(self, a, b):
        return self.border.get((min(a, b), max(a, b)))

    def cls(self, a, b):
        x = self.bord(a, b)
        if x is None:
            return None
        return "walk" if x[6] > 0 else "pass" if x[9] > 0 else "closed"

    def rows(self, kind):
        return [q for q in self.rel if q[4] == kind]

    def key(self, e):
        return self.w.key(e)

    def kind_of(self, e):
        return self.w.ev[e][3] if e in self.w.ev else 0

    def causes(self, e):
        return self.w.causes.get(e, [])

    def open_at(self, s, y):
        """A site open at year y: origin_year <= y and not ended by y."""
        return s[9] <= y and (s[11] is None or s[11] > y)


def _built_before(W, e):
    """B before event e (16 item 1): every border of an earlier 142's path."""
    B = {}
    for x in W.w.of("road_built"):
        if x >= e:
            break
        rs = W.w.role(x, "region")
        for u, v in zip(rs, rs[1:]):
            B.setdefault((min(u, v), max(u, v)), x)
    return B


def _cat_has(W, kid, name):
    """The catalogue (event_kind_value rows) lists value `name` on kind kid."""
    if not hasattr(W, "_catv"):
        W._catv = {(r[0], r[2]) for r in W.res.get("event_kind_value", []) if len(r) > 2}
    return (kid, name) in W._catv


def reader_problems(W, first=False):
    """13.2 R1 to R13 in the spec's order: kind 10 sites, road rows, sea_route rows, then events 142 to 148 and the
    battles in id order (R13 after R11 on the same battle), then R12."""
    w = W.w
    out = []

    def done():
        return first and out

    civ_end = {c: w.civ[c][9] for c in w.civ}
    by_stl = {}
    for sid in sorted(W.harbours):
        s = W.harbours[sid]
        by_stl.setdefault(s[6], []).append(sid)
    for sid in sorted(W.harbours):          # R1
        s = W.harbours[sid]
        oe = s[10]
        ok = s[6] != 0 and s[6] in w.stl and w.stl[s[6]][4] == s[3]
        ok = ok and w.key(oe) == "harbour_built" and w.one(oe, "site") == sid and w.year(oe) == s[9]
        ok = ok and w.one(oe, "civilization") == s[7] and s[8] == 0
        if s[13] == 0:
            ok = ok and s[11] is None and s[12] == 0
        elif s[13] == SITE_ENDING_FELL:
            ok = ok and s[12] == civ_end.get(s[7], -1) and s[12] != 0 and w.year(s[12]) == s[11]
        elif s[13] == SITE_ENDING_LOST:
            ok = ok and s[12] != 0 and s[12] in w.ev and w.year(s[12]) == s[11]
        else:
            ok = False
        ok = ok and len(by_stl.get(s[6], [])) == 1
        if not ok:
            out.append(site_at(sid) + "harbour si%d does not fit its events" % sid)
            if done():
                return out
    for q in W.rows("road"):                # R2
        e, u = q[7], q[8]
        ok = q[0] == SETTLEMENT and q[2] == SETTLEMENT and w.key(e) == "road_built"
        ok = ok and w.one(e, "from") == q[1] and w.one(e, "to") == q[3] and w.year(e) == q[5]
        if q[6] is None:
            ok = ok and u == 0
        else:
            ok = ok and w.key(u) == "road_abandoned" and w.val(u, "way") == 1 and w.one(u, "from") == q[1]
            ok = ok and w.one(u, "to") == q[3] and e in W.causes(u) and w.year(u) == q[6]
        if not ok:
            out.append(rel_at(q) + "road row s%d-s%d does not fit its events" % (q[1], q[3]))
            if done():
                return out
    for q in W.rows("sea_route"):           # R3
        e, u = q[7], q[8]
        ha, hb = W.harbours.get(q[1]), W.harbours.get(q[3])
        ok = q[0] == SITE and q[2] == SITE and ha is not None and hb is not None
        ok = ok and w.key(e) == "sea_route_opened" and w.role(e, "site") == [q[1], q[3]] and w.year(e) == q[5]
        if q[6] is None:
            ok = ok and u == 0
        else:
            ok = ok and w.key(u) == "road_abandoned" and w.val(u, "way") == 2 and ha is not None and hb is not None
            ok = ok and w.one(u, "from") == ha[6] and w.one(u, "to") == hb[6] and e in W.causes(u)
            ok = ok and w.year(u) == q[6]
        if not ok:
            out.append(rel_at(q) + "sea_route row si%d-si%d does not fit its events" % (q[1], q[3]))
            if done():
                return out
    voy_seen, fall_seen, pass_seen = set(), set(), set()
    gate_battles = {}
    battle_keys = set(BATTLE_KEYS)
    for e in sorted(w.ev):
        k = w.key(e)
        y = w.year(e)
        if k == "road_built":               # R4
            if not r4_ok(W, e):
                out.append(ev_at(e) + "road_built e%d and its path disagree" % e)
        elif k == "pass_improved":          # R5
            rs = sorted(w.role(e, "region"))
            b = W.bord(*rs) if len(rs) == 2 else None
            ok = b is not None and W.cls(*rs) == "pass" and b[9] == w.val(e, "pass")
            ok = ok and b[9] in W.pass_row and W.pass_row[b[9]][3] == w.val(e, "capped")
            citing = [x for x in w.of("road_built") if e in W.causes(x) and w.year(x) == y
                      and w.one(x, "builder") == w.one(e, "builder") and _crosses(w.role(x, "region"), rs)]
            ok = ok and len(citing) == 1 and tuple(rs) not in pass_seen
            if len(rs) == 2:
                pass_seen.add(tuple(rs))
            if not ok:
                out.append(ev_at(e) + "pass_improved e%d and its pass disagree" % e)
        elif k == "harbour_built":          # R6
            st = w.one(e, "settlement")
            sites = [s for s in W.harbours.values() if s[10] == e]
            ok = len(sites) == 1 and sites[0][6] == st and w.one(e, "site") == sites[0][0]
            ok = ok and w.owner_at(st, y) == w.one(e, "civilization")
            if not ok:
                out.append(ev_at(e) + "harbour_built e%d and its harbour disagree" % e)
        elif k == "voyage":                 # R7
            s = W.harbours.get(w.one(e, "site"))
            c, L = w.one(e, "civilization"), w.val(e, "landmass")
            ok = s is not None and s[7] == c and W.open_at(s, y)
            ok = ok and L == W.landmass(w.ev[e][5]) and s is not None and L != W.landmass(s[3])
            ok = ok and (c, L) not in voy_seen and s is not None and s[10] in W.causes(e)
            voy_seen.add((c, L))
            if not ok:
                out.append(ev_at(e) + "voyage e%d and its harbour disagree" % e)
        elif k == "landfall":               # R8 (reading T-5: the founding event of the same year or earlier)
            st = w.stl.get(w.one(e, "settlement"))
            c, L = w.one(e, "civilization"), w.val(e, "landmass")
            ok = st is not None and st[5] == c and st[7] in W.causes(e) and w.year(st[7]) is not None
            ok = ok and w.year(st[7]) <= y
            vs = [x for x in W.causes(e) if w.key(x) == "voyage" and w.one(x, "civilization") == c
                  and w.val(x, "landmass") == L and w.one(x, "site") == w.one(e, "site")]
            ok = ok and len(vs) == 1 and st is not None and L == W.landmass(st[4]) and (c, L) not in fall_seen
            fall_seen.add((c, L))
            if not ok:
                out.append(ev_at(e) + "landfall e%d and its voyage disagree" % e)
        elif k == "sea_route_opened":       # R9
            ss = w.role(e, "site")
            b, p = w.one(e, "builder"), w.one(e, "partner")
            ok = len(ss) == 2 and all(x in W.harbours for x in ss)
            ok = ok and W.harbours[ss[0]][7] == b and W.harbours[ss[1]][7] == p
            ok = ok and all(W.open_at(W.harbours[x], y) for x in ss)
            ok = ok and any(w.key(x) == "trade_opened" and _names_pair(w, x, b, p) for x in W.causes(e))
            ok = ok and sum(1 for q in W.rows("sea_route") if q[7] == e) == 1
            if not ok:
                out.append(ev_at(e) + "sea_route_opened e%d and its harbours disagree" % e)
        elif k == "road_abandoned":         # R10
            if not r10_ok(W, e):
                out.append(ev_at(e) + "road_abandoned e%d and its road disagree" % e)
        elif k in battle_keys:              # R11, then R13
            road_causes = [x for x in W.causes(e) if w.key(x) in ROAD_KEYS]
            sea = any(w.key(x) in ("voyage", "sea_route_opened") for x in road_causes)
            ok = all(w.key(x) in ("road_built", "pass_improved", "voyage", "sea_route_opened") for x in road_causes)
            if k == "battle_at_pass":
                ok = ok and not sea
            else:
                lv = w.val(e, "landing")
                if lv is None and _cat_has(W, W.kind_of(e), "landing"):
                    lv = 0          # audit A2: a missing `landing` row reads 0 (value_omitted_when_zero)
                if lv is not None:
                    ok = ok and (lv == 1) == sea
            if not ok:
                out.append(ev_at(e) + "battle e%d and its crossing disagree" % e)
            elif k in GATE_KEYS:
                g = w.val(e, "gate") or 0
                gate_battles[e] = g
                if g > 0:
                    reg = w.ev[e][5]
                    ok = (w.val(e, "landing") or 0) == 0
                    ok = ok and any(w.key(x) == "road_built" and reg in w.role(x, "region") for x in W.causes(e))
                    if 1 <= g <= 4:
                        ok = ok and (g - 1) % 2 == (reg + y) % 2
                    if not ok:
                        out.append(ev_at(e) + "battle e%d and its gate disagree" % e)
        elif k == "siege":                  # R13's last clause, on the siege
            if any(gate_battles.get(x, 0) in (1, 2) for x in W.causes(e)):
                b = next(x for x in W.causes(e) if gate_battles.get(x, 0) in (1, 2))
                out.append(ev_at(b) + "battle e%d and its gate disagree" % b)
        if done():
            return out
    for e in w.of(*PROMOTION_KEYS):         # R12
        st = w.ev[e][6]
        y = w.year(e)
        for x in W.causes(e):
            kx = w.key(x)
            if kx not in ("road_built", "sea_route_opened"):
                continue
            rows = [q for q in W.rows("road" if kx == "road_built" else "sea_route") if q[7] == x]
            # integration G-4 (I-22): in force at the event when y < until, or y == until and the closing event's
            # id is greater than the event's
            ok = len(rows) == 1 and rows[0][5] <= y and (rows[0][6] is None or y < rows[0][6] or
                                                         (y == rows[0][6] and (rows[0][8] or 0) > e))
            if ok:
                q = rows[0]
                ends = (q[1], q[3]) if kx == "road_built" else tuple(
                    W.harbours[h][6] if h in W.harbours else -1 for h in (q[1], q[3]))
                ok = st in ends
            if not ok:
                out.append(ev_at(e) + "promotion e%d cites a road that does not serve it" % e)
                if done():
                    return out
                break
    return out


def _crosses(path, pair):
    a, b = pair
    return any({u, v} == {a, b} for u, v in zip(path, path[1:]))


def _names_pair(w, x, a, b):
    civs = {p[4] for p in w.parts.get(x, []) if p[3] == CIV}
    return a in civs and b in civs


def r4_ok(W, e):
    w = W.w
    y = w.year(e)
    m, n = w.val(e, "motive"), w.val(e, "borders")
    br, ps, ct, wk = w.val(e, "bridges"), w.val(e, "passes"), w.val(e, "cuts"), w.val(e, "works")
    if None in (m, n, br, ps, ct, wk):
        return False
    b, p, fr, to = w.one(e, "builder"), w.role(e, "partner"), w.one(e, "from"), w.one(e, "to")
    rows = [q for q in W.rows("road") if q[7] == e]
    if len(rows) != 1 or rows[0][1] != fr or rows[0][3] != to:
        return False
    rs = w.role(e, "region")
    if len(rs) != n + 1 or fr not in w.stl or to not in w.stl:
        return False
    if rs[0] != w.stl[fr][4] or rs[-1] != w.stl[to][4]:
        return False
    if any(W.bord(u, v) is None for u, v in zip(rs, rs[1:])):
        return False
    if br + ps + ct > n or wk != works_of(ct, ps, br):
        return False
    if sum(1 for x in W.causes(e) if w.key(x) == "pass_improved") != ps:
        return False
    if (len(p) == 1) != (m in (1, 2)) or len(p) > 1:
        return False
    partner = p[0] if p else b
    if m == 1 and not any(w.key(x) == "trade_opened" and _names_pair(w, x, b, partner) for x in W.causes(e)):
        return False
    if m == 2:
        rb, rp = w.civ[b][2] if b in w.civ else -1, w.civ[partner][2] if partner in w.civ else -2
        ok = False
        for x in W.causes(e):
            kx = w.key(x)
            if kx == "peoples_met" and rb != rp:
                races = sorted(q[4] for q in w.parts.get(x, []) if q[3] == 1)
                ok = ok or races == sorted((rb, rp))
            elif kx == "civ_founded" and rb == rp:
                ok = ok or bool({q[4] for q in w.parts.get(x, []) if q[3] == CIV} & {b, partner})
        if not ok:
            return False
    # integration G-11: F-I10's owner (the census row at or before y, or the one before y)
    return (w.owner_at(fr, y) == b or w.owner_at(fr, y - 1) == b) and \
        (w.owner_at(to, y) == partner or w.owner_at(to, y - 1) == partner)


def r10_ok(W, e):
    w = W.w
    y = w.year(e)
    way, reason = w.val(e, "way"), w.val(e, "reason")
    kind = "road" if way == 1 else "sea_route" if way == 2 else None
    if kind is None:
        return False
    rows = [q for q in W.rows(kind) if q[8] == e]
    if len(rows) != 1 or rows[0][7] not in W.causes(e):
        return False
    q = rows[0]
    if w.val(e, "years") != y - w.year(q[7]):
        return False
    b, p = w.one(e, "builder"), w.one(e, "partner")
    if reason == 2:
        ends = [w.civ[c][8] for c in (b, p) if c in w.civ]
        if not any(x is not None and x <= y for x in ends):
            return False
    if reason == 0:
        towns = (w.one(e, "from"), w.one(e, "to"))
        ok = any(t in w.stl and w.stl[t][12] is not None and w.stl[t][12] <= y for t in towns)
        if way == 2:
            ok = ok or any(h in W.harbours and W.harbours[h][11] is not None and W.harbours[h][11] <= y
                           for h in (q[1], q[3]))
        if not ok:
            return False
    return True


# ---------------------------------------------------------------------------
# 16: the row invariants
# ---------------------------------------------------------------------------

def lr_violations(W, t, races=None):
    """The fix round's rules in row form (round four): L-R12 the 142's `opener` (in 0 to 10; equal to road_opener of
    its motive, telling and the builder race's gate when races is given), L-R14 every harbour's town at least
    harbour_min_years old at the 144, L-R15 a trade_broken cites a road_abandoned only with reason 2, at most one, after
    its trade_opened, touching the pair, with no later 148 touching the pair before the break."""
    w = W.w
    out = []
    for e in w.of("road_built"):
        ov = w.val(e, "opener")
        if ov is None or not 0 <= ov <= 10:
            out.append("L-R12: road_built e%d opener %s" % (e, ov))
            continue
        b = w.one(e, "builder")
        if races is not None and b in w.civ:
            hewn = races.get(w.civ[b][2], 0) > 0
            want = road_opener(w.val(e, "motive"), w.val(e, "telling"), hewn)
            if ov != want:
                out.append("L-R12: road_built e%d opener %d, want %d" % (e, ov, want))
    my = t.get("harbour_min_years", 0)
    for e in w.of("harbour_built"):
        st = w.stl.get(w.one(e, "settlement"))
        if st is not None and w.year(e) - st[6] < my:
            out.append("L-R14: harbour_built e%d on s%d founded %d" % (e, st[0], st[6]))
    ends = w.of("road_abandoned")

    def touches(x, pair):
        return bool({w.one(x, "builder"), w.one(x, "partner")} & pair)
    for e in w.of("trade_broken"):
        pair = set(w.role(e, "partner_a") + w.role(e, "partner_b"))
        cited = [x for x in W.causes(e) if w.key(x) == "road_abandoned"]
        if not cited:
            continue
        opened = [x for x in W.causes(e) if w.key(x) == "trade_opened"]
        c = cited[-1]
        if w.val(e, "reason") != 2 or len(cited) > 1 or not touches(c, pair) or (opened and c < opened[0]) or \
                any(c < x < e and touches(x, pair) for x in ends):
            out.append("L-R15: trade_broken e%d cites road_abandoned e%d" % (e, c))
    return out


def violations(W, t, races=None):
    """16 items 1, 3, 4, 5, 7a (property form), 8 and I0's rows. t: the tuning; races: {race id: G} or None."""
    w = W.w
    out = []
    E = w.end
    road_evs = [e for e in sorted(w.ev) if w.key(e) in ROAD_KEYS]
    # 8
    if len(road_evs) > ROAD_EVENTS_MAX and t.get("_shipped"):
        out.append("16.8: %d road events" % len(road_evs))
    # I0
    if t["enabled"] == 0:
        if road_evs or W.rows("road") or W.rows("sea_route") or W.harbours:
            out.append("I0: rows with the roads off")
        for e in w.of(*GATE_KEYS):
            if (w.val(e, "landing") or 0) or (w.val(e, "gate") or 0):
                out.append("I0: battle e%d with landing or gate" % e)
    # 1: B grows only; works count only new borders
    B = set()
    for e in w.of("road_built"):
        rs = w.role(e, "region")
        nb = npass = ncut = 0
        for u, v in zip(rs, rs[1:]):
            key = (min(u, v), max(u, v))
            if key in B:
                continue
            c = W.cls(u, v)
            row = W.bord(u, v)
            if c == "pass":
                npass += 1
            elif c == "closed":
                ncut += 1
            elif row is not None and row[2] > 0 and row[7] * 16 * 1000 >= 500 * row[2]:
                nb += 1     # the river test at the shipped share (reading T-6)
        if (w.val(e, "passes"), w.val(e, "cuts")) != (npass, ncut):
            out.append("16.1: road_built e%d counts works on built borders" % e)
        if w.val(e, "bridges") != nb:
            out.append("16.1 (T-6): road_built e%d bridges %s, river borders %d" % (e, w.val(e, "bridges"), nb))
        if ncut > t["cuts_max"] or len(rs) - 1 > t["road_max_borders"]:
            out.append("16.2: road_built e%d beyond the caps" % e)
        for u, v in zip(rs, rs[1:]):
            B.add((min(u, v), max(u, v)))
    # 3: caps
    seen = set()
    for e in w.of("road_built"):
        k = (w.one(e, "builder"), w.year(e))
        if k in seen:
            out.append("16.3: two roads by c%d in %d" % k)
        seen.add(k)
    roads = W.rows("road")
    routes = []    # (since, until, opening, builder, partner, motive)
    for q in roads:
        e = q[7]
        routes.append((q[5], q[6], e, w.one(e, "builder"), w.one(e, "partner"), w.val(e, "motive")))
    for q in W.rows("sea_route"):
        e = q[7]
        routes.append((q[5], q[6], e, w.one(e, "builder"), w.one(e, "partner"), 9))
    for x in routes:
        y = x[0]
        live = [r for r in routes if r[2] <= x[2] and (r[1] is None or r[1] > y) and r[0] <= y]
        for c in {x[3], x[4]} - {0}:
            mine = [r for r in live if c in (r[3], r[4]) and r[5] != 9]
            if len(mine) > t["roads_max"]:
                out.append("16.3: c%d holds %d roads in %d" % (c, len(mine), y))
            if sum(1 for r in mine if r[5] == 3 and r[3] == c) > t["realm_roads_max"]:
                out.append("16.3: c%d holds too many realm roads in %d" % (c, y))
        if x[5] in (1, 2, 9):
            pair = {x[3], x[4]}
            if sum(1 for r in live if r[5] in (1, 2, 9) and {r[3], r[4]} == pair) > 1:
                out.append("16.3: two routes between c%d and c%d in %d" % (min(pair), max(pair), y))
    for s in W.harbours.values():
        y = s[9]
        n = sum(1 for h in W.harbours.values() if h[7] == s[7] and W.open_at(h, y))
        if n > t["harbours_max"]:
            out.append("16.3: c%d holds %d harbours in %d" % (s[7], n, y))
    # 5: open at E
    for q in roads:
        if q[6] is not None:
            continue
        e = q[7]
        b = w.one(e, "builder")
        p = w.one(e, "partner") or b
        for t_, c in ((q[1], b), (q[3], p)):
            st = w.stl.get(t_)
            bad = st is None or st[12] is not None or st[8] != c or (c in w.civ and w.civ[c][8] is not None)
            late = st is not None and ((st[12] is not None and st[12] >= E - 1) or
                                       (c in w.civ and w.civ[c][8] is not None and w.civ[c][8] >= E - 1) or
                                       any(r[1] >= E - 1 for r in w.census.get(t_, [])))
            if bad and not late:
                out.append("16.5: road e%d open at E with s%d not standing or held" % (e, t_))
    # 7a (property form)
    if races is not None and not any(races.values()):
        for e in w.of(*GATE_KEYS):
            if 1 <= (w.val(e, "gate") or 0) <= 4:
                out.append("16.7a: battle e%d has gate %d with no gate race" % (e, w.val(e, "gate")))
    if races is not None:
        for e in w.of(*GATE_KEYS):
            g = w.val(e, "gate") or 0
            if 1 <= g <= 4:
                y_civ = w.one(e, "winner") if g <= 2 else w.one(e, "loser")
                r = w.civ[y_civ][2] if y_civ in w.civ else None
                if not races.get(r, 0):
                    out.append("16.7a: battle e%d gate %d, defender c%d of a race with no gate" % (e, g, y_civ))
    return out


BATTLE_KEYS_ALL = ("battle", "battle_at_pass", "allied_battle", "battle_led")
# Reading T-R4: battles_citing_roads counts the battles with a cause of kind 142, 143, 145 or 147 (the edge causes of
# 5.2 and the voyage of a landing; the spec names no kinds)
CITED_BY_BATTLES = ("road_built", "pass_improved", "voyage", "sea_route_opened")


def stats_of(res, roads=None):
    """14.1 item 6: the stats of a world from its rows, with the working state, e(s) and the peopled landmasses at E
    from the replay's roads model (`roads`, p6_02_roads_model.Roads at the end of history; None: those three are 0)."""
    W = World(res)
    w = W.w
    ev = sorted(w.ev)
    of = lambda *k: [e for e in ev if w.key(e) in k]   # noqa: E731
    val = lambda e, k: w.val(e, k) or 0               # noqa: E731
    built = of("road_built")
    race_ids = sorted(r[0] for r in res.get("race", []))
    by_race = {r: 0 for r in range(1, 7)}
    for e in built:
        c = w.one(e, "builder")
        if c in w.civ:
            by_race[w.civ[c][2]] = by_race.get(w.civ[c][2], 0) + 1
    battles = of(*BATTLE_KEYS_ALL)
    gates = {e: val(e, "gate") for e in battles}
    forced = {e for e, g in gates.items() if g in (3, 4)}
    road_open = {e for e in of("road_built", "sea_route_opened")}
    sieges = [e for e in of("siege") if any(c in forced for c in W.causes(e))]
    gate_sieges = set(sieges)
    out = [("roads_built", "/".join(str(sum(1 for e in built if val(e, "motive") == m)) for m in (1, 2, 3, 4))),
           ("roads_open_at_end", sum(1 for q in W.rows("road") if q[6] is None)),
           ("roads_abandoned", "/".join(str(sum(1 for e in of("road_abandoned") if val(e, "reason") == r))
                                        for r in (0, 1, 2, 3))),
           ("passes_improved", len(of("pass_improved"))),
           ("cuts", sum(val(e, "cuts") for e in built)),
           ("bridges", sum(val(e, "bridges") for e in built)),
           ("roads_by_race", "/".join(str(by_race.get(r, 0)) for r in range(1, 7))),
           ("routes_working_at_end", 0), ("harbours_built", len(of("harbour_built"))),
           ("harbours_at_end", sum(1 for h in W.harbours.values() if h[11] is None)),
           ("voyages", len(of("voyage"))), ("landfalls", len(of("landfall"))),
           ("sea_routes", len(of("sea_route_opened"))),
           ("landings", sum(1 for e in battles if val(e, "landing") == 1)),
           ("battles_citing_roads", sum(1 for e in battles if any(w.key(c) in CITED_BY_BATTLES for c in W.causes(e)))),
           ("gate_battles", sum(1 for g in gates.values() if 1 <= g <= 4)),
           ("gate_battles_won_by_attacker", len(forced)),
           ("built_way_battles_other", sum(1 for g in gates.values() if g in (5, 6))),
           ("built_way_battles_other_won_by_attacker", sum(1 for g in gates.values() if g == 6)),
           ("gate_sieges", "%d/%d" % (len(sieges), sum(1 for e in sieges if val(e, "fell") == 1))),
           ("gate_sacks", sum(1 for e in of("sacked") if any(c in gate_sieges for c in W.causes(e)))),
           ("promotions_by_trade", sum(1 for e in of("became_village", "became_town", "became_city")
                                       if any(c in road_open for c in W.causes(e)))),
           ("enriched_settlements_at_end", 0), ("landmasses_peopled_at_end", 0),
           ("road_events", sum(1 for e in ev if w.key(e) in ROAD_KEYS)),
           ("road_summary_pinned", len(summary_pins([(e, w.key(e), w.one(e, "civilization") or w.one(e, "builder"),
                                                       (val(e, "cuts") or 0) if w.key(e) == "road_built" else 0)
                                                      for e in ev if w.key(e) in ROAD_KEYS])))]
    del race_ids
    # Reading T-R3 (the engineer's I-10): a route open at E works at E when its two realms trade at E (an open `trade`
    # row); enriched settlements are the end towns of those routes; a landmass is peopled at E when a living realm
    # holds a region on it (open region_control rows)
    trading = {(min(q[1], q[3]), max(q[1], q[3])) for q in res.get("relation", []) if q[4] == "trade" and q[6] is None}
    working, ends = 0, set()
    for q in res.get("relation", []):
        if q[4] not in ("road", "sea_route") or q[6] is not None:
            continue
        o = q[7]
        if q[4] == "sea_route" or val(o, "motive") <= 2:
            a, b = w.one(o, "builder"), w.one(o, "partner")
            if (min(a, b), max(a, b)) in trading:
                working += 1
                ends |= {w.one(o, "from"), w.one(o, "to")}
    lm = {r[0]: r[9] for r in res.get("region", [])}
    live = {c for c, row in w.civ.items() if row[8] is None}
    peopled = {lm.get(r[0], 0) for r in res.get("region_control", []) if r[2] is None and r[3] in live} - {0}
    fix = {"routes_working_at_end": working, "enriched_settlements_at_end": len(ends),
           "landmasses_peopled_at_end": len(peopled)}
    out = [(k, fix.get(k, v)) for k, v in out]
    del roads
    assert tuple(k for k, _v in out) == STATS_KEYS
    return [(k, str(v)) for k, v in out]


def world_case_lines(res, roads=None):
    """20: the world case lines of one replayed world."""
    W = World(res)
    w = W.w
    rk = {e for e in w.ev if w.key(e) in ROAD_KEYS}
    battles = [e for e in sorted(w.ev) if w.key(e) in BATTLE_KEYS_ALL]
    gates = [(e, w.val(e, "landing") or 0, w.val(e, "gate") or 0) for e in battles
             if (w.val(e, "landing") or 0) or (w.val(e, "gate") or 0)]
    tabs = [("harbours", sorted(W.harbours.values())),
            ("roads", [q for q in res.get("relation", []) if q[4] in ("road", "sea_route")]),
            ("events", [e for e in res.get("event", []) if e[0] in rk]),
            ("participants", [p for p in res.get("event_participant", []) if p[0] in rk]),
            ("values", [v for v in res.get("event_value", []) if v[0] in rk]),
            ("causes", [c for c in res.get("event_cause", []) if c[0] in rk]),
            ("gates", gates)]
    f4 = _f4()
    out = ["table %s %d %s" % (n, len(rows), f4.table_hash(rows)) for n, rows in tabs]
    bl = sorted((a, b, e) for (a, b), e in roads.B.items()) if roads else []
    out.append("B %d %s" % (len(bl), f4.table_hash(bl)) if roads else "B -")
    allrows = [(tb, res.get(tb, [])) for tb in f4.REPLAY_TABLES]
    out.append("table history %s" % hashlib.sha256(repr(allrows).encode()).hexdigest())
    out += ["stat %s %s" % kv for kv in stats_of(res, roads)]
    return out


def _f4():
    import fa_04_orders_reference as f4
    return f4


def replay_world(path, tname="shipped", root=None):
    """check-world --replay: the whole-world replay of p6_02_serve (0 differences wanted); prints and returns the
    differences."""
    import p6_02_serve as s6
    diffs, rep = s6.replay_differences(path, tname, root)
    for d_ in diffs:
        print("PROBLEM " + d_)
    print("check-world --replay %s: %d differences" % (path, len(diffs)))
    return diffs, rep


def check_world(path, tname="shipped", data=None):
    res = _f3().rows_of_db(path)
    W = World(res)
    t = tuning_named(tname)
    t["_shipped"] = tname == "shipped"
    races = None
    if data:
        _t, rf = data_tuning(data)
        keys = {r[1]: r[0] for r in res.get("race", [])}
        races = {keys[k]: v["gate_defense_permille"] for k, v in rf.items() if k in keys}
    probs = reader_problems(W) + violations(W, t, races) + lr_violations(W, t, races)
    for p in probs:
        print("PROBLEM " + p)
    print("check-world %s: %d problems; road events %d, roads %d, sea routes %d, harbours %d" % (
        path, len(probs), sum(1 for e in W.w.ev if W.w.key(e) in ROAD_KEYS), len(W.rows("road")),
        len(W.rows("sea_route")), len(W.harbours)))
    return 1 if probs else 0


# ---------------------------------------------------------------------------
# Golden file (20)
# ---------------------------------------------------------------------------

GOLDEN_HEADER = """\
# P6-02 20: golden values of roads, passes and the sea (generator 0.44.0, schema 21, report v23), written by
# worldgen/tests/reference/p6_02_roads_reference.py golden (the test writer's reference, never from C++ output).
# Lines: constant <name> <value>; streams <159 to 161>; kind <id> <key> <region> <settlement> roles <role:type:min-max,...>
# values <key:lo-hi,...>; appended <kind> <seq> <key> <lo>-<hi>; salience <id> <s>; summary <id> <0|1>;
# template <id> <sha256 of the template> (142 to 148 from 11.2; 7, 8, 9, 22, 71, 85: the 0.43.0 game/data rows with
# 11.2's opener and clauses); field <name> <lo> <hi> <start>; race_field <name> <lo> <hi> <six values, race order
# dwarf human elf orc goblin faerie>; stats <keys>; fixture <name> <sha256 of its file>;
# vector <name> <count> <sha256 of the lines, each followed by LF> (`vectors NAME` prints them; seed 42 for the draws);
# then the world cases of 20 from the whole-world replay (p6_02_serve.run_world; `golden --inputs DIR`, DIR holding
# <case>.db, a world of the case's seed and size whose geography is replayed): `case <name> <tuning> <seed> <size>`,
# `table <what> <n> <sha256 of Python's repr of the rows>` for harbours (site rows of kind 10), roads (relation rows
# road and sea_route), events, participants, values, causes (of kinds 142 to 148) and gates (battles with a landing or
# gate: id, landing, gate), `B <n> <sha256>` (the built borders (a, b, event) at E), `table history <sha256>` (every
# replayed history table), `stat <key> <value>` (14.1 item 6, readings T-R3, T-R4); `case <name> PENDING` when its
# input is missing. A case is written only when the replay of its file gives 0 differences.
"""


def golden_text(inputs=None):
    out = [GOLDEN_HEADER.rstrip("\n")]
    for k, val in (("version", VERSION), ("schema", SCHEMA), ("header", HEADER), ("stream_count", STREAM_COUNT),
                   ("kind_count", KIND_COUNT), ("site_harbour", SITE_HARBOUR), ("glyph_harbour", GLYPH_HARBOUR),
                   ("group_roads", GROUP_ROADS), ("all_groups", ALL_GROUPS), ("next_site_kind", NEXT["site_kind"]),
                   ("next_glyph", NEXT["glyph"]), ("next_group", NEXT["group"]),
                   ("SUMMARY_ROADS_PINNED", SUMMARY_ROADS_PINNED),
                   ("SUMMARY_FIRST_ROADS_PINNED", SUMMARY_FIRST_ROADS_PINNED), ("SUMMARY_ROADS_MAX", SUMMARY_ROADS_MAX),
                   ("SUMMARY_LINES_MAX", SUMMARY_LINES_MAX), ("ROAD_EVENTS_MAX", ROAD_EVENTS_MAX),
                   ("EMPTY_WORLD_PAGES", EMPTY_WORLD_PAGES), ("gate_floor_permille", GATE_FLOOR_FIXED)):
        out.append("constant %s %s" % (k, val))
    out.append("streams " + " ".join(STREAMS))
    for kid, key, ru, su, roles, vals in KINDS:
        out.append("kind %d %s %d %d roles %s values %s" % (
            kid, key, ru, su, ",".join("%s:%d:%d-%d" % r for r in roles), ",".join("%s:%d-%d" % v for v in vals)))
    for kid, key, seq, vk, lo, hi in APPENDED:
        out.append("appended %d %d %s %d-%d" % (kid, seq, vk, lo, hi))
    for kid in sorted(SALIENCE):
        out.append("salience %d %d" % (kid, SALIENCE[kid]))
        out.append("summary %d %d" % (kid, 1 if SUMMARY[kid] else 0))
    for kid, tt in sorted(templates_044().items()):
        out.append("template %d %s" % (kid, sha(tt)))
    for name, lo, hi, s in FIELDS:
        out.append("field %s %d %d %d" % (name, lo, hi, s))
    out.append("field harbour_forms %d %d %s" % (FORMS_MIN, FORMS_MAX, "|".join(HARBOUR_FORMS)))
    for name, lo, hi, vals in RACE_FIELDS:
        out.append("race_field %s %d %d %s" % (name, lo, hi, _j(vals)))
    out.append("stats " + " ".join(STATS_KEYS))
    for name in sorted(FIXTURES):
        with open(os.path.join(DATA_DIR, name + ".toml"), "rb") as f:
            out.append("fixture %s %s" % (name, hashlib.sha256(f.read()).hexdigest()))
    v = vectors()
    for name in sorted(v):
        out.append("vector %s %d %s" % (name, len(v[name]), vec_hash(v[name])))
    for name, tname, seed, size in GOLDEN_CASES:
        db = os.path.join(inputs, name + ".db") if inputs else None
        if db is None or not os.path.exists(db):
            out.append("case %s PENDING" % name)
            continue
        import p6_02_serve as s6
        diffs, rep = s6.replay_differences(db, tname)
        if diffs:
            raise SystemExit("golden: case %s: the replay differs from its file: %s" % (name, diffs[0]))
        out.append("case %s %s %d %d" % (name, tname, seed, size))
        if not rep.get("region"):   # round two: the replay holds no geography; the landmass of 14.1 item 6 is read
            import sqlite3          # from the input world's region rows (the stat was 0 in round one)
            with sqlite3.connect(db) as c:
                rep = dict(rep, region=[tuple(r) for r in c.execute("SELECT * FROM region ORDER BY id")])
        out += world_case_lines(rep, rep["_world"].roads)
    return "\n".join(out) + "\n"


def write_fixtures(check=False):
    bad = 0
    os.makedirs(DATA_DIR, exist_ok=True)
    for name, edits in sorted(FIXTURES.items()):
        p = os.path.join(DATA_DIR, name + ".toml")
        text = toml_text(name, edits)
        if check:
            with open(p) as f:
                if f.read() != text:
                    print("DIFFERS " + p)
                    bad += 1
        else:
            with open(p, "w", newline="\n") as f:
                f.write(text)
    return bad


# ---------------------------------------------------------------------------
# Self-check
# ---------------------------------------------------------------------------

def _hand_world():
    """A hand-made world of rows (12 regions in a row on two landmasses): a trade road with a pass and a bridge, a
    realm road abandoned idle, a harbour, a voyage, a landfall, a sea route, a landing battle, a gate battle forced, a
    promotion citing the road."""
    ek = [(57, "peoples_met"), (72, "trade_opened"), (2, "civ_founded"), (8, "became_town"), (22, "battle"),
          (24, "siege"), (23, "battle_at_pass"), (13, "settlement_founded")]
    ek += [(k[0], k[1]) for k in KINDS]
    roles = []
    vals = []
    for kid, _key, _r, _s, rl, vl in KINDS:
        roles += [(kid, i + 1, r[0], r[1], r[2], r[3]) for i, r in enumerate(rl)]
        vals += [(kid, i + 1, v[0]) for i, v in enumerate(vl)]
    roles += [(57, 1, "race_a", 1, 1, 1), (57, 2, "race_b", 1, 1, 1), (72, 1, "partner_a", CIV, 1, 1),
              (72, 2, "partner_b", CIV, 1, 1), (22, 1, "winner", CIV, 1, 1), (22, 2, "loser", CIV, 1, 1),
              (8, 1, "settlement", SETTLEMENT, 1, 1), (24, 1, "attacker", CIV, 1, 1), (2, 1, "civilization", CIV, 1, 1),
              (13, 1, "settlement", SETTLEMENT, 1, 1)]
    vals += [(22, 1, "loser_dead"), (22, 2, "winner_dead"), (22, 3, "ordered"), (22, 4, "landing"), (22, 5, "gate")]
    region = [(r, "R%d" % r, 1, 0, 0, 0, 0, r, 0, 1 if r <= 8 else 2, 100, 0, 0, 0, 40, 100, 100, 0, 0, 0, 0, 0, 0, 0,
               0, 0, 0, 0) for r in range(1, 13)]
    border = []
    for r in range(1, 8):
        walk, river, pid = 5, 0, 0
        if r == 2:
            walk, pid = 0, 1
        if r == 3:
            river = 40
        if r == 6:
            walk = 0      # closed: the cut of the gate road
        border.append((r, r + 1, 1000, 100, 0, 0, walk, river, 0, pid, 1 if pid else 0))
    border.append((9, 10, 1000, 100, 0, 0, 5, 0, 0, 0, 0))
    pas = [(1, 1, 1, 1, 0, 0, 0, 0, b"")]
    civ = [(1, "A", 1, 1, 1, 1, 0, 1, None, 0), (2, "B", 2, 1, 4, 2, 0, 2, None, 0), (3, "C", 3, 1, 9, 3, 0, 3, None, 0)]
    stl = [(1, "a1", 0, 0, 1, 1, 0, 1, 1, 3, 1, 900, None, 0, 0), (2, "b1", 0, 0, 4, 2, 0, 2, 2, 3, 1, 800, None, 0, 0),
           (3, "c1", 0, 0, 9, 3, 0, 3, 3, 3, 1, 500, None, 0, 0), (4, "a2", 0, 0, 3, 1, 0, 1, 1, 2, 1, 300, None, 0, 0),
           (5, "a3", 0, 0, 10, 1, 50, 16, 1, 2, 1, 200, None, 0, 0), (6, "b2", 0, 0, 8, 2, 0, 2, 2, 2, 1, 100, None, 0, 0)]
    census = [(s[0], 0, s[8], s[9], 1, s[11]) for s in stl]
    ev, part, val, cause = [], [], [], []

    def add(eid, year, kind, region_, st, parts=(), values=(), causes=()):
        ev.append((eid, year, year, kind, 1, region_, st, 0))
        for i, (rseq, typ, x) in enumerate(parts):
            part.append((eid, i + 1, rseq, typ, x))
        for seq, x in values:
            val.append((eid, seq, x))
        for c in causes:
            cause.append((eid, c))
    add(1, 0, 2, 1, 0, ((1, CIV, 1),))
    add(2, 0, 2, 4, 0, ((1, CIV, 2),))
    add(3, 0, 2, 9, 0, ((1, CIV, 3),))
    add(10, 10, 72, 0, 0, ((1, CIV, 1), (2, CIV, 2)))
    add(11, 20, 143, 2, 0, ((1, CIV, 1), (2, REGION, 2), (2, REGION, 3)), ((1, 1), (2, 1), (3, 0)), (10,))
    add(12, 20, 142, 1, 1, ((1, CIV, 1), (2, CIV, 2), (3, SETTLEMENT, 1), (4, SETTLEMENT, 2), (5, REGION, 1),
                           (5, REGION, 2), (5, REGION, 3), (5, REGION, 4)),
        ((1, 1), (2, 3), (3, 1), (4, 1), (5, 0), (6, 2), (7, 0), (8, 0)), (10, 11))
    add(13, 30, 8, 1, 1, ((1, SETTLEMENT, 1),), (), (12,))
    add(14, 40, 144, 1, 1, ((1, CIV, 1), (2, SETTLEMENT, 1), (3, SITE, 100)), ((1, 3), (2, 0)), (1,))
    add(15, 40, 145, 9, 0, ((1, CIV, 1), (2, SITE, 100), (3, SETTLEMENT, 1), (4, CIV, 3)),
        ((1, 2), (2, 7), (3, 1), (4, 0)), (14,))
    add(16, 50, 13, 10, 5, ((1, SETTLEMENT, 5),))
    add(17, 50, 146, 10, 5, ((1, CIV, 1), (2, SETTLEMENT, 5), (3, SITE, 100)), ((1, 2), (2, 1), (3, 1)), (15, 16))
    add(18, 60, 72, 0, 0, ((1, CIV, 1), (2, CIV, 3)))
    add(19, 60, 144, 9, 3, ((1, CIV, 3), (2, SETTLEMENT, 3), (3, SITE, 101)), ((1, 2), (2, 1)), (3,))
    add(20, 70, 147, 1, 1, ((1, CIV, 1), (2, CIV, 3), (3, SETTLEMENT, 1), (4, SETTLEMENT, 3), (5, SITE, 100),
                           (5, SITE, 101)), ((1, 7), (2, 0)), (14, 18, 19))
    add(21, 80, 22, 9, 0, ((1, CIV, 1), (2, CIV, 3)), ((1, 10), (2, 5), (3, 0), (4, 1), (5, 0)), (15,))
    # a road through the cut 6-7 to b2 (region 8), then a gate battle there forced by c1: gate 3 + (8 + 90) mod 2 = 3
    add(22, 85, 142, 4, 2, ((1, CIV, 2), (3, SETTLEMENT, 2), (4, SETTLEMENT, 6), (5, REGION, 4), (5, REGION, 5),
                           (5, REGION, 6), (5, REGION, 7), (5, REGION, 8)),
        ((1, 3), (2, 4), (3, 0), (4, 0), (5, 1), (6, 3), (7, 1), (8, 8)), (2,))
    add(23, 90, 22, 8, 0, ((1, CIV, 1), (2, CIV, 2)), ((1, 10), (2, 5), (3, 0), (4, 0), (5, 3)), (22,))
    add(24, 400, 148, 4, 2, ((1, CIV, 2), (3, SETTLEMENT, 2), (4, SETTLEMENT, 6)), ((1, 3), (2, 1), (3, 315), (4, 0)),
        (22,))
    rel = [(SETTLEMENT, 1, SETTLEMENT, 2, "road", 20, None, 12, 0), (SITE, 100, SITE, 101, "sea_route", 70, None, 20, 0),
           (SETTLEMENT, 2, SETTLEMENT, 6, "road", 85, 400, 22, 24)]
    site = [(100, "a1 Harbour", 10, 1, 0, 0, 1, 1, 0, 40, 14, None, 0, 0),
            (101, "c1 Haven", 10, 9, 0, 0, 3, 3, 0, 60, 19, None, 0, 0)]
    eks = [(i, k, 1, 1, 1, 0, "") for i, k in ek]
    return dict(event_kind=eks, event_kind_role=roles, event_kind_value=vals, event=sorted(ev),
                event_participant=sorted(part), event_value=sorted(val), event_cause=sorted(cause), civilization=civ,
                settlement=stl, settlement_census=census, relation=rel, site=site, region=region,
                region_border=border, race=[(1, "dwarf"), (2, "human"), (3, "elf")], pass_=pas, _end=500,
                meta={"history_end_year": "500"})


def _res(h):
    r = dict(h)
    r["pass"] = r.pop("pass_")
    return r


def selfcheck():
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL: %s: %r != %r" % (what, got, want))
            bad += 1
    # 9.7's table, row by row
    want = [(500, 425, 425), (400, 350, 350), (333, 298, 298), (301, 242, 242), (223, 188, 200), (177, 154, 177)]
    for (dv, my), w_ in zip(((1000, 1000), (1500, 1000), (2000, 1000), (1000, 2320), (1500, 2320), (2000, 2320)), want):
        eq("9.7 table %d %d" % (dv, my), gate_battle(1000, 1000, dv, 350, 1000, my, 200), w_)
    eq("9.7 no gate", gate_battle(1000, 1000, 1500, 0, 1000, 1000, 200)[2], 400)
    eq("9.7 never raises", all(gate_battle(*x)[2] <= gate_battle(*x)[0] for x in
                               ((a, d_, dv, g, 1000, my, f) for a in (1, 900, 3000) for d_ in (1, 1000) for dv in (1000, 2350)
                                for g in (0, 350, 1000) for my in (1000, 2320) for f in (0, 200, 500))), True)
    eq("9.7 floor", all(gate_battle(*x)[2] >= min(gate_battle(*x)[0], x[6]) for x in
                        ((a, 1000, dv, g, 1000, my, 200) for a in (1, 300, 1000, 5000) for dv in (1000, 2000)
                         for g in (0, 350, 1000) for my in (1000, 2320))), True)
    eq("9.7 siege", gate_siege(500, 700, 350, 200), (945, max(500 * 1000 // 1445, min(500 * 1000 // 1200, 200))))
    eq("9.7 sack", gate_sack(500, 350, 200), (370, 370))
    eq("9.7 sack floor", gate_sack(250, 350, 200), (185, 200))
    eq("9.7 sack low", gate_sack(150, 350, 200), (111, 150))
    eq("9.7 values", [gate_value(1, 350, 1, 4, 100), gate_value(1, 350, 1, 5, 100), gate_value(1, 350, 0, 4, 100),
                      gate_value(1, 350, 0, 4, 101), gate_value(1, 0, 1, 4, 100), gate_value(1, 0, 0, 4, 100),
                      gate_value(0, 350, 0, 4, 100)], [1, 2, 3, 4, 5, 6, 0])
    eq("9.7 approach road", over_built_way(1, 2, 1, 5, "walk", -1), True)
    eq("9.7 approach cut", over_built_way(1, 2, 0, 5, "closed", -1), True)
    eq("9.7 approach improved pass", over_built_way(1, 2, 0, 5, "pass", -1), False)
    eq("9.7 approach lane", over_built_way(1, 2, 3, 5, None, -1), False)
    eq("9.7 approach base reach", over_built_way(1, 2, 1, 5, "walk", 3), False)
    eq("9.7 approach shared", over_built_way(2, 2, 1, 5, "walk", -1), False)
    # warmth and chances
    eq("2 warmth", [warmth(-100, -100, 150), warmth(150, -100, 150), warmth(25, -100, 150)], [0, 1000, 500])
    eq("6.2 Q4", trade_p(defaults(), 1000, 1000, 40), 1000)
    eq("6.2 T2", trade_p(defaults(), 600, 500), 9)
    # search
    t = defaults()
    ties = {lb: search(bs, {}, {0}, S, T, set(), t, 500) for lb, bs, S, T in tie_cases()}
    eq("6.4 diamond", ties["diamond"]["path"], [1, 2, 4])
    eq("6.4 smaller pred arriving later", ties["late-smaller-pred"]["path"], [1, 2, 4])
    eq("6.4 two sources", ties["two-sources"]["path"], [1, 3, 4])
    eq("6.4 two targets", ties["two-targets"]["path"], [1, 2, 3])
    eq("6.4 cheaper, longer", (ties["cheaper-longer"]["path"], ties["cheaper-longer"]["cost"]), ([1, 3, 4, 5], 3))
    eq("6.4 fewer borders", (ties["fewer-borders"]["path"], ties["fewer-borders"]["cost"]), ([1, 2, 5], 4))
    walk = dict(length_m=1000, low_dm=0, walk_pairs=5, river_pairs=0, pass_id=0)
    closed_hi = dict(walk, walk_pairs=0, low_dm=12501)
    eq("6.4 no arc above cut_max_height", search({(1, 2): closed_hi}, {}, {0}, {1}, {2}, set(), t, 500)["refused"], "none")
    eq("6.4 a built closed border", search({(1, 2): closed_hi}, {}, {0}, {1}, {2}, {(1, 2)}, t, 500)["path"], [1, 2])
    eq("6.4 owner refused", search({(1, 2): walk, (2, 3): walk}, {2: 3}, {0, 1, 2}, {1}, {3}, set(), t, 500)["refused"],
       "none")
    eq("6.4 zero", search({(1, 2): walk}, {}, {0}, {1}, {1}, set(), t, 500)["refused"], "zero")
    line = {(r, r + 1): walk for r in range(1, 9)}
    eq("6.4 borders", search(line, {}, {0}, {1}, {8}, set(), t, 500)["refused"], "borders")
    eq("6.4 six borders", search(line, {}, {0}, {1}, {7}, set(), t, 500)["refused"], None)
    cl = dict(walk, walk_pairs=0)
    three = {(1, 2): cl, (2, 3): cl, (3, 4): cl}
    eq("6.4 cuts", search(three, {}, {0}, {1}, {4}, set(), t, 500)["refused"], "cuts")
    eq("6.4 cost", search(three, {}, {0}, {1}, {4}, set(), dict(t, road_max_cost=23), 500)["refused"], "cost")
    # lanes
    N, water, region = lane_map()
    q = quay(N, water, 5 * N + 5, 3)
    eq("7.1 quay", q, 4 * N + 4)
    eq("7.1 lanes", lane_list(N, water, region, q, 8, lambda c: c != 5), [(2, 3)])
    eq("7.1 lanes far", [c for c, _r in lane_list(N, water, region, q, 40, lambda c: c != 5)], [2, 3, 4])
    # merge
    g = merge_graph([(1, 2, 3, 3, 9), (2, 1, 1, 1, 7), (1, 2, 1, 0, 0), (1, 3, 1, 2, 4), (1, 3, 1, 2, 3)])
    eq("5.2 merge", g, {1: [(2, 1, 0, 0), (3, 1, 2, 3)], 2: [(1, 1, 0, 0)], 3: [(1, 1, 2, 3)]})
    eq("8 order", [ending_reason(1, 1, 1, 1), ending_reason(0, 1, 1, 1), ending_reason(0, 0, 1, 1),
                   ending_reason(0, 0, 0, 1)], [2, 0, 1, 3])
    eq("9.2", (enrich(3, 150, 300), enriched_share(1000, 300)), (300, 1300))
    # L-R13: part 1 (146, 147, 143, 142 with cuts) by id, then each builder's first 142 not yet taken
    eq("11.2 pins", summary_pins([(5, "landfall", 1, 0), (2, "voyage", 1, 0), (3, "road_built", 1, 0),
                                  (4, "road_built", 2, 1), (1, "pass_improved", 1, 0), (6, "road_built", 2, 0),
                                  (7, "sea_route_opened", 3, 0), (8, "road_built", 1, 2)]), [1, 4, 5, 7, 8, 3])
    eq("L-R13 cap 1", len(summary_pins([(i, "landfall", 1, 0) for i in range(1, 20)])), 8)
    eq("L-R13 cap 2", summary_pins([(i, "road_built", i, 0) for i in range(1, 20)]), [1, 2, 3, 4])
    eq("L-R13 12", len(summary_pins([(i, "landfall", 1, 0) for i in range(1, 10)] +
                                    [(i, "road_built", i, 0) for i in range(10, 20)])), 12)
    eq("L-R13 later 142", summary_pins([(1, "road_built", 1, 1), (2, "road_built", 1, 0)]), [1])
    eq("L-R12 opener", [road_opener(m, tl, h) for m, tl, h in ((1, 0, 0), (1, 2, 0), (1, 0, 1), (1, 2, 1), (1, 1, 1),
                                                               (2, 0, 0), (2, 1, 1), (3, 2, 0), (3, 0, 1), (4, 0, 0),
                                                               (4, 1, 1))], [0, 2, 3, 3, 4, 5, 6, 7, 8, 9, 10])
    eq("11.2 structure", [choice_words(TEMPLATES[k], key) == n for k in STRUCTURE for key, n in STRUCTURE[k]],
       [True] * sum(len(x) for x in STRUCTURE.values()))
    eq("11.2 gate words", choice_words(GATE_CLAUSE, "gate"), 7)
    for kid, tt in TEMPLATES.items():
        eq("11.2 length %d" % kid, len(tt.encode()) <= 2048, True)
    # tuning
    eq("10.3 shipped", tuning_messages(defaults()), [])
    eq("10.3 fixtures", [tuning_messages(tuning_named(n)) for n in sorted(FIXTURES)], [[], [], []])
    eq("10.3 dispositions", tuning_messages(dict(defaults(), road_min_disposition=150)),
       ["road_min_disposition 150 is not below road_full_disposition 150"])
    eq("10.3 forms", tuning_messages(dict(defaults(), harbour_forms=["Port"]))[-1:],
       ["harbour_forms[0] 'Port' must contain {settlement} once"])
    eq("10.3 costs", tuning_messages(dict(defaults(), pass_build=30)), ["pass_build 30 is above road_max_cost 24"])
    eq("10.3 rich", tuning_messages(dict(defaults(), rich_permille=400)),
       ["rich_permille 400 is above rich_max_permille 300"])
    eq("10.3 bounds", tuning_messages(dict(defaults(), gate_floor_permille=501)),
       ["'history.roads.gate_floor_permille' is 501; expected an integer from 0 to 500"])
    # reader checks on the hand-made world and corrupt copies
    W = World(_res(_hand_world()))
    eq("13.2 hand world", reader_problems(W), [])
    eq("16 hand world", violations(W, defaults(), {1: 0, 2: 350, 3: 0}), [])

    def corrupt(table, match, col, value):
        h = _res(_hand_world())
        h[table] = [tuple(value if i == col else x for i, x in enumerate(r)) if match(r) else r for r in h[table]]
        return reader_problems(World(h), first=True)
    eq("R1", corrupt("site", lambda r: r[0] == 100, 7, 3), ["corrupt table 'site': row 100: harbour si100 does not fit its events"])
    eq("R2", corrupt("relation", lambda r: r[7] == 12, 5, 21),
       ["corrupt table 'relation': row (4, 1, 4, 2, road, 21): road row s1-s2 does not fit its events"])
    eq("R3", corrupt("relation", lambda r: r[7] == 20, 3, 100),
       ["corrupt table 'relation': row (9, 100, 9, 100, sea_route, 70): sea_route row si100-si100 does not fit its events"])
    eq("R4", corrupt("event_value", lambda r: r[0] == 12 and r[1] == 6, 2, 1),
       ["corrupt table 'event': row 12: road_built e12 and its path disagree"])
    eq("R5", corrupt("event_value", lambda r: r[0] == 11 and r[1] == 2, 2, 0),
       ["corrupt table 'event': row 11: pass_improved e11 and its pass disagree"])
    eq("R6", corrupt("event_participant", lambda r: r[0] == 14 and r[1] == 2, 4, 4),
       ["corrupt table 'event': row 14: harbour_built e14 and its harbour disagree"])
    eq("R7", corrupt("event_value", lambda r: r[0] == 15 and r[1] == 1, 2, 1),
       ["corrupt table 'event': row 15: voyage e15 and its harbour disagree"])
    eq("R8", corrupt("event_cause", lambda r: r == (17, 15), 1, 14),
       ["corrupt table 'event': row 17: landfall e17 and its voyage disagree"])
    eq("R9", corrupt("event_cause", lambda r: r == (20, 18), 1, 10),
       ["corrupt table 'event': row 20: sea_route_opened e20 and its harbours disagree"])
    eq("R10", corrupt("event_value", lambda r: r[0] == 24 and r[1] == 3, 2, 300),
       ["corrupt table 'event': row 24: road_abandoned e24 and its road disagree"])
    eq("R11", corrupt("event_value", lambda r: r[0] == 21 and r[1] == 4, 2, 0),
       ["corrupt table 'event': row 21: battle e21 and its crossing disagree"])
    eq("R12", corrupt("event", lambda r: r[0] == 13, 6, 4),
       ["corrupt table 'event': row 13: promotion e13 cites a road that does not serve it"])
    eq("R13", corrupt("event_value", lambda r: r[0] == 23 and r[1] == 5, 2, 4),
       ["corrupt table 'event': row 23: battle e23 and its gate disagree"])
    eq("7a", violations(World(_res(_hand_world())), defaults(), {1: 0, 2: 0, 3: 0}),
       ["16.7a: battle e23 has gate 3 with no gate race",
        "16.7a: battle e23 gate 3, defender c2 of a race with no gate"])
    eq("7a defender race", violations(World(_res(_hand_world())), defaults(), {1: 350, 2: 0, 3: 0}),
       ["16.7a: battle e23 gate 3, defender c2 of a race with no gate"])
    eq("I0", violations(World(_res(_hand_world())), tuning_named("zero"), None)[0], "I0: rows with the roads off")
    # round four: L-R12 and L-R14 on the hand world (harbours at 40 and 60 years; openers 0 and 8)
    eq("L-R hand world", lr_violations(World(_res(_hand_world())), dict(defaults(), harbour_min_years=40),
                                       {1: 0, 2: 350, 3: 0}), [])
    eq("L-R14 41", lr_violations(World(_res(_hand_world())), dict(defaults(), harbour_min_years=41), None),
       ["L-R14: harbour_built e14 on s1 founded 0"])
    eq("L-R12 no gate", lr_violations(World(_res(_hand_world())), dict(defaults(), harbour_min_years=0),
                                      {1: 0, 2: 0, 3: 0}), ["L-R12: road_built e22 opener 8, want 7"])
    # golden and fixtures are current
    eq("fixtures", write_fixtures(check=True), 0)
    if os.path.exists(GOLDEN):
        with open(GOLDEN) as f:
            head = [x for x in f.read().split("\n") if x.startswith(("#", "constant", "streams", "kind", "appended",
                                                                      "salience", "summary", "template", "field",
                                                                      "race_field", "stats", "fixture", "vector"))]
            want = [x for x in golden_text().split("\n") if x.startswith(("#", "constant", "streams", "kind", "appended",
                                                                          "salience", "summary", "template", "field",
                                                                          "race_field", "stats", "fixture", "vector"))]
            eq("golden current (all but the world cases)", head == want, True)
    print("p6_02_roads_reference selfcheck: %d failures" % bad)
    return 1 if bad else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    if cmd == "golden":
        text = golden_text(argv[argv.index("--inputs") + 1] if "--inputs" in argv else None)
        if "--check" in argv:
            with open(GOLDEN) as f:
                same = f.read() == text
            print("golden %s" % ("current" if same else "DIFFERS"))
            return 0 if same else 1
        with open(GOLDEN, "w", newline="\n") as f:
            f.write(text)
        print("wrote " + GOLDEN)
        return 0
    if cmd == "vectors":
        v = vectors()
        for name in (argv[1:] or sorted(v)):
            for ln in v[name]:
                print("%s %s" % (name, ln))
        return 0
    if cmd == "fixtures":
        return write_fixtures(check="--check" in argv)
    if cmd == "check-world":
        tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "shipped"
        data = argv[argv.index("--data") + 1] if "--data" in argv else None
        rc = check_world(argv[1], tname, data)
        if "--replay" in argv:
            diffs, _rep = replay_world(argv[1], tname, data)
            rc = rc or (1 if diffs else 0)
        return rc
    if cmd == "selfcheck":
        return selfcheck()
    print("unknown command " + cmd)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
