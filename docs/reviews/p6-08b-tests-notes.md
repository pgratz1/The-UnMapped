# P6-08b richer race kits [B]: test writer's notes

Spec: `docs/specs/p6-08b-richer-race-kits.md` r1, part [B] only, with section 27's open points and section 28's questions as recommended (Paul, 2026-12-18). Written from the spec alone, before the implementation, on generator 0.54.0.

## Files

| File | What |
|---|---|
| `worldgen/tests/reference/p6_08_plans_reference.py` | `--055` (`use_055()`): every [B] rule in integers. Commands `golden`, `vectors`, `fixtures`, `selfcheck`, `check-world` (invariants 1 to 15), `census` (PB1 to PB11, PN11, fronting, crossings, floor, fill, lots by kit), `draw`, `identity`. Without `--055` it is the P6-08 reference and still reproduces `p6-08-plans.txt` ("golden: same"). |
| `worldgen/tests/golden/p6-08b-plans.txt` | Vectors (within, fronting, fill, midpoints, strictly inside, chords, lots, `lot_quads`, kit civic blobs, A2), the 24 example, 6 hand grids, 35 reader lines, constants, the 100 fields, 42 kit fields, 109 meta keys, absent values, and 12 world cases: plans-small 0 to 4 at 512, shipped 0 and 1 at 1024, plans-054, -frontage-off, -floor seed 0, plans-sliver seed 1 and the ferry root seed 251 at 512. |
| `worldgen/tests/golden/p6-08b-identity.txt` | Recorded with the 0.54.0 CLI: every `hash --detail` line except `file`, `schema`, `table meta` and the three plan tables, and both history reports, for shipped 0 and 1 at 1024. |
| `worldgen/tests/data/plans/grids-p608b.txt` | Hand grids B1 to B6. |
| `worldgen/tests/data/plans/p608b-{small,054,frontage-off,floor,sliver}/` | Whole `derive/plans.toml` and `plan_kits/*.toml`. `p608b-054` omits every new field. |
| `worldgen/tests/derive/p6_08b_checks.hpp` | A C++ port of the new primitives, the golden readers, and scans of invariants 10 to 15. |
| `worldgen/tests/derive/p6_08_checks.hpp` | `scan_invariants` gains `ScanRules`. The defaults are P6-08's. P6-08b withdraws the seat-slot exemption under frontage 1, tests access lanes as lanes (B-22), and applies `gate_shore_m` with the segment test (4.2). |
| `worldgen/tests/derive/p6_08b_api.hpp`, `p6_08b_api_impl.hpp` | The adapter, switched by `UNMAPPED_P608B_API`, which is not defined. |
| `worldgen/tests/derive/derive_plans_p608b_{test,unit_test,golden_test,property_a_test,property_b_test}.cpp`, `p6_08b_property_common.hpp` | The doctest tests. |
| `tools/worldgen-cli/tests/cli_plans_p608b_test.cpp` | Report v14 lines checked against the stored tables, `render --plan` on a ruin and a dwarf hold, and the slow identity test. |

CMake: shards `plans-p608b`, `-unit`, `-golden`, `-property-a`, `-property-b`; `SLOW slow-plans-p608b` (suite `plans-p608b-slow`); CLI shard `plans-p608b`. The CLI slow suite `plans-p608b-cli-slow` runs in `worldgen-cli-tests-slow-other`.

## What ran

- **Reference against 0.54.0.** The 0.54.0 golden check gives "golden: same". In `--055 selfcheck`, every check passes. The selfcheck covers:
  - every number of 24;
  - within, fill and the order and kit checks;
  - A2;
  - plans-054 equal to the stored 0.54.0 tables;
  - the reader against its own rows;
  - the hand grids B1 to B6.
- **Census (seeds 0 to 9 at 512).**

  | Measure | Result |
  |---|---|
  | PB1 landmarks unreached | 0 |
  | PB5 seats, temples and guild houses fronting directly | 194 of 194 |
  | PB10 field gates near water | 0 |
  | PB11 recentred plans | 129, with no fill fallen |
  | floor_missed | 17 |
  | civic_unplaced | 2 |
  | access lanes | 0 to 2 per world |

  Invariants 1 to 9 pass. Before B-28, invariant 10 failed 6 times, always a street through a burial ground.
- **C++.** The new tests compile and run before integration on `linux-gcc-release`, built from this worktree only. The partition checks were run as well. The port-against-golden cases pass:
  - the vectors;
  - the 24 example;
  - the civic blobs;
  - the golden's structure;
  - the fixture files.

  Every engine case returns with "not integrated". Results: 23 cases and 353 assertions pass; the CLI file's 2 cases pass with nothing checked; both partition checks pass. The P6-08 unit and property-a files, run again after the `ScanRules` change, pass all 11,027 assertions. `p6_08b_api_impl.hpp` is not compiled while the switch is off, so its GUESS signatures are untested.

## Readings (need a lead ruling where marked)

