# FA-03a calibration (spec fa-03a-guild-followups 8.2; data only; generator 0.38.0)

Scripts and raw rows: `~/.cache/the-unmapped/out/fa-03a-cal/` (`sweep.py`, `summ.py`, `*.jsonl`). 1024 defaults. Six sweeps of 50 worlds were allowed; four were used (s1B, s1A, s3, s4A), then samples A and B were run at the chosen values and, because B missed DR1, once more with `drive_ppm` 800 (the final set). Steps 2 and 5 were measured together to save sweeps (record year and occasion window act on different metrics); steps 3 and 4 needed no change at the interim values.

## Steps

| Sweep (seeds 0-49) | Values | GU1 | GU2 | RB1 | OC1 | OC2 | DR1 | DR2 | RT1 | Verdict |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| s1B | interim, option B, span 300, margin 50, occ 100 | 53.0 | 41.0 | 23.1 | 35.5 | 38.7 | 32 | 6 | 92 | GU1 and GU2 miss |
| s1A | same, option A | 62.0 | 40.0 | 23.1 | 35.6 | 35.3 | 36 | 6 | 90 | GU2 misses |
| s3 | B, span 150, margin 30, occ 200 | 59.0 | 48.0 | 57.1 | 67.2 | 56.3 | 24 | 14 | 88 | GU1 59, RB1 noisy (7 company fit 8 foundings) |
| s4A | A, span 150, margin 30, occ 200 | 68.0 | 48.0 | 38.5 | 65.7 | 53.3 | 28 | 14 | 80 | kept |
| final A and B, drive_ppm 1000 | A values | 67.5 / 62.0 | 51.5 / 54.0 | 26.9 / 25.0 | 57.1 / 51.7 | 50.8 / 46.8 | 24 / 38 | 9 / 6 | 86 | DR1 on B 38% above 35 |
| final A and B, drive_ppm 800 | A values | 67.5 / 62.0 | 51.5 / 54.0 | 26.9 / 25.0 | 57.1 / 51.7 | 50.8 / 46.8 | 18 / 30 | 6 / 5 | 84 | final |

Notes. Record year: the narrowest span and margin of the range are needed for GU2 (41 at 300/50, 48 at 150/30 on 50 worlds, 52.8 pooled in the end); RB1 is judged pooled over 200 worlds (19.0), per-sample values of 50 worlds are noise (a kind has 7 to 20 fit 8 foundings there). OC1 rose from 35.5 at `occasion_years` 100 to 67.2 at 200 on seeds 0-49 and is 54.4 pooled over 200 worlds; the spec range ends at 200, so the curve is reported, not extended. Drive: `drive_ppm` 1000 gave 24% and 38% of worlds (B above the 35% bound); 800 gives 18% and 30%. `return_permille` 100 holds RT1 (84%), so step 4 kept it.

## Option A against option B (1.7), for the owner

Same record and occasion values, seeds 0-49: option B (general and hero, `founder_slain_min` 1) gave fit 1 in 18% of companies and war bands, fit 8 23%, GU1 59.0% (53.0 at the interim record values); option A gave fit 1 0%, fit 8 32%, GU1 68.0% (62.0). B lowers GU1 by 9 points in both pairs, below the held bound of 60% pooled; B did not touch GU2, RB1, OC or DR. The spec's reading that B cannot lower GU1 does not hold: a hero is a candidate earlier than a general and takes the guild first. **Final values use option A** (the rule "keep B unless it breaks a held target"). B costs fit 8 less and gives fit 1 foundings; GU1 would pass B only with a wider margin than the record window allows. Not measured at 200 worlds for B.

## Final values

`history.guilds`: `founder_slain_min` 0, `record_span_permille` 150, `record_margin_years` 30, `occasion_years` 200, `drive_ppm` 800. `company` and `warband` `founders = ["general"]`. Unchanged: windows, `return_years`, `return_permille` 100, `drive_motive_permille`.

## Final table (A = seeds 0-99, B = 100-199)

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| GU1 | at least 60% pooled | 67.5 | 62.0 | 64.8 | pass |
| GU2 | at least 50% pooled | 51.5 | 54.0 | 52.8 | pass |
| GU6 | at most 10% | 2.5 | 2.7 | 2.6 | pass |
| GU7 median / max | at most 120 / 400 | 98.5 / 173 | 90 / 178 | 94 / 178 | pass |
| GU11 summary median | at most 770 | 704.5 | 695.5 | | pass |
| wars median | 22 to 28 | 25 | 24.5 | | pass |
| standing median | at least 81 | 84 | 87 | | pass |
| T16 per thousand | at most 2 pooled | 0.88 | 1.10 | 1.0 | pass |
| M4 / M4b (living monster, lair) | FA-03 16.1 | 98 / 82 | 96 / 75 | 194 / 157 | as at 0.37.0 (lair 78.5% against the 65% bound, a floor) |
| RB1 crowded 50-year bin | at most 25% pooled | | | 19.0 | pass (A alone 26.9) |
| RB2 founding after close | 0 | 0 | 0 | 0 | pass |
| OC1 fit 8 citing an occasion | at least 70% pooled | 57.1 | 51.7 | 54.4 | **miss** |
| OC2 all 132 citing an occasion | at least 50% pooled | 50.8 | 46.8 | 48.8 | **miss** (counts by class 0 to 8: 614, 121, 33, 262, 68, 6, 68, 5, 23, class 0 meaning none) |
| OC3 most common pair | at most 25% | 9.5 | 10.3 | 9.9 | pass |
| DR1 worlds with 134 | 5% to 35% each | 18 | 30 | 24 | pass |
| DR2 worlds with motive 0 | 2% to 15% pooled | 6 | 5 | 5.5 | pass |
| DR3 134 without settlement | 0 | 0 | 0 | 0 | pass |
| RT1 returned | at least 40% pooled | 90.9 | 80.0 | 83.9 | pass (31 eligible; returns by other: 8) |
| SU1, SU2 | 0 | 0 | 0 | 0 | pass |
| FN1 | report | fit 1 0%, fit 8 32.5 | 0%, 38.0 | 0%, 35.2 | option A has no fit 1 (the B clause of FN1 is not met) |
| HM1, NM1 | report | not measured by this script | | | not measured |

