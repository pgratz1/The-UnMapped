#!/usr/bin/env python3
"""Writes worldgen/tests/data/history-report/h24-v15.toml (FA-01 20.2 item 13, format v15, schema 16) and its expected
lines h24-v15.expected.txt.

  python3 -B worldgen/tests/reference/fa_01_h24_fixture.py

H24 is built from H23 (h23-v14.toml, P5-11b) by this script: H23's world to year 5999 unchanged but for the 0.34.0
catalogue (kinds 121 to 128 appended with the templates of 14.2; value `rule` on kind 43 and `strength` on kind 92,
with the values of H23's events of those kinds; templates 62 and 117 of section 10), then a hand-written vassalage
era of 2,000 more years (span 8000) among H23's four standing realms (c2, c3, c5, c9): bonds of every ending but
"with the vassal's end" (which needs a fifth realm; reported), rebellions won, ended by a truce and lost, a forfeit
and a defiant town, an excused and a counted refusal, a defence and an attack call, a protection, a tribute of two
periods, an absorption and an overlord's fall, more than eight bonds for the summary's selection, and a bond
standing at the end.

The expected file holds, one per line, `<level> <line>`: lines the v15 report must contain, from this reference's
fa_01_vassalage_reference.py on the fixture's rows (never C++ output): the header, the [vassalage] block, the realm
lines of 16.1 and the [stats] lines of 16.1 (full).
"""
import json
import os
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import fa_01_vassalage_reference as fa  # noqa: E402

DIR = os.path.join(fa.REPO, "worldgen", "tests", "data", "history-report")
SRC = os.path.join(DIR, "h23-v14.toml")
OUT = os.path.join(DIR, "h24-v15.toml")
EXPECTED = os.path.join(DIR, "h24-v15.expected.txt")
END = 7999
PHASE = 14
CAP_REGION = {2: 18, 3: 15, 5: 16, 9: 2}
CAPITAL = {2: 2, 3: 3, 5: 21, 9: 12}
RULE_OF_CAUSE = {"civ_conquered": 1, "sacked": 3, "battle": 4, "battle_at_pass": 4, "allied_battle": 4,
                 "battle_led": 4, "plague_outbreak": 5, "became_city": 6, "settlement_overrun": 7, "hold_lost": 8}


