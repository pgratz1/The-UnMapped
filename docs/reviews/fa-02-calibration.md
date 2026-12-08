# FA-02 calibration (data only)

Generator 0.36.0, `linux-gcc-release`, head e4aceca. Data changed: `game/data/history/pantheon.toml` and its two mirrors `worldgen/tests/data/geo/history/pantheon.toml` and `geo-small/...` (identical to the shipped file). Not changed: `artifacts.toml` (occasion row 15 stays 500), the fixtures `faiths-small`, `faiths-forced`, `zero`, any C++, test or golden. Goldens and tests will fail on the new data (part 2).

Method: default 1024 worlds, `generate --data <copy>` then `report --history --level full` and `--level summary`, plus SQL on the world file (relations `cult_in`, `faith_of`, `hidden_in`, tables `faction` and `site`). Replay on cached geography is not supported by the CLI, so every sweep generates whole worlds (about 9.3 s wall, 25.8 s processor time per world). A = seeds 0 to 99, B = 100 to 199. Scripts and per-seed results (not in the tree): `~/.cache/the-unmapped/out/fa-02-cal/` (`sweep.py`, `summ.py`, `*.jsonl`). Definitions: CU2 = a faction with `cult_in` in two realms at overlapping years; CU5 = a faction with status 2 at E; FX2 second item = a world with an open `hidden_in` at E; T16 counted from the chronicle as in FA-01a; CI1 = `corruptions_aftermath` over events 117 and 118; M4b = an open lair (site kind 1) with a settlement. The `generate`-equality check of 14.3 was not run (no replay); every sweep is a plain `generate`.

## Values

