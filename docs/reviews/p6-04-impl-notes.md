# P6-04 sites and dungeon records: implementation notes

Generator engineer, 2026-12-13. Spec `docs/specs/p6-04-sites-dungeon-records.md` r2, parts A and B of section 24.1.
Generator 0.46.0, schema 23 (tables `derived_site`, `site_layout`, `dungeon`, `event_site`), world report v5, 164 streams.
No history byte changes (lead ruling L-S1).

## What was built

- Part A: the stage `sites` after `routes` (`worldgen/src/derive/sites.cpp`, `sites_place.cpp`, `sites_dungeon.cpp`,
  `sites_internal.hpp`; public API `worldgen/include/worldgen/derive/sites.hpp`, stage entry
  `worldgen/include/worldgen/stages/sites.hpp`); tuning id `sites` of kind `derive` (`game/data/derive/sites.toml`,
  schema `derive_sites_schema()` in `src/data/kinds_roads.cpp`; copies in the test roots `geo`, `geo-small` and
  `routes` as spec 10 says); streams 163 `derive.sites.place` and 164 `derive.sites.layout`; the four tables
  (`schema.hpp`, `writer.hpp`, `writer.cpp`, readers in `rows.cpp`); meta keys `sites.barrow_min_dead` and
  `sites.fallbacks`; reader checks S1 to S7, D1 to D4 and E1 (`src/derive/site_checks.cpp`, `site_tables_problem`).
- `SiteIndex` (`worldgen/include/worldgen/inspect/site_index.hpp`, `src/inspect/site_index.cpp`) and the word
  functions; world report v5 with `[derived_sites]` after `[routes]` (`src/inspect/sites_report.cpp`).
- Part B: glyphs 28 to 31 in `marker_glyph` (`src/inspect/markers.cpp`), `MarkerOptions::battlefields` and `tombs`,
  `draw_site_markers` (`src/inspect/sites_draw.cpp`); `worldgen-cli render --markers` loads the `SiteIndex` and draws
  routes, then derived sites, then the history markers. `--until sites` is accepted through the stage list.
- `docs/specs/schema.md` updated to version 23 (DDL, description, changelog row); the empty-world page count is left
  for validation to measure (expected 60).
- Engineer smoke test `worldgen/tests/p6_04_engineer_test.cpp` (shipped tuning, layout seed, glyph class counts of
  16.1, drawing on an empty index); runs in `worldgen-tests-other`.

Run: `worldgen-cli generate --seed 0 --map-size 1024 --out w.db` (sites runs by default, last of ten stages);
`worldgen-cli report --db w.db` prints `[derived_sites]`; `worldgen-cli render --db w.db --composite map --markers`
draws the sites.

## Readings (I-n)

- **I-1** (4, S-R9) The stage reads the history rows as the pipeline captured them when written: `CommittedRows`
  gains event causes, figures, monsters, monster kinds, artifact holdings, books, factions and roads.
- **I-2** (6.4 grave) When the buried artifact has no open holding of state 5 at a cell (no burial holding), the
  grave's anchor falls back to the figure's death region (its region seed cell); if that is unknown, the region of
  the first `artifact_buried` event. The spec names only the holding's cell.
- **I-3** (5.3, tombs) Two figures dying in one event (a shared `death_event`) each get a tomb; the derived rows of
  that origin are paired with the figures by ascending figure id.
- **I-4** (8.4 / 13 rest rule) A figure's resting place is the tomb keyed on the figure; else the first tomb of its
  death event; for a figure that fell in battle the barrow of that battle; for a grave the grave keyed on its figure.
- **I-5** (12.2 event_site) Origin events of 0 give no link; a pair (event, site) reached by two rules keeps the
  smallest link number.
- **I-6** (S2, D1, E1) At the first mismatch between the stored and the recomputed key lists, the check names the
  smaller key.
