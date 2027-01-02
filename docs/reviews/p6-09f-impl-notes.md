# P6-09f audit fixes: implementation notes

Generator engineer, 2027-01-01, from the engineer's report to the lead. Spec `docs/specs/p6-09f-audit-fixes.md` r2, sections 3 to 7 (the CLI side of 7). Generator stays 0.63.0, schema 38.

## What was built

- **`worldgen/include/worldgen/db/output_file.hpp`, `worldgen/src/db/output_file.cpp`** (new): `OutputClaim::create` claims `<out>.partial-<pid>-<k>` by exclusive creation (`open(2)` O_EXCL mode 0644 on POSIX, `_wfopen_s` with `L"wbx"` on Windows), skipping a suffix whose journal or aside name is taken; `place` renames into `<out>`, with the rename-aside fallback of spec 4.1 on Windows or under fault injection; the destructor removes only files the claim created, through a separate `created` state so a skipped suffix never deletes a foreign journal. `ReplaceFaults` holds the fault flags. `process_id()` is the only place the process id is read; it reaches file names and stderr messages only.
- **`worldgen/src/db/writer.cpp`**: `finalize` claims at step 6 and gives `VACUUM INTO` the claim's path (an existing empty file). `claim` is declared before `closer`, so the working database closes before the claim removes files. `PARTIAL_SUFFIX` is gone; `FsFaults` in `db/testing.hpp` derives from `ReplaceFaults`, `remove_output_error` is gone. Comments corrected in `writer.hpp`, `result.hpp`, `testing.hpp`, `generate.hpp`, `stages/testing.hpp`.
- **`tools/worldgen-cli/output.cpp`, `output.hpp`**: `write_file_atomically` on `OutputClaim`; if the claimed partial cannot be opened the message is `cannot open '<partial>'` (`cannot create` comes from the claim). The hidden `report --test-output-faults LIST` exists in `worldgen-cli-test-hooks` only; without `--out` its words are checked and it has no effect.
- **`tools/worldgen-cli/cli.cpp`**: the same-file check of spec 5 for explicit and default output paths of `report` and `render`; one render option table that generates the command's option list and drives the single check before dispatch; the four copies of the output-path code are one helper, `render_output`; `--matter` with a year other than the final year is a usage error through `inspect::matter_visible`.
- **`worldgen/include/worldgen/inspect/matter_index.hpp`**: `matter_visible(year, end_year)` (added by the viewer engineer; the CLI uses it).

## Checks run (`linux-gcc-release` only)

- Lint self-test and lint: 0 findings.
- `world-hashes.sh generate` then `expect`: 27 of 27 pins match. (`expect` alone reads whatever files are present and at first reported false mismatches against old 0.60.0 files.)
- `worldgen-tests` on the finalize, output-file, writer-reader and generate-output files: 48 cases pass.
- 15 CTest entries pass: `worldgen-tests-output-files`; the CLI entries `output-safety`, `render-options`, `territory`, `matter`, `marks`, `creatures`, `sky`, `structures`, `plans`, `other`, `version`, `unknown-command`; both partition checks.
- By hand: every fault row of T6 through the CLI; the same-file refusals for the same path, `sub/..`, a symbolic link and a hard link; the option messages; `--matter` at years 0, 6000 and 9999; real `--plan`, `--plans` and `--sky` renders.

Not run: the full suite, other presets, any Windows or MSVC build (the `_WIN32` branch of `output_file.cpp` had never been compiled; CI run 53226963867 is its first test), the gdext checks.

## Readings of the spec

Recorded as lead rulings L-F5 to L-F8 in `p6-09f-lead-rulings.md`.
