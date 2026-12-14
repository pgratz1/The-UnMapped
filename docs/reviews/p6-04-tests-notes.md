# P6-04 sites and dungeon records: test writer's notes

Spec: `docs/specs/p6-04-sites-dungeon-records.md` r2. Written from the spec alone, before the implementation (branch
`p6/04-tests` at 0.45.0, schema 22); the implementation was not read.

## What exists

- **Reference** `worldgen/tests/reference/p6_04_sites_reference.py` (Python 3, standard library only; reuses
  `p6_03_routes_reference.py` for the keyed draws, `stream_key`, the P3-02 weighted pick and the points codec). It reads
  a world file with `sqlite3` and recomputes, from the rule text, the `derived_site` rows (placement included), the
  `site_layout`, `dungeon` and `event_site` rows, every figure's resting place, the meta keys, the `[derived_sites]`
  lines and the glyphs and pixels of 16. Commands: `golden [--check]`, `vectors`, `identity [--cli PATH]`, `inputs`
  (generates the 0.45.0 input worlds into `~/.cache/the-unmapped/out/p6-04/tests/in/`), `fixture-tuning`,
  `check-world <db> [--tuning shipped|small|DIR]` (replays a world and compares every row of the four tables and the
  meta keys; on a world without the stage it prints the invariant check only), `dump <db>` (per-site anchor, level and
  fallback, for validation's 21.2) and `selfcheck` (invariants 1 to 7 of 20 on its own output for every input world,
  the grids and the reader lines).
