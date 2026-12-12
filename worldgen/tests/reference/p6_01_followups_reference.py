#!/usr/bin/env python3
"""The test writer's reference for P6-01 "Carried follow-ups" (docs/specs/p6-01-carried-followups.md r1 with the lead
rulings L-1 to L-3; generator 0.43.0, schema 20, history report v22).

    python3 -B worldgen/tests/reference/p6_01_followups_reference.py golden [PATH|-] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_01_followups_reference.py vectors NAME
    python3 -B worldgen/tests/reference/p6_01_followups_reference.py self-test
    python3 -B worldgen/tests/reference/p6_01_followups_reference.py check-world DB...
    python3 -B worldgen/tests/reference/fa_05_serve.py p6_01_followups_reference witnesses   (from the repository root)

Written from the spec only (never from C++ output). It reuses p3_engine_reference.py's renderer (P3-04 8.5, with
the 0.42.0 catalogue served by fa_05_serve through p3_report_reference's default version) and p3_data_reference.py
(through p3_report_reference) for the data.

golden: worldgen/tests/golden/p6-01-followups.txt (11.3):
  template 71 <sha256>, template 85 <sha256>     the templates of 1 (UTF-8 text)
  vector render_71_85 <n> <sha256>                hand-built events of 71 and 85 rendered with 1's templates: 0, 1
                                                  and 2 orders; no ally, a winner ally, a loser ally, both; pass 0 to
                                                  2; for 85 the Butcher cause absent or present; winner_dead and
                                                  loser_dead 0, 1 and 2. Line: `<kind> o<orders> a<allies> p<pass>
                                                  b<butcher> w<winner_dead> l<loser_dead> <sentence>`
  vector water_depth_text <n> <sha256>            10: `<v> <text>` for v in 0, 1, 15, 25, 1731, 32768, 65535, -5
  bound world_orders_max 1 12                     4
  case geo-seed-42-512
  table allied_order_sentences <n> <sha256>       every 71 and 85 with `ordered` 1, ascending id: `e<id> <sentence>`
                                                  (the world: p3_report_reference build-inputs, --inputs DIR)
A vector's or table's sha256 is over its lines, each followed by LF. `vectors NAME` prints a vector's lines.

check-world: I3 and I4 (12) on world files (the reference's or the C++'s): every truce ending a rebellion war is
followed in its year by a 126 with how 1 citing it and the vassal row (V, O) is out of force after the year; no
rendered 71 or 85 holds ", with " before its region and " at its side"; every one with `ordered` 1 ends its order
clause with " fought on the winning side" (the sentence holds " fought on the winning side; ").
"""
import hashlib
import os
import sqlite3
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import p3_report_reference as prr  # noqa: E402  (default version: 0.42.0 rules, stamped 0.43.0)
import p3_engine_reference as pe  # noqa: E402
import fa_04_orders_reference as f4  # noqa: E402

REPO = os.path.abspath(os.path.join(_HERE, "..", "..", ".."))
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-01-followups.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-01-identity.txt")
DEFAULT_INPUTS = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-01", "tests",
                              "report-inputs")
VERSION = "0.43.0"

# --- 1: the order clause of 71 and 85 ----------------------------------------------------------------------------
CLAUSE_042 = "{ordered?, with |}{order:all}{ordered? at its side|}"
CLAUSE_043 = "{ordered?, and |}{order:all}{ordered? fought on the winning side|}"
# The 0.42.0 templates of FA-05 2.2 (fa_04_orders_reference.BATTLE_TEMPLATES_042), each holding CLAUSE_042 once.
TEMPLATES_042 = {k: f4.BATTLE_TEMPLATES_042[k] for k in (71, 85)}
assert all(t.count(CLAUSE_042) == 1 for t in TEMPLATES_042.values())
TEMPLATES_043 = {k: t.replace(CLAUSE_042, CLAUSE_043) for k, t in TEMPLATES_042.items()}
KEYS = {71: "allied_battle", 85: "battle_led"}

# --- 4 ---------------------------------------------------------------------------------------------------------
WORLD_ORDERS_MAX = (1, 12)

# --- hand-built events (names of the spec's samples) -------------------------------------------------------------
CIV, SETTLEMENT, REGION, FIGURE, FACTION = 3, 4, 5, 6, 7
NAMES = {(CIV, 1): "The Realm of Ithieglie", (CIV, 2): "The Grork Horde", (CIV, 3): "The Hold of Dulimin",
         (CIV, 4): "Clan Durgarin", (FACTION, 1): "The Wardens of the Iron Gate", (FACTION, 2): "The Grey Tower Wardens",
         (FIGURE, 1): "Miecie the Hammer", (FIGURE, 2): "Grark", (REGION, 1): "The Brake of Antlers"}