1. B-1. `gate_shore_m` 16 equals the absent rule. The segment from W_k to the shore point is tested only when the value is above 16.
2. B-2. With `tunnel` 0, every plot needs built corners under frontage 1.
3. B-3. The range "0, 2 to 8" for `tunnel` refuses 1.
4. B-4. Recentring candidates are offsets about the anchor (0, 0).
5. B-5. Stage-2 ray slots run size by size. The first fitting slot in key order that passes (a), (b) or (c) wins.
6. B-6. After 5.5, the square is placed again only if `square_floor` ≥ 6. A failure counts in `floor_missed`.
7. B-7. Under frontage 1, stage 3 removes the square only when it is at C with axis k0. A floor square placed elsewhere stays.
8. B-8. A cut with i = 0 drops the piece.
9. B-9. Square-front slots use k0 + 4j.
10. B-10. Civic ray keys use 1 for "square front".
11. B-11. The civic order is the first n_c non-zero entries.
12. B-12. `landmarks_by_access` is counted on the final parts. A plot counts when it fronts, would not front without its own lane, and has a lane.
13. B-13. `landmarks_unreached` is counted on the final parts.
14. B-14. Closed ring streets are treated as polylines for lots.
15. B-15. A lot run's owner id is per maximal run. A lot's orientation comes from its first three corners.
16. B-16. **Lead.** The end-year check is in two places in the spec. Section 9 calls it PL2, "first, before PL1"; section 17 calls it PL0. The reference reads the tables' end year as max(phase.end_year) + 1, and runs the check after the kit check. The C++ corrupt copy moves the meta key `history_end_year` by -1 rather than moving the tables.
17. B-17. `lots_p50_town` counts standing towns with no lot as 0.
18. B-18. Access-lane pieces are ordered as they are listed. The square is piece seq 0.
19. B-19. The burial ground's lane is laid whatever `frontage` is.
20. B-20. plans-small at 0.55.0 is the shipped content (`p608b-small`). The old `small` directory is left as it was.
21. B-21. Invariants 10, 11 and 14 bind only with frontage 1. Under frontage 0, tunnels are laid but do not bind.
22. B-22. Access lanes (use 6) are tested in invariant 5 like grid streets and lanes, since a lane ends on its plot's edge.
23. B-23. **Lead.** The order check "centre_step_m is above centre_max_m" can never fire inside the ranges (4 to 32 against 48 to 128). It is tested only through an out-of-range meta value (33).
24. B-24. The new hand grids are in `grids-p608b.txt`, not `grids.txt`. Not built: an access lane to the square, a tunnel blocked by a hall, a 5.5 cut over a bridge.
25. B-25. Square-front τ range and the size list of 6.1 are taken as written.
26. B-26. A stored world does not show which plans were recentred. The C++ scan therefore only reports, and does not fail, any plan whose footprint misses its anchor. None did in 10 worlds at 0.54.0. Invariant 15 is bound exactly by the golden's per-plan hashes and by the reference's `check-world`.
27. B-27. `PlanDecayStyle` is read as "(i div 6) mod wall_mod < wall_keep_lt". "Outline only" at decay 3 is taken as full strength (plot16 = 16).
28. B-28. **Lead.** Invariant 10 does not exempt the burial ground, but section 3 does, because it stands on its tomb's cell without search. Streets cross it in 6 of 10 worlds. The reference and the C++ scan exempt it. The alternative is a generator rule that keeps streets off it.

## What integration must do

1. Bind `p6_08b_api_impl.hpp`. Every guessed signature there is marked GUESS. Then define `UNMAPPED_P608B_API` in `p6_08b_api.hpp` and in `cli_plans_p608b_test.cpp`.
2. Update the P6-08 tests. Their switch asks for 0.54.0 (`p6_08_api.hpp` `live()`, `cli_plans_test.cpp`). Move it to 0.55.0. The P6-08 golden's shipped-world lines must then be re-recorded by the reference, not by C++ (25.3). Its fixture lines (`plans-r2`, `crowd`, `nowall`) hold only if those fixtures lack the new fields. Otherwise, retire the superseded P6-08 cases.
3. Re-record the older goldens that carry 0.54.0, schema 30 or report v13 by L-M1, from their Python references and with version constants only:
   - `p3-07-report.txt`
   - `p4-04-markers.txt`
   - `p4-05-browser.txt`
   - `p6-02-roads.txt`
   - `p6-04a-prizes.txt`
   - `p6-06a-ferries.txt`
   - `p6-07-hooks.txt`
   - `p6-07a-rock.txt`
   - `p6-07b-floor.txt`
   - `p6-08-plans.txt` (also its `table meta` and plan-table lines)

   Also check `p3-01-data.txt` and `p4-01-timeline.txt`: the shipped data's content hash moves with the new kit and tuning fields.
4. Bind the grid seam (`engine_grid_lines`) to compare the hand grids. Until then they are checked by the reference only.
5. Record a hash case if validation lacks a witness (25.5). In the golden worlds, access lanes are rare (0 to 2 a world) and the wayshrine almost never appears.
