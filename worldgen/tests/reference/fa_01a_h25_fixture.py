#!/usr/bin/env python3
"""Writes the FA-01a report fixtures (docs/specs/fa-01a-vassalage-followups.md r1, 7.2 item 4; format v16, schema 16):

  worldgen/tests/data/history-report/h24-v16.toml and h24-v16.expected.txt   H24 at v16
  worldgen/tests/data/history-report/h25-v16.toml and h25-v16.expected.txt   H25

  python3 -B worldgen/tests/reference/fa_01a_h25_fixture.py

Both are built with fa_01_h24_fixture.py's machinery (Builder, catalogue, dump) on H23 (h23-v14.toml) and carry the
0.35.0 catalogue: kinds 121 to 128 as at 0.34.0 with FA-01a 3.3's templates of 40, 122, 124, 125 and 126.

H24 at v16 (reading T-13) is H24's era with what 0.35.0's readers and invariants ask of it: c2's release in 6100 gets
its reason (c2 marched for c3 in 6080, a 123, cited by the 126, V9 and 6.3), the refusal of 6340 in the bond's first
century is motive 5 (6.5), and the rebellion of motive 3 in 6650 cites the disposition_turned e1395 (orcs and goblins,
V14). H24 (h24-v15) is unchanged for FA-01's tests at 0.34.0.

H25 (reading T-14: "built from H24" is read as H24's base, H23 and its builder, with an era of its own among H23's four
standing realms c2, c3, c5, c9, years 6000 to 7999) holds: threat submissions under a kind 20 claim laid earlier
(6005, 6010) and the same year (6600) and a kind 39 claim the same year (6020); a foothold surrender (kind 40 citing a
121); a tribute of one soul and of two; a refusal of motive 5 and one of motive 4, counted, with forfeits and a
defiant town (kind 40 citing the second); excused refusals; a release for service (6100) and one for the overlord's
own war (6260); a lost rebellion of motive 7 (6300, the crushed note on its peace), a won one of motive 6 (6520, the
abandonment note), a truce of motive 3 (6660); a bond open at the end (c5 under c2, named on `vassals:`); five bonds
whose stories make more than six pinned candidates, so that the walk of 4.1 skips c9's bond under c2 and takes the
next.

The expected files hold, one per line, `<level> <line>`: lines the v16 report must contain, from the references
(never C++ output): fa_01_vassalage_reference.py's header, [vassalage] block, realm lines and [stats] keys (as H24's),
and, for H25, p3_report_reference.py's v16 report of the fixture: every chronicle and milestone line of a vassal kind,
of kind 40 and of a peace, war_won or truce in the era, at both levels.

P6-01 8.1 (docs/specs/p6-01-carried-followups.md r1, lead ruling L-2): the motive-3 rebellion of 6650 cites a
disposition_turned that is a turn to wariness, not to hatred. It stays: FA-05's tightened V14 (a turn into hatred)
applies only to a 0.42.0 catalogue or later (L-C3), and H25 stores its v16 catalogue. Changing it would rebuild H25 to
H31 (each fixture script builds on the one before), which P6-01 does not do.
"""
import os
import re
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import fa_01_vassalage_reference as fa  # noqa: E402
import fa_01_h24_fixture as h24  # noqa: E402

DIR = h24.DIR
SRC = h24.SRC
OUT_24 = os.path.join(DIR, "h24-v16.toml")
EXP_24 = os.path.join(DIR, "h24-v16.expected.txt")
OUT_25 = os.path.join(DIR, "h25-v16.toml")
EXP_25 = os.path.join(DIR, "h25-v16.expected.txt")
HATRED_2_6 = 1395      # H23's disposition_turned between goblins (ra2) and orcs (ra6), 5692
ERA_KINDS = ("vassal_submitted", "vassal_tribute", "vassal_joined_war", "vassal_refused", "vassal_rebelled",
             "vassal_freed", "vassal_absorbed", "overlord_defended", "settlements_ceded", "peace", "war_won", "truce")


