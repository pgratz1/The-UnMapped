#!/usr/bin/env python3
"""Reference of P5-11a "Artifact follow-ups" (docs/specs/p5-11a-artifact-followups.md r1, generator 0.32.0, schema 15,
history report format v13), written by the test writer from the spec alone (lead rulings L-1 to L-10 as recommended),
without the engineer's branch.

The rules run inside the 0.31.0 chain at version 0.32.0 (conflict flag `p511a`, p3_conflict_reference.FLAGS_032):
  - 5 the sight test and the casting-out: hooks in p5_11_artifacts_reference.Artifacts (ruler_periods, the bearers'
    pass) call ruler_test and bearer_test below; FiguresSubsystem::cast_out, reign_permille, spoils_permille_drawn and
    the ReignBrief / Brief fields of 12.1 are in p5_06_figures_reference;
  - 4 C3 in p3_conflict_reference's fall (sack_term), C4 and C5 in p5_04_alliances_reference's spoils (spoils_cause),
    C6 in its betrayal (betrayal_cause); C1 and C2 as 0.31.0;
  - 6.1 the epithets, 6.3 the template and 9's fields: data (p3_data_reference KINDS_032, history_032 with the listing
    worldgen/tests/data/artifacts/spec-p511a/additions.toml while a root lacks them); 6.3 the value gift: gift_of;
  - 6.2 the epithet rule: p3_engine_reference.render (RENDER_R32) with view_from_rows' epithet_event;
  - 10 kind 119 and 111's gift: p3_engine_reference KINDS_032;
  - 8 report v13: the blocks below (artifacts_block, realm_line, figure_deeds, reign_tag), read by
    p3_report_reference (V13), which also groups the chronicle lines of 8.3.

Commands (from the repository root):
  python3 -B worldgen/tests/reference/p5_11a_followups_reference.py units          formulas, data, templates
  python3 -B worldgen/tests/reference/p5_11a_followups_reference.py fixtures [--quick]
                         artifacts-small-a (4.6 + 9) on the conflict stress geographies: 13, the paths, I3, I4
  python3 -B worldgen/tests/reference/p5_11a_followups_reference.py check-world DB [DB ...] [--data ROOT]
  python3 -B worldgen/tests/reference/p5_11a_followups_reference.py golden [PATH|-] [--inputs DIR]
                         worldgen/tests/golden/p5-11a-followups.txt (the events 119 and the stats of 8.7)
  python3 -B worldgen/tests/reference/p5_11a_followups_reference.py golden-p511 [PATH|-] [--inputs DIR]
                         p5-11-artifacts.txt re-recorded at 0.32.0 (integration)
  python3 -B worldgen/tests/reference/p5_11a_followups_reference.py readings
"""

import copy
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import core_reference as cr  # noqa: E402,F401
import p3_engine_reference as pe  # noqa: E402
import p3_names_reference as pnr  # noqa: E402
import p3_data_reference as pdr  # noqa: E402
import p5_11_artifacts_reference as p511  # noqa: E402

VERSION = "0.33.0"
SCHEMA = 15
HEADER = "# worldgen history v13"
STREAM = "hist.artifacts.cast_out"     # 2: stream 130, after hist.artifacts.corrupt_bearer
STREAM_COUNT = 130
K119 = "artifact_cast_out"
KIND_119 = 119
GOLDEN = os.path.join(pe.REPO, "worldgen", "tests", "golden", "p5-11a-followups.txt")
RULER, GENERAL, HERO = 1, 3, 4
WARLIKE, GRASPING = 1, 3
TEMPERS = ("steady", "warlike", "peaceable", "grasping", "just")   # codes 0 to 4
TEMPER_WORD = dict(enumerate(TEMPERS))
EVIL = 2
KEPT, BORNE, HOARDED, LOST, BURIED, ENSHRINED = 1, 2, 3, 4, 5, 6
CIV, REGION, FIGURE, GOD, ARTIFACT = 3, 5, 6, 2, 10
CORRUPTED_TEXT = {RULER: "the Dark", GENERAL: "the Butcher", HERO: "the Forsworn"}
CAST_TEXT = {RULER: "the Wise", GENERAL: "the Unbowed", HERO: "the Steadfast"}
ROLE_WORD = {RULER: "ruler", GENERAL: "general", HERO: "hero"}
SUMMARY_ARTIFACTS_MAX = 8
REALM_PART_MAX = 4
STATS_KEYS = ("artifacts_cast_out", "cast_out_by_rulers", "cast_out_by_generals", "cast_out_by_heroes",
              "cast_out_after_corruption", "corruption_chain_max", "corruptions_cited", "sacks_by_corrupted_rulers",
              "spoils_by_corrupted", "betrayals_by_corrupted",
              "battles_by_butchers")   # 8.7, in this order; the last is lead ruling L-11's
BATTLE_KEYS = ("battle", "battle_at_pass", "allied_battle", "battle_led")   # L-11: battles cite a Butcher's 118
CITING_KEYS = ("war_declared", "sacked", "spoils_withheld", "spoils_shared", "alliance_betrayed")
GROUP_KINDS = ("artifact_taken", "artifact_hoarded", "artifact_recovered")   # 8.3 (L-7)
# 4.6 + 9: artifacts-small gains these (both outcomes of the test and C3 occur)
SMALL_EDITS = dict(cast_out_permille=dict(ruler=500, general=500, hero=500), cast_max_permille=1000,
                   corrupt_ruler_sack_permille=1000)

READINGS = """\
B-R1 (6.3) Withdrawn at integration (P11a-R2, the engineer's R11a-1): the shipped 0.31.0 map has no words for
     tower_founded and book_written and 6.3 says the wording above is no change to them, so the data (game/data and
     both fixture roots) leave them out and a staff's line keeps no `In answer to`; the listing's literal map is the
     spec's text only.
B-R2 (5.3) height_cell as built (P5-02 6.6.1, MonstersSubsystem::height / taken()): the cells of every settlement
     (ruins included) and of every open site but mines are taken; 5.3's paraphrase "not taken by a standing
     settlement or open site" is read as that function (finding S2).
B-R3 (5.3) The seed-cell fallback's settlement is the smallest-id standing settlement on the cell (5.3 says "the
     standing settlement"; two cannot stand on one cell); its site the smallest-id open site of any kind.
B-R4 (6.1) figures_epithet_deed_first reports the first entry, in list order, of deed corrupted or cast_out that does
     not lead its role (an entry of another deed or a cast_out before it) or whose min or substantial is not 1; <k> is
     that entry's index in the whole list (finding S3: 6.1 does not say which entry's index is meant).
B-R5 (8.6) A figure's deeds `corrupted by ar<id> <name>` (events 117 and 118, in event id order) come first, then
     `cast out ar<id> <name>` (events 119, in event id order), after the blight (P5-11's place). Settled at
     integration as P11a-R3 (the engine's order; the reference first listed both kinds together in id order).
B-R6 (8.6) The reign tag applies to the [figures] lines only; the realm block's rulers list (`reign <n>, <temper>`)
     is unchanged (finding S4: 8.6 does not name it).
B-R7 (8.4) The summary rank 0 "sub-ordered by its events 117 to 119 descending": the number of events 117, 118 and
     119 of the artifact, larger first, before the existing key.
B-R8 (8.3) A group's sentence: the first event's sentence with the first event's artifact span replaced by the
     joined names; the artifact span of each event is found from the linked render's artifact link.
B-R9 (13 item 5, 4) "in force at the sack's step" from rows: an event 117 of the taker, before the sack, whose
     ruled row and kept holding are still open after the sack (closed by a later event, or not at all). A corruption
     whose holding closed in the sack's year before it may or may not be lifted yet (the lifting ends each pass), so
     rows neither require nor refuse its citation then; the replay is exact.
B-R10 (13 item 3) The replay of stream 130 is this reference's (its tables equal the engine's through the golden
     lines); rows cannot give a quiet step's period year, so check-world checks 3 only as "every 119 is the first
     test of its pair" (items 2 and 3 on rows).
B-R11 (17) The events 119 and the ten stats of 8.7 are in their own golden file p5-11a-followups.txt (the C++ test of
     p5-11-artifacts.txt compares its stat list exactly); p5-11-artifacts.txt itself is re-recorded at 0.32.0 by
     `golden-p511`.
B-R12 (5.4, 11 item 5) The bearer's figure.civ is read at E (rows); a figure does not change realm.
P11a-R1 (integration; lead ruling L-11) The Butcher's toll (butcher_toll): the dead without the rule are the loser's
     dead after P3-06 24.5's toll spread; a general counts by his bearer_corrupted whether or not he still bears the
     artifact; only the winning principal's general counts (allies field no general); the rise never lowers the dead.
     corruptions_cited also counts the battle kinds' citations; stat battles_by_butchers last.
P11a-R4 (integration; 13 item 5, B-R9) A falling refuge's sack (P3-06 20.1, cited by a refugees_settled) has no sack
     chance for C3's term to sway: it cites no corruption, and the row check does not ask it to.
"""


def _pcr():
    import p3_conflict_reference as pcr
    return pcr


def _p506():
    import p5_06_figures_reference as p506
    return p506


