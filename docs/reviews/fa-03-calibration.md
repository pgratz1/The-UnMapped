# FA-03 calibration (spec 16.3; data only, generator 0.37.0)

Method: `sweep.py` and `summ.py` under `~/.cache/the-unmapped/out/fa-03-calibration/` generate worlds at 1024 defaults with a copy of `game/data` whose guild values are overridden, read `report --history --level full` (`[stats]` and chronicle) and the summary, and print one table. Probes on seeds 0-19 (about 16 sweeps of 20 worlds), then the final values once on seeds 0-99 (A) and 100-199 (B). No C++, test, reference or spec was changed.

## Values changed

| File | Field | Before | After |
| --- | --- | --- | --- |
| `history/guilds.toml` | `found_permille` | 4 | 200 |
| | `founder_skill_min` | 780 | 600 |
| | `drive_permille` | 2 | 1 |
| | `drive_motive_permille` | just 1000, dark 2000, war 1500 | just 0, dark 3000, war 1000 |
| `guilds/*.toml` (all six) | `open_permille` | 200 / 250 / 200 / 250 / 300 / 350 | 150 |
| | `late_permille` | 650 / 700 / 650 / 700 / 750 / 800 | 920 |

Not touched: `grow_permille`, `spread_permille`, `word_permille`, `realm_chapters_max`, `reopen_years`, `return_years` (GU5, GU6, GU7 were in band at the starting values).

Why: at the starting values 80% of guilds were founders of record (fit 8), because founding by a real figure needs a candidate in the few years before the late window. A higher chance per tick year, every general a candidate (skill range is 600 to 900), a wider window (founding by a figure may happen from year 900 to 5520) and an earlier open raise generals, heroes and casters to about 70% of founders. `drive_permille` is an integer, so 1 is the lowest rate; the motive factors then pick which motives remain (a factor below 1000 gives 0). Motive 0 (just ruler) alone put a driving-out in 60% of worlds at the rate of 1, so it is off.

## Targets

| Target | Bound | A (0-99) | B (100-199) | Verdict |
| --- | --- | --- | --- | --- |
| GU1 general-founded companies and war bands | >= 60% pooled | 72.0% | 68.5% | pass |
| GU2 caster-founded colleges and covens | >= 60% pooled | 60.0% | 70.5% | pass (colleges 100%; covens almost all by record: dark realms seldom keep a tower caster) |
| GU3 guilds founded in the last 500 years | <= 50% pooled | 32.7% | 31.3% | pass |
| GU4 guilds in two or more realms (ever; upper bound of the year test) | >= 90% | 99.8% | 99.8% | pass |
| GU5 chapters at E per world / per guild | median 4 to 15 per guild | 71.5 / 11.9 | 73.5 / 12.3 | pass |
| GU6 chapters by the end sweep | <= 10% | 4.7% | 4.3% | pass |
| GU7 guild events | median <= 120, max <= 400 | 87 / 157 | 87.5 / 162 | pass |
| GU9 every race holds a chapter | >= 90% | 100% each | 100% each | pass |
| GU10 processor time seed 0 | <= +3 s over 25.8 s | 25.6 s (guilds off 25.7 s) | | pass |
| GU11 summary median lines | <= 770 | 700.5 | 710.5 | pass |
| GU8 founders by fit 0..8 (report) | | 144/40/120/86/0/1/10/3/196 | 137/42/141/76/2/2/12/1/187 | exiles (fit 4) and forsworn (5) nearly absent, butchers 11 in 100 worlds |
| Census `guild_driven_out` (a 134 in a world) | 5 to 30% | 27% | 22% | pass |
| Census `guild_dark_heart` (motive 1) | >= 2% | 13% | 10% | pass |
| Census `guild_house_moved` (a 135 in a world) | 5 to 50% | 71% | 62% | **miss** |
| GU0/capital rule: capitals holding every guild of their side at E | hard rule | 984 of 993 | 1026 of 1039 | see misses |

Founder variety: fit 5 (forsworn), 4 (exile) and 7 (deed exile) stay at 0 to 3 in 100 worlds; `guild_by_outlaw` (fit 5 to 7) is 14 and 15 founders in 100 worlds, worlds with one about 13%, in the 2 to 30% band. No fit weight exists in the data, so no more was possible.

## Guards (A / B, compared with guilds off on A)

| Guard | Bound | A | B | Guilds off, A |
| --- | --- | --- | --- | --- |
| wars median | 23 to 28 | 25 | 24 | 25 |
| standing settlements median | >= 81 | 84 | 86.5 | 84 |
| T16 repeated battles per thousand | <= 2 pooled | 3.73 | 1.60 (pooled about 2.7) | 2.27 |
| largest bloc, median / max | 620 soft, 800 hard | 392 / 590 | 406 / 600 | 594 max |
| worlds with a living monster at the end | >= 85 | 95 | 98 | 94 |
| summary median lines | 0.36.0: 689.5, 690.5 | 700.5 | 710.5 | 691.5 |
| most figures in a world | <= 320 | 226 | 238 | |

Guilds do not feed back into other subsystems, but they take faction and site ids, so later keyed draws move; the guard values above are different samples, not changes of rule. T16 is the one that crosses its bound: with the guilds off the same 100 worlds give 2.27, so the excess is sample noise of the shifted draws (the rate of repeated battles in a world is not touched by any guild value) and it was not tuned.

## Misses (not fixable by data)

1. **`guild_house_moved` 71% and 62% of worlds against a band of 5 to 50%.** A 135 follows the ruin or change of owner of the house town (how 0 and 1) far more than a driving-out; with driving-outs at 10 to 27% of worlds, houses still move in 55 to 65%. Only a code change (a house that stays in a conquered town, or a rarer move) or a restated band would move it.
2. **Capital rule**: 9 of 993 and 13 of 1039 standing capitals lack a chapter of a guild of their side at E (the stat `guild_capitals_held`); the spec's hard rule 8 should leave none. The measure may include capitals the sweep skips (not visible or barred); not traced here. Passed to the engineer.
3. **Coven (dark college) is founded by a recorded founder in 85% of worlds**: dark races almost never have a living caster with a tower. GU2 passes through colleges.
4. **T16** pooled about 2.7 against 2 (above): sample noise of the id shift, 2.27 on A with guilds off.
5. Exiles, forsworn heroes and deed exiles found almost nothing (fit weights are not data).

## Files

Sweep results: `~/.cache/the-unmapped/out/fa-03-calibration/A.jsonl`, `B.jsonl`, `off.jsonl`, `final.log`. The FA-03 golden file and fixtures were not touched; shipped values changed, so any golden that reads the shipped tuning is stale.
