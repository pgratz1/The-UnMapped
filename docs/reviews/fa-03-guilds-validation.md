# FA-03 guilds: validation (generator 0.37.0, schema 18, history report v18)

Branch `fa/03-guilds`, head 71babcd plus this validation's changes (the case in `tools/ci/world-hashes.sh`, its line in `p3-worlds.txt`, `cli_history_test.cpp` (17 cases to 18), this file). Validator: the validation specialist (Sonnet). No library, stage, tuning or other test file changed; no production code changed since the calibration commit ad64ebb (`git diff ad64ebb HEAD` over `worldgen/src`, `worldgen/include` and `game/data` is empty), so the calibration's sweep files are valid at the head: seed 66 regenerated at the head reproduces its row exactly (6 guilds, 126 guild events, 5 driven out, 3 houses moved, 48 wars). Scripts and per-seed results: `~/.cache/the-unmapped/out/fa-03-validation/` (worlds, logs, `table.py`, `small.py`, `viewer.py`, `older.sh`); the sweep of 200 default worlds is the calibration's `A.jsonl` and `B.jsonl` under `~/.cache/the-unmapped/out/fa-03-calibration/`. The machine was shared with the audit and a viewer build (load average 12 to 24 on 6 cores), so every time below is long.

**Verdict: pass, with findings.** All five Linux presets build and pass `ctest` (106 of 106 each), all 18 hash cases are identical across the five presets, the new case is recorded, every hard bound holds in the 200 default worlds and in the 195 variant worlds, and the reference's own replay finds no problem in 70 worlds. Findings: T16 pooled 2.66 against 2 (F1), `guild_house_moved` census 71% and 62% against 5 to 50% (F2, already known), three of the five viewer check worlds lose a feature (F3), the guilds' few outlaw founders (F4), and eleven debug entries over 600 s under load (F5). Nothing needs a defect report to the engineer.

## 1. Presets and tests

| Preset | Build | `ctest` | Wall | Five slowest entries (s) |
| --- | --- | --- | --- | --- |
| `linux-gcc-release` | pass (integration) | 106/106 and 28/28 slow (integration); after this validation's test edit `worldgen-cli-tests-engine` 1/1 | | quiet cost data, fast entries: `-alliances-property` 110, `-relations-golden` 94, `-figures-property-b` 87, `-figures-property-a` 87, `-figures-p504a-a` 87 |
| `linux-clang-debug` | pass (integration) | 106/106 (integration); `worldgen-cli-tests-engine` 1/1 after the edit | | cost data: `-artifacts-property-b` 523, `-faiths-golden` 506, `-vassalage-fa01a-property-b` 501, `-vassalage-golden` 492, `-artifacts-p511b-property-c` 474 |
| `linux-clang-release` | pass | 106/106 | 2185 s | `-faiths-golden` 263, `-vassalage-golden` 247, `-faiths` 234, `-alliances-p504a-b` 223, `-faiths-property-b` 202 |
| `linux-clang-asan` | pass | 106/106 | 2691 s | `-relations-golden` 404, `-alliances-property` 402, `-figures-p504a-a` 336, `-figures-property-a` 318, `-depths-property-a` 289 |
| `linux-gcc-debug` | pass | 106/106 | 7231 s | `-artifacts-property-b` **1278**, `-artifacts-p511a-property-b` **1157**, `-artifacts-p511b-property-c` **1116**, `-vassalage-fa01a-property-b` **985**, `-vassalage-fa01a-property` **852** |

gcc-release and clang-debug were not re-run in full (head unchanged in production code); only the entry that holds `cli_history_test.cpp` was rebuilt and run after the case count changed (13 s and 50 s).

Debug entries over 600 s (`linux-gcc-debug`, load about 16): `-artifacts-property-b` 1278, `-artifacts-p511a-property-b` 1157, `-artifacts-p511b-property-c` 1116, `-vassalage-fa01a-property-b` 985, `-vassalage-fa01a-property` 852, `-faiths-property-a` 787, `-artifacts-p511b-property-b` 787, `-artifacts-p511b-property-a` 778, `-vassalage-property-a` 769, `-artifacts-p511a-property-a` 739, `-faiths-property-b` 729 (F5). None is a guild entry: the guilds' own entries are not among the slowest. The same entries took 460 to 520 s on clang-debug in the integration run, so this is mostly machine load (about 2.5 times), but the first four sit at 1000 s or more and a stage that adds to them should split them first; `windows-msvc-debug` is slower than local gcc-debug.

## 2. Hashes

