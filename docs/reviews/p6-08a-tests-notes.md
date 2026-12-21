# P6-08a creatures of place and land moods: test writer's notes

Spec: `docs/specs/p6-08a-creatures-of-place.md` r1 (Paul's Q-P6-08a-1 to 5, all as recommended). The tests were
written from the spec alone, on branch `p6/08a-tests` at 1079e829 (generator 0.56.0), without reading the
implementation.

## Files

- **Reference** `worldgen/tests/reference/p6_08a_creatures_reference.py`. An integer-only Python model of both stages,
  reading a world.db and the TOML data. Commands:
  - `golden`: writes `worldgen/tests/golden/p6-08a-creatures.txt` (620 lines).
  - `identity`: writes `worldgen/tests/golden/p6-08a-identity.txt` from 0.56.0 input worlds.
  - `check-world <db> [--tuning shipped|small]`: recomputes `land_mood`, `creature_kind`, `creature_rule`,
    `creature_place` and the meta keys, compares them with the stored rows when the world has them, and checks the
    invariants of 20.
  - `census <dir>`: the targets of 21 (CT1 to CT9, MT1 to MT3), each with the poorest world.
  - `grids [-v]`: runs the 13 hand grids.
  - `selfcheck`: grids, data messages of 10.4, radii, the floor and vector self-consistency.
  - `dump <db>`: the computed report blocks and rows.

  The model covers:
  - moods: sources C1 to C7, N1 to N5, F1 to F3 and H1 to H3, the order of 4.6 and the cover of 4.7;
  - creatures: anchors 1 to 14, roles, passes S, B and W with streams 174 to 176, caps, gaps and the floor of 6.6;
  - the mood of a place (7.1), report v16 (17), drawing helpers (18) and the stored-row parts of 15.
- **Fixture data** `worldgen/tests/data/creatures/`:
  - `creatures/`: six kinds, covering every anchor, every filter and both list fields;
  - `derive/moods.toml` and `derive/creatures.toml`: the creatures-small tunings. Every fill is 1000 except wild at
    100; the floor is 150 places so that it runs (it adds places in 4 of the 5 golden worlds);
  - `grids.txt`: G1 to G13, each with hand-worked `expect` lines. The working is in the comments, written before the
    reference ran.
- **Goldens**:
  - `p6-08a-creatures.txt`: constants, codes, the 51 fields, the meta key lists, the transcribed roster of 11.1, the
    keyed draws, chance, rad, core, cap, weight, glyph and hatch vectors, two lines per grid, and the world cases
    `creatures-small-0..4-512` and `shipped-0,1-1024`. Each world case has four table lines, six meta lines and 25
    report lines.
  - `p6-08a-identity.txt`: recorded from 0.56.0 `hash --detail` and both history reports, for shipped seeds 0, 1, 2
    at 1024 and roads-sea seed 8 at 512.
- **C++ adapter**:
  - `p6_08a_api.hpp`: constants, the switch `UNMAPPED_P608A_API`, `creatures_small()`, `shipped_sea()` and the seams;
  - `p6_08a_api_impl.hpp`: every engine name marked GUESS;
  - `p6_08a_checks.hpp`: golden reader, table hash, cover and shown row, LD1 to LD4, invariants 1 and 3 to 6, and the
    meta key checks;
  - `p6_08a_property_common.hpp`: `check_world`, `check_until` and the identity cut.
- **C++ tests** (`worldgen/tests/derive/`):
  - `derive_creatures_p608a_test.cpp` (`-creatures`):
    - now: constants, codes, field and meta lists (T-1, T-2), fixture bounds, grid names;
    - after integration: shipped tunings, `MoodsTuning{}` and `CreaturesTuning{}`, roster keys, two refused creature
      files, and nine corrupt copies (LD1, LD2 twice, LD6, CP0, CP3, CP4, CP7, CP8).
  - `_unit_test.cpp` (`-creatures-unit`):
    - now: streams 173 to 176 through `history::draw`, chance, rad, core, cap, weight, glyphs, hatch, cover and core
      cover, holding and the shown row;
    - after integration: `mood_covers`, `mood_core_covers` and the six word functions against the port.
  - `_golden_test.cpp` (`-creatures-golden`): the structure of the golden world cases runs now. After integration,
    creatures-small 0 to 4 are checked by tables, report block and meta; shipped 0 and 1 at 1024 are in the slow suite.
  - `_property_a_test.cpp` (`-creatures-property-a`):
    - now: a 0.56.0 world holds no P6-08a row or key;
    - after integration: creatures-small 0 to 9 through `check_world`; seeds 0 and 5 through `--until plans` and
      `--until moods` and with four threads.
  - `_property_b_test.cpp` (`-creatures-property-b`):
    - now: roads-sea 8 at 512 against the identity golden;
    - after integration: shipped 0 to 9 at 512 with the shipped floor, and `check_until` on seed 3;
    - slow: identity of shipped 0 to 2 at 1024 and seed 3 at 2048.
  - Slow entry `-slow-creatures`: the `creatures-slow` suites of the golden and property-b files.
- **CLI** `tools/worldgen-cli/tests/cli_creatures_p608a_test.cpp` (`worldgen-cli-tests-creatures`). It checks:
  - `--until plans|moods|creatures`, by tables, report blocks and counts;
  - `render --markers` with `--no-moods` and `--no-creatures`;
  - slow (`creatures-cli-slow`, in `-slow-other`): identity of shipped 0 and 1 at 1024.

## What ran (0.56.0, linux-gcc-release)

- `grids`: all 13 grids match their hand values. `selfcheck`: 0 failures.
- `check-world`: 0 problems on shipped 0 to 9 at 512, shipped 0 at 1024 and prizes-small 0 to 4.
- `census` on shipped 0 to 9 at 512:
  - no invariant failure; the floor applied in 1 world of 10;
  - poorest world: 12 places, 10 kinds;
  - mines empty 11 of 16, lairs empty 14 of 35;
  - undead 91 of 261 places;
  - moods: corrupted in 8 worlds, enchanted and hallowed in 10.
- C++: see "Build result" at the end.

## Readings (need a lead ruling where marked)

- **T-1 (ruling)** 11.2 lists 26 `derive.moods` fields, not 28. That gives 28 meta keys with `foci_short` and
  `bless_unplaced`, not the 30 of 13.3.
- **T-2 (ruling)** 11.3 lists 25 `derive.creatures` fields, not 27. That gives 29 keys with the four floor counters,
  not 31.
- **T-3** Meta keys are written in key order, as in every earlier derive stage.
- **T-4** Kind names, plurals and nouns are prose for the engineer. The golden hashes `creature_kind` without them
  (`creature_kind_numeric`). For `shipped`, the reference uses the roster transcribed from 11.1.
- **T-5** The loader decides the prefix and joining of the 10.4 messages; the C++ test checks only that the key is
  named. `places[i]` is 0-based. `min_cells` is flagged only when given explicitly.
- **T-6** `chance(d, f)` takes `d mod 1000` of the full 64-bit draw.
- **T-7** An artifact's open holding is its last open holding, else its last holding.
- **T-8 (ruling, spec defect)** The god of kinds 100 and 104 is taken from the `actor` role. Kind 100
  (`divine_bless`) has no settlement column and no settlement participant in any 0.56.0 world, so every H3 blessing
  is unplaced and H3 never makes a row. The reference counts them in `moods.bless_unplaced` (6 on shipped-1-1024).
  Grid G6 places two blessings by hand, through the settlement column and through a participant.
- **T-9** N2 and H2 rows are dropped when `to_year <= from_year` (a town lost before its mood began).
- **T-10** h(s) of a derived site is its settlement's `ruin_event` when the settlement is ruined, else
  `origin_event`.
- **T-11** The class of a relic anchor comes from the dungeon origin map; a den of origin 5 counts as a lair.
- **T-12** 6.1 is read literally: `prize_fit_permille div 1000` and `new_kind_permille div 1000` are integer factors.
  The range is 1000 to 10000, so nothing becomes zero, but a value such as 2500 truncates to 2. The shipped 3000 and
  2000 are exact. If the intent is `w x p div 1000`, the lead should say so before calibration.
- **T-13** The fill class of a multi-anchor instance is that of its smallest anchor.
- **T-14** A ferry road (`trace` 4) gives no bridge runs at all.
- **T-15** The why-text mood phrase and the successor "after ..." wording are only partly specified. The C++ test
  checks the count prefix, the temper word and the ` (floor)` tail only.
- **T-16** The readers' outer prefix around the messages of 15 is the engineer's; the C++ test requires the 15 text
  as a substring. The LD6 message is assumed to carry the `land_mood: ` prefix.
- **T-17** creatures-small in C++ is `p604aapi::prizes_small()` plus the fixture. The reference read prizes-small
  worlds generated from the on-disk root of `p6_04a_prizes_reference.py make_roots`. That root's `derive/hooks.toml`
  is the older fixture file, while C++ uses the shipped hooks. No P6-08a input reads `quest_hook` or `chronicle`, so
  the moods and creatures rows are the same. If the golden test fails only on creatures-small, check this first.
- **T-18** The C++ identity case hashes `build_history_report` cut as the reference cut the CLI's stdout. If the CLI
  adds a newline the library text lacks, only `roads-sea-8-512 history *` differs, and the CLI slow case is the
  authority.
- **T-19** The anchor conditions are read as follows:
  - the mine anchor needs settlement 0 or a ruined settlement;
  - the temple anchor (8) needs the settlement ruined (fixed in the reference during this work);
  - the sanctum anchor needs a `dungeon` row;
  - a filter mask of 0 means no filter;
  - the taken-cell check runs after the draws;
  - "within cheb g" means at most g.
- **T-20** The 13.4 identity seeds differ from the brief. These tests use shipped 0, 1, 2 at 1024 and roads-sea 8 at
  512.
- **T-21** The hand grids are checked by the reference only. A grid world is not something the generator can be
  asked for, and the C++ side has no seam that runs the passes on hand rows. Their golden lines are a record.

## What waits for integration

1. `game/data/derive/moods.toml`, `creatures.toml` and `game/data/creatures/` (27 kinds). The roster must match the
   golden's `roster` lines (numeric columns), or the shipped world cases fail.
2. Bind `p6_08a_api_impl.hpp` to the real names. Every guess is marked GUESS:
   - `worldgen/derive/moods.hpp`, `creatures.hpp`;
   - the `*_tuning_from(_meta)` functions;
   - the `LandMoodIndex` and `CreatureIndex` loaders;
   - the loader signatures of `RoadIndex`, `RockIndex` and `PlanIndex`;
   - the data directory `creatures/`.
3. Define `UNMAPPED_P608A_API` in `p6_08a_api.hpp` and `cli_creatures_p608a_test.cpp`.
4. Re-record under L-M1, with version constants only, the goldens that carry 0.56.0, schema 32 or report v15:
   - `p3-07-report.txt` (`p3_report_reference.py`, `STAMP` constants);
   - `p4-04-markers.txt` (`p4_markers_reference.py --version 0.57.0 --inputs DIR`);
   - `p4-05-browser.txt` (`p4_browser_reference.py`);
   - `p6-02-roads.txt` (`p6_02_roads_reference.py golden`);
   - `p6-04a-prizes.txt` (`p6_04a_prizes_reference.py golden`);
   - `p6-06a-ferries.txt` (`p6_06a_ferries_reference.py golden`);
   - `p6-07-hooks.txt` (`p6_07_hooks_reference.py golden`);
   - `p6-07b-floor.txt` (`p6_07b_floor_reference.py golden`);
   - `p6-08c-plans.txt` (`p6_08_plans_reference.py --056 golden`, constants only).

   Also check `p3-01-data.txt` and `p4-01-timeline.txt`, since the data content hash moves with the new data.
   `p6-08c-identity.txt` stays as recorded.
5. Update the C++ pins of the old values. Find them with these greps:
   - `SCHEMA_VERSION == 32` and `be32(b, 60) == 32` (`stages_*_golden_test.cpp`, `p1_07_mountain_height_test.cpp`,
     `data_history_golden_test.cpp`, `db_writer_reader_test.cpp`);
   - `names.size() == 172U` (five stream-list tests; 176 after the change);
   - `"0.56.0"` in the `p6_0*_api.hpp`, `fa_0*_api.hpp` and `cli_*_test.cpp` version gates;
   - `report v15` in the CLI tests and the `p6_0*_checks.hpp` header constants;
   - stage lists ending `,plans` (`stages_pipeline_test.cpp`, `history_chronology_property_test.cpp`,
     `cli_chronology_test.cpp`, `cli_history_test.cpp`, `cli_regions_test.cpp`);
   - the empty world's table, page and stage counts (56 tables, 71 pages and 14 stages at P6-07a; later counts per
     P6-08 and P6-08c).
