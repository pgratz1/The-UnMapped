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

## 10. Second pass (final tuning)

Head 95cb1f65 (the merge of the recalibrated tuning and the whole-world guild replay into `fa/03-guilds`), plus this pass's changes: the seed of the hash case in `tools/ci/world-hashes.sh`, its line in `worldgen/tests/golden/p3-worlds.txt` and this section. No production code, no test logic and no CMake test group changed. Everything below is from `~/.cache/the-unmapped/out/fa-03-validation2/` (sweep files `A.jsonl` and `B.jsonl`, `viewer/results.json`, `small/`, `rw/`, the ctest logs `ctest-<preset>.log`, `compare5.log`, `viewer-seeds.txt`). Sections 1 to 9 describe the first tuning and are kept as they were; where they disagree with this section, this section holds. The machine was shared with a viewer build for the first hours (load 5 to 20), quiet for the debug presets and the sweeps' end (load 3 to 5); times are wall times of one `ctest -j 4` run each.

**Verdict: pass, with three findings outside their bounds** (F7 betrayals 22.1% against 20%, F8 largest bloc 700 against the soft 620, F9 no guild founded after year 4825). Nothing needs a defect report to the engineer.

### 10.1 Presets and tests (item 2)

| Preset | Build | `ctest` | Wall | Five slowest entries (s) |
| --- | --- | --- | --- | --- |
| `linux-gcc-release` | pass | 106/106 | 1298 s | `-vassalage-fa01a-property-b` 116, `-depths-property-b` 114, `-alliances-property` 113, `-artifacts-property-b` 112, `-faiths-golden` 111 |
| `linux-gcc-release` slow (`-L slow` via `linux-gcc-release-slow`) | | **31/31** | 3305 s | `-slow-relations` 876, `-slow-alliances` 798, `-slow-pantheon` 798, `-slow-faiths` 794, `-slow-figures` 742 (`-slow-guilds` 551) |
| `linux-clang-debug` | pass | 106/106 | 5566 s | `-artifacts-property-b` 523, `-vassalage-fa01a-property-b` 510, `-faiths-golden` 510, `-vassalage-golden` 494, `-artifacts-p511b-property-c` 478 |
| `linux-gcc-debug` | pass | 106/106 | 5298 s | `-artifacts-property-b` 497, `-vassalage-fa01a-property-b` 482, `-faiths-golden` 479, `-vassalage-golden` 468, `-artifacts-p511b-property-c` 452 |
| `linux-clang-release` | pass | 106/106 | 1199 s | `-artifacts-property-b` 113, `-vassalage-fa01a-property-b` 109, `-faiths-golden` 108, `-vassalage-golden` 106, `-artifacts-p511b-property-c` 102 |
| `linux-clang-asan` | pass | 106/106 | 2340 s | `-artifacts-property-b` 209, `-faiths-golden` 202, `-vassalage-fa01a-property-b` 201, `-faiths` 195, `-artifacts-p511b-property-c` 194 |

The slow suite is 31 entries (the merge added `-slow-relations-b`, `-slow-vassalage-b` and `-c`). No debug entry passes 523 s and no slow entry passes 900 s (the largest, `-slow-relations`, is 876 s with the viewer build still loading the machine in the first hour), so **no split was made and no entry was added**. The four entries above 900 s of the first pass (`-artifacts-property-b` 1278 s and the others) were load: the same entries are 497 s, 482 s, 479 s and 468 s here, which is the clang-debug figure of the integration run; at the 2.5 times slowdown the first pass saw on `windows-msvc-debug` they would reach 1200 s, well under the 3600 s CTest timeout. The slowest guild entry is `-slow-guilds` at 551 s.

### 10.2 The hash case and the hashes (items 1 and 3)

Seed 66 no longer qualifies at the final tuning (one house move, no driving-out, no outlaw founder; founders by fit 2, 1, 5, 3, 6, 4). The sweep of the 200 default 1024 worlds finds 29 worlds with an outlaw founder (fit 4 to 7), a `guild_driven_out` (134) and a `guild_house_moved` (135); the lowest is **seed 6** (an exile founder of fit 4, 1 driving-out, 2 house moves), then 10, 34, 40, 46, 65, 76, 82, 83, 92, 96, 98. Fit 4 is the only outlaw fit that is common now (42 and 39 founders in the two samples); forsworn heroes (fit 5) are 1 and 1 founders in the two samples, butchers (6) 2 and 3, dark-deed exiles (7) 0 and 1 (seed 112 or 152 or 92 hold a fit 5 or 7 founder; none of them has the lowest seed with a driving-out and a house move), so the case holds an exile, not a deed exile. `world-hashes.sh` now generates `fa-guilds-renegade-1024` with `--seed 6 --map-size 1024`.

