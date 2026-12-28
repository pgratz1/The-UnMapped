#!/usr/bin/env python3
"""The test writer's independent reference for the stage `matter`: P6-09b, the great matter
(docs/specs/p6-09b-great-matter.md r3), as amended by P6-09e, matter: sides and choice
(docs/specs/p6-09e-matter-sides.md r3: generator 0.63.0, schema 38, world report v23, no stream and no draw). One
stage, one reference (P6-09e 24, D-15): this file was extended in place. Written from the specs alone, never from the
engine's code or output. "09b 7.1" below is a section of the P6-09b spec; plain numbers after "09e" are P6-09e's.

    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py check-world DB [--cli PATH] [--out DIR]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py candidates DB [--relaxed] [--compose]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py sides DB
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py census [--dir DIR] [--pattern %d.db] [--seeds 0-199]
                                                                          [--old ROUND1_REFERENCE.py]
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py dump DB
    python3 -B worldgen/tests/reference/p6_09b_matter_reference.py grids [--print NAME|all]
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
docs/reviews/p6-09b-tests-notes.md and, for P6-09e, T-1 to T-n in docs/reviews/p6-09e-tests-notes.md. Never
regenerate a golden file to make a C++ test pass.

P6-09e adds: kinds K14 and K15 (4.1, 4.2), the wider event sets (4.3), the score terms for deaths and recency (5), the
choice that prefers two sides within a margin (6), actors of roles 10 to 14 (7), stances (8), sides with the sub-rules
and the dark side (9), wants and endings (10), voices, openers and services (11), courts, key reasons, links and
rumours (12), the new titles (13), schema 38 (15), the reader checks GM9 and GM10 (16), report v23 (18), invariants 12
to 22 (20) and the census rows MS1 to MS16 (23). A world of schema 37 (0.62.0) is read as input only: its history and
earlier derived tables are those of 0.63.0 (21), its matter tables are not compared.

Round 2 (spec r3; no schema, field or meta key changes) adds: R(p), parted, K(a), allied and co-leads (0); the wars of
a last refuge (4.3.1: the score reads X, every other rule X u W); the caster-out (9.2.1); merged sides with the guard
(9.2.2); routes and the bars B1 to B4 (9.5, 9.5.1); the wants of 10.1 as nine rows; advocates (10.3, 7.2 step 10); the
borrowed voice and its court (11.1.1, 12.1); the loser clause of GM9 (16); the state word of W5 in the dossier
skeleton (18.1); invariants 23 to 27 (20; `invariants_r3`, written a second time from the spec's words); the census
rows MS17 to MS22 with invariant 28 (23.2; `census --old` loads the reference of round 1, `git show <round 1
commit>:worldgen/tests/reference/p6_09b_matter_reference.py`, and compares every candidate); the fixtures of 24.1 in
grids-sides.txt with their result lines `bar`, `colead`, `guard`, `borrow`, `advocate`, `k6step`; the `r3_witness`
lines of the golden. Readings T-30 on and the spec faults are in part 4 of docs/reviews/p6-09e-tests-notes.md.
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

VERSION = "0.63.0"
VERSION_INPUT = "0.62.0"
SCHEMA = 38
REPORT_HEADER = "# worldgen report v23"
STREAM_COUNT = 185
STAGE = "matter"
STAGE_INDEX = 20
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09b-matter.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "matter")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
GRIDS_SIDES = os.path.join(DATA_DIR, "grids-sides.txt")
GOLDEN_SIDES = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09e-sides.txt")
_CACHE = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out")
OUT = os.path.join(_CACHE, "p6-09e", "tests")
INPUTS = os.path.join(_CACHE, "p6-09a", "goldens4", "inputs")   # 0.61.0 worlds of game/data: shipped-<seed>-<size>.db
# the 200 default worlds at 1024 of the calibration (docs/reviews/p6-09e-calibration.md, section 2). They are engine worlds
# of the shipped files, but the reference reads only their earlier tables (the stage changes no earlier byte, section
# 20), which are those of the 0.62.0 worlds of p6-09b/calib/final.
SWEEP = os.path.join(_CACHE, "p6-09e", "calib", "final")

# ---------------------------------------------------------------------------
# 5, 13.1: the compiled kinds and the shipped data: number, key, floor_only, base, label, forms
# ---------------------------------------------------------------------------
# The bases are the calibrated values of P6-09e (docs/reviews/p6-09e-calibration.md section 1, lead ruling L-E20). The
# hand grids keep the starting values: grid `base` of grids.txt and grid `sb` of grids-sides.txt set every base.
KINDS = (
    (1, "horror_awake", 0, 700, "A horror awake", ("{subject} Unbound", "The Dark under {heart}", "The Loss of {heart}")),
    (2, "horror_sealed", 0, 720, "A horror sealed",
     ("The Sleeper of {heart}", "The Seal on {subject}", "The Shut Gate of {heart}")),
    (3, "dark_relic", 0, 680, "A dark relic", ("The Shadow of {subject}", "The Curse on {realm}", "The Bane of {heart}")),
    (4, "hoard_regalia", 0, 720, "Regalia in a hoard",
     ("{subject} in the Hoard of {heart}", "The Lost Crown of {realm}", "The Hoard of {heart}")),
    (5, "scourge", 0, 500, "A scourge", ("{subject}, Scourge of {realm}", "The Terror of {heart}")),
    (6, "last_refuge", 0, 680, "A last refuge",
     ("The Last Days of {heart}", "The Twilight of {realm}", "The Last Hearth of {heart}")),   # 09e 13
    (7, "fallen_realm", 0, 420, "A fallen realm", ("The Fall of {subject}", "The Unavenged of {heart}", "The Ashes of {heart}")),
    (8, "long_war", 0, 940, "An open war", ("The Long War of {realm} and {realm2}", "The War for {heart}")),
    (9, "dominion", 0, 720, "A dominion", ("The Yoke of {subject}", "The Bound Crowns of {heart}", "The Dominion of {heart}")),
    (10, "hidden_faith", 0, 880, "A hidden faith", ("The Hidden Fire of {god}", "The Silence of {subject}", "The Whisper in {heart}")),
    (11, "blighted_land", 0, 1120, "A blighted land", ("The Blight on {heart}", "The Withering of {heart}")),
    (12, "great_delve", 1, 0, "A great delve", ("The Depths of {heart}",)),
    (13, "elder_seat", 1, 0, "An elder seat", ("The First Seat of {people}", "The Old Seat at {heart}")),
    (14, "realm_besieged", 0, 540, "A realm besieged",
     ("The Long Defeat of {subject}", "{subject} at Bay", "The Narrowing of {heart}")),   # 09e 4.1, 13, 14.1
    (15, "old_enmity", 0, 100, "An old enmity",
     ("The Old Hatred of {realm} and {realm2}", "The Feud of {realm} and {realm2}", "The Marches of {heart}")),
)
KIND_COUNT = 15
FLOOR_KINDS = (12, 13)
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
          ("events_max", 1, 64, 12), ("keys_bound_max", 0, 16, 4), ("keys_floor", 0, 16, 2),
          ("great_reach_permille", 0, 1000, 250),
          # 09e 14.2: sixteen appended
          ("deaths_div", 1, 100000, 20), ("deaths_cap", 0, 5000, 200), ("recent_window_years", 1, 12000, 600),
          ("recent_cap", 0, 5000, 150), ("sides_margin", 0, 10000, 400), ("besieged_window_years", 1, 12000, 150),
          ("besieged_min_lost", 1, 1000, 3), ("besieged_permille", 1, 1000, 500), ("enmity_min_wars", 1, 100, 4),
          ("blight_after_years", 0, 12000, 50), ("orders_max", 0, 16, 3), ("keepers_max", 0, 16, 4),
          ("sides_max", 2, 8, 4), ("endings_max", 2, 8, 4), ("dark_reach_cells", 0, 4096, 96),
          ("rumours_per_side", 0, 3, 2))
TUNING_LOAD_MESSAGE = "data: derive.matter: endings_max below sides_max"   # 09e 14.2
FIELD_NAMES = tuple(f[0] for f in FIELDS)
# 7.2 step 2: the relaxed thresholds (compiled); `rho_min` is K7's "rho >= 0"
RELAXED = dict(relic_min_corruptions=1, scourge_min_raids=1, refuge_min_lost=2, fallen_min_towns=1, fallen_min_years=0,
               war_min_years=0, dominion_min_vassals=1, faith_min_towns=1, blight_min_strength=1, rho_min=0,
               besieged_min_lost=2, besieged_permille=334, enmity_min_wars=2)   # 09e 4.4
COUNT_KEYS = ("candidates", "floor", "great_free", "great_keyless", "great_tied", "hooks", "keys_short", "kind", "lesser",
              "margin", "score", "skipped", "thin", "title_fallback", "widened")
COUNT_KEYS_09B = COUNT_KEYS
# 09e 15.3: ten new counts, all of matter 1
COUNT_KEYS_09E = ("dark", "endings", "links", "rumour_towns", "rumours", "side_pass", "sideless", "sides", "two_sided",
                  "voices")
COUNT_KEYS = tuple(sorted(COUNT_KEYS_09B + COUNT_KEYS_09E))
COUNT_RANGES = dict(floor=(0, 4), kind=(0, 15), thin=(0, 1), widened=(0, 1), dark=(0, 1), side_pass=(0, 1),
                    sideless=(0, 1), two_sided=(0, 1))
META_KEYS = tuple(sorted(["matter." + n for n in FIELD_NAMES] + ["matter." + n for n in COUNT_KEYS]))
assert len(FIELDS) == 47 and len(META_KEYS) == 72 and not set(FIELD_NAMES) & set(COUNT_KEYS)

STATE_WORDS = ("", "at large", "contained", "unredressed")
ACTOR_WORDS = ("", "threat", "bearer", "heir", "warden", "witness", "patron", "fallen", "people", "party",
               "voice", "holder", "keeper", "host", "order")                      # 09e 7.1
PLACE_WORDS = ("", "heart", "approach", "stronghold", "key place", "record", "seat", "scar", "court")   # 09e 12.1
STANCE_WORDS = ("", "ally of", "enemy of", "vassal of", "refused", "sheltering", "holding", "hunting", "victim of",
                "speaks for", "patron of")                                        # 09e 8
WANT_WORDS = ("none", "destroy", "keep sealed", "reopen", "recover", "restore", "keep", "throw off", "possess",
              "expose", "keep hidden", "reconcile", "unleash")                    # 09e 10.1
REASON_WORDS = ("", "forged for", "taken from", "buried with", "named in", "held by", "lies at", "prize of", "near")
SERVICE_WORDS = ("standing only", "its own work", "against its foe", "against a monster", "a relic to recover",
                 "a town to retake", "its god's work", "its part in the matter")   # 09e 11.2
RUMOUR_WORDS = ("", "seat", "border", "approach")                                 # 09e 12.5, 17
# 09e 15.2 gives a phrase per side rule and 12.4 a "shared" thing per link tie; the spec fixes no word function text
# for them (reading T-28), so the reference prints the codes.
VOICE, HOLDER, KEEPER, HOST, ORDER = 10, 11, 12, 13, 14
P_COURT = 8
(W_DESTROY, W_KEEP_SEALED, W_REOPEN, W_RECOVER, W_RESTORE, W_KEEP, W_THROW_OFF, W_POSSESS, W_EXPOSE, W_KEEP_HIDDEN,
 W_RECONCILE, W_UNLEASH) = range(1, 13)
(ST_ALLY, ST_ENEMY, ST_VASSAL, ST_REFUSED, ST_SHELTER, ST_HOLDING, ST_HUNTING, ST_VICTIM, ST_SPEAKS,
 ST_PATRON) = range(1, 11)
# 09e 9.4 MATTER_OPPOSED: the twenty unordered pairs of wants; and the three wants that oppose themselves
OPPOSED_PAIRS = ((1, 6), (1, 8), (1, 4), (1, 5), (1, 10), (1, 2), (2, 3), (2, 8), (2, 4), (4, 6), (4, 8), (5, 6), (5, 8),
                 (7, 6), (8, 6), (9, 10), (12, 1), (12, 2), (12, 4), (12, 5))
_OPPOSED = {frozenset(p) for p in OPPOSED_PAIRS}
RIVAL_WANTS = (W_RECOVER, W_POSSESS, W_RESTORE)
assert len(_OPPOSED) == 20


def opposed_wants(a, b):
    """09e 9.4, 17 `matter_opposed(want_a, want_b)`: the test on the two wants alone (reading T-27)."""
    return frozenset((a, b)) in _OPPOSED or (a == b and a in RIVAL_WANTS)


TIE_WORDS = ("free", "heart", "holds a key", "near", "on its land", "kin")
AT_LARGE, CONTAINED, UNREDRESSED = 1, 2, 3
THREAT, BEARER, HEIR, WARDEN, WITNESS, PATRON, FALLEN, PEOPLE, PARTY = range(1, 10)
P_HEART, P_APPROACH, P_STRONGHOLD, P_KEY, P_RECORD, P_SEAT, P_SCAR = range(1, 8)
T_RACE, T_GOD, T_CIV, T_TOWN, T_REGION, T_FIGURE, T_FACTION, T_MONSTER, T_SITE, T_ARTIFACT = range(1, 11)
T_CHRONICLE, T_EVENT, T_PRIZE, T_COPY, T_STRUCTURE = 12, 20, 21, 23, 24
SUBJECT_TYPES = (1, 3, 7, 8, 10, 20, 24)
POINT_TYPES = (1, 3, 4, 5, 6, 7, 8, 9, 10)   # 09e 15.2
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
    "ref INTEGER NOT NULL, event INTEGER NOT NULL, side INTEGER NOT NULL, stance INTEGER NOT NULL, toward_type INTEGER NOT "
    "NULL, toward INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending "
    "INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_event (matter INTEGER NOT NULL, event INTEGER NOT NULL, role INTEGER NOT NULL, PRIMARY KEY (matter, "
    "event)) STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, "
    "class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, reason INTEGER NOT NULL, reason_type "
    "INTEGER NOT NULL, reason_ref INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_dungeon (structure INTEGER PRIMARY KEY, matter INTEGER NOT NULL, tie INTEGER NOT NULL) STRICT",
    "CREATE TABLE matter_hook (matter INTEGER NOT NULL, hook INTEGER NOT NULL, tie INTEGER NOT NULL, PRIMARY KEY (matter, "
    "hook)) STRICT, WITHOUT ROWID",
    # 09e 15.1: four tables created last
    "CREATE TABLE matter_side (matter INTEGER NOT NULL, seq INTEGER NOT NULL, rule INTEGER NOT NULL, lead INTEGER NOT NULL, "
    "want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, voice INTEGER "
    "NOT NULL, open_type INTEGER NOT NULL, open_ref INTEGER NOT NULL, service INTEGER NOT NULL, service_type INTEGER NOT "
    "NULL, service_ref INTEGER NOT NULL, service_hook INTEGER NOT NULL, place INTEGER NOT NULL, PRIMARY KEY (matter, seq)) "
    "STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_ending (matter INTEGER NOT NULL, seq INTEGER NOT NULL, outcome INTEGER NOT NULL, object_type "
    "INTEGER NOT NULL, object INTEGER NOT NULL, gainer_type INTEGER NOT NULL, gainer INTEGER NOT NULL, loser_type INTEGER "
    "NOT NULL, loser INTEGER NOT NULL, seal INTEGER NOT NULL, side INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, "
    "WITHOUT ROWID",
    "CREATE TABLE matter_link (a INTEGER NOT NULL, b INTEGER NOT NULL, tie INTEGER NOT NULL, type INTEGER NOT NULL, ref "
    "INTEGER NOT NULL, PRIMARY KEY (a, b, tie, type, ref)) STRICT, WITHOUT ROWID",
    "CREATE TABLE matter_rumour (matter INTEGER NOT NULL, seq INTEGER NOT NULL, side INTEGER NOT NULL, source INTEGER NOT "
    "NULL, settlement INTEGER NOT NULL, point_type INTEGER NOT NULL, point_ref INTEGER NOT NULL, place INTEGER NOT NULL, "
    "PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID",
)
TABLES_09B = ("matter_kind", "matter", "matter_place", "matter_actor", "matter_event", "matter_key", "matter_dungeon",
              "matter_hook")
TABLES_09E = ("matter_side", "matter_ending", "matter_link", "matter_rumour")
TABLES = TABLES_09B + TABLES_09E
TABLE_COLUMNS = {
    "matter_kind": ("id", "key", "label", "base", "enabled", "floor_only", "forms"),
    "matter": ("id", "kind", "state", "floor", "score", "subject_type", "subject", "title", "year", "event", "origin_event",
               "chronicle"),
    "matter_place": ("matter", "seq", "role", "form", "site", "settlement", "region", "x", "y", "structure", "ref_type",
                     "ref_id"),
    "matter_actor": ("matter", "seq", "role", "type", "ref", "event", "side", "stance", "toward_type", "toward", "want",
                     "want_type", "want_ref", "ending"),
    "matter_event": ("matter", "event", "role"),
    "matter_key": ("matter", "seq", "type", "ref", "class", "place", "holder_civ", "reason", "reason_type", "reason_ref"),
    "matter_dungeon": ("structure", "matter", "tie"),
    "matter_hook": ("matter", "hook", "tie"),
    "matter_side": ("matter", "seq", "rule", "lead", "want", "want_type", "want_ref", "ending", "voice", "open_type",
                    "open_ref", "service", "service_type", "service_ref", "service_hook", "place"),
    "matter_ending": ("matter", "seq", "outcome", "object_type", "object", "gainer_type", "gainer", "loser_type", "loser",
                      "seal", "side"),
    "matter_link": ("a", "b", "tie", "type", "ref"),
    "matter_rumour": ("matter", "seq", "side", "source", "settlement", "point_type", "point_ref", "place"),
}
TABLE_ORDER = {"matter_kind": "id", "matter": "id", "matter_place": "matter, seq", "matter_actor": "matter, seq",
               "matter_event": "matter, event", "matter_key": "matter, seq", "matter_dungeon": "structure",
               "matter_hook": "matter, hook", "matter_side": "matter, seq", "matter_ending": "matter, seq",
               "matter_link": "a, b, tie, type, ref", "matter_rumour": "matter, seq"}

GOLDEN_CASES = ([("shipped-%d-512" % s, s, 512) for s in range(5)] +
                [("shipped-%d-1024" % s, s, 1024) for s in (0, 1, 7, 42)])
READER_BASE = "shipped-0-512"
# The witnesses (09b 23, 09e 24) after the calibration of P6-09e (lead ruling L-E25; docs/reviews/p6-09e-calibration.md
# 5.1): for each regular kind, in kind order, the great matter taken off the ladder as the first candidate with the
# widest margin to the next candidate: horror_awake 31, horror_sealed 165, dark_relic 22, hoard_regalia 164, scourge 137,
# last_refuge 51, fallen_realm 168, long_war 110, dominion 56, hidden_faith 167, blighted_land 10, realm_besieged 55,
# old_enmity 14. Every regular kind is the great matter of some world now.
WITNESS_SEEDS = (31, 165, 22, 164, 137, 51, 168, 110, 56, 167, 10, 55, 14)
# a world on the ladder (step 2), kept from the first census of 09b; still on step 2 at the calibrated values
LADDER_SEEDS = (123,)
# (seed, kind): a kind with no great-matter witness, as a lesser matter. None since the calibration of P6-09e.
LESSER_WITNESSES = ()
# 09e 24, L-E25: (what, seed) of the `sides_witness` lines of p6-09e-sides.txt; each is checked by `sides_witness_ok`
# before the line is written. Seeds are shared with WITNESS_SEEDS where the calibration's list allows it. No world of
# 200 is one-sided and none stores a side of rule 10 (L-E23): those have no line.
SIDES_WITNESSES = (("realm_besieged", 55), ("old_enmity", 14), ("rule_3", 22), ("rule_4", 137), ("rule_5", 10),
                   ("rule_11", 21), ("unleash", 21), ("dark_step_4", 133), ("side_pass", 95), ("rumour_rich", 104),
                   ("ladder", 123), ("poorest", 152))
RUMOUR_RICH_MIN = 8   # settlements that hear of the great matter (the median of 200 worlds is 4, the most 9)
# the poorest world (calibration 5.3; after round 2 seed 152, sum 20: seed 87 gained the wars of 4.3.1): the floors of
# MS1, MS2, MS12 and MS16 as it meets them
POOREST = dict(sides=2, voices=2, endings=2, rumour_towns=3, places=7, keys=4, events=3)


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
        self.stored = None       # the twelve tables when present (a world of schema 38)
        self.schema = SCHEMA
        self.race_rel = {}       # (race_a, race_b) -> [(year, band)] ascending   (09e 2, 9.2 K6)
        self.template_keys = {}  # template -> key
        self._named = None       # (type, id) -> sorted event ids naming it
        self._bykind = None
        self._naming = {}
        self._rel = None
        self._wars = None
        self._parted = None      # 09e r3: (smaller realm, larger realm) -> (z, the freed realm)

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
        k = (tuple(keys), role)
        if k not in self._naming:
            d = {}
            for e in self.of_kind(*keys):
                d.setdefault(self.first(e, role), []).append(e)
            self._naming[k] = d
        return self._naming[k].get(x, [])

    def has(self, e, role, i):
        """Event e names i in the role, at any seq."""
        return any(r == role and j == i for _s, r, _t, j in self.parts.get(e, ()))

    def in_force(self, kind):
        """The relation rows of a kind in force at E (`until` NULL), in table order."""
        if self._rel is None:
            d = {}
            for r in self.relations:
                if r["until"] is None:
                    d.setdefault(r["kind"], []).append(r)
            self._rel = d
        return self._rel.get(kind, [])

    def ran(self):
        """The stage ran and the world is of this reference's schema (a 0.62.0 world is input only)."""
        return STAGE in self.stages and self.schema == SCHEMA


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
        w.schema = int(w.meta.get("schema_version", "0"))
        if w.schema == SCHEMA and any(t in tables for t in TABLES):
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
                                                   "ruined_year AS ruined, ruin_event, founding_event FROM settlement "
                                                   "ORDER BY id")}
        w.figures = {r["id"]: r for r in _rows(conn, "SELECT id, name, civ, died, status FROM figure ORDER BY id")}
        w.books = {r["id"]: r for r in _rows(conn, "SELECT id, author FROM book ORDER BY id")}
        w.factions = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, civ, god, seat, founding_event, ended_year AS "
                                                      "ended, status, founder FROM faction ORDER BY id")}
        w.monsters = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, lair_site, born_event, died, status FROM "
                                                      "monster ORDER BY id")}
        w.mkinds = {r["id"]: r for r in _rows(conn, "SELECT id, wake, might FROM monster_kind ORDER BY id")}
        w.artifacts = {r["id"]: r for r in _rows(conn, "SELECT id, name, kind, civ, maker_kind, maker, god, occasion_event AS "
                                                       "occasion FROM artifact ORDER BY id")}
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
        w.prizes = _rows(conn, "SELECT id, site, kind, ref, worth, civ, figure FROM dungeon_prize ORDER BY id")
        w.copies = _rows(conn, "SELECT id, book, site, settlement FROM spellbook ORDER BY id")
        w.chronicles = _rows(conn, "SELECT id, kind, subject_type, subject, from_year, state, site, settlement FROM "
                                   "chronicle ORDER BY id")
        w.marks = _rows(conn, "SELECT id, region, x, y, event, radius FROM land_mark ORDER BY id")
        for a, b, y, band in conn.execute("SELECT race_a, race_b, year, band FROM race_relation ORDER BY race_a, race_b, year"):
            w.race_rel.setdefault((a, b), []).append((y, band))
        w.template_keys = dict(conn.execute("SELECT id, key FROM quest_template ORDER BY id").fetchall())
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


# --- 09e 0: the new terms ---

def heart_entity(heart):
    """09e 0: (9, site) for a heart of form 1, (4, settlement) for form 2, (5, region) for forms 3 and 4."""
    return {1: (T_SITE, heart["site"]), 2: (T_TOWN, heart["settlement"]), 3: (T_REGION, heart["region"]),
            4: (T_REGION, heart["region"])}[heart["form"]]


def joined(w, kind, a, b):
    """A relation row of the kind in force at E joins realms a and b, in either order."""
    return any(r["a_type"] == 3 and r["b_type"] == 3 and {r["a_id"], r["b_id"]} == {a, b} for r in w.in_force(kind)) if a != b else False


def war_or_enmity(w, a, b):
    return joined(w, "war", a, b) or joined(w, "enmity", a, b)


def vassal_row(w, v, o):
    """The `vassal` row in force at E with a_id v and b_id o, or None."""
    return next((r for r in w.in_force("vassal") if r["a_type"] == 3 and r["b_type"] == 3 and r["a_id"] == v and
                 r["b_id"] == o), None)


def serves(w, o):
    """S(o): the b_id of the `serves` row in force at E with a_id o; 0 none."""
    return next((r["b_id"] for r in w.in_force("serves") if r["a_type"] == 7 and r["a_id"] == o), 0)


def war_pairs(w):
    """(smaller id, larger id) -> the `war_declared` events naming both realms, ascending (09e 0 wars, 4.2)."""
    if w._wars is None:
        d = {}
        for e in w.of_kind("war_declared"):
            rs = sorted({i for _s, _r, t, i in w.parts.get(e, ()) if t == T_CIV})
            for i, p in enumerate(rs):
                for q in rs[i + 1:]:
                    d.setdefault((p, q), []).append(e)
        w._wars = d
    return w._wars


def wars(w, p, q):
    return len(war_pairs(w).get((min(p, q), max(p, q)), ())) if p != q else 0


def dead_of(w, e):
    """09e 0 dead(x): the sum of the values dead, winner_dead and loser_dead, each 0 when missing."""
    v = w.values.get(e, {})
    return v.get("dead", 0) + v.get("winner_dead", 0) + v.get("loser_dead", 0)


def master(w, o):
    """09e 0 M(o): the figure named last, by event id, among the founder of o's order_founded and the figure of every
    order_master naming o, when that figure is alive with status 1; else 0."""
    best = (0, 0)
    for e in w.naming(("order_founded",), "order", o):
        best = max(best, (e, w.first(e, "founder")))
    for e in w.naming(("order_master",), "order", o):
        best = max(best, (e, w.first(e, "figure")))
    f = best[1]
    return f if f in w.figures and w.figures[f]["died"] is None and w.figures[f].get("status", 1) == 1 else 0


def aggrieved(w, v, o):
    """09e 0: vassal v of overlord o is aggrieved."""
    r = vassal_row(w, v, o)
    if r is None:
        return False
    for e in w.of_kind("vassal_rebelled"):
        if e > r["since_event"] and w.first(e, "rebel") == v and w.first(e, "overlord") == o:
            return True
    for e in w.of_kind("vassal_refused"):
        if e > r["since_event"] and w.first(e, "vassal") == v and w.first(e, "overlord") == o:
            return True
    return any(w.template_keys.get(h["template"]) == "vassal_grievance" and
               ((h["giver_type"], h["giver_id"]) == (T_CIV, v) or (h["target_type"], h["target_id"]) == (T_CIV, v))
               for h in w.hooks)


def evil_realm(w, c):
    """09e 0: a realm whose race has camp 2."""
    return c in w.civs and w.races.get(w.civs[c]["race"], {}).get("camp") == 2


def open_control(w, R):
    return next((q["civ"] for q in w.control if q["region"] == R and q["to_year"] is None), 0)


def cult_court(w, f):
    """09e 12.1 for a cult: its seat when that site is open, else the settlement of its hidden_in rows in force of the
    largest population, then the smaller id. None when neither."""
    row = w.factions[f]
    if row["seat"] and site_open(w, row["seat"]) and site_row(w, row["seat"]) is not None:
        return p_site(w, row["seat"])
    hid = sorted({r["b_id"] for r in w.in_force("hidden_in") if r["a_type"] == 7 and r["a_id"] == f and r["b_type"] == 4 and
                  r["b_id"] in w.towns})
    if hid:
        return p_town(w, min(hid, key=lambda u: (-w.towns[u]["population"], u)))
    return None


# ---- 09e r3, section 0: the words of round 2 (R(p), parted, cast out, allied) ----

def realm_of(w, p):
    """09e 0 R(p): a realm: itself; a figure: its civ; an order: S(o) when not 0, else its civ; any other entity: 0. A
    result that is not a live realm is read as 0."""
    t, i = p
    r = 0
    if t == T_CIV:
        r = i
    elif t == T_FIGURE:
        r = w.figures[i]["civ"] if i in w.figures else 0
    elif t == T_FACTION and i in w.factions and w.factions[i]["kind"] == 3:
        r = serves(w, i) or w.factions[i]["civ"]
    return r if r and live(w, r) else 0


def rows_joining(w, kind, a, b):
    """The relation rows of the kind in force at E that join realms a and b, in either order."""
    if not a or not b or a == b:
        return []
    return [r for r in w.in_force(kind) if r["a_type"] == 3 and r["b_type"] == 3 and {r["a_id"], r["b_id"]} == {a, b}]


def parting(w, p, q):
    """09e 0 Parted(p, q): (z, the freed realm) when the two realms are parted, else None. z is the event of the largest
    id among the vassal_freed and vassal_rebelled events naming the two, one as vassal or rebel, the other as overlord."""
    if not p or not q or p == q:
        return None
    if w._parted is None:
        d = {}
        for kind, role in (("vassal_freed", "vassal"), ("vassal_rebelled", "rebel")):
            for e in w.of_kind(kind):
                v, o = w.first(e, role), w.first(e, "overlord")
                if v and o and v != o:
                    k = (min(v, o), max(v, o))
                    if k not in d or e > d[k][0]:
                        d[k] = (e, v)
        w._parted = d
    got = w._parted.get((min(p, q), max(p, q)))
    if got is None or rows_joining(w, "vassal", p, q):
        return None
    if any(r["since_event"] > got[0] for r in rows_joining(w, "alliance", p, q)):
        return None
    return got


def cast_out(w, a):
    """09e 0 K(a): the civilization k of the latest artifact_cast_out naming a, when k is live, is not the holder of a's
    open holding, and no artifact_taken (taker k) or artifact_recovered (civilization k) names a after it; else 0."""
    cast = w.naming(("artifact_cast_out",), "artifact", a)
    if not cast:
        return 0
    x = cast[-1]
    k = w.first(x, "civilization")
    if not k or not live(w, k):
        return 0
    h = open_holding(w, a)
    if h and h["state"] == 1 and h["holder"] == k:
        return 0
    if any(e > x and w.first(e, "taker") == k for e in w.naming(("artifact_taken",), "artifact", a)):
        return 0
    if any(e > x and w.first(e, "civilization") == k for e in w.naming(("artifact_recovered",), "artifact", a)):
        return 0
    return k


def allied(w, X, a, b):
    """09e 0 Allied(a, b), two leads: test 1 (the vassal not aggrieved), test 2 or test 5 of section 8 holds for (a, b)
    or for (b, a); no war or enmity row in force joins R(a) and R(b); and R(a), R(b) are not parted. X a set."""
    def tied(p, q):
        if pair_test(w, 1, p, q, X) and not aggrieved(w, p[1], q[1]):
            return True
        return pair_test(w, 2, p, q, X) or pair_test(w, 5, p, q, X)
    if a == b or not (tied(a, b) or tied(b, a)):
        return False
    ra, rb = realm_of(w, a), realm_of(w, b)
    if ra and rb and ra != rb and (war_or_enmity(w, ra, rb) or parting(w, ra, rb)):
        return False
    return True


