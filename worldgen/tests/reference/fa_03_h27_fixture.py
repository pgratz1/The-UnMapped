#!/usr/bin/env python3
"""Writes the FA-03 report fixture H27 (docs/specs/fa-03-guilds.md r1, 18.2 item 14; format v18, schema 18):

  worldgen/tests/data/history-report/h27-v18.toml and h27-v18.expected.txt

  python3 -B worldgen/tests/reference/fa_03_h27_fixture.py

H27 is H26 (h26-v17.toml) at schema 18 (every faction row gains `subkind`, 0 for H26's cults; the table guild_kind
echoes 10.2's six definitions) with the 0.37.0 catalogue (kinds 132 to 135 of 11.1 and 11.2's templates) and a
hand-written guild era from 9850 to 9999 among H26's standing realms c2 (goblins, capital s2), c3 (goblins, s3, s9,
s10), c5 (humans, s21) and c9 (orcs, s12). H26's last event is of 9800, so the era starts after it:
  - 9850: the Company (fa18) by a founder of record (f255, fit 8) in s21 of c5; the War band (fa19) by the living hero
    f247 (fit 1) in s12 of c9;
  - 9860: the Thieves (fa20) by the claimant in exile f250 (fit 3) in s3 of c3 (its host's capital);
  - 9870: the College (fa21) by a founder of record (f256) in s21; the Coven (fa22) by a founder of record (f257) in
    s3; 9880: the Assassins (fa23) by a founder of record (f258) in s12;
  - 9900: fa20 into c2 along the bonds of alliance (c3-c2, how 1, link 1); fa19 into c3 (alliance c9-c3);
  - 9910: fa19 opens further houses in s9 and s10 of c3 (a grouped line; reading F-T13);
  - 9920: c3, under a just ruler, drives the Thieves out (motive 0, chapters 1, |R| = {c2, c3}); the Thieves' house
    leaves s3 for its chapter in s2 (135 how 2, opened 0);
  - 9999 (E - 1): the end sweep (how 4) at every capital lacking a guild of its side, c3 skipped for the barred
    Thieves.
At E: six guilds, fits 1, 3 and 8 (fits 0, 2 and 5 need a general, a caster with a tower or a forsworn hero living
after 9800, which H26 lacks: they are checked on generated worlds, notes F-T14), no renegade (H26 has both sides: the
renegade line is checked on a generated `renegade` world, F-T14), one driven-out guild and one moved house.

The expected file holds, one per line, `<level> <line>` (lines the v18 report must contain) from
fa_03_guilds_reference.py on the fixture's rows: the header and the [guilds] block (both levels), each realm's
`guilds:` line, the [stats] lines (full); `sitehead <text>` (a [sites] line starts with it) for each guild house; and
`sentence <level> <text>` for the chronicle sentences of the era's kinds 132 to 135 rendered by p3_report_reference's
renderer with 11.2's templates (grouped as 11.2 groups 133 at full). Written by the test writer from the spec; never
from C++ output.
"""
import os
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import fa_01_h24_fixture as h24  # noqa: E402
import fa_02_h26_fixture as h26  # noqa: E402
import fa_03_guilds_reference as f3  # noqa: E402

DIR = h24.DIR
SRC = os.path.join(DIR, "h26-v17.toml")
OUT = os.path.join(DIR, "h27-v18.toml")
EXP = os.path.join(DIR, "h27-v18.expected.txt")
E = 10000


def catalogue(d):
    """H26's catalogue (0.36.0, 131 kinds) with 11.1's kinds 132 to 135 and 11.2's templates."""
    ks = d["kind"]
    assert len(ks) == 131, len(ks)
    for kid, key, region_use, stl_use, roles, values in f3.KINDS:
        ks.append(dict(key=key, caused=1, region_use=region_use, settlement_use=stl_use, salience=f3.SALIENCE[kid],
                       template=f3.TEMPLATES[kid], roles=[[r[0], r[1], r[2], r[3]] for r in roles],
                       values=[v[0] for v in values]))
    return {i + 1: k["key"] for i, k in enumerate(ks)}


