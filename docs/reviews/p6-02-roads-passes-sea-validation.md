# P6-02 roads, passes and the sea: validation

Generator 0.44.0, schema 21, history report v23, branch `p6/02-roads` (head ed489ca6 plus the edits of section 7). Scripts, rows and logs: `~/.cache/the-unmapped/out/p6-02/val/` (`build.sh`, `meas.py` and `tab.py` for the sweeps, `wit.py` for the hash case, `ct.sh`, `replay.sh`, `timing.sh`, `scan2.py`; set rows in `sets/*.jsonl`; the census in `census/`). Builds: `~/.cache/the-unmapped/build/p6-02/<preset>` and the extension in `p6-02-gdext/linux-gcc-release`. Windows is left to CI. The machine ran two CTest streams and sweeps together, so wall times of CTest entries are inflated (about 1.5 to 2 times a quiet run); processor times are not.

**Verdict: pass, with these reported misses** (none is a stage-logic defect; none blocks the merge): DW4's second clause (the attacker's share at a gate is 50 per mille below the share against other defenders, pooled; bound 80); the soft bloc bound of 700 exceeded in one 512 world (726; the hard bound holds in every world). One test-infrastructure repair: the headless check's second world (seed 128) had lost its `faith_changed`; replaced by seed 272. No test failed on any preset; no world of any sweep aborted, failed to report or held `,,`, `,.` or ` ,`.

## 1. Presets and tests

| Preset | `ctest --preset` | Wall time (loaded) | Entries above 500 s |
| --- | --- | --- | --- |
| linux-gcc-release | 132 of 132 | 2,375 s | none (longest `-artifacts-property-b` 167 s) |
| linux-clang-release | 132 of 132 | 2,364 s | none (165 s) |
| linux-clang-asan | 132 of 132 | 4,783 s | none (`-orders-fa04a-property-a` 314 s) |
| linux-gcc-debug | 132 of 132 | 11,158 s | `-artifacts-p511b-property-c` 933 s, `-vassalage-fa01a-property` 910, `-vassalage-property-a` 805, `-artifacts-p511a-property-b` 741, `-orders-fa04a-property-a` 706, `-vassalage-fa01a-property-b` 692, `-close-property-a` 653, `-artifacts-property-b` 652, `-faiths-property-a` 616, `-pantheon-property-c` 605, `-artifacts-p511b-property-a` 590, `-artifacts-p511b-property-b` 582 |
| linux-clang-debug | 132 of 132 | 11,983 s | `-guilds-fa03a-property-a` 1,156 s, `-orders-fa04a-property-a` 1,079, `-guilds-fa03a-property-b` 862, `-orders-property-d` 745, `-artifacts-property-b` 729, `-close-property-a` 692, `-vassalage-fa01a-property-b` 679, `-artifacts-p511b-property-c` 676, `-artifacts-p511a-property-b` 668, `-orders-fa04a-property-b` 644, `-pantheon-property-c` 620, `-orders-property-b` 592 |
| `linux-gcc-release-slow` | 39 of 39 | 6,486 s | `-slow-relations` 1,141 s, `-slow-alliances` 1,052, `-slow-figures` 981, `-slow-close` 843, `-slow-pantheon` 825, `-slow-faiths` 811, `-slow-orders-fa04a` 808, `-slow-depths` 714, `-slow-artifacts` 695, `-slow-guilds-fa03a` 676, `-slow-timeline` 611, `-slow-guilds` 600 |

Every entry is far below the 3,600 s timeout (maximum 1,156 s). The two debug rows are under load; the same entries took 400 to 730 s on a quieter machine at FA-05, so the Windows debug shards (about 3 times slower) stay a risk (section 8). `worldgen-tests-other` and `worldgen-cli-tests-other` pass on all five presets after the hashes of section 2 were recorded. The determinism lint was not run (not in the brief).

## 2. Hash case and cross-preset comparison

`tools/ci/world-hashes.sh generate` on the five presets, then `compare`: **OK, all 20 cases identical across 5 presets** (6 files each: detail, world report, both history reports, territory and marker hashes). `expect` passes 20 of 20 on every preset after recording.

