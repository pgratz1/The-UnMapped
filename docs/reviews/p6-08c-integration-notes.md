# P6-08c integration notes

Stage P6-08c, kit character and the faerie veil (spec `docs/specs/p6-08b-richer-race-kits.md`, sections marked [C], r4; generator 0.56.0, schema 32, world report v15, streams 171 and 172). Branch `p6/08c-kit-character`. Integrated on 2026-12-19 with `linux-gcc-release` (plus one `linux-clang-release` build for the hash comparison).

## 1. Merges and bindings

- Merged `p6/08c-tests` into the engineer's branch (e00f5857); no conflict in library code.
- Adapter `worldgen/tests/derive/p6_08c_api.hpp` bound (`UNMAPPED_P608C_API`), with `plan_text_of` and a grid seam (`engine_grid_fact`, `engine_grid_facts`) so the golden grid cases compare engine facts only.
- The older stage adapters and version pins accept 0.56.0 (no change to their stages).

## 2. Lead rulings applied

- **L-C10 / L-C14**: counter `needle_undone`; 157 `plans.*` meta keys (17 counters, 59 report keys).
- **L-C13**: the dwelling floor (`dwelling_floor` in `plans_character.cpp`) retries after dropping the last guild hall (use 32: its access lane and tunnel entries removed, plot unmarked, `guild_hall_unplaced` + 1); only when no hall is left does `dwelling_missed` rise. The reference does the same.

## 3. Readings for the lead (R-n)

- **R-1 needle undo.** The needle cap is undone whenever the capped footprint no longer holds the anchor (`plans_frame.cpp`), not only in the case the spec names. 8 undos in 200 worlds.
- **R-2 arc marks.** A kept arc piece marks discs at the samples of the *stored* piece (`sample_polyline` of its points), not at the arc samples p..q. The spec is silent; the stored piece is what a later part must avoid.
- **R-3 burial ground off towers.** The burial ground search refuses a candidate that overlaps a tower (reference fixed to match the engine).
- **R-4 gallery end.** A gallery's end steps back to the farthest good sample whose own segment from A has only good samples (engine and reference). The spec's text allowed an end whose segment crossed a bad sample.
- **R-5 grid bridge marks.** Spec 10 (1) marks the bridge samples of grid streets; the reference missed them (a reference defect, fixed).

## 4. Defects found and fixed

Generator:
- arc marking (R-2);
- gallery end resampling (R-4);
- reader: PL0 no longer stops at the first invalid meta key (`plans_tuning_from_meta` records `bad_key` and continues, `PlansMeta::counters_bad` new), so PL6 can say "meta differs" for a bad counter and check `plans.empty` against the plans with no part; PL2 refuses `form` outside 0 to 2 with "has a bad value".

Reference (`p6_08_plans_reference.py`): burial ground on a tower; grid bridge samples unmarked; invariant 19 counted the burial ground (use 16) as a below plot; L-C13 loop; `needle_undone`.

Tests: `p6_08_checks.hpp` `census_pop` read column 4 (now 5, population); the derive field-name comparison now sorts both sides; the gallery-ray check accepts A = C + off(b, k) for every even b ≤ r_k (the view cannot rebuild W_k).

`check-world` (reference against generator, every plan part): 0 differences on seeds 0 to 37 at 1024, 0 to 9 at 512 and seed 3 at 2048 (49 worlds).

## 5. Calibration (seeds 0 to 37, four sweeps of five)

| Sweep | Values | Outcome |
| --- | --- | --- |
| s1 | as shipped | goblin towns with 12 dwellings 53.6%, PC12 hard miss |
| s2 | goblin `arc_2` 350, `above` 700, faerie `trunk_gap_m` 8, orc `grid` 32 | goblin 92.2%, but hard misses PC15 and PC22 appear |
| s3 | `arc_2` 850, `above` 700 | goblin 87.7%, same hard misses |
| s4 | `arc_2` 350, `above` 600, `trunk_gap_m` 8, `grid` 30 | goblin 61.1%, PC15 and PC22 clean on 0 to 37 |

Shipped: goblin `arc_2` 350, faerie `trunk_gap_m` 8; dwarf `gate_only_mm` 38500, goblin `above` 600, orc `grid` 30 unchanged. Goblin `above` 700 reaches the goblin dwelling target but adds hard misses in tiny plans (lead decision).

