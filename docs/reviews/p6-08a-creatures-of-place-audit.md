# P6-08a creatures of place and land moods: determinism audit

Auditor: determinism-auditor.

- **Change:** `9b3a24f5...a4d10971` on `p6/08a-creatures-of-place`. This is the integrated stage: generator 0.57.0, schema 33, world report v16, streams 173 to 176.
- **Scope:** `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/cli.cpp`, `game/data` and `tools/lint`.
- **Spec:** `docs/specs/p6-08a-creatures-of-place.md` r1, sections 2 to 7 and 9 to 16.
- **Also read:** the impl notes (readings E-1 to E-12), the integration notes (I-1 to I-3), and lead rulings L-1 to L-9. Those rulings are decided and are not reopened here.

## Verdict

**Pass with advisories.** No finding blocks the merge. There are six advisories. None of them can change output on any platform today.

## What was checked

- **Floating point and platform maths.** None in the new code. The files checked were `moods.cpp`, `moods_internal.hpp`, `mood_checks.cpp`, `creatures.cpp`, `creatures_anchor.cpp`, `creatures_internal.hpp`, `creature_checks.cpp`, `derived_world.*`, `land_mood_index.cpp`, `creature_index.cpp`, `creatures_report.cpp`, `creatures_draw.cpp`, `kinds_creatures.cpp`, and the additions to `markers.cpp`, `report.cpp`, `rows.cpp`, `writer.cpp`, `stage.cpp` and `cli.cpp`. Heights are read only through `height_mm`. `h_m` uses `floor_div`, and the index text uses an explicit floor for negative values. The lint finds nothing: 324 C++ files, 18 CMake files, 0 findings, and the self-test passes.
- **Random streams.**
  - The only draws are `history::draw` on streams 173 to 176, called through `stream_key(seed, name)`. They are registered at the end of `all_stream_names` (176), so no earlier stream moves.
  - The keys match spec 12:
    - foci: (1, region, j, 0);
    - sites: (1, site, 0, 0);
    - bridges: (2, road, run, 0);
    - patches: (3, patch, 0, 0).
  - `w0` is the pass number. Every key comes from a stored id or index, and nothing is drawn sequentially.
  - The fill test `fill % 1000U < f` (`creatures_anchor.cpp` 541) is spec 2's `chance(d, f)`, done on the unsigned 64-bit draw. `weighted` runs over lists in ascending kind id or ascending cell index.
  - Draws are made before the taken-cell test, so the order of those two steps cannot change a later key.
- **Unordered containers and pointer values.** There are none. All lookups are `by_id` or `lower_bound` binary searches over rows in key order. The only pointers kept are into `in.rules`, `inst.raws` and `instances_`, and none of these is resized while a pointer into it is alive (`pass` and `floor` only set `inst.placed`). No order depends on an address.
- **Sort keys.** Every sort is `std::stable_sort`, either on a total key or on a partial key over an input whose order is defined. The cases are:
  - The mood intents sort on (`source`, `cause`, k). This key is total, and a duplicate is fatal (`moods.cpp` 802).
  - Site views sort on id, which is unique across both site tables.
  - Creature definitions sort on key, by byte order of `std::string`. `char_traits<char>::lt` compares as unsigned char, and keys are ASCII by grammar.
  - Faerie civilizations, depth pairs, lake ids and biome keys sort on whole values.
  - These sorts use partial keys over defined input orders:
    - `region_control` rows within one region sort on `from_year` (475). The writer refuses a repeated (region, from_year), and the input is already in that order.
    - Tower events sort on site, over input in event-id order (183).
    - Prizes sort on site, over input in prize-id order (206).
    - Battlefield cells sort on battle, over input in derived-site order (888 and `derived_world.cpp`).
  - The floor's choice key is (kind-short rank, gentle rank, −effective weight, instance index, kind). An instance holds at most one raw per kind, so (instance, kind) is unique and the key is total.
