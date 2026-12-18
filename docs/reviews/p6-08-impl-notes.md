# P6-08 settlement plans: implementation notes

Generator engineer, 2026-12-17. Spec `docs/specs/p6-08-settlement-plans.md` r2. Generator 0.54.0, schema 30, world report v13, streams 169 (`derive.plans.shape`) and 170 (`derive.plans.layout`).

## What is built

- Stage `plans` (last in the pipeline): `worldgen/src/derive/plans.cpp` (field tables, meta keys, kits, point codec, D16, pre-pass of 5, `derive_plans` in blocks of 16 plans written in id order, stage glue), `plans_ground.cpp` (6), `plans_frame.cpp` (7 to 9), `plans_parts.cpp` (10 to 13 and the assembly), `plans_internal.hpp`; header `worldgen/include/worldgen/derive/plans.hpp`, `worldgen/include/worldgen/stages/plans.hpp`.
- Data kind `plan_kit` (`game/data/plan_kits/`, six kits, check `plan_kit_values`) and tuning `derive.plans` (`game/data/derive/plans.toml`, checks `plans_order`, `plans_values`) in `worldgen/src/data/kinds_plans.cpp`; the cross-kind check `plan_kits_races` runs with the history data checks (`check_history_data`) and again, fatal, in the stage.
- Schema 30: `plan_kit`, `site_plan`, `plan_part` (writer, reader, `docs/specs/schema.md` 1.3).
- Reader checks PL0 to PL7 (`worldgen/src/derive/plan_checks.cpp`), `PlanIndex` (`worldgen/include/worldgen/inspect/plan_index.hpp`, `src/inspect/plan_index.cpp`), report `[plans]` (`src/inspect/plans_report.cpp`), drawing (`src/inspect/plans_draw.cpp`).
- CLI: `render --plan <settlement id> [--scale S]` and `render --composite map --plans`.
- Test data: `derive/plans.toml` in every test root with a `derive/` directory; `plan_kits/` in the roots with races (`ferry`, `geo`, `geo-small`).
- Viewer: the Markers box `Plans`, plan shapes in screen space (`gdext/src/viewer/plan_shapes.*`, `LayerMapView::set_plan_shapes`), the hover part `describe_plans`, checks U0 to U3 (`viewer_check_plans.*`, `--expect-plans`, `--expect-mixed-plan`), H6 and RC1 now expect the plan part after the rock part.

## Readings taken where the spec is silent or contradictory

1. Field counts: 14 says 35 kit fields, its table lists 32 (size, 16 rays, 15 others); 15 says 59 tuning fields, its table lists 63; 16 says 63 meta keys. Built: 32 kit fields, 63 tuning fields, 67 meta keys (63 + the four counters).
2. Extra data checks beyond the ranges: `plan_kit_values` (`grid` 0 or 12 to 64; `home_use` one of 2, 6, 7, 8) and `plans_values` (`sectors_*` one of 0, 4, 8), since the tables give those sets as ranges.
3. `plan_bearing` of the zero vector is 0. A road whose chain is empty is skipped. A road is oriented from the settlement: the chain is reversed when the settlement is the road's `to_settlement`.
4. Gates exist whether or not the plan is walled (the gate part marks where a road enters the build ring); the gate width is the main street's width.
5. Quays and quay leads follow the gates' order (ascending ray), then ascending harbour site id; a gate that holds a harbour entry is a harbour gate.
6. The race of the footprint, surface, quays and landings is the founder's race F_s; walls and gates take the holder's race W_s.
7. Seat: the smallest-id civilization whose capital is the settlement (for a standing settlement only a living holder). When no slot fits and the square is removed for it, the square stays removed if the seat still does not fit at the centre.
8. The burial ground's plot is placed on its own reserved cell (a 16 m square on the tomb's cell centre, no search, even over streets); invariant 5 exempts it.
9. Slot search: ρ (slot_1..3) outer, k inner, the first best key kept on ties.
10. Districts: when the largest-remainder extras outnumber the races they cycle; when the base counts exceed n they are cut in race order.
11. An empty plan stores the row values computed so far (centre 0, 0 and axis 0 when no centre was found), no parts.
12. The main street stops at the nominal square side (before the square is fitted).
13. A settlement with no founder civilization takes its holder's race; with neither the stage stops (fatal).
14. `landmarks_unplaced` counts only the landmarks of 11.2 (not the square).
15. The data kind `plan_kit` is registered as required (14: "every race definition must have a kit"), so a data root without `plan_kits/` does not load. The test data roots with races got the six kits; the two test-support lists of required directories (`worldgen/tests/p3_01_history_fixture.hpp` `DIRECTORIES`, `worldgen/tests/p3_01_history_support.hpp` `geography_directories`) gained `plan_kits`, as for earlier required kinds.
16. `plan_text` takes no `names` argument: races are named by key (`human town plan, across 184 m, stone walls, 3 gates, quarters: human 2, elf 2`); `PlanIndex` keeps each plan's settlement kind for the text.
17. PL7 inside `PlanIndex::load` reads the layers and tables directly (not through `RockIndex::load`, which would re-run the rock checks); roads go through `RoadIndex::from_rows` and burial grounds through `SiteIndex::burial_settlement`, as in the stage.
18. Drawing: districts of use 6 (below) and 8 (warren) are hatched every 4 px with a darker pixel; gates, quays and landings are drawn 3 m wide.