- **I-7** (8.1) Mine levels are clamped to `LEVELS_MAX` 4.
- **I-8** (6.3) A battle's region R is `event.region` of the battle.
- **I-9** (4) Roles and values are found by name through `compiled_event_catalogue()`, not by fixed numbers.
- **I-10** (13) `SiteIndex::from_rows` builds no resting-place map (it has no history); `resting_place` returns 0 there.
- **I-11** (S-checks) For a world whose stage list holds `sites` but which has no history, the reader reports
  "derived_site: the tables have rows but the world has no history".
- **I-12** (15) `dungeon_levels_p50` takes the element at index floor((n - 1) * 50 / 100) of the sorted levels.
- **I-13** (14) `SiteIndex::load` reads the meta keys `sites.barrow_min_dead` and `sites.fallbacks` only when the
  stage list holds `sites`; a missing or non-canonical value is `meta_value_invalid` "world file has no valid meta
  key '<key>' (stage sites)".

## Measured (linux-gcc-release)

Seeds 0 to 19 at 1024 and 0 to 4 at 2048 generate; `report` (which loads `SiteIndex` and runs every reader check)
succeeds on all 25. Medians of `[derived_sites]` on seeds 0 to 19 at 1024: battles and battlefields 87.5,
battlefields at a pass 0 (max 6), beside a road 28 per mille, barrows 43.5, tombs 57.5 (rulers 53.5, casters 5),
graves 1, ruins 24, placement fallbacks 7 (max 16; all level 1, mostly tombs of rulers on steep ground with no
walkable cell in the ring), dungeons 126 (by origin tomb 102 / mine 3 / fallen fortress 12.5 / cult sanctum 0 /
lair 10.5; a cult sanctum in 4 of the first 8 worlds), inhabitants none 122 / monster 3, goals none 121 / hoard 2.5
/ book 4, levels p50 2, event_site rows 222.

Identity (L-S1): seeds 0 to 4 at 1024 against a 0.45.0 build of 71898025: every line of `hash --detail` is equal
but `file`, `schema`, `table meta` and the four new tables; both history reports differ only in the line
`generator_version`. Time, seed 0 at 1024: 28.03 s user against 27.97 s (two runs side by side). File size: +16 to
+45 KB per 1024 world (6,877,184 to 6,893,568 bytes on seed 0).

Own check (`check_sites.py`, scratch): invariants 1 (coverage), 2 (ground: dry, in region, origin event exists),
3 (no two non-ruin sites on a cell, none on a settlement or history site) and 7 (ids follow `site`'s, one layout
row per id, seeds equal to the keyed draw) hold for every derived row of the 25 worlds.

## For others

- **F-1** Seed 6 at 1024: history site s10 (a harbour, kind 10, region 40) stands at cell (303, 652) of region 36.
  The table `site` is untouched by this stage, so this is P6-02's harbour quay cell lying across a region border;
  invariant 2 read over history sites as well fails on it. For the spec owner of P6-02 / P6-04.
- **F-2** The proposals entries of spec 28 and the questions of 29 are the lead's to file.

## Existing tests that now fail

`ctest -LE slow` on `linux-gcc-release`: 35 of 138 entries fail, every failure examined by its assertion text; none
is a defect of this stage. Causes, by group:

- **Version 0.46.0.** The history test adapters pin `GENERATOR_SPEC` / the engine check to "0.45.0"
  (`fa_01_api.hpp`, `fa_01a_api.hpp`, `fa_02_api.hpp`, `fa_03_api.hpp`, `fa_03a_api.hpp`, `fa_04_api.hpp`,
  `fa_04a_api.hpp`, `fa_05_api.hpp`, `p5_06_figures_api.hpp`, `p5_08_api.hpp`, and others): their cases skip or take
  the pre-0.38 branch (`history_guilds_golden_test.cpp`: `t.at("drive_permille")` throws because `engine_is_038()`
  is false). `cli_conventions_test`, `cli_history_settings_test` (`worldgen-cli 0.45.0 schema 22`), meta checks in
  `cli_history_conflict_test`, `cli_p1_07_identity_test`, `cli_generate_test`, `stages_test_pattern_test`,
  `db_writer_reader_test`. Every history report prints `generator_version`, so every whole-report hash differs:
  `history_report_fixtures_test`, `history_report_worlds_test`, `history_report_v4_test`, `browser_report_test`,
  `history_relations_report_test`, `cli_history_report_test`, `timeline_golden_test`.