| Field | Interim | Final |
| --- | --- | --- |
| `uncover_permille` | 3 | **1** (the validator's minimum above 0) |
| `uncover_min_years` | 50 | **500** |
| `convert_permille` | 8 | **12** |
| `overlord_faith_permille` | 2000 | **4000** (the cap) |
| `cult_spread_permille` 20, `spread_step_max` 2, `hidden_permille` 500, `convert_regard`, `convert_margin`, `adopt_permille` 15, occasion row 15 chance 500 | | unchanged (their targets held at the baseline) |

## Baseline (interim values)

Only FX3 was out of its band (27 and 41 worlds, 34% pooled against 2 to 20%), and FX5's `faiths_changed_overlord` was 0 in 200 worlds (needs at least 1). Steps 1, 2 (CU4, CU2, FU5, FX1) and 4 (CU3) were already in band, FX2 and FX4 as well, so no value of those steps was touched.

## Sweeps (seeds 0 to 49 unless noted; 5 of 8 used, counting the two full-sample ones)

| Sweep | Values | Result |
| --- | --- | --- |
| s1 | `uncover_permille` 1 | FX3 10 worlds of 50 (base 14 on the same 50); FX4 1 |
| s1b | `uncover_permille` 2 | FX3 14 (no change; noise at this size) |
| s2 | `uncover_permille` 1, `uncover_min_years` 200 | FX3 9 (18%), open hidden at E 14 |
| s3 | permille 1, min years 400 | FX3 6 (12%), open hidden at E 17 |
| s4 | permille 1, min years 200, `convert_permille` 12, `overlord_faith_permille` 4000 | FX3 8, FX1 12, `faiths_changed_overlord` in 1 world (FX5 met); wars median 27 (in band) |
| s5 full | permille 1, min years 300, convert 12, overlord 4000 | A 15, B 27: FX3 21% pooled (**miss by 1 point**); bloc max 660 on B |
| s6 full | permille 1, **min years 500**, convert 12, overlord 4000 | **final**: FX3 14 and 24 (19% pooled), bloc max 594 and 613 |

## Trace check (14.4, seeds 0 to 49, FA-02 features switched off by data: `spread_step_max` 1, `vassal_faith` 0, `convert_permille`, `hidden_permille`, `uncover_permille` 0; done on 0.36.0, since no 0.35.0 binary was built)

| `cult_spread_permille` | Worlds with a `cult_suppressed` | Spreads per following median, max |
| --- | --- | --- |
| 6 | 18 of 50 (36%) | 4, 12 |
| 20 | 29 of 50 (58%) | 6, 18 |

Confirmed: the spread chance explains the fall in suppressions (0.33.0 measured 34 and 46 of 100 at 6; 0.36.0 final 56 and 68 at 20 with the new rules).

## Final measurement (interim values -> final values)

| Target | Bound | A interim -> final | B interim -> final | Result |
| --- | --- | --- | --- | --- |
| Wars median | 22 to 28 | 25 -> 25 | 25 -> 25.5 | pass |
| Standing settlements median | at least 81 | 85 -> 84 | 86 -> 85.5 | pass |
| T16 per thousand | at most 2 pooled | 1.23 -> 2.27 | 0.56 -> 1.43 | pooled 0.91 -> 1.88, pass (A alone 2.27) |
| M4 living monster at E | at least 85 each | 93 -> 94 | 100 -> 100 | pass |
| M4b lair on former settlement | avg at least 65, neither below 60 | 76 -> 80 | 83 -> 84 | pass |
| Betrayals of ended alliances | at most 20% pooled | 20.0 -> 21.6 | 19.5 -> 19.5 | pooled 19.8 -> 20.5, **marginal miss (0.5 point)** |
| Largest bloc | at most 620; over 800 years 0 | 606 -> 594 | 613 -> 613 | pass, `bloc_over_800_years` 0 |
| CI1 corruptions cited | at least 60% pooled | 76.7 -> 82.1 | 75.6 -> 76.3 | pass (78.9 pooled) |
| AR8 most figures | at most 320 | 266 -> 264 | 285 -> 278 | pass |
| PN1 divine acts | median 8 to 25, max at most 60 | 14, 30 -> 14, 28 | 14, 29 -> 14, 27 | pass |
| Summary lines median | at most 740 | 689.5 -> 689.5 | 691 -> 690.5 | pass |
| Timing, seed 0, 1024 | at most +3 s over 0.35.0 | 9.3 s wall, 25.8 s processor | | no 0.35.0 binary at hand; unchanged against the 26 s of FA-01a, pass by that figure |
| CU1 founded median / at least one | 3 / 85 each | 3 / 96 | 3 / 98 | pass |
| CU2 | at least 50% pooled | 95 | 97 | pass |
| CU3 faith at some year | at least 95 each | 96 -> 96 | 97 -> 96 | pass |
| CU4 suppressions | 55 to 75 each | 57 -> 56 | 65 -> 68 | pass |
| CU5 hidden at a sanctum at E | 10 to 50 each | 14 -> 16 | 21 -> 23 | pass |
| CU6 prophets of founders | at most 70% pooled | 66.3 -> 68.5 | 64.2 -> 61.4 | pass (64.9 pooled) |
| FU5 followings with 6+ suppressions | at most 2 per sample | 2 -> 1 | 1 -> 1 | pass |
| FU5 spreads per following | median at most 6, max at most 20 | 6, 18 -> 6, 18 | 6, 19 -> 6, 18 | pass |
| FX1 worlds with a 130 | 5% to 40% each | 17 -> 19 | 22 -> 22 | pass |
| FX2 worlds with a 129 | 25% to 70% each | 38 -> 38 | 54 -> 54 | pass |
| FX2 open `hidden_in` at E | at least 20% pooled | 22 -> 31 | 34 -> 48 | pass (39.5% pooled) |
| FX3 worlds with a 131 | 2% to 20% pooled | 27 -> 14 | 41 -> 24 | 34% -> 19%, pass |
| FX4 ruler corrupted through a faith | at least 4 of 200 | 2 -> 1 | 5 -> 6 | 7 -> 7 of 200, pass |
| FX5 vassal-link spreads / overlord adoptions / overlord changes (worlds) | each above 0 in 1 of 200 | 37, 38, 0 -> 39, 43, 0 | 40, 40, 0 -> 43, 41, 3 | 77, 78, 0 -> 82, 84, 3, pass (was a miss) |

Census 14.2 (worlds of 200; A+B final, interim in brackets): `faith_changed` 41 = 20.5% (39; band 5 to 40, pass); `faith_to_overlord` 85 = 42.5% (78 = 39%; band 2 to 30, **above its band, as at the interim values**; it counts `faiths_adopted_overlord` worlds, which the overlord lean at 2000 already put at 39%; not tuned because `vassal_faith` and `overlord_faith_permille` were not named by 14.3 for it, and lowering the overlord lean undoes FX5's change count); `hidden_in_homeland` 31 = 15.5% (26; pass); `cult_uncovered` 19% (34%; pass); `faith_corruption` (ruler corrupted through a faith) 3.5% (3.5%; pass); `hidden_at_end` 39.5% (28%; band 20 to 60, pass); `exile_refuge_at_end` not measured separately (bounded by FX3's 19%).

Not measured here: VS1, VS4, VS6 (FA-01 17.1 bands) and PN3, PN5, PN6 (no stats key reads them); the evil gods' share of worlds (9 item 8). The statistics keys cover wars, bloc, betrayals, standing settlements, which did not move against FA-01a's figures.

## Misses and notes for the lead

1. Betrayals 20.5% pooled against 20% (interim values 19.8%). The half sample showed the same drift with every uncovering variant, so it follows from fewer uncoverings (fewer wrathful acts) and not from the conversion values; the sweeps with uncover 3 had 19.8%. The lead may restate the bound (FA-01a did so to 20% from 18%).
2. `faith_to_overlord` census item 42.5% against a band of 2 to 30%: above its band at the interim values too. Left for the lead to restate or to be tuned by `overlord_faith_permille` (4000 is the cap; lowering it to 1000 would bring the item down but returns FX5's `faiths_changed_overlord` to 0).
3. `faiths_changed_overlord` is reached in only 3 of 200 worlds, and 0 of 100 on A.
4. The `generate`-equality check of replayed history is not available (no replay in the CLI); the sweeps are plain `generate` runs.
