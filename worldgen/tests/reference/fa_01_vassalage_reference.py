#!/usr/bin/env python3
"""Reference of FA-01 "Vassalage" (docs/specs/fa-01-vassalage.md r2, generator 0.34.0, schema 16, history report
format v15), written by the test writer from the spec alone, without the engineer's branch.

What it holds (each as the spec writes it, section numbers in the comments):
  - the arithmetic of the rules: the factor chain (1), path A's eligibility and chance (3.1), path B's rb and chance
    (3.2), the quiet-step budget (3.3), the foothold choice (3.4), tribute (4.1), the call and its refusal motive
    (4.2), protection (4.3), the defiant town (4.4), rebellion and its motive (5.1), weakness, release and absorption
    (6.2 to 6.4), the bloc and its test and shedding (7), bound pairs (8.1), telling (14.1), kind 92's strength and
    kind 43's rule codes (9);
  - the tuning of 13.2 and 13.3 (bounds, starts, code defaults, the data checks and their messages) and the fixture
    tunings of 20.3 (worldgen/tests/data/vassalage/: vassalage-small, vassalage-forced, zero);
  - on the rows of a world file (or a fixture's rows): the reader checks of 15.2 (V1 to V13, exact messages), the
    invariants of section 18 that rows can show (1, 2, 3, 5, 6's bound, 7's defiance count, 8, 9, 10, 12, 13), the
    [vassalage] block, the realm lines and the [stats] keys of 16.1.

  - the replay (class Vassalage, 2 to 8): the subsystem inside the 0.33.0 chain served at 0.34.0 by use() (conflict
    flags `fa01` and `vassalage`, the catalogue p3_engine_reference.COMPILED_034); its seams are marked "FA-01" in
    p3_conflict_reference (claims, declarations and the tension of 8.1, deterrence and fear of 8.3, path A and the
    independence war's ends in end_war, the Q4 budget), p5_04_alliances_reference (7.1's bloc, 7.2, 8.1's calls, 8.2),
    p5_06_figures_reference (8.5, F3, 9.2), p5_12_renaming_reference (9.1), p5_08_pantheon_reference and
    p5_11_artifacts_reference (6.4's readers of kind 127) and p5_11b_dark_deed_reference (8.1's deed targets, 12's
    answer); the invariants 4, 6, 7 and 11 on the replay's decisions (replay_problems) and 14 (i0_differences);
    the world cases of the golden file are computed by it on stored geographies (`golden --geo DIR`).

Commands (from the repository root):
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py units        formulas, tuning, checks by hand
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py fixtures     writes and checks the tuning fixtures
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py check-world DB [DB ...] [--data ROOT]
                         [--tuning NAME] [--replay] [--i0]    rows; --replay: the file's history equals the replay's,
                         and 4, 6, 7, 11 on the replay; --i0: 14 on the world's geography
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py replay DB [DB ...] [--tuning NAME] [--data ROOT]
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py golden [PATH|-] [--geo DIR] [--inputs DIR]
                         [--data ROOT]    --geo: world cases by replay on DIR/geo-<seed>-<size>.db
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py readings
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py golden-fa01a [PATH|-]
                         FA-01a's formula vectors (worldgen/tests/golden/fa-01a-vassalage.txt)

FA-01a "Vassalage follow-ups" (docs/specs/fa-01a-vassalage-followups.md r1, generator 0.35.0, schema 16, report v16) is
served by use_035() (flag V035; `--version 0.35.0` on any command, and check-world, replay and golden take a world's
own generator_version): the rules 1.1 to 1.7 in the replay (abandonment bounded and cleared, R2b, f_defy and motive 7,
the refusal motive 5, the release reasons and their order before tribute, the bond fields refusals, last_refusal and
last_service), conflict's A1 (already the reference's reading), A2 and A5; the reader checks V9 (amended) and V14; the
invariants 6.1 to 6.6 on rows; 7.4's fixes of invariants 7 and 8 (at every version); the report pieces of 4.1, 4.3,
4.4 and 4.5 (pinned, the bond line's ` (lost)`, `vassals:` names, the three stats); the fixture tunings with the three
fields of 3.1 (`fixtures --version 0.35.0`). The readings of FA-01a are T-1 to T-12 (`readings`).
"""

import hashlib
import os
import sqlite3
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

VERSION = "0.34.0"
SCHEMA = 16
HEADER = "# worldgen history v15"
STREAMS = ("hist.vassalage.submit", "hist.vassalage.threat", "hist.vassalage.call", "hist.vassalage.protect",
           "hist.vassalage.rebel", "hist.vassalage.release", "hist.vassalage.absorb")   # 13.1: 133 to 139
STREAM_COUNT = 139
KIND_COUNT = 128
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "fa-01-vassalage.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "vassalage")
CIV = 3
SETTLEMENT = 4
TEMPERS = ("steady", "warlike", "peaceable", "grasping", "just")
BLOC_SHARE_MAX = 500          # history.alliances.bloc_share_max (7.2)
BLOC_LAPSE_SHARE = 700        # 7.3
SUMMARY_VASSALS_MAX = 8       # 16.1 (digest.hpp)
SUMMARY_LINES_CIVS = 16       # digest.hpp
SUMMARY_BUTCHER_SALIENCE = 55  # 10 F7 (b)
CHAIN_BOUND = 1000000         # 1: the intermediate bound

# 14.1: the catalogue rows of kinds 121 to 128 (caused 1 for every kind): id, key, region_use, settlement_use, roles
# (role, entity type, min, max), values (key, min, max; None for no upper bound)
KINDS = (
    (121, "vassal_submitted", 1, 0, (("vassal", CIV, 1, 1), ("overlord", CIV, 1, 1)), (("how", 0, 1), ("telling", 0, 2))),
    (122, "vassal_tribute", 0, 0, (("payer", CIV, 1, 1), ("payee", CIV, 1, 1)),
     (("people", 1, None), ("periods", 0, None), ("forfeit", 0, 1), ("telling", 0, 2))),
    (123, "vassal_joined_war", 0, 0, (("vassal", CIV, 1, 1), ("overlord", CIV, 1, 1), ("enemy", CIV, 1, 1)),
     (("side", 0, 1), ("telling", 0, 2))),
    (124, "vassal_refused", 0, 0, (("vassal", CIV, 1, 1), ("overlord", CIV, 1, 1), ("enemy", CIV, 1, 1)),
     (("motive", 0, 4), ("counted", 0, 1))),
    (125, "vassal_rebelled", 1, 0, (("rebel", CIV, 1, 1), ("overlord", CIV, 1, 1)), (("motive", 0, 6), ("telling", 0, 2))),
    (126, "vassal_freed", 0, 0, (("vassal", CIV, 1, 1), ("overlord", CIV, 1, 1)), (("how", 0, 6), ("telling", 0, 2))),
    (127, "vassal_absorbed", 1, 2, (("vassal", CIV, 1, 1), ("overlord", CIV, 1, 1)), (("years", 0, None), ("telling", 0, 2))),
    (128, "overlord_defended", 0, 0, (("overlord", CIV, 1, 1), ("vassal", CIV, 1, 1), ("enemy", CIV, 1, 1)),
     (("telling", 0, 2),)),
)
KEY = {k[0]: k[1] for k in KINDS}
K = {k[1]: k[0] for k in KINDS}
# 14.2: salience and templates (data; the structure is normative)
SALIENCE = {121: 60, 122: 10, 123: 30, 124: 35, 125: 70, 126: 55, 127: 70, 128: 30}
TEMPLATES = {
    121: "{how?Fearing war,|After its defeat,} {vassal}{vassal:under} {telling?bowed to|swore fealty to|bent the knee "
         "to} {overlord}{overlord:under} and became its vassal.",
    122: "{payer} {telling?paid tribute to|sent its due to|rendered tribute to} {payee}{forfeit? as a forfeit for its "
         "refusal|}; {people} {people?was|were} carried off.",
    123: "{vassal}{vassal:under} {telling?marched at the call of|answered the summons of|took the field for} its "
         "overlord {overlord} against {enemy}.",
    124: "{motive?Loath to march|Weary of war|With a war of its own to fight|At its ruler's word|Grown cold toward its "
         "overlord}, {vassal}{vassal:under} would not answer the summons of {overlord} against {enemy}{counted?, and "
         "paid a forfeit for it|}.",
    125: "{motive?Long chafing under its yoke|Seeing its overlord at war|Grown strong|Bearing an old hatred|Under a "
         "proud ruler|Its heart turned by a dark gift|Abandoned in its hour of need}, {rebel}{rebel:under} "
         "{telling?rose against|threw off the yoke of|renounced its oath to} {overlord}.",
    126: "{vassal}{vassal:under} {how?won its freedom from|fought to a standstill and went free of|went free at the "
         "fall of|went free of|slipped free of the waning power of|was released from its oath by|was let go by} "
         "{overlord}{how?||| when it bowed to another||| as its realm grew too great}.",
    127: "{vassal}, a vassal of {overlord}{overlord:under} for {years} {years?year|years}, {telling?was taken into its "
         "realm|passed wholly under its rule|ceased to be a realm of its own}.",
    128: "{overlord}{overlord:under} {telling?came to the defence of|marched to protect|took up arms for} its vassal "
         "{vassal} against {enemy}.",
}
TEMPLATE_62 = ("{turned?Its heart turned by a dark gift against|Hating} the {race:plural}, "
               "{civilization}{civilization:under} drove them out of {settlement}, ")   # 10 F1 (the head; rest unchanged)
TEMPLATE_117 = ("{artifact}, {artifact:kind} of {god:titled}, turned the heart of {civilization}{civilization:under}"
                "{deed? to darkness| to war| to conquest| to treachery| against its own subjects| against the gods of "
                "others| against its own captains| to cruelty}.")   # 10 F5 (a)
# 14.1 browser groups (P4-05 4.4 as amended): kind -> group name
BROWSER_GROUP = {121: "alliances", 122: "alliances", 123: "alliances", 124: "alliances", 125: "war", 126: "alliances",
                 127: "realms", 128: "alliances"}
# 9.1: kind 43's rule codes
RULE_CODES = {"conquest": 1, "capital_sack": 2, "great_sack": 3, "slaughter": 4, "plague": 5, "heartland": 6,
              "ravage": 7, "deep": 8}
HOW_121 = {0: "after a war", 1: "under threat"}
# 16.1 ending words: 126 how -> word; 127 absorbed; a side's ending event without a 126: ended
END_WORD = {0: "won", 1: "truce", 2: "overlord fell", 3: "overlord bowed", 4: "outgrew", 5: "released", 6: "let go"}
STATS_KEYS = ("vassal_submissions", "vassal_submissions_war", "vassal_submissions_threat", "vassal_bonds_at_end",
              "vassal_tribute_events", "vassal_tribute_people", "vassal_forfeits", "vassal_calls_joined",
              "vassal_calls_refused", "vassal_calls_excused", "overlords_defended", "rebellions", "rebellions_won",
              "rebellions_truce", "rebellions_lost", "vassals_freed_fall", "vassals_freed_submission",
              "vassals_freed_weak", "vassals_released", "vassals_let_go", "vassals_absorbed",
              "settlements_ceded_submission", "settlements_ceded_defiance", "wars_ended_in_submission_permille",
              "blights_by_strength")   # 16.1, in this order
# FA-01a (generator 0.35.0, report v16): set by use_035()
V035 = False
V042 = False   # FA-05 (generator 0.42.0): V14 tightened (13), `time`/`person` on the bond line (6 item 5)
VERSION_035 = "0.35.0"
HEADER_035 = "# worldgen history v16"
SUMMARY_VASSAL_PINNED = 6     # FA-01a 4.1 (digest.hpp)
FIELDS_035 = (("rebel_defiant_permille", "int", 0, 1000, 300, 0), ("call_resent_years", "int", 0, 1000, 100, 0),
              ("release_reason_years", "int", 0, 1000, 100, 0))   # 3.1: appended, in this order
SHIPPED_CHANGES_035 = dict(abandoned_years=50, tribute_years=100, tribute_permille=40, release_permille=3)   # 3.1
SMALL_035 = dict(rebel_defiant_permille=1000, call_resent_years=200, release_reason_years=300)   # 3.1 vassalage-small
MOTIVE_RANGE_035 = {124: (0, 5), 125: (0, 7)}   # 3.2
TEMPLATE_40_035 = ("{@causes:vassal_refused=For refusing the summons,vassal_submitted=In bowing||, }{from} gave up "
                   "{settlement:all} in {@region} to {to}.")
TEMPLATES_035 = {
    122: "{payer} {telling?paid tribute to|sent its due to|rendered tribute to} {payee} in {people} {people?soul|souls}"
         "{forfeit?, a forfeit for its refusal|}.",
    124: TEMPLATES[124].replace("|Grown cold toward its overlord}", "|Grown cold toward its overlord|Still bitter at its "
                                                                     "submission}"),
    125: TEMPLATES[125].replace("|Abandoned in its hour of need}", "|Abandoned in its hour of need|Long defiant of its "
                                                                   "overlord's summons}"),
    126: TEMPLATES[126][:-1] + "{@causes:vassal_joined_war=in reward for its service,war_declared=which had wars enough "
                               "of its own|, |}.",
}
assert TEMPLATES_035[124] != TEMPLATES[124] and TEMPLATES_035[125] != TEMPLATES[125]


def fields():
    """13.2's table, with FA-01a 3.1's three fields appended at 0.35.0."""
    return FIELDS + (FIELDS_035 if V035 else ())


def header():
    return HEADER_035 if V035 else HEADER


DEED_KINDS_V13 = ("artifact_corrupted", "artifact_cast_out", "vassal_submitted", "vassal_rebelled", "vassal_freed",
                  "vassal_absorbed", "order_founded")   # FA-04 L-O7: 136; 117, 119, 121, 125, 126, 127

# 13.2: field, type ("int" or "rec"), lo, hi, start, code default. A record's default is all 1000.
FIELDS = (
    ("vassals_max", "int", 0, 16, 3, 0),
    ("submit_permille", "int", 0, 1000, 450, 0),
    ("submit_force_permille", "int", 1, 1000, 700, 1000),
    ("submit_min_disposition", "int", -2000, 2000, -700, -1000),
    ("submit_full_disposition", "int", -2000, 2000, 400, 1000),
    ("submit_disposition_floor", "int", 0, 1000, 150, 1000),
    ("submit_temper_overlord", "rec", 0, 4000, (1000, 800, 1200, 1400, 1100), None),
    ("submit_temper_vassal", "rec", 0, 4000, (1000, 500, 1400, 900, 1000), None),
    ("submit_max_permille", "int", 0, 1000, 900, 1000),
    ("threat_permille", "int", 0, 1000, 15, 0),
    ("threat_force_permille", "int", 1, 1000, 350, 1000),
    ("tribute_years", "int", 1, 1000, 50, 50),
    ("tribute_permille", "int", 0, 1000, 20, 0),
    ("tribute_temper", "rec", 0, 4000, (1000, 1000, 700, 1500, 1000), None),
    ("call_defend_permille", "int", 0, 1000, 850, 0),
    ("call_attack_permille", "int", 0, 1000, 650, 0),
    ("call_weary_years", "int", 0, 1000, 50, 0),
    ("call_weary_permille", "int", 0, 1000, 600, 1000),
    ("call_busy_permille", "int", 0, 1000, 300, 0),
    ("call_temper", "rec", 0, 4000, (1000, 1200, 700, 700, 1100), None),
    ("call_cold_floor", "int", 0, 1000, 300, 1000),
    ("forfeit_permille", "int", 0, 1000, 30, 0),
    ("refuse_grudge", "int", 0, 2000, 100, 0),
    ("defiance_max", "int", 0, 10, 2, 0),
    ("protect_permille", "int", 0, 1000, 600, 0),
    ("protect_temper", "rec", 0, 4000, (1000, 1200, 900, 600, 1300), None),
    ("vassal_wars_max", "int", 1, 16, 2, 2),
    ("abandoned_years", "int", 0, 1000, 100, 0),
    ("rebel_permille", "int", 0, 1000, 4, 0),
    ("rebel_max_permille", "int", 0, 1000, 300, 1000),
    ("rebel_min_years", "int", 0, 10000, 50, 0),
    ("rebel_bar_years", "int", 0, 10000, 150, 0),
    ("rebel_force_permille", "int", 1, 4000, 700, 1000),
    ("rebel_strength_cap", "int", 1000, 4000, 2000, 1000),
    ("rebel_busy_permille", "int", 0, 4000, 1500, 1000),
    ("rebel_hate_permille", "int", 0, 4000, 1000, 0),
    ("rebel_abandoned_permille", "int", 0, 4000, 2000, 1000),
    ("rebel_temper", "rec", 0, 4000, (1000, 1600, 500, 1200, 800), None),
    ("rebel_overlord_temper", "rec", 0, 4000, (1000, 1100, 700, 1400, 600), None),
    ("weak_force_permille", "int", 0, 4000, 600, 0),
    ("weak_years", "int", 1, 10000, 100, 100),
    ("release_permille", "int", 0, 1000, 2, 0),
    ("release_min_years", "int", 0, 10000, 200, 0),
    ("release_min_disposition", "int", -2000, 2000, 0, 0),
    ("release_temper", "rec", 0, 4000, (300, 0, 1000, 0, 1000), None),
    ("absorb_permille", "int", 0, 1000, 1, 0),
    ("absorb_min_years", "int", 0, 10000, 300, 0),
    ("absorb_force_permille", "int", 0, 1000, 300, 0),
    ("absorb_min_disposition", "int", -2000, 2000, 150, 0),
    ("absorb_temper", "rec", 0, 4000, (1000, 1200, 600, 1500, 800), None),
    ("submit_memory", "int", 0, 1000, 30, 0),
    ("join_memory", "int", 0, 1000, 15, 0),
    ("refuse_memory", "int", 0, 1000, 30, 0),
    ("rebel_memory", "int", 0, 1000, 60, 0),
    ("release_memory", "int", 0, 1000, 40, 0),
)
FIGURES_FIELDS = (("blight_strong_dead", "int", 0, 10 ** 9, 200, 0), ("blight_great_dead", "int", 0, 10 ** 9, 1000, 0))

READINGS = """\
T-R1 (13.2) A temper record is an inline table {steady, warlike, peaceable, grasping, just}, each int(0, 4000); its
     code default is all 1000. A record with a missing or extra key is refused like a missing field.
T-R2 (6.4) The absorption chance has no stated cap; 6.3's `cap 1000` is read for 6.4 too (chain(...; cap 1000)).
T-R3 (5.1) abandoned_until = 0 means none: f_aband and motive 6 need abandoned_until != 0 and abandoned_until >= Y.
T-R4 (4.2) f1 needs a last_war_end(V): a realm that never ended a war is not weary.
T-R5 (16.1) `vassal_tribute_events` and `vassal_tribute_people` count the 122 with forfeit 0 only (forfeits have
     their own key `vassal_forfeits`); the bond line's `tribute <k> times, <p> people` likewise.
T-R6 (16.1) A bond row closed by the overlord's ending event, with a 126 of the pair citing that event, prints the
     126's ending word and id (`overlord fell e<126>` or `won e<126>`); one closed by a side's ending event with no
     such 126 prints `ended e<ending event>`.
T-R7 (16.1) `rebellions: ...; won <w>, truce <t>, lost <l>, open at E <o>`: won = 126 how 0, truce = 126 how 1, lost
     = independence wars ended by a peace or war_won with the overlord the winner, open = independence wars with no
     ending event (an independence war: one whose war_declared cites a claim that cites a 125).
T-R8 (16.1) The realm line `vassals: <n>[; at the end: c<id>, c<id>]` is printed for every realm (n may be 0) and
     names the vassals at E by id only (the spec's form, unlike `allies:`); the full level's sub-line of an open
     bond ends `, standing`.
T-R9 (15.2) The first error: the event rows in id order with V4 to V13 for each row, then the relation rows in key
     order with V1 to V3. The tests corrupt one row at a time, so the order only matters for the readers' agreement.
T-R10 (18 inv 3) "Bound at the declaration's year" is read by events: a vassal row is in force at event x when its
     since_event < x and (until_event = 0 or until_event > x); an alliance likewise.
T-R11 (18 inv 6) Rows cannot show the waiting dues or the last step year, so the rows check is the bound: the
     cumulative periods K after a 122 of forfeit 0 satisfy since + K x tribute_years <= the event's end_year.
T-R12 (17.2, 16.1) `wars_ended_in_submission_permille`: the denominator counts the `peace` and `war_won` events of
     wars whose war_declared does not cite (through its claim) a 125.
T-R13 (9.2) With the code defaults (both fields 0) every blight has strength 3.
T-R15 (15.2 V5, V6) "A year in which their pair's row is in force" includes the row's closing year: 4.1's tribute
     and 4.2's calls come before 6.3's release in T2, so a due paid in the year of a release is inside the bond.
T-R14 (20.3) Replaced: the replay is written (class Vassalage; the module docstring lists its seams).
T-R19 (5.2) The rebel's claim cites the claim loop's own cause (the holder's owner_event of G, else the founding of O's
     largest settlement seen in G) and the 125, as P5-11b's deed claim does (P11b-R3, the engine's).
T-R20 (7.2, P5-04 6.3) The formation's bloc test with vassals: the sum of s over members(x) plus the sum over
     members(y) <= bloc_share_max (6.3's two unclamped sums are each bs(x) + bs(y)), with the step's cached shares.
T-R21 (P5-04 6.7 item 2) The blocs-too-great pass reads 7.1's bs, literally: a vassal with allies whose overlord's
     bloc is above bloc_lapse_share sheds its own allies (they are not in that bloc). Not seen in the fixture worlds.
T-R22 (6.4) An absorption credits no conquest memory (relations' owner-change rule alone: subjects under new rulers);
     conflict closes V's civilization relations only (its figures' rows close with the figures' realm end, as at a
     conquest); figures name the overlord by it and end V's figures; artifacts move as M11; the pantheon ends V.
T-R23 (6.1) A bond with an ended side is not seen by the view or any rule; its 126 (or its drop) waits until conflict's
     housekeeping has closed the row (a side ended after conflict's housekeeping in the same step).
T-R24 (3.1) `submits` is asked before the ending's writes (the war still open, the grudge not yet added), the same
     state the Q4 budget check reads; "outside war w" excludes w's principals and joined records.
T-R25 (5.3) An independence war ended by search_abandoned leaves its bond as it is (no 126, no bar): V9 names only a
     peace, war_won or truce.
T-R26 (5.3) An independence war whose bond ended during it (weakness, release, the overlord's submission) ends as any
     war (a rebel winner still pays and takes no cost) and writes no 126.
T-R27 (4.4) The defiant town passes as 3.4 passes, wronged(V, O) gaining its region.
T-R28 (5.1) Motive 1's cause is the largest war_declared among O's open principal wars; when O fights only as a joined
     party, the rebellion cites no war for it.
T-R29 (rows) A war and its ending are joined by the principal war row (since_event the war_declared, until_event the
     ending), since an ending cites the war's last event: V9, invariant 8, rebellions_lost and
     wars_ended_in_submission_permille read it (the first draft read the ending's causes). Invariant 8 counts only
     the pair's 126 and skips a bond that ended during the war (T-R26).
T-R30 (8.1 with P3-06 5.4) The tension skips a stale claim of a bound pair (raised before the pair became bound, e.g.
     before the overlord allied with the claimant's foe); 7.2's candidates skip it too.
T-R11 (amended at the replay) A 122 of a quiet phase (phase kind 2) is bounded by its phase's end year, since a quiet
     step's dues run to the step's last year, which the rows do not show.

FA-01a (0.35.0) readings, docs/reviews/fa-01a-tests-notes.md:
T-1  (1.2 R2b, 6.1) "A 128 of the pair written at or before it in the same step" is read on rows as a 128 (overlord O,
     vassal V) with a smaller id in the 125's year (only T2 writes 125 and the log's 128); "an open joined record" as
     the war row opened by such a 128 (since_event the 128) in force at the 125 (T-R10).
T-2  (6.2) "Its war w is open at the 125's year" is read by events: w's principal war row is in force at the 125.
T-3  (4.1 units) A peace or war_won brings the 121 citing it inside the war's frame (with the cessions and tributes),
     and the kind 40 citing that 121; a 121 brings the kind 40 citing it.
T-4  (4.1 S(b)) A bond's closing event is the row's until_event when it is a 126 or 127 of the pair; a row closed by a
     side's ending takes the pair's 126 citing that ending (T-R6's bond_end), so a 126 `how` 2 is in S(b).
T-5  (4.2 notes) "<year>" of the threat note is the claim's own year (not the root of a claim chain, 25.8's y_c); the
     region is the claim's region named at the 121 (region_name_at_event); civilizations in the mid-sentence form.
T-6  (4.2 crushed note) "The vassal row (V, O) is in force after the ending's year": a row of the pair with since <= the
     ending's year and (open, or until > that year); its war is the ending's principal war row (T-R29).
T-7  (6.3) The reason replayed from rows: the last 123 of the pair after the bond's 121 and before the 126, when its
     year is within release_reason_years; else the largest war_declared with O a principal whose principal war row is
     in force at the 126.
T-8  (6.5 on rows) Motive 1 cites the largest war of open_war_events(O) at the 125, read from the war rows in force at
     it: a principal row's since_event, or the war_declared cited by the 68, 123 or 128 that opened a joined row.
T-9  (7.4 invariant 7) The count runs from the last reset seen on rows: the bond's 121, the refusal of the last
     defiant town, or the ending of a lost rebellion of the bond (FA-01 5.3 resets defiance there too); a cession is
     correct when the count since then is a multiple of defiance_max (a reset at defiance_max without a candidate
     town is not on rows).
T-10 (3.1) vassalage-forced is built from vassalage-small (20.3), so it carries 3.1's small values of the three fields.
T-11 (4.5) `rebellion_motives` and `refusal_motives` print every code of the 0.35.0 ranges (8 and 6 counts) at every
     world; `vassal_summary_pinned` is |P| of 4.1 (a count of events, not of bonds).
T-12 (7.3) The command default of p3_data_reference is 0.35.0; its module default stays 0.27.0 (the references that
     import it choose their version).
"""