`tools/ci/world-hashes.sh generate` for `linux-gcc-release`, `-clang-release`, `-clang-debug`, `-gcc-debug` and `-clang-asan`, then `compare` over all five: **all 18 cases identical** (detail lines, world report, both history reports, territory and markers hashes: 6 files per case, 5 of 5 presets). Windows is not available here. `expect linux-gcc-release` passes against the recorded files.

### New case `fa-guilds-renegade-1024` (seed 66, 1024, defaults)

Method: the calibration's two sweeps (`A.jsonl`, `B.jsonl`: seeds 0 to 199 at 1024, default settings) searched for a founder of fit 4 to 7 (4 exile, 5 forsworn hero, 6 butcher, 7 exile of a dark deed), a driven-out guild (a 134) and a house move (a 135). Nine worlds have an outlaw founder and a driving-out (seeds 2, 29, 34, 66, 67, 90, 92, 126, 150); all have a house move except 34 and 90. Seed 66 has the most of each: one fit-7 founder, **5 `guild_driven_out`, 3 `guild_house_moved`**, 6 `guild_founded` (fits 0, 0, 2, 3, 7, 8; one founder of record) and 112 `chapter_opened`, and one of its hidden guilds (the Assassins) was founded by the dark-deed exile. Seed 29 is the only candidate with a forsworn hero (fit 5, 1 driven out, 3 moves); there is no seed with an exile (fit 4) and a driving-out. The "renegade" of the case name is the lead's outlaw founder; the spec's `renegade` flag (a guild whose side has no present race, 0 in every default world) is not in the case, and `--races` subsets that have one are in section 5 only.

Hash recorded in `worldgen/tests/golden/p3-worlds.txt` after the five-preset comparison: `fa-guilds-renegade-1024 02d06887abbdf9314053cb9168c3307dd0d7b320f7b1c9a589dc50cf23ef3a79` (the other five lines are unchanged and `expect` passes). Places changed: `tools/ci/world-hashes.sh` (`HIST_CASES`, `run_generate`), `tools/worldgen-cli/tests/cli_history_test.cpp` (`cases.size() == 18U`), `p3-worlds.txt`.

## 3. Sweep (1024 defaults; A = seeds 0 to 99, B = 100 to 199; from the calibration's files)

| Item | Bound | A | B | Pooled | 0.36.0 (A / B) | Mark |
| --- | --- | --- | --- | --- | --- | --- |
| GU1 general-founded companies and war bands | >= 60% pooled | 72.0% | 68.5% | | | pass |
| GU2 caster-founded colleges and covens | >= 60% pooled | 60.0% | 70.5% | | | pass (A at the bound) |
| GU3 guilds founded in the last 500 years | <= 50% pooled | 32.7% | 31.3% | | | pass |
| GU4 guilds in two or more realms | >= 90% | 99.8% | 99.8% | | | pass |
| GU5 chapters per world, median (min, max) | 4 to 15 per guild | 71.5 (46, 122) | 73.5 (43, 134) | | | pass |
| GU6 chapters by the end sweep | <= 10% | 4.7% | 4.3% | | | pass |
| GU7 guild events, median / max | median <= 120, max <= 400 | 87 / 157 | 87.5 / 162 | 87 / 162 | | pass |
| GU9 every race holds a chapter | >= 90% | 100% each | 100% each | | | pass |
| GU10 processor time, seed 0 (user + sys) | <= 25.8 + 3 s | 26.1 s | | | 25.9 s guilds off, same run | pass |
| GU11 summary median lines | <= 770 | 700.5 | 710.5 | 703.5 | 689.5 / 690.5 | pass (+11 and +20 lines) |
| Census `guild_driven_out` (a 134 in a world) | 5 to 30% | 27% | 22% | | | pass |
| Census `guild_dark_heart` | >= 2% | 13% | 10% | | | pass |
| Census `guild_by_outlaw` (fit 5 to 7 in a world) | 2 to 30% | 13 worlds | 15 worlds | | | pass |
| Census `guild_house_moved` (a 135 in a world) | 5 to 50% | 71% | 62% | | | **miss** (F2) |
| Capitals holding every guild of their side at E (stat) | hard rule 8 | 984 of 993 | 1026 of 1039 | | | see below |
| Wars, median | 22 to 28 | 25.0 | 24.0 | 24.0 | 25.0 / 25.5 | pass |
| Standing settlements, median | >= 81 | 84.0 | 86.5 | 85.0 | 84.0 / 85.5 | pass |
| T16 repeated battles per thousand | <= 2 pooled | 3.73 | 1.60 | **2.66** | 2.27 / 1.43 (1.88) | **miss** (F1) |
| Largest bloc, max (soft 620) | hard 800 | 590 | 600 | | 594 / 613 | pass; `bloc_over_800_years` 0 in 200 |
| Worlds with a living monster at the end | >= 85 each | 95 | 98 | | 94 / 100 | pass |
| Worlds with a lair on a former settlement | average >= 65, neither < 60 | 83 | 79 | 81 | 80 / 84 | pass |
| Betrayals of ended alliances (betrayed / (betrayed + broken + lapsed + ended with realm)) | <= 20% pooled | 20.3% | 19.6% | 20.0% | 21.6 / 19.5 (20.5) | at the bound (my reading of "ended"; the 0.36.0 figures are from another reader) |
| Corruptions cited (`corruptions_aftermath` / (117 + 118)) | >= 60% pooled | 87.8% | 84.5% | 86.0% | 82.1 / 76.3 | pass |
| Worlds with a faith change | | 22 | 18 | | 19 / 22 | in range |
| Worlds with a cult gone under (`cults_gone_under`) | | 51 | 49 | | 38 / 54 | in range |
| Worlds with a hidden cult at the end | | 43 | 42 | | 31 / 48 | in range |
| Worlds with an uncovering | | 22 | 16 | | 14 / 24 | in range |
| Worlds with a submission | 40 to 85 | 72 | 69 | | 71 / 71 | pass |
| Worlds with a bond at the end | 25 to 70 | 61 | 57 | | 62 / 54 | pass |
| Worlds with a rebellion | 20 to 60 | 33 | 37 | | 34 / 38 | pass |
| Most figures in a world | <= 320 | 226 | 238 | | 264 / 278 | pass |
| Ruler corrupted through a faith | | 6 worlds | 3 | | 7 worlds of 200 | in range |

