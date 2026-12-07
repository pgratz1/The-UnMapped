# P1-07 Mountain height

Status: **r1, draft for the lead's approval, 2026-12-07** (written by the spec writer in the worktree `p1-07`). A change spec to phase P1 Geography, pulled ahead: it merges right after FA-04 Knightly orders (generator 0.39.0, schema 19). Generator **0.40.0**. **Schema 19 → 20** (the unit of a catalogued layer changes; no DDL change; section 6). World report format **v2 → v3** (the `[geography]` heights; section 7). History report format unchanged.

Each stage spec stays the single source for its stage; section 9 lists the amendments this change makes to them.

## 0. Decisions

Paul, 2026-12-07, after many headset sessions with the 3D viewer's `--relief 0.4` (seed 42, map 1024), which draws every height above sea level at 0.4 times, linearly, with the sea floor and the shore unchanged:

- "mountains should be 40% of their current height".
- Q1, what 40% means: heights above sea level scale linearly by 0.4; the sea floor and the shore are unchanged. ("I agree on both recommendations")
- Q2, rules that read height: they are rescaled with it (temperature by height, snow line, tree line, slope thresholds for passes, rivers and walkable ground), so the world keeps its present snow and alpine share, biomes, rivers and regions: it stays the world Paul reviewed, only lower. Rounding may move some cells.
- Order: the stage merges right after FA-04 (0.39.0, schema 19), so it is generator 0.40.0. Once it is in, the 3D viewer's `--relief` default returns to 1 (the 3D track's change, section 14).

## 1. Purpose

Make every height above sea level in the world 0.4 times its 0.39.0 value, keep everything that depends on height (climate, biomes, rivers, lakes, passes, walkable ground, regions, the whole history) as Paul reviewed it, and make every consumer that turns a stored height into metres (report, layer catalogue, 2D viewer, 3D preview) show the lower world.

## 2. Mechanism

Every rule of the generator compares heights with heights, or heights and slopes with tuning constants. Scaling the heights and every height constant by the same factor leaves every comparison unchanged in exact arithmetic; the mechanisms differ in where the rounding falls.

### 2.1 (a) Scale the stored values at the end of the elevation stage

E9 would quantize land as `q = mul_div(h.raw, 4, 2^32)` (0.4 × decimetres, RHA) in place of `mul_div(h.raw, 10, 2^32)`; ocean unchanged; E10 then conditions the scaled grid. Every height and slope constant downstream is multiplied by 0.4 (section 4, column "under (a)"), the lapse rate and the orographic factor by 2.5.

- **Bytes that change:** the `elevation` layer (every land cell), `pass.saddle_dm` and `pass.col_dm`, and then potentially every later layer (`water_depth` and the lakes, `flow_dir`, `flow_accum`, `river`, `temperature`, `rainfall`, `biome`, the score layers, `walk_area`, `region`), the region tables, and the whole history: the simulation is sensitive to any change of a region or a score, so nearly every seed's history would differ.
- **Precision lost:** the stored step stays 1 dm, so the land surface is resolved to 2.5 dm of the 0.39.0 surface. Low relief suffers most: the shipped lowland base of 160 m becomes 64 m, basin noise 12 m becomes 4.8 m, the detail noise 6 m becomes 2.4 m. Neighbouring land cells that differed by 1 or 2 dm (coastal plains, filled flats, river floors) become equal: more ties in G3 and G4, more depression cells for E10 to fill (with its 1 dm-scale slope and bump), flat routing decided by the hydrology flat noise instead of the terrain, different lakes at the margin of `lake_min_depth`, and biome and score boundaries moved by the rounding of slopes (fen and marsh `slope_max` 0.05 → 0.02 is S2 ≤ 40 against S2 ≤ 256 before, on a surface whose S2 is about 0.16 times the old one only up to rounding).
- **Other costs:** `lapse_c_per_km` 16.25 is outside its bound fx(0, 15) (P1-03 4); every golden of every stage from P1-01 to FA-04 is re-recorded; every Python reference is re-run on new worlds; the viewer's check worlds may have to be re-picked; every calibrated target of P3 to FA-04 (wars, standing settlements, blocs, guilds, monsters and so on) must be re-measured and may need tuning.

### 2.2 (b) Keep the stored integers; change the unit above sea level (recommended)

The elevation stage, every later stage and every stored value stay as in 0.39.0. What changes is the meaning of a stored height: one unit above sea level is **4 cm** (0.4 of the former decimetre); one unit below sea level stays **1 dm** (section 3). All tuning values that read height or slope stay numerically the same and are re-read as *relief* values (section 3.3), which is exactly "rescale them with it" of Q2: in true units each is 0.4 times its former value (2.5 times for the lapse rate).

