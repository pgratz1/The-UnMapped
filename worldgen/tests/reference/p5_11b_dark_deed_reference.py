#!/usr/bin/env python3
"""Reference of P5-11b "The dark deed and artifact wording follow-ups" (docs/specs/p5-11b-dark-deed.md r1, generator
0.33.0, schema 15, history report format v14), written by the test writer from the spec alone (the lead's readings
L-B1 to L-B9 as written), without the engineer's branch.

The rules run inside the 0.32.0 chain at version 0.33.0 (conflict flag `p511b`, p3_conflict_reference.FLAGS_033):
  - 3, 4 the dark deed: p5_11_artifacts_reference.Artifacts.ruler_periods calls choose() before it appends the event
    117 (value deed) and commit() after FiguresSubsystem::corrupt_reign; the Q4 wait of 3.2 is in ruler_periods; the
    target functions of 4.1 and the commits of 4.2 are below, over the subsystems' state (conflict's declare, the
    claim loop's goal key, alliances' betrayal and calls with the answered set, figures' exile and on_war_declared
    with the answered set, relations' expulsion body, pantheon's suppress);
  - 5.2 C7 and motive 4: p5_04_alliances_reference.Alliances.betrayal; 5.3 the rising sight: q_ruler and q_bearer
    below, called by p5_11a_followups_reference's tests; 5.5 the death cause: p5_06_figures_reference.Figures.die;
  - 6.1 the catalogue: p3_engine_reference KINDS_033 (and VALUE_DEFAULTS_033: an emitter that does not set the
    appended value writes 0); 6.2 and 7 the data: p3_data_reference KINDS_033, history_033 with the listing
    worldgen/tests/data/artifacts/spec-p511b/additions.toml while a root lacks the items; 5.4 the epithet rule and
    the form `bare`: p3_engine_reference.render (RENDER_R33);
  - 10 report v14: the blocks below (figure_deeds, earlier_epithets, artifacts_block, stats_of_tables), read by
    p3_report_reference (V14).

Commands (from the repository root):
  python3 -B worldgen/tests/reference/p5_11b_dark_deed_reference.py units          formulas, data, templates
  python3 -B worldgen/tests/reference/p5_11b_dark_deed_reference.py fixtures [--quick]
                         artifacts-small-b (H22's artifacts-small-a with every deed weight 1000) on the conflict
                         stress geographies: 11 by replay and on rows, the paths, I5
  python3 -B worldgen/tests/reference/p5_11b_dark_deed_reference.py check-world DB [DB ...] [--data ROOT]
  python3 -B worldgen/tests/reference/p5_11b_dark_deed_reference.py golden [PATH|-] [--inputs DIR]
                         worldgen/tests/golden/p5-11b-dark-deed.txt (recorded at integration)
  python3 -B worldgen/tests/reference/p5_11b_dark_deed_reference.py readings
"""

import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import core_reference as cr  # noqa: E402
import p3_engine_reference as pe  # noqa: E402
import p3_names_reference as pnr  # noqa: E402
import p3_data_reference as pdr  # noqa: E402
import p5_11_artifacts_reference as p511  # noqa: E402
import p5_11a_followups_reference as p511a  # noqa: E402

VERSION = "0.33.0"
SCHEMA = 15
HEADER = "# worldgen history v14"
STREAMS = ("hist.artifacts.deed", "hist.artifacts.deed_act")   # 2: streams 131 and 132
STREAM_COUNT = 132
KIND_COUNT = 120
K117, K118, K119, K120 = "artifact_corrupted", "bearer_corrupted", "artifact_cast_out", "tyranny"
GOLDEN = os.path.join(pe.REPO, "worldgen", "tests", "golden", "p5-11b-dark-deed.txt")
RULER, GENERAL, HERO = 1, 3, 4
WARLIKE, GRASPING = 1, 3
EVIL = 2
KEPT, BORNE, HOARDED, LOST, BURIED, ENSHRINED = 1, 2, 3, 4, 5, 6
CIV, REGION, FIGURE, GOD, ARTIFACT, SETTLEMENT, RACE = 3, 5, 6, 2, 10, 4, 1
DEEDS = ("war", "claim", "betray", "expel", "suppress", "exile", "tyranny")   # 3.3: d = 1 to 7
DEED_WORD = {1: "war", 2: "claim", 3: "betrayal", 4: "expulsion", 5: "suppression", 6: "exile", 7: "tyranny"}   # 10.3
DEED_KEYS = {1: ("war_declared",), 2: ("claim", "claim_settlements"), 3: ("alliance_betrayed",),
             4: ("people_expelled",), 5: ("cult_suppressed",), 6: ("exiled",), 7: (K120,)}   # 8.1 (T11b-1: 39 too)
CAST_TEXT = {RULER: "the Wise", GENERAL: "the Unbowed", HERO: "the Steadfast"}
SUMMARY_ARTIFACTS_MAX = 8
RESERVED = 2   # 10.4: two lines reserved for hoarded, lost and buried relics
STATS_KEYS = ("dark_deeds", "deeds_war", "deeds_claim", "deeds_betray", "deeds_expel", "deeds_suppress", "deeds_exile",
              "deeds_tyranny", "corruptions_aftermath", "corruptions_beyond_deed", "deed_wars_fought",
              "deed_claims_pursued")   # 10.5, in this order
FIGHT_KEYS = ("battle", "battle_at_pass", "allied_battle", "battle_led", "siege")
# artifacts-small-b: H22's artifacts-small-a with every deed weight of both records 1000 (7: "artifacts-small sets
# every weight of both records to 1000, so that each deed occurs")
ALL_WEIGHTS = {d: 1000 for d in DEEDS}
SMALL_B_EDITS = dict(deed_weight_warlike=dict(ALL_WEIGHTS), deed_weight_grasping=dict(ALL_WEIGHTS))
ZERO_DEED_EDITS = dict(deed_weight_warlike={d: 0 for d in DEEDS}, deed_weight_grasping={d: 0 for d in DEEDS},
                       cast_repeat_permille=0, cast_repeat_max_permille=0)

READINGS = """\
T11b-1 (4.2 deed 2, 8.1) The claim deed writes the kind the claim loop writes for the goal: `claim` (20) when b owns
     the goal region, else `claim_settlements` (39) with b's settlements there (P3-06 r19 23.2); 8.1's check 2 accepts
     both with claimant c. The spec names only kind 20.
T11b-2 (6.2 kind 62) `{turned?Hating|Turned against}` has two words, and P3-04 8.4 gives a two-word choice its first
     word for value 1: as written a deed expulsion (turned 1) would read `Hating`. The listing writes
     `{turned?Turned against|Hating}` (the sentence the spec means).
T11b-3 (5.4, 6.2 kind 119) `{role?|| the Wise|| the Unbowed| the Steadfast}` has six words, so role 1 would take the
     second (empty) word and role 3 the fourth; the listing writes `{role?| the Wise|| the Unbowed| the Steadfast}`
     (word i for role i).
T11b-4 (4.1 X) The expel deed keeps P5-03's conditions on the realm (alive, visible, not lying low): 4.1 lifts only
     the hatred band and the long-settled rule (invariant 4). Its candidates are the settlements relations already
     knows (its ledger), owned by c in relations' own record. At integration (P11b-R4, the engine's R11b-6): the
     realm need only not have ended, and the settlement is c's in relations' record and in the state.
T11b-5 (4.2 deed 6) The exiled event is placed at the host's capital region (on_crisis step 3) or, with no host, at
     the region of the event 117 (on_crisis uses its crisis event's region, which a deed does not have).
T11b-6 (4.1 E) A general "serves an open war" when it is the general of a side of a war whose row is open; an exiled
     or dead general is not living (status 1 only).
T11b-7 (3.2, 4.2) The commit recomputes each target with the same function after corrupt_reign (which changes no
     input of the targets); deed 1 answers with alliances' betrayal (motive 4), trade break and calls in that order,
     then figures' read of the war_declared (name_by_deed, the tally, on_war_declared with appointments).
T11b-8 (10.3) ` (the Wise before e<id>)`: the id is the figure's first corruption (its epithet_event); the words are
     the resisting epithet of its event 119's role. A figure with several events 119 takes its first. At integration
     (P11b-R2, the engine's R11b-12): printed only when that first 119 comes before the epithet event.
T11b-9 (14 item 1) The form `bare` on a non-figure role is refused with `form 'bare' needs a figure role at byte <n>`
     (the words of the forms before it).
T11b-10 (10.4) "lost but not cast out" is an artifact whose open holding is lost (4) and was not opened by an event
     119; "cast out" one whose open holding was. The summary's reservation takes the first artifacts of L not shown
     with S <= 2 and drops, from the end of the shown list, as many with S >= 3; the result is printed in L order.
T11b-11 (8.3, C6) A motive 0 betrayal cites the corruption in force (C6); since the declaration it answers cites the
     same corruption (C1, the same step), check 3 holds for it; the check is applied as written.
T11b-12 (11 item 3) "the next corruption or deed event of the pass" on rows: the smallest event id above the
     war_declared of kind 117, 118, 119 or 120, or of a later year; general_appointed rows of later years (the
     vacancies of 6.6) are not the answer's.
T11b-13 (3.3, 7) Deeds are on for a temper when its record's weights sum above 0; the property fixture
     artifacts-small is P5-11 4.6 with every weight 1000 (artifacts_small_b here is H22's artifacts-small-a with the
     same weights, for H23 and the stress runs).
T11b-14 (4.2 deed 6, P5-11 6.12) A general or hero exiled by a deed keeps what it bears but faces no corruption
     draw and no sight test while in exile (FiguresSubsystem::corrupt_bearer and cast_out are fatal for a figure not
     of status 1; the spec does not say what the bearers' pass does with one).
T11b-15 (4.2 deed 6, P5-06 6.6) A general exiled by a deed is never appointed again (the appointment's pool of
     earlier generals takes living ones of status 1); its realm appoints another (13.1 AR8's "new appointment").
"""


