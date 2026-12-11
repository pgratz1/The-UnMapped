#!/usr/bin/env python3
"""Writes the P6-02 report fixture H32 (docs/specs/p6-02-roads-passes-sea.md 19.2 item 11; format v23, schema 21):

  worldgen/tests/data/history-report/h32-v23.toml and h32-v23.expected.txt

  python3 -B worldgen/tests/reference/p6_02_h32_fixture.py

H32 is H31 (fa_05_h31_fixture.py) with the 0.44.0 catalogue (11.1: kinds 142 to 148, the values `landing` and `gate`
appended to 22, 71 and 85, sparse when 0 (L-R8); the templates of 11.2 from game/data) and an era of roads in 9999,
the year H31's own era ends (every row of an event is in that year, so the log stays in year order):
  - region rows with a landmass (an optional seventh column: regions 1 to 18 on landmass 1, region 18 on 2, region 13
    on 3) and `region_border` rows for the paths (a pass border 15-17 with pass 1, 5-14 with pass 2; no `pass` row:
    R5 compares `capped` only when the row exists);
  - five roads: trade (c3 to c5, over pass 1 improved by a capped 143, works 2), opening (c9 to c5, a cut, works 3),
    realm (c3, a bridge, works 1), pass (c3, over pass 2 improved by an uncapped 143, works 2), trade (c3 to c5,
    works 0); the realm road abandoned as idle (reason 3) and the pass road as lost (reason 1);
  - three harbours: alone (c9 at s12, ended with code 4 by an event of the year), trade (c5 at s21), sea (c3 at s3);
    the sea route between c3 and c5 given up as idle (way 2, reason 3);
  - two voyages of c3 from s3's harbour: to landmass 2 (peopled, meeting c2) and to landmass 3 (an empty shore), and a
    landfall on landmass 3 (a new town s26 founded by c3 in region 13);
  - battles of c3's war (H31's war of c3): a landing battle citing the first voyage, and six battles on the roads with
    `gate` 1 to 6 (regions 15 and 16, (region + 9999) mod 2 as R13 wants), a siege after the forced gate (gate 3);
  - a promotion (s21 to a town) citing the trade road.

Not in H32, since every row of the era is of year 9999 and no realm ends or town falls there: a 148 with reason 0 (a
town ruined or a harbour ended: a harbour of a sea route must be open at its 147's year) or 2 (a realm ended), and a
harbour ended with code 5 (its founder's ending); the golden world cases hold them (notes "Round two").

The expected file holds `<level> <line>` (the header, the [roads] block, the realm `roads:` lines, the harbour lines of
[sites], the v23 [stats] lines), `contains <level> <text>` (chronicle sentences of the era's events) and `pinned <id>`
(P_R), all from p3_report_reference.py at 0.44.0 and p6_02_report.py on the fixture. Written by the test writer from the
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
import fa_05_h31_fixture as h31  # noqa: E402
import p6_02_roads_reference as rr  # noqa: E402

DIR = h24.DIR
NAME = "h32-v23"
Y = 9999
SPARSE_KEYS = ("battle", "allied_battle", "battle_led")
LANDMASS = {18: 2, 13: 3}


def catalogue_044(d):
    """11.1 and 11.2 on the fixture's catalogue; every event of 22, 71 and 85 gains `landing` 0 and `gate` 0."""
    tm = rr.templates_044()
    ks = d["kind"]
    assert len(ks) == 141, len(ks)
    for i, k in enumerate(ks):
        kid = i + 1
        if k["key"] in SPARSE_KEYS and "landing" not in k["values"]:
            k["values"] = list(k["values"]) + ["landing", "gate"]
        if kid in tm:
            k["template"] = tm[kid]
    for kid, key, ru, su, roles, vals in rr.KINDS:
        ks.append(dict(key=key, caused=1, region_use=ru, settlement_use=su, salience=rr.SALIENCE[kid],
                       template=tm[kid], roles=[[r[0], r[1], r[2], r[3]] for r in roles], values=[v[0] for v in vals]))
    for e in d["event"]:
        if e["kind"] in SPARSE_KEYS:
            e["values"] = list(e.get("values", [])) + [0, 0]


