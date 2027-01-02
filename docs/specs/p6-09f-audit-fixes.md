# P6-09f Audit fixes

Stage spec, **r2** (approved by the lead, 2027-01-01). Fixes the six findings of `docs/reviews/2027-01-01-external-code-review.md`, section 1. Generator stays **0.63.0**, schema **38**, world report format v23, history report format v24. **No world byte, no report byte, no golden file and no pin changes.** The changelog entry is headed by its date and the stage name.

| Finding | Severity | Section |
| --- | --- | --- |
| Out-of-bounds read in the rock material loader | high | 8 |
| `report` and `render` can destroy the source world | high | 5 |
| Temporary files: unrelated files deleted, concurrent writers collide | high | 3 |
| CLI draws great matter rings in any year | medium | 7 |
| The replacement fallback can lose the old output | medium | 4 |
| Invalid `render` options silently ignored | low | 6 |

"Lead" marks a decision the lead gave; "D-n" one taken here (section 13).

## 1. Scope

In scope: `worldgen/src/db/writer.cpp`, one new library file pair (3.1), `worldgen/include/worldgen/db/testing.hpp`, `matter_index.hpp`, `tools/worldgen-cli/`, `gdext/src/viewer/history_state_matter.cpp`, the rock loader of `gdext/src/terrain/terrain_preview_crags.cpp` with `texture_set.*`, and their tests.

Out of scope: any stage of the generator, any table, any report text, the review's sections 2 to 4 (architecture).

## 2. Inputs and outputs

No seed stream, parameter, layer or table is read or written differently. Outputs that change: names of temporary files (3), error texts and exit codes (5 to 7), one help text (6.4).

## 3. Temporary files (Lead)

### 3.1 One implementation (D-1)

New `worldgen/include/worldgen/db/output_file.hpp` and `worldgen/src/db/output_file.cpp`, namespace `worldgen::db`, used by `WorldWriter::finalize` and by the CLI's `write_file_atomically`:

```
struct ReplaceFaults;          // 4.3; all off by default

class OutputClaim {            // movable, not copyable
    [[nodiscard]] static Result<OutputClaim> create(std::string_view out_utf8, std::uint32_t mode);
    [[nodiscard]] const std::string& partial_utf8() const noexcept;
    [[nodiscard]] const std::string& aside_utf8() const noexcept;
    [[nodiscard]] Status place(bool replace, const ReplaceFaults& faults = {});   // section 4
    ~OutputClaim();            // unless placed: removes the partial and its journal, nothing else
};
```

### 3.2 Names

| File | Name |
| --- | --- |
| partial | `<out>.partial-<S>` |
| its journal (named by SQLite) | `<out>.partial-<S>-journal` |
| aside copy (4) | `<out>.replaced-<S>` |

S = `<pid>-<k>`: the process id and the attempt counter, both in canonical decimal. k starts at 0 in every call of `create`. The clock, a random source, an address and a thread id are never used.

### 3.3 `create`

For k = 0, 1, ..., 99:

1. Create the partial **exclusively** and close it: an empty file. POSIX: `open(2)` with `O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC` and the caller's `mode`, which the umask reduces. The writer passes 0644, so the world file keeps the mode SQLite gave it (lead ruling L-F1), and the CLI passes 0666, so reports and images keep the mode `std::ofstream` gave them (L-F14); Windows ignores the mode. MSVC: `_wfopen_s` with `L"wbx"` on `path.c_str()` (`std::fopen` is C4996, an error, and takes an ANSI path).
2. If that fails because the name exists (`EEXIST`; a directory or a dangling symbolic link counts): next k. Any other failure: `output_write_failed`, `cannot create '<partial>': <system message>`.
3. If anything exists (`symlink_status`) at the journal name or the aside name of S: remove the empty partial just created and take the next k. (D-2: SQLite would delete a foreign journal beside an empty database, and a rename would overwrite a foreign aside file.)
4. Else the claim is made.

