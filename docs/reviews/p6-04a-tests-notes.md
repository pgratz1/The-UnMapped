# P6-04a dungeon prizes: test writer's notes

Spec `docs/specs/p6-04a-dungeon-prizes.md` r1, part C of 20.6, with the lead's rulings L-P1 to L-P5 (generator 0.48.0,
schema 25, world report v7, history report v23, stream 165 `derive.sites.prize`, den site kind 16, glyph 33). Written on
branch `p6/04a-tests` from 0.47.0, without reading the implementation.

## Files

| File | What |
| --- | --- |
| `worldgen/tests/reference/p6_04a_prizes_reference.py` | The reference: imports `p6_04_sites_reference.py` for P6-04's rows, draws and placement, and derives sections 3 to 9 (fallen temples, laid artifacts, the lair rule, dens, tenants, artifact and hoard prizes, goals, lesser prizes, levels), the `[derived_sites]` lines of 15, the meta key, glyph 33, the reader checks P1 to P3 and P5 and the amended S1. Commands `inputs`, `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped\|small\|DIR]`, `dump <db>`, `selfcheck`, `fixture-tuning` |
| `worldgen/tests/data/prizes/grids.txt` | Thirteen hand-made grids (`qualify`, `qualify-off`, `lair`, `lair-off`, `tenant`, `tenant-nodead`, `fortress` and four variants, `tombs`, `dens`) with 161 `expect` lines worked out by hand from the spec before the reference ran |
| `worldgen/tests/data/prizes/derive/prizes.toml` | 20.4's fixture: every chance 1000, `lure_cells` 96, other fields shipped |
| `worldgen/tests/golden/p6-04a-prizes.txt` | Constants, codes, fields, fixture values, data messages, keyed draws of stream 165 and of the den search, glyph 33, the grids' result lines, and world cases `prizes-small` 0 to 4 at 512 and shipped 0 and 1 at 1024 (row counts, five table hashes, the `[derived_sites]` block, the meta key) |
| `worldgen/tests/golden/p6-04a-identity.txt` | Recorded from 0.47.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but `file`, `schema`, `table meta` and the five tables this stage writes (so every history table, every layer, `road` and `land_mark`), the row-range hashes of invariant 2, L, and both history reports without their `generator_version` line |
| `worldgen/tests/derive/p6_04a_checks.hpp` | `p604a_f`: constants, fields, golden and grid readers, glyph 33, stored-table reader, the invariants of 17 that need no draw, the identity lines |
| `worldgen/tests/derive/p6_04a_api.hpp`, `p6_04a_api_impl.hpp` | The adapter and the switch `UNMAPPED_P604A_API` (off) |
| `worldgen/tests/derive/p6_04a_property_common.hpp` | Invariants 1 to 8 on one world |
| `worldgen/tests/derive/derive_prizes_p604a_test.cpp` | `-prizes`: data, schema, meta, reader P1, P2, P5, S1, S4 on corrupt copies, report v7, words, accessors, both `from_rows` overloads, glyph |
| `derive_prizes_p604a_unit_test.cpp` | `-prizes-unit`: the grids |
| `derive_prizes_p604a_golden_test.cpp` | `-prizes-golden` and `-slow-prizes` |
| `derive_prizes_p604a_property_a_test.cpp`, `_b_test.cpp` | `-prizes-property-a` (shipped 0 to 9 at 512, determinism), `-b` (`prizes-small` 0 to 9; slow: shipped 3 at 2048) |
| `tools/worldgen-cli/tests/cli_prizes_test.cpp` | `worldgen-cli-tests-prizes` |

## What runs now (0.47.0) and what waits

Runs now and passes: the golden's constants, codes, fields, fixture values and data messages against the spec's
table; the reference's draws of stream 165 and of the den search against `worldgen::history::draw`, `pick` and
`stream_key`; glyph 33's rows, counts and colour; every hand-worked grid expect against the golden's grid lines, and
the coverage of 20.2 items 2 to 8 by the grids; the qualifying artifacts (4.1, from history) of `prizes-small` 0 to 2
(slow: 3, 4 and shipped 0 and 1 at 1024) against the golden; the identity golden on `roads-sea` 8 at 512 (slow: shipped
0 and 1 at 1024).

