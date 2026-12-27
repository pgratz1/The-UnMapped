# P6-09b the great matter: validation

Merge-gate run of spec `docs/specs/p6-09b-great-matter.md` section 23, 2026-12-26/27, branch `p6/09b-great-matter`
at 19f34c91, generator 0.62.0, schema 37. The measuring was done by one validation agent; this report was written
afterwards by a second one from the kept artifacts. The first agent's hand-back note was not at the path given, so
every figure here was read from the artifacts under `~/.cache/the-unmapped/out/p6-09b/val/` and from the diff of
the 63 recorded files. What the artifacts do not show is listed under "Not confirmed".

## Verdict

**PASS for the local gate.** CI scope `stage` is pending; the lead runs it. Three spec targets miss as the spec
already records (GM10, GM11, GM13, accepted by L-B15). Two statistical notes are open (below).

## Presets (final pass, `stepD.summary`)

| Preset | Scope | Result | Time |
| --- | --- | --- | --- |
| `linux-gcc-release` | full default suite | 239 of 239 | 3,728 s |
| `linux-clang-asan` | full default suite | 239 of 239 | 5,282 s |
| `linux-clang-release` | stage, golden and partition entries | 44 of 44 | 726 s |
| `linux-gcc-debug` | the same | 44 of 44 | 955 s |
| `linux-clang-debug` | the same | 44 of 44 | 779 s |
| `linux-gcc-release` | `worldgen-tests-slow-matter` | 1 of 1 | 379 s |

All five presets built (rc 0). The timings are indicative only: by the brief, a build ran in parallel with the two
full suites at one point.

### First pass: five red entries on both full suites

`worldgen-tests-ferries`, `worldgen-tests-alliances`, `worldgen-tests-other`, `worldgen-cli-tests-other` and
`worldgen-cli-tests-history-settings` failed on `linux-gcc-release` and on `linux-clang-asan` (5 of 239 each). None
was a generator defect:

- ferries: the ferry data root's copy of `derive/matter.toml` differed from the shipped file in its comments
  (defect 1 below).
- alliances: the content-hash pin still held the 0.61.0 value `6e5952b8...`; the engine gave `630120ab...`.
- the other three: world-file pins and empty-world hashes still at 0.61.0 (`p0-worlds.txt`, `--until none`,
  `--detail` of the empty world).

The three partial presets were green on the first pass too (33 of 33 each, before the stage entries grew to 44).

## Lint

Self-test passed: 27 snippet files, 0 failures. Tree: 368 C++ files and 18 CMake files scanned, 0 findings.

## Hash comparison

`world-hashes.sh local`: all 25 cases identical across the five Linux presets. `expect` passes on all five after
the pins were recorded (it failed before, as it must with 0.61.0 pins).

New case, the twenty-fifth: **`p6-matter-1024` = seed 2 at 1024**,
`7fab389d6dcf94aceb078b3bb82295f551d44757e2585787789ace5b5327b780`. Its great matter is a fallen realm, "The Ashes
of Gritch Pit", with one great dungeon tied to it, one free, one the heart of a lesser matter, a lesser scourge and
three class-1 keys. Seed 2 is the lowest seed of 0 to 199 that holds all of these and is neither a case already nor
pinned table by table in `p6-09b-matter.txt`. `cli_history_test.cpp` now expects 25 cases.

## Identity against 0.61.0

Six worlds (seeds 0, 1, 42 at 512; 0, 7 at 1024; 6 at 1024). Of the 98 `hash --detail` lines of each 0.61.0 world,
only `file`, `schema` and `table meta` changed; the added lines are the eight matter tables. Each history report,
summary and full, differs in one line. Two runs of seed 6 are byte-identical. The 0.61.0 binary reproduced the
`p6-named-1024` pin of `main` at 908ba587 (`8049afa2...`), so the base is the right one.

## Pins recorded

