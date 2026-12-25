#!/usr/bin/env python3
"""Reference for P6-09a's golden file (docs/specs/p6-09a-named-monsters.md r1, 20.3 and 20.4).

    python3 -B worldgen/tests/reference/p6_09a_named_monsters_reference.py golden [-|PATH] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_09a_named_monsters_reference.py check [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_09a_named_monsters_reference.py vectors

Writes worldgen/tests/golden/p6-09a-history.txt from the spec's rules as the references hold them
(p5_02_monsters_reference.use_061, p3_data_reference at 0.61.0, p6_08a_creatures_reference.use_061,
p3_report_reference at 0.61.0, served by p6_09a_serve.py). Nothing is copied from C++ output.

The file's parts: the data (absent values, the checks' messages, the content hash of the fixture root), the
catalogue, the unit vectors and the hand grid of 20.3, the reader cases on H33, H33's report, and the histories of
the fixture root `named-monsters` on synthetic geographies (p3_peoples_reference.make_synthetic: the seam of
history_monsters_golden_test.cpp). The world lines (the fixture root on its real geographies; shipped seeds 0 to 4
at 512 and 0, 1, 7 and 42 at 1024) need world files of the 0.61.0 geography inputs: with --inputs DIR holding
`<case>.db` they are appended; without, the file ends with `pending` lines naming them (docs/reviews/
p6-09a-tests-notes.md).
"""
import copy
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import p5_02_monsters_reference as m5  # noqa: E402
import p6_09a_serve as s9  # noqa: E402

REPO = s9.REPO
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09a-history.txt")
ROOT = os.path.join(REPO, "worldgen", "tests", "data", "named-monsters")
SYN_SEEDS = (0, 5, 6, 13, 14)
WORLD_CASES = tuple(("shipped-%d-512" % s, s, 512, "game/data") for s in range(5)) + \
    tuple(("shipped-%d-1024" % s, s, 1024, "game/data") for s in (0, 1, 7, 42)) + \
    tuple(("named-%d-512" % s, s, 512, "worldgen/tests/data/named-monsters") for s in (0, 1, 2))
HEADER = """# P6-09a (docs/specs/p6-09a-named-monsters.md r1) golden vectors: generator 0.61.0, schema 36.
# Written by worldgen/tests/reference/p6_09a_named_monsters_reference.py; never from C++ output, never re-recorded
# to make a C++ test pass. Lines:
#   absent <field> <value>                      4.1, 4.3: the value of an absent optional field
#   data <root> <content hash>                  the fixture root as 0.61.0 reads it (absent values hashed, L-A3)
#   check <case> -> <messages joined by ` | `, or ->                 4.1's five checks, 4.3's ranges, creatures_kin
#   catalogue ...                               8.1, 8.2, 9
#   ids <id_rank per kind in canonical order> -> <canonical positions in id order>             6.1
#   habitat <cells:weight;...> <shore> <shore_weight> <habitat_min> -> <H> <ok>                 6.2
#   grid <name> <n> / <name> <layer> <n*n values>   the hand grid (region, water, hab, elev, biome; row-major)
#   shore <grid> <region> -> <shore cells>                                                      0, 6.2
#   lair <case> <grid> <region> <ground> <biome ids|-> <taken x:y;...|-> -> <x> <y> <0 set, 1 wild cell, 2 seed>  6.3
#   near <grid> <x> <y> <c> -> <0|1>                                                            6.4
# Critic round (docs/reviews/p6-09a-impl-notes.md 10.2 to 10.5; lead rulings L-A53 to L-A55, L-A59, L-A62):
#   grid w16 <n> / w16 water <n*n values>       the hand grid of lake bodies (water only)
#   bodies w16 -> <count> <first cell x:y of each body in row-major order;...>                  10.3
#   same_body w16 <x1> <y1> <x2> <y2> -> <0|1>  two lake cells in one body (8 neighbours; a river or the ocean joins none)
#   own w16 <x> <y> -> <first cells of the bodies touching the cell by a 4-neighbour;...|->     10.3
#   own_prey <case> w16 <lair x> <lair y> <settlement x> <settlement y> <c> -> <near_lake> <on own water>   10.3
#   people <case> <range_hops> <borders a-b,...|-> <peopled regions a,b,...|-> <region> -> <0|1>            10.2
#   curse <case> <curse_permille> <curse_years> <raids region:monster:year;...> -> <the value curse of each raid,...>  10.4
#   moved <roam case> -> <0|1>                  10.5: the value `moved` of a driving off with that roam case's state
#   hunt <u> <odds> <drive_permille> <led> <hero_only> -> <outcome>                             6.5
#   roam <case> <h> <holds> <habitat_min> <region:hops:islet:open_lair:H;...> -> <region:weight;...|->   6.6 item 1
#   roam_pick <seed> <year> <monster> <weights> -> <index>                                       6.6 item 2
#   wasting <case> <curse_max> <g of regions 1,2> <ops> -> <g after each G op> <entries left>   6.7
#       ops: L:<region>:<monster>:<until>:<permille>:<event> lays, G:<year> computes the growth factors
#   floor <case> <Y> <E> <f> <created> <quiet> <quiet_left> <rank:kind:born;...> <kind=region:H,...;...> -> ...  6.8
#   reader <case> -> <first message>            11: N1 to N8 on H33 with one corruption (the cases are in the notes)
#   cp11 <case> <kin> <living kind:region;...> <places id:kind:region;...> -> <message|->        14, CP0, CP11
#   h33-v24 <level> <sha256> / h33-v24 line <level> <line>                                        12
#   fixture <name> <seed> <span> <races> <civs> <intensity> <root>, then for that history of the fixture root on the
#       synthetic geography of <seed>: `<name> table <t> <n> <P0-04 8 hash>` (beast_population, monster, site),
#       `<name> events <n> appeared <n> raid <n> driven_off <n> moved <n> floor <n> curse <n> maimed <n> left <n>`
#       (`left`: the driving-offs with the value moved = 1),
#       `<name> rtable <t> <n> <sha256 of Python's repr of the rows>` (the reference's own replay compares these),
#       `<name> kinds <monsters of griffin/hag/hydra/lake_serpent>`, `<name> stat <key> <value>`, `<name> reader -`
#   pending <case> ...                          lines owed: they need a world file of that geography
"""


def sha(b):
    return hashlib.sha256(b).hexdigest()


