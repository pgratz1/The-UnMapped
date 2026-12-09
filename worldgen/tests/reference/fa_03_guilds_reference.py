#!/usr/bin/env python3
"""Reference of FA-03 "The six guilds" (docs/specs/fa-03-guilds.md r1, generator 0.37.0, schema 18, history report
format v18), written by the test writer from the spec alone, without the engineer's branch.

What it holds (section numbers of the spec in the comments):
  - the arithmetic and the decisions of the rules as pure functions: sides and the effective side (1), the founding
    windows, the founding test and its draw, the founder candidates, their order and their places (2, 4.1 to 4.3),
    the names (4.6), the closings (5.1), growth (5.3), the link list and link codes (5.4), the house move's `how` (6),
    the driving-out motive and chance (7), the tellings (11.1), the quiet-step chance (1 "Draws");
  - the data of 10.2 (the six definitions, shipped), the data checks with their messages, the tuning of 10.4 (bounds,
    shipped values, code defaults, the check `guilds_spread`) and the fixture tunings `guilds-small`, `guilds-forced`
    and `zero` (worldgen/tests/data/guilds/, written by `fixtures`);
  - the catalogue rows of kinds 132 to 135 (11.1), their templates, salience and summary flags (11.2), the streams
    143 to 150 (10.1);
  - on the rows of a world file (or a fixture's rows): the reader checks G1 to G12 of 12.2 with their messages, the
    invariants of 15 that rows show (1, 2, 3 to 7 in their row parts, 8, 9, 10), the stats of 13.1 item 7, the
    [guilds] block and the realm `guilds:` line (13.1 items 2, 3), the house's [sites] head (item 4), and the timeline
    reads of 13.2;
  - `check-world --replay`: the draw-level replay (reading F-T1): every event of 132 to 135 whose rule draws is
    checked against its keyed draw at its year with the world's seed and the spec's chance (4.1 before the late year,
    5.3, 5.4 spread and word, 7 with the motive's factor), and every rule that must not draw (late founding, 5.2, 8,
    6) is checked for its preconditions on the rows;
  - (integration part 3) the whole-world replay: `Guilds`, the rules of 3 to 8 as a subsystem of the Python chain
    (p3_conflict_reference.World, after the pantheon), installed on every 0.37.0 history run by fa_03_serve; with
    it `check-world --replay` recomputes every history table from the geography and compares it with the file, and
    `golden --inputs DIR` records 18.3's world cases (readings F-T28 to F-T39 of docs/reviews/fa-03-tests-notes.md).

Commands (from the repository root):
  python3 -B worldgen/tests/reference/fa_03_guilds_reference.py self-test       formulas, data, rows checks by hand
  python3 -B worldgen/tests/reference/fa_03_guilds_reference.py fixtures        writes and checks the tuning fixtures
  python3 -B worldgen/tests/reference/fa_03_guilds_reference.py check-world DB [DB ...] [--tuning NAME]
                         [--replay] [--data ROOT]   rows (G1 to G12, 15); --replay: the draw-level checks of F-T1
                         and the whole-world replay, table for table. NAME is the
                         tuning the world was generated with: shipped (default), guilds-small, guilds-forced or zero
  python3 -B worldgen/tests/reference/fa_03_guilds_reference.py golden [PATH|-] [--inputs DIR]
                         DIR/<case>.db: the worlds of 18.3's cases (geography and params; the history is replayed)
  python3 -B worldgen/tests/reference/fa_03_guilds_reference.py vectors NAME    prints one vector's lines
"""

import hashlib
import os
import re
import sqlite3
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import p3_names_reference as pnr  # noqa: E402

VERSION = "0.37.0"
SCHEMA = 18
HEADER = "# worldgen history v18"
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "fa-03-guilds.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "guilds")
CIV, SETTLEMENT, FIGURE, FACTION, SITE = 3, 4, 6, 7, 9
GUILD_KIND, HOUSE_KIND, FOUNDER_ROLE = 2, 8, 9
ABANDONED = 7
ONE = 1 << 32

# 10.1: streams 143 to 150, in this order (150 in all)
STREAMS = ("hist.guilds.found", "hist.guilds.place", "hist.guilds.name", "hist.guilds.house_name",
           "hist.guilds.grow", "hist.guilds.spread", "hist.guilds.word", "hist.guilds.drive")
STREAM_COUNT = 150
KIND_COUNT = 135

# 11.1: kinds 132 to 135 (caused 1): id, key, region_use, settlement_use, roles (role, type, min, max), values
KINDS = (
    (132, "guild_founded", 1, 1, (("guild", FACTION, 1, 1), ("founder", FIGURE, 1, 1), ("civilization", CIV, 1, 1),
                                  ("settlement", SETTLEMENT, 1, 1), ("site", SITE, 1, 1)),
     (("fit", 0, 8), ("renegade", 0, 1), ("guild_kind", 1, 6), ("telling", 0, 2))),
    (133, "chapter_opened", 1, 1, (("guild", FACTION, 1, 1), ("civilization", CIV, 1, 1),
                                   ("settlement", SETTLEMENT, 1, 1), ("from", CIV, 0, 1)),
     (("how", 0, 4), ("link", 0, 3), ("telling", 0, 2))),
    (134, "guild_driven_out", 0, 0, (("civilization", CIV, 1, 1), ("guild", FACTION, 1, 1)),
     (("motive", 0, 2), ("chapters", 1, None), ("telling", 0, 2))),
    (135, "guild_house_moved", 1, 1, (("guild", FACTION, 1, 1), ("civilization", CIV, 1, 1),
                                      ("settlement", SETTLEMENT, 1, 1), ("site", SITE, 1, 1), ("former", SITE, 1, 1),
                                      ("from_settlement", SETTLEMENT, 1, 1)),
     (("how", 0, 2), ("opened", 0, 1), ("telling", 0, 2))),
)
KEY = {k[0]: k[1] for k in KINDS}
K = {k[1]: k[0] for k in KINDS}
SALIENCE = {132: 60, 133: 10, 134: 55, 135: 45}
SUMMARY = {132: True, 133: False, 134: True, 135: True}
TEMPLATES = {
    132: "{telling?In|At|Within} {settlement} of {civilization}{civilization:under}, {founder} founded {guild}"
         "{fit?, gathering the veterans of its campaigns|, gathering the hunters of monsters|, from among the students "
         "of its tower|, in the bitterness of exile|, far from home|, an outlaw with blood on its hands|, with the "
         "butchers of its wars|, cast out by a dark ruler|}{renegade?, a renegade among its own people|}.",
    133: "{guild} {how?opened a further house|came|was heard of by word and came|followed the court and opened a "
         "house|had a house by the end of the age} in {settlement} of {civilization}{@causes:trade_opened=the roads "
         "of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty| along |}.",
    134: "{motive?Under a just ruler|Its ruler's heart darkened|At war with the realm that founded it}, "
         "{civilization}{civilization:under} {telling?drove out|banished|closed the houses of} {guild}.",
    135: "{guild} {how?left the ruins of|left|was driven from} {from_settlement} and {telling?raised a new house|moved "
         "its house|made its seat} in {settlement} of {civilization}.",
}

# 2: founder kinds (fit codes) and the report's fit words (13.1 item 2)
FIT_KEYS = ("general", "hero", "tower_caster", "exiled_claimant", "exile", "forsworn", "butcher", "deed_exile",
            "recorded")
FIT = {k: i for i, k in enumerate(FIT_KEYS)}
FIT_WORDS = ("a general", "a hero", "a caster of a tower", "a claimant in exile", "an exile", "a forsworn hero",
             "a butcher", "an exile of a dark deed", "a founder of record")
FIT_ROLES = {0: (3,), 1: (4,), 2: (5,), 3: (2,), 4: (2, 3, 4), 5: (4,), 6: (3,), 7: (3, 4), 8: (9,)}   # 12.2 G9
AGES = ("general", "hero", "caster")
AGE_RECORD = {"general": 3, "hero": 4, "caster": 5}   # 3.2 raise_founder's age records
SIDE_WORDS = ("both", "bright", "dark")              # 13.2 guild_side_word
HOW_WORDS = ("grown", "along a link", "by word", "at the capital", "at the end of the age")

# 10.2 shipped (interim): the six definitions
GUILDS = (
    dict(order=1, key="company", title="Company of arms", noun="company", side="bright",
         work="Fighting for hire, guarding, hunting monsters", hidden=0, founders=("general", "hero"),
         founder_ages="general", min_kind=3, open_permille=200, late_permille=650,
         forms=("The Company of the {emblem}", "The {emblem} Company", "The Free Company of {place}"),
         house_forms=("The Hall of the {emblem}", "The {emblem} Hall"),
         emblems=("Grey Shield", "Iron Banner", "Red Lance", "Silver Spur", "Broken Spear", "White Hart", "Black Boar",
                  "Golden Helm")),
    dict(order=2, key="college", title="College of mages", noun="college", side="bright",
         work="Study and teaching of magic, spell research", hidden=0, founders=("tower_caster",),
         founder_ages="caster", min_kind=4, open_permille=250, late_permille=700,
         forms=("The College of the {emblem}", "The {emblem} College", "The Collegium of {place}"),
         house_forms=("The House of the {emblem}", "The {emblem} Schola"),
         emblems=("Seventh Star", "Silver Key", "Open Eye", "Azure Flame", "Quiet Lamp", "Ninefold Ring", "White Quill",
                  "Moon Gate")),
    dict(order=3, key="warband", title="War band", noun="band", side="dark",
         work="Fighting for hire, raiding, hunting monsters", hidden=0, founders=("general", "hero"),
         founder_ages="general", min_kind=3, open_permille=200, late_permille=650,
         forms=("The {emblem} Band", "The Horde of the {emblem}", "The {emblem} Warband"),
         house_forms=("The {emblem} Pit", "The Camp of the {emblem}"),
         emblems=("Red Fang", "Broken Skull", "Black Hand", "Bloody Axe", "Iron Tusk", "Burning Eye", "Crow Banner",
                  "Gnawed Bone")),
    dict(order=4, key="coven", title="Dark college", noun="coven", side="dark",
         work="Study of dark magic, curses and binding", hidden=0, founders=("tower_caster",),
         founder_ages="caster", min_kind=4, open_permille=250, late_permille=700,
         forms=("The Coven of the {emblem}", "The {emblem} Circle", "The Black School of {place}"),
         house_forms=("The {emblem} Hollow", "The Den of the {emblem}"),
         emblems=("Withered Hand", "Green Flame", "Hollow Moon", "Bone Crown", "Weeping Eye", "Seventh Curse",
                  "Smoking Mirror", "Grey Rot")),
    dict(order=5, key="thieves", title="Thieves' guild", noun="guild", side="both",
         work="Theft, smuggling, information", hidden=1, founders=("exiled_claimant", "exile"),
         founder_ages="hero", min_kind=3, open_permille=300, late_permille=750,
         forms=("The {emblem}", "The Brotherhood of the {emblem}", "The {emblem} of {place}"),
         house_forms=("The {emblem} Cellar", "The Back Room of the {emblem}"),
         emblems=("Velvet Glove", "Quiet Feet", "Open Door", "Grey Cloak", "Silent Key", "Crooked Coin", "Night Market",
                  "Soft Step")),
    dict(order=6, key="assassins", title="Assassins' guild", noun="guild", side="both",
         work="Killing for pay", hidden=1, founders=("forsworn", "butcher", "deed_exile"),
         founder_ages="hero", min_kind=4, open_permille=350, late_permille=800,
         forms=("The {emblem}", "The House of the {emblem}", "The {emblem} Brotherhood"),
         house_forms=("The {emblem} Hall", "The Quiet House of the {emblem}"),
         emblems=("Black Lily", "Silent Blade", "Last Breath", "Red Thread", "Pale Hand", "Hidden Thorn", "Cold Kiss",
                  "Long Night")),
)
SIDE_CODE = {"both": 0, "bright": 1, "dark": 2}
CULTURE_FORMS = {"dwarven": {"company": ("The {emblem} Hammers", "The Company of the {emblem}")},
                 "elven": {"college": ("The {emblem} Conclave", "The College of the {emblem}")}}   # 10.3 shipped

# 10.4: (field, lo, hi, shipped, code default); the record drive_motive_permille {just, dark, war}
MOTIVE_KEYS = ("just", "dark", "war")
FIELDS = (
    ("enabled", 0, 1, 1, 0),
    ("found_permille", 0, 1000, 4, 0),
    ("founder_skill_min", 0, 1000000, 780, 0),
    ("founder_battles_min", 0, 1000, 3, 0),
    ("founder_slain_min", 0, 1000, 1, 0),
    ("grow_permille", 0, 1000, 8, 0),
    ("realm_chapters_max", 1, 16, 3, 1),
    ("reopen_years", 0, 10000, 100, 0),
    ("spread_permille", 0, 1000, 12, 0),
    ("spread_step_max", 1, 16, 2, 1),
    ("word_permille", 0, 1000, 2, 0),
    ("word_years", 0, 10000, 300, 0),
    ("drive_permille", 0, 1000, 2, 0),
    ("drive_motive_permille", 0, 4000, (1000, 2000, 1500), (1000, 1000, 1000)),
    ("return_years", 0, 10000, 300, 0),
)
FIELD_NAMES = tuple(f[0] for f in FIELDS)
STATS_KEYS = ("guilds_founded", "guilds_by_fit", "guilds_renegade", "guild_founding_last_500", "guild_chapters_opened",
              "chapters_by_how", "guild_chapters_at_end", "guild_realms_at_end", "guild_capitals_held",
              "guilds_driven_out", "guild_houses_moved", "guild_events")

# 10.4 fixture tunings: edits over the shipped values, and every definition's windows (the fixture lines
# `guild_open_permille` and `guild_late_permille`, applied to the six `guild` definitions)
SMALL_EDITS = dict(found_permille=200, grow_permille=200, spread_permille=300, word_permille=100, word_years=20,
                   drive_permille=300, return_years=50, reopen_years=10)
SMALL_WINDOWS = (50, 300)
FORCED_EDITS = dict(found_permille=1000, drive_permille=1000, founder_skill_min=0)

# 18.3 golden world cases, computed by the whole-world replay (integration part 3; F-T1's draw-level replay before)
GOLDEN_CASES = [("guilds-small-%d-512" % s) for s in range(10)] + \
    ["guilds-forced-0-512", "zero-0-512", "renegade-0-512", "shipped-42-1024"]
# name -> (tuning, races or None): renegade is guilds-small with --races human,elf (18.3)
CASE_TUNING = dict({n: ("guilds-small", None) for n in GOLDEN_CASES if n.startswith("guilds-small")},
                   **{"guilds-forced-0-512": ("guilds-forced", None), "zero-0-512": ("zero", None),
                      "renegade-0-512": ("guilds-small", "human,elf"), "shipped-42-1024": ("shipped", None)})


# ---------------------------------------------------------------------------
# FA-03a guild follow-ups (docs/specs/fa-03a-guild-followups.md r1; generator 0.38.0, schema 18, report v19).
# use_038() rebinds the module's 0.37.0 constants to these and switches the rules of 1.1 to 1.6 on (the flag FA03A);
# unuse_038() restores 0.37.0. Readings: docs/reviews/fa-03a-tests-notes.md (R-T1 ...).
# ---------------------------------------------------------------------------

FA03A = False          # the 0.38.0 rules (use_038)
FA03A_HOUSE = True     # 1.5; a verification switch only (False: FA-03 6's choice), never off in a 0.38.0 run
FA03A_JOIN = True      # 1.6 item 2; a verification switch only (False: FA-03 4.6's " of ")
VERSION_038 = "0.38.0"
HEADER_038 = "# worldgen history v19"
STREAMS_038 = STREAMS + ("hist.guilds.record_year", "hist.guilds.return")   # 2.2: 151, 152
SUMMARY_GUILD_PINNED = 12                                                   # 4.2
OCC_WORDS = ("war_end", "fallen_city", "pestilence", "monsters", "cult_put_down", "trade", "dark_reign",
             "throne_disputed")                                             # 1.1: classes 1 to 8
# 1.1: kind key -> (class, the roles that must name c); kind ids in the comments
OCC_KINDS = {
    "peace": (1, ("winner", "loser")),                      # 27
    "war_won": (1, ("winner", "loser")),                    # 34
    "truce": (1, ("parties",)),                             # 28
    "sacked": (2, ("attacker", "defender")),                # 25
    "settlement_captured": (2, ("attacker", "defender")),   # 26
    "plague_outbreak": (3, ("civilization",)),              # 37
    "famine": (3, ("civilization",)),                       # 11
    "monster_raid": (4, ("civilization",)),                 # 48
    "settlement_overrun": (4, ("civilization",)),           # 49
    "divine_monster": (4, ("civilization",)),               # 103
    "cult_suppressed": (5, ("civilization",)),              # 108
    "trade_opened": (6, ("partner_a", "partner_b")),        # 72
    "artifact_corrupted": (7, ("civilization",)),           # 117
    "tyranny": (7, ("civilization",)),                      # 120
    "succession_disputed": (8, ("civilization",)),          # 81
}
OCC_KIND_IDS = {"peace": 27, "war_won": 34, "truce": 28, "sacked": 25, "settlement_captured": 26,
                "plague_outbreak": 37, "famine": 11, "monster_raid": 48, "settlement_overrun": 49,
                "divine_monster": 103, "cult_suppressed": 108, "trade_opened": 72, "artifact_corrupted": 117,
                "tyranny": 120, "succession_disputed": 81}
# 3.3: kinds 132 to 135 at 0.38.0 (132 values occasion and band, 133 how 0-5, 134 role settlement)
KINDS_038 = (
    (132, "guild_founded", 1, 1, KINDS[0][4], KINDS[0][5] + (("occasion", 0, 8), ("band", 0, 8))),
    (133, "chapter_opened", 1, 1, KINDS[1][4], (("how", 0, 5), ("link", 0, 3), ("telling", 0, 2))),
    (134, "guild_driven_out", 0, 0, KINDS[2][4] + (("settlement", SETTLEMENT, 1, None),), KINDS[2][5]),
    KINDS[3],
)
SALIENCE_038 = {132: 60, 133: 10, 134: 65, 135: 45}   # 4.2: 134 55 -> 65
TEMPLATES_038 = {
    132: "{occasion?|When the war was done, |After a city fell, |As plague and hunger walked the land, |With monsters "
         "preying on the land, |As a cult was put down, |On the new roads of trade, |Under a darkened reign, |While the "
         "throne stood in dispute, }{telling?in|at|within} {settlement} of {civilization}{civilization:under}, {founder} "
         "founded {guild}{fit?|, gathering the hunters of monsters|, from among the students of its tower|, in the "
         "bitterness of exile|, far from home|, an outlaw with blood on its hands|, with the butchers of its wars|, cast "
         "out by a dark ruler|}{band?|, gathering the veterans of its campaigns|, gathering the reavers of its war-host|, "
         "gathering sellswords and wardens of the roads|, gathering scholars of the art|, gathering raiders who would "
         "follow no chief|, gathering those who dabbled in curses|, gathering cutpurses and fences|, gathering knives "
         "for hire}{renegade?, a renegade among its own people|}.",   # R-T13: 3.3 prints {renegade?|, ...}, which
    # renders the clause for renegade 0 (P3-04 8.4: two words are w0 for 1, w1 otherwise); the 0.37.0 order is kept
    133: "{guild} {how?opened a further house in|came to|was heard of by word and came to|followed the court and opened "
         "a house in|had a house by the end of the age in|returned to} {settlement} of {civilization}{@causes:trade_opened="
         "the roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty| along |}{how?||||"
         "|, long after it was driven out}.",
    134: "{motive?Under a just ruler|Its ruler's heart darkened|At war with the realm that founded it}, {civilization}"
         "{civilization:under} {telling?drove out|banished|closed the houses of} {guild} {telling?from|from|in} "
         "{settlement:all}.",
    135: TEMPLATES[135],
}
# 3.1: drive_permille removed; drive_ppm, record_span_permille, record_margin_years, occasion_years, return_permille
# appended after return_years; shipped (interim) drive_motive_permille {30, 2000, 600}, founder_slain_min 1
FIELDS_038 = tuple((("drive_motive_permille", 0, 4000, (30, 2000, 600), (1000, 1000, 1000))
                    if f[0] == "drive_motive_permille" else f) for f in FIELDS if f[0] != "drive_permille") + (
    ("drive_ppm", 0, 1000000, 1000, 0),
    ("record_span_permille", 0, 1000, 300, 0),
    ("record_margin_years", 0, 1000, 50, 0),
    ("occasion_years", 0, 1000, 100, 0),
    ("return_permille", 0, 1000, 100, 0),
)
# the shipped values of 3.1 that change at 0.38.0 (applied over a 0.37.0 root's values: shipped_over_037)
SHIPPED_CHANGES_038 = dict(drive_ppm=1000, record_span_permille=300, record_margin_years=50, occasion_years=100,
                           return_permille=100, drive_motive_permille=dict(just=30, dark=2000, war=600),
                           founder_slain_min=1)
NEW_FIELDS_038 = ("drive_ppm", "record_span_permille", "record_margin_years", "occasion_years", "return_permille")
STATS_KEYS_038 = STATS_KEYS + ("guild_occasions", "guild_returns", "guild_returns_by_other", "guilds_driven_by_motive",
                               "guild_summary_pinned")
SMALL_EDITS_038 = dict({k: v for k, v in SMALL_EDITS.items() if k != "drive_permille"}, drive_ppm=300000,
                       return_permille=500, occasion_years=200, record_span_permille=500, record_margin_years=10)
FORCED_EDITS_038 = dict(found_permille=1000, drive_ppm=1000000, founder_skill_min=0, return_permille=1000)
HOW_WORDS_038 = HOW_WORDS + ("returned",)
# 3.2: the shipped guild data at 0.38.0 (occasions, founders of option B, 4 forms, 4 house forms, 20 emblems)
_EMB12 = {
    "company": ("Oaken Shield", "Blue Pennon", "Steel Gauntlet", "Hunting Horn", "Red Lion", "Crossed Swords",
                "Green Mantle", "Bronze Bell", "Swift Arrow", "Stone Tower", "Morning Star", "Wolf's Head"),
    "college": ("Hidden Sun", "Crystal Sphere", "Golden Compass", "Endless Scroll", "Starry Veil", "Iron Astrolabe",
                "Second Sight", "Silver Thread", "Burning Glass", "Pale Comet", "Twelve Keys", "Green Lantern"),
    "warband": ("Split Tongue", "Rusted Blade", "Howling Wolf", "Spiked Club", "Severed Ear", "Torn Hide", "Blood Moon",
                "Cracked Shield", "Red Maw", "Bone Drum", "Black Spear", "Iron Jaw"),
    "coven": ("Black Candle", "Thorned Heart", "Drowned Bell", "Ashen Veil", "Nailed Tongue", "Silent Raven",
              "Seven Knots", "Ninth Shadow", "Bleeding Star", "Rotting Rose", "Cold Cauldron", "Hanged Man"),
    "thieves": ("Loaded Dice", "Empty Purse", "Hooded Lantern", "Painted Mask", "Black Cat", "Lifted Latch",
                "Golden Sparrow", "Narrow Stair", "Whispering Wall", "Sly Fox", "Copper Ring", "Shuttered Window"),
    "assassins": ("Velvet Noose", "Final Hour", "Silver Needle", "Nightshade", "Grey Widow", "Still Water", "Bitter Cup",
                  "Folded Knife", "Quiet Mercy", "Black Feather", "Crimson Silk", "Hollow Bell"),
}
_FORMS_038 = {
    "company": (("The Company of the {emblem}", "The {emblem} Company", "The Free Company of the {emblem}",
                 "The Sworn Swords of the {emblem}"),
                ("The Hall of the {emblem}", "The {emblem} Hall", "The {emblem} Barracks",
                 "The Mustering Yard of the {emblem}")),
    "college": (("The College of the {emblem}", "The {emblem} College", "The Collegium of the {emblem}",
                 "The {emblem} Academy"),
                ("The Library of the {emblem}", "The {emblem} Schola", "The Reading Hall of the {emblem}",
                 "The {emblem} Lyceum")),
    "warband": (("The {emblem} Band", "The Horde of the {emblem}", "The {emblem} Warband", "The Reavers of the {emblem}"),
                ("The {emblem} Pit", "The Camp of the {emblem}", "The {emblem} Stockade",
                 "The Fighting Ring of the {emblem}")),
    "coven": (("The Coven of the {emblem}", "The {emblem} Circle", "The Black School of the {emblem}",
               "The Covenant of the {emblem}"),
              ("The {emblem} Hollow", "The Den of the {emblem}", "The {emblem} Crypt", "The Undercroft of the {emblem}")),
    "thieves": (("The {emblem}", "The Brotherhood of the {emblem}", "The {emblem} of {place}",
                 "The Fellowship of the {emblem}"),
                ("The {emblem} Cellar", "The Back Room of the {emblem}", "The {emblem} Tavern",
                 "The Counting Room of the {emblem}")),
    "assassins": (("The {emblem}", "The Brethren of the {emblem}", "The {emblem} Brotherhood", "The Hand of the {emblem}"),
                  ("The {emblem} Hall", "The Quiet House of the {emblem}", "The {emblem} Garden",
                   "The Shuttered House of the {emblem}")),
}
_OCC_038 = {"company": ("war_end", "fallen_city", "monsters", "trade"),
            "college": ("pestilence", "trade", "war_end", "monsters"),
            "warband": ("fallen_city", "war_end", "monsters", "dark_reign"),
            "coven": ("cult_put_down", "pestilence", "dark_reign", "fallen_city"),
            "thieves": ("trade", "fallen_city", "pestilence", "throne_disputed"),
            "assassins": ("throne_disputed", "dark_reign", "war_end", "cult_put_down")}
GUILDS_038 = tuple(dict(d, forms=_FORMS_038[d["key"]][0], house_forms=_FORMS_038[d["key"]][1],
                        emblems=d["emblems"] + _EMB12[d["key"]], occasions=_OCC_038[d["key"]],
                        founders=(("general", "hero") if d["key"] in ("company", "warband") else d["founders"]))
                   for d in GUILDS)
_G037 = {}
_REBIND = ("VERSION", "HEADER", "STREAMS", "STREAM_COUNT", "KINDS", "KEY", "K", "SALIENCE", "TEMPLATES", "FIELDS",
           "FIELD_NAMES", "STATS_KEYS", "GUILDS", "SMALL_EDITS", "FORCED_EDITS", "HOW_WORDS")


