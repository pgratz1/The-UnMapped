#!/usr/bin/env python3
"""Runs the older references at generator 0.61.0 (P6-09a, docs/specs/p6-09a-named-monsters.md r1), and writes the
data roots of the stage's tests.

    python3 -B worldgen/tests/reference/p6_09a_serve.py MODULE [ARGS...]
    python3 -B worldgen/tests/reference/p6_09a_serve.py self-test
    python3 -B worldgen/tests/reference/p6_09a_serve.py root-061 SRC DST        a 0.60.0 root with 4's shipped data
    python3 -B worldgen/tests/reference/p6_09a_serve.py kinds-off SRC DST       16 I-2's control root
    python3 -B worldgen/tests/reference/p6_09a_serve.py named-root DST          20.3's fixture root named-monsters
    python3 -B worldgen/tests/reference/p6_09a_serve.py replay DB [--root R]    the whole history replayed, compared

As p6_02_serve.py one history version on. A 0.61.0 world is the 0.60.0 world (the 0.44.0 history chain; 0.45.0 to
0.60.0 changed no history rule) with P6-09a's items:

- the catalogue (8.1): kind 149 `monster_moved` and the values `floor` (44), `curse` (48) and `maimed` (51), written
  sparsely (pe.SPARSE_ZERO, the rule of L-R8);
- the monsters' rules 6.1 to 6.8 (p5_02_monsters_reference.use_061), switched by the data of the run's root: the
  eleven optional fields of a monster definition and the three of history.monsters are read from the root's TOML
  files and joined to what the served data reader gives (which reads a 0.61.0 root without them);
- the templates of 8.2 (the root's own, or 8.2's text for a root that does not hold them yet);
- the `biome` layer among the layers the history reads (6.3).

A root without the fields (every fixture root, the kinds-off root, a 0.60.0 root) runs as 0.60.0 except for the
catalogue rows: that is the control of 16 (I-2, I-3), and `replay` on a 0.60.0 world must give no difference outside
the three catalogue tables. Nothing is copied from C++ output.
"""
import copy
import os
import re
import shutil
import sys
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import p3_engine_reference as pe  # noqa: E402
import p3_peoples_reference as pp  # noqa: E402
import p5_02_monsters_reference as m5  # noqa: E402
import p6_02_serve as s6  # noqa: E402

REPO = s6.s5.REPO
ON = False
CATALOGUE_TABLES = ("event_kind", "event_kind_role", "event_kind_value")   # 16 I-2: these move with the catalogue
MONSTER_T, SITE_T = m5.MONSTER_T, m5.SITE_T


def compiled_061(base):
    """8.1: kind 149 and the three appended values (idempotent)."""
    add = {}
    for kid, _key, _seq, vk, _lo, _hi in m5.APPENDED_061:
        add.setdefault(kid, []).append(vk)
    out = []
    for k in base:
        extra = [v for v in add.get(k["id"], ()) if v not in k["values"]]
        if extra:
            k = copy.deepcopy(k)
            k["values"] = list(k["values"]) + extra
        out.append(k)
    if not any(k["id"] == 149 for k in out):
        kid, key, ru, su, roles, vals = m5.KIND_149
        out.append(pe.kind_def(kid, key, 1, ru, su, roles, [v[0] for v in vals]))
    return tuple(out)


def _catalogue():
    if getattr(pe, "COMPILED", None) is not None and len(pe.COMPILED) >= 148:
        pe.COMPILED = pe.COMPILED_061 = compiled_061(pe.COMPILED)
    pe.SPARSE_ZERO = set(pe.SPARSE_ZERO) | set(m5.SPARSE_061)


def raw_monster_fields(root):
    """{monster key: {field: value}} of the eleven fields a root's monster files hold (4.1)."""
    out = {}
    d = os.path.join(root, "monsters")
    if not os.path.isdir(d):
        return out
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".toml"):
            continue
        with open(os.path.join(d, fn), "rb") as f:
            for key, t in tomllib.load(f).get("monster", {}).items():
                got = {k: t[k] for k in m5.MYTH_FIELDS if k in t}
                if got:
                    out[key] = got
    return out


