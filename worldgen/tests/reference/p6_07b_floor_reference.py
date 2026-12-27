#!/usr/bin/env python3
"""The test writer's independent reference for P6-07b, findable floor and hook polish (docs/specs/p6-07b-findable-floor.md
r3: generator 0.52.0, schema 28 unchanged, world report v11, no new stream). Written from the spec alone, never from the
engine's code or output. It drives p6_04a_prizes_reference.py and p6_07_hooks_reference.py with use_052().

    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py golden [--check]
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py identity [--check] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py inputs [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py fixtures
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py check-world DB [--tuning shipped|DIR] [--cli PATH]
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py census [--dir DIR] [--seeds 0-199] [--jobs N] [--out FILE]
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py selfcheck
    python3 -B worldgen/tests/reference/p6_07b_floor_reference.py grids

What it holds (section numbers of the spec):
  - the ten derive.prizes fields and five derive.hooks fields (7), the meta keys (8), the report lines of v11 (10);
  - the floor of findables (4) in p6_04a_prizes_reference.floor_findables, the hook rules 6.1 to 6.5 and audit A1, A2 in
    p6_07_hooks_reference (both behind use_052());
  - the hand-made grids of worldgen/tests/data/floor/grids.txt (the floor) and hooks-grids.txt (the hook polish), each
    with hand-worked `expect` lines;
  - the world cases of 14.4 (floor-small and floor-miss 0 to 2 at 512, hooks-polish 0 to 2 at 512, shipped 0, 1, 25 at
    1024), invariants 1 to 8 of 11 on one world, the census of 12 (before: the same world with the 0.51.0 rules, which
    are the ten and five fields at 0), and the identity golden from 0.51.0.
History and every table but meta, dungeon, dungeon_prize, quest_hook and quest_hook_param are unchanged (11.1), so a
0.50.0 or 0.51.0 world is the stage's exact input. Readings where the spec is open are FL-T1 to FL-Tn in
docs/reviews/p6-07b-tests-notes.md. Never regenerate the golden file to make a C++ test pass.
"""

import hashlib
import os
import shutil
import sqlite3
import subprocess
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import p6_04_sites_reference as s4  # noqa: E402
import p6_04a_prizes_reference as pr  # noqa: E402
import p6_07_hooks_reference as hk  # noqa: E402

pr.use_052()
hk.use_052()
if "--057" in sys.argv:   # P6-08a 12a [r2]: T26 in the hooks of the world cases (0.57.0 r2 inputs)
    hk.use_057()
    sys.argv.remove("--057")

VERSION = "0.63.0"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09b (L-M1): 0.62.0, schema 37, v22; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1): schema 35 (P6-08d: 0.58.0, 34); P6-08d (L-M1): schema 34 (P6-08a: 0.57.0, 33); P6-08a (L-M1): schema 33 (P6-08c: 0.56.0, 32); P6-08c (L-M1): schema 32 (P6-08b: 0.55.0, 31); P6-08b (L-M1): schema 31 (P6-08: 0.54.0, 30); P6-08 (L-M1): schema 30, report v13; no rule here changes (P6-07a: 0.53.0, 29, v12)
SCHEMA = 38   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): schema 36, v21 (the constants had stayed at 0.54.0: 30, v13)
REPORT_HEADER = "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23
STREAM_COUNT = 165
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-07b-floor.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-07b-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "floor")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
HOOK_GRIDS = os.path.join(DATA_DIR, "hooks-grids.txt")
SMALL_TOML = os.path.join(DATA_DIR, "derive", "prizes.toml")
MISS_TOML = os.path.join(DATA_DIR, "miss", "derive", "prizes.toml")
POLISH_TOML = os.path.join(DATA_DIR, "hooks-polish", "derive", "hooks.toml")
HOOKS_FIXTURE = os.path.join(REPO, "worldgen", "tests", "data", "hooks")
SITES_FIXTURE = os.path.join(REPO, "worldgen", "tests", "data", "sites", "derive", "sites.toml")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-07b", "tests")
INPUTS = os.path.join(OUT, "in")
W051 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-07", "tests", "w051")
SWEEP = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-06a-val", "sw")
CLI_051 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-07b-tests", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")
IDENTITY_SEED_F4 = 5   # FL-T: a 1024 seed with F >= 4 at 0.51.0, chosen by `census` (docs/reviews/p6-07b-tests-notes.md)

# 14.4 world cases: (name, kind, input path) ; kind: floor-small, floor-miss, hooks-polish or shipped
GOLDEN_CASES = ([("floor-small-%d-512" % s, "floor-small", os.path.join(INPUTS, "prizes-small-%d-512.db" % s)) for s in range(3)] +
                [("floor-miss-%d-512" % s, "floor-miss", os.path.join(INPUTS, "prizes-small-%d-512.db" % s)) for s in range(3)] +
                [("hooks-polish-%d-512" % s, "hooks-polish", os.path.join(W051, "hooks-small-%d-512.db" % s)) for s in range(3)] +
                [("shipped-0-1024", "shipped", os.path.join(W051, "shipped-0-1024.db")),
                 ("shipped-1-1024", "shipped", os.path.join(W051, "shipped-1-1024.db")),
                 ("shipped-25-1024", "shipped", os.path.join(SWEEP, "w25.db"))])

ITEM_CHANCES = ("order_arms", "tower_staff", "temple_relic", "smithwork", "spoils", "mine_smith", "sanctum_relic",
                "regalia", "caster_staff", "barrow_arms")   # P6-04a 8.2: the chances of the item sources


class Fatal(Exception):
    pass


def fatal(msg):
    raise Fatal(msg)


# ---------------------------------------------------------------------------
# 7: tunings and the fixtures of 14.3
# ---------------------------------------------------------------------------

def prizes_shipped():
    return pr.shipped_tuning()


def prizes_old(t):
    """The 0.51.0 rules: the ten fields at 0 (absent)."""
    return dict(t, **{f[0]: 0 for f in pr.FIELDS_052_NEW})


def floor_small_tuning():
    """14.3 floor-small: every item chance 0, floor_findables 16, the other fields shipped."""
    return dict(prizes_shipped(), floor_findables=16, **{n: 0 for n in ITEM_CHANCES})


def floor_miss_tuning():
    """14.3 floor-miss: every item chance 1 per mille, floor_findables 6, the other fields shipped."""
    return dict(prizes_shipped(), floor_findables=6, **{n: 1 for n in ITEM_CHANCES})