6. Time `-slow-creatures` (two 1024 golden worlds, three 1024 identity worlds, one 2048 world). If it passes 20
   minutes, split the 2048 case off.

## Build result

On 0.56.0 with `linux-gcc-release` everything builds, both partition checks pass, and all P6-08a cases pass. The
cases that need 0.57.0 return with a MESSAGE.

| What | Cases | Result |
| --- | --- | --- |
| Library tests | 27 | 807 assertions |
| Slow suite, identity of shipped 0 to 2 at 1024 against the golden | 3 | 26 assertions |
| CLI | 2 | not run before 0.57.0 |

The roads-sea identity case also passes on 0.56.0, which confirms the C++ cut of the identity golden.

## r2 (spec r2, 2026-12-20)

Written from spec r2 alone, on the r1 build (head 3dabe7fa). The r2 engine is not read.

### Files changed

- Reference `p6_08a_creatures_reference.py`: every [r2] rule (C8 to C15, pass H, `sources`, the friendly cap and
  floor with criterion 0, `quest`, the 29-kind roster, the r2 why text, `report --creatures`, T26 from the creature
  rows, glyphs 34 to 37 with outlines, the mood fill, hatch, ring and contrast rule, LD7, CP9, invariants 1, 2, 4 and
  7), L-7 for ferry roads, and the commands `identity --from-recording` and `creatures-lines <db>`. `selfcheck` passes
  with 0 failures; 11 new hand grids (24 in all).