# ---------------------------------------------------------------------------
# Arithmetic (1, 3 to 7, 9, 14.1)
# ---------------------------------------------------------------------------

def chain(base, factors, cap):
    """1: p = base; for each factor: p = min(10^6, p x f div 1000); p = min(p, cap)."""
    p = base
    for f in factors:
        assert 0 <= f <= 4000 and p >= 0, (base, factors)
        p = min(CHAIN_BOUND, p * f // 1000)
    return min(p, cap)


def trec(rec, tau):
    """1: a temper record's value for tau (-1: steady)."""
    if isinstance(rec, dict):
        return rec[TEMPERS[tau]] if 0 <= tau <= 4 else rec["steady"]
    return rec[tau] if 0 <= tau <= 4 else rec[0]


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def fdiv(a, b):
    """Floor division as Python's; the spec's `div` of non-negative values."""
    return a // b


def disp_factor(t, d):
    """3.1: w and f_disp."""
    mn, full = t["submit_min_disposition"], t["submit_full_disposition"]
    w = clamp(fdiv((d - mn) * 1000, full - mn), 0, 1000)
    return t["submit_disposition_floor"] + (1000 - t["submit_disposition_floor"]) * w // 1000


def submit_conditions(t, W_free, L_free, ov_W, ov_L, nvas_W, fL, fW, at_war_outside, bloc_ok):
    """3.1 A1 to A6: the first failing condition (1 to 6), or 0 when eligible."""
    if not (W_free and L_free and ov_W == 0 and ov_L == 0):
        return 1
    if not nvas_W < t["vassals_max"]:
        return 2
    if not fL * 1000 < t["submit_force_permille"] * fW:
        return 3
    if at_war_outside:
        return 4
    if not bloc_ok:
        return 5
    if not (t["vassals_max"] > 0 and t["submit_permille"] > 0):
        return 6
    return 0


def submit_p(t, fL, fW, d, tauW, tauL):
    """3.1: the chance of an eligible ending (A3 holds, so r < submit_force_permille)."""
    sfp = t["submit_force_permille"]
    r = fL * 1000 // max(1, fW)
    f_weak = (sfp - r) * 1000 // sfp
    return chain(t["submit_permille"], [f_weak, disp_factor(t, d), trec(t["submit_temper_overlord"], tauW),
                                        trec(t["submit_temper_vassal"], tauL)], t["submit_max_permille"])


def threat_rb(fa, fb, extras):
    """3.2 B4: rb = (f(b) + sum of the counted extras) x 1000 div max(1, f(a)); `extras` the forces of A(b) u Vas(b)
    that count (z != a, not allied with a, reaches(z, a)): the caller filters."""
    return (fb + sum(extras)) * 1000 // max(1, fa)


def threat_p(t, rb, d, ta, tb, I):
    """3.2: the chance of a threat submission (B4 holds)."""
    tfp = t["threat_force_permille"]
    f_weak = (tfp - rb) * 1000 // tfp
    return chain(t["threat_permille"] * I // 1000, [f_weak, disp_factor(t, d), trec(t["submit_temper_overlord"], ta),
                                                   trec(t["submit_temper_vassal"], tb)], t["submit_max_permille"])


def submit_budget(V, O, u_list, foothold_event):
    """3.3: per civilization the quiet events a path A submission needs, ascending; with the winner's 1 for the
    ending added by the caller (end_war)."""
    need = {V: 1 + (1 if foothold_event else 0)}
    for u in u_list:
        need[u] = need.get(u, 0) + 1
    return sorted(need.items())


def foothold_region(cands):
    """3.4: cands = [(region, settlements of V there, people in them)]; the most settlements, then the most people,
    then the smallest id; 0 when none."""
    if not cands:
        return 0
    return max(cands, key=lambda c: (c[1], c[2], -c[0]))[0]


def tribute_due(Y, L, nxt, quiet):
    """4.1: the step covers the due year."""
    return (Y + L - 1 >= nxt) if quiet else (Y >= nxt)


def tribute_k(Y, L, nxt, years, quiet):
    """4.1: periods."""
    return 1 + (Y + L - 1 - nxt) // years if quiet else 1


def tribute_n(t, P, tauO, k):
    """4.1: n = P x tribute_permille div 1000 x tribute_temper[tau(O)] div 1000 x k."""
    return P * t["tribute_permille"] // 1000 * trec(t["tribute_temper"], tauO) // 1000 * k


def call_factors(t, side, Y, last_end_year, open_wars, tauV, d_partner):
    """4.2: (base, [f1, f2, f3, f4]); last_end_year None when V never ended a war (T-R4)."""
    base = t["call_defend_permille"] if side == 0 else t["call_attack_permille"]
    f1 = t["call_weary_permille"] if last_end_year is not None and last_end_year >= Y - t["call_weary_years"] else 1000
    f2 = max(0, 1000 - t["call_busy_permille"] * open_wars)
    f3 = trec(t["call_temper"], tauV)
    f4 = max(t["call_cold_floor"], min(1000, 1000 + d_partner))
    return base, [f1, f2, f3, f4]


def call_p(t, side, Y, last_end_year, open_wars, tauV, d_partner):
    base, fs = call_factors(t, side, Y, last_end_year, open_wars, tauV, d_partner)
    return chain(base, fs, 1000)


def refusal_motive(fs):
    """4.2: the code 1 to 4 with the smallest factor below 1000, the smaller code at a tie; 0 when none."""
    best = 0
    for k, f in enumerate(fs, 1):
        if f < 1000 and (best == 0 or f < fs[best - 1]):
            best = k
    return best


def counted(motive):
    """4.2: 0 for motives 1 and 2, else 1."""
    return 0 if motive in (1, 2) else 1


def forfeit_n(t, P):
    return P * t["forfeit_permille"] // 1000


def protect_p(t, fO, fb, fa, open_wars_O, tauO):
    """4.3."""
    sigma = min(1000, (fO + fb) * 1000 // max(1, fa))
    return chain(t["protect_permille"], [max(0, 1000 - t["call_busy_permille"] * open_wars_O),
                                         trec(t["protect_temper"], tauO), sigma], 1000)


def protect_eligible(t, O_free, at_war_with_a, allied_with_a, war_open, reaches, open_wars_O):
    return O_free and not at_war_with_a and not allied_with_a and war_open and reaches and \
        open_wars_O < t["vassal_wars_max"]


def defiant_town(cands):
    """4.4: cands = [(settlement, population)] already filtered; the most populous, then the smallest id; 0 none."""
    if not cands:
        return 0
    return max(cands, key=lambda c: (c[1], -c[0]))[0]


def defiant_candidate(s_capital, s_hidden, s_visible, in_front, region_held_by_V, n_V_in_region):
    """4.4: a candidate settlement (standing is the caller's)."""
    return (not s_capital) and s_visible and (not s_hidden) and in_front and \
        ((not region_held_by_V) or n_V_in_region >= 2)


def rebel_factors(t, Y, fV, fO, open_wars_O, d, abandoned_until, tauV, tauO):
    """5.1: dict of the factors (f_str, f_busy, f_hate, f_aband, f_temper, f_otemper)."""
    F_O = fO // max(1, open_wars_O)
    r = fV * 1000 // max(1, F_O)
    return dict(
        f_str=min(t["rebel_strength_cap"], r * 1000 // t["rebel_force_permille"]),
        f_busy=t["rebel_busy_permille"] if open_wars_O > 0 else 1000,
        f_hate=1000 + t["rebel_hate_permille"] * min(1000, max(0, -d)) // 1000,
        f_aband=t["rebel_abandoned_permille"] if abandoned_until != 0 and abandoned_until >= Y else 1000,
        f_temper=trec(t["rebel_temper"], tauV),
        f_otemper=trec(t["rebel_overlord_temper"], tauO))


def rebel_p(t, I, f):
    return chain(t["rebel_permille"] * I // 1000, [f["f_str"], f["f_busy"], f["f_hate"], f["f_aband"], f["f_temper"],
                                                  f["f_otemper"]], t["rebel_max_permille"])


def rebel_motive(corrupt_event, abandoned, f):
    """5.1: 5 a dark heart, 6 abandoned, else the largest of 1 f_busy, 2 f_str, 3 f_hate, 4 f_temper above 1000
    (the smaller code at a tie), 0 when none."""
    if corrupt_event:
        return 5
    if abandoned:
        return 6
    best, bv = 0, 1000
    for k, v in ((1, f["f_busy"]), (2, f["f_str"]), (3, f["f_hate"]), (4, f["f_temper"])):
        if v > bv:
            best, bv = k, v
    return best


def abandoned_035(ab_war, war_open, Y, ab_until):
    """FA-01a 1.1: abandoned(Y) = abandoned_war != 0 and (war_open(abandoned_war) or Y <= abandoned_until)."""
    return ab_war != 0 and (bool(war_open) or Y <= ab_until)


def rebel_factors_035(t, Y, fV, fO, open_wars_O, d, abandoned, tauV, tauO, refusals):
    """FA-01a 1.2: FA-01 5.1's factors with f_aband from abandoned(Y) (1.1) and f_defy = 1000 + rebel_defiant_permille
    x min(3, refusals)."""
    f = rebel_factors(t, Y, fV, fO, open_wars_O, d, 0, tauV, tauO)
    f["f_aband"] = t["rebel_abandoned_permille"] if abandoned else 1000
    f["f_defy"] = 1000 + t["rebel_defiant_permille"] * min(3, refusals)
    return f


def rebel_p_035(t, I, f):
    """FA-01a 1.2: f_defy after f_aband; the other factors in their order."""
    return chain(t["rebel_permille"] * I // 1000, [f["f_str"], f["f_busy"], f["f_hate"], f["f_aband"], f["f_defy"],
                                                  f["f_temper"], f["f_otemper"]], t["rebel_max_permille"])


def rebel_motive_035(corrupt_event, abandoned, f, hatred_event, refusals):
    """FA-01a 1.2: 5 a dark heart; 6 abandoned; else the largest factor above 1000 among 1 f_busy, 2 f_str, 3 f_hate
    (only with a recorded hatred), 4 f_temper, 7 f_defy (only with refusals >= 1), the smaller code at a tie; 0."""
    if corrupt_event:
        return 5
    if abandoned:
        return 6
    best, bv = 0, 1000
    cands = [(1, f["f_busy"]), (2, f["f_str"])]
    if hatred_event:
        cands.append((3, f["f_hate"]))
    cands.append((4, f["f_temper"]))
    if refusals >= 1:
        cands.append((7, f["f_defy"]))
    for k, v in cands:
        if v > bv:
            best, bv = k, v
    return best


def refusal_motive_035(fs, Y, since, resent_years):
    """FA-01a 1.4: FA-01 4.2's motive; 4 (cold) within call_resent_years of the bond's since year is 5."""
    m = refusal_motive(fs)
    return 5 if m == 4 and Y - since < resent_years else m


def release_reason_035(last_service, last_service_year, Y, reason_years, open_principal_wars):
    """FA-01a 1.3: the reason's event, the first that exists: service (last_service within release_reason_years),
    then the overlord's own wars (the largest id); 0 none (no release and no draw)."""
    if last_service and last_service_year >= Y - reason_years:
        return last_service
    return max(open_principal_wars) if open_principal_wars else 0


def pin_walk(bonds, cap=SUMMARY_VASSAL_PINNED):
    """FA-01a 4.1 steps 2 and 3: bonds = [(s, length, id121, [story ids])]; ordered by s descending, length
    descending, the 121's id ascending; a bond whose story fits (|P| + |S(b)| <= cap) is taken whole, else skipped.
    Returns P ascending."""
    P = []
    for _s, _ln, _i, story in sorted(bonds, key=lambda b: (-b[0], -b[1], b[2])):
        if len(P) + len(story) <= cap:
            P += story
    return sorted(P)


def rebel_eligible(t, Y, since, barred_until, V_free, O_free, attacking, serving, reaches, goal):
    """5.1 R1 to R4: the first failing (1 to 4), 0 when eligible."""
    if not (Y - since >= t["rebel_min_years"] and Y >= barred_until):
        return 1
    if not (V_free and O_free and not attacking and not serving):
        return 2
    if not (reaches and goal != 0):
        return 3
    if not t["rebel_permille"] > 0:
        return 4
    return 0


def weak_now(t, fO, fV):
    return fO * 1000 < t["weak_force_permille"] * fV


def weak_step(t, Y, fO, fV, weak_since):
    """6.2: (new weak_since, freed)."""
    if not weak_now(t, fO, fV):
        return 0, False
    if weak_since == 0:
        return Y, False
    return weak_since, Y - weak_since >= t["weak_years"]


def release_p(t, tauO, L=None):
    p = chain(t["release_permille"], [trec(t["release_temper"], tauO)], 1000)
    return p if L is None else min(1000, p * L)


def absorb_p(t, tauO, L=None):
    p = chain(t["absorb_permille"], [trec(t["absorb_temper"], tauO)], 1000)   # T-R2
    return p if L is None else min(1000, p * L)


def release_eligible(t, Y, since, d_OV, serving):
    return Y - since >= t["release_min_years"] and d_OV >= t["release_min_disposition"] and not serving and \
        t["release_permille"] > 0


def absorb_eligible(t, Y, since, fV, fO, same_race, d_OV, last_of_race, at_war):
    return Y - since >= t["absorb_min_years"] and fV * 1000 <= t["absorb_force_permille"] * fO and \
        (same_race or d_OV >= t["absorb_min_disposition"]) and not last_of_race and not at_war and \
        t["absorb_permille"] > 0


def telling(n):
    """14.1: n mod 3 (n the events of the kind appended earlier)."""
    return n % 3


def strength(dead, strong, great):
    """9.2."""
    return 1 + (1 if dead >= strong else 0) + (1 if dead >= great else 0)


def vassals_of(ov, x):
    return sorted(v for v, o in ov.items() if o == x)


def bloc_members(allies, ov, c):
    """7.1: allies {c: set}, ov {vassal: overlord}; ascending, distinct."""
    def M(x):
        out = set(allies.get(x, ())) | set(vassals_of(ov, x))
        for z in allies.get(x, ()):
            out |= set(vassals_of(ov, z))
        return out
    o = ov.get(c, 0)
    base = o if o else c
    return sorted({base} | M(base))


def bloc_share(allies, ov, share, c):
    return min(1000, sum(share.get(m, 0) for m in bloc_members(allies, ov, c)))


def bloc_test(allies, ov, share, W, L, bmax=BLOC_SHARE_MAX):
    """7.2: bs(W) + s(L) <= bloc_share_max."""
    return bloc_share(allies, ov, share, W) + share.get(L, 0) <= bmax


def shed(allies, ov, share, O, lapse=BLOC_LAPSE_SHARE, budget=None):
    """7.3 for one O (A(O) empty): the vassals freed in order; budget {vassal: bool} stops the pass (Q4)."""
    ov = dict(ov)
    out = []
    if allies.get(O) or not vassals_of(ov, O):
        return out
    while bloc_share(allies, ov, share, O) > lapse and vassals_of(ov, O):
        v = min(vassals_of(ov, O), key=lambda x: (share.get(x, 0), -x))
        if budget is not None and not budget.get(v, True):
            break
        out.append(v)
        del ov[v]
    return out


def bound(ov, allied, a, b):
    """8.1; allied(x, y) a predicate."""
    oa, ob = ov.get(a, 0), ov.get(b, 0)
    return oa == b or ob == a or (oa != 0 and oa == ob) or (oa != 0 and allied(b, oa)) or \
        (ob != 0 and allied(a, ob))


