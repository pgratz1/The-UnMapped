#!/usr/bin/env python3
"""The test writer's independent reference for P6-03, the road network (docs/specs/p6-03-road-network.md r1;
generator 0.45.0, schema 22, world report v4). Written from the spec alone, never from the engine's code or output.

    python3 -B worldgen/tests/reference/p6_03_routes_reference.py golden [--check] [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_03_routes_reference.py vectors
    python3 -B worldgen/tests/reference/p6_03_routes_reference.py rows DB [--tuning ROOT]
    python3 -B worldgen/tests/reference/p6_03_routes_reference.py check-world DB [--tuning shipped|small|ROOT]
    python3 -B worldgen/tests/reference/p6_03_routes_reference.py inputs [--cli PATH] [--out DIR]
    python3 -B worldgen/tests/reference/p6_03_routes_reference.py identity [--inputs DIR]
    python3 -B worldgen/tests/reference/p6_03_routes_reference.py selfcheck [--inputs DIR]

What it holds:
  - the tuning `derive.routes` (11) with its bounds and the check `routes_costs`, read from a data root's
    derive/routes.toml when the root has one, else the spec's interim values (the shipped file is the engineer's);
  - the cost grid of 4 (wander through the reference keyed draw of p3_names_reference, step cost), the search of 5
    (a heap on (d, cell index), the lexicographic (cost, predecessor) update, `max_settled`), roads with works cells
    and tiers (6), sea routes (7), trail pairs, trace and years (8), the network order and shared ground (9), the row
    values (10), the `points` codec (13.2), the reader checks W1 to W8 (15), the `[routes]` block of world report v4
    (16) and the pixel rules of `draw_routes` (17.4);
  - the hand-made grids of worldgen/tests/data/routes/grids.txt (24.4) and the vectors of 25 in
    worldgen/tests/golden/p6-03-routes.txt;
  - `rows DB`: the road table recomputed from a world file. History and geography do not change in this stage, so a
    0.44.0 world serves as input. `check-world DB`: on a 0.45.0 world, compares every stored row and the `[routes]`
    lines of `report` (when worldgen-cli is given) with the recomputation, runs W1 to W8 and invariants 1 to 11.
Readings where the spec is open are T-1 to T-n in docs/reviews/p6-03-tests-notes.md (marked `T-n` below).
Never regenerate the golden file to make a C++ test pass.
"""
import hashlib
import heapq
import math
import os
from collections import deque
import sqlite3
import subprocess
import sys
import tomllib

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)
REPO = os.path.normpath(os.path.join(_HERE, "..", "..", ".."))

import core_reference as cr  # noqa: E402
import p0_world_check as pw  # noqa: E402

VERSION = "0.45.0"
SCHEMA = 22
REPORT_HEADER = "# worldgen report v4"
STREAM = "derive.routes.wander"
STREAM_NUMBER = 162
STREAM_COUNT = 162
BRIDGE_CLASS = 3
EMPTY_WORLD_PAGES = 56
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-03-routes.txt")
IDENTITY = os.path.join(REPO, "worldgen", "tests", "golden", "p6-03-identity.txt")
DATA_DIR = os.path.join(REPO, "worldgen", "tests", "data", "routes")
GRIDS = os.path.join(DATA_DIR, "grids.txt")
INTERIM_ROOT = DATA_DIR            # holds derive/routes.toml with the interim values of 11
OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-03", "tests")
INPUTS = os.path.join(OUT, "in")
CLI_044 = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "build", "p6-02", "linux-gcc-release",
                       "tools", "worldgen-cli", "worldgen-cli")

# P6-06a (docs/specs/p6-06a-ferries-and-mark-sizes.md r1; generator 0.50.0, schema 27, world report v9). use_050()
# switches on the ferry roads (2.1 to 2.5), the reader's trace 4 (2.7 W1, W7), the [routes] block v9 (2.8) and the
# ferry pass of the drawing (2.9). Without it the P6-03 rules run, so that the committed P6-03 golden (whose constant
# lines stay at 0.45.0) and the older worlds replay unchanged; check-world switches by the world's generator version.
# Written from the P6-06a spec alone (readings F-T1 to F-T9 in docs/reviews/p6-06a-tests-notes.md).
V050 = False
VERSION_050, SCHEMA_050, REPORT_HEADER_050 = "0.50.0", 27, "# worldgen report v9"
TRACE_FERRY = 4
SHARED_FERRY = 8          # 2.4: the bit of the shared mask by cell; this reference keeps it as its own byte array
FERRY_FIELD = ("ferry_permille", 1000, 100000, 0)   # 2.6: optional, last in derive.routes; absent 0 (off)


def use_050(on=True):
    global V050
    V050 = on


def ferry_of(t):
    """2.6: ferry_permille of a tuning, 0 when the field is absent."""
    return t.get("ferry_permille", 0)


TAG_HIST = cr.tag_value("UNM:HIST")   # P3-02 4.1 (p3_names_reference.TAG_HIST, 0x545349483A4D4E55)

KIND_ROAD, KIND_PASS_ROAD, KIND_TRAIL, KIND_SEA = 1, 2, 3, 4
WIDTH = {1: 2, 2: 2, 3: 1, 4: 0}
EV_ROAD, EV_SEA, EV_ABANDON = 142, 147, 148
OCEAN, LAKE, RIVER = 3, 2, 1
D8 = ((1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1))   # P1-00 2.3

# 11: (field, lo, hi, interim value), in file order
FIELDS = (
    ("grade_ref_permille", 10, 1000, 100),
    ("grade_cap_permille", 100, 5000, 2000),
    ("grade_max_permille", 10, 2000, 280),
    ("shore_permille", 0, 10000, 1500),
    ("ford_cost", 0, 1000000, 4000),
    ("bridge_cost", 0, 1000000, 12000),
    ("wander_cells", 2, 64, 8),
    ("wander_permille", 0, 1000, 300),
    ("shared_permille", 100, 1000, 650),
    ("steep_factor", 1, 100, 8),
    ("cut_radius", 0, 32, 6),
    ("end_radius", 0, 8, 2),
    ("tier3_margin", 0, 1024, 64),
    ("sea_shore_permille", 0, 10000, 500),
    ("trail_max_cells", 1, 4096, 160),
    ("trails_max", 0, 8, 3),
    ("trail_margin", 0, 1024, 32),
    ("max_settled", 1024, 67108864, 4194304),
    # lead rulings L-N5 and L-N6 (impl notes, "Lake strait bridges" and "Smoothing"): appended in file order; the
    # fixture value of smooth_cells is 0 (off), the shipped file's 24
    # L-N8 renames lake_bridge_cells to bridge_cells and widens it to 0..160 (impl notes, "Realm land (L-N7) and long
    # bridges (L-N8)"); look round two appends smooth_trail_permille, smooth_cost_permille and near_cells (fixture 0)
    ("bridge_cells", 0, 160, 8),
    ("smooth_cells", 0, 64, 0),
    ("smooth_pull_cells", 0, 1024, 256),
    ("smooth_pull_permille", 0, 1000, 50),
    ("smooth_offset_permille", 0, 500, 250),
    ("smooth_trail_permille", 0, 1000, 800),
    ("smooth_cost_permille", 0, 1000, 200),
    ("near_cells", 0, 16, 0),
)
FIELD_NAMES = tuple(f[0] for f in FIELDS)
# Optional fields (absent = the earlier rule), after near_cells in this order: look round three (J1, J2) and look round
# four (L-N9). (field, lo, hi, absent value). The fixture root leaves them out.
OPTIONAL = (
    ("shared_wander_permille", 0, 1000, 1000),
    ("shared_walk", 0, 1, 0),
    ("shared_ground", 0, 1, 0),
)
OPTIONAL_NAMES = tuple(f[0] for f in OPTIONAL)

# 17.3
# 17.3 as changed by look round two (impl notes, "Drawing")
COLOURS = (("ROUTE_ROAD_CORE", (250, 236, 196)), ("ROUTE_ROAD_EDGE", (58, 34, 16)), ("ROUTE_BRIDGE_EDGE", (24, 20, 18)),
           ("ROUTE_TRAIL", (140, 88, 38)), ("ROUTE_SEA", (238, 242, 246)), ("ROUTE_OLD_ROAD", (178, 164, 142)),
           ("ROUTE_OLD_ROAD_EDGE", (92, 84, 74)))
SITE_GLYPH_OFFSET = 7   # P6-02: the harbour glyph at (0, +7) from its quay cell
COLOUR = dict(COLOURS)   # P6-06a r2 15.2: ROUTE_FERRY (r1 2.9) is removed; a crossing takes the road's colours


def ferry_dash_positions(m):
    """P6-06a r2 15.2: the crossing positions i (0 to m - 1) of the dash cells of a crossing of m water cells: one
    dash {0} for m 1 to 3, two {0, m - 1} for 4 to 7, else k = (m + 4) div 6 dashes of 2 cells at s_j and s_j + 1,
    s_j = 2 j + floor(j T / (k - 1)), T = m - 2 k."""
    if m <= 0:
        return []
    if m <= 3:
        return [0]
    if m <= 7:
        return [0, m - 1]
    k = (m + 4) // 6
    T = m - 2 * k
    out = []
    for j in range(k):
        sj = 2 * j + (j * T) // (k - 1)
        out += [sj, sj + 1]
    return out


def crossing_of_cells(cs, water):
    """The crossing of a trace-4 chain read from the water layer: its cells of water class lake or sea, in chain order
    (2.3: a ferry chain is leg A, one water run, leg B, and a leg holds no lake or sea cell). Reading R2-6."""
    return [c for c in cs if water[c] >= LAKE]


def ferry_dash_cells(cs, water):
    """15.2: the dash cells of a trace-4 chain, in chain order."""
    cr = crossing_of_cells(cs, water)
    return [cr[i] for i in ferry_dash_positions(len(cr))]

# 16: the [routes] keys in order
ROUTES_KEYS = ("roads", "roads_by_trace", "pass_roads", "trails", "trails_untraced", "sea_routes", "road_cells",
               "road_cells_shared_permille", "road_detour_p50_permille", "road_detour_p90_permille", "road_beach_permille",
               "fords", "bridges", "trail_cells", "settlements_unjoined", "trails_per_settlement_p50", "open_at_end",
               "points_bytes")
ROUTES_KEYS_050 = ROUTES_KEYS[:13] + ("ferries", "ferry_cells") + ROUTES_KEYS[13:]   # P6-06a 2.8: after `bridges`


def routes_keys():
    return ROUTES_KEYS_050 if V050 else ROUTES_KEYS

# W1 to W8 (15)
MSG = {"W1": "row r%d has a bad code", "W2": "row r%d has bad points", "W3": "row r%d does not fit e%d",
       "W4": "row r%d does not fit e%d", "W5": "trail r%d does not fit its settlements", "W6": "rows out of order at r%d",
       "W7": "row r%d leaves its ground at cell %d,%d", "W8": "row r%d strays from its regions"}

# world cases of 25: (name, data root name, seed, size)
GOLDEN_CASES = ([("roads-small-%d-512" % s, "roads-small", s, 512) for s in range(5)] +
                [("roads-sea-8-512", "roads-sea", 8, 512), ("shipped-0-1024", "shipped", 0, 1024),
                 ("shipped-1-1024", "shipped", 1, 1024)])
IDENTITY_CASES = (("shipped-0-1024", "shipped", 0, 1024), ("shipped-1-1024", "shipped", 1, 1024),
                  ("roads-sea-8-512", "roads-sea", 8, 512))


def fatal(msg):
    raise SystemExit("p6_03_routes_reference: " + msg)


# ---------------------------------------------------------------------------
# 11: tuning
# ---------------------------------------------------------------------------

def interim():
    """The fixture values: the required fields of FIELDS and the optional fields at their absent values."""
    t = {n: v for n, _lo, _hi, v in FIELDS}
    t.update({n: v for n, _lo, _hi, v in OPTIONAL})
    return t


def with_defaults(t):
    """An absent optional field reads as its absent value (Field::optional)."""
    t = dict(t)
    for n, _lo, _hi, v in OPTIONAL:
        t.setdefault(n, v)
    return t


def read_tuning_file(path):
    with open(path, "rb") as f:
        doc = tomllib.load(f)
    t = doc.get("derive", {}).get("routes")
    if t is None:
        fatal("%s has no [derive.routes]" % path)
    return with_defaults(t)


def tuning_of_root(root):
    """derive.routes of a data root: its derive/routes.toml when present, else the spec's interim values (T-1: the
    shipped file is the engineer's; the interim values are the spec's table of 11)."""
    p = os.path.join(root, "derive", "routes.toml")
    return read_tuning_file(p) if os.path.exists(p) else interim()


def tuning_messages(t):
    """11's bounds in the loader's form and the named check `routes_costs`."""
    out = []
    for name, lo, hi, _v in FIELDS + OPTIONAL:
        if name not in t:
            if name in OPTIONAL_NAMES:
                continue
            out.append("missing required field \"%s\"" % name)
        elif not (lo <= t[name] <= hi):
            out.append("'derive.routes.%s' is %d; expected an integer from %d to %d" % (name, t[name], lo, hi))
    name, lo, hi, _v = FERRY_FIELD   # P6-06a 2.6: checked only when present (absent = 0, off)
    if name in t and not (lo <= t[name] <= hi):
        out.append("'derive.routes.%s' is %d; expected an integer from %d to %d" % (name, t[name], lo, hi))
    if not out and t["ford_cost"] > t["bridge_cost"]:
        out.append("ford_cost %d is above bridge_cost %d" % (t["ford_cost"], t["bridge_cost"]))
    # audit A3: routes_smoothing
    if not out and t["smooth_cells"] > 0 and t["smooth_pull_cells"] > 16 * t["smooth_cells"]:
        out.append("smooth_pull_cells %d is above 16 times smooth_cells %d" % (t["smooth_pull_cells"], t["smooth_cells"]))
    return out


def tuning_text(t, head="# P6-03 11: the interim values of derive.routes (the spec's table)."):
    lines = [head, "# Written by worldgen/tests/reference/p6_03_routes_reference.py (never from C++ output).",
             "[derive.routes]"]
    lines += ["%s = %d" % (n, t[n]) for n in FIELD_NAMES]
    return "\n".join(lines) + "\n"


# ---------------------------------------------------------------------------
# 13.2: the points codec
# ---------------------------------------------------------------------------

class BadPoints(Exception):
    pass