def cult_host(w, f):
    """09e 11.1.1 row 4: the live realm c of the smallest id whose latest event, by id, among cult_adopted,
    cult_suppressed, faith_changed and cult_uncovered naming (7, f) with civilization c is a cult_adopted, or a
    faith_changed naming f as `faction`; 0 none."""
    last = {}
    for e in w.named(T_FACTION, f):
        if w.kind(e) in ("cult_adopted", "cult_suppressed", "faith_changed", "cult_uncovered"):
            c = w.first(e, "civilization")
            if c:
                last[c] = e
    for c in sorted(last):
        e = last[c]
        if live(w, c) and (w.kind(e) == "cult_adopted" or (w.kind(e) == "faith_changed" and w.first(e, "faction") == f)):
            return c
    return 0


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


def _cand(kind, st, sid, state, heart, event, X, core, B, **info):
    """`info` carries the kind's own terms (m, L, x, a, ...) for the side rules of 09e 9.2."""
    return dict(kind=kind, st=st, sid=sid, state=state, heart=heart, event=event, X=sorted(set(X)),
                core=[c for c in core if c[2]], B=B, info=info)


def _born(w, m):
    """09e 4.3 (K1, K2, K5): the monster's born_event when it is a divine_monster, and that event's causes."""
    b = w.monsters[m]["born_event"]
    return [b] + list(w.causes.get(b, [])) if w.kind(b) == "divine_monster" else []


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
        X = list(w.named(T_MONSTER, m)) + _born(w, m)
        if w.kind(x) in ("deep_woken", "hold_lost"):
            if site_row(w, L) is None:
                continue
            lost = w.naming(("hold_lost",), "monster", m)
            c = w.first(lost[-1] if lost else x, "civilization")
            core = [(THREAT, T_MONSTER, m)] + ([_realm_role(w, c, HEIR)] if c else [])
            out.append(_cand(1, T_MONSTER, m, UNREDRESSED if lost else AT_LARGE, p_site(w, L), x, X, core, 150 * len(lost),
                             m=m, L=L, x=x))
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
            # 09e 4.3 K2: the events at the lair and at the delving the seal took, the founding of the hold, the watch
            woken = w.naming(("deep_woken",), "monster", m)
            for sx in sorted({L, w.first(woken[-1], "site") if woken else 0, w.first(x, "site")} - {0}):
                X += w.named(T_SITE, sx)
            if u in w.towns:
                X.append(w.towns[u].get("founding_event", 0))
            X += [e for e in w.of_kind("order_founded") if w.first(e, "guarded") == L]
            out.append(_cand(2, T_MONSTER, m, CONTAINED, p_site(w, L), x, X, core, B, m=m, L=L, x=x, pairs=pairs))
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
                         80 * len(cs) + (60 if at_large else 0), a=a))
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
                         (150 if live(w, row["civ"]) else 0) + min(150, might // 40), a=a, m=m))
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
        out.append(_cand(5, T_MONSTER, m, UNREDRESSED if o else AT_LARGE, p_site(w, L), event,
                         list(w.named(T_MONSTER, m)) + _born(w, m), core, B, m=m, L=L, o=o))
    return out


# 09e 4.3.1: kinds 21 to 30, 34, 36, 40, 71 and 85
WAR_KINDS = ("war_declared", "battle", "battle_at_pass", "siege", "sacked", "settlement_captured", "peace", "truce",
             "region_ceded", "civ_conquered", "war_won", "refuge_held", "settlements_ceded", "allied_battle", "battle_led")
WAR_ENDS = ("peace", "truce", "civ_conquered", "war_won")               # 27, 28, 30, 34
WAR_TAKINGS = ("sacked", "settlement_captured", "settlements_ceded")    # 25, 26, 40
WAR_BATTLES = ("battle", "battle_at_pass", "allied_battle", "battle_led")   # 22, 23, 71, 85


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
        W = []                                                           # 09e 4.3.1 (r3): the wars with the foe
        if foe:
            Cs = set(C)
            W = [e for e in w.named(T_CIV, foe) if w.kind(e) in WAR_KINDS and
                 any(t == T_CIV and i in Cs for _s, _r, t, i in w.parts.get(e, ()))]
        out.append(_cand(6, T_RACE, r, UNREDRESSED, heart, event, X, core, 200 if len(own) == 1 else 0, r=r, c=c, foe=foe,
                         W=W))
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
        out.append(_cand(7, T_CIV, c, UNREDRESSED, seat_place(w, c), e, X, core, B, c=c, k=k))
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
        X = [wev] + [e for e in w.named(T_CIV, a) if e in nb]   # 09e 4.3 K8: whatever its id (the pair's earlier wars)
        withreg = [e for e in sorted(set(X)) if w.events[e]["region"]]
        heart = p_region(w, w.events[withreg[-1]]["region"]) if withreg else seat_place(w, b)
        first = next((i for _s, _r, t, i in w.parts.get(wev, ()) if t == T_CIV), 0)   # T-8: the attacker
        if first not in (a, b):
            first = a
        core = [(PARTY, T_CIV, first), (PARTY, T_CIV, b if first == a else a)]
        out.append(_cand(8, T_EVENT, wev, AT_LARGE, heart, wev, X, core, min(200, (w.E - r["since"]) // 5),
                         p=core[0][2], q=core[1][2]))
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
        # 09e 4.3 K9: the war that followed each rebellion against o
        no = set(w.named(T_CIV, o))
        for e in list(X):
            if w.events[e]["kind"] == "vassal_rebelled" and w.first(e, "overlord") == o:
                X += [x for x in w.named(T_CIV, w.first(e, "rebel")) if x > e and x in no]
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
        out.append(_cand(9, T_CIV, o, AT_LARGE, seat_place(w, o), max(r["since_event"] for r in V), X, core, B, o=o,
                         V=[r["a_id"] for r in sorted(V, key=lambda r: (r["since"], r["a_id"]))]))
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
        X = list(w.named(T_FACTION, f))
        ev = [e for e in X if w.events[e]["kind"] in ("cult_suppressed", "cult_hidden", "cult_uncovered")]
        event = ev[-1] if ev else row["founding_event"]
        evil = evil_god(w, row["god"])
        core = [(THREAT if evil else PARTY, T_FACTION, f), (PATRON, T_GOD, row["god"])]
        sup = [e for e in X if w.events[e]["kind"] == "cult_suppressed"]
        warden = 0
        if sup and live(w, w.first(sup[-1], "civilization")):
            warden = w.first(sup[-1], "civilization")
            core.append((WARDEN, T_CIV, warden))
        # 09e 4.3 K10: what the god did to the faith's realm or its warden, and every change of faith naming f
        realms = {row["civ"], warden} - {0}
        X += [e for e in w.of_kind("divine_bless", "divine_curse", "divine_mark")
              if w.first(e, "actor") == row["god"] and w.first(e, "civilization") in realms]
        X += [e for e in w.of_kind("faith_changed") if w.has(e, "faction", f) or w.has(e, "former", f)]
        out.append(_cand(10, T_FACTION, f, CONTAINED, heart, event, X, core, (100 if evil else 0) + 60 * min(3, len(H)),
                         f=f, warden=warden))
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
        # 09e 4.3 K11: the causes of b, the caster's life, and what the blight took within its radius and years
        X = [b] + list(w.kids.get(b, [])) + list(w.causes.get(b, [])) + (list(w.named(T_FIGURE, f)) if f else [])
        y0 = w.events[b]["year"]
        rad = k.get("radius", 0)
        for e in w.of_kind("famine", "settlement_dwindled", "settlement_abandoned", "settlement_abandoned_to"):
            u = w.first(e, "settlement")
            if y0 <= w.events[e]["year"] <= y0 + th["blight_after_years"] and u in w.towns and \
                    d2((w.towns[u]["x"], w.towns[u]["y"]), (k["x"], k["y"])) <= rad * rad:
                X.append(e)
        out.append(_cand(11, T_EVENT, b, AT_LARGE if alive(w, f) else UNREDRESSED, p_cell(w, k["region"], k["x"], k["y"]), b,
                         X, core, 100 * (s - 1), b=b, fig=f, mark=k))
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
                  core, 0, s=s)]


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
                  row["ending_event"] or row["founding_event"], w.named(T_CIV, c), core, 0, c=c)]


LOSS_BY_DEFENDER = ("sacked", "settlement_captured")
LOSS_BY_CIV = ("settlement_overrun", "settlement_fled", "hold_lost")
K14_FOE_ROLE = {"sacked": "attacker", "settlement_captured": "attacker", "settlements_ceded": "to", "civ_seceded": "civilization"}


def k14(w, th):
    """09e 4.1 `realm_besieged`: a live realm being ground down within besieged_window_years."""
    out = []
    Y0 = w.E - th["besieged_window_years"]
    loss, secs = {}, {}
    for e in w.of_kind(*(LOSS_BY_DEFENDER + LOSS_BY_CIV + ("settlements_ceded",))):
        if w.events[e]["year"] < Y0:
            continue
        k = w.events[e]["kind"]
        c = w.first(e, "defender" if k in LOSS_BY_DEFENDER else "civilization" if k in LOSS_BY_CIV else "from")
        loss.setdefault(c, []).append(e)
    for e in w.of_kind("civ_seceded"):
        if w.events[e]["year"] >= Y0:
            secs.setdefault(w.first(e, "from"), []).append(e)
    for c in sorted(w.civs):
        if not live(w, c):
            continue
        ls, ss = sorted(loss.get(c, [])), sorted(secs.get(c, []))
        U = set()
        for e in ls:
            if w.events[e]["kind"] == "settlements_ceded":
                us = [i for _s, r, _t, i in w.parts.get(e, ()) if r == "settlement"]
            else:
                us = [w.events[e]["settlement"]]
            U |= {u for u in us if u in w.towns and (not stands(w, u) or w.towns[u]["owner_civ"] != c)}
        sec = sum(w.value(e, "settlements") for e in ss)
        lost = len(U) + sec
        held = sum(1 for u in w.towns if stands(w, u) and w.towns[u]["owner_civ"] == c)
        if held < 1 or lost < th["besieged_min_lost"] or 1000 * lost < th["besieged_permille"] * (lost + held):
            continue
        evs = sorted(ls + ss)
        if not evs:
            continue
        at_war = any(r["a_type"] == 3 and r["b_type"] == 3 and c in (r["a_id"], r["b_id"]) and
                     live(w, r["a_id"]) and live(w, r["b_id"]) for r in w.in_force("war"))
        cnt = {}
        for e in evs:
            foe = w.first(e, K14_FOE_ROLE.get(w.events[e]["kind"], "-"))
            if foe and foe != c and live(w, foe):
                cnt[foe] = cnt.get(foe, 0) + 1
        k = min(cnt, key=lambda r: (-cnt[r], r)) if cnt else 0
        km = 0
        if not k:
            mc = {}
            for e in ls:
                m = w.first(e, "monster")
                if living(w, m):
                    mc[m] = mc.get(m, 0) + 1
            km = min(mc, key=lambda m: (-mc[m], m)) if mc else 0
        X = evs + [e for e in w.of_kind("war_declared") if w.events[e]["year"] >= Y0 and
                   any(t == T_CIV and i == c for _s, _r, t, i in w.parts.get(e, ()))]
        if k:
            nk = set(w.named(T_CIV, k))
            X += [e for e in w.named(T_CIV, c) if w.events[e]["year"] >= Y0 and e in nk]
        core = [(HEIR, T_CIV, c), (THREAT, T_CIV, k) if k else (THREAT, T_MONSTER, km), (PEOPLE, T_RACE, w.civs[c]["race"])]
        out.append(_cand(14, T_CIV, c, AT_LARGE if at_war else UNREDRESSED, seat_place(w, c), evs[-1], X, core,
                         60 * min(4, lost) + (60 if at_war else 0), c=c, k=k, km=km, secs=ss, lost=lost, held=held))
    return out


def k15(w, th, k8_cands):
    """09e 4.2 `old_enmity`: two live realms with enmity_min_wars declared wars, unless an eligible K8 has the pair."""
    out = []
    taken = {(min(c["info"]["p"], c["info"]["q"]), max(c["info"]["p"], c["info"]["q"])) for c in k8_cands}
    pairs = war_pairs(w)
    for (p, q) in sorted(pairs):
        W = pairs[(p, q)]
        if not (live(w, p) and live(w, q)) or len(W) < th["enmity_min_wars"] or (p, q) in taken:
            continue
        nq = set(w.named(T_CIV, q))
        X = [e for e in w.named(T_CIV, p) if e >= W[0] and e in nq]
        withreg = [e for e in sorted(set(X)) if w.events[e]["region"]]
        heart = p_region(w, w.events[withreg[-1]]["region"]) if withreg else seat_place(w, q)
        first = w.first(W[-1], "attacker")
        if first not in (p, q):
            first = p
        core = [(PARTY, T_CIV, first), (PARTY, T_CIV, q if first == p else p)]
        out.append(_cand(15, T_EVENT, W[0], AT_LARGE if joined(w, "war", p, q) else CONTAINED, heart, W[-1], X, core,
                         50 * min(6, len(W)), p=core[0][2], q=core[1][2]))
    return out


def score_terms(w, cand):
    X = cand.get("X0", cand["X"])   # 09e 4.3.1: the score reads the X of 09b 5 alone
    n_e = len(X)
    n_r = len({i for e in X for _s, _r, t, i in w.parts.get(e, ()) if t == T_CIV})
    xs = set(X)
    ruined = [u for u in sorted(w.towns) if not stands(w, u) and w.towns[u]["ruin_event"] in xs]
    years = [w.events[e]["year"] for e in X]
    span = max(years) - min(years) if years else 0
    return n_e, n_r, ruined, span


def score_terms_09e(w, cand):
    """09e 5: n_d and age."""
    X = cand.get("X0", cand["X"])
    n_d = sum(dead_of(w, e) for e in X)
    age = w.E - max(w.events[e]["year"] for e in X) if X else w.E
    return n_d, age


