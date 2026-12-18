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

## r3 (spec r3a, rulings L-P5 to L-P15)

Generator engineer, 2026-12-17. Generator 0.54.0 and schema 30 unchanged (unreleased). Built on the r2 branch: field gates (8.1), the main street's turn and river costs and straight finish (9.1), the grid laid after the landmarks, stopping at rivers off the centre lines, at plots and at reserved cells (9.2, L-P7, L-P15), lanes (9.4), spikes (7.3), the wide landmark search and the seat's stage 3 (11.2), the order of 5.5, kit field `lanes` and column `plan_kit.lanes` (33 kit fields), the 11 new tuning fields (74), the counter `plans.floor_applied` (78 meta keys), gate use 3 and street use 5 with their words, PL5 for refs of 0, report lines `field_gates`, `lanes`, `floor_applied`, `render --plan` with roads (L-P12), `schema.md`. Shipped data as 14 and 15 (human `ring` 500); the test data roots' copies got the same values.

Superseded r2 readings: 1 (counts are now the spec's 33, 74 and 78), 5 (quays in ascending site id over all harbours), 6 (quays and landings take W_s, R-17, R-18), 7 (seat stages of 11.2), 13 (R-12 fallbacks; a settlement with neither civilization no longer stops the stage).

Readings taken in r3:

20. Lanes: "laid streets" are the stored street parts (kind 5) only, not bridges, as invariant 8 says "a street part". A segment is scanned twice: first for a sample that meets a laid street (joined), and only when none does, for a warren, for a sample inside the core (blind). A lane that reaches C without meeting a street keeps C as its last point (for a ring kit it is then dropped as blind).
21. Laid samples are kept in 16 m buckets about C; samples farther than max r_k + 32 m from C are left out, since no lane sample (always built, so within max r_k) can be within 7.5 m of them. Result-equal to the full scan.
22. `gates_min_<kind>` counts every gate already placed (entry gates merged by ray); field gates are kept apart from entry gates by a flag, so guild and order keys and craft quarters read entry gates only.
23. PL5: a main street (use 1) may have ref 0, since the table alone does not say whether its gate is a field gate; gates of use 3 must have ref 0.
24. `plan_use_word(6, use)` now gives the street words (main, ring, grid, quay lead), since a bridge carries its street's use; r2 gave trail/road.
25. A founder or owner id that names no civilization row is read as 0 (R-12 then applies).
26. Grid "reserved" uses the same cell test as the raster (5.4 with the burial ground's first tomb).
27. `render_plan` gained an overload with `std::span<const RoadRow>`; the CLI loads `RoadIndex` for it. The old signature draws no roads.
28. Not in the spec, for measuring PN13: `PlanResult` and `PlansOutput` carry diagnostics (`PlansStats`: lanes kept, short and blind per kit, grid runs ended by a river, plans emptied by spikes, plans with a cut ray), `plan_tables_problem` takes an optional `PlansStats*` filled by PL7's recomputation, and `PlanIndex::stats()` exposes it. Nothing of it is stored.

Check against r2: with every r3 field and kit `lanes` at 0 and human `ring` 0 (a copy of `game/data`), seeds 0 and 1 at 1024 give `site_plan` and `plan_part` identical to the r2 build for every plan but the orc ones (16 of 241), which differ because the grid is now laid after the landmarks and stops at plots (L-P15, not behind a switch), quay and landing races ignored.

### r3 checks and targets

Builds warning-free on `linux-gcc-release`, `linux-clang-debug` and `linux-gcc-release-gdext`; lint 0 findings; `p6_08_engineer_test.cpp` passes on gcc and clang; `gdext-headless-check` passes (234 s). Seeds 0 to 19 at 1024: `hash --detail` identical between gcc (default threads), gcc `--threads 1` and clang-debug (20 of 20); against the r2 build only `file`, `schema` (the `lanes` column), `table meta`, `table plan_kit` and `table plan_part` differ (`site_plan` is unchanged). Plans stage about 0.2 s of processor time at seed 0 (`--until rock` against the full run, load 13); `PlanIndex::load` 82 to 165 ms there, mean 127 and max 225 ms over the 100 worlds under load.

| # | Seeds 0 to 99 at 1024 | Bound | |
|---|---|---|---|
| PN3 | 0 empty plans | 0 | met |
| PN4 | towns 142 m (n 4,531), cities 280 m (n 303); 92.5% reach 60% of 2R; smallest town 8 m (seed 53, settlement 27: its two lone long rays, 42 and 56 m in r2, between zero rays are trimmed by spikes, L-P9), city 96 m; 5 pairs within 300 m | 120-200, 200-300, 90% | met |
| PN5 | seats in 1,052 of 1,053 plans due one (99.9%); unplaced 10 of 3,164 (0.3%) | 99%, 2% | met |
| PN6, PN7, PN8 | 0 worlds; 96.5%; 1,230 two-kit plans | | met |
| PN9 | minimum over worlds: walled 10, seat 7, temple or guild 2, gates in the largest plan 3; a ruin plan wherever a ruin exists | floor | met |
| PN10 | `rays_cut_permille` median 153 (95 to 216); 44.1% of plans have a cut ray; weaving main streets of 4 steps or more that turn: 25.0% | 80-500, 20%, 50% | turning missed |
| PN11 | median 86,016 bytes, max 131,072 | 256 KB, 400 KB | met |
| PN13 | field gates per plan: hamlet 0, village 0.47, town 1.19, city 2.17, fortress 0.84; lanes per standing town and city: human 8.84, goblin 5.96, elf 2.30, others 0; lanes kept / dropped short / dropped blind: human 9,118 / 2,900 / 416, goblin 24,202 / 34,253 / 0, elf 1,325 / 8,029 / 46; grid runs ended at a river 1,562; plans emptied by spikes 0 | reported | |

The turning miss (PN10) is the expected effect of `turn_mm` and the straight finish (L-P8): with r2's key 97.4% turned. `turn_mm` is in the calibration round. Elf lanes are mostly dropped as short: with `ring` 650 the span from the wall to the ring is under 16 m in most elven plans.

### r3 pictures (`~/.cache/the-unmapped/out/p6-08/impl-r3/png/`, scale 4)

Human cities now read radial-concentric: spokes to the square, a ring, lanes between. Orc grids stop at the seat plot and at river banks, with bridges only on the two centre lines. What still looks wrong: field gates are put on rays that end at a shore, so a harbour town has gates opening onto the sea; a dwarven gate court is so small that the square fills it and no street shows, and the road stops at the edge of the claim, not at the gate; roads are hidden inside the footprint, so a road seems to end short of its gate on wide claims; elven and harbour plans show wall jogs where a wall run ends at a river mouth; a town squeezed to two long rays becomes a sliver (seed 53).