class Builder:
    def __init__(self, d):
        self.d = d
        self.t = d["tables"]
        self.ev = d["event"]
        self.kinds = {k["key"]: k for k in d["kind"]}
        self.count = {}

    def add(self, key, year, parts, values=(), causes=(), region=0, settlement=0):
        e = dict(id=len(self.ev) + 1, year=year, kind=key, phase=PHASE)
        if region:
            e["region"] = region
        if settlement:
            e["settlement"] = settlement
        e["parts"] = [list(p) for p in parts]
        if values:
            e["values"] = list(values)
        if causes:
            e["causes"] = sorted(set(causes))
        self.ev.append(e)
        return e["id"]

    def tell(self, key):
        n = self.count.get(key, 0)
        self.count[key] = n + 1
        return fa.telling(n)

    def open_rel(self, a, b, kind, y, e, sym=True):
        if sym and a > b:
            a, b = b, a
        self.t["relation"].append([3, a, 3, b, kind, y, -1, e, 0])

    def close_rel(self, a, b, kind, y, e):
        # war and vassal rows are directed (attacker, defender) and (vassal, overlord), as the generator writes them
        lo, hi = (min(a, b), max(a, b)) if kind not in ("vassal", "war") else (a, b)
        for r in self.t["relation"]:
            if (r[1], r[3], r[4]) == (lo, hi, kind) and r[6] == -1:
                r[6], r[8] = y, e

    def close_all(self, c, y, e):
        for r in self.t["relation"]:
            if c in (r[1], r[3]) and r[0] == 3 and r[2] == 3 and r[6] == -1:
                r[6], r[8] = y, e

    def claim(self, a, b, y, causes):
        return self.add("claim", y, (("claimant", a), ("holder", b)), (), causes, region=CAP_REGION[b])

    def war(self, a, b, y, cl):
        wd = self.add("war_declared", y, (("attacker", a), ("defender", b)), (), (cl,), region=CAP_REGION[b])
        self.close_rel(a, b, "peace", y, wd)
        self.open_rel(a, b, "war", y, wd, sym=False)
        return wd

    def end(self, wd, key, y, a, b):
        """key peace or war_won (winner a, loser b) or truce (parties a, b)."""
        start = next(e["year"] for e in self.ev if e["id"] == wd)
        parts = (("parties", min(a, b)), ("parties", max(a, b))) if key == "truce" else (("winner", a), ("loser", b))
        e = self.add(key, y, parts, (y - start,), (wd,))
        wev = next(x for x in self.ev if x["id"] == wd)
        att = next(p[1] for p in wev["parts"] if p[0] == "attacker")
        dfd = next(p[1] for p in wev["parts"] if p[0] == "defender")
        self.close_rel(att, dfd, "war", y, e)
        self.open_rel(a, b, "peace", y, e)
        return e

    def submit(self, v, o, y, how, cause):
        e = self.add("vassal_submitted", y, (("vassal", v), ("overlord", o)), (how, self.tell("vassal_submitted")),
                     (cause,), region=CAP_REGION[v])
        self.open_rel(v, o, "vassal", y, e, sym=False)
        return e

    def threat(self, v, o, y):
        cl = self.claim(o, v, y, (self.t_civ(o)[7],))
        return self.submit(v, o, y, 1, cl)

    def t_civ(self, c):
        return next(r for r in self.t["civilization"] if r[0] == c)

    def free(self, v, o, y, how, causes, close=True):
        e = self.add("vassal_freed", y, (("vassal", v), ("overlord", o)), (how, self.tell("vassal_freed")), causes)
        if close:
            self.close_rel(v, o, "vassal", y, e)
        return e

    def tribute(self, v, o, y, people, periods, cause, forfeit=0):
        t = self.tell("vassal_tribute")
        return self.add("vassal_tribute", y, (("payer", v), ("payee", o)), (people, periods, forfeit,
                                                                            0 if forfeit else t), (cause,))

    def call(self, key, v, o, enemy, y, bond, wd, values):
        return self.add(key, y, (("vassal", v), ("overlord", o), ("enemy", enemy)), values, (bond, wd))

    def rebel(self, v, o, y, motive, bond, causes=()):
        r = self.add("vassal_rebelled", y, (("rebel", v), ("overlord", o)), (motive, self.tell("vassal_rebelled")),
                     (bond,) + tuple(causes), region=CAP_REGION[v])
        cl = self.claim(v, o, y, (r,))
        return r, self.war(v, o, y, cl)

    def rebellion_bond(self, v, o, y, outcome):
        b = self.threat(v, o, y)
        _r, wd = self.rebel(v, o, y + 5, 0, b)
        if outcome == "truce":
            e = self.end(wd, "truce", y + 15, v, o)
            self.free(v, o, y + 15, 1, (e,))
        else:
            e = self.end(wd, "peace", y + 15, v, o)
            self.free(v, o, y + 15, 0, (e,))


def catalogue(d):
    ks = d["kind"]
    assert len(ks) == 120
    ks[42]["values"] = ks[42]["values"] + ["rule"]
    ks[91]["values"] = ks[91]["values"] + ["strength"]
    ks[61]["template"] = fa.TEMPLATE_62 + ks[61]["template"].split("drove them out of {settlement}, ", 1)[1]
    ks[116]["template"] = fa.TEMPLATE_117
    for kid, key, ru, su, roles, values in fa.KINDS:
        ks.append(dict(key=key, caused=1, region_use=ru, settlement_use=su, salience=fa.SALIENCE[kid],
                       template=fa.TEMPLATES[kid], roles=[[r[0], r[1], r[2], r[3]] for r in roles],
                       values=[v[0] for v in values]))
    keyof = {i + 1: k["key"] for i, k in enumerate(ks)}
    byid = {e["id"]: e for e in d["event"]}
    for e in d["event"]:
        if e["kind"] == "region_renamed":
            ck = byid[e["causes"][0]]["kind"] if e.get("causes") else ""
            e["values"] = list(e.get("values", [])) + [RULE_OF_CAUSE.get(ck, 1)]
        if e["kind"] == "blight":
            e["values"] = list(e["values"]) + [fa.strength(e["values"][0], 200, 1000)]
        if e["kind"] == "figure_died" and e["values"][0] != 2 and any(
                byid[c]["kind"] in fa.DEED_KINDS_V13 for c in e.get("causes", [])):
            # 10 F3: a death by age cites the realm's founding in place of a deed of its life
            civ = next(p[1] for p in e["parts"] if p[0] == "civilization")
            found = next(r[7] for r in d["tables"]["civilization"] if r[0] == civ)
            e["causes"] = sorted({found if byid[c]["kind"] in fa.DEED_KINDS_V13 else c for c in e["causes"]})
    return keyof


