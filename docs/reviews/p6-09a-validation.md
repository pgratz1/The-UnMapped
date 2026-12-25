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
