# P6-09a new named monsters: validation

## Baseline at 0.60.0

Step 1 of spec `docs/specs/p6-09a-named-monsters.md` 20.2, 2026-12-24, on branch `p6/09a-named-monsters` at
3dd974bb (generator 0.60.0, schema 35, no engine change yet), preset `linux-gcc-release` (built in full from this
worktree, 461 targets). Nothing here is a pass or a fail: these are the figures that section 19 calls "base".

### Identity golden

`worldgen/tests/golden/p6-09a-identity.txt` (496 lines, LF): every `hash --detail` line of shipped seeds 0, 1 and 42
at 512 and 0 and 7 at 1024, 98 lines a world, recorded by `worldgen/tests/reference/p6_09a_identity.py`, which
refuses a `worldgen-cli` of any other version. Cross-check: every `shipped-0-1024` line of `p6-09d-identity.txt`
(recorded from 0.59.0, without the structure tables) is in the new file unchanged.

```
python3 -B worldgen/tests/reference/p6_09a_identity.py record --cli <0.60.0 worldgen-cli> --out <scratch> --keep
```

Section 16's I-2 also compares both history reports, which the golden does not hold (16 defines it as the detail
lines only). The five worlds and their 0.60.0 world report and history reports at both levels are kept beside a
copy of the 0.60.0 binary (paths below), so that step 5 can compare them.

### Base measurements (default 1024 worlds; A seeds 0 to 99, B 100 to 199)

One sweep, two worlds at a time, 1,434 s; 200 worlds, no abort. Measured by `tools/census/p6_09a_guards.py`, which
holds the definition of each row in its header and is meant to measure the stage's worlds the same way.

```
seq 0 199 | xargs -P 2 -I{} python3 -B tools/census/p6_09a_guards.py world --cli <cli> --data game/data --seed {} --dir <dir>
python3 -B tools/census/p6_09a_guards.py table --dir <dir>
```

