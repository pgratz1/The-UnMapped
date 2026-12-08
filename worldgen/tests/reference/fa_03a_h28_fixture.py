#!/usr/bin/env python3
"""Writes the FA-03a report fixtures (docs/specs/fa-03a-guild-followups.md r1, 7.2 item 10; format v19, schema 18):

  worldgen/tests/data/history-report/h28-v19.toml and h28-v19.expected.txt
  worldgen/tests/data/history-report/h27-v19.toml and h27-v19.expected.txt

  python3 -B worldgen/tests/reference/fa_03a_h28_fixture.py

Both are built on H26 (h26-v17.toml) with fa_03_h27_fixture.py's machinery at schema 18 and the 0.38.0 catalogue
(fa_03_guilds_reference.KINDS_038: 132 values occasion and band, 133 how 0-5, 134 role settlement; 3.3's templates;
134's salience 65).

h27-v19 is H27's guild era written at 0.38.0 (occasion 0 and the band of 1.1 on each 132; each 134 names its towns),
so that the FA-03 report cases can run on a v19 fixture (h27-v18 stays for the 0.37.0 references).

H28 is a guild era from 9850 to 9999 among H26's realms c2 (goblins, capital s2), c3 (goblins, s3, s9, s10), c5
(humans, s21) and c9 (orcs, s12), with the guild ids fa18 to fa23 of H27:
  - 9850 the Company fa18 (fit 8, founder of record) in s21 of c5, occasion 6 (trade: e1982, c5 its partner_b);
         the War band fa19 by the hero f247 (fit 1) in s12 of c9, occasion 1 (truce e1950 naming c9);
  - 9860 the Thieves fa20 by the claimant f250 (fit 3) in s3 of c3, occasion 6 (trade e1982, c3 its partner_a);
  - 9870 the College fa21 (fit 8) in s21 of c5, no occasion (cause: s21's founding); the Coven fa22 (fit 8) in s3 of
         c3, occasion 5 (cult_suppressed e1984); 9880 the Assassins fa23 (fit 8) in s12 of c9, occasion 7 (tyranny
         e1843): four classes (1, 5, 6, 7) and none, bands 3, 0, 0, 4, 6, 8 (bands 1, 2, 5 and 7 need a general or a
         record founding of company or war band besides: the template test covers them, reading R-T12);
  - 9900 spreads by the bonds of alliance: fa20 and fa22 to s2 of c2, fa19 to s3 of c3, fa22 to s12 of c9;
  - 9905 fa20 grows into s9 of c3; 9910 fa19 grows into s9 and s10 of c3;
  - 9920 c3 under a just ruler drives the Thieves out of s3 and s9 (a driving-out of two towns); the Thieves' house
         leaves s3 for its chapter in s2 (135 how 2);
  - 9930 c9, its ruler darkened (citing e1842), drives the War band out of s12; its house leaves s12 for s9 or s10
         (1.5: s3 holds the Coven's house), a town apart from the Thieves' s2 (two guilds moving to separate towns);
  - 9960 c2, its ruler darkened (citing e1212), drives the Coven out of s2 (a driving-out without a return);
  - 9990 the Thieves return to c3 (the named town most populous at 9990) and the War band to s12 of c9 (133 how 5;
         the fixture reads return_years 50, guilds-small's);
  - 9999 (E - 1) the end sweep: the Assassins in c2, c3 and c5 (one grouped line of three realms, 4.3), the Thieves
         in c5 and c9, the War band in c2; c2 is barred for the Coven.
Pins (4.2): six 132, three 134, two 133 how 5 and the War band's first 135 make twelve; the Thieves' 135 is left out
(the walk stops). No renegade guild (H26 holds both sides; the header's renegade part is checked on the reference's
self-test, reading R-T12).

The expected file holds `<level> <line>` (the header, the [guilds] block, the realm `guilds:` lines, the [stats] lines
of the guilds), `sentence <level> <text>` (the chronicle sentences of 132 to 135 by p3_report_reference's renderer with
3.3's templates; the how 4 lines of one guild and year grouped as 4.3 says), `pinned <event id>` (P_G, shown in the
summary) and `absent <level> <text>` (the line 4.1 drops: `renegade guilds`). Written by the test writer from the
spec; never from C++ output.
"""
import copy
import os
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import fa_01_h24_fixture as h24  # noqa: E402
import fa_02_h26_fixture as h26  # noqa: E402
import fa_03_guilds_reference as f3  # noqa: E402
import fa_03_h27_fixture as h27  # noqa: E402

DIR = h24.DIR
SRC = os.path.join(DIR, "h26-v17.toml")
E = 10000
RETURN_YEARS = {"h28-v19": 50, "h27-v19": 300}   # the fixtures' reading of return_years (guilds-small's; H27's)