- **Bytes that change:** `meta.generator_version`, `meta.schema_version` and the file header's `user_version` (and so each world file's SHA-256). Nothing else: every layer blob, every table row, the history, both history reports and the territory images are byte-identical to 0.39.0 (`meta.content_hash` too, since no data file changes).
- **Text that changes:** the world report's `[geography]` heights and height thresholds (section 7), the layer catalogue's units, value texts and hypsometric legend labels (section 8), the 2D viewer's pass hover text and `water_depth` hover text (section 4.3).
- **Precision lost:** none. A stored unit above sea level is now 4 cm, finer than before.
- **What breaks, and the fix:**
  1. The unit is two-part: 4 cm above sea level, 10 cm below. Every consumer that converts a stored height to metres must use the library's one conversion (3.2). On `elevation` the part follows from the sign of the value itself. No generator rule takes a difference across sea level (G8 and the composites read `max(e, 0)`; climate and G7 use a water surface that is 0 on the ocean), so no rule is affected.
  2. `water_depth` holds lake depths (lake level minus a positive bed: land units) and ocean depths (minus a negative elevation: sea units). Its unit follows from the cell's `water` value, not from the value: the value text needs the cell's water code (8.2).
  3. Five table columns named `_dm` hold heights above sea level in land units (`pass.saddle_dm`, `pass.col_dm`, `region.elev_mean_dm`, `region.elev_max_dm`, `region_border.low_dm`). They keep their names (6.2).
  4. Every tuning number for a height above sea level, in `game/data/worldgen/` and in the biome rules, is a relief value: `mountain_height_m = 1900` makes peaks of 760 m. The field names keep `_m`; the meaning is stated once in P1-00 and in a comment at the head of each affected file (3.3). Because the data files' bytes then change, the comment is **not** added to the shipped files in this stage (it would change `meta.content_hash` and so every world); it goes into P1-00 4 and the stage specs only (open question Q-P1-07-1).
  5. The physical reading of some rules changes and is accepted by Q2: the lapse rate is 16.25 °C per true kilometre, alpine ground starts near 240 m instead of 600 m, `walk_area` marks ground up to a true slope of 15.6° (tangent 0.2801) as walkable instead of 35° (open question Q-P1-07-2).

### 2.3 Rejected alternatives

- **(c) One unit of 4 cm everywhere.** No two-part unit and no context for `water_depth`, but the sea floor and the shelf would also be 0.4 times as deep, against Q1.
- **(d) Lower the elevation tuning** (`mountain_height_m` 760 and so on) and regenerate. The pass tests, erosion thresholds (talus 48 m per cell), and the rounding of every later stage make it a new world; worse than (a).
- **(e) A `meta` key for the land unit** (for example `elevation_land_mm = 40`) beside (b). Not needed: readers refuse a schema other than their own (P0-02), so a 0.39.0 world can never be read with the new unit; one library constant serves every consumer.

### 2.4 Recommendation

**(b).** It meets Paul's three decisions exactly, not up to rounding: the true heights above sea level are 0.4 times those of 0.39.0 cell by cell, the sea floor and the shore are unchanged, and every rule that reads height behaves as before, so the snow and alpine share, the biomes, rivers, lakes, passes, walkable ground, regions and every history are the ones Paul reviewed. It is what Paul saw in the headset with `--relief 0.4`. It costs no recalibration, no re-measurement of any P3 to FA-04 target and no change to any per-stage golden, and it is cheap to verify (identity, section 11). Its cost is a two-part unit that every metres conversion must respect, which one library function carries.

The rest of this spec specifies (b). Section 15 gives what (a) would need if Paul chooses it.

## 3. The height unit (normative)

### 3.1 Definition

A **height unit** (stored value of `elevation`, the land and lake part of `water_depth`, and the `_dm` height columns) is a signed integer e:

| Where | One unit | True height |
| --- | --- | --- |
| e > 0 (land, lake beds, lake surfaces, every column of 6.2) | 40 mm | 0.04 × e m |
| e < 0 (ocean floor) | 100 mm | 0.1 × e m |
| `water_depth` d on a cell with `water` 2 (lake) | 40 mm | 0.04 × d m |
| `water_depth` d on a cell with `water` 3 (ocean) | 100 mm | 0.1 × d m |

e = 0 does not occur in `elevation`; a water surface S = e + d is 0 on the ocean and in land units elsewhere. The names used in specs: **relief decimetre** (rdm) for a stored unit above sea level, **relief metre** (rm, 10 rdm, 0.4 m) for a tuning value of height above sea level.

### 3.2 Library API

In `worldgen/include/worldgen/stages/elevation.hpp` (namespace `worldgen`), integer only:

```cpp
inline constexpr std::int64_t HEIGHT_LAND_MM = 40;   // one stored unit above sea level
inline constexpr std::int64_t HEIGHT_SEA_MM  = 100;  // one stored unit below sea level
// True height in millimetres of a stored height e (elevation, a height column,
// a water surface): e > 0 ? 40 e : 100 e (0 for 0).
constexpr std::int64_t height_mm(std::int64_t e) noexcept;
// True depth in millimetres of a water_depth value d on a cell with water code w:
// w == 2 ? 40 d : 100 d (0 for d == 0; w 0, 1, 3 use 100, d is 0 on 0 and 1).
constexpr std::int64_t water_depth_mm(std::int64_t d, std::uint8_t w) noexcept;
```

In `worldgen/include/worldgen/inspect/layer_catalogue.hpp`:

```cpp
// Text of a stored height: e > 0: metres2(40 e / 10) (centimetres, exact, two decimals,
// e.g. 1234 -> "49.36"); e <= 0: one decimal of decimetres as before (e.g. -125 -> "-12.5").
std::string height_text(std::int64_t e);
```

`metres2(c)` for c centimetres ≥ 0: c div 100, `.`, c mod 100 with two digits. Every consumer that shows or uses a stored height in metres (inspect, CLI, `gdext/`) calls these; no other code multiplies a stored height by 0.1.

### 3.3 Tuning values

Every tuning field that is a height above sea level, a height difference above sea level, or a slope (rise over run) is a relief value; true = 0.4 × value (a lapse rate: true = 2.5 × value per true km). Horizontal lengths (`*_m` of distances, `wavelength_m`, cell size 16 m) and ocean depths (`ocean_depth_m`, `ocean_shelf_m` is horizontal) are true. Section 4.1 lists every field.

## 4. Readers of height

### 4.1 Generator: tuning and code constants

Under (b) every row is **unchanged** (stored values and constants are the same, so every comparison is the same); the column "true value" is what it now means. The column "under (a)" is the value (a) would need (section 15).

| File | Name | Value | Reads | True value at 0.40.0 | Under (a) |
| --- | --- | --- | --- | --- | --- |
| `game/data/worldgen/elevation.toml` | `mountain_height_m`, `mountain_cover_height_m`, `lowland_height_m`, `hill_height_m`, `basin_amp_m`, `detail_amp_m`, `relief_warp_amp_m` (horizontal; unchanged in both), `land_floor_m` | 1900, 700, 160, 90, 12, 6, 150, 0.1 | E5 to E7 | 760, 280, 64, 36, 4.8, 2.4 m; floor 0.04 m | unchanged (before E9) |
| same | `talus_slope`, `final_talus_slope`, `erosion_*`, `fill_slope_dm` (E10), every `pass_*` height, cut and grade (`pass_saddle_rise_m`, `pass_body_m`, `pass_basin_depth_m`, `pass_barrier_m`, `pass_col_tarn_m`, `pass_min_col_m`, `pass_saddle_max_m`, `pass_max_cut_m` 500, `pass_peak_rise_m`, `pass_grade`, `pass_walk_grade`, `pass_drain_step_m`) | as shipped | E6.5 to E10 | 0.4 × each; the cut cap is 200 m | unchanged except E10's: `fill_slope_dm` 1 → 0.4 |
| same | `lake_min_depth_m`, `fill_detail_m` (and `fill_slope_dm`, row above) | 2, 3 | E10 | 0.8, 1.2 m | 0.8, 1.2 |
| same | `ocean_depth_m` | 300 | E5.3 | 300 m (sea unit) | unchanged |
| `game/data/worldgen/hydrology.toml` | none reads height | | | | |
| `game/data/worldgen/climate.toml` | `lapse_c_per_km` | 6.5 | C2 temperature: `lapse × S / 10000` | 16.25 °C per true km | 16.25 (outside its bound fx(0, 15)) |
| same | `rain_oro_mm` | 2500 | C4 orographic: `g = rise / 160` | 6250 mm per unit of true gradient | 6250 |
| `game/data/biomes/*.toml` rules | `elev_min_m` | alpine 600; heath, highland_moor 300; others 0 | B4 | 240, 120 m | 240, 120 |
| same | `elev_max_m` | fen, marsh 200; wet_woodland 300; others 3000 (= no bound, `BIOME_ELEV_MAX_M`) | B4 | 80, 120 m | 80, 120; 3000 stays the sentinel |
| same | `slope_max` | fen, marsh 0.05; others 100 (sentinel) | B4 via G8 | 0.02 | 0.02 |
| same | `hand_max_m` | fen 3, marsh 1, wet_woodland 5; others 3000 (sentinel) | B4 via G7 | 1.2, 0.4, 2 m | 1.2, 0.4, 2 |
| `game/data/worldgen/biomes.toml` | `wet_hand_m` | 5 | B2c | 2 m | 2 |
| `game/data/worldgen/resources.toml` | `fert_slope_lo`, `_hi`; `hab_slope_lo`, `_hi` | 0.18, 0.47 | R fertility, habitability | 0.072, 0.188 | 0.072, 0.188 |
| same | `timber_slope_lo`, `_hi` | 0.7, 1.4 | timber | 0.28, 0.56 | 0.28, 0.56 |
| same | `ore_slope_lo`, `_hi` (`ore_slope_base` 0.65 is a weight, unchanged) | 0.3, 1.0 | ore | 0.12, 0.4 | 0.12, 0.4 |
| same | `walk_slope_max` | 0.7002 | `walk_area` (G8 and the step limit 160 × t) | 0.28008 (15.6°) | 0.28008 |
| same | `ore_elev_lo_m`, `ore_elev_hi_m` | 100, 600 | ore ramp on e / 10 | 40, 240 m | 40, 240 |
| same | `alluvial_hand_m`, `hab_flood_hand_m` | 5, 0.5 | G7 ramps | 2, 0.2 m | 2, 0.2 |
| `game/data/worldgen/regions.toml` | `hand_ref_m` | 25 | crossing cost factor | 10 m | 10 |
| same | `name_traits.high_mean_m` | 400 | name trait `high` (`elev_mean_dm ≥ 10 ×`) | 160 m | 160 |
| same | `river_cost_m`, `ore_reach_m`, `seed_*_m` | | horizontal | unchanged | unchanged |
| `game/data/races/*.toml` | `cell_weights.height` | dwarf 600 | P3-05 6.2: `e × 255 / region.elev_max_dm`, a ratio | unchanged (scale-free) | unchanged up to rounding |
| `worldgen/src/history/monsters.cpp` | `height_cell` | | highest free cell of a region: comparisons only | unchanged | ties may change the cell |
| `worldgen/src/history/` (all other files) | none reads height (grep: `elevation_`, `elev_`, `_dm`, slope) | | | | |
| `worldgen/src/stages/*.cpp`, `src/geo/` | G7 hand (dm), G8 `slope_s2_limit` (320 × t), `walk_limits` (160 × t), climate `step_dm` 160 (horizontal), biome `10 × elev_m`, regions `10 × hand_ref_m`, `10 × high_mean_m` | | | unchanged; the comments that say "decimetres" for a height above sea level say "relief decimetres" | unchanged code; the tuning above changes |