def _pcr():
    import p3_conflict_reference as pcr
    return pcr


def _p506():
    import p5_06_figures_reference as p506
    return p506


def _p503():
    import p5_03_relations_reference as p503
    return p503


# ---------------------------------------------------------------------------
# Formulas (3.3, 5.3, 7), each as the spec writes it
# ---------------------------------------------------------------------------

def weights(t, tau):
    """3.3: w[1..7] of temper tau' (1 warlike, 3 grasping) as a list, deed d at index d - 1."""
    rec = t.get("deed_weight_warlike" if tau == WARLIKE else "deed_weight_grasping")
    if rec is None or tau not in (WARLIKE, GRASPING):
        return [0] * 7
    return [rec[d] for d in DEEDS]


def deeds_on(t, tau):
    return sum(weights(t, tau)) > 0


def pick_deed(ws, possible, u):
    """3.3: the first d of cand (ascending, w[d] > 0 and possible) with the cumulative weight above u; 0 when the
    candidate list is empty."""
    cum = 0
    for d in range(1, 8):
        if ws[d - 1] > 0 and d in possible:
            cum += ws[d - 1]
            if cum > u:
                return d
    return 0


def cand_weight(ws, possible):
    return sum(ws[d - 1] for d in range(1, 8) if ws[d - 1] > 0 and d in possible)


def act_of(tau, k):
    """3.3 choose_act: base + k, k = pick(D, 2): warlike 1 or 2, grasping 3 or 4."""
    return (1 if tau == WARLIKE else 3) + k


def repeat_term(n, per, cap):
    """5.3: min(n x cast_repeat_permille, cast_repeat_max_permille)."""
    return min(n * per, cap)


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def q_ruler_n(t, temper, reign_pm, n):
    """P5-11a 5.2 with 5.3's term before the clamp."""
    q = t["cast_out_permille"]["ruler"] + t["cast_temper_permille"][p511a.TEMPERS[temper]] + (
        t["cast_reign_permille"] if reign_pm >= t["cast_reign_long_permille"] else 0)
    q += repeat_term(n, t.get("cast_repeat_permille", 0), t.get("cast_repeat_max_permille", 0))
    return clamp(q, 0, t["cast_max_permille"])


def q_bearer_n(t, role, skill, slew_might, n):
    if role == GENERAL:
        q = t["cast_out_permille"]["general"] + (t["cast_skill_permille"] if skill >= t["cast_skill_min"] else 0)
    else:
        q = t["cast_out_permille"]["hero"] + (t["cast_slayer_permille"] if slew_might > 0 else 0)
    q += repeat_term(n, t.get("cast_repeat_permille", 0), t.get("cast_repeat_max_permille", 0))
    return clamp(q, 0, t["cast_max_permille"])


def corruptions_before(A, aid):
    """5.3 n: the events 117 and 118 of artifact aid appended so far (its whole line), from the replay's log."""
    return sum(1 for x in A.log if x[1] in ("corrupted", "bearer corrupted") and x[2] == aid)


def q_ruler(t, temper, reign_pm, A, aid):
    return q_ruler_n(t, temper, reign_pm, corruptions_before(A, aid))


def q_bearer(t, role, skill, slew_might, A, aid):
    return q_bearer_n(t, role, skill, slew_might, corruptions_before(A, aid))


def fallback_messages(t):
    """7 the data check artifacts_deed_fallback: in each weight record all seven 0 or tyranny >= 1."""
    out = []
    for word in ("warlike", "grasping"):
        rec = t["deed_weight_" + word]
        if any(rec[d] for d in DEEDS) and rec["tyranny"] < 1:
            out.append("deed_weight_%s: tyranny must be at least 1 when any deed weight is set" % word)
    return out


def tuning_messages(t):
    """7: the five fields' bounds (the reference's form; the loader's message words are its own)."""
    out = []
    for word in ("warlike", "grasping"):
        for d in DEEDS:
            v = t["deed_weight_" + word][d]
            if not 0 <= v <= 1000:
                out.append("deed_weight_%s.%s %d outside [0, 1000]" % (word, d, v))
    for n_, lo, hi in pdr.ARTIFACTS_FIELDS_033:
        if not lo <= t[n_] <= hi:
            out.append("%s %d outside [%d, %d]" % (n_, t[n_], lo, hi))
    return out


def summary_order(items):
    """10.4 on (id, evil, S, events 117 to 119, holdings): the ids shown, in L order."""
    L = sorted(items, key=lambda a: (0 if a[1] else 1, a[2], -a[3], -a[4], a[0]))
    shown = L[:SUMMARY_ARTIFACTS_MAX]
    r = sum(1 for a in shown if a[2] <= 2)
    if r < RESERVED:
        extra = [a for a in L[SUMMARY_ARTIFACTS_MAX:] if a[2] <= 2][:RESERVED - r]
        drop = []
        for a in reversed(shown):
            if len(drop) == len(extra):
                break
            if a[2] >= 3:
                drop.append(a)
        extra = extra[:len(drop)]
        keep = [a for a in shown if a not in drop] + extra
        shown = sorted(keep, key=lambda a: L.index(a))
    return [a[0] for a in shown]


# ---------------------------------------------------------------------------
# 4.1 the targets (no draw) and 4.2 the commits, over the replay's World w
# ---------------------------------------------------------------------------

def _held_back(w, c, b):
    n = len(w.held_back_log)
    r = w.held_back(c, b, "deed")
    del w.held_back_log[n:]
    return r


def war_target(w, c):
    """4.1 W: the claimed b with the largest strain (ties smallest b), 0 none."""
    pcr = _pcr()
    if any(x["open"] and x["a"] == c for x in w.wars) or w.hides(c):
        return 0
    best = None
    for b in w.avc():
        if b == c or (c, b) not in w.claim or (c, b) not in w.contact:
            continue
        if w.at_war(c, b) or not w.past_truce(c, b):
            continue
        if w.year < w.civ(b)["founded_year"] + w.ct["shelter_years"]:
            continue
        if _held_back(w, c, b):
            continue
        if getattr(w, "vassalage", None) is not None and w.vassalage.bound(c, b):
            continue   # FA-01 8.1: a bound pair is never a deed war target
        if pcr.FLAGS["odds"] and w.odds(c, b) < w.odds_min(c):
            continue
        if not w.allowed(c, b, w.front(c, b)):
            continue
        k = (-w.strain.get((c, b), 0), b)
        if best is None or k < best[0]:
            best = (k, b)
    return best[1] if best is not None else 0


def claim_goal(w, c, b, fr):
    """4.1 C: the region the claim loop of P3-06 5.3 would choose (wronged land, wanted land, the target key)."""
    t = w.ct
    ra = w.race_c(c)
    wr = w.wronged.get((c, b), set())
    wanted = set(w.wanted_held(c))
    return min(fr, key=lambda e: (0 if (e[0] in wr and w.owner[e[0]][0] == b) else 1,
                                  0 if (e[0] in wanted and w.owner[e[0]][0] == b) else 1,
                                  -(w.geo.sigma(e[0], ra) - t["cost_penalty"] * e[1]), e[0]))[0]


def claim_target(w, c):
    """4.1 C: (b, goal) or None."""
    if w.hides(c):
        return None
    best = None
    for b in w.avc():
        if b == c or (c, b) not in w.contact or (c, b) in w.claim or w.at_war(c, b) or not w.past_truce(c, b):
            continue
        if getattr(w, "vassalage", None) is not None and w.vassalage.bound(c, b):
            continue   # FA-01 8.1: nor a deed claim target
        fr = w.allowed(c, b, w.front(c, b))
        if not fr:
            continue
        k = (-w.strain.get((c, b), 0), b)
        if best is None or k < best[0]:
            best = (k, b, fr)
    if best is None:
        return None
    return best[1], claim_goal(w, c, best[1], best[2])


def betray_target(w, c):
    """4.1 B: the ally with the smallest disposition (ties smallest b), 0 none."""
    al = w.alliances
    if al is None:
        return 0
    pcr = _pcr()
    best = None
    for k in sorted(al.alliances):
        if c not in k or pcr.sym_key(k[0], k[1], "alliance") not in w.relations:
            continue
        if al.alliances[k].get("spurn_pending") is not None:
            continue
        b = k[1] if k[0] == c else k[0]
        if w.civ(b)["ended_year"] is not None:   # P11b-R4 (engine R11b-8): an ended ally is no candidate
            continue
        key = (al.d(c, b), b)
        if best is None or key < best[0]:
            best = (key, b)
    return best[1] if best is not None else 0


def expel_target(w, c):
    """4.1 X (reading T11b-4): (s, g) of the largest people (ties smallest s, then g), or None."""
    rel = w.race_relations
    if rel is None:
        return None
    t = rel.t
    if c in rel.last_expel and w.year - rel.last_expel[c] < t["expel_gap_years"]:
        return None
    cv = w.civ(c)
    # P11b-R4 (engine R11b-6): the realm need only not have ended (4.1 X lists no visibility or lying-low test);
    # the settlement is c's in relations' record and in the state (owner_civ)
    if cv["ended_year"] is not None:
        return None
    best = None
    for s in range(1, rel.known + 1):
        x = w.stl(s)
        if not w.standing(x) or not w.visible(x):
            continue
        st = rel.sh[s]
        if st["o"] != c or x["owner_civ"] != c:
            continue
        for g in sorted(st["e"]):
            en = st["e"][g]
            if g == st["q"] or en["standing"] > _p503().TOLERATED or en["share"] > t["expel_share_max"]:
                continue
            n = x["population"] * en["share"] // 1000
            if n < t["migrate_min"]:
                continue
            key = (-n, s, g)
            if best is None or key < best:
                best = key
    return (best[1], best[2]) if best is not None else None