- **Integer ranges and L-3.**
  - **Effective weight.** `weight` is at most 1000 and `prize_fit_permille` at most 10000, so the first product is at most 10⁷, and at most 10⁴ after `/1000`. Times `new_kind_permille` (at most 10000) that is at most 10⁸. Both products go through `checked_mul`, the multiply comes before each division as L-3 requires, and every operand is positive, so `/` truncates exactly as `div` does.
  - **Choosing the best rule before the new-kind factor is applied (lines 332 and 520) is equivalent to spec 6.1.** For a factor of at least 1000, ⌊w·f/1000⌋ is strictly increasing in w, so the order of rules and the ties broken by `seq` come out the same.
  - **Cap.** The cap is `world_max` (at most 64) × max(1, N²/1048576), computed through `checked_mul` (line 102).
  - **Representative cell.** The centroid sums are at most 128² × N, and `representative` is only called when `count` ≥ `min_cells` ≥ 1, so it never divides by zero.
  - **Squared distances.** These go through `checked_mul` (`isq`).
  - **No 32-bit products.** Cell indices are formed in `size_t` or `int64`, and every narrowing is an explicit `static_cast`.
  - **Warnings.** GCC and Clang release build with `-Wconversion -Wsign-conversion` as errors and give no warning.
- **`std::clamp`, `std::getenv`, time, threads.** None of these appears in the new code. Both stages run on one thread.
- **Row order and tables.**
  - The writer enforces the row order of every new table: `require_next_id` for `land_mood`, `creature_kind` and `creature_place`, and `require_next_pair` for `creature_rule`.
  - Meta keys go into a `std::map`, so they are written in key order.
  - `moods` writes only `land_mood` and its meta keys. `creatures` writes only its three tables and its meta keys (`moods.cpp` 940 to 946, `creatures_anchor.cpp` 792 to 806).
  - Nothing in the new code writes to `dungeon`, `dungeon_prize`, `derived_site`, `land_mark`, `road`, the plan tables, or any history table or layer. The identity case against `p6-08a-identity.txt` passes (integration notes 6).
  - The stage recomputes the land-mark intents and refuses any difference from the committed rows (L-4).
- **Meta, and readers that recompute.**
  - All 26 `derive.moods` fields and all 25 `derive.creatures` fields are written as meta keys through the `FIELDS` tables, along with the 2 and 4 counters (28 and 29 keys, L-1).
  - `moods_meta_from` and `creatures_meta_from` read every key in canonical decimal and refuse a value outside the field's range.
  - Both readers rebuild their inputs from the world, not from the content (`derived_world.cpp`):
    - the marks tuning and the rock tuning come from meta;
    - the creature kinds and rules come from the stored tables;
    - E comes from meta.
  - The readers then rerun `derive_moods` and `derive_creatures` and compare row by row (LD5, CP7), and compare the counters (LD6, CP8).
  - A `DerivedWorld` cannot be copied and lives on the heap, so the spans it hands out cannot dangle.
- **Cross-compiler evidence.** The integrator's `world-hashes.sh local linux-gcc-release linux-clang-release` run gave identical results on all 23 cases. Every case with history now runs both new stages. MSVC is covered only by CI (A5).

## Advisories

- **A1. A row on region 0: the generator accepts it, the reader refuses it.**
  - `point` (`moods.cpp` 304 to 310) fails only when (x, y) lies outside the map. A source whose cell has `region` layer 0 would get a row with `region` 0.
  - LD2 (`mood_checks.cpp` 37) then calls that row "a bad value", because `region` 0 has no region row.
  - The sources (towers, shrines, temples, settlements, dungeon sites and the centres of land marks) all lie on land, and LD2 passed on all 21 check worlds, so it does not happen today.
  - The failure would be an unreadable world, not a different one.
  - Suggested fix: make `point` treat `region < 1` as fatal, matching E-5 on the creatures side.
- **A2. Ferry runs: wording and a mislabelled comment (L-7).**
  - `bridge_instances` drops a whole maximal bridge run on a `trace` 4 road if any cell in it has water 2 or 3 (`creatures_anchor.cpp` 377 to 387). So a river run that joins the crossing with no land cell between them is dropped together with the crossing.
  - L-7 does not settle this case. The as-built spec 5.1 should say "a run that holds a cell of water 2 or 3".
  - The comment on line 387 cites reading E-9; it should cite E-6.
  - No default world has a ferry.
