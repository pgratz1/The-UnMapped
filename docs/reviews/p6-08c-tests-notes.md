# P6-08c kit character and the faerie veil [C]: test writer's notes

Spec `docs/specs/p6-08b-richer-race-kits.md` r3, the [C] sections and the unmarked sections as they apply to [C]. Written from the spec alone, before reading the implementation; the rulings of section 29 and the 27b/28b recommendations are taken as binding.

## Files

- Reference `worldgen/tests/reference/p6_08_plans_reference.py`, mode `--056` (`use_056()`). It covers every [C] rule of 10.0 to 10.13 and 11 in integers, in the order of 10.0. Its commands:
  - `golden`, `identity`, `vectors`, `fixtures` and `selfcheck`;
  - `check-world` with invariants 1 to 23;
  - `census` with PC1 to PC21 and the [B] targets;
  - `draw`.
  The 0.54.0 mode and `--055` still reproduce their goldens byte for byte.
- `worldgen/tests/data/plans/grids-p608c.txt`: hand grids C1 to C19. Some grids have variants (c06b, c11b, c15b, c15c, c16b, c17b).
- Fixture roots `worldgen/tests/data/plans/p608c-{small,055,gate-only,veil,great,needle,floor}`, written by `--056 fixtures`.
- Golden `worldgen/tests/golden/p6-08c-plans.txt`, from the reference only. It holds:
  - the vectors and the 24.1 example;
  - the 117 fields, 61 kit fields, 130 meta keys and absent values;
  - 84 reader lines (load and verify for each corruption);
  - 25 grids;
  - 14 world cases.
- Golden `worldgen/tests/golden/p6-08c-identity.txt`, recorded with the 0.55.0 CLI of the p6-08b build tree.
- C++ adapter and checks:
  - `worldgen/tests/derive/p6_08c_api.hpp` and `p6_08c_api_impl.hpp` (switch `UNMAPPED_P608C_API`);
  - `p6_08c_checks.hpp`: the port of the [C] vectors, ring recovery and invariants 16 to 23;
  - `p6_08c_property_common.hpp`.
- C++ test files:
  - `derive_plans_p608c_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp` (slow suite `plans-p608c-slow`), `_property_a_test.cpp` and `_property_b_test.cpp`;
  - `tools/worldgen-cli/tests/cli_plans_p608c_test.cpp` (slow suite `plans-p608c-cli-slow`).
- Test code changed:
  - `p6_08_checks.hpp`: the `ScanRules` hooks `ring`, `arc_as_lane` and `below_square`.
  - `p6_08b_checks.hpp`: `Rules055` with `c056` and `ring`, and the [C] cases of invariants 10 to 14.
  - The old behaviour is the default.
- CMake:
  - library SHARD lines `plans-p608c`, `-unit`, `-golden`, `-property-a` and `-property-b`, and `SLOW slow-plans-p608c`;
  - CLI SHARD `plans-p608c`;
  - the CLI test target now links `unmapped::sqlite3`, because one case edits a world copy by SQL.

## What ran

- Reference:
  - `golden --check` in the 0.54.0 mode, and `--055 golden --check`: both "same".
  - `--056 selfcheck`: 0 failures. It runs every grid's expects, invariants 1 to 23 on the golden worlds, the reader corruptions and the data checks.
- Census `--056` on shipped seeds 0 to 9 at 512 (0.55.0 inputs):
  - invariants 1 to 9 and 16 to 23: no failures;
  - PC1 94.7%, PC2 94.5%, PC3 83.9%, PC5 35 veiled, PC6 0 holds without a square, PC8 98.4%, PC9 4/4;
  - PC10: orcs 13/51 (see C-23), humans 28/31;
  - PC12: no town without a dwelling;
  - PC15 53/54, PC17 11/11, PC18 96.1%, PC19 1.3%.
  - Two invariant-15 failures led to reading C-24, and the reference was changed.
- C++ build on `linux-gcc-release`, the partition checks and the new entries: these skip until integration.

## Readings (need a lead ruling where marked)

