# P5-11 calibration (artifacts; generator 0.31.0)

Engine `65843de` (branch `p5/11-calib`). Values in `game/data/` only, mirrored byte for byte into `worldgen/tests/data/geo` and `geo-small` (`history/artifacts.toml`, `history/pantheon.toml`). No C++ change, no golden re-recorded, no ctest run. Scripts and tables: `~/.cache/the-unmapped/out/p511-calib/` (`scripts/sweep.sh`, `m11.py`, `agg11.py`; tables `FA/`, `FB/`, `O*/table.txt`). Seven tuning sweeps on seeds 0-49 (t1 to t7) plus a no-artifact baseline (`occasions = []`); then A, B and the option sets with the final values. Bounds that count worlds are per 100 worlds (halve them for a 50-world tuning sweep).

## Values changed (old to new)

`history/artifacts.toml`
- occasion chances: war_declared.defender 60 to **180**, .attacker 30 to **100**, sacked 100 to 160, civ_conquered 200 to 320, succession_disputed 120 to **60**, hero_rose 150 to 240, settlement_overrun 150 to 240, deep_woken 400 to 640, divine_champion 500 to 800, cult_founded 300 to **130**.
- staff weight: 0 to 1000 on civ_conquered, succession_disputed, hero_rose, divine_champion, cult_founded; war_declared 200/100 to 150/150; sacked 200 to 300; overrun 300 (unchanged); deep_woken 400 to 500. A staff is only drawn when a caster with a tower is present, so a high weight costs nothing elsewhere.
- two new occasions (staff 1000 only, bearer realm): `tower_founded.civilization` 120 and `book_written.civilization` 40.
- `realm_rest_years` 50 to 30; `burial_permille` 300 to 150; `battle_take_permille` 500 to 850; `sack_take_permille` 700 to 1000; `capture_take_permille` 500 to 1000; `raid_take_permille` 30 to 800.
`history/pantheon.toml`: `cult_return_years` 400 to 1500; `cult_spread_permille` 20 to 6 (FU5: spreads per cult saturate at the number of reachable realms, so only the chance moves the median; cult_return_years alone did not).
Untouched: `forge_chance_permille`, `world_max` 40, all caps, claim values, the fifteen kind files, `smith_age_*`.

## Targets and guards (A = seeds 0-99, B = 100-199)

| Target | Bound | A | B |
| --- | --- | --- | --- |
| AR1 artifacts a world: median; max; worlds with one | 8-20; <=40; >=95 | 15; 38; 100 | 15; 40; 100 |
| AR2 smith-made; dwarven maker of those; commissions of those; casters; gods | >=45; >=30; >=10; >=5; >=5 % | 81.9; 44.0; 30.9; 10.6; 7.5 | 82.7; 43.8; 29.8; 10.8; 6.4 |
| AR3 changed hands | >=30% | 32.0 | 30.5 |
| AR4 lost at E: median; worlds with one | 2-8; >=80 | 3; 94 | 3; 94 |
| AR5 held by others, worlds | >=40 | 77 | 76 |
| AR6 recovered pooled | >=15 | 124 | 84 |
| AR7 wars citing an artifact | <=10% | 1.6 | 0.6 |
| **AR8 figures a world, max** | <=250 | **263** | **301** |
| FU4 battles under acts (reported) | - | 174 total, median 0 | 171, median 0 |
| FU5 cults with 6+ suppressions; median spreads per cult; max | <=2; <=4; <=12 | 0; 3; 12 | 0; 3; **18** |
| C1 wars median | 22-28 | 25.5 | 26 |
| G2 standing median; population median | >=81; >=205,000 | 86; 216,401 | 86; 206,338 |
| M4a / M4b | >=85; avg>=65, each>=60 | 97 / 77 | 95 / 81 |
| T16 per thousand | <=2 | 1.61 | 1.48 |
| T18 summary median (max) | <=750 | 675 (817) | 685.5 (884) |
| PN1 median; max | 8-25; <=60 | 13; 31 | 14; 29 |
| PN3 camps (good/neutral/evil) | >=80 | 100/98/89 | 100/98/89 |
| PN4 champion share (others 11-30%) | 5-45% | 6.6 | 5.9 |
| PN5 / PN6 / PN7 / PN8 | >=50% / <=20% / <=3% / <=3 | 68.9% / 9.9% / 0.41% / 2 | 73.3% / 8.6% / 0.48% / 2 |
| CU1 median; CU2; CU3; CU4; CU5 | 2-6; >=40%; >=50; 20-70; 10-50 | 3; 76.6%; 96; 38; 26 | 3; 79.6%; 97; 40; 23 |
| **CU6 prophets** | <=60% | **68.2** | **67.4** |
| FU1 / FU2 / FU3 | >=35% / <=8 / >=25% | 43.8% / 7 / 72% | 52.5% / 7.5 / 71.4% |
| AL1 formed; AL5 wars with ally; dwarves in alliance or trade | AL5 20-45; >=85% | 14; 29.8%; 90% | 15; 32.3%; 91% |
| DP1 / DP2 / DP3 | 40-90 / 25-55 / 30-65% | 41 / 51 / 64.1% | 52 / **61** / 47.5% |
| DP4 worlds; most | 15-40; <=4 | 18; **5** | 32; 4 |
| DP5 | <=8% | 0 of 144 | 0 of 158 |