Count, outside the elevation stage's own E5 to E8 fields (which stay in relief metres under either mechanism): 32 tuning values read height or slope (3 of E10, 2 climate, 11 biome rule values, 1 biomes field, 13 resources, 2 regions; the sentinels 3000 and 100 excluded). Under (b) none changes; under (a) all 32 change and one bound is widened. No code constant changes under either.

### 4.2 Inspection and the command line

| File | What | Change under (b) |
| --- | --- | --- |
| `worldgen/src/inspect/geography.cpp` | `[geography]` keys `elevation_m`, `land_above_m`, `max_step_m`, `step_p999_m`, `slope_over`, `slope_p50_above_500m`, `lowland_flat_share`, `pass_col_m` | section 7 (report v3). `depth_m`, `temp_offset_c` and every other key unchanged |
| `worldgen/src/inspect/layer_catalogue.cpp` | units and descriptions of `elevation`, `water_depth`; `format_layer_value("elevation")`, `("water_depth")`; hypsometric legend labels | section 8 |
| `worldgen/src/inspect/render.cpp` and the composites (`map`, `biomes`, `regions`, `territory`) | hypsometric palette on stored values, hillshade `f = 256 + (gx + gy)/2` on stored values | **unchanged**: every pixel identical. The 2D shading is a 2.5 times vertical exaggeration of the true surface and the colour stops sit at 0, 20, 80, 200, 400, 600, 800, 1200 true metres; both are presentation (2D maps commonly exaggerate relief) |
| `worldgen/src/inspect/markers.cpp` | reads `saddle_dm`, `col_dm` into `PassRow` | values unchanged; any text from them uses `height_text` |
| `worldgen/src/inspect/history_report.cpp`, `history_browser.cpp`, `timeline`, `territory` | no height in text (`upland` is a walk-cell rule) | unchanged |
| `tools/worldgen-cli` | `render --help` text ("shaded relief from elevation") | unchanged |

### 4.3 2D viewer (`gdext/src/viewer/`, the viewer engineer)

| File | What | Change |
| --- | --- | --- |
| `viewer_model.cpp` about line 1155 | pass hover: `col_dm / 10 . col_dm % 10 m` | `height_text(col_dm) + " m"` |
| `WorldLayer::get_cell_text` (and the composite hover, `viewer_model.cpp` 345) | elevation and `water_depth` value text | elevation through `format_layer_value` (unchanged call); `water_depth` through the context form of 8.2 with the cell's `water` value |
| `viewer_check.cpp` about line 5506 | expects `format_layer_value("elevation", 1234) == "123.4 m"` | `"49.36 m"`; add `format_layer_value("water_depth", 25, 2) == "1.00 m deep"` and `(25, 3) == "2.5 m deep"` |