def _p508():
    import p5_08_pantheon_reference as p508
    return p508


def suppress_target(w, c):
    """4.1 S: the smallest k of an open cult_in (k, c), founded in an earlier step, of a god not of camp 2, not c's
    faith; 0 none."""
    pv = w.pantheon
    if pv is None:
        return 0
    fk = pv.faith_of(c)
    ks = []
    for key in pv.cult_in_keys():
        k = key[1]
        if key[3] != c or key not in w.relations:
            continue
        cult = pv.cults[k - 1]
        if cult["serial"] == w.serial or pv.gods[cult["god"]]["camp"] == EVIL or k == fk:
            continue
        ks.append(k)
    return min(ks) if ks else 0


def exile_target(w, c):
    """4.1 E (reading T11b-6): a serving general, else an idle one, else the hero; 0 none."""
    fv = w.figures
    if fv is None:
        return 0
    p506 = _p506()
    serving = set()
    for war in sorted(fv.wars):
        if not w.war_open(war):
            continue
        for g in fv.wars[war]["gen"].values():
            if g:
                serving.add(g)
    gens = [f["id"] for f in fv.figs if f["role"] == p506.GENERAL and f["civ"] == c and f["status"] == p506.ALIVE]
    s = [f for f in gens if f in serving]
    if s:
        return s[0]
    if gens:
        return gens[0]
    h = fv.hero.get(c, 0)
    if h and fv.fig(h)["status"] == p506.ALIVE and fv.fig(h)["role"] == p506.HERO:
        return h
    return 0


def possible(w, c, quiet):
    """3.3: the possible deeds (tyranny always)."""
    out = {7}
    if not quiet and war_target(w, c):
        out.add(1)
    if claim_target(w, c) is not None:
        out.add(2)
    if betray_target(w, c):
        out.add(3)
    if expel_target(w, c) is not None:
        out.add(4)
    if suppress_target(w, c):
        out.add(5)
    if exile_target(w, c):
        out.add(6)
    return out


def _keys(A):
    w = A.w
    for s in STREAMS:
        if s not in w.keys:
            w.keys[s] = cr.stream_key(A.inp.seed, s)


def choose(A, c, a, tau, tj, jkey, quiet):
    """3.3 choose_deed and choose_act: (d, act); (0, 0) when deeds are off for tau' (no draw, I5)."""
    ws = weights(A.t, tau)
    if sum(ws) == 0:
        return 0, 0
    _keys(A)
    w = A.w
    poss = possible(w, c, quiet)
    W = cand_weight(ws, poss)
    u = _p506().pick(pnr.draw(w.keys[STREAMS[0]], tj, a["id"], c, jkey), W)
    d = pick_deed(ws, poss, u)
    act = act_of(tau, _p506().pick(pnr.draw(w.keys[STREAMS[1]], tj, a["id"], c, jkey), 2)) if d == 7 else 0
    A.log.append((w.year, "deed", a["id"], c, tau, d, act, tuple(sorted(poss)), u, W, tj, jkey))
    return d, act


def _fatal(d, c, e):
    _pcr().fatal("history: artifacts: deed %d of c%d at e%d cannot be committed" % (d, c, e))


def commit(A, d, c, a, tau, e, act, quiet):
    """4.2: the deed's event(s) and effects."""
    w = A.w
    pcr = _pcr()
    p506 = _p506()
    if d == 1:
        b = war_target(w, c)
        wd = w.declare(c, b, False) if b and not quiet else None
        if wd is None:
            _fatal(d, c, e)
        al, fv = w.alliances, w.figures
        if al is not None:   # AlliancesSubsystem::answer_declaration(ctx, w, true)
            al.betrayal(wd, c, b, deed=True)
            al.trade_war(wd, c, b)
            al.calls(wd, c, b)
            al.answered.add(wd)
        if getattr(w, "vassalage", None) is not None:   # FA-01 12: VassalageSubsystem::answer_declaration(ctx, w)
            w.vassalage.answer_declaration(wd)
        if fv is not None:   # FiguresSubsystem::answer_declaration(ctx, w)
            fv.name_by_deed(c, wd)
            fv.tally(c, "wars_declared")
            fv.declared(wd, c, b)
            fv.answered.add(wd)
        A.log.append((w.year, "deed war", c, b, wd, e))
    elif d == 2:
        tg = claim_target(w, c)
        if tg is None:
            _fatal(d, c, e)
        b, goal = tg
        # P11b-R3 (engine as built): the deed's claim is the claim loop's event (the seam reuses its body, 4.4), so it
        # cites the loop's own cause (the holder's owner event of the goal, or the founding of b's largest settlement
        # seen there) as well as e
        if w.owner[goal][0] == b:
            lc = w.owner[goal][1]
        else:
            lc = min((s for s in w.svis_seen(b) if s["region"] == goal),
                     key=lambda s: (-s["population"], s["id"]))["founding_event"]
        cs = tuple(sorted({lc, e} - {0}))
        if w.owner[goal][0] == b or not pcr.FLAGS["claim39"]:
            x = w.append("claim", region=goal, participants=(("claimant", CIV, c), ("holder", CIV, b)), causes=cs)
        else:
            ss = sorted(s["id"] for s in w.svis_seen(b) if s["region"] == goal)[:pcr.MAX_PARTICIPANTS]
            x = w.append("claim_settlements", region=goal, participants=(("claimant", CIV, c), ("holder", CIV, b)) +
                         tuple(("settlement", SETTLEMENT, s) for s in ss), causes=cs)
        w.claim[(c, b)] = (x, goal)
        w.strain[(c, b)] = max(w.strain.get((c, b), 0), w.ct["claim_strain"] * 1000)
        w.weary_checks.append((w.year, "claim", b, goal))
        A.log.append((w.year, "deed claim", c, b, goal, x, e))
    elif d == 3:
        b = betray_target(w, c)
        if not b:
            _fatal(d, c, e)
        al = w.alliances
        k = (min(c, b), max(c, b))
        rec = al.alliances[k]
        x = w.append("alliance_betrayed", participants=(("betrayer", CIV, c), ("betrayed", CIV, b)),
                     values=(4, w.year - rec["year"]), causes=tuple(sorted({rec["renew_event"], e})))
        al.close_alliance(k, x)
        al.betrayed.add(k)
        al.credit(c, b, -al.t["betray_memory"], x)
        w.add_grudge(b, c, A.t["deed_betray_grudge"])
        al.log.append((w.year, "betrayed", c, b, x))
        A.log.append((w.year, "deed betray", c, b, x, e))
    elif d == 4:
        tg = expel_target(w, c)
        if tg is None:
            _fatal(d, c, e)
        s, g = tg
        rel = w.race_relations
        t = rel.t
        sx = w.stl(s)
        st = rel.sh[s]
        en = st["e"][g]
        P = sx["population"]
        n = P * en["share"] // 1000
        x = w.append("people_expelled", region=sx["region"], settlement=s,
                     participants=(("settlement", SETTLEMENT, s), ("civilization", CIV, c), ("race", RACE, g)),
                     values=(n, en["standing"], w.year - en["since_year"], 1),
                     causes=tuple(sorted({en["since_event"], e} - {0})))
        rel.last_expel[c] = w.year
        sx["population"] = P - n
        w.last_red[s] = x
        rest = {h: v["share"] for h, v in st["e"].items() if h != g}
        T = sum(rest.values())
        new = _p503().largest_remainder({h: v * 1000 for h, v in rest.items()}, 1000, T)
        st["e"] = {h: dict(st["e"][h], share=v) for h, v in new.items()}
        rel.changed.add(s)
        rel.displaced(s, g, n, x)
        rel.log.append((w.year, "expel", s, g, n))
        A.log.append((w.year, "deed expel", c, s, g, n, x, e))
        del t
    elif d == 5:
        if _p508().APPLY_REALM_ENDS:   # FA-04a 4: deed_suppress applies the pending realm ends first
            w.pantheon.apply_realm_ends()
        k = suppress_target(w, c)
        if not k:
            _fatal(d, c, e)
        pv = w.pantheon
        cult = pv.cults[k - 1]
        n0 = len(w.events)
        pv.suppress(k, c, cult["god"], cult, deed_cause=e)
        A.log.append((w.year, "deed suppress", c, k, n0 + 1, e))
    elif d == 6:
        fid = exile_target(w, c)
        if not fid:
            _fatal(d, c, e)
        fv = w.figures
        f = fv.fig(fid)
        h = fv.host_of(c)
        region = w.stl(w.civ(h)["capital"])["region"] if h else w.events[e - 1]["region"]   # reading T11b-5
        x = w.append("exiled", region=region,
                     participants=(("figure", FIGURE, fid), ("civilization", CIV, c)) + ((("host", CIV, h),) if h else ()),
                     values=(1 if h else 0, f["role"]), causes=tuple(sorted({e, f["start_event"]} - {0})))
        f["status"], f["place"], f["host"], f["exiled"] = p506.EXILE, (region if h else 0), h, 1
        for war in sorted(fv.wars):
            kw = fv.wars[war]
            for cc in kw["gen"]:
                if kw["gen"][cc] == fid:
                    kw["gen"][cc] = 0
                    if w.war_open(war):
                        kw["vacant"][cc] = True
        fv.close_all(fid, x, kinds=("served",))
        if fv.hero.get(c) == fid:
            fv.hero[c] = 0
        fv.log.append((w.year, "exiled", fid, c, h, x))
        A.log.append((w.year, "deed exile", c, fid, f["role"], x, e))
    elif d == 7:
        fv = w.figures
        r, st = A.corrupt_place(c)
        ruler = fv.reign_brief(c)["figure"] if fv is not None and fv.t["name_rulers"] else 0
        x = w.append(K120, region=r, settlement=st,
                     participants=(("civilization", CIV, c),) + ((("ruler", FIGURE, ruler),) if ruler else ()) +
                     (("artifact", ARTIFACT, a["id"]),), values=(act,), causes=(e,))
        A.log.append((w.year, "deed tyranny", c, act, x, e))
    else:
        _fatal(d, c, e)