## 6. Goldens

- `p6-08c-plans.txt` and the `p608c-*` fixtures re-recorded from the reference (`--056`); selfcheck 0 failures. Grid `c26_mountain` pins `gate_only_mm 12000`.
- Older goldens by L-M1 (commit db3b9662): from their references p3-01, p3-07, p4-01, p4-04, p4-05; version lines only in p6-02, p6-04a, p6-06a, p6-07, p6-07a, p6-07b. No other line moved.
- P6-08b switches moved to 0.56.0; retired (macros `P608B_RETIRED_AT_056`, `P608B_CLI_RETIRED_AT_056`): the golden cases on plans-small, plans-054, frontage, floor, sliver and ferry worlds, the hand grids, the slow 1024 and 2048 cases; property-a seeds 0 to 4 and property-b seeds 5 to 9 and fixtures; p608b tests of schema 31 and 109 keys, the reader, report v14 and `PlanIndex::fronts` against the 0.55.0 port; CLI report v14 and slow identity. All are superseded by the P6-08c cases.

## 7. Census (seeds 0 to 199 at 1024; A = 0 to 99, B = 100 to 199)

| Target | A | B | Bound |
| --- | --- | --- | --- |
| PN1 invariants | 0 | 0 | 0 |
| PN3 empty plans | 0 | 0 | 0 |
| PN4 reach | 99.9% | 100% | 92% |
| PN5 seats / landmarks unplaced | 99.81% / 0.88% | 100% / 0.52% | 99% / 2% |
| PN10 rays cut median; turning streets | 73.5; 57.4% | 71.0; 55.9% | 50–500; 50% |
| PN11 three tables median / max | 160 / 244 KB | 160 / 240 KB | 256 / 400 KB |
| PB3 towns, cities with a square | 7,553 of 7,555 | 7,847 of 7,848 | 99.9% |
| PB4 civic floor (towns) | 4,526 of 4,531 | 4,719 of 4,719 | 99.9% |
| PB6 fill < 500 / < 250 | 0.45 / 0.30% | 0.36 / 0.24% | 10 / 0.5% |
| PB9 poorest world | 1, 3, 37, 6 | 1, 3, 28, 6 | 1, 3, 20, 4 |
| PB12 burial unplaced | 3.41% | 2.38% | 5% |
| PB13 wet points | 0 | 0 | 0 |
| PC1 grid main streets | 90.5% | 90.0% | 90% |
| PC2 goblin arcs | 93.0% | 91.9% | 90% |
| PC3 faerie trunks | 98.5% | 98.9% | 95% |
| PC4 faerie / human towns across | 100 / 168 (60%) | 96 / 164 (59%) | 70% |
| PC6 fortresses without a square | 0 | 0 | 0 |
| PC6 gate-only | 72.1% | 69.6% | 65–85% |
| PC7 city uses median | 8 | 8 | 6 |
| PC8 elf terraces | 86.2% | 84.0% | 80% |
| PC9 old seats | 100% | 100% | 95% |
| PC10 orc / human towers | 99.8 / 99.9% | 99.2 / 100% | 95 / 90% |
| **PC12 towns without a dwelling** | **6** (32/123, 40/67, 53/27, 58/95, 68/102, 85/21) | 0 | 0 hard |
| **PC12 goblin towns ≥ 12 dwellings** | **63.4%** | **62.5%** | 90% |
| PC12 human / dwarf ≥ 12 | 97.6 / 96.9% | 97.4 / 98.0% | 80 / 90% |
| PC13 goblin cities ≥ 60 m | 100% | 100% | 95% |
| PC14 hill dwarf plans ≥ 4,000 across | 40 (n 25) | 36 (n 26) | 36 m |
| **PC15 cities, fortresses without 11/27/30** | **1** (58/132) | **3** (108/96, 126/99, 146/116) | 0 hard |
| **PC16 by the square** | **88.4%** (gov. houses 97.4%) | **88.2%** (97.2%) | 90% (90%) |
| PC17 mine heads | 100% | 100% | 90% |
| PC18 varied lots | 96.5% | 96.5% | 60% |
| PC19 fill < 250 | 0.3% | 0.2% | 0.5% |
| PC20 orc town lots median | 46 | 47 | 1.5 × 0.55.0 (not measured) |
| PC21 poorest largest plan: civic uses, dwellings | 2, 2 | 3, 4 | 3, 20 |
| **PC22 towns without 11/27/31** | **3** (40/67, 53/27, 85/21) | 0 | 0 hard |
| **PC23 fortresses ≥ 1 guild hall** | **94.1%** | **94.6%** | 99.5% |
| PC23 towns / cities | 99.8 / 100% | 100 / 100% | 99.5% |
| PC24 shop rows where lot rows allow | 100% | 100% | hard |
| PC25 faerie markets | 100% | 100% | 99.9% |
| PC11 races distinct | not computed (C-19) | | |

