#!/usr/bin/env python3
"""Writes the FA-02 report fixture H26 (docs/specs/fa-02-faiths.md r2, 17.2 item 12; format v17, schema 17):

  worldgen/tests/data/history-report/h26-v17.toml and h26-v17.expected.txt

  python3 -B worldgen/tests/reference/fa_02_h26_fixture.py

H26 is H25 (h25-v16.toml) with the 0.36.0 catalogue (kinds 129 to 131 of 11.1, 106's template and the acts' cause
words of 11.2) and a hand-written faith era from 8000 to 9999 among H25's standing realms c2 (goblins, capital s2),
c3 (goblins, s3, s9, s10), c5 (humans, s21, c2's vassal since 6810, e1955) and c9 (orcs, s12):
  - 8000: alliances c2-c3 and c3-c9; 8010: the Teeth of Ytwie (fa15) spread from c3 into c2 and c9 (a grouped line),
    fa9 from c3 into c2; 8020: a following of the good Keeper of Oaths (fa17) is founded in c5 at a new temple;
  - 8025: fa17 into c2 along the bonds of fealty (a vassal link, citing the 121), 8030: into c3 (alliance);
    8030: c2 takes fa9 as its faith, 8060: c9 takes fa15;
  - 8040: c3 puts fa17 down and its faithful go under in s3 and s9 (a grouped going-under line, temple-less towns by
    population); 8100: c3 uncovers them in s9: a new refuge in region 5 (refuge 1);
  - 8100: c9 bows to c2 (a threat); 8150 and 8160: fa9 into c9 and c5 along the bonds of fealty; 8170: c5 takes its
    overlord's faith fa9 (faiths_adopted_overlord);
  - 8300: c9 turns from fa15 to fa9, as its overlord had (overlord 1), with a new temple at its capital s12;
    8400: c3 turns from fa1 to fa11 (overlord 0; its capital keeps its temple), 8700: back to fa1 (`then` twice);
  - 8800: c2 puts fa17 down (in s2), 8900 it uncovers them: they scatter (refuge 0);
  - 9500: trade c3-c5; 9600: fa17 into c3 again (the roads of trade; past cult_return_years): s3's hidden row closes
    with that spread (7.1 rule 2, reading F-T15); 9700: c3 puts fa17 down again, going under in s3 and s9;
    9800: c3 uncovers them in s9: they join the refuge of 8100 (refuge 2).
At E: religions fa9 (c2, c5, c9) and fa1 (c3), cults (fa3, fa11, fa12, fa15 in c3; fa17 in c5), hidden cults at
sanctums (fa4, fa6, fa7, fa10, fa13), ended followings; 17 followings (more than 6 at summary); fa17 hidden in s3.

The expected file holds, one per line, `<level> <line>` (lines the v17 report must contain) from the reference on the
fixture's rows: the header, the [faiths] block, each realm's `faith:` line and the [stats] lines (full); and
`sentence <level> <text>` for the chronicle sentences of the era's kinds 106, 129, 130 and 131 rendered by
p3_report_reference's renderer with 11.2's templates (`<level> <text>` is a substring of a chronicle line), grouped as
13.1 item 6 groups them (full level). Written by the test writer from the spec; never from C++ output.
"""
import os
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import fa_01_h24_fixture as h24  # noqa: E402
import fa_02_faiths_reference as f2  # noqa: E402

DIR = h24.DIR
SRC = os.path.join(DIR, "h25-v16.toml")
OUT = os.path.join(DIR, "h26-v17.toml")
EXP = os.path.join(DIR, "h26-v17.expected.txt")
END = 9999
BOND_5_2 = 1955       # H25: c5 under c2 since 6810
CAP = {2: 2, 3: 3, 5: 21, 9: 12}
REGION = {2: 18, 3: 15, 9: 5, 10: 5, 12: 2, 21: 16}
NULLABLE = {"civilization": (8,), "settlement": (12,), "relation": (6,), "region_control": (2,), "faction": (9,),
            "site": (11,), "artifact_holding": (3,), "figure": (10,), "monster": (), "race": (10,)}


