#!/usr/bin/env python3
"""Writes the FA-05 report fixture H31 (docs/specs/fa-05-stage-close.md r1, 16.2 item 5; format v22, schema 20):

  worldgen/tests/data/history-report/h31-v22.toml and h31-v22.expected.txt

  python3 -B worldgen/tests/reference/fa_05_h31_fixture.py

H31 is H30 (fa_04a_h30_fixture.py) with the 0.42.0 catalogue (12: the role `order` and the value `ordered` on the
battle kinds 22, 23, 71 and 85, `opener` on 132, `clause` on 137; the templates of 2.2 and 5) and these changes, all
in 9999 (an era of rows, as H29's and H30's):
  - H29's two 137s, which cited battles of 5706 and 5828, now cite a battle of 9999 of the same war (1: a 137 has its
    battle's year; reading T-8), so every 137 is in its battle's year;
  - every battle names the orders whose service events it cites (2.1): H30's battle e2035 names fa24 and fa29 (a
    battle naming two orders); further battles of c3 with 137s until a 137 of each `clause` 1 to 3 exists (H30's 137s
    are all at their seats, so clause 0 has no row: the rows of 5.1 are covered by the template case);
  - every 132 its `opener` (5.3) from its cited occasion; a 132 citing an occasion older than 100 years (stale) and
    one citing a fresh one (added when H28 has none);
  - a 133 with `how` 2 and a 135 with `how` 2 (5.2), added when H28 has none;
  - a bond with one tribute of one person (6 item 5), two rebellions of it, one ended by a truce and one by
    `search_abandoned` (6 item 6: "The rebellion came to nothing; ...");
  - the 130s and 131s of H26 pinned (6 item 4).

The expected file holds `<level> <line>` (the header, the [orders] block, the realm `orders:` lines with their
masters, the [stats] line `faith_summary_pinned`), `contains <level> <text>` (a line holds the text: the bond's tribute
part, the notes, the chronicle sentences of the battles naming orders, the 137s, 132s, 133 and 135, 138 and 139),
`absent <level> <text>` and `pinned <event id>`, all from p3_report_reference.py at 0.42.0 (its report of the fixture)
and fa_04_orders_reference.py (use_042). Written by the test writer from the spec; never from C++ output.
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
import fa_04_orders_reference as f4  # noqa: E402
import fa_04a_h30_fixture as h30  # noqa: E402

DIR = h24.DIR
NAME = "h31-v22"
Y = 9999
BATTLE_KEYS = ("battle", "battle_at_pass", "allied_battle", "battle_led")


def _parts(e, role):
    return [x for r, x in e.get("parts", []) if r == role]


def _one(e, role):
    p = _parts(e, role)
    return p[0] if p else 0


class Era31(h30.Era):
    def fought(self, o, c, enemy, b, won, at_seat):
        """H29's 137s: a battle of 9999 of the same war (reading T-8), then the 137 citing it."""
        ob = next(e for e in self.d["event"] if e["id"] == b)
        wars = [x for x in ob.get("causes", []) if next(q for q in self.d["event"] if q["id"] == x)["kind"] ==
                "war_declared"]
        win, lose = (c, enemy) if won else (enemy, c)
        nb = self.b.add("battle", Y, (("winner", win), ("loser", lose)), (12, 40), tuple(wars[:1]), region=ob["region"])
        return super().fought(o, c, enemy, nb, won, at_seat)


