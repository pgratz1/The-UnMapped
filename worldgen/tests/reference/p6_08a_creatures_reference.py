#!/usr/bin/env python3
"""The test writer's independent reference for P6-08a, creatures of place and land moods
(docs/specs/p6-08a-creatures-of-place.md r1, Paul's answers Q-P6-08a-1 to 5 as recommended; generator 0.57.0, schema 33,
world report v16, streams 173 to 176). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py vectors
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py grids
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py identity [--inputs DIR] [--cli PATH] [--check]
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py make-root NAME DIR    (creatures-small, shipped)
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py check-world DB [--tuning shipped|small|DIR] [--data DIR]
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py dump DB [--tuning ...] [--data DIR]
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py census DIR [--tuning ...] [--data DIR]
    python3 -B worldgen/tests/reference/p6_08a_creatures_reference.py selfcheck [--inputs DIR]
    (any command with --061: P6-09a 14's give-way rule, CP11 and the meta keys creatures.kin and kin_removed)

What it holds:
  - the data kind `creature` (9, 10) with its field bounds and the check messages of 9 and 10.4, the two tunings
    `derive.moods` (11.2) and `derive.creatures` (11.3) with `moods_radii`, the shipped roster of 11.1 transcribed
    (used when a data root has no `creatures/` directory yet: the nouns and plurals are the engineer's, see T-4);
  - land moods (4): sources C1 to H3, the fae wood and its foci (stream 173), the order of 4.6, the cover of 4.7;
  - creatures (5 to 7): anchors, roles, candidates and effective weights, passes S, B, W (streams 174 to 176), caps,
    gaps, the floor of 6.6 and the mood and event of 7.1;
  - the `[moods]` and `[creatures]` blocks of world report v16 (17), `occupant_of` and `creature_why_text` (14.3);
  - `check-world DB`: on a 0.56.0 world (no `moods`/`creatures` stage) it computes the four tables, and checks the
    invariants of 20 on its own rows; on a 0.57.0 world it compares every stored row and the meta keys of 13.3 with the
    recomputation (LD5, LD6, CP7, CP8) and reports every difference. The two stages read only rows that exist at
    0.56.0 and change none of them, so a 0.56.0 world plus the data root is their exact input;
  - `census DIR`: the measures of 21 over every *.db of DIR;
  - the hand grids of worldgen/tests/data/creatures/grids.txt (23.4) with hand-worked `expect` lines, and the vectors of
    23.5 in worldgen/tests/golden/p6-08a-creatures.txt.
Readings where the spec is open are T-1 to T-n in docs/reviews/p6-08a-tests-notes.md (marked `T-n` below).
Integer arithmetic only (numpy integer and boolean arrays for whole-map masks; no float anywhere).
Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import os
import shutil
import sqlite3
import subprocess
import sys
import tomllib

import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import core_reference as cr  # noqa: E402  (stream keys)
import p0_world_check as pw  # noqa: E402  (layer blobs)
import p3_names_reference as nr  # noqa: E402  (keyed draws, weighted)
import p6_03_routes_reference as r3  # noqa: E402  (road chains)

VERSION = "0.63.0"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09b (L-M1): 0.62.0, schema 37, v22; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1) (P6-08d: 0.58.0, 34, v17); P6-08d (L-M1): the golden carries the current version (P6-08a: 0.57.0, 33, v16)
VERSION_BEFORE = "0.56.0"
SCHEMA = 38   # P6-09e (L-M1): 0.63.0, schema 38, v23
REPORT_HEADER = "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18)
STREAM_COUNT = 176
STREAMS = ((173, "derive.moods.focus"), (174, "derive.creatures.fill"), (175, "derive.creatures.kind"),
           (176, "derive.creatures.count"))
K_F, K_P, K_K, K_N = (s[1] for s in STREAMS)
GLYPH_CREATURE, GLYPH_FOCUS, GLYPH_WARY, GLYPH_FRIENDLY = 34, 35, 36, 37   # 18 [r2]: 34 hostile, 36 wary, 37 friendly
NEW_TABLES = ("land_mood", "creature_kind", "creature_rule", "creature_place")
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08a-creatures.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-08a-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "creatures")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-08a", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_056 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-08a-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

# --- codes (4.1, 9, 10.1, 13.2) ------------------------------------------------------------------------------------------
MOOD_WORDS = {1: "corrupted", 2: "enchanted", 3: "hallowed"}
SOURCE_WORDS = {1: "blight", 2: "horror's land", 3: "dark sanctum", 4: "hold lost", 5: "cursed relic",
                6: "cursed relic at rest", 7: "restless dead", 8: "fae wood", 9: "fae town", 10: "fae refuge", 11: "tower",
                12: "relic at rest", 13: "ring", 14: "grove", 15: "spring", 16: "sacred shrine", 17: "old temple",
                18: "blessing", 19: "dark sack", 20: "butcher's field", 21: "overrun", 22: "dark temple",
                23: "profane shrine", 24: "curse", 25: "dark court", 26: "lingering evil"}   # 14.1 [r2] 19 to 26
SOURCE_KEYS = ("blight", "horror_land", "dark_sanctum", "hold_lost", "cursed_relic", "cursed_relic_rest", "restless_dead",
               "fae_wood", "fae_town", "fae_refuge", "tower", "fair_relic", "ring", "grove", "spring", "sacred_shrine",
               "old_temple", "blessing", "dark_sack", "butcher_field", "overrun", "dark_temple", "profane_shrine", "curse",
               "dark_court", "lingering_evil")   # 10.2 [r2] the source keys, codes 1 to 26
NSOURCES = 26
SOURCE_MOOD = {s: (1 if (s <= 7 or s >= 19) else 2 if s <= 15 else 3) for s in range(1, NSOURCES + 1)}
QUEST_WORDS = ("none", "blessing", "cure", "guide", "token")   # 9 [r2] codes 0 to 4
NATURES = ("beast", "monster", "undead", "spirit", "fey", "construct", "warped", "holy")
TEMPERS = ("hostile", "wary", "friendly")
ANCHORS = ("battlefield", "barrow", "tomb", "fortress", "mine", "lair", "den", "temple", "shrine", "sanctum", "tower",
           "relic", "wild", "crossing", "heart")   # [r2] 15 heart
ROLES = ("tenant", "successor", "haunt", "wild", "crossing", "heart")   # [r2] 6 heart
ROCK_WORDS = ("bare", "boulder", "buttress", "pavement", "jointed", "scree")
WATER_WORDS = ("any", "dry", "river", "lake", "lake_shore", "coast")
RULE_MOOD_WORDS = ("any", "none", "corrupted", "enchanted", "hallowed", "blight_core")
FOCUS_WORDS = ("any", "ring", "grove", "spring")
CAMP_WORDS = ("any", "good", "neutral", "evil", "not_evil")
PROFANE_WORDS = ("any", "no", "yes")
PRIZE_WORDS = ("arms", "armour", "regalia", "relic", "staff", "coin", "jewels", "plate", "ore", "offerings", "hoard")
CLASS_FILL = {"battlefield": "fill_battlefield", "barrow": "fill_barrow", "tomb": "fill_tomb", "fortress": "fill_fortress",
              "mine": "fill_mine", "lair": "fill_lair", "den": "fill_den", "temple": "fill_temple", "shrine": "fill_shrine",
              "sanctum": "fill_sanctum", "tower": "fill_tower", "crossing": "fill_crossing", "wild": "fill_wild"}
HEART_FILL = {1: "fill_heart_corrupted", 2: "fill_heart_enchanted", 3: "fill_heart_hallowed"}   # 6.3a [r2]
HEART_EXCLUDED = (6, 7, 9, 12)   # 6.3a [r2]: C6, C7, N2, N5 are never hearts
ORIGIN_CLASS = {1: "tomb", 2: "mine", 3: "fortress", 4: "sanctum", 5: "lair"}   # T-11: the relic anchor's class
DUNGEON_ANCHORS = (2, 3, 4, 5, 6, 7, 8, 10, 12)   # 10.4 "prize needs a dungeon anchor"
CAMP_ANCHORS = (8, 9, 10, 12)
STRENGTH_ANCHORS = (1, 2, 5)
HAUNT_ANCHORS = (1, 2, 3, 8, 9, 11)
WOODLAND_KEYS = ("temperate_forest", "wet_woodland")
CORE_COLOUR = (60, 50, 40)
MOOD_COLOURS = {1: (130, 30, 150), 2: (40, 170, 150), 3: (230, 200, 90)}
# 18 [r2]: glyph, fill and outline by temper
TEMPER_GLYPH = {1: 34, 2: 36, 3: 37}
TEMPER_COLOURS = {1: (240, 110, 20), 2: (150, 190, 230), 3: (140, 230, 40)}
TEMPER_OUTLINE = {1: (0, 0, 0), 2: (0, 0, 0), 3: (255, 255, 255)}

# --- tunings (11.2, 11.3) ------------------------------------------------------------------------------------------------
_R64, _U, _M128 = (1, 64), (1, 100000), (1, 128)
MOODS_FIELDS = [("blight_core_permille_1", 0, 1000, 250), ("blight_core_permille_2", 0, 1000, 350),
                ("blight_core_permille_3", 0, 1000, 450), ("relic_rest_radius",) + _R64 + (4,),
                ("restless_radius",) + _R64 + (3,), ("fae_wood_years", 1, 12000, 400), ("fae_wood_cells", 1, 100000, 64),
                ("fae_town_years", 1, 12000, 100), ("fae_town_base",) + _R64 + (4,), ("fae_town_unit",) + _U + (50,),
                ("fae_town_max",) + _M128 + (16,), ("fae_refuge", 0, 1, 1), ("tower_radius",) + _R64 + (5,),
                ("relic_fair_radius",) + _R64 + (3,), ("focus_cells", 1, 100000, 400), ("focus_max", 0, 16, 4),
                ("focus_gap_cells", 0, 256, 12), ("focus_radius", 1, 16, 2), ("grove_timber_min", 0, 255, 180),
                ("ring_rise_mm", 0, 100000, 1500), ("shrine_radius",) + _R64 + (6,), ("temple_years", 1, 12000, 300),
                ("temple_base",) + _R64 + (4,), ("temple_unit",) + _U + (100,), ("temple_max",) + _M128 + (12,),
                ("bless_radius",) + _R64 + (6,),
                # [r2]
                ("dark_temple_years", 1, 12000, 300), ("profane_radius",) + _R64 + (5,), ("curse_radius",) + _R64 + (6,),
                ("court_radius",) + _R64 + (4,), ("corrupt_floor", 0, 64, 3)]
MOODS_NAMES = tuple(f[0] for f in MOODS_FIELDS)
_FILLS = (("battlefield", 150), ("barrow", 300), ("tomb", 600), ("fortress", 500), ("mine", 900), ("lair", 850),   # [r2]
          ("den", 1000), ("temple", 600), ("shrine", 300), ("sanctum", 600), ("tower", 700), ("crossing", 300),
          ("wild", 60))
CREATURES_FIELDS = ([("patch_cells", 8, 128, 32), ("town_clear_cells", 0, 256, 16), ("kind_gap_cells", 0, 1024, 24)] +
                    [("fill_" + n, 0, 1000, v) for n, v in _FILLS] +
                    [("successor_permille", 0, 1000, 600), ("prize_fit_permille", 1000, 10000, 3000),
                     ("new_kind_permille", 1000, 10000, 2000), ("river_class_min", 1, 15, 3),
                     ("lake_cells_min", 1, 1000000, 64), ("bridge_river_class", 1, 15, 4), ("floor_places", 0, 1000, 12),
                     ("floor_kinds", 0, 64, 6), ("floor_gentle", 0, 64, 1),
                     # [r2]
                     ("fill_heart_corrupted", 0, 1000, 700), ("fill_heart_enchanted", 0, 1000, 650),
                     ("fill_heart_hallowed", 0, 1000, 700), ("friendly_min", 0, 64, 1), ("friendly_max", 0, 64, 2)])
CREATURES_NAMES = tuple(f[0] for f in CREATURES_FIELDS)
MOODS_META_EXTRA = ("foci_short", "bless_unplaced", "curse_unplaced", "court_unplaced", "corrupt_floor_added",
                    "corrupt_floor_short")   # 13.3 [r2]
CREATURES_META_EXTRA = ("floor_added", "floor_short_places", "floor_short_kinds", "floor_short_gentle", "friendly_short")


def moods_meta_keys():
    return tuple("moods." + n for n in sorted(MOODS_NAMES + MOODS_META_EXTRA))


def creatures_meta_keys():
    return tuple("creatures." + n for n in sorted(CREATURES_NAMES + CREATURES_META_EXTRA))


def shipped_moods():
    return {f[0]: f[3] for f in MOODS_FIELDS}


def shipped_creatures():
    return {f[0]: f[3] for f in CREATURES_FIELDS}


class Fatal(Exception):
    pass


def fatal(msg):
    raise Fatal(msg)


def tuning_messages(fields, t):
    out = []
    for n, lo, hi, _v in fields:
        if n not in t:
            out.append("%s is missing" % n)
        elif not (lo <= t[n] <= hi):
            out.append("%s %d is outside [%d, %d]" % (n, t[n], lo, hi))
    return out


def moods_radii(t):
    """11.2 the data check `moods_radii`."""
    out = []
    if t["fae_town_base"] > t["fae_town_max"]:
        out.append("fae_town_base %d is above fae_town_max %d" % (t["fae_town_base"], t["fae_town_max"]))
    if t["temple_base"] > t["temple_max"]:
        out.append("temple_base %d is above temple_max %d" % (t["temple_base"], t["temple_max"]))
    if t["blight_core_permille_1"] > t["blight_core_permille_2"]:
        out.append("blight_core_permille_1 %d is above blight_core_permille_2 %d" % (t["blight_core_permille_1"], t["blight_core_permille_2"]))
    if t["blight_core_permille_2"] > t["blight_core_permille_3"]:
        out.append("blight_core_permille_2 %d is above blight_core_permille_3 %d" % (t["blight_core_permille_2"], t["blight_core_permille_3"]))
    return out


def creatures_friendly(t):
    """11.3 [r2] the data check `creatures_friendly`."""
    if t["friendly_min"] > t["friendly_max"]:
        return ["friendly_min %d is above friendly_max %d" % (t["friendly_min"], t["friendly_max"])]
    return []


def read_derive(root, ident, names, defaults):
    p = os.path.join(root, "derive", ident + ".toml")
    if not os.path.exists(p):
        return dict(defaults)
    with open(p, "rb") as f:
        d = tomllib.load(f)["derive"][ident]
    return {n: int(d[n]) for n in names if n in d} | {n: defaults[n] for n in names if n not in d}


def _is_r2_file(root, ident, marker):
    p = os.path.join(root, "derive", ident + ".toml")
    if not os.path.exists(p):
        return False
    with open(p, "rb") as f:
        return marker in tomllib.load(f)["derive"][ident]


def tunings_of(name, data_root=None):
    """(moods, creatures) tunings of a name: shipped, small (the fixture of 23.4) or a data root directory. `shipped`
    reads game/data once its files are r2 (they hold `corrupt_floor` and `friendly_max`; the calibration of 21 may move
    the values marked there), else the spec's tables 11.2 and 11.3 (T-22: before integration game/data is r1)."""
    if name == "small":
        name = DATA_DIR
    if name == "shipped":
        g = os.path.join(REPO, "game", "data")
        mt = read_derive(g, "moods", MOODS_NAMES, shipped_moods()) if _is_r2_file(g, "moods", "corrupt_floor") else shipped_moods()
        ct = (read_derive(g, "creatures", CREATURES_NAMES, shipped_creatures()) if _is_r2_file(g, "creatures", "friendly_max")
              else shipped_creatures())
        return mt, ct
    return read_derive(name, "moods", MOODS_NAMES, shipped_moods()), read_derive(name, "creatures", CREATURES_NAMES, shipped_creatures())


# --- 9 to 11: the data kind `creature` ------------------------------------------------------------------------------------
# The shipped roster of 11.1 as of r2 (11.1a applied), transcribed: (key, name, nature, temper, might, gmin, gmax,
# world_max, quest, rules). Each rule: dict(anchor=..., weight=..., filters...). Plurals and nouns are the engineer's
# (T-4) except where 11.1a gives them; when game/data holds the r2 roster the reference reads it instead.
WOOD = ["temperate_forest", "wet_woodland"]
FEN = ["fen", "marsh"]


def _r(anchor, weight, **kw):
    d = dict(anchor=anchor, weight=weight)
    d.update(kw)
    return d


DARK_SOURCES = ["dark_sanctum", "dark_temple", "profane_shrine", "curse", "dark_court"]
ROSTER = [
    ("barrow_wight", "Barrow wight", "undead", "hostile", 600, 1, 3, 5, "none",
     [_r("barrow", 600, strength_min=400), _r("tomb", 150)]),
    ("ghoul", "Ghoul", "monster", "hostile", 400, 3, 8, 6, "none",
     [_r("battlefield", 500, strength_min=1000), _r("fortress", 300), _r("barrow", 200)]),
    ("carrion_crow", "Great carrion crow", "beast", "wary", 80, 6, 20, 0, "none",
     [_r("battlefield", 800, strength_min=200), _r("fortress", 100)]),
    ("walking_thorn", "Walking thorn", "warped", "hostile", 900, 1, 4, 0, "none",
     [_r("wild", 600, mood="corrupted", biomes=WOOD + ["heath"], min_cells=8), _r("sanctum", 200, camp="evil"),
      _r("heart", 700, mood="corrupted", biomes=WOOD + ["heath"])]),
    ("blight_hound", "Blight hound", "warped", "hostile", 500, 3, 6, 0, "none",
     [_r("wild", 800, mood="blight_core", min_cells=8), _r("wild", 300, mood="corrupted", min_cells=16),
      _r("den", 400, mood="corrupted"), _r("lair", 200, mood="corrupted"), _r("heart", 800, mood="blight_core"),
      _r("heart", 300, mood="corrupted")]),
    ("tree_warden", "Tree warden", "spirit", "wary", 3000, 1, 1, 6, "none",
     [_r("heart", 500, mood="enchanted", focus="grove"), _r("heart", 400, mood="enchanted", focus="ring"),
      _r("wild", 200, biomes=WOOD, timber_min=200, min_cells=400)]),
    ("unicorn", "Unicorn", "fey", "friendly", 1500, 1, 1, 1, "cure",
     [_r("heart", 600, mood="enchanted", focus="grove"), _r("heart", 300, mood="hallowed", biomes=WOOD),
      _r("wild", 100, mood="enchanted", biomes=WOOD, min_cells=64)]),
    ("white_stag", "White stag", "fey", "friendly", 300, 1, 1, 1, "guide",
     [_r("wild", 200, mood="enchanted", min_cells=16), _r("wild", 100, biomes=WOOD, timber_min=200, min_cells=256),
      _r("heart", 300, mood="enchanted", focus="ring")]),
    ("firebird", "Firebird", "holy", "friendly", 1200, 1, 1, 1, "blessing",
     [_r("heart", 500, mood="hallowed", sources=["sacred_shrine", "old_temple"]), _r("shrine", 300, camp="good", profane="no"),
      _r("wild", 100, mood="hallowed", min_cells=4)]),
    ("spring_nymph", "Spring nymph", "fey", "friendly", 400, 1, 1, 1, "token",
     [_r("heart", 500, mood="enchanted", focus="spring"), _r("wild", 100, water="lake_shore", biomes=WOOD, min_cells=8)]),
    ("wisp", "Wisp", "spirit", "wary", 50, 2, 6, 0, "none",
     [_r("wild", 500, biomes=FEN, min_cells=64), _r("heart", 500, mood="enchanted", focus="spring"),
      _r("crossing", 200, biomes=FEN)]),
    ("hydra", "Hydra", "monster", "hostile", 4000, 1, 1, 2, "none",
     [_r("wild", 300, biomes=FEN, min_cells=512), _r("lair", 400, biomes=FEN)]),
    ("fen_hag", "Fen hag", "monster", "hostile", 1200, 1, 3, 0, "none",
     [_r("wild", 400, biomes=["fen", "marsh", "wet_woodland"], min_cells=128),
      _r("sanctum", 200, biomes=["fen", "marsh", "wet_woodland"]), _r("fortress", 200, biomes=["fen", "marsh"])]),
    ("drowned_dead", "Drowned dead", "undead", "hostile", 500, 3, 8, 4, "none",
     [_r("crossing", 600), _r("battlefield", 200, biomes=["fen", "marsh"], strength_min=500)]),
    ("griffin", "Griffin", "beast", "wary", 1800, 1, 3, 0, "none",
     [_r("wild", 500, height_min=450, rock=["buttress", "bare", "jointed"], min_cells=32), _r("lair", 500, height_min=350)]),
    ("roc", "Roc", "beast", "hostile", 5000, 1, 1, 2, "none",
     [_r("wild", 400, height_min=650, min_cells=16), _r("lair", 300, height_min=550)]),
    ("basilisk", "Basilisk", "monster", "hostile", 2000, 1, 1, 0, "none",
     [_r("wild", 400, height_min=300, rock=["scree", "pavement", "bare"], min_cells=32), _r("mine", 300, strength_min=2)]),
    ("water_horse", "Water horse", "spirit", "hostile", 900, 1, 1, 0, "none",
     [_r("wild", 400, water="river", min_cells=8), _r("wild", 200, water="lake_shore", min_cells=8)]),
    ("lake_serpent", "Lake serpent", "monster", "hostile", 3500, 1, 1, 3, "none",
     [_r("wild", 600, water="lake", min_cells=128), _r("wild", 200, water="coast", min_cells=64)]),
    ("selkie", "Selkie", "fey", "wary", 300, 1, 4, 0, "none", [_r("wild", 500, water="coast", min_cells=32)]),
    ("bound_elemental", "Bound elemental", "construct", "hostile", 2500, 1, 1, 0, "none",
     [_r("tower", 700), _r("fortress", 300, prize=["staff"])]),
    ("animated_armour", "Animated armour", "construct", "hostile", 1000, 2, 6, 0, "none",
     [_r("fortress", 500, prize=["arms", "armour", "regalia"]), _r("tower", 300), _r("tomb", 300, prize=["arms", "armour"])]),
    ("misbegotten", "Misbegotten", "warped", "hostile", 700, 1, 4, 0, "none", [_r("tower", 400)]),
    ("gargoyle", "Gargoyle", "construct", "hostile", 1200, 2, 4, 0, "none",
     [_r("temple", 700), _r("sanctum", 300, camp="not_evil"), _r("shrine", 200, profane="yes")]),
    ("forsaken_warden", "Forsaken warden", "holy", "wary", 2500, 1, 1, 0, "none",
     [_r("temple", 500, camp="not_evil", prize=["relic", "offerings"]), _r("shrine", 400, camp="good", profane="no"),
      _r("heart", 600, mood="hallowed", sources=["sacred_shrine", "old_temple"])]),
    ("relic_thrall", "Relic thrall", "warped", "hostile", 800, 2, 6, 0, "none",
     [_r("relic", 1000), _r("heart", 800, mood="corrupted", sources=["cursed_relic"])]),
    ("deep_crawler", "Deep crawler", "monster", "hostile", 900, 2, 5, 0, "none", [_r("mine", 600)]),
    ("great_bat", "Great bat", "beast", "wary", 60, 4, 12, 0, "none",
     [_r("mine", 400), _r("lair", 200), _r("wild", 100, rock=["buttress", "jointed"], min_cells=64)]),
    ("shade", "Shade", "spirit", "hostile", 700, 1, 3, 0, "none",
     [_r("sanctum", 600, camp="evil"), _r("fortress", 200, mood="corrupted"), _r("wild", 100, mood="corrupted", min_cells=16),
      _r("heart", 600, mood="corrupted", sources=DARK_SOURCES), _r("heart", 300, mood="corrupted")]),
]
# 11.1a: the texts r2 gives (the others are the engineer's, read from game/data when present)
ROSTER_TEXTS = {"animated_armour": dict(plural="suits of animated armour"),
                "firebird": dict(noun="a firebird of the hallowed ground", plural="firebirds"),
                "spring_nymph": dict(noun="a nymph of the hidden spring", plural="spring nymphs")}


