# FA-02 faiths: integration notes, part 1

Spec `docs/specs/fa-02-faiths.md` r2; the engineer's readings F-I1 to F-I14 (`fa-02-impl-notes.md`) and the test
writer's F-T1 to F-T16 (`fa-02-tests-notes.md`). Branch `fa/02-faiths`, generator 0.36.0, schema 17, report v17.
Part 1 makes the two sides agree; calibration, older goldens and the viewer are later steps.

## Result

- The adapter is on (`#define UNMAPPED_FA02_API 1` in `fa_02_api.hpp`); the impl file compiles against the library with
  one change (`following_word` lives in `worldgen/history/timeline.hpp`, namespace `worldgen::history`, the engineer's
  choice the spec allowed). `h26-v17` is in `hrtest::fixture_names()`; `fa_01_api_impl.hpp`'s stage sets
  `pantheon.set_vassals` (resume path, INTEGRATION item 6).
- `linux-gcc-release`: `worldgen-tests-faiths`, `-faiths-golden`, `-faiths-property-a`, `-faiths-property-b` and
  `-slow-faiths` pass (results below).
- `fa_02_faiths_reference.py check-world --replay` (history replayed and compared table for table, plus F1 to F10 and
  the invariants of 15) on C++ worlds: faiths-small seeds 0 to 9 at 512, faiths-forced seed 0, zero seed 0 (with
  `--i0`: 0 problems, no draw of streams 140 to 142), shipped seeds 0 to 9 at 512, shipped seeds 0 and 42 at 1024:
  **0 problems in every world**.
- `fa-02-faiths.txt` re-recorded by the reference (`golden --geo out/fa01a-int1/geo`), the `shipped-42-1024` case
  filled; `golden - --inputs DIR` on the C++ worlds (the eleven 512 cases and `worldgen-cli generate --seed 42
  --map-size 1024`) gives the same file byte for byte.
