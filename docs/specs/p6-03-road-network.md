# P6-03 Road network

Status: **r1, 2026-12-11, for the lead's approval.** The first derivation stage of phase P6 (`p6-00-derivation-polish-overview.md` 3.1 row "P6-03 Road network", 5.1 to 5.7). Baseline: generator **0.44.0** (P6-02), schema 21, world report v3, history report v23, 148 event kinds, 161 streams, twenty `world-hashes.sh` cases. This stage is generator **0.45.0**, schema **22** (one new table), world report **v4**, history report v23 unchanged, 148 event kinds, **162** streams. It changes no history byte (overview 5.2).

Read: design 4 ("History opens the mountains", "Borders are recorded"), 6 (the `road` row, the rules under the table), 7 (levelled ground under roads and paths, roads carved from their polylines, built ways through steep ground, "the roads that once served them"); P6-00 whole; P6-02 r3 (2, 5, 6.4, 7, 8, 13, 14, 15, 27); P1-07 3 (`height_mm`); P1-05 R5 (`walk_area`); P1-02 (layers `water`, `river`, `coast_dist`; the ocean is one 4-connected body, invariant 8); P1-01 9.1 (`pass.path`); P1-06 (`region_border`, region bounds); P1-00 2.3 (D8 codes); P4-04 (marker drawing in cells, hashing); `docs/reviews/p6-02-viewer-notes.md`; `docs/reviews/p6-02-roads-passes-sea-world-critic.md` F3.

Paul's directions binding here. **2026-12-09** (Q-P6-00-1): roads are built in history, the polylines derived after. **2026-12-11**: "roads cannot cross the sea, can't take a carriage on the water, and in cases like that they should run just on the other side of the beach. I would also suggest that roads might be a little more organic than straight lines, like to avoid a big hill or substantial lake they should bend around them." From his review of the P6-02 maps: "its hard to tell what is a road and what is a river."

## 0. Contents

Part 1 rules (1 to 10), Part 2 data (11, 12), Part 3 schema, reader and checks (13 to 15), Part 4 report and drawing (16 to 19), Part 5 targets and tests (20 to 26), Part 6 carried items, readings, proposals and questions (27 to 31).

# Part 1. Rules

## 1. Purpose

History (P6-02) records each road as a building event (142) with its two towns and its path of regions, each sea route as an event (147) between two harbours, and the passes it improved (143). It records no ground. This stage traces each of them as a chain of cells on the 16 m grid: a road keeps to land, climbs gently, bends round hills and lakes, crosses rivers at fords and bridges, crosses ranges along the recorded pass or cut, and runs just behind the beach on a coast; later roads join the ground of earlier ones, so junctions form. It adds trails (Paul's "paths") between neighbouring settlements that no road joins, and traces sea routes over open water. Everything is stored in one table, `road`, read through the library reader `RoadIndex`. The 2D map draws roads as cased lines, trails as dotted lines and sea routes as dashed lines by year, replacing P6-02's straight links; the 3D track levels the ground under them. Nothing here changes history.

## 2. Terms and inputs

- N the map size; a cell (x, y) has index i = y × N + x; y grows southward. D8 codes and the 8-neighbour order are P1-00 2.3: 0 E (+1, 0), 1 SE (+1, +1), 2 S (0, +1), 3 SW (−1, +1), 4 W (−1, 0), 5 NW (−1, −1), 6 N (0, −1), 7 NE (+1, −1). A step is **orthogonal** (codes 0, 2, 4, 6) or **diagonal** (1, 3, 5, 7).
- Layers read: `elevation` e (i16), `water` (0 dry, 1 river, 2 lake, 3 ocean), `river` (class 0 to 15), `walk_area` (u16), `region` (u16). **Land** means `water` ∈ {0, 1}; lakes and the ocean are never land for this stage.
- h(i) = `height_mm(e(i))` (P1-07 3.2). Every land cell has e > 0, so h(i) = 40 × e(i).
- **Beach cell**: a land cell with an ocean cell among its 8 neighbours. **Coast cell at sea**: an ocean cell with a non-ocean cell among its 8 neighbours.
- **Corner rule**: a diagonal step from (x, y) to (x + dx, y + dy) has the two corner cells (x + dx, y) and (x, y + dy). For a land step it is forbidden when both corner cells have `water` ≠ 0 (it would slip between two river, lake or ocean cells). For a step between two ocean cells it is forbidden when both corner cells have `water` ≠ 3 (the ocean is 4-connected, P1-00 2.3).
- Tables read, through the library readers only (overview 5.3): `region` (bounds, `landmass`), `region_border`, `pass` (`path`), `settlement` (x, y, `region`, `founded_year`, `ruined_year`, `ruin_event`), `site` (kind 10 harbours: quay x, y, `settlement`), `relation` rows `road` and `sea_route` (`since`, `until`, `since_event`, `until_event`), and events 142 and 147 with their participants (`builder`, `partner`, `from`, `to`, the `region` path of a 142 in seq order, the two `site` of a 147) and the value `motive` of a 142.
- E is the history's end year. A settlement **stands** in year Y when `founded_year` ≤ Y and (`ruined_year` is NULL or Y < `ruined_year`).
- `div` is floor division of non-negative int64 values; every product of two non-constant terms is a `checked_mul`.
- **BRIDGE_CLASS** = 3, a constant in `worldgen/derive/routes.hpp` (not tuning, so that a reader can classify crossings without the tuning): a road cell with `water` 1 is a **bridge** when `river` ≥ BRIDGE_CLASS, else a **ford**.

## 3. Place in the pipeline

- A pipeline stage named **`routes`**, after `history`, listed in `meta.stages`; `generate --until history` skips it and `--until routes` is the full run. It runs only when `history` ran; a world generated with `--until` an earlier stage has an empty `road` table.
- Code under `worldgen/src/derive/` (`routes.cpp` the stage, `routes_trace.cpp` the cost grid and search, `routes_trails.cpp` the trail pairs, `routes_points.cpp` the encoding); public pure functions in `worldgen/include/worldgen/derive/routes.hpp` (13.3). Tuning: the new fixed-id tuning kind **`derive`**, id `routes`, file `game/data/derive/routes.toml` (11), required in every data root, entering `content_hash`.
- It reads the stored world (layers and tables written by earlier stages) through the library readers, never history's memory, so its output is a function of the world file, the seed and its tuning (overview 5.3). It writes only the table `road` and its `meta.stages` entry.
- It runs on one thread. Each trace reads the cells of the rows traced before it (9), so the rows are traced in a fixed sequence.

## 4. The cost grid

### 4.1 Wander

A smooth integer field that bends otherwise straight least-cost lines. With s = `wander_cells` and the key K_w = `stream_key(seed, "derive.routes.wander")` (stream 162):

```
v(X, Y) = draw(K_w, 0, X, Y, 0) mod 1001                       X, Y >= 0 lattice coordinates
X = x div s, Y = y div s, fx = x mod s, fy = y mod s
n(x, y) = ( v(X, Y)     (s - fx)(s - fy) + v(X + 1, Y)     fx (s - fy)
          + v(X, Y + 1) (s - fx) fy      + v(X + 1, Y + 1) fx fy ) div (s * s)          0..1000
wander(i) = wander_permille * n(x, y) div 1000
```

`draw` is P3-02's `history::draw` (w0 = 0). The lattice may run one beyond the map edge (X + 1 = ceil(N / s)); its draws are keyed like any other. The lattice values may be cached per world; a cache and a recomputation give the same numbers. Example: s = 8, (x, y) = (10, 3), v(1, 0) = 0, v(2, 0) = 1000, v(1, 1) = 0, v(2, 1) = 1000: fx 2, fy 3, n = (1000 × 2 × 5 + 1000 × 2 × 3) div 64 = 16000 div 64 = 250.

### 4.2 Step cost

For a step u → v of a land trace (roads and trails):

```
L = 5 (orthogonal) or 7 (diagonal);   R = 16000 (orthogonal) or 22627 (diagonal)      mm of run
g_raw = |h(v) - h(u)| * 1000 div R                                                     grade, per mille
g = min(g_raw, grade_cap_permille)
base = L * (1000 + g * g * 1000 div (G * G))                    G = grade_ref_permille
F = 1000 + (v is a beach cell ? shore_permille : 0) + wander(v)
river = water(v) = 1 ? (river(v) >= BRIDGE_CLASS ? bridge_cost : ford_cost) : 0
c = base * F div 1000 + river
c = c * shared_permille div 1000           if v is a shared cell (9)
c = c * steep_factor                       if the step is steep (6.3; tiers 2 and 3 only)
w(u, v) = c
```

For a step of a sea trace (7): base = L × 1000, F = 1000 + (v is a coast cell at sea ? `sea_shore_permille` : 0) + wander(v), river = 0, the shared factor as above, no steep factor.

Every w ≥ 500 (base ≥ 5000, F ≥ 1000, `shared_permille` ≥ 100), so a least-cost path never repeats a cell. Bounds of w in 11; path costs are summed with `checked_add`.

Worked examples (G 100, `shore_permille` 1500, wander 150, no river, not shared): an orthogonal step from e 1000 to e 1040: h differs by 1600 mm, g = 1600 × 1000 div 16000 = 100, base = 5 × (1000 + 10000000 div 10000) = 10000, F = 1150, w = 11500; the same step onto a beach cell: F = 2650, w = 26500; shared at 650: 7475. A flat diagonal step with wander 0: 7000.

So a grade of 5% costs 1.25 times a flat step, 10% twice, 20% five times: a road takes a longer way round a hill when the climb costs more than the detour, and a beach cell costs 2.5 times an inland one, so a coast road keeps one cell inland where it can.

## 5. The search

Every trace is a single-source, single-target Dijkstra over cells with the integer weights of 4.2 and a move rule (6, 7, 8) that says which steps exist.

- **Key and order.** Each cell carries (d, pred): d its cost from the source, pred its predecessor cell index. The source has (0, −1). Cells are settled once, in ascending (d, cell index), from an ordered set or a heap keyed on (d, cell index).
- **Update.** When u is settled, each neighbour v in the 8-neighbour order that the move rule allows is offered (d_u + w(u, v), u); v takes it when (d_u + w, u) < (d_v, pred_v) lexicographically (an unreached cell has (+∞, +∞)).
- **Result.** The search ends when the target is settled; the path is read back through pred and reversed, so it runs from source to target. Since every w > 0, every predecessor that attains d_v is settled before v, so pred_v is the smallest cell index u with d_u + w(u, v) = d_v. The path is therefore defined by the costs alone, whatever priority structure finds it.
- **Bounds.** The search fails when the queue empties or when it has settled `max_settled` cells without settling the target. Each move rule also confines it to a set of cells (6.2, 7, 8).

## 6. Roads

### 6.1 Which roads

One row for each `road_built` (142) event, kind 1 (**road**) for motives 1, 2 and 3 and kind 2 (**pass road**) for motive 4. Source: the `from` town's cell; target: the `to` town's cell. P = (P_0, …, P_m) the event's `region` participants in seq order (m = `borders` ≥ 1); P_0 holds the from town and P_m the to town (P6-02 R4). idx(i) = the position of `region(i)` in P, undefined when the region is not in P. The regions of P are distinct (P6-02's search settles each region once).

