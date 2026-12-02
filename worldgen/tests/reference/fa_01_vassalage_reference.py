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

What it does not hold (reading T-R14, docs/reviews/fa-01-tests-notes.md): the replay of the vassalage subsystem inside
the 0.33.0 conflict chain (p3_conflict_reference.py). Invariants 4, 6's replayed populations, 7's replayed call
conditions, 11 (the shares of 7.1 at each year) and 14 (I0) need it; the C++ property tests check 11 through the
report's `bloc_over_800_years` and 14 by building the history twice. The golden file therefore holds the reference's
formula vectors now and its world cases at integration (`golden --inputs DIR`, rows-derived lines only).

Commands (from the repository root):
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py units        formulas, tuning, checks by hand
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py fixtures     writes and checks the tuning fixtures
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py check-world DB [DB ...] [--data ROOT]
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py golden [PATH|-] [--inputs DIR]
  python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py readings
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
DEED_KINDS_V13 = ("artifact_corrupted", "artifact_cast_out", "vassal_submitted", "vassal_rebelled", "vassal_freed",
                  "vassal_absorbed")   # 117, 119, 121, 125, 126, 127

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
T-R14 (20.3) The vassalage replay inside p3_conflict_reference.py is not written (see the module docstring).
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
    return {f: (dict(zip(TEMPERS, (1000,) * 5)) if typ == "rec" else d) for f, typ, _lo, _hi, _s, d in FIELDS}


def starts():
    return {f: (dict(zip(TEMPERS, s)) if typ == "rec" else s) for f, typ, _lo, _hi, s, _d in FIELDS}


def tuning_messages(t):
    """13.2 bounds (P3-01's form: `<field> <v> outside [lo, hi]`, a record's `<field>.<key> ...`), then the two data
    checks with their exact messages."""
    out = []
    for f, typ, lo, hi, _s, _d in FIELDS:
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
    forced = dict(small)
    forced.update(rebel_permille=1000, rebel_max_permille=1000, rebel_min_years=100, rebel_force_permille=1,
                  rebel_strength_cap=4000, rebel_temper=dict(zip(TEMPERS, (1000,) * 5)),
                  rebel_overlord_temper=dict(zip(TEMPERS, (1000,) * 5)), absorb_permille=1000,
                  absorb_temper=dict(zip(TEMPERS, (1000,) * 5)), absorb_min_years=200, release_permille=0)
    return {"vassalage-small": small, "vassalage-forced": forced, "zero": defaults()}