def catalogue_042(d):
    """12 and the templates of 2.2 and 5 on the fixture's catalogue."""
    for k in d["kind"]:
        key = k["key"]
        if key in BATTLE_KEYS:
            if "ordered" not in k["values"]:   # idempotent: H30's rows may come from a 0.42.0 reference (integration)
                k["roles"].append(["order", f4.FACTION, 0, 12])
                k["values"].append("ordered")
            k["template"] = f4.battle_template_042(k["template"])
        elif key == "guild_founded":
            if "opener" not in k["values"]:
                k["values"].append("opener")
            k["template"] = f3.TEMPLATES_042[132]
        elif key in ("chapter_opened", "guild_house_moved"):
            k["template"] = f3.TEMPLATES_042[{"chapter_opened": 133, "guild_house_moved": 135}[key]]
        elif key == "order_fought":
            if "clause" not in k["values"]:
                k["values"].append("clause")
            k["template"] = f4.TEMPLATES_042[137]
        elif key in ("order_seat_lost", "order_bereft"):
            k["template"] = f4.TEMPLATES_042[{"order_seat_lost": 138, "order_bereft": 139}[key]]


def occ_year(d, e):
    """5.3: the year of 132 e's cause of class `occasion` naming its civilization (FA-03a G13), or None."""
    ev = {q["id"]: q for q in d["event"]}
    o = e["values"][4]
    c = _one(e, "civilization")
    for x in e.get("causes", []):
        q = ev[x]
        oc = f3.OCC_KINDS.get(q["kind"])
        if oc and oc[0] == o and q["year"] <= e["year"] and any(c in _parts(q, r) for r in oc[1]):
            return q["year"]
    return None


def shift_years(d, ids, year):
    """Moves events `ids` to `year` with the rows they open or close (relation since/until, site origin/ended, faction
    founded/ended, settlement founded/ruined): reading T-10."""
    ids = set(ids)
    for e in d["event"]:
        if e["id"] in ids:
            e["year"] = year
            if "end" in e:
                e["end"] = year
    t = d["tables"]
    for table, pairs in (("relation", ((5, 7), (6, 8))), ("site", ((9, 10), (11, 12))), ("faction", ((7, 8), (9, 10))),
                         ("settlement", ((6, 7), (12, 13)))):
        for r in t.get(table, []):
            for yi, ei in pairs:
                if ei < len(r) and r[ei] in ids:
                    r[yi] = year


def fresh_occasion(d):
    """5.3 (reading T-10): H28's six 132s all cite occasions older than 100 years; the trade opened in 9500 (cited by
    two 132s of 9850 and 9860) and the four cult events after it move to 9760 (the last year their neighbours allow
    that makes them fresh), so H31 holds fresh and stale openers."""
    ev = {q["id"]: q for q in d["event"]}
    f132 = [q for q in d["event"] if q["kind"] == "guild_founded"]
    trade = [x for q in f132 for x in q.get("causes", []) if ev[x]["kind"] == "trade_opened"]
    if not trade:
        return None
    t0 = min(trade)
    nxt = next(q["year"] for q in d["event"] if q["id"] > t0 and q["kind"] not in
               ("trade_opened", "cult_spread", "cult_suppressed", "cult_hidden"))
    first132 = min(q["year"] for q in f132 if t0 in q.get("causes", []))
    year = min(nxt, first132)
    year = max(year - 90, first132 - 100)
    move = [q["id"] for q in d["event"] if q["id"] >= t0 and q["year"] < year]
    shift_years(d, move, year)
    return t0, year, move


def patch_values(d):
    """2.1, 5.1, 5.3 on every event."""
    ev = {q["id"]: q for q in d["event"]}
    for e in d["event"]:
        k = e["kind"]
        if k in BATTLE_KEYS:
            os_ = sorted({_one(ev[x], "order") for x in e.get("causes", []) if ev[x]["kind"] in ("order_founded",
                                                                                                   "order_bereft")})
            e["parts"] = list(e.get("parts", [])) + [["order", o] for o in os_]
            e["values"] = list(e.get("values", [])) + [1 if os_ else 0]
        elif k == "order_fought":
            v = e["values"]
            e["values"] = list(v) + [f4.clause_of(v[1], v[2])]
        elif k == "guild_founded":
            v = e["values"]
            oy = occ_year(d, e) if v[4] else None
            e["values"] = list(v) + [f4.opener_of(v[4], oy if oy is not None else 0, e["year"])]
        elif k == "vassal_rebelled" and e["values"][0] == 3 and not any(
                ev[x]["kind"] == "disposition_turned" and ev[x]["values"][2] == 0 for x in e.get("causes", [])):
            # FA-05 13 V14 (tightened; integration): H25's motive-3 rebellion cites e1395, a turn into wariness
            # (change 2) of goblins and orcs, not a turn into hatred, and the fixture holds no such turn of the two
            # races; at 0.42.0 it is a rebellion of long chafing (motive 0) citing its submission only.
            e["values"] = [0] + list(e["values"][1:])
            e["causes"] = [x for x in e.get("causes", []) if ev[x]["kind"] != "disposition_turned"]


