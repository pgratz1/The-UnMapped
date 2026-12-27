# P6-09e matter, sides and choice: calibration

Date 2026-12-27. Branch `p6/09e-matter-sides`. Spec section 23; lead rulings L-E2, L-E3, L-E8, L-E10, L-E12. Generator 0.63.0, schema 38.

## 1. Result

Thirteen bases moved. No field of `game/data/derive/matter.toml` changed its value (its comments did); every starting value of the sixteen new fields stands.

| Kind (`game/data/matters/<kind>.toml`, `base`) | Before | After | Reason |
| --- | --- | --- | --- |
| `old_enmity` | 400 | **100** | its events saturate every generic cap (score without base: p10 978, median 1228), so at 400 it won 148 of the 159 worlds that have one (L-E12) |
| `realm_besieged` | 420 | **540** | holds its share once the other kinds rise |
| `scourge` | 180 | **500** | a candidate in 187 worlds; 500 keeps it at one world in ten and under MS7's bound |
| `last_refuge` | 480 | **680** | 45 worlds at 0.62.0, 7 at the start; back to 23 |
| `fallen_realm` | 200 | **420** | kept low: only 24% of its candidates give both first sides a voice (MS3) |
| `dominion` | 240 | **720** | voices on both sides in every candidate; carries MS3 and MS10 (at large) |
| `long_war` | 550 | **940** | a candidate in 18 worlds only; an open long war is now the matter where there is one (17 of 18) |
| `dark_relic` | 420 | **680** | kept near the floor of four worlds: 21% of its candidates give both first sides a voice |
| `horror_awake` | 520 | **700** | |
| `horror_sealed` | 420 | **720** | |
| `hoard_regalia` | 400 | **720** | a candidate in 4 worlds; wins 2 |
| `hidden_faith` | 520 | **880** | thin candidates (score without base: median 225); 3 worlds |
| `blighted_land` | 380 | **1120** | MS5 wants one world; a candidate in 11 worlds, wins 2 |

| Field of `derive.matter` | Before | After | Reason |
| --- | --- | --- | --- |
| `sides_margin` | 400 | 400 | decides 12 worlds (`side_pass` 1); at 0 twelve great matters are one-sided, at 200 three, at 400 and 800 none |
| `deaths_cap`, `deaths_div`, `recent_cap`, `recent_window_years` | 200, 20, 150, 600 | same | MS6 and MS7 hold; `deaths_cap` 300 puts `old_enmity` back at 35% |
| `enmity_min_wars`, `besieged_min_lost`, `besieged_permille` | 4, 3, 500 | same | 5 and 6 wars were swept: no better spread, fewer lesser matters (none in 16 and 19 worlds against 12) |
| `keys_bound_max` | 4 | 4 | 8 and 12 reach 16% and 14% of reason 8 only by tripling the keys (section 5, MS8) |
| `worthy_score`, `dark_reach_cells`, `rumours_per_side` | 300, 96, 2 | same | not needed: no widened or thin world; step 4 gives 1 dark side of 25 |

Over seeds 0 to 199 at 1024 defaults, engine and reference agreeing row for row on all 200:

- **No kind above 30%**: `old_enmity` 24.0% (A 26, B 22), from 74%. Ten kinds are the great matter of at least 4 worlds; both new kinds are (48 and 25). All thirteen regular kinds occur.
- **Every MS target is met but MS8** (keys of reason 8: 20%, bound 15%).
- **Every great matter is two-sided** (200 of 200), every world has at least 2 endings and an opener, no world is thin, widened or sideless.
- 118 worlds change kind against 0.62.0 (173 at the starting values).

Two cautions for the lead, in section 6: MS3 and MS4 sit close to their bounds and miss them on a 100-world holdout; and no stored matter in 300 worlds has a fallback side.

## 2. Method

History does not move with this tuning, so the 200 worlds of 0.62.0 (`~/.cache/the-unmapped/out/p6-09b/calib/final/`) served every sweep. The Python reference runs a world in under 2 s, so each sweep variant is the reference's full `census` on the 200 worlds with tuning and bases overridden (`census.py`; nothing in the reference was edited).

Between sweeps a candidate table was used (`cands.py`, `cands.json`): every candidate of every world composed once at loose K14 and K15 thresholds, with its raw score terms, whether it is rich and two-sided, whether its first two sides have voices, its rumour settlements, its title. The great matter of a world under any set of bases is then arithmetic (`sim.py`), and a coordinate search over the thirteen bases (`opt.py`, `opt2.py`) proposed the values of each sweep: squared distance from a target spread, with penalties for a kind above 24%, a half (A or B) above 27, MS3, MS4, MS6, MS7, MS10, a repeated title, a great matter heard of in one settlement, and distance from the starting point. The search fits 200 worlds with thirteen numbers, so seeds 200 to 299 were generated as a holdout and measured with the final values (section 6).

The final values were confirmed with the engine: build, 200 worlds into `calib/final/`, `report` and `report --matter` on each (200 of 200 exit 0, nothing on stderr, so every reader check passes), `check-world --cli` on each (**0 differences in 200 of 200**), the lint clean. Scripts and outputs are under `~/.cache/the-unmapped/out/p6-09e/calib/`, not in the repository.