# ---------------------------------------------------------------------------
# data

def _pdr():
    import p3_data_reference as pdr
    return pdr


def data_lines():
    pdr = _pdr()
    o = []
    for name in m5.MYTH_FIELDS:
        v = pdr.MYTH_ABSENT_061[name]
        o.append("absent monster.%s %s" % (name, "[]" if v in ((), []) else str(v).lower() if isinstance(v, bool) else v))
    for name, _lo, _hi, absent, _shipped in pdr.MONSTERS_FIELDS_061:
        o.append("absent history.monsters.%s %d" % (name, absent))
    o.append("absent derive.creatures.kin []")
    served = pdr.load_root
    pdr.load_root = s9.s6._LOAD_PATCHED[0] if getattr(s9.s6, "_LOAD_PATCHED", None) else served   # the reader itself
    old = pdr.DATA_VERSION
    pdr.use_version("0.61.0")
    try:
        o.append("data named-monsters %s" % pdr.content_hash(ROOT))
        c = pdr.load_root(ROOT, kinds=("monster",))
    finally:
        pdr.use_version(old)
        pdr.load_root = served
    kinds = dict(c["monster"])

    def case(name, base, **edits):
        m = copy.deepcopy(kinds[base])
        m.update(edits)
        msgs = pdr.monster_range_messages_061(m, "monster." + base) + pdr.monster_check_messages_061(m)
        o.append("check %s -> %s" % (name, " | ".join(msgs) if msgs else "-"))
    for key in m5.NEW_KIND_KEYS:
        case("named-%s" % key, key)
    case("lair-biomes-without-ground", "griffin", lair_biomes=("fen",))
    case("lair-ground-biome-empty", "hag", lair_biomes=())
    case("lair-biomes-unknown", "hag", lair_biomes=("fen", "no_such_biome"))
    case("lair-biomes-repeat", "hag", lair_biomes=("fen", "fen"))
    case("curse-permille-without-years", "hag", curse_years=0)
    case("curse-years-without-permille", "hag", curse_permille=0)
    case("myth-not-wild-roams", "undead", roams=1)
    case("myth-not-wild-hero-only", "ymrach", hero_only=True)
    case("myth-not-wild-floor", "undead", floor_rank=1)
    case("myth-not-wild-first-field", "ymrach", floor_rank=1, habitat_min=5, shore_weight=10)
    case("myth-not-wild-lair-ground", "ymrach", lair_ground="high")
    case("roams-with-overruns", "griffin", overruns=("hamlet",), overrun_permille=500)
    case("wild-no-habitat", "lake_serpent", shore_weight=0)
    case("wild-shore-only", "lake_serpent")
    case("range-id-rank", "griffin", id_rank=256)
    case("range-roams", "griffin", roams=9)
    case("range-curse", "hag", curse_permille=501)
    case("enum-lair-ground", "griffin", lair_ground="cave")
    case("enum-prey", "griffin", prey="lake")
    # critic round 10.1: near_people closes monster_myth_wild's chain; monster_own_water follows it directly
    case("myth-not-wild-near-people", "undead", near_people=True)
    case("myth-not-wild-chain-floor-before-near", "ymrach", floor_rank=1, near_people=True)
    case("near-people-wild", "griffin", near_people=True)
    case("own-water-prey-any", "griffin", own_water=True)
    case("own-water-prey-shore", "griffin", own_water=True, prey="shore")
    case("own-water-off-prey-shore", "lake_serpent", own_water=False)
    case("near-people-and-own-water-not-wild", "ymrach", near_people=True, own_water=True)
    case("own-water-with-roams-and-overruns", "griffin", own_water=True, overruns=("hamlet",), overrun_permille=500)
    for name, t in (("tuning-shipped", s9.SHIPPED_TUNING), ("tuning-absent", {}),
                    ("tuning-shore-0", dict(prey_shore_cells=0)), ("tuning-shore-33", dict(prey_shore_cells=33)),
                    ("tuning-curse-501", dict(curse_max_permille=501)), ("tuning-floor-1001", dict(floor_after_permille=1001))):
        msgs = pdr.monsters_tuning_messages_061(t)
        o.append("check %s -> %s" % (name, " | ".join(msgs) if msgs else "-"))
    creatures = ("fen_hag", "griffin", "hydra", "lake_serpent", "great_bat")
    monsters = tuple(sorted(kinds))
    for name, kin in (("kin-shipped", s9.SHIPPED_KIN), ("kin-empty", ()),
                      ("kin-unknown-creature", (("marsh_hag", "hag"),)), ("kin-unknown-monster", (("fen_hag", "crone"),)),
                      ("kin-creature-twice", (("griffin", "griffin"), ("griffin", "hag"))),
                      ("kin-too-many", tuple(("great_bat", "troll") for _ in range(17)))):
        msgs = pdr.creatures_kin_messages([dict(creature=c_, monster=m_) for c_, m_ in kin], creatures, monsters)
        o.append("check %s -> %s" % (name, " | ".join(msgs) if msgs else "-"))
    return o


def catalogue_lines():
    kid, key, ru, su, roles, _vals = m5.KIND_149
    o = ["catalogue counts kinds %d streams %d" % (m5.KIND_COUNT_061, m5.STREAM_COUNT_061),
         "catalogue versions generator %s schema %d history_report %d world_report %d" % (
             m5.GENERATOR_061, m5.SCHEMA_061, m5.HISTORY_FORMAT_061, m5.WORLD_FORMAT_061),
         "catalogue stream %d %s" % (m5.STREAM_COUNT_061, m5.STREAMS_061[0]),
         "catalogue kind %d %s caused 1 region_use %d settlement_use %d salience %d" % (kid, key, ru, su, m5.SALIENCE_149)]
    o += ["catalogue role %d %d %s %d %d %d" % ((kid, i + 1) + tuple(r)) for i, r in enumerate(roles)]
    o += ["catalogue value %d %d %s %d %d sparse" % (k, seq, vk, lo, hi) for k, _key, seq, vk, lo, hi in m5.APPENDED_061]
    o.append("catalogue template 149 %s" % m5.TEMPLATE_149)
    o.append("catalogue clause 48 %s" % m5.CLAUSE_48)
    o.append("catalogue clause 51 %s" % m5.CLAUSE_51)
    o.append("catalogue choice 51 %s" % m5.CHOICE_51_MOVED)   # critic round 10.6
    o.append("catalogue template 48 %s" % m5.TEMPLATE_48_061)
    o.append("catalogue template 51 %s" % m5.TEMPLATE_51_061)
    o.append("catalogue site_ending 10 %s" % m5.ENDING_WORD_10)
    o.append("catalogue stats %s" % ",".join(m5.STATS_061))
    return o


