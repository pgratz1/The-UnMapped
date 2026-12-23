# P6-09 site plans: integration notes

Spec `docs/specs/p6-09-site-plans.md` r2. Branch `p6/09-site-plans`, on top of the merge 8533ba72 (engineer 46db67db, test writer ee5a3077).

## Status: not finished

The run was stopped during the first full test build: the session's background build of `linux-gcc-release` was killed by the host when the machine ran low on memory (at object 231 of 474), and the agent is told not to restart it unasked. What is and is not verified:

| Item | State |
| --- | --- |
| Engine against the reference, `check-world --cli` on seeds 0 to 19 at 1024, shipped data | **0 differences on all 20** (rows of the nine tables, the 50 meta keys, the reference's invariant scan and floor, the `[structures]` report block). Run on the engine as committed here, `worldgen-cli` of `linux-gcc-release` |
| Reference `selfcheck`, `golden --check`, `identity --check`, `grids --check` | pass, byte for byte (the stage golden re-recorded from the reference, see L-1 to L-3) |
| `determinism_lint.py` | 0 findings |
| `UNMAPPED_P609_API` | switched on in both files; **the adapter `p6_09_api_impl.hpp` has not been compiled yet** |
| The seven P6-09 CTest entries and the two partition checks | **not run** |
| `linux-clang-release` build and entries; GCC against Clang `hash --detail` on seeds 0 to 4 after the last engine change | **not run** |

Next step for whoever continues: `cmake --build --preset linux-gcc-release`, fix what the adapter does not compile, then `ctest --test-dir <build> -R 'structures|partition'` (the script used is described at the end).

## Disagreements and proposed rulings

Round 0 (engine 46db67db against the reference as written): 7 to 17 differences on each of 20 worlds, of four kinds. After the changes below: none.

**L-1. The occupant of a site with no dungeon row is its creature place (reference fixed).** Spec 2 is clear: a tenant or successor place, else the dungeon's inhabitant; "for a site with no dungeon row, type 8 with the place id when `CreatureIndex::of_site(site)` exists (a haunt)". The reference took only places of role 1 or 2, so it missed every haunt: no kind-2 item, state 2 or 3 where 12.1 gives 5 taken, and fewer burrows (155 invariant lines, the `structure` state column and `structures.burrows` in 17 of 20 worlds). The reference now follows `CreatureIndex`: the place of smallest id at the site. Engine unchanged.

**L-2. The entrance link runs from the entrance ground to main level 1: `level` = b, `to_level` = b + t (reference fixed).** The spec gives `to_level` −1 for a hold (10.1) and the parent room's level for a child mine (10.6) but no `level` for the ordinary entrance. The engine wrote (b, b + t), the reference (b + t, b + t), which differ when t = −1 (a structure under a plot, a stair down). The engine's reading is the same rule for the three cases (hold 0 to −1, child mine parent level to one below, site b to b + t) and agrees with 5 ("index 0 at the entrance ground") and with 9.6's "`level` the level of the entrance". The as-built spec should state it in 6 or 12.5.

**L-3. A plan tunnel whose plot has no room gives no link (reference fixed).** 10.2 says `b` is "the room of the plot it serves". The reference fell back to room 1 (a link from room 1 to itself); the engine skips the tunnel. A self-link carries nothing and the skip keeps ST7 simple.

**L-4. A below plot of a hold that no hall tunnel serves gets no room (engine fixed; the lead's ruling (a), test reading 14).** The engine gave such a plot a room and an invented plan-tunnel link with `part` 0 (engineer reading 3). `structures_hold.cpp` now lays a room only for a below plot that some hall tunnel (kind 11, use 1) names; the invented link is gone. A loop tunnel does not make a plot served. **This changes world bytes against 46db67db** (`structure_room`, `structure_link` and, through seat and great hall picks, possibly `structure_item` of holds with such plots; 12 of 20 sample worlds). 10.2 should say it.

**L-5. `structure.layout_seed` of a site-owned structure is `layout_seed(seed, owner)` in the stage and the reader, and an input in a hand-made world (engine: new optional input).** Spec 12.4 says "the owner site's (`site_layout`)". P6-04 stores exactly `layout_seed(seed, site)` there, so engineer reading 16 gives the same value on every generated world (confirmed by the 20 worlds). The hand grids give each site its own seed, which the engine could not take. `StructureInputs` gains `layout_seeds` ((site, seed), ascending; empty in the stage and the reader, where the function is used). No world byte moves by this.

**L-6. A zero-width hold gallery or plot box is widened by 1 m on the high side (both sides already agree; the lead's ruling (b)).** For the as-built spec, 10.2 and 10.3.

**L-7. The seams of spec 18 as built.** The engine has no `derive_structure_on_grid`, `structure_winding` with injected laterals, or field tables with member pointers. The adapter binds instead to: `StructureInputs` filled by hand with `derive_structures` (the hand grids; the mapping of grid lines to rows is described at `fill_grid`), `structure_outline` with the eight cuts computed from the test's pick, `structure_winding_spacing` and `structure_winding_points` (the points of a winding passage are compared only through the hand grids and world cases), `structure_kit_values_problem`, `structures_order_problem` (first message only), `structure_catacomb` (nullopt = no catacomb), and the indexed field getters and setters. The as-built spec 17.5 and 18 should list these names. `render_structure`'s "every level" value is `STRUCTURE_ALL_LEVELS` (1000).

Rulings (c) (engineer reading 18, ST13 on a plain form) and (d) (engineer reading 19, family 5 as a cross check) needed no change.

## What changed, by side

- Engine: `worldgen/src/derive/structures_hold.cpp` (L-4, world bytes), `worldgen/include/worldgen/derive/structures.hpp` and `structures_grow.cpp` (L-5, no world byte).
- Reference: `p6_09_structures_reference.py` (L-1, L-2, L-3).
- Golden: `worldgen/tests/golden/p6-09-structures.txt` re-recorded **from the reference only** (`golden`), 184 lines moved: the world cases (occupants, entrance levels) and the hand grids' entrance rows. `p6-09-identity.txt` and `grids.txt` and the fixtures are unchanged.
- Tests: the switch in `p6_09_api.hpp` and `cli_structures_p609_test.cpp`; `p6_09_api_impl.hpp` rewritten against the real API. No test case edited.
- Data: none.

## Open

1. Everything in the "not run" rows above. In particular the hand grids have never met the engine: the grid lines give each plot a `below` flag, which the engine derives from the plan kit and the surface part (`PlanIndex::below`); if a grid's flag and geometry disagree, that grid will differ (the adapter keeps the flags in `below_flag` but does not yet compare them). The grid ground also differs in one detail to watch: the engine's `in_map` is X < 16 n, the reference grid's is X ≤ M.
2. Reader cases: the 38 corrupt copies of the golden's `reader_sql` lines were chosen from the reference's rows; their messages have not been compared with the engine's ST texts.
3. Engineer reading 1 (chronicles derived before `hooks`; `--until structures` with a hand-made hooks tuning) is untouched and still wants a sentence in the spec.
4. The engine's entrance-link rule for a way-in burrow and the cross burrows agreed with the reference on the 20 worlds, where burrows between structures did not occur; the hand grid `undercroft_dug_necropolis` is the only cover and has not run.
5. No test that the older identity goldens exclude the nine tables (another agent's task).

## How it was run

Worlds and logs: `~/.cache/the-unmapped/out/p6-09/integration/` (`worlds/s<seed>-1024.db`, `cw-<seed>.txt`). One script built `worldgen-cli`, generated the 20 worlds and ran `check-world <db> --cli <cli>` on each; a second builds a preset and runs `ctest --test-dir <build> -R 'structures|partition' -j 5`.