# ---------------------------------------------------------------------------
# Rows: the reader checks of 8, the invariants of 11, the stats of 10.5, the v14 lines of 10
# ---------------------------------------------------------------------------

def _cites(r, x, e):
    return e in r.cause_list(x)


def deed_event_matches(r, d, c, x):
    """8.1: x of d's kind with c in the role the check names."""
    k = r.key(x)
    if k not in DEED_KEYS[d]:
        return False
    if d == 1:
        return r.one(x, "attacker") == c
    if d == 2:
        return r.one(x, "claimant") == c
    if d == 3:
        return r.one(x, "betrayer") == c and r.val(x, "motive") == 4
    if d == 4:
        return r.one(x, "civilization") == c and r.val(x, "turned") == 1
    if d == 5:
        return r.one(x, "civilization") == c
    if d == 6:
        return r.one(x, "civilization") == c and r.val(x, "driven") not in (None, 0)
    return r.one(x, "civilization") == c


def _citers(r):
    out = {}
    for x, cs in r.causes.items():
        for e in cs:
            out.setdefault(e, []).append(x)
    for e in out:
        out[e].sort()
    return out


def deed_events(r, citers=None):
    """{117 id: its deed event (the first event citing it of d's kind with c, of its year) or 0}."""
    citers = _citers(r) if citers is None else citers
    out = {}
    for e in r.of(K117):
        d = r.val(e, "deed") or 0
        if not d:
            continue
        c, y = r.one(e, "civilization"), r.year(e)
        x = next((x for x in citers.get(e, []) if x > e and r.year(x) == y and deed_event_matches(r, d, c, x)), 0)
        out[e] = x
    return out


def reader_problems(res):
    """8 items 1 to 6 (events ascending within each item), each `corrupt table 'event': row <k>: <reason>`."""
    r = p511.R(res)
    citers = _citers(r)
    de = deed_events(r, citers)
    out = []
    pre = "corrupt table 'event': row %d: "
    for e in r.of(K117):
        d = r.val(e, "deed")
        if d is None or not 0 <= d <= 7 or (d and not de.get(e)):
            out.append(pre % e + "artifact_corrupted deed %s has no deed event" % d)
    k117 = set(r.of(K117))
    for x in r.of(K120):
        cs = [e for e in r.cause_list(x) if e in k117]
        ok = len(cs) == 1
        if ok:
            e = cs[0]
            c = r.one(x, "civilization")
            ok = (r.one(e, "civilization") == c and r.year(e) == r.year(x) and r.val(e, "deed") == 7 and
                  r.one(e, "artifact") == r.one(x, "artifact"))
            tau, act = r.val(e, "temper"), r.val(x, "act")
            ok = ok and ((tau == 1 and act in (1, 2)) or (tau == 3 and act in (3, 4)))
            f = r.one(x, "ruler")
            ok = ok and (not f or p511.ruled_at(r, c, x)[0] == f)
        if not ok:
            out.append(pre % x + "tyranny does not follow its corruption")
    for x in r.of("alliance_betrayed"):
        m = r.val(x, "motive")
        b = r.one(x, "betrayer")
        cs = [e for e in r.cause_list(x) if e in k117]
        if m == 4:
            ok = any(r.one(e, "civilization") == b and r.year(e) == r.year(x) and r.val(e, "deed") in (1, 3)
                     for e in cs)
        else:
            wds = [y for y in r.cause_list(x) if r.key(y) == "war_declared"]
            ok = all(any(e in r.cause_list(y) for y in wds) for e in cs)
        if not ok:
            out.append(pre % x + "alliance_betrayed motive %s and its corruption disagree" % m)
    for x in r.of("exiled"):
        v = r.val(x, "driven")
        f, c = r.one(x, "figure"), r.one(x, "civilization")
        cs = r.cause_list(x)
        if v in (3, 4):
            fr = r.fig.get(f)
            ok = fr is not None and fr[3] == v and any(
                y in k117 and r.one(y, "civilization") == c and r.val(y, "deed") == 6 for y in cs)
        elif v == 0:
            ok = any(r.key(y) == "succession_disputed" for y in cs)
        else:
            ok = False
        if not ok:
            out.append(pre % x + "exiled driven %s and its causes disagree" % v)
    for x in r.of("people_expelled"):
        if r.val(x, "turned") == 1:
            c = r.one(x, "civilization")
            if not any(y in k117 and r.one(y, "civilization") == c and r.val(y, "deed") == 4 for y in r.cause_list(x)):
                out.append(pre % x + "people_expelled turned and its causes disagree")
        elif r.val(x, "turned") not in (0, None):
            out.append(pre % x + "people_expelled turned and its causes disagree")
    k119 = set(r.of(K119))
    for x in r.of("figure_died"):
        if any(y in k119 for y in r.cause_list(x)):
            out.append(pre % x + "figure_died cites a casting out")
    return out


def violations(res, t):
    """11 items 1, 3, 4, 5, 7 (death causes) on rows; 2 and 6 are the replay's, 7's text the report tests', 8 the
    P5-11 and P5-11a checks (run by the callers)."""
    r = p511.R(res)
    out = list(reader_problems(res))
    citers = _citers(r)
    de = deed_events(r, citers)
    for e in r.of(K117):
        tau, d = r.val(e, "temper"), r.val(e, "deed") or 0
        if deeds_on(t, tau) and not d:
            out.append("1: e%d of temper %d has no deed with deeds on" % (e, tau))
        if not deeds_on(t, tau) and d:
            out.append("1: e%d of temper %d has deed %d with deeds off" % (e, tau, d))
        if d and de.get(e):
            x = de[e]
            first = next((y for y in citers.get(e, []) if r.key(y) in DEED_KEYS[d]), 0)
            if first != x:
                out.append("1: e%d's deed event e%d is not the first of its kind citing it" % (e, x))
    # 3: the deed wars and their answers
    stops = sorted(set(r.of(K117)) | set(r.of(K118)) | set(r.of(K119)) | set(r.of(K120)))
    for e, x in sorted(de.items()):
        if r.val(e, "deed") != 1 or not x:
            continue
        if r.quiet(x):
            out.append("3: deed war e%d declared in a quiet step" % x)
        y = r.year(x)
        nxt = next((s for s in stops if s > x), None)
        cnt = {}
        for z in citers.get(x, []):
            k = r.key(z)
            if k not in ("alliance_betrayed", "trade_broken", "ally_joined_war", "ally_refused", "general_appointed"):
                continue
            if k == "general_appointed" and r.year(z) != y:
                continue   # reading T11b-12: a later vacancy's appointment
            if k == "general_appointed" and any(r.key(c) == "divine_champion" for c in r.cause_list(z)):
                continue   # lead ruling (P6-02 tests round three): a champion raised later in the year takes command
                #            of the open war by P5-08's rule; not an answer to the declaration
            cnt[k] = cnt.get(k, 0) + 1
            if r.year(z) != y or (nxt is not None and z > nxt):
                out.append("3: e%d (%s) answers deed war e%d outside its pass" % (z, k, x))
        for k in ("alliance_betrayed", "trade_broken"):
            if cnt.get(k, 0) > 1:
                out.append("3: deed war e%d has %d events %s" % (x, cnt[k], k))
    # 4: expulsions of one realm at least expel_gap_years apart (relations' tuning, when given)
    gap = t.get("_expel_gap_years")
    if gap:
        years = {}
        for x in r.of("people_expelled"):
            years.setdefault(r.one(x, "civilization"), []).append(r.year(x))
        for c, ys in years.items():
            ys.sort()
            for i in range(1, len(ys)):
                if ys[i] - ys[i - 1] < gap:
                    out.append("4: c%d expels in %d and %d" % (c, ys[i - 1], ys[i]))
    for x in r.of("people_expelled"):
        if r.val(x, "turned") == 1 and r.val(x, "standing") not in (0, 1):
            out.append("4: e%d expels a people of standing %s" % (x, r.val(x, "standing")))
    for e, x in de.items():
        if r.val(e, "deed") != 5 or not x:
            continue
        k, c = r.one(x, "faction"), r.one(x, "civilization")
        g = r.one(x, "god")
        if r.god.get(g, (0, "", -1))[2] == EVIL:
            out.append("4: deed suppression e%d of an evil god's cult" % x)
        for q in r.rel:
            if q[4] == "faith_of" and q[1] == k and q[3] == c and q[7] < x and (q[8] == 0 or q[8] > x):
                out.append("4: deed suppression e%d of c%d's own faith" % (x, c))
    # 5: an exiled general's served row closes with the exile; its later death is in exile
    for e, x in de.items():
        if r.val(e, "deed") != 6 or not x:
            continue
        f = r.one(x, "figure")
        for q in r.rel:
            if q[4] == "served" and q[1] == f and q[7] < x and (q[8] == 0 or q[8] > x):
                out.append("5: f%d's served row is open after its exile e%d" % (f, x))
        for z in r.of("figure_died"):
            if r.one(z, "figure") == f and z > x and r.val(z, "how") != 2:
                out.append("5: exiled f%d dies with how %s" % (f, r.val(z, "how")))
        fr = r.fig.get(f)
        if fr is not None and fr[14] not in (2, 3):   # status: in exile or died
            out.append("5: exiled f%d has status %d at E" % (f, fr[14]))
    return out


