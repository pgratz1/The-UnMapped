# P6-09d richer holds: validation

Generator 0.60.0, schema 35 unchanged, world report v19, branch `p6/09d-richer-holds`, 2026-12-24. The per-stage merge
gate and the world-file hash records. The run started at 8761fed0; the world critic's review (e1764610, one file under
`docs/reviews/`, no source, data or test) was committed to the branch two minutes into it, so every build and test below
is of the code at both commits. Logs and scripts: `~/.cache/the-unmapped/out/p6-09d/validation/` (`driver1.sh`,
`patch_pins.py`, `summary1.txt`, `logs/`). One job at a time, builds `-j 4`, `ctest -j 3`.

**Result: the local gate passes on all five Linux presets. No failure of any kind, no engine defect found.** The census
is the calibration's (`docs/reviews/p6-09d-calibration.md`: RH1 to RH11 on 200 default worlds, two reported misses, RH3's
three-room share at 97.6% against 98% and RH5's `hold_unroomed` 0 in 85% of worlds against 90%); it was not repeated.

## 1. Gate

| Preset | What ran | Result | Time |
| --- | --- | --- | --- |
| `linux-gcc-release` | build, 0 warnings; full default suite (`-j 3`) | 226 of 226 pass | build 74 s (existing tree), tests 3,417 s |
| `linux-gcc-release` | slow entries `structures\|holds\|sky` | 3 of 3 pass (`-slow-structures` 169 s, `-slow-sky` 167 s, `-slow-structures-p609d` 84 s) | 169 s |
| `linux-clang-asan` | build, 0 warnings; full default suite | 226 of 226 pass | build 2,399 s, tests 7,831 s |
| `linux-clang-release` | build, 0 warnings; `structures\|p609\|holds\|golden\|partition` | 36 of 36 pass | build 69 s (existing tree), tests 464 s |
| `linux-gcc-debug` | build, 0 warnings; the same 36 entries | 36 of 36 pass | build 1,750 s, tests 637 s |
| `linux-clang-debug` | build, 0 warnings; the same 36 entries | 36 of 36 pass | build 1,666 s, tests 518 s |

The full suites ran after the records of section 2, so they hold no stale-pin failure; no other pin of the `-other`
entries failed. No sanitizer report, no runtime error and no libstdc++ assertion in the sanitizer or debug logs. The
longest entries: `worldgen-tests-floor-property` 267 s (`linux-gcc-release`) and 599 s (`linux-clang-asan`),
`-spellbooks-property-b` 185 s and 417 s.

Determinism lint: self-test passes; 355 C++ files and 18 CMake files scanned, 0 findings.

## 2. World-file hashes

- `world-hashes.sh local` over the five Linux presets (1,251 s): all 23 cases identical across the five (detail lines,
  world report, both history reports, territory and marker hashes). Only then were the hashes recorded.
- Recorded from the `linux-gcc-release` results, the SHA-256 of each world file: `worldgen/tests/golden/p0-worlds.txt`
  (8 cases, all changed), `p1-worlds.txt` (4, all changed), `p3-worlds.txt` (11, all changed).
- Recorded as observed from the built `linux-gcc-release` library (worlds with the content hash of no data): the five
  `GOLDEN_CASES` of `worldgen/tests/db_determinism_test.cpp` and the two pins of
  `worldgen/tests/stages_pipeline_test.cpp` (the empty world of seed 0, `f7b67b58...`, and the test pattern,
  `258f25fc...`). The other four presets reproduce them: the full `linux-clang-asan` suite passes, and the
  `partition|golden` selection does not hold these two files on the remaining three presets, so there the evidence is
  the 23 identical cases (the `empty-*` and `pattern-*` cases take the same writer path).
- Why the bytes moved legitimately: generator 0.60.0 in `meta` for every world (an empty world is still 401,408
  bytes), and for worlds with structures the richer hold rooms of the structure tables and the stage's `meta` keys.
- After the records all five presets were rebuilt (0 warnings) and `world-hashes.sh expect` gave 23 of 23 ok on each.
- No stage golden vector was touched, and none was re-recorded from the engine.

## 3. Not run

- CI scope `stage` on this commit (lint in CI, `windows-msvc-release` and the three-preset hash comparison,
  `gdext-linux`): nothing was pushed. MSVC is proven only by CI.
- The viewer checks and anything with Godot.
- The slow suites other than `-slow-structures`, `-slow-structures-p609d` and `-slow-sky`.
- The full default suite on `linux-clang-release` and the two debug presets (the gate asks for the stage entries there).
- The 2048 set, a seed sweep or census of its own (see the calibration), pictures (the world critic's review holds them).

## 4. Defects

None filed.

## r4 validation

Round 4 (spec r4, L-46 to L-50; generator 0.60.0, schema 35, world report v19, all unchanged), 2026-12-24. The run
started at 3c5391fd; two commits of the lead's (8dcc05c2 and 22018834: spec, changelog, `CLAUDE.md`, proposals and the
integration notes; no source, data or test) landed on the branch during it, so every build and test below is of the
code at all three. Logs and scripts: `~/.cache/the-unmapped/out/p6-09d/r4-val/` (`driver.sh`, `patch_pins.py`,
`sample.py`, `summary.txt`, `logs/`). One job at a time, builds `-j 4`, `ctest -j 3`.