class Era32:
    def __init__(self, d):
        self.d = d
        self.b = h24.Builder(d)
        self.t = d["tables"]
        self.stl = {s[0]: s for s in self.t["settlement"]}
        self.next_site = max(s[0] for s in self.t["site"]) + 1

    def ev(self, i):
        return next(q for q in self.d["event"] if q["id"] == i)

    def hewn(self, c):
        """L-R12: the builder's race has gate_defense_permille > 0 in the shipped data (round four)."""
        race = next(r[2] for r in self.t["civilization"] if r[0] == c)
        key = next(r[1] for r in self.t["race"] if r[0] == race)
        return rr.data_tuning(os.path.join(rr.REPO, "game", "data"))[1].get(key, {}).get("gate_defense_permille", 0) > 0

    def town(self, u):
        s = self.stl[u]
        return s[4], s[2], s[3]

    def road(self, motive, b, p, fr, to, path, bridges=0, passes=(), cuts=0, causes=()):
        """143s (one per pass border, in path order), the 142 and its `road` row."""
        imp = []
        for k, (a, c, pid, capped) in enumerate(passes):
            imp.append(self.b.add("pass_improved", Y, (("builder", b), ("region", min(a, c)), ("region", max(a, c))),
                                  (pid, capped, rr.telling(len(self.d["event"]) + 1, Y)), (),
                                  region=min(a, c)))
        works = rr.works_of(cuts, len(passes), bridges)
        ps = [("builder", b)] + ([("partner", p)] if p else []) + [("from", fr), ("to", to)] + \
            [("region", r) for r in path]
        tl = rr.telling(len(self.d["event"]) + 1, Y)
        e = self.b.add("road_built", Y, ps, (motive, len(path) - 1, bridges, len(passes), cuts, works, tl,
                                             rr.road_opener(motive, tl, self.hewn(b))), tuple(causes) + tuple(imp),
                       region=self.stl[fr][4], settlement=fr)
        for q in imp:   # a 143 cites the trade or founding its road cites (it is built for that road)
            self.ev(q)["causes"] = sorted(set(causes)) if causes else []
        self.t["relation"].append([4, fr, 4, to, "road", Y, -1, e, 0])
        return e, imp

    def abandon(self, opened, way, reason, b, p, fr, to):
        e = self.b.add("road_abandoned", Y, [("builder", b)] + ([("partner", p)] if p else []) + [("from", fr),
                                                                                                  ("to", to)],
                       (reason, way, 0, rr.telling(len(self.d["event"]) + 1, Y)), (opened,),
                       region=self.stl[fr][4], settlement=fr)
        for r in self.t["relation"]:
            if r[4] in ("road", "sea_route") and r[7] == opened:
                r[6], r[8] = Y, e
        return e

    def harbour(self, motive, c, u, name, causes):
        s = self.next_site
        self.next_site += 1
        region, x, y = self.town(u)
        e = self.b.add("harbour_built", Y, (("civilization", c), ("settlement", u), ("site", s)),
                       (motive, rr.telling(len(self.d["event"]) + 1, Y)), causes, region=region, settlement=u)
        self.t["site"].append([s, name, rr.SITE_HARBOUR, region, x + 1, y, u, c, 0, Y, e, -1, 0, 0])
        return s, e

    def end_site(self, s, e, ending):
        for r in self.t["site"]:
            if r[0] == s:
                r[11], r[12], r[13] = Y, e, ending


