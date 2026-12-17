# P6-07b findable floor and hook polish: test writer's notes

Spec: `docs/specs/p6-07b-findable-floor.md` r3. Written from the spec alone on branch `p6/07b-tests` at generator
0.51.0; the implementation branch and the lead's prototypes were not read.

## Files

- References: `p6_04a_prizes_reference.py` and `p6_07_hooks_reference.py` gain `use_052()` (8.5 with rec, classes,
  offers, keys k1 to k12, guards and counts; the hook rules 6.1 to 6.5, A1 and A2). New driver
  `worldgen/tests/reference/p6_07b_floor_reference.py`: `golden [--check]`, `identity [--check]`,
  `check-world <db> [--tuning shipped|floor-small|floor-miss|hooks-polish|DIR]`, `census`, `selfcheck` (0 failures),
  `fixtures`, `inputs`, `grids`.
- Fixtures (14.3): `worldgen/tests/data/floor/derive/prizes.toml` (floor-small), `floor/miss/derive/prizes.toml`
  (floor-miss), `floor/hooks-polish/derive/hooks.toml`; hand grids `floor/grids.txt` (53 grids, 193 hand-worked
  `expect` lines) and `floor/hooks-grids.txt` (26 grids). One expect line in grid `offers` (pick 3) was wrong by hand
  (k3 decides: the mine's event equals the forge event) and was corrected after the reference ran; it says so.
- Goldens: `worldgen/tests/golden/p6-07b-floor.txt` (constants, fields, absent values, keys, shipped values, the
  grids' base tuning, loader messages, fixture values, 1,170 grid and 57 hook-grid lines, world cases floor-small and
  floor-miss 0 to 2 and hooks-polish 0 to 2 at 512, shipped 0, 1, 25 at 1024); `p6-07b-identity.txt` from 0.51.0
  (shipped 0, 1 and **5** at 1024; seed 5 has F = 12, the first F >= 4 seed among the 0.51.0 worlds).
- C++: `p6_07b_checks.hpp` (no new API), `p6_07b_api.hpp` (switch `UNMAPPED_P607B_API`, commented out),
  `p6_07b_api_impl.hpp` (GUESS: the SitesResult count members, `check_hooks_input`, the relation order a grid passes),
  tests `derive_floor_p607b_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`, `_property_test.cpp`,
  `tools/worldgen-cli/tests/cli_floor_test.cpp` (own switch). CTest entries `worldgen-tests-floor`, `-floor-unit`,
  `-floor-golden`, `-floor-property`, `worldgen-tests-slow-floor`, `worldgen-cli-tests-floor`; partition checks pass.
  Before integration the fixture, golden-form and grid cases run; the rest return with a MESSAGE. The impl header
  has not been compiled (it needs the new API).

## Census (200 default 1024 worlds, the 0.50.0 sweep, identical history and prizes rows)

| # | Bound | A (0-99) | B (100-199) | Pooled | Verdict |
| --- | --- | --- | --- | --- | --- |
| FF1 | >= 4 findables, short 0 | 0 below | 0 below | 0 | met |
| FF2 | 93 worlds, 187 items expected | 45 / 93 | 48 / 108 | 93 worlds / **201 items** = need | worlds met; items differ from the spec's 187 |
| FF3 | floor items hooked 100% | 93/93 | 108/108 | 201/201; no world below min(F,4) | met |
| FF4 | >= 95% guarded | 100% | 99.1% | 99.5% (g0 130, g1 42, g2 21, g3 4, none 1) | met |
| FF5 | reported | 611 -> 702 of 3,350 | 587 -> 693 of 3,182 | 1,198 -> 1,395 of 6,532 | |
| FF6 | after <= before | 273 | 256 | undead 529 unchanged | met |
| FF7 | spread | 0 misses | 0 misses | by source 16:105 17:62 18:2 20:1 5r:31 | met |
| FF8 | listed | 25 | - | seed 25 only | |
| FF9 | arms/armour <= 45% | 28.0% | 32.4% | 30.3% | met |
| FF10 | top kind <= 60% | 57.1% | 54.7% | wolves 55.8% | met |
| FF11 | q >= 2 a third | 65.6% | 52.8% | 58.7%; q3 1.5% | met |
| HP1 | no realm giver | 0 | 0 | cult 73, fallback 44 | met |
| HP2 | before 16%, after reported | 17.7 -> 17.7% | 21.6 -> 21.6% | 19.5% -> **19.5%** | no change; see R3 |
| HP3 | no shared ruin/event | max 3 | max 3 | median 3 | met |
| HP4 | <= 3 | 3 | 3 | cap removed a row in 101 worlds | met |
| HP5 | before 1,349 | 948 -> 1,582 | 855 -> 1,574 | **875** -> 1,576 | before differs from spec |
| HP6 | HK1 min 10, HK4 min 4 | 10 / 5 | 11 / 5 | hooks min 10, templates min 5, short 0 | met |

Poorest world: findables 4 (many seeds), non-arms findables 0 (seeds 25, 47, 173), inhabited dungeons 1 (seed 100),
hooks 10 (seed 25), templates 5. Invariant failures 0. SZ not measured (no 0.52.0 build).

## Readings for the lead

- R1 (FL-T1): under `use_052()` the shipped tuning is the spec's table (game/data lacks the fields before integration).
- R2: 5r is offered even when the smithwork chance is 0 (4.3 reads as a floor-only path).
- R3: HP2 is unchanged in every world: `lair_raid_first` reorders T16 candidates but the cap is rarely reached, so the
  rows cited do not move. Worth checking against the engineer's count.
- R4: barrow levels have no goal term (P6-04 4.7 formula) while 4.7 says "a barrow's new goal adds one".
- R5 (FL-T4): every fallen fortress has kind >= 3, so source 16's quality step always holds; the capital term is redundant.
- R6: source 19 is offered only at barrows that are dungeons (L-S7), mostly restless dead.
- R7: invariant 1 compares dungeons not chosen by the floor modulo prize-id renumbering, and excludes 8.4's old item.
- R8: the identity golden keeps the `schema` line (14.4 literally), unlike P6-07's.
- R9: F1 to F3 are checked as substrings of the reader's first error (its prefix is not specified).

Not covered: invariant 8 (left to the P6-04a and P6-07 property entries), the faction-cap exemption of floor rows (no
grid), H4 for A2 (world-dependent), A7.
