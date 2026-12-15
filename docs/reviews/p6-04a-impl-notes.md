# P6-04a Dungeon prizes: implementation notes

Generator engineer, 2026-12-14, branch `p6/04a-impl` (from P6-05 at 0.47.0), spec `docs/specs/p6-04a-dungeon-prizes.md` r1, lead rulings L-P1 to L-P5. Generator 0.48.0, schema 25, world report v7, history report v23 unchanged, stream 165 `derive.sites.prize`, den site kind 16, den glyph 33.

## What was built

- Rules (`worldgen/src/derive/sites_prizes.cpp`, new): `PrizesTuning` and `prizes_tuning_from` (field table `prizes_fields()`), the plan (`plan_prizes`: P6-04's provisional dungeon rows, the fallen temples of 4.4, qualifying, laid and loose artifacts, groups by anchor cell, the lair rule), `finish_prizes` (dens' dungeon rows, the tenant rule, goals 7.1, prize rows 7.2, lesser prizes 8 with sources 1 to 15, levels 9, links with link 4), and the public pure `tenant_of` and `lesser_prizes_of`. Den placement `place_dens` in `sites_place.cpp` (anchor kept when dry, in R, not taken, not near; else P6-04's search with kind 16 and the group key on stream 163, no `walk_area` condition).
- Stage `sites` (`sites.cpp`): `derive_sites(input, t, pt)` (the old two-argument form uses `PrizesTuning{}`), writes `dungeon_prize`, `sites.den_fallbacks` and the `prizes.<field>` meta keys (reading 1).
- Tuning id `derive.prizes`: schema `derive_prizes_schema` (`src/data/kinds_roads.cpp`), registered in `kinds.cpp`, `game/data/derive/prizes.toml`; copies in the test roots `geo`, `geo-small`, `routes`, `sites` and also `marks` (the kind requires every id).
- Schema 25: `DDL_DUNGEON_PRIZE` after `land_mark` (48 statements), `DungeonPrizeRow`, `StageWriter::write_dungeon_prize`, `read_dungeon_prize_rows`, `StageContext::write_dungeon_prize`; `StageContext::beasts()` and `beast_populations()` (the committed rows now carry them); `SitesInput` gains `beasts`, `beast_populations`, `settlement_census`.
- Reader checks (`site_checks.cpp`): S1 (kinds 11 to 16, dens after), S5/S6/S7 of the dens (`den_checks`), D1 to D4 and E1 against the recomputed outcome, P1 to P5 (`prize_checks`) after D1b, and `dungeon_prize: rows in a world without sites`.
- `SiteIndex`: `PrizeRow`, `prizes`, `prizes_of`, `prize`, `dungeon_of_artifact`, the `from_rows` overload with prizes, the words `prize_kind_word`, `item_class_word`, `quality_word`, `cache_word`, and 16/6/7/5/6 in the old word functions. `load` reads the table and the meta keys.
- Report v7 (`REPORT_HEADER_V7`): eight inhabitant and seven goal counts and the ten new lines after `dungeon_levels_p50`.
- Glyph 33 `GLYPH_DEN` (`MARKER_DEN` 139,90,43, 7 fill cells), `MarkerOptions::dens`, drawn by `draw_site_markers` after the other derived sites, ascending id. The CLI needs no change: `render --markers` draws dens by default and `report`/`hash` pick up the table; no option was added (the spec names none).
- Engineer test `worldgen/tests/p6_04a_engineer_test.cpp` (runs in `-other`): tuning, glyph and words, invariants 3, 5 to 7 on seed 0 at 512 (that world has no lost relic; the 1024 sweep below covers dens).
- The marks stage reads only kind 11 of the derived rows (`marks.cpp` 518), so a den creates and moves no land mark (L-P4); no change was needed there.

## Readings (numbered for the lead)

1. **The prize tuning is stored in meta** as `prizes.<field>` (33 keys, all fields). The spec's P4 recomputes the rows "draws included", and almost every rule (lure_cells, menace, temple switch, chances, worths) depends on the tuning, which the reader cannot otherwise know; without it every fixture world with non-shipped tuning (`prizes-small`) would fail its own reader. Precedent: `sites.barrow_min_dead`, P6-05's `marks.*`. Missing or out of range = `meta_value_invalid`. Spec 12.3 names only `sites.den_fallbacks`: a deviation the reference and tests must know.
2. **Goal 7.1 item 1 and the `a` of 9** count P6-04's laid artifacts of every state (3, 5, 6 at a standing sanctum) as well as the prize rows; otherwise a tomb's buried relic or a hoarded relic would lose its goal, against PR11. Only qualifying artifacts (state 4; state 6 at a fallen temple) get kind-1 prize rows (P2).
3. An artifact laid by 8.3 item 1 in two dungeons (two lairs on one settlement) is laid in the smallest site.
4. A tomb's level stays `1 + [goal != 0] + [inhabited]`, so a lesser goal also adds a level (literal).
5. Source 5 needs a realm: `owner_civ` 0 has no forge. Source 5's forge depth is `mine_depth` (P6-04 2) over every kind-3 site the realm founded, ended or not.
6. Hoard rows: `subkind` 0, `civ` and `figure` 0, `worth` = min(`worth_max`, hoard) so invariant 7 holds.
7. T2 drops a beast whose `count x menace` is 0 (only possible with `den_menace_min` 0 and a beast of menace 0).
8. "Stands at E" for a held tomb: the settlement exists and has no `ruined_year`; a caster's tomb with settlement 0 is never held.
9. S5 to S7 of the dens run after P6-04's S1 to S8 (the plan needs P6-04's rows to be sound); a stored den is matched to the first unused den group with its `origin_event` in (origin_event, key) order; a group with no den gives `derived_site: artifact a<key> has 0 dens`. S7 for P6-04's rows stops at the first den.
10. P1's rank: kind 1 (ascending ref), kind 2, then kinds 3 and 4 together (source order cannot be told from the rows; P4 checks it). Hoard rows must have subkind 0.
11. Cache sources 1, 6, 8, 12 draw their kind from their table; source 10 is always offerings and draws nothing at k = 2; fixed-class items (staff, relic, regalia) draw nothing at k = 2.
12. A den's `anchors` entry in `SitesResult` is 11 (holding), its level as searched (0 at the anchor).

