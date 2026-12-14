# P6-04 integration notes

Generator 0.46.0, schema 23, world report v5, 164 streams. Branch `p6/04-sites-dungeons`, with `p6/04-tests` merged in (38147fd9). This round binds the test adapter to the library and settles every difference between the implementation and the reference. It brings the default suite on `linux-gcc-release` to green, except for the goldens that validation records. The gdext viewer, the slow suites and the other presets were not run (out of scope).

## Lead rulings applied (2026-12-13)

- **L-S2** (tests' A-1): a figure whose artifact holding is in state 5 (buried, open) gets a resting place even when no event 116 names it. The place follows the usual order: tomb, then the barrow of its last battle, then a grave. A grave's origin event is the holding's event.
  - **Library:** `Facts::grave_origin` and `holding_graves` (`sites_internal.hpp`, `sites.cpp`) give a figure with no 116 its smallest-artifact open state-5 holding. `intents_of`, `DerivedIndex` (key order of a grave group of a non-116 origin), `rest()` and reader checks S5 and S6 (`site_checks.cpp`) use it.
  - **Reference and C++ port:** the same rule (`grave_origins`). The loader reads the roles of the holdings' events, and S5 fits a grave of a non-116 origin to the first unused figure of that event.
  - **Invariant 1** ("equal parts") is a hard check again in the port (`invariants`) and the reference; `p6_04_property_common.hpp` no longer turns it into a MESSAGE.
  - **New grid** `rest-holding`: a grave from a holding, a barrow over a buried holding, and a closed holding that gives nothing.
- **L-S3** (A-2): invariant 2's "cell in its region" applies to derived sites only. Seed 6's harbour, and the history site s10 in one replay world, print as a note. Table `site` is untouched.
- **A-3** accepted: placement levels 2 and 3 are tested on the grids only.

## Readings made in integration (for the lead: L-S4 onward)

- **L-S4** (10, `sites_rings`): when both pairs fail, the check gives both messages, field rings first, joined by `; `. The spec's "(in that order)" and the test's both-messages case agree; the implementation returned only the first. The test writer's reading is the closer one, so the implementation changed.
- **L-S5** (6.3, grave anchor): a 116 with no open state-5 holding anchors its grave at the seed cell of f's `death_region`, or of the 116's region when f has none. If neither region exists, the stage fails: `the grave of figure f<id> has no region`.
  - This is the implementation's I-2. The reference's R-7 raised a fatal instead.
  - The spec names only the holding's cell, so it decides neither way. The implementation's reading is kept, and the reference and port are changed.
- **L-S6** (7.1, two tombs of one death event): two figures who die in one event each get a tomb. The tombs pair with the figures by ascending id (I-3), and rest(f) is the tomb keyed on f first, then the first tomb of its death event (I-4).
  - The reference's R-4 took the first tomb of the event for every such figure, and its reader refused the second tomb (`figure f1 has 2 sites of kind 13`).
  - "The tomb" in 7.1 assumes there is only one, so the spec does not decide. The implementation's reading is kept, and the reference and port are changed (S5 pairing and `resting`).
  - **New grid** `rest-shared` covers L-S5 and L-S6.
- **N-1 The adapter.** `p6_04_api_impl.hpp` maps to the real names:
  - `to_inputs` builds an owned `SitesInput` from the port's `World`. Roles and values become catalogue seqs through `compiled_event_catalogue()`; an unknown name fails a REQUIRE. Participants are in role-seq order, and roads are encoded with `encode_points`.
  - `engine_derive` calls `derive_sites` and maps level -1 to none; `rest` comes from `resting_places`.
  - `engine_place` calls `place_site` with `PlaceMask` and an `Anchor`.
  - The per-file SiteIndex cache is kept.
  - `UNMAPPED_P604_API` is defined in `p6_04_api.hpp` and in `cli_sites_test.cpp`.
- **N-2 Identity.** The identity test reads the history report's `generator_version = 0.46.0` line as 0.45.0 before hashing. That line is the only one to move (L-S1, L-M1). `p6-04-identity.txt` is unchanged and holds on shipped 0 and 1 at 1024 and `roads-sea-8`.
- **N-3 Older literals,** brought to 0.46.0 in the manner of P6-03's N-8:
  - **Versions:** version 0.46.0 and schema 23; "this build reads 23"; the above-version cases now use 24; `SCHEMA_SPEC` 23, `STREAMS_SPEC` 164 and `EMPTY_WORLD_PAGES` 60 in the history adapters and supports. `p6_03_api.hpp` keeps its P6-03 spec constants and gains `REPORT_HEADER_NOW`.
  - **Counts:** streams 164, with every offset from the end moved by 2; DDL 46; tables 46 or 47; empty world 60 pages and 245,760 bytes; line and table indices after the new tables.
  - **Lists and texts:** `meta.stages` and the stage lists end in `sites`; the `--until` message lists `sites`; table lists and `[tables]` texts include `derived_site`, `dungeon`, `event_site` and `site_layout`; the report header is v5.
  - **`p0_04_reference.hpp`** gains the four DDL constants (spec text) and their empty hashes (9, 7, 3 and 2 columns).
- **N-4 Harnesses:**
  - `cli_markers_test.cpp` and `markers_support.hpp` draw `draw_site_markers` from the world's `SiteIndex` between the routes and the glyphs (16.2).
  - `cli_history_test` compares the default run with `--until sites`.
  - `cli_routes_test` and `p6_03_property_common.hpp` leave out the four new tables when comparing `--until routes` (or history) with the full run.
  - `derive_routes_p603_test` stops the `[routes]` block at `[derived_sites]`.
  - `cli_p1_07_identity_test` leaves out the four new table lines.
  - `markers_glyph_test` now uses base 32 as its undefined glyph, since 28 to 31 are defined (16).

## Defects fixed in the implementation

- **D-1 (11, stream 163).** `place_all` keyed the placement draw of battlefields and barrows on the intent's key, which is 0 for kinds 11 and 12. Spec 11 says the key is the battle id. Every battlefield and barrow cell differed from the reference, which made 30 of 30 replay worlds differ.
  - Fixed in `sites_place.cpp`: the key is `origin_event` for kinds 11 and 12.
  - The grid placements of `-sites-unit` are the regression test: 6 grids failed before the fix.
- **D-2 (10).** `sites_rings` gave only the first message (L-S4).

## Defects fixed in the reference

- L-S5 and L-S6 above: the grave fallback and the pairing of tombs to figures.
- `p4_markers_reference.py`'s inputs for 0.46.0. The stamped report inputs are 0.45.0 history re-stamped and hold no `road` table, so the sites reference placed sites without roads. The default inputs are now real 0.46.0 worlds written by `worldgen-cli`, as the docstring asks: `~/.cache/the-unmapped/out/p6-04/integ/marker-inputs`, the `world-hashes.sh` worlds plus `sample-42-1024`.

## Goldens re-recorded (all from their references; gate: no line but the stated ones moves)

| File | Command | Lines that moved |
| --- | --- | --- |
| `p6-04-sites.txt` | `p6_04_sites_reference.py golden` | only the new grids `rest-holding` and `rest-shared` |
| `p3-01-data.txt` | `p3_data_reference.py golden` | the three content hashes (`sites.toml` in the data roots); `--version 0.45.0` reproduces the committed file |
| `p3-07-report.txt` | `p3_report_reference.py --version 0.46.0 golden` | the header, every report hash (the report prints `generator_version`), the fixtures' `meta` and four empty new tables; `--version 0.45.0` reproduces the committed file |
| `p4-01-timeline.txt` | `p4_timeline_reference.py golden --inputs <report-inputs>` | the fixtures' `meta` and four empty tables only |
| `p4-05-browser.txt` | `p4_browser_reference.py --version 0.46.0 golden --inputs <report-inputs>` | the header, and T3's `meta` and four empty tables |
| `p4-04-markers.txt` | `p4_markers_reference.py --version 0.46.0 golden` | the header, the `overlay` and `overlay-scale3` lines (the derived glyphs) and T2's stamp; `--version 0.45.0` reproduces the committed file |
| `p6-02-roads.txt` | `p6_02_roads_reference.py golden --inputs ~/.cache/the-unmapped/out/p6-02/tests-r4/golden-in` | the four constants (version, schema 23, streams 164, pages 60) |

Literals taken from a reference:

- `history_report_v3_test.cpp`: the summary and full hashes of `fixture h12-v3` plus its statements, from `p3_report_reference.py --version 0.46.0`. The same commands at 0.45.0 give the committed values.
- `history_alliances_data_test.cpp`: the `game/data` content hash, from `p3_data_reference.py`.

`p5-03-relations.txt` did not move: its report hashes are read from `p3-07-report.txt`. `<report-inputs>` is `~/.cache/the-unmapped/out/p6-04/integ/report-inputs`, written by `p3_report_reference.py --version 0.46.0 stamp-inputs` from P6-03's inputs.

## What still fails

Validation's goldens, as at P6-03 (not edited here):

| Entry | Cause |
| --- | --- |
| `worldgen-tests-other` | the empty-world hashes of `db_determinism_test.cpp` and the literals of `stages_pipeline_test.cpp` lines 498 and 511 |
| `worldgen-cli-tests-other` | `p0-worlds.txt` (`cli_golden`, `cli_p1_generate`) |

## Verification

- **Replay** (`p6_04_sites_reference.py check-world --cli`): 30 worlds, 0 differences on every one. These are shipped seeds 0 to 19 at 1024, 0 to 4 at 512, and `sites-small` 0 to 4 at 512. One note is L-S3's.
- **Identity:** `p6-04-identity.txt` is unchanged and holds (`-sites-golden`).
- **Determinism lint:** 0 findings in 247 C++ files.
- **`tools/ci/world-hashes.sh generate linux-gcc-release`:** all twenty cases were generated (3.5 minutes). `expect` and the hash goldens are validation's.
- **`ctest --preset linux-gcc-release`** (full run, then the three entries rerun after the last literal fixes): 144 of 146 pass. The two that fail, `worldgen-tests-other` and `worldgen-cli-tests-other`, fail only on validation's goldens: `p0-worlds.txt`, `db_determinism_test.cpp` and `stages_pipeline_test.cpp` 498 and 511. All eleven `sites` entries pass.

## r3 (2026-12-14)

Spec r3 (section 31) with the r3 implementation (9c5931e6) and the r3 tests (39f2f434, bd402c08), which met for the first
time on this branch (86c7cfa5). Generator 0.46.0, schema 23, world report v5, 164 streams: unchanged.

### Lead rulings applied

- **L-S13** (16.1): the battlefield glyph 28 is lighter. Its body is |dx| = |dy| ≤ 1 and (0, 2), a small crossed pair
  with a hilt, in `MARKER_BATTLE` with the one-pixel black outline and no plate; counts (halo, fill, ink) 0, 6, 13.
  Nothing else of 16 changes. Applied in the library (`battlefield_glyph` in `src/inspect/markers.cpp`), the reference
  (`glyph_body`, `GLYPH_ART`, `GLYPH_COUNTS` of `p6_04_sites_reference.py`; `p4_markers_reference.py` draws through
  it), the C++ port (`glyph_body` in `p6_04_checks.hpp`), the literal counts and rows of
  `derive_sites_p604_golden_test.cpp` and `p6_04_engineer_test.cpp`, and the spec's 16.1 table, drawing and counts
  (and item 17 of 31).
- **SD11** (21.1): restated from 40% to 25% of the world's dungeon rows, per-world median; an empty ruined town or
  abandoned lair is a fair dungeon and no content is forced into it. On the 20 replay worlds at 1024 the median is
  33.5% (19.0% to 45.9%).

### Integration

- **N-5 The r3 adapter.** `UNMAPPED_P604_R3` is defined in `p6_04_api.hpp`. The test writer's guessed names
  (`SiteIndex::tombs_at`, `burial_settlement`) are the library's. `p6_04_api_r3_impl.hpp` uses `idx()` of
  `p6_04_api_impl.hpp`, so its include moved after that one (it did not compile before).
- **N-6 Adapter gap.** `to_inputs` (`p6_04_api_impl.hpp`) did not fill r3's new `SitesInput` spans `artifacts`,
  `gods` and `relations` (R3-2 of the implementation), so the library saw no evil artifact and no ruler of a 117 on
  the grids: grids `burial` and `restless` lost their rule-a-through-117 and rule-b inhabitants. The adapter now builds
  them from the port's `artifact_god`, `god_camp` and `ruled` (a_type 6, b_type 3, kind `ruled`). A test-harness gap,
  not a defect of either side.

No implementation defect and no reference defect was found in r3, and no reading needed a ruling (no L-S14).

### Goldens re-recorded (from their references)

| File | Command | Lines that moved |
| --- | --- | --- |
| `p6-04-sites.txt` | `p6_04_sites_reference.py golden` | glyph 28's rows 0, 1, 3, 5, 6 and counts, and the six canvas hashes that draw a battlefield (`no-battlefields` unchanged); no world, grid or identity line |
| `p4-04-markers.txt` | `p4_markers_reference.py --version 0.46.0 golden --inputs ~/.cache/the-unmapped/out/p6-04/integ-r3/marker-inputs` | 24 `overlay` and `overlay-scale3` lines; the inputs are the eight `WORLD_CASES` generated by the r3 `worldgen-cli` as the docstring says |

`p6-04-identity.txt` is unchanged and holds.

### Verification

- **Replay** (`check-world --cli`): shipped seeds 0 to 19 at 1024, 0 to 4 at 512, `sites-small` 0 to 4 at 512 (the
  fixture root with `worldgen/tests/data/sites/derive/sites.toml`): 30 worlds, 0 differences on every one; seed 6's
  note is L-S3's.
- Crops of `render --composite map --markers`, seed 19 at 1024, 96 cells at 4x:
  `~/.cache/the-unmapped/out/p6-04/integ-r3/seed19-crop-battlefields-414-352.png` and
  `seed19-crop-burial-ground-460-597.png`.
- **Determinism lint:** 0 findings in 247 C++ files.
- **`ctest --preset linux-gcc-release -j 6`** (full default suite, one run, 1,215 s): 144 of 146 pass. `worldgen-tests-other`
  and `worldgen-cli-tests-other` fail only on validation's goldens (`db_determinism_test.cpp` 384,
  `stages_pipeline_test.cpp` 498 and 511, `cli_golden_test.cpp` and `cli_p1_generate_test.cpp` against
  `p0-worlds.txt`), as at r2.
- **Slow:** `worldgen-tests-slow-sites` passed (205 s), `worldgen-tests-slow-markers` passed (455 s).
