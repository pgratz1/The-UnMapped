#!/usr/bin/env python3
"""The test writer's independent reference for P6-09, site plans (docs/specs/p6-09-site-plans.md r2; generator 0.59.0,
schema 35, world report v18, streams 181 to 184). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_09_structures_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py identity [--check] [--inputs DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py vectors
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py grids [--check]
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py check-world DB [--tuning shipped|NAME|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py dump DB SITE [--tuning ...]
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py census DIR [--tuning ...]
    python3 -B worldgen/tests/reference/p6_09_structures_reference.py selfcheck [--inputs DIR]

What it holds: the kits, styles and tuning of 13 to 15 with their data checks; the classes of 4.2; entrances (6); levels
(5); the four family rules and the hold (7 to 10); outlines and winding (7.8); items (11); state, decay and wear (12);
dug ways (9.6); the echo rows and meta keys (17); the `[structures]` block (21); the picture of 22; the reader checks
ST0 to ST13 on stored rows (19) and the invariants of 25.

A world is read from its tables of 0.58.0 (the stage reads earlier tables only, so a 0.58.0 world is a complete input;
`check-world` on a 0.59.0 world also compares every stored row). Hand grids are written by `grids` into
worldgen/tests/data/structures/grids.txt and read back by the C++ tests.

Round 2: the lead rulings R2-1 (the field great_min and the choice of the great dungeon by trial builds), R2-2 (the
plain line of a major catacomb fills every level) and R2-3 (both cuts of an outline corner are bounded by the room's
shorter side) of docs/reviews/p6-09-round2-rulings.md amend spec r2 and are marked `R2-n` below.

Round 3: the lead rulings R3-1 (the great dungeon is chosen among the worthy candidates first: an inhabitant, a goal
or a structure not in use) and R3-2 (the field great_rank: the order of the candidates) of
docs/reviews/p6-09-round3-rulings.md, marked `R3-n` below.

Round 4: the lead rulings R4-1 (great_rank ships as 1), R4-2 (the field great_count: further great dungeons from the
worthy and fit candidates, no fallback) and R4-3 (quarter_pop_2 1000, quarter_pop_3 3000) of
docs/reviews/p6-09-round4-rulings.md, marked `R4-n` below.

Readings where the spec is open are T-1 to T-n in docs/reviews/p6-09-tests-notes.md (marked `T-n` below).
Integer arithmetic only; Python's // and % are the spec's div and mod. Never regenerate the golden file to make a C++
test pass.
"""

import hashlib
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

VERSION = "0.59.0"
VERSION_BEFORE = "0.58.0"
SCHEMA = 38   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): schema 36 (P6-09: 35)
REPORT_HEADER = "# worldgen report v18"
STREAM_COUNT = 184
STREAMS = ((181, "derive.structures.shape"), (182, "derive.structures.grow"), (183, "derive.structures.wear"),
           (184, "derive.structures.rough"))
NEW_TABLES = ("structure_kit", "structure_style", "structure_digger", "structure", "structure_site", "structure_level",
              "structure_room", "structure_link", "structure_item")
ORDER_BY = {"structure_kit": "type", "structure_style": "race", "structure_digger": "class, ref", "structure": "id",
            "structure_site": "site", "structure_level": "structure, level", "structure_room": "structure, seq",
            "structure_link": "structure, seq", "structure_item": "structure, seq"}
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09-structures.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "structures")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-09", "tests")
INPUTS = os.path.join(OUT, "worlds")
CLI_058 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-09-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")
STEP = 2
LEVELS_MAX = 4
STOREYS_MAX = 6
GALLERIES_MAX = 9
LAMBDA_OFF = 64
COORD_MAX = 4096

TYPE_WORDS = ("", "tower", "shrine", "temple", "sanctum", "seat", "outpost", "lair", "mine", "undercroft", "tomb",
              "necropolis", "barrow", "hold")
FAMILY_WORDS = ("", "built", "mine", "cavern", "crypt", "hold")
STATE_WORDS = ("", "in use", "abandoned", "fallen", "sealed", "taken")
SHAPE_WORDS = ("", "masonry", "cave", "hewn rock", "burrow", "mound", "living wood")
ENTRY_WORDS = ("", "door", "mouth", "stair down", "plot", "below plot", "from the parent structure", "hold gate")
LEVEL_WORDS = ("", "ground", "storey", "cellar", "cave", "adit", "working", "hall", "quarter", "delving", "mound", "crypt")
ROOM_WORDS = ("", "entry", "chamber", "great hall", "seat hall", "civic hall", "quarter", "inhabitant room", "vault",
              "burial chamber", "gate chamber", "altar or sanctuary", "book room", "working", "keep", "junction", "gallery",
              "niche")
ROOM_STATE_WORDS = ("intact", "damaged", "collapsed", "open to the sky")
LINK_WORDS = ("", "entrance", "door", "passage", "stair", "shaft", "ramp", "plan tunnel", "burrow")
LINK_STATE_WORDS = ("open", "locked", "sealed", "collapsed", "hidden")
ITEM_WORDS = ("", "inhabitant", "creature place", "prize", "book copy", "chronicle", "seal", "burial", "key")
DECAY_WORDS = ("", "", "", "old", "ancient")   # T-30: structure_text's last word (the spec gives one example only)

# --- 13: kits ---------------------------------------------------------------------------------------------------------------
KIT_FIELDS = [   # (name, lo, hi)
    ("family", 1, 5), ("top", -1, 0), ("up_min", 0, 6), ("up_max", 0, 6), ("core", 0, 2), ("cellar", 0, 1), ("yard", 0, 32),
    ("count_min", 0, 12), ("count_max", 0, 12), ("span_min", 0, 60), ("span_max", 0, 60), ("sub_min", 0, 8),
    ("sub_max", 0, 8), ("gap_min", 0, 30), ("gap_max", 0, 30), ("room_min", 1, 8), ("room_max", 1, 12),
    ("main_min", 1, 12), ("main_max", 1, 16), ("vault", 1, 4), ("branch", 0, 1000), ("extent", 0, 64), ("loops_max", 0, 4),
    ("loop_permille", 0, 1000), ("shape", 1, 5), ("descent", 0, 3), ("inhabitant_last", 0, 1), ("hidden", 0, 1),
    ("sealed_door", 0, 1), ("burrows", 0, 1)]
KIT_NAMES = [f[0] for f in KIT_FIELDS]
_KIT_TABLE = """
family 1 1 1 4 1 1 3 2 1 4 4 4 5
top 0 0 0 0 0 0 0 0 -1 -1 -1 0 -1
up_min 2 0 0 0 1 0 0 0 0 0 0 0 0
up_max 4 0 1 0 2 0 0 0 0 0 0 0 0
core 1 0 2 0 2 0 0 0 0 0 0 0 0
cellar 1 0 1 0 1 0 0 0 0 0 0 0 0
yard 8 6 16 0 20 12 0 0 0 0 0 0 0
count_min 0 0 0 1 0 0 2 2 0 1 1 1 2
count_max 0 0 0 2 0 0 5 5 0 1 3 1 4
span_min 4 4 8 5 10 5 0 10 8 3 16 2 8
span_max 6 5 12 10 14 8 0 40 14 6 28 4 24
sub_min 0 0 0 2 0 0 0 1 0 0 2 0 1
sub_max 0 0 0 5 0 0 0 2 0 2 6 1 2
gap_min 0 0 0 0 0 0 0 6 0 0 0 0 5
gap_max 0 0 0 0 0 0 4 16 0 0 0 0 12
room_min 2 2 2 2 2 2 2 2 2 2 2 2 2
room_max 3 3 4 4 5 3 5 6 5 3 4 3 5
main_min 3 2 5 4 5 4 4 3 4 3 3 3 5
main_max 5 3 8 6 8 6 8 5 7 4 4 5 9
vault 2 1 2 2 2 1 2 2 2 2 2 2 2
branch 0 0 0 0 0 0 500 0 0 0 0 0 0
extent 0 0 0 20 0 0 28 0 0 10 40 10 0
loops_max 0 0 1 1 2 0 1 2 2 0 1 0 1
loop_permille 0 0 500 300 600 0 300 400 500 0 300 0 300
shape 1 1 1 2 1 1 2 1 1 1 1 5 1
descent 0 0 0 1 0 0 3 2 1 1 1 3 0
inhabitant_last 1 1 1 1 1 1 0 1 0 1 1 1 1
hidden 0 0 0 1 0 0 0 0 0 0 0 0 0
sealed_door 0 0 0 0 0 0 0 0 0 1 1 1 0
burrows 0 0 0 0 0 0 0 1 1 1 1 1 0
"""


def shipped_kits():
    """type -> {field: value} (13's table)."""
    kits = {ty: {} for ty in range(1, 14)}
    for ln in _KIT_TABLE.strip().splitlines():
        w = ln.split()
        for ty in range(1, 14):
            kits[ty][w[0]] = int(w[ty])
    return kits


PAIRS = ("up", "count", "span", "sub", "gap", "room", "main")


def kit_messages(word, k):
    """13 `structure_kit_values`: the messages in the spec's order (T-1: `core without storeys` and `storeys without
    core` are each other's converse; the three set checks read `<field> outside {...}` as the spec prints them)."""
    m = []
    for p in PAIRS:
        if k[p + "_min"] > k[p + "_max"]:
            m.append("%s_min above %s_max" % (p, p))
    fam = k["family"]
    if (fam == 5) != (word == "hold"):
        m.append("family 5 is the hold's")
    if k["core"] > 0 and not (k["up_max"] > 0 or k["cellar"] == 1):
        m.append("core without storeys")
    if (k["up_max"] > 0 or k["cellar"] == 1) and k["core"] == 0:
        m.append("storeys without core")
    if (k["up_max"] > 0 or k["cellar"] == 1 or k["yard"] > 0) and fam != 1:
        m.append("storeys outside a building")
    if k["yard"] > 0 and k["top"] != 0:
        m.append("yard below the top")
    if fam == 1 and k["span_min"] < 4:
        m.append("footprint too small")
    if k["yard"] > 0 and k["span_max"] > k["yard"]:
        m.append("footprint above the yard")
    if fam == 1 and any(k[f] != 0 for f in ("count_min", "count_max", "sub_min", "sub_max", "gap_min", "gap_max", "branch",
                                           "extent")):
        m.append("built with counts")
    if fam in (2, 5) and not all(k[f] >= 1 for f in ("count_min", "span_min", "sub_min", "gap_min")):
        m.append("mine without drifts")
    if fam == 3 and not (k["count_min"] >= 1 and k["extent"] >= 4 and
                         all(k[f] == 0 for f in ("span_min", "span_max", "sub_min", "sub_max"))):
        m.append("cavern without extent")
    if fam == 4 and not (k["count_min"] >= 1 and k["span_min"] >= 2 and k["extent"] >= 4):
        m.append("crypt without galleries")
    if k["sealed_door"] == 1 and fam != 4:
        m.append("sealed door outside a crypt")
    if k["shape"] not in (1, 2, 5):
        m.append("shape outside {1, 2, 5}")
    if not (k["yard"] == 0 or 4 <= k["yard"] <= 32):
        m.append("yard outside {0, 4..32}")
    if not (k["extent"] == 0 or 4 <= k["extent"] <= 64):
        m.append("extent outside {0, 4..64}")
    return m


def kit_problem(word, k):
    m = kit_messages(word, k)
    return ("structure_kit %s: " % word) + "; ".join(m) if m else None


def kit_in_range(k):
    return all(lo <= k[n] <= hi for n, lo, hi in KIT_FIELDS)


# --- 14: styles ---------------------------------------------------------------------------------------------------------------
STYLE_FIELDS = [("scale", 400, 1500), ("built", 1, 6), ("descent", 1, 3), ("storeys_add", -2, 2), ("storey_dm", 20, 60),
                ("hall_m", 2, 32)]
STYLE_NAMES = [f[0] for f in STYLE_FIELDS]
SHIPPED_STYLES = {"dwarf": (1000, 3, 1, -1, 40, 14), "elf": (1000, 1, 1, 1, 35, 10), "faerie": (600, 6, 3, 0, 25, 6),
                  "goblin": (800, 4, 2, -1, 25, 10), "human": (1000, 1, 1, 0, 35, 10), "orc": (1100, 1, 3, 0, 35, 12)}
STYLE_RACE0 = (1000, 1, 1, 0, 35, 10)


def style_dict(v):
    return dict(zip(STYLE_NAMES, v))


def style_in_range(s):
    return all(lo <= s[n] <= hi for n, lo, hi in STYLE_FIELDS) and s["built"] in (1, 3, 4, 6)


# --- 15: tuning ---------------------------------------------------------------------------------------------------------------
FIELDS = [   # (name, lo, hi, shipped), in the file's order
    ("entry_search", 0, 64, 64), ("road_reach_cells", 0, 8, 3), ("threshold_m", 2, 16, 4), ("attempts", 1, 8, 8),
    ("split_permille", 0, 1000, 350), ("split_depth", 1, 5, 4), ("niche_permille", 0, 1000, 400),
    ("ore_sample_m", 16, 256, 64), ("quarter_pop_2", 0, 1000000, 1000), ("quarter_pop_3", 0, 1000000, 3000),
    ("quarter_levels_max", 1, 3, 3), ("necropolis_spine", 1, 16, 4), ("catacomb_tombs", 2, 64, 12),
    ("catacomb_pop", 0, 1000000, 15000), ("catacomb_years", 0, 12000, 12000), ("catacomb_levels", 2, 4, 2),
    ("catacomb_galleries", 0, 4, 2), ("collapse_2", 0, 1000, 150), ("collapse_3", 0, 1000, 350),
    ("collapse_4", 0, 1000, 600), ("damage_2", 0, 1000, 200), ("damage_3", 0, 1000, 400), ("damage_4", 0, 1000, 600),
    ("cavein_2", 0, 1000, 100), ("cavein_3", 0, 1000, 250), ("cavein_4", 0, 1000, 450), ("storeys_lost_2", 0, 6, 1),
    ("storeys_lost_3", 0, 6, 2), ("storeys_lost_4", 0, 6, 6), ("burrow_reach", 0, 16, 8), ("burrow_joins", 0, 4, 2),
    ("burrow_vault_permille", 0, 1000, 500), ("burrow_cross", 0, 1, 1), ("burrow_mouth_min", 1, 32, 4),
    ("burrow_mouth_max", 1, 32, 16), ("fallen_site_endings", 0, 65535, 816), ("veil", 0, 1, 1), ("floor_great", 0, 1, 1),
    ("great_add", 0, 8, 4), ("great_min", 0, 64, 12),   # R2-1 (T-31: range 0 to 64)
    ("great_rank", 0, 1, 1),    # R3-2: 0 = (T, prizes, -owner id), 1 = (prizes, T, -owner id); R4-1: shipped 1
    ("great_count", 1, 8, 3)]   # R4-2: last in the file; the most great dungeons of a world
FIELD_NAMES = [f[0] for f in FIELDS]
COUNTERS = ("count", "unplanned", "entry_unplaced", "threshold_wet", "ground_relaxed", "rooms_dropped", "frontier",
            "great", "catacombs", "burrows", "burrow_unplaced")


# --- P6-09d (docs/specs/p6-09d-richer-holds.md r1): generator 0.60.0, world report v19 --------------------------------------
V060 = False
OLD_RICH = False     # a self-check aid: under r3, lay rich holds by the r2 function (build_hold_rich) as it was
FIELDS_059 = 42
COUNTERS_059 = COUNTERS
FIELDS_060 = [   # 10: eight optional fields after great_count, in this order (name, lo, hi, shipped)
    ("hold_rich", 0, 1, 1), ("hold_floor", 0, 1, 1), ("hold_room_people", 1, 1000000, 1000), ("hold_rooms_min", 0, 16, 4),
    ("hold_rooms_max", 0, 16, 10), ("hold_hub_permille", 250, 1000, 600), ("hold_hub_search", 0, 32, 16),
    ("hold_wear", 0, 1, 1)]
ABSENT_060 = dict(hold_rich=0, hold_floor=0, hold_room_people=1000, hold_rooms_min=4, hold_rooms_max=10,
                  hold_hub_permille=600, hold_hub_search=16, hold_wear=0)     # 10: a file without the line
COUNTERS_060 = ("hold_sunk", "hold_unroomed", "hold_bare", "hold_floored")       # 12
HOLD_LOT_STEPS = 4                                                             # 7.3 step 3: a constant
HOLDS_GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09d-holds.txt")
HOLDS_IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09d-identity.txt")
HOLDS_DIR = os.path.join(REPO, "worldgen", "tests", "data", "holds")
HOLDS_GRIDS = os.path.join(HOLDS_DIR, "grids.txt")
HOLDS_OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-09d", "tests")
CLI_059 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-09", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")


def use_060():
    """Switches the module to generator 0.60.0 (P6-09d). The 0.59.0 rules stay runnable: without this call the module is
    the P6-09 reference as it was, and under it a tuning with hold_rich 0 and hold_wear 0 gives the 0.59.0 rows."""
    global V060, VERSION, VERSION_BEFORE, REPORT_HEADER, COUNTERS
    if V060:
        return
    V060 = True
    VERSION, VERSION_BEFORE, REPORT_HEADER = "0.63.0", "0.59.0", "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): the report header is v21 (P6-09d: v19)
    FIELDS.extend(FIELDS_060)
    FIELD_NAMES.extend(f[0] for f in FIELDS_060)
    COUNTERS = COUNTERS_059 + COUNTERS_060


# --- P6-09d r3 (the same spec at r3; lead rulings L-38 to L-41: the report stays v19, schema 35) --------------------------------
R3 = False
FIELDS_R3 = [   # 10 (r3): thirteen optional fields after hold_wear, in this order; hold_wear itself becomes 0 to 2, shipped 2
    ("hold_forms", 0, 1, 1), ("hold_reach_permille", 500, 1500, 1000), ("hold_leg_max", 8, 64, 40),
    ("hold_hub_shift_min", 0, 16, 5), ("hold_hub_shift_max", 0, 16, 10), ("hold_rough_loops", 0, 4, 3),
    ("hold_rough_loop_permille", 0, 1000, 600), ("hold_row_long_max", 2, 32, 16), ("hold_row_deep_max", 1, 16, 6),
    ("hold_cellars", 0, 1, 1), ("hold_cellar_rooms", 0, 16, 3), ("hold_sink_levels", 0, 6, 5), ("hold_items", 0, 1, 1)]
ABSENT_R3 = dict(hold_forms=0, hold_reach_permille=1000, hold_leg_max=40, hold_hub_shift_min=5, hold_hub_shift_max=10,
                 hold_rough_loops=3, hold_rough_loop_permille=600, hold_row_long_max=16, hold_row_deep_max=6,
                 hold_cellars=0, hold_cellar_rooms=3, hold_sink_levels=0, hold_items=0)
COUNTERS_R3 = ("hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms")       # 12 (r3)
FIELDS_R2 = 50
HUB_DIRS = ((1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1))                 # 7.4 step 1
ARM_TURN = (0, 2, 1, 3)                                                                           # 7.4 step 4: c_j
JOIN_WIDTH = 2                                                                                    # 8.1: a constant


def use_060_r3():
    """Switches the module to the r3 rules of P6-09d (H7 to H10). The r2 rules stay runnable: `use_060()` alone gives
    the module as it was at r2, and under r3 a tuning with the thirteen fields absent and hold_wear 1 gives r2's rows."""
    global R3, COUNTERS
    use_060()
    if R3:
        return
    R3 = True
    i = FIELD_NAMES.index("hold_wear")
    FIELDS[i] = ("hold_wear", 0, 2, 2)
    FIELDS.extend(FIELDS_R3)
    FIELD_NAMES.extend(f[0] for f in FIELDS_R3)
    COUNTERS = COUNTERS + COUNTERS_R3


# --- P6-09d r4 (the same spec at r4; lead rulings L-46, L-47): chained orthogonal joins (8.2), the den's least depth (7.4) ---
R4 = False
FIELDS_R4 = [("hold_join_chain", 0, 1, 1), ("hold_den_deep_min", 1, 4, 2)]     # 10 (r4): after hold_items, in this order
ABSENT_R4 = dict(hold_join_chain=0, hold_den_deep_min=1)
FIELDS_R3N = 63
ROW_DEEP_MAX_R4 = 7                                                             # 10 (r4): the shipped value; absent stays 6


def use_060_r4():
    """Switches the module to the r4 rules of P6-09d. The r3 rules stay runnable: `use_060_r3()` alone gives the module
    as it was at r3, and under r4 a tuning with the two r4 fields absent and hold_row_deep_max 6 gives r3's rows."""
    global R4, HOLDS_FIXTURES
    use_060_r3()
    if R4:
        return
    R4 = True
    i = FIELD_NAMES.index("hold_row_deep_max")
    FIELDS[i] = ("hold_row_deep_max", 1, 16, ROW_DEEP_MAX_R4)
    FIELDS.extend(FIELDS_R4)
    FIELD_NAMES.extend(f[0] for f in FIELDS_R4)
    HOLDS_FIXTURES = HOLDS_FIXTURES + ("holds-r3",)


def shipped_tuning():
    return {f[0]: f[3] for f in FIELDS}


def meta_keys():
    return sorted("structures." + n for n in FIELD_NAMES + list(COUNTERS))


def structures_order(t):
    """15 `structures_order`: the messages, each with the prefix `structures: `."""
    m = []
    if t["quarter_pop_2"] > t["quarter_pop_3"]:
        m.append("quarter_pop_2 is above quarter_pop_3")
    for name, word in (("collapse", "collapse chances"), ("damage", "damage chances"), ("cavein", "cavein chances"),
                       ("storeys_lost", "lost storeys")):
        if not t[name + "_2"] <= t[name + "_3"] <= t[name + "_4"]:
            m.append("%s descend" % word)
    if t["burrow_mouth_min"] > t["burrow_mouth_max"]:
        m.append("burrow_mouth_min is above burrow_mouth_max")
    if V060 and t["hold_rooms_min"] > t["hold_rooms_max"]:
        m.append("hold_rooms_min is above hold_rooms_max")     # P6-09d 10: last
    if R3 and t["hold_hub_shift_min"] > t["hold_hub_shift_max"]:
        m.append("hold_hub_shift_min is above hold_hub_shift_max")     # 10 (r3): after it
    if R3 and 0 < t["hold_sink_levels"] < t["quarter_levels_max"]:
        m.append("hold_sink_levels is below quarter_levels_max")
    return ["structures: " + x for x in m]


def tuning_in_range(t):
    return all(lo <= t[n] <= hi for n, lo, hi, _ in FIELDS)


class Fatal(Exception):
    pass


# --- 2: arithmetic, cardinals, the local frame ------------------------------------------------------------------------------
def rnd(a, n):
    return (2 * a + n) // (2 * n)


def isqrt(n):
    if n < 0:
        raise Fatal("isqrt of a negative number")
    x = int(n ** 0.5)
    while x * x > n:
        x -= 1
    while (x + 1) * (x + 1) <= n:
        x += 1
    return x


def as_i64(u):
    u &= (1 << 64) - 1
    return u - (1 << 64) if u >= (1 << 63) else u


CARD = ((0, -1), (1, 0), (0, 1), (-1, 0))


def card(v):
    x, y = v
    if abs(x) > abs(y):
        return 1 if x > 0 else 3
    return 2 if y > 0 else 0


def frame(d):
    """(F, R) of facing d."""
    phi = (d + 2) % 4
    return CARD[phi], CARD[(phi + 1) % 4]


def local_to_plan(en, d, a, b):
    F, R = frame(d)
    return (en[0] + a * F[0] + b * R[0], en[1] + a * F[1] + b * R[1])


def room_rect(en, d, rc):
    """Stored rectangle (u0, v0, u1, v1) of the step rectangle rc = (f0, r0, f1, r1)."""
    p = local_to_plan(en, d, 2 * rc[0], 2 * rc[1])
    q = local_to_plan(en, d, 2 * rc[2], 2 * rc[3])
    return (min(p[0], q[0]), min(p[1], q[1]), max(p[0], q[0]), max(p[1], q[1]))


def chance(u, p):
    """P6-04a 2: chance(u, p) = pick(u, 1000) < p."""
    return nr.pick(u, 1000) < p


pick = nr.pick


class Draws:
    """The four keyed streams of 16 for one seed."""

    def __init__(self, seed):
        self.seed = seed
        self.KS, self.KG, self.KW, self.KO = (cr.stream_key(seed, n) for _, n in STREAMS)

    def S(self, w, kap, b, k):
        return nr.draw(self.KS, w, kap, b, k)

    def G(self, w, kap, b, k):
        return nr.draw(self.KG, w, kap, b, k)

    def W(self, w, kap, b, k):
        return nr.draw(self.KW, w, kap, b, k)

    def O(self, w, kap, b, k):
        return nr.draw(self.KO, w, kap, b, k)


# --- rooms, links, levels -----------------------------------------------------------------------------------------------------
SPECIAL_ROLES = (7, 8, 9, 10)   # 7.9: inhabitant room or horror's chamber, vault, burial chamber, gate chamber


class Room:
    def __init__(self, level, idx, rc, role, parent=None):
        self.level, self.idx, self.rc, self.role, self.parent = level, idx, rc, role, parent
        self.depth = 0 if parent is None else parent.depth + 1
        self.state, self.site, self.part, self.lots, self.seq = 0, 0, 0, 0, 0
        self.tlink = None      # the tree link (7.3; T-6 for stair rooms)
        self.outline = []      # local metres (7.8)
        self.plan_rc = None    # a hold's plan room: the stored rectangle itself
        self.b = 0             # b_i

    f0 = property(lambda s: s.rc[0])
    r0 = property(lambda s: s.rc[1])
    f1 = property(lambda s: s.rc[2])
    r1 = property(lambda s: s.rc[3])
    wf = property(lambda s: s.rc[2] - s.rc[0])
    wr = property(lambda s: s.rc[3] - s.rc[1])
    special = property(lambda s: s.role in SPECIAL_ROLES)

    def middle(self):
        return (self.rc[0] + self.rc[2], self.rc[1] + self.rc[3])


class Link:
    def __init__(self, kind, level, to_level, a, b, pts, state=0, width=2, part=0, plan_pts=False):
        self.kind, self.level, self.to_level, self.a, self.b = kind, level, to_level, a, b
        self.pts, self.state, self.width, self.part = pts, state, width, part
        self.plan_pts = plan_pts     # points already in plan units
        self.to_structure, self.to_room, self.seq = 0, 0, 0
        self.loop = False
        self.corr = None             # the corridor rectangle of a passage (steps)
        self.way_in = False


class Level:
    def __init__(self, index, kind, ordinal, event=0):
        self.index, self.kind, self.ordinal, self.event = index, kind, ordinal, event
        self.rooms, self.corr, self.loops = [], [], []
        self.entrance = False    # the level that holds the entrance (7.3 (d))
        self.rough = False
        self.fam = 0
        self.entry = None
        self.down = None         # the link to the next level
        self.next_idx = 0
        self.lam = index + LAMBDA_OFF
        if not -32 <= index <= 31:
            raise Fatal("a level index outside -32..31")

    def b(self, i):
        if i >= 4093:
            raise Fatal("a level with 4093 or more rooms")
        return 4096 * self.lam + i

    def take(self, n=1):
        i = self.next_idx
        self.next_idx += n
        return i


def overlap(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


# --- 7.3: attaching -----------------------------------------------------------------------------------------------------------
def slide_range(p, size, sigma):
    wf, wr = size
    return (1 - wr, p.wr - 1) if sigma in (0, 2) else (1 - wf, p.wf - 1)


def centred(p, size, sigma):
    return (p.wr - size[1]) // 2 if sigma in (0, 2) else (p.wf - size[0]) // 2


def attach(prc, size, sigma, gamma, s):
    """7.3: (rectangle of c, corridor or None, m) for c of `size` against the rectangle prc."""
    pf0, pr0, pf1, pr1 = prc
    wf, wr = size
    if sigma == 0:
        f0, r0 = pf1 + gamma, pr0 + s
    elif sigma == 2:
        f0, r0 = pf0 - gamma - wf, pr0 + s
    elif sigma == 1:
        r0, f0 = pr1 + gamma, pf0 + s
    else:
        r0, f0 = pr0 - gamma - wr, pf0 + s
    rc = (f0, r0, f0 + wf, r0 + wr)
    if sigma in (0, 2):
        m = (max(pr0, r0) + min(pr1, r0 + wr) - 1) // 2
    else:
        m = (max(pf0, f0) + min(pf1, f0 + wf) - 1) // 2
    corr = None
    if gamma > 0:
        corr = {0: (pf1, m, f0, m + 1), 2: (f0 + wf, m, pf0, m + 1), 1: (m, pr1, m + 1, r0),
                3: (m, r0 + wr, m + 1, pr0)}[sigma]
    return rc, corr, m


def door_point(prc, sigma, m):
    """7.3: the door's point on p's wall, local metres."""
    return {0: (2 * prc[2], 2 * m + 1), 2: (2 * prc[0], 2 * m + 1), 1: (2 * m + 1, 2 * prc[3]),
            3: (2 * m + 1, 2 * prc[1])}[sigma]


def far_point(crc, sigma, m):
    """The matching point on c's wall."""
    return {0: (2 * crc[0], 2 * m + 1), 2: (2 * crc[2], 2 * m + 1), 1: (2 * m + 1, 2 * crc[1]),
            3: (2 * m + 1, 2 * crc[3])}[sigma]


def winding(prc, sigma, m, gamma, laterals):
    """7.8: the inner points of a passage of gap gamma; laterals(j) gives pick(...) - 1 for j = 1.."""
    q = max(1, (gamma + 15) // 16)
    out = []
    for j in range(1, (gamma - 1) // q + 1):
        lat = 2 * m + 1 + laterals(j)
        along = 2 * q * j
        out.append({0: (2 * prc[2] + along, lat), 2: (2 * prc[0] - along, lat), 1: (lat, 2 * prc[3] + along),
                    3: (lat, 2 * prc[1] - along)}[sigma])
    return out


def outline(rc, cuts):
    """7.8: the outline of the step rectangle rc in local metres; cuts(c, axis) = pick(draw(.., 2c + axis), n) given n."""
    F0, R0, F1, R1 = 2 * rc[0], 2 * rc[1], 2 * rc[2], 2 * rc[3]
    Lf, Lr = F1 - F0, R1 - R0
    S = max(1, min(Lf, Lr) // 3)     # R2-3: both cuts are bounded by the shorter side
    cf = [1 + cuts(c, 0, S) for c in range(4)]
    crr = [1 + cuts(c, 1, S) for c in range(4)]
    pts = [(F0 + cf[0], R0), (F1 - cf[1], R0), (F1, R0 + crr[1]), (F1, R1 - crr[2]), (F1 - cf[2], R1), (F0 + cf[3], R1),
           (F0, R1 - crr[3]), (F0, R0 + crr[0])]
    out = []
    for p in pts:
        if not out or out[-1] != p:
            out.append(p)
    if len(out) > 1 and out[-1] == out[0]:
        out.pop()
    return out


def shared_run(a, b):
    """Two step rectangles that share a wall run of at least one step: (sigma of b against a, m) or None."""
    if a[2] == b[0] or a[0] == b[2]:
        lo, hi = max(a[1], b[1]), min(a[3], b[3])
        if hi - lo >= 1:
            return (0 if a[2] == b[0] else 2), (lo + hi - 1) // 2
    if a[3] == b[1] or a[1] == b[3]:
        lo, hi = max(a[0], b[0]), min(a[2], b[2])
        if hi - lo >= 1:
            return (1 if a[3] == b[1] else 3), (lo + hi - 1) // 2
    return None


# --- the builder of one structure -------------------------------------------------------------------------------------------
class Builder:
    """The resolved kit, the draws and the counters while one structure is laid."""

    def __init__(self, kit, style, t, D, w, kap, cnt, great=0):
        self.k, self.style, self.t, self.D, self.w, self.kap, self.cnt, self.great = kit, style, t, D, w, kap, cnt, great
        self.scale = style["scale"]
        self.links = []

    def sc(self, x):
        return max(1, rnd(x * self.scale, 1000))

    def sc0(self, x):
        return rnd(x * self.scale, 1000)

    def S(self, b, k):
        return self.D.S(self.w, self.kap, b, k)

    def G(self, b, k):
        return self.D.G(self.w, self.kap, b, k)

    def span(self, lo, hi, u):
        return self.k[lo] + pick(u, self.k[hi] - self.k[lo] + 1)

    def size_ord(self, L, i):
        return (self.sc(self.span("room_min", "room_max", self.S(L.b(i), 0))),
                self.sc(self.span("room_min", "room_max", self.S(L.b(i), 1))))

    def size_main(self, L, i):
        return (self.sc(self.span("main_min", "main_max", self.S(L.b(i), 0))),
                self.sc(self.span("main_min", "main_max", self.S(L.b(i), 1))))

    def size_vault(self):
        v = self.sc(self.k["vault"])
        return (v, v)

    def count(self, L):
        if self.great:
            return self.k["count_max"] + self.t["great_add"]
        return self.span("count_min", "count_max", self.S(4096 * L.lam + 4095, 0))

    # 7.3 fit
    def fits(self, L, rects, corr, e, gallery=False, extent=True):
        for rc in rects:
            if any(overlap(rc, r.rc) for r in L.rooms) or any(overlap(rc, c) for c in L.corr):
                return False
        if corr is not None:
            if any(overlap(corr, r.rc) for r in L.rooms) or any(overlap(corr, c) for c in L.corr):
                return False
            if any(overlap(corr, rc) for rc in rects):
                return False
        if extent and self.k["extent"] > 0 and not gallery and e is not None:
            x = self.sc(self.k["extent"])
            for rc in rects:
                if rc[0] < e.f0 - x or rc[2] > e.f1 + x or rc[1] < e.r0 - x or rc[3] > e.r1 + x:
                    return False
        if L.entrance:
            if any(rc[0] < 0 for rc in rects) or (corr is not None and corr[0] < 0):
                return False
        return True

    def add_room(self, L, idx, rc, role, parent=None, sigma=None, gamma=0, m=0, state=0):
        """Places a room; with a parent also its tree link (7.3)."""
        r = Room(L, idx, rc, role, parent)
        r.b = L.b(idx)
        if max(abs(2 * v) for v in rc) > COORD_MAX:
            raise Fatal("a room outside +-4096 m")
        L.rooms.append(r)
        if parent is not None:
            pts = [door_point(parent.rc, sigma, m)]
            if gamma > 0:
                if L.rough:
                    pts += winding(parent.rc, sigma, m, gamma,
                                   lambda j: pick(self.D.O(self.w, self.kap, r.b, 8 + j), 3) - 1)
                pts.append(far_point(rc, sigma, m))
            ln = Link(3 if gamma > 0 else 2, L.index, L.index, parent, r, pts, state, 2 * self.sc(1))
            if gamma > 0:
                _, ln.corr, _ = attach(parent.rc, (rc[2] - rc[0], rc[3] - rc[1]), sigma, gamma,
                                       (rc[1] - parent.r0) if sigma in (0, 2) else (rc[0] - parent.f0))
                L.corr.append(ln.corr)
            r.tlink = ln
        if L.rough:
            r.outline = outline(rc, lambda c, ax, n: pick(self.D.O(self.w, self.kap, r.b, 2 * c + ax), n))
        return r

    def far_rect(self, grc, sigma, fsize):
        """9.1: the far room of a unit against its guard rectangle on side sigma; (rectangle, m)."""
        wf, wr = fsize
        if sigma in (0, 2):
            lat = grc[3] - grc[1]
            wr = min(wr, lat)
            s = (lat - wr) // 2
        else:
            lat = grc[2] - grc[0]
            wf = min(wf, lat)
            s = (lat - wf) // 2
        rc, _, m = attach(grc, (wf, wr), sigma, 0, s)
        return rc, m

    def try_place(self, L, e, p, size, sigma, gamma, s, far=None, gallery=False, extent=True, test=True):
        rc, corr, m = attach(p.rc, size, sigma, gamma, s)
        rects = [rc]
        fr = None
        if far is not None:
            fr = self.far_rect(rc, sigma, far)
            rects.append(fr[0])
        if test and not self.fits(L, rects, corr, e, gallery, extent):
            return None
        return (rc, m, fr)

    def frontier(self, L, i, size, far):
        """7.4: the frontier placement of a special (or unit)."""
        p = max(L.rooms, key=lambda r: (r.f1, -r.idx))
        gamma = self.sc0(self.span("gap_min", "gap_max", self.G(L.b(i), 64)))
        lo, hi = slide_range(p, size, 0)
        s = lo + pick(self.G(L.b(i), 65), hi - lo + 1)
        got = self.try_place(L, None, p, size, 0, gamma, s, far, extent=False, test=False)
        rects = [got[0]] + ([got[2][0]] if got[2] else [])
        _, corr, _ = attach(p.rc, size, 0, gamma, s)
        if not self.fits(L, rects, corr, None, extent=False):
            raise Fatal("the frontier placement does not fit (7.4 says it always does)")
        self.cnt["frontier"] += 1
        return p, 0, gamma, got

    def special(self, L, e, spec):
        """Places one special or unit (9.1) on a level of family 2, 3 or 4. spec: role, size ('main' or 'vault'),
        far (None or (role, 'vault' | 'main')), lock (state of the unit's door), rule ('deep', 'any', 'end'), site."""
        i = L.take(2 if spec.get("far") else 1)
        size = self.size_vault() if spec["size"] == "vault" else self.size_main(L, i)
        far = None
        if spec.get("far"):
            far = self.size_vault() if spec["far"][1] == "vault" else self.size_main(L, i + 1)
        b = L.b(i)
        fam = L.fam
        got = None
        for t in range(self.t["attempts"]):
            if fam == 2:
                p = [r for r in L.rooms if r.role == 15][-1] if any(r.role == 15 for r in L.rooms) else L.entry
                sigma = 0
                gamma = self.sc(self.span("gap_min", "gap_max", self.G(b, 8 * t + 3)))
                s = centred(p, size, 0)
            else:
                if fam == 4:
                    cands = [r for r in L.rooms if r.role == 16]
                    if not cands:
                        cands = [L.entry]    # T-9: a level whose galleries all dropped keeps its entry room as parent
                else:
                    cands = [r for r in L.rooms if not r.special]
                if spec["rule"] == "deep":
                    p = max(cands, key=lambda r: (r.depth, r.f1, -r.idx))
                else:
                    p = cands[pick(self.G(b, 8 * t + 1), len(cands))]
                sigma = pick(self.G(b, 8 * t + 2), 4)
                gamma = 0 if fam == 4 else self.sc0(self.span("gap_min", "gap_max", self.G(b, 8 * t + 3)))
                lo, hi = slide_range(p, size, sigma)
                s = lo + pick(self.G(b, 8 * t + 4), hi - lo + 1)
            got = self.try_place(L, e, p, size, sigma, gamma, s, far)
            if got:
                break
        if not got:
            p, sigma, gamma, got = self.frontier(L, i, size, far)
        rc, m, fr = got
        g = self.add_room(L, i, rc, spec["role"], p, sigma, gamma, m)
        g.site = spec.get("site", 0) if spec["role"] == 9 else 0
        f = None
        if fr:
            f = self.add_room(L, i + 1, fr[0], spec["far"][0], g, sigma, 0, fr[1], spec.get("lock", 0))
        return g, f

    # 7.9
    def loops(self, L, lmax=None, lpm=None):
        lmax = self.k["loops_max"] if lmax is None else lmax
        lpm = self.k["loop_permille"] if lpm is None else lpm
        n = 0
        rooms = sorted(L.rooms, key=lambda r: r.idx)
        linked = set()
        for r in L.rooms:
            if r.tlink is not None and r.tlink.a is not None and r.tlink.a.level is L:
                linked.add((min(r.idx, r.tlink.a.idx), max(r.idx, r.tlink.a.idx)))
        for x in rooms:
            for y in rooms:
                if x.idx >= y.idx or n >= lmax:
                    continue
                if x.special or y.special or (x.idx, y.idx) in linked:
                    continue
                sr = shared_run(x.rc, y.rc)
                if sr is None:
                    continue
                if chance(self.D.W(self.w, self.kap, 4096 * L.lam + x.idx, y.idx), lpm):
                    ln = Link(2, L.index, L.index, x, y, [door_point(x.rc, sr[0], sr[1])], 0, 2 * self.sc(1))
                    ln.loop = True
                    L.loops.append(ln)
                    n += 1


def entry_rect(size, at):
    """7.2: the entry room's rectangle; at = None on the level that holds the entrance, else the local point (a, b)."""
    wf, wr = size
    if at is None:
        return (0, -(wr // 2), wf, -(wr // 2) + wr)
    f0, r0 = (at[0] - wf + 1) // 2, (at[1] - wr + 1) // 2
    return (f0, r0, f0 + wf, r0 + wr)


# --- 7.4: cavern ------------------------------------------------------------------------------------------------------------------
def grow_cavern(B, L, at, specials):
    L.fam = 3
    i = L.take()
    e = B.add_room(L, i, entry_rect(B.size_main(L, i), at), 1)
    L.entry = e
    n = B.count(L)
    for _ in range(n):
        i = L.take()
        size = B.size_ord(L, i)
        b = L.b(i)
        got = None
        for t in range(B.t["attempts"]):
            ns = [r for r in L.rooms if not r.special]
            if chance(B.G(b, 8 * t), B.k["branch"]):
                p = ns[-1]
            else:
                p = ns[pick(B.G(b, 8 * t + 1), len(ns))]
            sigma = pick(B.G(b, 8 * t + 2), 4)
            gamma = B.sc0(B.span("gap_min", "gap_max", B.G(b, 8 * t + 3)))
            lo, hi = slide_range(p, size, sigma)
            s = lo + pick(B.G(b, 8 * t + 4), hi - lo + 1)
            got = B.try_place(L, e, p, size, sigma, gamma, s)
            if got:
                B.add_room(L, i, got[0], 2, p, sigma, gamma, got[1])
                break
        if not got:
            B.cnt["rooms_dropped"] += 1
    out = [B.special(L, e, sp) for sp in specials]
    B.loops(L)
    return out


# --- 7.6: mine ----------------------------------------------------------------------------------------------------------------------
def rich_side(B, L, e, ore_at):
    """7.6 step 2: 1 (right) or 3 (left); ore_at(a, b) reads the layer at local metres."""
    a = 2 * e.f1 + B.t["ore_sample_m"]
    qr, ql = ore_at(a, B.t["ore_sample_m"]), ore_at(a, -B.t["ore_sample_m"])
    if qr != ql:
        return 1 if qr > ql else 3
    return 1 if chance(B.S(4096 * L.lam + 4094, 0), 500) else 3


def junction_count(nd):
    return (2 * nd + 2) // 3


def lay_mine(B, L, at, specials, ore_at):
    L.fam = 2
    i = L.take()
    e = B.add_room(L, i, entry_rect(B.size_main(L, i), at), 1)
    L.entry = e
    rc_row = e.r0 + e.wr // 2
    rho = rich_side(B, L, e, ore_at)
    nd = B.count(L)
    nj = junction_count(nd)
    prev = e
    for j in range(1, nj + 1):
        i = L.take()
        gamma = B.sc(B.span("gap_min", "gap_max", B.S(L.b(i), 0)))
        rc = (prev.f1 + gamma, rc_row, prev.f1 + gamma + 1, rc_row + 1)
        if not B.fits(L, [rc], (prev.f1, rc_row, rc[0], rc_row + 1), None, extent=False):
            raise Fatal("a junction does not fit (7.6 says it always does)")
        J = B.add_room(L, i, rc, 15, prev, 0, gamma, rc_row)
        prev = J
        sides = [rho] + ([4 - rho] if j <= nd - nj else [])
        for sigma in sides:
            first = L.next_idx
            nw = B.span("sub_min", "sub_max", B.S(L.b(first), 2))
            p = J
            alive = True
            for _ in range(nw):
                i = L.take()
                if not alive:
                    B.cnt["rooms_dropped"] += 1
                    continue
                size = B.size_ord(L, i)
                got = None
                for t in range(B.t["attempts"]):
                    gamma = B.sc(B.span("span_min", "span_max", B.G(L.b(i), 8 * t + 3)))
                    got = B.try_place(L, e, p, size, sigma, gamma, centred(p, size, sigma), extent=False)
                    if got:
                        p = B.add_room(L, i, got[0], 13, p, sigma, gamma, got[1])
                        break
                if not got:
                    alive = False
                    B.cnt["rooms_dropped"] += 1
    L.station = prev
    out = [B.special(L, e, sp) for sp in specials]
    B.loops(L)
    return out


# --- 7.7: crypt ---------------------------------------------------------------------------------------------------------------------
def lay_crypt(B, L, at, specials, add_galleries=0):
    L.fam = 4
    i = L.take()
    e = B.add_room(L, i, entry_rect(B.size_main(L, i), at), 1)
    L.entry = e
    ng = min(GALLERIES_MAX, B.count(L) + add_galleries)
    spine = None
    for k in range(1, ng + 1):
        i = L.take()
        ln = B.sc(B.span("span_min", "span_max", B.S(L.b(i), 0)))
        if k == 1:
            size = (ln, 1)
            got = B.try_place(L, e, e, size, 0, 0, centred(e, size, 0), gallery=True)
            if got:
                spine = B.add_room(L, i, got[0], 16, e, 0, 0, got[1])
        else:
            got = None
            if spine is not None:
                size = (1, ln)
                s = ((k // 2) * spine.wf) // (ng // 2 + 1)
                sigma = 1 if k % 2 == 0 else 3
                got = B.try_place(L, e, spine, size, sigma, 0, s, gallery=True)
                if got:
                    B.add_room(L, i, got[0], 16, spine, sigma, 0, got[1])
        if not got:
            B.cnt["rooms_dropped"] += 1
    L.spine = spine
    nc = B.span("sub_min", "sub_max", B.S(4096 * L.lam + 4093, 0))
    for _ in range(nc):
        i = L.take()
        b = L.b(i)
        niche = chance(B.S(b, 2), B.t["niche_permille"])
        size = (1, 1) if niche else B.size_ord(L, i)
        gals = [r for r in L.rooms if r.role == 16]
        got = None
        for t in range(B.t["attempts"]):
            if not gals:
                break
            g = gals[pick(B.G(b, 8 * t + 1), len(gals))]
            sigma = (1 if g is spine else 0) + 2 * pick(B.G(b, 8 * t + 2), 2)
            lo, hi = slide_range(g, size, sigma)
            s = lo + pick(B.G(b, 8 * t + 4), hi - lo + 1)
            got = B.try_place(L, e, g, size, sigma, 0, s)
            if got:
                B.add_room(L, i, got[0], 17 if niche else 2, g, sigma, 0, got[1])
                break
        if not got:
            B.cnt["rooms_dropped"] += 1
    out = [B.special(L, e, sp) for sp in specials]
    B.loops(L)
    return out


# --- 7.5: built floors --------------------------------------------------------------------------------------------------------------
def split_floor(B, lam, rect, need_two):
    """The leaves of a floor rectangle, sorted by (f0, r0)."""
    m = B.sc(B.k["room_min"])
    M = max(m, B.sc(B.k["room_max"]))
    leaves = []

    def cut(rc, c, axis):
        if axis == 0:
            return (rc[0], rc[1], c, rc[3]), (c, rc[1], rc[2], rc[3])
        return (rc[0], rc[1], rc[2], c), (rc[0], c, rc[2], rc[3])

    def rec(rc, node, depth):
        lf, lr = rc[2] - rc[0], rc[3] - rc[1]
        axis = 0 if lf >= lr else 1
        ln = max(lf, lr)
        b = 4096 * lam + node
        if ln < 2 * m or depth == B.t["split_depth"] or (ln <= M and not chance(B.S(b, 4), B.t["split_permille"])):
            leaves.append(rc)
            return
        c = rc[axis] + m + pick(B.S(b, 5), ln - 2 * m + 1)
        lo, hi = cut(rc, c, axis)
        rec(lo, 2 * node, depth + 1)
        rec(hi, 2 * node + 1, depth + 1)

    rec(rect, 1, 0)
    if need_two and len(leaves) == 1:
        rc = leaves[0]
        lf, lr = rc[2] - rc[0], rc[3] - rc[1]
        axis = 0 if lf >= lr else 1
        leaves = list(cut(rc, rc[axis] + max(lf, lr) // 2, axis))
    return sorted(leaves)


def lay_floor(B, L, rect, entry_step, need_two):
    """7.5: divides the floor, lays the breadth-first doors; returns the far leaf D. entry_step: a step (f, r) or a
    local metre point ('m', a, b) that the entry leaf holds."""
    L.fam = 1
    leaves = split_floor(B, L.lam, rect, need_two)
    L.leaves = leaves

    def holds(rc):
        if entry_step[0] == "m":
            return 2 * rc[0] <= entry_step[1] < 2 * rc[2] and 2 * rc[1] <= entry_step[2] < 2 * rc[3]
        return rc[0] <= entry_step[0] < rc[2] and rc[1] <= entry_step[1] < rc[3]
    start = [i for i, rc in enumerate(leaves) if holds(rc)]
    if not start:
        raise Fatal("no leaf holds the floor's entry point")
    byidx = {}
    e = Room(L, start[0], leaves[start[0]], 1)
    e.b = 0
    L.rooms.append(e)
    L.entry = e
    byidx[start[0]] = e
    queue = [e]
    while queue:
        p = queue.pop(0)
        for i, rc in enumerate(leaves):
            if i in byidx:
                continue
            sr = shared_run(p.rc, rc)
            if sr is None:
                continue
            c = Room(L, i, rc, 2, p)
            c.tlink = Link(2, L.index, L.index, p, c, [door_point(p.rc, sr[0], sr[1])], 0, 2 * B.sc(1))
            L.rooms.append(c)
            byidx[i] = c
            queue.append(c)
    if len(byidx) != len(leaves):
        raise Fatal("a floor's leaves are not connected")
    L.next_idx = len(leaves)
    return far_leaf(L)


def far_leaf(L):
    return max(L.rooms, key=lambda r: (r.depth, r.f1, -r.idx))


def in_core2(room, core):
    """9.2, 12.3: the room's middle lies in the doubled core rectangle (T-10: the closed rectangle)."""
    mf, mr = room.middle()
    return 2 * core[0] <= mf <= 2 * core[2] and 2 * core[1] <= mr <= 2 * core[3]


# --- the points codec (P6-08 4) ----------------------------------------------------------------------------------------------
def _leb(v):
    out = bytearray()
    while True:
        c = v & 0x7F
        v >>= 7
        if v:
            out.append(c | 0x80)
        else:
            out.append(c)
            return bytes(out)


def _zz(a):
    return 2 * a if a >= 0 else -2 * a - 1


def encode_points(pts):
    """A varint count, the first point, then deltas, all zigzag; no points: zero bytes (17.1)."""
    if not pts:
        return b""
    out = bytearray(_leb(len(pts)))
    px, py = 0, 0
    for x, y in pts:
        out += _leb(_zz(x - px)) + _leb(_zz(y - py))
        px, py = x, y
    return bytes(out)


def decode_points(b):
    """The strict decoder: None for a non-minimal varint, a short blob, trailing bytes or a count of 0 (T-27)."""
    if len(b) == 0:
        return []
    pos = 0

    def var():
        nonlocal pos
        v, sh = 0, 0
        while True:
            if pos >= len(b):
                raise ValueError
            c = b[pos]
            pos += 1
            v |= (c & 0x7F) << sh
            sh += 7
            if not c & 0x80:
                if c == 0 and sh > 7:
                    raise ValueError
                return v
    try:
        n = var()
        if n == 0:
            return None
        pts, px, py = [], 0, 0
        for _ in range(n):
            zx, zy = var(), var()
            px += (zx >> 1) if zx % 2 == 0 else -((zx + 1) >> 1)
            py += (zy >> 1) if zy % 2 == 0 else -((zy + 1) >> 1)
            pts.append((px, py))
        return pts if pos == len(b) else None
    except ValueError:
        return None


# --- inputs -------------------------------------------------------------------------------------------------------------------
class Plan:
    """A settlement plan as the stage reads it: id, sett, kit, ax, ay, cx, cy, parts (dicts seq, kind, use, width,
    ref, pts, below), foot (the 16 footprint points, [] for an empty plan)."""

    def __init__(self, pid, sett, kit, ax, ay, cx, cy, parts):
        self.id, self.sett, self.kit, self.ax, self.ay, self.C, self.parts = pid, sett, kit, ax, ay, (cx, cy), parts
        self.O = (16 * ax + 8, 16 * ay + 8)
        foot = [p for p in parts if p["kind"] == 1]
        self.foot = foot[0]["pts"] if foot else []
        self.empty = not parts

    def part(self, seq):
        return self.parts[seq - 1] if 1 <= seq <= len(self.parts) else None

    def inside(self, X, Y):
        """PlanIndex::inside (P6-08 7.4) at map metres."""
        if not self.foot:
            return False
        return star_inside(self.C, self.foot, (X - self.O[0], Y - self.O[1]))


def star_inside(C, V, P):
    n = len(V)
    for k in range(n):
        a, b = V[k], V[(k + 1) % n]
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


def centroid(pts):
    return (rnd(sum(p[0] for p in pts), 4), rnd(sum(p[1] for p in pts), 4))


class Inp:
    """Everything the stage reads (2), from a world file or a hand grid. Attributes:
    seed, E, n (cells), t, kits {type: dict}, styles {race: dict}, D (Draws), decay_years (3),
    in_map(X, Y), wet(X, Y), h(X, Y), ore(X, Y), stone(cx, cy),
    sites {id: dict(kind, x, y, settlement, founder_civ, origin_year, ended, ending, layout_seed)},
    dung {site: dict(itype, inh, goal_type, goal, levels)}, prizes {site: [dict(id, kind, ref)]},
    occ {site: (type, id)}, digs set of (type, id), tomb_fig {tomb: (figure, ruler 0/1)}, barrow_figs {barrow: [figure]},
    books {site: [(id, place)]}, chron {site: [id]}, sett {id: dict(x, y, founded, ruined, ending, pop, year)},
    plan {settlement: Plan}, plan_kit {race: dict(above, tunnel, veil_m, veil_welcome_m)}, civ_race {civ: race},
    deep {mine: [(event, depth)]}, warren {settlement: [(event, depth)]}, wseal {settlement: [event]},
    roads [dict(id, kind, trace, built, cells)], races [(id, key)]."""

    def __init__(self):
        self.sites, self.dung, self.prizes, self.occ, self.digs = {}, {}, {}, {}, set()
        self.tomb_fig, self.barrow_figs, self.books, self.chron, self.sett, self.plan = {}, {}, {}, {}, {}, {}
        self.plan_kit, self.civ_race, self.deep, self.warren, self.wseal, self.roads, self.races = {}, {}, {}, {}, {}, [], []
        self.digger_rows = []
        self._road_cells = None
        self.sbooks, self.schron = {}, {}    # P6-09d 9.2: {settlement: [spellbook id with site 0]}, {settlement: [(chronicle id, site)]}
        self.cls = {}

    def occupant(self, sid):
        return self.occ.get(sid, (0, 0))

    def is_digger(self, q):
        return q[0] in (1, 2, 6, 7, 8) and q in self.digs

    def footprints_at(self, X, Y):
        """The settlements whose plan footprint holds the map point."""
        return [s for s, pl in self.plan_near(X, Y) if pl.inside(X, Y)]

    def plan_near(self, X, Y):
        if not hasattr(self, "_plans"):
            self._plans = sorted(self.plan.items())
        return [(s, pl) for s, pl in self._plans if abs(pl.O[0] + pl.C[0] - X) <= 1200 and abs(pl.O[1] + pl.C[1] - Y) <= 1200]

    def road_cells(self):
        if self._road_cells is None:
            idx = {}
            for r in self.roads:
                if r["kind"] == ROAD_SEA or r["built"] > self.E:
                    continue
                for ci, c in enumerate(r["cells"]):
                    if r["trace"] == 4 and self.wet(16 * c[0] + 8, 16 * c[1] + 8):
                        continue    # T-11: a ferry road's water crossing cells
                    idx.setdefault(c, []).append((r["id"], ci))
            self._road_cells = idx
        return self._road_cells


ROAD_SEA = 4
PLOT_USE = {3: 28, 4: 15, 5: 24, 6: 12, 7: 25, 8: 13, 9: 14, 10: 26, 13: 16}
SITE_KINDS = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 15, 16)


def below_settlement(inp, s):
    pl = inp.plan.get(s)
    if pl is None or pl.empty:
        return False
    k = inp.plan_kit.get(pl.kit)
    if k is None or not (k["above"] < 1000 and k["tunnel"] > 0):
        return False
    return any(p["kind"] == 11 or (p["kind"] == 7 and p["below"]) for p in pl.parts)


def plot_of(inp, sid, use=None):
    s = inp.sites[sid]
    pl = inp.plan.get(s["settlement"])
    if pl is None:
        return None
    use = PLOT_USE.get(s["kind"]) if use is None else use
    for p in pl.parts:
        if p["kind"] == 7 and p["ref"] == sid and p["use"] == use:
            return p
    return None


def burial_grounds(inp):
    """P6-04 6.5: settlement -> its rulers' tombs ascending (T-12: a ruler's tomb with settlement 0 is a ground of its
    own, keyed by the negated tomb id)."""
    g = {}
    for sid in sorted(inp.sites):
        s = inp.sites[sid]
        if s["kind"] == 13 and inp.tomb_fig.get(sid, (0, 0))[1] == 1:
            g.setdefault(s["settlement"] if s["settlement"] > 0 else -sid, []).append(sid)
    return g


def classify(inp):
    """4.2: site -> (role, structure type or 0, the first tomb for a member tomb else 0)."""
    grounds = burial_grounds(inp)
    first = {t: ts[0] for ts in grounds.values() for t in ts}
    out = {}
    for sid in sorted(inp.sites):
        x = inp.sites[sid]
        k, s = x["kind"], x["settlement"]
        if k not in SITE_KINDS:
            continue
        row = sid in inp.dung
        below = s > 0 and below_settlement(inp, s)
        plot = plot_of(inp, sid) if k in PLOT_USE else None
        r = (5, 0, 0)
        if k in (1, 16):
            r = (2, 13, 0) if below else ((1, 9, 0) if s > 0 else (1, 7, 0))
        elif k == 2:
            r = (1, 6, 0)
        elif k == 3:
            r = (1, 8, 0)
        elif k == 4:
            r = (3, 0, 0) if plot else ((1, 1, 0) if s == 0 else r)
        elif k == 5:
            r = (3, 0, 0) if plot else ((1, 2, 0) if s == 0 else r)
        elif k == 6:
            r = (1, 3, 0) if row else ((3, 0, 0) if plot else ((1, 3, 0) if s == 0 else r))
        elif k == 7:
            r = (1, 4, 0)
        elif k == 8:
            r = (3, 0, 0) if plot else r
        elif k == 9:
            r = (3, 0, 0) if plot else ((1, 5, 0) if s == 0 else r)
        elif k == 10:
            r = (3, 0, 0) if plot else r
        elif k == 12:
            r = (1, 12, 0)
        elif k == 13:
            if sid in first:
                r = (1, 11, 0) if first[sid] == sid else (2, 11, first[sid])
            else:
                r = (1, 10, 0)
        elif k == 15:
            r = ((2, 13, 0) if below else (1, 9, 0)) if row else (4, 0, 0)
        out[sid] = r
    return out, grounds


class St:
    """One structure while it is laid."""

    def __init__(self):
        self.levels, self.rooms, self.links, self.items = [], [], [], []
        self.parent, self.parent_room, self.plan_id, self.part, self.road = 0, 0, 0, 0, 0
        self.great, self.catacomb, self.storeys_lost, self.hidden = 0, 0, 0, 0
        self.veil, self.veil_welcome = 0, 0
        self.site_rooms = {}     # site -> dict(inh, vault, gate, burial)
        self.book_room = None
        self.landmark = None     # keep, sanctuary or altar
        self.core = None
        self.plain = False

    def to_plan(self, p):
        return local_to_plan((self.eu, self.ev), self.facing, p[0], p[1])

    def O(self):
        return (16 * self.ax + 8, 16 * self.ay + 8)

    def to_map(self, p):
        q = self.to_plan(p)
        return (16 * self.ax + 8 + q[0], 16 * self.ay + 8 + q[1])


def resolve_kit(kit, style):
    k = dict(kit)
    k["shape"] = style["built"] if kit["shape"] == 1 else kit["shape"]
    k["descent"] = style["descent"] if kit["descent"] == 0 else kit["descent"]
    return k


def decay_band(years, age):
    return 1 + sum(1 for y in years if y <= age)


def vault_needed(inp, x):
    return bool(inp.prizes.get(x)) or (x in inp.dung and inp.dung[x]["goal_type"] == 3)


def catacomb_rule(t, n, pop, age, T):
    """9.3: (catacomb flag, T_c)."""
    cat = n >= t["catacomb_tombs"] or (n >= 2 and (pop >= t["catacomb_pop"] or age >= t["catacomb_years"]))
    if not cat:
        return 0, T
    return 1, min(4, max(T, t["catacomb_levels"] + (1 if n >= 2 * t["catacomb_tombs"] else 0)))


def tomb_ordinals(tombs, levels_of, cat, T, Tc):
    """9.3: tomb -> ordinal; levels_of(x) is the tomb's dungeon.levels or None."""
    out, k = {}, 0
    for x in tombs:
        lv = levels_of(x)
        if lv is not None:
            out[x] = Tc - (T - lv) if cat else lv
        else:
            out[x] = 1 + (k % Tc) if cat else 1     # R2-2: the plain line fills every level
            k += 1
    return out


def downhill(inp, P):
    best, bk = None, 0
    for k in range(4):
        v = inp.h(P[0] + 16 * CARD[k][0], P[1] + 16 * CARD[k][1])
        if best is None or v < best:
            best, bk = v, k
    return bk


def ring_scan(lo, hi):
    """Offsets (i, j) ordered by (max(|i|, |j|), j, i) for lo <= ring <= hi."""
    for ring in range(lo, hi + 1):
        for j in range(-ring, ring + 1):
            for i in range(-ring, ring + 1):
                if max(abs(i), abs(j)) == ring:
                    yield i, j


def wild_entrance(inp, O, own_sett, kit, top, cnt):
    """6.2: (En, facing d, road, entry)."""
    t = inp.t

    def free(P):
        return inp.in_map(P[0], P[1]) and not inp.wet(P[0], P[1]) and \
            all(s == own_sett for s in inp.footprints_at(P[0], P[1]))
    en = None
    for i, j in ring_scan(0, t["entry_search"]):
        P = (O[0] + 2 * i, O[1] + 2 * j)
        if free(P):
            en = (2 * i, 2 * j)
            break
    if en is None:
        en = (0, 0)
        cnt["entry_unplaced"] += 1
    P = (O[0] + en[0], O[1] + en[1])
    cell = (P[0] // 16, P[1] // 16)
    best = None
    rc = inp.road_cells()
    reach = t["road_reach_cells"]
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            c = (cell[0] + dx, cell[1] + dy)
            for rid, ci in rc.get(c, ()):
                key = ((16 * c[0] + 8 - P[0]) ** 2 + (16 * c[1] + 8 - P[1]) ** 2, rid, ci)
                if best is None or key < best[0]:
                    best = (key, c)
    road = 0
    if best is not None:
        road, ci = best[0][1], best[0][2]
        c = best[1]
        v = (16 * c[0] + 8 - P[0], 16 * c[1] + 8 - P[1])
        if v == (0, 0):
            cells = [r for r in inp.roads if r["id"] == road][0]["cells"]
            if len(cells) > 1:
                o = cells[ci - 1] if ci > 0 else cells[ci + 1]
                v = (16 * o[0] + 8 - P[0], 16 * o[1] + 8 - P[1])
        d = card(v)
    else:
        d = downhill(inp, P)

    def thr(k):
        Q = (P[0] + t["threshold_m"] * CARD[k][0], P[1] + t["threshold_m"] * CARD[k][1])
        return inp.in_map(Q[0], Q[1]) and not inp.wet(Q[0], Q[1])
    if not thr(d):
        for k in (d + 1, d + 2, d + 3):
            if thr(k % 4):
                d = k % 4
                break
        else:
            cnt["threshold_wet"] += 1
    entry = 1 if kit["yard"] > 0 else (2 if top == 0 else 3)
    return en, d, road, entry


# --- the pre-pass (4.4) ----------------------------------------------------------------------------------------------------------
def prepass(inp):
    cls, grounds = classify(inp)
    cnt = {c: 0 for c in COUNTERS}
    S = []
    holds = {}
    for s in sorted(inp.sett):
        if below_settlement(inp, s):
            st = St()
            st.type, st.owner_type, st.owner_id, st.kap, st.w = 13, 4, s, s, 101
            st.covered = [x for x in sorted(cls) if cls[x][0] == 2 and cls[x][1] == 13 and inp.sites[x]["settlement"] == s]
            st.pl = inp.plan[s]
            st.race = st.pl.kit
            holds[s] = st
            S.append(st)
    for x in sorted(cls):
        role, ty, _ = cls[x]
        if role != 1:
            continue
        st = St()
        site = inp.sites[x]
        st.type, st.owner_type, st.owner_id, st.kap, st.w = ty, 9, x, x, 1
        st.covered = [x] + [y for y in sorted(cls) if cls[y][0] == 2 and cls[y][2] == x]
        st.pl = inp.plan.get(site["settlement"]) if site["settlement"] > 0 else None
        if st.pl is not None and st.pl.empty:
            st.pl = None
        if ty == 9:
            st.race = st.pl.kit if st.pl is not None else 0
        elif ty in (7, 6):
            st.race = 0
        else:
            st.race = inp.civ_race.get(site["founder_civ"], 0)
        st.hold = holds.get(site["settlement"]) if ty == 8 else None
        S.append(st)
    for i, st in enumerate(S):
        st.id = i + 1
        kit = inp.kits[st.type]
        st.kit0 = kit
        st.style = inp.styles.get(st.race, inp.styles[0])
        if st.race not in inp.styles:
            st.race_style = 0
        st.k = resolve_kit(kit, st.style)
        st.family = kit["family"]
        st.rows = [x for x in st.covered if x in inp.dung]
        # levels T and the catacomb (5, 9.3)
        st.T, st.tombs = 1, []
        if st.owner_type == 9:
            x = st.owner_id
            if st.type == 11:
                st.tombs = list(st.covered)
                T = max([1] + [inp.dung[y]["levels"] for y in st.tombs if y in inp.dung])
                se = inp.sett.get(inp.sites[x]["settlement"])
                pop, age = (se["pop"], se["year"] - se["founded"]) if se else (0, 0)
                st.catacomb, Tc = catacomb_rule(inp.t, len(st.tombs), pop, age, T)
                st.tomb_ord = tomb_ordinals(st.tombs, lambda y: inp.dung[y]["levels"] if y in inp.dung else None,
                                            st.catacomb, T, Tc)
                st.T = Tc
                cnt["catacombs"] += st.catacomb
            elif x in inp.dung:
                st.T = inp.dung[x]["levels"]
            if not 1 <= st.T <= LEVELS_MAX:
                raise Fatal("x%d: %d main levels" % (st.id, st.T))
        # state, decay, lost storeys, digger (12.1, 12.2, 9.6)
        occs = [inp.occupant(y) for y in st.covered]
        o = any(q[0] not in (0, 3) for q in occs)
        if st.owner_type == 4:
            se = inp.sett[st.owner_id]
            ended, violent = se["ruined"] is not None, se["ending"] in (1, 2)
            age_from = se["ruined"] if se["ruined"] is not None else se["founded"]
        else:
            site = inp.sites[st.owner_id]
            se = inp.sett.get(site["settlement"])
            ended = site["ended"] is not None or (st.type == 9 and se is not None and se["ruined"] is not None)
            violent = (st.type == 9 and se is not None and se["ending"] in (1, 2)) or \
                bool((inp.t["fallen_site_endings"] >> site["ending"]) & 1)
            age_from = site["ended"] if site["ended"] is not None else \
                (se["ruined"] if se is not None and se["ruined"] is not None else site["origin_year"])
        if st.type in (10, 11, 12):
            st.state = 5 if o else (4 if not st.rows else 2)
        elif st.type == 7:
            st.state = 1 if o else 2
        elif st.type == 4:
            st.state = 1 if inp.occupant(st.owner_id)[0] == 4 else (5 if o else ((3 if violent else 2) if ended else 1))
        else:
            st.state = 5 if o else (1 if not ended else (3 if violent else 2))
        st.decay = 0 if st.state == 1 or st.type == 7 else decay_band(inp.decay_years, inp.E - age_from)
        st.digger_site = 0
        if kit["burrows"] == 1:
            for y in st.covered:
                if inp.is_digger(inp.occupant(y)):
                    st.digger_site = y
                    break
    # the candidates of the great dungeon (9.5), largest (T, prizes, -owner id) first, or with great_rank 1 largest
    # (prizes, T, -owner id) first (R3-2); R2-1 and R3-1 choose among them in derive
    cands = []
    if inp.t["floor_great"] == 1:
        for st in S:
            if st.owner_type == 9 and st.owner_id in inp.dung and st.type in (7, 8, 9, 3, 4, 11):
                pz = sum(len(inp.prizes.get(y, [])) for y in st.covered)
                key = (pz, st.T, -st.owner_id) if inp.t["great_rank"] == 1 else (st.T, pz, -st.owner_id)
                cands.append((key, st))
        cands = [st for _, st in sorted(cands, key=lambda c: c[0], reverse=True)]
    cnt["great"] = 0
    cnt["count"] = len(S)
    cnt["unplanned"] = sum(1 for x in cls if cls[x][0] == 5)
    return S, cls, cnt, holds, cands


def set_parent(inp, st):
    """A child mine hangs on its hold's room (10.6)."""
    if st.hold is not None:
        st.parent = st.hold.id
        plot = plot_of(inp, st.owner_id)
        pr = [r for r in st.hold.rooms if plot is not None and plot["below"] and r.part == plot["seq"]]
        st.parent_room = pr[0].seq if pr else 1


def great_trial(inp, st):
    """R2-1: the rooms that are not collapsed which `st` stores when it is built with great = 1 (T-32: every stored room
    counts, junctions too; T-33: built, given its items and worn, on a copy with counters of its own)."""
    n = St()
    n.__dict__.update(st.__dict__)
    n.levels, n.rooms, n.links, n.items, n.site_rooms = [], [], [], [], {}
    n.great = 1
    set_parent(inp, n)
    build_site(inp, n, {c: 0 for c in COUNTERS})
    lay_items(inp, n)
    wear(inp, n)
    return sum(1 for r in n.rooms if r.state != 2)


def worthy(inp, st):
    """R3-1: the owner's dungeon row has an inhabitant or a goal, or the structure is not in use (T-38: the owner's row
    only, not the rows of covered sites; T-39: the state of the pre-pass, which a trial does not change)."""
    d = inp.dung[st.owner_id]
    return d["itype"] != 0 or d["goal_type"] != 0 or st.state != 1


def choose_great(inp, cands):
    """R2-1, R3-1 and R4-2: (the great dungeons, the first one first, [(candidate, rooms tried)]).

    The first (R3-1): pass 1 over the worthy candidates only, pass 2 over all of them only when none is worthy (T-40: no
    unworthy candidate is tried when one is worthy). In a pass: the first fit candidate in its order; none fit: the one
    of most rooms, the earlier on a tie. Further ones (R4-2), until great_count in all: the remaining worthy candidates
    in their order, each that is fit; no fallback (T-45: the worthy candidates before the first one are unfit, so the
    remaining ones are those after it; T-46: a first one chosen by a fallback has no further ones). great_min 0 makes
    no trial and every candidate fit: the first great_count worthy candidates, or the first candidate when none is
    worthy. A trial is made on a copy with counters of its own (T-33), so no stored row depends on the trials."""
    if not cands:
        return [], []
    w = [st for st in cands if worthy(inp, st)]
    pool = w or cands
    need, most = inp.t["great_min"], inp.t["great_count"] if w else 1
    if need == 0:
        return pool[:most], []
    tried, chosen = [], []
    for st in pool:
        n = great_trial(inp, st)
        tried.append((st, n))
        if n >= need:
            chosen.append(st)
            if len(chosen) == most:
                break
    if not chosen:
        best = max(n for _, n in tried)
        chosen = [[st for st, n in tried if n == best][0]]
    return chosen, tried


# --- one site-owned structure ----------------------------------------------------------------------------------------------------
DESCENT_KIND = {1: 4, 2: 5, 3: 6}
MAIN_KIND_TYPE8 = (5, 6)


def main_level_kind(st, o, index):
    if st.type == 8:
        return 5 if o == 1 else 6
    if st.family == 3:
        return 4
    if st.k["shape"] == 5:
        return 10
    if st.family == 4:
        return 11
    if index == 0 and st.k["yard"] > 0:
        return 1
    return 3


def level_rough(family, shape):
    return family == 3 or (family in (2, 4, 5) and shape in (2, 4))


def set_frame(inp, st, cnt):
    """6: anchor, En, facing, road, entry; returns top t."""
    x = st.owner_id
    site = inp.sites[x]
    kit = st.k
    pl = st.pl
    plot, at_plan = None, False
    if pl is not None:
        if st.type == 9:
            at_plan = True
            for use in (11, 27, 30, 31, 10):
                c = [p for p in pl.parts if p["kind"] == 7 and p["use"] == use]
                if c:
                    plot = c[0]
                    break
        elif st.type == 11:
            plot = plot_of(inp, x, 16)
        elif site["kind"] in PLOT_USE:
            plot = plot_of(inp, x)
        if st.hold is not None:
            at_plan = True
    st.hidden = kit["hidden"]
    if plot is not None or at_plan:
        st.ax, st.ay, st.plan_id = pl.ax, pl.ay, pl.id
        st.part = plot["seq"] if plot else 0
        en = centroid(plot["pts"]) if plot else pl.C
        st.eu, st.ev = en
        if st.type == 8:
            v = (16 * site["x"] + 8 - (pl.O[0] + en[0]), 16 * site["y"] + 8 - (pl.O[1] + en[1]))
        else:
            v = (en[0] - pl.C[0], en[1] - pl.C[1])
        phi = card(v)
        st.facing = (phi + 2) % 4
        st.road = 0
        st.entry = 6 if st.hold is not None else (5 if plot and plot["below"] else 4)
        return -1
    st.ax, st.ay = site["x"], site["y"]
    en, d, road, entry = wild_entrance(inp, (16 * st.ax + 8, 16 * st.ay + 8), site["settlement"], kit, kit["top"], cnt)
    st.eu, st.ev = en
    st.facing, st.road, st.entry = d, road, entry
    return kit["top"]


def grounded(inp, st, rc):
    O = st.O()
    in_town = bool(inp.footprints_at(O[0], O[1]))
    pts = [(2 * rc[0], 2 * rc[1]), (2 * rc[2], 2 * rc[1]), (2 * rc[2], 2 * rc[3]), (2 * rc[0], 2 * rc[3]),
           (rc[0] + rc[2], rc[1] + rc[3])]
    for p in pts:
        X, Y = st.to_map(p)
        if not inp.in_map(X, Y) or inp.wet(X, Y):
            return False
        if in_town:
            if not (16 * st.ax <= X < 16 * st.ax + 16 and 16 * st.ay <= Y < 16 * st.ay + 16):
                return False
        elif inp.footprints_at(X, Y):
            return False
    return True


def footprint_of(inp, st, B, at_ground, cnt):
    k, t = st.k, inp.t
    if st.great:
        wf = wr = B.sc(k["span_max"] + t["great_add"])
        if k["yard"] > 0:
            wf = wr = min(wf, B.sc(k["yard"]))
    else:
        wf = B.sc(B.span("span_min", "span_max", B.S(1, 0)))
        wr = B.sc(B.span("span_min", "span_max", B.S(1, 1)))

    def rect(a, b):
        return (0, -(b // 2), a, -(b // 2) + b)
    if not at_ground:
        return rect(wf, wr)
    j = 0
    while True:
        a, b = max(2, wf - j), max(2, wr - j)
        if grounded(inp, st, rect(a, b)):
            return rect(a, b)
        if a == 2 and b == 2:
            cnt["ground_relaxed"] += 1
            return rect(2, 2)
        j += 1


def site_specials(inp, st, o):
    """9.1 to 9.3: the specials of main ordinal o for families 2 to 4, in order."""
    x, T = st.owner_id, st.T
    q = inp.occupant(x)
    rule = "end" if st.family == 2 else "deep"
    out = []
    if st.type == 11:
        for y in st.tombs:
            if st.tomb_ord[y] == o:
                sp = dict(role=9, size="main", rule="any", site=y, tomb=y)
                if vault_needed(inp, y):
                    sp["far"] = (8, "vault")
                    sp["lock"] = 1 if inp.occupant(y)[0] != 0 else 0
                out.append(sp)
        return out
    if st.type in (10, 12):
        if o == T:
            sp = dict(role=9, size="main", rule=rule, site=0, tomb=x)
            if vault_needed(inp, x):
                sp["far"] = (8, "vault")
                sp["lock"] = 1 if q[0] != 0 else 0    # T-13
            out.append(sp)
        return out
    if x not in inp.dung:
        return out
    I = st.I
    need = vault_needed(inp, x)
    if q[0] == 3:
        if o == T:
            out.append(dict(role=10, size="main", rule=rule, far=(7, "main"), lock=2, gate=x))
    elif q[0] != 0:
        if o == I:
            sp = dict(role=7, size="main", rule=rule, inh=x)
            if I == T and need:
                sp["far"] = (8, "vault")
                sp["lock"] = 1
            out.append(sp)
        if o == T and I < T and need:
            out.append(dict(role=8, size="vault", rule=rule, vault=x))
    elif need and o == T:
        out.append(dict(role=8, size="vault", rule=rule, vault=x))
    return out


def note_special(st, sp, g, f):
    """Records where a site's inhabitant, vault, gate and burial chamber are."""
    if "tomb" in sp:
        d = st.site_rooms.setdefault(sp["tomb"], {})
        d["burial"] = g
        d["inh"] = g
        if f is not None:
            d["vault"] = f
    elif "gate" in sp:
        d = st.site_rooms.setdefault(sp["gate"], {})
        d["gate"], d["inh"], d["horror"] = g, f, f
    elif "inh" in sp:
        d = st.site_rooms.setdefault(sp["inh"], {})
        d["inh"] = g
        if f is not None:
            d["vault"] = f
    elif "vault" in sp:
        st.site_rooms.setdefault(sp["vault"], {})["vault"] = g


def build_site(inp, st, cnt):
    t = inp.t
    x = st.owner_id
    k = st.k
    D = inp.D
    top = set_frame(inp, st, cnt)
    B = Builder(k, st.style, t, D, st.w, st.kap, cnt, st.great)
    st.B = B
    T = st.T
    has_row = x in inp.dung
    q = inp.occupant(x)
    st.I = T if (k["inhabitant_last"] == 1 or T <= 2 or q[0] == 3) else T - 1
    base = st.hold.rooms[st.parent_room - 1].level.index if st.hold is not None else 0
    rough = level_rough(st.family, k["shape"])
    # storeys (5, 12.2)
    n_up = 0
    if k["up_max"] > 0 and k["core"] > 0 and top == 0:
        n_up = min(STOREYS_MAX, max(1, k["up_min"] + pick(B.S(0, 0), k["up_max"] - k["up_min"] + 1) + st.style["storeys_add"]))
    n_lost = min(n_up, t["storeys_lost_%d" % st.decay]) if st.decay >= 2 and n_up > 0 else 0
    st.storeys_lost = n_lost
    mains = []
    for o in range(1, T + 1):
        idx = base + top - (o - 1)
        L = Level(idx, main_level_kind(st, o, idx), o)
        if st.type == 8 and o >= 2:
            ev = [e for e, dep in sorted(inp.deep.get(x, [])) if dep >= o - 1]
            L.event = ev[0] if ev else 0
        L.rough = rough
        L.entrance = o == 1
        mains.append(L)
    st.levels = list(mains)

    def ore_at(a, b):
        X, Y = st.to_map((a, b))
        return inp.ore(X, Y)

    at = None
    if st.family == 4 and k["sealed_door"] == 1 and not st.rows and not st.catacomb and (st.type != 11 or len(st.tombs) == 1):
        # 7.7 the plain form
        st.plain = True
        L = mains[0]
        L.fam = 4
        e = B.add_room(L, L.take(), entry_rect(B.size_main(L, 0), None), 9)
        L.entry = e
        e.site = x if st.type == 11 else 0
        st.site_rooms[x] = dict(burial=e, inh=e)
    elif st.family == 1:
        at_ground = mains[0].kind == 1
        fp = footprint_of(inp, st, B, at_ground, cnt)
        st.footprint = fp
        wf = fp[2] - fp[0]
        core = None
        if k["core"] == 1:
            core = fp
        elif k["core"] == 2:
            core = (wf - (wf + 1) // 2, fp[1], wf, fp[3])
        st.core = core
        need = has_row and vault_needed(inp, x)
        step = (0, 0)
        for o, L in enumerate(mains, 1):
            unit = has_row and o == T and ((q[0] == 3) or (q[0] != 0 and st.I == T and need))
            Dl = lay_floor(B, L, fp, step, unit)
            d = st.site_rooms.setdefault(x, {})
            if has_row:
                if q[0] == 3 and o == T:
                    Dl.role, Dl.parent.role = 7, 10
                    Dl.tlink.state = 2
                    d["gate"], d["inh"], d["horror"] = Dl.parent, Dl, Dl
                elif q[0] not in (0, 3) and o == st.I:
                    if st.I == T and need:
                        Dl.role, Dl.parent.role = 8, 7
                        Dl.tlink.state = 1
                        d["inh"], d["vault"] = Dl.parent, Dl
                    else:
                        Dl.role = 7
                        d["inh"] = Dl
                elif o == T and need and q[0] != 3:
                    Dl.role = 8
                    d["vault"] = Dl
            L.far = Dl
            if o < T:
                room = d.get("inh") if d.get("inh") is not None and d["inh"].level is L else Dl
                pt = room.middle()
                L.down_from = (room, pt)
                step = ("m", pt[0], pt[1])
        # 9.2: sanctuary, keep, altar
        if st.type == 2:
            if mains[0].far.role in (1, 2):
                mains[0].far.role = 11
                st.landmark = mains[0].far
        elif st.type in (3, 5) and core is not None:
            c = [r for r in mains[0].rooms if r.role in (1, 2) and in_core2(r, core)]
            if c:
                best = max(c, key=lambda r: (r.wf * r.wr, r.f1, -r.idx))
                best.role = 11 if st.type == 3 else 14
                st.landmark = best
        for L in mains:
            B.loops(L)
        # storeys and the cellar (7.5)
        if core is not None and top == 0:
            fs = core[0] + pick(B.S(0, 2), core[2] - core[0])
            rs = core[1] + pick(B.S(0, 3), core[3] - core[1])
            if (fs, rs) == (0, 0):
                fs = 1
            st.stair = (fs, rs)
            ups = []
            for kk in range(1, n_up - n_lost + 1):
                L = Level(kk, 2, 0)
                lay_floor(B, L, core, (fs, rs), False)
                ups.append(L)
            cellar = None
            if k["cellar"] == 1 and not has_row:
                cellar = Level(-1, 3, 0)
                lay_floor(B, cellar, core, (fs, rs), False)
            # the book room (9.2): the far leaf of the top stored storey
            if ups:
                st.top_far = far_leaf(ups[-1])
                if st.type == 1 and (inp.books.get(x) or inp.chron.get(x)):
                    st.top_far.role = 12
                    st.book_room = st.top_far
            for L in ups + ([cellar] if cellar else []):
                B.loops(L)
            st.levels += ups + ([cellar] if cellar else [])
            st.ups, st.cellar = ups, cellar
    else:
        for o, L in enumerate(mains, 1):
            sps = site_specials(inp, st, o)
            if st.family == 2:
                got = lay_mine(B, L, at, sps, ore_at)
            elif st.family == 3:
                got = grow_cavern(B, L, at, sps)
            else:
                add = 0
                if st.type == 11:
                    add = sum(1 for y in st.tombs if st.tomb_ord[y] == o) // t["necropolis_spine"] + \
                        (t["catacomb_galleries"] if st.catacomb else 0)
                got = lay_crypt(B, L, at, sps, add)
            for sp, (g, f) in zip(sps, got):
                note_special(st, sp, g, f)
            if o < T:
                inh = st.site_rooms.get(x, {}).get("inh") if st.type not in (10, 11, 12) else None
                if st.family == 2:
                    room = L.station
                    pt = room.middle()
                elif inh is not None and inh.level is L:
                    room, pt = inh, inh.middle()
                elif st.family == 3:
                    room = max([r for r in L.rooms if r.role != 8], key=lambda r: (r.f1, -r.idx))
                    pt = room.middle()
                else:
                    room = L.spine if L.spine is not None else L.entry   # T-9
                    pt = (2 * room.f1 - 1, room.r0 + room.r1)
                L.down_from = (room, pt)
                at = pt
    finish_site(inp, st)


def finish_site(inp, st):
    """12.5: seqs and the link list of a site-owned structure."""
    B = st.B
    k = st.k
    mains = [L for L in st.levels if L.ordinal > 0]
    width = 2 * B.sc(1)
    seq = 0
    for L in st.levels:
        for r in L.rooms:
            seq += 1
            r.seq = seq
            st.rooms.append(r)
    lv0 = mains[0].index
    if st.hold is not None:
        ent = Link(1, st.hold.rooms[st.parent_room - 1].level.index, lv0, None, mains[0].entry,
                   [(-inp.t["threshold_m"], 1), (0, 1)], 0, width)
    else:
        ent = Link(1, 0, lv0, None, mains[0].entry,   # L-2: from the entrance ground (b = 0) to main level 1 (b + t)
                   [(-inp.t["threshold_m"], 1), (0, 1)], 0, width)
    if st.state == 4 or (st.kit0["sealed_door"] == 1 and st.state == 5 and st.digger_site):
        ent.state = 2
    elif st.kit0["hidden"] == 1 and st.state == 1:
        ent.state = 4
    mains[0].entry.tlink = ent
    mains[0].entry.up = None
    links = [ent]
    dk = DESCENT_KIND[k["descent"]]
    for L in st.levels:
        for r in L.rooms:
            if r.tlink is not None and r.tlink.kind in (2, 3) and r.tlink.a is not None and r.tlink.a.level is L:
                links.append(r.tlink)
        links += L.loops
        if L.ordinal > 0 and L.ordinal < len(mains):
            nxt = mains[L.ordinal]
            room, pt = L.down_from
            ln = Link(dk if abs(nxt.index - L.index) == 1 else 5, L.index, nxt.index, room, nxt.entry, [pt], 0, width)
            nxt.entry.tlink = ln
            nxt.entry.up = room
            links.append(ln)
    if st.family == 1 and getattr(st, "stair", None) is not None:
        floors = ([st.cellar] if st.cellar else []) + [mains[0]] + st.ups
        fs, rs = st.stair

        def stair_room(L):
            return [r for r in L.rooms if r.f0 <= fs < r.f1 and r.r0 <= rs < r.r1][0]
        for lo, hi in zip(floors, floors[1:]):
            a, b = stair_room(hi), stair_room(lo)
            ln = Link(dk, hi.index, lo.index, a, b, [(2 * fs + 1, 2 * rs + 1)], 0, width)
            links.append(ln)
            if hi.index >= 1:      # T-6: a storey hangs on the floor below it
                a.tlink, a.up = ln, b
            else:                  # the cellar hangs on level 0
                b.tlink, b.up = ln, a
    for i, ln in enumerate(links):
        ln.seq = i + 1
    st.links = links


def tree_parent(r):
    """The room before r on its tree path (None at the entrance)."""
    if r.parent is not None:
        return r.parent
    return getattr(r, "up", None)


def tree_path(r):
    out = []
    while r is not None:
        out.append(r)
        r = tree_parent(r)
    return out


# --- 10: holds ----------------------------------------------------------------------------------------------------------------------
def bbox(pts):
    """The bounding box of a plan part's points (T-14: a side of no length is widened by 1 m so that u0 < u1)."""
    u0, v0 = min(p[0] for p in pts), min(p[1] for p in pts)
    u1, v1 = max(p[0] for p in pts), max(p[1] for p in pts)
    return (u0, v0, max(u1, u0 + 1), max(v1, v0 + 1))


def quarter_levels(t, pop, G):
    if G == 0:
        return 0
    return min(t["quarter_levels_max"], 1 + (1 if pop >= t["quarter_pop_2"] else 0) + (1 if pop >= t["quarter_pop_3"] else 0), G)


def gate_hall_half(hall_m, m2):
    return max(2, (min(hall_m, isqrt(m2) * 707 // 1000) // 2) * 2)


def build_hold(inp, st, cnt):
    t, pl, k = inp.t, st.pl, st.k
    s = st.owner_id
    C, O = pl.C, pl.O
    st.ax, st.ay, st.plan_id, st.part = pl.ax, pl.ay, pl.id, 0
    st.eu, st.ev = C
    st.facing = downhill(inp, (O[0] + C[0], O[1] + C[1]))
    st.road, st.entry, st.hidden = 0, 7, st.kit0["hidden"]
    B = Builder(k, st.style, t, inp.D, st.w, st.kap, cnt, 0)
    st.B = B
    width = 2 * B.sc(1)
    dk = DESCENT_KIND[k["descent"]]
    surf = [p for p in pl.parts if p["kind"] == 2]
    W = surf[0]["pts"] if surf else pl.foot
    m2 = min((p[0] - C[0]) ** 2 + (p[1] - C[1]) ** 2 for p in W)
    a = gate_hall_half(st.style["hall_m"], m2)
    L1 = Level(-1, 7, 0)
    L1.fam = 5
    levels = {-1: L1}
    below = [p for p in pl.parts if p["kind"] == 7 and p["below"]]
    r1 = Room(L1, 0, (0, 0, 0, 0), 1 if any(p["use"] == 10 for p in below) else 3)
    r1.plan_rc = (C[0] - a, C[1] - a, C[0] + a, C[1] + a)
    rooms = [r1]
    by_part = {}
    served = {p["ref"] for p in pl.parts if p["kind"] == 11 and p["use"] == 1}
    for p in below:
        if p["seq"] not in served:
            continue    # T-20: a below plot no hall tunnel serves gets no room (it could not be reached: ST7)
        r = Room(L1, len(rooms), (0, 0, 0, 0), 3 if p["use"] == 10 else (4 if p["use"] in (11, 27, 30, 31) else 5))
        r.plan_rc, r.part = bbox(p["pts"]), p["seq"]
        rooms.append(r)
        by_part[p["seq"]] = r
    ent = Link(1, 0, -1, None, r1, [C], 0, width, plan_pts=True)
    r1.tlink = ent
    links = [ent]
    for p in pl.parts:
        if p["kind"] == 11 and p["use"] in (1, 2):
            b = by_part.get(p["ref"])
            if b is None:
                continue    # L-3: a tunnel whose plot has no room gives no link
            ln = Link(7, -1, -1, b if p["use"] == 2 else r1, b, [], 0, p["width"], p["seq"])
            links.append(ln)
            if p["use"] == 1 and b is not r1 and b.tlink is None:
                b.tlink, b.up = ln, r1
    gal = [p for p in pl.parts if p["kind"] == 11 and p["use"] == 3]
    q = quarter_levels(t, inp.sett[s]["pop"], len(gal))
    st.q = q
    glinks = []
    for g, p in enumerate(gal):
        idx = -1 - (g % q)
        if idx not in levels:
            levels[idx] = Level(idx, 8, 0)
            levels[idx].fam = 5
        r = Room(levels[idx], len(rooms), (0, 0, 0, 0), 6)
        r.plan_rc, r.part = bbox(p["pts"]), p["seq"]
        r.lots = sum(x["use"] for x in pl.parts if x["kind"] == 12 and x["ref"] == p["seq"])
        rooms.append(r)
        if idx == -1:
            ln = Link(7, -1, -1, r1, r, [], 0, p["width"], p["seq"])
        else:
            ln = Link(dk if idx == -2 else 5, -1, idx, r1, r, [p["pts"][0]], 0, width, plan_pts=True)
        r.tlink, r.up = ln, r1
        glinks.append(ln)
    links += glinks
    for r in rooms:
        r.level.rooms.append(r)
    # 10.5 the deep warren
    depth = max([d for _, d in inp.warren.get(s, [])] + [0])
    sealed = bool(inp.wseal.get(s))
    rough = level_rough(5, k["shape"])

    def ore_at(a_, b_):
        X, Y = st.to_map((a_, b_))
        return inp.ore(X, Y)
    prev_room, at = r1, (0, 0)
    prev_idx = -1
    delv = []
    for kk in range(1, depth + 1):
        idx = -max(q, 1) - kk
        ev = [e for e, d in sorted(inp.warren.get(s, [])) if d >= kk]
        L = Level(idx, 9, 0, ev[0] if ev else 0)
        L.rough = rough
        sps = []
        if sealed and kk == depth:
            sps = [dict(role=10, size="main", rule="end", far=(7, "main"), lock=2, gate=0)]
        got = lay_mine(B, L, at, sps, ore_at)
        for sp, (g, f) in zip(sps, got):
            st.site_rooms[0] = dict(gate=g, horror=f, inh=f)
        if kk == 1:
            ln = Link(dk if idx == -2 else 5, -1, idx, r1, L.entry, [C], 0, width, plan_pts=True)
        else:
            ln = Link(dk if prev_idx - idx == 1 else 5, prev_idx, idx, prev_room, L.entry, [at], 0, width)
        L.entry.tlink, L.entry.up = ln, prev_room
        L.in_link = ln
        prev_room, at, prev_idx = L.station, L.station.middle(), idx
        delv.append(L)
        levels[idx] = L
    for L in delv:
        links.append(L.in_link)
        for r in L.rooms:
            rooms.append(r)
            if r.tlink is not None and r.tlink.kind in (2, 3) and r.tlink.a is not None and r.tlink.a.level is L:
                links.append(r.tlink)
        links += L.loops
    for i, r in enumerate(rooms):
        r.seq = i + 1
    for i, ln in enumerate(links):
        ln.seq = i + 1
    st.rooms, st.links = rooms, links
    st.levels = [levels[i] for i in sorted(levels, reverse=True)]
    st.delv = delv


# --- 11: items ----------------------------------------------------------------------------------------------------------------------
class Item:
    def __init__(self, room, kind, ref, site):
        self.room, self.kind, self.ref, self.site, self.seq = room, kind, ref, site, 0


def heart_of(st):
    """9.4."""
    x = st.owner_id
    d = st.site_rooms.get(x, {})
    if d.get("inh") is not None:
        return d["inh"]
    for y in st.covered:
        if st.site_rooms.get(y, {}).get("burial") is not None:
            return st.site_rooms[y]["burial"]
    if getattr(st, "ups", None):
        return st.top_far
    if st.landmark is not None:
        return st.landmark
    last = [L for L in st.levels if L.ordinal > 0][-1]
    return max(last.rooms, key=lambda r: (r.f1, -r.idx))


def lay_items(inp, st):
    items = []
    hold = st.type == 13
    if hold:
        great = [r for r in st.rooms if r.role == 3][0]
        seats = [r for r in st.rooms if r.role == 4]
        if inp.t.get("hold_rich", 0) == 1:     # P6-09d 6: the plot room of a seat use, whatever its role
            seats = [r for r in st.rooms if getattr(r, "seat", False)]
            if hasattr(st, "halls_r3"):       # P6-09d 8.2 (r4): "the first seat hall" is taken in the r3 order of the halls
                seats = [r for r in st.halls_r3 if getattr(r, "seat", False)]
        gu = st.site_rooms.get(0)
        if inp.wseal.get(st.owner_id):
            items.append(Item(gu["gate"] if gu else great, 6, max(inp.wseal[st.owner_id]), 0))   # T-17: first
        heart = great
    else:
        heart = heart_of(st)
    st.heart = heart
    for y in st.covered:
        sub = []
        qy = inp.occupant(y)
        d = st.site_rooms.get(y, {})
        dg = inp.dung.get(y)
        if hold:
            used = gu is not None and qy[0] in (2, 3)
            room_inh = gu["horror"] if used else great
            room_prize = gu["horror"] if used else (seats[0] if seats else great)
            if not used and getattr(st, "strongroom", None) is not None:     # 9.2 item 3 (r3)
                room_prize = st.strongroom
            room_seal = gu["gate"] if gu else great
            room_book = great
        else:
            room_inh = d.get("inh") or d.get("burial") or heart
            room_prize = d.get("vault") or d.get("horror") or heart
            room_seal = d.get("gate") or heart
            room_book = st.book_room or heart
        if 1 <= qy[0] <= 7:
            sub.append(Item(room_inh, 1, y, y))
        elif qy[0] == 8:
            sub.append(Item(room_inh, 2, qy[1], y))
        for p in inp.prizes.get(y, []):
            sub.append(Item(room_prize, 3, p["id"], y))
        for bid, place in inp.books.get(y, []):
            sub.append(Item((d.get("vault") or room_book) if place == 2 and not hold else room_book, 4, bid, y))
        for cid in inp.chron.get(y, []):
            sub.append(Item(room_book, 5, cid, y))
        if dg is not None and dg["goal_type"] == 4:
            sub.append(Item(room_seal, 6, dg["goal"], y))
        if y in inp.tomb_fig and inp.sites[y]["kind"] == 13:
            sub.append(Item(d.get("burial") or heart, 7, inp.tomb_fig[y][0], y))
        for f in inp.barrow_figs.get(y, []):
            sub.append(Item(d.get("burial") or heart, 7, f, y))
        for ln in st.links:      # T-18: a key belongs to the site whose unit its door locks
            if ln.state == 1 and ln.kind == 2 and (d.get("vault") is ln.b):
                sub.append(Item(ln.a, 8, ln.seq, y))
        items += sorted(sub, key=lambda it: (it.kind, it.ref))
    if hold and R3 and inp.t.get("hold_rich", 0) == 1 and inp.t.get("hold_items", 0) == 1:     # 9.2 items 1 and 2
        have = {(it.kind, it.ref) for it in items}
        for room, kind, ref in hold_item_rows(inp, st.owner_id, {r.part: r for r in st.rooms if r.part > 0},
                                              seats[0] if seats else great):
            if (kind, ref) not in have:
                have.add((kind, ref))
                items.append(Item(room, kind, ref, 0))
    for i, it in enumerate(items):
        it.seq = i + 1
    st.items = items


# --- 12.3: wear ---------------------------------------------------------------------------------------------------------------------
def wear(inp, st, cnt=None):
    d = st.decay
    if d < 2:
        return
    t, D, w, kap = inp.t, inp.D, st.w, st.kap
    rooms = st.rooms
    hold = st.type == 13

    def fixed(r):
        return hold and (r.part > 0 or r.seq == 1)
    hold_wear = t.get("hold_wear", 0) >= 1     # P6-09d 9 (H6): plan rooms and room 1 never collapse, but may be damaged
    wear2 = hold and R3 and t.get("hold_wear", 0) == 2 and t.get("hold_rich", 0) == 1     # 9.1 (H9)

    def undamaged(r):
        return fixed(r) and not hold_wear
    kept = {rooms[0]}
    for it in st.items:
        kept.update(tree_path(it.room))
    children = {r: [] for r in rooms}
    for r in rooms:
        p = tree_parent(r)
        if p is not None:
            children[p].append(r)
    collapsed = set()

    def may_collapse(r):      # step 1; 9.1 item 1: with hold_wear 2 also the plan rooms of roles 6 and 16
        if r in kept:
            return False
        if not fixed(r):
            return True
        return wear2 and r.part > 0 and r.role in (6, 16)
    for r in reversed(rooms):
        if not may_collapse(r):
            continue
        if all(c in collapsed for c in children[r]) and chance(D.W(w + 1, kap, r.seq, 1), t["collapse_%d" % d]):
            collapsed.add(r)

    def has_kept(r):
        return r in kept or any(has_kept(c) for c in children[r])

    def may_cave(ln):         # step 2; 9.1 item 2: with hold_wear 2 also the plan tunnel (kind 7) to a gallery room
        if ln.b is None or ln.b.tlink is not ln or ln.b in collapsed or has_kept(ln.b):
            return False
        if ln.kind == 3:
            return st.family in (2, 5)
        return wear2 and ln.kind == 7 and ln.b.part > 0 and ln.b.role == 16
    for ln in st.links:
        if may_cave(ln) and chance(D.W(w + 1, kap, ln.seq, 3), t["cavein_%d" % d]):
            ln.state = 3
    for ln in st.links:
        if ln.loop and chance(D.W(w + 1, kap, ln.seq, 0), t["collapse_%d" % d]):
            ln.state = 3
    for ln in st.links:
        if ln.a in collapsed or ln.b in collapsed:
            ln.state = 3
    opened = set()
    if st.storeys_lost > 0:
        if st.ups:
            opened = set(st.ups[-1].rooms)
        else:
            opened = {r for r in rooms if r.level.index == 0 and in_core2(r, st.core)}
    for r in rooms:
        if r in collapsed:
            r.state = 2
        elif r in opened:
            r.state = 3
        elif not undamaged(r) and chance(D.W(w + 1, kap, r.seq, 2), t["damage_%d" % d]):
            r.state = 1
    if wear2:                 # 9.1 item 3: the floor, after step 6, with no draw
        acted = False
        blocked = any(ln.state == 3 and ln.b is not None and ln.b.tlink is ln for ln in st.links)
        if not collapsed and not blocked:
            cands = [r for r in rooms if may_collapse(r) and not children[r]]
            if cands:
                r = cands[-1]
                collapsed.add(r)
                r.state = 2
                for ln in st.links:
                    if ln.a is r or ln.b is r:
                        ln.state = 3
                acted = True
            else:
                lks = [ln for ln in st.links if may_cave(ln)]
                if lks:
                    lks[-1].state = 3
                    acted = True
        if not any(r.state == 1 for r in rooms):
            [r for r in rooms if r.role == 3][0].state = 1
            acted = True
        st.wear_floor = acted
        if acted and cnt is not None:
            cnt["hold_wear_floor"] += 1


# --- 9.6: dug ways ------------------------------------------------------------------------------------------------------------------
def closed_to_burrows(st, r):
    """T-15: the far room of a sealed link other than the entrance."""
    if r.state == 2 or r.part > 0 or r.role == 8:
        return True
    return any(ln.state == 2 and ln.kind != 1 and ln.b is r for ln in st.links)


def between(prc, crc):
    """Two disjoint step rectangles: (sigma of c against p, gap, m) when some side gives a shared lateral interval of
    at least one step, else None."""
    for sigma in range(4):
        if sigma == 0:
            gap, lo, hi = crc[0] - prc[2], max(prc[1], crc[1]), min(prc[3], crc[3])
        elif sigma == 2:
            gap, lo, hi = prc[0] - crc[2], max(prc[1], crc[1]), min(prc[3], crc[3])
        elif sigma == 1:
            gap, lo, hi = crc[1] - prc[3], max(prc[0], crc[0]), min(prc[2], crc[2])
        else:
            gap, lo, hi = prc[1] - crc[3], max(prc[0], crc[0]), min(prc[2], crc[2])
        if gap >= 0 and hi - lo >= 1:
            return sigma, gap, (lo + hi - 1) // 2
    return None


def band_of(prc, sigma, gap, m):
    if gap == 0:
        return None
    return {0: (prc[2], m, prc[2] + gap, m + 1), 2: (prc[0] - gap, m, prc[0], m + 1), 1: (m, prc[3], m + 1, prc[3] + gap),
            3: (m, prc[1] - gap, m + 1, prc[1])}[sigma]


def lay_burrows(inp, st, cnt):
    """9.6 steps 1 to 3."""
    st.R0 = None
    if not st.digger_site:
        return
    t, D, w, kap = inp.t, inp.D, st.w, st.kap
    it = [i for i in st.items if i.kind in (1, 2) and i.site == st.digger_site]
    if not it:
        return
    R0 = it[0].room
    L0 = R0.level
    st.R0 = R0
    out = []
    if st.links[0].state == 2:
        O = st.O()
        own = inp.sites[st.owner_id]["settlement"]
        mouth = None
        for i, j in ring_scan(t["burrow_mouth_min"], t["burrow_mouth_max"]):
            P = (O[0] + st.eu + 2 * i, O[1] + st.ev + 2 * j)
            if inp.in_map(P[0], P[1]) and not inp.wet(P[0], P[1]) and all(s == own for s in inp.footprints_at(P[0], P[1])):
                mouth = (st.eu + 2 * i, st.ev + 2 * j)
                break
        if mouth is None:
            v = CARD[st.facing]
            mouth = (st.eu + t["threshold_m"] * v[0], st.ev + t["threshold_m"] * v[1])
            cnt["burrow_unplaced"] += 1
        ln = Link(8, st.links[0].level, L0.index, None, R0,   # L-8: "the level of the entrance" is the entrance link's `level` (L-2)
                  [mouth, st.to_plan(R0.middle())], 0, 1, plan_pts=True)
        ln.way_in = True
        out.append(ln)
    lock = [ln for ln in st.links if ln.state == 1 and ln.kind == 2 and ln.a is R0]
    if lock and chance(D.O(w + 2, kap, 0, 1), t["burrow_vault_permille"]):
        out.append(Link(8, L0.index, L0.index, R0, lock[0].b, list(lock[0].pts), 0, 1))
    linked = set()
    for ln in st.links + out:
        if ln.a is not None and ln.b is not None:
            linked.add((ln.a, ln.b))
            linked.add((ln.b, ln.a))
    rooms = [r for r in L0.rooms if not closed_to_burrows(st, r)]
    cands = []
    for i, p in enumerate(rooms):
        for c in rooms[i + 1:]:
            if (p, c) in linked:
                continue
            bt = between(p.rc, c.rc)
            if bt is None or bt[1] > t["burrow_reach"]:
                continue
            cands.append((bt[1], p.seq, c.seq, p, c, bt[0], bt[2]))
    cands.sort(key=lambda c: c[:3])
    bands, joins = [], 0
    for gap, _, _, p, c, sigma, m in cands:
        if joins >= t["burrow_joins"]:
            break
        band = band_of(p.rc, sigma, gap, m)
        if band is not None:
            if any(overlap(band, r.rc) for r in L0.rooms) or any(overlap(band, x) for x in L0.corr + bands):
                continue
            bands.append(band)
        n = len(out) + 1
        pts = [door_point(p.rc, sigma, m)]
        if gap > 0:
            pts += winding(p.rc, sigma, m, gap, lambda j: pick(D.O(w + 2, kap, 64 * n + j, 0), 3) - 1)
            pts.append(far_point(c.rc, sigma, m))
        out.append(Link(8, L0.index, L0.index, p, c, pts, 0, 1))
        joins += 1
    for ln in out:
        ln.seq = len(st.links) + 1
        st.links.append(ln)


def stored_rect(st, r):
    return r.plan_rc if r.plan_rc is not None else room_rect((st.eu, st.ev), st.facing, r.rc)


def cross_burrows(inp, S):
    """9.6 step 4."""
    t = inp.t
    if t["burrow_cross"] != 1:
        return
    for A in S:
        if A.owner_type != 9 or getattr(A, "R0", None) is None or A.plan_id == 0:
            continue
        L0 = A.R0.level
        fa = L0.index * A.style["storey_dm"]
        for Bs in S:
            if Bs is A or Bs.owner_type != 9 or Bs.plan_id != A.plan_id or Bs.kit0["burrows"] != 1:
                continue
            best = None
            for ra in L0.rooms:
                if closed_to_burrows(A, ra):
                    continue
                ua = stored_rect(A, ra)
                for LB in Bs.levels:
                    if LB.index * Bs.style["storey_dm"] != fa:
                        continue
                    for rb in LB.rooms:
                        if closed_to_burrows(Bs, rb):
                            continue
                        ub = stored_rect(Bs, rb)
                        for ax in (0, 1):
                            lo, hi = max(ua[ax], ub[ax]), min(ua[ax + 2], ub[ax + 2])
                            o = 1 - ax
                            if ua[o + 2] <= ub[o]:
                                w0, w1 = ua[o + 2], ub[o]
                            elif ub[o + 2] <= ua[o]:
                                w0, w1 = ub[o + 2], ua[o]
                            else:
                                continue
                            gap = w1 - w0
                            if hi - lo < 2 or not 2 <= gap <= 2 * t["burrow_reach"]:
                                continue
                            c0 = (lo + hi) // 2 - 1     # T-16: the 2 m band at the lower middle
                            band = (c0, w0, c0 + 2, w1) if ax == 0 else (w0, c0, w1, c0 + 2)
                            others = [stored_rect(A, r) for r in L0.rooms if r.part == 0] + \
                                     [stored_rect(Bs, r) for r in LB.rooms if r.part == 0]
                            if any(overlap(band, x) for x in others):
                                continue
                            wa = ua[o + 2] if ua[o + 2] <= ub[o] else ua[o]
                            wb = ub[o] if ua[o + 2] <= ub[o] else ub[o + 2]
                            pa = (c0 + 1, wa) if ax == 0 else (wa, c0 + 1)
                            pb = (c0 + 1, wb) if ax == 0 else (wb, c0 + 1)
                            key = (gap, ra.seq, rb.seq)
                            if best is None or key < best[0]:
                                best = (key, ra, rb, LB, pa, pb)
            if best is not None:
                _, ra, rb, LB, pa, pb = best
                ln = Link(8, L0.index, LB.index, ra, None, [pa, pb], 0, 1, plan_pts=True)
                ln.to_structure, ln.to_room = Bs.id, rb.seq
                ln.seq = len(A.links) + 1
                A.links.append(ln)
                break


# --- the stage ----------------------------------------------------------------------------------------------------------------------
def derive(inp):
    """The whole stage: dict of the nine tables' rows, the meta values and the structures."""
    for ty, k in inp.kits.items():
        if not kit_in_range(k) or kit_messages(TYPE_WORDS[ty], k):
            raise Fatal(kit_problem(TYPE_WORDS[ty], k) or "structure_kit %s: a field out of range" % TYPE_WORDS[ty])
    if structures_order(inp.t) or not tuning_in_range(inp.t):
        raise Fatal((structures_order(inp.t) or ["structures: a field out of range"])[0])
    S, cls, cnt, holds, cands = prepass(inp)
    inp.cls = cls
    rich = inp.t.get("hold_rich", 0) == 1
    fh = floor_hold(inp, holds) if rich and inp.t["hold_floor"] == 1 else None
    for st in S:           # the holds first (they have the lowest ids): a child mine's trial needs its hold
        if st.owner_type == 4:
            if rich and R3 and not OLD_RICH:
                build_hold_r3(inp, st, cnt, st is fh)
            elif rich:
                build_hold_rich(inp, st, cnt, st is fh)
            else:
                build_hold(inp, st, cnt)
            lay_items(inp, st)
            wear(inp, st, cnt)
    greats, tried = choose_great(inp, cands)
    for g in greats:       # R4-2: every chosen structure is built as a great dungeon; structures.great is the first
        g.great = 1
    if greats:
        cnt["great"] = greats[0].id
    for st in S:
        if st.owner_type == 9:
            set_parent(inp, st)
            build_site(inp, st, cnt)
            lay_items(inp, st)
            wear(inp, st)
            lay_burrows(inp, st, cnt)
    cross_burrows(inp, S)
    cnt["burrows"] = sum(1 for st in S for ln in st.links if ln.kind == 8)
    res = tables(inp, S, cls, cnt)
    res["great_tried"] = [(st.id, n) for st, n in tried]
    res["great_candidates"] = [st.id for st in cands]
    res["great_worthy"] = [st.id for st in cands if worthy(inp, st)]
    res["great_all"] = [st.id for st in greats]
    return res


def tables(inp, S, cls, cnt):
    res = {tn: [] for tn in NEW_TABLES}
    for ty in range(1, 14):
        res["structure_kit"].append((ty, TYPE_WORDS[ty]) + tuple(inp.kits[ty][n] for n in KIT_NAMES))
    keys = dict(inp.races)
    for race in sorted(inp.styles):
        res["structure_style"].append((race, keys.get(race, "")) + tuple(inp.styles[race][n] for n in STYLE_NAMES))
    res["structure_digger"] = sorted(inp.digger_rows)
    by_owner = {}
    for st in S:
        O = st.O()
        cell = ((O[0] + st.eu) // 16, (O[1] + st.ev) // 16)
        pk = inp.plan_kit.get(st.race, {})
        veil = inp.t["veil"] == 1 and st.state == 1 and st.type in (1, 2, 3, 5)
        st.veil = pk.get("veil_m", 0) if veil else 0
        st.veil_welcome = pk.get("veil_welcome_m", 0) if veil else 0
        if st.owner_type == 4:
            seed = as_i64(inp.D.S(st.w, st.kap, 0, 1))
        else:
            seed = inp.sites[st.owner_id]["layout_seed"]
        res["structure"].append((st.id, st.type, st.family, st.owner_type, st.owner_id, st.parent, st.parent_room,
                                 st.plan_id, st.part, st.race, st.ax, st.ay, 1000, st.eu, st.ev, st.facing, st.entry,
                                 st.hidden, st.road, st.state, st.decay, st.storeys_lost, st.k["shape"], st.k["descent"],
                                 st.style["storey_dm"], st.style["scale"], inp.stone(cell[0], cell[1]), st.veil,
                                 st.veil_welcome, st.great, st.catacomb, seed))
        for y in st.covered:
            by_owner[y] = st
        if st.owner_type == 9:
            by_owner[st.owner_id] = st
        for L in sorted(st.levels, key=lambda L: L.index):
            res["structure_level"].append((st.id, L.index, L.kind, L.ordinal, L.index * st.style["storey_dm"], L.event))
        for r in st.rooms:
            rc = stored_rect(st, r)
            if max(abs(v) for v in rc) > COORD_MAX:
                raise Fatal("x%d: a room outside +-4096 m" % st.id)
            ol = encode_points([st.to_plan(p) for p in r.outline]) if r.outline and r.part == 0 else b""
            res["structure_room"].append((st.id, r.seq, r.level.index, r.role, r.state) + rc + (r.site, r.part, r.lots, ol))
        for ln in st.links:
            pts = ln.pts if ln.plan_pts else [st.to_plan(p) for p in ln.pts]
            res["structure_link"].append((st.id, ln.seq, ln.kind, ln.state, ln.level, ln.to_level,
                                          ln.a.seq if ln.a is not None else 0, ln.b.seq if ln.b is not None else 0,
                                          ln.to_structure, ln.to_room, ln.width, ln.part, encode_points(pts)))
        for it in st.items:
            res["structure_item"].append((st.id, it.seq, it.room.seq, it.kind, it.ref))
    for x in sorted(cls):
        role = cls[x][0]
        st = by_owner.get(x)
        pl = inp.plan.get(inp.sites[x]["settlement"])
        if role == 1:
            res["structure_site"].append((x, st.id, 1, st.plan_id, st.part))
        elif role == 2:
            res["structure_site"].append((x, st.id, 2, 0, 0))
        elif role == 3:
            res["structure_site"].append((x, 0, 3, pl.id, plot_of(inp, x)["seq"]))
        elif role == 4:
            res["structure_site"].append((x, 0, 4, pl.id if pl is not None else 0, 0))
        else:
            res["structure_site"].append((x, 0, 5, 0, 0))
    meta = {"structures." + n: inp.t[n] for n in FIELD_NAMES}
    meta.update({"structures." + c: cnt[c] for c in COUNTERS})
    res["meta"] = dict(sorted(meta.items()))
    res["S"] = S
    res["cls"] = cls
    res["part_kind"] = {(st.id, p["seq"]): p["kind"] for st in S if st.owner_type == 4 for p in st.pl.parts}
    return res


# --- 21: the report block -----------------------------------------------------------------------------------------------------------
def lower_median(xs):
    xs = sorted(xs)
    return xs[(len(xs) - 1) // 2] if xs else 0


def room_count_rows(rooms):
    return sum(1 for r in rooms if r[3] != 15)


def structures_block(res, dungeon_sites):
    """[structures] of world report v18 from the stored rows; dungeon_sites: the sites with a dungeon row."""
    st, sites, lv, rm, lk, it = (res[n] for n in ("structure", "structure_site", "structure_level", "structure_room",
                                                  "structure_link", "structure_item"))
    meta = res["meta"]
    J = lambda xs: "/".join(str(x) for x in xs)  # noqa: E731
    fam = {r[0]: r[2] for r in st}
    rooms_of, links_of, levels_of = {}, {}, {}
    for r in rm:
        rooms_of.setdefault(r[0], []).append(r)
    for r in lk:
        links_of.setdefault(r[0], []).append(r)
    for r in lv:
        levels_of.setdefault(r[0], []).append(r)
    rc = {r[0]: room_count_rows(rooms_of.get(r[0], [])) for r in st}
    holds = [r for r in st if r[1] == 13]
    plen = lambda b: sum(abs(p[0] - q[0]) + abs(p[1] - q[1]) for p, q in zip(decode_points(b), decode_points(b)[1:]))  # noqa: E731
    room_role = {(r[0], r[1]): r[3] for r in rm}
    L = ["[structures]", "structures = %d" % len(st),
         "by_type = " + J(sum(1 for r in st if r[1] == ty) for ty in range(1, 14)),
         "by_family = " + J(sum(1 for r in st if r[2] == f) for f in range(1, 6)),
         "by_state = " + J(sum(1 for r in st if r[19] == s) for s in range(1, 6)),
         "sites = " + J(sum(1 for r in sites if r[2] == k) for k in range(1, 6)),
         "holds = " + J([len(holds), sum(1 for h in holds if rooms_of[h[0]][0][3] == 3),
                         sum(1 for h in holds if len({r[2] for r in rooms_of[h[0]] if r[3] == 6}) >= 2),
                         sum(1 for h in holds if any(x[2] == 9 for x in levels_of[h[0]]))]),
         "child_mines = %d" % sum(1 for r in st if r[5] > 0)] + hold_report_lines_all(res) + [
         "levels = " + J([len(lv), sum(1 for x in lv if x[3] > 0), max([len(v) for v in levels_of.values()] + [0])]),
         "rooms = " + J([len(rm), sum(1 for r in rm if r[10] > 0)]),
         "rooms_by_family = " + J(sum(1 for r in rm if fam[r[0]] == f) for f in range(1, 6)),
         "rooms_p50_by_family = " + J(lower_median([rc[r[0]] for r in st if r[2] == f]) for f in range(1, 6)),
         "rooms_p50 = %d" % lower_median([rc[r[0]] for r in st if r[3] == 9 and r[4] in dungeon_sites]),
         "rooms_max = %d" % max(list(rc.values()) + [0]),
         "built = " + J([sum(1 for x in lv if fam[x[0]] == 1), sum(1 for r in rm if fam[r[0]] == 1), sum(r[21] for r in st)]),
         "mines = " + J([sum(1 for r in rm if r[3] == 15), sum(1 for r in rm if r[3] == 13),
                         sum(1 for x in lk if x[2] == 3 and room_role.get((x[0], x[7])) == 13),
                         sum(plen(x[12]) for x in lk if x[2] == 3 and fam[x[0]] in (2, 5))]),
         "caverns = " + J([sum(1 for r in rm if len(r[12]) > 0), sum(1 for x in lk if x[2] == 3 and len(decode_points(x[12])) > 2)]),
         "crypts = " + J([sum(1 for r in rm if r[3] == 16), sum(1 for r in rm if r[3] == 9), sum(1 for r in rm if r[3] == 17),
                          sum(1 for s in res["S"] if s.plain) if "S" in res else 0]),
         "catacombs = " + J([meta["structures.catacombs"],
                             max([sum(1 for x in levels_of[r[0]] if x[3] > 0) for r in st if r[30] == 1] + [0])]),
         "room_states = " + J(sum(1 for r in rm if r[4] == s) for s in range(4)),
         "links = " + J(sum(1 for x in lk if x[2] == k) for k in range(1, 9)),
         "link_states = " + J(sum(1 for x in lk if x[3] == s) for s in range(5))]
    bur = [x for x in lk if x[2] == 8]
    vault = sum(1 for x in bur if x[7] and room_role.get((x[0], x[7])) == 8)
    L += ["burrows = " + J([sum(1 for x in bur if x[6] == 0), vault,
                            sum(1 for x in bur if x[6] != 0 and x[8] == 0) - vault, sum(1 for x in bur if x[8] != 0),
                            len({x[0] for x in bur})]),
          "items = " + J(sum(1 for x in it if x[3] == k) for k in range(1, 9)),
          "at_plots = %d" % sum(1 for r in st if r[8] > 0),
          "on_roads = %d" % sum(1 for r in st if r[18] > 0),
          # R4-2 (T-47): every great dungeon, the first one first, the further ones by ascending id; 0 with none
          "great = " + J([meta["structures.great"]] + sorted(r[0] for r in st if r[29] == 1 and r[0] != meta["structures.great"])),
          "rooms_dropped = %d" % meta["structures.rooms_dropped"],
          "frontier = %d" % meta["structures.frontier"],
          "ground = " + J(meta["structures." + c] for c in ("entry_unplaced", "threshold_wet", "ground_relaxed", "burrow_unplaced")),
          "unplanned = %d" % meta["structures.unplanned"],
          "point_bytes = " + J([sum(len(x[12]) for x in lk), sum(len(r[12]) for r in rm)])]
    return L


# --- data: shipped styles, diggers, fixtures ---------------------------------------------------------------------------------------
SHIPPED_DIGS = {1: ("troll", "ymrach", "ysgarth", "zhakul"), 2: ("giant_spider",), 3: ("deep_crawler", "ghoul")}   # 13.1
FIXTURES = ("structures-small", "structures-deep", "structures-dug", "structures-flat")


def fixture(name):
    """27.4: (tuning, kits, all_dig) of a fixture; the files under worldgen/tests/data/structures/<name>/ hold the same."""
    t, kits, all_dig, no_dig = shipped_tuning(), shipped_kits(), False, False
    if name == "structures-deep":
        for ty, k in kits.items():
            if k["family"] in (2, 3, 4):
                k["count_min"] = k["count_max"] = 6
                if k["extent"] > 0:
                    k["extent"] = 4
            elif k["family"] == 1:
                k["span_min"] = k["span_max"]
        t.update(split_permille=1000, quarter_pop_2=0, quarter_pop_3=0, catacomb_tombs=2, floor_great=0)
        for n in ("collapse", "damage", "cavein"):
            for d in (2, 3, 4):
                t["%s_%d" % (n, d)] = 1000
        for d in (2, 3, 4):
            t["storeys_lost_%d" % d] = 6
    elif name == "structures-dug":
        all_dig = True
        t.update(burrow_joins=4, burrow_vault_permille=1000)
    elif name == "structures-flat":
        no_dig = True
        t.update(quarter_levels_max=1, attempts=1, veil=0, burrow_cross=0, catacomb_tombs=64, catacomb_pop=1000000,
                 catacomb_years=12000)
    elif name == "holds-off":             # P6-09d invariant 8: the three switches written as 0; the rows of 0.59.0
        t.update(hold_rich=0, hold_floor=0, hold_wear=0)
    elif name == "holds-nowear":          # P6-09d: the shipped file with hold_wear 0 (H6 off alone)
        t.update(hold_wear=0)
    elif name == "holds-tight":           # P6-09d: one quarter level for every hold, no hub search, few attempts, many rooms
        t.update(quarter_levels_max=2, quarter_pop_2=0, quarter_pop_3=0, hold_hub_search=0, hold_hub_permille=1000,
                 attempts=2, hold_rooms_min=12, hold_rooms_max=16, hold_room_people=500, hold_floor=0)
    elif name == "holds-r2":              # P6-09d r3 19.1: the shipped tuning of r2 (a 50-line file, hold_wear 1)
        pass
    elif name == "holds-r3" and R4:       # P6-09d r4 19.2: the shipped tuning of r3 (a 63-line file, hold_row_deep_max 6)
        t.update(ABSENT_R4)
        t["hold_row_deep_max"] = ABSENT_R3["hold_row_deep_max"]
    elif name not in (None, "shipped", "structures-small"):
        raise Fatal("no fixture %s" % name)
    if V060 and name in ("structures-deep", "structures-dug", "structures-flat"):
        t.update(ABSENT_060)              # 19: their tuning files keep 42 lines, so the eight fields take the absent values
    if R3 and name in ("structures-deep", "structures-dug", "structures-flat") + HOLDS_FIXTURES and name != "holds-r3":
        t.update(ABSENT_R3)
        if R4:
            t.update(ABSENT_R4)           # 19.2: files without the two r4 lines               # 19.1: 42-line and 50-line files: the thirteen r3 fields take the absent values
        if name in ("holds-tight", "holds-r2"):
            t["hold_wear"] = 1            # their files say hold_wear = 1 (r2's shipped value)
    return t, kits, all_dig, no_dig


def fixture_files(name):
    """The fixture's files as {relative path: text} (derive/structures.toml, structure_kits/<word>.toml, digs.txt)."""
    t, kits, all_dig, no_dig = fixture(name)
    names = FIELD_NAMES[:FIELDS_059] if name in ("structures-deep", "structures-dug", "structures-flat") else FIELD_NAMES
    if R3 and name in HOLDS_FIXTURES:
        names = FIELD_NAMES[:FIELDS_R3N] if name == "holds-r3" else FIELD_NAMES[:FIELDS_R2]
    out = {"derive/structures.toml": "".join("%s = %d\n" % (n, t[n]) for n in names)}
    for ty in range(1, 14):
        out["structure_kits/%s.toml" % TYPE_WORDS[ty]] = "".join("%s = %d\n" % (n, kits[ty][n]) for n in KIT_NAMES)
    out["digs.txt"] = "all\n" if all_dig else ("none\n" if no_dig else "shipped\n")
    return out


# --- hand grids (27.4) ----------------------------------------------------------------------------------------------------------------
GRID_RACES = ((1, "elf", 1000, 0, 0, 0), (2, "goblin", 500, 2, 0, 0), (3, "dwarf", 0, 3, 0, 0), (4, "faerie", 1000, 0, 60, 120),
              (5, "human", 1000, 0, 0, 0), (6, "orc", 1000, 0, 0, 0))


def _off(r, k):
    import p6_08_plans_reference as pr
    return pr.off(r, k)


def _ring(c, r):
    return [(c[0] + _off(r, k)[0], c[1] + _off(r, k)[1]) for k in range(16)]


def _sq(cx, cy, h):
    return [(cx - h, cy - h), (cx + h, cy - h), (cx + h, cy + h), (cx - h, cy + h)]


def _part(plan, seq, kind, use, width, ref, below, pts):
    return "part %d %d %d %d %d %d %d %s" % (plan, seq, kind, use, width, ref, below, " ".join("%d %d" % p for p in pts))


def _town(sid, race, founded, ruined, ending, pop, parts, c=(0, 0), E=6000):
    """A settlement at cell (12, 12) with plan `sid`; parts: (kind, use, width, ref, below, pts) after the footprint."""
    L = ["settlement %d 12 12 %d %s %d %d %d" % (sid, founded, "-" if ruined is None else ruined, ending, pop,
                                               E if ruined is None else ruined - 1),
         "plan %d %d %d %d %d" % (sid, sid, race, c[0], c[1]), _part(sid, 1, 1, 0, 0, 0, 0, _ring(c, 60))]
    for i, p in enumerate(parts):
        L.append(_part(sid, i + 2, *p))
    return L


def grid_defs():
    """name -> the lines of the grid between `grid <name>` and `end`."""
    def base(seed=7, extra=()):
        L = ["seed %d" % seed, "end_year 6000", "map 24", "decay_years 300 1000 2500"]
        L += ["race %d %s %d %d %d %d" % r for r in GRID_RACES]
        L += ["civ %d %d" % (i, i) for i in range(1, 7)]
        return L + list(extra)
    G = {}
    G["tower_slope"] = base(extra=["slope 100 2 0", "site 1 4 10 10 0 5 5000 - 0 111", "book 1 1 1", "chronicle 1 1"])
    G["tower_ruined"] = base(extra=["slope 100 0 1", "site 1 4 10 10 0 1 2000 3000 4 112", "book 1 1 1", "book 2 1 1"])
    G["tower_wet"] = base(extra=["water 9 9 11 11", "road 1 1 1 4000 13 5 13 6 13 7 13 8 13 9 13 10 13 11 13 12",
                                 "site 1 4 10 10 0 5 5000 - 0 113"])
    G["reserved_cell"] = base(extra=_town(1, 5, 4000, None, 0, 800, []) + ["site 1 2 13 12 1 0 5500 - 0 114"])
    G["seat_keep"] = base(extra=["road 1 1 1 4500 8 6 8 7 8 8 8 9", "site 1 9 8 8 0 3 5000 - 0 115"])
    G["mine_plot_ore_left"] = base(extra=_town(1, 5, 4000, None, 0, 1500, [(7, 28, 0, 1, 0, _sq(20, 10, 6))]) + [
        "ore 12 0 23 11 500", "site 1 3 16 12 1 5 5200 - 0 116", "dungeon 1 0 0 0 0 2", "deepened 900 1 1"])
    G["child_mine_seal"] = base(extra=_town(1, 3, 3000, None, 0, 2500, [
        (2, 0, 0, 0, 0, _ring((0, 0), 20)), (7, 10, 0, 0, 1, _sq(30, 0, 8)), (7, 28, 0, 1, 1, _sq(-30, 10, 6)),
        (11, 1, 3, 3, 0, [(0, 0), (30, 0)]), (11, 1, 3, 4, 0, [(0, 0), (-30, 10)])]) + [
        "site 1 3 9 13 1 3 4000 - 0 117", "dungeon 1 3 5 4 950 4", "deepened 901 1 1", "deepened 902 1 2",
        "deepened 903 1 3"])
    G["mountain_hold"] = base(extra=_town(1, 3, 2000, None, 0, 9000, [
        (7, 10, 0, 0, 1, _sq(28, 0, 9)), (7, 11, 0, 0, 1, _sq(0, 30, 7)), (7, 20, 0, 0, 1, _sq(-28, 0, 5)),
        (11, 1, 3, 2, 0, [(0, 0), (28, 0)]), (11, 1, 3, 3, 0, [(0, 0), (0, 30)]), (11, 1, 3, 4, 0, [(0, 0), (-28, 0)]),
        (11, 2, 3, 3, 0, [(28, 0), (0, 30)]), (11, 3, 3, 0, 0, [(10, -10), (40, -40)]), (11, 3, 3, 0, 0, [(-10, -10), (-40, -40)]),
        (11, 3, 3, 0, 0, [(0, -12), (0, -50)]), (11, 3, 3, 0, 0, [(-12, 14), (-44, 40)]),
        (12, 4, 0, 9, 0, _sq(26, -30, 3)), (12, 3, 0, 9, 0, _sq(34, -26, 3)), (12, 5, 0, 11, 0, _sq(4, -30, 3))]))
    G["hill_hold"] = base(extra=_town(1, 3, 2500, None, 0, 2000, [
        (2, 0, 0, 0, 0, _ring((0, 0), 24)), (7, 20, 0, 0, 1, _sq(34, 4, 5)), (7, 11, 0, 0, 0, _sq(0, -10, 6)),
        (11, 1, 3, 3, 0, [(0, 0), (34, 4)]), (11, 3, 3, 0, 0, [(-8, 8), (-36, 30)]), (12, 6, 0, 6, 0, _sq(-24, 24, 3))]) + [
        "site 1 1 12 12 1 0 5600 - 0 119", "dungeon 1 1 7 2 61 1", "prize 61 1 2 7"])
    G["goblin_warren_sealed"] = base(extra=_town(1, 2, 3500, None, 0, 4000, [
        (7, 11, 0, 0, 1, _sq(20, 16, 6)), (11, 1, 2, 2, 0, [(0, 0), (20, 16)]), (11, 3, 2, 0, 0, [(-6, 0), (-40, 0)]),
        (11, 3, 2, 0, 0, [(0, -6), (0, -40)]), (12, 7, 0, 4, 0, _sq(-20, 4, 3))]) + [
        "delved 800 1 1", "delved 820 1 2", "warren_sealed 830 1", "site 1 15 12 12 1 2 5000 - 0 120",
        "dungeon 1 3 9 4 830 1", "prize 62 1 3 0"])
    tombs = lambda n: ["site %d 13 14 14 1 5 %d - 0 %d" % (i, 4000 + 50 * i, 200 + i) for i in range(1, n + 1)] + \
        ["tomb %d %d 1" % (i, 10 + i) for i in range(1, n + 1)]  # noqa: E731
    burial = [(7, 16, 0, 1, 0, _sq(24, 24, 5))]
    G["necropolis_5"] = base(extra=_town(1, 5, 5500, None, 0, 2000, burial) + tombs(5) + [
        "dungeon 2 5 12 1 70 2", "prize 70 2 1 300", "dungeon 4 0 0 3 9 1", "book 9 4 2"])
    G["catacomb_12"] = base(extra=_town(1, 5, 3000, None, 0, 2000, burial) + tombs(12) + [
        "dungeon 7 5 17 0 0 1"])
    G["goblin_tomb"] = base(extra=["site 1 13 10 10 0 2 4500 - 0 121", "tomb 1 31 1", "dungeon 1 5 31 0 0 1"])
    G["barrow_plain"] = base(extra=["site 1 12 8 14 0 0 5000 - 0 122", "rest 21 1", "rest 22 1", "rest 23 1"])
    G["barrow_ghouls"] = base(extra=["site 1 12 8 14 0 0 5000 - 0 122", "rest 21 1", "rest 22 1", "rest 23 1",
                                     "occupant 1 8 40", "digs 8 40"])
    G["lair_horror_awake"] = base(extra=["slope 100 1 1", "site 1 1 6 6 0 0 5500 - 0 123", "dungeon 1 2 3 2 60 4",
                                         "prize 60 1 2 3"])
    G["fallen_temple_relic"] = base(extra=_town(1, 5, 3000, 5200, 1, 1200, [(7, 12, 0, 1, 0, _sq(-20, -16, 7))]) + [
        "site 1 6 11 11 1 5 3500 5200 5 124", "dungeon 1 4 2 1 80 2", "prize 80 1 1 12"])
    G["undercroft_no_plot"] = base(extra=_town(1, 5, 2500, 4000, 2, 900, [(7, 13, 0, 0, 0, _sq(10, 10, 5))]) + [
        "site 1 15 12 12 1 5 4000 - 0 125", "dungeon 1 6 4 6 90 2", "prize 90 1 4 0"])
    G["undercroft_dug_necropolis"] = base(extra=_town(1, 5, 2500, 4000, 2, 900, [
        (7, 11, 0, 0, 0, _sq(0, 8, 6)), (7, 16, 0, 2, 0, _sq(0, -12, 5))]) + [
        "site 1 15 12 12 1 5 4000 - 0 126", "dungeon 1 0 0 6 91 1", "prize 91 1 4 0", "occupant 1 8 41", "digs 8 41",
        "site 2 13 12 11 1 5 3000 - 0 127", "site 3 13 12 11 1 5 3100 - 0 128", "tomb 2 51 1", "tomb 3 52 1",
        "tuning burrow_reach 16"])
    # round 2 (rulings R2-1 to R2-3)
    two = _town(1, 5, 3000, 5200, 1, 1200, []) + [
        "slope 100 1 1", "site 1 6 13 12 1 5 3500 5200 5 131", "dungeon 1 4 2 1 81 3", "prize 81 1 1 12",
        "site 2 1 5 5 0 0 5500 - 0 132", "dungeon 2 1 3 0 0 3"]
    G["great_second_fit"] = base(extra=two)
    G["great_none_fit"] = base(extra=two + ["tuning great_min 64"])
    G["catacomb_plain_two_levels"] = base(extra=_town(1, 5, 3000, None, 0, 2000, burial) + tombs(12))
    G["gallery_long_rough"] = base(extra=["site 1 13 10 10 0 2 4500 - 0 133", "tomb 1 32 1", "dungeon 1 5 32 0 0 1",
                                          "kit necropolis span_min 60", "kit necropolis span_max 60"])
    # round 3 (rulings R3-1 and R3-2). A working mine with an empty dungeon row is the unworthy candidate; a mine's
    # room count follows its levels alone here (four levels 77 or 79 rooms, two 38, one 19)
    mine = ["slope 100 1 1", "site 1 3 6 6 0 3 5200 - 0 141", "dungeon 1 0 0 0 0 4"]
    G["great_worthy_beats_large"] = base(extra=mine + ["site 2 1 16 16 0 0 5500 - 0 142", "dungeon 2 1 3 0 0 2"])
    G["great_none_worthy"] = base(extra=mine + ["site 2 3 16 16 0 3 5300 - 0 143", "dungeon 2 0 0 0 0 2"])
    G["great_none_worthy_none_fit"] = base(extra=[
        "slope 100 1 1", "site 1 3 6 6 0 3 5200 - 0 141", "dungeon 1 0 0 0 0 2", "site 2 3 16 16 0 3 5300 - 0 143",
        "dungeon 2 0 0 0 0 1", "tuning great_min 40"])
    G["great_worthy_none_fit"] = base(extra=_town(1, 5, 3000, 5200, 1, 1200, []) + [
        "slope 100 1 1", "site 1 6 13 12 1 5 3500 5200 5 131", "dungeon 1 4 2 1 81 3", "prize 81 1 1 12",
        "site 2 1 5 5 0 0 5500 - 0 142", "dungeon 2 1 3 0 0 2", "site 3 3 19 19 0 3 5200 - 0 141",
        "dungeon 3 0 0 0 0 4", "tuning great_min 30"])
    rank = ["slope 100 1 1", "site 1 1 6 6 0 0 5500 - 0 146", "dungeon 1 1 3 0 0 3", "site 2 1 16 16 0 0 5500 - 0 147",
            "dungeon 2 1 4 2 61 2", "prize 61 2 2 7"]
    # (round 4: great_rank ships as 1, so the value 0 is now the one set; great_count 1 keeps the pair a test of the order)
    G["great_rank_0"] = base(extra=rank + ["tuning great_rank 0", "tuning great_count 1"])
    G["great_rank_1"] = base(extra=rank + ["tuning great_rank 1", "tuning great_count 1"])
    disused = mine + ["site 2 3 16 16 0 3 4000 5000 7 148", "dungeon 2 0 0 0 0 2"]
    G["great_worthy_disused"] = base(extra=disused)
    G["great_worthy_min_0"] = base(extra=disused + ["tuning great_min 0"])
    # round 4 (rulings R4-2 and R4-3). Four lairs with a monster (worthy, fit); by the shipped great_rank 1 their order
    # is that of their prizes (3, 2, 1, 0: sites 3, 1, 4, 2), not of their ids or levels
    def lair(i, x, y, levels, prizes):
        L = ["site %d 1 %d %d 0 0 5500 - 0 %d" % (i, x, y, 150 + i),
             "dungeon %d 1 %d %d %d %d" % (i, 10 + i, 2 if prizes else 0, 70 + 10 * i if prizes else 0, levels)]
        return L + ["prize %d %d 2 %d" % (70 + 10 * i + k, i, k + 1) for k in range(prizes)]
    four = ["slope 100 1 1"] + lair(1, 5, 5, 2, 2) + lair(2, 18, 5, 4, 0) + lair(3, 5, 18, 3, 3) + lair(4, 18, 18, 2, 1)
    G["great_three_fit"] = base(extra=four[:1] + lair(1, 5, 5, 2, 2) + lair(2, 18, 5, 4, 0) + lair(3, 5, 18, 3, 3))
    G["great_four_cap"] = base(extra=four)                               # the fourth in the order (site 2) is not chosen
    G["great_count_1"] = base(extra=four + ["tuning great_count 1"])     # round 3: the first alone
    G["great_count_8"] = base(extra=four + ["tuning great_count 8"])     # all four, and no more than there are
    G["great_count_min_0"] = base(extra=four + ["tuning great_min 0"])   # no trial: the first three worthy candidates
    # the second worthy candidate (the fallen temple of great_second_fit, 4 rooms) is unfit and skipped; the third is chosen
    G["great_second_unfit"] = base(extra=_town(1, 5, 3000, 5200, 1, 1200, []) + [
        "slope 100 1 1", "site 1 6 13 12 1 5 3500 5200 5 131", "dungeon 1 4 2 1 81 3", "prize 81 1 1 12"] +
        lair(2, 4, 4, 3, 2) + lair(3, 20, 20, 2, 0))
    # an unworthy candidate (the working mine with an empty row, second in the order and fit) is never a further one
    G["great_unworthy_never"] = base(extra=["slope 100 1 1"] + lair(1, 5, 5, 2, 1) + [
        "site 2 3 18 6 0 3 5200 - 0 141", "dungeon 2 0 0 0 0 4"] + lair(3, 6, 18, 2, 0))
    # no worthy candidate: three working mines, each fit; one great dungeon by R2-1 over all and no further one
    G["great_none_worthy_three"] = base(extra=["slope 100 1 1"] + [
        ln for i, (x, y, lv) in enumerate(((5, 5, 4), (18, 5, 3), (5, 18, 2)), 1)
        for ln in ("site %d 3 %d %d 0 3 5200 - 0 %d" % (i, x, y, 160 + i), "dungeon %d 0 0 0 0 %d" % (i, lv))])
    # R4-3: the mountain hold with populations just below and at quarter_pop_2 1000 and quarter_pop_3 3000
    for pop in (999, 1000, 2999, 3000):
        G["hold_pop_%d" % pop] = base(extra=_town(1, 3, 2000, None, 0, pop, [
            (7, 10, 0, 0, 1, _sq(28, 0, 9)), (7, 11, 0, 0, 1, _sq(0, 30, 7)), (7, 20, 0, 0, 1, _sq(-28, 0, 5)),
            (11, 1, 3, 2, 0, [(0, 0), (28, 0)]), (11, 1, 3, 3, 0, [(0, 0), (0, 30)]), (11, 1, 3, 4, 0, [(0, 0), (-28, 0)]),
            (11, 2, 3, 3, 0, [(28, 0), (0, 30)]), (11, 3, 3, 0, 0, [(10, -10), (40, -40)]), (11, 3, 3, 0, 0, [(-10, -10), (-40, -40)]),
            (11, 3, 3, 0, 0, [(0, -12), (0, -50)]), (11, 3, 3, 0, 0, [(-12, 14), (-44, 40)]),
            (12, 4, 0, 9, 0, _sq(26, -30, 3)), (12, 3, 0, 9, 0, _sq(34, -26, 3)), (12, 5, 0, 11, 0, _sq(4, -30, 3))]))
    if V060:    # P6-09d, P6-09d reading T-1: the P6-09 hold grids stay tests of P6-09 10.1 to 10.5, so they set the switch off
        for name in OLD_HOLD_GRIDS:
            G[name] = G[name] + ["tuning hold_rich 0", "tuning hold_wear 0"]
    return G


OLD_HOLD_GRIDS = ("child_mine_seal", "mountain_hold", "hill_hold", "goblin_warren_sealed", "hold_pop_999", "hold_pop_1000",
                  "hold_pop_2999", "hold_pop_3000")


def grids_text():
    L = ["# P6-09 hand grids (docs/specs/p6-09-site-plans.md 27.4), written by",
         "# worldgen/tests/reference/p6_09_structures_reference.py grids. One block per grid, `grid <name>` to `end`.",
         "# Lines (integers unless said): seed; end_year E; map n (n x n cells: elevation 100 stored units, water 0, ore 0,",
         "# stone 0 unless set); slope base dx dy (elevation = base + dx x + dy y); water x0 y0 x1 y1 (cells of open",
         "# water, code 2, elevation -10); ore x0 y0 x1 y1 v; stone x0 y0 x1 y1 v (rock type); decay_years y1 y2 y3;",
         "# race id key above tunnel veil_m veil_welcome_m; civ id race;",
         "# settlement id x y founded ruined|- ending population plan_year;",
         "# plan id settlement kit cx cy (anchor: the settlement's cell); part plan seq kind use width ref below u v ...;",
         "# road id kind trace built_year x y ...; site id kind x y settlement founder_civ origin_year ended|- ending",
         "# layout_seed; dungeon site inhabitant_type inhabitant goal_type goal levels; prize id site kind ref;",
         "# occupant site type id (else the dungeon's inhabitant); digs type id (that occupant digs); tomb site figure",
         "# ruler; rest figure barrow; book id site place; chronicle id site; deepened event mine depth; delved event",
         "# settlement depth; warren_sealed event settlement; kit <type word> field value; tuning field value.",
         "# Kits, styles (by race key) and tuning are the shipped ones unless a line changes them."]
    for name, lines in grid_defs().items():
        L += ["grid " + name] + lines + ["end"]
    return "\n".join(L) + "\n"


class GridGround:
    """The ground of a hand grid through P6-08's Ground (no river cells)."""

    def __init__(self, n, elev, water):
        import numpy as np
        import p6_08_plans_reference as pr
        self.np = np
        z = [0] * (n * n)
        self.g = pr.Ground(n, elev, water, z, z, {"river_hw_%d" % i: 0 for i in range(1, 12)})

    def in_map(self, X, Y):
        return 0 <= X <= self.g.M and 0 <= Y <= self.g.M

    def wet(self, X, Y):
        return bool(self.g.wet(self.np.array([X]), self.np.array([Y]))[0])

    def h(self, X, Y):
        return self.g.h1(X, Y)


def parse_grids(text):
    """grids.txt -> {name: Inp}."""
    out = {}
    cur = None
    for ln in text.splitlines():
        if not ln or ln.startswith("#"):
            continue
        w = ln.split()
        if w[0] == "grid":
            cur = dict(name=w[1], lines=[])
        elif w[0] == "end":
            out[cur["name"]] = grid_inp(cur["lines"])
            cur = None
        else:
            cur["lines"].append(w)
    return out


def grid_inp(lines):
    inp = Inp()
    inp.t, inp.kits = shipped_tuning(), shipped_kits()
    inp.styles = {0: style_dict(STYLE_RACE0)}
    I = lambda s: None if s == "-" else int(s)  # noqa: E731
    n = 0
    elev = water = ore = stone = None
    plans = {}
    for w in lines:
        c, a = w[0], w[1:]
        if c == "seed":
            inp.seed = int(a[0])
        elif c == "end_year":
            inp.E = int(a[0])
        elif c == "map":
            n = int(a[0])
            elev, water, ore, stone = [100] * (n * n), [0] * (n * n), [0] * (n * n), [0] * (n * n)
        elif c == "slope":
            b, dx, dy = map(int, a)
            elev = [b + dx * (i % n) + dy * (i // n) for i in range(n * n)]
        elif c in ("water", "ore", "stone"):
            x0, y0, x1, y1 = map(int, a[:4])
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    if c == "water":
                        water[y * n + x], elev[y * n + x] = 2, -10
                    elif c == "ore":
                        ore[y * n + x] = int(a[4])
                    else:
                        stone[y * n + x] = int(a[4])
        elif c == "decay_years":
            inp.decay_years = tuple(map(int, a))
        elif c == "race":
            rid = int(a[0])
            inp.races.append((rid, a[1]))
            inp.styles[rid] = style_dict(SHIPPED_STYLES[a[1]])
            inp.plan_kit[rid] = dict(above=int(a[2]), tunnel=int(a[3]), veil_m=int(a[4]), veil_welcome_m=int(a[5]))
        elif c == "civ":
            inp.civ_race[int(a[0])] = int(a[1])
        elif c == "settlement":
            inp.sett[int(a[0])] = dict(x=int(a[1]), y=int(a[2]), founded=int(a[3]), ruined=I(a[4]), ending=int(a[5]),
                                       pop=int(a[6]), year=int(a[7]))
        elif c == "plan":
            plans[int(a[0])] = dict(sett=int(a[1]), kit=int(a[2]), c=(int(a[3]), int(a[4])), parts=[])
        elif c == "part":
            v = list(map(int, a))
            plans[v[0]]["parts"].append(dict(seq=v[1], kind=v[2], use=v[3], width=v[4], ref=v[5], below=bool(v[6]),
                                             pts=list(zip(v[7::2], v[8::2]))))
        elif c == "road":
            v = list(map(int, a))
            inp.roads.append(dict(id=v[0], kind=v[1], trace=v[2], built=v[3], cells=list(zip(v[4::2], v[5::2]))))
        elif c == "site":
            inp.sites[int(a[0])] = dict(kind=int(a[1]), x=int(a[2]), y=int(a[3]), settlement=int(a[4]), founder_civ=int(a[5]),
                                        origin_year=int(a[6]), ended=I(a[7]), ending=int(a[8]), layout_seed=int(a[9]))
        elif c == "dungeon":
            v = list(map(int, a))
            inp.dung[v[0]] = dict(itype=v[1], inh=v[2], goal_type=v[3], goal=v[4], levels=v[5])
            if v[1] != 0:
                inp.occ.setdefault(v[0], (v[1], v[2]))
        elif c == "prize":
            v = list(map(int, a))
            inp.prizes.setdefault(v[1], []).append(dict(id=v[0], kind=v[2], ref=v[3]))
        elif c == "occupant":
            inp.occ[int(a[0])] = (int(a[1]), int(a[2]))
        elif c == "digs":
            inp.digs.add((int(a[0]), int(a[1])))
        elif c == "tomb":
            inp.tomb_fig[int(a[0])] = (int(a[1]), int(a[2]))
        elif c == "rest":
            inp.barrow_figs.setdefault(int(a[1]), []).append(int(a[0]))
        elif c == "book":
            inp.books.setdefault(int(a[1]), []).append((int(a[0]), int(a[2])))
        elif c == "chronicle":
            inp.chron.setdefault(int(a[1]), []).append(int(a[0]))
        elif c == "kept_book":         # P6-09d 9.2: a spellbook row with site 0 at a settlement: id settlement
            inp.sbooks.setdefault(int(a[1]), []).append(int(a[0]))
        elif c == "kept_chronicle":    # a chronicle row of a settlement: id settlement site (0, or a site of it)
            inp.schron.setdefault(int(a[1]), []).append((int(a[0]), int(a[2])))
            if int(a[2]) > 0:
                inp.chron.setdefault(int(a[2]), []).append(int(a[0]))
        elif c == "deepened":
            inp.deep.setdefault(int(a[1]), []).append((int(a[0]), int(a[2])))
        elif c == "delved":
            inp.warren.setdefault(int(a[1]), []).append((int(a[0]), int(a[2])))
        elif c == "warren_sealed":
            inp.wseal.setdefault(int(a[1]), []).append(int(a[0]))
        elif c == "kit":
            inp.kits[TYPE_WORDS.index(a[0])][a[1]] = int(a[2])
        elif c == "tuning":
            inp.t[a[0]] = int(a[1])
        else:
            raise Fatal("grid line %s" % " ".join(w))
    for pid, p in sorted(plans.items()):
        se = inp.sett[p["sett"]]
        inp.plan[p["sett"]] = Plan(pid, p["sett"], p["kit"], se["x"], se["y"], p["c"][0], p["c"][1], p["parts"])
    inp.n = n
    inp.D = Draws(inp.seed)
    g = GridGround(n, elev, water)
    inp.in_map, inp.wet, inp.h = g.in_map, g.wet, g.h
    inp.ore = lambda X, Y: ore[(Y // 16) * n + X // 16] if 0 <= X < 16 * n and 0 <= Y < 16 * n else 0
    inp.stone = lambda cx, cy: stone[cy * n + cx] if 0 <= cx < n and 0 <= cy < n else 0
    for pairs in sorted(inp.digs):
        pass
    return inp


# --- a world file -------------------------------------------------------------------------------------------------------------------
def load_world(path, fix=None):
    """The stage's inputs from a world file of 0.58.0 or later; fix: a fixture name, or None for the shipped data
    (or the world's own echo rows when it ran the stage and fix is "meta")."""
    import numpy as np
    import p6_08_plans_reference as pr
    w = pr.load_world(path)
    c = sqlite3.connect("file:%s?mode=ro&immutable=1" % os.path.abspath(path), uri=True)
    q = lambda s: [tuple(r) for r in c.execute(s)]  # noqa: E731
    inp = Inp()
    inp.w, inp.path, inp.meta = w, path, w.meta
    inp.seed, inp.E, inp.n = w.seed, w.E, w.n
    inp.t, inp.kits, all_dig, no_dig = fixture(fix)
    inp.decay_years = tuple(int(w.meta["plans.decay_years_%d" % i]) for i in (1, 2, 3))
    inp.races = list(w.races)
    inp.styles = {0: style_dict(STYLE_RACE0)}
    for rid, key in w.races:
        inp.styles[rid] = style_dict(SHIPPED_STYLES[key])
    pk_cols = [r[1] for r in c.execute("PRAGMA table_info(plan_kit)")]
    pk = {}
    for r in w.stored[0]:
        d = dict(zip(pk_cols, r))
        pk[d["race"]] = d
    inp.plan_kit = pk
    inp.civ_race = {r[0]: r[1] for r in w.civs}
    # settlements with the population of the plan year (P6-08 5: the last census row before the ruin)
    cens = {}
    for s, year, _, _, pop in w.census:
        cens.setdefault(s, []).append((year, pop))
    sp_cols = [r[1] for r in c.execute("PRAGMA table_info(site_plan)")]
    plan_of = {}
    for r in w.stored[1]:
        d = dict(zip(sp_cols, r))
        if d["owner_type"] == 4:
            plan_of[d["owner_id"]] = d
    for sid, x, y, _, founded, _, _, pop, ruined, ending in w.settlements:
        pl = plan_of.get(sid)
        year = pl["year"] if pl else (inp.E if ruined is None else ruined - 1)
        rows = [p for yy, p in cens.get(sid, []) if yy <= year]
        inp.sett[sid] = dict(x=x, y=y, founded=founded, ruined=ruined, ending=ending, pop=rows[-1] if rows else pop, year=year)
    parts = {}
    for plan, seq, kind, use, race, width, ref, blob in w.stored[2]:
        parts.setdefault(plan, []).append(dict(seq=seq, kind=kind, use=use, width=width, ref=ref,
                                               pts=decode_points(bytes(blob)), below=False))
    for sid, d in plan_of.items():
        ps = parts.get(d["id"], [])
        C = (d["cx"], d["cy"])
        kit = pk.get(d["kit"])
        if kit is not None and kit["above"] < 1000:
            surf = [p for p in ps if p["kind"] == 2]
            wring = None
            if surf and len(surf[0]["pts"]) == 16:
                walled = d["walled"] == 1 and d["form"] != 2
                inset = pk[d["owner_kit"]]["wall_inset"] if walled and d["owner_kit"] in pk else 0
                wring = []
                for k, sv in enumerate(surf[0]["pts"]):
                    sk = isqrt((sv[0] - C[0]) ** 2 + (sv[1] - C[1]) ** 2)
                    best = 0
                    for qq in range(sk + 2, max(sk - 4, 0) - 1, -1):
                        o = pr.off(qq, k)
                        if (C[0] + o[0], C[1] + o[1]) == sv:
                            best = qq
                            break
                    o = pr.off(max(0, best - inset), k)
                    wring.append((C[0] + o[0], C[1] + o[1]))
            for p in ps:
                if p["kind"] == 7:
                    p["below"] = wring is None or any(not star_inside(C, wring, pt) for pt in p["pts"])
        inp.plan[sid] = Plan(d["id"], sid, d["kit"], d["anchor_x"], d["anchor_y"], d["cx"], d["cy"], ps)
    seeds = dict(q("SELECT site, layout_seed FROM site_layout"))
    for r in q("SELECT id, kind, x, y, settlement, founder_civ, origin_year, ended_year, ending FROM site ORDER BY id"):
        inp.sites[r[0]] = dict(kind=r[1], x=r[2], y=r[3], settlement=r[4], founder_civ=r[5], origin_year=r[6], ended=r[7],
                               ending=r[8], layout_seed=seeds.get(r[0], 0))
    dorig = {}
    for r in q("SELECT id, kind, x, y, settlement, founder_civ, origin_year, origin_event FROM derived_site ORDER BY id"):
        inp.sites[r[0]] = dict(kind=r[1], x=r[2], y=r[3], settlement=r[4], founder_civ=r[5], origin_year=r[6], ended=None,
                               ending=0, layout_seed=seeds.get(r[0], 0))
        dorig[r[0]] = r[7]
    for r in q("SELECT site, inhabitant_type, inhabitant, goal_type, goal, levels FROM dungeon"):
        inp.dung[r[0]] = dict(itype=r[1], inh=r[2], goal_type=r[3], goal=r[4], levels=r[5])
        if r[1] != 0:
            inp.occ[r[0]] = (r[1], r[2])
    places = q("SELECT id, kind, role, site FROM creature_place ORDER BY id")
    first_place = {}
    for pid, _, role, site in places:
        if site > 0:
            first_place.setdefault(site, (pid, role))    # CreatureIndex::of_site: the place of smallest id
    for site, (pid, role) in sorted(first_place.items()):
        # spec 2 (L-1): a tenant or successor, else the dungeon's inhabitant; with no dungeon row the place (a haunt)
        if role in (1, 2) or site not in inp.dung:
            inp.occ[site] = (8, pid)
    for r in q("SELECT id, site, kind, ref FROM dungeon_prize ORDER BY id"):
        inp.prizes.setdefault(r[1], []).append(dict(id=r[0], kind=r[2], ref=r[3]))
    for r in q("SELECT id, site, place FROM spellbook WHERE site > 0 ORDER BY id"):
        inp.books.setdefault(r[1], []).append((r[0], r[2]))
    for r in q("SELECT id, site FROM chronicle WHERE site > 0 ORDER BY id"):
        inp.chron.setdefault(r[1], []).append(r[0])
    for r in q("SELECT id, settlement FROM spellbook WHERE site = 0 AND settlement > 0 ORDER BY id"):     # P6-09d 9.2 item 2
        inp.sbooks.setdefault(r[1], []).append(r[0])
    for r in q("SELECT id, settlement, site FROM chronicle WHERE settlement > 0 ORDER BY id"):
        inp.schron.setdefault(r[1], []).append((r[0], r[2]))
    # diggers
    mk = q("SELECT id, key FROM monster_kind ORDER BY id")
    bk = q("SELECT id, key FROM beast ORDER BY id")
    ck = q("SELECT id, key FROM creature_kind ORDER BY id")
    for cl, rows in ((1, mk), (2, bk), (3, ck)):
        for kid, key in rows:
            if (all_dig or key in SHIPPED_DIGS[cl]) and not no_dig:
                inp.digger_rows.append((cl, kid))
    dset = set(inp.digger_rows)
    mon_kind = dict(q("SELECT id, kind FROM monster"))
    place_kind = {p[0]: p[1] for p in places}

    def is_digger(qq):
        ty, i = qq
        if ty in (1, 2):
            return (1, mon_kind.get(i, 0)) in dset
        if ty == 7:
            return (1, i) in dset
        if ty == 6:
            return (2, i) in dset
        if ty == 8:
            return (3, place_kind.get(i, 0)) in dset
        return False
    inp.is_digger = is_digger
    # tombs and barrows (P6-04 6.5, 7.1)
    figs = q("SELECT id, role, death_event, status FROM figure ORDER BY id")
    by_death = {}
    for f, role, de, _ in figs:
        if role in (1, 5) and de > 0:
            by_death.setdefault(de, []).append((f, 1 if role == 1 else 0))
    tombs_of = {}
    for sid in sorted(inp.sites):
        if inp.sites[sid]["kind"] == 13:
            tombs_of.setdefault(dorig[sid], []).append(sid)
    for ev, ts in tombs_of.items():      # T-19: the k-th tomb of a death event is the k-th ruler or caster who died by it
        for tomb, fg in zip(ts, by_death.get(ev, [])):
            inp.tomb_fig[tomb] = fg
    rest = {}
    for ev, site, link in q("SELECT event, site, link FROM event_site ORDER BY event, site"):
        if link == 2 and inp.sites.get(site, {}).get("kind") == 12:
            rest.setdefault(ev, site)
    have_tomb = {fg[0] for fg in inp.tomb_fig.values()}
    for f, role, de, status in figs:
        if status == 4 and f not in have_tomb and de in rest:
            inp.barrow_figs.setdefault(rest[de], []).append(f)
    # deepening, warrens
    def val(kind, name):
        r = c.execute("SELECT seq FROM event_kind_value WHERE kind = ? AND key = ?", (kind, name)).fetchone()
        return r[0] if r else 0
    for ev, site, depth in q("SELECT e.id, p.entity_id, v.value FROM event e JOIN event_participant p ON p.event = e.id "
                             "JOIN event_kind_role r ON r.kind = 93 AND r.seq = p.role AND r.role = 'site' "
                             "JOIN event_value v ON v.event = e.id AND v.seq = %d WHERE e.kind = 93 ORDER BY e.id"
                             % val(93, "depth")):
        inp.deep.setdefault(site, []).append((ev, depth))
    for ev, s, depth in q("SELECT e.id, e.settlement, v.value FROM event e JOIN event_value v ON v.event = e.id AND "
                          "v.seq = %d WHERE e.kind = 98 ORDER BY e.id" % val(98, "depth")):
        inp.warren.setdefault(s, []).append((ev, depth))
    for ev, s in q("SELECT id, settlement FROM event WHERE kind = 99 ORDER BY id"):
        inp.wseal.setdefault(s, []).append(ev)
    for r in w.roads:
        inp.roads.append(dict(id=r[0], kind=r[1], trace=r[7], built=r[5], cells=[tuple(p) for p in r[8]]))
    ore_layer = None
    for name, data in c.execute("SELECT name, data FROM layer WHERE name = 'ore'"):
        import p6_07a_rock_reference as rk
        ore_layer = np.asarray(rk.decode_fast(bytes(data))[3], dtype=np.int64).reshape(w.n, w.n)
    c.close()
    tp = {n: int(w.meta["plans." + n]) for n in ["river_hw_%d" % i for i in range(1, 12)]}
    L = w.layers
    g = pr.Ground(w.n, L["elevation"], L["water"], L["river"], L["flow_dir"], tp)
    n = w.n
    inp.in_map = lambda X, Y: 0 <= X <= g.M and 0 <= Y <= g.M
    inp.wet = lambda X, Y: bool(g.wet(np.array([X]), np.array([Y]))[0])
    inp.h = lambda X, Y: g.h1(X, Y)
    inp.ore = lambda X, Y: int(ore_layer[Y // 16, X // 16]) if 0 <= X < 16 * n and 0 <= Y < 16 * n else 0
    rd = np.asarray(L["rock_district"], dtype=np.int64).reshape(n, n) if "rock_district" in L else None

    def stone(cx, cy):
        if rd is None or w.rock_rows is None or not (0 <= cx < n and 0 <= cy < n):
            return 0
        row = w.rock_rows.get(int(rd[cy, cx]))
        return row[1] if row else 0
    inp.stone = stone
    inp.D = Draws(inp.seed)
    return inp


# --- text of rows, hashes -----------------------------------------------------------------------------------------------------------
def cell(v):
    if isinstance(v, (bytes, bytearray, memoryview)):
        return bytes(v).hex()
    return str(v)


def row_text(r):
    return "|".join(cell(v) for v in r)


def table_hash(rows):
    h = hashlib.sha256()
    for r in rows:
        h.update((row_text(r) + "\n").encode())
    return h.hexdigest()


def case_lines(name, res, dungeon_sites):
    L = []
    for tn in NEW_TABLES:
        L.append("case %s table %s %d %s" % (name, tn, len(res[tn]), table_hash(res[tn])))
    for k, v in res["meta"].items():
        L.append("case %s meta %s %d" % (name, k, v))
    for ln in structures_block(res, dungeon_sites):
        L.append("case %s report %s" % (name, ln))
    return L


def grid_lines(name, res, holds=False):
    """A hand grid in the golden: counts, hashes and every row (so a difference names the row)."""
    L = []
    for tn in ("structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"):
        L.append("grid %s table %s %d %s" % (name, tn, len(res[tn]), table_hash(res[tn])))
        for r in res[tn]:
            L.append("grid %s row %s %s" % (name, tn, row_text(r)))
    for c_ in COUNTERS:      # at 0.60.0 the fifteen counters, for the P6-09 grids too (the engine's grid seam gives them all)
        L.append("grid %s meta structures.%s %d" % (name, c_, res["meta"]["structures." + c_]))
    return L


def great_line(kind, name, res):
    """R2-1 in the golden: the choice, the candidates in the order of 9.5 and the rooms (not collapsed) of each one
    tried with great = 1, in the order tried. `stored` is that count on the chosen structure's stored rows."""
    g = res["meta"]["structures.great"]
    stored = sum(1 for r in res["structure_room"] if r[0] == g and r[4] != 2) if g else 0
    return "greatrule %s %s chosen %d stored %d candidates %s tried %s worthy %s also %s" % (
        kind, name, g, stored, " ".join(map(str, res["great_candidates"])) or "-",
        " ".join("%d:%d" % x for x in res["great_tried"]) or "-", " ".join(map(str, res["great_worthy"])) or "-",
        " ".join(map(str, res["great_all"][1:])) or "-")   # R4-2: the further great dungeons in the order chosen


# --- 25: the invariants by an independent scan of the rows --------------------------------------------------------------------------
def rect_overlap(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def invariants(inp, res):
    """Problems (strings) of invariants 1, 3 to 10 on the stored rows; inp gives the earlier tables."""
    P = []
    st = {r[0]: r for r in res["structure"]}
    ss = {r[0]: r for r in res["structure_site"]}
    rooms, links, items, levels = {}, {}, {}, {}
    for r in res["structure_room"]:
        rooms.setdefault(r[0], []).append(r)
    for r in res["structure_link"]:
        links.setdefault(r[0], []).append(r)
    for r in res["structure_item"]:
        items.setdefault(r[0], []).append(r)
    for r in res["structure_level"]:
        levels.setdefault(r[0], []).append(r)
    # 1 coverage, 8
    for x, site in inp.sites.items():
        if site["kind"] in SITE_KINDS:
            if x not in ss:
                P.append("1: s%d has no structure_site row" % x)
            elif x in inp.dung and (ss[x][2] not in (1, 2) or ss[x][1] == 0):
                P.append("1: dungeon s%d has no structure" % x)
            elif ss[x][2] == 3 and ss[x][1] != 0:
                P.append("8: plot-only s%d has a structure" % x)
        elif x in ss:
            P.append("1: s%d of kind %d has a row" % (x, site["kind"]))
    holds = {r[4] for r in st.values() if r[3] == 4}
    for s in inp.sett:
        if below_settlement(inp, s) != (s in holds):
            P.append("1: below settlement %d and its hold" % s)
    covered = {}
    for r in res["structure_site"]:
        if r[1]:
            covered.setdefault(r[1], []).append(r[0])
    for sid, s in st.items():
        rm, lk, it, lv = rooms.get(sid, []), links.get(sid, []), items.get(sid, []), levels.get(sid, [])
        fam = s[2]
        byseq = {r[1]: r for r in rm}
        # 3 levels
        if s[3] == 9:
            T = max([inp.dung[y]["levels"] for y in covered.get(sid, []) if y in inp.dung] + [1]) if s[1] == 11 else \
                (inp.dung[s[4]]["levels"] if s[4] in inp.dung else 1)
            main = sorted(x[3] for x in lv if x[3] > 0)
            if s[30] == 1:
                if len(main) < max(T, inp.t["catacomb_levels"]) or len(main) > max(4, T):
                    P.append("3: x%d catacomb levels %s" % (sid, main))
                # R2-2: with at least T_c tombs that have no row, every main level holds a burial chamber
                plain = sum(1 for y in covered.get(sid, []) if y not in inp.dung)
                if plain >= len(main):
                    with_burial = {r[2] for r in rm if r[3] == 9}
                    for x in lv:
                        if x[3] > 0 and x[1] not in with_burial:
                            P.append("R2-2: x%d catacomb level %d has no burial chamber" % (sid, x[1]))
            elif main != list(range(1, T + 1)):
                P.append("3: x%d main levels %s against %d" % (sid, main, T))
            if s[1] == 3:
                depth = max([d for _, d in inp.deep.get(s[4], [])] + [0])
                if sum(1 for x in lv if x[2] == 6) != depth and s[5] == 0 and T == 1 + depth:
                    P.append("3: x%d working levels against depth %d" % (sid, depth))
        else:
            depth = max([d for _, d in inp.warren.get(s[4], [])] + [0])
            if sum(1 for x in lv if x[2] == 9) != depth:
                P.append("3: x%d delving levels against warren depth %d" % (sid, depth))
        # 4 overlap, reach, outline
        for L in {r[2] for r in rm}:
            rs = [r for r in rm if r[2] == L and r[10] == 0]
            for i, a in enumerate(rs):
                for b in rs[i + 1:]:
                    if rect_overlap(a[5:9], b[5:9]):
                        P.append("4: x%d rooms %d and %d overlap" % (sid, a[1], b[1]))
        adj = {}
        for x in lk:
            if x[2] != 8 and x[6] and x[7]:
                adj.setdefault(x[6], []).append(x[7])
                adj.setdefault(x[7], []).append(x[6])
        first = lk[0] if lk else None
        if first is None or first[2] != 1 or first[7] == 0:
            P.append("4: x%d has no entrance link 1" % sid)
            continue
        seen, todo = {first[7]}, [first[7]]
        while todo:
            a = todo.pop()
            for b in adj.get(a, []):
                if b not in seen:
                    seen.add(b)
                    todo.append(b)
        for r in rm:
            if r[1] not in seen:
                P.append("4: x%d room %d cannot be reached" % (sid, r[1]))
            if r[12]:
                pts = decode_points(r[12])
                if not 4 <= len(pts) <= 8 or any(not (r[5] <= p[0] <= r[7] and r[6] <= p[1] <= r[8]) for p in pts):
                    P.append("4: x%d room %d outline leaves its rectangle" % (sid, r[1]))
                cr = [(b[0] - a[0]) * (c_[1] - b[1]) - (b[1] - a[1]) * (c_[0] - b[0])
                      for a, b, c_ in zip(pts, pts[1:] + pts[:1], pts[2:] + pts[:2])]
                if not (all(v >= 0 for v in cr) or all(v <= 0 for v in cr)):
                    P.append("4: x%d room %d outline is not convex" % (sid, r[1]))
        # tree: the link of smallest seq, other than a burrow, that first reaches a room from link 1
        parent, plink = {first[7]: 0}, {first[7]: first}
        order = [first[7]]
        i = 0
        while i < len(order):
            a = order[i]
            i += 1
            for x in lk:
                if x[2] in (1, 8) or not x[6] or not x[7]:
                    continue
                for u, v in ((x[6], x[7]), (x[7], x[6])):
                    if u == a and v not in parent:
                        parent[v], plink[v] = a, x
                        order.append(v)
        # 5 ways (over the tree of 7.3 as the rows give it: a = parent, b = child, smallest seq)
        tp, tl = {first[7]: 0}, {first[7]: first}
        for x in lk:
            if x[2] not in (1, 8) and x[6] and x[7] and x[7] not in tp and x[6] != x[7]:
                tp[x[7]], tl[x[7]] = x[6], x
        for itm in it:
            r = itm[2]
            hops = 0
            while r and hops < 4096:
                room = byseq.get(r)
                if room is None:
                    P.append("6: x%d item %d names no room" % (sid, itm[1]))
                    break
                if room[4] == 2 or (r in tl and tl[r][3] == 3 and tp.get(r, 0) != 0) and not _alt_way(lk, byseq, first[7], itm[2]):
                    if not _alt_way(lk, byseq, first[7], itm[2]):
                        P.append("5: x%d item %d is cut off at room %d" % (sid, itm[1], r))
                    break
                r = tp.get(r, 0)
                hops += 1
        # 5 guards / 10 burrows
        ways_in = [first[7]] + [x[7] for x in lk if x[2] == 8 and x[6] == 0 and x[7]]
        into = [(x[0], x[9]) for x in res["structure_link"] if x[8] == sid]
        full = {}
        for x in lk:
            if x[6] and x[7]:
                full.setdefault(x[6], set()).add(x[7])
                full.setdefault(x[7], set()).add(x[6])
        for x in lk[1:]:
            if x[3] in (1, 2) and x[2] != 1 and x[6] and x[7]:
                guard, far = x[6], x[7]
                seen = set(w for w in ways_in + [r_ for _, r_ in into] if w != guard)
                todo = list(seen)
                while todo:
                    a = todo.pop()
                    for b in full.get(a, ()):
                        if b != guard and b not in seen:
                            seen.add(b)
                            todo.append(b)
                if far in seen:
                    P.append("5: x%d room %d is not guarded (link %d)" % (sid, guard, x[1]))
        burs = [x for x in lk if x[2] == 8]
        if burs:
            if inp.kits[s[1]]["burrows"] != 1:
                P.append("10: x%d has burrows against its kit" % sid)
            if lk.index(burs[0]) != len(lk) - len(burs):
                P.append("10: x%d burrows are not last" % sid)
            if sum(1 for x in burs if x[6] == 0) > (1 if first[3] == 2 else 0):
                P.append("10: x%d way-in burrows" % sid)
            for x in burs:
                for e in (x[6], x[7]):
                    if e and (byseq[e][4] == 2 or byseq[e][10] > 0):
                        P.append("10: x%d burrow %d ends in a closed room" % (sid, x[1]))
        # 9 built floors tile; plain forms
        if fam == 1:
            for L in {r[2] for r in rm}:
                rs = [r for r in rm if r[2] == L]
                u0, v0 = min(r[5] for r in rs), min(r[6] for r in rs)
                u1, v1 = max(r[7] for r in rs), max(r[8] for r in rs)
                if sum((r[7] - r[5]) * (r[8] - r[6]) for r in rs) != (u1 - u0) * (v1 - v0):
                    P.append("9: x%d floor %d is not tiled" % (sid, L))
            for x in lk:
                pass
            stair = {decode_points(x[12])[0] for x in lk if x[2] in (4, 5, 6) and x[4] >= 0 and x[5] >= 1}
            if len(stair) > 1:
                P.append("9: x%d storeys do not share one stair point" % sid)
        # 6 items by count per kind for the covered sites
        want = [0] * 9
        for y in covered.get(sid, []):
            qy = inp.occupant(y)
            want[1] += 1 if 1 <= qy[0] <= 7 else 0
            want[2] += 1 if qy[0] == 8 else 0
            want[3] += len(inp.prizes.get(y, []))
            want[4] += len(inp.books.get(y, []))
            want[5] += len(inp.chron.get(y, []))
            want[6] += 1 if y in inp.dung and inp.dung[y]["goal_type"] == 4 else 0
            want[7] += (1 if y in inp.tomb_fig and inp.sites[y]["kind"] == 13 else 0) + len(inp.barrow_figs.get(y, []))
        if s[3] == 4 and inp.wseal.get(s[4]):
            want[6] += 1
        if s[3] == 4 and R3 and inp.t.get("hold_rich", 0) == 1 and inp.t.get("hold_items", 0) == 1:      # P6-09d 9.2
            have = {(x[3], x[4]) for x in it}
            for kind, ref in hold_items_expected(inp, res, sid):
                want[kind] += 1
                if (kind, ref) not in have:
                    P.append("d15: x%d lacks the item %d/%d" % (sid, kind, ref))
        got = [sum(1 for x in it if x[3] == k) for k in range(9)]
        for k in range(1, 8):
            if got[k] != want[k]:
                P.append("6: x%d items of kind %d: %d against %d" % (sid, k, got[k], want[k]))
    if V060:
        P += hold_invariants(inp, res)
        if R3:
            P += hold_invariants_r3(inp, res)
    return P


def _alt_way(lk, byseq, start, goal):
    """Is the goal room reached from the entrance over rooms that are not collapsed and links that are not collapsed
    (burrows excluded)?"""
    if byseq[goal][4] == 2:
        return False
    seen, todo = {start}, [start]
    while todo:
        a = todo.pop()
        for x in lk:
            if x[2] in (1, 8) or x[3] == 3 or not x[6] or not x[7]:
                continue
            for u, v in ((x[6], x[7]), (x[7], x[6])):
                if u == a and v not in seen and byseq[v][4] != 2:
                    seen.add(v)
                    todo.append(v)
    return goal in seen


def floor_ss11(res):
    """SS11, the floor for the poorest world (26): returned as the measured numbers."""
    st = res["structure"]
    rooms = {}
    for r in res["structure_room"]:
        if r[3] != 15:
            rooms[r[0]] = rooms.get(r[0], 0) + 1
    site_owned = [r for r in st if r[3] == 9]
    return dict(structures=len(st), great=sum(r[29] for r in st),
                largest=max([rooms.get(r[0], 0) for r in site_owned] + [0]),
                families=len({r[2] for r in st}), items=len(res["structure_item"]))


def floor_ss11(res):   # noqa: F811  (the definition of 26 SS11; the one above is superseded)
    st = res["structure"]
    rooms, vault = {}, set()
    for r in res["structure_room"]:
        if r[3] != 15:
            rooms[r[0]] = rooms.get(r[0], 0) + 1
        if r[3] == 8:
            vault.add((r[0], r[1]))
    nlev = {}
    for r in res["structure_level"]:
        nlev[r[0]] = nlev.get(r[0], 0) + 1
    with_rooms = [r for r in st if rooms.get(r[0], 0) > 0]
    great = [r for r in st if r[29] == 1]
    first = int(res["meta"]["structures.great"]) if "meta" in res else 0   # R4-2: the floor is the first great dungeon
    great = [r for r in great if r[0] == first] or great
    return dict(structures=len(with_rooms), types=len({r[1] for r in with_rooms}),
                families=len({r[2] for r in with_rooms if 1 <= r[2] <= 4}),
                great_rooms=rooms.get(great[0][0], 0) if great else 0, levels=max(list(nlev.values()) + [0]),
                vault_items=sum(1 for x in res["structure_item"] if x[3] in (3, 4) and (x[0], x[2]) in vault))


def floor_problems(res, meta=None):
    """SS11 as problems. `meta` (structures.* keys, integers or their decimal text): with floor_great 0 the world has no
    great dungeon by its data, so that part of the floor is not asked (the fixture structures-deep)."""
    f = floor_ss11(res)
    need = dict(structures=10, types=5, families=3, great_rooms=12, levels=3, vault_items=1)
    if meta is not None and int(meta.get("structures.floor_great", 1)) == 0:
        del need["great_rooms"]
    return ["SS11: %s %d below %d" % (k, f[k], need[k]) for k in need if f[k] < need[k]]


# --- reader corruptions (19): SQL on a copy of structures-small seed 0 at 512, and the first error ------------------------------------
def reader_cases(small, dug):
    """(name, world, sql, first error) for the corrupt copies; small, dug: derive() results of structures-small and
    structures-dug seed 0 at 512, from which the rows to corrupt are chosen (so the SQL in the golden is final).
    T-21: `kit <type>` and `style <race>` print the integer codes."""
    C = [("st0_rows_without_stage", "small", "UPDATE meta SET value = replace(value, ',structures', '') WHERE key = 'stages'",
          "structure: rows in a world without structures"),
         ("st0_kit", "small", "UPDATE structure_kit SET shape = 3 WHERE type = 1", "structure: kit 1 differs"),
         ("st0_kit_range", "small", "UPDATE structure_kit SET vault = 0 WHERE type = 7", "structure: kit 7 differs"),
         ("st0_kit_missing", "small", "DELETE FROM structure_kit WHERE type = 13", "structure: kit 13 differs"),
         ("st0_style", "small", "UPDATE structure_style SET scale = 399 WHERE race = 0", "structure: style 0 differs"),
         ("st0_style_missing", "small", "DELETE FROM structure_style WHERE race = 3", "structure: style 3 differs"),
         ("st0_digger", "small", "INSERT INTO structure_digger (class, ref) VALUES (3, 9999)",
          "structure: digger 3/9999 names no kind"),
         ("st0_meta_missing", "small", "DELETE FROM meta WHERE key = 'structures.frontier'", "code meta_value_invalid"),
         ("st0_meta_not_canonical", "small", "UPDATE meta SET value = '08' WHERE key = 'structures.attempts'",
          "code meta_value_invalid"),
         ("st0_meta_range", "small", "UPDATE meta SET value = '1001' WHERE key = 'structures.split_permille'",
          "structure: meta differs"),
         ("st0_meta_order", "small", "UPDATE meta SET value = '0' WHERE key = 'structures.burrow_mouth_max'",
          "structure: meta differs"),
         ("st1_owner_type", "small", "UPDATE structure SET owner_type = 5 WHERE id = 1", "structure: x1 is out of place"),
         ("st1_order", "small", "UPDATE structure SET owner_id = owner_id + 100000 WHERE id = 1", "structure: x1 is out of place"),
         ("st3_unit", "small", "UPDATE structure SET unit = 999 WHERE id = 1", "structure: x1 has a bad value"),
         ("st3_facing", "small", "UPDATE structure SET facing = 4 WHERE id = 1", "structure: x1 has a bad value"),
         ("st3_veil", "small", "UPDATE structure SET veil = veil_welcome + 1 WHERE id = 1", "structure: x1 has a bad value"),
         ("st4_floor", "small", "UPDATE structure_level SET floor_dm = floor_dm + 1 WHERE structure = 1 AND level = -1",
          "structure: x1 has bad levels"),
         ("st5_rect", "small", "UPDATE structure_room SET u1 = u0 WHERE structure = 1 AND seq = 1",
          "structure: x1 room 1 is malformed"),
         ("st5_role", "small", "UPDATE structure_room SET role = 18 WHERE structure = 1 AND seq = 1",
          "structure: x1 room 1 is malformed"),
         ("st7_kind", "small", "UPDATE structure_link SET kind = 9 WHERE structure = 1 AND seq = 1",
          "structure: x1 link 1 is malformed"),
         ("st7_blob", "small", "UPDATE structure_link SET points = unhex(hex(points) || '00') WHERE structure = 1 AND seq = 1",
          "structure: x1 link 1 is malformed"),
         ("st7_no_entrance", "small", "UPDATE structure_link SET kind = 2 WHERE structure = 1 AND seq = 1",
          "structure: x1 link 1 is malformed"),
         ("st14_counter", "small", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'structures.rooms_dropped'",
          "structure: meta differs")]
    S = small["S"]
    sites = small["structure_site"]
    m = min(r[0] for r in sites)
    C.append(("st2_missing", "small", "DELETE FROM structure_site WHERE site = %d" % m, "structure: s%d has a bad plan link" % m))
    C.append(("st2_role", "small", "UPDATE structure_site SET role = 6 WHERE site = %d" % m,
              "structure: s%d has a bad plan link" % m))
    plot = [r[0] for r in sites if r[2] == 3]
    if plot:
        C.append(("st2_plot_role", "small", "UPDATE structure_site SET role = 5, plan = 0, part = 0 WHERE site = %d" % plot[0],
                  "structure: s%d has a bad plan link" % plot[0]))
    C.append(("st4_none", "small", "DELETE FROM structure_level WHERE structure = %d" % S[-1].id,
              "structure: x%d has bad levels" % S[-1].id))
    # R4-2, ST3 (static): more than great_count rows with great 1 (T-48: the row that passes the count in id order is the
    # one named; the two flagged here have larger ids than every great dungeon), and the row structures.great names
    # without it. ST14 (verify): a flag within the count that the recomputed set does not hold, and a further one unset
    ga = small["great_all"]
    if ga:
        most = small["meta"]["structures.great_count"]
        later = sorted(st.id for st in S if st.owner_type == 9 and st.id > max(ga))
        over = later[-(most + 1 - len(ga)):]
        C.append(("st3_great_count", "small", "UPDATE structure SET great = 1 WHERE id IN (%s)" % ", ".join(map(str, over)),
                  "structure: x%d has a bad value" % over[-1]))
        C.append(("st3_great_first", "small", "UPDATE structure SET great = 0 WHERE id = %d" % ga[0],
                  "structure: x%d has a bad value" % ga[0]))
        if len(ga) < most:
            C.append(("st14_great_extra", "small", "UPDATE structure SET great = 1 WHERE id = %d" % later[-1],
                      "structure: x%d differs from the rules" % later[-1]))
    if len(ga) > 1:
        C.append(("st14_great_unset", "small", "UPDATE structure SET great = 0 WHERE id = %d" % ga[-1],
                  "structure: x%d differs from the rules" % ga[-1]))
    own = [st for st in S if st.owner_type == 9]

    def first(gen):
        for x in gen:
            return x
        return None
    # ST6: the first two part-0 rooms of one level
    pick = first((st, a_, b_) for st in own for i, a_ in enumerate(st.rooms) for b_ in st.rooms[i + 1:]
                 if a_.level is b_.level and a_.part == 0 and b_.part == 0)
    if pick:
        st, a_, b_ = pick
        ra = stored_rect(st, a_)
        C.append(("st6_overlap", "small", "UPDATE structure_room SET u0 = %d, v0 = %d, u1 = %d, v1 = %d WHERE structure = %d "
                  "AND seq = %d" % (ra + (st.id, b_.seq)), "structure: x%d rooms %d and %d overlap" % (st.id, a_.seq, b_.seq)))
    # ST7: a leaf room's only link is turned to another room of its level
    def deg(st, r):
        return sum(1 for ln in st.links if ln.a is r or ln.b is r)
    pick = first((st, ln, e) for st in own for ln in st.links if ln.kind in (2, 3) and ln.b is not None and ln.a is not None
                 and deg(st, ln.b) == 1 and not any(x.kind == 8 for x in st.links)
                 for e in ln.b.level.rooms if e is not ln.a and e is not ln.b and e.level is ln.a.level)
    if pick:
        st, ln, e = pick
        C.append(("st7_unreached", "small", "UPDATE structure_link SET b = %d WHERE structure = %d AND seq = %d" % (
            e.seq, st.id, ln.seq), "structure: x%d room %d cannot be reached" % (st.id, ln.b.seq)))
    withitem = [st for st in S if st.items]
    if withitem:
        st = withitem[0]
        C.append(("st8_ref", "small", "UPDATE structure_item SET ref = 99999999 WHERE structure = %d AND seq = 1" % st.id,
                  "structure: x%d item 1 names a bad ref" % st.id))
        C.append(("st8_lacks", "small", "DELETE FROM structure_item WHERE structure = %d AND seq = %d" % (st.id, len(st.items)),
                  "structure: x%d lacks an item of kind %d" % (st.id, st.items[-1].kind)))
    # ST9: a second door into the far room of a locked or sealed link, from the entrance room
    pick = first((st, ln) for st in own if not any(x.kind == 8 for x in st.links) for ln in st.links[1:]
                 if ln.state in (1, 2) and ln.kind == 2 and ln.a is not st.rooms[0] and ln.b.level is st.rooms[0].level)
    if pick:
        st, ln = pick
        C.append(("st9_guard", "small", "INSERT INTO structure_link SELECT structure, %d, 2, 0, level, to_level, 1, b, 0, 0, "
                  "width, 0, points FROM structure_link WHERE structure = %d AND seq = %d" % (len(st.links) + 1, st.id, ln.seq),
                  "structure: x%d room %d is not guarded" % (st.id, ln.a.seq)))
    pick = first(st for st in own if not st.rooms[0].level.rough)
    if pick:
        C.append(("st10_outline_plain", "small", "UPDATE structure_room SET outline = x'080000000000000000' WHERE structure = "
                  "%d AND seq = 1" % pick.id, "structure: x%d room 1 has a bad outline" % pick.id))
    pick = first(st for st in own if st.decay >= 2 and st.items and st.items[0].room.part == 0)
    if pick:
        C.append(("st11_cut", "small", "UPDATE structure_room SET state = 2 WHERE structure = %d AND seq = %d" % (
            pick.id, pick.items[0].room.seq), "structure: x%d item 1 is cut off" % pick.id))
    pick = first(st for st in own if st.links[0].state == 0)
    if pick:
        C.append(("st13_sealed", "small", "UPDATE structure_link SET state = 2 WHERE structure = %d AND seq = 1" % pick.id,
                  "structure: x%d has a bad entrance" % pick.id))
    pick = first((st, r) for st in own if st.family == 1 for r in st.rooms if r.role == 2)
    if pick:
        C.append(("st14_role", "small", "UPDATE structure_room SET role = 14 WHERE structure = %d AND seq = %d" % (
            pick[0].id, pick[1].seq), "structure: x%d differs from the rules" % pick[0].id))
    pick = first((st, r) for st in own if st.decay >= 2 for r in st.rooms if r.state == 0 and r.part == 0)
    if pick:
        C.append(("st14_state", "small", "UPDATE structure_room SET state = 1 WHERE structure = %d AND seq = %d" % (
            pick[0].id, pick[1].seq), "structure: x%d differs from the rules" % pick[0].id))
    pick = first((st, ln) for st in dug["S"] for ln in st.links if ln.kind == 8)
    if pick:
        C.append(("st12_burrow_width", "dug", "UPDATE structure_link SET width = 2 WHERE structure = %d AND seq = %d" % (
            pick[0].id, pick[1].seq), "structure: x%d link %d is a bad burrow" % (pick[0].id, pick[1].seq)))
        # L-20: a locked burrow is a locked link with no key, so ST8 (the first failure in ST order) names it before ST12
        C.append(("st12_burrow_state", "dug", "UPDATE structure_link SET state = 1 WHERE structure = %d AND seq = %d" % (
            pick[0].id, pick[1].seq), "structure: x%d lacks an item of kind 8" % pick[0].id))
    return C


# --- the golden file ----------------------------------------------------------------------------------------------------------------
def vectors():
    L = []
    for a, n in ((0, 2), (1, 2), (3, 2), (-1, 2), (-3, 2), (7, 4), (-7, 4), (5000, 1000), (-5500, 1000), (9, 1000)):
        L.append("rnd %d %d : %d" % (a, n, rnd(a, n)))
    for v in ((0, 0), (0, -5), (5, 0), (0, 5), (-5, 0), (3, -3), (3, 3), (-3, 3), (-3, -3), (-4, 3), (4, -5), (1, 2), (-2, -1)):
        L.append("card %d %d : %d" % (v[0], v[1], card(v)))
    for d in range(4):
        fr = frame(d)
        L.append("frame %d : %s" % (d, " ".join(str(x) for x in (fr[0] + fr[1]))))
        for (a, b) in ((0, 0), (3, 1), (-2, 5)):
            p = local_to_plan((10, -20), d, a, b)
            L.append("local %d en 10 -20 f %d b %d : %d %d" % (d, a, b, p[0], p[1]))
        rc = room_rect((10, -20), d, (0, -2, 3, 1))
        L.append("room_rect %d en 10 -20 steps 0 -2 3 1 : %d %d %d %d" % ((d,) + tuple(rc)))
    for size in ((3, 3), (4, 4), (2, 5), (1, 1), (6, 2)):
        for at in ((0, 0), (-7, 0), (5, 3), (-4, -9), (1, -1)):
            rc = entry_rect(size, at)
            L.append("entry_rect %d %d at %d %d : %d %d %d %d" % (size + at + tuple(rc)))
    prc = (0, -2, 4, 2)
    for sigma in range(4):
        for size in ((2, 2), (3, 5)):
            pp = Room(None, 0, prc, 2)
            lo, hi = slide_range(pp, size, sigma)
            L.append("slide %d size %d %d : %d %d centred %d" % (sigma, size[0], size[1], lo, hi, centred(pp, size, sigma)))
            for gamma in (0, 1, 3):
                for s in (lo, centred(pp, size, sigma), hi):
                    rc, corr, m = attach(prc, size, sigma, gamma, s)
                    dp = door_point(prc, sigma, m)
                    fp = far_point(rc, sigma, m)
                    L.append("attach %d size %d %d gap %d s %d : rect %d %d %d %d corridor %s m %d door %d %d far %d %d" % (
                        sigma, size[0], size[1], gamma, s, rc[0], rc[1], rc[2], rc[3],
                        "-" if corr is None else "%d %d %d %d" % tuple(corr), m, dp[0], dp[1], fp[0], fp[1]))
    for a, b in (((0, 0, 2, 2), (2, 0, 4, 2)), ((0, 0, 2, 2), (1, 1, 3, 3)), ((0, 0, 2, 2), (0, 2, 2, 4)), ((0, 0, 4, 4), (1, 1, 2, 2))):
        L.append("overlap %s / %s : %d" % (" ".join(map(str, a)), " ".join(map(str, b)), 1 if overlap(a, b) else 0))
    for nd in range(1, 10):
        L.append("junctions %d : %d" % (nd, junction_count(nd)))
    t = shipped_tuning()
    for pop in (0, t["quarter_pop_2"] - 1, t["quarter_pop_2"], t["quarter_pop_3"] - 1, t["quarter_pop_3"], 100000):
        for G in (0, 1, 2, 3, 7):
            L.append("quarter_levels pop %d galleries %d : %d" % (pop, G, quarter_levels(t, pop, G)))
    for hall in (10, 14, 6):
        for m2 in (0, 16, 100, 400, 900, 10000):
            L.append("gate_hall hall_m %d m2 %d : %d" % (hall, m2, gate_hall_half(hall, m2)))
    for age in (0, 299, 300, 999, 1000, 2499, 2500, 9000):
        L.append("decay_band 300 1000 2500 age %d : %d" % (age, decay_band((300, 1000, 2500), age)))
    for n in (1, t["catacomb_tombs"] - 1, t["catacomb_tombs"], 20):
        for pop in (0, t["catacomb_pop"]):
            for age in (0, t["catacomb_years"]):
                for T in (1, 2, 4):
                    c_, Tc = catacomb_rule(t, n, pop, age, T)
                    L.append("catacomb tombs %d pop %d years %d levels %d : %d %d" % (n, pop, age, T, c_, Tc))
    for seed in (0, 42):
        D = Draws(seed)
        for nm, fn in (("shape", D.S), ("grow", D.G), ("wear", D.W), ("rough", D.O)):
            for (w, kap, b, k) in ((1, 1, 0, 0), (1, 7, 64, 1), (101, 3, 65, 2), (2, 900, 4160, 0), (3, 5, 1, 3)):
                u = fn(w, kap, b, k)
                L.append("draw %s seed %d w %d kappa %d b %d k %d : %d pick3 %d chance500 %d" % (
                    nm, seed, w, kap, b, k, u, pick(u, 3), 1 if chance(u, 500) else 0))
    for pts in ([], [(0, 0)], [(1, 2), (-3, 4), (-3, -200)], [(4096, -4096), (0, 0), (63, 64), (-64, -65)]):
        L.append("blob %s : %s" % (" ".join("%d %d" % p for p in pts) or "-", encode_points(pts).hex() or "-"))
    for cat, T, Tc, rows in ((0, 1, 1, {}), (0, 2, 2, {2: 2}), (1, 1, 2, {}), (1, 1, 2, {3: 1}), (1, 1, 3, {}),
                             (1, 2, 3, {1: 2, 4: 1}), (1, 3, 4, {2: 3, 5: 1}), (1, 4, 4, {7: 4})):
        o = tomb_ordinals(range(1, 9), rows.get, cat, T, Tc)     # R2-2: eight tombs, `rows` gives dungeon.levels
        L.append("tomb_ordinals catacomb %d levels %d main %d rows %s : %s" % (
            cat, T, Tc, " ".join("%d=%d" % kv for kv in sorted(rows.items())) or "-", " ".join(str(o[x]) for x in range(1, 9))))
    for rc in ((0, 0, 1, 1), (0, 0, 2, 2), (-4, 2, 4, 6), (0, 0, 8, 3), (0, 0, 20, 1), (0, 0, 1, 20), (0, 0, 9, 4)):   # R2-3
        for cuts in ((0, 0, 0, 0), (1, 0, 1, 0), (1, 1, 1, 1), (2, 1, 0, 2)):
            o = outline(rc, lambda c, axis, n, cuts=cuts: (cuts[c] + axis) % n)
            L.append("outline %s picks (cut_c+axis)%%n with cut %s : %s" % (" ".join(map(str, rc)), " ".join(map(str, cuts)),
                                                 " ".join("%d %d" % p for p in o) or "-"))
    for gamma in (1, 2, 8, 40):
        for sigma in (0, 3):
            pts = winding((0, -2, 4, 2), sigma, 0, gamma, lambda j: (j % 3) - 1)
            L.append("winding sigma %d gap %d laterals j%%3-1 : %s" % (sigma, gamma, " ".join("%d %d" % p for p in pts) or "-"))
    return L


KIT_CASES = (("tower", {}), ("tower", {"family": 2}), ("mine", {"family": 1}), ("tower", {"core": 0}),
             ("tower", {"up_min": 0, "up_max": 0}), ("lair", {"core": 1}), ("tower", {"shape": 3}), ("tower", {"yard": 2}),
             ("mine", {"extent": 3}), ("tower", {"up_min": 4, "up_max": 3}), ("lair", {"count_min": 9, "count_max": 8}),
             ("lair", {"room_min": 8, "room_max": 7}), ("lair", {"main_min": 12, "main_max": 11}),
             ("mine", {"span_min": 40, "span_max": 39}), ("lair", {"gap_min": 5, "gap_max": 4}),
             ("seat", {"sub_min": 2, "sub_max": 1}), ("hold", {"family": 1}), ("tomb", {"family": 3}),
             ("barrow", {"burrows": 2}), ("necropolis", {"hidden": 2}))


def golden_lines(worlds=True):
    L = ["# P6-09 site plans: golden vectors (docs/specs/p6-09-site-plans.md r2, section 27.3).",
         "# Written by worldgen/tests/reference/p6_09_structures_reference.py golden; never from C++ output.",
         "constant generator_version %s" % VERSION, "constant schema %d" % SCHEMA,
         "constant report_header %s" % REPORT_HEADER, "constant streams %d" % STREAM_COUNT]
    for i, nm in STREAMS:
        L.append("constant stream %d %s %d" % (i, nm, cr.stream_key(0, nm)))
    L.append("constant tables " + " ".join(NEW_TABLES))
    for tn in NEW_TABLES:
        L.append("constant order_by %s : %s" % (tn, ORDER_BY[tn]))
    for i, wd in enumerate(TYPE_WORDS[1:], 1):
        L.append("type %d %s" % (i, wd))
    for tab, ws, lo in (("type", TYPE_WORDS, 1), ("family", FAMILY_WORDS, 1), ("state", STATE_WORDS, 1), ("shape", SHAPE_WORDS, 1),
                        ("entry", ENTRY_WORDS, 1), ("level", LEVEL_WORDS, 1), ("room", ROOM_WORDS, 1),
                        ("room_state", ROOM_STATE_WORDS, 0), ("link", LINK_WORDS, 1), ("link_state", LINK_STATE_WORDS, 0),
                        ("item", ITEM_WORDS, 1)):
        for i in range(lo, len(ws)):
            L.append("word %s %d %s" % (tab, i, ws[i]))
    for n, lo, hi in KIT_FIELDS:
        L.append("kit_field %s %d %d" % (n, lo, hi))
    kits = shipped_kits()
    for ty in range(1, 14):
        L.append("kit %s %s" % (TYPE_WORDS[ty], " ".join(str(kits[ty][n]) for n in KIT_NAMES)))
    for n, lo, hi in STYLE_FIELDS:
        L.append("style_field %s %d %d" % (n, lo, hi))
    L.append("style - %s" % " ".join(map(str, STYLE_RACE0)))
    for key in sorted(SHIPPED_STYLES):
        L.append("style %s %s" % (key, " ".join(map(str, SHIPPED_STYLES[key]))))
    for n, lo, hi, v in FIELDS:
        L.append("field %s %d %d %d" % (n, lo, hi, v))
    mk = meta_keys()
    L.append("meta_keys %d %s" % (len(mk), " ".join(mk)))
    for cl in (1, 2, 3):
        L.append("digs %d %s" % (cl, " ".join(SHIPPED_DIGS[cl])))
    for word, ch in KIT_CASES:
        k = dict(kits[TYPE_WORDS.index(word)])
        k.update(ch)
        msg = kit_problem(word, k) if kit_in_range(k) else "range"
        L.append("kitcheck %s %s : %s" % (word, " ".join("%s=%d" % kv for kv in sorted(ch.items())) or "-", msg or "ok"))
    for ch in ({}, {"quarter_pop_2": 5000, "quarter_pop_3": 4999}, {"collapse_2": 500, "collapse_3": 499},
               {"collapse_3": 700, "collapse_4": 699}, {"damage_2": 900, "damage_3": 0}, {"cavein_3": 1000, "cavein_4": 999},
               {"storeys_lost_2": 3, "storeys_lost_3": 2}, {"burrow_mouth_min": 9, "burrow_mouth_max": 8},
               {"quarter_pop_2": 9000000, "quarter_pop_3": 0, "burrow_mouth_min": 9, "burrow_mouth_max": 8}):
        t = shipped_tuning()
        t.update(ch)
        msgs = structures_order(t)
        L.append("order %s : %s" % (" ".join("%s=%d" % kv for kv in sorted(ch.items())) or "-",
                                    msgs[0] if msgs else "ok"))
    for name in FIXTURES:
        for path, text in sorted(fixture_files(name).items()):
            L.append("fixture %s %s %s" % (name, path, hashlib.sha256(text.encode()).hexdigest()))
    L += ["vector " + v for v in vectors()]
    with open(GRIDS, encoding="utf-8") as f:
        text = f.read()
    L.append("grids_sha256 %s" % hashlib.sha256(text.encode()).hexdigest())
    for name, inp in parse_grids(text).items():
        res = derive(inp)
        bad = invariants(inp, res)
        if bad:
            raise Fatal("grid %s: %s" % (name, bad[0]))
        L += grid_lines(name, res)
        L.append(great_line("grid", name, res))
    if worlds:
        wl, keep = world_case_lines()
        for name, world, sql, msg in reader_cases(keep["structures-small-0-512"], keep["structures-dug-0-512"]):
            L.append("reader_sql %s %s %s" % (name, world, sql))
            L.append("reader %s : %s" % (name, msg))
        L += wl
    return L


WORLD_CASES = [("structures-small-%d-512" % s, "s%d-512.db" % s, "structures-small") for s in range(5)] + \
    [("structures-deep-0-512", "s0-512.db", "structures-deep"), ("structures-dug-0-512", "s0-512.db", "structures-dug"),
     ("shipped-0-1024", "s0-1024.db", None), ("shipped-1-1024", "s1-1024.db", None)]


def world_case_lines():
    """The world cases, from 0.58.0 worlds (the stage reads earlier tables only, which 0.59.0 must not change: 17.4)."""
    L, keep = [], {}
    for name, db, fix in WORLD_CASES:
        path = os.path.join(INPUTS, db)
        if not os.path.exists(path):
            raise Fatal("no input world %s (run the round-0 script first)" % path)
        inp = load_world(path, fix)
        res = derive(inp)
        bad = invariants(inp, res)
        if bad:
            raise Fatal("%s: %s" % (name, bad[0]))
        keep[name] = res
        L += case_lines(name, res, set(inp.dung))
        L.append(great_line("case", name, res))
        f = floor_ss11(res)
        L.append("case %s floor %s" % (name, " ".join("%s %d" % kv for kv in sorted(f.items()))))
    return L, keep


def golden_text():
    return "\n".join(golden_lines()) + "\n"


# --- identity ---------------------------------------------------------------------------------------------------------------------
IDENTITY_CASES = (("shipped-0-1024", "s0-1024.db"), ("shipped-1-1024", "s1-1024.db"))


def identity_text(cli=CLI_058):
    import subprocess
    L = ["# P6-09 identity golden (spec 17.4, 27.3): recorded from generator %s; it must not move." % VERSION_BEFORE,
         "# Lines: <case> <hash --detail line> (without file, schema, table meta and the nine new tables), and",
         "# <case> history <level> <sha256 of report --history without the generator_version line>."]
    for case, db in IDENTITY_CASES:
        path = os.path.join(INPUTS, db)
        out = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True).stdout
        for ln in out.splitlines():
            if ln.startswith(("file ", "schema ", "table meta ")) or any(ln.startswith("table %s " % t) for t in NEW_TABLES):
                continue
            L.append("%s %s" % (case, ln))
        for level in ("summary", "full"):
            tmp = os.path.join(OUT, "identity-%s-%s.txt" % (case, level))
            subprocess.run([cli, "report", "--db", path, "--history", "--level", level, "--out", tmp, "--force"],
                           check=True, capture_output=True)
            with open(tmp, "rb") as f:
                body = b"".join(x for x in f.read().splitlines(keepends=True) if not x.startswith(b"generator_version"))
            os.remove(tmp)
            L.append("%s history %s %s" % (case, level, hashlib.sha256(body).hexdigest()))
    return "\n".join(L) + "\n"


# --- check-world, dump, census ------------------------------------------------------------------------------------------------------
def stored_tables(path):
    c = sqlite3.connect("file:%s?mode=ro&immutable=1" % os.path.abspath(path), uri=True)
    out = {tn: [tuple(r) for r in c.execute("SELECT * FROM %s ORDER BY %s" % (tn, ORDER_BY[tn]))] for tn in NEW_TABLES}
    out["meta"] = {k: v for k, v in c.execute("SELECT key, value FROM meta WHERE key LIKE 'structures.%' ORDER BY key")}
    c.close()
    return out


def check_world(path, fix=None, cli=None, r2_world=False, r3_world=False):
    """Compares a stored world with the recomputation (the nine tables row by row, the meta keys, the invariants of
    P6-09 25 and P6-09d 17 with 10 to 16 on the stored rows, and with a CLI the [structures] block line by line);
    returns the number of differences. r2_world: the world was written by the r2 engine, so the seventeen r3 meta keys
    are not expected in it (run with a 50-line fixture such as holds-r2 to compare its rows)."""
    inp = load_world(path, fix)
    res = derive(inp)
    got = stored_tables(path)
    diffs = 0
    for tn in NEW_TABLES:
        a, b = [row_text(r) for r in res[tn]], [row_text(r) for r in got[tn]]
        if a != b:
            diffs += 1
            first = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            print("%s: %d rows against %d stored; first difference at row %d" % (tn, len(a), len(b), first))
            print("  reference: %s" % (a[first] if first < len(a) else "-"))
            print("  stored:    %s" % (b[first] if first < len(b) else "-"))
    r3_keys = {"structures." + n for n in list(ABSENT_R3) + list(COUNTERS_R3)}
    r4_keys = {"structures." + n for n in ABSENT_R4}      # --r3-world: a world of the r3 engine (run with --tuning holds-r3)
    for k, v in res["meta"].items():
        if r2_world and k in r3_keys and k not in got["meta"]:
            continue
        if (r2_world or r3_world) and k in r4_keys and k not in got["meta"]:
            continue
        if got["meta"].get(k) != str(v):
            diffs += 1
            print("meta %s: %s against stored %s" % (k, v, got["meta"].get(k)))
    for p in invariants(inp, dict(got, meta=res["meta"])) + floor_problems(got, res["meta"]) + \
            (hold_invariants_built_r4(res) if R4 else []):
        diffs += 1
        print("invariant " + p)
    if cli:
        import subprocess
        rep = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True).stdout.splitlines()
        want = structures_block(res, set(inp.dung))
        i = rep.index("[structures]") if "[structures]" in rep else -1
        if i < 0 or rep[i:i + len(want)] != want:
            diffs += 1
            print("report: the [structures] block differs")
            for a, b in zip(rep[i:i + len(want)] if i >= 0 else [], want):
                if a != b:
                    print("  stored:    %s\n  reference: %s" % (a, b))
    print("%s: %d differences" % (path, diffs))
    return diffs


def census(directory):
    import glob
    rows = []
    for path in sorted(glob.glob(os.path.join(directory, "*.db"))):
        inp = load_world(path)
        res = derive(inp)
        f = floor_ss11(res)
        bad = invariants(inp, res)
        rows.append((os.path.basename(path), len(res["structure"]), len(res["structure_room"]), len(res["structure_link"]),
                     len(res["structure_item"]), res["meta"]["structures.catacombs"], res["meta"]["structures.burrows"],
                     res["meta"]["structures.rooms_dropped"], res["meta"]["structures.frontier"], f, len(bad)))
        print("%s structures %d rooms %d links %d items %d catacombs %d burrows %d dropped %d frontier %d floor %s "
              "invariant_problems %d%s" % (rows[-1] + ((" first: " + bad[0]) if bad else "",)))
        for p in floor_problems(res, res["meta"]):
            print("  " + p)
    return rows


def selfcheck():
    assert len(KIT_FIELDS) == 30 and len(FIELDS) == (65 if R4 else 63 if R3 else 50 if V060 else 42)
    assert len(meta_keys()) == (84 if R4 else 82 if R3 else 65 if V060 else 53)
    assert FIELDS[FIELDS_059 - 1] == ("great_count", 1, 8, 3) and shipped_tuning()["great_rank"] == 1
    for ty, k in shipped_kits().items():
        assert kit_in_range(k) and not kit_messages(TYPE_WORDS[ty], k), ty
    assert not structures_order(shipped_tuning()) and tuning_in_range(shipped_tuning())
    assert entry_rect((3, 3), (-7, 0)) == (-5, -1, -2, 2)
    for pts in ([], [(0, 0)], [(1, 2), (-3, 4), (-3, -200)]):
        assert decode_points(encode_points(pts)) == pts
    assert tomb_ordinals(range(4), lambda x: None, 1, 1, 2) == {0: 1, 1: 2, 2: 1, 3: 2}                  # R2-2
    assert outline((0, 0, 1, 20), lambda c, ax, n: n - 1) == [(1, 0), (2, 1), (2, 39), (1, 40), (0, 39), (0, 1)]  # R2-3
    for name, inp in parse_grids(grids_text()).items():
        res = derive(inp)
        bad = invariants(inp, res)
        assert not bad, (name, bad[:3])
        g, al = res["meta"]["structures.great"], res["great_all"]
        tried = dict(res["great_tried"])
        need, most = inp.t["great_min"], inp.t["great_count"]
        wy, cs = res["great_worthy"], res["great_candidates"]
        assert (al[0] if al else 0) == g and len(al) <= most and len(set(al)) == len(al), (name, al)
        assert sorted(al) == sorted(r[0] for r in res["structure"] if r[29] == 1), name     # ST3 as R4-2 has it
        kept = {x: sum(1 for r in res["structure_room"] if r[0] == x and r[4] != 2) for x in al}
        for x in al:         # R2-1: a chosen one stores what its trial stored
            assert x not in tried or kept[x] == tried[x], (name, x, kept, tried)
        if g and tried:      # the first is fit or the largest tried
            assert kept[g] >= need or (kept[g] == max(tried.values()) and len(al) == 1), (name, tried)
        # R3-1: a worthy candidate beats every unworthy one; only one pass is tried
        assert g == 0 or not wy or g in wy, (name, g, wy)
        assert all((c in wy) == bool(wy) for c in tried), (name, tried, wy)
        # R4-2: further ones are worthy and fit, in the candidates' order, and none that is worthy and fit is passed over
        assert all(x in wy and (need == 0 or kept[x] >= need) for x in al[1:]), (name, al)
        assert [x for x in cs if x in al] == al, (name, al, cs)
        if need == 0:        # no trial: the first great_count worthy candidates, else the first candidate
            assert not tried and al == (wy[:most] if wy else cs[:1]), name
        elif wy and kept.get(g, 0) >= need:
            assert al == [x for x in wy if x in tried and tried[x] >= need][:most], (name, al, tried)
            assert len(al) == most or set(wy) == set(tried), (name, al, tried)     # short only when every worthy one was tried
        res2 = derive(grid_inp_again(name))
        assert all(res[t] == res2[t] for t in NEW_TABLES), name
    if V060 and not R3:
        holds_selfcheck()
    if R4:
        r4_selfcheck()
    elif R3:
        r3_selfcheck()
    print("selfcheck ok")


def grid_inp_again(name):
    return parse_grids(grids_text())[name]


def write_or_check(path, text, check):
    if check:
        with open(path, encoding="utf-8") as f:
            ok = f.read() == text
        print("%s: %s" % (path, "reproduced" if ok else "DIFFERS"))
        return 0 if ok else 1
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote %s (%d lines)" % (path, text.count("\n")))
    return 0


def main(argv):
    cmd = argv[1] if len(argv) > 1 else ""
    check = "--check" in argv
    if "--r2" in argv:           # P6-09d r2 as built (50 fields, 15 counters, five hold report lines)
        use_060()
    elif "--r3" in argv:         # P6-09d r3 as built (63 fields, 82 meta keys, the joins of 8.1)
        use_060_r3()
    elif "--059" not in argv:    # the default is the current generator (P6-09d r4); --059 runs the P6-09 reference as it was
        use_060_r4()

    def opt(name, default=None):
        return argv[argv.index(name) + 1] if name in argv else default
    if cmd == "golden":
        if not V060:    # the 0.59.0 golden is no longer the file in the tree: write it beside the logs, or compare with FILE
            path = opt("--against", os.path.join(HOLDS_OUT, "p6-09-structures-059.txt"))
            return write_or_check(path, golden_text(), check)
        return write_or_check(GOLDEN, golden_text(), check)
    if cmd == "holds-golden":
        text = holds_golden_text()
        if R4 and "--no-gate" not in argv:       # 19.2: the r2 and r3 lines must not move; the r3 golden is the committed r3 file
            old = opt("--r3-golden")
            if old is None:
                raise Fatal("holds-golden needs --r3-golden FILE (the golden file as r3 recorded it) or --no-gate")
            with open(old, encoding="utf-8") as f:
                moved = r4_gate(f.read(), text)
            print("gate: %d r2 and r3 lines moved" % len(moved))
            for m in moved[:12]:
                print("  moved: " + m)
            if moved:
                return 1
        elif R3 and "--no-gate" not in argv:     # 19.1: the r2 lines must not move; the r2 golden is the committed r2 file
            old = opt("--r2-golden")
            if old is None:
                raise Fatal("holds-golden needs --r2-golden FILE (the golden file as r2 recorded it) or --no-gate")
            with open(old, encoding="utf-8") as f:
                moved = r3_gate(f.read(), text)
            print("gate: %d r2 lines moved" % len(moved))
            for m in moved[:12]:
                print("  moved: " + m)
            if moved:
                return 1
        return write_or_check(HOLDS_GOLDEN, text, check)
    if cmd == "holds-grids":
        rc = write_or_check(HOLDS_GRIDS, holds_grids_text(), check)
        for name in HOLDS_FIXTURES:
            for rel, text in sorted(fixture_files(name).items()):
                rc |= write_or_check(os.path.join(HOLDS_DIR, name, rel), text, check)
        return rc
    if cmd == "holds-identity":
        return write_or_check(HOLDS_IDENTITY, holds_identity_text(opt("--cli", CLI_059)), check)
    if cmd == "holds-vectors":
        print("\n".join(holds_vectors()))
        return 0
    if cmd == "holds-census":
        holds_census(argv[2], opt("--tuning"))
        if R3:
            holds_census_r3(argv[2], opt("--tuning"))
        if R4:
            holds_census_r4(argv[2], opt("--tuning"))
        return 0
    if cmd == "holds-facts":       # a debug aid: what each hand grid of data/holds lays, one line a level
        r3_grid_facts(argv[2:] if len(argv) > 2 and not argv[2].startswith("--") else None)
        return 0
    if cmd == "identity":
        return write_or_check(IDENTITY, identity_text(opt("--cli", CLI_058)), check)
    if cmd == "grids":
        rc = write_or_check(GRIDS, grids_text(), check)
        for name in FIXTURES:
            for rel, text in sorted(fixture_files(name).items()):
                rc |= write_or_check(os.path.join(DATA_DIR, name, rel), text, check)
        return rc
    if cmd == "vectors":
        print("\n".join(vectors()))
        return 0
    if cmd == "check-world":
        fix = opt("--tuning")
        return 1 if check_world(argv[2], None if fix in (None, "shipped") else fix, opt("--cli"), "--r2-world" in argv,
                                "--r3-world" in argv) else 0
    if cmd == "dump":
        inp = load_world(argv[2], opt("--tuning"))
        res = derive(inp)
        site = int(argv[3])
        sid = [r[1] for r in res["structure_site"] if r[0] == site]
        for tn in ("structure", "structure_level", "structure_room", "structure_link", "structure_item"):
            for r in res[tn]:
                if sid and r[0] == sid[0]:
                    print(tn, row_text(r))
        return 0
    if cmd == "census":
        census(argv[2])
        return 0
    if cmd == "selfcheck":
        selfcheck()
        return 0
    print(__doc__)
    return 2


# --- P6-09d: richer holds (docs/specs/p6-09d-richer-holds.md r1). Readings are T-1.. of the notes' section "P6-09d" --------
def rect_cover(rc):
    """2: the cells of a stored rectangle [u0, u1) x [v0, v1)."""
    return {(x, y) for x in range(rc[0], rc[2]) for y in range(rc[1], rc[3])}


def poly_cover(pts):
    """2: the cells whose centre (2x + 1, 2y + 1) is strictly inside the polygon: inside by the even-odd rule over its
    edges in doubled coordinates and on no edge. A centre has odd doubled coordinates and a vertex even ones, so no
    centre lies level with a vertex and the crossing count needs no tie rule."""
    if not pts:
        return set()
    P2 = [(2 * x, 2 * y) for x, y in pts]
    n = len(P2)
    out = set()
    for y in range(min(p[1] for p in pts), max(p[1] for p in pts)):
        cy = 2 * y + 1
        for x in range(min(p[0] for p in pts), max(p[0] for p in pts)):
            cx = 2 * x + 1
            inside, on = False, False
            for i in range(n):
                ax, ay = P2[i]
                bx, by = P2[(i + 1) % n]
                cr_ = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
                if cr_ == 0 and min(ax, bx) <= cx <= max(ax, bx) and min(ay, by) <= cy <= max(ay, by):
                    on = True
                    break
                if (ay > cy) != (by > cy) and (cr_ > 0) == (by > ay):
                    inside = not inside
            if inside and not on:
                out.add((x, y))
    return out


def gallery_cover(A, B, wd):
    """2: the cells with dist(c, A'B') < wd in doubled units (a band wd metres wide with round ends), by integers."""
    ax, ay, bx, by = 2 * A[0], 2 * A[1], 2 * B[0], 2 * B[1]
    dx, dy = bx - ax, by - ay
    dd = dx * dx + dy * dy
    m = wd // 2 + 1
    out = set()
    for y in range(min(A[1], B[1]) - m, max(A[1], B[1]) + m + 1):
        cy = 2 * y + 1
        for x in range(min(A[0], B[0]) - m, max(A[0], B[0]) + m + 1):
            cx = 2 * x + 1
            ex, ey = cx - ax, cy - ay
            s = ex * dx + ey * dy
            if s <= 0:
                ok = ex * ex + ey * ey < wd * wd
            elif s >= dd:
                ok = (cx - bx) ** 2 + (cy - by) ** 2 < wd * wd
            else:
                c_ = dx * ey - dy * ex
                ok = c_ * c_ < wd * wd * dd
            if ok:
                out.add((x, y))
    return out


def part_cover(p):
    """The cover of a plan room by its part (kind 7 or 12 a polygon, kind 11 a band; T-13: a gallery has two points)."""
    if p["kind"] == 11:
        if len(p["pts"]) != 2:
            raise Fatal("a gallery part with %d points" % len(p["pts"]))
        return gallery_cover(p["pts"][0], p["pts"][1], p["width"])
    return poly_cover(p["pts"])


def hall_class(use):
    """5 step 1."""
    return 0 if use == 10 else (1 if use in (11, 27, 30, 31) else 2)


def hold_levels_pop(t, pop):
    """7.1: Q_P before the floor."""
    return min(t["quarter_levels_max"], 1 + (1 if pop >= t["quarter_pop_2"] else 0) + (1 if pop >= t["quarter_pop_3"] else 0))


def hold_room_counts(t, pop):
    """7.2: (n_r, n_g)."""
    nr = min(t["hold_rooms_max"], t["hold_rooms_min"] + pop // t["hold_room_people"])
    return nr, (0 if nr == 0 else min(4, max(2, (nr + 2) // 3)))


def hub_half(a, permille):
    """7.3 step 1: hs in steps."""
    return max(1, (a * permille) // 2000)


def hub_candidates(search):
    """7.3 step 1: (i, j) in the order (max(|i|, |j|), j, i)."""
    return [(i, j) for _, j, i in sorted((max(abs(i), abs(j)), j, i) for i in range(-search, search + 1)
                                         for j in range(-search, search + 1))]


def great_hall_order(halls):
    """6: halls as (area, named 0/1, seq); the index of the great hall: larger area, the as-built name, smaller seq."""
    return min(range(len(halls)), key=lambda i: (-halls[i][0], 0 if halls[i][1] else 1, halls[i][2]))


def floor_hold(inp, holds):
    """7.1: the hold first in the order (its settlement stands at E, first; larger P; smaller settlement id). T-10: over
    every hold of the world, whatever its levels."""
    if not holds:
        return None
    s = min(holds, key=lambda s_: (0 if inp.sett[s_]["ruined"] is None else 1, -inp.sett[s_]["pop"], s_))
    return holds[s]


def lay_added(B, L, a, plan_cells, st, n_r, n_g, cnt):
    """7.3: the added rooms of level L; returns the hub or None (a bare level)."""
    t = B.t

    def fit(rc):
        if any(overlap(rc, r.rc) for r in L.rooms):
            return False
        u0, v0, u1, v1 = room_rect((st.eu, st.ev), st.facing, rc)
        return not any((x, y) in plan_cells for x in range(u0, u1) for y in range(v0, v1))
    L.take(1 + n_g + n_r)
    hs = hub_half(a, t["hold_hub_permille"])
    hub = None
    for i, j in hub_candidates(t["hold_hub_search"]):
        rc = (i - hs, j - hs, i + hs, j + hs)
        if fit(rc):
            hub = B.add_room(L, 0, rc, 5)
            break
    if hub is None:
        cnt["hold_bare"] += 1          # T-5: a bare level counts here alone, not in rooms_dropped
        return None
    rho = pick(B.S(4096 * L.lam + 4092, 0), 4)
    gals = []
    for j in range(n_g):
        i = 1 + j
        sigma = (j + rho) % 4
        l0 = B.sc(B.span("span_min", "span_max", B.S(L.b(i), 0)))
        for ln_ in (l0, l0 // 2, l0 // 4):
            if ln_ < 2:
                continue
            size = (ln_, 1) if sigma in (0, 2) else (1, ln_)
            rc, _, m = attach(hub.rc, size, sigma, 0, centred(hub, size, sigma))
            if fit(rc):
                g = B.add_room(L, i, rc, 16, hub, sigma, 0, m)
                g.side, g.l0 = sigma, l0
                gals.append(g)
                break
        else:
            cnt["rooms_dropped"] += 1
    for q in range(n_r):
        i = 1 + n_g + q
        b = L.b(i)
        size = B.size_ord(L, i)
        for tt in range(t["attempts"]):
            if gals:
                p = gals[pick(B.G(b, 8 * tt + 1), len(gals))]
                sigma = (1 if p.side in (0, 2) else 0) + 2 * pick(B.G(b, 8 * tt + 2), 2)
            else:
                p = hub
                sigma = pick(B.G(b, 8 * tt + 2), 4)
            lo, hi = slide_range(p, size, sigma)
            s = lo + pick(B.G(b, 8 * tt + 4), hi - lo + 1)
            rc, _, m = attach(p.rc, size, sigma, 0, s)
            if fit(rc):
                r = B.add_room(L, i, rc, 6, p, sigma, 0, m)
                r.lots = max(1, (size[0] * size[1]) // HOLD_LOT_STEPS)
                break
        else:
            cnt["rooms_dropped"] += 1
    B.loops(L)
    return hub


def build_hold_rich(inp, st, cnt, floored):
    """P6-09d 4 to 8 (H1 to H5) with P6-09 10.1, 10.2, 10.4 and 10.5."""
    t, pl, k = inp.t, st.pl, st.k
    s = st.owner_id
    C, O = pl.C, pl.O
    st.ax, st.ay, st.plan_id, st.part = pl.ax, pl.ay, pl.id, 0
    st.eu, st.ev = C
    st.facing = downhill(inp, (O[0] + C[0], O[1] + C[1]))
    st.road, st.entry, st.hidden = 0, 7, st.kit0["hidden"]
    B = Builder(k, st.style, t, inp.D, st.w, st.kap, cnt, 0)
    st.B = B
    width = 2 * B.sc(1)
    dk = DESCENT_KIND[k["descent"]]
    surf = [p for p in pl.parts if p["kind"] == 2]
    W = surf[0]["pts"] if surf else pl.foot
    m2 = min((p[0] - C[0]) ** 2 + (p[1] - C[1]) ** 2 for p in W)
    a = gate_hall_half(st.style["hall_m"], m2)
    st.a = a
    Lmax = t["quarter_levels_max"]
    P = inp.sett[s]["pop"]
    rough = level_rough(5, k["shape"])
    levels = {}

    def level(idx):
        if idx not in levels:
            levels[idx] = Level(idx, 7 if idx == -1 else 8, 0)
            levels[idx].fam = 5
        return levels[idx]
    L1 = level(-1)
    below = [p for p in pl.parts if p["kind"] == 7 and p["below"]]
    r1 = Room(L1, 0, (0, 0, 0, 0), 1)
    r1.plan_rc = (C[0] - a, C[1] - a, C[0] + a, C[1] + a)
    r1.named = not any(p["use"] == 10 for p in below)
    served = {p["ref"] for p in pl.parts if p["kind"] == 11 and p["use"] == 1}
    halls = [p for p in below if p["seq"] in served]      # T-3: an unserved plot is no group (no room, as built)
    gal = [p for p in pl.parts if p["kind"] == 11 and p["use"] == 3]
    rows_of = {g["seq"]: [x for x in pl.parts if x["kind"] == 12 and x["ref"] == g["seq"]] for g in gal}   # T-2
    # H2: a level for every group
    cells = {kk: set() for kk in range(1, Lmax + 1)}
    cells[1] |= rect_cover(r1.plan_rc)
    took = {}
    groups = [(p, []) for p in sorted(halls, key=lambda p: (hall_class(p["use"]), p["seq"]))] + \
        [(g, rows_of[g["seq"]]) for g in gal]
    for p, rows in groups:
        cov = set()
        for x in [p] + rows:
            cov |= part_cover(x)
        for kk in range(1, Lmax + 1):
            if not (cov & cells[kk]):
                took[p["seq"]] = kk
                cells[kk] |= cov
                if kk > 1:
                    cnt["hold_sunk"] += 1
                break
        else:
            cnt["hold_unroomed"] += 1 + len(rows)     # T-12: its number of parts
    # H1: the rooms of the plan, in the order of 8
    rooms = [r1]
    by_part = {}
    for p in halls:
        if p["seq"] not in took:
            continue
        r = Room(level(-took[p["seq"]]), len(rooms), (0, 0, 0, 0), 4 if p["use"] in (11, 27, 30, 31) else 5)
        r.plan_rc, r.part = bbox(p["pts"]), p["seq"]
        r.named, r.seat = p["use"] == 10, p["use"] in (11, 27, 30, 31)
        rooms.append(r)
        by_part[p["seq"]] = r
    hall_rooms = list(rooms)
    # H3: the great hall
    gi = great_hall_order([((r.plan_rc[2] - r.plan_rc[0]) * (r.plan_rc[3] - r.plan_rc[1]), r.named, i)
                           for i, r in enumerate(hall_rooms)])
    hall_rooms[gi].role = 3
    ent = Link(1, 0, -1, None, r1, [C], 0, width, plan_pts=True)
    r1.tlink = ent
    links = [ent]
    for p in pl.parts:           # 8: the links of halls in tunnel seq order
        if p["kind"] == 11 and p["use"] in (1, 2):
            b = by_part.get(p["ref"])
            if b is None:
                continue
            lv = b.level.index
            if p["use"] == 2:
                ln = Link(7, lv, lv, b, b, [], 0, p["width"], p["seq"])
            elif lv == -1:
                ln = Link(7, -1, -1, r1, b, [], 0, p["width"], p["seq"])
            else:                # a sunk hall: T-6, the width of a descent link, as a gallery's
                ln = Link(dk if lv == -2 else 5, -1, lv, r1, b, [centroid(pl.part(p["ref"])["pts"])], 0, width, p["seq"],
                          plan_pts=True)
            links.append(ln)
            if p["use"] == 1 and b.tlink is None:
                b.tlink, b.up = ln, r1
    for g in gal:
        if g["seq"] not in took:
            continue
        lv = -took[g["seq"]]
        r = Room(level(lv), len(rooms), (0, 0, 0, 0), 16)
        r.plan_rc, r.part = bbox(g["pts"]), g["seq"]
        rooms.append(r)
        if lv == -1:
            ln = Link(7, -1, -1, r1, r, [], 0, g["width"], g["seq"])
        else:
            ln = Link(dk if lv == -2 else 5, -1, lv, r1, r, [g["pts"][0]], 0, width, plan_pts=True)
        r.tlink, r.up = ln, r1
        links.append(ln)
        for x in rows_of[g["seq"]]:
            rr = Room(level(lv), len(rooms), (0, 0, 0, 0), 6)
            rr.plan_rc, rr.part, rr.lots = bbox(x["pts"]), x["seq"], x["use"]
            rooms.append(rr)
            ln = Link(7, lv, lv, r, rr, [], 0, x["width"], x["seq"])     # T-6: the row part's width
            rr.tlink, rr.up = ln, r
            links.append(ln)
    plan_rooms = list(rooms)
    # H4: the added levels
    qp = hold_levels_pop(t, P)
    if floored and qp < min(2, Lmax):
        qp = min(2, Lmax)
        cnt["hold_floored"] = 1
    Q = max([qp] + list(took.values()))
    st.q, st.qp = Q, qp
    n_r, n_g = hold_room_counts(t, P)
    st.n_r, st.n_g = n_r, n_g
    deepest_hub = None
    for kk in range(2, qp + 1):
        L = level(-kk)
        L.rough = rough
        hub = lay_added(B, L, a, cells[kk], st, n_r, n_g, cnt)
        if hub is None:
            continue
        src = deepest_hub if deepest_hub is not None else r1
        ln = Link(dk if src.level.index + kk == 1 else 5, src.level.index, -kk, src, hub, [hub.middle()], 0, width)
        hub.tlink, hub.up = ln, src
        links.append(ln)
        for r in L.rooms:
            rooms.append(r)
            if r is not hub:
                links.append(r.tlink)
        links += L.loops
        deepest_hub = hub
    for kk in range(1, Q + 1):
        level(-kk)
    for idx, L in levels.items():      # a level's rooms: its plan rooms, then its added rooms
        L.rooms = [r for r in plan_rooms if r.level is L] + L.rooms
    # 10.5 the deep warren, below the quarter levels
    depth = max([d for _, d in inp.warren.get(s, [])] + [0])
    sealed = bool(inp.wseal.get(s))

    def ore_at(a_, b_):
        X, Y = st.to_map((a_, b_))
        return inp.ore(X, Y)
    prev_room, at = (deepest_hub if deepest_hub is not None else r1), (0, 0)
    prev_idx = prev_room.level.index
    delv = []
    for kk in range(1, depth + 1):
        idx = -max(Q, 1) - kk
        ev = [e for e, d in sorted(inp.warren.get(s, [])) if d >= kk]
        L = Level(idx, 9, 0, ev[0] if ev else 0)
        L.rough = rough
        sps = []
        if sealed and kk == depth:
            sps = [dict(role=10, size="main", rule="end", far=(7, "main"), lock=2, gate=0)]
        got = lay_mine(B, L, at, sps, ore_at)
        for sp, (g, f) in zip(sps, got):
            st.site_rooms[0] = dict(gate=g, horror=f, inh=f)
        if kk == 1:      # T-18: the link at C leaves the level of its room a
            ln = Link(dk if prev_idx - idx == 1 else 5, prev_idx, idx, prev_room, L.entry, [C], 0, width, plan_pts=True)
        else:
            ln = Link(dk if prev_idx - idx == 1 else 5, prev_idx, idx, prev_room, L.entry, [at], 0, width)
        L.entry.tlink, L.entry.up = ln, prev_room
        L.in_link = ln
        prev_room, at, prev_idx = L.station, L.station.middle(), idx
        delv.append(L)
        levels[idx] = L
    for L in delv:
        links.append(L.in_link)
        for r in L.rooms:
            rooms.append(r)
            if r.tlink is not None and r.tlink.kind in (2, 3) and r.tlink.a is not None and r.tlink.a.level is L:
                links.append(r.tlink)
        links += L.loops
    for i, r in enumerate(rooms):
        r.seq = i + 1
    for i, ln in enumerate(links):
        ln.seq = i + 1
    st.rooms, st.links = rooms, links
    st.levels = [levels[i] for i in sorted(levels, reverse=True)]
    st.delv = delv


# --- 15: the five report lines of v19 ----------------------------------------------------------------------------------------
def hold_report_lines(res):
    """After child_mines; from the stored rows and the plan parts' kinds (res["part_kind"]: (structure, seq) -> kind).
    T-9: an added room is a room with part 0 other than room 1 on a hall or quarter level (level kinds 7 and 8)."""
    if not V060:
        return []
    J = lambda xs: "/".join(str(x) for x in xs)  # noqa: E731
    meta = res["meta"]
    holds = {r[0] for r in res["structure"] if r[1] == 13}
    lk = {(x[0], x[1]): x[2] for x in res["structure_level"]}
    rm = [r for r in res["structure_room"] if r[0] in holds]
    pk = res.get("part_kind", {})
    plan = [r for r in rm if r[10] > 0]
    added = [r for r in rm if r[10] == 0 and r[1] != 1 and lk[(r[0], r[2])] in (7, 8)]
    used = [x for x in res["structure_level"] if x[0] in holds and x[2] in (7, 8)]
    per = {}
    for r in rm:
        per[(r[0], r[2])] = per.get((r[0], r[2]), 0) + 1
    rc = sorted(sum(1 for r in rm if r[0] == h and r[3] != 15) for h in holds)
    return ["hold_rooms = " + J([len(plan), sum(1 for r in plan if pk.get((r[0], r[10])) == 12),
                                 sum(1 for r in added if r[3] == 5), sum(1 for r in added if r[3] == 16),
                                 sum(1 for r in added if r[3] == 6)]),
            "hold_levels = " + J([len(used), sum(1 for x in used if per.get((x[0], x[1]), 0) >= 5),
                                  meta["structures.hold_bare"]]),
            "hold_fit = " + J(meta["structures." + c] for c in ("hold_sunk", "hold_unroomed", "hold_floored")),
            "hold_rooms_p50 = " + J([lower_median(rc), rc[0] if rc else 0, rc[-1] if rc else 0]),
            "hold_wear = " + J([sum(1 for r in plan if r[4] == 1), sum(1 for r in added if r[4] == 2)])]


def hold_report_lines_all(res):
    """The hold lines of the [structures] block: five at r2, nine at r3."""
    L = hold_report_lines(res)
    return hold_report_lines_r3(res, L) if (R3 and L) else L


# --- 17: the invariants of a hold by an independent scan of the rows ---------------------------------------------------------
def hold_room_groups(rm, lk, kind_of):
    """13 ST6: the group of each plan room of a hold: a gallery, and the rows joined to it by kind-7 links."""
    grp = {}
    for r in rm:
        if r[10] > 0 and kind_of(r[10]) == 11:
            grp[r[1]] = r[1]
    for x in lk:
        if x[2] == 7 and x[6] != x[7] and x[6] in grp and grp[x[6]] == x[6]:
            grp.setdefault(x[7], x[6])
    return grp


def hold_overlaps(parts, rm, lk):
    """The pairs (a, b), a < b, of rooms of one level of a hold whose covers share a cell, the exemption of ST6 apart."""
    kind_of = lambda seq: parts[seq - 1]["kind"] if 1 <= seq <= len(parts) else 0  # noqa: E731
    grp = hold_room_groups(rm, lk, kind_of)
    cov = {}
    for r in rm:
        cov[r[1]] = rect_cover(r[5:9]) if r[10] == 0 or not 1 <= r[10] <= len(parts) else part_cover(parts[r[10] - 1])
    out = []
    for i, x in enumerate(rm):
        for y in rm[i + 1:]:
            if x[2] != y[2] or (x[1] in grp and y[1] in grp and grp[x[1]] == grp[y[1]]):
                continue
            if cov[x[1]] & cov[y[1]]:
                out.append((x[1], y[1]))
    return sorted(out)


def hold_invariants(inp, res):
    """Problems of P6-09d 17 invariants 2 to 7 (with hold_rich 1) and 6's hold_wear 0 clause, on the rows."""
    P = []
    t = inp.t
    rich = t.get("hold_rich", 0) == 1
    lkind = {(x[0], x[1]): x[2] for x in res["structure_level"]}
    for s in res["structure"]:
        if s[1] != 13:
            continue
        sid = s[0]
        parts = inp.plan[s[4]].parts
        rm = [r for r in res["structure_room"] if r[0] == sid]
        lk = [x for x in res["structure_link"] if x[0] == sid]
        plan = [r for r in rm if r[10] > 0]
        wear2 = R3 and rich and t.get("hold_wear", 0) == 2
        for r in plan:
            if r[4] == 2 and not (wear2 and r[3] in (6, 16) and s[20] >= 2):
                P.append("d6: x%d plan room %d is collapsed" % (sid, r[1]))
            if r[4] != 0 and (t.get("hold_wear", 0) == 0 or s[20] < 2):
                P.append("d6: x%d plan room %d is not intact" % (sid, r[1]))
        if len({r[10] for r in plan}) != len(plan):
            P.append("d7: x%d a plan part gives two rooms" % sid)
        if not rich:
            continue
        for a_, b_ in hold_overlaps(parts, rm, lk):
            P.append("d2: x%d rooms %d and %d overlap" % (sid, a_, b_))
        great = [r for r in rm if r[3] == 3]
        halls = [r for r in rm if r[1] == 1 or (r[10] > 0 and parts[r[10] - 1]["kind"] == 7)]
        area = lambda r: (r[7] - r[5]) * (r[8] - r[6])  # noqa: E731
        if len(great) != 1 or great[0] not in halls or any(area(h) > area(great[0]) for h in halls):
            P.append("d3: x%d great hall" % sid)
        rows = [r for r in plan if parts[r[10] - 1]["kind"] == 12]
        gseqs = {r[10] for r in plan if parts[r[10] - 1]["kind"] == 11}
        if any(parts[r[10] - 1]["ref"] not in gseqs for r in rows):
            P.append("d4: x%d a lot row without its gallery's room" % sid)
        want = sum(p["use"] for p in parts if p["kind"] == 12 and p["ref"] in gseqs)
        if sum(r[11] for r in plan) != want or any(r[11] != parts[r[10] - 1]["use"] for r in rows):
            P.append("d4: x%d dwellings of plan rooms %d against %d" % (sid, sum(r[11] for r in plan), want))
        byseq = {r[1]: r for r in rm}
        for lv in sorted({r[2] for r in rm}):
            if lkind[(sid, lv)] != 8:
                continue
            add = [r for r in rm if r[2] == lv and r[10] == 0]
            if not add:
                continue
            hubs = [r for r in add if r[3] == 5]
            gals = [r for r in add if r[3] == 16]
            qs = [r for r in add if r[3] == 6]
            vaults = []
            if R3:       # 17 (r3), 5 amended: at most 12 legs and one strongroom; a chamber is a cellar level's quarter room
                vaults = [r for r in add if r[3] == 8]
                ch = [r for r in add if r[3] == 2]
                bad5 = len(hubs) != 1 or len(gals) > 12 or len(qs) > t["hold_rooms_max"] or len(vaults) > 1 or \
                    len(ch) > t["hold_cellar_rooms"] or (qs and ch) or len(add) != 1 + len(gals) + len(qs) + len(ch) + len(vaults)
                qs = qs + ch
            else:
                bad5 = len(hubs) != 1 or len(gals) > 4 or len(qs) > t["hold_rooms_max"] or len(add) != 1 + len(gals) + len(qs)
            if bad5:
                P.append("d5: x%d level %d: %d hubs, %d galleries, %d quarter rooms" % (sid, lv, len(hubs), len(gals), len(qs)))
                continue
            a = (byseq[1][7] - byseq[1][5]) // 2
            if (hubs[0][7] - hubs[0][5]) > 2 * a or (hubs[0][8] - hubs[0][6]) > 2 * a:
                P.append("d3: x%d hub %d is larger than room 1" % (sid, hubs[0][1]))
            for r in gals + qs + vaults:
                door = [x for x in lk if x[2] == 2 and x[7] == r[1] and x[4] == lv and x[5] == lv]
                src = byseq.get(door[0][6]) if door else None
                ok = src is not None and src[2] == lv and src[10] == 0 and \
                    (src[3] == 5 if (r[3] == 16 and not R3) else src[3] in (5, 16)) and src[1] < r[1]
                if not ok:
                    P.append("d5: x%d room %d opens off no gallery or hub" % (sid, r[1]))
                if r[3] == 6 and r[11] < 1:
                    P.append("d4: x%d added quarter room %d has no dwelling" % (sid, r[1]))
            down = [x for x in lk if x[2] in (4, 5, 6) and x[7] == hubs[0][1]]
            if len(down) != 1 or byseq[down[0][6]][2] <= lv or (down[0][2] == 5) != (byseq[down[0][6]][2] - lv != 1 or s[23] == 2):
                P.append("d5: x%d hub %d has a bad way down" % (sid, hubs[0][1]))
    return P


# --- 19: unit vectors --------------------------------------------------------------------------------------------------------
def _cells_text(cs):
    return " ".join("%d,%d" % c for c in sorted(cs, key=lambda c: (c[1], c[0]))) or "-"


COVER_CASES = (
    ("rect", "rect", (-2, 3, 1, 5)),
    ("square_plot", "poly", ((0, 0), (4, 0), (4, 4), (0, 4))),
    ("rotated_plot_edge_centres", "poly", ((0, 3), (3, 0), (6, 3), (3, 6))),     # centres on its four slanted edges
    ("triangle_edge_centres", "poly", ((0, 0), (5, 0), (0, 5))),
    ("sliver_empty", "poly", ((0, 0), (9, 0), (9, 0), (0, 0))),
    ("line_empty", "poly", ((0, 0), (7, 3))),
    ("gallery_axis_w2", "gallery", ((0, 0), (6, 0), 2)),
    ("gallery_axis_w3", "gallery", ((0, 0), (6, 0), 3)),
    ("gallery_axis_y_w3", "gallery", ((2, -1), (2, 4), 3)),
    ("gallery_45_w2", "gallery", ((0, 0), (5, 5), 2)),
    ("gallery_45_w3", "gallery", ((0, 0), (5, 5), 3)),
    ("gallery_exact_wd", "gallery", ((0, 0), (0, 8), 5)),       # centres at 2x + 1 = +-5: distance exactly wd, not covered
    ("gallery_zero_length_w3", "gallery", ((4, 4), (4, 4), 3)),
    ("gallery_zero_length_w1", "gallery", ((4, 4), (4, 4), 1)),
    ("gallery_w0_empty", "gallery", ((0, 0), (6, 0), 0)),
    ("gallery_skew_w4", "gallery", ((-3, 1), (4, 3), 4)))


def cover_case(kind, arg):
    if kind == "rect":
        return rect_cover(arg)
    if kind == "poly":
        return poly_cover(list(arg))
    return gallery_cover(arg[0], arg[1], arg[2])


def holds_vectors():
    L = []
    for name, kind, arg in COVER_CASES:
        flat = arg if kind == "rect" else ([v for p in arg for v in p] if kind == "poly" else list(arg[0]) + list(arg[1]) + [arg[2]])
        cs = cover_case(kind, arg)
        L.append("cover %s %s %s : %d %s" % (name, kind, " ".join(map(str, flat)), len(cs), _cells_text(cs)))
    t = dict(ABSENT_060, quarter_levels_max=3, quarter_pop_2=1000, quarter_pop_3=3000)
    for pop in (0, 999, 1000, 2999, 3000, 4959, 6000, 1000000):
        nr, ng = hold_room_counts(t, pop)
        L.append("hold_rooms pop %d people 1000 min 4 max 10 : %d %d levels %d" % (pop, nr, ng, hold_levels_pop(t, pop)))
    for mn, mx, people in ((0, 0, 1000), (0, 16, 1), (16, 16, 1000), (1, 1, 1000), (0, 3, 500), (2, 12, 250)):
        tt = dict(t, hold_rooms_min=mn, hold_rooms_max=mx, hold_room_people=people)
        for pop in (0, 999, 1000, 6000, 1000000):
            nr, ng = hold_room_counts(tt, pop)
            L.append("hold_rooms pop %d people %d min %d max %d : %d %d" % (pop, people, mn, mx, nr, ng))
    for lm in (1, 2, 3):
        for pop in (0, 999, 1000, 2999, 3000):
            L.append("hold_levels pop %d levels_max %d : %d" % (pop, lm, hold_levels_pop(dict(t, quarter_levels_max=lm), pop)))
    for a in (2, 10, 14, 32):
        for pm in (250, 600, 1000):
            L.append("hub_half a %d permille %d : %d" % (a, pm, hub_half(a, pm)))
    for search in (0, 1, 2):
        L.append("hub_candidates search %d : %s" % (search, " ".join("%d,%d" % c for c in hub_candidates(search))))
    for name, halls in (("largest_wins", ((100, 1, 1), (400, 0, 2), (144, 0, 3))),
                        ("equal_named_first", ((196, 0, 1), (196, 1, 3), (196, 0, 2))),
                        ("equal_unnamed_seq", ((196, 0, 4), (196, 0, 2), (100, 1, 1))),
                        ("room1_named_tie", ((784, 1, 1), (784, 0, 2))),
                        ("room1_unnamed_tie", ((784, 0, 1), (784, 1, 5), (784, 1, 3))),
                        ("alone", ((16, 1, 1),))):
        L.append("great_hall %s halls %s : %d" % (name, " ".join("%d:%d:%d" % h for h in halls), great_hall_order(list(halls))))
    for use in (10, 11, 27, 30, 31, 12, 20, 28):
        L.append("hall_class use %d : %d" % (use, hall_class(use)))
    for wf, wr in ((1, 1), (2, 2), (2, 3), (3, 3), (4, 5), (5, 5), (1, 3)):
        L.append("lots steps %d %d : %d" % (wf, wr, max(1, (wf * wr) // HOLD_LOT_STEPS)))
    for seed in (0, 42):       # 11: the keys of a quarter level (w = 101), in the form of the P6-09 `vector draw` lines
        D = Draws(seed)
        for kap, k_ in ((1, 2), (12, 3)):
            lam = LAMBDA_OFF - k_
            u = D.S(101, kap, 4096 * lam + 4092, 0)     # 7.4: the turn of the gallery sides
            L.append("draw shape seed %d w 101 kappa %d b %d k 0 : %d pick4 %d pick17 %d" % (
                seed, kap, 4096 * lam + 4092, u, pick(u, 4), pick(u, 17)))
            for i in (1, 5):
                for sub in (0, 1, 2, 4, 9, 10, 12):     # 7.4, 7.5: the length of gallery i, and the draws of attempts 0 and 1
                    u = D.G(101, kap, 4096 * lam + i, sub)
                    L.append("draw grow seed %d w 101 kappa %d b %d k %d : %d pick2 %d pick4 %d" % (
                        seed, kap, 4096 * lam + i, sub, u, pick(u, 2), pick(u, 4)))
    return L


# --- 19: hand grids of P6-09d (worldgen/tests/data/holds/grids.txt; the line format of the P6-09 grids) ---------------------
HOLDS_FIXTURES = ("holds-off", "holds-nowear", "holds-tight", "holds-r2")


def _hold(sid, race, pop, parts, cell=(12, 12), founded=2000, ruined=None, ending=0, E=6000):
    """A below settlement with plan `sid` centred on its anchor cell; parts: (kind, use, width, ref, below, pts), seq 2.."""
    L = ["settlement %d %d %d %d %s %d %d %d" % (sid, cell[0], cell[1], founded, "-" if ruined is None else ruined, ending,
                                              pop, E if ruined is None else ruined - 1),
         "plan %d %d %d 0 0" % (sid, sid, race), _part(sid, 1, 1, 0, 0, 0, 0, _ring((0, 0), 60))]
    for i, p in enumerate(parts):
        L.append(_part(sid, i + 2, *p))
    return L


def _bars(i, o):
    """Four plots around a square hole of half side i, out to o: north, south, west, east."""
    return ([(-o, -o), (o, -o), (o, -i), (-o, -i)], [(-o, i), (o, i), (o, o), (-o, o)],
            [(-o, -i), (-i, -i), (-i, i), (-o, i)], [(i, -i), (o, -i), (o, i), (i, i)])


def holds_grid_defs():
    def base(seed=7, extra=(), floor=False):
        """T-20: a grid with one hold would always be the floor hold (7.1), so every grid but the floor grids sets
        hold_floor 0; spec 19's "a warren of 400 people (rows as rooms, one level)" needs it."""
        L = ["seed %d" % seed, "end_year 6000", "map 24", "decay_years 300 1000 2500"]
        L += ["race %d %s %d %d %d %d" % r for r in GRID_RACES]
        L += ["civ %d %d" % (i, i) for i in range(1, 7)]
        L = L + list(extra) + ([] if floor else ["tuning hold_floor 0"])
        return L + (r3_off_lines(L) if R3 else [])    # r3: the r2 grids keep r2's rules, so their rows do not move
    # a goblin warren: a seat hall, two galleries with three lot rows (18 dwellings); room 1 is 20 m square
    warren = [(7, 11, 0, 0, 1, _sq(26, 0, 6)), (11, 1, 2, 2, 0, [(0, 0), (26, 0)]),
              (11, 3, 2, 0, 0, [(0, -12), (0, -44)]), (12, 6, 0, 4, 0, [(1, -40), (7, -40), (7, -14), (1, -14)]),
              (12, 5, 0, 4, 0, [(-7, -40), (-1, -40), (-1, -14), (-7, -14)]),
              (11, 3, 2, 0, 0, [(-12, 0), (-44, 0)]), (12, 7, 0, 7, 0, [(-40, 1), (-14, 1), (-14, 7), (-40, 7)])]
    # a dwarven hold: a below square, a seat hall, two galleries with three lot rows (20 dwellings); room 1 is 28 m square
    dwarf = [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 11, 0, 0, 1, _sq(0, 32, 7)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]),
             (11, 1, 3, 3, 0, [(0, 0), (0, 32)]), (11, 3, 3, 0, 0, [(0, -18), (0, -50)]),
             (12, 6, 0, 6, 0, [(2, -48), (9, -48), (9, -20), (2, -20)]),
             (12, 6, 0, 6, 0, [(-9, -48), (-2, -48), (-2, -20), (-9, -20)]),
             (11, 3, 3, 0, 0, [(-18, 0), (-50, 0)]), (12, 8, 0, 9, 0, [(-48, 2), (-20, 2), (-20, 9), (-48, 9)])]
    G = {}
    G["warren_400"] = base(extra=_hold(1, 2, 400, warren))            # rows as rooms, one level
    G["warren_1000"] = base(extra=_hold(1, 2, 1000, warren))          # a hub, 2 galleries, 5 rooms on level -2
    G["warren_4959"] = base(extra=_hold(1, 2, 4959, warren))          # three levels: 3 galleries and 8 rooms on each added one
    G["gallery_crosses_hall"] = base(extra=_hold(1, 3, 800, [
        (7, 11, 0, 0, 1, _sq(30, 0, 8)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 3, 3, 0, 0, [(30, -30), (30, 30)]),
        (12, 4, 0, 4, 0, [(32, -28), (38, -28), (38, -12), (32, -12)]),
        (12, 3, 0, 4, 0, [(32, 12), (38, 12), (38, 28), (32, 28)])]))
    G["halls_stacked"] = base(extra=_hold(1, 3, 800, [
        (7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 20, 0, 0, 1, _sq(34, 4, 6)), (7, 11, 0, 0, 1, _sq(-30, 0, 7)),
        (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (34, 4)]), (11, 1, 3, 4, 0, [(0, 0), (-30, 0)]),
        (11, 2, 3, 3, 0, [(30, 0), (34, 4)])]))
    G["square_under_gate"] = base(extra=_hold(1, 3, 1500, [
        (7, 10, 0, 0, 1, _sq(6, 0, 10)), (11, 1, 3, 2, 0, [(0, 0), (6, 0)]), (11, 3, 3, 0, 0, [(0, -16), (0, -46)]),
        (12, 4, 0, 4, 0, [(2, -44), (8, -44), (8, -18), (2, -18)])]))
    head = [(7, 11, 0, 0, 1, _sq(30, 0, 8)), (7, 28, 0, 1, 1, _sq(34, 4, 6)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]),
            (11, 1, 3, 3, 0, [(0, 0), (34, 4)])]
    mine = ["site 1 3 14 12 1 3 4000 - 0 171", "dungeon 1 0 0 0 0 2", "deepened 901 1 1"]
    G["unroomed_levels_max_1"] = base(extra=_hold(1, 3, 800, head) + mine + ["tuning quarter_levels_max 1"])
    G["mine_head_sunk"] = base(extra=_hold(1, 3, 800, head) + mine)
    G["seat_larger_than_square"] = base(extra=_hold(1, 3, 800, [
        (7, 10, 0, 0, 1, _sq(30, 0, 5)), (7, 11, 0, 0, 1, _sq(-34, 0, 16)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]),
        (11, 1, 3, 3, 0, [(0, 0), (-34, 0)])]) + ["site 1 1 12 12 1 0 5600 - 0 172", "dungeon 1 1 7 2 61 1", "prize 61 1 2 7"])
    G["hub_no_place"] = base(extra=_hold(1, 3, 3000, [
        (7, 10, 0, 0, 1, _sq(0, 0, 10)), (11, 1, 3, 2, 0, [(0, 0), (4, 0)])]) + ["tuning hold_hub_search 0"])
    a_, b_ = _bars(22, 40), _bars(22, 40)
    G["gallery_quarter_length"] = base(extra=_hold(1, 3, 1500, [
        (7, u, 0, 0, 1, p) for u, p in zip((10, 11, 27, 30), a_)] + [(7, u, 0, 0, 1, p) for u, p in zip((20, 21, 22, 23), b_)] + [
        (11, 1, 3, 2 + i, 0, [(0, 0), (0, 1)]) for i in range(8)]))
    G["level_rooms_drop"] = base(extra=_hold(1, 3, 1500, [
        (7, u, 0, 0, 1, p) for u, p in zip((20, 21, 22, 23), _bars(10, 40))] + [
        (11, 1, 3, 2 + i, 0, [(0, 0), (0, 1)]) for i in range(4)]))
    G["warren_delving_2"] = base(extra=_hold(1, 2, 1200, warren) + ["delved 800 1 1", "delved 820 1 2"])
    ruin = ["site 1 15 12 12 1 3 3000 - 0 181", "dungeon 1 0 0 6 91 1", "prize 91 1 4 0"]
    G["fallen_hold_decay4"] = base(extra=_hold(1, 3, 3500, dwarf, founded=1000, ruined=3000, ending=1) + ruin)
    G["fallen_hold_nowear"] = base(extra=_hold(1, 3, 3500, dwarf, founded=1000, ruined=3000, ending=1) + ruin + [
        "tuning hold_wear 0"])
    three = _hold(1, 2, 300, warren, cell=(6, 6)) + _hold(2, 2, 700, warren) + _hold(3, 2, 500, warren, cell=(18, 18))
    G["warren_400_floored"] = base(extra=_hold(1, 2, 400, warren), floor=True)   # the world's only hold: a second level
    G["floor_three_holds"] = base(extra=three, floor=True)                         # the largest of three under 1,000 gets a second level
    G["floor_off"] = base(extra=three)
    G["floor_ruined_larger"] = base(extra=_hold(1, 2, 900, warren, cell=(6, 6), ruined=5000, ending=3) +
                                    _hold(2, 2, 300, warren), floor=True)          # a standing hold comes before a larger ruin
    G["no_gallery_hold"] = base(extra=_hold(1, 3, 400, [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)])]))
    G["rooms_zero"] = base(extra=_hold(1, 2, 1500, warren) + ["tuning hold_rooms_min 0", "tuning hold_rooms_max 0"])
    G["dwarf_3500"] = base(extra=_hold(1, 3, 3500, dwarf))
    old = grid_defs()["mountain_hold"]
    G["rich_0_mountain_hold"] = list(old)                              # hold_rich 0: the rows of the P6-09 grid mountain_hold
    G["mountain_hold_rich"] = [ln for ln in old if not ln.startswith("tuning hold_")] + ["tuning hold_floor 0"]
    if R3:
        G["mountain_hold_rich"] += r3_off_lines([])
        for name, lines in r3_grid_defs().items():
            G[name] = lines
            G[name + "_r2"] = r3_twin(lines)
    if R4:
        for name, lines in r4_grid_defs().items():
            G[name] = lines
            G[name + "_r3"] = r4_twin(lines)
        r3g = r3_grid_defs()
        for name in R3_MOVED:      # the r3 grids that move under the r4 tuning: their r3 rows stay, under the name <name>_r3
            G[name + "_r3"] = r4_twin(r3g[name])
    return G


def holds_grids_text():
    L = ["# P6-09d hand grids (docs/specs/p6-09d-richer-holds.md 19), written by",
         "# worldgen/tests/reference/p6_09_structures_reference.py holds-grids. One block per grid, `grid <name>` to `end`;",
         "# the lines are those of worldgen/tests/data/structures/grids.txt (see its header). Kits, styles and tuning are",
         "# the shipped ones of generator 0.60.0 (hold_rich 1, hold_floor 1, hold_wear 1) unless a line changes them."]
    if R3:
        L[-1] = "# the shipped ones of generator 0.60.0 at r3 (hold_rich 1, hold_floor 1, hold_wear 2, hold_forms 1, hold_cellars 1,"
        L += ["# hold_sink_levels 5, hold_items 1) unless a line changes them. The 24 r2 grids switch the r3 rules off, so their",
              "# rows are r2's; every grid r3_<name> is followed by its twin r3_<name>_r2 with r2's rules (hash lines only in",
              "# the golden). New lines (9.2): kept_book <spellbook id> <settlement> (a copy with site 0);",
              "# kept_chronicle <chronicle id> <settlement> <site> (site 0, or a site of the settlement)."]
    if R4:
        L += ["# r4 (spec 19.2): the shipped tuning is r4's (hold_join_chain 1, hold_den_deep_min 2, hold_row_deep_max 7); the",
              "# r3 grids run under it. Every grid r4_<name> is followed by its twin r4_<name>_r3 with r3's rules (hold_join_chain",
              "# 0, hold_den_deep_min 1, hold_row_deep_max 6; hash lines only in the golden). Last come the twins r3_<name>_r3",
              "# of the fourteen r3 grids that move under the r4 tuning: their rows are the r3 golden's rows of r3_<name>."]
    for name, lines in holds_grid_defs().items():
        L += ["grid " + name] + lines + ["end"]
    return "\n".join(L) + "\n"


def _hold_view(res, sid=1):
    """Rows of structure sid as dicts, for the checks below."""
    rm = [r for r in res["structure_room"] if r[0] == sid]
    lk = [x for x in res["structure_link"] if x[0] == sid]
    lv = [x for x in res["structure_level"] if x[0] == sid]
    return rm, lk, lv


def holds_selfcheck():
    """What spec 19 says of each hand grid, asserted on the reference's rows (the C++ unit file asserts the same by hand)."""
    assert [f[0] for f in FIELDS[FIELDS_059:]] == list(ABSENT_060) and len(COUNTERS) == 15
    t = shipped_tuning()
    assert (t["hold_rich"], t["hold_floor"], t["hold_wear"]) == (1, 1, 1)
    assert structures_order(dict(t, hold_rooms_min=11))[-1] == "structures: hold_rooms_min is above hold_rooms_max"
    assert [hold_room_counts(t, p) for p in (999, 1000, 2000, 3000, 4959, 6000)] == [(4, 2), (5, 2), (6, 2), (7, 3), (8, 3), (10, 4)]
    G = parse_grids(holds_grids_text())
    R = {}
    for name, inp in G.items():
        res = derive(inp)
        bad = invariants(inp, res)
        assert not bad, (name, bad[:3])
        res2 = derive(parse_grids(holds_grids_text())[name])
        assert all(res[tn] == res2[tn] for tn in NEW_TABLES), name
        R[name] = res
    m = lambda n, c: R[n]["meta"]["structures." + c]  # noqa: E731
    role = lambda rm: [r[3] for r in rm]  # noqa: E731
    # a warren of 400: one level; room 1, the seat hall, two galleries and three rows; 18 dwellings
    rm, lk, lv = _hold_view(R["warren_400"])
    assert [x[1:3] for x in lv] == [(-1, 7)] and role(rm) == [3, 4, 16, 6, 6, 16, 6], role(rm)
    assert [r[11] for r in rm] == [0, 0, 0, 6, 5, 0, 7] and [r[10] for r in rm] == [0, 2, 4, 5, 6, 7, 8]
    assert [(x[2], x[6], x[7], x[11]) for x in lk] == [(1, 0, 1, 0), (7, 1, 2, 3), (7, 1, 3, 4), (7, 3, 4, 5), (7, 3, 5, 6),
                                                        (7, 1, 6, 7), (7, 6, 7, 8)]
    # 1,000: a second level with a hub, two galleries and five quarter rooms tried
    rm, lk, lv = _hold_view(R["warren_1000"])
    add = [r for r in rm if r[2] == -2]
    assert [x[1:3] for x in lv] == [(-2, 8), (-1, 7)] and add[0][3] == 5 and all(r[10] == 0 for r in add)
    assert sum(1 for r in add if r[3] == 16) + sum(1 for r in add if r[3] == 6) + m("warren_1000", "rooms_dropped") == 7
    assert add[0][5:9] == (-6, -6, 6, 6), add[0]       # hs = max(1, 10 * 600 div 2000) = 3 steps under the gate hall
    hub_link = [x for x in lk if x[7] == add[0][1]][0]
    assert (hub_link[2], hub_link[4], hub_link[5], hub_link[6]) == (5, -1, -2, 1) and decode_points(hub_link[12]) == [(0, 0)]
    assert all(r[12] for r in add) and not any(r[12] for r in rm if r[10] > 0 or r[1] == 1)     # outlines in a warren
    # 4,959: three levels, 1 + 3 + 8 tried on each added level
    rm, lk, lv = _hold_view(R["warren_4959"])
    assert [x[1] for x in lv] == [-3, -2, -1]
    for k_ in (-2, -3):
        add = [r for r in rm if r[2] == k_]
        assert add[0][3] == 5 and sum(1 for r in add if r[3] == 16) <= 3 and sum(1 for r in add if r[3] == 6) <= 8
    hubs = [r for r in rm if r[3] == 5 and r[10] == 0 and r[2] < -1]
    l3 = [x for x in lk if x[7] == hubs[1][1]][0]
    assert (l3[2], l3[4], l3[5], l3[6]) == (5, -2, -3, hubs[0][1])      # hub to hub; a goblin's descent is a shaft
    # a gallery whose band crosses a hall sinks with its rows
    rm, lk, lv = _hold_view(R["gallery_crosses_hall"])
    assert [(r[10], r[2], r[3]) for r in rm] == [(0, -1, 3), (2, -1, 4), (4, -2, 16), (5, -2, 6), (6, -2, 6)]
    assert m("gallery_crosses_hall", "hold_sunk") == 1 and [x[1:3] for x in lv] == [(-2, 8), (-1, 7)]
    g = [x for x in lk if x[7] == 3][0]
    assert (g[2], g[4], g[5], g[6], g[11]) == (4, -1, -2, 1, 0) and decode_points(g[12]) == [(30, -30)]
    assert [(x[2], x[4], x[5], x[6], x[7], x[11]) for x in lk[3:]] == [(7, -2, -2, 3, 4, 5), (7, -2, -2, 3, 5, 6)]
    # two halls one over another: the later class sinks; its hall tunnel is a stair from room 1, its loop stays a tunnel
    rm, lk, lv = _hold_view(R["halls_stacked"])
    assert [(r[10], r[2], r[3]) for r in rm] == [(0, -1, 3), (2, -1, 5), (3, -2, 5), (4, -1, 4)]
    assert [(x[2], x[4], x[5], x[6], x[7], x[11]) for x in lk] == [
        (1, 0, -1, 0, 1, 0), (7, -1, -1, 1, 2, 5), (4, -1, -2, 1, 3, 6), (7, -1, -1, 1, 4, 7), (7, -2, -2, 3, 3, 8)]
    assert decode_points(lk[2][12]) == [(34, 4)] and m("halls_stacked", "hold_sunk") == 1
    # a below square under room 1 sinks; the hub of level -2 moves off centre
    rm, lk, lv = _hold_view(R["square_under_gate"])
    assert (rm[1][10], rm[1][2], rm[1][3]) == (2, -2, 5) and rm[0][3] == 3
    hub = [r for r in rm if r[2] == -2 and r[10] == 0][0]
    assert hub[3] == 5 and hub[5:9] != (-8, -8, 8, 8) and not (rect_cover(hub[5:9]) & poly_cover(_sq(6, 0, 10)))
    # no free level at quarter_levels_max 1: unroomed, and the mine head gives parent_room 1
    res = R["unroomed_levels_max_1"]
    rm, lk, lv = _hold_view(res)
    assert [(r[10], r[2]) for r in rm] == [(0, -1), (2, -1)] and m("unroomed_levels_max_1", "hold_unroomed") == 1
    assert [x[6] for x in res["structure"] if x[5] == 1] == [1] and len(lk) == 2
    res = R["mine_head_sunk"]
    rm, lk, lv = _hold_view(res)
    assert [(r[10], r[2]) for r in rm] == [(0, -1), (2, -1), (3, -2)] and [x[6] for x in res["structure"] if x[5] == 1] == [3]
    assert min(x[1] for x in res["structure_level"] if x[0] == 2) == -4      # the child's two levels hang below level -2
    # a seat hall larger than the below square: roles 3 and 5, and the gate hall 1
    res = R["seat_larger_than_square"]
    rm, lk, lv = _hold_view(res)
    assert [(r[10], r[3]) for r in rm] == [(0, 1), (2, 5), (3, 3)]
    assert sorted((x[3], x[2]) for x in res["structure_item"] if x[0] == 1) == [(1, 3), (3, 3)]
    # no place for the hub: a bare level, and the next hub hangs from room 1 by a shaft
    rm, lk, lv = _hold_view(R["hub_no_place"])
    assert m("hub_no_place", "hold_bare") == 1 and [r[1] for r in rm if r[2] == -2] == [2]
    hub = [r for r in rm if r[2] == -3][0]
    hl = [x for x in lk if x[7] == hub[1]][0]
    assert hub[3] == 5 and (hl[2], hl[4], hl[5], hl[6]) == (5, -1, -3, 1)
    # a gallery that fits only at a quarter of its length
    S = R["gallery_quarter_length"]["S"][0]
    gs = [r for r in S.rooms if r.role == 16 and r.part == 0]
    assert gs and all(max(r.wf, r.wr) <= 7 for r in gs), [(r.wf, r.wr) for r in gs]
    assert any(r.l0 >= 16 and max(r.wf, r.wr) == r.l0 // 4 for r in gs), [(r.l0, r.wf, r.wr) for r in gs]
    assert m("gallery_quarter_length", "hold_sunk") == 4
    # a level where every gallery and quarter room drops
    rm, lk, lv = _hold_view(R["level_rooms_drop"])
    assert [(r[3], r[10]) for r in rm if r[2] == -2 and r[10] == 0] == [(5, 0)] and m("level_rooms_drop", "rooms_dropped") == 7
    assert m("level_rooms_drop", "hold_sunk") == 4 and m("level_rooms_drop", "hold_bare") == 0
    # delving depth 2: the delving link leaves the deepest hub; the delving levels lie below the quarter levels
    rm, lk, lv = _hold_view(R["warren_delving_2"])
    assert [x[1:3] for x in lv] == [(-4, 9), (-3, 9), (-2, 8), (-1, 7)]
    hub = [r for r in rm if r[2] == -2][0]
    first = [r for r in rm if r[2] == -3][0]
    dl = [x for x in lk if x[7] == first[1]][0]
    assert (dl[2], dl[4], dl[5], dl[6]) == (5, -2, -3, hub[1]) and decode_points(dl[12]) == [(0, 0)]
    # a fallen hold of decay 4: damaged plan rooms, collapsed added rooms, no plan room collapsed, the item reachable
    res = R["fallen_hold_decay4"]
    rm, lk, lv = _hold_view(res)
    assert res["structure"][0][19:21] == (3, 4)
    assert any(r[4] == 1 for r in rm if r[10] > 0) and any(r[4] == 2 for r in rm if r[10] == 0)
    assert not any(r[4] == 2 for r in rm if r[10] > 0 or r[1] == 1)
    res0 = R["fallen_hold_nowear"]
    rm0 = _hold_view(res0)[0]
    assert all(r[4] == 0 for r in rm0 if r[10] > 0 or r[1] == 1) and any(r[4] == 2 for r in rm0 if r[10] == 0)
    assert [r[:4] + r[5:] for r in rm] == [r[:4] + r[5:] for r in rm0]          # hold_wear changes states alone
    assert [r[4] == 2 for r in rm] == [r[4] == 2 for r in rm0]                   # ... and never a collapse
    # the floor hold: the largest of three under 1,000
    res = R["floor_three_holds"]
    assert m("floor_three_holds", "hold_floored") == 1
    assert [sum(1 for x in res["structure_level"] if x[0] == h) for h in (1, 2, 3)] == [1, 2, 1]
    assert m("floor_off", "hold_floored") == 0 and len(R["floor_off"]["structure_level"]) == 3
    res = R["floor_ruined_larger"]
    assert [sum(1 for x in res["structure_level"] if x[0] == h) for h in (1, 2)] == [1, 2]
    # no gallery; no quarter rooms (the hub alone, T-4)
    rm, lk, lv = _hold_view(R["no_gallery_hold"])
    assert [(r[10], r[2], r[3]) for r in rm] == [(0, -1, 3), (2, -1, 5)]
    rm, lk, lv = _hold_view(R["rooms_zero"])
    assert [(r[3], r[10]) for r in rm if r[2] == -2] == [(5, 0)] and m("rooms_zero", "rooms_dropped") == 0
    # hold_rich 0: equal to the P6-09 grid of the same plan
    old = derive(parse_grids(grids_text())["mountain_hold"])
    assert all(old[tn] == R["rich_0_mountain_hold"][tn] for tn in NEW_TABLES)
    rm, lk, lv = _hold_view(R["mountain_hold_rich"])
    assert len(rm) > len(_hold_view(old)[0]) and [x[1] for x in lv] == [-3, -2, -1]


# --- 13: reader corruptions on structures-small seed 0 at 512 ------------------------------------------------------------------
def holds_reader_cases(small):
    """(name, world, sql, first error), as reader_cases. The base world is the shipped tuning at 0.60.0."""
    S = small["S"]
    holds = [st for st in S if st.owner_type == 4]
    own = [st for st in S if st.owner_type == 9]

    def first(gen):
        for x in gen:
            return x
        return None
    C = [("d_st0_meta_order", "small", "UPDATE meta SET value = '11' WHERE key = 'structures.hold_rooms_min'",
          "structure: meta differs"),
         ("d_st0_meta_range", "small", "UPDATE meta SET value = '249' WHERE key = 'structures.hold_hub_permille'",
          "structure: meta differs"),
         ("d_st0_meta_switch", "small", "UPDATE meta SET value = '2' WHERE key = 'structures.hold_rich'",
          "structure: meta differs"),
         ("d_st0_meta_missing", "small", "DELETE FROM meta WHERE key = 'structures.hold_sunk'", "code meta_value_invalid"),
         ("d_st0_meta_missing_field", "small", "DELETE FROM meta WHERE key = 'structures.hold_wear'",
          "code meta_value_invalid"),
         ("d_st14_counter", "small", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'structures.hold_sunk'",
          "structure: meta differs")]
    kind = lambda st, r: st.pl.part(r.part)["kind"] if r.part > 0 else 0  # noqa: E731
    upd = "UPDATE structure_room SET %s WHERE structure = %d AND seq = %d"
    bad_room = "structure: x%d room %d is malformed"
    pick_ = first((st, r) for st in own if st.family in (1, 3) for r in st.rooms if r.role == 2 and r.part == 0)
    if pick_:
        C.append(("d_st5_gallery_family", "small", upd % ("role = 16", pick_[0].id, pick_[1].seq),
                  bad_room % (pick_[0].id, pick_[1].seq)))
    pick_ = first((st, r) for st in holds for r in st.rooms if kind(st, r) == 12)
    if pick_:
        C.append(("d_st5_row_role", "small", upd % ("role = 16", pick_[0].id, pick_[1].seq),
                  bad_room % (pick_[0].id, pick_[1].seq)))
    pick_ = first((st, r) for st in holds for r in st.rooms if kind(st, r) == 11)
    if pick_:
        C.append(("d_st5_gallery_role", "small", upd % ("role = 6", pick_[0].id, pick_[1].seq),
                  bad_room % (pick_[0].id, pick_[1].seq)))
    pick_ = first((st, r) for st in holds if st.decay < 2 for r in st.rooms if r.part > 0)
    if pick_:
        C.append(("d_st5_plan_state", "small", upd % ("state = 1", pick_[0].id, pick_[1].seq),
                  bad_room % (pick_[0].id, pick_[1].seq)))
    pick_ = first((st, r) for st in holds for r in st.rooms if r.part > 0)
    if pick_:
        C.append(("d_st5_plan_collapsed", "small", upd % ("state = 2", pick_[0].id, pick_[1].seq),
                  bad_room % (pick_[0].id, pick_[1].seq)))

    # ST5, exactly one great hall (integration L-33, lead ruling (d)): a second room of role 3 names the later of the two
    # in seq order; a hold with none names room 1
    pick_ = first((st, r) for st in holds for r in st.rooms if r.role in (4, 5) and kind(st, r) == 7)
    if pick_:
        great = first(r for r in pick_[0].rooms if r.role == 3)
        C.append(("d_st5_two_great", "small", upd % ("role = 3", pick_[0].id, pick_[1].seq),
                  bad_room % (pick_[0].id, max(pick_[1].seq, great.seq))))
    pick_ = first((st, r) for st in holds for r in st.rooms if r.role == 3)
    if pick_:   # the great hall takes the role it would have as a lesser hall (H3), so only the count is wrong
        lesser = 1 if pick_[1].seq == 1 else 4 if pick_[0].pl.part(pick_[1].part)["use"] in (11, 27, 30, 31) else 5
        C.append(("d_st5_no_great", "small", upd % ("role = %d" % lesser, pick_[0].id, pick_[1].seq), bad_room % (pick_[0].id, 1)))
    def rows_of(st):
        return ([r for r in small["structure_room"] if r[0] == st.id], [x for x in small["structure_link"] if x[0] == st.id])

    def pairs_after(st, room_change=None, link_change=None):
        rm, lk = rows_of(st)
        if room_change:
            rm = [room_change(r) for r in rm]
        if link_change:
            lk = [link_change(x) for x in lk]
        return hold_overlaps(st.pl.parts, rm, lk)
    # ST6 on added rooms: a quarter room laid over its hub
    pick_ = first((st, h, q) for st in holds for h in st.rooms if h.role == 5 and h.part == 0 and h.seq > 1
                  for q in st.rooms if q.level is h.level and q.role == 6 and q.part == 0)
    if pick_:
        st, h, q = pick_
        rc = stored_rect(st, h)
        ps = pairs_after(st, lambda r: r[:5] + rc + r[9:] if r[1] == q.seq else r)
        C.append(("d_st6_added_overlap", "small", upd % ("u0 = %d, v0 = %d, u1 = %d, v1 = %d" % rc, st.id, q.seq),
                  "structure: x%d rooms %d and %d overlap" % ((st.id,) + ps[0])))
    # ST6 by covers: a sunk plan room put back on the hall level
    pick_ = first((st, r) for st in holds for r in st.rooms if r.part > 0 and r.level.index < -1
                  and pairs_after(st, lambda x, r=r: x[:2] + (-1,) + x[3:] if x[1] == r.seq else x))
    if pick_:
        st, r = pick_
        ps = pairs_after(st, lambda x: x[:2] + (-1,) + x[3:] if x[1] == r.seq else x)
        C.append(("d_st6_cover_overlap", "small", upd % ("level = -1", st.id, r.seq),
                  "structure: x%d rooms %d and %d overlap" % ((st.id,) + ps[0])))
    # ST7: a gallery's plan tunnel that names a plot; a row's link that leaves room 1 instead of its gallery
    updl = "UPDATE structure_link SET %s WHERE structure = %d AND seq = %d"
    bad_link = "structure: x%d link %d is malformed"
    pick_ = first((st, ln, p) for st in holds for ln in st.links if ln.kind == 7 and ln.a is st.rooms[0] and kind(st, ln.b) == 11
                  for p in st.pl.parts if p["kind"] == 7)
    if pick_:
        st, ln, p = pick_
        C.append(("d_st7_tunnel_part", "small", updl % ("part = %d" % p["seq"], st.id, ln.seq), bad_link % (st.id, ln.seq)))
    pick_ = first((st, ln) for st in holds for ln in st.links if ln.kind == 7 and ln.b is not ln.a and kind(st, ln.b) == 12
                  and ln.level == -1 and not pairs_after(st, None, lambda x, ln=ln: x[:6] + (1,) + x[7:] if x[1] == ln.seq else x))
    if pick_:
        st, ln = pick_
        C.append(("d_st7_row_from_room1", "small", updl % ("a = 1", st.id, ln.seq), bad_link % (st.id, ln.seq)))
    # ST14: the dwellings of an added quarter room; the state of a plan room of a worn hold
    pick_ = first((st, r) for st in holds for r in st.rooms if r.role == 6 and r.part == 0)
    if pick_:
        C.append(("d_st14_lots", "small", upd % ("lots = lots + 1", pick_[0].id, pick_[1].seq),
                  "structure: x%d differs from the rules" % pick_[0].id))
    if small["meta"]["structures.hold_wear"] >= 1:
        pick_ = first((st, r) for st in holds if st.decay >= 2 for r in st.rooms if r.part > 0 and r.state in (0, 1))
        if pick_:
            C.append(("d_st14_plan_damage", "small", upd % ("state = %d" % (1 - pick_[1].state), pick_[0].id, pick_[1].seq),
                      "structure: x%d differs from the rules" % pick_[0].id))
    return C


# --- 19: the golden file p6-09d-holds.txt, the identity golden, the census ----------------------------------------------------
HOLDS_WORLD_CASES = [("shipped-%d-512" % s, "s%d-512.db" % s, None) for s in range(5)] + \
    [("shipped-%d-1024" % s, "s%d-1024.db" % s, None) for s in range(3)] + \
    [("holds-off-0-512", "s0-512.db", "holds-off"), ("holds-off-1-512", "s1-512.db", "holds-off"),
     ("holds-nowear-0-512", "s0-512.db", "holds-nowear"), ("holds-tight-0-512", "s0-512.db", "holds-tight"),
     ("holds-tight-1-512", "s1-512.db", "holds-tight")]
_WORLD_CACHE = {}


def world_result(db, fix):
    """derive() of an input world under a fixture, once per process."""
    key = (db, fix)
    if key not in _WORLD_CACHE:
        path = os.path.join(INPUTS, db)
        if not os.path.exists(path):
            path = os.path.join(HOLDS_OUT, "worlds", db)
        if not os.path.exists(path):
            raise Fatal("no input world %s" % db)
        inp = load_world(path, fix)
        res = derive(inp)
        bad = invariants(inp, res)
        if bad:
            raise Fatal("%s %s: %s" % (db, fix, bad[0]))
        _WORLD_CACHE[key] = (inp, res)
    return _WORLD_CACHE[key]


def hold_lines(name, inp, res):
    """One line per hold: what RH2 to RH5 count."""
    L = []
    pk = res["part_kind"]
    for st in res["S"]:
        if st.owner_type != 4:
            continue
        rm = [r for r in res["structure_room"] if r[0] == st.id]
        used = sorted({x[1] for x in res["structure_level"] if x[0] == st.id and x[2] in (7, 8)}, reverse=True)
        add = [r for r in rm if r[10] == 0 and r[1] != 1 and r[2] in used]
        L.append("case %s hold x%d settlement %d pop %d decay %d levels %d rooms %d per_level %s plan %d rows %d hubs %d "
                 "galleries %d quarters %d lots %d great %d damaged %d collapsed %d" % (
                     name, st.id, st.owner_id, inp.sett[st.owner_id]["pop"], st.decay, len(used), len(rm),
                     "/".join(str(sum(1 for r in rm if r[2] == lv)) for lv in used),
                     sum(1 for r in rm if r[10] > 0), sum(1 for r in rm if r[10] > 0 and pk[(st.id, r[10])] == 12),
                     sum(1 for r in add if r[3] == 5), sum(1 for r in add if r[3] == 16), sum(1 for r in add if r[3] == 6),
                     sum(r[11] for r in rm), [r[1] for r in rm if r[3] == 3][0],
                     sum(1 for r in rm if r[4] == 1), sum(1 for r in rm if r[4] == 2)))
    return L


def holds_golden_lines():
    L = ["# P6-09d richer holds: golden vectors (docs/specs/p6-09d-richer-holds.md r1, section 19).",
         "# Written by worldgen/tests/reference/p6_09_structures_reference.py holds-golden; never from C++ output.",
         "constant generator_version %s" % VERSION, "constant schema %d" % SCHEMA,
         "constant report_header %s" % REPORT_HEADER, "constant streams %d" % STREAM_COUNT,
         "constant hold_lot_steps %d" % HOLD_LOT_STEPS, "constant fields %d" % len(FIELDS)]
    absent = dict(ABSENT_060, **ABSENT_R3)
    absent.update(ABSENT_R4)
    for (n, lo, hi, v) in FIELDS[FIELDS_059:]:
        L.append("field %s %d %d %d absent %d" % (n, lo, hi, v, absent[n]))
    mk = meta_keys()
    L.append("meta_keys %d %s" % (len(mk), " ".join(mk)))
    L.append("counters %s" % " ".join(COUNTERS_060 + (COUNTERS_R3 if R3 else ())))
    if R4:
        L.insert(2, "# r4: written with use_060_r4(). Besides the r2 lines, the r3 lines that must not move are the cases")
        L.insert(3, "# holds-r3-* (r3's shipped-* cases; fixture holds-r3, a 63-line file) (r4_gate).")
    if R3:
        L[0] = "# P6-09d richer holds: golden vectors (docs/specs/p6-09d-richer-holds.md r%d, sections 19 to 19.%d)." % (
            (4, 2) if R4 else (3, 1))
        L.insert(2, "# r3: written with use_060_r3(). The r2 lines that must not move are the rows of the 24 r2 grids, the")
        L.insert(3, "# cases holds-r2-* (r2's shipped-* cases) and the cases of the three 50-line fixtures (r3_gate).")
        for ch in ({"hold_hub_shift_min": 11}, {"hold_hub_shift_min": 10}, {"hold_sink_levels": 2}, {"hold_sink_levels": 3},
                   {"hold_sink_levels": 0}, {"hold_sink_levels": 1, "quarter_levels_max": 1},
                   {"hold_rooms_min": 11, "hold_hub_shift_min": 11, "hold_sink_levels": 1},
                   {"hold_rich": 0, "hold_hub_shift_min": 16, "hold_hub_shift_max": 0}, {"hold_wear": 2, "hold_rich": 0}):
            t = shipped_tuning()
            t.update(ch)
            msgs = structures_order(t)
            L.append("order3 %s : %s" % (" ".join("%s=%d" % kv for kv in sorted(ch.items())), " | ".join(msgs) if msgs else "ok"))
    for ch in ({}, {"hold_rooms_min": 11}, {"hold_rooms_min": 10}, {"hold_rooms_min": 1, "hold_rooms_max": 0},
               {"hold_rooms_min": 0, "hold_rooms_max": 0}, {"burrow_mouth_min": 9, "burrow_mouth_max": 8, "hold_rooms_min": 16},
               {"hold_rich": 0, "hold_rooms_min": 16}):
        t = shipped_tuning()
        t.update(ch)
        msgs = structures_order(t)
        L.append("order %s : %s" % (" ".join("%s=%d" % kv for kv in sorted(ch.items())) or "-", msgs[0] if msgs else "ok"))
        L.append("order_last %s : %s" % (" ".join("%s=%d" % kv for kv in sorted(ch.items())) or "-", msgs[-1] if msgs else "ok"))
    for name in HOLDS_FIXTURES + ("structures-small", "structures-deep", "structures-dug", "structures-flat"):
        files = fixture_files(name)
        L.append("fixture %s derive/structures.toml %d %s" % (name, files["derive/structures.toml"].count("\n"),
                                                           hashlib.sha256(files["derive/structures.toml"].encode()).hexdigest()))
        t = fixture(name)[0]
        L.append("fixture_tuning %s %s" % (name, " ".join("%s=%d" % (n, t[n]) for n in FIELD_NAMES[FIELDS_059:])))
    L += ["vector " + v for v in holds_vectors()]
    if R3:
        L += ["vector3 " + v for v in r3_vectors()]
    if R4:
        L += ["vector4 " + v for v in r4_vectors()]
    with open(HOLDS_GRIDS, encoding="utf-8") as f:
        text = f.read()
    if text != holds_grids_text():
        raise Fatal("worldgen/tests/data/holds/grids.txt is stale: run holds-grids first")
    L.append("grids_sha256 %s" % hashlib.sha256(text.encode()).hexdigest())
    for name, inp in parse_grids(text).items():
        res = derive(inp)
        bad = invariants(inp, res)
        if bad:
            raise Fatal("grid %s: %s" % (name, bad[0]))
        gl = grid_lines(name, res, holds=True)
        if R3 and name.endswith("_r2") and name[:-3] in r3_grid_defs():     # a twin: hash and counter lines only
            gl = [x for x in gl if x.split(" ")[2] != "row"]
        if R4 and name.endswith("_r3") and name[:-3] in r4_grid_defs():
            gl = [x for x in gl if x.split(" ")[2] != "row"]
        if R4 and name.startswith("r4_") and not name.endswith("_r3"):
            L += r4_join_lines(name, res)
        L += gl
        L += ["grid %s report %s" % (name, ln) for ln in hold_report_lines_all(res)]
    keep = {}
    for name, db, fix in HOLDS_WORLD_CASES + (R2_WORLD_CASES if R3 else []) + (R3_WORLD_CASES if R4 else []):
        inp, res = world_result(db, fix)
        keep[name] = res
        for tn in ("structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"):
            L.append("case %s table %s %d %s" % (name, tn, len(res[tn]), table_hash(res[tn])))
        for k_ in FIELD_NAMES[FIELDS_059:]:
            L.append("case %s meta structures.%s %d" % (name, k_, res["meta"]["structures." + k_]))
        for c_ in COUNTERS_060 + (COUNTERS_R3 if R3 else ()) + ("rooms_dropped",):
            L.append("case %s meta structures.%s %d" % (name, c_, res["meta"]["structures." + c_]))
        blk = structures_block(res, set(inp.dung))
        for ln in blk:
            if ln.startswith(("holds = ", "child_mines = ", "hold_", "rooms = ", "room_states = ", "rooms_dropped = ")):
                L.append("case %s report %s" % (name, ln))
        L += hold_lines(name, inp, res)
        if R3:
            L += hold_lines_r3(name, inp, res)
        if R4:
            L += hold_lines_r4(name, inp, res)
    cases = holds_reader_cases(keep["shipped-0-512"])
    if R3:
        cases = r3_reader_cases(keep["shipped-0-512"])
        if R4:
            cases = r4_reader_cases(keep["shipped-0-512"], cases)
        L.append("reader_count %d" % len(cases))
    for name, world, sql, msg in cases:
        L.append("reader_sql %s %s %s" % (name, world, sql))
        L.append("reader %s : %s" % (name, msg))
    return L


def holds_golden_text():
    return "\n".join(holds_golden_lines()) + "\n"


HOLDS_MOVING = ("structure", "structure_level", "structure_room", "structure_link", "structure_item")     # 12


def holds_identity_text(cli=CLI_059):
    """19: recorded from 0.59.0 (shipped seeds 0 and 1 at 1024): every `hash --detail` line but those of section 12, and
    both history reports without the generator_version line."""
    L = ["# P6-09d identity golden (spec 12, 19): recorded from generator 0.59.0; it must not move.",
         "# Lines: <case> <hash --detail line> (without file, table meta and the tables structure, structure_level,",
         "# structure_room, structure_link and structure_item), and",
         "# <case> history <level> <sha256 of report --history without the generator_version line>."]
    for case, db in IDENTITY_CASES:
        path = os.path.join(HOLDS_OUT, "worlds", db)
        out = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True).stdout
        for ln in out.splitlines():
            if ln.startswith(("file ", "table meta ")) or any(ln.startswith("table %s " % tn) for tn in HOLDS_MOVING):
                continue
            L.append("%s %s" % (case, ln))
        for level_ in ("summary", "full"):
            tmp = os.path.join(HOLDS_OUT, "identity-%s-%s.txt" % (case, level_))
            subprocess.run([cli, "report", "--db", path, "--history", "--level", level_, "--out", tmp, "--force"],
                           check=True, capture_output=True)
            with open(tmp, "rb") as f:
                body = b"".join(x for x in f.read().splitlines(keepends=True) if not x.startswith(b"generator_version"))
            os.remove(tmp)
            L.append("%s history %s %s" % (case, level_, hashlib.sha256(body).hexdigest()))
    return "\n".join(L) + "\n"


def holds_census(directory, fix=None):
    """RH2 to RH9 over the worlds of a directory (the reference's own rows; check-world compares a stored world)."""
    import glob
    bands = {0: [], 1: [], 2: []}
    used = five = three = 0
    worlds = bare_worlds = unroomed_worlds = 0
    unroomed = below_parts = tried = dropped0 = 0
    worn = worn_marked = plan_fallen = plan_damaged = 0
    poorest = None
    for path in sorted(glob.glob(os.path.join(directory, "*.db"))):
        inp = load_world(path, None if fix in (None, "shipped") else fix)
        res = derive(inp)
        bad = invariants(inp, res)
        worlds += 1
        meta = res["meta"]
        bare_worlds += 1 if meta["structures.hold_bare"] else 0
        unroomed_worlds += 1 if meta["structures.hold_unroomed"] else 0
        unroomed += meta["structures.hold_unroomed"]
        best = (0, 0, 0)
        for st in res["S"]:
            if st.owner_type != 4:
                continue
            pop = inp.sett[st.owner_id]["pop"]
            rm = [r for r in st.rooms if r.role != 15]
            bands[0 if pop < 1000 else (1 if pop < 3000 else 2)].append(len(rm))
            below_parts += sum(1 for p in st.pl.parts if p["kind"] in (11, 12) and (p["kind"] == 12 or p["use"] == 3)) + \
                sum(1 for p in st.pl.parts if p["kind"] == 7 and p["below"])
            per = {}
            for L in st.levels:
                if L.kind in (7, 8):
                    n = sum(1 for r in st.rooms if r.level is L)
                    per[L.index] = n
                    used += 1
                    five += 1 if n >= 5 else 0
                    three += 1 if n >= 3 else 0
            tried += (st.qp - 1) * (1 + st.n_g + st.n_r) if hasattr(st, "qp") else 0
            good = sum(1 for n in per.values() if n >= 6)
            best = max(best, (min(good, 2), len(st.rooms), st.owner_id))
            if st.decay >= 2:
                worn += 1
                worn_marked += 1 if any(r.state in (1, 2) for r in st.rooms) else 0
                plan_fallen += sum(1 for r in st.rooms if r.part > 0)
                plan_damaged += sum(1 for r in st.rooms if r.part > 0 and r.state == 1)
        if poorest is None or best < poorest[0]:
            poorest = (best, os.path.basename(path))
        print("%s holds %d sunk %d unroomed %d bare %d floored %d dropped %d best_hold levels6 %d rooms %d s%d problems %d%s" % (
            os.path.basename(path), sum(1 for st in res["S"] if st.owner_type == 4), meta["structures.hold_sunk"],
            meta["structures.hold_unroomed"], meta["structures.hold_bare"], meta["structures.hold_floored"],
            meta["structures.rooms_dropped"], best[0], best[1], best[2], len(bad), (" first: " + bad[0]) if bad else ""))
    for b, nm in ((0, "under 1,000"), (1, "1,000 to 2,999"), (2, "3,000 and more")):
        xs = bands[b]
        print("RH2 %s: holds %d median %d min %d max %d" % (nm, len(xs), lower_median(xs), min(xs or [0]), max(xs or [0])))
    print("RH3 used levels %d, with 5 or more rooms %d, with 3 or more %d; worlds with a bare level %d of %d" % (
        used, five, three, bare_worlds, worlds))
    print("RH5 unroomed parts %d of %d below parts; worlds with one %d of %d" % (unroomed, below_parts, unroomed_worlds, worlds))
    print("RH7 poorest world %s: levels of 6 or more rooms %d, rooms %d (settlement %d)" % (
        (poorest[1],) + poorest[0] if poorest else ("-", 0, 0, 0)))
    print("RH8 holds of decay 2 or more %d, with a damaged or collapsed room %d; plan rooms %d, damaged %d" % (
        worn, worn_marked, plan_fallen, plan_damaged))


# === P6-09d r3: H7 to H10 (docs/specs/p6-09d-richer-holds.md r3; sections 5, 7.4, 7.5, 8.1, 9.1, 9.2). Written from the spec
# alone. Readings are T-1.. of the notes' section "P6-09d r3" (marked `r3 T-n` below). ==========================================
def reach_box(en, facing, rects):
    """7.4: T = (Tf0, Tr0, Tf1, Tr1) in steps, from the stored rectangles (plan units) of the rooms of level -1 carried
    into the local frame (r3 T-1: the corners are carried and their least and greatest local metres taken)."""
    F, R = frame(facing)
    fs, rs = [], []
    for u0, v0, u1, v1 in rects:
        for u in (u0, u1):
            for v in (v0, v1):
                fs.append((u - en[0]) * F[0] + (v - en[1]) * F[1])
                rs.append((u - en[0]) * R[0] + (v - en[1]) * R[1])
    return (min(fs) // 2, min(rs) // 2, (max(fs) + 1) // 2, (max(rs) + 1) // 2)


def reach(T, p, delta):
    """7.4: how far the hall level runs on beyond the wall of the step rectangle p on side delta."""
    return max(0, {0: T[2] - p[2], 2: p[0] - T[0], 1: T[3] - p[3], 3: p[1] - T[1]}[delta])


def hold_len(t, e, pm, base):
    """7.4 len, with the drawn per mille pm."""
    return min(t["hold_leg_max"], max(base, (((e * t["hold_reach_permille"]) // 1000) * pm) // 1000))


def far_end_slide(length, dp):
    """7.4: the slide of a leg attached at the far end of a leg of `length` steps that runs in direction dp."""
    return length - 1 if dp in (0, 1) else 0


def hub_shift(base, g, s):
    """7.4 step 1: W_k = B + s x D_g."""
    return (base[0] + s * HUB_DIRS[g][0], base[1] + s * HUB_DIRS[g][1])


def den_half(cap, hs, u3):
    """7.4 step 2: a half size of a rough hold's hub; u3 = pick(draw, 3)."""
    return min(cap, max(1, hs - 1 + u3))


def hewn_half(cap, hs, big):
    return min(cap, hs + (1 if big else 0))


def form_list(rough):
    return (3, 4) if rough else (1, 2)


def other_form(form):
    """7.4 step 3: the form of the next hubbed population level."""
    return {1: 2, 2: 1, 3: 4, 4: 3}[form]


def turn_dir(side, e_plus, e_minus, u2):
    """7.4 step 4: turn_j by the reaches on the two sides of leg 1; u2 = pick(draw, 2), used when they are equal."""
    if e_plus > e_minus:
        return (side + 1) % 4
    if e_plus < e_minus:
        return (side + 3) % 4
    return (side + 1 + 2 * u2) % 4


def row_refs(t, rows, kit_long, kit_deep):
    """7.4 step 5: (ref_long, ref_deep) in steps from the stored rectangles of the roomed lot rows; kit_long and
    kit_deep are sc(room_max) and sc(room_min), used by a hold with no roomed row."""
    if not rows:
        return min(t["hold_row_long_max"], kit_long), min(t["hold_row_deep_max"], kit_deep)
    lg = lower_median([max(r[2] - r[0], r[3] - r[1]) for r in rows])
    sh = lower_median([min(r[2] - r[0], r[3] - r[1]) for r in rows])
    return min(t["hold_row_long_max"], max(2, (lg + 1) // 2)), min(t["hold_row_deep_max"], max(1, (sh + 1) // 2))


def quarter_size(ref_long, ref_deep, u0, u1, deep_min=1):
    """7.4 step 6: (a, d) with u0 = pick(draw, 701) and u1 = pick(draw, 601); (r4) deep_min is hold_den_deep_min in a
    rough hold and 1 in a hewn one (not capped by hold_row_deep_max: the bound wins)."""
    return max(2, (ref_long * (500 + u0)) // 1000), max(deep_min, (ref_deep * (600 + u1)) // 1000)


def join_point(Z, rc):
    """8.1: N, the point of the stored rectangle [u0, u1) x [v0, v1) nearest to Z."""
    return (min(max(Z[0], rc[0]), rc[2]), min(max(Z[1], rc[1]), rc[3]))


def join_cover(N, Z):
    return gallery_cover(N, Z, JOIN_WIDTH)


def _lay_r2_rooms(B, L, hub, fit, n_r, n_g, cnt):
    """7.3 steps 2 and 3 on a level whose hub is placed (hold_forms 0); the galleries placed."""
    t = B.t
    rho = pick(B.S(4096 * L.lam + 4092, 0), 4)
    gals = []
    for j in range(n_g):
        i = 1 + j
        sigma = (j + rho) % 4
        l0 = B.sc(B.span("span_min", "span_max", B.S(L.b(i), 0)))
        for ln_ in (l0, l0 // 2, l0 // 4):
            if ln_ < 2:
                continue
            size = (ln_, 1) if sigma in (0, 2) else (1, ln_)
            rc, _, m = attach(hub.rc, size, sigma, 0, centred(hub, size, sigma))
            if fit(rc):
                g = B.add_room(L, i, rc, 16, hub, sigma, 0, m)
                g.side, g.l0, g.dir, g.leg_len = sigma, l0, sigma, ln_
                gals.append(g)
                break
        else:
            cnt["rooms_dropped"] += 1
    for q in range(n_r):
        _lay_ordinary(B, L, hub, gals, fit, 1 + n_g + q, 6, cnt)
    return gals


def _lay_ordinary(B, L, hub, legs, fit, i, role, cnt):
    """7.3 step 3: a room of ordinary size off a placed gallery (or the hub); a quarter room (6) or a chamber (2, 7.5)."""
    t = B.t
    b = L.b(i)
    size = B.size_ord(L, i)
    for tt in range(t["attempts"]):
        if legs:
            p = legs[pick(B.G(b, 8 * tt + 1), len(legs))]
            sigma = (1 if p.dir in (0, 2) else 0) + 2 * pick(B.G(b, 8 * tt + 2), 2)
        else:
            p = hub
            sigma = pick(B.G(b, 8 * tt + 2), 4)
        lo, hi = slide_range(p, size, sigma)
        s = lo + pick(B.G(b, 8 * tt + 4), hi - lo + 1)
        rc, _, m = attach(p.rc, size, sigma, 0, s)
        if fit(rc):
            r = B.add_room(L, i, rc, role, p, sigma, 0, m)
            r.lots = max(1, (size[0] * size[1]) // HOLD_LOT_STEPS) if role == 6 else 0
            return r
    cnt["rooms_dropped"] += 1
    return None


class _Legs:
    """The legs of one level while they are laid (7.4): index 3j + m, the three ways to attach, the tried lengths."""

    def __init__(self, B, L, hub, fit, T, cnt):
        self.B, self.L, self.hub, self.fit, self.T, self.cnt = B, L, hub, fit, T, cnt
        self.at, self.placed = {}, []
        self.short = B.sc(B.k["span_min"])
        self.stats = dict(cascade=0)

    def kit(self, b):
        return self.B.sc(self.B.span("span_min", "span_max", self.B.S(b, 0)))

    def drop(self, n):
        self.cnt["rooms_dropped"] += n
        self.stats["cascade"] += n

    def lay(self, j, m, parent, delta, mode, lo, hi, base, e=None):
        """mode: c centred on the hub, d a drawn slide on the hub, f the far end of a leg, p a drawn place of a leg."""
        B, L = self.B, self.L
        i = 3 * j + m
        b = L.b(i)
        pm = lo + pick(B.S(b, 1), hi - lo + 1)
        l0 = hold_len(B.t, reach(self.T, parent.rc, delta) if e is None else e, pm, self.kit(b) if base == "kit" else self.short)
        for cut, ln_ in enumerate((l0, l0 // 2, l0 // 4)):
            if ln_ < 2:
                continue
            size = (ln_, 1) if delta in (0, 2) else (1, ln_)
            if mode == "c":
                s = centred(parent, size, delta)
            elif mode == "d":
                s = pick(B.S(b, 3), parent.wr if delta in (0, 2) else parent.wf)
            elif mode == "f":
                s = far_end_slide(parent.leg_len, parent.dir)
            else:
                s = pick(B.S(b, 3), parent.leg_len)
            rc, _, mm = attach(parent.rc, size, delta, 0, s)
            if self.fit(rc):
                g = B.add_room(L, i, rc, 16, parent, delta, 0, mm)
                g.dir, g.leg_len, g.l0, g.arm, g.leg = delta, ln_, l0, j, m
                self.at[(j, m)] = g
                self.placed.append(g)
                g.cut = cut
                self.stats["cut%d" % cut] = self.stats.get("cut%d" % cut, 0) + 1
                return g
        self.cnt["rooms_dropped"] += 1
        self.stats["dropped"] = self.stats.get("dropped", 0) + 1
        return None


def _lay_form(B, L, hub, fit, T, form, n_g, cnt):
    """7.4 step 4: the arms and side galleries of a population level of the given form; the _Legs."""
    lg = _Legs(B, L, hub, fit, T, cnt)
    rho = pick(B.S(4096 * L.lam + 4092, 0), 4)
    side = [(rho + c) % 4 for c in ARM_TURN]
    lg.side = side
    if form == 1:
        for j in range(n_g):
            lg.lay(j, 1, hub, side[j], "c", 700, 1000, "kit")
    elif form == 2:
        for j in range(n_g):
            if j < 2:
                lg.lay(j, 1, hub, side[j], "c", 800, 1000, "kit")
                continue
            p = lg.at.get((j % 2, 1))
            if p is None:        # r3 T-5: a cross gallery whose parent was not laid is dropped and counted, with no draw
                lg.drop(1)
                continue
            dl = (side[j % 2] + 1 + 2 * pick(B.S(L.b(3 * j + 1), 2), 2)) % 4
            lg.lay(j, 1, p, dl, "f", 500, 1000, "kit")
    else:
        rng = ((400, 700), (500, 1000), (500, 1000)) if form == 3 else ((300, 600), (400, 800), (600, 1000))
        turn0 = None
        for j in range(n_g):
            if form == 4 and j >= 2:
                p = lg.at.get((j % 2, 2))
                off2 = p is not None
                if p is None:
                    p = lg.at.get((j % 2, 1))
                if p is None:    # r3 T-5
                    lg.drop(1)
                    continue
                u = pick(B.S(L.b(3 * j + 1), 2), 2)
                dl = (side[j % 2] + 2 * u) % 4 if off2 else (side[j % 2] + 1 + 2 * u) % 4
                lg.lay(j, 1, p, dl, "p", 300, 700, "short")
                continue
            nlegs = 3 if (form == 4 or n_g == 2) else 2
            l1 = lg.lay(j, 1, hub, side[j], "d", rng[0][0], rng[0][1], "short")
            if l1 is None:
                lg.drop(nlegs - 1)
                continue
            if j == 1 and turn0 is not None and (0, 2) in lg.at:
                turn = (turn0 + 2) % 4
            else:
                turn = turn_dir(side[j], reach(T, l1.rc, (side[j] + 1) % 4), reach(T, l1.rc, (side[j] + 3) % 4),
                                pick(B.S(L.b(3 * j + 2), 2), 2))
            if j == 0:
                turn0 = turn
            l2 = lg.lay(j, 2, l1, turn, "f", rng[1][0], rng[1][1], "short")
            if l2 is None:
                lg.drop(nlegs - 2)
                continue
            if nlegs == 3:
                lg.lay(j, 3, l2, side[j], "f", rng[2][0], rng[2][1], "short")
    return lg


def _lay_quarters(B, L, hub, legs, fit, refs, n_r, cnt, stats):
    """7.4 step 6: the quarter rooms 16 + n, sized from the hold's own rows, in two rounds of attempts."""
    t = B.t
    for n in range(n_r):
        i = 16 + n
        b = L.b(i)
        dmin = t.get("hold_den_deep_min", 1) if (R4 and L.rough) else 1          # 7.4 (r4): a den's least depth
        a_, d_ = quarter_size(refs[0], refs[1], pick(B.S(b, 0), 701), pick(B.S(b, 1), 601), dmin)
        if d_ != quarter_size(refs[0], refs[1], pick(B.S(b, 0), 701), pick(B.S(b, 1), 601))[1]:
            stats["den_raised"] = stats.get("den_raised", 0) + 1
        done = False
        for rnd_, a_try in enumerate((a_, max(2, a_ // 2))):
            for tt in range(t["attempts"]):
                if legs:
                    p = legs[pick(B.G(b, 8 * tt + 1), len(legs))]
                    al = min(a_try, p.leg_len)
                    sigma = (1 if p.dir in (0, 2) else 0) + 2 * pick(B.G(b, 8 * tt + 2), 2)
                else:            # r3 T-6: off the hub the long side is not cut
                    p, al = hub, a_try
                    sigma = pick(B.G(b, 8 * tt + 2), 4)
                size = (al, d_) if sigma in (1, 3) else (d_, al)
                lo, hi = slide_range(p, size, sigma)
                s = lo + pick(B.G(b, 8 * tt + 4), hi - lo + 1)
                rc, _, m = attach(p.rc, size, sigma, 0, s)
                if fit(rc):
                    r = B.add_room(L, i, rc, 6, p, sigma, 0, m)
                    r.lots = max(1, (size[0] * size[1]) // HOLD_LOT_STEPS)
                    r.round = rnd_
                    stats["round2"] = stats.get("round2", 0) + rnd_
                    done = True
                    break
            if done:
                break
        if not done:
            cnt["rooms_dropped"] += 1
            stats["q_dropped"] = stats.get("q_dropped", 0) + 1


def _lay_strongroom(B, L, hub, legs, fit, cnt):
    """9.2 item 3: the vault 60 off the placed leg of largest tree depth (the later laid of equals), else off the hub."""
    t = B.t
    b = L.b(60)
    size = B.size_vault()
    p = hub
    for g in legs:
        if p is hub or g.depth >= p.depth:
            p = g
    for tt in range(t["attempts"]):
        sigma = pick(B.G(b, 8 * tt + 2), 4)
        lo, hi = slide_range(p, size, sigma)
        s = lo + pick(B.G(b, 8 * tt + 4), hi - lo + 1)
        rc, _, m = attach(p.rc, size, sigma, 0, s)
        if fit(rc):
            cnt["hold_strongrooms"] += 1
            return B.add_room(L, 60, rc, 8, p, sigma, 0, m)
    return None


def build_hold_r3(inp, st, cnt, floored):
    """P6-09d r3: H1 to H5 with H7 (7.4), H8 (5, 7.5, 8.1) and the strongroom of H10 (9.2 item 3), each by its switch;
    with the switches off the rows of build_hold_rich (r2 as built)."""
    t, pl, k = inp.t, st.pl, st.k
    s = st.owner_id
    C, O = pl.C, pl.O
    st.ax, st.ay, st.plan_id, st.part = pl.ax, pl.ay, pl.id, 0
    st.eu, st.ev = C
    st.facing = downhill(inp, (O[0] + C[0], O[1] + C[1]))
    st.road, st.entry, st.hidden = 0, 7, st.kit0["hidden"]
    B = Builder(k, st.style, t, inp.D, st.w, st.kap, cnt, 0)
    st.B = B
    width = 2 * B.sc(1)
    dk = DESCENT_KIND[k["descent"]]
    surf = [p for p in pl.parts if p["kind"] == 2]
    W = surf[0]["pts"] if surf else pl.foot
    m2 = min((p[0] - C[0]) ** 2 + (p[1] - C[1]) ** 2 for p in W)
    a = gate_hall_half(st.style["hall_m"], m2)
    st.a = a
    Lmax = t["quarter_levels_max"]
    forms, cellars, hitems = t["hold_forms"] == 1, t["hold_cellars"] == 1, t["hold_items"] == 1
    S = t["hold_sink_levels"] if t["hold_sink_levels"] > 0 else Lmax          # 5: the sink bound
    P = inp.sett[s]["pop"]
    rough = level_rough(5, k["shape"])
    levels = {}

    def level(idx):
        if idx not in levels:
            levels[idx] = Level(idx, 7 if idx == -1 else 8, 0)
            levels[idx].fam = 5
        return levels[idx]
    L1 = level(-1)
    below = [p for p in pl.parts if p["kind"] == 7 and p["below"]]
    r1 = Room(L1, 0, (0, 0, 0, 0), 1)
    r1.plan_rc = (C[0] - a, C[1] - a, C[0] + a, C[1] + a)
    r1.named = not any(p["use"] == 10 for p in below)
    served = {p["ref"] for p in pl.parts if p["kind"] == 11 and p["use"] == 1}
    halls = [p for p in below if p["seq"] in served]
    gal = [p for p in pl.parts if p["kind"] == 11 and p["use"] == 3]
    rows_of = {g["seq"]: [x for x in pl.parts if x["kind"] == 12 and x["ref"] == g["seq"]] for g in gal}
    # H2 with the sink bound
    cells = {kk: set() for kk in range(1, max(S, Lmax) + 1)}
    cells[1] |= rect_cover(r1.plan_rc)
    took = {}
    groups = [(p, []) for p in sorted(halls, key=lambda p: (hall_class(p["use"]), p["seq"]))] + \
        [(g, rows_of[g["seq"]]) for g in gal]
    for p, rows in groups:
        cov = set()
        for x in [p] + rows:
            cov |= part_cover(x)
        for kk in range(1, S + 1):
            if not (cov & cells[kk]):
                took[p["seq"]] = kk
                cells[kk] |= cov
                if kk > 1:
                    cnt["hold_sunk"] += 1
                break
        else:
            cnt["hold_unroomed"] += 1 + len(rows)
    # H1: the plan rooms
    by_part = {}
    plan_halls = []
    for p in halls:
        if p["seq"] not in took:
            continue
        r = Room(level(-took[p["seq"]]), 0, (0, 0, 0, 0), 4 if p["use"] in (11, 27, 30, 31) else 5)
        r.plan_rc, r.part = bbox(p["pts"]), p["seq"]
        r.named, r.seat = p["use"] == 10, p["use"] in (11, 27, 30, 31)
        plan_halls.append(r)
        by_part[p["seq"]] = r
    hall_rooms = [r1] + plan_halls
    gi = great_hall_order([((r.plan_rc[2] - r.plan_rc[0]) * (r.plan_rc[3] - r.plan_rc[1]), r.named, i)
                           for i, r in enumerate(hall_rooms)])
    hall_rooms[gi].role = 3
    gal_rooms = []
    for g in gal:
        if g["seq"] not in took:
            continue
        lv = -took[g["seq"]]
        r = Room(level(lv), 0, (0, 0, 0, 0), 16)
        r.plan_rc, r.part = bbox(g["pts"]), g["seq"]
        rws = []
        for x in rows_of[g["seq"]]:
            rr = Room(level(lv), 0, (0, 0, 0, 0), 6)
            rr.plan_rc, rr.part, rr.lots = bbox(x["pts"]), x["seq"], x["use"]
            rws.append((x, rr))
        gal_rooms.append((g, r, rws))
    qp = hold_levels_pop(t, P)
    if floored and qp < min(2, Lmax):
        qp = min(2, Lmax)
        cnt["hold_floored"] = 1
    Q = max([qp] + list(took.values()))
    st.q, st.qp = Q, qp
    n_r, n_g = hold_room_counts(t, P)
    st.n_r, st.n_g = n_r, n_g
    # 8.1: the hubs of all levels first, downward (in every mode: 9.2 item 3)
    top = Q if cellars else qp
    hs = hub_half(a, t["hold_hub_permille"])
    cap = max(1, a // 2)
    hubs, hub_at = {}, {}
    base_c = (0, 0)
    for kk in range(2, top + 1):
        L = level(-kk)
        L.rough = rough
        if forms:
            g_ = pick(B.S(4096 * L.lam + 4091, 0), 8)
            sh = t["hold_hub_shift_min"] + pick(B.S(4096 * L.lam + 4091, 1), t["hold_hub_shift_max"] - t["hold_hub_shift_min"] + 1)
            Wk = hub_shift(base_c, g_, sh)
            if rough:
                hf = den_half(cap, hs, pick(B.S(4096 * L.lam + 4089, 0), 3))
                hr = den_half(cap, hs, pick(B.S(4096 * L.lam + 4089, 1), 3))
            else:
                hf = hr = hewn_half(cap, hs, P >= t["quarter_pop_3"])
        else:
            Wk, hf, hr = (0, 0), hs, hs
        pc = cells.get(kk, set())
        for di, dj in hub_candidates(t["hold_hub_search"]):
            i, j = Wk[0] + di, Wk[1] + dj
            rc = (i - hf, j - hr, i + hf, j + hr)
            u0, v0, u1, v1 = room_rect((st.eu, st.ev), st.facing, rc)
            if not any((x, y) in pc for x in range(u0, u1) for y in range(v0, v1)):
                hubs[kk] = B.add_room(L, 0, rc, 5)
                hub_at[kk] = (i, j)
                hubs[kk].wanted = Wk
                base_c = (i, j)
                break
        else:
            cnt["hold_bare"] += 1
            continue
        if kk > qp:
            cnt["hold_cellar_levels"] += 1
    ent = Link(1, 0, -1, None, r1, [C], 0, width, plan_pts=True)
    r1.tlink = ent
    hub_link = {}
    prev = None
    for kk in sorted(hubs):
        hub = hubs[kk]
        src = prev if prev is not None else r1
        ln = Link(dk if src.level.index + kk == 1 else 5, src.level.index, -kk, src, hub, [hub.middle()], 0, width)
        hub.tlink, hub.up = ln, src
        hub_link[kk] = ln
        prev = hub
    # 8, 8.1: the links of the plan rooms; a sunk head on a hubbed level hangs from its hub by a passage (a join)
    joincov = {}
    plan_links = []
    joined = set()
    # 8.2 (r4): the chained joins of every hubbed level, before any link or leg
    chain_on = cellars and R4 and t.get("hold_join_chain", 0) == 1
    chained, join_order = {}, {}
    st.joins = []
    if chain_on:
        for kk in sorted(hubs):
            heads = []
            for r in plan_halls:
                if r.level.index == -kk:
                    part = pl.part(r.part)
                    heads.append(dict(kind="hall", room=r, pts=(centroid(part["pts"]),), cover=part_cover(part), rows=[],
                                      row_rooms=[]))
            for g, r, rws in gal_rooms:
                if r.level.index == -kk:
                    heads.append(dict(kind="gal", room=r, pts=(tuple(g["pts"][0]), tuple(g["pts"][-1])), cover=part_cover(g),
                                      rows=[part_cover(x) for x, _ in rws], row_rooms=[rr for _, rr in rws]))
            if not heads:
                continue
            tok_room = lambda tok, heads=heads, kk=kk: (hubs[kk] if tok[0] == "hub" else  # noqa: E731
                                                        heads[tok[1]]["room"] if tok[0] == "head" else
                                                        heads[tok[1]]["row_rooms"][tok[2]])
            join_order[kk] = []
            for j in chain_level(stored_rect(st, hubs[kk]), heads):
                b = heads[j["h"]]["room"]
                chained[b] = (tok_room(j["a"]), j["pts"])
                joincov.setdefault(kk, set()).update(j["cover"])
                join_order[kk].append(heads[j["h"]])
                st.joins.append(dict(j, level=-kk, b=b, a_room=tok_room(j["a"])))

    def join(b, Z, part):
        kk = -b.level.index
        H = hubs[kk]
        if b not in joined:
            joined.add(b)
            cnt["hold_joined"] += 1
        if chain_on:
            a_, pts_ = chained[b]
            return Link(3, -kk, -kk, a_, b, list(pts_), 0, width, part, plan_pts=True), a_
        N = join_point(Z, stored_rect(st, H))
        joincov.setdefault(kk, set()).update(join_cover(N, Z))
        return Link(3, -kk, -kk, H, b, [N, Z], 0, width, part, plan_pts=True), H
    for p in pl.parts:
        if p["kind"] == 11 and p["use"] in (1, 2):
            b = by_part.get(p["ref"])
            if b is None:
                continue
            lv = b.level.index
            src = r1
            if p["use"] == 2:
                ln = Link(7, lv, lv, b, b, [], 0, p["width"], p["seq"])
            elif lv == -1:
                ln = Link(7, -1, -1, r1, b, [], 0, p["width"], p["seq"])
            elif cellars and -lv in hubs:
                ln, src = join(b, centroid(pl.part(p["ref"])["pts"]), p["seq"])
            else:
                ln = Link(dk if lv == -2 else 5, -1, lv, r1, b, [centroid(pl.part(p["ref"])["pts"])], 0, width, p["seq"],
                          plan_pts=True)
            plan_links.append(ln)
            if p["use"] == 1 and b.tlink is None:
                b.tlink, b.up = ln, src
    gal_order = []
    for g, r, rws in gal_rooms:
        lv = r.level.index
        src = r1
        if lv == -1:
            ln = Link(7, -1, -1, r1, r, [], 0, g["width"], g["seq"])
        elif cellars and -lv in hubs:
            ln, src = join(r, g["pts"][0], 0)
        else:
            ln = Link(dk if lv == -2 else 5, -1, lv, r1, r, [g["pts"][0]], 0, width, plan_pts=True)
        r.tlink, r.up = ln, src
        plan_links.append(ln)
        gal_order.append(r)
        for x, rr in rws:
            ln = Link(7, lv, lv, r, rr, [], 0, x["width"], x["seq"])
            rr.tlink, rr.up = ln, r
            plan_links.append(ln)
            gal_order.append(rr)
    plan_order = plan_halls + gal_order
    if chain_on:      # 8.2 room order: the plan rooms of level -1 and of levels with no hub as r3; then the sunk groups
        stay = lambda r: -r.level.index not in join_order  # noqa: E731   (a hubbed level with a head is a key of join_order)
        plan_order = [r for r in plan_halls if stay(r)]
        for g, r, rws in gal_rooms:
            if stay(r):
                plan_order += [r] + [rr for _, rr in rws]
        for kk in sorted(join_order):
            for h_ in join_order[kk]:
                plan_order += [h_["room"]] + h_["row_rooms"]
        assert len(plan_order) == len(plan_halls) + len(gal_order) and len(set(plan_order)) == len(plan_order)
    st.halls_r3 = hall_rooms                  # 8.2: the great hall's tie and the first seat hall keep the r3 order
    plan_rooms = [r1] + plan_order
    # 7.4 to 7.5: the levels, downward
    T = reach_box((st.eu, st.ev), st.facing, [r.plan_rc for r in plan_rooms if r.level is L1])
    refs = row_refs(t, [rr.plan_rc for _, _, rws in gal_rooms for _, rr in rws], B.sc(k["room_max"]), B.sc(k["room_min"]))
    st.T, st.refs, st.forms, st.hub_at, st.level_stats = T, refs, {}, hub_at, {}
    depth = max([d for _, d in inp.warren.get(s, [])] + [0])
    sealed = bool(inp.wseal.get(s))
    gu_any = sealed and depth >= 1
    deepest = max(hubs) if hubs else None
    need_strong = hitems and deepest is not None and any(
        inp.prizes.get(y) and not (gu_any and inp.occupant(y)[0] in (2, 3)) for y in st.covered)
    st.strongroom = None
    last_form = None
    for kk in sorted(hubs):
        L, hub = levels[-kk], hubs[kk]
        blocked = cells.get(kk, set()) | joincov.get(kk, set())

        def fit(rc, L=L, blocked=blocked):
            if any(overlap(rc, r.rc) for r in L.rooms):
                return False
            u0, v0, u1, v1 = room_rect((st.eu, st.ev), st.facing, rc)
            return not any((x, y) in blocked for x in range(u0, u1) for y in range(v0, v1))
        stats = {}
        if kk <= qp:
            if forms:
                form = form_list(rough)[pick(B.S(4096 * L.lam + 4090, 0), 2)] if last_form is None else other_form(last_form)
                last_form = form
                st.forms[kk] = form
                lg = _lay_form(B, L, hub, fit, T, form, n_g, cnt)
                legs = lg.placed
                stats.update(lg.stats)
                stats["legs"] = sorted(lg.at)
                _lay_quarters(B, L, hub, legs, fit, refs, n_r, cnt, stats)
            else:
                legs = _lay_r2_rooms(B, L, hub, fit, n_r, n_g, cnt)
        else:                    # 7.5: a cellar level (only with hold_cellars 1): two legs of kit length, the chambers
            lg = _Legs(B, L, hub, fit, T, cnt)
            rho = pick(B.S(4096 * L.lam + 4092, 0), 4)
            for j in range(2):
                lg.lay(j, 1, hub, (rho + 2 * j) % 4, "c", 0, 0, "kit", e=0)
            legs = lg.placed
            for n in range(t["hold_cellar_rooms"]):
                _lay_ordinary(B, L, hub, legs, fit, 16 + n, 2, cnt)
        if need_strong and kk == deepest:
            st.strongroom = _lay_strongroom(B, L, hub, legs, fit, cnt)
        if forms and rough:
            B.loops(L, t["hold_rough_loops"], t["hold_rough_loop_permille"])
        else:
            B.loops(L)
        st.level_stats[kk] = stats
    # 8, 8.1: the order of rows
    rooms = [r1]
    links = [ent]
    if cellars:
        rooms += [hubs[kk] for kk in sorted(hubs)]
        links += [hub_link[kk] for kk in sorted(hubs)]
    rooms += plan_order
    links += plan_links
    for kk in sorted(hubs):
        L = levels[-kk]
        if cellars:
            rooms += L.rooms[1:]
        else:
            rooms += L.rooms
            links.append(hub_link[kk])
        links += [r.tlink for r in L.rooms[1:]]
        links += L.loops
    deepest_hub = hubs[deepest] if deepest is not None else None
    for kk in range(1, Q + 1):
        level(-kk)
    for idx, L in levels.items():
        L.rooms = [r for r in plan_rooms if r.level is L] + L.rooms

    # 10.5 the deep warren, below the quarter levels
    def ore_at(a_, b_):
        X, Y = st.to_map((a_, b_))
        return inp.ore(X, Y)
    prev_room, at = (deepest_hub if deepest_hub is not None else r1), (0, 0)
    prev_idx = prev_room.level.index
    delv = []
    for kk in range(1, depth + 1):
        idx = -max(Q, 1) - kk
        ev = [e for e, d in sorted(inp.warren.get(s, [])) if d >= kk]
        L = Level(idx, 9, 0, ev[0] if ev else 0)
        L.rough = rough
        sps = []
        if sealed and kk == depth:
            sps = [dict(role=10, size="main", rule="end", far=(7, "main"), lock=2, gate=0)]
        got = lay_mine(B, L, at, sps, ore_at)
        for sp, (g, f) in zip(sps, got):
            st.site_rooms[0] = dict(gate=g, horror=f, inh=f)
        if kk == 1:
            ln = Link(dk if prev_idx - idx == 1 else 5, prev_idx, idx, prev_room, L.entry, [C], 0, width, plan_pts=True)
        else:
            ln = Link(dk if prev_idx - idx == 1 else 5, prev_idx, idx, prev_room, L.entry, [at], 0, width)
        L.entry.tlink, L.entry.up = ln, prev_room
        L.in_link = ln
        prev_room, at, prev_idx = L.station, L.station.middle(), idx
        delv.append(L)
        levels[idx] = L
    for L in delv:
        links.append(L.in_link)
        for r in L.rooms:
            rooms.append(r)
            if r.tlink is not None and r.tlink.kind in (2, 3) and r.tlink.a is not None and r.tlink.a.level is L:
                links.append(r.tlink)
        links += L.loops
    for i, r in enumerate(rooms):
        r.seq = i + 1
    for i, ln in enumerate(links):
        ln.seq = i + 1
    st.rooms, st.links = rooms, links
    st.levels = [levels[i] for i in sorted(levels, reverse=True)]
    st.delv = delv


# --- 9.2 items 1 and 2: what history keeps in a hold ---------------------------------------------------------------------------
def hold_item_rows(inp, s, room_of_part, seat_room):
    """(room, kind, ref) in the order of 9.2: the copies and chronicles at the roomed plots of the hold's plan, by site;
    then the settlement's own (site 0, or for a chronicle its plain ruin site), in the first seat hall or the great hall."""
    out = []
    for x in sorted(inp.sites):
        if inp.cls.get(x, (0,))[0] != 3 or inp.sites[x]["settlement"] != s:
            continue
        plot = plot_of(inp, x)
        R = room_of_part.get(plot["seq"]) if plot is not None else None
        if R is None:
            continue
        out += [(R, 4, bid) for bid, _ in sorted(inp.books.get(x, []))]
        out += [(R, 5, cid) for cid in sorted(inp.chron.get(x, []))]
    out += [(seat_room, 4, bid) for bid in sorted(inp.sbooks.get(s, []))]
    for cid, site in sorted(inp.schron.get(s, [])):
        if site == 0 or (site in inp.sites and inp.sites[site]["settlement"] == s and inp.cls.get(site, (0,))[0] == 4):
            out.append((seat_room, 5, cid))
    return out


def hold_items_expected(inp, res, sid):
    """The (kind, ref) of 9.2 items 1 and 2 for hold sid, from the rows of structure_site and structure_room."""
    s = [r for r in res["structure"] if r[0] == sid][0]
    parts = {r[10] for r in res["structure_room"] if r[0] == sid and r[10] > 0}
    role = {r[0]: r for r in res["structure_site"]}
    out = []
    for x in sorted(inp.sites):
        r = role.get(x)
        if r is None or r[2] != 3 or r[3] != s[7] or r[4] not in parts:
            continue
        out += [(4, bid) for bid, _ in sorted(inp.books.get(x, []))] + [(5, cid) for cid in sorted(inp.chron.get(x, []))]
    out += [(4, bid) for bid in sorted(inp.sbooks.get(s[4], []))]
    for cid, site in sorted(inp.schron.get(s[4], [])):
        if site == 0 or (site in role and role[site][2] == 4 and inp.sites[site]["settlement"] == s[4]):
            out.append((5, cid))
    seen, uniq = set(), []
    for e in out:
        if e not in seen:
            seen.add(e)
            uniq.append(e)
    return uniq


# --- 15 (r3): the report lines; L-38: the header stays v19 -----------------------------------------------------------------------
def _tree_links(lk):
    """room seq -> its tree link row: the link of smallest seq, not the entrance or a burrow, with a != b, whose b it is."""
    tl = {}
    for x in lk:
        if x[2] not in (1, 8) and x[6] and x[7] and x[6] != x[7] and x[7] not in tl:
            tl[x[7]] = x
    return tl


def hold_report_lines_r3(res, lines):
    """The r2 lines with hold_rooms' and hold_wear's r3 counts, and the four new lines after hold_wear. From the rows
    and the meta counters alone, with any switch setting."""
    J = lambda xs: "/".join(str(x) for x in xs)  # noqa: E731
    meta = res["meta"]
    hold = {r[0]: r for r in res["structure"] if r[1] == 13}
    lk_of, rm_of = {h: [] for h in hold}, {h: [] for h in hold}
    for r in res["structure_room"]:
        if r[0] in hold:
            rm_of[r[0]].append(r)
    for x in res["structure_link"]:
        if x[0] in hold:
            lk_of[x[0]].append(x)
    lkind = {(x[0], x[1]): x[2] for x in res["structure_level"]}
    plan_c = added_c = blocked = hubbed = turned = from1 = fallen = broken = nothub = 0
    legs = others = 0
    for h in sorted(hold):
        rm, lk = rm_of[h], lk_of[h]
        by = {r[1]: r for r in rm}
        tl = _tree_links(lk)
        ways = sum(1 for b, x in tl.items() if x[3] == 3 and by[x[6]][4] != 2 and by[b][4] != 2)
        blocked += ways
        added = [r for r in rm if r[10] == 0 and r[1] != 1 and lkind[(h, r[2])] in (7, 8)]
        legs += sum(1 for r in added if r[3] == 16)
        others += sum(1 for r in added if r[3] in (6, 2, 8))
        plan_c += sum(1 for r in rm if r[10] > 0 and r[4] == 2)
        added_c += sum(1 for r in added if r[4] == 2)
        for lv in sorted({r[2] for r in added if lkind[(h, r[2])] == 8 and r[3] == 5}):
            hubbed += 1
            if any(r[2] == lv and r[3] == 16 and r[1] in tl and by[tl[r[1]][6]][3] == 16 and by[tl[r[1]][6]][10] == 0
                   for r in added):
                turned += 1
        from1 += sum(1 for r in rm if r[10] > 0 and r[2] < -1 and r[1] in tl and tl[r[1]][6] == 1)
        for r in rm:          # 15 (r4): joined heads whose join's a is not a hub
            if r[10] > 0 and r[1] in tl and tl[r[1]][2] == 3:
                a_ = by[tl[r[1]][6]]
                if not (a_[3] == 5 and a_[10] == 0 and lkind[(h, a_[2])] == 8):
                    nothub += 1
        if hold[h][20] >= 2:
            fallen += 1
            broken += 1 if (ways or any(r[4] == 2 for r in rm)) else 0
    items = [x for x in res["structure_item"] if x[0] in hold]
    out = list(lines)
    parts = out[0].split(" = ")[1].split("/")
    out[0] = "hold_rooms = " + J(parts[:3] + [legs, others])
    out[4] = out[4] + "/" + J([plan_c, blocked])
    out += ["hold_shape = " + J([hubbed, turned, meta["structures.hold_cellar_levels"]]),
            "hold_joins = " + J([meta["structures.hold_joined"], from1] + ([nothub] if R4 else [])),
            "hold_breaks = " + J([fallen, broken, meta["structures.hold_wear_floor"]]),
            "hold_items = " + J([len({x[0] for x in items}), sum(1 for x in items if x[3] in (4, 5)),
                                 meta["structures.hold_strongrooms"]])]
    return out


# --- 17 (r3): invariants 10 to 16 by an independent scan of the rows ---------------------------------------------------------
def hold_invariants_r3(inp, res, stats=None):
    """Problems of invariants 10, 12 to 16 (and what the rows show of 11) under the tuning of inp; `d<n>: ...`. (r4) With
    hold_join_chain 1 also 17 to 19 and the amended 10 and 12; `stats` (a dict) then gains what RH15 counts of the joins."""
    P = []
    t = inp.t
    if t.get("hold_rich", 0) != 1:
        return P
    cellars, forms, hitems, wear2 = (t["hold_cellars"] == 1, t["hold_forms"] == 1, t["hold_items"] == 1, t["hold_wear"] == 2)
    chain = R4 and cellars and t.get("hold_join_chain", 0) == 1
    den_min = t.get("hold_den_deep_min", 1) if R4 else 1
    if stats is None:
        stats = {}
    S = t["hold_sink_levels"] if t["hold_sink_levels"] > 0 else t["quarter_levels_max"]
    lkind = {(x[0], x[1]): x[2] for x in res["structure_level"]}
    bare_seen = joined_seen = strong_seen = 0
    for s in res["structure"]:
        if s[1] != 13:
            continue
        sid = s[0]
        parts = inp.plan[s[4]].parts
        kind_of = lambda seq: parts[seq - 1]["kind"] if 1 <= seq <= len(parts) else 0  # noqa: E731
        rm = [r for r in res["structure_room"] if r[0] == sid]
        lk = [x for x in res["structure_link"] if x[0] == sid]
        it = [x for x in res["structure_item"] if x[0] == sid]
        by = {r[1]: r for r in rm}
        tl = _tree_links(lk)
        quarter = sorted({x[1] for x in res["structure_level"] if x[0] == sid and x[2] == 8}, reverse=True)
        hub_of = {}
        for r in rm:
            if r[10] == 0 and r[3] == 5 and r[1] != 1 and lkind[(sid, r[2])] == 8:
                hub_of.setdefault(r[2], r)
        # 16: the level indices; no group is unroomed while a level -1 .. -S is free for it
        if any(not -9 <= x[1] <= -1 for x in res["structure_level"] if x[0] == sid):
            P.append("d16: x%d a level outside -9..-1" % sid)
        if any(lv < -S for lv in quarter) or quarter != list(range(-2, -2 - len(quarter), -1)):
            P.append("d16: x%d quarter levels %s against the sink bound %d" % (sid, quarter, S))
        used_parts = {r[10] for r in rm if r[10] > 0}
        cov = {}
        for r in rm:
            if r[1] == 1 or r[10] > 0:
                cov.setdefault(-r[2], set()).update(rect_cover(r[5:9]) if r[10] == 0 else part_cover(parts[r[10] - 1]))
        served = {p["ref"] for p in parts if p["kind"] == 11 and p["use"] == 1}
        for p in parts:
            head = (p["kind"] == 7 and p["below"] and p["seq"] in served) or (p["kind"] == 11 and p["use"] == 3)
            if not head or p["seq"] in used_parts:
                continue
            c = part_cover(p)
            if p["kind"] == 11:
                for x in parts:
                    if x["kind"] == 12 and x["ref"] == p["seq"]:
                        c |= part_cover(x)
            free = [kk for kk in range(1, S + 1) if not (c & cov.get(kk, set()))]
            if free:
                P.append("d16: x%d part %d is unroomed while level -%d is free" % (sid, p["seq"], free[0]))
        # 10: a hub on every level that holds a room (bare levels apart); sunk heads hang from the hub; one way down
        heads = [r for r in rm if r[10] > 0 and r[2] < -1 and (kind_of(r[10]) == 7 or kind_of(r[10]) == 11)]
        if cellars:
            for lv in quarter:
                if lv not in hub_of and any(r[2] == lv for r in rm):
                    bare_seen += 1
            for r in heads:
                x = tl.get(r[1])
                H = hub_of.get(r[2])
                if H is None:
                    if x is None or x[6] != 1 or x[2] not in (4, 5, 6):
                        P.append("d10: x%d sunk room %d of a level with no hub does not hang from room 1" % (sid, r[1]))
                    continue
                joined_seen += 1
                pts = decode_points(x[12]) if x is not None else []
                if chain:
                    continue      # 8.2: the joins of this level are scanned below (invariants 10 as amended, 17, 18)
                if x is None or x[2] != 3 or x[6] != H[1] or x[4] != r[2] or x[5] != r[2] or len(pts) != 2:
                    P.append("d10: x%d sunk room %d does not hang from the hub of its level by a passage" % (sid, r[1]))
                    continue
                Z = centroid(parts[r[10] - 1]["pts"]) if kind_of(r[10]) == 7 else parts[r[10] - 1]["pts"][0]
                if pts != [join_point(Z, H[5:9]), Z]:
                    P.append("d10: x%d the join of room %d has other points" % (sid, r[1]))
            if chain:
                P += chain_scan(sid, parts, rm, lk, tl, hub_of, s[22] in (2, 4), stats)
            down = [x for x in lk if x[2] in (4, 5, 6) and x[6] == 1 and x[5] in hub_of]
            if len(down) > 1:
                P.append("d10: x%d room 1 has %d ways down to hubbed levels" % (sid, len(down)))
        # 12: join covers, legs, room sizes
        for lv, H in sorted(hub_of.items()):
            jc = set()
            for x in lk:
                if x[2] == 3 and x[4] == lv and x[7] in by and by[x[7]][10] > 0:
                    pts = decode_points(x[12])
                    if chain:
                        if chain_straight(pts):
                            for q in polyline_walk(pts):
                                jc.update(chain_block(q))
                    elif len(pts) == 2:
                        jc |= join_cover(pts[0], pts[1])
            for r in rm:
                if r[2] != lv or r[10] != 0 or r is H:
                    continue
                if jc and (rect_cover(r[5:9]) & jc):
                    P.append("d12: x%d room %d lies on a join" % (sid, r[1]))
                w_, h_ = (r[7] - r[5]) // STEP, (r[8] - r[6]) // STEP
                if r[3] == 16 and (min(w_, h_) != 1 or max(w_, h_) > t["hold_leg_max"]) and forms:
                    P.append("d12: x%d leg %d is %d by %d steps" % (sid, r[1], w_, h_))
                if r[3] == 16 and min(w_, h_) != 1:
                    P.append("d12: x%d leg %d is not one step wide" % (sid, r[1]))
                A, D = (t["hold_row_long_max"] * 12) // 10, (t["hold_row_deep_max"] * 12) // 10
                D = max(D, den_min)           # 17 (r4), invariant 12 as amended: the den bound may win
                if forms and r[3] == 6 and not ((w_ <= A and h_ <= D) or (h_ <= A and w_ <= D)):
                    P.append("d12: x%d quarter room %d is %d by %d steps" % (sid, r[1], w_, h_))
                if R4 and forms and r[3] == 6 and s[22] in (2, 4):       # 19: a den's least depth (and RH13's hard floor)
                    stats["dens"] = stats.get("dens", 0) + 1
                    stats["dens_shallow"] = stats.get("dens_shallow", 0) + (1 if min(w_, h_) <= 2 else 0)
                    stats["dens_strip"] = stats.get("dens_strip", 0) + (1 if min(w_, h_) < 2 else 0)
                    if den_min <= 2 and min(w_, h_) < den_min:
                        P.append("d19: x%d den %d is %d by %d steps, under %d" % (sid, r[1], w_, h_, den_min))
                if (r[3] == 6) != (r[11] >= 1) or (r[3] in (2, 8) and r[11] != 0):
                    P.append("d12: x%d room %d of role %d holds %d dwellings" % (sid, r[1], r[3], r[11]))
        # 13, 14: wear
        kept = {1}
        for x in it:
            r_ = x[2]
            while r_ and r_ not in kept:
                kept.add(r_)
                r_ = tl[r_][6] if r_ in tl else 0
        kids = {}
        for b, x in tl.items():
            kids.setdefault(x[6], []).append(b)

        def has_kept(r_):
            return r_ in kept or any(has_kept(c_) for c_ in kids.get(r_, []))
        for r_ in sorted(kept):
            if by[r_][4] == 2:
                P.append("d14: x%d kept room %d is collapsed" % (sid, r_))
            if r_ in tl and tl[r_][3] == 3:
                P.append("d14: x%d the tree link of kept room %d is blocked" % (sid, r_))
        hall = lambda r: r[1] == 1 or (r[10] > 0 and kind_of(r[10]) == 7)  # noqa: E731
        for r in rm:
            if r[4] == 2 and hall(r):
                P.append("d6: x%d hall %d is collapsed" % (sid, r[1]))
        if wear2 and s[20] >= 2:
            if not any(r[4] in (1, 2) for r in rm):
                P.append("d13: x%d (decay %d) shows no damaged or collapsed room" % (sid, s[20]))
            broke = any(r[4] == 2 for r in rm) or any(x[3] == 3 and by[x[6]][4] != 2 and by[b][4] != 2 for b, x in tl.items())
            if not broke:
                loose = [r[1] for r in rm if not hall(r) and r[1] not in kept]
                ways = [b for b, x in tl.items() if not has_kept(b) and
                        (x[2] == 3 or (x[2] == 7 and by[b][10] > 0 and by[b][3] == 16))]
                if loose or ways:
                    P.append("d13: x%d (decay %d) has no break though room %s or way to room %s may break" % (
                        sid, s[20], loose[:1], ways[:1]))
        # 15: at most one strongroom, on the deepest hubbed level, and then every prize not in a horror's chamber is in it
        vaults = [r for r in rm if r[3] == 8 and r[10] == 0 and lkind[(sid, r[2])] == 8]
        strong_seen += len(vaults)
        if len(vaults) > 1 or (vaults and (not hitems or not hub_of or vaults[0][2] != min(hub_of))):
            P.append("d15: x%d strongrooms %s" % (sid, [v[1] for v in vaults]))
        elif vaults:
            for x in it:
                if x[3] == 3 and x[2] != vaults[0][1] and by[x[2]][3] != 7:
                    P.append("d15: x%d prize item %d lies outside the strongroom" % (sid, x[1]))
        if len({(x[3], x[4]) for x in it if x[3] in (4, 5)}) != sum(1 for x in it if x[3] in (4, 5)):
            P.append("d15: x%d names a copy or chronicle twice" % sid)
        if hitems:
            have = [(x[3], x[4]) for x in it]
            want = hold_items_expected(inp, res, sid)
            for e in want:
                if have.count(e) != 1:
                    P.append("d15: x%d holds the item %d/%d %d times" % (sid, e[0], e[1], have.count(e)))
            covered = [r[0] for r in res["structure_site"] if r[1] == sid and r[2] in (1, 2)]
            own = {(4, b) for y in covered for b, _ in inp.books.get(y, [])} | {(5, c) for y in covered for c in inp.chron.get(y, [])}
            for e in have:
                if e[0] in (4, 5) and e not in own and e not in want:
                    P.append("d15: x%d item %d/%d names no row of 9.2" % (sid, e[0], e[1]))
    meta = res["meta"]
    if cellars and bare_seen > meta["structures.hold_bare"]:
        P.append("d10: %d levels hold rooms and no hub against hold_bare %d" % (bare_seen, meta["structures.hold_bare"]))
    if joined_seen != meta["structures.hold_joined"]:
        P.append("d10: %d sunk heads hang from a hub against hold_joined %d" % (joined_seen, meta["structures.hold_joined"]))
    if strong_seen != meta["structures.hold_strongrooms"]:
        P.append("d15: %d strongrooms against hold_strongrooms %d" % (strong_seen, meta["structures.hold_strongrooms"]))
    return P


def hold_invariants_built(res):
    """What only the reference's own structures show (ST14 proves them for the engine): invariant 11, the forms and the
    hub centres; and the length bound of a leg against its drawn length."""
    P = []
    for st in res["S"]:
        if st.owner_type != 4 or not hasattr(st, "forms"):
            continue
        t = st.B.t
        fs = [st.forms[kk] for kk in sorted(st.forms)]
        if any(x == y for x, y in zip(fs, fs[1:])):
            P.append("d11: x%d two population levels share a form %s" % (st.id, fs))
        if t["hold_forms"] == 1:
            prev = (0, 0)
            for kk in sorted(st.hub_at):
                hub = [r for r in st.rooms if r.level.index == -kk and r.role == 5 and r.part == 0][0]
                Wk = hub.wanted
                if max(abs(Wk[0] - prev[0]), abs(Wk[1] - prev[1])) < t["hold_hub_shift_min"]:
                    P.append("d11: x%d the hub of level -%d was sought too near the hub above" % (st.id, kk))
                prev = st.hub_at[kk]
    return P


# --- 19.1: unit vectors --------------------------------------------------------------------------------------------------------
def r3_vectors():
    L = []
    boxes = (("odd_negative", (3, -5), ((-11, -9, 7, 4), (9, -3, 20, 1))), ("one_room", (0, 0), ((-10, -10, 10, 10),)),
             ("offset", (-7, 2), ((-30, -1, -9, 13), (-3, -17, 8, 5), (1, 9, 2, 40))))
    for name, en, rects in boxes:
        for facing in range(4):
            L.append("reach_box %s facing %d en %d %d rects %s : %d %d %d %d" % (
                (name, facing, en[0], en[1], " ".join("%d,%d,%d,%d" % r for r in rects)) + reach_box(en, facing, rects)))
    T = (-10, -6, 12, 9)
    for name, p in (("inside", (-2, -2, 2, 2)), ("on_edge", (-10, -6, 12, 9)), ("outside", (-14, -9, 15, 11)),
                    ("corner", (10, 7, 14, 12)), ("leg", (2, 0, 9, 1))):
        L.append("reach %s T %d %d %d %d p %d %d %d %d : %s" % ((name,) + T + p + (" ".join(str(reach(T, p, dl)) for dl in range(4)),)))
    t = dict(ABSENT_R3)
    for e in (0, 1, 20, 4097):
        for rp in (500, 1000, 1500):
            for pm, base in ((300, 2), (700, 6), (1000, 19), (1000, 64)):
                L.append("len e %d reach_permille %d pm %d base %d leg_max 40 : %d" % (
                    e, rp, pm, base, hold_len(dict(t, hold_reach_permille=rp), e, pm, base)))
    for mx in (8, 64):
        for e, base in ((4097, 2), (20, 2), (3, 70)):
            L.append("len e %d reach_permille 1000 pm 1000 base %d leg_max %d : %d" % (e, base, mx, hold_len(dict(t, hold_leg_max=mx), e, 1000, base)))
    for length in (2, 7):
        for dp in range(4):
            L.append("far_end length %d dir %d : %d" % (length, dp, far_end_slide(length, dp)))
    for g in range(8):
        for s in (0, 5, 10, 16):
            L.append("hub_shift base 3 -4 dir %d steps %d : %d %d" % ((g, s) + hub_shift((3, -4), g, s)))
    for cap, hs in ((1, 1), (5, 1), (5, 3), (3, 3), (7, 6), (2, 4)):
        L.append("den_half cap %d hs %d : %s hewn %d %d" % (cap, hs, " ".join(str(den_half(cap, hs, u)) for u in range(3)),
                                                          hewn_half(cap, hs, False), hewn_half(cap, hs, True)))
    for f in (1, 2, 3, 4):
        L.append("other_form %d : %d" % (f, other_form(f)))
    L.append("form_list hewn %d %d rough %d %d" % (form_list(False) + form_list(True)))
    for side in range(4):
        for ep, em in ((5, 2), (2, 5), (4, 4), (0, 0)):
            L.append("turn side %d e_plus %d e_minus %d : %d %d" % (side, ep, em, turn_dir(side, ep, em, 0), turn_dir(side, ep, em, 1)))
    for t0 in range(4):
        L.append("turn_arm1 turn0 %d : %d" % (t0, (t0 + 2) % 4))
    for xs in ((7,), (4, 9), (9, 4), (5, 1, 12, 3, 8), (2, 2, 2, 2, 2)):
        L.append("lower_median %s : %d" % (" ".join(map(str, xs)), lower_median(list(xs))))
    rowsets = (("none", ()), ("one", ((0, 0, 26, 6),)), ("tall", ((5, 5, 11, 31),)), ("big", ((0, 0, 90, 40), (0, 0, 60, 20))),
               ("tiny", ((0, 0, 1, 1),)), ("five", ((0, 0, 20, 10), (0, 0, 28, 7), (0, 0, 6, 26), (0, 0, 13, 9), (0, 0, 40, 12))))
    for name, rows in rowsets:
        for lm, dm in ((16, 6), (2, 1), (32, 16)):
            for kl, kd in ((9, 2), (40, 30)):
                rl, rd = row_refs(dict(t, hold_row_long_max=lm, hold_row_deep_max=dm), list(rows), kl, kd)
                L.append("row_refs %s rows %s long_max %d deep_max %d kit %d %d : %d %d" % (
                    name, " ".join("%d,%d,%d,%d" % r for r in rows) or "-", lm, dm, kl, kd, rl, rd))
    for rl, rd in ((16, 6), (2, 1), (9, 3), (32, 16), (13, 5)):
        for u0, u1 in ((0, 0), (700, 600), (350, 300)):
            a_, d_ = quarter_size(rl, rd, u0, u1)
            L.append("quarter_size ref %d %d draws %d %d : %d %d half %d cut3 %d" % (rl, rd, u0, u1, a_, d_, max(2, a_ // 2), min(a_, 3)))
    rc = (10, 20, 18, 26)
    for name, Z in (("west", (2, 23)), ("east", (30, 22)), ("north", (14, 5)), ("south", (12, 40)), ("inside", (13, 24)),
                    ("corner_nw", (0, 0)), ("corner_se", (25, 31)), ("corner_ne", (19, 19)), ("corner_sw", (9, 27)),
                    ("on_far_edge", (18, 26)), ("on_near_edge", (10, 20))):
        L.append("join_point %s rect %d %d %d %d Z %d %d : %d %d" % ((name,) + rc + Z + join_point(Z, rc)))
    for name, N, Z in (("zero_length", (4, 4), (4, 4)), ("along_y", (4, 4), (4, 7)), ("skew", (0, 0), (3, 2))):
        cs = join_cover(N, Z)
        L.append("join_cover %s %d %d %d %d : %d %s" % ((name,) + N + Z + (len(cs), _cells_text(cs))))
    for seed in (0, 42):       # 11 (r3): the level keys 4089 to 4091 and the keys of a leg, a quarter room and the strongroom
        D = Draws(seed)
        for kap, k_ in ((1, 2), (12, 3), (12, 5)):
            lam = LAMBDA_OFF - k_
            for key, sub, n in ((4089, 0, 3), (4089, 1, 3), (4090, 0, 2), (4091, 0, 8), (4091, 1, 6), (4092, 0, 4)):
                u = D.S(101, kap, 4096 * lam + key, sub)
                L.append("draw shape seed %d w 101 kappa %d b %d k %d : %d pick%d %d" % (seed, kap, 4096 * lam + key, sub, u, n, pick(u, n)))
            for i in (1, 7, 12, 16, 31, 60):
                for sub in (0, 1, 2, 3):
                    u = D.S(101, kap, 4096 * lam + i, sub)
                    L.append("draw shape seed %d w 101 kappa %d b %d k %d : %d pick2 %d pick601 %d pick701 %d" % (
                        seed, kap, 4096 * lam + i, sub, u, pick(u, 2), pick(u, 601), pick(u, 701)))
            for i in (16, 60):
                for sub in (1, 2, 4, 9, 10, 12):
                    u = D.G(101, kap, 4096 * lam + i, sub)
                    L.append("draw grow seed %d w 101 kappa %d b %d k %d : %d pick2 %d pick4 %d" % (
                        seed, kap, 4096 * lam + i, sub, u, pick(u, 2), pick(u, 4)))
    return L


# --- a debug aid: what a hand grid lays -----------------------------------------------------------------------------------------
def hold_facts_text(inp, res):
    out = []
    m = res["meta"]
    out.append("  counters " + " ".join("%s=%d" % (c[5:], m["structures." + c]) for c in COUNTERS_060 + COUNTERS_R3 + ("rooms_dropped",))
               .replace("s_dropped", "dropped"))
    for st in res["S"]:
        if st.owner_type != 4:
            continue
        out.append("  x%d s%d pop %d decay %d rough %d T %s refs %s forms %s great %d items %s floor %s" % (
            st.id, st.owner_id, inp.sett[st.owner_id]["pop"], st.decay, 1 if st.k["shape"] in (2, 4) else 0,
            getattr(st, "T", None), getattr(st, "refs", None), getattr(st, "forms", None),
            [r.seq for r in st.rooms if r.role == 3][0], [(i.room.seq, i.kind, i.ref) for i in st.items],
            getattr(st, "wear_floor", None)))
        for L in st.levels:
            rs = [r for r in st.rooms if r.level is L]
            out.append("   level %d kind %d: %s" % (L.index, L.kind, " ".join(
                "%d:%s%s%s" % (r.seq, {1: "gate", 3: "GREAT", 4: "seat", 5: "hub" if r.part == 0 else "hall", 16: "leg" if r.part == 0 else "gal",
                                        6: "q" if r.part == 0 else "row", 2: "ch", 8: "VAULT"}.get(r.role, "r%d" % r.role),
                               ("(%dx%d%s)" % (r.wf, r.wr, "" if not hasattr(r, "l0") else "/l0=%d a%d.%d" % (r.l0, getattr(r, "arm", -1), getattr(r, "leg", 0))))
                               if r.part == 0 and r.seq != 1 else "(p%d)" % r.part, "" if r.state == 0 else "!%d" % r.state) for r in rs)))
            out.append("     stats %s second_round %d" % (getattr(st, "level_stats", {}).get(-L.index), sum(getattr(r, "round", 0) for r in rs)))
        for j in getattr(st, "joins", []):
            out.append("   join level %d b %d a %d e %d p %d c %d D %d i %d pts %s%s%s" % (
                j["level"], j["b"].seq, j["a_room"].seq, j["e"], j["p"], j["c"], j["D"], j["i"],
                " ".join("%d,%d" % q for q in j["pts"]), " FORCED" if j["forced"] else "",
                (" passed %s" % (j["passed"],)) if j["passed"] else ""))
        out.append("   links " + " ".join("%d:k%d %s>%s%s%s" % (ln.seq, ln.kind, ln.a.seq if ln.a else 0, ln.b.seq if ln.b else 0,
                                                             "" if ln.state == 0 else "!%d" % ln.state, "" if not ln.part else "p%d" % ln.part)
                                         for ln in st.links))
    return "\n".join(out)


def r3_grid_facts(names=None):
    G = parse_grids(holds_grids_text())
    for name, inp in G.items():
        if names and name not in names:
            continue
        res = derive(inp)
        print("grid %s" % name)
        print(hold_facts_text(inp, res))
        bad = invariants(inp, res) + hold_invariants_built(res) + (hold_invariants_built_r4(res) if R4 else [])
        for b in bad[:5]:
            print("  PROBLEM " + b)


# --- 19.1: the r3 hand grids ---------------------------------------------------------------------------------------------------
R3_OFF = ["tuning hold_forms 0", "tuning hold_cellars 0", "tuning hold_sink_levels 0", "tuning hold_items 0"]
R3_SEEDS = dict(form_cross=1, form_spine=2, form_burrow=1, form_run=2, burrow_two_arms=1, leg_quarter=7, arm_drops=45,
                quarter_second_round=32, fallen_floor=15, fallen_gallery=3, fallen_tunnel=5, fallen_gate_and_seat=1)   # by search


def r3_off_lines(lines):
    """The lines that give a grid r2's rules under use_060_r3(): the switches off and hold_wear 1 (0 where the grid says)."""
    return R3_OFF + ([] if "tuning hold_wear 0" in lines else ["tuning hold_wear 1"])


def r3_grid_defs():
    """name -> lines. Each grid runs with the shipped r3 switches (hold_forms 1, hold_cellars 1, hold_sink_levels 5,
    hold_items 1, hold_wear 2) unless a `tuning` line says otherwise; hold_floor is 0 in all of them."""
    def base(key=None, extra=(), seed=None):
        L = ["seed %d" % (R3_SEEDS.get(key, 7) if seed is None else seed), "end_year 6000", "map 24", "decay_years 300 1000 2500"]
        L += ["race %d %s %d %d %d %d" % r for r in GRID_RACES]
        L += ["civ %d %d" % (i, i) for i in range(1, 7)]
        return L + list(extra) + ["tuning hold_floor 0"]
    warren = [(7, 11, 0, 0, 1, _sq(26, 0, 6)), (11, 1, 2, 2, 0, [(0, 0), (26, 0)]),
              (11, 3, 2, 0, 0, [(0, -12), (0, -44)]), (12, 6, 0, 4, 0, [(1, -40), (7, -40), (7, -14), (1, -14)]),
              (12, 5, 0, 4, 0, [(-7, -40), (-1, -40), (-1, -14), (-7, -14)]),
              (11, 3, 2, 0, 0, [(-12, 0), (-44, 0)]), (12, 7, 0, 7, 0, [(-40, 1), (-14, 1), (-14, 7), (-40, 7)])]
    dwarf = [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 11, 0, 0, 1, _sq(0, 32, 7)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]),
             (11, 1, 3, 3, 0, [(0, 0), (0, 32)]), (11, 3, 3, 0, 0, [(0, -18), (0, -50)]),
             (12, 6, 0, 6, 0, [(2, -48), (9, -48), (9, -20), (2, -20)]),
             (12, 6, 0, 6, 0, [(-9, -48), (-2, -48), (-2, -20), (-9, -20)]),
             (11, 3, 3, 0, 0, [(-18, 0), (-50, 0)]), (12, 8, 0, 9, 0, [(-48, 2), (-20, 2), (-20, 9), (-48, 9)])]
    G = {}
    # 7.4: one grid per form
    G["r3_form_cross"] = base("form_cross", _hold(1, 3, 3000, dwarf))
    G["r3_form_spine"] = base("form_spine", _hold(1, 3, 3000, dwarf))
    G["r3_form_burrow"] = base("form_burrow", _hold(1, 2, 3000, warren))
    G["r3_form_run"] = base("form_run", _hold(1, 2, 3000, warren))
    G["r3_burrow_two_arms"] = base("burrow_two_arms", _hold(1, 2, 1500, warren))
    G["r3_warren_4959"] = base(None, _hold(1, 2, 4959, warren))
    # a ring of four sunk halls leaves the hub of level -2 a hole of 44 m: legs are cut, arms and rooms drop
    ring = [(7, u, 0, 0, 1, p) for u, p in zip((10, 11, 27, 30), _bars(22, 40))] + \
        [(7, u, 0, 0, 1, p) for u, p in zip((20, 21, 22, 23), _bars(22, 40))] + \
        [(11, 1, 3, 2 + i, 0, [(0, 0), (0, 1)]) for i in range(8)]
    G["r3_leg_quarter"] = base("leg_quarter", _hold(1, 3, 1500, ring))
    G["r3_arm_drops"] = base("arm_drops", _hold(1, 2, 3000, ring))
    G["r3_quarter_second_round"] = base("quarter_second_round", _hold(1, 3, 1500, ring))
    G["r3_no_lot_row"] = base(None, _hold(1, 3, 1500, [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 11, 0, 0, 1, _sq(0, 32, 7)),
                                                       (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (0, 32)])]))
    # 8.1: joins
    G["r3_sunk_gallery_joined"] = base(None, _hold(1, 3, 1500, [
        (7, 11, 0, 0, 1, _sq(30, 0, 8)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 3, 3, 0, 0, [(30, -30), (30, 30)]),
        (12, 4, 0, 4, 0, [(32, -28), (38, -28), (38, -12), (32, -12)]),
        (12, 3, 0, 4, 0, [(32, 12), (38, 12), (38, 28), (32, 28)])]))
    G["r3_sunk_hall_two_tunnels"] = base(None, _hold(1, 3, 1500, [
        (7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 20, 0, 0, 1, _sq(34, 4, 6)), (7, 11, 0, 0, 1, _sq(-30, 0, 7)),
        (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (34, 4)]), (11, 1, 3, 4, 0, [(0, 0), (-30, 0)]),
        (11, 1, 3, 3, 0, [(0, 0), (34, 10)]), (11, 2, 3, 3, 0, [(30, 0), (34, 4)])]))
    stacked = [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 20, 0, 0, 1, _sq(34, 4, 6)), (7, 11, 0, 0, 1, _sq(-30, 0, 7)),
               (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (34, 4)]), (11, 1, 3, 4, 0, [(0, 0), (-30, 0)])]
    G["r3_cellar_400"] = base(None, _hold(1, 3, 400, stacked))
    four = [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 20, 0, 0, 1, _sq(34, 4, 6)), (7, 21, 0, 0, 1, _sq(28, -3, 5)),
            (7, 22, 0, 0, 1, _sq(31, 2, 4)), (7, 11, 0, 0, 1, _sq(-30, 0, 7)),
            (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (34, 4)]), (11, 1, 3, 4, 0, [(0, 0), (28, -3)]),
            (11, 1, 3, 5, 0, [(0, 0), (31, 2)]), (11, 1, 3, 6, 0, [(0, 0), (-30, 0)])]
    G["r3_sink_level_4"] = base(None, _hold(1, 3, 800, four))
    G["r3_sink_level_4_off"] = base(None, _hold(1, 3, 800, four) + ["tuning hold_sink_levels 0"])
    G["r3_cellar_bare"] = base(None, _hold(1, 3, 400, [
        (7, 10, 0, 0, 1, _sq(0, 0, 34)), (7, 11, 0, 0, 1, _sq(-48, 0, 6)), (11, 1, 3, 2, 0, [(0, 0), (4, 0)]),
        (11, 1, 3, 3, 0, [(0, 0), (-48, 0)])]) + ["tuning hold_hub_search 0"])
    G["r3_join_crosses_plan_room"] = base(None, _hold(1, 3, 400, [
        (7, 20, 0, 0, 1, _sq(30, 0, 5)), (7, 21, 0, 0, 1, _sq(48, 0, 5)), (7, 22, 0, 0, 1, _sq(30, 2, 4)),
        (7, 23, 0, 0, 1, _sq(48, 2, 4)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (48, 0)]),
        (11, 1, 3, 4, 0, [(0, 0), (30, 2)]), (11, 1, 3, 5, 0, [(0, 0), (48, 2)])]) + [
        "tuning hold_hub_shift_min 0", "tuning hold_hub_shift_max 0"])
    # 9.1: wear
    G["r3_fallen_floor"] = base("fallen_floor", _hold(1, 2, 400, warren, founded=1000, ruined=5400, ending=3))
    ruin = ["site 1 15 12 12 1 3 3000 - 0 181", "dungeon 1 0 0 6 91 1", "prize 91 1 4 0"]
    G["r3_fallen_gallery"] = base("fallen_gallery", _hold(1, 2, 400, warren, founded=1000, ruined=3000, ending=1))
    G["r3_fallen_tunnel"] = base("fallen_tunnel", _hold(1, 2, 400, warren, founded=1000, ruined=3000, ending=1))
    G["r3_fallen_gate_and_seat"] = base("fallen_gate_and_seat", _hold(1, 3, 400, [
        (7, 11, 0, 0, 1, _sq(30, 0, 8)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)])], founded=1000, ruined=5400, ending=3))
    # four sunk plot halls close the hub of the cellar level in (no leg fits), each holds a copy or a roll: nothing may break
    G["r3_fallen_all_kept"] = base(None, _hold(1, 3, 400, [
        (7, u, 0, i + 1, 1, p) for i, (u, p) in enumerate(zip((15, 13, 12, 14), _bars(10, 40)))] + [
        (11, 1, 3, 2 + i, 0, [(0, 0), (0, 1)]) for i in range(4)], founded=1000, ruined=3000, ending=1) + [
        "site 1 4 12 12 1 3 1500 3000 1 191", "site 2 8 12 12 1 3 1500 3000 1 192", "site 3 6 12 12 1 3 1500 3000 1 193",
        "site 4 9 12 12 1 3 1500 3000 1 194", "book 1 1 1", "chronicle 2 2", "book 3 3 4", "chronicle 4 4",
        "tuning hold_cellar_rooms 0", "tuning hold_hub_shift_min 0", "tuning hold_hub_shift_max 0"])
    # 9.2: items
    capital = [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 11, 0, 0, 1, _sq(0, 32, 7)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]),
               (11, 1, 3, 3, 0, [(0, 0), (0, 32)])]
    G["r3_capital_annals"] = base(None, _hold(1, 3, 800, capital) + ["kept_chronicle 1 1 0", "kept_chronicle 4 1 0", "kept_book 9 1"])
    G["r3_fallen_capital_ruin_annals"] = base(None, _hold(1, 3, 800, capital, founded=1000, ruined=3000, ending=1) + [
        "site 1 15 12 12 1 3 3000 - 0 183", "kept_chronicle 2 1 1"])
    G["r3_library_and_guild"] = base(None, _hold(1, 3, 800, [
        (7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 15, 0, 1, 1, _sq(0, 32, 7)), (7, 13, 0, 2, 1, _sq(-30, 0, 7)),
        (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (0, 32)]), (11, 1, 3, 4, 0, [(0, 0), (-30, 0)])]) + [
        "site 1 4 12 12 1 3 4000 - 0 184", "site 2 8 12 12 1 3 4100 - 0 185", "book 3 1 1", "book 5 2 3", "chronicle 6 2"])
    G["r3_surface_plot_no_item"] = base(None, _hold(1, 3, 800, [
        (2, 0, 0, 0, 0, _ring((0, 0), 30)), (7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 15, 0, 1, 0, _sq(0, 20, 6)),
        (11, 1, 3, 3, 0, [(0, 0), (30, 0)])]) + ["site 1 4 12 12 1 3 4000 - 0 186", "book 3 1 1"])
    lair_hold = [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 20, 0, 0, 1, _sq(34, 4, 6)), (7, 21, 0, 0, 1, _sq(28, -3, 5)),
                 (7, 11, 0, 0, 1, _sq(-30, 0, 7)), (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (34, 4)]),
                 (11, 1, 3, 4, 0, [(0, 0), (28, -3)]), (11, 1, 3, 5, 0, [(0, 0), (-30, 0)])]
    lair = ["site 1 1 12 12 1 0 5600 - 0 187", "dungeon 1 1 7 2 61 1", "prize 61 1 2 7", "prize 62 1 3 2"]
    G["r3_strongroom"] = base(None, _hold(1, 3, 800, lair_hold) + lair)
    G["r3_strongroom_no_hub"] = base(None, _hold(1, 3, 800, [(7, 10, 0, 0, 1, _sq(30, 0, 9)), (7, 11, 0, 0, 1, _sq(-30, 0, 7)),
                                                              (11, 1, 3, 2, 0, [(0, 0), (30, 0)]), (11, 1, 3, 3, 0, [(0, 0), (-30, 0)])]) + lair)
    G["r3_strongroom_sealed_horror"] = base(None, _hold(1, 2, 1500, warren) + [
        "delved 800 1 1", "delved 820 1 2", "warren_sealed 830 1", "site 1 15 12 12 1 2 5000 - 0 188",
        "dungeon 1 3 5 2 61 4", "prize 61 1 2 7", "prize 62 1 3 2"])
    return G


def r3_twin(lines):
    """19.1: an r3 grid again with r2's rules (the thirteen fields at their absent values and hold_wear 1)."""
    return list(lines) + r3_off_lines(lines)


# --- 19.1: self-checks of the r3 rules on the hand grids -----------------------------------------------------------------------
_R3_TABLES = ("structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item")


def _derive_lines(lines, old=False):
    global OLD_RICH
    inp = parse_grids("grid x\n%s\nend\n" % "\n".join(lines))["x"]
    OLD_RICH = old
    try:
        res = derive(inp)
    finally:
        OLD_RICH = False
    return inp, res


def _hold_of(res, sid=1):
    return [st for st in res["S"] if st.owner_type == 4 and st.owner_id == sid][0]


def r3_selfcheck():
    """What spec 19.1 says of each r3 hand grid, asserted on the reference's own structures and rows; the r2 grids and
    the r3 twins against the r2 function as it was (build_hold_rich); planted faults against the scan of invariants."""
    assert len(FIELDS) == 63 and FIELD_NAMES[FIELDS_R2:] == list(ABSENT_R3) and len(COUNTERS) == 19 and len(meta_keys()) == 82
    t = shipped_tuning()
    assert (t["hold_wear"], t["hold_forms"], t["hold_cellars"], t["hold_sink_levels"], t["hold_items"]) == (2, 1, 1, 5, 1)
    assert structures_order(t) == []
    assert structures_order(dict(t, hold_hub_shift_min=11))[-1] == "structures: hold_hub_shift_min is above hold_hub_shift_max" \
        or structures_order(dict(t, hold_hub_shift_min=11))[-1] == "hold_hub_shift_min is above hold_hub_shift_max"
    assert structures_order(dict(t, hold_sink_levels=2))[-1].endswith("hold_sink_levels is below quarter_levels_max")
    assert structures_order(dict(t, hold_sink_levels=0)) == [] and structures_order(dict(t, hold_sink_levels=3)) == []
    both = structures_order(dict(t, hold_rooms_min=11, hold_hub_shift_min=11, hold_sink_levels=1))
    assert [m.split(": ")[-1].split(" ")[0] for m in both[-3:]] == ["hold_rooms_min", "hold_hub_shift_min", "hold_sink_levels"]
    for name in ("holds-off", "holds-nowear", "holds-tight", "holds-r2", "structures-deep"):
        ft = fixture(name)[0]
        assert all(ft[k] == v for k, v in ABSENT_R3.items()), name
    assert fixture("holds-r2")[0]["hold_wear"] == 1 and fixture("holds-tight")[0]["hold_wear"] == 1
    assert fixture("holds-nowear")[0]["hold_wear"] == 0 and fixture("structures-small")[0]["hold_wear"] == 2
    assert fixture_files("holds-r2")["derive/structures.toml"].count("\n") == 50
    assert fixture_files("structures-small")["derive/structures.toml"].count("\n") == 63
    # the small rules, by hand
    assert reach_box((3, -5), 3, [(-11, -9, 7, 4)]) == (-7, -2, 2, 5)          # facing 3: F -14..4, R -4..9 (floor, ceiling)
    assert reach_box((3, -5), 0, [(-11, -9, 7, 4)]) == (-2, -2, 5, 7)          # facing 0: F = v + 5, R = 3 - u
    assert reach((-10, -6, 12, 9), (-2, -2, 2, 2), 0) == 10 and reach((-10, -6, 12, 9), (-14, -9, 15, 11), 2) == 0
    assert hold_len(t, 20, 700, 6) == 14 and hold_len(t, 0, 1000, 6) == 6 and hold_len(t, 4097, 1000, 2) == 40
    assert hold_len(dict(t, hold_reach_permille=500), 1, 1000, 2) == 2 and hold_len(dict(t, hold_reach_permille=1500), 20, 1000, 2) == 30
    assert [far_end_slide(7, d) for d in range(4)] == [6, 6, 0, 0]
    assert hub_shift((3, -4), 3, 5) == (-2, 1) and hub_shift((0, 0), 7, 10) == (10, -10)
    assert [den_half(5, 1, u) for u in range(3)] == [1, 1, 2] and den_half(2, 4, 2) == 2 and hewn_half(3, 3, True) == 3
    assert [other_form(f) for f in (1, 2, 3, 4)] == [2, 1, 4, 3]
    assert turn_dir(3, 5, 2, 0) == 0 and turn_dir(3, 2, 5, 0) == 2 and (turn_dir(1, 4, 4, 0), turn_dir(1, 4, 4, 1)) == (2, 0)
    assert row_refs(t, [], 9, 2) == (9, 2) and row_refs(t, [], 40, 30) == (16, 6)
    assert row_refs(t, [(0, 0, 26, 6)], 9, 2) == (13, 3) and row_refs(t, [(0, 0, 90, 40), (0, 0, 60, 20)], 9, 2) == (16, 6)
    assert quarter_size(16, 6, 0, 0) == (8, 3) and quarter_size(16, 6, 700, 600) == (19, 7) and quarter_size(2, 1, 0, 0) == (2, 1)
    assert join_point((2, 23), (10, 20, 18, 26)) == (10, 23) and join_point((25, 31), (10, 20, 18, 26)) == (18, 26)
    assert join_point((13, 24), (10, 20, 18, 26)) == (13, 24) and join_cover((4, 4), (4, 4)) == gallery_cover((4, 4), (4, 4), 2)
    defs = holds_grid_defs()
    r3 = r3_grid_defs()
    R, I = {}, {}
    for name, lines in defs.items():
        inp, res = _derive_lines(lines)
        bad = invariants(inp, res) + hold_invariants_built(res)
        assert not bad, (name, bad[:3])
        R[name], I[name] = res, inp
        if name in r3:
            continue
        # every r2 grid and every twin: the rows of the r2 function as it was, and no r3 counter
        _, old = _derive_lines(lines, old=True)
        for tn in _R3_TABLES:
            assert res[tn] == old[tn], (name, tn)
        assert all(res["meta"]["structures." + c] == old["meta"]["structures." + c] for c in COUNTERS_059 + COUNTERS_060), name
        if name != "rich_0_mountain_hold":
            assert all(res["meta"]["structures." + c] == 0 for c in COUNTERS_R3), name
    M = lambda n, c: R[n]["meta"]["structures." + c]  # noqa: E731
    H = lambda n: _hold_of(R[n])  # noqa: E731

    def added(st, k, role=None):
        return [r for r in st.rooms if r.level.index == -k and r.part == 0 and r.seq != 1 and (role is None or r.role == role)]

    def legs(st, k):
        return {(r.arm, r.leg): r for r in added(st, k, 16)}
    # 7.4: the forms
    st = H("r3_form_cross")
    assert st.forms == {2: 1, 3: 2} and sorted(legs(st, 2)) == [(0, 1), (1, 1), (2, 1)]
    hub = added(st, 2, 5)[0]
    assert all(tree_parent(g) is hub for g in legs(st, 2).values()) and hub.wf == hub.wr      # a square hub, three arms
    assert {g.dir for g in legs(st, 2).values()} == {(legs(st, 2)[(0, 1)].dir + c) % 4 for c in (0, 2, 1)}
    assert max(abs(st.hub_at[2][0]), abs(st.hub_at[2][1])) >= 5 - 0 and added(st, 2, 6) and M("r3_form_cross", "rooms_dropped") == 0
    st = H("r3_form_spine")
    lg = legs(st, 2)
    assert st.forms[2] == 2 and sorted(lg) == [(0, 1), (1, 1), (2, 1)] and tree_parent(lg[(2, 1)]) is lg[(0, 1)]
    assert lg[(0, 1)].dir == (lg[(1, 1)].dir + 2) % 4 and lg[(2, 1)].dir % 2 != lg[(0, 1)].dir % 2
    st = H("r3_form_burrow")
    lg = legs(st, 2)
    assert st.forms == {2: 3, 3: 4} and sorted(lg) == [(0, 1), (0, 2), (1, 1), (1, 2), (2, 1), (2, 2)]
    assert all(tree_parent(lg[(j, 2)]) is lg[(j, 1)] and lg[(j, 2)].dir % 2 != lg[(j, 1)].dir % 2 for j in range(3))
    assert lg[(1, 2)].dir == (lg[(0, 2)].dir + 2) % 4                                     # a Z, not a U
    st = H("r3_form_run")
    lg = legs(st, 2)
    assert st.forms[2] == 4 and sorted(lg) == [(0, 1), (0, 2), (0, 3), (1, 1), (1, 2), (1, 3), (2, 1)]
    assert tree_parent(lg[(2, 1)]) is lg[(0, 2)] and lg[(0, 3)].dir == lg[(0, 1)].dir and tree_parent(lg[(0, 3)]) is lg[(0, 2)]
    st = H("r3_burrow_two_arms")
    lg = legs(st, 2)
    assert st.n_g == 2 and st.forms[2] == 3 and sorted(lg) == [(0, 1), (0, 2), (0, 3), (1, 1), (1, 2), (1, 3)]
    assert lg[(1, 2)].dir == (lg[(0, 2)].dir + 2) % 4 and lg[(1, 3)].dir == lg[(1, 1)].dir
    st = H("r3_warren_4959")
    assert sorted(st.forms) == [2, 3] and st.forms[2] != st.forms[3] and (st.n_r, st.n_g) == (8, 3)
    for k in (2, 3):
        assert len(added(st, k, 5)) == 1 and 1 <= len(legs(st, k)) <= 12 and len(added(st, k, 6)) <= 8
    w3 = added(st, 3, 5)[0].wanted
    d = max(abs(w3[0] - st.hub_at[2][0]), abs(w3[1] - st.hub_at[2][1]))
    assert 5 <= d <= 10, d                                                               # 10 to 20 m from the hub above
    # legs that are cut or dropped; the second round
    st = H("r3_leg_quarter")
    assert any(getattr(g, "cut", 0) == 2 and g.leg_len == g.l0 // 4 for g in legs(st, 2).values())
    st = H("r3_arm_drops")
    assert st.forms[2] == 4 and (0, 1) not in legs(st, 2) and (0, 2) not in legs(st, 2) and (2, 1) not in legs(st, 2)
    assert (1, 1) in legs(st, 2) and st.level_stats[2]["cascade"] == 3 and M("r3_arm_drops", "rooms_dropped") >= 4
    st = H("r3_quarter_second_round")
    assert any(getattr(r, "round", 0) == 1 for r in added(st, 2, 6))
    st = H("r3_no_lot_row")
    assert not [r for r in st.rooms if r.part > 0 and r.role == 6]
    assert st.refs == (min(16, st.B.sc(st.k["room_max"])), min(6, st.B.sc(st.k["room_min"])))
    # 8.1: joins
    for name, n_links in (("r3_sunk_gallery_joined", 1), ("r3_sunk_hall_two_tunnels", 2), ("r3_cellar_400", 1)):
        st = H(name)
        hub = added(st, 2, 5)[0]
        joins = [ln for ln in st.links if ln.kind == 3 and ln.b is not None and ln.b.part > 0]
        assert len(joins) == n_links and all(ln.a is hub and ln.level == -2 and len(ln.pts) == 2 for ln in joins), name
        assert joins[0].b.tlink is joins[0] and M(name, "hold_joined") == 1, name
        assert not [ln for ln in st.links if ln.kind in (4, 5, 6) and ln.a is st.rooms[0] and ln.b is not hub], name
        assert st.rooms[1] is hub and hub.seq < joins[0].b.seq, name
    st = H("r3_sunk_gallery_joined")
    assert 2 in st.forms and [ln.part for ln in st.links if ln.kind == 3 and ln.b.part > 0] == [0]
    st = H("r3_sunk_hall_two_tunnels")
    ps = [ln.part for ln in st.links if ln.kind == 3 and ln.b.part > 0]
    assert ps == sorted(ps) and len(set(ps)) == 2 and all(st.pl.part(p)["use"] == 1 for p in ps)
    st = H("r3_cellar_400")
    assert st.qp == 1 and st.q == 2 and st.forms == {} and M("r3_cellar_400", "hold_cellar_levels") == 1
    assert len(legs(st, 2)) == 2 and [(r.role, r.lots) for r in added(st, 2) if r.role not in (5, 16)] == [(2, 0)] * 3
    assert sorted(legs(st, 2)) == [(0, 1), (1, 1)] and legs(st, 2)[(0, 1)].dir == (legs(st, 2)[(1, 1)].dir + 2) % 4
    st = H("r3_sink_level_4")
    assert st.q == 4 and M("r3_sink_level_4", "hold_unroomed") == 0 and M("r3_sink_level_4", "hold_cellar_levels") == 3
    assert [r for r in st.rooms if r.level.index == -4 and r.part > 0]
    st = H("r3_sink_level_4_off")
    assert st.q == 3 and M("r3_sink_level_4_off", "hold_unroomed") == 1
    st = H("r3_cellar_bare")
    sunk = [r for r in st.rooms if r.part > 0 and r.level.index == -2][0]
    assert M("r3_cellar_bare", "hold_bare") == 1 and M("r3_cellar_bare", "hold_joined") == 0 and not added(st, 2)
    assert sunk.tlink.a is st.rooms[0] and sunk.tlink.kind in (4, 5, 6) and M("r3_cellar_bare", "hold_cellar_levels") == 0
    st = H("r3_join_crosses_plan_room")
    crossed = 0
    for ln in st.links:
        if ln.kind == 3 and ln.b is not None and ln.b.part > 0:
            cov = join_cover(ln.pts[0], ln.pts[1])
            crossed += sum(1 for r in st.rooms if r.part > 0 and r is not ln.b and r.level is ln.b.level
                           and cov & part_cover(st.pl.part(r.part)))
    assert crossed >= 1 and M("r3_join_crosses_plan_room", "hold_joined") >= 2
    # 9.1: wear
    st = H("r3_fallen_floor")
    rows = [r for r in st.rooms if r.role == 6]
    assert st.decay == 2 and len(st.levels) == 1 and st.wear_floor and M("r3_fallen_floor", "hold_wear_floor") == 1
    assert [r for r in st.rooms if r.state == 2] == [rows[-1]] and rows[-1].tlink.state == 3
    assert [r for r in st.rooms if r.state == 1] == [r for r in st.rooms if r.role == 3]
    _, tw = _derive_lines(defs["r3_fallen_floor_r2"])
    assert all(r[4] == 0 for r in tw["structure_room"]) and all(x[3] == 0 for x in tw["structure_link"])   # the draws alone: untouched
    st = H("r3_fallen_gallery")
    g = [r for r in st.rooms if r.part > 0 and r.role == 16 and r.state == 2]
    assert st.decay == 4 and g and all(c.state == 2 for c in st.rooms if tree_parent(c) is g[0]) and not st.wear_floor
    st = H("r3_fallen_tunnel")
    cut = [ln for ln in st.links if ln.kind == 7 and ln.state == 3 and ln.b.role == 16 and ln.b.state != 2]
    assert cut and all(c.state != 2 for c in st.rooms if tree_parent(c) is cut[0].b) and not st.wear_floor
    st = H("r3_fallen_gate_and_seat")
    assert st.decay == 2 and len(st.rooms) == 2 and not [r for r in st.rooms if r.state == 2] and not [ln for ln in st.links if ln.state == 3]
    assert [r.state for r in st.rooms if r.role == 3] == [1] and st.wear_floor
    st = H("r3_fallen_all_kept")
    kept = set()
    for it in st.items:
        kept.update(tree_path(it.room))
    assert st.decay >= 2 and not [r for r in st.rooms if r.state == 2] and not [ln for ln in st.links if ln.state == 3]
    assert all(r in kept or r.seq == 1 or (r.part > 0 and st.pl.part(r.part)["kind"] == 7) for r in st.rooms)
    assert [ln for ln in st.links if ln.kind == 3 and ln.b.part > 0] and any(r.state == 1 for r in st.rooms)
    # 9.2: items
    items = lambda n: [(i.room.seq, i.kind, i.ref) for i in H(n).items]  # noqa: E731
    seat = lambda n: [r for r in H(n).rooms if getattr(r, "seat", False)][0].seq  # noqa: E731
    n = "r3_capital_annals"
    assert items(n) == [(seat(n), 4, 9), (seat(n), 5, 1), (seat(n), 5, 4)]
    n = "r3_fallen_capital_ruin_annals"
    assert I[n].cls[1][0] == 4 and items(n) == [(seat(n), 5, 2)]
    n = "r3_library_and_guild"
    by_part = {r.part: r.seq for r in H(n).rooms}
    assert items(n) == [(by_part[3], 4, 3), (by_part[4], 4, 5), (by_part[4], 5, 6)]
    assert items("r3_surface_plot_no_item") == [] and I["r3_surface_plot_no_item"].cls[1][0] == 3
    for name in r3:
        if "capital" in name or "library" in name:
            _, tw = _derive_lines(defs[name + "_r2"])
            assert tw["structure_item"] == [], name                                     # r2: a hold holds only its members' things
    st = H("r3_strongroom")
    v = st.strongroom
    deepest = min(r.level.index for r in st.rooms if r.role == 5 and r.part == 0 and r.seq != 1)
    assert v is not None and v.role == 8 and v.level.index == deepest == -3 and v.lots == 0 and M("r3_strongroom", "hold_strongrooms") == 1
    assert sorted((i.kind, i.ref) for i in st.items if i.room is v) == [(3, 61), (3, 62)] and tree_parent(v).role in (5, 16)
    assert [i.room.role for i in st.items if i.kind == 1] == [3] and v.state != 2 and all(r.state != 2 for r in tree_path(v))
    st = H("r3_strongroom_no_hub")
    assert st.strongroom is None and M("r3_strongroom_no_hub", "hold_strongrooms") == 0
    assert {i.room.seq for i in st.items if i.kind == 3} == {seat("r3_strongroom_no_hub")}
    st = H("r3_strongroom_sealed_horror")
    assert st.strongroom is None and {i.room.role for i in st.items if i.kind == 3} == {7} and added(st, 2, 5)
    assert not [r for r in st.rooms if r.role == 8 and r.level.kind == 8]
    # the report lines by hand on three grids
    rl = lambda n: dict(x.split(" = ") for x in hold_report_lines_all(R[n]))  # noqa: E731
    assert rl("r3_cellar_400")["hold_shape"] == "1/0/1" and rl("r3_cellar_400")["hold_joins"] == "1/0"
    assert rl("r3_cellar_bare")["hold_joins"] == "0/1" and rl("r3_cellar_bare")["hold_shape"] == "0/0/0"
    assert rl("r3_fallen_floor")["hold_breaks"] == "1/1/1" and rl("r3_fallen_floor")["hold_wear"] == "0/0/1/0"
    assert rl("r3_fallen_gate_and_seat")["hold_breaks"] == "1/0/1" and rl("r3_fallen_tunnel")["hold_wear"].split("/")[3] != "0"
    assert rl("r3_capital_annals")["hold_items"] == "1/3/0" and rl("r3_strongroom")["hold_items"] == "1/0/1"
    assert rl("r3_form_spine")["hold_shape"].split("/")[:2] == ["2", "1"] and rl("r3_form_burrow")["hold_shape"].split("/")[:2] == ["2", "2"]
    # planted faults: the scan of invariants 10 to 16 must see each
    def planted(name, table, change, want):
        res = dict(R[name])
        res[table] = [change(r) for r in res[table] if change(r) is not None]
        bad = hold_invariants_r3(I[name], res)
        assert any(b.startswith(want) for b in bad), (name, want, bad[:3])
    st = H("r3_strongroom")
    planted("r3_strongroom", "structure_room", lambda r: r[:4] + (2,) + r[5:] if r[1] == st.strongroom.seq else r, "d14")
    planted("r3_strongroom", "structure_item", lambda x: x[:2] + (1,) + x[3:] if x[3] == 3 and x[4] == 61 else x, "d15")
    planted("r3_capital_annals", "structure_item", lambda x: None if x[4] == 4 and x[3] == 5 else x, "d15")
    j = [ln for ln in H("r3_cellar_400").links if ln.kind == 3 and ln.b.part > 0][0]
    planted("r3_cellar_400", "structure_link", lambda x: x[:6] + (1,) + x[7:] if x[1] == j.seq else x, "d10")
    planted("r3_fallen_floor", "structure_room", lambda r: r[:4] + (0,) + r[5:], "d13")
    planted("r3_fallen_gate_and_seat", "structure_room", lambda r: r[:4] + (0,) + r[5:], "d13")
    q = added(H("r3_sunk_gallery_joined"), 2, 6)[0]
    jl = [ln for ln in H("r3_sunk_gallery_joined").links if ln.kind == 3 and ln.b.part > 0][0]
    N = jl.pts[0]
    planted("r3_sunk_gallery_joined", "structure_room",
            lambda r: r[:5] + (N[0] - 2, N[1] - 2, N[0] + 4, N[1] + 4) + r[9:] if r[1] == q.seq else r, "d12")
    return True


# --- 13 (r3): the three new reader cases, and the amended picks ---------------------------------------------------------------
def r3_reader_cases(small):
    """The 22 cases: the 19 of r2 with d_st5_plan_collapsed moved to a row of a hold that has not fallen (a fallen
    hold's row may collapse at hold_wear 2), and the three of spec 13 (r3)."""
    S = small["S"]
    holds = [st for st in S if st.owner_type == 4]
    upd = "UPDATE structure_room SET %s WHERE structure = %d AND seq = %d"
    bad_room = "structure: x%d room %d is malformed"
    kind = lambda st, r: st.pl.part(r.part)["kind"] if r.part > 0 else 0  # noqa: E731

    def first(gen):
        for x in gen:
            return x
        return None
    C = [c for c in holds_reader_cases(small) if c[0] != "d_st5_plan_collapsed"]
    names = [c[0] for c in holds_reader_cases(small)]
    p = first((st, r) for st in holds if st.decay < 2 for r in st.rooms if kind(st, r) == 12)
    if p:
        C.insert(names.index("d_st5_plan_collapsed"), ("d_st5_plan_collapsed", "small", upd % ("state = 2", p[0].id, p[1].seq),
                                                        bad_room % (p[0].id, p[1].seq)))
    p = first((st, r) for st in holds if st.decay >= 2 for r in st.rooms if kind(st, r) == 7) or \
        first((st, r) for st in holds for r in st.rooms if kind(st, r) == 7)
    if p:
        C.append(("d_st5_hall_collapsed", "small", upd % ("state = 2", p[0].id, p[1].seq), bad_room % (p[0].id, p[1].seq)))
    p = first((st, ln, q) for st in holds for ln in st.links if ln.kind == 3 and ln.b is not None and ln.b.part > 0
              for q in st.rooms if q.level is ln.b.level and q.part == 0 and q.role in (6, 2))
    if p:
        C.append(("d_st7_join_from_room", "small", "UPDATE structure_link SET a = %d WHERE structure = %d AND seq = %d" % (
            p[2].seq, p[0].id, p[1].seq), "structure: x%d link %d is malformed" % (p[0].id, p[1].seq)))
    p = first(st for st in holds if st.items and st.items[-1].kind == 5 and
              sum(1 for i in st.items if i.kind == 5) == 1)
    if p:
        C.append(("d_st8_annals_missing", "small", "DELETE FROM structure_item WHERE structure = %d AND seq = %d" % (
            p.id, p.items[-1].seq), "structure: x%d lacks an item of kind 5" % p.id))
    return C


# --- 19.1: the golden's r3 lines, the gate against the r2 golden, the census ---------------------------------------------------
R2_WORLD_CASES = [("holds-r2-%d-512" % s, "s%d-512.db" % s, "holds-r2") for s in range(5)] + \
    [("holds-r2-%d-1024" % s, "s%d-1024.db" % s, "holds-r2") for s in range(3)]


def r3_gate(old_text, new_text):
    """19.1: the lines of the r2 golden that must not move. Returns the problems. (a) every `grid <name> table` and
    `row` line of the 24 r2 grids; (b) the table lines of the r2 world cases `shipped-*`, now named `holds-r2-*`;
    (c) the table lines of the cases of the three 50-line fixtures; (d) their fixture file hashes."""
    new = set(new_text.splitlines())
    P = []
    for ln in old_text.splitlines():
        w = ln.split(" ")
        want = None
        if w[0] == "grid" and w[2] in ("table", "row"):
            want = ln
        elif w[0] == "case" and w[2] == "table":
            want = ln.replace("case shipped-", "case holds-r2-", 1) if w[1].startswith("shipped-") else ln
        elif w[0] == "fixture" and w[1] in ("holds-off", "holds-nowear", "holds-tight"):
            want = ln
        if want is not None and want not in new:
            P.append(ln[:120])
    return P


def _span(rects):
    return (max(r[2] for r in rects) - min(r[0] for r in rects)) + (max(r[3] for r in rects) - min(r[1] for r in rects))


def r3_hold_measures(inp, res):
    """Per hold, what RH12 to RH17 count, from the tables (18.1): a dict per structure id."""
    out = {}
    lkind = {(x[0], x[1]): x[2] for x in res["structure_level"]}
    for s in res["structure"]:
        if s[1] != 13:
            continue
        sid = s[0]
        rm = [r for r in res["structure_room"] if r[0] == sid]
        lk = [x for x in res["structure_link"] if x[0] == sid]
        it = [x for x in res["structure_item"] if x[0] == sid]
        by = {r[1]: r for r in rm}
        tl = _tree_links(lk)
        parts = inp.plan[s[4]].parts
        pop = inp.sett[s[4]]["pop"]
        qp = min(hold_levels_pop(inp.t, pop), inp.t["quarter_levels_max"])
        if res["meta"]["structures.hold_floored"] and any(st.id == sid and getattr(st, "qp", 0) > qp for st in res["S"]):
            qp = [st.qp for st in res["S"] if st.id == sid][0]
        used = sorted({r[2] for r in rm if lkind[(sid, r[2])] in (7, 8)}, reverse=True)
        span1 = _span([r[5:9] for r in rm if r[2] == -1])
        rows = [r for r in rm if r[10] > 0 and parts[r[10] - 1]["kind"] == 12]
        area = lambda r: (r[7] - r[5]) * (r[8] - r[6])  # noqa: E731
        levels = []
        for lv in used:
            if lv == -1 or lv < -qp:
                continue
            here = [r for r in rm if r[2] == lv]
            add = [r for r in here if r[10] == 0]
            gl = sorted((max(r[7] - r[5], r[8] - r[6]), 0 if r[7] - r[5] >= r[8] - r[6] else 1) for r in add if r[3] == 16)
            hubs = [r for r in add if r[3] == 5]
            levels.append(dict(level=lv, span=_span([r[5:9] for r in here]), rooms=len(here),
                               q_areas=sorted(area(r) for r in add if r[3] == 6), lots=sum(r[11] for r in add),
                               legs=gl[::-1], hub=((hubs[0][5] + hubs[0][7]) // 2, (hubs[0][6] + hubs[0][8]) // 2) if hubs else None,
                               quarters=sum(1 for r in add if r[3] == 6),
                               turn=any(r[3] == 16 and r[1] in tl and by[tl[r[1]][6]][3] == 16 and by[tl[r[1]][6]][10] == 0 for r in add)))
        alike = False
        if len(levels) >= 2:
            a_, b_ = levels[0], levels[1]
            if a_["hub"] and b_["hub"] and abs(a_["hub"][0] - b_["hub"][0]) <= 8 and abs(a_["hub"][1] - b_["hub"][1]) <= 8 \
                    and len(a_["legs"]) == len(b_["legs"]):
                alike = all(x[1] == y[1] and 4 * abs(x[0] - y[0]) <= max(x[0], y[0]) for x, y in zip(a_["legs"], b_["legs"]))
        ways = sum(1 for b, x in tl.items() if x[3] == 3 and by[x[6]][4] != 2 and by[b][4] != 2)
        deepest = min(used) if used else -1
        out[sid] = dict(settlement=s[4], pop=pop, decay=s[20], rough=s[22] in (2, 4), span1=span1, levels=levels, alike=alike,
                        used=len(used), deepest_rooms=sum(1 for r in rm if r[2] == deepest),
                        thin=sum(1 for lv in used if lv < -1 and sum(1 for r in rm if r[2] == lv) < 3),
                        row_areas=sorted(area(r) for r in rows), hall_lots=sum(r[11] for r in rm if r[2] == -1),
                        marked=any(r[4] in (1, 2) for r in rm), broken=bool(ways) or any(r[4] == 2 for r in rm),
                        plan_collapsed=sum(1 for r in rm if r[10] > 0 and r[4] == 2), plan_rooms=sum(1 for r in rm if r[10] > 0),
                        items=len(it), kinds=sorted({x[3] for x in it}), strong=any(r[3] == 8 and r[10] == 0 and lkind[(sid, r[2])] == 8 for r in rm),
                        hub_below=any(r[3] == 5 and r[10] == 0 and r[1] != 1 and lkind[(sid, r[2])] == 8 for r in rm),
                        great_damaged=any(r[3] == 3 and r[4] == 1 for r in rm), rooms=len(rm))
    return out


def holds_census_r3(directory, fix=None):
    """RH12 to RH18 over the worlds of a directory, from the reference's own rows, with the poorest hold of each world
    for RH12, RH13 and RH17 (check-world compares a stored world with these rows)."""
    import glob
    tot = dict(levels=0, reach=0, rough_levels=0, rough_reach=0, over=0, two=0, alike=0, turn_r=0, turn_h=0, hewn_levels=0,
               fallen=0, marked=0, broken=0, floor=0, plan=0, plan_c=0, holds=0, with_item=0, strong_want=0, strong=0,
               used=0, thin=0, worlds=0, w12=0, w17=0, w16=0, w15=0, w14=0, h13=0, lots13=0)
    q_all, row_all = [], []
    for path in sorted(glob.glob(os.path.join(directory, "*.db"))):
        inp = load_world(path, fix)
        res = derive(inp)
        bad = invariants(inp, res)
        if bad:
            print("%s: INVARIANT %s" % (os.path.basename(path), bad[0]))
        Mh = r3_hold_measures(inp, res)
        tot["worlds"] += 1
        lv_all = [(h, lv) for h, m in Mh.items() for lv in m["levels"]]
        ok = [(h, lv) for h, lv in lv_all if 1000 * lv["span"] >= 700 * Mh[h]["span1"]]
        tot["levels"] += len(lv_all)
        tot["reach"] += len(ok)
        tot["rough_levels"] += sum(1 for h, lv in lv_all if Mh[h]["rough"])
        tot["rough_reach"] += sum(1 for h, lv in ok if Mh[h]["rough"])
        tot["hewn_levels"] += sum(1 for h, lv in lv_all if not Mh[h]["rough"])
        tot["over"] += sum(1 for h, lv in lv_all if 1000 * lv["span"] > 1500 * Mh[h]["span1"])
        tot["turn_r"] += sum(1 for h, lv in lv_all if Mh[h]["rough"] and lv["turn"])
        tot["turn_h"] += sum(1 for h, lv in lv_all if not Mh[h]["rough"] and lv["turn"])
        two = [h for h, m in Mh.items() if len(m["levels"]) >= 2]
        tot["two"] += len(two)
        tot["alike"] += sum(1 for h in two if Mh[h]["alike"])
        whole = [h for h in two if all(1000 * lv["span"] >= 700 * Mh[h]["span1"] for lv in Mh[h]["levels"])]
        f12 = (not lv_all) or (4 * len(ok) >= 3 * len(lv_all) and (bool(whole) or not two))
        tot["w12"] += 1 if f12 else 0
        tot["w14"] += 1 if sum(1 for h in two if Mh[h]["alike"]) <= 1 else 0
        tot["w15"] += 1 if all(m["used"] <= 1 or m["deepest_rooms"] > 1 for m in Mh.values()) else 0
        fallen = [m for m in Mh.values() if m["decay"] >= 2]
        tot["fallen"] += len(fallen)
        tot["marked"] += sum(1 for m in fallen if m["marked"])
        tot["broken"] += sum(1 for m in fallen if m["broken"])
        tot["floor"] += res["meta"]["structures.hold_wear_floor"]
        tot["plan"] += sum(m["plan_rooms"] for m in fallen)
        tot["plan_c"] += sum(m["plan_collapsed"] for m in fallen)
        tot["w16"] += 1 if all(m["marked"] for m in fallen) else 0
        tot["holds"] += len(Mh)
        tot["with_item"] += sum(1 for m in Mh.values() if m["items"])
        f17 = any(set(m["kinds"]) & {3, 4, 5} for m in Mh.values())
        tot["w17"] += 1 if f17 else 0
        tot["used"] += sum(m["used"] - 1 for m in Mh.values())
        tot["thin"] += sum(m["thin"] for m in Mh.values())
        tot["strong"] += res["meta"]["structures.hold_strongrooms"]
        worst = min(lv_all, key=lambda x: (1000 * x[1]["span"] // max(1, Mh[x[0]]["span1"]), x[0])) if lv_all else None
        poor17 = max(Mh.items(), key=lambda kv: (kv[1]["items"], -kv[0])) if Mh else None
        print("%s: holds %d pop_levels %d reach700 %d floor12 %s poorest12 %s alike %d fallen %d marked %d broken %d "
              "wear_floor %d items_holds %d floor17 %s richest17 %s joined %d cellar_levels %d strongrooms %d dropped %d" % (
                  os.path.basename(path), len(Mh), len(lv_all), len(ok), "ok" if f12 else "MISS",
                  "-" if worst is None else "x%d(s%d) level %d %d/%d" % (worst[0], Mh[worst[0]]["settlement"], worst[1]["level"],
                                                                         worst[1]["span"], Mh[worst[0]]["span1"]),
                  sum(1 for h in two if Mh[h]["alike"]), len(fallen), sum(1 for m in fallen if m["marked"]),
                  sum(1 for m in fallen if m["broken"]), res["meta"]["structures.hold_wear_floor"],
                  sum(1 for m in Mh.values() if m["items"]), "ok" if f17 else "MISS",
                  "-" if poor17 is None else "x%d(s%d) %d items" % (poor17[0], poor17[1]["settlement"], poor17[1]["items"]),
                  res["meta"]["structures.hold_joined"], res["meta"]["structures.hold_cellar_levels"],
                  res["meta"]["structures.hold_strongrooms"], res["meta"]["structures.rooms_dropped"]))
        r13 = [(h, m) for h, m in Mh.items() if m["rough"] and m["row_areas"] and m["levels"]]
        worst13 = None
        for h, m in r13:
            qa = sorted(a for lv in m["levels"] for a in lv["q_areas"])
            q_all += qa
            row_all += m["row_areas"]
            tot["h13"] += 1
            tot["lots13"] += 1 if all(2 * lv["lots"] >= m["hall_lots"] for lv in m["levels"]) else 0
            ratio = (1000 * lower_median(qa)) // max(1, lower_median(m["row_areas"])) if qa else 0
            if worst13 is None or (ratio, h) < worst13[:2]:
                worst13 = (ratio, h, m["settlement"])
        print("    RH13 poorest rough hold: %s" % ("-" if worst13 is None else "x%d(s%d) quarter rooms at %d per mille of its rows' area" % (
            worst13[1], worst13[2], worst13[0])))
    pc = lambda a, b: "%d/%d (%.1f%%)" % (a, b, 100.0 * a / b) if b else "0/0"  # noqa: E731
    print("RH12 levels reaching 700 per mille: %s; rough: %s; above 1500: %s; worlds meeting the floor: %s" % (
        pc(tot["reach"], tot["levels"]), pc(tot["rough_reach"], tot["rough_levels"]), pc(tot["over"], tot["levels"]),
        pc(tot["w12"], tot["worlds"])))
    print("RH13 rough holds: median area of added quarter rooms %d m2 against rows %d m2; holds whose population levels each "
          "hold half the hall level's dwellings: %s" % (lower_median(sorted(q_all)) if q_all else 0,
                                                        lower_median(sorted(row_all)) if row_all else 0, pc(tot["lots13"], tot["h13"])))
    print("RH14 alike: %s of holds with two population levels; turns: rough %s, hewn %s; worlds with at most one: %s" % (
        pc(tot["alike"], tot["two"]), pc(tot["turn_r"], tot["rough_levels"]), pc(tot["turn_h"], tot["hewn_levels"]),
        pc(tot["w14"], tot["worlds"])))
    print("RH15 thin levels below -1: %s; worlds where no hold's deepest level is a single room: %s" % (
        pc(tot["thin"], tot["used"]), pc(tot["w15"], tot["worlds"])))
    print("RH16 fallen holds with a room of state 1 or 2: %s; with a break: %s; by the floor: %s; collapsed plan rooms: %s; "
          "worlds where every fallen hold is marked: %s" % (pc(tot["marked"], tot["fallen"]), pc(tot["broken"], tot["fallen"]),
                                                            pc(tot["floor"], tot["fallen"]), pc(tot["plan_c"], tot["plan"]),
                                                            pc(tot["w16"], tot["worlds"])))
    print("RH17 holds with an item: %s; strongrooms %d; worlds with an item of kind 3, 4 or 5 in a hold: %s" % (
        pc(tot["with_item"], tot["holds"]), tot["strong"], pc(tot["w17"], tot["worlds"])))


def hold_lines_r3(name, inp, res):
    """One `hold3` line per hold: what RH12 to RH17 count for it."""
    L = []
    for sid, m in sorted(r3_hold_measures(inp, res).items()):
        L.append("case %s hold3 x%d settlement %d span1 %d levels %s alike %d row_area %d thin %d marked %d broken %d "
                 "plan_collapsed %d items %d kinds %s strongroom %d" % (
                     name, sid, m["settlement"], m["span1"],
                     ",".join("%d:%d:%d:%d:%d:%d" % (lv["level"], lv["span"], len(lv["legs"]), lv["quarters"], lv["lots"],
                                                     1 if lv["turn"] else 0) for lv in m["levels"]) or "-",
                     1 if m["alike"] else 0, lower_median(m["row_areas"]) if m["row_areas"] else 0, m["thin"],
                     1 if m["marked"] else 0, 1 if m["broken"] else 0, m["plan_collapsed"], m["items"],
                     "/".join(map(str, m["kinds"])) or "-", 1 if m["strong"] else 0))
    return L



# === P6-09d r4: 8.2 chained joins, the den's least depth (docs/specs/p6-09d-richer-holds.md r4). Written from the spec alone.
# Readings are T-21.. of the notes' section "P6-09d r4" (marked `r4 T-n` below). ==================================================
def chain_block(q):
    """8.2 block(q): the four cells that touch the lattice point q."""
    return ((q[0] - 1, q[1] - 1), (q[0], q[1] - 1), (q[0] - 1, q[1]), (q[0], q[1]))


def chain_route(n, z, c):
    """8.2 route (n, z, c): (D, the corner K_c or None, the walk q_0 = z .. q_D = n in unit steps)."""
    dx, dy = z[0] - n[0], z[1] - n[1]
    K = None
    if dx != 0 and dy != 0:
        k0, k1 = ((z[0], n[1]), (n[0], z[1])) if abs(dx) >= abs(dy) else ((n[0], z[1]), (z[0], n[1]))
        K = k1 if c else k0
    walk = [tuple(z)]
    for goal in ([K] if K is not None else []) + [tuple(n)]:
        x, y = walk[-1]
        while (x, y) != goal:
            x += (goal[0] > x) - (goal[0] < x)
            y += (goal[1] > y) - (goal[1] < y)
            walk.append((x, y))
    return abs(dx) + abs(dy), K, walk


def chain_anchor(p, z):
    """8.2 anchor n(p, z); p is ("hub", rect), ("gal", first, last) or ("hall", centroid)."""
    if p[0] == "hub":
        return join_point(z, p[1])
    if p[0] == "hall":
        return tuple(p[1])
    d0 = abs(z[0] - p[1][0]) + abs(z[1] - p[1][1])
    d1 = abs(z[0] - p[2][0]) + abs(z[1] - p[2][1])
    return tuple(p[1]) if d0 <= d1 else tuple(p[2])


def chain_points(walk, K, i):
    """8.2 the stored points of a join that ended at i: q_i; the corner when it lies strictly between; z."""
    pts = [walk[i]]
    if K is not None and 0 < walk.index(K) < i:
        pts.append(K)
    pts.append(walk[0])
    return pts


def chain_ends(h):
    """8.2 the ends of a head: a hall's centroid; a gallery's first and last point (one end when they are equal)."""
    return [h["pts"][0]] if len(h["pts"]) == 1 or h["pts"][0] == h["pts"][-1] else [h["pts"][0], h["pts"][-1]]


def chain_candidates(hub_rect, heads, P, unjoined):
    """8.2 the candidates of a round in key order: (D, o(h), e, the position of p in P, c)."""
    out = []
    for o in unjoined:
        for e, z in enumerate(chain_ends(heads[o])):
            for pos, p in enumerate(P):
                n = chain_anchor(_chain_target(hub_rect, heads, p), z)
                dx, dy = z[0] - n[0], z[1] - n[1]
                for c in ((0, 1) if dx != 0 and dy != 0 else (0,)):
                    out.append((abs(dx) + abs(dy), o, e, pos, c))
    return sorted(out)


def _chain_target(hub_rect, heads, tok):
    if tok[0] == "hub":
        return ("hub", hub_rect)
    h = heads[tok[1]]
    return ("hall", h["pts"][0]) if h["kind"] == "hall" else ("gal", h["pts"][0], h["pts"][-1])


def chain_level(hub_rect, heads):
    """8.2 the rounds of one hubbed level. heads, in the r3 order (o(h) is the index): dict(kind "hall" or "gal", pts (the
    centroid,) or (first, last), cover (a set of cells), rows [covers]). Returns the joins in join order, each a dict:
    h, e, p (position in P), c, D, i, a (("hub",), ("head", o) or ("row", o, n)), pts, forced, cover, passed (the rooms a
    forced join touches at a walk point strictly between its ends)."""
    HUB = ("hub",)
    cellmap, group = {}, {}

    def put(tok, cov, o):
        group[tok] = o
        for cl in cov:
            cellmap.setdefault(cl, []).append(tok)
    put(HUB, rect_cover(hub_rect), None)
    for o, h in enumerate(heads):
        put(("head", o), h["cover"], o)
        for n_, cv in enumerate(h["rows"]):
            put(("row", o, n_), cv, o)
    P, conn = [HUB], [HUB]
    unjoined = list(range(len(heads)))

    def met(q, o):
        m = []
        for cl in chain_block(q):
            for tok in cellmap.get(cl, ()):
                if group[tok] != o and tok not in m:
                    m.append(tok)
        return m

    def trial(cd, forced):
        _, o, e, pos, c = cd
        z = chain_ends(heads[o])[e]
        D, K, walk = chain_route(chain_anchor(_chain_target(hub_rect, heads, P[pos]), z), z, c)
        seen = []
        for i, q in enumerate(walk):
            m = met(q, o)
            if forced:
                seen += [(i, x) for x in m if x not in conn]
                m = [x for x in m if x in conn]
            if m:
                if any(x not in conn for x in m):
                    return None                                   # blocked (reading 4: not cut at the connected one)
                return i, min(m, key=conn.index), K, walk, seen
        return D, P[pos], K, walk, seen                           # no such i: ends at D, a = p
    out = []
    while unjoined:
        cands = chain_candidates(hub_rect, heads, P, unjoined)
        got, forced = None, False
        for cd in cands:
            got = trial(cd, False)
            if got is not None:
                break
        if got is None:
            cd, forced = cands[0], True
            got = trial(cd, True)
        i, a, K, walk, seen = got
        cover = set()
        for q in walk[:i + 1]:
            cover.update(chain_block(q))
        passed = []
        for j, x in seen:
            if 0 < j < i and x not in passed:
                passed.append(x)
        o = cd[1]
        out.append(dict(h=o, e=cd[2], p=cd[3], c=cd[4], D=cd[0], i=i, a=a, pts=chain_points(walk, K, i), forced=forced,
                        cover=cover, passed=passed, round_cands=len(cands)))
        unjoined.remove(o)
        P.append(("head", o))
        conn += [("head", o)] + [("row", o, n_) for n_ in range(len(heads[o]["rows"]))]
    return out


# --- 19.2: the r4 hand grids --------------------------------------------------------------------------------------------------
R3_MOVED = ("r3_arm_drops", "r3_burrow_two_arms", "r3_cellar_400", "r3_form_burrow", "r3_form_run", "r3_join_crosses_plan_room",
            "r3_leg_quarter", "r3_quarter_second_round", "r3_sink_level_4", "r3_sink_level_4_off", "r3_strongroom",
            "r3_sunk_gallery_joined", "r3_sunk_hall_two_tunnels", "r3_warren_4959")
R4_OFF = ["tuning hold_join_chain 0", "tuning hold_den_deep_min 1", "tuning hold_row_deep_max 6"]
R4_SEEDS = dict(fallen_row_carries=1, den_two_steps=1, den_second_round=180, den_dropped=25)     # by search


def r4_grid_defs(seeds=None):
    """name -> lines, with the shipped r4 tuning unless a `tuning` line says otherwise. The join grids are dwarven holds
    of 400 people (one cellar level) whose hall level is one gallery with four huge rows around a hole of 28 m about
    room 1, so that everything beyond the hole sinks to level -2; the hub of level -2 is sought at the centre."""
    sd = dict(R4_SEEDS, **(seeds or {}))

    def base(key=None, extra=()):
        L = ["seed %d" % sd.get(key, 7), "end_year 6000", "map 24", "decay_years 300 1000 2500"]
        L += ["race %d %s %d %d %d %d" % r for r in GRID_RACES]
        L += ["civ %d %d" % (i, i) for i in range(1, 7)]
        return L + list(extra) + ["tuning hold_floor 0"]
    frame = [(7, 10, 0, 0, 1, bar) for bar in _bars(14, 90)] + [(11, 1, 3, 2 + i, 0, [(0, 0), (0, 1)]) for i in range(4)]
    centre = ["tuning hold_hub_shift_min 0", "tuning hold_hub_shift_max 0"]     # the hub: 16 m square about the centre
    tun = lambda ref, to: (11, 1, 3, ref, 0, [(0, 0), to])  # noqa: E731

    def hold(parts, pop=400, **kw):      # the frame is parts 2 to 9; a grid's own parts start at seq 10
        return _hold(1, 3, pop, frame + parts, **kw) + centre
    G = {}
    # three sunk galleries side by side, the middle one (the last by seq) nearest the hub: it joins the hub, the others chain
    G["r4_three_galleries"] = base(None, hold([
        (11, 3, 3, 0, 0, [(20, -20), (60, -20)]), (11, 3, 3, 0, 0, [(20, 20), (60, 20)]), (11, 3, 3, 0, 0, [(20, 0), (60, 0)]),
        (12, 4, 0, 10, 0, [(24, -28), (56, -28), (56, -22), (24, -22)]), (12, 4, 0, 11, 0, [(24, 22), (56, 22), (56, 28), (24, 28)])]))
    # the first end of the gallery is nearest the hub, its far end nearer the joined hall: it joins the hall by two legs
    G["r4_far_end_hall"] = base(None, hold([
        (7, 20, 0, 0, 1, _sq(24, 0, 4)), tun(10, (24, 0)), (11, 3, 3, 0, 0, [(-24, -20), (22, -20)])]))
    # a hall whose way to the gallery's end runs into a dwelling row first: a is the row, the corner is cut away
    G["r4_join_ends_at_row"] = base(None, hold([
        (11, 3, 3, 0, 0, [(-10, -20), (48, -20)]), (12, 6, 0, 10, 0, [(10, -28), (46, -28), (46, -22), (10, -22)]),
        (7, 20, 0, 0, 1, _sq(24, -40, 4)), tun(12, (24, -40))]))
    # a gallery of width 1 (no cover) that starts at the corner of a joined hall: a doorway, two equal points
    G["r4_doorway"] = base(None, hold([
        (7, 20, 0, 0, 1, _sq(24, 0, 4)), tun(10, (24, 0)), (11, 3, 1, 0, 0, [(28, 4), (50, 4)]),
        (12, 3, 0, 12, 0, [(32, 6), (48, 6), (48, 12), (32, 12)])]))
    # the corner K0 is blocked by a long hall that is still unjoined (its centroid is farther), K1 is clear
    G["r4_both_corners"] = base(None, hold([
        (7, 20, 0, 0, 1, _sq(40, -30, 4)), tun(10, (40, -30)),
        (7, 21, 0, 0, 1, [(36, -16), (90, -16), (90, -10), (36, -10)]), tun(12, (63, -13))]))
    # the nearest head is blocked in round 1 by a hall that is joined in that round; in round 2 it ends at that hall
    G["r4_waits"] = base(None, hold([
        (7, 20, 0, 0, 1, _sq(30, 0, 4)), tun(10, (30, 0)),
        (7, 21, 0, 0, 1, [(15, -2), (21, -2), (21, 70), (15, 70)]), tun(12, (18, 34))]))
    # a hall and a gallery group each across the other's every route: the hall (shorter) is forced past the gallery's row
    G["r4_forced"] = base(None, hold([
        (7, 20, 0, 0, 1, _sq(30, 0, 4)), tun(10, (30, 0)), (11, 3, 3, 0, 0, [(44, 0), (70, 0)]),
        (12, 2, 0, 12, 0, [(15, -3), (21, -3), (21, 3), (15, 3)])]))
    # a sunk hall with two hall tunnels chained to a gallery: two links, one geometry
    G["r4_hall_two_tunnels_chained"] = base(None, hold([
        (11, 3, 3, 0, 0, [(-10, -20), (40, -20)]), (7, 20, 0, 0, 1, _sq(48, -36, 4)), tun(11, (48, -36)), tun(11, (48, -30))]))
    # the target is a chevron hall whose centroid lies in its notch: the join ends at D with a the hall
    G["r4_hall_centroid_outside"] = base(None, hold([
        (7, 20, 0, 0, 1, [(50, -10), (30, 0), (50, 10), (36, 0)]), tun(10, (42, 0)), (7, 21, 0, 0, 1, _sq(47, 0, 2)),
        tun(12, (47, 0))]))
    # two sunk halls of equal area, larger than room 1 (the great hall's tie), and two sunk seat halls, each pair joined
    # against its r3 order; four small plots of use 10 sink them (no frame: its bars would be the largest halls)
    G["r4_great_tie"] = base(None, _hold(1, 3, 400, [
        (7, 10, 0, 0, 1, _sq(76, 14, 1)), (7, 10, 0, 0, 1, _sq(44, 14, 1)), (7, 10, 0, 0, 1, _sq(4, 54, 1)),
        (7, 10, 0, 0, 1, _sq(4, 32, 1)), tun(2, (76, 14)), tun(3, (44, 14)), tun(4, (4, 54)), tun(5, (4, 32)),
        (7, 20, 0, 0, 1, _sq(62, 0, 15)), (7, 21, 0, 0, 1, _sq(30, 0, 15)), (7, 11, 0, 0, 1, _sq(0, 50, 5)),
        (7, 27, 0, 0, 1, _sq(0, 28, 5)), tun(10, (62, 0)), tun(11, (30, 0)), tun(12, (0, 50)), tun(13, (0, 28))]) +
        centre + ["kept_book 9 1"])
    # a fallen hold: the middle row carries a chained hall and stays, its neighbours collapse
    G["r4_fallen_row_carries"] = base("fallen_row_carries", hold([
        (11, 3, 3, 0, 0, [(-10, -20), (56, -20)]), (12, 3, 0, 10, 0, [(0, -28), (16, -28), (16, -22), (0, -22)]),
        (12, 3, 0, 10, 0, [(18, -28), (34, -28), (34, -22), (18, -22)]), (12, 3, 0, 10, 0, [(36, -28), (52, -28), (52, -22), (36, -22)]),
        (7, 20, 0, 0, 1, _sq(28, -40, 4)), tun(14, (28, -40))], founded=1000, ruined=3000, ending=1))
    # 7.4 (r4): a warren whose r3 draw gives a den 1 step deep
    warren = [(7, 11, 0, 0, 1, _sq(26, 0, 6)), (11, 1, 2, 2, 0, [(0, 0), (26, 0)]),
              (11, 3, 2, 0, 0, [(0, -12), (0, -44)]), (12, 6, 0, 4, 0, [(1, -40), (7, -40), (7, -14), (1, -14)]),
              (12, 5, 0, 4, 0, [(-7, -40), (-1, -40), (-1, -14), (-7, -14)]),
              (11, 3, 2, 0, 0, [(-12, 0), (-44, 0)]), (12, 7, 0, 7, 0, [(-40, 1), (-14, 1), (-14, 7), (-40, 7)])]
    G["r4_den_two_steps"] = base("den_two_steps", _hold(1, 2, 3000, warren))
    # the deeper den no longer fits where r3 laid it: it is placed in the second round; in the next grid it is dropped
    G["r4_den_second_round"] = base("den_second_round", _hold(1, 2, 3000, warren))
    G["r4_den_dropped"] = base("den_dropped", _hold(1, 2, 3000, warren))
    return G


def r4_twin(lines):
    """19.2: an r4 grid again with r3's rules."""
    return list(lines) + R4_OFF


# --- 19.2: unit vectors ---------------------------------------------------------------------------------------------------------
CHAIN_HUB = (-8, -8, 8, 8)
CHAIN_SCENES = (     # name, heads in the r3 order: ("hall", cover rectangle, centroid) or ("gal", A, B, width, row rectangles)
    ("tie_order", (("hall", (20, -4, 28, 4), (24, 0)), ("hall", (-28, -4, -20, 4), (-24, 0)), ("gal", (0, 20), (0, 40), 3, ()))),
    ("ends_at_row", (("gal", (-10, -20), (48, -20), 3, ((10, -28, 46, -22),)), ("hall", (20, -44, 28, -36), (24, -40)))),
    ("forced", (("hall", (26, -4, 34, 4), (30, 0)), ("gal", (44, 0), (70, 0), 3, ((15, -3, 21, 3),)))),
    ("waits", (("hall", (26, -4, 34, 4), (30, 0)), ("hall", (15, -2, 21, 70), (18, 34)))),
    ("both_corners", (("hall", (36, -34, 44, -26), (40, -30)), ("hall", (36, -16, 90, -10), (63, -13)))),
    ("doorway", (("hall", (20, -4, 28, 4), (24, 0)), ("gal", (28, 4), (50, 4), 1, ((32, 6, 48, 12),)))),
    ("centroid_outside", (("hall", (30, -10, 36, 10), (42, 0)), ("hall", (45, -2, 49, 2), (47, 0)))),
    ("far_end", (("hall", (20, -4, 28, 4), (24, 0)), ("gal", (-24, -20), (22, -20), 3, ()))),
    ("three_side_by_side", (("gal", (20, -20), (60, -20), 3, ((24, -28, 56, -22),)), ("gal", (20, 20), (60, 20), 3, ()),
                            ("gal", (20, 0), (60, 0), 3, ()))),
    ("zero_length_gallery", (("gal", (30, 0), (30, 0), 2, ()), ("hall", (40, -3, 46, 3), (43, 0)))),
    ("no_heads", ()))


def chain_scene_heads(spec):
    out = []
    for h in spec:
        if h[0] == "hall":
            out.append(dict(kind="hall", pts=(h[2],), cover=rect_cover(h[1]), rows=[]))
        else:
            out.append(dict(kind="gal", pts=(h[1], h[2]), cover=gallery_cover(h[1], h[2], h[3]), rows=[rect_cover(r) for r in h[4]]))
    return out


def chain_tok_text(tok):
    return "hub" if tok[0] == "hub" else ("h%d" % tok[1] if tok[0] == "head" else "r%d.%d" % (tok[1], tok[2]))


def chain_join_text(j):
    return "h=%d e=%d p=%d c=%d D=%d i=%d a=%s pts=%s forced=%d passed=%d" % (
        j["h"], j["e"], j["p"], j["c"], j["D"], j["i"], chain_tok_text(j["a"]), "/".join("%d,%d" % q for q in j["pts"]),
        1 if j["forced"] else 0, len(j["passed"]))


def r4_vectors():
    L = []
    for name, A, B, z in (("nearer_first", (0, 0), (10, 0), (2, 3)), ("nearer_last", (0, 0), (10, 0), (9, -4)),
                          ("tie_first", (0, 0), (10, 0), (5, 7)), ("tie_first_swapped", (10, 0), (0, 0), (5, 7)),
                          ("zero_length", (4, 4), (4, 4), (0, 0)), ("negative", (-7, -3), (-7, 12), (-9, 5))):
        L.append("anchor_gallery %s A %d %d B %d %d z %d %d : %d %d" % ((name,) + A + B + z + chain_anchor(("gal", A, B), z)))
    L.append("anchor_hall c 7 -3 z 0 0 : %d %d" % chain_anchor(("hall", (7, -3)), (0, 0)))
    for z in ((20, 3), (-20, -30), (0, 0), (8, 8), (9, -9)):
        L.append("anchor_hub rect %d %d %d %d z %d %d : %d %d" % (CHAIN_HUB + z + chain_anchor(("hub", CHAIN_HUB), z)))
    kt = lambda K: "-" if K is None else "%d,%d" % K  # noqa: E731
    for n in ((0, 0), (10, -7)):
        for d in ((5, 3), (5, -3), (-5, 3), (-5, -3), (3, 5), (3, -5), (-3, 5), (-3, -5), (4, 4), (4, -4), (-4, 4), (-4, -4),
                  (6, 0), (0, -6), (0, 0)):
            z = (n[0] + d[0], n[1] + d[1])
            D, K0, _ = chain_route(n, z, 0)
            _, K1, _ = chain_route(n, z, 1)
            L.append("corner n %d %d z %d %d : D %d K0 %s K1 %s" % (n + z + (D, kt(K0), kt(K1))))
    for name, n, z, c in (("one_leg", (2, 5), (7, 5), 0), ("two_leg_k0", (0, 0), (3, -2), 0), ("two_leg_k1", (0, 0), (3, -2), 1),
                          ("zero_length", (4, 4), (4, 4), 0), ("tall_k0", (1, 1), (-1, 4), 0), ("tall_k1", (1, 1), (-1, 4), 1),
                          ("square_k0", (-2, -2), (0, 0), 0)):
        D, K, walk = chain_route(n, z, c)
        L.append("walk %s n %d %d z %d %d c %d : %s" % ((name,) + n + z + (c, " ".join("%d,%d" % q for q in walk))))
    for q in ((0, 0), (-3, 2), (5, -1)):
        L.append("block %d %d : %s" % (q + (" ".join("%d,%d" % c_ for c_ in chain_block(q)),)))
    for name, pts in (("two_leg", ((0, 0), (4, 0), (4, 3))), ("one_leg", ((2, -3), (2, 1))), ("zero_length", ((4, 4), (4, 4))),
                      ("negative", ((-5, -2), (-5, -6), (-1, -6))), ("corner_only", ((3, 3), (3, 3), (6, 3)))):
        cov = set()
        for q in polyline_walk(pts):
            cov.update(chain_block(q))
        un = set()
        for a_, b_ in zip(pts, pts[1:]):
            un |= gallery_cover(a_, b_, JOIN_WIDTH)
        L.append("join_cover4 %s %s : %d %s union_of_galleries %d" % (name, "/".join("%d,%d" % q for q in pts), len(cov),
                                                                    _cells_text(cov), 1 if cov == un else 0))
    for n, z, c in (((0, 0), (6, -4), 0), ((0, 0), (6, -4), 1), ((0, 0), (0, 5), 0)):
        D, K, walk = chain_route(n, z, c)
        for i in sorted({0, 1, 2, 4, 5, 6, 7, D} & set(range(D + 1))):
            L.append("points n %d %d z %d %d c %d i %d : %s" % (n + z + (c, i, "/".join("%d,%d" % q for q in chain_points(walk, K, i)))))
    for dmin in (1, 2, 4):
        for ref in (1, 2, 7):
            for u1 in (0, 67, 600):
                L.append("den_depth min %d ref_deep %d u1 %d : %d" % (dmin, ref, u1, quarter_size(16, ref, 0, u1, dmin)[1]))
    for name, spec in CHAIN_SCENES:
        heads = chain_scene_heads(spec)
        L.append("candidates %s round1 : %s" % (name, " ".join("%d,%d,%d,%d,%d" % cd for cd in chain_candidates(
            CHAIN_HUB, heads, [("hub",)], list(range(len(heads))))) or "-"))
        if len(heads) >= 2:
            L.append("candidates %s after_head0 : %s" % (name, " ".join("%d,%d,%d,%d,%d" % cd for cd in chain_candidates(
                CHAIN_HUB, heads, [("hub",), ("head", 0)], list(range(1, len(heads)))))))
        L.append("chain %s : %s" % (name, " ; ".join(chain_join_text(j) for j in chain_level(CHAIN_HUB, heads)) or "-"))
    return L


def r4_join_lines(name, res):
    """`grid <name> join ...`: what 8.2 decided for each join of a hand grid (the reference's own rounds), in join order."""
    L = []
    for st in res["S"]:
        for j in getattr(st, "joins", []) if st.owner_type == 4 else []:
            L.append("grid %s join x%d level %d b %d a %d e %d p %d c %d D %d i %d forced %d passed %d pts %s" % (
                name, st.id, j["level"], j["b"].seq, j["a_room"].seq, j["e"], j["p"], j["c"], j["D"], j["i"],
                1 if j["forced"] else 0, len(j["passed"]), "/".join("%d,%d" % q for q in j["pts"])))
    return L


def hold_lines_r4(name, inp, res):
    """One `joins4` line per world case: what RH15 (r4) and RH13's hard floor count, from the rows (chain_scan) and, for
    the forced joins, from the reference's own rounds."""
    stats = {}
    bad = hold_invariants_r3(inp, res, stats)
    if bad:
        raise Fatal("%s: %s" % (name, bad[0]))
    forced = sum(1 for st in res["S"] if st.owner_type == 4 for j in getattr(st, "joins", []) if j["forced"])
    return ["case %s joins4 joins %d from_hub %d passing %d passing_hewn %d joins_hewn %d forced %d longest %d hub_most %d "
            "dens %d dens_two_steps_or_less %d dens_under_two %d" % (
                name, stats.get("joins", 0), stats.get("from_hub", 0), stats.get("passing", 0), stats.get("passing_hewn", 0),
                stats.get("joins_hewn", 0), forced, stats.get("longest", 0), stats.get("hub_most", 0), stats.get("dens", 0),
                stats.get("dens_shallow", 0), stats.get("dens_strip", 0))]


R3_WORLD_CASES = [("holds-r3-%d-512" % s, "s%d-512.db" % s, "holds-r3") for s in range(5)] + \
    [("holds-r3-%d-1024" % s, "s%d-1024.db" % s, "holds-r3") for s in range(3)]


def r4_gate(old_text, new_text):
    """19.2: the lines of the r3 golden that must not move. (a) every `grid <name> table` and `row` line of the 24 r2
    grids and of the 29 r3 twins; (b) the table lines of r3's world cases `shipped-*`, now named `holds-r3-*`, and of
    every other world case of r3 (holds-r2-*, holds-off-*, holds-nowear-*, holds-tight-*); (c) the fixture file hashes
    of the four hold fixtures; (d) the table lines of the 29 r3 grids, derived again here with the three r4 values of
    r3 (hold_join_chain 0, hold_den_deep_min 1, hold_row_deep_max 6): these are not in the new golden, whose r3 grids
    run under the r4 tuning."""
    new = set(new_text.splitlines())
    r3g = r3_grid_defs()
    P = []
    again = {}
    for name, lines in r3g.items():
        inp, res = _derive_lines(r4_twin(lines))
        again[name] = {"grid %s table %s %d %s" % (name, tn, len(res[tn]), table_hash(res[tn])) for tn in _R3_TABLES}
    n_grid = 0
    for ln in old_text.splitlines():
        w = ln.split(" ")
        want = None
        if w[0] == "grid" and w[2] in ("table", "row"):
            if w[1] in r3g:
                if w[2] == "table" and w[3] in _R3_TABLES:
                    n_grid += 1
                    if ln not in again[w[1]]:
                        P.append("(r3 rules again) " + ln[:120])
                continue
            want = ln
        elif w[0] == "case" and w[2] == "table":
            want = ln.replace("case shipped-", "case holds-r3-", 1) if w[1].startswith("shipped-") else ln
        elif w[0] == "fixture" and w[1] in ("holds-off", "holds-nowear", "holds-tight", "holds-r2"):
            want = ln
        if want is not None and want not in new:
            P.append(ln[:120])
    print("gate: %d table lines of the r3 grids derived again with r3's values" % n_grid)
    moved = set()
    for ln in old_text.splitlines():
        w = ln.split(" ")
        if w[0] == "grid" and w[1] in r3g and w[2] in ("table", "row", "meta", "report"):
            if ln not in new and w[2] in ("table", "row"):
                moved.add(w[1])
            if w[1] in R3_MOVED:
                twin = "grid %s_r3 %s" % (w[1], ln.split(" ", 2)[2])
                if w[2] == "report" and w[3] == "hold_joins":
                    twin += "/0"      # 15 (r4): the third count is printed whatever the switch; with it off no join leaves a non-hub
                if twin not in new:
                    P.append("(twin) " + ln[:120])
    if moved != set(R3_MOVED):
        P.append("R3_MOVED is not the set of r3 grids that move: %s" % sorted(moved ^ set(R3_MOVED)))
    return P


def r4_reader_cases(small, cases):
    """The 23 cases: the 22 of r3 (d_st7_join_from_room names an added room, part 0 of role 6 or 2, as spec 13 r4 asks)
    and d_st7_join_diagonal: the middle point of a three-point join moved off both axes."""
    C = list(cases)
    for st in small["S"]:
        if st.owner_type != 4:
            continue
        for ln in st.links:
            if ln.kind == 3 and ln.b is not None and ln.b.part > 0 and len(ln.pts) == 3:
                a_, m_, z_ = ln.pts
                bad = [a_, (m_[0] + (1 if m_[0] == a_[0] else 0) + (1 if m_[0] == z_[0] else 0),
                            m_[1] + (1 if m_[1] == a_[1] else 0) + (1 if m_[1] == z_[1] else 0)), z_]
                assert not chain_straight(bad) and bad[1][0] not in (a_[0], z_[0]) and bad[1][1] not in (a_[1], z_[1])
                C.append(("d_st7_join_diagonal", "small", "UPDATE structure_link SET points = X'%s' WHERE structure = %d AND seq = %d" % (
                    encode_points(bad).hex(), st.id, ln.seq), "structure: x%d link %d is malformed" % (st.id, ln.seq)))
                return C
    return C


def holds_census_r4(directory, fix=None):
    """RH15 as restated at r4 and RH13's hard floor over the worlds of a directory, from the reference's own rows."""
    import glob
    tot = {}
    worlds = bad_worlds = 0
    for path in sorted(glob.glob(os.path.join(directory, "*.db"))):
        inp = load_world(path, fix)
        res = derive(inp)
        stats = {}
        bad = hold_invariants_r3(inp, res, stats) + hold_invariants_built_r4(res)
        worlds += 1
        bad_worlds += 1 if bad else 0
        forced = sum(1 for st in res["S"] if st.owner_type == 4 for j in getattr(st, "joins", []) if j["forced"])
        stats["forced"] = forced
        print("%s: joins %d from_hub %d forced %d passing %d longest %d hub_most %d dens %d (4 m or less %d, under 2 steps %d)%s" % (
            os.path.basename(path), stats.get("joins", 0), stats.get("from_hub", 0), forced, stats.get("passing", 0),
            stats.get("longest", 0), stats.get("hub_most", 0), stats.get("dens", 0), stats.get("dens_shallow", 0),
            stats.get("dens_strip", 0), (" PROBLEM " + bad[0]) if bad else ""))
        for k in ("joins", "joins_hewn", "from_hub", "forced", "passing", "passing_hewn", "dens", "dens_shallow", "dens_strip"):
            tot[k] = tot.get(k, 0) + stats.get(k, 0)
        for k in ("longest", "hub_most"):
            tot[k] = max(tot.get(k, 0), stats.get(k, 0))
    pc = lambda a, b: "%d/%d (%.1f%%)" % (a, b, 100.0 * a / b) if b else "0/0"  # noqa: E731
    print("RH15 (r4) passing joins: %s pooled, %s of hewn holds; forced joins: %s; joins from a hub: %s; most joins on one hub %d; "
          "longest join %d m; diagonal legs 0 (invariant 17) in %d of %d worlds" % (
              pc(tot.get("passing", 0), tot.get("joins", 0)), pc(tot.get("passing_hewn", 0), tot.get("joins_hewn", 0)),
              pc(tot.get("forced", 0), tot.get("joins", 0)), pc(tot.get("from_hub", 0), tot.get("joins", 0)),
              tot.get("hub_most", 0), tot.get("longest", 0), worlds - bad_worlds, worlds))
    print("RH13 (r4) dens of rough holds under 2 steps on a side: %s (hard floor: 0); 4 m deep or less: %s" % (
        pc(tot.get("dens_strip", 0), tot.get("dens", 0)), pc(tot.get("dens_shallow", 0), tot.get("dens", 0))))


def r4_selfcheck():
    """What spec 19.2 says of each r4 hand grid, asserted on the reference's own rounds and rows; the small rules by hand;
    planted faults against the scan of invariants 17 to 19. (The r3 rules: `selfcheck --r3`.)"""
    assert len(FIELDS) == 65 and FIELD_NAMES[FIELDS_R3N:] == list(ABSENT_R4) and len(COUNTERS) == 19 and len(meta_keys()) == 84
    t = shipped_tuning()
    assert (t["hold_join_chain"], t["hold_den_deep_min"], t["hold_row_deep_max"]) == (1, 2, 7) and not structures_order(t)
    assert tuning_in_range(t) and not structures_order(dict(t, hold_den_deep_min=4, hold_row_deep_max=1))
    for name in ("holds-off", "holds-nowear", "holds-tight", "holds-r2", "holds-r3", "structures-deep"):
        ft = fixture(name)[0]
        assert all(ft[k] == v for k, v in ABSENT_R4.items()) and ft["hold_row_deep_max"] == 6, name
    assert fixture("holds-r3")[0]["hold_forms"] == 1 and fixture("holds-r3")[0]["hold_wear"] == 2
    assert fixture_files("holds-r3")["derive/structures.toml"].count("\n") == 63
    assert fixture_files("holds-r2")["derive/structures.toml"].count("\n") == 50
    assert fixture_files("structures-small")["derive/structures.toml"].count("\n") == 65
    assert fixture("structures-small")[0] == t
    # the small rules, by hand (8.2)
    assert chain_block((0, 0)) == ((-1, -1), (0, -1), (-1, 0), (0, 0))
    assert chain_route((0, 0), (5, 3), 0)[:2] == (8, (5, 0)) and chain_route((0, 0), (5, 3), 1)[1] == (0, 3)
    assert chain_route((0, 0), (3, 5), 0)[1] == (0, 5) and chain_route((0, 0), (4, -4), 0)[1] == (4, 0)
    assert chain_route((0, 0), (6, 0), 1)[1] is None and chain_route((4, 4), (4, 4), 0) == (0, None, [(4, 4)])
    assert chain_route((0, 0), (3, -2), 0)[2] == [(3, -2), (3, -1), (3, 0), (2, 0), (1, 0), (0, 0)]
    assert chain_anchor(("gal", (0, 0), (10, 0)), (5, 7)) == (0, 0) and chain_anchor(("gal", (0, 0), (10, 0)), (9, -4)) == (10, 0)
    assert chain_anchor(("hub", CHAIN_HUB), (20, 3)) == (8, 3) and chain_anchor(("hall", (7, -3)), (0, 0)) == (7, -3)
    D, K, walk = chain_route((0, 0), (6, -4), 0)
    assert K == (6, 0) and walk.index(K) == 4
    assert chain_points(walk, K, 2) == [(6, -2), (6, -4)] and chain_points(walk, K, 4) == [(6, 0), (6, -4)]
    assert chain_points(walk, K, 5) == [(5, 0), (6, 0), (6, -4)] and chain_points(walk, K, 0) == [(6, -4), (6, -4)]
    for pts in (((0, 0), (4, 0), (4, 3)), ((2, -3), (2, 1)), ((4, 4), (4, 4))):
        cov = set()
        for q in polyline_walk(pts):
            cov.update(chain_block(q))
        un = set()
        for a_, b_ in zip(pts, pts[1:]):
            un |= gallery_cover(a_, b_, JOIN_WIDTH)
        assert cov == un, pts
    assert not gallery_cover((28, 4), (50, 4), 1)         # a gallery of width 1 has no cover (2: dist < wd in doubled units)
    assert quarter_size(16, 3, 0, 0, 1) == (8, 1) and quarter_size(16, 3, 0, 0, 2) == (8, 2) and quarter_size(16, 1, 0, 600, 4)[1] == 4
    assert quarter_size(16, 7, 0, 600, 2)[1] == 8 and quarter_size(16, 7, 0, 0, 2)[1] == 4
    J = {name: {j["h"]: j for j in chain_level(CHAIN_HUB, chain_scene_heads(spec))} for name, spec in CHAIN_SCENES}
    order = {name: [j["h"] for j in chain_level(CHAIN_HUB, chain_scene_heads(spec))] for name, spec in CHAIN_SCENES}
    assert order["tie_order"] == [2, 0, 1] and order["three_side_by_side"] == [2, 0, 1] and order["no_heads"] == []
    assert J["ends_at_row"][1]["a"] == ("row", 0, 0) and len(J["ends_at_row"][1]["pts"]) == 2 and J["ends_at_row"][1]["i"] < 20
    assert J["forced"][0]["forced"] and J["forced"][0]["passed"] == [("row", 1, 0)] and J["forced"][1]["a"] == ("head", 0)
    assert not J["forced"][1]["forced"] and order["waits"] == [1, 0] and J["waits"][0]["a"] == ("head", 1) and J["waits"][0]["p"] == 0
    assert J["both_corners"][0]["c"] == 1 and J["both_corners"][0]["a"] == ("hub",)
    assert J["doorway"][1]["i"] == 0 and J["doorway"][1]["pts"] == [(28, 4), (28, 4)] and J["doorway"][1]["a"] == ("head", 0)
    assert J["centroid_outside"][1]["i"] == J["centroid_outside"][1]["D"] == 5 and J["centroid_outside"][1]["a"] == ("head", 0)
    assert J["far_end"][1]["e"] == 1 and J["far_end"][1]["a"] == ("head", 0) and len(J["far_end"][1]["pts"]) == 3
    # the hand grids
    G = holds_grid_defs()
    I, RES = {}, {}

    def H(name):
        if name not in RES:
            I[name], RES[name] = _derive_lines(G[name])
            bad = invariants(I[name], RES[name]) + hold_invariants_built(RES[name]) + hold_invariants_built_r4(RES[name])
            assert not bad, (name, bad[0])
        return _hold_of(RES[name])

    def room(st, part):
        return [r for r in st.rooms if r.part == part][0]

    def jn(st, part):
        return [j for j in st.joins if j["b"].part == part][0]
    for name in G:
        if name.startswith(("r3_", "r4_")):
            H(name)
    st = H("r4_three_galleries")
    assert [j["b"].part for j in st.joins] == [12, 10, 11] and [j["a_room"].part for j in st.joins] == [0, 12, 12]
    assert room(st, 12).seq < room(st, 10).seq < room(st, 13).seq < room(st, 11).seq < room(st, 14).seq
    assert room(st, 13).up is room(st, 10) and all(len(j["pts"]) == 2 for j in st.joins)
    assert sum(1 for j in st.joins if j["a_room"].role == 16 and j["a_room"].part > 0) == 2
    lines = dict(x.split(" = ") for x in hold_report_lines_all(RES["r4_three_galleries"]))
    assert lines["hold_joins"] == "3/0/2", lines["hold_joins"]
    st = H("r4_far_end_hall")
    j = jn(st, 12)
    assert j["e"] == 1 and j["a_room"] is room(st, 10) and len(j["pts"]) == 3 and j["pts"][-1] == (22, -20)
    st = H("r4_join_ends_at_row")
    j = jn(st, 12)
    assert j["a_room"] is room(st, 11) and j["a_room"].role == 6 and j["pts"] == [(24, -28), (24, -40)] and j["i"] < j["D"]
    st = H("r4_doorway")
    j = jn(st, 12)
    assert j["i"] == 0 and j["pts"] == [(28, 4), (28, 4)] and j["a_room"] is room(st, 10)
    st = H("r4_both_corners")
    assert jn(st, 10)["c"] == 1 and jn(st, 10)["a_room"].role == 5 and len(jn(st, 10)["pts"]) == 3
    st = H("r4_waits")
    assert [j["b"].part for j in st.joins] == [12, 10] and jn(st, 10)["a_room"] is room(st, 12) and jn(st, 10)["p"] == 0
    assert room(st, 12).seq < room(st, 10).seq
    st = H("r4_forced")
    assert jn(st, 10)["forced"] and jn(st, 10)["passed"] and not jn(st, 12)["forced"] and jn(st, 12)["a_room"] is room(st, 10)
    stats = {}
    assert not hold_invariants_r3(I["r4_forced"], RES["r4_forced"], stats) and stats["passing"] == 1 and stats["joins"] == 2
    st = H("r4_hall_two_tunnels_chained")
    js = [ln for ln in st.links if ln.kind == 3 and ln.b is room(st, 11)]
    assert len(js) == 2 and js[0].a is js[1].a is room(st, 10) and js[0].pts == js[1].pts and len(js[0].pts) == 3
    assert room(st, 11).tlink is js[0] and [ln.part for ln in js] == [12, 13] and RES["r4_hall_two_tunnels_chained"]["meta"][
        "structures.hold_joined"] == 2
    st = H("r4_hall_centroid_outside")
    j = jn(st, 12)
    assert j["i"] == j["D"] == 5 and j["a_room"] is room(st, 10) and j["pts"] == [(42, 0), (47, 0)]
    assert not any(c_ in part_cover(st.pl.part(10)) for c_ in chain_block((42, 0)))
    st = H("r4_great_tie")
    assert room(st, 10).role == 3 and room(st, 11).seq < room(st, 10).seq             # the r3 order decides the tie
    assert [(i.room.part, i.kind, i.ref) for i in st.items] == [(12, 4, 9)] and room(st, 13).seq < room(st, 12).seq
    st = H("r4_fallen_row_carries")
    assert [room(st, p_).state for p_ in (11, 12, 13)] == [2, 0, 2] or (room(st, 11).state, room(st, 13).state) == (2, 2)
    assert room(st, 12).state != 2 and room(st, 14).up is room(st, 12) and room(st, 14).state != 2
    for name in ("r4_den_two_steps", "r4_den_second_round", "r4_den_dropped"):
        a, b = H(name), H(name + "_r3")
        da = [min(r.wf, r.wr) for r in a.rooms if r.part == 0 and r.role == 6]
        db = [min(r.wf, r.wr) for r in b.rooms if r.part == 0 and r.role == 6]
        assert min(da) >= 2 and min(db) == 1, (name, da, db)
        ka = [(k_, v.get("round2", 0), v.get("q_dropped", 0)) for k_, v in sorted(a.level_stats.items())]
        kb = [(k_, v.get("round2", 0), v.get("q_dropped", 0)) for k_, v in sorted(b.level_stats.items())]
        if name == "r4_den_two_steps":
            assert ka == kb and len(da) == len(db)
        elif name == "r4_den_second_round":
            assert sum(x[1] for x in ka) > sum(x[1] for x in kb) and len(da) == len(db)
        else:
            assert sum(x[2] for x in ka) > sum(x[2] for x in kb) and len(da) < len(db)
    for name in r4_grid_defs():      # the twins: r3's joins (from the hub, two points)
        st = H(name + "_r3")
        hubs_ = {r for r in st.rooms if r.role == 5 and r.part == 0}
        assert not st.joins and all(ln.a in hubs_ and len(ln.pts) == 2 for ln in st.links if ln.kind == 3 and ln.b.part > 0), name
    stats = {}
    assert not hold_invariants_r3(I["r3_join_crosses_plan_room"], RES["r3_join_crosses_plan_room"], stats)
    assert stats.get("passing", 0) == 0 and stats["joins"] >= 2          # no longer the crossing witness (19.2)
    # planted faults against the scan

    def planted(name, table, change, want):
        res = dict(RES[name])
        rows = [list(r) for r in res[table]]
        change(rows)
        res[table] = [tuple(r) for r in rows]
        bad = hold_invariants_r3(I[name], res)
        assert any(b.startswith(want) for b in bad), (name, want, bad[:3])
    H("r4_far_end_hall")
    lk3 = [x for x in RES["r4_far_end_hall"]["structure_link"] if x[2] == 3 and len(decode_points(x[12])) == 3][0]

    def skew(rows):
        for r in rows:
            if r[1] == lk3[1]:
                pts = decode_points(r[12])
                r[12] = encode_points([pts[0], (pts[1][0] + 1, pts[1][1] + 1), pts[2]])
    planted("r4_far_end_hall", "structure_link", skew, "d17:")
    leg = [r for r in RES["r4_far_end_hall"]["structure_room"] if r[3] == 16 and r[10] == 0][0]

    def from_leg(rows):
        for r in rows:
            if r[1] == lk3[1]:
                r[6] = leg[1]
    planted("r4_far_end_hall", "structure_link", from_leg, "d17:")

    def from_hub(rows):      # the join that ends at the hall named from the hub instead: it does not start at its a
        for r in rows:
            if r[1] == lk3[1]:
                r[6] = 2
    planted("r4_far_end_hall", "structure_link", from_hub, "d17:")
    H("r4_den_two_steps")
    den = [r for r in RES["r4_den_two_steps"]["structure_room"] if r[3] == 6 and r[10] == 0][0]

    def strip(rows):
        for r in rows:
            if r[1] == den[1]:
                if r[7] - r[5] <= r[8] - r[6]:
                    r[7] = r[5] + STEP
                else:
                    r[8] = r[6] + STEP
    planted("r4_den_two_steps", "structure_room", strip, "d19:")
    # the reader cases and the gate's inputs exist
    assert len(r4_vectors()) > 100


def chain_straight(pts):
    """17: two or three points and no diagonal leg (consecutive points differ in at most one coordinate)."""
    return len(pts) in (2, 3) and all(a[0] == b[0] or a[1] == b[1] for a, b in zip(pts, pts[1:]))


def polyline_walk(pts):
    """The lattice points of an axis-parallel polyline, from its first point to its last."""
    walk = [tuple(pts[0])]
    for goal in pts[1:]:
        x, y = walk[-1]
        while (x, y) != tuple(goal):
            x += (goal[0] > x) - (goal[0] < x)
            y += (goal[1] > y) - (goal[1] < y)
            walk.append((x, y))
    return walk


def chain_scan(sid, parts, rm, lk, tl, hub_of, rough, stats):
    """Invariants 10 (as amended), 17 and 18 of one hold on the stored rows, with hold_join_chain 1; counts into stats:
    joins, joins_hewn, passing, passing_hewn (RH15: a join that, at a walk point strictly between its two end points,
    has a block cell in the cover of a room that is neither its a nor of its b's group), from_hub, longest, hub_most."""
    P = []
    by = {r[1]: r for r in rm}
    kind_of = lambda seq: parts[seq - 1]["kind"] if 1 <= seq <= len(parts) else 0  # noqa: E731
    cov = {}

    def cover(r):
        if r[1] not in cov:
            cov[r[1]] = rect_cover(r[5:9]) if r[10] == 0 else part_cover(parts[r[10] - 1])
        return cov[r[1]]

    def group(r):      # the plan rooms of r's group: a hall alone; a gallery with its rows; a row with its gallery's group
        if kind_of(r[10]) == 12:
            g = parts[r[10] - 1]["ref"]
        elif kind_of(r[10]) == 11:
            g = r[10]
        else:
            return {r[1]}
        return {x[1] for x in rm if x[10] == g or (kind_of(x[10]) == 12 and parts[x[10] - 1]["ref"] == g)}
    per_hub = {}
    for lv, H in sorted(hub_of.items()):
        level_rooms = [r for r in rm if r[2] == lv and (r is H or r[10] > 0)]
        heads = [r for r in level_rooms if kind_of(r[10]) in (7, 11)]
        for r in heads:
            x = tl.get(r[1])
            pts = decode_points(x[12]) if x is not None else []
            if x is None or x[2] != 3 or x[4] != lv or x[5] != lv:
                P.append("d10: x%d sunk room %d of a hubbed level has no join" % (sid, r[1]))
                continue
            stats["joins"] = stats.get("joins", 0) + 1
            stats["joins_hewn"] = stats.get("joins_hewn", 0) + (0 if rough else 1)
            a = by.get(x[6])
            grp = group(r)
            if a is None or a[2] != lv or a[1] >= r[1] or not (a is H or a[10] > 0) or a[1] in grp:
                P.append("d17: x%d the join of room %d names room %d as its a" % (sid, r[1], x[6]))
                continue
            if not chain_straight(pts):
                P.append("d17: x%d the join of room %d has %d points or a diagonal leg" % (sid, r[1], len(pts)))
                continue
            part = parts[r[10] - 1]
            ends = [centroid(part["pts"])] if part["kind"] == 7 else [tuple(part["pts"][0]), tuple(part["pts"][-1])]
            if tuple(pts[-1]) not in ends:
                P.append("d17: x%d the join of room %d does not end at an end of the room" % (sid, r[1]))
            if not any(cl in cover(a) for cl in chain_block(pts[0])):
                apart = parts[a[10] - 1] if a[10] > 0 else None
                anchors = [] if apart is None else ([centroid(apart["pts"])] if apart["kind"] == 7 else
                                                    [tuple(apart["pts"][0]), tuple(apart["pts"][-1])] if apart["kind"] == 11 else [])
                if tuple(pts[0]) not in anchors:      # the "no such i" case of 8.2 (r4 T-23: also a gallery with no cover there)
                    P.append("d17: x%d the join of room %d does not start at its a (room %d)" % (sid, r[1], a[1]))
            for y in lk:      # a hall's tunnels: the same a and points
                if y[2] == 3 and y[7] == r[1] and (y[6] != x[6] or y[12] != x[12] or y[4] != lv or y[5] != lv):
                    P.append("d17: x%d the joins of room %d differ (links %d and %d)" % (sid, r[1], x[1], y[1]))
            walk = polyline_walk(pts)
            hit = set()
            for q in walk[1:-1]:
                for o in level_rooms:
                    if o[1] not in grp and o[1] not in hit and any(cl in cover(o) for cl in chain_block(q)):
                        hit.add(o[1])
            if a[1] in hit:
                P.append("d17: x%d the join of room %d runs on through its a (room %d)" % (sid, r[1], a[1]))
            if hit - {a[1]}:
                stats["passing"] = stats.get("passing", 0) + 1
                stats["passing_hewn"] = stats.get("passing_hewn", 0) + (0 if rough else 1)
                stats.setdefault("passing_list", []).append((sid, r[1]))
            stats["longest"] = max(stats.get("longest", 0), len(walk) - 1)
            if a is H:
                stats["from_hub"] = stats.get("from_hub", 0) + 1
                per_hub[(sid, lv)] = per_hub.get((sid, lv), 0) + 1
            # 10 as amended: from the hub by the a rooms of joins and the tree links of rows, on the level
            at, steps = r, 0
            while at is not H and steps <= len(rm):
                y = tl.get(at[1])
                at = by.get(y[6]) if y is not None and y[4] == lv and y[5] == lv else None
                steps += 1
                if at is None or at[2] != lv:
                    break
            if at is not H:
                P.append("d10: x%d sunk room %d is not reached from the hub of its level" % (sid, r[1]))
    if per_hub:
        stats["hub_most"] = max(stats.get("hub_most", 0), max(per_hub.values()))
    return P


def hold_invariants_built_r4(res):
    """What only the reference's own structures show (ST14 proves it for the engine): invariant 18, no join made in an
    ordinary round passes a room; the stored a is the room first met; a join's a precedes its b."""
    P = []
    for st in res["S"]:
        if st.owner_type != 4:
            continue
        for j in getattr(st, "joins", []):
            if j["passed"] and not j["forced"]:
                P.append("d18: x%d the ordinary join of room %d passes a room" % (st.id, j["b"].seq))
            if j["a_room"].seq >= j["b"].seq or j["b"].up is not j["a_room"]:
                P.append("d17: x%d the join of room %d hangs from room %d" % (st.id, j["b"].seq, j["a_room"].seq))
    return P


if __name__ == "__main__":
    sys.exit(main(sys.argv))