def era(b):
    t = b.t
    B1 = b.threat(2, 3, 6010)
    B2 = b.threat(5, 9, 6020)
    b.tribute(2, 3, 6060, 40, 1, B1)
    b.tribute(5, 9, 6070, 20, 1, B2)
    wd = b.war(9, 3, 6080, b.claim(9, 3, 6080, (b.t_civ(9)[7],)))
    b.call("vassal_joined_war", 5, 9, 3, 6080, B2, wd, (1, b.tell("vassal_joined_war")))
    tr6090 = b.end(wd, "truce", 6090, 3, 9)
    b.free(2, 3, 6100, 5, (B1,))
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
    rf = b.call("vassal_refused", 9, 3, 5, 6340, B4, wd1, (4, 1))
    b.tribute(9, 3, 6340, 9, 0, rf, forfeit=1)
    b.end(wd1, "peace", 6350, 3, 5)
    wd2 = b.war(3, 2, 6360, b.claim(3, 2, 6360, (b.t_civ(3)[7],)))
    rf = b.call("vassal_refused", 9, 3, 2, 6360, B4, wd2, (3, 1))
    b.tribute(9, 3, 6360, 9, 0, rf, forfeit=1)
    b.add("settlements_ceded", 6360, (("from", 9), ("to", 3), ("settlement", 9)), (), (rf,), region=5)
    for s in t["settlement"]:
        if s[0] == 9:
            s[8] = 3
    b.census.append((9, 6360, 3))
    b.end(wd2, "truce", 6370, 2, 3)
    _r, wd = b.rebel(9, 3, 6400, 0, B4)
    tr = b.end(wd, "truce", 6420, 9, 3)
    b.free(9, 3, 6420, 1, (tr,))
    b.rebellion_bond(5, 2, 6450, "won")
    B5 = b.threat(2, 9, 6500)
    b.tribute(2, 9, 6550, 30, 1, B5)
    B6 = b.threat(9, 3, 6600)
    b.free(2, 9, 6600, 3, (B6,))
    _r, wd = b.rebel(9, 3, 6650, 3, B6)
    b.end(wd, "peace", 6660, 3, 9)      # lost: the bond stays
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
    for s in t["settlement"]:
        if s[0] == 2:
            s[8] = 3
    b.census.append((2, 7400, 3))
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
    for s in t["settlement"]:
        if s[0] == 21:
            s[8] = 3
    b.census.append((21, 7500, 3))
    for rc in t["region_control"]:
        if rc[0] == 16 and rc[2] == -1:
            rc[2] = 7500
    t["region_control"].append([16, 7500, -1, 3, cq])
    wd = b.war(3, 9, 7680, b.claim(3, 9, 7680, (b.t_civ(3)[7],)))
    p = b.end(wd, "peace", 7700, 3, 9)
    B9 = b.submit(9, 3, 7700, 0, p)     # 3.1: after a war (the cost replaced: no cession or tribute)
    b.tribute(9, 3, 7750, 25, 1, B9)


def build():
    with open(SRC, "rb") as f:
        d = tomllib.load(f)
    d["meta"]["history_span"] = END + 1
    keyof = catalogue(d)
    t = d["tables"]
    t["age"][-1][3] = END
    t["phase"][-1][4] = END
    b = Builder(d)
    b.census = []
    era(b)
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
    return d, keyof


def q(v):
    if isinstance(v, str):
        return json.dumps(v, ensure_ascii=True)
    if isinstance(v, list):
        return "[" + ", ".join(q(x) for x in v) + "]"
    return str(v)