def leb(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            out.append(b | 0x80)
        else:
            out.append(b)
            return bytes(out)


def code_of(N, a, b):
    dx, dy = b % N - a % N, b // N - a // N
    try:
        return D8.index((dx, dy))
    except ValueError:
        fatal("cells %d and %d are not 8-neighbours" % (a, b))


def encode_points(cells, N):
    n = len(cells)
    out = bytearray(leb(n))
    if n == 0:
        return bytes(out)
    out += leb(cells[0] % N) + leb(cells[0] // N)
    codes = [code_of(N, a, b) for a, b in zip(cells, cells[1:])]
    for k in range(0, len(codes), 2):
        hi = codes[k + 1] if k + 1 < len(codes) else 0
        out.append(codes[k] | (hi << 4))
    return bytes(out)


def _read_leb(blob, pos):
    """A minimal unsigned LEB128 varint (13.2 item 1): no final 0x00 after a continuation, at most 10 bytes, a value
    below 2^64."""
    v, shift, start = 0, 0, pos
    while True:
        if pos >= len(blob):
            raise BadPoints("truncated varint")
        b = blob[pos]
        pos += 1
        v |= (b & 0x7F) << shift
        shift += 7
        if not b & 0x80:
            break
        if pos - start >= 10:
            raise BadPoints("varint too long")
    if pos - start > 1 and blob[pos - 1] == 0:
        raise BadPoints("non-minimal varint")
    if v >= 1 << 64:
        raise BadPoints("varint above 2^64")
    return v, pos


def decode_points(blob, N):
    """13.3: refuses a non-minimal varint, a first cell or a step outside the map, a non-zero padding nibble, a code
    above 7 (T-2) and trailing or missing bytes."""
    blob = bytes(blob)
    n, pos = _read_leb(blob, 0)
    if n == 0:
        if pos != len(blob):
            raise BadPoints("trailing bytes")
        return []
    if n > N * N:
        raise BadPoints("more cells than the map")
    x, pos = _read_leb(blob, pos)
    y, pos = _read_leb(blob, pos)
    if x >= N or y >= N:
        raise BadPoints("first cell outside the map")
    need = (n - 1 + 1) // 2
    if len(blob) - pos != need:
        raise BadPoints("trailing bytes" if len(blob) - pos > need else "truncated codes")
    cells = [y * N + x]
    for k in range(n - 1):
        byte = blob[pos + k // 2]
        c = (byte >> 4) if k % 2 else (byte & 0x0F)
        if c > 7:
            raise BadPoints("code above 7")
        dx, dy = D8[c]
        x, y = x + dx, y + dy
        if not (0 <= x < N and 0 <= y < N):
            raise BadPoints("step outside the map")
        cells.append(y * N + x)
    if (n - 1) % 2 == 1 and blob[-1] >> 4:
        raise BadPoints("padding nibble not zero")
    return cells


# ---------------------------------------------------------------------------
# 2, 4: the map and the cost grid
# ---------------------------------------------------------------------------

def height_mm(e):
    return 40 * e if e > 0 else 100 * e   # P1-07 3.2


def draw(key, w0, a, b, k):
    return cr.hash_words(TAG_HIST, [cr.u64(key), cr.u64(w0), cr.u64(a), cr.u64(b), cr.u64(k)])


def pick(u, n):
    """P3-02's pick (p3_names_reference.pick): an index below n from a draw."""
    assert 1 <= n <= (1 << 32)
    return ((u >> 32) * n) >> 32


def wander_key(seed):
    return cr.stream_key(seed, STREAM)


def lattice(key, X, Y):
    return draw(key, 0, X, Y, 0) % 1001


def interp(v00, v10, v01, v11, s, fx, fy):
    """4.1's n(x, y) from the four lattice values."""
    return (v00 * (s - fx) * (s - fy) + v10 * fx * (s - fy) + v01 * (s - fx) * fy + v11 * fx * fy) // (s * s)


def wander_at(key, x, y, t, cache=None):
    s = t["wander_cells"]
    X, Y, fx, fy = x // s, y // s, x % s, y % s

    def v(a, b):
        if cache is None:
            return lattice(key, a, b)
        k = (a, b)
        r = cache.get(k)
        if r is None:
            r = cache[k] = lattice(key, a, b)
        return r
    n = interp(v(X, Y), v(X + 1, Y), v(X, Y + 1), v(X + 1, Y + 1), s, fx, fy)
    return t["wander_permille"] * n // 1000


class Grid:
    """The layers of 2 (elevation, water, river, walk_area, region) on an N x N map, with the lazily computed beach,
    coast-at-sea and wander values of 2 and 4.1."""

    def __init__(self, N, elev, water, river, walk, region, seed, t):
        self.N, self.elev, self.water, self.river, self.walk, self.region = N, elev, water, river, walk, region
        self.t = t
        self.key = wander_key(seed)
        self.lat = {}
        self._wander = [-1] * (N * N)
        self._beach = bytearray(b"\x02" * (N * N))
        self._coast = bytearray(b"\x02" * (N * N))

    def land(self, i):
        return self.water[i] in (0, 1)

    def nbrs(self, i):
        N = self.N
        x, y = i % N, i // N
        for dx, dy in D8:
            nx, ny = x + dx, y + dy
            if 0 <= nx < N and 0 <= ny < N:
                yield ny * N + nx

    def beach(self, i):
        b = self._beach[i]
        if b == 2:
            b = 1 if self.land(i) and any(self.water[j] == OCEAN for j in self.nbrs(i)) else 0
            self._beach[i] = b
        return b == 1

    def coast_at_sea(self, i):
        b = self._coast[i]
        if b == 2:
            b = 1 if self.water[i] == OCEAN and any(self.water[j] != OCEAN for j in self.nbrs(i)) else 0
            self._coast[i] = b
        return b == 1

    def wander(self, i):
        w = self._wander[i]
        if w < 0:
            w = self._wander[i] = wander_at(self.key, i % self.N, i // self.N, self.t, self.lat)
        return w

    def h(self, i):
        return height_mm(self.elev[i])

    def bodies(self):
        """Impl notes "Untraced roads" rule 1: the land bodies, components of land cells under 8-neighbour steps with
        the land corner rule; numbered from 1 in ascending order of their first cell; water 2 and 3 are 0."""
        b = getattr(self, "_bodies", None)
        if b is not None:
            return b
        N = self.N
        water = self.water
        body = [0] * (N * N)
        nxt = 0
        for s0 in range(N * N):
            if body[s0] or water[s0] > 1:
                continue
            nxt += 1
            body[s0] = nxt
            q = deque([s0])
            while q:
                u = q.popleft()
                x, y = u % N, u // N
                for dx, dy in D8:
                    nx, ny = x + dx, y + dy
                    if not (0 <= nx < N and 0 <= ny < N):
                        continue
                    v = ny * N + nx
                    if body[v] or water[v] > 1:
                        continue
                    if dx and dy and water[y * N + nx] != 0 and water[ny * N + x] != 0:
                        continue
                    body[v] = nxt
                    q.append(v)
        self._bodies = body
        return body


def is_diag(N, u, v):
    return (u % N != v % N) and (u // N != v // N)


def grade_raw(g, u, v):
    R = 22627 if is_diag(g.N, u, v) else 16000
    return abs(g.h(v) - g.h(u)) * 1000 // R


def land_cost(g, u, v, shared, steep):
    """4.2 for a step of a land trace."""
    t = g.t
    L = 7 if is_diag(g.N, u, v) else 5
    gg = min(grade_raw(g, u, v), t["grade_cap_permille"])
    G = t["grade_ref_permille"]
    base = L * (1000 + gg * gg * 1000 // (G * G))
    wd = g.wander(v)
    if shared:   # J1 (look round three): only shared_wander_permille of the wander term on a shared cell
        wd = wd * t["shared_wander_permille"] // 1000
    F = 1000 + (t["shore_permille"] if g.beach(v) else 0) + wd
    river = (t["bridge_cost"] if g.river[v] >= BRIDGE_CLASS else t["ford_cost"]) if g.water[v] == RIVER else 0
    c = base * F // 1000 + river
    if shared:
        c = c * t["shared_permille"] // 1000
    if steep:
        c = c * t["steep_factor"]
    return c


def sea_cost(g, u, v, shared):
    """4.2 for a step of a sea trace."""
    t = g.t
    base = (7 if is_diag(g.N, u, v) else 5) * 1000
    F = 1000 + (t["sea_shore_permille"] if g.coast_at_sea(v) else 0) + g.wander(v)
    c = base * F // 1000
    if shared:
        c = c * t["shared_permille"] // 1000
    return c


def cost_formula(t, diag, eu, ev, beach, wander, water_v, river_v, shared, steep):
    """4.2 on explicit inputs (the cost vectors of the golden)."""
    L, R = (7, 22627) if diag else (5, 16000)
    graw = abs(height_mm(ev) - height_mm(eu)) * 1000 // R
    gg = min(graw, t["grade_cap_permille"])
    G = t["grade_ref_permille"]
    base = L * (1000 + gg * gg * 1000 // (G * G))
    F = 1000 + (t["shore_permille"] if beach else 0) + wander
    river = (t["bridge_cost"] if river_v >= BRIDGE_CLASS else t["ford_cost"]) if water_v == RIVER else 0
    c = base * F // 1000 + river
    if shared:
        c = c * t["shared_permille"] // 1000
    if steep:
        c = c * t["steep_factor"]
    return c


def land_corner_ok(g, u, v):
    """2: a diagonal land step is forbidden when both corner cells have water != 0."""
    N = g.N
    if not is_diag(N, u, v):
        return True
    ux, uy, vx, vy = u % N, u // N, v % N, v // N
    return not (g.water[uy * N + vx] != 0 and g.water[vy * N + ux] != 0)


def sea_corner_ok(g, u, v):
    """2: a diagonal step between two ocean cells is forbidden when both corner cells have water != 3."""
    N = g.N
    if not is_diag(N, u, v):
        return True
    ux, uy, vx, vy = u % N, u // N, v % N, v // N
    return not (g.water[uy * N + vx] != OCEAN and g.water[vy * N + ux] != OCEAN)


# ---------------------------------------------------------------------------
# 5: the search
# ---------------------------------------------------------------------------

def search(g, src, dst, allowed, step, max_settled, extra=None):
    """Single-source single-target Dijkstra: cells settled in ascending (d, cell index); a neighbour v (8-neighbour
    order) takes (d_u + w, u) when it is lexicographically below (d_v, pred_v). `allowed(v)` is the cell set,
    `step(u, v)` the move rule returning the weight or None. `extra(u)`, when given, yields the further moves (v, w) of
    a settled u after its 8 neighbours (L-N5's lake bridges; v is then no 8-neighbour of u). Fails when the queue
    empties or when max_settled cells have been settled without the target (T-3: the target counts as settled).
    Returns (cells, cost) or None; between a cell and a predecessor that is not an 8-neighbour the straight run's
    cells are inserted, and a chain that then holds a cell twice fails (L-N5 rule 4)."""
    N = g.N
    dist = {src: 0}
    pred = {src: -1}
    settled = set()
    heap = [(0, src)]
    count = 0
    while heap:
        d, u = heapq.heappop(heap)
        if u in settled or d != dist[u]:
            continue
        settled.add(u)
        count += 1
        if u == dst:
            cells = [u]
            while pred[cells[-1]] != -1:
                v = cells[-1]
                p = pred[v]
                if cheb(p, v, N) > 1:
                    dx = (p % N > v % N) - (p % N < v % N)
                    dy = (p // N > v // N) - (p // N < v // N)
                    c = v + dy * N + dx
                    while c != p:
                        cells.append(c)
                        c += dy * N + dx
                cells.append(p)
            cells.reverse()
            if len(set(cells)) != len(cells):
                return None
            return cells, d
        if count >= max_settled:
            return None
        x, y = u % N, u // N
        for dx, dy in D8:
            nx, ny = x + dx, y + dy
            if not (0 <= nx < N and 0 <= ny < N):
                continue
            v = ny * N + nx
            if v in settled or not allowed(v):
                continue
            w = step(u, v)
            if w is None:
                continue
            nd = d + w
            if v not in dist or (nd, u) < (dist[v], pred[v]):
                dist[v] = nd
                pred[v] = u
                heapq.heappush(heap, (nd, v))
        if extra is not None:
            for v, w in extra(u):
                if v in settled:
                    continue
                nd = d + w
                if v not in dist or (nd, u) < (dist[v], pred[v]):
                    dist[v] = nd
                    pred[v] = u
                    heapq.heappush(heap, (nd, v))
    return None


class LandRule:
    """The move rule of 6.3 (and 8.2): tier 1 to 3, and tier 4 (impl notes, "Untraced roads": the whole map, cells
    outside P and the realm land at steep_factor times the cost; stored as trace 3); idx by region (tiers 1, 2), the
    box (tier 3 and trails), works and end cells, `bridge` (L-N5, L-N8: the longest straight water run a move may
    cross; 0 = none), `realm` (L-N7: the realm land, a set of region ids; empty for trails) and `ground` (L-N9: the
    mask of the earlier road rows' cells when shared_ground is 1, else None)."""

    def __init__(self, tier, P, works, ends, box=None, bridge=0, realm=(), ground=None):
        self.tier, self.P, self.works, self.ends, self.box = tier, list(P), set(works), set(ends), box
        self.idx = {r: k for k, r in enumerate(P)}
        self.bridge = bridge
        self.realm = frozenset(realm)
        self.ground = ground

    def special(self, v):
        return v in self.works or v in self.ends


class Fns:
    """The pieces of a land rule shared by the search (5, 6.3, L-N1, tier 4, L-N5, L-N7, L-N8, L-N9, J1, J2) and the
    smoothing (L-N6 and look round two)."""

    def __init__(self, g, rule, shared):
        t = g.t
        self.g, self.rule, self.shared = g, rule, shared
        self.N = g.N
        self.gmax = t["grade_max_permille"]
        self.steepf = t["steep_factor"]
        self.shared_walk = t["shared_walk"]
        self.tier = rule.tier
        self.idx = rule.idx
        self.realm = rule.realm
        self.region = g.region
        self.ground = rule.ground

    def idx_of(self, c):
        return self.idx.get(self.region[c], -1)

    def in_box(self, v):
        box = self.rule.box
        if box is None:
            return True
        x, y = v % self.N, v // self.N
        return box[0] <= x <= box[2] and box[1] <= y <= box[3]

    def is_ground(self, v):
        return self.ground is not None and self.ground[v] != 0

    def home(self, v):
        """region(v) in P or in the realm land."""
        r = self.region[v]
        return r in self.idx or r in self.realm

    def allowed(self, v):
        """L-N9 2: land, in the box (tier 3 and trails), and at tiers 1 to 3 in P, the realm land or a ground cell."""
        g = self.g
        if not g.land(v) or not self.in_box(v):
            return False
        if self.tier >= 4:
            return True
        return self.home(v) or self.is_ground(v)

    def foreign(self, v):
        """L-N9 2: an allowed land cell (tiers 1 to 3) whose region is in neither P nor the realm land."""
        return self.tier <= 3 and not self.home(v)

    def in_order(self, u, v):
        """L-N7 3 and L-N9 4 (tiers 1, 2): free when u or v is foreign or either region is realm land, else idx rises
        by 0 or 1."""
        if self.foreign(u) or self.foreign(v):
            return True
        if self.region[u] in self.realm or self.region[v] in self.realm:
            return True
        return self.idx_of(v) - self.idx_of(u) in (0, 1)

    def walkable(self, v):
        """J2: walk_area > 0, or shared_walk = 1 and v a shared cell of this trace."""
        return self.g.walk[v] > 0 or (self.shared_walk == 1 and self.shared[v] != 0)

    def sound(self, u, v):
        """6.2 (tiers 2 to 4) with J2."""
        return self.rule.special(v) or (self.walkable(v) and grade_raw(self.g, u, v) <= self.gmax)

    def weight(self, u, v):
        """The search's weight of u -> v at the rule's tier (L-N6 rule 3's w)."""
        g = self.g
        sh = self.shared[v] != 0
        if self.tier == 1:
            return land_cost(g, u, v, sh, False)
        c = land_cost(g, u, v, sh, not self.sound(u, v))
        if self.tier == 4 and not self.home(v):
            c *= self.steepf
        return c

    def entry(self, u, v):
        """An ordinary step u -> v without the corner rule: the tier's region order and (tier 1, L-N1) a special cell
        or a raw grade of at most grade_max_permille."""
        if self.tier <= 2 and not self.in_order(u, v):
            return None
        if self.tier == 1 and not (self.rule.special(v) or grade_raw(self.g, u, v) <= self.gmax):
            return None
        return self.weight(u, v)


def trace_land(g, rule, src, dst, shared):
    """6.3 with L-N1 (tier 1 reads no walk_area), tier 4, L-N7, L-N9, and L-N8's bridges when rule.bridge > 0."""
    t = g.t
    N = g.N
    tier = rule.tier
    B = rule.bridge
    f = Fns(g, rule, shared)
    water = g.water
    body = g.bodies() if B > 0 else None
    sp = t["shared_permille"]
    bc = t["bridge_cost"]

    def step(u, v):
        if not land_corner_ok(g, u, v):
            return None
        return f.entry(u, v)

    def bridges(u):
        """L-N8 3: from u, straight runs of 1 to B water cells (lake or sea) landing on another land body."""
        x, y = u % N, u // N
        for dx, dy in D8:
            L = 7 if dx and dy else 5
            prev, acc = u, 0
            for j in range(1, B + 2):
                cx, cy = x + j * dx, y + j * dy
                if not (0 <= cx < N and 0 <= cy < N):
                    break
                c = cy * N + cx
                if water[c] >= LAKE:
                    if j > B or not f.in_box(c):
                        break
                    w = L * 1000 + bc
                    if shared[c] != 0:
                        w = w * sp // 1000
                    if tier == 4 and not f.home(c):
                        w *= f.steepf
                    acc += w
                    prev = c
                    continue
                if j >= 2 and f.allowed(c) and body[c] != body[u]:
                    if tier <= 2 and not f.in_order(u, c):
                        break
                    if tier == 1 and not (rule.special(c) or grade_raw(g, prev, c) <= f.gmax):
                        break
                    yield c, acc + f.weight(prev, c)
                break
    r = search(g, src, dst, f.allowed, step, t["max_settled"], bridges if B > 0 else None)
    return (tier, r[0], r[1]) if r else (0, [], 0)


def trace_sea(g, src, dst, shared):
    """7: from the source (land) only to an 8-neighbouring ocean cell; ocean to ocean with the corner rule; an ocean
    cell to the target when it is an 8-neighbour (T-4: the mixed steps have no corner rule)."""
    if src == dst:
        return 1, [src], 0

    def allowed(v):
        return g.water[v] == OCEAN or v == dst

    def step(u, v):
        if u == src:
            if g.water[v] != OCEAN:
                return None
        elif v == dst:
            pass
        elif not sea_corner_ok(g, u, v):
            return None
        return sea_cost(g, u, v, shared[v] != 0)
    r = search(g, src, dst, allowed, step, g.t["max_settled"])
    return (1, r[0], r[1]) if r else (0, [], 0)


# ---------------------------------------------------------------------------
# Smoothing: L-N6 rules 0, 2, 3 and look round two's rules 1, 4 to 8, with L-N7 5, L-N9 6 and J3
# ---------------------------------------------------------------------------

CLAMP = "clamp"
MODES = (2, -2, 1, -1, CLAMP)   # J3: the polygon modes of rule 7 item 1, in order


def octile5(dx, dy):
    dx, dy = abs(dx), abs(dy)
    return 5 * max(dx, dy) + 2 * min(dx, dy)


def line_cells(N, a, b):
    """Rule 3's line(x, y): D + 1 cells, D the Chebyshev distance."""
    ax, ay, bx, by = a % N, a // N, b % N, b // N
    dx, dy = bx - ax, by - ay
    D = max(abs(dx), abs(dy))
    if D == 0:
        return [a]
    return [(ay + (2 * k * dy + D) // (2 * D)) * N + ax + (2 * k * dx + D) // (2 * D) for k in range(D + 1)]


def update_near(near, cells, R, N):
    """Look round two, the near field: near(v) = min(near(v), cheb(v, c)) for every c of the row and cheb <= R."""
    for c in cells:
        cx, cy = c % N, c // N
        for y in range(max(0, cy - R), min(N, cy + R + 1)):
            for x in range(max(0, cx - R), min(N, cx + R + 1)):
                d = max(abs(x - cx), abs(y - cy))
                i = y * N + x
                if d < near[i]:
                    near[i] = d


def smooth(g, rule, c, shared, key, near=None, trail=False, stats=None):
    """The chain c found under `rule` (the tier that found it, tier 4 as 4) smoothed. c as given when smooth_cells is
    0 or c has fewer than three cells. `near` is the near field (roads only; None for a trail), `trail` scales the
    side offsets by smooth_trail_permille."""
    t = g.t
    Ns = t["smooth_cells"]
    m = len(c)
    if Ns == 0 or m < 3:
        return list(c)
    N = g.N
    tier = rule.tier
    water = g.water
    gmax = t["grade_max_permille"]
    Pp = t["smooth_pull_cells"]
    pull = t["smooth_pull_permille"]
    X = t["smooth_cost_permille"]
    A = t["smooth_offset_permille"]
    R = t["near_cells"] if (near is not None and not trail) else 0
    f = Fns(g, rule, shared)
    wt = f.weight
    orig = {cell: i for i, cell in enumerate(c)}
    occ = set(c)
    out = [c[0]]
    span_W = {}

    def sh(v):
        return shared[v] != 0

    def cell_ok(v):
        """L-N9 6: the search's cell set, a foreign cell only when it is a traced cell of this row."""
        return f.allowed(v) and (not f.foreign(v) or v in orig)

    # rule 1 (look round two)
    fixed = [False] * m
    for i in range(m):
        if i == 0 or i == m - 1 or sh(c[i]):
            fixed[i] = True
        if water[c[i]] >= LAKE:
            fixed[i] = True
            if i > 0:
                fixed[i - 1] = True
            if i + 1 < m:
                fixed[i + 1] = True

    def is_wet(v):
        return water[v] == RIVER

    def is_wet_b(v):
        return water[v] == RIVER and g.river[v] >= BRIDGE_CLASS

    # rule 6 (look round two)
    def valid(q, i, j):
        L = len(q) - 1
        for p in range(1, L + 1):
            v = q[p]
            if not cell_ok(v):
                return False
            if p < L:
                o = orig.get(v, -1)
                if v in occ and not (i < o < j):
                    return False
                if o == -1 and (water[v] >= LAKE or g.beach(v) or sh(v) or (R > 0 and near[v] <= R)):
                    return False
            u = q[p - 1]
            if not land_corner_ok(g, u, v):
                return False
            if tier <= 2 and not f.in_order(u, v):
                return False
            ou = orig.get(u, -1)
            if ou >= 0 and orig.get(v, -1) == ou + 1:
                continue
            if not (rule.special(v) or grade_raw(g, u, v) <= gmax):
                return False
        wet = sum(1 for p in range(1, L + 1) if is_wet(q[p]))
        wet_b = sum(1 for p in range(1, L + 1) if is_wet_b(q[p]))
        twet = sum(1 for p in range(i + 1, j + 1) if is_wet(c[p]))
        twet_b = sum(1 for p in range(i + 1, j + 1) if is_wet_b(c[p]))
        if wet > twet or wet_b > twet_b:
            return False
        cost = sum(wt(q[p - 1], q[p]) for p in range(1, L + 1))
        return cost * 1000 <= (span_W[j] - span_W[i]) * (1000 + X)

    # rule 3
    def keys_of(a, b):
        span_W.clear()
        span_W[a] = 0
        for k in range(a + 1, b + 1):
            span_W[k] = span_W[k - 1] + wt(c[k - 1], c[k])
        keys = [a]
        i = a
        while i < b:
            cands = [b] if b - i <= Pp else []
            cands += [i + k * Ns for k in range(Pp // Ns, 0, -1) if i + k * Ns < b]
            nxt = None
            for j in cands:
                q = line_cells(N, c[i], c[j])
                if valid(q, i, j):
                    cost = sum(wt(q[p - 1], q[p]) for p in range(1, len(q)))
                    if cost * 1000 <= (span_W[j] - span_W[i]) * (1000 + pull):
                        nxt = j
                        break
            if nxt is None:
                nxt = min(b, i + Ns)
            keys.append(nxt)
            i = nxt
        return keys

    # rule 4 (look round two, with L-N7 5 and L-N9 6 in side_ok)
    amax0 = Ns * 256 * A // 1000
    if trail:
        amax0 = amax0 * t["smooth_trail_permille"] // 1000
    top = 256 * (N - 1)

    def polygon(keys, mode):
        V, key_at = [], []
        count = 0
        negative = False
        for k in range(len(keys) - 1):
            K, K2 = c[keys[k]], c[keys[k + 1]]
            px, py, qx, qy = K % N, K // N, K2 % N, K2 // N
            dx, dy = qx - px, qy - py
            key_at.append(len(V))
            V.append((256 * px, 256 * py))
            oc = octile5(dx, dy)
            parts = max(1, (oc + (5 * Ns) // 2) // (5 * Ns))
            if parts == 1 and 2 * oc >= 5 * Ns:
                parts = 2
            seg = min(oc // parts, 5 * Ns)
            amax = amax0 * seg // (5 * Ns)
            lo = amax // 2
            ln = max(1, math.isqrt(dx * dx + dy * dy))
            frm = K
            last = f.idx_of(K)
            end = f.idx_of(K2)
            for r in range(1, parts):
                bx = 256 * px + (r * 256 * dx) // parts
                by = 256 * py + (r * 256 * dy) // parts
                Xa, Ya = (bx + 128) // 256, (by + 128) // 256
                mag = lo + pick(draw(key, 1, Xa, Ya, 0), amax - lo + 1)
                d1 = draw(key, 1, Xa, Ya, 1)
                if count == 0:
                    negative = pick(d1, 2) == 1
                elif pick(d1, 4) != 0:
                    negative = not negative
                count += 1
                o = -mag if negative else mag

                def place(off):
                    return (min(max(bx + (-dy * off) // ln, 0), top), min(max(by + (dx * off) // ln, 0), top))
                if mode != CLAMP:
                    V.append(place((o * mode) // 2))
                    continue
                for off in (o, -o, o // 2, (-o) // 2, 0):
                    pt = place(off)
                    cell = ((pt[1] + 128) // 256) * N + (pt[0] + 128) // 256
                    if off == 0:
                        frm = cell
                        V.append(pt)
                        break
                    xs = [cell] if frm == cell else line_cells(N, frm, cell)[1:]
                    cur = last
                    good = True
                    for x in xs:
                        if not cell_ok(x) or f.foreign(x):
                            good = False
                            break
                        if not (x in orig or (water[x] == 0 and not g.beach(x) and not sh(x))):
                            good = False
                            break
                        if tier <= 2:
                            if g.region[x] in rule.realm:
                                continue
                            ix = f.idx_of(x)
                            if ix < cur or (end >= 0 and ix > end):
                                good = False
                                break
                            cur = ix
                    if good:
                        last = cur
                        frm = cell
                        V.append(pt)
                        break
        K = c[keys[-1]]
        key_at.append(len(V))
        V.append((256 * (K % N), 256 * (K // N)))
        return V, key_at

    # rule 5 (amended: end tangents B and A)
    def curve(V, j0, j1, Bp, Ap):
        last = len(V) - 1

        def chord(j):
            return max(1, octile5(V[j + 1][0] - V[j][0], V[j + 1][1] - V[j][1]))
        lst = []

        def push_one(cc):
            if lst and lst[-1] == cc:
                return
            if cc in lst:
                del lst[lst.index(cc) + 1:]
                return
            while len(lst) >= 2 and cheb(lst[-2], cc, N) <= 1:
                lst.pop()
            lst.append(cc)

        def push(cc):
            if lst and cheb(lst[-1], cc, N) > 1:
                for x in line_cells(N, lst[-1], cc)[1:-1]:
                    push_one(x)
            push_one(cc)
        for j in range(j0, j1):
            Vj, Vk = V[j], V[j + 1]
            ch = chord(j)
            pv = V[j - 1] if j > 0 else Bp
            nx = V[j + 2] if j + 1 != last else Ap
            if pv is None:
                m0 = (Vk[0] - Vj[0], Vk[1] - Vj[1])
            else:
                dp = max(1, octile5(Vj[0] - pv[0], Vj[1] - pv[1]))
                m0 = tuple(((Vk[q] - pv[q]) * ch) // (dp + ch) for q in (0, 1))
            if nx is None:
                m1 = (Vk[0] - Vj[0], Vk[1] - Vj[1])
            else:
                dn = max(1, octile5(nx[0] - Vk[0], nx[1] - Vk[1]))
                m1 = tuple(((nx[q] - Vj[q]) * ch) // (ch + dn) for q in (0, 1))
            S = 4 * (max(abs(Vk[0] - Vj[0]), abs(Vk[1] - Vj[1])) // 256 + 1)
            S3 = S * S * S
            for sv in range(0 if j == j0 else 1, S + 1):
                s2, s3 = sv * sv, sv * sv * sv
                h00 = 2 * s3 - 3 * s2 * S + S3
                h10 = s3 - 2 * s2 * S + sv * S * S
                h01 = -2 * s3 + 3 * s2 * S
                h11 = s3 - s2 * S
                xy = [min(max((h00 * Vj[q] + h10 * m0[q] + h01 * Vk[q] + h11 * m1[q] + 128 * S3) // (256 * S3), 0), N - 1)
                      for q in (0, 1)]
                push(xy[1] * N + xy[0])
        return lst

    def pt_of(cell):
        return (256 * (cell % N), 256 * (cell // N))

    def accept(q, i, j):
        for p in range(i + 1, j):
            occ.discard(c[p])
        occ.update(q)
        out.extend(q[1:])

    # rule 7 (look round two, J3)
    T = max(1, Ns // 2)
    F = max(2, Ns // 4)

    def chunks(keys, level):
        Bp = None
        if len(out) >= 2:
            Bp = pt_of(out[len(out) - 1 - T] if len(out) > T + 1 else out[0])
        Ap = pt_of(c[min(m - 1, keys[-1] + T)]) if keys[-1] < m - 1 else None
        polys = {}

        def poly(mode):
            if mode not in polys:
                polys[mode] = polygon(keys, mode)
            return polys[mode]

        def attempt(k, i, j, tangents, modes):
            for tg in tangents:
                b_, a_ = (Bp, Ap) if tg == "joined" else (None, None)
                for mode in modes:
                    V, key_at = poly(mode)
                    q = curve(V, key_at[k], key_at[k + 1], b_, a_)
                    if q and q[0] == c[i] and q[-1] == c[j] and valid(q, i, j):
                        if stats is not None:
                            stats[mode] = stats.get(mode, 0) + 1
                        return q
            return None
        for k in range(len(keys) - 1):
            i, j = keys[k], keys[k + 1]
            outer = k == 0 or k == len(keys) - 2
            if level < 2:
                q = attempt(k, i, j, ("joined", "chord") if outer else ("joined",), MODES)
                if q is not None:
                    accept(q, i, j)
                    continue
            if level == 0 and j - i > Ns:
                chunks(list(range(i, j, Ns)) + [j], 1)
                continue
            if j - i <= Ns:
                q = attempt(k, i, j, ("joined", "chord"), (0,))
                if q is not None:
                    accept(q, i, j)
                    continue
            if level < 2 and j - i > F:
                chunks(list(range(i, j, F)) + [j], 2)
                continue
            if stats is not None:
                stats["reverted"] = stats.get("reverted", 0) + 1
            out.extend(c[i + 1:j + 1])

    # rule 2
    a = 0
    for b in range(1, m):
        if not fixed[b]:
            continue
        if b - a >= 2:
            chunks(keys_of(a, b), 0)
        else:
            out.append(c[b])
        a = b

    # rule 8: loops
    def loop_step_ok(u, v):
        if water[u] != 0 or water[v] != 0:
            return False
        if not land_corner_ok(g, u, v):
            return False
        if tier <= 2 and not f.in_order(u, v):
            return False
        return rule.special(v) or grade_raw(g, u, v) <= gmax
    res = []
    pos = {}
    for v in out:
        best = None
        vx, vy = v % N, v // N
        for dx, dy in D8:
            nx_, ny_ = vx + dx, vy + dy
            if not (0 <= nx_ < N and 0 <= ny_ < N):
                continue
            q = pos.get(ny_ * N + nx_)
            if q is not None and q + 4 <= len(res) and loop_step_ok(res[q], v) and (best is None or q < best):
                best = q
        if best is not None:
            for x in res[best + 1:]:
                del pos[x]
            del res[best + 1:]
        pos[v] = len(res)
        res.append(v)
    return res


def cheb(a, b, N):
    return max(abs(a % N - b % N), abs(a // N - b // N))


def disc(g, centre, radius, pred=None):
    N = g.N
    cx, cy = centre % N, centre // N
    out = []
    for y in range(max(0, cy - radius), min(N, cy + radius + 1)):
        for x in range(max(0, cx - radius), min(N, cx + radius + 1)):
            i = y * N + x
            if pred is None or pred(i):
                out.append(i)
    return out


def end_cells(g, towns):
    r = g.t["end_radius"]
    out = set()
    for c in towns:
        out.update(disc(g, c, r, g.land))
    return out


# ---------------------------------------------------------------------------
# Inputs: a world file, or a hand-made grid
# ---------------------------------------------------------------------------

class Inputs:
    """What the stage reads (2): the grid, regions (bounds), borders, passes, settlements, sites, the 142 and 147
    events with their participants and motive, and the road and sea_route relation rows by opening event."""

    def __init__(self):
        self.N = 0
        self.seed = 0
        self.E = 0
        self.grid = None
        self.bounds = {}          # region -> (x_min, y_min, x_max, y_max)
        self.borders = {}         # (min, max) -> dict(walk_pairs, pass_id, low_x, low_y)
        self.passes = {}          # id -> [cells]
        self.settlements = {}     # id -> dict(x, y, region, founded, ruined, ruin_event)
        self.sites = {}           # id -> dict(x, y, settlement, kind)
        self.events = []          # dicts: id, kind, year, builder, partner, from, to, regions, motive, sites
        self.relations = {}       # opening event -> (until, until_event)
        self.stages = []
        self.stored = None        # stored road rows (a 0.45.0 world) or None
        self.meta = {}
        self.bridge_limit = 0     # B_r of W7 (L-N5, L-N8): meta routes.bridge_cells of a world that ran `routes`
        self.shared_ground = 0    # W8 as amended (L-N9): meta routes.shared_ground of a world that ran `routes`
        self.ferry_limit = 0      # P6-06a 2.7 W1: meta routes.ferry_permille of a world that ran `routes` (absent 0)
        self.control = []         # region_control rows (region, from_year, to_year or None, civ)
        self.rels = []            # relation rows of civilizations (kind, a, b, since, until or None)

    def cell(self, s):
        st = self.settlements[s]
        return st["y"] * self.N + st["x"]

    def border(self, a, b):
        return self.borders.get((min(a, b), max(a, b)))

    def realm(self, builder, year):
        """L-N7 1: the realm land of a road row built by `builder` in `year`: the regions held in that year by the
        builder or by a civilization allied with it in that year (an `alliance` row with the builder at either end;
        vassal rows do not count). Empty when builder < 1."""
        key = (builder, year)
        cache = self.__dict__.setdefault("_realm", {})
        if key in cache:
            return cache[key]
        out = frozenset()
        if builder >= 1:
            C = {builder}
            for kind, a, b, since, until in self.rels:
                if kind == "alliance" and since <= year and (until is None or year < until):
                    if a == builder:
                        C.add(b)
                    elif b == builder:
                        C.add(a)
            out = frozenset(r for r, fy, ty, civ in self.control
                            if civ in C and fy <= year and (ty is None or year < ty))
        cache[key] = out
        return out


def load_world(path, t):
    w = Inputs()
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        meta = dict(conn.execute("SELECT key, value FROM meta").fetchall())
        w.N = int(meta["param.map_size"])
        w.seed = int(meta["seed"])
        w.E = int(meta.get("history_end_year", "0"))
        w.stages = meta.get("stages", "").split(",")
        w.meta = meta
        layers = {}
        for name, data in conn.execute("SELECT name, data FROM layer ORDER BY id"):
            if name in ("elevation", "water", "river", "walk_area", "region"):
                layers[name] = pw.decode_blob(bytes(data))[4]
        w.grid = Grid(w.N, layers["elevation"], layers["water"], layers["river"], layers["walk_area"],
                      layers["region"], w.seed, t)
        tables = {r[0] for r in conn.execute("SELECT name FROM sqlite_master WHERE type = 'table'")}
        for rid, x0, y0, x1, y1 in conn.execute("SELECT id, x_min, y_min, x_max, y_max FROM region ORDER BY id"):
            w.bounds[rid] = (x0, y0, x1, y1)
        for a, b, wp, pid, lx, ly in conn.execute(
                "SELECT a, b, walk_pairs, pass_id, low_x, low_y FROM region_border ORDER BY a, b"):
            w.borders[(min(a, b), max(a, b))] = dict(walk_pairs=wp, pass_id=pid, low_x=lx, low_y=ly)
        for pid, path_blob in conn.execute("SELECT id, path FROM pass ORDER BY id"):
            b = bytes(path_blob)
            w.passes[pid] = [int.from_bytes(b[k:k + 4], "little") for k in range(0, len(b), 4)]
        if "settlement" in tables:
            for sid, x, y, reg, f, ry, rev in conn.execute(
                    "SELECT id, x, y, region, founded_year, ruined_year, ruin_event FROM settlement ORDER BY id"):
                w.settlements[sid] = dict(x=x, y=y, region=reg, founded=f, ruined=ry, ruin_event=rev)
        if "site" in tables:
            for sid, kind, x, y, s in conn.execute("SELECT id, kind, x, y, settlement FROM site ORDER BY id"):
                w.sites[sid] = dict(kind=kind, x=x, y=y, settlement=s)
        if "event" in tables:
            role = {(k, seq): name for k, seq, name in conn.execute("SELECT kind, seq, role FROM event_kind_role")}
            vkey = {(k, seq): key for k, seq, key in conn.execute("SELECT kind, seq, key FROM event_kind_value")}
            evs = {}
            for eid, year, kind in conn.execute(
                    "SELECT id, year, kind FROM event WHERE kind IN (142, 147) ORDER BY id"):
                evs[eid] = dict(id=eid, kind=kind, year=year, builder=0, partner=0, regions=[], sites=[], motive=0)
                evs[eid]["from"] = evs[eid]["to"] = 0
            if evs:
                for eid, seq, r, typ, ent in conn.execute(
                        "SELECT p.event, p.seq, p.role, p.entity_type, p.entity_id FROM event_participant p "
                        "JOIN event e ON e.id = p.event WHERE e.kind IN (142, 147) ORDER BY p.event, p.seq"):
                    e = evs[eid]
                    name = role[(e["kind"], r)]
                    if name == "region":
                        e["regions"].append(ent)
                    elif name == "site":
                        e["sites"].append(ent)
                    else:
                        e[name] = ent
                for eid, seq, val in conn.execute(
                        "SELECT v.event, v.seq, v.value FROM event_value v JOIN event e ON e.id = v.event "
                        "WHERE e.kind IN (142, 147) ORDER BY v.event, v.seq"):
                    e = evs[eid]
                    if vkey.get((e["kind"], seq)) == "motive":
                        e["motive"] = val
            w.events = [evs[k] for k in sorted(evs)]
            for kind, until, se, ue in conn.execute(
                    "SELECT kind, until, since_event, until_event FROM relation WHERE kind IN ('road', 'sea_route')"):
                w.relations[(kind, se)] = (until, ue)
        if "relation" in tables:
            w.rels = [tuple(r) for r in conn.execute(
                "SELECT kind, a_id, b_id, since, until FROM relation WHERE kind IN ('alliance', 'vassal') "
                "ORDER BY a_type, a_id, b_type, b_id, kind, since")]
        if "region_control" in tables:
            w.control = [tuple(r) for r in conn.execute(
                "SELECT region, from_year, to_year, civ FROM region_control ORDER BY region, from_year")]
        if "road" in tables:
            w.stored = [tuple(r) for r in conn.execute(
                "SELECT id, kind, width, from_settlement, to_settlement, from_site, to_site, builder, partner, "
                "built_year, built_event, ended_year, ending_event, trace, cells, points FROM road ORDER BY id")]
            w.stored = [r[:15] + (bytes(r[15]),) for r in w.stored]
    finally:
        conn.close()
    # L-N5, L-N8, L-N9: the reader's limits are meta routes.bridge_cells and routes.shared_ground (absent = 0) of a
    # world that ran `routes`; for an input world of 0.44.0 the reference stands in for the stage and takes the values
    # the stage would write (the tuning's)
    if "routes" in w.stages:
        v = meta.get("routes.bridge_cells")
        w.bridge_limit = int(v) if v is not None else 0
        v = meta.get("routes.shared_ground")
        w.shared_ground = int(v) if v is not None else 0
        v = meta.get("routes.ferry_permille")
        w.ferry_limit = int(v) if v is not None else 0
    else:
        w.bridge_limit = t["bridge_cells"]
        w.shared_ground = t["shared_ground"]
        w.ferry_limit = ferry_of(t)
    return w


# --- the hand-made grids (worldgen/tests/data/routes/grids.txt) -----------------------------------------------------

def b36(c):
    return int(c, 36)


def parse_grids(path=GRIDS):
    """The grid file: blocks `grid NAME N [seed S] [end E]` ... `end`. Sections `elev`, `water`, `region`, `walk` of N
    rows each; lines `set k=v ...`, `town ID X Y [F [R RUIN_EVENT]]`, `border A B WALK PASS LOWX LOWY`,
    `pass ID x,y ...`, `road ID FROM TO A,B,... MOTIVE BUILDER PARTNER YEAR [UNTIL UNTIL_EVENT]`,
    `sea ID FROM TO SITE1 SITE2 BUILDER PARTNER YEAR`, `site ID TOWN X Y`, `probe LABEL TIER X,Y X,Y A,B,..
    [max=K] [box=x0,y0,x1,y1] [works=x,y;..] [sea]`. See the file's header."""
    grids = []
    with open(path, encoding="ascii") as f:
        lines = [l.rstrip("\n") for l in f]
    k = 0
    cur = None
    while k < len(lines):
        line = lines[k]
        k += 1
        if not line.strip() or line.startswith("#"):
            continue
        p = line.split()
        if p[0] == "canvas":   # P6-06a r2 15.6: the drawing canvases close the file (parse_canvases)
            break
        if p[0] == "grid":
            cur = dict(name=p[1], N=int(p[2]), seed=0, E=100, set={}, maps={}, towns=[], borders=[], passes=[],
                       roads=[], seas=[], sites=[], probes=[], control=[], rels=[])
            for a, b in zip(p[3::2], p[4::2]):
                cur[a] = int(b)
            continue
        if p[0] == "end":
            grids.append(cur)
            cur = None
            continue
        if p[0] in ("elev", "water", "region", "walk"):
            rows = lines[k:k + cur["N"]]
            k += cur["N"]
            assert all(len(r) == cur["N"] for r in rows), (cur["name"], p[0])
            cur["maps"][p[0]] = rows
        elif p[0] == "set":
            for kv in p[1:]:
                a, b = kv.split("=")
                cur["set"][a] = int(b)
        elif p[0] == "town":
            v = [int(x) for x in p[1:]]
            cur["towns"].append(dict(id=v[0], x=v[1], y=v[2], founded=v[3] if len(v) > 3 else 0,
                                     ruined=v[4] if len(v) > 4 else None, ruin_event=v[5] if len(v) > 5 else 0))
        elif p[0] == "border":
            cur["borders"].append(tuple(int(x) for x in p[1:]))
        elif p[0] == "pass":
            cur["passes"].append((int(p[1]), [tuple(int(c) for c in xy.split(",")) for xy in p[2:]]))
        elif p[0] == "road":
            v = p[1:]
            cur["roads"].append(dict(id=int(v[0]), frm=int(v[1]), to=int(v[2]), regions=[ord(c) - 64 for c in v[3].split(",")],
                                     motive=int(v[4]), builder=int(v[5]), partner=int(v[6]), year=int(v[7]),
                                     until=int(v[8]) if len(v) > 8 else None, until_event=int(v[9]) if len(v) > 9 else 0))
        elif p[0] == "sea":
            v = [int(x) for x in p[1:]]
            cur["seas"].append(dict(id=v[0], frm=v[1], to=v[2], sites=[v[3], v[4]], builder=v[5], partner=v[6],
                                    year=v[7]))
        elif p[0] == "control":   # control REGION FROM TO|- CIV (L-N7)
            cur["control"].append((ord(p[1]) - 64, int(p[2]), None if p[3] == "-" else int(p[3]), int(p[4])))
        elif p[0] in ("alliance", "vassal"):   # alliance|vassal A B SINCE [UNTIL] (L-N7; a vassal row never counts)
            cur["rels"].append((p[0], int(p[1]), int(p[2]), int(p[3]), int(p[4]) if len(p) > 4 else None))
        elif p[0] == "site":
            v = [int(x) for x in p[1:]]
            cur["sites"].append(dict(id=v[0], settlement=v[1], x=v[2], y=v[3]))
        elif p[0] == "probe":
            pr = dict(label=p[1], tier=int(p[2]), src=tuple(int(c) for c in p[3].split(",")),
                      dst=tuple(int(c) for c in p[4].split(",")), regions=[ord(c) - 64 for c in p[5].split(",")],
                      max=None, box=None, works=[], sea=False)
            for opt in p[6:]:
                if opt == "sea":
                    pr["sea"] = True
                elif opt.startswith("max="):
                    pr["max"] = int(opt[4:])
                elif opt.startswith("box="):
                    pr["box"] = tuple(int(c) for c in opt[4:].split(","))
                elif opt.startswith("works="):
                    pr["works"] = [tuple(int(c) for c in xy.split(",")) for xy in opt[6:].split(";")]
            cur["probes"].append(pr)
        else:
            fatal("grids.txt: unknown line %r" % line)
    return grids


WATER_CHARS = {".": (0, 0), "~": (3, 0), "o": (2, 0)}


def grid_inputs(gd, base=None):
    """An Inputs of a hand-made grid: elevation e = 100 + 40 b36(c); water '.' dry, '~' ocean, 'o' lake, a digit d a
    river of class d; region 'A'.. = 1.., '-' = 0; walk '#' = 0, else 100 on land and 0 on water."""
    t = dict(base or interim())
    t.update(gd["set"])
    N = gd["N"]
    m = gd["maps"]
    elev, water, river, walk, region = [], [], [], [], []
    for y in range(N):
        for x in range(N):
            elev.append(100 + 40 * b36(m["elev"][y][x]))
            c = m["water"][y][x]
            wv, rv = WATER_CHARS[c] if c in WATER_CHARS else (1, int(c))
            water.append(wv)
            river.append(rv)
            r = m["region"][y][x]
            region.append(0 if r == "-" else ord(r) - 64)
            wk = m.get("walk")
            walk.append(0 if (wk is not None and wk[y][x] == "#") or wv in (2, 3) else 100)
    w = Inputs()
    w.N, w.seed, w.E = N, gd["seed"], gd["E"]
    w.grid = Grid(N, elev, water, river, walk, region, gd["seed"], t)
    for i, r in enumerate(region):
        if r:
            x, y = i % N, i // N
            b = w.bounds.get(r, (x, y, x, y))
            w.bounds[r] = (min(b[0], x), min(b[1], y), max(b[2], x), max(b[3], y))
    for a, b, wp, pid, lx, ly in gd["borders"]:
        w.borders[(min(a, b), max(a, b))] = dict(walk_pairs=wp, pass_id=pid, low_x=lx, low_y=ly)
    for pid, xy in gd["passes"]:
        w.passes[pid] = [y * N + x for x, y in xy]
    for tw in gd["towns"]:
        w.settlements[tw["id"]] = dict(x=tw["x"], y=tw["y"], region=region[tw["y"] * N + tw["x"]],
                                       founded=tw["founded"], ruined=tw["ruined"], ruin_event=tw["ruin_event"])
    for s in gd["sites"]:
        w.sites[s["id"]] = dict(kind=10, x=s["x"], y=s["y"], settlement=s["settlement"])
    for r in gd["roads"]:
        w.events.append(dict(id=r["id"], kind=EV_ROAD, year=r["year"], builder=r["builder"], partner=r["partner"],
                             regions=r["regions"], sites=[], motive=r["motive"], **{"from": r["frm"], "to": r["to"]}))
        w.relations[("road", r["id"])] = (r["until"], r["until_event"])
    for s in gd["seas"]:
        w.events.append(dict(id=s["id"], kind=EV_SEA, year=s["year"], builder=s["builder"], partner=s["partner"],
                             regions=[], sites=s["sites"], motive=0, **{"from": s["frm"], "to": s["to"]}))
        w.relations[("sea_route", s["id"])] = (None, 0)
    w.events.sort(key=lambda e: e["id"])
    w.bridge_limit = t["bridge_cells"]
    w.shared_ground = t["shared_ground"]
    w.ferry_limit = ferry_of(t)
    for kind, a, b, since, until in gd["rels"]:
        w.rels.append((kind, a, b, since, until))
    w.control = sorted(gd["control"])
    return w


# ---------------------------------------------------------------------------
# 6 to 10: the network
# ---------------------------------------------------------------------------

def works_cells(w, P):
    """6.2: the works cells of the borders of P by their natural class."""
    g = w.grid
    t = g.t
    out = set()
    for k in range(len(P) - 1):
        a, b = P[k], P[k + 1]
        row = w.border(a, b)
        if row is None or row["walk_pairs"] > 0:   # T-5: a missing border row gives no works
            continue
        if row["pass_id"] > 0:
            for c in w.passes.get(row["pass_id"], []):
                if 0 <= c < w.N * w.N and g.region[c] in (a, b):
                    out.add(c)
        else:
            low = row["low_y"] * w.N + row["low_x"]
            out.update(disc(g, low, t["cut_radius"], lambda i: g.land(i) and g.region[i] in (a, b)))
    return out


def tier3_box(w, P):
    m = w.grid.t["tier3_margin"]
    bs = [w.bounds[r] for r in P if r in w.bounds]
    x0, y0 = min(b[0] for b in bs), min(b[1] for b in bs)
    x1, y1 = max(b[2] for b in bs), max(b[3] for b in bs)
    return (max(0, x0 - m), max(0, y0 - m), min(w.N - 1, x1 + m), min(w.N - 1, y1 + m))


def trace_road(w, ev, shared):
    """6.3 with the land bodies, tier 4 and L-N5 (impl notes): (tier found 0 to 4, cells, cost, rule). Tier 0 with no
    search when an end lies on no land body, or the ends lie on different bodies and bridge_cells is 0. L-N7: the
    realm land of the builder in the 142's year; L-N9: `ground` the earlier road rows' cells (or None)."""
    g = w.grid
    src, dst = w.cell(ev["from"]), w.cell(ev["to"])
    P = ev["regions"]
    body = g.bodies()
    if body[src] == 0 or body[dst] == 0:
        return 0, [], 0, None
    B = 0 if body[src] == body[dst] else g.t["bridge_cells"]
    if body[src] != body[dst] and B == 0:
        return 0, [], 0, None
    works = works_cells(w, P)
    ends = end_cells(g, (src, dst))
    realm = w.realm(ev["builder"], ev["year"])
    ground = shared if g.t["shared_ground"] == 1 else None
    for tier in (1, 2, 3, 4):
        rule = LandRule(tier, P, works, ends, tier3_box(w, P) if tier == 3 else None, B, realm, ground)
        r = trace_land(g, rule, src, dst, shared)
        if r[0]:
            return r + (rule,)
    return 0, [], 0, None


def ferry_search(w, ev, ferry_flag):
    """P6-06a 2.2: one Dijkstra of 5 from a to b over A (land of body(a)), W (water >= 2) and B (land of body(b)) with
    the moves of the table; (cells, cost) or None."""
    g = w.grid
    t = g.t
    N = w.N
    src, dst = w.cell(ev["from"]), w.cell(ev["to"])
    body = g.bodies()
    ba, bb = body[src], body[dst]
    fp = ferry_of(t)
    sp = t["shared_permille"]
    home = set(ev["regions"]) | set(w.realm(ev["builder"], ev["year"]))
    water, region = g.water, g.region

    def cls(v):   # 0 A, 1 W, 2 B, -1 none
        if water[v] >= LAKE:
            return 1
        b = body[v]
        return 0 if b == ba else 2 if b == bb else -1

    def allowed(v):
        return cls(v) >= 0

    def step(u, v):
        cu, cv = cls(u), cls(v)
        L = 7 if is_diag(N, u, v) else 5
        if cu == cv and cu != 1:   # A to A, B to B: the land corner rule, step_cost(u, v, false, false), steep off home
            if not land_corner_ok(g, u, v):
                return None
            return land_cost(g, u, v, False, region[v] not in home)
        if cu == 1 and cv == 1:   # W to W: the water corner rule
            if is_diag(N, u, v):
                ux, uy, vx, vy = u % N, u // N, v % N, v // N
                if water[uy * N + vx] <= 1 and water[vy * N + ux] <= 1:
                    return None
            wgt = L * fp
            if ferry_flag[v]:
                wgt = wgt * sp // 1000
            return wgt
        if (cu, cv) in ((0, 1), (1, 2)):   # A to W, W to B: no corner rule
            return L * fp
        return None
    return search(g, src, dst, allowed, step, t["max_settled"])


def split_ferry_path(g, cells):
    """2.2: (La index, first water index, last water index, Lb index) of a path A..., W..., B..."""
    i0 = next(i for i, c in enumerate(cells) if g.water[c] >= LAKE)
    i1 = i0
    while g.water[cells[i1 + 1]] >= LAKE:
        i1 += 1
    return i0 - 1, i0, i1, i1 + 1


def trace_leg(w, ev, a, z, road_flag, near, key, smoothing=True):
    """P6-06a 2.3: a leg from a to z as a road of 6.3 on one body (no bridge moves), the row's P, realm land, works and
    ground, the end cells of its own ends, tiers 1 to 4, then the smoothing; [a] when a = z; None when every tier
    fails."""
    if a == z:
        return [a]
    g = w.grid
    P = ev["regions"]
    works = works_cells(w, P)
    ends = end_cells(g, (a, z))
    realm = w.realm(ev["builder"], ev["year"])
    ground = road_flag if g.t["shared_ground"] == 1 else None
    for tier in (1, 2, 3, 4):
        rule = LandRule(tier, P, works, ends, tier3_box(w, P) if tier == 3 else None, 0, realm, ground)
        r = trace_land(g, rule, a, z, road_flag)
        if r[0]:
            return smooth(g, rule, r[1], road_flag, key, near) if smoothing else r[1]
    return None


def ferry_road(w, ev, road_flag, ferry_flag, near, key, smoothing=True):
    """P6-06a 2.1 to 2.3: (chain, crossing) of a ferry road, or None (the row stays trace 0). Only for ends on two
    different land bodies."""
    g = w.grid
    src, dst = w.cell(ev["from"]), w.cell(ev["to"])
    body = g.bodies()
    if body[src] == 0 or body[dst] == 0 or body[src] == body[dst]:
        return None
    r = ferry_search(w, ev, ferry_flag)
    if r is None:
        return None
    path = r[0]
    ia, i0, i1, ib = split_ferry_path(g, path)
    la = trace_leg(w, ev, src, path[ia], road_flag, near, key, smoothing)
    if la is None:
        return None
    lb = trace_leg(w, ev, path[ib], dst, road_flag, near, key, smoothing)   # leg B does not see leg A
    if lb is None:
        return None
    crossing = path[i0:i1 + 1]
    return la + crossing + lb, crossing


def ferry_of_row(g, r, N):
    """P6-06a 2.7 RoadIndex::ferry(id): (landing_a, first_water, last_water, landing_b) of a trace-4 row, else None."""
    if r[1] not in (1, 2) or r[13] != TRACE_FERRY:
        return None
    cs = decode_points(r[15], N)
    ia, i0, i1, ib = split_ferry_path(g, cs)
    return cs[ia], cs[i0], cs[i1], cs[ib]


def crossing_cells(g, r, N):
    """The crossing of a trace-4 row (its one water run), else []."""
    f = ferry_of_row(g, r, N)
    if f is None:
        return []
    cs = decode_points(r[15], N)
    return cs[cs.index(f[1]):cs.index(f[2]) + 1]


def stands_interval(s):
    return s["founded"], s["ruined"]


def trail_candidates(w, road_pairs):
    """8.1: (o, s, t) ascending."""
    t = w.grid.t
    N = w.N
    E = w.E
    ids = sorted(w.settlements)
    out = []
    lim = 5 * t["trail_max_cells"]
    for a_i, s in enumerate(ids):
        S = w.settlements[s]
        us = S["ruined"] if S["ruined"] is not None else E + 1
        for tt in ids[a_i + 1:]:
            T = w.settlements[tt]
            ut = T["ruined"] if T["ruined"] is not None else E + 1
            if not max(S["founded"], T["founded"]) < min(us, ut):
                continue
            if S["region"] != T["region"]:
                row = w.border(S["region"], T["region"])
                if row is None or row["walk_pairs"] <= 0:
                    continue
            dx, dy = abs(S["x"] - T["x"]), abs(S["y"] - T["y"])
            o = 5 * max(dx, dy) + 2 * min(dx, dy)
            if o > lim:
                continue
            if (s, tt) in road_pairs:
                continue
            out.append((o, s, tt))
    out.sort()
    return out


def trace_trail(w, s, tt, shared, road_flag=None):
    """8.2: tier 1 with no works, the end cells of s and t, P = (region(s)) or (region(s), region(t)), and the box of
    the two cells grown by trail_margin."""
    g = w.grid
    S, T = w.settlements[s], w.settlements[tt]
    P = [S["region"]] if S["region"] == T["region"] else [S["region"], T["region"]]
    src, dst = w.cell(s), w.cell(tt)
    m = g.t["trail_margin"]
    box = (max(0, min(S["x"], T["x"]) - m), max(0, min(S["y"], T["y"]) - m),
           min(w.N - 1, max(S["x"], T["x"]) + m), min(w.N - 1, max(S["y"], T["y"]) + m))
    ground = road_flag if (g.t["shared_ground"] == 1 and road_flag is not None) else None   # L-N9 1: road rows only
    rule = LandRule(1, P, (), end_cells(g, (src, dst)), box, 0, (), ground)
    return trace_land(g, rule, src, dst, shared) + (rule,)


def trail_years(w, s, tt):
    """8.3: built, ended (None when both stand at E), ending event."""
    S, T = w.settlements[s], w.settlements[tt]
    built = max(S["founded"], T["founded"])
    fallen = [(X["ruined"], sid) for sid, X in ((s, S), (tt, T)) if X["ruined"] is not None]
    if not fallen:
        return built, None, 0
    ended = min(f[0] for f in fallen)
    who = min(sid for y, sid in fallen if y == ended)
    return built, ended, w.settlements[who]["ruin_event"]


def network(w, smoothing=True):
    """9: rows (16 columns, points as bytes) in id order, and the count of untraced trail candidates. Every road and
    trail chain is smoothed by L-N6 (rule 0) before it is stored and marked as shared ground; a road found at tier 4
    is stored as trace 3. smoothing=False gives the chains as the search found them (for the property of L-N6)."""
    g = w.grid
    NN = w.N * w.N
    key = wander_key(w.seed)
    road_flag = bytearray(NN)
    ferry_flag = bytearray(NN)   # P6-06a 2.4: SHARED_FERRY
    sea_flag = bytearray(NN)
    trail_flag = bytearray(NN)
    rows = []
    road_pairs = set()
    R = g.t["near_cells"]
    near = bytearray(b"\xff" * NN)
    for ev in w.events:
        if ev["kind"] == EV_ROAD:
            kind = KIND_PASS_ROAD if ev["motive"] == 4 else KIND_ROAD
            tier, cells, _c, rule = trace_road(w, ev, road_flag)
            if tier and smoothing:
                cells = smooth(g, rule, cells, road_flag, key, near)
            trace = min(tier, 3)
            crossing = []
            if not tier and V050 and ferry_of(g.t) > 0:   # P6-06a 2.1: every tier failed (or bridge_cells 0)
                f = ferry_road(w, ev, road_flag, ferry_flag, near, key, smoothing)
                if f is not None:
                    cells, crossing = f
                    trace = TRACE_FERRY
            xs = set(crossing)
            land = [c for c in cells if c not in xs]
            for c in land:   # 2.4: the land cells of both legs are ground and enter the near field
                road_flag[c] = 1
            if R > 0:
                update_near(near, land, R, w.N)
            for c in crossing:   # 2.4: the crossing gets only SHARED_FERRY
                ferry_flag[c] = 1
            until, ue = w.relations.get(("road", ev["id"]), (None, 0))
            rows.append([len(rows) + 1, kind, WIDTH[kind], ev["from"], ev["to"], 0, 0, ev["builder"], ev["partner"],
                         ev["year"], ev["id"], until, ue, trace, len(cells), encode_points(cells, w.N)])
            road_pairs.add((min(ev["from"], ev["to"]), max(ev["from"], ev["to"])))
        else:
            s1, s2 = ev["sites"][0], ev["sites"][1]
            src = w.sites[s1]["y"] * w.N + w.sites[s1]["x"]
            dst = w.sites[s2]["y"] * w.N + w.sites[s2]["x"]
            tier, cells, _c = trace_sea(g, src, dst, sea_flag)
            for c in cells:
                sea_flag[c] = 1
            until, ue = w.relations.get(("sea_route", ev["id"]), (None, 0))
            rows.append([len(rows) + 1, KIND_SEA, 0, ev["from"], ev["to"], s1, s2, ev["builder"], ev["partner"],
                         ev["year"], ev["id"], until, ue, tier, len(cells), encode_points(cells, w.N)])
    tm = g.t["trails_max"]
    count = {}
    untraced = 0
    shared = bytearray(a | b for a, b in zip(road_flag, trail_flag))
    for o, s, tt in trail_candidates(w, road_pairs):
        if count.get(s, 0) >= tm or count.get(tt, 0) >= tm:
            continue
        tier, cells, _c, rule = trace_trail(w, s, tt, shared, road_flag)
        if not tier:
            untraced += 1
            continue
        if smoothing:
            cells = smooth(g, rule, cells, shared, key, None, True)
        count[s] = count.get(s, 0) + 1
        count[tt] = count.get(tt, 0) + 1
        for c in cells:
            trail_flag[c] = 1
            shared[c] = 1
        built, ended, ending = trail_years(w, s, tt)
        rows.append([len(rows) + 1, KIND_TRAIL, 1, s, tt, 0, 0, 0, 0, built, 0, ended, ending, 1, len(cells),
                     encode_points(cells, w.N)])
    return [tuple(r) for r in rows], untraced


def row_line(r):
    return " ".join("NULL" if v is None else (v.hex() if isinstance(v, bytes) else str(v)) for v in r)


def rows_hash(rows):
    """25: the sha256 of the road rows in id order, each row its 16 columns separated by one space (ended_year NULL
    when absent, points as lower-case hex), each line ended by LF (reading T-6)."""
    return hashlib.sha256("".join(row_line(r) + "\n" for r in rows).encode("ascii")).hexdigest()


# ---------------------------------------------------------------------------
# 10, 14: in force, old roads
# ---------------------------------------------------------------------------

def in_force(r, Y):
    return r[9] <= Y and (r[11] is None or Y < r[11])


def old_road(r, Y):
    return r[1] in (1, 2) and r[11] is not None and r[11] <= Y


def cells_of(r, N):
    return decode_points(r[15], N)


# ---------------------------------------------------------------------------
# 15: the reader checks
# ---------------------------------------------------------------------------

def road_table_problem(w, rows):
    """W1 to W8 on rows in id order, checks in order per row; the first failure with the prefix `road: `; None when
    none (reading T-7 for W6's coverage)."""
    N = w.N
    g = w.grid
    evs = {e["id"]: e for e in w.events}
    order = [e["id"] for e in w.events]   # every 142 and 147 ascending
    k_next = 0
    seen_trail = False
    earlier = set()   # L-N9 W8: the cells of the rows of kind 1 and 2 read so far

    def err(key, *a):
        return "road: " + MSG[key] % a
    for pos, r in enumerate(rows):
        rid, kind, width, fs, ts, fsite, tsite, builder, partner, by, be, ey, ee, trace, ncells, pts = r
        # W1
        # P6-06a 2.7: trace 4 only on kinds 1 and 2 and only when routes.ferry_permille > 0
        ferry = V050 and trace == TRACE_FERRY and kind in (1, 2) and w.ferry_limit > 0
        if rid != pos + 1 or kind not in (1, 2, 3, 4) or width != WIDTH[kind] or (trace not in (0, 1, 2, 3) and not ferry) or \
                (kind == 3 and trace != 1) or (kind == 4 and trace not in (0, 1)):
            return err("W1", rid)
        # W2
        try:
            cells = decode_points(pts, N)
        except BadPoints:
            return err("W2", rid)
        if len(cells) != ncells or (ncells == 0) != (trace == 0) or len(set(cells)) != len(cells):
            return err("W2", rid)
        # W3, W4
        if kind in (1, 2):
            e = evs.get(be)
            rel = w.relations.get(("road", be), (None, 0))
            if e is None or e["kind"] != EV_ROAD or e["year"] != by or e["from"] != fs or e["to"] != ts or \
                    e["builder"] != builder or e["partner"] != partner or (kind == 2) != (e["motive"] == 4) or \
                    ey != rel[0] or ee != rel[1] or fsite != 0 or tsite != 0:
                return err("W3", rid, be)
        elif kind == 4:
            e = evs.get(be)
            rel = w.relations.get(("sea_route", be), (None, 0))
            if e is None or e["kind"] != EV_SEA or e["year"] != by or e["from"] != fs or e["to"] != ts or \
                    e["builder"] != builder or e["partner"] != partner or e["sites"] != [fsite, tsite] or \
                    ey != rel[0] or ee != rel[1]:
                return err("W4", rid, be)
        else:
            ok = be == 0 and builder == 0 and partner == 0 and fsite == 0 and tsite == 0 and fs < ts and \
                fs in w.settlements and ts in w.settlements
            if ok:
                ok = (by, ey, ee) == trail_years(w, fs, ts)
            if not ok:
                return err("W5", rid)
        # W6 (lead ruling R-1, impl reading I-2: a 142 or 147 with no row is reported at the first trail row, or at
        # r<rows + 1> when the table has no trail)
        if kind == 3:
            if not seen_trail and k_next < len(order):
                return err("W6", rid)
            seen_trail = True
        else:
            if seen_trail or k_next >= len(order) or order[k_next] != be:
                return err("W6", rid)
            k_next += 1
        # W7
        if cells:
            if kind == 4:
                a = w.sites[fsite]["y"] * N + w.sites[fsite]["x"]
                z = w.sites[tsite]["y"] * N + w.sites[tsite]["x"]
            else:
                a, z = w.cell(fs), w.cell(ts)
            if cells[0] != a:
                return err("W7", rid, cells[0] % N, cells[0] // N)
            if trace == TRACE_FERRY:   # P6-06a 2.7 W7 (W1 let only kinds 1 and 2 through)
                bad_at = ferry_chain_problem(g, cells)
                if bad_at is None and cells[-1] != z:
                    bad_at = cells[-1]
                if bad_at is not None:
                    return err("W7", rid, bad_at % N, bad_at // N)
                cells = None   # the bridge rule below does not apply
        if cells:
            on_bridge = water_bridges(g, cells, w.bridge_limit) if kind in (1, 2) else set()
            for p, c in enumerate(cells):
                if kind != 4:
                    bad = not g.land(c) and p not in on_bridge
                else:
                    bad = 0 < p < len(cells) - 1 and g.water[c] != OCEAN
                if not bad and p > 0:
                    u = cells[p - 1]
                    if kind == 4:
                        if g.water[u] == OCEAN and g.water[c] == OCEAN:
                            bad = not sea_corner_ok(g, u, c)
                    elif p - 1 not in on_bridge and p not in on_bridge:
                        bad = not land_corner_ok(g, u, c)
                if bad:
                    return err("W7", rid, c % N, c // N)
            if cells[-1] != z:
                return err("W7", rid, cells[-1] % N, cells[-1] // N)
        # W8 (L-N7 6, L-N9 7); P6-06a 2.7: trace 4, like 3, is not checked
        if cells is None:
            cells = decode_points(pts, N)
        P = None
        realm = frozenset()
        if kind in (1, 2) and trace in (1, 2):
            P = evs[be]["regions"]
            realm = w.realm(builder, by)
        elif kind == 3 and cells:
            a_r, b_r = w.settlements[fs]["region"], w.settlements[ts]["region"]
            P = [a_r] if a_r == b_r else [a_r, b_r]
        if P is not None and not regions_follow(g, cells, P, realm, earlier if w.shared_ground == 1 else None):
            return err("W8", rid)
        if kind in (1, 2):
            earlier.update(cells)
    if k_next < len(order):
        return err("W6", len(rows) + 1)
    return None


def ferry_chain_problem(g, cells):
    """P6-06a 2.7 W7 for a row of trace 4: exactly one maximal run of water cells (water >= 2) with a land chain cell
    before and after it; the water corner rule between two cells of the run; no corner rule on the steps into and out
    of it; the land corner rule between two land cells. The first cell that breaks it, in chain order, or None.
    Reading F-T3: a chain with no water cell breaks at its last cell (checked after the end cell)."""
    N = g.N
    water = g.water
    state = 0   # 0 before the run, 1 in it, 2 after it
    for p, c in enumerate(cells):
        wet = water[c] >= LAKE
        if wet:
            if state == 2 or p == 0 or p == len(cells) - 1:
                return c
            state = 1
        elif state == 1:
            state = 2
        if p > 0:
            u = cells[p - 1]
            if wet and water[u] >= LAKE:
                if is_diag(N, u, c) and water[(u // N) * N + c % N] <= 1 and water[(c // N) * N + u % N] <= 1:
                    return c
            elif not wet and water[u] < LAKE:
                if not land_corner_ok(g, u, c):
                    return c
    if state == 0:
        return cells[-1]
    return None


def water_bridges(g, cells, B):
    """L-N8 5 (W7): the chain positions on a bridge, a maximal run i0..i1 of water cells (water 2 or 3, mixed) with
    i0 >= 1, i1 + 1 < len, at most B cells, land (water <= 1) either side and one step direction from cells[i0 - 1]
    to cells[i1 + 1]."""
    N = g.N
    out = set()
    n = len(cells)
    i = 0
    while i < n:
        if g.water[cells[i]] < LAKE:
            i += 1
            continue
        i0 = i
        while i + 1 < n and g.water[cells[i + 1]] >= LAKE:
            i += 1
        i1 = i
        i += 1
        if i0 < 1 or i1 + 1 >= n or i1 - i0 + 1 > B:
            continue
        if g.water[cells[i0 - 1]] > 1 or g.water[cells[i1 + 1]] > 1:
            continue
        steps = {(cells[m] % N - cells[m - 1] % N, cells[m] // N - cells[m - 1] // N) for m in range(i0, i1 + 2)}
        if len(steps) == 1:
            out.update(range(i0, i1 + 1))
    return out


def regions_follow(g, cells, P, realm=frozenset(), earlier=None):
    """W8 (L-N7 6, L-N9 7): the first cell's region is P_0 and the last's P_m; every land cell's region is in P or the
    realm land, or (earlier given: meta routes.shared_ground 1) the cell is in `earlier`; between consecutive land
    cells (water cells skipped) whose regions are both in P and neither realm land, idx rises by 0 or 1."""
    idx = {r: k for k, r in enumerate(P)}
    reg = g.region
    if not cells or reg[cells[0]] != P[0] or reg[cells[-1]] != P[-1]:
        return False
    prev = None
    for c in cells:
        if g.water[c] >= LAKE:
            continue
        r = reg[c]
        if r not in idx and r not in realm and not (earlier is not None and c in earlier):
            return False
        if prev is not None:
            rp = reg[prev]
            if rp in idx and r in idx and rp not in realm and r not in realm and idx[r] - idx[rp] not in (0, 1):
                return False
        prev = c
    return True


# ---------------------------------------------------------------------------
# 16: world report v4, [routes]
# ---------------------------------------------------------------------------

def pq(xs, q):
    xs = sorted(xs)
    return xs[(len(xs) - 1) * q // 100] if xs else 0


def step_len(N, cells):
    return sum(7 if is_diag(N, a, b) else 5 for a, b in zip(cells, cells[1:]))


def o_of(N, a, b):
    dx, dy = abs(a % N - b % N), abs(a // N - b // N)
    return 5 * max(dx, dy) + 2 * min(dx, dy)


def routes_lines(w, rows, untraced):
    N = w.N
    g = w.grid
    E = w.E
    cells = {r[0]: decode_points(r[15], N) for r in rows}
    roads = [r for r in rows if r[1] in (1, 2)]
    trails = [r for r in rows if r[1] == 3]
    seas = [r for r in rows if r[1] == 4]
    on = {}
    xing = {r[0]: set(crossing_cells(g, r, N)) for r in roads if r[13] == TRACE_FERRY}   # P6-06a 2.8
    for r in roads:
        for c in cells[r[0]]:
            if c not in xing.get(r[0], ()):
                on[c] = on.get(c, 0) + 1
    road_cells = len(on)
    shared = sum(1 for v in on.values() if v >= 2)
    det = []
    for r in roads:
        cs = cells[r[0]]
        if len(cs) >= 2:
            o = o_of(N, cs[0], cs[-1])
            det.append(step_len(N, cs) * 1000 // o if o else 0)
    beach = sum(1 for c in on if g.beach(c))
    crossing = set()
    for r in rows:
        if r[1] in (1, 2, 3):
            crossing.update(c for c in cells[r[0]] if g.water[c] == RIVER)
    fords = sum(1 for c in crossing if g.river[c] < BRIDGE_CLASS)
    lake = set()
    for r in roads:
        lake.update(c for c in cells[r[0]] if g.water[c] >= LAKE and c not in xing.get(r[0], ()))
    bridges = len(crossing) - fords + len(lake)   # L-N5, L-N8: lake and sea bridge cells count with the river bridges
    tcells = set()
    for r in trails:
        tcells.update(cells[r[0]])
    stood = [s for s, S in sorted(w.settlements.items()) if S["ruined"] is None or S["founded"] < S["ruined"]]
    ends = set()
    tcount = {}
    for r in rows:
        if r[1] in (1, 2, 3):
            ends.update((r[3], r[4]))
        if r[1] == 3:
            tcount[r[3]] = tcount.get(r[3], 0) + 1
            tcount[r[4]] = tcount.get(r[4], 0) + 1
    unjoined = sum(1 for s in stood if s not in ends)
    by_trace = [sum(1 for r in roads if r[13] == k) for k in range(5 if V050 else 4)]

    def pm(a, b):
        return a * 1000 // b if b else 0
    vals = dict(
        roads=len(roads), roads_by_trace="/".join(str(x) for x in by_trace),
        pass_roads=sum(1 for r in roads if r[1] == 2), trails=len(trails), trails_untraced=untraced,
        sea_routes=len(seas), road_cells=road_cells, road_cells_shared_permille=pm(shared, road_cells),
        road_detour_p50_permille=pq(det, 50), road_detour_p90_permille=pq(det, 90),
        road_beach_permille=pm(beach, road_cells), fords=fords, bridges=bridges, trail_cells=len(tcells),
        settlements_unjoined=unjoined, trails_per_settlement_p50=pq([tcount.get(s, 0) for s in stood], 50),
        open_at_end="%d/%d/%d" % tuple(sum(1 for r in grp if r[11] is None) for grp in (roads, trails, seas)),
        points_bytes=sum(len(r[15]) for r in rows),
        ferries=len(xing), ferry_cells=sum(len(v) for v in xing.values()))
    _ = E
    return ["[routes]"] + ["%s = %s" % (k, vals[k]) for k in routes_keys()]


# ---------------------------------------------------------------------------
# 17.4: drawing
# ---------------------------------------------------------------------------

class DrawError(Exception):
    pass


ALL_ON = dict(roads=True, trails=True, sea_routes=True, old_roads=True)


def draw_routes(rgb, width, height, k, rows, water, year, opts=ALL_ON):
    """17.4 as changed by look round two on an RGB buffer of width x height cells at scale k (rows' cells are indices
    y * width + x)."""
    if not 1 <= k <= 16:
        raise DrawError("scale %d outside 1 to 16" % k)
    if len(rgb) != 3 * width * k * height * k or len(water) != width * height:
        raise DrawError("buffer or water size")
    W = width
    # the order E, SE, S, SW, W, NW, N, NE (D8)

    def put(c, col):
        x, y = c % W, c // W
        for yy in range(y * k, (y + 1) * k):
            base = (yy * W * k + x * k) * 3
            for xx in range(k):
                rgb[base + 3 * xx:base + 3 * xx + 3] = bytes(col)

    def cased(lst, core, case, bcase, nocase=()):
        """A cased line: case on dry neighbours, the bridge case on a water neighbour of a listed water cell, nothing
        on a water neighbour of a dry cell, then the core on every listed cell. P6-06a r2 15.3: no case on a cell of
        `nocase` (the crossing cells of old ferries)."""
        mask = set(lst) | set(nocase)
        for c in lst:
            x, y = c % W, c // W
            for dx, dy in D8:
                nx, ny = x + dx, y + dy
                if not (0 <= nx < W and 0 <= ny < height):
                    continue
                n = ny * W + nx
                if n in mask:
                    continue
                if water[n] == 0:
                    put(n, case)
                elif water[c] != 0:
                    put(n, bcase)
        for c in lst:
            put(c, core)
    cells = {r[0]: decode_points(r[15], W) for r in rows}
    # P6-06a 2.9: passes 1, 4 and 5 draw a trace-4 row's land cells only (its crossing is the one water run)

    def land_of(r):
        cs = cells[r[0]]
        if r[13] != TRACE_FERRY:
            return list(enumerate(cs))
        return [(p, c) for p, c in enumerate(cs) if water[c] <= 1]
    if opts["old_roads"]:
        lst = []
        nocase = set()
        for r in rows:
            if old_road(r, year):
                lst += [c for p, c in land_of(r) if water[c] != 0 or p % 6 < 4]
                if V050 and r[13] == TRACE_FERRY:   # r2 15.3: the old crossing's dash cells, its crossing uncased
                    lst += ferry_dash_cells(cells[r[0]], water)
                    nocase |= set(crossing_of_cells(cells[r[0]], water))
        if lst:
            cased(lst, COLOUR["ROUTE_OLD_ROAD"], COLOUR["ROUTE_OLD_ROAD_EDGE"], COLOUR["ROUTE_OLD_ROAD_EDGE"], nocase)
    if opts["sea_routes"]:
        for r in rows:
            if r[1] == 4 and in_force(r, year):
                cs = cells[r[0]]
                for p, c in enumerate(cs):
                    if p % 6 < 4:
                        put(c, COLOUR["ROUTE_SEA"])
                for e in ((cs[0], cs[-1]) if cs else ()):
                    for kk in range(1, SITE_GLYPH_OFFSET):
                        if e // W + kk < height:
                            put(e + kk * W, COLOUR["ROUTE_SEA"])
    if opts["trails"]:
        for r in rows:
            if r[1] == 3 and in_force(r, year):
                for p, c in enumerate(cells[r[0]]):
                    if p % 2 == 0:
                        put(c, COLOUR["ROUTE_TRAIL"])
    if opts["roads"] and V050:   # P6-06a r2 15.2 pass 3a (reading F-T5: under the Roads box): the dash cells of
        lst = []                   # every trace-4 row in force, ascending row id then chain order, each cell once,
        seen = set()               # cased with the road's colours; no case on any crossing cell of those rows
        nocase = set()
        for r in sorted(rows, key=lambda r: r[0]):
            if r[1] in (1, 2) and r[13] == TRACE_FERRY and in_force(r, year):
                for c in ferry_dash_cells(cells[r[0]], water):
                    if c not in seen:
                        seen.add(c)
                        lst.append(c)
                nocase |= set(crossing_of_cells(cells[r[0]], water))
        nocase |= seen
        for c in lst:
            x, y = c % W, c // W
            for dx, dy in D8:
                nx, ny = x + dx, y + dy
                if not (0 <= nx < W and 0 <= ny < height):
                    continue
                n = ny * W + nx
                if n in nocase:
                    continue
                put(n, COLOUR["ROUTE_ROAD_EDGE"] if water[n] == 0 else COLOUR["ROUTE_BRIDGE_EDGE"])
        for c in lst:
            put(c, COLOUR["ROUTE_ROAD_CORE"])
    if opts["roads"]:
        lst = []
        seen = set()
        for kind in (1, 2):
            for r in rows:
                if r[1] == kind and in_force(r, year):
                    for _p, c in land_of(r):
                        if c not in seen:
                            seen.add(c)
                            lst.append(c)
        if lst:
            cased(lst, COLOUR["ROUTE_ROAD_CORE"], COLOUR["ROUTE_ROAD_EDGE"], COLOUR["ROUTE_BRIDGE_EDGE"])
    return rgb


# ---------------------------------------------------------------------------
# P6-06a r2 15.6: the ferry canvases at the end of worldgen/tests/data/routes/grids.txt
# ---------------------------------------------------------------------------

PIXEL_WORDS = {"core": "ROUTE_ROAD_CORE", "edge": "ROUTE_ROAD_EDGE", "bedge": "ROUTE_BRIDGE_EDGE",
               "old": "ROUTE_OLD_ROAD", "oldedge": "ROUTE_OLD_ROAD_EDGE"}


def parse_canvases(path=None):
    """[{name, W, H, year, opts, water, rows, dash {id: positions}, pixel [((x, y), word)]}] of the `canvas` blocks."""
    out = []
    cur = None
    with open(path or GRIDS, encoding="ascii") as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            p = line.split()
            if p[0] == "canvas":
                kv = dict(t.split("=", 1) for t in p[2:])
                W, H = int(kv["W"]), int(kv["H"])
                opts = dict(ALL_ON)
                for o in ("roads", "trails", "sea_routes", "old_roads"):
                    if o in kv:
                        opts[o] = kv[o] == "1"
                cur = dict(name=p[1], W=W, H=H, year=int(kv["year"]), opts=opts, water=[0] * (W * H), rows=[], dash={},
                           pixel=[])
                out.append(cur)
                continue
            if cur is None:
                continue
            W = cur["W"]
            if p[0] == "lake":
                x0, y0, x1, y1 = (int(v) for v in p[1].split(","))
                for y in range(y0, y1 + 1):
                    for x in range(x0, x1 + 1):
                        cur["water"][y * W + x] = LAKE
            elif p[0] == "road":   # road ID kind=K trace=T built=Y [ended=Y] line=x0,x1,y
                kv = dict(t.split("=", 1) for t in p[2:])
                x0, x1, y = (int(v) for v in kv["line"].split(","))
                cs = [y * W + x for x in range(x0, x1 + 1)]
                ended = int(kv["ended"]) if "ended" in kv else None
                rid = int(p[1])
                cur["rows"].append((rid, int(kv["kind"]), 2, 0, 0, 0, 0, 1, 0, int(kv["built"]), 1, ended,
                                    2 if ended is not None else 0, int(kv["trace"]), len(cs), encode_points(cs, W)))
            elif p[0] == "dash":
                cur["dash"][int(p[1])] = [int(v) for v in p[2].split(",")]
            elif p[0] == "pixel":
                x, y = (int(v) for v in p[1].split(","))
                cur["pixel"].append(((x, y), p[2]))
            else:
                fatal("grids.txt: unknown canvas line %s" % line)
    return out


def canvas_buffer(cv, k=1):
    buf = bytearray(3 * cv["W"] * k * cv["H"] * k)
    draw_routes(buf, cv["W"], cv["H"], k, cv["rows"], cv["water"], cv["year"], cv["opts"])
    return buf


def canvas_lines(canvases=None):
    L = []
    for cv in canvases or parse_canvases():
        for r in cv["rows"]:
            cr = crossing_of_cells(decode_points(r[15], cv["W"]), cv["water"])
            L.append("canvas %s r%d crossing %d dashes %s" % (cv["name"], r[0], len(cr),
                                                              ",".join(str(i) for i in ferry_dash_positions(len(cr)))))
        L.append("canvas %s scale 1 %s" % (cv["name"], hashlib.sha256(bytes(canvas_buffer(cv, 1))).hexdigest()))
        L.append("canvas %s scale 2 %s" % (cv["name"], hashlib.sha256(bytes(canvas_buffer(cv, 2))).hexdigest()))
    return L


def canvas_selfcheck(canvases=None):
    fails = []
    for cv in canvases or parse_canvases():
        W = cv["W"]
        for r in cv["rows"]:
            if r[0] in cv["dash"]:
                cr = crossing_of_cells(decode_points(r[15], W), cv["water"])
                got = ferry_dash_positions(len(cr))
                if got != cv["dash"][r[0]]:
                    fails.append("canvas %s r%d dashes %s, hand %s" % (cv["name"], r[0], got, cv["dash"][r[0]]))
        buf = canvas_buffer(cv)
        for (x, y), word in cv["pixel"]:
            o = (y * W + x) * 3
            want = (0, 0, 0) if word == "none" else COLOUR[PIXEL_WORDS[word]]
            if tuple(buf[o:o + 3]) != want:
                fails.append("canvas %s pixel %d,%d %s, hand %s" % (cv["name"], x, y, tuple(buf[o:o + 3]), word))
    return fails


def draw_years(w):
    return sorted({w.E // 2, 3 * w.E // 4, w.E})


def draw_hash(w, rows, year, opts=ALL_ON):
    buf = bytearray(3 * w.N * w.N)
    draw_routes(buf, w.N, w.N, 1, rows, w.grid.water, year, opts)
    return hashlib.sha256(bytes(buf)).hexdigest()


# ---------------------------------------------------------------------------
# 21: invariants on a computed (or stored) table
# ---------------------------------------------------------------------------

def invariants(w, rows, untraced=None):
    """Invariants 1 to 8 and 10's row form on rows (stored or computed); a list of problem strings. 7 (optimality) is
    the comparison with network(), done by the caller."""
    out = []
    N = w.N
    g = w.grid
    t = g.t
    p = road_table_problem(w, rows)
    if p:
        out.append("reader: " + p)
        return out
    evs = {e["id"]: e for e in w.events}
    n142 = sum(1 for e in w.events if e["kind"] == EV_ROAD)
    n147 = len(w.events) - n142
    if sum(1 for r in rows if r[1] in (1, 2)) != n142 or sum(1 for r in rows if r[1] == 4) != n147:
        out.append("1: coverage")
    pairs = {}
    for r in rows:
        cs = decode_points(r[15], N)
        for a, b in zip(cs, cs[1:]):
            if cheb(a, b, N) != 1:
                out.append("2: r%d not 8-connected" % r[0])
        if any(g.water[c] >= LAKE for c in cs) and (r[1] == 3 or (r[1] in (1, 2) and (
                g.bodies()[w.cell(r[3])] == g.bodies()[w.cell(r[4])]))):
            out.append("3: r%d on water without a bridge between two land bodies (L-N5, L-N8)" % r[0])
        if r[1] in (1, 2) and r[13] == 1:
            e = evs[r[10]]
            src, dst = w.cell(e["from"]), w.cell(e["to"])
            works = works_cells(w, e["regions"])
            ends = end_cells(g, (src, dst))
            for a, b in zip(cs, cs[1:]):
                # L-N1: a tier-1 step onto land is a works or end cell or within the raw grade (no walk_area); L-N5's
                # steps onto lake cells have no grade rule; L-N6 adds no other step
                if g.water[b] < LAKE and not (b in works or b in ends or
                                               grade_raw(g, a, b) <= t["grade_max_permille"]):
                    out.append("4: r%d tier 1 with a steep step at %d" % (r[0], b))
                    break
        # a trace-3 row may leave its tier-3 box when tier 4 found it (impl notes, "Untraced roads"); the replay of 7
        # decides
        if r[1] == 3:
            for s in (r[3], r[4]):
                pairs[s] = pairs.get(s, 0) + 1
    if any(v > t["trails_max"] for v in pairs.values()):
        out.append("6: trails_max")
    body = g.bodies()
    for r in rows:   # P6-06a invariants 1 and 2 (the row form; La, Lb and the legs by the replay of the caller)
        if r[13] == TRACE_FERRY:
            a, z = w.cell(r[3]), w.cell(r[4])
            if r[1] not in (1, 2) or not body[a] or not body[z] or body[a] == body[z] or w.ferry_limit <= 0:
                out.append("P6-06a 1: r%d trace 4 on kind %d, bodies %d and %d" % (r[0], r[1], body[a], body[z]))
            elif ferry_chain_problem(g, decode_points(r[15], N)) is not None:
                out.append("P6-06a 1: r%d is not leg, one water run, leg" % r[0])
        elif r[1] in (1, 2) and r[13] == 0 and V050 and w.ferry_limit > 0:
            a, z = w.cell(r[3]), w.cell(r[4])
            if body[a] and body[z] and body[a] != body[z] and \
                    ferry_search(w, next(e for e in w.events if e["id"] == r[10]), bytearray(N * N)) is not None:
                # 2: a tier-0 row between two bodies whose search succeeds needs a failed leg; the replay decides
                pass
    road_ends = {(min(r[3], r[4]), max(r[3], r[4])) for r in rows if r[1] in (1, 2)}
    if any((r[3], r[4]) in road_ends for r in rows if r[1] == 3):
        out.append("6: a trail duplicates a road")
    return out


def years_changes(w, rows):
    """Invariant 8: in_force changes only in years of a 142, 147, 148, a founding or a ruin."""
    ys = {0}
    for r in rows:
        ys.add(r[9])
        if r[11] is not None:
            ys.add(r[11])
    allowed = {e["year"] for e in w.events}
    for s in w.settlements.values():
        allowed.add(s["founded"])
        if s["ruined"] is not None:
            allowed.add(s["ruined"])
    allowed.update(v[0] for v in w.relations.values() if v[0] is not None)
    return sorted(y for y in ys if y not in allowed and y != 0)


# ---------------------------------------------------------------------------
# Vectors (golden): hand-checked and computed, each also recomputed by the C++ port (p6_03_checks.hpp)
# ---------------------------------------------------------------------------

VEC_SEED = 42
# (label, diag, eu, ev, beach, wander, water_v, river_v, shared, steep): 4.2's worked examples (with G 100, shore 1500)
# then each term alone (24.2 item 2)
COST_CASES = (
    ("example-climb", 0, 1000, 1040, 0, 150, 0, 0, 0, 0),
    ("example-beach", 0, 1000, 1040, 1, 150, 0, 0, 0, 0),
    ("example-shared", 0, 1000, 1040, 0, 150, 0, 0, 1, 0),
    ("example-diag-flat", 1, 500, 500, 0, 0, 0, 0, 0, 0),
    ("flat", 0, 500, 500, 0, 0, 0, 0, 0, 0),
    ("grade-100", 0, 500, 540, 0, 0, 0, 0, 0, 0),
    ("grade-280", 0, 500, 612, 0, 0, 0, 0, 0, 0),
    ("grade-281", 0, 500, 613, 0, 0, 0, 0, 0, 0),
    ("grade-cap", 0, 100, 2100, 0, 0, 0, 0, 0, 0),
    ("grade-down", 0, 540, 500, 0, 0, 0, 0, 0, 0),
    ("diag-grade", 1, 500, 600, 0, 0, 0, 0, 0, 0),
    ("beach", 0, 500, 500, 1, 0, 0, 0, 0, 0),
    ("wander-300", 0, 500, 500, 0, 300, 0, 0, 0, 0),
    ("ford-class-2", 0, 500, 500, 0, 0, 1, 2, 0, 0),
    ("bridge-class-3", 0, 500, 500, 0, 0, 1, 3, 0, 0),
    ("river-class-0-dry", 0, 500, 500, 0, 0, 0, 5, 0, 0),
    ("shared", 0, 500, 500, 0, 0, 0, 0, 1, 0),
    ("steep", 0, 500, 700, 0, 0, 0, 0, 0, 1),
    ("all", 1, 500, 700, 1, 300, 1, 4, 1, 1),
)
COST_EXPECT = {"example-climb": 11500, "example-beach": 26500, "example-shared": 7475, "example-diag-flat": 7000,
               "flat": 5000, "grade-100": 10000, "ford-class-2": 9000, "bridge-class-3": 17000}   # hand-checked (4.2)
# the bound of w (11): at the shipped values w <= 7,871,600 before the steep factor
W_BOUND_SHIPPED = 7 * 401000 * 2800 // 1000 + 12000
# wander (24.2 item 3): (s, permille) and coordinates
WANDER_SETS = ((8, 300), (2, 300), (64, 1000), (8, 0), (8, 1000))
WANDER_XY = ((0, 0), (1, 0), (7, 7), (8, 8), (10, 3), (511, 511), (1023, 0), (1023, 1023), (100, 900))
# the 4.1 example: s = 8, (10, 3), v(1,0) 0, v(2,0) 1000, v(1,1) 0, v(2,1) 1000 -> 250
INTERP_CASES = ((0, 1000, 0, 1000, 8, 2, 3), (1000, 1000, 1000, 1000, 8, 5, 5), (0, 0, 0, 1000, 2, 1, 1),
                (1000, 0, 0, 0, 64, 0, 0), (1000, 0, 0, 0, 64, 63, 63), (17, 503, 999, 2, 8, 7, 1))
INTERP_EXPECT = {0: 250, 1: 1000, 2: 250, 3: 1000}
# codec (13.2): (label, N, cells as (x, y))
CODEC_CASES = (
    ("example", 16, ((10, 5), (11, 5), (12, 6), (12, 7))),
    ("empty", 16, ()),
    ("one", 512, ((300, 200),)),
    ("two-odd-codes", 1024, ((127, 128), (128, 129))),
    ("every-code", 64, ((10, 10), (11, 10), (12, 11), (12, 12), (11, 13), (10, 13), (9, 12), (9, 11), (10, 10))),
    ("long-varint", 2048, ((2047, 129), (2046, 130), (2045, 130))),
)
CODEC_EXPECT = {"example": "040a051002", "empty": "00"}
# decode refusals (13.3): (label, N, hex)
DECODE_BAD = (
    ("nonminimal-n", 16, "8100"),
    ("nonminimal-x", 16, "018000" + "00"),
    ("first-outside", 16, "011000"),
    ("step-outside", 16, "020f0000"),
    ("padding", 16, "020000" + "10"),
    ("trailing", 16, "0100" + "0000"),
    ("trailing-empty", 16, "0000"),
    ("truncated", 16, "040000" + "00"),
    ("code-above-7", 16, "020000" + "08"),
    ("empty-blob", 16, ""),
)


def vec_cost_lines():
    t = interim()
    out = []
    for c in COST_CASES:
        out.append("cost %s %s %d" % (c[0], " ".join(str(x) for x in c[1:]), cost_formula(t, *c[1:])))
    out.append("cost_bound_shipped %d" % W_BOUND_SHIPPED)
    return out


def vec_wander_lines():
    key = wander_key(VEC_SEED)
    out = ["wander_key %d %d" % (VEC_SEED, key)]
    for X, Y in ((0, 0), (1, 0), (0, 1), (5, 7), (128, 128), (1024, 0)):
        out.append("lattice %d %d %d" % (X, Y, lattice(key, X, Y)))
    for s, pm in WANDER_SETS:
        t = dict(interim(), wander_cells=s, wander_permille=pm)
        vals = [wander_at(key, x, y, t) for x, y in WANDER_XY]
        out.append("wander %d %d %s" % (s, pm, " ".join(str(v) for v in vals)))
    for c in INTERP_CASES:
        out.append("interp %s %d" % (" ".join(str(x) for x in c), interp(*c)))
    return out


def vec_codec_lines():
    out = []
    for label, N, xy in CODEC_CASES:
        cells = [y * N + x for x, y in xy]
        out.append("codec %s %d %s %s" % (label, N, ";".join("%d,%d" % c for c in xy) or "-",
                                          encode_points(cells, N).hex()))
    for label, N, hx in DECODE_BAD:
        try:
            decode_points(bytes.fromhex(hx), N)
            res = "accepted"
        except BadPoints:
            res = "refused"
        out.append("decode %s %d %s %s" % (label, N, hx or "-", res))
    return out


def probe(w, pr):
    g = w.grid
    N = w.N
    src = pr["src"][1] * N + pr["src"][0]
    dst = pr["dst"][1] * N + pr["dst"][0]
    t0 = g.t
    if pr["max"] is not None:
        g.t = dict(t0, max_settled=pr["max"])
    try:
        shared = bytearray(N * N)
        if pr["sea"]:
            return trace_sea(g, src, dst, shared)
        works = [y * N + x for x, y in pr["works"]]
        rule = LandRule(pr["tier"], pr["regions"], works, end_cells(g, (src, dst)), pr["box"])
        return trace_land(g, rule, src, dst, shared)
    finally:
        g.t = t0


def is_ferry_grid(gd):
    """P6-06a 9: the ferry grids (names `ferry-*`) belong to the P6-06a golden, not to the P6-03 one."""
    return gd["name"].startswith("ferry-")


def grid_lines(grids=None, ferry=False):
    out = []
    for gd in grids or parse_grids():
        if is_ferry_grid(gd) != ferry:
            continue
        w = grid_inputs(gd)
        N = w.N
        for pr in gd["probes"]:
            tier, cells, cost = probe(w, pr)
            out.append("probe %s %s %d %d %s" % (gd["name"], pr["label"], tier, cost, encode_points(cells, N).hex()))
        for e in w.events:
            if e["kind"] == EV_ROAD:
                ws = sorted(works_cells(w, e["regions"]))
                out.append("works %s e%d %s" % (gd["name"], e["id"], ";".join("%d,%d" % (c % N, c // N) for c in ws)
                                                or "-"))
        rows, untraced = network(w)
        cands = trail_candidates(w, {(min(r[3], r[4]), max(r[3], r[4])) for r in rows if r[1] in (1, 2)})
        out.append("candidates %s %s" % (gd["name"], ";".join("%d,%d,%d" % c for c in cands) or "-"))
        for r in rows:
            out.append("row %s %s" % (gd["name"], row_line(r)))
        out.append("untraced %s %d" % (gd["name"], untraced))
        out.append("problem %s %s" % (gd["name"], road_table_problem(w, rows) or "none"))
        for ln in routes_lines(w, rows, untraced)[1:]:
            out.append("routes %s %s" % (gd["name"], ln))
        for y in sorted({0, w.E // 2, w.E}):
            out.append("draw %s %d %s" % (gd["name"], y, draw_hash(w, rows, y)))
    return out


# --- the reader's corrupt copies (24.2 item 9): (label, row id, column, new value) applied to a grid's rows ---------

def corruptions(w, rows):
    """A list of (label, mutated rows, expected first error) from W1 to W8, each built on `rows` (which must pass)."""
    N = w.N
    out = []

    def mut(label, i, col, val, want):
        rs = [list(r) for r in rows]
        rs[i][col] = val
        out.append((label, [tuple(r) for r in rs], want))
    first_road = next(i for i, r in enumerate(rows) if r[1] in (1, 2) and r[13] in (1, 2))
    r = rows[first_road]
    rid = r[0]
    mut("W1-kind", first_road, 1, 5, "road: row r%d has a bad code" % rid)
    mut("W1-width", first_road, 2, 1, "road: row r%d has a bad code" % rid)
    mut("W1-id", first_road, 0, rid + 100, "road: row r%d has a bad code" % (rid + 100))
    mut("W2-cells", first_road, 14, r[14] + 1, "road: row r%d has bad points" % rid)
    mut("W2-blob", first_road, 15, r[15] + b"\x00", "road: row r%d has bad points" % rid)
    mut("W2-trace0", first_road, 13, 0, "road: row r%d has bad points" % rid)
    mut("W3-year", first_road, 9, r[9] + 1, "road: row r%d does not fit e%d" % (rid, r[10]))
    mut("W3-builder", first_road, 7, r[7] + 1, "road: row r%d does not fit e%d" % (rid, r[10]))
    mut("W3-kind", first_road, 1, 3 - r[1], "road: row r%d does not fit e%d" % (rid, r[10]))
    mut("W3-site", first_road, 5, 1, "road: row r%d does not fit e%d" % (rid, r[10]))
    sea = [i for i, x in enumerate(rows) if x[1] == 4]
    if sea:
        s = rows[sea[0]]
        mut("W4-site", sea[0], 5, s[6], "road: row r%d does not fit e%d" % (s[0], s[10]))
        mut("W4-partner", sea[0], 8, s[8] + 1, "road: row r%d does not fit e%d" % (s[0], s[10]))
    tr = [i for i, x in enumerate(rows) if x[1] == 3]
    if tr:
        x = rows[tr[0]]
        mut("W5-built", tr[0], 9, x[9] + 1, "road: trail r%d does not fit its settlements" % x[0])
        mut("W5-event", tr[0], 10, 1, "road: trail r%d does not fit its settlements" % x[0])
    # W6: two non-trail rows swapped (ids kept)
    nt = [i for i, x in enumerate(rows) if x[1] != 3]
    if len(nt) >= 2:
        rs = [list(x) for x in rows]
        a, b = nt[0], nt[1]
        rs[a], rs[b] = rs[b], rs[a]
        rs[a][0], rs[b][0] = rows[a][0], rows[b][0]
        out.append(("W6-swap", [tuple(x) for x in rs], "road: rows out of order at r%d" % rows[a][0]))
    # W6: the last non-trail row dropped and the later ids moved down; R-1: reported at the first trail row, or at
    # r<rows + 1> when there is no trail
    if nt:
        rs = [list(x) for i, x in enumerate(rows) if i != nt[-1]]
        for k, x in enumerate(rs):
            x[0] = k + 1
        at = next((x[0] for x in rs if x[1] == 3), len(rs) + 1)
        out.append(("W6-missing", [tuple(x) for x in rs], "road: rows out of order at r%d" % at))
    # W7: the road reversed (first cell is the to town)
    cs = decode_points(r[15], N)
    rv = list(reversed(cs))
    mut("W7-reversed", first_road, 15, encode_points(rv, N),
        "road: row r%d leaves its ground at cell %d,%d" % (rid, rv[0] % N, rv[0] // N))
    return out


def reader_lines(grids=None):
    out = []
    for gd in grids or parse_grids():
        if gd["name"] != "network":
            continue
        w = grid_inputs(gd)
        rows, _u = network(w)
        for label, rs, want in corruptions(w, rows):
            got = road_table_problem(w, rs)
            assert got == want, (label, got, want)
            out.append("reader %s %s %s" % (gd["name"], label, got))
    return out


# ---------------------------------------------------------------------------
# Worlds
# ---------------------------------------------------------------------------

def root_of(name):
    if name == "shipped":
        return os.path.join(REPO, "game", "data")
    return os.path.join(OUT, "roots", name)


def tuning_for(name):
    """The tuning of a world case: the data root's derive/routes.toml when it has one, else the interim values
    (every fixture root of 11 holds the shipped file, so the interim values until calibration)."""
    if os.path.isdir(name):
        return tuning_of_root(name)
    if name in ("shipped", "roads-small", "roads-sea"):
        # the P6-02 fixture roots are game/data with history.roads edits only, so their derive.routes is the shipped
        # file (the C++ tests' small_content() and sea_content() likewise)
        return tuning_of_root(root_of("shipped"))
    return tuning_of_root(root_of(name))


def world_lines(name, path, tname):
    t = tuning_for(tname)
    w = load_world(path, t)
    rows, untraced = network(w)
    out = ["case %s rows %d %s" % (name, len(rows), rows_hash(rows))]
    out += ["case %s %s" % (name, ln) for ln in routes_lines(w, rows, untraced)[1:]]
    for y in draw_years(w):
        out.append("case %s draw %d %s" % (name, y, draw_hash(w, rows, y)))
    prob = road_table_problem(w, rows)
    if prob:
        fatal("%s: the reference's own rows fail the reader: %s" % (name, prob))
    return out


def golden_text(inputs=INPUTS):
    t = interim()
    L = ["# P6-03 road network: golden vectors (docs/specs/p6-03-road-network.md r1, 25).",
         "# Written by worldgen/tests/reference/p6_03_routes_reference.py golden from the spec alone; never from C++",
         "# output. World cases from 0.44.0 input worlds (history and geography do not change in P6-03), generated by",
         "# `p6_03_routes_reference.py inputs`; tuning: the spec's interim values of 11 (T-1).",
         "constant version %s" % VERSION, "constant schema %d" % SCHEMA, "constant report_header %s" % REPORT_HEADER,
         "constant stream %d %s" % (STREAM_NUMBER, STREAM), "constant streams %d" % STREAM_COUNT,
         "constant bridge_class %d" % BRIDGE_CLASS, "constant empty_world_pages %d" % EMPTY_WORLD_PAGES]
    L += ["field %s %d %d %d" % f for f in FIELDS]
    L += ["colour %s %d %d %d" % (n, *c) for n, c in COLOURS]
    L += ["routes_key %s" % k for k in routes_keys()]
    _ = t
    L += vec_cost_lines() + vec_wander_lines() + vec_codec_lines()
    L += grid_lines()
    L += reader_lines()
    L += draw_canvas_lines()
    for name, tname, seed, size in GOLDEN_CASES:
        path = os.path.join(inputs, "%s.db" % name)
        if not os.path.exists(path):
            fatal("missing input world %s (run `inputs`)" % path)
        L += world_lines(name, path, tname)
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# Input worlds (0.44.0) and the identity golden
# ---------------------------------------------------------------------------

def make_root(name):
    """A data root: game/data with history/roads.toml edited by worldgen/tests/data/roads/<name>.toml (P6-02's
    fixtures)."""
    import re
    import shutil
    dst = root_of(name)
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(os.path.join(REPO, "game", "data"), dst)
    edits = {}
    with open(os.path.join(REPO, "worldgen", "tests", "data", "roads", name + ".toml"), encoding="utf-8") as f:
        for ln in f:
            ln = ln.strip()
            if ln and not ln.startswith("#"):
                k, v = [x.strip() for x in ln.split("=", 1)]
                edits[k] = v
    p = os.path.join(dst, "history", "roads.toml")
    out = []
    with open(p, encoding="utf-8") as f:
        for ln in f:
            m = re.match(r"^(\w+)\s*=", ln)
            if m and m.group(1) in edits:
                ln = "%s = %s\n" % (m.group(1), edits.pop(m.group(1)))
            out.append(ln)
    if edits:
        fatal("roads.toml lacks %s" % sorted(edits))
    with open(p, "w", encoding="utf-8") as f:
        f.write("".join(out))
    return dst


def cmd_inputs(argv):
    cli = argv[argv.index("--cli") + 1] if "--cli" in argv else CLI_044
    out = argv[argv.index("--out") + 1] if "--out" in argv else INPUTS
    os.makedirs(out, exist_ok=True)
    for name in ("roads-small", "roads-sea"):
        make_root(name)
    cases = list(GOLDEN_CASES) + [("roads-small-%d-512" % s, "roads-small", s, 512) for s in range(5, 10)] + \
        [("shipped-%d-512" % s, "shipped", s, 512) for s in range(10)]
    for name, root, seed, size in cases:
        p = os.path.join(out, name + ".db")
        if os.path.exists(p):
            continue
        subprocess.run([cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data", root_of(root),
                        "--out", p], check=True, stdout=subprocess.DEVNULL)
    return 0


def detail_lines(path, cli=CLI_044):
    r = subprocess.run([cli, "hash", "--db", path, "--detail"], check=True, capture_output=True, text=True)
    return [ln for ln in r.stdout.splitlines()
            if not (ln.startswith("file ") or ln.startswith("table meta ") or ln.startswith("schema "))]


def identity_text(inputs=INPUTS, cli=CLI_044):
    L = ["# P6-03 identity golden (docs/specs/p6-03-road-network.md 25, overview 5.2; invariant 9).",
         "# Recorded by the test writer from generator 0.44.0 (schema 21) before the P6-03 change, with worldgen-cli",
         "# 0.44.0 linux-gcc-release (P6-02 head), from the input worlds of `p6_03_routes_reference.py inputs`:",
         "#   shipped-0-1024, shipped-1-1024: generate --seed S --map-size 1024 --data game/data",
         "#   roads-sea-8-512: generate --seed 8 --map-size 512 --data <game/data with roads-sea's history.roads>",
         "# then `hash --db <world> --detail` without the lines that move by design at 0.45.0: `file`, `schema` (the new",
         "# table) and `table meta`. A 0.45.0 world gives these lines once its `table road` line is left out.",
         "# Each line: <case> <hash --detail line>. Never re-recorded from a later generator."]
    for name, _root, _seed, _size in IDENTITY_CASES:
        for ln in detail_lines(os.path.join(inputs, name + ".db"), cli):
            L.append("%s %s" % (name, ln))
    return "\n".join(L) + "\n"


# ---------------------------------------------------------------------------
# check-world
# ---------------------------------------------------------------------------

def world_version(path):
    conn = sqlite3.connect("file:%s?mode=ro&immutable=1" % path, uri=True)
    try:
        r = conn.execute("SELECT value FROM meta WHERE key = 'generator_version'").fetchone()
    finally:
        conn.close()
    return tuple(int(x) for x in r[0].split(".")) if r else (0, 0, 0)


def check_world(path, tname, cli=None):
    """On a world of 0.50.0 or later the P6-06a rules (use_050), else the P6-03 rules of its version."""
    use_050(world_version(path) >= (0, 50, 0))
    t = tuning_for(tname)
    w = load_world(path, t)
    bad = []
    rows, untraced = network(w)
    if w.stored is None:
        print("no road table: computed %d rows (sha %s)" % (len(rows), rows_hash(rows)))
        for ln in routes_lines(w, rows, untraced):
            print(ln)
        return 0
    stored = w.stored
    for a, b in zip(stored, rows):
        if tuple(a) != tuple(b):
            bad.append("row r%d differs: stored %s / reference %s" % (a[0], row_line(a), row_line(b)))
    if len(stored) != len(rows):
        bad.append("%d stored rows, %d by the reference" % (len(stored), len(rows)))
    p = road_table_problem(w, stored)
    if p:
        bad.append("reader: " + p)
    # L-N2, L-N5: the meta keys the stage writes
    if w.meta.get("routes.trails_untraced") != str(untraced):
        bad.append("meta routes.trails_untraced %r, the reference %d" % (w.meta.get("routes.trails_untraced"), untraced))
    for mk in ("bridge_cells", "shared_ground"):   # L-N8, L-N9
        if w.meta.get("routes." + mk) != str(t[mk]):
            bad.append("meta routes.%s %r, the tuning %d" % (mk, w.meta.get("routes." + mk), t[mk]))
    if V050 and w.meta.get("routes.ferry_permille") != str(ferry_of(t)):   # P6-06a 2.7: always written
        bad.append("meta routes.ferry_permille %r, the tuning %d" % (w.meta.get("routes.ferry_permille"), ferry_of(t)))
    if "routes.lake_bridge_cells" in w.meta:
        bad.append("meta still holds routes.lake_bridge_cells")
    bad += invariants(w, stored)
    yc = years_changes(w, stored)
    if yc:
        bad.append("8: in_force changes in years %s" % yc[:5])
    if cli:
        r = subprocess.run([cli, "report", "--db", path], check=True, capture_output=True, text=True)
        txt = r.stdout.splitlines()
        # before 0.50.0 the header moved with later stages (v4 at 0.45.0 to v8 at 0.49.0), and [routes] did not
        heads = [REPORT_HEADER_050] if V050 else ["# worldgen report v%d" % k for k in range(4, 9)]
        if not txt or txt[0] not in heads:
            bad.append("report header %r" % (txt[0] if txt else ""))
        # L-N2: the report reads trails_untraced from meta
        mu = w.meta.get("routes.trails_untraced")
        want = routes_lines(w, stored, int(mu) if mu is not None and mu.isdigit() else -1)
        if "[routes]" not in txt:
            bad.append("report has no [routes]")
        else:
            k = txt.index("[routes]")
            got = txt[k:k + len(want)]
            if got != want:
                bad.append("report [routes] differs: %s" % [x for x in zip(got, want) if x[0] != x[1]][:3])
    for b in bad[:40]:
        print(b)
    print("%s: %d rows, %d differences" % (path, len(rows), len(bad)))
    return 1 if bad else 0


# ---------------------------------------------------------------------------
# selfcheck
# ---------------------------------------------------------------------------

def selfcheck(inputs=INPUTS):
    fails = []

    def ok(c, what):
        if not c:
            fails.append(what)
    t = interim()
    ok(tuning_messages(t) == [], "interim values pass 11")
    ok(tuning_messages(dict(t, ford_cost=20000)) == ["ford_cost 20000 is above bridge_cost 12000"], "routes_costs")
    ok(tuning_messages(dict(t, wander_cells=1)) ==
       ["'derive.routes.wander_cells' is 1; expected an integer from 2 to 64"], "bound form")
    tf = read_tuning_file(os.path.join(INTERIM_ROOT, "derive", "routes.toml"))
    ok(tf == t and list(tf) == list(FIELD_NAMES) + list(OPTIONAL_NAMES), "data/routes/derive/routes.toml holds the interim values in order")
    for c in COST_CASES:
        if c[0] in COST_EXPECT:
            ok(cost_formula(t, *c[1:]) == COST_EXPECT[c[0]], "cost %s" % c[0])
    ok(W_BOUND_SHIPPED == 7871600, "11's bound of w")
    worst = cost_formula(t, 1, 100, 30000, 1, 300, 1, 9, 0, 0)
    ok(worst <= W_BOUND_SHIPPED, "worst step at the shipped values %d" % worst)
    for k, v in INTERP_EXPECT.items():
        ok(interp(*INTERP_CASES[k]) == v, "interp %d" % k)
    key = wander_key(VEC_SEED)
    t0 = dict(t, wander_permille=0)
    ok(all(wander_at(key, x, y, t0) == 0 for x in range(40) for y in range(40)), "wander_permille 0 gives 0")
    tw = dict(t, wander_cells=8)
    ok(all(wander_at(key, 8 * X, 8 * Y, dict(tw, wander_permille=1000)) == lattice(key, X, Y)
           for X in range(5) for Y in range(5)), "wander on a lattice point is its value")
    for label, N, xy in CODEC_CASES:
        cells = [y * N + x for x, y in xy]
        b = encode_points(cells, N)
        ok(decode_points(b, N) == cells, "codec round trip %s" % label)
        if label in CODEC_EXPECT:
            ok(b.hex() == CODEC_EXPECT[label], "codec %s" % label)
    ok(len(encode_points([k for k in range(200)], 1024)) in range(104, 107), "200 cells take 104 to 106 bytes")
    for label, N, hx in DECODE_BAD:
        try:
            decode_points(bytes.fromhex(hx), N)
            fails.append("decode %s accepted" % label)
        except BadPoints:
            pass
    grids = parse_grids()
    by = {g["name"]: g for g in grids}
    lines = grid_lines(grids)
    probes = {(ln.split()[1], ln.split()[2]): ln.split()[3:] for ln in lines if ln.startswith("probe ")}
    rows_of = {}
    for ln in lines:
        if ln.startswith("row "):
            p = ln.split()
            rows_of.setdefault(p[1], []).append(p[2:])
    # hand-checked probes (24.2 item 4)
    ok(probes[("ties", "east-then-diag")] == ["1", "12000", encode_points([0, 1, 7], 5).hex()], "ties: smaller pred")
    ok(probes[("ties", "diag-then-east")] == ["1", "12000", encode_points([10, 6, 7], 5).hex()], "ties: second")
    ok(probes[("corners", "two-river-corners")] == ["1", "14000", encode_points([0, 1, 9], 8).hex()],
       "corner rule: two river corners")
    ok(probes[("corners", "one-river-corner")][:2] == ["1", "7000"], "corner rule: one river corner")
    ok(probes[("corners", "max-settled")][0] == "0", "max_settled failure")
    ok(probes[("corners", "max-settled-enough")][0] == "1", "max_settled enough")
    ok(probes[("seacorner", "two-land-corners")][0] == "0", "sea corner rule: two land corners")
    ok(probes[("seacorner", "gap")][0] == "1", "sea: through a gap")
    # road scenarios (24.2 items 5, 7, 8)
    for gname, expect in (("coast", {1: "1"}), ("lake", {1: "1"}), ("hill", {1: "1"}), ("pass", {1: "1"}),
                          ("cut", {1: "1"}), ("steep", {1: "2"}), ("split", {1: "3"}), ("lakesplit", {1: "1"}),
                          ("river", {1: "1"}), ("lakeoff", {1: "0"}), ("lakewide", {1: "0"}), ("lakesame", {1: "1"}),
                          ("tier4", {1: "3"})):
        rws = rows_of[gname]
        for rid, tier in expect.items():
            ok(rws[rid - 1][13] == tier, "%s r%d tier %s, got %s" % (gname, rid, tier, rws[rid - 1][13]))
    for gname in ("coast", "lake", "hill", "river", "pass", "cut"):
        gd = by[gname]
        w = grid_inputs(gd)
        rows, _ = network(w)
        cs = decode_points(rows[0][15], w.N)
        g = w.grid
        if gname == "coast":
            ok(not any(g.beach(c) for c in cs[3:-3]), "coast: no beach cell away from the towns")
        if gname == "lake":
            ok(len(cs) > 12 and all(g.water[c] != LAKE for c in cs), "lake: bends round")
        if gname == "hill":
            top = max(range(w.N * w.N), key=lambda i: g.elev[i])
            ok(top not in cs, "hill: avoids the top")
        if gname == "river":
            ok(any(g.water[c] == 1 and g.river[c] < 3 for c in cs) and
               any(g.water[c] == 1 and g.river[c] >= 3 for c in cs), "river: a ford and a bridge")
        if gname in ("pass", "cut"):
            works = works_cells(w, w.events[0]["regions"])
            ok(any(c in works for c in cs), "%s: crosses on its works" % gname)
    w = grid_inputs(by["network"])
    rows, untraced = network(w)
    c1 = set(decode_points(rows[0][15], w.N))
    c2 = decode_points(rows[1][15], w.N)
    ok(len(c1 & set(c2)) >= 4 and not set(c2) <= c1, "network: the second road shares ground and leaves it")
    ok([r[10] for r in rows if r[1] != 3] == sorted(r[10] for r in rows if r[1] != 3), "network: event order")
    ok(any(r[1] == 4 for r in rows) and any(r[1] == 3 for r in rows), "network: a sea route and a trail")
    ok(road_table_problem(w, rows) is None, "network rows pass W1 to W8")
    ok(invariants(w, rows) == [], "network invariants %s" % invariants(w, rows))
    tw = grid_inputs(by["trails"])
    trows, tun = network(tw)
    ok(road_table_problem(tw, trows) is None, "trails rows pass")
    ok(invariants(tw, trows) == [], "trails invariants %s" % invariants(tw, trows))
    sw = grid_inputs(by["sea"])
    srows, _ = network(sw)
    ok(all(r[13] == 1 for r in srows), "sea: every route traced")
    ok(any(r[14] == 1 for r in srows), "sea: a shared quay gives one cell")
    ok(road_table_problem(sw, srows) is None, "sea rows pass")
    for ln in reader_lines(grids):
        pass
    # drawing on a 32 x 24 canvas (24.2 item 11)
    fails += draw_selfcheck()
    # worlds
    for name, tname, seed, size in GOLDEN_CASES[:2]:
        p = os.path.join(inputs, name + ".db")
        if os.path.exists(p):
            w = load_world(p, tuning_for(tname))
            rows, un = network(w)
            ok(road_table_problem(w, rows) is None, "%s reader" % name)
            inv = invariants(w, rows)
            ok(inv == [], "%s invariants %s" % (name, inv[:3]))
            ok(years_changes(w, rows) == [], "%s years" % name)
    if os.path.exists(GOLDEN):
        with open(GOLDEN, encoding="ascii") as f:
            ok(f.read() == golden_text(inputs), "the committed golden equals a fresh computation")
    for f in fails:
        print("FAIL", f)
    print("selfcheck: %d failures" % len(fails))
    return 1 if fails else 0


def canvas_rows():
    """A 32 x 24 canvas: a road (kind 1) along row 5 from x 2 to 20 built in 10, ended in 50; a pass road crossing a
    river column; a trail; a sea route; years 0 to 100."""
    W = 32
    def chain(xy):
        return [y * W + x for x, y in xy]
    road = chain([(x, 5) for x in range(2, 21)])
    proad = chain([(x, 12) for x in range(4, 16)])
    trail = chain([(x, 18) for x in range(3, 12)])
    sea = chain([(x, 2) for x in range(22, 31)])
    rows = [(1, 1, 2, 1, 2, 0, 0, 1, 0, 10, 5, 50, 9, 1, len(road), encode_points(road, W)),
            (2, 2, 2, 3, 4, 0, 0, 1, 0, 20, 6, None, 0, 1, len(proad), encode_points(proad, W)),
            (3, 4, 0, 1, 3, 1, 2, 1, 2, 30, 7, None, 0, 1, len(sea), encode_points(sea, W)),
            (4, 3, 1, 5, 6, 0, 0, 0, 0, 15, 0, 80, 11, 1, len(trail), encode_points(trail, W))]
    water = bytearray(W * 24)
    for y in range(24):
        water[y * W + 9] = 1          # a river column at x 9
    for x in range(21, 32):
        for y in range(0, 4):
            water[y * W + x] = 3      # a sea in the top-right corner
    return W, 24, rows, water


def draw_selfcheck():
    fails = []
    W, H, rows, water = canvas_rows()

    def px(buf, x, y, k=1):
        o = (y * k * W * k + x * k) * 3
        return tuple(buf[o:o + 3])
    b = draw_routes(bytearray(3 * W * H), W, H, 1, rows, water, 40)
    if px(b, 2, 5) != COLOUR["ROUTE_ROAD_CORE"] or px(b, 2, 4) != COLOUR["ROUTE_ROAD_EDGE"]:
        fails.append("draw: road core and casing")
    # look round two: a river cell beside a listed river cell takes the bridge case; the core runs across
    if px(b, 9, 4) != COLOUR["ROUTE_BRIDGE_EDGE"] or px(b, 9, 13) != COLOUR["ROUTE_BRIDGE_EDGE"] or \
            px(b, 9, 12) != COLOUR["ROUTE_ROAD_CORE"] or px(b, 9, 3) != (0, 0, 0):
        fails.append("draw: bridge casing on the river, core across it")
    if px(b, 3, 18) != COLOUR["ROUTE_TRAIL"] or px(b, 4, 18) != (0, 0, 0) or px(b, 3, 17) != (0, 0, 0):
        fails.append("draw: trail dots, uncased")
    if px(b, 25, 2) != COLOUR["ROUTE_SEA"] or px(b, 26, 2) != (0, 0, 0) or px(b, 28, 2) != COLOUR["ROUTE_SEA"]:
        fails.append("draw: sea dashes")
    # the sea route's ends run down to the harbour glyph: (x, y + k) for k 1 to 6
    if px(b, 22, 3) != COLOUR["ROUTE_SEA"] or px(b, 30, 8) != COLOUR["ROUTE_SEA"] or px(b, 30, 9) != (0, 0, 0):
        fails.append("draw: sea route ends extended to the glyph")
    b50 = draw_routes(bytearray(3 * W * H), W, H, 1, rows, water, 50)
    if px(b50, 2, 5) != COLOUR["ROUTE_OLD_ROAD"] or px(b50, 2, 4) != COLOUR["ROUTE_OLD_ROAD_EDGE"]:
        fails.append("draw: old road at its ended year, cased")
    b3 = draw_routes(bytearray(3 * W * 3 * H * 3), W, H, 3, rows, water, 40)
    for y in range(H * 3):
        for x in range(W * 3):
            if tuple(b3[(y * W * 3 + x) * 3:(y * W * 3 + x) * 3 + 3]) != px(b, x // 3, y // 3):
                fails.append("draw: scale 3 is scale 1 scaled")
                break
        else:
            continue
        break
    off = dict(roads=False, trails=False, sea_routes=False, old_roads=False)
    if any(draw_routes(bytearray(3 * W * H), W, H, 1, rows, water, 60, off)):
        fails.append("draw: every box off draws nothing")
    for k, bad in ((0, None), (17, None), (1, "buf"), (1, "water")):
        try:
            draw_routes(bytearray(3 * W * H + (1 if bad == "buf" else 0)), W, H, k, rows,
                        water + (b"\x00" if bad == "water" else b""), 40)
            fails.append("draw: no error for scale %d %s" % (k, bad))
        except DrawError:
            pass
    return fails


def draw_canvas_lines():
    W, H, rows, water = canvas_rows()
    out = []
    for y in (0, 10, 15, 29, 30, 40, 49, 50, 79, 80, 100):
        for name, opts in (("all", ALL_ON), ("roads", dict(ALL_ON, trails=False, sea_routes=False, old_roads=False)),
                           ("no-old", dict(ALL_ON, old_roads=False))):
            buf = draw_routes(bytearray(3 * W * H), W, H, 1, rows, water, y, opts)
            out.append("canvas %d %s %s" % (y, name, hashlib.sha256(bytes(buf)).hexdigest()))
    buf = draw_routes(bytearray(3 * W * H * 9), W, H, 3, rows, water, 40)
    out.append("canvas 40 scale3 %s" % hashlib.sha256(bytes(buf)).hexdigest())
    return out


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    cmd = argv[0]
    inputs = argv[argv.index("--inputs") + 1] if "--inputs" in argv else INPUTS
    # P6-06a: the golden, vectors, rows and selfcheck use the 0.50.0 rules unless --version 0.45.0 (the P6-03 rules,
    # which reproduce the committed P6-03 golden of before P6-06a); check-world reads the world's version
    use_050("--version" not in argv or argv[argv.index("--version") + 1] >= "0.50.0")
    if cmd == "golden":
        text = golden_text(inputs)
        if "--check" in argv:
            with open(GOLDEN, encoding="ascii") as f:
                same = f.read() == text
            print("golden: %s" % ("same" if same else "DIFFERS"))
            return 0 if same else 1
        with open(GOLDEN, "w", encoding="ascii", newline="\n") as f:
            f.write(text)
        return 0
    if cmd == "vectors":
        sys.stdout.write("\n".join(vec_cost_lines() + vec_wander_lines() + vec_codec_lines() + grid_lines() +
                                   reader_lines() + draw_canvas_lines()) + "\n")
        return 0
    if cmd == "identity":
        with open(IDENTITY, "w", encoding="ascii", newline="\n") as f:
            f.write(identity_text(inputs))
        return 0
    if cmd == "inputs":
        return cmd_inputs(argv[1:])
    if cmd == "fixture-tuning":
        os.makedirs(os.path.join(INTERIM_ROOT, "derive"), exist_ok=True)
        with open(os.path.join(INTERIM_ROOT, "derive", "routes.toml"), "w", encoding="ascii", newline="\n") as f:
            f.write(tuning_text(interim()))
        return 0
    if cmd == "rows":
        tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "shipped"
        w = load_world(argv[1], tuning_for(tname))
        rows, untraced = network(w)
        for r in rows:
            print(row_line(r))
        for ln in routes_lines(w, rows, untraced):
            print(ln)
        print("sha %s" % rows_hash(rows))
        return 0
    if cmd == "check-world":
        tname = argv[argv.index("--tuning") + 1] if "--tuning" in argv else "shipped"
        if tname == "small":
            tname = "roads-small"
        cli = argv[argv.index("--cli") + 1] if "--cli" in argv else None
        return check_world(argv[1], tname, cli)
    if cmd == "selfcheck":
        return selfcheck(inputs)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