| Quantity | A | B | pooled |
| --- | --- | --- | --- |
| worlds read (failed: 0) | 100 | 100 | 200 |
| generator, schema | 0.60.0 s35 | 0.60.0 s35 | 0.60.0 s35 |
| G-1 wars, median | 26.5 | 26 | 26 |
| G-2 standing settlements at E, median | 83 | 87 | 85.5 |
| G-2 standing settlements, fewest | 44 (seed 52) | 50 (seed 173) | 44 (seed 52) |
| G-3 population at E, median | 210764 | 225549.5 | 217558 |
| G-4 worlds with a living monster at E | 99 | 95 | 194 |
| G-5 monsters slain; by heroes; share | 552; 166; 30.1% | 536; 189; 35.3% | 1088; 355; 32.6% |
| G-6 holds lost in one world, most | 4 (seed 6) | 4 (seed 139) | 4 (seed 6) |
| G-7 worlds with an open lair on a former settlement at E | 78 | 80 | 158 |
| G-8 worlds with a dragon (rows) | 69 (70) | 64 (66) | 133 (136) |
| G-8 worlds with a giant (rows) | 53 (65) | 38 (49) | 91 (114) |
| G-8 worlds with a ogre (rows) | 84 (193) | 86 (182) | 170 (375) |
| G-8 worlds with a troll (rows) | 98 (307) | 95 (293) | 193 (600) |
| G-8 worlds with a undead (rows) | 88 (260) | 89 (238) | 177 (498) |
| G-8 worlds with a wyvern (rows) | 72 (147) | 82 (164) | 154 (311) |
| G-8 worlds with a ymrach (rows) | 26 (29) | 21 (25) | 47 (54) |
| G-8 worlds with a ysgarth (rows) | 26 (27) | 19 (23) | 45 (50) |
| G-8 worlds with a zhakul (rows) | 13 (13) | 13 (13) | 26 (26) |
| NM4 kinds of named monster in a world, median | 5 | 5 | 5 |
| NM4 kinds in a world, fewest | 1 (seed 69) | 2 (seed 128) | 1 (seed 69) |
| NM4 worlds with 0 kinds | 0 | 0 | 0 |
| NM4 worlds with 1 kinds | 1 | 0 | 1 |
| NM4 worlds with 2 kinds | 1 | 3 | 4 |
| NM4 worlds with 3 kinds | 4 | 6 | 10 |
| NM4 worlds with 4 or more kinds | 94 | 91 | 185 |
| G-9 monster rows per world, median | 11 | 10 | 11 |
| G-9 monster rows, most | 19 (seed 18) | 19 (seed 172) | 19 (seed 18) |
| G-9 raids per world, median | 61 | 52 | 55 |
| G-9 raids, most | 146 (seed 68) | 146 (seed 177) | 146 (seed 68) |
| G-10 battles; repeated; T16 per thousand | 3641; 8; 2.20 | 3368; 3; 0.89 | 7009; 11; 1.57 |
| G-11 largest bloc per mille, median | 398.5 | 409.5 | 404.5 |
| G-11 largest bloc, most | 637 (seed 93) | 660 (seed 105) | 660 (seed 105) |
| G-11 worlds with a bloc above 700 | 0 | 0 | 0 |
| G-11 years above 800, most | 0 | 0 | 0 |
| G-12 figures, median | 110.5 | 115 | 113 |
| G-12 figures, most | 277 (seed 73) | 278 (seed 196) | 278 (seed 196) |
| G-13 orders, median | 5 | 5 | 5 |
| G-13 orders, most | 12 (seed 23) | 12 (seed 196) | 12 (seed 23) |
| G-13 worlds with a hunt order | 50 | 55 | 105 |
| G-14 ghost places (endings 3, 4, 5), median | 3 | 3 | 3 |
| G-14 settlements fled (ending 6), median | 3 | 2 | 3 |
| G-14 free regions at E, median | 21 | 19 | 19 |
| G-14 overruns, median | 4 | 4 | 4 |
| G-14 overruns, most | 11 (seed 50) | 11 (seed 177) | 11 (seed 50) |
| G-15 summary lines, median | 728 | 722.5 | 726.5 |
| G-15 summary lines, most | 935 (seed 73) | 891 (seed 146) | 935 (seed 73) |
| 19.3 findables, fewest | 4 (seed 0) | 4 (seed 108) | 4 (seed 0) |
| 19.3 hooks, median | 26.5 | 25 | 25.5 |
| 19.3 hooks, fewest | 12 (seed 25) | 13 (seed 115) | 12 (seed 25) |
| 19.3 hook templates, fewest | 6 (seed 28) | 6 (seed 115) | 6 (seed 28) |
| 19.3 creature places, median | 53 | 50 | 50.5 |
| 19.3 creature places, fewest | 29 (seed 25) | 25 (seed 121) | 25 (seed 121) |
| 19.3 creature kinds placed, fewest | 14 (seed 56) | 14 (seed 121) | 14 (seed 56) |
| 19.3 worlds with 1 / 2 friendly places | 0 / 100 | 0 / 100 | 0 / 200 |
| 19.3 worlds whose friendly places share a region | 0 | 0 | 0 |
| 19.3 corrupted mood rows, median | 12.5 | 11 | 12 |
| 19.3 corrupted mood rows, fewest | 3 (seed 52) | 3 (seed 113) | 3 (seed 52) |
| 19.3 worlds with 3 / 2 / 1 / 0 great dungeons | 100 / 0 / 0 / 0 | 94 / 4 / 2 / 0 | 194 / 4 / 2 / 0 |
| 19.3 roads untraced (sum), trails untraced (sum) | 0, 773 | 0, 769 | 0, 1542 |
| 19.3 governing building missed, great building missed, dwelling missed (sums) | 0, 0, 4 | 0, 0, 5 | 0, 0, 9 |
| 19.3 structures per world, median | 160 | 175 | 169 |
| 19.3 hold_floored (sum) | 0 | 0 | 0 |
| 19.3 dungeons, median | 31 | 29 | 31 |
| 19.3 dungeons with content, pooled share | 64.4% | 63.6% | 64.0% |
| 19.3 dens (sum) | 52 | 57 | 109 |
| 19.3 dens with inhabitant type 0 (sum) | 0 | 1 | 1 |
| 19.3 dens with inhabitant type 6 (sum) | 16 | 18 | 34 |
| 19.3 dens with inhabitant type 7 (sum) | 36 | 38 | 74 |
| 19.3 creature places of hydra: sum (worlds) | 34 (29) | 26 (22) | 60 (51) |
| 19.3 creature places of griffin: sum (worlds) | 252 (97) | 210 (94) | 462 (191) |
| 19.3 creature places of fen_hag: sum (worlds) | 96 (63) | 105 (74) | 201 (137) |
| 19.3 creature places of lake_serpent: sum (worlds) | 83 (60) | 81 (57) | 164 (117) |
| 19.3 kin_removed | absent | absent | absent |
| 19.4 world file bytes, median | 7446528 | 7460864 | 7454720 |
| 19.4 world file bytes, most | 8114176 (seed 73) | 8159232 (seed 103) | 8159232 (seed 103) |
| generate processor seconds under the sweep's load, median | 27.51 | 27.41 | 27.445 |

Readings of the table:

- **NM4 at base** (nine old kinds): median 5 kinds a world; 15 of 200 worlds are below the floor of 4 that the
  stage must reach. Poorest: seed 69 (one kind), then seeds with two kinds (one in A, three in B).
- **G-8 base shares** (worlds of 200): dragon 133, giant 91, ogre 170, troll 193, undead 177, wyvern 154, ymrach 47,
  ysgarth 45, zhakul 26. The bound of 85% of base is then 113, 77, 144, 164, 150, 131, 40, 38 and 22 worlds.