def hooks_shipped():
    return hk.shipped_tuning(), hk.shipped_caps()


def hooks_old(t):
    return dict(t, **{f[0]: 0 for f in hk.FIELDS_052_NEW})


def hooks_polish():
    """14.3 hooks-polish: the hooks-small fixture's hooks.toml and caps plus the five fields at shipped values and
    faction_cap 1."""
    t = hk.read_tuning_file(os.path.join(HOOKS_FIXTURE, "derive", "hooks.toml"))
    t.update({f[0]: f[3] for f in hk.FIELDS_052_NEW})
    t["faction_cap"] = 1
    caps = {n: v[2] for n, v in hk.read_templates(HOOKS_FIXTURE).items()}
    return t, caps


def toml_text(head, section, t, names):
    return "\n".join(head + ["[%s]" % section] + ["%s = %d" % (n, t[n]) for n in names]) + "\n"


def fixture_texts():
    w = "# Written by worldgen/tests/reference/p6_07b_floor_reference.py fixtures (never from C++ output)."
    small = toml_text(["# P6-07b 14.3 floor-small: derive.prizes with every item chance 0 (no misses, so the smithwork of",
                       "# record and sources 16 to 20 carry the floor), floor_findables 16 (so quiet lairs and repeats are",
                       "# reached), the other 44 fields shipped.", w], "derive.prizes", floor_small_tuning(), pr.FIELD_NAMES)
    miss = toml_text(["# P6-07b 14.3 floor-miss: derive.prizes with every item chance 1 per mille (misses carry the floor),",
                      "# floor_findables 6, the other 44 fields shipped.", w], "derive.prizes", floor_miss_tuning(),
                     pr.FIELD_NAMES)
    t, _caps = hooks_polish()
    polish = toml_text(["# P6-07b 14.3 hooks-polish: the hooks-small fixture's derive.hooks (worldgen/tests/data/hooks) with",
                        "# the five fields of 7.2 at their shipped values and faction_cap 1; the caps are the fixture's",
                        "# (worldgen/tests/data/hooks/quest_hooks).", w], "derive.hooks", t, hk.FIELD_NAMES)
    return {SMALL_TOML: small, MISS_TOML: miss, POLISH_TOML: polish}


def write_fixtures():
    for p, txt in fixture_texts().items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="ascii", newline="\n") as f:
            f.write(txt)


def check_fixtures():
    bad = []
    for p, txt in fixture_texts().items():
        if not os.path.exists(p) or open(p, encoding="ascii").read() != txt:
            bad.append("fixture %s is not the reference's" % os.path.relpath(p, REPO))
    return bad


def case_tunings(kind):
    """(sites tuning, prizes tuning, hooks tuning, caps) of a world case."""
    if kind == "shipped":
        t, caps = hooks_shipped()
        return s4.tuning_for("shipped"), prizes_shipped(), t, caps
    ts = s4.tuning_for("small")   # the sites fixture (P6-04 23.4)
    if kind == "floor-small":
        t, caps = hooks_shipped()   # game/data's derive.hooks at 0.52.0 (the shipped 15 fields)
        return ts, floor_small_tuning(), t, caps
    if kind == "floor-miss":
        t, caps = hooks_shipped()
        return ts, floor_miss_tuning(), t, caps
    if kind == "hooks-polish":
        t, caps = hooks_polish()
        return ts, prizes_hooks_small(), t, caps
    fatal("unknown case kind %s" % kind)


def prizes_hooks_small():
    """The hooks-small world's derive.prizes: the prizes-small fixture (P6-04a 20.4), which carries none of the ten
    fields (7.1: test-root copies carry none), so they read 0 and the floor of findables does not run (8.4 as at
    0.51.0)."""
    return pr.with_absent(pr.read_tuning_file(os.path.join(REPO, "worldgen", "tests", "data", "prizes", "derive",
                                                           "prizes.toml")))


# ---------------------------------------------------------------------------
# One world: the floor (prizes reference), then the hooks on the floored rows
# ---------------------------------------------------------------------------

class Result:
    pass


def compute(path, ts, tp, t, caps):
    r = Result()
    r.wp = pr.load_world(path)
    r.st = pr.derive(r.wp, ts, tp)
    r.wh = hk.load_world(path)
    set_prizes(r.wh, r.st)
    r.chron, r.res, r.ctx = hk.run(r.wh, t, caps)
    r.ts, r.tp, r.t, r.caps = ts, tp, t, caps
    return r


def set_prizes(wh, st):
    wh.dungeons = {d[0]: dict(origin=d[1], itype=d[2], inh=d[3], gtype=d[4], goal=d[5]) for d in st.dungeons}
    wh.prizes = [dict(zip(("id", "site", "kind", "subkind", "ref", "quality", "worth", "civ", "figure", "source_event"), p))
                 for p in st.prizes]


def hooks_meta(r):
    return hk.meta_of(r.t, r.chron, r.res)


def findables_hooked(r):
    """(findable rows at a pointed dungeon, findable rows, findable dungeons, findable dungeons hooked)."""
    ps = hk.pointed_sites(r.wh, r.chron.rows, r.res.rows, r.res.params)
    fp = [p for p in r.st.prizes if p[2] in (1, 3)]
    ds = {p[1] for p in fp}
    return sum(1 for p in fp if p[1] in ps), len(fp), len(ds), len(ds & ps)


# ---------------------------------------------------------------------------
# 11: invariants on one world (2 to 7; 1 against the 0.51.0 rules of the same world)
# ---------------------------------------------------------------------------

def undead_count(w, dungeons):
    return sum(1 for d in dungeons if pr.is_undead(w, d[2], d[3]))