def use_038():
    """0.38.0: FA-03a's constants and rules (spec 7.3's flag)."""
    global FA03A
    if FA03A:
        return
    g = globals()
    for n in _REBIND:
        _G037[n] = g[n]
    g.update(VERSION=VERSION_038, HEADER=HEADER_038, STREAMS=STREAMS_038, STREAM_COUNT=152, KINDS=KINDS_038,
             KEY={k[0]: k[1] for k in KINDS_038}, K={k[1]: k[0] for k in KINDS_038}, SALIENCE=SALIENCE_038,
             TEMPLATES=TEMPLATES_038, FIELDS=FIELDS_038, FIELD_NAMES=tuple(f[0] for f in FIELDS_038),
             STATS_KEYS=STATS_KEYS_038, GUILDS=GUILDS_038, SMALL_EDITS=SMALL_EDITS_038, FORCED_EDITS=FORCED_EDITS_038,
             HOW_WORDS=HOW_WORDS_038)
    FA03A = True


# ---------------------------------------------------------------------------
# FA-05 stage close (docs/specs/fa-05-stage-close.md r1; generator 0.42.0): 5.2's words of 133 (how 2) and 135
# (how 2), 5.3's value `opener` on 132 (appended, 0 to 16) and its seventeen-word opener. use_042() (after use_038)
# rebinds KINDS, KEY, K and TEMPLATES and sets FA05; G13 checks `opener` when the catalogue holds it (reading T-1).
# ---------------------------------------------------------------------------

FA05 = False
OCCASION_LATE_YEARS = 100
OPENER_WORDS_042 = ("In the years after the war, ", "In the years after a city fell, ",
                    "In the years after plague and hunger, ", "In the years after the monsters' raids, ",
                    "In the years after a cult was put down, ", "In the years after the new roads of trade, ",
                    "In the years after a darkened reign, ", "In the years after the throne was disputed, ")
KINDS_042 = ((132, "guild_founded", 1, 1, KINDS_038[0][4], KINDS_038[0][5] + (("opener", 0, 16),)),) + KINDS_038[1:]
KEY_042 = {k[0]: k[1] for k in KINDS_042}
_OCC = "{occasion?|When the war was done, |After a city fell, |As plague and hunger walked the land, |With monsters " \
       "preying on the land, |As a cult was put down, |On the new roads of trade, |Under a darkened reign, |While the " \
       "throne stood in dispute, }"
TEMPLATES_042 = dict(TEMPLATES_038)
TEMPLATES_042[132] = TEMPLATES_038[132].replace(_OCC, "{opener" + _OCC[len("{occasion"):-1] + "|" +
                                                "|".join(OPENER_WORDS_042) + "}", 1)
TEMPLATES_042[133] = TEMPLATES_038[133].replace("|was heard of by word and came to|", "|came by word to|", 1)
TEMPLATES_042[135] = TEMPLATES_038[135].replace("|was driven from}", "|fled}", 1)


def opener_of(occasion, occ_year, year):
    """5.3: 0 when occasion is 0; occasion when the cited occasion's year is at least Y - 100, else occasion + 8."""
    if not occasion:
        return 0
    return occasion if occ_year >= year - OCCASION_LATE_YEARS else occasion + 8


def use_042():
    """0.42.0 over 0.38.0's guild rules (FA-05 5.2, 5.3)."""
    global FA05
    if FA05:
        return
    use_038()
    globals().update(VERSION="0.42.0", HEADER="# worldgen history v22", KINDS=KINDS_042, KEY=KEY_042,
                     K={v: k for k, v in KEY_042.items()}, TEMPLATES=TEMPLATES_042)
    FA05 = True


def unuse_038():
    global FA03A, FA05
    if not FA03A:
        return
    globals().update(_G037)
    FA03A = False
    FA05 = False


class at_037:
    """A context in which the module is at 0.37.0 (the frozen FA-03 vectors of the golden file)."""

    def __enter__(self):
        self.was = FA03A
        unuse_038()

    def __exit__(self, *a):
        if self.was:
            use_038()