After k = 99: `output_write_failed`, `cannot create a temporary file beside '<out>': 100 names are taken`.

While a claim's partial exists, no other run that follows these rules can take S, so the journal and aside names of S belong to the claim too.

### 3.4 Use

- **Writer.** `finalize` claims at step 6, after `check_output`, the meta rows and the integrity check, so an earlier failure creates no file. `VACUUM INTO` is given `partial_utf8()`; SQLite accepts an existing file of size 0. Steps 7 and 8 are unchanged.
- **CLI.** `write_file_atomically` claims after `check_output_location`, then writes the bytes to the partial, closes it and checks the stream as today. An error of `create` or `place` keeps its message and is exit 4.
- On every failure, returned or thrown, the writer closes the working database first, then removes the partial and its journal. This holds for failures before step 6 too (nothing to remove).
- Nothing else is deleted: no file named `<out>.partial`, `<out>.partial-journal`, or one of another S.
- A run that is killed may leave `<out>.partial-*` (and its `-journal`) or `<out>.replaced-*`. No later run removes them.

`PARTIAL_SUFFIX` in `writer.hpp` goes, or becomes `.partial-`. The comments that promise the old behaviour are corrected: `writer.hpp` (`finalize`), `result.hpp` (`output_write_failed`, `output_rename_failed`), `testing.hpp`, `generate.hpp`, `output.hpp`.

## 4. Replacing an existing output (Lead)

### 4.1 `place(replace, faults)`

