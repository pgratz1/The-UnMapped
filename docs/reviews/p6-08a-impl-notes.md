# P6-08a implementation notes (generator-engineer)

Spec `docs/specs/p6-08a-creatures-of-place.md` r1 (Paul's answers Q-P6-08a-1 to 5, all as recommended). Generator 0.57.0, schema 33, world report v16, history report v23 unchanged, 176 streams, 17 stages.

## What was built

- Two pipeline stages after `plans`: `moods` (`worldgen/src/derive/moods.cpp`, checks LD0 to LD6 in `mood_checks.cpp`; `worldgen/stages/moods.hpp`, `worldgen/derive/moods.hpp`) and `creatures` (`creatures.cpp`, `creatures_anchor.cpp`, `creatures_internal.hpp`, checks CP0 to CP8 in `creature_checks.cpp`; `worldgen/stages/creatures.hpp`, `worldgen/derive/creatures.hpp`). Streams 173 `derive.moods.focus`, 174 to 176 `derive.creatures.fill`, `.kind`, `.count`.
- Tables `land_mood`, `creature_kind`, `creature_rule`, `creature_place` (DDL in `db/schema.hpp`, writers, readers in `src/db/rows.cpp`); `docs/specs/schema.md` section 1.4 and changelog row 33.
- Data kind `creature` (optional, `game/data/creatures/`, the 27 kinds of 11.1) and the required derive ids `moods` and `creatures` (`src/data/kinds_creatures.cpp`; data checks `creature_values`, `moods_radii`; a creature's biome name not in the biome set is reported by `src/history/data_checks.cpp`). `game/data/derive/moods.toml`, `creatures.toml`, and copies in the nine test data roots that hold `plans.toml`.
- Meta: 28 keys `moods.*`, 29 keys `creatures.*`.
- `LandMoodIndex` (`worldgen/inspect/land_mood_index.hpp`) and `CreatureIndex` (`worldgen/inspect/creature_index.hpp`) with `occupant_of`, the word functions and `creature_why_text` (14.3); both `load`s rebuild the stage input from the world (`src/inspect/derived_world.*`, private) and run the full table checks.
- Report v16: `[moods]` and `[creatures]` last (`src/inspect/creatures_report.cpp`).
- Drawing (`src/inspect/creatures_draw.cpp`): `draw_land_moods`, `draw_creature_glyphs`, glyphs 34 `creature` and 35 `focus` in `marker_glyph`, `MarkerOptions::moods` and `creatures`; `worldgen-cli render --markers [--no-moods] [--no-creatures]` in the order of 18.

## Readings

- E-1. The tuning tables list 26 (`derive.moods`) and 25 (`derive.creatures`) fields, while the text says 28 and 27, and the meta counts 30 and 31. Built as the tables: 26 + 2 counters = 28 `moods.*` keys, 25 + 4 counters = 29 `creatures.*` keys. The spec's counts need correcting.
- E-2. The moods stage needs the land-mark intents (C2 to C5 read them). It recomputes them with `derive_marks` from the same input and compares with the committed `land_mark` rows; a difference is fatal. The readers do the same from meta.
- E-3. C4 and C5: `event` is the land mark's event.
- E-4. N2 and H2 rows whose `to_year` would be at or before `from_year` are not written.
- E-5. Every creature anchor cell must have region 1 or more; a site on region 0 is skipped.
- E-6. Bridges (anchor 14): sea routes (road kind 4) are excluded; on a trace-4 (ferry) road the runs over water 2 or 3 are the ferry crossing and are excluded.
- E-7. Effective weight = weight x (prize_fit div 1000) x (new_kind div 1000), integer, in that order.
- E-8. A site with several matching anchors uses the fill class of the smallest anchor; god and event are taken per anchor.
- E-9. Anchors 4, 5, 6, 10, 12 and the den need a `dungeon` row.
- E-10. The mine test is read literally: (ended or settlement 0 or ruined) and ruined.
- E-11. A taken site cell is skipped; the floor (6.6) also skips taken cells.
- E-12. Shrine (H1) and blessing (H3) gods through the participant role `actor`.

Section 28 item 5, checked against the code: the temple's cult god through the origin event's `faction` participant then `faction.god` (as the spec says); H3's place is `event.settlement`, else the `settlement` participant; mine depth is the largest `depth` value of kind 93 with role `site` at or before E (P5-07's `mine_depth_at`); the plan centre is the anchor cell plus `floor_div(cx, 16)`, `floor_div(cy, 16)`. All four hold as written.

## Identity, determinism

- `hash --detail` of seeds 0, 1 and 2 at 1024 against a 0.56.0 build (e66d2413): only `file`, `schema`, `table meta` and the four new tables differ.
- Seed 5 at 1024: `--threads 1` and the default give the same file hash.
- Lint clean; `linux-gcc-release` and `linux-clang-release` build with warnings as errors.

## Older tests that fail (linux-gcc-release, 39 of 204 entries), by cause

All pin something this stage changes by design; no golden file was edited.
1. Generator version 0.56.0 (version guards such as `fa_03a_api.hpp` `GENERATOR_SPEC`, which also makes `-guilds-golden` read the 0.37.0 field `drive_permille`).
2. Schema 32: `this build reads 32` messages, `schema_version = 32`, `PRAGMA user_version`.
3. Counts: tables 58 to 62, stages 15 to 17, streams 172 to 176, empty-world pages and size (307200 to 331776), the meta key lists of empty worlds, `meta.stages`.
4. Whole-file and report hashes: `p0-worlds.txt` (and `hash --expect` exit 5), P1 generate hashes, history report fixture and world hashes, timeline goldens (table list), browser report hashes, `p1-07-identity` (table lines), the sites, prizes and hooks goldens, `p6_05_engineer_test` digests.
5. Data root content hashes (`data_history_golden_test`): the test roots gained `derive/moods.toml` and `creatures.toml`.
6. Report header v16.
7. Marker images (`cli_markers_test`): `render --markers` now draws moods and creatures; the test's composition has neither.

## First measurements (seeds 0 to 19 at 1024, linux-gcc-release)

- Mood rows median 39 (19 to 80); corrupted 0 to 13, enchanted 14 to 72, hallowed 1 to 9 a world; foci 4 to 36; any mood covers 18 to 182 per mille of land (median 57.5).
- Creature places median 53.5 (35 to 105); kinds placed median 17 (15 to 21) of 27; roles summed over 20 worlds 226 / 15 / 332 / 433 / 77 (tenant, successor, site, wild, crossing).
- Dungeons occupied 15/31 to 30/60; empty mines 0 to 5 a world, empty lairs 1 to 9.
- Floor: fired in no world (`floor` 0/0/0/0); `foci_short` 0 everywhere; `bless_unplaced` 1 to 9.
- Seed 3 at 2048: 59 moods, 256 places, 19 kinds, 112 s of processor time, 575 MB, no abort; foci stay 4/2/2 and enchanted ground only 5 per mille (the foci and wood rules do not scale with area).
- Cost against 0.56.0, seed 0 alone: 26.77 s to 26.88 s processor time, 161 to 162 MB peak; file +24 KB (7,225,344 to 7,249,920 bytes; seeds 1 and 2 the same).
- `report` reads and checks both stages on every sweep world (exit 0).

## Fix round 1 (audit A1 to A4, viewer points 1, 2 and 5)

- A1: `point` in `moods.cpp` fails on `region < 1` (off the map or on region 0), matching LD2.
- A2: the comment in `bridge_instances` (`creatures_anchor.cpp`) cites reading E-6 and L-7 and says "a run that holds a cell of water 2 or 3"; no rule change.
- A3: `moods_meta_from` runs `moods_radii_problem`; out-of-order radii in meta give `meta_value_invalid` naming the first field of the first bad pair (`moods.fae_town_base`, `moods.temple_base`, `moods.blight_core_permille_1` or `_2`).
- A4: the `[land moods]` cover count in `creatures_report.cpp` clamps a region's box to the map, as `for_cover` does.
- Viewer point 1: `CreatureIndex::shown_from(id)` (new, computed at load from the event's year and the site's `origin_year`, a history site or a derived site; 0 in a `from_rows` index) and `draw_creature_glyphs` draws only places with `shown_from <= year`, so `render --markers --year Y` and the viewer agree. `HistoryState::creature_from_year` now returns `creatures_->shown_from(id)` (its own copy deleted); the headless check keeps its own independent read (`own_from_year`), so CR0 still compares two computations. The gdext change was not compiled here (no extension build in this tree); `gdext-headless-check` should be run on it.
- Viewer point 2: `CreatureIndex::load` reloads the land moods only when no `LandMoodIndex` is given (a given one has run `land_mood_tables_problem` in its own load).
- Viewer point 5: spec 14.3 says `<plural, or name when count 1>` and nothing about case; the kind's name is capitalised in the data (`Barrow wight`), so `1 Forsaken warden` follows the spec. Unchanged.
- Gate (`linux-gcc-release`): build, lint clean; `ctest -R 'creatures|moods|markers|golden|partition'` 32 of 32 passed; seeds 0 to 4 at 1024: `hash --detail`, `report` and `report --history --level full` byte-identical before and after. `render --markers` of seed 0 differs at years 0 and 3000 (creatures not yet shown) and is identical at the end year 6000; no marker golden moved.
