# P6-01 carried follow-ups: test writer's notes

Spec `docs/specs/p6-01-carried-followups.md` r1 with lead rulings L-1 to L-3. Branch `p6/01-tests`, written against
0.42.0 code (main c1c33822) without reading `p6-01-impl`. Built and run on `linux-gcc-release` only.

## Files

- `worldgen/tests/golden/p6-01-identity.txt` (11.2): recorded once from worldgen-cli 0.42.0 (`linux-gcc-release`, main
  fcc864b2, `--data game/data` before any data edit): the `hash --detail` lines of `geo-seed-42-512`,
  `hist-span-2000-512` and `geo-seed-1-1024` without `file`, `table meta` and `table event_kind`, and
  `template <id> <sha256>` for kinds 1 to 141 from 0.42.0's `report.toml`.
- `worldgen/tests/reference/p6_01_followups_reference.py` and `worldgen/tests/golden/p6-01-followups.txt` (11.3):
  the template lines, `render_71_85` (972 hand-built events), `water_depth_text`, the bound and the world case
  `geo-seed-42-512` (29 sentences). Commands `golden`, `vectors`, `self-test` (0 failures), `check-world` (I3, I4) and
  `witnesses` (8.2; run through `fa_05_serve.py` from the repository root).
- `worldgen/tests/history/p6_01_api.hpp`: the guesses (namespaces of `catalogue_holds_value`, `catalogue_holds_role`,
  `catalogue_from_042`; the int32 `height_mm` and `water_depth_mm` in namespace `worldgen`); switch
  `UNMAPPED_P601_API` plus the generator check `0.43.0` (`P601_REQUIRE_INTEGRATED()`).
- `worldgen/tests/history/p6_01_followups_test.cpp` (entry `worldgen-tests-followups-p601`) and
  `p6_01_followups_property_test.cpp` (`-followups-p601-property`, slow suite `followups-p601-slow` in
  `-slow-followups-p601`). The partition checks pass.

## What runs now (0.42.0 code, edited `game/data`) and what waits

Runs and passes (15 cases, 0 failures): the templates of the shipped root and of `geo` and `geo-small` against 11.2
and 11.3; H30 and H31 keep their own templates; the bound's accepted values (1, 12) and 0 refused; a bad relation row
alone gives one first error in both readers; the `--until regions` and P0 empty results; `true_tan4` bounds; the
int32 bounds of `height_mm` and `water_depth_mm`; I1 on both 512 cases (history rows are 0.42.0's, templates come from
the data); I3 and I4 on both 512 cases; the world case of 11.3 (C++ renderer equals the reference on all 29 sentences);
the alliances-small witnesses.

Waits for the engineer (returns with a MESSAGE until `UNMAPPED_P601_API` and 0.43.0): the water text (10), 13 refused
(4), the seven reader cases of 5 alone and with a bad relation row, the catalogue gate (6), the deleted int64 overloads
(requires-expressions). The slow suite (I1 on `geo-seed-1-1024`, I3 and I4 on seeds 0 to 9 at 1024) was not run here.

Older tests that fail against 0.42.0 code by design (they expect 0.43.0): every `"0.42.0"` literal of 23 test files
became `"0.43.0"` (the adapters' `GENERATOR_SPEC` of fa_01a, fa_02, fa_03a, fa_04, fa_04a, fa_05, p5_04a, p5_06, p5_08,
p5_11, p5_11a, p5_11b; fa_01_api, fa_03_api, db_writer_reader_test, p0_04_reference.hpp, data_history_golden_test,
p1_07_mountain_height_test, and the CLI tests cli_p1_07_identity, cli_history_conflict, cli_history_settings,
cli_passes), so their 0.43.0-gated cases skip or fail until the bump; the water texts of
`inspect_layer_catalogue_test.cpp` and `p1_07_mountain_height_test.cpp` (10); `history_alliances_data_test.cpp:343`.
Other edits: `fa_04_api.hpp` bound 1 to 12, `history_orders_data_test.cpp` shipped 12, `history_close_fa05_test.cpp` and
`fa_05_api.hpp` the 71/85 clause (`order_clause_of`), `p5_04_alliances_data.hpp` `with_p506_templates`,
`p3_01_history_data.hpp` (the listing), `history_alliances_data_test.cpp` the content hash.

