# P6-08e Organic mood and mark edges

Status: **r1, 2026-12-24, for approval.** Not built. Questions for Paul in 28 (six, none decided).

Assumed baseline (the stage is planned after P6-09a and P6-09b, which are not on `main` yet): generator **0.62.0**, schema **37**, the world report version P6-09b leaves (written v_b below; v19 on `main` today), history report as P6-09a leaves it. This stage is assumed to be generator **0.63.0**, schema **38** (three new columns, no new table), world report **v_b + 1**, history report unchanged, **no new stream, no draw, no new stage, no new data kind**. If the order of stages changes, only these numbers change. Written against `main` at 0.60.0, schema 35 (the tables, readers and file names below are those of 0.60.0).

It changes no history byte, no row count, no row id and no stored `radius`. What changes is which cells a point row of `land_mark` or `land_mood` covers, and through that the creature places and what is derived from them (11.4).

Read: proposals "Organic, terrain-bounded edges for land moods and land marks" (Paul, 2026-12-21); design 7 "Land marked by history", "Edges that follow the land"; P6-05 r2 (4.2, 8 to 11, 14, 31 F2); P6-06a r3 (3, 4, 15.1); P6-08a r4 (4, 5 to 7, 11.2, 13 to 15, 18, 19); P1-02 2 (layers `water`, `river`); P1-07 (`height_mm`); P6-08d r2 (form).

# Part 1. Rules

## 1. Purpose

A point row of `land_mark` or `land_mood` stores a centre, a radius and a strength, and every reader tests a disc. Paul, on the sample map of P6-08a: the corrupted lands are "so round"; "things like rivers/running water/hills/mountains make a nice boundary for this sort of thing". This stage replaces the disc by an **extent**: the cells reached by an integer spread from the centre whose step cost rises at rivers (by river class), lakes, the sea, climbs, steep ground and ridge crests. A blight then fills its valley or its bank of the river, and stops at the crest above it. The stored `radius` stays and becomes a **budget**: how far the row can reach on open flat ground.

### 1.1 Scope

| In P6-08e | Not here | Where |
| --- | --- | --- |
| the extent of every point row of `land_mark` and `land_mood` with `radius` at least `edge_min_radius`, and of a blight's core | which marks and moods exist, their centres, radii, years, strengths, ids | unchanged (P6-05, P6-06a, P6-08a) |
| one library function for the extent; every reader moved to it | whole-region rows (`radius` 0) | unchanged |
| a stored count of cells per row as a witness (3) | a stored per-cell shape | not stored (3) |
| the edge ring and the viewer's outline following the extent | the look of the edge on the ground in 3D | 3D track, its own stage (19) |
| | marks that change with time (a bridge built later, a river that moves) | none: the ground is fixed |

## 2. Terms and inputs

- N the map size; cell (x, y), index i = y × N + x; cells are 16 m. `div` is floor division of non-negative values. All arithmetic is in signed 64-bit integers.
- Layers read: `water` (0 dry land, 1 river, 2 lake, 3 ocean), `river` (class 1 to 15, 0 when not a river), `elevation`, `region`. **Never `walk_area`.**
- h(c) = `height_mm(elevation(c))` in true millimetres (P1-07).
- A **point row** has `radius` ≥ 1; a **region row** has `radius` 0. The **heart** of a point row is its (x, y).
- `disc_cells(r)` = the number of integer pairs (dx, dy) with dx² + dy² ≤ r² (not clipped by the map): 5, 13, 29, 49, 81 for r = 1 to 5; 317 for r = 10.
- The **old disc** of a point row: the cells inside the map with dx² + dy² ≤ radius² (P6-05 10, P6-08a 4.7).
- T the edge tuning: the fifteen `edge_*` fields of `derive.marks` (10).
- A row is **organic** when T.`edge_organic` = 1 and its `radius` ≥ T.`edge_min_radius`; otherwise it is a **disc row**.

## 3. How the extent is stored: not per cell; recomputed by one function, with a stored count

Two ways were weighed.

| | A. Stored per cell (a run-length blob per row, or a table of runs) | B. `radius` kept, extent recomputed by one shared function |
| --- | --- | --- |
| File size at 1024 | estimated 40 to 70 KB (about 800 point rows, 4 to 6 bytes per map row crossed; a blight of radius 80 alone is over 1 KB), about 200 KB at 2048 | 0 for the shape; under 8 KB for the count columns below |
| Reader cost | cheap to load, but the project's readers recompute what they check from meta, so `load` (or `verify`) runs the spread anyway | the spread at load: about 150,000 cell visits at 1024, estimated under 30 ms (24) |
| Agreement of readers | two copies of the truth (the blob and the rule) that can disagree; a blob format to specify, check and port | one copy: the function. No reader can hold a different shape, since no other shape exists |
| Cross-compiler proof | the blob is in `hash --detail` | not in the file by itself; needs a witness |
| Schema | new column or table, a blob format | none needed for the shape |

**Decision: B**, with two witnesses so that B loses nothing A had:

1. **A stored count per row.** `land_mark.cells`, `land_mood.cells` and `land_mood.core_cells` hold the number of cells of the extent (and of the core). They are in `hash --detail`, so a compiler or platform that floods differently moves a table hash, and the reader refuses a world whose counts do not equal its own recomputation (14). This is the DDL change of schema 38.
2. **A digest in the world report.** `[land_marks]` and `[moods]` gain an `extent_digest` line (16) over every cell of every extent, compared byte for byte across presets by `world-hashes.sh compare`.

