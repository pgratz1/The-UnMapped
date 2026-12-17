# P6-07 quest hooks and placed chronicles: validation

Generator 0.51.0, schema 28, world report v10. Branch `p6/07-validation`, base f7c47df6. Validation specialist (Sonnet), 2026-12-17. Work files: `~/.cache/the-unmapped/out/p6-07-val/` (`build.sh`, `chain.sh`, `cov.py`, `find.py`, logs, `census.log`, `sw/` the 200 worlds at 1024, `cli-new`).

# Part A. The gate

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets, warnings as errors, extension off | all five rc 0 |
| Hash comparison | `world-hashes.sh local`, five presets | all 22 cases identical across 5 presets |
| `expect` | each of the five presets | rc 0, all ok (the p0, p1, p3 goldens and pinned empty-world hashes were already recorded; nothing re-recorded) |
| ctest full default | `linux-gcc-release` 176 of 176 (2,320 s); `linux-clang-asan` 176 of 176 (5,892 s) | pass |
| ctest directed (`hooks\|golden\|partition`) | clang-release, gcc-debug, clang-debug: 24 of 24 each | pass |
| Slow | `worldgen-tests-slow-hooks` on gcc-release (124 s) | pass |
| Identity | seeds 0 to 19 at 1024, `hash --detail` against the 0.50.0 worlds | only `file`, `schema` (the DDL gained five tables), `table meta` and the five new tables (`chronicle`, `quest_hook`, `quest_hook_param`, `quest_template`, `quest_template_param`) differ; every other line identical |
| Reference | `check-world --tuning shipped --cli` on seeds 100 to 119 | 20 of 20 rc 0, no differences |
| `claims` (18.2) | seeds 0 to 19 | 20 worlds, 0 mismatches |
| Not run | CI, viewer checks, Windows, other slow suites | by the brief |

Longest entries, 4 jobs: gcc-release `-orders-fa04a-property-a` 211 s, `-close-property-a` 193 s, `-spellbooks-property-b` 185 s; asan `-spellbooks-property-b` 507 s, `-routes-property-a` 474 s. The new hooks entries are not among them.

# Part B. Targets (A = seeds 0 to 99, B = 100 to 199, 1024; reference census, invariant failures 0 in all 200)

| # | Bound | Measured (A / B / pooled) | Verdict |
| --- | --- | --- | --- |
| HK1 | min at least 10 in every world; median 18 to 28 | min 10 / 11 / 10; median 25 / 23 / 24; max 53 | pass |
| HK2 | floor applied in at most 10%; short counts 0 | floor applied in 0 worlds; floor_short and variety_short 0 | pass |
| HK3 | each ready template in at least one world | T5 in 4 worlds (2 / 2), T13 in 8, T3 in 17, T20 in 20; all 25 present | pass |
| HK4 | at least 4 templates in every world; 6 or more in at least 80% | min 5; 96% / 94% / 95%; median 10 / 9 / 9 | pass |
| HK5 | fallback givers at most 35% | 3.2% / 3.4% / 3.3% | pass |
| HK6 | caps reported | capped (worlds, median): T18 39/40 (0), T21 87/80 (5 / 4), T23 37/24 (0), T24 5/10 (0), T25 83/74 (4 / 3). T25 is capped in 157 of 200 worlds (78%) | note: T25 is capped in more than half the worlds (see F2) |
| HK7 | T16 90%, T18 85%, T18 or T19 90% | T16 97 / 95 / 96; T18 91 / 87 / 89; T18 or T19 98 / 98 / 98 | pass |
| HK8 | median of max template share at most 350 per mille | 240 / 250 / 240; worst 461 (seed 56), 500 (seed 115) | pass |
| HK9 | at least 50% of prize dungeons hooked; every world at least min(P, 6) | 63.6% / 65.9% / 64.7%; no world below | pass |
| HK10 | T24 in at least 40% | 48 / 49 / 48.5%; T23 98.5% | pass |
| CH1 | one annals per qualifying realm; state 2 or 3 in at least 35% | 37% / 41% / 39% | pass |
| CH2 | rolls in at least 60% | 92 / 90 / 91% | pass |
| CH3 | a chronicle in a dungeon in at least 25% | 25.0 / 30.0 / 27.5% (A at the bound) | pass |
| 16.4 | +0.3 s processor time at 1024; file grows by at most 16 KB median | time: 0.50.0 27.87, 27.92, 27.92 s; 0.51.0 27.82, 27.91, 27.96 s (no cost); max RSS 154 to 160 MB (+5.7 MB). File: 6,914,048 to 6,942,720 bytes, **+28,672 bytes (7 pages) in all 200 worlds** | time pass; **size miss** (F1) |