Capital rule (stat, A and B): 9 and 13 capitals of about 1,000 lack a chapter. The reference's `check-world` (which knows the exceptions of the spec's 14 item 2: a realm barred from a guild, a realm created in the last step) accepts every one of the 70 worlds of section 7; the stat counts them raw (3 of 647 in those worlds), so this is not a defect, as the commit 1a35c96 trace says.

Only the guild items and T16 are not within a few points of the 0.36.0 figures. Guilds take faction and site ids from the shared sequences, so every later keyed draw moves; the guards are new samples, not changed rules. T16 is the one that crosses its bound (F1).

## 4. Findings

**F1 (watch, not a defect): T16 is 2.66 per thousand pooled against 2.** A 3.73 (guilds off, same 100 worlds: 2.27, the 0.36.0 figure), B 1.60. A-sample values of 2.5 to 3.0 occurred at 0.31.0 to 0.35.0 (2.60, 2.53, 3.03) and were accepted, with the pooled figure under 2 each time; this time the pooled figure is above. Repeated battles are a property of the war loop, which no guild value touches, so the excess comes from the shifted draws. Left to the lead: restate the bound as a pooled figure over three samples, or accept for this stage as before.

**F2 (known, calibration miss 1): `guild_house_moved` 71% and 62% of worlds against 5 to 50%.** A house moves with the ruin or change of owner of its town more than with a driving-out; only a code change (a house that stays in a captured town, or a rarer move) or a restated band would move it. 146 of 200 worlds at 512 also have a 135.

**F3: three of the five viewer check worlds lose a feature at 0.37.0** (section 8). Seed 45 (depth-3 mine, seal, vassal bond, refuge), seed 99 (hidden cult, faith change) and seed 43 (casting out) no longer hold them; 47 and 61 still do. The guilds shift ids, hence the worlds.

**F4 (calibration miss 5): outlaw founders are rare.** Over 200 worlds: fit 4 (exile) 2 founders, fit 5 (forsworn) 3, fit 6 (butcher) 22, fit 7 (dark-deed exile) 4. At 512, 28 of 200 worlds have one (exile in 2, forsworn in 5, butcher in 18, deed exile in 4). The hash case has to rely on one deed exile.

**F5: eleven debug entries over 600 s** (section 1), under load.

**F6 (stale checks, not defects): the older references' `check-world`** see section 6.

## 5. Variant worlds (seeds from 0; `--data` the shipped root)