def invariants(r, before=None):
    bad = list(pr.invariants(r.wp, r.ts, r.tp, r.st))
    bad += ["hooks " + b for b in hk.invariants(r.wh, r.t, r.chron, r.res, r.caps)]
    st, tp = r.st, r.tp
    N = tp.get("floor_findables", 0)
    c = st.floor_counts
    # 1: a world with F >= N keeps dungeon and dungeon_prize; any world keeps every dungeon the floor did not choose
    if before is not None:
        chosen = {p["site"] for p in st.floor_picks}
        if before.st.floor is not None:   # 8.4's item of the old rules, which 8.5 replaces (4.1)
            chosen.add(before.st.floor[0])
        if st.floor_F >= N and (st.dungeons != before.st.dungeons or st.prizes != before.st.prizes):
            bad.append("1: F %d >= N %d and dungeon or dungeon_prize moved" % (st.floor_F, N))
        # a goal of type 5 or 6 names a prize id, which the floor's rows renumber: compare the prize row without its id
        def norm(dd, prizes):
            if dd is None:
                return None
            if dd[4] in (5, 6):
                row = next((tuple(p[1:]) for p in prizes if p[0] == dd[5]), None)
                return dd[:5] + (row,) + dd[6:]
            return dd
        b = {d[0]: d for d in before.st.dungeons}
        for d in st.dungeons:
            if d[0] not in chosen and norm(b.get(d[0]), before.st.prizes) != norm(d, st.prizes):
                bad.append("1: s%d moved but the floor did not choose it" % d[0])
        # 5: the undead count unchanged
        if undead_count(r.wp, st.dungeons) != undead_count(before.wp, before.st.dungeons):
            bad.append("5: the undead count moved")
        for d in st.dungeons:
            if b.get(d[0]) and b[d[0]][2] != d[2] and d[2] != 6:
                bad.append("5: s%d inhabitant_type %d written" % (d[0], d[2]))
    # 3 (5's (a) to (c); only with a T25 cap >= N and a world that has hooks at all, 5's exception)
    if N >= 1 and r.caps.get(25, 0) >= N and r.res.rows:
        fh, fn, dfn, dfh = findables_hooked(r)
        if dfh < min(dfn, r.caps.get(25, 0)):
            bad.append("3a: %d of %d findable dungeons hooked" % (dfh, dfn))
        if c.get("floor_added", 0) > 0 and fh != fn:
            bad.append("3b: floor world with %d of %d findables hooked" % (fh, fn))
        if fh < min(fn, 4):
            bad.append("3c: %d findables hooked of %d" % (fh, fn))
    # 5: a guard is stored as type 6 with its beast
    gd = {d[0]: d for d in st.dungeons}
    for sid, g, b in st.floor_guards:
        if g is not None and (gd[sid][2] != 6 or gd[sid][3] != b):
            bad.append("5: s%d guard %d not stored" % (sid, b))
    # 6: regalia only from source 16 (a miss keeps its own row's class)
    for p in st.floor_picks:
        if p["row"][1] == 3 and p["kind"] != "miss" and p["source"] != 16:
            bad.append("6: regalia from source %d" % p["source"])
    # 7: hook polish
    rows = r.res.rows
    pb = hk.params_by_hook(r.res.params)
    t = r.t
    if t.get("relic_cast_out_cult", 0) == 1:
        for h in rows:
            if h[1] == 1 and pb[h[0]][1] == 1 and h[2] == 3:
                bad.append("7: T1 cast-out row h%d given by a realm" % h[0])
    if t.get("road_one_per_ruin", 0) == 1:
        seen_r, seen_e = set(), set()
        for h in rows:
            if h[1] != 21:
                continue
            a, b2 = pb[h[0]][0], pb[h[0]][1]
            ruin = 0 if hk.stands(r.wh, a) and hk.stands(r.wh, b2) else (b2 if hk.stands(r.wh, a) else a)
            if (ruin and ruin in seen_r) or h[12] in seen_e:
                bad.append("7: two T21 rows share a ruin or an event (h%d)" % h[0])
            seen_r.add(ruin) if ruin else None
            seen_e.add(h[12])
    fc = t.get("faction_cap", 0)
    if fc >= 1:
        cnt = {}
        for h in rows:
            if h[14] == 1:
                continue
            c2 = dict(t=h[1], gt=h[2], gid=h[3], params=tuple(pb.get(h[0], [])))
            for f in hk.factions_of(c2):
                cnt[f] = cnt.get(f, 0) + 1
        for f, n in sorted(cnt.items()):
            if n > fc:
                bad.append("7: faction f%d named by %d regular rows" % (f, n))
    return bad


# ---------------------------------------------------------------------------
# Grids
# ---------------------------------------------------------------------------

def floor_grid_base():
    """The floor grids' base: the shipped 45 fields of derive.prizes with every chance of P6-04a 8.2 at 0 (no source
    yields unless a grid sets its chance)."""
    t = prizes_shipped()
    for n in pr.CHANCE_FIELDS:
        t[n] = 0
    return t


def floor_grids():
    return pr.parse_grids(GRIDS, floor_grid_base())


def floor_grid_lines(grids=None):
    out = []
    for name, w, ts, tp, _e in (grids or floor_grids()):
        out += pr.floor_grid_result_lines(name, w, ts, tp)
    return out


def hook_grids():
    return hk.parse_grids(HOOK_GRIDS)


def hook_grid_lines(grids=None):
    out = []
    for g in (grids or hook_grids()):
        out += ["hgrid %s %s" % (g["name"], ln) for ln in hk.grid_result_lines(g)]
    return out


def check_floor_expects():
    bad = []
    for name, w, ts, tp, expects in floor_grids():
        res = [ln[len("grid %s " % name):] for ln in pr.floor_grid_result_lines(name, w, ts, tp)]
        bad += expect_failures("grid " + name, res, expects)
    return bad


def check_hook_expects():
    bad = []
    for g in hook_grids():
        res = hk.grid_result_lines(g)
        bad += expect_failures("hgrid " + g["name"], res, g["expects"])
    return bad


def expect_failures(tag, res, expects):
    bad = []
    for e in expects:
        if e.startswith("!"):
            t = e[1:].split()
            if any(pr.expect_match(" ".join(r.split()[:len(t)]), e[1:]) for r in res):
                bad.append("%s: expect '%s' matched" % (tag, e))
            continue
        if sum(1 for r in res if pr.expect_match(r, e)) != 1:
            bad.append("%s: expect '%s' not matched (results: %s)" % (tag, e, [r for r in res if r.split()[0] == e.split()[0]]))
    return bad


# ---------------------------------------------------------------------------
# Golden file (14.4)
# ---------------------------------------------------------------------------

def table_hash(ncols, rows):
    return s4.table_hash(ncols, [tuple(x) for x in rows])