class Era:
    def __init__(self, d):
        self.d = d
        self.b = h24.Builder(d)
        self.t = d["tables"]
        self.stl = {s[0]: s for s in self.t["settlement"]}
        self.fig = {f[0]: f for f in self.t["figure"]}
        self.house = {}      # guild -> (site, event)
        self.next_site = max(s[0] for s in self.t["site"]) + 1
        self.next_fig = max(f[0] for f in self.t["figure"]) + 1

    def rel_event(self, a, b, kind):
        return next(r[7] for r in self.t["relation"] if r[4] == kind and {r[1], r[3]} == {a, b} and r[6] == -1)

    def add_site(self, name, u, c, y, e):
        s = self.next_site
        self.next_site += 1
        st = self.stl[u]
        self.t["site"].append([s, name, f3.HOUSE_KIND, st[4], st[2], st[3], u, c, 0, y, e, -1, 0, 0])
        return s

    def found(self, g, s, name, house_name, founder, fit, c, u, y, cause, founder_name=None):
        if fit == 8:
            founder = self.next_fig
            self.next_fig += 1
        site = self.next_site
        e = self.b.add("guild_founded", y, (("guild", g), ("founder", founder), ("civilization", c), ("settlement", u),
                                            ("site", site)), (fit, 0, s, f3.telling_founded(g)), (cause,),
                       region=self.stl[u][4], settlement=u)
        if fit == 8:
            race, culture = next((x[2], x[3]) for x in self.t["civilization"] if x[0] == c)
            self.t["figure"].append([founder, founder_name, "", f3.FOUNDER_ROLE, race, culture, c, y - 40, y, e, -1, 0,
                                     0, 0, 1, 0, 0, 0, 0])
        self.add_site(house_name, u, c, y, e)
        self.t["faction"].append([g, name, f3.GUILD_KIND, c, 0, founder, site, y, e, -1, 0, 0, 1, s])
        self.rel(g, u, y, e)
        self.house[g] = (site, e)
        return e

    def rel(self, g, u, y, e):
        self.t["relation"].append([f3.FACTION, g, f3.SETTLEMENT, u, "chapter", y, -1, e, 0])

    def close(self, g, u, y, e):
        for r in self.t["relation"]:
            if (r[1], r[3], r[4]) == (g, u, "chapter") and r[6] == -1:
                r[6], r[8] = y, e
                return
        raise AssertionError((g, u))

    def opened(self, g, c, u, y, how, cause, frm=0, link=0, link_event=0):
        parts = (("guild", g), ("civilization", c), ("settlement", u)) + ((("from", frm),) if how == 1 else ())
        causes = (cause,) + ((link_event,) if link_event else ())
        e = self.b.add("chapter_opened", y, parts, (how, link, f3.telling_chapter(g, u)), causes,
                       region=self.stl[u][4], settlement=u)
        self.rel(g, u, y, e)
        return e

    def driven(self, g, c, y, motive, towns, causes):
        e = self.b.add("guild_driven_out", y, (("civilization", c), ("guild", g)),
                       (motive, len(towns), f3.telling_driven(g, c)), causes)
        for u in sorted(towns):
            self.close(g, u, y, e)
        return e

    def moved(self, g, c, frm, u, y, how, cause, name):
        old, _e0 = self.house[g]
        h = self.next_site
        e = self.b.add("guild_house_moved", y, (("guild", g), ("civilization", c), ("settlement", u), ("site", h),
                                                ("former", old), ("from_settlement", frm)),
                       (how, 0, f3.telling_moved(g, h)), (cause,), region=self.stl[u][4], settlement=u)
        for s in self.t["site"]:
            if s[0] == old:
                s[11], s[12], s[13] = y, e, f3.ABANDONED
        self.add_site(name, u, c, y, e)
        self.house[g] = (h, e)
        return e