def stats_of_tables(res):
    """10.5, in this order."""
    r = p511.R(res)
    citers = _citers(r)
    de = deed_events(r, citers)
    e117, e118 = r.of(K117), r.of(K118)
    by = [0] * 8
    for e in e117:
        by[r.val(e, "deed") or 0] += 1
    skip = {r.kid.get(K117), r.kid.get(K118), r.kid.get(K119)}
    aft = sum(1 for e in e117 + e118 if any(r.ev[x][3] not in skip for x in citers.get(e, [])))
    beyond = sum(1 for e in e117 if any(r.ev[x][3] not in skip and x != de.get(e) for x in citers.get(e, [])))
    fought = claims = 0
    for e, x in de.items():
        if not x:
            continue
        d = r.val(e, "deed")
        if d == 1 and any(r.key(z) in FIGHT_KEYS for z in citers.get(x, [])):
            fought += 1
        if d == 2 and any(r.key(z) == "war_declared" and z > x for z in citers.get(x, [])):
            claims += 1
    st = [("dark_deeds", sum(by[1:]))] + [("deeds_" + DEEDS[d - 1], by[d]) for d in range(1, 8)] + [
        ("corruptions_aftermath", aft), ("corruptions_beyond_deed", beyond), ("deed_wars_fought", fought),
        ("deed_claims_pursued", claims)]
    assert tuple(k for k, _ in st) == STATS_KEYS
    return st


def figure_deeds(res):
    """10.3: P5-11a 8.6's deeds, a ruler's `corrupted by ar<id> <name>` gaining `, then <word> e<id>`."""
    r = p511.R(res)
    de = deed_events(r)
    xs = []
    for e in r.of(K117):
        f, _q = p511.ruled_at(r, r.one(e, "civilization"), e)
        if f:
            xs.append((e, f, "corrupted by"))
    for e in r.of(K118):
        xs.append((e, r.one(e, "figure"), "corrupted by"))
    for e in r.of(K119):
        xs.append((e, r.one(e, "figure"), "cast out"))
    out = {}
    for e, f, word in sorted(xs, key=lambda x: (x[2] == "cast out", x[0])):
        a = r.one(e, "artifact")
        s = "%s ar%d %s" % (word, a, r.arts[a][1])
        if r.key(e) == K117 and de.get(e):
            s += ", then %s e%d" % (DEED_WORD[r.val(e, "deed")], de[e])
        out.setdefault(f, []).append(s)
    return out


def earlier_epithets(res):
    """5.4, 10.3 (reading T11b-8): {figure: ` (the Wise before e<id>)`} for a figure with an event 119 and a
    corruption."""
    r = p511.R(res)
    ep = p511a.epithet_events(r)
    cast = {}
    for e in r.of(K119):
        cast.setdefault(r.one(e, "figure"), e)
    out = {}
    cor = {}
    for e in r.of(K118):
        cor.setdefault(r.one(e, "figure"), e)
    for e in r.of(K117):
        f, _q = p511.ruled_at(r, r.one(e, "civilization"), e)
        if f:
            cor.setdefault(f, e)
    for f, e119 in cast.items():
        if f in cor:
            x = ep.get(f, cor[f])
            # P11b-R2 (engine R11b-12): only a figure whose epithet event (a 117 or 118) comes after its first 119:
            # "the Wise before e<x>" of a figure who cast out after its fall would be false
            if x <= e119 or r.key(x) not in (K117, K118):
                continue
            out[f] = " (%s before e%d)" % (CAST_TEXT.get(r.val(e119, "role"), "?"), x)
    return out


def s_of(r, a):
    """10.4 S(a) (reading T11b-10)."""
    h = r.open_holding(a)
    st = h[4]
    if st == LOST:
        return 3 if r.key(h[12]) == K119 else 1
    return {HOARDED: 0, BURIED: 2, ENSHRINED: 4, BORNE: 5, KEPT: 6}[st]


def summary_items(r):
    out = []
    for a in sorted(r.arts.values()):
        n = len(p511.corruption_events(r, a[0])) + sum(1 for e in r.of(K119) if r.one(e, "artifact") == a[0])
        out.append((a[0], p511.is_evil(r, a), s_of(r, a[0]), n, len(r.hold[a[0]])))
    return out


def artifacts_block(res, level="full"):
    """10.4: P5-11a's lines with `, dark deeds <k>` on the count line and the summary order of 10.4."""
    r = p511.R(res)
    E = p511.end_year_of(res)
    lines = p511a.artifacts_block(res, "full" if level == "full" else "summary")
    k = sum(1 for e in r.of(K117) if r.val(e, "deed"))
    lines[0] += ", dark deeds %d" % k
    if level == "full":
        return lines
    shown = summary_order(summary_items(r))
    out = [lines[0]] + [p511a.artifact_line(r, r.arts[a], E) for a in shown]
    if len(r.arts) > SUMMARY_ARTIFACTS_MAX:
        out.append("  and %d more" % (len(r.arts) - SUMMARY_ARTIFACTS_MAX))
    return out


# ---------------------------------------------------------------------------
# Fixture data and runs
# ---------------------------------------------------------------------------

def use():
    _pcr().use_version(VERSION)


def artifacts_small_b_data(dat=None):
    """H23's tuning: artifacts-small-a (P5-11a 9) with every deed weight 1000."""
    return p511.with_artifacts(p511a.artifacts_small_a_data(dat), SMALL_B_EDITS)


def artifacts_small_data(dat=None):
    """14 item 7's artifacts-small at 0.33.0 (P5-11 4.6 with 7's weights 1000)."""
    return p511.with_artifacts(p511.artifacts_small_data(dat), SMALL_B_EDITS)


def run_problems(res, inp, dat):
    """11 on a replay: the rows (8, 11 items 1, 3 to 5, 7's deaths), P5-11a's and P5-11's, and the replay (2, 6)."""
    rows = dict(res)
    rows["region"] = [(x["id"], x["name"]) for x in inp.regions]
    rows["_map_size"] = None
    rows["_end"] = inp.params["span"] - 1
    w = res["_world"]
    t = dict(w.artifacts.t)
    if w.race_relations is not None:
        t["_expel_gap_years"] = w.race_relations.t["expel_gap_years"]
    out = p511a.run_problems(res, inp, dat)
    out += violations(rows, t)
    out += replay_problems(res)
    return out


def replay_problems(res):
    """11 items 2 and 6 on the replay's log: every event 117 with a deed has its logged choice (the possible set, the
    weights, stream 131 and, for tyranny, stream 132), the recorded deed and act are those of the draw; every sight
    test's q is 5.3's with n counted from the events appended before it."""
    w = res["_world"]
    A = w.artifacts
    r = p511.R(res)
    out = []
    choices = [x for x in A.log if x[1] == "deed"]
    k117 = r.of(K117)
    withd = [e for e in k117 if r.val(e, "deed")]
    if len(choices) < len(withd):
        out.append("2: %d deeds recorded, %d choices logged" % (len(withd), len(choices)))
    ci = iter(choices)
    for e in k117:
        tau = r.val(e, "temper")
        if not deeds_on(A.t, tau):
            continue
        ch = next(ci, None)
        if ch is None:
            out.append("2: e%d has no logged choice" % e)
            break
        _y, _k, aid, c, tau2, d, act, poss, u, W, tj, jkey = ch
        ws = weights(A.t, tau)
        uu = _p506().pick(pnr.draw(w.keys[STREAMS[0]], tj, aid, c, jkey), W)
        if (aid, c, tau2) != (r.one(e, "artifact"), r.one(e, "civilization"), tau) or uu != u or \
                pick_deed(ws, set(poss), u) != r.val(e, "deed") or cand_weight(ws, set(poss)) != W:
            out.append("2: e%d's deed %s is not the draw's" % (e, r.val(e, "deed")))
        if d == 7:
            want = act_of(tau, _p506().pick(pnr.draw(w.keys[STREAMS[1]], tj, aid, c, jkey), 2))
            xs = [x for x in r.of(K120) if e in r.cause_list(x)]
            if not xs or r.val(xs[0], "act") != want:
                out.append("2: e%d's tyranny act is not stream 132's" % e)
    return out


def paths_of(res):
    """The paths of P5-11b a run shows (rows and the replay's log)."""
    r = p511.R(res)
    seen = set()
    de = deed_events(r)
    for e in r.of(K117):
        d = r.val(e, "deed")
        if d:
            seen.add("deed %s" % DEEDS[d - 1])
            if r.key(r.cause_list(e)[-1]) == "cult_adopted" or any(r.key(x) == "cult_adopted" for x in r.cause_list(e)):
                seen.add("deed of a faith corruption")
    for e, x in de.items():
        if r.val(e, "deed") == 1 and x:
            if any(r.key(z) == "alliance_betrayed" and r.val(z, "motive") == 4 for z in r.of("alliance_betrayed")
                   if x in r.cause_list(z)):
                seen.add("deed war betrays an ally")
            if any(x in r.cause_list(z) for z in r.of("ally_joined_war")):
                seen.add("deed war call joined")
            if any(x in r.cause_list(z) for z in r.of("general_appointed")):
                seen.add("deed war general appointed")
            if any(x in r.cause_list(z) for z in r.of("trade_broken")):
                seen.add("deed war trade broken")
        if r.val(e, "deed") == 6 and x:
            seen.add("deed exile of a %s" % ("general" if r.val(x, "driven") == 3 else "hero"))
        if r.val(e, "deed") == 2 and x:
            seen.add("deed claim kind %s" % r.key(x))
    for z in r.of("alliance_betrayed"):
        if r.val(z, "motive") in (0, 1, 2, 3) and any(r.key(y) == K117 for y in r.cause_list(z)):
            seen.add("C7 betrayal")
    w = res.get("_world")
    if w is not None:
        for x in w.artifacts.log:
            if x[1] == "deed" and x[5] == 7 and x[7] == (7,):
                seen.add("tyranny fallback")
            if x[1] == "deed wait":
                seen.add("Q4 wait")
        if any(x[1] == "deed" and x[5] and _quiet_year(r, x[0]) for x in w.artifacts.log):
            seen.add("deed in a quiet step")
    k119 = set(r.of(K119))
    for z in r.of("figure_died"):
        f = r.one(z, "figure")
        fr = r.fig.get(f)
        if fr is not None and fr[3] == RULER:
            for q in r.rel:
                if q[4] == "ruled" and q[1] == f and q[7] in k119:
                    seen.add("ruler named by the casting-out dies")
    if earlier_epithets(res):
        seen.add("the Wise before")
    return seen


