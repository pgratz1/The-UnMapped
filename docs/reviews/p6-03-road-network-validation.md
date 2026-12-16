# P6-03 road network: validation

Generator 0.45.0, schema 22, world report v4. Code head 91bc06dc (the later commits on `p6/03-road-network` change only docs). Scripts, worlds and logs: `~/.cache/the-unmapped/out/p6-03/val/` (`build.sh`, `ct.sh`, `sweep.sh`, `ana.py` for bridges, foreign ground and side-by-side runs, `summ.py` for the RN lines; sets `A` seeds 0 to 99, `B` 100 to 199, `C` seeds 0 to 4 at 2048; `base/` the 0.44.0 worlds; `thr/` the `--threads 1` worlds). Every world was generated at this head (audit D1). Builds: `~/.cache/the-unmapped/build/p6-03/<preset>`, the extension in `linux-gcc-release-gdext`.

**Verdict: pass with one viewer-check failure and one missed target.** No history byte moved. Misses: (F1) the viewer's headless check R5 fails against the old-road drawing of look round two; (F2) RN5, shared ground, median 406 and 427 against the bound 400. Neither is a generator defect.

## 1. Presets and tests

| Preset | `ctest --preset` | Wall time (loaded) | Longest entry |
| --- | --- | --- | --- |
| linux-gcc-release | 138 of 138 (after the records of section 2; before them 137, `-tests-other` only) | 1,684 s | |
| linux-clang-release | 138 of 138 | 2,481 s | `-orders-fa04a-property-a` 284 s |
| linux-clang-asan | 138 of 138 | 3,826 s | `-routes` 584 s |
| linux-gcc-debug | 138 of 138 | 7,731 s | `-routes` 918 s, `-orders-fa04a-property-a` 709 s |
| linux-clang-debug | 138 of 138 | 8,183 s | `-routes` 838 s, `-orders-fa04a-property-a` 759 s |
| `linux-gcc-release-slow` | 40 of 40 | 6,877 s | |

No entry is near the 3,600 s timeout. The new `worldgen-tests-routes` entry is the longest on the debug presets (918 s under load, about three times slower expected on `windows-msvc-debug`, so it is a split candidate). The determinism lint was not run. The extension suite is in section 3.

## 2. Hash comparison and records

`tools/ci/world-hashes.sh local` on the five Linux presets: **OK, all 20 cases identical across 5 presets** (6 files each: detail lines, world report, both history reports, territory and marker hashes). `expect` passes 20 of 20 on `linux-gcc-release` after recording; the other four presets' `worldgen-cli-tests-other` pass with the records. Windows is for CI.

Recorded from the compare, into `worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt` and `p3-worlds.txt` (every case moved: the data content hash and `meta` carry the version):

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `0f6277feb7f8c88cd049b42469da1995b3268735f1b136d7fda2895ea5d7aa87` |
| empty-seed-0 | `7dd366c7e7503c07c0f83f03458f1fb4878873d80d790d398d450c665217fad5` |
| empty-seed-0-512 | `426df1a0da75a5c744f5fc85bce5e8f4ba6ed743b0d316bc18ef074c38dac518` |
| p6-sea-1024 | `ba9f9f431976056a196b65b279f9b10689dd04a4629477705716dab1b75286bc` |
| hist-span-2000-512 | `2fe1692fbd59d0beb4b886c76ae35e15e0e51481508d0b42e5da2e9a4dc9331f` |
| p5-monsters-high-1024 | `2f671ecd0c742e69f0bd1629aa804b08b7bc59fb6d1fe480bf426b6708c7a883` |

The other fourteen are in the three files (`git diff`) and in `hashes-local.log`. No-data hashes in `db_determinism_test.cpp` (five empty worlds) and `stages_pipeline_test.cpp` (seed 0 and the test pattern) were taken from the failing checks of `worldgen-tests-other` on `linux-gcc-release`; the entry then passed on all five presets. `cli_golden` and `cli_p1_generate_test.cpp` read `p0-worlds.txt` and needed no edit. No other golden failed on any preset.

## 3. Extension (`linux-gcc-release`, `UNMAPPED_BUILD_GDEXT=ON UNMAPPED_BUILD_TERRAIN3D=ON`)

| Entry | Result | Time |
| --- | --- | --- |
| gdext-headless-check | **FAIL (F1)** | 67 s |
| gdext-terrain-check | pass | 436 s |
| gdext-terrain-tests | pass | 99 s |
| gdext-prop-room-check | pass | 3 s |
| gdext-vr-script-check | pass | 0.3 s |

## 4. Identity with 0.44.0

Seeds 0 to 9 at 1024, `hash --detail` of the 0.45.0 world against the 0.44.0 world (commit 08c9e417, built here): **identical on all 10 seeds** in every line but `file`, `schema`, `table meta` and the new `table road` (63 lines against 62). World file median 6,825,984 bytes against 6,809,600 (+16,384; 16 to 20 KB on every seed). `--threads 1` against the default on seeds 10 to 14: identical detail lines.

## 5. Sweeps at 1024 (A, B) and 2048 (C)

