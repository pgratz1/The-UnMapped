# P6-08 settlement plans: validation

Validation specialist (Sonnet 5.5), 2026-12-18. Branch `p6/08-settlement-plans`, head 563c11d8, generator 0.54.0, schema 30. Work files: `~/.cache/the-unmapped/out/p6-08/validation/` (logs `s*.log`, census `census-A.log` and `census-B.log`, worlds `wA`, `wB`, `w512`).

## Results

| # | Check | Result |
|---|---|---|
| 1 | `worldgen-tests-slow-plans`, `linux-gcc-release`, quiet machine (load 1) | **TIMEOUT at 3,600 s** (single thread, user = real). Twice more in a full run. See finding 1 |
| 2 | `linux-gcc-release` full default suite (`-LE slow`) | **pass**, every non-slow entry. (The run also took the slow entries by mistake: 237 of 241 passed; the four failures are slow entries, findings 1 and 2) |
| 3 | `linux-clang-asan` full default suite | **pass**, 192 of 192 |
| 4 | `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug`: `-R "plans\|golden\|partition"` | **pass**, 26 of 26 on each |
| 5 | `world-hashes.sh local` over the five Linux presets; `expect` on each | **pass**: 23 cases identical across 5 presets (6 files each); `expect` 23 of 23 ok on each preset |
| 6 | Lint self-test and scan | **pass**: 27 snippet files; 302 C++ files, 18 CMake files, 0 findings |
| 7 | Extension (`p6-08-gdext/linux-gcc-release`, Terrain3D): `gdext-headless-check` / `gdext-terrain-check` / `gdext-terrain-tests` | **pass** 91 s / 395 s / 93 s (build up to date) |
| 8 | Census seeds 0 to 199 at 1024, `check-world` | **pass**, tables below; `check-world --tuning shipped`: 0 failures on seeds 10 to 29 at 1024 and 5 to 9 at 512 |
| 9 | Markers golden | **pass**: `worldgen-tests-markers` passed in the full runs (gcc-release, asan); `p4_markers_reference.py --version 0.54.0 golden - --inputs <gcc-release world-hashes db and report files + sample-42-1024>` is byte-identical to `p4-04-markers.txt` (0 diff lines) |

Hashes recorded: none (no golden changed). `p0`, `p1`, `p3` world hash files agree with all five presets.

## Census (reference `census`, run on the 0.54.0 worlds, 100 per sample)

| Target | A (0 to 99) | B (100 to 199) | Bound |
|---|---|---|---|
| PN1 invariant failures | 0 | 0 | 0 |
| PN3 empty plans | 0 | 0 | 0 |
| PN4 median across, towns / cities | 142 / 280 m | 144 / 280 m | 120 to 200 / 200 to 300 |
| PN4 reach 60% of 2R | 92.5% | 92.9% | 90% |
| PN5 seats placed / landmarks unplaced | 99.81% / 0.36% | 99.91% / 0.20% | 99% / 2% |
| PN6, PN7 | 100 of 100; 96.5% | 100 of 100; 96.6% | all; 90% |
| PN9 worlds failing | 0 | 0 | 0 |
| PN9 poorest world (min gates in largest plan) | seed 8: 3 | seed 111: 3 | 3; every world also has walled, seat, temple or guild house, ruin plan |
| PN10 rays cut, median per mille | 153.5 | 156.0 | 80 to 500 |
| PN10 plans with a cut ray | 44.1% | 43.9% | 20% |
| PN10 weaving main streets that turn | 56.0% | 54.7% | 50% (spec 25) |
| PN11 three tables, median / max bytes | 90,112 / 135,168 | 90,112 / 131,072 | 256 KB / 400 KB |
| PN13 plans emptied by spikes | 0 | 0 | 0 |
| PN13 elf lanes per standing town and city | 4.86 | 4.47 | 4 (integration note) |

PN10 pooled: 7,959 of 14,377 = 55.4%. A 56.0%, B 54.7%, pooled 55.4% (the spec bound is 50%; the lead's 55% line is met pooled, narrowly missed on B alone). No world has `floor_applied`.

PN12: `generate --seed 0 --map-size 1024` 26.76 s user, 9.98 s wall (0.53.0: 26.85, so no measurable cost). `PlanIndex::load` 67 to 92 ms on seeds 0 to 9 at 1024 (verbose timestamps between "reading the plans" and "reading the routes" of `render --plan`; quiet machine; bound 200 ms).

## Findings

1. **`worldgen-tests-slow-plans` cannot finish in its 3,600 s timeout (test infrastructure; blocking for the phase-end slow suite, not for this stage's gate).** The entry holds two cases: `P6-08 27.3` (shipped seeds 0 and 1 at 1024 are the golden's) takes 58 s; `P6-08 27.1` (seed 3 at 2048 meets the invariants of 24, the reference's `check-world`-style recomputation of 2048) took **3,884 s (65 min)**, single threaded and passing (20 of 20 assertions) when run alone with a 5,400 s limit. Under load it took longer. Repro: `worldgen-tests -ts=plans-slow --no-skip -sf='*derive_plans_p608_golden_test.cpp' -tc='*27.1*' -d`. Fix for the lead: give 27.1 its own CTest entry (`SLOW` line) with a timeout above 5,400 s, or reduce what it recomputes; it is in the test writer's reference port, not the generator. The 1024 case fits in the other entry.
2. **Three other slow entries fail on stale expectations (test or golden, not generator), probably carried from P6-07a (unverified on that base):**
   - `worldgen-tests-slow-floor`: `derive_floor_p607b_golden_test.cpp:35/38` golden lines `shipped-N-1024` have 71 lines against 70 produced and the `schema` line hash differs (`59290e24...` against golden `68adbc17...`). The integration notes already say the 07b replay did not match on a clean HEAD export.
   - `worldgen-tests-slow-rock`: `derive_rock_p607a_property_test.cpp:127` (`got == want` on the `shipped-0-1024` and `shipped-1-1024` table-hash lists).
   - `worldgen-cli-tests-slow-geography`: `cli_hydrology_test.cpp:228` `REQUIRE(lines.size() == 19)` gets 20: the world has had 20 layers since `rock_district` (P6-07a); the "(layer 19)" expectation is stale.
   None involves plans, none blocks this stage's gate (slow suites are phase-end), all need an owner before the phase close.
3. Process note: my first full run used `ctest` without `-LE slow`, so it ran 241 entries in 136 min (non-slow all pass). The asan and Linux preset runs used `-LE slow`.
4. Reported without action: the markers reference's default `--version` is 0.28.0; with `--version 0.54.0` it reproduces the golden.

## Not run

- Windows (`windows-msvc-release`, CI scope `stage`) and CI generally: not available here; the gate asks for it on the exact commit.
- Slow suites other than `-slow-plans` (one entry, timed out), `-slow-floor`, `-slow-rock`, `-slow-geography` (failed as above) and the rest of the slow suites: phase-end gate.
- Full debug suites (only plans, golden and partition entries on the three non-asan presets, as the gate asks).
- 2048 census (PN1, PN11 "X"); only the slow 2048 case 27.1 passed.
- Viewer windows, 2D or 3D, by instruction.
- Cross-compiler hashes on MSVC.