19. Speed of the raster (PN12, same result): the river test of 6 gathers each cell's channels once per plan (`plan_river_channels`, `plan_on_channel`; `plan_river` is the same test), and `inside_star` tries the triangles from the point's bearing outward and skips a triangle whose box misses the point (an OR, so the order does not matter); points farther from C than every V_k are outside. PL7 recomputation matched on ten 1024 worlds and a 2048 world made before the change, and clang-debug worlds made after it hash the same as gcc worlds made before it.

## Targets (seeds 0 to 99 at 1024; X = 2048 seeds 0 to 2)

| # | Measured | Bound | |
|---|---|---|---|
| PN1 | invariant 6 checked by script on 100 + 3 worlds, 0 violations; PL0 to PL7 pass in `report` on every world | hard | met (script covers 6 only) |
| PN2 | seeds 0 to 2: only `file`, `schema`, `table meta` and `plan_kit`, `plan_part`, `site_plan` differ from 0.53.0 | | met |
| PN3 | 0 empty plans | 0 | met |
| PN4 | across: towns median 145 m (n 4,531), cities 282 m (n 303); 94.3% reach 60% of 2R; smallest standing town 61 m, city 96 m; 5 pairs of centres within 300 m | 120-200, 200-300, 95% | towns and cities met; reach missed by 0.7 |
| PN5 | seats in 1,007 of 1,054 capitals' plans (95.5%; 90.5% if every capital row counts); landmarks unplaced 171 of 3,171 (5.4%) | 99%, 2% | missed |
| PN6 | 0 worlds with 3 races and fewer than 3 kits | | met |
| PN7 | 803 of 832 (96.5%) | 90% | met |
| PN8 | 1,230 two-kit plans | reported | |
| PN9 | every world has a walled plan, a seat, a temple or guild house and a ruin plan; the largest plan has fewer than 3 gates in 83 of 100 worlds (minimum 0, seed 10) | floor | gates missed |
| PN10 | `rays_cut_permille` median 120 (69 to 183); turning main streets 97.4% | 80-500, 50% | met |
| PN11 | three tables median 69,632 bytes, max 102,400; X 180,224 median, 241,664 max | 256 KB, 400 KB | met |
| PN12 | seed 0 at 1024, release, back to back twice: 0.53.0 26.85 and 26.82 s user, 0.54.0 26.82 and 26.80 s (no measurable cost); `PlanIndex::load` 75 to 186 ms on ten 1024 worlds under load (585 ms at 2048) | +1.5 s, 200 ms | met |

X: 226, 436 and 303 plans, no empty plan, 115 s processor time and 26 to 27 MB per world.

Misses, by cause (not tuned):
- PN9 gates: a town's gates come from roads of kinds 1 to 3 in force; most large towns have only one to three trails and no recorded road, and trails leaving on the same ray merge into one gate. Seed 10's largest plan has one trail, ended the year after it was built, so no gate.
- PN5 seats: where the square does not fit (a river or a reserved cell at the centre), the seat has no fallback, and dense grid kits (orc, human) leave no free slot; 47 of the misses are such capitals (seed 13 plan 103, seed 17 plan 1).
- PN4 reach: plans squeezed between water and a neighbour (seed 0 plan 44, a faerie capital on a river mouth).

## Determinism

Seeds 0 to 19 at 1024: `hash --detail` identical between `linux-gcc-release` (default threads), `linux-gcc-release --threads 1` and `linux-clang-debug` (20 of 20). Lint 0 findings. For the auditor: `derive_plans` runs plans in blocks of 16 through `run_blocks` and writes in id order; every sort is `std::stable_sort` with a total key; the only draws are the two keyed streams (169 per ray, 170 for `layout_seed`); `plan_bearing` and the inside test are integer only; the raster caches of item 19 must stay result-equal to `plan_river` and `inside_star`.

## Viewer

- U1 reading: the hover has cell resolution, so a plot is named when it covers any point of the hovered cell on a 2 m lattice (offsets -7 to 7 m from the centre), not only the centre; a capital's seat of 20 m did not hold the centre of any cell in seed 90 and U1 failed with the centre rule.
- `gdext-headless-check` passes on `linux-gcc-release` with the extension (U0 to U3 on seed 90 at 512; H6 and RC1 expect the plan part after the rock part). `scan_check_worlds.sh` gains the witnesses `mixed_plan`, `two_kit_plan` and `walled` (seed 90 has all three). `gdext/README.md` does not yet list U0 to U3.

## What the plan images show

PNGs at scale 3 in `~/.cache/the-unmapped/out/p6-08/impl/png/` (one per people, a ruin, a mixed town, a river town with bridges, a harbour town). Seen:
- Grid kits (orc, human) on a river: every grid street that crosses the river makes its own short bridge, so a town shows eight to ten bridge stubs side by side; the grid runs to the wall on every side and leaves no room for plots, so seats and temples go unplaced (PN5).
- Footprints run over rivers (rays do not stop at rivers, as specified), so half of a ruin or an elven town lies across a river with an empty half that no street reaches (gates only on the road side).
- Walls break at every river crossing (as specified) and stand along a sea shore with gaps.
- A faerie capital pressed between a river mouth and the sea is tiny, and its seat is larger than half of it.
- District fills meet along faint double-blended radial seams; dwarven seats lie outside the small surface as halls below (as specified), which reads oddly in 2D.
- Quays are short (8 m) and easy to miss.

## Older tests

`ctest --preset linux-gcc-release`: 186 entries, 47 failed; after the two support-list lines above, 43 fail. Every failure read is a version, schema, table list, stage list, data kind count, stream count, content hash or golden hash of 0.53.0 (or older: 22 of the 43 also fail on the p6-07a build tree, for example `drive_permille` in `-guilds-golden`, "this build reads 28"). None reads a plan.