def catalogue(d):
    """H25's catalogue (0.35.0) with 11.1's kinds and 11.2's templates and cause words."""
    ks = d["kind"]
    assert len(ks) == 128
    for k in ks:
        if k["key"] == "cult_spread":
            k["template"] = f2.TEMPLATES[106]
        if k["key"] in ("divine_bless", "divine_curse", "divine_champion", "divine_monster", "divine_mark"):
            k["template"] = f2._add_cause_word(f2._add_cause_word(k["template"], "sacked", f2.ACT_CAUSE_WORD), "sacked",
                                               f2.ACT_CAUSE_WORD_131)
        if k["key"] == "artifact_made":
            k["template"] = f2._add_cause_word(k["template"], "war_declared", f2.MADE_CAUSE_WORD)
    for kid, key, roles, values in f2.KINDS:
        ks.append(dict(key=key, caused=1, region_use=1, settlement_use=1, salience=f2.SALIENCE[kid],
                       template=f2.TEMPLATES[kid], roles=[[r[0], r[1], r[2], r[3]] for r in roles],
                       values=[v[0] for v in values]))
    return {i + 1: k["key"] for i, k in enumerate(ks)}


class Era:
    def __init__(self, d):
        self.d = d
        self.b = h24.Builder(d)
        self.t = d["tables"]
        self.cin = {(r[1], r[3]): r[7] for r in self.t["relation"] if r[4] == "cult_in" and r[6] == -1}
        self.faith = {r[3]: (r[1], r[7]) for r in self.t["relation"] if r[4] == "faith_of" and r[6] == -1}
        self.hidden = {}

    def god(self, k):
        return next(f[4] for f in self.t["faction"] if f[0] == k)

    def rel(self, a_type, a, b_type, b, kind, y, e):
        self.t["relation"].append([a_type, a, b_type, b, kind, y, -1, e, 0])

    def close(self, a, b, kind, y, e):
        for r in self.t["relation"]:
            if (r[1], r[3], r[4]) == (a, b, kind) and r[6] == -1:
                r[6], r[8] = y, e
                return
        raise AssertionError((a, b, kind))

    def alliance(self, a, b, y):
        e = self.b.add("alliance_formed", y, (("ally_a", a), ("ally_b", b)), (3, 150, 2), (self.b.t_civ(a)[7],))   # basis 3 friendship (integration part 2: basis 1 needs a foe)
        self.rel(3, a, 3, b, "alliance", y, e)
        return e

    def trade(self, a, b, y):
        e = self.b.add("trade_opened", y, (("partner_a", a), ("partner_b", b)), (), (self.b.t_civ(a)[7],))
        self.rel(3, a, 3, b, "trade", y, e)
        return e

    def spread(self, k, frm, to, y, link):
        found = next(f[8] for f in self.t["faction"] if f[0] == k)
        e = self.b.add("cult_spread", y, (("faction", k), ("god", self.god(k)), ("civilization", to), ("from", frm)),
                       (), (found, link), region=REGION[CAP[to]])
        self.rel(7, k, 3, to, "cult_in", y, e)
        self.cin[(k, to)] = e
        return e

    def adopt(self, k, c, y):
        e = self.b.add("cult_adopted", y, (("faction", k), ("god", self.god(k)), ("civilization", c)), (),
                       (self.cin[(k, c)],), region=REGION[CAP[c]], settlement=CAP[c])
        self.rel(7, k, 3, c, "faith_of", y, e)
        self.faith[c] = (k, e)
        return e

    def change(self, c, k, y, overlord_bond=0, site=0, site_name=""):
        F, fe = self.faith[c]
        parts = (("civilization", c), ("faction", k), ("god", self.god(k)), ("former", F), ("former_god", self.god(F)))
        if site:
            parts += (("site", site),)
        causes = (self.cin[(k, c)], fe) + ((overlord_bond,) if overlord_bond else ())
        e = self.b.add("faith_changed", y, parts, (1 if overlord_bond else 0, f2.telling_changed(c, k)), causes,
                       region=REGION[CAP[c]], settlement=CAP[c])
        self.close(F, c, "faith_of", y, e)
        self.rel(7, k, 3, c, "faith_of", y, e)
        self.faith[c] = (k, e)
        if site:
            st = next(s for s in self.t["settlement"] if s[0] == CAP[c])
            self.t["site"].append([site, site_name, 6, REGION[CAP[c]], st[2], st[3], CAP[c], c, 0, y, e, -1, 0, 0])
        return e

    def suppress(self, k, c, y, towns):
        e = self.b.add("cult_suppressed", y, (("faction", k), ("god", self.god(k)), ("civilization", c)), (0,),
                       (self.cin[(k, c)],), region=REGION[CAP[c]])
        self.close(k, c, "cult_in", y, e)
        del self.cin[(k, c)]
        for u in towns:
            e2 = self.b.add("cult_hidden", y, (("faction", k), ("god", self.god(k)), ("civilization", c),
                                               ("settlement", u)), (f2.telling_hidden(k, u),), (e,), region=REGION[u],
                            settlement=u)
            self.rel(7, k, 4, u, "hidden_in", y, e2)
            self.hidden[(k, u)] = e2
        return e

    def uncover(self, k, c, u, y, refuge, site=0, site_name="", cell=(0, 0)):
        e0 = self.hidden.pop((k, u))
        parts = (("faction", k), ("god", self.god(k)), ("civilization", c), ("settlement", u))
        if site:
            parts += (("site", site),)
        e = self.b.add("cult_uncovered", y, parts, (f2.telling_uncovered(u, c), refuge), (e0,), region=REGION[u],
                       settlement=u)
        self.close(k, u, "hidden_in", y, e)
        if refuge == 1:
            self.t["site"].append([site, site_name, 7, REGION[u], cell[0], cell[1], 0, c, 0, y, e, -1, 0, 0])
        return e


