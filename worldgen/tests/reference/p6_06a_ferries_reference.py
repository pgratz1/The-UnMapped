#!/usr/bin/env python3
"""P6-06a ferry crossings and mark sizes: the test writer's independent reference (docs/specs/p6-06a-ferries-and-mark-
sizes.md r1). Written from the spec alone, never from C++ output.

The rules themselves live in the stage references they change, behind a switch:
  p6_03_routes_reference.py      use_050(): the ferry road (2.1 to 2.5), W1 and W7 (2.7), [routes] v9 (2.8), pass 3a (2.9)
  p6_05_land_marks_reference.py  use_050(): M6 by its dead, M9 by the years its town stood (3.1), the raid fields (3.2),
                                 the youngest shown mark (4)
This module adds what belongs to P6-06a alone: RoadIndex's ferry, crossing and width_at (2.7), the ferry corruptions of
the reader, the marks grids of 9, the radius vectors of 3.3, the ferry world (2.10, FE2), the identity golden (5) and a
check-world that replays `road` and `land_mark` of any world.

Commands:
  golden [--check] [--inputs DIR]      worldgen/tests/golden/p6-06a-ferries.txt
  identity [--check] [--inputs DIR] [--cli CLI]
                                       worldgen/tests/golden/p6-06a-identity.txt (from a 0.49.0 CLI; see `inputs`)
  inputs                               the 0.49.0 input worlds (inputs049.sh of the notes does the same by shell)
  check-world --db WORLD [--tuning NAME|DIR] [--cli CLI]
                                       replays table road (ferries included) and table land_mark of a world, by its
                                       generator version (0.50.0 or later: the P6-06a rules)
  selfcheck                            the hand values of the notes
Readings F-T1 to F-T12 are numbered in docs/reviews/p6-06a-tests-notes.md.
"""
import hashlib
import os
import subprocess
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
import p6_03_routes_reference as rt          # noqa: E402
import p6_05_land_marks_reference as mk      # noqa: E402

REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))
VERSION = "0.63.0"   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09b (L-M1): 0.62.0, schema 37, v22; P6-09a (L-M1 as L-A1): 0.61.0, schema 36, v21; P6-09d (L-M1): 0.60.0, v19 (P6-09: 0.59.0, v18); P6-09 (L-M1): schema 35 (P6-08d: 0.58.0, 34); P6-08d (L-M1): schema 34 (P6-08a: 0.57.0, 33); P6-08a (L-M1): schema 33 (P6-08c: 0.56.0, 32); P6-08c (L-M1): schema 32 (P6-08b: 0.55.0, 31); P6-08b (L-M1): schema 31 (P6-08: 0.54.0, 30); P6-08 (L-M1): schema 30, report v13, no rule here changes (P6-07a: 0.53.0, 29, v12)
SCHEMA = 38   # P6-09e (L-M1): 0.63.0, schema 38, v23; P6-09a (L-M1 as L-A1): schema 36, v21 (the constants had stayed at 0.54.0: 30, v13)
REPORT_HEADER = "# worldgen report v23"   # P6-09e (L-M1): 0.63.0, schema 38, v23
SCHEMA_REFUSAL = "world schema version 26, this build reads 38"   # P6-09e (L-M1): 0.63.0, schema 38, v23
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-06a-ferries.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-06a-identity.txt")
FERRY_ROOT = os.path.join(REPO, "worldgen", "tests", "data", "ferry")
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-06a", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_049 = os.path.join(OUT, "bin", "worldgen-cli-049")
DATA_049 = os.path.join(OUT, "data049", "game", "data")
ROOTS_049 = os.path.join(OUT, "roots049")

CROSSING_WORDS = {0: "none", 1: "ford", 2: "bridge", 3: "ferry"}
FE2_ROADS = (7, 12, 20, 23)            # 7 FE2: seed 57 at 1024 with the ferry root
RAID_DEAD = (0, 1, 3, 4, 15, 30, 54, 90, 165, 304, 483, 484, 1007, 10 ** 9)
REFUGE_YEARS = (1, 222, 426, 825, 1445, 2224, 2579)
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))
FERRY_WORLD = ("ferry-57-1024", "shipped-57-1024")   # the case and its 0.49.0 input (history and geography unchanged)