def _quiet_year(r, y):
    return any(r.year(e) == y and r.quiet(e) for e in r.of(K117))


REQUIRED_PATHS = tuple("deed %s" % d for d in DEEDS) + ("tyranny fallback", "deed war general appointed")
REPORTED_PATHS = ("deed war betrays an ally", "deed war call joined", "deed war trade broken", "deed exile of a general",
                  "deed exile of a hero", "deed claim kind claim", "deed claim kind claim_settlements", "C7 betrayal",
                  "Q4 wait", "deed in a quiet step", "deed of a faith corruption",
                  "ruler named by the casting-out dies", "the Wise before")
FIXTURE_SEEDS = p511a.FIXTURE_SEEDS


# ---------------------------------------------------------------------------
# Units (14 items 1, 2, 4 by hand)
# ---------------------------------------------------------------------------

def shipped_tuning():
    pdr.use_version(VERSION)
    return dict(pdr.load_root("game/data", kinds=("history",))["history"])


def check_units(c):
    ws = [500, 250, 100, 100, 0, 100, 50]   # 3.3 warlike starts
    allp = set(range(1, 8))
    c.eq("3.3 W with every deed possible", cand_weight(ws, allp), 1100)
    for u, want in ((0, 1), (499, 1), (500, 2), (749, 2), (750, 3), (849, 3), (850, 4), (949, 4), (950, 6),
                    (1049, 6), (1050, 7), (1099, 7)):
        c.eq("3.3 the pick at u = %d" % u, pick_deed(ws, allp, u), want)
    c.eq("3.3 a zero weight is never a candidate", pick_deed(ws, {5, 7}, 0), 7)
    c.eq("3.3 W without war", cand_weight(ws, allp - {1}), 600)
    c.eq("3.3 the pick without war at u = 0", pick_deed(ws, allp - {1}, 0), 2)
    c.eq("3.3 the pick without war at u = 249", pick_deed(ws, allp - {1}, 249), 2)
    c.eq("3.3 the pick without war at u = 250", pick_deed(ws, allp - {1}, 250), 3)
    c.eq("3.3 tyranny alone", (cand_weight(ws, {7}), pick_deed(ws, {7}, 0), pick_deed(ws, {7}, 49)), (50, 7, 7))
    g = [0, 100, 300, 200, 200, 150, 50]   # grasping starts
    c.eq("3.3 grasping W", cand_weight(g, allp), 1000)
    c.eq("3.3 grasping: war weight 0 excluded", pick_deed(g, allp, 0), 2)
    c.eq("3.3 grasping u = 399", pick_deed(g, allp, 399), 3)
    c.eq("3.3 grasping u = 400", pick_deed(g, allp, 400), 4)
    c.eq("3.3 grasping suppress at u = 600", pick_deed(g, allp, 600), 5)
    c.eq("3.3 grasping exile at u = 800", pick_deed(g, allp, 800), 6)
    c.eq("3.3 grasping tyranny at u = 950", pick_deed(g, allp, 950), 7)
    c.eq("3.3 act warlike", (act_of(1, 0), act_of(1, 1)), (1, 2))
    c.eq("3.3 act grasping", (act_of(3, 0), act_of(3, 1)), (3, 4))
    t = dict(deed_weight_warlike=dict(zip(DEEDS, ws)), deed_weight_grasping={d: 0 for d in DEEDS})
    c.eq("3.3 deeds on warlike, off grasping", (deeds_on(t, 1), deeds_on(t, 3)), (True, False))
    c.eq("3.3 weights of tau 0", weights(t, 0), [0] * 7)
    # 5.3
    c.eq("5.3 repeat n = 0", repeat_term(0, 100, 300), 0)
    c.eq("5.3 repeat n = 1", repeat_term(1, 100, 300), 100)
    c.eq("5.3 repeat n = 3 (at the cap)", repeat_term(3, 100, 300), 300)
    c.eq("5.3 repeat n = 7 (capped)", repeat_term(7, 100, 300), 300)
    ct = dict(cast_out_permille=dict(ruler=200, general=200, hero=200),
              cast_temper_permille=dict(steady=50, warlike=-150, peaceable=100, grasping=-150, just=250),
              cast_reign_permille=150, cast_reign_long_permille=500, cast_skill_permille=200, cast_skill_min=800,
              cast_slayer_permille=200, cast_max_permille=600, cast_repeat_permille=100, cast_repeat_max_permille=300)
    c.eq("5.3 q ruler steady short n 0", q_ruler_n(ct, 0, 0, 0), 250)
    c.eq("5.3 q ruler steady short n 1", q_ruler_n(ct, 0, 0, 1), 350)
    c.eq("5.3 q ruler steady short n 2", q_ruler_n(ct, 0, 0, 2), 450)
    c.eq("5.3 q ruler just long n 3 (clamped at cast_max)", q_ruler_n(ct, 4, 500, 3), 600)
    c.eq("5.3 q ruler warlike n 0 (temper -150)", q_ruler_n(ct, 1, 0, 0), 50)
    c.eq("5.3 the term before the clamp at 0", q_ruler_n(dict(ct, cast_out_permille=dict(ruler=0, general=0, hero=0),
                                                              cast_temper_permille=dict(ct["cast_temper_permille"],
                                                                                        warlike=-400)), 1, 0, 2), 0)
    c.eq("5.3 q general skilled n 2", q_bearer_n(ct, 3, 800, 0, 2), 600)
    c.eq("5.3 q hero n 1", q_bearer_n(ct, 4, 0, 0, 1), 300)
    c.eq("5.3 off with repeat 0", q_ruler_n(dict(ct, cast_repeat_permille=0), 0, 0, 5), 250)
    # 7 the data check
    ok = dict(deed_weight_warlike=dict(zip(DEEDS, ws)), deed_weight_grasping=dict(zip(DEEDS, g)))
    c.eq("7 fallback passes", fallback_messages(ok), [])
    c.eq("7 all zero passes", fallback_messages(dict(ok, deed_weight_grasping={d: 0 for d in DEEDS})), [])
    c.eq("7 warlike tyranny 0", fallback_messages(dict(ok, deed_weight_warlike=dict(ok["deed_weight_warlike"],
                                                                                     tyranny=0))),
         ["deed_weight_warlike: tyranny must be at least 1 when any deed weight is set"])
    c.eq("7 grasping tyranny 0", fallback_messages(dict(ok, deed_weight_grasping=dict(zip(DEEDS, (0, 0, 0, 0, 1, 0, 0))))),
         ["deed_weight_grasping: tyranny must be at least 1 when any deed weight is set"])
    c.eq("7 both", fallback_messages(dict(deed_weight_warlike=dict(zip(DEEDS, (1, 0, 0, 0, 0, 0, 0))),
                                          deed_weight_grasping=dict(zip(DEEDS, (0, 1, 0, 0, 0, 0, 0))))),
         ["deed_weight_warlike: tyranny must be at least 1 when any deed weight is set",
          "deed_weight_grasping: tyranny must be at least 1 when any deed weight is set"])
    # 10.4
    items = [(i, False, 6, 0, 1) for i in range(1, 11)] + [(11, False, 0, 0, 2), (12, False, 2, 0, 1)]
    c.eq("10.4 two reserved replace the last two kept", summary_order(items), [11, 12, 1, 2, 3, 4, 5, 6])
    items2 = [(i, False, 6, 0, 1) for i in range(1, 9)] + [(9, False, 1, 0, 1)] + [(10, True, 6, 3, 1)]
    c.eq("10.4 evil first, one reserved", summary_order(items2), [10, 9, 1, 2, 3, 4, 5, 6])
    items3 = [(i, False, 2, 0, 1) for i in range(1, 4)] + [(i, False, 6, 0, 1) for i in range(4, 12)]
    c.eq("10.4 enough reserved already", summary_order(items3), [1, 2, 3, 4, 5, 6, 7, 8])
    items4 = [(i, True, 6, 1, 1) for i in range(1, 10)] + [(10, False, 0, 0, 1)]
    c.eq("10.4 evil kept outrank a hoard but one is reserved", summary_order(items4), [1, 2, 3, 4, 5, 6, 7, 10])
    items5 = [(i, False, 3, 0, 1) for i in range(1, 9)] + [(9, False, 4, 0, 1), (10, False, 2, 0, 1)]
    c.eq("10.4 cast out (3) yields to a buried one", summary_order(items5), [10, 1, 2, 3, 4, 5, 6, 7])
    c.eq("10.4 a short list is all shown", summary_order([(1, False, 6, 0, 1), (2, False, 0, 0, 1)]), [2, 1])