def score(w, tun, data, cand):
    n_e, n_r, ruined, span = score_terms(w, cand)
    n_d, age = score_terms_09e(w, cand)
    return (data[cand["kind"]]["base"] + min(tun["events_cap"], tun["events_w"] * n_e) +
            min(tun["realms_cap"], tun["realms_w"] * n_r) + min(tun["ruins_cap"], tun["ruins_w"] * len(ruined)) +
            span * tun["span_cap"] // max(1, w.E) +
            min(tun["deaths_cap"], n_d // tun["deaths_div"]) +
            tun["recent_cap"] * max(0, tun["recent_window_years"] - age) // tun["recent_window_years"] +
            min(tun["bonus_cap"], cand["B"]))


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
        if c["kind"] == 6 and c["info"].get("W") and "X0" not in c:
            # 09e 4.3.1 (r3): every rule but the score reads X u W for a K6 matter with a foe
            c["X0"] = c["X"]
            c["X"] = sorted(set(c["X"]) | {e for e in c["info"]["W"] if e in w.events})
        out.append(c)
    out.sort(key=order_key)
    return out, skipped


def candidates(w, tun, data, relaxed=False):
    """7.1 step 1 (or 7.2 step 2 with relaxed): K1 to K11, K14 and K15 in the total order, and the count of drops."""
    th = dict(tun)
    th["rho_min"] = 1
    if relaxed:
        th.update(RELAXED)
    raw = k1_k2(w, th)
    raw = [c for c in raw if c["kind"] == 1] + [c for c in raw if c["kind"] == 2]
    k8_cands = []
    for f in (k3, k4, k5, k6, k7, k8, k9, k10, k11, k14):
        got = f(w, th)
        if f is k8:
            k8_cands = got if data[8]["enabled"] else []   # 09b 4.6: a disabled kind yields no candidate (T-3)
        raw += got
    raw += k15(w, th, k8_cands)
    return finish(w, tun, data, raw)


# ---------------------------------------------------------------------------
# 8 to 12: composition
# ---------------------------------------------------------------------------

class Matter:
    def __init__(self, cand):
        self.c = cand
        self.actors = []     # dict(role, type, ref, event, side, stance, tt, toward, want, wt, wr, ending)
        self.places = []     # dict(role, form, site, settlement, region, x, y, structure, ref_type, ref_id)
        self.events = []     # (event, role)
        self.keys = []       # dict(type, ref, cls, place, holder, site, reason, rt, rr)
        self.chronicle = 0
        self.ties = {}       # rank 1: great structure -> tie (1 to 5)
        self.great_keyless = 0
        self.keys_short = 0
        self.title = ""
        self.title_fallback = 0
        self.widened = 0
        self.hooks = []      # (hook, tie)
        # 09e
        self.sides = []      # dict(rule, lead (type, id), want, wt, wr, ending, voice (figure id), ot, oref, service, st,
        #                           sr, hook, place)
        self.endings = []    # dict(outcome, ot, o, gt, g, lt, l, seal, side)
        self.rumours = []    # dict(side, source, town, pt, pr, place)
        self.holder = 0      # 7.2 step 7: the realm that holds the heart now, 0 none
        self.dark = None     # 9.6: dict(lead, step, contained, V, want) when DARK gives a lead
        self.sideless = 0
        self.two_sided = 0
        self.steps17 = set() # the actors of steps 1 to 7, the A of 12.2
        # 09e r3
        self.V = None        # 9.6: the victims, computed for kinds 1, 2, 3, 5 whether or not there is a dark side
        self.D = None        # 9.6: the dark thing (type, id) of kinds 1, 2, 3, 5
        self.event_step = {} # 4.3.1: event -> the step (1, 2) that took it; the rest are step 3 or held
        self.unmerged = []   # 9.2.2: the sides before the merge (for invariant 25 and MS18)
        self.guarded = []    # 9.2.2: (t, s) pairs that only the guard kept apart, by lead

    def actor_set(self, roles=None):
        return {(a["type"], a["ref"]) for a in self.actors if roles is None or a["role"] in roles}

    def seq_of(self, e):
        return next((k + 1 for k, a in enumerate(self.actors) if (a["type"], a["ref"]) == e), 0)

    def counts(self):
        """The five counts of invariant 9: places, regions, actors other than voices (09e 6.2), keys, events."""
        return (len(self.places), len({p["region"] for p in self.places}),
                sum(1 for a in self.actors if a["role"] != VOICE and not a.get("adv")), len(self.keys), len(self.events))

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
    M.actors.append(dict(role=role, type=t, ref=i, event=named[-1] if named else M.c["event"], side=0, stance=0, tt=0,
                         toward=0, want=0, wt=0, wr=0, ending=0, adv=0, bar=0, route=[]))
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


def compose_core(w, tun, M):
    """09e 7.2 steps 1 to 3 (09b 8.2 steps 1 to 3): core, wardens, patrons."""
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


def heart_holder(w, heart):
    """09e 7.2 step 7: the live realm that owns the heart's standing settlement; else the live realm of the open
    region_control row of the heart's region; 0 none (reading T-9)."""
    u = heart["settlement"]
    if u and stands(w, u) and live(w, w.towns[u]["owner_civ"]):
        return w.towns[u]["owner_civ"]
    ctl = open_control(w, heart["region"])
    return ctl if live(w, ctl) else 0


def compose_rest(w, tun, M):
    """09e 7.2 steps 4 to 7: side leads, orders, hosts, the holder, then the witnesses of 09b 8.2 step 4."""
    c = M.c
    for sd in M.sides:
        add_actor(w, M, PARTY, *sd["lead"])
        for co in sd["co"]:                       # r3: each side's co-leads after its lead
            add_actor(w, M, PARTY, *co)
    n = 0
    for o in participants_by_count(w, c["X"], T_FACTION):
        if n < tun["orders_max"] and w.factions.get(o, {}).get("kind") == 3 and not_ended(w, o) and \
                add_actor(w, M, ORDER, T_FACTION, o):
            n += 1
    for a in list(M.actors):
        if a["type"] == T_FACTION and w.factions[a["ref"]]["kind"] == 3:
            host = serves(w, a["ref"])
            if host and host != w.factions[a["ref"]]["civ"] and live(w, host):
                add_actor(w, M, HOST, T_CIV, host)
    if M.holder:
        add_actor(w, M, HOLDER, T_CIV, M.holder)
    n = 0
    for r in participants_by_count(w, c["X"], T_CIV):
        if n < tun["witness_max"] and live(w, r) and add_actor(w, M, WITNESS, T_CIV, r):
            n += 1
    M.steps17 = M.actor_set()


# ---------------------------------------------------------------------------
# 09e 9: sides. A side while it is built: dict(rule, lead (type, id), want, wt, wr)
# ---------------------------------------------------------------------------

STRIKES = ("monster_raid", "settlement_overrun", "settlement_fled", "hold_lost")   # 48, 49, 56, 96


def struck_by(w, m):
    """The realms named as `civilization` by an event of kind 48, 49, 56 or 96 naming monster m."""
    return {w.first(e, "civilization") for e in w.naming(STRIKES, "monster", m)} - {0}


def faithful(w, g):
    """09e 9.1 FAITHFUL(g): the cult of g, not ended, minimising (status 1 before 2, id); none: the god itself."""
    fs = [f for f in sorted(w.factions) if w.factions[f]["kind"] == 1 and w.factions[f]["god"] == g and not_ended(w, f)]
    if fs:
        return (T_FACTION, min(fs, key=lambda f: (0 if w.factions[f]["status"] == 1 else 1, f)))
    return (T_GOD, g) if g in w.gods else None


def claim(w, heart, R, Z):
    """09e 9.1 CLAIM(R): the first live realm not in Z of the region's holder, its latest claimant, the owner of the
    standing town nearest the heart."""
    alts = [open_control(w, R)]
    evs = [e for e in w.of_kind("claim", "claim_settlements") if w.events[e]["region"] == R]
    if evs:
        alts.append(w.first(evs[-1], "claimant"))
    u = nearest_town(w, (heart["x"], heart["y"]), 0)
    if u:
        alts.append(w.towns[u]["owner_civ"])
    return next(((T_CIV, r) for r in alts if r and live(w, r) and (T_CIV, r) not in Z), None)


def shield(w, m, Z):
    """09e 9.1 SHIELD(m): a live realm the monster never struck, at war or in enmity with a live realm it did."""
    V = struck_by(w, m)
    liveV = [v for v in sorted(V) if live(w, v)]
    best = None
    for r in sorted(w.civs):
        if not live(w, r) or r in V or (T_CIV, r) in Z or not any(war_or_enmity(w, r, v) for v in liveV):
            continue
        k = (-sum(wars(w, r, v) for v in V), r)
        if best is None or k < best:
            best = k
    return (T_CIV, best[1]) if best else None


def successor_alts(w, c, k):
    """09e 9.1 SUCCESSOR(c), conqueror k: the alternatives in order (the first usable one is taken, reading T-6)."""
    alts = []
    ords = [f for f in orders(w) if w.factions[f]["civ"] == c]
    if ords:
        alts.append((T_FACTION, ords[0]))
    sec = sorted({w.first(e, "civilization") for e in w.of_kind("civ_seceded") if w.first(e, "from") == c} - {0})
    sec = [r for r in sec if live(w, r)]
    if sec:
        alts.append((T_CIV, sec[0]))
    own = {}
    for u in sorted(w.towns):
        o = w.towns[u]["owner_civ"]
        if stands(w, u) and w.towns[u]["founder_civ"] == c and live(w, o) and o != k and \
                w.civs[o]["race"] == w.civs[c]["race"]:
            own[o] = own.get(o, 0) + 1
    if own:
        alts.append((T_CIV, min(own, key=lambda o: (-own[o], o))))
    return alts


def enemy(w, o, Z):
    """09e 9.1 ENEMY(o): a live realm, no vassal of o, at war or in enmity with o, maximising wars, then the id."""
    best = None
    for e in sorted(w.civs):
        if e == o or not live(w, e) or (T_CIV, e) in Z or vassal_row(w, e, o) is not None or not war_or_enmity(w, e, o):
            continue
        k = (-wars(w, e, o), e)
        if best is None or k < best:
            best = k
    return (T_CIV, best[1]) if best else None


def victim(w, m):
    """09e 9.1 VICTIM(m): the live realm the monster struck most often, then the smaller id."""
    cnt = {}
    for e in w.naming(STRIKES, "monster", m):
        r = w.first(e, "civilization")
        if live(w, r):
            cnt[r] = cnt.get(r, 0) + 1
    return (T_CIV, min(cnt, key=lambda r: (-cnt[r], r))) if cnt else None


def evil_cults(w):
    return [f for f in sorted(w.factions) if w.factions[f]["kind"] == 1 and not_ended(w, f) and evil_god(w, w.factions[f]["god"])]


def dark_lead(w, tun, M):
    """09e 9.6: the dark thing D, whether it is contained at E, the victims V and the lead by DARK; None when the kind
    has no dark side or no step gives a lead."""
    c = M.c
    kind, info, heart = c["kind"], c["info"], c["heart"]
    M.V, M.D = None, None
    if kind not in (1, 2, 3, 5):
        return None
    if kind == 3:
        a = info["a"]
        row, h = w.artifacts[a], open_holding(w, a)
        D, contained = (T_ARTIFACT, a), c["state"] == CONTAINED
        V = {row["civ"]} | ({h["holder"]} if h and h["state"] == 1 else set())
        V |= {w.first(e, "civilization") for e in w.naming(("artifact_corrupted", "artifact_cast_out"), "artifact", a)}
        g = row["god"]
    else:
        m = info["m"]
        D = (T_MONSTER, m)
        contained = kind == 2 or (kind == 5 and w.monsters[m].get("status", 1) == 2)
        V = {w.first(e, "civilization") for e in w.naming(STRIKES + ("deep_sealed", "warren_sealed"), "monster", m)}
        V |= {w.first(e, "ally") for e in w.naming(("ally_aided_hold",), "monster", m)}
        V |= {i for role, t, i in c["core"] if role in (HEIR, WARDEN) and t == T_CIV}
        born = w.monsters[m]["born_event"]
        g = w.first(born, "actor") if w.kind(born) == "divine_monster" else 0
    V = {v for v in V if v in w.civs}
    M.V, M.D = V, D
    liveV = [v for v in sorted(V) if live(w, v)]
    cults = evil_cults(w)
    lead, step = None, 0
    if g and evil_god(w, g):                                            # step 1: its god's cult
        fs = [f for f in cults if w.factions[f]["god"] == g]
        if fs:
            lead, step = (T_FACTION, min(fs, key=lambda f: (0 if w.factions[f]["status"] == 1 else 1, f))), 1
    if lead is None:                                                    # step 2: a wronged cult
        best = None
        wrongs = w.of_kind("cult_suppressed", "cult_uncovered")
        for f in cults:
            n = sum(1 for e in wrongs if w.first(e, "faction") == f and w.first(e, "civilization") in liveV)
            hid = any(r["a_type"] == 7 and r["a_id"] == f and r["b_type"] == 4 and stands(w, r["b_id"]) and
                      w.towns[r["b_id"]]["owner_civ"] in liveV for r in w.in_force("hidden_in"))
            if (n or hid) and (best is None or (-n, f) < best):
                best = (-n, f)
        if best:
            lead, step = (T_FACTION, best[1]), 2
    if lead is None:                                                    # step 3: an evil people at enmity
        best = None
        for r in sorted(w.civs):
            if live(w, r) and evil_realm(w, r) and r not in V and any(war_or_enmity(w, r, v) for v in liveV):
                k = (-sum(wars(w, r, v) for v in liveV), r)
                if best is None or k < best:
                    best = k
        if best:
            lead, step = (T_CIV, best[1]), 3
    if lead is None and tun["dark_reach_cells"]:                        # step 4: a cult near by
        best = None
        for f in cults:
            p = cult_court(w, f)
            if p is None:
                continue
            dd = d2((p["x"], p["y"]), (heart["x"], heart["y"]))
            if dd <= tun["dark_reach_cells"] ** 2 and (best is None or (dd, f) < best):
                best = (dd, f)
        if best:
            lead, step = (T_FACTION, best[1]), 4
    if lead is None:
        return None
    want = (W_UNLEASH,) + D if contained else ((W_KEEP,) + D if D[0] == T_MONSTER else (W_POSSESS,) + D)
    return dict(lead=lead, step=step, contained=1 if contained else 0, V=V, want=want)


def has_opener(w, lead):
    """09e 11.1: a live realm, an order, a cult or an alive figure opens a side; a god, a monster or a race does not."""
    t, i = lead
    if t == T_CIV:
        return live(w, i)
    if t == T_FACTION:
        return w.factions[i]["kind"] in (1, 3)
    return t == T_FIGURE and alive(w, i)


def extra_endings(M):
    """09e 10.2: the kind's two extra endings as (star, outcome, object)."""
    c = M.c
    i, k, HE = c["info"], c["kind"], heart_entity(c["heart"])
    if k in (1, 2, 5):
        return [(1, W_DESTROY, (T_MONSTER, i["m"])), (0, W_KEEP_SEALED, (T_MONSTER, i["m"]))]
    if k == 3:
        return [(1, W_DESTROY, (T_ARTIFACT, i["a"])), (0, W_KEEP_SEALED, (T_ARTIFACT, i["a"]))]
    if k == 4:
        return [(1, W_DESTROY, (T_MONSTER, i["m"])), (0, W_RECOVER, (T_ARTIFACT, i["a"]))]
    if k == 6:
        return [(0, W_RESTORE, (T_RACE, i["r"])), (0, W_KEEP, HE)]
    if k == 7:
        return [(0, W_RESTORE, (T_CIV, i["c"])), (0, W_DESTROY, (T_CIV, i["k"]))]
    if k in (8, 15):
        return [(1, W_RECONCILE, HE), (0, W_POSSESS, HE)]
    if k == 9:
        return [(0, W_THROW_OFF, (T_CIV, i["o"])), (0, W_KEEP, (T_CIV, i["o"]))]
    if k == 10:
        return [(0, W_EXPOSE, (T_FACTION, i["f"])), (0, W_KEEP_HIDDEN, (T_FACTION, i["f"]))]
    if k == 11:
        return [(0, W_RESTORE, HE), (0, W_KEEP, HE)]
    if k == 12:
        return [(0, W_RECOVER, HE), (0, W_KEEP_SEALED, HE)]
    if k == 13:
        return [(0, W_RESTORE, (T_CIV, i["c"])), (0, W_KEEP, HE)]
    return [(0, W_RESTORE, (T_CIV, i["c"])), (0, W_POSSESS, (T_CIV, i["c"]))]   # K14


def plan_sides(w, tun, M):
    """09e 9.2, 9.6, 9.3: the sides of a matter in order (the lines of the kind, the dark side, the fallback)."""
    c = M.c
    kind, info, heart, state = c["kind"], c["info"], c["heart"], c["state"]
    HE = heart_entity(heart)
    M.holder = heart_holder(w, heart)
    M.dark = dark_lead(w, tun, M)
    sides, leads = [], set()
    if M.dark:
        leads.add(M.dark["lead"])     # in Z, and already a lead for every line below
    cap = tun["sides_max"] - (1 if M.dark else 0)

    def usable(e):
        if e is None or not e[1] or not exists(w, *e) or e in leads:
            return False
        t, i = e
        return live(w, i) if t == T_CIV else not_ended(w, i) if t == T_FACTION else alive(w, i) if t == T_FIGURE else True

    def line(rule, alts, want, obj):
        """One line of the table: the first alternative that gives a usable lead (reading T-6)."""
        if len(sides) >= cap:
            return
        for e in alts:
            if callable(e):
                e = e()
            if usable(e):
                wn = want(e) if callable(want) else want
                sides.append(dict(rule=rule, lead=e, want=wn, wt=obj[0], wr=obj[1]))
                leads.add(e)
                return

    def core_of(role, t=T_CIV):
        return next(((ty, i) for r, ty, i in c["core"] if r == role and ty == t), None)

    R3 = lambda r: (T_CIV, r) if r else None   # noqa: E731
    if kind == 1:
        m, L = info["m"], info["L"]
        line(1, [core_of(HEIR)], W_RECOVER if state == UNREDRESSED else W_DESTROY, HE if state == UNREDRESSED else (T_MONSTER, m))
        if state == UNREDRESSED:
            line(5, [lambda: claim(w, heart, site_row(w, L)["region"], leads)], W_POSSESS, HE)
        line(4, [lambda: shield(w, m, leads)], W_KEEP, (T_MONSTER, m))
    elif kind == 2:
        m, L, x = info["m"], info["L"], info["x"]
        sworn = [o for o in orders(w) if sworn_names(w, o, info["pairs"])]
        aided = w.naming(("ally_aided_hold",), "monster", m)
        line(7, [(T_FACTION, sworn[0]) if sworn else None, R3(w.first(aided[0], "ally")) if aided else None, core_of(WARDEN)],
             W_KEEP_SEALED, (T_MONSTER, m))
        h = w.first(x, "civilization") if (w.first(x, "site") or w.kind(x) == "warren_sealed") else 0
        line(2, [R3(h), core_of(HEIR)], W_REOPEN, HE)
        line(5, [lambda: claim(w, heart, site_row(w, L)["region"], leads)], W_REOPEN, HE)
        line(4, [lambda: shield(w, m, leads)], W_REOPEN, HE)
    elif kind == 3:
        a = info["a"]
        row, h = w.artifacts[a], open_holding(w, a)
        A = (T_ARTIFACT, a)
        bearer = (T_CIV, h["holder"]) if h["state"] == 1 else (T_FIGURE, h["holder"]) if h["state"] == 2 else None
        line(1, [bearer], W_KEEP, A)
        kc = cast_out(w, a)                                              # 9.2.1 (r3): the caster-out K(a)
        if not (kc and row["civ"] == kc):
            line(2, [R3(row["civ"])], W_RECOVER, A)                      # no "else": nobody inherits the line
        sworn = [o for o in orders(w) if sworn_names(w, o, {A})]
        line(8, [R3(kc), (T_FACTION, sworn[0]) if sworn else None],
             lambda e: W_DESTROY if e[0] == T_CIV else W_KEEP_SEALED, A)
        if evil_god(w, row["god"]):
            line(3, [faithful(w, row["god"])], W_POSSESS, A)
    elif kind == 4:
        a, m = info["a"], info["m"]
        row = w.artifacts[a]
        A = (T_ARTIFACT, a)
        line(1, [R3(row["civ"])], W_RECOVER, A)
        occ = row.get("occasion", 0)
        if w.kind(occ) == "succession_disputed":
            cl = w.first(occ, "claimant")
            line(5, [R3(w.first(occ, "new_realm")), (T_FIGURE, cl) if cl else None], W_POSSESS, A)
        taken = w.naming(("artifact_taken",), "artifact", a)
        line(5, [R3(w.first(taken[-1], "from")) if taken else None], W_RECOVER, A)
        line(4, [lambda: shield(w, m, leads)], W_KEEP, HE)
    elif kind == 5:
        m, L, o = info["m"], info["L"], info["o"]
        if o:
            line(1, [core_of(HEIR)], W_RECOVER, HE)
        else:
            line(1, [victim(w, m)], W_DESTROY, (T_MONSTER, m))
        patron = core_of(PATRON, T_GOD)
        if patron:
            line(3, [faithful(w, patron[1])], W_KEEP, (T_MONSTER, m))
        line(4, [lambda: shield(w, m, leads)], W_KEEP, (T_MONSTER, m))
        if o:
            line(5, [lambda: claim(w, heart, site_row(w, L)["region"], leads)], W_POSSESS, HE)
    elif kind == 6:
        r, cv, foe = info["r"], info["c"], info["foe"]
        RR = (T_RACE, r)
        line(1, [R3(cv)], W_RESTORE, RR)
        if foe:
            ra, rb = sorted((w.civs[cv]["race"], w.civs[foe]["race"]))
            rows = w.race_rel.get((ra, rb), [])
            finish_them = joined(w, "war", foe, cv) and bool(rows) and rows[-1][1] == 0
            line(2, [R3(foe)], W_DESTROY if finish_them else W_KEEP, RR)
        cnt = {}
        for e in c["X"]:
            if w.kind(e) == "people_expelled":
                x = w.first(e, "civilization")
                if live(w, x) and x != foe:
                    cnt[x] = cnt.get(x, 0) + 1
        line(8, [R3(min(cnt, key=lambda x: (-cnt[x], x))) if cnt else None], W_KEEP, RR)
    elif kind == 7:
        cv, k = info["c"], info["k"]
        line(9, successor_alts(w, cv, k), W_RESTORE, (T_CIV, cv))
        line(2, [R3(k)], W_KEEP, (T_CIV, cv))
        line(6, [R3(M.holder)], W_KEEP, HE)
    elif kind in (8, 15):
        p, q = info["p"], info["q"]
        ctl = open_control(w, heart["region"])
        line(1, [R3(p)], W_KEEP if ctl == p else W_POSSESS, HE)
        line(2, [R3(q)], W_KEEP if ctl == q else W_POSSESS, HE)
    elif kind == 9:
        o, V = info["o"], info["V"]
        agg = [v for v in V if aggrieved(w, v, o)]
        line(1, [R3(agg[0] if agg else V[0])], W_THROW_OFF, (T_CIV, o))
        line(2, [R3(o)], W_KEEP, (T_CIV, o))
        line(8, [lambda: enemy(w, o, leads)], W_DESTROY, (T_CIV, o))
    elif kind == 10:
        f, warden = info["f"], info["warden"]
        evil = evil_god(w, w.factions[f]["god"])
        F = (T_FACTION, f)
        line(1, [F], W_KEEP_HIDDEN if evil else W_RESTORE, F)
        line(2, [R3(warden)], W_EXPOSE if evil else W_DESTROY, F)
        if M.holder != warden:
            line(6, [R3(M.holder)], W_EXPOSE if evil else W_DESTROY, F)
    elif kind == 11:
        fig, mark = info["fig"], info["mark"]
        heir = core_of(HEIR)
        line(1, [heir], W_RESTORE, HE)
        if fig and alive(w, fig):
            line(2, [(T_FIGURE, fig)], W_KEEP, HE)
        elif fig in w.figures and heir and war_or_enmity(w, w.figures[fig]["civ"], heir[1]):
            line(2, [R3(w.figures[fig]["civ"])], W_KEEP, HE)
        line(5, [lambda: claim(w, heart, mark["region"], leads)], W_POSSESS, HE)
    elif kind == 12:
        row = site_row(w, info["s"])
        line(1, [R3(row["founder_civ"])], W_RECOVER, HE)
        line(5, [lambda: claim(w, heart, row["region"], leads)], W_POSSESS, HE)
    elif kind == 13:
        cv = info["c"]
        if not live(w, cv):
            k = next((i for _s, _r, t, i in w.parts.get(w.civs[cv]["ending_event"], ()) if t == T_CIV and i != cv), 0)
            line(9, successor_alts(w, cv, k), W_RESTORE, (T_CIV, cv))
            line(2, [R3(k)], W_KEEP, (T_CIV, cv))
            line(6, [R3(M.holder)], W_KEEP, HE)
        else:
            line(1, [R3(cv)], W_KEEP, (T_CIV, cv))
            line(8, [lambda: enemy(w, cv, leads)], W_POSSESS, (T_CIV, cv))
    elif kind == 14:
        cv, k, km = info["c"], info["k"], info["km"]
        C = (T_CIV, cv)
        line(1, [C], W_RESTORE, C)
        if k:
            line(2, [R3(k)], W_POSSESS, C)
        for x in sorted({w.first(e, "civilization") for e in info["secs"]} - {0}):
            line(8, [R3(x)], W_KEEP, C)
        if km:
            line(4, [lambda: shield(w, km, leads)], W_KEEP, C)
    if M.dark:                                                           # 9.6: after the lines, before the fallback
        dw = M.dark["want"]
        sides.append(dict(rule=11, lead=M.dark["lead"], want=dw[0], wt=dw[1], wr=dw[2]))
    # 9.2.2 (r3): allied leads with one want and one object are one side; after the lines and the dark side, before 9.3
    for sd in sides:
        sd["co"] = []
    M.unmerged = [dict(sd, co=[]) for sd in sides]
    M.guarded = []
    X = set(c["X"])

    def two(ss):
        op = [x for x in ss if has_opener(w, x["lead"])]
        return any(sides_opposed(M, op[i], op[j]) for i in range(len(op)) for j in range(i + 1, len(op)))

    kept = []
    for n, t in enumerate(sides):
        into = None
        for sd in kept:
            if sd["rule"] == 11 or t["rule"] == 11:
                continue
            if (sd["want"], sd["wt"], sd["wr"]) != (t["want"], t["wt"], t["wr"]):
                continue
            if not allied(w, X, t["lead"], sd["lead"]):
                continue
            if t["want"] in (W_RECOVER, W_POSSESS):
                H, rt = holder_of(w, (t["wt"], t["wr"])), realm_of(w, t["lead"])
                if H[1] and (H == t["lead"] or (rt and H == (T_CIV, rt))):
                    continue
            later = sides[n + 1:]
            if two(kept + [t] + later) and not two(kept + later):         # the guard
                M.guarded.append((t["lead"], sd["lead"]))
                continue
            into = sd
            break
        if into is not None:
            into["co"].append(t["lead"])
        else:
            kept.append(t)
    sides = kept
    if not any(has_opener(w, sd["lead"]) for sd in sides):               # 9.3
        u = nearest_town(w, (heart["x"], heart["y"]), heart["settlement"] if heart["form"] == 2 else 0)
        lead = w.towns[u]["owner_civ"] if u and live(w, w.towns[u]["owner_civ"]) else \
            next((r for r in sorted(w.civs) if live(w, r)), 0)
        if lead:
            _star, out, obj = extra_endings(M)[0]
            sides.append(dict(rule=10, lead=(T_CIV, lead), want=out, wt=obj[0], wr=obj[1], co=[]))
        else:
            M.sideless = 1
    for sd in sides:
        sd.update(ending=0, voice=0, ot=0, oref=0, service=0, st=0, sr=0, hook=0, place=0, borrow=0, court_realm=0)
    M.sides = sides


def court_of(w, lead):
    """09e 12.1: where the lead's voice is found, as a place; None for a god, a monster, a race."""
    t, i = lead
    if t == T_CIV:
        return seat_place(w, i)
    if t == T_FACTION:
        f = w.factions[i]
        return p_site(w, order_place_site(w, i)) if f["kind"] == 3 else cult_court(w, i) if f["kind"] == 1 else None
    if t == T_FIGURE:
        return seat_place(w, w.figures[i]["civ"]) if live(w, w.figures[i]["civ"]) else None
    return None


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
    xs = set(c["X"])                                  # the scars read X (X u W for K6: 09e 4.3.1)
    ruined = [u for u in sorted(w.towns) if not stands(w, u) and w.towns[u]["ruin_event"] in xs]
    n = 0
    for u in sorted(ruined, key=lambda u: (-w.towns[u]["ruin_event"], u)):
        if n >= tun["scars_max"]:
            break
        r = ruin_site_of(w, u)
        before = len(M.places)
        add_place(w, M, P_SCAR, p_site(w, r) if r else p_town(w, u), (T_TOWN, u))
        n += len(M.places) - before
    for sd in M.sides:                                # 09e 12.1: courts, after the scars and before the key places
        # r3 (12.1): a voice borrowed by rows 2 to 4 of 11.1.1 has its court at the seat place of that ruler's realm
        p = seat_place(w, sd["court_realm"]) if sd["borrow"] >= 2 else court_of(w, sd["lead"])
        sd["place"] = add_place(w, M, P_COURT, p, sd["lead"]) if p else 0


def compose_events(w, tun, M):
    c = M.c
    X, d = c["X"], c["event"]
    if not X:
        M.events = [(d, 4)]
        return
    o, l = X[0], X[-1]
    held = {o, l, d}
    M.event_step = {}
    if c["kind"] == 6 and c["info"].get("foe"):
        # 09e 4.3.1 (r3): the last war, then the earlier wars, before the walk by salience. A cap counts the events
        # taken; an event already held is passed over and does not count (reading T-32).
        W = [e for e in c["info"]["W"] if e in w.events]
        kd = w.kind

        def take(e, step):
            if e in held or len(held) >= tun["events_max"]:
                return False
            held.add(e)
            M.event_step[e] = step
            return True
        by_dead = lambda e: (-dead_of(w, e), e)   # noqa: E731
        decl = [e for e in W if kd(e) == "war_declared"]
        if decl:
            wl = decl[-1]
            take(wl, 1)
            end = next((e for e in W if e > wl and kd(e) in WAR_ENDS), 0)
            if end:
                take(end, 1)
            n = 0
            for e in sorted((e for e in W if e > wl and kd(e) in WAR_TAKINGS), key=by_dead):
                if n >= 3:
                    break
                n += 1 if take(e, 1) else 0
            if n < 2:
                for e in sorted((e for e in W if e > wl and kd(e) in WAR_BATTLES), key=by_dead):
                    if n >= 3:
                        break
                    n += 1 if take(e, 1) else 0
            n = 0
            for k in range(len(decl) - 2, -1, -1):
                v, nxt = decl[k], decl[k + 1]
                if n < 4 and take(v, 2):
                    n += 1
                end = next((e for e in W if v < e < nxt and kd(e) in WAR_ENDS), 0)
                if end and n < 4 and take(end, 2):
                    n += 1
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


def key_reason(w, M, item, cls, structure=0):
    """09e 12.2: the first reason that holds for a key, A being the actors of steps 1 to 7: (reason, type, ref)."""
    A, X = M.steps17, set(M.c["X"])
    t, ref = item
    p, holder = item_location(w, t, ref)
    if t == T_ARTIFACT:
        row, h = w.artifacts[ref], open_holding(w, ref)
        if (T_CIV, row["civ"]) in A:
            return 1, T_CIV, row["civ"]
        taken = [e for e in w.naming(("artifact_taken",), "artifact", ref) if (T_CIV, w.first(e, "from")) in A]
        if taken:
            return 2, T_CIV, w.first(taken[-1], "from")
        if h and h["state"] == 5 and (T_FIGURE, h["holder"]) in A:
            return 3, T_FIGURE, h["holder"]
        named = [e for e in w.named(T_ARTIFACT, ref) if e in X]
        if named:
            return 4, T_EVENT, named[-1]
        if h and h["holder"] and (h["holder_type"], h["holder"]) in A:
            return 5, h["holder_type"], h["holder"]
    elif t == T_PRIZE:
        row = next(q for q in w.prizes if q["id"] == ref)
        if row.get("figure", 0) and (T_FIGURE, row["figure"]) in A:
            return 3, T_FIGURE, row["figure"]
    elif t == T_CHRONICLE:
        row = next(q for q in w.chronicles if q["id"] == ref)
        if (row["subject_type"], row["subject"]) in A:
            return 4, row["subject_type"], row["subject"]
    elif t == T_COPY:
        row = next(q for q in w.copies if q["id"] == ref)
        author = w.books.get(row["book"], {}).get("author", 0)
        if author and (T_FIGURE, author) in A:
            return 4, T_FIGURE, author
    if holder and (T_CIV, holder) in A:
        return 5, T_CIV, holder
    at = [q for q in M.places if q["role"] in (P_HEART, P_STRONGHOLD, P_SEAT, P_SCAR, P_COURT)]
    if p["site"] and any(q["site"] == p["site"] for q in at):
        return 6, T_SITE, p["site"]
    if p["settlement"] and any(q["settlement"] == p["settlement"] for q in at):
        return 6, T_TOWN, p["settlement"]
    if cls == 2:
        return 7, T_STRUCTURE, structure
    return 8, 0, 0


def bound_items(w, M):
    """09b 10.2 with the classes 09e 12.2 adds: artifacts named in an event of X, lesser items of an actor's realm or
    figure, findables and copies that lie at a place of the matter (reason 6)."""
    A = M.actor_set()
    c = M.c
    X = set(c["X"])
    out = []
    for a in sorted(w.artifacts):
        if c["st"] == T_ARTIFACT and c["sid"] == a:
            continue
        row = w.artifacts[a]
        refs = {(T_CIV, row["civ"]), (T_GOD, row["god"])}
        if row["maker_kind"] in (1, 2, 3):
            refs.add((T_FIGURE, row["maker"]))
        refs |= {(h["holder_type"], h["holder"]) for h in w.holdings.get(a, ())}
        if {r for r in refs if r[1]} & A or any(e in X for e in w.named(T_ARTIFACT, a)):
            out.append((T_ARTIFACT, a))
    for k in w.copies:
        if (T_FIGURE, w.books.get(k["book"], {}).get("author", 0)) in A:
            out.append((T_COPY, k["id"]))
    for k in w.chronicles:
        if (k["subject_type"], k["subject"]) in A and k["id"] != M.chronicle:
            out.append((T_CHRONICLE, k["id"]))
    for q in w.prizes:
        if q["kind"] == 3 and ((q.get("civ", 0) and (T_CIV, q["civ"]) in A) or (q.get("figure", 0) and (T_FIGURE, q["figure"]) in A)):
            out.append((T_PRIZE, q["id"]))
    out = [(t, r) for t, r in out if item_location(w, t, r) is not None]
    more = [(t, r) for _q, _wo, t, r in findables(w, M)] + [(T_COPY, k["id"]) for k in w.copies]
    for item in more:
        if item not in out and item_location(w, *item) is not None and key_reason(w, M, item, 1)[0] == 6:
            out.append(item)
    return out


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

    def take(item, cls, structure=0):
        p, holder = item_location(w, *item)
        reason, rt, rr = key_reason(w, M, item, cls, structure)
        seq = add_place(w, M, P_KEY, p)
        M.keys.append(dict(type=item[0], ref=item[1], cls=cls, place=seq, holder=holder, site=p["site"], reason=reason,
                           rt=rt, rr=rr))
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
        if M.ties[x] == 3 and len(M.keys) >= tun["keys_floor"]:   # 09e 12.2: a near structure only below the floor
            continue
        cov = set(covered_sites(w, x))
        items = findables(w, M, cov) + [(2, 0, T_COPY, k["id"]) for k in w.copies if k["site"] in cov]
        items = [i for i in items if (i[2], i[3]) not in taken]
        if not items:
            M.great_keyless += 1
            continue
        wkey = lambda i: 0 if key_reason(w, M, (i[2], i[3]), 0)[0] <= 6 else 1   # noqa: E731
        q, worth, t, r = min(items, key=lambda i: (wkey(i), i[0], -i[1], i[2], i[3]))
        take((t, r), 2, x)
    while len(M.keys) < tun["keys_floor"]:
        best = None
        for _q, worth, t, r in findables(w, M):
            if (t, r) in taken:
                continue
            p, _holder = item_location(w, t, r)
            k = (0 if key_reason(w, M, (t, r), 0)[0] <= 6 else 1, 1 if p["region"] in regions else 0, -worth, t, r)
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
    for genitives in (True, False):   # 09e 13: a form with more than two " of " is skipped on the first walk
        for k in range(F):
            if young and (i0 + k) % F == 0:
                continue
            text, used = fill(forms[(i0 + k) % F], names)
            if genitives and text.count(" of ") > 2:
                continue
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
    core = M.actor_set((THREAT, BEARER, HEIR, WARDEN, PARTY, VOICE, HOLDER, KEEPER, HOST, ORDER))   # 09e 7.2
    if (h["giver_type"], h["giver_id"]) in core or target in core or core & set(typed):
        return 2
    sites = {p["site"] for p in M.places if p["role"] in (P_HEART, P_KEY) and p["site"]}
    if hook_points(w, h) & sites:
        return 3
    if not h["site"] and h["settlement"] and h["settlement"] == M.places[0]["settlement"]:
        return 3
    return 0


# ---------------------------------------------------------------------------
# 09e 8 to 12: voices, stances, the side of an actor, endings, services, rumours, links
# ---------------------------------------------------------------------------

def opener_of(w, lead):
    """09e 11.1: (voice figure or 0, open_type, open_ref) of a lead."""
    t, i = lead
    if t == T_CIV and live(w, i):
        r = ruler_at_e(w, i)
        return (r if alive(w, r) else 0), T_CIV, i
    if t == T_FACTION and w.factions[i]["kind"] == 3:
        return master(w, i), T_FACTION, i
    if t == T_FACTION and w.factions[i]["kind"] == 1:
        f = w.factions[i].get("founder", 0)
        return (f if alive(w, f) else 0), T_FACTION, i
    if t == T_FIGURE and alive(w, i):
        return i, T_FIGURE, i
    return 0, 0, 0


def plan_voices(w, M):
    """09e 11.1 and 11.1.1 (r3): each side's voice and opener, in two passes. Pass 1: every side takes its own voice; a
    figure that already speaks for an earlier side is not a voice again (reading T-13). Pass 2: a side that still has
    none and whose opener is of type 7 borrows a living ruler: `borrow` is the row of 11.1.1 (1 to 4) that gave it,
    `court_realm` the realm of rows 2 to 4. No actor row is added here (7.2 step 9 is add_voice_actors)."""
    spoken = set()
    for sd in M.sides:
        v, sd["ot"], sd["oref"] = opener_of(w, sd["lead"])
        if v and v in spoken:
            v = 0
        sd["voice"], sd["borrow"], sd["court_realm"] = v, 0, 0
        if v:
            spoken.add(v)
    for sd in M.sides:
        if sd["voice"] or sd["ot"] != T_FACTION:
            continue
        o = sd["oref"]
        f = w.factions[o]
        cands = [(1, opener_of(w, co)[0], 0) for co in sd["co"]]
        if f["kind"] == 3:
            host = serves(w, o)
            if host and live(w, host):
                cands.append((2, ruler_at_e(w, host), host))
            if live(w, f["civ"]) and f["civ"] != host:
                cands.append((3, ruler_at_e(w, f["civ"]), f["civ"]))
        elif f["kind"] == 1:
            host = cult_host(w, o)                # reading T-34: row 4 names one realm
            if host:
                cands.append((4, ruler_at_e(w, host), host))
        for row, v, realm in cands:
            if v and alive(w, v) and v not in spoken:
                sd["voice"], sd["borrow"], sd["court_realm"] = v, row, realm
                spoken.add(v)
                break


def add_voice_actors(w, M):
    """7.2 step 9: a voice not yet an actor joins with role 10 and its lead's event."""
    for sd in M.sides:
        v = sd["voice"]
        if v and (T_FIGURE, v) != sd["lead"] and add_actor(w, M, VOICE, T_FIGURE, v):
            M.actors[-1]["event"] = M.actors[M.seq_of(sd["lead"]) - 1]["event"]


def is_order(w, e):
    return e[0] == T_FACTION and w.factions[e[1]]["kind"] == 3


def pair_test(w, n, p, q, X):
    """09e 8: test n (1 to 7) of the table for actor p against target q, X the event set (a set)."""
    (pt, pi), (qt, qi) = p, q
    pr, qr = pt == T_CIV, qt == T_CIV
    if n == 1:
        return pr and qr and vassal_row(w, pi, qi) is not None
    if n == 2:
        if pr and is_order(w, q):
            return serves(w, qi) == pi and pi != w.factions[qi]["civ"]
        if pr and qt == T_FIGURE:
            ex = w.naming(("exiled",), "figure", qi)
            return bool(ex) and w.first(ex[-1], "host") == pi and w.figures[qi].get("status", 1) == 2
        return False
    if n == 3:
        return pr and qr and any(e in X and w.first(e, "ally") == pi and w.first(e, "partner") == qi
                                 for e in w.of_kind("ally_refused", "ally_withdrew"))
    if n == 4:
        if pr and qr:
            return war_or_enmity(w, pi, qi)
        if is_order(w, p) and qr:
            lost = w.naming(("order_seat_lost",), "order", pi)
            return bool(lost) and w.first(lost[-1], "taker") == qi
        return False
    if n == 5:
        if pr and qr:
            if joined(w, "alliance", pi, qi):
                return True
            if parting(w, pi, qi):   # r3 (8, F1): the event clause is void for a parted pair
                return False
            for e in w.of_kind("ally_joined_war", "ally_aided_hold"):
                if e in X and w.first(e, "ally") == pi and w.first(e, "partner") == qi:
                    return True
            for e in w.of_kind("overlord_defended"):
                if e in X and w.first(e, "overlord") == pi and w.first(e, "vassal") == qi:
                    return True
            for e in w.of_kind("allied_battle", "battle_led"):
                if e in X and ((w.has(e, "winner_ally", pi) and w.has(e, "winner", qi)) or
                               (w.has(e, "loser_ally", pi) and w.has(e, "loser", qi))):
                    return True
            return False
        if is_order(w, p) and qr:
            return serves(w, pi) == qi
        if pr and is_order(w, q):
            return serves(w, qi) == pi and pi == w.factions[qi]["civ"]
        return False
    if n == 6:
        if pr and qt == T_MONSTER:
            if any(w.first(e, "civilization") == pi for e in w.naming(("monster_driven_off", "hero_rose"), "monster", qi)):
                return True
            return any(w.first(e, "civilization") == pi and not_ended(w, w.first(e, "order"))
                       for e in w.naming(("order_founded",), "monster", qi))
        if is_order(w, p) and qt == T_MONSTER:
            return any(w.first(e, "monster") == qi for e in w.naming(("order_founded",), "order", pi))
        return False
    if n == 7:
        if pr and qt == T_MONSTER:
            return any(w.first(e, "civilization") == pi for e in w.naming(STRIKES, "monster", qi))
        if pr and qr:
            return any(e in X and w.first(e, "attacker") == qi and w.first(e, "defender") == pi
                       for e in w.of_kind("sacked", "settlement_captured"))
        if pt == T_FACTION and qr:
            return any(w.first(e, "civilization") == qi for e in w.naming(("cult_suppressed", "cult_uncovered"), "faction", pi))
        return False
    return False


TEST_STANCE = {1: ST_VASSAL, 2: ST_SHELTER, 3: ST_REFUSED, 4: ST_ENEMY, 5: ST_ALLY, 6: ST_HUNTING, 7: ST_VICTIM}


def actor_stance(w, M, a, targets, voice_of, colead_of=None):
    """09e 8: (stance, toward_type, toward) of one actor."""
    c = M.c
    e = (a["type"], a["ref"])
    t, i = e
    subject, HE = (c["st"], c["sid"]), heart_entity(c["heart"])
    if e in voice_of:
        return (ST_SPEAKS,) + voice_of[e]
    if colead_of and e in colead_of:   # r3: the first of tests 1, 2 and 5 toward its side's lead, else ally of it
        q = colead_of[e]
        Xs = set(c["X"])
        for n in (1, 2, 5):
            if pair_test(w, n, e, q, Xs):
                return (TEST_STANCE[n],) + q
        return (ST_ALLY,) + q
    if t == T_GOD:
        if subject[0] == T_MONSTER:
            born = w.monsters[subject[1]]["born_event"]
            if w.kind(born) == "divine_monster" and w.first(born, "actor") == i:
                return (ST_PATRON,) + subject
        if subject[0] == T_ARTIFACT and w.artifacts[subject[1]]["god"] == i:
            return (ST_PATRON,) + subject
        f = next((b["ref"] for b in M.actors if b["type"] == T_FACTION and w.factions[b["ref"]]["god"] == i), 0)
        return (ST_PATRON, T_FACTION, f) if f else (0, 0, 0)
    if t == T_RACE or (t == T_FIGURE and not alive(w, i)) or (t == T_CIV and not live(w, i)) or \
            (t == T_FACTION and not not_ended(w, i)):
        return 0, 0, 0
    if t in (T_MONSTER, T_FIGURE):
        arts = ([subject[1]] if subject[0] == T_ARTIFACT else []) + [k["ref"] for k in M.keys if k["type"] == T_ARTIFACT]
        for art in arts:
            h = open_holding(w, art)
            if h and (h["holder_type"], h["holder"]) == e:
                return ST_HOLDING, T_ARTIFACT, art
        if t == T_MONSTER:
            return 0, 0, 0
    X = set(c["X"])
    for n in range(1, 8):
        for q in targets:
            if q != e and pair_test(w, n, e, q, X):
                return (TEST_STANCE[n],) + q
    if t == T_CIV:                                                       # test 8, a realm
        if i == M.holder:
            return (ST_HOLDING,) + HE
        k = next((k for k in M.keys if k["holder"] == i), None)
        if k:
            return ST_HOLDING, k["type"], k["ref"]
        if subject[0] == T_ARTIFACT:
            h = open_holding(w, subject[1])
            if h and h["state"] == 1 and h["holder"] == i:
                return (ST_HOLDING,) + subject
    elif is_order(w, e):                                                 # test 8, an order (reading T-12)
        named = {(r["b_type"], r["b_id"]) for r in w.in_force("sworn") if r["a_type"] == 7 and r["a_id"] == i}
        if subject in named:
            return (ST_HOLDING,) + subject
        heart = c["heart"]
        if (heart["site"] and (T_SITE, heart["site"]) in named) or (heart["settlement"] and (T_TOWN, heart["settlement"]) in named):
            return (ST_HOLDING,) + HE
        k = next((k for k in M.keys if k["type"] == T_ARTIFACT and (T_ARTIFACT, k["ref"]) in named), None)
        if k:
            return ST_HOLDING, T_ARTIFACT, k["ref"]
    return 0, 0, 0


def equivalent(M, a, b):
    """09e 0: two objects are equivalent in m when they are equal or both are in the prize group G(m)."""
    G = {(M.c["st"], M.c["sid"]), heart_entity(M.c["heart"])}
    return a == b or (a in G and b in G)


def sides_opposed(M, s, t):
    """09e 9.4."""
    return equivalent(M, (s["wt"], s["wr"]), (t["wt"], t["wr"])) and opposed_wants(s["want"], t["want"])


def first_opposed(M, k):
    """The seq of the first side opposed to side k (1-based); 0 none."""
    return next((j + 1 for j, t in enumerate(M.sides) if j + 1 != k and sides_opposed(M, M.sides[k - 1], t)), 0)


def is_two_sided(M, without_rule=0):
    """09e 6.1: two opposed sides, each with an opener. `without_rule` leaves the sides of that rule out (MS1)."""
    ss = [sd for sd in M.sides if sd["ot"] and sd["rule"] != without_rule]
    return any(sides_opposed(M, ss[i], ss[j]) for i in range(len(ss)) for j in range(i + 1, len(ss)))


def stance_context(w, M):
    """The targets of 8 and the maps the placement reads: leads (each side's lead, then its co-leads), the role-1
    actors after them, the voices, the co-leads and the side of every lead and co-lead."""
    leads, lead_side, colead_of = [], {}, {}
    for k, sd in enumerate(M.sides):
        for q in [sd["lead"]] + sd["co"]:
            leads.append(q)
            lead_side[q] = k + 1
        for q in sd["co"]:
            colead_of[q] = sd["lead"]
    targets = list(leads) + [(a["type"], a["ref"]) for a in M.actors if a["role"] == THREAT and (a["type"], a["ref"]) not in leads]
    voice_of = {(T_FIGURE, sd["voice"]): sd["lead"] for sd in M.sides if sd["voice"] and (T_FIGURE, sd["voice"]) != sd["lead"]}
    c = M.c
    parties = [i for role, t, i in c["core"] if role == PARTY and t == T_CIV] if c["kind"] in (8, 15) else []
    return dict(leads=leads, lead_side=lead_side, colead_of=colead_of, targets=targets, voice_of=voice_of, parties=parties)


def victims_plus(w, M, reading=None):
    """09e 9.5.1 V+: V of 9.6; the defender of every siege, sack and capture of X and the loser of every battle of X;
    for a relic the civilization of every tyranny naming it. Lead ruling L-E32 adds (a) the `defender` of every
    `war_declared` and the `holder` of every `claim` that cites an event of X as a cause (reading T-37: the event
    caused need not be in X itself; `reading` "inX", "claims" and "r3" are other readings, for the census only),
    and (b) every `loser_ally` of a battle of X."""
    c = M.c
    out = set(M.V or ())
    X = set(c["X"])
    for e in c["X"]:
        k = w.kind(e)
        if k in ("siege", "sacked", "settlement_captured"):
            out.add(w.first(e, "defender"))
        elif k in WAR_BATTLES:
            out.add(w.first(e, "loser"))
            if reading != "r3":
                out |= {i for _s, r, t, i in w.parts.get(e, ()) if r == "loser_ally" and t == T_CIV}      # L-E32 (b)
    caused = sorted(X) if reading == "inX" else sorted({e for x in X for e in w.kids.get(x, ())})
    if reading == "r3":
        caused = []
    for e in caused:                                                                                      # L-E32 (a)
        if reading == "inX" and not any(x in X for x in w.causes.get(e, ())):
            continue
        k = w.kind(e)
        if k == "war_declared":
            out.add(w.first(e, "defender"))
        elif k == "claim" or (reading == "claims" and k == "claim_settlements"):
            out.add(w.first(e, "holder"))
    if c["kind"] == 3:
        out |= {w.first(e, "civilization") for e in w.naming(("tyranny",), "artifact", c["info"]["a"])}
    return {v for v in out if v in w.civs}


def profits_by_dark(M, sd):
    """09e 9.5.1: the matter is of kind 1, 2, 3 or 5 and the side has rule 11, or rule 3, or wants keep or unleash D."""
    return M.c["kind"] in (1, 2, 3, 5) and M.D is not None and (
        sd["rule"] in (11, 3) or (sd["want"] in (W_KEEP, W_UNLEASH) and (sd["wt"], sd["wr"]) == M.D))


def bar_of(w, M, e, k):
    """09e 9.5.1: the first of the bars B1 to B4 that keeps entity e off side k (1-based); 0 none."""
    sd = M.sides[k - 1]
    rp = realm_of(w, e)
    x = M.endings[sd["ending"] - 1] if sd["ending"] else None
    if x is not None and x["l"]:
        loser = (x["lt"], x["l"])
        if loser == e or (rp and loser == (T_CIV, rp)):
            return 1
    if not rp:
        return 0
    RL = []
    for q in [sd["lead"]] + sd["co"]:
        r = realm_of(w, q)
        if r and r not in RL:
            RL.append(r)
    X = M.c["X"]
    for a in RL:
        if a == rp:
            continue
        if war_or_enmity(w, a, rp):
            return 2
        for ev in X:
            if w.kind(ev) in ("sacked", "settlement_captured") and w.first(ev, "attacker") == a and w.first(ev, "defender") == rp:
                if not any(r["since_event"] > ev for r in rows_joining(w, "alliance", a, rp) + rows_joining(w, "vassal", a, rp)):
                    return 2
    if profits_by_dark(M, sd) and rp in victims_plus(w, M):
        return 2
    if any(a != rp and parting(w, a, rp) for a in RL):
        return 3
    if sd["want"] in (W_RECOVER, W_POSSESS, W_KEEP, W_UNLEASH) and sd["wt"] == T_ARTIFACT and cast_out(w, sd["wr"]) == rp:
        return 4
    return 0


def opposed_sides(M, k):
    """The sides opposed to side k (1-based), in seq order."""
    return [j + 1 for j, t in enumerate(M.sides) if j + 1 != k and sides_opposed(M, M.sides[k - 1], t)]


def route_of(w, M, e, st, q, side_of):
    """09e 9.5: the route of an actor that is no lead or co-lead: (candidate sides in order, whether the bars apply).
    `side_of` is the side of every entity placed so far (I-7)."""
    HE = heart_entity(M.c["heart"])
    sq = side_of.get(q, 0)
    one = [sq] if sq else []
    if st in (ST_SPEAKS, ST_PATRON):
        return one, False
    if st in (ST_ALLY, ST_SHELTER):
        return one, True
    if st == ST_VASSAL:
        if not aggrieved(w, e[1], q[1]):
            return one, True
        r = [j + 1 for j, sd in enumerate(M.sides) if sd["want"] == W_THROW_OFF and (sd["wt"], sd["wr"]) == q]
        return r + ([j for j in opposed_sides(M, sq) if j not in r] if sq else []), True
    if st in (ST_ENEMY, ST_VICTIM):
        if sq:
            return opposed_sides(M, sq), True
        return [j + 1 for j, sd in enumerate(M.sides) if sd["want"] in (W_DESTROY, W_RECOVER) and
                (equivalent(M, (sd["wt"], sd["wr"]), q) or equivalent(M, (sd["wt"], sd["wr"]), HE))], True
    if st == ST_HUNTING:   # r3: a hunter joins a side that would destroy the monster, and no other
        return [j + 1 for j, sd in enumerate(M.sides) if sd["want"] == W_DESTROY and (sd["wt"], sd["wr"]) == q], True
    return [], False


def allied_to_both(w, M, e, st, q, side_of):
    """Lead ruling L-E33 (reading T-38): a realm whose stance is 5 toward q, a lead or co-lead, and for which test 5
    of section 8 also holds toward a lead or co-lead of a side opposed to q's side. It is not placed by target order:
    it is uncommitted. Returns the first such other lead, else None."""
    if st != ST_ALLY or e[0] != T_CIV:
        return None
    lead_side = M.ctx["lead_side"]
    sq = lead_side.get(q, 0)
    if not sq:
        return None
    X = set(M.c["X"])
    opp = opposed_sides(M, sq)
    for q2 in M.ctx["leads"]:
        if q2 != q and q2 != e and lead_side[q2] in opp and pair_test(w, 5, e, q2, X):
            return q2
    return None


def place_on_route(w, M, e, st, q, side_of):
    """(side, route, the bar that moved it): the first candidate of the route from which e is not barred."""
    route, bars = route_of(w, M, e, st, q, side_of)
    if allied_to_both(w, M, e, st, q, side_of):
        return 0, route, 0
    moved = 0
    for j in route:
        b = bar_of(w, M, e, j) if bars else 0
        if not b:
            return j, route, moved
        moved = moved or b
    return 0, route, moved


def want_of(w, M, a, ctx):
    """09e 10.1: the want of an actor of side 0, the first row that holds."""
    c = M.c
    HE = heart_entity(c["heart"])
    e = (a["type"], a["ref"])
    rp = realm_of(w, e)
    parties = ctx["parties"]
    if a["type"] == T_FIGURE and not alive(w, a["ref"]):   # lead ruling L-E34: a dead figure gets no want
        return (0, 0, 0)
    if a["stance"] == ST_VASSAL and aggrieved(w, a["ref"], a["toward"]):                      # 1
        return (W_THROW_OFF, a["tt"], a["toward"])
    if rp:                                                                                  # 2 (r3)
        for q in ctx["leads"]:
            if q[0] == T_CIV and q[1] != rp:
                pt = parting(w, rp, q[1])
                if pt and pt[1] == rp:
                    return (W_THROW_OFF, T_CIV, q[1])
    if rp and c["st"] == T_ARTIFACT and cast_out(w, c["sid"]) == rp:                          # 3 (r3)
        return (W_DESTROY, T_ARTIFACT, c["sid"])
    if a["stance"] == ST_HOLDING:                                                           # 4
        return (W_KEEP, a["tt"], a["toward"])
    if M.holder and e == (T_CIV, M.holder):                                                 # 5 (r3)
        return (W_KEEP,) + HE
    if a["stance"] in (ST_HUNTING, ST_VICTIM) and a["tt"] == T_MONSTER:                     # 6
        return (W_DESTROY, a["tt"], a["toward"])
    if len(parties) == 2 and a["stance"] == ST_REFUSED and a["tt"] == T_CIV and a["toward"] in parties and rp and \
            not any(war_or_enmity(w, rp, p) for p in parties):                              # 7 (r3)
        return (W_RECONCILE,) + HE
    if len(parties) == 2 and a["type"] == T_CIV and live(w, a["ref"]) and a["ref"] not in parties and \
            all(joined(w, "alliance", a["ref"], p) or joined(w, "trade", a["ref"], p) for p in parties):   # 8
        return (W_RECONCILE,) + HE
    return (0, 0, 0)


def ending_for(M, want):
    return next((j + 1 for j, x in enumerate(M.endings) if want[0] and (x["outcome"], x["ot"], x["o"]) == tuple(want)), 0)


def compose_stances(w, M):
    """09e 8, 9.5, 9.5.1, 10.1: stance, side, want and ending of every actor; leads and co-leads first, then actor
    order. The endings are built before (they read the sides only; order of work of section 3)."""
    ctx = stance_context(w, M)
    M.ctx = ctx
    for a in M.actors:
        a["stance"], a["tt"], a["toward"] = actor_stance(w, M, a, ctx["targets"], ctx["voice_of"], ctx["colead_of"])
        a["bar"], a["route"] = 0, []
    side_of = dict(ctx["lead_side"])
    for a in M.actors:
        e = (a["type"], a["ref"])
        if e in ctx["lead_side"]:
            a["side"] = ctx["lead_side"][e]
            continue
        a["side"], a["route"], a["bar"] = place_on_route(w, M, e, a["stance"], (a["tt"], a["toward"]), side_of)
        a["both"] = allied_to_both(w, M, e, a["stance"], (a["tt"], a["toward"]), side_of)   # L-E33
        side_of[e] = a["side"]
    M.side_of = side_of
    for a in M.actors:
        if a["side"]:
            sd = M.sides[a["side"] - 1]
            a["want"], a["wt"], a["wr"], a["ending"] = sd["want"], sd["wt"], sd["wr"], sd["ending"]
        else:
            a["want"], a["wt"], a["wr"] = want_of(w, M, a, ctx)
            a["ending"] = ending_for(M, (a["want"], a["wt"], a["wr"]))


def advocate_candidates(w, M, x, parties):
    """09e 10.3: the candidates for an unfavoured ending x, in order, as entities."""
    c = M.c
    X = c["X"]
    obj = (x["ot"], x["o"])
    if x["outcome"] == W_RECONCILE:
        if len(parties) != 2:
            return []
        cnt = {}
        for e in X:
            if w.kind(e) in ("ally_refused", "ally_withdrew") and w.first(e, "partner") in parties:
                r = w.first(e, "ally")
                if r and live(w, r) and not any(war_or_enmity(w, r, p) for p in parties):
                    cnt[r] = cnt.get(r, 0) + 1
        out = [(T_CIV, r) for r in sorted(cnt, key=lambda r: (-cnt[r], r))]
        out += [(T_CIV, r) for r in sorted(w.civs) if live(w, r) and r not in parties and (T_CIV, r) not in out and
                all(joined(w, "alliance", r, p) or joined(w, "trade", r, p) for p in parties)]
        return out
    if x["outcome"] == W_DESTROY and obj[0] == T_ARTIFACT:
        k = cast_out(w, obj[1])
        return [(T_CIV, k)] if k else []
    if x["outcome"] == W_DESTROY and obj[0] == T_MONSTER:
        m = obj[1]
        founded = w.naming(("order_founded",), "monster", m)
        out = [(T_FACTION, o) for o in sorted({w.first(e, "order") for e in founded}) if o and not_ended(w, o)]
        last = {}
        for e in w.naming(("monster_driven_off", "hero_rose"), "monster", m) + founded:
            r = w.first(e, "civilization")
            if r and live(w, r):
                last[r] = max(last.get(r, 0), e)
        return out + [(T_CIV, r) for r in sorted(last, key=lambda r: (-last[r], r))]
    return []


def compose_advocates(w, M):
    """09e 10.3 and 7.2 step 10 (r3): for each ending of side 0 with outcome reconcile or destroy that no actor
    favours, the first candidate that qualifies takes its want and object; a non-actor joins with role 5."""
    ctx = M.ctx
    voices = {(T_FIGURE, sd["voice"]) for sd in M.sides if sd["voice"]}
    taken = set()
    M.no_advocate = []
    for j, x in enumerate(M.endings):
        if x["side"] or x["outcome"] not in (W_RECONCILE, W_DESTROY):
            continue
        if any(a["ending"] == j + 1 for a in M.actors):
            continue
        got = False
        for p in advocate_candidates(w, M, x, ctx["parties"]):
            if p in taken or p in ctx["lead_side"] or p in voices:
                continue
            a = next((b for b in M.actors if (b["type"], b["ref"]) == p), None)
            if a is None:
                tmp = dict(role=WITNESS, type=p[0], ref=p[1])
                st = actor_stance(w, M, tmp, ctx["targets"], ctx["voice_of"], ctx["colead_of"])
                side, route, bar = place_on_route(w, M, p, st[0], (st[1], st[2]), M.side_of)
                tmp.update(stance=st[0], tt=st[1], toward=st[2])
                wn = want_of(w, M, tmp, ctx)
                if side or (wn[0] and wn != (x["outcome"], x["ot"], x["o"])):   # reading T-36 (spec fault F-12)
                    continue
                if not add_actor(w, M, WITNESS, *p):
                    continue
                a = M.actors[-1]
                a.update(stance=st[0], tt=st[1], toward=st[2], side=0, route=route, bar=bar, adv=1)
                M.side_of[p] = 0
            elif a["side"] or a["want"]:
                continue
            a["want"], a["wt"], a["wr"], a["ending"] = x["outcome"], x["ot"], x["o"], j + 1
            a["advocate"] = j + 1
            taken.add(p)
            got = True
            break
        if not got:
            M.no_advocate.append(j + 1)


def holder_of(w, obj):
    """09e 10.2 H(obj): the present holder of an object as (type, id); (0, 0) none."""
    t, i = obj
    if t == T_ARTIFACT:
        h = open_holding(w, i)
        return (h["holder_type"], h["holder"]) if h and h["state"] in (1, 2, 3) and h["holder"] else (0, 0)
    if t == T_SITE:
        row = site_row(w, i)
        if row is None:
            return 0, 0
        m = row.get("monster", 0)
        if m and living(w, m):
            return T_MONSTER, m
        u = row["settlement"]
        return (T_CIV, w.towns[u]["owner_civ"]) if u and stands(w, u) and w.towns[u]["owner_civ"] else (0, 0)
    if t == T_TOWN:
        return (T_CIV, w.towns[i]["owner_civ"]) if stands(w, i) and w.towns[i]["owner_civ"] else (0, 0)
    if t == T_REGION:
        ctl = open_control(w, i)
        return (T_CIV, ctl) if ctl else (0, 0)
    return 0, 0


def ending_row(w, M, outcome, obj, lead, side):
    """09e 10.2 "What it would change": one ending. lead None and side 0 for an extra ending."""
    state = M.c["state"]
    gainer = lead or (0, 0)
    opp = (0, 0)
    if side:
        o = first_opposed(M, side)
        opp = M.sides[o - 1]["lead"] if o else (0, 0)
    loser, seal = (0, 0), 0
    if outcome == W_DESTROY:
        loser, seal = obj, 2 if state == CONTAINED else 0
    elif outcome == W_KEEP_SEALED:
        seal = 1
    elif outcome == W_REOPEN:
        seal = 2
    elif outcome in (W_RECOVER, W_POSSESS):
        H = holder_of(w, obj)
        loser = H if H[1] and H != lead else opp
    elif outcome == W_RESTORE:
        loser = opp
    elif outcome == W_KEEP:
        loser, seal = opp, 1 if state == CONTAINED else 0
    elif outcome in (W_THROW_OFF, W_EXPOSE):
        loser, seal = obj, 2 if outcome == W_EXPOSE else 0
    elif outcome == W_KEEP_HIDDEN:
        seal = 1
    elif outcome == W_RECONCILE:
        gainer = (0, 0)
    elif outcome == W_UNLEASH:
        seal = 2
        if opp[1]:
            loser = opp
        else:
            lv = [v for v in sorted(M.dark["V"]) if live(w, v)] if M.dark else []
            loser = (T_CIV, lv[0]) if lv else (0, 0)
    return dict(outcome=outcome, ot=obj[0], o=obj[1], gt=gainer[0], g=gainer[1], lt=loser[0], l=loser[1], seal=seal, side=side)


def compose_endings(w, tun, M):
    """09e 10.2: an ending per side (the fallback side adds none of its own: reading T-14), then the kind's extras."""
    E = M.endings
    for k, sd in enumerate(M.sides):
        if sd["rule"] == 10:
            continue
        E.append(ending_row(w, M, sd["want"], (sd["wt"], sd["wr"]), sd["lead"], k + 1))
        sd["ending"] = len(E)
    for star, out, obj in extra_endings(M):
        dup3 = any((x["outcome"], x["ot"], x["o"], x["gt"], x["g"]) == (out, obj[0], obj[1], 0, 0) for x in E)
        if star:
            ok = len(E) < tun["endings_max"] and not any((x["outcome"], x["ot"], x["o"]) == (out, obj[0], obj[1]) for x in E)
        else:
            ok = len(E) < 2 and not dup3
        if ok:
            E.append(ending_row(w, M, out, obj, None, 0))
    for sd in M.sides:
        if sd["rule"] == 10:
            sd["ending"] = next((j + 1 for j, x in enumerate(E) if (x["outcome"], x["ot"], x["o"]) == (sd["want"], sd["wt"], sd["wr"])), 0)


def side_realm(w, sd):
    """09e 12.5: the realm c of a side: the opener realm; for an order S(o) when live, else its civ when live; for a
    figure its civ when live; for a cult none."""
    t, i = sd["ot"], sd["oref"]
    if t == T_CIV:
        return i
    if t == T_FACTION and w.factions[i]["kind"] == 3:
        s = serves(w, i)
        return s if live(w, s) else w.factions[i]["civ"] if live(w, w.factions[i]["civ"]) else 0
    if t == T_FIGURE:
        return w.figures[i]["civ"] if live(w, w.figures[i]["civ"]) else 0
    return 0


def compose_services(w, M):
    """09e 11.2: the service a side would value, the first row of the table that holds."""
    linked = {h for h, _t in M.hooks}
    actors = M.actor_set()
    subject = (M.c["st"], M.c["sid"])
    for sd in M.sides:
        t, i = sd["ot"], sd["oref"]
        if not t:
            continue
        cult = t == T_FACTION and w.factions[i]["kind"] == 1

        def of_opener(h):
            g = (h["giver_type"], h["giver_id"])
            if g == (t, i) or (sd["voice"] and g == (T_FIGURE, sd["voice"])):
                return True
            if t == T_CIV:
                if g[0] == T_TOWN and stands(w, g[1]) and w.towns[g[1]]["owner_civ"] == i:
                    return True
                if g[0] == T_FACTION and g[1] in w.factions and w.factions[g[1]]["kind"] == 3 and serves(w, g[1]) == i:
                    return True
            return False
        own = [h["id"] for h in w.hooks if of_opener(h)]
        free = [h for h in own if h not in linked]
        got = None
        if free:
            got = (1, 0, 0, min(free))
        if got is None and t == T_CIV:
            foes = sorted(r["a_id"] if r["b_id"] == i else r["b_id"] for r in w.in_force("war")
                          if r["a_type"] == 3 and r["b_type"] == 3 and i in (r["a_id"], r["b_id"]))
            foes = [f for f in foes if f != i and live(w, f)]
            if foes:
                got = (2, T_CIV, foes[0], 0)
            else:
                en = sorted({r["a_id"] if r["b_id"] == i else r["b_id"] for r in w.in_force("enmity")
                             if r["a_type"] == 3 and r["b_type"] == 3 and i in (r["a_id"], r["b_id"])} - {i})
                if en:
                    got = (2, T_CIV, min(en, key=lambda f: (-wars(w, i, f), f)), 0)
            if got is None:
                ev = [e for e in w.of_kind("monster_raid", "settlement_overrun", "settlement_fled")
                      if w.first(e, "civilization") == i and living(w, w.first(e, "monster")) and
                      (T_MONSTER, w.first(e, "monster")) not in actors]
                if ev:
                    got = (3, T_MONSTER, w.first(ev[-1], "monster"), 0)
            if got is None:
                for a in sorted(w.artifacts):
                    h = open_holding(w, a)
                    if w.artifacts[a]["civ"] == i and (T_ARTIFACT, a) != subject and h is not None and \
                            not (h["state"] == 1 and h["holder"] == i):
                        got = (4, T_ARTIFACT, a, 0)
                        break
            if got is None:
                ts = [u for u in sorted(w.towns) if stands(w, u) and w.towns[u]["founder_civ"] == i and
                      w.towns[u]["owner_civ"] != i and live(w, w.towns[u]["owner_civ"])]
                if ts:
                    got = (5, T_TOWN, min(ts, key=lambda u: (-w.towns[u]["population"], u)), 0)
        if got is None and cult:
            got = (6, T_GOD, w.factions[i]["god"], 0)
        if got is None and own:
            got = (7, 0, 0, min(own))
        if got:
            sd["service"], sd["st"], sd["sr"], sd["hook"] = got


def rumour_place(M, u):
    """09e 12.5 `place`: the smallest seq of a place of form 2 with that settlement, else of form 1 whose site's
    settlement is it; 0 none."""
    for form in (2, 1):
        for k, p in enumerate(M.places):
            if p["form"] == form and p["settlement"] == u:
                return k + 1
    return 0


def compose_rumours(w, tun, M):
    """09e 12.5: where the matter and each of its sides are heard of."""
    heart = c_heart = M.c["heart"]
    HE = heart_entity(heart)
    appr = next((p["settlement"] for p in M.places if p["role"] == P_APPROACH), 0)
    rows = []
    if appr and stands(w, appr):
        rows.append(dict(side=0, source=3, town=appr, pt=HE[0], pr=HE[1]))
    for k, sd in enumerate(M.sides):
        if not sd["ot"]:
            continue
        got = []

        def add(src, u, point):
            if u and stands(w, u) and len(got) < tun["rumours_per_side"] and all(g["town"] != u for g in got):
                got.append(dict(side=k + 1, source=src, town=u, pt=point[0], pr=point[1]))
        if sd["place"]:
            cp = M.places[sd["place"] - 1]
            u = cp["settlement"]
            add(1, u if u and stands(w, u) else nearest_town(w, (cp["x"], cp["y"]), 0), (sd["ot"], sd["oref"]))
        if sd["ot"] == T_FACTION and w.factions[sd["oref"]]["kind"] == 1:
            towns = sorted({r["b_id"] for r in w.in_force("hidden_in") if r["a_type"] == 7 and r["a_id"] == sd["oref"] and
                            r["b_type"] == 4 and stands(w, r["b_id"])})
        else:
            cr = side_realm(w, sd)
            towns = [u for u in sorted(w.towns) if stands(w, u) and w.towns[u]["owner_civ"] == cr] if cr else []
        if towns:
            add(2, min(towns, key=lambda u: (d2((w.towns[u]["x"], w.towns[u]["y"]), (c_heart["x"], c_heart["y"])), u)),
                (sd["wt"], sd["wr"]))
        if not got and appr:
            add(3, appr, (sd["ot"], sd["oref"]))
        rows += got
    for r in rows:
        r["place"] = rumour_place(M, r["town"])
    M.rumours = rows


def matter_links(w, A, B, a, b):
    """09e 12.4: the rows of `matter_link` for matters a < b."""
    rows = set()
    subj = lambda M: (M.c["st"], M.c["sid"])   # noqa: E731
    ea, eb = A.actor_set() | {subj(A)}, B.actor_set() | {subj(B)}
    for e in ea & eb:
        rows.add((a, b, 1) + e)
    pl = lambda M: {(T_SITE, p["site"]) if p["site"] else (T_TOWN, p["settlement"]) for p in M.places if p["site"] or p["settlement"]}   # noqa: E731
    for e in pl(A) & pl(B):
        rows.add((a, b, 2) + e)
    own = lambda M: ({subj(M)} if M.c["st"] == T_ARTIFACT else set()) | {(T_ARTIFACT, k["ref"]) for k in M.keys if k["type"] == T_ARTIFACT}   # noqa: E731
    oth = lambda M: own(M) | {(T_ARTIFACT, x["toward"]) for x in M.actors if x["tt"] == T_ARTIFACT}   # noqa: E731
    for e in (own(A) & oth(B)) | (own(B) & oth(A)):
        if (a, b, 1) + e not in rows:
            rows.add((a, b, 3) + e)
    for h in {h for h, _t in A.hooks} & {h for h, _t in B.hooks}:
        rows.add((a, b, 4, 0, h))
    X = set(A.c["X"]) | set(B.c["X"])
    for P, Q in ((A, B), (B, A)):
        for sd in P.sides:
            for td in Q.sides:
                if sd["lead"] != td["lead"] and any(pair_test(w, n, sd["lead"], td["lead"], X) for n in range(1, 6)):
                    rows.add((a, b, 5) + sd["lead"])
    return sorted(rows)


def compose(w, tun, data, cand, rank):
    """The whole composition of one candidate, in the order of 09e 3."""
    M = Matter(cand)
    M.tun = tun
    compose_core(w, tun, M)              # 7.2 steps 1 to 3
    plan_sides(w, tun, M)                # 9: leads and wants (the dark lead before the lines), the merge of 9.2.2
    plan_voices(w, M)                    # 11.1, 11.1.1: voices and openers (they read the sides and history only)
    compose_endings(w, tun, M)           # 10.2 (reads the sides only)
    compose_rest(w, tun, M)              # 7.2 steps 4 to 7
    compose_places(w, tun, M)            # 09b 9 and the courts of 12.1
    compose_events(w, tun, M)
    M.chronicle = record_of(w, M)
    if rank == 1:
        compose_keys_and_great(w, tun, M)
    if M.chronicle:
        got = item_location(w, T_CHRONICLE, M.chronicle)
        if got:
            add_place(w, M, P_RECORD, got[0])
    if rank == 1:                        # 7.2 step 8: keepers
        n = 0
        for key in M.keys:
            if n < tun["keepers_max"] and key["holder"] and live(w, key["holder"]) and \
                    add_actor(w, M, KEEPER, T_CIV, key["holder"]):
                n += 1
    add_voice_actors(w, M)               # 7.2 step 9
    compose_stances(w, M)                # 8, 9.5, 9.5.1, 10.1
    compose_advocates(w, M)              # 10.3, 7.2 step 10
    M.hooks = [(h["id"], t) for h in w.hooks for t in [hook_tie(w, M, h)] if t]   # 12.3
    compose_services(w, M)               # 11.2
    compose_rumours(w, tun, M)           # 12.5
    compose_title(w, tun, data, M)       # 13
    M.two_sided = 1 if is_two_sided(M) else 0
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
    compose_stances(w, M)                # section 3 (I-8): after a widening stances, sides, wants and advocates again
    compose_advocates(w, M)


class Result:
    def __init__(self):
        self.matters = []        # Matter, rank order
        self.floor = 0
        self.candidates = 0
        self.skipped = 0
        self.margin = 0
        self.dungeons = []       # (structure, matter, tie)
        self.cands = []          # the candidates of 7.1 step 1
        self.links = []          # 09e 12.4: (a, b, tie, type, ref)
        self.side_pass = 0       # 09e 6.2


def choose(w, tun, data, pool):
    """09e 6.2 on a pool in its order: P = the candidates that pass the floor test; p0 the first of P; p0 when it is
    two-sided; else the first two-sided candidate of P after p0 with S >= S(p0) - sides_margin (side_pass 1); else
    p0. Returns (Matter or None, side_pass). A candidate is composed only when the rule can still take it."""
    p0 = None
    for c in pool:
        if p0 is not None and c["S"] < p0.c["S"] - tun["sides_margin"]:
            continue
        M = compose(w, tun, data, c, 1)
        if not M.rich():
            continue
        if p0 is None:
            if M.two_sided:
                return M, 0
            p0 = M
        elif M.two_sided:
            return M, 1
    return p0, 0


def step2_order(w, cands):
    """09e 6.3: on ladder step 2 the candidates whose X holds events of two distinct years come first."""
    return sorted(cands, key=lambda c: (0 if len({w.events[e]["year"] for e in c.get("X0", c["X"])}) >= 2 else 1,) +
                  order_key(c))   # reading T-30: the order of candidates reads the X of 09b 5 alone, as the score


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
        # L-B3 with 09e 6.2: the floor test first, then the preference for two sides; when no eligible candidate
        # passes the floor test, the first is taken and widened (matter.widened 1, matter.floor 0).
        great, res.side_pass = choose(w, tun, data, eligible)
        if great is None:
            great = compose(w, tun, data, eligible[0], 1)
            widen(w, tun, great)
    else:
        great, res.side_pass = choose(w, tun, data, cands)
        res.floor = 1
        if great is None:
            relaxed, _sk = candidates(w, tun, data, relaxed=True)
            great, res.side_pass = choose(w, tun, data, step2_order(w, relaxed))
            res.floor = 2
        if great is None:
            great, res.side_pass = choose(w, tun, data, finish(w, tun, data, k12(w))[0])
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
    for i, A in enumerate(res.matters):                                  # 09e 12.4
        for j in range(i + 1, len(res.matters)):
            res.links += matter_links(w, A, res.matters[j], i + 1, j + 1)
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
            t["matter_actor"].append((mid, s + 1, a["role"], a["type"], a["ref"], a["event"], a["side"], a["stance"], a["tt"],
                                      a["toward"], a["want"], a["wt"], a["wr"], a["ending"]))
        for e, role in M.events:
            t["matter_event"].append((mid, e, role))
        for s, key in enumerate(M.keys):
            t["matter_key"].append((mid, s + 1, key["type"], key["ref"], key["cls"], key["place"], key["holder"], key["reason"],
                                    key["rt"], key["rr"]))
        for h, tie in M.hooks:
            t["matter_hook"].append((mid, h, tie))
        for s, sd in enumerate(M.sides):
            t["matter_side"].append((mid, s + 1, sd["rule"], M.seq_of(sd["lead"]), sd["want"], sd["wt"], sd["wr"], sd["ending"],
                                     M.seq_of((T_FIGURE, sd["voice"])) if sd["voice"] else 0, sd["ot"], sd["oref"],
                                     sd["service"], sd["st"], sd["sr"], sd["hook"], sd["place"]))
        for s, x in enumerate(M.endings):
            t["matter_ending"].append((mid, s + 1, x["outcome"], x["ot"], x["o"], x["gt"], x["g"], x["lt"], x["l"], x["seal"],
                                       x["side"]))
        for s, r in enumerate(M.rumours):
            t["matter_rumour"].append((mid, s + 1, r["side"], r["source"], r["town"], r["pt"], r["pr"], r["place"]))
    t["matter_link"] = list(res.links)
    t["matter_dungeon"] = list(res.dungeons)
    return t


def counts_of(res):
    g = res.matters[0] if res.matters else None
    return dict(candidates=res.candidates, floor=res.floor, great_free=sum(1 for d in res.dungeons if d[1] == 0),
                great_keyless=g.great_keyless if g else 0, great_tied=sum(1 for d in res.dungeons if d[1] == 1),
                hooks=len(g.hooks) if g else 0, keys_short=g.keys_short if g else 0, kind=g.c["kind"] if g else 0,
                lesser=max(0, len(res.matters) - 1), margin=res.margin, score=g.c["S"] if g else 0, skipped=res.skipped,
                thin=0 if g is None or g.rich() else 1, title_fallback=sum(M.title_fallback for M in res.matters),
                widened=g.widened if g else 0,
                # 09e 15.3: ten counts of matter 1
                dark=1 if g and any(sd["rule"] == 11 for sd in g.sides) else 0, endings=len(g.endings) if g else 0,
                links=sum(1 for r in res.links if r[0] == 1), rumour_towns=len({r["town"] for r in g.rumours}) if g else 0,
                rumours=len(g.rumours) if g else 0, side_pass=res.side_pass, sideless=g.sideless if g else 0,
                sides=len(g.sides) if g else 0, two_sided=g.two_sided if g else 0,
                voices=sum(1 for sd in g.sides if sd["voice"]) if g else 0)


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
        if KIND_NUM[key] in FLOOR_KINDS and d["enabled"] == 0:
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
    sides = [r for r in tables["matter_side"] if r[0] == 1]
    endings = [r for r in tables["matter_ending"] if r[0] == 1]
    rumours = [r for r in tables["matter_rumour"] if r[0] == 1]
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
        "places_by_role = " + slash(sum(1 for r in places if r[2] == k) for k in range(1, 9)),
        "actors = %d" % len(actors),
        "actors_by_role = " + slash(sum(1 for r in actors if r[2] == k) for k in range(1, 15)),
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
        # 09e 18: world report v23
        "sides = " + g("sides"),
        "sides_by_rule = " + slash(sum(1 for r in sides if r[2] == k) for k in range(1, 12)),
        "two_sided = " + g("two_sided"),
        "side_pass = " + g("side_pass"),
        "dark = " + g("dark"),
        "endings = " + g("endings"),
        "endings_by_outcome = " + slash(sum(1 for r in endings if r[2] == k) for k in range(1, 13)),
        "voices = " + g("voices"),
        "openers = " + slash(sum(1 for r in sides if r[9] == k) for k in (3, 7, 6, 0)),
        "services = " + slash(sum(1 for r in sides if r[11] == k) for k in range(0, 8)),
        "stances = " + slash(sum(1 for r in actors if r[7] == k) for k in range(0, 11)),
        "uncommitted = %d" % sum(1 for r in actors if r[6] == 0 and r[3] in (T_CIV, T_FACTION)),
        "keys_by_reason = " + slash(sum(1 for r in keys if r[7] == k) for k in range(1, 9)),
        "links = " + g("links"),
        "lesser_full = %d" % sum(1 for m in tables["matter"][1:] if sum(1 for r in tables["matter_event"] if r[0] == m[0]) >= 3),
        "rumours = " + g("rumours"),
        "rumour_towns = " + g("rumour_towns"),
        "rumours_by_source = " + slash(sum(1 for r in rumours if r[3] == k) for k in range(1, 4)),
    ]]