def catalogue_035(d):
    """H24's catalogue (0.34.0) with FA-01a 3.3's templates."""
    keyof = h24.catalogue(d)
    ks = d["kind"]
    ks[39]["template"] = fa.TEMPLATE_40_035
    for kid, tp in fa.TEMPLATES_035.items():
        ks[kid - 1]["template"] = tp
    return keyof


def start(d):
    d["meta"]["history_span"] = h24.END + 1
    keyof = catalogue_035(d)
    t = d["tables"]
    t["age"][-1][3] = h24.END
    t["phase"][-1][4] = h24.END
    b = h24.Builder(d)
    b.census = []
    return b, keyof


def finish(d, b):
    t = d["tables"]
    last = {}
    for r in t["settlement_census"]:
        last[r[0]] = r
    for s, y, owner in b.census:
        r = list(last[s])
        r[1], r[2] = y, owner
        t["settlement_census"].append(r)
    t["settlement_census"].sort(key=lambda r: (r[0], r[1]))
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    t["region_control"].sort(key=lambda r: (r[0], r[1]))


def pass_settlement(b, sid, to, y):
    for s in b.t["settlement"]:
        if s[0] == sid:
            s[8] = to
    b.census.append((sid, y, to))


def era_24(b):
    """fa_01_h24_fixture.era with the three changes of the docstring."""
    t = b.t
    B1 = b.threat(2, 3, 6010)
    B2 = b.threat(5, 9, 6020)
    b.tribute(2, 3, 6060, 40, 1, B1)
    b.tribute(5, 9, 6070, 20, 1, B2)
    wd = b.war(9, 3, 6080, b.claim(9, 3, 6080, (b.t_civ(9)[7],)))
    b.call("vassal_joined_war", 5, 9, 3, 6080, B2, wd, (1, b.tell("vassal_joined_war")))
    j = b.call("vassal_joined_war", 2, 3, 9, 6080, B1, wd, (0, b.tell("vassal_joined_war")))   # v16: c2's service
    tr6090 = b.end(wd, "truce", 6090, 3, 9)
    b.free(2, 3, 6100, 5, (B1, j))                                                               # v16: its reason
    wd = b.war(3, 5, 6120, b.claim(3, 5, 6120, (b.t_civ(3)[7],)))
    b.add("overlord_defended", 6120, (("overlord", 9), ("vassal", 5), ("enemy", 3)),
          (b.tell("overlord_defended"),), (B2, wd))
    b.end(wd, "peace", 6130, 5, 3)
    b.free(5, 9, 6200, 4, (B2, tr6090))
    B3 = b.threat(2, 5, 6210)
    B4 = b.threat(9, 3, 6250)
    b.tribute(9, 3, 6300, 60, 1, B4)
    _r, wd = b.rebel(2, 5, 6300, 2, B3)
    p = b.end(wd, "peace", 6320, 2, 5)
    b.free(2, 5, 6320, 0, (p,))
    wd1 = b.war(3, 5, 6340, b.claim(3, 5, 6340, (b.t_civ(3)[7],)))
    rf = b.call("vassal_refused", 9, 3, 5, 6340, B4, wd1, (5, 1))                                 # v16: motive 5
    b.tribute(9, 3, 6340, 9, 0, rf, forfeit=1)
    b.end(wd1, "peace", 6350, 3, 5)
    wd2 = b.war(3, 2, 6360, b.claim(3, 2, 6360, (b.t_civ(3)[7],)))
    rf = b.call("vassal_refused", 9, 3, 2, 6360, B4, wd2, (3, 1))
    b.tribute(9, 3, 6360, 9, 0, rf, forfeit=1)
    b.add("settlements_ceded", 6360, (("from", 9), ("to", 3), ("settlement", 9)), (), (rf,), region=5)
    pass_settlement(b, 9, 3, 6360)
    b.end(wd2, "truce", 6370, 2, 3)
    _r, wd = b.rebel(9, 3, 6400, 0, B4)
    tr = b.end(wd, "truce", 6420, 9, 3)
    b.free(9, 3, 6420, 1, (tr,))
    b.rebellion_bond(5, 2, 6450, "won")
    B5 = b.threat(2, 9, 6500)
    b.tribute(2, 9, 6550, 30, 1, B5)
    B6 = b.threat(9, 3, 6600)
    b.free(2, 9, 6600, 3, (B6,))
    _r, wd = b.rebel(9, 3, 6650, 3, B6, causes=(HATRED_2_6,))                                     # v16: V14
    b.end(wd, "peace", 6660, 3, 9)
    b.free(9, 3, 6700, 6, (B6,))
    b.rebellion_bond(5, 9, 6705, "truce")
    b.rebellion_bond(2, 5, 6725, "won")
    b.rebellion_bond(9, 2, 6745, "truce")
    b.rebellion_bond(5, 3, 6765, "won")
    B7 = b.threat(2, 3, 6800)
    B8 = b.threat(9, 5, 6810)
    b.tribute(2, 3, 6850, 35, 1, B7)
    b.tribute(9, 5, 6910, 50, 2, B8)
    wd = b.war(3, 9, 7000, b.claim(3, 9, 7000, (b.t_civ(3)[7],)))
    b.call("vassal_refused", 2, 3, 9, 7000, B7, wd, (2, 0))
    b.end(wd, "peace", 7010, 3, 9)
    ab = b.add("vassal_absorbed", 7400, (("vassal", 2), ("overlord", 3)), (600, b.tell("vassal_absorbed")), (B7,),
               region=18, settlement=2)
    b.close_all(2, 7400, ab)
    civ = b.t_civ(2)
    civ[8], civ[9] = 7400, ab
    pass_settlement(b, 2, 3, 7400)
    for rc in t["region_control"]:
        if rc[0] == 18 and rc[2] == -1:
            rc[2] = 7400
    t["region_control"].append([18, 7400, -1, 3, ab])
    wd = b.war(3, 5, 7480, b.claim(3, 5, 7480, (b.t_civ(3)[7],)))
    b.call("vassal_joined_war", 9, 5, 3, 7480, B8, wd, (0, b.tell("vassal_joined_war")))
    cq = b.add("civ_conquered", 7500, (("civilization", 5), ("conqueror", 3)), (), (wd,), region=16)
    b.close_all(5, 7500, cq)
    civ = b.t_civ(5)
    civ[8], civ[9] = 7500, cq
    b.free(9, 5, 7500, 2, (cq,), close=False)
    pass_settlement(b, 21, 3, 7500)
    for rc in t["region_control"]:
        if rc[0] == 16 and rc[2] == -1:
            rc[2] = 7500
    t["region_control"].append([16, 7500, -1, 3, cq])
    wd = b.war(3, 9, 7680, b.claim(3, 9, 7680, (b.t_civ(3)[7],)))
    p = b.end(wd, "peace", 7700, 3, 9)
    B9 = b.submit(9, 3, 7700, 0, p)
    b.tribute(9, 3, 7750, 25, 1, B9)