def raw_tuning_fields(root):
    """The three fields of 4.3 a root's history/monsters.toml holds."""
    p = os.path.join(root, "history", "monsters.toml")
    if not os.path.exists(p):
        return {}
    with open(p, "rb") as f:
        t = tomllib.load(f).get("history", {}).get("monsters", {})
    return {k: t[k] for k in m5.TUNING_ABSENT_061 if k in t}


def raw_kin(root):
    """derive.creatures.kin of a root as [(creature, monster)] in data order (4.3); absent = empty."""
    p = os.path.join(root, "derive", "creatures.toml")
    if not os.path.exists(p):
        return []
    with open(p, "rb") as f:
        t = tomllib.load(f).get("derive", {}).get("creatures", {})
    return [(r["creature"], r["monster"]) for r in t.get("kin", [])]


def _join(content, root):
    """The 0.61.0 items of `root` joined to what the served reader returned (in place, idempotent)."""
    if "monster" in content:
        raw = raw_monster_fields(root)
        for key, d in content["monster"]:
            for k, v in raw.get(key, {}).items():
                d[k] = tuple(v) if isinstance(v, list) else v
        # 6.1: ids by (id_rank, canonical id); Data keeps the list order, so the order is set here
        content["monster"].sort(key=lambda kv: kv[1].get("id_rank", 0))
    if "history" in content:
        hist = dict(content["history"])
        if isinstance(hist.get("monsters"), dict):
            hist["monsters"].update(raw_tuning_fields(root))
        rp = hist.get("report")
        if isinstance(rp, dict) and "events" in rp:
            have = False
            for e in rp["events"]:
                if e["kind"] in ("monster_raid", "monster_driven_off"):
                    e["template"] = m5.template_061(e["kind"], e["template"])
                have = have or e["kind"] == "monster_moved"
            if not have:
                rp["events"].append(dict(kind="monster_moved", salience=m5.SALIENCE_149, template=m5.TEMPLATE_149))
    return content


_LOAD_PATCHED = []


def _patch_loader():
    if _LOAD_PATCHED:
        return
    import p3_data_reference as pdr
    orig = pdr.load_root   # p6_02_serve's wrapper (the roads' items), which calls the reader

    def load_root(root, kinds=None, from_spec=False):
        content = orig(root, kinds, from_spec)
        if ON and root:
            _join(content, root)
        return content
    pdr.load_root = load_root
    _LOAD_PATCHED.append(orig)


def _on():
    global ON
    s6._on()
    s6._serve_roads()
    import fa_04_serve as s4
    if not getattr(s4, "_p609a_core", None):
        orig = s4._use_039_core   # p6_02_serve's core (the 0.44.0 rows)

        def core():
            orig()
            if ON:
                _catalogue()
        s4._p609a_core = orig
        s4._use_039_core = core
    ON = True
    m5.use_061()
    if "biome" not in pp.LAYERS:   # 6.3: the lair ground of `biome` reads the layer
        pp.LAYERS = tuple(pp.LAYERS) + ("biome",)
    _patch_loader()
    _catalogue()


def unuse_061():
    global ON
    ON = False
    m5.unuse_061()
    pp.LAYERS = tuple(x for x in pp.LAYERS if x != "biome")
    pe.SPARSE_ZERO = set(pe.SPARSE_ZERO) - set(m5.SPARSE_061)


def use_061():
    s6.use_044()
    _on()


def run_world(path, tname="shipped", root=None):
    """The 0.61.0 history on the geography of `path` with the data of `root` (default: the checkout's game/data)."""
    import fa_04_orders_reference as f4
    import p6_02_roads_model as rm
    root = root or os.path.join(REPO, "game", "data")
    use_061()
    rm.DATA = s6.roads_tuning(tname, root)
    try:
        _catalogue()
        res = f4.run_named(path, "shipped", s6.stripped_root(root))
    finally:
        rm.DATA = None
    return res


