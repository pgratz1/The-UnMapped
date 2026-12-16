# P6-07 quest hooks and placed chronicles: implementation notes

Generator engineer, branch `p6/07-impl`, from spec `docs/specs/p6-07-quest-hooks.md` r2 (sections 3 to 13 and 17).
Generator 0.51.0, schema 28, world report v10. No history byte changes.

## Files

New:

- `worldgen/include/worldgen/derive/hooks.hpp`: the public API of spec 11 (constants, `HookTemplate`, `hook_templates()`,
  `HookTemplateData`, `HooksTuning`, `hooks_fields()`, `hooks_tuning_from`, `HooksMeta`, `hooks_meta_keys()`,
  `hooks_meta_from`, `HooksInput`, `derive_chronicles`, `derive_hooks`, `quest_template_rows`,
  `quest_template_param_rows`, `hook_points_at`, `chronicle_tables_problem`, `hook_tables_problem`).
- `worldgen/src/derive/hooks_internal.hpp` (`HookFacts`, the shared lookups of spec 2; `Candidate`, `TemplateRun`,
  `HooksRun`), `hooks.cpp` (lookups, caps, T25, the floor, the order of 9.2, meta, the stage `run_hooks`),
  `hooks_templates.cpp` (the catalogue of 6.1 and the rules T1 to T24), `chronicles.cpp` (spec 4),
  `hook_checks.cpp` (C0, C2 to C6, H0, H2 to H9).
- `worldgen/include/worldgen/stages/hooks.hpp` (`HOOKS_STAGE`, `run_hooks`).
- `worldgen/include/worldgen/inspect/hook_index.hpp`, `src/inspect/hook_index.cpp` (`ChronicleIndex`, `HookIndex`, the
  words), `src/inspect/hooks_report.cpp` (`quest_hooks_section`, spec 13).
- `worldgen/src/data/kinds_hooks.cpp`: kind `quest_hook` with the kind check `quest_hook_catalogue`, schema
  `derive_hooks_schema`.
- Data: `game/data/quest_hooks/*.toml` (25 files) with copies in `worldgen/tests/data/{geo,geo-small,ferry}/quest_hooks/`;
  `game/data/derive/hooks.toml` with copies in the derive directories of `geo`, `geo-small`, `ferry`, `routes`, `sites`,
  `marks`, `prizes` and `spellbooks`.
- `worldgen/tests/p6_07_engineer_test.cpp` (engineer smoke checks; runs in `worldgen-tests-other`).

Changed: `db/schema.hpp` (schema 28, five DDL statements, 54 statements), `db/writer.hpp`, `db/reader.hpp`,
`src/db/writer.cpp`, `src/db/rows.cpp`, `src/db/writer_state.hpp` (rows, writers, readers);
`stages/stage.hpp`, `src/stages/stage.cpp`, `src/stages/pipeline.hpp` (the stage, its writers and the accessors
`artifact_kinds`, `dungeons`, `dungeon_prizes`, `spellbooks`); `derive/places.hpp`, `src/derive/places.cpp`
(`check_place_world`, `settlement_fate`, `ruin_site_of`); `src/derive/spellbooks.cpp` and `spellbook_checks.cpp` (call
`check_place_world`, 10.1); `data/schema.hpp`, `src/data/kinds.cpp` (registration); `version.hpp` (0.51.0);
`inspect/report.hpp`, `src/inspect/report.cpp` (v10, the two blocks after `[spellbooks]`); `worldgen/CMakeLists.txt`,
`worldgen/tests/CMakeLists.txt`; `tools/worldgen-cli/cli.cpp` (the `--until` help names spellbooks and hooks);
`docs/specs/schema.md` (version 28's row and the five tables, as spec 25 item 7 asks).

## Readings (where the spec allowed more than one)

1. Loader messages of `quest_hook` all start `quest_hook <id>: `: `unknown template`, `number <n> differs from the
   compiled number <m>`, `number <n> is also the number of <other id>`, and for a missing file (no definition index)
   `quest_hook <key>: template <key> has no data`. A bad `form` or title is the schema's own message (enumeration,
   string grammar "a title of 1 to 48 printable ASCII bytes"). The kind check is `quest_hook_catalogue`.
