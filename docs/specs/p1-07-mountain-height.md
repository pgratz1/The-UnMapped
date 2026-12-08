# P1-07 Mountain height

Status: **r2, as built, 2026-12-08** (r1: draft for the lead's approval, 2026-12-07, written by the spec writer in the worktree `p1-07`). A change spec to phase P1 Geography, pulled ahead: it merges right after FA-04 Knightly orders (generator 0.39.0, schema 19). Generator **0.40.0**. **Schema 19 → 20** (the unit of a catalogued layer changes; no DDL change; section 6). World report format **v2 → v3** (the `[geography]` heights; section 7). History report format unchanged (v20); its text changes only in the `generator_version` line of `[settings]` (section 5).

Each stage spec stays the single source for its stage; section 9 lists the amendments this change makes to them.

**Revision note r2 (2026-12-08, as built).** Mechanism (b) is decided (Paul, 2026-12-07) and built; the text of mechanism (a) is reduced to a historical note (2.1, 15). Q-P1-07-1 and Q-P1-07-2 are decided (16). API names as built (3.2, 7). Lead ruling L-M1 on goldens that carry the generator or schema version (5, 10.1); L-M2: `height_text(0)` is `"0.0"` (8.2). Nineteen `world-hashes.sh` cases, not eighteen (11). The viewer change as built (4.3). The peak range corrected from the validation sweep (5, 11) and the acceptance results recorded (11.1). The audit's advisories A1 to A3 as open items (17). Section 9's amendments applied (9). Sources: `docs/reviews/p1-07-integration-notes.md`, `p1-07-tests-notes.md`, `p1-07-mountain-height-audit.md` (PASS), `p1-07-mountain-height-validation.md`.

## 0. Decisions

Paul, 2026-12-07, after many headset sessions with the 3D viewer's `--relief 0.4` (seed 42, map 1024), which draws every height above sea level at 0.4 times, linearly, with the sea floor and the shore unchanged:

- "mountains should be 40% of their current height".
- Q1, what 40% means: heights above sea level scale linearly by 0.4; the sea floor and the shore are unchanged. ("I agree on both recommendations")
- Q2, rules that read height: they are rescaled with it (temperature by height, snow line, tree line, slope thresholds for passes, rivers and walkable ground), so the world keeps its present snow and alpine share, biomes, rivers and regions: it stays the world Paul reviewed, only lower.
- Mechanism (b) of section 2 (Q-P1-07-1) and stored `walk_area` unchanged (Q-P1-07-2), both 2026-12-07 (section 16).
- Order: the stage merges right after FA-04 (0.39.0, schema 19), so it is generator 0.40.0. Once it is in, the 3D viewer's `--relief` default returns to 1 (the 3D track's change, section 14).

## 1. Purpose

Make every height above sea level in the world 0.4 times its 0.39.0 value, keep everything that depends on height (climate, biomes, rivers, lakes, passes, walkable ground, regions, the whole history) as Paul reviewed it, and make every consumer that turns a stored height into metres (report, layer catalogue, 2D viewer, 3D preview) show the lower world.

## 2. Mechanism

Every rule of the generator compares heights with heights, or heights and slopes with tuning constants. Scaling the heights and every height constant by the same factor leaves every comparison unchanged in exact arithmetic; the mechanisms differ in where the rounding falls.

### 2.1 (a) Scale the stored values at the end of the elevation stage (not chosen)

Historical note. (a) would have quantized land at 0.4 dm per stored unit in E9 and rescaled 32 tuning values downstream. The stored step would have stayed 1 dm, so neighbouring low cells would have merged, and hydrology, biomes, regions and nearly every history would have moved by rounding; every golden would have been re-recorded and every P3 to FA-04 target re-measured. Paul chose (b) on 2026-12-07.

### 2.2 (b) Keep the stored integers; change the unit above sea level (built)

The elevation stage, every later stage and every stored value stay as in 0.39.0. What changes is the meaning of a stored height: one unit above sea level is **4 cm** (0.4 of the former decimetre); one unit below sea level stays **1 dm** (section 3). All tuning values that read height or slope stay numerically the same and are re-read as *relief* values (section 3.3), which is exactly "rescale them with it" of Q2: in true units each is 0.4 times its former value (2.5 times for the lapse rate).

