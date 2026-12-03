# FA-01a tests: notes for integration

Spec `docs/specs/fa-01a-vassalage-followups.md` r1, section 7 (with 5, 6 and 8). Written by the test writer from the spec, on branch `fa/01a-tests` at 0.34.0, without the engineer's branch.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/history/fa_01a_api.hpp` | Constants (0.35.0, v16, ranges, the three fields of 3.1 with bounds and shipped values, the changed values, `SUMMARY_VASSAL_PINNED`), the fixture tunings with 3.1's values (filled in when a fixture file lacks them), contents, generated worlds (tags `fa01a-*`), the guard `FA01A_REQUIRE_INTEGRATED()` and the integration function `render_bond`. |
| `worldgen/tests/history/fa_01a_checks.hpp` | `fa01a_f`: 1.1 to 1.4 and 4.1's walk, ported, and the vectors of `golden/fa-01a-vassalage.txt`. `fa01a_check`: V9 (amended) and V14, invariants 6.1 to 6.6 on rows, `pinned` (4.1), `stats` (4.5), L-V12's rebellion outcome, the summary's chronicle ids. |
| `history_vassalage_fa01a_test.cpp` (entry `-vassalage-fa01a`, 14 cases) | 7.2 items 1 (data), 2 (templates by `render_bond`), 3 (notes on H25), 4 (report v16 on H25 and H24 at v16: header, expected lines, stats order, P in the summary and in `vassal_summary_pinned`, the skipping walk, ` (lost)`, names), 5 (V9 and V14 on corrupt copies of H25, both readers; the code ranges of 3.2). |
| `history_vassalage_fa01a_property_test.cpp` (entries `-vassalage-fa01a-property`, 6 cases, and `-slow-vassalage`, 1) | The vectors (run now), item 6 (vassalage-small and shipped, seeds 0 to 9 at 512: readers, FA-01 18, FA-01a 6.1 to 6.6, P5-11b 15, P in the summary; I0; threads), item 7 (resume), slow: shipped seeds 0 to 19 at 1024. |
| `worldgen/tests/reference/fa_01_vassalage_reference.py` | `use_035()` (flag `V035`; `--version 0.35.0`, and check-world, replay and golden take a world's own `generator_version`): rules 1.1 to 1.7 in the replay, A2 and A5 (A1 was already the reference's reading); V9 and V14; 6.1 to 6.6 on rows; 6.5 on the replay's log; the v16 pieces; `fixtures --version 0.35.0`; `golden-fa01a`; `units` 148 checks (51 new). 7.4: invariants 7 and 8 fixed at every version. The module now registers itself under its own name when run as a script (the chain imports it; without this the flag was invisible to the replay). |
| `fa_01a_h25_fixture.py` | Writes `h24-v16.toml` with `.expected.txt` and `h25-v16.toml` with `.expected.txt`. |
| `p3_report_reference.py` | `use_version("0.35.0")`: v16 (header, notes of 4.2, pinned floor, units, own roles, `vassals:` names, the three stats), fixtures `h24-v16` and `h25-v16` in place of `h24-v15`, `build-inputs` at 0.35.0. Default stays 0.34.0. |
| `p4_browser_reference.py` | `--version 0.35.0`: the notes (through `prr.note`) and `vassals:` as tagged segments. |
| `p3_data_reference.py` | 0.35.0 (three fields; a root without them is read with 3.1's values, `FALLBACK_035_USED`), `content_hash_035`, `load_root_current`; command default 0.35.0. |
| `p3_conflict_reference.py` | `--version 0.34.0` and `0.35.0` served through `fa_01_vassalage_reference`; `data()` cached per version. |
| `p3_chronology_reference.py`, `p5_04`, `p5_08`, `p5_11` | 7.4: a 0.35.0 root is not stripped; `spoils_grant_permille` from the shipped data; game/data read at the current version (p5_11's 0.31.0 templates from git `1e2ed14`; field-order checks read the 0.31.0 prefix). `units` passes in all four. |
| `fa_01_checks.hpp` (FA-01's) | 7.4's fixes of invariants 7 and 8, as in the reference (the C++ checks had the same false failures). |
| `golden/fa-01a-vassalage.txt` | Five vectors (abandoned, rebel_035, refusal_035, release_reason, pin_walk), from the reference. |

Before integration only the vectors case runs; every other case returns at the guard. `linux-gcc-release` builds; partition passes; see "Runs".

## Readings (T-1 to T-14; also `fa_01_vassalage_reference.py readings`)

- **T-1** (1.2 R2b, 6.1) "A 128 of the pair at or before it in the same step" is read on rows as a 128 with a smaller id in the 125's year; "an open joined record" as the war row opened by such a 128, in force at the 125, its war's principal row also in force.
- **T-2** (6.2) "w open at the 125's year": w's principal war row in force at the 125 (by ids).
- **T-3** (4.1 units) A peace or war_won brings the 121 citing it inside the war's frame (with the costs), and the kind 40 citing that 121; a 121 brings its kind 40.
- **T-4** (4.1 S(b)) The closing event is the row's until_event when it is a 126 or 127 of the pair; for a row closed by a side's ending, the pair's 126 citing it (T-R6), so a 126 `how` 2 enters S(b).
- **T-5** (4.2) The threat note's year is the claim's own year (not 25.8's root); its region named at the 121; names in the mid-sentence form.
- **T-6** (4.2) "In force after the ending's year": a row of the pair with since <= that year and open or until > it; the war by its principal row (T-R29).
- **T-7** (6.3) The reason replayed from rows: the last 123 of the pair after the 121 and before the 126 when within `release_reason_years`, else the largest `war_declared` with O a principal whose principal row is in force at the 126.
- **T-8** (6.5) Motive 1's war: the largest of the wars O fights at the 125 by the war rows in force (principal rows, and the war cited by the 68, 123 or 128 that opened O's joined row).
- **T-9** (7.4) Invariant 7 counts counted refusals since the last reset on rows (the 121, the last defiant town's refusal, the end of a lost rebellion); a cession is correct at a multiple of `defiance_max`. The spec's "since the last cession (or the 121)" misses FA-01 5.3's reset at a lost rebellion and the reset at `defiance_max` without a candidate town, which rows do not show.
- **T-10** (3.1) `vassalage-forced` is built from `vassalage-small` and carries its three values (1000, 200, 300); the spec names only small and zero.
- **T-11** (4.5) The two motive stats print every code of the 0.35.0 ranges; `vassal_summary_pinned` counts events.
- **T-12** (7.3) "Default version 0.35.0" of `p3_data_reference` is read as the command default; the module default stays 0.27.0, since every reference that imports it picks its version.
- **T-13** (7.2 item 4) "H24's expected text is re-recorded at v16": H24's events do not pass the 0.35.0 readers (its release cites only its bond, V9; its rebellion of motive 3 cites no hatred, V14; a cold refusal 90 years into a bond is motive 5, 6.5), so H24 at v16 is a new fixture `h24-v16` with those three events fixed; `h24-v15` stays for FA-01 at 0.34.0.
- **T-14** (7.2 item 4) "H25, built from H24" is read as H24's base (H23 and its builder) with an era of its own among c2, c3, c5, c9 from 6000; H24's era leaves only two realms standing.

Spec gaps reported, not guessed: 4.1 does not say whether the frame of a war follows the kind 40 of its 121 (T-3 takes it); 1.3 does not say whether a release with both reasons cites one or both (one, by the table's order; V9 says exactly one); `{@causes:...||, }` has an empty first word, which P3-04 20.2's grammar may or may not allow (the reference's renderer accepts it).

## Not covered, and why

- V14's second condition for motive 6 (a 128 between the war and the 125) on a C++ reader: the fixture's ids are fixed, so no 128 can be inserted between; covered by the reference's units on hand-made rows.
- 6.5 "motives replay exactly" in C++: rows show only the parts listed above (T-8, the bond's age, motive 7's refusal, motive 3's hatred); the full replay is the reference's `check-world --replay`.
- 1.7's resume: the library resumes only from chronology (FA-01 integration notes), so the case checks that resume; a resume across a bond is the replay's (no seam).
- 6.1 for a defence written in the same T2 after the rebellion: rows cannot order them by step beyond ids (T-1).
- 8.1's targets: validation's.

## Integration to-do

1. Define `UNMAPPED_FA01A_API` in `fa_01a_api.hpp` and implement `render_bond` (the contract is in the header; `fa01api::render`'s SQL path is the model). Change FA-01's guard so that FA-01's cases run at 0.35.0 too (`engine_is_034()` is false at 0.35.0 and they would all skip): e.g. "0.34.0 or later", and FA-01's version constants (`GENERATOR_SPEC`, `REPORT_HEADER_SPEC`) to their 0.35.0 values where the cases compare them; FA-01's report test reads `h24-v15` (its readers refuse it at 0.35.0): point it at `h24-v16` and `REPORT_HEADER` v16.
2. Write the 0.35.0 fixture files: `python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py --version 0.35.0 fixtures` (58 fields; until then the adapters fill 3.1's values in).
3. `hrtest::fixture_names()` (`history_report_fixture.hpp`): `h24-v15` replaced by `h24-v16` and `h25-v16`; `vassal_tables_problem` already in the reader list.
4. Run on the C++ worlds: `fa_01_vassalage_reference.py check-world DB... --replay [--tuning vassalage-small]` on `vassalage-small` seeds 0 to 9, `zero` 0 (`--i0`) and shipped worlds at 512 (the file's version selects 0.35.0).
5. Re-record by the references, never from C++ output (the C++ worlds only as geography or inputs):
   - `fa-01-vassalage.txt`: `fa_01_vassalage_reference.py --version 0.35.0 golden --geo DIR` (DIR with `geo-<s>-512.db`, s 0 to 9, and `geo-42-1024.db`); its vectors are FA-01's and unchanged.
   - `p3-01-data.txt`: `p3_data_reference.py golden` (0.35.0 by default now).
   - `p3-06-conflict.txt`: `p3_conflict_reference.py --version 0.35.0 golden --inputs DIR`.
   - `p3-07-report.txt`: `p3_report_reference.py --version 0.35.0 build-inputs SRC DST` then `--version 0.35.0 golden --inputs DST` (also `p3-04`, `p3-05` through their references as at FA-01); then make 0.35.0 the default of `p3_report_reference.py` and `p4_browser_reference.py` as FA-01 part 3 did.
   - `p4-01`, `p4-04`, `p4-05` (`p4_browser_reference.py --version 0.35.0 golden --inputs DIR`), the `p5-*` goldens, as at FA-01 part 2 and 3.
   - World hashes `p0`, `p1`, `p3-worlds.txt` by `world-hashes.sh`. Unchanged by rule: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`; `fa-01a-vassalage.txt` (formulas) needs no re-recording.
6. The in-memory `VASSALAGE_TOML` of `p3_01_history_data.hpp` must equal the new `game/data` file (data_history_kinds_test); the `geo` and `geo-small` copies (L-V13) are checked by the FA-01a data case.
7. `p3_report_reference.py check` already failed at 0.34.0 on H15's milestone fact (`check_fixture_facts_v6`), before this branch; not touched.

## Runs (this branch, `linux-gcc-release`, 0.34.0)

- `linux-gcc-release` builds `worldgen-tests` with the new files (GCC's `-Wdangling-reference` needed `report_lines` by value).
- `ctest -R 'worldgen-tests-(partition|vassalage)'`: 11 of 11 pass. `-vassalage-fa01a` and `-vassalage-fa01a-property` run their cases (all but the vectors return at the guard); the vectors case passes 4,086 assertions (the C++ port equals the reference). FA-01's eight vassalage entries pass with 7.4's fixed checks.
- References: `fa_01_vassalage_reference.py units` 148 checks, 0 failures; `p5_04`, `p5_08`, `p5_11` `units` pass; the 0.35.0 replay (`replay --version 0.35.0 --tuning vassalage-small`) on four 0.34.0 geographies at 512 reports no problem; `check-world --replay` at 0.34.0 still passes on 0.34.0 worlds; `fa_01a_h25_fixture.py` reports 0 problems on H24 at v16 and H25.
- Not run: debug presets, `linux-clang-asan`, the slow suites (nothing to run before integration).
