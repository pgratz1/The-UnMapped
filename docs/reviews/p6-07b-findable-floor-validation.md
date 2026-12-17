# P6-07b findable floor and hook polish: validation

Generator 0.52.0, schema 28, world report v11. Branch `p6/07b-validation`, base 64fc6faa. Validation specialist (Sonnet), 2026-12-17. Work files: `~/.cache/the-unmapped/out/p6-07b-val/` (`chain1.sh` to `chain3.sh`, logs, `census-floor.txt`, `census-hooks.log`, `sw/` the 200 worlds at 1024, `sw2048/` seeds 0 to 9, `q4/` the seed 90 experiment, `hc_mod.cmake`).

# Part A. The gate

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets, warnings as errors, extension off | all five rc 0 |
| Hash comparison | `world-hashes.sh local`, five presets | all 23 cases identical across 5 presets |
| Golden | added `p6-hooks-1024 f7385b38...4dff` to `p3-worlds.txt` (sha256 of the world file, equal on all five presets); no other line touched | recorded |
| `expect` | each of the five presets, after the line was added | rc 0 on all five; the other 0.52.0 lines matched as recorded |
| ctest full default | `linux-gcc-release` 181 of 181 (2,256 s); `linux-clang-asan` 181 of 181 | pass |
| ctest directed (`floor\|hooks\|prizes\|golden\|partition`) | clang-release, gcc-debug, clang-debug: 34 of 34 each | pass |
| Slow | `-slow-floor`, `-slow-hooks`, `-slow-prizes` on gcc-release: 3 of 3 | pass |
| Identity | seeds 0 to 19 at 1024 against the 0.51.0 worlds, `hash --detail` | only `file`, `table meta`, `dungeon` (11 worlds), `dungeon_prize` (11), `quest_hook` (19), `quest_hook_param` (18) differ; every other line identical (spec 11.1) |
| Reference `check-world --tuning shipped --cli` | seeds 100 to 119 | 20 of 20 ok (0 to 19 and 25 were done in integration) |
| Viewer, `gdext-terrain-check` | gcc-release with Terrain3D, under xvfb, alone | pass, 394 s of 900 |
| Viewer, `gdext-headless-check` | same tree | **FAIL** (F1 below): one check, Q4 |

The headless check accepts the two new v11 report lines (it reads layers and the history report, not the block lines). With the one witness removed in a scratch copy of the script (`hc_mod.cmake`, repository untouched) the whole check passes: 836 ok lines, 0 FAIL, 88 s.

# Part B. Targets (A = seeds 0 to 99, B = 100 to 199, 1024; invariant failures 0 in all 200 by both censuses)