**`p6-sea-1024` (spec 20).** Witness rule over default seeds 0 to 299 at 1024 (the sweeps `dA`, `dB`, `dC`, 300 worlds): a landfall (146), an improved pass (143), a road with cuts above 0, a sea route (147), a road abandoned (148), a battle with `landing` 1 and a battle with `gate` 1 to 4. Seeds holding all seven: 63, 68 and 150. **Seed 63 chosen** (`--seed 63 --map-size 1024`): 1 landfall, 1 improved pass, 1 sea route, 20 abandonments, 3 roads with cuts, 15 landing battles, 3 gate battles. World SHA-256 `eb0d3d02...` (full below). Frequencies over the 300 seeds: landfall 53 of 200 (146), improved pass 64, cut 133, sea route 13, abandonment 197, landing battle 33, gate battle 60 of 200. `world-hashes.sh` (case, comment) and `cli_history_test.cpp` ("twenty", 20 cases) changed; CLAUDE.md still says nineteen (the lead's).

Recorded into `worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` (every case changed: `meta` carries the version) from the compare:

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `ecb9e4be3bd03337afd63df268174bda9f16ba4c7f6239861f6de35c9e169fb7` |
| empty-seed-0 | `169c17c317ed124403a108e5d53862bdd5f0e19cdd8fe75714fd332c3b4941ef` |
| empty-seed-0-512 | `8068b09f89ce8d9198be0b39a835ce3f9debbe221afb3be3f8550294a21ba703` |
| empty-seed-1 | `54c18fa0368ca5a5ccca7cd32a89ca6d376b18b44921111644a54c0129cfdef8` |
| empty-seed-42 | `631ddecfa065a92059d4cc3149ade28f45bea43ac29beacb57dd07fe6607f64f` |
| empty-seed-max | `aeb1ab1702716342d0bf3d88c32a5612ef446122df2ffa02fb7f587a5ee3d27c` |
| pattern-seed-0 | `aba1d5ed029a222f6959d2a69ba3a8c619efa207deaacac9377830967f621c63` |
| pattern-seed-42 | `95ca06c84f02e439449e0f5dc2751a5ef3e0629349db52f39195fcddaceb85e0` |
| geo-phrase-512 | `f6efc2aa9f965f6e773d083d7ed84e53f73f979a847cfa9f9336ad4e725d44a4` |
| geo-seed-0-512 | `7cc4930d47f91716c898d0b599cddf7903b32d612c46ba1689ac6dc1d5a7a1ea` |
| geo-seed-1-1024 | `2f9de64164ec1aedd6da3adfb33def7837b9a7727694cf2872ad3a5dcf1b678d` |
| geo-seed-42-512 | `f704a455e1ff40494821362ca63ebf3735bbc4b791a05951dd7757483936abce` |
| fa-faith-corruption-1024 | `4abbddd8f8fe7fe732faf91cd198b4ba9b4b4dec915ddc8a0790c3857a2ede07` |
| fa-guilds-renegade-1024 | `bd2c1c5d1237b21ac8334fc8f2138e49531892a02d4e3c2c48f47bfb1c9e330a` |
| fa-orders-exile-1024 | `9db50274de3e16444d7a46063054fc388b2a110543161fb58f3c1679861c7b58` |
| hist-dense-1024 | `6da375065db9e4d1adebe5be70fa8b75f0cf618c13907070bb82741adced3c7c` |
| hist-races-elf-orc-1024 | `cf9fef39af10acb40bb7a74205469867575f70a5addbbafc47ee4bd9d09e99ba` |
| hist-span-2000-512 | `d0a5dc4393ea905eac606890e020ffe7a437c03bd0d882355307d12fb1aae09b` |
| p5-monsters-high-1024 | `be89410cd4ea67be1390eb423275fdaacee0c217aa5fd46f3939b90209f9cc1e` |
| p6-sea-1024 | `eb0d3d022bf7c93c9fa9902a456e22a2361cf7d763029d8b6f95d984a9dc3709` |

No-data hashes changed (generator version in `meta`): the five empty worlds of `db_determinism_test.cpp` and seed 0 and the test pattern of `stages_pipeline_test.cpp` (values taken from the failing checks of `worldgen-tests-other` on `linux-gcc-release`, identical on all five presets because the entry then passed on each). `cli_golden` literals read `p0-worlds.txt` and needed no edit. No other golden was touched.

## 3. Viewer and extension (`linux-gcc-release` with `UNMAPPED_BUILD_GDEXT=ON UNMAPPED_BUILD_TERRAIN3D=ON`)

| Entry | Result | Time (loaded) |
| --- | --- | --- |
| gdext-headless-check | pass (after F1) | 60 s |
| gdext-terrain-check | pass | 265 s |
| gdext-terrain-tests | pass | 68 s |
| gdext-prop-room-check | pass | 4.6 s |
| gdext-vr-script-check | pass | 0.3 s |

Check worlds at 512, three history worlds as before: seed 90 (real world: every earlier real-world check, M13 to M18, B16, G0, B18, O4, R0, R2), **seed 272** (vassal and sea world: V0, V1, G1, R1, M25; was 128) and seed 55 (refuge and exile world: G2, O1). `gdext-terrain-check` keeps seed 43.

## 4. Sweeps at 1024 (default seeds, A = 0 to 99, B = 100 to 199; pooled = 200 worlds)

Every `generate`, `report`, `report --history --level full` and `--level summary` exited 0 on all 200 default worlds and on all variant worlds (512: 20; 2048: 10; turbulent 20; monster pressure high 20; `meddling` 50; span 2000: 5; span 12000: 3; races `goblin,orc` 5; `human` 5: 138 worlds), on the 100 worlds of seeds 200 to 299 and on the 200 baseline worlds of 0.42.0. No `,,`, `,.` or ` ,` in any report of any world (world report, summary and full).

The 0.42.0 baseline is the FA-05 binary on the same seeds (`bA`, `bB`). Counts that need a "working route" or a gate use my definitions: RD3 counts a trade whose pair (two civilizations) shares an open `road` or `sea_route` row (opened by a 142 or 147 naming exactly those two civilizations) overlapping the trade in time; the landmass condition is a world with at least two landmasses of which each has a region held at some time, with at least 1,172 dry cells and 32 coast cells; "pass border with no walkable crossing" is a `region_border` row with `walk_pairs` 0 and a pass id above 0. T16 here is approximate (battles with the same participants and values), identical for both builds.

### 4.1 New targets (spec 17.1, with the lead's rulings)

| # | Target | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| RD1 | a road in every world | 100 of 100 | 100 of 100 | 200 of 200 | met |
| RD2 | landfall, worlds with a second peopled landmass (29 / 27) | 27 of 29 | 26 of 27 | 53 of 56 = 94.6% | met (at least 50%) |
| RD3 | trades with a route | 56.7% | 53.5% | 2,451 of 4,447 = 55.1% | met (25% to 60%; near the top) |
| RD4 | enriched towns at E median; worlds with a promotion citing a route | 9; 91% | 9; 93% | 9; 92% | met (3; 50%) |
| RD5 | road events median; max | 28; 81 | 26; 68 | 27; 81 | met (60; 250) |
| RD6 | harbour; voyage, over the 56 worlds with a second landmass | 29 of 29 | 27 of 27 | 100%; 100% | met (60%; 40%). Over all 200 worlds: 67 harbour and 67 voyage (33.5%) |
| RD7 | improved pass, over worlds with a pass border and no walkable crossing (55 / 55); cut, all worlds | 32 of 55 (58.2%); 69% | 32 of 55 (58.2%); 64% | 58.2%; 66.5% | met (40%; 25%) |
| RD8 | idle share of abandonments | 4.6% | 4.9% | 4.8% (88 of 1,850) | met (at most 60%) |
| DW1 | a dwarven realm builds or partners a road to another race, worlds with dwarves | 92 of 100 | 98 of 100 | 190 of 200 = 95% | met (60%) |
| DW2 | dwarves' share of trades opened; alliances; wars, 0.44.0 against 0.42.0 | trades 27.6% against 21.2% | 29.4% against 21.9% | trades **28.5% against 21.5% (+32.6%)**; alliances 31.3% against 24.4%; wars 14.5% against 12.1% | met (trades up by at least a quarter) |
| DW3 | dwarven regions median | 2 | 2 | 2 | met (A: at least 2) |
| DW4 | g = gate battles won by the attacker; o = other built-way battles | g 301 (16 of 53), o 328 | g 245 (14 of 57), o 316 | **g 272 (30 of 110), o 322 (226 of 700); gap 50** | g in the band 250 to 450, but **the gap is 50 against 80: missed**. Gate sieges fell 7 of 30 (23%) against 55.1% of all sieges (4,531 of 8,230); gate sacks 3 |
| DW5 | dwarven realms ended by conquest | 14 (0.42.0: 13) | 17 (18) | 31 (31) | met (at most 31 + 7) |

DW4 as the lead accepted: the attackers' win rate at a dwarven gate (272 per mille, in the 200 to 450 band) against about 322 in the open. The pooled gap is 50 per mille (27 on A, 71 on B), below the written 80 and well inside the sampling noise of 110 gate battles; reported, not a defect.

### 4.2 Standing guards (spec 17.2)

| Guard | A | B | Pooled / 0.42.0 | Result |
| --- | --- | --- | --- | --- |
| Wars, median | 26.5 | 26 | 26 / 26 | met (23 to 28) |
| T16 (approximate, per thousand battles) | 2.20 | 0.89 | 1.57 / 1.52 | met (at most 2 pooled) |
| Standing settlements, median | 83 | 87 | 85.5 / 86 | met (81) |
| Largest bloc, median; max; years above 800 | 398.5; 637; 0 | 409.5; 660; 0 | max 660 / 605 | met (soft 700, hard 800) |
| Betrayals, share of ended alliances | 16.7% | 15.5% | 16.1% / 19.3% | met (20%) |
| A living monster at the end | 99 | 95 | 194 / 192 | met |
| Evil gods active (floor 80%) | 84 | 81 | 82.5% / 80.0% | met |
| Orders, median | 5 | 5 | 5 / 4 | no bound |
| Summary length, median | 728 | 722.5 | 726.5 / 704 | met (800) |
| Peoples never met at E; races alone that meet | not re-measured here | | | reported open |
| Processor time, `generate` seed 0 | 26.35 s (0.43.0: 26.12 s, three runs each) | | 2048: 105.3 s against 104.2 s | met (+3 s; +12 s) |
| Median processor time, seeds 0 to 9 on A | 27.3 s (loaded machine; baseline 26.8 s) | | | informational |

Regions per race, median (human, elf, goblin, orc, faerie, dwarf): 0.44.0 on A 3, 3, 13, 2, 2, 2 and on B 4, 3, 13, 2.5, 2, 2; 0.42.0 on A 3, 3, 13.5, 2.5, 2, 1.5 and on B 3.5, 3, 14, 2, 2, 2 (pooled 4, 3, 13, 2, 2, 2 against 3, 3, 14, 2, 2, 2): the dwarves gain half a region on A as DW3 wants; the humans gain one on B; goblins lose one on pooled medians.

Roads cited by a later event: 2,340 of 3,070 142 and 147 events (76.2%; 77.6% on A, 74.8% on B). Roads abandoned: 1,850 across 200 worlds (ruined 733, lost 959, ended 70, idle 88). Replay and `check-world` follow in 5.

### 4.3 The variant sets (spec 9 of FA-05)

| Set | Worlds | Roads in | Road events median / max | Wars median | Bloc max | Standing median | Cpu median |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 512 | 20 | 20 | 14 / 48 | 18 | **726** | 35 | 7 s |
| 2048 | 10 | 10 | 91 / 182 | 110.5 | 248 | 301 | 114.6 s |
| turbulent | 20 | 20 | 36 / 99 | 41 | 597 | 84.5 | 27.6 s |
| `meddling` | 50 | 50 | 27 / 66 | 26.5 | 555 | 82.5 | 27.2 s |
| monster pressure high | 20 | 20 | 24 / 60 | 24.5 | 601 | 76.5 | 27.2 s |
| span 2000 | 5 | 4 | 4 / 15 | 6 | 331 | 40 | 26.6 s |
| span 12000 | 3 | 3 | 30 / 118 | 43 | 489 | 83 | 28.0 s |
| races goblin, orc | 5 | 4 | 3 / 6 | 0 | 351 | 37 | 26.1 s |
| races human | 5 | 1 | 0 / 6 | 0 | 489 | 15 | 25.9 s |

The road events hard bound (250) holds everywhere (maximum 182, at 2048). The soft bloc bound 700 is exceeded in one 512 world (726; the same value FA-05 reported at 512); the hard bound (years above 800) is 0 in every set.

## 5. Replay and census

`p6_02_roads_reference.py check-world --replay --tuning shipped` on seeds 30 to 49 at 1024 (the test writer covered 10 to 29): **0 differences and 0 problems on all 20 worlds**.

Rarity census (`tools/census/rarity_census.py`, updated here to schema 21 with the four items of spec 17.2 added as derived items: `landfall`, `pass_improved_capped`, `harbour_lost`, `cut`) on the 200 default worlds: fewest items in a world **8 (bound 5) in seed 121** (the poorest; `cut`, `settlement_abandoned`, `people_expelled`, `alliance_broken`, `warren_delved`, `tower_taken_up`, `order_master` and `spoils_shared`), worlds below 8 items 0%, median 28 (20), mean pairwise Jaccard 0.275 (0.30), ruler corrupted through a faith 8 worlds, kind 40 25 worlds. New items: `landfall` 53 worlds (26.5%), `pass_improved_capped` 62 (31%), `harbour_lost` 59 (29.5%), `cut` 133 (66.5%, not rare). The only banded miss is `vassal_released` (4 worlds against 3%+; carried from FA-01a).

## 6. Findings

- **F1 (test infrastructure, fixed).** `gdext-headless-check` failed in step 2d: seed 128 has no `faith_changed` any more (G1); the engineer rounds changed history after the viewer engineer chose it. Scan of seeds 0 to 199 at 512: only seed 110 holds a vassal bond, a faith change, a landfall and an open harbour, but its first landfall (e833, year 5793) cites harbour si51, which closed in 5651 (ending 4), so R1 ("harbour has an entry in the landfall's year") fails: spec 7.3 allows a landfall citing the voyage's harbour whatever its state. Scan to seed 499: **seed 272** is the only one with all four and an open harbour at the landfall; it passes (60 s). `headless_check.cmake` and `gdext/README.md` name 272. R1 will fail for any world whose first landfall cites a closed harbour; the viewer engineer may want R1 to look at the harbour's state in that year.
- **F2 (reported).** DW4's gap (section 4.1).
- **F3 (reported).** Debug-preset entries above 500 s (section 1): 12 on `linux-gcc-debug` and 12 on `linux-clang-debug`, up to 1,156 s; `-orders-fa04a-property-a`, `-close-property-a`, `-guilds-fa03a-property-a` and `-artifacts-p511b-property-c` are the longest. Under a clean `windows-msvc-debug` shard these may reach 3,000 s; the FA-05 note to split before adding tests stands.
- **F4 (reported).** RD3 at 55.1% is close to its upper bound of 60%; both samples sit between 53% and 57%.

No defect against the generator's logic, the readers or the reports.

## 7. Edits made here

`tools/ci/world-hashes.sh` (case 20, comment), `tools/worldgen-cli/tests/cli_history_test.cpp` (twenty), the three golden hash files, the no-data hashes in `worldgen/tests/db_determinism_test.cpp` and `stages_pipeline_test.cpp`, `tools/census/rarity_census.py` (schema 21 and four items; self-test passes), `gdext/cmake/headless_check.cmake` and `gdext/README.md` (seed 272). Nothing else.

## 8. Open for the lead

CLAUDE.md and the CHANGELOG still say nineteen hash cases; the lead's merge records change them. Debug shard timing (F3).
