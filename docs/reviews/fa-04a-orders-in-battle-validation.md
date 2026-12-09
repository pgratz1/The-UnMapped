# FA-04a orders in battle: validation

Generator 0.41.0, schema 20, report v21, branch `fa/04a-orders-in-battle` (head 0f00ca94 plus the edits recorded below). Scripts and raw rows: `~/.cache/the-unmapped/out/fa-04a/val/` (`sweep.py` scan, `meas.py` sweep, `ext.py` and `summ.py` summaries, `replay.sh`, `hashes.sh`, `tests.sh`, all logs). Builds: `~/.cache/the-unmapped/build/fa-04a/<preset>`.

**Verdict: pass, with these reported misses** (none a defect against the stage logic): OB1 22.0% against an expected 2% to 15%; betrayals 22.7% against 20% (carried to FA-05); largest bloc 656 on B against the soft 620 (carried); humans and orcs found or served no order in 200 worlds (finding F1, a consequence of the founding window). No defect filed.

## 1. Hash case

The spec (14.3) names a twentieth case `fa-orders-exile-end-1024`; the lead's brief for this run kept nineteen cases and changed the seed of `fa-orders-exile-1024` (the case name is unchanged; the world file changes anyway with 0.41.0).

Scan: default seeds 0 to 299 at 1024, release CLI, shipped data (`scan.jsonl`, `sweep.py`). Items: an order with status 4 at the end, a record founding (`record` 1), a battle citing an order, a decisive 137, a seat lost (138). Results over 300 worlds: an order in exile at the end in 20 worlds (39, 54, 67, 87, 150, 164, 172, 175, 176, 182, 185, 201, 218, 251, 255, 260, 271, 272, 279, 282), a decisive 137 with one in 12 of them, a record founding in 16 worlds (27, 43, 53, 74, 95, 122, 124, 133, 135, 173, 206, 219, 221, 264, 288, 291), **none with both** (a record founding exists only where no other order was founded, spec FA-04 4.4; the 16 record worlds hold no exile). The rule of spec 14.3 therefore gives the lowest seed holding the exile, a battle citing an order and a decisive 137: seed 87 (two orders only, 16 order events). The lead asked for the best seed, so I took the richest of the 12 qualifying seeds.

**Seed 255** (`--seed 255 --map-size 1024`, SHA-256 of the world file `a5ea7d24...`): eight orders (charges border x5, holy x2... by `subkind`: 1 x5, 3 x1, 5 x2; founded by a ruler seven times and by a hero once), status at the end: one in exile (subkind 5, civilization 3), one keeping watch (subkind 5... status 5), one disbanded (status 3), five serving; 27 `order_fought` of which 3 decisive, 86 battles citing an order, masters (140), a chapter of a holy order (141), seats lost (138) with both outcomes and `how` 0 and 1, bereft orders (139) with outcomes 0 and 1, 59 order events, summary 782 lines. Missing: the record founding (above) and a wild seat (none in 300 worlds with an exile; the 138 `how` 2 is rare, 4 of 200 worlds). `tools/ci/world-hashes.sh` has the seed and a new comment (the old case, seed 60, held no exile at the end).

## 2. Presets and tests

| Preset | `ctest --preset` | Time | `world-hashes.sh expect` |
| --- | --- | --- | --- |
| linux-gcc-release | 120 of 120 | 978 s | 19 of 19 ok |
| linux-clang-release | 120 of 120 | 972 s | ok |
| linux-gcc-debug | 120 of 120 | 4,399 s (longest entry `-orders-fa04a-property-a` 699 s) | ok |
| linux-clang-debug | 120 of 120 | 4,568 s | ok |
| linux-clang-asan | 120 of 120 | 1,943 s | ok |
| `ctest --preset linux-gcc-release-slow` | 35 of 35 | 2,874 s (longest `-slow-relations` 879 s, `-slow-orders-fa04a` 857 s, `-slow-pantheon` 831 s) | |
| determinism lint | self-test 25 snippets, 0 failures; scan 217 C++ and 16 CMake files, 0 findings | | |