No-artifact baseline on seeds 0-49 for comparison: CU6 67.9%, T16 1.13, T18 661 (max 757), figures max 156, population median 203,953 (under 205,000; with artifacts 216,401 on A).

## Option sets (seeds 0-19)

| Set | Result |
| --- | --- |
| `meddling` | acts median 21.5 (max 57); artifacts median 14 (max 40); AR3 28.8%; held-by-others 18 of 20 worlds; T16 0; standing median 77.5, population 196,827 (the set's own lower values, as P5-08) |
| `distant` | acts median 4.5; artifacts 13.5; AR3 31.8%; gods 1.9% of makings (few acts and cults); T16 2.11; figures max 271 |
| `--monster-pressure high` | artifacts 17.5 (max 38); wars 22; standing 74.5; T16 2.78 (2 repeated of 719); DP4 most unchanged from P5-08's high set |
| `--civs-per-race 4` | artifacts median 40 (every world at the cap; min 30); wars 95; summary median 972.5 (max 1,171; bound 1,100 on the median holds); figures max 447; T16 2.24 |
| `--event-intensity turbulent` | artifacts 17.5 (min 13, max 40); AR3 41.9%; summary median 697 (max 1,089); wars 35.5; figures max 513; dwarven share of smith-made 23.6%; T16 3.01 |

T16 on the small sets rests on 2 to 5 repeated battles; on 100 default worlds it is inside the bound.

## Misses

1. **AR8** (figures a world, max 250): 263 on A, 301 on B. Each artifact made by a smith raises a figure; the default median is 13 smiths, the worst worlds have 31 to 39 and make 38 to 40 artifacts. With no artifacts the same seeds had max 156 (50 seeds); with the first values 216. A lower `world_max` or chance scale would meet it but costs AR1's headroom and Paul's cap; the lead decides (median figures 100 to 102, unchanged in kind).
2. **CU6** prophets 68.2 and 67.4% (bound 60): a P5-08 miss (61 to 71% then), not caused by artifacts (baseline 67.9%).
3. **DP2** B 61 worlds with a waking (bound 55) and **DP4** A most 5 in a world (bound 4): history shifts with every data change (P5-08 had B 57/62 and A 4 to 7); DP1 A 41 is at the lower edge. Not levers of this stage.
4. **FU5** max spreads of one cult 18 on B (bound 12); the median (3) and the count of heavily suppressed cults (0) are met.
5. AR3 on B 30.5% and gods 6.4% are on the edge; AR3 under `meddling` 28.8%.

## Rules that still never fire, or nearly, for the engineer

Counted over 200 default worlds (summary level chronicle plus holding openers of sweeps A and B):
- Artifacts were not seen enough to judge: `artifact_lost` is rare (33 and 37 events) because the take chances of battle, sack and capture are 850 to 1000; a 'lost on the field' is now about one battle in seven. Lost things come mostly from burial (139, 155) and hoards (88, 92).
- Rules that fired in 100 worlds each: M1 pick-up by a new general (866, 881), M2 return to the realm on a bearer's death (805, 770) and burial (139, 155), M5 hunt recoveries (116, 71), M6 (`monster_died` to a lost state, 5 and 3), M7 raids (28 in the summary lines), M13 (`war_won` and `peace`, 39 summary lines), M14 (suppressed temple, 1 to 5), the staff enshrined at its maker's death (135 and 138 with the final values; it never fired at the engine's first values because no staff was made: casters were 1.3% of makings).
- Not separable from the data kept: M11 and M12 (`how` 4, the fall of a realm): no `artifact_taken` or `artifact_lost` with a `civ_ended` cause line was seen in the summaries (companion lines are not printed at summary). A `check-world` count is needed.
- **Suspected defect (casters)**: the 5% target needed new occasions (`tower_founded`, `book_written`) and staff weight 1000 on many rows; with the spec's starting rows a staff needs a living caster with an open tower at the occasion, and that was 1% of makings. If the engineer wants staffs from the shipped rows, the staff test should not need the tower.
- The cult-spread count saturates at the number of reachable realms (median 5 of 6 at the old values), so `cult_return_years` has no effect on the median; probably intended.

## Chronicle lines (summary level, seeds 0 to 199)

- `3222 e162 artifact_made/45: In answer to the coming of war, Gaskox forged the Black Helm of Drork, a helm, for the Baskeeb Mob.`
- `4218 e296 artifact_made/45: Siatowhie the Learned wrought Shienglo, a staff, for the Twiwhiwae Ring.`
- `2519 e105 artifact_made/45: In answer to a cult founded, Ithaglir the Lamp of the Wise bestowed the Reliquary of Emisa, a reliquary, upon the House of Nife.`
- `5939 e747 artifact_taken/40: After the sack of a city, the Krurz Horde took Drurdaird, a shield of deep iron, from the Duchy of Cear.`
- `5560 e353 artifact_taken/40: After the fall of its bearer, the Mard League took the Black Hauberk of Snutch, a hauberk, from the Skoskrug Mob.`
- `5625 e468 artifact_lost/35: After the fall of its bearer, Gnogriz, a shield, was lost to the Nagrunk Horde in Larkdown.`
- `5692 e969 artifact_hoarded/50: After a raid, Mossback Zeet carried Kukh's Hammer, a hammer, off from the Zamuguk Horde to its hoard.`
- `5943 e921 artifact_hoarded/50: After the fall of a hold, Drir the Deep-Coiled carried Tummtourk, a sword of deep iron, off from the Griligair Throne to its hoard.`
- `5789 e654 artifact_recovered/50: After a war won, the Baskeeb Mob recovered Nagnab, a helm, from the House of Nife.`
- `5703 e987 artifact_recovered/50: After the slaying of its keeper, the Zamuguk Horde recovered Kukh's Hammer, a hammer, from the hoard of Mossback Zeet.`

Reading notes: kind 116 (burial) is not a summary line; the 'lost' line names the field but not the bearer; the staff line has no cause clause (no occasion is cited for a tower-born making in the template's cause words, which reads well enough); the sack and capture lines dominate (405 and 248 of 745 summary takings), so one artifact passes between realms in a run of near-identical lines.

## Recalibration with corruption (r4)

Engine `572b6eb` (branch `p5/11-calib2`, spec r4, ruling L-28). Data only; `artifacts.toml` and one line of `report.toml` (cause words), mirrored byte for byte into `worldgen/tests/data/geo` and `geo-small`. No C++ change, no golden re-recorded, no ctest. Scripts and tables: `~/.cache/the-unmapped/out/p511-calib2/` (`scripts/sweep.sh`, `m12.py`, `agg12.py`; tables `t1`..`t7` (seeds 0-49), `FA`, `FB`, `Om Od Oh Oc Ot`). Six tuning sweeps (t2 to t7) after the untuned baseline t1. `exposed` is a proxy (a world with a realm-kept evil holding, a faith-exposed relic or a corrupted ruler), not the spec's exact CR0b.

### Values changed (old to new)

- Rows 13 and 14 `chance_permille`: `divine_bless` 600 to **1000**, `cult_adopted` 500 to **1000**. Alone this lifted evil artifacts from 19 to 23 of 50 worlds (t2): the pool is bounded by the evil gods' acts, as the engineer found.
- **Two new evil rows** (`god_camp = "evil"`, appended after row 14, so earlier draws are unchanged): `divine_curse.civilization` 300 and `divine_mark.civilization` 300, bearer realm, classes arms/armour/regalia. A data-only widening of the pool (the spec's L-27 would have reported a miss at rows 13 and 14 alone). `report.toml`: the cause words of `artifact_made` gain `divine_curse=a curse laid,divine_mark=a profane mark`. Lead's call whether these two rows are acceptable.
- `corrupt_permille` 150 to **80**, `corrupt_years` 25 to **55** (fewer periods per artifact: less clustering; max in a world 17 at 100/40, 10 at 70/40, 7 at 80/55).
- `corrupt_bearer_permille` 300 to **220**, `corrupt_bearer_years` 10 to **20**, `corrupt_sack_permille` 500 to **1000**.
- Untouched: `corrupt_camp_permille`, `corrupt_warlike_permille` (500; 650 gave 35 warlike to 14 grasping), the divine-champion row, all r1 values.

### Table, default 1024 worlds (A = seeds 0-99, B = 100-199)

| Target | Bound | A | B |
| --- | --- | --- | --- |
| CR0 worlds with an evil artifact | >=50 | 75 | 71 |
| CR0b exposed worlds (proxy) | >=35 | 74 | 71 |
| CR1 worlds with a corrupted ruler | 20-60 | 41 | 54 |
| CR2 corruptions a world: median; max | 0-2; <=8 | 0; 7 | 1; 7 |
| CR3 worlds with a war by a corrupted ruler; share of wars | >=10; <=8% | 10; 0.4% | 12; 0.4% |
| CR4 warlike / grasping | both occur | 49 / 56 | 59 / 72 |
| **BR1 worlds with a corrupted general or hero; max** | 10-40; <=4 | 18; 3 | **8**; 2 |
| **BR2 worlds with a sack citing one; share of sacks** | >=5; <=5% | **2**; 0.1% | **0**; 0.0% |
| AR1 artifacts: median; max; worlds with one | 8-20; <=40; >=95 | 16; 40; 100 | 18; 40; 100 |
| gods' share of artifacts | <=25% | 14.3 | 14.0 |
| AR2 smith-made; dwarven; commissions; casters; gods | >=45; >=30; >=10; >=5; >=5 | 76.2; 44.5; 32.6; 9.5; 14.3 | 76.6; 44.8; 30.6; 9.5; 14.0 |
| **AR3 changed hands** | >=30% | 30.4 | **28.0** |
| AR8 figures, max (lead's restatement) | <=320 | 274 | 238 |
| C1 wars median | 22-28 | 26 | 26 |
| G2 standing median; population median | >=81; >=205,000 | 85; 215,806 | 87; 210,758 |
| **T16 per thousand** | <=2 | **2.38** (9 of 3,780) | 0.75 |
| T18 summary median (max) | <=750 | 673 (816) | 688 (824) |
| M4a / M4b | >=85; avg>=65, each>=60 | 97 / 75 | 94 / 76 |
| **CU6 prophets** | <=70% pooled | 68.7 | 68.9 (pooled 68.8) |

Corrupted rulers a world, A: 59 worlds 0, 13 one, 13 two, 7 three, then 2, 1, 3, 2 at four, five, six, seven. B: 46 / 18 / 16 / 10 / 5 / 1 / 2 / 2. Dark gifts 50 and 54 (faith relics 20 and 29); rulers turned through a faith 5 and 1; heroes taking up an evil arm 10 and 8. The P5-06 exile and disputed-succession counts, FU/PN/CU/DP guards other than the above were not re-aggregated beyond the table printed by `agg11` (`FA/table.txt`, `FB/table.txt`); no line there changed class from the first calibration except T16 on A.

### Option sets (seeds 0-19)

| Set | Result |
| --- | --- |
| `meddling` | evil artifacts in 15 of 20 worlds; corrupted rulers in 11, median 1, max 9; bearers 4 worlds; wars 24; standing 82; population 199,477 (the set's own low value, as before); T16 0 |
| `distant` | evil artifacts in 4 of 20, corrupted rulers in 2 (3 each), no bearer: the pool follows the gods' acts, which this setting nearly removes; T16 3.27 on 917 battles (3 repeats); figures max 271 |
| `--monster-pressure high` | evil artifacts 13 worlds, rulers 4, bearers 3 (heroes); standing 77, population 188,115 (as P5-08's high set); wars 22 |
| `--civs-per-race 4` | evil artifacts 19 worlds, median 3, corrupted rulers median 5, max 19 (the cap of 8 is a default-world bound); wars 98.5; summary median 978; figures max 416 |
| `--event-intensity turbulent` | evil 15 worlds, rulers 12 (max 7), bearers 2; wars 33; summary median 720; figures max 470; T16 4.18 (7 repeats) |

### Misses, plainly

1. **BR2: sacks citing a corrupted general** 2 worlds on A, 0 on B (bound 5; 0.1% against 5% max). The sack term fires only when a corrupted general leads the conquering side: with 24 corrupted bearers in 100 worlds it is rare. `corrupt_sack_permille` is at its 1000 ceiling; the next lever is the number of bearers, which the data pulls against BR1's max of 4 and the clustering of rulers.
2. **BR1 on B**: 8 worlds (bound 10); A has 18. Pooled 13 of 100. Both samples are within the 4-per-world cap (max 3 and 2).
3. **AR3 on B** 28.0% (bound 30; A 30.4%).
4. **T16 on A** 2.38 per thousand (9 repeats of 3,780); B 0.75. Not touched by any value moved here (t1 1.20 and t6 1.73 on seeds 0-49 under similar data); history shifts with every data change.
5. CU6 68.8% pooled stays above 60% and under the 70% restatement (P5-08's miss, not a lever here).
6. CR1 on B 54 of 100 (bound 60) and CR3 on A exactly 10 are at their edges. CR0b is a proxy.
7. Option sets: `distant` has almost no pool (4 of 20); `meddling` and `high` populations are the sets' own lows.
8. Guard G2 and the ruler target did not pull against each other (standing median 85 and 87).

### Paths that still rarely fire

Per 200 default worlds: corrupted generals 28 against heroes 5 (the hero route needs a `hero_rose` while a kept evil arm is held; 18 heroes took up an evil arm, 5 were turned); rulers turned by a faith (relic enshrined at a temple whose cult the realm follows) 6, so 6.13 is a thin path; sacks citing a corruption 2; `artifact_made` by a profane mark 4 summary lines (curse laid 15, dark blessing 13); wars citing a corruption 12 and 12 in the two samples (6 are visible at summary level).

### Chronicle lines (summary level, seeds 0 to 199)

- `3732 e167 artifact_made/45: In answer to a dark blessing, Kurz'ugold the Red Banner bestowed Gnitgnunk, a hammer, upon the Warrens of Kozz.`
- `5943 e555 artifact_made/45: In answer to a curse laid, Dak'makh the Maker of Orcs bestowed the Helm of Reard, a helm, upon the Stird League.`
- `5570 e732 artifact_made/45: In answer to a profane mark, Gnokink the Maker of Goblins bestowed Iethles, a spear, upon the Court of Miena.`
- `5875 e589 artifact_made/45: In answer to a faith taken, Nislozz the Maker of Goblins bestowed the Chalice of Ashodcol, a chalice, upon the Kingdom of Ashur.`
- `4927 e431 artifact_corrupted/50: Geex-Kritch, a sword of Sneezz-Drik the Burner of Halls, turned the heart of the Gnankgeerk Mob under Kruslunk the Dark.`
- `5923 e838 bearer_corrupted/50: Gnizz-Slox's Spear, a spear of Uraamduush the Red Banner, turned the heart of Gnoggskoz the Butcher of the Warrens of Zagskig, who would put cities to the sword.`
- `4754 e572 war_declared/70: The Snoskrag Mob under Slub-Grux the Dark declared war on the Bik Horde over Nettlecombe. (Claimed since 4296.) [causes e516, e558]` (cites a corruption)
- A hero bearer line and a sack citing a corruption do not appear at summary level in these 200 worlds (the sack path fired in 2 worlds, see the stats), so none is quoted.

## Bearers made more common (Paul, 2026-11-28)

Data only (`artifacts.toml`, mirrored byte for byte into `worldgen/tests/data/geo` and `geo-small`); no C++ change, no golden re-recorded, no ctest. Scripts as before (`~/.cache/the-unmapped/out/p511-calib2/scripts/`), sweeps and tables in `~/.cache/the-unmapped/out/p511-calib3/` (`u1` to `u3` seeds 0-49, `FA`, `FB`).

### Values changed (old to new)

- `divine_curse` and `divine_mark` evil rows `chance_permille` 300 to **1000**.
- Class weights (arms / armour / regalia) of the four evil rows: bless 400/300/300 to **550/400/50**; curse 500/200/300 to **600/350/50**; mark 400/300/300 to **550/400/50** (regalia is never borne).
- `corrupt_bearer_years` 20 to **10**, `corrupt_bearer_permille` 220 to **450**.
- Tried and dropped: raising the two rows only to 800 with bearer 30 years/400 (u1: 8 of 50 worlds, little change); a second set of bless/curse/mark rows at 700 (u3: no change in evil artifacts, 41 of 50 worlds, median 2: the pool is bounded by the evil gods' acts, not by the row chances, which are now at 1000).

### Table, default 1024 worlds (A = seeds 0-99, B = 100-199)

| Target | Bound | A | B |
| --- | --- | --- | --- |
| **BR1 worlds with a corrupted general or hero; max** | 25-50; <=5 | 41; **12** | **52**; **8** |
| BR1 generals / heroes corrupted per 100 worlds | >=15 / >=15 | 86 / **13** | 98 / 17 |
| BR2 worlds with a sack citing one; share of sacks | >=5; <=5% | 13; 2.4% | 8; 1.3% |
| CR0 worlds with an evil artifact | >=50 | 83 | 84 |
| CR1 worlds with a corrupted ruler | 20-60 | 52 | 54 |
| **CR2 corruptions a world: median; max** | 0-2; <=8 | 1; **9** | 1; **11** |
| CR3 worlds with a war by a corrupted ruler; share of wars | >=10; <=8% | 12; 0.5% | 15; 0.6% |
| AR1 artifacts: median; max; worlds with one | 8-20; <=40; >=95 | 16; 40; 100 | 19; 40; 100 |
| gods' share of artifacts | <=25% | 16.3 | 17.8 |
| **AR3 changed hands** | >=30% | 30.4 | **26.8** |
| AR8 figures, max | <=320 | 274 | 227 |
| C1 wars median | 22-28 | 25.5 | 25.0 |
| G2 standing median; population median | >=81; >=205,000 | 85; 215,983 | 86.5; 208,324 |
| **T16 per thousand** | <=2 | **3.03** (12 of 3,964) | 1.04 |
| T18 summary median (max) | <=750 | 672.5 (827) | 686.5 (813) |
| M4a / M4b | >=85; avg>=65, each>=60 | 98 / 73 | 97 / 77 |
| CU6 prophets | <=70% pooled | 67.6 | 65.0 |

Heroes taking up an evil arm: 21 and 24 (corrupted 13 and 17). Dark gifts 38 and 43.

### Misses, plainly

1. **Corrupted heroes** 13 per 100 on A (bound 15; B 17). Only 21 to 24 heroes take up an evil arm in 100 worlds (M15 needs a hero risen while the realm keeps an evil arm or armour); at 450 per mille every period about half are corrupted. More would need more evil arms kept (see 5) or a rule change.
2. **Worlds with a bearer** 52 on B (bound 50; A 41). Max in one world **12** on A and **8** on B (bound 5): one realm with a kept evil arm appoints many generals, each drawn once. Data cannot cap it; a per-realm limit on corrupted bearers would be a rule.
3. **CR2 max** 9 and 11 (bound 8; before 7 and 7): more evil artifacts reach rulers too. CR1 stays 52 and 54.
4. **T16 on A** 3.03 per thousand (12 of 3,964); B 1.04. History moves with every data change; not a lever of this change. **AR3 on B** 26.8% (28.0% before; A 30.4%).
5. The pool of evil artifacts is bounded by the evil gods' acts (median 2 a world with all four rows at 1000 and a duplicate row set changing nothing); this is why the heroes cannot be raised by data alone. The rule that would have to change: let a realm's smith-made arms be turned evil (a new occasion kind), or add an evil-god act kind.

### Chronicle lines (summary level, seeds 0 to 199)

- A general: `4646 e353 bearer_corrupted/50: The Black Shield of Kuz, a shield of Drixsnozz the Burner of Halls, turned the heart of Skiz the Butcher of the Warrens of Slaz, who would put cities to the sword.`
- A general: `5954 e816 bearer_corrupted/50: The Black Hauberk of Krank-Slazz, a hauberk of Ark'krurk the Red Banner, turned the heart of Keegg the Butcher of the Zot Mob, who would put cities to the sword.`
- A hero: `5118 e373 bearer_corrupted/50: Snizz's Spear, a spear of Uum'ugark the Red Banner, turned the heart of Drankgrark the Forsworn of the Gritchkuz Horde, who forsook the realm for the wilds.`
- A hero: `5996 e809 bearer_corrupted/50: Urold's Sword, a sword of Uurk'kakh the Red Banner, turned the heart of Baak'bog the Forsworn of the Ghuugh Horde, who forsook the realm for the wilds.`
- A sack citing a corrupted general (seed 69, cause e1139): `5980 e1139 bearer_corrupted/50: The Black Spear of Zagg, a spear of Skrunk-Skik the Burner of Halls, turned the heart of Skuskreegg the Butcher of the Warrens of Keetgnok, who would put cities to the sword.` then `5980 e1142 sacked/75: The Warrens of Keetgnok sacked Sneekriz Pit of the Kudrax Mob; 376 died and 879 fled. [causes e1139, e1141]`
- A second sack: `5982 e1148 sacked/75: The Warrens of Keetgnok sacked Kogslib Pit of the Kudrax Mob; 612 died and 1,431 fled. [causes e1139, e1147]`

## P5-11a (calibration of casting out and citations, generator 0.32.0; Sonnet 5.5, 2026-11-29)

Data only: `game/data/history/artifacts.toml`. The fixture roots `worldgen/tests/data/geo` and `geo-small` were left alone (they carry the fields only so that the worlds load; the spec asks no mirror of calibrated values). Scripts and sweeps: `~/.cache/the-unmapped/out/p511a-calib/` (`scripts/sweep.sh`, `m13.py`, `agg13.py`; tables in `sw/<tag>/table.txt`). Chains are counted as events 117 and 118 per artifact; CO1 is cast-outs over cast-outs plus 117 plus 118.

### Values changed (old to new)

- `cast_out_permille` {200, 200, 200} to **{150, 170, 400}**: CO1 was 28% at the start (n=50), so the lever was used only to lengthen chains (CO2: lengths 4 and 5 were absent) and to let heroes be tested enough for CO4.
- `corrupt_ruler_sack_permille` 300 to **1000** (its maximum), for CI2.

### Sweeps

1. s1 (seeds 0-49, starting values): CO1 28.2%, chains 24/8/7/0/0 (lengths 1,2,3,4,5+), 1 world with a ruler sack, CI1 11.5%.
2. s2 (0-49): cast_out 170 each, sack 800: CO1 25.0%, chains 26/7/6/2/0, CI1 12.1%.
3. s3 (0-49): cast_out {150, 170, 400}, sack 1000: identical to s2 (keyed draws: few tests fall between the old and new values).
4. A (0-99), B (100-199): final values. 3 sweeps on seeds 0-49, then A and B once; the cap of 6 was not reached.

### Table (A = seeds 0-99, B = 100-199)

| Target | Bound | A | B | Result |
| --- | --- | --- | --- | --- |
| CO1 share cast out | 20-40% each | 23.4% | 21.2% | pass |
| CO2 chain lengths 1/2/3/4/5+ (A+B) | each of 1-4 >= 3, 5+ >= 1 | 59/19/13/4/1 | 67/29/11/5/3 | pass (pooled 126/48/24/9/4) |
| CO3 after corruption; none earlier | >= 5 each; >= 1 | 22; 26 | 20; 32 | pass |
| CO4 roles ruler/general/hero | all three on A+B | 24/20/4 | 31/12/9 | pass |
| CO5 worlds with a 119 | >= 15 each | 29 | 36 | pass |
| **CI1 corruptions cited** | >= 30% | **16.6%** | **7.8%** | **miss** |
| **CI2 worlds with a ruler-corruption sack** | >= 5 each | **3** | **0** | **miss** |
| CI2 sacks citing any corruption | <= 8% pooled | 1.7% | 0.7% | pass |
| CB1 worlds with a corrupted bearer | 25-55 | 26 | 38 | pass |
| CB2 max in a world; corrupted heroes per 100 worlds | <= 12; >= 10 | 6; 7 | 7; 6 | max pass, **heroes miss** |
| CR1 worlds with a corrupted ruler; max in a world | 20-60; <= 12 | 46; 7 | 48; 9 | pass |
| AR1 median; max | 8-20; <= 40 | 16; 40 | 19; 40 | pass |
| AR3 changed hands | >= 26% | 29.6 | 28.0 | pass |
| AR4 median | 2-8 | 3 | 3.5 | pass |
| AR8 figures max | <= 320 | 299 | 263 | pass |
| C1 wars median | 22-28 | 26 | 25 | pass |
| G2 standing; population | >= 81; >= 205,000 | 84; 218,100 | 86; 208,324 | pass |
| M4a / M4b | >= 85; avg >= 65, each >= 60 | 97 / 76 | 98 / 77 | pass |
| CU6 prophets | <= 70% pooled | 67.4 | 67.0 | pass |
| **T16 per thousand** | <= 2 | **2.56** (10 of 3,899) | 1.23 | **A miss**; pooled 1.88 (pass) |
| T18 summary median | <= 750 | 674.5 | 687.5 | pass |

Not measured: FG11, PN and the timing guard (no engine change; the epithet count and timing are the engineer's).

### Misses, plainly

1. **CI1 and CI2.** Sack permille is at its maximum (1000), and raising it from 300 to 1000 moved the count of ruler-sack worlds only from 1 in 50 to 2 in 50. A sack by a corrupted ruler is rare because corrupted rulers are in 46-48 worlds of 100 and few sack in their term; the citation share is bounded by that, not by the term. Tried: 300, 800, 1000. Not tried, outside this stage's order: raising `corrupt_permille` (CR1 is already 46-48 against 60) or a rule change (for example counting the citation in the siege's causes of every war of a corrupted ruler's realm).
2. **Corrupted heroes** 7 and 6 per 100 worlds (bound >= 10). Heroes that take up an evil arm are the limit (19 and 23 per 100); casting out now tests them at 400. Needs a rule change as in the P5-11 review, or the bound restated.
3. **T16 on A** 2.56 (pooled 1.88, B 1.23). The lever of 15.3 step 1 (q toward 40%) would shorten chains and cost CO2, which has little margin (5+ in 4 artifacts), so it was not tried; it is the lead's call whether to restate T16 as pooled.

## P5-11b (calibration of the dark deed, generator 0.33.0; Sonnet 5.5, 2026-11-30)

Data only: `deed_weight_warlike` and `deed_weight_grasping` in `game/data/history/artifacts.toml`, copied byte for byte to `worldgen/tests/data/geo` and `geo-small` (the other fixture roots keep their own values). `deed_betray_grudge`, `cast_repeat_permille` and `cast_repeat_max_permille` stay at 150, 100, 300 (CO1 was already inside 20 to 40%). Scripts and tables: `~/.cache/the-unmapped/out/p511b-calib/` (`scripts/run.sh`, `agg14.py`, `sw/<tag>/t14.txt`). Plain `generate` on 1024 worlds (no replay tool exists). The suppression, exile and betray weights only matter when the deed is possible, so the lever for DD2 was the weight itself.

### Values changed (old to new)

- warlike: war 500 to 400, claim 250 to 300, betray 100 to 10, expel 100 to 150, suppress 0 to 100, exile 100 to 1000, tyranny 50 to 30.
- grasping: war 0, claim 100 (same), betray 300 to 20, expel 200 to 250, suppress 200 to 600, exile 150 to 1000, tyranny 50 to 30.

### Sweeps (seeds 0 to 49; betrayals = betrayed over lapsed + broken + betrayed + ended with realm)

0. base (all weights 0, no deeds): CI1 71.9%, betrayals 19.6%, T16 2.20, wars median 26, standing 87.
1. s1 (starting weights): 44 deeds, tyranny 11%, exile 0, suppress 2, betrayals 24.5% (17 deed betrayals).
2. s2 (new warlike/grasping with betray 30/60): 42 deeds, exile 3, suppress 4, betrayals 21.8%.
3. s3 (betray 10/20, final): 44 deeds (war 5, claim 11, betray 6, expel 9, suppress 5, exile 3, tyranny 5), CI1 82.0%, betrayals 21.3%.
4. A and B in full once (3 sweeps and the baseline on seeds 0 to 49, the cap of 6 not reached).

### Table (A = 0 to 99, B = 100 to 199)

| Target | Bound | A | B | Result |
| --- | --- | --- | --- | --- |
| CI1 | >= 60% pooled, >= 50% each | 76.9% | 67.4% (pooled 71.5%) | met |
| DD1 non-tyranny | >= 70% pooled | 91.2% | 85.0% (87.7%) | met |
| DD2 worlds per deed war/claim/betray/expel/suppress/exile (A+B) | each >= 3 | 9/60/19/26/24/5 | | met |
| DD2 tyranny | <= 30% each | 8.8% | 15.0% | met |
| DD4 deed wars of declarations | <= 12% | 0.2% pooled (9 of 5,637) | | met |
| Deeds by kind (A / B) | | war 5/4, claim 36/50, betray 8/12, expel 18/13, suppress 13/14, exile 3/3, tyranny 8/17 | | |
| DD3 (no bound) | | beyond deed 78, deed wars fought 3, claims pursued 19 | 102, 2, 22 | |
| wars median | 23 to 28 | 25.5 | 25.0 | met |
| T16 per thousand | <= 2 pooled | 2.53 | 0.51 (1.52) | met |
| standing median | >= 81 | 85.0 | 86.5 | met |
| betrayals of ended alliances | <= 18% pooled | 18.7% | 17.5% (18.1%) | borderline: 18.1% by this script's denominator, whose baseline without deeds is 19.6%; the spec's reference script must decide |
| expulsions median | <= 3 | 1 | 2 | met |
| suppression worlds | 55 to 75 each | 34 | 46 | missed by this script's count (`cults_suppressed`); 13 of 50 with deeds off, so the miss is not the deeds' (the guard's own script counts differently) |
| figures max | <= 320 | 269 | 267 | met |
| CO1 | 20 to 40% | 29.9% | 26.7% | met |
| CO2 lengths 1/2/3/4/5+ (pooled) | 1 to 4 >= 3, 5+ >= 1 | 61/22/10/2/0 | 68/28/8/6/3 | met |
| living monster, lair on former settlement | >= 85; avg >= 65 | 96, 76 | 97, 77 | met |
| summary median | <= 700 | 681 | 681.5 | met |
| CR1 worlds with corrupted ruler | 20 to 60 | 46 | 48 | met |
| BR1 corrupted bearers most in a world | <= 4 (P5-11a accepted 12) | 7 | 6 | over the old bound, unchanged by deeds (not tuned) |
| AR3 changed hands | >= 30% | 31.8% | 28.4% | B under; P5-11a measured 30.4/26.8 |

### Misses

- Exile is rare: 6 deeds in 200 worlds (weight 1000 on both records, so it is chosen whenever it is possible). The condition (a living general or non-outlaw hero at the moment of the corruption) is seldom true; only a rule change (for example any ruler's living general of the last century, or a claimant) would raise it. DD2's floor of 3 worlds is met (5).
- War deeds are 9 in 200 worlds for the same reason (a claimed neighbour not yet at war); DD4 is met with room.
- Suppression-world count and betrayals share: see the table; both need the spec's reference script to confirm.