def era_25(b):
    """H25's era (the docstring); realms c2 (goblin, capital region 18), c3 (goblin, 15), c5 (human, 16), c9 (orc,
    capital 12 in region 2, settlements 9 and 10 in region 5)."""
    # 6005, 6010: a threat under a kind 20 claim laid five years before; the foothold surrender of c9's town 10
    cl = b.claim(3, 9, 6005, (b.t_civ(3)[7],))
    BA = b.submit(9, 3, 6010, 1, cl)
    b.add("settlements_ceded", 6010, (("from", 9), ("to", 3), ("settlement", 10)), (), (BA,), region=5)
    pass_settlement(b, 10, 3, 6010)
    # 6020: a threat under a kind 39 claim on c5's capital, laid the same year
    c39 = b.add("claim_settlements", 6020, (("claimant", 2), ("holder", 5), ("settlement", 21)), (),
                (b.t_civ(2)[7],), region=16)
    BB = b.submit(5, 2, 6020, 1, c39)
    # tributes of one soul and of two
    b.tribute(9, 3, 6060, 1, 1, BA)
    b.tribute(5, 2, 6070, 2, 1, BB)
    # 6080: c2 attacks c3; c5 marches for c2, c9 refuses c3 (motive 5: the bond's first century), with its forfeit
    wd = b.war(2, 3, 6080, b.claim(2, 3, 6080, (b.t_civ(2)[7],)))
    j = b.call("vassal_joined_war", 5, 2, 3, 6080, BB, wd, (1, b.tell("vassal_joined_war")))
    rf = b.call("vassal_refused", 9, 3, 2, 6080, BA, wd, (5, 1))
    b.tribute(9, 3, 6080, 3, 0, rf, forfeit=1)
    b.end(wd, "truce", 6090, 2, 3)
    # 6100: c2 releases c5 for its service
    b.free(5, 2, 6100, 5, (BB, j))
    # 6120: c3 attacks c5; c9 refuses again (motive 4: 110 years into the bond): its forfeit and the defiant town 9
    wd = b.war(3, 5, 6120, b.claim(3, 5, 6120, (b.t_civ(3)[7],)))
    rf2 = b.call("vassal_refused", 9, 3, 5, 6120, BA, wd, (4, 1))
    b.tribute(9, 3, 6120, 2, 0, rf2, forfeit=1)
    b.add("settlements_ceded", 6120, (("from", 9), ("to", 3), ("settlement", 9)), (), (rf2,), region=5)
    pass_settlement(b, 9, 3, 6120)
    p = b.end(wd, "peace", 6130, 3, 5)
    BC = b.submit(5, 3, 6130, 0, p)      # after a war: no cession or tribute (FA-01 3.1)
    # 6250: c3 attacks c2; its vassals c9 and c5 are excused (motive 2); 6260: c3 releases c5, having wars of its own
    wd = b.war(3, 2, 6250, b.claim(3, 2, 6250, (b.t_civ(3)[7],)))
    b.call("vassal_refused", 9, 3, 2, 6250, BA, wd, (2, 0))
    b.call("vassal_refused", 5, 3, 2, 6250, BC, wd, (2, 0))
    b.free(5, 3, 6260, 5, (BC, wd))
    b.end(wd, "truce", 6280, 2, 3)
    # 6300: c9 rises against c3, long defiant (motive 7: its last counted refusal e of 6120); lost in 6320
    _r, wd = b.rebel(9, 3, 6300, 7, BA, causes=(rf2,))
    b.end(wd, "peace", 6320, 3, 9)
    # 6500: c2 attacks c9; c3 does not come (no event); 6520: c9 rises, abandoned (motive 6), and wins in 6530
    wd_a = b.war(2, 9, 6500, b.claim(2, 9, 6500, (b.t_civ(2)[7],)))
    _r, wd = b.rebel(9, 3, 6520, 6, BA, causes=(wd_a,))
    p = b.end(wd, "peace", 6530, 9, 3)
    b.free(9, 3, 6530, 0, (p,))
    b.end(wd_a, "truce", 6540, 2, 9)
    # 6600: c9 bows to c2 under a kind 20 claim of the same year; 6660: it rises, bearing an old hatred (motive 3)
    BD = b.threat(9, 2, 6600)
    _r, wd = b.rebel(9, 2, 6660, 3, BD, causes=(HATRED_2_6,))
    tr = b.end(wd, "truce", 6670, 9, 2)
    b.free(9, 2, 6670, 1, (tr,))
    # 6800: c2 defeats c5, which becomes its vassal to the end
    wd = b.war(2, 5, 6800, b.claim(2, 5, 6800, (b.t_civ(2)[7],)))
    p = b.end(wd, "peace", 6810, 2, 5)
    BE = b.submit(5, 2, 6810, 0, p)
    b.tribute(5, 2, 6900, 40, 1, BE)