| Set | Worlds | `generate` and `report --history` (full and summary) | Guild events, max / median | Capitals missing (raw stat) | `renegade` guilds, max | Driven out | `bloc_over_800_years`, max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `--map-size 512` | 20 | exit 0 | 79 / 52.5 | 0 of 138 | 0 | 0 | 0 |
| `--map-size 2048` | 10 | exit 0 | 343 / 258 | 3 of 271 (2 worlds) | 0 | 7 | 0 |
| `--monster-pressure high` | 20 | exit 0 | 130 / 89 | 3 of 196 | 0 | 12 | 0 |
| `--event-intensity turbulent` | 20 | exit 0 | 211 / 114.5 | 3 of 242 | 0 | 19 | 0 |
| `--divine-activity meddling` | 20 | exit 0 | 182 / 79 | 1 of 202 | 0 | 7 | 0 |
| `--civs-per-race 4` | 20 | exit 0 | 300 / 239.5 | 1 of 435 | 0 | 34 | 0 |
| `--history-span 2000` | 10 | exit 0 | 58 / 41 | 0 of 85 | 0 | 0 | 0 |
| `--history-span 12000` | 5 | exit 0 | 149 / 140 | 0 of 51 | 0 | 6 | 0 |
| `--races human,elf,dwarf,faerie` (no dark side) | 10 | exit 0 | 113 / 69.5 | 0 of 65 | 2 | 1 | 0 |
| `--races goblin,orc` (no bright side) | 10 | exit 0 | 66 / 34.5 | 0 of 37 | 2 | 0 | 0 |
| `--races human` | 10 | exit 0 | 50 / 12 | 1 of 15 | 2 | 1 | 0 |

195 worlds, no failure, six guilds founded in every one. The guild events (<= 400) bound applies to default worlds only; the largest in any variant is 343 (2048). The renegade flag is 0 at default and 2 whenever a side has no present race, as the spec says. The capital misses are the raw stat (section 3).

## 6. Older invariants on guild-on worlds (item 6)

Seeds 0 to 19 at 1024 with guilds on (`worlds/`), each older reference's `check-world` through `worldgen/tests/reference/fa_03_serve.py`; the same 20 seeds with `history.guilds enabled = 0` (`worlds-off/`, the 0.36.0 world) were run through the same references to tell a guild effect from a stale check. Nothing was fixed.

| Reference | Runs | Reads 0.37.0? | Problems with guilds on | Classification |
| --- | --- | --- | --- | --- |
| `p3_chronology` | 20 | yes | 0 | 23 checks, 0 failures |
| `p5_12_renaming` | 20 | yes | 0 | 0 problems |
| `fa_02_faiths` | 20 | yes | 0 | 0 problems |
| `p3_conflict` | 20 | no: exits 2, "generator 0.37.0 is newer than this replay's rules (newest 0.33.0)" | | cannot read (same with guilds off) |
| `p3_engine` | 20 | no: "schema version 18, check-world reads 15" | | cannot read (same off) |
| `p3_peoples` | 20 | no: "schema version 18, check-world reads 7" | | cannot read (same off) |
| `p5_06_figures` | 20 | no: `AttributeError: 'FW' object has no attribute 'K'` after the schema check | | cannot read (same off) |
| `fa_01_vassalage` | 20 | version checks only: schema 18 against 16, generator 0.37.0 against 0.35.0 (20 each) | 0 other | stale version check |
| `p5_02_monsters`, `p5_07_depths`, `p5_08_pantheon` | 20 | schema check only (20 each): 15, 13, 15 | see below | stale version check |
| `p5_03_relations` | 20 | schema 15 (20); invariant 9 "raid eN's causes [...]" 170 | same pattern with guilds off (133) | stale: known, superseded by P5-03 9.1 and 9.2 |
| `p5_04_alliances` | 20 | schema 12 (20); `site` rows of kind 8 "is not 1, 2, 3 or 4" (341); a war row whose `since_event` is a `vassal_joined_war` (11) | off: kind 6 temples (191), the same war rows (18) | stale: the reader knows site kinds 1 to 4 and no vassal joins; kind 8 is the guild house (new, expected) |
| `p5_08_pantheon` | 20 | schema; `site` kind 8 (156); `figure` role 9 "role 9" (39); site 84 of seed 7 "origin_event 1922 is not its cult_suppressed" (6) | off: the same cult_suppressed row pattern in seed 14 (3) | stale: kind 8 and role 9 (founder of record) are FA-03's new codes; a kind 7 site opened by a `cult_uncovered` is FA-02's refuge |
| `p5_11_artifacts`, `p5_11a_followups`, `p5_11b_dark_deed` | 20 each | schema 15; artifact invariants 11 and 14 "trigger vassal_absorbed moves nothing" (4 and 1 worlds) | off: the same invariant in seed 19 | stale: FA-01's absorption is a trigger these references do not know |