- Golden `p6-08a-creatures.txt` regenerated; `p6-08a-identity.txt` re-recorded (28 point 9, see T-26).
- Fixture root `worldgen/tests/data/creatures`: the new tuning fields (`corrupt_floor` 12, heart fills 1000,
  `friendly_min` 1, `friendly_max` 2), three friendly kinds with a quest, four heart rules, one `sources` filter.
- Test roots `geo`, `geo-small`, `ferry`, `routes`, `sites`, `marks`, `rock`, `rock/forced`, `rock/plain`: the r2
  `derive/moods.toml` and `creatures.toml` (spec values; game/data is not touched). `geo`, `geo-small`, `ferry` and
  `hooks` gain `quest_hooks/creature_sought.toml` (12a.4).
- C++: the five `derive_creatures_p608a_*` files, `p6_08a_checks.hpp`, `p6_08a_api.hpp` and `_impl.hpp`,
  `p6_08a_property_common.hpp`, `cli_creatures_p608a_test.cpp`, and a new `derive_hooks_p608a_test.cpp` in the
  `worldgen-tests-creatures` shard (23.1: the hooks shards are near their limits on the debug presets).
- Hooks: `p6_07_hooks_reference.py` gains `use_057()` (flag `--057`; `p6_07b_floor_reference.py` takes the same
  flag): template 26, type 13, schema 33, stage index 17, H2 to H8 for T26. `p6_07_checks.hpp` gains template 26
  (`TEMPLATE_MAX` 26; `TEMPLATE_COUNT` stays 25, the templates the P6-07 grids write), type 13, the T26 cell and H6,
  and leaves T26 out of the floor counts and the T25 check. Stage lists in nine older tests now end
  `...,spellbooks,rock,plans,moods,creatures,hooks`; `--until hooks` in the P6-07a tests became `--until spellbooks`.