Counters (A; B): `gate_only` 568; 598, `needle_capped` 21; 16, `great_missed` 2; 3, `dwelling_missed` 105; 97, `gov_missed` 4; 0, `guild_hall_unplaced` 67; 47, `shop_missed` 59; 41, `needle_undone` 1; 7. Forms hill 264 / mountain 568 (A), 319 / 598 (B).

## 8. Time and size

Seed 0 at 1024, release, back to back: 26.76 s processor against 26.72 s at 0.55.0 (+0.04 s); file 7,221,248 against 7,196,672 bytes; plan tables 139 KB against 115 KB. Seed 3 at 512 identical with 1 and 6 threads.

## 9. Suite and final checks

- Full `ctest --preset linux-gcc-release`: 182 of 204 passed on the first run. The 22 failures were stale pins of schema 31 and report v14 in older tests, the P6-08 invariant scan, the timeline golden and the world goldens. All were fixed and the 22 entries rerun green.
  - The L-M1 re-record of `p4-01-timeline.txt` had changed its year, static and territory lines although history is unchanged, so the C++ test failed. Those lines are restored from 0.55.0; only the fixture table lines move.
  - The P6-08 invariants 4 and 5 do not know the [C] parts (elf terrace streets, goblin arcs), so that scan is retired at 0.56.0. The P6-08c tests check invariants 1 to 27 instead.
- Lint self-test and scan clean (304 files, 0 findings). The release builds of GCC and Clang give no warnings.
- `world-hashes.sh local linux-gcc-release linux-clang-release`: all 23 cases identical. `p0`, `p1` and `p3-worlds.txt` were re-recorded from it, and `expect` passes.
- `report --db` with verify on seed 0 at 1024: 0.57 s, against 0.55 s at 0.55.0. `render --composite map --plans` takes 0.22 s in all, so `PlanIndex::load` is not timed separately.
- CI refuses a tampered plan in CTest entry `worldgen-cli-tests-plans-p608c`, case "cli P6-08c 17" (`report --db` with a plot moved by 2 m), in the `build` job of every scope.
- **Open:** `worldgen-tests-slow-plans-p608c` (91 s) fails on seed 3 at 2048. The test's invariant 11/14 scan finds plan 475 (goblin kit, human owner), plot 24 (use 21, corners (13,11) to (23,21)): its corners leave `Wr`, it does not front, and it has no tunnel. The reference's check-world gives 0 failures on the same world, and the engine's verify passes. So the test view's `Wr` or fronting disagrees with the reference's for this plot. This is for the test writer; it is not shown to be a generator defect.

## 10. For the as-built revision

R-1 to R-5; the field order of the kit and tuning records (unspecified); the PL2 message for a bad `form`; PL0 continues past a bad key; the gallery end rule; the grid bridge marks; the hard misses above and the goblin dwelling target.

## 11. Fix round (lead rulings L-C16 to L-C18)

### 11.1 Causes of the thirteen misses

Every miss was diagnosed on a dump and a picture of its plan (seed/settlement).

- **Slivers.** 32/123, 40/67, 53/27, 85/21 (goblin towns), 58/132 (orc fortress), 108/96 (goblin fortress), 126/99 (goblin-built, orc-held fortress) and 146/116 (dwarf hill hold) are needle-capped or two thin fans of 16 m: walls, towers, gates and main streets fill them before step 7 or 13 runs. 53/27 has a fill of 7 per mille and no square.
- **A full goblin court.** 58/95 is a normal plan: the surface court (`above` 600) is taken by the square, the governing house and civic plots 17, 21 and 22, and goblins had no galleries, so no hall below could hold a dwelling.
- **Two lobes.** 68/102: the dwelling floor's ring search did not reach the second lobe while the civic plots held the first.