def data_lines():
    out = []
    t = prizes_shipped()
    for name, lo, hi, _v in pr.FIELDS_052_NEW:
        for v in (lo - 1, hi + 1):
            out.append("data prizes %s %d %s" % (name, v, pr.tuning_messages(dict(t, **{name: v}))[0]))
    return out


def world_lines(name, kind, path):
    ts, tp, t, caps = case_tunings(kind)
    r = compute(path, ts, tp, t, caps)
    before = compute(path, ts, prizes_old(tp), hooks_old(t), caps)
    bad = invariants(r, before)
    if bad:
        fatal("%s: invariants: %s" % (name, bad[:5]))
    p = pr.prize_problem(r.wp, pr.stored_of(r.st), tp, ts, pr.meta_of(tp, r.st))
    if p:
        fatal("%s: own prize reader: %s" % (name, p))
    m = hooks_meta(r)
    tfc = {n: ("Title %d" % n, hk.TPL[n][3], caps.get(n, 0)) for n in hk.TPL}
    prob = hk.reader_problem(r.wh, hk.stored_tables(r.chron, r.res, tfc), dict(m, stages=",".join(r.wh.stages + [hk.STAGE])
                                                                                if hk.STAGE not in r.wh.stages else
                                                                                ",".join(r.wh.stages)))
    if prob:
        fatal("%s: own hooks reader: %s" % (name, prob))
    st = r.st
    c = st.floor_counts
    out = ["case %s floor F %d need %d added %d short %d guarded %d unguarded %d applied %d" % (
        name, st.floor_F, getattr(st, "floor_need", 0), c.get("floor_added", 0), c.get("floor_short", 0),
        c.get("floor_guarded", 0), c.get("floor_unguarded", 0), st.floor_applied)]
    for p_ in st.floor_picks:
        row = p_["row"]
        out.append("case %s pick %d s%d %s %d r%d sub %d q %d civ %d fig %d ev %d" % (
            name, p_["k"], p_["site"], p_["kind"], p_["source"], p_["r"], row[1], row[3], row[5], row[6], row[7]))
    for sid, g, b in st.floor_guards:
        out.append("case %s guard s%d %s" % (name, sid, ("g%d b%d" % (g, b)) if g is not None else "none"))
    out.append("case %s rows dungeon %d dungeon_prize %d quest_hook %d quest_hook_param %d" % (
        name, len(st.dungeons), len(st.prizes), len(r.res.rows), len(r.res.params)))
    out.append("case %s table dungeon %s" % (name, table_hash(7, st.dungeons)))
    out.append("case %s table dungeon_prize %s" % (name, table_hash(10, st.prizes)))
    out.append("case %s table quest_hook %s" % (name, table_hash(15, r.res.rows)))
    out.append("case %s table quest_hook_param %s" % (name, table_hash(3, r.res.params)))
    out += ["case %s %s" % (name, ln) for ln in pr.derived_lines(r.wp, st)]
    out += ["case %s %s" % (name, ln) for ln in hk.hooks_block(r.wh, r.chron.rows, r.res.rows, r.res.params, m)]
    pm = pr.meta_of(tp, st)
    out += ["case %s meta %s %s" % (name, k, pm[k]) for k in sorted(pm)]
    out += ["case %s meta %s %s" % (name, k, m[k]) for k in sorted(m)]
    return out


def golden_text():
    L = ["# P6-07b findable floor and hook polish: golden vectors (docs/specs/p6-07b-findable-floor.md r3, 14.4).",
         "# Written by worldgen/tests/reference/p6_07b_floor_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.51.0 input worlds (hooks-small and shipped 0 and 1: p6-07's; prizes-small 0 to 2: this",
         "# reference's `inputs`, the same history as hooks-small with game/data's spellbooks) and the 0.50.0 sweep world",
         "# of seed 25 (identical history, sites and prizes rows); the stage changes no other byte (11.1), so these are its",
         "# exact input. Table hashes as the earlier goldens. Grid lines: `grid` the floor grids (floor/grids.txt),",
         "# `hgrid` the hook grids (floor/hooks-grids.txt).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant streams %d" % STREAM_COUNT, "constant prizes_fields %d" % len(pr.FIELDS),
         "constant hooks_fields %d" % len(hk.FIELDS), "constant meta_prizes %d" % len(pr.META_PRIZES),
         "constant meta_hooks %d" % len(hk.META_KEYS),
         "constant sources %s" % " ".join("%d:%s" % kv for kv in sorted(pr.SOURCE_WORDS_052.items())),
         "constant floor_guard none=0 region=1 neighbours=2", "constant floor_last none=0 quiet=1 repeat=2"]
    L += ["field prizes %s %d %d %d" % f for f in pr.FIELDS_052_NEW]
    L += ["field hooks %s %d %d %d" % f for f in hk.FIELDS_052_NEW]
    L += ["absent prizes %s 0" % f[0] for f in pr.FIELDS_052_NEW]
    L += ["absent hooks %s 0" % f[0] for f in hk.FIELDS_052_NEW]
    L += ["meta_key %s" % k for k in pr.META_PRIZES if k[7:] in [f[0] for f in pr.FIELDS_052_NEW] + list(pr.FLOOR_COUNT_KEYS)]
    L += ["meta_key %s" % k for k in hk.META_KEYS if k[6:] in [f[0] for f in hk.FIELDS_052_NEW]]
    L += ["derived_key %s" % k for k in ("findable_prizes", "floor_findables")]
    L += ["hooks_key findable_prizes_hooked"]
    sp, (sh, _caps) = prizes_shipped(), hooks_shipped()
    L += ["shipped prizes %s %d" % (n, sp[n]) for n in pr.FIELD_NAMES]   # 7.1: the 45 shipped values, in field order
    L += ["shipped hooks %s %d" % (f[0], sh[f[0]]) for f in hk.FIELDS]   # 7.2: the 15 shipped values, in field order
    gb = floor_grid_base()
    L += ["gridbase %s %d" % (n, gb[n]) for n in pr.FIELD_NAMES]          # the floor grids' base tuning
    L += ["fixture floor-small %s %d" % (n, floor_small_tuning()[n]) for n in pr.FIELD_NAMES]
    L += ["fixture floor-miss %s %d" % (n, floor_miss_tuning()[n]) for n in pr.FIELD_NAMES]
    tpol, _c = hooks_polish()
    L += ["fixture hooks-polish %s %d" % (n, tpol[n]) for n in hk.FIELD_NAMES]
    L += data_lines()
    L += floor_grid_lines()
    L += hook_grid_lines()
    for name, kind, path in GOLDEN_CASES:
        if not os.path.exists(path):
            fatal("missing input world %s (run `inputs`)" % path)
        L += world_lines(name, kind, path)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# Input worlds and the identity golden (from 0.51.0)