Three sweeps after the starting census (the test writer's, tests notes 3), of the eight allowed.

## 3. Starting census

From `docs/reviews/p6-09e-tests-notes.md` section 3: `old_enmity` 148 (74%), `realm_besieged` 13, `scourge` 11, `last_refuge` 7, `horror_sealed` 6, `long_war` 5, `dominion` 4, `horror_awake` 3, `dark_relic` 2, `fallen_realm` 1; missed MS5, MS8, MS10 (at large 9%), MS11 (three repeated titles).

The candidate table at the starting thresholds, score without the base (the best candidate of each world):

| Kind | Worlds with a candidate | p10 / median / p90 | Two-sided | Both first sides voiced | An uncommitted realm or order | Newest event older than E − 500 |
| --- | --- | --- | --- | --- | --- | --- |
| `horror_awake` | 23 | 414 / 607 / 1004 | 92% | 92% | 12% | 20% |
| `horror_sealed` | 64 | 274 / 539 / 671 | 90% | 55% | 36% | 12% |
| `dark_relic` | 62 | 432 / 571 / 758 | 87% | 21% | 41% | 20% |
| `hoard_regalia` | 4 | 524 / 801 / 963 | 100% | 100% | 0% | 50% |
| `scourge` | 187 | 396 / 590 / 781 | 96% | 89% | 5% | 27% |
| `last_refuge` | 56 | 469 / 819 / 981 | 100% | 100% | 13% | 6% |
| `fallen_realm` | 66 | 653 / 895 / 1130 | 59% | 24% | 100% | 45% |
| `long_war` | 17 | 599 / 794 / 878 | 100% | 100% | 77% | 0% |
| `dominion` | 45 | 574 / 852 / 1030 | 100% | 100% | 27% | 0% |
| `hidden_faith` | 43 | 97 / 225 / 438 | 100% | 2% | 17% | 59% |
| `blighted_land` | 11 | 326 / 432 / 457 | 66% | 66% | 33% | 41% |
| `realm_besieged` | 53 | 678 / 964 / 1166 | 100% | 100% | 49% | 0% |
| `old_enmity` | 159 | 978 / 1228 / 1328 | 100% | 100% | 81% | 3% |

This table is the whole of the calibration. `old_enmity` scores about 400 above every other kind before its base and with little spread, so its share is a cliff in its base. And the kinds that give variety away from realms (`dark_relic`, `fallen_realm`, `hidden_faith`, `horror_sealed`) are the ones whose sides have no voice, so MS3 (90%) and the spread of kinds pull against each other.

Worlds by the most wars of one pair of living realms: 2 wars 12, 3 wars 27, 4 wars 45, 5 wars 41, 6 wars 23, 7 or more 50, none 2.

## 4. Sweeps

Counts are great matters of 200. Values not named are the starting values.

**Sweep 1** (the spread first, L-E12; bases from the search with no voice term; thresholds and `keys_bound_max` beside it):

| Variant | Values | Kinds | Missed |
| --- | --- | --- | --- |
| A | old_enmity 100, realm_besieged 500, fallen_realm 580, dominion 570, last_refuge 640, long_war 660, hoard_regalia 720, scourge 600, horror_awake 780, dark_relic 780, horror_sealed 620, blighted_land 1180, hidden_faith 1060 | old_enmity 40, scourge 33, realm_besieged 24, last_refuge 20, fallen_realm 18, dominion 17, dark_relic 16, horror_awake 10, long_war 8, horror_sealed 5, hidden_faith 4, blighted_land 3, hoard_regalia 2 | MS3 (83%), MS4 (49%), MS7 (7 thin scourges), MS8 (20%); one world one-sided (seed 95), one heard of in one settlement (seed 18) |
| B | `enmity_min_wars` 5, bases refitted | old_enmity 43, scourge 31; no lesser matter in 16 worlds | MS3 (83%), MS7, MS8, MS11 |
| C | `enmity_min_wars` 6, bases refitted | old_enmity 42, scourge 29; no lesser matter in 19 worlds | MS3 (83%), MS7 (9), MS8, MS11 |
| D | A with `keys_bound_max` 6 | as A | reason 8: 18% |
| E | A with `keys_bound_max` 3 | as A | reason 8: 23%; 2 worlds with no key of reason 1 to 5 |

Found: the best spread of kinds (A) costs MS3, MS4 and MS7; a higher `enmity_min_wars` gains nothing and loses lesser matters; `keys_bound_max` moves reason 8 slowly.

**Sweep 2** (voices, stances, recency and thin scourges added to the search; `keys_bound_max` and `deaths_cap`):

| Variant | Values | Kinds | Missed |
| --- | --- | --- | --- |
| P | old_enmity 100, realm_besieged 560, fallen_realm 420, dominion 720, last_refuge 680, long_war 940, hoard_regalia 720, scourge 500, horror_awake 700, dark_relic 680, horror_sealed 700, blighted_land 1120, hidden_faith 880 | old_enmity 48, dominion 30, realm_besieged 26, last_refuge 23, scourge 20, long_war 17, horror_sealed 10, dark_relic 7, fallen_realm 7, horror_awake 6, hidden_faith 2, blighted_land 2, hoard_regalia 2 | MS8 (20%); seed 18 heard of in one settlement of 70 (MS16's floor) |
| Pk8 | P with `keys_bound_max` 8 | as P | reason 8: 16%; keys median 8, max 10 |
| Pk12 | P with `keys_bound_max` 12 | as P | reason 8: 14% (met); keys median 12, max 14 |
| Pd | P with `deaths_cap` 300 | old_enmity 71 (35%) | MS5, MS8, MS11 |

Found: MS3 91% and MS4 53% are reachable at the price of `dark_relic` and `fallen_realm` falling to 7 each; MS8 is met only with three times the keys.

**Sweep 3** (seed 18 and repeated titles added to the search; `sides_margin`):

| Variant | Values | Result |
| --- | --- | --- |
| **Q (taken)** | P with realm_besieged 540, horror_sealed 720 | section 5; missed MS8 only |
| Qm0 | Q with `sides_margin` 0 | 12 one-sided worlds (94% two-sided); MS3 86%; four worlds one-sided with no full lesser matter (53, 122, 133, 178): misses MS1, MS3, MS9 |
| Qm200 | Q with `sides_margin` 200 | 3 one-sided (seeds 38, 95, 163); MS3 90% exactly |
| Qm800 | Q with `sides_margin` 800 | identical to Q |

## 5. Final values: measurements

### 5.1 Kinds

| Kind | A (0-99) | B (100-199) | Great | 0.62.0 | Lesser | Great or lesser | Witness seeds (great; margin to the next candidate) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `old_enmity` | 26 | 22 | 48 (24.0%) | — | 106 | 154 (77%) | 14 (533), 15 (389), 135 (379) |
| `dominion` | 12 | 18 | 30 (15.0%) | 15 | 7 | 37 | 56 (688), 113 (550), 141 (494) |
| `realm_besieged` | 14 | 11 | 25 (12.5%) | — | 18 | 43 | 55 (349), 17 (299), 124 (275) |
| `last_refuge` | 15 | 8 | 23 (11.5%) | 45 | 15 | 38 | 51 (545), 75 (302), 117 (268) |
| `scourge` | 8 | 12 | 20 (10.0%) | 50 | 130 | 150 (75%) | 137 (290), 43 (277), 108 (164) |
| `long_war` | 9 | 8 | 17 (8.5%) | 7 | 1 | 18 | 110 (544), 192 (419), 150 (394) |
| `horror_sealed` | 5 | 6 | 11 (5.5%) | 4 | 48 | 59 | 165 (499), 65 (290), 194 (249) |
| `fallen_realm` | 3 | 4 | 7 (3.5%) | 33 | 38 | 45 | 168 (555), 169 (353), 198 (191) |
| `dark_relic` | 3 | 3 | 6 (3.0%) | 25 | 34 | 40 | 22 (248), 50 (108), 101 (75) |
| `horror_awake` | 2 | 4 | 6 (3.0%) | 12 | 16 | 22 | 31 (660), 158 (483), 148 (140) |
| `hidden_faith` | 1 | 2 | 3 (1.5%) | 5 | 29 | 32 | 167 (294), 183 (216), 29 (7) |
| `hoard_regalia` | 1 | 1 | 2 (1.0%) | 4 | 2 | 4 | 164 (102), 19 (11) |
| `blighted_land` | 1 | 1 | 2 (1.0%) | 0 | 8 | 10 | 10 (60), 152 (59) |

Witness seeds are great matters taken off the ladder as the first candidate (`side_pass` 0), two-sided, by the widest margin. Other witnesses: the ladder world is seed 123 ("The War for Sprayholt", step 2); a dark side on the great matter: seed 21 (`horror_sealed`, four sides) or 137 (`scourge`); a great matter resting on DARK step 4: seed 133; an `unleash` ending in the great matter: seeds 21, 43, 137; a `side_pass` 1 world: seed 95; a rumour-rich world: seed 104 (9 settlements, 9 rows), then 128 (8). **A fallback side (rule 10): none.** No matter of any rank in the 200 final worlds, nor in the 100 holdout worlds at the starting values, stores a side of rule 10; it stays proven by grids only.

118 of 200 worlds have a great matter of another kind than at 0.62.0.

### 5.2 Against the targets

| # | Measured | Bound | |
| --- | --- | --- | --- |
| MS1 | two-sided 200 of 200; `side_pass` 1 in 12 (6%): seeds 38, 53, 66, 94, 95, 96, 122, 133, 151, 161, 163, 178; two-sided only through the dark side 5 (2.5%) | 95%; at most 10 one-sided | met |
| MS2 | endings median 3, min 2, max 4 (2: 54 worlds, 3: 116, 4: 30) | median 3, min 2 | met |
| MS3 | each of the first two sides has a voice: 182 (91%); no voice 0; sideless 0 | 90% | met, by 2 worlds |
| MS4 | witness rows with stance 0: 38 of 493 (7%); an uncommitted realm or order: 106 (53%) | 25%; 50% | met, the second by 6 worlds |
| MS5 | largest share 24% (`old_enmity`); 10 of 13 regular kinds at 2% or more; `realm_besieged` 12.5%, `old_enmity` 24%; `blighted_land` 2 worlds; scourge + horror_awake + horror_sealed 37, all two-sided | 30%; 10 kinds; 2% each; 1 world | met |
| MS6 | newest stored event older than E − 500: 10 (5%); the oldest seed 105 (year 4449 of 6000) | 10% | met |
| MS7 | scourge great matters with under 500 dead: 5; `n_d` median 4238; fewest dead 0 (seed 18) | 5 | met, at the bound |
| MS8 | worlds with no key of reason 1 to 5: 0; keys of reason 8: 172 of 821 (20%); by reason 522/8/0/51/33/12/23/172 | 10%; 15% | **missed** (reason 8) |
| MS9 | full lesser matters: median 3; at least one 188 (94%); linked to matter 1: 188 of 188; none and one-sided: none | 2; 90%; 80% | met |
| MS10 | at large 65 (32.5%), contained 64 (32%), unredressed 71 (35.5%) | each 15% | met |
| MS11 | repeated titles none; `title_fallback` 0 | none | met |
| MS12 | side richness median 16; poorest 10: seed 42 "The Unavenged of Glalivedell" (`fallen_realm`, unredressed; sides restore and keep, 1 voice, 2 endings, 5 actors with a stance) | 2 endings, 1 opener | met |
| MS13 | 124 "The Narrowing of Zuugh" (realm_besieged, 1482); 13 "Mossback Sluz, Scourge of the House of Vaglaenn" (scourge, 1159, three sides with a dark one); 34 "The Marches of Giant's Step" (old_enmity, 1339); 160 "The Bound Crowns of Sildstordton" (dominion, 1563); 14 "The Old Hatred of the Grotch Mob and the House of Notholl" (old_enmity, 1403); 125 "The Marches of the Ashes of Gragg-Krazz Pit" (old_enmity, 1337); 123 "The War for Sprayholt" (long_war, 1703, ladder step 2) | reported | |
| MS14 | invariants 2 to 22: 0 worlds with a failure; reader checks pass in 200 | hard | met |
| MS15 | section 5.4 | reported | |
| MS16 | no side with an opener lacks a rumour settlement; `rumour_towns` ≥ 2 in 200; median 4, min 2 (seeds 105, 119, 149, 189); rows per side with an opener: one 171, two 309; by source 478/309/202 | 99%; at most 2 worlds with 1 | met |

Of 09b's targets: GM1 200; GM2 floor 0 in 199, step 2 in seed 123, widened 0; GM4 score median 1452 (p10 1182, p90 1734), lowest 929 (seed 41), won on base alone 0, margin 0 in 3; GM5 places median 9 (min 4), regions median 6 (min 2); GM6 actors other than voices median 7 (min 2), two realms in 200; GM7 keys median 4 (2 to 6); GM8 a great dungeon tied in 187 (93.5%; 196 at the starting values), none tied in seeds 10, 50, 57, 66, 79, 84, 87, 121, 122, 150, 157, 160, 170; GM9 a hook linked in 199 (none: seed 48); GM12 richness median 32, no thin world. Lesser matters 0/1/2/3: 12/27/58/103 worlds.

**MS8, the miss.** The share of keys with reason 8 ("near", no tie to an actor, an event or a place) is 15 to 20% in the candidates of every kind but `dark_relic` (31%), so no choice of kinds moves it. `keys_bound_max` is the only field that does, by adding bound items that have a reason: 3 gives 23%, 4 gives 20%, 6 gives 18%, 8 gives 16%, 12 gives 14% with a median of 12 keys per great matter (4 now). That trade was not taken. The rule in the way is 12.2 with 09b 10.2 steps 2 and 3: a great structure tied by 4 or 5 gives its key whether or not the item has a reason, and a floor key is taken to reach `keys_floor`; about 0.86 such keys per world. Meeting 15% needs a rule change (for one, a reason for a key that lies in a great dungeon tied to the matter), not a value.

### 5.3 The poorest worlds (Paul's floor)

| What | World |
| --- | --- |
| Poorest by sides + voices + endings + places + keys + events (19) | seed 87 "The Twilight of the Dald League" (`last_refuge`, unredressed, score 1438): 2 sides, 2 voices, 2 endings, 7 places, 2 keys, 4 events, 3 actors other than voices. Also GM12's poorest (16) |
| Next (20) | seed 60 "The Last Days of Aleswick" (`last_refuge`): 2 sides, 2 voices, 2 endings, 7 places, 4 keys, 3 events; seed 152 "The Blight on the Drowsing Reaches" (`blighted_land`): the same counts |
| Poorest by side richness, MS12 (10) | seed 42 "The Unavenged of Glalivedell" (`fallen_realm`): 2 sides, 1 voice, 2 endings, 5 actors with a stance |
| Lowest score (929) | seed 41 "Gik, Scourge of the Circle of Shyia" (`scourge`, unredressed): 3 sides, 3 voices, 4 endings, 6 places, 4 keys, 12 events. Then seed 53 (961) and seed 133 (964), both scourges |
| One side only | **none of 200** (target at most 5%). Without the margin there would be twelve (sweep 3, Qm0). Five worlds are two-sided only through the dark side (L-E2) |

### 5.4 The dark line (MS15, L-E3, L-E10)

- Great matters of kind 1, 2, 3 or 5: 43 (21.5%). With a dark side: 25 (58% of them; seeds 13, 21, 22, 41, 43, 53, 70, 72, 92, 94, 96, 101, 104, 108, 119, 127, 128, 133, 137, 142, 149, 165, 175, 187, 194). By DARK step 1/2/3/4: 3/6/15/1. Lead a cult 10, an evil realm 15. With a voice: 15.
- **Step 4 alone makes the second side in 1 world (seed 133)**, of 25 with a dark side and of 5 that are two-sided only through the dark side. That is far under the one in five of L-E3. Step 4 gives 4 of the 137 dark sides of lesser matters.
- An `unleash` ending in the great matter: 21 worlds (10.5%; the spec expected 5 to 15%). In any matter: 103 worlds (51.5%). A dark side in any matter: 128 worlds (64%). L-E10's question to the critic (is `unleash` in some matter of half of all worlds too common) stands; calibration does not move it, since the lesser matters are mostly scourges (130 worlds) and sealed horrors (48).

## 6. For the lead

1. **MS3 and MS4 are met narrowly, and not on the holdout.** Seeds 200 to 299 with the final values (one world, seed 228, heard of in one settlement): largest kind 15% (`realm_besieged` 15, `old_enmity` 15), 11 of 13 kinds at 2% or more, two-sided 98 of 100, states 30/24/46, no repeated title, MS6 7%, MS7 0, MS9 91%; but both first sides voiced in 86% and an uncommitted realm or order in 48%. The starting values give 91% and 69% there with `old_enmity` at 60%. The cause is in section 3: the kinds without voices are the kinds that are not a quarrel of realms. With the rule as built, the bound of 90% and Paul's spread of kinds cannot both be held with room to spare; a wider spread (variant A: `fallen_realm` 18, `dark_relic` 16, `scourge` 33) gives 83%. If the spread matters more, A's values are in section 4; if voices matter more, the rule to look at is 11.1 for the sides of `dark_relic`, `fallen_realm`, `hidden_faith` and `horror_sealed` (a lead that is a dead realm, a cult or an item's holder often has no living figure to speak).
2. **`fallen_realm` (33 to 7), `dark_relic` (25 to 6) and `scourge` (50 to 20) fell** against 0.62.0, to the two new kinds and to `dominion` (15 to 30) and `long_war` (7 to 17). They remain common as lesser matters (38, 34, 130 worlds). `long_war` is the great matter in 17 of the 18 worlds that have one.
3. **`old_enmity` is a lesser matter in 106 worlds** and present in 154 (77%), like `scourge` (150). `enmity_min_wars` 6 would halve that (74 worlds) at the cost of lesser matters.
4. **The fit.** Thirteen bases were fitted to 200 worlds, with penalties that also steered seed 18 away from a relic heard of in one settlement and kept two regions' names from repeating in titles (MS11). Those two are luck made to hold on these seeds; on other seeds K15's third form "The Marches of {heart}" will repeat a region name now and then.
5. **MS8** is missed by a rule, not a value (5.2).
6. **GM8** fell from 196 to 187 worlds with a great dungeon tied to the matter; no bound is broken.
7. No fallback side exists in 300 worlds (5.1).

## 7. Files, tests

- `game/data/matters/*.toml`: the thirteen bases. `game/data/derive/matter.toml`: comments only. Both copied byte for byte to every test data root that carries them (50 copies of `matter.toml`; the kind files in 49 roots), but the kind files of the fixture root `worldgen/tests/data/matter/matters/`, which is the test writer's.
- Not touched: tests, fixtures, goldens, pins, the reference. The content hash moves with the bases, so its pins and the three `*-worlds.txt` are stale until validation.

`ctest --test-dir <tree> -R 'matter|partition' -j 3` on `linux-gcc-release` after calibration: 15 entries, 7 green, 8 red. Every red case pins the shipped bases or rows of worlds generated with them.

| Entry | Result | Red cases and why |
| --- | --- | --- |
| `worldgen-tests-matter-unit`, `-matter-sides-unit`, `-matter-dark-rumours-unit`, `-matter-property`, `-matter-sides-property`, `worldgen-tests-partition`, `worldgen-cli-tests-partition` | green | grids and properties do not depend on the shipped bases |
| `worldgen-tests-matter` | red, 3 of 12 | the shipped data equal the spec (bases); the 72 meta keys of a shipped world (score, kind, counts); the reader cases on corrupt copies of the golden world (its great matter changed) |
| `worldgen-tests-matter-sides` | red, 3 of 9 | the kinds of the golden (bases); the reader cases on the golden world; the report v23 lines |
| `worldgen-tests-matter-golden` | red, 1 of 3 | shipped seeds 0 to 4 at 512: tables, counts, block, dossier skeleton |
| `worldgen-tests-matter-sides-golden` | red, 1 of 2 | shipped seeds 0 to 4 at 512: the reference's rows |
| `worldgen-cli-tests-matter` | red, 2 of 5 | the `[great_matter]` block and the dossier of a shipped world |
| `worldgen-cli-tests-matter-sides` | red, 1 of 3 | the eighteen v23 lines of a shipped world |
| `worldgen-tests-slow-matter` | red, 2 of 3 | shipped seeds 0, 1, 7, 42 at 1024; the witness world per kind from 09b's calibration |
| `worldgen-tests-slow-matter-sides` | red, 1 of 3 | shipped seeds 0, 1, 7, 42 at 1024 (the witness case of the new kinds passed) |

The test writer needs: the thirteen bases in the reference's `KINDS` and in the fixture kind files where they follow the shipped values, both goldens from `golden`, and the witness seeds of 5.1.

## Appendix: the great matter of seeds 0 to 199 (final values; engine and reference agree)

"(pass)" marks `side_pass` 1.

| Seed | Kind | State | Score | Sides | Title | Lesser | 0.62.0 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | old_enmity | contained | 1429 | 2 | The Old Hatred of the Baskeeb Mob and the House of Nife | horror_sealed, scourge, hidden_faith | scourge |
| 1 | dominion | at large | 1532 | 3 | The Yoke of the Warrens of Zeez | old_enmity, scourge, horror_sealed | scourge |
| 2 | fallen_realm | unredressed | 1128 | 3 | The Ashes of Gritch Pit | old_enmity, scourge | fallen_realm |
| 3 | long_war | at large | 1769 | 2 | The War for the Bare Sward | old_enmity, horror_sealed, scourge | long_war |
| 4 | old_enmity | contained | 1326 | 2 | The Feud of the Grusnox Horde and the Court of Meithiell | dark_relic, horror_sealed | dark_relic |
| 5 | long_war | at large | 1539 | 2 | The Long War of Clan Daikgru and the Yiatwia Court | dark_relic, old_enmity, horror_awake | dark_relic |
| 6 | long_war | at large | 1635 | 2 | The War for Birchshaw | scourge, last_refuge, fallen_realm | last_refuge |
| 7 | realm_besieged | at large | 1711 | 2 | The Long Defeat of the Mirwon League | old_enmity, dark_relic, scourge | last_refuge |
| 8 | last_refuge | unredressed | 1746 | 2 | The Last Hearth of Reamderwick | old_enmity, scourge | last_refuge |
| 9 | realm_besieged | at large | 1521 | 3 | The Narrowing of Bam Fort | old_enmity, horror_awake, horror_sealed | horror_awake |
| 10 | blighted_land | unredressed | 1461 | 2 | The Blight on the Forsaken Wood | old_enmity, scourge | scourge |
| 11 | long_war | at large | 1817 | 2 | The War for the Endless Shaw | fallen_realm, horror_sealed, hidden_faith | fallen_realm |
| 12 | dominion | at large | 1709 | 3 | The Bound Crowns of Bub-Snat | old_enmity, fallen_realm, hidden_faith | fallen_realm |
| 13 | scourge | unredressed | 1159 | 3 | Mossback Sluz, Scourge of the House of Vaglaenn | old_enmity | scourge |
| 14 | old_enmity | contained | 1403 | 2 | The Old Hatred of the Grotch Mob and the House of Notholl | scourge | scourge |
| 15 | old_enmity | contained | 1390 | 2 | The Old Hatred of the Nank-Skrozz Horde and the Court of Thenemo | scourge | scourge |
| 16 | last_refuge | unredressed | 1299 | 2 | The Twilight of the Warband of Shum'buuk | dark_relic, old_enmity, scourge | last_refuge |
| 17 | realm_besieged | unredressed | 1647 | 2 | The Sluzz-Bax Mob at Bay | hidden_faith, scourge | fallen_realm |
| 18 | horror_sealed | contained | 1269 | 3 | The Seal on the Swarm Beneath Bain | dark_relic, old_enmity, scourge | last_refuge |
| 19 | hoard_regalia | at large | 1683 | 3 | The Hoard of Mork's Wallow | long_war, realm_besieged, blighted_land | hoard_regalia |
| 20 | old_enmity | contained | 1444 | 2 | The Feud of the Court of Ceglo and the Snirkkeenk Horde | scourge, horror_sealed | scourge |
| 21 | horror_sealed | contained | 1169 | 4 | The Shut Gate of Nammdou's Delving | hidden_faith, scourge | hidden_faith |
| 22 | dark_relic | at large | 1630 | 4 | The Curse on the Realm of Ollithiell | fallen_realm, old_enmity, scourge | dark_relic |
| 23 | dominion | at large | 1563 | 3 | The Yoke of the Warrens of Kaggdrark | horror_sealed, fallen_realm, old_enmity | fallen_realm |
| 24 | realm_besieged | at large | 1711 | 2 | The Kingdom of Aleasced at Bay | old_enmity, horror_awake, dark_relic | dark_relic |
| 25 | dominion | at large | 1294 | 2 | The Yoke of the Mard League | scourge | dominion |
| 26 | long_war | at large | 1696 | 2 | The War for Lynxcairn Grove | last_refuge, scourge, old_enmity | last_refuge |
| 27 | realm_besieged | unredressed | 1571 | 2 | The Long Defeat of the Gabiz Horde | blighted_land, scourge, fallen_realm | scourge |
| 28 | old_enmity | contained | 1364 | 2 | The Old Hatred of the Kuk Horde and the Moummdin Throne | scourge | scourge |
| 29 | hidden_faith | contained | 1421 | 3 | The Hidden Fire of Grirk-Bagg | fallen_realm, realm_besieged, old_enmity | dark_relic |
| 30 | realm_besieged | unredressed | 1502 | 2 | The Narrowing of Skrox Hole | dark_relic, old_enmity, hidden_faith | hidden_faith |
| 31 | horror_awake | unredressed | 1594 | 3 | The Loss of the Coils of Khuliki | old_enmity, scourge | horror_awake |
| 32 | last_refuge | unredressed | 1648 | 3 | The Twilight of the House of Coelie | blighted_land, dark_relic, scourge | last_refuge |
| 33 | realm_besieged | unredressed | 1521 | 2 | The Long Defeat of the Warrens of Skurk-Greeb | old_enmity, scourge | last_refuge |
| 34 | old_enmity | contained | 1339 | 2 | The Marches of Giant's Step | - | fallen_realm |
| 35 | last_refuge | unredressed | 1660 | 3 | The Twilight of the Realm of Ither | fallen_realm, old_enmity, scourge | last_refuge |
| 36 | old_enmity | contained | 1262 | 2 | The Marches of Ferryman's Stair | scourge | scourge |
| 37 | last_refuge | unredressed | 1499 | 2 | The Last Hearth of Faessmi | old_enmity, dark_relic, scourge | last_refuge |
| 38 | horror_sealed | contained | 1313 | 3 (pass) | The Shut Gate of the Warrens of Hailigird | blighted_land, old_enmity, scourge | hidden_faith |
| 39 | scourge | at large | 1180 | 2 | The Terror of Grash'kaash's Wallow | old_enmity, fallen_realm | scourge |
| 40 | long_war | at large | 1484 | 2 | The War for Coldcross Reaches | scourge | scourge |
| 41 | scourge | unredressed | 929 | 3 | Gik, Scourge of the Circle of Shyia | - | scourge |
| 42 | fallen_realm | unredressed | 1595 | 2 | The Unavenged of Glalivedell | old_enmity, hidden_faith, scourge | fallen_realm |
| 43 | scourge | unredressed | 1061 | 4 | The Terror of the Barrows of the Bloody Wood | - | scourge |
| 44 | old_enmity | contained | 1283 | 2 | The Feud of the Skux-Krut Mob and the Realm of Elener | scourge, horror_sealed | scourge |
| 45 | old_enmity | contained | 1441 | 2 | The Feud of the Kradreeb Mob and the Realm of Felglo | horror_sealed, scourge, hidden_faith | scourge |
| 46 | old_enmity | contained | 1217 | 2 | The Marches of Hollybrake | scourge | scourge |
| 47 | old_enmity | contained | 1292 | 2 | The Feud of the Zatch-Kiz Mob and the House of Iernell | dark_relic, horror_awake | horror_awake |
| 48 | last_refuge | unredressed | 1542 | 2 | The Last Days of Cealdford | old_enmity, scourge | last_refuge |
| 49 | old_enmity | contained | 1428 | 2 | The Old Hatred of the Krot-Kragg Horde and the House of Cothiel | realm_besieged, scourge | scourge |
| 50 | dark_relic | at large | 1189 | 3 | The Shadow of Sniz | scourge, old_enmity | dark_relic |
| 51 | last_refuge | unredressed | 1662 | 2 | The Twilight of the Realm of Ithimas | scourge, old_enmity | last_refuge |
| 52 | old_enmity | contained | 1076 | 2 | The Marches of Nightwash Shaw | scourge | scourge |
| 53 | scourge | unredressed | 961 | 3 (pass) | The Terror of the Barrows of the Barrows of Sheaves | - | scourge |
| 54 | last_refuge | unredressed | 1619 | 2 | The Twilight of the House of Saegliel | realm_besieged, old_enmity, scourge | last_refuge |
| 55 | realm_besieged | unredressed | 1770 | 3 | The Gnunk Mob at Bay | old_enmity, dominion, scourge | dark_relic |
| 56 | dominion | at large | 1910 | 3 | The Dominion of Slakreegg Hole | old_enmity, scourge | dominion |
| 57 | last_refuge | unredressed | 1651 | 2 | The Last Days of Voth Hollow | horror_awake, old_enmity, scourge | last_refuge |
| 58 | old_enmity | contained | 1442 | 2 | The Marches of Featherslack Steppe | dark_relic, scourge, hidden_faith | dark_relic |
| 59 | last_refuge | unredressed | 1682 | 3 | The Twilight of the Realm of Elaennmo | fallen_realm, old_enmity, horror_sealed | last_refuge |
| 60 | last_refuge | unredressed | 1513 | 2 | The Last Days of Aleswick | old_enmity, scourge, dark_relic | last_refuge |
| 61 | scourge | at large | 1289 | 2 | The Terror of Borz'azald's Wallow | old_enmity | scourge |
| 62 | dominion | at large | 1441 | 3 | The Yoke of the Warrens of Slaz | scourge | last_refuge |
| 63 | old_enmity | contained | 1361 | 2 | The Marches of Southeast Moor | scourge, horror_awake | horror_awake |
| 64 | last_refuge | unredressed | 1355 | 2 | The Twilight of the Duchy of Cean | old_enmity, scourge | last_refuge |
| 65 | horror_sealed | contained | 1400 | 3 | The Shut Gate of Grarin's Delving | scourge | scourge |
| 66 | realm_besieged | unredressed | 1430 | 2 (pass) | The Notch-Gnink Horde at Bay | old_enmity, horror_sealed | fallen_realm |
| 67 | realm_besieged | unredressed | 1537 | 2 | The Long Defeat of the Kreegg Horde | fallen_realm, scourge, old_enmity | fallen_realm |
| 68 | old_enmity | contained | 1366 | 2 | The Marches of Traitor's Tangle | scourge | scourge |
| 69 | old_enmity | contained | 1182 | 2 | The Old Hatred of the Kudrax Mob and the House of Varaell | fallen_realm, scourge | fallen_realm |
| 70 | dark_relic | contained | 1657 | 2 | The Bane of the Weathered Tangle | last_refuge, old_enmity, horror_sealed | last_refuge |
| 71 | dominion | at large | 1373 | 3 | The Yoke of Clan Khindhi | old_enmity, horror_sealed | dominion |
| 72 | scourge | at large | 1011 | 3 | Edur the Sky-King, Scourge of the Kingdom of Dunsont | - | scourge |
| 73 | long_war | at large | 1807 | 2 | The Long War of the Droz Horde and the Gank-Drat Horde | dominion, old_enmity, dark_relic | long_war |
| 74 | long_war | at large | 1715 | 2 | The Long War of the Gneenk Mob and the Kix Mob | realm_besieged, scourge, old_enmity | long_war |
| 75 | last_refuge | unredressed | 1610 | 2 | The Last Hearth of Ashockton | horror_awake, horror_sealed, old_enmity | last_refuge |
| 76 | fallen_realm | unredressed | 1246 | 2 | The Ashes of Snork | old_enmity, scourge, hidden_faith | fallen_realm |
| 77 | last_refuge | unredressed | 1427 | 3 | The Last Days of Eloelathdell | horror_awake, old_enmity, fallen_realm | last_refuge |
| 78 | old_enmity | contained | 1414 | 2 | The Marches of Haglaw Brake | dark_relic, hidden_faith, scourge | dark_relic |
| 79 | realm_besieged | unredressed | 1420 | 2 | The Narrowing of Neekreez | old_enmity, horror_sealed, scourge | scourge |
| 80 | dominion | at large | 1713 | 2 | The Bound Crowns of Ashontwick | old_enmity, scourge, realm_besieged | last_refuge |
| 81 | realm_besieged | unredressed | 1221 | 2 | Clan Kraal at Bay | blighted_land, horror_sealed, scourge | scourge |
| 82 | dominion | at large | 1449 | 3 | The Dominion of Nusnoz Pit | old_enmity, fallen_realm, dark_relic | dark_relic |
| 83 | dominion | at large | 1754 | 3 | The Yoke of the Skagark Mob | old_enmity, scourge | last_refuge |
| 84 | long_war | at large | 1734 | 2 | The Long War of the Shald'bul Horde and the Weeli Court | last_refuge, hidden_faith, scourge | last_refuge |
| 85 | old_enmity | contained | 1408 | 2 | The Feud of the Slatch Mob and the Court of Aellmae | horror_sealed, fallen_realm, scourge | fallen_realm |
| 86 | old_enmity | contained | 1264 | 2 | The Marches of the Ashes of Nank-Neez Pit | last_refuge, scourge, horror_sealed | scourge |
| 87 | last_refuge | unredressed | 1438 | 2 | The Twilight of the Dald League | fallen_realm, scourge, horror_sealed | last_refuge |
| 88 | realm_besieged | unredressed | 1763 | 2 | Clan Duushbo at Bay | fallen_realm, old_enmity, scourge | last_refuge |
| 89 | old_enmity | contained | 1334 | 2 | The Marches of Fletcher's Tangle | dark_relic, scourge | dark_relic |
| 90 | dominion | at large | 1671 | 3 | The Bound Crowns of Gneenkkonk | blighted_land, scourge, old_enmity | last_refuge |
| 91 | old_enmity | contained | 1328 | 2 | The Old Hatred of the Neebox Mob and the Realm of Cenis | scourge | scourge |
| 92 | horror_awake | unredressed | 1704 | 2 | Nond Unbound | dominion, fallen_realm, old_enmity | horror_awake |
| 93 | old_enmity | contained | 1372 | 2 | The Marches of the Haunt of Gruxsnik | dark_relic | dark_relic |
| 94 | horror_sealed | contained | 1259 | 4 (pass) | The Sleeper of the Coils of Thrurinko | blighted_land, horror_awake, old_enmity | horror_awake |
| 95 | old_enmity | contained | 1036 | 2 (pass) | The Marches of the Ragged Wilds | horror_awake, scourge | horror_awake |
| 96 | scourge | unredressed | 1032 | 4 (pass) | Misaer the Pale, Scourge of the Zagg Mob | dark_relic | dark_relic |
| 97 | dominion | at large | 1509 | 3 | The Dominion of Zidrork Pit | realm_besieged, old_enmity, horror_sealed | dominion |
| 98 | old_enmity | contained | 1280 | 2 | The Old Hatred of the Kruggnugg Mob and the Gnixziz Mob | scourge, fallen_realm | scourge |
| 99 | realm_besieged | unredressed | 1586 | 2 | The Long Defeat of the Snuk Horde | old_enmity, dark_relic, hidden_faith | dark_relic |
| 100 | last_refuge | unredressed | 1697 | 2 | The Last Hearth of Raelnie | realm_besieged, old_enmity, dominion | last_refuge |
| 101 | dark_relic | at large | 1506 | 3 | The Bane of Elmel | old_enmity, hidden_faith, scourge | dark_relic |
| 102 | old_enmity | contained | 1390 | 2 | The Old Hatred of the Zeeg Mob and the House of Iver | scourge | scourge |
| 103 | dominion | at large | 1592 | 3 | The Dominion of Nakaz Pit | fallen_realm, horror_sealed, old_enmity | dark_relic |
| 104 | scourge | unredressed | 1315 | 4 | The Terror of the Barrows of Eglien | old_enmity, fallen_realm | fallen_realm |
| 105 | fallen_realm | unredressed | 1423 | 2 | The Unavenged of Fieothie | old_enmity, scourge, last_refuge | fallen_realm |
| 106 | old_enmity | contained | 1320 | 2 | The Feud of the Zot Mob and the House of Fani | fallen_realm, horror_sealed, scourge | fallen_realm |
| 107 | old_enmity | contained | 1425 | 2 | The Marches of the Grim Wood | fallen_realm, hidden_faith | fallen_realm |
| 108 | scourge | unredressed | 1152 | 3 | The Terror of the Barrows of Tansyford | - | scourge |
| 109 | old_enmity | contained | 1445 | 2 | The Old Hatred of the Realm of Glaeliera and the Kosnitch Mob | fallen_realm, dark_relic, scourge | fallen_realm |
| 110 | long_war | at large | 1756 | 2 | The Long War of the Aakh'krol Horde and the Realm of Aennitha | horror_sealed, scourge | long_war |
| 111 | long_war | at large | 1594 | 2 | The War for the Wood of Gulls | fallen_realm, dominion, old_enmity | fallen_realm |
| 112 | dominion | at large | 1452 | 3 | The Yoke of the Warrens of Snux-Skark | old_enmity, scourge | dominion |
| 113 | dominion | at large | 1658 | 3 | The Dominion of Giz | scourge, old_enmity | dominion |
| 114 | realm_besieged | unredressed | 1378 | 2 | The Long Defeat of the Duchy of Tent | old_enmity, fallen_realm, hidden_faith | fallen_realm |
| 115 | old_enmity | contained | 1327 | 2 | The Marches of Eithier's Fall | scourge | scourge |
| 116 | realm_besieged | unredressed | 1638 | 2 | The Narrowing of Skreenog | last_refuge, scourge | last_refuge |
| 117 | last_refuge | unredressed | 1586 | 2 | The Twilight of the House of Relas | hidden_faith, realm_besieged, old_enmity | last_refuge |
| 118 | old_enmity | contained | 1419 | 2 | The Feud of the Court of Elinaco and the Sneerk Mob | scourge, horror_sealed | scourge |
| 119 | dark_relic | at large | 1438 | 2 | The Shadow of the Idol of Gliefie | old_enmity, horror_sealed, horror_awake | dark_relic |
| 120 | last_refuge | unredressed | 1524 | 2 | The Last Hearth of Toshia Hollow | horror_sealed, old_enmity, scourge | last_refuge |
| 121 | last_refuge | unredressed | 1647 | 2 | The Last Hearth of Brack | old_enmity, scourge | last_refuge |
| 122 | scourge | unredressed | 980 | 3 (pass) | Esmi the Black, Scourge of the Warrens of Nitch | - | scourge |
| 123 | long_war | at large | 1703 | 2 | The War for Sprayholt | - | long_war |
| 124 | realm_besieged | unredressed | 1482 | 2 | The Narrowing of Zuugh | hidden_faith, scourge | scourge |
| 125 | old_enmity | contained | 1337 | 2 | The Marches of the Ashes of Gragg-Krazz Pit | horror_sealed, scourge | horror_sealed |
| 126 | realm_besieged | unredressed | 1706 | 2 | The Long Defeat of the Warrens of Bibonk | dark_relic, last_refuge, old_enmity | last_refuge |
| 127 | scourge | at large | 1083 | 3 | The Terror of the Mire of Duushgrol | horror_sealed, old_enmity | scourge |
| 128 | scourge | unredressed | 1300 | 4 | The Terror of the Barrows of Skonk's Waste | dark_relic, horror_sealed | dark_relic |
| 129 | dominion | at large | 1636 | 3 | The Bound Crowns of Skab Pit | dark_relic, hidden_faith, fallen_realm | dark_relic |
| 130 | old_enmity | contained | 1251 | 2 | The Feud of the Kaazzaash Horde and the Realm of Nallcie | horror_sealed, fallen_realm, scourge | fallen_realm |
| 131 | dominion | at large | 1572 | 3 | The Yoke of the Snokskreek Mob | last_refuge, old_enmity, scourge | last_refuge |
| 132 | long_war | at large | 1734 | 2 | The Long War of the Bugrork Mob and the Korinthrai Throne | dominion, realm_besieged, horror_sealed | last_refuge |
| 133 | scourge | at large | 964 | 3 (pass) | Educk of the High Airs, Scourge of the Tasbin League | - | scourge |
| 134 | old_enmity | contained | 1447 | 2 | The Old Hatred of the Realm of Innthaenn and the Zigrot Horde | horror_sealed, scourge | scourge |
| 135 | old_enmity | contained | 1399 | 2 | The Marches of Sneetch's Waste | scourge, hidden_faith | scourge |
| 136 | horror_sealed | contained | 1083 | 2 | The Shut Gate of the Warrens of Houli | realm_besieged, scourge | scourge |
| 137 | scourge | unredressed | 1173 | 4 | Liendmo the Black, Scourge of the Kingdom of Huldsord | horror_awake | scourge |
| 138 | scourge | unredressed | 1300 | 3 | The Terror of Cenes' Deep | dark_relic, horror_awake, realm_besieged | dark_relic |
| 139 | old_enmity | contained | 1400 | 2 | The Marches of the Fallen Downs | scourge, dark_relic | dark_relic |
| 140 | horror_awake | unredressed | 1561 | 2 | The Dark under the Warrens of Kourthond | old_enmity, fallen_realm, last_refuge | horror_awake |
| 141 | dominion | at large | 1750 | 3 | The Yoke of the Graskigg Horde | horror_sealed, scourge | scourge |
| 142 | horror_sealed | contained | 1200 | 3 | The Sleeper of the Coils of Drurnbru | last_refuge, scourge | horror_sealed |
| 143 | realm_besieged | at large | 1711 | 2 | The Long Defeat of the Krunk Horde | dominion, old_enmity, scourge | dominion |
| 144 | dominion | at large | 1516 | 3 | The Yoke of the Slogneenk Mob | old_enmity, scourge, dark_relic | dominion |
| 145 | dominion | at large | 1716 | 3 | The Dominion of Kut-Gugg Hole | horror_sealed | last_refuge |
| 146 | realm_besieged | unredressed | 1569 | 2 | The Warrens of Goz at Bay | old_enmity, scourge | fallen_realm |
| 147 | dominion | at large | 1610 | 3 | The Dominion of Zizzbig Pit | realm_besieged, old_enmity, hidden_faith | fallen_realm |
| 148 | horror_awake | unredressed | 1459 | 3 | Drimm Stonegnawer Unbound | old_enmity, scourge | horror_awake |
| 149 | horror_sealed | contained | 1276 | 3 | The Seal on Hurinthai the Deep-Coiled | fallen_realm, scourge | fallen_realm |
| 150 | long_war | at large | 1768 | 2 | The War for Yarrowknoll Downs | old_enmity, scourge | scourge |
| 151 | old_enmity | contained | 1408 | 2 (pass) | The Marches of Pikeden | fallen_realm, horror_sealed, scourge | fallen_realm |
| 152 | blighted_land | unredressed | 1563 | 2 | The Blight on the Drowsing Reaches | realm_besieged, old_enmity, scourge | last_refuge |
| 153 | realm_besieged | unredressed | 1566 | 2 | The Brun League at Bay | old_enmity, dark_relic | last_refuge |
| 154 | horror_awake | unredressed | 1800 | 2 | Grourdor the Deep-Coiled Unbound | scourge | horror_awake |
| 155 | old_enmity | contained | 1346 | 2 | The Feud of the Zaz Mob and the House of Iellvoll | last_refuge, scourge | last_refuge |
| 156 | dominion | at large | 1724 | 3 | The Yoke of the Warrens of Gnax | old_enmity, horror_sealed, scourge | dominion |
| 157 | old_enmity | contained | 1048 | 2 | The Marches of Bellringer's Oath | scourge | scourge |
| 158 | horror_awake | unredressed | 1772 | 3 | The Dark under the Coils of Dundthrod | horror_sealed, old_enmity, scourge | horror_awake |
| 159 | realm_besieged | unredressed | 1650 | 2 | The Narrowing of Naglelo | horror_sealed, old_enmity, scourge | scourge |
| 160 | dominion | at large | 1563 | 2 | The Bound Crowns of Sildstordton | - | dominion |
| 161 | old_enmity | contained | 1251 | 2 (pass) | The Marches of the Grim Downs | fallen_realm, scourge, dark_relic | fallen_realm |
| 162 | last_refuge | unredressed | 1507 | 2 | The Last Hearth of A'krug | horror_sealed, scourge | last_refuge |
| 163 | scourge | at large | 1281 | 2 (pass) | Buugh the Undying, Scourge of the Warrens of Skreet | fallen_realm, old_enmity, hidden_faith | fallen_realm |
| 164 | hoard_regalia | at large | 1521 | 2 | The Hoard of Ash'shul's Wallow | old_enmity, dark_relic, scourge | hoard_regalia |
| 165 | horror_sealed | contained | 1349 | 3 | The Shut Gate of Gird's Delving | old_enmity | horror_sealed |
| 166 | old_enmity | contained | 1424 | 2 | The Marches of the Forsaken Peaks | realm_besieged, scourge, hidden_faith | fallen_realm |
| 167 | hidden_faith | contained | 1476 | 2 | The Silence of the Starward Circle of Ag'shaakh | old_enmity, horror_awake, scourge | hidden_faith |
| 168 | fallen_realm | unredressed | 1469 | 2 | The Ashes of Greeg Hole | horror_sealed | fallen_realm |
| 169 | fallen_realm | unredressed | 1504 | 3 | The Unavenged of Kreez-Gazz | old_enmity, scourge | fallen_realm |
| 170 | realm_besieged | at large | 1650 | 2 | The Duchy of Breald at Bay | hoard_regalia, old_enmity, scourge | hoard_regalia |
| 171 | old_enmity | contained | 1425 | 2 | The Marches of the Forsaken Wood | dark_relic, hoard_regalia, hidden_faith | hoard_regalia |
| 172 | last_refuge | unredressed | 1540 | 2 | The Last Hearth of Takburk | old_enmity, fallen_realm, scourge | horror_awake |
| 173 | last_refuge | unredressed | 1281 | 2 | The Last Days of Virthie | horror_awake, scourge | last_refuge |
| 174 | long_war | at large | 1818 | 2 | The War for the Bloody Steppe | last_refuge, fallen_realm, old_enmity | last_refuge |
| 175 | scourge | unredressed | 1289 | 4 | Leglonie the Gold-Eyed, Scourge of the Nuk Horde | horror_sealed, old_enmity, hidden_faith | scourge |
| 176 | long_war | at large | 1822 | 2 | The Long War of Clan Kruush and the Court of Rithal | old_enmity, realm_besieged, scourge | long_war |
| 177 | old_enmity | contained | 1424 | 2 | The Feud of the Court of Saca and the Bink-Snux Mob | dark_relic, hidden_faith, scourge | dark_relic |
| 178 | scourge | unredressed | 1140 | 2 (pass) | Silltho the Red, Scourge of the Warrens of Skrizzbub | - | fallen_realm |
| 179 | dominion | at large | 1656 | 3 | The Dominion of Nabdragg | old_enmity, horror_sealed, scourge | dominion |
| 180 | last_refuge | unredressed | 1471 | 3 | The Last Days of Elese | old_enmity, scourge | last_refuge |
| 181 | dominion | at large | 1836 | 3 | The Yoke of the Hold of Nummdrok | blighted_land, scourge, horror_sealed | dominion |
| 182 | realm_besieged | at large | 1470 | 2 | The Long Defeat of Clan Muu'azam | old_enmity, dark_relic, scourge | dark_relic |
| 183 | hidden_faith | contained | 1728 | 3 | The Hidden Fire of Nasnut | fallen_realm, old_enmity, scourge | hidden_faith |
| 184 | realm_besieged | unredressed | 1460 | 2 | The Long Defeat of the Edeam League | scourge | scourge |
| 185 | old_enmity | contained | 1328 | 2 | The Old Hatred of the Hold of Nard and the Krakskuz Mob | horror_sealed, dark_relic, horror_awake | dark_relic |
| 186 | dominion | at large | 1634 | 3 | The Dominion of Greerk Hole | old_enmity, scourge, hidden_faith | fallen_realm |
| 187 | dark_relic | contained | 1190 | 2 | The Shadow of the Black Sword of Zok | old_enmity, scourge | dark_relic |
| 188 | old_enmity | contained | 1435 | 2 | The Marches of the Ruin of Conind | last_refuge, scourge | last_refuge |
| 189 | horror_sealed | contained | 1238 | 3 | The Sleeper of the Nest of Thairnbomm | scourge | scourge |
| 190 | old_enmity | contained | 1438 | 2 | The Marches of Stoatgate Plain | scourge | scourge |
| 191 | dominion | at large | 1640 | 3 | The Yoke of the Drux-Zitch Mob | old_enmity, hidden_faith, scourge | dominion |
| 192 | long_war | at large | 1816 | 2 | The War for the Forsaken Moor | last_refuge, horror_sealed, old_enmity | long_war |
| 193 | dominion | at large | 1533 | 3 | The Bound Crowns of Skrax-Drox Pit | old_enmity, realm_besieged, scourge | dominion |
| 194 | horror_sealed | contained | 1406 | 4 | The Seal on the Swarm Beneath Gamkaid | old_enmity, scourge | horror_sealed |
| 195 | old_enmity | contained | 1382 | 2 | The Old Hatred of the Zob-Zeegg Mob and the Realm of Cirien | fallen_realm, hidden_faith, scourge | fallen_realm |
| 196 | dominion | at large | 1762 | 3 | The Bound Crowns of Gard | fallen_realm, dark_relic, old_enmity | last_refuge |
| 197 | scourge | unredressed | 1213 | 4 | The Terror of Gak-Gnax's Hollow | - | scourge |
| 198 | fallen_realm | unredressed | 1048 | 3 | The Unavenged of Bonank | horror_sealed, old_enmity | fallen_realm |
| 199 | dominion | at large | 1746 | 3 | The Yoke of the Buslagg Mob | realm_besieged, old_enmity, horror_sealed | dominion |