- **Fixtures**: `worldgen/tests/data/sites/derive/sites.toml` (23.4: `barrow_min_dead` 50, `field_max_cells` 8,
  `fallback_factor` 1, the rest as 10's shipped values); `worldgen/tests/data/sites/grids.txt` (seven hand-made grids,
  format at its head): `anchors` (pass col, path, neither; built way entry, first cell, trace-0 road, no 142 cause;
  default with 0, 1 and 2 standing towns, founding tie by id; a ruin), `coast` (landing with and without a beach cell in
  the ring), `ring` (probes: ring bounds at 5 rmin and 5 rmax, walk, gap 0 and 2, road in force, ended and not yet
  built, the rise, rmin 0), `levels` (levels 1, 2 and 3 forced), `fatal` (a region with no dry cell), `rest` (tombs of a
  ruler and a caster, an exile, a caster with no tower, a barrow via an 86, an 86 with no battle cause, graves at a lair
  in and out of the death region and at a holding, books, links with the de-duplicated 116 and a second 116), and
  `dungeons` (every row of 8.1, the lair on a ruin, sealed, awake and broken out, a faction alive and ended, a dead
  monster's hoard, goal priority, barrow levels). The grid results were worked out by hand from the spec before the
  reference ran and agree with it; the unit test holds the hand values.
- **Golden** `worldgen/tests/golden/p6-04-sites.txt` (from `golden`): constants, codes, fields, `[derived_sites]` keys,
  data messages, layout-seed and draw vectors, 6.4's worked example, glyph drawings and counts, canvas hashes, every
  grid line, reader lines on corrupt grid rows, and the world cases `sites-small` 0 to 4 at 512 and shipped 0 and 1 at
  1024 (row counts, the four table hashes in the `hash --detail` convention, the report lines, the meta keys), computed
  on 0.45.0 worlds (history is the stage's exact input).
- **Identity golden** `worldgen/tests/golden/p6-04-identity.txt` (from `identity --cli` with a 0.45.0 `worldgen-cli`):
  `hash --detail` without `file`, `schema` and `table meta` for shipped 0 and 1 at 1024 and roads-sea 8 at 512, and the
  SHA-256 of both history reports of each.
- **C++** (`worldgen/tests/derive/`): `p6_04_checks.hpp` (namespace `p604_f`, the port of the reference: inputs through
  `WorldReader`, intents, masks, the search, anchors, rest, links, dungeons, `site_tables_problem`, the report lines,
  glyphs, the drawing, table hashes, the grid parser, the corruptions); `p6_04_api.hpp` (constants, the switch
  `UNMAPPED_P604_API`, `P604_REQUIRE_INTEGRATED()`, worlds through P6-02/P6-03 helpers, the declarations of the seams
  and their stubs); `p6_04_api_impl.hpp` (the seams against the guessed library names of 12.5, 13 and 16, with the
  per-file-state cache of the loaded `SiteIndex`, as P6-03's); `p6_04_property_common.hpp`; tests
  `derive_sites_p604_test.cpp` (data, schema refusal, layout seeds and ids, `--until routes`, meta keys, reader S1 to
  E1 and the no-sites messages through `SiteIndex::load` with the exact first error, `SiteIndex` rows and queries,
  report v5, drawing), `_unit_test.cpp` (hand values on the grids; library against port on every grid and probe),
  `_golden_test.cpp` (sites-small 3 and 4 and shipped 0 and 1 at 1024 in the slow suite), `_property_a_test.cpp` and
  `_c_test.cpp` (sites-small 0 to 4 and 5 to 9 at 512), `_property_b_test.cpp` and `_d_test.cpp` (shipped 0 to 4 and 5
  to 9 at 512; slow suite `sites-slow` in `_b`: shipped 0 and 1 at 1024, seed 3 at 2048); `tools/worldgen-cli/tests/cli_sites_test.cpp`.
- **CTest**: `worldgen-tests-sites`, `-sites-unit`, `-sites-golden`, `-sites-property-a` to `-d` (23.1 names `-a` and `-b`;
  split in four so that each entry stays near 40 s),
  `-slow-sites` (suite `sites-slow` of the property-b and golden files), `worldgen-cli-tests-sites`.

What runs before integration: the golden test's port cases (every non-world line, `sites-small` 0 to 4 at 512 and the
identity of roads-sea 8 at 512 on this engine's worlds), the unit test's hand values, and the property tests' port
invariants on the generated worlds. Everything that needs 0.46.0 returns with a MESSAGE.

## Readings

R-1 (10). Until `game/data/derive/sites.toml` exists the reference and the port use 10's table as the shipped tuning.

R-2 (5.1, 6.3). A caster's tower is the `site` participant of the latest event (largest id) of kind 90 or 109 naming
the figure with year at most the year of death. A caster with no such event has no tower and gets no tomb.

R-3 (5.1). "Died at home" is figure status 3 and either role 1 (ruler) with `death_settlement` > 0, or role 5 (caster)
with a tower (R-2). The tomb's `settlement` is the death settlement (ruler) or the tower's settlement (caster).

R-4 (7.1). rest(f)'s tomb is found by `origin_event` = f's `death_event`, as written; f's own key is not consulted.

R-5 (6.3). The road of a built way is the `road` row whose `built_event` is the smallest kind-142 cause of the battle; if
several rows name that event, the smallest road id.

R-6 (7.1, 15, 20 invariant 1). An artifact in open state 5 whose holder has rest = 0 (a burial recorded only by the
holding, with no kind-116 event naming the figure: seen with a `figure_died` holding event) gets no resting place. The
spec's "every figure buried with an artifact a resting place (`resting_artifacts` equal parts)" then fails; see A-1.

R-7 (6.3). A grave needs the state-5 holding of its 116; with none the reference raises a fatal
(`sites: grave of f<id> has no holding of e<id>`). No 0.45.0 world in the sweep reaches it.

R-8 (6.3). A grave at a lair: figure status 5, the monster of the death event's `monster` role, its `lair` site, used
only when that site's region is the figure's `death_region`; else the holding cell.

R-9 (14, S2, D1, E1). Where two lists disagree, the message names the smaller of the two differing keys at the first
differing position (a missing list end names the other side's key).

R-10 (14, S6). The coverage loop runs battles ascending (kind 11, then 12), then figures ascending (13, then 14), then
settlements ascending (15), and reports the first subject whose count is wrong.

R-11 (7.2). Rows of the three links are built in that priority; a (event, site) already present keeps its first link.

R-12 (16.1). A halo cell is a class-0 cell of the glyph box with an ink cell among its eight neighbours (P4-04 5.1);
fill colours: battlefield (170, 30, 30), the others (112, 132, 82); halo (240, 240, 240); ink black.

## Ambiguities for the lead

A-1 (20 invariant 1, 15). Holdings in state 5 without a 116 exist at 0.45.0 (shipped 3 at 1024: a5 with f37; shipped 5
at 1024: a6 with f63; shipped 8 at 512: a1 with f37; each holding's event is a `figure_died`). Under 7.1 the figures have
no resting place, so `resting_artifacts` parts differ. The property tests report these with MESSAGE and do not check
"equal parts". Either 5.1 should give such a figure a grave (origin: the holding's event) or invariant 1 should read
"every figure named by a 116".

A-2 (20 invariant 2). "Every site of either table has ... a cell in its region" fails for a history site at 0.45.0
(shipped 6 at 1024: harbour s10, kind 10, whose cell lies in region 36 while its row says 40). The stage does not change
`site`, so the reference and the tests apply the cell condition to derived sites only and report history sites with
MESSAGE.

A-3 (21, 23.2 item 4). No 0.45.0 world in the sweep places a site at level 2 or 3; those levels are covered by the
`levels` grid only. The level-1 share at 512 is sometimes above 3% (shipped 7 at 512: 25 of 160).

## Not covered yet, and why

- The library's function signatures are unknown: `p6_04_api_impl.hpp` guesses `worldgen/derive/sites.hpp` names
  (`SitesTuning`, `layout_seed`, `place_site`, `derive_sites` on in-memory `SitesInputs`) and the `SiteIndex` API of 13.
  `to_inputs` is a FAIL stub to be written against the real inputs. Only that file needs adapting.
- The order of the whole overlay with routes and history markers (23.2 item 10) is checked only through `render
  --markers` in the CLI test (most derived glyph centres show ink; history glyphs above); a pixel-exact composite needs
  `p4_markers_reference.py --version 0.46.0`, which is the validation specialist's.
- The 21 targets (rates over 100 seeds) are the validation specialist's.
- `meta_value_invalid` for a bad meta key is checked as "load fails" without its exact text (12.4 names the code only).

## Older goldens and tests at integration

Per 24 (L-M1): `table meta` lines, the world-file hashes and whole-report hashes move by the version constants (0.46.0,
schema 23, report header v5); P6-03's tests that pin `# worldgen report v4` (`cli_routes_test.cpp`,
`derive_routes_p603_test.cpp` and its constant `REPORT_HEADER_SPEC`) need the v5 header; `p4-04-markers.txt` and every
hash case's `markers.txt` move where derived glyphs are drawn. No other golden line moves.

## Integration steps

1. Ship `game/data/derive/sites.toml` with 10's values (the fixture copy is `worldgen/tests/data/sites/derive/sites.toml`).
2. Adapt `p6_04_api_impl.hpp` to the real names (each marked GUESS), write `to_inputs`, then uncomment
   `#define UNMAPPED_P604_API 1` in `p6_04_api.hpp` and in `tools/worldgen-cli/tests/cli_sites_test.cpp`.
3. Run `python3 -B worldgen/tests/reference/p6_04_sites_reference.py check-world <db> --tuning small` on sites-small
   worlds and `--tuning shipped` on shipped ones; the C++ golden test's world cases compare the stored tables with the
   golden's hashes.
4. The golden file is never regenerated to make a C++ test pass.

## What was compiled and run

- Built with `linux-gcc-release` at 0.45.0 (no warnings as errors left). Compiled: every test file and the
  `p6_04_checks.hpp` port, with the stubs of `p6_04_api.hpp` (the switch off). Not compiled: `p6_04_api_impl.hpp`,
  whose library names are guesses.
- Run (release, 0.45.0): every P6-04 entry and both partition checks pass, the slow entry too. Quiet times: unit and
  main below 1 s (the main file's cases all wait for integration), golden 69 s under `-j 8` load, each property shard
  42 s quiet (80 s under load), `-slow-sites` 258 s under load.
- Reference `selfcheck` (0 failures) on its own output for shipped 0 to 9 at 1024 and 512, sites-small 0 to 9 at 512,
  roads-sea 8 at 512, the grids and the reader lines; `golden --check` reproduces the golden.
- Shipped seeds 0 to 9 at 1024, totals (median per world): battlefields 951 (87.5), barrows 511 (44.5), tombs 571
  (54.5), graves 14 (1), ruins 314 (28.5); placements at level 1: 63, levels 2 and 3: none; dungeons median 121.5, by
  origin tomb 1082, mine 28, fallen fortress 155, cult sanctum 3, lair 105; R-6 notes in 3 worlds.
