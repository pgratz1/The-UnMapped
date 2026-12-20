# P6-08c kit character and the faerie veil: determinism audit

Auditor: determinism-auditor. Change: `125cf395..59cfca2f` on `p6/08c-audit` (the integrated stage: generator 0.56.0, schema 32, world report v15, streams 171 `derive.plans.trunk` and 172 `derive.plans.lot`). Scope: `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src`, `game/data`, `tools/lint`. Spec `docs/specs/p6-08b-richer-race-kits.md` r4, sections marked [C]. Also read: lead rulings L-C1 to L-C20, and integration readings R-1 to R-13 with the fix round (`docs/reviews/p6-08c-integration-notes.md` 11).

## Verdict

**Pass with advisories.** No blocking finding. There are five advisories, none of which can change output today.

Of the P6-08b audit's advisories:

- **A1 is closed by ruling.** Spec r4 records it as accepted as built: the stage reads E from the span, the reader reads it from meta, and the world reader's R-9 refusal is the guarantee.
- **A2 is closed.** `plan_checks.cpp` 97 returns `meta differs` for `tuning_bad` straight after the PL0 end-year test, before PL1 reads any tuning.
- **A3 is closed.** `in_plan` (`plan_checks.cpp` 262) tests `ref` against 1..(the number of parts in the plan) before it forms an index, and the bridge check now goes through it too.
- **A4 is closed, both ways.** When `landmarks_b` takes away the square, it also removes the square's access lanes and tunnels, and puts them back at their old indices if the seat fails (`plans_access.cpp` 1040 ff.). `seq_of_owner` now throws `FatalError` instead of returning 0 (`plans_parts.cpp` 795).
- **A5 (coverage) stays open.** It is advisory A5 below.

## What was checked