def check_data(c):
    """14 item 1 on game/data (with the listing while it lacks the items)."""
    h = shipped_tuning()
    t = h["artifacts"]
    c.eq("7 field order", list(t)[-5:], ["deed_weight_warlike", "deed_weight_grasping", "deed_betray_grudge",
                                         "cast_repeat_permille", "cast_repeat_max_permille"])
    c.eq("7 record keys", (list(t["deed_weight_warlike"]), list(t["deed_weight_grasping"])), (list(DEEDS), list(DEEDS)))
    c.eq("7 the shipped data pass artifacts_deed_fallback", fallback_messages(t), [])
    c.eq("7 the shipped data pass the bounds", tuning_messages(t), [])
    c.eq("7 a weight above 1000", tuning_messages(dict(t, deed_weight_warlike=dict(t["deed_weight_warlike"], war=1001))),
         ["deed_weight_warlike.war 1001 outside [0, 1000]"])
    c.eq("7 deed_betray_grudge above 10000", tuning_messages(dict(t, deed_betray_grudge=10001)),
         ["deed_betray_grudge 10001 outside [0, 10000]"])
    d = pdr.artifacts_code_defaults_033(pdr.artifacts_spec_history())
    c.eq("7 code defaults: deeds off, no repeat", (sum(d["deed_weight_warlike"].values()),
                                                   sum(d["deed_weight_grasping"].values()), d["deed_betray_grudge"],
                                                   d["cast_repeat_permille"], d["cast_repeat_max_permille"]),
         (0, 0, 0, 0, 0))
    rep = {e["kind"]: e for e in h["report"]["events"]}
    c.eq("6.2 kind 120 salience", rep[K120]["salience"], 45)
    c.ok("6.2 kind 120 last", h["report"]["events"][-1]["kind"] == K120)
    for k, s in (("war_declared", 70), ("claim", 35), ("people_expelled", 40), ("cult_suppressed", 50),
                 ("exiled", 25), (K119, 50)):
        c.eq("6.2 %s salience" % k, rep[k]["salience"], s)
    if pdr.FALLBACK_033_USED:
        print("note: the data root lacks P5-11b items; read with the listing for %s" %
              ", ".join(sorted(pdr.FALLBACK_033_USED)))


def check_render(c):
    """14 items 1, 4: the templates of 6.2 on hand-made events, the form bare, 5.4's rule on a view of rows."""
    pe.use_version(VERSION)
    dat = pdr.load_root("game/data")
    report = [(e["kind"], e["salience"], e["template"]) for e in dict(dat["history"])["report"]["events"]]
    cat = {k["key"]: k for k in pe.event_catalogue(report)}
    for key in (K120, "war_declared", "claim", "people_expelled", "cult_suppressed", "exiled", "alliance_betrayed",
                "battle_led", "sacked", K119):
        c.eq("6.2 %s passes template_problem" % key, pe.template_problem(cat[key], cat[key]["templ"]), None)
    c.eq("6.1 kind 120", [(k["id"], k["key"], k["caused"], k["region_use"], k["settlement_use"],
                           [(r["role"], r["type"], r["min"], r["max"]) for r in k["roles"]], k["values"])
                          for k in pe.COMPILED if k["id"] == 120],
         [(120, K120, 1, 1, 2, [("civilization", 3, 1, 1), ("ruler", 6, 0, 1), ("artifact", 10, 1, 1)], ["act"])])
    c.eq("6.1 values of 117, 82, 62", [k["values"] for k in pe.COMPILED if k["id"] in (62, 82, 117)],
         [["people", "standing", "years", "turned"], ["hosted", "driven"], ["temper", "deed"]])
    bad = dict(cat[K120], templ="{civilization:bare} did it.")
    c.eq("14 item 1 the form bare on a civilization role is refused", pe.template_problem(bad, bad["templ"]),
         "form 'bare' needs a figure role at byte 0")
    names = {(CIV, 1): "The Kingdom of Cear", (CIV, 2): "The Court of Cooglie", (CIV, 4): "The House of Finen",
             (FIGURE, 7): "Aldric II the Dark", (FIGURE, 5): "Thrain the Butcher", (GOD, 3): "Slakkugg",
             (ARTIFACT, 3): "The Sword of Aetho", (REGION, 7): "the Greyfells", (RACE, 2): "Elf",
             (SETTLEMENT, 9): "Ardhal", (7, 4): "the Cult of the Black Moon"}
    plural = {(RACE, 2): "Elves"}
    forms = {3: "a sword"}

    def view(eid, key, parts, values, causes=(), extra=None, ruler=0):
        evs = {eid: dict(year=900, end_year=900, kind=cat[key]["id"], region=7, settlement=9,
                         participants=[(i + 1, s, t, x) for i, (s, t, x) in enumerate(parts)],
                         values=dict(enumerate(values, 1)), causes=list(causes))}
        for cid, ckey in (extra or {}).items():
            evs[cid] = dict(year=899, end_year=899, kind=cat[ckey]["id"], region=7, settlement=0, participants=[],
                            values={}, causes=[])
        return dict(catalogue={k["id"]: k for k in cat.values()}, events=evs,
                    name=lambda t, x, form: (forms[x] if form == "kind" else plural[(t, x)] if form == "plural"
                                             else names[(t, x)]),
                    region_at=lambda r_, e: names[(REGION, r_)], region_at_year=lambda r_, y: names[(REGION, r_)],
                    ruler_at=lambda c_, e: ruler, god_title=lambda g: "the Plague-Bringer",
                    plain6={7: "Aldric II", 5: "Thrain"})

    def rr(eid, key, parts, values, causes=(), extra=None, ruler=0):
        return pe.render(view(eid, key, parts, values, causes, extra, ruler), eid)

    def sq(key):
        return {r["role"]: r["seq"] for r in cat[key]["roles"]}
    s = sq(K120)
    ty = ((s["civilization"], CIV, 2), (s["artifact"], ARTIFACT, 3))
    for act, words in ((1, "put the elders of its seat to the sword"), (2, "filled its dungeons with its own folk"),
                       (3, "taxed its people to hunger"), (4, "seized the treasures of its lords and temples")):
        c.eq("6.2 tyranny act %d" % act, rr(60, K120, ty, (act,), (5,), {5: K117}),
             "With its heart turned dark, the Court of Cooglie %s." % words)
    c.eq("6.2 tyranny under its ruler", rr(60, K120, ty + ((s["ruler"], FIGURE, 7),), (1,), (5,), {5: K117}, ruler=7),
         "With its heart turned dark, the Court of Cooglie under Aldric II the Dark put the elders of its seat to the "
         "sword.")
    s = sq("war_declared")
    wd = ((s["attacker"], CIV, 2), (s["defender"], CIV, 4))
    c.eq("6.2 war_declared citing a 117", rr(61, "war_declared", wd, (), (5,), {5: K117}),
         "The Court of Cooglie declared war on the House of Finen over the Greyfells, goaded by a dark gift.")
    c.eq("6.2 war_declared without", rr(61, "war_declared", wd, (), (5,), {5: "claim"}),
         "The Court of Cooglie declared war on the House of Finen over the Greyfells.")
    s = sq("claim")
    cl = ((s["claimant"], CIV, 2), (s["holder"], CIV, 4))
    c.eq("6.2 claim citing a 117 (the spec's sample)", rr(62, "claim", cl, (), (5,), {5: K117}),
         "Goaded by a dark gift, the Court of Cooglie laid claim to the Greyfells, held by the House of Finen.")
    s = sq("people_expelled")
    px = ((s["settlement"], SETTLEMENT, 9), (s["civilization"], CIV, 2), (s["race"], RACE, 2))
    c.eq("6.2 people_expelled turned 1 (reading T11b-2)", rr(63, "people_expelled", px, (40, 1, 120, 1), (5,), {5: K117}),
         "Turned against the Elves, the Court of Cooglie drove them out of Ardhal, where it had tolerated them for 120 "
         "years; 40 left.")
    c.eq("6.2 people_expelled turned 0", rr(63, "people_expelled", px, (40, 0, 1, 0), (5,), {5: "peoples_met"}),
         "Hating the Elves, the Court of Cooglie drove them out of Ardhal, where it had held them as subjects for one "
         "year; 40 left.")
    s = sq("cult_suppressed")
    cs = ((s["faction"], 7, 4), (s["god"], GOD, 3), (s["civilization"], CIV, 2))
    c.eq("6.2 cult_suppressed by a deed", rr(64, "cult_suppressed", cs, (0,), (5, 6), {5: "cult_founded", 6: K117}),
         "Its heart turned by a dark gift, the Court of Cooglie put down the Cult of the Black Moon.")
    s = sq("exiled")
    ex = ((s["figure"], FIGURE, 5), (s["civilization"], CIV, 2), (s["host"], CIV, 4))
    c.eq("6.2 exiled general with a host", rr(65, "exiled", ex, (1, 3), (5,), {5: K117}),
         "Thrain the Butcher, the general of the Court of Cooglie, was driven out by its ruler and went into exile "
         "with the House of Finen.")
    c.eq("6.2 exiled hero without a host", rr(65, "exiled", ex[:2], (0, 4), (5,), {5: K117}),
         "Thrain the Butcher, the hero of the Court of Cooglie, was driven out by its ruler and fled into the wilds.")
    c.eq("6.2 exiled claimant (driven 0)", rr(65, "exiled", ex, (1, 0), (5,), {5: "succession_disputed"}),
         "Thrain the Butcher, who had claimed the throne of the Court of Cooglie, went into exile with the House of "
         "Finen.")
    s = sq("alliance_betrayed")
    ab = ((s["betrayer"], CIV, 2), (s["betrayed"], CIV, 4))
    c.eq("5.2 motive 4", rr(66, "alliance_betrayed", ab, (4, 30), (5, 6), {5: "alliance_formed", 6: K117}),
         "Its heart turned by a dark gift, the Court of Cooglie broke an alliance of 30 years with the House of Finen.")
    s = sq("sacked")
    sk = ((s["attacker"], CIV, 2), (s["defender"], CIV, 4))
    t67 = rr(67, "sacked", sk, (300, 50), (5, 6), {5: "siege", 6: K118})
    c.ok("5.1 sacked by a Butcher says it", "and took no prisoners; " in t67)
    c.ok("5.1 sacked without the cause does not", "prisoners" not in rr(67, "sacked", sk, (300, 50), (5,), {5: "siege"}))
    s = sq("battle_led")
    bl = ((s["winner"], CIV, 2), (s["loser"], CIV, 4))
    vals = tuple(0 for _ in cat["battle_led"]["values"])
    t68 = rr(68, "battle_led", bl, vals, (5, 6), {5: "war_declared", 6: K118})
    c.ok("5.1 battle_led by a Butcher: ' and gave no quarter; '", " in the Greyfells and gave no quarter; " in t68)
    c.ok("5.1 battle_led without the cause", "quarter" not in rr(68, "battle_led", bl, vals, (5,), {5: "war_declared"}))
    s = sq(K119)
    co = ((s["artifact"], ARTIFACT, 3), (s["civilization"], CIV, 1), (s["god"], GOD, 3), (s["figure"], FIGURE, 7))
    c.eq("5.4 cast out by a ruler who later fell (bare + the Wise)",
         rr(69, K119, co, (1,), (5, 6), {5: "artifact_made", 6: "artifact_taken"}),
         "Aldric II the Wise of the Kingdom of Cear saw the evil in the Sword of Aetho, a sword of Slakkugg the "
         "Plague-Bringer, and cast it out into the wilds of the Greyfells.")
    co3 = ((s["artifact"], ARTIFACT, 3), (s["civilization"], CIV, 1), (s["god"], GOD, 3), (s["figure"], FIGURE, 5))
    c.eq("5.4 cast out by a general", rr(69, K119, co3, (3,), (5,), {5: "artifact_made"}),
         "Thrain the Unbowed of the Kingdom of Cear saw the evil in the Sword of Aetho, a sword of Slakkugg the "
         "Plague-Bringer, and cast it out into the wilds of the Greyfells.")
    c.ok("5.4 cast out by a hero", rr(69, K119, co3, (4,), (5,), {5: "artifact_made"}).startswith("Thrain the Steadfast of"))
    # 5.4 on a view of rows: the 117 that earns the epithet names the ruler bare; the next event shows it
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
    ev(15, K119, (("artifact", ARTIFACT, 3), ("civilization", CIV, 1), ("god", GOD, 3), ("figure", FIGURE, 7)), (1,), 865)
    ev(20, K117, (("artifact", ARTIFACT, 3), ("civilization", CIV, 1), ("god", GOD, 3)), (1, 7), 870)
    ev(21, K120, (("civilization", CIV, 1), ("ruler", FIGURE, 7), ("artifact", ARTIFACT, 3)), (2,), 870)
    v = pe.view_from_rows(res, [(7, "the Greyfells")], [(1, 1, "Human", "Humans", "human")],
                          [(3, "Slakkugg", 2, 0, "the Plague-Bringer")])
    c.eq("5.4 epithet_event of the ruler: its event 117", v["epithet_event"].get(7), 20)
    c.ok("5.4 the 117 that earns the epithet names the ruler bare", "under Aldric II to war" in pe.render(v, 20) or
         ("under Aldric II" in pe.render(v, 20) and "the Dark" not in pe.render(v, 20)))
    c.ok("5.4 the next event shows the epithet", "under Aldric II the Dark" in pe.render(v, 21))
    c.ok("5.4 the casting-out line: bare and the Wise", pe.render(v, 15).startswith("Aldric II the Wise of "))
    links = []
    c.eq("5.4 the linked text equals the text", pe.render(v, 20, links), pe.render(v, 20))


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
    dat = artifacts_small_b_data()
    seen, where = set(), {}
    for seed in (FIXTURE_SEEDS[:3] if quick else FIXTURE_SEEDS):
        res, inp = p511.run_case(seed, dat)
        for v in run_problems(res, inp, dat):
            c.ok("artifacts-small-b stress-%d %s" % (seed, v), False)
        ps = paths_of(res)
        for p in ps:
            where.setdefault(p, seed)
        seen |= ps
        print("stress-%d %s" % (seed, " ".join("%s=%d" % kv for kv in stats_of_tables(res))))
    for p in REQUIRED_PATHS:
        c.ok("artifacts-small-b shows the path '%s'" % p, p in seen or quick)
    for p in REPORTED_PATHS:
        if p not in seen:
            print("note: artifacts-small-b shows no '%s' (reported, not failed)" % p)
    print("first seen (path: stress seed): %s" % ", ".join("%s %d" % kv for kv in sorted(where.items())))
    # I5 (12): every deed weight 0 and cast_repeat_permille 0 give the tables of the same build without the deed code
    # (flag p511b off at 0.33.0), but for C7's and 5.5's causes; streams 131 and 132 are never drawn
    pcr = _pcr()
    for seed in (FIXTURE_SEEDS[:1] if quick else FIXTURE_SEEDS[:3]):
        use()
        z = p511.with_artifacts(dat, ZERO_DEED_EDITS)
        a, _ = p511.run_case(seed, z)
        pcr.FLAGS["p511b"] = False
        try:
            b, _ = p511.run_case(seed, z)
        finally:
            pcr.FLAGS["p511b"] = True
        ra = p511.R(a)
        skip = set(ra.of("alliance_betrayed")) | set(ra.of("figure_died"))
        for tname in p511.I0_TABLES + ("artifact", "artifact_holding"):
            ta, tb = a.get(tname, []), b.get(tname, [])
            if tname == "event_cause":
                ta = [x for x in ta if x[0] not in skip]
                tb = [x for x in tb if x[0] not in skip]
            c.eq("I5 stress-%d table %s equals the build without the deed" % (seed, tname),
                 p511.table_hash(tname, ta), p511.table_hash(tname, tb))
        c.eq("I5 stress-%d no deed, no tyranny" % seed,
             ([e for e in ra.of(K117) if ra.val(e, "deed")], ra.of(K120)), ([], []))
        c.ok("I5 stress-%d streams 131 and 132 never drawn" % seed,
             not any(x[1] == "deed" for x in a["_world"].artifacts.log))
    print("%d checks, %d failures" % (c.count, c.failures))
    return 1 if c.failures else 0


