# P6-01 carried follow-ups: determinism audit

Change: `git diff fcc864b2..HEAD` on `p6/01-followups` (head 90817262), production code and data (`worldgen/include`,
`worldgen/src`, `tools/worldgen-cli`, `game/data`, `tools/lint`). Spec `docs/specs/p6-01-carried-followups.md` r1
with lead rulings L-1 to L-4. Generator 0.43.0, schema 20, history report v22.

**Verdict: pass.** No blocking findings. Two advisories.

## What was checked

1. **I1, world bytes.** The only data change is `game/data/history/report.toml`, the templates of kinds 71 and 85
   (the substring of spec 1, nothing else in either line). Templates reach the file only through `event_kind.template`
   and the data's content hash; `content_hash` is written to `meta` and compared in `generate.cpp`, never fed to a
   draw or stream key. `kinds_orders.cpp`'s range change (`world_orders_max` 1 to 64 becomes 1 to 12) only refuses
   input; the shipped value is 12. No other production file is on the generation path: `event_catalogue.cpp`'s
   changes are in `HistoryView::load` and three read-only gate functions, `vassalage_checks.cpp` is a reader check,
   and `history_report.cpp`, `geography.cpp`, `layer_catalogue.cpp` are inspection. `HistoryView::load` is called only
   from `inspect/history_report.cpp`, `history/timeline.cpp` and the viewer, never by a stage.
2. **Goldens.** Every changed line in the re-recorded goldens is of an allowed class (spec 11.1): content hashes
   (`p3-01-data.txt`; `fa-04-orders.txt`'s two `fixture` lines, the 4.2 fixtures at 12), `table event_kind` only in
   `p3-04`, `p3-05` and `p3-06`, `table meta` in `p3-07`, `p4-01`, `p4-04`, `p4-05`, report and browser hashes, and
   `fa-05-close.txt`'s two template lines and `vector battle_template`. A script applied the old-to-new clause
   rewrite to each of the 122 changed rendered sentences of `p3-06-conflict.txt`: all 122 equal the new line exactly,
   so no other word of any sentence moved. The tests notes name the references each file was recorded from; the one
   C++ literal pair corrected at integration (`history_report_v3_test.cpp:316-317`) was re-taken from
   `p3_report_reference.py`.
3. **`HistoryView::load` first error** (`worldgen/src/history/event_catalogue.cpp:1198-1207`). It calls
   `read_history_tables` first and returns any error other than `history_missing` unchanged. No recursion:
   `read_and_check` (`digest_tables.cpp`) and the subsystem check files never call `HistoryView::load` (only
   comments name it). The digest's check sequence is a fixed series of calls; messages are built from integers and
   escaped text with no locale, float or container order. `read_history_tables` catches the same exception types
   the view does (`Corrupt`, `db::Error`, `bad_alloc`), so the returned code is the same on every platform.
4. **Single relation read** (`event_catalogue.cpp:1466-1486`, `:1581`). The vector is read once at the earlier point
   and bound by reference at the later one; same rows, same order, same error point.
5. **Order-master index** (`worldgen/src/inspect/history_report.cpp:1242-1275`). `OrderMasters` is a `std::map` keyed
   by order id holding `(year, figure)` in ascending event id. `report_master_of` keeps the last entry with
   `year <= y` without breaking early, which is exactly the old scan's result whatever the year order. No unordered
   container, no pointer key. Report text is unchanged (spec 7: every report golden unchanged but for the 71/85
   sentences and `meta`, confirmed in 2).
6. **Height helpers** (`worldgen/include/worldgen/stages/elevation.hpp:637-652`). `height_mm(std::int32_t)` and
   `water_depth_mm(std::int32_t, std::uint8_t)` widen before the multiply (`std::int64_t{e}`), exact for every
   argument. The deleted `std::int64_t` overloads make an `int64_t` argument fail on every compiler; `long` on MSVC
   and `long long` on Linux are ambiguous and also fail, so no platform silently narrows. No caller outside the header
   (`worldgen/src`, `gdext`, `tools`). `static_assert(TAN_SCALE2 <= (INT64_MAX >> 34))` at
   `worldgen/src/inspect/geography.cpp:495` holds (10^8 < 2^29) and `<limits>` is included (line 8); the header text
   (`geography.hpp:204-206`) matches `require_s2`.
7. **Catalogue gates** (`event_catalogue.cpp:994-1006`, `vassalage_checks.cpp:435-436`). `catalogue_from_042` is the
   former inline test (`battle` holds `ordered`, `value_seq > 0`) by name; `find`, `find_role` and `value_seq` are
   `noexcept` linear scans of vectors.
8. **`water_depth` text** (`layer_catalogue.cpp:393-403`): integer-only (`land_metres2`, `tenths`, which handles
   `INT64_MIN` through `magnitude`); viewer and legend text, not in `report` or `hash`.
9. **Lint.** `python3 -B tools/lint/determinism_lint.py --self-test`: 26 snippet files, 0 failures. Plain run: 217
   C++ files, 16 CMake files, 0 findings. No float, `<cmath>`, `<random>`, unordered container, time, environment,
   thread or new compiler flag in the diff. No lint rule added: the change introduces no new pattern worth banning.

## Advisories

- **A1** `worldgen/src/inspect/history_report.cpp:1834-1837`, `:2037-2038`. `BlockBuilder` builds its own index
  lazily and stores `masters_ = &own_masters_`, a pointer into itself, while the class keeps its implicit copy and
  move. Every use today is a temporary (`:2230`, `:4178`), so it is safe; a copy or move made after the first `build`
  would read the source's index (or a dangling one). Fix: delete the copy and move operations of `BlockBuilder`, or
  hold an `std::optional<OrderMasters>` and resolve the pointer at each use.
- **A2** `worldgen/src/history/event_catalogue.cpp:1203`. `HistoryView::load` discards the full `HistoryTables` it has
  just built, and `load_history` and `build_history_report` already built one, so the tables are read three times on
  the report path and twice in the viewer's load. Deterministic, and the spec accepts the cost with a 0.05 s bound for
  `report --history` (validation's measure); noted because the viewer's load of a large world doubles in reading time
  and a later stage may want a `load(world, const HistoryTables&)` form.

## Blocking findings

None.
