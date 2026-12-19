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
- **R-3 Nothing on wet ground** (L-B6). With `frontage` 1, a plot (every use, below plots and the burial ground included) and, always, a lot row fits only if no integer metre point of its closed quadrilateral is wet (`plan_wet`: open water or river). The 2 m raster alone let 1 m points of plots and lots lie on water: on seeds 0 to 37 at the merged heads 0 of 9,013 civic plots ... (see section 7 for the before and after counts).
- **R-4 An access lane does not pass strictly inside the plot it serves** (5.3 excludes P from its obstacle test; invariant 10 binds every plot). Seen on burial grounds (2 of 15 check worlds: the lane from the near edge's midpoint ran back across the plot to a street behind it).
- **R-5 A lot is tested as part of its row as stored.** A stored row is the quadrilateral from F_rs to F_{l''+1}, which is not exactly the union of its lots (rnd), so a row point could lie on a reserved cell, on water or beside a street sample although every lot fitted. The tests of 7 (3) are made on the quadrilateral from the first lot of its row (F_rs, rows split at `lot_run_max`) to F_{l+1}, and that quadrilateral is marked.
- **R-6 Bridges count as streets for the burial ground.** It has no raster test, and a bridge part (a straight chord over the river) may leave its street's samples; a bridge crossed one in seed 19. The bridges of the streets laid when it is placed are tested with the streets.
- **R-7 A lot row must front its street.** A chord is a run of segments of equal D16 bearing, so it may bend away from the street (seed 18: a ring street's kink of about 6 m), and a row along the chord did not front its street (invariant 12, 7 failures in 5 of 38 worlds). The row as stored (R-5) must front the street piece by 3.

## 5. L-B7: dwarven fortresses without a square

Within [B] the floor square (6.1) is a surface plot with an access lane; a square below with a tunnel is [C] 10.2 (gate-only holds). So nothing is changed here; the count is reported (section 7) and left to P6-08c.

## 6. Goldens

(filled in below)

## 7. Calibration and census

(filled in below)