- **Bytes that change:** `meta.generator_version`, `meta.schema_version` and the file header's `user_version` (and so each world file's SHA-256). Nothing else: every layer blob and every table row but `meta` is byte-identical to 0.39.0 (`meta.content_hash` too, since no data file changes).
- **Text that changes:** the world report's header, `[meta]` and `[geography]` heights and height thresholds (section 7); the history report's `generator_version` line; the layer catalogue's units, descriptions, value texts and hypsometric legend labels (section 8); the 2D viewer's pass and `water_depth` hover text (4.3).
- **Precision lost:** none. A stored unit above sea level is now 4 cm, finer than before.
- **What breaks, and the fix:**
  1. The unit is two-part: 4 cm above sea level, 10 cm below. Every consumer that converts a stored height to metres must use the library's one conversion (3.2). On `elevation` the part follows from the sign of the value itself. No generator rule takes a difference across sea level (G8 and the composites read `max(e, 0)`; climate and G7 use a water surface that is 0 on the ocean), so no rule is affected.
  2. `water_depth` holds lake depths (land units) and ocean depths (sea units). Its unit follows from the cell's `water` value, not from the value: the value text needs the cell's water code (8.2).
  3. Five table columns named `_dm` hold heights above sea level in land units (`pass.saddle_dm`, `pass.col_dm`, `region.elev_mean_dm`, `region.elev_max_dm`, `region_border.low_dm`). They keep their names (6.2).
  4. Every tuning number for a height above sea level, in `game/data/worldgen/` and in the biome rules, is a relief value: `mountain_height_m = 1900` makes peaks of 760 m. The field names keep `_m`; the meaning is stated in P1-00 4 and the stage specs. The shipped data files are not edited in this stage (a comment would change `meta.content_hash` and so every world); the comment at the head of each affected file waits for the next change that alters `content_hash` anyway.
  5. The physical reading of some rules changes and is accepted by Q2: the lapse rate is 16.25 °C per true kilometre, alpine ground starts near 240 m instead of 600 m, `walk_area` marks ground up to a true slope of 15.6° (tangent 0.2801) as walkable instead of 35° (Q-P1-07-2).

### 2.3 Rejected alternatives

- **(c) One unit of 4 cm everywhere.** The sea floor and the shelf would also be 0.4 times as deep, against Q1.
- **(d) Lower the elevation tuning** (`mountain_height_m` 760 and so on) and regenerate: a new world; worse than (a).
- **(e) A `meta` key for the land unit.** Not needed: readers refuse a schema other than their own (P0-02), so a 0.39.0 world can never be read with the new unit; one library constant serves every consumer.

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

### 3.2 Library API (as built)

In `worldgen/include/worldgen/stages/elevation.hpp`, in a `namespace worldgen` block after the stage's `namespace worldgen::stages` (so the names are `worldgen::height_mm` and so on), integer only:

```cpp
inline constexpr std::int64_t HEIGHT_LAND_MM = 40;   // one stored unit above sea level
inline constexpr std::int64_t HEIGHT_SEA_MM  = 100;  // one stored unit below sea level
// e > 0 ? 40 e : 100 e (0 for 0). Exact for |e| < 2^56.
[[nodiscard]] constexpr std::int64_t height_mm(std::int64_t e) noexcept;
// w == 2 ? 40 d : 100 d (codes 0, 1, 3 use 100; d is 0 on codes 0 and 1).
[[nodiscard]] constexpr std::int64_t water_depth_mm(std::int64_t d, std::uint8_t w) noexcept;
```

The header holds `static_assert`s of T2's vectors. Neither function has a range check (audit A2, section 17).

In `worldgen/include/worldgen/inspect/layer_catalogue.hpp` (namespace `worldgen::inspect`):

```cpp
// e > 0: metres2 of the centimetres 4 e (1234 -> "49.36", 1 -> "0.04");
// e <= 0: one decimal of decimetres (-125 -> "-12.5", 0 -> "0.0"). Any int64.
[[nodiscard]] std::string height_text(std::int64_t e);
// Two-argument form (unchanged signature): elevation and every other layer; water_depth without context.
[[nodiscard]] std::string format_layer_value(std::string_view name, std::int64_t v);
// Context form (new): water_depth with the cell's water code; every other layer = the two-argument form.
[[nodiscard]] std::string format_layer_value(std::string_view name, std::int64_t v, std::uint8_t water);
```

`metres2(c)` for c centimetres ≥ 0: c div 100, `.`, c mod 100 with two digits. As built, `height_text` never forms 4 e (it divides e by 25 for the metres and works on the remainder, unsigned), so it is defined for every int64; the e ≤ 0 branch formats the magnitude unsigned, so `INT64_MIN` is safe. Every consumer that shows a stored height in metres (inspect, CLI, `gdext/`) calls these; no other code multiplies a stored height by 0.1.

`LayerSpec::scale` (10) and `display_unit` (`m`) of `elevation` and `water_depth` are unchanged (tests notes, reading 4); the texts go through the functions above.

### 3.3 Tuning values