### 6.2 Works cells

For each k in 0 to m − 1, the border b_k = the `region_border` row of (P_k, P_{k+1}) (either order) gives works cells by its natural class (P6-02 2, whatever B holds):

| Class of b_k | Works cells |
| --- | --- |
| walk (`walk_pairs` > 0) | none |
| pass (`walk_pairs` = 0, `pass_id` > 0) | the cells of `pass.path` of that pass (P1-01 9.1) whose region is P_k or P_{k+1} |
| closed (`walk_pairs` = 0, `pass_id` = 0) | the land cells of P_k or P_{k+1} within Chebyshev distance `cut_radius` of (`low_x`, `low_y`) (the cut) |

**End cells**: the land cells within Chebyshev distance `end_radius` of the from or the to town's cell (a town's own ground). A **sound** step u → v is one with v a works cell or an end cell, or with `walk_area`(v) > 0 and g_raw ≤ `grade_max_permille`. A step that is not sound is **steep**.

### 6.3 Tiers

The road is traced with the first tier that finds a path; the row stores that tier in `trace`.

| Tier | Cells allowed | Move rule (besides land, the corner rule and the bounds) | Steep steps |
| --- | --- | --- | --- |
| 1 strict | land cells with idx defined | idx(v) ∈ {idx(u), idx(u) + 1} | not allowed |
| 2 relaxed | as tier 1 | as tier 1 | allowed, cost × `steep_factor` |
| 3 open | land cells inside the box: the union of the bounds of the regions of P, grown by `tier3_margin` cells on each side and clipped to the map | none (any region, any order) | allowed, cost × `steep_factor` |
| 0 none | | | the row is stored with `cells` 0 and no points |