def dossier_skeleton(tables, w=None):
    """17 `report --matter` without the texts the reference cannot render (T-21): per matter the heading, the line of
    label, state and score, and each block's header with its number of rows."""
    data = data_from_rows(tables["matter_kind"])
    out = []
    for m in tables["matter"]:
        mid = m[0]
        out.append(("great matter: %s" % m[7]) if mid == 1 else ("lesser matter %d: %s" % (mid, m[7])))
        state = STATE_WORDS[m[2]]
        if w is not None and m[1] in (1, 5) and m[2] == AT_LARGE and m[5] == T_MONSTER and \
                w.monsters.get(m[6], {}).get("status", 1) == 2:
            state = "asleep"   # 18.1 W5 (r3): a sleeping monster of K1 or K5 is not printed as at large
        out.append("%s; %s; score %d%s" % (data[m[1]]["label"], state, m[4], "; floor %d" % m[3] if m[3] else ""))
        # 09e 18: `sides:` and `rumours:` after the label line, `endings:` after `events:`, `crosses:` after `hooks:`
        # for matter 1 (reading T-25: every block header is printed, also with no row)
        out.append("sides: %d" % sum(1 for r in tables["matter_side"] if r[0] == mid))
        out.append("rumours: %d" % sum(1 for r in tables["matter_rumour"] if r[0] == mid))
        out.append("actors: %d" % sum(1 for r in tables["matter_actor"] if r[0] == mid))
        out.append("places: %d" % sum(1 for r in tables["matter_place"] if r[0] == mid))
        out.append("events: %d" % sum(1 for r in tables["matter_event"] if r[0] == mid))
        out.append("endings: %d" % sum(1 for r in tables["matter_ending"] if r[0] == mid))
        if mid == 1:
            out.append("keys: %d" % len(tables["matter_key"]))
            out.append("great dungeons: %d" % len(tables["matter_dungeon"]))
        out.append("hooks: %d" % sum(1 for r in tables["matter_hook"] if r[0] == mid))
        if mid == 1:
            out.append("crosses: %d" % sum(1 for r in tables["matter_link"] if r[0] == 1))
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
        if line.endswith(":") and line[:-1] in ("actors", "places", "events", "keys", "great dungeons", "hooks", "sides",
                                                 "rumours", "endings", "crosses"):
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

