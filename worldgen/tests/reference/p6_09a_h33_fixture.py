#!/usr/bin/env python3
"""Fixture H33 (P6-09a 20.3: `h33-v24.toml`, history report format v24, schema 36).

    python3 -B worldgen/tests/reference/p6_09a_h33_fixture.py            writes the fixture and its expected lines
    python3 -B worldgen/tests/reference/p6_09a_h33_fixture.py --check    compares with the files, writes nothing

H32 (p6_02_h32_fixture.py) with the 0.61.0 catalogue of 8.1 (kind 149 `monster_moved`; the values `floor` on 44,
`curse` on 48 and `maimed` on 51; the templates of 8.2), the four monster kinds of 4.2 as ids 10 to 13 (6.1) and a
short era in the last year, 9999, written by hand from the rules of 6:

- a hydra (m36) that appears by the floor (6.8: `floor` 1), raids Gnaz-Kax Pit and is driven off maimed (6.5);
- a griffin (m37) that appears in region 14, raids Beesnox, is driven off and moves to a new lair in region 5 (6.6:
  a 149, the old lair ended with code 10);
- a hag (m38) whose raid on Gnagdruz Hole lays a wasting of 40 years (6.7: `curse` 40).

The expected lines come from p3_report_reference.py at 0.61.0 (never C++ output); the rows pass the reader checks
N1 to N8 of p5_02_monsters_reference.myth_reader_problems.
"""
import copy
import os
import sys
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fa_01_h24_fixture as h24  # noqa: E402
import fa_02_h26_fixture as h26  # noqa: E402
import p5_02_monsters_reference as m5  # noqa: E402
import p6_02_h32_fixture as h32  # noqa: E402
import p6_09a_serve as s9  # noqa: E402

DIR = h24.DIR
NAME = "h33-v24"
YEAR = 9999
# monster_kind rows (P5-02 11.2: id, key, name, noun, grouped, wake, might, raid phrases joined by `|`)
KIND_ORDER = ("griffin", "hag", "hydra", "lake_serpent")   # 6.1: ids 10 to 13


def catalogue_061(d):
    ks = d["kind"]
    assert len(ks) == 148, len(ks)
    for kid, key, seq, vk, _lo, _hi in m5.APPENDED_061:
        k = ks[kid - 1]
        assert k["key"] == key and len(k["values"]) == seq - 1, (key, k["values"])
        k["values"] = list(k["values"]) + [vk]
    for key in ("monster_raid", "monster_driven_off"):
        k = next(x for x in ks if x["key"] == key)
        k["template"] = m5.template_061(key, k["template"])
    for e in d["event"]:   # a fixture event lists every value of its kind; a 0 of the three has no row (8.1)
        if e["kind"] in ("monster_appeared", "monster_raid", "monster_driven_off"):
            e["values"] = list(e.get("values", [])) + [0] * sum(1 for a in m5.APPENDED_061 if a[1] == e["kind"])
    kid, key, ru, su, roles, vals = m5.KIND_149
    ks.append(dict(key=key, caused=1, region_use=ru, settlement_use=su, salience=m5.SALIENCE_149,
                   template=m5.TEMPLATE_149, roles=[[r[0], r[1], r[2], r[3]] for r in roles],
                   values=[v[0] for v in vals]))
    t = d["tables"]
    assert [r[0] for r in t["monster_kind"]] == list(range(1, 10))
    for i, key in enumerate(KIND_ORDER):
        k = s9.SHIPPED_KINDS[key]
        t["monster_kind"].append([10 + i, key, k[0], k[1], 0, 1, k[6], "|".join(k[19])])   # k[6]: might
    # lead rulings L-A13 and L-A18: each of the four sets a field of 4.1 (4.2's last table), so all four are new
    assert all(any(v != a for v, a in zip(s9.SHIPPED_MYTH[key], m5.MYTH_ABSENT.values())) for key in KIND_ORDER)
    d["meta"]["monster_new_kinds"] = ",".join(str(10 + i) for i in range(len(KIND_ORDER)))