No `Assertion` or `abort` in any ctest log. Every entry is below its 3,600 s timeout on the four loaded runs (the debug runs share the machine with nothing else; `windows-msvc-debug` runs 1.5 to 2 times longer, so the longest debug entries (about 700 s here) stay inside the limit). The five Linux presets were rebuilt after the golden edits; all `expect` and `ctest` runs are after them.

## 3. Cross-preset comparison and recorded hashes

`world-hashes.sh generate` on the five presets, then `compare`: **OK, all 19 cases identical across 5 presets** (detail lines, world report, both history reports, territory and marker hashes; 6 files each). Recorded from the identical result into `worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` (the SHA-256 of the world file of the case):

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `4734ce75fb20f3aa83398667b7c8fcd299666fd916eeccb6d53b321e4c14942d` |
| empty-seed-0 | `221fdf24dbb0495ebe65803ac59de1668fb16c35fb50c4290e509a0acece58ba` |
| empty-seed-0-512 | `32304f8dc099e0cedf70a8da1346412104653c0dd280dea5bbe6c2f682e6a361` |
| empty-seed-1 | `79031b4f7250de515c994dbba87cf052fbb98a87e63f95efe5c07805d9ba1678` |
| empty-seed-42 | `72ab9102aac16c3e09ad7abf06425334070c13346c79bcc9ad780a823caa52e1` |
| empty-seed-max | `4bb0444a723081ab04c28dd5a6288524b14dcccee00251ee6115965b44b7bd1e` |
| pattern-seed-0 | `c51204e45550613b193f8be4ab567d660d845082875c2d24d17c825baffe4ca7` |
| pattern-seed-42 | `a791c74baf44868578ed7d8cb1e7ba82534d8845e81adbf7d39c0b381452ddf4` |
| geo-phrase-512 | `ee8bee347685604117318491c7df757812a3f4131bbf98e332f822467cf7d940` |
| geo-seed-0-512 | `5557084c77c0444bba45e84a3b5042a5c2a1e332401aa1667e7ca13b17b8f439` |
| geo-seed-1-1024 | `31c7301d835777cbf1d45ad0a420a4e5b2356e888671f6828d807d8286f48689` |
| geo-seed-42-512 | `c790429e70c891eac8bb8bcd4ccebcb46def3dd7f70d23efbddcb531aef66672` |
| fa-faith-corruption-1024 | `eab2a3b4bae7b1319585b28d9eeed09d9b154c30d921293408336dc50c52f249` |
| fa-guilds-renegade-1024 | `f73b638d3f4b49463195d9dc0a0aa98782032c80d8ace625873bb23995ad9612` |
| fa-orders-exile-1024 (seed 255) | `a5ea7d248676382cf7bafb0f68337e37557b0edecee44038e875b9159a564d52` |
| hist-dense-1024 | `cba8f3b6ab463a09d179e66bd6b7a406f8d78176be9e4dbdb761cbf9f3bc8da1` |
| hist-races-elf-orc-1024 | `d6b2eca634d7650be5441d9d6bae2a553e3edfe84b70551cec24a88526c47a46` |
| hist-span-2000-512 | `11ca5af71141cfa1c7e9b00def6ac385b6845189b72ebf5b662fbffede3b5827` |
| p5-monsters-high-1024 | `4c70f8a86ec06152dc7217a92834a049d894f79946de4a7ee82ae3c027a0bcb5` |

No-data hashes (the empty world of seed 0 with the content hash of no data and the test pattern; identical on all five presets, since `worldgen-tests-other` passes on each): `db_determinism_test.cpp` empty-phrase `47148af5...`, seed 0 `0fd419c7...`, seed 1 `4b00a91b...`, seed 42 `b8ebfa54...`, seed max `9842cfaa...`; `stages_pipeline_test.cpp` seed 0 `0fd419c7...` and test pattern `ee5c7184...` (full values in the files). Why they changed: the content hash of the shipped data moved with the four battle fields of `orders.toml` (the p0 and p1 cases carry it too), and the history cases changed by the stage itself. No other golden was touched: every other golden was re-recorded by the references in integration (`fa-04a-integration-notes.md`) and passes unchanged.

The ctest runs include the Windows-independent checks only; **Windows hashes are for CI** (not run here).

## 4. Sweep: default 1024, seeds 0 to 99 (A) and 100 to 199 (B)

