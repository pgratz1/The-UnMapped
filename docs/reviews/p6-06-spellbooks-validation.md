# P6-06 spellbooks: validation

Generator 0.49.0, schema 26, world report v8. Branch `p6/06-validation`, base 29e16158 (P6-06 integration). Validation specialist (Sonnet), 2026-12-16. Work files: `~/.cache/the-unmapped/out/p6-06/val/` (`census.txt`, `chain.sh`, `chain.status`, `sweep.sh`, `id.sh`, `time.sh`, `ct*.log`, sweep worlds `sw/`). Load: another agent was building and testing on the same machine throughout (load average 7 to 12 on 6 cores), so all test times are inflated; the cost timings below were taken at load 3.5 to 7 with nothing else of mine running.

# Part A. The gate

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets | gcc-release and gcc-debug passed first time. **The three clang presets failed**: `spellbooks.cpp:65 unused variable 'SITE_TEMPLE' [-Werror,-Wunused-const-variable]` (F1). Fixed by deleting the unused constant (commit "remove unused SITE_TEMPLE"; no behaviour change, all hashes below were taken after it), then all five rc 0 |
| Hash comparison | `world-hashes.sh local` equivalent (generate on five presets, then `compare`) | all 22 cases identical across 5 presets, 6 files each |
| Goldens recorded | `p0-worlds.txt` (8 lines), `p1-worlds.txt` (4), `p3-worlds.txt` (10), pinned no-data hashes in `db_determinism_test.cpp` (5) and `stages_pipeline_test.cpp` lines 498 and 511 (2), from `linux-gcc-release` | legitimate: schema 26 and generator 0.49.0 with the empty `spellbook` table move every file hash, empty worlds included. Before recording, the only failures of the full suite were `worldgen-tests-other` and `worldgen-cli-tests-other`, in exactly those checks. No other golden file touched |
| `world-hashes.sh expect` | five presets | rc 0 on all, 22 of 22 ok |
| ctest full default | `linux-gcc-release` 164 of 164; `linux-clang-asan` 164 of 164 | pass |
| ctest directed (`spellbooks\|golden\|partition`) | `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug`: 21 of 21 each | pass |
| Slow | `-slow-spellbooks` 337 s, `-slow-sites` 208 s, `-slow-marks` 194 s, `-slow-prizes` 296 s on `linux-gcc-release` | all pass |
| Lint | self-test and scan | 27 snippets 0 failures; 269 C++ files, 0 findings |
| Reference | `p6_06_spellbooks_reference.py golden --check` same, `selfcheck` ok; `check-world` on seeds 56, 124, 27, 3, 100, 150 at 1024 | 0 differences |
| Identity | seeds 0 to 19 at 1024 against the 0.48.0 CLI (p6-04a build and data), `hash --detail` | every line equal except `file`, `schema`, `table meta` and the new `table spellbook`; 0 other differing lines in 20 of 20 seeds |
| Sweep | 200 worlds at 1024, full pipeline, `--threads 1` | 0 failures; invariant failures 0 (reference census) |
| Not run | CI scope `stage`; `gdext` and viewer checks; windows presets | not run (outside this task) |

# Part B. Targets (A = seeds 0 to 99, B = 100 to 199, 1024, counted by the independent reference's `census`)

| # | Bound | A | B | Verdict |
| --- | --- | --- | --- | --- |
| BK1 | reported, expected at least 98% | 99.0%; without a book: seed 56 | 99.0%; seed 124 | pass |
| BK2 | every book has a copy, hard | 0 books without a copy | 0 | pass |
| BK3 | copies per book median 2 to 4 pooled | median 2, max 7 (936 books) | median 2, max 5 (885 books); pooled median 2, max 7 | pass, at the lower edge |
| BK4 | at least 90% of worlds with a book hold two or more place codes | 99.0% | 100.0% | pass |
| BK5 | a copy in a dungeon, at least 80% | 99.0% | 100.0% | pass |
| BK6 | a kept copy, at least 90% | 94.9% | 96.0% | pass |
| BK7 | plundered, lore temple and sanctum each at least 2% | plundered 8.1%, lore temple 42.4%, sanctum 7.1% (tomb 99.0%) | 9.1%, 40.4%, 11.1% (tomb 100.0%) | pass; remnant rows 0 in 0 worlds and lost 0 in both sets, so the remnant rule and rule F2 never fire in 200 worlds |
| BK8 | guild copies at least 40% of worlds | 77.8% of worlds with a book | 73.7% | pass |
| BK9 | `most_at_one_site` at most 25 | max 12 (seed 48) | max 12 (seed 103) | pass |
| BK10 size | median at most one page per world | file grows by exactly 4,096 bytes in 20 of 20 seeds (rows median 16, max 60 over 200 worlds) | same | pass at 1024; 2048 size not measured |
| BK10 time | `generate` at most +0.2 s at 1024 and +0.8 s at 2048 | `--until marks` against full pipeline (spellbooks is last), seeds 0 to 2, user s: 26.66/26.39, 26.78/26.88, 27.45/27.44, so the stage costs 0.1 s or less (noise about 0.3 s) | | pass |

