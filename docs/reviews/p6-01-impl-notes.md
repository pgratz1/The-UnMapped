# P6-01 implementation notes (generator engineer)

Spec: `docs/specs/p6-01-carried-followups.md` r1 with the lead rulings L-1 to L-3 (section 17). Generator 0.43.0,
schema 20 unchanged, history report v22 unchanged, 141 kinds, 158 streams.

## Invariant I1 check

Run with `linux-gcc-release` 0.43.0 against the 0.42.0 CLI of the `linux-gcc-release-gdext` tree of the main
checkout (`worldgen-cli 0.42.0 schema 20`), each with its own `game/data` (0.42.0's taken from c1c33822 by
`git archive`), on `--seed 42 --map-size 512` and `--seed 1 --map-size 1024`. Of the 62 lines of `hash --detail`,
only `file`, `table meta` and `table event_kind` differ in both worlds. Read row by row (Python `sqlite3`), the 141
`event_kind` rows differ only in the `template` column of rows 71 and 85. In `report --history --level full` the
only differing lines are `generator_version` and rendered 71 and 85 sentences, every one of which now holds
` fought on the winning side` (29 lines at seed 42, 5 at seed 1); no 71 or 85 line holds ` at its side`.

## Readings

- **I-1 (1, test data roots).** The two templates were edited in `game/data`, `worldgen/tests/data/geo/` and
  `geo-small/` (both byte-identical copies of the shipped `report.toml`) and in the C++ copy
  `worldgen/tests/p3_01_history_data.hpp`. The helper `with_p506_templates` (`p5_04_alliances_data.hpp`), which
  inserts the order clause into every battle template of an older listing, now inserts 1's clause into a template that
  holds `{winner_ally:with}` (kinds 71 and 85) and FA-05's into the others. The fixtures H22 to H31 are untouched (1).