def replay_differences(path, tname="shipped", root=None, file_rows=None, skip=()):
    """[message] for every history table of REPLAY_TABLES that differs between the file and the replay, but `skip`."""
    import fa_04_orders_reference as f4
    res = file_rows or f4.rows_of_db(path)
    rep = run_world(path, tname, root)
    out = []
    for tb in f4.REPLAY_TABLES:
        if tb in skip:
            continue
        a = [tuple(None if x == -1 else x for x in r) for r in res.get(tb, [])]
        b = [tuple(None if x == -1 else x for x in r) for r in rep.get(tb, [])]
        if a != b:
            i = next((j for j in range(min(len(a), len(b))) if a[j] != b[j]), min(len(a), len(b)))
            out.append("replay: table %s differs at row %d of %d/%d: file %s, replay %s" % (
                tb, i, len(a), len(b), a[i] if i < len(a) else None, b[i] if i < len(b) else None))
    return out, rep


# ---------------------------------------------------------------------------
# Data roots (4.2, 4.3, 16, 20.3). Written from the spec's tables; a root is a directory of TOML files.

BIOMES = {"griffin": (("alpine", 700), ("highland_moor", 500)),
          "hag": (("wet_woodland", 700), ("fen", 500), ("marsh", 500), ("temperate_forest", 250)),
          "hydra": (("fen", 900), ("marsh", 700)), "lake_serpent": ()}
# 4.2, the three tables in field order: name, noun, wake_rate, naming_culture, name_forms, lair_forms, might,
# range_hops, raid, toll min, toll max, kill_max, overruns, overrun, active_years, rewake_ppm, lifespan_years,
# max_alive, hoard, raid_phrases, slayer_epithet
SHIPPED_KINDS = {
    "griffin": ("Griffin", "a great griffin of the peaks", 90, "human",
                ("{root} Goldwing", "{root} Stormcrest", "{root} of the High Airs", "{root} the Sky-King", "{root}"),
                ("{root}'s Aerie", "The High Nest of {root}"), 900, 3, 170, 5, 30, 25, (), 0, 50, 4000, 1500, 3, 30,
                ("stooped on the herds of", "carried off the gold of", "harried the high pastures of"), "Skyhunter"),
    "hag": ("Hag", "a hag of the old wood", 55, "human",   # wake_rate 55: the critic round's re-calibration (L-A58, L-A59)
            ("Old Mother {root}", "{root} the Crone", "Black {root}", "{root} of the Reeds", "Granny {root}", "{root}"),
            ("The Black Hearth of {root}", "{root}'s Hovel"), 250, 1, 160, 10, 40, 30, (), 0, 200, 8000, 600, 2, 4,
            ("came hungry to the doors of", "soured the wells of", "came by night among the cradles of"), "Witchbane"),
    "hydra": ("Hydra", "a hydra of many heads", 125, "orcish",
              ("{root} the Many-Headed", "{root} the Undying", "{root} Fenmaw", "{root}"),
              ("The Mire of {root}", "{root}'s Wallow"), 3500, 1, 80, 30, 110, 180, ("hamlet",), 1000, 80, 2500, 0, 1, 6,
              ("crawled out of the fen upon", "fouled the waters of", "fell upon"), "Hydrabane"),
    "lake_serpent": ("Lake Serpent", "a great serpent of the lake", 1000, "elven",
                     ("{root} the Long", "{root} Coldcoil", "{root} of the Deep Water", "{root}"),
                     ("The Drowned Cave of {root}", "{root}'s Water"), 2500, 1, 150, 20, 90, 120, (), 0, 25, 2500, 0, 1, 10,
                     ("rose from the lake against", "dragged down the boats of", "took the fishers of"), "Serpentbane"),
}
# 4.2's last table: id_rank, habitat_min, shore_weight, lair_ground, lair_biomes, prey, hero_only, roams,
# curse_permille, curse_years, floor_rank, near_people, own_water (the last two: critic round, L-A53, L-A54)
SHIPPED_MYTH = {
    "griffin": (1, 0, 0, "high", (), "any", False, 2, 0, 0, 3, False, False),
    "hag": (1, 0, 0, "biome", ("wet_woodland", "fen", "marsh", "temperate_forest"), "any", False, 0, 60, 40, 4,
            True, False),
    "hydra": (1, 400, 0, "biome", ("fen", "marsh"), "any", True, 0, 0, 0, 1, False, False),
    "lake_serpent": (1, 120, 1000, "lake_shore", (), "shore", False, 0, 0, 0, 2, False, True),
}
# shipped values as calibrated (commit d0e3d8d2, docs/reviews/p6-09a-calibration.md; lead ruling L-A33); the
# shore reach 16 since 672e6fd1 (L-A66, L-A69)
SHIPPED_TUNING = dict(prey_shore_cells=16, curse_max_permille=150, floor_after_permille=800)
SHIPPED_KIN = (("fen_hag", "hag"), ("griffin", "griffin"), ("hydra", "hydra"), ("lake_serpent", "lake_serpent"))
# 20.3: the fixture root named-monsters: geo-small plus the four kinds "with rates raised so that each rule fires in a
# 2,000-year history" (reading T-7: the raised values are the test writer's choice, below; habitat floors at 1 so that
# a small map has a region for each kind)
NAMED_EDITS = {
    "griffin": dict(wake_rate=4000, raid_permille=600, rewake_ppm=200000, max_alive=3),
    "hag": dict(wake_rate=4000, raid_permille=600, rewake_ppm=200000, max_alive=3),
    "hydra": dict(wake_rate=8000, raid_permille=500, rewake_ppm=200000, habitat_min=1),
    "lake_serpent": dict(wake_rate=20000, raid_permille=500, rewake_ppm=200000, habitat_min=1),
}