Waits for integration (each case returns with a MESSAGE): the stored tables, meta key and report block of the world
cases; the data checks; the corrupt copies; the words and accessors; the property files; the CLI file; the engine's
grid lines.

## Integration

1. `game/data/derive/prizes.toml` and copies wherever a fixture root carries `derive/sites.toml`.
2. `p6_04a_api_impl.hpp`: every name is the spec's (12.4, 13); `ws::PrizesTuning` is a GUESS (12.4 names only
   `prizes_tuning_from`). Define `UNMAPPED_P604A_API` in `p6_04a_api.hpp` and `cli_prizes_test.cpp`.
3. `engine_grid_lines(grid)` is unbound: it should run the stage on the grid's in-memory inputs and return the
   reference's result lines (`grid_result_lines` in the reference). Until then the unit test checks the golden only.
4. The older adapters: `p6_05_api.hpp` checks `GENERATOR_VERSION == "0.47.0"` (`engine_is_047`) and
   `p6_04_api.hpp` 0.46.0 or 0.47.0, so their integrated cases stop running at 0.48.0 until widened; P6-04's port
   (`site_tables_problem` in `p6_04_checks.hpp`) refuses kind 16 (S1) and knows no link 4, so P6-04's property checks
   on 0.48.0 worlds must read the rows of invariant 2 only. Not changed here (the lead's).

## Re-recording

`python3 -B worldgen/tests/reference/p6_04a_prizes_reference.py inputs` (0.47.0 `worldgen-cli`, `--cli PATH`), then
`golden` and `golden --check`. The world cases' inputs are 0.47.0 worlds: the stage reads only history and P6-04's
rows, both byte-identical at 0.48.0 (L-P4), so the golden does not move when the generator does. The identity golden is
never re-recorded (`identity --cli <0.47.0 cli>` reproduces it). `selfcheck` runs the grids and every world in
`~/.cache/the-unmapped/out/p6-04a/tests/in/` (45 worlds) through the invariants and prints the counts table.
`check-world <db>` compares a 0.48.0 world's five tables, meta key and report block with the reference.

## Readings (L-P5: the most literal reading, built into the reference)

- R-1 Until `game/data/derive/prizes.toml` exists, the shipped tuning is the table of 10.
- R-2 L is the largest id of kinds 11 to 15; with no P6-04 row, the largest `site` id (H).
- R-3 An artifact laid at two dungeon sites (both P6-04 8.3 item 1 matches) goes to the smaller site id.
- R-4 A hoard prize uses P6-04's inhabitant (before the tenant rule changes it).
- R-5 `lure_cells` 0 turns the lair rule off even at D = 0.
- R-6 7.2's laid rows include every open holding P6-04 8.3 item 1 places in a dungeon (states 3, 5, 6 as well as 4),
  so P2's "no other artifact is" reads "no artifact is the `ref` of two kind-1 rows" (see the spec issue below).
- R-7 Lesser prizes create no tomb or barrow dungeon row (L-S7 kept), so a fallen ruler's empty tomb gets no source 12
  to 14 unless P6-04 gave it a row.
- R-8 Invariant 2's `event_site` rows of links 1 to 3 are those at sites ≤ L: a den's own link-1 row (5.3) is new.
- R-9 "the hero is named by some 88" reads the role `hero`; the hero's realm is `figure.civ`.
- R-10 Source 10's cache kind is offerings with no draw; `prize_cache_worth` p50 is P6-04's `pq` over kind-4 rows.
- R-11 The new report lines follow `dungeon_levels_p50`; `event_site_rows` stays last.
- R-12 A reign's length uses the year of its `since_event`; E is `meta.history_end_year`; a den's `origin_year` is its
  key holding's `from_year`.
- R-13 Tenant T1 checks every artifact prize of the site; forge(0) is computed literally (no realm, no forge).
- R-14 P2 with a moved `ref`: artifacts are checked in ascending id, so the original (0 times) is named first.

## Spec issues

1. 17 item 2 says every `event_site` row with link 1 to 3 is unchanged, but 5.3 adds a link-1 row for each den
   (reading R-8).
2. P2 ("no other artifact is") conflicts with 7.2, which makes kind-1 rows for laid artifacts of states 3, 5 and 6
   that are not qualifying under 4.1 (reading R-6). The C++ check reads P2 as "each qualifying artifact once; no
   artifact twice".
3. 16 and 20.1 name glyph 32; L-P1 moves it to 33 (P6-05 took 32). The golden uses 33.
4. P3 has no corrupt-copy test: moving a hoard row breaks P1's order first, and moving a monster's lair changes
   history (a reader check of P5-02 fires first).
5. Untestable on generated worlds so far: a den placed at a fallback level (0 in 45 sampled worlds; covered by grid
   `dens`), fallen temples (one world), carried relics (three worlds), T4 (one world at 2048).

## Round 2 (2026-12-15)

The lead's rulings of 2026-12-15 (`~/.cache/the-unmapped/out/p6-04a/r2-rulings.md`): L-P11 neighbouring lairs, L-P10
the floor item, audits A1 and A2, and the shipped values after the calibration with five differences. Written on
branch `p6/04a-r2-tests` from d8602da6 without reading `sites_prizes.cpp`.

### What changed

| File | Change |
| --- | --- |
| `game/data/derive/prizes.toml` | `lure_cells` 192, `lure_neighbours = 1` after it, `ore` 500, `ore_lost` 900, `floor_item = 1` last, each new field with a one-line comment above it (the engineer writes the same file; the comment wording must be made identical at integration) |
| `p6_04a_prizes_reference.py` | `FIELDS` holds the shipped values of the rulings (35 fields); `OPTIONAL` (the two new fields, absent = 0); `SPEC_R1` (the r1 table, the grids' and the prizes-small fixture's base); `region_border` read in (a, b) order; L-P11 in the lair rule and invariant 3; A2 (`fatal` when the chosen lair has no dungeon row); `floor_item()` (L-P10); `meta_of` (the 36 `prizes.*` keys, compared by `check-world`); the reader check on `prizes.floor_applied`; the report line `floor_item`; grid lines `border` and `floor`; the command `census` |
| `p3_data_reference.py` | at 0.48.0 the two prizes fields are optional, absent = 0 written into the record (reading R2-6); `p3-01-data.txt` re-recorded: `game/data` a3806e8a..., `geo` cb6ed7ca..., `geo-small` cc2b7000... |
| `history_alliances_data_test.cpp` | the `game/data` content hash a3806e8a... |
| `grids.txt` | base tuning = the r1 table with both new fields absent (so every round-1 expect stands); grids `neighbours`, `neighbours-off`, `floor`, `floor-off`, `floor-order`, `floor-item`, `floor-artifact`, `floor-none` |
| `p6-04a-prizes.txt` | re-recorded from the reference: fields, `absent` lines, `small` lines with the new fields 0, data lines of the new fields, `derived_key floor_item`, a `floor` line and `report floor_item` line per grid, the new grids, per world case `floor_item` and three meta lines; the shipped 1024 cases move (ore caches); the prizes-small cases' rows and hashes do not move |
| `p6_04a_checks.hpp` | shipped column, `absent_fields`, `r1_tuning`, `with_absent`, `META_FLOOR_APPLIED`, `META_PRIZES` 36, `region_border` read; invariant 3 accepts a bordering region with `lure_neighbours` 1; floor invariants when the world carries `prizes.floor_applied` |
| `p6_04a_api.hpp`, `_impl.hpp` | the switch `UNMAPPED_P604A_R2` (off), `r2_live()`, `P604A_REQUIRE_R2()`, `round2_grid()`; prizes-small sets the new fields to 0 (absent) under R2; grids parse `border` and use `r1_tuning()`; under R2 `engine_default_tuning` reads the two members and the grid input fills `region_borders` (both GUESS-R2) |
| `derive_prizes_p604a_test.cpp` | the shipped-tuning case moved to R2; new R2 cases: absent fields load and are recorded 0; the 36 meta keys and the `floor_applied` refusals on corrupt copies (1 with `floor_item` 0, 2, missing); `lure_neighbours` 0 on shipped 0 at 512; the report key list gains `floor_item` under R2 |
| `derive_prizes_p604a_unit_test.cpp`, `_golden_test.cpp` | coverage of the new grids; round-2 grids skipped by the engine comparison without R2; golden `absent`, `meta_floor`, `meta_prizes`; world cases' rows, block and meta lines under R2 only |

### Readings

- R2-1 The new fields are optional (absent = 0) in every root, and the copies in the test roots and the prizes-small
  fixture gain none (rulings). The C++ prizes-small content is shipped plus the fixture's edits, so under R2 the
  adapter sets both new fields to 0 there.
- R2-2 "Item source" (L-P10) is a source whose prize is an item, kind 3: 2, 3, 4, 5, 7, 9, 11, 13, 14, 15. A pair is
  eligible when its condition held (the source was tried: the dungeon is eligible by 8.1 and `lesser_max` > 0; source 5
  with a forge event of 0 is not tried) and its draw failed, and its dungeon laid fewer than `lesser_max` lesser rows;
  a pair whose draw succeeded is never eligible (cut by the cap only when the dungeon is at `lesser_max`).
- R2-3 The report line is `floor_item = <prizes.floor_applied>`, after `dungeons_with_prize` and before
  `event_site_rows` (the rulings name no place).
- R2-4 After the floor the dungeon's lesser rows are the first `lesser_max` yielding sources in source order with the
  floor source yielding; goal 5 or 6 names the first of them (it may stay a cache), levels by 9.
- R2-5 The reader check's message is not ruled: the C++ tests require a refusal only (on `floor_applied` 1 with
  `floor_item` 0, on 2, and on a missing key; the last assumes L-P9 makes every `prizes.*` key required).