def catalogue_038(d):
    """H26's catalogue (131 kinds) with the 0.38.0 kinds 132 to 135 (KINDS_038, TEMPLATES_038, SALIENCE_038)."""
    ks = d["kind"]
    assert len(ks) == 131, len(ks)
    for kid, key, region_use, stl_use, roles, values in f3.KINDS_038:
        ks.append(dict(key=key, caused=1, region_use=region_use, settlement_use=stl_use, salience=f3.SALIENCE_038[kid],
                       template=f3.TEMPLATES_038[kid],
                       roles=[[r[0], r[1], r[2], 0 if r[3] is None else r[3]] for r in roles],
                       values=[v[0] for v in values]))
    return {i + 1: k["key"] for i, k in enumerate(ks)}


class Era38(h27.Era):
    """H27's era writer at 0.38.0: 132 gains occasion and band, 134 names its towns, 133 may return (how 5)."""

    occasion = {}   # guild -> (o, occasion event) for the next found()

    def found(self, g, s, name, house_name, founder, fit, c, u, y, cause, founder_name=None, occ=(0, 0)):
        side = f3.SIDE_CODE[f3.GUILDS_038[s - 1]["side"]]
        o, oe = occ
        if fit == 8:
            causes = (oe,) if o else (cause,)
            founder = self.next_fig
            self.next_fig += 1
        else:
            causes = tuple(sorted({cause, oe} - {0}))
        site = self.next_site
        e = self.b.add("guild_founded", y, (("guild", g), ("founder", founder), ("civilization", c), ("settlement", u),
                                            ("site", site)),
                       (fit, 0, s, f3.telling_founded(g), o, f3.band_of(fit, s, side)), causes,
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

    def opened(self, g, c, u, y, how, cause, frm=0, link=0, link_event=0):
        parts = (("guild", g), ("civilization", c), ("settlement", u)) + ((("from", frm),) if how == 1 else ())
        causes = (cause,) + ((link_event,) if link_event else ())
        e = self.b.add("chapter_opened", y, parts, (how, link, f3.telling_chapter(g, u)), causes,
                       region=self.stl[u][4], settlement=u)
        self.rel(g, u, y, e)
        return e

    def driven(self, g, c, y, motive, towns, causes):
        ts = sorted(towns)
        e = self.b.add("guild_driven_out", y, (("civilization", c), ("guild", g)) + tuple(("settlement", u) for u in ts),
                       (motive, len(ts), f3.telling_driven(g, c)), causes)
        for u in ts:
            self.close(g, u, y, e)
        return e

    def pop_at(self, u, y):
        p = 0
        for r in sorted((r for r in self.t["settlement_census"] if r[0] == u), key=lambda r: r[1]):
            if r[1] <= y:
                p = r[5]
        return p


def ruler_event(x, c):
    """The came_to_rule of c's reigning ruler (FA-03 7 motive 0's cause, reading F-T32), else 0."""
    t = x.t
    ruler = next((f for f in t["figure"] if f[3] == 1 and f[6] == c and f[10] == -1), None)
    if ruler is None:
        return 0
    rk = next(e["kind"] for e in x.d["event"] if e["id"] == ruler[9])
    return ruler[9] if rk == "came_to_rule" else 0


def era28(x):
    al23, al39 = x.rel_event(2, 3, "alliance"), x.rel_event(3, 9, "alliance")
    f247_deed = x.fig[247][9]
    f250_deed = x.fig[250][9]
    e18 = x.found(18, 1, "The Sworn Swords of the Blue Pennon", "The Mustering Yard of the Blue Pennon", 0, 8, 5, 21,
                  9850, x.stl[21][7], "Aldred", occ=(6, 1982))
    e19 = x.found(19, 3, "The Reavers of the Iron Jaw", "The Iron Jaw Stockade", 247, 1, 9, 12, 9850, f247_deed,
                  occ=(1, 1950))
    e20 = x.found(20, 5, "The Fellowship of the Lifted Latch", "The Lifted Latch Tavern", 250, 3, 3, 3, 9860, f250_deed,
                  occ=(6, 1982))
    x.found(21, 2, "The Collegium of the Starry Veil", "The Reading Hall of the Starry Veil", 0, 8, 5, 21, 9870,
            x.stl[21][7], "Berenice")
    e22 = x.found(22, 4, "The Covenant of the Drowned Bell", "The Drowned Bell Crypt", 0, 8, 3, 3, 9870, x.stl[3][7],
                  "Snagrot", occ=(5, 1984))
    e23 = x.found(23, 6, "The Hand of the Velvet Noose", "The Velvet Noose Garden", 0, 8, 9, 12, 9880, x.stl[12][7],
                  "Ughash", occ=(7, 1843))
    s20 = x.opened(20, 2, 2, 9900, 1, e20, frm=3, link=1, link_event=al23)
    s19 = x.opened(19, 3, 3, 9900, 1, e19, frm=9, link=1, link_event=al39)
    s22c2 = x.opened(22, 2, 2, 9900, 1, e22, frm=3, link=1, link_event=al23)
    x.opened(22, 9, 12, 9900, 1, e22, frm=3, link=1, link_event=al39)
    x.opened(20, 3, 9, 9905, 0, e20)
    x.opened(19, 3, 9, 9910, 0, s19)
    x.opened(19, 3, 10, 9910, 0, s19)
    # 9920: the Thieves driven out of c3 (s3, s9) under a just ruler; their house to s2
    d20 = x.driven(20, 3, 9920, 0, (3, 9), (e20,) + ((ruler_event(x, 3),) if ruler_event(x, 3) else ()))
    x.moved(20, 2, 3, 2, 9920, 2, d20, "The Counting Room of the Lifted Latch")
    # 9930: the War band driven out of c9 (s12), a darkened ruler (e1842); its house to the more populous of s9, s10
    d19 = x.driven(19, 9, 9930, 1, (12,), (e19, 1842))
    dest = min((9, 10), key=lambda u: (-x.pop_at(u, 9930), u))
    x.moved(19, 3, 12, dest, 9930, 2, d19, "The Fighting Ring of the Iron Jaw")
    # 9960: the Coven driven out of c2 (s2), a darkened ruler (e1212); no return
    x.driven(22, 2, 9960, 1, (2,), (s22c2, 1212))
    # 9990: the returns (how 5, one cause: the 134)
    t20 = min((3, 9), key=lambda u: (-x.pop_at(u, 9990), u))
    x.opened(20, 3, t20, 9990, 5, d20)
    x.opened(19, 9, 12, 9990, 5, d19)
    # 9999: the end sweep, guilds ascending, realms ascending
    for g, c, u in ((19, 2, 2), (20, 5, 21), (20, 9, 12), (23, 2, 2), (23, 3, 3), (23, 5, 21)):
        fe = next(f[8] for f in x.t["faction"] if f[0] == g)
        x.opened(g, c, u, 9999, 4, fe)
    del e18, e23, s20


def era27(x):
    """H27's era at 0.38.0: occasion 0 everywhere, each 134 naming its towns."""
    h27.era(x)


def build(which):
    with open(SRC, "rb") as f:
        d = tomllib.load(f)
    keyof = catalogue_038(d)
    t = d["tables"]
    for f in t["faction"]:
        f.append(0)
    x = Era38(d)
    (era28 if which == "h28" else era27)(x)
    t["guild_kind"] = [[g["order"], g["key"], g["title"], g["noun"], f3.SIDE_CODE[g["side"]], g["hidden"],
                        g["min_kind"], g["work"]] for g in f3.GUILDS_038]
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    t["site"].sort(key=lambda r: r[0])
    t["figure"].sort(key=lambda r: r[0])
    return d, keyof


def write(d, path, which):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-03a 7.2 item 10: %s (format v19, schema 18). Generated by fa_03a_h28_fixture.py from H26 (h26-v17.toml)"
            % which.upper(),
            "# at schema 18 (faction.subkind, table guild_kind) with the 0.38.0 catalogue (132 values occasion and band,",
            "# 133 how 0-5, 134 role settlement, 3.3's templates) and a hand-written guild era from 9850 to 9999.",
            "# Written by the test writer from the spec; format: README.md (-1 is NULL in every nullable column)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def sentences(d, name):
    """The era's sentences of kinds 132 to 135 (prr's renderer, 3.3's templates): 133 how 4 of one guild and year
    grouped into one line (4.3); other 133 grouped as FA-03 11.2 (h27's rule); (level, text)."""
    import p3_engine_reference as pe
    import p3_report_reference as prr
    prr.use_version("0.35.0")
    d = copy.deepcopy(d)   # the renderer's fixture writer is schema 18's since FA-03's integration: rows as they are
    prr.write_fixture.__globals__["load_fixture"] = lambda n: d if n == name else h26.prr_load(n)
    w = prr.load_world(prr.fixture_db(name))
    listed = [e for e in w.t["event"] if e[1] >= 9850 and w.kind_key[e[3]] in f3.KEY.values()]
    out = []
    done = set()

    def gk(x):
        links = []
        text = pe.render(w.view, x[0], links)
        rid = prr.role_ids(w, x[0], "settlement")[0]
        for st, ln, typ, i_ in links:
            if typ == f3.SETTLEMENT and i_ == rid:
                return (x[1], text[:st] + "\x00" + text[st + ln:], text[st:st + ln])
        return None
    for e in listed:
        if e[0] in done:
            continue
        key = w.kind_key[e[3]]
        text = w.sentence(e[0]).split(": ", 1)[-1]
        if key == "chapter_opened" and " had a house by the end of the age in " in text:
            g = prr.role_ids(w, e[0], "guild")[0]
            grp = [x for x in listed if w.kind_key[x[3]] == "chapter_opened" and x[1] == e[1] and
                   prr.role_ids(w, x[0], "guild")[0] == g and
                   " had a house by the end of the age in " in w.sentence(x[0])]
            if len(grp) >= 2:
                items = [w.sentence(x[0]).split(": ", 1)[-1].split(" had a house by the end of the age in ", 1)[1]
                         .rstrip(".") for x in grp]
                guild = text.split(" had a house by the end of the age in ", 1)[0]
                out.append("%s had houses by the end of the age in %s." % (guild, prr.join_and(items)))
                done |= {x[0] for x in grp}
                continue
        if key == "chapter_opened":   # FA-03 11.2's grouping of the other 133 (h27's rule): consecutive, equal but
            i = listed.index(e)        # for the settlement
            k0 = gk(e)
            j = i + 1
            while k0 is not None and j < len(listed) and listed[j][3] == e[3] and listed[j][0] not in done:
                kj = gk(listed[j])
                if kj is None or kj[:2] != k0[:2] or " by the end of the age in " in w.sentence(listed[j][0]):
                    break
                j += 1
            if j - i >= 2:
                out.append(k0[1].replace("\x00", prr.join_and([gk(x)[2] for x in listed[i:j]])))
                done |= {x[0] for x in listed[i:j]}
                continue
        out.append(text)
        done.add(e[0])
    return out


def expected(d, keyof, name):
    res = h27.rows_of(d, keyof)
    w = f3.Rows(res)
    t = dict(f3.shipped(), return_years=RETURN_YEARS[name], occasion_years=1000)
    bad = f3.reader_problems(w)
    vio = [v for v in f3.violations(w, t) if not v.startswith(("1: fa", "3: e", "4.2:", "5.5:", "4: e", "5.2", "7: e",
                                                                 "6.3", "6.6", "6.8"))]
    out = []
    for level in ("full", "summary"):
        out.append("%s %s" % (level, f3.HEADER))
        out += ["%s %s" % (level, ln) for ln in f3.guilds_block(w, level)]
        for c in sorted(w.civ):
            ln = f3.realm_guilds_line(w, c)
            if ln is not None:
                out.append("%s %s" % (level, ln))
        out.append("absent %s renegade guilds" % level)
    out += ["full %s = %s" % kv for kv in f3.stats_of_tables(w)]
    if name == "h28-v19":
        out += ["pinned %d" % e for e in f3.summary_pins(w)]
    try:
        out += ["sentence full %s" % s for s in sentences(d, name)]
    except Exception as ex:  # noqa: BLE001
        print("sentences not rendered: %r" % ex)
        bad.append("sentences")
    return out, bad + vio, w


def main(_argv):
    import p3_report_reference as prr
    h26.prr_load = prr.load_fixture
    f3.use_038()
    total = 0
    for which in ("h27", "h28"):
        name = "%s-v19" % which
        d, keyof = build(which)
        path = os.path.join(DIR, name + ".toml")
        write(d, path, which)
        with open(path, "rb") as f:
            assert tomllib.load(f) == d
        out, bad, w = expected(d, keyof, name)
        for b in bad:
            print("PROBLEM %s: %s" % (name, b))
        total += len(bad)
        exp = os.path.join(DIR, name + ".expected.txt")
        with open(exp, "w", newline="\n") as f:
            f.write("# FA-03a 7.2 item 10: lines the v19 report of %s (%s.toml) must contain, `<level> <line>`;\n"
                    "# `sentence <level> <text>`: a chronicle line contains it; `pinned <id>`: an event the summary shows\n"
                    "# (4.2); `absent <level> <text>`: no line holds it. Written by\n"
                    "# worldgen/tests/reference/fa_03a_h28_fixture.py from fa_03_guilds_reference.py (use_038) and\n"
                    "# p3_report_reference.py's renderer on the fixture (never C++ output).\n" % (name.upper(), name))
            f.write("\n".join(out) + "\n")
        print("wrote %s (%d events) and %s (%d lines); %d problems; pins %s" % (
            path, len(d["event"]), exp, len(out), len(bad), f3.summary_pins(w)))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