def era(x):
    b = x.b
    al23 = x.alliance(2, 3, 8000)
    al39 = x.alliance(3, 9, 8000)
    x.spread(15, 3, 2, 8010, al23)
    x.spread(15, 3, 9, 8010, al39)
    x.spread(9, 3, 2, 8010, al23)
    # fa17: a following of the good Keeper of Oaths (g12) founded in c5 by f253 at a new temple si81 in s21
    st = next(s for s in x.t["settlement"] if s[0] == 21)
    ef = b.add("cult_founded", 8020, (("faction", 17), ("god", 12), ("civilization", 5), ("founder", 253),
                                      ("site", 81)), (17 % 3,), (BOND_5_2,), region=16, settlement=21)
    x.t["faction"].append([17, "The Sworn of Elvoll", 1, 5, 12, 253, 81, 8020, ef, -1, 0, 0, 1])
    x.t["site"].append([81, "The Oath-Hall of Elvoll", 6, 16, st[2], st[3], 21, 5, 0, 8020, ef, -1, 0, 0])
    x.rel(7, 17, 3, 5, "cult_in", 8020, ef)
    x.cin[(17, 5)] = ef
    x.spread(17, 5, 2, 8025, BOND_5_2)
    x.spread(17, 2, 3, 8030, al23)
    x.adopt(9, 2, 8030)
    x.suppress(17, 3, 8040, (3, 9))
    x.adopt(15, 9, 8060)
    x.uncover(17, 3, 9, 8100, 1, 82, "The Secret Pit of Elvoll", (112, 60))
    bond92 = b.threat(9, 2, 8100)
    x.spread(9, 2, 9, 8150, bond92)
    x.spread(9, 2, 5, 8160, BOND_5_2)
    x.adopt(9, 5, 8170)
    x.change(9, 9, 8300, overlord_bond=bond92, site=83, site_name="The Bone-House of Gnugnank II")
    x.change(3, 11, 8400)
    x.change(3, 1, 8700)
    x.suppress(17, 2, 8800, (2,))
    x.uncover(17, 2, 2, 8900, 0)
    tr = x.trade(3, 5, 9500)
    e = x.spread(17, 5, 3, 9600, tr)
    # 7.1 rule 2: s3's hidden row closes with the spread into its owner (next step: 9601; reading F-T15)
    for r in x.t["relation"]:
        if r[4] == "hidden_in" and (r[1], r[3]) == (17, 3) and r[6] == -1:
            r[6], r[8] = 9601, e
    x.hidden.pop((17, 3))
    x.suppress(17, 3, 9700, (3, 9))
    x.uncover(17, 3, 9, 9800, 2, 82)


def build():
    with open(SRC, "rb") as f:
        d = tomllib.load(f)
    d["meta"]["history_span"] = END + 1
    keyof = catalogue(d)
    t = d["tables"]
    t["age"][-1][3] = END
    t["phase"][-1][4] = END
    x = Era(d)
    era(x)
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    t["site"].sort(key=lambda r: r[0])
    return d, keyof