## Identity against 0.47.0 (seeds 0 to 4 at 1024, `hash --detail`)

Moved on every seed: `file`, `schema`, `table meta`, `table dungeon`, new `table dungeon_prize`. Seed 3 (one den) also `table derived_site`, `table site_layout`, `table event_site`; a row-level comparison shows every 0.47.0 row of `derived_site`, `site_layout`, `event_site` and `land_mark` kept, the additions being the den (s220, kind 16), its layout row and its link-1 row. Dungeon rows changed: 5 to 9 per world (levels and lesser goals). Full history reports identical but for `generator_version`. `land_mark` identical.

## Measurements (seeds 0 to 19 at 1024, default tuning; spec 18.1 targets)

| Item | Measured | Target |
| --- | --- | --- |
| worlds with an artifact prize (PZ1) | 9 of 20 (45%); worlds with an artifact goal 12 | 50% pooled |
| qualifying relics: laid / carried / denned | 2 / 0 / 12 (fallen temples 1) | reported |
| dens per world | 0 to 3, 12 in 20 worlds, none at a fallback level noted | reported |
| tenants (dens and tenanted) type 6 / 7 / 0 | 6 / 8 / 0 (100% inhabited) | PZ3 90% |
| `dungeons_with_content` per-world median | 544 per mille (419 to 760) | PZ4 600 to 900 (miss) |
| goal shares of dungeons with a goal | cache 46.7%, book 26.1%, hoard 12.7%, artifact 6.9%, item 4.6%, seal 2.9% | PZ5 none above 45% (cache misses) |
| worlds where every goal is a book | 0 | PZ6 at most 5% |
| lesser items / caches | item in 13 worlds (65%), cache in 20 (100%); items 31, caches 159 (84% of lesser) | PZ7 80% / 90%, neither above 70% (miss) |
| item classes arms/armour/regalia/relic/staff | 12/11/0/8/0 (arms 39%) | none above 40% |
| cache kinds coin/jewels/plate/ore/offerings | 71/12/51/15/10 (coin 45%) | none above 50% |
| worlds with a dungeon of 3+ levels | 20 of 20 | PZ8 50% |
| file growth | +4,096 bytes per world (one page) | PZ10 20 KB |
| processor time (seeds 0 to 4, old / new) | 27.59/27.74, 27.73/27.86, 28.07/28.13, 27.26/27.38, 27.03/27.12 s (+0.1 s) | PZ10 +0.3 s |