# ---------------------------------------------------------------------------
# the hand grid (20.3): 16 x 16; ocean in columns 0 and 1; a lake at x 6..8, y 6..8; a river along y = 12, x 3..10;
# a fen patch (biome 5) at x 10..13, y 2..4, flat and equal (ties on y, x); a peak at (14, 13); region 2 is the one
# cell (15, 0) (its seed cell), region 3 the lake-shore-free strip y = 15, x 2..15; everything else region 1 with the
# seed cell (4, 4).
GN = 16
FEN, MOOR = 5, 3
SEEDS = {1: (4, 4), 2: (15, 0), 3: (2, 15)}


def grid():
    n = GN
    reg, wat, hab, ele, bio = [0] * (n * n), [0] * (n * n), [0] * (n * n), [0] * (n * n), [0] * (n * n)
    for y in range(n):
        for x in range(n):
            i = y * n + x
            if x < 2:
                wat[i] = 3
                continue
            reg[i] = 2 if (x, y) == (15, 0) else 3 if y == 15 else 1
            if 6 <= x <= 8 and 6 <= y <= 8:
                wat[i] = 2
            elif y == 12 and 3 <= x <= 10:
                wat[i] = 1
            hab[i] = 100 + (x * 7 + y * 13) % 50
            ele[i] = 200 + 10 * x + 3 * y
            bio[i] = MOOR
            if 10 <= x <= 13 and 2 <= y <= 4:
                bio[i], hab[i], ele[i] = FEN, 40, 150
    ele[13 * n + 14] = 900
    hab[5 * n + 5] = 20   # the least habitable cell: the wild cell, and a lake-shore corner is not a shore cell
    hab[6 * n + 5] = 30   # a shore cell
    return dict(n=n, region=reg, water=wat, hab=hab, elev=ele, biome=bio)


def free_cells(g, rid, taken):
    n = g["n"]
    return [(x, y, g["hab"][y * n + x], g["elev"][y * n + x]) for y in range(n) for x in range(n)
            if g["region"][y * n + x] == rid and g["water"][y * n + x] == 0 and (x, y) not in taken]


def lair_case(g, rid, ground, biomes, taken):
    """6.3: (x, y, how): how 0 from the candidate set, 1 the wild cell of P5-02 6.6.1, 2 the region's seed cell."""
    n = g["n"]
    F = free_cells(g, rid, taken)
    cell = m5.lair_rank(ground, F, lambda x, y: g["biome"][y * n + x] in biomes,
                        lambda x, y: m5.is_shore(g["water"], n, x, y))
    if cell is not None and (ground != "any" or F):
        return cell + (0,)
    cell = m5.lair_rank("any", F)
    if cell is not None:
        return cell + (1,)
    return SEEDS[rid] + (2,)


def grid_lines():
    g = grid()
    n = g["n"]
    o = ["grid g16 %d" % n]
    for layer in ("region", "water", "hab", "elev", "biome"):
        o.append("g16 %s %s" % (layer, ",".join(str(v) for v in g[layer])))
    sc = m5.shore_counts(g["region"], g["water"], n)
    for r in (1, 2, 3):
        o.append("shore g16 %d -> %d" % (r, sc.get(r, 0)))
    shore = [(x, y) for y in range(n) for x in range(n) if g["region"][y * n + x] == 1 and g["water"][y * n + x] == 0 and
             m5.is_shore(g["water"], n, x, y)]
    fen = [(x, y) for y in range(2, 5) for x in range(10, 14)]
    cases = (
        ("any", 1, "any", (), ()),
        ("any-taken", 1, "any", (), ((5, 5),)),
        ("any-empty", 2, "any", (), ((15, 0),)),
        ("high", 1, "high", (), ()),
        ("high-peak-taken", 1, "high", (), ((14, 13),)),
        ("high-empty", 2, "high", (), ((15, 0),)),
        ("biome", 1, "biome", (FEN,), ()),
        ("biome-tie", 1, "biome", (FEN,), ((10, 2), (11, 2))),
        ("biome-two", 1, "biome", (FEN, MOOR), ()),
        ("biome-none", 1, "biome", (9,), ()),
        ("biome-all-taken", 1, "biome", (FEN,), tuple(fen)),
        ("biome-empty-region", 2, "biome", (FEN,), ((15, 0),)),
        ("shore", 1, "lake_shore", (), ()),
        ("shore-taken", 1, "lake_shore", (), ((5, 6),)),
        ("shore-all-taken", 1, "lake_shore", (), tuple(shore)),
        ("shore-none", 3, "lake_shore", (), ()),
        ("shore-empty-region", 2, "lake_shore", (), ((15, 0),)),
    )
    for name, rid, ground, biomes, taken in cases:
        x, y, how = lair_case(g, rid, ground, set(biomes), set(taken))
        o.append("lair %s g16 %d %s %s %s -> %d %d %d" % (
            name, rid, ground, ",".join(str(b) for b in biomes) or "-",
            ";".join("%d:%d" % t for t in taken) or "-", x, y, how))
    for x, y, c in ((2, 7, 4), (2, 7, 3), (12, 7, 4), (13, 7, 4), (9, 9, 1), (10, 10, 1), (10, 10, 2), (7, 2, 4),
                    (7, 2, 3), (15, 15, 4), (15, 15, 7), (15, 15, 9), (4, 13, 1), (2, 0, 1), (2, 0, 4), (2, 0, 6),
                    (7, 7, 1), (7, 7, 32)):
        o.append("near g16 %d %d %d -> %d" % (x, y, c, 1 if m5.near_lake_cell(g["water"], n, x, y, c) else 0))
    return o


