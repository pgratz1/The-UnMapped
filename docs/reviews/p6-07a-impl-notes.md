# P6-07a rock character: implementation notes

Generator engineer, branch `p6/07a-impl`, from spec `docs/specs/p6-07a-rock-character.md` r1 (sections 3 to 14).
Generator 0.53.0, schema 29, world report v12, history report v23 unchanged, 168 streams.

## Files

- `worldgen/include/worldgen/derive/rock.hpp`, `worldgen/src/derive/rock.cpp`: constants and codes, the 59 fields
  (`rock_fields`, `rock_field`, `set_rock_field`, `rock_meta_key`), `rock_shares_problem`, `rock_tuning_from`,
  `rock_tuning_from_meta`, the shape (`rock_div`, `rock_mod`, `rock_lattice`, `rock_smooth`, `rock_blend`,
  `rock_warp_node`, `rock_warp`, `rock_site`, `rock_nearest`, `rock_field_district`), the class `RockGeometry`
  (sites, warp nodes and the s table precomputed), `rock_layer` (row blocks, then `rock_speckle`) and the stage
  `stages::run_rock`.
- `worldgen/src/derive/rock_draw.cpp`: `rock_cells_mask`, `rock_mid_rank`, `rock_pick`, `rock_density`,
  `rock_districts` (6.1 to 7).
- `worldgen/src/derive/rock_checks.cpp`: `rock_tables_problem`, RK0 to RK6.
- `worldgen/include/worldgen/stages/rock.hpp`; `stage.hpp`, `stage.cpp` (stage 14 `rock`, `StageContext::write_rock_district`).
- `worldgen/src/data/kinds_rock.cpp`, `kinds.cpp`, `data/schema.hpp`: the tuning id `derive.rock`, 59 required
  integer fields, data check `rock_shares`.
- `worldgen/include/worldgen/db/schema.hpp` (schema 29, `DDL_ROCK_DISTRICT` last of 55 statements), `writer.hpp`,
  `writer.cpp`, `writer_state.hpp`, `reader.hpp`, `rows.cpp` (`RockDistrictTableRow`, `write_rock_district`,
  `read_rock_district_rows`).
- `worldgen/include/worldgen/core/streams.hpp`: streams 166 to 168.
- `worldgen/include/worldgen/inspect/rock_index.hpp`, `src/inspect/rock_index.cpp`: `RockIndex`, the words, the
  district text, the colours and `render_rock_composite`; `src/inspect/rock_report.cpp`: `rock_section`.
- `report.hpp`, `report.cpp` (header v12, `[rock]` last), `render.hpp`, `render.cpp` (composites 3 and 4),
  `layer_catalogue.cpp` (entry 20, value text, legends, descriptions, availability), `tools/worldgen-cli/cli.cpp`.
- `game/data/derive/rock.toml`, copied to the test data roots that hold a full `derive/` folder (`routes`, `marks`,
  `sites`, `geo`, `geo-small`, `ferry`); the overlay roots (no `marks.toml`) are left alone.
- `docs/specs/schema.md`: version 29, section 1.2 with the DDL of versions 24 to 26 and 29 and the codes of
  `rock_district`, changelog rows 24, 25, 26 and 29, the layer row.
- Viewer: `gdext/src/world_layer.*` (`CompositeLayers::rock`), `viewer_model.*` (`rock_` loaded through
  `RockIndex::load`, `describe_rock`, the hover part, `rock_index()`), `viewer_check_rock.*` (RC0, RC1),
  `viewer_check.*`, `viewer_screen.*` (`--expect-rock`), `gdext/CMakeLists.txt`, `gdext/cmake/headless_check.cmake`
  (renders `rock` and `rock_type` when the world has the layer; six composites on a real world; `--expect-rock` on
  seed 90).
- `worldgen/tests/p6_07a_engineer_test.cpp` (new, `worldgen-tests-other`): the arithmetic of 5.1, 5.4, 6.2 to 6.4,
  the 3 x 3 rule against all sites, `RockGeometry` against the plain field, thread counts, the speckle pass, the
  field table and `rock_shares`.

## Readings

1. **RK1 with a wrong `rock.lattice`**: reported as `r<first id> is out of place`; a missing row as `r<count + 1> is
   out of place`.
2. **RK3 on a layer of the wrong type or size**: `layer has a bad value at (0, 0)`.
3. **RK5 speckle count**: `rock.speckle_cells is <x>, the field gives <y>`; **RK6 floor count**: `rock.floor_applied
   is <x>, the rules give <y>`. The spec gives no text for these two.
4. **Missing input layers** (elevation, water or ore) in a world that ran `rock`: `the world has no usable layers
   elevation, water and ore`.
5. **Meta tuning at load**: `RockIndex::load` also runs `rock_shares_problem` on the meta tuning and returns
   `meta_value_invalid` when it fails (a tuning the data check would refuse).
6. **Legend swatch** of `district border`: grey (143, 143, 143); the spec names the row but not its colour.
7. **Availability** of the two composites keys on the layers `rock_district` and `water` (the row check runs at
   render time through `RockIndex::load`).
