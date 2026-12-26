# P6-09b the great matter: calibration

Date 2026-12-27. Branch `p6/09b-great-matter`. Spec section 22; lead rulings L-B3, L-B4, L-B5, L-B10, L-B11; Paul's direction of 2026-12-26 on thin scourges.

## 1. Result

Five values moved; nothing else in `game/data/derive/matter.toml` or `game/data/matters/` changed.

| Value | Where | Start | Shipped now |
| --- | --- | --- | --- |
| `base` of `scourge` | `game/data/matters/scourge.toml` | 260 | **180** |
| `base` of `long_war` | `game/data/matters/long_war.toml` | 300 | **550** |
| `base` of `hidden_faith` | `game/data/matters/hidden_faith.toml` | 300 | **520** |
| `worthy_score` | `game/data/derive/matter.toml` | 450 | **300** |
| `war_min_years` | `game/data/derive/matter.toml` | 150 | **15** |

Over seeds 0 to 199 at 1024 defaults (A = 0 to 99, B = 100 to 199):

- No kind is the great matter in more than 30% of worlds: scourge 25.0% pooled (A 29, B 21), from 34.5% (A 39, B 30).
- Ten of the eleven regular kinds are the great matter of at least 4 worlds each. `blighted_land` is the great matter of none and cannot be with the stage as built (section 6).
- No thin matter: `matter.thin` 0 and `matter.widened` 0 in all 200 worlds; every great matter passes the floor test.
- `long_war` occurs: 7 great, 11 lesser.
- Misses that the knobs do not reach, reported and not forced: GM11 contained 10% (bound 15%), GM10 lesser matters (median 1, none in 14.5% of worlds), GM13 repeated titles of `last_refuge` (section 7).

## 2. Method

`matter` is the last stage and draws nothing, so the 200 worlds were generated once with the engine (`worldgen-cli generate --seed S --map-size 1024`, starting tuning) and kept. Each census and sweep ran the Python reference's `derive` on the stored worlds with tuning and base overrides (the reference's `world_result(path, tun, data)` already takes both, so the reference needed no new option; the driver scripts are `calib.py`, `summ.py`, `sim.py`, `probe.py` under `~/.cache/the-unmapped/out/p6-09b/calib/`, not in the repository). The final values were then confirmed with the engine: a fresh build, 200 worlds generated with the shipped files, the great matter (kind, score, title, floor, state), the lesser kinds, `widened` and `thin` compared with the reference's sweep result in all 200 worlds (0 differ), and `check-world --cli` on 32 of them (0 differences in each).