`tools/ci/world-hashes.sh generate` for the five Linux presets and `compare`: **all 18 cases identical across 5 presets** (6 files per case: detail lines, world report, both history reports, territory and markers hashes). Recorded in `p3-worlds.txt` after the comparison: `fa-guilds-renegade-1024 fe18413f6a6222091b9d32dfeea7b08339ac6499232c6135ddaf089a93ccd8f8` (the line sits between `fa-faith-corruption-1024` and `hist-dense-1024`; the five other lines are unchanged). `expect linux-gcc-release` passes for all six history cases. No other place in the scripts or the tests counts seventeen cases (the `cli_history_test.cpp` check is 18U since the first pass); two stale words remain in `tools/worldgen-cli/tests/cli_history_test.cpp`, the file comment line 7 and the title of the test case at line 135 say "sixteen cases" (a test name, not a check; not changed here). Windows is not available.

### 10.3 Sweep at the final tuning (item 4; 1024, defaults; A = seeds 0 to 99, B = 100 to 199)

| Item | Bound | A | B | Pooled | First pass (A / B) | Mark |
| --- | --- | --- | --- | --- | --- | --- |
| GU1 general-founded companies and war bands | >= 60% pooled | 68.5% | 67.0% | 67.8% | 72.0 / 68.5 | pass |
| GU2 caster-founded colleges and covens | >= 50% pooled (restated) | 54.0% | 55.5% | 54.8% | 60.0 / 70.5 | pass |
| GU3 guilds founded in the last 500 years | <= 50% pooled | 0.0% | 0.0% | 0.0% | 32.7 / 31.3 | pass, see F9 |
| GU4 guilds in two or more realms | >= 90% | 100% | 100% | | 99.8 / 99.8 | pass |
| GU5 chapters per world, median (min, max) | per guild 4 to 15 | 78 (45, 136) | 75.5 (39, 156) | | 71.5 / 73.5 | pass |
| GU6 chapters by the end sweep | <= 10% | 2.9% | 2.6% | | 4.7 / 4.3 | pass |
| GU7 guild events, median / max | median <= 120, max <= 400 | 97 / 167 | 95.5 / 214 | | 87 / 157, 87.5 / 162 | pass |
| GU9 every race holds a chapter | >= 90% | 100% | 100% | | 100 / 100 | pass |
| GU10 processor time, seed 0 (user + sys), 2 runs each | <= 25.8 + 3 s | 26.0 s with guilds, 26.0 s off (26.0, 26.0 and 25.9, 26.0) | | | 26.1 / 25.9 | pass |
| GU11 summary median lines | <= 770 | 704.5 | 706.5 | 705 | 700.5 / 710.5 | pass |
| Census driven out (a 134 in a world) | 5 to 35% (restated) | 29% | 35% | 32% | 27 / 22 | pass (B at the edge) |
| Census `guild_dark_heart` | >= 2% | 11% | 17% | | 13 / 10 | pass |
| Census outlaw founder, fit 5 to 7 in a world | 2 to 30% | 3 worlds | 5 worlds | 4% | 13 / 15 | pass (low; see F10) |
| Census outlaw founder incl. fit 4 (exile), worlds | | 42 | 39 | 40.5% | 13 / 15 | informational |
| Census `guild_house_moved` | out of the census (restated) | 65% | 68% | | 71 / 62 | not judged |
| Capitals holding every guild of their side at E (stat) | hard rule 8 | 1012 of 1031 | 1024 of 1039 | 98.4% | 984 / 993, 1026 / 1039 | see 10.4 |
| Founders of record (fit 8) share of the 1200 guilds | | 41.2% | 41.5% | 41.4% | | informational |
| Founding years, all guilds: min / p10 / median / p90 / max | | 1200 / 2421 / 3924 / 4800 / 4824 | 1200 / 2297 / 3912 / 4801 / 4825 | | | informational |
| Founding years of the founders of record (fit 8) | | 3900 / 3924 / 4653 / 4811 / 4824 (min, p10, median, p90, max) | 3900 / 3923 / 4655 / 4814 / 4825 | | | informational |
| Worlds with every guild founded by a record | | 3 | 3 | | | informational |
| Wars, median | 22 to 28 | 25.0 | 27.0 | 26.0 | 25.0 / 24.0 | pass |
| Standing settlements, median | >= 81 | 83.5 | 87.0 | 85.0 | 84.0 / 86.5 | pass |
| T16 repeated battles per thousand | <= 2 pooled | 0.86 | 0.79 | 0.82 | 3.73 / 1.60 | pass |
| Largest bloc, max (soft 620) | hard 800 | 593 | **700** | 700 | 590 / 600 | B over the soft bound, F8; `bloc_over_800_years` 0 in 200 |
| Worlds with a living monster at the end | >= 85 each | 99 | 97 | | 95 / 98 | pass |
| Worlds with a lair on a former settlement | average >= 65, neither < 60 | 83 | 69 | 76 | 83 / 79 | pass |
| Betrayals of ended alliances, betrayed / (betrayed + broken + lapsed + ended with the realm) | <= 20% pooled | 21.9% | 22.3% | **22.1%** | 20.3 / 19.6 (20.0) | **over**, F7 (without the "ended" term 29.7 / 31.2) |
| Corruptions cited (`corruptions_aftermath` / (117 + 118)) | >= 60% pooled | 82.7% | 74.3% | 77.9% | 87.8 / 84.5 | pass |
| Worlds with a faith change | | 22 | 18 | | 22 / 18 | in range |
| Worlds with a cult gone under (`events_cult_hidden`) | | 43 | 45 | | 51 / 49 | in range |
| Worlds with a hidden cult at the end | | 35 | 36 | | 43 / 42 | in range |
| Worlds with an uncovering | | 18 | 13 | | 22 / 16 | in range |
| Worlds with a submission | 40 to 85 | 69 | 70 | | 72 / 69 | pass |
| Worlds with a bond at the end | 25 to 70 | 59 | 55 | | 61 / 57 | pass |
| Worlds with a rebellion | 20 to 60 | 33 | 35 | | 33 / 37 | pass |
| Most figures in a world | <= 320 | 253 | 305 | | 226 / 238 | pass |