Every tuning field that is a height above sea level, a height difference above sea level, or a slope (rise over run) is a relief value; true = 0.4 × value (a lapse rate: true = 2.5 × value per true km). Horizontal lengths (`*_m` of distances, `wavelength_m`, cell size 16 m) and ocean depths (`ocean_depth_m`) are true. Section 4.1 lists every field.

## 4. Readers of height

### 4.1 Generator: tuning and code constants

Every row is **unchanged** (stored values and constants are the same, so every comparison is the same); the last column is what each now means.

| File | Name | Value | Reads | True value at 0.40.0 |
| --- | --- | --- | --- | --- |
| `game/data/worldgen/elevation.toml` | `mountain_height_m`, `mountain_cover_height_m`, `lowland_height_m`, `hill_height_m`, `basin_amp_m`, `detail_amp_m`, `land_floor_m` (`relief_warp_amp_m` 150 is horizontal) | 1900, 700, 160, 90, 12, 6, 0.1 | E5 to E7 | 760, 280, 64, 36, 4.8, 2.4 m; floor 0.04 m |
| same | `talus_slope`, `final_talus_slope`, `erosion_*`, `fill_slope_dm`, every `pass_*` height, cut and grade (`pass_saddle_rise_m`, `pass_body_m`, `pass_basin_depth_m`, `pass_barrier_m`, `pass_col_tarn_m`, `pass_min_col_m`, `pass_saddle_max_m`, `pass_max_cut_m` 500, `pass_peak_rise_m`, `pass_grade`, `pass_walk_grade`, `pass_drain_step_m`) | as shipped | E6.5 to E10 | 0.4 × each; the cut cap is 200 m |
| same | `lake_min_depth_m`, `fill_detail_m` | 2, 3 | E10 | 0.8, 1.2 m |
| same | `ocean_depth_m` | 300 | E5.3 | 300 m (sea unit) |
| `game/data/worldgen/hydrology.toml` | none reads height | | | |
| `game/data/worldgen/climate.toml` | `lapse_c_per_km` | 6.5 | C2 temperature | 16.25 °C per true km |
| same | `rain_oro_mm` | 2500 | C4 orographic | 6250 mm per unit of true gradient |
| `game/data/biomes/*.toml` rules | `elev_min_m` | alpine 600; heath, highland_moor 300; others 0 | B4 | 240, 120 m |
| same | `elev_max_m` | fen, marsh 200; wet_woodland 300; others 3000 (sentinel) | B4 | 80, 120 m |
| same | `slope_max` | fen, marsh 0.05; others 100 (sentinel) | B4 via G8 | 0.02 |
| same | `hand_max_m` | fen 3, marsh 1, wet_woodland 5; others 3000 (sentinel) | B4 via G7 | 1.2, 0.4, 2 m |
| `game/data/worldgen/biomes.toml` | `wet_hand_m` | 5 | B2c | 2 m |
| `game/data/worldgen/resources.toml` | `fert_slope_lo`, `_hi`; `hab_slope_lo`, `_hi` | 0.18, 0.47 | fertility, habitability | 0.072, 0.188 |
| same | `timber_slope_lo`, `_hi` | 0.7, 1.4 | timber | 0.28, 0.56 |
| same | `ore_slope_lo`, `_hi` (`ore_slope_base` is a weight) | 0.3, 1.0 | ore | 0.12, 0.4 |
| same | `walk_slope_max` | 0.7002 | `walk_area` (G8 and the step limit 160 × t) | 0.28008 (15.6°) |
| same | `ore_elev_lo_m`, `ore_elev_hi_m` | 100, 600 | ore ramp | 40, 240 m |
| same | `alluvial_hand_m`, `hab_flood_hand_m` | 5, 0.5 | G7 ramps | 2, 0.2 m |
| `game/data/worldgen/regions.toml` | `hand_ref_m` | 25 | crossing cost factor | 10 m |
| same | `name_traits.high_mean_m` | 400 | name trait `high` | 160 m |
| same | `river_cost_m`, `ore_reach_m`, `seed_*_m` | | horizontal | unchanged |
| `game/data/races/*.toml` | `cell_weights.height` | dwarf 600 | P3-05 6.2: a ratio to `region.elev_max_dm` | scale-free |
| `worldgen/src/history/` | `height_cell` (monsters) compares heights only; no other file reads height | | | unchanged |
| `worldgen/src/stages/*.cpp`, `src/geo/` | G7 hand, G8 `slope_s2_limit` (320 × t), `walk_limits` (160 × t), biome `10 × elev_m`, regions `10 × hand_ref_m`, `10 × high_mean_m` | | | unchanged; comments that called a height above sea level "decimetres" say "relief decimetres" (comment-only hunks, audit) |

### 4.2 Inspection and the command line