def dump(d):
    o = ["# FA-01 20.2 item 13: H24 (format v15, schema 16). Generated by fa_01_h24_fixture.py from H23 (h23-v14.toml)",
         "# with the 0.34.0 catalogue (kinds 121 to 128, values rule on 43 and strength on 92, templates 62 and 117 of",
         "# FA-01 10) and a hand-written vassalage era from 6000 to 7999 among c2, c3, c5 and c9.",
         "# Written by the test writer from the spec; format: README.md (-1 is NULL in every nullable column).",
         "[meta]"]
    o += ["%s = %s" % (k, q(v)) for k, v in d["meta"].items()]
    o += ["", "[tables]"]
    for name, rows in d["tables"].items():
        o.append("%s = [" % name)
        o += ["    %s," % q(r) for r in rows]
        o.append("]")
    for k in d["kind"]:
        o += ["", "[[kind]]"] + ["%s = %s" % (f, q(k[f])) for f in ("key", "caused", "region_use", "settlement_use",
                                                                   "salience", "template", "roles", "values")]
    for e in d["event"]:
        o += ["", "[[event]]"] + ["%s = %s" % (f, q(v)) for f, v in e.items()]
    return "\n".join(o) + "\n"


def rows_of(d, keyof):
    kid = {v: k for k, v in keyof.items()}
    res = dict(event_kind=[(i, k) for i, k in keyof.items()], event_kind_role=[], event_kind_value=[], event=[],
               event_participant=[], event_value=[], event_cause=[], _end=END)
    roles = {}
    for i, k in enumerate(d["kind"], 1):
        for s, r in enumerate(k["roles"], 1):
            res["event_kind_role"].append((i, s, r[0], r[1], r[2], r[3]))
            roles[(i, r[0])] = (s, r[1])
        for s, v in enumerate(k["values"], 1):
            res["event_kind_value"].append((i, s, v))
    for e in d["event"]:
        k = kid[e["kind"]]
        res["event"].append((e["id"], e["year"], e.get("end", e["year"]), k, e["phase"], e.get("region", 0),
                             e.get("settlement", 0), 0))
        for s, (role, x) in enumerate(e.get("parts", []), 1):
            res["event_participant"].append((e["id"], s, roles[(k, role)][0], roles[(k, role)][1], x))
        for s, v in enumerate(e.get("values", []), 1):
            res["event_value"].append((e["id"], s, v))
        for c in e.get("causes", []):
            res["event_cause"].append((e["id"], c))
    nul = lambda r, i: [None if (j == i and x == -1) else x for j, x in enumerate(r)]   # noqa: E731
    res["civilization"] = [tuple(nul(r, 8)) for r in d["tables"]["civilization"]]
    res["settlement"] = [tuple(nul(r, 12)) for r in d["tables"]["settlement"]]
    res["relation"] = [tuple(nul(r, 6)) for r in d["tables"]["relation"]]
    res["region_control"] = [tuple(nul(r, 2)) for r in d["tables"]["region_control"]]
    return res


def main(argv):
    d, keyof = build()
    with open(OUT, "w", newline="\n") as f:
        f.write(dump(d))
    w = fa.Rows(rows_of(d, keyof))
    bad = fa.reader_problems(w) + fa.violations(w, dict(fa.starts(), _blight=(200, 1000)))
    for x in bad:
        print("PROBLEM %s" % x)
    out = []
    for level in ("full", "summary"):
        out.append("%s %s" % (level, fa.HEADER))
        out += ["%s %s" % (level, ln) for ln in fa.vassalage_block(w, level)]
        for c in sorted(w.civ):
            out += ["%s %s" % (level, ln) for ln in fa.civ_lines(w, c, level) if ln != "  vassals: 0"]
    out += ["full %s = %s" % kv for kv in fa.stats_of_tables(w)]
    with open(EXPECTED, "w", newline="\n") as f:
        f.write("# FA-01 20.2 item 13: lines the v15 report of H24 (h24-v15.toml) must contain, `<level> <line>`; written\n"
                "# by worldgen/tests/reference/fa_01_h24_fixture.py from fa_01_vassalage_reference.py on the fixture's\n"
                "# rows (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines); %d problems" % (OUT, len(d["event"]), EXPECTED, len(out), len(bad)))
    print("not shown: a bond ended with the vassal's end (needs a fifth realm), a foothold surrender (kind 40 citing a "
          "121), a bloc let-go (how 6 is written by hand), a protection call not joined (no event)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