# --- 1.2 the record year
def record_year(Y_open, Y_late, span_pm, margin, u):
    """1.2: (Y_to, Y_from, Y_rec) for a guild kind from its window, the two fields and the draw u of stream 151."""
    Y_to = max(Y_open, Y_late - margin)
    Y_from = max(Y_open, Y_to - (Y_late - Y_open) * span_pm // 1000)
    return Y_to, Y_from, Y_from + u % (Y_to - Y_from + 1)


def record_year_of(seed, s, E, open_pm, late_pm, span_pm, margin):
    yo, yl = windows(E, open_pm, late_pm)
    return record_year(yo, yl, span_pm, margin, D(seed, "hist.guilds.record_year", yo, s, 0, 0))


# --- 1.1 occasions and band
def band_of(fit, s, side):
    """1.1: the band of a founding (fit, guild kind s, the kind's side K(s): 0 both, 1 bright, 2 dark)."""
    if fit == 0:
        return 2 if side == 2 else 1
    if fit == 8:
        return 2 + s
    return 0


def occasion_classes(words):
    return {OCC_WORDS.index(x) + 1 for x in (words or ()) if x in OCC_WORDS}


def occasion_search(log, c, Y, years, words):
    """1.1 occ(s, c, Y) over a log [(id, year, kind key, [(role, civ), ...])] ascending id (and year): (o, e), (0, 0)
    for none, `occasion_years` 0 or an empty list."""
    cl = occasion_classes(words)
    if years == 0 or not cl:
        return 0, 0
    best = (0, 0)
    for eid, y, key, parts in log:
        if y < Y - years or y > Y:
            continue
        oc = OCC_KINDS.get(key)
        if oc is None or oc[0] not in cl:
            continue
        if any(r in oc[1] and x == c for r, x in parts):
            best = (oc[0], eid)
    return best


# --- 1.4 drive per million
def chance_ppm(u, p):
    """P3-05 3.3's chance_scaled(u, p, 1000000)."""
    return (u >> 32) < min(ONE, p * ONE // 1000000)


def drive_ppm_p(ppm, factor, L=None):
    """1.4: min(10^6, drive_ppm * factor div 1000), then Q4: min(10^6, p * L)."""
    p = min(1000000, ppm * factor // 1000)
    return p if L is None else min(1000000, p * L)


# --- 1.3 the return's town
def return_town(named, cap, towns):
    """1.3: t from the 134's named towns of c that stand and are visible, else the capital (standing, visible), else
    the most populous standing visible town of c; each list of (u, pop) already filtered; 0 when none."""
    def mp(us):
        return min(us, key=lambda x: (-x[1], x[0]))[0] if us else 0
    return mp(named) or cap or mp(towns)


# --- 1.5 the new house town
def house_choice(S, holds_other):
    """1.5: the most populous of S' (members of S, [(u, pop)], holding no open house of another guild), else of S."""
    def mp(us):
        return min(us, key=lambda x: (-x[1], x[0]))[0] if us else 0
    return mp([x for x in S if x[0] not in holds_other]) or mp(S)


# --- 1.6 the joiner
def has_of_word(name):
    """1.6 item 2: the attempt name holds the word "of" (a run between spaces, ASCII letters only, lower-case)."""
    return any("".join(ch for ch in run if ("a" <= ch <= "z") or ("A" <= ch <= "Z")).lower() == "of"
               for run in name.split(" "))


def joiner(name):
    return " at " if FA03A and FA03A_JOIN and has_of_word(name) else " of "


def data_messages_038(defs, culture_forms=None):
    """3.2's new data checks, after 10.2's (P3-01 form): guild_occasion, guild_form_emblem (forms, house forms, the
    cultures' guild_forms). Duplicates in `occasions`: reading R-T3 (refused; the spec gives no message)."""
    out = data_messages(defs)
    for d in sorted(defs, key=lambda d: d["key"]):
        occ = list(d.get("occasions", ()))
        for x in occ:
            if x not in OCC_WORDS:
                out.append("guild %s occasion %s is unknown" % (d["key"], x))
        for x in sorted({x for x in occ if occ.count(x) > 1 and x in OCC_WORDS}):
            out.append("guild %s occasion %s is repeated" % (d["key"], x))
        for f in tuple(d["forms"]) + tuple(d["house_forms"]):
            if "{emblem}" not in f:
                out.append('guild %s form "%s" has no {emblem}' % (d["key"], f))
    for ck in sorted(culture_forms or {}):
        for gk in sorted(culture_forms[ck]):
            for f in culture_forms[ck][gk]:
                if "{emblem}" not in f:
                    out.append('culture %s guild form "%s" has no {emblem}' % (ck, f))
    return out


def shipped_over_037(t):
    """A 0.37.0 history.guilds (a root not yet at 0.38.0) with 3.1's 0.38.0 changes: drive_permille dropped, the new
    fields and the changed values at the spec's interim shipped values."""
    out = {k: v for k, v in t.items() if k != "drive_permille"}
    out.update(SHIPPED_CHANGES_038)
    return out


def neutral_038(t037):
    """The reduction check (brief: verify against a 0.37.0 world): a 0.37.0 history.guilds as 0.38.0 fields that give
    FA-03's rules: drive_ppm = 1000 * drive_permille (the same threshold, 1.4), the four new fields 0 (1.1, 1.2,
    1.3 off; Y_rec = Y_late)."""
    out = {k: v for k, v in t037.items() if k != "drive_permille"}
    out.update(drive_ppm=1000 * t037.get("drive_permille", 0), record_span_permille=0, record_margin_years=0,
               occasion_years=0, return_permille=0)
    return out


# ---------------------------------------------------------------------------
# Draws (1 "Draws"; P3-05 3.3)
# ---------------------------------------------------------------------------

def D(seed, stream, year, a, b, k):
    """The keyed draw of `stream` at `year` with key (a, b, k)."""
    return pnr.draw_named(seed, stream, year, a, b, k)


def chance_pm(u, p):
    """P3-05 3.3: u passes a chance of p per mille."""
    return (u >> 32) < min(ONE, p * ONE // 1000)


def quiet_p(p, L):
    """1: a chance in a quiet step of L years (None: a tick step)."""
    return p if L is None else min(1000, p * L)


def min_quiet_L(u, p, L_max):
    """The smallest quiet length L <= L_max at which u passes min(1000, p * L), None when none (F-T5)."""
    for L in range(1, max(1, L_max) + 1):
        if chance_pm(u, min(1000, p * L)):
            return L
    return None


# ---------------------------------------------------------------------------
# Sides (1)
# ---------------------------------------------------------------------------

def side_of_camp(camp):
    """side(c) from its race's camp: 0 good and 1 neutral are bright (1), 2 evil is dark (2)."""
    return 2 if camp == 2 else 1


def effective_side(K, present_sides):
    """K'(g) = K when some race of side K is present, else 0; (K', renegade)."""
    if K == 0:
        return 0, 0
    return (K, 0) if K in present_sides else (0, 1)


def of_side(Kp, side_c):
    return Kp == 0 or side_c == Kp


# ---------------------------------------------------------------------------
# Founding (4)
# ---------------------------------------------------------------------------

def windows(E, open_pm, late_pm):
    return E * open_pm // 1000, E * late_pm // 1000


def found_decision(Y, E, open_pm, late_pm, has_candidate, u, p, L=None, budget=True):
    """4.1 for one kind in one step: `open` (before Y_open, no draw), `none` (no candidate before late, no draw),
    `budget` (Q4 without budget: skipped before the draw), `drawn-no`, `drawn-yes`, `certain` (late with a candidate),
    `record` (late without one: 4.3)."""
    yo, yl = windows(E, open_pm, late_pm)
    if Y < yo:
        return "open"
    if Y < yl:
        if not has_candidate:
            return "none"
        if L is not None and not budget:
            return "budget"
        return "drawn-yes" if chance_pm(u, quiet_p(p, L)) else "drawn-no"
    return "certain" if has_candidate else "record"


def is_candidate(fit, st, t):
    """2: the predicate of founder kind `fit` on a Standing (a dict of 3.2's fields plus `exile_cites_117`)."""
    r, s, bc = st["role"], st["status"], st["bearer_corrupted"]
    if fit == 0:
        return r == 3 and s == 1 and not bc and (st["skill"] >= t["founder_skill_min"] or
                                                 st["battles_won"] >= t["founder_battles_min"])
    if fit == 1:
        return r == 4 and s == 1 and not bc and st["slain"] >= t["founder_slain_min"]
    if fit == 2:
        return r == 5 and s == 1 and st["tower"] != 0
    if fit == 3:
        return r == 2 and s == 2 and st["host"] != 0
    if fit == 4:
        return r in (2, 3, 4) and s == 2 and st["host"] != 0 and not bc
    if fit == 5:
        return r == 4 and bc
    if fit == 6:
        return r == 3 and s == 1 and bc
    if fit == 7:
        return r in (3, 4) and s == 2 and st["exile_event"] != 0 and st.get("exile_cites_117", False)
    return False


def candidate_order(fit, ids, stand):
    """2's order within a kind."""
    if fit == 0:
        return sorted(ids, key=lambda f: (-stand[f]["battles_won"], -stand[f]["skill"], f))
    if fit == 1:
        return sorted(ids, key=lambda f: (-stand[f]["slain"], f))
    return sorted(ids)


class Places:
    """The settlements and realms 4.2 reads: stl u -> dict(owner, standing, visible, pop, region); cap c -> u; live,
    side c -> 1 or 2."""

    def __init__(self, stl, cap, live, side):
        self.stl, self.cap, self.live, self.side = stl, cap, live, side

    def ok(self, u):
        x = self.stl.get(u)
        return x is not None and x["standing"] and x["visible"]

    def most_populous(self, us):
        us = [u for u in us if self.ok(u)]
        return min(us, key=lambda u: (-self.stl[u]["pop"], u)) if us else 0

    def own(self, c):
        u = self.cap.get(c, 0)
        if self.ok(u):
            return u
        return self.most_populous([v for v, x in self.stl.items() if x["owner"] == c])

    def wild(self, region):
        return self.most_populous([v for v, x in self.stl.items() if x["region"] == region and x["owner"] in self.live])

    def place(self, fit, st, Kp):
        """4.2: P(f) for founder kind `fit`, 0 when none or when its owner is not a live realm of the side."""
        if fit in (0, 1, 6):
            u = self.own(st["civ"])
        elif fit == 2:
            ts = st.get("tower_settlement", 0)
            u = ts if ts != 0 and self.ok(ts) else self.own(st["civ"])
        elif fit in (3, 4):
            u = self.own(st["host"]) if st["host"] != 0 else self.wild(st["place_region"])
        elif fit == 5:
            u = self.wild(st["place_region"])
        elif fit == 7:
            u = self.own(st["host"]) if st["host"] != 0 else 0
            if u == 0:
                u = self.wild(st["place_region"])
        else:
            u = 0
        if u == 0:
            return 0
        o = self.stl[u]["owner"]
        return u if o in self.live and of_side(Kp, self.side[o]) else 0


def first_candidate(s_founders, figures, stand, t, places, Kp, founded, tried=()):
    """4.1: F over the founder kinds in data order, within a kind in 2's order, the first whose place exists; skips a
    figure that founded a guild or was tried for an earlier kind this step (F-T4). Returns (f, fit, P) or None."""
    for word in s_founders:
        fit = FIT[word]
        ids = [f for f in figures if f not in founded and f not in tried and is_candidate(fit, stand[f], t)]
        if fit in (0, 1, 2, 6):
            ids = [f for f in ids if stand[f]["civ"] in places.live and of_side(Kp, places.side[stand[f]["civ"]])]
        for f in candidate_order(fit, ids, stand):
            P = places.place(fit, stand[f], Kp)
            if P:
                return f, fit, P
    return None


def weighted_realm(C, pop, u):
    """4.3: w(c) = max(1, population), the first c of ascending C whose cumulative weight exceeds u mod W."""
    C = sorted(C)
    w = [max(1, pop.get(c, 0)) for c in C]
    W = sum(w)
    x = u % W
    acc = 0
    for c, wc in zip(C, w):
        acc += wc
        if acc > x:
            return c
    raise AssertionError("unreachable")


# ---------------------------------------------------------------------------
# Names (4.6)
# ---------------------------------------------------------------------------

def fill(form, emblem="", place="", founder=""):
    return form.replace("{emblem}", emblem).replace("{place}", place).replace("{founder}", founder)


def repeats_word(name):
    """4.6: a word of four letters or more appearing twice, case-insensitively; words are maximal runs of ASCII
    letters (F-T6)."""
    seen = set()
    for wd in re.findall(r"[A-Za-z]+", name):
        if len(wd) < 4:
            continue
        k = wd.lower()
        if k in seen:
            return True
        seen.add(k)
    return False


def name_ok(name, registry, banned):
    """4.6's acceptance: not in the registry, passes the filter at joins (modelled as the set `banned` of names the
    filter refuses), repeats no word."""
    return name not in registry and name not in banned and not repeats_word(name)


def guild_name(seed, Y, s, key, forms, emblems, place, founder, registry, banned):
    """4.6 for a guild: (name, emblem, attempt) with attempt 16 for the fallback; raises with the fatal message."""
    first = None
    for t in range(16):
        form = forms[D(seed, STREAMS[2], Y, s, t, 0) % len(forms)]
        emblem = emblems[D(seed, STREAMS[2], Y, s, t, 1) % len(emblems)]
        nm = fill(form, emblem, place, founder)
        if first is None:
            first = (nm, emblem)
        if name_ok(nm, registry, banned):
            return nm, emblem, t
    nm = first[0] + " of " + place
    if name_ok(nm, registry, banned):
        return nm, first[1], 16
    raise ValueError("history: guilds: no name for guild %s" % key)


def house_name(seed, Y, h, key, house_forms, emblem, place, registry, banned):
    """4.6 for a house (site id h): (name, attempt)."""
    first = None
    for t in range(16):
        nm = fill(house_forms[D(seed, STREAMS[3], Y, h, t, 0) % len(house_forms)], emblem, place)
        if first is None:
            first = nm
        if name_ok(nm, registry, banned):
            return nm, t
    nm = first + " of " + place
    if name_ok(nm, registry, banned):
        return nm, 16
    raise ValueError("history: guilds: no name for guild %s" % key)


def forms_for(defn, culture_forms):
    """4.6/10.3: the culture's guild_forms.<key> when defined, else the definition's forms."""
    return tuple((culture_forms or {}).get(defn["key"], defn["forms"]))


# ---------------------------------------------------------------------------
# Chapters (5), houses (6), driven out (7)
# ---------------------------------------------------------------------------

def closing(standing, Kp, owner_side):
    """5.1: 0 keep, 1 close with the ruin event, 2 close with the owner event."""
    if not standing:
        return 1
    if Kp != 0 and owner_side != Kp:
        return 2
    return 0


def closing_waits(opening_event, ending_event):
    """5.1: an ending event older than the row's opening event waits."""
    return ending_event < opening_event


def growth_target(towns, min_kind, Y, reopen_years, n_c, realm_max):
    """5.3: towns u -> dict(kind, standing, visible, pop, chapter, closed_at); the most populous of T, 0 when skipped
    (n_c at its cap, or T empty)."""
    if n_c >= realm_max:
        return 0
    T = [u for u, x in towns.items() if x["standing"] and x["visible"] and x["kind"] >= min_kind and
         not x["chapter"] and not (x.get("closed_at") is not None and x["closed_at"] > Y - reopen_years)]
    return min(T, key=lambda u: (-towns[u]["pop"], u)) if T else 0


def link_list(partners, overlord, vassals, bond_event):
    """1 L(a): partners with their events, then the overlord and the vassals not listed, each with its bond's event
    (bond_event[x]); ascending civilization; a partner that is also a vassal link keeps the partner's event."""
    d = dict(partners)
    if overlord and overlord not in d:
        d[overlord] = bond_event[overlord]
    for v in vassals:
        if v not in d:
            d[v] = bond_event[v]
    return sorted(d.items())


def link_code(event_key):
    """1: 1 for an origin alliance (no event) or an alliance_formed, 2 a trade_opened, 3 a vassal_submitted."""
    return {None: 1, "alliance_formed": 1, "trade_opened": 2, "vassal_submitted": 3}[event_key]


def spread_source(L, S):
    """5.4: the smallest c of L(a) that is in the snapshot S, with its link event; None."""
    for c, e in L:
        if c in S:
            return c, e
    return None


def house_how(closing_key, ruin_event, closing_event):
    """6: 0 when the closing event is v's ruin_event, 1 its owner event, 2 a guild_driven_out."""
    if closing_key == "guild_driven_out":
        return 2
    return 0 if closing_event == ruin_event else 1


def motive(corrupted, s, founders_live, founders_civ, c, war_event, hidden, tau):
    """7: the first motive that holds, -1 none (no draw)."""
    if corrupted and s != 6:
        return 1
    if founders_live and founders_civ != c and war_event:
        return 2
    if hidden and tau == 4:
        return 0
    return -1


def drive_p(p, factor, L=None):
    """7: p * factor div 1000 bounded by 10^6, capped at 1000, then the quiet step."""
    return quiet_p(min(1000, min(1000000, p * factor // 1000)), L)


def telling_founded(g):
    return g % 3


def telling_chapter(g, u):
    return (g + u) % 3


def telling_driven(g, c):
    return (g + c) % 3


def telling_moved(g, h):
    return (g + h) % 3


# ---------------------------------------------------------------------------
# Data (10.2, 10.3) and tuning (10.4)
# ---------------------------------------------------------------------------

def data_messages(defs):
    """10.2's data checks, in the order the spec lists them (P3-01's form)."""
    out = []
    if sorted(d["order"] for d in defs) != [1, 2, 3, 4, 5, 6]:
        out.append("guild definitions are not six with order 1 to 6")
    sides = sorted(d["side"] for d in defs)
    if sides != ["both", "both", "bright", "bright", "dark", "dark"]:
        out.append("guild sides are not two bright, two dark and two both")
    for d in sorted(defs, key=lambda d: d["key"]):
        if not d["open_permille"] < d["late_permille"]:
            out.append("guild %s open_permille %d is not below late_permille %d" % (d["key"], d["open_permille"],
                                                                                     d["late_permille"]))
        for w in d["founders"]:
            if w not in FIT_KEYS[:8]:
                out.append("guild %s founder %s is unknown" % (d["key"], w))
    return out


def shipped():
    return {f: (dict(zip(MOTIVE_KEYS, s)) if isinstance(s, tuple) else s) for f, _lo, _hi, s, _d in FIELDS}


def defaults():
    return {f: (dict(zip(MOTIVE_KEYS, d)) if isinstance(d, tuple) else d) for f, _lo, _hi, _s, d in FIELDS}


def tuning_messages(t):
    """10.4's bounds (P3-01's form `<field> <v> outside [lo, hi]`, a record's `<field>.<key> ...`), then
    `guilds_spread`. 0.38.0 (FA-03a 3.1): a tuning that still holds drive_permille is a load error."""
    out = []
    if FA03A and "drive_permille" in t:
        return ["history.guilds: drive_permille is replaced by drive_ppm"]
    for f, lo, hi, _s, d in FIELDS:
        v = t.get(f, dict(zip(MOTIVE_KEYS, d)) if isinstance(d, tuple) else d)
        if isinstance(d, tuple):
            if not isinstance(v, dict) or list(v) != list(MOTIVE_KEYS):
                out.append("%s is not a motive record" % f)
                continue
            for k in MOTIVE_KEYS:
                if not lo <= v[k] <= hi:
                    out.append("%s.%s %d outside [%d, %d]" % (f, k, v[k], lo, hi))
        elif not lo <= v <= hi:
            out.append("%s %d outside [%d, %d]" % (f, v, lo, hi))
    if out:
        return out
    if t.get("spread_permille", 0) < t.get("word_permille", 0):
        out.append("spread_permille %d is below word_permille %d" % (t["spread_permille"], t["word_permille"]))
    return out


def fixture_tunings():
    """10.4's fixture tunings over the shipped values; integration part 3: over game/data's calibrated history.guilds
    (root_values), not 10.4's interim transcription, so that the fixtures follow a recalibration."""
    sm = dict(root_values()[0], **SMALL_EDITS)
    sm["guild_open_permille"], sm["guild_late_permille"] = SMALL_WINDOWS
    forced = dict(sm, **FORCED_EDITS)
    zero = dict(root_values()[0], enabled=0)
    if FA03A:   # FA-03a 3.1: `zero` has every new field 0
        zero.update({k: 0 for k in NEW_FIELDS_038})
    return {"guilds-small": sm, "guilds-forced": forced, "zero": zero}


FIXTURE_HEADS = {
    "guilds-small": "the shipped history.guilds with 10.4's `guilds-small` edits and every guild definition's windows "
                    "at 50 and 300 (guild_open_permille, guild_late_permille), so that every kind and path occurs in "
                    "a 512 world",
    "guilds-forced": "guilds-small with found_permille 1000, drive_permille 1000 and founder_skill_min 0",
    "zero": "the shipped history.guilds with enabled 0 (I0, 15 item 12)",
}


FIXTURE_HEADS_038 = {
    "guilds-small": FIXTURE_HEADS["guilds-small"] + "; FA-03a 3.1: drive_ppm 300000, return_permille 500, "
                    "occasion_years 200, record_span_permille 500, record_margin_years 10",
    "guilds-forced": "guilds-small with found_permille 1000, founder_skill_min 0 and (FA-03a 3.1) drive_ppm 1000000, "
                     "return_permille 1000",
    "zero": FIXTURE_HEADS["zero"] + "; FA-03a 3.1: every new field 0",
}


def toml_text(name, t):
    heads = FIXTURE_HEADS_038 if FA03A else FIXTURE_HEADS
    lines = ["# %s 10.4 fixture `%s`: %s." % ("FA-03 (FA-03a 0.38.0)" if FA03A else "FA-03", name, heads[name]),
             "# Written by worldgen/tests/reference/fa_03_guilds_reference.py fixtures; read by the reference and by",
             "# worldgen/tests/history/fa_03_api.hpp (lines `key = int` and `key = { just = .., dark = .., war = .. }`;",
             "# guild_open_permille and guild_late_permille are applied to every `guild` definition)."]
    order = list(FIELD_NAMES) + ["guild_open_permille", "guild_late_permille"]
    for f in sorted(t, key=lambda f: order.index(f)):
        v = t[f]
        if isinstance(v, dict):
            lines.append("%s = { %s }" % (f, ", ".join("%s = %d" % (k, v[k]) for k in MOTIVE_KEYS)))
        else:
            lines.append("%s = %d" % (f, v))
    return "\n".join(lines) + "\n"


def read_fixture(path):
    out = {}
    with open(path, encoding="ascii") as f:
        for ln in f:
            ln = ln.rstrip("\n")
            if not ln or ln.startswith("#"):
                continue
            k, v = ln.split(" = ", 1)
            if v.startswith("{"):
                out[k] = {a.split(" = ")[0].strip(): int(a.split(" = ")[1]) for a in v.strip("{} ").split(", ")}
            else:
                out[k] = int(v)
    return out


def root_values(root=None):
    """FA-03 integration part 2: the history.guilds values and each definition's (open, late) windows of a data root
    (default game/data), which calibration changed after 10.2 and 10.4's interim values were transcribed."""
    import tomllib
    root = root or os.path.join(REPO, "game", "data")
    with open(os.path.join(root, "history", "guilds.toml"), "rb") as f:
        t = dict(tomllib.load(f)["history"]["guilds"])
    win = {}
    for fn in sorted(os.listdir(os.path.join(root, "guilds"))):
        with open(os.path.join(root, "guilds", fn), "rb") as f:
            for _k, g in tomllib.load(f)["guild"].items():
                win[g["order"]] = (g["open_permille"], g["late_permille"])
    if FA03A and "drive_ppm" not in t:   # a root still at 0.37.0: 3.1's interim 0.38.0 values over it
        t = shipped_over_037(t)
    return t, win


def tuning_named(name):
    """The history.guilds values of a fixture or `shipped` (game/data's, read from the root), and the definitions'
    windows (None: as 10.2 transcribes them; a dict {order: (open, late)}: per definition)."""
    if name == "shipped":
        return root_values()
    if name == "spec":   # 10.4's interim values as transcribed (the golden vectors' `shipped`)
        return shipped(), None
    if name.startswith("neutral:"):   # FA-03a reduction check: a 0.37.0 tuning as neutral 0.38.0 fields
        base = name.split(":", 1)[1]
        with at_037():   # the 0.37.0 values (the fixture files are 0.38.0's: computed, not read)
            if base == "shipped":
                t, w = root_values()
            else:
                t = dict(fixture_tunings()[base])
                w = (t.pop("guild_open_permille"), t.pop("guild_late_permille")) if "guild_open_permille" in t else None
        return neutral_038(t), w
    p = os.path.join(DATA_DIR, name + ".toml")
    t = read_fixture(p) if os.path.exists(p) else fixture_tunings()[name]
    w = None
    if "guild_open_permille" in t:
        w = (t.pop("guild_open_permille"), t.pop("guild_late_permille"))
    return t, w


def defs_for(tname, root=None):
    """The definitions a world of tuning `tname` was generated with (integration part 3): the root's own (game/data by
    default; calibration changed founders and windows after 10.2's transcription in GUILDS), with a fixture's windows."""
    root = root or os.path.join(REPO, "game", "data")
    gd = guild_data_of_root(root, None if tname in ("shipped", "spec") else tuning_named(tname))
    return [dict(d, founders=tuple(d["founders"]), forms=tuple(d["forms"]), emblems=tuple(d["emblems"]),
                 house_forms=tuple(d["house_forms"])) for d in gd["defs"]]


def defs_with(windows_override=None):
    out = []
    for d in GUILDS:
        d = dict(d)
        if isinstance(windows_override, dict):
            d["open_permille"], d["late_permille"] = windows_override[d["order"]]
        elif windows_override:
            d["open_permille"], d["late_permille"] = windows_override
        out.append(d)
    return out


# ---------------------------------------------------------------------------
# Rows of a world (12.2, 15, 13.1)
# ---------------------------------------------------------------------------

def rows_of_db(path):
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    out = {}
    for (t,) in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table' ORDER BY name").fetchall():
        if t == "meta":
            continue
        pk = [r[1] for r in conn.execute("PRAGMA table_info(%s)" % t).fetchall() if r[5]]
        out[t] = [tuple(r) for r in conn.execute("SELECT * FROM %s ORDER BY %s" % (t, ", ".join(pk) or "rowid"))]
    out["meta"] = dict(conn.execute("SELECT key, value FROM meta").fetchall())
    conn.close()
    out["_end"] = int(out["meta"].get("history_end_year", "0"))
    return out


class Rows:
    """The history rows the checks read: res = {table: [tuple]} in the world file's column order (NULL is None)."""

    def __init__(self, res):
        self.res = res
        self.key_of = {k[0]: k[1] for k in res.get("event_kind", [])}
        self.role_seq, self.val_seq = {}, {}
        for r in res.get("event_kind_role", []):
            self.role_seq.setdefault(r[0], {})[r[2]] = r[1]
        for r in res.get("event_kind_value", []):
            self.val_seq.setdefault(r[0], {})[r[2]] = r[1]
        self.ev = {e[0]: e for e in res.get("event", [])}
        self.phases = {p[0]: p for p in res.get("phase", [])}
        self.parts, self.vals, self.causes = {}, {}, {}
        for p in res.get("event_participant", []):
            self.parts.setdefault(p[0], []).append(p)
        for v in res.get("event_value", []):
            self.vals.setdefault(v[0], {})[v[1]] = v[2]
        for c in res.get("event_cause", []):
            self.causes.setdefault(c[0], []).append(c[1])
        for e in self.causes:
            self.causes[e].sort()
        self.by_kind = {}
        for e in sorted(self.ev):
            self.by_kind.setdefault(self.key_of.get(self.ev[e][3], ""), []).append(e)
        self.civ = {c[0]: c for c in res.get("civilization", [])}
        self.stl = {s[0]: s for s in res.get("settlement", [])}
        self.site = {s[0]: s for s in res.get("site", [])}
        self.fig = {f[0]: f for f in res.get("figure", [])}
        self.faction = {f[0]: f for f in res.get("faction", [])}
        self.race = {r[0]: r for r in res.get("race", [])}
        self.gkind = {k[0]: k for k in res.get("guild_kind", [])}
        self.rel = sorted(res.get("relation", []), key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
        self.census = {}
        for r in sorted(res.get("settlement_census", []), key=lambda r: (r[0], r[1])):
            self.census.setdefault(r[0], []).append(r)
        self.end = res.get("_end", 0)
        self.meta = res.get("meta", {})

    # --- events
    def key(self, e):
        return self.key_of.get(self.ev[e][3], "") if e in self.ev else ""

    def of(self, *keys):
        return sorted(x for k in keys for x in self.by_kind.get(k, []))

    def role(self, e, r):
        s = self.role_seq.get(self.ev[e][3], {}).get(r) if e in self.ev else None
        return [p[4] for p in sorted(self.parts.get(e, [])) if p[2] == s]

    def one(self, e, r):
        x = self.role(e, r)
        return x[0] if x else 0

    def names(self, e, entity, typ=SETTLEMENT):
        """Every participant row of e naming the entity of type `typ` (any role)."""
        return [p for p in self.parts.get(e, []) if p[3] == typ and p[4] == entity]

    def val(self, e, k):
        s = self.val_seq.get(self.ev[e][3], {}).get(k) if e in self.ev else None
        return self.vals.get(e, {}).get(s)

    def year(self, e):
        return self.ev[e][1] if e in self.ev else None

    def cause_list(self, e):
        return self.causes.get(e, [])

    def quiet(self, e):
        ph = self.phases.get(self.ev[e][4])
        return ph is not None and ph[2] == 2

    def phase_end(self, e):
        ph = self.phases.get(self.ev[e][4])
        return ph[4] if ph is not None else self.ev[e][1]

    # --- relations and places
    def rows(self, kind):
        return [q for q in self.rel if q[4] == kind]

    def chapters(self):
        # FA-04 13.2: the guilds' chapter rows only (a row of an order, faction kind 3, is the orders' O5)
        return [q for q in self.rows("chapter") if not (q[0] == FACTION and self.faction.get(q[1], (0, 0, 0))[2] == 3)]

    def owner_at(self, u, y):
        o = 0
        for r in self.census.get(u, []):
            if r[1] <= y:
                o = r[2]
            else:
                break
        return o

    def closes(self, e, u):
        """5.1's closing event of a chapter in settlement u (G6, invariant 5; integration L-G2): e names u among its
        participants or as its settlement, is u's ruin event, or is an event of a year in which u's owner changed (a
        cession or a conquest names a region or a realm, not the settlement)."""
        if e not in self.ev:
            return False
        if self.names(e, u) or self.ev[e][6] == u or (u in self.stl and self.stl[u][13] == e):
            return True
        y = self.ev[e][1]
        return self.owner_at(u, y) != self.owner_at(u, y - 1)

    def owned_in(self, u, y, c):
        """c held u during year y (the census row of a change in y is written at the year's bookkeeping; FA-02 F-T16)."""
        return self.owner_at(u, y) == c or self.owner_at(u, y - 1) == c

    def pop_at(self, u, y):
        p = 0
        for r in self.census.get(u, []):
            if r[1] <= y:
                p = r[5]
            else:
                break
        return p

    def live_at(self, c, y):
        x = self.civ.get(c)
        return x is not None and x[6] <= y and (x[8] is None or x[8] > y)

    def live_at_event(self, c, e):
        """c is live when event e is written: founded by an earlier event, not yet ended by an earlier one (a realm
        ended later in e's year is still live at e; integration L-G7)."""
        x = self.civ.get(c)
        return x is not None and x[7] < e and (x[8] is None or x[9] > e)

    def live_at_end(self, c):
        x = self.civ.get(c)
        return x is not None and x[8] is None

    def civ_side(self, c):
        x = self.civ.get(c)
        r = self.race.get(x[2]) if x is not None else None
        return side_of_camp(r[5]) if r is not None else 0

    def present_sides(self):
        return {side_of_camp(r[5]) for r in self.race.values() if r[9] == 1}

    def standing_at_end(self, u):
        return u in self.stl and self.stl[u][10] in (1, 2)

    def guilds(self):
        return [f for _k, f in sorted(self.faction.items()) if f[2] == GUILD_KIND]

    def guild_K(self, g):
        f = self.faction.get(g)
        k = self.gkind.get(f[13]) if f is not None and len(f) > 13 else None
        return k[4] if k is not None else 0

    def guild_Kp(self, g):
        return effective_side(self.guild_K(g), self.present_sides())

    def subkind(self, g):
        f = self.faction.get(g)
        return f[13] if f is not None and len(f) > 13 else 0


def in_force_event(q, x):
    """A relation row in force at event x (FA-02 L-F3): opened by an earlier event, not closed by x or before."""
    return q[7] < x and (q[8] == 0 or q[8] > x)


def rel_at(q):
    return "corrupt table 'relation': row (%d, %d, %d, %d, %s, %d): " % (q[0], q[1], q[2], q[3], q[4], q[5])


def ev_at(e):
    return "corrupt table 'event': row %d: " % e


def row_at(table, i):
    return "corrupt table '%s': row %d: " % (table, i)


def reader_problems(w, first=False):
    """12.2 G1 to G12 in the spec's order (reading F-T7 for the message prefixes)."""
    out = []

    def done():
        return first and out

    # G1
    ks = sorted(w.gkind)
    for i, k in enumerate(ks):
        r = w.gkind[k]
        if not (k == i + 1 and k <= 6 and 0 <= r[4] <= 2 and 0 <= r[5] <= 1 and 1 <= r[6] <= 5):
            out.append(row_at("guild_kind", k) + "guild_kind row %d is not an echo of the data" % k)
            if done():
                return out[:1]
    # G2, G3 (faction rows in id order)
    seen_sub = set()
    for k, f in sorted(w.faction.items()):
        kind, sub = f[2], (f[13] if len(f) > 13 else 0)
        if kind == GUILD_KIND:
            fe = f[8]
            seat = w.site.get(f[6])
            ok = (sub in w.gkind and f[4] == 0 and f[5] in w.fig and seat is not None and seat[2] == HOUSE_KIND and
                  seat[10] == fe and w.key(fe) == "guild_founded" and w.one(fe, "guild") == k and
                  w.year(fe) == f[7] and f[12] == 1 and f[11] == 0 and f[9] is None and f[10] == 0)
            if not ok:
                out.append(row_at("faction", k) + "guild fa%d columns do not fit its founding" % k)
            if sub in seen_sub:
                out.append(row_at("faction", k) + "faction fa%d kind %d subkind %d is not allowed" % (k, kind, sub))
            seen_sub.add(sub)
        elif not (kind == 1 and sub == 0) and kind != 3:   # FA-04 13.2: G3 amended, an order (kind 3) is O1's
            out.append(row_at("faction", k) + "faction fa%d kind %d subkind %d is not allowed" % (k, kind, sub))
        if done():
            return out[:1]
    # G4 to G6 (chapter rows in key order)
    ch = w.chapters()
    for q in ch:
        a, b, s = q[1], q[3], q[7]
        fa = w.faction.get(a)
        if q[0] == FACTION and fa is not None and fa[2] == 3:
            continue   # FA-04 13.2: an order's chapter row is O5's (G4 to G6 apply to guilds only)
        sk = w.key(s)
        ok = (q[0] == FACTION and fa is not None and fa[2] == GUILD_KIND and q[2] == SETTLEMENT and
              sk in ("guild_founded", "chapter_opened", "guild_house_moved") and w.one(s, "guild") == a and
              w.one(s, "settlement") == b and w.year(s) == q[5] and
              (sk != "guild_house_moved" or w.val(s, "opened") == 1))
        if not ok:
            out.append(rel_at(q) + "chapter since_event %d does not open it" % s)
        for o in ch:
            if o is q or (o[1], o[3]) != (a, b) or (o[5], o[7]) >= (q[5], q[7]):
                continue
            if o[6] is None or o[6] > q[5]:
                out.append(rel_at(q) + "chapter rows overlap for fa%d in s%d in %d" % (a, b, q[5]))
                break
        if q[6] is not None:
            u = q[8]
            ok = (w.key(u) != "guild_driven_out" and w.closes(u, b)) or (w.key(u) == "guild_driven_out" and w.one(u, "guild") == a and
                                         w.owned_in(b, w.year(u), w.one(u, "civilization")))
            if not ok:
                out.append(rel_at(q) + "chapter until_event %d does not close it" % u)
        if done():
            return out[:1]
    # G7 (kind 8 sites in id order)
    for sid, st in sorted(w.site.items()):
        if st[2] != HOUSE_KIND:
            continue
        oe = st[10]
        ok = w.key(oe) in ("guild_founded", "guild_house_moved") and w.one(oe, "site") == sid and \
            st[6] == w.ev[oe][6]
        if st[13] == 0:
            ok = ok and st[11] is None
        elif st[13] == ABANDONED:
            ue = st[12]
            ok = ok and w.key(ue) == "guild_house_moved" and w.one(ue, "former") == sid and st[11] == w.year(ue)
        else:
            ok = False
        if not ok:
            out.append(row_at("site", sid) + "guild house si%d does not fit its events" % sid)
            if done():
                return out[:1]
    # G8 (role 9 figures in id order)
    for fid, fr in sorted(w.fig.items()):
        if fr[3] != FOUNDER_ROLE:
            continue
        se = fr[9]
        if not (w.key(se) == "guild_founded" and w.one(se, "founder") == fid and w.val(se, "fit") == 8):
            out.append(row_at("figure", fid) + "founder f%d was not recorded by its founding" % fid)
            if done():
                return out[:1]
    # G9 to G12 (events in id order)
    returned = set()   # FA-03a G10: the 134s a 133 how 5 cited
    for e in w.of(*KEY.values()):
        k = w.key(e)
        if k == "guild_founded":
            g = w.one(e, "guild")
            opened = [q for q in ch if q[7] == e]
            f = w.one(e, "founder")
            fa = w.faction.get(g)
            fit = w.val(e, "fit")
            role = w.fig[f][3] if f in w.fig else -1
            ok = (len(opened) == 1 and opened[0][1] == g and opened[0][3] == w.one(e, "settlement") and
                  fa is not None and fa[5] == f and fit in FIT_ROLES and role in FIT_ROLES[fit] and
                  w.val(e, "guild_kind") == (fa[13] if len(fa) > 13 else None))
            if not ok:
                out.append(ev_at(e) + "guild_founded e%d and its guild disagree" % e)
        elif k == "chapter_opened":
            opened = [q for q in ch if q[7] == e]
            how, link = w.val(e, "how"), w.val(e, "link")
            has_from = bool(w.role(e, "from"))
            ok = (len(opened) == 1 and opened[0][1] == w.one(e, "guild") and
                  opened[0][3] == w.one(e, "settlement") and has_from == (how == 1) and (link == 0) == (how != 1))
            if ok and how == 5:   # FA-03a 5 G10: one cause, a 134 of an earlier year of the guild and realm, once
                cs = w.cause_list(e)
                x = cs[0] if len(cs) == 1 else 0
                ok = (len(cs) == 1 and w.key(x) == "guild_driven_out" and w.year(x) < w.year(e) and
                      w.one(x, "guild") == w.one(e, "guild") and w.one(x, "civilization") == w.one(e, "civilization")
                      and x not in returned)
                returned.add(x)
            if not ok:
                out.append(ev_at(e) + "chapter_opened e%d and its row disagree" % e)
        elif k == "guild_driven_out":
            g, c, y = w.one(e, "guild"), w.one(e, "civilization"), w.year(e)
            closed = [q for q in ch if q[8] == e]
            ok = len(closed) == w.val(e, "chapters") and all(q[1] == g and w.owned_in(q[3], y, c) for q in closed)
            if ok and FA03A:   # FA-03a 5 G11: its settlements are exactly the closed rows', ascending
                ok = w.role(e, "settlement") == sorted(q[3] for q in closed)
            if not ok:
                out.append(ev_at(e) + "guild_driven_out e%d and its rows disagree" % e)
        elif k == "guild_house_moved":
            h, fo = w.one(e, "site"), w.one(e, "former")
            st, fs = w.site.get(h), w.site.get(fo)
            opens = [q for q in ch if q[7] == e]
            ok = (st is not None and st[2] == HOUSE_KIND and st[10] == e and st[6] == w.one(e, "settlement") and
                  fs is not None and fs[13] == ABANDONED and fs[12] == e and
                  (w.val(e, "opened") == 1) == (len(opens) == 1) and len(opens) <= 1)
            if not ok:
                out.append(ev_at(e) + "guild_house_moved e%d and its houses disagree" % e)
        if done():
            return out[:1]
    # G13 (FA-03a 5: after G12, every 132 in event id order)
    if FA03A:
        for e in w.of("guild_founded"):
            msg = g13_problem(w, e)
            if msg:
                out.append(ev_at(e) + msg)
                if done():
                    return out[:1]
    return out


def occasion_causes(w, e):
    """FA-03a G13 (reading R-T1): the causes of 132 e of a class kind that name its civilization in the class's role,
    of a year not after e's: [(class, cause)]."""
    c, y = w.one(e, "civilization"), w.year(e)
    out = []
    for x in w.cause_list(e):
        oc = OCC_KINDS.get(w.key(x))
        if oc is None or w.year(x) is None or w.year(x) > y:
            continue
        if any(c in w.role(x, r) for r in oc[1]):
            out.append((oc[0], x))
    return out


def g13_ok(o, b, fit, s, side, classes):
    """G13 on values: `classes` the classes of e's causes that name its civilization in the class's role, of a year
    not after e's (occasion_causes; reading R-T1); side the guild kind's side (None: no guild_kind row)."""
    ok = (not classes) if o == 0 else (o is not None and list(classes).count(o) == 1)
    return ok and side is not None and b == band_of(fit, s, side)


def g13_problem(w, e):
    o, b = w.val(e, "occasion"), w.val(e, "band")
    cc = occasion_causes(w, e)
    s = w.val(e, "guild_kind")
    gk = w.gkind.get(s)
    ok = g13_ok(o, b, w.val(e, "fit"), s, gk[4] if gk is not None else None, [k for k, _x in cc])
    op = w.val(e, "opener")
    if ok and op is not None:   # FA-05 13 (reading T-1): `opener` as 5.3 from the cause of class `occasion`
        x = next((x for k, x in cc if k == o), 0)
        ok = op == opener_of(o, w.year(x) if x else 0, w.year(e))
    return None if ok else "guild_founded e%d occasion %s band %s and its causes disagree" % (e, o, b)


def guild_of_site(w, sid):
    st = w.site.get(sid)
    return w.one(st[10], "guild") if st is not None else 0


def chapters_of_at_end(w, g):
    return [q for q in w.chapters() if q[1] == g and q[6] is None]


def bars(w, t):
    """(g, c) -> [(year of the 134, bar end)] (7: B = Y + return_years)."""
    out = {}
    for e in w.of("guild_driven_out"):
        y = w.year(e)
        out.setdefault((w.one(e, "guild"), w.one(e, "civilization")), []).append((y, y + t["return_years"]))
    return out


def barred(bs, g, c, y):
    return any(y0 <= y < b for y0, b in bs.get((g, c), []))


def violations(w, t, defs=None):
    """The invariants of 15 that rows show (1, 2, 3 to 7 in their row parts, 8, 9, 10). `t` is history.guilds."""
    out = []
    defs = defs or defs_with()
    E = w.end
    if not t.get("enabled", 1):
        if w.guilds() or w.chapters() or w.of(*KEY.values()) or any(s[2] == HOUSE_KIND for s in w.site.values()):
            out.append("12: enabled 0 and guild rows or events written")
        return out
    by_order = {d["order"]: d for d in defs}
    gs = w.guilds()
    bs = bars(w, t)
    # 1: six guilds, subkinds 1 to 6, each founded before E by a 132 naming its founder, a chapter at E in a standing
    #    settlement of a live realm of its side, and an open house in one of them
    if sorted(w.subkind(f[0]) for f in gs) != [1, 2, 3, 4, 5, 6]:
        out.append("1: guild subkinds are %s" % sorted(w.subkind(f[0]) for f in gs))
    for f in gs:
        g = f[0]
        fe = f[8]
        if not (w.key(fe) == "guild_founded" and w.year(fe) < E and w.one(fe, "founder") == f[5]):
            out.append("1: fa%d not founded before E by a 132 naming its founder" % g)
        Kp, _r = w.guild_Kp(g)
        good = [q for q in chapters_of_at_end(w, g) if w.standing_at_end(q[3]) and
                w.live_at_end(w.stl[q[3]][8]) and of_side(Kp, w.civ_side(w.stl[q[3]][8]))]
        if not good:
            out.append("1: fa%d has no open chapter at E in a standing settlement of a live realm of its side" % g)
        houses = [s for s in w.site.values() if s[2] == HOUSE_KIND and guild_of_site(w, s[0]) == g and s[11] is None]
        if len(houses) != 1:
            out.append("1, 6: fa%d has %d open houses at E" % (g, len(houses)))
        elif houses[0][6] not in {q[3] for q in good}:
            out.append("1: fa%d's open house si%d is not in one of its chapters at E" % (g, houses[0][0]))
        # 8
        if f[12] != 1 or f[11] != 0:
            out.append("8: fa%d status %d ending %d" % (g, f[12], f[11]))
    # 2: capitals at E
    for c, cr in sorted(w.civ.items()):
        u = cr[5]
        if not (w.live_at_end(c) and w.standing_at_end(u)) or cr[6] >= E - 1:
            continue   # F-T9: a realm created in the last step
        if u in w.stl and w.stl[u][6] >= E - 1:
            continue   # lead ruling (integration part 2): a capital not visible at E - 1 (created in the last step)
        held = {q[1] for q in w.chapters() if q[3] == u and q[6] is None}
        for f in gs:
            g = f[0]
            s = w.subkind(g)
            Kp, ren = w.guild_Kp(g)
            need = s in (5, 6) or (not ren and Kp == w.civ_side(c))
            if need and g not in held and not barred(bs, g, c, E - 1):
                out.append("2: capital s%d of c%d holds no chapter of fa%d at E" % (u, c, g))
    # 3: founding
    founders = {}
    for e in w.of("guild_founded"):
        g, f, s = w.one(e, "guild"), w.one(e, "founder"), w.val(e, "guild_kind")
        founders.setdefault(f, []).append(e)
        d = by_order.get(s)
        if d is not None:
            yo, yl = windows(E, d["open_permille"], d["late_permille"])
            if w.year(e) < yo:
                out.append("3: e%d founds fa%d in %d, before Y_open %d" % (e, g, w.year(e), yo))
            fit = w.val(e, "fit")
            if fit != 8 and FIT_KEYS[fit] not in d["founders"]:
                out.append("3: e%d fit %s is not a founder kind of %s" % (e, FIT_KEYS[fit], d["key"]))
            if FA03A:   # FA-03a 1.2: before the record year
                yl = record_year_of(int(w.meta.get("seed", "0")), s, E, d["open_permille"], d["late_permille"],
                                    t.get("record_span_permille", 0), t.get("record_margin_years", 0))[2]
            if fit == 8 and w.year(e) < yl:
                out.append("3: e%d a founder of record before Y_late %d" % (e, yl))
        Kp, ren = w.guild_Kp(g)
        if w.val(e, "renegade") != ren:
            out.append("3: e%d renegade %s, K' gives %d" % (e, w.val(e, "renegade"), ren))
        c = w.one(e, "civilization")
        if not of_side(Kp, w.civ_side(c)):
            out.append("3, 4.2: e%d founding realm c%d is not of the side" % (e, c))
        if w.census.get(w.one(e, "settlement")) and not w.owned_in(w.one(e, "settlement"), w.year(e), c):
            out.append("4.2: e%d place s%d is not c%d's" % (e, w.one(e, "settlement"), c))
        fr = w.fig.get(f)
        if (fr is not None and fr[3] == FOUNDER_ROLE) != (w.val(e, "fit") == 8):
            out.append("3: e%d founder of record exactly for fit 8" % e)
        if w.val(e, "telling") != telling_founded(g):
            out.append("11.1: e%d telling" % e)
    for f, es in founders.items():
        if len(es) > 1:
            out.append("3: f%d founds %d guilds" % (f, len(es)))
    # 4: chapters
    per_step = {}
    for e in w.of("chapter_opened"):
        g, c, u, y, how = w.one(e, "guild"), w.one(e, "civilization"), w.one(e, "settlement"), w.year(e), w.val(e, "how")
        if not w.owned_in(u, y, c):
            out.append("5.5: e%d civilization c%d does not own s%d" % (e, c, u))
        if how in (1, 2):
            per_step[(g, y)] = per_step.get((g, y), 0) + 1
        if barred(bs, g, c, y):
            out.append("7: e%d opens fa%d in barred c%d" % (e, g, c))
        Kp, ren = w.guild_Kp(g)
        if Kp != 0 and w.civ_side(c) != Kp:
            out.append("4: e%d opens sided fa%d in c%d of the other side" % (e, g, c))
        if w.val(e, "telling") != telling_chapter(g, u):
            out.append("11.1: e%d telling" % e)
        cs = w.cause_list(e)
        if how in (0, 3):
            ok = any(w.key(x) in ("guild_founded", "chapter_opened", "guild_house_moved") and w.one(x, "guild") == g
                     for x in cs)
            if not ok:
                out.append("5.2, 5.3: e%d cites no opening of fa%d" % (e, g))
        if how in (2, 4):
            fe = w.faction[g][8] if g in w.faction else 0
            if cs != [fe]:
                out.append("5.4, 8: e%d (how %d) does not cite fa%d's founding alone" % (e, how, g))
        if how == 4:
            if y != E - 1:
                out.append("8: e%d how 4 in %d, not the last year" % (e, y))
            if ren:
                out.append("8: e%d how 4 for renegade fa%d" % (e, g))
        if how == 2 and y - (w.faction[g][7] if g in w.faction else y) < t["word_years"]:
            out.append("5.4: e%d by word before word_years" % e)
        if how == 1:
            frm = w.one(e, "from")
            had = any(q[1] == g and q[7] < e and (q[8] == 0 or q[8] >= e) and w.owned_in(q[3], y, frm)
                      for q in w.chapters())
            if not had:
                out.append("4: e%d from c%d held no chapter of fa%d" % (e, frm, g))
            code = w.val(e, "link")
            lk = [x for x in cs if w.key(x) in ("alliance_formed", "trade_opened", "vassal_submitted")]
            want = {1: "alliance", 2: "trade", 3: "vassal"}.get(code)
            rows = [q for q in w.rel if q[4] == want and {q[1], q[3]} == {c, frm} and q[0] == CIV and q[2] == CIV and
                    in_force_event(q, e)] if want else []
            if not rows:
                out.append("4: e%d link %s: no %s between c%d and c%d in force" % (e, code, want, c, frm))
            if code in (2, 3) and not lk:
                out.append("5.4: e%d link %d cites no link event" % (e, code))
            if lk and link_code(w.key(lk[0])) != code:
                out.append("5.4: e%d link %d but cites a %s" % (e, code, w.key(lk[0])))
        if how == 0:
            n = sum(1 for q in w.chapters() if q[1] == g and q[7] < e and (q[8] == 0 or q[8] > e) and
                    w.owner_at(q[3], y) == c and w.owner_at(q[3], y - 1) == c)
            if n >= t["realm_chapters_max"]:
                out.append("5.3: e%d grows fa%d in c%d holding %d chapters" % (e, g, c, n))
    for (g, y), n in sorted(per_step.items()):
        if n > t["spread_step_max"]:
            out.append("4: fa%d opened %d chapters by link or word in %d" % (g, n, y))
    # 5: closings, and no sided row in force at E in a settlement of the other side
    for q in w.chapters():
        if q[6] is not None:
            u = q[8]
            if not w.closes(u, q[3]) and w.key(u) != "guild_driven_out":
                out.append("5: chapter fa%d s%d closed by e%d" % (q[1], q[3], u))
        else:
            Kp, _r = w.guild_Kp(q[1])
            o = w.stl[q[3]][8] if q[3] in w.stl else 0
            if not w.standing_at_end(q[3]):
                out.append("5: chapter fa%d s%d open at E in a settlement that is not standing" % (q[1], q[3]))
            elif Kp != 0 and w.civ_side(o) != Kp:
                out.append("5: chapter fa%d s%d open at E under c%d of the other side" % (q[1], q[3], o))
    # 6: houses chain
    for f in gs:
        g = f[0]
        hs = sorted((s for s in w.site.values() if s[2] == HOUSE_KIND and guild_of_site(w, s[0]) == g),
                    key=lambda s: s[10])
        if hs and hs[0][0] != f[6]:
            out.append("6: fa%d's first house si%d is not its seat si%d" % (g, hs[0][0], f[6]))
        for a, b in zip(hs, hs[1:]):
            if a[12] != b[10]:
                out.append("6: fa%d's house si%d is not ended by the 135 that opened si%d" % (g, a[0], b[0]))
    for e in w.of("guild_house_moved"):
        g, v = w.one(e, "guild"), w.one(e, "from_settlement")
        cs = w.cause_list(e)
        closed = [q for q in w.chapters() if q[1] == g and q[3] == v and q[6] is not None and q[8] in cs and q[8] < e]
        if not closed:
            out.append("6: e%d does not follow the closing of fa%d's chapter at s%d" % (e, g, v))
        else:
            how = w.val(e, "how")
            want = house_how(w.key(closed[0][8]), w.stl[v][13] if v in w.stl else 0, closed[0][8])
            if how != want:
                out.append("6: e%d how %s, its cause gives %d" % (e, how, want))
        c = w.one(e, "civilization")
        if w.val(e, "opened") == 1 and barred(bs, g, c, w.year(e)):
            out.append("7: e%d opens fa%d in barred c%d" % (e, g, c))
        if w.val(e, "telling") != telling_moved(g, w.one(e, "site")):
            out.append("11.1: e%d telling" % e)
    # 7: driven out
    for e in w.of("guild_driven_out"):
        g, c, y = w.one(e, "guild"), w.one(e, "civilization"), w.year(e)
        reach = {w.owner_at(q[3], y) for q in w.chapters() if q[1] == g and q[7] < e and (q[8] == 0 or q[8] >= e)}
        reach |= {w.owner_at(q[3], y - 1) for q in w.chapters() if q[1] == g and q[7] < e and (q[8] == 0 or q[8] >= e)}
        reach.discard(0)
        if len(reach) < 2:
            out.append("7: e%d with |R_g| < 2" % e)
        m = w.val(e, "motive")
        cs = w.cause_list(e)
        s = w.subkind(g)
        if m == 1 and (s == 6 or not any(w.key(x) == "artifact_corrupted" for x in cs)):
            out.append("7: e%d motive 1 without a corruption (or the assassins)" % e)
        if m == 2:
            fc = w.faction[g][3] if g in w.faction else 0
            if not (fc != c and w.live_at_event(fc, e) and any(w.key(x) == "war_declared" for x in cs)):
                out.append("7: e%d motive 2 without a war of the founders' realm" % e)
        if m == 0 and s not in (5, 6):
            out.append("7: e%d motive 0 for a guild that is not hidden" % e)
        if w.val(e, "telling") != telling_driven(g, c):
            out.append("11.1: e%d telling" % e)
    # 9: names unique, no repeated word
    names = {}
    for f in gs:
        names.setdefault(f[1], []).append("fa%d" % f[0])
    for s in w.site.values():
        if s[2] == HOUSE_KIND:
            names.setdefault(s[1], []).append("si%d" % s[0])
    others = {x[1] for x in w.faction.values() if x[2] != GUILD_KIND} | \
        {x[1] for x in w.site.values() if x[2] != HOUSE_KIND} | {x[1] for x in w.civ.values()} | \
        {x[1] for x in w.stl.values()}
    for nm, who in sorted(names.items()):
        if len(who) > 1 or nm in others:
            out.append("9: name %r is not unique (%s)" % (nm, " ".join(who)))
        if repeats_word(nm):
            out.append("9: name %r repeats a word" % nm)
    # 10
    n = len(w.of(*KEY.values()))
    if n > 400 and dict(t) == dict(shipped()):   # 15 item 10: a default world (integration L-G6)
        out.append("10: %d guild events" % n)
    if FA03A:
        out += violations_038(w, t, defs)
    return out


def occasion_of_rows(w, e, t, defs):
    """FA-03a 6 item 3 on rows: occ(s, c, Y) of 132 e recomputed from the log (the events with a smaller id)."""
    s, c, Y = w.val(e, "guild_kind"), w.one(e, "civilization"), w.year(e)
    d = {x["order"]: x for x in defs}.get(s, {})
    ny = t.get("occasion_years", 0)
    cl = occasion_classes(d.get("occasions"))
    if ny == 0 or not cl:
        return 0, 0
    best = (0, 0)
    for k in sorted(OCC_KINDS):
        oc = OCC_KINDS[k]
        if oc[0] not in cl:
            continue
        for x in w.of(k):
            if x < e and Y - ny <= w.year(x) <= Y and any(c in w.role(x, r) for r in oc[1]) and x > best[1]:
                best = (oc[0], x)
    return best


def violations_038(w, t, defs):
    """FA-03a 6's invariants on rows (items 3, 5, 6 in their row parts, 7, 8); 1, 2 and the rest of 5 and 6 are the
    replay's (readings R-T5, R-T6)."""
    out = []
    by_order = {d["order"]: d for d in defs}
    # 3: occasions
    for e in w.of("guild_founded"):
        want = occasion_of_rows(w, e, t, defs)
        if w.val(e, "occasion") != want[0]:
            out.append("6.3: e%d occasion %s, the log gives %d (e%d)" % (e, w.val(e, "occasion"), want[0], want[1]))
        elif want[0] and want[1] not in w.cause_list(e):
            out.append("6.3: e%d does not cite its occasion e%d" % (e, want[1]))
    # 4 is G11; 5: returns
    seen = set()
    for e in w.of("chapter_opened"):
        if w.val(e, "how") != 5:
            continue
        cs = w.cause_list(e)
        x = cs[0] if cs else 0
        g, c, y = w.one(e, "guild"), w.one(e, "civilization"), w.year(e)
        if w.key(x) != "guild_driven_out" or y < w.year(x) + t.get("return_years", 0):
            out.append("6.5: e%d returns before the bar of e%d" % (e, x))
        if x in seen:
            out.append("6.5: e%d is a second return of e%d" % (e, x))
        seen.add(x)
        held = [q for q in w.chapters() if q[1] == g and q[7] < e and (q[8] == 0 or q[8] > e) and q[3] in w.stl and
                w.owner_at(q[3], y - 1) == c]
        if held:
            out.append("6.5: e%d returns to c%d, which g%d reached (s%d)" % (e, c, g, held[0][3]))
        named = [u for u in w.role(x, "settlement") if w.owned_in(u, y, c) and w.standing_at_end(u)]
        if named and w.one(e, "settlement") not in w.role(x, "settlement"):
            out.append("6.5: e%d returns to s%d though e%d named towns of c%d" % (e, w.one(e, "settlement"), x, c))
    # 6: the new house avoids a town holding another guild's open house (rows: reported when another member of the
    #    guild's chapters at the move was free; reading R-T6)
    for e in w.of("guild_house_moved"):
        g, u = w.one(e, "guild"), w.one(e, "settlement")
        houses = {}
        for sid, st in w.site.items():
            if st[2] == HOUSE_KIND and st[10] < e and (st[12] == 0 or st[12] >= e) and guild_of_site(w, sid) != g:
                houses[st[6]] = sid
        if u in houses and w.val(e, "opened") == 0:
            free = [q[3] for q in w.chapters() if q[1] == g and q[7] < e and (q[8] == 0 or q[8] > e) and
                    q[3] not in houses and q[3] != u and w.standing_at_end(q[3])]
            if free:
                out.append("6.6: e%d moves fa%d's house to s%d, which holds si%d, while s%d was free" % (
                    e, g, u, houses[u], free[0]))
    # 7: summary pins
    pins = summary_pins(w)
    for e in w.of("guild_founded"):
        if e not in pins:
            out.append("6.7: 132 e%d is not pinned" % e)
    # 8: names hold the emblem; no "of" twice through the fallback
    for f in w.guilds():
        g = f[0]
        d = by_order.get(w.subkind(g), {})
        ems = [x for x in d.get("emblems", ()) if x in f[1]]
        if not ems:
            out.append("6.8: fa%d %s holds no emblem of its kind" % (g, f[1]))
            continue
        for st in w.site.values():
            if st[2] == HOUSE_KIND and guild_of_site(w, st[0]) == g and not any(x in st[1] for x in ems):
                out.append("6.8: house si%d %s does not share fa%d's emblem" % (st[0], st[1], g))
    for nm in [f[1] for f in w.guilds()] + [st[1] for st in w.site.values() if st[2] == HOUSE_KIND]:
        for place in {x[1] for x in w.stl.values()}:
            if nm.endswith(" of " + place) and has_of_word(nm[:-len(" of " + place)]):
                out.append("6.8: %s holds \"of\" twice through the fallback" % nm)
    return out


def summary_pins(w):
    """FA-03a 4.2: P_G, the pinned guild events in their walk order, at most SUMMARY_GUILD_PINNED."""
    walk = list(w.of("guild_founded")) + list(w.of("guild_driven_out")) + \
        [e for e in w.of("chapter_opened") if w.val(e, "how") == 5]
    for f in w.guilds():
        mv = [e for e in w.of("guild_house_moved") if w.one(e, "guild") == f[0]]
        if mv:
            walk.append(mv[0])
    return walk[:SUMMARY_GUILD_PINNED]


def draw_problems(w, t, defs=None):
    """F-T1's draw-level replay: each event whose rule draws passes its keyed draw at its year (Q4: at some L within
    its phase, F-T5); (rule, count) of the draws checked are returned with the problems."""
    out = []
    checked = {}
    seed = int(w.meta.get("seed", "0"))
    defs = {d["order"]: d for d in (defs or defs_with())}
    E = w.end

    def passes(e, stream, a, b, k, p):
        u = D(seed, stream, w.year(e), a, b, k)
        checked[stream] = checked.get(stream, 0) + 1
        if w.quiet(e):
            return min_quiet_L(u, p, w.phase_end(e) - w.year(e) + 1) is not None
        return chance_pm(u, p)

    for e in w.of("guild_founded"):
        s, fit = w.val(e, "guild_kind"), w.val(e, "fit")
        d = defs.get(s)
        if d is None:
            continue
        _yo, yl = windows(E, d["open_permille"], d["late_permille"])
        if FA03A:   # FA-03a 1.2
            yl = record_year_of(seed, s, E, d["open_permille"], d["late_permille"], t.get("record_span_permille", 0),
                                t.get("record_margin_years", 0))[2]
        if w.year(e) < yl and fit != 8 and not passes(e, STREAMS[0], s, 0, 0, t["found_permille"]):
            out.append("replay 4.1: e%d (kind %d) founded although its draw fails" % (e, s))
    for e in w.of("chapter_opened"):
        g, c, how = w.one(e, "guild"), w.one(e, "civilization"), w.val(e, "how")
        if how == 0 and not passes(e, STREAMS[4], g, c, 0, t["grow_permille"]):
            out.append("replay 5.3: e%d grown although its draw fails" % e)
        if how == 1 and not passes(e, STREAMS[5], g, c, 0, t["spread_permille"]):
            out.append("replay 5.4: e%d spread although its draw fails" % e)
        if how == 2 and not passes(e, STREAMS[6], g, c, 0, t["word_permille"]):
            out.append("replay 5.4: e%d by word although its draw fails" % e)
        if how == 5 and not passes(e, "hist.guilds.return", g, c, 0, t["return_permille"]):
            out.append("replay 1.3: e%d returned although its draw fails" % e)
    for e in w.of("guild_driven_out"):
        g, c, m = w.one(e, "guild"), w.one(e, "civilization"), w.val(e, "motive")
        f = t["drive_motive_permille"][MOTIVE_KEYS[m]]
        if FA03A:   # FA-03a 1.4: per million
            u = D(seed, STREAMS[7], w.year(e), g, c, 0)
            checked[STREAMS[7]] = checked.get(STREAMS[7], 0) + 1
            p0 = drive_ppm_p(t["drive_ppm"], f)
            ok = chance_ppm(u, p0) if not w.quiet(e) else any(
                chance_ppm(u, drive_ppm_p(t["drive_ppm"], f, L)) for L in range(1, w.phase_end(e) - w.year(e) + 2))
            if not ok:
                out.append("replay 7: e%d driven out although its draw fails" % e)
            continue
        if not passes(e, STREAMS[7], g, c, 0, min(1000, min(1000000, t["drive_permille"] * f // 1000))):
            out.append("replay 7: e%d driven out although its draw fails" % e)
    return out, checked


def stats_of_tables(w):
    """13.1 item 7 (readings F-T10 and F-T11)."""
    E = w.end
    f132, f133 = w.of("guild_founded"), w.of("chapter_opened")
    fits = [0] * 9
    for e in f132:
        fits[w.val(e, "fit")] += 1
    hows = [0] * (6 if FA03A else 5)
    for e in f133:
        hows[w.val(e, "how")] += 1
    open_rows = [q for q in w.chapters() if q[6] is None]
    realms = {w.stl[q[3]][8] for q in open_rows if q[3] in w.stl}
    gs = w.guilds()
    caps = [cr[5] for c, cr in sorted(w.civ.items()) if w.live_at_end(c) and w.standing_at_end(cr[5])]
    held = 0
    for c, cr in sorted(w.civ.items()):
        if not (w.live_at_end(c) and w.standing_at_end(cr[5])):
            continue
        at = {q[1] for q in open_rows if q[3] == cr[5]}
        side = [f[0] for f in gs if of_side(w.guild_Kp(f[0])[0], w.civ_side(c))]
        held += 1 if all(g in at for g in side) else 0
    out = [("guilds_founded", len(f132)),
           ("guilds_by_fit", "/".join(str(x) for x in fits)),
           ("guilds_renegade", sum(1 for e in f132 if w.val(e, "renegade") == 1)),
           ("guild_founding_last_500", sum(1 for e in f132 if w.year(e) >= E - 500)),
           ("guild_chapters_opened", len(f133)),
           ("chapters_by_how", "/".join(str(x) for x in hows)),
           ("guild_chapters_at_end", len(open_rows)),
           ("guild_realms_at_end", len(realms)),
           ("guild_capitals_held", "%d/%d" % (held, len(caps))),
           ("guilds_driven_out", len(w.of("guild_driven_out"))),
           ("guild_houses_moved", len(w.of("guild_house_moved"))),
           ("guild_events", len(w.of(*KEY.values())))]
    if FA03A:   # FA-03a 4.5
        occ = [0] * 9
        for e in f132:
            occ[w.val(e, "occasion") or 0] += 1
        mot = [0] * 3
        for e in w.of("guild_driven_out"):
            mot[w.val(e, "motive")] += 1
        out += [("guild_occasions", "/".join(str(x) for x in occ)),
                ("guild_returns", sum(1 for e in f133 if w.val(e, "how") == 5)),
                ("guild_returns_by_other", returns_by_other(w)),
                ("guilds_driven_by_motive", "/".join(str(x) for x in mot)),
                ("guild_summary_pinned", len(summary_pins(w)))]
    assert tuple(k for k, _ in out) == STATS_KEYS
    return out


def returns_by_other(w):
    """FA-03a 4.5 `guild_returns_by_other` from rows (reading R-T8): a 134 (g, c) whose first later opening of a chapter
    of g in a settlement of c (owned by c at the opening's year) is a 133 with how != 5 or a 135, before any 133 how 5
    citing it."""
    n = 0
    for x in w.of("guild_driven_out"):
        g, c = w.one(x, "guild"), w.one(x, "civilization")
        opens = sorted(q[7] for q in w.chapters() if q[1] == g and q[7] > x and w.owner_at(q[3], w.year(q[7])) == c)
        if not opens:
            continue
        o = opens[0]
        if w.key(o) == "guild_house_moved" or (w.key(o) == "chapter_opened" and not (
                w.val(o, "how") == 5 and w.cause_list(o) == [x])):
            n += 1
    return n


# ---------------------------------------------------------------------------
# Report (13.1) and timeline (13.2)
# ---------------------------------------------------------------------------

def _fig(w, f):
    r = w.fig.get(f)
    if r is None:
        return "?"
    out = r[1]
    if r[16] >= 2:
        out += " " + pnr.roman(r[16])
    return out + (" " + r[2] if r[2] else "")


def _stl(w, u):
    return w.stl[u][1] if u in w.stl else "?"


def _civ(w, c):
    return w.civ[c][1] if c in w.civ else "?"


def guild_line(w, f, level):
    g = f[0]
    fe = f[8]
    gk = w.gkind.get(w.subkind(g))
    _Kp, ren = w.guild_Kp(g)
    head = "  fa%d %s, %s%s%s" % (g, f[1], gk[2] if gk else "?", ", hidden" if gk and gk[5] == 1 else "",
                                  ", renegade" if ren else "")
    fu, fc = w.one(fe, "settlement"), w.one(fe, "civilization")
    s = "%s: founded %d e%d by f%d %s (%s) in s%d %s of c%d %s" % (head, f[7], fe, f[5], _fig(w, f[5]),
                                                                   FIT_WORDS[w.val(fe, "fit")], fu, _stl(w, fu), fc,
                                                                   _civ(w, fc))
    house = [x for x in w.site.values() if x[2] == HOUSE_KIND and guild_of_site(w, x[0]) == g and x[11] is None]
    if house:
        h = house[0]
        s += "; house si%d %s in s%d %s" % (h[0], h[1], h[6], _stl(w, h[6]))
    rows = chapters_of_at_end(w, g)
    per = {}
    for q in rows:
        o = w.stl[q[3]][8] if q[3] in w.stl else 0
        per[o] = per.get(o, 0) + 1
    s += "; chapters at E %d in %d realms" % (len(rows), len(per))
    order = sorted(per, key=lambda c: (-per[c], c))
    if order:
        shown = order if level == "full" else order[:4]
        s += ": " + ", ".join("c%d %s %d" % (c, _civ(w, c), per[c]) for c in shown)
        if len(order) > len(shown):
            s += " and %d more" % (len(order) - len(shown))
    dr = [e for e in w.of("guild_driven_out") if w.one(e, "guild") == g]
    if dr and FA03A:   # FA-03a 4.1: the towns and the return
        parts = []
        for e in dr:
            c = w.one(e, "civilization")
            x = "c%d %s %d (%s)" % (c, _civ(w, c), w.year(e), ", ".join("s%d %s" % (u, _stl(w, u))
                                                                         for u in w.role(e, "settlement")))
            rt = [r for r in w.of("chapter_opened") if w.val(r, "how") == 5 and w.cause_list(r) == [e]]
            if rt:
                u = w.one(rt[0], "settlement")
                x += ", returned %d s%d %s" % (w.year(rt[0]), u, _stl(w, u))
            parts.append(x)
        s += "; driven out of " + ", ".join(parts)
    elif dr:
        s += "; driven out of " + ", ".join("c%d %s %d" % (w.one(e, "civilization"), _civ(w, w.one(e, "civilization")),
                                                           w.year(e)) for e in dr)
    mv = [e for e in w.of("guild_house_moved") if w.one(e, "guild") == g]
    if mv:
        s += "; houses moved %d" % len(mv)
    return s


def guilds_block(w, level="full"):
    """13.1 item 2."""
    gs = w.guilds()
    if not gs:
        return ["[guilds]", "guilds: none"]
    f132 = w.of("guild_founded")
    fits = [w.val(e, "fit") for e in f132]
    open_rows = [q for q in w.chapters() if q[6] is None]
    realms = {w.stl[q[3]][8] for q in open_rows if q[3] in w.stl}
    f133 = w.of("chapter_opened")
    hows = [w.val(e, "how") for e in f133]
    if FA03A:   # FA-03a 4.1
        ren = sum(1 for e in f132 if w.val(e, "renegade") == 1)
        out = ["[guilds]",
               "guilds: %d (by a figure of the chronicle %d, %d of them exiles or outlaws; by a founder of record %d%s); "
               "chapters at E %d in %d realms; opened %d (by link %d, by word %d, at the end %d, returned %d); driven "
               "out %d; houses moved %d" % (
                   len(gs), sum(1 for x in fits if x != 8), sum(1 for x in fits if 3 <= x <= 7),
                   sum(1 for x in fits if x == 8), ("; renegade guilds %d" % ren) if ren else "", len(open_rows),
                   len(realms), len(f133), hows.count(1), hows.count(2), hows.count(4), hows.count(5),
                   len(w.of("guild_driven_out")), len(w.of("guild_house_moved")))]
    else:
        out = ["[guilds]", None]
    if not FA03A:
        out[1] = (
           "guilds: %d (by a figure of the chronicle %d, by a founder of record %d, renegade %d); chapters at E %d in "
           "%d realms; opened %d (by link %d, by word %d, at the end %d); driven out %d; houses moved %d" % (
               len(gs), sum(1 for x in fits if x != 8), sum(1 for x in fits if x == 8),
               sum(1 for e in f132 if w.val(e, "renegade") == 1), len(open_rows), len(realms), len(f133),
               hows.count(1), hows.count(2), hows.count(4), len(w.of("guild_driven_out")),
               len(w.of("guild_house_moved"))))
    for f in gs:
        out.append(guild_line(w, f, level))
        if level == "full":
            for q in sorted(chapters_of_at_end(w, f[0]), key=lambda q: q[3]):
                o = w.stl[q[3]][8] if q[3] in w.stl else 0
                out.append("    s%d %s (c%d %s) since %d e%d" % (q[3], _stl(w, q[3]), o, _civ(w, o), q[5], q[7]))
    return out


def realm_guilds_line(w, c):
    """13.1 item 3: `  guilds: fa<id> <name> <k>[, ...]` (None when empty). At E for a live realm; for an ended realm
    the chapters in force at its end (F-T12: rows closed at or after its ending year, in its settlements then)."""
    cr = w.civ.get(c)
    if cr is None:
        return None
    per = {}
    if cr[8] is None:
        for q in w.chapters():
            if q[6] is None and q[3] in w.stl and w.stl[q[3]][8] == c:
                per[q[1]] = per.get(q[1], 0) + 1
    else:
        y = cr[8] - 1   # r2 (F-I13, F-T12): the rows in force in its last year, in the settlements it owned then
        for q in w.chapters():
            if q[5] <= y and (q[6] is None or y < q[6]) and w.owner_at(q[3], y) == c:
                per[q[1]] = per.get(q[1], 0) + 1
    if not per:
        return None
    if FA03A:   # FA-03a 4.4: the kind's title, first letter lower-case
        def title(g):
            gk = w.gkind.get(w.subkind(g))
            t = gk[2] if gk else "?"
            return t[:1].lower() + t[1:]
        return "  guilds: " + ", ".join("fa%d %s (%s) %d" % (g, w.faction[g][1], title(g), per[g]) for g in sorted(per))
    return "  guilds: " + ", ".join("fa%d %s %d" % (g, w.faction[g][1], per[g]) for g in sorted(per))


def house_site_head(w, sid):
    """13.1 item 4: `si<id> <name>: house of <guild> (fa<k>)`."""
    s = w.site[sid]
    g = guild_of_site(w, sid)
    return "si%d %s: house of %s (fa%d)" % (sid, s[1], w.faction[g][1] if g in w.faction else "?", g)


def guilds_at(w, y):
    return sorted(f[0] for f in w.guilds() if f[7] <= y)


def chapters_at(w, u, y):
    return sorted({q[1] for q in w.chapters() if q[3] == u and q[5] <= y and (q[6] is None or q[6] > y)})


def chapter_places_at(w, g, y):
    return sorted({q[3] for q in w.chapters() if q[1] == g and q[5] <= y and (q[6] is None or q[6] > y)})


def guild_house_at(w, g, y):
    for s in sorted(w.site.values()):
        if s[2] == HOUSE_KIND and guild_of_site(w, s[0]) == g and s[9] <= y and (s[11] is None or s[11] > y):
            return s[0]
    return 0


def dump_lines(w, y):
    """13.2: `chapter <g> <u> <since>` per row in force at y, ascending (g, u)."""
    return ["chapter %d %d %d" % (q[1], q[3], q[5]) for q in sorted(w.chapters(), key=lambda q: (q[1], q[3]))
            if q[5] <= y and (q[6] is None or q[6] > y)]


# ---------------------------------------------------------------------------
# Golden vectors (the C++ port fa_03_checks.hpp's fa03_f recomputes them)
# ---------------------------------------------------------------------------

def _j(xs):
    xs = list(xs)
    return " ".join(str(x) for x in xs) if xs else "-"


def _L(L):
    return "-" if L is None else str(L)


VEC_SEED = 42


def vector_standings():
    """Hand-made standings for the candidate vectors (fields of 3.2 and exile_cites_117)."""
    base = dict(role=0, civ=1, status=1, skill=0, battles_won=0, slain=0, tower=0, host=0, place_region=0,
                deed_event=0, exile_event=0, bearer_corrupted=False, exile_cites_117=False)
    rows = [
        dict(role=3, skill=780), dict(role=3, skill=779), dict(role=3, skill=0, battles_won=3),
        dict(role=3, skill=900, battles_won=2), dict(role=3, skill=900, bearer_corrupted=True),
        dict(role=3, status=2, skill=900), dict(role=4, slain=1), dict(role=4, slain=0),
        dict(role=4, slain=5, bearer_corrupted=True), dict(role=4, status=2, slain=3), dict(role=5, tower=7),
        dict(role=5, tower=0), dict(role=5, status=2, tower=7), dict(role=2, status=2, host=4),
        dict(role=2, status=2, host=0), dict(role=2, status=1, host=4), dict(role=3, status=2, host=4),
        dict(role=4, status=2, host=4, bearer_corrupted=True), dict(role=1, status=2, host=4),
        dict(role=3, status=1, bearer_corrupted=True), dict(role=3, status=2, bearer_corrupted=True),
        dict(role=3, status=2, exile_event=50, exile_cites_117=True),
        dict(role=4, status=2, exile_event=50, exile_cites_117=False),
        dict(role=4, status=2, exile_event=0, exile_cites_117=True), dict(role=2, status=2, exile_event=50,
                                                                           exile_cites_117=True),
    ]
    return [dict(base, **r) for r in rows]


def vector_places():
    """A hand-made world for 4.2: realms 1 (bright, live, capital 10), 2 (bright, live, capital 20 ruined), 3 (dark,
    live, capital 30 invisible), 4 (dark, ended); settlements with owner, standing, visible, population, region."""
    S = lambda o, st, vi, p, r: dict(owner=o, standing=st, visible=vi, pop=p, region=r)   # noqa: E731
    stl = {10: S(1, True, True, 500, 1), 11: S(1, True, True, 900, 1), 20: S(2, False, True, 800, 2),
           21: S(2, True, True, 300, 2), 22: S(2, True, True, 300, 3), 30: S(3, True, False, 700, 3),
           31: S(3, True, True, 200, 3), 40: S(4, True, True, 999, 1), 41: S(1, True, True, 900, 4)}
    return Places(stl, {1: 10, 2: 20, 3: 30, 4: 40}, {1, 2, 3}, {1: 1, 2: 1, 3: 2, 4: 2})


def vectors():
    """name -> lines `args -> result` (integers; `-` for none or an empty list)."""
    v = {}
    v["sides"] = ["%d -> %d" % (c, side_of_camp(c)) for c in (0, 1, 2)]
    v["effective_side"] = []
    for K in (0, 1, 2):
        for ps in ((), (1,), (2,), (1, 2)):
            Kp, r = effective_side(K, set(ps))
            v["effective_side"].append("%d %s -> %d %d %d %d" % (K, _j(ps), Kp, r, int(of_side(Kp, 1)),
                                                                int(of_side(Kp, 2))))
    v["windows"] = ["%d %d %d -> %d %d" % ((E, o, la) + windows(E, o, la)) for E in (2000, 6000, 10000, 12000, 4999)
                    for o, la in ((200, 650), (250, 700), (300, 750), (350, 800), (50, 300), (0, 1000))]
    v["quiet_p"] = ["%d %s -> %d" % (p, _L(L), quiet_p(p, L)) for p in (0, 2, 4, 12, 300, 1000)
                    for L in (None, 1, 7, 50, 400)]
    edges = []
    for p in (0, 1, 4, 12, 200, 999, 1000):
        th = min(ONE, p * ONE // 1000)
        for u in sorted({max(0, th - 1) << 32, th << 32, (th << 32) | 0xFFFFFFFF, 0}):
            if u >= 1 << 64:
                continue
            edges.append("%d %d -> %d" % (p, u, int(chance_pm(u, p))))
    v["chance_pm"] = edges
    v["found_decision"] = []
    for Y in (1199, 1200, 2000, 3899, 3900, 5000):
        for cand in (0, 1):
            for L, bud in ((None, True), (3, True), (3, False)):
                u = D(VEC_SEED, STREAMS[0], Y, 1, 0, 0)
                v["found_decision"].append("%d %d %s %d -> %s" % (Y, cand, _L(L), int(bud), found_decision(
                    Y, 6000, 200, 650, cand == 1, u, 200, L, bud)))
    t = dict(shipped())
    st = vector_standings()
    v["is_candidate"] = ["%d -> %s" % (i, "".join(str(int(is_candidate(fit, x, t))) for fit in range(8)))
                         for i, x in enumerate(st)]
    stand = {i + 1: x for i, x in enumerate(st)}
    v["candidate_order"] = ["%d -> %s" % (fit, _j(candidate_order(fit, [f for f in stand if
                                                                       is_candidate(fit, stand[f], t)], stand)))
                            for fit in range(8)]
    pl = vector_places()
    v["place"] = []
    for fit in range(8):
        for civ, host, region, tower_u in ((1, 0, 1, 0), (2, 0, 2, 0), (3, 0, 3, 0), (4, 0, 1, 0), (1, 2, 3, 22),
                                           (1, 3, 2, 30), (2, 0, 4, 11), (1, 4, 3, 31)):
            x = dict(civ=civ, host=host, place_region=region, tower_settlement=tower_u)
            v["place"].append("%d %d %d %d %d -> %d %d %d" % (fit, civ, host, region, tower_u, pl.place(fit, x, 0),
                                                             pl.place(fit, x, 1), pl.place(fit, x, 2)))
    v["weighted_realm"] = []
    for C, pop in (([1], {1: 0}), ([1, 2, 3], {1: 10, 2: 0, 3: 5}), ([5, 2], {2: 3, 5: 4}),
                   ([1, 2], {1: 1000000, 2: 1})):
        W = sum(max(1, pop.get(c, 0)) for c in C)
        for u in sorted({0, 1, W - 1, W, 9, 10, 11, 2 ** 64 - 1}):
            v["weighted_realm"].append("%s %s %d -> %d" % (_j(C), _j(max(1, pop.get(c, 0)) for c in sorted(C)), u,
                                                           weighted_realm(C, pop, u)))
    v["repeats_word"] = ["%s -> %d" % (s.replace(" ", "_"), int(repeats_word(s))) for s in (
        "The Company of the Grey Shield", "The Hall of the Hall", "The Iron Tusk Band", "The Band of the band",
        "The Pit of the pit", "Thark Hold of the Hold of Khairthain", "The Red Fang of Redfang", "Moon Gate Moon",
        "The The", "Open Door of the Open-Door", "The Quiet House of the Quiet Feet")]
    v["names"] = []
    for s, d in enumerate(GUILDS, start=1):
        for reg, ban in (((), ()), (("x",), ()), (None, ()), ((), None)):
            # registry and filter: empty; ignored; every attempt-0..14 name taken; the attempt-0 name refused
            forms, em = d["forms"], d["emblems"]
            taken = set(reg or ())
            banned = set(ban or ())
            if reg is None:
                taken = {fill(forms[D(VEC_SEED, STREAMS[2], 3000, s, x, 0) % len(forms)],
                              em[D(VEC_SEED, STREAMS[2], 3000, s, x, 1) % len(em)], "Harlford", "Berec")
                         for x in range(15)}
            if ban is None:
                banned = {fill(forms[D(VEC_SEED, STREAMS[2], 3000, s, 0, 0) % len(forms)],
                               em[D(VEC_SEED, STREAMS[2], 3000, s, 0, 1) % len(em)], "Harlford", "Berec")}
            try:
                nm, emb, att = guild_name(VEC_SEED, 3000, s, d["key"], forms, em, "Harlford", "Berec", taken, banned)
                r = "%s|%s|%d" % (nm, emb, att)
            except ValueError as ex:
                r = str(ex)
            v["names"].append("%d %d %d -> %s" % (s, len(taken), len(banned), r))
        allt = {fill(f, e, "Harlford", "Berec") for f in d["forms"] for e in d["emblems"]}
        nm0 = fill(d["forms"][D(VEC_SEED, STREAMS[2], 3000, s, 0, 0) % len(d["forms"])],
                   d["emblems"][D(VEC_SEED, STREAMS[2], 3000, s, 0, 1) % len(d["emblems"])], "Harlford", "Berec")
        for extra in ((), (nm0 + " of Harlford",)):
            try:
                r = "%s|%s|%d" % guild_name(VEC_SEED, 3000, s, d["key"], d["forms"], d["emblems"], "Harlford", "Berec",
                                            allt | set(extra), set())
            except ValueError as ex:
                r = str(ex)
            v["names"].append("%d all %d -> %s" % (s, len(extra), r))
        for h in (1, 77, 4096):
            nm, att = house_name(VEC_SEED, 3000, h, d["key"], d["house_forms"], d["emblems"][0], "Harlford", set(),
                                 set())
            v["names"].append("house %d %d -> %s|%d" % (s, h, nm, att))
    v["forms_for"] = ["%s %s -> %s" % (cul, d["key"], "|".join(forms_for(d, CULTURE_FORMS.get(cul))))
                      for cul in ("dwarven", "elven", "human") for d in GUILDS]
    v["closing"] = ["%d %d %d -> %d" % (st_, Kp, side, closing(st_ == 1, Kp, side)) for st_ in (0, 1)
                    for Kp in (0, 1, 2) for side in (1, 2)]
    v["closing_waits"] = ["%d %d -> %d" % (a, b, int(closing_waits(a, b))) for a, b in ((5, 4), (5, 5), (5, 6))]
    towns = {1: dict(kind=3, standing=True, visible=True, pop=500, chapter=False, closed_at=None),
             2: dict(kind=4, standing=True, visible=True, pop=900, chapter=True, closed_at=None),
             3: dict(kind=4, standing=True, visible=True, pop=800, chapter=False, closed_at=1950),
             4: dict(kind=2, standing=True, visible=True, pop=2000, chapter=False, closed_at=None),
             5: dict(kind=5, standing=False, visible=True, pop=3000, chapter=False, closed_at=None),
             6: dict(kind=3, standing=True, visible=False, pop=3000, chapter=False, closed_at=None),
             7: dict(kind=3, standing=True, visible=True, pop=500, chapter=False, closed_at=1899)}
    v["growth_target"] = ["%d %d %d %d -> %d" % (mk, reo, n, mx, growth_target(towns, mk, 2000, reo, n, mx))
                          for mk in (1, 3, 4, 5) for reo in (0, 50, 100) for n, mx in ((0, 3), (2, 3), (3, 3))]
    v["link_list"] = []
    for partners, ov, vas in (([(3, 11), (5, 0)], 0, []), ([(3, 11)], 3, []), ([(3, 11)], 4, [2, 7]),
                              ([], 9, [1]), ([(2, 40)], 0, [2])):
        got = link_list(partners, ov, vas, {x: 100 + x for x in [ov] + vas})
        v["link_list"].append("%s | %d | %s -> %s" % (_j("%d:%d" % x for x in partners), ov, _j(vas),
                                                      _j("%d:%d" % x for x in got)))
    v["link_code"] = ["%s -> %d" % (k or "-", link_code(k)) for k in (None, "alliance_formed", "trade_opened",
                                                                     "vassal_submitted")]
    v["spread_source"] = []
    for L, S in (([(2, 5), (4, 0), (6, 9)], {4, 6}), ([(2, 5)], {3}), ([], {1}), ([(1, 3), (2, 0)], {1, 2})):
        r = spread_source(L, S)
        v["spread_source"].append("%s | %s -> %s" % (_j("%d:%d" % x for x in L), _j(sorted(S)),
                                                     "-" if r is None else "%d:%d" % r))
    v["house_how"] = ["%s %d %d -> %d" % (k, r, c, house_how(k, r, c)) for k, r, c in (
        ("sacked", 9, 9), ("settlement_captured", 9, 12), ("guild_driven_out", 0, 12), ("guild_driven_out", 12, 12))]
    v["motive"] = []
    for cor in (0, 1):
        for s in (1, 5, 6):
            for fl, fc, war in ((1, 2, 30), (1, 1, 30), (0, 2, 30), (1, 2, 0)):
                for tau in (-1, 3, 4):
                    v["motive"].append("%d %d %d %d %d %d -> %d" % (cor, s, fl, fc, war, tau, motive(
                        cor == 1, s, fl == 1, fc, 1, war, s in (5, 6), tau)))
    v["drive_p"] = ["%d %d %s -> %d" % (p, f, _L(L), drive_p(p, f, L)) for p in (0, 2, 300, 1000)
                    for f in (0, 1000, 1500, 2000, 4000) for L in (None, 1, 9, 400)]
    v["tellings"] = ["%d %d -> %d %d %d %d" % (a, b, telling_founded(a), telling_chapter(a, b), telling_driven(a, b),
                                               telling_moved(a, b)) for a in range(0, 7) for b in range(0, 7)]
    v["draws"] = ["%s %d %d %d %d -> %d" % (s, y, a, b, k, D(VEC_SEED, s, y, a, b, k)) for s in STREAMS
                  for y, a, b, k in ((0, 0, 0, 0), (1200, 1, 0, 0), (3000, 6, 15, 1), (5999, 40, 7, 0))]
    v["tuning_messages"] = []
    for e in ({}, {"enabled": 2}, {"found_permille": -1}, {"realm_chapters_max": 0}, {"realm_chapters_max": 17},
              {"spread_step_max": 0}, {"founder_skill_min": 1000001}, {"spread_permille": 1, "word_permille": 2},
              {"spread_permille": 2, "word_permille": 2}, {"drive_motive_permille": dict(just=4001, dark=0, war=0)},
              {"drive_motive_permille": dict(just=1, dark=2)}, {"word_years": 10001}):
        a = " ".join("%s=%s" % (k, (",".join("%s:%d" % kv for kv in x.items()) if isinstance(x, dict) else x))
                     for k, x in sorted(e.items())) or "-"
        v["tuning_messages"].append("%s -> %s" % (a, " | ".join(tuning_messages(dict(shipped(), **e))) or "-"))
    v["data_messages"] = []
    for name, defs in (("shipped", defs_with()),
                       ("order", [dict(d, order=d["order"] if d["order"] != 6 else 5) for d in GUILDS]),
                       ("sides", [dict(d, side="dark" if d["key"] == "company" else d["side"]) for d in GUILDS]),
                       ("window", [dict(d, open_permille=700) if d["key"] == "coven" else d for d in GUILDS]),
                       ("founder", [dict(d, founders=("exile", "spy")) if d["key"] == "thieves" else d
                                    for d in GUILDS]),
                       ("recorded", [dict(d, founders=("recorded",)) if d["key"] == "assassins" else d
                                     for d in GUILDS])):
        v["data_messages"].append("%s -> %s" % (name, " | ".join(data_messages(defs)) or "-"))
    return v


GOLDEN_HEADER = """\
# FA-03 18.3: golden values of the six guilds (generator 0.37.0, schema 18), written by
# worldgen/tests/reference/fa_03_guilds_reference.py golden (the test writer's reference, never from C++ output).
# Lines: vector <name> <count> <sha256 of the lines `args -> result`, each followed by LF> (formulas and decisions of
# 1, 2, 4.1 to 4.6, 5.1 to 5.4, 6, 7, 10.2, 10.4 and 11.1 with 10.4's shipped values and seed 42 for the draws);
# streams <the eight names of 10.1>; kinds <132 to 135 keys>; fixture <name> <sha256 of its file>;
# guilds <order> <key> <side> <hidden> <min_kind> <open> <late> (10.2 as r1 transcribes it); then the world cases of
# 18.3 from the whole-world replay (integration part 3): `case <name>`, `table <what> <sha256 of the rows' repr>` for
# the kind 2 factions, guild_kind, chapter rows, kind 8 sites, role 9 figures and the events 132 to 135 with their
# participants, values and causes, `table history <sha256>` over every history table, and `stat <key> <value>` (13.1
# item 7); `case <name> PENDING` when its world was not given (`golden PATH --inputs DIR`, DIR/<name>.db).
"""


def table_hash(rows):
    h = hashlib.sha256()
    for r in rows:
        h.update(repr(tuple(r)).encode("ascii", "backslashreplace"))
        h.update(b"\n")
    return h.hexdigest()


def world_case_lines(name, res):
    """18.3's per-case lines of a replayed world."""
    w = Rows(res)
    o = ["case %s" % name]
    o.append("table factions_2 %s" % table_hash([x for x in res.get("faction", []) if x[2] == GUILD_KIND]))
    o.append("table guild_kind %s" % table_hash(res.get("guild_kind", [])))
    o.append("table chapter %s" % table_hash([q for q in res.get("relation", []) if q[4] == "chapter"]))
    o.append("table sites_8 %s" % table_hash([x for x in res.get("site", []) if x[2] == HOUSE_KIND]))
    o.append("table figures_9 %s" % table_hash([x for x in res.get("figure", []) if x[3] == FOUNDER_ROLE]))
    ids = set(w.of(*KEY.values()))
    o.append("table events_132_135 %s" % table_hash(
        [w.ev[e] for e in sorted(ids)] + [p for p in res.get("event_participant", []) if p[0] in ids] +
        [v for v in res.get("event_value", []) if v[0] in ids] + [c for c in res.get("event_cause", []) if c[0] in ids]))
    h = hashlib.sha256()
    for tb in REPLAY_TABLES:
        h.update(("%s %s\n" % (tb, table_hash(res.get(tb, [])))).encode())
    o.append("table history %s" % h.hexdigest())
    o += ["stat %s %s" % kv for kv in stats_of_tables(w)]
    return o


def golden_text(inputs=None):
    import time
    o = [GOLDEN_HEADER.rstrip("\n")]
    with at_037():   # FA-03a: FA-03's formula vectors, streams, kinds and definitions stay 0.37.0's (fa_03_checks.hpp);
        vs = vectors()   # the fixtures and the world cases follow the version run (0.38.0: fa-03a-tests-notes R-T10)
        streams_line = "streams " + " ".join(STREAMS)
        kinds_line = "kinds " + " ".join("%d=%s" % (k, KEY[k]) for k in sorted(KEY))
        guild_lines = ["guilds %d %s %s %d %d %d %d" % (d["order"], d["key"], d["side"], d["hidden"], d["min_kind"],
                                                       d["open_permille"], d["late_permille"]) for d in GUILDS]
    for name, lines in vs.items():
        o.append("vector %s %d %s" % (name, len(lines), hashlib.sha256("".join(x + "\n" for x in lines).encode())
                                      .hexdigest()))
    o.append(streams_line)
    o.append(kinds_line)
    for name, t in fixture_tunings().items():
        o.append("fixture %s %s" % (name, hashlib.sha256(toml_text(name, t).encode()).hexdigest()))
    o += guild_lines
    for name in GOLDEN_CASES:
        p = os.path.join(inputs, name + ".db") if inputs else None
        if not (p and os.path.exists(p)):
            o.append("case %s PENDING" % name)
            continue
        tname = CASE_TUNING[name][0]
        t0 = time.time()
        res = run_named(p, tname)
        res["race"] = rows_of_db(p)["race"]   # the chronology's race rows (with_chronology zeroes `present`)
        if not res.get("meta"):   # FA-03a integration reading 3: the record year of invariant 3 needs the world's seed
            res["meta"] = rows_of_db(p).get("meta", {})
        w = Rows(res)
        t, win = tuning_named(tname)
        bad = reader_problems(w) + violations(w, dict(defaults(), **t), defs_for(tname))
        assert not bad, (name, bad[:5])
        o += world_case_lines(name, res)
        print("%s: %d events, %.1fs" % (name, len(res["event"]), time.time() - t0), file=sys.stderr)
    return "\n".join(o) + "\n"


# ---------------------------------------------------------------------------
# Self-test: hand-checked values and a hand-made world for G1 to G12
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# FA-03a golden vectors (worldgen/tests/golden/fa-03a-guilds.txt; the C++ port is fa_03a_checks.hpp's fa03a_f)
# ---------------------------------------------------------------------------

VEC_LOG = (   # a hand-made log for occ() (id, year, kind key, [(role, civilization)])
    (1, 100, "peace", (("winner", 1), ("loser", 2))),
    (2, 150, "truce", (("parties", 2), ("parties", 3))),
    (3, 200, "sacked", (("attacker", 3), ("defender", 1))),
    (4, 200, "plague_outbreak", (("civilization", 1),)),
    (5, 250, "monster_raid", (("civilization", 2),)),
    (6, 260, "trade_opened", (("partner_a", 1), ("partner_b", 3))),
    (7, 300, "artifact_corrupted", (("civilization", 3),)),
    (8, 300, "succession_disputed", (("civilization", 1),)),
    (9, 310, "cult_suppressed", (("civilization", 2),)),
    (10, 320, "war_declared", (("attacker", 1), ("defender", 2))),
    (11, 320, "famine", (("civilization", 2),)),
    (12, 330, "divine_monster", (("civilization", 3),)),
    (13, 330, "tyranny", (("civilization", 1),)),
    (14, 340, "settlement_captured", (("attacker", 2), ("defender", 3))),
    (15, 340, "war_won", (("winner", 3), ("loser", 1))),
    (16, 350, "settlement_overrun", (("civilization", 1),)),
    (17, 360, "monster_raid", (("monster", 1),)),
    (18, 360, "succession_disputed", (("claimant", 2),)),
)
VEC_WORDS = (OCC_WORDS, _OCC_038["company"], _OCC_038["coven"], _OCC_038["assassins"], (), ("trade",),
             ("monsters", "throne_disputed"))


def _w(xs):
    return ",".join(xs) if xs else "-"


def vectors_038():
    """name -> lines `args -> result` (FA-03a 1.1 to 1.6, 3.1, 3.2, 5 G13, 4.2)."""
    v = {}
    v["record_year"] = []
    for d in GUILDS_038:
        for E in (2000, 6000, 10000, 12000):
            for sp, mg in ((0, 0), (300, 50), (1000, 0), (150, 30), (500, 100), (300, 1000), (1000, 1000), (0, 1000)):
                yo, yl = windows(E, d["open_permille"], d["late_permille"])
                r = record_year_of(VEC_SEED, d["order"], E, d["open_permille"], d["late_permille"], sp, mg)
                v["record_year"].append("%d %d %d %d -> %d %d %d %d %d" % ((d["order"], E, sp, mg, yo, yl) + r))
    v["occasion_kinds"] = ["%s %d -> %d %s" % (k, OCC_KIND_IDS[k], OCC_KINDS[k][0], _w(OCC_KINDS[k][1]))
                           for k in sorted(OCC_KINDS)]
    v["occasion_search"] = []
    for words in VEC_WORDS:
        for c in (1, 2, 3, 4):
            for Y in (99, 200, 300, 340, 360):
                for ny in (0, 10, 40, 100, 300):
                    o, e = occasion_search(VEC_LOG, c, Y, ny, words)
                    v["occasion_search"].append("%s %d %d %d -> %d %d" % (_w(words), c, Y, ny, o, e))
    v["band"] = ["%d %d %d -> %d" % (fit, s, side, band_of(fit, s, side)) for fit in range(9) for s in range(1, 7)
                 for side in range(3)]
    v["drive_ppm"] = ["%d %d %s -> %d" % (p, f, _L(L), drive_ppm_p(p, f, L)) for p in (0, 1, 30, 1000, 300000, 1000000)
                      for f in (0, 30, 600, 1000, 2000, 4000) for L in (None, 1, 9, 400)]
    edges = []
    for p in (0, 1, 30, 600, 2000, 999999, 1000000):
        th = min(ONE, p * ONE // 1000000)
        for u in sorted({max(0, th - 1) << 32, th << 32, (th << 32) | 0xFFFFFFFF, 0}):
            if u < 1 << 64:
                edges.append("%d %d -> %d" % (p, u, int(chance_ppm(u, p))))
    v["chance_ppm"] = edges
    v["return_town"] = []
    for named, cap, towns in (([(5, 100), (7, 300)], 9, [(9, 900)]), ([(5, 300), (3, 300)], 9, []), ([], 9, [(4, 50)]),
                              ([], 0, [(4, 50), (2, 50), (8, 70)]), ([], 0, []), ([(6, 0)], 0, [(1, 9)])):
        v["return_town"].append("%s | %d | %s -> %d" % (_j("%d:%d" % x for x in named), cap,
                                                       _j("%d:%d" % x for x in towns), return_town(named, cap, towns)))
    v["house_choice"] = []
    for S, hold in (([(1, 500), (2, 900), (3, 800)], {2}), ([(1, 500), (2, 900)], {1, 2}), ([], set()),
                    ([(4, 10), (5, 10)], {4}), ([(4, 10), (5, 10)], set()), ([(7, 1)], {7})):
        v["house_choice"].append("%s | %s -> %d" % (_j("%d:%d" % x for x in S), _j(sorted(hold)),
                                                    house_choice(S, hold)))
    v["joiner"] = ["%s -> %d %s" % (n.replace(" ", "_"), int(has_of_word(n)), (n + joiner(n) + "Nourd Deep").replace(
        " ", "_")) for n in ("The Hall of the Golden Helm", "The Golden Helm Hall", "The Ofrin Band", "The of",
                             "The Hand-of the Velvet", "The OF Circle", "The Coven of-the Moon", "The Black Lily",
                             "Of Moon", "The Den of'the Moon")]
    v["g13"] = []
    for fit in (0, 1, 8):
        for s in (1, 3, 6):
            for side in (0, 1, 2):
                for o, cls in ((0, ()), (0, (2,)), (1, (1,)), (1, (1, 1)), (1, (2,)), (3, (1, 3)), (8, ())):
                    b = band_of(fit, s, side)
                    for bb in (b, b + 1):
                        v["g13"].append("%d %d %d %d %d %s -> %d" % (fit, s, side, o, bb, _j(cls),
                                                                    int(g13_ok(o, bb, fit, s, side, cls))))
    v["pins"] = []
    for n132, n134, n133, mv in ((6, 0, 0, (0,) * 6), (6, 3, 2, (1, 0, 1, 0, 0, 0)), (6, 5, 4, (1,) * 6),
                                 (6, 0, 0, (1,) * 6), (6, 2, 0, (0, 0, 0, 0, 0, 1))):
        walk = ["f%d" % i for i in range(n132)] + ["d%d" % i for i in range(n134)] + ["r%d" % i for i in range(n133)] + \
            ["m%d" % g for g, x in enumerate(mv) if x]
        v["pins"].append("%d %d %d %s -> %s" % (n132, n134, n133, _j(mv), _j(walk[:SUMMARY_GUILD_PINNED])))
    v["tuning_messages"] = []
    for e in ({}, {"drive_permille": 1}, {"drive_ppm": 1000001}, {"drive_ppm": -1}, {"record_span_permille": 1001},
              {"record_margin_years": 1001}, {"occasion_years": 1001}, {"return_permille": 1001},
              {"drive_motive_permille": dict(just=4001, dark=0, war=0)}):
        a = " ".join("%s=%s" % (k, (",".join("%s:%d" % kv for kv in x.items()) if isinstance(x, dict) else x))
                     for k, x in sorted(e.items())) or "-"
        v["tuning_messages"].append("%s -> %s" % (a, " | ".join(tuning_messages(dict(shipped(), **e))) or "-"))
    v["defaults"] = ["%s -> %s %s" % (f[0], _j([f[3]] if not isinstance(f[3], tuple) else f[3]),
                                      _j([f[4]] if not isinstance(f[4], tuple) else f[4])) for f in FIELDS_038]
    v["data_messages"] = []
    g = list(GUILDS_038)

    def edit(key, **kw):
        return [dict(d, **kw) if d["key"] == key else d for d in g]
    for name, defs, cf in (
            ("shipped", g, CULTURE_FORMS),
            ("unknown", edit("thieves", occasions=("trade", "riot")), None),
            ("repeated", edit("coven", occasions=("pestilence", "pestilence")), None),
            ("form", edit("college", forms=("The Collegium of {place}",) + _FORMS_038["college"][0][1:]), None),
            ("house", edit("warband", house_forms=("The Great Pit",) + _FORMS_038["warband"][1][1:]), None),
            ("culture", g, {"dwarven": {"company": ("The Hammers of {place}", "The Company of the {emblem}")}})):
        v["data_messages"].append("%s -> %s" % (name, " | ".join(data_messages_038(defs, cf)) or "-"))
    v["shipped_lists"] = ["%s -> %d %d %d %s %s" % (d["key"], len(d["emblems"]), len(d["forms"]), len(d["house_forms"]),
                                                   _w(d["occasions"]), _w(d["founders"])) for d in GUILDS_038]
    return v


GOLDEN_038 = os.path.join(REPO, "worldgen", "tests", "golden", "fa-03a-guilds.txt")
GOLDEN_038_HEADER = """\
# FA-03a (docs/specs/fa-03a-guild-followups.md r1, 7.3): golden formula vectors of the guild follow-ups (generator
# 0.38.0), written by worldgen/tests/reference/fa_03_guilds_reference.py golden-038 (the test writer's reference,
# never from C++ output). Lines: vector <name> <count> <sha256 of the lines `args -> result`, each followed by LF>
# (1.1 occasion classes, search and band; 1.2 the record year with stream 151 at seed 42; 1.3 the return's town; 1.4
# the drive per million and chance_ppm; 1.5 the house choice; 1.6 the joiner; 3.1 the tuning and its messages; 3.2 the
# data checks and the shipped lists; 4.2 the pins walk; 5 G13 on values); streams <151 and 152>; templates
# <kind> <sha256 of the 3.3 template> and salience <kind> <value>.
"""


def golden_038_text():
    use_038()
    o = [GOLDEN_038_HEADER.rstrip("\n")]
    for name, lines in vectors_038().items():
        o.append("vector %s %d %s" % (name, len(lines), hashlib.sha256("".join(x + "\n" for x in lines).encode())
                                      .hexdigest()))
    o.append("streams " + " ".join(STREAMS_038[8:]))
    for k in sorted(TEMPLATES_038):
        o.append("template %d %s" % (k, hashlib.sha256(TEMPLATES_038[k].encode()).hexdigest()))
    for k in sorted(SALIENCE_038):
        o.append("salience %d %d" % (k, SALIENCE_038[k]))
    return "\n".join(o) + "\n"


def self_test_038(c):
    """FA-03a hand-checked values."""
    use_038()
    try:
        # 1.2 at E = 6000 with the calibrated windows (200/650, 200/800, 200/700, 200/775, 200/750, 200/800)
        for (yo, yl), (lo, hi) in (((1200, 3900), (3040, 3850)), ((1200, 4800), (3670, 4750)),
                                   ((1200, 4200), (3250, 4150)), ((1200, 4650), (3565, 4600)),
                                   ((1200, 4500), (3460, 4450))):
            Y_to, Y_from, _r = record_year(yo, yl, 300, 50, 0)
            c.eq("1.2 range %d %d" % (yo, yl), (Y_from, Y_to), (lo, hi))
        c.eq("1.2 neutral", record_year(1200, 3900, 0, 0, 12345)[2], 3900)
        c.eq("1.2 span 1000", record_year(1200, 3900, 1000, 0, 2700)[1:], (1200, 1200 + 2700 % 2701))
        c.eq("1.2 margin clamps", record_year(1200, 3900, 300, 5000, 77), (1200, 1200, 1200))
        c.eq("1.2 draw mod", record_year(1200, 3900, 300, 50, 811), (3850, 3040, 3040))
        # 1.1
        c.eq("band", [band_of(0, 1, 1), band_of(0, 3, 2), band_of(8, 1, 1), band_of(8, 6, 0), band_of(3, 5, 0)],
             [1, 2, 3, 8, 0])
        c.eq("occ window edge in", occasion_search(VEC_LOG, 1, 300, 100, OCC_WORDS), (8, 8))
        c.eq("occ window edge Y-100", occasion_search(VEC_LOG, 1, 300, 200, ("war_end",)), (1, 1))
        c.eq("occ window one year out", occasion_search(VEC_LOG, 1, 301, 200, ("war_end",)), (0, 0))
        c.eq("occ largest id across classes", occasion_search(VEC_LOG, 1, 350, 100, OCC_WORDS), (4, 16))
        c.eq("occ class not listed", occasion_search(VEC_LOG, 1, 350, 100, ("trade",)), (6, 6))
        c.eq("occ role refused", occasion_search(VEC_LOG, 1, 360, 10, ("monsters",)), (4, 16))
        c.eq("occ claimant role refused", occasion_search(VEC_LOG, 2, 360, 0, OCC_WORDS), (0, 0))
        c.eq("occ claimant not civilization", occasion_search(VEC_LOG, 2, 360, 20, ("throne_disputed",)), (0, 0))
        c.eq("occ off", (occasion_search(VEC_LOG, 1, 350, 0, OCC_WORDS), occasion_search(VEC_LOG, 1, 350, 100, ())),
             ((0, 0), (0, 0)))
        # 1.4
        c.eq("drive just shipped", drive_ppm_p(1000, 30), 30)
        c.eq("drive dark, war", (drive_ppm_p(1000, 2000), drive_ppm_p(1000, 600)), (2000, 600))
        c.eq("drive cap", drive_ppm_p(1000000, 4000), 1000000)
        c.eq("drive Q4", (drive_ppm_p(1000, 600, 9), drive_ppm_p(300000, 2000, 9)), (5400, 1000000))
        th = 30 * ONE // 1000000
        c.eq("chance_ppm edges", (chance_ppm((th - 1) << 32, 30), chance_ppm(th << 32, 30)), (True, False))
        c.eq("ppm = 1000 x permille", all(chance_ppm(u << 32, 1000 * p) == chance_pm(u << 32, p)
                                          for p in (0, 1, 2, 3, 999, 1000) for u in (0, 4294966, 4294967, 8589934,
                                                                                     2 ** 32 - 1)), True)
        # 1.3, 1.5, 1.6
        c.eq("return named", return_town([(5, 100), (7, 300)], 9, [(9, 900)]), 7)
        c.eq("return capital", return_town([], 9, [(4, 950)]), 9)
        c.eq("return most populous", return_town([], 0, [(4, 50), (2, 50), (8, 70)]), 8)
        c.eq("house U'", house_choice([(1, 500), (2, 900), (3, 800)], {2}), 3)
        c.eq("house U' empty", house_choice([(1, 500), (2, 900)], {1, 2}), 2)
        c.eq("joiner of", "The Hall of the Golden Helm" + joiner("The Hall of the Golden Helm") + "Nourd Deep",
             "The Hall of the Golden Helm at Nourd Deep")
        c.eq("joiner plain", joiner("The Golden Helm Hall"), " of ")
        c.eq("joiner Ofrin", (has_of_word("The Ofrin Band"), has_of_word("The OF Circle"), has_of_word("of-the")),
             (False, True, False))   # "of-the" is the run "ofthe" (1.6 item 2)
        # 3.1, 3.2
        c.eq("drive_permille refused", tuning_messages(dict(shipped(), drive_permille=1)),
             ["history.guilds: drive_permille is replaced by drive_ppm"])
        c.eq("038 shipped tuning clean", tuning_messages(shipped()), [])
        c.eq("038 shipped data clean", data_messages_038(list(GUILDS_038), CULTURE_FORMS), [])
        c.eq("038 lists", [(len(d["emblems"]), len(d["forms"]), len(d["house_forms"])) for d in GUILDS_038],
             [(20, 4, 4)] * 6)
        c.eq("no House in a guild form", [f for d in GUILDS_038 for f in d["forms"] if "House" in f], [])
        c.eq("unknown occasion", data_messages_038(
            [dict(d, occasions=("riot",)) if d["key"] == "thieves" else d for d in GUILDS_038]),
            ["guild thieves occasion riot is unknown"])
        c.eq("emblem missing", data_messages_038(
            [dict(d, house_forms=("The Great Pit", "The {emblem} Pit")) if d["key"] == "warband" else d
             for d in GUILDS_038], {"dwarven": {"company": ("The Hammers",)}}),
            ['guild warband form "The Great Pit" has no {emblem}', 'culture dwarven guild form "The Hammers" has no '
             '{emblem}'])
        # G13
        c.eq("G13", [g13_ok(0, 1, 0, 1, 1, ()), g13_ok(0, 1, 0, 1, 1, (2,)), g13_ok(2, 1, 0, 1, 1, (2,)),
                     g13_ok(2, 1, 0, 1, 1, (2, 2)), g13_ok(2, 2, 0, 1, 1, (2,)), g13_ok(3, 5, 8, 3, 2, (3, 1))],
             [True, False, True, False, False, True])
        # the catalogue
        c.eq("kinds 038", [(k[0], [r[0] for r in k[4]], [x[0] for x in k[5]]) for k in KINDS_038][:3],
             [(132, ["guild", "founder", "civilization", "settlement", "site"],
               ["fit", "renegade", "guild_kind", "telling", "occasion", "band"]),
              (133, ["guild", "civilization", "settlement", "from"], ["how", "link", "telling"]),
              (134, ["civilization", "guild", "settlement"], ["motive", "chapters", "telling"])])
        c.eq("streams 038", (len(STREAMS), STREAMS[8:]), (10, ("hist.guilds.record_year", "hist.guilds.return")))
        c.eq("stats keys 038", STATS_KEYS[12:], ("guild_occasions", "guild_returns", "guild_returns_by_other",
                                                 "guilds_driven_by_motive", "guild_summary_pinned"))
    finally:
        unuse_038()


class Checker:
    def __init__(self):
        self.n = 0
        self.bad = []

    def eq(self, what, got, want):
        self.n += 1
        if got != want:
            self.bad.append("%s: got %r, want %r" % (what, got, want))


def hand_world():
    """A small world of rows (schema 18 columns): races human (camp 0) and orc (camp 2), both present; realms c1
    (human, capital s2), c2 (orc, capital s3); a cult fa1; guilds fa2 (company, founded by the general f1 in s1, e5)
    and fa3 (war band, a founder of record f2 in s3, e6); fa2 grows to s2 (e7); s1 is sacked and ruined (e8) and fa2's
    house moves to s2 (e9); c1 declares war on c2 (e10); fa3 grows to s4 (e11); c2 drives fa3 out of s4 (e12, motive 2,
    which violations report: the founders' realm is c2 itself; the reader checks pass)."""
    kinds = [(1, "settlement_founded", (("settlement", SETTLEMENT, 1, 1), ("founder", CIV, 1, 1)), ()),
             (2, "sacked", (("settlement", SETTLEMENT, 1, 1), ("attacker", CIV, 1, 1)), ()),
             (3, "war_declared", (("attacker", CIV, 1, 1), ("defender", CIV, 1, 1)), ())]
    kinds += [(k[0], k[1], k[4], tuple(x[0] for x in k[5])) for k in KINDS]
    res = {"event_kind": [], "event_kind_role": [], "event_kind_value": []}
    for kid, key, roles, values in kinds:
        res["event_kind"].append((kid, key, 1, 1, 1, 10, ""))
        for i, r in enumerate(roles):
            res["event_kind_role"].append((kid, i + 1, r[0], r[1], r[2], r[3] or 1))
        for i, v in enumerate(values):
            res["event_kind_value"].append((kid, i + 1, v))
    kid = {k[1]: k[0] for k in kinds}
    rid = {(k[0], r[0]): i + 1 for k in kinds for i, r in enumerate(k[2])}
    rtype = {(k[0], r[0]): r[1] for k in kinds for r in k[2]}
    ev, parts, vals, causes = [], [], [], []

    def add(key, year, ps, vs=(), cs=(), region=1, settlement=0):
        e = len(ev) + 1
        ev.append((e, year, year, kid[key], 1, region, settlement, 10))
        for i, (r, x) in enumerate(ps):
            parts.append((e, i + 1, rid[(kid[key], r)], rtype[(kid[key], r)], x))
        for i, x in enumerate(vs):
            vals.append((e, i + 1, x))
        for c in sorted(set(cs)):
            causes.append((e, c))
        return e

    for u, c in ((1, 1), (2, 1), (3, 2), (4, 2)):
        add("settlement_founded", 100, (("settlement", u), ("founder", c)), settlement=u)
    # e5: fa2 founded in s1 by the general f1 (fit 0); e6: fa3 by the founder of record f2 in s3 (fit 8)
    add("guild_founded", 2000, (("guild", 2), ("founder", 1), ("civilization", 1), ("settlement", 1), ("site", 1)),
        (0, 0, 1, 2 % 3), (1,), settlement=1)
    add("guild_founded", 2500, (("guild", 3), ("founder", 2), ("civilization", 2), ("settlement", 3), ("site", 2)),
        (8, 0, 3, 3 % 3), (3,), settlement=3)
    # e7: fa2 grows to s2; e8: s1 sacked and ruined; e9: the house moves to s2 (how 0, opened 0)
    add("chapter_opened", 2600, (("guild", 2), ("civilization", 1), ("settlement", 2)), (0, 0, (2 + 2) % 3), (5,),
        settlement=2)
    add("sacked", 3010, (("settlement", 1), ("attacker", 2)), settlement=1)
    add("guild_house_moved", 3011, (("guild", 2), ("civilization", 1), ("settlement", 2), ("site", 3), ("former", 1),
                                    ("from_settlement", 1)), (0, 0, (2 + 3) % 3), (8,), settlement=2)
    # e10: war c1 on c2; e11: fa3 grows to s4; e12: c2 drives fa3 out of s4
    add("war_declared", 3100, (("attacker", 1), ("defender", 2)))
    add("chapter_opened", 3200, (("guild", 3), ("civilization", 2), ("settlement", 4)), (0, 0, (3 + 4) % 3), (6,),
        settlement=4)
    add("guild_driven_out", 3300, (("civilization", 2), ("guild", 3)), (2, 1, (3 + 2) % 3), (10, 11), region=0)
    res["event"], res["event_participant"], res["event_value"], res["event_cause"] = ev, parts, vals, causes
    res["race"] = [(1, "human", "Human", "Humans", "human", 0, 70, 25, 1, 1, 0, 1),
                   (2, "orc", "Orc", "Orcs", "orc", 2, 50, 20, 2, 1, 0, 2)]
    res["civilization"] = [(1, "Harl", 1, 1, 1, 2, 100, 0, None, 0), (2, "Krug", 2, 2, 2, 3, 100, 0, None, 0)]
    S = lambda i, nm, o, st, ruin_y=None, ruin_e=0: (i, nm, 10 * i, 10 * i, 1, o, 100, i, o, 4, st, 1000,   # noqa
                                                     ruin_y, ruin_e, 0)
    res["settlement"] = [S(1, "Harlford", 1, 3, 3010, 8), S(2, "Wenham", 1, 1), S(3, "Gorrak", 2, 1),
                         S(4, "Snagmire", 2, 1)]
    res["settlement_census"] = [(u, 100, o, 4, 1, 1000) for u, o in ((1, 1), (2, 1), (3, 2), (4, 2))] + \
        [(1, 3010, 1, 4, 3, 0)]
    res["relation"] = [(FACTION, 2, SETTLEMENT, 1, "chapter", 2000, 3010, 5, 8),
                       (FACTION, 2, SETTLEMENT, 2, "chapter", 2600, None, 7, 0),
                       (FACTION, 3, SETTLEMENT, 3, "chapter", 2500, None, 6, 0),
                       (FACTION, 3, SETTLEMENT, 4, "chapter", 3200, 3300, 11, 12),
                       (CIV, 1, CIV, 2, "war", 3100, None, 10, 0)]
    res["site"] = [(1, "The Hall of the Grey Shield", 8, 1, 10, 10, 1, 1, 0, 2000, 5, 3011, 9, 7),
                   (2, "The Red Fang Pit", 8, 1, 30, 30, 3, 2, 0, 2500, 6, None, 0, 0),
                   (3, "The Grey Shield Hall", 8, 1, 20, 20, 2, 1, 0, 3011, 9, None, 0, 0)]
    fig = lambda i, role, civ, start: (i, "F%d" % i, "", role, 1, 1, civ, 1900, 1950, start, None, 0, 0, 0, 1,   # noqa
                                       0, 0, 0, 800)
    res["figure"] = [fig(1, 3, 1, 1), fig(2, 9, 2, 6)]
    res["faction"] = [(1, "The Sworn", 1, 1, 1, 1, 0, 1500, 1, None, 0, 0, 1, 0),
                      (2, "The Company of the Grey Shield", 2, 1, 0, 1, 1, 2000, 5, None, 0, 0, 1, 1),
                      (3, "The Red Fang Band", 2, 2, 0, 2, 2, 2500, 6, None, 0, 0, 1, 3)]
    res["guild_kind"] = [(d["order"], d["key"], d["title"], d["noun"], SIDE_CODE[d["side"]], d["hidden"],
                          d["min_kind"], d["work"]) for d in GUILDS]
    res["phase"] = [(1, 1, 1, 0, 3999, 0)]
    res["_end"] = 4000
    res["meta"] = {"seed": "1", "history_end_year": "4000"}
    return res


def corrupt(res, table, i, col, value):
    out = dict(res)
    rows = [list(r) for r in res[table]]
    rows[i][col] = value
    out[table] = [tuple(r) for r in rows]
    return out


def self_test():
    c = Checker()
    # 1: sides
    c.eq("side camps", [side_of_camp(x) for x in (0, 1, 2)], [1, 1, 2])
    c.eq("K' bright without bright", effective_side(1, {2}), (0, 1))
    c.eq("K' dark with dark", effective_side(2, {1, 2}), (2, 0))
    c.eq("K' both", effective_side(0, set()), (0, 0))
    # 4.1: windows and decisions
    c.eq("windows 6000 200 650", windows(6000, 200, 650), (1200, 3900))
    c.eq("windows 12000 350 800", windows(12000, 350, 800), (4200, 9600))
    th = 4 * ONE // 1000
    c.eq("chance at th-1", chance_pm((th - 1) << 32, 4), True)
    c.eq("chance at th", chance_pm(th << 32, 4), False)
    c.eq("before open", found_decision(1199, 6000, 200, 650, True, 0, 1000), "open")
    c.eq("no candidate", found_decision(1200, 6000, 200, 650, False, 0, 1000), "none")
    c.eq("draw yes", found_decision(1200, 6000, 200, 650, True, 0, 1), "drawn-yes")
    c.eq("draw no", found_decision(1200, 6000, 200, 650, True, (th << 32), 4), "drawn-no")
    c.eq("Q4 no budget", found_decision(1200, 6000, 200, 650, True, 0, 4, L=5, budget=False), "budget")
    c.eq("Q4 x L", found_decision(1200, 6000, 200, 650, True, (th << 32), 4, L=2), "drawn-yes")
    c.eq("certain", found_decision(3900, 6000, 200, 650, True, 2 ** 64 - 1, 0), "certain")
    c.eq("record", found_decision(3900, 6000, 200, 650, False, 0, 0), "record")
    c.eq("quiet_p", (quiet_p(4, None), quiet_p(4, 7), quiet_p(300, 7)), (4, 28, 1000))
    # 2: candidates
    t = shipped()
    st = vector_standings()
    c.eq("general by skill", is_candidate(0, st[0], t), True)
    c.eq("general skill below", is_candidate(0, st[1], t), False)
    c.eq("general by battles", is_candidate(0, st[2], t), True)
    c.eq("general corrupted", (is_candidate(0, st[4], t), is_candidate(6, st[4], t)), (False, True))
    c.eq("hero slain 1 and 0", (is_candidate(1, st[6], t), is_candidate(1, st[7], t)), (True, False))
    c.eq("forsworn", (is_candidate(5, st[8], t), is_candidate(1, st[8], t)), (True, False))
    c.eq("caster", (is_candidate(2, st[10], t), is_candidate(2, st[11], t), is_candidate(2, st[12], t)),
         (True, False, False))
    c.eq("claimant", (is_candidate(3, st[13], t), is_candidate(3, st[14], t), is_candidate(4, st[13], t)),
         (True, False, True))
    c.eq("exile corrupted", is_candidate(4, st[17], t), False)
    c.eq("deed exile", (is_candidate(7, st[21], t), is_candidate(7, st[22], t), is_candidate(7, st[24], t)),
         (True, False, False))
    stand = {1: dict(st[0], battles_won=2, skill=800), 2: dict(st[0], battles_won=2, skill=850),
             3: dict(st[0], battles_won=5, skill=700)}
    c.eq("general order", candidate_order(0, [1, 2, 3], stand), [3, 2, 1])
    stand = {4: dict(st[6], slain=2), 2: dict(st[6], slain=2), 9: dict(st[6], slain=7)}
    c.eq("hero order", candidate_order(1, [4, 2, 9], stand), [9, 2, 4])
    # 4.2: places
    pl = vector_places()
    c.eq("own capital", pl.own(1), 10)
    c.eq("own: ruined capital, most populous, then smaller id", pl.own(2), 21)
    c.eq("own: invisible capital", pl.own(3), 31)
    c.eq("place of an ended realm", pl.place(0, dict(civ=4, host=0, place_region=0), 0), 0)
    c.eq("tower settlement", pl.place(2, dict(civ=1, host=0, place_region=0, tower_settlement=11), 0), 11)
    c.eq("tower settlement invisible", pl.place(2, dict(civ=1, host=0, place_region=0, tower_settlement=30), 0), 10)
    c.eq("host of the wrong side", pl.place(3, dict(civ=1, host=3, place_region=0), 1), 0)
    c.eq("host dark side", pl.place(3, dict(civ=1, host=3, place_region=0), 2), 31)
    c.eq("wild: live owners only", pl.wild(1), 11)
    c.eq("outlaw exile: wild", pl.place(4, dict(civ=1, host=0, place_region=2), 0), 21)
    # 4.3
    c.eq("weighted 0", weighted_realm([1, 2, 3], {1: 10, 2: 0, 3: 5}, 0), 1)
    c.eq("weighted 9", weighted_realm([1, 2, 3], {1: 10, 2: 0, 3: 5}, 9), 1)
    c.eq("weighted 10", weighted_realm([1, 2, 3], {1: 10, 2: 0, 3: 5}, 10), 2)
    c.eq("weighted 11", weighted_realm([1, 2, 3], {1: 10, 2: 0, 3: 5}, 11), 3)
    c.eq("weighted wraps", weighted_realm([1, 2, 3], {1: 10, 2: 0, 3: 5}, 16), 1)
    # 4.6
    c.eq("repeat", repeats_word("Thark Hold of the Hold of Khairthain"), True)
    c.eq("short words", repeats_word("The Company of the Grey Shield"), False)
    c.eq("case", repeats_word("The Band of the band"), True)
    try:
        guild_name(1, 3000, 1, "company", ("{emblem}",), ("Aaaa Bbbb",), "P", "F", {"Aaaa Bbbb", "Aaaa Bbbb of P"},
                   set())
        c.eq("fatal", "no error", "fatal")
    except ValueError as ex:
        c.eq("fatal message", str(ex), "history: guilds: no name for guild company")
    c.eq("fallback", guild_name(1, 3000, 1, "company", ("{emblem}",), ("Aaaa Bbbb",), "P", "F", {"Aaaa Bbbb"},
                                set())[0::2], ("Aaaa Bbbb of P", 16))
    c.eq("forms of a culture", forms_for(GUILDS[0], CULTURE_FORMS["dwarven"]), CULTURE_FORMS["dwarven"]["company"])
    c.eq("forms without", forms_for(GUILDS[1], CULTURE_FORMS["dwarven"]), GUILDS[1]["forms"])
    # 5, 6, 7
    c.eq("closing", (closing(False, 1, 1), closing(True, 1, 2), closing(True, 1, 1), closing(True, 0, 2)),
         (1, 2, 0, 0))
    c.eq("growth reopen", growth_target({1: dict(kind=3, standing=True, visible=True, pop=1, chapter=False,
                                                 closed_at=1950)}, 3, 2000, 51, 0, 3), 0)
    c.eq("growth reopen edge", growth_target({1: dict(kind=3, standing=True, visible=True, pop=1, chapter=False,
                                                      closed_at=1950)}, 3, 2000, 50, 0, 3), 1)
    c.eq("link list", link_list([(3, 11)], 4, [2, 7], {4: 104, 2: 102, 7: 107}), [(2, 102), (3, 11), (4, 104),
                                                                                  (7, 107)])
    c.eq("partner also vassal", link_list([(2, 40)], 0, [2], {2: 102}), [(2, 40)])
    c.eq("motive priority", motive(True, 5, True, 2, 1, 30, True, 4), 1)
    c.eq("assassins under a dark ruler", motive(True, 6, True, 2, 1, 30, True, 4), 2)
    c.eq("just ruler", motive(False, 5, False, 2, 1, 0, True, 4), 0)
    c.eq("no motive", motive(False, 1, True, 1, 1, 30, False, 4), -1)
    c.eq("drive_p", (drive_p(2, 2000), drive_p(300, 4000), drive_p(2, 1500, 9)), (4, 1000, 27))
    # 10.2, 10.4
    c.eq("shipped data", data_messages(defs_with()), [])
    c.eq("shipped tuning", tuning_messages(shipped()), [])
    c.eq("guilds_spread", tuning_messages(dict(shipped(), spread_permille=1, word_permille=2)),
         ["spread_permille 1 is below word_permille 2"])
    for name, tn in fixture_tunings().items():
        c.eq("fixture %s" % name, tuning_messages({k: x for k, x in tn.items() if k in FIELD_NAMES}), [])
    # rows: the hand world passes G1 to G12; each corruption gives its message first
    res = hand_world()
    w = Rows(res)
    c.eq("hand world G1-G12", reader_problems(w), [])
    c.eq("hand world 2 guilds only", violations(w, dict(shipped()))[:1], ["1: guild subkinds are [1, 3]"])
    cases = [
        ("G1", corrupt(res, "guild_kind", 2, 4, 3), "corrupt table 'guild_kind': row 3: guild_kind row 3 is not an "
                                                    "echo of the data"),
        ("G2", corrupt(res, "faction", 1, 4, 5), "corrupt table 'faction': row 2: guild fa2 columns do not fit its "
                                                 "founding"),
        ("G3 subkind", corrupt(res, "faction", 2, 13, 1), "corrupt table 'faction': row 3: faction fa3 kind 2 "
                                                          "subkind 1 is not allowed"),
        ("G3 kind 1", corrupt(res, "faction", 0, 13, 2), "corrupt table 'faction': row 1: faction fa1 kind 1 "
                                                         "subkind 2 is not allowed"),
        ("G4", corrupt(res, "relation", 1, 7, 6), rel_at(res["relation"][1]) +
         "chapter since_event 6 does not open it"),
        ("G6", corrupt(res, "relation", 0, 8, 10), rel_at(res["relation"][0]) + "chapter until_event 10 does not "
                                                                                "close it"),
        ("G7", corrupt(res, "site", 2, 6, 4), "corrupt table 'site': row 3: guild house si3 does not fit its events"),
        ("G8", corrupt(res, "figure", 1, 9, 5), "corrupt table 'figure': row 2: founder f2 was not recorded by its "
                                                "founding"),
        ("G11", corrupt(res, "event_value", [i for i, v in enumerate(res["event_value"]) if v[0] == 12][1], 2, 2),
         "corrupt table 'event': row 12: guild_driven_out e12 and its rows disagree"),
    ]
    for name, r2, want in cases:
        c.eq(name, reader_problems(Rows(r2), first=True), [want])
    # G5: a second row of (fa2, s2) since 2700 while the first is open
    r2 = dict(res, relation=res["relation"] + [(FACTION, 2, SETTLEMENT, 2, "chapter", 2700, None, 7, 0)])
    got = reader_problems(Rows(r2))
    c.eq("G5", any("chapter rows overlap for fa2 in s2 in 2700" in x for x in got), True)
    # G9: the founder's role (f1 as a hero for fit 0)
    c.eq("G9", reader_problems(Rows(corrupt(res, "figure", 0, 3, 4)), first=True),
         ["corrupt table 'event': row 5: guild_founded e5 and its guild disagree"])
    # G10: from on a growth
    r2 = dict(res, event_participant=res["event_participant"] + [(7, 4, 4, 3, 2)])
    c.eq("G10", reader_problems(Rows(r2), first=True),
         ["corrupt table 'event': row 7: chapter_opened e7 and its row disagree"])
    # G12: opened 1 without a chapter row
    r2 = corrupt(res, "event_value", [i for i, v in enumerate(res["event_value"]) if v[0] == 9][1], 2, 1)
    c.eq("G12", reader_problems(Rows(r2), first=True),
         ["corrupt table 'event': row 9: guild_house_moved e9 and its houses disagree"])
    # stats, block, timeline on the hand world
    c.eq("stats", dict(stats_of_tables(w))["chapters_by_how"], "2/0/0/0/0")
    c.eq("capitals held", dict(stats_of_tables(w))["guild_capitals_held"], "2/2")
    c.eq("chapters_at", (chapters_at(w, 1, 2500), chapters_at(w, 1, 3010), chapters_at(w, 2, 3010)), ([2], [], [2]))
    c.eq("house_at", (guild_house_at(w, 2, 3010), guild_house_at(w, 2, 3011), guild_house_at(w, 3, 2499)), (1, 3, 0))
    c.eq("dump", dump_lines(w, 3250), ["chapter 2 2 2600", "chapter 3 3 2500", "chapter 3 4 3200"])
    blk = guilds_block(w, "full")
    c.eq("block head", blk[1], "guilds: 2 (by a figure of the chronicle 1, by a founder of record 1, renegade 0); "
                               "chapters at E 2 in 2 realms; opened 2 (by link 0, by word 0, at the end 0); driven out "
                               "1; houses moved 1")
    c.eq("block line", blk[2], "  fa2 The Company of the Grey Shield, Company of arms: founded 2000 e5 by f1 F1 (a "
                               "general) in s1 Harlford of c1 Harl; house si3 The Grey Shield Hall in s2 Wenham; "
                               "chapters at E 1 in 1 realms: c1 Harl 1; houses moved 1")
    c.eq("realm line", realm_guilds_line(w, 2), "  guilds: fa3 The Red Fang Band 1")
    c.eq("site head", house_site_head(w, 1), "si1 The Hall of the Grey Shield: house of The Company of the Grey "
                                             "Shield (fa2)")
    # vectors are deterministic and the golden header names them
    v1, v2 = vectors(), vectors()
    c.eq("vectors stable", v1 == v2, True)
    for name, lines in v1.items():
        c.eq("vector %s non-empty" % name, len(lines) > 0, True)
    self_test_038(c)
    print("self-test: %d checks, %d failed" % (c.n, len(c.bad)))
    for b in c.bad:
        print("  FAIL %s" % b)
    return 1 if c.bad else 0


# ---------------------------------------------------------------------------
# The whole-world replay (FA-03 integration part 3): GuildsSubsystem in the Python chain
# ---------------------------------------------------------------------------
#
# The guild rules of 3 to 8 as a subsystem of p3_conflict_reference.World, run after the pantheon and before the
# artifacts in T4, Q4 and (in E - 1) T6, on the live state of the other subsystems of the chain that
# fa_02_faiths_reference.py serves at 0.36.0 (fa_03_serve.py adds 0.37.0's catalogue and tables). It takes faction ids
# from the pantheon's sequence, site ids from the monsters' and figure ids from the figures' (17, "Shared id
# sequences"), so every later id of the chain moves as the engine's does. Written from the spec (r2) and the rulings
# of docs/reviews/fa-03-integration-notes.md; where the spec is silent the readings are F-T28 onwards in
# docs/reviews/fa-03-tests-notes.md.

GUILD_OVERRIDE = None   # (tuning, windows) of a fixture tuning for the next runs (run_named); None: the root's values
NEW_GUILD_WAITS = True  # 3.1: a guild founded in a step takes part in no rule until the next step (E - 1's T6 too)


def _toml(path):
    import tomllib
    with open(path, "rb") as f:
        return tomllib.load(f)


def guild_data_of_root(root, override=None):
    """10.2 to 10.4 of a data root: dict(t=history.guilds, defs=[the definitions by order], cforms={culture key:
    {guild key: [forms]}}); None when the root has no guild data. override (tuning, windows) replaces the tuning and
    the windows (a fixture: tuning_named)."""
    hp = os.path.join(root, "history", "guilds.toml")
    gd = os.path.join(root, "guilds")
    if not os.path.exists(hp) or not os.path.isdir(gd):
        return None
    t = dict(_toml(hp)["history"]["guilds"])
    defs = []
    for fn in sorted(os.listdir(gd)):
        if fn.endswith(".toml"):
            for key, g in _toml(os.path.join(gd, fn))["guild"].items():
                d = dict(g)
                d["key"] = key
                defs.append(d)
    defs.sort(key=lambda d: d["order"])
    cforms = {}
    cd = os.path.join(root, "cultures")
    for fn in sorted(os.listdir(cd)) if os.path.isdir(cd) else ():
        if fn.endswith(".toml"):
            for ck, c in _toml(os.path.join(cd, fn)).get("culture", {}).items():
                gf = c.get("naming", {}).get("guild_forms")
                if gf:
                    cforms[ck] = {k: list(v) for k, v in gf.items()}
    if override is not None:
        ot, win = override
        t = dict(t, **{k: v for k, v in ot.items() if k in FIELD_NAMES})
        for d in defs:
            if isinstance(win, dict):
                d["open_permille"], d["late_permille"] = win[d["order"]]
            elif win:
                d["open_permille"], d["late_permille"] = win
    return dict(t=t, defs=defs, cforms=cforms)


def fill_parts(form, emblem="", place="", founder=""):
    """A form with its slots filled: (name, parts), parts the literal runs and the slot values in form order (the
    joins of name_filtered_at_joins)."""
    vals = {"{emblem}": emblem, "{place}": place, "{founder}": founder}
    parts = []
    rest = form
    while rest:
        i = min([rest.find(k) for k in vals if rest.find(k) >= 0] or [-1])
        if i < 0:
            parts.append(rest)
            break
        if i > 0:
            parts.append(rest[:i])
        k = next(k for k in vals if rest.startswith(k, i))
        parts.append(vals[k])
        rest = rest[i + len(k):]
    parts = [x for x in parts if x]
    return "".join(parts), parts


def repeats_word_r2(name):
    """4.6 (r2): a word is a run split at spaces, of which only the ASCII letters count, lower-cased; a word of four
    letters or more appearing twice."""
    seen = set()
    for run in name.split(" "):
        wd = "".join(ch for ch in run if ("a" <= ch <= "z") or ("A" <= ch <= "Z")).lower()
        if len(wd) < 4:
            continue
        if wd in seen:
            return True
        seen.add(wd)
    return False


def _filtered(parts):
    import p1_regions_reference as rg
    return bool(rg.v8_spans(parts, rg.v8_filter()))


def pick_name(attempts, place, registry, what):
    """4.6's acceptance and fallbacks (r2, F-I8) over the attempts [(name, parts, emblem)] in order: (name, emblem)."""
    for nm, parts, em in attempts:
        if nm not in registry and not _filtered(parts) and not repeats_word_r2(nm):
            return nm, em
    ofs = [(nm + joiner(nm) + place, parts + [joiner(nm), place], em) for nm, parts, em in attempts]   # FA-03a 1.6
    for nm, parts, em in ofs:
        if nm not in registry and not _filtered(parts) and not repeats_word_r2(nm):
            return nm, em
    base = next(((nm, em) for nm, parts, em in ofs if not _filtered(parts) and not repeats_word_r2(nm)), None)
    if base is None:
        base = (ofs[0][0], ofs[0][2])
    for k in range(2, 101):
        nm = base[0] + " " + pnr.roman(k)
        if nm not in registry:
            return nm, base[1]
    raise ValueError("history: guilds: no name for %s" % what)


class Guilds:
    """GuildsSubsystem (3 to 8) for a conflict World w (installed by p3_conflict_reference.World when dat.guilds is
    set: fa_03_serve.use_037 with use_guilds())."""

    def __init__(self, w, dat, inp):
        import core_reference as cr
        self.w = w
        gd = dat.guilds
        self.t = dict(defaults(), **gd["t"])
        self.defs = {d["order"]: d for d in gd["defs"]}
        self.cforms = gd["cforms"]
        self.on = bool(self.t["enabled"])
        for s in STREAMS:
            w.keys[s] = cr.stream_key(inp.seed, s)
        self.E = inp.params["span"]
        self.present = {side_of_camp(r[5]) for r in inp.races if r[9] == 1}
        self.kind_g = {}         # guild kind s -> faction id
        self.g = {}              # faction id -> dict(s, K, Kp, ren, civ, house, emblem, event, year, step)
        self.chapters = {}       # (g, u) -> opening event (chapters_)
        self.closed_by = {}      # (g, u) -> the event that closed the last row
        self.closed_at = {}      # (g, u) -> its year (closed_at_)
        self.bars = {}           # (g, c) -> B
        self.founders = set()
        self.deed, self.exile = {}, {}
        self.cursor = 1
        self.step_no = 0
        self.draws = {s: 0 for s in STREAMS}
        self.log = []
        # FA-03a (0.38.0): record_year_ (1.2), pending_ (1.3), the towns each 134 named, the returns-by-other count
        self.record_year_ = None
        self.pending = {}
        self.named134 = {}
        self.returns_by_other = 0

    # --- reads
    def civ(self, c):
        return self.w.civ(c)

    def live(self, c):
        cv = self.civ(c)
        return cv["ended_year"] is None and self.w.visible(cv)

    def side(self, c):
        return side_of_camp(self.w.race[self.civ(c)["race"]][5])

    def of_side(self, Kp, c):
        return Kp == 0 or self.side(c) == Kp

    def stl(self, u):
        return self.w.stl(u)

    def sok(self, u):
        s = self.stl(u)
        return self.w.standing(s) and self.w.visible(s)

    def owner(self, u):
        return self.stl(u)["owner_civ"]

    def cap(self, c):
        u = self.civ(c)["capital"]
        return u if u and self.sok(u) and self.owner(u) == c else 0

    def most_pop(self, us):
        us = [u for u in us if self.sok(u)]
        return min(us, key=lambda u: (-self.stl(u)["population"], u)) if us else 0

    def towns_of(self, c):
        return [s["id"] for s in self.w.settlements if s["owner_civ"] == c]

    def realm_place(self, c):
        return self.cap(c) or self.most_pop(self.towns_of(c))

    def reach(self, g):
        return sorted({self.owner(u) for (h, u) in self.chapters if h == g and self.owner(u)})

    def chapters_in(self, g, c):
        return sorted(u for (h, u) in self.chapters if h == g and self.owner(u) == c)

    def barred(self, g, c):
        return self.w.year < self.bars.get((g, c), 0)

    def L(self):
        return self.w.years if self.w.quiet_used is not None else None

    def blocked(self, c):
        return self.w.quiet_used is not None and self.w.quiet_events_left(c) <= 0

    def D(self, s, a, b, k):
        self.draws[s] += 1
        return self.w.draw(s, a, b, k)

    def guild_ids(self):
        return sorted(g for g, x in self.g.items() if not (NEW_GUILD_WAITS and x["step"] == self.step_no))

    # --- the steps (3.1)
    def t4(self):
        self.step_no += 1
        if self.on:
            self.run()

    def q4(self):
        self.step_no += 1
        if self.on:
            self.run()

    def t6(self):
        if not self.on or self.w.year != self.E - 1:
            return
        self.closings()
        self.house_moves()
        self.founding(late=True)
        self.sweep()

    def run(self):
        self.closings()
        self.driven_out()
        self.house_moves()
        if FA03A:
            self.returns()   # FA-03a 1: returns after the house moves
        self.capital_rule()
        self.growth()
        self.spread()
        self.founding()

    # --- events and rows
    def open_chapter(self, g, u, e):
        self.w.open_rel((FACTION, g, SETTLEMENT, u, "chapter"), e)
        self.chapters[(g, u)] = e

    def close_chapter(self, g, u, e):
        self.w.close_rel((FACTION, g, SETTLEMENT, u, "chapter"), e)
        del self.chapters[(g, u)]
        self.closed_by[(g, u)] = e
        self.closed_at[(g, u)] = self.w.year

    def chapter_opened(self, g, u, how, frm=0, link=0, causes=()):
        w = self.w
        ps = (("guild", FACTION, g), ("civilization", CIV, self.owner(u)), ("settlement", SETTLEMENT, u))
        if how == 1:
            ps += (("from", CIV, frm),)
        e = w.append("chapter_opened", region=self.stl(u)["region"], settlement=u, participants=ps,
                     values=(how, link, (g + u) % 3), causes=tuple(sorted(set(x for x in causes if x))))
        self.open_chapter(g, u, e)
        self.log.append((w.year, "chapter", g, u, how, e))
        return e

    def first_opening(self, g, c):
        """The opening event of g's chapter in c with the smallest settlement id."""
        us = self.chapters_in(g, c)
        return self.chapters[(g, us[0])] if us else 0

    # --- 5.1 closings
    def closings(self):
        live_g = set(self.guild_ids())
        for (g, u) in sorted(self.chapters):
            if g not in live_g:
                continue
            s = self.stl(u)
            if not self.w.standing(s):
                ev = s["ruin_event"] or s["owner_event"]
            elif s["owner_civ"] == 0:
                ev = s["owner_event"]
            elif self.g[g]["Kp"] != 0 and not self.of_side(self.g[g]["Kp"], s["owner_civ"]):
                ev = s["owner_event"]
            else:
                continue
            if ev < self.chapters[(g, u)]:
                continue   # an ending event older than the row's opening waits
            self.close_chapter(g, u, ev)
            self.log.append((self.w.year, "closed", g, u, ev))

    # --- 7 driven out
    def motive(self, g, c):
        w = self.w
        x = self.g[g]
        fv = w.figures
        rb = fv.reign_brief(c)
        if rb["corrupt_event"] and x["s"] != 6:
            return 1, rb["corrupt_event"]
        G = x["civ"]
        if G != c and self.live(G):
            best = 0
            for war in w.wars:
                if not war["open"] or G not in (war["a"], war["b"]):
                    continue
                other = war["b"] if G == war["a"] else war["a"]
                side = 0 if G == war["a"] else 1   # P5-04 7.6: an ally's side, 0 the defender's, 1 the attacker's
                if c == other or any(r["open"] and r["z"] == c and r["side"] == side for r in war.get("allies", ())):
                    if not best or war["w"] < best:
                        best = war["w"]
            if best:
                return 2, best
        if self.defs[x["s"]]["hidden"] and fv.temper(c) == 4:
            f = fv.ruler_figure(c)
            se = fv.fig(f)["start_event"] if f else 0
            return 0, (se if se and w.events[se - 1]["key"] == "came_to_rule" else 0)
        return -1, 0

    def driven_out(self):
        w, t = self.w, self.t
        for g in self.guild_ids():
            R = self.reach(g)
            if len(R) < 2:
                continue
            for c in R:
                if not self.live(c):
                    continue
                m, mc = self.motive(g, c)
                if m < 0:
                    continue
                f = t["drive_motive_permille"][MOTIVE_KEYS[m]]
                if FA03A:   # FA-03a 1.4: per million
                    p = drive_ppm_p(t["drive_ppm"], f, self.L())
                else:
                    p = quiet_p(min(1000, min(1000000, t["drive_permille"] * f // 1000)), self.L())
                if self.blocked(c):
                    continue
                u_ = self.D("hist.guilds.drive", g, c, 0)
                if not (chance_ppm(u_, p) if FA03A else chance_pm(u_, p)):
                    continue
                us = self.chapters_in(g, c)
                causes = sorted({self.chapters[(g, us[0])], mc} - {0})
                ps = (("civilization", CIV, c), ("guild", FACTION, g))
                if FA03A:   # FA-03a 1.3: one `settlement` per chapter row it closes, ascending
                    ps += tuple(("settlement", SETTLEMENT, u) for u in us)
                e = w.append("guild_driven_out", participants=ps, values=(m, len(us), (g + c) % 3),
                             causes=tuple(causes))
                for u in us:
                    self.close_chapter(g, u, e)
                self.bars[(g, c)] = w.year + t["return_years"]
                if FA03A:
                    self.pending[(g, c)] = e
                    self.named134[e] = list(us)
                self.log.append((w.year, "driven", g, c, m, e))
                break

    # --- 6 the mother house
    def house_moves(self):
        w = self.w
        m = w.monsters
        for g in self.guild_ids():
            x = self.g[g]
            v = m.site(x["house"])["settlement"]
            if (g, v) in self.chapters:
                continue
            ce = self.closed_by[(g, v)]
            how = 2 if w.events[ce - 1]["key"] == "guild_driven_out" else (0 if ce == self.stl(v)["ruin_event"] else 1)
            Kp = x["Kp"]
            U = [u for (h, u) in self.chapters if h == g and self.sok(u) and self.owner(u) and
                 self.live(self.owner(u)) and self.of_side(Kp, self.owner(u))]
            opened = 0
            if FA03A and FA03A_HOUSE:   # FA-03a 1.5: avoid a town holding another guild's open house
                others = set()
                for h2_, y2 in self.g.items():
                    st2 = m.site(y2["house"])
                    if h2_ != g and st2["ended_year"] is None:
                        others.add(st2["settlement"])

                def choose(S):
                    return self.most_pop([y for y in S if y not in others]) or self.most_pop(S)
            else:
                choose = self.most_pop
            u = choose(U)
            if not u:
                opened = 1
                al = [s["id"] for s in w.settlements if s["owner_civ"] and self.live(s["owner_civ"])]
                u = choose([y for y in al if self.of_side(Kp, self.owner(y)) and not self.barred(g, self.owner(y))])
                if not u:
                    u = choose(al)
                if not u:
                    continue   # none at all: the rule waits
                if (g, u) in self.chapters:
                    opened = 0   # L-G9: into a chapter whose closing waits
            c = self.owner(u)
            if self.blocked(c):
                continue
            h2 = m.next_site_id() if hasattr(m, "next_site_id") else len(m.sites) + 1
            name = self.house_name(g, h2, u)
            st = self.stl(u)
            e = w.append("guild_house_moved", region=st["region"], settlement=u,
                         participants=(("guild", FACTION, g), ("civilization", CIV, c), ("settlement", SETTLEMENT, u),
                                       ("site", SITE, h2), ("former", SITE, x["house"]),
                                       ("from_settlement", SETTLEMENT, v)),
                         values=(how, opened, (g + h2) % 3), causes=(ce,))
            m.end_site(x["house"], e, ABANDONED, year=w.year)
            self.open_house(h2, name, u, c, e)
            x["house"] = h2
            if opened:
                self.open_chapter(g, u, e)
            self.log.append((w.year, "moved", g, v, u, how, opened, e))

    def open_house(self, h, name, u, c, e):
        m = self.w.monsters
        st = self.stl(u)
        if h != len(m.sites) + 1:
            _pcr().fatal("history: monsters: open_site: site %d of kind 8 is not the next site" % h)
        m.sites.append(dict(id=h, name=name, kind=HOUSE_KIND, region=st["region"], x=st["x"], y=st["y"], settlement=u,
                            founder=c, monster=0, origin_year=self.w.year, origin_event=e, ended_year=None,
                            ending_event=0, ending=0, hostile=None))

    # --- 5.2 the capital rule
    def capital_rule(self):
        for g in self.guild_ids():
            for c in self.reach(g):
                if not self.live(c) or self.barred(g, c):
                    continue
                k = self.cap(c)
                if not k or (g, k) in self.chapters or self.blocked(c):
                    continue
                self.chapter_opened(g, k, 3, causes=(self.first_opening(g, c),))

    # --- 5.3 growth
    def growth(self):
        t = self.t
        Y = self.w.year
        for g in self.guild_ids():
            mk = self.defs[self.g[g]["s"]]["min_kind"]
            for c in self.reach(g):
                if not self.live(c) or self.barred(g, c):
                    continue
                if len(self.chapters_in(g, c)) >= t["realm_chapters_max"]:
                    continue
                T = [u for u in self.towns_of(c) if self.sok(u) and self.stl(u)["kind"] >= mk and
                     (g, u) not in self.chapters and
                     not ((g, u) in self.closed_at and self.closed_at[(g, u)] > Y - t["reopen_years"])]
                if not T or self.blocked(c):
                    continue
                if not chance_pm(self.D("hist.guilds.grow", g, c, 0), quiet_p(t["grow_permille"], self.L())):
                    continue
                self.chapter_opened(g, self.most_pop(T), 0, causes=(self.first_opening(g, c),))

    # --- 5.4 spread and word
    def links(self, a):
        w = self.w
        al = w.alliances
        partners = al.partners(a) if al is not None else []
        v = getattr(w, "vassalage", None)
        if v is None:
            return sorted(dict(partners).items())
        d = dict(partners)
        o = v.overlord(a)
        if o and o not in d:
            d[o] = v.bond_event(a)
        for z in v.vassals(a):
            if z not in d:
                d[z] = v.bond_event(z)
        return sorted(d.items())

    def spread(self):
        w, t = self.w, self.t
        Y = w.year
        for g in self.guild_ids():
            x = self.g[g]
            S = set(self.reach(g))
            n = 0
            for a in w.avc():
                if n >= t["spread_step_max"]:
                    break
                if a in S or not self.of_side(x["Kp"], a) or self.barred(g, a):
                    continue
                tt = self.realm_place(a)
                if not tt:
                    continue
                src = next(((c, e) for c, e in self.links(a) if c in S), None)
                if src is not None:
                    if self.blocked(a):
                        continue
                    if chance_pm(self.D("hist.guilds.spread", g, a, 0), quiet_p(t["spread_permille"], self.L())):
                        c, e = src
                        code = 1 if not e else {"alliance_formed": 1, "trade_opened": 2,
                                                "vassal_submitted": 3}[w.events[e - 1]["key"]]
                        self.chapter_opened(g, tt, 1, frm=c, link=code, causes=(self.first_opening(g, c), e))
                        n += 1
                elif Y - x["year"] >= t["word_years"]:
                    if self.blocked(a):
                        continue
                    if chance_pm(self.D("hist.guilds.word", g, a, 0), quiet_p(t["word_permille"], self.L())):
                        self.chapter_opened(g, tt, 2, causes=(x["event"],))
                        n += 1

    # --- 8 the end sweep
    def sweep(self):
        w = self.w
        for g in self.guild_ids():
            x = self.g[g]
            if x["ren"]:
                continue
            for c in w.avc():
                if not self.of_side(x["Kp"], c) or self.barred(g, c):
                    continue
                k = self.cap(c)
                if not k or (g, k) in self.chapters:
                    continue
                self.chapter_opened(g, k, 4, causes=(x["event"],))

    # --- 3.2 the figures' standing (sync_deeds) and 4.1 founding
    def sync_deeds(self):
        w = self.w
        kinds = ("exiled", "battle_led", "hero_rose", "monster_slain_by_hero", "tower_founded", "bearer_corrupted")
        roles = ("figure", "winner_general", "loser_general", "hero")
        for e in range(self.cursor, len(w.events) + 1):
            ev = w.events[e - 1]
            if ev["key"] not in kinds:
                continue
            seqs = {q["seq"]: q["role"] for q in w.cat_by_key[ev["key"]]["roles"]}
            for _i, sq, typ, f in ev["participants"]:
                role = seqs[sq]
                if typ == FIGURE and role in roles:
                    self.deed[f] = max(self.deed.get(f, 0), e)
                    if ev["key"] == "exiled" and role == "figure":
                        self.exile[f] = e
        self.cursor = len(w.events) + 1

    def standing(self, fid):
        fv = self.w.figures
        f = fv.fig(fid)
        st = dict(role=f["role"], civ=f["civ"], status=f["status"], skill=f["skill"] if f["role"] == 3 else 0,
                  battles_won=f["battles_won"], slain=len(f["slain"]), tower=0, host=0, place_region=0,
                  deed_event=self.deed.get(fid, f["start_event"]), exile_event=self.exile.get(fid, 0),
                  bearer_corrupted=bool(f.get("corrupted")) and f["role"] in (3, 4))
        if f["role"] == 5 and f["status"] == 1:
            st["tower"] = fv.caster_site(fid)
        if f["status"] == 2:
            st["host"], st["place_region"] = f["host"], f["place"]
        ee = st["exile_event"]
        st["exile_cites_117"] = bool(ee) and any(self.w.events[x - 1]["key"] == "artifact_corrupted"
                                                 for x in self.w.events[ee - 1]["causes"])
        if st["tower"]:
            st["tower_settlement"] = self.w.monsters.site(st["tower"])["settlement"]
        return st

    def wild(self, region):
        return self.most_pop([s["id"] for s in self.w.settlements if s["region"] == region and s["owner_civ"] and
                              self.live(s["owner_civ"])])

    def place(self, fit, st, Kp):
        """4.2: P(f), 0 none or not owned by a live realm of the side."""
        if fit in (0, 1, 6):
            u = self.realm_place(st["civ"])
        elif fit == 2:
            ts = st.get("tower_settlement", 0)
            u = ts if ts and self.sok(ts) else self.realm_place(st["civ"])
        elif fit in (3, 4):
            u = self.realm_place(st["host"]) if st["host"] else self.wild(st["place_region"])
        elif fit == 5:
            u = self.wild(st["place_region"])
        elif fit == 7:
            u = self.realm_place(st["host"]) if st["host"] else 0
            if not u:
                u = self.wild(st["place_region"])
        else:
            u = 0
        if not u:
            return 0
        o = self.owner(u)
        return u if o and self.live(o) and self.of_side(Kp, o) else 0

    def candidate(self, defn, figs, stand, Kp, tried):
        for word in defn["founders"]:
            fit = FIT[word]
            ids = [f for f in figs if f not in self.founders and f not in tried and is_candidate(fit, stand[f], self.t)]
            if fit in (0, 1, 2, 6):
                ids = [f for f in ids if self.live(stand[f]["civ"]) and self.of_side(Kp, stand[f]["civ"])]
            for f in candidate_order(fit, ids, stand):
                P = self.place(fit, stand[f], Kp)
                if P:
                    return f, fit, P
        return None

    def founding(self, late=False):
        w, t = self.w, self.t
        fv = w.figures
        self.sync_deeds()
        figs = [f["id"] for f in fv.figs if f["status"] in (1, 2)]
        stand = {f: self.standing(f) for f in figs}
        tried = set()
        Y = w.year
        for s in range(1, 7):
            if s in self.kind_g or s not in self.defs:
                continue
            defn = self.defs[s]
            K = SIDE_CODE[defn["side"]]
            Kp, ren = effective_side(K, self.present)
            yo, yl = self.E * defn["open_permille"] // 1000, self.E * defn["late_permille"] // 1000
            if FA03A:
                yl = self.rec_year(s)   # FA-03a 1.2: the record year replaces the close in the test
            if Y < yo:
                continue
            F = self.candidate(defn, figs, stand, Kp, tried)
            if F is not None:
                tried.add(F[0])
            if late and F is None and K != 0 and not any(self.live(c) and self.of_side(Kp, c) for c in w.avc()):
                Kp, ren = 0, 1   # 4.4: no live realm of its side: renegade for life
                F = self.candidate(defn, figs, stand, Kp, tried)
                if F is not None:
                    tried.add(F[0])
            if Y < yl and not late:
                if F is None:
                    continue
                f, fit, P = F
                if self.blocked(self.owner(P)):
                    continue
                if chance_pm(self.D("hist.guilds.found", s, 0, 0), quiet_p(t["found_permille"], self.L())):
                    self.found(s, f, fit, P, Kp, ren)
                continue
            if F is not None:
                f, fit, P = F
                if self.blocked(self.owner(P)):
                    continue
                self.found(s, f, fit, P, Kp, ren)
                continue
            C = [c for c in w.avc() if self.of_side(Kp, c) and self.cap(c)]
            if not C:
                continue
            pop = {c: sum(self.stl(u)["population"] for u in self.towns_of(c) if self.sok(u)) for c in C}
            if FA03A:   # FA-03a 1.1: over C_occ when it is not empty
                C = [c for c in C if self.occ(s, c, Y)[0]] or C
            c = weighted_realm(C, pop, self.D("hist.guilds.place", s, 0, 0))
            if self.blocked(c):
                continue
            self.found(s, 0, 8, self.cap(c), Kp, ren)

    def found(self, s, f, fit, P, Kp, ren):
        """4.5's writes."""
        w = self.w
        fv, pan, m = w.figures, w.pantheon, w.monsters
        defn = self.defs[s]
        g = len(pan.cults) + 1
        h = len(m.sites) + 1
        if fit == 8:
            f = fv.next_figure_id()
        st = self.stl(P)
        c = st["owner_civ"]
        cause = st["founding_event"] if fit == 8 else self.deed.get(f, fv.fig(f)["start_event"])
        vals, causes = (fit, ren, s, g % 3), (cause,)
        if FA03A:   # FA-03a 1.1: occasion and band; causes
            o, oe = self.occ(s, c, w.year)
            vals += (o, band_of(fit, s, SIDE_CODE[defn["side"]]))
            if FA05:   # FA-05 5.3: opener from the cited occasion's year
                vals += (opener_of(o, w.events[oe - 1]["year"] if o else 0, w.year),)
            if fit == 8:
                causes = (oe,) if o else (cause,)
            else:
                causes = tuple(sorted({cause, oe} - {0}))
        e = w.append("guild_founded", region=st["region"], settlement=P,
                     participants=(("guild", FACTION, g), ("founder", FIGURE, f), ("civilization", CIV, c),
                                   ("settlement", SETTLEMENT, P), ("site", SITE, h)),
                     values=vals, causes=causes)
        if fit == 8:
            fv.raise_founder(f, c, defn["founder_ages"], e)
        ck = w.culture[self.civ(c)["culture"]][1]
        forms = self.cforms.get(ck, {}).get(defn["key"]) or defn["forms"]
        fr = fv.fig(f)
        bare = fr["name"] + (" " + pnr.roman(fr["regnal"]) if fr.get("regnal") else "")
        att = []
        for tt in range(16):
            form = forms[self.D("hist.guilds.name", s, tt, 0) % len(forms)]
            em = defn["emblems"][self.D("hist.guilds.name", s, tt, 1) % len(defn["emblems"])]
            nm, parts = fill_parts(form, em, st["name"], bare)
            att.append((nm, parts, em))
            if nm not in w.registry and not _filtered(parts) and not repeats_word_r2(nm):
                break
        name, emblem = pick_name(att, st["name"], w.registry, "guild %s" % defn["key"])
        w.registry.add(name)
        x = dict(s=s, K=SIDE_CODE[defn["side"]], Kp=Kp, ren=ren, civ=c, house=h, emblem=emblem, event=e, year=w.year,
                 step=self.step_no, name=name, founder=f)
        self.g[g] = x
        self.kind_g[s] = g
        hname = self.house_name(g, h, P)
        self.open_house(h, hname, P, c, e)
        # a guild entry in the pantheon's faction list (shared ids, 3.2): status 0 so the cult loops (status 1) skip it
        pan.cults.append(dict(id=g, kind=GUILD_KIND, name=name, god=0, civ=c, founder=f, seat=h, founded=w.year,
                              event=e, status=0, ended=None, ending_event=0, ending=0, sanctum=0, serial=w.serial,
                              prophet=False, row=(g, name, GUILD_KIND, c, 0, f, h, w.year, e, None, 0, 0, 1, s)))
        self.open_chapter(g, P, e)
        self.founders.add(f)
        self.log.append((w.year, "founded", s, g, f, fit, P, c, e))

    # --- FA-03a 1.2 the record year (computed once, at the first use; a pure function of the seed, s, Y_open(s))
    def rec_year(self, s):
        if self.record_year_ is None:
            self.record_year_ = {}
            t = self.t
            for s2, d in sorted(self.defs.items()):
                yo, yl = self.E * d["open_permille"] // 1000, self.E * d["late_permille"] // 1000
                u = pnr.draw(self.w.keys["hist.guilds.record_year"], yo, s2, 0, 0)
                self.draws["hist.guilds.record_year"] += 1
                self.record_year_[s2] = record_year(yo, yl, t["record_span_permille"], t["record_margin_years"], u)[2]
        return self.record_year_[s]

    # --- FA-03a 1.1 occ(s, c, Y): the largest id among the log's events of the window of a listed class naming c
    def occ(self, s, c, Y):
        import bisect
        ny = self.t["occasion_years"]
        cl = occasion_classes(self.defs[s].get("occasions"))
        if ny == 0 or not cl:
            return 0, 0
        ev = self.w.events
        i = bisect.bisect_left(ev, Y - ny, key=lambda x: x["year"])
        best = (0, 0)
        for x in ev[i:]:
            if x["year"] > Y:
                break
            oc = OCC_KINDS.get(x["key"])
            if oc is None or oc[0] not in cl:
                continue
            seqs = self._role_seqs(x["key"], oc[1])
            if any(sq in seqs and typ == CIV and ent == c for _i, sq, typ, ent in x["participants"]):
                best = (oc[0], x["id"])
        return best

    def _role_seqs(self, key, roles):
        cache = self.__dict__.setdefault("_rs", {})
        if key not in cache:
            cache[key] = {q["seq"] for q in self.w.cat_by_key[key]["roles"] if q["role"] in roles}
        return cache[key]

    # --- FA-03a 1.3 returns (T4, Q4, after 6)
    def returns(self):
        w, t = self.w, self.t
        Y = w.year
        for (g, c) in sorted(self.pending):
            if Y < self.bars.get((g, c), 0):
                continue
            x = self.g[g]
            reached = c in self.reach(g)
            if not self.live(c) or reached or (x["Kp"] != 0 and self.side(c) != x["Kp"]):
                if reached:
                    self.returns_by_other += 1
                del self.pending[(g, c)]
                continue
            e134 = self.pending[(g, c)]
            named = [u for u in self.named134.get(e134, []) if self.owner(u) == c and self.sok(u)]
            tt = self.most_pop(named) or self.cap(c) or self.most_pop(self.towns_of(c))
            if not tt:
                continue   # wait
            p = t["return_permille"]
            if self.L() is not None:
                p = min(1000, p * self.L())
                if self.blocked(c):
                    continue
            if chance_pm(self.D("hist.guilds.return", g, c, 0), p):
                self.chapter_opened(g, tt, 5, causes=(e134,))
                del self.pending[(g, c)]

    def house_name(self, g, h, u):
        w = self.w
        x = self.g[g]
        defn = self.defs[x["s"]]
        place = self.stl(u)["name"]
        att = []
        for tt in range(16):
            form = defn["house_forms"][self.D("hist.guilds.house_name", h, tt, 0) % len(defn["house_forms"])]
            nm, parts = fill_parts(form, x["emblem"], place)
            att.append((nm, parts, x["emblem"]))
            if nm not in w.registry and not _filtered(parts) and not repeats_word_r2(nm):
                break
        name, _em = pick_name(att, place, w.registry, "house of guild %s" % defn["key"])
        w.registry.add(name)
        return name


def _pcr():
    import p3_conflict_reference as pcr
    return pcr


def faction_rows_with_guilds(pan):
    """P5-08 9's faction rows with the guild rows (kind 2, subkind s) in id order; a cult row gains subkind 0."""
    out = []
    for k in pan.cults:
        if k.get("kind") == GUILD_KIND:
            out.append(k["row"])
        else:
            out.append((k["id"], k["name"], 1, k["civ"], k["god"], k["founder"], k["seat"], k["founded"], k["event"],
                        k["ended"], k["ending_event"], k["ending"], k["status"], 0))
    return out


def run_named(path, tname="shipped", root=None):
    """The 0.37.0 history (the fa_03_serve chain with the guilds) on the geography of `path`, with the guild tuning
    `tname` (shipped: the root's own; a fixture: its values and windows over the root's)."""
    global GUILD_OVERRIDE
    import fa_03_serve as s3
    import fa_02_faiths_reference as f2
    root = root or os.path.join(REPO, "game", "data")
    import fa_04_serve as s4
    if s4.SERVING:   # FA-04 integration part 2: run through fa_04_serve, the guild worlds are 0.39.0 worlds (orders on)
        s4.use_orders_chain()
    else:
        s3.use_guilds_chain()
    GUILD_OVERRIDE = None if tname == "shipped" else tuning_named(tname)
    try:
        base, blight, rv = f2.data_of_root(root)
        res = f2.run_world(path, f2.data_036("shipped", base, blight, rv, vassal_root=f2.stripped_root(root)))
    finally:
        GUILD_OVERRIDE = None
    return f2.with_chronology(res)


REPLAY_TABLES = ("event", "event_participant", "event_cause", "event_value", "civilization", "settlement",
                 "settlement_census", "region_control", "relation", "region_name", "beast_population", "monster",
                 "site", "race_relation", "settlement_race", "faction", "figure", "book", "artifact",
                 "artifact_holding", "guild_kind")


def strip_038(rep):
    """The reduction check (FA-03a, a 0.37.0 world): the replay's rows without what 0.38.0 adds to them whatever the
    tuning (132 values occasion and band, 134 role settlement), so a neutral 0.38.0 replay compares with 0.37.0."""
    kind = {e[0]: e[3] for e in rep.get("event", [])}
    out = dict(rep)
    out["event_value"] = [v for v in rep.get("event_value", []) if not (kind.get(v[0]) == 132 and v[1] in (5, 6))]
    out["event_participant"] = [p for p in rep.get("event_participant", [])
                                if not (kind.get(p[0]) == 134 and p[2] == 3)]
    out["event"] = [tuple(e[:7]) + (SALIENCE_037_134,) if e[3] == 134 and e[7] == SALIENCE_038[134] else e
                    for e in rep.get("event", [])]   # 4.2: the salience of 134 (55 -> 65)
    return out


SALIENCE_037_134 = 55


def replay_differences(path, tname="shipped", root=None, file_rows=None, neutral=False):
    """Every history table of the replay against the world file: ["table T differs at row i: file ..., replay ..."].
    neutral: the FA-03a reduction check (a 0.37.0 world, tname "neutral:<name>", strip_038 on the replay)."""
    res = file_rows or rows_of_db(path)
    rep = run_named(path, tname, root)
    if neutral:
        rep = strip_038(rep)
    out = []
    for tb in REPLAY_TABLES:
        a = [tuple(None if x == -1 else x for x in r) for r in res.get(tb, [])]
        b = [tuple(None if x == -1 else x for x in r) for r in rep.get(tb, [])]
        if a != b:
            i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
            out.append("replay: table %s differs at row %d of %d/%d: file %s, replay %s" % (
                tb, i, len(a), len(b), a[i] if i < len(a) else None, b[i] if i < len(b) else None))
    return out, rep


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

def _opt(argv, name, default=None):
    return argv[argv.index(name) + 1] if name in argv and argv.index(name) + 1 < len(argv) else default


def _paths(argv):
    skip = {i + 1 for i, a in enumerate(argv) if a in ("--tuning", "--data", "--version", "--inputs")}
    return [a for i, a in enumerate(argv) if not a.startswith("--") and i not in skip]


def cmd_fixtures(_argv):
    os.makedirs(DATA_DIR, exist_ok=True)
    bad = 0
    for name, t in fixture_tunings().items():
        p = os.path.join(DATA_DIR, name + ".toml")
        with open(p, "w", encoding="ascii", newline="\n") as f:
            f.write(toml_text(name, t))
        back = read_fixture(p)
        if back != t:
            print("fixture %s does not read back" % name)
            bad += 1
        msgs = tuning_messages({k: v for k, v in back.items() if k in FIELD_NAMES})
        if msgs:
            print("fixture %s: %s" % (name, msgs))
            bad += 1
        print("wrote %s (%d fields)" % (p, len(t)))
    return 1 if bad else 0


def world_version(path):
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    v = dict(conn.execute("SELECT key, value FROM meta").fetchall()).get("generator_version", VERSION)
    conn.close()
    return v


def cmd_check_world(argv):
    """FA-03a: the version is --version or the first world's generator_version (0.38.0: use_038). --neutral (a 0.37.0
    world): the rows checks at 0.37.0 and the whole-world replay at 0.38.0 with neutral_038's tuning, compared after
    strip_038; 1.5 and 1.6 item 2 are off unless --with-house, --with-join (they have no neutral value)."""
    global FA03A_HOUSE, FA03A_JOIN
    paths = _paths(argv)
    ver = _opt(argv, "--version") or (world_version(paths[0]) if paths else VERSION)
    neutral = "--neutral" in argv
    if ver == VERSION_038:
        use_038()
    tname = _opt(argv, "--tuning", "shipped")
    t, win = tuning_named(tname)
    t = dict(defaults(), **t)
    defs = defs_for(tname, _opt(argv, "--data"))
    bad = 0
    for path in paths:
        w = Rows(rows_of_db(path))
        probs = reader_problems(w) + violations(w, t, defs)
        drawn = {}
        if "--replay" in argv:
            dp, drawn = draw_problems(w, t, defs)
            probs += dp
            import time
            t0 = time.time()
            if neutral:
                use_038()
                FA03A_HOUSE, FA03A_JOIN = "--with-house" in argv, "--with-join" in argv
                try:
                    rd, _rep = replay_differences(path, "neutral:" + tname, _opt(argv, "--data"), neutral=True)
                finally:
                    unuse_038()
                    FA03A_HOUSE = FA03A_JOIN = True
            else:
                rd, _rep = replay_differences(path, tname, _opt(argv, "--data"))
            probs += rd
            print("%s: whole-world replay in %.1fs, %d differences" % (path, time.time() - t0, len(rd)))
        print("%s %s: %d problems; %s%s" % (path, tname, len(probs), " ".join("%s=%s" % kv for kv in stats_of_tables(w)),
                                            (" draws " + " ".join("%s=%d" % kv for kv in sorted(drawn.items())))
                                            if drawn else ""))
        for p in probs[:40]:
            print("  problem: %s" % p)
        bad += len(probs)
    return 1 if bad else 0


def _tv(v):
    if isinstance(v, str):
        return '"%s"' % v.replace("\\", "\\\\").replace('"', '\\"')
    if isinstance(v, (list, tuple)):
        return "[" + ", ".join(_tv(x) for x in v) + "]"
    if isinstance(v, dict):
        return "{ " + ", ".join("%s = %s" % (k, _tv(x)) for k, x in v.items()) + " }"
    return str(v)


GUILD_FIELD_ORDER = ("order", "title", "noun", "side", "work", "hidden", "founders", "founder_ages", "min_kind",
                     "open_permille", "late_permille", "forms", "emblems", "house_forms", "occasions")


def write_root_038(src, dst):
    """A copy of the 0.37.0 data root `src` at `dst` with FA-03a's data (3.1 over the root's calibrated values, 3.2's
    definitions over the root's windows and other founders, 3.3's templates and salience): the verification root of
    the reference's self-consistency runs (`selfcheck`) while the shipped data are still 0.37.0's."""
    import shutil
    import tomllib
    if os.path.exists(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)
    with at_037():
        t, _w = root_values(src)
    t = shipped_over_037(t)
    with open(os.path.join(dst, "history", "guilds.toml"), "w", encoding="ascii", newline="\n") as f:
        f.write("# FA-03a verification root (fa_03_guilds_reference.py root-038)\n[history.guilds]\n")
        for k in [x[0] for x in FIELDS_038]:
            if k in t:
                f.write("%s = %s\n" % (k, _tv(t[k])))
    gd = os.path.join(dst, "guilds")
    spec = {d["key"]: d for d in GUILDS_038}
    for fn in sorted(os.listdir(gd)):
        q = os.path.join(gd, fn)
        with open(q, "rb") as f:
            doc = tomllib.load(f)
        lines = ["# FA-03a verification root (3.2)"]
        for key, g in doc["guild"].items():
            g = dict(g)
            sp = spec[key]
            g.update(forms=list(sp["forms"]), house_forms=list(sp["house_forms"]), emblems=list(sp["emblems"]),
                     occasions=list(sp["occasions"]))
            if key in ("company", "warband"):
                g["founders"] = ["general", "hero"]
            lines.append("[guild.%s]" % key)
            lines += ["%s = %s" % (k, _tv(g[k])) for k in GUILD_FIELD_ORDER if k in g]
        with open(q, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(lines) + "\n")
    rp = os.path.join(dst, "history", "report.toml")
    with open(rp, encoding="utf-8") as f:
        text = f.read()
    import re as _re
    for kid in (132, 133, 134):
        key = KINDS_038[kid - 132][1]
        pat = _re.compile(r'(\{ kind = "%s", salience = )\d+(, template = ")(?:[^"\\]|\\.)*(" \})' % key)
        assert pat.search(text), key
        text = pat.sub(lambda m: m.group(1) + str(SALIENCE_038[kid]) + m.group(2) +
                       TEMPLATES_038[kid].replace("\\", "\\\\").replace('"', '\\"') + m.group(3), text)
    with open(rp, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return dst


def cmd_selfcheck(argv):
    """FA-03a: the 0.38.0 replay of each world's geography (--data ROOT, a 0.38.0 root such as root-038 writes), and
    the rows checks (G1 to G13, 15 and 6, the draw-level checks) on the replayed rows; prints the 4.5 stats."""
    use_038()
    tname = _opt(argv, "--tuning", "shipped")
    root = _opt(argv, "--data")
    t, _win = tuning_named(tname)
    if tname == "shipped" and root:
        t = root_values(root)[0]
    t = dict(defaults(), **t)
    defs = defs_for(tname, root)
    bad = 0
    for path in _paths(argv):
        fr = rows_of_db(path)
        res = run_named(path, tname, root)
        res["race"] = fr["race"]
        res["meta"] = fr["meta"]
        res["_end"] = fr["_end"]
        w = Rows(res)
        probs = reader_problems(w) + violations(w, t, defs)
        dp, drawn = draw_problems(w, t, defs)
        probs += dp
        print("%s %s 0.38.0 replay: %d problems; %s; draws %s" % (
            path, tname, len(probs), " ".join("%s=%s" % kv for kv in stats_of_tables(w)),
            " ".join("%s=%d" % kv for kv in sorted(drawn.items()))))
        for p in probs[:20]:
            print("  problem: %s" % p)
        if "--keep" in argv:
            import pickle
            with open(path + ".r038.pickle", "wb") as f:
                pickle.dump({k: v for k, v in res.items() if not k.startswith("_")}, f)
        bad += len(probs)
    return 1 if bad else 0


def cmd_golden(argv):
    path = argv[0] if argv and not argv[0].startswith("--") else GOLDEN
    text = golden_text(_opt(argv, "--inputs"))
    if path == "-":
        sys.stdout.write(text)
    else:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote %s" % path)
    return 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd, rest = argv[0], argv[1:]
    # FA-03a: --version 0.37.0 | 0.38.0 (default 0.38.0; check-world: the world's own generator_version)
    if cmd not in ("check-world", "self-test", "selfcheck"):
        if _opt(rest, "--version", VERSION_038) == VERSION_038:
            use_038()
        if "--version" in rest:
            i = rest.index("--version")
            rest = rest[:i] + rest[i + 2:]
    if cmd == "self-test":
        return self_test()
    if cmd == "fixtures":
        return cmd_fixtures(rest)
    if cmd == "check-world":
        return cmd_check_world(rest)
    if cmd == "golden":
        return cmd_golden(rest)
    if cmd == "golden-038":
        text = golden_038_text()
        path = rest[0] if rest and not rest[0].startswith("--") else GOLDEN_038
        if path == "-":
            sys.stdout.write(text)
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            print("wrote %s" % path)
        return 0
    if cmd == "vectors-038":
        for ln in vectors_038()[rest[0]]:
            print(ln)
        return 0
    if cmd == "selfcheck":
        return cmd_selfcheck(rest)
    if cmd == "root-038":
        print(write_root_038(rest[0], rest[1]))
        return 0
    if cmd == "vectors":
        for ln in vectors()[rest[0]]:
            print(ln)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.modules.setdefault("fa_03_guilds_reference", sys.modules["__main__"])
    sys.exit(main(sys.argv[1:]))