# ---------------------------------------------------------------------------
# critic round: the hand grid of lake bodies (10.3), 16 x 16, water only. Column 0 is ocean (3).
#   A  (2,2) (3,2) (2,3) (3,3) joined to (4,4) and (5,5) through diagonals only: one body
#   B  (5,8) (5,9) and C (7,8) (7,9): two bodies; the land cell (6,8) touches both
#   D  (10,10) and E (12,10) with a river cell (11,10) between them: two bodies
#   F  (1,12) beside the ocean cell (0,12): the ocean is no part of it
#   G  (15,15) in the corner
#   H  (10,2) (11,3): a diagonal pair; I (13,2): two cells from H, its own body
WN = 16
W16_LAKES = ((2, 2), (3, 2), (2, 3), (3, 3), (4, 4), (5, 5), (5, 8), (5, 9), (7, 8), (7, 9), (10, 10), (12, 10),
             (1, 12), (15, 15), (10, 2), (11, 3), (13, 2))
W16_RIVERS = ((11, 10), (6, 9), (4, 3))   # (6,9) lies between B and C, (4,3) beside A's diagonal step


def water16():
    wat = [0] * (WN * WN)
    for y in range(WN):
        wat[y * WN] = 3
    for x, y in W16_LAKES:
        wat[y * WN + x] = 2
    for x, y in W16_RIVERS:
        wat[y * WN + x] = 1
    return wat


