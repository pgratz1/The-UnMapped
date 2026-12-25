#!/usr/bin/env python3
"""P6-09a guard census (spec docs/specs/p6-09a-named-monsters.md, section 19): the measurements that the stage
compares against its base. The same script measures the base (generator 0.60.0) and the stage's worlds, so that
both sides use one definition. Python 3, standard library only. It writes nothing into the source tree.

    p6_09a_guards.py world --cli CLI --data DATA --seed S --dir DIR [--map-size 1024] [--keep-db]
        generate one default world, read it and write DIR/<S>.json (the per-world line), DIR/<S>.report.txt (the
        world report) and DIR/<S>.stats.txt (the [stats] block of the full history report). The world file and the
        history reports are deleted unless --keep-db is given. A failure writes DIR/<S>.FAILED.
    p6_09a_guards.py table --dir DIR [--a 0-99] [--b 100-199]
        the table of section 19 over the per-world lines of DIR, as markdown, A | B | pooled. --lists first prints
        the floor worlds with their kind, the worlds below four kinds and the serpents with no raid.
    p6_09a_guards.py nm --db WORLD
        the NM measurements of one world file, as JSON.

Definitions (each is what the table's row means):
  T16            battles (kinds battle, battle_at_pass) that repeat an earlier battle of the world in their realm
                 participants and every stored value, per thousand battles (the measure of the P6-02 calibration)
  lair_former    an open lair (site kind 1, ended_year null) on a settlement's cell record (site.settlement set)
  ghost          settlements with ending 3, 4 or 5 (plague, famine, left; P5-02 8.3)
  free regions   stats `regions` minus `regions_held`
  findables      the world report's `findable_prizes`
  friendly       creature places of a creature kind whose `quest` is above 0
  new kinds      the monster kinds griffin, hag, hydra and lake_serpent (NM rows; absent at 0.60.0, where the rows read 0)
  floor kind     the kind of the monster of the one `monster_appeared` with the value `floor` (NM3)
  levy slaying   a hydra whose death event is a `monster_slain` (NM5; must be 0)
  wasting years  a `monster_raid` with the value `curse` = n in year Y lays a wasting on its region for the years
                 Y to Y + n - 1; "regions under a wasting" is the most regions so covered in one year (NM7)
  hunt ending    an ended hag of status 3 (slain, by a levy or a hero), against status 4 (died of age) (NM7)
  shore raid     a serpent's raid whose settlement has a `water` = 2 cell within prey_shore_cells (16) cells (Chebyshev) (NM8)
  fallback lair  a lair of a new kind made by an appearance or a move (origin event 44 or 149) whose cell is not in
                 its kind's candidate set as the layers show it: hag and hydra off their `lair_biomes`, the serpent
                 not on a land cell with a 4-neighbour of `water` = 2 (NM9; the griffin's set is every free cell)
  kind events    events naming a monster of the kind in the role `monster`
"""
import json
import os
import re
import sqlite3
import statistics
import subprocess
import sys
import time

KIN = ("hydra", "griffin", "fen_hag", "lake_serpent")
NEW = ("griffin", "hag", "hydra", "lake_serpent")
LAIR_BIOMES = {"hag": ("wet_woodland", "fen", "marsh", "temperate_forest"), "hydra": ("fen", "marsh")}
# The shipped prey_shore_cells; P6_09A_SHORE_CELLS overrides it for a sweep on another value.
SHORE_CELLS = int(os.environ.get("P6_09A_SHORE_CELLS", "16"))


