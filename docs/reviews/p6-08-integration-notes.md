# P6-08 settlement plans: integration notes

Generator 0.54.0, schema 30, world report format v13. Branch `p6/08-settlement-plans`. Integration by the validation specialist (Sonnet 5.5). Work files are in `~/.cache/the-unmapped/out/p6-08/integration/`.

## 1. Merges

`p6/07a-rock-layer`, then `p6/08-impl` (556b730d), then `p6/08-tests` (4fcd7035): all three merged clean (1f7c555f, 37663e17, 634bd4f9).

## 2. Rules applied (spec r3b)

Both in C++ (`worldgen/src/derive/plans_frame.cpp`, `plans_parts.cpp`, `worldgen/src/inspect/plans_draw.cpp`) and in the Python reference:

- L-P16 spike guard (7.3): the trimmed rays are dropped for the whole plan when `5 * across_t < 3 * across_w`. Reference vectors: three added `spike` lines (a sliver, a guard case, an `ok()` check). The test port in `p6_08_checks.hpp` has the same guard.
- L-P19 field-gate shore test (8.1): a field gate's ray needs dry land 16 m beyond the build ring (`Builder::shore_clear`). Hand grid 25 `field_gate_shore` (worked in its comment) in `worldgen/tests/data/plans/grids.txt`. Invariant 9 of the reference and the test port carry the same test.
- L-P18 roads are drawn across the whole box (C++ drawing only, `plans_draw.cpp`; the reference `draw` follows).
- Grid 13 `elf_ring` re-worked for ring 525.

## 3. Bindings and disagreements, and how each was settled

The spec decides; where it was silent I took the test notes' reading (R-n).