def era(d):
    b = h24.Builder(d)
    t = d["tables"]
    sid = max(s[0] for s in t["site"])
    mid = max(m[0] for m in t["monster"])
    kid = {r[1]: r[0] for r in t["monster_kind"]}
    info = {}

    def lair(name, region, x, y, monster, ev):
        nonlocal sid
        sid += 1
        # id, name, kind, region, x, y, settlement, founder, monster, origin_year, origin_event, ended_year,
        # ending_event, ending
        t["site"].append([sid, name, 1, region, x, y, 0, 0, monster, YEAR, ev, -1, 0, 0])
        return sid

    def appear(name, kind, lair_name, region, x, y, floor=False):
        nonlocal mid
        mid += 1
        s = sid + 1
        e = b.add("monster_appeared", YEAR, (("monster", mid), ("lair", s)), (1 if floor else 0,), (), region=region)
        lair(lair_name, region, x, y, mid, e)
        # id, name, kind, lair_site, born, born_event, died, death_event, slayer, status, hoard
        t["monster"].append([mid, name, kid[kind], s, YEAR, e, -1, 0, 0, 1, 0])
        return mid, s, e

    def raid(m, civ, settlement, region, dead, cause, curse=0):
        return b.add("monster_raid", YEAR, (("monster", m), ("civilization", civ)),
                     (dead, 0, curse), (cause,), region=region, settlement=settlement)

    def driven(m, civ, region, cause, maimed=False, moved=False):
        # critic round 10.5: `moved` 1 on the driving off that the monster_moved directly follows
        e = b.add("monster_driven_off", YEAR, (("monster", m), ("civilization", civ)),
                  (1 if maimed else 0, 1 if moved else 0),
                  (cause,), region=region)
        next(x for x in t["monster"] if x[0] == m)[9] = 2   # asleep (P5-02 6.4.2)
        return e

    # 6.8, 6.5: the hydra, by the floor (no monster of a new kind before it), driven off maimed by c3
    m, s, e = appear("Zog the Many-Headed", "hydra", "The Mire of Zog", 14, 120, 140, floor=True)
    r = raid(m, 3, 9, 5, 44, e)
    info["hydra"] = dict(monster=m, lair=s, appeared=e, raid=r, driven=driven(m, 3, 14, r, maimed=True))
    # 6.6: the griffin; region 5 is one hop from 14 and holds no open lair
    m, s, e = appear("Aruth Goldwing", "griffin", "Aruth's Aerie", 14, 126, 151)
    r = raid(m, 3, 10, 5, 9, e)
    dr = driven(m, 3, 14, r, moved=True)
    s2 = sid + 1
    mv = b.add("monster_moved", YEAR, (("monster", m), ("lair", s2), ("former", s)), (), (dr,), region=5)
    lair("The High Nest of Aruth", 5, 100, 50, m, mv)
    old = next(x for x in t["site"] if x[0] == s)
    old[11], old[12], old[13] = YEAR, mv, m5.END_ROAMED
    next(x for x in t["monster"] if x[0] == m)[3] = s2
    info["griffin"] = dict(monster=m, former=s, lair=s2, appeared=e, raid=r, driven=dr, moved=mv)
    # 6.7: the hag in region 18, a wasting of 40 years on its own region
    m, s, e = appear("Old Mother Brun", "hag", "The Black Hearth of Brun", 18, 136, 148)
    info["hag"] = dict(monster=m, lair=s, appeared=e, raid=raid(m, 2, 2, 18, 12, e, curse=40))
    return info


def build():
    d, _keyof, _info = h32.build()
    catalogue_061(d)
    info = era(d)
    return d, {i + 1: k["key"] for i, k in enumerate(d["kind"])}, info


def text_of(d):
    body = h24.dump(d).split("\n", 4)
    head = ["# P6-09a 20.3: H33 (format v24, schema 36). Generated by p6_09a_h33_fixture.py from H32",
            "# (p6_02_h32_fixture.py) with the 0.61.0 catalogue (8.1: kind 149, floor on 44, curse on 48, maimed and moved on 51;",
            "# the templates of 8.2), the monster kinds 10 to 13 of 4.2 and an era in 9999: a hydra by the floor,",
            "# driven off maimed; a griffin driven off and moved to a new lair; a hag's raid that lays a wasting."]
    return "\n".join(head + [body[4]])