Why B: the extent is a pure function of (x, y, radius, core), three geography layers and fifteen integers that are already meta keys; marks and moods that share a centre and radius (C1, C3 to C5, C8 to C10, C15 and N3 copy their mark's geometry) share one extent for free; the spread is cheap; and a stored shape would have to be recomputed by the reader checks in any case. The runtime and the 3D track link the `worldgen` library already (they read through the index classes), so "recomputed" costs them one call, not a port.

Consequence for readers: the free functions that test a disc from a row alone (`mark_covers`, `mood_covers`, `mood_core_covers`, `land_mood_covers`, `land_mood_core_covers`) are **deleted**, so no code can test a disc by accident; membership is asked of an index or of an `Extent` (12, 13).

## 4. Which rows

- Every point row of `land_mark` (sources M1 to M7, M9 to M11, M13 to M15) and of `land_mood` (every source but the region rows C2 and N1) has an extent.
- An organic row's extent is the spread of 6. A disc row's extent is its old disc (7). With shipped tuning, rows of radius 1 and 2 are disc rows (13 cells or fewer leave no room for a shape): the fae foci F1 to F3 among them.
- Region rows are untouched: they cover the cells of their region (and woodland only, for N1), have no extent, and store `cells` 0.
- The extent does not depend on the year, the kind, the mood or the strength of the row. Two rows with the same (x, y, radius) have the same extent.

## 5. Ground costs

All terms are in per mille of a plain step. Values of T are named without the `edge_` prefix here.

### 5.1 Barrier term W(c) of a cell

| `water`(c) | W(c) |
| --- | --- |
| 1 river | `river_base` + `river_class` × `river`(c) |
| 2 lake | `lake` |
| 3 ocean | `sea` |
| 0 dry land | `ridge` when c is a **ridge cell** (5.2), else 0 |

### 5.2 Ridge cell

A cell c with `water` 0 is a ridge cell when `ridge` > 0 and, for at least one of the four axes (west-east, north-south, the two diagonals), both neighbours p and q of c on that axis are inside the map, have `water` 0 or 1, and satisfy h(c) − h(p) ≥ `ridge_drop_mm` and h(c) − h(q) ≥ `ridge_drop_mm`. A crest of a hill or mountain is a line of such cells. The test reads the map, not the search disc of 6.

### 5.3 Slope term S(a, b) of a step from a to its 8-neighbour b

- 0 when `water`(a) or `water`(b) is 2 or 3 (open water has no slope).
- Otherwise Δ = h(b) − h(a); run = 16000 for an orthogonal step, 22627 for a diagonal one; g = |Δ| × 1000 div run (the grade in per mille).
- S = k × g div 1000 + (g ≥ `steep_grade` ? `steep` : 0), with k = `climb` when Δ > 0, else `descent`.

Climbing costs more than going down, so a spread fills the low ground it starts on before it takes the slopes around it.

### 5.4 Step cost

base = 1000 for an orthogonal step, 1414 for a diagonal one. For an orthogonal step Wstep = W(b). For a diagonal step with corner cells c1 = (a.x, b.y) and c2 = (b.x, a.y): **Wstep = max(W(b), min(W(c1), W(c2)))**, so a step cannot slip between two diagonally joined river or ridge cells without paying for the cheaper of them.

**cost(a → b) = base × (1000 + S(a, b) + Wstep) div 1000.** Always ≥ base. The heart's own cell costs nothing: a town astride a river marks both banks.

## 6. The spread (organic rows)

For a point row with heart (mx, my), radius r and (for C1) core k:

1. **Search disc.** D(r) = the cells (x, y) inside the map with (dx² + dy²) × 1,000,000 ≤ (r × `cap_permille`)², dx = x − mx, dy = y − my. Its reach in cells is `extent_reach(r)` = r × `cap_permille` div 1000.
2. **Distances.** dist(c) for c in D(r) = the least sum of step costs (5.4) over 8-connected paths from the heart that use only cells of D(r); dist(heart) = 0. A cell of D(r) no such path reaches is not in the extent (this cannot happen for a disc cut by the map; the rule is stated for completeness). **The distances are minima, so they do not depend on the order in which cells are visited or on how ties are broken**; any correct shortest-path method gives the same numbers.
3. **Budget.** B = r × `budget_permille` (in thousandths of a plain step).
4. **Floor.** F = `disc_cells(r)` × `floor_permille` div 1000. Let L be the distances of the reached cells of D(r) in ascending order. d_F = L[F] (the F-th smallest, 1-based) when 1 ≤ F ≤ |L|; the largest of L when F > |L|; 0 when F = 0. **B' = max(B, d_F).** The row is a **floor row** when d_F > B.
5. **Members.** M0 = the reached cells of D(r) with dist ≤ B'. All cells at an equal distance are in or out together, so no tie rule is needed.
6. **Pinholes.** M = M0 plus every cell of D(r) not in M0 whose four 4-neighbours are all in M0 (one pass, judged against M0 only). The **extent** is M; `cells` = |M|.
7. **Core** (k ≥ 1): the reached cells c of M0 with (dx² + dy²) × 1,000,000 ≤ (k × `cap_permille`)² and dist(c) ≤ max(k × `budget_permille`, d_Fk), where d_Fk is step 4's value for F_k = `disc_cells(k)` × `floor_permille` div 1000 over the reached cells inside that smaller disc. No pinhole pass. `core_cells` = their number. The core lies inside the extent and holds the heart.

Properties that follow from the rules (invariants in 20): the heart is a member; M0 is 8-connected (every cell before c on a least path has a smaller distance and lies in D(r)), and so is M; the extent lies within `extent_reach(r)` cells of the heart; on ground with no barrier and no slope the extent is exactly D(r), a disc of radius r × `cap_permille` / 1000, because the data check of 10 makes the budget cover the whole search disc there.

**What the radius means now.** It is a budget, not a shape: on flat open ground the row reaches `cap_permille` / 1000 of its radius in every direction (1.1 times with shipped values, 1.21 times the old area); every barrier and slope takes from that. The shipped values aim at a pooled median area equal to the old disc's (target EG2). No row is smaller than `floor_permille` of its old disc unless the map's edge cuts it.

## 7. The disc rule and the switch

- A disc row's extent is its old disc, `cells` = the number of its cells inside the map; a C1 row's core is the cells inside the map with dx² + dy² ≤ core².
- `edge_organic` is an optional field. **Absent, it is 0, and every row is a disc row**: every reader gives exactly the answers of the baseline. The other fourteen fields are optional too and default to the shipped values, which matter only when `edge_organic` is 1.
- Identity of the switch (hard, tested): with `edge_organic` 0 and the same seed and settings, every table equals the baseline's but `meta`, `land_mark` and `land_mood`, and those two differ only in the new columns (11.4).

## 8. What does not change

- History: every history table and both history reports (but `generator_version`).
- `land_mark`: the rows, their order and ids, and every column of the baseline (`radius` included). `land_mood`: likewise; no mood source reads an extent (P6-08a 4: C6's test is on a cell, the foci use a Chebyshev gap).
- Whole-region rows and their cover; the hatch rule of their drawing.
- The radius rules, `MARK_RADIUS_MAX` 128, the core's size `core` (a number of cells of budget, as `radius`).
- The rules of the creatures stage: only its inputs "does a mood cover this cell" and "is this cell in a blight core" give new answers. The friendly rules, the floors and the caps hold as written.
- Derived sites, dungeons, prizes, roads, plans, rock, sky, spellbooks.

## 9. Worked example

Flat dry ground, shipped tuning, heart (20, 20), radius 5: B = 5 × 1200 = 6000; D(5) holds the 97 cells with dx² + dy² ≤ 30. The costliest of them, (±5, ±2) and (±2, ±5), lie at 1000 × 5 + 414 × 2 = 5828 ≤ 6000, so the extent is all 97 cells (old disc: 81).

Add a river of class 2 on every cell with x = 23. W = 500 + 1500 × 2 = 3500; stepping east from (22, 20), at distance 2000, onto (23, 20) costs 1000 × 4500 div 1000 = 4500, so dist(23, 20) = 6500 > 6000. No river cell and no cell east of it is reached within the budget. The extent is the 76 cells of D(5) with dx ≤ 2 (97 less 9, 7 and 5 cells at dx = 3, 4, 5). F = 81 × 400 div 1000 = 32 ≤ 76, so the floor does not act. `cells` = 76, 938 per mille of the old disc, with a straight east edge along the river's west bank.

With a class 1 river instead (W = 2000, a step onto it 3000): (23, 18) to (23, 22) lie at 5000 to 5828 and (24, 20) at exactly 6000; they are members; (24, 21) at 6414 is not. `cells` = 82: the mark wets the brook and barely crosses it.

# Part 2. Data

## 10. Tuning: fifteen optional fields of `derive.marks` (`game/data/derive/marks.toml`)

Appended after `relic_radius`, in this order. Values marked † may be moved by the one calibration round (21), inside the range given.

| Field | Type | Shipped | Absent | Meaning |
| --- | --- | --- | --- | --- |
| `edge_organic` | int(0, 1) | 1 | **0** | 1: the spread of 6; 0: discs (7) |
| `edge_min_radius` | int(1, 128) | 3 | 3 | rows below it are disc rows |
| `edge_cap_permille` | int(1000, 2000) | 1100 † (1000 to 1250) | 1100 | the search disc, per mille of the radius |
| `edge_budget_permille` | int(1000, 4000) | 1200 † (follows the cap) | 1200 | the budget, per mille of the radius |
| `edge_floor_permille` | int(0, 1000) | 400 | 400 | least share of `disc_cells(radius)` |
| `edge_river_base` | int(0, 100000) | 500 † (0 to 3000) | 500 | 5.1 |
| `edge_river_class` | int(0, 100000) | 1500 † (500 to 4000) | 1500 | per river class; class 15 costs 23 plain steps |
| `edge_lake` | int(0, 100000) | 6000 † (2000 to 20000) | 6000 | per lake cell entered |
| `edge_sea` | int(0, 100000) | 12000 † (4000 to 40000) | 12000 | per ocean cell entered |
| `edge_climb` | int(0, 100000) | 6000 † (2000 to 12000) | 6000 | per unit of upward grade: a 10% climb costs 1.6 steps |
| `edge_descent` | int(0, 100000) | 1500 † (0 to 6000) | 1500 | per unit of downward grade |
| `edge_steep_grade` | int(1, 5000) | 450 | 450 | per mille; about 24 degrees |
| `edge_steep` | int(0, 100000) | 6000 † (2000 to 20000) | 6000 | added to a step at or above `edge_steep_grade` |
| `edge_ridge_drop_mm` | int(1, 100000) | 2000 † (1000 to 4000) | 2000 | 5.2 |
| `edge_ridge` | int(0, 100000) | 5000 † (0 to 20000) | 5000 | per ridge cell entered; 0 turns ridges off |

- Loader messages as P6-05 8. `MarksTuning{}` equals the shipped file (so its `edge_organic` is 1); the loader, not the struct, supplies 0 for an absent `edge_organic`.
- Data check `marks_edges`, appended to the messages of `marks_radii`: `edge_budget_permille <a> is below <b>`, with b = (`edge_cap_permille` × 1083 + 999) div 1000. (On flat ground the farthest cell of the search disc costs at most 1.0824 plain steps per cell of distance; the check makes the budget cover it. Shipped: 1200 against 1192.) The readers refuse meta that fails it as `meta_value_invalid`.
- The moods stage reads these fields through the marks tuning it already holds for its recomputation of the marks (P6-08a 3, L-4). `derive.moods` gains no field.
- Content hash: as P6-04a (L-P9), the hash includes the defaults of absent fields, with `edge_organic` hashed as 0 when absent. So every data root's content hash moves once with this stage, and a root that then adds `edge_organic = 1` moves again. The shipped root gains all fifteen fields. The test data roots under `worldgen/tests/data/` gain none and keep discs, except the new root of 23.4. (Point for the lead, 29 item 3.)

# Part 3. Schema, readers and checks

## 11. Schema 38

### 11.1 DDL (hard rule 7)

Every other table is unchanged. Two tables gain columns at the end:

```sql
CREATE TABLE land_mark (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, strength INTEGER NOT NULL, cells INTEGER NOT NULL) STRICT
CREATE TABLE land_mood (id INTEGER PRIMARY KEY, mood INTEGER NOT NULL, source INTEGER NOT NULL, parent INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, core INTEGER NOT NULL, ground INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, event INTEGER NOT NULL, cause INTEGER NOT NULL, strength INTEGER NOT NULL, cells INTEGER NOT NULL, core_cells INTEGER NOT NULL) STRICT
```

`SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` are 38; readers refuse 37. `schema.md` gains the columns, 11.2 and a changelog row. The page count of an empty world does not change (no new table).

### 11.2 Codes and meanings

- `cells`: the number of cells of the row's extent (6 or 7); 0 for a region row; at least 1 for a point row.
- `core_cells`: the number of cells of the core; 0 when `core` is 0.
- `radius` (both tables) and `core` keep their values and ranges and now mean a budget (6). This change of meaning is the second reason for the schema bump: a schema-37 reader would draw discs.

### 11.3 Meta keys

`marks.edge_<field>` for the fifteen fields of 10 (the run's values, defaults included; 50 `marks.*` tuning keys in all), and four counters: `marks.edge_organic_rows`, `marks.edge_floor_rows` (organic rows and floor rows of `land_mark`), `moods.edge_organic_rows`, `moods.edge_floor_rows` (of `land_mood`). Canonical decimal, in key order; missing or not canonical in a world that ran the stage is `meta_value_invalid`.

### 11.4 `hash --detail` lines that may move (identity)

Against the baseline on the same seed and settings, shipped data:

| Line | Why |
| --- | --- |
| `file`, `schema`, `table meta` | version, DDL, keys |
| `table land_mark`, `table land_mood` | the new columns only: every baseline column of every row is identical (row test, 23.2 item 6) |
| `table creature_place` | a rule's `mood` and `blight_core` filters and a place's stored `mood` row read extents (P6-08a 6.1, 7.1, 10.2) |
| `table quest_hook`, `table quest_hook_param` | T26 follows the friendly places; hooks that name a creature place |
| the `structure*` tables | P6-09 lays a place out around its occupant (`occupant_of`) |
| the tables P6-09b writes | only if the great matter reads moods, marks or creature places; the integrator lists them |

**No other line moves**: every layer, every history table, `road`, `derived_site`, `site_layout`, `dungeon`, `dungeon_prize`, `event_site`, `spellbook`, `chronicle`, `quest_template*`, the plan tables, `rock_district`, the sky tables, `creature_kind`, `creature_rule`. Both history reports differ only in `generator_version`. With `edge_organic` 0 only the first two rows of the table move (7).

## 12. Library and index API

### 12.1 `worldgen/derive/spread.hpp` (pure; `src/derive/spread.cpp`)

```cpp
struct EdgeTuning { int organic, min_radius, cap_permille, budget_permille, floor_permille, river_base, river_class,
                    lake, sea, climb, descent, steep_grade, steep, ridge_drop_mm, ridge; };
struct SpreadGround { std::span<const std::uint8_t> water, river; std::span<const std::uint16_t> elevation; std::int32_t n; };
struct Extent { std::int32_t x0, y0, w, h;             // the box, clipped to the map
                std::vector<std::uint8_t> level;        // row-major over the box: 0 out, 1 in the extent, 2 in the core
                std::int64_t cells, core_cells; bool organic, floor; };
std::int32_t extent_reach(const EdgeTuning&, std::int32_t radius);        // radius for a disc row
std::int64_t disc_cells(std::int32_t radius);
bool row_is_organic(const EdgeTuning&, std::int32_t radius);
Extent spread_extent(const SpreadGround&, const EdgeTuning&, std::int32_t x, std::int32_t y, std::int32_t radius, std::int32_t core);
bool extent_holds(const Extent&, std::int32_t x, std::int32_t y);         // level >= 1; false outside the box
bool extent_core(const Extent&, std::int32_t x, std::int32_t y);          // level == 2
std::int64_t step_cost(const SpreadGround&, const EdgeTuning&, std::int32_t ax, std::int32_t ay, std::int32_t bx, std::int32_t by); // 5.4; test seam
bool ridge_cell(const SpreadGround&, const EdgeTuning&, std::int32_t x, std::int32_t y);                                            // 5.2; test seam
class ExtentCache {            // one Extent per distinct (x, y, radius, core); a sorted vector or std::map, no unordered container
public:
    ExtentCache(SpreadGround, EdgeTuning);
    const Extent& get(std::int32_t x, std::int32_t y, std::int32_t radius, std::int32_t core);
};
```

`spread_extent` gives the disc of 7 for a disc row and the spread of 6 for an organic one; the box is the bounding box of D(r) (or of the disc) clipped to the map. The element type of `elevation` is the layer's as stored; the code reads it only through `height_mm`. `edge_tuning_from(MarksTuning)` and `edge_tuning_from_meta` complete the set.

### 12.2 Indexes

```cpp
// LandMarkIndex (worldgen/inspect/land_mark_index.hpp); LandMarkRow gains std::int64_t cells
bool covers(std::int64_t id, std::int32_t x, std::int32_t y) const;      // point row: its extent; region row: the region layer
const derive::Extent* extent(std::int64_t id) const;                     // null for a region row
bool is_disc(std::int64_t id) const;                                     // a point row that is a disc row
// at_cell, in_year, of_event, of_region: unchanged signatures; at_cell uses covers

// LandMoodIndex (worldgen/inspect/land_mood_index.hpp); LandMoodRow gains cells, core_cells
bool covers(std::int64_t id, std::int32_t x, std::int32_t y) const;      // with ground 1: woodland cells only, as today
bool core_covers(std::int64_t id, std::int32_t x, std::int32_t y) const;
const derive::Extent* extent(std::int64_t id) const;
// at_cell, mood_at, foci, of_cause: unchanged signatures
```

- `load` of each index also reads the layers `water`, `river` and `elevation` and the `marks.edge_*` keys, builds every extent once (an `ExtentCache`), and runs the reader checks of 14. `LandMoodIndex::load` may take its extents from the `LandMarkIndex` it is given when the key is the same. The bounding-box list of `at_cell` uses `extent_reach(radius)`.
- `from_rows` (the test seams) gain a `SpreadGround` and an `EdgeTuning` argument; an overload without them builds disc rows (`organic` 0).
- Deleted: `mark_covers`, `mood_covers`, `mood_core_covers` (inspect) and `land_mood_covers`, `land_mood_core_covers` (`worldgen/derive/moods.hpp`). The derive stages ask a `MoodCover` helper in `moods_internal.hpp` that holds the in-run rows, the ground and an `ExtentCache` and answers `covers(row, x, y)` and `core_covers(row, x, y)`.
- `extent_outline` (`worldgen/inspect/map_lines.hpp`, beside `river_chains`): the edge of an extent as closed loops of cell-corner points, for viewers that draw lines (18). An edge lies between a member cell and a 4-neighbour that is not a member (or is outside the box). Each loop starts at its smallest corner by (y, x) and runs with the extent on its right; where two member cells touch only at a corner the loop turns so as to stay on the same cell; loops are returned in ascending order of their start corner. No world byte depends on it.

## 13. Readers that change (every place that tests a radius today)

| Reader | File (0.60.0) | Change |
| --- | --- | --- |
| marks stage | `src/derive/marks.cpp` | fills `cells` from `spread_extent`; writes the meta keys of 11.3 |
| moods stage | `src/derive/moods.cpp` | fills `cells`, `core_cells`; its counters; the cover functions leave this file |
| creatures: mood and core filters, the mood of a place, cover walks | `src/derive/creatures_anchor.cpp` (the filter at a cell and 7.1), `creatures.cpp` (cores), `creatures_internal.hpp` (`for_cover`: the box becomes the extent's box) | ask `MoodCover` |
| creature reader check CP6 | `src/derive/creature_checks.cpp` | asks `MoodCover` |
| mark and mood reader checks | `mark_checks.cpp`, `mood_checks.cpp` | 14 |
| mark index | `src/inspect/land_mark_index.cpp` | 12.2 |
| mood index | `src/inspect/land_mood_index.cpp` | 12.2 |
| mark drawing, shown mark and ring | `src/inspect/marks_draw.cpp` (`shown_land_marks`) | `covers`; 17 |
| mood drawing | `src/inspect/creatures_draw.cpp` (`draw_land_moods`) | `covers`, `core_covers`; 17 |
| report: `covered_land_permille` of marks | `src/inspect/marks_report.cpp` | `covers`; 16 |
| report: moods cover, `blight_cores`, `dwellers` | `src/inspect/creatures_report.cpp` | `covers`, `core_covers`; 16 |
| `render --markers` | through the two drawing functions | none of its own |
| 2D viewer: mark overlay, ring circles, hover `, <radius> cells`, `blighted waste` | `gdext/src/viewer/history_state.cpp`, `layer_map_view.*`, `viewer_check.cpp`, `viewer_check_creatures.cpp` | 18 |
| quest hooks | `src/derive/hooks_templates.cpp` | none: T26 stores a place's `mood` row id and reads no extent |
| 3D track | `gdext/src/terrain/corruption.hpp` (its own rows with radii in metres), `moods.cpp` (`mood_kernel`) | told, not changed here: it does not read the two indexes yet (19) |

A hearts test (`radius` ≥ 1 marks a point row, `creatures_anchor.cpp`, `creature_checks.cpp`) and every other use of `radius` as "point or region" stay as they are.

## 14. Reader checks

Added to `land_mark_tables_problem` after L5 and to `land_mood_tables_problem` after LD5; both readers give the same first error.

| # | Check | Message |
| --- | --- | --- |
| L6 | every row's `cells` equals the recomputed extent's count (0 for a region row) | `land_mark: m<id> has <a> cells, the ground gives <b>` |
| L7 | `marks.edge_organic_rows` and `marks.edge_floor_rows` equal the recomputation | `meta: marks.<key> is <v> and does not fit the marks` |
| LD8 | every row's `cells` and `core_cells` equal the recomputation; `core_cells` is 0 exactly when `core` is 0 | `land_mood: md<id> has <a> cells, the ground gives <b>` (the core: `has <a> core cells, the ground gives <b>`) |
| LD9 | `moods.edge_organic_rows` and `moods.edge_floor_rows` equal the recomputation | `meta: moods.<key> is <v> and does not fit the moods` |

L2 and LD2 also require `cells` ≥ 0 (and ≥ 1 for a point row) and `core_cells` ≥ 0, with their existing messages. A world whose `marks.edge_*` keys fail the ranges of 10 or `marks_edges` is `meta_value_invalid`. CP6 and CP7 (creatures) recompute through the same function and need no new text.

## 15. Determinism notes (for the auditor)

- Integers only. Step costs and distances in int64 with checked products: a step costs at most 1414 × (1000 + 100000 × 62500 div 1000 + 100000 + 100000) div 1000, under 10^7; a path has at most the cells of the search disc (under 63,000 at radius 128), so a distance stays under 10^12.
- Heights only through `height_mm`; grades by floor division of non-negative values (|Δ| before the division).
- The result of 6 is a set defined by minima and thresholds; no step depends on visiting order, heap order or a tie rule. The floor uses the F-th smallest distance as a value, not the F-th cell. The pinhole pass is judged against M0 only. An implementation may use any priority queue; a heap keyed by (distance, cell index) is suggested so that debug traces match the reference.
- No draw, no stream. No unordered container: the cache is keyed by (x, y, radius, core) in a sorted structure; extents are built in ascending row id.
- The stage and the readers call the same function with the same layers (committed in the same run) and the tuning from the same values (the stage's tuning equals the meta keys it writes).
- The digest of 16 is over bytes with fixed widths and little-endian order.
- MSVC: explicit casts on every narrowing; no `std::clamp`.

# Part 4. Report, drawing, viewers

## 16. World report v_b + 1

Every earlier line is unchanged in form (values of the cover lines move). Appended to `[land_marks]` and to `[moods]`, in this order, when the stage ran:

```
extent_rows = <organic point rows>/<disc point rows>/<floor rows>
extent_cells = <sum of cells over point rows>
extent_permille = <p10>/<p50>/<p90> of cells x 1000 div disc_cells(radius) over organic rows
extent_min = <the least such value>/<its row id>          (0/0 when there is no organic row; the smallest id on a tie)
extent_digest = <16 hex digits>
```

Percentiles as P6-03 16 (the lower value). `extent_digest` is the first 16 hex digits of the SHA-256 of, for each point row in ascending id: the id as 8 bytes little-endian, then x0, y0, w, h as 4 bytes each little-endian, then the `level` bytes of its extent row-major (for `land_mark`, levels are 0 and 1 only). An empty input gives the digest of the empty string. `[moods]` `blight_cores` keeps its form (`<C1 rows>/<cells in some core>`).

## 17. Drawing

- **Marks** (`shown_land_marks`, `draw_land_marks`; P6-06a 15.1): "covers" is the extent everywhere. The ring rule keeps its words: a ring cell is a land cell whose shown mark m has `radius` ≥ 2 and kind ≠ 8 and that has a 4-neighbour on the map which m does not cover. The ring therefore follows the extent's edge, the edges of its holes included. A neighbour off the map still counts as covered. Weights, colours, the contrast rule, the youngest-shown order and the hatching of region marks are unchanged.
- **Moods** (`draw_land_moods`; P6-08a 18): fill, hatch, the edge ring (a covered cell with a cell within Chebyshev 2 inside the map that no row of the same mood covers) and the core tint read `covers` and `core_covers`. Nothing else changes.
- Goldens that move: `p4-04-markers.txt`, every hash case's `markers.txt`, the drawing vectors of the marks and creatures goldens (23.5).

## 18. The 2D viewer

- **Raster mode** equals the library pixel for pixel, as today (it takes cells and ring flags from `shown_land_marks` and the mood tints from `draw_land_moods`); no rule of its own.
- **Smooth mode** (zoom 2 and above): the ring of a mark that `is_disc` stays the 2 px circle of P6-06a 15.1; the ring of an organic mark is a 2 px line along `extent_outline`, which the viewer may round for display (floating point allowed; display only). A piece is drawn where the cell on its inner side has that mark as its shown mark. Kind 8 keeps its soft feathered edge and no ring; the feathering follows the extent (the smoothing shader reads the per-cell overlay, as today).
- **Hover**: a point mark's `, <radius> cells` becomes `, <cells> cells` (the stored count); a region mark's text is unchanged.
- **Headless checks**: **E0** the mark overlay at three years equals the library's `shown_land_marks` on a world with organic rows (the existing comparison, kept green); **E1** (`--expect-organic-edge`): the first organic mark with radius ≥ 8 whose old disc holds a river, lake or ocean cell: one of its extent cells and one cell of its old disc outside the extent give hover text with and without the mark; **E2**: in smooth mode that mark's ring is drawn from the outline (the ring item is a path, not a circle) and a disc mark's is a circle; **E3**: `blighted waste` appears exactly on `core_covers` cells of the first blight. Scan witness `organic_edge` for `scan_check_worlds.sh`. The check worlds stay unless one lacks a witness for E1.

## 19. For the 3D track and the runtime (told, not specified)

- Ask the indexes: `LandMoodIndex::covers`, `core_covers`, `mood_at`, `LandMarkIndex::covers`, `extent(id)` for a whole shape, `extent_outline` for an edge line. Do not test `radius`: it is a budget.
- `gdext/src/terrain/corruption.hpp` keeps its own rows and radii until the track's stage that reads the indexes (CLAUDE.md, open items). When it does, its soft falloff should run inward from the extent's edge, so that the wood darkens from the river bank and the crest, not from a circle.
- `gdext-terrain-check` reads neither index today and must stay green; the lead tells the track before the merge.

# Part 5. Invariants, targets, tests

## 20. Invariants (every seed; property tests and the reference)

1. **No row moves**: `land_mark` and `land_mood` have the baseline's rows in every baseline column; history tables are byte-identical (11.4).
2. **Extent**: for every point row, the heart is a member; every member lies inside the map and within `extent_reach(radius)` of the heart (for an organic row: inside D(r)); `cells` ≥ 1 and equals the stored column.
3. **Connected**: every organic extent is 8-connected.
4. **Floor**: every organic extent has at least min(F, the reached cells of D(r)) cells; a floor row is counted in the meta counter.
5. **Core**: every core cell is an extent cell; the heart is a core cell when `core` ≥ 1; `core_cells` ≤ `cells`.
6. **Flat ground**: an organic row whose search disc holds no river, lake, ocean or ridge cell and no two neighbouring cells of different height has extent D(r) exactly (hand grids).
7. **Shared geometry**: a mood row that copies a mark's centre and radius (C1, C3 to C5, C8 to C10, C15, N3) has the same extent and the same `cells` as its mark.
8. **Disc rows**: a row with `radius` < `edge_min_radius`, and every row when `edge_organic` is 0, has its old disc; with `edge_organic` 0 `creature_place` and every table but `meta`, `land_mark`, `land_mood` equal the baseline.
9. **One answer**: for every cell and row, the stage's `MoodCover`, the index's `covers` and the drawing agree (they are one function; the test compares the stage's counts, the index and a drawn mask).
10. **Creatures**: P6-08a invariants 4 to 9 hold (explained places, roles, floor, friendly, hooks, caps).
11. **Determinism**: two runs give identical bytes; thread counts change nothing; the report's `extent_digest` lines are equal across presets.

## 21. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 9)

"Bounded row": an organic row whose old disc holds at least one cell other than the heart that is a river, lake, ocean or ridge cell. "Ratio": `cells` × 1000 div `disc_cells(radius)`, over organic rows whose search disc lies wholly inside the map.

| # | Target | Bound | Kind |
| --- | --- | --- | --- |
| EG1 | invariants 1 to 11 | every world of A, B, X | hard |
| EG2 | area kept | pooled median ratio 850 to 1150; p10 ≥ 550; reported by mark kind and mood | soft |
| EG3 | **smallest extent** | no ratio below `edge_floor_permille` (400) in any world (hard, by rule); the smallest ratio of each set reported with seed and row; floor rows at most 5% of organic rows pooled | hard / soft |
| EG4 | **no disc where the land offers a boundary** | no bounded row whose extent equals its old disc or its search disc, in any world of A and B; any such row reported by seed and id | hard as measured |
| EG5 | edges on the land | over bounded rows of radius ≥ 8: the median share of ring cells (17, the mark rule) that have an 8-neighbour which is a river, lake, ocean or ridge cell is at least 250 per mille, pooled | soft |
| EG6 | **poorest world** | every world of A and B has at least 5 bounded rows of radius ≥ 6 whose extent differs from the old disc by at least 150 per mille of the old disc's cells (cells in one and not the other), at least one of them of mood corrupted; the poorest world reported by seed with its count | hard as measured; restated by the lead if the calibration cannot meet it |
| EG7 | cover | `covered_land_permille` of marks median ≤ 150 (LM4); moods any ≤ 200, enchanted ≤ 150 (MT2); the change against the baseline reported | soft |
| EG8 | creatures hold | CT3 (poorest world 12 places of 6 kinds), CT9 and FR1 (two friendly places, regions apart), CT11 (dwellers: foci 35%, hallowed 50%, corrupted 50%), CT4's 105 per mille, MT3 (3 corrupted rows) as measured again | hard / soft as in P6-08a |
| EG9 | cost | 24 | soft |

**Calibration**: at most one round (a Sonnet agent, at most 8 sweeps of A) on the † values of 10 for EG2, EG4, EG5 and EG6; it may not move `edge_floor_permille`, `edge_min_radius` or any radius field. A miss it cannot close is reported, not looped on. A move changes only the tables of 11.4.

## 22. Hash cases

None added. Every history case holds point marks and moods, `p6-marks-1024` (seed 68) a blight, and the `extent_digest` lines of each case's report carry every shape through `world-hashes.sh compare`. If no case holds a bounded blight (EG4's sense), validation proposes one seed and the lead decides.

## 23. Tests

### 23.1 CTest entries (new; nothing is added to an existing long entry)

`worldgen-tests-edges` (data fields and defaults, `marks_edges`, meta keys, schema 37 refused, L6, L7, LD8, LD9 on corrupt copies, report lines, the deleted functions absent from the public headers), `-edges-unit` (hand grids: `step_cost`, `ridge_cell`, `spread_extent`, `extent_outline`, the digest), `-edges-golden`, `-edges-property-a` (shipped seeds 0 to 9 at 512: invariants 1 to 7, 9 to 11), `-edges-property-b` (the same seeds with the `edges-off` root: invariant 8 against the identity golden), `-slow-edges` (seeds 0 and 1 at 1024, seed 0 at 2048), `worldgen-cli-tests-edges` (`report`, `render --markers`, `hash --detail` line set of 11.4).

### 23.2 Required tests

1. Every hand grid of 23.4 against the golden, cell for cell.
2. Order independence: the unit test floods each hand grid with two different queue orders (ascending and descending cell index on ties) and requires equal extents.
3. Flat ground equals D(r) for r = 3 to 128 with shipped values, and for the smallest budget the data check allows at caps 1000, 1100 and 1250.
4. The data check refuses a budget one below the bound.
5. Corrupt copies: a `cells` value changed by one; a counter changed; a `marks.edge_*` key removed, out of range, or failing `marks_edges`.
6. Row identity: baseline columns of `land_mark` and `land_mood` equal the identity golden's rows.
7. The `edges-off` root: tables of 7 identical to the baseline.
8. Drawing: ring cells of a hand canvas with a river-cut mark; a mark with a hole; a disc row unchanged from P6-06a's canvases.
9. P6-08a's CP6 and CP7 corrupt-copy cases still fail with their messages.

### 23.3 Reference

`worldgen/tests/reference/p6_08e_edges_reference.py`, written from this text: `step_cost`, `ridge_cell`, the spread (a heap keyed by (distance, index)), the disc rule, the digest, the outline; commands `golden`, `identity`, `vectors`, `check-world` (recomputes every `cells`, `core_cells`, counter and digest of a world from its layers and meta, `--cli` comparing with `report`), `census` (the measures of 21), `selfcheck`. The marks, creatures and markers references (`p6_05_land_marks_reference.py`, `p6_08a_creatures_reference.py`, `p4_markers_reference.py`) import its cover function behind a version switch (`use_063()`), and the later references follow.

### 23.4 Hand grids and fixtures (`worldgen/tests/data/edges/grids.txt`)

| Grid | What it pins |
| --- | --- |
| `flat-5`, `flat-128` | D(r) on flat ground; 97 cells at radius 5 |
| `river-2`, `river-1` | section 9: 76 and 82 cells |
| `river-diagonal` | a river running diagonally: the corner rule; no leak between two river cells |
| `river-head` | a river that ends inside the disc: the spread goes round its head |
| `astride` | the heart on a river cell: both banks |
| `lake`, `coast` | a few cells into a lake; fewer into the sea; an island across a 3-cell strait reached only at radius 80 |
| `valley` | a heart on a valley floor between two slopes: long along the valley, short up the sides |
| `crest` | a ridge line 6 cells from the heart: the edge on the crest; `edge_ridge` 0 lets it pour over |
| `cliff` | a step at `edge_steep_grade` exactly, and one below it |
| `knoll` | a high cell inside: a pinhole filled; a 2-cell hole kept |
| `floor` | a heart on a one-cell spit: the floor raises the budget; the floor row flag |
| `edge-of-map` | a heart 2 cells from the border: fewer cells than F |
| `core` | a blight with core 5 of radius 20 beside a river: core inside the extent |
| `small` | radius 2 with a river next to the heart: the old disc |
| `off` | `edge_organic` absent: every row a disc |

Hand sums for `river-2`, `river-1`, `crest` and `floor` go into the tests notes. Fixture root `worldgen/tests/data/edges-off` (the shipped root without `edge_organic`); the shipped root serves the organic cases.

### 23.5 Golden files

- New: `worldgen/tests/golden/p6-08e-edges.txt` (constants, `disc_cells` vectors, step-cost vectors, the grid rows with `cells`, `core_cells`, flags and a per-grid digest, outline loops, reader lines, report lines, drawing canvases) and the identity golden `p6-08e-identity.txt`, recorded from the baseline: every `hash --detail` line outside 11.4, the baseline columns of `land_mark` and `land_mood`, and, for the `edges-off` root, also `creature_place` and the tables after it.
- Re-recorded by their references: the marks goldens (`p6-05-marks.txt`, the marks rows of `p6-06a-*.txt`), `p6-08a-creatures.txt`, the hooks and floor goldens' T26 lines, the structures golden where an occupant moved, the P6-09b golden if it reads creatures, `p4-04-markers.txt` and each case's `markers.txt`; by L-M1 the version lines of the others; by validation the three `*-worlds.txt` files and the data pins (the content hash moves, 10).
- Earlier identity tests that compare `land_mark`, `land_mood`, `creature_place` or the tables after them against an older version drop those lines on both sides; their golden files do not move.

## 24. Cost bounds

| What | Bound | Estimate |
| --- | --- | --- |
| `generate` seed 0, release, processor time | baseline + 0.3 s at 1024, + 1.5 s at 2048 | about 800 point rows, 150,000 cell visits |
| `LandMarkIndex::load`, `LandMoodIndex::load` | each at most 60 ms more at 1024, 250 ms at 2048 | three more layers read; the floods |
| world file | at most 8 KB more at 1024, 16 KB at 2048 | three integer columns |
| memory of the extents | under 2 MB at 1024 | one byte per box cell per distinct key |

Measured by validation with the baseline binary built beside the new one.

## 25. Work split

- **Generator engineer**: `spread.hpp` and `spread.cpp`; the fields, data check and meta keys; the columns; `MoodCover`; the two stages and the creatures stage moved to it; the indexes, checks, report lines, `extent_outline`, the drawing; deletion of the five disc functions.
- **Test writer**: the reference, the hand grids with hand sums, the goldens, the entries of 23.1, the switches in the older references.
- **Viewer engineer**: 18 (outline rings, hover, E0 to E3, the scan witness).
- **Determinism auditor**: 15; that no reader tests `radius` as a shape (grep for `radius *` and `radius)` squares under `worldgen/src` and `gdext/src/viewer`).
- **Validation**: 21, 24, the hash comparison, the re-recorded pins; the poorest world by seed.
- **World critic**: map crops before and after of a blight by a river, one in a valley, one on a coast, a fae town, a sacked town with stacked marks; reads EG5 and EG6 by eye.
- **Calibration**: 21.

# Part 6. Readings, proposals, questions

## 26. Readings

- **E-R1** "How far the mood can reach, not its shape" (proposals): the radius is a cost budget; on flat ground the reach is `edge_cap_permille` of it.
- **E-R2** "Near the old disc's area" is a target on the pooled median (EG2), not a rule per row; a floor per row is a rule (6 step 4).
- **E-R3** "Running water": every river cell of the `river` layer, costed by class; a brook slows a large blight and stops a small mark.
- **E-R4** "Hills and mountain ridges": a climb cost on every upward step, a surcharge on steep steps, and a crest rule (5.2). There is no separate notion of "hill" or "mountain".
- **E-R5** Open water is ground the spread enters at a high price, not a wall: a mark by a shore stains the shallows, and only a very large blight crosses a strait.
- **E-R6** The rule is the same for every kind of mark and every mood (Q-3).
- **E-R7** The edge does not move with the years: the ground is fixed, and a later road or bridge opens no way.
- **E-R8** Small rows (radius 1 and 2) stay discs.
- **E-R9** The shape is not stored; a count per row and a report digest witness it (3).

## 27. Proposals entry (for the lead to file as one entry, "P6-08e Organic edges")

"Schema 38 (P6-08e). `land_mark` gains `cells`; `land_mood` gains `cells` and `core_cells`: the number of cells a row covers. The stored `radius` and `core` keep their values and become budgets. A point row of radius 3 or more covers the cells reached from its centre by an integer least-cost spread within a search disc of 1.1 times the radius, whose step cost rises at river cells by class, lake and ocean cells, climbs, steep steps and ridge crests, with a floor of 40% of the old disc's cells; smaller rows and whole-region rows are unchanged. The shape is not stored: one library function gives it to the stages, the indexes, the drawing and the viewers, the reader checks the stored counts against it, and the world report carries a digest of every shape. Fifteen optional fields `edge_*` of `derive.marks`; with `edge_organic` absent every row is a disc as before. No history byte, row, id or radius changes; creature places and what follows from them move. Design 7 'Edges that follow the land' can now state the rule. Readings E-R1 to E-R9."

## 28. Questions for Paul

Each has a recommendation, built as recommended unless he says otherwise. [picture] marks the ones best answered on before-and-after map crops, which the world critic prepares from the first build.

| # | Question | Recommendation | What it changes for the player |
| --- | --- | --- | --- |
| Q-P6-08e-1 [picture] | How strongly should running water bound a mark: every brook, or only real rivers? | By size: a brook stops a small mark (a raid, a plague pit) and only slows a blight; a great river stops all but the largest blight. | Standing on a river bank the player sees dead wood on one side and green on the other; small streams inside a great blight are no refuge. |
| Q-P6-08e-2 [picture] | Open water: does a mood lie on a lake or the sea at all? | Only the shallows near the shore; it does not cross a lake or a strait unless the blight is very large. | An island off a blighted coast stays clean; a corrupted lake shore does not corrupt the far shore. |
| Q-P6-08e-3 [picture] | One rule for everything, or only for corrupted ground? | One rule for all marks and moods of radius 3 and more: enchanted and hallowed ground and the marks of battles, plagues and sacks follow the land too. | A fae town's enchantment fills its glade and stops at the stream; a hallowed hill ends at its foot. The alternative keeps blessings and enchantments round, as made things. |
| Q-P6-08e-4 | Should the size stay about what it is today? | Yes: the same area on average, never under 40% of the old disc; on open flat ground a mark stays round and reaches a tenth farther. | Blights are as large as now, only shaped. A mark hemmed in on a spit or a ledge is small but never a speck. |
| Q-P6-08e-5 [picture] | Uphill and down: a spread fills the low ground first and stops at crests. Same for every mood? | Yes for now. (A later choice could let hallowed ground prefer heights.) | Corruption pools in valleys and the ridge above is the place to look down on it; a crest is a safe line to walk. |
| Q-P6-08e-6 | Should a blight's dead core (the blighted waste) follow the same shape? | Yes: the core is the same spread with a smaller budget. | The dead ground lies along the valley floor at the tower's foot, not in a ring around it. |

Rows for `docs/questions-for-paul.md`: the six above.

## 29. Points for the lead

1. **Storage** (3): recomputed, with the count columns and the report digest as witnesses. If the lead prefers no DDL change at all, the columns can be dropped and the digest kept; the schema still moves to 38 for the changed meaning of `radius`.
2. **Baseline**: 0.62.0, schema 37 assumed. The P6-09a and P6-09b specs were not in the worktree this spec was written from; 11.4's last row and 23.5 name what must be checked against them.
3. **Content hash** (10): the P6-04a precedent (defaults of absent fields are hashed) moves every data root's hash once. The other reading, hashing only present fields, leaves the test roots' hashes alone; the lead rules before the build.
4. **Fields in `derive.marks`**, not a new tuning id: the moods stage already carries the marks tuning, and an optional field is the established switch. The keys are `marks.edge_*` although moods use them.
5. **Deleted functions** (12.2): five public functions go. Tests and the viewer checks that call them move to the indexes in the same change.
6. **3D track**: tell it before the merge (19); nothing under `gdext/src/terrain/` changes.
7. **Creature targets** (EG8) are measured again; a miss there goes to the lead before any calibration of creature data, which this stage does not touch.
8. **Closed by this stage**: P6-05 31 F2's "hard-edged disc" in shape (its colour part was P6-06a's).
9. **Pictures at the gate**: `render --markers` crops of the same seeds before and after, attached to the validation review; they also serve Q-1, 2, 3 and 5.

## 30. Deferred

- A shape that changes with history (a road or bridge that carries a blight across, a mood that grows with years).
- A falloff inside the extent (stronger at the heart): the runtime's and the 3D track's.
- Whole-region rows bounded more finely than their region.
- A stored shape, if a reader ever appears that cannot link the library.
- Knight-move steps for rounder shapes on gently sloping ground (the octagonal cast of an 8-neighbour spread shows only where neither the cap nor the land bounds it).

## Revision notes

- r1 (2026-12-24): first text, for approval.
