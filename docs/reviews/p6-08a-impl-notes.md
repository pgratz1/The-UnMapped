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

## r2 (spec r2, generator 0.57.0, schema 33 with two new columns)

Built: C8 to C14 and the corrupted floor C15 (`moods.cpp`, LD6, LD7); hearts as anchor 15 with pass H and the `sources` filter; the friendly cap and floor (`friendly_min` 1, `friendly_max` 2, criterion 0, CP9); `creature_kind.quest` and `creature_rule.sources`; `firebird` and `spring_nymph`; table 11.1a; T26 `creature_sought` (entity type 13) with `hooks` moved last (in-run rows `creature_kinds()` and `creature_places()` of `StageContext`; hooks refuses to run when creatures did not run in the same run); H2 to 26 templates, H4 type 13 and the place cell for site 0, H6 and H8 through `run_hooks`; the why text of 14.3 with names resolved at `CreatureIndex::load`; `report --creatures` (`creatures_listing`); report v16 lines `by_source` (26), `curse_unplaced`, `court_unplaced`, `corrupt_floor`, `by_role` (6), `by_anchor` (15), `mines_empty` and `lairs_empty` as eligible-empty/eligible/all-empty/all (eligibility through `derive::creature_eligibility`, no draw), `hearts`, `dwellers`, `friendly`; glyphs 34, 36, 37 by temper with outlines and the new mood tints (a = 4, hatch 8, edge ring 12 within cheb 2 with the luma contrast rule, core 12).

### Readings

- E-13. A floor candidate must serve a shortage that is still open (places, kinds, gentle or friendly) when it is chosen; the friendly criterion ranks first while friendly places are below `friendly_min`.
- E-14. Section 28 point 6: `rock`, `plans`, `moods` and `creatures` read no hooks table (checked by grep of their sources and of `derived_world.cpp`); moving `hooks` last changes no input of templates 1 to 25.
- E-15. Section 28 point 5, checked on generated worlds: a P5-11a corrupted sack cites the 117 through `event_cause` (seeds 1 and 3: two each), a Butcher's battle cites the 118 (C9 rows in 19 of seeds 0 to 99), and every 117 of a ruler carries `deed` (seeds 1 and 3: 5 of 5, 2 of 2). The readings hold.
- E-16. T26's `holds` set (H6) records a dropped place (N = 0) with its own event, so a hand-made row for it fails H8, not H6.
- E-17. `mines_empty` and `lairs_empty` count an eligible dungeon once even when it has two eligible anchors (mine and lair).
- E-18. The 4-argument `creature_why_text` is the real one (the phrases are precomputed at load); the 6-argument form delegates to it, so the viewer's calls are unchanged. `creatures_listing` passes empty stand-in indices.
- E-19. `GLYPH_CREATURE` is kept as an alias of `GLYPH_CREATURE_HOSTILE` (34) for the viewer.

### Identity (seeds 0 to 4 at 1024 against 3dabe7fa with its own data root)

Every `hash --detail` line equal but `file`, `schema`, `table meta`, the four creature and mood tables and the four hooks tables; the full history report equal but `generator_version`; every row of `quest_template` and `quest_template_param` of templates 1 to 25, of `quest_hook` and `quest_hook_param` of templates 1 to 25 and of `chronicle` equal; T26 rows 2, 1, 2, 2, 1 and no other new row; meta equal but `content_hash`, `stages`, `moods.*` and `creatures.*`. `--threads 1` equals the default (seed 3); clang-release equals gcc-release (seed 3).

### Final data values (calibration, three sweeps of seeds 0 to 99)

`fill_heart_enchanted` 650 (450); `tree_warden.world_max` 4 (6); `white_stag` places[1] weight 100 (200) and the heart rule 150 (300); `firebird` heart 1000 (500), shrine 1000 (300), wild 400 (100); `unicorn` hearts 300 (600) and 150 (300). Everything else as 11.1a, 11.2 and 11.3.

### Targets (Base = r1 census of 200 worlds; A seeds 0 to 99; B 100 to 199)

| Target | Base | A | B |
| --- | --- | --- | --- |
| CT3 poorest (places/kinds/gentle; floor) | | 29/13/15; 0% | 24/13/11; 0% |
| CT4 kinds median; max kind share | 17; 176 | 20; 102 (carrion crow) MISS | 19; 97 |
| CT5 eligible mines/lairs empty; occupied | -; 537 | 101/211; 546 MISS | 125/231; 543 MISS |
| CT6 undead places; dungeons undead | 247; - | 147; 144 | 149; 145 |
| CT8 places/wild/heart medians | 51.5/21/- | 53/18/6 | 49/18/5 |
| CT9 one/two friendly; floor worlds | 199/1 | 12/88 MISS (two above 75%); 0 | 11/89 MISS; 0 |
| CT9 worlds per friendly kind (firebird, nymph, unicorn, stag) | | 10, 22, 67, 89 | 21, 25, 58, 85 |
| CT11 foci/hallowed/corrupted covering a place | 1.6%/14%/- | 41.8%/88.4%/56.2% | 40.9%/89.3%/57.8% |
| CT12 rare kinds (worlds of 100) | 22 to 35 of 200 | uni 67, warden 24, thorn 47, hound 47, shade 66, thrall 18 | 58, 19, 31, 42, 57, 11 |
| CT13 bat count | 8 to 30 | 12 | 12 |
| MT1 corrupted/enchanted/hallowed worlds | 155/200/199 of 200 | 100/100/100 | 100/100/99 |
| MT3 least corrupted at E | 0 | 3 | 3 |
| MT4 floor worlds; corrupted median | -; 3 | 2%; 12.5 | 6%; 11 |
| C8..C14 worlds (A) | | 5, 19, 100, 25, 88, 71, 41 | 3, 9, 98, 23, 87, 57, 47 |