# ---------------------------------------------------------------------------

def root_prizes_small():
    """prizes-small at 0.51.0: game/data with roads-small's history.roads, the sites fixture and the prizes-small
    fixture (P6-04a 20.4); spellbooks and hooks game/data's."""
    import p6_03_routes_reference as r3
    r3.OUT = OUT
    r3.make_root("roads-small")
    dst = os.path.join(OUT, "roots", "prizes-small")
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(os.path.join(OUT, "roots", "roads-small"), dst)
    shutil.copyfile(SITES_FIXTURE, os.path.join(dst, "derive", "sites.toml"))
    shutil.copyfile(os.path.join(REPO, "worldgen", "tests", "data", "prizes", "derive", "prizes.toml"),
                    os.path.join(dst, "derive", "prizes.toml"))
    return dst


def cmd_inputs(cli):
    os.makedirs(INPUTS, exist_ok=True)
    root = root_prizes_small()
    procs = []
    for s in range(3):
        p = os.path.join(INPUTS, "prizes-small-%d-512.db" % s)
        if not os.path.exists(p):
            procs.append(subprocess.Popen([cli, "generate", "--seed", str(s), "--map-size", "512", "--data", root,
                                           "--out", p], stdout=subprocess.DEVNULL))
        if len(procs) >= 2:
            for q in procs:
                q.wait()
            procs = []
    for q in procs:
        q.wait()
    return 0


MOVED = ("dungeon", "dungeon_prize", "quest_hook", "quest_hook_param")


def detail_lines(path, cli, keep=()):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    out = []
    for ln in r.stdout.splitlines():
        if ln.startswith("file ") or ln.startswith("table meta "):
            continue
        if any(ln.startswith("table %s " % t) for t in MOVED if t not in keep):
            continue
        out.append(ln)
    return out


def identity_cases():
    return (("shipped-0-1024", os.path.join(W051, "shipped-0-1024.db"), ()),
            ("shipped-1-1024", os.path.join(W051, "shipped-1-1024.db"), ()),
            ("shipped-%d-1024" % IDENTITY_SEED_F4, os.path.join(W051, "shipped-%d-1024.db" % IDENTITY_SEED_F4),
             ("dungeon", "dungeon_prize")))


def identity_text(cli):
    L = ["# P6-07b identity golden (docs/specs/p6-07b-findable-floor.md 14.4, invariant 1).",
         "# Recorded by the test writer from generator 0.51.0 (schema 28) before the P6-07b change, with worldgen-cli 0.51.0",
         "# linux-gcc-release, from p6-07's 0.51.0 worlds (generate --seed S --map-size 1024 --data game/data):",
         "# shipped 0 and 1, and seed %d, a world with F >= 4 findables after pass 1 (chosen by `census`)." % IDENTITY_SEED_F4,
         "# Lines: <case> <hash --detail line> without `file`, `table meta` and the four tables the stage may move",
         "# (`dungeon`, `dungeon_prize`, `quest_hook`, `quest_hook_param`); for the F >= 4 world `dungeon` and",
         "# `dungeon_prize` are kept (11.1). Then <case> history <level> <sha256 of `report --history --level <level>` without",
         "# its generator_version line>. `schema` is kept: schema 28 is unchanged. Never re-recorded."]
    for name, path, keep in identity_cases():
        w = pr.load_world(path)
        ts, tp = pr.tuning_for("shipped")
        st = pr.derive(w, ts, prizes_old(tp))
        F = sum(1 for p in st.prizes if p[2] in (1, 3)) - st.floor_applied   # findables after pass 1 (8.4's item out)
        if keep and F < 4:
            fatal("%s: F %d < 4" % (name, F))
        for ln in detail_lines(path, cli, keep):
            L.append("%s %s" % (name, ln))
        for level in ("summary", "full"):
            r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True)
            txt = b"\n".join(x for x in r.stdout.split(b"\n") if b"generator_version" not in x)
            L.append("%s history %s %s" % (name, level, hashlib.sha256(txt).hexdigest()))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world
# ---------------------------------------------------------------------------

def tunings_of(tname):
    if tname == "shipped":
        return case_tunings("shipped")
    if tname in ("floor-small", "floor-miss", "hooks-polish"):
        return case_tunings(tname)
    if os.path.isdir(tname):
        ts = s4.tuning_of_root(tname)
        tp = pr.tuning_of_root(tname)
        t, caps = hk.tuning_for(tname)
        return ts, tp, t, caps
    fatal("unknown tuning %s" % tname)


def stored_rows(path):
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        q = lambda s: [tuple(x) for x in conn.execute(s).fetchall()]   # noqa: E731
        meta = dict(q("SELECT key, value FROM meta"))
        out = dict(meta=meta, dungeon=q("SELECT site, origin, inhabitant_type, inhabitant, goal_type, goal, levels FROM "
                                        "dungeon ORDER BY site"),
                   dungeon_prize=q("SELECT id, site, kind, subkind, ref, quality, worth, civ, figure, source_event FROM "
                                   "dungeon_prize ORDER BY id"))
        tabs = {x[0] for x in q("SELECT name FROM sqlite_master WHERE type = 'table'")}
        if "quest_hook" in tabs:
            out["quest_hook"] = q("SELECT %s FROM quest_hook ORDER BY id" % ", ".join(hk.TABLE_COLUMNS["quest_hook"]))
            out["quest_hook_param"] = q("SELECT hook, seq, value FROM quest_hook_param ORDER BY hook, seq")
        return out
    finally:
        conn.close()


