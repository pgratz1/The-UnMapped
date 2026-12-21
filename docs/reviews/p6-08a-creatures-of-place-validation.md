
## Sweep (r4)

Generator 0.57.0 (copy of the `linux-gcc-release` CLI), shipped data, `--threads 1`. Sets: A seeds 0 to 99 and B seeds 100 to 199 at 1024, X seeds 0 to 9 at 2048. No generation failed. Per-world rows, the script and `check-world` outputs are in `~/.cache/the-unmapped/out/p6-08a/sweep-r4/` (`rows-1024.jsonl`, `rows-2048.jsonl`, `row2.py`, `agg.py`, `cw/`, `gentimes.txt`). `check-world` (reference, `--tuning shipped`) ran on seeds 0 to 19 of A and on X seed 0: 21 worlds, 0 problems each. Not every invariant was recomputed on all 210 worlds (the census command needs the files, which were deleted after measuring); on every world the sweep itself checked invariants 6 (floor), 7 (friendly count, regions) and 8 (T26), and the mood and kind counts below.

Missed or not measured: **CT12 relic thrall** 29 of 200 worlds against 30 (the alternative "every world with a C5 or C6 row with an eligible place" was not measured; reported). **CT2** not done (no 0.56.0 binary; the build at the 0.56.0 path is 0.12.0). **CT7's second clause** (beast at h >= 450) not measured. The `CreatureIndex::load` and `LandMoodIndex::load` times were not measured. All else met.

| # | Bound | A | B | X | Result |
| --- | --- | --- | --- | --- | --- |
| CT1 | invariants hold | 20 worlds checked, 0 problems; 6, 7, 8 on all 100 | 6, 7, 8 on all 100 | seed 0 checked, 0 problems; 6, 7, 8 on all 10 | met (partial coverage, see above) |
| CT2 | identity | not done | | not done | not measured |
| CT3 | poorest at least 12 places, 6 kinds, 1 gentle, 1 or 2 friendly; floor at most 10% | min 29 / 14 kinds / 16 gentle; floor 0 worlds, no shortfall | min 25 (seed 121) / 14 / 12; floor 0, no shortfall | min 142 / 22 / 69 | met |
| CT4 | kinds median >= 12; every kind in >= 10 of 200; no kind above 105 per mille | median 20; max 102 (carrion crow) | median 19; max 97 | median 23; max 154 (carrion crow; no bound at 2048) | met; rarest kind relic thrall 29 of 200 |
| CT5 | eligible mines empty <= 350, lairs <= 350, occupied >= 520 | mines 101 (6/59), lairs 212 (139/653), occupied 546; all mines 736, all lairs 299 | 137 (11/80), 233 (144/617), 542; all 746, 317 | 58, 173, 526; all 676, 297 | met |
| CT6 | undead places <= 150 per mille; undead dungeons <= 300 of occupied | 147; 144 | 149; 145 | 173; 113 | met at 1024 (pooled 148 and 145) |
| CT7 | fit, reported | 65 successors, 30 with a prize or a height, rock or water filter | 73, 38 | 5, 1 | reported (all successors have a stored rule; second clause not measured) |
| CT8 | places median 40 to 160; wild 15 to 60; hearts 5 to 30 | 53; 18; 6 | 50; 18; 5 | 191 (3.6 to 3.8 times); 58; 16.5 | met |
| CT9 | 1 or 2 friendly everywhere; friendly floor <= 15%; each friendly kind 15 to 70% | 2 friendly in 100 of 100; floor 0; firebird 38, nymph 49, unicorn 58, stag 55 | 2 in 100; floor 0; firebird 32, nymph 53, unicorn 50, stag 65 | 2 in 10; firebird 4, nymph 6, unicorn 6, stag 4 of 10 | met (pooled firebird 35%, nymph 51%, unicorn 54%, stag 60%) |
| CT10 | cost | seed 0 at 1024: 27.8 s user, 160 MB peak, file 7.25 MB; the four tables 24 KB (6 pages; page granularity) | | seed 0 at 2048: 108.1 s user, 583 MB, file 27.0 MB; tables 36 KB | absolute values only (no 0.56.0 binary); table bounds (32 KB, 128 KB) met; load times not measured |
| CT11 | foci >= 35%, hallowed >= 50%, corrupted >= 50% | 43.0%; 91.1%; 56.4% | 43.2%; 89.3%; 57.9% | 46.4%; 75.0%; 54.7% | met |
| CT12 | unicorn, warden, thorn, hound, shade >= 40 of 200; thrall >= 30 | pooled: unicorn 108, warden 40, thorn 78, hound 89, shade 123, thrall 29 | (A + B) | | thrall missed by 1 (see above); the others met |
| CT13 | bats at most 12 | by data | | | met |
| MT1 | corrupted in every world; enchanted >= 90%; hallowed >= 60% | 100, 100, 100 | 100, 100, 99 | 10, 10, 10 | met |
| MT2 | covered any median <= 200, enchanted <= 150 | any 51.5, corrupted 3, enchanted 40, hallowed 1 | any 45, corrupted 2, enchanted 34.5, hallowed 1 | any 39.5, corrupted 5.5, enchanted 34 | met (largest single world: any 183, enchanted 181 in A, above 150 only as a maximum, not a median) |
| MT3 | at least 3 corrupted rows in every world | min 3 (seed 52); fewest rows overall 26 (seed 4) | min 3 (seed 113); fewest rows 26 (seed 121) | min 9 (seed 0) | met |
| MT4 | corrupt floor added in <= 10%; corrupted median >= 6 | floor 2 worlds; median 12.5 | 6 worlds; median 11 | 0; 25 | met. C8 to C15 (worlds, rows) pooled A+B: 8/13, 28/73, 198/873, 48/80, 175/449, 128/280, 88/236, 8/10 |