The caller has already made its own last existence check under "refuse" (P0-02 14.7, unchanged, with today's messages).

1. Rename partial to `<out>`. Success: done.
2. Let `first` = `cannot rename '<partial>' to '<out>': <message>`. Return `output_rename_failed` with `first` unless all hold: `replace`; the fallback is enabled (on Windows always; elsewhere only when step 1 failed through `faults`); `<out>` is a regular file (`is_regular_file`, no error).
3. Rename `<out>` to the aside name. On failure return `first` + `; moving the existing file aside also failed: <message>`. `<out>` is untouched.
4. Rename partial to `<out>` (the retry). Success: remove the aside copy; a failure to remove it is ignored (the new file is in place, the result is Ok, the aside copy stays). Done.
5. The retry failed: if nothing exists at `<out>` (`symlink_status`), rename the aside copy back.
   - Put back: `first` + `; the retry failed: <message>; the existing file was put back`.
   - Not put back (the rename failed, or something is at `<out>` again): `first` + `; the retry failed: <message>; the existing file is kept as '<aside>'`. The aside copy is **not** deleted.

All errors are `output_rename_failed`; in every one the claim's destructor removes the partial. The remove-then-rename code is deleted in both places. The CLI's fallback, until now enabled on every platform, follows step 2 (D-3).

### 4.2 What is guaranteed

In every failure the bytes of the old output exist, at `<out>` or at the aside name that the message gives. If the process dies between steps 3 and 4 they are at the aside name.

### 4.3 Fault hooks

```
struct ReplaceFaults {                  // output_file.hpp
    std::uint32_t failing_renames = 0;  // the first n rename calls fail, in call order
    bool aside_error = false;           // step 3 fails
    bool retry_error = false;           // step 4 fails
    bool restore_error = false;         // the rename back of step 5 fails
    bool aside_remove_error = false;    // removing the aside copy in step 4 fails
};
struct FsFaults : ReplaceFaults {       // testing.hpp
    bool output_status_error = false;   // as today
};
```

- A simulated call does not touch the filesystem and reports permission denied. The flags matter only when step 1 fails, so a test sets `failing_renames = 1` with them.
- `FsFaults::remove_output_error` is removed: nothing is removed any more before the new file is in place.
- **CLI hook** (D-4), in `worldgen-cli-test-hooks` only (`WORLDGEN_CLI_TEST_HOOKS`): the hidden option `report --test-output-faults LIST`, LIST a comma-separated list of `place` (`failing_renames` = 1), `aside`, `retry`, `restore`, `aside-remove`; an unknown word is a usage error. It is passed to `place` and is not in the help text. The normal binary refuses it as an unknown option.

## 5. The output must not be the input (Lead)

- `report` and `render` refuse an output path that names the same file as `--db`: when something exists at the output path and `std::filesystem::equivalent(db, out)` is true without an error. Symbolic links, hard links and other spellings of the path are therefore caught. An error of `equivalent` (for example a missing `--db`) counts as "not the same"; the later checks report it.
- Usage error, exit 2, with or without `--force`: `output '<out>' is the world file given with --db; choose another --out`.
- Order: for an explicit `--out`, after the option checks (6) and before any file is opened, so it comes before `already exists` (exit 4). For a default output path, as soon as the path is known, before `check_output_location` (D-5).
- The database is never opened for writing nor renamed. `generate` and `hash` are unchanged.

## 6. `render` options (Lead)

### 6.1 The table

One table in `cli.cpp`. The option list of the command `render` is generated from it, so an option cannot be added without its modes (D-6).

Modes: **map** (`--layer` or `--composite`), **plan** (`--plan`), **structure** (`--site-plan` or `--hold-plan`), **sky** (`--sky`). `--db`, `--out`, `--force`, `--verbose` and `--help` apply to all. The other options, in the order in which they are checked:

| # | Option | map | plan | structure | sky | Needs, in mode map |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | `--level` | | | yes | | |
| 2 | `--no-legend` | | yes | | | |
| 3 | `--no-veil` | | yes | | | |
| 4 | `--layer` | yes | | | | |
| 5 | `--composite` | yes | | | | |
| 6 | `--palette` | yes | | | | `--layer` |
| 7 | `--faded` | yes | | | | `--markers` |
| 8 | `--matter` | yes | | | | `--markers` |
| 9 | `--no-land-marks` | yes | | | | `--markers` |
| 10 | `--no-moods` | yes | | | | `--markers` |
| 11 | `--no-creatures` | yes | | | | `--markers` |
| 12 | `--plans` | yes | | | | `--composite map` |
| 13 | `--year` | yes | | | | `--composite territory` or `--markers` |
| 14 | `--markers` | yes | | | | |
| 15 | `--scale` | yes | yes | yes | | |
| 16 | `--plan` | | selects | | | |
| 17 | `--sky` | | | | selects | |
| 18 | `--site-plan`, `--hold-plan` | | | selects | | |

### 6.2 The check

Runs once in `run_render`, after `--db` is known to be given, before dispatch and before any file is opened:

1. Mode: structure if `--site-plan` or `--hold-plan` is given; else plan if `--plan`; else sky if `--sky`; else map. Selector word: `hold-plan` if given, else `site-plan`; `plan`; `sky`.
2. Both `--site-plan` and `--hold-plan`: `render needs one of --site-plan and --hold-plan, not both`.
3. The first option of the table, in its order, that is given and does not apply to the mode:
   - mode map: `--level applies to --site-plan and --hold-plan only`; `--no-legend applies to --plan only`; `--no-veil applies to --plan only`;
   - any other mode: `--<option> does not apply to --<selector>`.
4. Mode map: not exactly one of `--layer` and `--composite`: `render needs exactly one of --layer and --composite`.
5. Mode map: the first option of the table whose need is not met: `--<option> applies to <need> only`, `<need>` as the last column writes it (for `--year`: `--year applies to --composite territory or --markers only`).

Then the values are checked in each mode as today. The exclusion lists in `run_render_plan`, `run_render_sky` and `run_render_structure` and the need checks in `run_render` are deleted. All errors are exit 2.

### 6.3 What changes for a user

| Command line | Before | Now |
| --- | --- | --- |
| `--plan N --matter` | accepted, ignored | `--matter does not apply to --plan` |
| `--sky T --matter` | accepted, ignored | `--matter does not apply to --sky` |
| `--site-plan N --matter` | accepted, ignored | `--matter does not apply to --site-plan` |
| `--hold-plan N --matter` | accepted, ignored | `--matter does not apply to --hold-plan` |
| `--plan N --level L` | `--level applies to --site-plan and --hold-plan only` | `--level does not apply to --plan` |
| `--sky T --level L` | the same | `--level does not apply to --sky` |

Every other text of a single fault is unchanged. With two or more faults on one line the one reported may differ: in particular an unmet need (step 5) is now reported before a bad value of `--composite`, `--palette` or `--scale`.

### 6.4 Help text

The two `--matter` lines of `RENDER_USAGE` become:

```
  --matter            with --markers, in the final year only: rings around the places of the great matter,
                      two cells wide of its heart and one of the others (needs the great matter record)
```

The usage lines at the top are unchanged (tests pin them).

## 7. The great matter is the present (Lead)

In `worldgen/include/worldgen/inspect/matter_index.hpp`:

```
// A matter is a state of the present: it is shown in the final year of the history only.
[[nodiscard]] constexpr bool matter_visible(std::int64_t year, std::int64_t end_year) noexcept { return year == end_year; }
```

- **Viewer**: `HistoryState::matter_hovers_shown()` returns `matters_.has_value() && loaded() && matter_visible(year_, end_year())`. Its behaviour does not change.
- **CLI**: with `--matter`, once the year is resolved and its range checked, not `matter_visible(year, end)` is a usage error, exit 2, before anything is rendered: `--matter shows the final year only; --year <Y> is not the final year <E> of world file '<path>'`. A `--year` beyond the history keeps its own message. Without `--year` the year is the final year, and `--year <E>` is accepted.
- `report --matter` has no year and is unchanged. The hook hovers (`quest_hovers_shown`) are not touched.

## 8. Rock materials (Lead)

The combining loop of `load_rock_arrays` moves to the plain C++ part (`gdext/src/terrain/texture_set.hpp` and `.cpp`, library `unmapped_terrain_core`), which `gdext-terrain-tests` links without Godot and without art:

```
struct RockMap { int width = 0; int height = 0; std::span<const std::uint8_t> bytes; };
struct RockCombined { std::vector<std::uint8_t> albedo_rough; std::array<double, 3> mean{}; };
[[nodiscard]] std::optional<RockCombined> combine_rock_maps(const RockMap& diffuse, const RockMap& rough,
                                                            const RockMap& normal, int side);
```

- `std::nullopt` when `side` < 1; or any of the three maps is not `side` wide and `side` high; or the byte counts are not exactly 4 × side² (diffuse, RGBA8), side² (rough, L8) and 4 × side² (normal, RGBA8), computed in 64 bits.
- Else `albedo_rough` is the diffuse with byte 4i + 3 replaced by `rough[i]`, and `mean` is `mean_linear` over the diffuse's RGB bytes, as today.
- `load_rock_arrays` loads the three images, returns on a null one, converts them to RGBA8, L8 and RGBA8, and calls the function with the sizes **after** conversion and `side` = 1024. `std::nullopt` takes the existing path: the existing warning, `ok` false, flat colour.

The art in use passes every check, so the drawn bytes do not change.

## 9. Amendments to earlier specs

Those files are not edited; where they differ, this section wins.

**P0-02 (`p0-02-world-db.md`)**

- Section 6, step 6: "Create `<out>.partial-<S>` exclusively, as an empty file (P6-09f 3.2, 3.3). Execute `VACUUM INTO ?` with the parameter bound to its UTF-8 path." Steps 8 and 9 read `<out>.partial-<S>` for `<out>.partial`; step 9 follows P6-09f 4.
- Section 6, "On any failure": "close everything, delete the temporary files this run created and no other, report the error."
- Sections 3, 10 and 12.2: "no `.partial`, `-journal` or `-wal` file survives" becomes "a run that ends, in success or failure, leaves none of its own temporary files; the one exception is an aside copy `<out>.replaced-<S>` (P6-09f 4.1). A run that is killed may leave `<out>.partial-*` or `<out>.replaced-*`."
- Amendment 7, last sentence, is void: a refusal because the output exists creates and deletes nothing.
- Amendments 16 and 17 name `.partial` only as the file being verified; they stand.

**P0-04 (`p0-04-worldgen-cli.md`)**

- 4.4, first bullet: "Every output file is written to `<out>.partial-<S>` in the same directory, created exclusively, and renamed to `<out>` only when complete (P6-09f 3, 4). On failure the run deletes the files it created and no other."
- 4.4, second bullet, gains: "`report` and `render` never replace the file given with `--db`, even with `--force` (P6-09f 5)."
- Section 10, third bullet: "No command that ends leaves one of its own temporary files behind, but for the aside copy of P6-09f 4.1."
- 12.1, the bullet on `.partial`: "no file whose name contains `.partial-` or `.replaced-` exists anywhere under the temporary build root." 12.2, fatal path: no output and no such file.

**P1-03 section 2, P1-04 section 3** and every later "leaves no `.partial`": read as "leaves no temporary file of the run".

**Render rules** of P0-04 (amendments 16, 23, 24), P6-05 14.2, P6-08 21, P6-08a 18, P6-08d 16 and P6-09 22: the table of 6.1 is the one list of which option applies where.

**P6-09b (`p6-09b-great-matter.md`) section 17**, paragraph on `render --markers`, gains: "The rings show the present: with `--year` other than the final year the option is a usage error (P6-09f 7). The rule is `worldgen::inspect::matter_visible`, which the viewer uses too (18)."

## 10. Invariants

1. A run deletes, renames or truncates only files it created, `<out>` under "replace", and nothing else.
2. After a failed replacement the old bytes exist, at `<out>` or at the aside path named in the error.
3. `report` and `render` leave the bytes of `--db` unchanged for every command line.
4. An option given to `render` either has its effect or is a usage error.
5. Wherever the CLI or the viewer shows the great matter on a map, the year is the final year.
6. `combine_rock_maps` reads no byte outside its three spans.
7. Every world, report, listing and default image has the bytes it had before the stage.

## 11. Determinism notes

- **The audit applies**: `worldgen/` is touched. The process id enters file names only. It reaches neither the database (paths are never stored, P0-02 5.3) nor stdout; it may appear in an error message on stderr.
- `VACUUM INTO` a file of size 0 writes what it writes for a missing file. The gate is the proof: `world-hashes.sh expect` against the unchanged pins.
- The lint has no rule against `getpid` or exclusive creation, and needs no suppression. Decimal text comes from the project's `format_u64` / `format_i64` (`std::to_string` is banned); the result of `fclose` is checked (`unchecked-write`); `wchar_t` is not named (`wchar-type`).
- On POSIX the new world file is created with mode 0644 less the umask, as SQLite created it before (L-F1).

## 12. Tests required

MSVC builds the tests with `/W4` as errors: no `std::getenv`, explicit narrowing casts, no `std::clamp` with `hi < lo`.

### 12.1 New files and entries

| Entry | File | Holds |
| --- | --- | --- |
| `worldgen-tests-output-files` | `worldgen/tests/db_output_file_test.cpp` | T1 to T8 |
| `worldgen-cli-tests-output-safety` | `tools/worldgen-cli/tests/cli_output_safety_p609f_test.cpp` | T9 to T14 |
| `worldgen-cli-tests-render-options` | `tools/worldgen-cli/tests/cli_render_options_p609f_test.cpp` | T15 to T18 |
| `gdext-terrain-tests` (existing) | `gdext/tests/rock_maps_test.cpp` | T19 |

Each of the first three has its own `SHARD` line.

### 12.2 Library

- **T1** Names: a claim's partial is `<out>.partial-<pid>-0`, exists and is empty; a second claim for the same `<out>` while the first lives gets `-1`; destroying one leaves the other's file.
- **T2** Foreign files survive byte for byte, under refuse and under replace, and the world equals a normally written one: `<out>.partial`, `<out>.partial-journal`, `<out>.partial-<pid>-0`.
- **T3** With only `<out>.partial-<pid>-0-journal` present, or only `<out>.replaced-<pid>-0`, `finalize` succeeds and the file is unchanged.
- **T4** k = 0 to 99 all taken: `output_write_failed` with the text of 3.3; no file added, removed or changed.
- **T5** Two writers at once: two threads, two `WorldWriter`s with different seeds, one `<out>`.
  - Under replace on POSIX both return Ok; `<out>` equals one of the two worlds; the directory holds nothing else.
  - On Windows at least one returns Ok, any other result is `output_rename_failed`, `<out>` is one of the two worlds, and nothing else is left but an aside copy that an error names.
  - Under refuse at least one returns Ok and any other result is `output_exists` (on Windows also `output_rename_failed`).
- **T6** Faults under replace with an old output present, on every platform:

| Faults beside `failing_renames = 1` | Result | `<out>` | Aside copy |
| --- | --- | --- | --- |
| none | Ok | new | none |
| `aside_error` | `output_rename_failed` | old, byte-identical | none |
| `retry_error` | `output_rename_failed` | old, byte-identical | none |
| `retry_error`, `restore_error` | `output_rename_failed`, message names the aside path | absent | old, byte-identical |
| `aside_remove_error` | Ok | new | old |

  In every row no partial is left.
- **T7** `failing_renames = 1` without an old output, and under refuse: `output_rename_failed`, directory empty.
- **T8** Every `FailurePoint` in both modes: the directory is as before, with a foreign `<out>.partial` in it untouched.

### 12.3 CLI

- **T9** The review's case: `report --db export.partial --out export` succeeds and the database is byte-identical. The same for `render`.
- **T10** Same file, for `report` and for each mode of `render`, with and without `--force`: exit 2, the text of 5, database byte-identical, no other file. Spellings: the same path; a path through `./` or `sub/..`; a symbolic link and a hard link to the database (each skipped with a `MESSAGE` where it cannot be created).
- **T11** `--force` onto another existing file still works; a missing `--db` with an existing `--out` is exit 3.
- **T12** Two child processes at once, `report --out <same> --force`: the outcomes of T5 in exit codes (0; 4 on Windows), and the file is the full report. Give each child its own capture directory.
- **T13** `report --test-output-faults` on the hooks binary: the rows of T6 with exit 0 or 4; the normal binary refuses the option with exit 2.
- **T14** A failing command (`--out` into a missing directory; an existing output without `--force`) leaves a foreign `<out>.partial` untouched.
- **T15** Every blank cell of the table of 6.1 in the modes plan, structure (with `--site-plan` and with `--hold-plan`) and sky, and options 1 to 3 in mode map: exit 2 with the exact text. Run with a `--db` that does not exist, which also proves that the check comes before any file is opened. `--matter` is among them in all three modes. A second selector counts only as 6.2 step 1 resolves it: `--sky` with `--plan`, and `--sky` or `--plan` with `--site-plan` or `--hold-plan`.
- **T16** Every need of 6.1 unmet: the exact text; both selectors of step 2; step 4 with none and with both.
- **T17** `--matter` on a world of `--map-size 512`: `--year 0` and `--year <E - 1>` exit 2 with the text of 7 and no output file; `--year <E>` and no `--year` exit 0 with equal pixels, which differ from those without `--matter`.
- **T18** `matter_visible`: true at E, false at 0, E - 1 and E + 1. The help text of 6.4.

### 12.4 Terrain

- **T19** `combine_rock_maps` with side 4: square maps give the expected bytes and mean; a rough map of 4 × 2 (the reported case, 8 bytes), of 2 × 4, a rough map that claims 4 × 4 with 15 or 17 bytes, a diffuse and a normal of the wrong height, a diffuse with 63 bytes, and side 0 each give `std::nullopt`. Run under `linux-clang-asan` too, as far as that tree builds the extension.

### 12.5 Existing tests that change

| File | Change |
| --- | --- |
| `db_finalize_test.cpp` | `remove_output_error` becomes `aside_error`; "both renames fail" now asserts that the old output is present and unchanged; the two stale-file cases assert survival instead of removal; `check_no_temporaries` looks for names containing `.partial-` or `.replaced-` |
| `db_writer_reader_test.cpp` | "output location": the foreign `.partial` of both subcases survives |
| `cli_test_support.hpp` | `partial_files` finds names containing `.partial-` or `.replaced-`; a test that plants or expects such a file removes it before the sandbox closes |

`check_no_temporaries` and `partial_files` must match the new names, or they pass without testing anything. Other tests that look for the exact name `<out>.partial` (`generate_output_test`, `stages_*`) are widened the same way.

### 12.6 Golden values and gate

- **No golden file, pin or identity file changes.** A difference in one is a defect of this stage.
- The gate of `CLAUDE.md` "Every stage", with `world-hashes.sh expect` on the unchanged pins. No map image or history report is due (no output changes), and no world critic.
- `gdext-headless-check` stays green (GM-V1 covers the rings at E and E - 1). `gdext-terrain-check` and its field-hash check T143 are unaffected, since no drawn byte changes; both are run.

**Work split.** Generator engineer: 3 to 7 without the viewer line. Viewer engineer: the viewer line of 7, and 8. Test writer: 12. Determinism auditor: 3, 4 and 11.

## 13. Decisions taken here

- **D-1** One implementation in the library for both writers, instead of two copies.
- **D-2** A suffix whose journal or aside name is in use counts as taken.
- **D-3** The CLI's fallback has the writer's platform rule.
- **D-4** The CLI hook is a hidden `report` option of the hooks binary, since the CLI tests run binaries and do not link `output.cpp`.
- **D-5** A default output path is checked against `--db` too.
- **D-6** The option list of `render` is generated from the mode table.
- **D-7** 100 attempts.
- **D-8** An aside copy that cannot be removed after a successful replacement does not make the command fail.

## 14. Open questions

None for Paul. D-8 (an aside copy left silently): accepted by the lead (L-F2); the writer has no warning channel, and the CLI gets the same rule so both behave alike.

## 15. Left for later

1. **3D terrain track**, when it resumes: told that `load_rock_arrays` in `terrain_preview_crags.cpp` changed and that `combine_rock_maps` is in `texture_set.*` (taken by the lead because that session is idle); and that `inspect::matter_visible` is the rule for showing a great matter in any view.
2. **Architecture notes of the review** (its section 2): the lead enters them in `docs/design/proposals.md`.
3. **P6-10**: the same-year rule for quest hooks (`quest_hovers_shown`) still lives in the viewer alone; it moves to the library if a CLI picture ever draws hooks.
4. **P6-10**: the Windows fallback (4.1 steps 3 to 5) runs in CI only through the fault hooks; no case is known in which `std::filesystem::rename` refuses there.
5. **P6-08e and P6-09c** keep their planned versions (0.64.0, 0.65.0): this stage takes none. An option either adds to `render` gets a row in the table of 6.1.

## Revision notes

- **r1** (2027-01-01): first version, from the lead's decisions on the external review.
- **r2** (2027-01-01, lead): approved. L-F1: POSIX exclusive creation uses `open(2)` with mode 0644 (3.3, 11). L-F2: D-8 accepted.
- **r3** (2027-01-01, lead): L-F13 journal removed first; L-F14 create takes the mode.