**Result: the local gate passes on all five Linux presets. No failure of any kind, no engine defect found, no fix
round, no test-side edit.** The census is the r4 calibration's and was not repeated.

### Gate

| Preset | What ran | Result | Time |
| --- | --- | --- | --- |
| `linux-gcc-release` | build, 0 warnings; full default suite (`-j 3`) | 227 of 227 pass | build current, tests 3,508 s |
| `linux-gcc-release` | slow entries `structures\|sky` | 3 of 3 pass (`-slow-structures-p609d` 329 s, `-slow-structures` 170 s, `-slow-sky` 168 s) | 329 s |
| `linux-clang-asan` | build, 0 warnings; full default suite | 227 of 227 pass | build 193 s, tests 8,093 s |
| `linux-clang-release` | build, 0 warnings; `structures\|p609\|holds\|golden\|partition` | 37 of 37 pass | build 124 s, tests 587 s |
| `linux-gcc-debug` | build, 0 warnings; the same 37 entries | 37 of 37 pass | build 191 s, tests 765 s |
| `linux-clang-debug` | build, 0 warnings; the same 37 entries | 37 of 37 pass | build 152 s, tests 627 s |

The full suites ran after the records below, so `worldgen-cli-tests-other` (the one failure of the integration pass,
on world-file pins) passes. No sanitizer report, no runtime error and no libstdc++ assertion in the sanitizer or debug
logs. The longest entries: `worldgen-tests-floor-property` 267 s (`linux-gcc-release`) and 602 s (`linux-clang-asan`);
`-structures-p609d-property-b` 195 s, 443 s under the sanitizer and 253 s on `linux-gcc-debug`. The slow entry
`-slow-structures-p609d` rose from 84 s at round 2 to 329 s.

Determinism lint: self-test passes; 355 C++ files and 18 CMake files scanned, 0 findings.

### World-file hashes

- `world-hashes.sh local` over the five Linux presets (1,248 s): all 23 cases identical across the five. Only then
  were the hashes recorded.
- Recorded from the `linux-gcc-release` results: `worldgen/tests/golden/p0-worlds.txt` (8 cases, all changed),
  `p1-worlds.txt` (4, all changed), `p3-worlds.txt` (11, all changed).
- Why the bytes moved legitimately since round 2: the shipped tuning gained the r4 fields (`hold_join_chain`,
  `hold_den_deep_min`, `hold_row_deep_max` 7), so the content hash of `game/data` in every world's `meta` is now
  `fc624a32...` (the empty worlds too), and worlds with structures carry the r4 hold rooms, links and `meta` keys.
- Not changed: the five `GOLDEN_CASES` of `db_determinism_test.cpp` and the two pins of `stages_pipeline_test.cpp`.
  Those worlds carry no data hash and the generator version did not move; both cases pass as recorded at round 2.
  `cli_golden_test.cpp` and `cli_p1_generate_test.cpp` read `p0-worlds.txt` and need no pin of their own.
- After the records `world-hashes.sh expect` gave 23 of 23 ok on each of the five presets.
- No stage golden vector was touched, and none was re-recorded from the engine.

### Sample world and pictures

- The sample is the seed phrase "The Unmapped" at 1024 (as `docs/sample-world.md` says; the brief's "seed 42" is not
  what the two files show). New file hash `d4eaba52...`, content hash `fc624a32...`. `docs/sample-world.md`: the whole
  report block replaced (1,184 to 1,207 lines; the differences are `content_hash`, the `meta` and structure row counts
  and the `[structures]` block, 2,051 rooms against 1,815) and the hash; `README.md`: the two hashes only. The
  history report is unchanged: 714 summary lines, 1,110 events, 246 shown, and every line of both excerpts is still in
  the new summary in order. Outputs: `r4-val/sample/` (`report.txt`, `hash.txt`, `history.summary.txt`, `report.diff`).
- Hold plans for the lead, from worlds regenerated at this head: `r4-val/pictures/s111-hold-80.png`,
  `s96-hold-43.png`, `s96-hold-43-L-2.png` (default scale, as the r3 critic's script).

### Not run

- CI scope `stage` (nothing was pushed; MSVC is proven only by CI), the viewer checks and anything with Godot.
- The slow suites other than the three above; the full default suite on `linux-clang-release` and the two debug presets.
- The 2048 set and a seed sweep of its own (see the calibration); `check-world` on the 200 calibration worlds, which
  the integration notes left to validation, was not in this round's brief and is still open.

### Defects

None filed.