Corrupted rows are `land_mood.mood` 1; sources C8 to C15 are codes 19 to 26.

### L-18 / P-4 targets

| Target | A | B | X |
| --- | --- | --- | --- |
| (a) friendly places sharing a region (hard) | 0 | 0 | 0 |
| (b) worlds with two friendly places (at least 90%); with one | 100; 0 | 100; 0 | 10; 0 |
| (c) each friendly kind in 15 to 70% of default worlds | firebird 38, nymph 49, unicorn 58, stag 55 | 32, 53, 50, 65 | 40, 60, 60, 40 (of 10) |
| (d) worlds whose two T26 hooks share a giver | 0 | 0 | 0 |

All four met. Every world has exactly 2 T26 rows.

### Poorest worlds

| Set | fewest places | fewest kinds | fewest gentle | fewest mood rows | fewest corrupted |
| --- | --- | --- | --- | --- | --- |
| A | seed 25: 29 places, 17 kinds, 16 gentle, 70 moods, 4 corrupted | seed 56: 35 places, 14 kinds, 20 gentle, 28 moods, 3 corrupted | seed 94: 41 places, 20 kinds, 14 gentle | seed 4: 26 moods, 44 places, 5 corrupted | seed 52: 3 corrupted |
| B | seed 121: 25 places, 14 kinds, 12 gentle, 26 moods, 4 corrupted (also fewest kinds, gentle and moods) | | | | seed 113: 3 corrupted |
| X | seed 0: 142 places, 22 kinds, 69 gentle, 108 moods, 10 corrupted (also fewest corrupted at 9 rows in the total) | | | seed 3: 76 moods | seed 0 |

All had 2 friendly places.

### Hash-case witnesses (`world-hashes/linux-gcc-release-*.db`, 23 cases)

Eight cases are empty or pattern worlds with no creatures. The fifteen history worlds all hold two friendly places, a T26 hook, a dark mood source (C8 to C14) and, but for `hist-races-elf-orc-1024`, a heart place and a fae focus. A successor: 8 cases. A crossing: 13. A C1 core: 4 (`geo-seed-1-1024`, `p6-bridge-1024`, `p6-hooks-1024`, `p6-marks-1024`). A C15 row: 2 (`hist-races-elf-orc-1024`, `hist-span-2000-512`). A floor place: 1 (`hist-span-2000-512`). H1 and H3 places not determined (not cheap to tell from the tables), so whether a twenty-fourth case is wanted is open only for those two.