def era042(x, d):
    """The additions of the docstring (each in 9999, after H30's)."""
    t = d["tables"]
    ev = {q["id"]: q for q in d["event"]}
    fac = {f[1]: f[0] for f in t["faction"]}
    fa24, fa29 = fac["The Sworn Band of the Iron Gate"], fac["The Sworn of the Last Stand"]
    b2035 = next(q for q in d["event"] if q["kind"] == "battle" and q["year"] == Y and len(q.get("causes", [])) == 3)
    wars_c3 = sorted({w for q in d["event"] if q["kind"] == "order_fought" and _one(q, "civilization") == 3
                      for w in ev[q["causes"][0]].get("causes", []) if ev[w]["kind"] == "war_declared"} | {1921})
    used = {(_one(q, "order"), next(w for w in ev[q["causes"][0]].get("causes", []) if ev[w]["kind"] == "war_declared"))
            for q in d["event"] if q["kind"] == "order_fought"}
    have = {f4.clause_of(q["values"][1], q["values"][2]) for q in d["event"] if q["kind"] == "order_fought"}
    pairs = [(o, w) for o in (fa24, fa29) for w in wars_c3 if (o, w) not in used]
    tries = 0
    while not {1, 2, 3} <= have and pairs and tries < 12:
        tries += 1
        o, w = pairs[0]
        enemy = next(_one(ev[w], r) for r in ("attacker", "defender") if _one(ev[w], r) != 3)
        b = x.b.add("battle", Y, (("winner", 3), ("loser", enemy)), (12, 40, 0), (w,), region=b2035["region"])
        ev[b] = next(q for q in d["event"] if q["id"] == b)
        cl = f4.clause_of(1, f4.telling_pair(o, b))
        if cl in have:
            continue   # a battle with no 137 (no order part mattered); the next battle id gives another telling
        pairs.pop(0)
        e = x.fought041(o, 3, enemy, b, 1, 1, 0, 150)
        q = next(q for q in d["event"] if q["id"] == e)
        q["values"] = list(q["values"]) + [cl]
        have.add(cl)
    # 6 items 5 and 6: a bond with one tribute, two rebellions ended by a truce and by search_abandoned
    # two open bonds of H24 (reading T-9): the first with no tribute gains one tribute of one person and a rebellion
    # ended by a truce; the other a rebellion ended by search_abandoned (one relation row per pair and year)
    bonds = [(r[1], r[3], r[7]) for r in sorted(t["relation"], key=lambda r: (r[1], r[3]))
             if r[4] == "vassal" and r[6] == -1]
    untaxed = [b for b in bonds if not any(q["kind"] == "vassal_tribute" and b[2] in q.get("causes", [])
                                          for q in d["event"])]
    assert untaxed and len(bonds) >= 2, bonds
    v, o, bond = untaxed[0]
    v2, o2, bond2 = next(b for b in bonds if b != untaxed[0])
    x.b.tribute(v, o, Y, 1, 1, bond)
    _r1, wd1 = x.b.rebel(v, o, Y, 0, bond)
    x.b.end(wd1, "truce", Y, v, o)
    _r2, wd2 = x.b.rebel(v2, o2, Y, 0, bond2)
    sa = x.b.add("search_abandoned", Y, (("searcher", v2), ("hidden", o2)), (0,), (wd2,), region=h24.CAP_REGION[o2])
    x.b.close_rel(v2, o2, "war", Y, sa)
    x.b.open_rel(v2, o2, "peace", Y, sa)
    # 5.2: a 133 with how 2 (by word) when H28 has none: a guild opens a chapter in a standing town of a live realm
    # where it has none (no `from`, link 0)
    if not any(q["kind"] == "chapter_opened" and q["values"][0] == 2 for q in d["event"]):
        guilds = sorted(f[0] for f in t["faction"] if f[2] == 2)
        open_ch = {(r[1], r[3]) for r in t["relation"] if r[4] == "chapter" and r[6] == -1}
        live = {c[0] for c in t["civilization"] if c[8] in (-1, None)}
        towns = sorted(u[0] for u in t["settlement"] if u[8] in live and u[10] == 1)
        g, u = next((g, u) for g in guilds for u in towns if (g, u) not in open_ch)
        c = next(r[8] for r in t["settlement"] if r[0] == u)
        e = x.b.add("chapter_opened", Y, (("guild", g), ("civilization", c), ("settlement", u)),
                    (2, 0, (g + u) % 3), (next(r[7] for r in t["civilization"] if r[0] == c),),
                    region=next(r[4] for r in t["settlement"] if r[0] == u), settlement=u)
        t["relation"].append([f3.FACTION, g, f3.SETTLEMENT, u, "chapter", Y, -1, e, 0])
    return dict(bond=bond, vassal=v, overlord=o, truce_war=wd1, search=sa, vassal2=v2, overlord2=o2)