def chance_pm(u, p):
    """P3-05 3.3: (u >> 32) < min(2^32, p x 2^32 div 1000)."""
    one = 1 << 32
    return (u >> 32) < min(one, p * one // 1000)


def edge_permille(u):
    """The smallest p in [0, 1001] with chance_pm(u, p) true (1001 when none): the edge the tests set a base to."""
    for p in range(0, 1001):
        if chance_pm(u, p):
            return p
    return 1001


# ---------------------------------------------------------------------------
# Tuning (13.2, 13.3) and the fixtures of 20.3
# ---------------------------------------------------------------------------

def defaults():
    """13.2's code default (every rule off: I0's `zero`)."""
    return {f: (dict(zip(TEMPERS, (1000,) * 5)) if typ == "rec" else d) for f, typ, _lo, _hi, _s, d in fields()}


def starts():
    return {f: (dict(zip(TEMPERS, s)) if typ == "rec" else s) for f, typ, _lo, _hi, s, _d in fields()}


def tuning_messages(t):
    """13.2 bounds (P3-01's form: `<field> <v> outside [lo, hi]`, a record's `<field>.<key> ...`), then the two data
    checks with their exact messages."""
    out = []
    for f, typ, lo, hi, _s, _d in fields():
        if f not in t:
            out.append("missing field %s" % f)
            continue
        v = t[f]
        if typ == "rec":
            if not isinstance(v, dict) or list(v) != list(TEMPERS):
                out.append("%s is not a temper record" % f)
                continue
            for k in TEMPERS:
                if not lo <= v[k] <= hi:
                    out.append("%s.%s %d outside [%d, %d]" % (f, k, v[k], lo, hi))
        elif not lo <= v <= hi:
            out.append("%s %d outside [%d, %d]" % (f, v, lo, hi))
    if out:
        return out
    return data_check_messages(t)


def data_check_messages(t):
    out = []
    if not t["submit_full_disposition"] > t["submit_min_disposition"]:
        out.append("submit_full_disposition %d is not above submit_min_disposition %d" %
                   (t["submit_full_disposition"], t["submit_min_disposition"]))   # vassalage_disposition
    if t["threat_force_permille"] > t["submit_force_permille"]:
        out.append("threat_force_permille %d is above submit_force_permille %d" %
                   (t["threat_force_permille"], t["submit_force_permille"]))     # vassalage_force
    return out


def figures_blight_message(strong, great):
    """13.3 figures_blight."""
    return ["blight_strong_dead %d is above blight_great_dead %d" % (strong, great)] if strong > great else []


def fixture_tunings():
    """20.3's fixtures: vassalage-small raises every chance so that each kind occurs (20.2 item 14); vassalage-forced
    makes the rebellion and the absorption certain once their year conditions hold; zero is the code default (I0)."""
    small = starts()
    small.update(vassals_max=4, submit_permille=1000, submit_force_permille=1000, submit_disposition_floor=1000,
                 submit_max_permille=1000, threat_permille=400, threat_force_permille=700, tribute_years=25,
                 tribute_permille=40, call_defend_permille=700, call_attack_permille=500, forfeit_permille=60,
                 defiance_max=1, protect_permille=500, rebel_permille=60, rebel_max_permille=600, rebel_min_years=25,
                 rebel_bar_years=50, release_permille=20, release_min_years=50, absorb_permille=30,
                 absorb_min_years=100, absorb_force_permille=600, absorb_min_disposition=-2000,
                 weak_force_permille=900, weak_years=50)
    if V035:   # FA-01a 3.1 (reading T-10: vassalage-forced is built from vassalage-small and carries them too)
        small.update(SMALL_035)
    forced = dict(small)
    forced.update(rebel_permille=1000, rebel_max_permille=1000, rebel_min_years=100, rebel_force_permille=1,
                  rebel_strength_cap=4000, rebel_temper=dict(zip(TEMPERS, (1000,) * 5)),
                  rebel_overlord_temper=dict(zip(TEMPERS, (1000,) * 5)), absorb_permille=1000,
                  absorb_temper=dict(zip(TEMPERS, (1000,) * 5)), absorb_min_years=200, release_permille=0)
    return {"vassalage-small": small, "vassalage-forced": forced, "zero": defaults()}


def toml_text(name, t):
    lines = ["# FA-01 20.3 fixture `%s`: history.vassalage (13.2%s), every field, in the spec's order." %
             (name, " with FA-01a 3.1" if V035 else ""),
             "# Written by worldgen/tests/reference/fa_01_vassalage_reference.py fixtures; read by the reference and by",
             "# worldgen/tests/history/fa_01_api.hpp (lines `key = int` and `key = { steady = .., ... }`)."]
    for f, typ, _lo, _hi, _s, _d in fields():
        v = t[f]
        if typ == "rec":
            lines.append("%s = { %s }" % (f, ", ".join("%s = %d" % (k, v[k]) for k in TEMPERS)))
        else:
            lines.append("%s = %d" % (f, v))
    return "\n".join(lines) + "\n"


def read_fixture(path):
    """The fixture's fields (the subset of TOML written by toml_text)."""
    out = {}
    with open(path, encoding="ascii") as f:
        for ln in f:
            ln = ln.strip()
            if not ln or ln.startswith("#"):
                continue
            k, v = (x.strip() for x in ln.split("=", 1))
            if v.startswith("{"):
                out[k] = {a.strip(): int(b) for a, b in (p.split("=") for p in v.strip("{} ").split(","))}
            else:
                out[k] = int(v)
    return out


# ---------------------------------------------------------------------------
# Rows (15.2, 18, 16.1)
# ---------------------------------------------------------------------------

class Rows:
    """The history rows of a world file or a fixture: res = {table: [tuple]} in the world file's column order."""

    def __init__(self, res):
        self.res = res
        self.key_of = {k[0]: k[1] for k in res.get("event_kind", [])}
        self.kid = {k[1]: k[0] for k in res.get("event_kind", [])}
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
        self.civ = {c[0]: c for c in res.get("civilization", [])}
        self.stl = {s[0]: s for s in res.get("settlement", [])}
        self.rel = sorted(res.get("relation", []), key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
        self.rc = res.get("region_control", [])
        self.end = res.get("_end", 0)
        self.by_kind = {}
        for e in sorted(self.ev):
            self.by_kind.setdefault(self.key_of.get(self.ev[e][3], ""), []).append(e)

    def bound_year(self, e):
        """T-R11 (amended at the replay): the year a due paid by e may run to: its phase's end year in a quiet
        phase (kind 2; a quiet step's dues run to its last year), else its end_year."""
        ph = self.phases.get(self.ev[e][4])
        return ph[4] if ph is not None and ph[2] == 2 else self.ev[e][2]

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

    def val(self, e, k):
        s = self.val_seq.get(self.ev[e][3], {}).get(k) if e in self.ev else None
        return self.vals.get(e, {}).get(s)

    def year(self, e):
        return self.ev[e][1] if e in self.ev else None

    def cause_list(self, e):
        return self.causes.get(e, [])

    def ending(self, c):
        return self.civ[c][9] if c in self.civ else 0

    def ended_year(self, c):
        return self.civ[c][8] if c in self.civ else None

    def vassal_rows(self):
        return [r for r in self.rel if r[4] == "vassal"]

    def in_force_at_event(self, r, x):
        return r[7] < x and (r[8] == 0 or r[8] > x)

    def allied_at_event(self, a, b, x):
        lo, hi = min(a, b), max(a, b)
        return any(r[4] == "alliance" and (r[1], r[3]) == (lo, hi) and self.in_force_at_event(r, x) for r in self.rel)

    def ov_at_event(self, x):
        return {r[1]: r[3] for r in self.vassal_rows() if self.in_force_at_event(r, x)}

    def name(self, c):
        return self.civ[c][1] if c in self.civ else "?"


def claim_of(w, e):
    """The claim (20 or 39) a war_declared cites, 0 none."""
    for c in w.cause_list(e):
        if w.key(c) in ("claim", "claim_settlements"):
            return c
    return 0


def rebellion_of_war(w, wd):
    """The 125 a war_declared cites through its claim, 0 none (an independence war when not 0)."""
    cl = claim_of(w, wd)
    for c in w.cause_list(cl) if cl else ():
        if w.key(c) == "vassal_rebelled":
            return c
    return 0


def war_ending(w, wd):
    """The peace, war_won or truce that closed the principal war row opened by wd (0 none). Reading T-R29: an ending
    cites the war's last event (P3-06 7.7), not its declaration, so the war is found by its `war` row."""
    for r in w.rel:
        if r[4] == "war" and r[7] == wd and r[6] is not None:
            return r[8] if w.key(r[8]) in ("peace", "war_won", "truce") else 0
    return 0


def rebellion_outcome(w, wd):
    """16.1's rebellion count of an independence war wd: `won`, `truce`, `lost`, `open` or None (neither). Lead ruling
    L-V12 (FA-01 integration part 3): an ended war is never open; the rebel's own end (conquered or ended) loses it;
    the overlord conquered by the rebel wins it (126 `how` 0, 5.3); the overlord's fall to another realm or its end
    frees the vassal (`how` 2) and counts neither; any other closing (search_abandoned) keeps the bond: lost."""
    rb = rebellion_of_war(w, wd)
    v, o = w.one(rb, "rebel"), w.one(rb, "overlord")
    for r in w.rel:
        if r[4] == "war" and r[7] == wd and r[1] == v and r[3] == o:
            if r[6] is None:
                return "open"
            u, k = r[8], w.key(r[8])
            if k in ("peace", "war_won"):
                return "won" if w.one(u, "winner") == v else "lost"
            if k == "truce":
                return "truce"
            if k in ("civ_conquered", "civ_ended"):
                if w.one(u, "civilization") != o:
                    return "lost"
                return "won" if k == "civ_conquered" and w.one(u, "conqueror") == v else None
            return "lost"
    return "lost"   # a rebellion without its war (never in a checked world; as the C++)


def war_of_ending(w, e):
    """The war_declared whose principal war row the ending e closed (0 none)."""
    for r in w.rel:
        if r[4] == "war" and r[6] is not None and r[8] == e and w.key(r[7]) == "war_declared":
            return r[7]
    return 0


def ending_winner(w, e):
    return w.one(e, "winner") if w.key(e) in ("peace", "war_won") else 0


def bond_of_121(w, e):
    for r in w.vassal_rows():
        if r[7] == e:
            return r
    return None


def bond_at(w, v, o, x):
    """The vassal row (v, o) in force at event x (T-R10), None."""
    for r in w.vassal_rows():
        if (r[1], r[3]) == (v, o) and w.in_force_at_event(r, x):
            return r
    return None


def bond_holding(w, v, o, x):
    """The vassal row (v, o) whose bond includes event x: since_event <= x and (open or until_event >= x)."""
    for r in w.vassal_rows():
        if (r[1], r[3]) == (v, o) and r[7] <= x and (r[8] == 0 or r[8] >= x):
            return r
    return None


def bond_in_year(w, v, o, y):
    """The vassal row (v, o) in force in year y, its closing year included (T-R15)."""
    for r in w.vassal_rows():
        if (r[1], r[3]) == (v, o) and r[5] <= y and (r[6] is None or y <= r[6]):
            return r
    return None


def reader_problems(w):
    """15.2 V1 to V13 (T-R9's order); every message in full."""
    out = []
    pre = "corrupt table 'event': row %d: "
    for e in sorted(w.ev):
        k = w.key(e)
        if k == "vassal_submitted":   # V4
            rows = [r for r in w.vassal_rows() if r[7] == e]
            h, cs = w.val(e, "how"), w.cause_list(e)
            v, o = w.one(e, "vassal"), w.one(e, "overlord")
            ok = len(rows) == 1
            if h == 0:
                ok = ok and any(w.key(c) in ("peace", "war_won") and w.one(c, "loser") == v and w.one(c, "winner") == o
                                for c in cs)
            elif h == 1:
                ok = ok and any(w.key(c) in ("claim", "claim_settlements") and w.one(c, "claimant") == o and
                                w.one(c, "holder") == v for c in cs)
            else:
                ok = False
            if not ok:
                out.append(pre % e + "vassal_submitted how %d and its cause disagree" % (h if h is not None else -1))
        if k in ("vassal_tribute", "vassal_joined_war", "vassal_refused", "vassal_rebelled", "overlord_defended"):  # V5
            v = w.one(e, "rebel") if k == "vassal_rebelled" else w.one(e, "payer") if k == "vassal_tribute" else \
                w.one(e, "vassal")
            o = w.one(e, "payee") if k == "vassal_tribute" else w.one(e, "overlord")
            if bond_in_year(w, v, o, w.year(e)) is None:
                out.append(pre % e + "%s outside a bond" % k)
        if k == "vassal_tribute":   # V6
            f, per, cs = w.val(e, "forfeit"), w.val(e, "periods"), w.cause_list(e)
            v, o = w.one(e, "payer"), w.one(e, "payee")
            b = bond_in_year(w, v, o, w.year(e))
            if f == 0:
                ok = per is not None and per >= 1 and b is not None and b[7] in cs
            else:
                ok = per == 0 and any(w.key(c) == "vassal_refused" and w.val(c, "counted") == 1 and
                                      w.one(c, "vassal") == v and w.one(c, "overlord") == o for c in cs)
            if not ok:
                out.append(pre % e + "vassal_tribute forfeit %d and its cause disagree" % (f if f is not None else -1))
        if k in ("vassal_joined_war", "vassal_refused", "overlord_defended"):   # V7
            enemy = w.one(e, "enemy")
            prin = w.one(e, "vassal") if k == "overlord_defended" else w.one(e, "overlord")
            ok = False
            for c in w.cause_list(e):
                if w.key(c) == "war_declared" and {w.one(c, "attacker"), w.one(c, "defender")} == {prin, enemy}:
                    ok = True
                    if k == "vassal_joined_war" and (w.val(e, "side") == 0) != (w.one(c, "defender") == prin):
                        ok = False
            if not ok:
                out.append(pre % e + "%s does not follow its war" % k)
        if k == "vassal_rebelled":   # V8
            v, o = w.one(e, "rebel"), w.one(e, "overlord")
            ok = False
            for c in w.of("claim", "claim_settlements"):
                if e in w.cause_list(c) and w.one(c, "claimant") == v and w.one(c, "holder") == o and \
                        w.year(c) == w.year(e):
                    if any(w.key(d) == "war_declared" and c in w.cause_list(d) and w.one(d, "attacker") == v
                           for d in w.of("war_declared")):
                        ok = True
            if not ok:
                out.append(pre % e + "vassal_rebelled without its war")
        if k == "vassal_freed":   # V9
            h, cs = w.val(e, "how"), w.cause_list(e)
            v, o = w.one(e, "vassal"), w.one(e, "overlord")
            ok = True
            if h in (0, 1):
                ok = False
                for c in cs:
                    if w.key(c) in ("peace", "war_won", "truce"):
                        wd = war_of_ending(w, c)
                        r125 = rebellion_of_war(w, wd) if wd else 0
                        if r125 and w.one(r125, "rebel") == v and w.one(r125, "overlord") == o:
                            ok = True
                    if h == 0 and w.key(c) == "civ_conquered" and w.one(c, "civilization") == o and \
                            w.one(c, "conqueror") == v:
                        ok = True
            elif h == 2:
                ok = w.ending(o) in cs and w.ending(o) != 0
            elif h == 3:
                ok = any(w.key(c) == "vassal_submitted" and w.one(c, "vassal") == o for c in cs)
            elif h == 5 and V035:   # FA-01a 5 V9 (amended): the bond's 121 and exactly one reason
                r = next((x for x in w.vassal_rows() if (x[1], x[3]) == (v, o) and x[8] == e), None) or \
                    bond_in_year(w, v, o, w.year(e))
                others = [c for c in cs if r is None or c != r[7]]
                ok = r is not None and r[7] in cs and len(others) == 1 and (
                    (w.key(others[0]) == "vassal_joined_war" and w.one(others[0], "vassal") == v and
                     w.one(others[0], "overlord") == o) or
                    (w.key(others[0]) == "war_declared" and o in (w.one(others[0], "attacker"),
                                                                  w.one(others[0], "defender"))))
            if not ok:
                out.append(pre % e + "vassal_freed how %d and its cause disagree" % (h if h is not None else -1))
        if k == "vassal_absorbed":   # V10
            if w.ending(w.one(e, "vassal")) != e:
                out.append(pre % e + "vassal_absorbed is not the vassal's end")
        if k == "settlements_ceded":   # V11
            if not any(w.key(c) in ("peace", "war_won", "vassal_submitted", "vassal_refused") for c in w.cause_list(e)):
                out.append(pre % e + "settlements_ceded without its cause")
        if k == "region_renamed":   # V12
            r = w.val(e, "rule")
            if r is not None and not 1 <= r <= 8:
                out.append(pre % e + "value rule %d outside 1 to 8" % r)
        if k == "blight":
            s = w.val(e, "strength")
            if s is not None and not 1 <= s <= 3:
                out.append(pre % e + "value strength %d outside 1 to 3" % s)
        if k == "figure_died" and w.val(e, "how") != 2:   # V13
            if any(w.key(c) in DEED_KINDS_V13 for c in w.cause_list(e)):
                out.append(pre % e + "figure_died cites a deed of its life")
        if V035 and k == "vassal_rebelled":   # FA-01a 5 V14 (after V13, in event id order)
            m = w.val(e, "motive")
            if not v14_ok(w, e):
                out.append(pre % e + "vassal_rebelled motive %d and its cause disagree" % (m if m is not None else -1))
    for r in w.vassal_rows():
        rk = "corrupt table 'relation': row (%d, %d, %d, %d, %s, %d): " % (r[0], r[1], r[2], r[3], r[4], r[5])
        s = r[7]
        if not (r[0] == r[2] == CIV and r[1] != r[3] and w.key(s) == "vassal_submitted" and w.year(s) == r[5] and
                w.one(s, "vassal") == r[1] and w.one(s, "overlord") == r[3]):
            out.append(rk + "vassal since_event %d is not a vassal_submitted of the pair" % s)
        if r[6] is not None:
            u = r[8]
            ku = w.key(u)
            ok = (ku in ("vassal_freed", "vassal_absorbed") and w.one(u, "vassal") == r[1] and
                  w.one(u, "overlord") == r[3]) or u in (w.ending(r[1]), w.ending(r[3]))
            if not ok:
                out.append(rk + "vassal until_event %d does not end the bond" % u)
        for c in (r[1],):
            lo, hi = r[5], (r[6] if r[6] is not None else w.end + 1)
            for q in w.vassal_rows():
                if q is r:
                    continue
                qlo, qhi = q[5], (q[6] if q[6] is not None else w.end + 1)
                y = max(lo, qlo)
                if y < min(hi, qhi) and (q[1] == c or q[3] == c) and q[5] >= r[5]:
                    out.append(rk + "vassal rows overlap for c%d in %d" % (c, y))
                    break
    return out


def v14_ok(w, e):
    """FA-01a 5 V14 on a 125 e: motive 3 cites a disposition_turned; 6 cites a war_declared w with the rebel as
    defender and the overlord not a principal, and no 128 of the pair (O overlord, V vassal) has an id between w and
    e; 7 cites a 124 of the pair with counted 1. Other motives: no condition."""
    m, cs = w.val(e, "motive"), w.cause_list(e)
    v, o = w.one(e, "rebel"), w.one(e, "overlord")
    if m == 3:
        # FA-05 13 (FA-01a audit A1): a turn of the two realms' races (either order) with change 0; integration
        # ruling L-C3: only when the catalogue is 0.42.0's (battle holds `ordered`), as FA-04a I-9 for new checks
        if V042 and "ordered" in w.val_seq.get(w.kid.get("battle"), {}):
            rv, ro = (w.civ[v][2] if v in w.civ else None), (w.civ[o][2] if o in w.civ else None)
            return any(w.key(c) == "disposition_turned" and w.val(c, "change") == 0 and
                       {w.one(c, "race_a"), w.one(c, "race_b")} == {rv, ro} for c in cs)
        return any(w.key(c) == "disposition_turned" for c in cs)
    if m == 6:
        for c in cs:
            if w.key(c) == "war_declared" and w.one(c, "defender") == v and w.one(c, "attacker") != o:
                if not any(c < x < e and w.one(x, "overlord") == o and w.one(x, "vassal") == v
                           for x in w.of("overlord_defended")):
                    return True
        return False
    if m == 7:
        return any(w.key(c) == "vassal_refused" and w.val(c, "counted") == 1 and w.one(c, "vassal") == v and
                   w.one(c, "overlord") == o for c in cs)
    return True


def joined_war_of(w, j):
    """The war_declared a joining event j (68, 123, 128) cites, 0 none."""
    return next((c for c in w.cause_list(j) if w.key(c) == "war_declared"), 0)


def open_war_events_at(w, c, x):
    """FA-01a 2.3 A5 on rows (reading T-8): the war_declared ids of the wars in which c fights at event x, by the war
    rows in force at x: a principal row's since_event, or the war cited by the event that opened c's joined row."""
    out = set()
    for r in w.rel:
        if r[4] != "war" or c not in (r[1], r[3]) or not w.in_force_at_event(r, x):
            continue
        s = r[7]
        if w.key(s) == "war_declared":
            if c in (w.one(s, "attacker"), w.one(s, "defender")):
                out.add(s)
            continue
        z = w.one(s, "vassal") if w.key(s) == "vassal_joined_war" else w.one(s, "overlord") \
            if w.key(s) == "overlord_defended" else w.one(s, "ally") if w.key(s) == "ally_joined_war" else 0
        if z == c or w.key(s) == "ally_joined_war":
            d = joined_war_of(w, s)
            if d:
                out.add(d)
    return sorted(out)


def principal_row(w, d):
    """The principal war row of war_declared d (since_event d), None."""
    return next((r for r in w.rel if r[4] == "war" and r[7] == d), None)


def last_reset(w, r, x):
    """Reading T-9: the last reset of a bond's defiance count before event x: its 121, the refusal of a defiant town,
    the ending of a lost rebellion of the bond."""
    v, o = r[1], r[3]
    last = r[7]
    for z in w.of("settlements_ceded"):
        for c in w.cause_list(z):
            if w.key(c) == "vassal_refused" and w.one(c, "vassal") == v and w.one(c, "overlord") == o and \
                    r[7] < c < x:
                last = max(last, c)
    for e in w.of("vassal_rebelled"):
        if (w.one(e, "rebel"), w.one(e, "overlord")) != (v, o) or not r[7] < e < x:
            continue
        for d in w.of("war_declared"):
            if rebellion_of_war(w, d) == e:
                end = war_ending(w, d)
                if end and end < x and ending_winner(w, end) == o:
                    last = max(last, end)
    return last


def story(w, r):
    """FA-01a 4.1 step 1: S(b) of a vassal row (reading T-4), ascending."""
    v, o = r[1], r[3]
    hi = r[6] if r[6] is not None else w.end
    out = {r[7]}
    out |= {e for e in w.of("vassal_rebelled") if (w.one(e, "rebel"), w.one(e, "overlord")) == (v, o) and
            r[5] <= w.year(e) <= hi}
    be = bond_end(w, r)
    if be is not None:
        z = be[1]
        if w.key(z) == "vassal_absorbed" or (w.key(z) == "vassal_freed" and w.val(z, "how") in (0, 1, 2, 5)):
            out.add(z)
    return sorted(out)


def pinned(w):
    """FA-01a 4.1: the pinned vassal events P (ascending)."""
    bonds = []
    for r in w.vassal_rows():
        S = story(w, r)
        ks = {w.key(x) for x in S}
        if "vassal_rebelled" in ks or "vassal_absorbed" in ks:
            sc = 3
        elif any(w.key(x) == "vassal_freed" and w.val(x, "how") in (2, 5) for x in S):
            sc = 2
        elif r[6] is None:
            sc = 1
        else:
            sc = 0
        bonds.append((sc, (r[6] if r[6] is not None else w.end) - r[5], r[7], S))
    return pin_walk(bonds)


def violations_035(w, t):
    """FA-01a 6.1 to 6.4, 6.5 (on rows: T-8, the refusal's years, motive 7's last refusal) and 6.6 (|P|)."""
    out = []
    ay, rry, crr = t["abandoned_years"], t["release_reason_years"], t["call_resent_years"]
    defended = w.of("overlord_defended")
    for e in w.of("vassal_rebelled"):
        v, o, y = w.one(e, "rebel"), w.one(e, "overlord"), w.year(e)
        pair128 = [x for x in defended if w.one(x, "overlord") == o and w.one(x, "vassal") == v]
        # 6.1 (reading T-1)
        if any(x < e and w.year(x) == y for x in pair128):
            out.append("6.1: e%d in the year of a 128 of the pair" % e)
        for x in pair128:
            row = next((r for r in w.rel if r[4] == "war" and r[7] == x), None)
            d = joined_war_of(w, x)
            pr = principal_row(w, d) if d else None
            if x < e and row is not None and w.in_force_at_event(row, e) and pr is not None and \
                    w.in_force_at_event(pr, e):
                out.append("6.1: e%d while c%d fights for c%d (e%d)" % (e, o, v, x))
        m = w.val(e, "motive")
        if m == 6:   # 6.2 (reading T-2)
            ws = [c for c in w.cause_list(e) if w.key(c) == "war_declared"]
            if len(ws) != 1:
                out.append("6.2: e%d motive 6 cites %d wars" % (e, len(ws)))
            else:
                wd = ws[0]
                pr = principal_row(w, wd)
                opened = pr is not None and w.in_force_at_event(pr, e)
                if not (opened or w.year(wd) >= y - ay):
                    out.append("6.2: e%d's war e%d neither open nor within %d years" % (e, wd, ay))
                if any(wd < x < e for x in pair128):
                    out.append("6.2: e%d: a 128 of the pair after its war e%d" % (e, wd))
        if m == 1:   # 6.5 on rows (reading T-8)
            ws = open_war_events_at(w, o, e)
            cited = [c for c in w.cause_list(e) if w.key(c) == "war_declared"]
            if not ws or cited != [ws[-1]]:
                out.append("6.5: e%d motive 1 cites %s, open wars of c%d %s" % (e, cited, o, ws))
        if m == 7:
            r = bond_holding(w, v, o, e)
            if r is None:
                out.append("6.5: e%d motive 7 outside a bond" % e)
            else:
                lr = [x for x in w.of("vassal_refused") if (w.one(x, "vassal"), w.one(x, "overlord")) == (v, o) and
                      w.val(x, "counted") == 1 and last_lost_end(w, r, e) < x < e]
                if not lr or lr[-1] not in w.cause_list(e):
                    out.append("6.5: e%d motive 7 does not cite the bond's last refusal" % e)
        if m == 3 and not any(w.key(c) == "disposition_turned" for c in w.cause_list(e)):
            out.append("6.5: e%d motive 3 without a recorded hatred" % e)
    for x in w.of("vassal_refused"):   # 6.5: motives 4 and 5 by the bond's age
        r = bond_holding(w, w.one(x, "vassal"), w.one(x, "overlord"), x)
        m = w.val(x, "motive")
        if r is None or m not in (4, 5):
            continue
        young = w.year(x) - r[5] < crr
        if (m == 5) != young:
            out.append("6.5: refusal e%d motive %d at bond age %d" % (x, m, w.year(x) - r[5]))
    for z in w.of("vassal_freed"):   # 6.3 (reading T-7) and 6.4
        if w.val(z, "how") != 5:
            continue
        v, o, y = w.one(z, "vassal"), w.one(z, "overlord"), w.year(z)
        r = next((q for q in w.vassal_rows() if (q[1], q[3]) == (v, o) and q[8] == z), None)
        if r is None:
            out.append("6.3: e%d closes no bond" % z)
            continue
        svc = [j for j in w.of("vassal_joined_war") if (w.one(j, "vassal"), w.one(j, "overlord")) == (v, o) and
               r[7] < j < z]
        wars = [d for d in w.of("war_declared") if d < z and o in (w.one(d, "attacker"), w.one(d, "defender")) and
                principal_row(w, d) is not None and w.in_force_at_event(principal_row(w, d), z)]
        want = release_reason_035(svc[-1] if svc else 0, w.year(svc[-1]) if svc else 0, y, rry, wars)
        if not want or want not in w.cause_list(z):
            out.append("6.3: release e%d: reason e%d not cited (causes %s)" % (z, want, w.cause_list(z)))
        for x in w.of("vassal_tribute"):
            if (w.one(x, "payer"), w.one(x, "payee")) == (v, o) and w.year(x) == y and x > z:
                out.append("6.4: tribute e%d after release e%d in %d" % (x, z, y))
    P = pinned(w)
    if len(P) > SUMMARY_VASSAL_PINNED or (w.vassal_rows() and not P):
        out.append("6.6: |P| = %d" % len(P))
    return out


def last_lost_end(w, r, x):
    """The ending of the last lost rebellion of bond r before event x (the bond's 121 when none): FA-01a 1.7's reset."""
    v, o = r[1], r[3]
    last = r[7]
    for e in w.of("vassal_rebelled"):
        if (w.one(e, "rebel"), w.one(e, "overlord")) != (v, o) or not r[7] < e < x:
            continue
        for d in w.of("war_declared"):
            if rebellion_of_war(w, d) == e:
                end = war_ending(w, d)
                if end and end < x and ending_winner(w, end) == o:
                    last = max(last, end)
    return last


def violations(w, t):
    """Section 18 on rows: invariants 1, 2, 3, 5, 6 (T-R11), 7 (defiance count), 8, 9, 10, 12 (strength), 13 (V13)."""
    out = []
    vr = w.vassal_rows()
    E = w.end
    # 1 one level (by years: in force at Y when since <= Y < until)
    for r in vr:
        hi = r[6] if r[6] is not None else E + 1
        for q in vr:
            if q is r:
                continue
            qhi = q[6] if q[6] is not None else E + 1
            y = max(r[5], q[5])
            if y < min(hi, qhi) and (q[1] == r[1] or q[3] == r[1]):
                out.append("1: c%d is a vassal of c%d and %s c%d in %d" % (r[1], r[3], "of" if q[1] == r[1] else
                                                                           "overlord of", q[1] if q[3] == r[1] else
                                                                           q[3], y))
                break
    # 2 opened by a 121, closed by a 126, 127 or a side's end; none in force after a side's ended_year
    for r in vr:
        if w.key(r[7]) != "vassal_submitted":
            out.append("2: row %d-%d opened by e%d" % (r[1], r[3], r[7]))
        if r[6] is not None and not (w.key(r[8]) in ("vassal_freed", "vassal_absorbed") or
                                     r[8] in (w.ending(r[1]), w.ending(r[3]))):
            out.append("2: row %d-%d closed by e%d" % (r[1], r[3], r[8]))
        for c in (r[1], r[3]):
            ey = w.ended_year(c)
            if ey is not None and (r[6] is None or r[6] > ey + 1):
                out.append("2: row %d-%d in force after c%d ended in %d" % (r[1], r[3], c, ey))
    # 3 no war or claim names a bound pair, but for a rebellion's
    for x in w.of("war_declared", "claim", "claim_settlements"):
        if w.key(x) == "war_declared":
            a, b = w.one(x, "attacker"), w.one(x, "defender")
            reb = rebellion_of_war(w, x)
        else:
            a, b = w.one(x, "claimant"), w.one(x, "holder")
            reb = next((c for c in w.cause_list(x) if w.key(c) == "vassal_rebelled"), 0)
        ov = w.ov_at_event(x)
        if bound(ov, lambda p, q: w.allied_at_event(p, q, x), a, b):
            if not (reb and {w.one(reb, "rebel"), w.one(reb, "overlord")} == {a, b}):
                out.append("3: %s e%d names the bound pair %d-%d" % (w.key(x), x, a, b))
    # 5 a 121's kind 40: at most one, same year, from V to O, no region change with it
    for e in w.of("vassal_submitted"):
        cs = [x for x in w.of("settlements_ceded") if e in w.cause_list(x)]
        if len(cs) > 1:
            out.append("5: e%d is cited by %d kind 40" % (e, len(cs)))
        for x in cs:
            if w.year(x) != w.year(e) or w.one(x, "from") != w.one(e, "vassal") or w.one(x, "to") != w.one(e, "overlord"):
                out.append("5: e%d's kind 40 e%d" % (e, x))
            if any(rc[4] == x for rc in w.rc):
                out.append("5: e%d's kind 40 e%d moves a region" % (e, x))
    # 6 tribute periods (T-R11) and 7 the defiance count
    ty = t["tribute_years"]
    for r in vr:
        K = 0
        for x in w.of("vassal_tribute"):
            if r[7] in w.cause_list(x) and w.val(x, "forfeit") == 0:
                K += w.val(x, "periods")
                if r[5] + K * ty > w.bound_year(x):
                    out.append("6: e%d's periods run past its year" % x)
        if t["defiance_max"] > 0:   # FA-01a 7.4 (validation F4, reading T-9): the count since the last reset
            for x in w.of("vassal_refused"):
                # FA-01a integration: the refusal must be of the pair (bond_holding matches by ids and years only)
                if (w.one(x, "vassal"), w.one(x, "overlord")) != (r[1], r[3]) or \
                        bond_holding(w, r[1], r[3], x) is not r or w.val(x, "counted") != 1:
                    continue
                cited = [z for z in w.of("settlements_ceded") if x in w.cause_list(z)]
                if not cited:
                    continue
                lo = last_reset(w, r, x)
                n = sum(1 for y in w.of("vassal_refused") if lo < y <= x and w.val(y, "counted") == 1 and
                        (w.one(y, "vassal"), w.one(y, "overlord")) == (r[1], r[3]) and
                        bond_holding(w, r[1], r[3], y) is r)
                if n % t["defiance_max"] != 0:
                    out.append("7: kind 40 e%d cites refusal e%d, count %d" % (cited[0], x, n))
    # 8 rebellions and their wars; a rebel winner pays and receives no cost
    for e in w.of("vassal_rebelled"):
        v, o = w.one(e, "rebel"), w.one(e, "overlord")
        wds = [d for d in w.of("war_declared") if rebellion_of_war(w, d) == e]
        if len(wds) != 1 or w.year(wds[0]) != w.year(e) or w.one(wds[0], "attacker") != v:
            out.append("8: e%d has no war of its own" % e)
            continue
        end = war_ending(w, wds[0])
        if end:
            win = ending_winner(w, end)
            # the pair's 126 only (a 126 how 4 of another bond may cite the ending as its overlord's last war end);
            # a bond that ended during the war (reading T-R26) has none
            freed = [z for z in w.of("vassal_freed") if end in w.cause_list(z) and w.one(z, "vassal") == v and
                     w.one(z, "overlord") == o and w.val(z, "how") in (0, 1)]   # FA-01a 7.4 (validation F5)
            if not any(r[1] == v and r[3] == o and r[7] < e and (r[6] is None or r[8] >= end) for r in vr):
                continue
            if w.key(end) == "truce" or win == v:
                if len(freed) != 1 or w.val(freed[0], "how") != (1 if w.key(end) == "truce" else 0):
                    out.append("8: e%d's ending e%d does not free the rebel" % (e, end))
                costs = [z for z in w.ev if end in w.cause_list(z) and
                         w.key(z) in ("region_ceded", "tribute", "settlements_ceded")]
                if costs:
                    out.append("8: e%d's ending e%d writes a cost %s" % (e, end, [w.key(z) for z in costs]))
            elif win == o and freed:
                out.append("8: e%d lost but e%d frees the rebel" % (e, freed[0]))
    # 9 the bar after a lost rebellion
    bar = t["rebel_bar_years"]
    for e in w.of("vassal_rebelled"):
        v, o = w.one(e, "rebel"), w.one(e, "overlord")
        for e2 in w.of("vassal_rebelled"):
            if e2 <= e or (w.one(e2, "rebel"), w.one(e2, "overlord")) != (v, o):
                continue
            wds = [d for d in w.of("war_declared") if rebellion_of_war(w, d) == e]
            end = war_ending(w, wds[0]) if wds else 0
            if end and ending_winner(w, end) == o and w.year(e2) < w.year(end) + bar and \
                    bond_holding(w, v, o, e2) is bond_holding(w, v, o, e):
                out.append("9: e%d in %d before the bar of %d" % (e2, w.year(e2), w.year(end) + bar))
    # 10 absorption
    for e in w.of("vassal_absorbed"):
        v, o = w.one(e, "vassal"), w.one(e, "overlord")
        for s in w.stl.values():
            if s[8] == v and s[12] is None:
                out.append("10: settlement %d of absorbed c%d stands" % (s[0], v))
        for rc in w.rc:
            if rc[3] == v and rc[2] is None:
                out.append("10: region %d still held by absorbed c%d" % (rc[0], v))
        if w.one(e, "overlord") != o:
            out.append("10: e%d" % e)
    # 12 kind 92's strength (9.2)
    if "_blight" in t:
        st, gr = t["_blight"]
        for e in w.of("blight"):
            if w.val(e, "strength") != strength(w.val(e, "dead") or 0, st, gr):
                out.append("12: blight e%d strength %s" % (e, w.val(e, "strength")))
    for e in w.of("region_renamed"):
        r = w.val(e, "rule")
        if r is None or not 1 <= r <= 8:
            out.append("12: region_renamed e%d rule %r" % (e, r))
    # 13 V13
    for e in w.of("figure_died"):
        if w.val(e, "how") != 2 and any(w.key(c) in DEED_KINDS_V13 for c in w.cause_list(e)):
            out.append("13: figure_died e%d cites a deed of its life" % e)
    if V035:
        out += violations_035(w, t)
    return out


def bond_end(w, r):
    """(word, event id) of a closed row (T-R6); None for an open row."""
    if r[6] is None:
        return None
    u = r[8]
    if w.key(u) == "vassal_freed":
        return END_WORD[w.val(u, "how")], u
    if w.key(u) == "vassal_absorbed":
        return "absorbed", u
    for z in w.of("vassal_freed"):
        if u in w.cause_list(z) and w.one(z, "vassal") == r[1] and w.one(z, "overlord") == r[3]:
            return END_WORD[w.val(z, "how")], z
    return "ended", u


def stats_of_tables(w):
    """16.1's [stats] keys in order (T-R5, T-R7, T-R12)."""
    sub = w.of("vassal_submitted")
    trib = w.of("vassal_tribute")
    ref = w.of("vassal_refused")
    freed = w.of("vassal_freed")
    how = lambda h: sum(1 for e in freed if w.val(e, "how") == h)   # noqa: E731
    ind = [d for d in w.of("war_declared") if rebellion_of_war(w, d)]
    outc = [rebellion_outcome(w, d) for d in ind]
    ends = [e for e in w.of("peace", "war_won") if not (war_of_ending(w, e) and
                                                         rebellion_of_war(w, war_of_ending(w, e)))]
    sub_war = sum(1 for e in sub if w.val(e, "how") == 0)
    c40 = w.of("settlements_ceded")
    bl = [0, 0, 0]
    for e in w.of("blight"):
        s = w.val(e, "strength")
        if s in (1, 2, 3):
            bl[s - 1] += 1
    return [
        ("vassal_submissions", len(sub)), ("vassal_submissions_war", sub_war),
        ("vassal_submissions_threat", sum(1 for e in sub if w.val(e, "how") == 1)),
        ("vassal_bonds_at_end", sum(1 for r in w.vassal_rows() if r[6] is None)),
        ("vassal_tribute_events", sum(1 for e in trib if w.val(e, "forfeit") == 0)),
        ("vassal_tribute_people", sum(w.val(e, "people") for e in trib if w.val(e, "forfeit") == 0)),
        ("vassal_forfeits", sum(1 for e in trib if w.val(e, "forfeit") == 1)),
        ("vassal_calls_joined", len(w.of("vassal_joined_war"))), ("vassal_calls_refused", len(ref)),
        ("vassal_calls_excused", sum(1 for e in ref if w.val(e, "counted") == 0)),
        ("overlords_defended", len(w.of("overlord_defended"))), ("rebellions", len(w.of("vassal_rebelled"))),
        ("rebellions_won", outc.count("won")), ("rebellions_truce", outc.count("truce")),
        ("rebellions_lost", outc.count("lost")),
        ("vassals_freed_fall", how(2)), ("vassals_freed_submission", how(3)), ("vassals_freed_weak", how(4)),
        ("vassals_released", how(5)), ("vassals_let_go", how(6)), ("vassals_absorbed", len(w.of("vassal_absorbed"))),
        ("settlements_ceded_submission", sum(1 for x in c40 if any(w.key(c) == "vassal_submitted"
                                                                    for c in w.cause_list(x)))),
        ("settlements_ceded_defiance", sum(1 for x in c40 if any(w.key(c) == "vassal_refused"
                                                                  for c in w.cause_list(x)))),
        ("wars_ended_in_submission_permille", (sub_war * 1000 // len(ends)) if ends else "-"),
        ("blights_by_strength", "%d/%d/%d" % tuple(bl)),
    ] + (stats_035(w) if V035 else [])


def stats_035(w):
    """FA-01a 4.5 (reading T-11): appended after blights_by_strength, in this order."""
    rm = [0] * (MOTIVE_RANGE_035[125][1] + 1)
    for e in w.of("vassal_rebelled"):
        m = w.val(e, "motive")
        if m is not None and 0 <= m < len(rm):
            rm[m] += 1
    fm = [0] * (MOTIVE_RANGE_035[124][1] + 1)
    for e in w.of("vassal_refused"):
        m = w.val(e, "motive")
        if m is not None and 0 <= m < len(fm):
            fm[m] += 1
    return [("rebellion_motives", "/".join(str(x) for x in rm)), ("refusal_motives", "/".join(str(x) for x in fm)),
            ("vassal_summary_pinned", len(pinned(w)))]


def span(r):
    return "%d-%s" % (r[5], "E" if r[6] is None else r[6])


def bond_line(w, r):
    v, o, e = r[1], r[3], r[7]
    line = "  c%d %s under c%d %s: %s, %s, e%d" % (v, w.name(v), o, w.name(o), span(r), HOW_121[w.val(e, "how")], e)
    tr = [x for x in w.of("vassal_tribute") if e in w.cause_list(x) and w.val(x, "forfeit") == 0]
    if tr:
        n, p = len(tr), sum(w.val(x, "people") for x in tr)
        if V042:   # FA-05 6 item 5
            line += "; tribute %d %s, %d %s" % (n, "time" if n == 1 else "times", p, "person" if p == 1 else "people")
        else:
            line += "; tribute %d times, %d people" % (n, p)
    j = [x for x in w.of("vassal_joined_war") if e in w.cause_list(x)]
    f = [x for x in w.of("vassal_refused") if e in w.cause_list(x)]
    if j or f:
        line += "; joined %d, refused %d" % (len(j), len(f))
    rb = [x for x in w.of("vassal_rebelled") if e in w.cause_list(x)]
    if rb:
        line += "; rebelled " + ", ".join("e%d%s" % (x, " (lost)" if V035 and rebellion_lost(w, x) else "") for x in rb)
    be = bond_end(w, r)
    if be is not None:
        line += "; %s e%d" % be
    return line


def rebellion_lost(w, e):
    """FA-01a 4.3: the rebellion e counted lost by L-V12 (rebellion_outcome of its war)."""
    wd = next((d for d in w.of("war_declared") if rebellion_of_war(w, d) == e), 0)
    return bool(wd) and rebellion_outcome(w, wd) == "lost"


def vassalage_block(w, level):
    """16.1's [vassalage] block."""
    rows = sorted(w.vassal_rows(), key=lambda r: (r[5], r[1], r[3]))
    o = ["[vassalage]"]
    if not w.of("vassal_submitted"):
        return o + ["vassalage: none"]
    st = dict(stats_of_tables(w))
    ends = {k: 0 for k in list(END_WORD.values()) + ["absorbed", "ended"]}
    for r in rows:
        be = bond_end(w, r)
        if be is not None:
            ends[be[0]] += 1
    o.append("vassalage: %d submitted (%d after a war, %d under threat), %d standing at E; ended: %d won in war, %d by "
             "a truce, %d at the overlord's fall, %d by the overlord's submission, %d by weakness, %d released, %d let "
             "go, %d absorbed, %d with the vassal's end" %
             (st["vassal_submissions"], st["vassal_submissions_war"], st["vassal_submissions_threat"],
              st["vassal_bonds_at_end"], ends["won"], ends["truce"], ends["overlord fell"], ends["overlord bowed"],
              ends["outgrew"], ends["released"], ends["let go"], ends["absorbed"], ends["ended"]))
    lines = []
    if level == "full":
        lines = [bond_line(w, r) for r in rows]
    elif len(w.civ) <= SUMMARY_LINES_CIVS:
        keep = [r for r in rows if r[6] is None or (bond_end(w, r) or ("",))[0] in ("won", "truce", "absorbed")]
        lines = [bond_line(w, r) for r in keep[:SUMMARY_VASSALS_MAX]]
        if len(keep) > SUMMARY_VASSALS_MAX:
            lines.append("  and %d more" % (len(keep) - SUMMARY_VASSALS_MAX))
    joined = w.of("vassal_joined_war")
    ind = [d for d in w.of("war_declared") if rebellion_of_war(w, d)]
    open_e = sum(1 for d in ind if rebellion_outcome(w, d) == "open")
    calls = "calls: %d joined (%d in defence, %d in attack), %d refused (%d excused); overlords came %d" % (
        len(joined), sum(1 for e in joined if w.val(e, "side") == 0), sum(1 for e in joined if w.val(e, "side") == 1),
        st["vassal_calls_refused"], st["vassal_calls_excused"], st["overlords_defended"])
    reb = "rebellions: %d; won %d, truce %d, lost %d, open at E %d" % (st["rebellions"], st["rebellions_won"],
                                                                     st["rebellions_truce"], st["rebellions_lost"],
                                                                     open_e)
    return o + lines + [calls, reb]


def civ_lines(w, c, level):
    """16.1 [civilizations]: the lines appended after `allies:` (T-R8)."""
    rows = sorted(w.vassal_rows(), key=lambda r: (r[5], r[1], r[3]))
    out = ["  overlord: c%d %s %s" % (r[3], w.name(r[3]), span(r)) for r in rows if r[1] == c]
    mine = [r for r in rows if r[3] == c]
    line = "  vassals: %d" % len(mine)
    now = sorted(r[1] for r in mine if r[6] is None)
    if now:   # FA-01a 4.4: names, as allies: (revises L-V4, L-V11)
        line += "; at the end: " + ", ".join(("c%d %s" % (z, w.name(z))) if V035 else "c%d" % z for z in now)
    out.append(line)
    if level == "full":
        for r in mine:
            be = bond_end(w, r)
            out.append("    c%d %s: %s, %s" % (r[1], w.name(r[1]), span(r), "standing" if be is None else be[0]))
    return out


# ---------------------------------------------------------------------------
# The replay (2 to 8): VassalageSubsystem inside p3_conflict_reference.World (flags `fa01` and `vassalage`), installed
# after the alliances; its seams in conflict (claims, declarations, deterrence, fear, end_war, the Q4 budget), the
# alliances (bloc, formation, origin, calls), figures (8.5, F3, 9.2), renaming (9.1), pantheon, artifacts (6.4's
# readers) and the dark deed (8.1's targets, 12's answer) are marked "FA-01" in those files.
# ---------------------------------------------------------------------------

def _pcr():
    import p3_conflict_reference as pcr
    return pcr


REL = "vassal"


class Vassalage:
    """VassalageSubsystem (2 to 8) with its VassalView and VassalTerms for a conflict World w."""

    def __init__(self, w, dat, inp):
        import core_reference as cr
        self.w = w
        self.t = dat.vassalage
        self.at = dat.alliances
        for s in STREAMS:
            w.keys[s] = cr.stream_key(inp.seed, s)
        self.bonds = {}          # vassal -> {o, since, event, next, weak_since, defiance, ab_until, ab_war, barred, closed}
        self.cursor = 1
        self.answered = set()    # 12, 5.1 step 4: wars answered in their own step (skipped and erased by the log)
        self.count = {k[0]: 0 for k in KINDS}   # 14.1 telling
        self.log = []            # decisions, for the replay invariants (not state)
        self.draws = 0
        self.ended = []          # (vassal, overlord, bond event, since, next, year) of every dropped bond
        al = w.alliances
        if al is not None:       # invariant 11: the bloc shares of the alliance's pair before and after forming
            orig = al.form

            def form(x, y, *a, **k):
                before = (al.bs(x), al.bs(y))
                orig(x, y, *a, **k)
                self.log.append(("bloc", w.year, len(w.events), before, (al.bs(x), al.bs(y))))
            al.form = form

    # --- the VassalView (2.3) and 7.1, 8.1. Reading T-R23: a bond with an ended side, or one marked closed while
    # its 126 waits for a quiet budget, is not seen by the view or the rules; only housekeeping acts on it.
    def _live(self, v):
        b = self.bonds.get(v)
        return b is not None and not b["closed"] and self.w.alive(v) and self.w.alive(b["o"])

    def overlord(self, c):
        return self.bonds[c]["o"] if self._live(c) else 0

    def vassals(self, c):
        return [v for v in sorted(self.bonds) if self.bonds[v]["o"] == c and self._live(v)]

    def bond_event(self, v):
        return self.bonds[v]["event"] if self._live(v) else 0

    def allies(self, c):
        return self.w.allies_of(c)

    def bloc_members(self, c):
        o = self.overlord(c)
        base = o if o else c
        out = {base} | set(self.allies(base)) | set(self.vassals(base))
        for z in self.allies(base):
            out |= set(self.vassals(z))
        return sorted(out)

    def bs(self, c):
        """7.1 with the live shares."""
        return min(1000, sum(self.w.share(m) for m in self.bloc_members(c)))

    def bound(self, a, b):
        oa, ob = self.overlord(a), self.overlord(b)
        if oa == 0 and ob == 0:
            return False
        return bound({a: oa, b: ob}, self.w.allied, a, b)

    # --- reads
    def free(self, c):
        w = self.w
        cv = w.civ(c)
        return cv["ended_year"] is None and w.visible(cv) and not w.hides(c)

    def tau(self, c):
        fv = self.w.figures
        return fv.temper(c) if fv is not None else -1

    def f(self, c):
        return self.w.force(c)

    def d(self, x, y):
        return self.w.disp(x, y)

    def seat(self, c):
        cv = self.w.civ(c)
        return self.w.stl(cv["capital"])["region"] if cv["capital"] else cv["home_region"]

    def draw(self, stream, a, b, k, year=None):
        import p3_names_reference as pnr
        self.draws += 1
        if year is None:
            return self.w.draw(stream, a, b, k)
        return pnr.draw(self.w.keys[stream], year, a, b, k)

    def quiet(self):
        return self.w.quiet_used is not None

    def qel(self, c):
        return self.w.quiet_events_left(c)

    def attacking_now(self, c):
        return any(war["open"] and war["a"] == c for war in self.w.wars)

    def serving(self, v, o):
        return any(war["open"] and any(r["open"] and r["z"] == v and r["partner"] == o for r in war.get("allies", ()))
                   for war in self.w.wars)

    def abandoned(self, b, Y):
        """FA-01a 1.1 (FA-01 5.1 before 0.35.0: abandoned_until != 0 and >= Y, T-R3)."""
        if not V035:
            return b["ab_until"] != 0 and b["ab_until"] >= Y
        return abandoned_035(b["ab_war"], b["ab_war"] and self.w.war_open(b["ab_war"]), Y, b["ab_until"])

    def overlord_serving(self, O, V):
        """FA-01a 1.2 R2b: O fights, by an open joined record, in an open war in which V is a principal on its side."""
        return any(war["open"] and V in (war["a"], war["b"]) and
                   any(r["open"] and r["z"] == O and r["partner"] == V for r in war.get("allies", ()))
                   for war in self.w.wars)

    def open_war_events(self, c):
        """FA-01a 2.3 A5: the war_declared ids of the open wars counted by open_wars_of(c), ascending."""
        return sorted(war["w"] for war in self.w.wars if war["open"] and
                      (c in (war["a"], war["b"]) or any(r["open"] and r["z"] == c for r in war.get("allies", ()))))

    def open_principal_wars(self, c):
        return sorted(war["w"] for war in self.w.wars if war["open"] and c in (war["a"], war["b"]))

    def corrupt_event(self, c):
        w = self.w
        if w.figures is None or w.artifacts is None:
            return 0
        return w.figures.reign_brief(c)["corrupt_event"]

    # --- writes
    def emit(self, key, participants, values=(), causes=(), region=0, settlement=0, tell=True):
        n = self.count[K[key]]
        self.count[K[key]] += 1
        vals = tuple(values) + ((n % 3,) if tell else ())
        return self.w.append(key, region=region, settlement=settlement, participants=participants, values=vals,
                             causes=tuple(sorted(set(causes) - {0})))

    def credit(self, a, b, units, e):
        """8.7: RelationsSubsystem::credit (acts only when the races differ)."""
        w = self.w
        rel = w.race_relations
        ra, rb = w.race_c(a), w.race_c(b)
        if rel is None or ra == rb:
            return
        rel.credit(ra, rb, units, e)

    def close(self, v, e):
        self.w.close_rel(_pcr().rel_key(v, self.bonds[v]["o"], REL), e)

    def drop(self, v):
        b = self.bonds.pop(v)
        self.ended.append((v, b["o"], b["event"], b["since"], b["next"], self.w.year))

    def free_bond(self, v, how, causes):
        """126 with `how`, the row closed with it, the bond dropped."""
        o = self.bonds[v]["o"]
        e = self.emit("vassal_freed", (("vassal", CIV, v), ("overlord", CIV, o)), (how,), causes)
        self.close(v, e)
        self.drop(v)
        return e

    # --- 3.1 VassalTerms
    def at_war_outside(self, L, W, wid):
        """A4: L at war (principal or joined) with W, an ally of W or a vassal of W, outside war wid."""
        xs = {W} | set(self.allies(W)) | set(self.vassals(W))
        for war in self.w.wars:
            if not war["open"] or war["w"] == wid:
                continue
            if any({war["a"], war["b"]} == {L, x} for x in xs):
                return True
            for r in war.get("allies", ()):
                if r["open"] and any({r["z"], r["enemy"]} == {L, x} for x in xs):
                    return True
        return False

    def bloc_ok(self, W, L):
        """7.2."""
        return self.bs(W) + self.w.share(L) <= self.at["bloc_share_max"]

    def submits(self, war, W, L, log=True):
        t = self.t
        wid = war["w"]
        fL, fW = self.f(L), self.f(W)
        cond = submit_conditions(t, self.free(W), self.free(L), self.overlord(W), self.overlord(L),
                                 len(self.vassals(W)), fL, fW, self.at_war_outside(L, W, wid), self.bloc_ok(W, L))
        if cond:
            if log:
                self.log.append(("submit", self.w.year, wid, W, L, cond, None))
            return False
        d, tw, tl = self.d(W, L), self.tau(W), self.tau(L)
        p = submit_p(t, fL, fW, d, tw, tl)
        u = self.draw("hist.vassalage.submit", wid, L, 0, year=war["start"])
        yes = _pcr().chance_pm(u, p)
        if log:
            self.log.append(("submit", self.w.year, wid, W, L, 0, (fL, fW, d, tw, tl, p, u, yes)))
        return yes

    def foothold_region(self, V, O):
        w = self.w
        cap = w.civ(V)["capital"]
        by = {}
        for s in w.standing_of(V):
            if w.owner[s["region"]][0] == O:
                by.setdefault(s["region"], []).append(s)
        cands = [(r, len(ss), sum(s["population"] for s in ss)) for r, ss in sorted(by.items())
                 if not any(s["id"] == cap for s in ss)]
        return foothold_region(cands)

    def submit_budget(self, V, O):
        return submit_budget(V, O, self.vassals(V), self.foothold_region(V, O) != 0)

    def pass_settlements(self, ids, V, O, R, ec):
        """3.4: 20.27 item 1's procedure; no set_region_owner."""
        w = self.w
        race_o = w.race_c(O)
        for sid in ids:
            s = w.stl(sid)
            excess = max(0, s["population"] - 2 * w.geo.capacity(R, race_o))
            if excess:
                s["population"] -= excess
                w.refugees(V, s, excess, ec)
            s["owner_civ"] = O
            s["owner_event"] = ec
            w.version += 1
        w.wrong(V, O, R)

    def yield_footholds(self, V, O, cause):
        w = self.w
        R = self.foothold_region(V, O)
        if not R:
            return 0
        ids = sorted(s["id"] for s in w.standing_of(V) if s["region"] == R)
        ec = w.append("settlements_ceded", region=R, participants=(("from", CIV, V), ("to", CIV, O)) +
                      tuple(("settlement", SETTLEMENT, x) for x in ids[:_pcr().MAX_PARTICIPANTS]), causes=(cause,))
        self.pass_settlements(ids, V, O, R, ec)
        return ec

    def yield_settlement(self, sid, V, O, cause):
        """4.4 (reading T-R27: passed as 3.4 passes, wronged included)."""
        w = self.w
        R = w.stl(sid)["region"]
        ec = w.append("settlements_ceded", region=R, participants=(("from", CIV, V), ("to", CIV, O),
                                                                     ("settlement", SETTLEMENT, sid)), causes=(cause,))
        self.pass_settlements([sid], V, O, R, ec)
        return ec

    def submit(self, V, O, how, cause):
        """3.3."""
        w, t = self.w, self.t
        before = self.bs(O)
        e = self.emit("vassal_submitted", (("vassal", CIV, V), ("overlord", CIV, O)), (how,), (cause,),
                      region=self.seat(V))
        w.open_rel(_pcr().rel_key(V, O, REL), e)
        for z in sorted(({O} | set(self.allies(O)) | set(self.vassals(O))) - {V}):
            w.zero_strain(V, z)
            w.drop_claims(V, z)
        for u in self.vassals(V):
            self.free_bond(u, 3, (e,))
        self.yield_footholds(V, O, e)
        self.credit(V, O, -t["submit_memory"], e)
        self.bonds[V] = dict(o=O, since=w.year, event=e, next=w.year + t["tribute_years"], weak_since=0, defiance=0,
                             ab_until=0, ab_war=0, barred=0, closed=False, refusals=0, last_refusal=0,
                             last_service=0)
        self.log.append(("bloc", w.year, e, (before,), (self.bs(O),)))
        return e

    def rebellion_ended(self, war, winner, e):
        """5.3 (reading T-R26: an independence war whose bond ended before it does nothing here)."""
        V, O = war["a"], war["b"]
        b = self.bonds.get(V)
        if b is None or b["o"] != O or not self._live(V):
            return
        if winner == V:
            self.free_bond(V, 0, (e,))
        elif winner is None:
            self.free_bond(V, 1, (e,))
        else:
            b["barred"] = self.w.year + self.t["rebel_bar_years"]
            b["defiance"] = 0
            b["ab_until"] = 0
            if V035:   # FA-01a 1.1 rule 2, 1.7
                b["ab_war"] = 0
                b["refusals"] = 0
                b["last_refusal"] = 0

    def q4_budget(self, war, winner):
        """3.3 and 5.3 in Q4: True or False for an ending vassalage bears on, None to leave it to conflict."""
        w = self.w
        a, b = war["a"], war["b"]
        need = {}
        if war.get("independence"):
            ch = winner if winner is not None else min(a, b)
            need[ch] = 1
            if winner is not None and winner == b:
                if w.cost_plan(war, winner) is not None:
                    need[a] = need.get(a, 0) + 1
            elif self._live(a) and self.bonds[a]["o"] == b:
                need[a] = need.get(a, 0) + 1
            return all(self.qel(c) >= n for c, n in need.items())
        if winner is None:
            return None
        L = b if winner == a else a
        if not self.submits(war, winner, L, log=False):
            return None
        need[winner] = 1
        for c, n in self.submit_budget(L, winner):
            need[c] = need.get(c, 0) + n
        return all(self.qel(c) >= n for c, n in need.items())

    # --- 6.1
    def housekeeping(self):
        w = self.w
        for V in sorted(self.bonds):
            b = self.bonds[V]
            O = b["o"]
            if _pcr().rel_key(V, O, REL) in w.relations and (not w.alive(V) or not w.alive(O)):
                continue   # T-R23: conflict has not yet closed the row of an ended side
            if not w.alive(V):
                self.drop(V)
                continue
            if not w.alive(O):
                E = w.civ(O)["ending_event"]
                ev = w.events[E - 1]
                conq = [x for (_i, s, _t, x) in ev["participants"] if s == 2] if ev["key"] == "civ_conquered" else []
                how = 0 if conq == [V] else 2
                if self.quiet() and self.qel(V) < 1:
                    b["closed"] = True
                    continue
                e = self.emit("vassal_freed", (("vassal", CIV, V), ("overlord", CIV, O)), (how,), (E,))
                self.drop(V)
                self.log.append(("fall", w.year, V, O, how, e))
            elif b["closed"]:
                b["closed"] = False   # cannot happen: closed only while O has ended

    # --- 4.2, 4.3 the log
    def read_log(self):
        w = self.w
        last = len(w.events)
        first = self.cursor
        self.cursor = last + 1
        for e in range(first, last + 1):
            ev = w.events[e - 1]
            if ev["key"] != "war_declared":
                continue
            if e in self.answered:
                self.answered.discard(e)
                continue
            a = [x for (_i, rs, _t, x) in ev["participants"] if rs == 1][0]
            b = [x for (_i, rs, _t, x) in ev["participants"] if rs == 2][0]
            self.answer(e, a, b)

    def answer_declaration(self, wd):
        """12: 4.2 and 4.3 now, for a war declared outside conflict's T2."""
        ev = self.w.events[wd - 1]
        a = [x for (_i, rs, _t, x) in ev["participants"] if rs == 1][0]
        b = [x for (_i, rs, _t, x) in ev["participants"] if rs == 2][0]
        self.answer(wd, a, b)
        self.answered.add(wd)

    def answer(self, wd, a, b):
        O = self.overlord(b)
        if O and O != a:
            self.protect(wd, a, b, O)
        for V in self.vassals(b):
            self.call(wd, V, 0, b, a, (a, b))
        for V in self.vassals(a):
            self.call(wd, V, 1, a, b, (a, b))

    def call(self, wd, V, side, p, e, ab):
        w, t = self.w, self.t
        Y = w.year
        made = self.free(V) and V not in ab and not w.at_war(V, e) and not w.allied(V, e) and w.war_open(wd) and \
            w.reaches(V, e) and Y >= w.civ(e)["founded_year"] + w.ct["shelter_years"]
        if not made:
            self.log.append(("call", Y, wd, V, side, False, 0))
            return
        b = self.bonds[V]
        lwe = w.last_war_end(V)
        base, fs = call_factors(t, side, Y, lwe[0] if lwe[1] else None, w.open_wars_of(V), self.tau(V),
                                self.d(V, p))
        pch = chain(base, fs, 1000)
        u = self.draw("hist.vassalage.call", wd, V, 0)
        parts = (("vassal", CIV, V), ("overlord", CIV, p), ("enemy", CIV, e))
        if _pcr().chance_pm(u, pch):
            ej = self.emit("vassal_joined_war", parts, (side,), (wd, b["event"]))
            if V035:   # FA-01a 1.7
                b["last_service"] = ej
            w.join_war(wd, V, side, ej)
            self.credit(V, p, t["join_memory"], ej)
            self.log.append(("call", Y, wd, V, side, True, ej))
            return
        motive = refusal_motive(fs)
        if V035:   # FA-01a 1.4
            motive = refusal_motive_035(fs, Y, b["since"], t["call_resent_years"])
            self.log.append(("refusal35", Y, wd, V, tuple(fs), b["since"], motive))
        cnt = counted(motive)
        er = self.emit("vassal_refused", parts, (motive, cnt), {wd, b["event"]} | ({lwe[1]} if motive == 1 else set()),
                       tell=False)
        self.log.append(("call", Y, wd, V, side, True, er))
        if not cnt:
            return
        if V035:   # FA-01a 1.7
            b["refusals"] += 1
            b["last_refusal"] = er
        if not w.last_refuge_of(V):
            n = forfeit_n(t, sum(s["population"] for s in w.svis_seen(V)))
            if n > 0:
                ef = self.emit("vassal_tribute", (("payer", CIV, V), ("payee", CIV, p)), (n, 0, 1, 0), (er,),
                               tell=False)
                w.casualties(V, n, ef, None)
        w.add_grudge(p, V, t["refuse_grudge"])
        self.credit(V, p, -t["refuse_memory"], er)
        b["defiance"] += 1
        if t["defiance_max"] > 0 and b["defiance"] >= t["defiance_max"]:
            sid = self.defiant_town(V, p)
            if sid:
                self.yield_settlement(sid, V, p, er)
            self.log.append(("defiance", Y, V, p, er, sid))
            b["defiance"] = 0

    def defiant_town(self, V, O):
        """4.4: the candidate settlement, 0 none."""
        w = self.w
        fr = {x[0] for x in w.front(O, V)}
        cap = w.civ(V)["capital"]
        cands = []
        for s in w.svis_seen(V):
            R = s["region"]
            if s["id"] == cap or R not in fr:
                continue
            if w.owner[R][0] != V or sum(1 for x in w.standing_of(V) if x["region"] == R) >= 2:
                cands.append((s["id"], s["population"]))
        return defiant_town(cands)

    def protect(self, wd, a, b, O):
        w, t = self.w, self.t
        made = self.free(O) and not w.at_war(O, a) and not w.allied(O, a) and w.war_open(wd) and w.reaches(O, a) and \
            w.open_wars_of(O) < t["vassal_wars_max"]
        if not made:
            self.log.append(("protect", w.year, wd, O, False, 0))
            return
        bb = self.bonds[b]
        p = protect_p(t, self.f(O), self.f(b), self.f(a), w.open_wars_of(O), self.tau(O))
        u = self.draw("hist.vassalage.protect", wd, O, 0)
        if _pcr().chance_pm(u, p):
            e = self.emit("overlord_defended", (("overlord", CIV, O), ("vassal", CIV, b), ("enemy", CIV, a)), (),
                          (wd, bb["event"]))
            w.join_war(wd, O, 0, e)
            if V035:   # FA-01a 1.1 rule 1: any defence of the vassal clears the grievance at once
                bb["ab_war"] = 0
                bb["ab_until"] = 0
                bb["last_defended"] = e   # reading R-2 (lead, FA-01a integration L-A1)
            self.credit(b, O, t["join_memory"], e)
            self.log.append(("protect", w.year, wd, O, True, e))
        else:
            # Reading R-2 (accepted by the lead): a defence of the vassal written after wd's declaration (for another
            # war answered earlier in the same log) stands; the skipped call sets no grievance (V14, F1-0).
            if not (V035 and bb.get("last_defended", 0) > wd):
                bb["ab_until"] = w.year + t["abandoned_years"]
                bb["ab_war"] = wd
            self.log.append(("protect", w.year, wd, O, True, 0))

    # --- 5
    def rebel_goal(self, V, O):
        w = self.w
        fr = w.allowed(V, O, w.front(V, O))
        if not fr:
            return 0
        import p5_11b_dark_deed_reference as p511b
        return p511b.claim_goal(w, V, O, fr)

    def rebel_declare(self, V, O, cause):
        w = self.w
        pcr = _pcr()
        G = self.rebel_goal(V, O)
        if not G:
            pcr.fatal("history: conflict: rebel_declare(%d, %d): no goal" % (V, O))
        # reading T-R19: the claim cites the claim loop's own cause, as P5-11b's deed claim (P11b-R3), and the 125
        if w.owner[G][0] == O:
            x = w.append("claim", region=G, participants=(("claimant", CIV, V), ("holder", CIV, O)),
                         causes=tuple(sorted({w.owner[G][1], cause} - {0})))
        else:
            ss = [s for s in w.svis_seen(O) if s["region"] == G]
            lc = min(ss, key=lambda s: (-s["population"], s["id"]))["founding_event"]
            ids = sorted(s["id"] for s in ss)[:pcr.MAX_PARTICIPANTS]
            x = w.append("claim_settlements", region=G, participants=(("claimant", CIV, V), ("holder", CIV, O)) +
                         tuple(("settlement", SETTLEMENT, s) for s in ids), causes=tuple(sorted({lc, cause} - {0})))
        w.claim[(V, O)] = (x, G)
        wd = w.declare(V, O, False)
        if wd is None:
            pcr.fatal("history: conflict: rebel_declare(%d, %d): the claim was dropped" % (V, O))
        w.war_index[wd]["independence"] = True
        return wd

    def rebellions(self):
        w, t = self.w, self.t
        Y = w.year
        for V in sorted(self.bonds):
            if not self._live(V):
                continue
            b = self.bonds[V]
            O = b["o"]
            if not (Y - b["since"] >= t["rebel_min_years"] and Y >= b["barred"]):
                continue
            if not (self.free(V) and self.free(O)) or self.attacking_now(V) or self.serving(V, O):
                continue
            if V035 and self.overlord_serving(O, V):   # FA-01a 1.2 R2b
                continue
            if not w.reaches(V, O) or not self.rebel_goal(V, O) or t["rebel_permille"] <= 0:
                continue
            ow = w.open_wars_of(O)
            if V035:   # FA-01a 1.2
                ab = self.abandoned(b, Y)
                fx = rebel_factors_035(t, Y, self.f(V), self.f(O), ow, self.d(V, O), ab, self.tau(V), self.tau(O),
                                       b["refusals"])
                p = rebel_p_035(t, w.intensity, fx)
            else:
                fx = rebel_factors(t, Y, self.f(V), self.f(O), ow, self.d(V, O), b["ab_until"], self.tau(V),
                                   self.tau(O))
                p = rebel_p(t, w.intensity, fx)
            u = self.draw("hist.vassalage.rebel", V, O, 0)
            yes = _pcr().chance_pm(u, p)
            self.log.append(("rebel", Y, V, O, p, u, yes))
            if not yes:
                continue
            cev = self.corrupt_event(V)
            if V035:   # FA-01a 1.2: the motive and its causes
                rel = w.race_relations
                ra, ro = w.race_c(V), w.race_c(O)
                h = rel.hatred_event(ra, ro) if rel is not None and ra != ro else 0
                motive = rebel_motive_035(cev, ab, fx, h, b["refusals"])
                causes = {b["event"]}
                causes.add({1: (self.open_war_events(O) or [0])[-1], 3: h, 5: cev, 6: b["ab_war"],
                            7: b["last_refusal"]}.get(motive, 0))
                self.log.append(("rebel35", Y, V, O, dict(fx), cev, ab, h, b["refusals"], motive))
            else:
                ab = b["ab_until"] != 0 and b["ab_until"] >= Y
                motive = rebel_motive(cev, ab, fx)
                causes = {b["event"]}
            if V035:
                pass   # the causes above
            elif motive == 1:
                # reading T-R28: O's open principal wars; none (O fights only as a joined ally): no cause for it
                ws = [war["w"] for war in w.wars if war["open"] and O in (war["a"], war["b"])]
                if ws:
                    causes.add(max(ws))
            elif motive == 3:
                rel = w.race_relations
                ra, ro = w.race_c(V), w.race_c(O)
                h = rel.hatred_event(ra, ro) if rel is not None and ra != ro else 0
                if h:
                    causes.add(h)
            elif motive == 5:
                causes.add(cev)
            elif motive == 6:
                causes.add(b["ab_war"])
            causes.discard(0)
            if V035 and motive in (3, 6, 7):   # FA-01a 2.2: the cause of these motives always exists
                assert {3: h, 6: b["ab_war"], 7: b["last_refusal"]}[motive], (V, O, motive)
            e = self.emit("vassal_rebelled", (("rebel", CIV, V), ("overlord", CIV, O)), (motive,), causes,
                          region=self.seat(V))
            self.credit(V, O, -t["rebel_memory"], e)
            wd = self.rebel_declare(V, O, e)
            al = w.alliances
            if al is not None:   # AlliancesSubsystem::answer_declaration(ctx, w, false)
                al.betrayal(wd, V, O)
                al.trade_war(wd, V, O)
                al.calls(wd, V, O)
                al.answered.add(wd)
            self.answer(wd, V, O)
            self.answered.add(wd)

    # --- 4.1
    def tribute(self):
        w, t = self.w, self.t
        Y, L, q = w.year, w.years, self.quiet()
        ty = t["tribute_years"]
        for V in sorted(self.bonds):
            if not self._live(V):
                continue
            b = self.bonds[V]
            O = b["o"]
            if not tribute_due(Y, L, b["next"], q):
                continue
            k = tribute_k(Y, L, b["next"], ty, q)
            P = sum(s["population"] for s in w.svis_seen(V))
            tau = self.tau(O)
            n = 0 if w.last_refuge_of(V) else tribute_n(t, P, tau, k)
            if n > 0:
                if q and self.qel(V) < 1:
                    self.log.append(("tribute-wait", Y, V, O))
                    continue
                e = self.emit("vassal_tribute", (("payer", CIV, V), ("payee", CIV, O)), (n, k, 0), (b["event"],))
                w.casualties(V, n, e, None)
                self.log.append(("tribute", Y, V, O, e, P, tau, k, n))
            b["next"] += k * ty

    # --- 6.2 to 6.4, 7.3
    def weak(self):
        w, t = self.w, self.t
        Y = w.year
        for V in sorted(self.bonds):
            if not self._live(V):
                continue
            b = self.bonds[V]
            O = b["o"]
            ws, freed = weak_step(t, Y, self.f(O), self.f(V), b["weak_since"])
            b["weak_since"] = ws
            if not freed:
                continue
            if self.quiet() and self.qel(V) < 1:
                continue
            lwe = w.last_war_end(O)
            self.free_bond(V, 4, (b["event"], lwe[1]))

    def release(self):
        w, t = self.w, self.t
        Y = w.year
        for V in sorted(self.bonds):
            if not self._live(V):
                continue
            b = self.bonds[V]
            O = b["o"]
            if not release_eligible(t, Y, b["since"], self.d(O, V), self.serving(V, O)):
                continue
            reason = 0
            if V035:   # FA-01a 1.3: no reason, no release and no draw
                ls = b["last_service"]
                reason = release_reason_035(ls, w.events[ls - 1]["year"] if ls else 0, Y, t["release_reason_years"],
                                            self.open_principal_wars(O))
                if not reason:
                    continue
            p = release_p(t, self.tau(O), w.years if self.quiet() else None)
            if not _pcr().chance_pm(self.draw("hist.vassalage.release", V, O, 0), p):
                continue
            if self.quiet() and self.qel(V) < 1:
                continue
            e = self.free_bond(V, 5, (b["event"], reason) if reason else (b["event"],))
            if V035:
                self.log.append(("release35", Y, V, O, reason, e))
            self.credit(V, O, t["release_memory"], e)

    def absorb(self):
        w, t = self.w, self.t
        pcr = _pcr()
        Y = w.year
        for V in sorted(self.bonds):
            if not self._live(V):
                continue
            b = self.bonds[V]
            O = b["o"]
            r = w.race_c(V)
            if V035:   # FA-01a 2.3 A2: only visible civilizations count
                last = not [c for c in w.civs if c["ended_year"] is None and c["race"] == r and c["id"] != V and
                            w.visible(c)]
            else:
                last = [c["id"] for c in w.civs if c["ended_year"] is None and c["race"] == r] == [V]
            at_war = any(k[4] == "war" and k[0] == CIV and k[2] == CIV and V in (k[1], k[3]) for k in w.relations)
            if not absorb_eligible(t, Y, b["since"], self.f(V), self.f(O), r == w.race_c(O), self.d(O, V), last,
                                   at_war):
                continue
            p = absorb_p(t, self.tau(O), w.years if self.quiet() else None)
            if not pcr.chance_pm(self.draw("hist.vassalage.absorb", V, O, 0), p):
                continue
            if self.quiet() and self.qel(V) < 1:
                continue
            cap = w.civ(V)["capital"]
            e = self.emit("vassal_absorbed", (("vassal", CIV, V), ("overlord", CIV, O)), (Y - b["since"],),
                          (b["event"],), region=self.seat(V), settlement=cap or 0)
            # ConflictSubsystem::absorb (6.4 step 2)
            for s in sorted(w.standing_of(V), key=lambda s: s["id"]):
                s["owner_civ"] = O
                s["owner_event"] = e
            for R in sorted(w.held(V)):
                w.set_owner(R, O, e)
            w.version += 1
            w.end_civ(V, e)
            for k in sorted([k for k in w.relations if k[0] == CIV and k[2] == CIV and V in (k[1], k[3])],
                            key=pcr.key_order):
                w.close_rel(k, e)
            for k in sorted(w.claim):
                if V in k:
                    del w.claim[k]
            for k in sorted(w.strain):
                if V in k:
                    del w.strain[k]
            self.drop(V)
            self.log.append(("absorbed", Y, V, O, e))

    def shed(self):
        w = self.w
        lapse = self.at["bloc_lapse_share"]
        for O in sorted({self.bonds[v]["o"] for v in self.bonds if self._live(v)}):
            if self.allies(O) or not self.vassals(O):
                continue
            while self.bs(O) > lapse and self.vassals(O):
                v = min(self.vassals(O), key=lambda x: (w.share(x), -x))
                if self.quiet() and self.qel(v) < 1:
                    break
                self.free_bond(v, 6, (self.bonds[v]["event"],))

    # --- 3.2
    def threat(self):
        w, t = self.w, self.t
        Y = w.year
        for (a, b) in sorted(w.claim):
            if (a, b) not in w.claim:
                continue
            if not (self.free(a) and self.free(b)) or self.overlord(a) or self.overlord(b):
                continue
            if any(w.at_war(b, x) for x in sorted({a} | set(self.allies(a)) | set(self.vassals(a)))) or \
                    w.allied(a, b):
                continue
            if Y < w.civ(b)["founded_year"] + w.ct["shelter_years"]:
                continue
            if not len(self.vassals(a)) < t["vassals_max"] or not self.bloc_ok(a, b):
                continue
            extras = [self.f(z) for z in sorted(set(self.allies(b)) | set(self.vassals(b)))
                      if z != a and not w.allied(z, a) and w.reaches(z, a)]
            fa, fb = self.f(a), self.f(b)
            rb = threat_rb(fa, fb, extras)
            if not rb < t["threat_force_permille"] or t["threat_permille"] <= 0:
                continue
            d, ta, tb = self.d(a, b), self.tau(a), self.tau(b)
            p = threat_p(t, rb, d, ta, tb, w.intensity)
            u = self.draw("hist.vassalage.threat", a, b, 0)
            yes = _pcr().chance_pm(u, p)
            ce = w.claim_event(a, b)
            self.log.append(("threat", Y, a, b, (rb, d, ta, tb, w.intensity, p, u, yes), ce))
            if yes:
                self.submit(b, a, 1, ce)

    # --- the steps (2.1)
    def t2(self):
        self.housekeeping()
        self.read_log()
        self.rebellions()
        if V035:   # FA-01a 1.3: releases before tribute dues
            self.release()
        self.tribute()
        self.weak()
        if not V035:
            self.release()
        self.absorb()
        self.threat()
        self.shed()

    def t6(self):
        self.housekeeping()

    def q4(self):
        self.housekeeping()
        if V035:   # FA-01a 1.3
            self.release()
        self.tribute()
        self.weak()
        if not V035:
            self.release()
        self.absorb()
        self.shed()


# ---------------------------------------------------------------------------
# Serving 0.34.0 and running the replay
# ---------------------------------------------------------------------------

BLIGHT_STARTS = (200, 1000)   # 13.3's starting values (the shipped root at integration may calibrate them)


def apply_f3(res):
    """10 F3 on a replay of an earlier version (fixtures H21 to H23, FA-01 integration part 3): a figure_died (80) with
    `how` != 2 citing an event of kind 117, 119, 121, 125, 126 or 127 (its start_event, V13) cites its civilization's
    founding_event in place of it. Returns res with event_cause rewritten (ascending (event, cause), no repeats)."""
    kind = {e[0]: e[3] for e in res["event"]}
    deed = {117, 119, 121, 125, 126, 127}
    how, civ = {}, {}
    for e, q, v in res["event_value"]:
        if kind.get(e) == 80 and (e not in how or q < how[e][0]):
            how[e] = (q, v)
    for p in res["event_participant"]:
        if kind.get(p[0]) == 80 and p[3] == 3:
            civ.setdefault(p[0], p[4])
    found = {c[0]: c[7] for c in res["civilization"]}
    out = set()
    for e, c in res["event_cause"]:
        if kind.get(e) == 80 and how.get(e, (0, 0))[1] != 2 and kind.get(c) in deed:
            out.add((e, found[civ[e]]))
        else:
            out.add((e, c))
    res["event_cause"] = sorted(out)
    return res


def use():
    """0.34.0 on the 0.33.0 chain: the 0.33.0 rules and data, the flags fa01 and vassalage, the 0.34.0 catalogue."""
    import p3_engine_reference as pe
    pcr = _pcr()
    pcr.use_version("0.33.0")
    pcr.FLAGS["fa01"] = True
    pcr.FLAGS["vassalage"] = True
    pe.COMPILED = pe.COMPILED_034


def use_042():
    """FA-05 (0.42.0) over FA-01a's rules: V14 for motive 3 (13), the bond line's singulars (6 item 5)."""
    global V042
    use_035()
    V042 = True


def unuse_042():
    global V042
    V042 = False


def use_035():
    """FA-01a (0.35.0): use() and the flag V035 (the 0.35.0 rules, rows checks and report pieces)."""
    global V035
    use()
    V035 = True


def unuse_035():
    global V035
    V035 = False


def data_034(tuning, base=None, blight=BLIGHT_STARTS):
    """The 0.33.0 data with history.vassalage = tuning and figures' two blight fields."""
    import copy
    pcr = _pcr()
    d = copy.copy(base or pcr.data())
    d.vassalage = dict(tuning)
    d.figures = dict(d.figures, blight_strong_dead=blight[0], blight_great_dead=blight[1])
    have = {x[0] for x in d.report}
    tm = {**TEMPLATES, **TEMPLATES_035} if V035 else TEMPLATES
    d.report = list(d.report) + [(KEY[k], SALIENCE[k], tm[k]) for k in sorted(KEY) if KEY[k] not in have]
    if V035:   # FA-01a 3.3: kind 40's template (the root's row, when it is the 0.34.0 one, is replaced)
        d.report = [(k, sl, TEMPLATE_40_035) if k == "settlements_ceded" and "{@causes:" not in tp else (k, sl, tp)
                    for k, sl, tp in d.report]
    return d


_STRIPPED = {}


def stripped_root(root):
    """A copy of a 0.34.0 data root in the system temp directory without the 0.34.0 items (history/vassalage.toml,
    figures' two blight fields, the report rows of kinds 121 to 128), which the 0.33.0 data reader refuses; cached per
    root for the process. The chain's references read a 0.34.0 root through it at every earlier version."""
    import atexit
    import re
    import shutil
    import tempfile
    key = os.path.abspath(root)
    if key not in _STRIPPED:
        tmp = tempfile.mkdtemp(prefix="fa01-root-")
        atexit.register(shutil.rmtree, tmp, True)   # the subsystems read the root lazily (figures: its cultures)
        shutil.copytree(root, tmp, dirs_exist_ok=True)
        os.remove(os.path.join(tmp, "history", "vassalage.toml"))
        for fn, pat in (("figures.toml", r"^\s*blight_(strong|great)_dead\s*="),
                        ("report.toml", r'kind\s*=\s*"(%s)"' % "|".join(KEY[k] for k in sorted(KEY)))):
            fp = os.path.join(tmp, "history", fn)
            with open(fp, encoding="utf-8") as f:
                lines = f.read().split("\n")
            with open(fp, "w", encoding="utf-8", newline="\n") as f:
                f.write("\n".join(x for x in lines if not re.search(pat, x)))
        _STRIPPED[key] = tmp
    return _STRIPPED[key]


def data_of_root(root=None):
    """(base data, blight fields) of a data root for the replay. A 0.34.0 root (it holds history/vassalage.toml) is
    read by the 0.33.0 data reader from a copy in the system temp directory without the 0.34.0 items (vassalage.toml,
    figures' two blight fields, the report rows of kinds 121 to 128); those report rows are then added back from the
    root (their salience is stored on every event). A 0.33.0 root is read as it is, with 13.3's starts."""
    import re
    import shutil
    import tempfile
    import tomllib
    pcr = _pcr()
    root = root or "game/data"
    t = tuning_of_root(root)
    if t is None:
        return pcr.data(root), BLIGHT_STARTS
    base = pcr.Data(stripped_root(root))
    with open(os.path.join(root, "history", "report.toml"), "rb") as f:
        evs = tomllib.load(f)["history"]["report"]["events"]
    base.report = list(base.report) + [(x["kind"], x["salience"], x["template"]) for x in evs if x["kind"] in K]
    return base, t.get("_blight", BLIGHT_STARTS)


def tuning_named(name, root=None):
    """A fixture's tuning (vassalage-small, vassalage-forced, zero), or `shipped`: the root's vassalage.toml, else the
    starting values of 13.2."""
    if name == "shipped":
        t = tuning_of_root(root or os.path.join(REPO, "game", "data"))
        if t is not None:
            t.pop("_blight", None)
            return t
        return starts()
    t = read_fixture(os.path.join(DATA_DIR, name + ".toml"))
    if V035:   # a fixture file of 0.34.0 (before `fixtures --version 0.35.0`): FA-01a 3.1's fixture values
        ft = fixture_tunings()[name]
        for f in FIELDS_035:
            t.setdefault(f[0], ft[f[0]])
    return t


def world_inputs(path, dat):
    """(inputs, seed, size) of the stored geography of a world file, with its params from meta."""
    pchr = __import__("p3_chronology_reference")
    pcr = _pcr()
    conn = pchr.open_world(path)
    meta = dict(conn.execute("SELECT key, value FROM meta").fetchall())
    seed, size = int(meta["seed"]), int(meta["param.map_size"])
    m = pchr.params_from_meta(meta)
    p = pchr.params(span=m["span"], races=pchr.races_of(meta["param.races"], dat.chron), detail=m["detail"],
                    civs=m["civs"], intensity=m["intensity"], pressure=m["pressure"], activity=m["activity"],
                    data=dat.chron)   # not shipped(): a 0.34.0 root; FA-05 16.3 item 20: the world's pressure
    inp, _chron = pcr.inputs_for(dat, conn, p, seed, size)
    conn.close()
    return inp, seed, size


def run_world(path, dat):
    """The history at 0.34.0 on the geography of `path` (flags as set by the caller)."""
    inp, _seed, _size = world_inputs(path, dat)
    res = _pcr().history_stage(dat, inp)
    res["_end"] = inp.params["span"]
    return res


I0_HISTORY_TABLES = ("event", "event_participant", "event_cause", "event_value", "civilization", "settlement",
                     "settlement_census", "region_control", "relation", "region_name", "beast_population", "monster",
                     "site", "race_relation", "settlement_race", "faction", "figure", "book", "artifact",
                     "artifact_holding")


def i0_differences(path, base=None):
    """14 (I0): the zero tuning against the same build without the subsystem (flag `vassalage` off, `fa01` on);
    returns ([first differing table ...], streams drawn)."""
    pcr = _pcr()
    use()
    a = run_world(path, data_034(defaults(), base))
    drawn = a["_world"].vassalage.draws
    pcr.FLAGS["vassalage"] = False
    try:
        b = run_world(path, data_034(defaults(), base))
    finally:
        pcr.FLAGS["vassalage"] = True
    diff = [t for t in I0_HISTORY_TABLES if [tuple(x) for x in a.get(t, [])] != [tuple(x) for x in b.get(t, [])]]
    return diff, drawn


def replay_problems(res):
    """Section 18 invariants 4, 6, 7 and 11 on a replay's decision log (the rows' invariants are `violations`)."""
    import p3_names_reference as pnr
    pcr = _pcr()
    w = res["_world"]
    va = w.vassalage
    t = va.t
    r = Rows(res)
    out = []
    keys = w.keys
    # 4 path A: one evaluation per peace or war_won of a non-independence war; the draw and chance recomputed
    subs = {}
    for x in va.log:
        if x[0] == "submit":
            subs.setdefault(x[2], []).append(x)
    for wd in r.of("war_declared"):
        if rebellion_of_war(r, wd):
            continue
        end = war_ending(r, wd)
        if not end or r.key(end) not in ("peace", "war_won"):
            continue
        got = subs.get(wd, [])
        if len(got) != 1:
            out.append("4: ending e%d of war e%d has %d submission decisions" % (end, wd, len(got)))
            continue
        _k, _y, _wd, W, L, cond, rec = got[0]
        if (W, L) != (r.one(end, "winner"), r.one(end, "loser")):
            out.append("4: e%d decided for the wrong pair" % end)
        yes = False
        if cond == 0:
            fL, fW, d, tw, tl, p, u, yes = rec
            if u != pnr.draw(keys["hist.vassalage.submit"], r.year(wd), wd, L, 0):
                out.append("4: e%d's draw is not stream 133 at the declaration's year" % end)
            if p != submit_p(t, fL, fW, d, tw, tl) or yes != chance_pm(u, p):
                out.append("4: e%d's chance or outcome" % end)
        s121 = [z for z in r.of("vassal_submitted") if end in r.cause_list(z) and r.val(z, "how") == 0]
        if bool(s121) != bool(yes):
            out.append("4: e%d: submission drawn %s, 121 written %s" % (end, yes, bool(s121)))
        if yes and any(end in r.cause_list(z) for z in r.of("region_ceded", "tribute", "settlements_ceded")):
            out.append("4: e%d ended in submission and writes a cost" % end)
    for x in va.log:
        if x[0] != "threat":
            continue
        _k, Y, a, b, rec, ce = x
        rb, d, ta, tb, I, p, u, yes = rec
        if u != pnr.draw(keys["hist.vassalage.threat"], Y, a, b, 0) or p != threat_p(t, rb, d, ta, tb, I) or \
                yes != chance_pm(u, p):
            out.append("4: threat (%d, %d) in %d: chance or draw" % (a, b, Y))
        s121 = [z for z in r.of("vassal_submitted") if ce in r.cause_list(z) and r.val(z, "how") == 1 and
                r.one(z, "vassal") == b and r.year(z) == Y]
        if bool(s121) != bool(yes):
            out.append("4: threat (%d, %d) in %d: drawn %s, 121 written %s" % (a, b, Y, yes, bool(s121)))
    # 6 tribute: the periods paid equal the dues passed, less a due that waits; each 122's people from 4.1
    ty = t["tribute_years"]
    bonds = [(v, o, e, s, n) for (v, o, e, s, n, _y) in va.ended] + \
        [(v, b["o"], b["event"], b["since"], b["next"]) for v, b in sorted(va.bonds.items())]
    for v, o, e, since, nxt in bonds:
        K = sum(r.val(z, "periods") for z in r.of("vassal_tribute") if e in r.cause_list(z) and
                r.val(z, "forfeit") == 0)
        if since + ty + K * ty > nxt:
            out.append("6: bond e%d paid %d periods, next due %d" % (e, K, nxt))
    for x in va.log:
        if x[0] == "tribute":
            _k, Y, V, O, e, P, tau, k, n = x
            if n != tribute_n(t, P, tau, k) or r.val(e, "people") != n or r.val(e, "periods") != k:
                out.append("6: tribute e%d people or periods" % e)
    # 7 calls: for each declaration and each vassal of a principal in force at it, a 123 or 124 exactly when made
    made = {}
    for x in va.log:
        if x[0] == "call":
            made[(x[2], x[3])] = x
    for wd in r.of("war_declared"):
        ov = r.ov_at_event(wd)
        a, b = r.one(wd, "attacker"), r.one(wd, "defender")
        for V in sorted(v for v, o in ov.items() if o in (a, b)):
            rows = [z for z in r.of("vassal_joined_war", "vassal_refused") if wd in r.cause_list(z) and
                    r.one(z, "vassal") == V]
            x = made.get((wd, V))
            if x is None:
                out.append("7: war e%d: no call decision for vassal c%d" % (wd, V))
            elif bool(rows) != x[5] or len(rows) > 1:
                out.append("7: war e%d vassal c%d: call made %s, events %s" % (wd, V, x[5], rows))
    for x in va.log:
        if x[0] == "defiance":
            _k, Y, V, O, er, sid = x
            c40 = [z for z in r.of("settlements_ceded") if er in r.cause_list(z)]
            if bool(c40) != bool(sid):
                out.append("7: defiance at e%d: town %d, kind 40 %s" % (er, sid, c40))
    if V035:   # FA-01a 6.5: the logged motives replay 1.2 and 1.4
        for x in va.log:
            if x[0] == "rebel35" and x[9] != rebel_motive_035(x[5], x[6], x[4], x[7], x[8]):
                out.append("6.5: rebellion of c%d in %d: motive %d" % (x[2], x[1], x[9]))
            if x[0] == "refusal35" and x[6] != refusal_motive_035(list(x[4]), x[1], x[5], t["call_resent_years"]):
                out.append("6.5: refusal of c%d in %d: motive %d" % (x[3], x[1], x[6]))
    # 11 blocs: no 121 or alliance_formed raises a bloc above bloc_share_max
    bmax = va.at["bloc_share_max"]
    for x in va.log:
        if x[0] == "bloc":
            for b0, b1 in zip(x[3], x[4]):
                if b1 > bmax and b1 > b0:
                    out.append("11: event %d in %d raises a bloc to %d" % (x[2], x[1], b1))
    return out


def replay_stats(res):
    return " ".join("%s=%s" % kv for kv in stats_of_tables(Rows(res)))


# ---------------------------------------------------------------------------
# World files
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


def tuning_of_root(root):
    """history.vassalage and figures' blight fields of a data root (None when the root lacks the file)."""
    import tomllib
    p = os.path.join(root, "history", "vassalage.toml")
    if not os.path.exists(p):
        return None
    with open(p, "rb") as f:
        d = tomllib.load(f)
    t = d.get("history", d).get("vassalage", d)
    t = {k: v for k, v in t.items() if k in dict((x[0], 1) for x in fields())}
    fp = os.path.join(root, "history", "figures.toml")
    if os.path.exists(fp):
        with open(fp, "rb") as f:
            fd = tomllib.load(f)
        fd = fd.get("history", fd).get("figures", fd)
        if "blight_strong_dead" in fd:
            t["_blight"] = (fd["blight_strong_dead"], fd["blight_great_dead"])
    return t


def table_hash(rows):
    h = hashlib.sha256()
    for r in rows:
        h.update(repr(tuple(r)).encode("ascii", "backslashreplace"))
        h.update(b"\n")
    return h.hexdigest()


def world_case_lines(name, res):
    """20.3's per-case lines from rows (vassal rows, 121 to 128 with values and causes, kind 40, stats)."""
    w = Rows(res)
    ids = set(w.of(*K.keys()))
    k40 = set(w.of("settlements_ceded"))
    o = ["case %s" % name, "table vassal_rows %s" % table_hash(w.vassal_rows())]
    o.append("table events_121_128 %s" % table_hash([w.ev[e] for e in sorted(ids)] +
                                                    [v for v in res.get("event_value", []) if v[0] in ids] +
                                                    [c for c in res.get("event_cause", []) if c[0] in ids]))
    o.append("table events_40 %s" % table_hash([w.ev[e] for e in sorted(k40)] +
                                               [p for p in res.get("event_participant", []) if p[0] in k40]))
    o += ["stat %s %s" % kv for kv in stats_of_tables(w)]
    return o


# ---------------------------------------------------------------------------
# Golden vectors (formulas; C++ ports recompute them in history_vassalage_golden_test.cpp)
# ---------------------------------------------------------------------------

def vectors():
    """name -> list of text lines; each line `args -> result`; the golden file holds their SHA-256."""
    t = starts()
    v = {}
    v["chain"] = ["%d %s %d -> %d" % (b, fs, cap, chain(b, fs, cap)) for b in (0, 1, 450, 1000, 999999)
                  for fs in ([], [1000], [0, 4000], [4000, 4000, 4000], [999, 1001], [1500, 500]) for cap in (1000, 900)]
    v["submit_p"] = ["%d %d %d %d %d -> %d" % (fL, fW, d, tw, tl, submit_p(t, fL, fW, d, tw, tl))
                     for fL in (0, 100, 349, 699) for fW in (1000,) for d in (-2000, -700, -1, 0, 399, 400, 2000)
                     for tw in (-1, 0, 1, 2, 3, 4) for tl in (-1, 1, 2)]
    v["threat_p"] = ["%d %d %d %d %d -> %d" % (rb, d, ta, tb, I, threat_p(t, rb, d, ta, tb, I))
                     for rb in (0, 100, 349) for d in (-1000, 0, 400) for ta in (-1, 3) for tb in (1, 2)
                     for I in (500, 1000, 2000)]
    v["tribute"] = ["%d %d %d %d %d %d -> %d %d" % (Y, L, nxt, P, tau, q, tribute_k(Y, L, nxt, 50, q),
                                                    tribute_n(t, P, tau, tribute_k(Y, L, nxt, 50, q)))
                    for Y, L, nxt in ((100, 1, 100), (100, 50, 100), (100, 120, 110), (200, 25, 150))
                    for P in (0, 49, 1000, 123456) for tau in (-1, 2, 3) for q in (0, 1)]
    v["call"] = ["%d %d %d %d %d -> %d %d" % (side, le if le is not None else -1, ow, tau, d,
                                              call_p(t, side, 1000, le, ow, tau, d),
                                              refusal_motive(call_factors(t, side, 1000, le, ow, tau, d)[1]))
                 for side in (0, 1) for le in (None, 949, 950, 1000) for ow in (0, 1, 4) for tau in (-1, 1, 2, 3)
                 for d in (-1000, -800, 0, 300)]
    v["protect"] = ["%d %d %d %d %d -> %d" % (fO, fb, fa, ow, tau, protect_p(t, fO, fb, fa, ow, tau))
                    for fO in (0, 500, 2000) for fb in (100,) for fa in (0, 1000, 5000) for ow in (0, 1, 3)
                    for tau in (-1, 3, 4)]
    v["rebel"] = []
    for fV in (0, 300, 700, 2000):
        for fO in (1000, 3000):
            for ow in (0, 2):
                for d in (-1500, -300, 0):
                    for ab in (0, 999, 1000):
                        for tv in (-1, 1, 2):
                            f = rebel_factors(t, 1000, fV, fO, ow, d, ab, tv, 3)
                            v["rebel"].append("%d %d %d %d %d %d -> %d %d %d" % (
                                fV, fO, ow, d, ab, tv, rebel_p(t, 1000, f), rebel_motive(0, ab != 0 and ab >= 1000, f),
                                rebel_motive(7, True, f)))
    v["release_absorb"] = ["%d %s -> %d %d" % (tau, L, release_p(t, tau, L), absorb_p(t, tau, L))
                           for tau in (-1, 0, 1, 2, 3, 4) for L in (None, 1, 50, 2000)]
    v["strength"] = ["%d -> %d" % (dead, strength(dead, 200, 1000)) for dead in (0, 199, 200, 999, 1000, 10 ** 6)]
    v["telling"] = ["%d -> %d" % (n, telling(n)) for n in range(7)]
    return v


def vectors_035():
    """FA-01a's formula vectors (golden/fa-01a-vassalage.txt; the C++ port is fa_01a_checks.hpp's fa01a_f)."""
    t = dict(starts(), rebel_defiant_permille=300, call_resent_years=100, release_reason_years=100)
    v = {}
    v["abandoned"] = ["%d %d %d %d -> %d" % (aw, op, Y, au, abandoned_035(aw, op, Y, au))
                      for aw in (0, 7) for op in (0, 1) for Y in (100, 150, 151) for au in (0, 150)]
    v["rebel_035"] = []
    for fV in (300, 2000):
        for ow in (0, 2):
            for d in (-1500, 0):
                for ab in (0, 1):
                    for tv in (-1, 1, 2):
                        for rf in (0, 1, 3, 5):
                            for h in (0, 9):
                                f = rebel_factors_035(t, 1000, fV, 1000, ow, d, ab, tv, 3, rf)
                                v["rebel_035"].append("%d %d %d %d %d %d %d -> %d %d %d %d" % (
                                    fV, ow, d, ab, tv, rf, h, f["f_defy"], rebel_p_035(t, 1000, f),
                                    rebel_motive_035(0, ab, f, h, rf), rebel_motive_035(5, ab, f, h, rf)))
    v["refusal_035"] = ["%d %d %d %d %d %d -> %d %d" % (side, le if le is not None else -1, ow, tau, d, age,
                                                        refusal_motive_035(call_factors(t, side, 1000, le, ow, tau, d)[1],
                                                                           1000, 1000 - age, 100),
                                                        counted(refusal_motive_035(call_factors(t, side, 1000, le, ow,
                                                                                                tau, d)[1],
                                                                                   1000, 1000 - age, 100)))
                        for side in (0, 1) for le in (None, 960) for ow in (0, 1) for tau in (-1, 2)
                        for d in (-800, 300) for age in (0, 99, 100, 500)]
    v["release_reason"] = ["%d %d %d %d %d -> %d" % (ls, ly, Y, ry, len(ws), release_reason_035(ls, ly, Y, ry, ws))
                           for ls in (0, 40) for ly in (850, 900) for Y in (1000,) for ry in (0, 100, 150)
                           for ws in ([], [12], [12, 30])]
    bonds = [(3, 500, 10, [10, 20, 30]), (3, 400, 5, [5, 25, 26, 27]), (2, 900, 40, [40, 41]), (1, 50, 60, [60]),
             (0, 999, 70, [70, 71]), (3, 500, 8, [8, 9])]
    v["pin_walk"] = ["%d -> %s" % (n, " ".join(str(x) for x in pin_walk(bonds[:n]))) for n in range(len(bonds) + 1)]
    return v


def golden_035_text():
    o = ["# FA-01a 7.3: formula vectors of the vassalage follow-ups (generator 0.35.0), written by",
         "# worldgen/tests/reference/fa_01_vassalage_reference.py golden-fa01a (the test writer's reference, never from C++",
         "# output). Lines: vector <name> <count> <sha256 of the lines `args -> result`, each followed by LF>."]
    for name, lines in vectors_035().items():
        o.append("vector %s %d %s" % (name, len(lines), hashlib.sha256("".join(x + "\n" for x in lines).encode())
                                      .hexdigest()))
    return "\n".join(o) + "\n"


GOLDEN_035 = os.path.join(REPO, "worldgen", "tests", "golden", "fa-01a-vassalage.txt")


GOLDEN_HEADER = """\
# FA-01 20.3: golden values of vassalage (generator 0.34.0, schema 16), written by
# worldgen/tests/reference/fa_01_vassalage_reference.py golden (the test writer's reference, never from C++ output).
# Lines: vector <name> <count> <sha256 of the lines `args -> result`, each followed by LF> (formulas of 1, 3 to 6 and 9,
# with the starting tuning of 13.2); streams <the seven names of 13.1, space separated>; then per
# world case: case <name>; table vassal_rows <sha256>; table events_121_128 <sha256>; table events_40 <sha256>;
# stat <key> <value> (16.1). World cases (by replay, golden --geo DIR): vassalage-small at 512 on seeds 0 to 9,
# vassalage-forced at 512 on seed 0, zero at 512 on seed 0 (default parameters; figures' blight fields at 13.3's
# starts 200 and 1000), shipped seed 42 at 1024 (PENDING until the data root holds history/vassalage.toml).
"""


GOLDEN_CASES = [("vassalage-small-%d-512" % s, "vassalage-small", s, 512) for s in range(10)] + \
    [("vassalage-forced-0-512", "vassalage-forced", 0, 512), ("zero-0-512", "zero", 0, 512),
     ("shipped-42-1024", "shipped", 42, 1024)]


def golden_text(inputs=None, geo=None, root=None):
    """The vectors and streams; the world cases by replay on the geography of DIR/geo-<seed>-<size>.db (--geo: any
    world file of that seed and size with the default parameters), or from C++ world files DIR/<case>.db (--inputs,
    rows only). The shipped case is written only when the data root holds history/vassalage.toml."""
    import time
    o = [(GOLDEN_HEADER.replace("(generator 0.34.0, schema 16)", "(generator 0.35.0, schema 16; FA-01a)")
          if V035 else GOLDEN_HEADER).rstrip("\n")]
    for name, lines in vectors().items():
        o.append("vector %s %d %s" % (name, len(lines), hashlib.sha256("".join(x + "\n" for x in lines).encode())
                                      .hexdigest()))
    o.append("streams " + " ".join(STREAMS))
    root = root or os.path.join(REPO, "game", "data")
    base = None
    for name, tname, seed, size in GOLDEN_CASES:
        p = os.path.join(inputs, name + ".db") if inputs else None
        g = os.path.join(geo, "geo-%d-%d.db" % (seed, size)) if geo else None
        if p and os.path.exists(p):
            o += world_case_lines(name, rows_of_db(p))
        elif g and os.path.exists(g) and (tname != "shipped" or tuning_of_root(root) is not None):
            t0 = time.time()
            use()
            if base is None:
                base = data_of_root(root)
            res = run_world(g, data_034(dict(starts(), **tuning_named(tname, root)), base[0], blight=base[1]))
            bad = reader_problems(Rows(res)) + violations(Rows(res), dict(res["_world"].vassalage.t)) + \
                replay_problems(res)
            assert not bad, (name, bad[:5])
            o += world_case_lines(name, res)
            print("%s: %d events, %.1fs" % (name, len(res["event"]), time.time() - t0), file=sys.stderr)
        else:
            o.append("case %s PENDING" % name)
    return "\n".join(o) + "\n"


# ---------------------------------------------------------------------------
# Units
# ---------------------------------------------------------------------------

class Checker:
    def __init__(self):
        self.count = self.failures = 0

    def eq(self, what, got, want):
        self.count += 1
        if got != want:
            self.failures += 1
            print("FAIL %s: got %r, want %r" % (what, got, want))

    def ok(self, what, cond):
        self.eq(what, bool(cond), True)


def check_units(c):
    t = starts()
    # 1 the chain
    c.eq("1 chain bound", chain(1000000, [4000, 4000], 10 ** 7), 1000000)
    c.eq("1 chain cap", chain(1000, [1500], 900), 900)
    c.eq("1 chain factor 0", chain(1000, [2000, 0, 4000], 1000), 0)
    c.eq("1 chain order: floor after each factor", (chain(3, [500, 2000], 1000), chain(3, [2000, 500], 1000)), (2, 3))
    c.eq("1 chain bound before a cut", (chain(800000, [4000, 250], 10 ** 7), 800000 * 4000 // 1000 * 250 // 1000),
         (250000, 800000))
    # 3.1
    c.eq("3.1 A3 at the edge", (submit_conditions(t, 1, 1, 0, 0, 0, 699, 1000, 0, 1),
                                submit_conditions(t, 1, 1, 0, 0, 0, 700, 1000, 0, 1)), (0, 3))
    c.eq("3.1 A1..A6", [submit_conditions(t, *a) for a in ((0, 1, 0, 0, 0, 1, 10, 0, 1), (1, 1, 5, 0, 0, 1, 10, 0, 1),
                                                         (1, 1, 0, 0, 3, 1, 10, 0, 1), (1, 1, 0, 0, 0, 1, 10, 1, 1),
                                                         (1, 1, 0, 0, 0, 1, 10, 0, 0))], [1, 1, 2, 4, 5])
    c.eq("3.1 A6", submit_conditions(dict(t, submit_permille=0), 1, 1, 0, 0, 0, 1, 10, 0, 1), 6)
    # r = 350, f_weak = 500; w = (0 + 700) * 1000 // 1100 = 636; f_disp = 150 + 850 * 636 // 1000 = 690
    c.eq("3.1 f_disp", disp_factor(t, 0), 690)
    c.eq("3.1 p", submit_p(t, 350, 1000, 0, 0, 0), 450 * 500 // 1000 * 690 // 1000)
    c.eq("3.1 p grasping overlord, warlike vassal", submit_p(t, 350, 1000, 0, 3, 1),
         chain(450, [500, 690, 1400, 500], 900))
    c.eq("3.1 disposition below the min: floor", disp_factor(t, -2000), 150)
    c.eq("3.1 disposition above full: 1000", disp_factor(t, 2000), 1000)
    # 3.2
    c.eq("3.2 rb", threat_rb(1000, 100, [50, 25]), 175)
    c.eq("3.2 p turbulent", threat_p(t, 175, 0, -1, -1, 2000), chain(30, [500, 690, 1000, 1000], 900))
    # 3.3, 3.4
    c.eq("3.3 budget", submit_budget(5, 2, [7, 9], True), [(5, 2), (7, 1), (9, 1)])
    c.eq("3.4 more settlements", foothold_region([(4, 1, 900), (9, 2, 100)]), 9)
    c.eq("3.4 then more people", foothold_region([(4, 2, 900), (9, 2, 100)]), 4)
    c.eq("3.4 then the smaller id", foothold_region([(9, 2, 100), (4, 2, 100)]), 4)
    c.eq("3.4 none", foothold_region([]), 0)
    # 4.1
    c.eq("4.1 T2 due", (tribute_due(100, 1, 100, False), tribute_due(99, 1, 100, False)), (True, False))
    c.eq("4.1 Q4 due", (tribute_due(60, 41, 100, True), tribute_due(60, 40, 100, True)), (True, False))
    c.eq("4.1 Q4 k", tribute_k(60, 120, 100, 50, True), 1 + (179 - 100) // 50)
    c.eq("4.1 n", tribute_n(t, 1234, 3, 2), 1234 * 20 // 1000 * 1500 // 1000 * 2)
    c.eq("4.1 n = 0 for a small realm", tribute_n(t, 49, 0, 1), 0)
    # 4.2
    b, fs = call_factors(t, 0, 1000, 960, 1, 2, -800)
    c.eq("4.2 factors", (b, fs), (850, [600, 700, 700, 300]))
    c.eq("4.2 motive: the smallest, cold", refusal_motive(fs), 4)
    c.eq("4.2 motive tie to the smaller code", refusal_motive([700, 700, 1000, 1000]), 1)
    c.eq("4.2 motive none", refusal_motive([1000, 1000, 1200, 1000]), 0)
    c.eq("4.2 motive its ruler", refusal_motive([1000, 1000, 700, 1000]), 3)
    c.eq("4.2 counted", [counted(m) for m in range(5)], [1, 0, 0, 1, 1])
    c.eq("4.2 weary at the edge", (call_factors(t, 1, 1000, 950, 0, -1, 0)[1][0],
                                   call_factors(t, 1, 1000, 949, 0, -1, 0)[1][0],
                                   call_factors(t, 1, 1000, None, 0, -1, 0)[1][0]), (600, 1000, 1000))
    c.eq("4.2 busy floor", call_factors(t, 1, 1000, None, 4, -1, 0)[1][1], 0)
    c.eq("4.2 p", call_p(t, 0, 1000, 960, 1, 2, -800), chain(850, [600, 700, 700, 300], 1000))
    c.eq("4.2 forfeit", forfeit_n(t, 1000), 30)
    # 4.3
    c.eq("4.3 sigma capped", protect_p(t, 2000, 100, 1000, 0, 4), chain(600, [1000, 1300, 1000], 1000))
    c.eq("4.3 sigma", protect_p(t, 500, 100, 1000, 1, 3), chain(600, [700, 600, 600], 1000))
    c.eq("4.3 eligible: wars at the max", protect_eligible(t, True, False, False, True, True, 2), False)
    # 4.4
    c.eq("4.4 most populous then smaller id", (defiant_town([(5, 300), (3, 300), (9, 100)]), defiant_town([])), (3, 0))
    c.eq("4.4 capital excluded", defiant_candidate(True, False, True, True, False, 1), False)
    c.eq("4.4 single settlement in a held region excluded", defiant_candidate(False, False, True, True, True, 1), False)
    c.eq("4.4 a foothold region (not held by V)", defiant_candidate(False, False, True, True, False, 1), True)
    c.eq("4.4 two in a held region", defiant_candidate(False, False, True, True, True, 2), True)
    c.eq("4.4 hidden excluded", defiant_candidate(False, True, True, True, False, 1), False)
    # 5.1
    f = rebel_factors(t, 1000, 700, 2000, 1, -500, 0, 1, 3)
    c.eq("5.1 factors", f, dict(f_str=500, f_busy=1500, f_hate=1500, f_aband=1000, f_temper=1600, f_otemper=1400))
    c.eq("5.1 p", rebel_p(t, 1000, f), chain(4, [500, 1500, 1500, 1000, 1600, 1400], 300))
    c.eq("5.1 motive: ruler's temper largest", rebel_motive(0, False, f), 4)
    c.eq("5.1 motive: tie to the smaller code", rebel_motive(0, False, dict(f, f_temper=1500)), 1)
    c.eq("5.1 motive 5 before 6", rebel_motive(9, True, f), 5)
    c.eq("5.1 motive 6 before the factors", rebel_motive(0, True, f), 6)
    c.eq("5.1 motive none above 1000", rebel_motive(0, False, dict(f_busy=1000, f_str=900, f_hate=1000, f_temper=800)), 0)
    c.eq("5.1 abandoned 0 is none (T-R3)", rebel_factors(t, 0, 1, 1, 0, 0, 0, -1, -1)["f_aband"], 1000)
    c.eq("5.1 abandoned at Y", rebel_factors(t, 50, 1, 1, 0, 0, 50, -1, -1)["f_aband"], 2000)
    c.eq("5.1 strength cap", rebel_factors(t, 0, 5000, 1000, 0, 0, 0, -1, -1)["f_str"], 2000)
    c.eq("5.1 R1", [rebel_eligible(t, 100, 51, 0, 1, 1, 0, 0, 1, 3), rebel_eligible(t, 100, 50, 0, 1, 1, 0, 0, 1, 3),
                    rebel_eligible(t, 100, 0, 101, 1, 1, 0, 0, 1, 3)], [1, 0, 1])
    c.eq("5.1 R2 R3 R4", [rebel_eligible(t, 100, 0, 0, 1, 1, 1, 0, 1, 3), rebel_eligible(t, 100, 0, 0, 1, 1, 0, 1, 1, 3),
                          rebel_eligible(t, 100, 0, 0, 1, 1, 0, 0, 1, 0),
                          rebel_eligible(dict(t, rebel_permille=0), 100, 0, 0, 1, 1, 0, 0, 1, 3)], [2, 2, 3, 4])
    # 6
    c.eq("6.2 weak", [weak_step(t, 100, 599, 1000, 0), weak_step(t, 150, 599, 1000, 100),
                      weak_step(t, 200, 599, 1000, 100), weak_step(t, 200, 600, 1000, 100)],
         [(100, False), (100, False), (100, True), (0, False)])
    c.eq("6.3 release T2 and Q4", (release_p(t, 0), release_p(t, 2), release_p(t, 2, 50), release_p(t, 1, 50)),
         (0, 2, 100, 0))
    c.eq("6.4 absorb Q4 capped", absorb_p(dict(t, absorb_permille=100), 3, 50), 1000)
    c.eq("6.4 eligible", [absorb_eligible(t, 400, 100, 300, 1000, False, 150, False, False),
                          absorb_eligible(t, 400, 100, 301, 1000, False, 150, False, False),
                          absorb_eligible(t, 400, 100, 300, 1000, False, 149, False, False),
                          absorb_eligible(t, 400, 100, 300, 1000, True, -999, False, False),
                          absorb_eligible(t, 400, 100, 300, 1000, True, 999, True, False),
                          absorb_eligible(t, 400, 101, 300, 1000, True, 999, False, False)],
         [True, False, False, True, False, False])
    # 7
    allies = {1: {2}, 2: {1}}
    ov = {3: 1, 4: 2, 5: 6}
    c.eq("7.1 members with an ally's vassal", bloc_members(allies, ov, 1), [1, 2, 3, 4])
    c.eq("7.1 a vassal's bloc is its overlord's", bloc_members(allies, ov, 3), [1, 2, 3, 4])
    c.eq("7.1 free alone", bloc_members(allies, ov, 7), [7])
    share = {1: 200, 2: 100, 3: 50, 4: 40, 6: 300, 5: 10}
    c.eq("7.1 bs", bloc_share(allies, ov, share, 4), 390)
    c.eq("7.2 bloc test", (bloc_test(allies, ov, share, 1, 6), bloc_test(allies, ov, share, 1, 5)), (False, True))
    c.eq("7.3 shed smallest share then larger id", shed({}, {3: 1, 4: 1, 5: 1}, {1: 600, 3: 60, 4: 60, 5: 200}, 1),
         [4, 3, 5])
    c.eq("7.3 stops at 700", shed({}, {3: 1, 4: 1}, {1: 600, 3: 100, 4: 60}, 1), [4])
    c.eq("7.3 no shedding with allies", shed({1: {9}}, {3: 1}, {1: 900, 3: 60}, 1), [])
    c.eq("7.3 Q4 budget stops the pass", shed({}, {3: 1, 4: 1}, {1: 690, 3: 20, 4: 30}, 1, budget={3: False}), [])
    # 8.1
    al = lambda a, b: {a, b} == {2, 7}   # noqa: E731
    ov2 = {3: 2, 4: 2, 5: 9}
    c.eq("8.1 bound", [bound(ov2, al, 3, 2), bound(ov2, al, 2, 3), bound(ov2, al, 3, 4), bound(ov2, al, 3, 7),
                       bound(ov2, al, 7, 4), bound(ov2, al, 3, 5), bound(ov2, al, 2, 9)],
         [True, True, True, True, True, False, False])
    # 9, 14.1
    c.eq("9.2 strength edges", [strength(d, 200, 1000) for d in (0, 199, 200, 999, 1000)], [1, 1, 2, 2, 3])
    c.eq("9.2 code defaults: 3 (T-R13)", strength(0, 0, 0), 3)
    c.eq("9.1 codes", [RULE_CODES[k] for k in ("conquest", "capital_sack", "great_sack", "slaughter", "plague",
                                               "heartland", "ravage", "deep")], list(range(1, 9)))
    c.eq("14.1 telling", [telling(n) for n in range(5)], [0, 1, 2, 0, 1])
    c.eq("chance edge", [chance_pm(((e - 1) * (1 << 32) // 1000) << 32, e) for e in (1, 500, 1000)], [True] * 3)
    # 13.2 and 13.3
    c.eq("13.2 starts pass", tuning_messages(starts()), [])
    c.eq("13.2 defaults pass", tuning_messages(defaults()), [])
    c.eq("13.2 vassalage_disposition", data_check_messages(dict(starts(), submit_full_disposition=-700)),
         ["submit_full_disposition -700 is not above submit_min_disposition -700"])
    c.eq("13.2 vassalage_force", data_check_messages(dict(starts(), threat_force_permille=701)),
         ["threat_force_permille 701 is above submit_force_permille 700"])
    c.eq("13.2 bound", tuning_messages(dict(starts(), vassals_max=17)), ["vassals_max 17 outside [0, 16]"])
    c.eq("13.2 record bound", tuning_messages(dict(starts(), call_temper=dict(starts()["call_temper"], just=4001))),
         ["call_temper.just 4001 outside [0, 4000]"])
    c.eq("13.3 figures_blight", (figures_blight_message(1001, 1000), figures_blight_message(1000, 1000)),
         (["blight_strong_dead 1001 is above blight_great_dead 1000"], []))
    c.eq("13.2 field count", len(FIELDS), 55)
    for name, ft in fixture_tunings().items():
        c.eq("20.3 fixture %s passes" % name, tuning_messages(ft), [])


def hand_rows():
    """The hand-made rows of check_rows (a bond 2 under 1, 100 to 200, with every obligation) and their writer."""
    kinds = [(i, "k%d" % i) for i in range(1, 121)]
    named = {20: "claim", 21: "war_declared", 27: "peace", 28: "truce", 30: "civ_conquered", 34: "war_won",
             40: "settlements_ceded", 58: "disposition_turned", 80: "figure_died"}
    kinds = [(i, named.get(i, k)) for i, k in kinds] + [(k[0], k[1]) for k in KINDS]
    roles = [(20, 1, "claimant", 3, 1, 1), (20, 2, "holder", 3, 1, 1), (21, 1, "attacker", 3, 1, 1),
             (21, 2, "defender", 3, 1, 1), (27, 1, "winner", 3, 1, 1), (27, 2, "loser", 3, 1, 1),
             (28, 1, "parties", 3, 2, 2), (40, 1, "from", 3, 1, 1), (40, 2, "to", 3, 1, 1),
             (40, 3, "settlement", 4, 1, 0), (80, 1, "figure", 6, 1, 1), (80, 2, "civilization", 3, 1, 1)]
    vals = [(27, 1, "years"), (28, 1, "years"), (80, 1, "how"), (80, 2, "age")]
    for kid, _k, _r, _s, rs, vs in KINDS:
        roles += [(kid, i + 1, r[0], r[1], r[2], r[3]) for i, r in enumerate(rs)]
        vals += [(kid, i + 1, v[0]) for i, v in enumerate(vs)]
    res = dict(event_kind=kinds, event_kind_role=roles, event_kind_value=vals, event=[], event_participant=[],
               event_value=[], event_cause=[], relation=[], region_control=[], settlement=[], _end=999,
               civilization=[(c, "C%d" % c, 1, 1, c, 0, 0, 0, None, 0) for c in (1, 2, 3)])
    seq = {}
    for k, s, r, *_x in roles:
        seq.setdefault(k, {})[r] = s

    def ev(eid, kid, year, parts, values=(), causes=()):
        res["event"].append((eid, year, year, kid, 1, 0, 0, 0))
        for i, (r, x) in enumerate(parts):
            res["event_participant"].append((eid, i + 1, seq[kid][r], 3, x))
        for i, v in enumerate(values):
            res["event_value"].append((eid, i + 1, v))
        for x in causes:
            res["event_cause"].append((eid, x))
    ev(1, 20, 100, (("claimant", 1), ("holder", 2)))
    ev(2, 121, 100, (("vassal", 2), ("overlord", 1)), (1, 0), (1,))
    ev(3, 122, 150, (("payer", 2), ("payee", 1)), (40, 1, 0, 0), (2,))
    ev(4, 21, 160, (("attacker", 1), ("defender", 3)))
    ev(5, 123, 160, (("vassal", 2), ("overlord", 1), ("enemy", 3)), (1, 0), (2, 4))
    ev(6, 124, 170, (("vassal", 2), ("overlord", 1), ("enemy", 3)), (4, 1), (2, 4))
    ev(7, 122, 170, (("payer", 2), ("payee", 1)), (12, 0, 1, 0), (6,))
    ev(8, 126, 200, (("vassal", 2), ("overlord", 1)), (5, 0), (2,))
    res["relation"].append((3, 2, 3, 1, "vassal", 100, 200, 2, 8))
    return res, ev


def check_rows(c):
    """15.2 and 18 on hand-made rows."""
    res, _ev = hand_rows()
    w = Rows(res)
    c.eq("15.2 a clean bond", reader_problems(w), [])
    c.eq("18 a clean bond", violations(w, dict(starts(), _blight=(200, 1000))), [])
    c.eq("16.1 bond line", bond_line(w, w.vassal_rows()[0]),
         "  c2 C2 under c1 C1: 100-200, under threat, e2; tribute 1 times, 40 people; joined 1, refused 1; released e8")
    c.eq("16.1 stats head", stats_of_tables(w)[:8], [("vassal_submissions", 1), ("vassal_submissions_war", 0),
                                                     ("vassal_submissions_threat", 1), ("vassal_bonds_at_end", 0),
                                                     ("vassal_tribute_events", 1), ("vassal_tribute_people", 40),
                                                     ("vassal_forfeits", 1), ("vassal_calls_joined", 1)])
    c.eq("16.1 civ lines", (civ_lines(w, 2, "full"), civ_lines(w, 1, "full")),
         (["  overlord: c1 C1 100-200", "  vassals: 0"], ["  vassals: 1", "    c2 C2: 100-200, released"]))

    def corrupt(edit, want):
        r2 = {k: (list(v) if isinstance(v, list) else v) for k, v in res.items()}
        edit(r2)
        c.eq("15.2 %s" % want, reader_problems(Rows(r2))[:1], [want])
    corrupt(lambda r: r["event_value"].__setitem__(0, (2, 1, 0)),
            "corrupt table 'event': row 2: vassal_submitted how 0 and its cause disagree")
    corrupt(lambda r: r["event"].__setitem__(2, (3, 250, 250, 122, 1, 0, 0, 0)),
            "corrupt table 'event': row 3: vassal_tribute outside a bond")
    corrupt(lambda r: r["event_value"].__setitem__(3, (3, 2, 0)),
            "corrupt table 'event': row 3: vassal_tribute forfeit 0 and its cause disagree")
    corrupt(lambda r: r["event_value"].__setitem__(6, (5, 1, 0)),
            "corrupt table 'event': row 5: vassal_joined_war does not follow its war")
    corrupt(lambda r: r["event_value"].__setitem__(14, (8, 1, 2)),
            "corrupt table 'event': row 8: vassal_freed how 2 and its cause disagree")
    corrupt(lambda r: r["relation"].__setitem__(0, (3, 2, 3, 1, "vassal", 100, 200, 1, 8)),
            "corrupt table 'event': row 2: vassal_submitted how 1 and its cause disagree")


def check_units_035(c):
    """FA-01a's arithmetic (1.1 to 1.4, 4.1) and tuning (3.1) by hand."""
    t = dict(starts(), rebel_defiant_permille=300, call_resent_years=100, release_reason_years=100)
    c.eq("3.1 field count", len(fields()), 58)
    c.eq("3.1 appended in order", [f[0] for f in fields()[-3:]],
         ["rebel_defiant_permille", "call_resent_years", "release_reason_years"])
    c.eq("3.1 starts and code defaults", ([starts()[f[0]] for f in FIELDS_035], [defaults()[f[0]] for f in FIELDS_035]),
         ([300, 100, 100], [0, 0, 0]))
    c.eq("3.1 bounds", tuning_messages(dict(starts(), call_resent_years=1001)), ["call_resent_years 1001 outside [0, 1000]"])
    c.eq("3.1 missing", tuning_messages({k: v for k, v in starts().items() if k != "release_reason_years"}),
         ["missing field release_reason_years"])
    ft = fixture_tunings()
    c.eq("3.1 fixtures", ([ft["vassalage-small"][f[0]] for f in FIELDS_035], [ft["zero"][f[0]] for f in FIELDS_035],
                          [ft["vassalage-forced"][f[0]] for f in FIELDS_035]), ([1000, 200, 300], [0, 0, 0],
                                                                               [1000, 200, 300]))
    for name, x in ft.items():
        c.eq("3.1 fixture %s passes" % name, tuning_messages(x), [])
    # 1.1
    c.eq("1.1 abandoned", [abandoned_035(0, 1, 100, 200), abandoned_035(7, 1, 300, 200), abandoned_035(7, 0, 200, 200),
                           abandoned_035(7, 0, 201, 200), abandoned_035(7, 0, 100, 0)], [False, True, True, False, False])
    # 1.2
    f = rebel_factors_035(t, 1000, 700, 2000, 1, -500, False, 1, 3, 2)
    c.eq("1.2 factors", f, dict(f_str=500, f_busy=1500, f_hate=1500, f_aband=1000, f_temper=1600, f_otemper=1400,
                                f_defy=1600))
    c.eq("1.2 f_defy min(3, refusals)", [rebel_factors_035(t, 0, 1, 1, 0, 0, False, -1, -1, r)["f_defy"]
                                         for r in (0, 1, 3, 4, 9)], [1000, 1300, 1900, 1900, 1900])
    c.eq("1.2 f_defy at the bound", rebel_factors_035(dict(t, rebel_defiant_permille=1000), 0, 1, 1, 0, 0, False, -1,
                                                      -1, 3)["f_defy"], 4000)
    c.eq("1.2 abandoned factor", rebel_factors_035(t, 0, 1, 1, 0, 0, True, -1, -1, 0)["f_aband"], 2000)
    c.eq("1.2 p: f_defy after f_aband", rebel_p_035(t, 1000, f), chain(4, [500, 1500, 1500, 1000, 1600, 1600, 1400], 300))
    c.eq("1.2 motive: temper largest without hatred event", rebel_motive_035(0, False, f, 0, 2), 4)
    c.eq("1.2 motive: f_defy 1900 above temper 1600", rebel_motive_035(0, False, dict(f, f_defy=1900), 0, 3), 7)
    c.eq("1.2 motive: f_defy not a candidate without refusals", rebel_motive_035(0, False, dict(f, f_defy=1900), 0, 0), 4)
    c.eq("1.2 motive: hatred only with a recorded hatred", (rebel_motive_035(0, False, dict(f, f_hate=1700), 0, 0),
                                                           rebel_motive_035(0, False, dict(f, f_hate=1700), 9, 0)), (4, 3))
    c.eq("1.2 motive: tie to the smaller code", rebel_motive_035(0, False, dict(f, f_temper=1500, f_hate=1500), 9, 0), 1)
    c.eq("1.2 motive 5 before 6, 6 before the factors", (rebel_motive_035(4, True, f, 9, 3),
                                                        rebel_motive_035(0, True, f, 9, 3)), (5, 6))
    c.eq("1.2 motive 0", rebel_motive_035(0, False, dict(f_busy=1000, f_str=900, f_hate=1500, f_temper=800,
                                                         f_defy=1000), 0, 0), 0)
    # 1.4
    fs = [1000, 1000, 1000, 300]
    c.eq("1.4 cold in the first century is still bitter", [refusal_motive_035(fs, 1000, s0, 100)
                                                          for s0 in (998, 901, 900, 0)], [5, 5, 4, 4])
    c.eq("1.4 off at 0", refusal_motive_035(fs, 1000, 1000, 0), 4)
    c.eq("1.4 only motive 4 turns", refusal_motive_035([300, 1000, 1000, 1000], 1000, 1000, 100), 1)
    c.eq("1.4 motive 5 is counted", counted(5), 1)
    # 1.3
    c.eq("1.3 service within the years", release_reason_035(40, 900, 1000, 100, [12]), 40)
    c.eq("1.3 service too old: its own wars", release_reason_035(40, 899, 1000, 100, [12, 30]), 30)
    c.eq("1.3 no reason", release_reason_035(0, 0, 1000, 100, []), 0)
    c.eq("1.3 years 0: service of the same year only", (release_reason_035(40, 1000, 1000, 0, []),
                                                        release_reason_035(40, 999, 1000, 0, [])), (40, 0))
    # 4.1
    bonds = [(3, 500, 10, [10, 20, 30]), (3, 400, 5, [5, 25, 26, 27]), (2, 900, 40, [40, 41]), (1, 50, 60, [60])]
    c.eq("4.1 the walk skips a bond that does not fit and goes on", pin_walk(bonds), [10, 20, 30, 40, 41, 60])
    c.eq("4.1 order: rank, then length, then the 121", pin_walk([(1, 10, 9, [9]), (1, 10, 3, [3]), (1, 20, 7, [7])],
                                                                cap=2), [3, 7])
    c.eq("4.1 at most six", len(pin_walk([(3, 1, i, [i, i + 100]) for i in range(1, 9)])), 6)
    c.eq("3.3 templates", (TEMPLATES_035[124].endswith("|Still bitter at its submission}, {vassal}{vassal:under} would "
                                                      "not answer the summons of {overlord} against {enemy}{counted?, "
                                                      "and paid a forfeit for it|}."),
                           "|Long defiant of its overlord's summons}, {rebel}" in TEMPLATES_035[125],
                           TEMPLATES_035[126].endswith("{@causes:vassal_joined_war=in reward for its service,war_declared="
                                                       "which had wars enough of its own|, |}.")), (True, True, True))


def check_rows_035(c):
    """FA-01a 5 (V9 amended, V14), 6 on rows, 4.1, 4.3 to 4.5 on hand-made rows."""
    res, ev = hand_rows()
    w = Rows(res)
    c.eq("5 V9: a release citing only its bond", reader_problems(w)[:1],
         ["corrupt table 'event': row 8: vassal_freed how 5 and its cause disagree"])
    res["event_cause"].append((8, 5))   # the 123 e5 of the pair (its service)
    c.eq("5 V9: a release citing its service", reader_problems(Rows(res)), [])
    w = Rows(res)
    t = dict(starts(), _blight=(200, 1000), release_reason_years=100, call_resent_years=50)
    c.eq("6.3: the service of 160 is 40 years before the release of 200", violations_035(w, t), [])
    c.eq("6.3: with release_reason_years 30 the reason is missing", violations_035(w, dict(t, release_reason_years=30)),
         ["6.3: release e8: reason e0 not cited (causes [2, 5])"])
    c.eq("6.5: a cold refusal 70 years into the bond is motive 5 under call_resent_years 100",
         violations_035(w, dict(t, call_resent_years=100)), ["6.5: refusal e6 motive 4 at bond age 70"])
    c.eq("4.1 S(b), pinned", (story(w, w.vassal_rows()[0]), pinned(w)), ([2, 8], [2, 8]))
    c.eq("4.5 stats", stats_035(w), [("rebellion_motives", "0/0/0/0/0/0/0/0"), ("refusal_motives", "0/0/0/0/1/0"),
                                     ("vassal_summary_pinned", 2)])
    c.eq("4.4 names", civ_lines(w, 1, "summary"), ["  vassals: 1"])
    r2 = {k: (list(v) if isinstance(v, list) else v) for k, v in res.items()}
    r2["relation"] = [(3, 2, 3, 1, "vassal", 100, None, 2, 0)]
    r2["event"] = [e for e in r2["event"] if e[0] != 8]
    c.eq("4.4 names at the end", civ_lines(Rows(r2), 1, "summary"), ["  vassals: 1; at the end: c2 C2"])
    # V14 and 6.2: a war e11 (c3 on c2, 290), a rebellion e13 (300) of the open bond
    r3 = {k: (list(v) if isinstance(v, list) else v) for k, v in r2.items()}

    def ev3(eid, kid, year, parts, values=(), causes=()):
        seq = {}
        for k, sq, rl, *_x in r3["event_kind_role"]:
            seq.setdefault(k, {})[rl] = sq
        r3["event"].append((eid, year, year, kid, 1, 0, 0, 0))
        for i, (rl, x) in enumerate(parts):
            r3["event_participant"].append((eid, i + 1, seq[kid][rl], 3, x))
        for i, v in enumerate(values):
            r3["event_value"].append((eid, i + 1, v))
        for x in causes:
            r3["event_cause"].append((eid, x))

    def v14(r):
        return [x for x in reader_problems(Rows(dict(r, event_cause=sorted(r["event_cause"])))) if "motive" in x]
    ev3(11, 21, 290, (("attacker", 3), ("defender", 2)))
    ev3(13, 125, 300, (("rebel", 2), ("overlord", 1)), (3, 0), (2,))
    c.eq("5 V14 motive 3", v14(r3), ["corrupt table 'event': row 13: vassal_rebelled motive 3 and its cause disagree"])
    r3["event_value"] = [v if v[:2] != (13, 1) else (13, 1, 7) for v in r3["event_value"]]
    c.eq("5 V14 motive 7 without its refusal", v14(r3),
         ["corrupt table 'event': row 13: vassal_rebelled motive 7 and its cause disagree"])
    r3["event_cause"].append((13, 6))   # the counted refusal e6 of the pair
    c.eq("5 V14 motive 7 with its refusal", v14(r3), [])
    r3["event_value"] = [v if v[:2] != (13, 1) else (13, 1, 6) for v in r3["event_value"]]
    r3["event_cause"] = [x for x in r3["event_cause"] if x != (13, 6)] + [(13, 11)]
    c.eq("5 V14 motive 6 with the war that found it alone", v14(r3), [])
    ev3(12, 128, 295, (("overlord", 1), ("vassal", 2), ("enemy", 3)), (0,), (2, 11))
    c.eq("5 V14 motive 6 after a defence", v14(r3),
         ["corrupt table 'event': row 13: vassal_rebelled motive 6 and its cause disagree"])
    r3["event"] = [e for e in r3["event"] if e[0] != 12]
    r3["event_participant"] = [x for x in r3["event_participant"] if x[0] != 12]
    r3["event_value"] = [x for x in r3["event_value"] if x[0] != 12]
    r3["event_cause"] = [x for x in r3["event_cause"] if x[0] != 12]
    w3 = Rows(dict(r3, event_cause=sorted(r3["event_cause"])))
    c.eq("6.2 a war 10 years old is within abandoned_years 50",
         [x for x in violations_035(w3, dict(t, abandoned_years=50)) if x.startswith("6.2")], [])
    c.eq("6.2 not within abandoned_years 5 (its war row is not open)",
         [x for x in violations_035(w3, dict(t, abandoned_years=5)) if x.startswith("6.2")],
         ["6.2: e13's war e11 neither open nor within 5 years"])
    c.eq("4.3 a rebellion without its war is not counted lost here", rebellion_lost(w3, 13), False)


def cmd_units(argv):
    global V035
    c = Checker()
    saved = V035
    V035 = False
    check_units(c)
    check_rows(c)
    V035 = True
    check_units_035(c)
    check_rows_035(c)
    V035 = saved
    print("%d checks, %d failures" % (c.count, c.failures))
    return 1 if c.failures else 0


def cmd_fixtures(argv):
    c = Checker()
    os.makedirs(DATA_DIR, exist_ok=True)
    for name, t in fixture_tunings().items():
        p = os.path.join(DATA_DIR, name + ".toml")
        with open(p, "w", newline="\n", encoding="ascii") as f:
            f.write(toml_text(name, t))
        c.eq("20.3 %s reads back" % name, read_fixture(p), t)
        c.eq("20.3 %s passes 13.2" % name, tuning_messages(read_fixture(p)), [])
    print("%d checks, %d failures" % (c.count, c.failures))
    return 1 if c.failures else 0


def first_difference(a, b):
    a, b = [tuple(x) for x in a], [tuple(x) for x in b]
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            return "row %d: file %r, replay %r" % (i, x, y)
    return None if len(a) == len(b) else "file %d rows, replay %d rows" % (len(a), len(b))


def serve_version_of(paths, argv):
    """0.35.0 (use_035) for `--version 0.35.0` or a first world whose meta generator_version is 0.35.0; else use()."""
    v = argv[argv.index("--version") + 1] if "--version" in argv else None
    if v is None and paths:
        try:
            conn = sqlite3.connect("file:%s?mode=ro" % paths[0], uri=True)
            v = dict(conn.execute("SELECT key, value FROM meta").fetchall()).get("generator_version")
            conn.close()
        except sqlite3.Error:
            v = None
    if v == VERSION_035:
        use_035()
    elif v == "0.42.0":   # FA-05: a 0.42.0 world (served by fa_05_serve) reads V14 and the bond line at 0.42.0
        use_042()
    else:
        unuse_035()
        use()


def cmd_check_world(argv):
    """Rows: 15.2 and the invariants of 18 that rows show. --replay: the world's history replayed from its geography
    (tuning from --tuning NAME, else the root's vassalage.toml, else 13.2's starts) must equal the file's history
    tables, and invariants 4, 6, 7 and 11 are checked on the replay's decisions. --i0: invariant 14 on the world's
    geography (the zero tuning against the build without the subsystem; streams 133 to 139 never drawn)."""
    import time
    opts = ("--data", "--tuning", "--version")
    root = argv[argv.index("--data") + 1] if "--data" in argv else os.path.join(REPO, "game", "data")
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else None
    skip = {argv[i + 1] for i, a in enumerate(argv) if a in opts and i + 1 < len(argv)}
    paths = [a for a in argv if not a.startswith("--") and a not in skip]
    serve_version_of(paths, argv)   # FA-01a integration: before the tuning is read (fields() follows the version)
    if tname:
        t = tuning_named(tname, root)
    else:
        t = tuning_of_root(root) or starts()
        t.pop("_blight", None)
    serve_version_of(paths, argv)
    t = dict(starts(), **t)
    base, blight = data_of_root(root)
    bad = 0
    for path in paths:
        res = rows_of_db(path)
        c = Checker()
        c.eq("%s schema_version" % path, res["meta"].get("schema_version"), str(SCHEMA))
        c.eq("%s generator_version served" % path, res["meta"].get("generator_version"),
             "0.42.0" if V042 else VERSION_035 if V035 else VERSION)
        w = Rows(res)
        for v in reader_problems(w) + violations(w, dict(t, _blight=blight)):
            c.ok("%s %s" % (path, v), False)
        if "--replay" in argv:
            t0 = time.time()
            serve_version_of(paths, argv)
            rp = run_world(path, data_034(t, base, blight=blight))
            for v in replay_problems(rp):
                c.ok("%s replay %s" % (path, v), False)
            for tb in I0_HISTORY_TABLES:
                if tb in res or rp.get(tb):
                    c.eq("%s replay table %s" % (path, tb), first_difference(res.get(tb, []), rp.get(tb, [])), None)
            print("%s: replayed in %.1fs" % (path, time.time() - t0))
        if "--i0" in argv:
            diff, drawn = i0_differences(path, base)
            c.eq("%s 14 (I0): tables that differ" % path, diff, [])
            c.eq("%s 14 (I0): streams 133 to 139 drawn" % path, drawn, 0)
        print("%s: %s; %d checks, %d failures" % (path, " ".join("%s=%s" % kv for kv in stats_of_tables(w)),
                                                 c.count, c.failures))
        bad += c.failures
    return 1 if bad else 0


def cmd_replay(argv):
    """replay DB... [--tuning NAME] [--data ROOT]: the 0.34.0 history on each world's geography; prints the stats
    and every problem of 15.2 and 18 (rows and replay)."""
    import time
    opts = ("--data", "--tuning", "--version")
    root = argv[argv.index("--data") + 1] if "--data" in argv else os.path.join(REPO, "game", "data")
    tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "vassalage-small"
    skip = {argv[i + 1] for i, a in enumerate(argv) if a in opts and i + 1 < len(argv)}
    bad = 0
    serve_version_of([a for a in argv if not a.startswith("--") and a not in skip], argv)
    base, blight = data_of_root(root)
    for path in [a for a in argv if not a.startswith("--") and a not in skip]:
        t0 = time.time()
        serve_version_of([path], argv)
        t = dict(starts(), **tuning_named(tname, root))
        res = run_world(path, data_034(t, base, blight=blight))
        w = Rows(res)
        probs = reader_problems(w) + violations(w, dict(t, _blight=blight)) + replay_problems(res)
        print("%s %s: %d events in %.1fs; %s" % (path, tname, len(res["event"]), time.time() - t0, replay_stats(res)))
        for p in probs:
            print("  problem: %s" % p)
        bad += len(probs)
    return 1 if bad else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    if "--version" in argv and argv[0] not in ("check-world", "replay"):
        i = argv.index("--version")
        if argv[i + 1] == VERSION_035:
            use_035()
        argv = argv[:i] + argv[i + 2:]
    cmd, rest = argv[0], argv[1:]
    if cmd == "units":
        return cmd_units(rest)
    if cmd == "golden-fa01a":
        text = golden_035_text()
        if rest and rest[0] == "-":
            sys.stdout.write(text)
        else:
            with open(rest[0] if rest else GOLDEN_035, "w", newline="\n") as f:
                f.write(text)
            print("wrote %s" % (rest[0] if rest else GOLDEN_035))
        return 0
    if cmd == "fixtures":
        return cmd_fixtures(rest)
    if cmd == "check-world":
        return cmd_check_world(rest)
    if cmd == "readings":
        print(READINGS)
        return 0
    if cmd == "replay":
        return cmd_replay(rest)
    if cmd == "golden":
        vals = {o: rest[rest.index(o) + 1] for o in ("--inputs", "--geo", "--data") if o in rest}
        out = [a for a in rest if not a.startswith("--") and a not in vals.values()]
        text = golden_text(vals.get("--inputs"), vals.get("--geo"), vals.get("--data"))
        if out and out[0] == "-":
            sys.stdout.write(text)
        else:
            with open(out[0] if out else GOLDEN, "w", newline="\n") as f:
                f.write(text)
            print("wrote %s" % (out[0] if out else GOLDEN))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    # one module object when run as a script (FA-01a: the flag V035 must be the one the chain's imports read)
    sys.modules.setdefault("fa_01_vassalage_reference", sys.modules["__main__"])
    sys.exit(main(sys.argv[1:]))