| File | What | How |
| --- | --- | --- |
| `p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (13) | world-file pins | after the five presets agreed |
| `db_determinism_test.cpp`, `stages_pipeline_test.cpp` | five empty-world hashes, the no-data content hash | observed from the built library after the same agreement |
| `p3-01-data.txt`, `history_alliances_data_test.cpp` | content hashes of `game/data`, `geo`, `geo-small` | Python reference `p3_data_reference.py` at 0.62.0; the engine prints the same |
| `p6-09b-identity.txt` (490 lines) | `hash --detail` of five 0.61.0 worlds | recorded from the 0.61.0 binary of `main`; never re-recorded |
| `p6-09b-matter.txt` | nine dossier hashes | engine-derived, see below |

**The nine dossier hashes are engine-derived (reading T-21).** The Python reference has no event renderer, so it
derives only the dossier's skeleton. The nine `PENDING-VALIDATION` lines were filled from the engine's
`report --matter` text after `linux-gcc-release` and `linux-clang-release` printed the same text
(`dossier-hashes.txt`, nine of nine "same"). They are held in `RECORDED_DOSSIER` in
`p6_09b_matter_reference.py`. They prove stability, not correctness.

## Sweep (200 default worlds at 1024, seeds 0 to 199; A 0 to 99, B 100 to 199)

969 s, no abort. The reader's check world: 0 differences in 200 of 200. Invariants 2 to 10: no failing world.

| | Result | |
| --- | --- | --- |
| GM1 | a great matter in 200 of 200 | met |
| GM2 | floor 0 in 198; step 2 in seeds 34 ("The Ashes of Reald") and 123 ("The War for Sprayholt"); steps 3, 4 none; widened 0 | met |
| GM3 | largest kind scourge 50 (25%); then last_refuge 45, fallen_realm 33, dark_relic 25, dominion 15, horror_awake 12, long_war 7, hidden_faith 5, hoard_regalia 4, horror_sealed 4; blighted_land lesser only (10) | met |
| GM4 | score median 893 (`census.txt`; `meas.txt` says 890), p10 551, p90 1,151; tie on score 3 worlds; won on base alone 0; lowest 348, seed 13 | met |
| GM5 | places median 7 (least 3); regions median 5 (least 2) | met |
| GM6 | actors median 4 (least 2); two realms or more in 177 (88.5%) | met |
| GM7 | keys median 4 (2 to 6); two holders or regions 194 (97%); class-3 keys 5 worlds; `keys_short` 0 | met |
| GM8 | one tied 178 (89%); all tied 41 (20.5%); tie 1 in 25 worlds (12.5%); rows per tie 1 to 5: 25/80/180/32/18 of 599; none tied in 22 worlds | met; note 1 |
| GM9 | linked hook in 199; median 4; median share of the world's hooks 15%; none in seed 146 | met |
| GM10 | lesser 0/1/2/3 in 29/69/64/38; median 2; at least one in 171 (85.5%) | miss (95%), L-B15 |
| GM11 | at large 54 (27%), contained 20 (10%), unredressed 126 (63%) | miss on contained, L-B15 |
| GM12 | richness median 25; thin worlds 0 | met |
| GM13 | `title_fallback` 0; seven repeated titles, all `last_refuge` (thirty worlds) | miss, L-B15; note 2 |

The median of GM10 is 2, which settles the figure the spec left open.

**The poorest world (GM12): seed 160, "The Bound Crowns of Sildstordton"**, a dominion, at large, floor 0, score
512, richness 11 (places 3, regions 2, actors 2, keys 3, events 3). The floor of 10 holds. Next: seeds 63, 124
and 142 at 13.

**GM14, other sets** (no bound; GM1 and invariant 9 hold in all; check world 0 differences in all):

| Set | Worlds | Richness median, least | Ladder or widened |
| --- | --- | --- | --- |
| 512 | 20 | 22, 16 (seed 14) | step 2 in seed 5 |
| `civs4` | 20 | 33.5, 23 | none |
| `turbulent` | 20 | 31.5, 18 | none; no world at large |
| monster pressure low | 20 | 25.5, 13 (seed 16) | step 1 in seed 11 (score 287); widened in seed 16 |
| monster pressure high | 20 | 26.5, 18 | none; none contained |
| single race | 10 | 18, 11 (seed 3) | step 2 in seed 4, **step 4 in seed 5** ("The First Seat of Orcs"); widened in seeds 1 and 3 |
| 2048 | 10 | 31, 25 | none |

Single-race worlds are the thinnest set: two of ten on the ladder, two widened, one at the last step.

## Cost and size

Seed 42 at 1024, three runs each, alternating. 0.62.0: user 27.3 s, wall 10.85 s. 0.61.0: user 31.0 s, wall
11.66 s. The file grows from 7,774,208 to 7,819,264 bytes; seeds 0 to 19 grow by 45,056 bytes each (11 pages).
Sweep sizes: median 7.52 MB, 7.16 to 8.25 MB. 2048 worlds: median 28.2 MB.

**Open oddity.** 0.62.0 measured about 3.7 s of processor time less than 0.61.0 (0.8 s of wall time), though it
does more work. The cause was not found. The two binaries were built in different trees, so a build difference is
as likely as a real change. The load time of `MatterIndex::load` was not measured.

## Defects fixed (test infrastructure)

1. **Stale comments in 49 test-data copies of `derive/matter.toml`.** The copies still said "uncalibrated starting
   values". The values were equal; only comments differed, which the ferry root's byte comparison caught. All 49
   were synced to the shipped file (one identical diff in each).
2. **`p3_data_reference.py` stopped at 0.61.0.** It was extended to 0.62.0 from spec section 13 (the data kind
   `matter` and the 31 fields of `derive.matter`), by the brief through a test-writer agent, so the content-hash
   pins come from the reference and not from the engine.

Also changed: `world-hashes.sh` (the new case) and one line of `docs/build-and-test.md`.

## Open statistical notes

1. **GM8, tie 1** (the heart is a great dungeon): 25 worlds, 12.5%, below the expected 15 to 40%. Reported, not a
   bound.
2. **GM13, commonest form above 60%**: `hidden_faith` 4 of 5 and `hoard_regalia` 3 of 4. Both kinds are the great
   matter of only five and four worlds, so the share means little.

## Not confirmed from the artifacts

- The GM13 form shares in note 2: from the brief; neither `census.txt` nor `meas.txt` prints them.
- That a test-writer agent wrote the reference change, and that a build ran beside the full suites: from the brief.
- GM11's list of unredressed matters with neither hook nor actor of role 1 or 3: not found in the artifacts.
- No Windows or MSVC result: CI scope `stage` has not run.

## Kept output

No map images were rendered: the stage changes no map, and the dossiers are its output. Under
`~/.cache/the-unmapped/out/p6-09b/val/`: `sweep/` (200 worlds), `census.txt`, `meas.txt`, `check.sum`, `gm14/`,
`identity/`, `cost/`, `size-pairs.txt`, `dossier-hashes.txt`, `hashes/`, `stepA.summary` to `stepD.summary` and
the build and ctest logs.