2. Every field of `derive.hooks` is optional with the shipped value as default (8.2 "an absent optional field gives the
   shipped value"); ranges as 8.2.
3. T16's raid filter reads `event.settlement`: kind 48 `monster_raid` has no `settlement` role.
4. "Latest" event = largest event id (spec 2's id ordering), also where a year order would agree.
5. R2 needs o's latest 139 with `outcome` 1 to exist; without one R3 applies. T12 without such a 139 and T13 without a
   139 with `outcome` 0 are skipped (`hooks.skipped` +1), since 5.4 says the event is never 0.
6. T3's parameter `taken` is the event chosen (h.`event` when no 112 qualifies), so it is never 0.
7. T5 with no event in a region, T2 with lair 0 (or a lair that does not exist) and T17 with event 0 are skipped
   (`hooks.skipped` +1).
8. A natural giver equal to the target fails its test (5.2 "giver ≠ target") and the fallback is used.
9. `hooks.capped` counts every candidate beyond its template's cap after duplicates, T25 included, also those the floor
   later adds as floor rows.
10. Floor step 1 (ii) uses step 3's list (chronicles of state 1 only, by events descending then id) and skips a
    chronicle whose giver would be N = 0 (no count). Floor candidates that are dropped for N = 0 are not counted in
    `hooks.skipped`; T25 candidates dropped for N = 0 are counted once, when T25 is computed.
11. H4's place-cell test uses the site when `site` ≠ 0, else the settlement, else the region's seed cell; a T1 row with
    `site` 0 stores the holding's cell, which only H8 checks. Columns are named as in 9.1 (`giver_type`, `giver_id`,
    `target_type`, `target_id`, `site`, `settlement`, `region`, `x`, `y`, `year`, `event`), and a typed parameter by its
    key. A typed parameter value 0 is always allowed. Type 2 (god) resolves against `god` rows; `HooksInput` carries
    `gods` for this (an addition to the spans of 3).
12. `fallback` or `floor` outside {0, 1} fails H3 ("out of place").
13. H6 checks the row's (target_type, target_id, event) against its template's set of condition-true candidates,
    computed before the giver is resolved (so a candidate dropped for N = 0 still "holds"). For T25 the set is every
    prize dungeon not pointed at by templates 1 to 24; for T22 (floor rows of state 1) every chronicle.
14. C4 tests only the two rules in the table's parenthesis (state 3 ⇒ site 0; state 4 ⇒ kind 2 and site 0); the
    `from_site` rule of 9.2 is left to C5.
15. In H2 a missing template row is named by its expected id, else by the row's id.
16. Duplicates (5.6) with equal event ids keep the first scanned.
17. E is `history_params().span` in the stage and `HistoryTables::end_year` in the reader (spec 2).
18. `check_place_world` (10.1) runs first in `HookFacts`, in the spellbooks stage (`BookFacts`) and in the spellbooks
    reader after SP2; its `FatalError` is returned by the readers with the prefix `chronicle: ` or `quest_hook: `.
19. A guild house (T23 G3) is the smallest kind-8 site that is open at E by `site_open_at_end` (not only `ended_year`
    NULL), as P6-06 2.
20. T18 (f) and (g): "in force at X" is `since_event` < X and (`until` NULL or `until_event` > X), as spec 2.
21. Template titles (data) are the engineer's: "A relic lost", "A relic in a monster's hoard", ..., "Talk of treasure"
    (`game/data/quest_hooks/`); the spec gave only the first as an example.
22. The report's `prize_dungeons` counts distinct sites with a `dungeon_prize` row; `dungeons_hooked` counts distinct
    `dungeon` sites a hook points at; `findables` counts F of 16.3 (prizes of kind 1 and 3, copies at a dungeon,
    chronicles of state 2 at a dungeon).
23. The reader loads the history inputs only when the stage ran and both `LoadedHistory` and `SiteIndex` are given;
    `HookIndex::load` with rows but no indexes fails with "quest_hook: the table has rows but no history was given"
    (as the spellbooks reader).

## Measurements

See the end of this file (filled after the run).

## Not built as written

Nothing.
