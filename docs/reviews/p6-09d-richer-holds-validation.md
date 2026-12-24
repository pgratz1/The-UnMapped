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