def _q(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def _arr(xs):
    return "[%s]" % ", ".join(_q(x) for x in xs)


def monster_toml(key, edits=None):
    """One monster file of 4.2 (field order: the record's, the eleven fields last)."""
    (name, noun, wake_rate, culture, name_forms, lair_forms, might, hops, raid, tmin, tmax, kill, overruns, overrun,
     active, rewake, life, alive, hoard, phrases, epithet) = SHIPPED_KINDS[key]
    f = dict(zip(m5.MYTH_FIELDS, SHIPPED_MYTH[key]))
    v = dict(wake_rate=wake_rate, raid_permille=raid, rewake_ppm=rewake, max_alive=alive)
    for k, x in (edits or {}).items():
        (f if k in f else v)[k] = x
    b = lambda x: "true" if x else "false"   # noqa: E731
    lines = [
        "# Monster kind (spec P5-02 4.2; P6-09a 4.1, 4.2). Generator 0.61.0.",
        "[monster.%s]" % key,
        "name = %s" % _q(name), "noun = %s" % _q(noun), "grouped = false", 'wake = "wild"',
        "biomes = [%s]" % ", ".join("{ biome = %s, weight = %d }" % (_q(bk), w) for bk, w in BIOMES[key]),
        "wake_rate = %d" % v["wake_rate"], "naming_culture = %s" % _q(culture),
        "name_forms = %s" % _arr(name_forms), "lair_forms = %s" % _arr(lair_forms),
        "might = %d" % might, "range_hops = %d" % hops, "raid_permille = %d" % v["raid_permille"],
        "toll_min_permille = %d" % tmin, "toll_max_permille = %d" % tmax, "kill_max = %d" % kill,
        "overruns = %s" % _arr(overruns), "overrun_permille = %d" % overrun, "active_years = %d" % active,
        "rewake_ppm = %d" % v["rewake_ppm"], "lifespan_years = %d" % life, "max_alive = %d" % v["max_alive"],
        "flare = false", "hoard_permille = %d" % hoard, "raid_phrases = %s" % _arr(phrases),
        "slayer_epithet = %s" % _q(epithet), "digs = 0",
        "id_rank = %d" % f["id_rank"], "habitat_min = %d" % f["habitat_min"], "shore_weight = %d" % f["shore_weight"],
        "lair_ground = %s" % _q(f["lair_ground"]), "lair_biomes = %s" % _arr(f["lair_biomes"]),
        "prey = %s" % _q(f["prey"]), "hero_only = %s" % b(f["hero_only"]), "roams = %d" % f["roams"],
        "curse_permille = %d" % f["curse_permille"], "curse_years = %d" % f["curse_years"],
        "floor_rank = %d" % f["floor_rank"]]
    # critic round: a boolean of the two is written only where it is set (as the shipped files do)
    lines += ["%s = true" % k for k in ("near_people", "own_water") if f[k]]
    return "\n".join(lines) + "\n"


def _rewrite(path, fn):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(fn(text))


def _set_fields(text, values, comment):
    """`key = int` lines of a flat TOML table set or appended (in the order of `values`)."""
    lines = text.rstrip("\n").split("\n")
    todo = dict(values)
    for i, ln in enumerate(lines):
        m = re.match(r"^\s*([a-z_0-9]+)\s*=", ln)
        if m and m.group(1) in todo:
            lines[i] = "%s = %d" % (m.group(1), todo.pop(m.group(1)))
    if todo:
        lines.append(comment)
        lines += ["%s = %d" % (k, v) for k, v in values.items() if k in todo]
    return "\n".join(lines) + "\n"


def _report_061(text):
    """history/report.toml with 8.2's templates: 48 and 51 amended, 149 appended last."""
    out = []
    for ln in text.split("\n"):
        m = re.match(r'^(\s*\{ kind = "(monster_raid|monster_driven_off)", salience = \d+, template = ")(.*)(" \},?\s*)$', ln)
        if m:
            ln = m.group(1) + m5.template_061(m.group(2), m.group(3)) + m.group(4)
        out.append(ln)
    text = "\n".join(out)
    if '"monster_moved"' not in text:
        i = text.rstrip().rfind("]")
        text = text[:i] + '  { kind = "monster_moved", salience = %d, template = "%s" },\n' % (
            m5.SALIENCE_149, m5.TEMPLATE_149) + text[i:]
    return text


def _templates_only(src, dst):
    shutil.copytree(src, dst, dirs_exist_ok=True)
    _rewrite(os.path.join(dst, "history", "report.toml"), _report_061)
    return dst


def write_root_061(src, dst, edits=None, tuning=None, kin=True):
    """`src` (a 0.60.0 root) with 4's shipped data: the four files, the tuning fields, kin, the templates."""
    _templates_only(src, dst)
    for key in m5.NEW_KIND_KEYS:
        with open(os.path.join(dst, "monsters", key + ".toml"), "w", encoding="utf-8", newline="\n") as f:
            f.write(monster_toml(key, (edits or {}).get(key)))
    _rewrite(os.path.join(dst, "history", "monsters.toml"),
             lambda t: _set_fields(t, dict(SHIPPED_TUNING, **(tuning or {})),
                                   "# P6-09a 4.3 (generator 0.61.0): the shore prey, the wastings' cap, the floor."))
    ct = os.path.join(dst, "derive", "creatures.toml")
    if kin and os.path.exists(ct):
        def add_kin(t):
            if re.search(r"^\s*kin\s*=", t, re.M):
                return t
            return t.rstrip("\n") + "\n# P6-09a 4.3, 14: the unnamed kin that give way to a living named monster.\nkin = [%s]\n" % (
                ", ".join("{ creature = %s, monster = %s }" % (_q(c), _q(k)) for c, k in SHIPPED_KIN))
        _rewrite(ct, add_kin)
    return dst


def write_kinds_off(src, dst):
    """16 I-2: a 0.61.0 root without the four monster files and with floor_after_permille 0 (everything else as it
    is: the templates, the other two tuning fields, kin)."""
    _templates_only(src, dst)
    for key in m5.NEW_KIND_KEYS:
        p = os.path.join(dst, "monsters", key + ".toml")
        if os.path.exists(p):
            os.remove(p)
    mt = os.path.join(dst, "history", "monsters.toml")
    if raw_tuning_fields(dst).get("floor_after_permille", 0) != 0:
        _rewrite(mt, lambda t: _set_fields(t, dict(floor_after_permille=0), ""))
    # the engine's reading E-4 (lead ruling L-A20): 4.3's check `creatures_kin` refuses a pair whose monster kind is
    # gone, so the kinds-off root also drops `kin` (0 says "every other file as shipped"; open for the lead)
    ct = os.path.join(dst, "derive", "creatures.toml")
    if os.path.exists(ct):
        _rewrite(ct, lambda t: re.sub(r"(?ms)^kin\s*=\s*\[.*?\]\s*?\n", "", t))
    return dst


def write_named_root(dst, src=None):
    """20.3: worldgen/tests/data/named-monsters: geo-small plus the four kinds with raised rates (NAMED_EDITS)."""
    src = src or os.path.join(REPO, "worldgen", "tests", "data", "geo-small")
    # the fixture root keeps floor_after_permille 600 (its own value, reading T-7): the calibration of the shipped
    # root (800, L-A33) does not move a fixture's histories. Likewise prey_shore_cells stays 4 here (reading T-R4-1):
    # the shipped 16 (L-A66) is a calibration of the shipped worlds, and the suite then holds the rule at both values
    return write_root_061(src, dst, edits=NAMED_EDITS, kin=False,
                          tuning=dict(floor_after_permille=600, prey_shore_cells=4))


# ---------------------------------------------------------------------------
# Checks on a world's rows (11, 17): for a replayed history and for a world file.

def geo_of_db(path, res):
    """The geography 17's invariants 3, 4 and 9 read, from the world file; `taken` from the rows `res`."""
    import p3_chronology_reference as pchr
    import p0_world_check as pwc
    conn = pchr.open_world(path)
    try:
        n = int(conn.execute("SELECT value FROM meta WHERE key = 'param.map_size'").fetchone()[0])
        lay = {}
        for name in ("region", "water", "habitability", "elevation", "biome"):
            row = conn.execute("SELECT data FROM layer WHERE name = ?", (name,)).fetchone()
            lay[name] = pwc.decode_blob(row[0])[4] if row else None
        keys = {r[0]: r[1] for r in conn.execute("SELECT id, key FROM biome ORDER BY id")}
        rb = [(r[0], keys.get(r[1], ""), r[2]) for r in
              conn.execute("SELECT region, biome, cells FROM region_biome ORDER BY region, biome")]
        borders = [tuple(r) for r in conn.execute("SELECT a, b FROM region_border ORDER BY a, b")]   # GeoView G1
        span = int(conn.execute("SELECT value FROM meta WHERE key = 'param.history_span'").fetchone()[0])
        nreg = conn.execute("SELECT COUNT(*) FROM region").fetchone()[0]
    finally:
        conn.close()
    stl = [(x[2], x[3], x[7]) for x in res.get("settlement", [])]   # x, y, founding event
    sites = list(res.get("site", []))

    def taken(site):
        e = site[10]
        t = {(x, y) for x, y, fe in stl if fe < e}
        t |= {(q[4], q[5]) for q in sites if q[0] != site[0] and q[2] != m5.MINE and q[10] < e and
              (q[12] == 0 or q[12] >= e)}
        return t
    return dict(n=n, region=lay["region"], water=lay["water"], habitability=lay["habitability"],
                elevation=lay["elevation"], biome=lay["biome"], biome_keys=keys, region_biomes=rb, taken=taken,
                span=span, regions=nreg), borders


def kinds_of_root(root):
    """[(key, def)] in id order (6.1) with the eleven fields, as the served chain reads them."""
    use_061()
    import p3_data_reference as pdr
    c = pdr.load_root(s6.stripped_root(root), kinds=("monster", "history"))
    _join(c, root)
    return list(c["monster"]), dict(dict(c["history"])["monsters"])


def row_problems(res, path, root):
    """11's N1 to N8 and 17's invariants on the rows of a history (replayed or read) over the geography of `path`."""
    kinds, tuning = kinds_of_root(root)
    geo, borders = geo_of_db(path, res)
    E = geo["span"]   # a replay runs the span the file's settings name
    out = ["reader: " + x for x in m5.myth_reader_problems(res)]
    out += ["invariant " + x for x in m5.myth_invariant_violations(res, kinds, tuning, E, borders, geo)]
    out += ["P5-02 invariant " + x for x in m5.invariant_violations(res, kinds, tuning, E, borders, R=geo["regions"])
            if not x.startswith("6:")]   # 17 item 1: 6 is read as amended (myth_invariant_violations' 1)
    if not m5.old_kind_ids_ok(res.get("monster_kind", [])) and any(k in ("dragon",) for k, _ in kinds):
        out.append("invariant 12: the old kinds do not keep ids 1 to 9")
    return out


def census(res):
    """What a history holds of the stage: per new kind its monsters, and the stats of 12."""
    kid = {k[1]: k[0] for k in res.get("monster_kind", [])}
    out = {k: sum(1 for m in res.get("monster", []) if m[2] == kid.get(k)) for k in m5.NEW_KIND_KEYS}
    out.update(dict(m5.stats_061(res)))
    return out


def self_test():
    import tempfile
    use_061()
    bad = 0

    def eq(what, got, want):
        nonlocal bad
        if got != want:
            print("FAIL: %s: %r != %r" % (what, got, want))
            bad += 1
    cat = {k["id"]: k for k in pe.COMPILED}
    eq("kind count", len(cat), m5.KIND_COUNT_061)
    eq("ids", sorted(cat), list(range(1, 150)))
    eq("149", (cat[149]["key"], cat[149]["caused"], cat[149]["region_use"], cat[149]["settlement_use"],
               [(r["role"], r["type"], r["min"], r["max"]) for r in cat[149]["roles"]], cat[149]["values"]),
       ("monster_moved", 1, 1, 0, [("monster", 8, 1, 1), ("lair", 9, 1, 1), ("former", 9, 1, 1)], []))
    for kid, key, seq, vk, _lo, _hi in m5.APPENDED_061:
        eq("appended %d key" % kid, cat[kid]["key"], key)
        eq("appended %d %s" % (kid, vk), cat[kid]["values"].index(vk) + 1, seq)
        mine = [x[3] for x in m5.APPENDED_061 if x[0] == kid]
        eq("appended %d last" % kid, cat[kid]["values"][-len(mine):], mine)
        eq("sparse %d" % kid, (kid, seq) in pe.SPARSE_ZERO, True)
    eq("idempotent", compiled_061(pe.COMPILED), pe.COMPILED)
    d = tempfile.mkdtemp(prefix="p609a-serve-")
    import p3_data_reference as pdr
    served = pdr.load_root
    pdr.load_root = s6._LOAD_PATCHED[0]   # the reader itself: 4's checks read the root at 0.61.0, nothing stripped
    try:
        shipped = write_root_061(os.path.join(REPO, "game", "data"), os.path.join(d, "shipped"))
        eq("root-061 passes 4's checks", pdr.root_messages_061(shipped), [])
        old = pdr.DATA_VERSION
        pdr.use_version("0.61.0")
        try:
            c = pdr.load_root(shipped, ("monster", "history", "derive"))
        finally:
            pdr.use_version(old)
        ks = sorted(c["monster"], key=lambda kv: kv[1]["id_rank"])
        eq("6.1 ids with the shipped data", [k for k, _ in ks],
           ["dragon", "giant", "ogre", "troll", "undead", "wyvern", "ymrach", "ysgarth", "zhakul", "griffin", "hag",
            "hydra", "lake_serpent"])
        for key in m5.NEW_KIND_KEYS:
            got = dict(c["monster"])[key]
            eq("4.2 %s fields" % key, tuple(tuple(got[f]) if isinstance(got[f], list) else got[f]
                                              for f in m5.MYTH_FIELDS), SHIPPED_MYTH[key])
        eq("old kinds set no field", [k for k, v in c["monster"] if k not in m5.NEW_KIND_KEYS and
                                      any(v[f] != pdr.MYTH_ABSENT_061[f] for f in m5.MYTH_FIELDS)], [])
        eq("4.3 tuning", {k: dict(c["history"])["monsters"][k] for k in SHIPPED_TUNING}, SHIPPED_TUNING)
        eq("4.3 kin", [(r["creature"], r["monster"]) for r in dict(c["derive"])["creatures"]["kin"]], list(SHIPPED_KIN))
        eq("raw fields", sorted(raw_monster_fields(shipped)), sorted(m5.NEW_KIND_KEYS))
        with open(os.path.join(shipped, "history", "report.toml"), "rb") as f:
            ev = {x["kind"]: x for x in tomllib.load(f)["history"]["report"]["events"]}
        eq("8.2 149", (ev["monster_moved"]["salience"], ev["monster_moved"]["template"]), (35, m5.TEMPLATE_149))
        eq("8.2 48", ev["monster_raid"]["template"], m5.TEMPLATE_48_061)
        eq("8.2 51", ev["monster_driven_off"]["template"], m5.TEMPLATE_51_061)
        eq("8.2 48 from 0.60.0", m5.template_061(
            "monster_raid", "{monster} {monster:raid} {@settlement}; {dead?no one died|one died|# died}."),
           m5.TEMPLATE_48_061)
        eq("8.2 51 from 0.60.0", m5.template_061(
            "monster_driven_off", "{civilization} drove {monster} back to {monster:its} lair{monster:where}."),
           m5.TEMPLATE_51_061)
        eq("8.2 48 from round 2", m5.template_061(
            "monster_raid", "{monster} {monster:raid} {@settlement}; {dead?no one died|one died|# died}" +
            m5.CLAUSE_48 + "."), m5.TEMPLATE_48_061)
        off = write_kinds_off(shipped, os.path.join(d, "off"))
        eq("kinds-off: nine kinds", sorted(os.listdir(os.path.join(off, "monsters"))),
           sorted(x for x in os.listdir(os.path.join(REPO, "game", "data", "monsters"))
                  if x[:-5] not in m5.NEW_KIND_KEYS))
        eq("kinds-off: no kin", raw_kin(off), [])
        eq("kinds-off: floor off", raw_tuning_fields(off)["floor_after_permille"], 0)
        eq("kinds-off passes 4's checks", pdr.root_messages_061(off), [])
        named = write_named_root(os.path.join(d, "named"))
        eq("named root passes 4's checks", pdr.root_messages_061(named), [])
        eq("named root: thirteen kinds", len(os.listdir(os.path.join(named, "monsters"))), 13)
    finally:
        pdr.load_root = served
        shutil.rmtree(d, True)
    print("p6_09a_serve self-test: %d failures" % bad)
    return 1 if bad else 0


def main(argv):
    """`p6_09a_serve.py MODULE ARGS`: the older reference MODULE served the 0.61.0 chain."""
    _on()
    return s6.s5.main(argv)


if __name__ == "__main__":
    import p6_09a_serve as _m   # one module state: the served references import `p6_09a_serve` by name
    a = [os.path.abspath(x) if os.path.exists(x) else x for x in sys.argv[1:]]
    os.chdir(REPO)   # L-A33: the older references read "game/data" by a relative path (integration note D-19)
    if a[:1] == ["self-test"]:
        sys.exit(_m.self_test())
    if a[:1] == ["root-061"]:
        print(_m.write_root_061(a[1], a[2]))
        sys.exit(0)
    if a[:1] == ["kinds-off"]:
        print(_m.write_kinds_off(a[1], a[2]))
        sys.exit(0)
    if a[:1] == ["named-root"]:
        print(_m.write_named_root(a[1]))
        sys.exit(0)
    if a[:1] == ["run"]:   # run DB --root R: the history of root R on DB's geography, checked; a census
        root = a[a.index("--root") + 1] if "--root" in a else None
        res = _m.run_world(a[1], root=root)
        if "--save" in a:
            import pickle
            with open(a[a.index("--save") + 1], "wb") as f:
                pickle.dump({k: v for k, v in res.items() if not k.startswith("_")}, f)
        bad = _m.row_problems(res, a[1], root or os.path.join(REPO, "game", "data"))
        for x in bad[:40]:
            print("PROBLEM %s" % x[:300])
        print("%s: %d events, %d monsters, %d problems; %s" % (a[1], len(res["event"]), len(res.get("monster", [])),
                                                              len(bad), _m.census(res)))
        sys.exit(1 if bad else 0)
    if a[:1] == ["replay"]:
        root = a[a.index("--root") + 1] if "--root" in a else None
        diffs, _rep = _m.replay_differences(a[1], root=root)
        for x in diffs:
            print(x[:400])
        print("%s: %d differences" % (a[1], len(diffs)))
        sys.exit(1 if diffs else 0)
    sys.exit(_m.main(a) or 0)
