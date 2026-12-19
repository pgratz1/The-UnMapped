# P6-08b richer race kits [B]: integration notes

Generator 0.55.0, schema 31, world report v14. Branch `p6/08b-race-kits`. Integration by the generator engineer (Opus 5.5). Work files are in `~/.cache/the-unmapped/out/p6-08b/integration/`.

## 1. Merges

`p6/08b-impl` (4391397e), then `p6/08b-tests` (ee60f2c3): both merged clean.

## 2. Bindings

- `UNMAPPED_P608B_API` defined in `worldgen/tests/derive/p6_08b_api.hpp` and `tools/worldgen-cli/tests/cli_plans_p608b_test.cpp`.
- `p6_08b_api_impl.hpp`: every GUESS matched the engineer's signatures but two: `PlanPoint` holds `u, v` (not `x, y`), and `split_runs` is internal to `plans_frame.cpp`, so the A2 case goes through a new public seam `plan_split_runs(points, closed, all_bad)` in `worldgen/derive/plans.hpp` (a test seam; the stage does not call it).
- The P6-08 tests' version switch (`p6_08_api.hpp` `GENERATOR_SPEC`, `cli_plans_test.cpp`) moved to 0.55.0; see section 6 for the superseded cases.

## 3. Lead rulings applied

- L-B1: the burial ground is bound by invariant 10. The reference's B-28 exemption is withdrawn (reference `invariant_failures_055` now tests use 16), and the reference places the burial ground only street-clear, as the engine did (impl note 18). See R-2 for the search.
- L-B2, L-B3: the reference already followed the implementation (`cut_main` cuts main streets only; `part_fronts(no_access=True)` is B-12 = impl note 17). No change.
- L-B4, L-B5: tests only; no generator change.
- L-B6: see R-3. Measured below.
- L-B7: see section 5.

## 4. Readings (the spec is silent or self-contradictory; the simpler rule taken in both the generator and the reference)

Each changes world bytes against the branch heads as merged; each is in the C++ stage (`worldgen/src/derive/plans_access.cpp`, `plans_parts.cpp`) and in `p6_08_plans_reference.py --055`.

