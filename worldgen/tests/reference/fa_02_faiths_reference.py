#!/usr/bin/env python3
"""Reference of FA-02 "Faiths" (docs/specs/fa-02-faiths.md r2, generator 0.36.0, schema 17, history report format v17),
written by the test writer from the spec alone, without the engineer's branch.

What it holds (section numbers of the spec in the comments):
  - the arithmetic of the rules: the factor chain (1), the spread chance and the link list (4), the adoption and the
    faith change chances and the change's eligibility (5.1, 5.2), the order of the towns a following goes under in (6),
    the uncovering chance (7.2), the tellings (11.1);
  - the tuning of 10.2 (bounds, record shape, shipped values, code defaults, the check `pantheon_hidden`) and the fixture
    tunings `faiths-small`, `faiths-forced` and `zero` (worldgen/tests/data/faiths/, written by `fixtures`);
  - the catalogue rows of kinds 129 to 131 (11.1), their templates and salience and the summary flags (11.2), the cause
    words (11.2, 8) and the artifacts occasion row 15 (8);
  - on the rows of a world file (or a fixture's rows): the reader checks F1 to F8 of 12.2 (exact messages), the
    invariants of 15 that rows can show (1, 2, 3, 4's row parts, 5, 6, 7, 8 (F8), 9), the stats of 13.1 item 8, the
    [faiths] block (13.1 item 2), the realm `faith:` line (item 3) and the timeline reads of 13.2;
  - the replay (class FaithPantheon, 2 to 8): P5-08's Pantheon (p5_08_pantheon_reference) with the FA-02 rules, inside
    the 0.35.0 chain of fa_01_vassalage_reference.use_035(), served at 0.36.0 by use_036() (p5_08's Pantheon class is
    replaced by FaithPantheon for the run; p5_06_figures_reference names a ruler from a faith_changed, P5-06 6.4 rule 3;
    the catalogue gains kinds 129 to 131; the data gain the 10.2 fields, the report rows and occasion row 15). The
    world cases of the golden file are computed by it on stored geographies (`golden --geo DIR`), and `check-world
    --replay` compares a world file's history to it table by table (invariants 3 to 6 "replayed").

Commands (from the repository root):
  python3 -B worldgen/tests/reference/fa_02_faiths_reference.py units          formulas, tuning, rows checks by hand
  python3 -B worldgen/tests/reference/fa_02_faiths_reference.py fixtures       writes and checks the tuning fixtures
  python3 -B worldgen/tests/reference/fa_02_faiths_reference.py check-world DB [DB ...] [--tuning NAME] [--data ROOT]
                         [--replay] [--i0]   rows (F1 to F8, 15); --replay: the file's history equals the replay's
                         at the world's param.divine_activity (read from its meta); --i0: invariant 10 on the world's
                         geography. NAME defaults to shipped (FA-05 16.3 item 35: a world generated with game/data);
                         a fixture world names its tuning (`--tuning faiths-small`)
  python3 -B worldgen/tests/reference/fa_02_faiths_reference.py replay DB [DB ...] [--tuning NAME] [--data ROOT]
  python3 -B worldgen/tests/reference/fa_02_faiths_reference.py golden [PATH|-] [--geo DIR] [--inputs DIR]
                         [--data ROOT]   --geo: world cases by replay on DIR/geo-<seed>-<size>.db
  python3 -B worldgen/tests/reference/fa_02_faiths_reference.py readings
"""

import copy
import hashlib
import os
import sqlite3
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import fa_01_vassalage_reference as fa  # noqa: E402
import p3_engine_reference as pe  # noqa: E402
import p3_names_reference as pnr  # noqa: E402
import p3_peoples_reference as pp  # noqa: E402
import p5_08_pantheon_reference as p508  # noqa: E402

VERSION = "0.36.0"
SCHEMA = 17
HEADER = "# worldgen history v17"
STREAMS = ("hist.pantheon.go_under", "hist.pantheon.convert", "hist.pantheon.uncover")   # 10.1: 140 to 142
STREAM_COUNT = 142
KIND_COUNT = 131
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "fa-02-faiths.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "faiths")
GOD, CIV, SETTLEMENT, FACTION, SITE = 2, 3, 4, 7, 9
TEMPLE, SANCTUM = 6, 7
PRESENT, HIDDEN, ENDED = 1, 2, 3
TEMPERS = ("steady", "warlike", "peaceable", "grasping", "just")
CHAIN_BOUND = 1000000
SUMMARY_FAITHS_MAX = 6          # 3: SUMMARY_CULTS_MAX renamed
SPREAD_PARTS_MAX = 4            # 13.1 item 2: at summary at most 4 spread targets, then ` and <j> more`
CULT_SPREAD_035, CULT_SPREAD_036 = 6, 20   # 4: the changed shipped value

# 11.1: kinds 129 to 131 (caused 1; region 1, settlement 1): id, key, roles (role, type, min, max), values (key, lo, hi)
KINDS = (
    (129, "cult_hidden", (("faction", FACTION, 1, 1), ("god", GOD, 1, 1), ("civilization", CIV, 1, 1),
                          ("settlement", SETTLEMENT, 1, 1)), (("telling", 0, 2),)),
    (130, "faith_changed", (("civilization", CIV, 1, 1), ("faction", FACTION, 1, 1), ("god", GOD, 1, 1),
                            ("former", FACTION, 1, 1), ("former_god", GOD, 1, 1), ("site", SITE, 0, 1)),
     (("overlord", 0, 1), ("telling", 0, 2))),
    (131, "cult_uncovered", (("faction", FACTION, 1, 1), ("god", GOD, 1, 1), ("civilization", CIV, 1, 1),
                             ("settlement", SETTLEMENT, 1, 1), ("site", SITE, 0, 1)),
     (("telling", 0, 2), ("refuge", 0, 2))),   # r2: site 0-1 and the value refuge
)
KEY = {k[0]: k[1] for k in KINDS}
K = {k[1]: k[0] for k in KINDS}
# 11.2: salience, summary flag and template (data; the words are taste, the structure is not)
SALIENCE = {106: 25, 129: 20, 130: 50, 131: 40}
SUMMARY = {106: True, 129: False, 130: True, 131: True}
TEMPLATES = {
    106: "{faction} spread from {from} into {civilization}{@causes:trade_opened=the roads of trade,alliance_formed=the "
         "bonds of alliance,vassal_submitted=the bonds of fealty| along |}.",
    129: "{telling?Driven from the temples of|Put down by|Outlawed by} {civilization}, the faithful of {faction} "
         "{telling?went into hiding in|kept their rites in secret in|gathered in hidden rooms of} {settlement}.",
    130: "{civilization}{civilization:under} {telling?turned from|forsook|put aside} {former} and took {faction} as the "
         "faith of the realm{overlord?, as its overlord had|}.",
    131: "{civilization}{civilization:under} {telling?uncovered|rooted out|broke} the hidden faithful of {faction} in "
         "{settlement} and drove them out{refuge?; they scattered into the wild|; they fled into the wild and made a "
         "hidden camp there|; they fled to their brethren hidden in the wild}.",   # r2
}
ACT_CAUSE_WORD = "faith_changed=a faith forsaken"      # 11.2: P5-08 8.2's list (kinds 100 to 104)
ACT_CAUSE_WORD_131 = "cult_uncovered=its faithful driven out"   # 11.2 (r2)
MADE_CAUSE_WORD = "faith_changed=a faith embraced"     # 8: artifact_made's occasion words
OCCASION_15 = dict(kind="faith_changed", role="civilization", chance_permille=500, bearer="site",
                   classes=dict(arms=0, armour=0, regalia=0, relic=1000, staff=0), god_camp="evil")   # 8 item 3

# 10.2: the fields appended to history.pantheon after cult_return_years, in this order:
# (name, type, lo, hi, shipped, code default); a record's shipped and default are 5-tuples in TEMPERS' order
FIELDS = (
    ("spread_step_max", "int", 1, 16, 2, 1),
    ("vassal_faith", "int", 0, 1, 1, 0),
    ("overlord_faith_permille", "int", 0, 4000, 2000, 1000),
    ("convert_permille", "int", 0, 1000, 8, 0),
    ("convert_regard", "int", 0, 100000, 100, 0),
    ("convert_margin", "int", 0, 100000, 50, 0),
    ("convert_min_years", "int", 0, 10000, 200, 0),
    ("temper_convert_permille", "rec", 0, 4000, (600, 1000, 1000, 1300, 800), (1000, 1000, 1000, 1000, 1000)),
    ("forsake_points", "int", 0, 100000, 80, 0),
    ("hidden_permille", "int", 0, 1000, 500, 0),
    ("hidden_towns_max", "int", 0, 8, 2, 0),
    ("uncover_permille", "int", 0, 1000, 3, 0),
    ("uncover_min_years", "int", 1, 10000, 50, 50),
)
FIELD_NAMES = tuple(f[0] for f in FIELDS)
STATS_KEYS = ("faiths_changed", "faiths_changed_overlord", "faiths_adopted_overlord", "spreads_by_vassal_link",
              "spreads_max_per_faith", "cults_gone_under", "suppressions_gone_under", "cults_uncovered",
              "hidden_presences_at_end", "religions_at_end", "realms_with_faith_at_end", "uncovered_refuges",
              "uncovered_joined", "uncovered_scattered", "refuges_at_end")   # 13.1 item 8, in order (r2: the last four)
REFUGE_SCATTERED, REFUGE_NEW, REFUGE_JOINED = 0, 1, 2   # 11.1 (r2): 131's value refuge
WORDS = ("", "religion", "cult", "hidden cult", "ended")   # 13.2 following_word codes 0 to 4

READINGS = """\
Readings of FA-02 r1 taken by the test writer (also in docs/reviews/fa-02-tests-notes.md):
F-T1 (1, 5.1, 6.9) tau = -1 (no reign) uses `steady` for the new factors (temper_convert_permille in 5.2, the
     uncovering's temper_suppress_permille in 7.2); the adoption and the suppression keep P5-08's as-built factor 1000
     for tau = -1 (they are "unchanged"; equal on the shipped data, whose steady entries are 1000).
F-T2 (5) "at most one of 5.1, 5.2 and 6 succeeds" is read as 5.1, 5.2 and 5.3 (the suppression): a pair whose change
     was eligible but not drawn may still be put down in the same pass when it is hostile.
F-T3 (5.2 item 5) The regard adds are made literally, also an add of 0 points (forsake_points 0), which enters the
     contribution list as P5-08 6.2's add does.
F-T4 (5.2; integration, aligned with the engineer's F-I1) A faith_changed becomes the latest cult event of both the new
     faith and the former faith in the realm (P5-08 6.9 item 3's "latest"), so a later suppression of the former faith
     cites the 130 (lead to rule: L-F1).
F-T5 (7.1) "The first that applies": when rule 1 applies with an event older than the row, the row waits; rule 2 is not
     tried in that step (as P5-08 6.10's temples).
F-T6 (7.2, 5.2) convert_permille 0 and uncover_permille 0 draw nothing (keyed draws: no effect on any other draw).
F-T7 (12.2) The reader runs the relation checks F1, F2, F5, F6 over the relation rows in key order (each row through the
     four in turn), then the event checks F3, F4, F7, F8 over the events in id order; the first failure is the error.
F-T8 (12.2 F8) "As P5-11's text": a 117 by faith exposure that does not cite the event opening the realm's faith in
     force gives P5-11's cause message `artifact_corrupted: ar<a> does not cite its holding and making`.
F-T9 (13.1 item 8) faiths_adopted_overlord reads the overlord and its faith in force at the 107's year (rows with
     since <= Y < until; lead ruling, P6-02 tests round three: the spec's "at its year" stands; before it, by event ids).
F-T10 (17.3) faiths-forced is faiths-small with the three new chances at 1000 (convert_permille, hidden_permille,
     uncover_permille), convert_regard and convert_margin 0, convert_min_years 1 and uncover_min_years 1, suppress_permille
     600: the world has no script; "scripted" is read as certain once eligible.
F-T11 (12.2, P5-08 9) A temple opened by a faith_changed (5.2 item 4) has origin_event 130, which P5-08 9's site check
     ("a kind 6's origin_event a cult_founded or cult_adopted naming it") refuses unless it is amended too; the
     reference's checks accept 105, 107 and 130.
F-T12 (13.1 item 2) "realms with a faith at E", "religion of" and the hidden lists read the rows open at E (until NULL).
F-T14 (12.2 F5, 15 item 7) A row closed by the following's ending event may carry an `until` one step after the
     faction's ended_year: the engine dates a relation row at the bookkeeping of the step that closes it, and a realm
     ended after the pantheon's run (T5, T6) is read by the next step's log (P5-08 6.10). F5 is read as "open at E,
     or closed after ended_year by another event than the faction's ending event".
F-T15 (15 item 1, 2.1) A spread into the town's owner (2.1 step 7) comes after the hidden endings (step 4), so the row
     closes at the next step with the spread as its event (7.1 rule 2) and is in force, with the open cult_in, from
     the spread's year to that step. Invariant 1 is read as allowing exactly that overlap (the row's until_event is the
     cult_in row's since_event and the overlap starts at its since).
F-T16 (15 items 3, 4, 6) "Its settlement belonged to e's civilization" is read on rows as: the civilization held it
     in the event's year (the census's owner at that year or just before it), since a town may change hands or fall
     later in the same year, after the pantheon's run.
F-T13 (15 item 5) The link of a 106 is in force at the event by event ids; a vassal link is a `vassal` row of the pair in
     either direction.
"""


