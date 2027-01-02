# P6-09f audit fixes: determinism audit

Determinism auditor, 2027-01-01. Branch `p6/09f-audit-fixes` at 4e661744, base 17dc1d4b. Change audited: `git diff 17dc1d4b 4e661744 -- worldgen tools`. Read in full: `worldgen/src/db/output_file.cpp`, `worldgen/include/worldgen/db/output_file.hpp`, the diff of `writer.cpp`, `db/testing.hpp`, `db/result.hpp`, `inspect/matter_index.hpp`, `generate.hpp`, `tools/worldgen-cli/output.*` and `cli.cpp`; `WorldWriter::finalize` whole; `sqlite3RunVacuum` of the vendored SQLite 3.54.1 up to its commit. Spec `docs/specs/p6-09f-audit-fixes.md` r2, sections 3, 4, 11, 12.6.

## Verdict

**PASS, with advisories.** No blocking finding. Nothing in the change can give different world, report or image bytes on another compiler or platform, or between two runs. This audit read code and ran the lint and one small SQLite experiment; it built nothing and ran no project test. The proof of "no world byte changes" on every preset is CI run 53226963867, which was still building when this was written.

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 27 snippet files, 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 373 C++ files and 18 CMake files scanned, 0 findings. The stage adds no suppression.
- The lint is unchanged (this task allowed no edit but the report). See "Lint follow-up".

## Blocking findings

None.

## The seven points

**1. The process id reaches file names and stderr only: holds.** `process_id()` has one caller, `OutputClaim::create` (`output_file.cpp:155`), and its text goes only into `partial_utf8_`, `aside_utf8_` and the journal path. From there:

- `VACUUM INTO ?1` takes it as a file name (`writer.cpp:2142`); see point 2.
- The `meta` rows are built and written before the claim exists (steps 4 and 5 come before `writer.cpp:2136`), so they cannot hold it.
- Error messages carry it. The CLI prints them through `print_error`, to stderr. The stdout lines of `render` and `report` use `<out>` or the report text, never the partial.

**2. `VACUUM INTO` an existing empty file gives the bytes of a missing file: holds.** In `sqlite3RunVacuum` the target is attached with `SQLITE_OPEN_CREATE`, so a missing file is created empty by the open itself. The only test that follows is `sqlite3OsFileSize(...) != SQLITE_OK || sz > 0`, which refuses a file that is not empty. From there both cases run the same code on a file of size 0; page size, reserve, auto-vacuum, encoding and meta values come from the working database. This is common code above the VFS, so it holds on Unix and Windows alike. The target's path is not written into the database. The attached schema's random name (`vacuum_%016llx`) predates this stage and is not stored either.

Experiment with the system's SQLite 3.46.1 (not the vendored version, so supporting evidence only): one 20000-row table with an index, vacuumed into a missing file and into two empty files with different `.partial-<pid>-<k>` names. All three outputs are 532480 bytes with the same SHA-256, and none contains the text `partial`.

**3. Destructor order: holds.** In `finalize` the `std::optional<OutputClaim> claim` is declared before `closer` (`writer.cpp:2118`, `:2119`), so `CloseOnExit` runs first and the claim removes files second, for returns and exceptions alike. The `vacuum` statement lives in an inner block and is finalized before either. The local `claimed` is moved from, and the move sets its state to `idle`, so its earlier destruction removes nothing. A throw in `verify_partial` unwinds its own read connection first. On the normal path the explicit close precedes the verification and the rename, as before.

**4. A skipped suffix never deletes a foreign journal: holds.** Before the journal and aside checks the state is `created`, in which `release()` removes the partial only (`output_file.cpp:143`). The state becomes `claimed` only after both names were seen free. An `EEXIST` leaves the state `idle`, and nothing is removed. The aside file is never removed by `release()`. One race between two claims of equal S is A1.

**5. No clock, random source, address or thread id: holds.** None in the added lines of the library or the CLI. The attempt counter k is a local that starts at 0 in each call; there is no static or shared state.

**6. The `_WIN32` branch: no defect found by reading.**