def fatal(msg):
    raise SystemExit("p6_06a_ferries_reference: " + msg)


def use_050():
    rt.use_050(True)
    mk.use_050(True)


# ---------------------------------------------------------------------------
# 2.7 RoadIndex: ferry(id), crossing(cell), width_at(cell)
# ---------------------------------------------------------------------------

class Index:
    """The ferry-relevant queries of RoadIndex over the rows of a grid or world (every row ever, kinds 1 to 3)."""

    def __init__(self, g, rows, N):
        self.g, self.N = g, N
        self.rows = {r[0]: r for r in rows}
        self.xing = set()      # crossing cells of trace-4 rows
        self.land = {}         # cell -> rows of kinds 1 to 3 that hold it as a land (or bridge) cell
        for r in rows:
            if r[1] not in (1, 2, 3):
                continue
            own = set(rt.crossing_cells(g, r, N)) if r[13] == rt.TRACE_FERRY else set()
            self.xing |= own
            for c in rt.decode_points(r[15], N):
                if c not in own:
                    self.land.setdefault(c, []).append(r)

    def ferry(self, rid):
        r = self.rows.get(rid)
        return None if r is None else rt.ferry_of_row(self.g, r, self.N)

    def before(self, c):
        """P6-03 13.5's rule for a cell on a row: bridge, ford or none."""
        w = self.g.water[c]
        if w >= rt.LAKE or (w == 1 and self.g.river[c] >= rt.BRIDGE_CLASS):
            return 2
        return 1 if w == 1 else 0

    def crossing(self, c):
        """2.7: bridge when a row of trace 1 to 3 bridges the cell, else ferry on a crossing, else as before."""
        on = self.land.get(c, [])
        if any(r[13] in (1, 2, 3) for r in on) and self.before(c) == 2:
            return 2
        if c in self.xing:
            return 3
        return self.before(c) if on else 0

    def width_at(self, c):
        """2.7 (reading F-T6): the largest width class of the rows that hold the cell, crossing cells ignored."""
        return max((r[2] for r in self.land.get(c, [])), default=0)