def era044(x, d):
    t = d["tables"]
    for r in t["region"]:
        r[6:] = [LANDMASS.get(r[0], 1)]
    # borders of the paths (a < b): length, low, low cell, walk pairs, river pairs, river class, pass id, passes
    t["region_border"] = [[2, 16, 9000, 40, 0, 0, 6, 0, 0, 0, 0], [5, 14, 7000, 90, 0, 0, 0, 0, 0, 2, 1],
                          [5, 15, 8000, 30, 0, 0, 5, 2, 3, 0, 0], [5, 16, 6000, 30, 0, 0, 4, 0, 0, 0, 0],
                          [14, 15, 5000, 50, 0, 0, 3, 0, 0, 0, 0], [15, 17, 7500, 95, 0, 0, 0, 0, 0, 1, 1],
                          [16, 17, 6500, 35, 0, 0, 5, 3, 4, 0, 0]]
    # the two passes (id, range, kind, capped, col cell, saddle, col): pass 1 capped, pass 2 not
    t["pass"] = [[1, 1, 1, 1, 200, 150, 900, 950], [2, 1, 0, 0, 120, 210, 700, 720]]
    trade35, met56 = 1982, 867   # H31's trade_opened of c3 and c5 (open since 9750); peoples_met of humans and orcs
    assert x.ev(trade35)["kind"] == "trade_opened" and x.ev(met56)["kind"] == "peoples_met"
    info = {}
    info["trade"], info["imp1"] = x.road(1, 3, 5, 3, 21, [15, 17, 16], passes=[(15, 17, 1, 1)], causes=(trade35,))
    info["opening"], _ = x.road(2, 9, 5, 12, 21, [2, 16], cuts=1, causes=(met56,))
    info["realm"], _ = x.road(3, 3, 0, 9, 3, [5, 15], bridges=1)
    info["pass"], info["imp2"] = x.road(4, 3, 0, 10, 3, [5, 14, 15], passes=[(5, 14, 2, 0)])
    info["plain"], _ = x.road(1, 3, 5, 9, 21, [5, 16], causes=(trade35,))
    # harbours: alone (c9), trade (c5), sea (c3)
    h9, e9 = x.harbour(1, 9, 12, "Gridreeg Haven", ())
    h5, e5 = x.harbour(2, 5, 21, "Reamcarstead Harbour", (trade35,))
    h3, e3 = x.harbour(3, 3, 3, "The Quays of Zig-Sleet Pit", ())
    info["harbours"] = (h9, h5, h3)
    # voyages of c3 from h3: landmass 2 (c2 there: peopled, met) and landmass 3 (empty)
    v1 = x.b.add("voyage", Y, (("civilization", 3), ("site", h3), ("settlement", 3), ("met", 2)),
                 (2, 40, 1, rr.telling(len(d["event"]) + 1, Y)), (e3,), region=18)
    v2 = x.b.add("voyage", Y, (("civilization", 3), ("site", h3), ("settlement", 3)),
                 (3, 55, 0, rr.telling(len(d["event"]) + 1, Y)), (e3,), region=13)
    # the landfall: c3 founds s26 in region 13 (landmass 3)
    u = max(s[0] for s in t["settlement"]) + 1
    fe = x.b.add("settlement_founded", Y, (("settlement", u), ("founder", 3)), (300,), (v2,), region=13, settlement=u)
    t["settlement"].append([u, "Sleet Landing", 300, 120, 13, 3, Y, fe, 3, 1, 1, 300, -1, 0])
    x.stl[u] = t["settlement"][-1]
    t["settlement_census"].append([u, Y, 3, 1, 1, 300])
    t["region_control"].append([13, Y, -1, 3, fe])
    if "settlement_race" in t:
        t["settlement_race"].append([u, 2, Y, 1000, 3])
    lf = x.b.add("landfall", Y, (("civilization", 3), ("settlement", u), ("site", h3)),
                 (3, 0, rr.telling(len(d["event"]) + 1, Y)), (fe, v2), region=13, settlement=u)
    # the sea route of c3 and c5, then given up when c5's harbour is lost (reason 0, way 2)
    sr = x.b.add("sea_route_opened", Y, (("builder", 3), ("partner", 5), ("from", 3), ("to", 21), ("site", h3),
                                         ("site", h5)), (60, rr.telling(len(d["event"]) + 1, Y)), (trade35, e3, e5),
                 region=15, settlement=3)
    t["relation"].append([9, h3, 9, h5, "sea_route", Y, -1, sr, 0])
    # battles of c3's war: the landing battle and the six gate values
    war = 1921
    we = x.ev(war)
    assert we["kind"] == "war_declared", we
    enemy = next(v for r, v in we["parts"] if r in ("attacker", "defender") and v != 3)
    land = x.b.add("battle", Y, (("winner", 3), ("loser", enemy)), (20, 45, 0, 1, 0), (war, v1), region=18)
    gates = {}
    for g in range(1, 7):
        region = 15 if (g - 1) % 2 == (15 + Y) % 2 else 16
        road = info["trade"]
        # region 15 holds c3's s3 (c3 defends there), region 16 c5's s21 (c5 defends): gates 1, 2, 5 the defender
        # won, 3, 4, 6 the attacker
        defender = 3 if region == 15 else enemy
        attacker = enemy if defender == 3 else 3
        win = attacker if g in (3, 4, 6) else defender
        lose = defender if win == attacker else attacker
        gates[g] = x.b.add("battle", Y, (("winner", win), ("loser", lose)), (10 + g, 30 + g, 0, 0, g), (war, road),
                           region=region)
    siege = x.b.add("siege", Y, (("attacker", enemy), ("defender", 3)), (0,), (gates[3],), region=15, settlement=3)
    # the promotion of s21 by its trade road, then the harbour lost and the sea route given up
    pr = x.b.add("became_town", Y, (("settlement", 21), ("civilization", 5)), (1100,), (info["trade"],), region=16,
                 settlement=21)
    s21 = x.stl[21]
    s21[9], s21[11] = 3, 1100
    t["settlement_census"].append([21, Y, 5, 3, 1, 1100])
    info["idle"] = x.abandon(info["realm"], 1, 3, 3, 0, 9, 3)
    info["lost"] = x.abandon(info["pass"], 1, 1, 3, 0, 10, 3)
    info["sea_end"] = x.abandon(sr, 2, 3, 3, 5, 3, 21)
    # ending 4 (lost, by another event of its year): c9's harbour, by the year's siege (R1 asks only for an event of
    # that year; a sea route's harbour cannot end in the year of its 147, which needs both open at its year)
    x.end_site(h9, siege, 4)
    info.update(v1=v1, v2=v2, landfall=lf, sea=sr, land=land, gates=gates, siege=siege, promotion=pr, town=u)
    t["settlement_census"].sort(key=lambda r: (r[0], r[1]))
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    return info