def cmd_check_world(argv):
    """11 on a 0.33.0 world file's rows (no replay)."""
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
        t2 = dict(t, _expel_gap_years=(getattr(dat, "relations", None) or {}).get("expel_gap_years", 0))
        for v in p511.violations(rows, t) + p511a.violations(rows, t, dat.figures) + violations(rows, t2):
            c.ok("%s invariant %s" % (path, v), False)
        print("%s: %s; %d checks, %d failures" % (path, " ".join("%s=%d" % kv for kv in stats_of_tables(rows)),
                                                 c.count, c.failures))
        bad += c.failures
    return 1 if bad else 0


GOLDEN_HEADER = """\
# P5-11b 15: golden values of the dark deed (generator 0.33.0, schema 15), written by
# worldgen/tests/reference/p5_11b_dark_deed_reference.py golden (the test writer's reference, never from C++ output).
# Lines: case <name> <seed> <size> <data>; table event_deed <sha256 of the P0-04 8 encoding of the event rows of the
# events 117 and of their deed events>; table event_value_deed <their event_value rows>; table event_cause_deed
# <their event_cause rows>; stat <key> <value> (10.5). Fixture cases (size 0) are artifacts-small-b on the conflict
# stress geographies; world cases (artifacts-small at 512 on seeds 0 to 9, the shipped seed 42 at 1024) with --inputs.
"""


def case_lines(name, seed, size, what, res):
    r = p511.R(res)
    ids = set(r.of(K117)) | {x for x in deed_events(r).values() if x}
    o = ["case %s %d %d %s" % (name, seed, size, what)]
    o.append("table event_deed %s" % p511.table_hash("event", [e for e in res.get("event", []) if e[0] in ids]))
    o.append("table event_value_deed %s" % p511.table_hash("event_value", [x for x in res.get("event_value", [])
                                                                          if x[0] in ids]))
    o.append("table event_cause_deed %s" % p511.table_hash("event_cause", [x for x in res.get("event_cause", [])
                                                                          if x[0] in ids]))
    o += ["stat %s %d" % kv for kv in stats_of_tables(res)]
    return o


def golden_text(inputs=None):
    pchr = __import__("p3_chronology_reference")
    pcr = _pcr()
    use()
    o = [GOLDEN_HEADER.rstrip("\n")]
    dat = artifacts_small_b_data()
    for seed in FIXTURE_SEEDS:
        res, inp = p511.run_case(seed, dat)
        bad = run_problems(res, inp, dat)
        # P6-02: the stress maps run the roads (as the C++ harness does). Seed 14's e284 is a champion's appointment
        # to the deed war e273 (lead ruling, tests round three), which invariant 3 skips
        assert not bad, (seed, bad[:5])
        o += case_lines("artifacts-small-b-stress-%d" % seed, seed, 0, "artifacts-small-b", res)
    if inputs:
        cases = [("artifacts-small-%d-512" % s, s, 512, os.path.join(inputs, "artifacts-b-%d-512.db" % s),
                  "artifacts-small") for s in range(10)] + \
                [("shipped-42-1024", 42, 1024, os.path.join(inputs, "geo-seed-42-1024.db"), "shipped")]
        for name, seed, size, path, what in cases:
            if not os.path.exists(path):
                print("missing input %s" % path, file=sys.stderr)
                continue
            d = artifacts_small_data(pcr.data()) if what == "artifacts-small" else pcr.data()
            conn = pchr.open_world(path)
            p = pchr.params(span=6000, races=pchr.races_of("all", d.chron), detail="normal",
                            civs=__import__("p3_peoples_reference").civs_param("auto"), intensity="normal")
            inp, _chron = pcr.inputs_for(d, conn, p, seed, size)
            conn.close()
            res = pcr.history_stage(d, inp)
            o += case_lines(name, seed, size, what, res)
    return "\n".join(o) + "\n"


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
    if cmd == "golden":
        inputs = rest[rest.index("--inputs") + 1] if "--inputs" in rest else None
        out = [a for a in rest if not a.startswith("--") and a != inputs]
        _write(golden_text(inputs), out, GOLDEN)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