def xy(c, N):
    return "%d,%d" % (c % N, c // N)


def index_lines(name, w, rows):
    N = w.N
    ix = Index(w.grid, rows, N)
    L = []
    for r in rows:
        f = ix.ferry(r[0])
        L.append("ferry %s r%d %s" % (name, r[0], "-" if f is None else " ".join(xy(c, N) for c in f)))
    cells = sorted(set(c for r in rows for c in rt.decode_points(r[15], N)) |
                   {y * N + x for x in range(N) for y in (0, N // 2)})
    for c in cells:
        L.append("cell %s %s crossing %s width %d" % (name, xy(c, N), CROSSING_WORDS[ix.crossing(c)], ix.width_at(c)))
    return L


# ---------------------------------------------------------------------------
# The ferry grids (routes/grids.txt `ferry-*`) and the reader's ferry corruptions
# ---------------------------------------------------------------------------

def ferry_grids():
    return [gd for gd in rt.parse_grids() if rt.is_ferry_grid(gd)]


def grid_rows(gd):
    w = rt.grid_inputs(gd)
    rows, untraced = rt.network(w)
    return w, rows, untraced


def chain(N, pts):
    return rt.encode_points([y * N + x for x, y in pts], N)


def ferry_corruptions(name, w, rows):
    """(label, rows, ferry_limit) copies, each to be refused by W1 or W7 at the cell of the notes."""
    N = w.N
    R = [list(r) for r in rows]
    out = []
    ferry_rows = [i for i, r in enumerate(R) if r[13] == rt.TRACE_FERRY]
    if name == "ferry-lake" and ferry_rows:
        out.append(("W1-ferry-off", R, 0))
        c = [list(r) for r in R]
        c[ferry_rows[0]][13] = 5
        out.append(("W1-trace5", c, w.ferry_limit))
    if name == "ferry-twice":
        c = [list(r) for r in R]
        t = next(i for i, r in enumerate(c) if r[1] == 3)
        c[t][13] = rt.TRACE_FERRY
        out.append(("W1-trail-trace4", c, w.ferry_limit))
    if name == "ferry-ties" and ferry_rows:
        c = [list(r) for r in R]
        pts = [(3, 4), (4, 4), (5, 4), (6, 4), (7, 4), (8, 4), (9, 4)]
        c[ferry_rows[0]][14], c[ferry_rows[0]][15] = len(pts), chain(N, pts)
        out.append(("W7-two-runs", c, w.ferry_limit))
    if name == "ferry-none":
        c = [list(r) for r in R]
        pts = [(0, 3), (1, 3), (2, 3), (3, 3), (4, 4), (5, 4), (6, 4), (7, 3)]
        c[0][13], c[0][14], c[0][15] = rt.TRACE_FERRY, len(pts), chain(N, pts)
        out.append(("W7-pinch", c, w.ferry_limit))
    if name == "ferry-land":
        c = [list(r) for r in R]
        c[0][13] = rt.TRACE_FERRY
        out.append(("W7-no-run", c, w.ferry_limit))
    return out


def reader_lines(grids=None):
    L = []
    for gd in grids or ferry_grids():
        w, rows, _u = grid_rows(gd)
        for label, rs, fl in ferry_corruptions(gd["name"], w, rows):
            keep = w.ferry_limit
            w.ferry_limit = fl
            try:
                L.append("reader %s %s %s" % (gd["name"], label, rt.road_table_problem(w, [tuple(r) for r in rs])))
            finally:
                w.ferry_limit = keep
    return L


def ferry_grid_lines(grids=None):
    grids = grids or ferry_grids()
    L = rt.grid_lines(grids, ferry=True)
    for gd in grids:
        w, rows, _u = grid_rows(gd)
        L += index_lines(gd["name"], w, rows)
    return L


# ---------------------------------------------------------------------------
# Marks: the grids of 9, the radius vectors of 3.3 and the stack of 4
# ---------------------------------------------------------------------------

def radius_lines():
    t = mk.shipped_tuning()
    s = mk.small_tuning()
    L = ["radius raid %d shipped %d small %d" % (d, mk.rad(t, "raid", d), mk.rad(s, "raid", d)) for d in RAID_DEAD]
    L += ["radius refuge %d shipped %d" % (y, mk.rad(t, "refuge", y)) for y in REFUGE_YEARS]
    L += ["radius ravage %d shipped %d" % (m, mk.rad(t, "ravage", m)) for m in (200, 900, 7000)]
    L.append("marks_radii raid %s" % mk.marks_radii(dict(t, raid_base=13)))
    L.append("marks_radii raid-ok %s" % mk.marks_radii(dict(t, raid_base=12)))
    return L


STACK_YEARS = (100, 699, 700, 2187, 2188, 3687, 3688, 4000)
STACK_CELLS = ((10, 10), (12, 10), (14, 10), (16, 10), (17, 10), (10, 23))


def stack_lines(grids):
    L = []
    for name, w, t, _exp, _fat in grids:
        if name != "stack":
            continue
        rows, _f = mk.grid_result(w, t)
        for x, y in STACK_CELLS:
            for year in STACK_YEARS:
                m = mk.shown_mark(rows, x, y, w.region, w.N, year)
                a = "-" if m is None else ("half" if year - m[6] >= mk.OLD_RUIN_YEARS else "full")
                L.append("stack shown %d,%d %d %s %s" % (x, y, year, "-" if m is None else "m%d" % m[0], a))
        for year in STACK_YEARS:
            rgb = bytearray([mk.LM_BASE]) * (3 * w.N * w.N)
            mk.draw_land_marks(rgb, w.N, w.N, 1, rows, w.region, year)
            L.append("stack canvas %d %s" % (year, mk.sha(rgb)))
    return L


def marks_lines():
    grids = mk.parse_grids()
    return mk.grid_lines(grids, p606a=True) + mk.reader_lines(grids, p606a=True) + stack_lines(grids)


# ---------------------------------------------------------------------------
# r2 15: drawing that can be seen (the constants of 15.1, the dash rule of 15.2, the hand canvases of 15.6)
# ---------------------------------------------------------------------------

def drawing_constant_lines():
    return ["constant mark_tint %d old %d" % (mk.MARK_TINT, mk.MARK_TINT_OLD),
            "constant mark_ring %d old %d" % (mk.MARK_RING, mk.MARK_RING_OLD),
            "constant mark_tint_corrupted %d old %d" % (mk.MARK_TINT_CORRUPTED, mk.MARK_TINT_CORRUPTED_OLD),
            "constant mark_colour_corrupted %d %d %d" % mk.MARK_COLOUR[8],
            "constant mark_ring_contrast %d" % mk.MARK_RING_CONTRAST]


PIXEL_BASES = ((200, 200, 200), (100, 100, 100), (0, 0, 0), (255, 255, 255), (170, 150, 60), (120, 40, 20),
               (40, 10, 55), (30, 60, 140))


def drawing_lines():
    """`dashes m <m> <positions>` for m 1 to 40; `pixel <kind> <old> <ring> <base> <rgb>` of land_mark_pixel over a
    set of bases; the mark canvases (marks/grids.txt) and the ferry canvases (routes/grids.txt) of 15.6."""
    L = ["dashes m %d %s" % (m, ",".join(str(i) for i in rt.ferry_dash_positions(m))) for m in range(1, 41)]
    for kind in range(1, 9):
        for old in (0, 1):
            for ring in (0, 1):
                for b in PIXEL_BASES:
                    L.append("pixel %d %d %d %d,%d,%d %d,%d,%d" % ((kind, old, ring) + b +
                                                                 mk.land_mark_pixel(b, kind, old == 1, ring == 1)))
    return L + mk.canvas_lines() + rt.canvas_lines()


# ---------------------------------------------------------------------------
# Worlds
# ---------------------------------------------------------------------------

def p0_table_hash(rows):
    """hash --detail's `table road` (P0-04 8): the 16 columns in id order, points as a BLOB."""
    import p3_report_reference as pr
    return pr.table_hash(16, [tuple(bytes(v) if i == 15 else v for i, v in enumerate(r)) for r in rows])


def ferry_world(path, tname):
    """(w, rows, untraced) of a world replayed with the tuning of tname; the reader's limits are the tuning's (the
    input world may have run `routes` with another tuning)."""
    t = rt.tuning_for(tname)
    w = rt.load_world(path, t)
    w.bridge_limit, w.shared_ground, w.ferry_limit = t["bridge_cells"], t["shared_ground"], rt.ferry_of(t)
    rows, untraced = rt.network(w)
    p = rt.road_table_problem(w, rows)
    if p:
        fatal("%s: the reference's own rows fail the reader: %s" % (path, p))
    return w, rows, untraced


def world_lines(case, path, tname):
    w, rows, untraced = ferry_world(path, tname)
    N = w.N
    L = ["case %s rows %d %s" % (case, len(rows), rt.rows_hash(rows)),
         "case %s table road %s" % (case, p0_table_hash(rows))]
    L += ["case %s %s" % (case, ln) for ln in rt.routes_lines(w, rows, untraced)[1:]]
    ix = Index(w.grid, rows, N)
    for r in rows:
        if r[13] == rt.TRACE_FERRY:
            f = ix.ferry(r[0])
            L.append("case %s ferry r%d crossing %d %s" % (case, r[0], len(rt.crossing_cells(w.grid, r, N)),
                                                          " ".join(xy(c, N) for c in f)))
    L += ["case %s trace0 r%d" % (case, r[0]) for r in rows if r[1] in (1, 2) and r[13] == 0]
    for y in rt.draw_years(w):
        L.append("case %s draw %d %s" % (case, y, rt.draw_hash(w, rows, y)))
    return L


def golden_text(inputs=INPUTS):
    use_050()
    t = rt.tuning_for(FERRY_ROOT)
    L = ["# P6-06a ferry crossings and mark sizes: golden vectors (docs/specs/p6-06a-ferries-and-mark-sizes.md r2, 9, 15).",
         "# Written by worldgen/tests/reference/p6_06a_ferries_reference.py golden from the spec alone; never from C++",
         "# output. Grids: worldgen/tests/data/routes/grids.txt (`ferry-*`) and worldgen/tests/data/marks/grids.txt",
         "# (raid-dead, refuge-years, stack), and the drawing canvases of 15.6 at the end of both files. The world case",
         "# is the world of seed 57 at 1024 (shipped data; history and geography do not change in P6-06a) replayed",
         "# with the `ferry` root's derive.routes.",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant schema_refusal %s" % SCHEMA_REFUSAL, "constant trace_ferry %d" % rt.TRACE_FERRY,
         "constant shared_ferry %d" % rt.SHARED_FERRY,
         "constant crossing_ferry 3", "constant ferry_field %s %d %d absent %d" % rt.FERRY_FIELD,
         "constant ferry_shipped %d" % rt.ferry_of(rt.tuning_for("shipped")),
         "constant ferry_root bridge_cells %d ferry_permille %d" % (t["bridge_cells"], rt.ferry_of(t)),
         "constant meta_key routes.ferry_permille", "constant marks_fields %d" % len(mk.FIELDS)]
    L += ["field %s %d %d %d" % f for f in mk.FIELDS if f[0].startswith("raid_")]
    L += ["small %s %d" % (n, mk.small_tuning()[n]) for n in ("raid_base", "raid_unit", "raid_max")]
    L += ["routes_key %s" % k for k in rt.ROUTES_KEYS_050]
    L += drawing_constant_lines()
    L += ferry_grid_lines() + reader_lines() + radius_lines() + marks_lines() + drawing_lines()
    case, inp = FERRY_WORLD
    path = os.path.join(inputs, inp + ".db")
    if not os.path.exists(path):
        fatal("missing input world %s (run `inputs`)" % path)
    L += world_lines(case, path, FERRY_ROOT)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# 5 identity (from a 0.49.0 CLI and 0.49.0 data)
# ---------------------------------------------------------------------------

def identity_root(name):
    return DATA_049 if name == "shipped" else os.path.join(ROOTS_049, name)


def cmd_inputs(cli=CLI_049, inputs=INPUTS):
    os.makedirs(inputs, exist_ok=True)
    if not os.path.isdir(DATA_049):
        fatal("no 0.49.0 data root at %s (git archive <0.49.0 commit> game/data | tar -x -C %s)"
              % (DATA_049, os.path.dirname(os.path.dirname(DATA_049))))
    cases = list(IDENTITY_CASES) + [("shipped-57-1024", "shipped", 57, 1024)] + \
        [("shipped-%d-512" % s, "shipped", s, 512) for s in range(10)]
    for name, root, seed, size in cases:
        p = os.path.join(inputs, name + ".db")
        if not os.path.exists(p):
            subprocess.run([cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data",
                            identity_root(root), "--out", p], check=True, stdout=subprocess.DEVNULL)
    return 0


MOVING = ("file ", "schema ", "table meta ", "table land_mark ")


def detail_lines(path, cli):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    return [ln for ln in r.stdout.splitlines() if not ln.startswith(MOVING)]


def history_hash(path, cli, level):
    """sha256 of `report --history --level L` without its generator_version line(s) (5: the only line that moves)."""
    r = subprocess.run([cli, "report", "--db", path, "--history", "--level", level], check=True, capture_output=True,
                       text=True)
    keep = [ln for ln in r.stdout.splitlines(True) if "generator_version" not in ln]
    return hashlib.sha256("".join(keep).encode("utf-8")).hexdigest()


def identity_text(inputs=INPUTS, cli=CLI_049):
    L = ["# P6-06a identity golden (docs/specs/p6-06a-ferries-and-mark-sizes.md r1, 5; invariant 4).",
         "# Recorded by the test writer from generator 0.49.0 (schema 26) before the P6-06a change, with worldgen-cli",
         "# 0.49.0 linux-gcc-release (P6-06 head) and the 0.49.0 game/data, from the input worlds of",
         "# `p6_06a_ferries_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# `detail` lines: hash --db <world> --detail without `file`, `schema`, `table meta` and `table land_mark`, the",
         "# lines that move by design at 0.50.0. `history` lines: the sha256 of report --history --level L with every",
         "# line holding `generator_version` removed."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        p = os.path.join(inputs, name + ".db")
        if not os.path.exists(p):
            fatal("missing input world %s (run `inputs`)" % p)
        L += ["detail %s %s" % (name, ln) for ln in detail_lines(p, cli)]
        for level in ("summary", "full"):
            L.append("history %s %s %s" % (name, level, history_hash(p, cli, level)))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world
# ---------------------------------------------------------------------------

def check_world(path, tname, cli=None):
    """road through p6_03's check-world (by the world's version), then land_mark through p6_05's; 0 when clean."""
    bad = rt.check_world(path, tname, cli)
    bad2 = mk.check_world(path, "shipped" if tname in ("shipped", "roads-sea", "roads-small", FERRY_ROOT) else tname,
                          cli)
    return 1 if (bad or bad2) else 0


# ---------------------------------------------------------------------------
# selfcheck: the hand values of the notes
# ---------------------------------------------------------------------------

def selfcheck():
    use_050()
    fails = []

    def ok(c, what):
        if not c:
            fails.append(what)
    by = {gd["name"]: gd for gd in ferry_grids()}

    def rows_of(name):
        w, rows, _u = grid_rows(by[name])
        return w, rows

    def cells(w, r):
        return [(c % w.N, c // w.N) for c in rt.decode_points(r[15], w.N)]
    w, rows = rows_of("ferry-lake")
    ok(rows[0][13] == 4 and cells(w, rows[0]) == [(x, 4) for x in range(2, 10)], "ferry-lake chain")
    ok(Index(w.grid, rows, w.N).ferry(1) == tuple(4 * 12 + x for x in (5, 6, 7, 8)), "ferry-lake landings")
    r = rt.ferry_search(w, rt.grid_events(w)[0] if hasattr(rt, "grid_events") else
                        next(e for e in w.events if e["kind"] == rt.EV_ROAD), bytearray(w.N * w.N))
    ok(r is not None and r[1] == 80000, "ferry-lake search cost 80000 (%r)" % (r and r[1]))
    w, rows = rows_of("ferry-off")
    ok(rows[0][13] == 0 and rows[0][14] == 0, "ferry-off trace 0")
    w, rows = rows_of("ferry-bridge")
    ok(rows[0][13] == 1, "ferry-bridge trace 1")
    w, rows = rows_of("ferry-shore-town")
    ok(rows[0][13] == 4 and cells(w, rows[0])[0] == (5, 4) and len(rows[0][15]) >= 1, "ferry-shore-town La = a")
    w, rows = rows_of("ferry-twice")
    ok(cells(w, rows[1]) == [(2, 5), (3, 4), (4, 4), (5, 4), (6, 4), (7, 4), (8, 4), (9, 5)], "ferry-twice road 2")
    ev2 = [e for e in w.events if e["kind"] == rt.EV_ROAD][1]
    ff = bytearray(w.N * w.N)
    ok(rt.ferry_search(w, ev2, ff)[1] == 80000, "ferry-twice road 2 alone 80000")
    ff[4 * 12 + 7] = 1
    ff[4 * 12 + 6] = 1
    ok(rt.ferry_search(w, ev2, ff)[1] == 77000, "ferry-twice road 2 with SHARED_FERRY 77000")
    w, rows = rows_of("ferry-sea")
    ok(rows[0][13] == 4 and cells(w, rows[0]) == [(x, 5) for x in range(2, 11)], "ferry-sea chain")
    ev = next(e for e in w.events if e["kind"] == rt.EV_ROAD)
    ok(rt.ferry_search(w, ev, bytearray(w.N * w.N))[1] == 115000, "ferry-sea cost 115000")
    w, rows = rows_of("ferry-none")
    ok(rows[0][13] == 0, "ferry-none trace 0")
    ev = next(e for e in w.events if e["kind"] == rt.EV_ROAD)
    ok(rt.ferry_search(w, ev, bytearray(w.N * w.N)) is None, "ferry-none search fails")
    w, rows = rows_of("ferry-ties")
    ok(cells(w, rows[0]) == [(3, 4), (3, 3), (4, 3), (5, 3), (6, 3), (7, 3), (8, 3), (9, 4)], "ferry-ties chain")
    ev = next(e for e in w.events if e["kind"] == rt.EV_ROAD)
    ok(rt.ferry_search(w, ev, bytearray(w.N * w.N))[1] == 112000, "ferry-ties cost 112000")
    w, rows = rows_of("ferry-land")
    ok(rows[0][13] == 1, "ferry-land: one body, no ferry")
    want = {"W1-ferry-off": "road: row r1 has a bad code", "W1-trace5": "road: row r1 has a bad code",
            "W7-two-runs": "at cell 7,4", "W7-pinch": "at cell 4,4", "W7-no-run": "at cell 5,2"}
    for ln in reader_lines():
        label = ln.split()[2]
        if label in want:
            ok(want[label] in ln, "reader %s: %s" % (label, ln))
        if label == "W1-trail-trace4":
            ok("W1" in ln or "bad code" in ln, ln)
    # r2 15.6: the hand canvases of both grid files, and the dash examples of 15.2
    for f in mk.canvas_selfcheck() + rt.canvas_selfcheck():
        ok(False, f)
    for m, want in ((1, [0]), (2, [0]), (3, [0]), (4, [0, 3]), (5, [0, 4]), (7, [0, 6]), (8, [0, 1, 6, 7]),
                    (9, [0, 1, 7, 8]), (12, [0, 1, 10, 11]), (13, [0, 1, 11, 12]), (14, [0, 1, 6, 7, 12, 13])):
        ok(rt.ferry_dash_positions(m) == want, "15.2 dashes of m = %d: %s" % (m, rt.ferry_dash_positions(m)))
    for m in range(8, 200):   # 15.2: gaps of at least 4 cells; the first dash at 0, the last ending at m - 1
        ps = rt.ferry_dash_positions(m)
        gaps = [ps[2 * j + 2] - ps[2 * j + 1] - 1 for j in range(len(ps) // 2 - 1)]
        ok(ps[0] == 0 and ps[-1] == m - 1 and min(gaps) >= 4 and len(set(ps)) == len(ps), "15.2 dash shape m = %d" % m)
    for f in fails:
        print("FAIL:", f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def main(argv):
    if not argv:
        fatal(__doc__)
    cmd = argv[0]

    def arg(k, d=None):
        return argv[argv.index(k) + 1] if k in argv else d
    inputs = arg("--inputs", INPUTS)
    if cmd in ("golden", "identity"):
        text = golden_text(inputs) if cmd == "golden" else identity_text(inputs, arg("--cli", CLI_049))
        path = GOLDEN if cmd == "golden" else IDENTITY
        if "--check" in argv:
            with open(path, encoding="ascii") as f:
                same = f.read() == text
            print("%s: %s" % (cmd, "same" if same else "DIFFERS"))
            return 0 if same else 1
        with open(path, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        return 0
    if cmd == "vectors":
        use_050()
        sys.stdout.write("\n".join(ferry_grid_lines() + reader_lines() + radius_lines() + marks_lines()) + "\n")
        return 0
    if cmd == "inputs":
        return cmd_inputs(arg("--cli", CLI_049), inputs)
    if cmd == "check-world":
        t = arg("--tuning", "shipped")
        return check_world(arg("--db"), t, arg("--cli"))
    if cmd == "world":
        use_050()
        sys.stdout.write("\n".join(world_lines("world", arg("--db"), arg("--tuning", FERRY_ROOT))) + "\n")
        return 0
    if cmd == "selfcheck":
        return selfcheck()
    fatal("unknown command %s" % cmd)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