- C-1: towers count as plots in later obstacle tests (10.5 marks a stored tower as a plot).
- C-2: the dwelling floor (b) marks as it keeps.
- C-3: the trunk ring keys are (s, ring, position).
- C-4: the A2 guard of PL0 checks the keys that are present. A missing key is PL6's.
- C-5: `load`'s PL6 compares only the counter `plans.empty`. The other counters are compared by PL7.
- C-6: a counter mismatch in `verify` gives "meta differs".
- C-7: PL2 reads decay and stone from the meta tuning, the history and the rock layer, without recomputing a plan.
- C-8: a stored plan does not show a_s or whether it is gate-only, so the scan recovers the build ring from the stored surface (part 2) less the wall inset. A walled plan with no wall part and a ring within `gate_only_m` counts as gate-only. An unwalled gate-only plan cannot be told apart in a stored world, so the counter bounds only the walled ones.
- **C-9 (ruling).** `p608c-055` cannot equal 0.55.0 byte for byte, against what 25.6 says. The below square of 10.2 (c) and the landmarks 24 to 29 of 10.7.2 have no field that switches them off. On seed 0, two plans of 43 move (p13 a landmark, p14 a below square). The golden records them as `differs_055`, and the C++ test checks the other plans against the P6-08b golden.
- C-11: arcs (kind 5, use 7) are held to invariant 5 as lanes.
- C-12: invariant 19 is taken to mean that a gallery's far end is a sample of the segment from W_k to C + off(((r_k − 2) div 2) × 2, k).
- C-19: the reference does not compute PC11.
- C-20: some grid expects state presence or a count, not the hand-worked geometry.
- C-21: the gate-only fixture lowers `gate_only_mm` to 2000. Shipped worlds offer little steep ground.
- C-22: the veil fixture gives humans a veil.
- **C-23 (ruling).** Towers against the footprint. The gate towers, centred at G ± off(half + tm/2, k + 4), and the wall towers on W_k are refused by "corners inside V" at the shipped `tower_m` 6 wherever the footprint lies only a few metres beyond the wall.
  - For orcs (inset 2) no tower is ever stored on flat ground (grid c19).
  - PC10 asks for at least 4 towers on walled orc plans. The census measures 25.5%.
  - The spec, or the orc tuning, needs a fix.
- **C-24 (ruling).** The needle cap of 10.9 runs after recentring and shrinks the footprint, so a recentred, capped plan can lose its anchor. This breaks invariant 15 as written (seeds 1 and 9 at 512). The reference now applies the anchor test only to plans the cap left alone.
- R-9: `end_year` (PL0) and `kit_short` (a 42-column kit row) cannot be made in a world file. Only the reference checks them. A1 is checked through the world reader.

## What integration must do

1. Bind `p6_08c_api_impl.hpp`. Its guessed names are marked GUESS. Bind `engine_grid_facts` to `derive_plan_on_grid`: map `GridSpec` to `PlanGrid` and print the fact lines of the reference's `grid_facts`. Then define `UNMAPPED_P608C_API` in `p6_08c_api.hpp` and in `cli_plans_p608c_test.cpp`.
2. Ship the [C] data with the golden's values (its `field` and `kit_c` lines). Orc `grid` becomes 30. The reference keeps goblin `above` at 600, the first of the calibration values of 10.13; a calibrated value changes the golden world lines, which must then be re-recorded by the reference with the shipped value.
3. Superseded P6-08b cases. `p6_08b_api.hpp` `live()` asks for 0.55.0, so at 0.56.0 every engine-world case of P6-08b skips. Retire them, or move them to the [C] rules:
   - the golden world cases of `derive_plans_p608b_golden_test.cpp`;
   - schema 31 and its 24 kit columns;
   - report v14's key list;
   - the reader corruptions (`kind_13` is now valid);
   - the property scans, which need `rules055_c`;
   - `cli_plans_p608b_test.cpp`.
   The P6-08b fixtures and the cases that read only the golden file stay valid.