So a tier-1 or tier-2 road enters the regions of its recorded path one after another, crossing each recorded border once and in order, and never steps into a region history did not record; a tier-1 road walks only walkable ground with a grade of at most `grade_max_permille` (28%, P1-05's walk limit in true terms) per step, except over the recorded pass, the recorded cut and the town grounds. Tier 3 exists for the rare road whose recorded regions hold no land route between its towns (a region whose dry land is split by a lake, a town on a pocket); tier 0 should not occur in a generated world (target RN1) and is reported when it does.

Lakes and the ocean are never entered at any tier, so a road bends round a lake and never crosses the sea (Paul, 2026-12-11).

## 7. Sea routes

One row for each `sea_route_opened` (147) event, kind 4 (**sea route**). Source: the from harbour's quay cell (`site.x`, `site.y` of the first `site` participant); target: the to harbour's quay cell. Move rule: from a land cell only to an 8-neighbouring ocean cell (only the source is land); between two ocean cells with the corner rule; from an ocean cell to the target when it is an 8-neighbour. No region or box bound beyond `max_settled`. Since the ocean is one 4-connected body (P1-02 invariant 8) and every quay touches it (P6-02 7.1), a sea route always has a path (trace 1); trace 0 is stored if the search fails. When the two quays are the same cell the row holds that one cell (a route between two towns sharing a quay).

## 8. Trails

### 8.1 Pairs

A trail joins two settlements that stood together as neighbours and that no road joins. A pair (s, t) with s < t (settlement ids) is a **candidate** when all hold:

1. their standing intervals overlap by at least one year: max(f_s, f_t) < min(u_s, u_t), f the `founded_year`, u the `ruined_year` or E + 1 when NULL;
2. `region`(s) = `region`(t), or the two regions share a `region_border` row with `walk_pairs` > 0;
3. o(s, t) = 5 × max(|dx|, |dy|) + 2 × min(|dx|, |dy|) ≤ 5 × `trail_max_cells`, dx and dy the offsets of their cells;
4. no row of kind 1 or 2 has {`from_settlement`, `to_settlement`} = {s, t}.

Candidates are taken in ascending (o, s, t). A candidate is traced when s and t each have fewer than `trails_max` traced trails; when the trace finds a path the trail is stored and both counts rise; when it fails the pair is dropped with no row (counted in the report).

### 8.2 Trace

Source s's cell, target t's cell. Tier 1 of 6.3 only, with no works cells, the end cells of s and t, and P = (`region`(s)) or (`region`(s), `region`(t)); in addition every cell must lie within Chebyshev distance `trail_margin` of the box spanned by the two settlement cells. A trail never crosses a pass, a cut or steep ground, and has no tier 2, 3 or 0.

### 8.3 Years

`built_year` = max(f_s, f_t); `ended_year` = min(`ruined_year`(s), `ruined_year`(t)) over those not NULL, NULL when both stand at E; `ending_event` = the `ruin_event` of the settlement whose `ruined_year` is `ended_year` (the smaller id when both fell that year), 0 when open. `built_event` 0, `builder` 0, `partner` 0. A trail is drawn and counted only while both settlements stand (Paul's direction for this stage).

## 9. The network: order and shared ground

Rows are traced in this order and get their ids in the same order, starting at 1:

1. **Roads and sea routes**, one sequence in ascending building event id (142s and 147s interleaved).
2. **Trails**, in the order of 8.1.

A cell is **shared** for a trace when it holds a cell of an earlier row of the eligible kinds: kinds 1 and 2 for a road or pass road; kind 4 for a sea route; kinds 1, 2 and 3 for a trail. Rows of trace 0 hold no cells. The discount (`shared_permille`) makes a later road follow an earlier one where their ways run together and leave it where they part, so the roads form one network with junctions; a trail runs along a road where one passes and branches off to its town. The discount ignores years: a road built after another was abandoned still finds its old bed (the ground stays levelled, design 7). The extra length and the junctions are geometry only; nothing here is read by history.

## 10. Row values

| Column | Kind 1 road, 2 pass road | Kind 3 trail | Kind 4 sea route |
| --- | --- | --- | --- |
| `width` | 2 | 1 | 0 |
| `from_settlement`, `to_settlement` | the 142's `from`, `to` | s, t (s < t) | the 147's `from`, `to` (the harbours' towns) |
| `from_site`, `to_site` | 0, 0 | 0, 0 | the 147's two `site` participants, from first |
| `builder`, `partner` | the 142's `builder`, its `partner` or 0 | 0, 0 | the 147's `builder`, `partner` |
| `built_year`, `built_event` | the 142's year and id | 8.3, 0 | the 147's year and id |
| `ended_year`, `ending_event` | the `road` relation row's `until` and `until_event` (the 148), NULL and 0 while open | 8.3 | the `sea_route` row's `until`, `until_event` |
| `trace` | 0 to 3 (6.3) | 1 | 1, or 0 on a failed search |
| `cells`, `points` | the traced chain (13.2) | | |

A row is **in force** in year Y when `built_year` ≤ Y and (`ended_year` is NULL or Y < `ended_year`), as P6-02's `roads_at`. A row of kind 1 or 2 with `ended_year` ≤ Y is an **old road** in year Y.

Width classes: 0 none (water), 1 trail, 2 road; 3 is reserved. They tell the 3D track how wide to level (19).

# Part 2. Data

## 11. Tuning `derive.routes` (fixed id `routes` of the new kind `derive`; `game/data/derive/routes.toml`)

All fields required, in this order. Values are interim and may move in calibration (22.3).

| Field | Type | Value | Meaning |
| --- | --- | --- | --- |
| `grade_ref_permille` | int(10, 1000) | 100 | the grade at which a step costs twice a flat one |
| `grade_cap_permille` | int(100, 5000) | 2000 | grades above this cost as this |
| `grade_max_permille` | int(10, 2000) | 280 | the largest grade of a sound step (28%) |
| `shore_permille` | int(0, 10000) | 1500 | surcharge on a beach cell |
| `ford_cost` | int(0, 1000000) | 4000 | surcharge on a ford cell |
| `bridge_cost` | int(0, 1000000) | 12000 | surcharge on a bridge cell |
| `wander_cells` | int(2, 64) | 8 | lattice spacing of the wander field |
| `wander_permille` | int(0, 1000) | 300 | its largest surcharge |
| `shared_permille` | int(100, 1000) | 650 | factor on a shared cell |
| `steep_factor` | int(1, 100) | 8 | factor on a steep step (tiers 2, 3) |
| `cut_radius` | int(0, 32) | 6 | cells round a cut's low point |
| `end_radius` | int(0, 8) | 2 | cells round a town that any step may enter |
| `tier3_margin` | int(0, 1024) | 64 | growth of the tier-3 box |
| `sea_shore_permille` | int(0, 10000) | 500 | surcharge on a coast cell at sea |
| `trail_max_cells` | int(1, 4096) | 160 | the largest trail distance (o div 5; 2.56 km) |
| `trails_max` | int(0, 8) | 3 | trails per settlement |
| `trail_margin` | int(0, 1024) | 32 | growth of a trail's box |
| `max_settled` | int(1024, 67108864) | 4194304 | cells one search may settle |

Bounds give the loader's form `'derive.routes.<field>' is <v>; expected an integer from <lo> to <hi>`. Check `routes_costs`: `ford_cost <a> is above bridge_cost <b>`. Range of w. At the extremes of the bounds base ≤ 7 × (1000 + 5000² × 1000 div 10²) < 1.8 × 10^9 and F ≤ 12000, so base × F < 2.2 × 10^13 and w < 2.2 × 10^12 (< 2^42); a path of at most 2^26 cells then stays below 2^68 only in theory, so path costs are summed with `checked_add` and an overflow is a FatalError (`routes: path cost overflow`). With the shipped values w ≤ 7 × 401000 × 2800 div 1000 + 12000 = 7,871,600, times 8 when steep: below 2^26, and a path of 2^22 cells below 2^48. Every product of two variable terms uses `checked_mul`.

The fixture roots `geo`, `geo-small`, `roads-small`, `roads-sea` and `zero` gain `derive/routes.toml` equal to the shipped file.

## 12. Streams

| # | Stream | draw(key, w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 162 | `derive.routes.wander` | (0, X, Y, 0), X and Y lattice coordinates | 4.1 |

Appended to `core/streams.hpp` after the 161st (overview 5.1). No other draw: trail pairs, tiers and ties are decided by integers alone.

# Part 3. Schema, reader and checks

## 13. Schema 22

### 13.1 DDL (hard rule 7)

```sql
CREATE TABLE road (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, width INTEGER NOT NULL,
  from_settlement INTEGER NOT NULL, to_settlement INTEGER NOT NULL,
  from_site INTEGER NOT NULL, to_site INTEGER NOT NULL,
  builder INTEGER NOT NULL, partner INTEGER NOT NULL,
  built_year INTEGER NOT NULL, built_event INTEGER NOT NULL,
  ended_year INTEGER, ending_event INTEGER NOT NULL,
  trace INTEGER NOT NULL, cells INTEGER NOT NULL, points BLOB NOT NULL) STRICT
```

(one line in the code, as every other DDL). Rows are inserted in ascending `id`. The table is created in every world, empty unless `routes` ran; the empty world grows from 55 to 56 pages. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` become **22**; readers refuse 21 (`world schema version 21, this build reads 22`). `docs/specs/schema.md`: a section 5 row "21 -> 22 with generator 0.45.0 (P6-03): table road (roads, pass roads, trails and sea routes as cell chains); the empty world is 56 pages; readers refuse 21. Proposals 'Schema 22: the road network (P6-03)'", the table's text and its columns. Codes: `kind` 1 road, 2 pass road, 3 trail, 4 sea route; `width` 0 to 2; `trace` 0 to 3.

### 13.2 `points`

A chain code, little-endian where it matters, exactly these bytes:

1. n = the number of cells, as an unsigned LEB128 varint (7 bits per byte, low group first, the high bit set on every byte but the last, minimal: no final byte 0x00 after a continuation unless n = 0, which is the single byte 0x00).
2. When n > 0: x_0 and y_0 of the first cell, each an unsigned minimal LEB128 varint.
3. When n > 1: n − 1 D8 codes (P1-00 2.3), the step from each cell to the next, packed two per byte, the first code of each pair in the low nibble; when n − 1 is odd the last byte's high nibble is 0.

`cells` = n. Example: cells (10, 5), (11, 5), (12, 6), (12, 7) give codes 0, 1, 2 and the blob `04 0A 05 10 02`. A road of 200 cells takes 104 to 106 bytes. An empty chain (trace 0) is `00`.

### 13.3 Library functions (`worldgen/include/worldgen/derive/routes.hpp`, pure, used by the stage and the tests)

```cpp
std::vector<std::uint8_t> encode_points(std::span<const std::int32_t> cells, std::int32_t n_map);
db::Result<std::vector<std::int32_t>> decode_points(std::span<const std::uint8_t> blob, std::int32_t n_map);
std::int64_t wander_at(std::uint64_t key, std::int32_t x, std::int32_t y, const RoutesTuning&);
std::int64_t step_cost(const CostGrid&, std::int32_t u, std::int32_t v, bool shared, bool steep, const RoutesTuning&);
TraceResult trace_land(const CostGrid&, const LandRule&, std::int32_t from, std::int32_t to, const SharedCells&, const RoutesTuning&);
TraceResult trace_sea(const CostGrid&, std::int32_t from, std::int32_t to, const SharedCells&, const RoutesTuning&);
std::vector<TrailPair> trail_candidates(const RouteInputs&, const RoutesTuning&);   // 8.1 order
```

`decode_points` refuses a non-minimal varint, a first cell or a step outside the map, a non-zero padding nibble and trailing bytes. `TraceResult{int tier; std::vector<std::int32_t> cells; std::int64_t cost;}`. The names of the helper types are the engineer's; their content is 4 to 8.

## 14. `RoadIndex` (`worldgen/include/worldgen/inspect/route_index.hpp`, `src/inspect/route_index.cpp`)

```cpp
struct RoadRow {
    std::int64_t id; int kind; int width;
    std::int64_t from_settlement, to_settlement, from_site, to_site, builder, partner;
    std::int64_t built_year, built_event; std::optional<std::int64_t> ended_year; std::int64_t ending_event;
    int trace; std::vector<std::int32_t> cells;               // decoded, cell indices
};
enum class Crossing : std::uint8_t { none = 0, ford = 1, bridge = 2 };
class RoadIndex {
public:
    static db::Result<RoadIndex> load(const db::WorldReader& world, const history::LoadedHistory* history);
    const std::vector<RoadRow>& rows() const;                      // by id
    const RoadRow* row(std::int64_t id) const;                     // nullptr if absent
    std::vector<std::int64_t> in_force(std::int64_t year) const;   // 10, ascending id
    std::vector<std::int64_t> old_roads(std::int64_t year) const;  // kinds 1, 2 with ended_year <= year
    std::vector<std::int64_t> at_cell(std::int32_t cell) const;    // every row through the cell, ever, ascending id
    std::vector<std::int64_t> of_settlement(std::int64_t s) const; // rows with s as an end, ascending id
    int width_at(std::int32_t cell) const;                         // largest width of any row ever through it; 0 if none
    Crossing crossing(std::int32_t cell) const;                    // for a cell of a kind 1 to 3 row: water 1 and river class
};
```

`load` reads the table, the layers `water`, `river` and `region` and, through `history`, the events of 15; it runs `road_table_problem` (15) and returns its first error. `history` may be null only when the table is empty. `in_force(Y)` restricted to kinds 1, 2 and 4 and mapped to `built_event` equals `Timeline::roads_at(Y)` mapped to `opened` (invariant 10). The per-cell index is built at load (a vector of row lists by cell, or a sorted vector of (cell, id) pairs); no unordered container.

**One reader.** `road` is a derived table with one library reader. The history readers (`HistoryView::load`, the digest reader) do not read it. Every consumer (world report, `render`, the viewer, the 3D track) loads it through `RoadIndex::load`, so every consumer gives the same first error (reading N-R4).

## 15. Reader checks (`road_table_problem` in `worldgen/src/derive/route_checks.cpp`)

Rows in id order, checks in this order per row, the first failure returned with the prefix `road: ` and the message below.

| # | Check | Message |
| --- | --- | --- |
| W1 | ids 1, 2, … with no gap; `kind` 1 to 4; `width` the kind's (10); `trace` 0 to 3, 1 for a trail, 0 or 1 for a sea route | `row r<id> has a bad code` |
| W2 | `points` decodes (13.2) with n = `cells`; `cells` = 0 exactly when `trace` = 0; no cell twice | `row r<id> has bad points` |
| W3 | kinds 1, 2: `built_event` is a 142 of year `built_year` whose `from`, `to`, `builder` and `partner` (0 when absent) are the row's; kind 2 exactly when its `motive` is 4; `ended_year` and `ending_event` are its `road` relation row's `until` and `until_event` (NULL and 0 when open); sites 0 | `row r<id> does not fit e<event>` |
| W4 | kind 4: `built_event` is a 147 with the row's `from`, `to`, `builder`, `partner` and its two `site` participants as `from_site`, `to_site`; years and ending as its `sea_route` row | `row r<id> does not fit e<event>` |
| W5 | kind 3: `built_event`, `builder`, `partner`, sites 0; s < t; years and ending as 8.3 | `trail r<id> does not fit its settlements` |
| W6 | order: every row of kinds 1, 2, 4 before every trail, those in ascending `built_event`; every 142 and every 147 of the history has exactly one row | `rows out of order at r<id>` |
| W7 | geometry: the first cell is the from town's cell (kind 4: the from harbour's quay) and the last the to town's (quay); kinds 1 to 3: every cell land; kind 4: every cell but the first and the last ocean; the corner rule on every diagonal step | `row r<id> leaves its ground at cell <x>,<y>` |
| W8 | kinds 1, 2 with `trace` 1 or 2: the regions of its cells, mapped through the 142's path P, start at P_0, end at P_m, never fall outside P and rise by 0 or 1 at each step; kind 3: the cells lie in the one or two regions of its settlements, in that order | `row r<id> strays from its regions` |

What the reader cannot check (optimality, tuning bounds, the trail caps) is invariant 7's, run by the reference and the property tests.

# Part 4. Report and drawing

## 16. World report v4 (`report`)

Header `# worldgen report v4`. Every v3 line is unchanged. A new section **`[routes]`** is appended after the last v3 section, printed when the world's `meta.stages` holds `routes` (else absent). Integers only; pQ of a list x of n values sorted ascending is x[(n − 1) × Q div 100], 0 when n = 0.

```
[routes]
roads = <rows of kinds 1, 2>
roads_by_trace = <t0>/<t1>/<t2>/<t3>
pass_roads = <rows of kind 2>
trails = <rows of kind 3>
trails_untraced = <pairs of 8.1 whose trace failed>
sea_routes = <rows of kind 4>
road_cells = <distinct cells of kinds 1, 2>
road_cells_shared_permille = <cells of road_cells on two or more rows of kinds 1, 2, x 1000 div road_cells>
road_detour_p50_permille = <p50 of detour over rows of kinds 1, 2 with cells >= 2>
road_detour_p90_permille = <p90 of the same>
road_beach_permille = <beach cells of road_cells x 1000 div road_cells>
fords = <distinct ford cells of kinds 1 to 3>
bridges = <distinct bridge cells of kinds 1 to 3>
trail_cells = <distinct cells of kind 3>
settlements_unjoined = <settlements that ever stood and are an end of no row of kinds 1 to 3>
trails_per_settlement_p50 = <p50 over settlements that ever stood of the trails with it as an end>
open_at_end = <roads>/<trails>/<sea_routes>
points_bytes = <sum of length(points)>
```

detour = len × 1000 div o, len the sum over the row's steps of 5 (orthogonal) or 7 (diagonal) and o of 8.1 item 3 between its first and last cells (o > 0 for every road). Keys with a zero denominator print 0. The report text is part of the cross-platform contract (`world-hashes.sh` compares it).

## 17. Drawing (library; `worldgen/inspect/markers.hpp`, `src/inspect/routes_draw.cpp`)

### 17.1 What is removed

P6-02's straight links: `draw_road_links`, `RoadLinkMarker`, `YearMarkers::roads`, `MARKER_ROAD` and `MARKER_SEA_ROUTE`, their use in the CLI and the viewer, and their reference code (`p4_markers_reference.py --version 0.44.0` keeps its 0.44.0 branch for the older golden lines only). Nothing in `gdext/src/terrain/` uses them (checked at r1).

### 17.2 The function

```cpp
struct MarkerOptions { ...; bool roads = true; bool trails = true; bool sea_routes = true; bool old_roads = true; };
void draw_routes(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                 const RoadIndex& index, std::span<const std::uint8_t> water, std::int64_t year,
                 const MarkerOptions& options);
```

`roads` keeps its P6-02 name and now means the drawn roads; `trails`, `sea_routes` and `old_roads` are new (`old_roads` default per Q-P6-03-3). Like `draw_markers` it draws in cells: cell (x, y) covers output pixels [x k, (x + 1) k) × [y k, (y + 1) k) at scale k, so a scale-k image equals the scale-1 image scaled. It checks the scale and the buffer and `water` sizes before drawing (FatalError as P4-04 4). The CLI's `render --markers` and the viewer call `draw_routes` before `draw_markers`, so every glyph lies above every route.

### 17.3 Colours

| Name | RGB | Use |
| --- | --- | --- |
| `ROUTE_ROAD_CORE` | (240, 204, 128) | road and pass road cells |
| `ROUTE_ROAD_EDGE` | (96, 58, 26) | the casing |
| `ROUTE_TRAIL` | (122, 84, 46) | trail dots |
| `ROUTE_SEA` | (238, 242, 246) | sea route dashes |
| `ROUTE_OLD_ROAD` | (168, 152, 128) | old road cells |

A warm light core in a dark brown case, away from the rivers' blue and the borders' black (Paul's review of P6-02; Q-P6-03-1).

### 17.4 Pixel rules (in this order; a later pass overwrites an earlier one)

Positions p count a row's cells from 0 at its first cell.

1. **Old roads** (`old_roads`): every cell of every row of `old_roads(year)`, in `ROUTE_OLD_ROAD`.
2. **Sea routes** (`sea_routes`): for each row of kind 4 in force, the cells at positions p with p mod 6 < 4, in `ROUTE_SEA` (dashes of four cells, gaps of two).
3. **Trails** (`trails`): for each row of kind 3 in force, the cells at even positions p, in `ROUTE_TRAIL` (dotted).
4. **Casing** (`roads`): C = the union of the cells of the rows of kinds 1 and 2 in force. Every cell not in C that has a cell of C among its 8 neighbours and has `water` 0, in `ROUTE_ROAD_EDGE`.
5. **Core** (`roads`): every cell of C, in `ROUTE_ROAD_CORE`.

So at scale 1 a road is a line three pixels wide (case, core, case), a trail a one-pixel dotted line, a sea route a one-pixel dashed line. The casing never covers a river, lake or ocean cell, so a river stays visible beside a road and a bridge shows as the core across the blue. With every box off nothing is drawn.

## 18. The 2D viewer (viewer engineer)

- **Map.** `LayerMapView` draws the route overlay into its cell image with `draw_routes` at scale 1 (after the image and the mask, before the glyphs), so it scales with the zoom like the map and its tiles update with the year like the territory; the P6-02 screen-space links are removed.
- **Markers group.** The `Roads` box (P6-02) now governs drawn roads; new boxes `Trails`, `Sea routes` and `Old roads` after it, with the defaults of 17.2.
- **Key list.** Rows `road` (a cased line icon), `trail` (dotted), `sea route` (dashed) and `old road`, built by `get_marker_glyph`; the P6-02 rows `road` and `sea route` are replaced.
- **Hover.** At a cell, the first of: a road core cell or casing cell (the in-force road of smallest id with a core cell at or 8-next to the cell); a trail cell drawn; a sea route cell drawn; an old road cell. Texts (realm and settlement names as the existing hover):
  - road: `road from <A> to <B>, built by <realm>[ with <realm>] in <year>`; a pass road adds ` over the pass`;
  - trail: `trail between <A> and <B>, since <year>`;
  - sea route: `sea route from <A> to <B>, opened by <realm> with <realm> in <year>`;
  - old road: `old road from <A> to <B>, built by <realm> in <year>, abandoned in <year>`;
  - when more rows of that class meet at the cell: ` (and <n> more)`.
  The P6-02 hover form "within one cell of a link" is removed. A settlement's `, roads: <n>` is unchanged.
- **Headless checks.** R0 (amended, `--expect-roads`): at E the map's overlay equals `render --markers`; with `Roads` off no `ROUTE_ROAD_CORE` or `ROUTE_ROAD_EDGE` pixel remains; the hover at a core cell of the first open road names its towns and builder. **R3** (`--expect-trail`): a trail's dotted cells at a year both towns stand, gone in the year one falls. **R4** (`--expect-sea-route`): a sea route's dashes. **R5** (`--expect-old-road`): an abandoned road drawn as old after its 148 and as a road before. **M26**: every `markers-<Y>.png` comparison (M6 and the others) covers the routes through the same two calls. `scan_check_worlds.sh` gains the witnesses `trail`, `sea_route_drawn`, `old_road`, `bridge` and `tier2`. The check worlds stay three at 512 where the scan finds them (90, 128, 55 at 0.44.0, re-scanned at 0.45.0); a fourth only if no three seeds of 0 to 299 hold every witness, within the 300 s timeout.

## 19. The 3D track (told, not specified)

- **Read** `RoadIndex` (no second reading of the rules in `gdext/`). Each row's `cells` is a centre line of 16 m cells; the runtime may smooth it (a spline through cell centres) as it smooths rivers (design 7).
- **Level** the ground under every row of kinds 1 to 3 that ever existed, regardless of the shown year, so the ground does not change with the year (design 7; overview item 37). `width_at(cell)` gives the class: interim 2 m for a trail (1) and 4 m for a road (2), the track's to tune. Sea routes are not ground.
- **Crossings**: `crossing(cell)` names fords and bridges where a road meets a river; a bridge is where the runtime may place a span.
- **Old roads** stay levelled and may be drawn overgrown (design 7 "the roads that once served them"; P6-05 may add a land mark).
- `gdext-terrain-check` stays green on seed 43; the track adopts roads in its own V3D stage after V3D-13.

# Part 5. Targets and tests

## 20. For later stages and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6-04 sites | ruins and battlefields beside roads; a road through a battle region | `RoadIndex::at_cell`, `of_settlement` |
| P6-05 land marks | "the roads that once served" a sacked or abandoned place: the old roads ending at it | rows with `ended_year` and the place as an end |
| P6-08 plans | a gate where a road or trail meets the footprint; main streets from the entering roads | `of_settlement`, the first and last cells |
| Runtime | the built ways through steep ground (tier-1 roads over a pass or cut), road surfaces and bridges, caravans on in-force roads, ships on sea routes | every column |

Each is a query on rows; nothing needs a replay.

## 21. Invariants (every seed; property tests and the reference)

1. **Coverage**: every 142 has one row of kind 1 or 2 (2 exactly for motive 4), every 147 one row of kind 4; no other rows of those kinds.
2. **Chains**: every row with cells is 8-connected and simple, starts at its from cell and ends at its to cell (W7).
3. **Ground**: no cell of kinds 1 to 3 has `water` 2 or 3; every interior cell of kind 4 has `water` 3; the corner rule holds on every step.
4. **Regions and soundness**: a tier-1 road crosses its recorded borders once each, in order (W8), and every step of it is sound; a tier-2 road keeps W8; a tier-3 road lies in its box; a trail is tier 1.
5. **Tiers**: a row's tier is the first that finds a path (each lower tier fails on the same shared cells).
6. **Trails**: the pairs are exactly 8.1's in order; no settlement is an end of more than `trails_max` trails; no trail duplicates a road's two ends.
7. **Optimality** (replayed by the reference): each chain is the result of 5 under its tier's rule, with the shared cells of the rows before it.
8. **Years**: 10 and 8.3; `in_force(Y)` changes only in years of a 142, 147, 148, a founding or a ruin.
9. **History identity** (overview 5.2): every history table, every layer and every table but `road` and `meta` equal 0.44.0's on the same seed and parameters (the identity golden of 25).
10. **Timeline**: for every Y, `in_force(Y)` of kinds 1, 2 and 4 by `built_event` equals `Timeline::roads_at(Y)` by `opened`.
11. **Determinism**: two runs give identical bytes; the result does not depend on the thread count of the earlier stages.

## 22. Targets and calibration

### 22.1 Targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199; also 2048 seeds 0 to 9)

| # | Target | Bound |
| --- | --- | --- |
| RN1 | every 142 and 147 traced (`trace` > 0) | all rows of 200 worlds; a tier-0 row is reported with its seed |
| RN2 | road tiers | tier 1 at least 85% of road rows pooled; tier 3 at most 2% |
| RN3 | no road or trail cell on a lake or the ocean | hard (invariant 3) |
| RN4 | road detour (16) | per-world `road_detour_p50_permille` median 1080 to 1500; pooled p90 at most 2500 |
| RN5 | shared ground | `road_cells_shared_permille` median 50 to 400 over worlds with at least 2 roads |
| RN6 | coast | `road_beach_permille` median at most 50 |
| RN7 | trails | `trails_per_settlement_p50` median 1 to 3; `settlements_unjoined` at most 15% of the settlements that ever stood, median |
| RN8 | size | the `road` table (pages × page size) at most 2% of the world file at 1024, median; `points_bytes` reported |
| RN9 | time | `generate` seed 0 at 1024, release, three runs: at most 0.44.0's processor time + 3 s; at 2048 + 12 s (overview 7.1) |
| RN10 | bridges | a bridge in at least 80% of the worlds with a road; fords and bridges per road reported |

### 22.2 Reported only

Tier counts by motive; rows whose tier-1 trace failed and why (no walkable link, pass axis outside the regions, cut corridor not joined); old road cells at E; trails per region.

### 22.3 Calibration (data only; a separate Sonnet agent; at most 6 sweeps on seeds 0 to 49, then A and B once; a miss is reported, not looped on)

May move: `shared_permille`, `wander_permille`, `wander_cells`, `shore_permille`, `steep_factor`, `cut_radius`, `end_radius`, `trail_max_cells`, `trails_max`, `ford_cost`, `bridge_cost`. Order: RN2 by `cut_radius` and `end_radius`; RN4 by `wander_*`; RN5 by `shared_permille`; RN6 by `shore_permille`; RN7 by the trail fields. Every move changes only the `road` table, so the hard bounds of history cannot move.

## 23. Determinism notes (for the auditor)

- Integer arithmetic only; `height_mm` on i16 inputs (P1-07 A2 does not arise); grades by floor division; every product of two variable terms through `checked_mul`, path sums through `checked_add` (11).
- One keyed stream (162), keyed by lattice coordinates; no sequential generator; the wander cache is a vector by lattice index.
- The search's order is the total order (d, cell index) and its update rule is the lexicographic (cost, predecessor) minimum (5), so the chain is fixed by the costs; neighbours in the 8-neighbour order; bounded by `max_settled` and the tier's cells.
- Traces run in the fixed order of 9 on one thread; shared cells are a vector of flags by cell, set after each row.
- Trail candidates are a vector sorted by (o, s, t); region adjacency read from `region_border` rows sorted by (a, b).
- The points codec is exact bytes (13.2); rows written in id order; no REAL column.
- The drawing reads integers from rows and layers; colours are constants; the hover's choice is by smallest id.
- No unordered container, no pointer value, no clock, no thread count in any output.

## 24. Tests required

### 24.1 Shards (new entries only; each planned under 300 s on `linux-gcc-debug`)

| Entry | Files |
| --- | --- |
| `worldgen-tests-routes` | `derive_routes_p603_test.cpp`: data and its check (11), points codec (13.2), the reader W1 to W8 on corrupt copies (exact messages), report v4 on fixture worlds, `draw_routes` |
| `worldgen-tests-routes-unit` | `derive_routes_p603_unit_test.cpp`: cost, wander and search on hand-made grids (24.2 items 2 to 7) |
| `worldgen-tests-routes-golden` | `derive_routes_p603_golden_test.cpp`: the golden file |
| `worldgen-tests-routes-property-a`, `-b` | `derive_routes_p603_property_test.cpp`: `roads-small` seeds 0 to 9 at 512; shipped seeds 0 to 9 at 512 |
| `worldgen-tests-slow-routes` | slow suite `routes-slow`: shipped seeds 0 to 19 at 1024, `roads-sea` seed 8, span 12000 seed 0 at 512, 2048 seed 0 |
| `worldgen-cli-tests-routes` | `cli_routes_test.cpp`: `generate --until history` and `--until routes`, `report` v4, `render --markers` with routes |

Adapter `worldgen/tests/derive/p6_03_api.hpp`; checks `p6_03_checks.hpp` (the C++ port of the reference's invariants). Older tests that count tables, pages, streams or `meta.stages`, or that read the world report header, admit the additions.

### 24.2 Required tests

1. **Data**: every field's bounds and absence; `routes_costs`; the kind `derive` required.
2. **Cost**: 4.2's worked examples; each term alone (grade at 0, 100, 280, the cap; beach; ford and bridge at class 2 and 3; shared; steep); the bound of w.
3. **Wander**: 4.1's example; lattice edges; s = 2 and 64; `wander_permille` 0 gives 0 everywhere.
4. **Search**: two paths of equal cost (the smaller predecessor wins); the 8-neighbour offer order; `max_settled` failure; the corner rule for land (two river corners, a river and a dry corner) and for sea (two land corners).
5. **Roads**: tier 1 over a walk border, a pass (works on the axis only in the two regions), a cut (the corridor); tier 2 when the only link is steep; tier 3 when the regions hold no land route; tier 0 on a lake-split landmass; the idx rule (no skip, no step back); end cells.
6. **Trails**: each candidate test of 8.1; the order and the cap; a failed trace does not count; years and ending of 8.3 (both standing, one ruined, both ruined the same year).
7. **Network**: a second road follows the first where shared and leaves it; the order of 142 and 147 rows by event id; a trail along a road.
8. **Sea**: two harbours on opposite coasts; one quay shared; a route that must round a headland (4-connected ocean).
9. **Reader**: W1 to W8 each by a corrupted copy, first error and message; schema 21 refused; `RoadIndex` queries at row edges (`in_force` at `built_year`, at `ended_year`, open rows), `width_at`, `crossing`.
10. **Report v4**: `[routes]` on a fixture world (every key), its absence under `--until history`.
11. **Drawing**: each pass of 17.4 on a 32 × 24 canvas; casing not on water; dots and dashes by position; scale 3 equals scale 1 scaled; every box off draws nothing; the FatalErrors.
12. **Property** (24.1's seeds): invariants 1 to 11; the history identity against `--until history` of the same build.

### 24.3 Reference

An independent `worldgen/tests/reference/p6_03_routes_reference.py` that reads a generated world file (layers through the P0-02 codec, tables through SQLite) and recomputes the `road` table from 2 to 10 with its own Dijkstra (a heap on (d, cell index) and the rule of 5), its own wander (through the reference keyed draw of `p3_names_reference.py`) and its own codec. Commands: `golden`, `vectors`, `check-world [--tuning shipped|small]` (compares every row and the `[routes]` report section; 0 differences on shipped seeds 10 to 29 at 1024 and 0 to 9 at 512 before the merge), `selfcheck`. `p4_markers_reference.py --version 0.45.0` draws 17.4 and drops the links; `p3_data_reference.py` learns the kind `derive` and stream 162.

### 24.4 Fixtures

- `roads-small` and `roads-sea` (P6-02) at 512 with `derive/routes.toml`: roads of every motive, passes, cuts, sea routes.
- A hand-made 48 × 32 grid set in the unit tests (24.2 items 4, 5, 8), including a lake-split region and a headland.
- A tier-2 and a tier-3 witness among the shipped or fixture seeds, named by the test writer (or reported missing).

## 25. Golden values and CI

- **Golden file** `worldgen/tests/golden/p6-03-routes.txt` from the reference: cost and wander vectors, codec vectors, search vectors on hand grids (ties, corners, bounds), trail candidate vectors, and the world cases `roads-small` seeds 0 to 4 and `roads-sea` seed 8 at 512 and shipped seeds 0 and 1 at 1024: the sha256 of the `road` rows in id order and the `[routes]` lines.
- **Identity golden** `worldgen/tests/golden/p6-03-identity.txt` (overview 5.2): the hashes of every history table and every layer at 0.44.0 for shipped seeds 0 and 1 at 1024 and `roads-sea` seed 8, recorded from 0.44.0 before the change; they must not move.
- Every world file and report golden is re-recorded once, after the cross-preset comparison, by its reference (generator 0.45.0, schema 22, world report v4); files that carry only the version as L-M1. Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, the geography lines of `p1-07-identity.txt`, `p6-02-roads.txt`'s history lines. `p4-04-markers.txt` and every case's `markers.txt` move (routes drawn, links gone).
- **Hash case**: no new case. `p6-sea-1024` (seed 63) is reused; validation reports whether it holds a tier-1 road over a pass or cut, a shared cell, a bridge, a trail, a sea route and an old road at E, and names any missing witness. `world-hashes.sh` stays at twenty cases; the `road` table enters every case's detail lines and the world report automatically.

## 26. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the stage, the tuning kind, stream 162, schema 22, codec, `RoadIndex`, reader checks, report v4 | generator engineer | 2 to 16 |
| B | `draw_routes`, the removal of the links, the CLI | generator engineer | 17 |
| C | tests, reference, fixtures, golden files | test writer | 21, 24, 25 |
| D | the map overlay, boxes, key list, hover, checks R0, R3 to R5, M26, scan witnesses | viewer engineer | 18 |
| E | audit | determinism auditor | 23 |
| F | calibration | Sonnet agent | 22.3 |
| G | validation: presets, sweeps A, B and 2048, targets, time, size, hash case witnesses | validation specialist | 21, 22, 25 |
| H | world critic: the marker images at three years of eight default worlds (seeds 0 to 3, 100 to 103) at scale 1 and crops at scale 4, judged for "can I tell a road from a river", roads round hills and lakes, coast roads behind the beach, trails and sea routes | world critic | 17, 18 |

# Part 6. Carried items, readings, proposals, questions

## 27. Carried items

| Source | Item | Here |
| --- | --- | --- |
| Overview 4 item 37 | Ground levelled under roads and paths | 19: `RoadIndex::width_at`, every row ever |
| P6-02 27 item 1, critic F3 | Straight road links cross bays and are faint | closed: traced chains, cased lines (6, 17) |
| P6-02 viewer notes item 3, critic F8 | Harbours hidden under their towns | not taken (glyphs are P6-02's; a viewer follow-up) |
| P6-02 27 item 5 (audit A4) | `towns_of` cost in history | not taken: history is frozen (overview 5.2) |
| P1-07 audit A2 | `height_mm` range | does not arise: inputs are i16 (23) |

## 28. Readings (for the lead's proposals entry "P6-03 road network")

- **N-R1** A road keeps to the regions history recorded, in their order (tiers 1 and 2), and leaves them only when they hold no land route (tier 3). History said which regions the road passed; a drawn road through other land would contradict the chronicle (Q-P6-03-4).
- **N-R2** "Walkable land only" reads as `walk_area` > 0 with a per-step grade of at most 28% (P1-05's limit in true terms), except over the recorded pass (its `pass.path` cells), the recorded cut (a corridor round the border's lowest crossing) and the towns' own ground.
- **N-R3** "Cost rising with true slope" reads as the grade along each step from `height_mm`, squared: a road climbs a valley side along the contour rather than straight up, which is how roads are laid.
- **N-R4** `road` is a derived table with one reader, `RoadIndex`; the overview's "both readers, the same first error" is met because every consumer loads through it (14).
- **N-R5** Paul's "paths" are trails (kind 3), stored as rows of `road` as design 6 says ("Road and trail polylines").
- **N-R6** Sea routes are rows of `road` (kind 4) with their harbours in `from_site`, `to_site`; design 6 says "between settlements", and the harbours' towns are the row's settlements.
- **N-R7** Shared ground ignores years (9): a later road reuses an abandoned bed.
- **N-R8** Bridges and fords are classified, not stored: BRIDGE_CLASS 3 is a constant so a reader needs no tuning.
- **N-R9** The P6-02 link API is removed although overview 5.7 asks marker additions to be new functions: the links were drawing only, nothing outside the viewer and the CLI read them, and Paul asked for them gone.
- **N-R10** The 2D viewer draws routes in cells, scaled with the zoom, so its images equal the CLI's pixel for pixel (P4-04's rule for glyphs in the CLI).

## 29. Proposals entries owed (text for the lead to file)

1. **"Schema 22: the road network (P6-03)."** Design 6 lists `road` with `id`, `kind`, `points`. As built at schema 22 it also holds `width`, `from_settlement`, `to_settlement`, `from_site`, `to_site`, `builder`, `partner`, `built_year`, `built_event`, `ended_year`, `ending_event`, `trace` and `cells`; `points` is a chain code of D8 steps (13.2), not a list of coordinates. Kinds: road, pass road, trail, sea route. The empty world is 56 pages.
2. **"Roads in cells, smoothed at runtime."** Design 6 says coordinates are integer cells and design 7 says roads are carved "from their polylines". Reading: the stored polyline is a chain of 16 m cells; the runtime smooths it as it smooths rivers. A finer stored road geometry would need a plan-unit exception like P6-08's.
3. **"Ground under roads does not change with the year."** Design 7 levels ground "under roads and paths". Reading: every road and trail that ever existed is levelled, by its width class, whatever year is shown; old roads stay as overgrown beds.
4. **"Trails."** Design 6 names trails, design 7 "paths"; neither says who has one. Reading: neighbouring settlements that stood together and that no road joins get a trail (at most three each, within 2.56 km), drawn while both stand; trails are derived, never history.
5. **"The tuning kind `derive`."** The overview's interim `derive` kind in `game/data/derive/` is adopted with its first id, `routes`; it enters `content_hash`, so the shipped data's hash changes.
6. **"World report v4."** The first derived section, `[routes]`.

## 30. Questions for Paul (rows Q-P6-03-1 to 5 for `docs/questions-for-paul.md`)

**Q-P6-03-1. Road colour.** Roads are drawn as a warm light core (240, 204, 128) in a dark brown case (96, 58, 26), three pixels wide at scale 1, so they cannot be taken for rivers (blue) or borders (black). Alternatives: a red-brown core with a white case (the look of printed road maps), or a plain dark line with no case. **Recommendation:** the light core in a dark case. **Meanwhile:** as recommended.

**Q-P6-03-2. Show trails by default?** Trails are many (about one to three per town) and drawn as thin dotted lines; they show how villages connect but add clutter at small scales. **Recommendation:** shown by default, with a `Trails` box to hide them. **Meanwhile:** shown.

**Q-P6-03-3. Abandoned roads on the map.** A road given up in history could vanish from the map, or stay as a faint grey-brown "old road" without its case in the years after. Design 7 lists "the roads that once served" ruined places as marks on the land, and the ground under them stays levelled in 3D either way. **Recommendation:** old roads shown by default, faint, with an `Old roads` box. **Meanwhile:** shown.

**Q-P6-03-4. Keep a road inside the regions history recorded?** History records which regions a road passed through. Keeping the drawn road inside them sometimes gives a longer way than the best route across a neighbour's land; leaving them lets the map show the shortest sensible road, which may run through lands the chronicle does not mention. **Recommendation:** keep it inside the recorded regions, leaving them only when they hold no land route (rare). **Meanwhile:** as recommended.

**Q-P6-03-5. How winding?** Roads bend round hills and lakes by their cost; a gentle wander field adds bends on flat ground so they do not run ruler-straight. Target: a typical road about 1.1 to 1.5 times the straight distance between its towns. **Recommendation:** gentle (wander up to 30% of a step's cost, bends about every 130 m), tuned so the median road is 1.1 to 1.3 times the straight line. **Meanwhile:** as recommended; calibration tunes within that band.

## 31. Questions for the lead

1. One reader (`RoadIndex`) for the derived table in place of two (N-R4). Confirm.
2. The removal of P6-02's link API against overview 5.7 (N-R9). Confirm.
3. Sea routes and trails as rows of `road` (N-R5, N-R6) rather than tables of their own. Confirm.
4. No new hash case: `p6-sea-1024` holds the witnesses (25). Confirm, or ask validation for a case.
5. A light calibration (22.3) by a Sonnet agent, at most 6 sweeps. Confirm, or skip it and take the interim values.

## Revision notes

- r1 (2026-12-11): first text, from P6-00 r1, P6-02 r3, design 4, 6 and 7, P1-00, P1-01, P1-02, P1-05, P1-06, P1-07, P4-04, the P6-02 viewer notes and the world critic's F3, and Paul's directions of 2026-12-11.