def resolves(w, t, i):
    """A (type, id) pair names a row of its type (the type codes of P6-07 5.1 and 24)."""
    if t == T_SITE:
        return site_row(w, i) is not None
    if t == T_CHRONICLE:
        return any(k["id"] == i for k in w.chronicles)
    if t == T_PRIZE:
        return any(k["id"] == i for k in w.prizes)
    if t == T_COPY:
        return any(k["id"] == i for k in w.copies)
    return bool(exists(w, t, i))


def canonical(v):
    return isinstance(v, str) and re.fullmatch(r"0|-?[1-9][0-9]*", v) is not None


def reader_problem(w):
    """09b 15 with 09e 16: the first error of MatterIndex::load on world w (w.stored holds the twelve tables), or ''.
    Order: GM0 to GM4, GM9, GM10, GM5 to GM8."""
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
        if m[0] != i + 1 or not (1 <= m[1] <= KIND_COUNT) or not (1 <= m[2] <= 3) or not (0 <= m[3] <= 4) or (i and m[3]) or \
                m[5] not in SUBJECT_TYPES:
            return "matter: m%d is out of place" % m[0]
    ids = {m[0] for m in ms}
    codes = {"matter_place": lambda r: 1 <= r[2] <= 8 and 1 <= r[3] <= 4,
             "matter_actor": lambda r: 1 <= r[2] <= 14 and r[3] in ACTOR_TYPES and r[6] >= 0 and 0 <= r[7] <= 10 and
             0 <= r[10] <= 12 and r[13] >= 0,
             "matter_key": lambda r: r[2] in KEY_TYPES and 1 <= r[4] <= 3 and r[0] == 1 and 1 <= r[7] <= 8,
             "matter_side": lambda r: 1 <= r[2] <= 11 and 1 <= r[4] <= 12 and r[4] != 11 and r[9] in (0, 3, 6, 7) and
             0 <= r[11] <= 7 and r[3] >= 1 and r[7] >= 1 and r[8] >= 0 and r[14] >= 0 and r[15] >= 0,
             "matter_ending": lambda r: 1 <= r[2] <= 12 and 0 <= r[9] <= 2 and r[10] >= 0,
             "matter_rumour": lambda r: r[2] >= 0 and 1 <= r[3] <= 3 and r[5] in POINT_TYPES and r[7] >= 0}
    for t in ("matter_place", "matter_actor", "matter_key", "matter_side", "matter_ending", "matter_rumour"):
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
    prev = None
    for r in st["matter_link"]:
        if (prev is not None and tuple(r) <= prev) or not (1 <= r[2] <= 5) or ((r[3] == 0) != (r[2] == 4)):
            return "matter_link: m%d is out of place" % r[0]
        prev = tuple(r)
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
    count = lambda t, mid: sum(1 for q in st[t] if q[0] == mid)   # noqa: E731
    for r in st["matter_actor"]:
        if not exists(w, r[3], r[4]):
            return "matter_actor: m%d names a missing ref" % r[0]
        if r[5] not in w.events:
            return "matter_actor: m%d names a missing event" % r[0]
        if r[6] > count("matter_side", r[0]):
            return "matter_actor: m%d names a missing side" % r[0]
        if (r[8] or r[9]) and not resolves(w, r[8], r[9]):
            return "matter_actor: m%d names a missing toward" % r[0]
        if (r[11] or r[12]) and not resolves(w, r[11], r[12]):
            return "matter_actor: m%d names a missing want_ref" % r[0]
        if r[13] > count("matter_ending", r[0]):
            return "matter_actor: m%d names a missing ending" % r[0]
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
        if (r[8] or r[9]) and not resolves(w, r[8], r[9]):
            return "matter_key: m%d names a missing reason_ref" % r[0]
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
    for r in st["matter_side"]:
        mid = r[0]
        for col, v, n, zero in (("lead", r[3], count("matter_actor", mid), False), ("ending", r[7], count("matter_ending", mid), False),
                                ("voice", r[8], count("matter_actor", mid), True), ("place", r[15], nplaces.get(mid, 0), True)):
            if v > n or (v == 0 and not zero):
                return "matter_side: m%d names a missing %s" % (mid, col)
        if not resolves(w, r[5], r[6]):
            return "matter_side: m%d names a missing want_ref" % mid
        if (r[9] or r[10]) and not resolves(w, r[9], r[10]):
            return "matter_side: m%d names a missing open_ref" % mid
        if (r[12] or r[13]) and not resolves(w, r[12], r[13]):
            return "matter_side: m%d names a missing service_ref" % mid
        if r[14] and r[14] not in hook_ids:
            return "matter_side: m%d names a missing service_hook" % mid
    for r in st["matter_ending"]:
        for col, t, i in (("object", r[3], r[4]), ("gainer", r[5], r[6]), ("loser", r[7], r[8])):
            if (t or i or col == "object") and not resolves(w, t, i):
                return "matter_ending: m%d names a missing %s" % (r[0], col)
        if r[10] > count("matter_side", r[0]):
            return "matter_ending: m%d names a missing side" % r[0]
    for r in st["matter_link"]:
        if not (r[4] in hook_ids if r[2] == 4 else resolves(w, r[3], r[4])):
            return "matter_link: m%d names a missing ref" % r[0]
    for r in st["matter_rumour"]:
        if r[2] > count("matter_side", r[0]):
            return "matter_rumour: m%d names a missing side" % r[0]
        if r[4] not in w.towns:
            return "matter_rumour: m%d names a missing settlement" % r[0]
        if not resolves(w, r[5], r[6]):
            return "matter_rumour: m%d names a missing point_ref" % r[0]
        if r[7] > nplaces.get(r[0], 0):
            return "matter_rumour: m%d names a missing place" % r[0]
    # GM9 (09e 16): the clauses in the order of the spec's sentence, each over all rows (reading T-22)
    of = lambda t, mid: [q for q in st[t] if q[0] == mid]   # noqa: E731
    for m in ms:
        if count("matter_ending", m[0]) < 2:
            return "matter_ending: m%d breaks the sides" % m[0]
    for r in st["matter_side"]:
        e = of("matter_ending", r[0])[r[7] - 1]
        ok = e[10] == r[1] or (0 < e[10] < r[1] and (e[2], e[3], e[4]) == (r[4], r[5], r[6]))
        if r[2] == 10:   # the fallback side adds no ending of its own (10.2; reading T-14): an extra with its want
            ok = e[10] == 0 and (e[2], e[3], e[4]) == (r[4], r[5], r[6])
        if not ok:
            return "matter_side: m%d breaks the sides" % r[0]
    for m in ms:
        places = of("matter_place", m[0])
        hp = places[0]
        HE = heart_entity(dict(form=hp[3], site=hp[4], settlement=hp[5], region=hp[6]))
        okset = {(m[5], m[6]), HE} | {(a[3], a[4]) for a in of("matter_actor", m[0])} | {(k[2], k[3]) for k in of("matter_key", m[0])}
        for a in of("matter_actor", m[0]):
            if (a[7] or a[8] or a[9]) and (a[8], a[9]) not in okset:
                return "matter_actor: m%d breaks the sides" % m[0]
    for a in st["matter_actor"]:
        if a[2] == VOICE and (a[3] != T_FIGURE or not alive(w, a[4]) or
                              sum(1 for q in of("matter_side", a[0]) if q[8] == a[1]) != 1):
            return "matter_actor: m%d breaks the sides" % a[0]
    for m in ms:
        leads = [q[3] for q in of("matter_side", m[0])]
        if len(set(leads)) != len(leads):
            return "matter_side: m%d breaks the sides" % m[0]
    for r in st["matter_link"]:
        if r[0] not in ids or r[1] not in ids or not r[0] < r[1]:
            return "matter_link: m%d breaks the sides" % r[0]
    res = None   # the recomputation of GM6; the loser clause runs it early only for an actor a co-lead's place could excuse
    for a in st["matter_actor"]:   # r3: no actor of a side, but its lead, its co-leads (L-E46) and its voice, is the loser
        if a[6]:                   # of that side's ending
            q = of("matter_side", a[0])[a[6] - 1]
            e = of("matter_ending", a[0])[q[7] - 1]
            if a[1] not in (q[3], q[8]) and e[8] and (e[7], e[8]) == (a[3], a[4]):
                if res is None:
                    res = derive(w, tun, data)
                M = res.matters[a[0] - 1] if a[0] <= len(res.matters) else None
                sd = M.sides[a[6] - 1] if M is not None and a[6] <= len(M.sides) else None
                if sd is None or a[1] not in [M.seq_of(c) for c in sd["co"]]:
                    return "matter_actor: m%d breaks the sides" % a[0]
    # GM10 (09e 16): the rumours, then the dark side
    per = int(w.meta["matter.rumours_per_side"])
    for m in ms:
        mid = m[0]
        places, sides, seen, n = of("matter_place", mid), of("matter_side", mid), set(), {}
        hp = places[0]
        HE = heart_entity(dict(form=hp[3], site=hp[4], settlement=hp[5], region=hp[6]))
        for r in of("matter_rumour", mid):
            sd = sides[r[2] - 1] if r[2] else None
            bad = not stands(w, r[4]) or (r[2], r[4]) in seen or (r[2] == 0 and r[3] != 3)
            seen.add((r[2], r[4]))
            n[r[2]] = n.get(r[2], 0) + 1
            if sd is not None:
                bad = bad or n[r[2]] > per or sd[9] == 0
                bad = bad or (r[5], r[6]) != ((sd[5], sd[6]) if r[3] == 2 else (sd[9], sd[10]))
            else:
                bad = bad or (r[5], r[6]) != HE
            if r[7]:
                p = places[r[7] - 1]
                bad = bad or p[5] != r[4] or p[3] not in (1, 2)
            if bad:
                return "matter_rumour: m%d breaks the rumours" % mid
    for m in ms:
        mid = m[0]
        sides, actors = of("matter_side", mid), of("matter_actor", mid)
        dark = [q for q in sides if q[2] == 11]
        bad = len(dark) > 1 or (dark and m[1] not in (1, 2, 3, 5))
        for q in dark:
            t, i = actors[q[3] - 1][3], actors[q[3] - 1][4]
            cult = t == T_FACTION and w.factions[i]["kind"] == 1 and evil_god(w, w.factions[i]["god"])
            bad = bad or not (cult or (t == T_CIV and evil_realm(w, i)))
        bad = bad or any(q[4] == W_UNLEASH and q[2] != 11 for q in sides)
        dseq = dark[0][1] if dark else -1
        bad = bad or any(a[10] == W_UNLEASH and a[6] != dseq for a in actors)
        bad = bad or any(e[2] == W_UNLEASH and (e[10] != dseq or e[9] != 2) for e in of("matter_ending", mid))
        if bad:
            return "matter_side: m%d breaks the dark side" % mid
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
    if res is None:
        res = derive(w, tun, data)
    if ms and (not res.matters or res.floor != ms[0][3]):
        return "matter: m1 has floor %d" % ms[0][3]
    for m in ms[1:]:
        if m[1] in FLOOR_KINDS:
            return "matter: m%d has floor %d" % (m[0], m[3])
    # GM7
    want = tables_of(w, res, data)
    for t in TABLES[1:]:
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

def invariants(w, tun, data, tables, meta, cands=None, adv=0):
    """`adv` is the number of rows of matter 1 that step 10 added (they do not count toward the floor, 6.2)."""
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
        # 09e invariant 12 (replaces 4): with side_pass 0 the great matter is p0; with 1 it is two-sided, p0 is not, its
        # score is within sides_margin of p0's and no two-sided candidate of P between p0 and it meets that bound;
        # widened: the first eligible candidate, and none passes the floor test.
        me = (-m1[4], m1[1], m1[5], m1[6])
        if not any(order_key(c) == me for c in elig):
            bad("12: the great matter is not an eligible candidate")
        else:
            comp = [compose(w, tun, data, c, 1) for c in elig]
            Pset = [M for M in comp if M.rich()]
            if meta["matter.widened"] == "1":
                if Pset or order_key(elig[0]) != me:
                    bad("12: widened although a candidate passes the floor test, or not the first eligible candidate")
            elif not Pset:
                bad("12: no eligible candidate passes the floor test and the matter is not widened")
            else:
                p0 = Pset[0]
                mine = next((M for M in Pset if order_key(M.c) == me), None)
                if mine is None:
                    bad("12: the great matter fails the floor test")
                elif meta["matter.side_pass"] == "0":
                    if mine is not p0:
                        bad("12: side_pass 0 and the great matter is not p0")
                    later = [M for M in Pset[1:] if M.two_sided and M.c["S"] >= p0.c["S"] - tun["sides_margin"]]
                    if not p0.two_sided and later:
                        bad("12: p0 is one-sided and a two-sided candidate within the margin was passed over")
                else:
                    between = Pset[1:Pset.index(mine)]
                    if p0.two_sided or not mine.two_sided or mine.c["S"] < p0.c["S"] - tun["sides_margin"] or \
                            any(M.two_sided and M.c["S"] >= p0.c["S"] - tun["sides_margin"] for M in between):
                        bad("12: side_pass 1 does not fit the candidates")
    if len(ms) - 1 > tun["lesser_max"]:
        bad("5: more lesser matters than lesser_max")
    kinds = [m[1] for m in ms]
    if len(set(kinds)) != len(kinds) or any(k in FLOOR_KINDS for k in kinds[1:]):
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
    p, r, a, k, e = (len(of("matter_place", 1)), len({q[6] for q in of("matter_place", 1)}),
                     sum(1 for q in of("matter_actor", 1) if q[2] != VOICE) - adv, len(keys), len(of("matter_event", 1)))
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
    out += invariants_09e(w, tun, tables, meta)
    return out


def invariants_09e(w, tun, tables, meta):
    """09e 20, invariants 13 to 22, by a scan of the stored rows that does not call the rules that built them (the
    exact rows of 9.6, 12.4 and 12.5 are GM7's recomputation; here: what the rows must satisfy)."""
    out = []
    bad = out.append
    of = lambda t, mid: [r for r in tables[t] if r[0] == mid]   # noqa: E731
    for m in tables["matter"]:
        mid, kind, state = m[0], m[1], m[2]
        actors, sides, endings, rumours, places = (of("matter_actor", mid), of("matter_side", mid), of("matter_ending", mid),
                                                   of("matter_rumour", mid), of("matter_place", mid))
        ent = lambda seq: (actors[seq - 1][3], actors[seq - 1][4])   # noqa: E731
        hp = places[0]
        HE = heart_entity(dict(form=hp[3], site=hp[4], settlement=hp[5], region=hp[6]))
        G = {(m[5], m[6]), HE}
        # 13
        if not (2 <= len(endings) <= tun["endings_max"]):
            bad("13: m%d has %d endings" % (mid, len(endings)))
        trip = [(e[2], e[3], e[4], e[5], e[6]) for e in endings]
        if len(set(trip)) != len(trip):
            bad("13: m%d has two endings of one outcome, object and gainer" % mid)
        # 14
        nfall = sum(1 for q in sides if q[2] == 10)
        if len(sides) - nfall > tun["sides_max"] or nfall > 1:
            bad("14: m%d has %d sides" % (mid, len(sides)))
        if len({q[3] for q in sides}) != len(sides):
            bad("14: m%d two sides share a lead" % mid)
        for q in sides:
            if not ((1 <= q[4] <= 10 or q[4] == 12) and 1 <= q[7] <= len(endings)):
                bad("14: m%d side %d want or ending" % (mid, q[1]))
            elif (endings[q[7] - 1][2], endings[q[7] - 1][3], endings[q[7] - 1][4]) != (q[4], q[5], q[6]):
                bad("14: m%d side %d: its ending is not its want" % (mid, q[1]))
        if mid == 1 and meta["matter.sideless"] != ("0" if any(q[9] for q in sides) else "1"):
            bad("14: matter.sideless %s" % meta["matter.sideless"])
        # 15
        for q in sides:
            t, i = ent(q[3])
            if q[8]:
                vt, v = ent(q[8])
                want_v = ruler_at_e(w, i) if t == T_CIV else (master(w, i) if w.factions[i]["kind"] == 3 else w.factions[i].get("founder", 0)) if t == T_FACTION else i
                ok_v = {want_v}
                if t == T_FACTION:   # r3 (11.1.1): a borrowed voice is a ruler at E: of a realm (rows 2 to 4), or the
                    # voice of a co-lead (row 1; a co-lead is an actor of the side whose role is 9)
                    ok_v |= {ruler_at_e(w, c) for c in w.civs if live(w, c)}
                    ok_v |= {master(w, b[4]) for b in actors if b[6] == q[1] and b[2] == PARTY and b[3] == T_FACTION and
                             w.factions[b[4]]["kind"] == 3}
                    ok_v |= {b[4] for b in actors if b[6] == q[1] and b[2] == PARTY and b[3] == T_FIGURE}
                if vt != T_FIGURE or not alive(w, v) or v not in ok_v - {0}:
                    bad("15: m%d side %d voice" % (mid, q[1]))
            elif t == T_CIV and live(w, i) and alive(w, ruler_at_e(w, i)) and \
                    not any(p[8] and ent(p[8]) == (T_FIGURE, ruler_at_e(w, i)) for p in sides):
                bad("15: m%d side %d: a live realm with a ruler has no voice" % (mid, q[1]))
            want_open = (t, i) if (t == T_CIV and live(w, i)) or (t == T_FACTION and w.factions[i]["kind"] in (1, 3)) or \
                (t == T_FIGURE and alive(w, i)) else (0, 0)
            if (q[9], q[10]) != want_open:
                bad("15: m%d side %d opener" % (mid, q[1]))
        # 16 (the part the rows decide): an actor of a side has its side's want and ending; an ending named is its want
        for a in actors:
            if a[6]:
                q = sides[a[6] - 1]
                if (a[10], a[11], a[12], a[13]) != (q[4], q[5], q[6], q[7]):
                    bad("16: m%d actor %d has not its side's want" % (mid, a[1]))
            elif a[13] and (endings[a[13] - 1][2], endings[a[13] - 1][3], endings[a[13] - 1][4]) != (a[10], a[11], a[12]):
                bad("16: m%d actor %d: its ending is not its want" % (mid, a[1]))
            if a[2] == VOICE and a[7] != ST_SPEAKS:
                bad("16: m%d actor %d: a voice that does not speak for a lead" % (mid, a[1]))
        # 17
        if mid == 1:
            eq = lambda x, y: x == y or (x in G and y in G)   # noqa: E731
            op = [q for q in sides if q[9]]
            two = any(eq((x[5], x[6]), (y[5], y[6])) and (frozenset((x[4], y[4])) in _OPPOSED or (x[4] == y[4] and x[4] in RIVAL_WANTS))
                      for i, x in enumerate(op) for y in op[i + 1:])
            if meta["matter.two_sided"] != ("1" if two else "0"):
                bad("17: matter.two_sided %s" % meta["matter.two_sided"])
        # 18
        for k in of("matter_key", mid):
            if not (1 <= k[7] <= 8) or ((k[7] == 8) != (k[8] == 0 and k[9] == 0)) or (k[7] == 7) != (k[4] == 2 and k[8] == T_STRUCTURE):
                if not (k[4] == 2 and k[7] <= 6):
                    bad("18: m%d key %d reason" % (mid, k[1]))
        # 21
        dark = [q for q in sides if q[2] == 11]
        if len(dark) > 1 or (dark and kind not in (1, 2, 3, 5)):
            bad("21: m%d dark sides" % mid)
        for q in dark:
            t, i = ent(q[3])
            cult = t == T_FACTION and w.factions[i]["kind"] == 1 and not_ended(w, i) and evil_god(w, w.factions[i]["god"])
            realm = t == T_CIV and live(w, i) and evil_realm(w, i)
            if not (cult or realm) or q[9] not in (3, 7):
                bad("21: m%d dark lead" % mid)
            D = (m[5], m[6])
            contained = kind == 2 or (kind == 3 and state == 2) or (kind == 5 and w.monsters[D[1]].get("status", 1) == 2)
            want = (W_UNLEASH,) + D if contained else ((W_KEEP,) + D if D[0] == T_MONSTER else (W_POSSESS,) + D)
            if (q[4], q[5], q[6]) != want:
                bad("21: m%d dark want" % mid)
        un = [e for e in endings if e[2] == W_UNLEASH]
        if bool(un) != any(q[4] == W_UNLEASH for q in sides) or any(q[4] == W_UNLEASH and q[2] != 11 for q in sides):
            bad("21: m%d unleash ending without a side that wants it" % mid)
        for e in un:
            if e[9] != 2 or not dark or (e[5], e[6]) != ent(dark[0][3]) or e[10] != dark[0][1]:
                bad("21: m%d unleash ending" % mid)
        # 22
        seen = set()
        approach = any(p[2] == P_APPROACH for p in places)
        for r in rumours:
            if not stands(w, r[4]) or (r[2], r[4]) in seen:
                bad("22: m%d rumour %d" % (mid, r[1]))
            seen.add((r[2], r[4]))
        for q in sides:
            n = sum(1 for r in rumours if r[2] == q[1])
            if q[9] == 0 and n:
                bad("22: m%d side %d has no opener and a rumour" % (mid, q[1]))
            if q[9] and tun["rumours_per_side"] >= 1 and (q[15] or approach) and not (1 <= n <= tun["rumours_per_side"]):
                bad("22: m%d side %d has %d rumour rows" % (mid, q[1], n))
        if mid == 1 and any(stands(w, u) for u in w.towns) and int(meta["matter.rumour_towns"]) < 1 and tun["rumours_per_side"] >= 1:
            bad("22: matter.rumour_towns 0 in a world with a standing settlement")
    # 19 (shape): a < b, ascending, both stored
    ids = {m[0] for m in tables["matter"]}
    if tables["matter_link"] != sorted(set(tables["matter_link"])) or any(not (r[0] < r[1] and r[0] in ids and r[1] in ids) for r in tables["matter_link"]):
        bad("19: matter_link order")
    return out