def check_world(path, tname, cli=None):
    ts, tp, t, caps = tunings_of(tname)
    sr = stored_rows(path)
    is052 = sr["meta"].get("generator_version") == VERSION
    if is052:   # the tuning from meta (L-P9 and 9.2)
        tp = {n: int(sr["meta"].get("prizes." + n, str(pr.OPTIONAL.get(n, 0)))) for n in pr.FIELD_NAMES}
        t = hk.tuning_from_meta(sr["meta"])
    r = compute(path, ts, tp, t, caps)
    before = compute(path, ts, prizes_old(tp), hooks_old(t), caps)
    bad = invariants(r, before)
    if is052:
        for name, want in (("dungeon", r.st.dungeons), ("dungeon_prize", r.st.prizes), ("quest_hook", r.res.rows),
                           ("quest_hook_param", r.res.params)):
            got = sr.get(name, [])
            if [tuple(x) for x in got] != [tuple(x) for x in want]:
                diff = next(((a, b) for a, b in zip(got, want) if tuple(a) != tuple(b)), None)
                bad.append("%s differs (%d stored, %d reference), first %s" % (name, len(got), len(want), diff))
        pm = pr.meta_of(tp, r.st)
        hm = hooks_meta(r)
        for k, v in sorted(list(pm.items()) + list(hm.items())):
            if sr["meta"].get(k) != v:
                bad.append("meta %s: stored %s, reference %s" % (k, sr["meta"].get(k), v))
        if cli:
            rep = subprocess.run([cli, "report", "--db", path], capture_output=True, text=True)
            txt = rep.stdout
            if not txt.startswith(REPORT_HEADER):
                bad.append("report header is not %s" % REPORT_HEADER)
            ds = hk.report_block(txt, "derived_sites")
            want = list(pr.derived_lines(r.wp, r.st))
            if ds is None or ds[:len(want)] != want:
                bad.append("[derived_sites] differs")
            if hk.report_block(txt, "quest_hooks") != hk.hooks_block(r.wh, r.chron.rows, r.res.rows, r.res.params, hm):
                bad.append("[quest_hooks] differs")
    c = r.st.floor_counts
    print("%s: F %d, added %d, short %d, guarded %d, unguarded %d, hooks %d: %s" % (
        os.path.basename(path), r.st.floor_F, c.get("floor_added", 0), c.get("floor_short", 0), c.get("floor_guarded", 0),
        c.get("floor_unguarded", 0), len(r.res.rows), "ok" if not bad else "FAIL"))
    for b in bad[:20]:
        print("  " + b)
    return 1 if bad else 0


# ---------------------------------------------------------------------------
# Census (12) and selfcheck
# ---------------------------------------------------------------------------

def census_world(path):
    """The figures of one 1024 default world, before (0.51.0 rules) and after."""
    ts, tp, t, caps = case_tunings("shipped")
    a = compute(path, ts, tp, t, caps)
    b = compute(path, ts, prizes_old(tp), hooks_old(t), caps)
    w = a.wp
    x = dict(seed=int(os.path.basename(path)[1:-3]) if os.path.basename(path).startswith("w") else -1)
    x["bad"] = invariants(a, b)
    x["F"] = a.st.floor_F
    x["need"] = getattr(a.st, "floor_need", 0)
    x["counts"] = dict(a.st.floor_counts)
    fa = [p for p in a.st.prizes if p[2] in (1, 3)]
    x["F_after"] = len(fa)
    x["F_before"] = sum(1 for p in b.st.prizes if p[2] in (1, 3))   # after 8.4 at 0.51.0
    x["changed"] = a.st.dungeons != b.st.dungeons or a.st.prizes != b.st.prizes
    info = pr.site_info(w, a.st.d, a.st.dens)
    x["picks"] = [dict(site=p["site"], source=p["source"], kind=p["kind"], r=p["r"], sub=p["row"][1], q=p["row"][3],
                       region=info[p["site"]]["region"]) for p in a.st.floor_picks]
    x["guards"] = [(s, g, bb) for s, g, bb in a.st.floor_guards]
    x["guard_kind"] = [w.beasts[bb]["plural"] for _s, g, bb in a.st.floor_guards if g is not None]
    pre = {d[0]: d for d in b.st.dungeons}
    x["empty_floor_dungeons"] = sum(1 for s in {p["site"] for p in a.st.floor_picks} if pre[s][2] == 0)
    x["inhabited_before"] = sum(1 for d in b.st.dungeons if d[2] != 0)
    x["inhabited_after"] = sum(1 for d in a.st.dungeons if d[2] != 0)
    x["undead_before"] = undead_count(b.wp, b.st.dungeons)
    x["undead_after"] = undead_count(a.wp, a.st.dungeons)
    x["dungeons"] = len(a.st.dungeons)
    # FF7: regions with a candidate at the first pick
    x["cand_regions"] = len({info[s]["region"] for s in a.st.floor_offer_log})
    # FF9: history offers another class
    other = False
    for s, ms in a.st.floor_misses.items():
        if any(i in (3, 4, 11, 13, 14) for i, _p in ms[0]):
            other = True
        for i, bse in a.st.floor_offer_log.get(s, []):
            if bse["wts"] is not None and any(v > 0 for v in bse["wts"][2:]):
                other = True
    x["other_class"] = other
    fh, fn, dfn, dfh = findables_hooked(a)
    x["fh"], x["fn"], x["dfn"], x["dfh"] = fh, fn, dfn, dfh
    floor_sites = {p["site"] for p in a.st.floor_picks}
    ps = hk.pointed_sites(a.wh, a.chron.rows, a.res.rows, a.res.params)
    x["floor_hooked"] = sum(1 for p in a.st.floor_picks if p["site"] in ps)
    x["nonarms_after"] = sum(1 for p in fa if not (p[2] == 3 and p[3] in (1, 2)))
    x["hooks_after"] = len(a.res.rows)
    x["templates_after"] = len({h[1] for h in a.res.rows})
    x["hooks_before"] = len(b.res.rows)
    x["templates_before"] = len({h[1] for h in b.res.rows})
    # hook polish figures
    pb = hk.params_by_hook(a.res.params)
    t1c = [h for h in a.res.rows if h[1] == 1 and pb[h[0]][1] == 1]
    x["t1_cast"] = len(t1c)
    x["t1_cast_cult"] = sum(1 for h in t1c if h[2] == 7)
    x["t1_cast_realm"] = sum(1 for h in t1c if h[2] == 3)
    pbb = hk.params_by_hook(b.res.params)
    x["t16_before"] = (sum(1 for h in b.res.rows if h[1] == 16 and pbb[h[0]][2] != 0), sum(1 for h in b.res.rows if h[1] == 16))
    x["t16_after"] = (sum(1 for h in a.res.rows if h[1] == 16 and pb[h[0]][2] != 0), sum(1 for h in a.res.rows if h[1] == 16))
    x["t21"] = sum(1 for h in a.res.rows if h[1] == 21)
    cnt = {}
    for h in a.res.rows:
        if h[14] == 1:
            continue
        for f in hk.factions_of(dict(t=h[1], gt=h[2], gid=h[3], params=tuple(pb.get(h[0], [])))):
            cnt[f] = cnt.get(f, 0) + 1
    x["faction_max"] = max(cnt.values()) if cnt else 0
    cntb = {}
    for h in b.res.rows:
        if h[14] == 1:
            continue
        for f in hk.factions_of(dict(t=h[1], gt=h[2], gid=h[3], params=tuple(pbb.get(h[0], [])))):
            cntb[f] = cntb.get(f, 0) + 1
    x["faction_cut"] = sum(max(0, n - 3) for n in cntb.values())
    E = a.wh.E
    x["t23_age_before"] = [E - a.wh.year(h[12]) for h in b.res.rows if h[1] == 23]
    x["t23_age_after"] = [E - a.wh.year(h[12]) for h in a.res.rows if h[1] == 23]
    x["hk_floor_short"] = a.res.floor_short
    return x


