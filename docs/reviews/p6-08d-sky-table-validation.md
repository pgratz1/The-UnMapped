# P6-08d the sky table: validation

Generator 0.58.0, schema 34, world report v17. Head at start 6bde9487 (not pushed). Logs and sweep files: `~/.cache/the-unmapped/out/p6-08d/validation/` (`sweep/` holds the 235 worlds and reports; `analyse2.py` the statistics).

## Hash pins (scope A)

`world-hashes.sh local` over the five Linux presets: all 23 cases identical on all five (6 files each: detail, world report, both history reports, territory). Re-recorded from the agreed `file` lines: `p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (11); then the empty-world pins of `db_determinism_test.cpp` (five) and `stages_pipeline_test.cpp` (two). `cli_golden_test` and `cli_p1_generate_test` read the golden files and needed no edit. `expect` shows 0 failures on all five presets. Nothing else failed in the two `-other` entries, so no pin hid a real failure. Two commits (golden files; test pins).

## Gate (scope B)

| Preset | Scope | Passed |
| --- | --- | --- |
| linux-gcc-release | full ctest incl. slow labels (268 entries, 215 default + 53 slow) | 265 of 268 (F1) |
| linux-gcc-release | `-slow-sky` | 1 of 1 |
| linux-clang-asan | full default suite | 215 of 215 |
| linux-clang-release | `sky|golden|partition` | 30 of 30 |
| linux-gcc-debug | `sky|golden|partition` | 30 of 30 |
| linux-clang-debug | `sky|golden|partition` | 30 of 30 |
| lint | self-test and full | 0 findings (334 C++ files) |

All 215 default entries passed on gcc-release (the three failures are slow entries). CTest entries: 215 default, 53 slow.

## Sweep (scope C), seeds 0 to 199 at 1024, 235 worlds all generated and reported with exit 0

| Target | Result |
| --- | --- |
| SY1 invariants | `report` (which runs `SkyIndex::load`, SK0 to SK10) passes on 200 + 10 (`--races elf,orc`, seeds 0 to 9, at 1024) + 20 (512) + 5 (2048, includes seed 3). The independent invariants test is the property suite (passed). |
| SY2 identity | seed 42, 0.57.0 against 0.58.0 `hash --detail`: only `file`, `schema`, `table meta` and the five `sky_*` tables differ. |
| SY3 | unit test passed (in the `sky` entries). |
| SY4 (L-1) | 62 distinct tide orders over 200 worlds (A 50, B 48), against at least 8. Order level 1 in 200 of 200; `pantheon_full` 1 in all; skeletons 16 in all; creator gaps 2/4 in all. Tides by domain: oaths and lore {1,2,3,14}, craft and wild {1,2,3,10} (4 each, a hair under "at least 5 distinct tides" of the old text; see F2), harvest {8}, death {12}, ruin {13}. War gods in tides 4 to 7: good camp 42/44/76/38 worlds, evil 46/68/64/22 (all at least 10). |
| SY5 floor | 15 constellations and 15 distinct names in every world; the figures have exactly their asterism's star count (heart plus figure stars 186 in every world, per constellation min 10); lines at least 5; loose stars at least 1; 0 failures. Poorest world by total stars: seed 124 with 34 loose stars (15/171/34/0, 220 stars) against 46 at most. |
| SY6 | centre declinations 140 to 4340 su, inside the three bands (140..420, +1960, +3920); `SkyIndex::load` SK6 checks the band per world. |
| SY7 | smallest star-to-star gap between constellations 5.15 degrees over 200 worlds (seed 103), 5.96 at `elf,orc`, 7.25 at 512, 7.36 at 2048; `loose_dropped` 0 in 200 of 200; `field_dropped` 0. |
| SY8 | every world: `day_minutes` 480/960, longest 52, shortest 157, warmest 64, coldest 169, `noon_alt_su` 1166/4154, `moon_lit` 0 and 1000; the moon cycle length is 30 with a new-moon day that varies. |
| SY9 size | row payload 12.8 KB (13,069 bytes) for the five tables, within 16 KB; page space 36 KB (nine pages of 4 KB); the world file grows by 40,960 bytes on seed 42 (7,352,320 against 7,311,360). |
| SY9 time | `generate` seed 42, user plus sys: 0.58.0 28.07 s and 28.10 s, 0.57.0 28.19 s and 28.11 s (no measurable change). Mean over the sweep (4 parallel): 1024 27.9 s, 512 7.2 s, 2048 114.0 s. `SkyIndex::load` time is not measured by any test or bench (F3). |

## Findings

- **F1 (slow entries stale, not in the per-stage gate).** `worldgen-tests-slow-floor`, `-slow-rock` and `worldgen-cli-tests-slow-other` fail on gcc-release. Cause: older identity goldens compare every table of 0.52.0 to 0.56.0 against shipped seeds 0 and 1 and do not exclude the five `sky_*` tables (`derive_rock_p607a_property_test.cpp:130`, `cli_creatures_p608a_test.cpp:222`) or the new hook template (`derive_floor_p607b_golden_test.cpp:38`, lines 30 and 32 of `p6-07b-floor.txt`: `quest_template`, `quest_template_param`, `quest_hook`, `quest_hook_param` of seeds 0, 1 and 5 differ). The generator is not the cause; the lists in the tests and the floor golden need the L-M1 update. Not touched, as it is not a hash pin.
- **F2.** SY4's "each of oaths, lore, craft, wild in at least 5 distinct tides" is met by 4 tides each (1, 2, 3 plus 14 or 10). L-1 replaced the variety bound by 8 orders, so this is a reading for the lead: either accept or restate.
- **F3.** `SkyIndex::load` time (SY9, at most 50 ms) has no measurement; the report path runs it and a 1024 `report` completes within the sweep, but nobody prints it.
- **F4.** The 16 KB bound is met on payload (12.8 KB) but not on page space (36 KB); the file grows 40 KB. Lead's ruling: SY9's bound is restated to a world-file growth of at most 48 KB (five small tables cost a page each plus their indexes; row payload about 13 KB). Measured growth 40,960 bytes, inside the restated bound.
- No cross-preset or cross-platform hash difference (Windows not available here; CI covers it).

## Round 3 rerun

Head 7616c367 (the Sheaf, the Claw and the Broken Tower redrawn: data files, goldens and hash pins; no engine code). Logs: `~/.cache/the-unmapped/out/p6-08d/validation-r3/` (`gate.sh`, `gate.status`, `analysis.txt`, `sweep/`).

| Preset | Scope | Passed |
| --- | --- | --- |
| five Linux presets | rebuild | 5 of 5 |
| lint | self-test and full | 0 findings (334 C++ files) |
| `world-hashes.sh local` | five presets | 23 of 23 cases identical (6 files each) |
| `world-hashes.sh expect` | each of the five presets, against the pins re-recorded in round 3 | 0 failures, nothing re-recorded |
| linux-gcc-release | full default suite | 215 of 215 |
| linux-gcc-release | `-slow-sky` | 1 of 1 |
| linux-clang-asan | full default suite | 215 of 215 |
| linux-clang-release | `sky|golden|partition` (default label) | 29 of 29 |
| linux-gcc-debug | `sky|golden|partition` (default label) | 29 of 29 |
| linux-clang-debug | `sky|golden|partition` (default label) | 29 of 29 |

The count of 29 against 30 above is the selection only: this run excludes the slow label, so `-slow-sky` is counted on its own line. The three stale slow entries of F1 were not rerun.

Sweep, default seeds 0 to 199 at 1024 (gcc-release): 200 of 200 generated and passed `report`; mean 27.4 s of processor time.

| Target | Round 3 | Before |
| --- | --- | --- |
| SY5 floor | 15 constellations, 15 distinct names, full star counts, 0 failures; heart plus figure stars 186 in every world; loose stars 34 to 46 | 185 |
| SY5 poorest world | seed 124, 15/171/34/0, 220 stars | seed 124, 219 stars |
| SY7 | smallest star-to-star gap 5.15 degrees (seed 103); `loose_dropped` 0 in 200 of 200; `field_dropped` 0 | the same |
| SY9 size | row payload 13,069 bytes (12.8 KB), nine pages (36 KB); file growth on seed 42 against 0.57.0 40,960 bytes (7,352,320 against 7,311,360), inside the restated 48 KB | 13,018 bytes; growth the same |
| SY2 identity (seed 42) | still only `file`, `schema`, `table meta` and the five `sky_*` tables differ from 0.57.0 | the same |

The tide-order measures (SY4) do not depend on the figures and read the same on this sweep (62 orders).