def roster_defs():
    """The transcribed r2 roster as definitions {key: dict}, the form read_creature_dir gives. Texts: game/data's where
    a file of the kind exists there, then 11.1a's, else a stand-in (T-4: the golden hashes kinds without texts)."""
    on_disk = read_creature_dir(os.path.join(REPO, "game", "data")) or {}
    out = {}
    for key, name, nature, temper, might, gmin, gmax, wmax, quest, rules in ROSTER:
        d = dict(name=name, plural=name.lower() + "s", noun="a " + name.lower(), nature=nature, temper=temper,
                 might=might, group_min=gmin, group_max=gmax, world_max=wmax, quest=quest, places=[dict(r) for r in rules])
        if key in on_disk:
            for f in ("name", "plural", "noun"):
                d[f] = on_disk[key][f]
        d.update(ROSTER_TEXTS.get(key, {}))
        out[key] = d
    return out


def read_creature_dir(root):
    """9: one file per kind, `[creature.<key>]`; None when the root has no `creatures/` directory (R-11: optional)."""
    d = os.path.join(root, "creatures")
    if not os.path.isdir(d):
        return None
    out = {}
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".toml"):
            continue
        with open(os.path.join(d, fn), "rb") as f:
            data = tomllib.load(f)
        for key, rec in data.get("creature", {}).items():
            out[key] = rec
    return out


def creature_defs(name, data_root=None):
    """The creature definitions of a tuning name or data root. `shipped` reads game/data once it holds the r2 roster
    (29 kinds, the two new files), else the transcribed r2 roster (T-22)."""
    if data_root:
        root = data_root
    elif name == "small":
        root = DATA_DIR
    elif name == "shipped":
        root = os.path.join(REPO, "game", "data")
    else:
        root = name
    d = read_creature_dir(root)
    if name == "shipped" and not data_root and (d is None or "firebird" not in d or "spring_nymph" not in d):
        return roster_defs()
    return d or {}


def resolve_rule(r, biome_code):
    """10.3: a rule record as stored (the creature_rule columns after kind and seq), defaults resolved."""
    anchor = ANCHORS.index(r["anchor"]) + 1
    bm = 0
    for b in r.get("biomes", []):
        bm |= 1 << biome_code[b]
    rm = 0
    for c in r.get("rock", []):
        rm |= 1 << (ROCK_WORDS.index(c) + 1)
    pm = 0
    for c in r.get("prize", []):
        pm |= 1 << (PRIZE_WORDS.index(c) + 1)
    water = r.get("water", "dry" if anchor == 13 else "any")
    sm = 0
    for k in r.get("sources", []):
        sm |= 1 << (SOURCE_KEYS.index(k) + 1)
    return dict(anchor=anchor, weight=int(r["weight"]), biomes=bm, height_min=int(r.get("height_min", -1000)),
                height_max=int(r.get("height_max", 5000)), rock=rm, timber_min=int(r.get("timber_min", 0)),
                water=WATER_WORDS.index(water), mood=RULE_MOOD_WORDS.index(r.get("mood", "any")),
                focus=FOCUS_WORDS.index(r.get("focus", "any")), camp=CAMP_WORDS.index(r.get("camp", "any")),
                profane=PROFANE_WORDS.index(r.get("profane", "any")), prize=pm,
                strength_min=int(r.get("strength_min", 0)), min_cells=int(r.get("min_cells", 64)), sources=sm)


RULE_COLUMNS = ("anchor", "weight", "biomes", "height_min", "height_max", "rock", "timber_min", "water", "mood", "focus",
                "camp", "profane", "prize", "strength_min", "min_cells", "sources")   # 13.1 [r2] sources last
FILTER_COLUMNS = RULE_COLUMNS[2:]


def creature_messages(defs, biome_code):
    """9 and 10.4: every message of the kind check `creature_values` and the rule checks, per kind as `<key>: <msg>`
    (T-5: the prefix and joining are the loader's; the bodies are the spec's)."""
    out = []
    for key in sorted(defs):
        d = defs[key]
        msgs = []
        if int(d["group_min"]) > int(d["group_max"]):
            msgs.append("group_min %d is above group_max %d" % (int(d["group_min"]), int(d["group_max"])))
        if "noun" in d and not d["noun"].startswith(("a ", "an ", "the ")):   # 9 [r2]
            msgs.append("noun must begin with a, an or the")
        quest = d.get("quest", "none")
        if quest != "none" and d.get("temper") != "friendly":
            msgs.append("quest needs temper friendly")
        if quest == "none" and d.get("temper") == "friendly":
            msgs.append("a friendly kind needs a quest")
        seen = {}
        for i, r in enumerate(d.get("places", [])):
            p = "places[%d]: " % i
            hmin, hmax = int(r.get("height_min", -1000)), int(r.get("height_max", 5000))
            if hmin > hmax:
                msgs.append(p + "height_min %d is above height_max %d" % (hmin, hmax))
            bad_biome = False
            for b in r.get("biomes", []):
                if b not in biome_code:
                    msgs.append(p + "biome %s is not a biome" % b)
                    bad_biome = True
                elif biome_code[b] > 62:
                    msgs.append(p + "biome %s has code %d above 62" % (b, biome_code[b]))
                    bad_biome = True
            a = ANCHORS.index(r["anchor"]) + 1
            if r.get("focus", "any") != "any" and r.get("mood", "any") != "enchanted":
                msgs.append(p + "focus needs mood enchanted")
            if r.get("prize") and a not in DUNGEON_ANCHORS:
                msgs.append(p + "prize needs a dungeon anchor")
            if r.get("camp", "any") != "any" and a not in CAMP_ANCHORS:
                msgs.append(p + "camp needs a temple, shrine, sanctum or relic anchor")
            if r.get("profane", "any") != "any" and a != 9:
                msgs.append(p + "profane needs a shrine anchor")
            if int(r.get("strength_min", 0)) > 0 and a not in STRENGTH_ANCHORS:
                msgs.append(p + "strength_min needs a battlefield, barrow or mine anchor")
            if "min_cells" in r and a != 13:
                msgs.append(p + "min_cells needs the wild anchor")
            bad_source = False
            if r.get("sources"):   # 10.4 [r2]
                if a != 15:
                    msgs.append(p + "sources needs the heart anchor")
                for k in r["sources"]:
                    if k not in SOURCE_KEYS:
                        msgs.append(p + "source %s is not a source" % k)
                        bad_source = True
            if not bad_biome and not bad_source:
                res = resolve_rule(r, biome_code)
                sig = (a,) + tuple(res[c] for c in FILTER_COLUMNS)
                if sig in seen:
                    msgs.append(p + "two rules of one anchor with the same filters")
                seen[sig] = i
        out += ["%s: %s" % (key, m) for m in msgs]
    return out


def kind_rows(defs, biome_code):
    """13.1: creature_kind ids 1 .. n in ascending byte order of key; creature_rule (kind, seq) with the resolved filters."""
    kinds, rules = [], []
    for i, key in enumerate(sorted(defs, key=lambda k: k.encode())):
        d = defs[key]
        kid = i + 1
        kinds.append((kid, key, d["name"], d["plural"], d["noun"], NATURES.index(d["nature"]) + 1,
                      TEMPERS.index(d["temper"]) + 1, int(d["might"]), int(d["group_min"]), int(d["group_max"]),
                      int(d.get("world_max", 0)), QUEST_WORDS.index(d.get("quest", "none"))))
        for s, r in enumerate(d["places"]):
            res = resolve_rule(r, biome_code)
            rules.append((kid, s + 1) + tuple(res[c] for c in RULE_COLUMNS))
    return kinds, rules


# ---------------------------------------------------------------------------------------------------------------------
# World input: a world file or a hand grid
# ---------------------------------------------------------------------------------------------------------------------

def height_mm(e):
    return 40 * e if e > 0 else 100 * e   # P1-07


class Event:
    __slots__ = ("id", "year", "kind", "region", "settlement", "parts", "values", "causes")

    def __init__(self, eid, year, kind, region, settlement):
        self.id, self.year, self.kind, self.region, self.settlement = eid, year, kind, region, settlement
        self.parts = []     # (seq, role name, entity type, entity id), ascending seq
        self.values = {}
        self.causes = []

    def role(self, name):
        for _s, r, _t, ent in self.parts:
            if r == name:
                return ent
        return 0

    def value(self, key):
        return self.values.get(key, 0)


class World:
    def __init__(self, n):
        self.N = n
        self.E = 0
        self.seed = 0
        self.stages = []
        self.meta = {}
        z = [0] * (n * n)
        self.layers = {k: list(z) for k in ("region", "biome", "water", "river", "lake", "elevation", "timber", "rock_district")}
        self.biome_key = {}      # code -> key
        self.rseed = {}          # region -> (x, y)
        self.race_key = {}       # race -> key
        self.civ_race = {}       # civ -> race
        self.control = []        # (region, from, to, civ, event) ascending (region, from)
        self.settlements = {}    # id -> dict(x, y, founder_civ, founded, founding_event, ruined, ruin_event)
        self.census = {}         # settlement -> [(year, owner)] ascending
        self.sites = {}          # id -> dict(kind, x, y, settlement, origin_year, origin_event, ended, ending_event, ending)
        self.dsites = {}         # id -> dict(kind, x, y, settlement, origin_year, origin_event)
        self.dungeons = {}       # site -> (origin, itype, inhabitant)
        self.prizes = []         # dict(id, site, kind, subkind, ref, source_event), ascending id
        self.artifacts = {}      # id -> dict(god, kind)
        self.akind_class = {}    # artifact kind -> class
        self.god_camp = {}
        self.faction_god = {}
        self.holdings = []       # dict(artifact, seq, from, to, state, x, y, event)
        self.events = {}
        self.kind_key = {}       # event kind -> key (lead ruling L-2: the capital-setting kinds)
        self.marks = []          # (id, kind, region, x, y, radius, year, event, strength)
        self.district_char = {}  # rock district id -> character
        self.rock_rise_mm, self.rock_height_mm = 6000, 500000
        self.roads = []          # dict(id, trace, ended, ending_event, cells)
        self.plans = {}          # settlement -> (anchor_x, anchor_y, cx, cy)
        self.monster_wake = {}   # monster kind -> wake
        self.stored = None       # dict of the four tables when they exist
        # [r2] names for the why text (14.3) and T26 (12a)
        self.region_name0 = {}   # region -> region.name
        self.region_names = {}   # region -> [(from_year, name)] ascending
        self.settlement_name = {}
        self.artifact_name = {}
        self.biome_name = {}     # code -> display name
        self.beast_plural = {}
        self.monster_noun = {}
        self.dungeon_sites = set()
        self.hooks_stored = None   # the four hooks tables when they exist
        self.site_region = {}

    def cell(self, x, y):
        return y * self.N + x


def _layer(conn, name):
    r = conn.execute("SELECT data FROM layer WHERE name = ?", (name,)).fetchone()
    return pw.decode_blob(bytes(r[0]))[4] if r else None