# ---------------------------------------------------------------------------
# Formulas (5.2, 6.3, 8.3), each as the spec writes it
# ---------------------------------------------------------------------------

def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def q_ruler(t, temper, reign_pm):
    """5.2: cast_out_permille.ruler + cast_temper_permille[tau] + (reign_permille >= long ? reign : 0), clamped."""
    q = t["cast_out_permille"]["ruler"] + t["cast_temper_permille"][TEMPERS[temper]] + (
        t["cast_reign_permille"] if reign_pm >= t["cast_reign_long_permille"] else 0)
    return clamp(q, 0, t["cast_max_permille"])


def q_bearer(t, role, skill, slew_might):
    """5.2: a general's skill bonus, a hero's slayer bonus, clamped."""
    if role == GENERAL:
        q = t["cast_out_permille"]["general"] + (t["cast_skill_permille"] if skill >= t["cast_skill_min"] else 0)
    else:
        q = t["cast_out_permille"]["hero"] + (t["cast_slayer_permille"] if slew_might > 0 else 0)
    return clamp(q, 0, t["cast_max_permille"])


def reign_permille(year, start, generation):
    """12.1: max(0, year - start) x 1000 div generation."""
    return max(0, year - start) * 1000 // generation


def gift_of(maker_kind, god_camp):
    """6.3: 1 for maker_kind 1 to 3; 2 a god not of camp 2; 3 an evil god."""
    if maker_kind != 4:
        return 1
    return 3 if god_camp == EVIL else 2


def join_names(xs):
    """8.3: A and B; A, B and C; n >= 4: A, B and <n - 2> more."""
    if len(xs) >= 4:
        return "%s, %s and %d more" % (xs[0], xs[1], len(xs) - 2)
    if len(xs) == 1:
        return xs[0]
    return ", ".join(xs[:-1]) + " and " + xs[-1]


def epithet_deed_first_messages(entries):
    """6.1 figures_epithet_deed_first (reading B-R4): for each role, its corrupted and cast_out entries lead it,
    corrupted before cast_out, each with min 1 and substantial 1."""
    out = []
    seen = {}
    for k, e in enumerate(entries):
        r = e["role"]
        before = seen.setdefault(r, [])
        if e["deed"] in ("corrupted", "cast_out"):
            allowed = ("corrupted",) if e["deed"] == "cast_out" else ()
            if any(d not in allowed for d in before) or e["min"] != 1 or e["substantial"] != 1:
                out.append("epithets[%d]: deed %s must lead its role with min 1 and substantial 1" % (k, e["deed"]))
        before.append(e["deed"])
    return out


def tuning_messages(t):
    """9: the nine fields' bounds (the reference's form; the loader's message words are its own)."""
    out = []
    for n_, lo, hi in pdr.ARTIFACTS_FIELDS_032:
        if not lo <= t[n_] <= hi:
            out.append("%s %d outside [%d, %d]" % (n_, t[n_], lo, hi))
    for r in pdr.CAST_ROLES_032:
        if not 0 <= t["cast_out_permille"][r] <= 1000:
            out.append("cast_out_permille.%s %d outside [0, 1000]" % (r, t["cast_out_permille"][r]))
    for x in pdr.CAST_TEMPERS_032:
        if not -1000 <= t["cast_temper_permille"][x] <= 1000:
            out.append("cast_temper_permille.%s %d outside [-1000, 1000]" % (x, t["cast_temper_permille"][x]))
    return out


# ---------------------------------------------------------------------------
# The replay hooks (4, 5.5): called by the 0.31.0 chain when the conflict flag p511a is on
# ---------------------------------------------------------------------------

def _t(A):
    return A.t


def ruler_test(A, c, a, tj):
    """5.5 rulers: at a successful draw of a kept exposure (u < p) of a by c at period year tj. True when the ruler
    casts a out (the corruption is not written)."""
    t, w, fv = A.t, A.w, A.w.figures
    if t.get("cast_max_permille", 0) <= 0 or not fv.t["name_rulers"]:
        return False
    R = fv.reign_brief(c)
    key = (0, a["id"], c, R["number"])
    if key in A.cast_tested:
        return False
    A.cast_tested.add(key)
    u = _p506().pick(pnr.draw(w.keys[STREAM], tj, a["id"], c, R["number"]), 1000)
    q = q_ruler(t, R["temper"], fv.reign_permille(c, tj))
    if _pcr().FLAGS.get("p511b", False):   # P5-11b 5.3: the rising sight
        q = __import__("p5_11b_dark_deed_reference").q_ruler(t, R["temper"], fv.reign_permille(c, tj), A, a["id"])
    A.log.append((w.year, "sight ruler", a["id"], c, R["number"], tj, u, q))
    if u < q:
        cast_out_of(A, c, a, RULER, R["figure"])
        return True
    return False


def bearer_test(A, a, f, B, tj):
    """5.5 bearers: at a successful draw (u < corrupt_bearer_permille) of a borne by f at period year tj."""
    t, w = A.t, A.w
    if t.get("cast_max_permille", 0) <= 0:
        return False
    key = (1, a["id"], f, 0)
    if key in A.cast_tested:
        return False
    A.cast_tested.add(key)
    u = _p506().pick(pnr.draw(w.keys[STREAM], tj, a["id"], f, 0), 1000)
    q = q_bearer(t, B["role"], B["skill"], B["slew_might"])
    if _pcr().FLAGS.get("p511b", False):   # P5-11b 5.3: the rising sight
        q = __import__("p5_11b_dark_deed_reference").q_bearer(t, B["role"], B["skill"], B["slew_might"], A, a["id"])
    A.log.append((w.year, "sight bearer", a["id"], f, tj, u, q))
    if u < q:
        cast_out_of(A, B["civ"], a, B["role"], f)
        return True
    return False


def cast_place(A, c):
    """5.3: (region, settlement, site, x, y) of a casting-out by c."""
    w = A.w
    R = w.stl(A.seat[c])["region"] if A.civ_alive(c) and A.seat.get(c, 0) else w.civ(c)["home_region"]
    cell = w.monsters.height(R)
    if cell is not None:
        return (R, 0, 0, cell[0], cell[1]), "height"
    x, y = A.seed_cell(R)
    st = min([s["id"] for s in w.settlements if (s["x"], s["y"]) == (x, y) and w.standing(s)] or [0])
    si = min([s["id"] for s in w.monsters.sites if (s["x"], s["y"]) == (x, y) and s["ending"] == 0] or [0])
    return (R, st, si, x, y), "seed"


def cast_out_of(A, c, a, role, f):
    """5.5 cast_out_of: the place, the figure (a ruler's next figure id when the reign is unnamed), event 119, the
    move to lost at the place, FiguresSubsystem::cast_out."""
    w = A.w
    place, how = cast_place(A, c)
    if role == RULER and not f:
        f = w.figures.next_figure_id()
    h = a["h"][-1]
    causes = {h["event"], a["made_event"]}
    if A.last_corrupt.get(a["id"]):
        causes.add(A.last_corrupt[a["id"]])
    e = w.append(K119, region=place[0], settlement=0,
                 participants=(("artifact", ARTIFACT, a["id"]), ("civilization", CIV, c), ("god", GOD, a["god"]),
                               ("figure", FIGURE, f)), values=(role,), causes=tuple(sorted(causes)))
    A.move(a, LOST, REGION, place[0], place, e)
    w.figures.cast_out(f, c, e)
    A.log.append((w.year, "cast out", a["id"], c, f, role, e, how))


def sack_term(w, x):
    """4 C3: (the event 117 cited, the term) when the taker x has a warlike corruption in force and the term > 0."""
    term = w.artifacts.t.get("corrupt_ruler_sack_permille", 0)
    R = w.figures.reign_brief(x)
    if R["corrupt_event"] and R["corrupt_temper"] == WARLIKE and term > 0:
        return R["corrupt_event"], term
    return 0, 0


def spoils_cause(w, W, granted):
    """4 C4, C5: the principal's corruption in force when s = spoils_permille - spoils_permille_drawn has the sign of
    the outcome (s < 0 withheld, s > 0 shared)."""
    fv = w.figures
    if fv is None:
        return 0
    R = fv.reign_brief(W)
    if not R["corrupt_event"]:
        return 0
    s = fv.spoils_permille(W) - fv.spoils_permille_drawn(W)
    return R["corrupt_event"] if (granted and s > 0) or (not granted and s < 0) else 0