- **Schema 23.** `schema_version = 22`, `PRAGMA user_version`, `be32(b, 60) == 22`, "this build reads 22" messages,
  the schema hash (`inspect_hashes_test`), the empty-world size 229376 (`cli_regions_test`) and every golden world
  file hash (`db_determinism_test`, `cli_golden_test`, `cli_p1_generate_test`, `cli_regions_test` until-hashes).
- **Four new tables.** Table lists and `[tables]` counts (`cli_chronology_test`, `cli_regions_test`,
  `cli_passes_test`, `cli_biomes_test`, `cli_p1_07_identity_test` "table <t>" order, `timeline_golden_test` and
  `history_report_fixtures_test` table counts).
- **Stage list.** `meta.stages` ends `,routes,sites` (`history_chronology_golden_test`,
  `history_chronology_property_test`, `cli_chronology_test`, `cli_history_test` ALL_STAGES); the unknown-stage
  message lists `sites`; `cli_history_test` Y1 compares a default run with `--until routes`, which now differ by
  the stage `sites`.
- **Report v5.** `# worldgen report v4` and whole-report texts (`cli_report_test`, `cli_geography_test`,
  `cli_slope_report_test`, `inspect_report_test`, `inspect_geography_test`).
- **Data roots.** `data_history_golden_test` content hashes: `derive/sites.toml` added to `geo`, `geo-small` and
  `routes` (spec 10), and the shipped root.
- **Drawing.** `cli_markers_test`: `render --markers` now draws the derived sites (16.2) under the history glyphs,
  which the test's expected image does not have.

Also in the same groups (seen in the `linux-clang-asan` log): `stages_pipeline_test` (ten stages, `sites` last),
`p1_07_mountain_height_test` (report v4 header, schema 22, 0.45.0), `inspect_geography_slope_test` and
`cli_audit_test` (report v5 text).

`linux-clang-asan`: builds without warnings; `p6_04_engineer_test.cpp` passes; of `ctest -R 'routes|roads-unit|other$'`
7 of 9 entries pass and the two `-other` entries fail only for the causes above; no sanitizer report. A 512 world
(seed 3) generates, reports and renders with `--markers` under the sanitizers with no finding.

`p6_04_engineer_test.cpp` (4 cases) and `p6_03_engineer_test.cpp` pass. Determinism lint: 0 findings.

## r3

Spec r3 (section 31, lead rulings L-S7 to L-S12) applied on the r2 build. Generator, schema, report version and
stream count unchanged; no history code changes (L-S1).

Readings taken:

- **R3-1** `SitesResult::levels` and `anchors` for a later tomb of a burial ground (6.5) are -1 and 0, as for a ruin:
  "no search". The placement counts it in no fallback.
- **R3-2** The pipeline's committed rows gain the `artifact` rows, read through the new `StageContext::artifacts()`
  (2: `artifact.god`); `god` and `relation` were already there. `SitesInput` gains `artifacts`, `gods`, `relations`.
- **R3-3** The ruler of a 117 reads the `ruled` row with `since_event` <= e and (`until` NULL or `until_event` > e),
  as 2 writes it, comparing event ids.
- **R3-4** Rule c's figure is the smallest fallen figure of the battle whatever its own rest (spec 8.2a; every such
  figure rests in that barrow by 7.1 rule 2 anyway).
- **R3-5** `SiteIndex::burial_settlement` of an index made by `from_rows` (no figures) is every tomb's own
  `settlement`; `load` with a history decides it from the tomb's figure (role 1: the settlement; otherwise 0).
  `tombs_at` reads the merged rows by cell.
- **R3-6** D1b also fails when the monster `goal` does not exist, and for a goal on a derived site (not of kind 1).
- **R3-7** D1a looks the site up in `derived_site` only; a type-5 row on a history site fails it.