No problem is a possible defect: every non-version message either has the same pattern with guilds off (the relation invariant 9, the vassal joins, the absorption trigger, the refuge site) or names a code that FA-03 adds (site kind 8, figure role 9). The references that read a 0.37.0 world and know its tables (chronology, renaming, faiths) report 0 problems on all 20 worlds.

## 7. The guild reference's own replay (item 7)

`fa_03_guilds_reference.py check-world --tuning shipped --replay`: **seeds 0 to 49 at 1024: 50 of 50 worlds, 0 problems; seeds 0 to 19 at 512: 20 of 20, 0 problems.** Every event of 132 to 135 whose rule draws agrees with its keyed draw (found, grow, spread, word), and the rules that must not draw drew nothing. The capital stat over the 70 worlds is 644 of 647 held (three worlds with an accepted exception).

## 8. Viewer check worlds (512, defaults, seeds 0 to 199)

Lowest seed with each feature (guild, 0.37.0):

| Feature | Lowest seeds (of 200) |
| --- | --- |
| A guild house standing at the end | 0, 1, 2 (all 200) |
| A guild driven out of a realm (134) | **21**, 28, 34, 39, 40 (33 worlds) |
| A house move (135) | 0, 1, 2 (146 worlds) |
| A guild with a founder of record (fit 8) | 0, 1, 2 (193 worlds) |
| A guild with a founder who is a figure (fit 0 to 7) | 0, 1, 2 |
| An outlaw founder (fit 4 to 7) | **1** (a deed exile), 4, 7, 8, 12 (28 worlds) |
| An exile (fit 4) / a forsworn hero (5) / a butcher (6) / a deed exile (7) | 85, 143 / 54, 116, 159 / 4, 7, 8, 12, 22 / 1, 39, 64, 81 |
| A `renegade` guild (side with no race) | none at default settings |
| Driven out, a house move and an outlaw founder in one world | **60**, 64, 85, 118, 142 (8 worlds; every one has a house standing) |

Seed 60 has all three and is the lowest; it is also the lowest with a driving-out and an outlaw together, apart from seed 1 (outlaw, no driving-out).

The current check worlds at 0.37.0:

| Seed | Feature expected | At 0.37.0 | Replacement (lowest seed with the feature) |
| --- | --- | --- | --- |
| 47 | dark deed | **kept** (1 deed, a tyranny; also a vassal bond, a 1 depth-3 mine) | |
| 61 | library tower | **kept** (library, 2 hidden cults) | |
| 45 | depth-3 mine and a seal, vassal bond at the end, refuge | **lost**: no depth-3 mine, no seal, no bond, no refuge site | **173** has all four (a depth-3 mine, a seal, a bond, a refuge at the end); next, three of four: 124, 150 (no refuge) |
| 99 | hidden cult and a faith change | **lost**: no cult went under, no faith change (it has a casting out and a deed) | **53** (a faith change and a hidden cult at the end); then 106, 139, 151 |
| 43 | casting out | **lost** (no casting out) | **1** (lowest); 4, 7, 8 |

Seeds 47 and 61 still have a house standing, and a house move is in 47 (1 move, 2 driven out) and not in 61. Features that are cheap to keep in the existing worlds: seed 47 has 2 driven out and a house move (a guild world on its own), 99 has 13 house moves.

## 9. Files and what the lead has to change

Changed here: `tools/ci/world-hashes.sh`, `tools/worldgen-cli/tests/cli_history_test.cpp`, `worldgen/tests/golden/p3-worlds.txt`, this file. No golden other than `p3-worlds.txt` was touched, and only the one line for the new case.

Owed by the lead (not edited here): `CLAUDE.md` says "seventeen cases" and lists the cases in the `world-hashes.sh` paragraph ("generates the seventeen cases", "all seventeen cases ... identical", "sixteen cases of `world-hashes.sh expect`" in the asan note and the fa-faith-corruption sentence) and the `world-hashes.sh`/FA-02 line "(seventeen cases)": add `fa-guilds-renegade-1024` (seed 66, 1024, defaults) and read eighteen; `CHANGELOG.md` (0.37.0 entry: the eighteenth case) and, if it counts cases, `README.md`; `docs/specs/fa-03-guilds.md` 18.3 and 19 (name the case with seed 66) and `docs/reviews/fa-03-integration-notes.md` line 193 ("no case yet"); the headless check's seeds (`gdext/cmake/headless_check.cmake` and the viewer notes: seed 45, 99 and 43 as in section 8); the debug-preset split candidates of F5 in the CLAUDE.md open list.