def era(x):
    t = x.t
    al23, al39 = x.rel_event(2, 3, "alliance"), x.rel_event(3, 9, "alliance")
    f247_deed = x.fig[247][9]   # hero_rose: its only event among 3.2's kinds
    f250_deed = x.fig[250][9]
    e18 = x.found(18, 1, "The Company of the Grey Shield", "The Hall of the Grey Shield", 0, 8, 5, 21, 9850,
                  x.stl[21][7], "Aldred")
    e19 = x.found(19, 3, "The Iron Tusk Band", "The Iron Tusk Pit", 247, 1, 9, 12, 9850, f247_deed)
    e20 = x.found(20, 5, "The Velvet Glove", "The Velvet Glove Cellar", 250, 3, 3, 3, 9860, f250_deed)
    x.found(21, 2, "The College of the Open Eye", "The House of the Open Eye", 0, 8, 5, 21, 9870, x.stl[21][7],
            "Berenice")
    x.found(22, 4, "The Coven of the Grey Rot", "The Grey Rot Hollow", 0, 8, 3, 3, 9870, x.stl[3][7], "Snagrot")
    e23 = x.found(23, 6, "The Black Lily", "The Black Lily Hall", 0, 8, 9, 12, 9880, x.stl[12][7], "Ughash")
    s20 = x.opened(20, 2, 2, 9900, 1, e20, frm=3, link=1, link_event=al23)
    s19 = x.opened(19, 3, 3, 9900, 1, e19, frm=9, link=1, link_event=al39)
    x.opened(19, 3, 9, 9910, 0, s19)
    x.opened(19, 3, 10, 9910, 0, s19)
    ruler = next(f for f in t["figure"] if f[3] == 1 and f[6] == 3 and f[10] == -1)
    rk = next(e["kind"] for e in x.d["event"] if e["id"] == ruler[9])
    d20 = x.driven(20, 3, 9920, 0, (3,), (e20,) + ((ruler[9],) if rk == "came_to_rule" else ()))
    x.moved(20, 2, 3, 2, 9920, 2, d20, "The Back Room of the Velvet Glove")
    # 9999: the end sweep at every capital lacking a guild of its side (all four realms are of the dark side or, for
    # c5, the bright; thieves and assassins everywhere; c3 barred from the thieves)
    for g, c, u in ((20, 5, 21), (23, 5, 21), (19, 2, 2), (22, 2, 2), (23, 2, 2), (23, 3, 3), (22, 9, 12),
                    (20, 9, 12)):
        fe = next(f[8] for f in t["faction"] if f[0] == g)
        x.opened(g, c, u, 9999, 4, fe)
    del e18, e23


def build():
    with open(SRC, "rb") as f:
        d = tomllib.load(f)
    keyof = catalogue(d)
    t = d["tables"]
    for f in t["faction"]:
        f.append(0)   # 12.1: subkind 0 for a cult
    x = Era(d)
    era(x)
    t["guild_kind"] = [[g["order"], g["key"], g["title"], g["noun"], f3.SIDE_CODE[g["side"]], g["hidden"],
                        g["min_kind"], g["work"]] for g in f3.GUILDS]
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    t["site"].sort(key=lambda r: r[0])
    t["figure"].sort(key=lambda r: r[0])
    return d, keyof


def write(d, path):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-03 18.2 item 14: H27 (format v18, schema 18). Generated by fa_03_h27_fixture.py from H26 (h26-v17.toml)",
            "# at schema 18 (faction.subkind, table guild_kind) with the 0.37.0 catalogue (kinds 132 to 135 of 11.1 and",
            "# 11.2's templates) and a hand-written guild era from 9850 to 9999 among c2, c3, c5 and c9.",
            "# Written by the test writer from the spec; format: README.md (-1 is NULL in every nullable column)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def rows_of(d, keyof):
    res = h26.rows_of(d, keyof)
    res["_end"] = E
    res["guild_kind"] = [tuple(r) for r in d["tables"]["guild_kind"]]
    res["meta"] = {"seed": str(d["meta"]["seed"]), "history_end_year": str(E)}
    return res