Observation: the `guild_capitals_held` stat reads 2024/2045 over 200 worlds (every world short by at most a few); the interim sweeps read 505/510 and 519/524 on seeds 0-49, so the shortfall predates the final values. Q-FA-03-1 and GU0 are hard; validation should confirm what the stat counts.

## Misses

1. OC1 54.4% against 70% and OC2 48.8% against 50%, at the top of the allowed `occasion_years` range (200). Measured curve on seeds 0-49: 35.5% at 100, 67.2% at 200; pooled over 200 worlds at 200: 54.4%. Reaching 70% needs a longer window (a range above 200) or more occasion classes per guild kind.
2. FN1 under B is not met because A was kept (B breaks GU1).
3. HM1 and NM1 not measured here.

## Option B as shipped (Paul, 2026-12-06)

Paul decided that heroes found guilds, so option B ships: `company` and `warband` `founders = ["general", "hero"]`, `history.guilds` `founder_slain_min` 1. Every other value is as in "Final values" (record span 150, margin 30, `occasion_years` 200, `drive_ppm` 800, windows, `return_years`, `return_permille` unchanged). GU1 is restated by the lead: **GU1' = companies and war bands founded by a recorded general or hero, at least 65% pooled**. One sweep (no further tuning), default 1024, seeds 0-99 (A) and 100-199 (B); scripts and rows in `~/.cache/the-unmapped/out/fa-03a-calB/` (`sweep.py`, `summ.py`, `bA.jsonl`, `bB.jsonl`).

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| GU1 general only (record) | report | 56.5 | 53.5 | 55.0 | reported |
| GU1' general or hero | at least 65% pooled | 73.0 | 68.5 | 70.75 | pass |
| split of 400 martial foundings | report | | | general 55.0%, hero 15.8%, founder of record 29.2% | |
| GU2 | at least 50% pooled | 51.0 | 54.5 | 52.8 | pass |
| GU6 | at most 10% | 2.7 | 2.6 | 2.7 | pass |
| GU7 median / max | at most 120 / 400 | 98 / 186 | 91 / 172 | 96 / 186 | pass |
| GU11 summary median | at most 770 | 699 | 699 | | pass |
| wars median | 22 to 28 | 25 | 24.5 | | pass |
| standing median | at least 81 | 84 | 86 | | pass |
| T16 per thousand | at most 2 pooled | 1.40 | 1.98 | 1.69 | pass |
| M4 / M4b (living monster, lair) | as at 0.37.0 | 98 / 85 | 97 / 76 | 195 / 161 | as before (lair 80.5%, a floor of 65%) |
| RB1 crowded 50-year bin | at most 25% pooled | 35.3 | 26.7 | 21.4 | pass (pooled) |
| RB2 founding after close | 0 | 0 | 0 | 0 | pass |
| OC1 fit 8 citing an occasion | at least 70% pooled | 57.5 | 54.3 | 55.9 | **miss** (accepted, soft) |
| OC2 all 132 citing an occasion | at least 50% pooled | 54.3 | 50.3 | 52.3 | pass |
| OC3 most common pair | at most 25% | 9.2 | 9.0 | 9.1 | pass |
| DR1 worlds with 134 | 5% to 35% each | 16 | 29 | 22.5 | pass |
| DR2 worlds with motive 0 | 2% to 15% pooled | 5 | 4 | 4.5 | pass |
| DR3 134 without settlement | 0 | 0 | 0 | 0 | pass |
| RT1 returned | at least 40% pooled | 92.3 | 75.0 | 82.8 (24/29) | pass |
| SU1, SU2 | 0 | 0 | 0 | 0 | pass |
| `guild_capitals_held` | report | 1019/1025 | 1004/1016 | 2023/2041 | as before (every world short by at most a few) |

Founders by fit 0 to 8 (pooled): 220, 63, 211, 110, 78, 3, 5, 0, 510. Heroes: a hero founds a guild in 58 of 200 worlds; of the 63 hero foundings none was dead, of an ended realm or carried the epithet Forsworn at the founding year (0 bad; the forsworn test reads the epithet, so a hero forsworn later in the world would show it only if it was already earned in the table). OC2 now passes (52.3%) since a hero's deed is an occasion-bearing founder. OC1 keeps its soft miss. No sweep beyond the first was needed. Goldens, tests and the spec are not updated by this change.