def build(era):
    with open(SRC, "rb") as f:
        d = tomllib.load(f)
    b, keyof = start(d)
    era(b)
    finish(d, b)
    return d, keyof


def write(d, path, title):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-01a 7.2 item 4: %s (format v16, schema 16). Generated by fa_01a_h25_fixture.py from H23 (h23-v14.toml)"
            % title,
            "# with the 0.35.0 catalogue (FA-01 kinds 121 to 128, FA-01a 3.3's templates) and a hand-written vassalage",
            "# era from 6000 to 7999 among c2, c3, c5 and c9.",
            "# Written by the test writer from the spec; format: README.md (-1 is NULL in every nullable column)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def fa_lines(w):
    out = []
    for level in ("full", "summary"):
        out.append("%s %s" % (level, fa.header()))
        out += ["%s %s" % (level, ln) for ln in fa.vassalage_block(w, level)]
        for c in sorted(w.civ):
            out += ["%s %s" % (level, ln) for ln in fa.civ_lines(w, c, level) if ln != "  vassals: 0"]
    out += ["full %s = %s" % kv for kv in fa.stats_of_tables(w)]
    return out


def report_lines(name):
    """p3_report_reference's v16 report of fixture `name`: the chronicle and milestone lines of the era's vassal
    kinds, kind 40, peace, war_won and truce (years >= 6000), at both levels."""
    import p3_report_reference as prr
    prr.use_version("0.35.0")
    w = prr.load_world(prr.fixture_db(name))
    out = []
    pat = re.compile(r"^ *(\d+)(?:-\d+)? e\d+(?:, e\d+)* (%s)\b" % "|".join(ERA_KINDS))
    for level in ("full", "summary"):
        for ln in prr.report(w, level).decode("latin-1").split("\n"):
            m = pat.match(ln)
            if m and int(m.group(1)) >= 6000:
                out.append("%s %s" % (level, ln))
    return out


