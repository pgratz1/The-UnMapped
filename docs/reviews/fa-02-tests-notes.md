# FA-02 tests: notes for integration

Spec `docs/specs/fa-02-faiths.md` r2 (r1 first, then r2's uncovering with refuges), sections 15 and 17 (with 4 to 8, 10
to 13). Written by the test writer from the spec on branch `fa/02-tests` at 0.35.0, without the engineer's branch.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/reference/fa_02_faiths_reference.py` | The independent reference. Formulas of 1, 4 to 7, 10.2, 11.1; the tuning of 10.2 and `pantheon_hidden`; the catalogue rows 129 to 131 and the templates, cause words and occasion row 15; the replay (`FaithPantheon`, a subclass of `p5_08_pantheon_reference.Pantheon` that `use_036()` installs on the 0.35.0 chain of `fa_01_vassalage_reference.use_035()`; 2.1's run order, 4, 5.1, 5.2, 5.3 with 6, 7.1, 7.2 with r2's refuges, the T6 finish); rows checks F1 to F10, invariants 1 to 7 and 9 (F8 is 8), the stats of 13.1 item 8 (r2's four included), the `[faiths]` block, the `faith:` line, the refuge tail, the reads of 13.2 and the dump lines; I0 (`check-world --i0`: the zero tuning against 0.35.0's Pantheon on the same data, table for table, and the draws of 140 to 142); `units` (66 checks), `fixtures`, `check-world [--replay] [--i0]`, `replay`, `golden`, `readings`. |
| `worldgen/tests/reference/fa_02_h26_fixture.py` | H26 (`h26-v17.toml`, `.expected.txt`) from H25: the era of its docstring (every following word, changes with and without the overlord and back again, spreads by alliance, fealty and trade, grouped spread and going-under lines, the three refuge values, a refuge, hidden rows open at E, 17 followings). The expected file: `[faiths]`, `faith:` and `[stats]` lines from the reference, the refuge's `[sites]` tail, and the era's chronicle sentences rendered by `p3_report_reference`'s renderer with 11.2's templates (grouped as 13.1 item 6). |
| `worldgen/tests/data/faiths/` | `faiths-small.toml`, `faiths-forced.toml`, `zero.toml` (written by `fixtures`; every 10.2 field explicit, so calibration does not move them). |
| `worldgen/tests/golden/fa-02-faiths.txt` | Ten vectors, the streams and kinds lines, and the world cases faiths-small 0 to 9, faiths-forced 0 and zero 0 at 512 by replay on the 0.35.0 geographies; `shipped-42-1024` PENDING until the root holds the 0.36.0 fields. |
| `worldgen/tests/history/fa_02_api.hpp` | Constants, 10.2's table, the fixture parser and contents, generated worlds (tags `fa02-*`), `FA02_REQUIRE_INTEGRATED()`, and at its top the list of what the implementation must provide. |
| `worldgen/tests/history/fa_02_api_impl.hpp` | The only file that calls new library API (Timeline's four reads, `following_word`, the browser's block, a GodState seam). Compiled only with `UNMAPPED_FA02_API`. |
| `worldgen/tests/history/fa_02_checks.hpp` | The C++ port: `fa02_f` (formulas and vectors) and `fa02_check` (rows, F1 to F10, invariants, stats, 13.2's reads). |
| `history_faiths_data_test.cpp` | Item 1. |
| `history_faiths_unit_test.cpp` | Items 2 to 8 on world rows (faiths-small, the variants spread_step_max 1 and vassal_faith 0, faiths-forced), 11, 13. |
| `history_faiths_reader_test.cpp` | Item 10 (F1, F3, F4, F6, F7, F9, F10 by SQL on a faiths-forced world, both readers, exact messages; schema 16 refused). |
| `history_faiths_report_test.cpp` | Items 9 and 12 on H26. |
| `history_faiths_golden_test.cpp` | The vectors (run now), the streams and kinds lines, the stats of each recorded world case. |
| `history_faiths_property_a_test.cpp`, `_b_test.cpp`, `fa_02_property_common.hpp` | Item 14: faiths-small and shipped seeds 0 to 9 at 512, threads, resume, I0 on rows; slow suite `faiths-slow`. |
| `p3_data_reference.py` | 17.4: a root of FA-01 or later read before 0.34.0 drops what the older listing does not know (`LATER_PRUNED`), and at 0.29.0 takes `history.report` from git `545b9b7`; `p5_07_h19_fixture.py` runs again and writes H19 byte for byte. |
| `p3_peoples_reference.py`, `p5_06_figures_reference.py` | The 131-kind catalogue served; kind 130 in P5-06 6.4 rule 3 (flag set by `use_036`). |
| `worldgen/tests/CMakeLists.txt` | Sources; `SHARD faiths`, `faiths-golden`, `faiths-property-a`, `faiths-property-b`; `SLOW slow-faiths`. |

## Readings (F-T1 to F-T16; also `fa_02_faiths_reference.py readings`)

- **F-T1** (1, 5.1, 6.9) tau = -1 uses `steady` for the new factors (5.2's `temper_convert_permille`, 7.2's temper); adoption and suppression keep P5-08's as-built 1000 for tau = -1 (equal on the shipped data).
- **F-T2** (5) "At most one of 5.1, 5.2 and 6" read as 5.1, 5.2, 5.3: a pair whose change was eligible but not drawn may still be put down in the same pass.
- **F-T3** (5.2 item 5) The regard adds are literal, an add of 0 (forsake_points 0) included.
- **F-T4** (5.2) A faith_changed is not among a later suppression's causes (P5-08 6.9 item 3 lists 105, 106, 107).
- **F-T5** (7.1) "The first that applies": rule 1 applying with an older event waits; rule 2 is not tried that step.
- **F-T6** (7.2, 5.2) convert_permille 0 and uncover_permille 0 draw nothing (keyed draws: no effect elsewhere).
- **F-T7** (12.2) The reader runs F1, F2, F5, F6 over relation rows in key order, then F3, F4, F7, F8, F9 over events in id order, then F10 over sites in id order; the first failure is the error. F10's prefix read as `corrupt table 'site': row <id>: `.
- **F-T8** (12.2 F8) "As P5-11's text": `artifact_corrupted: ar<a> does not cite its holding and making`.
- **F-T9** (13.1 item 8) `faiths_adopted_overlord` reads the overlord and its faith in force at the 107 by event ids.
- **F-T10** (17.3) faiths-forced = faiths-small with convert, hidden and uncover at 1000, convert_regard and margin 0, convert_min_years and uncover_min_years 1, suppress_permille 600 ("scripted" read as certain once eligible).
- **F-T11** (12.2, P5-08 9) A temple opened by a 130 (5.2 item 4) has origin_event 130; r2 amends P5-08 9's kind 7 check but not its kind 6 check, which would refuse it. The reference accepts 105, 107 and 130; the lead should amend the kind 6 row too.
- **F-T12** (13.1 item 2) "At E" lists read the rows open at E.
- **F-T13** (15 item 5) A 106's link is in force at the event by ids; a vassal link is a `vassal` row either way.
- **F-T14** (12.2 F5, 15 item 7) A row closed by the following's ending event may carry an `until` a step after `ended_year` (rows are dated at the bookkeeping of the step that closes them; a realm ended after the pantheon's run is read by the next step's log). Seen in the replay (faiths-small seed 1). F5 read as: open at E, or closed after `ended_year` by another event than the ending event.
- **F-T15** (15 item 1, 2.1) A spread into the town's owner (step 7) comes after the hidden endings (step 4): the row stays in force with the open cult_in until the next step, which closes it with that spread. Seen in the replay (seed 2). Invariant 1 read as allowing exactly that overlap.
- **F-T16** (15 items 3, 4, 6) "Belonged to e's civilization" read as held in the event's year (census owner at the year or just before): a town may be sacked later in the same year (seed 9).

Spec gaps reported, not guessed beyond the readings: F2's message year is the later row's `since`; 12.2's F9 says the joined site is "open at the 131's year" (read: opened at or before and not ended by then); 7.2's height cell is P5-06's `height_cell(m, r, [], 0)` as for the sanctum, so a refuge may take a cell next to the sanctum.

## Not covered, and why

- Item 2's u = p - 1 / u = p, the regard order of item 4, item 5's Q4 budget after the draw: no seam (the spec gives none); covered by the formula vectors and by the replay, which must equal the engine table for table (`check-world --replay`).
- Item 11 (GodState): no public seam; `godstate_problems` reports "not testable" unless the engineer adds one; the replay covers it.
- Item 13's dump lines: the dump is `timeline_support.hpp`'s; adding `hidden <k> <u> <since>` there re-records `p4-01-timeline.txt` (integration part 2). The reference has `dump_lines`.
- F2 and F8 in C++: the generated sample may lack the rows; both are in the reference's units on hand-made rows.
- H26 does not hold a following hidden in towns and at a sanctum at once, nor a faith corruption by a 130 (artifact rows); 15 item 9 is checked on generated worlds.
- `p3_report_reference.py` v17 and `p4_browser_reference.py` (17.3): not done; H26's expected lines come from this reference and the renderer. The full report goldens need v17 there (integration part 2).
- `p5_07_h19_fixture.py --lines` still fails later in the report reference (`god` table width at 0.29.0); 17.4 asks only that H19 is written byte for byte, which it is.
- `p3_data_reference.py check` has ten failures before this branch (spec listings of culture, monster and race values); with 17.4 it now reaches the golden comparison, whose from-spec mode inherits them.

## Integration to-do

1. Provide the items listed at the top of `fa_02_api.hpp`, define `UNMAPPED_FA02_API`, add `h26-v17` to `hrtest::fixture_names()`, and make `fa_01_api_impl.hpp`'s stage set `pantheon.set_vassals` (resume).
2. `p3_data_reference.py`: the 0.36.0 fields (17.3); `fa_02_faiths_reference.stripped_root` already reads a 0.36.0 root.
3. Run on C++ worlds: `fa_02_faiths_reference.py check-world DB... --replay --tuning faiths-small` (seeds 0 to 9 at 512), `--tuning faiths-forced`, `--tuning zero --i0`, and shipped worlds with `--tuning shipped`.
4. Re-record `fa-02-faiths.txt` with `golden --geo DIR` on a 0.36.0 root (the shipped case then); never from C++ output.

## Runs (this branch)

- `fa_02_faiths_reference.py units`: 66 checks, 0 failures. `fixtures`: three files read back.
- Replay of faiths-small seeds 0 to 9, faiths-forced 0 and zero 0 at 512 on the 0.35.0 geographies (`~/.cache/the-unmapped/out/fa01a-int1/geo`): no reader or invariant problem after F-T14 to F-T16 (see the golden run). `check-world --i0` on geo-0-512: 0 problems (zero equals 0.35.0's rules; no draw of 140 to 142).
- `fa_02_h26_fixture.py`: 0 problems; `p5_07_h19_fixture.py`: H19 identical.
- `linux-gcc-release` builds `worldgen-tests` with the new files (without `UNMAPPED_FA02_API`; the impl file needs the
  0.36.0 API). `ctest -R 'worldgen-tests-(faiths|partition)'`: 5 of 5 pass. Test cases per entry: `-faiths` 21 (data 6,
  unit 7, reader 5, report 3), `-faiths-golden` 3, `-faiths-property-a` 3, `-faiths-property-b` 2, `-slow-faiths` 1.
  Before integration only the two golden cases without the guard run (the vectors: the C++ port equals the reference).
- Not run: debug presets, `linux-clang-asan`, the slow suite (nothing to run before integration).
