# FA-01a vassalage follow-ups: validation (generator 0.35.0, schema 16, history report v16)

Branch `fa/01a-followups`, head dc953e1. Validator: the validation specialist (Sonnet). Only this file was written; no source, test, golden or tuning file changed. Scripts and per-seed results (not in the tree): `~/.cache/the-unmapped/out/fa-01a-val/` (`sweepv.py`, `summ2.py`, `A.jsonl`, `B.jsonl`, `v*.jsonl`, `ct-*.log`, `hashes-*.log`).

**Verdict: pass with findings.** Every preset builds and passes `ctest`, the 16 world hashes agree across five presets, every hard target holds in all 200 default worlds (and in all variant worlds), and every target of 8.1 holds except the ones the lead already ruled on (largest bloc on B, F6-1) and a replay limitation of the test reference (F1). No defect of stage logic found.

## 1. Presets

| Preset | Build | `ctest` | Longest entries (s, machine loaded: load 7 to 15) |
| --- | --- | --- | --- |
| `linux-gcc-release` | pass | 92/92; slow suite (`-release-slow`) 25/25 | `-vassalage-fa01a-property` 453, `-vassalage-carried-b` 335, `-vassalage-property-b` 324; slow: `-slow-vassalage` 1,591, `-slow-depths` 1,340, `-slow-pantheon` 1,153 |
| `linux-clang-release` | pass | 92/92 | 198, 145, 143 (same three) |
| `linux-gcc-debug` | pass | 92/92 (6,473 s) | **`-vassalage-fa01a-property` 903**, `-vassalage-property-b` 697, `-vassalage-carried-b` 636 |
| `linux-clang-debug` | pass | 92/92 | from CTestCostData (the log was overwritten, see F7): `-vassalage-fa01a-property` 374, `-vassalage-property-b` 284, `-vassalage-carried-b` 263 |
| `linux-clang-asan` | pass | 92/92 | 392, 312, 262 (same three) |

`-vassalage-fa01a-property` at 903 s on gcc-debug is the entry to watch for the Windows 3,600 s timeout (the MSVC debug entries already ran 1,700 to 2,300 s at P5); it should be split before a stage adds tests to it (F6).

## 2. Hashes

`tools/ci/world-hashes.sh local` over the five presets: **all 16 cases identical** (6 files compared per case). `expect linux-gcc-release`: 16 of 16 ok. Windows not available here.

## 3. Sweep (1024 defaults; A = seeds 0 to 99, B = 100 to 199)

| Target | A | B | Pooled | Bound | Mark |
| --- | --- | --- | --- | --- | --- |
| Wars, median | 25.5 | 26 | | 22 to 28 | pass |
| Standing settlements, median | 84 | 84.5 | | at least 81 | pass |
| Worlds with a bond at E | 53 | 54 | | 25 to 70% | pass |
| Worlds with a rebellion | 40 | 37 | | 20 to 60% | pass |
| Vassal calls joined | 54.7% | 48.8% | 51.9% (179 of 345) | at least 45% pooled | pass |
| Largest bloc, max | 567 | **640** | | 620 (soft; lead accepts up to 650) | A pass; B above 620, within 650 |
| `bloc_over_800_years`, max (hard) | 0 | 0 | | 0 | pass |
| T16 per thousand | 2.81 | 1.10 | 1.99 (15 of 7,547) | at most 2 pooled | pass, marginal (F5) |
| Betrayals of ended alliances | 19.3% | 17.9% | 18.6% (197 of 1,058) | at most 20% | pass |
| VS1 worlds with a submission | 70 | 68 | | 40 to 85% | pass |
| VS2 mean per mille | 60.9 | 66.4 | 63.7 | 50 to 200 | pass |
| VS3 threat share | 28.3% | 20.0% | 24.4% (63 of 258) | 15 to 50% pooled | pass |
| Summary lines, median (max) | 683 (820) | 694 (798) | | at most 720 | pass |
| F1-1 `abandoned_rebellion` worlds | 8% | 9% | | 2 to 20% | pass |
| F3-1 `vassal_released` worlds | 4 | 2 | 3.0% (6 of 200) | 3 to 30%; lead: 3% pooled | pass, at the bound (F4) |
| F3-2 motive 3 of all 125 | 4.6% | 9.1% | 6.9% (9 of 131) | at most 35% pooled | pass |
| F4-1 refusal motive 4 | 50.6% | 74.1% | 62.7% (104 of 166) | at most 75% pooled | pass (B alone near the bound) |
| F4-2 worlds with a 125 motive 7 | 10 | 8 | 18 of 200 | reported; at least 1 in 200 | pass |
| F6-1 forfeit-0 tributes, max in a world | 38 | **85** | | at most 40; reported, not failed (lead) | miss on B, reported |
| F6-2 longest gap bond to first tribute | 691 | 581 | | reported | reported |
| F1-0 (hard): 125 motive 6 with a 128 of the pair | 0 worlds | 0 | 0 of 200 | 0 | pass |
| F2-0 (hard): bond world whose summary holds no 121, 125, 126 or 127 | 0 | 0 | 0 of 200 | 0 | pass |
| F3-0 (hard): releases without a reason cause | 0 | 0 | 0 of 200 | 0 | pass |