def body_names(lab, n):
    """{label: 'x:y' of the body's first cell in row-major order}: a name that does not depend on the numbering."""
    out = {}
    for i, v in enumerate(lab):
        if v and v not in out:
            out[v] = "%d:%d" % (i % n, i // n)
    return out


def water_lines():
    n = WN
    wat = water16()
    lab = m5.lake_bodies(wat, n)
    names = body_names(lab, n)
    o = ["grid w16 %d" % n, "w16 water %s" % ",".join(str(v) for v in wat)]
    o.append("bodies w16 -> %d %s" % (len(names), ";".join(names[k] for k in sorted(names))))
    for a, b in (((2, 2), (3, 3)), ((3, 3), (4, 4)), ((2, 2), (5, 5)), ((5, 8), (5, 9)), ((5, 8), (7, 8)), ((5, 9), (7, 9)),
                 ((10, 10), (12, 10)), ((10, 2), (11, 3)), ((11, 3), (13, 2)), ((10, 2), (13, 2)), ((1, 12), (15, 15)),
                 ((5, 5), (5, 8))):
        o.append("same_body w16 %d %d %d %d -> %d" % (a + b + (1 if lab[a[1] * n + a[0]] == lab[b[1] * n + b[0]] else 0,)))
    for x, y in ((1, 2), (4, 2), (3, 4), (6, 6), (6, 5), (4, 5), (6, 8), (6, 7), (11, 9), (11, 11), (9, 10), (13, 10),
                 (1, 6), (1, 11), (2, 12), (15, 14), (14, 15), (14, 14), (12, 2), (11, 2), (10, 3), (12, 3), (8, 8), (0, 12)):
        own = m5.own_bodies(lab, n, x, y)
        o.append("own w16 %d %d -> %s" % (x, y, ";".join(names[k] for k in sorted(own)) or "-"))
    for name, lx, ly, ux, uy, c in (
            ("same-lake", 1, 2, 3, 6, 4),             # lair on A's shore; (3,6) is within 4 of A's cells
            ("same-lake-far-end", 1, 2, 9, 5, 4),     # within 4 of (5,5), A's diagonal tail
            ("same-lake-one-short", 1, 2, 10, 5, 4),  # 5 from (5,5); H at (10,2) is near but not the lair's
            ("other-lake-near", 1, 2, 12, 5, 4),      # near H and I, across land from A
            ("two-lakes-west", 6, 8, 2, 9, 4),        # the lair touches B and C; the settlement lies by B
            ("two-lakes-east", 6, 8, 10, 7, 4),       # by C
            ("two-lakes-east-one-short", 6, 8, 12, 7, 4),   # 5 from C's column; E (12,10) is near but not the lair's
            ("river-does-not-join", 9, 10, 15, 10, 4),      # lair on D; the settlement is near E only
            ("river-other-side", 13, 10, 15, 10, 4),        # lair on E
            ("diagonal-lair-touches-nothing", 6, 6, 6, 4, 4),   # (6,6) meets (5,5) by a corner only: no own water
            ("sea-shore-lair", 1, 6, 2, 4, 4),        # the lair's water neighbour is the ocean: no own water; A is near
            ("fallback-lair-inland", 8, 13, 8, 12, 4),      # no lake neighbour: no own water, though B and C are near
            ("lake-by-the-sea", 2, 12, 4, 12, 4),     # F's shore
            ("corner-c4", 15, 14, 15, 11, 4),
            ("corner-c3", 15, 14, 15, 11, 3),
            ("edge-window", 14, 15, 11, 15, 4),
            ("c1-adjacent", 12, 2, 14, 1, 1),         # the lair touches I only; (14,1) meets I by a corner
            ("c1-other-body", 12, 2, 9, 1, 1),        # (9,1) meets H by a corner; H is not the lair's
            ("between-h-and-i", 12, 3, 9, 1, 1),      # (12,3) touches H by (11,3)
            ("c32-whole-map", 1, 6, 8, 8, 32)):       # c covers the map; a lair on the sea still has no water
        own = m5.own_bodies(lab, n, lx, ly)
        o.append("own_prey %s w16 %d %d %d %d %d -> %d %d" % (
            name, lx, ly, ux, uy, c, 1 if m5.near_lake_cell(wat, n, ux, uy, c) else 0,
            1 if m5.on_own_water(lab, n, ux, uy, c, own) else 0))
    return o


def hops_of(borders, r0):
    nb = {}
    for a, b in borders:
        nb.setdefault(a, set()).add(b)
        nb.setdefault(b, set()).add(a)
    d = {r0: 0}
    fifo = [r0]
    i = 0
    while i < len(fifo):
        x = fifo[i]
        i += 1
        for y in sorted(nb.get(x, ())):
            if y not in d:
                d[y] = d[x] + 1
                fifo.append(y)
    return d


def critic_lines():
    o = water_lines()
    CHAIN = ((1, 2), (2, 3), (3, 4), (4, 5))            # 1 - 2 - 3 - 4 - 5; region 6 has no border
    RING = ((1, 2), (2, 3), (3, 4), (4, 1), (4, 5))
    for name, rng, borders, peopled, r in (
            ("own-region", 1, CHAIN, (3,), 3), ("one-hop", 1, CHAIN, (3,), 2), ("two-hops-range-1", 1, CHAIN, (3,), 1),
            ("two-hops-range-2", 2, CHAIN, (3,), 1), ("three-hops-range-2", 2, CHAIN, (4,), 1),
            ("range-0-own", 0, CHAIN, (2,), 2), ("range-0-next", 0, CHAIN, (2,), 1), ("no-people", 3, CHAIN, (), 3),
            ("unreachable", 9, CHAIN, (6,), 3), ("unreachable-own", 0, CHAIN, (6,), 6), ("isolated-region", 9, CHAIN, (1, 2, 3), 6),
            ("nearest-of-two", 1, CHAIN, (1, 5), 4), ("neither-of-two", 1, CHAIN, (1, 5), 3),
            ("ring-short-way", 1, RING, (1,), 4), ("ring-two", 1, RING, (1,), 3), ("ring-tail", 2, RING, (1,), 5),
            ("no-borders", 1, (), (1,), 1), ("no-borders-other", 5, (), (1,), 2)):
        got = m5.near_people_ok(hops_of(borders, r), set(peopled), rng)
        o.append("people %s %d %s %s %d -> %d" % (name, rng, ",".join("%d-%d" % b for b in borders) or "-",
                                                  ",".join(str(p) for p in peopled) or "-", r, 1 if got else 0))
    for name, cp, cy, raids in (
            ("first-lays", 60, 40, ((3, 7, 1000),)),
            ("renewal-is-silent", 60, 40, ((3, 7, 1000), (3, 7, 1009))),
            ("last-year-of-the-wasting", 60, 40, ((3, 7, 1000), (3, 7, 1039))),
            ("at-until-lays-again", 60, 40, ((3, 7, 1000), (3, 7, 1040))),
            ("renewal-moves-until", 60, 40, ((3, 7, 1000), (3, 7, 1030), (3, 7, 1060), (3, 7, 1069), (3, 7, 1100), (3, 7, 1140))),
            ("other-region", 60, 40, ((3, 7, 1000), (4, 7, 1001), (3, 7, 1002), (4, 7, 1041))),
            ("other-monster", 60, 40, ((3, 7, 1000), (3, 8, 1001), (3, 7, 1002), (3, 8, 1003))),
            ("same-year-twice", 60, 40, ((3, 7, 1000), (3, 7, 1000))),
            ("one-year", 60, 1, ((3, 7, 1000), (3, 7, 1000), (3, 7, 1001))),
            ("kind-without-a-wasting", 0, 0, ((3, 7, 1000), (3, 7, 1001))),
            ("thousand-years", 500, 1000, ((1, 1, 0), (1, 1, 999), (1, 1, 1998), (1, 1, 2999)))):
        ws, vals = [], []
        for i, (r, m, y) in enumerate(raids):
            vals.append(m5.curse_value(ws, r, m, y, cp, cy))
            if cp > 0:   # 6.7's state rule, unchanged: every such raid sets or replaces the entry
                m5.wasting_lay(ws, r, m, y + cy, cp, 900 + i)
        o.append("curse %s %d %d %s -> %s" % (name, cp, cy, ";".join("%d:%d:%d" % x for x in raids),
                                              ",".join(str(v) for v in vals)))
    return o


# ---------------------------------------------------------------------------
# vectors

def floor_decision(Y, E, f, created, quiet, quiet_left, order, cands):
    """6.8 as a pure function: order [(rank, kind, ever created)], cands {kind: [(region, H)]} (the regions passing
    the islet, caps and habitat tests). ('floor', kind, region), ('waits',) or ('nothing',)."""
    if f <= 0 or created or Y < m5.floor_year(E, f):
        return ("nothing",)
    order = [x for x in order if x[0] > 0]
    if not order or any(x[2] for x in order):
        return ("nothing",)
    if quiet and quiet_left <= 0:
        return ("waits",)
    pick = m5.floor_pick([(r, k) for r, k, _b in order], lambda k: cands.get(k, []))
    return ("waits",) if pick is None else ("floor",) + pick


def vector_lines():
    import p3_names_reference as pnr
    o = []
    for ranks in ((0,) * 9, (0,) * 9 + (1,) * 4, (1, 0, 0, 0, 0, 0, 0, 0, 0), (0, 2, 0, 1, 0, 1, 0, 2, 0),
                  (0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 1, 0, 0), (3, 2, 1), (255, 0, 255, 0), (0,)):
        got = m5.kinds_in_id_order([(i, dict(id_rank=r)) for i, r in enumerate(ranks)])
        o.append("ids %s -> %s" % (",".join(str(r) for r in ranks), ",".join(str(i) for i, _d in got)))
    for rows, shore, sw, hm in (
            (((120, 900), (80, 700)), 0, 0, 400), (((120, 900), (80, 700)), 0, 0, 0), (((443, 900),), 0, 0, 400),
            (((444, 900),), 0, 0, 400), (((445, 900),), 0, 0, 400), ((), 149, 1000, 150), ((), 150, 1000, 150),
            ((), 151, 1000, 150), (((100, 500),), 100, 1000, 150), (((100, 499),), 100, 1000, 150),
            (((1, 999),), 0, 0, 0), (((1, 1000),), 0, 0, 0), ((), 0, 1000, 0), ((), 1, 999, 0), ((), 1, 1000, 0),
            (((1000000, 1000), (1000000, 1000)), 1000000, 100000, 1), (((7, 0), (9, 250)), 3, 250, 2),
            (((7, 0), (9, 250)), 3, 250, 3), (((7, 0), (9, 250)), 3, 250, 4)):
        h = m5.habitat_value([("b%d" % i, c) for i, (c, _w) in enumerate(rows)],
                             {"b%d" % i: w for i, (_c, w) in enumerate(rows)}, shore, sw)
        o.append("habitat %s %d %d %d -> %d %d" % (";".join("%d:%d" % r for r in rows) or "-", shore, sw, hm, h,
                                                    1 if m5.habitat_ok(h, hm) else 0))
    o += grid_lines()
    for odds, drive in ((300, 400), (0, 400), (1000, 0), (650, 1000)):
        for u in sorted({0, max(0, odds - 1), min(999, odds), min(999, odds + (1000 - odds) * drive // 1000 - 1) if
                         odds < 1000 and drive else 0, min(999, odds + (1000 - odds) * drive // 1000), 999}):
            for led in (0, 1):
                for hero in (0, 1):
                    o.append("hunt %d %d %d %d %d -> %s" % (u, odds, drive, led, hero,
                                                            m5.hunt_outcome_061(u, odds, drive, bool(led), bool(hero))))
    R = lambda *xs: xs   # noqa: E731
    for name, h, holds, hm, regs in (
            ("no-target", 2, 0, 0, R((1, 0, 0, 0, 500), (2, 3, 0, 0, 500))),
            ("one-target", 2, 0, 0, R((1, 0, 0, 0, 500), (2, 1, 0, 0, 77))),
            ("three-capped", 2, 0, 0, R((1, 0, 0, 0, 9), (2, 1, 0, 0, 1), (3, 2, 0, 0, 1000000), (4, 2, 0, 0, 2000000))),
            ("open-lair", 2, 0, 0, R((1, 0, 0, 0, 9), (2, 1, 0, 1, 500), (3, 2, 0, 0, 40))),
            ("islet", 2, 0, 0, R((1, 0, 0, 0, 9), (2, 1, 1, 0, 500), (3, 1, 0, 0, 40))),
            ("hops", 2, 0, 0, R((1, 0, 0, 0, 9), (2, 1, 0, 0, 5), (3, 2, 0, 0, 6), (4, 3, 0, 0, 7))),
            ("hops-1", 1, 0, 0, R((1, 0, 0, 0, 9), (2, 1, 0, 0, 5), (3, 2, 0, 0, 6))),
            ("unreachable", 2, 0, 0, R((1, 0, 0, 0, 9), (2, -1, 0, 0, 5))),
            ("habitat-zero", 2, 0, 0, R((1, 0, 0, 0, 9), (2, 1, 0, 0, 0), (3, 1, 0, 0, 1))),
            ("habitat-min", 2, 0, 400, R((1, 0, 0, 0, 900), (2, 1, 0, 0, 399), (3, 1, 0, 0, 400))),
            ("holds", 2, 1, 0, R((1, 0, 0, 0, 500), (2, 1, 0, 0, 77))),
            ("roams-0", 0, 0, 0, R((1, 0, 0, 0, 500), (2, 1, 0, 0, 77)))):
        info = {r[0]: r for r in regs}
        t = [] if holds or h <= 0 else m5.roam_targets(
            {r[0]: r[1] for r in regs if r[1] >= 0}, h, [r[0] for r in regs], lambda r: bool(info[r][2]),
            lambda r: bool(info[r][3]), lambda r: info[r][4], hm)
        o.append("roam %s %d %d %d %s -> %s" % (name, h, holds, hm, ";".join("%d:%d:%d:%d:%d" % r for r in regs),
                                                ";".join("%d:%d" % x for x in t) or "-"))
        o.append("moved %s -> %d" % (name, 1 if t else 0))   # critic round 10.5
    for seed, year, monster, ws in ((42, 1200, 7, (1, 1000000, 1000000)), (42, 1201, 7, (1, 1000000, 1000000)),
                                    (42, 1200, 8, (1, 1000000, 1000000)), (7, 5999, 1, (5, 6)), (7, 0, 1000000, (1,)),
                                    (0, 3000, 33, (400, 77, 1, 9000)), (2 ** 64 - 1, 11999, 2, (3, 3, 3))):
        u = pnr.draw_named(seed, "hist.monsters.roam", year, monster, 0, 0)
        o.append("roam_pick %d %d %d %s -> %d" % (seed, year, monster, ",".join(str(w) for w in ws), pnr.weighted(u, list(ws))))
    for name, cmax, g0, ops in (
            ("laid", 150, (1000, 1000), ("L:1:7:1040:60:900", "G:1000", "G:1039", "G:1040")),
            ("replaced", 150, (1000, 1000), ("L:1:7:1040:60:900", "G:1010", "L:1:7:1060:60:950", "G:1040", "G:1059", "G:1060")),
            ("two-capped", 150, (1000, 950), ("L:1:7:1040:60:900", "L:1:8:1050:100:901", "L:2:8:1050:100:902", "G:1000",
                                              "G:1040", "G:1050")),
            ("cap-0", 0, (1000, 1000), ("L:1:7:1040:60:900", "G:1000")),
            ("floor-500", 500, (540, 900), ("L:1:7:1040:60:900", "L:2:7:1040:500:901", "G:1000")),
            ("floor-500-below", 150, (520, 500), ("L:1:7:1040:60:900", "L:2:7:1040:60:901", "G:1000")),
            ("quiet-first-year", 150, (1000, 1000), ("L:1:7:1040:60:900", "G:1025", "G:1050")),
            ("outlives", 150, (900, 1000), ("L:1:7:1040:60:900", "G:1039"))):
        ws, outs = [], []
        for op in ops:
            p = op.split(":")
            if p[0] == "L":
                m5.wasting_lay(ws, int(p[1]), int(p[2]), int(p[3]), int(p[4]), int(p[5]))
            else:
                g = m5.wasting_growth(ws, int(p[1]), {1: g0[0], 2: g0[1]}, cmax)
                outs.append("%d,%d" % (g[1], g[2]))
        o.append("wasting %s %d %d,%d %s -> %s %d" % (name, cmax, g0[0], g0[1], " ".join(ops), ";".join(outs), len(ws)))
    for E, f in ((6000, 600), (6000, 0), (2000, 600), (12000, 1000), (1999, 999), (6000, 1)):
        o.append("floor_year %d %d -> %d" % (E, f, m5.floor_year(E, f)))
    # floor kinds as the shipped ranks: hydra 12 rank 1, lake_serpent 13 rank 2, griffin 10 rank 3, hag 11 rank 4
    ORD = ((3, 10, 0), (4, 11, 0), (1, 12, 0), (2, 13, 0))
    for name, Y, E, f, created, quiet, left, order, cands in (
            ("before-year", 3599, 6000, 600, 0, 0, 0, ORD, {12: [(4, 500)]}),
            ("at-year-hydra", 3600, 6000, 600, 0, 0, 0, ORD, {12: [(4, 500), (9, 800), (2, 800)], 13: [(1, 999)]}),
            ("no-fen-serpent", 3600, 6000, 600, 0, 0, 0, ORD, {13: [(6, 150), (3, 150)], 10: [(1, 9)], 11: [(1, 9)]}),
            ("griffin", 4000, 6000, 600, 0, 0, 0, ORD, {10: [(8, 1)], 11: [(1, 9000)]}),
            ("hag-last", 4000, 6000, 600, 0, 0, 0, ORD, {11: [(1, 9000), (5, 9000)]}),
            ("kind-already-dead", 4000, 6000, 600, 0, 0, 0, ((3, 10, 0), (4, 11, 1), (1, 12, 0), (2, 13, 0)),
             {12: [(4, 500)]}),
            ("cap-full-waits", 4000, 6000, 600, 0, 0, 0, ORD, {}),
            ("created-this-step", 4000, 6000, 600, 1, 0, 0, ORD, {12: [(4, 500)]}),
            ("quiet-none-left", 4000, 6000, 600, 0, 1, 0, ORD, {12: [(4, 500)]}),
            ("quiet-one-left", 4000, 6000, 600, 0, 1, 1, ORD, {12: [(4, 500)]}),
            ("off", 4000, 6000, 0, 0, 0, 0, ORD, {12: [(4, 500)]}),
            ("no-floor-kind", 4000, 6000, 600, 0, 0, 0, ((0, 10, 0), (0, 11, 0)), {10: [(4, 500)]}),
            ("equal-ranks", 4000, 6000, 600, 0, 0, 0, ((2, 11, 0), (2, 10, 0)), {10: [(4, 5)], 11: [(4, 500)]})):
        got = floor_decision(Y, E, f, bool(created), bool(quiet), left, order, cands)
        o.append("floor %s %d %d %d %d %d %d %s %s -> %s" % (
            name, Y, E, f, created, quiet, left, ";".join("%d:%d:%d" % x for x in order),
            ";".join("%d=%s" % (k, ",".join("%d:%d" % c for c in cs)) for k, cs in sorted(cands.items())) or "-",
            " ".join(str(x) for x in got)))
    o += critic_lines()
    return o


# ---------------------------------------------------------------------------
# reader cases on H33 (11); CP11

READER_CASES = (
    # name, table, key of the row, column, new value (20.3: by corruption; the C++ test makes the same edit)
    ("n1-ending-11", "site", 111, 13, 11),   # an ended lair: on an open site an older check fires first
    ("n2-origin-year", "site", 112, 9, 9998),
    ("n3-ending-event", "site", 111, 12, 2090),
    ("n4-lair-of-another-monster", "site", 112, 8, 36),
    ("n5-lair-site", "monster", 37, 3, 111),
    ("n6-overlap", "site", 22, 11, 4115),
    ("n7-curse-1001", "event_value", (2093, 3), 2, 1001),
    ("n7-maimed-2", "event_value", (2087, 1), 2, 2),
    ("n7-moved-2", "event_value", (2090, 2), 2, 2),   # critic round 10.5: the griffin's driving off
    ("n7-floor-2", "event_value", (2085, 1), 2, 2),
    ("n8-second-floor", "event_value+", (2088, 1), 2, 1),
    ("n4-cause", "event_cause", (2091, 2090), 1, 2089),
)


def h33_rows():
    import fa_04_orders_reference as f4
    import p3_report_reference as prr
    prr.use_version("0.61.0")
    db = prr.fixture_db("h33-v24")
    return f4.rows_of_db(db), db


def corrupt(res, table, key, col, value):
    res = {k: ([tuple(r) for r in v] if isinstance(v, list) else v) for k, v in res.items()}
    if table.endswith("+"):
        t = table[:-1]
        res[t] = sorted(res[t] + [tuple(key) + (value,)])
        return res
    rows = res[table]
    for i, r in enumerate(rows):
        if (r[0] == key) if not isinstance(key, tuple) else (tuple(r[:len(key)]) == key):
            r = list(r)
            r[col] = value
            rows[i] = tuple(r)
            break
    else:
        raise KeyError((table, key))
    if table == "event_cause":
        rows.sort()
    return res


def reader_lines():
    res, _db = h33_rows()
    o = []
    clean = m5.myth_reader_problems(res)
    o.append("reader clean -> %s" % (clean[0] if clean else "-"))
    for name, table, key, col, value in READER_CASES:
        got = m5.myth_reader_problems(corrupt(res, table, key, col, value), first=True)
        o.append("reader %s -> %s" % (name, got[0] if got else "-"))
    return o


class _Ctx:
    """The little of a creatures context CP11 reads."""

    def __init__(self, kinds):
        self.kinds = [(i + 1, k) for i, k in enumerate(kinds)]

        class W:
            monster_keys = ("griffin", "hag", "hydra", "lake_serpent", "troll")
        self.w = W()


def cp11_lines():
    import p6_08a_creatures_reference as cr
    ctx = _Ctx(("fen_hag", "griffin", "hydra", "lake_serpent", "great_bat"))
    kin = cr.kin_text(s9.SHIPPED_KIN)
    o = ["cp11 kin-text %s" % kin]

    def P(*xs):
        return [(i, k) + (0,) * 5 + (r,) for i, k, r in xs]
    for name, kn, living, places in (
            ("clean", kin, (("hag", 4), ("griffin", 9)), ((1, 1, 5), (2, 2, 4), (3, 5, 4))),
            ("hag-shares", kin, (("hag", 4), ("griffin", 9)), ((1, 1, 5), (2, 1, 4), (3, 2, 9))),
            ("griffin-shares", kin, (("hag", 4), ("griffin", 9)), ((1, 1, 5), (2, 2, 9))),
            ("dead-kin-does-not-count", kin, (), ((1, 1, 4), (2, 2, 9))),
            ("other-kind-in-region", kin, (("troll", 4),), ((1, 1, 4),)),
            ("empty-kin", "", (("hag", 4),), ((1, 1, 4),)),
            ("cp0-unknown-creature", "marsh_hag:hag", (("hag", 4),), ((1, 1, 5),)),
            ("cp0-unknown-monster", "fen_hag:crone", (("hag", 4),), ((1, 1, 5),))):
        got = cr.cp11_problem(ctx, P(*places), kn, list(living))
        o.append("cp11 %s %s %s %s -> %s" % (name, kn or "-", ";".join("%s:%d" % x for x in living) or "-",
                                             ";".join("%d:%d:%d" % x for x in places), got or "-"))
    return o


def h33_lines():
    import p3_report_reference as prr
    res, db = h33_rows()
    w = prr.load_world(db)
    o = []
    for lv in ("full", "summary"):
        o.append("h33-v24 %s %s" % (lv, sha(prr.report(w, lv))))
    full = prr.report(w, "full").decode("latin-1").split("\n")
    o += ["h33-v24 line full %s" % ln for ln in full if ln.split(" = ")[0] in m5.STATS_061]
    o += ["h33-v24 line full %s" % ln for ln in full if ln.startswith(("  m36 ", "  m37 ", "  m38 ", "  si110 ", "  si111 ",
                                                                         "  si112 ", "  si113 "))]
    for t in ("monster_kind", "monster", "site", "event_kind", "event_kind_role", "event_kind_value"):
        import fa_04_orders_reference as f4
        o.append("h33-v24 table %s %d %s" % (t, len(res[t]), f4.table_hash(res[t])))
    return o


# ---------------------------------------------------------------------------
# the fixture root's histories

def syn_data():
    import fa_02_faiths_reference as f2
    import p6_02_roads_model as rm
    s9.use_061()
    rm.DATA = s9.s6.roads_tuning("shipped", ROOT)
    s9._catalogue()
    stripped = s9.s6.stripped_root(ROOT)
    base, blight, rv = f2.data_of_root(stripped)
    return f2.data_036("shipped", base, blight, rv, vassal_root=f2.stripped_root(stripped))


def syn_case(seed, dat):
    import p3_conflict_reference as pcr
    case = pcr.STRESS_CASES.get(seed, pcr.synthetic_case(seed))
    inp, _g = pcr.synthetic_inputs(seed, dat, case)
    inp.params["activity"] = "normal"
    res = pcr.history_stage(dat, inp)
    return case, res


def history_lines(name, res):
    """`table`: the P0-04 8 hash of the three monster tables (as p5-02-monsters.txt); `events`: the count and those of
    kinds 44, 48, 51 and 149 and of the three sparse values; `rtable`: sha256 of Python's repr of every history
    table's rows (compared by the reference's own replay, as p6-02-roads.txt's `table history`)."""
    import fa_04_orders_reference as f4
    o = []
    for t, n in (("beast_population", 4), ("monster", 11), ("site", 14)):
        o.append("%s table %s %d %s" % (name, t, len(res[t]), m5.table_hash(n, res[t])))
    x = m5.Rows(res)
    cnt = lambda key: len(x.events_of(key))                                          # noqa: E731
    val = lambda key, vk: sum(1 for e in x.events_of(key) if m5._val(x, e[0], vk))   # noqa: E731
    o.append("%s events %d appeared %d raid %d driven_off %d moved %d floor %d curse %d maimed %d left %d" % (
        name, len(res["event"]), cnt("monster_appeared"), cnt("monster_raid"), cnt("monster_driven_off"),
        cnt("monster_moved"), val("monster_appeared", "floor"), val("monster_raid", "curse"),
        val("monster_driven_off", "maimed"), val("monster_driven_off", "moved")))
    for tb in f4.REPLAY_TABLES:
        if tb in res:
            o.append("%s rtable %s %d %s" % (name, tb, len(res[tb]), f4.table_hash(res[tb])))
    c = s9.census(res)
    o.append("%s kinds %s" % (name, "/".join(str(c[k]) for k in m5.NEW_KIND_KEYS)))
    o += ["%s stat %s %s" % (name, k, c[k]) for k in m5.STATS_061]
    bad = m5.myth_reader_problems(res)
    o.append("%s reader %s" % (name, bad[0] if bad else "-"))
    return o


def fixture_lines():
    import p6_02_roads_model as rm
    dat = syn_data()
    o = []
    try:
        for seed in SYN_SEEDS:
            case, res = syn_case(seed, dat)
            name = "named-syn-%d" % seed
            o.append("fixture %s %d %d %s %s %s named-monsters" % ((name, seed) + tuple(case)))
            o += history_lines(name, res)
    finally:
        rm.DATA = None
    return o


def world_lines(inputs):
    import p3_report_reference as prr
    o = []
    for name, seed, size, root in WORLD_CASES:
        path = os.path.join(inputs, name + ".db") if inputs else None
        if not path or not os.path.exists(path):
            o.append("pending %s seed %d size %d data %s" % (name, seed, size, root))
            continue
        # 20.1 item 3: a shipped-world line is recorded only when the replay equals the world file in every history
        # table (the file gives the geography; no line below is copied from it)
        diffs, res = s9.replay_differences(path, root=os.path.join(REPO, root))
        if diffs:
            raise SystemExit("%s: the replay differs from the world file, nothing recorded: %s" % (name, diffs[0][:300]))
        o.append("world %s %d %d %s" % (name, seed, size, root))
        o += history_lines(name, res)
        # 20.4: both history reports. The report reference reads the stored history tables, which the gate above
        # has just shown equal to the replay's.
        s9.use_061()
        prr.use_version("0.61.0")
        w = prr.load_world(path)
        for lv in ("full", "summary"):
            o.append("%s report %s %s" % (name, lv, sha(prr.report(w, lv))))
    return o


def golden_text(inputs=None):
    s9.use_061()
    o = [HEADER.rstrip("\n")]
    o += data_lines() + catalogue_lines() + vector_lines() + reader_lines() + cp11_lines() + h33_lines()
    o += fixture_lines() + world_lines(inputs)
    return "\n".join(o) + "\n"


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    inputs = os.path.abspath(argv[argv.index("--inputs") + 1]) if "--inputs" in argv else None
    if len(argv) > 1 and argv[0] in ("golden", "vectors") and argv[1] not in ("-",) and not argv[1].startswith("--"):
        argv = [argv[0], os.path.abspath(argv[1])] + list(argv[2:])
    os.chdir(REPO)   # L-A33: the older references read "game/data" by a relative path (integration note D-19)
    if argv[0] == "vectors":
        s9.use_061()
        sys.stdout.write("\n".join(data_lines() + catalogue_lines() + vector_lines() + cp11_lines()) + "\n")
        return 0
    if argv[0] == "golden":
        text = golden_text(inputs)
        path = argv[1] if len(argv) > 1 and not argv[1].startswith("--") else GOLDEN
        if path == "-":
            sys.stdout.write(text)
        else:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
        return 0
    if argv[0] == "check":
        with open(GOLDEN, encoding="utf-8", newline="") as f:
            same = f.read() == golden_text(inputs)
        print("committed golden file is %s" % ("current" if same else "NOT current"))
        return 0 if same else 1
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
