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