def nm_rows(c, db):
    """The NM measurements of one world (section 19.1), as a dict."""
    here = os.path.dirname(os.path.abspath(__file__))
    sys.path.insert(0, os.path.join(here, "..", "..", "worldgen", "tests", "reference"))
    import p0_world_check as pw
    q = lambda s, *a: c.execute(s, a).fetchall()
    kid = {k: i for i, k in q("select id, key from event_kind")}
    mk = {i: k for i, k in q("select id, key from monster_kind")}
    mons = {i: (mk[k], st, hoard, de, died) for i, k, st, hoard, de, died in
            q("select id, kind, status, hoard, death_event, died from monster")}
    ekind = dict(q("select id, kind from event"))
    out = {"rows": {k: 0 for k in NEW}, "alive": {k: 0 for k in NEW}, "events": {k: 0 for k in NEW},
           "raids": {k: 0 for k in NEW}}
    for i, (k, st, hoard, de, died) in mons.items():
        if k in NEW:
            out["rows"][k] += 1
            out["alive"][k] += st in (1, 2)
    mon_of = {}
    for e, m in q("select p.event, p.entity_id from event_participant p join event e on e.id = p.event join event_kind_role r "
                  "on r.kind = e.kind and r.seq = p.role where p.entity_type = 8 and r.role = 'monster' order by p.event"):
        mon_of[e] = m
        k = mons[m][0]
        if k in NEW:
            out["events"][k] += 1
            out["raids"][k] += ekind[e] == kid["monster_raid"]
    vseq = lambda kind, key: (q("select seq from event_kind_value where kind = ? and key = ?", kid[kind], key) or [(None,)])[0][0]
    fl = vseq("monster_appeared", "floor")
    fe = q("select e.id from event e join event_value v on v.event = e.id where e.kind = ? and v.seq = ? and v.value = 1",
           kid["monster_appeared"], fl) if fl else []
    out["floor_kind"] = mons[mon_of[fe[0][0]]][0] if fe else ""
    out["floor_events"] = len(fe)
    out["hydra_levy_slain"] = sum(1 for k, st, h, de, d in mons.values() if k == "hydra" and de and ekind[de] == kid["monster_slain"])
    out["hydra_hero_slain"] = sum(1 for k, st, h, de, d in mons.values() if k == "hydra" and de and ekind[de] == kid["monster_slain_by_hero"])
    ms = vseq("monster_driven_off", "maimed")
    out["maimed"] = q("select count(*) from event e join event_value v on v.event = e.id where e.kind = ? and v.seq = ? and v.value = 1",
                      kid["monster_driven_off"], ms)[0][0] if ms else 0
    moves = {}
    if "monster_moved" in kid:
        for e, in q("select id from event where kind = ?", kid["monster_moved"]):
            moves[mon_of[e]] = moves.get(mon_of[e], 0) + 1
    out["moves"], out["moves_max"] = sum(moves.values()), max(moves.values(), default=0)
    out["moved_kinds"] = sorted({mons[m][0] for m in moves})
    out["griffin_hoard"] = sum(1 for k, st, h, de, d in mons.values() if k == "griffin" and h > 0)
    out["hag_ended"] = sum(1 for k, st, h, de, d in mons.values() if k == "hag" and st in (3, 4))
    out["hag_hunted"] = sum(1 for k, st, h, de, d in mons.values() if k == "hag" and st == 3)
    cs = vseq("monster_raid", "curse")
    was = q("select e.year, e.region, v.value from event e join event_value v on v.event = e.id where e.kind = ? and v.seq = ? "
            "and v.value > 0 order by e.id", kid["monster_raid"], cs) if cs else []
    out["wastings"] = len(was)
    most = 0
    for y0 in sorted({y for y, r, n in was}):
        most = max(most, len({r for y, r, n in was if y <= y0 < y + n}))
    out["wasting_regions_max"] = most
    need = [k for k in ("hag", "hydra", "lake_serpent") if out["rows"][k]]
    lay = {}
    if need:
        want = ("water", "biome") if ("hag" in need or "hydra" in need) else ("water",)
        for name, data in q("select name, data from layer where name in (%s)" % ",".join("'%s'" % x for x in want)):
            t, codec, w, h, values = pw.decode_blob(bytes(data))
            lay[name], n = values, w
    bio = dict(q("select key, id from biome"))
    fallback = lairs = 0
    for sid, x, y, m, oe in q("select id, x, y, monster, origin_event from site where kind = 1 and monster > 0"):
        k = mons[m][0]
        if k not in NEW or ekind.get(oe) not in (kid["monster_appeared"], kid.get("monster_moved")):
            continue
        lairs += 1
        if k in LAIR_BIOMES:
            fallback += lay["biome"][y * n + x] not in [bio[b] for b in LAIR_BIOMES[k]]
        elif k == "lake_serpent":
            wat = lay["water"]
            fallback += not (wat[y * n + x] == 0 and (
                (x > 0 and wat[y * n + x - 1] == 2) or (x + 1 < n and wat[y * n + x + 1] == 2) or
                (y > 0 and wat[(y - 1) * n + x] == 2) or (y + 1 < n and wat[(y + 1) * n + x] == 2)))
    out["new_lairs"], out["new_lairs_fallback"] = lairs, fallback
    raided, off = {}, 0
    if out["rows"]["lake_serpent"]:
        wat = lay["water"]
        for e, sx, sy in q("select e.id, s.x, s.y from event e join settlement s on s.id = e.settlement where e.kind = ?", kid["monster_raid"]):
            m = mon_of[e]
            if mons[m][0] != "lake_serpent":
                continue
            raided[m] = raided.get(m, 0) + 1
            near = any(wat[yy * n + xx] == 2 for yy in range(max(0, sy - SHORE_CELLS), min(n - 1, sy + SHORE_CELLS) + 1)
                       for xx in range(max(0, sx - SHORE_CELLS), min(n - 1, sx + SHORE_CELLS) + 1))
            off += not near
    out["serpent_raiders"], out["serpent_raids_off_shore"] = len(raided), off
    return out