- **A3. The reader does not run `moods_radii_problem` on meta.**
  - `moods_meta_from` (`moods.cpp` 182) checks only the range of each field. A hand-edited world with `fae_town_base` > `fae_town_max`, or with the blight core per-mille values out of order, passes LD5, even though the data check `moods_radii` refuses that tuning.
  - This cannot crash: `mark_radius` takes the minimum, and `core` is at least 1.
  - Suggested fix: refuse such meta as `meta_value_invalid`, as P6-08c did for the `r_max` case.
- **A4. The report does not clamp a region's bounding box.**
  - `moods_section` uses a region's `x_min` to `y_max` as given (`creatures_report.cpp` 95 to 98). `for_cover` and `foci` clamp the same box to the map.
  - The regions stage writes boxes inside the map, so this is safe. A corrupt `region` row could still index outside the bit array.
  - Suggested fix: clamp the box as `for_cover` does.
- **A5. MSVC is proven only by CI.**
  - C4244 has the same coverage as GCC's `-Wconversion`. Nothing here can show C4018 or C4389 on the new comparisons of `uint16` against unsigned, such as `region_layer[c] >= 1U` (`creatures_anchor.cpp` 141) and `rl[c] > 0U`, although the same pattern already builds on MSVC in `regions.cpp`.
  - The CI `stage` scope with `windows-msvc-release` and its hash comparison is the proof. It is the validation specialist's to run on the exact commit.
- **A6. A third copy of the per-mille chance formula.**
  - `creatures_anchor.cpp` 541 uses `d % 1000 < f`, as spec 2 defines it. `sites_prizes.cpp` 456 uses `history::pick(u, 1000) < p`, and history code uses `chance_detail::chance_pm`. Each is correct for its own spec.
  - The lint rule `history-local-chance` covers only the history directories, so this drift is not caught automatically in `derive/`.
  - The lint was not extended. A rule would flag spec-mandated formulas, so the place to settle this is P6-10, with one helper for derivation.

## Not covered

- I did not run the test suite, a seed sweep or an MSVC build (outside this brief).
- Cost was not audited. Several lookups are linear scans, which affects time only: `tower_empty`, `capital_at`, the CP4 road search, the plan loop for each settlement in `CellFacts`, and the floor's full rescan.

## r2 delta audit

- **Change:** `0b403e58...cb1f9263` on `p6/08a-creatures-of-place` (spec r2, lead rulings L-10 to L-13; generator 0.57.0, schema 33). This covers the 47 files under `worldgen/src`, `worldgen/include` and `game/data` that changed in that range. `tools/worldgen-cli/src` has no change.
- **Verdict: pass with advisories.** Nothing found can change output between platforms, compilers or thread counts.

### What was checked

1. **Friendly pass and hearts** (`creatures_anchor.cpp`).
   - **Permutation.** `friendly_pass()` sorts `(draw(K_K, 5, kind id, 0, 0), kind id)` pairs with `stable_sort`. The key is total.
     - The key space w0 = 5 on stream 175 is separate from the passes' w0 values 1 to 4.
     - The pass's place in `run()` cannot shift any later key, because every key comes from a stored id.
   - **Instance choice.** The key is `(friendly_pass_rank, -effective, instance index)`. It is total, since an instance holds at most one raw per kind.
     - `effective` sees `counts_ == 0` for every friendly kind there, because each kind is placed at most once (`kept`).
     - The pointers into `instances_` are used before `place`, and `place` does not resize the vector.
   - **Hearts.** `heart_instances()` visits `land_mood` rows in ascending id. The dungeon cells are sorted, then binary-searched.
     - The keys are (4, h.id, 0, 0) on streams 174 to 176, as spec 6.3a and table 12 give them.
     - The source filter is `(sources >> source) & 1` on int64, with source between 1 and 26.
   - **Friendly kinds in passes S, B, H and W.** `candidates()` drops them, so those passes make the same number of draws whether or not a friendly kind matches.