def expected(d, info):
    import p3_report_reference as prr
    prr.use_version("0.61.0")
    dd = copy.deepcopy(d)
    prr.write_fixture.__globals__["load_fixture"] = lambda n: dd if n == NAME else h26.prr_load(n)
    db = prr.fixture_db(NAME)
    w = prr.load_world(db)
    rep = {lv: prr.report(w, lv).decode("latin-1").split("\n") for lv in ("full", "summary")}
    import fa_04_orders_reference as f4
    res = f4.rows_of_db(db)
    bad = ["reader %s" % x for x in m5.myth_reader_problems(res)]
    out = []
    mine = {v["monster"] for v in info.values()}
    lairs = {v["lair"] for v in info.values()} | {info["griffin"]["former"]}
    for lv in ("full", "summary"):
        ls = rep[lv]
        out.append("%s %s" % (lv, ls[0]))
        if ls[0] != "# worldgen history v24":
            bad.append("header %s" % ls[0])
    full = rep["full"]
    got = [ln for ln in full if ln.startswith("  m") and ln[3:].split(" ", 1)[0].isdigit() and
           int(ln[3:].split(" ", 1)[0]) in mine]
    if len(got) != 3:
        bad.append("monster lines %d" % len(got))
    out += ["full %s" % ln for ln in got]
    sl = [ln for ln in full if ln.startswith("  si") and ln[4:].split(" ", 1)[0].isdigit() and
          int(ln[4:].split(" ", 1)[0]) in lairs]
    if len(sl) != 4:
        bad.append("site lines %d" % len(sl))
    out += ["full %s" % ln for ln in sl]
    st = [ln for ln in full if ln.split(" = ")[0] in m5.STATS_061]
    if [ln.split(" = ")[0] for ln in st] != list(m5.STATS_061) or full[-len(st) - 1:-1] != st and full[-len(st):] != st:
        bad.append("stats %s" % st)
    out += ["full %s" % ln for ln in st]
    ids = sorted(x for v in info.values() for k, x in v.items() if k not in ("monster", "lair", "former"))
    for e in ids:
        out.append("contains full %s" % w.sentence(e).split(": ", 1)[-1])
    for ln in out:
        lv = ln.split(" ")[1] if ln.startswith("contains") else ln.split(" ")[0]
        text = ln.split(" ", 2)[-1] if ln.startswith("contains") else ln.split(" ", 1)[1]
        if not any(text in r for r in rep[lv]):
            bad.append("reference report lacks: %s" % ln)
    return out, bad, rep


EXPECTED_HEAD = (
    "# P6-09a 20.3: lines the v24 report of H33 (h33-v24.toml) must contain, `<level> <line>`;\n"
    "# `contains <level> <text>`: a line of that level contains the text. Written by\n"
    "# worldgen/tests/reference/p6_09a_h33_fixture.py from p3_report_reference.py at 0.61.0 on the fixture\n"
    "# (never C++ output).\n")


def main(argv):
    import p3_report_reference as prr
    h26.prr_load = prr.load_fixture
    d, _keyof, info = build()
    text = text_of(d)
    assert tomllib.loads(text) == d
    out, bad, _rep = expected(d, info)
    exp = EXPECTED_HEAD + "\n".join(out) + "\n"
    path, epath = os.path.join(DIR, NAME + ".toml"), os.path.join(DIR, NAME + ".expected.txt")
    if "--check" in argv:
        for p, want in ((path, text), (epath, exp)):
            with open(p, encoding="utf-8", newline="") as f:
                if f.read() != want:
                    bad.append("%s differs from the reference" % p)
    else:
        for p, want in ((path, text), (epath, exp)):
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write(want)
    for x in bad:
        print("PROBLEM %s: %s" % (NAME, x))
    print("%s: %d events, %d expected lines, %d problems; info %s" % (NAME, len(d["event"]), len(out), len(bad), info))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