def build():
    import fa_04_h29_fixture as h29
    h30.Era = Era31 if h30.Era is not Era31 else h30.Era
    f3.use_038()
    d, keyof = h30.build()          # H30 with H29's 137s re-pointed (Era31.fought)
    f4.use_042()
    catalogue_042(d)
    fresh = fresh_occasion(d)
    patch_values(d)
    x = Era31(d)
    x.seat = {}
    info = era042(x, d)
    t = d["tables"]
    t["relation"].sort(key=lambda r: (r[0], r[1], r[2], r[3], r[4].encode(), r[5]))
    keyof = {i + 1: k["key"] for i, k in enumerate(d["kind"])}
    del h29
    info["fresh"] = fresh
    return d, keyof, info


def write(d, path):
    text = h24.dump(d).split("\n", 4)
    head = ["# FA-05 16.2 item 5: H31 (format v22, schema 20). Generated by fa_05_h31_fixture.py from H30",
            "# (fa_04a_h30_fixture.py) with the 0.42.0 catalogue (12: battles' order role and ordered, 132 opener, 137",
            "# clause; the templates of 2.2 and 5) and the FA-05 era in 9999 (137s in their battles' year, battles naming",
            "# orders, a 137 of each clause, openers, a one-tribute bond and two rebellions that came to nothing)."]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(head + [text[4]]))