Misses, reported and not chased (no rule change): CT9's share of worlds with two friendly places (88%, 89% against 25 to 75%) and the white stag in 85 to 89 of 100 worlds (against 30 to 130 of 200): the stag's enchanted wild rule (not †) finds a place in almost every world, and the friendly weights hardly move the share, since the cap of two is filled by whichever kinds are eligible; firebird in 10 of seeds 0 to 99 (21 of 100 to 199), limited by sacred shrines and old temples, every † weight at or near its top. CT5 occupied 546 and 543 per mille of all dungeons against 600 (the eligible empties are well inside 350). CT4: carrion crow 102 per mille on A, no † value bears on it. At 2048 (seeds 0 to 2): places median 170, hearts 20, friendly 2 in every world (all white stags), corrupted at E at least 9.

Poorest world: A seed 25 (29 places, 17 kinds, 2 friendly, 70 moods, 4 corrupted); B seed 121 (24 places, 13 kinds, 1 friendly, 26 moods, 3 corrupted at E, the floor not applied).

Test data roots edited (load only): `worldgen/tests/data/{geo,geo-small,ferry,hooks}/quest_hooks/creature_sought.toml` (new); `derive/moods.toml` and `derive/creatures.toml` of `geo`, `geo-small`, `ferry`, `marks`, `rock`, `rock/forced`, `rock/plain`, `routes`, `sites` (shipped copies); `ferry/creatures/` (shipped copy, with the two new kinds); `creatures/derive/moods.toml` (+5 fields, `corrupt_floor` 12), `creatures/derive/creatures.toml` (+5 fields), `creatures/creatures/glade_hart.toml` (`quest = "guide"`; the test writer owns the fixture's kinds).

## r4 (Paul's P-4, lead ruling L-18; generator 0.57.0 and schema 33 unchanged)

The two friendly creatures of a world lie in different regions, and the second T26 hook takes a different giver. Files: `worldgen/src/derive/creatures_anchor.cpp` (`kept`, `in_friendly_region`, `place`), `worldgen/src/derive/hooks.cpp` (`creature_sought`), `worldgen/src/derive/creature_checks.cpp` (CP10), `worldgen/include/worldgen/derive/creatures.hpp` (comment). No new stream, key or draw; integer only.

- E-20. The region test sits in `kept()`, beside the one-place-per-friendly-kind rule, so it covers both the friendly pass (L-18 (a): a candidate whose cell's `region` already holds a friendly place is not eligible, and a kind left with none is passed over) and the floor. The floor's friendly criterion is active only while no friendly place exists, so L-18 (b) "the floor is unchanged" holds; the test only stops a floor pick made for a places, kinds or gentle shortage from putting a friendly kind into a region that already holds one, which CP10 needs.
- E-21. "The second hook" is the second T26 candidate, in ascending place id, that has a giver (a dropped place with N = 0 does not count; a row past the cap does). Every later candidate is given `nearest_town(cell, first giver)`; when that is 0 (one standing town) it keeps `nearest_town(cell, 0)`. With `friendly_max` 2 only the second is affected. The event fallback (the giver's `founding_event`) follows the new giver.
- E-22. CP10 runs after CP9 and before CP7 (order CP0 to CP6, CP9, CP10, CP7, CP8), inside the same `creatures_ran` guard as CP9, on the stored `region` column. Message: `creature: friendly places p<a> and p<b> share region <r>` (a the smaller id). CP7 (via `derive_creatures`) and the hooks reader's H6 (via `run_hooks`) recompute and so follow (a) to (c) with no change.

Sweep, seeds 0 to 199 at 1024, `linux-gcc-release`, every world read by `report` without error (`sweep.log` under `~/.cache/the-unmapped/out/p6-08a/r4-impl/`):

| Measure | Value |
| --- | --- |
| worlds with one / two friendly places | 0 / 200 (100%, target ≥ 90%) |
| worlds with two friendly places in one region | 0 |
| friendly kind share of worlds | firebird 35.0%, spring nymph 51.0%, unicorn 54.0%, white stag 60.0% (band 15% to 70%) |
| worlds whose two T26 hooks share a giver | 0 |
| T26 rows differing from friendly places | 0 worlds |
| `hash --detail` against the merged head, seeds 0 to 4 | seeds 0 to 3 identical; seed 4 moves only `file`, `creature_place`, `quest_hook`, `quest_hook_param` |
| seed 7: default threads, `--threads 1`, clang | one SHA-256 |

No table derived from creature places other than the hooks tables moved (`meta` unchanged on seeds 0 to 4). Builds of `linux-gcc-release` and `linux-clang-release` clean; lint clean.