- Paths go through `path_from_utf8` to `path.c_str()`, which is wide on MSVC; `_wfopen_s` takes `L"wbx"`, and `x` fails with `EEXIST` when the name exists. `wchar_t` is not named.
- `GetCurrentProcessId()` (32 bits, unsigned) is widened by an explicit cast and formatted by `format_u64`.
- `errno_t` to `int` is an explicit cast of the same type. There is no 64-bit narrowing and no `std::getenv`. `NOMINMAX` and `WIN32_LEAN_AND_MEAN` are set, and `<windows.h>` comes after the project headers.
- `const bool fallback_enabled = true` inside an `if` condition (`output_file.cpp:198`) is the construct the old `writer.cpp` had, which passed `/W4 /WX`.

**7. The CLI follows the same rules: holds.** `write_file_atomically` uses the same `OutputClaim`. The stream is scoped inside the claim, so it is closed before any removal. `is_same_file` only compares. The render table is a `constexpr` array walked in order, so which error is reported is fixed. The fault option is compiled only under `WORLDGEN_CLI_TEST_HOOKS`.

## Also checked

- `version.hpp`, `worldgen/tests/golden/`, `worldgen/tests/reference/`, `game/`, `cmake/`, `extern/`, `tools/ci/` and `tools/lint/` are untouched: no flag, SQLite setting, pin or tuning file changes.
- No row, row order, `meta` key or pragma changes. `finalize` keeps the order of steps 4 to 9.
- `matter_visible` is an integer comparison. With `--matter` it can only refuse a command line; it changes no pixel of an accepted one.
- `ReplaceFaults` defaults to all off; off Windows the fallback cannot run without a simulated failure.
- Uninitialised data: every member of `Creation`, `ReplaceFaults` and `OutputClaim` has a default or is set by the constructor.

## Advisories

None can change output bytes.

- **A1. `release()` frees the suffix before it has finished with it** (`output_file.cpp:146`, `:149`). It removes the partial, then the journal. Between the two calls another claimant with the same process id can create the same partial, see no journal, and start its `VACUUM INTO`; the first claim then deletes the second's live journal. The vendored SQLite reports a journal that is already gone as `SQLITE_IOERR_DELETE_NOENT`, and I found no place that forgives it, so the second writer would probably fail with `output_write_failed`. It needs two writers of one `<out>` with equal process ids: two threads of one process, or two containers or machines sharing a folder. The CLI runs one writer per process. Fix: remove the journal first and the partial last, so that the partial guards the suffix to the end, as spec 3.3 intends.
- **A2. CLI output files lose group write permission under umask 0002** (`output_file.cpp:61`). Reports and images were created by `std::ofstream` (mode 0666 less the umask) and now take 0644 less the umask from the claim. With umask 0002, which this machine has, a report goes from 0664 to 0644. World files are unchanged, since SQLite already used 0644. L-F1 speaks of the world file only, so the lead should either accept this for the CLI or give `create` a mode.
- **A3. An error other than "exists" ends the search for a name** (`output_file.cpp:158` to `:167`), as the spec says. On Windows a name whose deletion is pending can give access denied instead of `EEXIST`, so two concurrent writers could, rarely, see `output_write_failed`, which T5 does not list for Windows. If T5 is ever flaky there, look here first.

## Lint follow-up

A rule that allows `getpid` and `GetCurrentProcessId` only in `worldgen/src/db/output_file.cpp` would keep point 1 true without a reader. I suggest adding it in a later lint change; it is not needed for this merge.

## Not reviewed

- Nothing was compiled, and no project test or world was run. The engineer's report that all 27 pins match on `linux-gcc-release` was not repeated.
- The tests were only searched for banned constructs (`std::getenv`, `std::to_string`, `wchar_t`, `std::clamp`, wall clock: none in the added lines), not reviewed for coverage. `gdext/` was not reviewed.
- Merge condition outside this audit: run 53226963867 green on 4e661744, with the Windows hash comparison, which is the first compile and run of the `_WIN32` branch that this audit knows of.