- R2-6 The loader writes an absent optional field into the record (as for routes' optional fields), so the content
  hashes of the test roots without the fields move too (`geo`, `geo-small`); if the engine hashes only the fields
  present, those two lines of `p3-01-data.txt` revert and `game/data` alone moves.
- R2-7 `region_border` is read once per world; L-P11 lets the lair's region be R or any b with (min, max) of (R, b) a
  row. The anchor of D and the tie (D, lair id) are 4.3's.
- R2-8 The grid base stays the spec r1 table so that every hand-worked expect of round 1 still holds; the shipped
  column moved for `fields()`, `FIELDS` and the shipped worlds only.

### Reference self-check (task 5)

`p6_04a_prizes_reference.py census` (shipped tuning of the rulings, the reference's own model on the history tables of
the 0.47.0 input worlds `shipped-<s>-1024`, seeds 0 to 19; the stage's input is byte-identical at 0.48.0): a carried
relic in 5 worlds (own region in 1, neighbouring region in 4; 6 relics carried, 5 of them to a neighbour), a den in 6
worlds, the floor item applied in 0, no eligible pair in 1 (seed 0: no artifact, no item and no item source whose
condition holds), not needed in 19; 0 invariant failures. `selfcheck` (the grids and the 45 input worlds): 0
failures. `golden --check`: same. So L-P10 fires on no default world of these 20; it is covered by the grids `floor`,
`floor-order`, `floor-none`, `floor-item`, `floor-artifact`, `floor-off`.

### Results on `linux-gcc-release` (d8602da6's engine)

Builds. `ctest -R 'prizes|alliances$|golden|partition'` with the round-2 `prizes.toml`: 5 of 21 pass (both partition
checks, `-prizes-unit`, `-orders-golden`, `-elevation-golden`); the 16 others (`-prizes`, `-prizes-golden`,
`-prizes-property-a`, `-b`, `worldgen-cli-tests-prizes`, `-alliances` and the goldens of relations, depths, artifacts,
vassalage, faiths, guilds, roads, routes, sites and marks) all fail on one line: d8602da6's loader refuses
`derive.prizes.lure_neighbours` and `floor_item` ("unknown key"). Every one needs the round-2 engine.

With d8602da6's `prizes.toml` put back for one run (to check the test changes against the round-1 engine):
`-prizes`, `-prizes-unit`, `-prizes-property-b`, `worldgen-cli-tests-prizes` pass, and in the run before the last fix
`-prizes-golden` and `-prizes-property-a` passed too (the fix touched only `prizes_tuning` and property-b). The
round-2 cases returned with their MESSAGE, and the round-2 grids were skipped by the engine comparison.

Only after integration (UNMAPPED_P604A_R2): the shipped-tuning case (A1), the three new cases of `-prizes`, the report
key `floor_item`, the engine lines of the eight round-2 grids, the golden world cases' rows, hashes, block and meta
lines (prizes-small 0 to 2; slow: 3, 4 and shipped 0 and 1 at 1024), and the floor and neighbour checks of
`stored_problems` on generated worlds.

### Integration

1. Make the comment lines of the two new fields in `game/data/derive/prizes.toml` identical on both sides.
2. Define `UNMAPPED_P604A_R2` in `p6_04a_api.hpp`; adapt the GUESS-R2 names (`PrizesTuning::lure_neighbours`,
   `::floor_item`, `SitesInput::region_borders`).
3. `p6_04a_prizes_reference.py check-world --tuning shipped --cli` on the round-2 worlds (it now compares the 36
   `prizes.*` keys and the `floor_item` line).
4. If the engine does not write absent optional fields into the record (R2-6), re-record `p3-01-data.txt` after
   changing `p3_data_reference.py`'s prizes default filling.

## Round 2, L-P10a (2026-12-15)

The lead's ruling L-P10a (the floor's second step, source 16 "arms of the fallen"), written without reading
`sites_prizes.cpp`.

### What changed

| File | Change |
| --- | --- |
| `p6_04a_prizes_reference.py` | `w_town`, `fallen_candidates`, `floor_fallen`: when step 1 finds no pair, source 16 at the fallen fortress of largest W-town (ties: smallest site); floor state `fallen`, `no_pair` now means neither step laid anything; invariant: with `floor_item` 1 and no artifact or item row, no fallen fortress with goal 0 or 6 is below `lesser_max`; `census` counts step 1, step 2 and nothing laid, and says what a world with nothing laid lacks |
| `grids.txt` | grids `floor-fallen` (largest W-town: a city's doubling beats a town's census maximum), `floor-fallen-tie` (`worth_max` 20 caps both: smaller site), `floor-fallen-cache` (after a cache below `lesser_max`; goal stays 6), `floor-fallen-max0`, `floor-fallen-off`, `floor-fallen-step1` (a tower's staff at chance 0 is step 1's pair, so no source 16); `floor-none`'s comment: step 2 finds no fortress below `lesser_max` |
| `p6-04a-prizes.txt` | re-recorded from the reference: the new grids' lines (146 added), and eight lines of `shipped-0-1024` moved (rows 10 to 11, `table dungeon_prize`, `prizes`, `prizes_by_kind`, `prize_items_by_class`, `prize_items_by_quality`, `floor_item`, meta `prizes.floor_applied` 0 to 1); no other line moved |
| `p6_04a_checks.hpp` | `stored_problems`: the L-P10a invariant above on stored rows (when the world carries `prizes.floor_applied`) |
| `derive_prizes_p604a_unit_test.cpp` | case "round 2 (L-P10a)": the golden's floor lines, then under `P604A_REQUIRE_R2()` the engine's prize and dungeon lines of the six grids |

### Readings

- R2a-1 A step-2 dungeon must also be eligible by 8.1 (goal none after 7.1 items 1 and 2; so not held and
  `lesser_max` > 0); the ruling names only "not held" and "fewer than `lesser_max`", but 8.1 and invariant 5 allow no
  lesser prize beside a goal. On the 40 census worlds both readings pick the same dungeon.
- R2a-2 The row goes after the dungeon's lesser rows (16 is above every fortress source, 1 to 7); the goal is the first
  lesser row when the dungeon had none (it may stay a cache), else unchanged.
- R2a-3 `sources` result lines do not list 16 (never tried); the `floor` line names it (`floor <site> 16`). The
  subkind draw is `draw(K_Z, 2, site, 16, 0)`.
- R2a-4 W-town is computed with the cap `worth_max` (it is "the worth source 1 computes").

### Census (the round-2 engine's worlds `r2-impl/s1024/w0` to `w39`, the reference's model)

Step 1 applied in 0 worlds, step 2 in 3 (seed 0 at s111, seed 25 at s19, seed 36 at s46), nothing laid in 0, floor
not needed in 37; 0 invariant failures. No world is left without an artifact or a lesser item.

### Results on `linux-gcc-release`

Builds; both partition checks and `-prizes-unit` pass; `-prizes-golden` fails as before on the round-1 loader's
refusal of the round-2 fields (needs the round-2 engine). `golden --check` same, `selfcheck` 0 failures on 45 worlds.

### Integration

The round-2 engine gains source 16; with `UNMAPPED_P604A_R2` the new case and the generic engine-grid case compare
the six grids, and `stored_problems` checks the L-P10a invariant on every generated world with the floor key.