8. **The viewer** draws both rock composites by cell at every zoom (no smooth map: the smooth map omits the borders
   that the composite darkens). The hover appends `; rock: <text>` after every other part, land marks included;
   check H6 was extended to expect it.
9. **`RockIndex`** has three accessors beyond spec 10: `tuning()`, `speckle_cells()` and `floor_applied()` (the report
   and the viewer check use them).
10. **Tint on rivers**: river cells are land (`water` 1), so the tint and border darkening cover the map's river
   colour too, as 14.2 says.

## Deviations

None in world bytes or in the rules of 5 to 7.

## Spec gap: fragments (RC3)

The speckle pass of 5.3 cleans a cell only when its four neighbours hold one other district. The warp also leaves
single cells at a corner of two or three other districts (seed 0: five such cells, each 1 cell beside its district's
main piece of 1,100 to 1,900 cells; no larger fragment seen). These are what `pieces_extra` counts, so RC3 misses (median
5, at most 11, bound 0 and 5). Spec 21 item 2 already names the remedy: a pass that gives a single-cell piece to the
district holding most of its four neighbours (ties to the smaller id) would bring the count to 0 without changing the
field. Not built, for the lead to decide.

## Identity (RC2) and determinism

Seeds 0 to 19 at 1024: `linux-gcc-release` (3 threads), `linux-clang-debug` (2 threads) and `linux-gcc-release` with
`--threads 1` give byte-identical files (20 of 20). Against 0.52.0 (`p6-07b-val` build, the same data root without
`rock.toml`), `hash --detail` differs only in `file`, `schema`, `table meta`, `table layer`, `layer rock_district` and
`table rock_district` on every seed (RC2 allows the whole-table line of `layer`).

## Measures (section 17; seeds 0 to 99 at 1024, from the reports and the tables, script
`~/.cache/the-unmapped/out/p6-07a/impl/measure.py`)

| # | Measure | Bound | Result |
| --- | --- | --- | --- |
| RC3 | `pieces_extra` median / max | 0 / 5 | **5 / 11 (miss, see above)** |
| RC3 | land district size, median cells | 1,200 to 2,000 | 1,593 |
| RC4 | character area per mille, pooled | 60 to 333 each | bare 163, boulder 153, buttress 237, pavement 97, jointed 147, scree 201 |
| RC4 | type area per mille, pooled | 60 to 333 each | granite 307, basalt 279, banded 283, limestone 129 |
| RC4 | worlds with largest character / type at most 450 | 95% | 100 / 100 |
| RC5 | same character / type pairs per mille | 150 / 200 pooled | mean 55.7 / 131.0 (max 118 / 205 in one world) |
| RC6 | limestone low-H third over high-H third | at least 1.3 | 0.167 / 0.119 = 1.41 |
| RC6 | basalt high-O third over low-O third | at least 1.2 | 0.308 / 0.229 = 1.34 |
| RC7 | worlds missing a character or type among districts of at least 64 rock cells | 0 | 0; `floor_applied` > 0 in 0 worlds |
| RC8 | `rock_cells_permille` median | 30 to 200 | **205 (miss by 5; min 102, max 300)** |
| RC9 | file growth at 1024 / 2048 (seed 0) | 160 KB / 640 KB | 124 to 128 KB (20 seeds) / 468 KB |
| RC10 | `generate` seed 0 processor time over 0.52.0 | +0.3 s / +1.2 s | +0.04 s at 1024 (26.33 s), about +0.2 s at 2048 |
| RC10 | `RockIndex::load` at 1024 | 100 ms | 87 ms cold, 54 ms warm (seed 0) |

RC5 is the mean of the per-world values (the report gives no pair counts to pool). RC6 uses H and O recomputed from the
layers by the script (thirds of the rock districts of each world, pooled by rock cells). No tuning was changed.

## Builds

`linux-gcc-release` (all targets) and `linux-clang-debug` (all targets) build with warnings as errors;
`linux-gcc-release` with `-DUNMAPPED_BUILD_GDEXT=ON` in `~/.cache/the-unmapped/build/p6-07a-impl/linux-gcc-release-gdext`.
`python3 -B tools/lint/determinism_lint.py`: 0 findings (two sorts of plain integers are `std::stable_sort`). The
engineer test passes (6 cases, 2,527 assertions).

## PNGs

`~/.cache/the-unmapped/out/p6-07a/impl/seed{0,42,90}.{rock,rock_type}.png` (seeds 0, 42 and 90 at 1024).

## For the determinism auditor

- `rock_div` and `rock_mod` (floor division) on every possibly negative numerator: the blend, the warp, the steering
  factor; `h mod M` on u64 hashes.
- `RockGeometry` precomputes sites and warp nodes once; `rock_layer` runs the cell pass in row blocks
  (`geo::for_each_row_block`) and the speckle pass on the whole raw field afterwards, so no row block reads another's
  output. Engineer test: threads 1 and 4 give the same layer.
- `rock_nearest` takes candidates in ascending id with a strict `<`, so ties go to the smaller id.
- RK5 recomputes the layer on one thread inside `RockIndex::load`.
- Meta keys written with `set_meta_integer`, negative values as canonical decimals; `rock_tuning_from_meta` refuses a
  non-canonical value.