ALLIES = ((), ("winner",), ("loser",), ("winner", "loser"))   # a0 to a3


def catalogue():
    """The served 0.42.0 catalogue (141 kinds; 71 and 85 with the role `order` and the value `ordered`) with 1's
    templates on 71 and 85 and the shipped templates of the cause kinds the battles read."""
    cat = {k["id"]: dict(k) for k in pe.COMPILED}
    assert len(cat) == 141, len(cat)
    for kid in (71, 85):
        assert cat[kid]["key"] == KEYS[kid]
        assert [r["role"] for r in cat[kid]["roles"]][-1] == "order" and cat[kid]["values"][-1] == "ordered"
        cat[kid]["templ"] = TEMPLATES_043[kid]
    return cat


def role_seq(k, role):
    return next(r["seq"] for r in k["roles"] if r["role"] == role)


def value_seq(k, key):
    return k["values"].index(key) + 1


def hand_event(cat, kid, orders, allies, pas, butcher, wd, ld):
    """One hand-built event (id 1, year 900) and its causes (id 2, a bearer_corrupted when butcher)."""
    k = cat[kid]
    parts = [(1, role_seq(k, "winner"), CIV, 1), (2, role_seq(k, "loser"), CIV, 2)]
    if "winner" in allies:
        parts.append((len(parts) + 1, role_seq(k, "winner_ally"), CIV, 3))
    if "loser" in allies:
        parts.append((len(parts) + 1, role_seq(k, "loser_ally"), CIV, 4))
    if kid == 85:
        parts.append((len(parts) + 1, role_seq(k, "winner_general"), FIGURE, 1))
        parts.append((len(parts) + 1, role_seq(k, "loser_general"), FIGURE, 2))
    for o in range(1, orders + 1):
        parts.append((len(parts) + 1, role_seq(k, "order"), FACTION, o))
    values = {value_seq(k, "winner_dead"): wd, value_seq(k, "loser_dead"): ld, value_seq(k, "pass"): pas,
              value_seq(k, "ordered"): 1 if orders else 0}
    causes = [2] if butcher else []
    bc = next(x for x in cat.values() if x["key"] == "bearer_corrupted")
    evs = {1: dict(year=900, end_year=900, kind=kid, region=1, settlement=0, participants=parts, values=values,
                   causes=causes),
           2: dict(year=880, end_year=880, kind=bc["id"], region=0, settlement=0, participants=[], values={},
                   causes=[])}
    return dict(catalogue=cat, events=evs, name=lambda t, x, form: NAMES[(t, x)])


def render_cases():
    cat = catalogue()
    out = []
    for kid in (71, 85):
        for orders in (0, 1, 2):
            for ai, allies in enumerate(ALLIES):
                for pas in (0, 1, 2):
                    for butcher in ((0, 1) if kid == 85 else (0,)):
                        for wd in (0, 1, 2):
                            for ld in (0, 1, 2):
                                s = pe.render(hand_event(cat, kid, orders, allies, pas, butcher, wd, ld), 1)
                                out.append("%d o%d a%d p%d b%d w%d l%d %s" % (kid, orders, ai, pas, butcher, wd, ld, s))
    return out


# --- 10: the water_depth text without a cell ----------------------------------------------------------------------
WATER_VALUES = (0, 1, 15, 25, 1731, 32768, 65535, -5)