2. **Sources filter, eligibility and floors.**
   - **Sources.** `parse_rule` takes the source codes from the 26 keys. `creature_rule_problem` and CP's `rule_values_ok` refuse bits outside 1 to 26, a negative mask, and any mask on an anchor other than heart.
   - **Eligibility.** `creature_eligibility` builds the same site and heart instances with no draw. The report sorts the results before it binary-searches them.
   - **C15 corrupt floor** (`moods.cpp`). The pool comes from marks M4, M6 and M1 that C8 and C9 have not used (a sorted `used` with `contains`). It is ordered by `(class, -strength, mark id)`, which is total.
     - The count `k` matches LD7's count of written rows, because `finish` drops no intent.
     - Intent keys `(source, cause, k)` stay unique. Promoted marks use the mark id, and C13 and C14 use the event id, each under its own source code.
   - **Creature floor.** The key `(f0, rank, new, gentle, -eff, i, kind)` is total. Candidates that serve no open shortage are skipped before the key is built.
3. **Drawing** (`creatures_draw.cpp`).
   - Integer only. `luma` is `(299r + 587g + 114b) / 1000` on uint32. The contrast test is `|d| < 48` on int32, and the dark colour is each channel `/ 2U`.
   - `blend` truncates (`/ 16U`, the `+8` removed). The edge ring uses Chebyshev distance 2.
   - Nothing depends on the platform.
4. **T26** (`hooks.cpp`).
   - **Giver.** `nearest_town` takes the smallest squared Euclidean distance over `standing_` in ascending id, and a tie keeps the smaller id.
   - **Order and cap.** Rows go in ascending place id. The cap counts rows kept, and the rest go to `capped`.
   - **Running after the floor.** T26 runs after the floor and its counts.
     - The final 9.2 sort on `(templ, …)` puts T26 last, so T1 to T25 keep their ids.
     - The template loop is now pinned to `n < 25` instead of `HOOK_TEMPLATE_COUNT`, so it runs the same templates as before.
   - **No reverse dependence on hooks.**
     - `rock`, `plans`, `moods`, `creatures` and `derived_world.*` read no hooks table (grep).
     - The hooks stage itself reads neither the stage index nor the stage list.
     - The in-run creature rows are appended in writing order, and `check_hooks_input` requires them in id order.
   - The engineer's identity check (seeds 0 to 4: T1 to T25 rows and chronicles equal) agrees with this reading.
5. **Readers.**
   - The new meta counters are written in the `std::map` key order.
   - LD6 compares the five new moods counters and LD7 the floor. CP8 compares `friendly_short`. CP9 runs before CP7, and CP7 reruns `derive_creatures` from the stored kinds and rules, `sources` included.
   - The heart checks in CP4 and CP6 test the same `heart_row` predicate the generator uses.
   - Schema 33: `quest` and `sources` are appended as the last columns in the DDL, the writer (bind counts 12 and 18) and `rows.cpp`.
6. **Arithmetic and banned constructs.**
   - In the diff: no floating point, `std::clamp`, `getenv`, unordered container, sequential RNG, time or thread use.
   - Every narrowing is an explicit `static_cast`.
   - `1 << code` is done on `std::int64_t{1}` with code at most 26.
   - The lint self-test passes. The lint finds nothing in 324 C++ files and 18 CMake files.
7. **A6.** r2 adds no new per-mille chance formula. The heart fill reuses the existing `fill % 1000U < f` on line 685. A6 stands as before (P6-10), and I did not extend the lint.

**Experiment.** I generated seed 11 at 512 with `--threads 1` and with the default thread count, using the `linux-gcc-release` binary. The two `hash --detail` outputs are byte-identical, which includes `creature_*`, `land_mood`, `quest_hook*` and `file`. That world has 2 friendly places, 5 eligible hearts, 2 heart places and no corrupt floor.

### Advisories

- **D-A1. The spec text lags L-10.**
  - Table 12 (stream 175) does not list the friendly key (5, kind id, 0, 0).
  - 6.5a (line 224) still says the friendly places that keep the cap are "the first made in the order of 7.2". As built, the friendly pass runs first, in the H, S, W, B rank order, and takes row ids 1 to n.
  - This is documentation only. It belongs to the as-built revision.