- **One C++ library change** (D8, the reader's F5 in `worldgen/src/history/faith_checks.cpp`): the engine wrote worlds
  its own reader refused. No world byte changes. Every other disagreement was on the test side or a reading where the
  implementation was kept.

## Disagreements

| # | Spec | What each side did | What I did | Ruling |
| --- | --- | --- | --- | --- |
| D1 | 5.2, P5-08 6.9 item 3 | C++ (F-I1): after a 130 the "latest cult event" of both the new and the former faith in c is the 130, so a later suppression of the former faith cites the 130. Reference (F-T4): a 130 is not among a suppression's causes; it cited the older 107. Replays of 9 of 10 faiths-small worlds, faiths-forced 0 and shipped 4 differed at the first such suppression (`event_cause`) | spec silent; implementation kept, reference aligned (`FaithPantheon.change` sets `last_kc` for both followings) | L-F1 |
| D2 | 13.1 item 4 | C++ (F-I3): the phrase stands in place of the kind word, `si82 <name>: refuge of the faithful of <name> (fa17), driven from <name> (s9) in rg... at x y, since ...`, entities as the `[sites]` block names them. Reference and H26 expected file: the phrase at the line's end, `... of The Sworn of Elvoll, driven from s9 Gnaz-Kax Pit` | spec's "tail" is ambiguous; implementation kept; `site_tail` now gives the C++ form, H26's `sitetail` lines are "contains" (test `has_part`), expected file re-written by `fa_02_h26_fixture.py` | L-F2 |
| D3 | 15 item 11 (P5-08 13 items 2 and 6 as amended) | `p5_08_checks.hpp` (the C++ port of P5-08's invariants, run by the FA-02 property tests through `p511b_prop`) still had 0.35.0's rules: an act citing a 130 or 131 "is no deed of god", a spread over a vassal link "without alliance or trade", more than one spread of a cult in a step | test aligned to the spec: a 130 is a deed of its new god (sign +) and of every other god it lowered (sign -); a 131 is a deed of its god (sign -) on its civilization; vassal rows are links; `spread_step_max` read from the tuning (default 1) | none (spec clear) |
| D4 | 12.2 F3, F4 (test) | the reader test substituted the first `cult_spread` as a cause; it was newer than the event, so the generic "cause not below event" was the first error | test fixed: the latest `cult_spread` below the event (else event 1) | none |
| D5 | 12.2 F9, P5-08 9 as amended (test) | the test set a new refuge's `refuge` value to 0; P5-08 9's amended site check (a kind 7 opened by a 131 needs `refuge` 1) runs before `faith_tables_problem` and was the first error, with its own text | test now corrupts the refuge's `founder_civ` (only F9 sees it); the C++ and the reference port agree on F9's text | none (the reader order is the spec's: F checks run after the earlier stages' checks) |
| D6 | 12.2 F10 (test) | the test ended an open refuge with `ending_event = 1`; the generic "ending_event is not an event of year" was first | test ends it with its own origin event and year | none |
| D7 | P3-04 site ids (fixture) | H26 numbered the refuge 84 and the later temple 83 (no site 82); both readers refuse non-consecutive ids (`row 83: id 83 is not 82`) | `fa_02_h26_fixture.py`: the refuge is si82 (made first, at 8100), the temple si83; toml and expected file re-written (0 problems). The reference's own checks did not see the gap | none |

| D8 | 12.2 F5, 7.1 | C++ reader: a closed `hidden_in` row of an ended faction must have `until` <= `ended_year`. C++ engine: `close_relation` dates every closing at the bookkeeping year of the step that closes it (P3-04), while `faction.ended_year` is the ending event's year; a realm ended after the pantheon's run (read by the next step's log, P5-08 6.10) ends its followings a step later, so the row's `until` is one step after `ended_year`. The engine wrote worlds its own reader refused: `artifacts-small` seed 1 at 512 (`worldgen-tests-artifacts-property-a`, `-artifacts-reader`) and shipped `civs4` seed 3 at 1024 (`-slow-faiths`): `hidden_in of an ended faction fa18`. Reference: F-T14's reading (a row closed by the faction's ending event may carry a later `until`) | **C++ fixed** (reader): F5 fails a closed row only when `until` > `ended_year` and its `until_event` is not the faction's `ending_event`, as the reference. Both readers share the function, so they still give the same first error | L-F4 (spec text) |
| D9 | 15 item 1 | both checkers (`fa_02_checks.hpp` and the reference's `violations`) read invariant 1 by year; a hidden row closed by 7.1 rule 2 in a quiet or long step is dated at the step's bookkeeping, a year or more after the cession or capture that closed it, so the town's new owner "holds it openly" in the years between. Shipped seed 12 at 1024 (s10 ceded 5990, row `until` 5991), `meddling` seed 2 (a capture in 4500, `until` 4501; a cession in 5349, `until` 5350). The replay equals the C++ world: both sides' rules give these rows | checks aligned (both): a closed row counts as ended from its closing event's year (in force by event ids, as F-T13) | L-F3 |

F-T11 (ruled: a temple opened by a 130 is valid): the C++ site check accepts any event that names the temple as `site`
(`event_catalogue.cpp`, kind 6), so a 130 passes; the reference accepts 105, 107 and 130. Agree.

F-T14 to F-T16 (ruled: accepted as built if the engineer does it on purpose):
- F-T14 (`until` a step after `ended_year`): on purpose. A realm ended after the pantheon's run is read by the next
  step's log (P5-08 6.10, unchanged), and `close_relation` dates the row at the bookkeeping of the step that closes it;
  0.35.0's `cult_in` and `faith_of` rows already behave so. Not a bug.
- F-T15 (a hidden row overlapping an open `cult_in` for the rest of a step): on purpose; it follows 2.1's run order
  (hidden endings at step 4, spreads at step 7). Invariant 1's text should name the exception.
- F-T16 (towns "of e's civilization" read at the event): the C++ takes the realm's standing settlements at the
  suppression, so a town sacked later in that year qualifies. On purpose (6's T is "c's standing settlements" at e).

## Open rulings (candidates)

- **L-F1** (D1): the 130 counts as the latest cult event of the former faith in the realm, so a later suppression of
  it cites the forsaking. Recommendation: accept (reads as a chain "forsook, then put down"; no rows change elsewhere)
  and write it into 5.2 and P5-08 6.9 item 3's list.
- **L-F2** (D2): the `[sites]` kind phrase of 13.1 item 4 stands where the kind word stood and names entities as
  `<name> (<tag>)`, as the rest of the block. Recommendation: accept; replace "tail" in 13.1 item 4 by "kind phrase".
- **L-F3** (F-T15, D9): invariant 1 is read with a closed hidden row ended at its closing event's year (the row's
  `until` is the bookkeeping year of its step, P3-04), and allows a row to stay in force until the next step when the
  following spreads into the town's owner later in the same step (2.1's order). Recommendation: write both into 15
  item 1 and 7.1, and correct 7.1's sentence "the row's `until` is its closing event's year" to "the year of the
  step's bookkeeping" (P3-04 10).
- **L-F4** (F-T14, D8): F5 accepts a row of an ended faction closed by the faction's `ending_event` with an `until`
  after `ended_year` (the ending read by the next step's log). Recommendation: accept the reader fix and write it into
  F5's text.

## Not testable / not covered

- 17.2 item 11 (`GodState::def`): `GodState` is private and the engineer added no test seam; `godstate_problems`
  still reports "not testable". The replay covers it (it equals the engine table for table).
- The integration aid `UNMAPPED_FA02_KEEP_WORLDS=<dir>` (in `fa_02_api.hpp`) copies every FA-02 generated world to
  `<dir>/<tag>-<seed>-<size>.db` for the reference's replay; test code only.

## Older entries (point 3: not re-recorded here; part 2)

`ctest --preset linux-gcc-release` (all non-slow entries, after the FA-02 work, before D8): 42 of 97 entries fail;
after D8, `-artifacts-property-a` passes and `-artifacts-reader` fails only on its schema 14 message. Every failure
is of an expected kind; no older entry shows a reader refusal or a fatal engine error. Kinds:

- **S** schema 16 to 17 and generator 0.35.0 to 0.36.0 in expected text or values.
- **N** stream count 139 to 142.
- **K** catalogue 128 to 131 kinds (P3-04's `cat.kinds.size() == 128`, and the cases that throw after it; the CLI's
  "kind 129 is not an event kind" corruption case, 129 now being a kind).
- **G** world content moved: golden table hashes, stats, sentences, notes, counts, region names, `p0-worlds.txt`
  hashes, the `meta` content hash.
- **R** report v16 to v17: the header, `[cults]` to `[faiths]`, the order of blocks, P5-08's `[cults]` lines.
- **D** in-memory copies of shipped data in the test helpers (`p3_01_history_data.hpp` and others) lack FA-02's data:
  `report.toml` has no rows for kinds 129 to 131 (`check 'report_events' failed ... 'cult_hidden' has no entry`, which
  also adds to the error counts of the `l.errors.size() == 1` cases), the pantheon field list now ends at
  `uncover_min_years`, the artifact occasions are 17.
- **C** sample coverage moved with the content: `alliances-small` seeds 3 to 14 no longer show `alliance_spurned` and
  `spoils_withheld` ("every kind of 63 to 78 happens").

| Entry | Kinds |
| --- | --- |
| `worldgen-tests-resources`, `-biomes`, `-regions`, `-chronology-property` | S |
| `worldgen-tests-climate` | N |
| `worldgen-tests-engine`, `-engine-r12` | K |
| `worldgen-tests-engine-worlds`, `-peoples`, `-conflict`, `-conflict-worlds`, `-monsters`, `-timeline`, `-markers`, `-browser`, `-relations-golden`, `-depths-golden`, `-artifacts-golden`, `-renaming` | G (`-renaming` also D) |
| `worldgen-tests-balance` | G, D |
| `worldgen-tests-history-report` | G, R |
| `worldgen-tests-engineer-b` | R |
| `worldgen-tests-figures`, `-pantheon` | G, R |
| `worldgen-tests-depths` | S, R |
| `worldgen-tests-artifacts` | R, D |
| `worldgen-tests-artifacts-reader` | S (after D8) |
| `worldgen-tests-relations`, `-engineer-a`, `-other` | D (`-other` also S, R) |
| `worldgen-tests-alliances` | G, D |
| `worldgen-tests-alliances-property` | C |
| `worldgen-cli-tests-passes-climate`, `-biomes`, `-regions`, `-resources-generate`, `-chronology` | S |
| `worldgen-cli-tests-engine` | S, K |
| `worldgen-cli-tests-conflict`, `-history-settings`, `-other` | G |

Not run: the slow entries other than `-slow-faiths`, debug presets, `linux-clang-asan`, Windows (part 2 and CI).

## Runs

All on `linux-gcc-release` (build tree `~/.cache/the-unmapped/build/fa-02/linux-gcc-release`); worlds under
`~/.cache/the-unmapped/out/fa02-int1/` (`worlds/`, kept by `UNMAPPED_FA02_KEEP_WORLDS`; `inputs/`; `replay/run.sh`).

| Run | Result |
| --- | --- |
| `ctest` on `-faiths`, `-faiths-golden`, `-faiths-property-a`, `-faiths-property-b`, `-slow-faiths`, `-artifacts-property-a`, `-partition` (final) | 7 of 7 pass (`-slow-faiths` 788 s) |
| `fa_02_faiths_reference.py units` | 66 checks, 0 failures |
| `check-world --replay`: faiths-small 0 to 9, faiths-forced 0, zero 0 (`--i0`), shipped 0 to 9 at 512; shipped 0, 12, 42 and `civs4` 3 at 1024 (`worldgen-cli generate`) | 0 problems each (after D1, D8, D9) |
| `check-world` (no replay) on `meddling` seed 2 at 1024 | 0 problems; its replay is not comparable (the reference's `check-world` replays at `--divine-activity normal`) |
| `golden` (reference, `--geo out/fa01a-int1/geo`) and `golden - --inputs` (C++ worlds) | the same file byte for byte, `shipped-42-1024` included |
| `fa_02_h26_fixture.py` | 0 problems; H26 rewritten (D2, D7) |
| `tools/lint/determinism_lint.py` | clean |

## Part 2: older tests and goldens at 0.36.0 (2026-12-03)

Generator 0.36.0, schema 17, report v17, 142 streams, 131 kinds, calibrated data of 4317daf. Nothing was copied from
C++ output into a golden; the only values taken from C++ are the no-data world hashes of `db_determinism_test.cpp`
(five empty worlds) and `stages_pipeline_test.cpp` (empty seed 0, test pattern), recorded from `linux-gcc-release` and
confirmed by `linux-clang-debug`. `p0`/`p1`/`p3-worlds.txt` are not recorded (validation's step).

### What each reference learned

- `p3_data_reference.py`: data version 0.36.0 (the thirteen optional fields of 10.2 appended to `history.pantheon`,
  an absent one filled with its code default as the C++ loader does; `content_hash_036`; command default 0.36.0).
  Content hashes `45dc378e...` (game/data, geo) and `3f18d1d4...` (geo-small) equal the `meta.content_hash` of C++
  worlds generated on those roots.
- New `fa_02_serve.py MODULE ARGS...`: as `fa_01a_serve.py` one version on. Every `use_version` of
  `p3_conflict_reference` and `p3_engine_reference` (and `fa_01_vassalage_reference.use()`, which set the 0.34.0
  catalogue after it) serves the 0.33.0 chain with the flags `fa01`, `vassalage`, `fa.V035` and FA-02's pieces
  (catalogue 131, `FaithPantheon`, the figures' deed); a 0.36.0 root is read through `fa_02_faiths_reference.
  stripped_root` and the run data get back the 10.2 values, report rows 121 to 131 with the cause words, and occasion
  row 15 when the root holds it (`pcr.data`, `pe.Data`, `fa.data_of_root` patched).
- `p3_report_reference.py`: `V17` (`use_version("0.36.0")`, the default): header v17, `[faiths]` in place of
  `[cults]` (`p5_08_pantheon_reference.faiths_block_v17`, lists read as 0.35.0's `in` list), `faith:` with `, then`,
  `[sites]` kind phrases (L-F2), 129 excluded as a candidate and brought by its 108, own roles of 130 and 131, groups
  of 106 (by the realm reached) and 129 (by the town), the 15 stats and the redefined `rulers_corrupted_by_faith`,
  schema 17, build-inputs on the 0.36.0 data, H26 among the fixtures.
- `p4_browser_reference.py` (0.36.0 default: 129 to 131 in `gods`, the `then` faith line), `p4_markers_reference.py`
  (0.36.0, no marker change), `p4_timeline_reference.py` and the C++ `timeline_support.hpp` (13.2: D(Y) gains
  `hidden <k> <u> <since>` lines; neither side had them), `p3_chronology_reference.py` (strips a 0.36.0 root at older
  versions; its golden did not move).
- `p5_08_pantheon_reference.py` invariants 2 and 6 aligned with FA-02 15 item 11 as part 1 did for the C++ port (D3):
  130 and 131 as deeds, vassal links, `spread_step_max`.

### Re-recorded and what did not move

Moved: `p3-01`, `p3-04`, `p3-05` (event_kind lines and the three `events_*` report lines), `p3-06`, `p3-07`, `p4-01`,
`p4-04`, `p4-05`, every p5 golden, `fa-01-vassalage.txt`, `fa-02-faiths.txt` (shipped case after calibration). Did
not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `fa-01a-vassalage.txt`, `p1-0*`. The 13 report
inputs replayed by the reference equal the C++ worlds table for table, and the C++ report equals the reference's at
both levels on all 13. The viewer's library goldens `p4-01`, `p4-04`, `p4-05` moved (world content): the headless
check is for the viewer side. Expected files: H22 to H25 headers set to v17 and H20's `[cults]` lines replaced by the
reference's `[faiths]` lines; every expected line of H20, H22, H23, H24-v16, H25 is in the reference's v17 report.

### Findings

| # | Where | Found | Resolution |
| --- | --- | --- | --- |
| P2-1 | `fa_02_h26_fixture.py` | the alliances of H26 had basis 1 (common enemy) and no `foe`; the reference's alliance line fails on it | fixture: basis 3 (friendship); H26 rewritten, its expected file unchanged |
| P2-2 | `p5_12_renaming_support.hpp` (C++ invariants 2, 5) | rule 8 `deep` (P5-07) missing, and the weight guessed from the cause kind; seed 7 of rename-small renames after a lost hold | rule 8 added; the weight read from the `rule` value (FA-01 9.1), as the reference reads it |
| P2-3 | `p5_04a_checks.hpp` invariant 19 | a wild tower raised in another realm's region ended (4) by the sack that left the region to no one (figures-small 3) | the reference does the same (`tower_endings`, integration reading of P5-04a); check widened to that reading |
| P2-4 | `timeline_colours_p403a_test.cpp` | its two-step path had no overlords since FA-01 16.4; a vassal border now shows at the tested years | overlords passed |
| P2-5 | `p4_05_engineer_test.cpp` | the bare figure form of 119 (P5-11b 5.4) not accepted; seed 42 at 512 now has a casting out | `figure_plain_name` accepted |
| P2-6 | coverage moved with the content (category C) | `alliances-small`: no `spoils_withheld`, `alliance_spurned` on any stress seed (0 to 14 tried); `pantheon-report` seed 19: no `certain act`, `stir`, `ended suppressed`; `artifacts-h21` seed 17: no `claim cited` | left out of those fixtures' promises; each still happens in other golden cases (civs4 report worlds; pantheon-activity, -cults, -flare, -followups; artifacts-small, artifacts-deep) |
| P2-7 | `p3_07_engineer_test.cpp`, `history_relations_partb_test.cpp` | c1 of seed 42 at 512 has ended (no home line at summary) and no ruler at E - 1 (no `under`) | summary check skipped for a short block; the `under` part read apart |
| P2-8 | `cli.cpp` help | `format '# worldgen history v16'` | v17 (CLI text only) |

No C++ library change.

### Results

| Check | Result |
| --- | --- |
| `ctest --preset linux-gcc-release` | 96 of 97: `worldgen-cli-tests-other` fails only on `p0-worlds.txt`/`p1-worlds.txt` (cli_golden, cli_p1_generate), owed to validation |
| `ctest --preset linux-gcc-release-slow` | 26 of 26 |
| `ctest --preset linux-clang-debug` | 96 of 97, the same entry for the same reason; no-data hashes equal gcc's |
| partition entries | pass |
| `world-hashes.sh compare linux-gcc-release linux-clang-debug` | all 16 cases identical (detail, world report, both history reports, territory) |
| lint | 206 C++ files, 14 CMake files, 0 findings |

Five slowest entries on `linux-clang-debug` (four jobs, with a `world-hashes.sh generate` running beside it):
`-vassalage-property-b` 915 s, `-artifacts-p511a-property-c` 803 s, `-artifacts-property-b` 727 s,
`-vassalage-fa01a-property-b` 696 s, `-vassalage-carried-b` 678 s; all far inside the 3600 s timeout.

Scripts and logs: `~/.cache/the-unmapped/out/fa02-int2/` (`gold1.sh`, `gold1b.sh`, `inputs.sh`, `gold3.sh`, `gold3b.sh`,
`cmp.sh`, `report-src`, `report-inputs`, `logs/`); `fa02-int` links to it (the report reference's `DEFAULT_INPUTS_036`).