| # | Bound | Measured (A / B / pooled) | Verdict |
| --- | --- | --- | --- |
| FF1 | at least 4 findables, `floor_short` 0, every world | worlds below 4: 0 / 0 / 0; short > 0: 0 / 0 / 0; worlds with exactly 4 findables: 23 in A, 15 in B (listed by the census) | pass |
| FF2 | F < 4 worlds get exactly need; changed worlds = exactly those | floor worlds 45 / 48 / 93; items 93 / 108 / 201 = need in each; changed without need 0, need without change 0 | pass (items 201 against the expected 187: the spec's figure was an estimate, the rule holds) |
| FF3 | every floor item hooked; every world at least min(F, 4) hooked | 93 of 93 / 108 of 108 / 201 of 201; worlds below: 0 | pass |
| FF4 | at least 95% of empty floor dungeons guarded | 91 of 91 (100%) / 106 of 107 (99.1%) / 197 of 198 (99.5%); groups g0 130, g1 42, g2 21, g3 4, none 1 | pass |
| FF5 | reported | inhabited dungeons 611 of 3,350 to 702 / 587 of 3,182 to 693 / 1,198 of 6,532 to 1,395 | reported |
| FF6 | undead after at most before | 273 of 611 to 273 of 702 / 256 of 587 to 256 of 693 / 529 of 1,198 (44.2%) to 529 of 1,395 (37.9%); count unchanged | pass |
| FF7 | spread; misses listed | spread misses 0 in both sets; by source (pooled) 16: 105, 17: 62, 18: 2, 20: 1, 5r: 31 | pass |
| FF8 | source 20 or a repeat listed | seed 25 only (one source-20 item) | as expected |
| FF9 | arms and armour at most 45% | 28.0% / 32.4% / 30.3% (61 of 201); classes arms/armour/regalia/relic/staff pooled 31/30/42/48/50 | pass |
| FF10 | no guard kind above 60% | wolves 57.1% / 54.7% / 55.8% (110 of 197) | pass |
| FF11 | quality 2 or more at least a third | 65.6% / 52.8% / 58.7%; quality 3 2.2% / 0.9% / 1.5% | pass |
| HP1 | no T1 cast-out row from a realm | realm 0 / 0 / 0; cult 34 / 39 / 73, fallback 27 / 17 / 44 (cult 62%) | pass |
| HP2 | T16 citing a raid, before and after | 51 of 288 (17.7%) both before and after in A; B 54 of 250 (21.6%) both; pooled 19.5% both | reported: F4 moves no kept row (the T16 cap does not bind); the spec's "before 16%" is not what the census recomputes (17.7%) |
| HP3 | no two T21 rows from one ruin or event | T21 per world median 3, max 3; no sharing | pass |
| HP4 | largest rows naming one faction at most 3 | 3 / 3 / 3; worlds where the cap cut a row 52 / 49 / 101 | pass |
| HP5 | T23 median age, before and after | A: 948 to 1,582; B: 855 to 1,574; pooled 875 to 1,576 (spec's "before 1,349" differs from the recomputation) | reported, direction as intended |
| HP6 | HK1 to HK10, CH1 to CH3 as at 0.51.0 | hooks min 10 / 11 / 10 (seed 25), median 24.5 / 23 / 23.5, max 46; templates min 5 / 5 / 5, 6 or more 96 / 94 / 95%; HK2 floor 0 worlds; HK3 all 25 templates (T5 in 4); HK5 fallback 3.2 / 3.4 / 3.3%; HK7 T16 96%, T18 89%, T18 or T19 98%; HK8 median 250, worst 500 (seed 115); HK9 61.8 / 64.6 / 63.1%, no world below min(P, 6); HK10 T24 48.5%; CH1 39%, CH2 91%, CH3 25.0 / 30.0 / 27.5% | pass (CH3 at its bound in A, as at 0.51.0) |
| SZ | +0.1 s at 1024; file size unchanged | seed 0 with every new field 0 against shipped, 3 runs each: 25.61 s both; processor time over 200 worlds median 26.75 s (max 28.94), RSS median 155 MB; file size identical to 0.51.0 in all 200 worlds (median 6,877,184 bytes); 2048: 105 to 113 s, 554 to 573 MB, 26.1 to 27.2 MB | pass |

## Poorest world (by seed)

| Measure | A | B |
| --- | --- | --- |
| fewest findables | 4 (23 seeds, e.g. 0, 1, 2, 3, 4, 6) | 4 (15 seeds, e.g. 108, 110, 112) |
| fewest findables hooked | 4 (same seeds) | 4 (same seeds) |
| fewest of a class other than arms and armour | 0: seeds 25, 47 | 0: seed 173 |
| fewest inhabited dungeons | 2: seed 93 | 1: seed 100 |
| fewest hooks | 10: seed 25 | 11: seed 115 |
| fewest templates | 5: seeds 28, 36, 56, 69 | 5: seeds 115, 121, 123, 126, 142, 165 |

2048, seeds 0 to 9: findables 9 to 30, `floor_added` 0 in all ten (no floor is needed there), hooks 27 to 57.

Floor in the hash cases: of the eleven worlds with history, four are floor worlds (`fa-orders-exile-1024` 2 added, `hist-dense-1024` 3, `hist-races-elf-orc-1024` 4, `hist-span-2000-512` 4; `p6-hooks-1024`, seed 85, has F 5 and no floor, but holds T9 and T12).

## The question on invariant 8 and the faction-cap exemption

No. `hooks.floor_added` is 0 and no `quest_hook` row has `floor` 1 in any of the 200 default worlds (0 and 0), so no floor row was ever exempted from the faction cap. The hooks floor does not fire at 0.52.0; the only exemption in force is the one the integration test could not exercise (integration note, "faction-cap test limit").

# Findings

- **F1 (viewer, blocking for `gdext-headless-check`).** Check Q4 `template hidden_cult_sanctum: 0 hooks` on the main world (seed 90 at 512) fails; the other 15 templates of seed 90 and every template of seed 272 pass. Root cause (traced, two experiments): at 0.51.0 seed 90 holds one T9 row for cult faction 10. With 0.52.0, F1 (`relic_cast_out_cult`) gives two T1 rows the giver (7, 10), and T8 already names faction 10 once, so faction 10 is at `faction_cap` 3 when T9 is walked (templates are capped in number order, 6.4) and T9's candidate is refused. Setting `relic_cast_out_cult` to 0 or `faction_cap` to 0 alone brings the T9 row back. This is the specified behaviour, not a generator defect; the witness is gone from this world. Owner: the viewer engineer, to move `hidden_cult_sanctum` out of `_hooks_90` (line 623 of `gdext/cmake/headless_check.cmake`) or pick another witness world. Not changed here.
- **F2 (reference note).** The floor census and the hooks census differ by one on the hook minimum (10 and 11 for seed 25, B 11 and 12). The table holds 10 hooks for seed 25, so the floor census is right; the hooks reference counts one more. Both agree on HK1.
- **F3 (note).** T25 is capped in 172 of 200 worlds (86%; 78% at 0.51.0). Not a failure; HK9 holds.
- **F4 (note).** HP2 and HP5 baselines in the spec (16%, 1,349) do not match the census's own recomputation of 0.51.0 (17.7%, 875 pooled); the two reports disagree about the "before" only, not about the effect.

No defect in generator logic: every hard invariant holds in 200 worlds, 0 `check-world` differences, 0 hash differences across five presets. Nothing was re-recorded but the one new golden line.