At risk under 5 (not checkable before the engineer's code; spec 5 asks the test writer to list them): tests that load
a hand-built scene through `HistoryView::load` and may now get the digest's refusal first:
`history_relations_partb_test.cpp:233`, `history_monsters_p503a_test.cpp:233`, `history_engine_r12_test.cpp:132`,
`history_engine_catalogue_test.cpp` (8.5 r1 corrupt cases: the message prefix `corrupt table '` still holds, the table
named may change), `history_report_corrupt_test.cpp:269`. None asserts a view-only message on a file whose defect the
digest checks earlier, as far as a grep shows.

## Readings

- **T-1** `render_71_85` covers 2 kinds x 3 order counts x 4 ally sets x 3 passes x (1 or 2 Butcher) x 3 x 3 deaths
  = 972 lines, names fixed in the reference; the Butcher cause is a `bearer_corrupted` event.
- **T-2** The render vector is the reference's only: at 0.43.0 `HistoryView::load` runs the digest reader first, which
  refuses a hand-built battle with no war or civilization behind it, so C++ checks its renderer on the real 71/85 of
  `geo-seed-42-512` against the 11.3 world case instead.
- **T-3** I1's `event_kind` check compares the template of each row (71 and 85 against 11.3, the rest against 11.2) and
  the ids 1 to 141; the other `event_kind` columns are not covered, since 11.2 drops the table's hash.
- **T-4** `HistoryView::load` at 0.42.0 returns **ok** on a `--until regions` world and on a P0 empty world (the digest
  gives `history_missing` on both), so 0.43.0 must give ok too (5: it goes on as at 0.42.0).
- **T-5** `true_tan4(2^34 - 1)` is `163.8400` at 0.42.0; `2^34` and `-1` raise `FatalError`.
- **T-6** 8.2 witnesses: alliances-small (the stress geographies, the only seeds of 0 to 49 a C++ test can build:
  0 to 7, 9, 12 to 14) shows `spoils_withheld` and `alliance_spurned` on seeds 3, 5 and 7, asserted in the property file.
  `pantheon-report` and `artifacts-h21` are built only by the references (C++ has no builder for those fixture
  contents), so their witnesses are asserted by `p6_01_followups_reference.py witnesses`: pantheon-report seed 3 holds a
  certain act, a stir and a cult ended suppressed (of seeds 0 to 49: certain act in 21, stir in 41, ended suppressed
  in 32); artifacts-h21 seed 1 holds a claim citing a corruption (also 2, 3, 14, 15; search stopped after 17 seeds).
- **T-7** 4.2: on 0.42.0 worlds, orders founded in orders-small seeds 0 to 9 are at most 9 and in orders-forced at most
  10 but for seed 4 (14), which no test or golden uses (golden forced 0, property forced 0 to 2). So no world of a test
  or golden moves; only the two fixtures' content hashes do.
- **T-8** I3 is vacuous on both 512 cases (no rebellion war); the slow suite's 1024 seeds and validation's count of 2
  are where it bites.

## 8.1, 8.2, 8.3, 8.4

- 8.1: `fa_04a_h30_fixture.py` builds on the 0.41.0 catalogue (`f4.unuse_042()` then `use_041()`) and writes the v22
  header; a run reproduces `h30-v21.toml` and `h30-v21.expected.txt` byte for byte. It still prints three PROBLEM lines
  and exits 1: invariant 5 checks battle strength 150 and 200 against the calibrated shipped bounds (108 + 95 + 67),
  which postdate the fixture; pre-existing. `fa_01a_h25_fixture.py`'s header now says the wariness citation stays (L-2).
- 8.2: see T-6.
- 8.3: validation's; the references learn 0.43.0 by `STAMP_043` and the version aliases only.
- 8.4: deferred, untouched.
- Also pre-existing: `fa_04_orders_reference.py fixtures --version 0.42.0` stops with `KeyError 'orders-late'` after
  writing the two fixtures it needs.

## Golden diff summary (11.1 gate: passes)

Re-recorded from the references, as FA-05's runs, on inputs rebuilt at 0.43.0 (`report-inputs`) and the older inputs:

| File | Lines changed | Kind |
| --- | --- | --- |
| `p3-01-data.txt` | 3 | content hashes of game/data, geo, geo-small |
| `p3-04-engine.txt` | 10 | `table event_kind` |
| `p3-05-peoples.txt` | 34 | `table event_kind` |
| `p3-06-conflict.txt` | 165 | 43 `table event_kind`, 122 sentences of 71/85: each new sentence equals the old one with its last `, with X at its side;` turned into `, and X fought on the winning side;` (checked by script, 0 other differences) |
| `p3-07-report.txt` | 125 | header version, `table meta` (version), whole-report hashes |
| `p4-01-timeline.txt` | 34 | `table meta` of the fixtures (version) |
| `p4-04-markers.txt` | 2 | header version, `table meta` |
| `p4-05-browser.txt` | 10 | header, `table meta`, `links` and `blocks-full` hashes over rendered text |
| `fa-04-orders.txt` | 2 | fixture content hashes of orders-small and orders-forced (4.2) |
| `fa-05-close.txt` | 3 | `template 71`, `template 85`, `vector battle_template` |

Rerun and unchanged: `p5-04-alliances.txt`, `p5-06-figures.txt`, `fa-04a-orders.txt`. Not rerun (no line of theirs
carries the version, a template, a 71/85 sentence or a hash over them): the other p5 and fa goldens, `core_vectors`,
`p3-02`, `p3-03`, `p1-07-identity`. `p0`, `p1` and `p3-worlds.txt` are validation's.

## Spec notes

- 11.2 lists `hist-span-2000-512` as `--seed 7 --map-size 512 --history-span 2000`; the C++ test generates it with the
  library's defaults for the other settings, which match the CLI's (I1 passes).
- 10's viewer check list (`viewer_check.cpp`) is the viewer engineer's; not touched.