Every `generate`, `report` exited 0 on all 205 worlds (RN3 follows: `RoadIndex::load`, which runs `road_table_problem`, is on the report's path).

| # | Target | A | B | 2048 (5 worlds) | Result |
| --- | --- | --- | --- | --- | --- |
| RN1 | every 142 and 147 traced | 0 untraced rows | 0 | 0 | met (seeds 57 and 103 now trace, by lake bridges) |
| RN2 | tier 1 at least 85%, tier 3 at most 2% | 89.7%, 0.32% | 91.3%, 0.20% | 93.1%, 1.38% | met |
| RN3 | no road or trail on lake or ocean | met | met | met | met |
| RN4 | world p50 median 1080 to 1500; pooled p90 at most 2500 | 1272; 2341 | 1314; 2362 | 1200; 2220 | met |
| RN5 | shared median 50 to 400 | **406** | **427** | 449 | **missed** (F2) |
| RN6 | beach median at most 50 | 1 | 1 | 0 | met |
| RN7 | trails per settlement p50 median 1 to 3; unjoined median at most 15% | 3; 2.1% | 3; 2.4% | 3; 2.6% | met |
| RN8 | road table at most 2% of file | 2 per mille (points_bytes median 7,326) | 2 (7,362) | 1 (25,366) | met |
| RN9 | processor time, seed 0, +3 s (2048: +12 s) | 26.90, 26.96, 26.86 s against 0.44.0's 26.38, 26.39, 26.36 s | | 107.8 s against 106.3 s | met (+0.5 s; +1.5 s) |
| RN10 | bridge in at least 80% of worlds | 100 of 100 | 100 of 100 | 5 of 5 | met |

Roads median 16 (A), 13 (B), 47 (2048); trails median 144 and 150; `trails_untraced` median 5 and 6 (trails only, not an RN1 row); fords median 73, bridges (cells) median 53.

Other measures (my definitions, `ana.py`):

- Side-by-side runs (cells 3 to 8 from an earlier road, consecutive), per 100 worlds, runs of 40+, 20+, 10+ cells: A 0, 25, 261; B 2, 23, 199; 2048: 0, 80, 600.
- Rows on foreign ground (kind 1, 2 or 3, `routes.shared_ground` = 1 in every world): A 427 of 16,529 rows (2.6%) in 89 worlds; B 456 of 16,581 in 89 worlds; 2048: 58 of 2,736. Longest run of foreign cells 503 (A), 934 (B), 534 (2048). Every foreign cell lies on an earlier road row (0 violations).
- Bridges over a lake or sea (runs of water cells in a row; river bridge cells are the report's `bridges`): A 4 (all seed 57), B 2 (seed 103), 2048 2; longest 24 cells (seed 103); none over sea.
- Untraced road or sea rows: 0. Longest detours on A: seed 98 road 13 (10,722 per mille, tier 2), seed 55 road 15 (9,006, tier 1); these are history's routes (L-N4).

## 6. Hash case witnesses (spec 25), `p6-sea-1024` seed 63

Seed 63 holds a tier-1 road over a pass or cut (3 rows), a shared cell (534 per mille), river bridges (78 cells), 216 trails, 1 sea route, 20 old roads at E and 7 rows on foreign ground. **It lacks a bridge over a lake or sea.** No seed of 0 to 199 holds all of these: only seeds 57 and 103 have lake bridges, and neither has a sea route. The lead decides whether river bridges suffice for the case.

## 7. Findings

**F1 (viewer check, not fixed). `gdext-headless-check` fails check R5.** Message: `R5 road r1 from s7 to s12: a road in 4772, an old road in 4773 (161 cells clear of other routes), ... 51 of its 161 free cells not drawn as old` (seed 161 at 512; the check was written at f85eebf7 and has not run since the library drawing changed). Reproduce: `ctest --test-dir ~/.cache/the-unmapped/build/p6-03/linux-gcc-release-gdext -R gdext-headless-check -V`. Cause (from the code, not confirmed by a probe): `draw_routes` draws old roads in dashes of four cells and gaps of two (`routes_draw.cpp`, look round two, d8cf0176), 51 of 161 is 32%, the gap share; `viewer_check.cpp` (about line 6744) requires every free cell to be the old colour. The check needs to judge the dash pattern, or only the dash cells. Viewer engineer's.

**F2 (reported, not tuned). RN5 missed.** Shared median 406 (A) and 427 (B) against 400; the calibration read 327 and 324 before look rounds two to four (joining on an earlier road, L-N9, `shared_ground`) raised it. 2048 is 449. The bound was set before L-N9, and Paul accepted L-N9 on 2026-12-13; the lead restates or tunes `shared_permille`.

**F3 (reported). `worldgen-tests-routes` is the longest debug entry** (918 s on `linux-gcc-debug` under load); split it before more tests land.

Not a finding: seed 57 and 103's tier-0 rows of the calibration are gone.

## 8. Edits made here

`worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, the five no-data hashes in `worldgen/tests/db_determinism_test.cpp` and the two in `worldgen/tests/stages_pipeline_test.cpp`. Nothing else.

## 9. Open for the lead

F1 (viewer check R5), F2 (RN5), F3 (split `-routes`), the choice of a seed with a lake bridge for the hash case, and the Windows hash comparison in CI.
