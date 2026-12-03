# FA-01a calibration (data only)

Generator 0.35.0, `linux-gcc-release`. Data changed: `game/data/history/vassalage.toml` and its two mirrors `worldgen/tests/data/geo/history/vassalage.toml` and `geo-small/...` (identical to the shipped file; spec 3.1). No C++, test or golden change. Method: default 1024 worlds, `generate --data <copy>` then `report --history --level full` (`[stats]` and chronicle) and `--level summary` (line count). A = seeds 0 to 99, B = 100 to 199. Scripts and per-seed results (not in the tree): `~/.cache/the-unmapped/out/fa-01a-calib/` (`sweep.py`, `summ.py`, `*.jsonl`). T16 is counted from the chronicle (battles repeating winner, loser and both tolls); betrayals over ended alliances = betrayed / (formed - standing); calls joined = joined / (joined + refused); F6-1 = the most `vassal_tribute` events with `forfeit=0` in one world; F6-2 = the longest gap from a `vassal_submitted` to the pair's first `vassal_tribute`.

## Values

| Field | Before | After |
| --- | --- | --- |
| `release_permille` | 3 | **5** |
| `abandoned_years` | 50 | **100** |
| `rebel_abandoned_permille` | 3000 | **4000** (the validator's cap) |
| `rebel_defiant_permille` | 300 | **700** |

## Sweeps (seeds 0 to 49; 3 of the 4 allowed)

| Sweep | Values | Result |
| --- | --- | --- |
| base | as shipped | F1-1 2%, F3-1 2% (miss), F4-2 0 (miss), F6-1 41 (miss) |
| 1 | release 5 / release 8 (third variant with `rebel_abandoned_permille` 5000 was invalid: cap 4000, no result) | release 5: F3-1 4%; release 8: F3-1 6% but bloc max 614 and F4-1 35%; chose 5 |
| 2 | release 5 with abandoned 30, rab 4000, defiant 0.3 / 0.7 / (abandoned 50, rab 4000, defiant 0.7) | `abandoned_years` 30 and rab 4000 alone changed nothing (F1-1 2%); defiant 700 gave F4-2 3 worlds, F1-1 4% |
| 3 | abandoned 100 with defiant 700 / abandoned 50 with defiant 500 | abandoned 100: F1-1 8%, F4-2 3; every held target unchanged; chosen |

## Targets (chosen values)

| Target | Bound | A | B | Result |
| --- | --- | --- | --- | --- |
| Wars, median | 22 to 28 | 25.5 | 26 | pass |
| Standing settlements, median | at least 81 | 84 | 84.5 | pass |
| Worlds with a bond at E | 25 to 70% | 53 | 54 | pass |
| Worlds with a rebellion | 20 to 60% | 40 | 37 | pass |
| Vassal calls joined (pooled) | at least 45% | 54.7 | 48.8 (51.9 pooled, 345 calls) | pass |
| Largest bloc, max | at most 620 | 567 | **640** | **miss on B** (640 with the old values too; not a value of this stage) |
| `bloc_over_800_years` | 0 | 0 | 0 | pass |
| T16 per thousand (pooled) | at most 2 | 2.81 | 1.10 (1.99 pooled) | pass, marginal |
| Betrayals of ended alliances (pooled) | at most 20% | 19.3 | 17.9 (18.6) | pass |
| VS1 worlds with a submission | 40 to 85% | 70 | 68 | pass |
| VS2 mean per mille | 50 to 200 | 60.9 | 66.4 | pass |
| VS3 threat share (pooled) | 15 to 50% | 28.3 | 20.0 (24.4) | pass |
| Summary lines, median | at most 720 | 681.5 | 691 | pass |
| F1-1 abandoned rebellion worlds | 2 to 20% | 8 | 9 | pass |
| F3-1 `vassal_released` worlds | 3 to 30% | 4 | **2** | **miss on B** (0 with the old values) |
| F3-2 motive 3 share (pooled) | at most 35% | 4.6 | 9.1 (6.9) | pass |
| F4-1 refusal motive 4 (pooled) | at most 75% | 50.6 | 74.1 (62.7) | pass (B alone near the bound) |
| F4-2 worlds with motive 7 | at least 1 in 200 | 10 | 8 | pass |
| F6-1 forfeit-0 tributes, max in a world | at most 40 | 38 | **85** | **miss on B** (84 with the old values; tribute values are outside this stage's four) |
| F6-2 longest gap bond to first tribute | reported | 691 | 581 | reported |
| F1-0, F2-0, F3-0 (hard) | 0 | not measured here | | left to the property tests and `check-world` |

B with the old values (`Bbase`): bloc max 640, F6-1 84, F3-1 0%, F1-1 7%, F4-2 6, T16 1.10, betrayals 18.4%, calls 51.7%.

## Misses

1. F3-1 on B: 2% against 3%. Raising `release_permille` further (8) lifted it to 6% on seeds 0 to 49 but pushed the bloc to 614, so it stays at 5; A is 4%, the pooled rate is 3%.
2. Largest bloc on B: 640 against 620, unchanged by these values (a held target that already missed on B before the step).
3. F6-1 on B: 85 against 40, unchanged by these values; it needs the tribute fields or code.