### Readings

- **T-22** Until game/data is r2, the reference's `shipped` tunings and roster are the spec's transcription (11.1,
  11.1a, 11.2, 11.3). The shipped why-text hash depends on the data's nouns, so rerun `golden` once game/data is in.
- **T-23** LD7 cannot be the first error on a corrupt copy: LD5 and LD6 recompute the floor and its counters first.
  The C++ case only asks for a `land_mood: ` error; LD7 itself is checked on stored rows (`corrupt_floor_problem`).
- **T-24** 12a.1 says T26 is outside the floor's counts; 12a.2 says a dropped row adds to `hooks.skipped` and rows
  past the cap to `hooks.capped`. Both references follow 12a.2 literally.
- **T-25** T26's place for a site place is the site's region and cell (P6-07 5.3), not the creature row's.
- **T-26** The 0.56.0 CLI is gone, so the identity golden was re-recorded by filtering the 0.56.0 recording kept in
  the out directory (verified as 0.56.0 inputs). The four hooks table lines are dropped, and `rows <table>` lines for
  templates 1 to 25 are added.
- **T-27** L-7 replaces T-14: on a ferry road, river runs on the land legs count and a run joined to the crossing does
  not.
- **T-28** C13 (c) and C14 take the first civilization participant (entity type 3) of the event.
- **T-29** The capital scan stops at the first event later than the year, in id order.
- **T-30** The why text uses the region name at the place's cell at E (P5-12 `region_name`). A wild place's height
  is `height_mm div 1000` of the cell.
