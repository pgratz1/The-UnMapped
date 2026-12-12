#!/usr/bin/env python3
"""Writes the FA-04a report fixture H30 (docs/specs/fa-04a-orders-in-battle.md r1, 14.2 item 13; format v21, schema 20):

  worldgen/tests/data/history-report/h30-v21.toml and h30-v21.expected.txt

  python3 -B worldgen/tests/reference/fa_04a_h30_fixture.py

H30 is H29 (fa_04_h29_fixture.py: H28 with the order era of 9999) with the 0.41.0 catalogue (7.2's values and role,
7.3's templates; fa_04_orders_reference.use_041) and these changes and additions, all in 9999 (an era of rows, not a
replayable history, as H29's, reading R-T13 of FA-04):
  - H29's events get 7.2's values: every 136 its `war` (3.1 from its cause), every 137 `decisive` 0 and `strength`
    150, every 138 its `ruin` (3.3); H29's lost 137 of fa24 (e1714) becomes at its seat (6 item 4: a 137 is written
    only when it mattered);
  - three border foundings with a war opener: c2 by its ruler f249 citing the peace e1954 it won (`war` 1), c5 by
    f253 citing the peace e1925 it lost (`war` 2), c9 by f254 citing the truce e1950 (`war` 3);
  - a battle in region 5 (c3 defeats c5 in the war e1921) citing fa24's 136 and fa29's exile 139 (both serve c3, seats
    in s9 and s10 of region 5: 1.5), and fa24's 137 of it: won, at its seat, decisive, strength 200, master f252;
  - a border order of c3 seated in the ruined town s1 that loses it to ruin (138 `how` 0, `ruin` the town's ending,
    disbanded): 3.3;
  - four 140 (the hero f247 of c9, the only living hero or champion of H28's realms): fa28 after the death of f248
    (`vacancy` 0, former f254), fa25 after the fall of f245 (1), fa28 after the exile of f250 (2), fa25 at its
    founding's fallback (3); `former` the previous master each time (3.7).
Pins (3.2): the four 139, then the 136 in id order up to twelve.

The expected file holds `<level> <line>` (the header, the [orders] block with `fought`, the realm `orders:` lines, the
[stats] lines of the orders with 8 item 5's four), `sitehead <text>`, `sentence <level> <text>` (chronicle sentences of
136 to 141 by p3_report_reference's renderer from the fixture's catalogue), `pinned <event id>` and `absent <level>
<text>`. Written by the test writer from the spec; never from C++ output.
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
import fa_04_h29_fixture as h29  # noqa: E402
import fa_04_orders_reference as f4  # noqa: E402

DIR = h24.DIR
NAME = "h30-v21"
Y = 9999


def ending_of(d, u):
    """P5-02 8.3 (the C++ fixture loader derives a fourteen-column row's ending from the log)."""
    import p3_engine_reference as pe
    s = next(r for r in d["tables"]["settlement"] if r[0] == u)
    if len(s) > 14:
        return s[14]
    ev = {e["id"]: e for e in d["event"]}
    return pe.settlement_ending(s[10], s[13], lambda x: ev[x]["kind"], lambda x: ev[x].get("causes", []))


def patch_h29(d):
    """7.2's values on H29's order events (positional, appended in the catalogue's order)."""
    ev = {e["id"]: e for e in d["event"]}
    seats = {s[0]: s for s in d["tables"]["site"]}

    def role(e, r):
        return next((x for k, x in e.get("parts", []) if k == r), 0)
    for e in d["event"]:
        k = e["kind"]
        if k == "order_founded":
            ch, _fit, rec, _t = e["values"]
            x = ev[e["causes"][0]]
            e["values"] = e["values"] + [f4.war_value(ch, rec, x["kind"], role(x, "winner"), role(x, "loser"),
                                                      role(e, "civilization"))]
        elif k == "order_fought":
            if e["values"][1] == 0:
                e["values"][1] = 1          # 6 item 4: H29's lost 137 is read as fought at its seat
            e["values"] = e["values"] + [0, 150]
        elif k == "order_seat_lost":
            how = e["values"][0]
            u = seats[role(e, "former")][6]
            e["values"] = e["values"] + [f4.ruin_value(how, ending_of(d, u) if how == 0 and u else 0)]


class Era(h29.Era):
    def founded(self, c, f, cause, wild=None, u=0, foe=0, name="", sname=""):
        x = next(e for e in self.d["event"] if e["id"] == cause)
        wv = f4.war_value(1, 0, x["kind"], next((i for r, i in x["parts"] if r == "winner"), 0),
                          next((i for r, i in x["parts"] if r == "loser"), 0), c)
        o, e = self.found(1, 0, f, c, name, sname, cause, u=u, wild=wild, foe=foe)
        ev = next(q for q in self.d["event"] if q["id"] == e)
        ev["values"] = ev["values"] + [wv]
        return o, e

    def battle(self, winner, loser, war, region, causes):
        return self.b.add("battle", Y, (("winner", winner), ("loser", loser)), (12, 40), (war,) + tuple(causes),
                          region=region)

    def fought041(self, o, c, enemy, b, won, at_seat, decisive, strength, master=0):
        region = next(e for e in self.d["event"] if e["id"] == b)["region"]
        ps = [("order", o), ("civilization", c), ("enemy", enemy)] + ([("master", master)] if master else [])
        return self.b.add("order_fought", Y, ps, (won, at_seat, f4.telling_pair(o, b), decisive, strength), (b,),
                          region=region)

    def master(self, o, fig, c, former, cause):
        return self.b.add("order_master", Y, (("order", o), ("figure", fig), ("civilization", c), ("former", former)),
                          (1, f4.telling_pair(o, fig), f4.vacancy_of(next(e for e in self.d["event"]
                                                                          if e["id"] == cause)["kind"])), (cause,))

    def seat_ruin(self, o, c, u):
        old = self.seat[o]
        so = next(s for s in self.t["site"] if s[0] == old)
        e = self.b.add("order_seat_lost", Y, (("order", o), ("civilization", c), ("former", old)),
                       (0, 1, f4.telling_seat_lost(o, old), f4.ruin_value(0, ending_of(self.d, u))),
                       (next(s for s in self.t["settlement"] if s[0] == u)[13],), region=so[3], settlement=so[6])
        self.end_site(old, e, f4.SITE_TAKEN)
        self.close(o, "serves", e)
        self.close(o, "sworn", e)
        self.state(o, f4.DISBANDED, e, f4.ENDING_DISBANDED)
        return e


def era041(x):
    t = x.t
    civ_ev = {c[0]: c[7] for c in t["civilization"]}
    fac = {f[1]: f[0] for f in t["faction"]}
    fa24, fa25, fa28, fa29 = (fac["The Sworn Band of the Iron Gate"], fac["The Sworn Band of the Cold Col"],
                              fac["The Chief's Blades of the Kept Flame"], fac["The Sworn of the Last Stand"])
    e25 = next(f[8] for f in t["faction"] if f[0] == fa25)
    e24 = next(f[8] for f in t["faction"] if f[0] == fa24)
    e29x = next(e["id"] for e in x.d["event"] if e["kind"] == "order_bereft" and ("order", fa29) in
                [tuple(p) for p in e["parts"]])
    # 3.1: war 1, 2, 3
    x.founded(2, 249, 1954, wild=(18, 140, 150), foe=5, name="The Sworn Band of the Long Wall",
              sname="The Long Wall Redoubt")
    x.founded(5, 253, 1925, wild=(16, 70, 170), foe=3, name="The Knights of the Shield Wall",
              sname="Shield Wall Keep")
    x.founded(9, 254, 1950, wild=(2, 120, 20), foe=2, name="The Chief's Blades of the Broken Lance",
              sname="The Broken Lance Stockade")
    # 1.5: a battle citing two orders of the winner c3 (fa24's 136, fa29's exile 139), and fa24's decisive 137
    b = x.battle(3, 5, 1921, 5, (e24, e29x))
    x.fought041(fa24, 3, 5, b, 1, 1, 1, 200, master=252)
    # 3.3: a seat lost to ruin
    o_r, _e = x.found(1, 0, 252, 3, "The Sworn Band of the Red Rampart", "The Red Rampart Redoubt", civ_ev[3], u=1)
    ev = next(q for q in x.d["event"] if q["id"] == _e)
    ev["values"] = ev["values"] + [0]
    x.seat_ruin(o_r, 3, 1)
    # 3.7: a 140 of each vacancy (f247, the hero of c9)
    x.master(fa28, 247, 9, 254, 1901)
    x.master(fa25, 247, 9, 247, 1877)
    x.master(fa28, 247, 9, 247, 1899)
    x.master(fa25, 247, 9, 247, e25)


def build():
    f4.unuse_042()   # P6-01 8.1: the 0.41.0 catalogue explicitly (a 0.42.0 chain may be on after an import)
    f4.use_041()
    d, _k = h28_build()
    keyof = h29.catalogue_039(d)   # f4.KINDS / TEMPLATES are 0.41.0's after use_041
    x = Era(d)
    h29.era(x)
    patch_h29(d)
    era041(x)
    t = d["tables"]
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    t["site"].sort(key=lambda r: r[0])
    t["faction"].sort(key=lambda r: r[0])
    return d, keyof


def h28_build():
    import fa_03a_h28_fixture as h28
    return h28.build("h28")


def write(d, path):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-04a 14.2 item 13: H30 (format v21, schema 20). Generated by fa_04a_h30_fixture.py from H29",
            "# (fa_04_h29_fixture.py) with the 0.41.0 catalogue (7.2's values and role, 7.3's templates) and the",
            "# FA-04a era in 9999 (war openers, a battle citing orders, a decisive 137, a seat lost to ruin, the masters).",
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


def rows(d, keyof):
    res = h27.rows_of(d, keyof)
    res["settlement"] = [tuple(s) + ((ending_of(d, s[0]),) if len(s) <= 14 else ()) for s in res["settlement"]]
    res["site"] = [tuple(None if (j == 11 and v == -1) else v for j, v in enumerate(s)) for s in d["tables"]["site"]]
    return res


def expected(d, keyof):
    res = rows(d, keyof)
    w = f4.Rows(res)
    bad = f4.reader_problems(w) + f4.violations_041(w, dict(f4.shipped()))
    out = []
    # P6-01 8.1: the expected file holds the reference's v22 report (FA-05 integration, L-M1): the v22 header and
    # FA-05 6 item 7's master on the realm `orders:` lines; every other line is the 0.41.0 reference's.
    for level in ("full", "summary"):
        out.append("%s %s" % (level, "# worldgen history v22"))
        out += ["%s %s" % (level, ln) for ln in f4.orders_block(w, level)]
        for c in sorted(w.civ):
            f4.V042 = True   # realm_orders_line reads the flag only (6 item 7: M(o, Y) on the line)
            try:
                ln = f4.realm_orders_line(w, c)
            finally:
                f4.V042 = False
            if ln is not None:
                out.append("%s %s" % (level, ln))
    for sid in sorted(w.seats):
        out.append("sitehead %s" % f4.seat_site_head(w, sid))
    out += ["full %s = %s" % kv for kv in f4.stats_of_tables(w)]
    out += ["pinned %d" % e for e in f4.summary_pins(w)]
    out.append("absent summary     si")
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
    d, keyof = build()
    path = os.path.join(DIR, NAME + ".toml")
    write(d, path)
    with open(path, "rb") as f:
        assert tomllib.load(f) == d
    out, bad, w = expected(d, keyof)
    for b in bad:
        print("PROBLEM %s: %s" % (NAME, b))
    exp = os.path.join(DIR, NAME + ".expected.txt")
    with open(exp, "w", newline="\n") as f:
        f.write("# FA-04a 14.2 item 13: lines the v21 report of H30 (h30-v21.toml) must contain, `<level> <line>`;\n"
                "# `sitehead <text>`: a [sites] line starts with it; `sentence <level> <text>`: a chronicle line contains\n"
                "# it; `pinned <id>`: an event the summary shows (3.2); `absent <level> <text>`: no line starts with it.\n"
                "# Written by worldgen/tests/reference/fa_04a_h30_fixture.py from fa_04_orders_reference.py (use_041)\n"
                "# and p3_report_reference.py's renderer on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    st = dict(f4.stats_of_tables(w))
    print("wrote %s (%d events) and %s (%d lines); %d problems; pins %s; stats %s" % (
        path, len(d["event"]), exp, len(out), len(bad), f4.summary_pins(w),
        {k: st[k] for k in f4.STATS_KEYS_041[-4:]}))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