4. Re-record by L-M1, with version constants only, the goldens that carry 0.55.0, schema 31 or report v14:
   - `p3-07-report.txt`
   - `p4-04-markers.txt`
   - `p4-05-browser.txt`
   - `p6-02-roads.txt`
   - `p6-04a-prizes.txt`
   - `p6-06a-ferries.txt`
   - `p6-07-hooks.txt`
   - `p6-07a-rock.txt`
   - `p6-07b-floor.txt`
   - `p6-08b-plans.txt` (constants only; its world lines stay 0.55.0's)

   Also check `p3-01-data.txt` and `p4-01-timeline.txt`, since the data content hash moves.
5. Time `-slow-plans-p608c`. If it passes 20 minutes, move the 2048 case to `-slow-plans-p608c-b` (25.6).

## r4 delta (spec r4, lead rulings L-C1 to L-C9)

### Coverage

- **Reference** (`p6_08_plans_reference.py --056`). It follows r4 and the rulings:
  - relief over C and the 16 V_k after the needle cap, and `site_plan.form` (23 columns);
  - `gate_only_mm` 0 or 500..100000;
  - the governing house (use 31) with the search of 10.7.6, stages 1, 2 and the last resort;
  - guild halls (use 32, n_g of 10.14);
  - shop rows (`width` 1, rules (s1), (s2) and the floor of 10.15);
  - the faerie civic list 20, 17, 18, 23;
  - 64 kit fields, 140 tuning fields, 16 counters, 156 meta keys and report v15's ten r4 lines;
  - towers under L-C1 (beyond the footprint, in the map, dry, clear of gates, streets, plots and towers);
  - L-C9: the needle cap is undone when the capped footprint would lose the anchor, and invariant 15 has no exemption.
  - The `--055` and 0.54.0 modes still reproduce their goldens.
- **Fixtures**:
  - `p608c-trade` is new: guild halls per 1,000 people, shop rows only by the floor, halls and shops in villages; golden case `plans-trade-1-512`.
  - `p608c-great` keeps `great_town` 0, so its towns take governing houses.
  - `p608c-055` also restores the faerie civic list 18, 23, 17.
- **Hand grids** (`grids-p608c.txt`):
  - c09 is spec C16 under L-C1: a 12 m tower refused by a lake cell, then stored shifted, with a corner beyond the footprint.
  - c11 shows L-C9 (cap undone). c11c is a cap that keeps the anchor. c19 now stores towers.
  - c20 is spec C13 (governing house on the square).
  - c21 is spec C14 (last resort, stage 4). c21b is a house missed.
  - c22 is spec C15 (the shop floor's order with a distance tie). c22b has shop_m 0. c22c is a village.
  - c24a to c24f are the governing building: a capital city, an old seat, a temple city, a temple town, a capital town, and great and gov both set.
  - c25a to c25d are n_g at 6,000, 2,999 and 3,000 people, and a faerie town.
  - c26 is a mountain hold on hand relief (form 2, no wall, a below guild hall).
  - c26b is a hill hold. c26c and c26d set gate_only_mm at the relief and one above it.
- **Golden**: `p6-08c-plans.txt` is re-recorded from the reference (12,257 lines). It holds the r4 vectors (`gov_word`, `form_word`, `guild_halls`, `shop_s2`, `square_centre`) and the r4 reader lines.
- **C++ tests**:
  - data: 64, 140 and 156 counts; the r4 shipped values; ranges; gate_only_mm 499 refused and 500 accepted; `gov_m is above great_m`; the guild-hall order message.
  - schema DDL: `form` last, and the three kit columns after `great_m`.
  - reader: corruptions of uses 31 to 33, the guild refs, `lot_width_2`, `shop_width_cleared` (load passes, verify fails), `shop_width_set`, the form cases, three meta counters, `meta_guild_halls_order`, and five kit cases.
  - report: the 23 [C] keys in order.
  - words: `plan_gov_word` and `plan_form_word`.
  - PlanIndex: `form`, `guild_halls` and `shops`, and the `plan_text` items.
  - unit: n_g, (s2) and C_q against the golden; hand-worked grid facts.
  - property: the scan of invariants 16 to 26, with 17 (the form), 20 (L-C1 in the map), 22, 24, 25 and 26 exact. Invariant 15 is hard at 0.56.0.
  - CLI: the ten r4 report lines; `render --plan` on a governed town with shops and a hall.
  - CMake is unchanged (no new file); both partition checks pass.

### What ran (r4)

- `--056 selfcheck`: 0 failures. `--055 golden --check` and the 0.54.0 `golden --check`: same.
- `--056 fixtures` and `--056 golden`.
- Invariants 1 to 26 on every 512 golden case (plans-055 on 1 to 15 and 18): none fail. The needle cap was undone in plans-small-1, plans-needle-4 (2) and plans-trade-1.
- `--056 census` on seeds 0 to 9 at 512 (0.55.0 inputs), with no invariant failure:
  - **PC6** mountain (form 2) 39 of 39 standing dwarf plans, against 65 to 85%. The 10.13 quantile gives `gate_only_mm` 34,500 in place of 12,000; this is for calibration.
  - **PC15** great_missed 1, in seed 7 (plan 59).
  - **PC16** 83.1% overall against 90%; governing houses alone 96.9%.
  - **PC22**: every town governed.
  - **PC23** fortresses with a guild hall 94%; guild_hall_unplaced 3.
  - **PC24**: hard 100%; shop_missed 6, all in plans with fewer lot rows than the floor.
  - **PC26** hill 3, mountain 44.
- Release build of the worktree; the `plans-p608c` entries (integrated cases skip) and both partition checks pass.

### Readings (r4)

- **C-25 (needs the lead).** L-C9 is applied literally. The cap is undone whenever the capped footprint does not hold (0, 0), inside or near the boundary, on any plan. r4 defines no counter or report line for it, so the count is in the census only (`needle_undone`). Recommend a counter `plans.needle_undone` in a later revision if the lead wants it visible.
- **C-26.** The governing search's last resort (10.7.6 step 3) runs only with `frontage` 1. With `frontage` 0, P6-08's slot search alone applies, as for every other plot.
- **C-27.** The last resort requires an access lane even for a slot that fronts a street directly. Its scan over free raster points is in (band, d², raster order), which is the same as scanning every point.
- **C-28.** Shop rows are marked after every part is placed (the final ordering). This is the same as step 13, since no later step adds or moves a lot row.
- **C-29.** PL2's form-against-kit check needs the 46-column kit row. A short kit row is left to PL6.
- **C-30.** `form_2_with_wall`: when the hill plan chosen has no wall part, its first gate is turned into a wall part (PL2 runs before PL3, so PL2's message is the first error).
- **C-31.** Invariant 26 is checked exactly: the stored shop set equals the set 10.15 gives. The spec's wording ("or more") allows more rows; the rule gives exactly that set.
- **C-32.** PL5's bound for a guild hall ref (1..`guild_halls_max_<kind>`) uses the plan's kind: the settlement's, or for a ruin its last census before the ruin.
- **C-33.** The shipped `gate_only_mm` stays 12,000 until the quantile rule of 10.13 is run on the engine. The census prints the quantile value; integration re-records the golden with the shipped value.
- **C-34.** Grid names do not follow the spec's numbering: spec C13 to C15 are c20 to c22 and spec C16 is c09.

### What integration must do (r4, in addition to the list above)

1. Bind the r4 names in `p6_08c_api_impl.hpp`: `plan_gov_word`, `plan_form_word`, `PlanIndex::form`, `guild_halls` and `shops` (marked GUESS where the spec does not give a signature). `verify` returns `db::Status` (L-C3); `index_verify` already reads only `ok()` and `error().message`.
2. The grid seam must print the r4 facts as well (`form`, `relief`, `gov_stage`, `guild_halls`, `shop_rows`, `lot_row`, `needle_undone`, `part_beyond_footprint`, and `seat 31`).
3. If the shipped `gate_only_mm` or another r4 value is calibrated, re-record `p6-08c-plans.txt` from the reference with that value (`--056 golden --inputs <0.55.0 worlds>`), never from engine output.
4. `p6_08_checks.hpp` now also reads the census population (`World::census_pop`), and `p6_08b_checks.hpp` makes invariant 15 hard under `Rules055::c056` and admits uses 31 and 32 in invariant 11.