Guilds founded per world: 6 in all 200. Driving-out motives (0 / 1 / 2): A 0 / 14 / 27, B 0 / 22 / 33. Chapters by how (0 to 4): A 4263 / 3375 / 695 / 333 / 259, B 4292 / 3501 / 699 / 351 / 240. Guild founders by fit (0 to 8, both samples): 271, 0, 219, 125, 81, 2, 5, 1, 496.

### 10.4 Findings of the second pass

**F7 (outside its bound): betrayals are 22.1% of ended alliances against 20% pooled** (A 21.9, B 22.3; 0.36.0: 20.5; first pass 20.0). The reading is the first pass's, so the three figures are comparable. FA-02's pooled 20.5% was already over and was accepted; this is 1.6 points further. The guilds do not touch alliances, so the excess is the shifted draws again (the tuning moved faction and site ids once more). Left to the lead: restate the bound as 23% or accept as before.

**F8 (soft bound): largest bloc 700 per mille in sample B** (A 593; soft 620, hard 800). `bloc_over_800_years` is 0 in all 200 worlds, so the hard bound holds. FA-01a accepted 640 as a soft overshoot; 700 is a new high. It is one world of 100, the median of the per-world maxima is 378.5 (A) and 406 (B).

**F9 (statistical oddity, not a defect of a bound): no guild is founded after year 4825 in any of the 200 worlds** (history end 6000; `guild_founding_last_500` is 0 in every world; the first pass had 32% there). The recalibration put the founding windows inside the owner's decision (Q-FA-03-7), which ends the founding season at about 4825; the founders of record all fall between 3900 and 4825. The bound GU3 (at most 50% in the last 500 years) is met trivially. No guild event of kind 132 falls in the last 1175 years, so the last stretch of every history has chapter spreading and moves but no new guild. Flag for the world critic; spec 5 and the tuning's `late_*` values decide whether that is intended.

**F10: outlaw founders by fit.** Fit 4 (exile) is now in 40% of worlds (42 and 39), fits 5 to 7 together in 4% (3 and 5 worlds: forsworn 1 and 1, butcher 2 and 3, dark-deed exile 0 and 1 per sample in the founds of the 1024 worlds). The census item (fit 5 to 7, 2 to 30%) holds at 4%. The hash case therefore uses an exile (10.2).

**F11: capital rule.** 19 and 15 capitals of about 1,030 lack a chapter in the raw stat (1.8% and 1.4%); the reference's replay (10.6) accepts every one of its 50 worlds, so this is the accepted exceptions of spec 14 item 2 as before.

### 10.5 Variant worlds (item 5; `--data` the shipped root)