- **I-2 (1, FA-05's test adapter).** `fa_05_api.hpp` keeps `ORDER_CLAUSE` and `battle_templates_042()` as the 0.42.0
  text and gains `ORDER_CLAUSE_ALLIED`, `order_clause_of(kind)` and `battle_templates_043()`. The FA-05 tests that read
  the shipped data or render generated worlds (the template rows of the golden's `template` tags, the
  `vector battle_template` lines of `fa_05_checks.hpp`, the 2.2 data case and the rendered-battle case) now expect
  0.43.0's text; the golden `fa-05-close.txt` itself is re-recorded by the test writer from the reference (11.1).
- **I-3 (4.2).** The fixtures `orders-small.toml` and `orders-forced.toml` are set to 12 here (the loader refuses 24
  now, so every test on them would fail otherwise); `fa_04_api.hpp`'s bound and `history_orders_data_test.cpp`'s
  expected fixture value follow. `fa_04_orders_reference.py` (`world_orders_max=24`, bound 64) is left to the test
  writer, who owns the reference and the 4.2 count.
- **I-4 (5).** The digest reader runs at the very start of `HistoryView::load`, before the catalogue read, and any
  error other than `history_missing` is returned unchanged. On a file without history (P0 empty, `--until regions`)
  the view goes on as at 0.42.0.
- **I-5 (7 item 1).** The master index (`OrderMasters`, a `std::map` from order id to (year, figure) in ascending
  event id) is built once in `Report`'s constructor and passed to each `BlockBuilder`; a `BlockBuilder` made alone
  (`civilization_block`, the browser) builds its own once, on its first realm block that reaches the orders line.
  Events of the two kinds whose `order` role is absent land under id 0, which no order has, as before.
- **I-6 (7 item 2).** The relation rows are read once at the relation check (the earlier point), and the P5-04 9.1
  block uses the same vector; a read error therefore surfaces at the same point as before.
- **I-7 (9.2).** `height_mm` and `water_depth_mm` take `std::int32_t`, with deleted `std::int64_t` overloads. The
  existing test `p1_07_mountain_height_test.cpp` looped over `std::int64_t` values and now loops over `std::int32_t`
  (the only change it needed). A `std::uint32_t` argument is ambiguous and also does not compile; there is no caller.
- **I-8 (10).** The library part of section 10 (`format_layer_value("water_depth", v)` in
  `worldgen/src/inspect/layer_catalogue.cpp` and its header comment) is built here, since it is `worldgen/` code; the
  viewer's headless-check literals under `gdext/` are left to the viewer engineer. The existing literals in
  `inspect_layer_catalogue_test.cpp` (the format table and the grey legend's max row) and in
  `p1_07_mountain_height_test.cpp` take the new texts. -5 gives `-0.5 m deep`.
- **I-9 (version strings).** Test literals that state the current generator version (`GENERATOR_SPEC` of the
  adapters, meta and `--version` texts) move to 0.43.0; the version lists of `fa_01_api.hpp` and `fa_03_api.hpp`
  gain 0.43.0 (no history change). Hash literals over the version or the content hash are not touched (see below).

## Files changed

- `worldgen/include/worldgen/version.hpp`: 0.43.0.
- `game/data/history/report.toml`: templates of kinds 71 and 85 (1).
- `worldgen/tests/data/geo/history/report.toml`, `worldgen/tests/data/geo-small/history/report.toml`,
  `worldgen/tests/p3_01_history_data.hpp`: the same two edits.
- `worldgen/src/data/kinds_orders.cpp`: `world_orders_max` 1 to 12 (4).
- `worldgen/tests/data/orders/orders-small.toml`, `orders-forced.toml`: `world_orders_max` 12 (4.2).
- `worldgen/src/history/event_catalogue.cpp`: `HistoryView::load` runs the digest reader first (5); one relation read
  (7.2); `catalogue_holds_value`, `catalogue_holds_role`, `catalogue_from_042` (6).
- `worldgen/include/worldgen/history/event_catalogue.hpp`: declarations of the three gate functions (6).
- `worldgen/src/history/vassalage_checks.cpp`: V14 uses `catalogue_from_042` (6).
- `worldgen/src/inspect/history_report.cpp`: `OrderMasters` index for `report_master_of` (7.1).
- `worldgen/src/inspect/geography.cpp`: `static_assert` on `TAN_SCALE2` (9.1).
- `worldgen/include/worldgen/inspect/geography.hpp`: `true_tan4` guard text (9.1).
- `worldgen/include/worldgen/stages/elevation.hpp`: 32-bit `height_mm`, `water_depth_mm`, deleted 64-bit overloads (9.2).
- `worldgen/src/inspect/layer_catalogue.cpp`, `worldgen/include/worldgen/inspect/layer_catalogue.hpp`: the
  one-argument `water_depth` text (10).
- Tests, for the spec's changes only: `fa_05_api.hpp`, `fa_05_checks.hpp`, `history_close_fa05_test.cpp`,
  `p5_04_alliances_data.hpp` (templates); `fa_04_api.hpp`, `history_orders_data_test.cpp` (bound);
  `inspect_layer_catalogue_test.cpp`, `p1_07_mountain_height_test.cpp` (texts, 32-bit loop, version); version strings
  in the files listed by I-9.

## Tests still failing on values only the test writer or validation records

`linux-gcc-release` and `linux-clang-release` build with no warning; the determinism lint (self-test and plain run)
passes with 0 findings. `ctest` gives the same 19 failing entries on both presets (104 of 123 pass):
`worldgen-tests-engine-worlds`, `-engine`, `-engine-r12`, `-peoples`, `-conflict`, `-conflict-worlds`, `-balance`,
`-history-report`, `-timeline`, `-markers`, `-browser`, `-relations`, `-alliances`, `-orders-golden`, `-close`,
`-other`; `worldgen-cli-tests-history-settings`, `-conflict`, `-other`.

Every failing line but two compares with a recorded value that moves with 0.43.0: the content hash of `game/data`,
`geo` and `geo-small` (`p3-01-data.txt` and the C++ literal in `history_alliances_data_test.cpp:341`), `table meta`
and `table event_kind` lines and world hashes (`p0-worlds` style literals in `cli_p1_generate_test.cpp`,
`stages_pipeline_test.cpp:496` and `:509`, `db_determinism_test.cpp`, `cli_golden_test.cpp`), the report and
browser hashes over the rendered 71 and 85 sentences (`p3-07-report.txt`, `p4-05-browser.txt`, `p4-04-markers.txt`,
the timeline golden's `meta`, `history_report_v3_test.cpp:316`), the table hashes of `p3-04`/`p3-05`/`p3-06`, and
`fa-05-close.txt`'s template and vector lines (`history_close_fa05_test.cpp:284`, `:308`).

The two others follow from section 5, not from a golden (a spec gap, below):
`history_engine_property_test.cpp:371` (in `-engine`: synthetic engine worlds with a stub geography; the digest
refuses them with `corrupt table 'region': row 1: biome 3 is not a biome`, so `HistoryView::load` now refuses them
too) and `history_engine_r17_test.cpp:180` (in `-engine-r12`: an event of year 5 appended after later events; the
digest refuses the year order). The view used to accept both files.

## Spec gap

Section 5 says a file the digest accepts and the view refuses is unchanged, and that tests expecting a view-only
message take the digest's message. It does not cover the converse that the two failures above show: files that the
digest refuses but the view used to load (test-built worlds with a partial geography or an out-of-order log) are now
refused by the view. No generated world is such a file. The test writer can build those worlds so that the digest
accepts them, or the spec can name these cases; I left the tests as they are.