| Item | Settled as |
| --- | --- |
| `UNMAPPED_P608A_API` | switched on in `p6_08_api.hpp` and `cli_plans_test.cpp`; GUESS names bound in `p6_08_api_impl.hpp` (`plans_fields`, `plan_kit_fields`, `PlanVec` offsets and bearings). |
| Lane segment scan (9.4) | one pass in sample order, the first sample that meets a laid street ends the lane (joined), otherwise for a warren the first sample inside the core ends it blind. Test notes R-28 against impl note 20; the spec is ambiguous. Taken: R-28. Effect: goblin lanes the engine kept and the reference dropped now agree (check-world 0 differences). |
| Duplicate wall vertices | R-6: equal consecutive points are kept; `split_runs` counted vertices per sample. |
| n = 0 blob | decodes to an empty list (the reference golden `unblob 00 -`); the plan reader checks reject empty parts. |
| Data check `plan_kits_races` | runs in `check_history_data`, not in `load_content`; the adapter `data_messages` now runs both and strips the `check 'x' failed for 'k':` wrapper to compare the spec's message. |
| PL6 | an unreadable kit row reports `site_plan: kit <race> differs` (spec 14, PL6) instead of "cannot be read". |
| `r_k` in the test port | recovered from even x only (`r_k` is always even); an odd x could match first and give a false "invariant 4 not built". |
| Port `open_water` bound | `X > 16 n` (the reference's `in_map` includes M); needed so the shore test agrees at the map edge. |
| Spec section 26 text | still reads `turn_mm` 300 (street keys 400/450/450, P1 32,0). With the calibrated `turn_mm` 85 the example gives `400 235 235 P1 33,3`; the unit test and the golden carry that. Spec not edited (lead to refresh). |

## 4. Calibration (reference census on 0.53.0 inputs, seeds 0 to 37, 38 worlds)

Four of the six allowed sweeps. The machine was too loaded for 100 worlds per sweep.

| Sweep | `turn_mm` | elf `ring` | dwarf `square` | Weaving main streets of 4+ steps that turn |
| --- | --- | --- | --- | --- |
| 1 | 150 | 525 | 500 | 36.6% |
| 2 | 60 | 525 | 500 | 68.3% |
| 3 | 100 | 525 | 500 | 50.9% |
| 4 | 85 | 525 | 500 | 56.5% (chosen) |

85 is the largest tested value that meets 55% (90 is probably about 54.6%, untested). Elf ring 525 gives 4.73 kept lanes per standing town and city on kit 1 (bound 4). Dwarf square 500: the gate court shows a small street in the pictures (marginal gain). Shipped data and the test data roots were synced; the fixtures `small`, `crowd`, `nowall`, `ferry`, `r2` were regenerated with the reference.

## 5. Census on seeds 0 to 199 (reference `census`, 0.53.0 inputs; A = 0..99, B = 100..199)

| Target | A | B |
| --- | --- | --- |
| PN1 invariant failures | 0 | 0 |
| PN3 empty plans | 0 | 0 |
| PN4 median across: towns / cities | 142 / 280 m | 144 / 280 m |
| PN4 reach 60% of 2R (bound 90%) | 92.5% | 92.9% |
| PN5 seats placed | 99.81% | 99.91% |
| PN5 landmarks unplaced | 0.36% | 0.20% |
| PN9 worlds failing | 0 | 0 |
| PN9 poorest world (minimum gates in the largest plan) | seed 8: 3 | seed 111: 3 |
| PN10 rays cut median (per mille) | 153.5 | 156.0 |
| PN10 weaving main streets that turn | 56.0% | 54.7% |
| PN11 three tables, median / max bytes | 90,112 / 135,168 | 90,112 / 131,072 |
| PN13 elf lanes kept per standing town and city | 4.86 | 4.47 |
| PN13 plans emptied by spikes | 0 | 0 |

The pooled turn rate is 55.4%; half B alone is 54.7%, just under the 55% line (reported, not tuned further). `floor_applied` in 0 worlds. PN6, PN7, PN8 and PN13 field-gate counts are in `census-A.txt` and `census-B.txt`.

## 6. Goldens touched

- `p6-08-plans.txt` re-recorded from the reference (`golden --inputs`), `golden --check` says same. `p6-08-identity.txt` recorded from the 0.53.0 cli on the merged rock inputs: no diff.
- Older goldens by L-M1 (only version, schema, report header, `table meta` and the three new tables moved; no other line changed): `p3-01-data.txt` (content hashes), `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-04-markers.txt`, `p4-05-browser.txt`, `p6-02-roads.txt`, `p6-04a-prizes.txt`, `p6-06a-ferries.txt`, `p6-07-hooks.txt`, `p6-07a-rock.txt`, `p6-07b-floor.txt`. The references got a `STAMP_054` (and `kinds_054` in `p3_data_reference.py`).
- Could not be run end to end: `p6-07b-floor.txt` (its replay differs on a clean HEAD export too, and the 07a integration did not rerun it; constants only), `p6-02`, `p6-04a`, `p6-06a` and `p6-07-hooks` had their constant lines edited and were then checked with `golden --check` on 0.54.0 inputs (same). `p4-04-markers.txt`: header, meta and table lines; the markers C++ test output was not confirmed by the agent.
- Validation-only: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the pinned empty-world hashes in `db_determinism_test.cpp` and `stages_pipeline_test.cpp`, recorded after `world-hashes.sh local linux-gcc-release linux-clang-release` reported all 23 cases identical (6 files each). `expect` on `linux-gcc-release` is ok for all 23.

## 6a. Defect found by `check-world` at 1024 and fixed

Seed 4 at 1024, plan 47 (human town, walled): the stored wall part `plan_part (47, 4)` had 15 points, the reference 16 (three equal points at C against two). Cause: `split_runs` in `plans_frame.cpp` counted vertices that sit at the closing sample's position (zero-length segments at the end of a closed ring) at that index, which is never visited; the reference counts positions modulo the ring (R-6). Fixed: closed rings count `vertex_index % len` and skip the closing point. Reproduce before the fix: `worldgen-cli generate --seed 4 --map-size 1024 --data game/data` then `p6_08_plans_reference.py check-world <db> --tuning shipped`. After the fix: 0 failures on seeds 0 to 9 at 1024 (seed 4 re-checked) and 0 to 4 at 512; all 23 `world-hashes.sh expect` cases unchanged (no golden moved).

## 6b. Run results

- Full default suite, `linux-gcc-release`: 192 of 192 passed (2,321 s, under load). After the 6a fix only the six plans entries were rerun (all pass), and `world-hashes.sh expect` (23 ok).
- `worldgen-tests-slow-plans`: timed out at 3,600 s under load (load average about 20 on 6 cores, a second validation run beside it); not a failure of a check. It needs a quiet machine.
- Lint: self-test passed, scan 0 findings.
- Cross-compiler: `linux-gcc-release` and `linux-clang-release` identical on all 23 cases (6 files each).
- Time: `generate` seed 0 to 9 at 1024, 26.3 to 27.2 s of processor time, 10 to 11 s wall. `PlanIndex::load` was not timed (PN12 not measured).

## 7. Not done

- Calibration used 38 worlds, not 100.
- The census ran on 0.53.0 inputs with the reference (the C++ census is not a command); a C++ `PlanIndex::load` timing (PN12) and the 1024 `check-world` run are recorded in the hand-over report, not here, if they ran.
- No new hash case was added (the brief did not ask for one).
- CI, `linux-gcc-debug`, `linux-clang-debug`, `linux-clang-asan`, the other slow suites: the gate for this stage, not run here.
- The 3 golden `world-hashes` for `windows-msvc-release` come from CI.