def opt(argv, name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


def kv_lines(path, block_names):
    """key = value lines of a report file, as {block.key: value} (block_names None: every block)."""
    out, block = {}, ""
    with open(path, encoding="utf-8") as f:
        for ln in f:
            ln = ln.rstrip("\n")
            if ln.startswith("[") and ln.endswith("]"):
                block = ln[1:-1]
                continue
            m = re.match(r"^([a-z0-9_.]+) = (.*)$", ln)
            if m and (block_names is None or block in block_names):
                out[block + "." + m.group(1)] = m.group(2)
    return out


def world(argv):
    cli, data, seed, d = opt(argv, "--cli"), opt(argv, "--data"), opt(argv, "--seed"), opt(argv, "--dir")
    size = opt(argv, "--map-size", "1024")
    extra = argv[argv.index("--") + 1:] if "--" in argv else []
    os.makedirs(d, exist_ok=True)
    p = lambda ext: os.path.join(d, "%s.%s" % (seed, ext))
    if os.path.exists(p("json")):
        return 0
    db = p("db")
    for x in (db, p("FAILED")):
        if os.path.exists(x):
            os.remove(x)
    m = {"seed": int(seed)}
    try:
        t0, c0 = time.monotonic(), os.times()
        subprocess.run([cli, "generate", "--seed", seed, "--map-size", size, "--data", data, "--out", db] + extra,
                       check=True, capture_output=True)
        c1 = os.times()
        m["wall"] = round(time.monotonic() - t0, 2)
        m["cpu"] = round((c1.children_user - c0.children_user) + (c1.children_system - c0.children_system), 2)
        m["file_bytes"] = os.path.getsize(db)
        subprocess.run([cli, "report", "--db", db, "--out", p("report.txt"), "--force"], check=True, capture_output=True)
        for lv in ("full", "summary"):
            subprocess.run([cli, "report", "--db", db, "--history", "--level", lv, "--out", p(lv + ".txt"), "--force"],
                           check=True, capture_output=True)
    except subprocess.CalledProcessError as e:
        with open(p("FAILED"), "w") as f:
            f.write("%s\nexit %s\n%s\n" % (" ".join(e.cmd), e.returncode, (e.stderr or b"").decode("utf-8", "replace")[-2000:]))
        return 0
    with open(p("summary.txt"), encoding="utf-8") as f:
        m["summary_lines"] = sum(1 for _ in f)
    with open(p("full.txt"), encoding="utf-8") as f, open(p("stats.txt"), "w", encoding="utf-8") as g:
        on = False
        for ln in f:
            if ln.startswith("["):
                on = ln.startswith("[stats]")
            if on:
                g.write(ln)
    m["stats"] = {k.split(".", 1)[1]: v for k, v in kv_lines(p("stats.txt"), None).items()}
    m["report"] = kv_lines(p("report.txt"), ("history", "routes", "derived_sites", "land_marks", "spellbooks", "chronicles",
                                             "quest_hooks", "plans", "moods", "creatures", "structures"))
    c = sqlite3.connect("file:%s?mode=ro" % db, uri=True)
    q = lambda s, *a: c.execute(s, a).fetchall()
    m["meta"] = {k: v for k, v in q("select key, value from meta where key in ('generator_version','schema_version',"
                                    "'structures.great','creatures.kin_removed','prizes.floor_applied','hooks.floor_added',"
                                    "'creatures.floor_added','moods.corrupt_floor_added','structures.hold_floored')")}
    m["monsters_by_kind"] = {k: n for k, n in q("select k.key, count(*) from monster m join monster_kind k on k.id = m.kind group by k.id order by k.id")}
    m["monsters_alive_by_kind"] = {k: n for k, n in q("select k.key, count(*) from monster m join monster_kind k on k.id = m.kind where m.died is null group by k.id order by k.id")}
    m["monster_status"] = {str(k): n for k, n in q("select status, count(*) from monster group by status")}
    m["monster_slain_by"] = {str(k): n for k, n in q("select slain_by, count(*) from monster group by slain_by")}
    m["monster_rows"] = q("select count(*) from monster")[0][0]
    m["lair_former"] = q("select count(*) from site where kind = 1 and ended_year is null and settlement is not null and settlement > 0")[0][0]
    m["lairs_open"] = q("select count(*) from site where kind = 1 and ended_year is null")[0][0]
    m["settlement_endings"] = {str(k): n for k, n in q("select ending, count(*) from settlement where ruined_year is not null group by ending")}
    m["hooks"] = q("select count(*) from quest_hook")[0][0]
    m["hook_templates"] = q("select count(distinct template) from quest_hook")[0][0]
    m["creature_places"] = q("select count(*) from creature_place")[0][0]
    m["creature_kinds"] = q("select count(distinct kind) from creature_place")[0][0]
    fr = q("select p.region from creature_place p join creature_kind k on k.id = p.kind where k.quest > 0")
    m["friendly_places"], m["friendly_regions"] = len(fr), len({r for r, in fr})
    m["kin_places"] = {k: n for k, n in q("select k.key, count(*) from creature_place p join creature_kind k on k.id = p.kind "
                                          "where k.key in (%s) group by k.id" % ",".join("'%s'" % x for x in KIN))}
    m["moods"] = {str(k): n for k, n in q("select mood, count(*) from land_mood group by mood")}
    m["dungeons"] = q("select count(*) from dungeon")[0][0]
    m["dungeons_content"] = q("select count(*) from dungeon where inhabitant_type > 0 or goal_type > 0")[0][0]
    m["dens_by_tenant"] = {str(k): n for k, n in q("select d.inhabitant_type, count(*) from derived_site s join dungeon d on d.site = s.id where s.kind = 16 group by d.inhabitant_type")}
    m["great"] = q("select count(*) from structure where great > 0")[0][0]
    m["prizes_by_kind"] = {str(k): n for k, n in q("select kind, count(*) from dungeon_prize group by kind")}
    kid = {k: i for i, k in q("select id, key from event_kind")}
    m["hunt_orders"] = q("select count(*) from faction where kind = 3 and subkind = 6")[0][0]
    m["orders"] = q("select count(*) from faction where kind = 3")[0][0]
    m["raids"] = q("select count(*) from event where kind = ?", kid["monster_raid"])[0][0]
    m["overruns"] = q("select count(*) from event where kind = ?", kid["settlement_overrun"])[0][0]
    m["holds_lost"] = q("select count(*) from event where kind = ?", kid["hold_lost"])[0][0]
    parts, vals = {}, {}
    bk = "%d,%d" % (kid["battle"], kid["battle_at_pass"])
    for e, r, i in q("select p.event, p.role, p.entity_id from event_participant p join event e on e.id = p.event "
                     "where e.kind in (%s) and p.entity_type = 3 order by p.event, p.role, p.entity_id" % bk):
        parts.setdefault(e, []).append((r, i))
    for e, s, v in q("select v.event, v.seq, v.value from event_value v join event e on e.id = v.event where e.kind in (%s) order by v.event, v.seq" % bk):
        vals.setdefault(e, []).append((s, v))
    seen, rep, nb = set(), 0, 0
    for e, in q("select id from event where kind in (%s) order by id" % bk):
        nb += 1
        key = (tuple(sorted(parts.get(e, []))), tuple(vals.get(e, [])))
        rep += key in seen
        seen.add(key)
    m["battles"], m["battles_repeated"] = nb, rep
    m["nm"] = nm_rows(c, db)
    c.close()
    for ext in ("full.txt", "summary.txt") + (() if "--keep-db" in argv else ("db",)):
        os.remove(p(ext))
    with open(p("json") + ".tmp", "w") as f:
        json.dump(m, f, sort_keys=True)
    os.replace(p("json") + ".tmp", p("json"))
    return 0


def span(text):
    a, b = text.split("-")
    return range(int(a), int(b) + 1)


def table(argv):
    d = opt(argv, "--dir")
    sets = [("A", span(opt(argv, "--a", "0-99"))), ("B", span(opt(argv, "--b", "100-199")))]
    W = {}
    for name in sorted(os.listdir(d)):
        if name.endswith(".json"):
            with open(os.path.join(d, name)) as f:
                w = json.load(f)
            W[w["seed"]] = w
    failed = sorted(n for n in os.listdir(d) if n.endswith(".FAILED"))
    groups = [(n, [W[s] for s in r if s in W]) for n, r in sets]
    groups.append(("pooled", [w for _, g in groups for w in g]))
    S = lambda w, k, i=0: int(w["stats"].get(k, "0").split("/")[i])
    R = lambda w, k, i=0: int(w["report"].get(k, "0").split("/")[i])
    med = lambda xs: ("%.10g" % statistics.median(xs)) if xs else "-"
    pct = lambda n, t: ("%.1f%%" % (100.0 * n / t)) if t else "-"
    rows = []

    def row(label, fn):
        rows.append("| %s | %s |" % (label, " | ".join(str(fn(g)) for _, g in groups)))

    def poorest(g, fn):
        w = min(g, key=lambda x: (fn(x), x["seed"]))
        return "%s (seed %d)" % (fn(w), w["seed"])

    def richest(g, fn):
        w = max(g, key=lambda x: (fn(x), -x["seed"]))
        return "%s (seed %d)" % (fn(w), w["seed"])

    row("worlds read (failed: %d)" % len(failed), len)
    row("generator, schema", lambda g: "/".join(sorted({w["meta"]["generator_version"] + " s" + w["meta"]["schema_version"] for w in g})))
    row("G-1 wars, median", lambda g: med([S(w, "wars") for w in g]))
    row("G-2 standing settlements at E, median", lambda g: med([S(w, "settlements_standing") for w in g]))
    row("G-2 standing settlements, fewest", lambda g: poorest(g, lambda w: S(w, "settlements_standing")))
    row("G-3 population at E, median", lambda g: med([S(w, "population") for w in g]))
    row("G-4 worlds with a living monster at E", lambda g: sum(S(w, "monsters_alive") > 0 for w in g))
    row("G-5 monsters slain; by heroes; share", lambda g: "%d; %d; %s" % (
        sum(S(w, "monsters_slain") for w in g), sum(S(w, "monsters_slain_by_heroes") for w in g),
        pct(sum(S(w, "monsters_slain_by_heroes") for w in g), sum(S(w, "monsters_slain") for w in g))))
    row("G-6 holds lost in one world, most", lambda g: richest(g, lambda w: w["holds_lost"]))
    row("G-7 worlds with an open lair on a former settlement at E", lambda g: sum(w["lair_former"] > 0 for w in g))
    kinds = sorted({k for w in W.values() for k in w["monsters_by_kind"]})
    for k in kinds:
        row("G-8 worlds with a %s (rows)" % k, lambda g, k=k: "%d (%d)" % (
            sum(k in w["monsters_by_kind"] for w in g), sum(w["monsters_by_kind"].get(k, 0) for w in g)))
    row("NM4 kinds of named monster in a world, median", lambda g: med([len(w["monsters_by_kind"]) for w in g]))
    row("NM4 kinds in a world, fewest", lambda g: poorest(g, lambda w: len(w["monsters_by_kind"])))
    for n in range(0, 5):
        row("NM4 worlds with %s kinds" % (("%d" % n) if n < 4 else "4 or more"),
            lambda g, n=n: sum((len(w["monsters_by_kind"]) == n) if n < 4 else (len(w["monsters_by_kind"]) >= 4) for w in g))
    NM = lambda w: w.get("nm") or {"rows": {}, "alive": {}, "events": {}, "raids": {}}
    nr = lambda w, k: NM(w)["rows"].get(k, 0)
    newn = lambda w: sum(NM(w)["rows"].values())
    N = lambda w, k: NM(w).get(k, 0)
    for k in NEW:
        row("NM1 worlds with a %s; share" % k, lambda g, k=k: "%d; %s" % (sum(nr(w, k) > 0 for w in g), pct(sum(nr(w, k) > 0 for w in g), len(g))))
        row("NM1 %s: poorest world that has one, by (rows, its events)" % k, lambda g, k=k: (lambda h: "-" if not h else (
            lambda w: "%d rows, %d events (seed %d)" % (nr(w, k), NM(w)["events"][k], w["seed"]))(
                min(h, key=lambda w: (nr(w, k), NM(w)["events"][k], w["seed"]))))([w for w in g if nr(w, k) > 0]))
    row("NM1 worlds with no monster of a new kind", lambda g: "%d%s" % (sum(newn(w) == 0 for w in g), "".join(
        " seed %d" % w["seed"] for w in g if newn(w) == 0)[:60]))
    row("NM2 new-kind monster rows per world, median", lambda g: med([newn(w) for w in g]))
    row("NM2 new-kind rows, fewest", lambda g: poorest(g, newn))
    row("NM2 new-kind rows, most", lambda g: richest(g, newn))
    row("NM3 worlds where the floor acted; share", lambda g: "%d; %s" % (sum(S(w, "monster_floor") for w in g), pct(sum(S(w, "monster_floor") for w in g), len(g))))
    for k in NEW:
        row("NM3 floor worlds that got a %s" % k, lambda g, k=k: sum(N(w, "floor_kind") == k for w in g))
    row("NM5 hydras slain by a levy (must be 0)", lambda g: sum(N(w, "hydra_levy_slain") for w in g))
    row("NM5 worlds with a maimed driving off; share", lambda g: "%d; %s" % (sum(N(w, "maimed") > 0 for w in g), pct(sum(N(w, "maimed") > 0 for w in g), len(g))))
    row("NM5 of the worlds with a hydra: one alive at E", lambda g: "%d of %d; %s" % (
        sum(NM(w)["alive"].get("hydra", 0) > 0 for w in g), sum(nr(w, "hydra") > 0 for w in g),
        pct(sum(NM(w)["alive"].get("hydra", 0) > 0 for w in g), sum(nr(w, "hydra") > 0 for w in g))))
    row("NM5 of the worlds with a hydra: one slain by a hero or champion", lambda g: "%d of %d; %s" % (
        sum(N(w, "hydra_hero_slain") > 0 for w in g), sum(nr(w, "hydra") > 0 for w in g),
        pct(sum(N(w, "hydra_hero_slain") > 0 for w in g), sum(nr(w, "hydra") > 0 for w in g))))
    row("NM6 worlds with a monster_moved; share", lambda g: "%d; %s" % (sum(N(w, "moves") > 0 for w in g), pct(sum(N(w, "moves") > 0 for w in g), len(g))))
    row("NM6 moves by one monster, most", lambda g: richest(g, lambda w: N(w, "moves_max")))
    row("NM6 griffins; with a hoard above 0; share", lambda g: "%d; %d; %s" % (
        sum(nr(w, "griffin") for w in g), sum(N(w, "griffin_hoard") for w in g), pct(sum(N(w, "griffin_hoard") for w in g), sum(nr(w, "griffin") for w in g))))
    row("NM7 worlds with a wasting laid; share", lambda g: "%d; %s" % (sum(N(w, "wastings") > 0 for w in g), pct(sum(N(w, "wastings") > 0 for w in g), len(g))))
    row("NM7 regions under a wasting in one year, most", lambda g: richest(g, lambda w: N(w, "wasting_regions_max")))
    row("NM7 hags ended; by a hunt; share", lambda g: "%d; %d; %s" % (
        sum(N(w, "hag_ended") for w in g), sum(N(w, "hag_hunted") for w in g), pct(sum(N(w, "hag_hunted") for w in g), sum(N(w, "hag_ended") for w in g))))
    row("NM8 serpent raids off a lake shore (must be 0)", lambda g: sum(N(w, "serpent_raids_off_shore") for w in g))
    row("NM8 worlds with a serpent; with a serpent that raided; share", lambda g: "%d; %d; %s" % (
        sum(nr(w, "lake_serpent") > 0 for w in g), sum(N(w, "serpent_raiders") > 0 for w in g),
        pct(sum(N(w, "serpent_raiders") > 0 for w in g), sum(nr(w, "lake_serpent") > 0 for w in g))))
    row("NM9 new-kind lairs by appearance or move; off their ground; share", lambda g: "%d; %d; %s" % (
        sum(N(w, "new_lairs") for w in g), sum(N(w, "new_lairs_fallback") for w in g),
        pct(sum(N(w, "new_lairs_fallback") for w in g), sum(N(w, "new_lairs") for w in g))))
    row("G-9 monster rows per world, median", lambda g: med([w["monster_rows"] for w in g]))
    row("G-9 monster rows, most", lambda g: richest(g, lambda w: w["monster_rows"]))
    row("G-9 raids per world, median", lambda g: med([w["raids"] for w in g]))
    row("G-9 raids, most", lambda g: richest(g, lambda w: w["raids"]))
    row("G-10 battles; repeated; T16 per thousand", lambda g: "%d; %d; %.2f" % (
        sum(w["battles"] for w in g), sum(w["battles_repeated"] for w in g),
        1000.0 * sum(w["battles_repeated"] for w in g) / max(1, sum(w["battles"] for w in g))))
    row("G-11 largest bloc per mille, median", lambda g: med([S(w, "bloc_share_max_permille") for w in g]))
    row("G-11 largest bloc, most", lambda g: richest(g, lambda w: S(w, "bloc_share_max_permille")))
    row("G-11 worlds with a bloc above 700", lambda g: sum(S(w, "bloc_share_max_permille") > 700 for w in g))
    row("G-11 years above 800, most", lambda g: max(S(w, "bloc_over_800_years") for w in g))
    row("G-12 figures, median", lambda g: med([S(w, "figures") for w in g]))
    row("G-12 figures, most", lambda g: richest(g, lambda w: S(w, "figures")))
    row("G-13 orders, median", lambda g: med([w["orders"] for w in g]))
    row("G-13 orders, most", lambda g: richest(g, lambda w: w["orders"]))
    row("G-13 worlds with a hunt order", lambda g: sum(w["hunt_orders"] > 0 for w in g))
    ghost = lambda w: sum(w["settlement_endings"].get(k, 0) for k in ("3", "4", "5"))
    row("G-14 ghost places (endings 3, 4, 5), median", lambda g: med([ghost(w) for w in g]))
    row("G-14 settlements fled (ending 6), median", lambda g: med([w["settlement_endings"].get("6", 0) for w in g]))
    row("G-14 free regions at E, median", lambda g: med([S(w, "regions") - S(w, "regions_held") for w in g]))
    row("G-14 overruns, median", lambda g: med([w["overruns"] for w in g]))
    row("G-14 overruns, most", lambda g: richest(g, lambda w: w["overruns"]))
    row("G-15 summary lines, median", lambda g: med([w["summary_lines"] for w in g]))
    row("G-15 summary lines, most", lambda g: richest(g, lambda w: w["summary_lines"]))
    row("19.3 findables, fewest", lambda g: poorest(g, lambda w: R(w, "derived_sites.findable_prizes")))
    row("19.3 hooks, median", lambda g: med([w["hooks"] for w in g]))
    row("19.3 hooks, fewest", lambda g: poorest(g, lambda w: w["hooks"]))
    row("19.3 hook templates, fewest", lambda g: poorest(g, lambda w: w["hook_templates"]))
    row("19.3 creature places, median", lambda g: med([w["creature_places"] for w in g]))
    row("19.3 creature places, fewest", lambda g: poorest(g, lambda w: w["creature_places"]))
    row("19.3 creature kinds placed, fewest", lambda g: poorest(g, lambda w: w["creature_kinds"]))
    row("19.3 worlds with 1 / 2 friendly places", lambda g: "%d / %d" % (
        sum(w["friendly_places"] == 1 for w in g), sum(w["friendly_places"] == 2 for w in g)))
    row("19.3 worlds whose friendly places share a region", lambda g: sum(w["friendly_regions"] < w["friendly_places"] for w in g))
    row("19.3 corrupted mood rows, median", lambda g: med([w["moods"].get("1", 0) for w in g]))
    row("19.3 corrupted mood rows, fewest", lambda g: poorest(g, lambda w: w["moods"].get("1", 0)))
    row("19.3 worlds with 3 / 2 / 1 / 0 great dungeons", lambda g: " / ".join(str(sum(w["great"] == n for w in g)) for n in (3, 2, 1, 0)))
    row("19.3 roads untraced (sum), trails untraced (sum)", lambda g: "%d, %d" % (
        sum(R(w, "routes.roads_by_trace") for w in g), sum(R(w, "routes.trails_untraced") for w in g)))
    row("19.3 governing building missed, great building missed, dwelling missed (sums)", lambda g: "%d, %d, %d" % (
        sum(R(w, "plans.gov_missed") for w in g), sum(R(w, "plans.great_missed") for w in g), sum(R(w, "plans.dwelling_missed") for w in g)))
    row("19.3 structures per world, median", lambda g: med([R(w, "structures.structures") for w in g]))
    row("19.3 hold_floored (sum)", lambda g: sum(int(w["meta"].get("structures.hold_floored", "0")) for w in g))
    row("19.3 dungeons, median", lambda g: med([w["dungeons"] for w in g]))
    row("19.3 dungeons with content, pooled share", lambda g: pct(sum(w["dungeons_content"] for w in g), sum(w["dungeons"] for w in g)))
    tenants = sorted({k for w in W.values() for k in w["dens_by_tenant"]}, key=int)
    row("19.3 dens (sum)", lambda g: sum(sum(w["dens_by_tenant"].values()) for w in g))
    for t in tenants:
        row("19.3 dens with inhabitant type %s (sum)" % t, lambda g, t=t: sum(w["dens_by_tenant"].get(t, 0) for w in g))
    for k in KIN:
        row("19.3 creature places of %s: sum (worlds)" % k, lambda g, k=k: "%d (%d)" % (
            sum(w["kin_places"].get(k, 0) for w in g), sum(k in w["kin_places"] for w in g)))
    row("19.3 kin_removed", lambda g: "/".join(sorted({w["meta"].get("creatures.kin_removed", "absent") for w in g})))
    row("19.4 world file bytes, median", lambda g: med([w["file_bytes"] for w in g]))
    row("19.4 world file bytes, most", lambda g: richest(g, lambda w: w["file_bytes"]))
    row("generate processor seconds under the sweep's load, median", lambda g: med([w["cpu"] for w in g]))
    if "--lists" in argv:
        allw = groups[-1][1]
        print("floor worlds (seed:kind): " + " ".join("%d:%s" % (w["seed"], N(w, "floor_kind")) for w in allw if S(w, "monster_floor")))
        print("NM4 worlds below 4 kinds (seed:kinds): " + " ".join("%d:%s" % (w["seed"], "+".join(sorted(w["monsters_by_kind"])))
                                                                    for w in allw if len(w["monsters_by_kind"]) < 4))
        print("serpents without a raid (seed): " + " ".join(str(w["seed"]) for w in allw if nr(w, "lake_serpent") and not N(w, "serpent_raiders")))
        print("kinds that moved: " + " ".join(sorted({k for w in allw for k in N(w, "moved_kinds") or []})))
        print()
    print("| Quantity | %s |" % " | ".join(n for n, _ in groups))
    print("| --- | %s |" % " | ".join("---" for _ in groups))
    print("\n".join(rows))
    for n in failed:
        print("FAILED: " + n)
    return 0


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "world":
        sys.exit(world(sys.argv))
    if len(sys.argv) > 1 and sys.argv[1] == "nm":
        con = sqlite3.connect("file:%s?mode=ro" % opt(sys.argv, "--db"), uri=True)
        print(json.dumps(nm_rows(con, opt(sys.argv, "--db")), sort_keys=True))
        sys.exit(0)
    if len(sys.argv) > 1 and sys.argv[1] == "table":
        sys.exit(table(sys.argv))
    sys.exit(__doc__)