def invariants_r3(w, tun, data, res, tables):
    """09e 20, invariants 23 to 27 (28 compares two builds and is the census's). The stored rows are scanned with
    tests written a second time here (R, parted, cast out and the six clauses of 23 read `relation` and `event`
    directly, not through bar_of); the co-leads and X are taken from the recomputation, as MatterIndex::load does."""
    out = []
    bad = out.append
    of = lambda t, mid: [r for r in tables[t] if r[0] == mid]   # noqa: E731
    rel = lambda kind: [r for r in w.relations if r["kind"] == kind and r["until"] is None]   # noqa: E731

    def R(t, i):
        if t == T_CIV:
            r = i
        elif t == T_FIGURE:
            r = w.figures.get(i, {}).get("civ", 0)
        elif t == T_FACTION and w.factions.get(i, {}).get("kind") == 3:
            sv = [x["b_id"] for x in rel("serves") if x["a_type"] == 7 and x["a_id"] == i]
            r = sv[0] if sv and sv[0] else w.factions[i]["civ"]
        else:
            r = 0
        return r if r in w.civs and w.civs[r]["ended"] is None else 0

    def link(kind, a, b, after=None):
        return any(x["a_type"] == 3 and x["b_type"] == 3 and {x["a_id"], x["b_id"]} == {a, b} and
                   (after is None or x["since_event"] > after) for x in rel(kind))

    def parted(p, q):
        z = 0
        for e in sorted(w.events):
            kd = w.events[e]["kind"]
            if kd in ("vassal_freed", "vassal_rebelled"):
                roles = {r: i for _s, r, _t, i in reversed(w.parts.get(e, ()))}
                if {roles.get("vassal", roles.get("rebel", 0)), roles.get("overlord", 0)} == {p, q}:
                    z = e
        return bool(z) and not link("vassal", p, q) and not link("alliance", p, q, z)

    def K(a):
        x = max((e for e in w.events if w.events[e]["kind"] == "artifact_cast_out" and w.first(e, "artifact") == a), default=0)
        k = w.first(x, "civilization") if x else 0
        if not k or w.civs[k]["ended"] is not None:
            return 0
        h = next((h for h in w.holdings.get(a, ()) if h["to_year"] is None), None)
        if h and h["state"] == 1 and h["holder"] == k:
            return 0
        for e in w.events:
            if e > x and w.first(e, "artifact") == a and (
                    (w.events[e]["kind"] == "artifact_taken" and w.first(e, "taker") == k) or
                    (w.events[e]["kind"] == "artifact_recovered" and w.first(e, "civilization") == k)):
                return 0
        return k

    for k, M in enumerate(res.matters):
        mid, c = k + 1, M.c
        actors, sides, endings = of("matter_actor", mid), of("matter_side", mid), of("matter_ending", mid)
        if not sides:
            continue
        seq_of = {(a[3], a[4]): a[1] for a in actors}
        hp = of("matter_place", mid)[0]
        HE = heart_entity(dict(form=hp[3], site=hp[4], settlement=hp[5], region=hp[6]))
        G = {(c["st"], c["sid"]), HE}
        eqv = lambda x, y: x == y or (x in G and y in G)   # noqa: E731
        Xs = set(c["X"])
        co = {j + 1: [seq_of.get(q, 0) for q in sd["co"]] for j, sd in enumerate(M.sides)}
        lead_side = {}
        for q in sides:
            for sq in [q[3]] + co[q[1]]:
                lead_side[sq] = q[1]
        special = set(lead_side) | {q[8] for q in sides if q[8]} | {a[1] for a in actors if a[3] == T_GOD}
        RL = {q[1]: [r for r in (R(*((actors[sq - 1][3], actors[sq - 1][4]))) for sq in [q[3]] + co[q[1]] if sq) if r]
              for q in sides}
        ka = K(c["sid"]) if c["st"] == T_ARTIFACT else 0
        vplus = victims_plus(w, M) if c["kind"] in (1, 2, 3, 5) else set()
        D = (c["st"], c["sid"]) if c["kind"] in (1, 2, 3, 5) else None

        def fails(a, sq):
            q = sides[sq - 1]
            e = endings[q[7] - 1]
            r = R(a[3], a[4])
            if e[8] and ((e[7], e[8]) == (a[3], a[4]) or (r and (e[7], e[8]) == (T_CIV, r))):
                return "a"
            if not r:
                return ""
            for o in RL[sq]:
                if o != r and (link("war", o, r) or link("enmity", o, r)):
                    return "b"
            for ev in Xs:
                if w.events[ev]["kind"] in ("sacked", "settlement_captured") and w.first(ev, "defender") == r and \
                        w.first(ev, "attacker") in RL[sq] and w.first(ev, "attacker") != r and \
                        not link("alliance", w.first(ev, "attacker"), r, ev) and not link("vassal", w.first(ev, "attacker"), r, ev):
                    return "c"
            if D and r in vplus and (q[2] in (11, 3) or (q[4] in (W_KEEP, W_UNLEASH) and (q[5], q[6]) == D)):
                return "d"
            if any(o != r and parted(o, r) for o in RL[sq]):
                return "e"
            if q[4] in (W_RECOVER, W_POSSESS, W_KEEP, W_UNLEASH) and q[5] == T_ARTIFACT and r and K(q[6]) == r:
                return "f"
            return ""

        def route(a):
            st, q = a[7], (a[8], a[9])
            qs = seq_of.get(q, 0)
            sq = lead_side.get(qs, 0) if qs in lead_side else (actors[qs - 1][6] if qs and qs < a[1] else 0)
            opp = [t[1] for t in sides if sq and t[1] != sq and eqv((t[5], t[6]), (sides[sq - 1][5], sides[sq - 1][6])) and
                   opposed_wants(t[4], sides[sq - 1][4])]
            if st == ST_ALLY and a[3] == T_CIV and qs in lead_side:      # L-E33: allied to the leads of two opposed sides
                for sq2, s2 in sorted(lead_side.items()):
                    o = (actors[sq2 - 1][3], actors[sq2 - 1][4])
                    if s2 in opp and o != q and o != (a[3], a[4]) and pair_test(w, 5, (a[3], a[4]), o, Xs):
                        return []
            if st in (ST_ALLY, ST_SHELTER):
                return [sq] if sq else []
            if st == ST_VASSAL:
                if not aggrieved(w, a[4], q[1]):
                    return [sq] if sq else []
                r = [t[1] for t in sides if t[4] == W_THROW_OFF and (t[5], t[6]) == q]
                return r + [j for j in opp if j not in r]
            if st in (ST_ENEMY, ST_VICTIM):
                if sq:
                    return opp
                return [t[1] for t in sides if t[4] in (W_DESTROY, W_RECOVER) and (eqv((t[5], t[6]), q) or eqv((t[5], t[6]), HE))]
            if st == ST_HUNTING:
                return [t[1] for t in sides if t[4] == W_DESTROY and (t[5], t[6]) == q]
            return None   # stances 9, 10 (no bars) and 4, 6, 0 (no route)

        for a in actors:                                                 # 23
            if a[1] in special or a[7] == ST_SPEAKS:
                continue
            if a[6]:
                f = fails(a, a[6])
                if f:
                    bad("23%s: m%d actor %d stands on side %d against the record" % (f, mid, a[1], a[6]))
            rt = route(a)
            if rt is not None:
                first = next((j for j in rt if not fails(a, j)), 0)
                if first != a[6]:
                    bad("23: m%d actor %d has side %d, the first open candidate of its route %s is %d" % (mid, a[1], a[6], rt, first))
            elif a[6] and a[7] not in (ST_SPEAKS, ST_PATRON):
                bad("23: m%d actor %d has side %d and no route" % (mid, a[1], a[6]))
        for a in actors:                                                 # L-E34: a dead figure of side 0 wants nothing
            if a[3] == T_FIGURE and a[6] == 0 and a[10] and w.figures[a[4]]["died"] is not None:
                bad("L-E34: m%d the dead figure of actor row %d has want %d" % (mid, a[1], a[10]))
        if ka:                                                           # 24
            for q in sides:
                if q[4] in (W_RECOVER, W_POSSESS, W_KEEP, W_UNLEASH) and (q[5], q[6]) == (T_ARTIFACT, c["sid"]) and \
                        any(sq and (actors[sq - 1][3], actors[sq - 1][4]) == (T_CIV, ka) for sq in [q[3]] + co[q[1]]):
                    bad("24: m%d side %d is led by the caster-out and would hold or loose the relic" % (mid, q[1]))
            for a in actors:
                if (a[3], a[4]) == (T_CIV, ka) and a[13]:
                    e = endings[a[13] - 1]
                    if (e[2], e[3], e[4]) != (W_DESTROY, T_ARTIFACT, c["sid"]):
                        bad("24: m%d the caster-out (actor %d) favours ending %d" % (mid, a[1], a[13]))
        Xset = set(c["X"])                                               # 25
        def two(ss):   # noqa: E306
            op = [q for q in ss if q[9]]
            return any(eqv((x[5], x[6]), (y[5], y[6])) and opposed_wants(x[4], y[4]) for i, x in enumerate(op) for y in op[i + 1:])
        for i, x in enumerate(sides):
            for y in sides[i + 1:]:
                if 11 in (x[2], y[2]) or 10 in (x[2], y[2]) or (x[4], x[5], x[6]) != (y[4], y[5], y[6]):
                    continue
                lx, ly = (actors[x[3] - 1][3], actors[x[3] - 1][4]), (actors[y[3] - 1][3], actors[y[3] - 1][4])
                if not allied(w, Xset, ly, lx):
                    continue
                if y[4] in (W_RECOVER, W_POSSESS):
                    H, ry = holder_of(w, (y[5], y[6])), R(*ly)
                    if H[1] and (H == ly or (ry and H == (T_CIV, ry))):
                        continue
                if two(sides) and not two([q for q in sides if q is not y]):
                    continue
                bad("25: m%d sides %d and %d have one want, one object and allied leads" % (mid, x[1], y[1]))
        for q in sides:
            for sq in co[q[1]]:
                if not sq or actors[sq - 1][6] != q[1]:
                    bad("25: m%d a co-lead of side %d is no actor of it" % (mid, q[1]))
        un = [x for x in M.unmerged if has_opener(w, x["lead"])]
        if any(sides_opposed(M, un[i], un[j]) for i in range(len(un)) for j in range(i + 1, len(un))) and not two(sides):
            bad("25: m%d the merge took the second side away" % mid)
        adv = [a for a, row in zip(actors, M.actors) if row.get("adv")]   # 26
        ctx = M.ctx
        voices = {(T_FIGURE, sd["voice"]) for sd in M.sides if sd["voice"]}
        for a in adv:
            if a[6] != 0 or a[2] != WITNESS or not a[13]:
                bad("26: m%d advocate row %d" % (mid, a[1]))
        if adv and not M.widened and [a[1] for a in adv] != list(range(len(actors) - len(adv) + 1, len(actors) + 1)):
            bad("26: m%d the rows of step 10 do not follow every other row" % mid)
        if len({a[13] for a in adv}) != len(adv):
            bad("26: m%d an ending has two advocates added" % mid)
        for e in endings:
            if e[10] or e[2] not in (W_RECONCILE, W_DESTROY) or any(a[13] == e[1] for a in actors):
                continue
            x = dict(outcome=e[2], ot=e[3], o=e[4])
            for p in advocate_candidates(w, M, x, ctx["parties"]):
                if p in ctx["lead_side"] or p in voices:
                    continue
                sq = seq_of.get(p, 0)
                if sq:
                    if actors[sq - 1][6] == 0 and actors[sq - 1][10] == 0:
                        bad("26: m%d ending %d has no advocate and actor %d qualifies" % (mid, e[1], sq))
                    continue
                tmp = dict(role=WITNESS, type=p[0], ref=p[1])
                st = actor_stance(w, M, tmp, ctx["targets"], ctx["voice_of"], ctx["colead_of"])
                side, _r, _b = place_on_route(w, M, p, st[0], (st[1], st[2]), M.side_of)
                tmp.update(stance=st[0], tt=st[1], toward=st[2])
                wn = want_of(w, M, tmp, ctx)
                if not side and (not wn[0] or wn == (e[2], e[3], e[4])):
                    bad("26: m%d ending %d has no advocate and %d:%d qualifies" % ((mid, e[1]) + p))
        if c["kind"] == 6 and c["info"].get("foe"):                      # 27
            W = [e for e in c["info"]["W"] if e in w.events]
            decl = [e for e in W if w.kind(e) == "war_declared"]
            stored = {e[1] for e in of("matter_event", mid)}
            if decl and tun["events_max"] >= 5:
                end = next((e for e in W if e > decl[-1] and w.kind(e) in WAR_ENDS), 0)
                if decl[-1] not in stored or (end and end not in stored):
                    bad("27: m%d does not store the last war (e%d) and its end (e%d)" % (mid, decl[-1], end))
            if score(w, tun, data, dict(c, X=c.get("X0", c["X"]))) != c["S"]:
                bad("27: m%d the score reads the gathered wars" % mid)
    return out


def advocate_rows(res):
    """The number of rows of matter 1 that 7.2 step 10 added."""
    return sum(1 for a in res.matters[0].actors if a.get("adv")) if res.matters else 0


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
    # 09e: the kinds the new rules read (roles and values as the stored catalogue of 0.62.0 has them)
    "allied_battle": (71, "winner:3,loser:3,winner_ally:3,loser_ally:3,order:7", "winner_dead,loser_dead,pass,ordered,landing,gate"),
    "ally_aided_hold": (97, "ally:3,partner:3,monster:8,origin:4", "telling"),
    "ally_joined_war": (68, "ally:3,partner:3,enemy:3", "side"),
    "ally_refused": (69, "ally:3,partner:3,enemy:3", "motive,count"),
    "ally_withdrew": (70, "ally:3,partner:3,enemy:3", ""),
    "artifact_taken": (112, "artifact:10,taker:3,from:3,figure:6", "how"),
    "battle_led": (85, "winner:3,loser:3,winner_ally:3,loser_ally:3,winner_general:6,loser_general:6,order:7",
                   "winner_dead,loser_dead,pass,ordered,landing,gate"),
    "civ_seceded": (15, "civilization:3,from:3", "settlements"),
    "claim": (20, "claimant:3,holder:3", ""),
    "claim_settlements": (39, "claimant:3,holder:3,settlement:4", ""),
    "divine_bless": (100, "actor:2,civilization:3", "effect,years,telling,divine_script"),
    "divine_curse": (101, "actor:2,civilization:3", "effect,dead,years,telling,divine_script"),
    "divine_mark": (104, "actor:2,civilization:3,site:9", "profane,telling,divine_script"),
    "exiled": (82, "figure:6,civilization:3,host:3", "hosted,driven"),
    "faith_changed": (130, "civilization:3,faction:7,god:2,former:7,former_god:2,site:9", "overlord,telling"),
    "famine": (11, "settlement:4,civilization:3", "dead,population"),
    "hero_rose": (87, "figure:6,civilization:3,monster:8", "quiet"),
    "order_master": (140, "order:7,figure:6,civilization:3,former:6", "fit,telling,vacancy"),
    "settlement_abandoned_to": (31, "settlement:4,civilization:3,destination:4", "settled,lost"),
    "settlement_captured": (26, "attacker:3,defender:3", "dead,fled"),
    "settlement_dwindled": (10, "settlement:4,civilization:3", "population"),
    "settlement_fled": (56, "monster:8,civilization:3", ""),
    "settlements_ceded": (40, "from:3,to:3,settlement:4", ""),
    "succession_disputed": (81, "civilization:3,ruler:6,claimant:6,new_realm:3", "outcome"),
    # 09e r3: the kinds the rules of round 2 read (roles and values as the stored catalogue of 0.63.0 has them)
    "battle_at_pass": (23, "winner:3,loser:3,order:7", "winner_dead,loser_dead,pass,ordered"),
    "siege": (24, "attacker:3,defender:3", "fell"),
    "peace": (27, "winner:3,loser:3", "years"),
    "truce": (28, "parties:3", "years"),
    "region_ceded": (29, "from:3,to:3", ""),
    "war_won": (34, "winner:3,loser:3", "years"),
    "refuge_held": (36, "attacker:3,defender:3", "reason"),
    "cult_adopted": (107, "faction:7,god:2,civilization:3,site:9", ""),
    "artifact_recovered": (115, "artifact:10,civilization:3,figure:6,monster:8,from:3", "how"),
    "tyranny": (120, "civilization:3,ruler:6,artifact:10", "act"),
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
                                       founding_event=I(d, "founding_event"),
                                       population=I(d, "pop", 100), ruined=N(d, "ruined"), ruin_event=I(d, "ruin_event"))
        elif head == "figure":
            w.figures[I(d, "id")] = dict(name=S(d, "name", "Figure %s" % d["id"]), civ=I(d, "civ"), died=N(d, "died"),
                                         status=I(d, "status", 1 if N(d, "died") is None else 3))
        elif head == "book":
            w.books[I(d, "id")] = dict(author=I(d, "author"))
        elif head == "faction":
            w.factions[I(d, "id")] = dict(name=S(d, "name", "Faction %s" % d["id"]), kind=I(d, "kind"), civ=I(d, "civ"),
                                          god=I(d, "god"), seat=I(d, "seat"), founding_event=I(d, "founding_event"),
                                          ended=N(d, "ended"), status=I(d, "status", 1), founder=I(d, "founder"))
        elif head == "monster":
            w.monsters[I(d, "id")] = dict(name=S(d, "name", "Monster %s" % d["id"]), kind=I(d, "kind", 1), lair_site=I(d, "lair"),
                                          born_event=I(d, "born_event"), died=N(d, "died"),
                                          status=I(d, "status", 1 if N(d, "died") is None else 3))
        elif head == "mkind":
            w.mkinds[I(d, "id")] = dict(wake=I(d, "wake"), might=I(d, "might"))
        elif head == "artifact":
            w.artifacts[I(d, "id")] = dict(name=S(d, "name", "Artifact %s" % d["id"]), kind=I(d, "kind", 1), civ=I(d, "civ"),
                                           maker_kind=I(d, "mkind"), maker=I(d, "maker"), god=I(d, "god"),
                                           occasion=I(d, "occasion"))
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
            w.prizes.append(dict(id=I(d, "id"), site=I(d, "site"), kind=I(d, "kind"), ref=I(d, "ref"), worth=I(d, "worth"),
                                 civ=I(d, "civ"), figure=I(d, "figure")))
        elif head == "copy":
            w.copies.append(dict(id=I(d, "id"), book=I(d, "book"), site=I(d, "site"), settlement=I(d, "settlement")))
        elif head == "chron":
            w.chronicles.append(dict(id=I(d, "id"), kind=I(d, "kind", 1), subject_type=I(d, "stype", 3), subject=I(d, "subject"),
                                     from_year=I(d, "from"), state=I(d, "state", 1), site=I(d, "site"),
                                     settlement=I(d, "settlement")))
        elif head == "mark":
            w.marks.append(dict(id=I(d, "id"), region=I(d, "region", 1), x=I(d, "x"), y=I(d, "y"), event=I(d, "event"),
                                radius=I(d, "radius")))
        elif head == "racerel":    # 09e: race_relation (race_a < race_b, year, band)
            a, b = sorted((I(d, "a"), I(d, "b")))
            w.race_rel.setdefault((a, b), []).append((I(d, "year"), I(d, "band")))
        elif head == "tkey":       # 09e: quest_template.key
            w.template_keys[I(d, "template")] = d["key"]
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
    for k in w.race_rel:
        w.race_rel[k].sort()
    return w


def heart_text(p):
    return {1: "site:%d" % p["site"], 2: "town:%d" % p["settlement"], 3: "region:%d" % p["region"],
            4: "cell:%d,%d,%d" % (p["region"], p["x"], p["y"])}[p["form"]]


def cand_line(w, c):
    n_e, n_r, ruined, span = score_terms(w, c)
    return "cand k%d %d:%d state %d score %d heart %s e%d B %d n %d/%d/%d/%d core %s" % (
        c["kind"], c["st"], c["sid"], c["state"], c["S"], heart_text(c["heart"]), c["event"], c["B"], n_e, n_r, len(ruined),
        span, ",".join("%d=%d:%d" % x for x in c["core"]) or "-")


def candx_line(w, tun, c):
    """09e 5: the two new terms of a candidate's score."""
    n_d, age = score_terms_09e(w, c)
    return "candx k%d %d:%d dead %d age %d" % (c["kind"], c["st"], c["sid"], n_d, age)


def result_lines(tables, meta):
    """The lines a grid's result is compared by. The lines of 09b keep their form (the first six columns of an actor
    row, the first seven of a key row, the fifteen counts of 09b), so a hand-worked line of grids.txt stands where the
    rule behind it stands; the columns and tables of 09e are lines of their own."""
    out = []
    for r in tables["matter"]:
        out.append("matter m%d kind %d state %d floor %d score %d subject %d:%d y%d e%d o%d k%d title %s" % (
            r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[8], r[9], r[10], r[11], r[7]))
    for r in tables["matter_place"]:
        out.append("place m%d %d role %d form %d site %d town %d cell %d,%d,%d x%d ref %d:%d" % r)
    for r in tables["matter_actor"]:
        out.append("actor m%d %d role %d %d:%d e%d" % r[:6])
    for r in tables["matter_actor"]:
        out.append("stance m%d %d side %d stance %d toward %d:%d want %d %d:%d ending %d" % (r[:2] + r[6:]))
    for r in tables["matter_event"]:
        out.append("event m%d e%d role %d" % r)
    for r in tables["matter_key"]:
        out.append("key m%d %d %d:%d class %d place %d holder %d" % r[:7])
    for r in tables["matter_key"]:
        out.append("reason m%d %d reason %d %d:%d" % (r[:2] + r[7:]))
    for r in tables["matter_dungeon"]:
        out.append("dungeon x%d m%d tie %d" % r)
    for r in tables["matter_hook"]:
        out.append("hook m%d h%d tie %d" % r)
    for r in tables["matter_side"]:
        out.append("side m%d %d rule %d lead %d want %d %d:%d ending %d voice %d open %d:%d service %d %d:%d hook %d place %d" % r)
    for r in tables["matter_ending"]:
        out.append("ending m%d %d outcome %d object %d:%d gainer %d:%d loser %d:%d seal %d side %d" % r)
    for r in tables["matter_link"]:
        out.append("link m%d m%d tie %d %d:%d" % r)
    for r in tables["matter_rumour"]:
        out.append("rumour m%d %d side %d source %d town %d point %d:%d place %d" % r)
    out.append("counts " + " ".join("%s %s" % (k, meta["matter." + k]) for k in sorted(COUNT_KEYS_09B)))
    out.append("counts2 " + " ".join("%s %s" % (k, meta["matter." + k]) for k in sorted(COUNT_KEYS_09E)))
    return out


def dark_lines(res):
    """09e 9.6: the DARK step that gave each matter's dark lead (not stored; for the fixtures and `sides`)."""
    return ["dark m%d step %d contained %d lead %d:%d" % ((k + 1, M.dark["step"], M.dark["contained"]) + M.dark["lead"])
            for k, M in enumerate(res.matters) if M.dark]


def r3_lines(res):
    """09e r3: what the rules of round 2 decided and no stored column shows (as the `dark` lines: for the fixtures and
    `sides`, not compared with the engine's rows): co-leads, pairs kept apart by the guard, borrowed voices, the bar
    that moved an actor with its route, advocates, and the step of 4.3.1 that took each stored event of a K6 matter."""
    out = []
    for k, M in enumerate(res.matters):
        mid = k + 1
        for j, sd in enumerate(M.sides):
            for q in sd["co"]:
                out.append("colead m%d side %d %d:%d actor %d" % ((mid, j + 1) + q + (M.seq_of(q),)))
            if sd["borrow"]:
                out.append("borrow m%d side %d row %d realm %d" % (mid, j + 1, sd["borrow"], sd["court_realm"]))
        for t, sd in M.guarded:
            out.append("guard m%d %d:%d apart from %d:%d" % ((mid,) + t + sd))
        for j, a in enumerate(M.actors):
            if a.get("bar"):
                out.append("bar m%d actor %d B%d route %s side %d" % (mid, j + 1, a["bar"], ",".join(map(str, a["route"])), a["side"]))
            if a.get("advocate"):
                out.append("advocate m%d actor %d ending %d added %d" % (mid, j + 1, a["advocate"], 1 if a.get("adv") else 0))
        if M.c["kind"] == 6:
            for e, _role in M.events:
                if e in M.event_step:
                    out.append("k6step m%d e%d step %d" % (mid, e, M.event_step[e]))
    return out


R3_PREFIXES = ("colead", "borrow", "guard", "bar", "advocate", "k6step")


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
    lines += [candx_line(w, g.tuning, c) for c in res.cands]
    lines += result_lines(tables, meta)
    lines += dark_lines(res)
    lines += r3_lines(res)
    return lines, (w, res, tables, meta)


def all_grids():
    return parse_grids(GRIDS) + (parse_grids(GRIDS_SIDES) if os.path.exists(GRIDS_SIDES) else [])


def check_grids(grids=None):
    """Every hand-worked `expect` line of the grids must be a result line; every grid's result must pass the invariants
    and the reference's own reader. Returns the failures."""
    out = []
    for g in grids if grids is not None else all_grids():
        lines, (w, res, tables, meta) = grid_result_lines(g)
        for e in g.expects:
            if e.startswith("order "):
                have = ["k%d:%d:%d" % (c["kind"], c["st"], c["sid"]) for c in res.cands]
                if have != e.split()[1:]:
                    out.append("%s: order: have %s" % (g.name, " ".join(have)))
            elif e.startswith("no "):
                et = e.split()[1:]
                if any(len(l.split()) >= len(et) and all(x == "*" or x == y for x, y in zip(et, l.split())) for l in lines):
                    out.append("%s: unexpected: %s" % (g.name, e[3:]))
            elif "*" in e.split():   # 09e: a `*` token of an expect line stands for any one token
                et = e.split()
                if not any(len(l.split()) == len(et) and all(x == "*" or x == y for x, y in zip(et, l.split())) for l in lines):
                    near = [l for l in lines if l.split()[:1] == et[:1]]
                    out.append("%s: missing: %s%s" % (g.name, e, "".join("\n      have: " + l for l in near[:8])))
            elif e not in lines:
                near = [l for l in lines if l.split()[:2] == e.split()[:2]]
                out.append("%s: missing: %s%s" % (g.name, e, "".join("\n      have: " + l for l in near[:4])))
        for p in invariants(w, g.tuning, g.data, tables, meta, res.cands, adv=advocate_rows(res)) + \
                invariants_r3(w, g.tuning, g.data, res, tables):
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
# renderer (reading T-21), so these nine values are not computed here: validation records them from the engine's worlds
# after linux-gcc-release and linux-clang-release print the same text (at 0.62.0: docs/reviews, P6-09b validation). A
# world without a value is written as PENDING-VALIDATION and the test does not compare it.
RECORDED_DOSSIER = {   # 0.63.0 (P6-09e validation, 2026-12-27: linux-gcc-release and linux-clang-release print the same text; the nine values of 0.62.0 were stale)
    "shipped-0-512": "e8cc993586600ad356fdc3c6b107dc529de688235f00b88b0f91d5b979dd2d90",
    "shipped-1-512": "d93c6421da0fbcdff3a4bf23917fb95b8b788dc01a5382a886dd60e9af3281d1",
    "shipped-2-512": "ee0dd7ec6dd5408632161ee985c13961e1a88f44248d19538975e1aa0197a95e",
    "shipped-3-512": "4b653a54a519a2b1955441a731c868bdd59a0f88dbf73f66ccfd0066a7550166",
    "shipped-4-512": "6e85438e2805d8803210267ef26e1c108b6dab220c387bbb168cef2b1237c514",
    "shipped-0-1024": "9982044404861fd6a380553a6c52848d43718a90f02eada672fb31376c929d86",
    "shipped-1-1024": "ef33455353f93b5663c423545c5993e2625c6793bf250b461f04cbad8ed6ab18",
    "shipped-7-1024": "16c26c1d9c3e93342ffdb0b90de2854713cd8b49ac890f1e8c36b57f52f3bac0",
    "shipped-42-1024": "17016001c21c7740b26ccb41107f18330e0b61e35e1e8d0cb2c9d2a18323a1ba",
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
    sk = dossier_skeleton(tables, w)
    out.append("world %s dossier_skeleton %d %s" % (name, len(sk), lines_hash(sk)))
    out.append("world %s dossier %s" % (name, RECORDED_DOSSIER.get(name, "PENDING-VALIDATION")))
    return out


def stamped_copy(src, dst, tables, meta):
    """A copy of a 0.61.0 world with the stage's tables and meta keys written (schema 37, generator 0.62.0). Used for the
    reference's own reader cases; it is not a world file of the engine (page layout and content hash differ)."""
    shutil.copyfile(src, dst)
    conn = sqlite3.connect(dst)
    try:
        # a 0.62.0 world (schema 37) holds the stage's old tables and keys: they go (09e 2)
        for (t,) in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table' AND name LIKE 'matter%'").fetchall():
            conn.execute("DROP TABLE %s" % t)
        conn.execute("DELETE FROM meta WHERE key LIKE 'matter.%'")
        stages = conn.execute("SELECT value FROM meta WHERE key = 'stages'").fetchone()[0]
        conn.execute("UPDATE meta SET value = ? WHERE key = 'stages'", (",".join(x for x in stages.split(",") if x != STAGE),))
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
    ("GM2-row", "DELETE FROM matter_kind WHERE id = 15", "matter_kind: k15 does not match the catalogue", "", ""),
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
     "IS NULL) WHERE id = 1", "matter: m1 does not hold at E", "", # 09e: GM9 and GM10 run before GM5, so the case fits only a world they do not stop first (no dark side, whose kind
     # GM10 checks; no actor whose `toward` is a subject that is not itself an actor, which GM9 would report)
     "SELECT count(*) FROM matter m WHERE m.id = 1 AND m.kind <> 13 AND NOT EXISTS (SELECT 1 FROM matter_side s WHERE s.matter = 1 "
     "AND s.rule = 11) AND (NOT EXISTS (SELECT 1 FROM matter_actor a WHERE a.matter = 1 AND a.toward_type = m.subject_type AND "
     "a.toward = m.subject) OR EXISTS (SELECT 1 FROM matter_actor a WHERE a.matter = 1 AND a.type = m.subject_type AND a.ref = "
     "m.subject))"),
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

# 09e 16 and 24: the cases of the new tables and columns (the same form). `needs` keeps a case to the worlds it fits.
_S1 = "matter = 1 AND seq = 1"
_HAS_SIDE = "SELECT count(*) FROM matter_side WHERE matter = 1"
_HAS_RUMOUR = "SELECT count(*) FROM matter_rumour WHERE matter = 1 AND side > 0"
_R3_FREE = ("(SELECT min(seq) FROM matter_actor WHERE matter = 1 AND seq NOT IN (SELECT lead FROM matter_side WHERE matter = 1) AND "
            "seq NOT IN (SELECT voice FROM matter_side WHERE matter = 1))")