The headless check's pixel comparisons and check worlds are unchanged (same worlds, same images).

### 4.4 3D preview (`gdext/src/terrain/`, the 3D track; not this stage)

Listed in section 14.

## 5. Outputs: what changes and what stays

| Output | Under (b) |
| --- | --- |
| Every layer blob (19 layers) | byte-identical to 0.39.0 |
| Every table but `meta` (geography and history) | byte-identical |
| `meta` | `generator_version` 0.40.0, `schema_version` 20; every other key identical (`content_hash` included) |
| SQLite header `user_version` | 20 |
| `hash --detail` | identical but for the `meta` lines and the file hash |
| `report` | `[meta]` lines of the two keys; `# worldgen report v3`; the eight `[geography]` keys of section 7 |
| `report --history` (both levels) | byte-identical |
| `render` (every layer and composite), territory and marker PNGs | byte-identical |
| Peak heights | true maximum ≤ 1199.6 m (land ≤ 29990 units); at 1024 the 0.39.0 maxima of 1530 to 2584 rm (P1-00 13) are 612 to 1034 m |

Since nothing but meta changes, every statistic of every stage (biome shares, `land_below_0c`, alpine share, passes, lakes, river sources, regions, every history target) is unchanged exactly.

## 6. Schema and formats

### 6.1 Schema version 20

Changing the units of a catalogued layer needs a bump (P1-00 4 rule 3, `schema.md` 3): `SCHEMA_VERSION` 19 → 20 with generator 0.40.0, no DDL change (precedent: schema 13, `monster_kind.wake` 3, no DDL). `meta.schema_version` and `user_version` 20; readers refuse 19 (the existing refusal path and message); the empty world's page count is unchanged. A proposals entry is added (section 9). If FA-04 merges at another schema version N, this stage takes N + 1.

### 6.2 Columns

No column is renamed. `schema.md` 1 gains: "A height column (`pass.saddle_dm`, `pass.col_dm`, `region.elev_mean_dm`, `region.elev_max_dm`, `region_border.low_dm`) holds height units (P1-07 3.1; land units, 4 cm, for every such column, whose values are ≥ 0 in a generated world; a negative value would be in sea units). The suffix `_dm` names the stored unit of schema 19 and earlier." Renaming them would change the DDL, every reader and every reference for no change of value.

### 6.3 Layer catalogue (`schema.md` 3, P1-00 4)

| Layer | Units, from schema 20 |
| --- | --- |
| `elevation` | height units: 4 cm above sea level (relief decimetres), 10 cm below; < 0 ocean, > 0 land, never 0 |
| `water_depth` | depth of standing water in height units: 4 cm on lake cells (`water` 2), 10 cm on ocean cells (`water` 3); 0 on land and river cells |

Ranges and special values unchanged.

## 7. World report v3: `[geography]`

Header `# worldgen report v3` (`REPORT_HEADER_V3`). Every key and line order of v2 stays; the eight keys below change. **Rule:** a height threshold keeps the cells it selected in v2 and is labelled with its true value; a printed height or tangent is the true one. So every count and share is the v2 value, and every printed height is exactly 0.4 times the v2 value (in centimetres: 4 × the stored value).