Release CLI on the shipped data, zero errors in 200 worlds (`meas.py`: generate and both `report --history` levels). Every figure shared with the calibration review is identical to it (same worlds, same data). New columns are the ones calibration left blank.

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| OB1 battles citing an order, over battles of all four kinds (`battle`, `battle_at_pass`, `allied_battle`, `battle_led`) | reported; expected 2% to 15% | 21.5 (1,897 of 8,835) | 22.5 (2,016 of 8,963) | **22.0** (3,913 of 17,798) | reported; **outside the expected band** (F2). Calibration's 53.9% used plain `battle` lines as denominator (7,254) |
| OB2 137 per world, median | at most 6 each | 5 | 4 | 4 | pass |
| OB3 worlds with a decisive 137 | at least 25% pooled | 28 | 34 | 31 (89 decisive of 1,161) | pass |
| OB4 sides with a term that won | reported; expected 52% to 65% | n/a | n/a | **57.9%** (383 of 662 sides, 760 records, 17 decisive) on seeds 10 to 29, from the reference's records of 1.6 (`selfcheck`, 20 worlds only) | pass |
| OB5 order events per world | median at most 40; max at most 150 | 10, 53 | 11, 53 | 11, 53 | pass |
| OB6 variants | at most 150 | calibration: 93 worlds, all under 150 | | | pass (not re-run) |
| OB7 worlds where a realm of the race founded (or served) an order | reported | elf 88, goblin 84, dwarf 18, faerie 9, **human 0, orc 0** | elf 78, goblin 79, dwarf 30, faerie 9, human 0, orc 0 | elf 166, goblin 163, dwarf 48, faerie 18, human 0, orc 0 (of 200) | reported; see F1. Serving adds no race |
| OB8 temples ended after their cult's ending | 0 in every world | 0 (of 6 ended cults) | 0 (of 9) | 0 (of 15) | pass (read from the world file; P5-08 invariant 8 has no exemption and also passes in the property suites) |
| Wars, median | 23 to 28 each | 25 | 26 | 25 | pass |
| T16 per thousand | at most 2 pooled | 1.10 | 1.94 | 1.52 | pass |
| Standing settlements, median | at least 81 | 83 | 88 | 84 | pass |
| Largest bloc | soft 620; hard `bloc_over_800_years` 0 | 610, 0 | 656, 0 | 656, 0 | hard holds; **soft missed on B** (carried to FA-05) |
| M4 / M4b | at least 85 of 100; average at least 65, neither below 60 | 99; 82 | 98; 87 | 197; 84.5 | pass |
| Betrayals, % of ended alliances (betrayed over betrayed + broken + lapsed + ended with realm) | at most 20% pooled (carried) | 20.4 (88 of 432) | 24.9 (114 of 457) | **22.7** (202 of 889) | **miss**, carried to FA-05 (FA-04: 23.7) |
| CI1 corruptions cited by a later event (`corruptions_aftermath` over events of kinds 117 and 118) | at least 60% pooled | 76.5 | 74.6 | 75.6 | pass |
| AR8 most figures in a world | at most 320 | 278 | 252 | 278 | pass |
| GU6 chapters by the top-up | at most 10% | 3.2 | 2.7 | 2.9 | pass |
| OR1 orders, median / max | 3 to 8; at most 12 | 3, 10 | 3, 11 | 3, 11 | pass |
| OR2 only the record order | at most 10% | 5 | 5 | 5 | pass |
| OR3 hero or champion founders | at least 20% pooled | 23.0 | 20.1 | 21.5 | pass |
| OR4 ruler founders | at least 30% | 77.0 | 79.9 | 78.5 | pass |
| OR5 worlds with a charge (border, pass, holy, horror, relic) | border, holy, relic at least 10; pass at least 5; horror at least 2 (percent pooled) | 81, 5, 33, 6, 26 | 77, 9, 32, 9, 24 | 79, 7, 32.5, 7.5, 25 | pass |
| OR6 record after the close | 0 | 0 | 0 | 0 | pass |
| OR9 hero or champion master | at least 30% | 76 | 72 | 74 | pass |
| OR10 summary lines, median | at most 770 | 701 | 706.5 | 702.5 | pass |
| GU1' / GU2 | 65 / 50 | 69.0 / 50.0 | 66.0 / 54.0 | 67.5 / 52.0 | pass |
| RB1 / RB2 | 25 / 0 | 26.3 / 0 | 25.0 / 0 | 18.8 / 0 | pass pooled |
| OC1 / OC2 | at least 50% pooled | 58.1 / 55.3 | 52.8 / 51.2 | 55.4 / 53.2 | pass |
| DR1 / DR2 / RT1 | 5 to 35 / 2 to 15 / at least 40 | 22 / 5 / 92.9 | 25 / 8 / 100 | 23.5 / 6.5 / 96.3 | pass |
| SU1 / SU2 | 0 | 0 / 0 | 0 / 0 | 0 / 0 | pass |
| GU7 guild events, median / max | 120 / 400 | 91, 183 | 97, 201 | 93, 201 | pass |