- **T-31** Invariant 7's "each friendly kind at most once" is read for kinds with `world_max` 1 only. The fixture's
  glade hart has `world_max` 2.
- **T-32** The world cases of `p6_07_hooks_reference.py --057` learn T26 from the stored creature tables, so an input
  world before 0.57.0 r2 gives no T26 row. The template and `by_template` lines move anyway.

### Expected to fail before integration (r1 build)

The r2 API seams are behind `UNMAPPED_P608A_R2` in `p6_08a_api.hpp` (commented out); until it is defined they return
nothing. Every [r2] case that needs a generated world fails on r1 worlds. That includes every case of
`worldgen-tests-creatures*` and `worldgen-cli-tests-creatures` that generates one, the new
`derive_hooks_p608a_test.cpp`, and the stage-order checks in the older files. The list from the run is below.

Run on the r1 build (`linux-gcc-release`, 66 selected entries; the build itself is clean): 42 pass and 24 fail, each
failure with an r2 cause.

- The r1 loader refuses the r2 fields now in the test roots (`unknown key 'derive.creatures.fill_heart_corrupted'`).
  This fails every case on `geo` and `geo-small`: `-chronology`, `-chronology-property`, `-other` (with the
  `p3-01-data.txt` content hashes), `worldgen-cli-tests-regions`, `-history-settings` and `-other`.
- The r1 engine knows no template 26, and the `hooks` root holds `creature_sought.toml`. This fails `-floor`,
  `-floor-golden` and `-floor-property` (`used_caps == caps.size()`).
- The r1 stage order: `stages.back() == "hooks"` and the full stage lists fail in `-sites`, `-marks`, `-spellbooks`,
  `-plans-p608c`, `-engine-worlds-resume`, `worldgen-cli-tests-chronology`, `-engine`, `-rock` and `-creatures`.
- The hooks golden is not yet re-recorded with `--057` (stage index 17, template count 26): `-hooks-golden`.
- The r2 seams and fields are missing on r1:
  - `-creatures`, `-creatures-golden` and `-creatures-property-a` (`with_derive`: an edited field is not in the data);
  - `-creatures-unit` (`word_source` 19 to 26);
  - `-creatures-property-b` (no `quest` column, so CP1).

### Goldens the integrator re-records (L-M1 and the r2 rules)

- `p6-08a-creatures.txt`: rerun `p6_08a_creatures_reference.py golden` once game/data is r2 (T-22). Only the shipped
  why-text and roster text lines can move.
- `p6-07-hooks.txt`: `p6_07_hooks_reference.py golden --052 --057` on r2 input worlds. These lines move: template
  count, catalogue line 26, schema and stage index constants, each world case's `quest_template*` table hashes,
  `templates = 26`, `by_template` (26 fields), and the `quest_hook*` hashes and `hooks`/`givers`/`dungeons_hooked`
  lines wherever a friendly place has a town.
- `p6-07b-floor.txt`: `p6_07b_floor_reference.py golden --057`, for the same reasons.
- `p4-04-markers.txt` and every hash case's `markers.txt`: glyphs 36 and 37 and the r2 mood tints.
- `p3-01-data.txt`: content hashes of the data roots (new files in game/data and the test roots).
- Any golden that hashes a world built from a test root changed above: `geo`, `geo-small`, `ferry`, `hooks`, `routes`,
  `sites`, `marks`, `rock`. The content hash in `meta` moves, so `p6-06a-*` and `p6-07a-rock.txt` may move too.
- The version and header lines of every L-M1 golden (0.57.0 r1 to r2: schema 33 stays, report v16 stays).

## r4 (lead ruling L-18 on Paul's P-4, 2026-12-21)

Written from the r4 section of the lead's rulings (parts (a) to (e)) on the stage head 1983b473 (spec r3), apart from
the engineer's r4 work.

### Files changed

- Reference `p6_08a_creatures_reference.py`: (a) in `candidates`, a friendly kind's candidate whose cell lies in a
  region holding a friendly place is left out (friendly pass and floor, T-35); (b) follows, with no fallback; (c) in
  `t26_rows` through the new `t26_nearest`; (d) `friendly_region_problem` (CP10), called after CP9 by
  `creature_place_problem` and added to invariant 7. `selfcheck` 0 failures, `grids` 0 failures, `golden --check`
  matches.