def sentences(d):
    """The era's chronicle sentences of kinds 132 to 135 by p3_report_reference's renderer, 133 grouped at full
    (11.2: consecutive 133 of one year whose sentences are equal with the settlement's text replaced)."""
    import p3_engine_reference as pe
    import p3_report_reference as prr
    prr.use_version("0.35.0")
    import copy
    d = copy.deepcopy(d)   # the renderer's fixture writer is schema 17's: drop subkind and guild_kind (names only)
    d["tables"]["faction"] = [f[:13] for f in d["tables"]["faction"]]
    del d["tables"]["guild_kind"]
    prr.write_fixture.__globals__["load_fixture"] = lambda name: d if name == "h27-v18" else h26.prr_load(name)
    w = prr.load_world(prr.fixture_db("h27-v18"))
    listed = [e for e in w.t["event"] if e[1] >= 9850 and w.kind_key[e[3]] in f3.KEY.values()]
    out = []
    i = 0
    while i < len(listed):
        e = listed[i]
        key = w.kind_key[e[3]]
        j = i + 1
        k0 = None

        def gk(x):
            links = []
            text = pe.render(w.view, x[0], links)
            rid = prr.role_ids(w, x[0], "settlement")[0]
            for st, ln, typ, i_ in links:
                if typ == f3.SETTLEMENT and i_ == rid:
                    return (x[1], text[:st] + "\x00" + text[st + ln:], text[st:st + ln])
            return None
        if key == "chapter_opened":
            k0 = gk(e)
            while k0 is not None and j < len(listed) and listed[j][3] == e[3]:
                kj = gk(listed[j])
                if kj is None or kj[:2] != k0[:2]:
                    break
                j += 1
        if j - i >= 2:
            names = [gk(x)[2] for x in listed[i:j]]
            out.append(k0[1].replace("\x00", prr.join_and(names)))
        else:
            out.append(w.sentence(e[0]).split(": ", 1)[-1])
        i = j
    return out


def main(_argv):
    import p3_report_reference as prr
    h26.prr_load = prr.load_fixture
    d, keyof = build()
    write(d, OUT)
    with open(OUT, "rb") as f:
        assert tomllib.load(f) == d   # what was written reads back
    res = rows_of(d, keyof)
    w = f3.Rows(res)
    t = dict(f3.shipped(), return_years=300)
    bad = f3.reader_problems(w)
    # 15 on the fixture: the era is hand-written, so only the invariants the era is built to hold are required
    vio = [v for v in f3.violations(w, t) if not v.startswith(("1: fa", "3: e", "4.2:", "5.5:", "4: e", "5.2", "7: e"))]
    for x in bad + vio:
        print("PROBLEM h27: %s" % x)
    out = []
    for level in ("full", "summary"):
        out.append("%s %s" % (level, f3.HEADER))
        out += ["%s %s" % (level, ln) for ln in f3.guilds_block(w, level)]
        for c in sorted(w.civ):
            ln = f3.realm_guilds_line(w, c)
            if ln is not None:
                out.append("%s %s" % (level, ln))
    out += ["full %s = %s" % kv for kv in f3.stats_of_tables(w)]
    for sid, s in sorted(w.site.items()):
        if s[2] == f3.HOUSE_KIND:
            out.append("sitehead %s" % f3.house_site_head(w, sid))
    try:
        out += ["sentence full %s" % s for s in sentences(d)]
    except Exception as ex:  # noqa: BLE001
        print("sentences not rendered: %r" % ex)
        bad.append("sentences")
    with open(EXP, "w", newline="\n") as f:
        f.write("# FA-03 18.2 item 14: lines the v18 report of H27 (h27-v18.toml) must contain, `<level> <line>`;\n"
                "# `sitehead <text>`: a [sites] line starts with it; `sentence <level> <text>`: a chronicle line contains\n"
                "# it. Written by worldgen/tests/reference/fa_03_h27_fixture.py from fa_03_guilds_reference.py and\n"
                "# p3_report_reference.py's renderer on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines); %d problems" % (OUT, len(d["event"]), EXP, len(out),
                                                                   len(bad) + len(vio)))
    return 1 if bad or vio else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
