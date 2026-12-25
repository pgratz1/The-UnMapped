# P6-09 site plans: integration notes

Spec `docs/specs/p6-09-site-plans.md` r2. Branch `p6/09-site-plans`, on top of the merge 8533ba72 (engineer 46db67db, test writer ee5a3077).

## Status: see "Second pass" at the end (the table below is the first pass, kept for the record)

The run was stopped during the first full test build: the session's background build of `linux-gcc-release` was killed by the host when the machine ran low on memory (at object 231 of 474), and the agent is told not to restart it unasked. What is and is not verified:

| Item | State |
| --- | --- |
| Engine against the reference, `check-world --cli` on seeds 0 to 19 at 1024, shipped data | **0 differences on all 20** (rows of the nine tables, the 50 meta keys, the reference's invariant scan and floor, the `[structures]` report block). Run on the engine as committed here, `worldgen-cli` of `linux-gcc-release` |
| Reference `selfcheck`, `golden --check`, `identity --check`, `grids --check` | pass, byte for byte (the stage golden re-recorded from the reference, see L-1 to L-3) |
| `determinism_lint.py` | 0 findings |
| `UNMAPPED_P609_API` | switched on in both files; **the adapter `p6_09_api_impl.hpp` has not been compiled yet** |
| The seven P6-09 CTest entries and the two partition checks | **not run** |
| `linux-clang-release` build and entries; GCC against Clang `hash --detail` on seeds 0 to 4 after the last engine change | **not run** |

Next step for whoever continues: `cmake --build --preset linux-gcc-release`, fix what the adapter does not compile, then `ctest --test-dir <build> -R 'structures|partition'` (the script used is described at the end).

## Disagreements and proposed rulings

Round 0 (engine 46db67db against the reference as written): 7 to 17 differences on each of 20 worlds, of four kinds. After the changes below: none.

**L-1. The occupant of a site with no dungeon row is its creature place (reference fixed).** Spec 2 is clear: a tenant or successor place, else the dungeon's inhabitant; "for a site with no dungeon row, type 8 with the place id when `CreatureIndex::of_site(site)` exists (a haunt)". The reference took only places of role 1 or 2, so it missed every haunt: no kind-2 item, state 2 or 3 where 12.1 gives 5 taken, and fewer burrows (155 invariant lines, the `structure` state column and `structures.burrows` in 17 of 20 worlds). The reference now follows `CreatureIndex`: the place of smallest id at the site. Engine unchanged.

**L-2. The entrance link runs from the entrance ground to main level 1: `level` = b, `to_level` = b + t (reference fixed).** The spec gives `to_level` −1 for a hold (10.1) and the parent room's level for a child mine (10.6) but no `level` for the ordinary entrance. The engine wrote (b, b + t), the reference (b + t, b + t), which differ when t = −1 (a structure under a plot, a stair down). The engine's reading is the same rule for the three cases (hold 0 to −1, child mine parent level to one below, site b to b + t) and agrees with 5 ("index 0 at the entrance ground") and with 9.6's "`level` the level of the entrance". The as-built spec should state it in 6 or 12.5.

**L-3. A plan tunnel whose plot has no room gives no link (reference fixed).** 10.2 says `b` is "the room of the plot it serves". The reference fell back to room 1 (a link from room 1 to itself); the engine skips the tunnel. A self-link carries nothing and the skip keeps ST7 simple.

**L-4. A below plot of a hold that no hall tunnel serves gets no room (engine fixed; the lead's ruling (a), test reading 14).** The engine gave such a plot a room and an invented plan-tunnel link with `part` 0 (engineer reading 3). `structures_hold.cpp` now lays a room only for a below plot that some hall tunnel (kind 11, use 1) names; the invented link is gone. A loop tunnel does not make a plot served. **This changes world bytes against 46db67db** (`structure_room`, `structure_link` and, through seat and great hall picks, possibly `structure_item` of holds with such plots; 12 of 20 sample worlds). 10.2 should say it.

**L-5. `structure.layout_seed` of a site-owned structure is `layout_seed(seed, owner)` in the stage and the reader, and an input in a hand-made world (engine: new optional input).** Spec 12.4 says "the owner site's (`site_layout`)". P6-04 stores exactly `layout_seed(seed, site)` there, so engineer reading 16 gives the same value on every generated world (confirmed by the 20 worlds). The hand grids give each site its own seed, which the engine could not take. `StructureInputs` gains `layout_seeds` ((site, seed), ascending; empty in the stage and the reader, where the function is used). No world byte moves by this.

**L-6. A zero-width hold gallery or plot box is widened by 1 m on the high side (both sides already agree; the lead's ruling (b)).** For the as-built spec, 10.2 and 10.3.

**L-7. The seams of spec 18 as built.** The engine has no `derive_structure_on_grid`, `structure_winding` with injected laterals, or field tables with member pointers. The adapter binds instead to: `StructureInputs` filled by hand with `derive_structures` (the hand grids; the mapping of grid lines to rows is described at `fill_grid`), `structure_outline` with the eight cuts computed from the test's pick, `structure_winding_spacing` and `structure_winding_points` (the points of a winding passage are compared only through the hand grids and world cases), `structure_kit_values_problem`, `structures_order_problem` (first message only), `structure_catacomb` (nullopt = no catacomb), and the indexed field getters and setters. The as-built spec 17.5 and 18 should list these names. `render_structure`'s "every level" value is `STRUCTURE_ALL_LEVELS` (1000).

Rulings (c) (engineer reading 18, ST13 on a plain form) and (d) (engineer reading 19, family 5 as a cross check) needed no change.

## What changed, by side

- Engine: `worldgen/src/derive/structures_hold.cpp` (L-4, world bytes), `worldgen/include/worldgen/derive/structures.hpp` and `structures_grow.cpp` (L-5, no world byte).
- Reference: `p6_09_structures_reference.py` (L-1, L-2, L-3).
- Golden: `worldgen/tests/golden/p6-09-structures.txt` re-recorded **from the reference only** (`golden`), 184 lines moved: the world cases (occupants, entrance levels) and the hand grids' entrance rows. `p6-09-identity.txt` and `grids.txt` and the fixtures are unchanged.
- Tests: the switch in `p6_09_api.hpp` and `cli_structures_p609_test.cpp`; `p6_09_api_impl.hpp` rewritten against the real API. No test case edited.
- Data: none.

## Open

1. Everything in the "not run" rows above. In particular the hand grids have never met the engine: the grid lines give each plot a `below` flag, which the engine derives from the plan kit and the surface part (`PlanIndex::below`); if a grid's flag and geometry disagree, that grid will differ (the adapter keeps the flags in `below_flag` but does not yet compare them). The grid ground also differs in one detail to watch: the engine's `in_map` is X < 16 n, the reference grid's is X ≤ M.
2. Reader cases: the 38 corrupt copies of the golden's `reader_sql` lines were chosen from the reference's rows; their messages have not been compared with the engine's ST texts.
3. Engineer reading 1 (chronicles derived before `hooks`; `--until structures` with a hand-made hooks tuning) is untouched and still wants a sentence in the spec.
4. The engine's entrance-link rule for a way-in burrow and the cross burrows agreed with the reference on the 20 worlds, where burrows between structures did not occur; the hand grid `undercroft_dug_necropolis` is the only cover and has not run.
5. No test that the older identity goldens exclude the nine tables (another agent's task).

## How it was run

Worlds and logs: `~/.cache/the-unmapped/out/p6-09/integration/` (`worlds/s<seed>-1024.db`, `cw-<seed>.txt`). One script built `worldgen-cli`, generated the 20 worlds and ran `check-world <db> --cli <cli>` on each; a second builds a preset and runs `ctest --test-dir <build> -R 'structures|partition' -j 5`.

## Second pass (2026-12-23): built, hand grids and reader cases against the engine

Everything below was built and run on `linux-gcc-release` with one job at a time (`-j 4` builds, `ctest -j 3`).

### Further rulings

**L-8. A way-in burrow's `level` is the entrance link's `level` (reference fixed).** 9.6 step 1 says "`level` the level of the entrance"; with L-2 that is b, not b + t. Seen on `structures-dug` seed 0 at 512 (x33, a stair down): one `structure_link` hash of the golden moved.

**L-9. Room and item words follow the spec (engine fixed, no world byte).** `structure_room_word(11)` is `altar or sanctuary` (17.2); `structure_item_word` 2 and 4 are `creature place` and `book copy` (11's table). The words are used by no report or picture.

**L-10. `structure_text` names the shape only when it is not masonry (test fixed).** 18's second example ("human necropolis, a major catacomb, 3 levels, ...") has none.

**L-11. `tree_link(id, 1)` is 0 for a hold (engine fixed, query only).** 18's comment says so; the hold's stored entrance link (L-2) would otherwise be returned.

**L-12. Of a hold only the delving levels can be rough (test fixed).** 10.5 states it for delving levels; hall and quarter levels hold plan boxes with empty outlines (ST10). The engine's `level_rough` and its ST checks already read it so; the test compared with 4.3's general sentence.

**L-13. `render --level N` with N beyond any level is exit 3 `structure: no level <N>` (engine CLI fixed).** The CLI refused |N| > 32 as a usage error (exit 2); 22 gives one message for every level the structure lacks. A text that is not a canonical integer, and `-0`, stay usage errors.

**L-14. The test-side occupant follows L-1 (test fixed).** `p6_09_checks.hpp` took only places of role 1 or 2; it now takes the place of smallest id at the site when the role is 1 or 2 or the site has no dungeon row.

**L-15. The CLI data-check cases use values the checks refuse (test fixed).** `extent = 0` on the mine is the shipped value and passes 13 (families 2 and 5 need `count_min`, `span_min`, `sub_min`, `gap_min` at least 1): the case sets `gap_min = 0`. `decay_1_years` is no field of `derive.structures`: the case sets `burrow_mouth_min = 20` above `burrow_mouth_max`.

**L-16. `hash --detail` prints `table <name> <hash>` (test fixed).** The CLI test read a row count from the line; it now counts rows from the file. A second slip in the same file: `by_id.at(0)` for site rows of roles 3 to 5.

**L-17. "Inside the anchor cell's own 16 m square" is the metres 16a to 16a + 15 (engine fixed; world bytes can move).** 7.5's grounding test: the engine took the closed square (17 values a side), the reference the cell. Seen on the hand grid `reserved_cell` (an outpost on a reserved cell: 3 steps, not 4). No row moved on seeds 0 to 19 at 1024 or on the four fixture worlds, but a built place on a reserved cell with a corner exactly on the far edge now takes one step less.

**L-18. In the data loader the kit and style checks give their messages without the `structure_kit <word>: ` prefix (engine fixed).** The record check has no id there, and the loader names the definition: `check 'structure_kit_values' failed for 'structure_kit.mine': mine without drifts` (before: `... structure_kit : mine without drifts`). With a key (the library function, the reader) the text is unchanged. The CLI test looks for `'structure_kit.mine': mine without drifts`.

**L-19. ST0 and the meta keys (engine fixed).** A missing or non-canonical `structures.*` key is the general reader error (code `meta_value_invalid`), as for every other stage; a key that is present and canonical but outside its range, or a tuning that fails `structures_order`, is `structure: meta differs` in its place among the ST0 checks. `StructuresMeta` gains `out_of_range`.

**L-20. A locked burrow fails ST8 first (reference fixed).** State 1 on a burrow is a locked link with no key item, so the first failure in ST order is `x<id> lacks an item of kind 8`, not ST12's. The golden's `st12_burrow_state` line says so now; `st12_burrow_width` still covers ST12.

**L-21. ST8 resolves every `ref` (engine fixed).** The engine checked only kinds 1 and 8; kinds 2 to 7 now must name a row of `creature_place`, `dungeon_prize`, `spellbook`, `chronicle`, `event` and `figure` (the case `st8_ref` passed `load` and failed only in `verify`).

Smaller, same kind: ST0 `style <race> differs` names the race whose row is missing (engine); ST2 names the first site in id order whose row is missing, extra or wrong (engine); the corruption `st7_blob` is `unhex(hex(points) || '00')`, since `points || x'00'` is TEXT and a STRICT table refuses it (reference).

The known risks of the first pass: the grids' `below` flags agree with the engine's geometric rule on all 19 hand grids (no grid changed); `in_map` at the map edge showed no difference; of the 76 reader lines eight differed and are settled above.

### Results on `linux-gcc-release`

- Build: 0 errors, 0 warnings.
- The seven P6-09 entries and the two partition checks pass (`-structures` 14 cases, 8,105 assertions in the first run; none returns with "not integrated": the switch is on and the version is 0.59.0).
- Reference: `selfcheck` ok, `golden --check`, `identity --check`, `grids --check` reproduce; `check-world --cli` 0 differences on seeds 0 to 19 at 1024 and on `structures-dug` and `-flat` seed 0 at 512. On `structures-deep` the reference's `check-world` prints one line, `invariant SS11: great_rooms 0 below 12`: the fixture sets `floor_great` 0, so the floor is not owed there (the C++ property test agrees); the reference should skip SS11 when `floor_great` is 0. Rows: no difference.
- World bytes since 5c9f157f: `hash --detail` without `file` and `table meta` is identical on seeds 0 to 19 at 1024 (L-17 is the only change that can move a row).
- Lint: 0 findings.

### The pins notes' "not done" list

| Item | Outcome |
| --- | --- |
| `p4-01-timeline.txt` | re-recorded by `p4_timeline_reference.py golden --inputs <stamped inputs>`: 35 `table meta` lines replaced, 315 empty `table structure*` lines added, nothing else |
| `p6-08d-sky.txt` | re-recorded by `p6_08d_sky_reference.py golden`: the three constant lines (version, schema, report header). The sky tests failed for another reason: the pins script had added the nine structure tables to `new_tables()` of `p6_08d_checks.hpp`; reverted to the five sky tables |
| `p4-04-markers.txt` | the fixture lines recomputed by the reference's `case_lines` at 0.59.0 (as at P6-08d; its full `golden` still stops in the marks reference): the header, `t2-markers table meta` and nine `t2-markers table structure*` lines |
| `p6_05_engineer_test.cpp` digest | no pin to move: the case compares digests of two runs and passes |
| `stage_index` in the hooks golden | left at 17 on purpose: the golden line and `p6_07_checks.hpp` `STAGE_INDEX` agree, both are the P6-08a value, and the case that uses it against a world is switched off by `engine_is_051()` since 0.54.0 (it was already stale at 0.58.0, 18 stages). For P6-10 with the other P6-07 hook tests |

Also fixed from the pins pass: `digs = 1` in the five test listings of `p3_01_history_data.hpp` (copies of `game/data`; the engine's content hash of `game/data` equals the reference's 94ccb22f...), the two automatic indexes in `stages_biomes_golden_test.cpp` and `db_writer_reader_test.cpp`, `streams 184` in `derive_plans_p608c_test.cpp`, schema 35 in `p1_07_mountain_height_test.cpp`, the layer line indexes 96 to 99 in `cli_report_test.cpp`.

### The five goldens stamped by `sed`

`git diff 8533ba72` of each shows only `constant` lines; every one's C++ golden entry passes.

| Golden | Lines changed | Kind | C++ entry |
| --- | --- | --- | --- |
| `p6-02-roads.txt` | 3 | `constant version`, `schema`, `EMPTY_WORLD_PAGES` (86 to 98) | `worldgen-tests-roads-golden` passes |
| `p6-04a-prizes.txt` | 3 | `constant version`, `schema`, `report_header` | `-prizes-golden` passes |
| `p6-06a-ferries.txt` | 4 | `constant version`, `schema`, `report_header`, `schema_refusal` | `-ferries-golden` passes |
| `p6-07-hooks.txt` | 4 | `constant version`, `schema`, `report_header`, `schema_refusal` | `-hooks-golden` passes (its world cases are switched off since 0.54.0, so it proves the constants only) |
| `p6-07b-floor.txt` | 3 | `constant version`, `schema`, `report_header` | `-floor-golden` passes |

No other kind of line moved, so none is reverted. Their `constant streams 165` (and `stream_count 165`) lines are each stage's own value and did not move.

### Full default suite and the second compiler

`ctest` on `linux-gcc-release` (`-j 3`, 3,315 s), at commit d484ca7b: 219 of 221 entries pass. The two that fail do so only on world-file hashes that this pass must not record:

| Entry | Failing lines | Reason |
| --- | --- | --- |
| `worldgen-tests-other` | `db_determinism_test.cpp:385` (5), `stages_pipeline_test.cpp:498`, `:511` | pinned hashes of the empty and pattern world files at 0.58.0 |
| `worldgen-cli-tests-other` | `cli_golden_test.cpp:132`, `:135` (8 each), `cli_p1_generate_test.cpp:92` to `:95`, `:116`, `:154`, `:171`, `:174`, `:175` | `p0-worlds.txt`, `p1-worlds.txt` and the world-file pins at 0.58.0 |

`linux-clang-release`: builds with 0 errors and 0 warnings; the 31 entries of `-R 'structures|golden|partition'` pass (386 s). `hash --detail` of seeds 0 to 4 at 1024 (98 lines each) is identical between `linux-gcc-release` and `linux-clang-release`.

After the last engine change: reference `selfcheck` ok, `golden --check`, `identity --check` and `grids --check` reproduce; lint 0 findings.

### Open

- The world hashes (`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`) and the world-file pins named above: the validation specialist's.
- `p6_09_structures_reference.py check-world` should skip SS11 when `floor_great` is 0 (one false line on `structures-deep`).
- The hooks golden's `stage_index 17` and the P6-07 hook world tests switched off since 0.54.0 (P6-10).
- `p6_09_api_impl.hpp` keeps a debug aid: with the environment variable `UNMAPPED_P609_GRID_DUMP` set to a directory, the first `engine_grid` call writes every hand grid's engine lines there. Inactive otherwise.
- L-17 is an engine change with no witness in a generated world (hand grid `reserved_cell` only); for the determinism audit, also `structures_tuning_from_meta` (L-19) and ST8's lookups (L-21: linear `any_of` per item, a cost point only).
- Not run here, by the brief: the debug and sanitizer presets, MSVC, the slow suites, the viewer checks, calibration.

## Round 2 (2026-12-23): rulings R2-1 to R2-4 built and compared

Head before: merge 26a6d6b6 (engine 7dbdbb8a, reference and tests b63c5f3a). The test writer's uncompiled C++ compiled as written: `linux-gcc-release` builds with 0 errors and 0 warnings; lint 0 findings. No engine file and no reference file changed in this pass, and no golden was re-recorded; engine world bytes are those of 7dbdbb8a.

### Rulings

**L-22. Seed 102 at 1024: one structure under two names (neither side changed).** The engine's "lair, site 282, 32 rooms" and the reference's "mine x198 with 32" are the same row: structure x198 (type 7 lair, family 3 cavern) is owned by site 282 (a den, `derived_site` kind 16) and stores 32 rooms, none collapsed. "Mine" in tests notes 9.2 is a slip of the note. The first candidate (the fallen temple, 4 rooms) is unfit and the lair is the first fit one. `check-world --cli` on that world: 0 differences.

**L-23. The readings of R2-1 agree (neither side changed).** `great_min` 0 to 64, last field, required; rooms not collapsed are all stored rooms with state other than 2; a trial is the full build with `great` 1 (items and wear, no burrows) and leaves no counter; holds are built before the choice; `great_min` 0 or `floor_great` 0 makes no trial. Confirmed by 0 differences on 21 worlds and by the hand grids `great_second_fit` and `great_none_fit` against the engine.

**L-24. The CLI test of the default scale follows R2-4 (test fixed).** `cli_structures_p609_test.cpp` still expected the fixed scale 4 and refused `--scale 9`. It now computes the largest whole scale 1 to 32 at which the picture (panels of `(extent + 12) × S` with 8 px between them) is at most 1600 by 1200, for the all-levels picture and for the one-level picture separately, and takes 33 as the bad scale. The item glyph of radius max(2, S) and `render_structure` drawing rectangles when given no `PlanIndex` stand as built (lead).

### Results

- Reference: `selfcheck` ok; `golden --check`, `identity --check` and `grids --check` reproduce; `check-world --tuning shipped --cli` gives 0 differences on seeds 0 to 19 and 102 at 1024.
- `linux-gcc-release`, `ctest -R 'structures|p609|partition|golden|alliances$|engineer-a|history-settings'`: 35 of 35 pass after L-24 (before it only `worldgen-cli-tests-structures` failed, 16 checks at `cli_structures_p609_test.cpp:177`, `:178`, `:183` and the scale loop). No P6-09 case reports "not integrated".
- Full default suite (`-j 3`, 3,316 s): 219 of 221 pass. `worldgen-tests-other` and `worldgen-cli-tests-other` fail only on the unrecorded world-file hashes, the same lines as in the second pass (`db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498`, `:511`; `cli_golden_test.cpp:132`, `:135`, `cli_p1_generate_test.cpp:92` to `:95`, `:116`, `:154`, `:171`, `:174`, `:175`).
- `linux-clang-release`: 0 errors, 0 warnings; the 32 entries of `-R 'structures|p609|golden|partition'` pass (464 s); `hash --detail` of seeds 0 to 4 and 102 at 1024 (98 lines each) identical to GCC.
- Processor time of a default 1024 world, seed 42, `linux-gcc-release`, best of 3: 27.40 s (user 27.26 + sys 0.14), 10.8 s wall. With `great_min` 0 (no trial build) 27.42 s: the trial builds cost nothing measurable. The CLI prints no per-stage times.

### Open

- No golden world case has an unfit first candidate; in a generated world the second branch of R2-1 rests on seed 102 at 1024 by `check-world` only (a slow case would pin it).
- No pixel test of R2-4's hold outlines or glyph size.
- Not run, by the brief: debug and sanitizer presets, MSVC, the slow suites, the viewer checks, calibration, the world-file golden records.

## Round 3 (2026-12-23): rulings R3-1 to R3-3 built and compared

Head before: merge cb1ef6fb (engine b84a6bd4, reference and tests `p6/09-r3-tests`). The test writer's uncompiled C++ compiled as written: `linux-gcc-release` builds with 0 errors and 0 warnings; lint 0 findings. No engine file, no reference file and no golden changed in this pass; engine world bytes are those of b84a6bd4. One test file changed (L-25). The adapter needed no change: the `worthy` part of a `greatrule` line is read from the golden by `p6_09_checks.hpp`, and the engine's choice is compared with it.

### Rulings

**L-25. A world that ran `structures` holds 52 `structures.*` meta keys (test fixed).** `derive_structures_p609_test.cpp:97` and `:350` still expected 51 under case titles that say 52; R3-2 says 52, and the engine and the golden's `meta_keys` line give 52. Both checks now expect 52.

**L-26. The readings of R3-1 and R3-2 agree (neither side changed).** Only the owner site's `dungeon` row makes a candidate worthy (impl 1, tests 38); worthiness reads the state stored by the pre-pass, before any trial (impl 2, tests 39); when a candidate is worthy no unworthy one is tried, also when no worthy one is fit (tests 40; the engine's `choose_great` runs over the worthy only); `great_min` 0 takes the first worthy candidate, else the first, with no trial; `great_rank` swaps only the first two sort keys and the owner id stays the tie (impl 4, tests 42). Confirmed by 0 differences on 22 worlds, by the eight round-3 hand grids against the engine and by the four golden world cases whose great dungeon changed.

### Results

- Reference: `selfcheck` ok; `golden --check`, `identity --check` and `grids --check` reproduce; `check-world --tuning shipped --cli` gives 0 differences on seeds 0 to 19, 25 and 102 at 1024.
- `linux-gcc-release`, `ctest -R 'structures|p609|partition|golden|alliances$|engineer-a|history-settings'`: 36 entries (the slow structures entry among them), all pass after L-25 (before it only `worldgen-tests-structures` failed, on the two lines above). No P6-09 case reports "not integrated".
- Full suite, run with `--test-dir` and no preset, so the 54 slow entries ran too (`-j 3`, 10,126 s): 269 of 275 pass. Default entries: 219 of 221; `worldgen-tests-other` and `worldgen-cli-tests-other` fail only on the unrecorded world-file hashes, the same lines as in round 2 (`db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498`, `:511`; `cli_golden_test.cpp:132`, `:135`, `cli_p1_generate_test.cpp:92` to `:95`, `:116`, `:154`, `:171`, `:174`, `:175`). Slow entries: 50 of 54, `worldgen-tests-slow-structures` among the passes; four fail, each on an identity golden of an earlier stage that does not exclude tables added later: `-slow-rock` (`derive_rock_p607a_property_test.cpp:130`), `-slow-floor` (`derive_floor_p607b_golden_test.cpp:38`), `worldgen-cli-tests-slow-other` (`cli_creatures_p608a_test.cpp:222`), all three known since P6-08d, and `-slow-sky` (`derive_sky_p608d_property_test.cpp:200`), new with this stage's tables (the 0.58.0 identity lines against a 0.59.0 world).
- `linux-clang-release`: 0 errors, 0 warnings; the same 36 entries pass (750 s); `hash --detail` of seeds 0 to 4, 25 and 102 at 1024 (98 lines each) identical to GCC.

### Open

- `worldgen-tests-slow-sky` needs its identity comparison limited to the 0.58.0 lines that P6-09 does not move (test writer), with the three older slow entries of the same kind (P6-10).
- No golden world case has a pass with no worthy candidate or an unfit first worthy candidate; those branches rest on the hand grids.
- Not run, by the brief: debug and sanitizer presets, MSVC, the viewer checks, calibration, `world-hashes.sh`, the world-file golden records.

Logs: `~/.cache/the-unmapped/out/p6-09/round3-int/` (`worlds/s<seed>-1024.db`, `cw-<seed>.txt`, `ctest-full.log`, `ctest-clang.log`).

## Round 4 (2026-12-23): rulings R4-1 to R4-4 built and compared

Head before: merge ab828dec (engine fa6c2fe1, reference and tests `p6/09-r4-tests`). The test writer's uncompiled C++ compiled as written: `linux-gcc-release` builds with 0 errors and 0 warnings; lint 0 findings. One engine file (a reader check's message, L-27) and one test file (a stale count, L-28) changed in this pass; no reference file, no data file and no golden changed. **No world byte moved since fa6c2fe1**: the worlds of seeds 0, 5, 25 and 102 at 1024 are byte-identical to the ones the engineer generated at fa6c2fe1.

### Rulings

**L-27. ST3 names the row that passes the count (engine fixed; lead's ruling for tests reading 48 against engineer reading 5).** With more than `great_count` rows of `great` 1, the first error is `x<id> has a bad value` for the row that passes the count in id order (the `great_count + 1`-th such row), not for the row `structures.great` names. A row `structures.great` names that has `great` 0 still names that row; a wrong flag within the count, and a further one unset, stay ST14 (`differs from the rules`). The ruling text (R4-2 point 4) fixes no message, so nothing contradicts it. Changed: `structure_checks.cpp` (the count test runs first and keeps the passing row's id). The golden cases `st3_great_count` (x44), `st3_great_first`, `st14_great_extra` and `st14_great_unset` pass in both readers.

**L-28. Three grids skip an unworthy first candidate, not four (test fixed).** `derive_structures_p609_property_test.cpp:191` pinned `skipped_unworthy_first >= 4`. With `great_rank` 1 (R4-1) the candidates of `great_worthy_none_fit` are ordered 1 3 2 (3 1 2 in round 3), so its first candidate is worthy; the golden's `greatrule` lines give three such grids (`great_worthy_beats_large`, `great_worthy_disused`, `great_worthy_min_0`). The check now asks for three. The golden was not touched.

**L-29. The readings of R4-2 agree (neither side changed).** One walk over the worthy candidates in their order, the worthy ones before the first great dungeon being unfit (impl 2, tests 45); a first great dungeon from a fallback has no further ones, also with `great_min` 0 (impl 1 and 3, tests 46 and 50); `great_count` counts the first (tests 51); the report line is `great = <first>/<further by ascending id>` and `0` with none (impl 4, tests 47); the trials stop at the fit candidate that fills the count (tests 52: the engine's `choose_great` already breaks there, and the `tried` parts of the twelve round-4 grids match); ids, build order and keys come from the pre-pass before any trial (impl "point 3", tests 49). Confirmed by 0 differences on 22 worlds and by the twelve round-4 hand grids against the engine.

### Results

- Reference: `selfcheck` ok; `golden --check`, `identity --check` and `grids --check` reproduce; `check-world --tuning shipped --cli` gives 0 differences on seeds 0 to 19, 25 and 102 at 1024.
- `linux-gcc-release`, `ctest --test-dir <tree> -R 'structures|p609|partition|golden|alliances$|engineer-a|history-settings|sky'`: 41 entries, all pass after L-27 and L-28 (874 s at `-j 3`; before them `worldgen-tests-structures` failed on `st3_great_count` at `derive_structures_p609_test.cpp:471` and `:472`, and `-structures-property-a` on line 191). `worldgen-tests-slow-sky` (R4-4) and `-slow-structures` are among the passes. No P6-09 case reports "not integrated" (the `*p609*` files of both test executables, run directly).
- `linux-clang-release`: 0 errors, 0 warnings; the 38 default entries of the same pattern pass (504 s); `hash --detail` of seeds 0 to 4, 25 and 102 at 1024 (98 lines each) identical to GCC.

### Open

- No reader case starts from a world with three great dungeons, and no golden world case has a first great dungeon chosen by a fallback (tests notes 11.5); those branches rest on the hand grids.
- The viewer's `--expect-great` check and the scan witness `great_dungeon` were not looked at.
- Not run, by the brief: the full default suite, debug and sanitizer presets, MSVC, the viewer checks, calibration, `world-hashes.sh`, the world-file golden records; the three older stale slow identity goldens stay for P6-10.

Logs: `~/.cache/the-unmapped/out/p6-09/round4-int/` (`gcc.status`, `b.status`, `worlds/s<seed>-1024.db`, `cw-<seed>.txt`, `ctest-gcc.log`, `ctest-clang.log`, `hash-<compiler>-<seed>.txt`).

## P6-09d richer holds (2026-12-23): engine, tests and reference integrated

Head before: merge cbfa0b06 (engine 9cf153d5 and d2cc6705, tests and reference 42516b31). Spec `docs/specs/p6-09d-richer-holds.md` r1; generator 0.60.0, schema 35 unchanged, world report v19. Two engine files changed in this pass (L-30, a defect; L-31, a report count). **World bytes moved since d2cc6705**: `structure_room` and `structure_link` in all 22 compared worlds and `meta` (the hold counters) in 19 of them; nothing else.

### Rulings (for the lead to confirm)

**L-30. A hub was pushed off centre by plan rooms that have no rectangle (engine defect, fixed; world bytes move).** In `make_hold_rich` (`worldgen/src/derive/structures_hold_rich.cpp`) the fit test of an added room ran the general `fits` over every room of the level. A plan room is "boxed" and carries an empty rectangle at the origin, so any candidate that straddled the origin read as overlapping it, and on every level that held a sunk plan room the hub moved away from the centre and quarter rooms were dropped. Spec 7.3 tests (a) and (b) among added rooms only; plan rooms are kept clear by the cover rule. The lambda `fits_here` now tests overlap against the level's unboxed rooms only. Before the fix `check-world` differed on all 22 worlds (rooms, links, `rooms_dropped`); after it rows, meta and invariants agree on all 22.

**L-31. The third count of the report's `holds` line is "holds with quarters on 2 or more levels" (engine report fixed; no world byte).** The engine counted holds with a role-6 room below level -1; the reference counts holds whose role-6 rooms lie on two distinct levels, which is the wording of the spec's report section. `worldgen/src/inspect/structures_report.cpp` now counts as the reference does (seed 2 at 1024: 60 against 58 before). Ten of 22 worlds differed on this line only.

**L-32. With holds off, galleries are rooms (test fixed).** `derive_structures_p609d_property_test.cpp` expected that at `hold_rich` 0 no plan part of a hold becomes a room except lots. At 0.59.0 a hold's galleries (part kinds 7 and 11) were rooms already, and ruling (a) keeps the old grids' rows. The check now allows part 0 and kinds 7 and 11 (254 failures of one line before).

**L-33. ST5's one-great-hall failure has reader cases (lead ruling (d); reference and golden extended).** `holds_reader_cases` of `p6_09_structures_reference.py` gained `d_st5_two_great` (a second role-3 room: `structure: x1 room 3 is malformed`, the second role-3 room) and `d_st5_no_great` (none: `structure: x1 room 1 is malformed`). `worldgen/tests/golden/p6-09d-holds.txt` was re-recorded from the reference; the diff is exactly these four lines (19 reader cases). The engine gives both messages in both readers.

**L-34. Rulings (a), (b) and (c) hold as built (neither side changed).** The eight P6-09 hold grids run at `hold_rich` 0 and `hold_wear` 0 (T-1); a lot row's link has the row part's width and a sunk hall's descent link the default width (T-6); room 1 of a worn hold may be damaged and is never collapsed (T-7). Confirmed by the hold grids of the unit entry and by 0 differences on 22 worlds.

**L-35. Ruling (e): the engine differs, reported and not changed.** `StructuresTuning{}` holds the shipped values of the eight new fields (`hold_rich` 1, `hold_floor` 1, `hold_wear` 1; the struct's comment says "equals the shipped file"), not the absent values (0, 0, 0). The absent values are applied by the data kind (`worldgen/src/data/kinds_structures.cpp`) for a file that lacks a field. No test relies on either (T-21: the default-tuning case accepts both; `fill_grid` sets every field by name). The lead decides whether the default changes; no world byte depends on it.

**L-36. Compile fixes in the new tests (tests fixed).** `derive_structures_p609d_unit_test.cpp`: `vectors()` was ambiguous between two fixture namespaces (now `p609d_f::vectors()`), and three `const IRow&` bound to temporaries (now values). `derive_structures_p609d_property_test.cpp`: a `std::string` built from a byte vector (now `const auto`).

**L-37. `check-world` prints the differing report lines (reference).** It only counted them; it now names each `[structures]` line that differs, which is how L-31 was found.

### What moved with the version and the data file

- 69 older test files: version constants and gates to 0.60.0 (a gate on 0.59.0 now also accepts 0.60.0), report headers to v19.
- Shipped-data hash (`game/data/derive/structures.toml` gained eight fields): `p3_data_reference.py` gained `kinds_060()` and writes absent fields into the record (the 0.59.0 reader drops them; `--version 0.59.0` still reproduces the old three hashes). `p3-01-data.txt` re-recorded by it: `game/data` ffcd759e..., `geo` 64891fbb..., `geo-small` 66e051a1...; the pin in `history_alliances_data_test.cpp` follows. The shipped file was copied over the 14 test-root copies that were byte-identical to the 0.59.0 shipped file (`geo`, `geo-small`, `creatures`, `routes`, `marks`, `ferry`, `rock`, `rock/forced`, `rock/plain`, `sites`, and the four `sky/*` roots); `structures-deep`, `-dug`, `-flat`, `-small` and `holds/*` are fixtures and were kept.
- L-M1 goldens re-recorded from their references with only the version stamp changed (`STAMP_060` in `p3_report_reference.py`; the timeline, browser and markers references follow): `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt`, the header and one `table meta` line of `p4-04-markers.txt`, and the two pins of `history_report_v3_test.cpp`.
- Nine per-stage goldens whose only version-carrying lines are `constant version` and `constant report_header` were stamped in place, as at P6-09 (`p6-02-roads`, `p6-04a-prizes`, `p6-06a-ferries`, `p6-07a-rock`, `p6-07b-floor`, `p6-07-hooks`, `p6-08a-creatures`, `p6-08c-plans`, `p6-08d-sky`); their references' constants were changed to match.
- Not recorded, by the brief: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the world-file pins of the two `-other` entries.

### Results

- `linux-gcc-release`: builds with 0 warnings, tests included; lint 0 findings (355 C++ files).
- `ctest -R 'structures|p609|golden|partition'`: 38 entries, all pass (`-slow-structures-p609d` among them); `-L slow -R 'structures|sky'`: 3 of 3 pass. The six `structures-p609d` entries were run again after L-33 and pass.
- Reference `check-world --tuning shipped --cli` at 1024, seeds 0 to 19, 25 and 102: 0 differences on all 22.
- Whole suite with `--test-dir` (281 entries, the 55 slow ones included, 10,221 s at `-j 3`): of the 226 default entries all pass but `worldgen-tests-other` and `worldgen-cli-tests-other`, which fail only on world-file pins (`db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498` and `:511`, `cli_golden_test.cpp:132` and `:135`, `cli_p1_generate_test.cpp`). Of the slow entries 52 pass; the three that fail are the stale identity goldens known since P6-08d (`-slow-floor`, `-slow-rock`, `worldgen-cli-tests-slow-other`), which stay for P6-10.
- `linux-clang-release`: builds with 0 warnings; the same 38 entries pass; `hash --detail` is identical to GCC's on seeds 0 to 4, 25 and 102 at 1024.
- Measured, seed 0 at 1024: `holds = 39/26/38/1`, `hold_rooms = 596/310/43/85/229`, `hold_levels = 88/83/0`, `hold_fit = 78/0/0`, `hold_wear = 10/0`, `rooms_dropped = 43`. Over the 22 worlds the first `holds` count runs from 9 to 101. Targets were not calibrated.

### Open

- L-35 (the default-constructed tuning) is the lead's to decide.
- The reference draws no hold picture, so no pixel hash of a rich hold is compared with an independent source.
- `docs/sample-world.md` and the world-file golden records still describe 0.59.0.
- Not run, by the brief: debug and sanitizer presets, MSVC, the Godot extension and viewer checks, `world-hashes.sh`.

Logs: `~/.cache/the-unmapped/out/p6-09d/int/` (`gcc.status`, `clang.status`, `lint.log`, `ctest-full-gcc.log`, `ctest-slow-gcc.log`, `ctest-clang.log`, `ctest3.log`, `other.log`, `cw/cw-<seed>.txt`, `worlds/`, `worlds-clang/`, `hashcmp.txt`).

### P6-09d r3: lead rulings on the spec (2026-12-24)

Paul, 2026-12-24 (Q-P6-09d-4): the world critic's hold findings are fixed in this stage before it merges. Rulings on spec r3, section 21 items 6 to 13:

- **L-38** The world report stays format v19 with the new lines of r3. v19 never reached `main`, as with the generator version 0.60.0. Where spec r3 says v20, read v19.
- **L-39** Schema stays 35 (items 1 and 8): no DDL and no new code value.
- **L-40** Accepted as written: with `hold_wear` 2 a plan dwelling row and an emptied plan gallery may collapse (item 7); the room order changes with `hold_cellars` 1 and no r2 golden survives with the switches on (item 9); a join is a line by record and RH15 reports how often it passes a plan room (item 11); the things not taken go to P6-10 (item 12); the property entry splits into `-a` and `-b` (item 13).
- **L-41** Q-P6-09d-5 and Q-P6-09d-6 are put to Paul; the stage is built on the recommendations (cellars allowed through `hold_sink_levels`; no hoard for empty fallen holds in this stage). Both are switches or omissions, so his answer changes tuning or a later stage, not the code.

## P6-09d r3 integration (2026-12-24): engine, tests and reference integrated

Head before: merge f68cadf6 (engine fd5684d5, tests and reference 46fb1939; no merge conflict). Spec `docs/specs/p6-09d-richer-holds.md` r3; generator 0.60.0, schema 35, world report v19 (L-38, L-39). **No engine file and no rule of the reference changed in this pass, and no world byte moved since fd5684d5.** Preset `linux-gcc-release` only.

### Engine against reference

`p6_09_structures_reference.py check-world --tuning shipped --cli` at 1024 on seeds 0 to 9, 25 and 42: **0 differences on all 12 worlds** (rows of the nine tables, meta, report lines, invariants 10 to 16 of the reference's scan). The reference reproduces its committed goldens and grids (`selfcheck`, `holds-golden --check --no-gate`, `holds-grids --check`, `golden --check`, `grids --check`). The 82 hand grids of `data/holds` (24 of r2, 29 of r3 and their 29 twins), the `vector3` lines and the 21 world cases of `p6-09d-holds.txt` pass against the engine without a change to either side, so the readings T-1 to T-20 and the engine's 1 to 18 agree wherever a grid or a world reaches them. No golden of the stage was re-recorded.

### Differences found (all in the uncompiled C++ tests)

| # | Where | What | Wrong side |
| --- | --- | --- | --- |
| 1 | `derive_structures_p609d_property_test.cpp` | a tuning map and a counter both named `worn` (compile error) | test |
| 2 | `derive_structures_p609d_unit_test.cpp` | every r2 grid was expected to set `hold_wear 1`; `fallen_hold_nowear` sets 0, its subject | test |
| 3 | `p6_09_checks.hpp`, invariant 6 of P6-09 | the item count per kind took items from covered sites only; with `hold_items` 1 a hold also holds the books and chronicles of 9.2 items 1 and 2. For a hold kinds 4 and 5 are now a lower bound here; the exact count is invariant 15 of `p6_09d_r3_checks.hpp` | test (the older scan) |
| 4 | `derive_structures_p609d_golden_test.cpp`, the seed 42 witness | it asked for a damaged great hall; spec 9.1 asks for a damaged room, and the great hall is damaged only by the floor. Settlement 55 has four damaged rooms by draw, two collapsed and three blocked ways, the great hall intact | test |
| 5 | `p3_data_reference.py` | did not know the thirteen r3 fields (`kinds_060` and the record) | reference, extended |

### Proposed rulings (for the lead)

- **L-42. The strongroom's predicate is read before the delving levels are laid.** A prize is "bound for the horror's chamber" when the hold has a deep warren with a seal and its site's occupant is of type 2 or 3 (engine reading 9, tests' T-9; both sides are built so and agree). If the gate unit is then dropped, the prize lies by 10.7. Not seen in any world or grid; the spec's 9.2 item 3 should state the predicate.
- **L-43. The floor's "no room of the hold is collapsed" and its break cover the whole hold, delving levels included** (engine reading 11, T-12; both sides agree).
- **L-44. The readings both sides share stand as built**: the den's half sizes at key 4089 (T-1), the reach box's halving (T-2), dropped legs counted one each (T-5, engine 8), cellar legs at indices 1 and 4 with no drawn length, also with `hold_forms` 0 (T-7, engine 4 and 5), the strongroom on a population level when `hold_cellars` is 0 (T-8, engine 10), the 9.2 rows appended after the P6-09 items (T-16), join covers kept clear with `hold_forms` 0 too (engine 2), rough loops only with `hold_forms` 1 (engine 7), `hold_wear` 2 with `hold_rich` 0 acting as 1 (engine 13).
- **L-45. The seed 42 witness of 19.1** reads "a damaged room and a collapsed room or a blocked way" (difference 4).

### What moved with the tuning file

`game/data/derive/structures.toml` (`hold_wear` 2 and thirteen lines) and its fourteen test-root copies are the engine's. `p3-01-data.txt` re-recorded by `p3_data_reference.py golden`: `game/data` 16c3d567... (the engine's `content_hash`), `geo` 564d9ce4..., `geo-small` 8a9d85eb...; `--version 0.59.0` still gives cfc10ede.... The pin in `history_alliances_data_test.cpp` follows. The generator version and the report header did not change, so no L-M1 stamp moved and no other golden failed. Not recorded, by the brief: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the world-file pins of the `-other` entries.

### Results (`linux-gcc-release`)

- Build 0 warnings, tests included; lint 0 findings (355 C++ files).
- `ctest -R 'structures|p609|holds|golden|partition'` (default entries): 37 of 37 pass. Slow entries `structures|sky`: 3 of 3 pass (`-slow-structures-p609d` with the seed 42 and seed 25 witnesses).
- Full default suite, `-j 3`, 3,489 s: 226 of 227 pass. `worldgen-cli-tests-other` fails on world-file pins only (`cli_golden_test.cpp:132` and `:135`, `cli_p1_generate_test.cpp`; 5 of 56 cases). `worldgen-tests-other` passes.
- r2 identity: a copy of `game/data` with the `holds-r2` tuning (under a `[derive.structures]` header, which the fixture file lacks), seeds 0, 2 and 25 at 1024, against the hashes of the r2 binary (`r3-impl/base/`): every `hash --detail` line equal but `file` and `table meta` (98 lines each).

### Not covered

- Invariant 11 (forms differ; the hub's wanted centre) and invariant 16's free-level test stay in the reference's scan and in ST14: neither the form nor the wanted centre is stored, so a C++ scan of the rows cannot state them without porting H7. The reference's scan ran on the 12 worlds above with no finding.
- The witnesses seed 42 settlement 55 and seed 25 settlement 7 have no golden line; their slow cases assert the spec's words on the rows, and `check-world` gave 0 differences on both worlds.
- The reader cases `d_st5_hall_collapsed`, `d_st7_join_from_room` and `d_st8_annals_missing` pass in the reader entry (the engine author had not run them).
- The edge of L-42 (a dropped gate unit) has no grid. `hold_wear` 2 against 1 on one world, RH13 and RH18 as C++ cases, and a `--hold-plan` picture with a join: as listed in the tests notes 13.4.
- Not run, by the brief: other presets, MSVC, the viewer checks, `world-hashes.sh`, the slow suites other than `structures` and `sky`, calibration of RH12 to RH18.

Logs: `~/.cache/the-unmapped/out/p6-09d/r3-int/` (`build.status`, `gate.status`, `lint.log`, `ctest-sub.log`, `ctest-slow.log`, `ctest-full.log`, `ref.log`, `cw/`, `worlds/`, `r2id/`).

### P6-09d r3 integration: lead confirmation (2026-12-24)

The lead confirms the rulings proposed above as written: L-42 (the horror-chamber predicate for the strongroom is read before the delving levels are laid; the as-built spec states it), L-43 (the wear floor covers the whole hold, delving levels included), L-44 (the shared readings stand as built) and L-45 (the seed 42 witness asks for a damaged room, as spec 9.1 does). Left for P6-10: a hand grid for L-42's dropped-gate edge, golden lines for the seed 42 and seed 25 witnesses, and a stored form so that invariants 11 and 16 can be tested outside the reference scan.

### P6-09d r4: lead rulings on the spec (2026-12-24)

- **L-46** The r4 spec is approved as written. Accepted readings: added legs are not join targets (joins precede legs; a head joins the hub or an already joined head, or ends at the first connected room it meets); sunk groups are stored in join order, so room sequence numbers and wear draws move against r3 (no r3 golden with joins survives with `hold_join_chain` 1); a join may end at a dwelling row; `hold_joins` prints a third count (the forced joins); RH13's floor reads "some hold that meets RH7"; RH15 keeps its bound of 10% and calibration measures the forced share. RH14's recipe share is restated to 40% (world critic R4). Generator 0.60.0, schema 35 and report v19 stand (L-38, L-39).
- **L-47** Left for P6-10 from the r3 read and audit: critic R2, R6, R7, R8; audit R3-A1 to R3-A5.

- **L-48** (lead, 2026-12-24) The third count of `hold_joins` follows spec 15 (joined heads whose join's `a` is not a hub), not L-46's "forced joins" wording. Engine reading 1 and the tests' T-21 agree; a forced join cannot be read from the tables.

## P6-09d r4 integration (2026-12-24): engine, tests and reference integrated

Head before: merge 173b8adf (engine e4786875, tests and reference f4ca590f; no merge conflict: only the tests branch had edited `structures-small/derive/structures.toml`, which holds `hold_row_deep_max = 7`, `hold_join_chain = 1` and `hold_den_deep_min = 2` once each and differs from the shipped file only by the shipped file's seven header lines, as before). Spec `docs/specs/p6-09d-richer-holds.md` r4; generator 0.60.0, schema 35, world report v19. **No engine file and no rule of the reference changed in this pass, and no world byte moved since e4786875.** Preset `linux-gcc-release` only. One fix round.

### Engine against reference

`p6_09_structures_reference.py check-world --tuning shipped --cli` at 1024 on seeds 0 to 9, 18, 25 and 42: **0 differences on all 13 worlds**. The reference reproduces its committed goldens and grids (`selfcheck`, `holds-golden --check --no-gate`, `holds-grids --check`, `golden --check`, `grids --check`). The 124 hand grids of `data/holds`, the `vector4` lines, the `join` and `joins4` lines and the 29 world cases of `p6-09d-holds.txt` pass against the engine with no change to engine or reference, and the `holds-r3-*` cases give r3's table hashes. No golden of the stage was re-recorded.

The engineer's ten readings against T-20 to T-34: no disagreement found. T-21 = engine 1 (L-48). T-22 (heads: sunk plot halls by part seq, then galleries) and T-28 (candidate keys) agree with the engine's rounds (reading 8) on every grid's `join` lines and on the 13 worlds. T-23 (a first point that touches no cover cell of `a` is an end point of `a`) = engine 5, with engine 2 for a gallery with no point. T-27 (den bound on rough quarter rooms only, not capped by `hold_row_deep_max`) = engine 7. T-29 (one join link per hall tunnel, same `a` and points) = engine 9. T-33: the engine's ST7 gives `structure: x<id> link <seq> is malformed` for `d_st7_join_diagonal`; the reader entry passes with all 23 cases. Engine readings 3, 4 and 6 (cover as section-2 gallery covers, tree parent, unstored `idx`) have no counterpart in the tests and move no stored row the reference disagrees with.

### Differences found (all in the uncompiled C++ tests; all compiled at the first build)

| # | Where | What | Wrong side |
| --- | --- | --- | --- |
| 1 | `derive_structures_p609_test.cpp:251` | looked for the golden line `meta_keys 82 `; the golden has 84 | test |
| 2 | `derive_structures_p609d_r3_unit_test.cpp` | the r3 hand facts of `row_refs` took `hold_row_deep_max` from the shipped tuning, now 7 (foreseen in tests notes 14.4); the case sets 6 | test |
| 3 | `derive_structures_p609d_unit_test.cpp`, the grid comparison | counted the new `grid <name> join` lines among the rows the engine must give; they are the r4 unit file's | test |
| 4 | `cli_structures_p609d_test.cpp`, `hold_fields()` | the list of optional lines lacked the two r4 fields, so "a file without the optional lines" kept them | test |
| 5 | `derive_structures_p609d_r3_property_test.cpp`, `census_of` | counted a join only when its `a` is the hub; with `hold_join_chain` 1 and `hold_cellars` 1 any connected room may be `a` (8.2) | test |
| 6 | `p3_data_reference.py`, `kinds_060` | did not know the two r4 fields | reference, extended |

### Proposed rulings (for the lead)

- **L-49. The readings both sides share stand as built**: T-22, T-23, T-27 to T-30 and the engine's 2 to 9 as listed above; in particular a den is at least two steps on its lesser side whatever `hold_den_deep_min`, the bound acts on rough quarter rooms of population levels only, and a blocked candidate is tried again each round.
- **L-50. `hold_joins` prints three counts in every world** (T-32), `x/y/0` with the chain off.

### What moved with the tuning file

`p3-01-data.txt` re-recorded by `p3_data_reference.py golden`: `game/data` fc624a32..., `geo` 7e221871..., `geo-small` 76ad1853...; the pin in `history_alliances_data_test.cpp` follows. `p3_data_reference.py --version 0.59.0 hash game/data` now refuses the checkout's root (unknown key `hold_join_chain`); no test uses that form on the shipped root. No L-M1 stamp moved. The counts 65 fields and 84 meta keys were already the tests'; only difference 1 was stale. Not recorded, by the brief: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the world-file pins of the `-other` entries.

### Results (`linux-gcc-release`)

- Build 0 warnings, tests included; lint self-test passes, 0 findings (355 C++ files).
- `ctest -R 'structures|p609|holds|golden|partition'` (default entries): 37 of 37 pass (591 s). Slow entries `structures|sky`: 3 of 3 pass.
- Full default suite, `-j 3`, 3,500 s: 226 of 227 pass. `worldgen-cli-tests-other` fails on world-file pins only (`cli_golden_test.cpp:132` and `:135`, `cli_p1_generate_test.cpp` lines 92 to 175; 5 of 56 cases). `worldgen-tests-other` passes.
- r3 identity: a copy of `game/data` with the `holds-r3` fixture tuning (under a `[derive.structures]` header), seeds 0, 2 and 25 at 1024, against `hash --detail` of the r3 worlds in `r3-calib/final/`: every line equal but `file` and `table meta` (98 lines each).

### Not covered

- No world of the 13 or of the reference's goldens is known to hold a forced join (not readable from tables); the forced rule rests on grid `r4_forced` and the scene vectors.
- The slow witnesses (seed 42 settlement 55, seed 18 settlement 23) pass as worded; they have no golden line.
- `check-world` on the 200 calibration worlds (19.2) and the den share of 18.2 (34% at two steps or less in the reference's eight worlds against "about a quarter"): validation's.
- Not run, by the brief: other presets, MSVC, the viewer checks, `world-hashes.sh`, the other slow suites, calibration, pictures.

Logs: `~/.cache/the-unmapped/out/p6-09d/r4-int/` (`build.status`, `gate.status`, `lint.log`, `ctest-sub.log`, `ctest-slow.log`, `ctest-full.log`, `ctest-cli-other.log`, `ref.log`, `cw/`, `worlds/`, `r2id/`).

Lead, 2026-12-24: L-49 and L-50 are confirmed as proposed.

Lead, 2026-12-24, on L-49: "whatever `hold_den_deep_min`" is to be read with T-27: the lesser side of a den is at least min(2, `hold_den_deep_min`) steps. The engine bounds the depth by the field itself (`structures_hold_rich.cpp`, the r4 7.4 line), which is 2 as shipped and 1 when absent; spec r5 7.4 says so.