def toml_text(name, t):
    lines = ["# FA-01 20.3 fixture `%s`: history.vassalage (13.2), every field, in the spec's order." % name,
             "# Written by worldgen/tests/reference/fa_01_vassalage_reference.py fixtures; read by the reference and by",
             "# worldgen/tests/history/fa_01_api.hpp (lines `key = int` and `key = { steady = .., ... }`)."]
    for f, typ, _lo, _hi, _s, _d in FIELDS:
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
    """The peace, war_won or truce citing wd (0 none)."""
    for e in w.of("peace", "war_won", "truce"):
        if wd in w.cause_list(e):
            return e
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
                        for wd in w.cause_list(c):
                            r125 = rebellion_of_war(w, wd) if w.key(wd) == "war_declared" else 0
                            if r125 and w.one(r125, "rebel") == v and w.one(r125, "overlord") == o:
                                ok = True
                    if h == 0 and w.key(c) == "civ_conquered" and w.one(c, "civilization") == o and \
                            w.one(c, "conqueror") == v:
                        ok = True
            elif h == 2:
                ok = w.ending(o) in cs and w.ending(o) != 0
            elif h == 3:
                ok = any(w.key(c) == "vassal_submitted" and w.one(c, "vassal") == o for c in cs)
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
                out.append(pre % e + "rule %d outside its range" % r)
        if k == "blight":
            s = w.val(e, "strength")
            if s is not None and not 1 <= s <= 3:
                out.append(pre % e + "strength %d outside its range" % s)
        if k == "figure_died" and w.val(e, "how") != 2:   # V13
            if any(w.key(c) in DEED_KINDS_V13 for c in w.cause_list(e)):
                out.append(pre % e + "figure_died cites a deed of its life")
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
                if r[5] + K * ty > w.ev[x][2]:
                    out.append("6: e%d's periods run past its year" % x)
        if t["defiance_max"] > 0:
            n = 0
            for x in w.of("vassal_refused"):
                if bond_holding(w, r[1], r[3], x) is not r or w.val(x, "counted") != 1:
                    continue
                n += 1
                cited = [z for z in w.of("settlements_ceded") if x in w.cause_list(z)]
                if cited and n % t["defiance_max"] != 0:
                    out.append("7: kind 40 e%d cites refusal e%d, count %d" % (cited[0], x, n))
                for _ in cited:
                    pass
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
            freed = [z for z in w.of("vassal_freed") if end in w.cause_list(z)]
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
    lost = sum(1 for d in ind if war_ending(w, d) and ending_winner(w, war_ending(w, d)) ==
               w.one(rebellion_of_war(w, d), "overlord"))
    ends = [e for e in w.of("peace", "war_won") if not any(w.key(c) == "war_declared" and rebellion_of_war(w, c)
                                                          for c in w.cause_list(e))]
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
        ("rebellions_won", how(0)), ("rebellions_truce", how(1)), ("rebellions_lost", lost),
        ("vassals_freed_fall", how(2)), ("vassals_freed_submission", how(3)), ("vassals_freed_weak", how(4)),
        ("vassals_released", how(5)), ("vassals_let_go", how(6)), ("vassals_absorbed", len(w.of("vassal_absorbed"))),
        ("settlements_ceded_submission", sum(1 for x in c40 if any(w.key(c) == "vassal_submitted"
                                                                    for c in w.cause_list(x)))),
        ("settlements_ceded_defiance", sum(1 for x in c40 if any(w.key(c) == "vassal_refused"
                                                                  for c in w.cause_list(x)))),
        ("wars_ended_in_submission_permille", (sub_war * 1000 // len(ends)) if ends else "-"),
        ("blights_by_strength", "%d/%d/%d" % tuple(bl)),
    ]


def span(r):
    return "%d-%s" % (r[5], "E" if r[6] is None else r[6])


def bond_line(w, r):
    v, o, e = r[1], r[3], r[7]
    line = "  c%d %s under c%d %s: %s, %s, e%d" % (v, w.name(v), o, w.name(o), span(r), HOW_121[w.val(e, "how")], e)
    tr = [x for x in w.of("vassal_tribute") if e in w.cause_list(x) and w.val(x, "forfeit") == 0]
    if tr:
        line += "; tribute %d times, %d people" % (len(tr), sum(w.val(x, "people") for x in tr))
    j = [x for x in w.of("vassal_joined_war") if e in w.cause_list(x)]
    f = [x for x in w.of("vassal_refused") if e in w.cause_list(x)]
    if j or f:
        line += "; joined %d, refused %d" % (len(j), len(f))
    rb = [x for x in w.of("vassal_rebelled") if e in w.cause_list(x)]
    if rb:
        line += "; rebelled " + ", ".join("e%d" % x for x in rb)
    be = bond_end(w, r)
    if be is not None:
        line += "; %s e%d" % be
    return line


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
    open_e = sum(1 for d in ind if not war_ending(w, d))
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
    if now:
        line += "; at the end: " + ", ".join("c%d" % z for z in now)
    out.append(line)
    if level == "full":
        for r in mine:
            be = bond_end(w, r)
            out.append("    c%d %s: %s, %s" % (r[1], w.name(r[1]), span(r), "standing" if be is None else be[0]))
    return out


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
    t = {k: v for k, v in t.items() if k in dict((x[0], 1) for x in FIELDS)}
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


GOLDEN_HEADER = """\
# FA-01 20.3: golden values of vassalage (generator 0.34.0, schema 16), written by
# worldgen/tests/reference/fa_01_vassalage_reference.py golden (the test writer's reference, never from C++ output).
# Lines: vector <name> <count> <sha256 of the lines `args -> result`, each followed by LF> (formulas of 1, 3 to 6 and 9,
# with the starting tuning of 13.2); streams <the seven names of 13.1, space separated>; then, at integration, per
# world case: case <name>; table vassal_rows <sha256>; table events_121_128 <sha256>; table events_40 <sha256>;
# stat <key> <value> (16.1). World cases (written with --inputs DIR): vassalage-small at 512 on seeds 0 to 9,
# vassalage-forced at 512 on seed 0, zero at 512 on seed 0, shipped seed 42 at 1024. PENDING lines are placeholders
# for the validation specialist.
"""


def golden_text(inputs=None):
    o = [GOLDEN_HEADER.rstrip("\n")]
    for name, lines in vectors().items():
        o.append("vector %s %d %s" % (name, len(lines), hashlib.sha256("".join(x + "\n" for x in lines).encode())
                                      .hexdigest()))
    o.append("streams " + " ".join(STREAMS))
    cases = [("vassalage-small-%d-512" % s, "vassalage-small-%d-512.db" % s) for s in range(10)] + \
        [("vassalage-forced-0-512", "vassalage-forced-0-512.db"), ("zero-0-512", "zero-0-512.db"),
         ("shipped-42-1024", "shipped-42-1024.db")]
    for name, fn in cases:
        p = os.path.join(inputs, fn) if inputs else None
        if p and os.path.exists(p):
            o += world_case_lines(name, rows_of_db(p))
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


def check_rows(c):
    """15.2 and 18 on hand-made rows."""
    kinds = [(i, "k%d" % i) for i in range(1, 121)]
    named = {20: "claim", 21: "war_declared", 27: "peace", 28: "truce", 30: "civ_conquered", 34: "war_won",
             40: "settlements_ceded", 80: "figure_died"}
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


def cmd_units(argv):
    c = Checker()
    check_units(c)
    check_rows(c)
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


def cmd_check_world(argv):
    root = argv[argv.index("--data") + 1] if "--data" in argv else os.path.join(REPO, "game", "data")
    paths = [a for a in argv if not a.startswith("--") and a != root]
    t = tuning_of_root(root) or starts()
    t = dict(starts(), **t)
    bad = 0
    for path in paths:
        res = rows_of_db(path)
        c = Checker()
        c.eq("%s schema_version" % path, res["meta"].get("schema_version"), str(SCHEMA))
        w = Rows(res)
        for v in reader_problems(w) + violations(w, t):
            c.ok("%s %s" % (path, v), False)
        print("%s: %s; %d checks, %d failures" % (path, " ".join("%s=%s" % kv for kv in stats_of_tables(w)),
                                                 c.count, c.failures))
        bad += c.failures
    return 1 if bad else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd, rest = argv[0], argv[1:]
    if cmd == "units":
        return cmd_units(rest)
    if cmd == "fixtures":
        return cmd_fixtures(rest)
    if cmd == "check-world":
        return cmd_check_world(rest)
    if cmd == "readings":
        print(READINGS)
        return 0
    if cmd == "golden":
        inputs = rest[rest.index("--inputs") + 1] if "--inputs" in rest else None
        out = [a for a in rest if not a.startswith("--") and a != inputs]
        text = golden_text(inputs)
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
    sys.exit(main(sys.argv[1:]))