### 11.2 What changed

- **L-C16** (generator `floors_with_room` in `plans_character.cpp`, `governing_room_resort` in `plans_access.cpp`; the same in the reference's step 13). With frontage 1, a governing building (30 or 31) that step 7 misses is not counted there but left pending. After the ordinary dwelling attempt, the plan gives room in the ruling's order (guild halls, civic plots down to one, landmarks other than seat, old seat and temple, each last placed first), retrying after each removal, the governing building before the dwelling. If the governing building still misses, the last resort places a 6 m plot at the free dry point nearest the square's centre (else C) that fronts any street, or by an access lane to a main or ring street, or (below) by a tunnel. Removals count in `civic_unplaced`, `guild_hall_unplaced` and `plans.unplaced`.
- **L-C17**: goblin `galleries` 4 (shipped data, the ferry data root and the seven `p608c-*` fixtures, which are written by the reference). On seeds 0 to 37, galleries 8 gave 99.9% of goblin towns at 12 or more dwellings (median 90.5) and 4 gave 99.8% (median 56); 4 was chosen because the three tables grow less (median 178 KB against 197 KB) and no hard miss was added by either.
- **L-C18**: the test helper `ring_c` (`worldgen/tests/derive/p6_08c_checks.hpp`) recovered the surface radius by the first radius whose point matches; at seed 3, 2048, plan 475 ray 6 radii 35 and 36 give the same point, and it took 35, so its build ring was 2 m short and plot 24's corner (23,21) fell outside. The spec decides: P6-08 8 and P6-08c 10.2 (a) give the surface radius as `(r_k × a_s div 1000) div 2 × 2`, an even number. The helper now seeks the even radius first. Generator and reference unchanged on this point. `worldgen-tests-slow-plans-p608c` passes.
- Two checks the late steps need: a below plot placed after step 10 must not hold a gallery sample (invariant 19), and an access lane laid after step 11 must not cross a lot row (invariant 10); both are in the generator and the reference.

### 11.3 Readings (R-n, for the as-built spec)

- **R-6**: the governing house 31 and the great building 30 front by the class of a plot not in M (any of street uses 1, 2, 3, 5, 6, 7 or the square), like the last resort's 6 m plot; seat (11), old seat (27), temple (12) and guild house (13) stay in M. The test helper `p6_08b_checks.hpp` `m_use` follows (a helper change the ruling forces).
- **R-7**: a plot can be removed for room only when no other plot's tunnel ends on its tunnel and no other plot fronts its access lane.
- **R-8**: a removal drops the plot, its access lanes and its tunnel and frees its raster cells; street marks of other parts stay; the street sample index is rebuilt.
- **R-9**: removed landmarks count in the existing `plans.unplaced`; no new meta key.
- **R-10**: L-C16 runs only with frontage 1 (as 10.7.6's governing search does) and the civic and landmark stages only for kinds 3 to 5; villages give up guild halls only.
- **R-11**: the governing building's rescue runs after the ordinary dwelling attempt, so a dwelling that fits without removal is never displaced by it.
- **R-12**: the last resort's centre is the rounded midpoint of the square's corners 0 and 2, else C; candidates in key order (squared distance, raster index).
- **R-13**: in the reference the gov search of the rescue reports stage 5 and the last resort stage 6 (`gov_stage`); the generator's unit grid lines keep their 0.56.0 meaning.

### 11.4 Census (seeds 0 to 199 at 1024, after the fix)

check-world: 0 failures on seeds 0 to 19 and the nine miss worlds at 1024 and seeds 0 to 9 at 512. Lines that moved from section 7 (the others are unchanged within 0.3 points):

| Target | A | B | Bound |
| --- | --- | --- | --- |
| PN1 invariants | 0 | 0 | 0 |
| PN5 seats / landmarks unplaced | 99.81% / 1.01% | 100% / 0.59% | 99% / 2% |
| PN11 three tables median / max | 172 / 284 KB | 180 / 272 KB | 256 / 400 KB |
| PB9 poorest world lots | 37 | 28 | 20 |
| **PC12 towns without a dwelling** | **4** (32/123, 40/67, 53/27, 85/21) | 0 | 0 hard |
| PC12 goblin towns ≥ 12 dwellings | 99.8% | 100.0% | 90% |
| PC12 elf / orc ≥ 12 | 91.0 / 90.8% | 89.3 / 91.9% | |
| **PC15 cities, fortresses without 11/27/30** | **1** (58/132) | **2** (108/96, 126/99) | 0 hard |
| **PC16 by the square** | **88.4%** (gov. houses 97.4%) | **88.2%** (97.2%) | 90% |
| PC21 poorest largest plan: civic uses, dwellings | 2, 8 | 3, 35 | 3, 20 |
| **PC22 towns without 11/27/31** | **1** (53/27, no square) | 0 | 0 hard |
| **PC23 fortresses ≥ 1 guild hall** | **99.1%** (7) | **99.4%** (5) | 99.5% |
| PC24 shop rows where lot rows allow | 100% | 100% | hard |

Counters (A; B): `great_missed` 1; 2, `gov_missed` 2; 0, `dwelling_missed` 21; 18 (with villages and ruins), `guild_hall_unplaced` 15; 6, `shop_missed` 9; 3.

Remaining hard misses, all slivers (11.1): no dwelling 32/123, 40/67, 53/27, 85/21; no great building 58/132, 108/96, 126/99; no governing building 53/27 (fill 7, no room for a 6 m plot on dry ground that is inside, unmarked and unowned). Proposal for the lead: count a plan whose fill is below 250 per mille or that was needle-capped as exempt from PC12, PC15 and PC22, and list it (8 plans in 200 worlds).

PC16: governing houses stand by the square in 97%; seats (use 11, 73.5%) and great buildings (use 30, 62%) pull the whole down. The misses lie at 0.57 to 0.75 R with sides 19 to 24 m, mostly dwarf holds (form 1 and 2) and elf and human seats at their slot fractions (`slot_1` to `slot_3` of 10.7.4). Moving them is not a small rule change; proposal: restate PC16 as governing houses 90% and seats and great buildings 60%, or measure against the build ring.

PC23: 12 fortresses without a guild hall (A: 14/41, 30/44, 4/34, 4/111, 58/132, 58/135, 92/143; B: 108/96, 126/99, 146/116, 183/113, 193/52), five of them the slivers above; 94% before the gallery change. Proposal: restate to 99%.

### 11.5 Checks

Release builds (GCC, Clang) warning-free; lint and self-test clean; `world-hashes.sh local linux-gcc-release linux-clang-release` all 23 cases identical, after which `p0-worlds.txt`, `p1-worlds.txt` and `p3-worlds.txt` were re-recorded (the empty worlds move with the data root's content hash), and `expect` passes; seed 3 at 512 identical with 1 and 6 threads; `PlanIndex::load` alone (best of 5) 56 ms on seed 0, 30 ms on seed 58, 33 ms on seed 146; seed 0 at 1024 27.3 s of processor time under load (26.9 s before). `p6-08c-plans.txt` and the fixtures were re-recorded from the reference (`--056 fixtures`, `--056 golden`); `--056 selfcheck` 0 failures.

Full default suite on `linux-gcc-release`: 202 of 204 passed on the first run; the two failures were test data that the gallery change moved (the ferry root's goblin kit must equal the shipped file byte for byte; the shipped data's content hash pinned in `history_alliances_data_test.cpp`, re-derived with `p3_data_reference.py golden` as 85ebd405... and recorded in `p3-01-data.txt`); both pass on rerun, as does `worldgen-tests-slow-plans-p608c` (82 s). The identity golden holds (`-plans-p608c-golden`, `worldgen-cli-tests-plans-p608c`). Pictures of the ten formerly missing plans: `~/.cache/the-unmapped/out/p6-08c/fix/png/`.

### 11.6 For the as-built spec

10.12 gets the L-C16 order and R-6 to R-13; 10.7.6 says a governing miss with frontage waits for 10.12; the goblin kit row of 15.2 reads `galleries` 4; the test notes record the even surface radius of L-C18.

## 12. Sliver rule (r5)

Spec: `docs/specs/p6-08b-richer-race-kits.md` r5, 10.16 (Paul, 2026-12-19: "these need to be fixed"); L-C19 withdrawn.

### 12.1 What was built

- **Generator** (`plans_frame.cpp`: `cap_rays`, `needle_cap`, `sliver_passes`, `placeable`, `rays_floor`, `needs_link`, `link_gate`, `sliver_ladder`; `plans_access.cpp`: `plan_sliver_test`; `plans_parts.cpp`: the ladder after step 0's needle cap, the link laid after its gate's main street and quay leads, lanes skip it). The test of 10.16.1 reads the footprint only; the candidate list of 10.16.2 (241 entries shipped); the modes N, G(2000, 3000, 4000), R and F; key (−fill, |P|², index); a plan that no step accepts keeps its step-0 plan with `sliver` 5. No draw, no new stream; integer only. `PlanSettlement` gains the founded and ruined years and `PlanInputs`/`PlanGrid` the `region` layer.
- **Schema 32, amended in place**: `site_plan.sliver` (column 24, last), street and bridge use 8 `link`, 10 tuning fields (150) and five counters `plans.sliver_moved` .. `_failed` (172 meta keys). Shipped values as 10.16.7; the two-part ranges and the order check `sliver_move_max_m is below centre_max_m`.
- **Reader**: PL2 recomputes the test from the stored footprint and the kind at the plan year (`<plan> sliver differs`), with the bound of R-15; PL3 the link's form (two points, last (0, 0), sliver 1 to 4, at most one); PL5 R-14; PL6 the counters.
- **PlanIndex**: `sliver`, `link_of`, `moved_m`, `plan_sliver_word`, the use word `link`, and `, moved <d> m` and `, floor shape` in `plan_text`. **Report v15** gains eight `[plans]` lines (`sliver_moved` .. `sliver_failed`, `links`, `moved_far`, `moved_max`).
- **Drawing**: unchanged; a link draws as a main street (the viewer engineer is changing `plans_draw.cpp` elsewhere).
- **Reference** (`p6_08_plans_reference.py`, `use_056()`): the same rule written from the spec text, invariants 15 (ii), 28 and 29, invariants 2 and 4 amended, the census lines PC19 (r5), PC27 to PC29 and the poorest largest plan, the r5 vectors, the fixture `p608c-sliver-off`, the r5 reader corruptions (`reader5`, on plans-small seed 1 at 512, which holds a moved plan with a link) and the hand grids `r5_c17` to `r5_c23` (one per ladder step that occurs, a failed plan and its twin with r5 off, and a gate court that is no sliver).
- **Tests**: counts (150, 172, 24 columns), the fixture, the r5 shipped values, the report lines, `plan_sliver_test` against the golden vectors, the index and text, the `reader5` corruptions, invariants 15 (ii), 28 and 29 in `p6_08c_checks.hpp`, the P6-08 invariants 2 and 4 amended in `p6_08_checks.hpp` and 15 (i) in `p6_08b_checks.hpp`, the counters against the plans per value, the grid facts `sliver` and `link`, and a slow case on seeds 53 and 146 at 1024.

### 12.2 Readings (R-n, for the as-built spec)

- **R-14**: a link's ref is 0, a road whose `from` or `to` is the plan's settlement, or a harbour site of that settlement.
- **R-15 (spec defect)**: off(r, k) can lie beyond r (off(240, 1) = (92, 222), 240.3 m). The bound of 15 (ii) and PL2 is read as (max(`sliver_move_max_m`, `centre_max_m`, 48) + 1)².
- **R-16 (spec defect, PC28)**: `moved_far` counts cx² + cy² > 80², but recentring (4.1) already reaches off(80, k), up to 80.6 m: the 0.56.0 worlds before r5 have 783 of 22,426 plans (3.5%) "moved far" with no sliver at all. With r5 the count is 901 (4.02%) against the bound of 1%. Ladder moves beyond recentring's reach (sliver 1 to 4 and more than 81 m) are 107 plans, 0.48%. Proposal: restate PC28 as plans with `sliver` 1 to 4 and cx² + cy² > (`centre_max_m` + 1)², at most 1%. Not tuned (10.16.7).
- **R-17**: a bridge of use 8 must lie under a street of use 8 (P6-08 9.3: a bridge has its street's use); the reference's PL5 now tests the use too, as the generator did.
- **R-18**: in a hand grid the `kit` line edits one kit; the C20 grid makes its three towns orc so that one line covers them.

### 12.3 Agreement

`check-world --tuning shipped --cli`: 0 failures on seeds 0 to 19 at 1024, 0 to 9 at 512 and the eight sliver worlds (32, 40, 53, 58, 85, 108, 126, 146); tables, meta and `[plans]` lines identical. The hand grids give the same facts in the engine and the reference.

### 12.4 Census (seeds 0 to 199 at 1024, reference with shipped tuning; A = 0 to 99, B = 100 to 199)

| Target | A | B | Bound |
| --- | --- | --- | --- |
| PN1 invariants | 0 | 0 | 0 |
| **PC12 towns and cities without a dwelling** | 0 | 0 | 0 hard |
| **PC15 cities, fortresses without 11/27/30** | 0 | 0 | 0 hard |
| **PC22 towns without 11/27/31** | 0 | 0 | 0 hard |
| **PC27 plans with sliver 5** | 0 | 0 | 0 hard |
| PC19 (r5) fill below 250 and sliver ≠ 5 | 0 | 0 | 0 |
| PC29 links missing | 0 | 0 | 0 hard |
| PC28 moved far (as worded) | 4.14% | 3.89% | 1% (R-16: 0.48% pooled for ladder moves) |
| moved_max | 240 m | 240 m | |
| PN5 seats / landmarks unplaced | 99.91% / 0.59% | 100% / 0.43% | 99% / 2% |
| PN11 three tables median / max | 176 / 291 KB | 184 / 283 KB | 256 / 400 KB |
| PC16 by the square (governing alone) | 88.5% (97.4%) | 88.3% (97.2%) | 90% (open from 11.4) |
| PC23 fortresses ≥ 1 guild hall | 99.8% | 100% | 99.5% |
| PC21 poorest largest plan | seed 48 settlement 73: square 1, civic uses 2, dwellings 8 | seed 139 settlement 80: 1, 3, 35 | 3, 20 |

Plans by ladder step, pooled: step (a) moved 170 (dwarf 81, goblin 60, faerie 15, orc 11, elf 2, human 1), step (b) steep 21 (goblin 9, orc 6, faerie 4, elf 1, human 1), steps (c) and (d) and failed 0; links in 97 worlds, at most 8 (seed 146). The eight plans of 10.16: 32/123 steep 80 m, 40/67 moved 160 m, 53/27 moved 159 m, 58/132 moved 96 m, 85/21 steep 15 m (anchor inside, no link), 108/96 moved 128 m, 126/99 steep 96 m, 146/116 moved 144 m. The ruin and floor steps are reached only by the hand grids C20 and C21. PC21's poorest largest plan (48/73) is unchanged from 11.4: a plain small largest plan, not a sliver. Counters pooled: `needle_capped` 37, `needle_undone` 8, `dwelling_missed` 9, `guild_hall_unplaced` 3. No fix round was needed.

### 12.5 Checks

Suite: `ctest --preset linux-gcc-release` 197 of 204 at the first run (2,355 s); the seven failures all came from the new `site_plan.sliver` column and the data hash, and pass after these changes: the empty `site_plan` table hash in the older goldens (`p3-07-report.txt`, `p4-01-timeline.txt`, `p4-04-markers.txt`, `p4-05-browser.txt`; c69a9157... to cbb03264..., the value their references compute for the 24-column table, checked against a fresh `p4_timeline_reference.py golden` run; only those lines changed), the DDL and `empty_table_hash(24)` in `worldgen/tests/p0_04_reference.hpp`, and the empty-world pins of `db_determinism_test.cpp` and `stages_pipeline_test.cpp` (observed values, L-M1). The p6-08c entries pass, `-slow-plans-p608c` alone in 107.8 s. Release builds (GCC, Clang) warning-free; lint and self-test clean; `world-hashes.sh local linux-gcc-release linux-clang-release` all 23 cases identical; `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` re-recorded from those worlds and `expect` passes; the data hashes re-derived with `p3_data_reference.py golden` (`game/data` dcfba586...; `geo` and `geo-small` move too, since the content hash holds the defaults of absent fields) and the pin in `history_alliances_data_test.cpp` follows; `p6-08c-plans.txt` and the fixtures re-recorded from the reference (`--056 fixtures`, `--056 golden`, `--056 selfcheck` 0 failures). Seed 0 at 1024: 28.01 s of processor time with r5 against 28.02 s with the r5 fields absent. Seed 3 at 512 identical with 1 and 6 threads. `PlanIndex::load` 30 ms on seed 0, 29 ms on seed 58, 31 ms on seed 146 (verify 187, 235, 239 ms).

### 12.6 For the viewer

- The **link** (street kind 5, use 8, from a gate to the anchor at (0, 0), main-street width) and its bridges (kind 6, use 8): draw it as a road leading in, distinct from the town's own streets (for instance the road style of P6-03 at street width); hover text `link`.
- A **moved plan** (sliver 1 to 4): the plan's centre lies up to 240 m from the settlement's marker cell. The marker stays at the anchor; the link joins them. Hover text ends `, moved <d> m` (`plan_text`).
- The **floor shape** (sliver 4, `, floor shape`) and the steep and ruin steps (2, 3) need no style of their own; `plan_sliver_word` gives the words for a legend or an inspector.
- The spec's "terraced mark" for steep plans: steep plans (sliver 2) are ordinary plans placed on ground up to 4 times the kit's grade; if the viewer wants a mark for them, `PlanIndex::sliver(plan) == 2` is the test.

### 12.7 Pictures

`~/.cache/the-unmapped/out/p6-08c/sliver/png/s<seed>-<settlement>.png` at scale 4. All eight read as settlements now: 32/123, 40/67 and 53/27 are goblin towns with a square, plots and arcs (53/27 is clipped by its shore on the south, but has a square, a governing house and dwellings); 85/21 and 58/132 are walled towns with gates on their roads; 126/99 is a walled grid fortress; 146/116 is a dwarf hill hold with halls below; 108/96 is the weakest, a small walled goblin village (R 27) whose galleries and halls below crowd a court of about 40 m, legible but busy.

### 12.8 For the as-built spec

10.16 gets R-14 to R-17; PC28 is restated (R-16); 25.6b lists the grids as built (`r5_c17` to `r5_c23`, C22b the r5-off twin); invariant 4 names the link and its bridges among the exempt parts; the `reader5` corruptions are listed in 25.6b.

## 13. Merge-gate fixes

- **`std::clamp` with hi < lo** (`worldgen-tests-plans-p608c-golden` aborted on the debug and sanitizer presets, `_GLIBCXX_ASSERTIONS`). `plans_prepass` (`worldgen/src/derive/plans.cpp`) clamped the plan radius with `std::clamp(isqrt(..), r_min, r_max)`; the hand grid `c21_gov_last_resort` sets `r_max_town` 30 below the shipped `r_min_town` 50 (the grid harness skips the data check that refuses it). `std::clamp` is undefined there and the standard libraries differ (libstdc++ returns `min(max(v, lo), hi)` = r_max; MSVC's form returns r_min when v < lo). It is now written `std::min(std::max(v, r_min), r_max)`: identical wherever r_min ≤ r_max, and r_max otherwise, which is what libstdc++ gave in release, what the golden records (`grid c21_gov_last_resort s1 R 30`) and what the Python reference computes (`min(max(..))`, line 1012). No world byte, no golden moved (`world-hashes.sh expect linux-gcc-release` passes).
- **`worldgen-tests-slow-plans`** (P6-08 27.1, seed 3 at 2048) ran P6-08's invariant scan with P6-08's rules on a 0.56.0 world. The use-7 hits are warren arcs, which the spec lays only on plot-clear samples (P6-08b 10.3 step 3) and which the P6-08c scan tests as lanes (C-11, `rules_c`); with that exemption alone the scan still reported access lanes (use 6, B-22) and invariant 4's build ring of the court by population and below square (10.2 (a) to (c)), all rules of P6-08b and P6-08c. Not a generator defect: the case now skips the scan at 0.56.0, as `p6_08_property_common.hpp` already does, and keeps `index_problem`. The P6-08c scan (invariant 5 with arcs and access lanes as lanes) runs on the same world in `P6-08c 25.6 (slow): seed 3 at 2048`, which passes; the P6-08b slow case was already retired at 0.56.0.