Census items the orders write (rates, worlds in 200 pooled): an order in exile at the end 5.5%, keeping watch 3.5%, disbanded 10%, an order outliving its realm 8%, a 141 in 24%, a 138 in 68.5%; at 0.39.0 they were 12%, 6%, 12.5%, 19%, 24% and 74%. The exile and watch rates fall below FA-04's census bands (2% to 30%: exile 5.5% and watch 3.5% are inside; outliving a realm 8% is inside 5% to 40%): all still in band. The fall from 0.39.0 follows the shifted draws and the new battle term, not a rule (no rule of 2 to 3 touches fates); reported.

### Replay: `check-world --replay` of `fa_04_orders_reference.py` at 0.41.0

Seeds 10 to 29 at 1024 (not replayed before; integration replayed 0 to 9 at 1024 and 0 to 9 at 512): **20 worlds, 0 differences, 0 problems** in the whole-world replay, and the 0.41.0 `selfcheck` (replay from geography plus every rows check) gave 0 problems on the same 20.

### Timing

`generate --seed 0 --map-size 1024` (release, shipped data, quiet machine): user + sys 26.34, 26.31 and 26.32 s, mean **26.32 s** (wall 9.4 to 9.5 s); the limit is 3% over 26.3 s, 27.1 s. Pass.

## 5. Findings

- **F1 (statistical oddity, not a defect): no human or orc realm founds or serves an order in 200 worlds.** Humans awaken in years 4,932 to 5,006 and orcs in 5,543 to 5,637 in every 1024 world read here (seven case worlds), after the founding window closes at 800 per mille of history (year 4,800 of 6,000); only a record founding (a world with no other order) can come later. Orders thus belong to four of the six races: elves 83%, goblins 81.5%, dwarves 24%, faeries 9% of worlds. The world critic of FA-04 counted humans and orcs among founders at 0.39.0 (the orc "Horde" naming is the goblins'). Whether this is intended is for the lead and Paul (spec 10 puts OB7 under "reported"; FA-05's census may want it).
- **F2 (OB1).** 22.0% of battles of all four kinds cite an order, against an expected 2% to 15% that predates the term (the spec's expectation was written for a rule that cites only orders at their seat). The measure follows spec 6 item 2: every order on the winning side's list is cited, and a realm with an order wins about 1 battle in 4 of all battles. It is a reading of the rule, not a break of it (the replay agrees on 20 worlds). Reported; not a bound. Calibration's 53.9% used the wrong denominator.
- **F3 (reported, carried).** Betrayals 22.7% and the soft bloc 656 on B stay carried to FA-05; the hard bound holds in all 200 worlds.
- **F4 (hash case).** No generated world holds a record founding and an order in exile, so the case keeps the record path to the fixtures and the replay (a structural fact of FA-04 4.4, not a defect).
- No test failed on any preset, so no root cause statement is owed.

## 6. Changes committed with this review

`tools/ci/world-hashes.sh` (seed 255 and its comment), the three `worldgen/tests/golden/p?-worlds.txt` files, `worldgen/tests/db_determinism_test.cpp` and `worldgen/tests/stages_pipeline_test.cpp` (no-data hashes, version comments). No generator code, tuning or viewer file changed. Generated worlds, databases and the replay worlds were deleted after measuring.