Nothing tuned. PZ1's ceiling is history's: 9 of 20 worlds end with any qualifying relic, and no lair took one (no living monster's lair within 48 cells in the region in 20 worlds). PZ4, PZ5 and PZ7 point at the cache chances (too many caches, too few items) for the calibration round.

## Tests run

- Engineer test: 3 cases, 69 assertions, pass.
- `ctest -R "sites|marks"` on `linux-gcc-release`: 13 of 14 pass; `worldgen-tests-sites-golden` fails because the P6-04 identity golden lists the tables of a world and now meets `table dungeon_prize` (pinned by contract; not re-recorded).
- The full default suite was not run (brief); expect the P6-05 pattern of failures on pinned versions, schema 24, report v6, DDL/table lists and counts, content hashes of the data roots (new `prizes.toml`), marker images, world hashes.
- Determinism lint: 0 findings. `linux-gcc-release` and `linux-clang-asan` build with no warning; the engineer test passes under ASan and UBSan.

## For the determinism auditor

- Stream 165 keys: (1, site, source, 0), (2, site, source, 0), (3, site, 0, 0|1); den search keys (16, group key, 0, level) on stream 163.
- `PrizeFacts` builds ordered maps and sorted vectors from the in-run committed rows (`beasts` and `beast_populations` are new in `CommittedRows`); the reader builds the same from `LoadedHistory`.
- `prizes_fields()` uses pointers to members (no pointer values reach output).
- Worths: `checked_mul`, then `max(1, .)` and `worth_max`.

## Round 2 (lead rulings L-P10, L-P11, audit A1 and A2; 2026-12-15)

Generator engineer, branch `p6/04a-r2-impl` from d8602da6; generator 0.48.0 and schema 25 unchanged.

### What changed

- **L-P11 neighbouring lairs** (`plan_prizes`, `sites_prizes.cpp`): a candidate lair lies in the group's region or, with `lure_neighbours` 1, in a region that shares a `region_border` row with it; the smallest (D, L id) over every candidate, one strict `<` over sites in ascending id, so the own region gets no preference (audit A3). D stays anchor-based.
- **One definition of a living lair** (audit A3): `Facts::living_near(m)` (spec 2 "living monster near a cell") and `Facts::living_lair(site)`, built once in `Facts` (sorted vector); `PrizeFacts::live_lairs_` is gone. P6-04's `lair_dweller` (8.2, "alive at E", no wake test) stays a distinct term on purpose: merging it with the lure would change P6-04's inhabitants (a horror is an inhabitant, never a lure).
- **Borders** (audit A3): `SitesInput::region_borders` (new, last member), read into `Facts::borders_`, a sorted unique vector of both orders; `Facts::borders(a, b)` is a binary search. The stage passes `context.region_borders()`; the reader (`SiteIndex::load`) reads `region_border` and passes it through `SiteCheckWorld::region_borders`.
- **L-P10 floor item** (`finish_prizes`, now three passes): pass 1 computes tenants, artifact goals, the 7.2 rows and the lesser rows of every dungeon and collects the misses; if `floor_item` is 1 and no row is of kind 1 or 3, the miss of highest chance (ties: smallest site, then source order) is laid by running `lesser_for` again on that dungeon with the source forced to yield (every other draw with its normal key); pass 3 sets lesser goals, ids and levels. `PrizeOutcome::floor_applied`, `SitesResult::floor_applied`, meta `prizes.floor_applied`.
- **A1**: `PrizesTuning{}` equals the shipped file (calibrated values and the two new fields).
- **A2**: `finish_prizes` fails (`fail()`) when an artifact prize's site has no dungeon row.
- Tuning: `lure_neighbours` (after `lure_cells`) and `floor_item` (last), both `Field::optional`, int(0, 1), default 0; 35 fields, 36 `prizes.*` meta keys. Shipped `prizes.toml`: `lure_cells` 192, `lure_neighbours` 1, `ore` 500, `ore_lost` 900, `floor_item` 1.
- Reader check (in `site_tables_problem`, first after `sites_ran`): `meta: prizes.floor_applied is 1 while prizes.floor_item is <v>`; a missing or non-canonical `prizes.floor_applied`, or one above 1, is `meta_value_invalid` in `SiteIndex::load`.
- World report: `floor_item = <prizes.floor_applied>` after `dungeons_with_prize`.
- Engineer test: 35 fields and their order, the new defaults; the lair choice recomputed from the tables on seed 4 at 512 (three relics, all carried to a neighbouring region); the floor on two worlds of a scratch data root with `history.artifacts.world_max` 0 and every item chance 0, floor on and absent: the "on" world equals the "off" world plus one item row, its dungeon's goal recomputed, and both pass the reader checks.

### Readings

1. "Item source" of L-P10 = the sources whose prize is an item (2, 3, 4, 5, 7, 9, 11, 13, 14, 15); cache sources never count.
2. A pair is eligible when the dungeon is eligible (8.1), the source is in its list, its condition held (the `Candidate` is set, including 8.3's "the source does not yield" when forge has no event, which is not eligible), the source was reached before the dungeon had `lesser_max` rows, its draw failed, and the dungeon ends below `lesser_max`. A source of chance 0 whose condition holds is eligible (the draw failed); among chances 0 it wins only when nothing higher is eligible.
3. The forced source is laid in its source-code place among the dungeon's lesser rows (rerunning `lesser_for`); since the dungeon ended below `lesser_max`, no later yield is cut. Every later prize id shifts by one; goals are assigned after the floor, so they follow.
4. The three meta keys are written in every world that runs `sites`, so a data root without the new fields gives a world whose meta differs from d8602da6 by the three keys (all 0), and whose `content_hash` differs too, since the canonical encoding of a definition includes the defaults of its optional fields (as for `routes.shared_ground`). Every other table is identical (below).
5. The report line `floor_item = 0|1` prints `prizes.floor_applied` (what the ruling says it records), placed after `dungeons_with_prize`.
6. The reader check is the one-way test of the ruling only; the reader does not compare `prizes.floor_applied` with its own recomputation (a world whose rows hold the floor item but whose meta says 0 passes P4). Proposed for the auditor as a possible addition.
7. `lesser_prizes_of` (public, one dungeon) knows nothing of the floor, which is a whole-world rule.

### Measurements

Absent fields (scratch root: the shipped root with d8602da6's `prizes.toml`), seeds 0 to 2 at 1024, d8602da6 build against this one: `hash --detail` differs in `file` and `table meta` only; meta differs in `content_hash` and the three new keys (0).

Identity against 0.47.0 (p6-05 build, data root of e14d116f), seeds 0 to 4 at 1024, shipped values: all 42 tables other than `meta`, `dungeon`, `dungeon_prize`, `derived_site`, `site_layout` and `event_site` identical row for row (history, layers, `land_mark`), `derived_site` kinds 11 to 15 identical, the 0.47.0 `site_layout` rows identical.

1024, seeds 0 to 39, shipped values (`--until sites`):

| Measure | Value |
| --- | --- |
| worlds with a carried relic | 9 of 40 |
| carried relics by own / neighbouring region | 2 / 9 |
| dens | 23, in 17 worlds |
| worlds where the floor applied | 0 |
| worlds with no artifact or item row and no eligible pair | 3 (seeds 0, 25, 36) |

The floor never fired: in the 37 worlds with an artifact or item row it is not needed, and in seeds 0, 25 and 36 no item source had a failed draw (most item chances are 1000 after calibration, so a source whose condition holds always yields; those worlds hold caches and hoards only). "No boring worlds" is therefore still missed in 3 of 40 worlds; widening the eligible pairs (for instance to sources cut by `lesser_max`, or to cache-only dungeons turned into an item) is the lead's call.