## Floors (16.2, 16.3)

| Measure | A | B |
| --- | --- | --- |
| fewest hooks | seed 25: 10 | seed 142: 11 |
| fewest templates | seed 28: 5 | seed 115: 5 |
| fewest prize dungeons hooked | seed 25: 3 of 3 | seed 142: 1 of 1 |
| largest template share | seed 56: 461 per mille | seed 115: 500 per mille |
| invariant 6, worlds below min(P, 6) | none | none |

Q-P6-04a-7 measures (A / B / pooled): Q1 dungeons hooked median 14 / 14 / 14, min 5 / 6, none at 0. Q2 prize dungeons unhooked median 4 / 3 / 4, at 0 in 17 / 26 worlds; of kinds 1 and 3 only, median 0, at 0 in 95 / 92 worlds (so nearly every artifact or item prize is hooked in about half the worlds, and unhooked ones are caches and hoards). Q3 findables F median 8, min 2 / 1, worlds with F at most 3: 5 / 11 (16 pooled, against 16 of 200 at 0.50.0 without hooks); worlds with kinds 1 and 3 at most 3: 45 / 48 (93 pooled); hooked findables at most 3: 5 / 11. Q4 undead hold 74 of 109 hooked dens (68%) and 36 of 66 hooked carried relics (55%); 476 of 2,878 hooked dungeons are undead (16.5%).

# Part C. Coverage of the hash cases (twenty-two cases, gcc-release; empty, pattern and geo cases have no history)

Templates present per case (hooks): `fa-faith-corruption-1024` (25) T8 10 14 16 18 19 21 22 23 25; `fa-guilds-renegade-1024` (31) T3 7 8 10 14 15 18 19 21 22 23 25; `fa-orders-exile-1024` (25) T1 11 16 18 21 23 24 25; `hist-dense-1024` (19) T7 18 19 21 23 25; `hist-races-elf-orc-1024` (8) T16 22; `hist-span-2000-512` (10) T16 18 21 22 23 25; `p5-monsters-high-1024` (32) T1 2 6 7 16 18 19 20 21 22 23 24 25; `p6-bridge-1024` (43) T1 2 6 7 8 13 16 18 19 21 22 23 24 25; `p6-marks-1024` (34) T1 4 6 8 10 11 16 17 18 19 21 23 24 25; `p6-sea-1024` (27) T1 2 7 8 16 18 19 21 23 25. Every case with history holds chronicles and hooks (hash lines of the five tables are in the five-preset comparison).

Templates in no case: **T5, T9, T12**. Templates in one case only: T3, T4, T13, T15, T17, T20. In 200 worlds T9 is in 42 (21%), T12 in 27 (13.5%), T5 in 4 (2%). By spec 18.4 a case `p6-hooks-1024` is added when a ready template present in at least 10% of default worlds appears in none: that holds for T9 and T12. **Recommendation: add the case.** Seeds with both T9 and T12 (1024 default): 85, 104, 108, 170, 172, 176 (seed 177 has T5 and T12; no sampled seed has T5, T9 and T12 together). Pick one of those (and check T5 via a second seed or accept it as rare).

# Findings

- **F1 (miss, size).** Spec 16.4 and 19 say a 1024 world grows by at most 16 KB median; it grows by 28 KB (28,672 bytes, 7 pages, identical in all 200 worlds, which suggests the new tables' page allocation, not data volume, dominates; the five tables hold a few hundred rows). Reported, not tuned. Lead: restate the bound or accept.
- **F2 (note).** T25 prize talk is capped in 78% of worlds (HK6 asks a note for any template capped in more than 50%). Its rows are rank-ordered, and the floor step reaches beyond the cap, so no invariant fails; HK9 holds at 64.7%.
- **F3 (note).** CH3 is at its bound in the A batch (25.0%); pooled 27.5%.
- **F4 (note).** Seed 56 and 115 have a template holding 46% and 50% of the hooks (HK8 is a median bound, met).
- **F5 (coverage).** T5, T9, T12 are in no hash case; see Part C.
- **F6 (note).** The `schema` hash line differs from 0.50.0, as it must with five new tables; the brief's "file, schema, table meta and the new tables" is the whole difference.

No defect in stage logic was found: no test failed, no hash mismatch, no invariant failure in 200 worlds, 0 `check-world` differences, 0 `claims` mismatches. Nothing re-recorded; no source, test, golden or tuning edited.