- **G-13**: the orders' median is 5 at base (the stage record said 4), at the top of the guard's band of 3 to 5.
- **G-10**: T16 is 2.20 per thousand on A alone and 1.57 pooled (bound 2 pooled).
- **G-4**: 194 worlds (bound 190). **G-7**: 78 and 80 worlds.
- **G-9**: the raid bound of 140% of base at the median is 77 raids (base 55).
- **G-15**: the summary bound is 756.5 lines (base 726.5).
- `trails_untraced` counts trails, which may go untraced by rule; no road is untraced. `dwelling_missed` 9 in 200
  worlds is as built at 0.60.0, reported.

Not measured here:

- NM1 to NM3 and NM5 to NM9, `monster_floor`, `wastings_laid`, `monsters_moved`, `creatures.kin_removed`: they exist
  only after the stage.
- RH7 and RH12 to RH17: their 0.60.0 figures on the same 200 seeds are in `docs/specs/p6-09d-richer-holds.md`
  (the r4 measurement table); not repeated, since they need the structures reference over every world.
- Whether a world's first great dungeon came from the fallback: the tables do not say (the P6-09 reference's census
  does); the 2 worlds of B with one great dungeon are the candidates.
- G-16's other sets (512, `civs4`, `turbulent`, monster pressure, 2048): a guard on the stage, no base.

### Cost (19.4), seed 42 at 1024, quiet machine, three runs

| Command | Processor time (user) | Wall |
| --- | --- | --- |
| `generate` | 27.32, 27.38, 27.35 s (system 0.15 s) | 10.9 s |
| `report --history --level full` | 0.05 s | 0.06 s |
| `report --history --level summary` | 0.04 s | 0.05 s |
| `report` (world) | 1.07 s | 1.2 s |

World file: seed 42 is 7,593,984 bytes; the median of the 200 is 7,454,720 bytes, so the bound of +16 KB at the
median is 7,471,104 bytes.

### Kept output

Under `~/.cache/the-unmapped/out/p6-09a/base/`:

