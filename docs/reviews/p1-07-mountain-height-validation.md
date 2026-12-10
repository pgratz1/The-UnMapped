# P1-07 Mountain height: validation

Branch `p1/07-mountain-height`, generator 0.40.0, schema 20, world report v3. Validation specialist, 2026-12-08.
Logs, per-seed results and scripts: `~/.cache/the-unmapped/out/p1-07-val/` (`build.sh`, `gen.sh`, `step3.sh`, `seed.sh`,
`acc/w<seed>/`, `old/`). Reference binary: 0.39.0 (`build/fa-04/linux-gcc-release`), same `--data`.

## Build, tests, hashes (Linux, five presets)

| Preset | Build | `ctest` | `world-hashes.sh expect` |
| --- | --- | --- | --- |
| linux-gcc-release | ok | 117 of 117 | ok |
| linux-clang-release | ok | 117 of 117 | ok |
| linux-gcc-debug | ok | 117 of 117 | ok |
| linux-clang-debug | ok | 117 of 117 | ok |
| linux-clang-asan | ok (rebuilt) | 117 of 117 | ok |

- `world-hashes.sh compare` across the five presets: all 19 cases identical (detail, report, both history reports, territory).
- Slow suite (`ctest --preset linux-gcc-release-slow`): 34 of 34. Determinism lint: self-test and scan, 0 findings.
- Windows and MSVC not available here: the cross-compiler gate for MSVC is CI's `compare-hashes`.

## Recorded (this commit)

`p0-worlds.txt` (8 lines), `p1-worlds.txt` (4), `p3-worlds.txt` (7): the `file` SHA-256 of `hash --detail` of each case,
`linux-gcc-release`, equal on all five presets. No-data hashes in `db_determinism_test.cpp` (five empty cases) and
`stages_pipeline_test.cpp` (`empty-seed-0`, test pattern at 1/2/5 threads). Every other golden file is untouched.
Why they changed: only `meta` (generator version 0.40.0, schema 20) differs, see acceptance below.

## Acceptance (spec section 11, tolerance 0), seeds 0 to 99 at 1024, default settings

| Check | Result |
| --- | --- |
| `hash --detail` without `file` and `table meta` lines | identical in 100 of 100 worlds |
| `report --history` summary and full, minus `generator_version` | identical in 100 of 100 |
| territory PNG hashes at years 0, 3000, 6000 | identical in 100 of 100 |
| `report` outside header, `[meta]` and the 7 changed key families | identical in 100 of 100 |
| Section 7 rule on seeds 0 to 9: counts and shares (`land_above_m`, `slope_over`) equal; `elevation_m`, `max_step_m`, `step_p999_m`, `pass_col_m` exactly 0.4 times; `slope_p50_above_200m` 0.4 times (ratio 0.400) | pass |
| `elevation_m` p100 = 0.4 times the 0.39.0 value | exact in 100 of 100 |
| 19 world-hashes cases (gcc-release) against 0.39.0, same filters | 82 files, 0 differences |

Peak range, `elevation_m` p100 over 100 worlds: 566.32 m to 1033.60 m (0.39.0: 1415.8 to 2584.0).
The generated worlds were deleted.

## Processor time, seed 0 at 1024 (user+sys, `linux-gcc-release`, 3 runs)

| Binary | Runs (s) | Mean |
| --- | --- | --- |
| 0.39.0 | 26.03, 26.01, 26.04 | 26.03 |
| 0.40.0 | 26.32, 26.34, 26.37 | 26.34 (+1.2%) |

## Findings

1. Peak below the spec's expected band. Spec 11 expects p100 within 612 to 1034 m at 1024; two of 100 worlds are
   below: seed 0 at 611.84 m (0.4 times 1529.6) and seed 77 at 566.32 m. The upper end, 1033.60 m, is inside. This
   follows exactly from 0.4 times the unchanged 0.39.0 peaks (the 0.39.0 low of 1415.8 m is below the old 1530 m
   lower bound that 612 implies), so it is not a defect of the stage; the spec's "expected" lower bound is a
   statement about the old distribution and should be restated (lead's decision). Section 7's p100 band of 480 to
   1120 m holds.
2. No defect found. No generated hash was changed other than the three world-hash files and the five no-data literals
   listed above.
3. MSVC is not covered locally (see above).