Comparing against the 0.48.0 binary directly is not a clean measurement: the p6-04a build ran 3.7 s slower on every 1024 seed (user s old/new: 30.13/26.34, 30.14/26.65, 29.85/26.24 and so on for seeds 0 to 5; 2048 seeds 0 to 2: 119.95/105.49, 124.11/108.38, 122.00 against its new run), which is a difference between the two build trees and not the stage; the in-binary stage measure above is the one to read. The default 1024 world costs about 26.5 s of processor time.

# Part C. Poorest worlds

- No book at all: seed 56 (set A) and seed 124 (set B), confirmed. The books are written by history's figures subsystem as event kind 91 `book_written`, and neither world has one: in 56 there is no caster figure (roles 4 and 5 absent) and no tower site; in 124 there are 4 casters (two of role 4, two of role 5, all dead before the end) and 2 towers, but history wrote no book event. The `book`, `spellbook` tables are empty, the reference and the reader agree (`check-world` 0 books, 0 copies), so this is history deciding, as spec BK1 expects.
- Fewest copies, worlds with a book. A: seed 27, 1 book and 1 copy (place 1, a tower library); then seeds 83 (1 book, 2 copies, places 1 and 2) and 89 (1 book, 3 copies, places 1, 2, 3). B: seed 158, 1 book and 2 copies (places 1 and 2); then 131 and 184 (2 books, 3 copies each) and 192 (1 book, 3 copies, places 1, 2, 3).
- Seed 27 holds its one book only at place 1 (the tower library; the book was written in year 5968, 30 years before the end, so its author has no tomb and nobody else owns a copy). The reference and the reader accept it. Nothing to fix.

# Part D. Hash cases

Of the twenty-two cases, 13 hold spellbook rows (the others are `empty-*`, `pattern-*` and `hist-races-elf-orc-1024`, whose races have no caster book). All 13 hold a tomb copy (place 2, state 4) and a guild copy (place 3); a plundered copy (state 3) is in `fa-faith-corruption-1024` (12 rows) and `geo-phrase-512` (3 rows). All three kinds are therefore covered and no case was added: no golden line, no `world-hashes.sh` change, CLAUDE.md untouched.

# Part E. Timings of the longest entries (under load, 4 jobs)

`linux-gcc-release`: `-spellbooks-property-b` 318 s, `-prizes-property-a` 293 s, `-orders-fa04a-property-a` 292 s, `-spellbooks-property-a` 275 s. `linux-clang-asan`: `-spellbooks-property-b` 587 s, `-spellbooks-property-a` 541 s, `-routes-property-a` 520 s, `-prizes-property-a` 519 s. Debug presets, directed run: `-spellbooks-property-b` 418 s (gcc) and 347 s (clang), `-property-a` 375 s and 310 s. All well inside the 3,600 s timeout; the two new property entries are among the longest of the suite and should not receive more tests without a split.

# Part F. Findings

- F1 (build breakage, fixed): `SITE_TEMPLE` unused in `worldgen/src/derive/spellbooks.cpp` breaks every clang preset under `-Werror`. The integration ran only gcc. One-line deletion committed on this branch.
- F2: none (seed 27 is explained in Part C).
- F3 (note): the remnant rule (4.4) and rule F2 (`spellbooks.lost`) never fired in 200 worlds, so only fixtures and hand grids exercise them. The plundered state is 8 to 9% of worlds, well above the 2% floor.
- F4 (note): BK3's median is 2 in both sets, the bottom of its 2 to 4 band.
- No hash mismatch, no golden other than the three recorded files and seven pinned hashes moved, no determinism defect.