def butcher_toll(w, g, dead_l, f_l):
    """Lead ruling L-11 (proposals.md, "P5-11a calibration", 2026-11-29), the Butcher gives no quarter: when the
    winning side's general g carries a bearer_corrupted event, the defeated side's dead rise by corrupt_battle_permille
    of the dead computed without it (dead_l: after the toll spread of P3-06 24.5), never above the defeated force f_l,
    and the battle cites that event. Returns (the event cited or 0, the loser's dead). Readings (P11a-R1): a general
    counts whether or not he still bears the artifact; only the winning principal's general counts (allies field
    none); a rise never lowers the dead (when the spread put them above f_l they stay)."""
    pm = w.artifacts.t.get("corrupt_battle_permille", 0)
    e = w.artifacts.corrupted_event(g) if g and pm > 0 else 0
    if not e:
        return 0, dead_l
    return e, dead_l + min(dead_l * pm // 1000, max(0, f_l - dead_l))


def betrayal_cause(w, a, vals):
    """4 C6: motive 0 with a corruption in force on the betrayer, tau' = 3 and tau != 3."""
    fv = w.figures
    if fv is None or not vals or vals[0] != 0:
        return 0
    R = fv.reign_brief(a)
    if R["corrupt_event"] and R["corrupt_temper"] == GRASPING and R["temper"] != GRASPING:
        return R["corrupt_event"]
    return 0


# ---------------------------------------------------------------------------
# Rows: the reader checks of 11 and 6.3, the invariants of 13, the stats of 8.7
# ---------------------------------------------------------------------------

def epithet_events(r):
    """6.2 HistoryView::epithet_event: {figure: e} for the figures with a stored epithet."""
    out = {}
    cor, cast = {}, {}
    for e in r.of("bearer_corrupted"):
        f = r.one(e, "figure")
        cor[f] = min(cor.get(f, e), e)
    for e in r.of("artifact_corrupted"):
        f, _q = p511.ruled_at(r, r.one(e, "civilization"), e)
        if f:
            cor[f] = min(cor.get(f, e), e)
    for e in r.of(K119):
        f = r.one(e, "figure")
        cast[f] = min(cast.get(f, e), e)
    for f, fr in r.fig.items():
        if not fr[2]:
            continue
        if f in cor:
            out[f] = cor[f]
        elif f in cast:
            out[f] = cast[f]
    return out


def closed_by(r, a, e):
    for h in r.hold.get(a, []):
        if h[13] == e:
            return h
    return None


def opened_by(r, a, e):
    for h in r.hold.get(a, []):
        if h[12] == e:
            return h
    return None


def corruptions_of(r, a, below=None):
    return sorted(e for k in ("artifact_corrupted", "bearer_corrupted") for e in r.of(k)
                  if r.one(e, "artifact") == a and (below is None or e < below))


def reader_problems(res):
    """11 items 1 to 6 (after 118's; events ascending) and 6.3's gift check (after 111's), each `corrupt table
    'event': row <k>: <reason>`."""
    r = p511.R(res)
    out = []
    W = res.get("_map_size")
    for e in r.of("artifact_made"):
        a = r.one(e, "artifact")
        art = r.arts.get(a)
        mk = r.val(e, "maker_kind")
        g = r.one(e, "god")
        want = gift_of(mk, r.god.get(g, (0, "", -1))[2] if g else -1)
        if r.val(e, "gift") != want:
            out.append("corrupt table 'event': row %d: artifact_made gift %s does not match maker_kind and the god's "
                       "camp" % (e, r.val(e, "gift")))
        del art
    for e in r.of(K119):
        pre = "corrupt table 'event': row %d: " % e
        a, c, g, f, y = r.one(e, "artifact"), r.one(e, "civilization"), r.one(e, "god"), r.one(e, "figure"), r.year(e)
        role = r.val(e, "role")
        fr = r.fig.get(f)
        if role not in (1, 3, 4) or fr is None or fr[3] != role:
            out.append(pre + "artifact_cast_out role %s is not the figure's" % role)
        art = r.arts.get(a)
        if art is None or g != art[6] or r.god.get(g, (0, "", -1))[2] != EVIL:
            out.append(pre + "artifact_cast_out: ar%d is not of an evil god" % a)
        h0 = closed_by(r, a, e)
        if h0 is None or not ((role == 1 and h0[4] == KEPT and h0[6] == c) or
                              (role in (3, 4) and h0[4] == BORNE and h0[6] == f)):
            out.append(pre + "artifact_cast_out: ar%d not held by c%d or f%d before e%d" % (a, c, f, e))
        h1 = opened_by(r, a, e)
        ok = h1 is not None and h1[4] == LOST and h1[5] == REGION and h1[6] == h1[7] == r.ev[e][5]
        if ok and W is not None:
            ok = 0 <= h1[10] < W and 0 <= h1[11] < W
        if ok and h1[8]:
            s = r.stl.get(h1[8])
            ok = s is not None and (s[2], s[3]) == (h1[10], h1[11])
        if ok and h1[9]:
            s = r.site.get(h1[9])
            ok = s is not None and (s[4], s[5]) == (h1[10], h1[11])
        if not ok:
            out.append(pre + "artifact_cast_out: ar%d not lost by e%d at a definite place" % (a, e))
        if role == 1:
            ok = p511.ruled_at(r, c, e)[0] == f
        else:
            ok = fr is not None and fr[7] <= y and (fr[10] is None or fr[10] >= y) and fr[6] == c
        if not ok:
            out.append(pre + "artifact_cast_out: f%d not of c%d at e%d" % (f, c, e))
        cs = set(r.cause_list(e))
        want = set()
        if h0 is not None:
            want.add(h0[12])
        if art is not None:
            want.add(art[10])
        prior = corruptions_of(r, a, e)
        if prior:
            want.add(prior[-1])
        if not want <= cs:
            out.append(pre + "artifact_cast_out: ar%d does not cite its holding, making and last corruption" % a)
    return out


def _open(to, y):
    return to is None or to == -1 or to >= y


def in_force_strict(r, x, e):
    """Reading B-R9: corruption x (p511.corruptions' dict) surely in force at event e: written before e, its ruled row
    and its kept holding closed by no event before e's year's end (open, or closed by an event after e)."""
    if x["e"] >= e or x["h"] is None:
        return False
    if x["ruled"] is not None and x["ruled"][8] and x["ruled"][8] < e:
        return False
    if x["h"][13] and x["h"][13] < e:
        return False
    if x["faith"] is not None:
        return False   # a faith corruption: its temple and faith rows are timed by year only (the replay checks it)
    return True


def maybe_in_force(r, x, e):
    """Not surely out of force at e: written before e, of a reign and holding not closed in an earlier year."""
    if x["e"] >= e or x["h"] is None:
        return False
    y = r.year(e)
    if x["ruled"] is not None and x["ruled"][8] and x["ruled"][8] < e and r.year(x["ruled"][8]) < y:
        return False
    if x["h"][13] and x["h"][13] < e and r.year(x["h"][13]) < y:
        return False
    return True


def violations(res, t, figures_t=None):
    """13 items 1, 2, 4, 4a (gift), 5 (C3 to C6 by their conditions; reading B-R9), 6 (epithets, when the data pass
    6.1's check) and 8 (P5-11's, as amended) on rows; 3 and 7 are the replay's and the report tests'."""
    r = p511.R(res)
    out = []
    out += reader_problems(res)                                     # 1: 11's checks
    E = p511.end_year_of(res)
    tb, tk = t["corrupt_bearer_years"], t["corrupt_years"]
    seen_a = {}
    for e in r.of(K119):
        a, c, f, role, y = r.one(e, "artifact"), r.one(e, "civilization"), r.one(e, "figure"), r.val(e, "role"), r.year(e)
        h0 = closed_by(r, a, e)
        if h0 is not None and y < h0[2] + (tk if role == 1 else tb):
            out.append("1: e%d of %d before its first period %d" % (e, y, h0[2] + (tk if role == 1 else tb)))
        seen_a.setdefault(a, []).append(e)
        # 2: no corruption of the casting figure by that artifact; a tested pair is not tested again
        if role == 1:
            for x in r.of("artifact_corrupted"):
                if r.one(x, "artifact") == a and r.one(x, "civilization") == c and p511.ruled_at(r, c, x)[0] == f:
                    out.append("2: e%d: ruler f%d of c%d was corrupted by ar%d (e%d) in its reign" % (e, f, c, a, x))
        else:
            for x in r.of("bearer_corrupted"):
                if r.one(x, "figure") == f and x < e:
                    out.append("2: e%d: f%d corrupted (e%d) before it cast out ar%d" % (e, f, x, a))
        for x in corruptions_of(r, a):
            if r.year(x) == y and f in r.role(x, "figure") + [p511.ruled_at(r, r.one(x, "civilization"), x)[0]]:
                out.append("2: e%d and e%d name f%d and ar%d in one year" % (e, x, f, a))
        # 4: the holding opened by e is the last, open at E, the place of 5.3
        h1 = opened_by(r, a, e)
        if h1 is None or h1 is not r.hold[a][-1] or h1[3] is not None:
            out.append("4: ar%d's holding opened by e%d is not open at E" % (a, e))
        if h1 is not None and not h1[8] and not h1[9]:
            pass   # a height cell (or a seed cell with nothing on it)
        if h1 is not None and h1[8]:
            s = r.stl.get(h1[8])
            if s is None or s[4] != h1[7]:
                out.append("4: e%d names s%d outside rg%d" % (e, h1[8], h1[7]))
        if a in r.arts and r.arts[a][13] != LOST:
            out.append("4: ar%d cast out by e%d has status %d at E" % (a, e, r.arts[a][13]))
    for a, es in seen_a.items():
        if len(es) > 1:
            out.append("2: ar%d cast out %d times" % (a, len(es)))
    # 4a: every artifact_made has gift as 6.3 (11's gift check above); the rendering is the units'
    # 5: citations
    xs = p511.corruptions(r, t)
    by_civ = {}
    for x in xs:
        by_civ.setdefault(x["c"], []).append(x)
    k117 = {x["e"]: x for x in xs}
    term = t.get("corrupt_ruler_sack_permille", 0)
    flight_sacks = {x for e in r.of("refugees_settled") for x in r.cause_list(e)}
    for e in r.of("sacked"):
        taker = r.one(e, "attacker")
        cited = [x for x in r.cause_list(e) if x in k117]
        for x in cited:
            if k117[x]["c"] != taker or r.val(x, "temper") != WARLIKE or term <= 0 or not maybe_in_force(r, k117[x], e):
                out.append("5: sacked e%d cites e%d (not a warlike corruption of its taker in force)" % (e, x))
        # P11a-R4 (integration): the sack of a falling refuge (P3-06 20.1, the flight; a refugees_settled cites it) is
        # decided by no sack chance, so C3's term sways nothing there and the sack cites no corruption
        if term > 0 and e not in flight_sacks:
            for x in by_civ.get(taker, []):
                if r.val(x["e"], "temper") == WARLIKE and in_force_strict(r, x, e) and x["e"] not in cited:
                    out.append("5: sacked e%d does not cite the taker's corruption e%d" % (e, x["e"]))
    temper_spoils = (figures_t or {}).get("temper_spoils_permille")
    for key in ("spoils_withheld", "spoils_shared"):
        for e in r.of(key):
            W = r.one(e, "principal")
            cited = [x for x in r.cause_list(e) if x in k117]
            for x in cited:
                if k117[x]["c"] != W or not maybe_in_force(r, k117[x], e):
                    out.append("5: %s e%d cites e%d (not the principal's corruption in force)" % (key, e, x))
            if temper_spoils is None:
                continue
            for x in by_civ.get(W, []):
                if not in_force_strict(r, x, e) or x["ruler"] == 0:
                    continue
                tau = r.fig[x["ruler"]][17]
                s = temper_spoils[TEMPERS[r.val(x["e"], "temper")]] - temper_spoils[TEMPERS[tau]]
                want = (s < 0) if key == "spoils_withheld" else (s > 0)
                if want != (x["e"] in cited):
                    out.append("5: %s e%d %s the principal's corruption e%d (s %d)" % (
                        key, e, "does not cite" if want else "cites", x["e"], s))
    for e in r.of("alliance_betrayed"):
        a_ = r.one(e, "betrayer")
        cited = [x for x in r.cause_list(e) if x in k117]
        p511b = _pcr().FLAGS.get("p511b", False)
        for x in cited:
            # P5-11b 5.2: motive 4 (a deed's betrayal) and C7 (its war_declared cites the 117) are the 0.33.0 citations
            if p511b and (r.val(e, "motive") == 4 or any(x in r.cause_list(y) for y in r.cause_list(e)
                                                         if r.key(y) == "war_declared")):
                continue
            if k117[x]["c"] != a_ or r.val(x, "temper") != GRASPING or r.val(e, "motive") != 0:
                out.append("5: alliance_betrayed e%d cites e%d (no grasping corruption of its betrayer)" % (e, x))
        if r.val(e, "motive") == 0:
            for x in by_civ.get(a_, []):
                if not in_force_strict(r, x, e) or x["ruler"] == 0:
                    continue
                want = r.val(x["e"], "temper") == GRASPING and r.fig[x["ruler"]][17] != GRASPING
                if want and x["e"] not in cited:
                    out.append("5: alliance_betrayed e%d does not cite e%d" % (e, x["e"]))
    if term <= 0:   # I4
        for e in r.of("sacked"):
            if any(x in k117 for x in r.cause_list(e)):
                out.append("I4: sacked e%d cites an event 117 with corrupt_ruler_sack_permille 0" % e)
    # 6: epithets
    ents = (figures_t or {}).get("epithets")
    if ents is not None and not epithet_deed_first_messages(ents) and any(x["deed"] == "cast_out" for x in ents):
        cor, cast = set(), set()
        for e in r.of("bearer_corrupted"):
            cor.add(r.one(e, "figure"))
        for x in xs:
            if x["ruler"]:
                cor.add(x["ruler"])
        for e in r.of(K119):
            cast.add(r.one(e, "figure"))
        six = set(CORRUPTED_TEXT.values()) | set(CAST_TEXT.values())
        for f, fr in r.fig.items():
            role = fr[3]
            if f in cor:
                if fr[2] != CORRUPTED_TEXT.get(role):
                    out.append("6: f%d corrupted but its epithet is %r" % (f, fr[2]))
            elif f in cast:
                if fr[2] != CAST_TEXT.get(role):
                    out.append("6: f%d cast out but its epithet is %r" % (f, fr[2]))
            elif fr[2] in six:
                out.append("6: f%d carries %r with no corruption or casting-out" % (f, fr[2]))
    del E
    return out


def stats_of_tables(res):
    """8.7, in this order."""
    r = p511.R(res)
    e119 = r.of(K119)
    e117, e118 = r.of("artifact_corrupted"), r.of("bearer_corrupted")
    s117 = set(e117)
    cor = s117 | set(e118)
    chains = {}
    for e in e117 + e118:
        a = r.one(e, "artifact")
        chains[a] = chains.get(a, 0) + 1
    cited = set()
    for k in CITING_KEYS + BATTLE_KEYS:      # L-11: a battle won under a corrupted general cites his 118
        for e in r.of(k):
            cited |= cor & set(r.cause_list(e))
    s118 = set(e118)
    st = [("artifacts_cast_out", len(e119)),
          ("cast_out_by_rulers", sum(1 for e in e119 if r.val(e, "role") == 1)),
          ("cast_out_by_generals", sum(1 for e in e119 if r.val(e, "role") == 3)),
          ("cast_out_by_heroes", sum(1 for e in e119 if r.val(e, "role") == 4)),
          ("cast_out_after_corruption", sum(1 for e in e119 if corruptions_of(r, r.one(e, "artifact"), e))),
          ("corruption_chain_max", max(chains.values() or [0])),
          ("corruptions_cited", len(cited)),
          ("sacks_by_corrupted_rulers", sum(1 for e in r.of("sacked") if s117 & set(r.cause_list(e)))),
          ("spoils_by_corrupted", sum(1 for k in ("spoils_withheld", "spoils_shared") for e in r.of(k)
                                      if s117 & set(r.cause_list(e)))),
          ("betrayals_by_corrupted", sum(1 for e in r.of("alliance_betrayed") if s117 & set(r.cause_list(e)))),
          ("battles_by_butchers", sum(1 for k in BATTLE_KEYS for e in r.of(k) if s118 & set(r.cause_list(e))))]
    assert tuple(k for k, _ in st) == STATS_KEYS
    return st


# ---------------------------------------------------------------------------
# 8.4 to 8.6: the v13 lines
# ---------------------------------------------------------------------------

def cast_event_of(r, a):
    """The event 119 that opened a's open holding, else 0."""
    h = r.open_holding(a)
    return h[12] if h is not None and h[4] == LOST and r.key(h[12]) == K119 else 0


def present_text(r, a, h, E):
    e = cast_event_of(r, a)
    if e:
        f, c = r.one(e, "figure"), r.one(e, "civilization")
        return "cast out by f%d %s of c%d %s into rg%d %s" % (f, r.fig_name(f), c, r.civ[c][1], h[6],
                                                             r.region_name_at_end(h[6], E))
    if h[4] == KEPT and r.civ[h[6]][5]:
        s = r.civ[h[6]][5]
        return "kept by c%d %s at s%d %s" % (h[6], r.civ[h[6]][1], s, r.stl[s][1])
    return p511.present_text(r, h, E)


def artifact_line(r, a, E):
    k = r.kinds[a[2]]
    if a[4] == p511.GOD_GIVEN:
        maker = "g%d %s" % (a[6], r.god[a[6]][1])
    else:
        maker = "f%d %s of c%d %s" % (a[5], r.fig_name(a[5]), a[7], r.civ[a[7]][1])
    s = "  ar%d %s, %s: made %d e%d by %s" % (a[0], a[1], p511.kind_form(k[3], a[12]), a[9], a[10], maker)
    if a[8]:
        s += " at si%d %s" % (a[8], r.site[a[8]][1])
    h = r.open_holding(a[0])
    s += " for c%d %s; %s since %d e%d" % (a[3], r.civ[a[3]][1], present_text(r, a[0], h, E), h[2], h[12])
    if p511.is_evil(r, a):
        s += "; evil"
        n_ = len(p511.corruption_events(r, a[0]))
        if n_:
            s += ", corrupted %d" % n_
    return s


def corrupted_line(r, a):
    """8.4 full: P5-11's corrupted: line with the artifact's event 119 in event id order."""
    xs = []
    evs = sorted(p511.corruption_events(r, a[0]) + [e for e in r.of(K119) if r.one(e, "artifact") == a[0]])
    for e in evs:
        c = r.one(e, "civilization")
        k = r.key(e)
        if k == "artifact_corrupted":
            xs.append("%d c%d %s e%d" % (r.year(e), c, r.civ[c][1], e))
        elif k == "bearer_corrupted":
            f = r.one(e, "figure")
            xs.append("%d f%d %s of c%d %s e%d" % (r.year(e), f, r.fig_name(f), c, r.civ[c][1], e))
        else:
            f = r.one(e, "figure")
            xs.append("%d cast out by f%d %s of c%d %s e%d" % (r.year(e), f, r.fig_name(f), c, r.civ[c][1], e))
    return "    corrupted: " + "; ".join(xs) if xs else None


def rank_of(r, a):
    """8.4 summary rank (reading B-R7): (rank, -events 117 to 119 for an evil artifact)."""
    if p511.is_evil(r, a):
        n_ = len(p511.corruption_events(r, a[0])) + sum(1 for e in r.of(K119) if r.one(e, "artifact") == a[0])
        return (0, -n_)
    st = r.open_holding(a[0])[4]
    return ({HOARDED: 1, BURIED: 2, LOST: 3, ENSHRINED: 4, BORNE: 5, KEPT: 6}[st], 0)


def artifacts_block(res, level="full"):
    """8.4: the lines of [artifacts] (the header not included)."""
    r = p511.R(res)
    E = p511.end_year_of(res)
    arts = sorted(r.arts.values())
    lines = p511.artifacts_block(res, "summary")[:1]
    lines[0] += ", cast out %d" % len(r.of(K119))
    if level == "full":
        for a in arts:
            lines += [artifact_line(r, a, E), p511.held_line(r, a, E)]
            cl = corrupted_line(r, a)
            if cl:
                lines.append(cl)
    else:
        shown = sorted(arts, key=lambda a: (rank_of(r, a), -len(r.hold[a[0]]), a[0]))
        lines += [artifact_line(r, a, E) for a in shown[:SUMMARY_ARTIFACTS_MAX]]
        if len(shown) > SUMMARY_ARTIFACTS_MAX:
            lines.append("  and %d more" % (len(shown) - SUMMARY_ARTIFACTS_MAX))
    return lines


def realm_line(res, c):
    """8.5: P5-11's realm line with the corrupted-by part collapsed and the cast-out part last."""
    r = p511.R(res)
    base = p511.realm_line(res, c)
    parts = base[len("  artifacts: "):].split("; ") if base is not None else []
    parts = [p for p in parts if not p.startswith("corrupted by ")]
    cor = sorted(e for k in p511.CORRUPT_KEYS for e in r.of(k) if r.one(e, "civilization") == c)
    if cor:
        by = {}
        order = []
        for e in cor:
            a = r.one(e, "artifact")
            if a not in by:
                order.append(a)
            by.setdefault(a, []).append(e)
        items = []
        for a in order:
            es = by[a]
            if len(es) == 1:
                items.append("ar%d %s e%d" % (a, r.arts[a][1], es[0]))
            else:
                items.append("ar%d %s x%d e%d to e%d" % (a, r.arts[a][1], len(es), es[0], es[-1]))
        parts.append("corrupted by " + p511._limited(items, REALM_PART_MAX))
    cast = [e for e in r.of(K119) if r.one(e, "civilization") == c]
    if cast:
        parts.append("cast out " + p511._limited(["ar%d %s e%d" % (r.one(e, "artifact"), r.arts[r.one(e, "artifact")][1],
                                                                   e) for e in cast], REALM_PART_MAX))
    return "  artifacts: " + "; ".join(parts) if parts else None


def figure_deeds(res):
    """8.6 (reading B-R5 as settled at integration, P11a-R3): {figure: [deed]}: `corrupted by ar<id> <name>` for a
    ruler's events 117 in its reign and a bearer's 118, in event id order, then `cast out ar<id> <name>` for its events
    119, in event id order (the engine's order; 8.6 appends the cast-out deed)."""
    r = p511.R(res)
    xs = []
    for e in r.of("artifact_corrupted"):
        f, _q = p511.ruled_at(r, r.one(e, "civilization"), e)
        if f:
            xs.append((e, f, "corrupted by"))
    for e in r.of("bearer_corrupted"):
        xs.append((e, r.one(e, "figure"), "corrupted by"))
    for e in r.of(K119):
        xs.append((e, r.one(e, "figure"), "cast out"))
    out = {}
    for e, f, word in sorted(xs, key=lambda x: (x[2] == "cast out", x[0])):   # P11a-R3: corruptions, then cast-outs
        a = r.one(e, "artifact")
        out.setdefault(f, []).append("%s ar%d %s" % (word, a, r.arts[a][1]))
    return out


DARK_SAME_TEMPER = False   # FA-01 10 F5 (b), set by p3_report_reference.set_v15


def reign_tag(res, f, level="full"):
    """8.6: `(reign <n>, <drawn temper>[, <tau'> from <year>]...)`, at summary without `reign <n>, `."""
    r = p511.R(res)
    x = r.fig[f]
    parts = [] if level == "summary" else ["reign %d" % x[15]]
    parts.append(TEMPER_WORD.get(x[17], "?"))
    before = x[17]
    for e in r.of("artifact_corrupted"):
        if p511.ruled_at(r, r.one(e, "civilization"), e)[0] == f:
            tau = r.val(e, "temper")
            # FA-01 10 F5 (b) (report v15): the word only when the turn changes the temper in force, else `dark`
            word = "dark" if DARK_SAME_TEMPER and tau == before else TEMPER_WORD.get(tau, "?")
            parts.append("%s from %d" % (word, r.year(e)))
            before = tau
    return "(%s)" % ", ".join(parts)


# ---------------------------------------------------------------------------
# Fixture data and runs
# ---------------------------------------------------------------------------

def use():
    _pcr().use_version(VERSION)


def artifacts_small_a_data(dat=None):
    """4.6 artifacts-small with 9's three edits."""
    return p511.with_artifacts(p511.artifacts_small_data(dat), SMALL_EDITS)


def run_problems(res, inp, dat):
    """13 item 8 (P5-11's and P5-08's, as amended) and items 1, 2, 4 to 6 on the run's rows."""
    out = p511.run_problems(res, inp, dat)
    rows = dict(res)
    rows["region"] = [(x["id"], x["name"]) for x in inp.regions]
    rows["_map_size"] = None
    rows["_end"] = inp.params["span"] - 1
    w = res["_world"]
    out += violations(rows, w.artifacts.t, w.figures.t if w.figures is not None else None)
    out += place_problems(res, inp)
    return out


def place_problems(res, inp):
    """13 item 4 on the replay: the cell lies in its region (the region layer) and is the height cell or, when the
    region had none at the event, the seed cell (the replay's log)."""
    w = res["_world"]
    out = []
    lay = inp.peoples_layers()
    n = inp.map_size
    for entry in w.artifacts.log:
        if entry[1] != "cast out":
            continue
        a, e, how = entry[2], entry[6], entry[7]
        h = [x for x in w.artifacts.arts[a - 1]["h"] if x["event"] == e][0]
        if lay["region"][h["y"] * n + h["x"]] != h["region"]:
            out.append("4: ar%d cast out by e%d at (%d, %d) outside rg%d" % (a, e, h["x"], h["y"], h["region"]))
        if how == "seed" and (h["x"], h["y"]) != (w.geo.reg[h["region"]]["seed_x"], w.geo.reg[h["region"]]["seed_y"]):
            out.append("4: ar%d cast out by e%d: the fallback is not the seed cell" % (a, e))
    return out


def paths_of(res):
    """The paths of P5-11a a run shows (rows and the replay's log)."""
    r = p511.R(res)
    seen = set()
    for e in r.of(K119):
        role = r.val(e, "role")
        seen.add("cast out %s" % ROLE_WORD.get(role, "?"))
        a = r.one(e, "artifact")
        seen.add("cast out after corruption" if corruptions_of(r, a, e) else "cast out first")
        h = opened_by(r, a, e)
        if h is not None and (h[8] or h[9]):
            seen.add("cast out on a settlement or site")
    w = res.get("_world")
    if w is not None:
        for entry in w.artifacts.log:
            if entry[1] == "cast out" and entry[7] == "seed":
                seen.add("cast out at the seed cell")
        for f in w.figures.figs:
            if f.get("cast_out") and f["role"] == RULER and r.key(f["start_event"]) == K119:
                seen.add("ruler named by the casting-out")
        if any(x[1] == "sight ruler" and x[6] >= x[7] for x in w.artifacts.log):
            seen.add("ruler test failed")
        if any(x[1] == "sight bearer" and x[5] >= x[6] for x in w.artifacts.log):
            seen.add("bearer test failed")
    for q in r.rel:
        if q[4] == "ruled" and r.key(q[7]) == K119:
            seen.add("ruler named by the casting-out")
    st = dict(stats_of_tables(res))
    if st["sacks_by_corrupted_rulers"]:
        seen.add("C3 sack")
    k117 = set(r.of("artifact_corrupted"))
    for key, p in (("spoils_withheld", "C4 spoils withheld"), ("spoils_shared", "C5 spoils shared"),
                   ("alliance_betrayed", "C6 betrayal")):
        if any(k117 & set(r.cause_list(e)) for e in r.of(key)):
            seen.add(p)
    if st["corruption_chain_max"] >= 2:
        seen.add("chain of two or more")
    for e in r.of("artifact_made"):
        seen.add("gift %d" % r.val(e, "gift"))
    for k in GROUP_KINDS:
        years = {}
        for e in r.of(k):
            years[r.year(e)] = years.get(r.year(e), 0) + 1
        for y, cnt in years.items():
            if cnt >= 2:
                seen.add("same-year %s" % k)
            if cnt >= 3:
                seen.add("same-year %s x3" % k)
    return seen


REQUIRED_PATHS = ("cast out ruler", "cast out general", "cast out hero", "cast out after corruption", "cast out first",
                  "ruler test failed", "bearer test failed", "C3 sack", "gift 1", "gift 2", "gift 3")
REPORTED_PATHS = ("cast out at the seed cell", "cast out on a settlement or site", "ruler named by the casting-out",
                  "C4 spoils withheld", "C5 spoils shared", "C6 betrayal", "chain of two or more",
                  "same-year artifact_taken", "same-year artifact_taken x3", "same-year artifact_hoarded",
                  "same-year artifact_recovered")
FIXTURE_SEEDS = (0, 1, 2, 3, 5, 6, 7, 9, 12, 13, 14)


# ---------------------------------------------------------------------------
# Units (16 items 1, 2, 4a, 5 by hand)
# ---------------------------------------------------------------------------

def shipped_tuning():
    pdr.use_version(VERSION)
    return dict(pdr.load_root("game/data", kinds=("history",))["history"])


def check_units(c):
    t = dict(cast_out_permille=dict(ruler=200, general=200, hero=200),
             cast_temper_permille=dict(steady=50, warlike=-150, peaceable=100, grasping=-150, just=250),
             cast_reign_permille=150, cast_reign_long_permille=500, cast_skill_permille=200, cast_skill_min=800,
             cast_slayer_permille=200, cast_max_permille=600)
    for tau, want in enumerate((250, 50, 300, 50, 450)):
        c.eq("5.2 q ruler temper %s, short reign" % TEMPERS[tau], q_ruler(t, tau, 499), want)
        c.eq("5.2 q ruler temper %s, long reign" % TEMPERS[tau], q_ruler(t, tau, 500), min(600, want + 150))
    c.eq("5.2 q ruler clamp at cast_max", q_ruler(dict(t, cast_max_permille=400), 4, 500), 400)
    c.eq("5.2 q ruler clamp at 0", q_ruler(dict(t, cast_out_permille=dict(ruler=0, general=0, hero=0)), 1, 0), 0)
    c.eq("5.2 q general skill 799", q_bearer(t, GENERAL, 799, 0), 200)
    c.eq("5.2 q general skill 800", q_bearer(t, GENERAL, 800, 0), 400)
    c.eq("5.2 q general ignores slew", q_bearer(t, GENERAL, 0, 900), 200)
    c.eq("5.2 q hero slew 0", q_bearer(t, HERO, 900, 0), 200)
    c.eq("5.2 q hero slew 1", q_bearer(t, HERO, 0, 1), 400)
    c.eq("5.2 q hero clamp", q_bearer(dict(t, cast_max_permille=300), HERO, 0, 1), 300)
    c.eq("5.2 q cast_max 0", q_bearer(dict(t, cast_max_permille=0), HERO, 0, 1), 0)
    c.eq("5.2 mean of the starts (5 tempers x 2 lengths) / 10", sum(q_ruler(t, x, y) for x in range(5)
                                                                     for y in (0, 500)) * 10 // 10, 2950)
    c.eq("12.1 reign_permille", reign_permille(1250, 1210, 80), 500)
    c.eq("12.1 reign_permille before the start", reign_permille(1200, 1210, 80), 0)
    c.eq("12.1 reign_permille floor", reign_permille(1249, 1210, 80), 487)
    c.eq("6.3 gift smith", [gift_of(m, -1) for m in (1, 2, 3)], [1, 1, 1])
    c.eq("6.3 gift god by camp", [gift_of(4, x) for x in (0, 1, 2)], [2, 2, 3])
    c.eq("8.3 join 2", join_names(["A", "B"]), "A and B")
    c.eq("8.3 join 3", join_names(["A", "B", "C"]), "A, B and C")
    c.eq("8.3 join 4", join_names(["A", "B", "C", "D"]), "A, B and 2 more")
    c.eq("8.3 join 6", join_names(list("ABCDEF")), "A, B and 4 more")
    ok = [dict(role="ruler", deed="corrupted", min=1, substantial=1, text="the Dark"),
          dict(role="ruler", deed="cast_out", min=1, substantial=1, text="the Wise"),
          dict(role="ruler", deed="conquests", min=1, substantial=2, text="the Conqueror")]
    c.eq("6.1 check passes", epithet_deed_first_messages(ok), [])
    c.eq("6.1 cast_out before corrupted", epithet_deed_first_messages([ok[1], ok[0], ok[2]]),
         ["epithets[1]: deed corrupted must lead its role with min 1 and substantial 1"])
    c.eq("6.1 another deed first", epithet_deed_first_messages([ok[2], ok[0], ok[1]]),
         ["epithets[1]: deed corrupted must lead its role with min 1 and substantial 1",
          "epithets[2]: deed cast_out must lead its role with min 1 and substantial 1"])
    c.eq("6.1 substantial 0", epithet_deed_first_messages([dict(ok[0], substantial=0)] + ok[1:]),
         ["epithets[0]: deed corrupted must lead its role with min 1 and substantial 1"])
    c.eq("6.1 min 2", epithet_deed_first_messages([ok[0], dict(ok[1], min=2), ok[2]]),
         ["epithets[1]: deed cast_out must lead its role with min 1 and substantial 1"])
    c.eq("6.1 other roles do not block", epithet_deed_first_messages(
        [dict(role="general", deed="battles_won", min=5, substantial=10, text="the Hammer")] + ok), [])


def check_data(c):
    """16 item 1 on game/data (with the listing while it lacks the items)."""
    h = shipped_tuning()
    t = h["artifacts"]
    c.eq("9 field order (and L-11's field last)", list(t)[-10:], [
        "cast_out_permille", "cast_temper_permille", "cast_reign_permille", "cast_reign_long_permille",
        "cast_skill_permille", "cast_skill_min", "cast_slayer_permille", "cast_max_permille",
        "corrupt_ruler_sack_permille", "corrupt_battle_permille"])
    # the shipped values as calibrated (docs/reviews/p5-11-calibration.md "P5-11a"; L-11, L-12): the spec's starts but
    # cast_out_permille {150, 170, 400} and corrupt_ruler_sack_permille 1000; corrupt_battle_permille 250
    c.eq("9 the shipped values", (t["cast_out_permille"], t["cast_temper_permille"], t["cast_reign_permille"],
                                  t["cast_reign_long_permille"], t["cast_skill_permille"], t["cast_skill_min"],
                                  t["cast_slayer_permille"], t["cast_max_permille"], t["corrupt_ruler_sack_permille"],
                                  t["corrupt_battle_permille"]),
         (dict(ruler=150, general=170, hero=400), dict(steady=50, warlike=-150, peaceable=100, grasping=-150, just=250),
          150, 500, 200, 800, 200, 600, 1000, 250))
    c.eq("9 the starts pass the bounds", tuning_messages(t), [])
    c.eq("9 a negative temper bound", tuning_messages(dict(t, cast_temper_permille=dict(t["cast_temper_permille"],
                                                                                        warlike=-1001))),
         ["cast_temper_permille.warlike -1001 outside [-1000, 1000]"])
    c.eq("9 cast_max above 1000", tuning_messages(dict(t, cast_max_permille=1001)),
         ["cast_max_permille 1001 outside [0, 1000]"])
    d = pdr.artifacts_code_defaults_032(pdr.artifacts_spec_history())
    c.eq("9 code defaults: cast_max 0, sack term 0, battle term 0",
         (d["cast_max_permille"], d["corrupt_ruler_sack_permille"], d["corrupt_battle_permille"]), (0, 0, 0))
    ents = h["figures"]["epithets"]
    c.eq("6.1 shipped epithets pass figures_epithet_deed_first", epithet_deed_first_messages(ents), [])
    for role, w1, w2 in (("ruler", "the Dark", "the Wise"), ("general", "the Butcher", "the Unbowed"),
                         ("hero", "the Forsworn", "the Steadfast")):
        mine = [e["text"] for e in ents if e["role"] == role]
        c.eq("6.1 %s leads with %s, %s" % (role, w1, w2), mine[:2], [w1, w2])
    c.eq("6.1 ruler order", [e["text"] for e in ents if e["role"] == "ruler"],
         ["the Dark", "the Wise", "the Conqueror", "the Faithless", "the Last", "the Victorious", "the Old",
          "the Founder"])
    rep = {e["kind"]: e for e in h["report"]["events"]}
    c.eq("10.2 kind 119 salience", rep[K119]["salience"], 50)
    c.ok("10.2 kind 119 last", h["report"]["events"][-1]["kind"] == K119)
    if pdr.FALLBACK_032_USED:
        print("note: the data root lacks P5-11a items; read with the listing for %s" %
              ", ".join(sorted(pdr.FALLBACK_032_USED)))


def check_render(c):
    """16 items 4 and 4a: the templates of 111 at each gift and occasion and of 119 with and without a corruption;
    6.2's rule on a view."""
    pe.use_version(VERSION)
    dat = pdr.load_root("game/data")
    report = [(e["kind"], e["salience"], e["template"]) for e in dict(dat["history"])["report"]["events"]]
    cat = {k["key"]: k for k in pe.event_catalogue(report)}
    for key in ("artifact_made", K119):
        c.eq("6.3, 10.2 %s passes template_problem" % key, pe.template_problem(cat[key], cat[key]["templ"]), None)
    c.eq("10.1 kind 119", [(k["id"], k["key"], k["caused"], k["region_use"], k["settlement_use"],
                            [(r["role"], r["type"], r["min"], r["max"]) for r in k["roles"]], k["values"])
                           for k in pe.COMPILED if k["id"] == 119],
         [(119, K119, 1, 1, 0, [("artifact", 10, 1, 1), ("civilization", 3, 1, 1), ("god", 2, 1, 1),
                                 ("figure", 6, 1, 1)], ["role"])])
    c.eq("6.3 kind 111 values", [k["values"] for k in pe.COMPILED if k["id"] == 111], [["maker_kind", "deep", "gift"]])
    names = {(CIV, 1): "The Kingdom of Cear", (CIV, 4): "The House of Finen", (CIV, 2): "The Court of Cooglie",
             (FIGURE, 5): "Thrain", (FIGURE, 6): "Maela the Steadfast", (FIGURE, 7): "Aldric II the Wise",
             (GOD, 12): "Ormala", (GOD, 3): "Slakkugg", (ARTIFACT, 1): "Kazrak", (ARTIFACT, 2): "The Silver Helm of Ithil",
             (ARTIFACT, 3): "The Sword of Aetho", (REGION, 7): "the Greyfells", (8, 2): "Saelith the Black"}
    forms = {1: "a sword of deep iron", 2: "a helm", 3: "a sword"}
    titles = {12: "the Keeper of Oaths", 3: "the Plague-Bringer"}

    def view(eid, key, parts, values, causes=(), extra=None):
        evs = {eid: dict(year=900, end_year=900, kind=cat[key]["id"], region=7, settlement=0,
                         participants=[(i + 1, s, t, x) for i, (s, t, x) in enumerate(parts)],
                         values=dict(enumerate(values, 1)), causes=list(causes))}
        for cid, ckey in (extra or {}).items():
            evs[cid] = dict(year=899, end_year=899, kind=cat[ckey]["id"], region=7, settlement=0, participants=[],
                            values={}, causes=[])
        return dict(catalogue={k["id"]: k for k in cat.values()}, events=evs,
                    name=lambda t, x, form: forms[x] if form == "kind" else names[(t, x)],
                    region_at=lambda r_, e: names[(REGION, r_)], region_at_year=lambda r_, y: names[(REGION, r_)],
                    ruler_at=lambda c_, e: 0, god_title=lambda g: titles[g])

    def rr(eid, key, parts, values, causes=(), extra=None):
        return pe.render(view(eid, key, parts, values, causes, extra), eid)

    sq = {r["role"]: r["seq"] for r in cat["artifact_made"]["roles"]}
    evil = ((sq["artifact"], ARTIFACT, 3), (sq["civilization"], CIV, 2), (sq["god"], GOD, 3))
    for ck, words in (("divine_curse", "in its affliction"), ("divine_mark", "under the mark it had set"),
                      ("divine_bless", "as the price of its favour"), ("cult_adopted", "to bind it to the new faith")):
        c.eq("6.3 evil occasion %s" % ck, rr(50, "artifact_made", evil, (4, 0, 3), (5,), {5: ck}),
             "Slakkugg the Plague-Bringer offered the Sword of Aetho, a sword, to the Court of Cooglie %s." % words)
    good = ((sq["artifact"], ARTIFACT, 2), (sq["civilization"], CIV, 4), (sq["god"], GOD, 12))
    c.eq("6.3 good god's champion (unchanged)", rr(51, "artifact_made", good, (4, 0, 2), (5,), {5: "divine_champion"}),
         "In answer to a champion raised, Ormala the Keeper of Oaths bestowed the Silver Helm of Ithil, a helm, upon "
         "the House of Finen.")
    c.eq("6.3 evil god's champion", rr(52, "artifact_made", evil, (4, 0, 3), (5,), {5: "divine_champion"}),
         "In answer to a champion raised, Slakkugg the Plague-Bringer offered the Sword of Aetho, a sword, to the "
         "Court of Cooglie.")
    smith = ((sq["artifact"], ARTIFACT, 1), (sq["civilization"], CIV, 1), (sq["maker"], FIGURE, 5))
    c.eq("6.3 smith (gift 1, unchanged)", rr(53, "artifact_made", smith, (1, 1, 1), (5,), {5: "sacked"}),
         "In answer to the sack of a city, Thrain forged Kazrak, a sword of deep iron, for the Kingdom of Cear.")
    cas = ((sq["artifact"], ARTIFACT, 2), (sq["civilization"], CIV, 1), (sq["maker"], FIGURE, 5))
    # P11a-R2 (integration; the engineer's R11a-1): the shipped map has no words for tower_founded and book_written, and
    # 6.3 does not change them, so a staff's sentence keeps no `In answer to` (B-R1 withdrawn)
    c.eq("6.3 caster (gift 1)", rr(54, "artifact_made", cas, (3, 0, 1), (5,), {5: "tower_founded"}),
         "Thrain wrought the Silver Helm of Ithil, a helm, for the Kingdom of Cear.")
    s9 = {r["role"]: r["seq"] for r in cat[K119]["roles"]}
    co = ((s9["artifact"], ARTIFACT, 3), (s9["civilization"], CIV, 1), (s9["god"], GOD, 3), (s9["figure"], FIGURE, 7))
    c.eq("10.2 cast out, first", rr(55, K119, co, (1,), (5, 6), {5: "artifact_made", 6: "artifact_taken"}),
         "Aldric II the Wise of the Kingdom of Cear saw the Sword of Aetho, a sword of Slakkugg the Plague-Bringer, for "
         "what it was and cast it out into the wilds of the Greyfells.")
    co4 = ((s9["artifact"], ARTIFACT, 3), (s9["civilization"], CIV, 2), (s9["god"], GOD, 3), (s9["figure"], FIGURE, 6))
    c.eq("10.2 cast out after a bearer", rr(56, K119, co4, (4,), (5, 6), {5: "artifact_made", 6: "bearer_corrupted"}),
         "Mindful of a bearer turned by it, Maela the Steadfast of the Court of Cooglie saw the Sword of Aetho, a sword "
         "of Slakkugg the Plague-Bringer, for what it was and cast it out into the wilds of the Greyfells.")
    c.eq("10.2 cast out after a ruler", rr(57, K119, co, (1,), (5, 6), {5: "artifact_made", 6: "artifact_corrupted"}),
         "Mindful of a ruler turned by it, Aldric II the Wise of the Kingdom of Cear saw the Sword of Aetho, a sword of "
         "Slakkugg the Plague-Bringer, for what it was and cast it out into the wilds of the Greyfells.")
    # 6.2 on a view of rows: a participant and {civilization:under} before and at the earning event
    res = dict(event_kind=[(k["id"], k["key"], k["caused"], k["region_use"], k["settlement_use"], k["salience"],
                            k["templ"]) for k in cat.values()],
               event_kind_role=[(k["id"], r["seq"], r["role"], r["type"], r["min"], r["max"]) for k in cat.values()
                                for r in k["roles"]],
               event_kind_value=[(k["id"], i + 1, v) for k in cat.values() for i, v in enumerate(k["values"])],
               event=[], event_participant=[], event_value=[], event_cause=[],
               civilization=[(1, "The Kingdom of Cear", 1, 1, 7, 0, 0, 1, None, 0)], settlement=[],
               figure=[(7, "Aldric", "the Dark", 1, 1, 1, 1, 800, 850, 1, None, 0, 0, 0, 1, 2, 2, 0, 0)],
               relation=[(6, 7, 3, 1, "ruled", 850, None, 10, 0)], artifact=[(3, "The Sword of Aetho", 1, 1, 4, 0, 3, 0,
                                                                              0, 800, 2, 1, 0, 1)],
               artifact_kind=[(1, "sword", "Sword", "sword", 1, 50, 60, 0)], book=[], monster=[], site=[],
               monster_kind=[], beast=[])

    def ev(eid, key, parts, vals=(), year=900):
        k = cat[key]
        res["event"].append((eid, year, year, k["id"], 1, 7, 0, 0))
        seq = {r["role"]: r["seq"] for r in k["roles"]}
        for i, (role, typ, x) in enumerate(parts):
            res["event_participant"].append((eid, i + 1, seq[role], typ, x))
        for i, v in enumerate(vals):
            res["event_value"].append((eid, i + 1, v))
    co_parts = (("artifact", ARTIFACT, 3), ("civilization", CIV, 1), ("god", GOD, 3), ("figure", FIGURE, 7))
    ev(15, K119, co_parts, (1,), 865)
    ev(20, "artifact_corrupted", (("artifact", ARTIFACT, 3), ("civilization", CIV, 1), ("god", GOD, 3)), (1,), 870)
    ev(25, K119, co_parts, (1,), 875)
    v = pe.view_from_rows(res, [(7, "the Greyfells")], [(1, 1, "Human", "Humans", "human")],
                          [(3, "Slakkugg", 2, 0, "the Plague-Bringer"), (12, "Ormala", 0, 0, "the Keeper of Oaths")])
    if v.get("epithet_event") is not None:
        c.eq("6.2 epithet_event of a ruler: its event 117 before an event 119", v["epithet_event"].get(7), 20)
        c.eq("6.2 a participant before the earning event: no epithet, the regnal number kept", pe.render(v, 15),
             "Aldric II of the Kingdom of Cear saw the Sword of Aetho, a sword of Slakkugg the Plague-Bringer, for "
             "what it was and cast it out into the wilds of the Greyfells.")
        c.ok("6.2 {civilization:under} at the earning event shows the epithet",
             "under Aldric II the Dark" in pe.render(v, 20))
        c.ok("6.2 after the earning event the epithet shows", pe.render(v, 25).startswith("Aldric II the Dark of "))
        links = []
        c.eq("6.2 the linked text equals the text", pe.render(v, 15, links), pe.render(v, 15))
    else:
        c.ok("6.2 view_from_rows gives epithet_event at 0.32.0", False)


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

def cmd_units(argv):
    use()
    c = p511.Checker()
    check_units(c)
    check_data(c)
    check_render(c)
    print("%d checks, %d failures" % (c.count, c.failures))
    return 1 if c.failures else 0


def cmd_fixtures(argv):
    use()
    quick = "--quick" in argv
    c = p511.Checker()
    dat = artifacts_small_a_data()
    seen, where = set(), {}
    for seed in (FIXTURE_SEEDS[:3] if quick else FIXTURE_SEEDS):
        res, inp = p511.run_case(seed, dat)
        for v in run_problems(res, inp, dat):
            c.ok("artifacts-small-a stress-%d %s" % (seed, v), False)
        ps = paths_of(res)
        for p in ps:
            where.setdefault(p, seed)
        seen |= ps
        print("stress-%d %s" % (seed, " ".join("%s=%d" % kv for kv in stats_of_tables(res))))
    for p in REQUIRED_PATHS:
        c.ok("artifacts-small-a shows the path '%s'" % p, p in seen or quick)
    for p in REPORTED_PATHS:
        if p not in seen:
            print("note: artifacts-small-a shows no '%s' (reported, not failed)" % p)
    print("first seen (path: stress seed): %s" % ", ".join("%s %d" % kv for kv in sorted(where.items())))
    # I3 (14): cast_max_permille 0 gives the tables of the same build with the test removed, no 119, no deed
    for seed in (FIXTURE_SEEDS[:1] if quick else FIXTURE_SEEDS[:3]):
        use()
        z = p511.with_artifacts(dat, dict(cast_max_permille=0))
        a, _ = p511.run_case(seed, z)
        global ruler_test, bearer_test
        saved = (ruler_test, bearer_test)
        ruler_test = bearer_test = (lambda *x: False)
        try:
            b, _ = p511.run_case(seed, z)
        finally:
            ruler_test, bearer_test = saved
        for tname in p511.I0_TABLES + ("artifact", "artifact_holding"):
            c.eq("I3 stress-%d table %s equals the build without the test" % (seed, tname),
                 p511.table_hash(tname, a.get(tname, [])), p511.table_hash(tname, b.get(tname, [])))
        r = p511.R(a)
        c.eq("I3 stress-%d no event 119" % seed, r.of(K119), [])
        c.ok("I3 stress-%d no figure cast out" % seed, not any(f.get("cast_out") for f in a["_world"].figures.figs))
        c.ok("I3 stress-%d stream 130 never drawn" % seed,
             not any(x[1].startswith("sight") for x in a["_world"].artifacts.log))
        # I4: corrupt_ruler_sack_permille 0: no sacked cites an event 117
        z4 = p511.with_artifacts(dat, dict(corrupt_ruler_sack_permille=0))
        a4, inp4 = p511.run_case(seed, z4)
        r4 = p511.R(a4)
        k117 = set(r4.of("artifact_corrupted"))
        c.eq("I4 stress-%d no sacked cites an event 117" % seed,
             [e for e in r4.of("sacked") if k117 & set(r4.cause_list(e))], [])
    print("%d checks, %d failures" % (c.count, c.failures))
    return 1 if c.failures else 0


def cmd_check_world(argv):
    """13 on a 0.32.0 world file's rows (no replay)."""
    use()
    root = argv[argv.index("--data") + 1] if "--data" in argv else "game/data"
    paths = [a for a in argv if not a.startswith("--") and a != root]
    dat = _pcr().data(root)
    bad = 0
    for path in paths:
        rows = p511.rows_of_db(path)
        meta = rows["meta"]
        c = p511.Checker()
        c.eq("%s schema_version" % path, meta.get("schema_version"), str(SCHEMA))
        rows["_map_size"] = int(meta.get("param.map_size", "0")) or None
        rows["_end"] = int(meta.get("history_end_year", "0"))
        t = dict(p511.tuning_of(dat), _cult_return_years=(dat.pantheon or {}).get("cult_return_years", 0))
        for v in p511.violations(rows, t) + violations(rows, t, dat.figures):
            c.ok("%s invariant %s" % (path, v), False)
        print("%s: %s; %d checks, %d failures" % (path, " ".join("%s=%d" % kv for kv in stats_of_tables(rows)),
                                                 c.count, c.failures))
        bad += c.failures
    return 1 if bad else 0


GOLDEN_HEADER = """\
# P5-11a 16, 17: golden values of the casting-out and the citations (generator 0.32.0, schema 15), written by
# worldgen/tests/reference/p5_11a_followups_reference.py golden (the test writer's reference, never from C++ output).
# Lines: case <name> <seed> <size> <data>; table event_119 <sha256 of the P0-04 8 encoding of the event rows of kind
# 119>; table event_cause_119 <the same for their event_cause rows>; stat <key> <value> (8.7). Fixture cases (size 0)
# are artifacts-small-a on the conflict stress geographies; world cases (artifacts-small-a at 512 on seeds 0 to 9, the
# shipped seed 42 at 1024) are added at integration with --inputs.
"""


def case_lines(name, seed, size, what, res):
    r = p511.R(res)
    e119 = set(r.of(K119))
    o = ["case %s %d %d %s" % (name, seed, size, what)]
    o.append("table event_119 %s" % p511.table_hash("event", [e for e in res.get("event", []) if e[0] in e119]))
    o.append("table event_cause_119 %s" % p511.table_hash("event_cause", [x for x in res.get("event_cause", [])
                                                                         if x[0] in e119]))
    o += ["stat %s %d" % kv for kv in stats_of_tables(res)]
    return o


def golden_text(inputs=None):
    pchr = __import__("p3_chronology_reference")
    pcr = _pcr()
    use()
    o = [GOLDEN_HEADER.rstrip("\n")]
    dat = artifacts_small_a_data()
    for seed in FIXTURE_SEEDS:
        res, inp = p511.run_case(seed, dat)
        bad = run_problems(res, inp, dat)
        assert not bad, (seed, bad[:5])
        o += case_lines("artifacts-small-a-stress-%d" % seed, seed, 0, "artifacts-small-a", res)
    if inputs:
        cases = [("artifacts-small-a-%d-512" % s, s, 512, os.path.join(inputs, "artifacts-a-%d-512.db" % s),
                  "artifacts-small-a") for s in range(10)] + \
                [("shipped-42-1024", 42, 1024, os.path.join(inputs, "geo-seed-42-1024.db"), "shipped")]
        for name, seed, size, path, what in cases:
            if not os.path.exists(path):
                print("missing input %s" % path, file=sys.stderr)
                continue
            d = artifacts_small_a_data(pcr.data()) if what == "artifacts-small-a" else pcr.data()
            conn = pchr.open_world(path)
            p = pchr.params(span=6000, races=pchr.races_of("all", d.chron), detail="normal",
                            civs=__import__("p3_peoples_reference").civs_param("auto"), intensity="normal")
            inp, _chron = pcr.inputs_for(d, conn, p, seed, size)
            conn.close()
            res = pcr.history_stage(d, inp)
            o += case_lines(name, seed, size, what, res)
    return "\n".join(o) + "\n"


def golden_p511_text(inputs=None):
    """p5-11-artifacts.txt at 0.33.0 (P5-11's lines, 17: re-recorded once at integration)."""
    saved = p511.VERSION
    p511.VERSION = VERSION
    try:
        return p511.golden_text(inputs).replace("generator 0.31.0", "generator 0.33.0")
    finally:
        p511.VERSION = saved


def _write(text, out, default):
    if out and out[0] == "-":
        sys.stdout.write(text)
        return
    with open(out[0] if out else default, "w", newline="\n") as f:
        f.write(text)
    print("wrote %s" % (out[0] if out else default))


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
    if cmd in ("golden", "golden-p511"):
        inputs = rest[rest.index("--inputs") + 1] if "--inputs" in rest else None
        out = [a for a in rest if not a.startswith("--") and a != inputs]
        if cmd == "golden":
            _write(golden_text(inputs), out, GOLDEN)
        else:
            _write(golden_p511_text(inputs), out, p511.GOLDEN)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