Three sweeps after the starting census, as the spec allows. Each sweep held several variants; between sweeps the candidate table of the starting census (every candidate's score without its base) was used to choose the next values.

## 3. Starting census (starting values)

| Kind | A (0-99) | B (100-199) | Pooled | As lesser | Witness (great) | Witness (lesser) |
| --- | --- | --- | --- | --- | --- | --- |
| `horror_awake` | 5 | 6 | 11 (5.5%) | 12 | 31 | 5 |
| `horror_sealed` | 0 | 4 | 4 (2.0%) | 55 | 110 | 0 |
| `dark_relic` | 16 | 9 | 25 (12.5%) | 25 | 4 | 7 |
| `hoard_regalia` | 1 | 3 | 4 (2.0%) | 0 | 19 | none |
| `scourge` | 39 | 30 | 69 (34.5%) | 112 | 0 | 6 |
| `last_refuge` | 27 | 19 | 46 (23.0%) | 7 | 6 | 86 |
| `fallen_realm` | 10 | 21 | 31 (15.5%) | 23 | 11 | 2 |
| `long_war` | 0 | 0 | 0 (0.0%) | 0 | none | none |
| `dominion` | 2 | 8 | 10 (5.0%) | 14 | 25 | 1 |
| `hidden_faith` | 0 | 0 | 0 (0.0%) | 39 | none | 0 |
| `blighted_land` | 0 | 0 | 0 (0.0%) | 10 | none | 10 |

- Ladder: `matter.floor` 2 in seeds 34 and 123 (no candidate at the shipped thresholds; both from the relaxed step, `fallen_realm`); 0 in the other 198. `matter.widened` 1 in seed 13. `matter.thin` 0 everywhere.
- Score of matter 1: median 887, p10 630, p90 1,141; lowest 493 (seed 159).
- State: at large 44, contained 16, unredressed 140.
- Lesser matters 0/1/2/3: 33/70/64/33 worlds.
- Scourge great matters: 69; with under 500 dead 21; with under 500 dead and fewer than 2 settlements 1 (seed 124).

Per kind, the worlds with a candidate and the score without the base (`gen` = events + realms + ruins + span + bonus), and how far the kind's best candidate lay below the world's winner:

| Kind | Worlds with a candidate | gen p10 / median / p90 | Deficit to the winner p10 / median / p90 |
| --- | --- | --- | --- |
| `horror_awake` | 23 | 290 / 390 / 734 | 0 / 0 / 168 |
| `horror_sealed` | 64 | 60 / 110 / 210 | 30 / 363 / 605 |
| `dark_relic` | 62 | 331 / 452 / 591 | 0 / 46 / 274 |
| `hoard_regalia` | 4 | 505 / 603 / 642 | 0 / 0 / 0 |
| `scourge` | 187 | 287 / 445 / 582 | 0 / 126 / 452 |
| `last_refuge` | 56 | 361 / 604 / 743 | 0 / 0 / 22 |
| `fallen_realm` | 66 | 543 / 685 / 827 | 0 / 60 / 307 |
| `long_war` | 0 (86 at `war_min_years` 0, in 68 worlds; gen 90 to 524, median about 200) | | |
| `dominion` | 45 | 333 / 519 / 615 | 0 / 171 / 481 |
| `hidden_faith` | 43 | 60 / 160 / 300 | 208 / 461 / 665 |
| `blighted_land` | 11 | 250 / 250 / 250 | 59 / 310 / 488 |

### Ages of open wars (L-B4)

86 wars open at the end (both realms live, declared by a `war_declared`), in 68 of the 200 worlds. Age = end year minus `since`.

| Age in years | 0-4 | 5-9 | 10-14 | 15-19 | 20-24 | 25-29 | 30-34 | 35+ |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Wars | 22 | 25 | 21 | 12 | 2 | 2 | 1 | 1 |

Minimum 1, quartiles 4 / 9 / 13, p90 18, maximum 36 (seed 19). At 150 no war qualifies, in any world. At 20: 6 wars in 6 worlds. At 15: 18 wars in 17 worlds (8.5% of worlds). **15** was taken: the kind is eligible in about one world in twelve, and 20 leaves it too few worlds to count for GM3.

## 4. Sweeps

Values not named are the starting values. Counts are great matters of 200 (A/B for scourge).

**Sweep 1** (scourge first, L-B5; `long_war` made possible; the kinds that never won raised):

| Variant | Values | Scourge | Others of note |
| --- | --- | --- | --- |
| s1a | scourge 200, long_war 600, war 20 | 57 (35/22) | long_war 4; widened 13, 159 |
| s1b | s1a + hidden_faith 500, horror_sealed 600, blighted_land 500 | 50 (31/19) | horror_sealed 13, hidden_faith 2, blighted_land 0; contained 28 |
| s1c | scourge 210, long_war 600, war 15, hidden_faith 480, horror_sealed 540, blighted_land 480 | 51 (30/21) | long_war 9, horror_sealed 9, hidden_faith 3 |
| s1d | scourge 200, long_war 650, war 15, hidden_faith 600, horror_sealed 700, blighted_land 600, last_refuge 420, dominion 300 | 43 (27/16) | horror_sealed 13, hidden_faith 5, long_war 10, blighted_land 0; contained 30 |
| s1e | s1b with war 15 and `scourge_min_raids` 5 | 48 (29/19) | thin scourge of seed 124 unchanged |

Found: half A stays above 30 at scourge 200; `blighted_land` wins nowhere even at base 600 (section 6); a higher `horror_sealed` base buys contained matters that are thin (3 stored events, one realm); lowering the scourge base pushes the only rich candidate of seed 159 under `worthy_score` 450, and the world is widened; `scourge_min_raids` does not reach the thin scourges (they qualify by a taken lair or a slain hero).

**Sweep 2** (scourge lower, `worthy_score` lowered with it, `horror_sealed` weighed):

| Variant | Values | Scourge | Others of note |
| --- | --- | --- | --- |
| s2a | scourge 180, long_war 600, war 15, hidden_faith 520, horror_sealed 520, worthy 350 | 46 (27/19) | horror_sealed 7, long_war 9, hoard_regalia 3; widened 13 |
| s2b | s2a with scourge 160 | 45 (27/18) | no gain over 180 |
| s2c | s2a with horror_sealed 600, hidden_faith 560 | 45 (27/18) | horror_sealed 9, hidden_faith 6; contained 26 |
| s2d | s2a with `lesser_min_score` 200 | 46 | lesser 0/1/2/3 29/68/64/39: no gain |
| s2e | s2a with war 20 | 48 (29/19) | long_war 4 |
| s2f | scourge 180, long_war 550, war 15, hidden_faith 520, horror_sealed 420 (start), worthy 350 | 50 (29/21) | horror_sealed 4, long_war 7, hoard_regalia 4; contained 20 |

Found: scourge 180 is enough and 160 adds nothing; `long_war` 600 takes seed 19 from `hoard_regalia` (the kind with only four candidate worlds), 550 does not; raising `horror_sealed` adds great matters with 3 events and one realm, against Paul's direction, so its base stays; seed 13 is still widened at `worthy_score` 350 (its rich scourge scores 348).

**Sweep 3** (`worthy_score` 300):

| Variant | Values | Scourge | Others of note |
| --- | --- | --- | --- |
| **s3a (taken)** | scourge 180, long_war 550, hidden_faith 520, war 15, worthy 300 | 50 (29/21) | widened none; section 5 |
| s3b | s3a with horror_sealed 480 | 49 (28/21) | horror_sealed 5 (seed 0 added, 3 events, one realm) |

## 5. Final values: the tables

### 5.1 Kinds (items 1 and 4; L-B11 witnesses)

| Kind | A (0-99) | B (100-199) | Pooled | As lesser | Witness (great) | Witness (lesser) |
| --- | --- | --- | --- | --- | --- | --- |
| `horror_awake` | 7 | 5 | 12 (6.0%) | 11 | 9 | 5 |
| `horror_sealed` | 0 | 4 | 4 (2.0%) | 49 | 125 | 0 |
| `dark_relic` | 14 | 11 | 25 (12.5%) | 27 | 4 | 7 |
| `hoard_regalia` | 1 | 3 | 4 (2.0%) | 0 | 19 | none |
| `scourge` | 29 | 21 | 50 (25.0%) | 124 | 0 | 2 |
| `last_refuge` | 27 | 18 | 45 (22.5%) | 8 | 6 | 86 |
| `fallen_realm` | 12 | 21 | 33 (16.5%) | 22 | 2 | 6 |
| `long_war` | 3 | 4 | 7 (3.5%) | 11 | 3 | 5 |
| `dominion` | 4 | 11 | 15 (7.5%) | 12 | 25 | 1 |
| `hidden_faith` | 3 | 2 | 5 (2.5%) | 37 | 21 | 0 |
| `blighted_land` | 0 | 0 | 0 (0.0%) | 10 | none | 10 |

Floor kinds `great_delve` and `elder_seat`: no world. 27 worlds changed their great matter against the starting values.

### 5.2 Ladder, widening, the poorest world (item 2; GM2, GM4, GM12)

- `matter.widened` 1: **no world** (seed 13 at the start). `matter.thin` 1: no world. Every great matter passes the floor test.
- `matter.floor` above 0: two worlds, both step 2 (relaxed thresholds), because they have no candidate at the shipped thresholds:
  - seed 34: `fallen_realm`, "The Ashes of Reald", score 663, places 5, regions 3, actors 4, keys 3, events 12.
  - seed 123: `long_war`, "The War for Sprayholt", score 750 (a war 2 years old, admitted by the relaxed `war_min_years` 0), places 6, regions 5, actors 4, keys 4, events 4. At the start this world's matter was a `fallen_realm`, "The Fall of the Slobgnuz Mob", 744.
- Poorest world by richness (places + actors + keys + events): **seed 160, "The Bound Crowns of Sildstordton"**, `dominion`, at large, floor 0, score 512, richness 11 (places 3 in 2 regions, actors 2, keys 3, events 3). It is exactly at the floor and is the same world and matter as at the start. Next: seed 63 "The Loss of Midinmai's Delving" (`horror_awake`, 13), seed 124 "The Terror of Ithesori's Deep" (`scourge`, 13), seed 142 "The Sleeper of the Coils of Drurnbru" (`horror_sealed`, 13).
- Lowest winning score: **seed 13, "The Terror of the Eyrie of Bitgratch"**, `scourge`, 348 (places 6, regions 5, actors 3, keys 4, events 7). It replaces the widened scourge of the start (score 636, one region, two keys). Then seed 159 (413), seed 157 (442).
- Score of matter 1: median 893, p10 551, p90 1,151. Won on base alone: none. Margin 0 with floor 0: 3 worlds. Richness median 25.

### 5.3 Other targets of section 22, as measured by the reference

| Target | Measured | Verdict |
| --- | --- | --- |
| GM1 | a great matter in 200 of 200 | met |
| GM2 | floor 0 in 99%; steps 3 and 4 none; widened none | met |
| GM3 | largest kind 25%; 10 kinds at 4 worlds or more; every kind seen as great or lesser | met, but `blighted_land` is lesser only |
| GM5 | places median 7, regions median 5 | met |
| GM6 | actors median 4; 2 realms or more in 177 (88.5%) | met |
| GM7 | keys median 4; spread in 194 (97%); class-3 keys in 5 worlds | met |
| GM8 | one great dungeon tied in 178 (89%); all tied in 41 (20.5%) | met |
| GM9 | a linked hook in 199; median 4 | met |
| GM10 | lesser 0/1/2/3 in 29/69/64/38 worlds: median 1, at least one in 85.5% | **miss** (median 3, 95%) |
| GM11 | at large 54 (27%), contained 20 (10%), unredressed 126 (63%) | **miss** on contained (15%) |
| GM12 | no thin world; poorest 11 | met |
| GM13 | repeated titles: "The Twilight of Humans / Orcs / Elves", "The Last Hearth of Faeries / Humans / Elves / Orcs" | **miss**, as at the start |

GM14 (the other sets) and the cost and size bounds are validation's.

### 5.4 Thin scourges (item 5, Paul 2026-12-26)

Deaths are the sum of the `dead` values of the events naming the monster; settlements are the distinct settlements of its `monster_raid`, `settlement_overrun` and `settlement_fled` events.

- Scourge great matters: 50 (69 at the start). Deaths: minimum 55, quartiles 433 / 931 / 1,538, maximum 4,744.
- **Under 500 dead and fewer than 2 settlements: 1 world, seed 124** (443 dead, 1 settlement), as at the start.
- Under 500 dead alone: 17 (21 at the start). Fewer than 2 settlements alone: 1.

| Seed | Title | Score | Dead | Settlements | Raids | Taken |
| --- | --- | --- | --- | --- | --- | --- |
| 13 | The Terror of the Eyrie of Bitgratch | 348 | 159 | 3 | 3 | 0 |
| 14 | Krunk Stonehide, Scourge of the Derd League | 445 | 151 | 3 | 3 | 1 |
| 28 | Ghakh'kruld the Many-Headed, Scourge of the Kuk Horde | 495 | 471 | 3 | 3 | 0 |
| 40 | The Terror of the Mire of Zuzthug | 704 | 287 | 5 | 6 | 1 |
| 43 | The Host of the Bloody Wood, Scourge of the Duchy of Aluck | 615 | 433 | 5 | 5 | 1 |
| 46 | The Terror of the Lair of Ieglien | 585 | 487 | 2 | 2 | 1 |
| 49 | The Terror of Mal's Larder | 622 | 141 | 5 | 11 | 2 |
| 53 | The Terror of Gnokkrit's Hollow | 544 | 122 | 2 | 2 | 1 |
| 72 | The Terror of Nadgrid's Seat | 531 | 439 | 4 | 6 | 1 |
| 81 | Gliecann the Red, Scourge of the Buskeex Mob | 530 | 312 | 2 | 2 | 1 |
| 91 | Uruukh, Scourge of Clan Grokhugog | 537 | 384 | 3 | 4 | 1 |
| 124 | The Terror of Ithesori's Deep | 521 | 443 | 1 | 1 | 1 |
| 135 | Bonbron Stonehand, Scourge of the Circle of Vaeflie | 594 | 389 | 5 | 9 | 1 |
| 136 | The Terror of the Howes of the Grim Wood | 465 | 204 | 4 | 4 | 1 |
| 141 | The Skrak Brood, Scourge of the Court of Loroth | 655 | 324 | 7 | 11 | 1 |
| 157 | The Screamers of Drot, Scourge of the Morgra Throne | 442 | 284 | 5 | 6 | 0 |
| 184 | Gnox, Scourge of the Miaflaevee Ring | 546 | 55 | 2 | 3 | 1 |

Seed 124 cannot be helped by a knob: its only other candidates are a `hidden_faith` that fails the floor test (2 events, 2 keys) and a second, weaker scourge. The lower scourge base is the knob that let richer kinds win: 19 of the 69 scourge worlds went to another kind (`dominion` 5, `fallen_realm` 4, `long_war` 3, `horror_awake` 2, `dark_relic` 2, `hidden_faith` 2, `horror_sealed` 1). `scourge_min_raids` was tried (5, sweep 1) and does not reach these monsters. A score term for deaths or settlements does not exist; adding one is a spec change, noted for the lead.

### 5.5 Realms and orders among the actors (item 5)

Counted: distinct realms (type 3) and factions (type 7) among the actors of matter 1. With every role: 1 in 20 worlds, 2 in 52, 3 in 55, 4 or more in 73. No world has none.

Worlds with only one (flagged):

| Seed | Kind | Title | All roles | Roles threat, bearer, heir, witness, fallen only |
| --- | --- | --- | --- | --- |
| 14 | `scourge` | Krunk Stonehide, Scourge of the Derd League | 1 | 1 |
| 36 | `scourge` | Urarz the Undying, Scourge of the Fillshy Court | 1 | 1 |
| 46 | `scourge` | The Terror of the Lair of Ieglien | 1 | 1 |
| 53 | `scourge` | The Terror of Gnokkrit's Hollow | 1 | 1 |
| 63 | `horror_awake` | The Loss of Midinmai's Delving | 1 | 1 |
| 81 | `scourge` | Gliecann the Red, Scourge of the Buskeex Mob | 1 | 1 |
| 86 | `scourge` | The Dead of Fordbourne, Scourge of the Circle of Wheegloth | 1 | 1 |
| 91 | `scourge` | Uruukh, Scourge of Clan Grokhugog | 1 | 1 |
| 95 | `horror_awake` | The Dark under the Burning Deep of Drouli | 1 | 1 |
| 102 | `scourge` | The Terror of Ieniel's Deep | 1 | 1 |
| 122 | `scourge` | Esmi the Black, Scourge of the Warrens of Nitch | 1 | 1 |
| 124 | `scourge` | The Terror of Ithesori's Deep | 1 | 1 |
| 127 | `scourge` | The Terror of Mathise's Deep | 1 | 1 |
| 133 | `scourge` | The Terror of the Mire of Graak | 1 | 1 |
| 136 | `scourge` | The Terror of the Howes of the Grim Wood | 1 | 1 |
| 140 | `horror_awake` | The Dark under the Warrens of Kourthond | 1 | 1 |
| 148 | `horror_awake` | Drimm Stonegnawer Unbound | 1 | 1 |
| 182 | `dark_relic` | The Curse on the Warrens of Kokrob | 1 | 1 |
| 184 | `scourge` | Gnox, Scourge of the Miaflaevee Ring | 1 | 1 |
| 189 | `scourge` | The Terror of Azugkak's Wallow | 1 | 1 |

Fifteen of the twenty are scourges, four are `horror_awake`. With only the five roles Paul named, eight more worlds count one or none, because the realms of a `long_war` are parties and those of a `hidden_faith` or `horror_sealed` are wardens or patrons: seeds 21, 30, 38 (`hidden_faith`), 74 (`long_war`), 125, 142, 165, 194 (`horror_sealed`).

## 6. Kinds with no great-matter world: `blighted_land` (L-B11, for the lead)

`blighted_land` has candidates in 11 worlds (seeds 10, 19, 27, 32, 38, 81, 90, 94, 152, 181, 196) and is a lesser matter in 10. It is the great matter in none, and **its base is not what blocks it**. Its X is the blight and the events it caused, which is one event in ten of the eleven worlds and two in the other, so a blight composed as rank 1 stores 1 or 2 events and fails the floor test (3 events) in every world. Under L-B3 the walk passes over it whatever its score; it was tried at base 500 and 600 (in seed 38 it was then the first candidate at 750 and still skipped). It could only become the great matter by widening, as the one eligible candidate of a world. The base stays 380. Making the kind possible needs a rule change (a wider X for K11, for instance the events of the mark's region after the blight), which is the spec writer's.

`long_war` and `hidden_faith`, which had no world at the start, now have 7 and 5.

## 7. Left open

- **GM11 contained.** Contained matters come from `horror_sealed`, `hidden_faith` and some `dark_relic`. Reaching 15% needs `horror_sealed` near base 700, and those great matters have 3 stored events and one realm. Not done; the bound or the kind's X is the lead's call.
- **GM10 lesser matters.** `lesser_min_score` 200 changes nothing; the limit is the rule (different kind, disjoint core, different heart), not the score.
- **GM13 titles.** `last_refuge` forms "The Twilight of {people}" and "The Last Hearth of {people}" repeat across worlds because a race name is all they hold. A data change to the forms, not tuning.
- **Spec.** Section 13.1 and 13.2 still show the starting values and the dagger marks; the as-built spec takes the five values of section 1.

## 8. Files and goldens

- `game/data/derive/matter.toml`, `game/data/matters/{scourge,long_war,hidden_faith}.toml`, and their copies in the 50 test data roots under `worldgen/tests/data/` (the stage's own overlay `worldgen/tests/data/matter/` included).
- `worldgen/include/worldgen/derive/matter.hpp`: the two defaults of `MatterTuning` (`worthy_score`, `war_min_years`), so that `MatterTuning{}` equals the shipped file. No logic changed.
- `worldgen/tests/reference/p6_09b_matter_reference.py` (`KINDS`, `FIELDS`) and `worldgen/tests/derive/p6_09b_checks.hpp` (the same five constants on the test side).
- `worldgen/tests/data/matter/grids.txt`: grid `base` now sets the five starting values (`tuning worthy_score=450 war_min_years=150`, three `kind ... base=` lines), and every grid inherits them, so every hand-worked `expect` line stands as written and no `grid` line of the golden moved. Without this 38 expect lines failed.
- `worldgen/tests/golden/p6-09b-matter.txt`, recorded again from the Python reference only: 57 lines moved: `kind 5`, `kind 8`, `kind 10`, `field worthy_score`, `field war_min_years`, three `data` lines, four `witness` lines (seeds 0, 81, 110, 123) and 45 `world` lines of the nine golden worlds. `golden --check` identical; `grids` 54 grids, 242 expect lines, 0 failures.
- Not touched: `p6-09b-identity.txt`, the `*-worlds.txt` pins, the content-hash pins (validation records them; the content hash moved with the data).
- For the test writer: `WITNESS_SEEDS` in the reference still lists the seeds of the 53-world census (0, 4, 6, 11, 19, 56, 81, 110, 123, 140). The slow entry passes with them, but they are no longer the lowest seed of each kind; the witnesses of section 5.1 are 9, 125, 4, 19, 0, 6, 2, 3, 25, 21 (and 10 for `blighted_land` as a lesser matter, 34 and 123 for the ladder).

Checks after the change: `ctest -R matter` on `linux-gcc-release`, 6 of 6 passed; determinism lint clean.

## Appendix: the great matter of seeds 0 to 199 (final values, engine and reference agree)

State 1 at large, 2 contained, 3 unredressed.

| Seed | Kind | State | Score | Floor | Places/regions/actors/keys/events | Realms+orders | Lesser | Title |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | `scourge` | 3 | 636 | 0 | 5/4/3/3/12 | 2 | horror_sealed, hidden_faith | The Terror of the Howes of Skrig-Snaz's Shadow |
| 1 | `scourge` | 3 | 777 | 0 | 8/5/5/3/12 | 4 | dominion, horror_sealed | Thaark, Scourge of the Sawy Ring |
| 2 | `fallen_realm` | 3 | 704 | 0 | 7/6/5/4/12 | 4 | scourge | The Ashes of Gritch Pit |
| 3 | `long_war` | 1 | 963 | 0 | 9/6/5/3/12 | 5 | scourge, horror_sealed | The War for the Bare Sward |
| 4 | `dark_relic` | 2 | 932 | 0 | 6/4/5/4/11 | 3 | horror_sealed | The Bane of Lichenshaw |
| 5 | `dark_relic` | 1 | 968 | 0 | 8/6/8/5/9 | 5 | horror_awake, long_war | The Shadow of Zibgreenk |
| 6 | `last_refuge` | 3 | 1028 | 0 | 9/6/4/4/9 | 3 | scourge, long_war, fallen_realm | The Last Days of Nelenn |
| 7 | `last_refuge` | 3 | 1082 | 0 | 8/4/4/3/4 | 3 | dark_relic, scourge | The Twilight of Humans |
| 8 | `last_refuge` | 3 | 1211 | 0 | 10/7/6/4/8 | 5 | scourge | The Last Days of Reamderwick |
| 9 | `horror_awake` | 3 | 910 | 0 | 8/5/4/5/6 | 3 | scourge, horror_sealed | The Loss of Gronnour's Furnace |
| 10 | `scourge` | 3 | 663 | 0 | 6/4/3/5/12 | 2 | blighted_land | Mirdkai Cliffbreaker, Scourge of the Circle of Whiss |
| 11 | `fallen_realm` | 3 | 1003 | 0 | 10/6/7/3/12 | 6 | long_war, hidden_faith, horror_sealed | The Ashes of Skonk-Skiz |
| 12 | `fallen_realm` | 3 | 1084 | 0 | 11/8/10/4/12 | 7 | hidden_faith, scourge | The Unavenged of Driskrok Hole |
| 13 | `scourge` | 1 | 348 | 0 | 6/5/3/4/7 | 2 | - | The Terror of the Eyrie of Bitgratch |
| 14 | `scourge` | 3 | 445 | 0 | 4/2/3/2/6 | 1 | - | Krunk Stonehide, Scourge of the Derd League |
| 15 | `scourge` | 1 | 577 | 0 | 6/5/3/5/12 | 2 | - | The Terror of the Mire of Daag |
| 16 | `last_refuge` | 3 | 970 | 0 | 10/8/4/5/3 | 3 | dark_relic, scourge | The Twilight of Orcs |
| 17 | `fallen_realm` | 3 | 885 | 0 | 11/7/8/5/12 | 7 | dark_relic, hidden_faith | The Ashes of Zeeggkrug |
| 18 | `last_refuge` | 3 | 893 | 0 | 7/5/3/3/8 | 2 | horror_sealed, scourge | The Last Hearth of Faeries |
| 19 | `hoard_regalia` | 1 | 1042 | 0 | 5/4/4/3/12 | 3 | long_war, blighted_land | The Hoard of Mork's Wallow |
| 20 | `scourge` | 3 | 708 | 0 | 8/5/4/3/12 | 3 | horror_sealed | The Terror of the Howes of the Windswept Leas II |
| 21 | `hidden_faith` | 2 | 681 | 0 | 4/2/3/3/5 | 2 | scourge, horror_sealed | The Hidden Fire of Sinrie |
| 22 | `dark_relic` | 1 | 1024 | 0 | 8/6/6/3/9 | 4 | fallen_realm, scourge | The Curse on the Realm of Ollithiell |
| 23 | `fallen_realm` | 3 | 1001 | 0 | 10/6/7/4/12 | 6 | dark_relic, hidden_faith, scourge | The Ashes of Sligrug |
| 24 | `dark_relic` | 1 | 911 | 0 | 7/4/4/5/8 | 2 | horror_awake, scourge | The Curse on the Court of Momieno |
| 25 | `dominion` | 1 | 665 | 0 | 6/4/4/4/10 | 4 | scourge | The Yoke of the Mard League |
| 26 | `last_refuge` | 3 | 1275 | 0 | 11/7/6/6/12 | 5 | long_war, scourge | The Last Days of Ithierthi |
| 27 | `scourge` | 3 | 860 | 0 | 6/4/5/3/12 | 4 | fallen_realm, blighted_land | Aethles the Pale, Scourge of the Warrens of Kozz |
| 28 | `scourge` | 1 | 495 | 0 | 7/6/3/5/7 | 2 | - | Ghakh'kruld the Many-Headed, Scourge of the Kuk Horde |
| 29 | `dark_relic` | 1 | 950 | 0 | 6/5/5/4/9 | 2 | hidden_faith, fallen_realm, scourge | The Shadow of the Silver Hauberk of Raeithaenn |
| 30 | `hidden_faith` | 2 | 820 | 0 | 5/3/3/4/4 | 2 | dark_relic, scourge | The Hidden Fire of Krakagg |
| 31 | `horror_awake` | 3 | 1162 | 0 | 8/4/4/4/10 | 3 | scourge | The Loss of the Coils of Khuliki |
| 32 | `last_refuge` | 3 | 1248 | 0 | 8/7/4/3/10 | 3 | dark_relic, blighted_land, scourge | The Twilight of Elves |
| 33 | `last_refuge` | 3 | 1001 | 0 | 9/6/4/3/10 | 3 | scourge | The Twilight of Elves |
| 34 | `fallen_realm` | 3 | 663 | 2 | 5/3/4/3/12 | 3 | - | The Ashes of Reald |
| 35 | `last_refuge` | 3 | 1212 | 0 | 9/5/4/4/11 | 3 | fallen_realm, scourge | The Twilight of Elves |
| 36 | `scourge` | 3 | 607 | 0 | 6/4/2/2/12 | 1 | - | Urarz the Undying, Scourge of the Fillshy Court |
| 37 | `last_refuge` | 3 | 1151 | 0 | 8/8/5/3/6 | 4 | dark_relic, scourge, hidden_faith | The Last Days of Faessmi |
| 38 | `hidden_faith` | 2 | 720 | 0 | 5/3/3/4/4 | 2 | blighted_land, scourge, horror_sealed | The Hidden Fire of Aenlae |
| 39 | `scourge` | 1 | 662 | 0 | 5/4/5/3/12 | 4 | fallen_realm | The Terror of Grash'kaash's Wallow |
| 40 | `scourge` | 3 | 704 | 0 | 6/3/4/3/12 | 3 | long_war | The Terror of the Mire of Zuzthug |
| 41 | `scourge` | 1 | 561 | 0 | 4/3/3/3/10 | 2 | - | The Terror of Thethnie's Deep |
| 42 | `fallen_realm` | 3 | 1152 | 0 | 12/8/8/5/12 | 7 | hidden_faith, scourge | The Unavenged of Glalivedell |
| 43 | `scourge` | 3 | 615 | 0 | 9/7/5/5/9 | 4 | - | The Host of the Bloody Wood, Scourge of the Duchy of Aluck |
| 44 | `scourge` | 3 | 586 | 0 | 8/5/4/4/10 | 3 | horror_sealed | The Terror of the Barrows of the Weeping Steppe |
| 45 | `scourge` | 3 | 744 | 0 | 8/5/5/4/12 | 4 | hidden_faith, horror_sealed | The Terror of the Howes of the Leas of the Harvest |
| 46 | `scourge` | 3 | 585 | 0 | 5/3/2/3/7 | 1 | - | The Terror of the Lair of Ieglien |
| 47 | `horror_awake` | 3 | 870 | 0 | 6/3/3/4/6 | 2 | dark_relic | The Loss of Drurnga's Furnace |
| 48 | `last_refuge` | 3 | 1084 | 0 | 9/7/4/4/4 | 3 | scourge | The Last Hearth of Humans |
| 49 | `scourge` | 3 | 622 | 0 | 6/4/3/4/12 | 2 | - | The Terror of Mal's Larder |
| 50 | `dark_relic` | 1 | 798 | 0 | 3/2/4/3/6 | 2 | scourge | The Shadow of Sniz |
| 51 | `last_refuge` | 3 | 1141 | 0 | 8/5/4/4/6 | 3 | scourge | The Twilight of Elves |
| 52 | `scourge` | 3 | 547 | 0 | 7/6/3/4/10 | 2 | - | The Host of Grorz's Fall, Scourge of the Duchy of Rurteas |
| 53 | `scourge` | 3 | 544 | 0 | 5/3/2/2/10 | 1 | - | The Terror of Gnokkrit's Hollow |
| 54 | `last_refuge` | 3 | 1121 | 0 | 10/6/4/5/12 | 3 | scourge | The Twilight of Elves |
| 55 | `dark_relic` | 2 | 920 | 0 | 8/5/6/5/9 | 4 | dominion, hidden_faith, scourge | The Bane of the Brake of Candles |
| 56 | `dominion` | 1 | 968 | 0 | 10/7/7/6/12 | 7 | scourge | The Dominion of Slakreegg Hole |
| 57 | `last_refuge` | 3 | 1186 | 0 | 8/7/5/3/8 | 4 | horror_awake, scourge | The Last Hearth of Faeries |
| 58 | `dark_relic` | 1 | 974 | 0 | 6/3/5/3/9 | 3 | scourge, fallen_realm, hidden_faith | The Bane of Keegg-Kreeb |
| 59 | `last_refuge` | 3 | 1258 | 0 | 10/7/5/4/12 | 4 | fallen_realm, dark_relic, dominion | The Twilight of Elves |
| 60 | `last_refuge` | 3 | 975 | 0 | 7/3/3/4/3 | 2 | dark_relic, scourge | The Last Hearth of Humans |
| 61 | `scourge` | 1 | 735 | 0 | 6/5/4/4/12 | 3 | - | The Terror of Borz'azald's Wallow |
| 62 | `last_refuge` | 3 | 885 | 0 | 9/3/4/4/4 | 3 | scourge | The Last Hearth of Elves |
| 63 | `horror_awake` | 3 | 800 | 0 | 5/3/2/3/3 | 1 | scourge | The Loss of Midinmai's Delving |
| 64 | `last_refuge` | 3 | 898 | 0 | 8/5/3/4/5 | 2 | scourge | The Twilight of Humans |
| 65 | `scourge` | 3 | 688 | 0 | 4/2/3/3/12 | 2 | horror_sealed | The Terror of the Howes of Gruk Hole |
| 66 | `fallen_realm` | 3 | 944 | 0 | 7/4/9/3/12 | 6 | horror_sealed | The Fall of the Warrens of Zogslozz |
| 67 | `fallen_realm` | 3 | 904 | 0 | 10/7/8/6/12 | 7 | dark_relic, hidden_faith, scourge | The Fall of the Slirk-Krink Horde |
| 68 | `scourge` | 3 | 763 | 0 | 5/3/3/3/12 | 2 | - | Levimo the Pale, Scourge of the Realm of Niele |
| 69 | `fallen_realm` | 3 | 744 | 0 | 6/4/8/3/12 | 6 | scourge | The Fall of the Kug-Snagg Mob |
| 70 | `last_refuge` | 3 | 1178 | 0 | 9/7/5/4/12 | 4 | dark_relic, horror_sealed | The Last Hearth of Elves |
| 71 | `dominion` | 1 | 535 | 0 | 8/5/3/6/5 | 3 | horror_sealed | The Yoke of Clan Khindhi |
| 72 | `scourge` | 3 | 531 | 0 | 8/5/3/5/9 | 2 | - | The Terror of Nadgrid's Seat |
| 73 | `long_war` | 1 | 973 | 0 | 7/5/4/3/12 | 4 | dark_relic, dominion, scourge | The Long War of the Droz Horde and the Gank-Drat Horde |
| 74 | `long_war` | 1 | 833 | 0 | 8/3/2/4/12 | 2 | scourge | The Long War of the Gneenk Mob and the Kix Mob |
| 75 | `last_refuge` | 3 | 1091 | 0 | 9/5/4/3/4 | 3 | horror_awake, scourge, horror_sealed | The Last Days of Ashockton |
| 76 | `fallen_realm` | 3 | 825 | 0 | 7/5/9/5/12 | 6 | hidden_faith, scourge | The Ashes of Snork |
| 77 | `last_refuge` | 3 | 1100 | 0 | 8/5/4/3/6 | 3 | horror_awake, fallen_realm, scourge | The Last Hearth of Elves |
| 78 | `dark_relic` | 1 | 785 | 0 | 6/5/4/4/6 | 2 | hidden_faith, scourge | The Curse on the House of Ethvand |
| 79 | `scourge` | 1 | 598 | 0 | 7/6/4/4/12 | 3 | horror_sealed | The Terror of Shuurz's Wallow |
| 80 | `last_refuge` | 3 | 1054 | 0 | 9/5/4/5/5 | 3 | scourge | The Last Hearth of Goblins |
| 81 | `scourge` | 3 | 530 | 0 | 6/4/2/2/5 | 1 | blighted_land, horror_sealed | Gliecann the Red, Scourge of the Buskeex Mob |
| 82 | `dark_relic` | 2 | 887 | 0 | 7/6/5/5/9 | 3 | dominion, fallen_realm, scourge | The Shadow of the Silver Helm of Megliell |
| 83 | `last_refuge` | 3 | 1221 | 0 | 8/5/4/3/12 | 3 | scourge | The Last Hearth of Elves |
| 84 | `last_refuge` | 3 | 1131 | 0 | 11/6/5/4/4 | 4 | long_war, hidden_faith, scourge | The Twilight of Humans |
| 85 | `fallen_realm` | 3 | 904 | 0 | 10/5/7/5/12 | 6 | scourge, horror_sealed | The Fall of the Warrens of Natneegg |
| 86 | `scourge` | 3 | 616 | 0 | 4/3/2/3/12 | 1 | last_refuge, horror_sealed | The Dead of Fordbourne, Scourge of the Circle of Wheegloth |
| 87 | `last_refuge` | 3 | 1040 | 0 | 7/4/3/2/4 | 2 | fallen_realm, dark_relic, hidden_faith | The Twilight of Humans |
| 88 | `last_refuge` | 3 | 1053 | 0 | 10/8/3/4/5 | 2 | fallen_realm, scourge | The Last Hearth of Orcs |
| 89 | `dark_relic` | 2 | 911 | 0 | 7/6/5/4/9 | 3 | scourge | The Curse on the Warrens of Krax |
| 90 | `last_refuge` | 3 | 1118 | 0 | 10/7/4/5/6 | 3 | hidden_faith, blighted_land, scourge | The Last Days of Fovil |
| 91 | `scourge` | 1 | 537 | 0 | 6/5/2/3/12 | 1 | - | Uruukh, Scourge of Clan Grokhugog |
| 92 | `horror_awake` | 3 | 1296 | 0 | 8/2/3/5/12 | 2 | fallen_realm, hidden_faith, dominion | Nond Unbound |
| 93 | `dark_relic` | 1 | 810 | 0 | 5/2/5/4/7 | 2 | - | The Bane of Neenk Pit |
| 94 | `horror_awake` | 3 | 871 | 0 | 6/3/3/3/6 | 2 | blighted_land, horror_sealed, scourge | Grirngru Unbound |
| 95 | `horror_awake` | 3 | 1041 | 0 | 6/2/2/2/6 | 1 | scourge | The Dark under the Burning Deep of Drouli |
| 96 | `dark_relic` | 2 | 826 | 0 | 8/5/6/4/7 | 4 | scourge | The Shadow of the Black Helm of Kreex-Zeeg |
| 97 | `dominion` | 1 | 535 | 0 | 8/5/4/5/5 | 4 | horror_sealed, scourge | The Dominion of Zidrork Pit |
| 98 | `scourge` | 3 | 760 | 0 | 5/4/3/3/12 | 2 | fallen_realm | The Terror of the Barrows of Snut |
| 99 | `dark_relic` | 2 | 1043 | 0 | 7/5/6/4/11 | 5 | hidden_faith, scourge | The Curse on the Snuk Horde |
| 100 | `last_refuge` | 3 | 1250 | 0 | 9/7/5/3/12 | 4 | dark_relic, scourge, dominion | The Last Days of Raelnie |
| 101 | `dark_relic` | 1 | 1074 | 0 | 7/7/7/3/12 | 4 | hidden_faith, scourge | The Bane of Elmel |
| 102 | `scourge` | 3 | 583 | 0 | 5/2/2/3/8 | 1 | - | The Terror of Ieniel's Deep |
| 103 | `dark_relic` | 1 | 987 | 0 | 7/6/7/5/12 | 3 | horror_sealed, scourge | The Bane of Nakaz Pit |
| 104 | `fallen_realm` | 3 | 763 | 0 | 7/5/7/4/12 | 6 | scourge | The Unavenged of Skrank Hole |
| 105 | `fallen_realm` | 3 | 1027 | 0 | 9/7/9/3/12 | 7 | last_refuge, scourge | The Unavenged of Fieothie |
| 106 | `fallen_realm` | 3 | 804 | 0 | 10/6/7/6/12 | 6 | horror_sealed, scourge | The Ashes of Drogragg |
| 107 | `fallen_realm` | 3 | 784 | 0 | 8/6/7/5/12 | 5 | hidden_faith | The Fall of the Slotch Horde |
| 108 | `scourge` | 3 | 639 | 0 | 7/5/3/3/12 | 2 | - | The Dead of Tansyford, Scourge of the House of Faemovie |
| 109 | `fallen_realm` | 3 | 884 | 0 | 9/5/6/3/12 | 5 | dark_relic, scourge | The Unavenged of Slokak |
| 110 | `long_war` | 1 | 843 | 0 | 7/5/4/4/12 | 4 | horror_sealed, scourge | The Long War of the Aakh'krol Horde and the Realm of Aennitha |
| 111 | `fallen_realm` | 3 | 1004 | 0 | 10/5/9/3/12 | 6 | long_war, scourge, dominion | The Unavenged of Brardgron |
| 112 | `dominion` | 1 | 828 | 0 | 7/5/6/4/12 | 6 | scourge | The Yoke of the Warrens of Snux-Skark |
| 113 | `dominion` | 1 | 750 | 0 | 4/4/3/3/12 | 3 | scourge | The Dominion of Giz |
| 114 | `fallen_realm` | 3 | 743 | 0 | 9/7/9/5/12 | 6 | dark_relic, scourge, hidden_faith | The Unavenged of Ganksneex Pit |
| 115 | `scourge` | 1 | 551 | 0 | 6/4/3/4/12 | 2 | - | Miemir the Long, Scourge of the Gneet Mob |
| 116 | `last_refuge` | 3 | 1013 | 0 | 8/6/4/4/3 | 3 | scourge | The Last Hearth of Orcs |
| 117 | `last_refuge` | 3 | 1189 | 0 | 9/5/4/3/9 | 3 | hidden_faith, scourge | The Twilight of Elves |
| 118 | `scourge` | 1 | 714 | 0 | 5/4/3/3/12 | 2 | horror_sealed | The Terror of Kraarzuru's Wallow |
| 119 | `dark_relic` | 1 | 979 | 0 | 9/6/5/4/9 | 3 | horror_awake, last_refuge, scourge | The Shadow of the Idol of Gliefie |
| 120 | `last_refuge` | 3 | 1131 | 0 | 9/6/4/3/7 | 3 | horror_sealed, scourge | The Last Days of Toshia Hollow |
| 121 | `last_refuge` | 3 | 1112 | 0 | 8/5/4/3/6 | 3 | scourge | The Last Days of Brack |
| 122 | `scourge` | 3 | 531 | 0 | 5/3/2/2/5 | 1 | - | Esmi the Black, Scourge of the Warrens of Nitch |
| 123 | `long_war` | 1 | 750 | 2 | 6/5/4/4/4 | 4 | - | The War for Sprayholt |
| 124 | `scourge` | 3 | 521 | 0 | 5/4/2/2/4 | 1 | hidden_faith | The Terror of Ithesori's Deep |
| 125 | `horror_sealed` | 2 | 530 | 0 | 6/4/3/4/3 | 2 | scourge | The Sleeper of Drulithain's Delving |
| 126 | `last_refuge` | 3 | 1223 | 0 | 9/7/4/5/12 | 3 | dark_relic, scourge, horror_sealed | The Last Days of Fifanndell |
| 127 | `scourge` | 3 | 600 | 0 | 5/3/2/3/10 | 1 | horror_sealed | The Terror of Mathise's Deep |
| 128 | `dark_relic` | 2 | 873 | 0 | 6/5/5/3/8 | 3 | scourge, horror_sealed | The Bane of the Hushed Grove |
| 129 | `dark_relic` | 2 | 1124 | 0 | 8/6/6/5/12 | 4 | dominion, fallen_realm, hidden_faith | The Shadow of Drak's Spear |
| 130 | `fallen_realm` | 3 | 684 | 0 | 6/5/3/4/12 | 2 | horror_sealed, scourge | The Unavenged of Kogrank |
| 131 | `last_refuge` | 3 | 1126 | 0 | 7/4/3/3/7 | 2 | scourge, dominion | The Last Days of Vievedell |
| 132 | `last_refuge` | 3 | 1121 | 0 | 10/7/5/3/7 | 4 | long_war, dominion, scourge | The Last Hearth of Humans |
| 133 | `scourge` | 3 | 550 | 0 | 6/5/2/5/11 | 1 | - | The Terror of the Mire of Graak |
| 134 | `scourge` | 3 | 741 | 0 | 7/5/4/3/12 | 3 | horror_sealed | The Terror of the Barrows of Usurper's Hurst |
| 135 | `scourge` | 3 | 594 | 0 | 7/4/3/4/12 | 2 | hidden_faith | Bonbron Stonehand, Scourge of the Circle of Vaeflie |
| 136 | `scourge` | 3 | 465 | 0 | 4/2/2/2/6 | 1 | horror_sealed | The Terror of the Howes of the Grim Wood |
| 137 | `scourge` | 3 | 650 | 0 | 7/5/4/3/9 | 3 | horror_awake | Liendmo the Black, Scourge of the Kingdom of Huldsord |
| 138 | `dark_relic` | 2 | 897 | 0 | 7/5/8/3/10 | 5 | horror_awake, scourge | The Shadow of the Black Sword of Gox-Guzz |
| 139 | `dark_relic` | 1 | 779 | 0 | 3/2/5/3/5 | 2 | scourge | The Shadow of the Black Shield of Sleezz |
| 140 | `horror_awake` | 3 | 1120 | 0 | 8/4/2/3/8 | 1 | fallen_realm, last_refuge, scourge | The Dark under the Warrens of Kourthond |
| 141 | `scourge` | 3 | 655 | 0 | 7/5/4/3/12 | 3 | dominion, horror_sealed | The Skrak Brood, Scourge of the Court of Loroth |
| 142 | `horror_sealed` | 2 | 530 | 0 | 4/2/3/3/3 | 2 | last_refuge, scourge | The Sleeper of the Coils of Drurnbru |
| 143 | `dominion` | 1 | 653 | 0 | 7/3/3/4/12 | 3 | scourge | The Dominion of Bidbir |
| 144 | `dominion` | 1 | 895 | 0 | 9/7/9/4/12 | 9 | dark_relic, scourge | The Yoke of the Slogneenk Mob |
| 145 | `last_refuge` | 3 | 1196 | 0 | 9/4/3/4/9 | 2 | horror_sealed | The Last Days of Naenasdell |
| 146 | `fallen_realm` | 3 | 824 | 0 | 7/5/7/3/12 | 5 | scourge | The Unavenged of Grob Hole |
| 147 | `fallen_realm` | 3 | 924 | 0 | 11/7/8/5/12 | 6 | hidden_faith, scourge | The Ashes of Drabdrork |
| 148 | `horror_awake` | 3 | 1040 | 0 | 6/3/2/4/6 | 1 | scourge | Drimm Stonegnawer Unbound |
| 149 | `fallen_realm` | 3 | 769 | 0 | 6/4/3/3/12 | 2 | scourge, horror_sealed | The Fall of the House of Iescaell |
| 150 | `scourge` | 3 | 844 | 0 | 7/4/3/3/12 | 2 | long_war | The Terror of Thork's Wallow |
| 151 | `fallen_realm` | 3 | 1005 | 0 | 11/6/7/4/12 | 6 | horror_sealed, scourge | The Ashes of Skrink |
| 152 | `last_refuge` | 3 | 1066 | 0 | 9/6/3/4/4 | 2 | blighted_land, scourge | The Last Hearth of Faeries |
| 153 | `last_refuge` | 3 | 974 | 0 | 7/6/3/4/3 | 2 | dark_relic | The Last Hearth of Humans |
| 154 | `horror_awake` | 3 | 1290 | 0 | 11/6/3/5/12 | 2 | scourge | Grourdor the Deep-Coiled Unbound |
| 155 | `last_refuge` | 3 | 994 | 0 | 8/4/4/3/11 | 3 | scourge | The Twilight of Elves |
| 156 | `dominion` | 1 | 711 | 0 | 7/5/4/3/7 | 4 | horror_sealed, scourge | The Yoke of the Warrens of Gnax |
| 157 | `scourge` | 1 | 442 | 0 | 6/6/4/3/11 | 3 | - | The Screamers of Drot, Scourge of the Morgra Throne |
| 158 | `horror_awake` | 3 | 1254 | 0 | 9/6/4/5/12 | 3 | scourge, horror_sealed | The Dark under the Coils of Dundthrod |
| 159 | `scourge` | 1 | 413 | 0 | 5/3/3/3/12 | 2 | horror_sealed | The Terror of the Pit of Uush'muuz |
| 160 | `dominion` | 1 | 512 | 0 | 3/2/2/3/3 | 2 | - | The Bound Crowns of Sildstordton |
| 161 | `fallen_realm` | 3 | 864 | 0 | 11/7/8/5/12 | 6 | dark_relic, scourge | The Unavenged of Skritskrat |
| 162 | `last_refuge` | 3 | 1094 | 0 | 8/6/4/3/5 | 3 | horror_sealed | The Last Days of A'krug |
| 163 | `fallen_realm` | 3 | 1004 | 0 | 9/5/8/3/12 | 6 | scourge, hidden_faith | The Fall of the Realm of Riethon |
| 164 | `hoard_regalia` | 1 | 1003 | 0 | 7/5/4/3/12 | 3 | dark_relic, scourge | The Hoard of Ash'shul's Wallow |
| 165 | `horror_sealed` | 2 | 630 | 0 | 7/4/4/5/3 | 3 | - | The Shut Gate of Gird's Delving |
| 166 | `fallen_realm` | 3 | 825 | 0 | 10/7/8/5/12 | 7 | dark_relic, scourge, hidden_faith | The Fall of the Drugnugg Horde |
| 167 | `hidden_faith` | 2 | 941 | 0 | 7/5/5/4/8 | 4 | horror_awake, scourge | The Starward Circle of Ag'shaakh in the Dark |
| 168 | `fallen_realm` | 3 | 964 | 0 | 8/6/9/3/12 | 7 | horror_sealed | The Ashes of Greeg Hole |
| 169 | `fallen_realm` | 3 | 1084 | 0 | 11/5/8/3/12 | 6 | scourge | The Unavenged of Kreez-Gazz |
| 170 | `hoard_regalia` | 1 | 981 | 0 | 8/4/4/4/12 | 3 | scourge | The Lost Crown of the Bux Horde |
| 171 | `hoard_regalia` | 1 | 905 | 0 | 7/3/4/3/12 | 3 | dark_relic, hidden_faith, scourge | The Hoard of Gox's Hollow |
| 172 | `horror_awake` | 3 | 1120 | 0 | 7/2/3/4/10 | 2 | fallen_realm, scourge | Dairkgrom Unbound |
| 173 | `last_refuge` | 3 | 932 | 0 | 9/5/3/4/7 | 2 | horror_awake, scourge | The Last Hearth of Elves |
| 174 | `last_refuge` | 3 | 1267 | 0 | 9/6/5/4/12 | 4 | fallen_realm, long_war, scourge | The Last Days of Vollsie |
| 175 | `scourge` | 3 | 769 | 0 | 7/5/3/5/12 | 2 | hidden_faith, horror_sealed | Leglonie the Gold-Eyed, Scourge of the Nuk Horde |
| 176 | `long_war` | 1 | 956 | 0 | 10/7/5/5/12 | 5 | scourge | The Long War of Clan Kruush and the Court of Rithal |
| 177 | `dark_relic` | 2 | 965 | 0 | 10/8/7/4/8 | 4 | hidden_faith, scourge | The Curse on the Court of Saca |
| 178 | `fallen_realm` | 3 | 744 | 0 | 7/5/9/5/12 | 6 | - | The Unavenged of Kruzzkaz |
| 179 | `dominion` | 1 | 900 | 0 | 8/8/7/4/12 | 7 | scourge, horror_sealed | The Dominion of Nabdragg |
| 180 | `last_refuge` | 3 | 1037 | 0 | 8/6/5/4/10 | 4 | scourge | The Last Hearth of Elves |
| 181 | `dominion` | 1 | 855 | 0 | 8/6/4/4/12 | 4 | scourge, blighted_land, horror_sealed | The Yoke of the Hold of Nummdrok |
| 182 | `dark_relic` | 1 | 895 | 0 | 6/5/5/5/8 | 1 | scourge, fallen_realm, hidden_faith | The Curse on the Warrens of Kokrob |
| 183 | `hidden_faith` | 2 | 1207 | 0 | 9/6/7/5/12 | 6 | fallen_realm, dark_relic, scourge | The Hidden Fire of Nasnut |
| 184 | `scourge` | 3 | 546 | 0 | 4/2/2/4/11 | 1 | last_refuge | Gnox, Scourge of the Miaflaevee Ring |
| 185 | `dark_relic` | 1 | 944 | 0 | 5/5/5/3/8 | 2 | horror_awake, hidden_faith, scourge | The Bane of Nog Pit |
| 186 | `fallen_realm` | 3 | 1025 | 0 | 10/8/10/4/12 | 7 | scourge, hidden_faith | The Ashes of Bogg Pit |
| 187 | `dark_relic` | 2 | 856 | 0 | 6/4/6/3/7 | 3 | scourge | The Shadow of the Black Sword of Zok |
| 188 | `last_refuge` | 3 | 1047 | 0 | 10/8/4/5/12 | 3 | scourge | The Last Hearth of Elves |
| 189 | `scourge` | 1 | 666 | 0 | 6/4/2/4/12 | 1 | horror_sealed | The Terror of Azugkak's Wallow |
| 190 | `scourge` | 3 | 650 | 0 | 7/5/3/4/12 | 2 | - | Glirco the Pale, Scourge of the Warrens of Skrig |
| 191 | `dominion` | 1 | 581 | 0 | 6/3/3/4/9 | 3 | hidden_faith, scourge | The Yoke of the Drux-Zitch Mob |
| 192 | `long_war` | 1 | 1074 | 0 | 8/5/5/4/12 | 5 | last_refuge, fallen_realm, scourge | The War for the Forsaken Moor |
| 193 | `dominion` | 1 | 831 | 0 | 7/3/4/4/12 | 4 | scourge | The Bound Crowns of Skrax-Drox Pit |
| 194 | `horror_sealed` | 2 | 630 | 0 | 7/4/4/3/3 | 3 | scourge | The Seal on the Swarm Beneath Gamkaid |
| 195 | `fallen_realm` | 3 | 942 | 0 | 11/5/9/4/12 | 7 | dark_relic, hidden_faith | The Unavenged of Gnitchsnot |
| 196 | `last_refuge` | 3 | 1084 | 0 | 11/8/4/6/4 | 3 | fallen_realm, dark_relic, scourge | The Twilight of Orcs |
| 197 | `scourge` | 1 | 805 | 0 | 7/5/3/4/12 | 2 | - | The Terror of the Mire of Uramugush |
| 198 | `fallen_realm` | 3 | 743 | 0 | 9/5/7/4/12 | 6 | horror_sealed | The Unavenged of Bonank |
| 199 | `dominion` | 1 | 921 | 0 | 9/7/7/5/12 | 7 | last_refuge, scourge, horror_sealed | The Yoke of the Buslagg Mob |