- Hand grids (`worldgen/tests/data/creatures/grids.txt`, 30 in all): `friendly-cap` gains three regions so that the
  cap still bites; new `friendly-region-skip`, `friendly-one-region`, `friendly-floor-region`,
  `friendly-first-two-regions`, `t26-second-giver` and `t26-one-town`, each worked by hand in its comment.
- `p6_07_hooks_reference.py` (`--057`): `t26_candidates` takes (c).
- Goldens: `p6-08a-creatures.txt` (the grid lines, and of the world cases only creatures-small 2: its second
  friendly place moves from region 3 to region 2 and its T26 giver from 2 to 14); `p6-07-hooks.txt` and
  `p6-07b-floor.txt`: only `quest_hook` and `quest_hook_param` hashes of the world cases (T-37).
- C++: `UNMAPPED_P608A_R4` in `p6_08a_api.hpp` (defined, before the includes so that `p6_08a_checks.hpp` sees it);
  `p6_08a_checks.hpp`: `t26_rows` follows (c) under the switch, new `friendly_region_problems` and
  `t26_giver_problems`. New cases under the switch: in `derive_creatures_p608a_test.cpp` the seed-2 situation, the
  walk at `friendly_max` 1 to 3 on seed 0, and CP10 on a corrupt copy; in both property files the property over
  seeds 0 to 9; in `derive_hooks_p608a_test.cpp` the second giver recomputed from the stored rows. The grid count
  check is 30.

### Readings

- **T-33** "The region of the place's cell, as stored in `creature_place`" is compared by value, so region 0 (open
  water, a crossing over the sea) would count as one region like any other.
- **T-34** An instance offers one candidate per kind (its best anchor, 6.1). When that cell lies in a held region the
  instance is refused for that kind; another anchor of the same instance is not tried. With `patch_cells` equal to
  the map, a wild instance has one representative for the whole map (grid `friendly-first-two-regions`).
- **T-35** L-18 (a) names the friendly pass, but CP10 holds for every row, so the floor of 6.6 (which builds its
  candidates as 6.1) also refuses a friendly kind in a held region (grid `friendly-floor-region`: the shortfall is
  recorded). CP10 runs after CP9 and before CP7, as CP9 does, so its own message is the first error. The spec gives
  no message; the reference says `creature: friendly places p<a> and p<b> share region r<id>` and the C++ case takes
  any `creature: ` error naming `CP10` or `region` that is neither CP9's nor CP7's.
- **T-36** In (c) "the first hook" is the first T26 row not dropped, in place order; only the second row avoids its
  giver. A third (only with `friendly_max` above 2) takes the plain nearest and falls past the cap anyway. The event
  fallback follows the moved giver (its founding event).
- **T-37** The hooks goldens need input worlds that already hold r4 creature rows. Until the r4 engine exists they were
  written from stand-ins: the integration-r2 input worlds with `creature_place` and the `creatures.*` meta keys
  rewritten by the creatures reference (script `~/.cache/the-unmapped/out/p6-08a/r4-tests/patch_r4.py`). Before that,
  the r3 inputs reproduced both committed goldens (the floor golden apart from its kept constant and hgrid lines).
  The integrator should regenerate both from r4 engine inputs and expect no line to move.
- **T-38** A world with one standing town, or with every friendly candidate in one region, cannot be steered in a
  generated world; those branches are held by the grids only (T-21).

### Expected to fail on the r3 engine

Every case under `UNMAPPED_P608A_R4`, the existing T26 comparisons (`check_world`, the 12a.2 case) wherever a
second hook moves, CP7 and the golden tables of creatures-small 2, and the T26 hashes of the hooks goldens.

Slow repair (gate r4): of the three cases named, only `cli P6-08c 25.6` ran and failed at 0.57.0 (`cli P6-08 24 invariant 7, PN2` runs only at 0.55.0 and `cli P6-08b 25.3` is retired at 0.56.0). From 0.57.0 it leaves the four hooks lines of 13.4 (`quest_template`, `quest_template_param`, `quest_hook`, `quest_hook_param`) out of both lists, as `p6-08a-identity.txt` does; no hash re-recorded.
`worldgen-cli-tests-slow-other` passes (43 s on `linux-gcc-release`), as do both partition entries and the three `worldgen-cli-tests-plans*` entries.