- **Floating point and platform maths.** None in the new code: `plans_character.cpp`, and the changes to `plans.cpp`, `plans_access.cpp`, `plans_frame.cpp`, `plans_parts.cpp`, `plans_internal.hpp`, `plan_checks.cpp`, `plan_index.cpp`, `plans_draw.cpp`, `plans_report.cpp`, `rows.cpp` and `writer.cpp`. The lint finds nothing.
- **Division and rounding.**
  - Every `/` and `%` in the new code has a numerator that cannot be negative. The cases are:
    - radii times per-mille values (`b_ × alpha / 1000 / 2 × 2`, `r × above_`, `m × needle_permille`, the old seat's side);
    - `16 / galleries`, where `galleries` is 1, 2, 4, 8 or 16 by `plan_kit_values`;
    - `population × court_m2k / 3142`;
    - `rc × 1000 / max(r, 1)`;
    - `population / max(1, guild_hall_pop)`;
    - `lot_w / 2 / 2 × 2`;
    - `(width + 1) / 2`;
    - the unsigned draws `u % 1000`, `x % span` and `(x / span) % span`.
  - Every signed midpoint goes through `plan_rnd`: tower and trunk positions, the L-street corner (`plan_rnd(best, 1024)`), the square's centre and the lot midpoints.
  - Terrace levels use `plan_div` for floor, and `-plan_div(-x, t)` for ceiling.
- **Integer ranges.**
  - In `band`, `|s − C|² × 10⁶` is below 10¹² for any plan radius.
  - The L-street dot product is about 10⁶.
  - The court product is population × at most 2000.
  - Heights are in millimetres, as in P6-08b.
  - No 32-bit products occur: every metre and millimetre quantity is `std::int64_t`.
  - Narrowings are explicit `static_cast`.
  - The GCC release build (with `-Wconversion -Wsign-conversion` as errors) gives no warnings. MSVC C4244 rests on CI (A5).
- **`std::clamp` precondition.** `build_ring` clamps between `above` and `court_max` (`plans_frame.cpp` 512), and does so only when `court_m2k > 0` and `above < 1000`. `plan_kit_values` refuses `court_max < above` in that case, both when the data loads and in the reader's `kit_canonical`. So the precondition holds on every path.
- **Streams.**
  - Exactly two new names, registered last (172 in all).
  - Stream 171 (`plans_character.cpp` 424, 433) is keyed (settlement id, ring j, position i, 0).
  - Stream 172 (`plans_access.cpp` 1407 ff.) is keyed (settlement id, line key, chord, side), with line key = street index, or 4096 + gallery index. These are the spec's keys (10.4, 10.11).
  - The keys are disjoint by stream name, and within a stream they are unique for every plan that has fewer than 4096 street pieces (A2).
  - No sequential generator is used, and `history-sequential-rng` covers `worldgen/src/derive/`.
  - With `lot_vary` 0 no draw is made.
- **Orders and ties.** Every sort ends in a unique key or is a stable sort over a vector built in a fixed order:
  - loops: (d², q, j, i);
  - terrace runs: (|j|, sign, first ray), which is unique within a level;
  - shop candidates: (class, d², position);
  - harbour landmarks: by site id, stable;
  - chapter factions: by id, then unique;
  - arc spokes: sorted, then unique;
  - the last-resort slots: (band, d², raster index) and (d², raster index);
  - the needle cap's median: a sorted copy of the 16 radii.

  The one map is `std::map<int64_t, …>` keyed by terrace level, so it is ordered. No unordered container, pointer key or pointer comparison is used. `find_id` uses `lower_bound` on id-sorted spans.
- **The L-C13 and L-C16 room loop** (`floors_with_room` 465, `room_victim` 540, `removable` 496).
  - Each `room_victim` call that returns true erases exactly one plot. The searches between calls add only plots of uses 30 and 31, or lot rows and trunk rings, and none of those can be a victim. So both loops end.
  - The victim is the highest index in `plots_` (placement order) that passes `removable`, by class:
    1. guild halls;
    2. civic plots, down to one;
    3. landmarks other than seat, old seat, temple and square.
  - `removable` and `remove_plot` read only vectors in placement order, so the order is fixed by the code.
  - `remove_plot` drops the plot's access lanes and tunnels by owner and rebuilds the street buckets. A lane or tunnel that another plot depends on blocks the removal (R-7), so no surviving part can point to a removed owner. If one ever did, `seq_of_owner` throws (A4).
- **Invariants that code could break.**
  - *Anchor inside its footprint (L-C9).* `needle_cap` saves r, v and `rays_cut`, applies the cap, and restores all three when the anchor (plan origin) is neither inside nor within 3 m of the capped star (`plans_frame.cpp` 496). It then counts `needle_undone`. `inside` is the geometric star test on `v_`, so it does not depend on the raster, which is not built yet at step 2.
  - *Towers outside the footprint (L-C1).* `try_tower` (`plans_character.cpp` 57 ff.):
    - refuses a tower with any integer-metre point off the map (line 70), before any ground read;
    - tests dry ground at every metre (`dry_1m`) and street clearance;
    - tests the raster only through `plot_points_all`, whose index range is clamped to ±m2.
    - `mark_plot` and `unmark_plot` use the same clamp.
    - The ground helpers clamp cells and treat off-map points as open water.
    - `reserved_cell_at` returns early off the map.

    So no array is read out of bounds at the map edge.
  - *Nothing on wet ground.* Towers, lot rows (surface and below), the last-resort plots and the below squares all pass `dry_1m`.
- **Threads.** The new `Builder` state is per plan: towers, trunks, terraces, galleries, loops, `nominal_`, `above_`, `form_` and `gov_pending_`. The new code adds no `static` mutable object.
- **History bytes.** The stage newly reads `relations` and `factions` (const spans from `StageContext`) and writes only `plan_kit`, `site_plan`, `plan_part` and `plans.*` meta keys. The identity golden `p6-08c-identity.txt` (recorded with the 0.55.0 CLI) holds every other `hash --detail` line.
- **Rows, schema and meta.**
  - `plan_kit` gains 22 columns and `site_plan` gains 3. The writer binds them in DDL order, and the readers read them in that order.
  - Rows are written in plan id and seq order, as before.
  - Part assembly order is fixed:
    1. tunnels;
    2. loops;
    3. galleries;
    4. lot rows (ref to a street or gallery seq);
    5. terraces;
    6. trunk rings;
    7. towers (ref to first wall or first gate + index; walls and gates are written in vector order).
  - Meta: 140 tuning fields + 17 counters = 157 `plans.*` keys. All are read back by `plans_tuning_from_meta`. PL6 checks `counters_bad`, `plans.empty` and `plans.gate_only`. PL7 compares all 17 counters (defaulted `operator==`) and every row.
- **Absent optional fields.**
  - Every new kit and tuning field is optional, with an `absent` value that switches its rule off: `terrace_mm`, `gate_only_mm`, `court_m2k`, `galleries`, `arc`, `trunk_gap_m`, `tower_every`, `grid_main`, `veil_m`, `lot_vary`, `great`, `guild_halls`, `shops`, `terrace_max`, `trunk_keep`, `chapter_max`, `great_*`, `gov_*`, `seat_near_permille`, `needle_permille`, `dwelling_floor` and `shop_m` all default to 0.
  - With `seat_near_permille` 0 the seat keys keep the 0.55.0 order: the band is 0 for every candidate, and `ray_key` returns the old array.
  - `place_slot` keeps explicit cases for every 0.55.0 use. The new default branch (`ray_key`) is reached only by uses 24 to 32.
  - Exception: uses 24 to 28 and below squares have no off switch (L-C7, A3).
  - The generic loader feeds the defaults of absent fields into the content hash (unchanged mechanism).
- **Reader checks and `PlanIndex::verify`.**
  - `load` still refuses PL0 to PL6: kits, rows, part order, kinds and uses, widths (shop rows width 1, trunk rings width ≥ 1), point counts (towers 4, terraces ≥ 3 distinct, trunk rings ≥ 1), refs, form and walls, and meta. Since L-B14 it no longer recomputes.
  - PL7 (`w.recompute`, `plan_checks.cpp` 452) runs in `verify`. `plans_section` calls `verify` (`plans_report.cpp` 30), so `report --db` refuses a tampered plan. CI runs `report` on every `world-hashes.sh` case and preset.
  - Verified here: a lot row's width set from 0 to 1 in seed 3 at 512 passes PL0 to PL6, but `report` exits 3 with `site_plan: p1 differs from the rules`.
  - Note: verify recomputes by the generator's own path (A1).
- **Text.** Report v15 adds integer lines only (`num`, per-mille as integer division). The new code uses no `%f`, locale or `std::getenv`.
- **Goldens.** `p6-08c-plans.txt` and the `p608c-*` fixtures say they come from `p6_08_plans_reference.py --056`. The commits that touched them are reference re-records (`5017ab54`, `a9d47e4a`, `3123b33e`, `5f78ad5c`).

## Advisories

**A1. PL7 cannot catch a self-consistent generator fault.** `verify` reruns `derive_plans` on the stored inputs and compares the results. So it catches any change to a stored row, but not a fault in the rules themselves (impl note 26: shop rows stored with width 0). Today the only independent guard is the reference's `check-world` (L-C14), which runs on demand, not in CI. Action: consider a slow CTest entry that runs `check-world` on one or two shipped worlds, or keep running it at each plans change, as integration did (49 worlds, 0 differences).

**A2. The lot line key has no bound.** Street pieces use key `si`, and galleries use `4096 + g` (`plans_access.cpp` 1376, `plans_parts.cpp` 776). A plan with 4096 or more street pieces would share draws with its galleries. That is far beyond any plan: seed 3 at 2048 has 4,921 streets over 495 plans. Even then the output would stay deterministic, but correlated. Action (optional): state the bound in the spec, or move galleries to a separate key component.

**A3. Absent fields give the 0.55.0 rule except for the extended landmarks.** `extra_landmarks` always places shrine, sanctum, harbour, old seat and mine plots (uses 24 to 28) at the default `*_m` 6. Below squares (10.2 (c)) are always on too. This is accepted by L-C7 and is not a determinism defect, but the spec's "absent gives the 0.55.0 rule" sentence should name it in the as-built revision.

**A4. The map-edge tower path is not exercised by a world.** In seeds 0 to 19 at 512, the plan nearest the edge is 250 m inside it (seed 11, plan 37). The towered plan nearest the edge is 382 m inside (seed 11, plan 35, 9 towers). Map edges are sea in practice, so the out-of-map branch of `try_tower` (line 70) runs in no generated world. The code guards it correctly (see above). Action: a hand grid with a walled town at the map edge would pin it.

**A5. Coverage, and a cosmetic schema comment.**
- I built no MSVC tree locally. C4244 and the Windows bytes rest on CI scope `stage` (`windows-msvc-release`, `compare-hashes`).
- The debug and asan presets are validation's `world-hashes.sh local`.
- The `SCHEMA_VERSION` comment (`schema.hpp` 28) says "19 kit character columns, … veil and veil_welcome". The table has 22 columns, plus `form`. Fix the comment at the next schema touch.

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 27 snippet files, 0 failures.
- Scan: 304 C++ files, 18 CMake files, 0 findings. The new file `plans_character.cpp` is under `worldgen/src/derive/`, so the derive rules (`history-sequential-rng`) cover it.
- I found no new output-path pattern worth a rule: the `std::clamp` precondition is a data-check matter. No lint change.

## Runs

Build tree `~/.cache/the-unmapped/build/p6-08c-audit/linux-gcc-release`, from the worktree at `59cfca2f` with a clean `git status`. Warning-free. Logs and worlds are in `~/.cache/the-unmapped/out/p6-08c/audit/`.

| World | `--threads 1` / `3` / `6` |
| --- | --- |
| seed 3, 512 | `hash --detail` identical; file `abb10c4e…eb74`, `plan_part` `0dac04a5…67ff` |
| seed 4, 1024 | `hash --detail` identical; file `3b9204c0…c9ae`, `plan_part` `abb5a231…955d`; 27.2 s of processor time each |

- **Seed 3 at 2048** (6 threads): generates in 68 s wall, 118.6 s of processor time and 589 MB. `report` exits 0, and so passes `verify`. The plans block shows 495 plans, 728 towers, 1,421 galleries, 11,654 lots below, 17 gate-only holds, 104 trunks, and no missed floor.
- **Seeds 0 to 19 at 512:** `report` passes on all twenty, so `verify` passes on all of them. Map edge: see A4.
- **Tamper:** a lot row's width set from 0 to 1 is refused by `report` (exit 3).

## Delta audit: the sliver rule (r5)

Auditor: determinism-auditor. Change: `59cfca2f..7829330a` on `p6/08c-audit2`. The core is generator commit `f759387a`. The drawing commit `9026a83e` (`plans_draw.cpp`, the CLI's `--no-legend` and `--no-veil`) reaches the `render` PNGs but no world byte. Spec `docs/specs/p6-08b-richer-race-kits.md` r5, 10.16. Also read: integration notes 12 (readings R-14 to R-18). The audit above (A1 to A5, on `59cfca2f`) still stands. This section covers only the delta.

### Verdict

**Pass with advisories.** No blocking finding. There are three advisories, D-A1 to D-A3. None of them can change the bytes of a world the generator writes.

### What was checked

- **Integer only.**
  - `plan_sliver_test` (`plans_access.cpp` 47) uses `plan_fill`, then `plan_isqrt(plan_len2(V_k - V_{k+8}))` for k = 0..7, then `min(across_kind, R_s)`.
  - The grade multiplier `2 * max_grade * grade_m_ / 1000` (`plans_frame.cpp` 336) has non-negative operands. Mode N gives 1000, which is exactly the r4 term.
  - The floor radius `R_s * sliver_floor_permille / 1000 / 2 * 2` has non-negative operands.
  - Every product stays in `std::int64_t`, on metre values bounded by the map (at most 32,768 m at 2048). There is no implicit narrowing: the region cell index is formed after `in_map` and cast to `size_t` from a non-negative value. No float, no `<cmath>`, no `<random>`.
- **No draw.**
  - Modes N, G and R call `rays()`, whose draws are keyed by (s, k) on `derive.plans.shape` and do not depend on C. Mode F draws nothing.
  - No new stream: the stream count is still 172, and the table has no sequential generator.
- **Candidate order and ties.**
  - The list (`plans_frame.cpp` 630) is built in fixed loops (r ascending, then k = 0..15), with exact `PlanVec` equality for de-duplication.
  - The key `std::array{-fill, |P|², index}` is compared lexicographically, and the index makes it a total order. So no tie depends on container order.
  - Within a step, the smallest key wins. Steps run in the spec's order (a), (b) with m = 2000..`sliver_grade_max`, (c), (d).
  - The link gate (`link_gate`, 582) takes the smallest |G_g|², then the smaller ray. This is correct whatever the order of `gates_`.
- **State between candidates.**
  - `save`/`restore` covers `c_`, `gates_`, `k0_`, `wk_`, `r_`, `nominal_`, `v_` and `rays_cut`.
  - For a link test, `build_ring` and `field_gates` write `above_`, `b_`, `w_`, `k_`, `form_`, `gate_only_` and `out_.gate_only`. The evaluation resets the last three, and 10.0 step 3 rewrites the others before any read. No part is stored and the raster is not marked during the ladder.
  - `skip_old_` and `grade_m_` are reset on every path out of `evaluate`.
- **Thread independence.**
  - One `Builder` per plan, which reads only the pre-pass, the region layer and the ground. `derive_plans` adds the per-plan `sliver` counters in plan order.
  - Seeds 53 and 146 at 1024 give byte-identical files with 1 and 6 threads (Runs).
- **Neighbour sets.**
  - `neighbours_`, `nb_old_` and `discs_` are filled in pre-pass order (ascending id). Tests 3 and 4 are conjunctions, so their order does not matter.
  - The `discs_` bound `d <= R_t + move + 2` (`plans_frame.cpp` 183) is exact. Rejection needs D ≤ R_t + |P|, |P| ≤ move + 0.71 (two half-metre roundings in `plan_off`), and d = floor(D).
  - Test 4 rejects `|O_s + P - O_t|² <= R_t²`, as the spec words it (strictly outside).
- **Reader (PL2, PL3, PL6) against the writer.**
  - PL2 recomputes the test from the stored footprint (the first kind-1 part), the stored `cx`, `cy` and `radius` (`radius` = R_s, `cx`/`cy` = C, `plans_parts.cpp` 677), and the kind at the plan year. That kind comes from the same lower-bound census lookup as `plans_prepass` (`plans.cpp` 733 against `plan_checks.cpp` 200).
  - The move bound `(max(move, centre_max, 48) + 1)²` (R-15) is evaluated after per-axis range tests, so it cannot overflow on hostile values.
  - PL3 checks the link form (two points, last (0, 0), sliver 1 to 4, at most one per plan) and its ref (R-14).
  - PL6 checks each counter against the plans with that value. Absent tuning (every field 0) passes every footprint, so worlds written before r5 still read.
- **Schema 32 amended in place.** `origin/main` has `GENERATOR_VERSION` 0.55.0 and `SCHEMA_VERSION` 31, so schema 32 has never been on main and amending it in place is legitimate. Column 24 `sliver` comes last in the DDL, in the writer (24 bound integers) and in the row reader. Meta keys: 150 tuning fields + 22 counters = 172 `plans.*` keys.
- **Golden files.** In `p3-07-report.txt` and `p4-01-timeline.txt`, every changed line is a `table site_plan` line, from `c69a9157…` to `cbb03264…` (34 and 35 lines). `p4-04-markers.txt` and `p4-05-browser.txt` change one `site_plan` line each. `p3-01-data.txt` moves the three data-root hashes, which is expected: the content hash holds the defaults of absent fields. The `p0`, `p1` and `p3` world hashes move with the schema.
- **Drawing (`9026a83e`).** No float, transcendental, unordered container, clock or thread among the added lines. The legend glyph bit test shifts an unsigned value.
- **Lint.** 304 C++ files, 18 CMake files, 0 findings; self-test 27 snippets, 0 failures. The delta has no pattern worth a new rule, so the lint is unchanged.

### Advisories

**D-A1. PL2 runs `plan_fill` on `cx`, `cy` and `radius` that no earlier check bounds** (`plan_checks.cpp` 211). For a plan with `sliver` 0 or 5, nothing bounds `cx`, `cy` or `radius` before PL2 calls `plan_sliver_test`. PL1 (`plan_checks.cpp` 133) tests neither the centre nor the radius. On a hand-edited file with values near 2^31 or above, `plan_cross` and `6284 * r_s * r_s` (`plans_access.cpp` 41, 44) overflow `int64`, which is undefined behaviour. The reader's verdict on such a file could then in principle differ between compilers. The same applies to `moved_m` and the report's `x * x + y * y` (`plan_index.cpp` 900, `plans_report.cpp` 240), though those run only after a successful load. Generated worlds are not affected. Action: before PL2, bound `|cx|` and `|cy|` by the PL3 point bound, and `radius` by `r_max` of the kind (or require `radius` = R_s from the pre-pass).

**D-A2. The separation-filter argument of 4.1 and 10.16.2 is not exact by a fraction of a metre** (`plans_frame.cpp` 169).
- The filter keeps t when floor(D) < 2 × (Rcap_s + reach) + gap.
- A point at distance ρ from O_s is bound by t only when D < 2ρ + gap. A walked point can lie at ρ up to Rcap_s + |P|, and |P| can reach `reach` + 0.71 (R-15).
- So a plan t with D in [X, X + 1.4), where X = 2 × (Rcap_s + reach) + gap, could bind such a point but is filtered out.
- This is deterministic, and the generator follows the spec's formula letter for letter (so does the reference: 0 differences in integration 12.3). It was already true at 4.1 with `centre_max_m` 80.
- Action (spec, as-built revision): either state the filter as a definition rather than an "adds nothing" argument, or widen it to 2 × (Rcap_s + reach + 1) + gap at the next change that alters plan bytes.

**D-A3. Coverage.**
- Steps (c) ruin and (d) floor, and `sliver` 5, occur in no generated world (integration 12.4). They are covered only by hand grids C20 to C22b.
- MSVC rests on CI scope `stage` (`windows-msvc-release` with its hash comparison), as A5 above.
- Observation for the spec, not a determinism matter: in a ruin-relaxed plan, `skip_old_` relaxes only the frame's walk and placement. The later steps (plots, towers, the link's allowed test) use the full allowed test, so they still keep off an old ruin's ground.

### Runs

Build tree `~/.cache/the-unmapped/build/p6-08c-audit2/linux-gcc-release`, from the worktree at `7829330a` with a clean status. Warning-free (`-Wconversion -Wsign-conversion` as errors). Logs and worlds are in `~/.cache/the-unmapped/out/p6-08c/audit2/`.

| World | `--threads 1` against `6` | Plans |
| --- | --- | --- |
| seed 53, 1024 | file bytes and `hash --detail` identical; file `b0b3edd8…bc86c`, `site_plan` `e63cafb5…64dd1` | moved 1, steep 1, links 2, moved_max 159 m |
| seed 146, 1024 | file bytes and `hash --detail` identical; file `83aedbc4…bae4`, `site_plan` `70716e59…be2e` | moved 7, steep 1, links 8, moved_max 176 m |

`report` passes on both worlds, which includes `verify`. In copies of seed 146, `report` refuses four edits of `site_plan.sliver`, each with exit 3:

| Edit | Refusal |
| --- | --- |
| a moved plan (69) set to 0 | `p69 part 6 is malformed`: its link with sliver 0, PL3 |
| a plain plan (1) set to 5 | `p1 sliver differs`, PL2 |
| a plain plan (1) set to 1 | `meta differs`, PL6 |
| plan 69 set to 6 | `p69 sliver differs`, PL2 |
