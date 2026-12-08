#!/usr/bin/env python3
"""Writes the FA-04 report fixture H29 (docs/specs/fa-04-knightly-orders.md r2, 19.2 item 13; format v20, schema 19):

  worldgen/tests/data/history-report/h29-v20.toml and h29-v20.expected.txt

  python3 -B worldgen/tests/reference/fa_04_h29_fixture.py

H29 is H28 (built by fa_03a_h28_fixture.py at schema 18 with the 0.38.0 catalogue) with the 0.39.0 catalogue (kinds
136 to 141 of 12.1, the templates of the reference: 12.2 with reading R-T4's fallback for 136, 138 and 139) and a
hand-written order era. H28's events reach 9999 (E - 1), so every order event is of 9999 (reading R-T13): the rows are
what the readers and the report read; the era is not a replayable history (an order founded for a realm that has
ended, a seat lost whose town did not change hands). Among H28's standing realms c2 (goblins, s2, ruler f249), c3
(goblins, s3, s9, s10, ruler f252), c5 (humans, s21, ruler f253) and c9 (orcs, s12, ruler f254, hero f247), and the
ended realms c6, c7 and c8, with the faction ids after H28's guilds (fa18 to fa23):
  - fa24 border, the record founding (record 1) by the ruler f252 for c3, seat s3, sworn to c3, foe c5 (cause: the
    battle e1483's war end is not in the log, so the cause is c3's founding event);
  - fa25 pass by the hero f247 (fit 1) for c9, a wild seat in region 2, sworn to its seat;
  - fa26 holy by the ruler f253 for c5, sworn to the god g9 (c5's faith fa9), seat s21;
  - fa27 horror by the ruler f249 for c2, sworn to the lair si8, seat s2;
  - fa28 relic by the ruler f254 for c9, sworn to the artifact ar1, seat s12;
  - fa29 border for c6 (ended 5684) by its last ruler f174, fa30 border for c7 by f235, fa31 relic for c8 (artifact
    ar2) by f189, each with a wild seat;
  - 137: fa24 beside c3 at the battle e1483 (won, at its seat's region 15) and e1714 (lost, region 6, war 1709);
  - 138: fa24 loses s3 to the enemy (how 1, taker c2) and rebuilds at s9 (outcome 0); fa27 loses s2 to ruin (how 0)
    with no free town left and is disbanded (outcome 1);
  - 139: c6 fell: fa29 into exile with c3 (outcome 1, a new seat in s10; c3 then has two border orders, the exile case
    of reading R-T7); c7 fell: fa30 keeps watch (outcome 0); c8 fell: fa31 disbanded (outcome 2);
  - 141: fa26 opens a chapter in s2 of c2 (c2's faith fa9; causes the faith's event e1965 and the 136);
  - r2, the hunt charge: fa32 hunt for c6 by its champion f96 (fit 2), citing H28's slaying e801 (f96 of c6 slew the
    monster m22), sworn to c6, a wild seat; c6 fell: fa32 keeps watch (outcome 0), so c6's realm line lists two orders
    sworn to it (14.1 item 3: charges 1 and 6).
No 140 (no living hero or champion besides f247 in H28's realms: the template is checked on generated worlds and the
template test) and no ruler recorded by the deed (every live realm of H28 has a recorded ruler): reading R-T13.
Pins (12.2): the four 139, the 136 of fa25 (fit 1) and the 136 of fa32 (fit 2): six, the cap (the 138 of fa27 with
outcome 1 is no longer pinned).

The expected file holds `<level> <line>` (the header, the [orders] block, the realm `orders:` lines, the [stats] lines
of the orders), `sitehead <text>` for each seat, `sentence <level> <text>` (the chronicle sentences of 136 to 141 by
p3_report_reference's renderer), `pinned <event id>` (P_O) and `absent <level> <text>`. Written by the test writer from
the spec; never from C++ output.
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
import fa_03a_h28_fixture as h28  # noqa: E402
import fa_04_orders_reference as f4  # noqa: E402

DIR = h24.DIR
NAME = "h29-v20"
Y = 9999


def catalogue_039(d):
    ks = d["kind"]
    assert len(ks) == 135, len(ks)
    for kid, key, region_use, stl_use, roles, values in f4.KINDS:
        ks.append(dict(key=key, caused=1, region_use=region_use, settlement_use=stl_use, salience=f4.SALIENCE[kid],
                       template=f4.TEMPLATES[kid], roles=[[r[0], r[1], r[2], r[3]] for r in roles],
                       values=[v[0] for v in values]))
    return {i + 1: k["key"] for i, k in enumerate(ks)}


class Era:
    def __init__(self, d):
        self.d = d
        self.b = h24.Builder(d)
        self.t = d["tables"]
        self.stl = {s[0]: s for s in self.t["settlement"]}
        self.civ = {c[0]: c for c in self.t["civilization"]}
        self.next_site = max(s[0] for s in self.t["site"]) + 1
        self.next_fac = max(f[0] for f in self.t["faction"]) + 1
        self.seat = {}
        self.rows = {}

    def site(self, name, region, x, y, u, c, e):
        s = self.next_site
        self.next_site += 1
        self.t["site"].append([s, name, f4.SEAT_KIND, region, x, y, u, c, 0, Y, e, -1, 0, 0])
        return s

    def end_site(self, s, e, ending):
        for r in self.t["site"]:
            if r[0] == s:
                r[11], r[12], r[13] = Y, e, ending

    def rel(self, o, bt, b, kind, e):
        self.t["relation"].append([f4.FACTION, o, bt, b, kind, Y, -1, e, 0])

    def close(self, o, kind, e, b=None):
        for r in self.t["relation"]:
            if r[0] == f4.FACTION and r[1] == o and r[4] == kind and r[6] == -1 and (b is None or r[3] == b):
                r[6], r[8] = Y, e

    def town(self, u):
        s = self.stl[u]
        return s[4], s[2], s[3]

    def found(self, ch, fit, f, c, name, sname, cause, u=0, wild=None, god=0, charge=0, art=0, foe=0, record=0,
              monster=0):
        o = self.next_fac
        self.next_fac += 1
        h = self.next_site
        region, x, y = self.town(u) if u else wild
        ps = [("order", o), ("founder", f), ("civilization", c), ("site", h)]
        if god:
            ps.append(("god", god))
        if charge:
            ps.append(("guarded", charge))
        if art:
            ps.append(("artifact", art))
        if foe:
            ps.append(("foe", foe))
        if monster:
            ps.append(("monster", monster))
        e = self.b.add("order_founded", Y, ps, (ch, fit, record, f4.telling_founded(o)), (cause,), region=region,
                       settlement=u)
        self.site(sname, region, x, y, u, c, e)
        self.t["faction"].append([o, name, f4.ORDER_KIND, c, god, f, h, Y, e, -1, 0, 0, 1, ch])
        target = {1: (f4.CIV, c), 2: (f4.SITE, h), 3: (f4.GOD, god), 4: (f4.SITE, charge), 5: (f4.ARTIFACT, art),
                  6: (f4.CIV, c)}[ch]
        self.rel(o, target[0], target[1], "sworn", e)
        self.rel(o, f4.CIV, c, "serves", e)
        self.seat[o] = h
        return o, e

    def state(self, o, status, e=0, ending=0):
        for r in self.t["faction"]:
            if r[0] == o:
                r[12] = status
                if status == f4.DISBANDED:
                    r[9], r[10], r[11] = Y, e, ending

    def fought(self, o, c, enemy, b, won, at_seat):
        region = next(e for e in self.d["event"] if e["id"] == b)["region"]
        return self.b.add("order_fought", Y, (("order", o), ("civilization", c), ("enemy", enemy)),
                          (won, at_seat, f4.telling_pair(o, b)), (b,), region=region)

    def seat_lost(self, o, c, how, cause, taker=0, new_u=0, new_name=""):
        old = self.seat[o]
        so = next(s for s in self.t["site"] if s[0] == old)
        ps = [("order", o), ("civilization", c), ("former", old)]
        h = self.next_site if new_u else 0
        if new_u:
            ps.append(("site", h))
        if taker:
            ps.append(("taker", taker))
        e = self.b.add("order_seat_lost", Y, ps, (how, 0 if new_u else 1, f4.telling_seat_lost(o, old)), (cause,),
                       region=so[3], settlement=so[6])
        self.end_site(old, e, f4.SITE_TAKEN)
        if new_u:
            region, x, y = self.town(new_u)
            self.site(new_name, region, x, y, new_u, c, e)
            self.seat[o] = h
        else:
            self.close(o, "serves", e)
            self.close(o, "sworn", e)
            self.state(o, f4.DISBANDED, e, f4.ENDING_DISBANDED)
        return e

    def bereft(self, o, s, outcome, host=0, new_u=0, new_name=""):
        old = self.seat[o]
        so = next(r for r in self.t["site"] if r[0] == old)
        x = self.civ[s][9]
        ps = [("order", o), ("civilization", s), ("former", old)]
        h = self.next_site if outcome == 1 else 0
        if outcome == 1:
            ps += [("host", host), ("site", h)]
        e = self.b.add("order_bereft", Y, ps, (outcome, f4.telling_bereft(o, s)), (x,), region=so[3], settlement=so[6])
        self.close(o, "serves", e, s)
        if outcome == 0:
            self.state(o, f4.WATCH)
        elif outcome == 1:
            self.end_site(old, e, f4.SITE_ABANDONED)
            region, xx, yy = self.town(new_u)
            self.site(new_name, region, xx, yy, new_u, host, e)
            self.rel(o, f4.CIV, host, "serves", e)
            self.seat[o] = h
            self.state(o, f4.EXILE)
        else:
            self.end_site(old, e, f4.SITE_ABANDONED)
            self.close(o, "sworn", e)
            self.state(o, f4.DISBANDED, e, f4.ENDING_DISBANDED)
        return e

    def chapter(self, o, c, u, god, causes):
        e = self.b.add("order_chapter", Y, (("order", o), ("civilization", c), ("settlement", u), ("god", god)),
                       (f4.telling_pair(o, c),), causes, region=self.stl[u][4], settlement=u)
        self.rel(o, f4.SETTLEMENT, u, "chapter", e)
        return e


def era(x):
    civ_ev = {c[0]: c[7] for c in x.t["civilization"]}
    home = {c[0]: c[4] for c in x.t["civilization"]}
    fa24, _e24 = x.found(1, 0, 252, 3, "The Sworn Band of the Iron Gate", "The Iron Gate Redoubt", civ_ev[3], u=3,
                         foe=5, record=1)
    fa25, _e25 = x.found(2, 1, 247, 9, "The Sworn Band of the Cold Col", "The Cold Col Stockade", 1483,
                         wild=(2, 128, 8))
    fa26, e26 = x.found(3, 0, 253, 5, "The Knights of Gnugnank", "The Commandery of the Golden Bell", 1965, u=21,
                        god=9)
    fa27, _e27 = x.found(4, 0, 249, 2, "The Sworn Band of the Sealed Gate", "The Sealed Gate Redoubt", 1898, u=2,
                         charge=8)
    x.found(5, 0, 254, 9, "The Chief's Blades of the Kept Flame", "The Kept Flame Stockade", 1905, u=12, art=1)
    fa29, _ = x.found(1, 0, 174, 6, "The Sworn of the Last Stand", "The Hall of the Last Stand", civ_ev[6],
                      wild=(home[6], 20, 20))
    fa30, _ = x.found(1, 0, 235, 7, "The Sworn Band of the Watchfire", "The Watchfire Stockade", civ_ev[7],
                      wild=(home[7], 40, 40))
    fa31, _ = x.found(5, 0, 189, 8, "The Sworn of the Silver Casket", "The Hall of the Silver Casket", civ_ev[8],
                      wild=(home[8], 60, 60), art=2)
    fa32, _ = x.found(6, 2, 96, 6, "The Sworn of the Black Arrow", "The Hall of the Black Arrow", 801,
                      wild=(home[6], 80, 80), monster=22)
    x.fought(fa24, 3, 5, 1483, 1, 1)
    x.fought(fa24, 3, 7, 1714, 0, 0)
    x.seat_lost(fa24, 3, 1, 1483, taker=2, new_u=9, new_name="The Iron Gate Den")
    x.seat_lost(fa27, 2, 0, 1898)
    x.bereft(fa29, 6, 1, host=3, new_u=10, new_name="The Den of the Last Stand")
    x.bereft(fa32, 6, 0)
    x.bereft(fa30, 7, 0)
    x.bereft(fa31, 8, 2)
    x.chapter(fa26, 2, 2, 9, (1965, e26))
    del fa25


def build():
    d, _keyof = h28.build("h28")
    keyof = catalogue_039(d)
    x = Era(d)
    era(x)
    t = d["tables"]
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    t["site"].sort(key=lambda r: r[0])
    t["faction"].sort(key=lambda r: r[0])
    return d, keyof


def write(d, path):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-04 19.2 item 13: H29 (format v20, schema 19). Generated by fa_04_h29_fixture.py from H28",
            "# (fa_03a_h28_fixture.py) with the 0.39.0 catalogue (kinds 136 to 141; the reference's templates, reading",
            "# R-T4) and a hand-written order era in 9999 (reading R-T13).",
            "# Written by the test writer from the spec; format: README.md (-1 is NULL in every nullable column)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def sentences(d):
    import p3_report_reference as prr
    prr.use_version("0.35.0")
    d = copy.deepcopy(d)
    prr.write_fixture.__globals__["load_fixture"] = lambda n: d if n == NAME else h26.prr_load(n)
    w = prr.load_world(prr.fixture_db(NAME))
    listed = [e for e in w.t["event"] if w.kind_key[e[3]] in f4.KEY.values()]
    return [w.sentence(e[0]).split(": ", 1)[-1] for e in listed]


def expected(d, keyof):
    res = h27.rows_of(d, keyof)
    w = f4.Rows(res)
    bad = f4.reader_problems(w)
    out = []
    for level in ("full", "summary"):
        out.append("%s %s" % (level, f4.HEADER))
        out += ["%s %s" % (level, ln) for ln in f4.orders_block(w, level)]
        for c in sorted(w.civ):
            ln = f4.realm_orders_line(w, c)
            if ln is not None:
                out.append("%s %s" % (level, ln))
    for sid in sorted(w.seats):
        out.append("sitehead %s" % f4.seat_site_head(w, sid))
    out += ["full %s = %s" % kv for kv in f4.stats_of_tables(w)]
    out += ["pinned %d" % e for e in f4.summary_pins(w)]
    out.append("absent summary     si")   # 14.1 item 2: no seat lines at summary
    try:
        out += ["sentence full %s" % s for s in sentences(d)]
    except Exception as ex:  # noqa: BLE001
        print("sentences not rendered: %r" % ex)
        bad.append("sentences")
    return out, bad, w


def main(_argv):
    import p3_report_reference as prr
    h26.prr_load = prr.load_fixture
    f3.use_038()
    # FA-04a integration: H29 keeps FA-04's catalogue rows (importing p3_report_reference serves 0.41.0, which
    # switches fa_04_orders_reference to 0.41.0's rows), so the fixture's rows are those it had at 0.39.0.
    saved = (f4.KINDS, f4.TEMPLATES)
    f4.KINDS, f4.TEMPLATES = f4.KINDS_039, f4.TEMPLATES_039
    try:
        d, keyof = build()
    finally:
        f4.KINDS, f4.TEMPLATES = saved
    path = os.path.join(DIR, NAME + ".toml")
    write(d, path)
    with open(path, "rb") as f:
        assert tomllib.load(f) == d
    # FA-04a integration: the fixture's rows keep FA-04's catalogue (written above, unchanged); the lines it must
    # contain are those of the current report, v21 (fa_04_orders_reference.use_041: the `fought` part, 3.2's pins,
    # the stats of 8 item 5).
    f4.use_041()
    out, bad, w = expected(d, keyof)
    for b in bad:
        print("PROBLEM %s: %s" % (NAME, b))
    exp = os.path.join(DIR, NAME + ".expected.txt")
    with open(exp, "w", newline="\n") as f:
        f.write("# FA-04 19.2 item 13 (FA-04a integration: v21): lines the v21 report of H29 (h29-v20.toml) must contain, `<level> <line>`;\n"
                "# `sitehead <text>`: a [sites] line starts with it; `sentence <level> <text>`: a chronicle line contains\n"
                "# it; `pinned <id>`: an event the summary shows (12.2); `absent <level> <text>`: no line starts with it.\n"
                "# Written by worldgen/tests/reference/fa_04_h29_fixture.py from fa_04_orders_reference.py and\n"
                "# p3_report_reference.py's renderer on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines); %d problems; pins %s" % (
        path, len(d["event"]), exp, len(out), len(bad), f4.summary_pins(w)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