- `worldgen-cli-0.60.0`: the binary every figure here came from.
- `identity/`: the five worlds of the golden, each with `.report.txt`, `.history.summary.txt` and `.history.full.txt`.
- `worlds/<seed>.json` (the per-world line), `<seed>.report.txt` (world report) and `<seed>.stats.txt` (the `[stats]`
  block of the full history report) for seeds 0 to 199; the 200 world files were deleted (section 19 does not need
  them: the stage's worlds are new histories).
- `base-table.md`, `cost.txt`, `sweep.sh`, the build logs.

## Merge-gate run, stopped early (2026-12-25, head caa2a214, generator 0.61.0)

The lead stopped this run after steps 1 and 2: the world critic found rule defects that are fixed in this stage, so
world bytes move again. **No pin was recorded, no suite, hash comparison or sweep was run.** Only `linux-gcc-release`
is built (up to date at caa2a214, 0 warnings); the `linux-clang-release` build was interrupted at 318 of 677 targets.

### Step 1: L-A16, the 0.60.0 report hashes in the identity golden

`worldgen/tests/golden/p6-09a-identity.txt` gains 17 comment lines: two of header and fifteen
`# report <case> <world|history-summary|history-full> <sha256>`, the SHA-256 of the three 0.60.0 reports of each of
the five identity worlds. They are comments because the identity tests count the detail lines
(`history_monsters_p609a_control_test.cpp` `ko == kn` and `now.size() == old.size()`, `cli_monsters_p609a_test.cpp`
likewise) and both parsers skip `#` lines. No detail line changed (the diff is 17 added lines). The recorder
`p6_09a_identity.py` writes the lines itself and gained `--data`, since `game/data` is no longer that of 0.60.0:

```
git archive 3dd974bb game/data | tar -x -C <scratch>
python3 -B worldgen/tests/reference/p6_09a_identity.py record --cli ~/.cache/the-unmapped/out/p6-09a/base/worldgen-cli-0.60.0 --out <scratch>/id --data <scratch>/game/data
```

The fifteen hashes equal `sha256sum` of the kept files under `~/.cache/the-unmapped/out/p6-09a/base/identity/`.
Not run after the edit: the two test entries that read the file (no suite was run).

### Step 2: hash case `p6-named-1024` (provisional: the seed must be chosen again after the rule round)

From the 200 per-world lines of the fix round (`~/.cache/the-unmapped/out/p6-09a/calib/fix200/<seed>.json`, key
`nm`). **No seed of 0 to 199 holds all seven witnesses** (four kinds, a move, a maiming, a wasting); 12 worlds hold
all four kinds. Eight seeds hold six: 7 and 12 (no maiming), 43, 47, 97 and 138 (no lake serpent), 162 and 164 (no
move). 12 and 138 are cases already, 7 is pinned table by table in `p6-09a-history.txt`, and 164 holds more than 162
(two griffins, two maimings, twelve serpent raids, three new-kind monsters alive at E). Candidate: **seed 164**,
missing a move (149), which `fa-guilds-renegade-1024` and `fa-orders-exile-1024` hold. Added to
`tools/ci/world-hashes.sh` (24 cases) and `docs/build-and-test.md`; no line in `p3-worlds.txt` yet, so `expect`
fails on this case until step 10. The rule round changes histories: repeat the scan on the new 200 worlds and
correct the seed and the comment in the script before any pin is recorded.

The existing cases with a default world at 1024, from the same lines (rows of each kind; counts of events):

| Case (default seed at 1024) | griffin | hag | hydra | lake serpent | 149 (moves) | `maimed` 51 | 48 with `curse` | floor |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `geo-seed-1-1024` (1) | 0 | 2 | 0 | 0 | 0 | 0 | 1 | 0 |
| `fa-faith-corruption-1024` (105) | 1 | 0 | 1 | 0 | 0 | 0 | 0 | 0 |
| `fa-guilds-renegade-1024` (12) | 4 | 1 | 1 | 1 | 1 | 0 | 6 | 0 |
| `fa-orders-exile-1024` (138) | 4 | 1 | 1 | 0 | 3 | 1 | 4 | 0 |
| `p6-bridge-1024` (57) | 2 | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| `p6-hooks-1024` (85) | 1 | 2 | 1 | 1 | 0 | 0 | 14 | 0 |
| `p6-marks-1024` (68) | 1 | 1 | 0 | 0 | 1 | 0 | 0 | 0 |
| `p6-sea-1024` (63) | 0 | 1 | 0 | 0 | 0 | 0 | 5 | 0 |
| `p6-named-1024` (164) | 2 | 1 | 1 | 1 | 0 | 2 | 1 | 0 |

No case holds a floor appearance. Not measured (their settings are not in the sweep; the run was stopped before the
cases were generated): `hist-dense-1024`, `hist-races-elf-orc-1024`, `hist-span-2000-512`, `p5-monsters-high-1024`
and the three `geo-*-512` cases; the eight `empty-*` and `pattern-*` cases have no history.

### Not done (steps 3 to 9)

The five-preset build, `world-hashes.sh local` and `expect`, the pins of step 10, the default and slow suites, the
gdext entries, `check-world` of the derivation references on the kept 0.61.0 worlds (L-A42 (c), L-A46; the kept
world files predate e74b6d24 and need regenerating in any case), the sample world, the spec-19 re-measurements.

## Merge gate at the final values (2026-12-25/26, part 1: hash case, pins, suites)

Branch `p6/09a-named-monsters`, engine and data as at 26d329ec (the head moved to 10889e40 during the run: documents
only). Generator 0.61.0, schema 36. Scripts and logs: `~/.cache/the-unmapped/out/p6-09a/val2/` (`build-and-hash.sh`,
`suites.sh`, `r2.sh`; `world-hashes/` holds the 120 generated worlds and their texts; `r1/`, `r2/` the suite logs).
Not in this part: slow suites, `check-world` sweeps, the sample world, the RH and G-16 re-measurement, MSVC (CI).

### The hash case `p6-named-1024`: seed 6 (was 164, provisional)

From the kept 200-world sweep at the final values (`calib3/final/extra.txt`, `meas.json`, `<seed>.json` key `nm`;
last engine or data change 672e6fd1, which is that sweep's state). **No seed of 0 to 199 holds all seven witnesses**
(four kinds, a move, a maiming, a wasting). Missing exactly one: 6, 19, 92, 162, 163, 164 (no move of a new kind; 92
with an idle serpent), 7 and 12 (no maiming, idle serpent), 26, 47, 138 (no lake serpent). The lowest seed with six
is **6**, and all four of its kinds act. `tools/ci/world-hashes.sh` and `docs/build-and-test.md` name seed 6.

Witnesses of every case with a history, measured on the generated case worlds
(`tools/census/p6_09a_guards.py nm --db val2/world-hashes/linux-gcc-release-<case>.db`):

| Case | griffin | hag | hydra | lake serpent | moves (149) | `maimed` 51 | wastings (48 with `curse`) | floor | raids of new kinds | serpent raids |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `geo-phrase-512` | 1 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 7 | 0 |
| `geo-seed-0-512` | 1 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | 28 | 0 |
| `geo-seed-1-1024` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 1 | 16 | 0 |
| `geo-seed-42-512` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `fa-faith-corruption-1024` (105) | 1 | 1 | 1 | 0 | 0 | 0 | 1 | 0 | 14 | 0 |
| `fa-guilds-renegade-1024` (12) | 4 | 1 | 1 | 1 | 1 | 0 | 3 | 0 | 29 | 0 |
| `fa-orders-exile-1024` (138) | 4 | 1 | 1 | 0 | 3 | 1 | 2 | 0 | 39 | 0 |
| `hist-dense-1024` | 1 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 11 | 0 |
| `hist-races-elf-orc-1024` | 1 | 1 | 1 | 0 | 0 | 1 | 1 | 0 | 10 | 0 |
| `hist-span-2000-512` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 1 | 6 | 0 |
| `p5-monsters-high-1024` | 4 | 2 | 1 | 1 | 1 | 1 | 4 | 0 | 81 | 0 |
| `p6-bridge-1024` (57) | 2 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 9 | 0 |
| `p6-hooks-1024` (85) | 1 | 2 | 1 | 1 | 0 | 0 | 2 | 0 | 44 | 0 |
| `p6-marks-1024` (68) | 1 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 6 | 0 |
| **`p6-named-1024` (6)** | 1 | 2 | 1 | 1 | 0 | 1 | 5 | 0 | 72 | 9 |
| `p6-sea-1024` (63) | 0 | 1 | 0 | 0 | 0 | 0 | 1 | 0 | 5 | 0 |

Seed 6 in detail (sweep line): a griffin with a hoard (8 raids), two hags both hunted down (32 raids), a hydra alive
at the end (23 raids), a lake serpent with 9 shore raids, none off shore. Missing witness of the case: a move; moves
are held by six other cases. Every witness of the spec's list is held by some case, floor appearances by three.
`p5-monsters-high-1024` (non-default settings) holds all seven, with an idle serpent; **`p6-named-1024` is the only
case in which a lake serpent raids.**

### Builds and the comparison across presets

`cmake --build --preset <p> -j 4`, one after another: `linux-gcc-release` (up to date), `linux-clang-release` 1478 s,
`linux-clang-asan` 2563 s, `linux-gcc-debug` 1870 s, `linux-clang-debug` 1757 s; 0 warnings each.

```
tools/ci/world-hashes.sh local linux-gcc-release linux-clang-release linux-clang-asan linux-gcc-debug linux-clang-debug
```

**OK: all 24 cases identical across 5 presets** (6 files compared per history case), 1354 s. Then, with the pins
below, `world-hashes.sh expect <preset>` on each of the five presets: exit 0, 24 of 24 `ok`.

**A10 (a bridge on a lane or arc stops generation):** every world generated in this part generated without a refusal:
the 120 case worlds (24 cases on five presets, exit 0, no `refus` line in the log), and every suite below passed.

### Pins recorded (after the comparison passed)

- `worldgen/tests/golden/p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (12, new line `p6-named-1024
  8049afa2…`): the `same` lines of the comparison.
- `worldgen/tests/golden/p3-01-data.txt`: `python3 -B worldgen/tests/reference/p3_data_reference.py --version 0.61.0
  golden -` (`game/data 6e5952b8…`, `geo 38091e10…`, `geo-small 378f39c9…`); the engine gives the same three values
  on all five presets, and the case worlds' reports carry `content_hash = 6e5952b8…`. The pin in
  `history_alliances_data_test.cpp:342` is the same `game/data` value.
- `db_determinism_test.cpp` `GOLDEN_CASES` (five empty worlds, content hash of no data) and
  `stages_pipeline_test.cpp:498/:511`: observed on `linux-gcc-release`, the same on the four other presets.
- `cli_history_test.cpp`: 24 cases. `cli_golden_test.cpp`, `cli_p1_generate_test.cpp`,
  `data_history_golden_test.cpp:46/:53` and `cli_history_settings_test.cpp:528/:542/:554` read the files above; no
  line of theirs was edited. No identity golden was touched. No red line was an expectation other than a pin.

**For the lead: `p3_data_reference.py` still has `CURRENT = "0.60.0"`** (line 5222), so `golden` without
`--version 0.61.0` writes the 0.60.0-encoding values (`aa2311ff…`), which the engine does not give; round 1 below went
red on exactly that. Earlier stages moved `CURRENT` at their merge. Not changed here (a reference, the test
writer's); its `check` also reports 15 failures (14 older than the stage by the tests notes, plus "committed golden
file is current" under the stale constant).

### Suites

`ctest --preset <p> -j 3`; `linux-gcc-release` under `xvfb-run -a` (no window).

| Preset | Scope | Result | Time |
| --- | --- | --- | --- |
| `linux-gcc-release` | full default suite with the five gdext entries | round 1: 236 of 239; round 2: the 3 red entries pass. **239 of 239** | 4428 s |
| `linux-clang-asan` | full default suite | round 1: 231 of 234; round 2: the 3 pass. **234 of 234** | 8262 s |
| `linux-clang-release` | `named-monsters`, `refusals`, `-golden`, two partition checks | **34 of 34** | 490 s |
| `linux-gcc-debug` | the same | **34 of 34** | 636 s |
| `linux-clang-debug` | the same | **34 of 34** | 523 s |

Round 1 red on both full suites, the same three entries, all from the data golden recorded at the reference's stale
default version (my command, not the engine): `worldgen-tests-alliances` (`history_alliances_data_test.cpp:342`),
`worldgen-tests-other` (`data_history_golden_test.cpp:46`, `:53`), `worldgen-cli-tests-history-settings`
(`cli_history_settings_test.cpp:528`, `:542`, `:554`). Round 2, after `--version 0.61.0`: rebuild of the five
presets, the three entries and the two partition checks pass on both presets (5 of 5; 127 s and 236 s), and the four
pin files (`db_determinism`, `stages_pipeline`, `data_history_golden`, `history_alliances_data`) pass run directly on
the three other presets (34 of 34 cases each). The other 233 and 228 entries were not re-run after the golden's
three lines and the one pin line changed; no other test reads them.

gdext on `linux-gcc-release`: `gdext-headless-check` 116 s, `gdext-terrain-check` 975 s, `gdext-terrain-tests` 97 s,
`gdext-prop-room-check`, `gdext-vr-script-check`: all pass.

Lint: `determinism_lint.py --self-test` exit 0; without the option 356 C++ files, 18 CMake files, 0 findings.

## Slow suites, references on real worlds, re-measurements (2026-12-25/26, part 2)

Branch `p6/09a-named-monsters`, engine and data as at 6322acdf (the head moved to 0be9b938 during the run: the changelog
only). Generator 0.61.0, schema 36, `linux-gcc-release`. Scripts and logs: `~/.cache/the-unmapped/out/p6-09a/val3/`
(`main.sh` is the one run; `cw1.sh` the per-world reference commands; `sweep.sh`, `plain.sh`, `p60.sh`; `slow.log`,
`cw/`, `rh/`, `g512/` and the other samples, `cost.txt`, `cost2.txt`, `cost-until.txt`, `plain.out`, `p60/`).

### Slow suites (L-A9): 50 of 56, six red entries

`ctest --test-dir <linux-gcc-release tree> -L slow -j 3`: 7978 s. `worldgen-tests-slow-named-monsters` passes (361 s).
The three entries that were red before the stage (`-slow-floor`, `-slow-rock`, CLI `-slow-other`) are **still red**,
and three more are red. All six are identity cases of earlier stages on shipped seeds 0 and 1 at 1024 (the floor case
also seed 5); the slow cases were not in the test rounds' triage (tests notes 12.6, 13.5). No expectation was changed.

| Entry | File:line | What differs | Cause |
| --- | --- | --- | --- |
| `worldgen-tests-slow-sky` (new) | `derive_sky_p608d_property_test.cpp:204` | 5 of 83 lines: `history full`, `history summary`, tables `event_kind`, `event_kind_role`, `event_kind_value` | the 0.57.0 identity is not narrowed for the catalogue rows and the report format of 0.61.0 (20.2); every world table agrees |
| `worldgen-tests-slow-structures` (new) | `derive_structures_p609_property_b_test.cpp:130` | the same 5 of 88 | the same, 0.58.0 identity |
| `worldgen-tests-slow-structures-p609d` (new) | `derive_structures_p609d_golden_test.cpp:434` | the same 5 of 93 | the same, 0.59.0 identity |
| `worldgen-tests-slow-rock` (old) | `derive_rock_p607a_property_test.cpp:130` | 7 of 71: the three catalogue tables and `quest_hook`, `quest_hook_param`, `quest_template`, `quest_template_param` | the old fault (tables changed since 0.52.0) and the catalogue rows |
| `worldgen-tests-slow-floor` (old) | `derive_floor_p607b_golden_test.cpp:38` | one line per world, `table quest_template` | the old fault (template 26 of P6-08a) |
| `worldgen-cli-tests-slow-other` (old) | `cli_creatures_p608a_test.cpp:222`, `cli_plans_p608c_test.cpp:271` | 112 and 72 lines: history tables and both reports | both cases generate from `game/data` (lines 48 and 53), so they compare a real 0.61.0 history with a 0.56.0 and 0.55.0 identity; they need the control root (L-A42 (a)). The P6-08 and P6-08b cases of the same entry pass |

None of the six shows an engine fault: where the case runs on the control root every history and derived table
equals the old world, and only catalogue tables and report text move. Step 20.2's "ends the three slow entries" is
not met; this is test work (narrow the five identity comparisons, move the two CLI cases to the control root).

### References on real 0.61.0 worlds (L-A42 (c), L-A46)

The 53 kept worlds of `calib3/final` (1024, shipped root; `prey_shore_cells` 16 by `monsters.toml` at the head, and
the replay gate of tests notes 13.2 ran on the same files). `worldgen-cli report` passes on all 53. Each reference is
run in the mode of the current rules; a reference of a superseded stage is listed with what supersedes it.

| Reference | Command (after `check-world`) | Worlds | Differences |
| --- | --- | --- | --- |
| roads (history) `p6_02_roads` | `DB --tuning shipped` | 53 | 0 |
| routes `p6_03_routes` | `DB --tuning shipped` | 53 | 0 |
| ferries `p6_06a_ferries` (road, land_mark) | `--db DB --tuning shipped` | 53 | 0 |
| sites `p6_04_sites` | `DB --tuning shipped` | 53 | 53 differ, as expected: it is the 0.46.0 rule, and P6-04a and P6-07b rewrote `dungeon` goals, `event_site`, den sites. Not a check of 0.61.0 |
| prizes `p6_04a_prizes` | `DB --tuning shipped` | 53 | 31 worlds: only the line "unexpected meta keys `prizes.floor_*`" (P6-07b's keys). 22 worlds: also `dungeon_prize` and `dungeon` rows; these are exactly the 22 worlds where the floor added an item (`added` 1 to 4), which the floor reference recomputes |
| floor `p6_07b_floor` | `--057 … DB --tuning shipped --cli` | 53 | 0 (covers the prize tables with the floor) |
| marks `p6_05_land_marks` | `DB --tuning shipped` | 53 | 0 (with `--cli` one line: the reference pins an older report header) |
| spellbooks `p6_06_spellbooks` | `DB --tuning shipped` | 53 | 0 (with `--cli` the header pin, v8) |
| hooks `p6_07_hooks` | `--057 DB --tuning shipped --cli` | 53 | 0 |
| rock `p6_07a_rock` | `DB --tuning shipped --cli` | 53 | 0 |
| plans `p6_08_plans` | `--056 … DB --tuning shipped --cli` | 53 | rows, meta and `[plans]` lines equal on 53; **invariant 4 fails in 2 worlds** (defect V3-1) |
| moods and creatures `p6_08a_creatures` | `--061 DB --tuning shipped` | 53 | 0 |
| sky `p6_08d_sky` | `DB --tuning shipped --cli` | 53 | 0 |
| structures `p6_09_structures` (r4) | `DB --tuning shipped --cli` | 53 | 0 |

So the P6-04 sites rows have no reference of their own on a current world except through prizes and floor together:
in the 31 worlds without a floor item the prizes reference agrees on every row; in the other 22 the floor reference
does. Without the flags `--057`, `--056`, `--061` the hooks, floor, plans and creatures references run older rules
and report differences that are not faults.

**Defect V3-1: a lane leaves the built ring (plans invariant 4), 2 of 53 worlds.**

- Generator 0.61.0, shipped data, 1024, seeds 129 and 45.
- Reproduce: `worldgen-cli generate --seed 129 --out w.db` then
  `python3 -B worldgen/tests/reference/p6_08_plans_reference.py --056 check-world w.db --tuning shipped`.
- Expected (P6-08 section 24 invariant 4, as the reference reads it): every point of a part of kind 6 other than use 8
  lies inside the built ring or near its boundary; 0 failures.
- Actual: `FAIL 4: p33 part 19 kind 6 use 4 point 14,-14 is not built` (seed 129; plan 33, kit 2, unwalled, part
  points blob `021c1b0807`) and `FAIL 4: p100 part 11 kind 6 use 4 point 25,-25 is not built` (seed 45; plan 100).
  Engine and reference store the same row; `report` (the engine's reader) accepts both worlds.
- Narrowed to: new with this stage as far as measured. The same reference gives 0 failures on the same 53 seeds
  generated with the 0.60.0 binary and data (`val3/p60/`), and gave 0 on the 40 worlds of P6-08c. The one change of
  this stage to the plans writer is the dry rule for lanes and arcs (L-A36: the stored polyline is now the tested
  one). Not traced further: whether the two lanes are ones the dry rule moved. Both sides agree on the row, so either
  the rule and invariant 4 conflict (a spec point) or both writers lack the built-ring test after the dry rule.

**The seed 104 hoard shape (L-A37).** `goldens4/hoard.py` over all 200 default worlds at the final values (seeds 0 to
199 at 1024; the 147 not kept were generated again for this and deleted): **none** holds it. The witness stays owed;
the hand grid `relic-hoard` holds the rule.

### Re-measured at the final values

**RH rows (19.3)**, P6-09d's per-hold record and aggregate (`calib/rh-scripts`, this worktree's reference) on all 200
default worlds: no invariant problem in any world (RH1); stored rooms equal the reference rows in 200 of 200; RH7
floor met in 200 of 200 (poorest: seed 41, hold 20); RH12 floor 200 of 200 (poorest world 809 permille, seed 149),
population levels at 700 or more 97.2%; RH13 some RH7 hold meets it in 200 of 200; RH14 no alike pair in 2,798;
RH15 no level below -1 with fewer than 3 rooms in 14,301, cellar level in 200 worlds; RH8/RH16 2,371 fallen holds,
all marked, 2,369 broken (not broken: seed 101 hold 19 and seed 128 hold 60, both one-level holds of 100
people; one such at the first sweep); RH5 3 unroomed parts of 258,357 (seeds 163, 190; 3 at the first sweep);
RH17 fallen holds with an item 50.4%. All as at the first sweep of the final kind values; nothing to report.
The governing buildings are inside the plans reference's pass above (53 worlds); no separate script exists.

**G-16, the other samples** (`p6_09a_guards.py world`: `generate`, the world report and both history levels, two
worlds at a time): 512 seeds 0 to 19, `--civs-per-race 4`, `--event-intensity turbulent`, `--monster-pressure low`
and `high` (20 each at 1024), 2048 seeds 0 and 1: **102 of 102 worlds, no abort and no report refusal.** With the 200
default worlds of the hoard scan (all generate) and the 53 reports above, no world stops on the plans error of
audit A10 (L-A70). Fewest standing settlements: 21 (512, seed 11), 94 (civs 4, seed 17), 37 (turbulent, seed 6),
60 (low, seed 2), 49 (high, seed 17). 2048: 123 and 125 s of processor time, 27.4 and 28.1 MB.

**Cost (19.4), seed 42 at 1024, quiet machine.**

| Build | `generate`, processor time (user) | Wall |
| --- | --- | --- |
| 0.60.0 (`base/worldgen-cli-0.60.0`), run again today | 27.29 to 27.49 s | 10.8 to 12.9 s |
| 0.61.0, `linux-gcc-release` configured as the preset (extension off; `val3/plain.sh`) | 27.33 to 27.57 s | 10.9 to 13.1 s |
| 0.61.0, the stage's `linux-gcc-release` tree (extension and Terrain3D on since part 1) | 31.04 to 31.11 s | 11.6 to 11.7 s |

Like for like the stage costs **+0.04 to +0.08 s: within the bound of +0.4 s.** The 3.7 s of the third row are the
build tree, not the stage: the difference is already there at `--until regions` (25.22 against 28.80 s), the control
root costs the same (31.08 s), `prey_shore_cells` 4 costs the same (31.07 s), and the two 0.61.0 builds give the same
world hash. A tree configured with `UNMAPPED_BUILD_GDEXT=ON` builds a `worldgen-cli` about 13% slower; every
processor time of the calibration sweeps after the tree was switched (median 31.1 s per world in `calib3/s1`) carries
it. For the build engineer; not a finding of this stage. `report --history` 0.06 to 0.07 s full, 0.05 s summary;
world report 1.13 s.

**World file size (19.4): a small miss.** Median of the 200 at the final values 7,477,248 bytes against 7,454,720 at
0.60.0: **+22.5 KB against the bound of +16 KB** (7,471,104). Seed 42: 7,774,208 against 7,593,984. The first
sweep of the final kind values had 7,450,624; the reach of 16 and the critic round's rules added the rest. Reported
to the lead as measured; no knob of validation.

### The sample world

`~/.cache/the-unmapped/out/p6-09a/sample/`: `world.db` (seed phrase "The Unmapped", 1024, 7,368,704 bytes),
`world.report.txt` (v21), `world.history.summary.txt` (v24, the level `docs/sample-world.md` uses) and
`world.history.full.txt`, `hash.txt`, `world.map.png` (`render --composite map`) and `world.territory.png`
(`--composite territory --markers`). Hash `8d20593722cfff70bcbc8a40356b3364f95b90dbcf70dd85e8ec0023e26f9a29`.

Of the four new kinds the sample holds **three griffins and no hag, hydra or lake serpent** (17 monsters in all):

- Brem the Sky-King: "975: Brem the Sky-King, a great griffin of the peaks, made its lair in the Stunted Needles."
  (no raid; died of great age in 2469)
- Alormem Stormcrest: "2552: Driven from the High Nest of Alormem, Alormem Stormcrest took a new lair at Alormem's
  Aerie in Northeast Wood." (the move of NM; 14 raids)
- Edint: "5128: The Liemouvie Ring hunted down and slew Edint, a great griffin of the peaks, in Bierhorn."

Flagged: the project's showcase world shows one new kind of four, which is within 19.1's shares but makes a thin
sample for the README.

### Verdict

**Not yet green.** The engine holds on everything measured here: every current reference agrees with the engine on
the 53 real worlds, the world report passes, no world of 355 aborts, the RH rows hold on all 200, and the cost is
within its bound once measured on a like build. Three things stand against a clean gate: (1) the slow suite is 50
of 56, with the three old identity entries still red and three more red for the same reason, which is test work
that 20.2 promised and L-A9's run now shows undone; (2) defect V3-1, a lane outside the built ring in 2 of 53
worlds, seen at 0.61.0 and not at 0.60.0 on the same seeds, which needs the engineer's or the spec writer's reading
before the merge or a ruling that it goes to P6-10; (3) the world file median is 6 KB over its bound, for the lead to
accept or not. The seed 104 witness is still owed (none in 200 worlds), and the sample world shows only griffins.