READER_CASES_09E = (
    ("GM1-sides-key", "DELETE FROM meta WHERE key = 'matter.two_sided'", "meta: matter.two_sided is missing or not valid", "", ""),
    ("GM1-rumours-range", "UPDATE meta SET value = '9' WHERE key = 'matter.rumours_per_side'",
     "meta: matter.rumours_per_side is missing or not valid", "", ""),
    ("GM2-key-14", "UPDATE matter_kind SET key = 'besieged' WHERE id = 14", "matter_kind: k14 does not match the catalogue", "", ""),
    ("GM3-stance", "UPDATE matter_actor SET stance = 11 WHERE " + _S1, "matter_actor: m1 is out of place", "", ""),
    ("GM3-want", "UPDATE matter_actor SET want = 13 WHERE " + _S1, "matter_actor: m1 is out of place", "", ""),
    ("GM3-reason", "UPDATE matter_key SET reason = 9 WHERE " + _S1, "matter_key: m1 is out of place", "", ""),
    ("GM3-side-rule", "UPDATE matter_side SET rule = 12 WHERE " + _S1, "matter_side: m1 is out of place", "", _HAS_SIDE),
    ("GM3-side-seq", "UPDATE matter_side SET seq = seq + 1 WHERE matter = 1 AND seq = (SELECT max(seq) FROM matter_side WHERE "
     "matter = 1)", "matter_side: m1 is out of place", "", _HAS_SIDE),
    ("GM3-ending-outcome", "UPDATE matter_ending SET outcome = 0 WHERE " + _S1, "matter_ending: m1 is out of place", "", ""),
    ("GM3-ending-seal", "UPDATE matter_ending SET seal = 3 WHERE " + _S1, "matter_ending: m1 is out of place", "", ""),
    ("GM3-rumour-source", "UPDATE matter_rumour SET source = 4 WHERE " + _S1, "matter_rumour: m1 is out of place", "",
     "SELECT count(*) FROM matter_rumour WHERE matter = 1"),
    ("GM3-link-tie", "INSERT INTO matter_link VALUES (1, 2, 6, 3, 1)", "matter_link: m1 is out of place", "", ""),
    ("GM4-actor-side", "UPDATE matter_actor SET side = 9 WHERE " + _S1, "matter_actor: m1 names a missing side", "", ""),
    ("GM4-actor-toward", "UPDATE matter_actor SET toward_type = 3, toward = 999999 WHERE " + _S1,
     "matter_actor: m1 names a missing toward", "", ""),
    ("GM4-actor-ending", "UPDATE matter_actor SET ending = 9 WHERE " + _S1, "matter_actor: m1 names a missing ending", "", ""),
    ("GM4-key-reason", "UPDATE matter_key SET reason_type = 3, reason_ref = 999999 WHERE " + _S1,
     "matter_key: m1 names a missing reason_ref", "", ""),
    ("GM4-side-lead", "UPDATE matter_side SET lead = 99 WHERE " + _S1, "matter_side: m1 names a missing lead", "", _HAS_SIDE),
    ("GM4-side-voice", "UPDATE matter_side SET voice = 99 WHERE " + _S1, "matter_side: m1 names a missing voice", "", _HAS_SIDE),
    ("GM4-side-place", "UPDATE matter_side SET place = 99 WHERE " + _S1, "matter_side: m1 names a missing place", "", _HAS_SIDE),
    ("GM4-side-hook", "UPDATE matter_side SET service_hook = 999999 WHERE " + _S1, "matter_side: m1 names a missing service_hook",
     "", _HAS_SIDE),
    ("GM4-ending-object", "UPDATE matter_ending SET object = 999999 WHERE " + _S1, "matter_ending: m1 names a missing object", "", ""),
    ("GM4-rumour-town", "UPDATE matter_rumour SET settlement = 999999 WHERE " + _S1, "matter_rumour: m1 names a missing settlement",
     "", "SELECT count(*) FROM matter_rumour WHERE matter = 1"),
    ("GM9-endings", "DELETE FROM matter_ending WHERE matter = 1 AND seq > 1; UPDATE matter_side SET ending = 1 WHERE matter = 1; "
     "UPDATE matter_actor SET ending = min(ending, 1) WHERE matter = 1", "matter_ending: m1 breaks the sides", "", ""),
    ("GM9-side-ending", "UPDATE matter_ending SET side = 0 WHERE matter = 1 AND side = 1", "matter_side: m1 breaks the sides", "",
     "SELECT count(*) FROM matter_side WHERE matter = 1 AND seq = 1 AND rule <> 10"),
    ("GM9-toward", "UPDATE matter_actor SET toward_type = 3, toward = (SELECT min(id) FROM civilization WHERE id NOT IN (SELECT ref "
     "FROM matter_actor WHERE matter = 1 AND type = 3) AND NOT (3 = (SELECT subject_type FROM matter WHERE id = 1) AND id = (SELECT "
     "subject FROM matter WHERE id = 1))) WHERE " + _S1, "matter_actor: m1 breaks the sides", "",
     "SELECT count(*) FROM civilization WHERE id NOT IN (SELECT ref FROM matter_actor WHERE matter = 1 AND type = 3) AND NOT (3 = "
     "(SELECT subject_type FROM matter WHERE id = 1) AND id = (SELECT subject FROM matter WHERE id = 1))"),
    ("GM9-voice", "UPDATE matter_side SET voice = 0 WHERE matter = 1 AND seq = (SELECT min(seq) FROM matter_side WHERE matter = 1 AND "
     "voice > 0 AND voice <> lead)", "matter_actor: m1 breaks the sides", "",
     "SELECT count(*) FROM matter_side WHERE matter = 1 AND voice > 0 AND voice <> lead"),
    ("GM9-lead", "UPDATE matter_side SET lead = (SELECT lead FROM matter_side WHERE " + _S1 + ") WHERE matter = 1 AND seq = 2",
     "matter_side: m1 breaks the sides", "", "SELECT count(*) FROM matter_side WHERE matter = 1 AND seq = 2"),
    ("GM9-link", "INSERT INTO matter_link VALUES (1, 9, 1, 3, (SELECT min(id) FROM civilization))",
     "matter_link: m1 breaks the sides", "", ""),
    # r3 (16): an actor that is no lead and no voice is put on side 1 and made the loser of side 1's ending
    ("GM9-loser", "UPDATE matter_ending SET loser_type = (SELECT type FROM matter_actor WHERE matter = 1 AND seq = " + _R3_FREE +
     "), loser = (SELECT ref FROM matter_actor WHERE matter = 1 AND seq = " + _R3_FREE + ") WHERE matter = 1 AND seq = (SELECT "
     "ending FROM matter_side WHERE matter = 1 AND seq = 1); UPDATE matter_actor SET side = 1 WHERE matter = 1 AND seq = " +
     _R3_FREE, "matter_actor: m1 breaks the sides", "", "SELECT count(*) FROM matter_actor WHERE matter = 1 AND seq = " + _R3_FREE),
    ("GM10-ruined", "UPDATE matter_rumour SET settlement = (SELECT min(id) FROM settlement WHERE ruined_year IS NOT NULL), place = 0 "
     "WHERE " + _S1, "matter_rumour: m1 breaks the rumours", "",
     "SELECT (SELECT count(*) FROM matter_rumour WHERE matter = 1) * (SELECT count(*) FROM settlement WHERE ruined_year IS NOT NULL)"),
    ("GM10-repeat", "UPDATE matter_rumour SET settlement = (SELECT r.settlement FROM matter_rumour r WHERE r.matter = 1 AND r.side = "
     "matter_rumour.side AND r.seq = matter_rumour.seq - 1), place = 0 WHERE matter = 1 AND seq = (SELECT min(a.seq) FROM "
     "matter_rumour a JOIN matter_rumour b ON b.matter = 1 AND b.side = a.side AND b.seq = a.seq - 1 WHERE a.matter = 1)",
     "matter_rumour: m1 breaks the rumours", "",
     "SELECT count(*) FROM matter_rumour a JOIN matter_rumour b ON b.matter = 1 AND b.side = a.side AND b.seq = a.seq - 1 WHERE "
     "a.matter = 1"),
    ("GM10-no-opener", "UPDATE matter_actor SET role = 5 WHERE matter = 1 AND seq = (SELECT voice FROM matter_side WHERE matter = 1 "
     "AND seq = 2); UPDATE matter_side SET open_type = 0, open_ref = 0, voice = 0 WHERE matter = 1 AND seq = 2",
     "matter_rumour: m1 breaks the rumours", "", "SELECT count(*) FROM matter_rumour WHERE matter = 1 AND side = 2"),
    ("GM10-pointer", "UPDATE matter_rumour SET point_type = 5, point_ref = (SELECT min(id) FROM region) WHERE matter = 1 AND seq = "
     "(SELECT min(seq) FROM matter_rumour WHERE matter = 1 AND side > 0 AND source = 1)", "matter_rumour: m1 breaks the rumours", "",
     "SELECT count(*) FROM matter_rumour WHERE matter = 1 AND side > 0 AND source = 1"),
    ("GM10-place", "UPDATE matter_rumour SET place = (SELECT min(seq) FROM matter_place p WHERE p.matter = 1 AND p.settlement <> "
     "matter_rumour.settlement) WHERE " + _S1, "matter_rumour: m1 breaks the rumours", "",
     "SELECT count(*) FROM matter_place p, matter_rumour r WHERE p.matter = 1 AND r.matter = 1 AND r.seq = 1 AND p.settlement <> "
     "r.settlement"),
    ("GM10-second-dark", "UPDATE matter_side SET rule = 11 WHERE matter = 1 AND rule <> 11", "matter_side: m1 breaks the dark side",
     "", "SELECT count(*) FROM matter_side WHERE matter = 1 AND rule <> 11"),
    ("GM10-good-god", "UPDATE matter_side SET rule = 11 WHERE matter = 1 AND seq = (SELECT min(s.seq) FROM matter_side s JOIN "
     "matter_actor a ON a.matter = 1 AND a.seq = s.lead JOIN civilization c ON a.type = 3 AND c.id = a.ref JOIN race r ON r.id = "
     "c.race WHERE s.matter = 1 AND r.camp <> 2)", "matter_side: m1 breaks the dark side", "",
     "SELECT count(*) FROM matter_side s JOIN matter_actor a ON a.matter = 1 AND a.seq = s.lead JOIN civilization c ON a.type = 3 "
     "AND c.id = a.ref JOIN race r ON r.id = c.race WHERE s.matter = 1 AND r.camp <> 2"),
    ("GM10-want-12", "UPDATE matter_side SET want = 12 WHERE matter = 1 AND seq = (SELECT min(seq) FROM matter_side WHERE matter = 1 "
     "AND rule <> 11)", "matter_side: m1 breaks the dark side", "",
     "SELECT count(*) FROM matter_side WHERE matter = 1 AND rule <> 11"),
    ("GM7-side-want", "UPDATE matter_side SET service = CASE service WHEN 0 THEN 2 ELSE 0 END, service_type = 0, service_ref = 0, "
     "service_hook = 0 WHERE " + _S1, "matter_side: rows disagree at m1", "", _HAS_SIDE),
    ("GM7-ending-seal", "UPDATE matter_ending SET seal = (seal + 1) % 3 WHERE matter = 1 AND outcome <> 12 AND seq = (SELECT "
     "min(seq) FROM matter_ending WHERE matter = 1 AND outcome <> 12)", "matter_ending: rows disagree at m1", "",
     "SELECT count(*) FROM matter_ending WHERE matter = 1 AND outcome <> 12"),
    ("GM7-key-reason", "UPDATE matter_key SET reason = CASE reason WHEN 8 THEN 6 ELSE 8 END, reason_type = CASE reason WHEN 8 THEN "
     "5 ELSE 0 END, reason_ref = CASE reason WHEN 8 THEN (SELECT min(id) FROM region) ELSE 0 END WHERE " + _S1,
     "matter_key: rows disagree at m1", "", ""),
    ("GM7-rumour", "DELETE FROM matter_rumour WHERE matter = 1 AND seq = (SELECT max(seq) FROM matter_rumour WHERE matter = 1)",
     "matter_rumour: rows disagree at m1", "", "SELECT count(*) FROM matter_rumour WHERE matter = 1"),
    ("GM8-sides", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'matter.voices'",
     "meta: matter.voices is {q} and does not fit the matters", "SELECT value FROM meta WHERE key = 'matter.voices'", ""),
    ("GM8-rumour-towns", "UPDATE meta SET value = CAST(value + 1 AS TEXT) WHERE key = 'matter.rumour_towns'",
     "meta: matter.rumour_towns is {q} and does not fit the matters", "SELECT value FROM meta WHERE key = 'matter.rumour_towns'", ""),
)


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
        conn.executescript(sql)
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
    for case in READER_CASES + READER_CASES_09E:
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
    defs["lost_cause"] = dict(defs["scourge"], number=16)
    out.append("data unknown | lost_cause | %s | %s" % (toml_of("lost_cause", defs["lost_cause"]).replace("\n", "\\n"),
                                                         kind_data_problems(defs)[0]))
    return out