def land_metres2(v):
    """P1-07 3.2: one land unit is 4 cm; two decimals, exact."""
    c = 4 * v
    sign = "-" if c < 0 else ""
    c = abs(c)
    return "%s%d.%02d" % (sign, c // 100, c % 100)


def tenths(v):
    """P1-07 3.2: one sea unit is 1 dm; one decimal, exact."""
    sign = "-" if v < 0 else ""
    a = abs(v)
    return "%s%d.%d" % (sign, a // 10, a % 10)


def water_depth_text(v):
    """10: the one-argument form of format_layer_value("water_depth", v)."""
    if v == 0:
        return "0 m (no standing water)"
    if v > 0:
        return land_metres2(v) + " m deep in a lake, " + tenths(v) + " m at sea"
    return tenths(v) + " m deep"


def water_lines():
    return ["%d %s" % (v, water_depth_text(v)) for v in WATER_VALUES]


# --- world files -------------------------------------------------------------------------------------------------

def rows(conn, sql, args=()):
    return [tuple(r) for r in conn.execute(sql, args).fetchall()]


def ordered_battles(conn):
    """(event id, kind, ordered) of every 71 and 85, ascending id."""
    out = []
    for kid in (71, 85):
        seq = rows(conn, "SELECT seq FROM event_kind_value WHERE kind = ? AND key = 'ordered'", (kid,))
        s = seq[0][0] if seq else None
        for (eid,) in rows(conn, "SELECT id FROM event WHERE kind = ? ORDER BY id", (kid,)):
            v = rows(conn, "SELECT value FROM event_value WHERE event = ? AND seq = ?", (eid, s)) if s else []
            out.append((eid, kid, v[0][0] if v else 0))
    return sorted(out)


def sentence_lines(path):
    """11.3's world case: `e<id> <sentence>` of every 71 and 85 with ordered 1."""
    w = prr.load_world(path)
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    try:
        return ["e%d %s" % (eid, w.sentence(eid)) for eid, _k, o in ordered_battles(conn) if o == 1]
    finally:
        conn.close()


def i4_problems(path):
    w = prr.load_world(path)
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    out = []
    try:
        for eid, kid, o in ordered_battles(conn):
            s = w.sentence(eid)
            if ", with " in s and " at its side" in s:
                out.append("I4: e%d holds ', with ' and ' at its side': %s" % (eid, s))
            if o == 1 and " fought on the winning side; " not in s:
                out.append("I4: e%d (ordered 1) lacks ' fought on the winning side; ': %s" % (eid, s))
            if o == 0 and " fought on the winning side" in s:
                out.append("I4: e%d (ordered 0) names the winning side: %s" % (eid, s))
    finally:
        conn.close()
    return out


def i3_problems(path):
    """I3: every truce (28) that ends a rebellion war (a war row whose since_event is a war_declared citing a claim,
    kind 20 or 39, that cites a 125 of (V, O)) is followed in its year by a 126 of (V, O) with how 1 citing it, and no
    vassal row (V, O) is in force after the truce's year. Returns (problems, rebellion wars, truces)."""
    conn = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
    try:
        kind = dict(rows(conn, "SELECT id, key FROM event_kind"))
        ev = {r[0]: r for r in rows(conn, "SELECT id, year, kind FROM event")}
        causes = {}
        for e, c in rows(conn, "SELECT event, cause FROM event_cause"):
            causes.setdefault(e, []).append(c)
        parts = {}
        for e, _s, role, _t, x in rows(conn, "SELECT event, seq, role, entity_type, entity_id FROM event_participant"):
            parts.setdefault(e, {})[role] = x
        vseq = {}
        for k, s, key in rows(conn, "SELECT kind, seq, key FROM event_kind_value"):
            vseq[(k, key)] = s
        vals = {(e, s): v for e, s, v in rows(conn, "SELECT event, seq, value FROM event_value")}
        k125 = next(i for i, k in kind.items() if k == "vassal_rebelled")
        k126 = next(i for i, k in kind.items() if k == "vassal_freed")
        claims = {i for i, k in kind.items() if k in ("claim", "claim_settlements")}
        decl = next(i for i, k in kind.items() if k == "war_declared")
        truce = next(i for i, k in kind.items() if k == "truce")
        vassal = rows(conn, "SELECT a_id, b_id, since, until FROM relation WHERE kind = 'vassal' AND a_type = 3 "
                            "AND b_type = 3")
        wars = rows(conn, "SELECT since_event, until_event FROM relation WHERE kind = 'war'")
        out, n_wars, n_truces = [], 0, 0
        for since_e, until_e in wars:
            if ev.get(since_e, (0, 0, 0))[2] != decl:
                continue
            pair = None
            for c in causes.get(since_e, []):
                if ev[c][2] in claims:
                    for r in causes.get(c, []):
                        if ev[r][2] == k125:
                            pair = (parts[r][1], parts[r][2])   # role 1 rebel, role 2 overlord
            if pair is None:
                continue
            n_wars += 1
            if until_e not in ev or ev[until_e][2] != truce:
                continue
            n_truces += 1
            y = ev[until_e][1]
            ok = any(ev[e][2] == k126 and ev[e][1] == y and until_e in causes.get(e, []) and
                     (parts[e][1], parts[e][2]) == pair and vals.get((e, vseq[(k126, "how")])) == 1 for e in ev)
            if not ok:
                out.append("I3: truce e%d (%d) of the rebellion of c%d against c%d has no 126 with how 1 citing it"
                           % (until_e, y, pair[0], pair[1]))
            for a, b, since, until in vassal:
                if (a, b) == pair and since <= y and (until is None or until > y):
                    out.append("I3: the vassal row (c%d, c%d) since %d is in force after the truce e%d (%d)"
                               % (a, b, since, until_e, y))
        return out, n_wars, n_truces
    finally:
        conn.close()


# --- golden ------------------------------------------------------------------------------------------------------

def vec_hash(lines):
    return hashlib.sha256("".join(ln + "\n" for ln in lines).encode("utf-8")).hexdigest()


def vectors():
    return {"render_71_85": render_cases(), "water_depth_text": water_lines()}


HEADER = """# P6-01 11.3: golden values of the carried follow-ups (generator 0.43.0, schema 20, report v22), written by
# worldgen/tests/reference/p6_01_followups_reference.py golden (the test writer's reference, never from C++ output).
# Lines: template <id> <sha256 of the UTF-8 text> (1); vector <name> <count> <sha256 of the lines, each followed by
# LF> (render_71_85: hand-built 71 and 85 rendered with 1's templates by p3_engine_reference's renderer;
# water_depth_text: 10's one-argument text; `vectors NAME` prints them); bound world_orders_max <lo> <hi> (4); then
# the world case geo-seed-42-512 (generate --seed 42 --map-size 512, history replayed by p3_report_reference
# build-inputs): table allied_order_sentences <n> <sha256> over `e<id> <sentence>` of every 71 and 85 with
# `ordered` 1, ascending id; `case <name> PENDING` when its world was not given (--inputs DIR)."""


def golden_text(inputs):
    out = [HEADER]
    for kid in (71, 85):
        out.append("template %d %s" % (kid, hashlib.sha256(TEMPLATES_043[kid].encode("utf-8")).hexdigest()))
    for name, lines in sorted(vectors().items()):
        out.append("vector %s %d %s" % (name, len(lines), vec_hash(lines)))
    out.append("bound world_orders_max %d %d" % WORLD_ORDERS_MAX)
    db = os.path.join(inputs, "geo-seed-42-512.db") if inputs else None
    if db is None or not os.path.exists(db):
        out.append("case geo-seed-42-512 PENDING")
    else:
        lines = sentence_lines(db)
        out.append("case geo-seed-42-512")
        out.append("table allied_order_sentences %d %s" % (len(lines), vec_hash(lines)))
    return "\n".join(out) + "\n"


# --- self-test ---------------------------------------------------------------------------------------------------

def self_test():
    import tomllib
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL: %s: %r != %r" % (what, got, want))
            bad += 1
    # 1: the shipped report.toml and the test data roots hold 1's templates, every other kind as at 0.42.0
    ident = {}
    with open(IDENTITY, encoding="utf-8") as f:
        for ln in f:
            if ln.startswith("template "):
                _t, i, h = ln.split()
                ident[int(i)] = h
    eq("identity: 141 templates", sorted(ident), list(range(1, 142)))
    for kid in (71, 85):
        eq("identity: template %d is 0.42.0's" % kid, ident[kid],
           hashlib.sha256(TEMPLATES_042[kid].encode("utf-8")).hexdigest())
    keyid = {k["key"]: k["id"] for k in pe.COMPILED}
    for root in ("game/data", "worldgen/tests/data/geo", "worldgen/tests/data/geo-small"):
        with open(os.path.join(REPO, root, "history", "report.toml"), "rb") as f:
            ev = {e["kind"]: e["template"] for e in tomllib.load(f)["history"]["report"]["events"]}
        for key, t in ev.items():
            kid = keyid[key]
            want = TEMPLATES_043[kid] if kid in TEMPLATES_043 else None
            if want is not None:
                eq("%s %s" % (root, key), t, want)
            else:
                eq("%s %s unchanged" % (root, key), hashlib.sha256(t.encode("utf-8")).hexdigest(), ident[kid])
    for kid in (71, 85):
        eq("1: template %d passes template_problem" % kid, pe.template_problem(catalogue()[kid], TEMPLATES_043[kid]),
           None)
        eq("1: template %d changes only the clause" % kid, TEMPLATES_043[kid].replace(CLAUSE_043, CLAUSE_042),
           TEMPLATES_042[kid])
    eq("1: 85's clause after the Butcher's", "gave no quarter| and |}" + CLAUSE_043 + "; {loser_dead?" in
       TEMPLATES_043[85], True)
    # 1: the spec's samples
    cat = catalogue()
    s = pe.render(hand_event(cat, 71, 1, ("winner",), 0, 0, 2, 2), 1)
    eq("1: 71 one order, a winner ally (shape of the first sample)", s,
       "The Realm of Ithieglie, with the Hold of Dulimin, defeated the Grork Horde in the Brake of Antlers, and the "
       "Wardens of the Iron Gate fought on the winning side; two of the defeated and two of the victors fell.")
    s = pe.render(hand_event(cat, 85, 2, ("loser",), 0, 1, 1, 0), 1)
    eq("1: 85 two orders, a loser ally, the Butcher", s,
       "The Realm of Ithieglie under Miecie the Hammer defeated the Grork Horde under Grark, with Clan Durgarin, in "
       "the Brake of Antlers and gave no quarter, and the Wardens of the Iron Gate and the Grey Tower Wardens fought "
       "on the winning side; none of the defeated and one of the victors fell.")
    s0 = pe.render(hand_event(cat, 85, 0, ("loser",), 1, 0, 1, 1), 1)
    cat42 = dict(cat)
    cat42[85] = dict(cat[85], templ=TEMPLATES_042[85])
    eq("1: ordered 0 is exactly as at 0.42.0", s0, pe.render(hand_event(cat42, 85, 0, ("loser",), 1, 0, 1, 1), 1))
    for ln in render_cases():
        if ", with " in ln and " at its side" in ln:
            eq("I4 on the vector", ln, "")
        if " o0 " in ln and "fought" in ln:
            eq("ordered 0 names no order", ln, "")
        if " o0 " not in ln and " fought on the winning side; " not in ln:
            eq("ordered 1 ends with the clause", ln, "")
    # 10
    eq("10: 25", water_depth_text(25), "1.00 m deep in a lake, 2.5 m at sea")
    eq("10: 1731", water_depth_text(1731), "69.24 m deep in a lake, 173.1 m at sea")
    eq("10: 0", water_depth_text(0), "0 m (no standing water)")
    eq("10: -5", water_depth_text(-5), "-0.5 m deep")
    eq("versions", (prr.stamp_version(), prr.V22), (VERSION, True))
    print("p6_01_followups_reference self-test: %d failures" % bad)
    return 1 if bad else 0


# --- 8.2: witnesses of the fixtures only the references replay ------------------------------------------------------
# Re-picked on seeds 0 to 49 (test writer, 2026-12-09, served 0.42.0 chain; histories are 0.43.0's by I1). pantheon-report
# (span 2000, four realms a race, its fixture's edits; the stress geography of the seed): certain act in 21 seeds,
# stir in 41, ended suppressed in 32; seed 3 holds all three. artifacts-h21 (turbulent, span 6000): claim cited on
# seeds 1, 2, 3 and 14, 15 of the 17 seeds searched (the search stopped there). C++ has no builder for these fixture
# contents (history_pantheon_golden_test.cpp's note), so the witnesses are asserted here (tests notes T-6).
WITNESSES = (("pantheon", "pantheon-report.toml", 3, ("certain act", "stir", "ended suppressed")),
             ("artifacts", "artifacts-h21.toml", 1, ("claim cited",)))


def witnesses():
    bad = 0
    for which, fname, seed, want in WITNESSES:
        if which == "pantheon":
            import p5_08_pantheon_reference as m
            m._pcr().use_version(m.VERSION)
            d, cases, _p, _doc = m.fixture_data(fname)
            _s, case, act = cases[0]
            res, _inp = m.run_case(seed, d, case, act)
        else:
            import p5_11_artifacts_reference as m
            m._p508()._pcr().use_version(m._p508().VERSION)
            d, cases, _p, _doc = m.fixture_data(fname)
            res, _inp = m.run_case(seed, d, cases[0][1])
        got = m.paths_of(res)
        missing = [w for w in want if w not in got]
        print("%s seed %d: %s" % (fname[:-5], seed, "ok" if not missing else "MISSING %s" % ", ".join(missing)))
        bad += len(missing)
    return 1 if bad else 0


def _opt(argv, name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd, rest = argv[0], argv[1:]
    if cmd == "self-test":
        return self_test()
    if cmd == "vectors":
        for ln in vectors()[rest[0]]:
            print(ln)
        return 0
    if cmd == "golden":
        text = golden_text(_opt(rest, "--inputs", DEFAULT_INPUTS))
        path = rest[0] if rest and not rest[0].startswith("--") else GOLDEN
        if path == "-":
            sys.stdout.write(text)
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            print("wrote %s" % path)
        return 0
    if cmd == "witnesses":
        return witnesses()
    if cmd == "check-world":
        bad = 0
        for p in rest:
            i3, nw, nt = i3_problems(p)
            i4 = i4_problems(p)
            for m in i3 + i4:
                print("%s: %s" % (p, m))
            bad += len(i3) + len(i4)
            print("%s: rebellion wars %d, ended by a truce %d; %d problems" % (p, nw, nt, len(i3) + len(i4)))
        return 1 if bad else 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