- **D-A2. The new comparisons are proven on MSVC only by CI**, as in A5. Examples are `(r->sources >> h.source) & 1` and the uint32 luma arithmetic. CI scope `stage` with `windows-msvc-release` on the exact commit is the proof.

### Not covered

- I did not run the test suites, a seed sweep, a cross-compiler hash comparison or an MSVC build.
- I did not audit the viewer (`gdext/`) or the Python references.
- I did not recheck the r1 advisories A1 to A4.

## r4 delta audit

- **Change:** `git diff 1983b473..2737f53a -- worldgen/src worldgen/include tools/worldgen-cli` (lead ruling L-18, Paul's P-4): `kept()` and `in_friendly_region()` in `worldgen/src/derive/creatures_anchor.cpp`, the T26 later-row giver in `worldgen/src/derive/hooks.cpp` (`creature_sought`), reader check CP10 in `worldgen/src/derive/creature_checks.cpp`, and a comment in `worldgen/include/worldgen/derive/creatures.hpp`. `tools/worldgen-cli` has no change.
- **Verdict: pass with advisories.** Nothing found can change output between platforms, compilers or thread counts.

### What was checked

- **No new draws, streams or keys.** The diff adds no `history::draw`, `stream_key` or stream id. The region test only filters candidates before the existing draws. It can change which candidate a draw picks, but not what is drawn or how it is keyed.
- **Iteration order.**
  - `friendly_regions_` is a `std::vector` that `place()` appends to. It is only searched with `std::find`, which is a membership test, so its order cannot matter.
  - CP10 walks `places` in table order (ascending id) and keeps a vector of pointers into that span, which does not move while the loop runs.
  - `nearest_town` walks `standing_`, a vector in ascending id. No unordered container is added.
- **Generator and reader agree on the region.**
  - `in_friendly_region(c)` reads `in_.region_layer[c]`, the same expression `place()` stores in `p.region` (line 763), and CP10 compares the stored `region` column. Region 0 is compared like any other value.
  - The test sits in `kept()`, which every friendly placement path calls for each candidate against the current state: the friendly pass (line 668) and the floor (line 833). Pass S/B/H/W excludes friendly kinds in `candidates()`. So a second friendly place in a region cannot be written, and CP10 cannot fire on a world the generator made. CP7 recomputes the same tables and agrees.
- **Narrowing.** `std::int64_t{in_.region_layer[c]}` is a brace widening from `uint16_t`, which is legal and gives no C4244. CP10 indexes `kinds[static_cast<std::size_t>(p.kind - 1)]` only after CP1 has range-checked `p.kind` (line 144). The hooks change uses only `std::int64_t`.
- **T26 ties.**
  - `nearest_town(at, first_giver)` is the existing function with its `exclude` argument. It uses the integer squared distance and keeps the smaller id on a tie, the same metric and tie rule as the first giver.
  - When `first_giver` is the only standing town, the function returns 0 and the code falls back to `nearest_town(at, 0)`, which is the first giver again.
  - A place with no town at all is skipped before `first_giver` is set, as integration reading E-21 says.
- **Lint.** `python3 -B tools/lint/determinism_lint.py` scanned 324 C++ files and 18 CMake files with 0 findings.

### Advisories

- **R4-A1. `first_giver` is set from the first candidate, not the first written row.** The cap is applied after the giver is chosen. This matters only for a hand-made tuning with T26's cap at 0: every row is then capped, yet later candidates' `holds` events (through `founding_event` when `p.event` is 0) still use the second-giver rule. The result is deterministic either way. The spec's "first row" should say which reading holds.
- **R4-A2. MSVC acceptance is proven only by CI** on the exact commit (CI scope `stage` with `windows-msvc-release`), as in A5 and D-A2. Nothing in the diff is expected to warn.

### Not covered

- I did not build anything, run any tests or compare hashes.
- I did not re-audit the rest of the stage, the Python references, the test-side changes (`p6_08a_checks.hpp`) or the viewer.