- **R-1 Square-front slots use the placed square's own axis** (5.2.1). The spec writes s_j = k0 + 4j and axis k0, but says "for side j" of the square and lets C_q be a centre found by 6.1, whose axis is the street's bearing in step (ii), not k0. Built as the engineer did (impl note 5): s_j = a_q + 4j, axis a_q (a_q the square's axis; a_q = k0 for a square at C). The reference (B-9) followed k0 and differed in 4 of 15 check worlds. Spec 5.2.1 to read a_q.
- **R-2 Burial-ground search** (L-B1, "calibration may widen its search"). When the 16 m plot on the tomb's cell is crossed by a street or bridge (R-6) or wet (R-3), it moves by off(r, k) for r = 2, 4, ..., 16 and k = 0..15 (r first) to the first place whose corners are built, which is street-clear, dry at every metre and holds no other plot's raster point; none: unplaced, counted in `plans.landmarks_unplaced`. Measured on seeds 0 to 37: shifts up to 6 m leave 9 of 70 unplaced once R-3 applies (12.9%), up to 10 m 8, up to 16 m 3 (4.3%). The burial ground then stands at or beside its tomb's cell. A constant, not a tuning field (adding one would change the field and meta-key counts of 13); the lead may prefer a field.
- **R-3 Nothing on wet ground** (L-B6). With `frontage` 1, a plot (every use, below plots and the burial ground included) and, always, a lot row fits only if no integer metre point of its closed quadrilateral is wet (`plan_wet`: open water or river). The 2 m raster alone let 1 m points of plots and lots lie on water: on seeds 0 to 37 at the merged heads 1 lot row and 7 burial grounds had a wet 1 m point (civic plots, squares and other plots none); with R-3, none in 200 worlds (section 7).
- **R-4 An access lane does not pass strictly inside the plot it serves** (5.3 excludes P from its obstacle test; invariant 10 binds every plot). Seen on burial grounds (2 of 15 check worlds: the lane from the near edge's midpoint ran back across the plot to a street behind it).
- **R-5 A lot is tested as part of its row as stored.** A stored row is the quadrilateral from F_rs to F_{l''+1}, which is not exactly the union of its lots (rnd), so a row point could lie on a reserved cell, on water or beside a street sample although every lot fitted. The tests of 7 (3) are made on the quadrilateral from the first lot of its row (F_rs, rows split at `lot_run_max`) to F_{l+1}, and that quadrilateral is marked.
- **R-6 Bridges count as streets for the burial ground.** It has no raster test, and a bridge part (a straight chord over the river) may leave its street's samples; a bridge crossed one in seed 19. The bridges of the streets laid when it is placed are tested with the streets.
- **R-7 A lot row must front its street.** A chord is a run of segments of equal D16 bearing, so it may bend away from the street (seed 18: a ring street's kink of about 6 m), and a row along the chord did not front its street (invariant 12, 7 failures in 5 of 38 worlds). The row as stored (R-5) must front the street piece by 3.

- **R-8 `gate_shore_m` absent reads 16, and the segment test runs only above 16** (4.2; the test writer's B-1). The engine stored an absent field as an off value 0, which made the stored tuning differ from the spec's table (absent 16) and from the reference. Now absent = 16 (`Field::optional`), the point test at b_k + `gate_shore_m`, the segment test when it is above 16; a given 16 equals absent. No shipped world moves (shipped 32).
- **R-9 PL0 cannot be reached from a world file.** `plans_end_year` and the history tables' end year both read meta `history_end_year`, and the world reader refuses a value that differs from `param.history_span` before any plan check. The C++ reader test drops its `end_year` corruption (the reference keeps it, moving its own tables' copy); PL0 stays as a guard.
- **R-10 With `frontage` 0 a below plot still gets its tunnel at placement** (5.4 "laid at each placement", as the reference's B-21): the P6-08 slot search places the plot, and a tunnel kit's below plot then gets a tunnel when one is found; placement does not depend on it. Found by the `plans-frontage-off` golden (44 tunnels missing, 49 landmarks unreached); shipped worlds (frontage 1) do not move.
- **R-11 An access lane of length 0 is none** (5.3 sorts pairs with |m_j - q|^2 <= `access_max_m`^2; the engine required > 0). A zero-length lane is a degenerate street part; the reference now skips it too. Found by the `plans-sliver` golden (one lane).

Generator defects found and fixed in integration (not readings): `plans_tuning_from_meta` gave a generic meta error for a plans value out of range where PL6 says `meta differs` (A1); `PlanIndex::fronts` returned false for every lot row (3: a lot row fronts the street its ref names).

Test-side fixes (the test writer's files, bindings only): `without_fields` (p6_08b_api.hpp) now writes an absent field's absent value, as the data loader does, instead of removing the name, which made the engine throw `Record::get: no such field`; invariant 12's reserved cells in `p6_08b_checks.hpp` take the burial ground's cell from its plot's ref (the tomb), not every tomb of the settlement (a caster's tomb may lie at its tower), as the engine and the reference do; the grids `b_temple_front_lots` and `b_lot_run_max` pin `lot_w 8 lot_d 14`, the kit values their hand-worked expects were written for.

## 5. L-B7: dwarven fortresses without a square

Within [B] the floor square (6.1) is a surface plot with an access lane; a square below with a tunnel is [C] 10.2 (gate-only holds). So nothing is changed here; the count is reported (section 7) and left to P6-08c.

## 6. Goldens

- `p6-08b-plans.txt` re-recorded from the reference (`--055 golden`, `golden --check` same, `selfcheck` 0 failures) after the calibration and R-1 to R-11.
- P6-08 tests: the switch moved to 0.55.0 and the superseded cases retired (`P608_RETIRED_AT_055`): P6-08 14/15 shipped data, 16 schema 30 and 78 meta keys, 18 reader texts, 20 report v13, the four golden world and grid cases, and the CLI report v13 case. P6-08's unit and property cases still run on the 0.55.0 stage; `plans-054` of P6-08b holds 0.54.0's plans byte for byte. `p6-08-plans.txt` is unchanged.
- Older goldens by L-M1 (commit 43e338a9): p3-01-data, p3-07-report, p4-01-timeline, p4-04-markers, p4-05-browser, p6-07a-rock re-recorded from their references; p6-02, p6-04a, p6-06a, p6-07, p6-07b constant lines only (their `golden` command needs input worlds; the 0.54.0 precedent changed only those lines). No non-version line moved. The 35 `hgrid` lines of p6-07b-floor are untouched.
- Older C++ test constants at 0.55.0 (commit 62703a2a), with the empty-world and test-pattern hashes, the p0_04 plan_kit DDL, and the ferry data root's plans and kits copied from `game/data`.
- p0/p1/p3-worlds.txt re-recorded after `world-hashes.sh local linux-gcc-release linux-clang-release`: all 23 cases identical; `expect` passes.

## 7. Calibration and census

Calibration (lead's step 6: kit values only, seeds 0 to 37, reference census with `--tuning <dir>`; three sweeps of four allowed):

| sweep | elf lot_w x lot_d | goblin | orc | human | towns >= 12 lots elf / goblin / human / orc | PB8 |
|---|---|---|---|---|---|---|
| shipped by the engineer | 12 x 14 | 6 x 8 | 10 x 12 | 8 x 14 | 90/154, 528/1152, 231/280, 49/117 | - |
| k1 | 10 x 12 | 5 x 6 | 8 x 10 | 8 x 14 | 125/154, 806/1152, 231/280, 83/117 | 69.9% |
| k2 | 8 x 10 | 4 x 6 | 6 x 8 | 6 x 10 | 143/154, 959/1152, 279/280, 115/117 | 87.4% |
| **k3 (shipped)** | **8 x 12** | **4 x 6** | **6 x 10** | **6 x 12** | 139/154, 959/1152, 276/280, 114/117 | 85.6% |

k3 keeps k2's counts with deeper plots (lots of 48 to 72 m^2 rather than 24 to 60). Burial search: shifts up to 16 m (`bs` 16 in both), unplaced 3 of 70 at seeds 0 to 37. Floor sizes unchanged: the floor misses outside dwarven fortresses are sliver plans (R 18 to 27 m) where the last resort, side 6 with an access lane, finds no room. Dwarf and faerie kits unchanged.

Census at the calibrated values, seeds 0 to 99 (A) and 100 to 199 (B) at 1024, reference census on the stored inputs:

| target | bound | A | B |
|---|---|---|---|
| PN1, PB2 invariants 1 to 15 | 0, hard | 0 | 0 |
| PN4 reach 60% of 2R | >= 92% pooled | 100.0% | 100.0% |
| PN5 seats / landmarks unplaced | >= 99% / <= 2% | 99.91% / 0.39% | 100% / 0.23% |
| PN11 three tables median / max | <= 384 / 640 KB | 132 / 204 KB | 132 / 188 KB |
| PB1 landmarks_unreached | 0, hard | 0 | 0 |
| PB3 towns, cities with a square | 100%, hard | towns 4529/4531, cities 303/303 | 4718/4719, 311/311 |
| PB3 villages with a square | >= 98% pooled | 99.7% | 99.7% |
| PB4 civic plots: villages, towns, cities | 100%, hard | 2720/2728, 4529/4531, 303/303 | 2824/2833, 4719/4719, 311/311 |
| PB5 uses 11 to 13 fronting directly | >= 85% pooled | 99.9% | 99.9% |
| PB6 fill < 500 / < 250 | <= 10% / <= 0.5% | 0.45% / 0.28% | 0.36% / 0.23% |
| PB8 poorest plan at its lot floor | >= 98% pooled | 85.7% | 84.4% |
| PB9 poorest world: square, civic uses, lots, distinct civic | 1, 3, 20, 4 | 1, 3, 31, 6 | 1, 3, 30, 6 |
| PB10 shore gates | 0, hard | 0 | 0 |
| PB11 recentred, fill fell | reported, 0 | 1807, 0 | 1785, 0 |
| L-B1 burial grounds unplaced | <= 5% (lead) | 6/176 (3.4%) | 4/168 (2.4%) |
| L-B6 parts with a wet 1 m point | 0 | 0 of 154,089 | 0 of 155,147 |
| towns >= 12 lots elf / goblin / human / orc | lead's aim | 365/398, 2588/3079, 660/673, 313/326 | 350/392, 2675/3231, 669/686, 328/344 |

Misses: PB3 and PB4 (hard) by two towns in A and one in B, and by 8 and 9 villages: sliver plans and goblin towns too narrow for the floor's last resort (L-B7 counts below); PB8 at 85% against 98%: goblin towns (84% with 12 lots) and villages at 4 lots are bound by room, not lot size (k2 and k3 give the same goblin count at 4 x 6). Reported, not looped (cap of four sweeps).

L-B7 (kit/kind/standing, plans of a floor kind without a square), pooled: dwarf fortress 3/5/1 346 and 3/5/0 31; goblin 2/5/1 9, 2/2 10, 2/3/1 2; faerie 4/2 7; human 5/2/1 1; orc 6/2/1 5; dwarf 3/2 2, 3/3/1 1.

## 8. For the spec's as-built revision

5.2.1 a square-front slot's axis is the square's own (R-1); the burial ground's search, its bridges and its own lane (L-B1, R-2, R-4, R-6); the 1 m dry test for plots and lots (R-3, L-B6); lots tested as stored rows that front their street (R-5, R-7); `gate_shore_m` absent 16 and the segment test above 16 (R-8); PL0 unreachable from a file (R-9); tunnels with `frontage` 0 (R-10); no zero-length access lane (R-11); PL6 range failures read `meta differs`; `PlanIndex::fronts` covers lot rows; invariant 10 includes the burial ground; the calibrated `lot_w` and `lot_d` of 15; the PB3, PB4 and PB8 misses of section 7 and L-B7 for P6-08c.