def build():
    d, _keyof, _info = h31.build()
    catalogue_044(d)
    x = Era32(d)
    info = era044(x, d)
    keyof = {i + 1: k["key"] for i, k in enumerate(d["kind"])}
    return d, keyof, info


def write(d, path):
    text = h24.dump(d).split("\n", 4)
    head = ["# P6-02 19.2 item 11: H32 (format v23, schema 21). Generated by p6_02_h32_fixture.py from H31",
            "# (fa_05_h31_fixture.py) with the 0.44.0 catalogue (11.1: kinds 142 to 148, landing and gate on 22, 71",
            "# and 85; the templates of 11.2), region landmasses and borders, and the roads era in 9999 (five roads,",
            "# two passes improved, three harbours, two voyages, a landfall, a sea route, gate and landing battles)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def expected(d, info):
    import p3_report_reference as prr
    prr.use_version("0.44.0")
    rp = prr.p602r()
    dd = copy.deepcopy(d)
    prr.write_fixture.__globals__["load_fixture"] = lambda n: dd if n == NAME else h26.prr_load(n)
    db = prr.fixture_db(NAME)
    w = prr.load_world(db)
    rep = {lv: prr.report(w, lv).decode("latin-1").split("\n") for lv in ("full", "summary")}
    res = rr._f3().rows_of_db(db)
    W = rr.World(res)
    bad = rr.reader_problems(W)
    out = []
    for lv in ("full", "summary"):
        ls = rep[lv]
        out.append("%s %s" % (lv, ls[0]))
        if ls[0] != "# worldgen history v23":
            bad.append("header %s" % ls[0])
        i = ls.index("[roads]")
        j = next(k for k in range(i + 1, len(ls)) if not ls[k] or ls[k].startswith("["))
        out += ["%s %s" % (lv, ln) for ln in ls[i:j]]
        out += ["%s %s" % (lv, ln) for ln in ls if ln.startswith("  roads:")]
        out += ["%s %s" % (lv, ln) for ln in ls if ": harbour of " in ln and ln.lstrip().startswith("si") and
                "%s %s" % (lv, ln) not in out]
    st = [ln for ln in rep["full"] if ln.split(" = ")[0] in rp.STATS_KEYS] if hasattr(rp, "STATS_KEYS") else \
        [ln for ln in rep["full"] if ln.startswith(("roads_", "passes_improved", "cuts =", "bridges =", "routes_",
                                                    "harbours_", "voyages =", "landfalls =", "sea_routes =",
                                                    "landings =", "battles_citing_roads", "gate_", "built_way_",
                                                    "promotions_by_trade", "enriched_", "landmasses_", "road_"))]
    out += ["full %s" % ln for ln in st]
    for e in rp.pins(w):
        out.append("pinned %d" % e)
    want = set(rr.ROAD_KEYS) | {"battle", "siege", "became_town"}
    era = set(info["gates"].values()) | {info[k] for k in ("v1", "v2", "landfall", "sea", "land", "siege", "promotion",
                                                           "trade", "opening", "realm", "pass", "plain", "idle",
                                                           "lost", "sea_end", "imp1", "imp2")
                                         if not isinstance(info[k], list)} | set(info["imp1"]) | set(info["imp2"])
    for e in w.t["event"]:
        if w.kind_key[e[3]] in want and (e[0] in era or w.kind_key[e[3]] in ("harbour_built",)):
            out.append("contains full %s" % w.sentence(e[0]).split(": ", 1)[-1])
    for lv in ("full", "summary"):
        for ln in [x for x in out if x.startswith(lv + " ") or x.startswith("contains " + lv + " ")]:
            text = ln.split(" ", 2)[-1] if ln.startswith("contains") else ln.split(" ", 1)[1]
            if not any(text in r for r in rep[lv]):
                bad.append("reference report lacks: %s" % ln)
    return out, bad, W


def main(_argv):
    import p3_report_reference as prr
    h26.prr_load = prr.load_fixture
    d, _keyof, info = build()
    path = os.path.join(DIR, NAME + ".toml")
    write(d, path)
    with open(path, "rb") as f:
        assert tomllib.load(f) == d
    out, bad, W = expected(d, info)
    for b in bad:
        print("PROBLEM %s: %s" % (NAME, b))
    exp = os.path.join(DIR, NAME + ".expected.txt")
    with open(exp, "w", newline="\n") as f:
        f.write("# P6-02 19.2 item 11: lines the v23 report of H32 (h32-v23.toml) must contain, `<level> <line>`;\n"
                "# `contains <level> <text>`: a line of that level contains the text; `pinned <id>`: an event the\n"
                "# summary shows (P_R). Written by worldgen/tests/reference/p6_02_h32_fixture.py from\n"
                "# p3_report_reference.py at 0.44.0 and p6_02_report.py on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    print("wrote %s (%d events) and %s (%d lines); %d problems; info %s" % (
        path, len(d["event"]), exp, len(out), len(bad), {k: v for k, v in info.items() if k != "gates"}))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
