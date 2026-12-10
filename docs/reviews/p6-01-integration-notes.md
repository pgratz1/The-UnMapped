# P6-01 carried follow-ups: integration notes

Spec `docs/specs/p6-01-carried-followups.md` r1 with lead rulings L-1 to L-4. Branch `p6/01-followups`: `p6/01-impl`
(e9b2f121) and `p6/01-tests` (1d710dd5) merged; generator 0.43.0.

## Merge (nine conflicted test files)

- `fa_01_api.hpp`, `fa_03_api.hpp`: the accepted-version lists take the test writer's side (0.43.0 alone; no test
  still needs 0.42.0).
- `fa_04_api.hpp`, `history_orders_data_test.cpp`, `history_alliances_data_test.cpp` (content hash of `game/data` at
  0.43.0, from `p3-01-data.txt`), `inspect_layer_catalogue_test.cpp`, `p1_07_mountain_height_test.cpp`: the test
  writer's side (same values, the test writer's comments).
- `fa_05_api.hpp` (merged without a conflict marker, but with two definitions of `order_clause_of`): one design kept,
  the engineer's: `battle_templates_042()` is the 0.42.0 text and `battle_templates_043()` the shipped 0.43.0 text
  (71 and 85 with `ORDER_CLAUSE_ALLIED`); the test writer's `ORDER_CLAUSE_P601` block is gone. The users
  (`fa_05_checks.hpp`, `history_close_fa05_test.cpp`) read 043 where they mean the shipped text, so the conflicted
  hunks of `history_close_fa05_test.cpp` take the engineer's side.
- `p5_04_alliances_data.hpp`: the engineer's test for the allied clause (`{winner_ally:with}`); both markers are in
  kinds 71 and 85 only, so the result is the same.
- `p6_01_api.hpp`: every guess (namespace `worldgen::history` for the three gate functions, the int32 `height_mm` and
  `water_depth_mm` in namespace `worldgen` with deleted int64 overloads) matches the engineer's headers;
  `UNMAPPED_P601_API` is defined, so the cases that waited for the engineer now run.

## Lead ruling L-4 (spec 5: files the digest refuses that the view used to load)

Fixed on the test side, no production seam:

- `history_engine_property_test.cpp` (stub worlds, "biome 3 is not a biome"): the synthetic `regions` stage now also
  writes table `biome` from the shipped definitions (`biome_table_rows`), so the digest accepts the stub worlds; the
  test's checks are unchanged.
- `history_engine_r17_test.cpp` (an event of year 5 after the world's events of 5999): the year is the case's point,
  so the case now asserts the refusal (the view's error equals the digest's first error, `corrupt table 'event'`).
  Years as digits stay checked on 5999 by the first r17 case.
- Same defect class found at integration, not in the engineer's list: `history_engine_r19_test.cpp` (22.1's quiet
  row, 5000 to 5682, and 22.2's `refuge_hidden`, 5891 to 5990) now date the rows 5999 to 5999 (the templates are the
  point; expected texts follow); `history_conflict_r19_test.cpp`'s flare-up case dates its events 5999 (the notes hold
  no year); its declaration-note case needs the claim's earlier year, so it asserts the refusal as above.

## Values corrected from a reference

- `history_report_v3_test.cpp:316-317` (claim note on fixture h12-v3): the two SHA-256 literals re-taken from
  `p3_report_reference.py` (fixture h12-v3, the test's statements, `report --level summary|full`, default 0.43.0):
  `d52a4e75...` and `fb21ed18...`, equal to the C++ text.

## Notes

- `fa_04_orders_reference.py` keeps the bound 64 for `world_orders_max` in its field table (its fixture value is 12).
  No golden line depends on the bound (`fa-04-orders.txt` has none; `p6-01-followups.txt`'s `bound world_orders_max
  1 12` comes from the P6-01 reference), so it is left as is and noted for the next change to that reference.
- Section 10's viewer literals (`gdext/`) are the viewer engineer's, not touched.

## Left for validation

World-hash literals that move with 0.43.0 (the shipped content hash): `db_determinism_test.cpp:384` (five P0 cases),
`stages_pipeline_test.cpp:496` and `:509`, and in `worldgen-cli-tests-other` `cli_golden_test.cpp:132`/`:135` and
`cli_p1_generate_test.cpp` (lines 92 to 175), which read `p0-worlds.txt`. Also `p1-worlds.txt` and `p3-worlds.txt`,
the slow suite and the debug presets.