def write(d, path):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-02 17.2 item 12: H26 (format v17, schema 17). Generated by fa_02_h26_fixture.py from H25 (h25-v16.toml)",
            "# with the 0.36.0 catalogue (kinds 129 to 131 of 11.1, 106's template and the acts' cause words of 11.2)",
            "# and a hand-written faith era from 8000 to 9999 among c2, c3, c5 and c9.",
            "# Written by the test writer from the spec; format: README.md (-1 is NULL in every nullable column)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def rows_of(d, keyof):
    res = h24.rows_of(d, keyof)
    res["_end"] = END
    for name, rows in d["tables"].items():
        if name in ("civilization", "settlement", "relation", "region_control"):
            continue
        nul = NULLABLE.get(name, ())
        res[name] = [tuple(None if (i in nul and v == -1) else v for i, v in enumerate(r)) for r in rows]
    return res


def sentences(d):
    """The era's chronicle sentences of kinds 106, 129, 130, 131 by p3_report_reference's renderer, grouped as 13.1
    item 6 (the full level)."""
    import p3_report_reference as prr
    import p3_engine_reference as pe
    prr.use_version("0.35.0")
    prr.write_fixture.__globals__["load_fixture"] = lambda name: d if name == "h26-v17" else prr_load(name)
    w = prr.load_world(prr.fixture_db("h26-v17"))
    listed = [e for e in w.t["event"] if e[1] >= 8000 and w.kind_key[e[3]] in
              ("cult_spread", "cult_hidden", "faith_changed", "cult_uncovered")]
    out = []
    i = 0
    while i < len(listed):
        e = listed[i]
        key = w.kind_key[e[3]]
        role = {"cult_spread": (3, "civilization"), "cult_hidden": (4, "settlement")}.get(key)   # 13.1 item 6
        j = i + 1
        if role is not None:
            def gk(x):
                links = []
                text = pe.render(w.view, x[0], links)
                rid = prr.role_ids(w, x[0], role[1])[0]
                for st, ln, typ, i_ in links:
                    if typ == role[0] and i_ == rid:
                        return (x[1], text[:st] + "\x00" + text[st + ln:], text[st:st + ln])
                return None
            k0 = gk(e)
            while k0 is not None and j < len(listed) and listed[j][3] == e[3]:
                kj = gk(listed[j])
                if kj is None or kj[:2] != k0[:2]:
                    break
                j += 1
        if j - i >= 2:
            names = [gk(x)[2] for x in listed[i:j]]
            out.append("%d %s %s/%d: %s" % (e[1], ", ".join("e%d" % x[0] for x in listed[i:j]), key, e[7],
                                            k0[1].replace("\x00", prr.join_and(names))))
        else:
            out.append(w.sentence(e[0]))
        i = j
    return out


prr_load = None


def main(argv):
    global prr_load
    import p3_report_reference as prr
    prr_load = prr.load_fixture
    d, keyof = build()
    write(d, OUT)
    with open(OUT, "rb") as f:
        assert tomllib.load(f) == d   # what was written reads back
    res = rows_of(d, keyof)
    w = f2.Rows(res)
    t = dict(f2.shipped(), cult_return_years=1500, spread_step_max=2)
    bad = f2.reader_problems(w) + f2.violations(w, t)
    for x in bad:
        print("PROBLEM h26: %s" % x)
    out = []
    for level in ("full", "summary"):
        out.append("%s %s" % (level, f2.HEADER))
        out += ["%s %s" % (level, ln) for ln in f2.faiths_block(w, level)]
        for c in sorted(w.civ):
            ln = f2.faith_line(w, c)
            if ln is not None:
                out.append("%s %s" % (level, ln))
    out += ["full %s = %d" % kv for kv in f2.stats_of_tables(w)]
    out.append("full rulers_corrupted_by_faith = %d" % f2.rulers_corrupted_by_faith(w))
    for s in f2.refuges(w):
        out.append("sitetail %s" % f2.site_tail(w, s))
    try:
        out += ["sentence full %s" % s for s in sentences(d)]
    except Exception as ex:  # noqa: BLE001
        print("sentences not rendered: %r" % ex)
        bad.append("sentences")
    with open(EXP, "w", newline="\n") as f:
        f.write("# FA-02 17.2 item 12: lines the v17 report of H26 (h26-v17.toml) must contain, `<level> <line>`;\n"
                "# `sitetail <text>`: a [sites] line contains it (the kind phrase, L-F2); `sentence <level> <text>`: a chronicle line contains\n"
                "# it. Written by worldgen/tests/reference/fa_02_h26_fixture.py from fa_02_faiths_reference.py and\n"
                "# p3_report_reference.py's renderer on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines); %d problems" % (OUT, len(d["event"]), EXP, len(out), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