def golden_text(inputs=INPUTS):
    L = ["# P6-09b the great matter: golden values (docs/specs/p6-09b-great-matter.md r3, section 23), re-recorded for",
         "# P6-09e (docs/specs/p6-09e-matter-sides.md r2, section 24: the stage at 0.63.0, schema 38).",
         "# Written by worldgen/tests/reference/p6_09b_matter_reference.py golden, the test writer's reference, from the specs",
         "# alone and from 0.61.0 worlds of game/data (the stage changes no earlier byte). Never regenerate this file from",
         "# the C++ engine to make a test pass. Lines `... PENDING-VALIDATION` are recorded by validation.",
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
    L += grid_golden_lines(parse_grids(GRIDS))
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
    L += reader_golden_lines(base, d, READER_CASES)
    # 23 (slow entry): one witness world per regular kind (L-E25: the widest margin in the calibration's 200 worlds), and a
    # ladder world; each a default world at 1024.
    for seed in WITNESS_SEEDS + LADDER_SEEDS:
        path = os.path.join(SWEEP, "%d.db" % seed)
        if not os.path.exists(path):
            fatal("no witness world %s" % path)
        _w, _res, tables, meta = world_result(path)
        m = tables["matter"][0]
        regular = [n for n, _k, fo, _b, _l, _f in KINDS if not fo]
        if seed in LADDER_SEEDS:
            ok = int(meta["matter.floor"]) == 2
        else:
            ok = m[1] == regular[WITNESS_SEEDS.index(seed)] and int(meta["matter.floor"]) == 0
        if not ok or int(meta["matter.thin"]) or int(meta["matter.widened"]):
            fatal("witness world %d is not the witness it is listed as" % seed)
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


def grid_golden_lines(grids):
    bad = check_grids(grids)
    if bad:
        fatal("grids:\n  " + "\n  ".join(bad))
    L = []
    for g in grids:
        lines, _r = grid_result_lines(g)
        L.append("grid %s lines %d" % (g.name, len(lines)))
        L += ["grid %s %s" % (g.name, l) for l in lines]
    return L


def reader_golden_lines(base, d, cases):
    """Every case must apply to the reader base and the reference's own reader must give the case's message."""
    L = []
    for case in cases:
        got = run_reader_case(base, d, case)
        if got is None or got[0] != got[1]:
            fatal("reader case %s on %s: %r" % (case[0], READER_BASE, got))
        L.append("reader %s | %s | %s" % (case[0], case[1], got[1]))
    return L


def sides_lines(w, res):
    """`sides`: the sides, endings, stances and rumours of every matter of a world, the dark side with its DARK step."""
    out = []
    name = lambda t, i: "%d:%d" % (t, i)   # noqa: E731
    for k, M in enumerate(res.matters):
        out.append("m%d %s \"%s\" two_sided %d sideless %d" % (k + 1, KIND_KEY[M.c["kind"]], M.title, 1 if is_two_sided(M) else 0,
                                                           M.sideless))
        for j, sd in enumerate(M.sides):
            out.append("  side %d rule %d lead %s wants %s %s voice %s opener %s service %s; opposed to side %d%s" % (
                j + 1, sd["rule"], name(*sd["lead"]), WANT_WORDS[sd["want"]], name(sd["wt"], sd["wr"]),
                name(T_FIGURE, sd["voice"]) if sd["voice"] else "-", name(sd["ot"], sd["oref"]), SERVICE_WORDS[sd["service"]],
                first_opposed(M, j + 1), "; DARK step %d, %s" % (M.dark["step"], "contained" if M.dark["contained"] else "at large")
                if sd["rule"] == 11 else "") +
                ("; co-leads %s" % ",".join(name(*q) for q in sd["co"]) if sd["co"] else "") +
                ("; voice borrowed by row %d" % sd["borrow"] if sd["borrow"] else ""))
        for j, x in enumerate(M.endings):
            out.append("  ending %d %s %s gainer %s loser %s seal %d side %d" % (
                j + 1, WANT_WORDS[x["outcome"]], name(x["ot"], x["o"]), name(x["gt"], x["g"]), name(x["lt"], x["l"]), x["seal"],
                x["side"]))
        for j, a in enumerate(M.actors):
            out.append("  actor %d %s %s side %d%s%s" % (
                j + 1, ACTOR_WORDS[a["role"]], name(a["type"], a["ref"]), a["side"],
                " %s %s" % (STANCE_WORDS[a["stance"]], name(a["tt"], a["toward"])) if a["stance"] else "",
                " wants %s %s" % (WANT_WORDS[a["want"]], name(a["wt"], a["wr"])) if a["want"] else "") +
                (" ending %d" % a["ending"] if a["ending"] and not a["side"] else "") +
                (" route %s barred B%d" % (",".join(map(str, a["route"])), a["bar"]) if a.get("bar") else "") +
                (" advocate%s" % (" (step 10)" if a.get("adv") else "") if a.get("advocate") else ""))
        if M.c["kind"] == 6:
            for e, role in M.events:
                out.append("  event e%d role %d step %s" % (e, role, M.event_step.get(e, "held" if role != 2 else 3)))
        for j, r in enumerate(M.rumours):
            out.append("  rumour %d side %d %s at settlement %d points to %s place %d" % (
                j + 1, r["side"], RUMOUR_WORDS[r["source"]], r["town"], name(r["pt"], r["pr"]), r["place"]))
    for r in res.links:
        out.append("link m%d m%d tie %d %d:%d" % r)
    return out


def sides_golden_text(inputs=INPUTS):
    """worldgen/tests/golden/p6-09e-sides.txt (09e 24)."""
    L = ["# P6-09e matter, sides and choice: golden values (docs/specs/p6-09e-matter-sides.md r3, section 24).",
         "# Written by worldgen/tests/reference/p6_09b_matter_reference.py golden, the test writer's reference, from the spec",
         "# alone and from 0.61.0 worlds of game/data (the stage reads no matter table and changes no earlier byte). Never",
         "# regenerate this file from the C++ engine to make a test pass.",
         "constant version " + VERSION, "constant schema %d" % SCHEMA, "constant report_header " + REPORT_HEADER,
         "constant kinds %d" % KIND_COUNT, "constant fields %d" % len(FIELDS), "constant counts %d" % len(COUNT_KEYS),
         "constant meta_keys %d" % len(META_KEYS), "constant tables %d" % len(TABLES)]
    for n, key, fo, base, label, forms in KINDS:
        L.append("kind %d %s floor_only %d base %d label %s | %s" % (n, key, fo, base, label, "|".join(forms)))
    for name, lo, hi, shipped in FIELDS:
        L.append("field %s %d %d %d" % (name, lo, hi, shipped))
    L.append("load_message " + TUNING_LOAD_MESSAGE)
    for k in META_KEYS:
        L.append("meta_key " + k)
    for a in range(1, 13):
        for b in range(a, 13):
            if opposed_wants(a, b):
                L.append("opposed %d %d" % (a, b))
    L.append("words actor " + "|".join(ACTOR_WORDS))
    L.append("words place " + "|".join(PLACE_WORDS))
    L.append("words stance " + "|".join(STANCE_WORDS))
    L.append("words want " + "|".join(WANT_WORDS))
    L.append("words reason " + "|".join(REASON_WORDS))
    L.append("words service " + "|".join(SERVICE_WORDS))
    L.append("words rumour " + "|".join(RUMOUR_WORDS))
    L.append("tables " + " ".join(TABLES))
    for t in TABLES_09E:
        L.append("columns %s %s" % (t, " ".join(TABLE_COLUMNS[t])))
    L += grid_golden_lines(parse_grids(GRIDS_SIDES))
    L.append("reader_base " + READER_BASE)
    d = os.path.join(OUT, "reader-sides", READER_BASE)
    os.makedirs(d, exist_ok=True)
    base = os.path.join(d, "base.db")
    _w, _res, tables, meta = world_result(os.path.join(inputs, READER_BASE + ".db"))
    stamped_copy(os.path.join(inputs, READER_BASE + ".db"), base, tables, meta)
    L += reader_golden_lines(base, d, READER_CASES_09E)
    for name, seed, size in GOLDEN_CASES:
        w, res, tables, meta = world_result(os.path.join(inputs, "%s.db" % name))
        for t in TABLES:
            L.append("world %s table %s %d %s" % (name, t, len(tables[t]), table_hash(tables[t])))
        blk = block_lines(tables, meta)
        L.append("world %s block %d %s" % (name, len(blk), lines_hash(blk)))
        sk = dossier_skeleton(tables, w)
        L.append("world %s dossier_skeleton %d %s" % (name, len(sk), lines_hash(sk)))
        for k in sorted(COUNT_KEYS_09E):
            L.append("world %s meta matter.%s %s" % (name, k, meta["matter." + k]))
        sl = sides_lines(w, res)
        L.append("world %s sides %d %s" % (name, len(sl), lines_hash(sl)))
        for l in sl:
            if l.startswith("  side "):
                L.append("world %s %s" % (name, l.strip()))
            elif not l.startswith(" "):
                L.append("world %s %s" % (name, l))
    L += sides_witness_lines()
    L += r3_witness_lines()
    return "\n".join(L) + "\n"


def sides_witness_ok(what, res, tables, meta):
    """Whether the great matter of a world is the witness `what` names (09e 24, L-E25)."""
    M = res.matters[0]
    mi = lambda k: int(meta["matter." + k])   # noqa: E731
    rules = [sd["rule"] for sd in M.sides]
    n = lambda t: sum(1 for r in tables[t] if r[0] == 1)   # noqa: E731
    if what in KIND_NUM:
        return M.c["kind"] == KIND_NUM[what] and mi("floor") == 0 and mi("side_pass") == 0 and mi("two_sided") == 1
    if what.startswith("rule_"):
        return int(what[5:]) in rules
    if what == "unleash":
        return any(x["outcome"] == 12 for x in M.endings)
    if what == "dark_step_4":
        return mi("dark") == 1 and M.dark["step"] == 4
    if what == "side_pass":
        return mi("side_pass") == 1 and mi("two_sided") == 1
    if what == "rumour_rich":
        return mi("rumour_towns") >= RUMOUR_RICH_MIN
    if what == "ladder":
        return mi("floor") == 2
    if what == "poorest":
        return (mi("thin") == 0 and mi("widened") == 0 and mi("two_sided") == 1 and mi("sides") == POOREST["sides"]
                and mi("voices") == POOREST["voices"] and mi("endings") == POOREST["endings"]
                and mi("rumour_towns") == POOREST["rumour_towns"] and n("matter_place") == POOREST["places"]
                and n("matter_key") == POOREST["keys"] and n("matter_event") == POOREST["events"])
    fatal("no witness rule for %s" % what)


# 09e 24.1 (r3), the witness worlds of round 2: the critic's seeds, each with the fact it shows. Seed 187 (F1, B2) has
# its line since lead ruling L-E32: the holder of a claim the corruption caused is kept off the cult's side. It is
# the last line, so that the twelve lines of part 4 keep their order.
R3_WITNESSES = (("bar_loser", 15), ("bar_wronged", 22), ("bar_wronged", 70), ("bar_wronged", 119), ("parted", 56),
                ("cast_out", 70), ("merged", 183), ("merged", 21), ("advocate", 14), ("voice", 42), ("k6_wars", 60),
                ("k6_wars", 87), ("bar_wronged", 187))


def r3_witness_fact(what, w, res, tables):
    """The actor a witness is about, as (type, id), and its two numbers x, y (the head of the C++ slow case says what
    they are); None when the world is no witness of `what`."""
    M = res.matters[0]
    lead_seqs = {M.seq_of(q) for sd in M.sides for q in [sd["lead"]] + sd["co"]}
    dark = [k + 1 for k, sd in enumerate(M.sides) if sd["rule"] == 11]
    if what == "bar_loser":
        for a in M.actors:
            r = realm_of(w, (a["type"], a["ref"]))
            if a.get("bar") == 1 and a["side"] == 0 and a["type"] == T_CIV and all(
                    (x["lt"], x["l"]) == (T_CIV, r) for x in M.endings if x["side"]):
                fav = M.endings[a["ending"] - 1] if a["ending"] else None
                if fav is None or (fav["lt"], fav["l"]) != (T_CIV, r):
                    return (a["type"], a["ref"]), len(M.sides), 0
    if what == "bar_wronged":
        for a in M.actors:
            if a.get("bar") == 2 and a["type"] == T_CIV and a["side"] != a["route"][0] and a["side"] not in dark:
                return (a["type"], a["ref"]), a["route"][0], 0
    if what == "parted":
        for a in M.actors:
            if a["type"] != T_CIV or M.seq_of((a["type"], a["ref"])) in lead_seqs:
                continue
            for k, sd in enumerate(M.sides):
                o = sd["lead"]
                got = parting(w, a["ref"], o[1]) if o[0] == T_CIV and o[1] != a["ref"] else None
                if got and got[1] == a["ref"] and a["side"] != k + 1:
                    return (a["type"], a["ref"]), k + 1, 0
    if what == "cast_out" and M.c["st"] == T_ARTIFACT:
        k = cast_out(w, M.c["sid"])
        a = next((b for b in M.actors if (b["type"], b["ref"]) == (T_CIV, k)), None) if k else None
        if a and (a["want"], a["wt"], a["wr"]) == (W_DESTROY, T_ARTIFACT, M.c["sid"]) and all(
                sd["want"] == W_DESTROY for sd in M.sides if sd["lead"] == (T_CIV, k)):
            return (T_CIV, k), a["side"], 0
    if what == "merged":
        for k, sd in enumerate(M.sides):
            if sd["co"]:
                return sd["co"][0], k + 1, len(sd["co"])
    if what == "advocate":
        for a in M.actors:
            x = M.endings[a["ending"] - 1] if a["ending"] else None
            if x and x["outcome"] == W_RECONCILE and x["side"] == 0 and a["side"] == 0 and a["type"] == T_CIV and \
                    w.naming(("ally_refused",), "ally", a["ref"]):
                return (a["type"], a["ref"]), a["ending"], 0
    if what == "voice" and M.sides:
        sd = M.sides[0]
        t, i = sd["lead"]
        if sd["borrow"] in (2, 3) and sd["voice"] and t == T_FACTION and w.factions[i]["kind"] == 3 and \
                realm_of(w, (T_FIGURE, sd["voice"])) == realm_of(w, (t, i)) != 0:
            return (T_FIGURE, sd["voice"]), 1, sd["borrow"]
    if what == "k6_wars" and M.c["kind"] == 6 and M.c["info"].get("foe"):
        W = sorted(M.c["info"]["W"])
        stored = {r[1] for r in tables["matter_event"] if r[0] == 1}
        wars = [e for e in W if w.kind(e) == "war_declared"]
        end = next((e for e in W if wars and e > wars[-1] and w.kind(e) in WAR_ENDS), 0)
        if wars and end and wars[-1] in stored and end in stored and len(stored) >= 6:
            return M.sides[0]["lead"], wars[-1], end
    return None


def r3_witness_lines():
    """`r3_witness <what> <seed> kind <key> actor <t>:<id> side <s> stance <n> want <n> ending <n> x <a> y <b>`: default
    worlds at 1024 of the calibration; the stored row of the actor the witness is about."""
    L, seen = [], {}
    for what, seed in R3_WITNESSES:
        path = os.path.join(SWEEP, "%d.db" % seed)
        if not os.path.exists(path):
            fatal("no witness world %s" % path)
        if seed not in seen:
            seen[seed] = world_result(path)
        w, res, tables, _meta = seen[seed]
        got = r3_witness_fact(what, w, res, tables)
        if got is None:
            fatal("seed %d is no witness of %s" % (seed, what))
        (t, i), x, y = got
        a = next(r for r in tables["matter_actor"] if r[0] == 1 and (r[3], r[4]) == (t, i))
        L.append("r3_witness %s %d kind %s actor %d:%d side %d stance %d want %d ending %d x %d y %d" % (
            what, seed, KIND_KEY[tables["matter"][0][1]], t, i, a[6], a[7], a[10], a[13], x, y))
    return L


def sides_witness_lines():
    """`sides_witness <what> <seed> kind <key> floor <f> side_pass <p> sides <n> endings <n> voices <n> dark <d> rumours <n>
    rumour_towns <n> places <n> keys <n> events <n> score <S> title <title>`: default worlds at 1024 of the calibration."""
    L, seen = [], {}
    for what, seed in SIDES_WITNESSES:
        path = os.path.join(SWEEP, "%d.db" % seed)
        if not os.path.exists(path):
            fatal("no witness world %s" % path)
        if seed not in seen:
            seen[seed] = world_result(path)
        _w, res, tables, meta = seen[seed]
        if not sides_witness_ok(what, res, tables, meta):
            fatal("seed %d is no witness of %s" % (seed, what))
        m = tables["matter"][0]
        n = lambda t: sum(1 for r in tables[t] if r[0] == 1)   # noqa: E731
        L.append("sides_witness %s %d kind %s floor %s side_pass %s sides %s endings %s voices %s dark %s rumours %s "
                 "rumour_towns %s places %d keys %d events %d score %d title %s" % (
                     what, seed, KIND_KEY[m[1]], meta["matter.floor"], meta["matter.side_pass"], meta["matter.sides"],
                     meta["matter.endings"], meta["matter.voices"], meta["matter.dark"], meta["matter.rumours"],
                     meta["matter.rumour_towns"], n("matter_place"), n("matter_key"), n("matter_event"), m[4], m[7]))
    return L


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
            if skeleton_of_text(dos) != dossier_skeleton(tables, w):
                diffs.append("dossier skeleton differs:\n  world     %r\n  reference %r" % (skeleton_of_text(dos), dossier_skeleton(tables, w)))
    else:
        tun, data = shipped_tuning(), shipped_kind_data()
        res = derive(w, tun, data)
        tables, meta = tables_of(w, res, data), meta_of(tun, res)
        d = out_dir or os.path.join(OUT, "check", os.path.basename(path))
        diffs += ["reader case " + p for p in reader_check(path, d)]
    diffs += ["invariant " + p for p in invariants(w, tun, data, tables, meta, res.cands, adv=advocate_rows(res)) +
              invariants_r3(w, tun, data, res, tables)]
    for dline in diffs:
        print(dline)
    print("%s: %d differences (%s world; great matter %s, floor %d, %d lesser)" % (
        path, len(diffs), VERSION if w.ran() else "earlier", KIND_KEY.get(counts_of(res)["kind"], "none"), res.floor,
        max(0, len(res.matters) - 1)))
    return len(diffs)


def pq(xs, q):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, len(xs) * q // 100)] if xs else 0


def old_kinds(directory, pattern, seeds):
    """The kind of the stored great matter of each world (a 0.62.0 world of schema 37 holds the tables of 09b)."""
    out = {}
    for s in seeds:
        conn = sqlite3.connect("file:%s?mode=ro" % os.path.join(directory, pattern % s), uri=True)
        try:
            row = conn.execute("SELECT kind FROM matter WHERE id = 1").fetchone()
            if row:
                out[s] = row[0]
        except sqlite3.Error:
            pass
        finally:
            conn.close()
    return out


def side_richness(M):
    return len(M.sides) + len(M.endings) + sum(1 for sd in M.sides if sd["voice"]) + sum(1 for a in M.actors if a["stance"])


def census_09e(rows, share):
    """09e 23: the rows MS1 to MS16 (MS13 and MS14 are validation's)."""
    n = len(rows)
    G = [(r[0], r[1], r[2], r[2].matters[0]) for r in rows if r[2].matters]
    desc = lambda s, M: "seed %d \"%s\" (%s, %s)" % (s, M.title, KIND_KEY[M.c["kind"]], STATE_WORDS[M.c["state"]])   # noqa: E731
    fails = {}

    def fail(ms, cond):
        if cond:
            fails[ms] = True
    two = [g for g in G if g[3].two_sided]
    one = [g for g in G if not g[3].two_sided]
    only_dark = [g for g in two if not is_two_sided(g[3], without_rule=11)]
    sp = sum(r[2].side_pass for r in rows)
    print("MS1 two-sided: %s; side_pass 1: %s; two-sided only through the dark side: %s%s" % (
        share(len(two)), share(sp), share(len(only_dark)), "".join("\n  one-sided: " + desc(g[0], g[3]) for g in one)))
    fail("MS1", 100 * len(two) < 95 * n or len(one) > 10)
    en = [len(g[3].endings) for g in G]
    print("MS2 endings of matter 1: median %d, min %d, max %d; by count %s" % (
        pq(en, 50), min(en), max(en), ", ".join("%d: %d" % (k, en.count(k)) for k in sorted(set(en)))))
    fail("MS2", pq(en, 50) < 3 or min(en) < 2)
    v2 = [g for g in G if len(g[3].sides) >= 2 and all(sd["voice"] for sd in g[3].sides[:2])]
    nov = [g for g in G if not any(sd["voice"] for sd in g[3].sides)]
    sl = [g for g in G if g[3].sideless or not any(sd["ot"] for sd in g[3].sides)]
    print("MS3 voices: each of the first two sides has a voice: %s; no voice at all: %s%s; sideless: %d" % (
        share(len(v2)), share(len(nov)), "".join("\n  no voice: " + desc(g[0], g[3]) for g in nov), len(sl)))
    fail("MS3", 100 * len(v2) < 90 * n or sl)
    wit = [a for g in G for a in g[3].actors if a["role"] == WITNESS]
    w0 = sum(1 for a in wit if a["stance"] == 0)
    unc = [g for g in G if any(a["side"] == 0 and (a["type"] == T_CIV or (a["type"] == T_FACTION and g[1].factions[a["ref"]]["kind"] == 3))
                               for a in g[3].actors)]
    print("MS4 stances: witness rows with stance 0: %d of %d (%d%%); an uncommitted realm or order: %s" % (
        w0, len(wit), 100 * w0 // max(1, len(wit)), share(len(unc))))
    fail("MS4", 4 * w0 > len(wit) or 2 * len(unc) < n)
    first = [g[3].c["kind"] for g in G]
    reg = [k for k in range(1, KIND_COUNT + 1) if k not in FLOOR_KINDS]
    horrors = [g for g in G if g[3].c["kind"] in (1, 2, 5)]
    print("MS5 kinds: the largest share %s (%s); regular kinds in at least 2%%: %d of 13; realm_besieged %s, old_enmity %s; "
          "blighted_land %s; scourge + horror_awake + horror_sealed %s, two-sided of them %d" % (
              share(max(first.count(k) for k in reg)), KIND_KEY[max(reg, key=lambda k: first.count(k))],
              sum(1 for k in reg if 100 * first.count(k) >= 2 * n), share(first.count(14)), share(first.count(15)),
              share(first.count(11)), share(len(horrors)), sum(1 for g in horrors if g[3].two_sided)))
    fail("MS5", any(100 * first.count(k) > 30 * n for k in reg) or sum(1 for k in reg if 100 * first.count(k) >= 2 * n) < 10 or
         100 * first.count(14) < 2 * n or 100 * first.count(15) < 2 * n or first.count(11) < 1)
    newest = [(max(g[1].events[e]["year"] for e, _r in g[3].events), g[0]) for g in G]
    oldw = [x for x, g in zip(newest, G) if x[0] < g[1].E - 500]
    om = min(newest)
    print("MS6 recency: newest stored event older than E - 500: %s; the oldest: seed %d (year %d of %d)" % (
        share(len(oldw)), om[1], om[0], next(g[1].E for g in G if g[0] == om[1])))
    fail("MS6", 100 * len(oldw) > 10 * n)
    nd = [(score_terms_09e(g[1], g[3].c)[0], g[0]) for g in G]
    sc5 = [(d, s) for (d, s), g in zip(nd, G) if g[3].c["kind"] == 5 and d < 500]
    print("MS7 deaths: n_d of matter 1 median %d; scourge great matters with under 500 dead: %d; the fewest dead: %d (seed %d)" % (
        pq([d for d, _s in nd], 50), len(sc5), min(nd)[0], min(nd)[1]))
    fail("MS7", len(sc5) > 5)
    keys = [k for g in G for k in g[3].keys]
    no15 = [g for g in G if not any(k["reason"] <= 5 for k in g[3].keys)]
    r8 = sum(1 for k in keys if k["reason"] == 8)
    print("MS8 keys: worlds with no key of reason 1 to 5: %s; keys of reason 8: %d of %d (%d%%); by reason %s" % (
        share(len(no15)), r8, len(keys), 100 * r8 // max(1, len(keys)),
        "/".join(str(sum(1 for k in keys if k["reason"] == j)) for j in range(1, 9))))
    fail("MS8", 100 * len(no15) > 10 * n or 100 * r8 > 15 * len(keys))
    full = [sum(1 for M in r[2].matters[1:] if len(M.events) >= 3) for r in rows]
    withfull = [r for r, f in zip(rows, full) if f]
    linked = [r for r in withfull if any(l[0] == 1 and len(r[2].matters[l[1] - 1].events) >= 3 for l in r[2].links)]
    bare = [r for r, f in zip(rows, full) if not f and not r[2].matters[0].two_sided]
    print("MS9 full lesser matters: median %d; at least one: %s; of those with a link to matter 1: %d of %d (%d%%); none and "
          "one-sided: %s" % (pq(full, 50), share(len(withfull)), len(linked), len(withfull),
                             100 * len(linked) // max(1, len(withfull)), [r[0] for r in bare]))
    fail("MS9", pq(full, 50) < 2 or 100 * len(withfull) < 90 * n or 100 * len(linked) < 80 * len(withfull) or bare)
    st = [g[3].c["state"] for g in G]
    print("MS10 state: at large %s, contained %s, unredressed %s" % tuple(share(st.count(k)) for k in (1, 2, 3)))
    fail("MS10", any(100 * st.count(k) < 15 * n for k in (1, 2, 3)))
    titles = [g[3].title for g in G]
    dup = sorted({t for t in titles if titles.count(t) > 1})
    print("MS11 titles: repeated %s; title_fallback worlds %d" % (dup, sum(1 for r in rows if int(r[4]["matter.title_fallback"]))))
    fail("MS11", dup or any(int(r[4]["matter.title_fallback"]) for r in rows))
    sr = [(side_richness(g[3]), g[0]) for g in G]
    p = min(sr)
    g = next(g for g in G if g[0] == p[1])
    M = g[3]
    print("MS12 side richness: median %d; poorest %d: %s: sides %d (%s), voices %d, endings %d (%s), actors with a stance %d" % (
        pq([x for x, _s in sr], 50), p[0], desc(g[0], M), len(M.sides),
        ", ".join("%d:%s" % (sd["rule"], WANT_WORDS[sd["want"]]) for sd in M.sides), sum(1 for sd in M.sides if sd["voice"]),
        len(M.endings), ", ".join(WANT_WORDS[x["outcome"]] for x in M.endings), sum(1 for a in M.actors if a["stance"])))
    fail("MS12", min(en) < 2 or sl)
    for s in (124, 13, 34, 160, 14, 125, 123):
        g = next((g for g in G if g[0] == s), None)
        if g:
            print("MS13 %s S %d sides %s" % (desc(s, g[3]), g[3].c["S"],
                                             ", ".join("%d:%s" % (sd["rule"], WANT_WORDS[sd["want"]]) for sd in g[3].sides)))
    k4 = [g for g in G if g[3].c["kind"] in (1, 2, 3, 5)]
    dk = [g for g in k4 if g[3].dark]
    steps = [g[3].dark["step"] for g in dk]
    cult = sum(1 for g in dk if g[3].dark["lead"][0] == T_FACTION)
    un1 = [g for g in G if any(x["outcome"] == W_UNLEASH for x in g[3].endings)]
    unany = [r for r in rows if any(x["outcome"] == W_UNLEASH for M in r[2].matters for x in M.endings)]
    dkany = [r for r in rows if any(M.dark for M in r[2].matters)]
    dvoice = sum(1 for g in dk for sd in g[3].sides if sd["rule"] == 11 and sd["voice"])
    print("MS15 the dark line: great matters of kind 1, 2, 3 or 5: %s; with a dark side: %d (%d%% of them); by step 1/2/3/4: %s; "
          "lead a cult %d, an evil realm %d; resting on step 4 alone (L-E3): %d; with a voice: %d; unleash ending in matter 1: %s; "
          "in any matter: %s; a dark side in any matter: %s" % (
              share(len(k4)), len(dk), 100 * len(dk) // max(1, len(k4)), "/".join(str(steps.count(j)) for j in (1, 2, 3, 4)),
              cult, len(dk) - cult, steps.count(4), dvoice, share(len(un1)), share(len(unany)), share(len(dkany))))
    print("  dark sides (matter 1): %s" % ", ".join("%d:s%d:%s" % (g[0], g[3].dark["step"], WANT_WORDS[g[3].dark["want"][0]]) for g in dk))
    print("  unleash in matter 1: seeds %s" % [g[0] for g in un1])
    lesser_steps = [M.dark["step"] for r in rows for M in r[2].matters[1:] if M.dark]
    print("  dark sides of lesser matters by step 1/2/3/4: %s" % "/".join(str(lesser_steps.count(j)) for j in (1, 2, 3, 4)))
    rt = [(len({x["town"] for x in g[3].rumours}), g[0]) for g in G]
    norum = [(g[0], j + 1) for g in G for j, sd in enumerate(g[3].sides)
             if sd["ot"] and not any(x["side"] == j + 1 for x in g[3].rumours)]
    per_side = [sum(1 for x in g[3].rumours if x["side"] == j + 1) for g in G for j, sd in enumerate(g[3].sides) if sd["ot"]]
    src = [x["source"] for g in G for x in g[3].rumours]
    low = [(c, s) for c, s in rt if c < 2]
    print("MS16 rumours: sides with an opener and no rumour settlement: %s; rumour_towns >= 2: %s; median %d, min %d (seed %d); "
          "rows per side with an opener 0/1/2/3: %s; rows by source 1/2/3: %s" % (
              norum, share(sum(1 for c, _s in rt if c >= 2)), pq([c for c, _s in rt], 50), min(rt)[0], min(rt)[1],
              "/".join(str(per_side.count(j)) for j in range(4)), "/".join(str(src.count(j)) for j in (1, 2, 3))))
    for c, s in low:
        g = next(g for g in G if g[0] == s)
        print("  rumour_towns %d: %s; standing settlements %d" % (c, desc(s, g[3]), sum(1 for u in g[1].towns if stands(g[1], u))))
    fail("MS16", norum or 100 * sum(1 for c, _s in rt if c >= 2) < 99 * n or len(low) > 2)
    print("targets missed: %s" % (", ".join(sorted(fails, key=lambda m: int(m[2:]))) or "none"))


def ent_name(w, t, i):
    src = {T_RACE: w.races, T_GOD: w.gods, T_CIV: w.civs, T_FIGURE: w.figures, T_FACTION: w.factions, T_MONSTER: w.monsters,
           T_ARTIFACT: w.artifacts, T_TOWN: w.towns, T_REGION: w.regions}.get(t)
    nm = src[i]["name"] if src and i in src else ""
    return "%s (%d:%d)" % (nm, t, i) if nm else "%d:%d" % (t, i)


def losers_favoured(w, actors, endings, special):
    """The actor rows that favour an ending naming them or their realm the loser: (seq, is special)."""
    out = []
    for a in actors:
        if a[13]:
            e = endings[a[13] - 1]
            r = realm_of(w, (a[3], a[4]))
            if e[8] and ((e[7], e[8]) == (a[3], a[4]) or (r and (e[7], e[8]) == (T_CIV, r))):
                out.append((a[1], a[1] in special))
    return out


R3_NAMED = (15, 22, 56, 70, 119, 187, 0, 4, 45, 47, 89, 109, 151, 195, 183, 21, 14, 42, 60, 87, 133, 122, 160)


def matter_summary(w, M):
    fav = lambda j: [ent_name(w, a["type"], a["ref"]) for a in M.actors if a["ending"] == j + 1]   # noqa: E731
    return "sides %d [%s]; voices %d; endings %d [%s]; events %d; uncommitted realms and orders %d" % (
        len(M.sides), "; ".join("%s%s wants %s" % (ent_name(w, *sd["lead"]),
                                                   " with " + ", ".join(ent_name(w, *q) for q in sd["co"]) if sd["co"] else "",
                                                   WANT_WORDS[sd["want"]]) for sd in M.sides),
        sum(1 for sd in M.sides if sd["voice"]), len(M.endings),
        "; ".join("%s favoured by %d" % (WANT_WORDS[x["outcome"]], len(fav(j))) for j, x in enumerate(M.endings)),
        len(M.events), sum(1 for a in M.actors if a["side"] == 0 and a["type"] in (T_CIV, T_FACTION)))


def census_r3(rows, share, old_mod):
    """09e 23.2: MS17 to MS22 and the worlds named there. `rows` as in census (the stored tables of each world are
    round 1's, w.stored); old_mod is the reference of round 1 (invariant 28), or None."""
    n = len(rows)
    tun, data = shipped_tuning(), shipped_kind_data()
    of = lambda tb, t, mid: [r for r in tb[t] if r[0] == mid]   # noqa: E731
    # MS17
    bars, lose_new, lose_old, lose_special, dead_wants = {}, [], [], [], 0
    for s, w, res, tables, meta, _b in rows:
        for k, M in enumerate(res.matters):
            mid = k + 1
            for a in M.actors:
                if a.get("bar"):
                    key = (a["bar"], "another side" if a["side"] else "uncommitted", "great" if mid == 1 else "lesser")
                    bars[key] = bars.get(key, 0) + 1
                if a["side"] == 0 and a["want"] and a["type"] == T_FIGURE and not alive(w, a["ref"]):
                    dead_wants += 1
            special = {M.seq_of(q) for sd in M.sides for q in [sd["lead"]] + sd["co"]} | \
                {M.seq_of((T_FIGURE, sd["voice"])) for sd in M.sides if sd["voice"]} | \
                {j + 1 for j, a in enumerate(M.actors) if a["type"] == T_GOD}
            for seq, sp in losers_favoured(w, of(tables, "matter_actor", mid), of(tables, "matter_ending", mid), special):
                (lose_special if sp else lose_new).append((s, mid, seq))
        if w.stored:
            for m in w.stored["matter"]:
                for seq, _sp in losers_favoured(w, of(w.stored, "matter_actor", m[0]), of(w.stored, "matter_ending", m[0]), set()):
                    lose_old.append((s, m[0], seq))
    wl = lambda L, great: len({x[0] for x in L if (x[1] == 1) or not great})   # noqa: E731
    print("MS17 no actor against the record: an actor (no lead, co-lead, voice, god) favours an ending naming it or its realm "
          "the loser: great matter of %d worlds, some matter of %d (round 1, all rows: %d and %d); leads, co-leads and voices "
          "whose own ending names them or their realm the loser: %d rows in %d worlds %s" % (
              wl(lose_new, True), wl(lose_new, False), wl(lose_old, True), wl(lose_old, False), len(lose_special),
              len({x[0] for x in lose_special}), sorted({x[0] for x in lose_special})[:30]))
    print("  actors the bars moved, (bar, became, matter): %s" % ", ".join("B%d %s %s: %d" % (k + (v,)) for k, v in sorted(bars.items())))
    print("  dead figures given a want by 10.1 (reading T-33; L-E34 wants 0): %d rows" % dead_wants)
    # L-E32: what the wider V+ moved, and the two points of reading (T-37)
    vp = dict(r3=[], inX=[], claims=[])
    b2new = []
    both, both_norow = [], []
    for s, w, res, tables, meta, _b in rows:
        for k, M in enumerate(res.matters):
            if M.c["kind"] in (1, 2, 3, 5):
                now = victims_plus(w, M)
                for rd in vp:
                    if victims_plus(w, M, rd) != now:
                        vp[rd].append("%d:m%d" % (s, k + 1))
                old = victims_plus(w, M, "r3")
                for a in M.actors:
                    r = realm_of(w, (a["type"], a["ref"]))
                    if a.get("bar") == 2 and r in now and r not in old:
                        b2new.append("%d:m%d %s" % (s, k + 1, ent_name(w, a["type"], a["ref"])))
            for a in M.actors:
                if a.get("both"):
                    both.append("%d:m%d %s" % (s, k + 1, ent_name(w, a["type"], a["ref"])))
                    ps = M.ctx["parties"]
                    if len(ps) == 2 and not all(joined(w, "alliance", a["ref"], q) or joined(w, "trade", a["ref"], q) for q in ps):
                        both_norow.append("%d:m%d" % (s, k + 1))
    print("  L-E32: matters whose V+ is wider than spec r3's: %d (great: %d); actors of V+ only by L-E32 that B2 moved: %d %s" % (
        len(vp["r3"]), sum(1 for x in vp["r3"] if x.endswith(":m1")), len(b2new), b2new))
    print("    reading T-37: V+ differs when the caused event must itself be in X: %d matters %s; when a "
          "claim_settlements counts as a claim: %d matters %s" % (len(vp["inX"]), vp["inX"], len(vp["claims"]), vp["claims"]))
    print("  L-E33: realms allied to the leads of two opposed sides, uncommitted: %d %s; of them in a K8 or K15 matter "
          "without an alliance or trade row to both parties (no candidate of 10.3 list 2): %d %s" % (
              len(both), both, len(both_norow), both_norow))
    for s, w, res, tables, meta, _b in rows:
        if s in R3_NAMED[:14]:
            M = res.matters[0]
            got = ["%s: %s%s, route %s, B%d -> %s%s" % (
                ent_name(w, a["type"], a["ref"]), STANCE_WORDS[a["stance"]], " " + ent_name(w, a["tt"], a["toward"]) if a["stance"] else "",
                a["route"], a["bar"], "side %d" % a["side"] if a["side"] else "uncommitted",
                ", wants %s %s" % (WANT_WORDS[a["want"]], ent_name(w, a["wt"], a["wr"])) if a["want"] else "")
                for a in M.actors if a.get("bar")]
            print("  seed %d \"%s\" (%s): %s" % (s, M.title, KIND_KEY[M.c["kind"]], " | ".join(got) or "no actor of the great matter was barred"))
            print("    " + matter_summary(w, M))
    k4 = [(s, M.c["sid"]) for s, w, res, _t, _m, _b in rows for M in res.matters if M.c["kind"] == 4 and
          w.naming(("artifact_cast_out",), "artifact", M.c["sid"])]
    k3k = [(s, k + 1) for s, w, res, _t, _m, _b in rows for k, M in enumerate(res.matters) if M.c["kind"] == 3 and cast_out(w, M.c["sid"])]
    print("  K4 subjects with an artifact_cast_out: %s; K3 matters with a caster-out K(a): %d (great: seeds %s)" % (
        k4, len(k3k), [s for s, mid in k3k if mid == 1]))
    # MS18
    dup, dup_allied, merged, guarded = [], [], [], []
    for s, w, res, tables, meta, _b in rows:
        M = res.matters[0]
        X = set(M.c["X"])
        seen = False
        for i, x in enumerate(M.endings):
            for y in M.endings[i + 1:]:
                if (x["outcome"], x["ot"], x["o"]) == (y["outcome"], y["ot"], y["o"]):
                    seen = True
                    if x["g"] and y["g"] and allied(w, X, (y["gt"], y["g"]), (x["gt"], x["g"])):
                        dup_allied.append(s)
        if seen:
            dup.append(s)
        if any(sd["co"] for sd in M.sides):
            merged.append(s)
        if M.guarded:
            guarded.append(s)
    allm = sum(1 for r in rows for M in r[2].matters if any(sd["co"] for sd in M.sides))
    print("MS18 duplicate endings (great matters): two endings of one outcome and object: %d worlds %s; of them with allied "
          "gainers: %d %s; a merged side: %d great matters %s (%d matters in all); kept apart by the guard alone: %s" % (
              len(dup), dup, len(set(dup_allied)), sorted(set(dup_allied)), len(merged), merged, allm, guarded))
    # MS19
    unf, tot = {}, {}
    for s, w, res, tables, meta, _b in rows:
        M = res.matters[0]
        for j, x in enumerate(M.endings):
            tot[x["outcome"]] = tot.get(x["outcome"], 0) + 1
            if not any(a["ending"] == j + 1 for a in M.actors):
                unf.setdefault(x["outcome"], []).append(s)
    # MS19 as lead ruling L-E36 restated it: of the unfavoured reconcile and destroy endings, those with a stored
    # candidate of 10.3 (expected 0: every one has an advocate) and those with none
    for oc in (W_RECONCILE, W_DESTROY):
        none, some = [], []
        for s, w, res, tables, meta, _b in rows:
            M = res.matters[0]
            voices = {(T_FIGURE, sd["voice"]) for sd in M.sides if sd["voice"]}
            for j, x in enumerate(M.endings):
                if x["outcome"] != oc or x["side"] or any(a["ending"] == j + 1 for a in M.actors):
                    continue
                cs = advocate_candidates(w, M, x, M.ctx["parties"])
                if not cs:
                    none.append(s)
                    continue
                why = []
                for p in cs:
                    a = next((b for b in M.actors if (b["type"], b["ref"]) == p), None)
                    if p in M.ctx["lead_side"]:
                        why.append("%s leads side %d" % (ent_name(w, *p), M.ctx["lead_side"][p]))
                    elif p in voices:
                        why.append("%s is a voice" % ent_name(w, *p))
                    elif a is not None:
                        why.append("%s is an actor, side %d, wants %s%s" % (ent_name(w, *p), a["side"], WANT_WORDS[a["want"]],
                                                                         ", advocate of ending %d" % a["advocate"] if a.get("advocate") else ""))
                    else:
                        tmp = dict(role=WITNESS, type=p[0], ref=p[1])
                        st = actor_stance(w, M, tmp, M.ctx["targets"], M.ctx["voice_of"], M.ctx["colead_of"])
                        side, _r, bar = place_on_route(w, M, p, st[0], (st[1], st[2]), M.side_of)
                        tmp.update(stance=st[0], tt=st[1], toward=st[2])
                        why.append("%s is no actor: %s, side %d, wants %s" % (ent_name(w, *p), STANCE_WORDS[st[0]], side,
                                                                           WANT_WORDS[want_of(w, M, tmp, M.ctx)[0]]))
                some.append("seed %d ending %d: %s" % (s, j + 1, "; ".join(why)))
        print("MS19 (L-E36) %s endings of great matters favoured by no one: with a stored candidate %d (expected 0), with "
              "none %d %s%s" % (WANT_WORDS[oc], len(some), len(none), none, "".join("\n    " + x for x in some)))
    adv_rows = sum(1 for r in rows for a in r[2].matters[0].actors if a.get("advocate"))
    adv_added = sum(1 for r in rows for a in r[2].matters[0].actors if a.get("adv"))
    print("MS19 endings of great matters favoured by no one: %d of %d; by outcome %s; reconcile %d of %d; destroy in %d great "
          "matters; advocates by 10.3: %d (rows added by step 10: %d)" % (
              sum(len(v) for v in unf.values()), sum(tot.values()),
              ", ".join("%s %d/%d" % (WANT_WORDS[k], len(unf.get(k, [])), tot[k]) for k in sorted(tot)),
              len(unf.get(W_RECONCILE, [])), tot.get(W_RECONCILE, 0), len(set(unf.get(W_DESTROY, []))), adv_rows, adv_added))
    # MS20
    nov = []
    borrowed = {}
    for s, w, res, tables, meta, _b in rows:
        M = res.matters[0]
        for sd in M.sides:
            if sd["borrow"]:
                borrowed[sd["borrow"]] = borrowed.get(sd["borrow"], 0) + 1
        if M.sides and not M.sides[0]["voice"]:
            sd = M.sides[0]
            t, i = sd["lead"]
            why = "a %s lead" % {T_GOD: "god", T_MONSTER: "monster", T_RACE: "race"}.get(t, "?")
            if t == T_FACTION and w.factions[i]["kind"] == 3:
                why = "order: S(o) %d, civ %d (live %d); its ruler %s" % (serves(w, i), w.factions[i]["civ"], live(w, w.factions[i]["civ"]),
                                                                        "speaks for another side" if any(
                                                                            x["voice"] and x["voice"] in (ruler_at_e(w, serves(w, i)), ruler_at_e(w, w.factions[i]["civ"]))
                                                                            for x in M.sides) else "is none or dead")
            elif t == T_FACTION:
                why = "cult: host realm %d" % cult_host(w, i)
            elif t == T_CIV:
                why = "realm without a living ruler"
            elif t == T_FIGURE:
                why = "figure already the voice of another side"
            nov.append("seed %d: %s (%s)" % (s, ent_name(w, t, i), why))
    v2 = sum(1 for r in rows if len(r[2].matters[0].sides) >= 2 and all(sd["voice"] for sd in r[2].matters[0].sides[:2]))
    print("MS20 the first side has no voice: %d great matters; borrowed voices of great matters by row 1/2/3/4: %s; MS3 again: "
          "both first sides voiced in %s%s" % (len(nov), "/".join(str(borrowed.get(j, 0)) for j in (1, 2, 3, 4)), share(v2),
                                              "".join("\n  " + x for x in nov)))
    # MS21
    k6 = [(s, w, M) for s, w, res, _t, _m, _b in rows for M in res.matters[:1] if M.c["kind"] == 6]
    ev = sorted(len(M.events) for _s, _w, M in k6)
    print("MS21 last refuges (great): %d; stored events %s; fewer than 6: %d; median %d; no foe: seeds %s; a foe and no "
          "war_declared in W: seeds %s; a foe and W empty: seeds %s" % (
              len(k6), ["%d:%d" % (s, len(M.events)) for s, _w, M in k6], sum(1 for x in ev if x < 6), pq(ev, 50),
              [s for s, _w, M in k6 if not M.c["info"].get("foe")],
              [s for s, w, M in k6 if M.c["info"].get("foe") and not any(w.kind(e) == "war_declared" for e in M.c["info"]["W"])],
              [s for s, _w, M in k6 if M.c["info"].get("foe") and not M.c["info"]["W"]]))
    # the poorest world by sides + voices + endings + places + keys + events (calibration 5.3; the `poorest` witness)
    sums = []
    for s, w, res, tables, meta, _b in rows:
        n = lambda t: sum(1 for r in tables[t] if r[0] == 1)   # noqa: E731
        parts = (int(meta["matter.sides"]), int(meta["matter.voices"]), int(meta["matter.endings"]), n("matter_place"),
                 n("matter_key"), n("matter_event"))
        sums.append((sum(parts), s, parts, int(meta["matter.rumour_towns"]), tables["matter"][0][7]))
    sums.sort()
    print("poorest by sides + voices + endings + places + keys + events: %s" % "; ".join(
        "seed %d sum %d %s rumour_towns %d \"%s\"" % (s, t, "/".join(str(v) for v in p), rt, title) for t, s, p, rt, title in sums[:6]))
    # MS22 and invariant 28
    moved, sidesmoved, twomoved, inv28 = [], [], [], []
    for s, w, res, tables, meta, _b in rows:
        M = res.matters[0]
        if w.stored and w.stored.get("matter"):
            m0 = w.stored["matter"][0]
            if (m0[1], m0[5], m0[6]) != (M.c["kind"], M.c["st"], M.c["sid"]):
                moved.append("seed %d: %s %d:%d -> %s %d:%d" % (s, KIND_KEY[m0[1]], m0[5], m0[6], KIND_KEY[M.c["kind"]], M.c["st"], M.c["sid"]))
            ns = sum(1 for q in w.stored["matter_side"] if q[0] == 1)
            if ns != len(M.sides):
                sidesmoved.append("%d: %d->%d" % (s, ns, len(M.sides)))
            if w.meta.get("matter.two_sided") != meta["matter.two_sided"]:
                twomoved.append(s)
        if old_mod is not None:
            key = lambda c: (c["kind"], c["st"], c["sid"], c["state"], c["S"], pkey(c["heart"]), c["event"])   # noqa: E731
            if [key(c) for c in old_mod.candidates(w, tun, data)[0]] != [key(c) for c in res.cands]:
                inv28.append(s)
    print("MS22 nothing else moved: the great matter is another candidate than at round 1 in %d worlds%s; its side count "
          "differs in %d worlds (%s); matter.two_sided differs in %s; invariant 28 (every candidate's score, kind, subject, "
          "state, heart and defining event against the round 1 reference): %s" % (
              len(moved), "".join("\n  " + x for x in moved), len(sidesmoved), ", ".join(sidesmoved), twomoved,
              "not run" if old_mod is None else "%d worlds differ %s" % (len(inv28), inv28)))
    for s, w, res, tables, meta, _b in rows:
        if s in R3_NAMED[14:]:
            M = res.matters[0]
            print("  seed %d \"%s\" (%s): %s" % (s, M.title, KIND_KEY[M.c["kind"]], matter_summary(w, M)))
            if w.stored and w.stored.get("matter"):
                st = w.stored
                print("    round 1: sides %d, voices %d, endings %d, events %d, uncommitted realms and orders %d" % (
                    sum(1 for q in st["matter_side"] if q[0] == 1), sum(1 for q in st["matter_side"] if q[0] == 1 and q[8]),
                    sum(1 for q in st["matter_ending"] if q[0] == 1), sum(1 for q in st["matter_event"] if q[0] == 1),
                    sum(1 for a in st["matter_actor"] if a[0] == 1 and a[6] == 0 and a[3] in (T_CIV, T_FACTION))))
            for a in M.actors:
                if a.get("advocate") or (s == 42 and a["stance"] == ST_SPEAKS):
                    print("    %s: %s, favours ending %d%s" % (ent_name(w, a["type"], a["ref"]),
                                                              "advocate" if a.get("advocate") else "voice", a["ending"],
                                                              " (row added by step 10)" if a.get("adv") else ""))


def census(directory, pattern, seeds, old_ref=None):
    """22: every row, over the worlds found."""
    old_mod = None
    if old_ref:
        import importlib.util
        spec = importlib.util.spec_from_file_location("p6_09b_matter_reference_round1", old_ref)
        old_mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(old_mod)
    rows = []
    for s in seeds:
        path = os.path.join(directory, pattern % s)
        if not os.path.exists(path):
            continue
        w, res, tables, meta = world_result(path)
        bad = invariants(w, shipped_tuning(), shipped_kind_data(), tables, meta, res.cands, adv=advocate_rows(res)) + \
            invariants_r3(w, shipped_tuning(), shipped_kind_data(), res, tables)
        rows.append((s, w, res, tables, meta, bad))
    n = len(rows)
    print("census: %d worlds in %s" % (n, directory))
    if not n:
        return 1
    share = lambda k: "%d (%d%%)" % (k, 100 * k // n)   # noqa: E731
    inv = [(s, b) for s, _w, _r, _t, _m, b in rows if b]
    print("invariants 2 to 27: %d worlds with a failure%s" % (len(inv), "".join("\n  seed %d: %s" % (s, "; ".join(b)) for s, b in inv)))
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
    old = old_kinds(directory, pattern, [r[0] for r in rows])
    print("  %-15s %-10s %-10s %-10s %s" % ("kind", "great", "any", "candidate", "great as stored in the world (the earlier build)"))
    for k in range(1, KIND_COUNT + 1):
        print("  %-15s %-10s %-10s %-10s %s" % (KIND_KEY[k], share(first.count(k)), share(sum(1 for a in anyk if k in a)),
                                              share(sum(1 for r in rows if any(c["kind"] == k for c in r[2].cands))),
                                              share(sum(1 for v in old.values() if v == k)) if old else "-"))
    moved = [(r[0], old[r[0]], r[2].matters[0].c["kind"]) for r in rows if old.get(r[0]) and old[r[0]] != r[2].matters[0].c["kind"]]
    print("  great matter of another kind than stored: %s %s" % (share(len(moved)), moved))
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
    census_09e(rows, share)
    census_r3(rows, share, old_mod)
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
        rc = 0
        for path, text in ((GOLDEN, golden_text(opt("--inputs", INPUTS))), (GOLDEN_SIDES, sides_golden_text(opt("--inputs", INPUTS)))):
            if "--check" in argv:
                with open(path, encoding="utf-8") as f:
                    same = f.read() == text
                print("golden %s: %s" % (os.path.basename(path), "identical" if same else "DIFFERS"))
                rc |= 0 if same else 1
            else:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(text)
                print("wrote %s (%d lines)" % (path, text.count("\n")))
        return rc
    if cmd == "sides":
        w, res, tables, meta = world_result(argv[2])
        print("\n".join(sides_lines(w, res)))
        return 0
    if cmd == "check-world":
        return 1 if check_world(argv[2], opt("--cli"), opt("--out")) else 0
    if cmd == "candidates":
        w = load_world(argv[2])
        cands, skipped = candidates(w, shipped_tuning(), shipped_kind_data(), relaxed="--relaxed" in argv)
        for c in cands:
            print(cand_line(w, c))
            print(candx_line(w, shipped_tuning(), c))
            if "--compose" in argv:
                M = compose(w, shipped_tuning(), shipped_kind_data(), c, 1)
                print("  composed: counts %s rich %d two_sided %d sides %s" % (
                    "/".join(map(str, M.counts())), 1 if M.rich() else 0, M.two_sided,
                    ",".join("%d:%s" % (sd["rule"], WANT_WORDS[sd["want"]]) for sd in M.sides) or "-"))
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
        print("\n".join(dossier_skeleton(tables, w)))
        return 0
    if cmd == "census":
        a, b = (opt("--seeds", "0-199").split("-") + ["0"])[:2]
        return census(opt("--dir", SWEEP), opt("--pattern", "%d.db"), range(int(a), int(b) + 1), opt("--old"))
    if cmd == "grids":
        bad = check_grids()
        for b in bad:
            print(b)
        grids = all_grids()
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