| Key | v3 |
| --- | --- |
| `elevation_m` | land percentiles 0, 1, 10, 25, 50, 75, 90, 99, 100, each as `height_text` (two decimals) |
| `land_above_m` | labels `20:`, `200:`, `400:`, `600:`, `800:` for the stored thresholds 500, 5000, 10000, 15000, 20000 (v2's 50 to 2000 m); values unchanged |
| `max_step_m`, `step_p999_m` | `height_text` of the same stored step (a land difference is in land units) |
| `slope_over` | labels `15.6:` and `21.8:` (true degrees of tangents 0.28008 and 0.4, one decimal, constants of the report) for the same cells as v2's `35:` and `45:` (S2 ≥ 50205; S2 > 102400); values unchanged |
| `slope_p50_above_200m` (was `slope_p50_above_500m`) | the same cells (e ≥ 5000); the true tangent of the median S2: r = isqrt_u64(S2 × 10^8), T = (r + 400) div 800, printed as tan4 (T div 10^4, `.`, four digits) |
| `lowland_flat_share` | unchanged value; definition text: land below 40 m (e < 1000) flatter than a true tangent of 0.00348 (0.2°; S2 ≤ 7) |
| `pass_col_m` | `height_text` of the percentiles |
| `passes_walkable` | unchanged (its 35° is the relief limit of `walk_area`, 15.6° true) |

`depth_m` keeps metres1 (sea units). `tan4` elsewhere is unchanged. The true tangent of a cell is √S2 / 800 (0.4 × √S2 / 320): P1-00 10.3's "Cell slope" gains this sentence and the bounds stay (S2 < 2^33, S2 × 10^8 < 2^60).

Worked example (P1-00 10.3 example 1, its layer; v2 lines and v3 lines):

```
v2  elevation_m 0.1 0.1 0.2 0.2 0.3 40.0 70.0 90.0 90.0
v3  elevation_m 0.04 0.04 0.08 0.08 0.12 16.00 28.00 36.00 36.00
v2  land_above_m 50:0.1500 500:0.0000 1000:0.0000 1500:0.0000 2000:0.0000
v3  land_above_m 20:0.1500 200:0.0000 400:0.0000 600:0.0000 800:0.0000
v2  max_step_m 50.0          v3  max_step_m 20.00
v2  step_p999_m 50.0         v3  step_p999_m 20.00
v2  slope_over 35:0.4500 45:0.4500
v3  slope_over 15.6:0.4500 21.8:0.4500
v2  slope_p50_above_500m n/a v3  slope_p50_above_200m n/a
    lowland_flat_share 0.2000 (both)
    depth_m 5.0 5.0 5.0 (both)
```

Tangent vectors: S2 = 9216 gives r = 960000, T = 1200, `0.1200` (v2: `0.3000`); S2 = 50205 gives r = 2240647, T = 2801, `0.2801`.

P1-00 13's statistics in true metres: `elevation_m` p50 bands 16 to 120 m (target 24 to 80 m), p100 480 to 1120 m (target 600 to 1040 m at 512 and 1024).

## 8. Layer catalogue text (`worldgen/src/inspect/layer_catalogue.cpp`, P4-02)

### 8.1 Units and descriptions

- `elevation`: unit `"height units (4 cm above sea level, 10 cm below)"`; description `"Height of the ground above sea level; below 0 is ocean, above 0 is land, never 0. One unit is 4 cm on land and 10 cm at sea."`
- `water_depth`: unit `"height units of standing water"`; description `"Depth of standing water below the sea or the lake level: one unit is 10 cm at sea and 4 cm in a lake; 0 on land and river cells."`

### 8.2 Value texts

- `format_layer_value("elevation", v)` = `height_text(v) + " m"`, with `" (sea)"` appended when v < 0: 1234 → `"49.36 m"`, −125 → `"-12.5 m (sea)"`.
- New overload `format_layer_value(std::string_view name, std::int64_t v, std::uint8_t water)`: for `water_depth`, v = 0 → `"0 m (no standing water)"`; water 2 → metres2(4 v) + `" m deep"` (25 → `"1.00 m deep"`); otherwise tenths(v) + `" m deep"` (25 → `"2.5 m deep"`). For every other layer it equals the two-argument form.
- The two-argument form for `water_depth` (legends, no cell): v = 0 as above; otherwise `"<v> units deep"` (for example `"25 units deep"`).
- Hypsometric legend (`add_hypsometric_land`): labels `height_text(t) + " m"` for the stops: `0.00 m`, `20.00 m`, `80.00 m`, `200.00 m`, `400.00 m`, `600.00 m`, `800.00 m`, `1200.00 m`. Colours unchanged. The water overlay row `"ocean, 0 to 3000 m deep"` unchanged.

## 9. Amendments to other documents

| Document | Change |
| --- | --- |
| `docs/specs/p1-00-geography-overview.md` | 4: the two rows of 6.3 and a paragraph defining height units, relief metres and the tuning reading of 3.3; 7.7 (G7): "hand in height units (land units)"; 7.8 (G8) and 10.3: the relief tangent √S2 / 320 and the true tangent √S2 / 800; 10.2: the hypsometric stops in stored units, true metres in parentheses; 10.3: report v3 (section 7); 13: the converted bands; a revision note |
| `p1-01-elevation.md` | 3 and E9: the layer is in height units (E9's arithmetic unchanged); 4.2: the height fields are relief metres; 9.1: `saddle_dm`, `col_dm` in land units; a revision note |
| `p1-02-hydrology.md` | `water_depth` units (6.3) |
| `p1-03-climate.md` | 4: `lapse_c_per_km` per relief km (16.25 °C per true km); `rain_oro_mm` per unit of relief gradient |
| `p1-04-biomes.md`, `p1-05-resources-habitability.md`, `p1-06-regions.md` | their height, hand and slope fields are relief values (true = 0.4 ×), with the true values of 4.1 in the tuning tables |
| `p4-02-layer-catalogue.md` | section 8's texts |
| `docs/specs/schema.md` | version 20 row in the changelog; 2 (`schema_version` 20); 3 (layer catalogue); 6.2's column note |
| `docs/sample-world.md` (and the README's cut sample if it has the sentence) | "peaks near 2,000 m" becomes the true figure (0.4 × the sample's 0.39.0 `elevation_m` p100, near 800 m); the report excerpt at v3 |
| `docs/design/proposals.md` | entry "Mountain height at 0.4 (P1-07)" (written with this spec): design section 4's "falling 6.5 °C per kilometre of height, so alpine ground starts near 1,000 m" now reads 16.25 °C per kilometre and about 400 m (true); the pass cut cap of 500 m is 200 m; the walk limit is 15.6° true; the mechanism and the schema bump |

## 10. Tests and goldens

### 10.1 Goldens

- **Re-recorded:** `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` (whole-file SHA-256: `meta` and `user_version` changed); the expected world report texts of the CLI and inspect tests (`[meta]` and section 7); the sample world.
- **Unchanged, and the merge gate checks it:** every per-stage golden (`p1-01-elevation.txt` to `p1-06-regions.txt`, `p3-01` to `p3-07`, `p4-*`, `p5-*`, `fa-*`); a comment header that names a generator version may stay. `git diff main -- worldgen/tests/golden/` lists only the three files above and the new file of 10.2 (T1).
- `world-hashes.sh expect` passes after re-recording; `compare` across all presets passes as before.

### 10.2 Tests (the test writer, from this spec)

- **T1 identity** (new golden `worldgen/tests/golden/p1-07-identity.txt`, recorded **from 0.39.0 before the change** by the test writer: the `hash --detail` lines of `geo-seed-42-512` and `hist-span-2000-512` without the `meta` lines). A test in a new file (group `-other`, or the `-slow-other` entry for the 1024 case if added) generates both cases at 0.40.0 and compares: equal. This is the cell-by-cell statement of Q1: `height_mm` of every 0.40.0 land cell is exactly 0.4 × the 0.39.0 true height (40 e = 0.4 × 100 e) and every ocean cell is unchanged.
- **T2 units:** `height_mm` (1 → 40, 29990 → 1199600, −1 → −100, −3005 → −300500, 0 → 0); `water_depth_mm` (25 with water 2 → 1000, with 3 → 2500, 0 → 0); `height_text` (1234 → `49.36`, 1 → `0.04`, 29990 → `1199.60`, −125 → `-12.5`).
- **T3 catalogue:** the texts of 8.1 and 8.2, the legend labels, and the context overload equal to the two-argument form for every layer but `water_depth`.
- **T4 report v3:** the worked example and the tangent vectors of section 7 (update `p1_00_geography_reference.hpp`, `inspect_geography_test.cpp`, `inspect_geography_slope_test.cpp`, `inspect_report_test.cpp`); a property over seeds 0 to 9 at 512: every count and share of the eight keys equals the v2 computation on the same layers (the reference keeps a v2 function for this), every height equals 4 × the stored value in centimetres.
- **T5 schema:** `SCHEMA_VERSION` 20; a version 19 file is refused with the existing message; the empty world's page count unchanged (`db_writer_reader_test.cpp`, the schema tests of the history files).
- **References:** `p0_world_check.py` (schema 20) and every Python reference or C++ adapter that states the schema version (grep `schema_version`, `SCHEMA_VERSION`: `p3_engine`, `p3_conflict`, `p3_peoples`, `p4_*`, `p5_*`, `fa_*`) change only that constant; `p1_elevation_reference.py` and `p1_climate_reference.py` change only where they print report lines (v3). No reference algorithm changes.
- **Viewer:** the headless check's text expectation of 4.3 and the new `water_depth` vectors.

## 11. Acceptance (validation, on the merged branch against 0.39.0)

| Check | Target |
| --- | --- |
| Default seeds 0 to 99 at 1024: `hash --detail` without `meta` lines | identical to 0.39.0 in every world |
| The same worlds: `report --history` at both levels; territory hashes at years 0, E/2, E | identical |
| The 18 `world-hashes.sh` cases | detail lines identical but `meta`; `compare` across every preset passes |
| `report` of those worlds | v2 and v3 related by the rule of section 7 (counts equal, heights × 0.4 exactly) |
| Peaks | `elevation_m` p100 = 0.4 × the 0.39.0 value in every world; at 1024 within 612 to 1034 m expected |
| History targets (wars median, standing settlements, blocs, guild counts and so on) | unchanged exactly (no re-measurement needed) |

Tolerance 0 throughout. A single differing layer or table byte is a defect.

## 12. Determinism notes

Nothing in the output path changes. The new code is integer: `height_mm` (one multiply), `metres2` (div and mod), the report's tangent (`isqrt_u64` and integer division, S2 × 10^8 < 2^60). No floating point in `worldgen/`. The `gdext` conversions (dm to metres for meshes) are presentation, as now, and must use `height_mm` (or `HEIGHT_LAND_MM`, `HEIGHT_SEA_MM`) so the two-part unit has one definition.

## 13. Order of implementation

One branch from `main` after FA-04's merge; the generator engineer (library), the viewer engineer (4.3) and the test writer (section 10) work from this spec.

| Step | What | Who |
| --- | --- | --- |
| 0 | Record T1's golden from 0.39.0 (before any change) | test writer |
| 1 | `GENERATOR_VERSION` 0.40.0, `SCHEMA_VERSION` 20, `height_mm`, `water_depth_mm`, `height_text` | generator engineer |
| 2 | Report v3 (section 7); layer catalogue (section 8); comments in `src/stages/` and `src/geo/` that call a height above sea level "decimetres" | generator engineer |
| 3 | 2D viewer (4.3) | viewer engineer |
| 4 | Documents of section 9 | spec writer (stage specs), lead (sample, proposals status) |
| 5 | Re-record the goldens of 10.1; validation of section 11 | test writer, validation |

The determinism audit is short (no output-path change); the world critic is not needed (no world changes).

## 14. What the 3D track does after the merge

For the lead to pass on (`gdext/src/terrain/`, branch `v3d/*`):

1. Convert stored heights to metres with `height_mm` (land 0.04 m per unit, sea 0.1 m): `terrain_data.cpp` (the height field, about line 74; the hover's lake surface, about 251), `cover.cpp` (water level `e + d`, about line 336: both land units), `terrain_check.cpp` (about lines 95 and 132), markers and the levelled pads under places, and any river or lake carving.
2. Return the `--relief` default to 1. With the unit in the library, `--relief` becomes a pure extra exaggeration of the true surface (or is removed); the look Paul reviewed is `--relief 1` at 0.40.0.
3. Thresholds on stored values keep their numbers, so placement stays as reviewed: `detail.hpp` `REL_LO_DM`, `REL_HI_DM`, `WIDE_LO_DM`, `WIDE_HI_DM`; `ground.hpp` `ROCK_BAND_DM`; `species.hpp` `PLACE_*_DM`; `cover.hpp` `bracken_altitude_factor`; `vegetation.hpp` `elevation_dm`. Rename or comment them as height units (relief decimetres).
4. Slopes computed from the metre mesh (`cover.cpp` `slope_cm`, `texture_set.cpp` and `detail.cpp` `slope_pm`, the pick text's "slope %") now see the true, lower surface. Whether `--relief 0.4` fed them scaled or unscaled heights decides whether their thresholds keep or scale by 0.4: keep the result Paul reviewed.
5. The seeded ground detail and boulders of V3D-06 (`detail.*`, `boulders.*`): keep the amplitude Paul reviewed under `--relief 0.4` (in true metres).
6. Re-record the `gdext-terrain-check` expectations that print heights (T2 min and max, lake surface text) and `gdext/README.md`'s figures in decimetres.

## 15. If (a) is chosen instead

- E9 for land: `q = mul_div(h.raw, 4, 2^32)`; `pass.saddle_dm = mul_div(dh, 4, FINE_UNIT)`, `col_dm = mul_div(h7, 4, 2^32)`. E10 with the E10 values of 4.1. No schema change (units stay decimetres); report and catalogue unchanged but for the hypsometric stops, which would scale to 0, 200, 800, 2000, 4000, 6000, 8000, 12000 dm to keep the map's colours.
- The tuning of 4.1, column "under (a)"; `lapse_c_per_km`'s bound widened to fx(0, 40) (P1-03 4).
- Every golden re-recorded; every reference re-run; tolerances against 0.39.0 on seeds 0 to 99 at 1024: biome shares within 1 percentage point each, `land_below_0c` and the alpine share within 10% relative, passes identical (placed before E9), lakes and river sources within 5%, regions within 3%, `walk_share` within 2 points, wars median within 2, standing settlements within 5%, and every FA-stage target re-measured.

## 16. Open questions

| # | Question | Recommendation |
| --- | --- | --- |
| Q-P1-07-1 | The mechanism. (b) keeps every stored value and changes the unit above sea level, so the world is the one reviewed exactly (no cell moves) and the tuning files keep relief numbers (`mountain_height_m = 1900` makes 760 m peaks; field names keep `_m`). (a) stores true decimetres and rescales 32 tuning values, at the cost of rounding moves through hydrology, regions and every history, and a re-measurement of every target. | (b). The relief reading of the tuning is stated in P1-00 4 and the stage specs; a comment at the head of each tuning file waits for the next change that alters `content_hash` anyway. |
| Q-P1-07-2 | `walk_area` (and every rule built on it: settlement sites, region crossings, passes walkable) keeps its cells, so "walkable" now means a true slope of at most 15.6° (tangent 0.28) instead of 35°. The runtime's player will climb steeper ground than the world calls walkable. | Keep for now, as Q2 says; P6 (roads) and the runtime decide whether `walk_area` is a hard limit for the player or a planning layer for history and roads. |