| Set | Worlds | `generate` and `report --history` (full and summary) | Guild events, max / median | Capitals missing (raw) | `renegade` guilds, max | `bloc_over_800_years`, max |
| --- | --- | --- | --- | --- | --- | --- |
| `--map-size 512` | 10 | exit 0 | 88 / 60 | 1 of 71 | 0 | 0 |
| `--map-size 2048` | 5 | exit 0 | 334 / 252 | 0 of 132 | 0 | 0 |
| `--monster-pressure high` | 10 | exit 0 | 137 / 89 | 1 of 96 | 0 | 0 |
| `--event-intensity turbulent` | 10 | exit 0 | 177 / 120.5 | 1 of 119 | 0 | 0 |
| `--divine-activity meddling` | 10 | exit 0 | 138 / 93 | 1 of 97 | 0 | 0 |
| `--civs-per-race 4` (the maximum) | 10 | exit 0 | 299 / 245 | 7 of 219 | 0 | 0 |
| `--history-span 2000` (the minimum) | 5 | exit 0 | 57 / 49 | 0 of 46 | 0 | 0 |
| `--history-span 12000` (the maximum) | 3 | exit 0 | 130 / 120 | 3 of 29 | 0 | 0 |

43 worlds, no failure, six guilds founded in every one, all under the 400 event bound (the 2048 maximum is 334). The three 12000-year worlds miss 3 capitals of 29 in the raw stat (10%); the replay of section 10.6 does not cover 12000. Not judged as a defect (the exceptions of spec 14 item 2), but it is the highest raw rate of any set.

### 10.6 The guild reference's whole-world replay (item 6)

`fa_03_guilds_reference.py check-world --tuning shipped --replay`, worlds generated with `worldgen-cli generate --data game/data` (the shipped root): **seeds 20 to 39 at 1024: 20 of 20 worlds, 0 differences (16 to 71 s each); seeds 10 to 19 at 512: 10 of 10, 0 differences.** With the first pass's seeds 0 to 19 at 1024 (integration notes, part 3), the replay now covers 40 worlds at 1024 and 10 at 512 with no difference.

### 10.7 Viewer check worlds (item 7; 512, defaults, seeds 0 to 199, final tuning)

The list was written first to `~/.cache/the-unmapped/out/fa-03-validation2/viewer-seeds.txt`. Lowest seeds (count of 200):

| Feature | Lowest seeds (of 200) |
| --- | --- |
| A guild driven out of a realm (134) | **4**, 6, 17, 24, 29 (48) |
| A house move (135) | 0, 1, 3, 4, 7 (157) |
| An outlaw founder (fit 4 to 7) | 1, 3, 6, 9, 12 (68) |
| An exile (fit 4) / forsworn hero (5) / butcher (6) / dark-deed exile (7) | 1, 3, 6, 9, 12 / 166, 171, 197 / 22, 34, 53, 60, 85 / 81, 173 |
| Driven out, a house move and an outlaw founder in one world | **34**, 60, 73, 82, 93, 109, 110, 118 (16) |

The current check worlds at the final tuning:

| Seed | Feature expected | Now | Replacement (lowest seed with the feature) |
| --- | --- | --- | --- |
| 85 | dark deed, casting out, a refuge, guilds with a driving-out and a house move | **lost**: a dark deed and 9 house moves, no casting out, no refuge site, no driving-out | **4** has all five (also a bond and a hidden cult at the end); then 43, 59, 93, 118, 119. With an outlaw founder as well: 93, 118, 119, 156, 169 |
| 61 | a library tower | **kept** (library, 4 house moves) | |
| 46 | a depth-3 mine with a seal, a pantheon world with a hidden cult | **partly lost**: 2 deep seals kept, no cult went under, no hidden cult | a seal and a hidden cult at the end: **22**, 27, 40, 64, 88, 90 |
| 53 | a vassal bond at the end, a faith change | **lost**: neither (a refuge site and 2 cult hidings) | a bond at the end and a faith change: **26**, 54, 118, 160 (54, 118, 160 also with a hidden cult at the end) |

Seed 43 (the viewer's cast-out world) holds a casting out, a refuge, a deed and a driving-out.

### 10.8 Files and what the lead has to change

Changed here: `tools/ci/world-hashes.sh` (the case's seed 66 to 6 and its comment), `worldgen/tests/golden/p3-worlds.txt` (one line added), this section. The viewer's `gdext/` files in the working tree are the viewer agent's and not part of this pass.

Owed by the lead (not edited here): `CLAUDE.md`: eighteen cases in the `world-hashes.sh` paragraph (`fa-guilds-renegade-1024`, seed 6, 1024, defaults; the hash recorded above), the slow suite is 31 entries (30 before the merge's `-slow-relations-b`, `-slow-vassalage-b` and `-c`), and the measured figures of 10.3; `CHANGELOG.md` (0.37.0 entry) and `docs/specs/fa-03-guilds.md` 18.3 and 19, `docs/reviews/fa-03-integration-notes.md` line 193 (name the case with seed 6, not 66); the viewer's check seeds (10.7); the `cli_history_test.cpp` words "sixteen cases" (file comment and test title, text only).
