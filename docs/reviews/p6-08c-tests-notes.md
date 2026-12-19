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
