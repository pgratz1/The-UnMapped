# FA-03a tests: notes of the test writer

Spec: `docs/specs/fa-03a-guild-followups.md` r1 (lead ruling: R-g7 confirmed, role `settlement` on kind 134, no schema
bump). Written from the spec alone on branch `fa/03a-tests` (generator 0.37.0 in the tree), without the engineer's
branch. Everything that needs 0.38.0 waits behind `UNMAPPED_FA03A_API` in `worldgen/tests/history/fa_03a_api.hpp`; the
formula vectors run now.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/reference/fa_03_guilds_reference.py` | `use_038()` (spec 7.3's flag): rebinds the 0.37.0 constants (streams 151 and 152, `KINDS_038`, `TEMPLATES_038`, `SALIENCE_038`, `FIELDS_038`, `STATS_KEYS_038`, `GUILDS_038`, the fixture edits) and switches the rules on in the whole-world replay (`Guilds`): 1.1 occasions (`occ`, C_occ for fit 8, causes, `band`), 1.2 the record year (stream 151, `rec_year`, computed once), 1.3 the 134's towns, `pending_` and the returns pass after the house moves (stream 152, how 5), 1.4 `chance_ppm`, 1.5 the house town, 1.6 the " at " joiner. Rows: G10 and G11 amended and G13 (`reader_problems`), FA-03 15 with the record year, `violations_038` (6.3, 6.5, 6.6, 6.7, 6.8 in their row parts), the draw-level checks of 152 and the per-million drive, report v19's `[guilds]` header, driven-out text, realm `guilds:` line, 4.5 stats, `summary_pins` (4.2). Commands: `self-test` (162 checks, 0.37.0 and 0.38.0), `fixtures`, `golden` (FA-03's file), `golden-038`, `vectors-038 NAME`, `check-world DB [--version V] [--neutral [--with-house] [--with-join]]`, `root-038 SRC DST`, `selfcheck DB --tuning NAME --data ROOT`. `--version` defaults to 0.38.0 (check-world: the world's own `generator_version`). |
| `worldgen/tests/reference/fa_03_serve.py` | `use_038()` and `fa_03_serve.py --038 MODULE ARGS` (the older references served at 0.38.0). |
| `worldgen/tests/reference/fa_03a_h28_fixture.py` | Writes H28 (`h28-v19.toml`, `.expected.txt`) and H27 at v19 (`h27-v19.toml`, `.expected.txt`) from H26 with H27's machinery and the 0.38.0 catalogue. H28: occasions of classes 1, 5, 6, 7 and none, bands 0, 3, 4, 6, 8, a driving-out of two towns, two returns and a driving-out without one, two houses moved to separate towns (1.5 steering the second), a grouped end sweep of three realms, more pins than twelve, the 4.5 stats. |
| `worldgen/tests/golden/fa-03a-guilds.txt` | 15 formula vectors (count and SHA-256), the streams line, the v19 templates' hashes and the salience (from `golden-038`). |
| `worldgen/tests/data/guilds/*.toml` | The fixture tunings at 0.38.0 (3.1): `drive_permille` gone, the five new fields; written over game/data's calibrated 0.37.0 values with 3.1's interim changes (`shipped_over_037`). |
| `worldgen/tests/history/fa_03a_api.hpp` | Adapter: constants, templates, the new fields, the 0.38.0 guild data, contents and generated worlds (tags `fa03a-*`), the seam of 1.8, the switch. |
| `worldgen/tests/history/fa_03a_checks.hpp` | `fa03a_f` (the port of the vectors) and `fa03a_check::violations` (6 on rows, the reference's texts). |
| `worldgen/tests/history/fa_03_checks.hpp` (amended) | FA-03's port takes 0.38.0 branches when the world's catalogue has the value `occasion` on 132 (`rows_038`): G10 how 5, G11 towns, G13, the record year in invariant 3 and in the draw checks, the drive per million, the 152 draw, `chapters_by_how` with six fields and the 4.5 stats, `summary_pins`, `occ_kinds`, `band_of`, `g13_ok`, `Limits::rec_year` and the new fields. 0.37.0 worlds are checked as before. |
| `history_guilds_fa03a_test.cpp` | Golden vectors and the golden file's streams/templates/salience (run now); data (item 1); the v19 template structure in history.report (item 8); G10, G11, G13 on corrupt guilds-forced copies in both readers (item 9); H28's v19 lines and pins, H27/H28 at v19 through the readers (item 10); 1.8. |
| `history_guilds_fa03a_property_test.cpp` | Part a: guilds-small 0-9 and guilds-forced 0 at 512 (all checks, golden stats of fa-03-guilds.txt), the neutral case of item 2 (span 0, margin 0: Y_rec = Y_late; occasions and returns off), the resume. |
| `history_guilds_fa03a_property_b_test.cpp` | Part b: shipped 0-9 at 512, threads, I0; slow suite `guilds-fa03a-slow`: shipped 0-19 at 1024, civs4 0-4. |

CTest entries: `worldgen-tests-guilds-fa03a`, `-guilds-fa03a-property-a`, `-guilds-fa03a-property-b`,
`-slow-guilds-fa03a`. 7.1 names one property file in two entries "by seed range"; shards are by file, so it is two
files (R-T11).

## Readings

- **R-T1 G13 "no cause of any class kind".** Read as "no cause of a class kind naming its civilization in the class's
  role" (the parallel of the o != 0 half). Literally, any class-kind cause would refuse a founding whose deed event
  is a class kind naming another realm (H27's claimant f250: its deed is a `succession_disputed` of c2, the guild is
  founded in c3). Even this reading conflicts with 1.1's fallback clause when a founder's start event is a class kind
  naming c outside the window or of an unlisted class (G13 would refuse it); never seen in the worlds below.
- **R-T2 1.6 item 2's word "of".** A run between spaces with its non-letters dropped: "of-the" is "ofthe", "of'the" is
  "ofthe", "OF" is "of" (vector `joiner`).
- **R-T3 Duplicate occasions.** 3.2 says "distinct" but gives only the `guild_occasion` message. The reference says
  `guild <key> occasion <word> is repeated`; the C++ test requires only a refusal naming the key and the word.
- **R-T4 Drop of a pending entry "c is reached by g".** Evaluated in the returns pass (after the house moves of the
  step), so a house move that opens a chapter in c drops the entry; the stat `guild_returns_by_other` is from rows as
  4.5 defines it (the first later opening of g in a town of c).
- **R-T5 Invariants 1 and 2 on rows.** Invariant 1's "gap to the next step" and 2's "C not empty" are not in the rows;
  both are the replay's. RB2 is printed by the property tests, not judged.
- **R-T6 Invariant 6 on rows.** Reported only when the destination holds another guild's open house, the move did
  not open a chapter, and another chapter town of the guild (standing at the end) held none; the replay decides.
- **R-T7 Invariant 5 "not reached at the step's start".** On rows: no chapter of g in force at the return in a
  settlement owned by c the year before.
- **R-T8 `guild_returns_by_other`** from rows: a 134 (g, c) whose first later chapter opening of g in a town owned by c
  is a 135 or a 133 that is not a how 5 citing it. A reach by conquest opens no row and is not counted.
- **R-T9 1.5 with the fallback sets.** U' is applied to U, then to each fallback set in turn ("the most populous of
  U' when not empty, else of the set as before"); "not empty" read after the standing-visible filter.
- **R-T10 fa-03-guilds.txt at 0.38.0.** FA-03's vectors, streams, kinds and definition lines stay 0.37.0's (they are
  FA-03's formulas, checked by `fa_03_checks.hpp`'s `fa03_f`, unchanged); its fixture lines and world cases follow
  the version run. The new vectors are in `fa-03a-guilds.txt`.
- **R-T11** Two property files instead of one in two entries (shards select files).
- **R-T12 H28 cannot hold every band.** Six guilds give six bands; bands 1, 2, 5, 7 need a general (absent after
  9800 in H26, as FA-03's F-T14) or a record founding of the company or war band besides the others. Every band is in
  the vectors and the template's choice count; H28 has no renegade guild (both sides present), so the header's
  `; renegade guilds` part is checked as absent there and by the reference's code path only.
- **R-T13 Spec defect, 3.3's 132 template.** `{renegade?|, a renegade among its own people}` has two words, and P3-04
  8.4 renders two words as "w0 for 1, w1 otherwise": the clause would print for every non-renegade guild. The
  reference, the adapter and the fixtures keep 0.37.0's order `{renegade?, a renegade among its own people|}`. The
  engineer should do the same; H28's sentences fail on the spec's text. For the lead / spec writer.
- **R-T14 The record year's draw** uses `pnr.draw(key, Y_open(s), s, 0, 0)` for every kind at the first use (in the
  first step that reaches a founding test); a pure function, so the moment does not matter.
- **R-T15 The neutral settings** of the reduction check: `drive_ppm` = 1000 × `drive_permille` (same threshold:
  `chance_ppm(u, 1000p) == chance_pm(u, p)`, a self-test), the four new fields 0, factors unchanged; 1.5 and 1.6 item 2
  have no neutral value and are switched off by `--neutral` (on with `--with-house`, `--with-join`).

## Verification done here (no 0.38.0 C++ exists)

- **Reduction:** eleven 0.37.0 worlds generated with this tree's `worldgen-cli` (guilds-small seeds 0-4,
  guilds-forced 0, shipped 0-3 at 512, shipped 0 at 1024) replayed at 0.38.0 with the neutral settings: **0
  differences** in every history table after removing what 0.38.0 always adds (132 `occasion`/`band`, 134
  `settlement`, 134's salience 65). With 1.5 and 1.6 switched on, differences appear only where they should: the house
  choice (4 of 8 worlds) and a fallback name ("The Den of the Hollow Moon at Muuld Camp", 2 worlds).
- **Self-consistency at 0.38.0:** the same eleven geographies replayed with a 0.38.0 verification root (`root-038`:
  3.1 and 3.2 over game/data) and the 0.38.0 fixtures pass G1 to G13, FA-03 15, FA-03a 6 on rows and the draw-level
  checks (0 problems); they show occasions of classes 1, 3, 4, 5, 6, returns (up to 48 in a guilds-small world),
  motive 0, `guild_returns_by_other` up to 9.
- **Not verifiable without the C++:** that the engine draws stream 151 at Y_open with key (s, 0, 0) and 152 as 1.3
  says; the step order of 1; the occasion search's log (the reference reads every event already appended in the
  step); C++ names, templates and report text; every C++ test case behind the switch (only the vector cases run).

## For integration (in this order)

On this branch alone (0.37.0 engine) the fixture files are already 0.38.0's, so FA-03's fixture-based cases fail by
design (the 0.37.0 loader meets `drive_ppm`; `fa-03-guilds.txt`'s fixture lines are 0.37.0's until re-recorded).

1. game/data at 0.38.0 (3.1 to 3.3; mind R-T13). Re-run `fa_03_guilds_reference.py fixtures` (follows a
   recalibration) and `golden-038`; define `UNMAPPED_FA03A_API`; add "h27-v19" and "h28-v19" to
   `hrtest::fixture_names()`; bind `six_definitions_problem()` (1.8).
2. FA-03's tests at 0.38.0: `fa_03_api.hpp`'s gate `engine_is_037()` skips every FA-03 case (accept 0.38.0);
   `fields()` lists `drive_permille` (data test); `history_guilds_golden_test.cpp` lines 105 and 114 read
   `drive_permille` from the fixtures; the H27 report cases move to `h27-v19` (expected file written here; its
   "133 never in the summary" holds there). `fa_03_checks.hpp` already takes the 0.38.0 branches.
3. Not done here (spec 7.3, for integration): `p3_report_reference.py` v19 (the header, 4.2's pins in the summary
   floor, 4.3's grouping, the 4.5 stats: the guild parts can call `fa_03_guilds_reference`'s `guilds_block`,
   `realm_guilds_line`, `stats_of_tables`, `summary_pins`), `p4_browser_reference.py` (134's town segments, the grouped
   133, the `guilds:` line), `p3_data_reference.py` (0.38.0 fields and checks, `strip_038`). The H27 fixture script
   (`fa_03_h27_fixture.py`) no longer renders its sentences at HEAD (the renderer's writer is schema 18's and the
   script strips `subkind`); `fa_03a_h28_fixture.py` does not strip.
4. Check-world on the C++ worlds: `UNMAPPED_FA03_KEEP_WORLDS=<dir>` then `check-world <db> --tuning NAME --replay`
   (0 differences required on 7.3's sets), then re-record in this order: `fa-03-guilds.txt` (`golden --inputs DIR`),
   then the goldens FA-03 18.3 lists through `fa_03_serve.py --038`, then the world hashes after the cross-preset
   compare. `p3-04`, `p3-05`, `fa-01a-vassalage` should not move.