def load_world(path):
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s, a=(): conn.execute(s, a).fetchall()   # noqa: E731
        meta = dict(q("SELECT key, value FROM meta"))
        w = World(int(meta["param.map_size"]))
        w.meta = meta
        w.seed = int(meta["seed"])
        w.stages = meta.get("stages", "").split(",")
        for k in w.layers:
            v = _layer(conn, k)
            if v is not None:
                w.layers[k] = v
        tables = {r[0] for r in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        w.biome_key = dict(q("SELECT id, key FROM biome ORDER BY id"))
        for rid, sx, sy, nm in q("SELECT id, seed_x, seed_y, name FROM region ORDER BY id"):
            w.rseed[rid] = (sx, sy)
            w.region_name0[rid] = nm
        w.biome_name = dict(q("SELECT id, name FROM biome ORDER BY id"))
        if "history_end_year" in meta:
            w.E = int(meta["history_end_year"])
        elif "phase" in tables:
            r = q("SELECT MAX(end_year) FROM phase")[0][0]
            w.E = (r + 1) if r is not None else 0
        if "rock.rock_rise_mm" in meta:
            w.rock_rise_mm, w.rock_height_mm = int(meta["rock.rock_rise_mm"]), int(meta["rock.rock_height_mm"])
        if "race" in tables:
            w.race_key = dict(q("SELECT id, key FROM race"))
            w.civ_race = dict(q("SELECT id, race FROM civilization"))
            w.control = [tuple(r) for r in q("SELECT region, from_year, to_year, civ, event FROM region_control ORDER BY region, from_year")]
            for r in q("SELECT id, x, y, founder_civ, founded_year, founding_event, ruined_year, ruin_event FROM settlement ORDER BY id"):
                w.settlements[r[0]] = dict(zip(("x", "y", "founder_civ", "founded", "founding_event", "ruined", "ruin_event"), r[1:]))
            for sid, y, o in q("SELECT settlement, year, owner_civ FROM settlement_census ORDER BY settlement, year"):
                w.census.setdefault(sid, []).append((y, o))
            w.god_camp = dict(q("SELECT id, camp FROM god"))
            role = {(k, s): n for k, s, n in q("SELECT kind, seq, role FROM event_kind_role")}
            vkey = {(k, s): n for k, s, n in q("SELECT kind, seq, key FROM event_kind_value")}
            w.kind_key = dict(q("SELECT id, key FROM event_kind"))
            for eid, year, kind, reg, sett in q("SELECT id, year, kind, region, settlement FROM event ORDER BY id"):
                w.events[eid] = Event(eid, year, kind, reg, sett)
            for eid, seq, r, et, ent in q("SELECT event, seq, role, entity_type, entity_id FROM event_participant ORDER BY event, seq"):
                e = w.events[eid]
                e.parts.append((seq, role[(e.kind, r)], et, ent))
            for eid, seq, val in q("SELECT event, seq, value FROM event_value ORDER BY event, seq"):
                e = w.events[eid]
                e.values[vkey[(e.kind, seq)]] = val
            for eid, cause in q("SELECT event, cause FROM event_cause ORDER BY event, cause"):
                w.events[eid].causes.append(cause)
            for sid, nm in q("SELECT id, name FROM settlement"):
                w.settlement_name[sid] = nm
            if "region_name" in tables:
                for rg, fy, nm in q("SELECT region, from_year, name FROM region_name ORDER BY region, from_year"):
                    w.region_names.setdefault(rg, []).append((fy, nm))
        if "site" in tables:
            w.site_region.update(q("SELECT id, region FROM site"))
            for r in q("SELECT id, kind, x, y, settlement, origin_year, origin_event, ended_year, ending_event, ending FROM site ORDER BY id"):
                w.sites[r[0]] = dict(zip(("kind", "x", "y", "settlement", "origin_year", "origin_event", "ended", "ending_event", "ending"), r[1:]))
            w.monster_wake = dict(q("SELECT id, wake FROM monster_kind"))
            w.monster_noun = dict(q("SELECT id, noun FROM monster_kind"))
            if "beast" in tables:
                w.beast_plural = dict(q("SELECT id, plural FROM beast"))
        if "faction" in tables:
            w.faction_god = dict(q("SELECT id, god FROM faction"))
        if "artifact" in tables:
            for aid, god, kind, nm in q("SELECT id, god, kind, name FROM artifact ORDER BY id"):
                w.artifacts[aid] = dict(god=god, kind=kind)
                w.artifact_name[aid] = nm
            w.akind_class = dict(q("SELECT id, class FROM artifact_kind"))
            for r in q("SELECT artifact, seq, from_year, to_year, state, x, y, event FROM artifact_holding ORDER BY artifact, seq"):
                w.holdings.append(dict(zip(("artifact", "seq", "from", "to", "state", "x", "y", "event"), r)))
        if "derived_site" in tables:
            w.site_region.update(q("SELECT id, region FROM derived_site"))
            for r in q("SELECT id, kind, x, y, settlement, origin_year, origin_event FROM derived_site ORDER BY id"):
                w.dsites[r[0]] = dict(zip(("kind", "x", "y", "settlement", "origin_year", "origin_event"), r[1:]))
            for s, o, it, inh in q("SELECT site, origin, inhabitant_type, inhabitant FROM dungeon ORDER BY site"):
                w.dungeons[s] = (o, it, inh)
        if "dungeon_prize" in tables:
            for r in q("SELECT id, site, kind, subkind, ref, source_event FROM dungeon_prize ORDER BY id"):
                w.prizes.append(dict(zip(("id", "site", "kind", "subkind", "ref", "source_event"), r)))
        if "land_mark" in tables:
            w.marks = [tuple(r) for r in q("SELECT id, kind, region, x, y, radius, year, event, strength FROM land_mark ORDER BY id")]
        if "rock_district" in tables:
            w.district_char = dict(q("SELECT id, character FROM rock_district"))
        if "road" in tables:
            for rid, trace, ended, ee, pts, fs, ts in q("SELECT id, trace, ended_year, ending_event, points, from_settlement, to_settlement FROM road ORDER BY id"):
                w.roads.append(dict(id=rid, trace=trace, ended=ended, ending_event=ee, cells=r3.decode_points(bytes(pts), w.N),
                                    frm=fs, to=ts))
        if "site_plan" in tables:
            for oid, ax, ay, cx, cy in q("SELECT owner_id, anchor_x, anchor_y, cx, cy FROM site_plan WHERE owner_type = 4 ORDER BY id"):
                w.plans[oid] = (ax, ay, cx, cy)
        if "land_mood" in tables:
            w.stored = dict(
                land_mood=[tuple(r) for r in q("SELECT * FROM land_mood ORDER BY id")],
                creature_kind=[tuple(r) for r in q("SELECT * FROM creature_kind ORDER BY id")],
                creature_rule=[tuple(r) for r in q("SELECT * FROM creature_rule ORDER BY kind, seq")],
                creature_place=[tuple(r) for r in q("SELECT * FROM creature_place ORDER BY id")])
        if "quest_hook" in tables:
            w.hooks_stored = dict(
                quest_template=[tuple(r) for r in q("SELECT * FROM quest_template ORDER BY id")],
                quest_template_param=[tuple(r) for r in q("SELECT * FROM quest_template_param ORDER BY template, seq")],
                quest_hook=[tuple(r) for r in q("SELECT * FROM quest_hook ORDER BY id")],
                quest_hook_param=[tuple(r) for r in q("SELECT * FROM quest_hook_param ORDER BY hook, seq")])
        w.dungeon_sites = set(w.dungeons)
    finally:
        conn.close()
    return w


# ---------------------------------------------------------------------------------------------------------------------
# Per-cell arrays (2): woodland, h_m, rise, rock cells, water categories
# ---------------------------------------------------------------------------------------------------------------------

class Cells:
    def __init__(self, w, ct):
        n = w.N
        L = {k: np.array(v, dtype=np.int64).reshape(n, n) for k, v in w.layers.items()}
        self.n = n
        self.region, self.biome, self.water, self.river = L["region"], L["biome"], L["water"], L["river"]
        self.lake, self.timber, self.district = L["lake"], L["timber"], L["rock_district"]
        e = L["elevation"]
        hmm = np.where(e > 0, 40 * e, 100 * e)
        self.hmm = hmm
        self.hm = np.floor_divide(hmm, 1000)
        rise = np.zeros_like(hmm)
        d = np.abs(hmm[1:, :] - hmm[:-1, :])
        rise[1:, :] = np.maximum(rise[1:, :], d)
        rise[:-1, :] = np.maximum(rise[:-1, :], d)
        d = np.abs(hmm[:, 1:] - hmm[:, :-1])
        rise[:, 1:] = np.maximum(rise[:, 1:], d)
        rise[:, :-1] = np.maximum(rise[:, :-1], d)
        self.rise = rise
        land = (self.water == 0) | (self.water == 1)
        self.rockcell = land & ((rise >= w.rock_rise_mm) | (hmm >= w.rock_height_mm))
        ch = np.full((n, n), -1, dtype=np.int64)
        if w.district_char:
            lut = np.full(max(w.district_char) + 1, -1, dtype=np.int64)
            for k, v in w.district_char.items():
                lut[k] = v
            dd = np.clip(self.district, 0, len(lut) - 1)
            ch = np.where(self.rockcell, lut[dd], -1)
        self.rockch = ch
        wood_codes = [c for c, k in w.biome_key.items() if k in WOODLAND_KEYS]
        self.woodland = np.isin(self.biome, wood_codes)
        # lakes of at least lake_cells_min cells
        counts = np.bincount(self.lake.ravel()) if self.lake.max() > 0 else np.zeros(1, dtype=np.int64)
        big = counts >= ct["lake_cells_min"]
        big[0] = False
        self.lakebig = (self.water == 2) & big[self.lake]
        self.dry = self.water == 0
        self.riv = (self.water == 1) & (self.river >= ct["river_class_min"])
        self.shore = self.dry & self.neigh8(self.lakebig)
        self.coast = self.dry & self.neigh8(self.water == 3)

    def neigh8(self, m):
        out = np.zeros_like(m)
        n = self.n
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx == 0 and dy == 0:
                    continue
                ys0, ys1 = max(0, -dy), min(n, n - dy)
                xs0, xs1 = max(0, -dx), min(n, n - dx)
                out[ys0:ys1, xs0:xs1] |= m[ys0 + dy:ys1 + dy, xs0 + dx:xs1 + dx]
        return out


# ---------------------------------------------------------------------------------------------------------------------
# 4: land moods
# ---------------------------------------------------------------------------------------------------------------------

def isqrt(n):
    if n < 0:
        fatal("isqrt of a negative value")
    import math
    return math.isqrt(n)


def rad(base, unit, mx, s):
    return min(mx, base + isqrt(s // unit))


def draw(seed, name, w0, a, b, k):
    return nr.draw_named(seed, name, w0, a, b, k)


def chance(d, f):
    """2: chance(d, f) = (d mod 1000) < f (T-6: d the 64-bit draw)."""
    return d % 1000 < f


def weighted(d, w):
    return nr.weighted(d, w)


def is_evil_god(w, g):
    return g != 0 and w.god_camp.get(g) == 2


def is_evil_artifact(w, a):
    return is_evil_god(w, w.artifacts.get(a, {}).get("god", 0))


def is_faerie_civ(w, c):
    return c != 0 and w.race_key.get(w.civ_race.get(c, 0)) == "faerie"


def mark_source(w, m):
    """The source (P6-05 4.2) of a stored corrupted or refuge mark, from its event's kind (P6-05 10)."""
    e = w.events.get(m[7])
    k = e.kind if e is not None else 0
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


def m15_artifact(w, m):
    """The artifact of an M15 mark: the open state-4 holding with the mark's event and cell (P6-05 R-9), smallest id."""
    c = sorted({h["artifact"] for h in w.holdings if h["to"] is None and h["state"] == 4 and h["event"] == m[7]
                and (h["x"], h["y"]) == (m[3], m[4])})
    return c[0] if c else 0


def site_any(w, s):
    return w.sites.get(s) or w.dsites.get(s)


def span_of(w, s):
    end = s["ended"] if s.get("ended") is not None else w.E
    return max(1, end - s["origin_year"])


def open_holding(w, a):
    """The open holding of artifact a (to_year NULL), largest seq; T-7: the last holding when none is open."""
    hs = [h for h in w.holdings if h["artifact"] == a]
    op = [h for h in hs if h["to"] is None]
    if op:
        return op[-1]
    return hs[-1] if hs else None


def god_of_event(e):
    """4.5/5: an event's god: its `god` participant, else its `actor` (kinds 100 and 104 name the god `actor`; T-8)."""
    if e is None:
        return 0
    return e.role("god") or e.role("actor")


def temple_cult_god(w, s):
    e = w.events.get(s["origin_event"])
    f = e.role("faction") if e is not None else 0
    return w.faction_god.get(f, 0) if f else 0


CAPITAL_SETTERS = {"settlement_founded": "founder", "civ_seceded": "civilization", "capital_moved": "civilization"}


def capital_at(w, civ, year):
    """L-2: the capital of civ at year (the timeline's definition): the settlement of the last event, in id order, at or
    before year that sets civ's capital (settlement_founded by its founder, civ_seceded or capital_moved by its
    civilization, with a settlement); 0 none."""
    cap = 0
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.year > year:
            break
        role = CAPITAL_SETTERS.get(w.kind_key.get(e.kind))
        if role is None or not e.settlement or e.settlement <= 0:
            continue
        if any(r == role and et == 3 and ent == civ for _s, r, et, ent in e.parts):
            cap = e.settlement
    return cap


def cites(w, e, kind):
    """2 [r2]: event e cites kind k when some event_cause (e, y) has y of kind k."""
    if e is None:
        return False
    return any(w.events.get(c) is not None and w.events[c].kind == kind for c in e.causes)


def mood_intents(w, t, cells):
    """4.1 to 4.8: (rows, the six meta counters of 13.3). A row: (id, mood, source, parent, region, x, y, radius, core,
    ground, from_year, to_year, event, cause, strength)."""
    N = w.N
    out = []   # (key, row without id and parent)

    def lay(x, y):
        return w.layers["region"][y * N + x]

    def point(src, cause, k, x, y, radius, frm, to, event, strength, core=0):
        if not (0 <= x < N and 0 <= y < N):
            fatal("moods: source %d cause %d has no place" % (src, cause))
        if lay(x, y) == 0:   # 4.1, audit A1
            fatal("moods: source %d cause %d lies on open sea" % (src, cause))
        out.append([(src, cause, k), SOURCE_MOOD[src], src, lay(x, y), x, y, radius, core, 0, frm, to, event, cause, strength])

    def region_row(src, cause, region, frm, to, event, strength, ground):
        sx, sy = w.rseed[region]
        out.append([(src, cause, 0), SOURCE_MOOD[src], src, region, sx, sy, 0, 0, ground, frm, to, event, cause, strength])

    # C1 to C5, N3 from the land marks
    c5_cells = {}
    for m in w.marks:
        src = mark_source(w, m)
        mid, _kind, mreg, x, y, radius, year, ev, st = m
        if src == 11:
            if st not in (1, 2, 3):
                fatal("moods: md blight mark %d has a bad strength" % mid)
            core = max(1, radius * t["blight_core_permille_%d" % st] // 1000)
            point(1, mid, 0, x, y, radius, year, None, ev, st, core)
        elif src == 12:
            region_row(2, mid, mreg, year, None, ev, st, 0)
        elif src == 13:
            point(3, mid, 0, x, y, radius, year, None, ev, st)
        elif src == 14:
            point(4, mid, 0, x, y, radius, year, None, ev, st)
        elif src == 15:
            point(5, mid, 0, x, y, radius, year, None, ev, 0)
            a = m15_artifact(w, m)
            c5_cells.setdefault(a, set()).add((x, y))
        elif src == 9 and t["fae_refuge"] == 1:
            e = w.events.get(ev)
            s = w.settlements.get(e.settlement if e else 0)
            if s is not None and is_faerie_civ(w, s["founder_civ"]):
                point(10, mid, 0, x, y, radius, year, None, ev, st)
    # C6, N5: kind-1 prizes
    for p in w.prizes:
        if p["kind"] != 1:
            continue
        s = site_any(w, p["site"])
        a = p["ref"]
        h = open_holding(w, a)
        frm = h["from"] if h else 0
        if is_evil_artifact(w, a):
            if (s["x"], s["y"]) in c5_cells.get(a, set()):
                continue
            point(6, a, p["site"], s["x"], s["y"], t["relic_rest_radius"], frm, None, p["source_event"], 0)
        else:
            point(12, a, p["site"], s["x"], s["y"], t["relic_fair_radius"], frm, None, p["source_event"], 0)
    # C7
    for sid in sorted(w.dungeons):
        if w.dungeons[sid][1] == 5:
            s = site_any(w, sid)
            point(7, sid, 0, s["x"], s["y"], t["restless_radius"], s["origin_year"], None, s["origin_event"], 0)
    # N1 (4.2)
    n1 = []
    by_region = {}
    for row in w.control:
        if is_faerie_civ(w, row[3]):
            by_region.setdefault(row[0], []).append(row)
    wood_count = np.bincount(cells.region[cells.woodland].ravel(), minlength=max(w.rseed) + 1 if w.rseed else 1)
    for R in sorted(by_region):
        rows = by_region[R]
        yf, S, ystar, ev = 0, 0, None, 0
        for (_r, frm, to, _c, e) in rows:
            yrs = max(0, (to if to is not None else w.E) - frm)
            if ystar is None and S < t["fae_wood_years"] <= S + yrs:
                ystar, ev = frm + (t["fae_wood_years"] - S), e
            S += yrs
        yf = S
        if yf >= t["fae_wood_years"] and int(wood_count[R]) >= t["fae_wood_cells"]:
            region_row(8, R, R, ystar, None, ev, min(yf, 1000000), 1)
            n1.append((R, ystar, ev))
    # N2 (4.3)
    for sid in sorted(w.settlements):
        s = w.settlements[sid]
        if not is_faerie_civ(w, s["founder_civ"]):
            continue
        span = (s["ruined"] if s["ruined"] is not None else w.E) - s["founded"]
        if span < t["fae_town_years"]:
            continue
        ends = [s["ruined"]] if s["ruined"] is not None else []
        for (y, o) in w.census.get(sid, []):
            if y > s["founded"] and not is_faerie_civ(w, o):
                ends.append(y)
                break
        to = min(ends) if ends else None
        frm = s["founded"] + t["fae_town_years"]
        if to is not None and to <= frm:
            continue   # T-9: the mood never held (LD2 needs to_year > from_year)
        point(9, sid, 0, s["x"], s["y"], rad(t["fae_town_base"], t["fae_town_unit"], t["fae_town_max"], span), frm, to,
              s["founding_event"], span)
    # N4, H1, H2
    for sid in sorted(w.sites):
        s = w.sites[sid]
        if s["kind"] == 4:
            point(11, sid, 0, s["x"], s["y"], t["tower_radius"], s["origin_year"], None, s["origin_event"], span_of(w, s))
        elif s["kind"] == 5:
            e = w.events.get(s["origin_event"])
            if e is not None and e.kind == 104 and e.value("profane") == 0 and w.god_camp.get(god_of_event(e)) == 0:
                point(16, sid, 0, s["x"], s["y"], t["shrine_radius"], s["origin_year"], None, s["origin_event"], 0)
        elif s["kind"] == 6:
            sp = span_of(w, s)
            if sp < t["temple_years"] or is_evil_god(w, temple_cult_god(w, s)):
                continue
            frm = s["origin_year"] + t["temple_years"]
            to = s["ended"] if (s["ended"] is not None and s["ending"] == 8) else None
            if to is not None and to <= frm:
                continue   # T-9
            point(17, sid, 0, s["x"], s["y"], rad(t["temple_base"], t["temple_unit"], t["temple_max"], sp), frm, to,
                  s["origin_event"], sp)
    # H3 and [r2] C13 (4.5, L-2, L-8): the place of a divine act
    def divine_place(e):
        sid = e.settlement if e.settlement and e.settlement > 0 else 0
        if not sid:
            for _s, r, _t, ent in e.parts:
                if r == "settlement":
                    sid = ent
                    break
        if not sid:
            # (c) the named realm's capital at the event's year, when it stood then (the civilization participant that
            # is not the actor, the first by seq)
            civ = next((ent for _s, _r, et, ent in e.parts if et == 3), 0)
            cap = capital_at(w, civ, e.year) if civ else 0
            c = w.settlements.get(cap)
            if c is not None and c["founded"] <= e.year and not (c["ruined"] is not None and c["ruined"] < e.year):
                sid = cap
        return w.settlements.get(sid)

    unplaced = 0
    curse_unplaced = 0
    court_unplaced = 0
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind == 100 and not is_evil_god(w, god_of_event(e)):
            s = divine_place(e)
            if s is None:
                unplaced += 1
                continue
            point(18, eid, 0, s["x"], s["y"], t["bless_radius"], e.year, None, eid, 0)
        elif e.kind == 101 and is_evil_god(w, god_of_event(e)):   # [r2] C13
            s = divine_place(e)
            if s is None:
                curse_unplaced += 1
                continue
            point(24, eid, 0, s["x"], s["y"], t["curse_radius"], e.year, None, eid, 0)
        elif e.kind == 117 and e.value("deed") >= 1:   # [r2] C14
            civ = e.role("civilization")
            cap = capital_at(w, civ, e.year) if civ else 0
            c = w.settlements.get(cap)
            if c is None or not (c["founded"] <= e.year and not (c["ruined"] is not None and c["ruined"] < e.year)):
                court_unplaced += 1
                continue
            point(25, eid, 0, c["x"], c["y"], t["court_radius"], e.year, None, eid, 0)
    # [r2] C8, C9, C10 from the land marks
    used_marks = set()
    for m in w.marks:
        mid, mkind, _mreg, x, y, radius, year, ev, st = m
        e = w.events.get(ev)
        ek = e.kind if e is not None else 0
        if mkind == 4 and ek == 25 and cites(w, e, 117):
            point(19, mid, 0, x, y, radius, year, None, ev, st)
            used_marks.add(mid)
        elif mkind == 1 and cites(w, e, 118):
            point(20, mid, 0, x, y, radius, year, None, ev, st)
            used_marks.add(mid)
        elif mkind == 6 and ek == 49:
            point(21, mid, 0, x, y, radius, year, None, ev, st)
    # [r2] C11, C12 from the sites
    for sid in sorted(w.sites):
        s = w.sites[sid]
        if s["kind"] == 6:
            sp = span_of(w, s)
            if sp < t["dark_temple_years"] or not is_evil_god(w, temple_cult_god(w, s)):
                continue
            frm = s["origin_year"] + t["dark_temple_years"]
            to = s["ended"] if (s["ended"] is not None and s["ending"] == 8) else None
            if to is not None and to <= frm:
                continue   # T-9
            point(22, sid, 0, s["x"], s["y"], rad(t["temple_base"], t["temple_unit"], t["temple_max"], sp), frm, to,
                  s["origin_event"], sp)
        elif s["kind"] == 5:
            e = w.events.get(s["origin_event"])
            if e is None:
                continue
            if (e.kind == 104 and e.value("profane") == 1) or w.god_camp.get(god_of_event(e)) == 2:
                point(23, sid, 0, s["x"], s["y"], t["profane_radius"], s["origin_year"], None, s["origin_event"], 0)
    # F1 to F3 (4.4)
    short = 0
    if n1:
        W_all = cells.woodland & (cells.water == 0)
        ring_ok = cells.rise <= t["ring_rise_mm"]
        grove_ok = cells.timber >= t["grove_timber_min"]
        spring_ok = cells.neigh8((cells.water == 1) | (cells.water == 2))
        for R, ystar, ev in n1:
            Wm = W_all & (cells.region == R)
            idx = np.flatnonzero(Wm.ravel())
            nW = len(idx)
            lists = [idx[ring_ok.ravel()[idx]], idx[grove_ok.ravel()[idx]], idx[spring_ok.ravel()[idx]]]
            n = min(t["focus_max"], 1 + nW // t["focus_cells"])
            got = []
            for j in range(n):
                wanted = j % 3
                picked = None
                for dk in range(3):
                    kk = (wanted + dk) % 3
                    cand = [int(c) for c in lists[kk]
                            if all(max(abs(int(c) % N - g % N), abs(int(c) // N - g // N)) > t["focus_gap_cells"] for g in got)]
                    if cand:
                        i = weighted(draw(w.seed, K_F, 1, R, j, 0), [1] * len(cand))
                        picked = (kk, cand[i])
                        break
                if picked is None:
                    short += n - j
                    break
                kk, c = picked
                got.append(c)
                point(13 + kk, R, j, c % N, c // N, t["focus_radius"], ystar, None, ev, 0)
    # [r2] 4.8 the corrupted floor (C15)
    K = sum(1 for r in out if r[1] == 1 and r[9] <= w.E and (r[10] is None or w.E < r[10]))
    added = 0
    if K < t["corrupt_floor"]:
        pool = []
        for m in w.marks:
            mid, mkind, _mreg, _x, _y, _rad, _year, ev, st = m
            if mid in used_marks:
                continue
            e = w.events.get(ev)
            ek = e.kind if e is not None else 0
            cls = 0 if mkind == 4 else 1 if (mkind == 6 and ek == 48) else 2 if mkind == 1 else None
            if cls is not None:
                pool.append(((cls, -st, mid), m))
        pool.sort(key=lambda p: p[0])
        for _key, m in pool:
            if K >= t["corrupt_floor"]:
                break
            mid, _k, _mreg, x, y, radius, year, ev, st = m
            point(26, mid, 0, x, y, radius, year, None, ev, st)
            added += 1
            K += 1
    floor_short = max(0, t["corrupt_floor"] - K)
    # 4.6 order and ids
    out.sort(key=lambda r: r[0])
    for a, b in zip(out, out[1:]):
        if a[0] == b[0]:
            fatal("moods: duplicate source %d cause %d" % (a[0][0], a[0][1]))
    rows = []
    n1_id = {}
    for i, r in enumerate(out):
        rid = i + 1
        src = r[2]
        parent = 0
        if src == 8:
            n1_id[r[12]] = rid
        if 13 <= src <= 15:
            parent = n1_id[r[12]]
        rows.append((rid, r[1], src, parent) + tuple(r[3:]))
    extra = dict(foci_short=short, bless_unplaced=unplaced, curse_unplaced=curse_unplaced, court_unplaced=court_unplaced,
                 corrupt_floor_added=added, corrupt_floor_short=floor_short)
    return rows, extra


# 4.7: cover
def mood_covers(row, x, y, region_layer, woodland, n):
    """region_layer and woodland: flat sequences of length n * n."""
    if not (0 <= x < n and 0 <= y < n):
        return False
    if row[7] == 0:
        i = y * n + x
        return region_layer[i] == row[4] and (row[9] == 0 or bool(woodland[i]))
    dx, dy = x - row[5], y - row[6]
    return dx * dx + dy * dy <= row[7] * row[7]


def mood_core_covers(row, x, y):
    dx, dy = x - row[5], y - row[6]
    return row[8] > 0 and dx * dx + dy * dy <= row[8] * row[8]


def holds(row, year):
    return row[10] <= year and (row[11] is None or year < row[11])


def row_mask(row, cells, core=False):
    n = cells.n
    m = np.zeros((n, n), dtype=bool)
    r = row[8] if core else row[7]
    if not core and r == 0:
        m = cells.region == row[4]
        if row[9] == 1:
            m = m & cells.woodland
        return m
    x0, x1 = max(0, row[5] - r), min(n - 1, row[5] + r)
    y0, y1 = max(0, row[6] - r), min(n - 1, row[6] + r)
    if x0 > x1 or y0 > y1:
        return m
    ys, xs = np.mgrid[y0:y1 + 1, x0:x1 + 1]
    m[y0:y1 + 1, x0:x1 + 1] = (xs - row[5]) ** 2 + (ys - row[6]) ** 2 <= r * r
    return m


class MoodField:
    """Masks at year Y: per mood, any, cores, foci by source; and the smallest covering id per mood and per focus source."""

    def __init__(self, rows, cells, year):
        n = cells.n
        self.rows = rows
        self.by_mood = {m: np.zeros((n, n), dtype=bool) for m in (1, 2, 3)}
        self.core = np.zeros((n, n), dtype=bool)
        self.focus = {s: np.zeros((n, n), dtype=bool) for s in (13, 14, 15)}
        big = np.iinfo(np.int64).max
        self.first = {m: np.full((n, n), big, dtype=np.int64) for m in (1, 2, 3)}
        self.first_core = np.full((n, n), big, dtype=np.int64)
        self.first_focus = {s: np.full((n, n), big, dtype=np.int64) for s in (13, 14, 15)}
        for row in reversed(rows):   # descending id, so the smallest id wins
            if not holds(row, year):
                continue
            m = row_mask(row, cells)
            self.by_mood[row[1]] |= m
            self.first[row[1]][m] = row[0]
            if row[2] in (13, 14, 15):
                self.focus[row[2]] |= m
                self.first_focus[row[2]][m] = row[0]
            if row[2] == 1:
                cm = row_mask(row, cells, core=True)
                self.core |= cm
                self.first_core[cm] = row[0]
        self.any = self.by_mood[1] | self.by_mood[2] | self.by_mood[3]


# ---------------------------------------------------------------------------------------------------------------------
# 5 to 7: creatures
# ---------------------------------------------------------------------------------------------------------------------

def rule_dict(r):
    return dict(zip(("kind", "seq") + RULE_COLUMNS, r))


def cell_mask(rule, cells, mf):
    """10.3: the cell filters of a rule as a whole-map mask."""
    m = np.ones((cells.n, cells.n), dtype=bool)
    if rule["biomes"]:
        codes = [b for b in range(1, 63) if rule["biomes"] >> b & 1]
        m &= np.isin(cells.biome, codes)
    m &= (cells.hm >= rule["height_min"]) & (cells.hm <= rule["height_max"])
    if rule["rock"]:
        chars = [c for c in range(6) if rule["rock"] >> (c + 1) & 1]
        m &= np.isin(cells.rockch, chars)
    if rule["timber_min"]:
        m &= cells.timber >= rule["timber_min"]
    wv = rule["water"]
    if wv == 1:
        m &= cells.dry
    elif wv == 2:
        m &= cells.riv
    elif wv == 3:
        m &= cells.lakebig
    elif wv == 4:
        m &= cells.shore
    elif wv == 5:
        m &= cells.coast
    mv = rule["mood"]
    if mv == 1:
        m &= ~mf.any
    elif mv in (2, 3, 4):
        m &= mf.by_mood[mv - 1]
    elif mv == 5:
        m &= mf.core
    if rule["focus"]:
        m &= mf.focus[12 + rule["focus"]]
    return m


class Ctx:
    def __init__(self, w, mt, ct, defs):
        self.w, self.mt, self.ct = w, mt, ct
        biome_code = {k: c for c, k in w.biome_key.items()}
        self.kinds, self.rules = kind_rows(defs, biome_code)
        self.kind = {k[0]: k for k in self.kinds}
        self.rules_of = {}
        for r in self.rules:
            self.rules_of.setdefault(r[0], []).append(rule_dict(r))
        self.cells = Cells(w, ct)
        self.moods, self.mood_extra = mood_intents(w, mt, self.cells)
        self.foci_short, self.bless_unplaced = self.mood_extra["foci_short"], self.mood_extra["bless_unplaced"]
        self.mf = MoodField(self.moods, self.cells, w.E)
        self._masks = {}
        # 6.7: a place's region is >= 1 "by the clear and water rules"; a `water = "any"` rule would reach the sea, so
        # a cell of region 0 is never usable (integration: engine reading E-5, the reference aligned).
        self.clear = self.clear_mask() & (np.array(w.layers["region"], dtype=np.int64).reshape(w.N, w.N) > 0)

    def mask(self, rule):
        key = (rule["kind"], rule["seq"])
        if key not in self._masks:
            self._masks[key] = cell_mask(rule, self.cells, self.mf)
        return self._masks[key]

    def clear_mask(self):
        """2: a cell is clear when cheb >= town_clear_cells from every standing settlement and its plan centre cell."""
        w, n, tc = self.w, self.w.N, self.ct["town_clear_cells"]
        blocked = np.zeros((n, n), dtype=bool)
        if tc <= 0:
            return ~blocked
        pts = []
        for sid, s in w.settlements.items():
            if s["ruined"] is not None:
                continue
            pts.append((s["x"], s["y"]))
            if sid in w.plans:
                ax, ay, cx, cy = w.plans[sid]
                pts.append((ax + cx // 16, ay + cy // 16))
        r = tc - 1
        for x, y in pts:
            x0, x1, y0, y1 = max(0, x - r), min(n - 1, x + r), max(0, y - r), min(n - 1, y + r)
            if x0 <= x1 and y0 <= y1:
                blocked[y0:y1 + 1, x0:x1 + 1] = True
        return ~blocked


def h_of(w, sid):
    """5: h(s) for a history site; T-10 for a derived site: its settlement's ruin event when ruined, else its origin."""
    s = w.sites.get(sid)
    if s is not None:
        if s["ended"] is not None:
            return s["ending_event"]
        st = w.settlements.get(s["settlement"]) if s["settlement"] else None
        if st is not None and st["ruined"] is not None:
            return st["ruin_event"]
        return s["origin_event"]
    s = w.dsites[sid]
    st = w.settlements.get(s["settlement"]) if s["settlement"] else None
    if st is not None and st["ruined"] is not None:
        return st["ruin_event"]
    return s["origin_event"]


def settlement_ruined_or_none(w, s):
    sid = s.get("settlement", 0)
    if not sid:
        return True
    st = w.settlements.get(sid)
    return st is not None and st["ruined"] is not None


def battle_dead(w, eid):
    e = w.events.get(eid)
    return (e.value("winner_dead") + e.value("loser_dead")) if e is not None else 0


def mine_depth_at(w, sid, year):
    d = 0
    for e in w.events.values():
        if e.kind == 93 and e.year <= year and e.role("site") == sid:
            d = max(d, e.value("depth"))
    return d


def prize_mask(w, sid):
    m = 0
    for p in w.prizes:
        if p["site"] != sid:
            continue
        if p["kind"] == 1:
            c = w.akind_class.get(w.artifacts.get(p["ref"], {}).get("kind", 0), 0)
        elif p["kind"] == 3:
            c = p["subkind"]
        elif p["kind"] == 4:
            c = p["subkind"] + 5
        elif p["kind"] == 2:
            c = 11
        else:
            continue
        m |= 1 << c
    return m


def tower_empty(w, sid):
    last = None
    for eid in sorted(w.events):
        e = w.events[eid]
        if e.kind in (109, 110) and e.role("site") == sid:
            last = e.kind
    return last == 110


class Anchor:
    """One anchor of an instance: number, class, event, strength, god, ref."""
    __slots__ = ("a", "cls", "event", "strength", "god", "ref", "profane", "source")

    def __init__(self, a, cls, event, strength=0, god=0, ref=0, profane=None, source=0):
        self.a, self.cls, self.event, self.strength, self.god, self.ref, self.profane = a, cls, event, strength, god, ref, profane
        self.source = source   # [r2] a heart's mood source (10.2 `sources`)


def site_anchors(w, sid):
    """5: the anchors 1 to 12 a site matches (before the clear-cell and role tests)."""
    out = []
    hs = w.sites.get(sid)
    ds = w.dsites.get(sid)
    s = hs or ds
    dg = w.dungeons.get(sid)
    ok_settle = settlement_ruined_or_none(w, s)
    if ds is not None:
        k = ds["kind"]
        if k == 11:
            out.append(Anchor(1, "battlefield", ds["origin_event"], battle_dead(w, ds["origin_event"])))
        elif k == 12:
            out.append(Anchor(2, "tomb" if dg else "barrow", ds["origin_event"], battle_dead(w, ds["origin_event"])))
        elif k == 13:
            out.append(Anchor(3, "tomb", ds["origin_event"]))
        elif k == 16:
            out.append(Anchor(7, "den", ds["origin_event"]))
    if dg is not None and dg[0] == 3 and ok_settle:
        out.append(Anchor(4, "fortress", h_of(w, sid)))
    if hs is not None:
        if dg is not None and dg[0] == 2 and ok_settle and (hs["ended"] is not None or hs["settlement"] == 0 or ok_settle):
            out.append(Anchor(5, "mine", h_of(w, sid), mine_depth_at(w, sid, w.E)))
        if hs["kind"] == 1 and dg is not None and dg[0] == 5 and ok_settle:
            out.append(Anchor(6, "lair", h_of(w, sid)))
        if hs["kind"] == 6 and hs["ended"] is not None and ok_settle:
            out.append(Anchor(8, "sanctum" if dg else "temple", h_of(w, sid), god=temple_cult_god(w, hs)))
        if hs["kind"] == 5:
            e = w.events.get(hs["origin_event"])
            out.append(Anchor(9, "shrine", hs["origin_event"], god=god_of_event(e), profane=e.value("profane") if e else 0))
        if hs["kind"] == 7 and dg is not None and ok_settle:
            out.append(Anchor(10, "sanctum", h_of(w, sid), god=god_of_event(w.events.get(hs["origin_event"]))))
        if hs["kind"] == 4 and (hs["ended"] is not None or tower_empty(w, sid)):
            out.append(Anchor(11, "tower", h_of(w, sid)))
    if dg is not None and ok_settle:
        evil = sorted(p["ref"] for p in w.prizes if p["site"] == sid and p["kind"] == 1 and is_evil_artifact(w, p["ref"]))
        if evil:
            a = evil[0]
            ev = [p["source_event"] for p in w.prizes if p["site"] == sid and p["kind"] == 1 and p["ref"] == a][0]
            out.append(Anchor(12, ORIGIN_CLASS.get(dg[0], "fortress"), ev, god=w.artifacts[a]["god"], ref=a))
    return out


def camp_ok(w, want, god):
    if want == 0:
        return True
    camp = w.god_camp.get(god) if god else None
    if want == 1:
        return camp == 0
    if want == 2:
        return camp == 1
    if want == 3:
        return camp == 2
    return camp in (0, 1, None)


def rule_matches(ctx, rule, anc, i, pmask):
    """6.1: anchor, cell filters at cell i, camp, profane, prize and strength."""
    if rule["anchor"] != anc.a:
        return None
    if not ctx.mask(rule).ravel()[i]:
        return None
    if not camp_ok(ctx.w, rule["camp"], anc.god):
        return None
    if rule["profane"]:
        pv = anc.profane if anc.profane is not None else 0
        if (rule["profane"] == 1) != (pv == 0):
            return None
    prize_hit = False
    if rule["prize"]:
        if not (rule["prize"] & pmask):
            return None
        prize_hit = True
    if anc.strength < rule["strength_min"]:
        return None
    if rule["sources"] and not (rule["sources"] >> anc.source & 1):   # [r2] heart only
        return None
    return prize_hit


def base_weight(ct, rule, prize_hit):
    """6.1: weight x prize_fit_permille div 1000 when the prize filter matched (lead ruling L-3: multiply, then divide)."""
    return rule["weight"] * ct["prize_fit_permille"] // 1000 if prize_hit else rule["weight"]


def effective(ct, w0, has_place):
    return w0 if has_place else w0 * ct["new_kind_permille"] // 1000   # L-3


class Instance:
    """An anchor instance: pass (0 S, 1 B, 2 H, 3 W; 7.2), order key, cell, role, keys, best rules
    {kind: (seq, w0, anchor, cell)}."""

    def __init__(self, pas, order, cell, role, keys, fill, site=0, ref=0, event=0, anchors=None):
        self.pas, self.order, self.cell, self.role, self.keys, self.fill = pas, order, cell, role, keys, fill
        self.site, self.ref, self.event, self.anchors = site, ref, event, anchors or {}
        self.best = {}   # kind -> (seq, w0, anchor_obj or None, cell)
        self.heart = None   # [r2] the mood row of a heart


def fill_best(ctx, inst, ancs, i, pm):
    """6.1: the best rule of each kind over the anchors of an instance at cell i (largest base weight, then smaller seq)."""
    for kid in sorted(ctx.rules_of):
        best = None
        for rule in ctx.rules_of[kid]:
            for anc in ancs:
                hit = rule_matches(ctx, rule, anc, i, pm)
                if hit is None:
                    continue
                w0 = base_weight(ctx.ct, rule, hit)
                if best is None or w0 > best[1] or (w0 == best[1] and rule["seq"] < best[0]):
                    best = (rule["seq"], w0, anc, i)
        if best is not None:
            inst.best[kid] = best


def build_instances(ctx):
    w, ct, N = ctx.w, ctx.ct, ctx.w.N
    clear = ctx.clear.ravel()
    insts = []
    # pass S
    for sid in sorted(set(w.sites) | set(w.dsites)):
        s = site_any(w, sid)
        if not (0 <= s["x"] < N and 0 <= s["y"] < N):
            continue
        ancs = site_anchors(w, sid)
        if not ancs:
            continue
        dg = w.dungeons.get(sid)
        if dg is not None:
            if dg[1] in (1, 2, 3, 4, 5):
                continue
            role = 1 if dg[1] == 0 else 2
        else:
            ancs = [a for a in ancs if a.a in HAUNT_ANCHORS]
            if not ancs:
                continue
            role = 3
        i = s["y"] * N + s["x"]
        if not clear[i]:
            continue
        ancs.sort(key=lambda a: a.a)
        fill = ct["successor_permille"] if role == 2 else ct[CLASS_FILL[ancs[0].cls]]   # T-13: the smallest anchor's class
        inst = Instance(0, (sid,), i, role, (1, sid, 0, 0), fill, site=sid)
        fill_best(ctx, inst, ancs, i, prize_mask(w, sid))
        insts.append(inst)
    # pass B (5.1, L-7)
    wl, rl = w.layers["water"], w.layers["river"]
    for road in w.roads:
        if road["ended"] is None:
            continue
        runs, cur = [], []
        for c in road["cells"]:
            b = wl[c] in (2, 3) or (wl[c] == 1 and rl[c] >= ct["bridge_river_class"])
            if b:
                cur.append(c)
            elif cur:
                runs.append(cur)
                cur = []
        if cur:
            runs.append(cur)
        for r, run in enumerate(runs):   # runs are numbered before any is left out
            if road["trace"] == 4 and any(wl[c] in (2, 3) for c in run):
                continue   # L-7: the ferry crossing (or a river run joined to it) is no bridge
            i = run[len(run) // 2]
            if not clear[i]:
                continue
            inst = Instance(1, (road["id"], r), i, 5, (2, road["id"], r, 0), ct["fill_crossing"], ref=road["id"],
                            event=road["ending_event"])
            anc = Anchor(14, "crossing", road["ending_event"])
            fill_best(ctx, inst, [anc], i, 0)
            insts.append(inst)
    # [r2] pass H (6.3a): mood hearts
    wl_ = w.layers["water"]
    dcells = {site_any(w, sid)["y"] * N + site_any(w, sid)["x"] for sid in w.dungeons if site_any(w, sid) is not None}
    for h in ctx.moods:
        if h[7] < 1 or not holds(h, w.E) or h[2] in HEART_EXCLUDED:
            continue
        i = h[6] * N + h[5]
        if not clear[i] or wl_[i] != 0 or i in dcells:
            continue
        inst = Instance(2, (h[0],), i, 6, (4, h[0], 0, 0), ct[HEART_FILL[h[1]]], ref=h[0], event=h[12])
        inst.heart = h
        anc = Anchor(15, "heart", h[12], source=h[2])
        fill_best(ctx, inst, [anc], i, 0)
        insts.append(inst)
    # pass W
    P = ct["patch_cells"]
    npx = (N + P - 1) // P
    pad = npx * P
    clear2 = ctx.clear
    ys, xs = np.mgrid[0:N, 0:N]
    wild = [(kid, rule) for kid in sorted(ctx.rules_of) for rule in ctx.rules_of[kid] if rule["anchor"] == 13]
    per_rule = []
    for kid, rule in wild:
        q = ctx.mask(rule) & clear2
        qp = np.zeros((pad, pad), dtype=np.int64)
        qp[:N, :N] = q
        cnt = qp.reshape(npx, P, npx, P).sum(axis=(1, 3))
        xp = np.zeros((pad, pad), dtype=np.int64)
        xp[:N, :N] = np.where(q, xs, 0)
        yp = np.zeros((pad, pad), dtype=np.int64)
        yp[:N, :N] = np.where(q, ys, 0)
        sx = xp.reshape(npx, P, npx, P).sum(axis=(1, 3))
        sy = yp.reshape(npx, P, npx, P).sum(axis=(1, 3))
        per_rule.append((kid, rule, q, cnt, sx, sy))
    anc13 = Anchor(13, "wild", 0)
    for p in range(npx * npx):
        py, px = divmod(p, npx)
        inst = Instance(3, (p,), -1, 4, (3, p, 0, 0), ct["fill_wild"])
        for kid, rule, q, cnt, sx, sy in per_rule:
            c = int(cnt[py, px])
            if c < rule["min_cells"] or c == 0:
                continue
            mx, my = int(sx[py, px]) // c, int(sy[py, px]) // c
            x0, y0 = px * P, py * P
            sub = q[y0:min(N, y0 + P), x0:min(N, x0 + P)]
            qy, qx = np.nonzero(sub)
            qx, qy = qx + x0, qy + y0
            d2 = (qx - mx) ** 2 + (qy - my) ** 2
            idx = qy * N + qx
            order = np.lexsort((idx, d2))
            rep = int(idx[order[0]])
            w0 = base_weight(ct, rule, False)
            b = inst.best.get(kid)
            if b is None or w0 > b[1] or (w0 == b[1] and rule["seq"] < b[0]):
                inst.best[kid] = (rule["seq"], w0, anc13, rep)
        if inst.best:
            insts.append(inst)
    return insts


def cap_of(world_max, n):
    """6.5: cap(k) = world_max x max(1, N^2 div 1048576) when world_max > 0, else none (None)."""
    if world_max <= 0:
        return None
    return world_max * max(1, n * n // 1048576)


def candidates(ctx, inst, places, counts, friendly=True):
    """6.1 at this moment: [(kind, seq, eff, anchor, cell)] ascending kind. friendly=False (passes S, B, H, W; lead
    ruling L-10) leaves every friendly kind out."""
    out = []
    N, gap = ctx.w.N, ctx.ct["kind_gap_cells"]
    gone = gives_way(ctx, inst) if V061 else ()   # P6-09a 14: in every pass, the friendly pass and the floor
    nfriendly = sum(1 for p in places if ctx.kind[p[1]][6] == 3)
    fregions = {p[7] for p in places if ctx.kind[p[1]][6] == 3}   # [r4] L-18 (a): regions holding a friendly place
    for kid in sorted(inst.best):
        seq, w0, anc, cell = inst.best[kid]
        k = ctx.kind[kid]
        cap = cap_of(k[10], N)
        if kid in gone:
            continue
        if cap is not None and counts.get(kid, 0) >= cap:
            continue
        if inst.role == 2 and k[5] == 3:
            continue
        if k[6] == 3 and nfriendly >= ctx.ct["friendly_max"]:   # [r2] 6.1, 6.5a: the friendly cap
            continue
        if k[6] == 3 and (not friendly or counts.get(kid, 0) > 0):   # L-10: friendly kinds once, never in the passes
            continue
        if k[6] == 3 and ctx.w.layers["region"][cell] in fregions:   # [r4] L-18 (a): never beside another friendly place
            continue
        x, y = cell % N, cell // N
        if any(p[1] == kid and max(abs(p[8] - x), abs(p[9] - y)) <= gap for p in places):
            continue
        out.append((kid, seq, effective(ctx.ct, w0, counts.get(kid, 0) > 0), anc, cell))
    return out


# --- P6-09a (docs/specs/p6-09a-named-monsters.md r1) 14: the unnamed kin give way; CP11; the meta keys of 10 ---------
V061 = False
KIN_MAX = 16


def use_061():
    global V061
    V061 = True


def unuse_061():
    global V061
    V061 = False


def kin_text(kin):
    """10: meta `creatures.kin`: `<creature key>:<monster key>` joined by `,` in data order; empty when absent."""
    return ",".join("%s:%s" % (c, m) for c, m in kin)


def parse_kin(text):
    return [tuple(x.split(":", 1)) for x in text.split(",") if x] if text else []


def load_kin_living(path):
    """[(monster kind key, region of its lair_site)] for the monster rows of status 1 or 2 (alive at E), ascending
    monster id; empty for a world without the tables."""
    import sqlite3
    conn = sqlite3.connect("file:" + os.path.abspath(path) + "?mode=ro&immutable=1", uri=True)
    try:
        tables = {r[0] for r in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if not {"monster", "monster_kind", "site"} <= tables:
            return []
        return [tuple(r) for r in conn.execute(
            "SELECT k.key, s.region FROM monster m JOIN monster_kind k ON k.id = m.kind JOIN site s ON s.id = m.lair_site "
            "WHERE m.status IN (1, 2) ORDER BY m.id")]
    finally:
        conn.close()


def kin_regions(ctx, kin, living):
    """{creature kind id: the regions holding the lair_site of a living monster of its kin's kind}."""
    kid = {k[1]: k[0] for k in ctx.kinds}
    out = {}
    for c, m in kin:
        if c in kid:
            out.setdefault(kid[c], set()).update(r for key, r in living if key == m)
    return out


def gives_way(ctx, inst):
    """14: the kinds of inst.best removed at this anchor instance: (c, k) in K and a living monster of kind k has its
    lair_site in the region of the cell the kind's rule would give the place (the engine's reading E-16, lead ruling
    L-A20: CP11 tests `creature_place.region`, the placed cell's region, so the removal must read the same cell or a
    place could share a region with its named kin; reading T-8, the instance's own cell, is withdrawn)."""
    kr = getattr(ctx, "kin_regions", None)
    if not kr:
        return ()
    reg = ctx.w.layers["region"]
    gone = tuple(k for k in sorted(inst.best) if reg[inst.best[k][3]] in kr.get(k, ()))
    if gone:
        ctx.kin_gone[id(inst)] = set(gone)
    return gone


def kin_removed_count(ctx, insts, places_by_inst):
    """10, 14: the anchor instances at which at least one kind was removed for this reason and which got no place of
    that kind (places_by_inst: id(inst) -> the kind placed there)."""
    n = 0
    for inst in insts:
        gone = ctx.kin_gone.get(id(inst))
        if gone and places_by_inst.get(id(inst)) not in gone:
            n += 1
    return n


def cp11_problem(ctx, places, kin_meta, living):
    """15.2 CP11 on stored places (and CP0 for the meta text): the first failure or None. Run after CP10 (reading
    T-10: appended to the reader's order, as CP10 was)."""
    kid = {k[1]: k[0] for k in ctx.kinds}
    pairs = parse_kin(kin_meta or "")
    mkeys = set(getattr(ctx.w, "monster_keys", ()) or ())
    for c, m in pairs:
        if c not in kid or (mkeys and m not in mkeys):
            return "creature: creatures.kin names an unknown key '%s'" % (c if c not in kid else m)   # CP0
    kr = kin_regions(ctx, pairs, living)
    for p in places:
        if p[7] in kr.get(p[1], ()):
            return "creature: place %d shares a region with its named kin" % p[0]
    return None


def place_mood(ctx, rule, x, y):
    """7.1."""
    i = y * ctx.w.N + x
    mf = ctx.mf
    big = np.iinfo(np.int64).max
    if rule["focus"]:
        v = int(mf.first_focus[12 + rule["focus"]].ravel()[i])
        return 0 if v == big else v
    if rule["mood"] in (2, 3, 4):
        v = int(mf.first[rule["mood"] - 1].ravel()[i])
        return 0 if v == big else v
    if rule["mood"] == 5:
        v = int(mf.first_core.ravel()[i])
        return 0 if v == big else v
    return 0


def make_place(ctx, inst, kid, seq, anc, cell, count, floor, places, counts):
    N = ctx.w.N
    x, y = cell % N, cell // N
    rule = [r for r in ctx.rules_of[kid] if r["seq"] == seq][0]
    mood = place_mood(ctx, rule, x, y)
    if anc.a == 15:   # [r2] 6.3a, 7.1: a heart place names its row
        h = inst.heart
        event, site, ref, mood = h[12], 0, h[0], h[0]
    elif anc.a == 13:
        event = ctx.moods[mood - 1][12] if mood else 0
        site, ref = 0, 0
    elif anc.a == 14:
        event, site, ref = anc.event, 0, inst.ref
    else:
        event, site, ref = anc.event, inst.site, anc.ref
    pid = len(places) + 1
    places.append((pid, kid, inst.role, anc.a, seq, site, ref, ctx.w.layers["region"][cell], x, y, count, event, mood, floor))
    counts[kid] = counts.get(kid, 0) + 1


def creature_places(ctx):
    """6.2 to 6.6: (places, floor meta)."""
    w, ct = ctx.w, ctx.ct
    insts = build_instances(ctx)
    places, counts, taken, sites_done = [], {}, set(), set()
    ctx.kin_gone = {}
    if V061 and getattr(ctx, "kin_regions", None):   # P6-09a 14: the count reads every instance, placed at or not
        for inst in insts:
            gives_way(ctx, inst)
    done = set()
    FRIENDLY_PASS = {2: 0, 0: 1, 3: 2, 1: 3}
    # Lead ruling L-10: the friendly kinds in one keyed order per world (stream 175, keys (5, kind, 0, 0), ascending
    # draw, ties by kind id), each at its best eligible anchor (pass H, S, W, B; larger effective weight; instance
    # order), no fill draw, count group_min, until friendly_max are placed.
    order = sorted((draw(w.seed, K_K, 5, k[0], 0, 0), k[0]) for k in ctx.kinds if k[6] == 3)
    nf = 0
    for _d, fk in order:
        if nf >= ct["friendly_max"]:
            break
        best = None
        for n, inst in enumerate(insts):
            if n in done:
                continue
            for kid, seq, eff, anc, cell in candidates(ctx, inst, places, counts):
                if kid != fk or cell in taken:
                    continue
                key = (FRIENDLY_PASS[inst.pas], -eff, n)
                if best is None or key < best[0]:
                    best = (key, n, seq, anc, cell)
        if best is not None:
            _key, n, seq, anc, cell = best
            make_place(ctx, insts[n], fk, seq, anc, cell, ctx.kind[fk][8], 0, places, counts)
            taken.add(cell)
            done.add(n)
            nf += 1
    for n, inst in enumerate(insts):
        if n in done:
            continue
        C = candidates(ctx, inst, places, counts, friendly=False)
        if not C:
            continue
        a, b, c, k = inst.keys
        if not chance(draw(w.seed, K_P, a, b, c, k), inst.fill):
            continue
        j = weighted(draw(w.seed, K_K, a, b, c, k), [x[2] for x in C])
        kid, seq, _eff, anc, cell = C[j]
        if cell in taken:
            continue
        kr = ctx.kind[kid]
        count = kr[8] + draw(w.seed, K_N, a, b, c, k) % (kr[9] - kr[8] + 1)
        make_place(ctx, inst, kid, seq, anc, cell, count, 0, places, counts)
        taken.add(cell)
        done.add(n)
    # 6.6 floor ([r2] criterion 0: friendly first, H before S before W before B)
    added = 0
    temper = {k[0]: k[6] for k in ctx.kinds}

    def shorts():
        kinds = len({p[1] for p in places})
        gentle = sum(1 for p in places if temper[p[1]] != 1)
        friendly = sum(1 for p in places if temper[p[1]] == 3)
        return (len(places) < ct["floor_places"], kinds < ct["floor_kinds"], gentle < ct["floor_gentle"],
                friendly < ct["friendly_min"])

    while any(shorts()):
        sp, sk, sg, sf = shorts()
        best = None
        for n, inst in enumerate(insts):
            if n in done:
                continue
            for kid, seq, eff, anc, cell in candidates(ctx, inst, places, counts):
                if cell in taken:
                    continue
                # E-13 (C++; spec 6.6 "when U offers nothing for a shortage, it stops"): serve an open shortage
                if not (sp or (sk and counts.get(kid, 0) == 0) or (sg and temper[kid] != 1) or (sf and temper[kid] == 3)):
                    continue
                if sf and temper[kid] == 3:
                    key = (0, FRIENDLY_PASS[inst.pas], -eff, inst.order, kid, 0, 0)
                else:
                    key = (1, 0 if (sk and counts.get(kid, 0) == 0) else 1, 0 if (sg and temper[kid] != 1) else 1, -eff,
                           inst.pas, inst.order, kid)
                if best is None or key < best[0]:
                    best = (key, n, kid, seq, anc, cell)
        if best is None:
            break
        _key, n, kid, seq, anc, cell = best
        make_place(ctx, insts[n], kid, seq, anc, cell, ctx.kind[kid][8], 1, places, counts)
        taken.add(cell)
        done.add(n)
        added += 1
    kinds = len({p[1] for p in places})
    gentle = sum(1 for p in places if temper[p[1]] != 1)
    friendly = sum(1 for p in places if temper[p[1]] == 3)
    meta = dict(floor_added=added, floor_short_places=max(0, ct["floor_places"] - len(places)),
                floor_short_kinds=max(0, ct["floor_kinds"] - kinds), floor_short_gentle=max(0, ct["floor_gentle"] - gentle),
                friendly_short=max(0, ct["friendly_min"] - friendly))
    if V061:   # P6-09a 10: two new keys in a world that ran `creatures`
        meta["kin_removed"] = kin_removed_count(ctx, insts, {})   # a removed kind is never placed at its instance
    return places, meta, insts


def derive(w, mt, ct, defs, kin=(), living=()):
    """kin: [(creature key, monster key)] of derive.creatures.kin; living: load_kin_living's rows (P6-09a 14; both
    read only with use_061())."""
    ctx = Ctx(w, mt, ct, defs)
    if V061:
        ctx.kin_regions = kin_regions(ctx, kin, living)
    places, fmeta, insts = creature_places(ctx)
    meta = {"moods." + n: mt[n] for n in MOODS_NAMES}
    meta.update({"moods." + k: v for k, v in ctx.mood_extra.items()})
    meta.update({"creatures." + n: ct[n] for n in CREATURES_NAMES})
    meta.update({"creatures." + k: v for k, v in fmeta.items()})
    if V061:
        meta["creatures.kin"] = kin_text(kin)
    return dict(ctx=ctx, land_mood=ctx.moods, creature_kind=ctx.kinds, creature_rule=ctx.rules, creature_place=places,
                meta=meta, insts=insts)


# ---------------------------------------------------------------------------------------------------------------------
# 8, 14: occupant_of, why text; 17: report blocks
# ---------------------------------------------------------------------------------------------------------------------

def occupant_of(w, places, sid):
    for p in places:
        if p[5] == sid and p[2] in (1, 2):
            return (8, p[0])
    dg = w.dungeons.get(sid)
    if dg is not None and dg[1] != 0:
        return (dg[1], dg[2])
    return (0, 0)


def p50(xs):
    xs = sorted(xs)
    return xs[len(xs) // 2] if xs else 0


def permille(a, b):
    return a * 1000 // b if b else 0


def moods_block(d):
    ctx = d["ctx"]
    rows = d["land_mood"]
    cells = ctx.cells
    mf = ctx.mf
    land = cells.region > 0
    nland = int(land.sum())
    by_mood = [sum(1 for r in rows if r[1] == m) for m in (1, 2, 3)]
    by_src = [sum(1 for r in rows if r[2] == s) for s in range(1, NSOURCES + 1)]
    cov = [permille(int((mf.by_mood[m] & land).sum()), nland) for m in (1, 2, 3)] + [permille(int((mf.any & land).sum()), nland)]
    me = d["meta"]
    L = ["[moods]", "moods = %d" % len(rows), "by_mood = %s" % "/".join(map(str, by_mood)),
         "by_source = %s" % "/".join(map(str, by_src)), "region_moods = %d" % sum(1 for r in rows if r[7] == 0),
         "foci = %d/%d/%d" % tuple(by_src[12:15]),
         "blight_cores = %d/%d" % (by_src[0], int(mf.core.sum())),
         "ended = %d" % sum(1 for r in rows if r[11] is not None),
         "covered_land_permille = %s" % "/".join(map(str, cov)),
         "foci_short = %d" % me["moods.foci_short"], "bless_unplaced = %d" % me["moods.bless_unplaced"],
         "curse_unplaced = %d" % me["moods.curse_unplaced"], "court_unplaced = %d" % me["moods.court_unplaced"],
         "corrupt_floor = %d/%d" % (me["moods.corrupt_floor_added"], me["moods.corrupt_floor_short"])]
    return L


def eligible_dungeon(ctx, sid, anchor):
    """5 [r2]: a mine (5) or lair (6) dungeon that is a candidate of its anchor: the anchor holds and its cell is clear."""
    w, N = ctx.w, ctx.w.N
    s = site_any(w, sid)
    if s is None or not (0 <= s["x"] < N and 0 <= s["y"] < N):
        return False
    if not any(an.a == anchor for an in site_anchors(w, sid)):
        return False
    if sid in w.dungeons and 1 <= w.dungeons[sid][1] <= 5:   # 5.2: never a candidate (integration r2, as the engine)
        return False
    return bool(ctx.clear.ravel()[s["y"] * N + s["x"]])


def creatures_block(d):
    ctx = d["ctx"]
    w = ctx.w
    N = w.N
    places = d["creature_place"]
    nat = {k[0]: k[5] for k in ctx.kinds}
    tem = {k[0]: k[6] for k in ctx.kinds}
    by = lambda f, n: "/".join(str(sum(1 for p in places if f(p) == v)) for v in range(1, n + 1))   # noqa: E731
    dungeons = sorted(w.dungeons)
    occ = {s: occupant_of(w, places, s) for s in dungeons}
    place_by_id = {p[0]: p for p in places}

    def undead(o):
        t, i = o
        if t == 5:
            return True
        if t == 7:
            return w.monster_wake.get(i) == 2
        if t == 8:
            return nat[place_by_id[i][1]] == 3
        return False
    occupied = [s for s in dungeons if occ[s][0] != 0]
    mines = [s for s in dungeons if w.dungeons[s][0] == 2]
    lairs = [s for s in dungeons if w.dungeons[s][0] == 5]
    emines = [s for s in mines if eligible_dungeon(ctx, s, 5)]
    elairs = [s for s in lairs if eligible_dungeon(ctx, s, 6)]
    empty = lambda xs: sum(1 for s in xs if occ[s][0] == 0)   # noqa: E731
    fm = d["meta"]
    hearts = [i for i in d["insts"] if i.pas == 2]
    # dwellers: rows covering some place's cell (4.7)
    rl, wd = w.layers["region"], ctx.cells.woodland.ravel()
    clear = ctx.clear.ravel()

    def covers_place(r):
        return any(mood_covers(r, p[8], p[9], rl, wd, N) for p in places)
    foci = [r for r in d["land_mood"] if 13 <= r[2] <= 15]
    def cc(m):
        return [r for r in d["land_mood"] if r[1] == m and r[7] >= 1 and holds(r, w.E) and clear[r[6] * N + r[5]]]
    hal, cor = cc(3), cc(1)
    dw = (sum(1 for r in foci if covers_place(r)), len(foci), sum(1 for r in hal if covers_place(r)), len(hal),
          sum(1 for r in cor if covers_place(r)), len(cor))
    return ["[creatures]", "kinds = %d/%d" % (len(ctx.kinds), len(ctx.rules)), "places = %d" % len(places),
            "by_role = %s" % by(lambda p: p[2], 6), "by_anchor = %s" % by(lambda p: p[3], 15),
            "by_temper = %s" % by(lambda p: tem[p[1]], 3), "by_nature = %s" % by(lambda p: nat[p[1]], 8),
            "kinds_placed = %d" % len({p[1] for p in places}),
            "undead_places = %d" % sum(1 for p in places if nat[p[1]] == 3),
            "dungeons_occupied = %d/%d" % (len(occupied), len(dungeons)),
            "dungeons_undead = %d" % sum(1 for s in occupied if undead(occ[s])),
            "mines_empty = %d/%d/%d/%d" % (empty(emines), len(emines), empty(mines), len(mines)),
            "lairs_empty = %d/%d/%d/%d" % (empty(elairs), len(elairs), empty(lairs), len(lairs)),
            "hearts = %d/%d" % (len(hearts), sum(1 for p in places if p[3] == 15)),
            "dwellers = %d/%d/%d/%d/%d/%d" % dw,
            "friendly = %d/%d" % (sum(1 for p in places if tem[p[1]] == 3), fm["creatures.friendly_short"]),
            "floor = %d/%d/%d/%d" % (fm["creatures.floor_added"], fm["creatures.floor_short_places"],
                                     fm["creatures.floor_short_kinds"], fm["creatures.floor_short_gentle"])]


def region_name_at(w, region, year):
    """2 [r2]: the `region_name` row of the largest from_year <= year, else region.name."""
    best = None
    for fy, nm in w.region_names.get(region, []):
        if fy <= year:
            best = nm
    return best if best is not None else w.region_name0.get(region, "region %d" % region)


FALLEN_WORDS = {4: "fallen fortress", 5: "abandoned mine", 6: "old lair", 7: "den", 8: "fallen temple", 10: "sanctum",
                11: "abandoned tower"}


def why_text(d, p, biome_name=None):
    """14.3 [r2] creature_why_text."""
    ctx = d["ctx"]
    w, N = ctx.w, ctx.w.N
    k = ctx.kind[p[1]]
    pid, kid, role, a, seq, site, ref, region, x, y, count, event, mood, floor = p
    subj = k[4] if count == 1 else "%d %s" % (count, k[3])
    subj = subj[:1].upper() + subj[1:] if subj[:1].isalpha() else subj
    head = "%s (%s)" % (subj, TEMPERS[k[6] - 1])
    E = w.E

    def rname(rg):
        return region_name_at(w, rg, E)

    def where(sid):
        s = site_any(w, sid)
        if s.get("settlement", 0) > 0:
            return "of " + w.settlement_name[s["settlement"]]
        return "in " + rname(w.layers["region"][s["y"] * N + s["x"]])

    def battle_where(sid):
        s = site_any(w, sid)
        e = w.events.get(s["origin_event"])
        yr = e.year if e is not None else s["origin_year"]
        if e is not None and e.settlement and e.settlement > 0:
            return yr, "near " + w.settlement_name[e.settlement]
        return yr, "in " + rname(w.layers["region"][s["y"] * N + s["x"]])
    rule = next(r for r in ctx.rules_of[kid] if r["seq"] == seq)
    if a == 1:
        yr, wh = battle_where(site)
        rp = "on the battlefield of %d %s" % (yr, wh)
    elif a == 2:
        yr, wh = battle_where(site)
        rp = "at a barrow of the battle of %d %s" % (yr, wh)
    elif a == 3:
        rp = "at a tomb " + where(site)
    elif a in FALLEN_WORDS:
        rp = "in the %s %s" % (FALLEN_WORDS[a], where(site))
    elif a == 9:
        s = w.sites[site]
        e = w.events.get(s["origin_event"])
        rp = "at the %s shrine %s" % ("profane" if e is not None and e.value("profane") else "sacred", where(site))
    elif a == 12:
        rp = "drawn to %s %s" % (w.artifact_name.get(ref, "a relic"), where(site))
    elif a == 13:
        i = y * N + x
        bk = w.biome_key.get(w.layers["biome"][i], "?")
        bits = [w.biome_name.get(w.layers["biome"][i]) or (biome_name(bk) if biome_name else bk)]
        if rule["height_min"] != -1000 or rule["height_max"] != 5000:
            bits.append("%d m" % int(ctx.cells.hm.ravel()[i]))
        if rule["rock"]:
            ch = int(ctx.cells.rockch.ravel()[i])
            if 0 <= ch < 6:
                bits.append("%s rock" % ROCK_WORDS[ch])
        rp = "in the wilds of %s (%s)" % (rname(region), ", ".join(bits))
    elif a == 14:
        road = next(r for r in w.roads if r["id"] == ref)
        if road["frm"] and road["to"]:
            rp = "at the broken bridge on the road from %s to %s" % (w.settlement_name[road["frm"]], w.settlement_name[road["to"]])
        else:
            rp = "at a broken bridge in " + rname(region)
    else:   # 15 heart
        h = ctx.moods[ref - 1]
        if 13 <= h[2] <= 15:
            rp = "at a fae %s in %s" % (SOURCE_WORDS[h[2]], rname(region))
        elif h[2] == 1:
            rp = "in the heart of a blight in " + rname(region)
        else:
            rp = "on %s ground of the %s in %s" % (MOOD_WORDS[h[1]], SOURCE_WORDS[h[2]], rname(region))
    txt = head + ", " + rp
    if mood and a != 15:
        r = ctx.moods[mood - 1]
        if 13 <= r[2] <= 15:
            txt += ", at a fae %s" % SOURCE_WORDS[r[2]]
        elif r[2] == 1 and rule["mood"] == 5:
            txt += ", in the heart of a blight"
        else:
            txt += ", on %s ground (%s)" % (MOOD_WORDS[r[1]], SOURCE_WORDS[r[2]])
    if role == 2:
        dg = w.dungeons.get(site)
        if dg is not None and dg[1] == 6:
            txt += ", after the %s" % w.beast_plural.get(dg[2], "beasts")
        elif dg is not None and dg[1] == 7:
            txt += ", after %s" % w.monster_noun.get(dg[2], "a monster")
    if floor:
        txt += " (floor)"
    return txt + "."


T26_TEMPLATE = (26, "creature_sought", "A creature to seek", "find", 1, 13, 2)
T26_PARAMS = ((1, "kind", 0), (2, "reason", 0), (3, "mood", 0), (4, "site", 9))


def t26_rows(d, cap=2):
    """12a.2 [r2]: the T26 rows without ids: (template, gt, gid, tt, tid, site, settlement, region, x, y, year, event,
    fallback, floor) and their params (kind, reason, mood, site); with the counts (skipped, capped)."""
    ctx = d["ctx"]
    w = ctx.w
    tem = {k[0]: k[6] for k in ctx.kinds}
    quest = {k[0]: k[11] for k in ctx.kinds}
    out, skipped = [], 0
    for p in d["creature_place"]:
        if tem[p[1]] != 3:
            continue
        # [r4] L-18 (c): every hook after the first takes the nearest standing town other than the first hook's giver;
        # with no other standing town it keeps that one (engine reading E-21, integration r4)
        first = out[0][0][2] if out else 0
        best = t26_nearest(w, p, first) if first else None
        if best is None:
            best = t26_nearest(w, p, 0)
        if best is None:
            skipped += 1
            continue
        n = best[1]
        if p[5]:
            s = site_any(w, p[5])
            place = (p[5], s.get("settlement", 0), w.site_region.get(p[5], p[7]), s["x"], s["y"])
        else:
            place = (0, 0, p[7], p[8], p[9])
        ev = p[11] if p[11] else w.settlements[n]["founding_event"]
        out.append(((26, 4, n, 13, p[0]) + place + (w.events[ev].year, ev, 0, 0), (p[1], quest[p[1]], p[12], p[5])))
    capped = max(0, len(out) - cap)
    return out[:cap], skipped, capped


def t26_nearest(w, p, other):
    """12a.2 N(p's cell, other): (d2, id) of the nearest standing town that is not `other` (0: any), else None."""
    best = None
    for u in sorted(w.settlements):
        su = w.settlements[u]
        if u == other or su["ruined"] is not None:
            continue
        k = ((su["x"] - p[8]) ** 2 + (su["y"] - p[9]) ** 2, u)
        if best is None or k < best:
            best = k
    return best


def creatures_lines(d):
    """17.1 [r2] `report --creatures`."""
    return ["# worldgen creatures v1"] + ["p%d %d,%d %s" % (p[0], p[8], p[9], why_text(d, p)) for p in d["creature_place"]]


# ---------------------------------------------------------------------------------------------------------------------
# 15: reader checks (the value checks LD1 to LD4 and CP1 to CP6 on stored rows; LD5/LD6/CP7/CP8 by recomputation)
# ---------------------------------------------------------------------------------------------------------------------

def land_mood_problem(w, rows, recomputed, meta):
    n = w.N
    if rows and "moods" not in w.stages:
        return "land_mood: rows in a world without moods"
    for i, r in enumerate(rows):
        if r[0] != i + 1:
            return "land_mood: md%d is out of place" % r[0]
    for r in rows:
        rid, mood, src, parent, region, x, y, radius, core, ground, frm, to, _ev, _cause, st = r
        bad = (not (1 <= src <= NSOURCES) or mood != SOURCE_MOOD.get(src) or not (0 <= radius <= 128) or not (0 <= core <= radius)
               or (core > 0 and src != 1) or (ground == 1 and src != 8) or ground not in (0, 1) or region not in w.rseed
               or not (0 <= x < n and 0 <= y < n) or (to is not None and to <= frm) or st < 0)
        if bad:
            return "land_mood: md%d has a bad value" % rid
    for r in rows:
        if 13 <= r[2] <= 15:
            p = r[3]
            if not (0 < p < r[0]) or rows[p - 1][2] != 8 or rows[p - 1][4] != r[4]:
                return "land_mood: md%d has a bad parent" % r[0]
        elif r[3] != 0:
            return "land_mood: md%d has a bad parent" % r[0]
    for r in rows:
        if r[7] >= 1:
            if w.layers["region"][r[6] * n + r[5]] != r[4]:
                return "land_mood: md%d has a bad place" % r[0]
        elif w.rseed.get(r[4]) != (r[5], r[6]):
            return "land_mood: md%d has a bad place" % r[0]
    for i, (a, b) in enumerate(zip(rows, recomputed)):
        if a != b:
            return "land_mood: md%d has bad values" % a[0]
    if len(rows) != len(recomputed):
        return "land_mood: md%d has bad values" % (min(len(rows), len(recomputed)) + 1)
    for k in MOODS_META_EXTRA:
        v = w.meta.get("moods." + k)
        if v is None or v != str(meta["moods." + k]):
            return "land_mood: meta: moods.%s is %s and does not fit the moods" % (k, v)
    # [r2] LD7
    floor = int(w.meta.get("moods.corrupt_floor", meta.get("moods.corrupt_floor", 0)))
    K = sum(1 for r in rows if r[1] == 1 and holds(r, w.E))
    if K < floor and int(w.meta.get("moods.corrupt_floor_short", "0")) == 0:
        return "land_mood: fewer than %d corrupted moods" % floor
    return None


def creature_place_problem(ctx, places, meta_short):
    """15.2 [r2] CP9 on stored places: `<n> friendly creatures`."""
    tem = {k[0]: k[6] for k in ctx.kinds}
    nf = sum(1 for p in places if tem.get(p[1]) == 3)
    if nf > ctx.ct["friendly_max"] or (nf < ctx.ct["friendly_min"] and meta_short == 0):
        return "creature: %d friendly creatures" % nf
    return friendly_region_problem(ctx, places)


def friendly_region_problem(ctx, places):
    """15.2 [r4] CP10 (L-18 (d)): no two friendly places share a region (the stored `region`). Run after CP9, before
    CP7, so the first error names it (reading T-35). The message is the engine's (E-22); the spec gives none."""
    tem = {k[0]: k[6] for k in ctx.kinds}
    seen = {}
    for p in places:
        if tem.get(p[1]) != 3:
            continue
        if p[7] in seen:
            return "creature: friendly places p%d and p%d share region %d" % (seen[p[7]], p[0], p[7])
        seen[p[7]] = p[0]
    return None


def compare_tables(stored, d):
    """Every difference between stored rows and the recomputation, as lines (CP7 and LD5's fine print)."""
    out = []
    for t in NEW_TABLES:
        a, b = stored.get(t, []), [tuple(r) for r in d[t]]
        if t == "creature_kind":   # T-4: text columns are the data's; compare when the data root is the engine's
            pass
        for i in range(max(len(a), len(b))):
            x = a[i] if i < len(a) else None
            y = b[i] if i < len(b) else None
            if x != y:
                out.append("%s row %d: stored %s, reference %s" % (t, i + 1, x, y))
                if len(out) > 40:
                    return out
    return out


def invariants(d):
    """20: invariants 1 and 3 to 6 on the reference's own rows (or on stored rows passed in d)."""
    ctx = d["ctx"]
    w, ct = ctx.w, ctx.ct
    bad = []
    rows = d["land_mood"]
    # 1: one C1 to C5 per M11 to M15 mark, a C1 core >= 1
    srcmap = {11: 1, 12: 2, 13: 3, 14: 4, 15: 5}
    for m in w.marks:
        s = mark_source(w, m)
        if s in srcmap:
            got = [r for r in rows if r[2] == srcmap[s] and r[13] == m[0]]
            if len(got) != 1:
                bad.append("inv1: mark %d has %d moods" % (m[0], len(got)))
            elif s == 11 and got[0][8] < 1:
                bad.append("inv1: blight mood md%d has core %d" % (got[0][0], got[0][8]))
    places = d["creature_place"]
    kind = ctx.kind
    rules = {(r[0], r[1]): rule_dict(r) for r in ctx.rules}
    N = w.N
    seen_site, seen_cell = set(), set()
    for p in places:
        pid, kid, role, anchor, seq, site, ref, region, x, y, count, event, mood, floor = p
        rule = rules.get((kid, seq))
        if rule is None or rule["anchor"] != anchor:
            bad.append("inv3: p%d names no rule of its kind with its anchor" % pid)
            continue
        if not ctx.mask(rule).ravel()[y * N + x]:
            bad.append("inv3: p%d fails its rule's cell filters" % pid)
        if event == 0 and not (anchor == 13 and mood == 0) and anchor != 14:
            bad.append("inv3: p%d has no event" % pid)
        if event != 0 and event not in w.events:
            bad.append("inv3: p%d names a missing event" % pid)
        if site:
            dg = w.dungeons.get(site)
            if dg is not None and dg[1] in (1, 2, 3, 4, 5):
                bad.append("inv4: p%d sits on a history-grounded inhabitant" % pid)
            want = 3 if dg is None else (1 if dg[1] == 0 else 2)
            if role != want:
                bad.append("inv4: p%d has role %d, want %d" % (pid, role, want))
            if site in seen_site:
                bad.append("inv4: two places at site s%d" % site)
            seen_site.add(site)
        if role == 2 and kind[kid][5] == 3:
            bad.append("inv4: p%d is an undead successor" % pid)
        if (x, y) in seen_cell:
            bad.append("inv4: two places in cell (%d, %d)" % (x, y))
        seen_cell.add((x, y))
        if not (kind[kid][8] <= count <= kind[kid][9]) or (floor == 1 and count != kind[kid][8]):
            bad.append("CP3: p%d count %d" % (pid, count))
    # [r2] 1: C8 to C14 coverage; 2: corrupted ground
    by_cause = {}
    for r in rows:
        by_cause.setdefault((r[2], r[13]), []).append(r)
    for m in w.marks:
        e = w.events.get(m[7])
        ek = e.kind if e is not None else 0
        want = (19 if (m[1] == 4 and ek == 25 and cites(w, e, 117)) else 20 if (m[1] == 1 and cites(w, e, 118))
                else 21 if (m[1] == 6 and ek == 49) else 0)
        if want and len(by_cause.get((want, m[0]), [])) != 1:
            bad.append("inv1: mark %d wants one row of source %d" % (m[0], want))
    used = {}
    for r in rows:
        if r[2] in (19, 20, 26):
            used[r[13]] = used.get(r[13], 0) + 1
    for mid, c in used.items():
        if c > 1:
            bad.append("inv2: mark %d is the cause of %d rows of C8, C9, C15" % (mid, c))
    K = sum(1 for r in rows if r[1] == 1 and holds(r, w.E))
    me = d["meta"]
    if K < ctx.mt["corrupt_floor"] and me["moods.corrupt_floor_short"] == 0:
        bad.append("inv2: %d corrupted rows below corrupt_floor" % K)
    c15 = [r for r in rows if r[2] == 26]
    if c15 and K - len(c15) >= ctx.mt["corrupt_floor"]:
        bad.append("inv2: C15 rows without a shortfall")
    if any(r[8] != 0 for r in c15):
        bad.append("inv2: a C15 row has a core")
    # 5 floor
    m = d["meta"]
    tem = {k[0]: k[6] for k in ctx.kinds}
    if m["creatures.floor_short_places"] == 0 and len(places) < ct["floor_places"]:
        bad.append("inv5: places below floor_places")
    if m["creatures.floor_short_kinds"] == 0 and len({p[1] for p in places}) < ct["floor_kinds"]:
        bad.append("inv5: kinds below floor_kinds")
    if m["creatures.floor_short_gentle"] == 0 and sum(1 for p in places if tem[p[1]] != 1) < ct["floor_gentle"]:
        bad.append("inv5: gentle below floor_gentle")
    # [r2] 7 friendly; 4 hearts
    nf = sum(1 for p in places if tem[p[1]] == 3)
    if nf > ct["friendly_max"] or (nf < ct["friendly_min"] and m["creatures.friendly_short"] == 0):
        bad.append("inv7: %d friendly places" % nf)
    cp10 = friendly_region_problem(ctx, places)   # [r4] L-18: the friendly places lie in different regions
    if cp10:
        bad.append("inv7: " + cp10)
    for kid in kind:   # L-10: each friendly kind at most once, at any size (supersedes T-31)
        if tem[kid] == 3 and sum(1 for p in places if p[1] == kid) > 1:
            bad.append("inv7: friendly kind k%d placed more than once" % kid)
    if nf and K <= nf and me["moods.corrupt_floor_short"] == 0:
        bad.append("inv7: corrupted rows %d do not outnumber friendly places %d" % (K, nf))
    for p in places:
        if p[3] == 15:
            h = rows[p[6] - 1] if 1 <= p[6] <= len(rows) else None
            if (h is None or p[12] != p[6] or h[7] < 1 or not holds(h, w.E) or h[2] in HEART_EXCLUDED
                    or (h[5], h[6]) != (p[8], p[9]) or p[5] != 0 or p[11] != h[12]):
                bad.append("inv4: heart place p%d does not name its heart" % p[0])
    # 6 caps and gaps
    for kid in kind:
        cap = cap_of(kind[kid][10], N)
        ps = [p for p in places if p[1] == kid]
        if cap is not None and len(ps) > cap:
            bad.append("inv6: kind k%d has %d places above cap %d" % (kid, len(ps), cap))
        for i in range(len(ps)):
            for j in range(i + 1, len(ps)):
                if max(abs(ps[i][8] - ps[j][8]), abs(ps[i][9] - ps[j][9])) <= ct["kind_gap_cells"]:
                    bad.append("inv6: p%d and p%d of k%d within kind_gap_cells" % (ps[i][0], ps[j][0], kid))
    return bad


# ---------------------------------------------------------------------------------------------------------------------
# Hashes and lines
# ---------------------------------------------------------------------------------------------------------------------

def table_hash(rows):
    h = hashlib.sha256()
    for r in rows:
        h.update(("|".join("NULL" if v is None else str(v) for v in r) + "\n").encode())
    return h.hexdigest()


def kind_numeric(rows):
    """creature_kind without the text columns name, plural, noun (T-4)."""
    return [(r[0], r[1]) + tuple(r[5:]) for r in rows]


def world_lines(name, d):
    m = d["meta"]
    L = ["case %s land_mood %d %s" % (name, len(d["land_mood"]), table_hash(d["land_mood"])),
         "case %s creature_kind_numeric %d %s" % (name, len(d["creature_kind"]), table_hash(kind_numeric(d["creature_kind"]))),
         "case %s creature_rule %d %s" % (name, len(d["creature_rule"]), table_hash(d["creature_rule"])),
         "case %s creature_place %d %s" % (name, len(d["creature_place"]), table_hash(d["creature_place"]))]
    L += ["case %s report %s" % (name, ln) for ln in moods_block(d) + creatures_block(d)]
    L += ["case %s meta %s %s" % (name, k, m[k]) for k in sorted(m) if k.endswith(MOODS_META_EXTRA + CREATURES_META_EXTRA)]
    rows, skipped, capped = t26_rows(d)
    L += ["case %s t26 %s params %s" % (name, " ".join(map(str, r)), " ".join(map(str, pr))) for r, pr in rows]
    L.append("case %s t26_counts skipped %d capped %d" % (name, skipped, capped))
    cl = creatures_lines(d)
    L.append("case %s creatures_lines %d %s" % (name, len(cl) - 1,
                                                hashlib.sha256(("\n".join(cl) + "\n").encode()).hexdigest()))
    return L


# ---------------------------------------------------------------------------------------------------------------------
# Drawing (18): glyph rows and the per-cell arithmetic (for the golden and the unit tests)
# ---------------------------------------------------------------------------------------------------------------------

def glyph_cells(g):
    """18 [r2]: the fill cells of glyphs 34 to 37."""
    R = range(-3, 4)
    if g == GLYPH_CREATURE:   # 34 hostile: a downward triangle
        lim = {-2: 3, -1: 2, 0: 1, 1: 0}
        return [(dx, dy) for dy in R for dx in R if dy in lim and abs(dx) <= lim[dy]]
    if g == GLYPH_WARY:
        return [(dx, dy) for dy in R for dx in R if 4 <= dx * dx + dy * dy <= 9]
    if g == GLYPH_FRIENDLY:
        return [(dx, dy) for dy in R for dx in R
                if (dx == 0 and abs(dy) <= 3) or (dy == 0 and abs(dx) <= 3) or (abs(dx) == 1 and abs(dy) == 1)]
    if g == GLYPH_FOCUS:
        return [(dx, dy) for dy in range(-2, 3) for dx in range(-2, 3) if max(abs(dx), abs(dy)) == 2 and abs(dx) != abs(dy)]
    return []


def glyph_outline(g):
    """18: the 8-neighbours of the shape that are not in it."""
    cs = set(glyph_cells(g))
    out = set()
    for (x, y) in cs:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                c = (x + dx, y + dy)
                if c not in cs:
                    out.add(c)
    return sorted(out, key=lambda c: (c[1], c[0]))


def glyph_rows(g):
    """Rows of the glyph with its outline: F fill, O outline, . nothing."""
    r = 3 if g == GLYPH_FOCUS else 4
    cs, ol = set(glyph_cells(g)), set(glyph_outline(g))
    return ["".join("F" if (dx, dy) in cs else "O" if (dx, dy) in ol else "." for dx in range(-r, r + 1))
            for dy in range(-r, r + 1)]


def luma(c):
    return (299 * c[0] + 587 * c[1] + 114 * c[2]) // 1000


def blend(colour, base, a):
    return tuple((colour[i] * a + base[i] * (16 - a)) // 16 for i in range(3))


def ring_colour(base, colour):
    """18 [r2] contrast: a dark ring where the luma difference is below 48."""
    if abs(luma(base) - luma(colour)) < 48:
        return tuple(v // 2 for v in colour)
    return colour


def hatch(x, y):
    """18: an interior cell is tinted only where (x - y) mod 4 = 0 (floor mod)."""
    return (x - y) % 4 == 0


def core_dot(x, y):
    return x % 2 == 0 and y % 2 == 0


def shown_mood(rows, x, y, region_layer, woodland, n, year):
    """18: the shown row: holding, covering; priority corrupted, hallowed, enchanted; point rows before region rows; id."""
    pri = {1: 0, 3: 1, 2: 2}
    best = None
    for r in rows:
        if holds(r, year) and mood_covers(r, x, y, region_layer, woodland, n):
            k = (pri[r[1]], 1 if r[7] == 0 else 0, r[0])
            if best is None or k < best[0]:
                best = (k, r)
    return best[1] if best else None


# ---------------------------------------------------------------------------------------------------------------------
# Grids (23.4): worldgen/tests/data/creatures/grids.txt
# ---------------------------------------------------------------------------------------------------------------------

SHIPPED_BIOMES = {1: "ocean", 2: "lake", 3: "temperate_forest", 4: "grassland", 5: "marsh", 6: "highland_moor", 7: "alpine",
                  8: "blighted_waste", 9: "heath", 10: "steppe", 11: "wet_woodland", 12: "fen"}


def _opt(v):
    return None if v == "-" else int(v)


def parse_grids(path=GRIDS):
    grids = []
    cur = None
    with open(path, encoding="utf-8") as f:
        for raw in f:
            ln = raw.split("#", 1)[0].strip()
            if not ln:
                continue
            t = ln.split()
            op = t[0]
            if op == "grid":
                cur = dict(name=t[1], lines=[], expect_moods=[], expect_places=[], expect_meta={}, n=16, expect_why=[],
                           expect_t26=[])
                grids.append(cur)
            elif op == "end":
                cur = None
            elif op == "expect":
                if t[1] == "mood":
                    cur["expect_moods"].append(tuple(_opt(v) for v in t[2:]))
                elif t[1] == "place":
                    cur["expect_places"].append(tuple(int(v) for v in t[2:]))
                elif t[1] == "meta":
                    cur["expect_meta"][t[2]] = int(t[3])
                elif t[1] == "why":   # [r2] expect why PID <text to the end of the line>
                    cur["expect_why"].append((int(t[2]), " ".join(t[3:])))
                elif t[1] == "t26":   # [r2] expect t26 GT GID TT TID SITE SETTLEMENT REGION X Y YEAR EVENT | KIND REASON MOOD SITE
                    v = [int(x) for x in t[2:] if x != "|"]
                    cur["expect_t26"].append(((26,) + tuple(v[:11]) + (0, 0), tuple(v[11:])))
            else:
                cur["lines"].append(t)
    return grids


def grid_world(g):
    n = 16
    for t in g["lines"]:
        if t[0] == "n":
            n = int(t[1])
    w = World(n)
    w.E, w.seed = 1000, 1
    w.stages = ["history", "routes", "sites", "marks", "rock", "plans"]
    w.biome_key = dict(SHIPPED_BIOMES)
    w.layers["region"] = [1] * (n * n)
    w.layers["biome"] = [4] * (n * n)
    w.layers["elevation"] = [100] * (n * n)
    w.layers["rock_district"] = [1] * (n * n)
    w.rseed = {1: (0, 0)}
    w.district_char = {1: 0}
    w.race_key = {1: "faerie", 2: "orc"}
    mt, ct, defs = shipped_moods(), shipped_creatures(), {}
    for t in g["lines"]:
        op, a = t[0], t[1:]
        if op == "n":
            pass
        elif op == "e":
            w.E = int(a[0])
        elif op == "seed":
            w.seed = int(a[0])
        elif op == "fill":
            w.layers[a[0]] = [int(a[1])] * (n * n)
        elif op == "rect":
            x0, y0, x1, y1, v = map(int, a[1:])
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    w.layers[a[0]][y * n + x] = v
        elif op == "cell":
            x, y, v = map(int, a[1:])
            w.layers[a[0]][y * n + x] = v
        elif op == "region":
            w.rseed[int(a[0])] = (int(a[1]), int(a[2]))
        elif op == "district":
            w.district_char[int(a[0])] = int(a[1])
        elif op == "civ":
            w.civ_race[int(a[0])] = int(a[1])
        elif op == "god":
            w.god_camp[int(a[0])] = int(a[1])
        elif op == "control":
            w.control.append((int(a[0]), int(a[1]), _opt(a[2]), int(a[3]), int(a[4])))
        elif op == "settlement":
            w.settlements[int(a[0])] = dict(x=int(a[1]), y=int(a[2]), founder_civ=int(a[3]), founded=int(a[4]),
                                            founding_event=int(a[5]), ruined=_opt(a[6]), ruin_event=int(a[7]))
        elif op == "census":
            w.census.setdefault(int(a[0]), []).append((int(a[1]), int(a[2])))
        elif op == "site":
            w.sites[int(a[0])] = dict(kind=int(a[1]), x=int(a[2]), y=int(a[3]), settlement=int(a[4]), origin_year=int(a[5]),
                                      origin_event=int(a[6]), ended=_opt(a[7]), ending_event=int(a[8]), ending=int(a[9]))
        elif op == "dsite":
            w.dsites[int(a[0])] = dict(kind=int(a[1]), x=int(a[2]), y=int(a[3]), settlement=int(a[4]), origin_year=int(a[5]),
                                       origin_event=int(a[6]))
        elif op == "dungeon":
            w.dungeons[int(a[0])] = (int(a[1]), int(a[2]), int(a[3]))
        elif op == "prize":
            w.prizes.append(dict(id=int(a[0]), site=int(a[1]), kind=int(a[2]), subkind=int(a[3]), ref=int(a[4]), source_event=int(a[5])))
        elif op == "artifact":
            w.artifacts[int(a[0])] = dict(god=int(a[1]), kind=int(a[2]))
        elif op == "akind":
            w.akind_class[int(a[0])] = int(a[1])
        elif op == "holding":
            w.holdings.append(dict(artifact=int(a[0]), seq=int(a[1]), **{"from": int(a[2])}, to=_opt(a[3]), state=int(a[4]),
                                   x=int(a[5]), y=int(a[6]), event=int(a[7])))
        elif op == "event":
            w.events[int(a[0])] = Event(int(a[0]), int(a[1]), int(a[2]), int(a[3]), int(a[4]))
        elif op == "part":
            w.events[int(a[0])].parts.append((int(a[1]), a[2], int(a[3]), int(a[4])))
        elif op == "value":
            w.events[int(a[0])].values[a[1]] = int(a[2])
        elif op == "mark":
            w.marks.append(tuple(int(v) for v in a))
        elif op == "faction":
            w.faction_god[int(a[0])] = int(a[1])
        elif op == "road":
            cells = []
            for xy in a[4:]:
                x, y = map(int, xy.split(","))
                cells.append(y * n + x)
            w.roads.append(dict(id=int(a[0]), trace=int(a[1]), ended=_opt(a[2]), ending_event=int(a[3]), cells=cells, frm=0, to=0))
        elif op == "plan":
            w.plans[int(a[0])] = tuple(int(v) for v in a[1:5])
        elif op == "mt":
            mt[a[0]] = int(a[1])
        elif op == "ct":
            ct[a[0]] = int(a[1])
        elif op == "kind":   # [r2] an optional 7th field: quest
            defs[a[0]] = dict(name=a[0], plural=a[0] + "s", noun="a " + a[0], nature=a[1], temper=a[2], might=1,
                              group_min=int(a[3]), group_max=int(a[4]), world_max=int(a[5]), places=[],
                              quest=a[6] if len(a) > 6 else ("guide" if a[2] == "friendly" else "none"))
        elif op == "cause":   # [r2] cause EVENT CAUSE
            w.events[int(a[0])].causes.append(int(a[1]))
        elif op == "kindkey":   # [r2] kindkey EVENT_KIND KEY (L-2's capital setters)
            w.kind_key[int(a[0])] = a[1]
        elif op == "sname":   # [r2] sname SETTLEMENT NAME...
            w.settlement_name[int(a[0])] = " ".join(a[1:])
        elif op == "rname":   # [r2] rname REGION FROM_YEAR|- NAME...: `-` sets region.name
            if a[1] == "-":
                w.region_name0[int(a[0])] = " ".join(a[2:])
            else:
                w.region_names.setdefault(int(a[0]), []).append((int(a[1]), " ".join(a[2:])))
        elif op == "aname":   # [r2] aname ARTIFACT NAME...
            w.artifact_name[int(a[0])] = " ".join(a[1:])
        elif op == "roadends":   # [r2] roadends ROAD FROM_SETTLEMENT TO_SETTLEMENT
            for r in w.roads:
                if r["id"] == int(a[0]):
                    r["frm"], r["to"] = int(a[1]), int(a[2])
        elif op == "rule":
            r = {}
            for kv in a[1:]:
                k, v = kv.split("=", 1)
                if k in ("biomes", "rock", "prize", "sources"):
                    r[k] = v.split("+")
                elif k in ("anchor", "water", "mood", "focus", "camp", "profane"):
                    r[k] = v
                else:
                    r[k] = int(v)
            defs[a[0]]["places"].append(r)
        else:
            fatal("grid %s: unknown line %s" % (g["name"], " ".join(t)))
    for sid in w.settlements:
        w.settlement_name.setdefault(sid, "T%d" % sid)
    for rid in w.rseed:
        w.region_name0.setdefault(rid, "R%d" % rid)
    for aid in w.artifacts:
        w.artifact_name.setdefault(aid, "A%d" % aid)
    w.biome_name = {c: k.replace("_", " ") for c, k in SHIPPED_BIOMES.items()}
    w.dungeon_sites = set(w.dungeons)
    return w, mt, ct, defs


def run_grid(g):
    w, mt, ct, defs = grid_world(g)
    return derive(w, mt, ct, defs)


def grid_failures(g):
    d = run_grid(g)
    out = []
    got_m = [tuple(r) for r in d["land_mood"]]
    if g["expect_moods"] and g["expect_moods"] != got_m:
        out.append("grid %s moods: expected %s, got %s" % (g["name"], g["expect_moods"], got_m))
    if g["expect_places"] or any(k.startswith("creatures.") for k in g["expect_meta"]):
        got_p = [tuple(r) for r in d["creature_place"]]
        if g["expect_places"] != got_p:
            out.append("grid %s places: expected %s, got %s" % (g["name"], g["expect_places"], got_p))
    for pid, txt in g["expect_why"]:
        p = [x for x in d["creature_place"] if x[0] == pid]
        got = why_text(d, p[0]) if p else None
        if got != txt:
            out.append("grid %s why p%d: expected %r, got %r" % (g["name"], pid, txt, got))
    if g["expect_t26"]:
        rows, _sk, _cap = t26_rows(d)
        if rows != g["expect_t26"]:
            out.append("grid %s t26: expected %s, got %s" % (g["name"], g["expect_t26"], rows))
    for k, v in g["expect_meta"].items():
        if d["meta"].get(k) != v:
            out.append("grid %s meta %s: expected %d, got %s" % (g["name"], k, v, d["meta"].get(k)))
    for b in invariants(d):
        if "names a missing event" not in b:   # a grid declares only the events its rules read
            out.append("grid %s: %s" % (g["name"], b))
    return out


# ---------------------------------------------------------------------------------------------------------------------
# Golden file (23.5)
# ---------------------------------------------------------------------------------------------------------------------

GOLDEN_CASES = ([("creatures-small-%d-512" % s, "small", "prizes-small-%d-512" % s) for s in range(5)] +
                [("shipped-%d-1024" % s, "shipped", "shipped-%d-1024" % s) for s in range(2)])


def vector_lines():
    L = ["constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT]
    L += ["constant stream %d %s" % s for s in STREAMS]
    L += ["constant glyph creature %d" % GLYPH_CREATURE, "constant glyph focus %d" % GLYPH_FOCUS,
          "constant glyph wary %d" % GLYPH_WARY, "constant glyph friendly %d" % GLYPH_FRIENDLY,
          "constant tables %s" % " ".join(NEW_TABLES)]
    L += ["code mood %d %s" % kv for kv in sorted(MOOD_WORDS.items())]
    L += ["code source %d %d %s %s" % (s, SOURCE_MOOD[s], SOURCE_KEYS[s - 1], SOURCE_WORDS[s]) for s in range(1, NSOURCES + 1)]
    L += ["code quest %d %s" % (i, v) for i, v in enumerate(QUEST_WORDS)]
    L += ["code nature %d %s" % (i + 1, v) for i, v in enumerate(NATURES)]
    L += ["code temper %d %s" % (i + 1, v) for i, v in enumerate(TEMPERS)]
    L += ["code anchor %d %s" % (i + 1, v) for i, v in enumerate(ANCHORS)]
    L += ["code role %d %s" % (i + 1, v) for i, v in enumerate(ROLES)]
    L += ["code water %d %s" % (i, v) for i, v in enumerate(WATER_WORDS)]
    L += ["code rule_mood %d %s" % (i, v) for i, v in enumerate(RULE_MOOD_WORDS)]
    L += ["code focus %d %s" % (i, v) for i, v in enumerate(FOCUS_WORDS)]
    L += ["code camp %d %s" % (i, v) for i, v in enumerate(CAMP_WORDS)]
    L += ["code profane %d %s" % (i, v) for i, v in enumerate(PROFANE_WORDS)]
    L += ["code prize %d %s" % (i + 1, v) for i, v in enumerate(PRIZE_WORDS)]
    L += ["code rock %d %s" % (i, v) for i, v in enumerate(ROCK_WORDS)]
    L += ["field moods %s %d %d %d" % f for f in MOODS_FIELDS]
    L += ["field creatures %s %d %d %d" % f for f in CREATURES_FIELDS]
    L += ["meta moods %s" % " ".join(moods_meta_keys()), "meta creatures %s" % " ".join(creatures_meta_keys())]
    # the shipped roster's stored rules (kinds by key order; biome codes of the shipped data)
    biome_code = {v: k for k, v in SHIPPED_BIOMES.items()}
    kinds, rules = kind_rows(roster_defs(), biome_code)
    L += ["roster kind %s" % " ".join(map(str, (r[0], r[1]) + tuple(r[5:]))) for r in kinds]
    L += ["roster rule %s" % " ".join(map(str, r)) for r in rules]
    L.append("roster counts kinds %d rules %d undead %d not_hostile %d" % (
        len(kinds), len(rules), sum(1 for k in kinds if k[5] == 3), sum(1 for k in kinds if k[6] != 1)))
    # keyed draws (12): seed 7, the four streams
    for _num, name in STREAMS:
        for key in ((1, 1, 0, 0), (1, 42, 0, 0), (2, 3, 1, 0), (3, 17, 0, 0), (1, 5, 2, 0)):
            L.append("draw 7 %s %d %d %d %d %d" % ((name,) + key + (draw(7, name, *key),)))
    # chance, rad, core, cap, effective weight
    for d, f in ((999, 1000), (1000, 1), (1999, 999), (123456789, 790), (123456789, 789), (0, 0)):
        L.append("chance %d %d %d" % (d, f, 1 if chance(d, f) else 0))
    for base, unit, mx, s in ((4, 50, 16, 100), (4, 50, 16, 500), (4, 50, 16, 1000000), (4, 100, 12, 300), (4, 100, 12, 899),
                              (4, 100, 12, 900)):
        L.append("rad %d %d %d %d %d" % (base, unit, mx, s, rad(base, unit, mx, s)))
    t = shipped_moods()
    for r in (1, 3, 4, 30, 50, 80, 128):
        for s in (1, 2, 3):
            L.append("core %d %d %d" % (r, s, max(1, r * t["blight_core_permille_%d" % s] // 1000)))
    for wm in (0, 1, 2, 3):
        for n in (512, 1024, 1448, 2048, 4096):
            c = cap_of(wm, n)
            L.append("cap %d %d %s" % (wm, n, "none" if c is None else c))
    ct = shipped_creatures()
    for wgt, hit, has in ((600, False, True), (600, False, False), (500, True, True), (500, True, False), (1000, True, False)):
        L.append("weight %d %d %d %d" % (wgt, int(hit), int(has), effective(ct, base_weight(ct, dict(weight=wgt), hit), has)))
    for g in (GLYPH_CREATURE, GLYPH_FOCUS, GLYPH_WARY, GLYPH_FRIENDLY):
        for i, row in enumerate(glyph_rows(g)):
            L.append("glyph %d %d %s" % (g, i, row))
    for t in (1, 2, 3):
        L.append("temper_glyph %d %d fill %d,%d,%d outline %d,%d,%d" % ((t, TEMPER_GLYPH[t]) + TEMPER_COLOURS[t] + TEMPER_OUTLINE[t]))
    for m in (1, 2, 3):
        for base in ((0, 0, 0), (128, 128, 128), (140, 40, 150), (255, 255, 255), (230, 200, 100)):
            rc = ring_colour(base, MOOD_COLOURS[m])
            L.append("mood_draw %d base %d,%d,%d fill %d,%d,%d hatch %d,%d,%d ring %d,%d,%d" % (
                (m,) + base + blend(MOOD_COLOURS[m], base, 4) + blend(MOOD_COLOURS[m], base, 8) + blend(rc, base, 12)))
    for base in ((0, 0, 0), (200, 180, 160)):
        L.append("core_draw base %d,%d,%d %d,%d,%d" % (base + blend(CORE_COLOUR, base, 12)))
    for x, y in ((0, 0), (4, 0), (1, 1), (5, 1), (0, 3), (3, 0), (-1, 3), (2, 2), (2, 3)):
        L.append("hatch %d %d %d core_dot %d" % (x, y, int(hatch(x, y)), int(core_dot(x, y))))
    return L


def golden_text(inputs=INPUTS):
    L = ["# P6-08a creatures of place and land moods: golden vectors (docs/specs/p6-08a-creatures-of-place.md r1, 23.5).",
         "# Written by worldgen/tests/reference/p6_08a_creatures_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.56.0 input worlds (no table of 0.56.0 changes at 0.57.0): creatures-small-S-512 are",
         "# the prizes-small worlds S = 0 to 4 read with worldgen/tests/data/creatures (23.4), shipped-S-1024 the shipped",
         "# worlds S = 0, 1 read with the transcribed roster of 11.1 and the spec's tunings (T-4). `creature_kind_numeric`",
         "# hashes the kind rows without name, plural and noun. Grid results are the `expect` lines of grids.txt."]
    L += vector_lines()
    for g in parse_grids():
        d = run_grid(g)
        L.append("grid %s land_mood %d %s" % (g["name"], len(d["land_mood"]), table_hash(d["land_mood"])))
        L.append("grid %s creature_place %d %s" % (g["name"], len(d["creature_place"]), table_hash(d["creature_place"])))
    for name, tname, inp in GOLDEN_CASES:
        p = os.path.join(inputs, inp + ".db")
        if not os.path.exists(p):
            fatal("missing input world %s (generate it with worldgen-cli %s)" % (p, VERSION_BEFORE))
        mt, ct = tunings_of(tname)
        d = derive(load_world(p), mt, ct, creature_defs(tname))
        bad = invariants(d)
        if bad:
            fatal("%s: the reference's own rows break an invariant: %s" % (name, bad[0]))
        L += world_lines(name, d)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------------------------------------------------
# Identity golden (23.5): `hash --detail` lines and history report hashes of 0.56.0 worlds
# ---------------------------------------------------------------------------------------------------------------------

IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("shipped-2-1024", "shipped", 2, 1024), ("roads-sea-8-512", "roads-sea", 8, 512))
HOOK_TABLES = ("quest_template", "quest_template_param", "quest_hook", "quest_hook_param")
# [r2] 13.4, 28 point 9: the four hooks table lines leave the identity golden; the row lines below take their place
IDENTITY_SKIP = ("file ", "schema ", "table meta ") + tuple("table %s " % t for t in NEW_TABLES + HOOK_TABLES)


def hook_row_lines(path):
    """23.2 item 7 [r2]: the rows of the four hooks tables with templates 1 to 25, as `rows <table> <n> <sha256>`
    (each row its columns joined by `|`, NULL for null, then LF; tables in id, (template, seq), id, (hook, seq) order)."""
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    q = lambda sql: [tuple(r) for r in conn.execute(sql)]   # noqa: E731
    out = []
    for t, sql in (("quest_template", "SELECT * FROM quest_template WHERE id <= 25 ORDER BY id"),
                   ("quest_template_param", "SELECT * FROM quest_template_param WHERE template <= 25 ORDER BY template, seq"),
                   ("quest_hook", "SELECT * FROM quest_hook WHERE template <= 25 ORDER BY id"),
                   ("quest_hook_param", "SELECT p.* FROM quest_hook_param p JOIN quest_hook h ON h.id = p.hook "
                                        "WHERE h.template <= 25 ORDER BY p.hook, p.seq")):
        rows = q(sql)
        out.append("rows %s %d %s" % (t, len(rows), table_hash(rows)))
    conn.close()
    return out


def identity_lines(path, cli):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    out = [ln for ln in r.stdout.splitlines() if not ln.startswith(IDENTITY_SKIP)]
    for level in ("summary", "full"):
        r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True, text=True)
        txt = "\n".join(ln for ln in r.stdout.split("\n") if "generator_version" not in ln)
        out.append("history %s %s" % (level, hashlib.sha256(txt.encode()).hexdigest()))
    return out + hook_row_lines(path)


def identity_text_from_recording(inputs=INPUTS, old=IDENTITY):
    """[r2] The identity golden from the r1 recording (made with worldgen-cli 0.56.0 at 1079e829): the same lines less
    the four hooks table lines, plus the row lines read from the same 0.56.0 input worlds (the 0.56.0 CLI build is
    gone; `hash --detail` lines are deterministic, so filtering is the same as re-recording)."""
    with open(old, encoding="utf-8") as f:
        lines = f.read().splitlines()
    body = [ln for ln in lines if not ln.startswith("#")]
    L = identity_text(inputs, None, header_only=True).rstrip("\n").split("\n")
    for name, _root, _seed, _size in IDENTITY_CASES:
        mine = [ln[len(name) + 1:] for ln in body if ln.startswith(name + " ")]
        mine = [ln for ln in mine if not ln.startswith(IDENTITY_SKIP) and not ln.startswith("rows ")]
        hist = [ln for ln in mine if ln.startswith("history ")]
        rest = [ln for ln in mine if not ln.startswith("history ")]
        L += ["%s %s" % (name, ln) for ln in rest + hist + hook_row_lines(os.path.join(inputs, name + ".db"))]
    return "\n".join(L) + "\n"


def identity_text(inputs=INPUTS, cli=CLI_056, header_only=False):
    L = ["# P6-08a identity golden (docs/specs/p6-08a-creatures-of-place.md 13.4, 20 invariant 2, 23.5; overview 5.2).",
         "# Recorded by the test writer from generator 0.56.0 (schema 32) before the P6-08a change, with worldgen-cli",
         "# 0.56.0 linux-gcc-release built from the p6/08a-tests worktree at 1079e829:",
         "#   shipped-S-1024 (S = 0, 1, 2): generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# then `hash --db <world> --detail` without `file`, `schema`, `table meta` (and the four new tables, absent at",
         "# 0.56.0). Each line: <case> <hash --detail line>, then <case> history <level> <sha256 of `report --history",
         "# --level <level>` without its generator_version line, lines joined by LF>. A 0.57.0 world gives these lines",
         "# once its `table land_mood`, `table creature_kind`, `table creature_rule` and `table creature_place` lines are",
         "# left out. Never re-recorded from a later generator.",
         "# [r2] (spec 13.4, 28 point 9) Re-recorded from the same 0.56.0 worlds without the four hooks table lines",
         "# (quest_template, quest_template_param, quest_hook, quest_hook_param), which T26 moves; in their place",
         "# `<case> rows <table> <n> <sha256>` hashes the rows of templates 1 to 25 (23.2 item 7: each row its columns",
         "# joined by `|`, NULL for null, LF after each; quest_template by id, quest_template_param by (template, seq),",
         "# quest_hook by id, quest_hook_param by (hook, seq) over the hooks of templates 1 to 25)."]
    if header_only:
        return "\n".join(L) + "\n"
    for name, _root, _seed, _size in IDENTITY_CASES:
        for ln in identity_lines(os.path.join(inputs, name + ".db"), cli):
            L.append("%s %s" % (name, ln))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------------------------------------------------
# Roots, check-world, census, selfcheck
# ---------------------------------------------------------------------------------------------------------------------

def make_root(name, dst, base=None):
    """creatures-small: the prizes-small root (P6-04a 20.4) with worldgen/tests/data/creatures's creatures/ and
    derive/{moods,creatures}.toml. `base`: the prizes-small root (default: <OUT>/roots/prizes-small)."""
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    src = base or (os.path.join(REPO, "game", "data") if name == "shipped" else os.path.join(OUT, "roots", "prizes-small"))
    shutil.copytree(src, dst)
    if name == "creatures-small":
        shutil.copytree(os.path.join(DATA_DIR, "creatures"), os.path.join(dst, "creatures"), dirs_exist_ok=True)
        for f in ("moods.toml", "creatures.toml"):
            shutil.copyfile(os.path.join(DATA_DIR, "derive", f), os.path.join(dst, "derive", f))


def check_world(path, tname, data_root=None):
    w = load_world(path)
    mt, ct = tunings_of(tname)
    if data_root:
        mt, ct = tunings_of(data_root)
    if w.stored is not None:   # a 0.57.0 world: the run's tuning from meta (13.3)
        mtm = {n: int(w.meta["moods." + n]) for n in MOODS_NAMES if "moods." + n in w.meta}
        ctm = {n: int(w.meta["creatures." + n]) for n in CREATURES_NAMES if "creatures." + n in w.meta}
        if len(mtm) == len(MOODS_NAMES):
            mt = mtm
        if len(ctm) == len(CREATURES_NAMES):
            ct = ctm
    defs = creature_defs(tname, data_root)
    kin, living = [], []
    if V061:   # P6-09a 14: the run's kin from meta (a 0.61.0 world), else the data root's field; the living monsters
        living = load_kin_living(path)
        if "creatures.kin" in w.meta:
            kin = parse_kin(w.meta["creatures.kin"])
        else:
            kp = os.path.join(data_root or os.path.join(REPO, "game", "data"), "derive", "creatures.toml")
            if os.path.exists(kp):
                with open(kp, "rb") as f:
                    kin = [(r["creature"], r["monster"]) for r in
                           tomllib.load(f).get("derive", {}).get("creatures", {}).get("kin", [])]
    d = derive(w, mt, ct, defs, kin, living)
    bad = []
    if w.stored is not None:
        if tname == "shipped" and not data_root and read_creature_dir(os.path.join(REPO, "game", "data")) is None:
            w.stored["creature_kind"] = [tuple(r) for r in w.stored["creature_kind"]]
            d["creature_kind"] = [k for k in w.stored["creature_kind"]]   # T-4: texts are the engineer's
        bad += compare_tables(w.stored, d)
        for k, v in d["meta"].items():
            if w.meta.get(k) != str(v):
                bad.append("meta %s: stored %s, reference %s" % (k, w.meta.get(k), v))
        p = land_mood_problem(w, w.stored["land_mood"], d["land_mood"], d["meta"])
        if p:
            bad.append("reader: " + p)
        p = creature_place_problem(d["ctx"], w.stored["creature_place"], int(w.meta.get("creatures.friendly_short", "0")))
        if p:
            bad.append("reader: " + p)
        if V061:
            p = cp11_problem(d["ctx"], w.stored["creature_place"], w.meta.get("creatures.kin", ""), living)
            if p:
                bad.append("reader: " + p)
    if w.hooks_stored is not None and w.stored is not None:   # 12a [r2] T26 rows against the stored hooks
        rows, _sk, _cap = t26_rows(d)
        got = [r for r in w.hooks_stored["quest_hook"] if r[1] == 26]
        prm = {}
        for h, seq, v in w.hooks_stored["quest_hook_param"]:
            prm.setdefault(h, []).append(v)
        if [tuple(r[1:]) for r in got] != [r for r, _p in rows]:
            bad.append("t26 rows: stored %s, reference %s" % ([tuple(r[1:]) for r in got], [r for r, _p in rows]))
        elif [tuple(prm.get(r[0], [])) for r in got] != [pr for _r, pr in rows]:
            bad.append("t26 params differ")
        if got and any(r[1] == 26 for r in w.hooks_stored["quest_hook"][:len(w.hooks_stored["quest_hook"]) - len(got)]):
            bad.append("t26 rows are not last")
        tmpl = [r for r in w.hooks_stored["quest_template"] if r[0] == 26]
        if tmpl and tuple(tmpl[0]) != T26_TEMPLATE:
            bad.append("quest_template 26: %s" % (tmpl[0],))
    bad += invariants(d)
    return d, bad


def census(paths, tname, data_root=None):
    rows = []
    for p in paths:
        w = load_world(p)
        mt, ct = tunings_of(data_root or tname)
        d = derive(w, mt, ct, creature_defs(tname, data_root))
        ctx = d["ctx"]
        places = d["creature_place"]
        nat = {k[0]: k[5] for k in ctx.kinds}
        tem = {k[0]: k[6] for k in ctx.kinds}
        dungeons = sorted(w.dungeons)
        occ = {s: occupant_of(w, places, s) for s in dungeons}
        rows.append(dict(name=os.path.basename(p), places=len(places), kinds=len({p_[1] for p_ in places}),
                         wild=sum(1 for p_ in places if p_[2] == 4), floor=d["meta"]["creatures.floor_added"],
                         short=d["meta"]["creatures.floor_short_places"] + d["meta"]["creatures.floor_short_kinds"] + d["meta"]["creatures.floor_short_gentle"],
                         gentle_nofloor=sum(1 for p_ in places if tem[p_[1]] != 1 and p_[13] == 0),
                         undead=sum(1 for p_ in places if nat[p_[1]] == 3),
                         by_kind={k: sum(1 for p_ in places if p_[1] == k) for k in nat},
                         key={k[0]: k[1] for k in ctx.kinds},
                         occupied=sum(1 for s in dungeons if occ[s][0]), dungeons=len(dungeons),
                         mines=[s for s in dungeons if w.dungeons[s][0] == 2], lairs=[s for s in dungeons if w.dungeons[s][0] == 5],
                         mines_empty=sum(1 for s in dungeons if w.dungeons[s][0] == 2 and occ[s][0] == 0),
                         lairs_empty=sum(1 for s in dungeons if w.dungeons[s][0] == 5 and occ[s][0] == 0),
                         moods=len(d["land_mood"]), by_mood=[sum(1 for r in d["land_mood"] if r[1] == m) for m in (1, 2, 3)],
                         block=moods_block(d), bad=len(invariants(d)),
                         friendly=sum(1 for p_ in places if tem[p_[1]] == 3), hearts=sum(1 for p_ in places if p_[3] == 15),
                         corrupt=sum(1 for r in d["land_mood"] if r[1] == 1 and holds(r, w.E)),
                         c15=d["meta"]["moods.corrupt_floor_added"],
                         dark=sum(1 for r in d["land_mood"] if 19 <= r[2] <= 25)))
    n = len(rows)
    out = ["worlds %d" % n]
    if not n:
        return out
    out.append("CT1 invariant failures %d" % sum(r["bad"] for r in rows))
    out.append("CT3 floor short worlds %d; floor applied %d (%d per mille)" % (
        sum(1 for r in rows if r["short"]), sum(1 for r in rows if r["floor"]), permille(sum(1 for r in rows if r["floor"]), n)))
    poorest = min(rows, key=lambda r: (r["places"], r["kinds"], r["name"]))
    out.append("CT3 poorest %s places %d kinds %d" % (poorest["name"], poorest["places"], poorest["kinds"]))
    out.append("CT4 kinds placed median %d" % p50([r["kinds"] for r in rows]))
    total = sum(r["places"] for r in rows)
    keys = rows[0]["key"]
    for k in sorted(keys):
        worlds = sum(1 for r in rows if r["by_kind"].get(k, 0))
        share = permille(sum(r["by_kind"].get(k, 0) for r in rows), total)
        out.append("CT4 kind %s worlds %d share_permille %d" % (keys[k], worlds, share))
    out.append("CT5 mines empty %d/%d lairs empty %d/%d dungeons occupied %d/%d" % (
        sum(r["mines_empty"] for r in rows), sum(len(r["mines"]) for r in rows), sum(r["lairs_empty"] for r in rows),
        sum(len(r["lairs"]) for r in rows), sum(r["occupied"] for r in rows), sum(r["dungeons"] for r in rows)))
    out.append("CT6 undead places %d of %d" % (sum(r["undead"] for r in rows), total))
    out.append("CT8 places median %d wild median %d" % (p50([r["places"] for r in rows]), p50([r["wild"] for r in rows])))
    out.append("CT9 worlds with a gentle place without the floor %d" % sum(1 for r in rows if r["gentle_nofloor"]))
    out.append("MT1 corrupted %d enchanted %d hallowed %d worlds" % tuple(sum(1 for r in rows if r["by_mood"][m]) for m in range(3)))
    cov = [r["block"][8].split(" = ")[1].split("/") for r in rows]
    out.append("MT2 covered any median %d enchanted median %d" % (p50([int(c[3]) for c in cov]), p50([int(c[1]) for c in cov])))
    pm = min(rows, key=lambda r: (r["moods"], r["name"]))
    out.append("MT3 poorest %s moods %d by_mood %s" % (pm["name"], pm["moods"], "/".join(map(str, pm["by_mood"]))))
    out.append("CT11 friendly places 0/1/2 worlds %d/%d/%d" % tuple(sum(1 for r in rows if r["friendly"] == k) for k in (0, 1, 2)))
    out.append("CT12 worlds with a heart place %d; heart places %d" % (sum(1 for r in rows if r["hearts"]), sum(r["hearts"] for r in rows)))
    out.append("MT4 corrupted rows at E poorest %d median %d; worlds with C15 %d; worlds with a dark source %d" % (
        min(r["corrupt"] for r in rows), p50([r["corrupt"] for r in rows]), sum(1 for r in rows if r["c15"]),
        sum(1 for r in rows if r["dark"])))
    return out


def selfcheck(inputs=INPUTS):
    fails = []

    def ok(c, msg):
        if not c:
            fails.append(msg)
    ok(len(MOODS_FIELDS) == 31, "moods fields (L-1, r2)")
    ok(len(CREATURES_FIELDS) == 30, "creatures fields (L-1, r2)")
    ok(len(moods_meta_keys()) == 37 and len(creatures_meta_keys()) == 35, "meta key counts 37 and 35")
    ok(creatures_friendly(dict(shipped_creatures(), friendly_min=3)) == ["friendly_min 3 is above friendly_max 2"],
       "creatures_friendly message")
    ok(tuning_messages(MOODS_FIELDS, shipped_moods()) == [] and moods_radii(shipped_moods()) == [], "shipped moods pass")
    ok(tuning_messages(CREATURES_FIELDS, shipped_creatures()) == [], "shipped creatures pass")
    mt_s, ct_s = tunings_of("small")
    ok(tuning_messages(MOODS_FIELDS, mt_s) == [] and moods_radii(mt_s) == [], "small moods pass")
    ok(tuning_messages(CREATURES_FIELDS, ct_s) == [], "small creatures pass")
    bad = dict(shipped_moods(), fae_town_base=20, temple_base=13, blight_core_permille_1=400, blight_core_permille_2=300)
    ok(moods_radii(bad) == ["fae_town_base 20 is above fae_town_max 16", "temple_base 13 is above temple_max 12",
                            "blight_core_permille_1 400 is above blight_core_permille_2 300"], "moods_radii messages")
    bad2 = dict(shipped_moods(), blight_core_permille_2=500)
    ok(moods_radii(bad2) == ["blight_core_permille_2 500 is above blight_core_permille_3 450"], "moods_radii _2 above _3")
    biome_code = {v: k for k, v in SHIPPED_BIOMES.items()}
    ok(len(ROSTER) == 29, "29 kinds")
    ok(sum(1 for r in ROSTER if r[3] == "friendly") == 4 and all((r[3] == "friendly") == (r[8] != "none") for r in ROSTER),
       "four friendly kinds, each with a quest")
    ok(creature_messages(roster_defs(), biome_code) == [], "the roster passes 10.4: %s" % creature_messages(roster_defs(), biome_code)[:3])
    small = read_creature_dir(DATA_DIR)
    ok(small is not None and len(small) == 6, "six fixture kinds")
    ok(sum(1 for v in (small or {}).values() if v.get("temper") == "friendly") == 3, "three friendly fixture kinds (23.4)")
    ok(creature_messages(small, biome_code) == [], "fixture passes 10.4: %s" % creature_messages(small or {}, biome_code)[:3])
    _k, rr = kind_rows(small, biome_code)
    used_anchor = {r[2] for r in rr}
    ok(used_anchor == set(range(1, 16)), "fixture uses every anchor: %s" % sorted(used_anchor))
    ok({r["mood"] for r in (rule_dict(x) for x in rr) if r["anchor"] == 15} >= {2, 3, 4}, "a heart rule per mood (23.4)")
    ok(any(rule_dict(x)["sources"] for x in rr), "fixture uses filter sources")
    rd = [rule_dict(r) for r in rr]
    for col, absent in (("biomes", 0), ("rock", 0), ("timber_min", 0), ("prize", 0), ("strength_min", 0)):
        ok(any(r[col] != absent for r in rd), "fixture uses filter %s" % col)
    ok(any(r["height_min"] != -1000 or r["height_max"] != 5000 for r in rd), "fixture uses height")
    for col, n in (("water", 6), ("mood", 6), ("focus", 4), ("camp", 5), ("profane", 3)):
        ok({r[col] for r in rd} >= set(range(1, n)), "fixture uses every %s value: %s" % (col, sorted({r[col] for r in rd})))
    # every 10.4 message alone
    one = {"k": dict(name="K", plural="ks", noun="a k", nature="beast", temper="hostile", might=1, group_min=3, group_max=2,
                     places=[dict(anchor="tomb", weight=1, height_min=10, height_max=5, biomes=["nowhere"], focus="ring",
                                  prize=["coin"], camp="evil", profane="yes", strength_min=4, min_cells=3),
                             dict(anchor="wild", weight=2), dict(anchor="wild", weight=3, water="dry"),
                             dict(anchor="shrine", weight=1, prize=["coin"])])}
    msgs = creature_messages(one, dict(biome_code, highcode=63) if False else biome_code)
    want = ["k: group_min 3 is above group_max 2", "k: places[0]: height_min 10 is above height_max 5",
            "k: places[0]: biome nowhere is not a biome", "k: places[0]: focus needs mood enchanted",
            "k: places[0]: camp needs a temple, shrine, sanctum or relic anchor", "k: places[0]: profane needs a shrine anchor",
            "k: places[0]: strength_min needs a battlefield, barrow or mine anchor", "k: places[0]: min_cells needs the wild anchor",
            "k: places[2]: two rules of one anchor with the same filters", "k: places[3]: prize needs a dungeon anchor"]
    ok(msgs == want, "10.4 messages: %s" % msgs)
    two = {"k": dict(name="K", plural="ks", noun="k", nature="beast", temper="hostile", might=1, group_min=1, group_max=1,
                     quest="cure", places=[dict(anchor="tomb", weight=1, sources=["curse"]),
                                           dict(anchor="heart", weight=1, sources=["nowhere"])]),
           "f": dict(name="F", plural="fs", noun="an f", nature="fey", temper="friendly", might=1, group_min=1, group_max=1,
                     places=[dict(anchor="heart", weight=1)])}
    msgs2 = creature_messages(two, biome_code)
    want2 = ["f: a friendly kind needs a quest", "k: noun must begin with a, an or the", "k: quest needs temper friendly",
             "k: places[0]: sources needs the heart anchor", "k: places[1]: source nowhere is not a source"]
    ok(msgs2 == want2, "r2 data messages: %s" % msgs2)
    hi = creature_messages({"k": dict(group_min=1, group_max=1, places=[dict(anchor="wild", weight=1, biomes=["x"])])}, {"x": 63})
    ok(hi == ["k: places[0]: biome x has code 63 above 62"], "biome code above 62: %s" % hi)
    # glyphs
    ok([len(glyph_cells(g)) for g in (GLYPH_CREATURE, GLYPH_FOCUS, GLYPH_WARY, GLYPH_FRIENDLY)] == [16, 12, 20, 17],
       "glyph cell counts: %s" % [len(glyph_cells(g)) for g in (GLYPH_CREATURE, GLYPH_FOCUS, GLYPH_WARY, GLYPH_FRIENDLY)])
    # grids
    for g in parse_grids():
        fails += grid_failures(g)
    # scalar cover vs masks on a grid
    g = parse_grids()[0]
    d = run_grid(g)
    ctx = d["ctx"]
    rl, wl = ctx.w.layers["region"], ctx.cells.woodland.ravel()
    for r in d["land_mood"]:
        m = row_mask(r, ctx.cells).ravel()
        for i in range(ctx.w.N * ctx.w.N):
            if bool(m[i]) != mood_covers(r, i % ctx.w.N, i // ctx.w.N, rl, wl, ctx.w.N):
                fails.append("cover mask and mood_covers disagree at md%d cell %d" % (r[0], i))
                break
    # world cases, when the inputs exist
    for name, tname, inp in GOLDEN_CASES[:2]:
        p = os.path.join(inputs, inp + ".db")
        if os.path.exists(p):
            _d, b = check_world(p, tname)
            fails += ["%s: %s" % (name, x) for x in b[:5]]
    if os.path.exists(GOLDEN):
        with open(GOLDEN, encoding="utf-8") as f:
            have = f.read()
        want_v = "\n".join(vector_lines())
        ok(want_v in have, "golden vector lines are current")
    for f in fails:
        print("FAIL " + f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    opt = lambda k, dflt=None: argv[argv.index(k) + 1] if k in argv else dflt   # noqa: E731
    inputs = opt("--inputs", INPUTS)
    if "--061" in argv:   # P6-09a 14: the give-way rule, CP11 and the two meta keys
        use_061()
        argv = [a for a in argv if a != "--061"]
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
        print("\n".join(vector_lines()))
        return 0
    if cmd == "grids":
        bad = 0
        for g in parse_grids():
            fl = grid_failures(g)
            bad += len(fl)
            d = run_grid(g)
            print("grid %s: %d moods, %d places%s" % (g["name"], len(d["land_mood"]), len(d["creature_place"]),
                                                    "" if not fl else " FAIL"))
            for f in fl:
                print("  " + f)
            if "-v" in argv:
                for r in d["land_mood"]:
                    print("  mood", " ".join("-" if v is None else str(v) for v in r))
                for r in d["creature_place"]:
                    print("  place", " ".join(map(str, r)))
                for k in sorted(d["meta"]):
                    if k.endswith(MOODS_META_EXTRA + CREATURES_META_EXTRA):
                        print("  meta", k, d["meta"][k])
        return 1 if bad else 0
    if cmd == "identity":
        if "--from-recording" in argv:   # [r2] filter the 0.56.0 recording and add the row lines (28 point 9)
            txt = identity_text_from_recording(inputs)
        else:
            txt = identity_text(inputs, opt("--cli", CLI_056))
        if "--check" in argv:
            with open(IDENTITY, encoding="utf-8") as f:
                same = f.read() == txt
            print("identity %s" % ("matches" if same else "DIFFERS"))
            return 0 if same else 1
        with open(IDENTITY, "w", encoding="utf-8", newline="\n") as f:
            f.write(txt)
        print("wrote %s" % IDENTITY)
        return 0
    if cmd == "make-root":
        make_root(argv[1], argv[2], opt("--base"))
        return 0
    if cmd in ("check-world", "dump"):
        d, bad = check_world(argv[1], opt("--tuning", "shipped"), opt("--data"))
        if cmd == "dump":
            for t in NEW_TABLES:
                for r in d[t]:
                    print(t, "|".join("NULL" if v is None else str(v) for v in r))
            print("\n".join(moods_block(d) + creatures_block(d)))
            for k in sorted(d["meta"]):
                print("meta %s %s" % (k, d["meta"][k]))
            return 0
        for b in bad:
            print(b)
        print("check-world %s: %d problems (%d moods, %d places)" % (argv[1], len(bad), len(d["land_mood"]), len(d["creature_place"])))
        return 1 if bad else 0
    if cmd == "creatures-lines":   # 17.1 [r2] what `report --creatures` prints
        d, _bad = check_world(argv[1], opt("--tuning", "shipped"), opt("--data"))
        print("\n".join(creatures_lines(d)))
        return 0
    if cmd == "census":
        paths = sorted(os.path.join(argv[1], f) for f in os.listdir(argv[1]) if f.endswith(".db"))
        print("\n".join(census(paths, opt("--tuning", "shipped"), opt("--data"))))
        return 0
    if cmd == "selfcheck":
        return selfcheck(inputs)
    print(__doc__)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Fatal as e:
        print("fatal: %s" % e)
        sys.exit(3)
