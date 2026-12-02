# FA-01 calibration (vassalage; generator 0.34.0)

Data only: `game/data/history/vassalage.toml`. No C++, test, reference or golden change. Method: default worlds at 1024, `worldgen-cli generate` then `report --history --level full` (the `[stats]` block plus the chronicle, for T16 and bond lengths) and `--level summary` (line count); A = seeds 0 to 99, B = 100 to 199. Sweeps: A at the interim values (base), A at three further value sets (r1, r2, r3), A at the final values (r4), B at the final values; 7 in all (the first B run on r1 values was repeated at the final values). A reference sweep of A at 0.33.0 (binary of `p511b-val`, main's data) gives the guard baseline. Scripts and per-seed reports live outside the tree (`~/.cache/the-unmapped/out/fa-01-calibration/`).

Measure notes. T16 is counted from the chronicle: a battle whose (causes, winner dead, loser dead) repeats an earlier battle. G-B is betrayals over (alliances formed minus standing at E); this reproduces 17.9% for 0.33.0 on seeds 0 to 99, as the P5-11b validation reports. CI1 is `corruptions_cited` over `events_artifact_corrupted + events_bearer_corrupted`, which is not the definition behind 71.5%; read only the comparison with 0.33.0 (32.2% there, 32.1% now, so unchanged). Bloc max is the largest `bloc_share_max_permille` in the sample.

## Values changed (interim to final)

| Field | Interim | Final | Reason |
| --- | --- | --- | --- |
| `submit_permille` | 450 | 550 | VS2 (wars ended in submission) 42 to 55 per mille |
| `call_attack_permille` | 650 | 750 | VS5 joined share |
| `call_weary_permille` | 600 | 900 | VS5: fewer weariness refusals |
| `call_busy_permille` | 300 | 100 | VS5: a war of its own matters less |
| `call_cold_floor` | 300 | 500 | VS5 |
| `rebel_permille` | 4 | 6 | VS6 rebellions in 20% of worlds (edge) to 40% |
| `rebel_abandoned_permille` | 2000 | 3000 | rare item abandoned_rebellion 1 to 4 worlds |
| `abandoned_years` | 100 | 150 | same |

Tried and undone: `vassals_max` 3 to 2 (sweep r2: no effect on the bloc, VS5 fell to 46.5%); `threat_permille` 25 (r3: VS3 38%, VS5 56%, but G-B rose to 20.3% and conquest worlds fell to 61%), back to 15.

## Targets (final values)

| Target | Bound | A | B | Result |
| --- | --- | --- | --- | --- |
| VS1 worlds with a submission | 40-85% | 70 | 68 | met |
| VS2 wars ended in submission (per mille, mean) | 50-200 | 55 | 68 | met |
| VS3 submissions under threat | 15-50% pooled | 27.0% | 14.3% | met pooled (20.6%) |
| VS4 worlds with a bond at E; median bonds | 25-70% | 52% (1) | 52% (1) | met |
| VS5 calls joined of made (refused incl. excused) | 50-85% | 52.9% | 46.9% | **missed on B; pooled 49.8%** |
| VS6 worlds with a rebellion | 20-60% | 40% | 39% | met |
| VS6 won or truce of ended | 30-60% | 55.7% | 41.5% | met |
| VS7 median length of ended bonds (n) | at least 100 | 645 (10) | 877 (9) | met |
| K40 worlds with kind 40 | at least 2% | 14 | 14 | met (0.33.0: 2 worlds, 2 events; now 19 events) |
| BL blight strengths each at least 15% | 15% | 43/57/**0**% | 29/71/**0**% | **missed: strength 3 never occurs** |
| rebellion_won (worlds) | 5-40% | 13 | 10 | met |
| rebellion_lost | 5-40% | 20 | 25 | met |
| vassal_absorbed | 2-15% | 8 | 8 | met |
| freed_by_fall | 5-40% | **0** | **2** | **missed** |
| vassal_released | 3-30% | 4 | 5 | met |
| abandoned_rebellion | 2-20% | 4 | 6 | met |
| defiant_town | 2-20% | 9 | 12 | met |

Misses. VS5 pooled 49.8% (A 52.9, B 46.9; r3 values reached 56.4% on A with threat 25 but broke G-B). freed_by_fall: an overlord must fall while a bond is open, which is rare with bonds of 650 to 880 years; no field in this file raises it (the overlords fall by conquest rules in conflict). BL: `blight_strong_dead` and `blight_great_dead` are in `history/figures.toml` (FA-01 13.3); strength 3 never occurs, so `blight_great_dead` (1000 to calibrate) must come down; not touched here.

## Guards

| Guard | Bound | 0.33.0 A | A | B |
| --- | --- | --- | --- | --- |
| G-W wars median | 22-28 | 25.5 | 25.0 | 24.5 |
| T16 per thousand | at most 2 pooled | 2.28 | 1.53 | 1.09 (pooled 1.31) |
| G-S standing median | at least 81 | 85 | 83 | 83 |
| G-C conquest worlds | 45-75% | 65% | 63% | 62% |
| G-X region_ceded median | 60-110% of 0.33.0 | 8 | 8 | 7.5 |
| G-T tribute median | 50-110% of 0.33.0 | 5 | 4 | 4 |
| G-B betrayals of ended alliances | at most 18% pooled | 17.9% | 19.1% | 19.0% (pooled 19.0%) **missed** |
| G-L bloc max; bloc over 800 years | at most 570; 0 | 584; 0 | 600; 0 | 605; 0 **missed (see below)** |
| G-A alliances formed median | 10-18 | 14 | 14 | 14.5 |
| CI1 (own definition) | 60% pooled | 32.2% | 32.1% | 26.6% |
| AR8 figures max | at most 320 | 269 | 274 | 241 |
| T18 summary median (max) | at most 800 | 681 (817) | 684.5 (849) | 692 (784) |
| M4 living monster at E | at least 85 | 96 | 97 | 97 |
| K40 | see above | 2 | 14 | 14 |

Bloc max exceeded 570 at 0.33.0 on the same seeds (584, seed 34), so the 570 bound as measured here was already missed before FA-01; with vassals it is 600 (seed 59) and 605. No field in this file moves it (r2 with `vassals_max` 2 left it at 600); the bound is set by `bloc_share_max` in `alliances.toml` and by land growth after a bloc forms. G-B: ended alliances fall from 576 to 530 on seeds 0 to 99 while betrayals stay near 100 (a submission closes the vassal's alliances, spec 8.2, and vassals form none), so the ratio rises. A tuning value did not move it (r1 to r4: 19.1 to 20.3). CI1 is unchanged from 0.33.0 under the same definition; the lead should confirm the bound against the definition used in the P5-11b validation.

Oddity: seed 165 (B) has 9 wars (`wars_ended_in_submission_permille = -`, no war ended); unrelated to vassalage as far as seen.

## Trace of the smoke test (seeds 12 and 19: wars 54 to 90 and 49 to 64 with the interim values)

Seed 12 (interim values): the extra secessions are all `civ_seceded` caused by `succession_crisis` (an existing rule); none cites a vassal event. What vassalage adds is size: the Gruzz Horde submitted to the Neex Horde in 4194 and was absorbed into it in 4678 (`vassal_absorbed`, 484 years), which made the Neex Horde large; it then split again in 4760 and 5881, and each break-away realm starts wars with its parent and neighbours (62 of the 90 wars are after year 5000, 24 by one goblin realm). Control run with the interim values and `absorb_permille` 0: seed 12 wars 68 and secessions 8 (the same count as 0.33.0), so absorption accounts for 22 of the 36 extra wars and all 3 extra secessions; the other 14 come from bonds that change who fights whom. Seed 19: the Warrens of Gitch were a vassal for 2,177 years and absorbed in 5515; the Zeegeetch Mob then broke up in 5674 (10 settlements). The control run with `absorb_permille` 0 gave 70 wars, so there absorption is not the cause; the bond itself changes the chain of conflicts (the same succession-crisis secessions, 11 against 9). With the final values neither world repeats the oddity (60 and 66 wars, no absorption in seed 12), and the per-seed difference in wars between the final values and 0.33.0 over 100 seeds has mean -0.1, standard deviation 4.8, range -20 to +17: seeds 12 and 19 at 90 and 64 were the tail of a chaotic response (any rule change re-keys later history), not a rate. A tuning value tames the absorption part (`absorb_permille`, `absorb_min_years`); no code change is needed. A lasting cure for large realms splitting again is outside this file.

## For the lead

1. VS5 pooled 49.8% (bound 50), G-B pooled 19.0% (bound 18), bloc max 605 (bound 570, 584 at 0.33.0), freed_by_fall 0 and 2 worlds, blight strength 3 never occurs (`figures.toml`): decide whether to restate or to accept.
2. The CI1 definition used here differs from the validation's.

## Blight strength (integration part 2, task 1)

Default worlds, seeds 0 to 99 at 1024, generator 0.34.0: 35 blights (kind 92) in 100 worlds. Dead per blight, ascending: 24 26 32 33 34 43 44 79 81 117 128 153 172 180 192 206 206 231 280 295 308 313 319 327 330 343 349 368 387 392 413 475 514 682 920.

With the starting values (200, 1000) no blight reached strength 3 (the largest toll was 920). Chosen values: `blight_strong_dead` 220 (18 of 35 reach at least 2, 51%) and `blight_great_dead` 390 (6 of 35 reach 3, 17%); strengths 1/2/3 are 17/12/6 (49%, 34%, 17%), so each band is at least 15% (spec 17, BL). Strength is a pure function of the stored `dead`, so no second sweep was needed: the dead of a blight do not depend on the bands.