def chain(base, factors, cap):
    """1: p = base; p = min(10^6, p x f div 1000) for each factor; then min(p, cap)."""
    p = base
    for f in factors:
        p = min(CHAIN_BOUND, p * f // 1000)
    return min(p, cap)


def quiet_p(p, L):
    """Q4: min(1000, p x L)."""
    return min(1000, p * L)


def trec(rec, tau):
    """A temper record indexed by tau; tau = -1 uses steady (1)."""
    return rec[TEMPERS[tau]] if 0 <= tau <= 4 else rec["steady"]


def spread_p(spread, affinity, L=None):
    """4: T4 cult_spread_permille x affinity div 1000; Q4 min(1000, that x L)."""
    p = spread * affinity // 1000
    return p if L is None else quiet_p(p, L)


def adopt_p(t, tau_factor, lean, L=None):
    """5.1: adopt_permille; factors temper (P5-08's), then overlord_faith_permille when leaning; cap 1000; Q4."""
    fs = [tau_factor] + ([t["overlord_faith_permille"]] if lean else [])
    p = chain(t["adopt_permille"], fs, 1000)
    return p if L is None else quiet_p(p, L)


def convert_p(t, tau, lean, L=None):
    """5.2: convert_permille; factors temper_convert_permille[tau], then overlord_faith_permille; cap 1000; Q4."""
    fs = [trec(t["temper_convert_permille"], tau)] + ([t["overlord_faith_permille"]] if lean else [])
    p = chain(t["convert_permille"], fs, 1000)
    return p if L is None else quiet_p(p, L)


def uncover_p(t, tau, L=None):
    """7.2: uncover_permille; factor temper_suppress_permille[tau]; cap 1000; Q4."""
    p = chain(t["uncover_permille"], [trec(t["temper_suppress_permille"], tau)], 1000)
    return p if L is None else quiet_p(p, L)


def convert_eligible(t, F, k, moved, Y, faith_since, capital_ok, Rk, Rg2):
    """5.2 conditions 1 to 4; returns the number of the first that fails (0: eligible)."""
    if not (F != 0 and F != k and not moved):
        return 1
    if Y - faith_since < t["convert_min_years"]:
        return 2
    if not capital_ok:
        return 3
    if not (Rk >= t["convert_regard"] and Rk >= Rg2 + t["convert_margin"]):
        return 4
    return 0


def link_list(partners, overlord, vassals, bond_event, vassal_faith):
    """4: Lambda(a) by ascending civilization: the partners (with their events) and, with vassal_faith 1, the overlord
    and the vassals not already listed, each with the bond's vassal_submitted. partners: [(c, event)] (the alliance's
    event when both); bond_event(v): the bond of vassal v."""
    d = dict(partners)
    if vassal_faith == 1:
        if overlord and overlord not in d:
            d[overlord] = bond_event(None)
        for v in vassals:
            if v not in d:
                d[v] = bond_event(v)
    return sorted(d.items())


def town_order(towns, temple_towns):
    """6: the temple towns first (in the order given: ascending temple site id), then the rest by (population
    descending, id ascending). towns: [(id, population)] of the candidates."""
    ids = {u for u, _p in towns}
    first, seen = [], set()
    for u in temple_towns:
        if u in ids and u not in seen:
            first.append(u)
            seen.add(u)
    rest = sorted(((u, p) for u, p in towns if u not in seen), key=lambda x: (-x[1], x[0]))
    return first + [u for u, _p in rest]


def telling_hidden(k, u):
    return (k + u) % 3


def telling_changed(c, k):
    return (c + k) % 3


def telling_uncovered(u, o):
    return (u + o) % 3


def chance_pm(u, p):
    return pp.chance_pm(u, p)


# ---------------------------------------------------------------------------
# Tuning (10.2) and the fixtures
# ---------------------------------------------------------------------------

def _val(typ, v):
    return dict(zip(TEMPERS, v)) if typ == "rec" else v


def defaults():
    """10.2's code defaults."""
    return {f: _val(typ, d) for f, typ, _lo, _hi, _s, d in FIELDS}


def shipped():
    """10.2's shipped values (to calibrate) and cult_spread_permille 20 (4)."""
    t = {f: _val(typ, s) for f, typ, _lo, _hi, s, _d in FIELDS}
    t["cult_spread_permille"] = CULT_SPREAD_036
    return t


def tuning_messages(t):
    """10.2 bounds (P3-01's form, `<field> <v> outside [lo, hi]`, a record's `<field>.<key> ...`), then the data check
    pantheon_hidden. An absent field is its code default (optional fields)."""
    out = []
    for f, typ, lo, hi, _s, d in FIELDS:
        v = t.get(f, _val(typ, d))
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
    return data_check_messages(dict(defaults(), **t))


def data_check_messages(t):
    """10.2: pantheon_hidden."""
    if t["hidden_permille"] > 0 and t["hidden_towns_max"] == 0:
        return ["hidden_permille %d needs hidden_towns_max above 0" % t["hidden_permille"]]
    return []


FAITHS_SMALL_EDITS = dict(spread_step_max=3, convert_permille=300, convert_min_years=20, convert_regard=30,
                          convert_margin=0, hidden_permille=1000, uncover_permille=200, uncover_min_years=10)   # 10.2
FAITHS_FORCED_EDITS = dict(convert_permille=1000, convert_regard=0, convert_margin=0, convert_min_years=1,
                           hidden_permille=1000, uncover_permille=1000, uncover_min_years=1,
                           suppress_permille=600)   # reading F-T10
FIXTURE_BASE = {"faiths-small": "pantheon-small", "faiths-forced": "pantheon-small", "zero": "shipped"}


def fixture_tunings():
    """The fixture files' history.pantheon fields (applied over their base: pantheon-small or the shipped data)."""
    sm = shipped()
    del sm["cult_spread_permille"]   # pantheon-small's 300 stays
    sm.update(FAITHS_SMALL_EDITS)
    forced = dict(sm, **FAITHS_FORCED_EDITS)
    zero = defaults()
    zero["cult_spread_permille"] = CULT_SPREAD_035
    return {"faiths-small": sm, "faiths-forced": forced, "zero": zero}


def toml_text(name, t):
    base = FIXTURE_BASE[name]
    head = {"faiths-small": "pantheon-small (P5-08 4.1) with 10.2's shipped values and the edits of 10.2's "
                            "`faiths-small`, so that each new path occurs in a 512 world",
            "faiths-forced": "faiths-small with the new chances certain once eligible (reading F-T10)",
            "zero": "the shipped data with every new field at its code default and cult_spread_permille 6 (I0, 15 "
                    "item 10)"}[name]
    lines = ["# FA-02 17.3 fixture `%s`: history.pantheon edits over %s." % (name, base),
             "# %s." % head,
             "# Written by worldgen/tests/reference/fa_02_faiths_reference.py fixtures; read by the reference and by",
             "# worldgen/tests/history/fa_02_api.hpp (lines `key = int` and `key = { steady = .., ... }`)."]
    for f in sorted(t, key=lambda f: (f not in ("cult_spread_permille", "suppress_permille"),
                                      FIELD_NAMES.index(f) if f in FIELD_NAMES else -1, f)):
        v = t[f]
        if isinstance(v, dict):
            lines.append("%s = { %s }" % (f, ", ".join("%s = %d" % (k, v[k]) for k in TEMPERS)))
        else:
            lines.append("%s = %d" % (f, v))
    return "\n".join(lines) + "\n"


def read_fixture(path):
    return fa.read_fixture(path)


# ---------------------------------------------------------------------------
# Catalogue and data at 0.36.0 (on the 0.35.0 chain)
# ---------------------------------------------------------------------------

def compiled_036():
    """The 0.35.0 catalogue (pe.COMPILED_034; FA-01a appended no value) with kinds 129 to 131."""
    out = list(pe.COMPILED_034)
    for kid, key, roles, values in KINDS:
        k = pe.kind_def(kid, key, 1, 1, 1, roles, tuple(v[0] for v in values))
        k["salience"] = SALIENCE[kid]
        out.append(k)
    assert [k["id"] for k in out] == list(range(1, KIND_COUNT + 1))
    return tuple(out)


def _add_cause_word(template, first_word_key, word):
    """Appends `word` to the first {@causes:...} list of template that holds `first_word_key=`."""
    i = template.find("{@causes:")
    while i >= 0:
        j = template.find("|", i)
        if first_word_key + "=" in template[i:j]:
            if word.split("=")[0] + "=" in template[i:j]:
                return template
            return template[:j] + "," + word + template[j:]
        i = template.find("{@causes:", i + 1)
    return template


def report_rows_036(rows):
    """history.report at 0.36.0: 106's template, the rows of 129 to 131, the acts' and artifact_made's cause words."""
    out = []
    have = set()
    for k, sl, tp in rows:
        have.add(k)
        if k == "cult_spread":
            tp = TEMPLATES[106]
        elif k in ("divine_bless", "divine_curse", "divine_champion", "divine_monster", "divine_mark"):
            tp = _add_cause_word(_add_cause_word(tp, "sacked", ACT_CAUSE_WORD), "sacked", ACT_CAUSE_WORD_131)
        elif k == "artifact_made":
            tp = _add_cause_word(tp, "war_declared", MADE_CAUSE_WORD)
        out.append((k, sl, tp))
    for kid in (129, 130, 131):
        if KEY[kid] not in have:
            out.append((KEY[kid], SALIENCE[kid], TEMPLATES[kid]))
    return out


_STRIPPED = {}


def is_036_root(root):
    p = os.path.join(root, "history", "pantheon.toml")
    if not os.path.exists(p):
        return False
    with open(p, "rb") as f:
        d = tomllib.load(f)
    t = d.get("history", d).get("pantheon", d)
    return any(n in t for n in FIELD_NAMES)


def root_pantheon_036(root):
    """The 10.2 fields and cult_spread_permille of a 0.36.0 root's pantheon.toml (None for an older root)."""
    if not is_036_root(root):
        return None
    with open(os.path.join(root, "history", "pantheon.toml"), "rb") as f:
        d = tomllib.load(f)
    t = d.get("history", d).get("pantheon", d)
    out = {n: t[n] for n in FIELD_NAMES if n in t}
    out["cult_spread_permille"] = t["cult_spread_permille"]
    return out


def stripped_root(root):
    """A 0.36.0 root without the 0.36.0 items (the 10.2 fields, occasion row 15, the report rows of 129 to 131), which
    the 0.35.0 data reader refuses, in the system temp directory (cached per root); an older root is returned as is."""
    import atexit
    import re
    import shutil
    import tempfile
    if not is_036_root(root):
        return root
    key = os.path.abspath(root)
    if key not in _STRIPPED:
        tmp = tempfile.mkdtemp(prefix="fa02-root-")
        atexit.register(shutil.rmtree, tmp, True)
        shutil.copytree(root, tmp, dirs_exist_ok=True)
        pats = (("pantheon.toml", r"^\s*(%s)\s*=" % "|".join(FIELD_NAMES)),
                ("report.toml", r'kind\s*=\s*"(%s)"' % "|".join(KEY[k] for k in sorted(KEY))),
                ("artifacts.toml", r'kind\s*=\s*"faith_changed"'))
        for fn, pat in pats:
            fp = os.path.join(tmp, "history", fn)
            with open(fp, encoding="utf-8") as f:
                lines = f.read().split("\n")
            with open(fp, "w", encoding="utf-8", newline="\n") as f:
                f.write("\n".join(x for x in lines if not re.search(pat, x)))
        _STRIPPED[key] = tmp
    return _STRIPPED[key]


def data_of_root(root=None):
    """(base data at 0.35.0, blight fields, the root's 0.36.0 pantheon values or None) of a data root."""
    root = root or os.path.join(REPO, "game", "data")
    base, blight = fa.data_of_root(stripped_root(root))
    return base, blight, root_pantheon_036(root)


def tuning_named(name, root_values=None):
    """history.pantheon's 0.36.0 values of a fixture or `shipped` (the root's values when it has them, else 10.2's)."""
    if name == "shipped":
        return dict(shipped(), **(root_values or {}))
    p = os.path.join(DATA_DIR, name + ".toml")
    t = read_fixture(p) if os.path.exists(p) else fixture_tunings()[name]
    full = dict(shipped(), **(root_values or {}))
    full.pop("cult_spread_permille")
    return dict(full, **t) if name != "zero" else dict(t)


def data_036(name, base, blight, root_values=None, vassal_root=None):
    """The data of a run at 0.36.0: base (shipped 0.35.0), pantheon-small for the faiths fixtures, the shipped vassalage,
    the pantheon fields of `name`, the report rows of 11.2 and occasion row 15."""
    if FIXTURE_BASE.get(name, "shipped") == "pantheon-small":
        d = p508.pantheon_small_data(base)
    else:
        d = base
    vt = fa.tuning_named("shipped", vassal_root or os.path.join(REPO, "game", "data"))
    d = fa.data_034(dict(fa.starts(), **vt), d, blight=blight)
    d.pantheon = dict(copy.deepcopy(d.pantheon), **copy.deepcopy(tuning_named(name, root_values)))
    d.report = report_rows_036(d.report)
    if getattr(d, "artifacts", None) is not None:
        d.artifacts = copy.deepcopy(d.artifacts)
        if not any(o["kind"] == "faith_changed" for o in d.artifacts["occasions"]):
            d.artifacts["occasions"] = list(d.artifacts["occasions"]) + [copy.deepcopy(OCCASION_15)]
    return d


# ---------------------------------------------------------------------------
# The replay: P5-08's Pantheon with the FA-02 rules (2 to 8)
# ---------------------------------------------------------------------------

_ORIG_PANTHEON = p508.Pantheon
ON = False


class FaithPantheon(_ORIG_PANTHEON):
    """PantheonSubsystem at 0.36.0 (2.1's run order, 4 to 7)."""

    def __init__(self, w, dat, inp):
        super().__init__(w, dat, inp)
        self.t = dict(defaults(), **self.t)
        for s in STREAMS:
            w.keys[s] = p508.cr.stream_key(inp.seed, s)
        self.hidden = {}          # 2.3 hidden_: (k, u) -> its cult_hidden
        self.refuges = {}         # 2.3 refuges_ (r2): site -> faction, the open refuges
        self.moved = set()        # 2.3 faith_moved_
        self.flog = []            # (year, what, ...): the FA-02 decisions (not state)
        self.draws = {s: 0 for s in STREAMS}

    # --- views
    def vv(self):
        return getattr(self.w, "vassalage", None)

    def overlord(self, c):
        v = self.vv()
        return v.overlord(c) if v is not None else 0

    def R(self, g, c):
        pr = self.pairs.get((g, c))
        return pr["R"] if pr else 0

    def tau(self, c):
        fv = self.w.figures
        return fv.temper(c) if fv is not None else -1

    def hostile(self, k, c):
        g = self.cults[k - 1]["god"]
        fg = self.faith_god(c)
        return p508.opposed(self.gods[g]["camp"], self.civ_camp(c)) or (
            fg != 0 and p508.opposed(self.gods[fg]["camp"], self.gods[g]["camp"]))

    def fdraw(self, s, a, b, k):
        self.draws[s] += 1
        return self.D(s, a, b, k)

    def links(self, a):
        """4: Lambda(a)."""
        al = self.w.alliances
        partners = al.partners(a) if al is not None else []
        v = self.vv()
        if v is None:
            return link_list(partners, 0, [], lambda x: 0, 0)
        return link_list(partners, v.overlord(a), v.vassals(a),
                         lambda x: v.bond_event(a if x is None else x), self.t["vassal_faith"])

    # --- 2.1 the run
    def step(self, quiet):
        self.moved = set()
        for c in sorted(self.ended_seen):
            for key in [key for key in self.pairs if key[1] == c]:
                del self.pairs[key]
        self.ended_seen = set()
        self.realm_ends = []
        self.read_log()
        self.endings()
        self.hidden_endings()
        self.fade()
        if quiet:
            self.flare()
        self.foundings(quiet)
        self.spread(quiet)
        self.faith_and_suppression(quiet)
        self.uncoverings(quiet)

    def t6(self):
        w = self.w
        last = w.year == w.figures.E - 1
        super().t6()
        if last:
            self.hidden_endings()

    # --- 7.1 the following's end closes its rows
    def close_hidden_of(self, k, e):
        for key in sorted(x for x in self.hidden if x[0] == k):
            self.w.close_rel((FACTION, key[0], SETTLEMENT, key[1], "hidden_in"), e)
            del self.hidden[key]
            self.flog.append((self.w.year, "hidden end", key[0], key[1], e, "following"))
        for s in sorted(x for x, kk in self.refuges.items() if kk == k):   # 7.1 (r2): then its refuges
            self.w.monsters.end_site(s, e, p508.END_ABANDONED, year=self.w.events[e - 1]["year"])
            del self.refuges[s]
            self.flog.append((self.w.year, "refuge end", k, s, e))

    def endings(self):
        """P5-08 6.10 with 7.1: a following that ends with its last realm closes its hidden rows before its temples."""
        w = self.w
        for c, e in self.realm_ends:
            keys = sorted((key for key in w.relations if key[4] in ("cult_in", "faith_of") and key[2] == CIV and
                           key[3] == c), key=p508._pcr().key_order)
            touched = sorted({key[1] for key in keys if key[4] == "cult_in"})
            for key in keys:
                w.close_rel(key, e)
            for k in touched:
                cult = self.cults[k - 1]
                if cult["status"] == PRESENT and not self.cult_in_keys(k):
                    cult["status"], cult["ending"] = ENDED, p508.ENDING_FELL
                    cult["ended"], cult["ending_event"] = w.events[e - 1]["year"], e
                    self.close_hidden_of(k, e)
                    self.end_temples(k, e, p508.END_ABANDONED)
                    self.live_cult[cult["god"]] = 0
                    self.log.append((w.year, "cult fell", k, e))
        for s in sorted(self.sites(), key=lambda s: s["id"]):
            if s["kind"] != TEMPLE or s["ending"] != 0:
                continue
            ev = self.temple_loss_event(s)
            if not ev or ev < s["origin_event"]:
                continue
            w.monsters.end_site(s["id"], ev, p508.END_LOST, year=w.events[ev - 1]["year"])

    def hidden_endings(self):
        """7.1 rules 1 and 2 (reading F-T5)."""
        w = self.w
        for key in sorted(self.hidden):
            if key not in self.hidden:
                continue
            k, u = key
            e0 = self.hidden[key]
            st = w.stl(u)
            if not w.standing(st):
                ev, why = st["ruin_event"], "ruin"
            else:
                o = st["owner_civ"]
                if o and self.open_rel("cult_in", k, o):
                    ev, why = max(st["owner_event"], w.relations[(FACTION, k, CIV, o, "cult_in")]), "open"
                else:
                    ev, why = 0, ""
            if not ev or ev < e0:
                continue
            w.close_rel((FACTION, k, SETTLEMENT, u, "hidden_in"), ev)
            del self.hidden[key]
            self.flog.append((w.year, "hidden end", k, u, ev, why))

    # --- 4 spread
    def spread(self, quiet):
        w, t = self.w, self.t
        if w.alliances is None:
            return
        for cult in list(self.cults):
            k = cult["id"]
            if cult["status"] != PRESENT or cult["serial"] == w.serial:
                continue
            g = cult["god"]
            S = {key[3] for key in self.cult_in_keys(k)}   # the snapshot S_k
            n = 0
            for a in w.avc():
                if n >= t["spread_step_max"]:
                    break
                if self.open_rel("cult_in", k, a):
                    continue
                link = next(((c, ev0) for c, ev0 in self.links(a) if c in S), None)
                if link is None:
                    continue
                if self.return_barred(k, a):
                    self.returns_barred += 1
                    continue
                if quiet and w.quiet_events_left(a) <= 0:
                    continue
                p = spread_p(t["cult_spread_permille"], self.affinity(g, a), w.years if quiet else None)
                if not chance_pm(self.D("hist.pantheon.cult_spread", k, a, 0), p):
                    continue
                causes = tuple(sorted({cult["event"]} | ({link[1]} if link[1] else set())))
                e = w.append("cult_spread", region=self.capital_region(a),
                             participants=(("faction", FACTION, k), ("god", GOD, g), ("civilization", CIV, a),
                                           ("from", CIV, link[0])), causes=causes)
                w.open_rel((FACTION, k, CIV, a, "cult_in"), e)
                self.last_kc[(k, a)] = e
                self.log.append((w.year, "spread", k, a, link[0], link[1], e))
                self.flog.append((w.year, "spread", k, a, link[0], link[1], e, tuple(sorted(S))))
                n += 1

    # --- 5 faith, change, suppression
    def faith_and_suppression(self, quiet):
        w, t = self.w, self.t
        L = w.years if quiet else None
        vf = t["vassal_faith"] == 1 and self.vv() is not None
        for key in self.cult_in_keys():
            k, c = key[1], key[3]
            if key not in w.relations:
                continue
            cult = self.cults[k - 1]
            if cult["serial"] == w.serial or not self.alive_visible(c) or cult["status"] != PRESENT:
                continue
            g = cult["god"]
            if quiet and w.quiet_events_left(c) <= 0:
                continue
            R = self.R(g, c)
            cap = w.civ(c)["capital"]
            tt = self.standing_capital(c) if cap else None
            ov = self.overlord(c) if vf else 0
            lean = vf and ov != 0 and self.faith_of(ov) == k
            F = self.faith_of(c)
            # 5.1 adoption
            if not F and c not in self.moved and cap and (R >= t["adopt_regard"] or cult["civ"] == c or lean):
                p = adopt_p(t, self.temper_factor(t["temper_adopt_permille"], c), lean, L)
                if chance_pm(self.D("hist.pantheon.adopt", k, c, 0), p):
                    self.adopt(k, c, g, cult, tt or w.stl(cap))
                    self.moved.add(c)
                    if lean:
                        self.flog.append((w.year, "adopt lean", k, c, ov))
                    continue
            # 5.2 faith change
            if F and F != k and c not in self.moved and t["convert_permille"] > 0:
                g2 = self.cults[F - 1]["god"]
                fe = w.relations[(FACTION, F, CIV, c, "faith_of")]
                why = convert_eligible(t, F, k, False, w.year, w.events[fe - 1]["year"], tt is not None, R,
                                       self.R(g2, c))
                if why == 0:
                    p = convert_p(t, self.tau(c), lean, L)
                    if chance_pm(self.fdraw("hist.pantheon.convert", k, c, 0), p):
                        self.change(k, c, g, F, g2, tt, lean)
                        continue
            # 5.3 suppression
            F = self.faith_of(c)
            if F == k or not self.hostile(k, c):
                continue
            p = p508.temper_permille(t["suppress_permille"], self.temper_factor(t["temper_suppress_permille"], c), L)
            if chance_pm(self.D("hist.pantheon.suppress", k, c, 0), p):
                self.suppress(k, c, g, cult)

    def change(self, k, c, g, F, g2, tt, lean):
        """5.2's six steps."""
        w, t = self.w, self.t
        s = 0 if self.open_temple_at(tt["id"]) else self.next_site_id()
        name = self.name_place(c, "temple_forms", s, self.gods[g]["name"]) if s else None
        e_in = w.relations[(FACTION, k, CIV, c, "cult_in")]
        e_faith = w.relations[(FACTION, F, CIV, c, "faith_of")]
        bond = self.vv().bond_event(c) if lean else 0
        causes = tuple(sorted({e_in, e_faith} | ({bond} if bond else set())))
        e = w.append("faith_changed", region=tt["region"], settlement=tt["id"],
                     participants=(("civilization", CIV, c), ("faction", FACTION, k), ("god", GOD, g),
                                   ("former", FACTION, F), ("former_god", GOD, g2)) + ((("site", SITE, s),) if s else ()),
                     values=(1 if lean else 0, telling_changed(c, k)), causes=causes)
        w.close_rel((FACTION, F, CIV, c, "faith_of"), e)
        w.open_rel((FACTION, k, CIV, c, "faith_of"), e)
        if s:
            self.open_site(dict(id=s, name=name, kind=TEMPLE, region=tt["region"], x=tt["x"], y=tt["y"],
                                settlement=tt["id"], founder=c, monster=0, origin_year=w.year, origin_event=e,
                                ended_year=None, ending_event=0, ending=0, hostile=None, cult=k))
        self.add(g, c, t["faith_points"], e, w.year)
        rivals = sorted(x for x in self.gods if p508.opposed(self.gods[x]["camp"], self.gods[g]["camp"]))
        for x in rivals:
            self.add(x, c, -t["rival_faith_points"], e, w.year)
        creator = w.race_c(c)
        if self.gods[creator]["camp"] != self.gods[g]["camp"] and creator not in rivals:
            self.add(creator, c, -t["rival_faith_points"], e, w.year)
        self.add(g2, c, -t["forsake_points"], e, w.year)
        self.last_kc[(k, c)] = e   # F-T4 as integrated (F-I1): the 130 is the latest cult event of both followings
        self.last_kc[(F, c)] = e
        self.moved.add(c)
        self.flog.append((w.year, "change", k, c, F, s, e, 1 if lean else 0))

    # --- 6 going under, at the end of the suppression's body
    def suppress(self, k, c, g, cult, deed_cause=0):
        w, t = self.w, self.t
        quiet = self.quiet()
        self.suppressed_years.setdefault((k, c), []).append(w.year)
        others = [key for key in self.cult_in_keys(k) if key[3] != c]
        hidden, place = False, None
        if not others:
            if chance_pm(self.D("hist.pantheon.hide", k, 0, 0), t["hide_permille"]):
                place = self.sanctum_place(k)
                hidden = place is not None
        s2 = self.next_site_id() if hidden else 0
        name = self.name_place(c, "sanctum_forms", s2, self.gods[g]["name"]) if hidden else None
        cause = self.last_kc.get((k, c)) or w.relations[(FACTION, k, CIV, c, "cult_in")]
        e = w.append("cult_suppressed", region=self.capital_region(c),
                     participants=(("faction", FACTION, k), ("god", GOD, g), ("civilization", CIV, c)) +
                     ((("sanctum", SITE, s2),) if hidden else ()), values=(1 if hidden else 0,),
                     causes=tuple(sorted({cause} | ({deed_cause} if deed_cause else set()))))
        self.add(g, c, -t["suppress_points"], e, w.year)
        w.close_rel((FACTION, k, CIV, c, "cult_in"), e)
        self.end_temples(k, e, p508.END_SUPPRESSED, only_civ=c)
        if not others:
            if hidden:
                r, cell = place
                self.open_site(dict(id=s2, name=name, kind=SANCTUM, region=r, x=cell[0], y=cell[1], settlement=0,
                                    founder=c, monster=0, origin_year=w.year, origin_event=e, ended_year=None,
                                    ending_event=0, ending=0, hostile=None, cult=k))
                cult["status"], cult["sanctum"] = HIDDEN, s2
            else:
                cult["status"], cult["ending"], cult["ended"], cult["ending_event"] = ENDED, p508.ENDING_SUPPRESSED, \
                    w.year, e
                self.close_hidden_of(k, e)
                self.end_temples(k, e, p508.END_ABANDONED)
                self.live_cult[g] = 0
        self.log.append((w.year, "suppressed", k, c, hidden, s2, e))
        self.go_under(k, c, g, cult, e, quiet)

    def go_under(self, k, c, g, cult, e, quiet):
        w, t = self.w, self.t
        if cult["status"] == ENDED or t["hidden_towns_max"] == 0:
            return
        if not chance_pm(self.fdraw("hist.pantheon.go_under", k, c, 0), t["hidden_permille"]):
            return
        temple_towns = [s["settlement"] for s in sorted(self.sites(), key=lambda s: s["id"])
                        if s["kind"] == TEMPLE and s.get("cult") == k and s["ending_event"] == e]
        cands = [(u["id"], u["population"]) for u in w.settlements
                 if u["owner_civ"] == c and w.standing(u) and w.visible(u) and (k, u["id"]) not in self.hidden]
        T = town_order(cands, temple_towns)
        taken = []
        for u in T[:t["hidden_towns_max"]]:
            if quiet and w.quiet_events_left(c) <= 0:
                break
            st = w.stl(u)
            e2 = w.append("cult_hidden", region=st["region"], settlement=u,
                          participants=(("faction", FACTION, k), ("god", GOD, g), ("civilization", CIV, c),
                                        ("settlement", SETTLEMENT, u)), values=(telling_hidden(k, u),), causes=(e,))
            w.open_rel((FACTION, k, SETTLEMENT, u, "hidden_in"), e2)
            self.hidden[(k, u)] = e2
            taken.append(u)
        self.flog.append((w.year, "under", k, c, e, tuple(T), tuple(taken)))

    # --- 7.2 uncovering
    def uncoverings(self, quiet):
        w, t = self.w, self.t
        if t["uncover_permille"] <= 0:
            return   # reading F-T6
        for key in sorted(self.hidden):
            if key not in self.hidden:
                continue
            k, u = key
            st = w.stl(u)
            o = st["owner_civ"]
            if not o or not self.alive_visible(o) or not (w.standing(st) and w.visible(st)):
                continue
            if not self.hostile(k, o):
                continue
            e0 = self.hidden[key]
            if w.year - w.events[e0 - 1]["year"] < t["uncover_min_years"]:
                continue
            if quiet and w.quiet_events_left(o) <= 0:
                continue
            p = uncover_p(t, self.tau(o), w.years if quiet else None)
            if not chance_pm(self.fdraw("hist.pantheon.uncover", k, u, 0), p):
                continue
            g = self.cults[k - 1]["god"]
            r = st["region"]
            js = [x["id"] for x in self.sites() if x["kind"] == SANCTUM and x["ending"] == 0 and
                  x["ended_year"] is None and x.get("cult") == k and x["region"] == r]
            cell, name = None, None
            if js:
                refuge, s = REFUGE_JOINED, min(js)
            else:
                cell = p508._p506().height_cell(w.monsters, r, [], 0)
                if cell is not None:
                    refuge, s = REFUGE_NEW, self.next_site_id()
                    name = self.name_place(o, "sanctum_forms", s, self.gods[g]["name"])
                else:
                    refuge, s = REFUGE_SCATTERED, 0
            e = w.append("cult_uncovered", region=r, settlement=u,
                         participants=(("faction", FACTION, k), ("god", GOD, g), ("civilization", CIV, o),
                                       ("settlement", SETTLEMENT, u)) + ((("site", SITE, s),) if s else ()),
                         values=(telling_uncovered(u, o), refuge), causes=(e0,))
            w.close_rel((FACTION, k, SETTLEMENT, u, "hidden_in"), e)
            del self.hidden[key]
            if refuge == REFUGE_NEW:
                self.open_site(dict(id=s, name=name, kind=SANCTUM, region=r, x=cell[0], y=cell[1], settlement=0,
                                    founder=o, monster=0, origin_year=w.year, origin_event=e, ended_year=None,
                                    ending_event=0, ending=0, hostile=None, cult=k, refuge=True))
                self.refuges[s] = k
            self.add(g, o, -t["suppress_points"], e, w.year)
            self.flog.append((w.year, "uncover", k, u, o, e, refuge, s))

    # --- 2.2 DivineView::hidden_in
    def hidden_in(self, settlement):
        return sorted(k for (k, u) in self.hidden if u == settlement)


def _patch_figures(on):
    """P5-06 6.4 rule 3 gains faith_changed (role civilization): p5_06_figures_reference reads FIGURES_DEED_036."""
    import p5_06_figures_reference as p506
    p506.FA02_FAITH_DEED = on


def use_036():
    """0.36.0 on the 0.35.0 chain: fa.use_035(), the catalogue with 129 to 131, FaithPantheon, the figures' deed."""
    global ON
    fa.use_035()
    pe.COMPILED_036 = compiled_036()
    pe.COMPILED = pe.COMPILED_036
    p508.Pantheon = FaithPantheon
    _patch_figures(True)
    ON = True


def unuse_036():
    """Back to 0.35.0's pantheon (the catalogue stays 0.35.0's after fa.use_035())."""
    global ON
    p508.Pantheon = _ORIG_PANTHEON
    pe.COMPILED = pe.COMPILED_034
    _patch_figures(False)
    ON = False


def run_world(path, dat):
    """The history at 0.36.0 (or 0.35.0 after unuse_036) on the geography of `path`, with the world's
    param.divine_activity (FA-03 9 item 4: the replay read `normal` whatever the file held)."""
    inp, _seed, _size = fa.world_inputs(path, dat)
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    try:
        row = conn.execute("SELECT value FROM meta WHERE key = 'param.divine_activity'").fetchone()
    finally:
        conn.close()
    inp.params["activity"] = row[0] if row and row[0] else "normal"
    res = fa._pcr().history_stage(dat, inp)
    res["_end"] = inp.params["span"]
    return res


# ---------------------------------------------------------------------------
# Rows (12.2, 15, 13.1)
# ---------------------------------------------------------------------------

class Rows(fa.Rows):
    """fa.Rows with the tables FA-02 reads."""

    def __init__(self, res):
        super().__init__(res)
        self.faction = {f[0]: f for f in res.get("faction", []) if f[2] == 1}   # FA-03 3.2: followings only
        self.site = {s[0]: s for s in res.get("site", [])}
        self.god = {g[0]: g for g in res.get("god", [])}
        self.race = {r[0]: r for r in res.get("race", [])}
        self.fig = {f[0]: f for f in res.get("figure", [])}
        self.arts = {a[0]: a for a in res.get("artifact", [])}
        self.akind = {k[0]: k for k in res.get("artifact_kind", [])}
        self.hold = {}
        for h in res.get("artifact_holding", []):
            self.hold.setdefault(h[0], []).append(h)
        self.census = {}
        for r in sorted(res.get("settlement_census", []), key=lambda r: (r[0], r[1])):
            self.census.setdefault(r[0], []).append(r)
        self.rel = [tuple(None if (i == 6 and x == -1) else x for i, x in enumerate(q)) for q in self.rel]

    def rows(self, kind):
        return [q for q in self.rel if q[4] == kind]

    def owner_at(self, u, y):
        """The settlement's owner at year y from its census (the last row at or before y; 0 none)."""
        o = 0
        for r in self.census.get(u, []):
            if r[1] <= y:
                o = r[2]
            else:
                break
        return o

    def owned_in(self, u, y, c):
        """c held u during year y (reading F-T16: the census row of a change in y is written at the year's
        bookkeeping, so the owner before it also held u in y)."""
        return self.owner_at(u, y) == c or self.owner_at(u, y - 1) == c

    def status_at(self, u, y):
        s = 0
        for r in self.census.get(u, []):
            if r[1] <= y:
                s = r[4]
            else:
                break
        return s

    def civ_camp(self, c):
        r = self.race.get(self.civ[c][2]) if c in self.civ else None
        return r[5] if r is not None else -1

    def god_camp(self, g):
        return self.god[g][2] if g in self.god else -1

    def faction_god(self, k):
        return self.faction[k][4] if k in self.faction else 0

    def faith_rows(self, c):
        return sorted((q for q in self.rows("faith_of") if q[3] == c), key=lambda q: (q[5], q[7]))

    def faith_at_event(self, c, x):
        for q in self.rows("faith_of"):
            if q[3] == c and q[7] < x and (q[8] == 0 or q[8] > x):
                return q
        return None


def in_force_year(q, y):
    return q[5] <= y and (q[6] is None or q[6] > y)


def in_force_event(q, x):
    return q[7] < x and (q[8] == 0 or q[8] > x)


def hostile_rows(w, k, o, x):
    """Hostile(k, o) at event x (the faith in force at x)."""
    g = w.faction_god(k)
    if p508.opposed(w.god_camp(g), w.civ_camp(o)):
        return True
    q = w.faith_at_event(o, x)
    return q is not None and p508.opposed(w.god_camp(w.faction_god(q[1])), w.god_camp(g))


def rel_at(r):
    return "corrupt table 'relation': row (%d, %d, %d, %d, %s, %d): " % (r[0], r[1], r[2], r[3], r[4], r[5])


def ev_at(e):
    return "corrupt table 'event': row %d: " % e


def reader_problems(w, first=False):
    """12.2 F1 to F8, in reading F-T7's order; every message in full."""
    out = []
    hid = w.rows("hidden_in")
    for q in w.rel:   # relation checks in key order
        if q[4] == "hidden_in":
            s = q[7]
            if not (q[0] == FACTION and q[2] == SETTLEMENT and w.key(s) == "cult_hidden" and w.year(s) == q[5] and
                    w.one(s, "faction") == q[1] and w.one(s, "settlement") == q[3]):
                out.append(rel_at(q) + "hidden_in since_event %d is not a cult_hidden of the pair" % s)
            for o in hid:   # F2: an earlier row of the pair overlapping this one
                if o is q or (o[1], o[3]) != (q[1], q[3]) or (o[5], o[7]) >= (q[5], q[7]):
                    continue
                if o[6] is None or o[6] > q[5]:
                    out.append(rel_at(q) + "hidden_in rows overlap for fa%d in s%d in %d" % (q[1], q[3], q[5]))
                    break
            f = w.faction.get(q[1])
            if f is not None and f[12] == ENDED and (q[6] is None or f[9] is None or (q[6] > f[9] and q[8] != f[10])):
                out.append(rel_at(q) + "hidden_in of an ended faction fa%d" % q[1])   # reading F-T14
        if q[4] == "faith_of":   # F6
            s, u = q[7], q[8]
            ok = w.key(s) in ("cult_adopted", "faith_changed") and w.one(s, "faction") == q[1] and \
                w.one(s, "civilization") == q[3]
            if q[6] is not None:
                ok = ok and ((w.key(u) == "faith_changed" and w.one(u, "civilization") == q[3] and
                              w.one(u, "former") == q[1]) or (u != 0 and u == w.ending(q[3])) or
                             (q[1] in w.faction and u != 0 and u == w.faction[q[1]][10]))
            if not ok:
                out.append(rel_at(q) + "faith_of since_event %d or until_event %d does not fit" % (s, u or 0))
        if first and out:
            return out[:1]
    for e in sorted(w.ev):
        k = w.key(e)
        if k == "cult_hidden":   # F3
            opened = [q for q in hid if q[7] == e]
            cs = w.cause_list(e)
            ok = len(opened) == 1 and len(cs) == 1 and w.key(cs[0]) == "cult_suppressed" and \
                w.year(cs[0]) == w.year(e) and w.one(cs[0], "faction") == w.one(e, "faction") and \
                w.one(cs[0], "civilization") == w.one(e, "civilization")
            if not ok:
                out.append(ev_at(e) + "cult_hidden and its cause disagree")
        if k == "cult_uncovered":   # F4 (its event side)
            closed = [q for q in hid if q[8] == e]
            ok = len(closed) == 1 and closed[0][1] == w.one(e, "faction") and closed[0][3] == w.one(e, "settlement") \
                and w.cause_list(e) == [closed[0][7]]
            if not ok:
                out.append(ev_at(e) + "cult_uncovered does not close its hiding")
        if k == "faith_changed":   # F7
            c, kk, F = w.one(e, "civilization"), w.one(e, "faction"), w.one(e, "former")
            cs = set(w.cause_list(e))
            closes = [q for q in w.rows("faith_of") if q[1] == F and q[3] == c and q[8] == e]
            opens = [q for q in w.rows("faith_of") if q[1] == kk and q[3] == c and q[7] == e]
            cin = [q for q in w.rows("cult_in") if q[1] == kk and q[3] == c and in_force_event(q, e)]
            ok = F != kk and len(closes) == 1 and len(opens) == 1 and bool(cin) and cin[0][7] in cs and \
                closes[0][7] in cs
            if ok and w.val(e, "overlord") == 1:
                ok = any(w.key(x) == "vassal_submitted" and w.one(x, "vassal") == c for x in cs)
            if not ok:
                out.append(ev_at(e) + "faith_changed and its rows disagree")
        if k == "artifact_corrupted":   # F8
            a, c, y = w.one(e, "artifact"), w.one(e, "civilization"), w.year(e)
            if not kept_by(w, a, c, y):
                fh = faith_holding(w, a, c, y)
                if fh is not None and fh[1] not in w.cause_list(e):
                    out.append(ev_at(e) + "artifact_corrupted: ar%d does not cite its holding and making" % a)
        if k == "cult_uncovered":   # F9 (r2)
            rf, s = w.val(e, "refuge"), w.one(e, "site")
            st = w.site.get(s) if s else None
            if rf == REFUGE_SCATTERED:
                ok = s == 0
            elif rf == REFUGE_NEW:
                ok = st is not None and st[2] == SANCTUM and st[10] == e and st[3] == w.ev[e][5] and st[6] == 0 and \
                    st[7] == w.one(e, "civilization")
            elif rf == REFUGE_JOINED:
                ok = st is not None and st[2] == SANCTUM and st[3] == w.ev[e][5] and st[10] < e and \
                    st[9] <= w.year(e) and (st[11] is None or st[11] > w.year(e)) and \
                    w.key(st[10]) in ("cult_suppressed", "cult_uncovered") and \
                    w.one(st[10], "faction") == w.one(e, "faction")
            else:
                ok = False
            if not ok:
                out.append(ev_at(e) + "cult_uncovered e%d and its refuge disagree" % e)
        if first and out:
            return out[:1]
    for sid in sorted(w.site):   # F10 (r2), sites in id order after the events
        st = w.site[sid]
        if st[2] != SANCTUM or w.key(st[10]) != "cult_uncovered":
            continue
        f = w.faction.get(w.one(st[10], "faction"))
        if f is None:
            ok = False
        elif f[12] in (PRESENT, HIDDEN):
            ok = st[13] == 0 and st[11] is None
        else:
            ok = st[13] == 7 and st[12] == f[10] and st[11] == f[9]
        if not ok:
            out.append("corrupt table 'site': row %d: refuge si%d does not end with its faction" % (sid, sid))
        if first and out:
            return out[:1]
    return out[:1] if first else out


def kept_by(w, a, c, y):
    return any(h[4] == 1 and h[6] == c and h[2] <= y and (h[3] is None or h[3] >= y) for h in w.hold.get(a, []))


def faith_holding(w, a, c, y):
    """P5-11 9 (r4): (holding, the event that opened c's faith) when a is enshrined at an open temple of c's faith in
    force at y; with FA-02 the faith may be opened by a 107 or a 130."""
    art = w.arts.get(a)
    for h in reversed(w.hold.get(a, [])):
        if h[4] != 6 or not (h[2] <= y and (h[3] is None or h[3] >= y)):
            continue
        s = w.site.get(h[6])
        if s is None or not (s[11] is None or s[11] >= y):
            continue
        k = w.one(s[10], "faction")
        if not k or art is None or w.one(s[10], "god") != art[6]:
            continue
        for q in w.rows("faith_of"):
            if q[1] == k and q[3] == c and q[5] <= y and (q[6] is None or q[6] >= y):
                return h, q[7]
    return None


def violations(w, t):
    """15's invariants on rows (1, 2, 3, 4's row parts, 5, 6, 7, 9); F8 is the reader's (8)."""
    out = []
    E = w.end
    hid = w.rows("hidden_in")
    cin = w.rows("cult_in")
    fo = w.rows("faith_of")
    # 1: no hidden worship in the open
    for q in hid:
        k, u = q[1], q[3]
        y1 = q[6] if q[6] is not None else E + 1
        for r in cin + fo:
            if r[1] != k:
                continue
            lo, hi = max(q[5], r[5]), min(y1, r[6] if r[6] is not None else E + 1)
            if lo >= hi:
                continue
            if r[7] < q[7] and w.owner_at(u, q[5]) == r[3]:
                continue   # an ending older than the row waits (7.1)
            if q[8] == r[7] and r[5] == lo:
                continue   # reading F-T15: opened by this step's spread (4) after the hidden endings (2.1 step 4)
            for y in sorted({lo} | {c[1] for c in w.census.get(u, []) if lo <= c[1] < hi}):
                if q[6] is not None and y >= w.year(q[8]):
                    continue   # integration L-F3: closed by its event in that step, dated at the step's bookkeeping
                if q[6] is not None and q[6] == y + 1 and w.owner_at(u, y - 1) != r[3]:
                    continue   # P6-02 round two (reading T-R13): taken by r's realm in y after T4 ran; the next
                    #            step closes the row, by rule 1 when the town fell that year (7.1 "first that applies")
                if w.owner_at(u, y) == r[3]:
                    out.append("1: fa%d hidden in s%d while c%d holds it openly (%s) in %d" % (k, u, r[3], r[4], y))
                    break
    # 2: an open faith has an open following; one faith per realm per year
    for q in fo:
        k, c = q[1], q[3]
        f = w.faction.get(k)
        if not any(r[1] == k and r[3] == c and r[5] <= q[5] and
                   (r[6] is None or (q[6] is not None and r[6] >= q[6])) for r in cin):
            out.append("2: faith_of fa%d c%d since %d without its cult_in" % (k, c, q[5]))
        if f is not None and f[12] == ENDED and (q[6] is None or f[9] is None or (q[6] > f[9] and q[8] != f[10])):
            out.append("2: faith_of fa%d c%d outlives its following" % (k, c))
        if f is not None and f[12] == HIDDEN:
            sx = [s for s in w.site.values() if s[2] == SANCTUM and w.one(s[10], "faction") == k and
                  w.key(s[10]) == "cult_suppressed"]
            if q[6] is None or (sx and q[6] > sx[0][9]):
                out.append("2: faith_of fa%d c%d outlives its following's open life" % (k, c))
    for c in w.civ:
        rs = w.faith_rows(c)
        for a, b in zip(rs, rs[1:]):
            if a[6] is None or a[6] > b[5]:
                out.append("2: two faiths of c%d in %d" % (c, b[5]))
    # 3: going under
    per_e = {}
    for e2 in w.of("cult_hidden"):
        cs = w.cause_list(e2)
        e = cs[0] if cs else 0
        per_e.setdefault(e, []).append(e2)
        k, c, u = w.one(e2, "faction"), w.one(e2, "civilization"), w.one(e2, "settlement")
        if w.key(e) != "cult_suppressed" or w.year(e) != w.year(e2):
            out.append("3: e%d is not in the step of its suppression" % e2)
            continue
        if not w.owned_in(u, w.year(e2), c):
            out.append("3: e%d: s%d is not c%d's" % (e2, u, c))
        st = w.stl.get(u)
        if st is None or (st[12] is not None and st[12] < w.year(e2)):
            out.append("3: e%d: s%d not standing" % (e2, u))
        if any(o[1] == k and o[3] == u and o[7] != e2 and in_force_event(o, e2) for o in hid):
            out.append("3: e%d: s%d already hidden for fa%d" % (e2, u, k))
        f = w.faction.get(k)
        if f is not None and f[12] == ENDED and f[10] == e:
            out.append("3: e%d: fa%d ended with e%d" % (e2, k, e))
    for e, xs in sorted(per_e.items()):
        if len(xs) > t["hidden_towns_max"]:
            out.append("3: e%d drove fa%d under in %d towns" % (e, w.one(e, "faction"), len(xs)))
    # 4: one 107 or 130 per realm and step; convert_min_years between faiths when the second is a 130
    seen = {}
    for e in w.of("cult_adopted", "faith_changed"):
        key = (w.one(e, "civilization"), w.year(e))
        if key in seen:
            out.append("4: c%d took two faiths in %d (e%d, e%d)" % (key[0], key[1], seen[key], e))
        seen[key] = e
    for c in w.civ:
        rs = w.faith_rows(c)
        for a, b in zip(rs, rs[1:]):
            if w.key(b[7]) == "faith_changed" and b[5] - a[5] < t["convert_min_years"]:
                out.append("4: c%d changed its faith after %d years (e%d)" % (c, b[5] - a[5], b[7]))
    for e in w.of("faith_changed"):
        c, kk, F = w.one(e, "civilization"), w.one(e, "faction"), w.one(e, "former")
        if F == kk:
            out.append("4: e%d changes to its own faith" % e)
        if not w.owned_in(w.ev[e][6], w.year(e), c):
            out.append("4: e%d not in a settlement of c%d" % (e, c))
    # 5: spread
    per = {}
    for e in w.of("cult_spread"):
        k, a, fr = w.one(e, "faction"), w.one(e, "civilization"), w.one(e, "from")
        y = w.year(e)
        per[(k, y)] = per.get((k, y), 0) + 1
        if not any(q[1] == k and q[3] == fr and q[5] < y and in_force_event(q, e) for q in cin):
            out.append("5: e%d: c%d held no fa%d at the step's start" % (e, fr, k))
        lo, hi = min(a, fr), max(a, fr)
        linked = any(q[4] in ("alliance", "trade") and (q[1], q[3]) == (lo, hi) and in_force_event(q, e)
                     for q in w.rel) or \
            any(q[4] == "vassal" and {q[1], q[3]} == {a, fr} and in_force_event(q, e) for q in w.rel)
        if not linked:
            out.append("5: e%d: no link between c%d and c%d" % (e, fr, a))
        R = t.get("cult_return_years", 0)
        for s in w.of("cult_suppressed"):
            if s < e and w.one(s, "faction") == k and w.one(s, "civilization") == a and y - R < w.year(s) <= y:
                out.append("5: e%d: fa%d back in c%d within cult_return_years of e%d" % (e, k, a, s))
    for (k, y), n in sorted(per.items()):
        if n > t["spread_step_max"]:
            out.append("5: fa%d spread %d times in %d" % (k, n, y))
    # 6: uncovering
    for e in w.of("cult_uncovered"):
        k, o, u = w.one(e, "faction"), w.one(e, "civilization"), w.one(e, "settlement")
        cs = w.cause_list(e)
        rows = [q for q in hid if q[8] == e]
        if len(rows) != 1 or cs != [rows[0][7]]:
            out.append("6: e%d does not close its row" % e)
            continue
        q = rows[0]
        if w.year(e) - q[5] < t["uncover_min_years"]:
            out.append("6: e%d: the hiding is %d years old" % (e, w.year(e) - q[5]))
        if not w.owned_in(u, w.year(e), o):
            out.append("6: e%d: c%d does not hold s%d" % (e, o, u))
        if not hostile_rows(w, k, o, e):
            out.append("6: e%d: c%d is not hostile to fa%d" % (e, o, k))
        if w.ended_year(o) is not None and w.ended_year(o) < w.year(e):
            out.append("6: e%d: c%d has ended" % (e, o))
    # 7: endings
    for q in hid:
        k, u = q[1], q[3]
        f = w.faction.get(k)
        if f is not None and f[12] == ENDED and (q[6] is None or (q[6] > f[9] and q[8] != f[10])):
            out.append("7: hidden_in fa%d s%d outlives its following" % (k, u))
        if q[6] is None or w.key(q[8]) == "cult_uncovered":
            continue
        x = q[8]
        st = w.stl.get(u)
        ok = (st is not None and st[13] == x) or (f is not None and f[10] == x)
        if not ok:   # rule 2: the town's owner at the closing holds the following openly
            o = w.owner_at(u, q[6])
            ok = any(r[1] == k and r[3] == o and r[7] <= x and (r[8] == 0 or r[8] > x) for r in cin)
        if not ok:
            out.append("7: hidden_in fa%d s%d closed by e%d, which is no ending of 7.1" % (k, u, x))
    # 9: artifacts made on a 130
    for a, art in sorted(w.arts.items()):
        if w.key(art[11]) != "faith_changed":
            continue
        kd = w.akind.get(art[2])
        if kd is None or kd[4] != 4 or w.god_camp(art[6]) != 2:
            out.append("9: ar%d of e%d is not a relic of an evil god" % (a, art[11]))
        hs = w.hold.get(a, [])
        if not hs:
            out.append("9: ar%d has no holding" % a)
            continue
        h = hs[0]
        s = w.one(art[11], "site")
        if s:
            if not (h[4] == 6 and h[6] == s):
                out.append("9: ar%d is not enshrined at si%d" % (a, s))
        elif not (h[4] == 1 and h[6] == w.one(art[11], "civilization")):
            out.append("9: ar%d is not kept by its realm" % a)
    return out


# --- 13.1 item 8: stats; items 2 and 3: the [faiths] block and the faith: line; 13.2 the timeline reads

def stats_of_tables(w):
    fo = w.rows("faith_of")
    out = [("faiths_changed", len(w.of("faith_changed"))),
           ("faiths_changed_overlord", sum(1 for e in w.of("faith_changed") if w.val(e, "overlord") == 1))]
    n = 0

    def in_year(q, y):   # F-T9 (lead ruling, P6-02 tests round three): rows in force at the 107's year
        return q[5] <= y and (q[6] is None or q[6] > y)
    for e in w.of("cult_adopted"):
        c, k = w.one(e, "civilization"), w.one(e, "faction")
        y = w.year(e)
        ovs = {q[3] for q in w.rows("vassal") if q[1] == c and in_year(q, y)}
        if any(q[1] == k and q[3] in ovs and in_year(q, y) for q in fo):
            n += 1
    out.append(("faiths_adopted_overlord", n))
    out.append(("spreads_by_vassal_link", sum(1 for e in w.of("cult_spread")
                                              if any(w.key(x) == "vassal_submitted" for x in w.cause_list(e)))))
    per = {}
    for e in w.of("cult_spread"):
        k = w.one(e, "faction")
        per[k] = per.get(k, 0) + 1
    out.append(("spreads_max_per_faith", max(per.values()) if per else 0))
    out.append(("cults_gone_under", len(w.of("cult_hidden"))))
    out.append(("suppressions_gone_under", len({x for e in w.of("cult_hidden") for x in w.cause_list(e)
                                                 if w.key(x) == "cult_suppressed"})))
    out.append(("cults_uncovered", len(w.of("cult_uncovered"))))
    out.append(("hidden_presences_at_end", sum(1 for q in w.rows("hidden_in") if q[6] is None)))
    out.append(("religions_at_end", len({q[1] for q in fo if q[6] is None})))
    out.append(("realms_with_faith_at_end", len({q[3] for q in fo if q[6] is None})))
    unc = w.of("cult_uncovered")
    for key, code in (("uncovered_refuges", REFUGE_NEW), ("uncovered_joined", REFUGE_JOINED),
                      ("uncovered_scattered", REFUGE_SCATTERED)):
        out.append((key, sum(1 for e in unc if w.val(e, "refuge") == code)))
    out.append(("refuges_at_end", len(refuges(w, open_only=True))))
    assert tuple(k for k, _ in out) == STATS_KEYS
    return out


def rulers_corrupted_by_faith(w):
    """13.1 item 8 (redefined): 117 citing a 107 or a 130."""
    return sum(1 for e in w.of("artifact_corrupted")
               if any(w.key(x) in ("cult_adopted", "faith_changed") for x in w.cause_list(e)))


def following_word_at(w, k, y):
    """13.2: 0 none, 1 religion, 2 cult, 3 hidden cult, 4 ended."""
    f = w.faction.get(k)
    if f is None or y < f[7] or (len(f) > 13 and f[2] != 1):   # FA-03 13.2: a guild (kind 2) is no following
        return 0
    if f[12] == ENDED and f[9] is not None and y >= f[9]:
        return 4
    if any(q[1] == k and in_force_year(q, y) for q in w.rows("faith_of")):
        return 1
    if f[12] == HIDDEN:
        sx = [s for s in w.site.values() if s[2] == SANCTUM and w.one(s[10], "faction") == k and
              w.key(s[10]) == "cult_suppressed"]
        if sx and y >= sx[0][9]:
            return 3
    return 2


def worship_at(w, k, c, y):
    """13.2: 0 none, 1 cult, 2 religion."""
    if any(q[1] == k and q[3] == c and in_force_year(q, y) for q in w.rows("faith_of")):
        return 2
    if any(q[1] == k and q[3] == c and in_force_year(q, y) for q in w.rows("cult_in")):
        return 1
    return 0


def hidden_at(w, u, y):
    return sorted(q[1] for q in w.rows("hidden_in") if q[3] == u and in_force_year(q, y))


def hidden_places_at(w, k, y):
    return sorted(q[3] for q in w.rows("hidden_in") if q[1] == k and in_force_year(q, y))


def dump_lines(w, y):
    """13.2: the dump D(Y)'s `hidden <k> <u> <since>` lines, ascending (k, u)."""
    return ["hidden %d %d %d" % (q[1], q[3], q[5]) for q in sorted(w.rows("hidden_in"), key=lambda q: (q[1], q[3]))
            if in_force_year(q, y)]


def _fig_name(w, f):
    r = w.fig.get(f)
    return pe.figure_display_name(r[1], r[16], r[2]) if r is not None else "?"


def _stl_name(w, u):
    return w.stl[u][1] if u in w.stl else "?"


def faiths_block(w, level="full"):
    """13.1 item 2."""
    fs = sorted(w.faction.values())
    fo, ci, hid = w.rows("faith_of"), w.rows("cult_in"), w.rows("hidden_in")
    if not fs:
        return ["[faiths]", "faiths: none"]
    rel_at_end = {k for k in w.faction if any(q[1] == k and q[6] is None for q in fo)}
    r = sum(1 for f in fs if f[12] == PRESENT and f[0] in rel_at_end)
    c = sum(1 for f in fs if f[12] == PRESENT and f[0] not in rel_at_end)
    h = sum(1 for f in fs if f[12] == HIDDEN)
    e = sum(1 for f in fs if f[12] == ENDED)
    head = "faiths: %d (religions %d, cults %d, hidden %d, ended %d); realms with a faith at E %d; hidden in %d " \
           "settlements at E; faiths changed %d; uncovered %d" % (
               len(fs), r, c, h, e, len({q[3] for q in fo if q[6] is None}), sum(1 for q in hid if q[6] is None),
               len(w.of("faith_changed")), len(w.of("cult_uncovered")))
    out = []
    for f in fs:
        k = f[0]
        word = "religion" if (f[12] == PRESENT and k in rel_at_end) else "cult" if f[12] == PRESENT else \
            "hidden cult" if f[12] == HIDDEN else "ended"
        g = w.god.get(f[4], (0, "?"))
        seat = w.site.get(f[6], (0, "?", 0, 0, 0, 0, 0))
        s = "  fa%d %s, of g%d %s: %s; founded %d e%d by f%d %s at si%d %s in s%d %s" % (
            k, f[1], f[4], g[1], word, f[7], f[8], f[5], _fig_name(w, f[5]), f[6], seat[1], seat[6],
            _stl_name(w, seat[6]))
        end_e = f[10] if f[12] == ENDED else 0

        def live(q):
            return q[1] == k and (q[6] is None or (end_e and q[8] == end_e))
        rel = sorted((q for q in fo if live(q)), key=lambda q: (q[5], q[3]))
        relc = {q[3] for q in rel}
        cults = sorted((q for q in ci if live(q) and q[3] not in relc), key=lambda q: (q[5], q[3]))
        hs = sorted((q for q in hid if live(q)), key=lambda q: q[3])
        if rel:
            s += "; religion of " + ", ".join("c%d %s since %d" % (q[3], w.name(q[3]), q[5]) for q in rel)
        if cults:
            s += "; cult in " + ", ".join("c%d %s" % (q[3], w.name(q[3])) for q in cults)
        if hs:
            s += "; hidden in " + ", ".join("s%d %s since %d" % (q[3], _stl_name(w, q[3]), q[5]) for q in hs)
        rf = [z for z in refuges(w) if w.one(z[10], "faction") == k and (z[11] is None or (end_e and z[12] == end_e))]
        if rf:
            s += "; refuge at " + ", ".join("si%d %s since %d" % (z[0], z[1], z[9]) for z in rf)
        sp = [x for x in w.of("cult_spread") if w.one(x, "faction") == k]
        if sp:
            items = ["c%d %s %d" % (w.one(x, "civilization"), w.name(w.one(x, "civilization")), w.year(x)) for x in sp]
            if level != "full" and len(items) > SPREAD_PARTS_MAX:
                items = items[:SPREAD_PARTS_MAX] + []
                tail = " and %d more" % (len(sp) - SPREAD_PARTS_MAX)
            else:
                tail = ""
            s += "; spread %d: %s%s" % (len(sp), ", ".join(items), tail)
        if f[12] == PRESENT:
            s += "; present"
        elif f[12] == HIDDEN:
            sx = [z for z in w.site.values() if z[2] == SANCTUM and w.one(z[10], "faction") == k and
                  w.key(z[10]) == "cult_suppressed"]
            z = sx[0] if sx else (0, "?", 0, 0, 0, 0, 0, 0, 0, 0, 0)
            s += "; hidden at si%d %s since %d e%d" % (z[0], z[1], z[9], z[10])
        else:
            s += "; ended %d e%d %s" % (f[9], f[10], "suppressed" if f[11] == 1 else "its realms fell")
        out.append(((WORDS.index(word), k), s))
    lines = ["[faiths]", head]
    if level == "full":
        lines += [s for _k, s in out]
    else:
        shown = sorted(out)
        lines += [s for _k, s in shown[:SUMMARY_FAITHS_MAX]]
        if len(shown) > SUMMARY_FAITHS_MAX:
            lines.append("  and %d more" % (len(shown) - SUMMARY_FAITHS_MAX))
    return lines


def faith_line(w, c):
    """13.1 item 3: `  faith: fa<id> <name> since <year> e<id>[, then ...]` (None without a faith row)."""
    rs = w.faith_rows(c)
    if not rs:
        return None
    return "  faith: " + ", then ".join("fa%d %s since %d e%d" % (q[1], w.faction[q[1]][1], q[5], q[7]) for q in rs)


def refuges(w, open_only=False):
    """Kind 7 sites opened by a 131 (r2), ascending id."""
    return [s for _i, s in sorted(w.site.items()) if s[2] == SANCTUM and w.key(s[10]) == "cult_uncovered" and
            (not open_only or s[11] is None)]


def site_tail(w, s):
    """13.1 item 4: a temple's, a sanctum's and a refuge's kind phrase. Integration (L-F2): the phrase stands in place of
    the kind word (`si<id> <name>: <phrase> in rg...`, as the engineer's F-I3) and names entities as the [sites] block
    does, `<name> (<tag>)`."""
    k = w.one(s[10], "faction")
    name = "%s (fa%d)" % (w.faction[k][1] if k in w.faction else "?", k)
    if s[2] == SANCTUM and w.key(s[10]) == "cult_uncovered":   # 13.1 item 4 (r2)
        u = w.one(s[10], "settlement")
        return "refuge of the faithful of %s, driven from %s (s%d)" % (name, _stl_name(w, u), u)
    return "temple of %s" % name if s[2] == TEMPLE else "sanctum of the hidden cult %s" % name


# ---------------------------------------------------------------------------
# Runs, replay checks, I0
# ---------------------------------------------------------------------------

def run_named(path, name, root=None):
    root = root or os.path.join(REPO, "game", "data")
    use_036()
    base, blight, rv = data_of_root(root)
    res = run_world(path, data_036(name, base, blight, rv, vassal_root=stripped_root(root)))
    return with_chronology(res)


def with_chronology(res):
    """The chronology tables the rows checks read (race camps, gods), from the replay's world when res lacks them."""
    w = res["_world"]
    if "race" not in res:
        res["race"] = [tuple(r[:6]) + (0,) * 6 for _k, r in sorted(w.race.items())]
    if "god" not in res and w.pantheon is not None:
        res["god"] = [(g, d["name"], d["camp"], 0, d["title"], d["race"]) for g, d in sorted(w.pantheon.gods.items())]
    return res


def replay_problems(res):
    """The replay's own decisions against 4, 5 and 6 (pure checks of the log)."""
    out = []
    pv = res["_world"].pantheon
    t = pv.t
    for x in pv.flog:
        if x[1] == "spread" and x[4] not in x[7]:
            out.append("5: spread e%d from c%d, not in the snapshot" % (x[6], x[4]))
        if x[1] == "under" and len(x[6]) > t["hidden_towns_max"]:
            out.append("3: e%d took %d towns" % (x[4], len(x[6])))
        if x[1] == "under" and tuple(x[6]) != tuple(x[5][:len(x[6])]):
            out.append("3: e%d took towns out of order" % x[4])
    return out


I0_TABLES = fa.I0_HISTORY_TABLES


def i0_differences(path, root=None):
    """15 item 10: the zero tuning at 0.36.0 against the 0.35.0 rules (FaithPantheon off) on the same data; returns
    ([differing tables], {stream: draws})."""
    root = root or os.path.join(REPO, "game", "data")
    use_036()
    base, blight, rv = data_of_root(root)
    dat = data_036("zero", base, blight, rv, vassal_root=stripped_root(root))
    a = run_world(path, dat)
    drawn = dict(a["_world"].pantheon.draws)
    p508.Pantheon = _ORIG_PANTHEON
    try:
        b = run_world(path, dat)
    finally:
        p508.Pantheon = FaithPantheon
    diff = [tb for tb in I0_TABLES if [tuple(x) for x in a.get(tb, [])] != [tuple(x) for x in b.get(tb, [])]]
    per = {}
    for e in Rows(a).of("cult_spread"):
        r = Rows(a)
        key = (r.one(e, "faction"), r.year(e))
        per[key] = per.get(key, 0) + 1
    if any(n > 1 for n in per.values()):
        diff.append("more than one cult_spread per faction and step")
    if any(Rows(a).of(KEY[k]) for k in KEY) or any(q[4] == "hidden_in" for q in a.get("relation", [])):
        diff.append("kinds 129 to 131 or hidden_in written")
    return diff, drawn


def rows_of_db(path):
    return fa.rows_of_db(path)


def table_hash(rows):
    return fa.table_hash(rows)


def world_case_lines(name, res):
    """17.3's per-case lines."""
    w = Rows(res)
    o = ["case %s" % name]
    for kind in ("faith_of", "cult_in", "hidden_in"):
        o.append("table %s %s" % (kind, table_hash([q for q in res.get("relation", []) if q[4] == kind])))
    o.append("table sites_7 %s" % table_hash([x for x in res.get("site", []) if x[2] == SANCTUM]))
    ids = set(w.of("cult_founded", "cult_spread", "cult_adopted", "cult_suppressed", *KEY.values()))
    o.append("table events_105_108_129_131 %s" % table_hash(
        [w.ev[e] for e in sorted(ids)] + [p for p in res.get("event_participant", []) if p[0] in ids] +
        [v for v in res.get("event_value", []) if v[0] in ids] + [c for c in res.get("event_cause", []) if c[0] in ids]))
    k117 = [e for e in w.of("artifact_corrupted")
            if any(w.key(x) in ("cult_adopted", "faith_changed") for x in w.cause_list(e))]
    o.append("table events_117_by_faith %s" % table_hash(
        [w.ev[e] for e in k117] + [c for c in res.get("event_cause", []) if c[0] in set(k117)]))
    o += ["stat %s %d" % kv for kv in stats_of_tables(w)]
    o.append("stat rulers_corrupted_by_faith %d" % rulers_corrupted_by_faith(w))
    return o


# ---------------------------------------------------------------------------
# Golden vectors (the formulas; C++ ports in fa_02_checks.hpp recompute them)
# ---------------------------------------------------------------------------

def _j(xs):
    """A list as space-separated integers, `-` when empty (the vectors' plain form, so a C++ port prints the same)."""
    return " ".join(str(x) for x in xs) if xs else "-"


def _L(L):
    return "-" if L is None else str(L)


def vectors_tuning():
    """The tuning the vectors use: 10.2's shipped values, adopt_permille 15 and P5-08's temper_suppress_permille."""
    t = shipped()
    t.update(adopt_permille=15, temper_suppress_permille=dict(zip(TEMPERS, (1000, 1500, 500, 1000, 1300))))
    return t


def vectors():
    """name -> lines `args -> result` (plain integers; `-` for none or an empty list); the golden file holds their
    count and SHA-256."""
    t = vectors_tuning()
    v = {}
    v["chain"] = ["%d %s %d -> %d" % (b, _j(fs), cap, chain(b, fs, cap)) for b in (0, 1, 8, 300, 1000, 999999)
                  for fs in ([], [1000], [600, 2000], [4000, 4000, 4000], [1300, 2000]) for cap in (1000, 600)]
    v["spread_p"] = ["%d %d %s -> %d" % (sp, a, _L(L), spread_p(sp, a, L)) for sp in (0, 6, 20, 300, 1000)
                     for a in (0, 250, 1000, 1500) for L in (None, 1, 7, 50)]
    v["adopt_p"] = ["%d %d %d %s -> %d" % (ad, tf, lean, _L(L), adopt_p(dict(t, adopt_permille=ad), tf, lean, L))
                    for ad in (0, 15, 300) for tf in (500, 1000, 1500) for lean in (0, 1) for L in (None, 9)]
    v["convert_p"] = ["%d %d %d %s -> %d" % (cp, tau, lean, _L(L), convert_p(dict(t, convert_permille=cp), tau, lean,
                                                                              L))
                      for cp in (0, 8, 300, 1000) for tau in (-1, 0, 1, 2, 3, 4) for lean in (0, 1) for L in (None, 3)]
    v["uncover_p"] = ["%d %d %s -> %d" % (up, tau, _L(L), uncover_p(dict(t, uncover_permille=up), tau, L))
                      for up in (0, 3, 200, 1000) for tau in (-1, 0, 1, 2, 3, 4) for L in (None, 400)]
    v["convert_eligible"] = ["%d %d %d %d %d %d %d -> %d" % (F, k, moved, since, cap, Rk, Rg, convert_eligible(
        t, F, k, moved, 2000, since, cap, Rk, Rg)) for F, k, moved, since, cap, Rk, Rg in (
        (0, 2, 0, 0, 1, 200, 0), (2, 2, 0, 0, 1, 200, 0), (1, 2, 1, 0, 1, 200, 0), (1, 2, 0, 1850, 1, 200, 0),
        (1, 2, 0, 1800, 1, 200, 0), (1, 2, 0, 0, 0, 200, 0), (1, 2, 0, 0, 1, 99, 0), (1, 2, 0, 0, 1, 100, 51),
        (1, 2, 0, 0, 1, 100, 50), (1, 2, 0, 0, 1, 150, 100))]
    v["town_order"] = []
    for towns, temples in (([(1, 100), (2, 300), (3, 300), (4, 50)], []), ([(1, 100), (2, 300), (3, 300)], [3, 1]),
                           ([(5, 10), (6, 10)], [9, 6]), ([], [1]), ([(7, 0), (8, 0), (9, 5)], [8, 8])):
        v["town_order"].append("%s | %s -> %s" % (_j("%d:%d" % x for x in towns) if towns else "-", _j(temples),
                                                   _j(town_order(towns, temples))))
    v["link_list"] = []
    for partners, ov, vas, vf in (([(3, 11), (5, 0)], 0, [], 1), ([(3, 11)], 3, [], 1), ([(3, 11)], 4, [2, 7], 1),
                                  ([(3, 11)], 4, [2, 7], 0), ([], 9, [1], 1), ([(2, 40)], 0, [2], 1)):
        got = link_list(partners, ov, vas, lambda x: 100 + (x if x is not None else 0), vf)
        v["link_list"].append("%s | %d | %s | %d -> %s" % (_j(["%d:%d" % x for x in partners]), ov, _j(vas), vf,
                                                          _j(["%d:%d" % x for x in got])))
    v["tellings"] = ["%d %d -> %d %d %d" % (a, b, telling_hidden(a, b), telling_changed(a, b), telling_uncovered(a, b))
                     for a in range(0, 7) for b in range(0, 7)]
    v["tuning_messages"] = ["%s -> %s" % (" ".join("%s=%d" % kv for kv in sorted(e.items())) or "-",
                                          " | ".join(tuning_messages(dict(shipped(), **e))) or "-")
                            for e in ({}, {"spread_step_max": 0}, {"spread_step_max": 17}, {"uncover_min_years": 0},
                                      {"hidden_towns_max": 9}, {"hidden_permille": 1, "hidden_towns_max": 0},
                                      {"overlord_faith_permille": 4001}, {"convert_permille": 1001})]
    return v


GOLDEN_HEADER = """\
# FA-02 17.3: golden values of faiths (generator 0.36.0, schema 17), written by
# worldgen/tests/reference/fa_02_faiths_reference.py golden (the test writer's reference, never from C++ output).
# Lines: vector <name> <count> <sha256 of the lines `args -> result`, each followed by LF> (formulas of 1, 4 to 7, 10.2
# and 11.1 with 10.2's shipped values); streams <the three names of 10.1>; kinds <129 to 131 keys>; then per world case:
# case <name>; table faith_of|cult_in|hidden_in <sha256 of the relation rows>; table events_105_108_129_131 <sha256 of
# the events, participants, values and causes>; table events_117_by_faith <sha256>; stat <key> <value> (13.1 item 8 and
# rulers_corrupted_by_faith). World cases (by replay, golden --geo DIR): faiths-small at 512 on seeds 0 to 9,
# faiths-forced and zero at 512 on seed 0 (default parameters), shipped seed 42 at 1024 (PENDING until the data root
# holds the 0.36.0 pantheon fields: the shipped values are to calibrate).
"""
GOLDEN_CASES = [("faiths-small-%d-512" % s, "faiths-small", s, 512) for s in range(10)] + \
    [("faiths-forced-0-512", "faiths-forced", 0, 512), ("zero-0-512", "zero", 0, 512),
     ("shipped-42-1024", "shipped", 42, 1024)]


def golden_text(inputs=None, geo=None, root=None):
    import time
    root = root or os.path.join(REPO, "game", "data")
    o = [GOLDEN_HEADER.rstrip("\n")]
    for name, lines in vectors().items():
        o.append("vector %s %d %s" % (name, len(lines), hashlib.sha256("".join(x + "\n" for x in lines).encode())
                                      .hexdigest()))
    o.append("streams " + " ".join(STREAMS))
    o.append("kinds " + " ".join("%d=%s" % (k, KEY[k]) for k in sorted(KEY)))
    for name, tname, seed, size in GOLDEN_CASES:
        p = os.path.join(inputs, name + ".db") if inputs else None
        g = os.path.join(geo, "geo-%d-%d.db" % (seed, size)) if geo else None
        if p and os.path.exists(p):
            o += world_case_lines(name, rows_of_db(p))
        elif g and os.path.exists(g) and (tname != "shipped" or is_036_root(root)):
            t0 = time.time()
            res = run_named(g, tname, root)
            w = Rows(res)
            t = res["_world"].pantheon.t
            bad = reader_problems(w) + violations(w, t) + replay_problems(res)
            assert not bad, (name, bad[:5])
            o += world_case_lines(name, res)
            print("%s: %d events, %.1fs" % (name, len(res["event"]), time.time() - t0), file=sys.stderr)
        else:
            o.append("case %s PENDING" % name)
    return "\n".join(o) + "\n"


# ---------------------------------------------------------------------------
# Units
# ---------------------------------------------------------------------------

class Checker(fa.Checker):
    pass


def hand_world():
    """A small hand-made world (rows only) for the reader checks: two realms, two factions, three settlements."""
    ev = []
    parts, vals, causes = [], [], []
    keys = {}
    cat = list(compiled_036())
    for k in cat:
        keys[k["key"]] = k

    def add(key, year, ps, vs=(), cs=(), settlement=0):
        e = len(ev) + 1
        k = keys[key]
        ev.append((e, year, year, k["id"], 1, 1, settlement, 0))
        for i, (r, x) in enumerate(ps, 1):
            seq = [q["seq"] for q in k["roles"] if q["role"] == r][0]
            typ = [q["type"] for q in k["roles"] if q["role"] == r][0]
            parts.append((e, i, seq, typ, x))
        for i, v in enumerate(vs, 1):
            vals.append((e, i, v))
        for c in cs:
            causes.append((e, c))
        return e
    e1 = add("cult_founded", 100, (("faction", 1), ("god", 7), ("civilization", 1), ("founder", 1), ("site", 1)),
             (1,), settlement=1)                                                              # 1
    e2 = add("cult_founded", 110, (("faction", 2), ("god", 9), ("civilization", 2), ("founder", 2), ("site", 2)),
             (2,), settlement=3)                                                              # 2
    e3 = add("cult_adopted", 120, (("faction", 1), ("god", 7), ("civilization", 1)), (), (e1,), settlement=1)   # 3
    e4 = add("cult_spread", 130, (("faction", 2), ("god", 9), ("civilization", 1), ("from", 2)), (), (e2,))      # 4
    e5 = add("cult_suppressed", 140, (("faction", 2), ("god", 9), ("civilization", 1)), (0,), (e4,))            # 5
    e6 = add("cult_hidden", 140, (("faction", 2), ("god", 9), ("civilization", 1), ("settlement", 2)), (0,), (e5,),
             settlement=2)                                                                    # 6
    e7 = add("cult_uncovered", 200, (("faction", 2), ("god", 9), ("civilization", 1), ("settlement", 2)), (1, 0), (e6,),
             settlement=2)                                                                    # 7
    e8 = add("cult_spread", 300, (("faction", 2), ("god", 9), ("civilization", 1), ("from", 2)), (), (e2,))      # 8
    e9 = add("faith_changed", 400, (("civilization", 1), ("faction", 2), ("god", 9), ("former", 1),
                                    ("former_god", 7)), (0, 0), (e3, e8), settlement=1)       # 9
    res = dict(event_kind=[(k["id"], k["key"]) for k in cat],
               event_kind_role=[(k["id"], q["seq"], q["role"], q["type"], q["min"], q["max"]) for k in cat
                                for q in k["roles"]],
               event_kind_value=[(k["id"], i + 1, v) for k in cat for i, v in enumerate(k["values"])],
               event=ev, event_participant=parts, event_value=vals, event_cause=causes, _end=999,
               civilization=[(1, "The Realm", 1, 1, 1, 1, 0, 0, None, 0), (2, "The Other", 2, 1, 1, 3, 0, 0, None, 0)],
               settlement=[(1, "Aa", 0, 0, 1, 1, 0, 0, 1, 3, 1, 500, None, 0, 0),
                           (2, "Bb", 0, 0, 1, 1, 0, 0, 1, 2, 1, 300, None, 0, 0),
                           (3, "Cc", 0, 0, 1, 2, 0, 0, 2, 2, 1, 200, None, 0, 0)],
               settlement_census=[(1, 0, 1, 3, 1, 500), (2, 0, 1, 2, 1, 300), (3, 0, 2, 2, 1, 200)],
               race=[(1, "a", "A", "As", "A", 0, 1, 1, 1, 1, 0, 1), (2, "b", "B", "Bs", "B", 2, 1, 1, 2, 1, 0, 2)],
               god=[(7, "Good", 0, 4, "the Good", 0), (9, "Bad", 2, 3, "the Bad", 0)],
               faction=[(1, "The Good Ones", 1, 1, 7, 1, 1, 100, e1, None, 0, 0, 1),
                        (2, "The Bad Ones", 1, 2, 9, 2, 2, 110, e2, None, 0, 0, 1)],
               site=[(1, "T1", 6, 1, 0, 0, 1, 1, 0, 100, e1, None, 0, 0), (2, "T2", 6, 1, 0, 0, 3, 2, 0, 110, e2, None, 0, 0)],
               relation=[(7, 1, 3, 1, "cult_in", 100, None, e1, 0), (7, 1, 3, 1, "faith_of", 120, 400, e3, e9),
                         (7, 2, 3, 1, "cult_in", 130, 140, e4, e5), (7, 2, 3, 1, "cult_in", 300, None, e8, 0),
                         (7, 2, 3, 1, "faith_of", 400, None, e9, 0), (7, 2, 3, 2, "cult_in", 110, None, e2, 0),
                         (7, 2, 4, 2, "hidden_in", 140, 200, e6, e7), (3, 1, 3, 2, "alliance", 100, None, e1, 0)])
    return res


def check_units(c):
    t = dict(p508.code_default_tuning(), **shipped())
    # 1 and 10.2
    c.eq("1 chain", (chain(8, [600, 2000], 1000), chain(1000, [4000, 4000], 1000), chain(999999, [4000], 10 ** 7)),
         (8, 1000, 1000000))
    c.eq("1 tau -1 is steady", trec(t["temper_convert_permille"], -1), 600)
    c.eq("10.2 shipped", [shipped()[f] for f in ("spread_step_max", "convert_permille", "hidden_towns_max",
                                                 "uncover_permille", "cult_spread_permille")], [2, 8, 2, 3, 20])
    c.eq("10.2 defaults", [defaults()[f] for f in FIELD_NAMES if f != "temper_convert_permille"],
         [1, 0, 1000, 0, 0, 0, 0, 0, 0, 0, 0, 50])
    c.eq("10.2 shipped passes", tuning_messages(shipped()), [])
    c.eq("10.2 defaults pass", tuning_messages(defaults()), [])
    c.eq("10.2 absent fields are their defaults", tuning_messages({}), [])
    c.eq("10.2 bounds", tuning_messages(dict(shipped(), spread_step_max=0, uncover_min_years=0)),
         ["spread_step_max 0 outside [1, 16]", "uncover_min_years 0 outside [1, 10000]"])
    c.eq("10.2 record shape", tuning_messages(dict(shipped(), temper_convert_permille={"steady": 1})),
         ["temper_convert_permille is not a temper record"])
    c.eq("10.2 record bounds", tuning_messages(dict(shipped(), temper_convert_permille=dict(
        zip(TEMPERS, (1000, 4001, 0, 0, 0))))), ["temper_convert_permille.warlike 4001 outside [0, 4000]"])
    c.eq("10.2 pantheon_hidden", tuning_messages(dict(shipped(), hidden_permille=5, hidden_towns_max=0)),
         ["hidden_permille 5 needs hidden_towns_max above 0"])
    c.eq("10.2 pantheon_hidden off at 0", tuning_messages(dict(shipped(), hidden_permille=0, hidden_towns_max=0)), [])
    # 4
    c.eq("4 spread T4", spread_p(20, 1000), 20)
    c.eq("4 spread Q4", (spread_p(20, 500, 7), spread_p(20, 1000, 60)), (70, 1000))
    c.eq("4 link list: partner before vassal", link_list([(3, 11)], 3, [], lambda x: 50, 1), [(3, 11)])
    c.eq("4 link list: vassal_faith 0", link_list([(3, 11)], 4, [2], lambda x: 50, 0), [(3, 11)])
    c.eq("4 link list: vassal_faith 1", link_list([(3, 11)], 4, [2], lambda x: 50 + (x or 0), 1),
         [(2, 52), (3, 11), (4, 50)])
    c.eq("4 an origin alliance's event 0 stays", link_list([(5, 0)], 0, [], lambda x: 1, 1), [(5, 0)])
    # 5.1, 5.2
    c.eq("5.1 adopt with lean", (adopt_p(dict(t, adopt_permille=15), 1000, False),
                                 adopt_p(dict(t, adopt_permille=15), 1000, True),
                                 adopt_p(dict(t, adopt_permille=15), 1500, True, 9)), (15, 30, 396))
    c.eq("5.2 convert", (convert_p(t, 0, False), convert_p(t, 3, True), convert_p(t, -1, False, 3)), (4, 20, 12))
    c.eq("5.2 conditions", [convert_eligible(t, *a) for a in (
        (0, 2, False, 2000, 0, True, 500, 0), (2, 2, False, 2000, 0, True, 500, 0), (1, 2, True, 2000, 0, True, 500, 0),
        (1, 2, False, 2000, 1801, True, 500, 0), (1, 2, False, 2000, 1800, False, 500, 0),
        (1, 2, False, 2000, 1800, True, 99, 0), (1, 2, False, 2000, 1800, True, 100, 51),
        (1, 2, False, 2000, 1800, True, 100, 50))], [1, 1, 1, 2, 3, 4, 4, 0])
    # 6, 7.2, 11.1
    c.eq("6 town order", town_order([(1, 100), (2, 300), (3, 300), (4, 50)], [4, 1]), [4, 1, 2, 3])
    c.eq("6 temple towns not candidates are skipped", town_order([(1, 5)], [9, 1, 1]), [1])
    c.eq("7.2 uncover", (uncover_p(t, -1), uncover_p(t, 1), uncover_p(t, 2, 400)), (3, 4, 400))
    c.eq("11.1 tellings", (telling_hidden(4, 5), telling_changed(1, 1), telling_uncovered(3, 3)), (0, 2, 0))
    # catalogue and data
    cat = compiled_036()
    c.eq("11.1 kinds 129 to 131", [(k["id"], k["key"], [q["role"] for q in k["roles"]], k["values"]) for k in cat[128:]],
         [(129, "cult_hidden", ["faction", "god", "civilization", "settlement"], ["telling"]),
          (130, "faith_changed", ["civilization", "faction", "god", "former", "former_god", "site"],
           ["overlord", "telling"]),
          (131, "cult_uncovered", ["faction", "god", "civilization", "settlement", "site"], ["telling", "refuge"])])
    c.eq("11.1 site 0-1", [(q["min"], q["max"]) for q in cat[129]["roles"]][-1], (0, 1))
    rr = dict((k, tp) for k, _s, tp in report_rows_036([("cult_spread", 25, "x"), ("divine_curse", 60,
                                                         "{@causes:sacked=a|Angered by |, }{god}"),
                                                        ("artifact_made", 45, "{@causes:war_declared=w|In |, }x")]))
    c.eq("11.2 106 template", rr["cult_spread"], TEMPLATES[106])
    c.eq("11.2 acts' cause word", rr["divine_curse"], "{@causes:sacked=a,faith_changed=a faith forsaken,cult_uncovered=its faithful driven out|Angered by |, }"
                                                      "{god}")
    c.eq("8 artifact_made's word", rr["artifact_made"], "{@causes:war_declared=w,faith_changed=a faith embraced|In |, }x")
    c.eq("11.2 rows appended", [k for k, _s, _t in report_rows_036([])], ["cult_hidden", "faith_changed",
                                                                          "cult_uncovered"])
    # fixtures
    ft = fixture_tunings()
    c.eq("10.2 faiths-small edits", {k: ft["faiths-small"][k] for k in FAITHS_SMALL_EDITS}, FAITHS_SMALL_EDITS)
    c.ok("10.2 faiths-small keeps pantheon-small's spread", "cult_spread_permille" not in ft["faiths-small"])
    c.eq("10.2 zero", (ft["zero"]["cult_spread_permille"], ft["zero"]["convert_permille"], ft["zero"]["hidden_permille"],
                       ft["zero"]["spread_step_max"]), (6, 0, 0, 1))
    for n, tt in ft.items():
        c.eq("fixture %s passes 10.2" % n, tuning_messages({k: v for k, v in tt.items() if k in FIELD_NAMES}), [])
    # rows: the hand world passes, then each check on one corruption
    res = hand_world()
    w = Rows(res)
    c.eq("12.2 hand world passes", reader_problems(w), [])
    c.eq("15 hand world invariants", violations(w, dict(shipped(), cult_return_years=0)), [])
    c.eq("13.1 stats of the hand world", stats_of_tables(w),
         [("faiths_changed", 1), ("faiths_changed_overlord", 0), ("faiths_adopted_overlord", 0),
          ("spreads_by_vassal_link", 0), ("spreads_max_per_faith", 2), ("cults_gone_under", 1),
          ("suppressions_gone_under", 1), ("cults_uncovered", 1), ("hidden_presences_at_end", 0),
          ("religions_at_end", 1), ("realms_with_faith_at_end", 1), ("uncovered_refuges", 0), ("uncovered_joined", 0),
          ("uncovered_scattered", 1), ("refuges_at_end", 0)])
    c.eq("13.1 faith line with then", faith_line(w, 1),
         "  faith: fa1 The Good Ones since 120 e3, then fa2 The Bad Ones since 400 e9")
    c.eq("13.2 words", [following_word_at(w, k, y) for k, y in ((1, 99), (1, 150), (1, 450), (2, 450))], [0, 1, 2, 1])
    c.eq("13.2 worship", [worship_at(w, 2, 1, y) for y in (129, 130, 140, 300, 400)], [0, 1, 0, 1, 2])
    c.eq("13.2 hidden_at edges", [hidden_at(w, 2, y) for y in (139, 140, 199, 200)], [[], [2], [2], []])
    c.eq("13.2 hidden_places_at", hidden_places_at(w, 2, 150), [2])
    c.eq("13.2 dump", dump_lines(w, 150), ["hidden 2 2 140"])
    blk = faiths_block(w, "full")
    c.eq("13.1 [faiths] head", blk[1], "faiths: 2 (religions 1, cults 1, hidden 0, ended 0); realms with a faith at E 1; "
                                       "hidden in 0 settlements at E; faiths changed 1; uncovered 1")
    c.ok("13.1 religion of / cult in", "religion of c1 The Realm since 400" in blk[3] and "; cult in c2 The Other"
         in blk[3] and "; spread 2: c1 The Realm 130, c1 The Realm 300" in blk[3])

    def corrupt(label, edit, want):
        r2 = copy.deepcopy(res)
        edit(r2)
        got = reader_problems(Rows(r2), first=True)
        c.eq("12.2 %s" % label, got, [want])

    def rel_edit(match, new):
        def f(r2):
            r2["relation"] = [new(q) if match(q) else q for q in r2["relation"]]
        return f
    corrupt("F1", rel_edit(lambda q: q[4] == "hidden_in", lambda q: q[:7] + (5,) + q[8:]),
            "corrupt table 'relation': row (7, 2, 4, 2, hidden_in, 140): hidden_in since_event 5 is not a cult_hidden "
            "of the pair")
    corrupt("F5", lambda r2: r2.__setitem__("faction", [r2["faction"][0], (2, "The Bad Ones", 1, 2, 9, 2, 2, 110, 2,
                                                                          150, 5, 1, 3)]),
            "corrupt table 'relation': row (7, 2, 4, 2, hidden_in, 140): hidden_in of an ended faction fa2")
    corrupt("F6", rel_edit(lambda q: q[4] == "faith_of" and q[1] == 1, lambda q: q[:7] + (1,) + q[8:]),
            "corrupt table 'relation': row (7, 1, 3, 1, faith_of, 120): faith_of since_event 1 or until_event 9 does "
            "not fit")
    corrupt("F3", lambda r2: r2.__setitem__("event_cause", [x for x in r2["event_cause"] if x[0] != 6] + [(6, 4)]),
            "corrupt table 'event': row 6: cult_hidden and its cause disagree")
    corrupt("F4", lambda r2: r2.__setitem__("event_cause", [x for x in r2["event_cause"] if x[0] != 7] + [(7, 5)]),
            "corrupt table 'event': row 7: cult_uncovered does not close its hiding")
    corrupt("F7", lambda r2: r2.__setitem__("event_cause", [x for x in r2["event_cause"] if x != (9, 8)]),
            "corrupt table 'event': row 9: faith_changed and its rows disagree")
    corrupt("F7 overlord", lambda r2: r2.__setitem__("event_value", [(9, 1, 1) if x == (9, 1, 0) else x
                                                                     for x in r2["event_value"]]),
            "corrupt table 'event': row 9: faith_changed and its rows disagree")
    corrupt("F9", lambda r2: r2.__setitem__("event_value", [(7, 2, 1) if x == (7, 2, 0) else x
                                                            for x in r2["event_value"]]),
            "corrupt table 'event': row 7: cult_uncovered e7 and its refuge disagree")
    # a refuge (r2): e7 with refuge 1 at site 3
    r4 = copy.deepcopy(res)
    r4["event_value"] = [(7, 2, 1) if x == (7, 2, 0) else x for x in r4["event_value"]]
    r4["event_participant"].append((7, 5, 5, SITE, 3))
    r4["site"].append((3, "Camp", 7, 1, 5, 5, 0, 1, 0, 200, 7, None, 0, 0))
    c.eq("12.2 F9 a new refuge passes", reader_problems(Rows(r4)), [])
    c.eq("13.1 refuge stats", dict(stats_of_tables(Rows(r4)))["refuges_at_end"], 1)
    c.eq("13.1 refuge tail", site_tail(Rows(r4), Rows(r4).site[3]), "refuge of the faithful of The Bad Ones (fa%d), "
         "driven from Bb (s2)" % Rows(r4).one(Rows(r4).site[3][10], "faction"))
    c.ok("13.1 refuge at", "; refuge at si3 Camp since 200" in faiths_block(Rows(r4))[3])
    r5 = copy.deepcopy(r4)
    r5["site"][-1] = (3, "Camp", 7, 1, 5, 5, 0, 1, 0, 200, 7, 300, 8, 7)
    c.eq("12.2 F10", reader_problems(Rows(r5), first=True),
         ["corrupt table 'site': row 3: refuge si3 does not end with its faction"])
    # a true F2 (two rows of one pair in force in one year, the second well formed)
    r2 = copy.deepcopy(res)
    k = {x["key"]: x for x in compiled_036()}
    r2["event"].append((10, 150, 150, 129, 1, 1, 2, 0))
    r2["event_participant"] += [(10, 1, 1, FACTION, 2), (10, 2, 2, GOD, 9), (10, 3, 3, CIV, 1), (10, 4, 4, SETTLEMENT, 2)]
    r2["event_value"].append((10, 1, 2))
    r2["event_cause"].append((10, 5))
    r2["relation"].append((7, 2, 4, 2, "hidden_in", 150, None, 10, 0))
    del k
    c.eq("12.2 F2", reader_problems(Rows(r2), first=True),
         ["corrupt table 'relation': row (7, 2, 4, 2, hidden_in, 150): hidden_in rows overlap for fa2 in s2 in 150"])
    # 15 on corruptions
    c.ok("15 item 4 convert_min_years", any(x.startswith("4: c1 changed its faith after 280 years") for x in violations(
        w, dict(shipped(), convert_min_years=300, cult_return_years=0))))
    c.ok("15 item 5 the return bar", any(x.startswith("5: e8: fa2 back in c1") for x in violations(
        w, dict(shipped(), cult_return_years=1500))))
    c.ok("15 item 6 the age", any(x.startswith("6: e7: the hiding is 60 years old") for x in violations(
        w, dict(shipped(), uncover_min_years=100, cult_return_years=0))))
    c.ok("15 item 3 the cap", any(x.startswith("3: e5 drove") for x in violations(
        w, dict(shipped(), hidden_towns_max=0, cult_return_years=0))))


def cmd_units(argv):
    c = Checker()
    check_units(c)
    print("%d checks, %d failures" % (c.count, c.failures))
    return 1 if c.failures else 0


def cmd_fixtures(argv):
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


def _opt(argv, name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


def _paths(argv):
    skip = {argv[i + 1] for i, a in enumerate(argv) if a in ("--data", "--tuning") and i + 1 < len(argv)}
    return [a for a in argv if not a.startswith("--") and a not in skip]


def cmd_check_world(argv):
    root = _opt(argv, "--data", os.path.join(REPO, "game", "data"))
    tname = _opt(argv, "--tuning", "shipped")   # FA-05 16.3 item 35
    bad = 0
    for path in _paths(argv):
        res = rows_of_db(path)
        w = Rows(res)
        t = dict(p508.code_default_tuning(), **tuning_named(tname, root_pantheon_036(root)))
        probs = reader_problems(w) + violations(w, t)
        if "--replay" in argv:
            rep = run_named(path, tname, root)
            for tb in fa.I0_HISTORY_TABLES:
                a = [tuple(x) for x in res.get(tb, [])]
                b = [tuple(None if x == -1 else x for x in r) for r in rep.get(tb, [])]
                a = [tuple(None if x == -1 else x for x in r) for r in a]
                if a != b:
                    i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
                    probs.append("replay: table %s differs at row %d: file %s, replay %s" % (
                        tb, i, a[i] if i < len(a) else None, b[i] if i < len(b) else None))
            probs += replay_problems(rep)
        if "--i0" in argv:
            diff, drawn = i0_differences(path, root)
            probs += ["I0: %s" % d for d in diff]
            probs += ["I0: %s drawn %d times" % (s, n) for s, n in sorted(drawn.items()) if n]
        print("%s %s: %d problems; %s" % (path, tname, len(probs), " ".join("%s=%d" % kv for kv in stats_of_tables(w))))
        for p in probs[:40]:
            print("  problem: %s" % p)
        bad += len(probs)
    return 1 if bad else 0


def cmd_replay(argv):
    import time
    root = _opt(argv, "--data", os.path.join(REPO, "game", "data"))
    tname = _opt(argv, "--tuning", "faiths-small")
    bad = 0
    for path in _paths(argv):
        t0 = time.time()
        res = run_named(path, tname, root)
        w = Rows(res)
        probs = reader_problems(w) + violations(w, res["_world"].pantheon.t) + replay_problems(res)
        print("%s %s: %d events in %.1fs; %s; draws %s" % (path, tname, len(res["event"]), time.time() - t0, " ".join(
            "%s=%d" % kv for kv in stats_of_tables(w)), res["_world"].pantheon.draws))
        for p in probs[:40]:
            print("  problem: %s" % p)
        bad += len(probs)
    return 1 if bad else 0


def cmd_golden(argv):
    dest = argv[0] if argv and not argv[0].startswith("--") else GOLDEN
    text = golden_text(_opt(argv, "--inputs"), _opt(argv, "--geo"), _opt(argv, "--data"))
    if dest == "-":
        sys.stdout.write(text)
    else:
        with open(dest, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        print("wrote %s" % dest)
    return 0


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
    if cmd == "replay":
        return cmd_replay(rest)
    if cmd == "golden":
        return cmd_golden(rest)
    if cmd == "readings":
        print(READINGS)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.modules.setdefault("fa_02_faiths_reference", sys.modules["__main__"])
    sys.exit(main(sys.argv[1:]))
