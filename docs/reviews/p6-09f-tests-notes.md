# P6-09f audit fixes: tests notes

Test writer, 2027-01-01, from the writer's report to the lead. Spec section 12. Written from the spec, independently of the implementation; all nineteen tests pass against the engineers' code and no implementation defect was found.

## Files added

| Entry | File | Holds | Time |
| --- | --- | --- | --- |
| `worldgen-tests-output-files` | `worldgen/tests/db_output_file_test.cpp` | T1 to T8, plus: destructor and moved-from behaviour of a claim; mode 0644 less the umask (L-F1, POSIX); a directory or dangling link at a name counts as taken; the "cannot create" text; no fallback for a directory at `<out>` | 1.3 s |
| `worldgen-cli-tests-output-safety` | `tools/worldgen-cli/tests/cli_output_safety_p609f_test.cpp` | T9 to T14, plus D-5 through a hard link at the default path | 1.7 s |
| `worldgen-cli-tests-render-options` | `tools/worldgen-cli/tests/cli_render_options_p609f_test.cpp` | T15 to T18, with its own copy of the 6.1 table; "yes" cells are checked too (the command passes the option check and ends at the missing world with exit 3) | 3.1 s |
| `gdext-terrain-tests` | `gdext/tests/rock_maps_test.cpp` | T19, 4 cases | |

## Files changed

- Spec 12.5: `db_finalize_test.cpp`, `db_writer_reader_test.cpp`, `cli_test_support.hpp`.
- `worldgen/tests/db_test_support.hpp`: new helper `temporaries_in` (names containing `.partial-` or `.replaced-`), used by `db_finalize_test.cpp`, `stages_test_pattern_test.cpp` and `stages_climate_golden_test.cpp` (the last found by the engineer after the first pass).
- Titles or comments only: `stages_pipeline_test.cpp`, `generate_output_test.cpp`, `stages_regions_golden_test.cpp`, `cli_audit_test.cpp`, `cli_generate_test.cpp` (all already compare the whole directory listing).
- `tools/worldgen-cli/tests/process.cpp`: the capture-file counter is atomic, because T12 starts two children from two threads.
- CMake: SHARD lines in the two tests `CMakeLists.txt`; the test list in `gdext/CMakeLists.txt`.

No other test looks for the exact name `<out>.partial`; the `.partial` names in `tools/ci` scripts are their own temporary files.

## Results (`linux-gcc-release`)

- The three new entries and both `-partition` entries pass.
- All `db_*` tests, `stages_test_pattern`, `stages_pipeline`, `generate_output`: 88 cases pass; after the 12.5 leftovers, the 24 cases of the two golden files pass on the rebuilt binary.
- T19: 4 cases pass in the gdext tree, and in a private GCC address and undefined-behaviour sanitizer build of the test and `texture_set.cpp`.
- 13 CLI entries most likely affected pass: territory, marks, plans, creatures, sky, structures, matter, matter-sides, passes-climate, biomes, regions, resources-generate, other.
- Lint: 0 findings (its default scan leaves out the tests directories).

Not run: the full suite, clang, debug or Windows presets, `world-hashes.sh`, the rest of `gdext-terrain-tests`, the Godot checks. The Windows branches of T5 and T12 have never been compiled or run.

## Readings and gaps

- Readings recorded as L-F8 to L-F10.
- Not covered: 4.1 step 5 "something is at `<out>` again" (no hook can make a file appear between the two renames; only the failed rename back is tested); a killed run leaving its files (3.4); the viewer's use of `matter_visible` (left to `gdext-headless-check`); invariant 7, unchanged bytes (left to the gate's `world-hashes.sh expect`).
- Seen in passing: `worldgen-cli-tests-plans` tests nothing today (L-F12).