def expected(d, info):
    import p3_report_reference as prr
    prr.use_version("0.42.0")
    dd = copy.deepcopy(d)
    prr.write_fixture.__globals__["load_fixture"] = lambda n: dd if n == NAME else h26.prr_load(n)
    db = prr.fixture_db(NAME)
    w = prr.load_world(db)
    rep = {lv: prr.report(w, lv).decode("latin-1").split("\n") for lv in ("full", "summary")}
    res = f4.rows_of_db(db)
    rw = f4.Rows(res)
    bad = f4.reader_problems(rw) + f4.violations_042(rw, dict(f4.shipped(), late_window=0, hunt_seat_only=0)) + \
        f3.reader_problems(rw)
    for k, v in (("chapter_opened", 2), ("guild_house_moved", 2)):
        if not any(rw.val(e, "how") == v for e in rw.of(k)):
            bad.append("no %s with how %d" % (k, v))
    out = []
    for lv in ("full", "summary"):
        ls = rep[lv]
        out.append("%s %s" % (lv, ls[0]))
        if ls[0] != f4.HEADER:
            bad.append("header %s" % ls[0])
        i = ls.index("[orders]")
        j = next(k for k in range(i + 1, len(ls)) if not ls[k] or ls[k].startswith("["))
        out += ["%s %s" % (lv, ln) for ln in ls[i:j]]
        out += ["%s %s" % (lv, ln) for ln in ls if ln.startswith("  orders:")]
    for ln in rep["full"]:
        if ln.startswith("faith_summary_pinned = ") or ln.startswith("order_summary_pinned = "):
            out.append("full %s" % ln)
    vn, on = rw.civ[info["vassal"]][1], rw.civ[info["overlord"]][1]
    out.append("contains full ; tribute 1 time, 1 person")
    pcr = __import__("p3_conflict_reference")
    out.append("contains full The rebellion came to nothing; %s remained a vassal of %s." % (pcr.mid(vn), pcr.mid(on)))
    out.append("contains full The rebellion came to nothing; %s remained a vassal of %s." % (
        pcr.mid(rw.civ[info["vassal2"]][1]), pcr.mid(rw.civ[info["overlord2"]][1])))
    out.append("absent full tribute 1 times")
    out.append("absent full was heard of by word")
    out.append("absent full and was disbanded")
    for e in prr.faith_pins(w):
        out.append("pinned %d" % e)
    for e in f4.summary_pins(rw):
        out.append("pinned %d" % e)
    # chronicle sentences of the FA-05 kinds, as the reference renders them from the fixture's catalogue
    want = set(BATTLE_KEYS) | {"order_fought", "guild_founded", "chapter_opened", "guild_house_moved",
                                "order_seat_lost", "order_bereft"}
    shown = 0
    for e in w.t["event"]:
        if w.kind_key[e[3]] not in want:
            continue
        if w.kind_key[e[3]] in BATTLE_KEYS and not rw.val(e[0], "ordered"):
            continue
        if w.kind_key[e[3]] == "chapter_opened" and rw.val(e[0], "how") != 2:
            continue
        s = w.sentence(e[0]).split(": ", 1)[-1]
        out.append("contains full %s" % s)
        shown += 1
    for lv in ("full", "summary"):
        for ln in [x for x in out if x.startswith(lv + " ") or x.startswith("contains " + lv + " ")]:
            text = ln.split(" ", 2)[-1] if ln.startswith("contains") else ln.split(" ", 1)[1]
            if not any(text in r for r in rep[lv]):
                bad.append("reference report lacks: %s" % ln)
    return out, bad, rw


def main(_argv):
    import p3_report_reference as prr
    h26.prr_load = prr.load_fixture
    d, keyof, info = build()
    path = os.path.join(DIR, NAME + ".toml")
    write(d, path)
    with open(path, "rb") as f:
        assert tomllib.load(f) == d
    out, bad, rw = expected(d, info)
    for b in bad:
        print("PROBLEM %s: %s" % (NAME, b))
    exp = os.path.join(DIR, NAME + ".expected.txt")
    with open(exp, "w", newline="\n") as f:
        f.write("# FA-05 16.2 item 5: lines the v22 report of H31 (h31-v22.toml) must contain, `<level> <line>`;\n"
                "# `contains <level> <text>`: a line of that level contains the text; `absent <level> <text>`: no line\n"
                "# does; `pinned <id>`: an event the summary shows (6 items 3, 4). Written by\n"
                "# worldgen/tests/reference/fa_05_h31_fixture.py from p3_report_reference.py at 0.42.0 and\n"
                "# fa_04_orders_reference.py (use_042) on the fixture (never C++ output).\n")
        f.write("\n".join(out) + "\n")
    clauses = sorted({rw.val(e, "clause") for e in rw.of("order_fought")})
    openers = sorted({rw.val(e, "opener") for e in rw.of("guild_founded")})
    print("wrote %s (%d events) and %s (%d lines); %d problems; clauses %s; openers %s; info %s" % (
        path, len(d["event"]), exp, len(out), len(bad), clauses, openers, info))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