| File | What | Change |
| --- | --- | --- |
| `worldgen/src/inspect/geography.cpp` | `[geography]` keys `elevation_m`, `land_above_m`, `max_step_m`, `step_p999_m`, `slope_over`, `slope_p50_above_500m` → `_200m`, `pass_col_m` (`lowland_flat_share`: definition text only) | section 7 (report v3). `depth_m`, `temp_offset_c` and every other key unchanged. A `static_assert` ties the `land_above_m` labels to the stored thresholds |
| `worldgen/src/inspect/layer_catalogue.cpp` | units and descriptions of `elevation`, `water_depth`; value texts; hypsometric legend labels | section 8 |
| `worldgen/src/inspect/render.cpp` and the composites | palettes and hillshade on stored values | **unchanged**: every pixel identical. The 2D shading is a 2.5 times vertical exaggeration of the true surface and the colour stops sit at 0, 20, 80, 200, 400, 600, 800, 1200 true metres; both are presentation |
| `worldgen/src/inspect/markers.cpp` | reads `saddle_dm`, `col_dm` | values unchanged |
| history report, browser, timeline, territory | no height in text | unchanged |
| `tools/worldgen-cli` | | unchanged |

### 4.3 2D viewer (`gdext/src/viewer/`, as built)

| Where | Change |
| --- | --- |
| `ViewerModel::describe_cell` (`viewer_model.cpp`) | the hover text. For the layer `water_depth` it reads the cell's `water` value and calls the context form of `format_layer_value`; every other layer, and `water_depth` when the `water` layer is absent, uses the two-argument form. A composite's hover shows the elevation only (its value layer is `elevation`) |
| `WorldLayer::get_cell_text`, `ViewerModel::get_cell_text` | unchanged: they return the raw stored value as text (the spec's r1 placed the conversion here; it is in `describe_cell` instead) |
| pass hover (`viewer_model.cpp`) | `height_text(col_dm) + " m"` |
| `viewer_check.cpp` | `format_layer_value("elevation", 1234) == "49.36 m"`; `("water_depth", 25, 2) == "1.00 m deep"`, `(25, 3) == "2.5 m deep"` |

The headless check's pixel comparisons and check worlds are unchanged.

### 4.4 3D preview (`gdext/src/terrain/`, the 3D track; not this stage)

Listed in section 14.

## 5. Outputs: what changes and what stays

| Output | At 0.40.0 against 0.39.0 |
| --- | --- |
| Every layer blob (19 layers) | byte-identical |
| Every table but `meta` (geography and history) | byte-identical |
| `meta` | `generator_version` 0.40.0, `schema_version` 20; every other key identical (`content_hash` included) |
| SQLite header `user_version` | 20 |
| `hash --detail` | identical but for the `file` and `table meta` lines (the `schema` line hashes the DDL, unchanged) |
| `report` | header `# worldgen report v3`; the two `[meta]` lines; the `[geography]` keys of section 7 |
| `report --history` (both levels) | identical but for the `generator_version` line of `[settings]` (r1 said byte-identical; corrected) |
| `render` (every layer and composite), territory and marker PNGs | byte-identical |
| Peak heights | true maximum ≤ 1199.6 m (land ≤ 29990 units); every world's p100 is exactly 0.4 × its 0.39.0 value. Measured over default seeds 0 to 99 at 1024: **566.32 to 1033.60 m** (0.39.0: 1415.8 to 2584.0 rm; seed 77 is the lowest, seed 0 is 611.84 m). r1 expected 612 to 1034 m from P1-00 13's older band of 1530 to 2584 rm, whose lower end the 100-world sweep goes below |

Since nothing but `meta` changes, every statistic of every stage (biome shares, `land_below_0c`, alpine share, passes, lakes, river sources, regions, every history target) is unchanged exactly.

## 6. Schema and formats

### 6.1 Schema version 20

Changing the units of a catalogued layer needs a bump (P1-00 4 rule 3, `schema.md` 3): `SCHEMA_VERSION` 19 → 20 with generator 0.40.0, no DDL change (precedent: schema 13). `meta.schema_version` and `user_version` 20; readers refuse any other `user_version`, 19 included, with the existing message (`reader.cpp`); the empty world's page count is unchanged. Proposals entry "Mountain height at 0.4 (P1-07)".

### 6.2 Columns

No column is renamed. `schema.md` 1 gains: "A height column (`pass.saddle_dm`, `pass.col_dm`, `region.elev_mean_dm`, `region.elev_max_dm`, `region_border.low_dm`) holds height units (P1-07 3.1; land units, 4 cm, for every such column, whose values are ≥ 0 in a generated world; a negative value would be in sea units). The suffix `_dm` names the stored unit of schema 19 and earlier."

### 6.3 Layer catalogue (`schema.md` 3, P1-00 4)

| Layer | Units, from schema 20 |
| --- | --- |
| `elevation` | height units: 4 cm above sea level (relief decimetres), 10 cm below; < 0 ocean, > 0 land, never 0 |
| `water_depth` | depth of standing water in height units: 4 cm on lake cells (`water` 2), 10 cm on ocean cells (`water` 3); 0 on land and river cells |

Ranges and special values unchanged.

## 7. World report v3: `[geography]`

Header `# worldgen report v3` (`REPORT_HEADER_V3` in `worldgen/inspect/report.hpp`). Every key and line order of v2 stays but for the renamed key below. **Rule:** a height threshold keeps the cells it selected in v2 and is labelled with its true value; a printed height or tangent is the true one. So every count and share is the v2 value, and every printed height is exactly 0.4 times the v2 value (in centimetres: 4 × the stored value).

| Key | v3 |
| --- | --- |
| `elevation_m` | land percentiles 0, 1, 10, 25, 50, 75, 90, 99, 100, each as `height_text` |
| `land_above_m` | labels `20:`, `200:`, `400:`, `600:`, `800:` for the stored thresholds 500, 5000, 10000, 15000, 20000 (v2's 50 to 2000 m); values unchanged |
| `max_step_m`, `step_p999_m` | `height_text` of the same stored step |
| `slope_over` | labels `15.6:` and `21.8:` (`SLOPE_TRUE_LABEL_35`, `SLOPE_TRUE_LABEL_45` in `worldgen/inspect/geography.hpp`: string constants, not computed) for the same cells as v2's `35:` and `45:` (S2 ≥ 50205; S2 > 102400); values unchanged |
| `slope_p50_above_200m` (was `slope_p50_above_500m`) | the same cells (e ≥ `SLOPE_HIGH_DM` 5000); `true_tan4` of the median S2: r = isqrt_u64(S2 × 10^8), T = (r + 400) div 800, printed as tan4 prints T |
| `lowland_flat_share` | unchanged value; definition text: land below 40 m (e < `SLOPE_LOWLAND_DM` 1000) flatter than a true tangent of 0.00348 (0.2°; S2 ≤ 7) |
| `pass_col_m` | `height_text` of the percentiles |
| `passes_walkable` | unchanged (its 35° is the relief limit of `walk_area`, 15.6° true) |

`depth_m` keeps metres1 (sea units). The v2 functions stay in `geography.hpp` for comparisons: `tan4` (the relief tangent √S2 / 320) and `slope_p50_above_500m` (no longer printed); the v3 ones are `true_tan4` and `slope_p50_above_200m`. The true tangent of a cell is √S2 / 800 (0.4 × √S2 / 320).

**Bounds (audit A1).** `true_tan4`, `tan4` and the slope comparisons admit S2 < 2^34 (FatalError otherwise), so S2 × 10^8 < 1.72 × 10^18 < 2^61; G8 guarantees S2 < 2^33 on any grid, which gives S2 × 10^8 < 2^60. Both statements hold as built: 2^34 is the function's guard, 2^33 the bound on real input. r1 stated only the second.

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

Tangent vectors: S2 = 9216 gives r = 960000, T = 1200, `0.1200` (v2: `0.3000`); S2 = 50205 gives r = 2240647, T = 2801, `0.2801` (50205 is not a sum of two squares, so this vector is checked on the reference only).

P1-00 13's statistics in true metres: `elevation_m` p50 bands 16 to 120 m (target 24 to 80 m), p100 480 to 1120 m (target 600 to 1040 m at 512 and 1024). At 1024 the 100-world sweep's p100 (566.32 to 1033.60 m) is inside the bound and goes below the target only by the same worlds that went below 1500 rm at 0.39.0.

## 8. Layer catalogue text (`worldgen/src/inspect/layer_catalogue.cpp`, P4-02)

### 8.1 Units and descriptions

- `elevation`: unit `"height units (4 cm above sea level, 10 cm below)"`; description `"Height of the ground above sea level; below 0 is ocean, above 0 is land, never 0. One unit is 4 cm on land and 10 cm at sea."`
- `water_depth`: unit `"height units of standing water"`; description `"Depth of standing water below the sea or the lake level: one unit is 10 cm at sea and 4 cm in a lake; 0 on land and river cells."`

### 8.2 Value texts

- `format_layer_value("elevation", v)` = `height_text(v) + " m"`, with `" (sea)"` appended when v < 0: 1234 → `"49.36 m"`, −125 → `"-12.5 m (sea)"`, 0 → `"0.0 m"`.
- Context form `format_layer_value(name, v, water)`: for `water_depth`, v = 0 → `"0 m (no standing water)"`; water 2 → metres2(4 v) + `" m deep"` (25 → `"1.00 m deep"`); any other code tenths(v) + `" m deep"` (25 → `"2.5 m deep"`; codes 0 and 1 with d ≠ 0, which no generated world has, read as sea units: 15 → `"1.5 m deep"`). For every other layer it equals the two-argument form.
- Two-argument form for `water_depth` (legends, no cell): v = 0 as above; otherwise `"<v> units deep"` (`"25 units deep"`). Viewer text only (audit A3, section 17).
- Hypsometric legend (`add_hypsometric_land`): labels `height_text(t) + " m"` for the stops: **`0.0 m`** (lead ruling L-M2: `height_text(0)` is `"0.0"` by 3.2's e ≤ 0 branch; r1's list said `0.00 m`), `20.00 m`, `80.00 m`, `200.00 m`, `400.00 m`, `600.00 m`, `800.00 m`, `1200.00 m`. Colours unchanged. The water overlay row `"ocean, 0 to 3000 m deep"` and the ocean stop rows unchanged (sea units).

## 9. Amendments to other documents

Applied 2026-12-08 with this revision, each as a dated amendment note in the document's own style, except where the last column says otherwise.

| Document | Change | Status |
| --- | --- | --- |
| `docs/specs/p1-00-geography-overview.md` | 4: the two rows of 6.3 and a paragraph defining height units, relief metres and the tuning reading of 3.3; 7.7 (G7): hand in height units; 7.8 (G8) and 10.3: the relief tangent √S2 / 320 and the true tangent √S2 / 800; 10.2: the hypsometric stops in stored units, true metres in parentheses; 10.3: report v3 (section 7); 13: the converted bands | applied: catalogue rows edited, appendix C item 25, status line |
| `p1-01-elevation.md` | 3 and E9: the layer is in height units (E9's arithmetic unchanged); 4.2: the height fields are relief metres; 9.1: `saddle_dm`, `col_dm` in land units | applied: section 13 |
| `p1-02-hydrology.md` | `water_depth` units | applied: section 12 |
| `p1-03-climate.md` | 4: `lapse_c_per_km` per relief km (16.25 °C per true km); `rain_oro_mm` per unit of relief gradient | applied: section 13 |
| `p1-04-biomes.md`, `p1-05-resources-habitability.md`, `p1-06-regions.md` | their height, hand and slope fields are relief values (true = 0.4 ×), with the true values of 4.1 | applied: P1-04 appendix C, P1-05 section 14, P1-06 section 18 |
| `p4-02-layer-catalogue.md` | section 8's texts | applied: revision note r4 |
| `docs/specs/schema.md` | version 20 in the header and the changelog; 1 (DDL heading and 6.2's column note); 2 (`schema_version` 20); 3 (layer catalogue) | applied |
| `docs/sample-world.md` | the sentence "peaks near 2,000 m" becomes "peaks near 800 m" (the sample's p100 is 792.12 m); its blocks were already regenerated at 0.40.0 and v3 | applied. The README has no such sentence |
| `docs/design/proposals.md` | entry "Mountain height at 0.4 (P1-07)" | written with r1; its status (decided, built) is the lead's |

## 10. Tests and goldens

### 10.1 Goldens (as built; lead ruling L-M1)

- **Re-recorded by validation:** `p0-worlds.txt` (8 lines), `p1-worlds.txt` (4), `p3-worlds.txt` (7): whole-file SHA-256 (`meta` and `user_version` changed); the no-data world hashes in `db_determinism_test.cpp` (five empty cases) and `stages_pipeline_test.cpp` (`empty-seed-0`, the test pattern at 1, 2 and 5 threads); the expected world report texts of the CLI and inspect tests (`[meta]` and section 7).
- **L-M1 (replaces r1's "every per-stage golden unchanged").** The history report prints `generator_version` in `[settings]`, and fixture worlds carry the generator and schema versions in `meta`, so a golden that holds a `table meta` line or a whole-report hash is re-recorded at 0.40.0, as at every version bump: from its Python reference only, with only the version and schema constants changed (`p3_report_reference.py`: `STAMP_040`, `stamp_version()`, `stamp_schema()`, the 0.39.0 rules unchanged; `p4_timeline_reference.py` takes the same stamps). **Gate:** in `git diff` of `worldgen/tests/golden/` every changed line is a `table meta` line, a report hash line or a header comment naming the version; no layer, other table, event, stats or dump line differs (checked by the audit: 68 `table meta` lines, 48 pairs of report hashes, 2 header lines). Re-recorded: `p3-07-report.txt` (119 lines: 87 report hashes, 31 fixture `table meta` lines, the header), `p4-01-timeline.txt` (32 `table meta` lines), `p4-04-markers.txt` (1), `p4-05-browser.txt` (1). The headers of the markers and browser goldens still name 0.39.0 (their reference prints `--version`). C++ whole-report literals from the reference (`history_report_v3_test.cpp`, the h12-v3 claim-note hashes) were updated the same way.
- **New:** `worldgen/tests/golden/p1-07-identity.txt` (T1), recorded **from 0.39.0 before the change** by the test writer with the FA-04 build (`worldgen-cli 0.39.0 schema 19`, `--data` the shipped data): `generate --seed 42 --map-size 512` and `--seed 7 --map-size 512 --history-span 2000`, then `hash --detail`, the lines `file` and `table meta` dropped, each line prefixed with the case name (60 of 62 lines per world).
- Every other per-stage golden is unchanged. `world-hashes.sh expect` passes after re-recording; `compare` across all presets passes as before.

### 10.2 Tests (as built)

- **T1 identity:** `tools/worldgen-cli/tests/cli_p1_07_identity_test.cpp` (entry `worldgen-cli-tests-other`) generates both cases at 0.40.0 with the arguments of `world-hashes.sh` and compares every `hash --detail` line but `file` and `table meta` with the golden: equal; `meta` holds 0.40.0, 20 and the shipped content hash. This is the cell-by-cell statement of Q1.
- **T2 units:** `height_mm` (1 → 40, 29990 → 1199600, −1 → −100, −3005 → −300500, 0 → 0); `water_depth_mm` (25 with water 2 → 1000, with 3 → 2500, 0 → 0); `height_text` (1234 → `49.36`, 1 → `0.04`, 29990 → `1199.60`, −125 → `-12.5`, 0 → `0.0`).
- **T3 catalogue:** the texts of 8.1 and 8.2, the legend labels, and the context form equal to the two-argument form for every layer but `water_depth`.
- **T4 report v3:** the worked example and the tangent vectors of section 7 (`p1_00_geography_reference.hpp` with `eight_keys(..., version)`, `inspect_geography_test.cpp`, `inspect_geography_slope_test.cpp`, `inspect_report_test.cpp`, `stages_elevation_passes_test.cpp`); a property over seeds 0 to 9 at 512 with `--until elevation`: every count and share of the eight keys equals the v2 computation on the same layers, every height equals 4 × the stored value in centimetres.
- **T5 schema:** `SCHEMA_VERSION` 20; a version 19 file and a version 21 file are refused with the existing message; the empty world's page count unchanged.
- T2 to T5 are in `worldgen/tests/p1_07_mountain_height_test.cpp` (entry `worldgen-tests-other`).
- **References:** `p0_world_check.py` (schema 20, 0.40.0, header v3); every Python reference or C++ adapter that states the schema or generator version changes only that constant (`fa_04_orders_reference.py`: `SCHEMA = 20`); `p1_elevation_reference.py` prints pass lines at v3 (`report_pass_lines(..., version=3)`, v2 kept). `p1_climate_reference.py` is unchanged: its keys are not among section 7's. No reference algorithm changes.
- **Viewer:** the headless check's text expectations of 4.3.

## 11. Acceptance

### 11.1 Results (validation, 2026-12-08, against the 0.39.0 FA-04 build, same `--data`)

| Check | Result |
| --- | --- |
| Five Linux presets (gcc and clang, release and debug, asan): build, `ctest` | 117 of 117 each; slow suite 34 of 34; lint 0 findings |
| `world-hashes.sh` (nineteen cases; r1 said eighteen): `expect` on each preset, `compare` across the five | pass; all 19 cases identical (detail, report, both history reports, territory) |
| The 19 cases against 0.39.0 (`linux-gcc-release`), filters as below | 82 files, 0 differences |
| Default seeds 0 to 99 at 1024: `hash --detail` without `file` and `table meta` | identical in 100 of 100 |
| The same: `report --history` summary and full without `generator_version` | identical in 100 of 100 |
| The same: territory PNG hashes at years 0, 3000, 6000 | identical in 100 of 100 |
| The same: `report` outside the header, `[meta]` and section 7's keys | identical in 100 of 100 |
| Section 7's rule on seeds 0 to 9: counts and shares equal, heights and `slope_p50_above_200m` exactly 0.4 times | pass |
| `elevation_m` p100 = 0.4 × the 0.39.0 value | exact in 100 of 100; range 566.32 to 1033.60 m (section 5) |
| History targets | unchanged exactly (no re-measurement) |
| Processor time, seed 0 at 1024, `linux-gcc-release`, mean of 3 | 0.39.0 26.03 s, 0.40.0 26.34 s (+1.2%) |

MSVC is covered by CI's `compare-hashes`, not locally.

### 11.2 Targets (tolerance 0 throughout; a single differing layer or table byte is a defect)

As r1, with "the 19 `world-hashes.sh` cases" and the peak expectation of section 5 in place of r1's "612 to 1034 m".

## 12. Determinism notes

Nothing in the output path changes: `height_mm`, `water_depth_mm`, `HEIGHT_LAND_MM` and `HEIGHT_SEA_MM` have no caller in `worldgen/src` or `tools/worldgen-cli` (only `static_assert`s), and the stage files changed are comments only. The new code is integer: `height_mm` (one multiply), `height_text` (unsigned div and mod), `true_tan4` (`isqrt_u64` and unsigned integer division). No floating point in `worldgen/`. The `gdext` conversions (dm to metres for meshes) are presentation, as now, and must use `height_mm` (or `HEIGHT_LAND_MM`, `HEIGHT_SEA_MM`) so the two-part unit has one definition. The determinism audit passed with no defect.

## 13. Order of implementation (as done)

Test writer recorded T1's golden from 0.39.0 and wrote the tests (`p1/07-tests`); generator engineer the library; viewer engineer 4.3 (`p1/07-viewer`); lead the integration with L-M1 and L-M2; determinism audit (PASS); validation; spec writer this revision and section 9. The world critic was not needed (no world changes).

## 14. What the 3D track does after the merge

For the lead to pass on (`gdext/src/terrain/`, branch `v3d/*`):

1. Convert stored heights to metres with `height_mm` (land 0.04 m per unit, sea 0.1 m): `terrain_data.cpp` (the height field; the hover's lake surface), `cover.cpp` (water level `e + d`: both land units), `terrain_check.cpp`, markers and the levelled pads under places, and any river or lake carving.
2. Return the `--relief` default to 1. With the unit in the library, `--relief` becomes a pure extra exaggeration of the true surface (or is removed); the look Paul reviewed is `--relief 1` at 0.40.0.
3. Thresholds on stored values keep their numbers, so placement stays as reviewed: `detail.hpp` `REL_LO_DM`, `REL_HI_DM`, `WIDE_LO_DM`, `WIDE_HI_DM`; `ground.hpp` `ROCK_BAND_DM`; `species.hpp` `PLACE_*_DM`; `cover.hpp` `bracken_altitude_factor`; `vegetation.hpp` `elevation_dm`. Rename or comment them as height units (relief decimetres).
4. Slopes computed from the metre mesh (`cover.cpp` `slope_cm`, `texture_set.cpp` and `detail.cpp` `slope_pm`, the pick text's "slope %") now see the true, lower surface. Whether `--relief 0.4` fed them scaled or unscaled heights decides whether their thresholds keep or scale by 0.4: keep the result Paul reviewed.
5. The seeded ground detail and boulders of V3D-06 (`detail.*`, `boulders.*`): keep the amplitude Paul reviewed under `--relief 0.4` (in true metres).
6. Re-record the `gdext-terrain-check` expectations that print heights and `gdext/README.md`'s figures in decimetres.

## 15. Mechanism (a)

Not chosen (2.1). r1's specification of (a) (the E9 and pass-column quantization, the "under (a)" tuning column, the widened `lapse_c_per_km` bound and the tolerances against 0.39.0) is in the r1 text in the repository history.

## 16. Decisions on r1's open questions

| # | Question | Decision |
| --- | --- | --- |
| Q-P1-07-1 | The mechanism | **(b)** (Paul, 2026-12-07), as built. The relief reading of the tuning is stated in P1-00 4 and the stage specs; a comment at the head of each tuning file waits for the next change that alters `content_hash` anyway |
| Q-P1-07-2 | `walk_area` after the change | **Stored `walk_area` unchanged** (Paul, 2026-12-07): it keeps its cells, so in the world file "walkable" means a true slope of at most 15.6° (tangent 0.28). The runtime decides what the character can walk from the true slope; `walk_area` stays the planning layer of history, regions and (P6) roads |

## 17. Open items (audit advisories, `docs/reviews/p1-07-mountain-height-audit.md`)

| # | Item | Status |
| --- | --- | --- |
| A1 | `true_tan4`'s guard is S2 < 2^34, r1 said S2 × 10^8 < 2^60 (S2 < 2^33) | text aligned in section 7 (both right as built); the comment in `geography.hpp` already states 2^34; nothing more to do |
| A2 | `height_mm` and `water_depth_mm` are `noexcept` with no range check; exact for \|e\| < 2^56, all present inputs are i16 | open: if `gdext/` or P6 passes a derived int64 (sums, squared terms), add a guard or narrow the parameter to `int32_t` |
| A3 | the two-argument `format_layer_value("water_depth", v)` prints `<v> units deep`, a text without a unit | open, viewer only (not in `report`, `hash` or any golden): no report line may use it; a cell's text uses the context form |
