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