def check(d, keyof, label):
    w = fa.Rows(h24.rows_of(d, keyof))
    t = dict(fa.starts(), _blight=(200, 1000))
    bad = fa.reader_problems(w) + fa.violations(w, t)
    for x in bad:
        print("PROBLEM %s: %s" % (label, x))
    return w, bad


def main(argv):
    fa.use_035()
    bad = []
    d24, k24 = build(era_24)
    write(d24, OUT_24, "H24 at v16")
    w24, b24 = check(d24, k24, "h24-v16")
    bad += b24
    out = fa_lines(w24)
    with open(EXP_24, "w", newline="\n") as f:
        f.write("# FA-01a 7.2 item 4: lines the v16 report of H24 (h24-v16.toml) must contain, `<level> <line>`; written\n"
                "# by worldgen/tests/reference/fa_01a_h25_fixture.py from fa_01_vassalage_reference.py on the fixture's\n"
                "# rows (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines)" % (OUT_24, len(d24["event"]), EXP_24, len(out)))
    d25, k25 = build(era_25)
    write(d25, OUT_25, "H25")
    w25, b25 = check(d25, k25, "h25-v16")
    bad += b25
    P = fa.pinned(w25)
    print("h25-v16 pinned P = %s (stories: %s)" % (P, [(r[1], r[3], fa.story(w25, r)) for r in w25.vassal_rows()
                                                        if r[5] >= 6000]))
    out = fa_lines(w25) + report_lines("h25-v16")
    out += ["pinned %s" % " ".join("e%d" % x for x in P)]
    with open(EXP_25, "w", newline="\n") as f:
        f.write("# FA-01a 7.2 item 4: lines the v16 report of H25 (h25-v16.toml) must contain, `<level> <line>`, and the\n"
                "# pinned events of 4.1 (`pinned e<id> ...`); written by worldgen/tests/reference/fa_01a_h25_fixture.py\n"
                "# from fa_01_vassalage_reference.py and p3_report_reference.py (v16) on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines); %d problems" % (OUT_25, len(d25["event"]), EXP_25, len(out),
                                                                    len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