Hard targets: F1-0 and F3-0 are rows of `check-world --replay` (the 22 checks, including FA-01a 6.1 to 6.6, with the whole history replayed in Python and compared table by table): `python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py check-world DB --replay` returned "22 checks, 0 failures" on all 200 worlds, so **0 worlds fail, no seeds to name**. F2-0 was measured two ways: on the summary text of each world (any `vassal_submitted`, `vassal_rebelled`, `vassal_freed` or `vassal_absorbed` line in a world with a submission, rebellion or bond at E: 0 worlds missing; and `vassal_summary_pinned` at least 1 in every world with a submission: 0 violations), and by `p3_report_reference.py compare` (C++ report against the report reference, byte for byte at both levels) on seeds 0 to 7: equal on all 8 (the reference's `summary_violations` runs only inside its `check`, on fixtures and fixed inputs, not on arbitrary worlds).

## 4. Variants (20 worlds each; 2048: 10)

| Variant | Generated, both reports | `check-world` | `bloc_over_800_years` max | bloc max | wars med | summary med (max) | F2-0 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `--map-size 512` | 20/20 | 20/20 pass with `--replay` | 0 | 726 | 14.5 | 572.5 (643) | 0 |
| `--map-size 2048` (seeds 0 to 9) | 10/10 | 10/10 pass, **no replay** (too slow) | 0 | 299 | 87 | 1022 (1355) | 0 |
| `--event-intensity turbulent` | 20/20 | 20/20 pass with `--replay` | 0 | 539 | 36.5 | 740.5 (970) | 0 |
| `--monster-pressure high` | 20/20 | **0/20 with `--replay`** (F1); 20/20 without | 0 | 497 | 20.5 | 648 (819) | 0 |

Non-default sizes are not held to the 1024 bounds; for the record: bloc 726 at 512 (few alliances, lumpy shares) is below the hard 800; turbulent summary median 740 and 2048's 1,022 are above 720 as at earlier stages.

## 5. Timing

`generate --seed 42` at 1024, `linux-gcc-release`, quiet machine (load 2.5), two runs: wall 9.5 s, user 25.6 s, sys 0.15 s (both). Against about 10 s and 26 s: unchanged.

## 6. Findings

**F1 (test infrastructure) `check-world --replay` ignores the world's `--monster-pressure`.** Seed 0, `--monster-pressure high` (all 20 seeds fail): `worldgen-cli generate --seed 0 --monster-pressure high --data game/data --out S0.db --force && python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py check-world S0.db --replay` gives 20 FAIL lines (`replay table event: row 11: file (12, 700, 700, 44, ...), replay (12, 1200, 1200, 44, ...)`, then every later table). The replay builds its parameters from span, races, detail and map size only (`fa_01_vassalage_reference.py` lines 2542 to 2544); kind 44 (a monster event) is the first row that differs, which matches the setting being dropped. Without `--replay` the same worlds pass 20/20 (`check-world` rows). Turbulent passes with replay, so only this setting is affected as far as tested; the other settings (`--divine-activity`, `--civs-per-race`) were not replayed. Not a generator defect. Engineer: the test writer's reference.

**F2 (reported, lead-ruled) largest bloc on B is 640.** Soft bound 620, accepted up to 650 for this stage; 567 on A. The calibration found the same 640 with the old values. `bloc_over_800_years` is 0 in every world.

**F3 (reported, lead-ruled) F6-1 on B is 85** against 40 (A: 38). Tribute fields are outside this stage's four tuned values.

**F4 (close to a bound) F3-1 is exactly 3.0% pooled** (4 and 2 worlds); any change that costs one world misses it. Seeds with a release: see `A.jsonl`/`B.jsonl` field `vassals_released`.

**F5 (close to a bound) T16 pooled 1.99 per thousand** (bound 2; A alone 2.81, B 1.10; 15 repeated battles in 7,547). Also F4-1 on B 74.1% (bound 75%, pooled 62.7%).

**F6 (test time) `-vassalage-fa01a-property` takes 903 s on `linux-gcc-debug`** (under load; 374 s on clang-debug) and `-slow-vassalage` 1,591 s on `linux-gcc-release` (slow suite). Split before the next stage adds tests to them (Windows timeout 3,600 s).

**F7 (note) clang-debug per-entry times.** A second, redundant `ctest --preset linux-clang-debug` of my own script started after the first finished (92/92 passed) and overwrote `ct-linux-clang-debug.log`; I killed it by PID. The times above for that preset come from `CTestCostData.txt` (a three-run average), and the 92/92 result from the script's summary line.

**F8 (note) coverage.** Windows/MSVC not run (CI). 2048 `check-world` ran without `--replay`. `p3_report_reference.py compare` ran on 8 worlds, not all 200. The viewer's `gdext-headless-check` was not run (no extension build in this task).