def pq(xs, q):
    xs = sorted(xs)
    if not xs:
        return 0
    return xs[min(len(xs) - 1, (len(xs) * q) // 100)]


def census(directory, seeds, jobs, out_path):
    import multiprocessing
    paths = [os.path.join(directory, "w%d.db" % s) for s in seeds]
    with multiprocessing.Pool(jobs) as pool:
        xs = pool.map(census_world, paths, chunksize=1)
    lines = []
    P = lines.append
    for x in xs:
        P("seed %d F %d need %d added %d short %d guarded %d unguarded %d picks %s guards %s bad %d" % (
            x["seed"], x["F"], x["need"], x["counts"].get("floor_added", 0), x["counts"].get("floor_short", 0),
            x["counts"].get("floor_guarded", 0), x["counts"].get("floor_unguarded", 0),
            ",".join("s%d:%s%d/r%d/c%d/q%d" % (p["site"], "m" if p["kind"] == "miss" else "", p["source"], p["r"], p["sub"],
                                              p["q"]) for p in x["picks"]),
            ",".join("s%d:%s" % (s, ("g%d" % g) if g is not None else "-") for s, g, _b in x["guards"]), len(x["bad"])))
        for b in x["bad"][:5]:
            P("  FAIL " + b)
    for label, sel in (("A", lambda x: 0 <= x["seed"] <= 99), ("B", lambda x: 100 <= x["seed"] <= 199), ("pooled", lambda x: True)):
        S = [x for x in xs if sel(x)]
        if not S:
            continue
        fl = [x for x in S if x["need"] > 0]
        picks = [p for x in S for p in x["picks"]]
        guards = [g for x in S for g in x["guards"]]
        P("== %s: %d worlds" % (label, len(S)))
        P("FF1 worlds below 4 after the floor %d; floor_short > 0 in %d" % (
            sum(1 for x in S if x["F_after"] < 4), sum(1 for x in S if x["counts"].get("floor_short", 0) > 0)))
        P("FF2 floor worlds %d, items %d (need %d); worlds changed %d, changed without need %d, need without change %d" % (
            len(fl), sum(x["counts"].get("floor_added", 0) for x in S), sum(x["need"] for x in S),
            sum(1 for x in S if x["changed"]), sum(1 for x in S if x["changed"] and x["need"] == 0 and x["F_before"] == x["F"]),
            sum(1 for x in fl if not x["changed"])))
        P("FF3 floor items hooked %d of %d; worlds with findables hooked below min(F, 4): %d" % (
            sum(x["floor_hooked"] for x in S), len(picks), sum(1 for x in S if x["fh"] < min(x["fn"], 4))))
        ed = sum(x["empty_floor_dungeons"] for x in S)
        gg = [g for _s, g, _b in guards]
        P("FF4 floor dungeons empty before %d, guarded %d (%.1f%%); groups g0 %d g1 %d g2 %d g3 %d none %d" % (
            ed, sum(1 for g in gg if g is not None), 100.0 * sum(1 for g in gg if g is not None) / ed if ed else 0,
            gg.count(0), gg.count(1), gg.count(2), gg.count(3), gg.count(None)))
        P("FF5 inhabited dungeons before %d of %d, after %d" % (sum(x["inhabited_before"] for x in S),
                                                            sum(x["dungeons"] for x in S), sum(x["inhabited_after"] for x in S)))
        P("FF6 undead among inhabited: before %d of %d, after %d of %d" % (
            sum(x["undead_before"] for x in S), sum(x["inhabited_before"] for x in S), sum(x["undead_after"] for x in S),
            sum(x["inhabited_after"] for x in S)))
        miss7 = []
        for x in fl:
            regs = len({p["region"] for p in x["picks"]})
            if regs < min(x["need"], x["cand_regions"]):
                miss7.append("%d(%d<%d)" % (x["seed"], regs, min(x["need"], x["cand_regions"])))
        bysrc = {}
        for p in picks:
            k = "5r" if p["kind"] == "5r" else ("m%d" % p["source"] if p["kind"] == "miss" else "%d" % p["source"])
            bysrc[k] = bysrc.get(k, 0) + 1
        P("FF7 spread misses %d: %s; by source %s" % (len(miss7), " ".join(miss7) or "-",
                                                      " ".join("%s:%d" % kv for kv in sorted(bysrc.items()))))
        ff8 = [x["seed"] for x in S if any(p["source"] == 20 or p["kind"] == "repeat" for p in x["picks"])]
        P("FF8 worlds with source 20 or a repeat: %s" % (" ".join(str(s) for s in ff8) or "-"))
        oc = [p for x in fl if x["other_class"] for p in x["picks"]]
        aa = sum(1 for p in oc if p["sub"] in (1, 2))
        P("FF9 floor worlds where history offers another class %d; arms and armour %d of %d (%.1f%%); classes all floor "
          "items %s" % (sum(1 for x in fl if x["other_class"]), aa, len(oc), 100.0 * aa / len(oc) if oc else 0,
                        "/".join(str(sum(1 for p in picks if p["sub"] == k)) for k in range(1, 6))))
        gk = {}
        for x in S:
            for k in x["guard_kind"]:
                gk[k] = gk.get(k, 0) + 1
        tot = sum(gk.values())
        P("FF10 guards by kind %s (top %.1f%%)" % (" ".join("%s:%d" % kv for kv in sorted(gk.items(), key=lambda kv: -kv[1])),
                                                    100.0 * max(gk.values()) / tot if tot else 0))
        q2 = sum(1 for p in picks if p["q"] >= 2)
        q3 = sum(1 for p in picks if p["q"] >= 3)
        P("FF11 quality >= 2 %d of %d (%.1f%%), quality 3 %d (%.1f%%)" % (q2, len(picks), 100.0 * q2 / len(picks) if picks else 0,
                                                                        q3, 100.0 * q3 / len(picks) if picks else 0))
        P("HP1 T1 cast-out rows %d: cult %d, fallback %d, realm %d" % (
            sum(x["t1_cast"] for x in S), sum(x["t1_cast_cult"] for x in S),
            sum(x["t1_cast"] - x["t1_cast_cult"] - x["t1_cast_realm"] for x in S), sum(x["t1_cast_realm"] for x in S)))
        tb = [sum(x["t16_before"][i] for x in S) for i in (0, 1)]
        ta = [sum(x["t16_after"][i] for x in S) for i in (0, 1)]
        P("HP2 T16 rows citing a raid: before %d of %d (%.1f%%), after %d of %d (%.1f%%)" % (
            tb[0], tb[1], 100.0 * tb[0] / tb[1] if tb[1] else 0, ta[0], ta[1], 100.0 * ta[0] / ta[1] if ta[1] else 0))
        P("HP3 T21 rows per world median %d max %d" % (pq([x["t21"] for x in S], 50), max(x["t21"] for x in S)))
        P("HP4 largest regular rows naming one faction %d; worlds where the cap removed a row %d" % (
            max(x["faction_max"] for x in S), sum(1 for x in S if x["faction_cut"] > 0)))
        P("HP5 T23 median age before %d after %d" % (pq([a for x in S for a in x["t23_age_before"]], 50),
                                                     pq([a for x in S for a in x["t23_age_after"]], 50)))
        P("HP6 hooks min %d median %d; templates min %d; hook floor short in %d worlds" % (
            min(x["hooks_after"] for x in S), pq([x["hooks_after"] for x in S], 50), min(x["templates_after"] for x in S),
            sum(1 for x in S if x["hk_floor_short"] > 0)))

        def poorest(key):
            m = min(key(x) for x in S)
            return "%d (seed %s)" % (m, " ".join(str(x["seed"]) for x in S if key(x) == m)[:60])
        P("poorest: findables %s; findables hooked %s; non-arms findables %s; inhabited dungeons %s; hooks %s; "
          "templates %s" % (poorest(lambda x: x["F_after"]), poorest(lambda x: x["fh"]),
                            poorest(lambda x: x["nonarms_after"]), poorest(lambda x: x["inhabited_after"]),
                            poorest(lambda x: x["hooks_after"]), poorest(lambda x: x["templates_after"])))
        f4 = [x["seed"] for x in S if x["F"] >= 4]
        P("worlds with F >= 4 (no floor): %d; first %s" % (len(f4), " ".join(str(s) for s in f4[:12])))
        P("invariant failures %d" % sum(len(x["bad"]) for x in S))
    text = "\n".join(lines) + "\n"
    if out_path:
        with open(out_path, "w") as f:
            f.write(text)
    sys.stdout.write("\n".join(ln for ln in lines if not ln.startswith("seed ") and not ln.startswith("  FAIL")) + "\n")
    return 1 if any(x["bad"] for x in xs) else 0


def selfcheck():
    fails = check_fixtures()
    fails += check_floor_expects()
    fails += check_hook_expects()
    try:
        same = open(GOLDEN, encoding="ascii").read() == golden_text() if os.path.exists(GOLDEN) else False
        if not same:
            fails.append("golden differs from the reference (run `golden`)")
    except Fatal as e:
        fails.append("golden: %s" % e)
    # determinism: two derivations of one world agree
    for name, kind, path in GOLDEN_CASES[:1] + GOLDEN_CASES[-3:-2]:
        ts, tp, t, caps = case_tunings(kind)
        a, b = compute(path, ts, tp, t, caps), compute(path, ts, tp, t, caps)
        if a.st.prizes != b.st.prizes or a.st.dungeons != b.st.dungeons or a.res.rows != b.res.rows:
            fails.append("%s: two derivations differ" % name)
    for f in fails[:60]:
        print("FAIL " + f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    opt = lambda k, d=None: argv[argv.index(k) + 1] if k in argv else d   # noqa: E731
    try:
        if cmd == "golden":
            text = golden_text()
            if "--check" in argv:
                same = os.path.exists(GOLDEN) and open(GOLDEN, encoding="ascii").read() == text
                print("golden: %s" % ("same" if same else "DIFFERS"))
                return 0 if same else 1
            with open(GOLDEN, "w", encoding="ascii", newline="\n") as f:
                f.write(text)
            return 0
        if cmd == "identity":
            text = identity_text(opt("--cli", CLI_051))
            if "--check" in argv:
                same = os.path.exists(IDENTITY) and open(IDENTITY, encoding="ascii").read() == text
                print("identity: %s" % ("same" if same else "DIFFERS"))
                return 0 if same else 1
            with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
                f.write(text)
            return 0
        if cmd == "inputs":
            return cmd_inputs(opt("--cli", CLI_051))
        if cmd == "fixtures":
            write_fixtures()
            return 0
        if cmd == "check-world":
            return check_world(argv[1], opt("--tuning", "shipped"), opt("--cli"))
        if cmd == "census":
            lo, hi = opt("--seeds", "0-199").split("-")
            return census(opt("--dir", SWEEP), range(int(lo), int(hi) + 1), int(opt("--jobs", "2")), opt("--out"))
        if cmd == "selfcheck":
            return selfcheck()
        if cmd == "grids":
            sys.stdout.write("\n".join(floor_grid_lines() + hook_grid_lines()) + "\n")
            bad = check_floor_expects() + check_hook_expects()
            for b in bad:
                print("FAIL " + b)
            return 1 if bad else 0
    except Fatal as e:
        print("p6_07b_floor_reference: %s" % e)
        return 1
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
