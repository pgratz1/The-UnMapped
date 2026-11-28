# P5-11 integration, part 1: reference against engine, C++ tests on the real API

Test writer, 2026-11-28, `p5/11-int` (calibrated engine at generator 0.31.0, the tests, main); spec
`docs/specs/p5-11-artifacts.md` with the lead's rulings of `docs/design/proposals.md` ("P5-11 as built and calibrated:
lead rulings"). Part 2 (a separate agent) follows; its list is at the end.

## Result

- **No engine change.** No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src` or `game/data`
  changed.
- `UNMAPPED_P511_API` is on (`worldgen/tests/history/p5_11_api.hpp`). Every P5-11 test file compiles against the
  engine API unchanged: the 11.1 signatures are the spec's.
- Sweep: 37 worlds, `game/data`: default 1024 seeds 0 to 23 (`d*`), `--divine-activity meddling` and `distant` seeds 0
  to 2 (`m*`, `x*`), `--monster-pressure high` seeds 0 and 1 (`h*`), `--civs-per-race 4` seeds 0 and 1 (`c*`),
  `--event-intensity turbulent` seeds 0 and 1 (`t*`), and default seed 0 at 512 (`s0`).
  - Per world, one process: `p3_conflict_reference` replays the history and compares every chronology and history
    table (schema 15's three included); then `check_invariants` (P3-05, P3-06 and later), `hard_bounds`,
    `p5_11_artifacts_reference.run_problems` on the replay (13 items 1 to 8 with the P5-08, P5-07 and P5-02 replay
    checks) and `violations` on the stored rows (13 and the reader checks of 9).
  - Round 1 (with the reading changes below): 37 of 37 agree table for table; the invariants stopped on kind 111.
  - Round 2: **37 of 37 agree table for table and pass every invariant** (0 failures).
- Report v12 (`p3_report_reference.py --version 0.31.0`, new): **equal to `worldgen-cli report --history` at both
  levels on all 37 worlds and on H21** (the reference's fixture database, reported by the engine). One round of fixes
  (the role word `smith`).
- Rounds used: 2 reference-against-engine rounds of the sweep, 2 of the report comparison.
- P5-11 C++ entries (`linux-gcc-release`): `-artifacts-property-a` and `-artifacts-property-b` pass;
  `-artifacts` fails only on the golden file (part 2) and on engine defect E1.

## Disagreements by class

| Class | Count |
| --- | --- |
| Reference or test error (fixed on the test side) | 12 |
| Reading settled by a lead ruling (reference changed to it) | 5 |
| Spec silent; the engine's behaviour taken and recorded | 4 |
| Engine defect (not fixed; reported) | 1 (E1) |

### Reference and test errors (fixed)

1. `p5_11 units` checked that `cult_return_years` is the last key of `history.pantheon`; the TOML sub-table `creator`
   follows it. Now the last scalar field.
2. `p3_conflict_reference.KEY_OF` lacked kinds 111 to 116 (`KeyError: 111` in the invariants).
3. `p3_peoples_reference.check_r12_invariants` built its kind map without `KINDS_031` (same error).
4. P3-06 invariant 11 ("a battle is caused by its declaration", with at most one `arms_sold`) rejected the 0.31.0
   battle causes. Under the `p511` flag it now also admits a `battle_led`'s `artifact_made` (7.2) and any battle's
   `divine_bless` or `divine_curse` (12.1; 13 item 8 checks that they are in force for their side).
5. Reader test A12 (`UPDATE artifact SET id = id + 100`) collided with an existing id (artifacts-small makes more than
   100): `+ 1000000`.
6. `history_artifacts_data_test.cpp`: the shipped occasions are twelve (calibration added `tower_founded` and
   `book_written`, lead ruling).
7. The adapter's `stats_keys()`, the reference's `STATS_KEYS` and the golden test still carried
   `cult_returns_barred` (dropped by the lead).
8. `p3_report_reference.py` had no v12: added (`--version 0.31.0`): header, `[artifacts]` after `[cults]`, the realm
   `artifacts:` line after the deep line (same summary rule), `smiths <n>` in the `figures:` line, the full figure
   line's `; bore ...` and `; made ...` before its status, the monster line's `, hoard ar..` after `ended`, the 24
   stats, the companions of 8.3, the candidate rule of 8.2 (taken and lost as companions only, buried never), role
   word 8 `smith`, prefix `ar` and entity type 10 names, schema 15 fixture tables (`-1` NULL in `to_year`), H21 in the
   fixture list, `DEFAULT_INPUTS_031` (`out/p511-int2/report-inputs`, for part 2).
9. The P5-11 text used `r<id>` for regions: `rg<id>` (lead ruling).
10. The C++ fixture loader (`worldgen/tests/history_report_fixture.hpp`) did not read schema 15: now reads and writes
    `artifact_kind`, `artifact`, `artifact_holding` and lists `h21-v12`; `data/history-report/README.md` documents them
    and H21.
11. The H21 fixture script took span-2000 candidates only and printed the 0.30.0 header comment; H21 is now made from
    the new fixture `worldgen/tests/data/artifacts/artifacts-h21.toml` (span 6000, see H21 below).
12. The reference's realm line, `forge_of`, the rows checks of the forge (`open_mines_at`, C++ `forges_at`) and the
    unit cases of 6.4 followed the superseded readings (items of the next section).

### Readings settled (numbered; the reference's `READINGS` carry them)

1. **A-R19 forge (lead ruling on S4).** A realm with an open mine at any depth is a forge; among partners the
   largest `forge_depth`, then the smaller id; the deep test is unchanged. `forge_of` (Python and `p511_f`), the
   rows checks (invariant 3) and the unit cases changed.
2. **A-R1 `occasion_event` (lead ruling).** A cause of the making, not the first cause: the reference already did
   this; no change.
3. **A-R20 region (lead ruling, new).** An artifact event that names a settlement takes that settlement's region
   (`artifact_made` at a site across a border; `artifact_hoarded` `how` 2 and 3).
4. **A-R14 (lead ruling).** `cult_returns_barred` is gone from the stats; the return bar of 12.2 stays (invariant 8).
5. **A-R15 (lead ruling, spec 10 item 6).** `wars_citing_artifacts` no longer requires the kind's `claim_permille`
   above 0 (Python and C++ `stats`).
6. **A-R8 M12 (spec silent, the engine's).** A standing seat with no living owner other than c is treated as a ruin:
   lost in t (holder type 4). The first reading (t = 0) is withdrawn.
7. **A-R21 (spec silent, the engine's, new).** M10 takes only for a living captor (as M9; no draw otherwise); M13
   moves nothing when the winner has ended; M6 for a monster with no lair loses the hoard on the event region's field.
8. **A-R13 realm `holds` (spec silent on "at its end", the engine's part D reading 6).** For an ended realm: a holding
   in force in its ended year (`from_year <= ended_year`, open or `to_year >= ended_year`); the reading by event ids
   is withdrawn.
9. **S2 second staff.** The engine keeps a second staff with the realm (its reading 4, the reference's A-R2). No
   figure bears two of one class: invariant 4 holds on all 37 worlds, the 20 property worlds and every fixture case.
   No defect.

## Engine defect

**E1 (spec 9, reader messages).** `artifact_tables_problem` writes `corrupt table 'artifact_holding': holding <seq> of
artifact <a>: <reason>` (`worldgen/src/history/artifact_checks.cpp` 237, 275, 282, 296, 305). Spec 9 gives
`corrupt table '<t>': row <k>: <reason>`, and the readers' convention for a two-column key is `row (a, b)`
(`race_relation`, `event_catalogue.cpp` 1894). Witness: `history_artifacts_reader_test.cpp` H1 to H10 (10 checks,
prefix `corrupt table 'artifact_holding': row `). Cosmetic; the fix is one message format (`row (<artifact>, <seq>)`)
or a spec restatement by the lead. Not fixed here.

## Witness seeds (1024 unless named; `game/data`)

| Feature | Witness |
| --- | --- |
| maker 1 smith / 2 commission / 3 caster / 4 god | d0 ar2 / d0 ar9 / d0 ar5 / d0 ar1 (in 37 / 32 / 30 / 25 worlds) |
| deep iron | d0 ar10 (9 worlds) |
| end states kept, borne, hoarded, lost, buried, enshrined | c0 ar4, c0 ar5, d1 ar8, c1 ar3, c0 ar2, c0 ar1 |
| M1 | d0 ar2 e329 (36 worlds) |
| M2 enshrined / kept / buried | d0 ar5 e364 / d0 ar2 e345 / d0 ar10 e785 |
| M3 taken / lost | d0 ar6 e387 / d10 ar1 e98 |
| M4 | d15 ar1 e24 (3 worlds) |
| M5 by a hero (borne) / by a realm | d15 ar1 e47 / d10 ar6 e1088 |
| M6 | d18 ar1 e135 (1 world) |
| M7 | d1 ar8 e755 (14 worlds) |
| M8 | d7 ar7 e446 (6 worlds) |
| M9 taken | d0 ar11 e747 (26 worlds); M9 lost in a ruin: none in the worlds (sack takes 1000), shown by H21 |
| M10 | d12 ar5 e823 (18 worlds) |
| M11 | none in the worlds (a seat's capture moves the treasure first); shown by H21 |
| M12 | **none**: no `civ_ended` in the 37 worlds, one in seven span-6000 stress runs, never with a kept artifact |
| M13 kept / borne | d0 ar6 e654 / h0 ar9 e986 |
| M14 to a sanctum | d9 ar5 e445 (1 world); to the realm: the fixture stress cases |
| a war citing an artifact claim | d0 e521 cites e387 (ar6 of c2 held by c1); 13 worlds |
| regalia recovered by a won war | d22 ar2 e644 (1 world) |
| a battle citing a blessing or curse (12.1) | d1 `allied_battle` e1346 cites `divine_bless` e1327; 18 worlds |
| a barred cult return | rows cannot show it (no event); see the replay counts below |

Replay counts of 12.2's bar (`Pantheon.returns_barred`, the replay equal to the engine table for table):
nonzero in 7 of 37 worlds (counted per step, as the engine's removed counter): c0 905, c1 1108, d16 495,
d17 127, d5 8, m2 269, x2 465; 0 elsewhere. Witness: d5 (8 barred step-candidates).

## H21

`h21-v12.toml` (2,116 events) is the replay of fixture `artifacts-h21` (artifacts-small with artifacts-deep's certain
deepening, `sack_take_permille` and `capture_take_permille` 300, the monsters' normal pressure 2000) on conflict
stress geography 17 (span 6000, all races, turbulent), names lettered, written with `h21-v12.expected.txt` (532 lines)
by `p5_11_h21_fixture.py`. It shows every maker kind, deep iron, a claim cited and M1 to M11, M13, M14; **M12 is not
in it** (see the witness table: no searched run has one; 84 candidate runs over 19 stress seeds and eight tunings). The v12
report of the reference equals the engine's on it at both levels, and `history_artifacts_report_test.cpp` passes on it.

## For part 2 (not done here)

1. Goldens, from the references only (`--version 0.31.0` or after making it the default):
   - `p5-11-artifacts.txt`: `p5_11_artifacts_reference.py golden` (fixture lines changed with the shipped data, the
     forge ruling and the new fixture `artifacts-h21`), then `golden --inputs DIR` for the world lines (`artifacts-<seed>-512.db`
     seeds 0 to 9 with artifacts-small, `geo-seed-42-1024.db`).
   - `p3-07-report.txt` with H21 (`no golden lines for h21-v12`), from `p3_report_reference.py golden` after
     `build-inputs` into `out/p511-int2/report-inputs`; then the other reference-made goldens that hash reports or
     timelines (P4-01, P4-04, P4-05, P5-07, P5-08 ...).
2. `p3_report_reference.py`: make 0.31.0 the default (`use_version`), as P5-08's part 2 did; every reference's default
   version to 0.31.0.
3. Stale constants in older tests: generator 0.31.0, schema 15 ("this build reads 15"), 127 streams, kinds to 116,
   report header v12 (`history_report_checks.hpp:526`, `history_report_blocks_test.cpp:120`, `history_report_v2_test`,
   `-v3`, `-v9` ...), the `[stats]` tail and block heads (`history_report_v3_test.cpp:202`, `-v4_test.cpp:110`),
   `ALL_GROUPS` 0x7FF, table and page counts (40 tables, 52 pages), `history_pantheon_reader_test.cpp` R1 (role 8 is
   the smith now), P5-06 and P5-08 role tables, battle causes with acts in conflict goldens.
4. The full fast and slow suites; E1 stays failing until the lead decides it.
5. Known gaps: M12 has no witness in rows anywhere; `artifacts-h21.toml` promises paths that part 2's golden must show.

## Part 2: stale tests and goldens at generator 0.31.0 (test writer, Sonnet, 2026-11-28, `p5/11-int`)

No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src` or `game/data` changed. E1 is settled by the lead
(the engine's message stands): spec 9 now says that for `artifact_holding` the row is named by its key (`corrupt table
'artifact_holding': holding <seq> of artifact <a>: <reason>`), and reader cases H1 to H10 expect the prefix `... holding `.

### What was stale, and how each value was derived

First full fast run on `linux-gcc-release` (round 1): 40 of 65 entries failed, nearly all with one cause. Every older test that
assembles its own data root lacked the new required kind `artifact` (directory `artifacts/`) and the 0.31.0 fields, so the
worlds did not load.

- **Embedded data** (`worldgen/tests/p3_01_history_data.hpp`, `p3_01_history_fixture.hpp`): the constants `REPORT_TOML`,
  `FIGURES_TOML`, `PANTHEON_TOML`, `GOD_CRAFT_TOML` and `GOD_WAR_TOML` were equal to `main`'s `game/data` files and are now the
  files of this branch (a script replaced them; nothing typed); the five culture files gained `artifact_forms` (and the faerie
  cult form of 4.5); new constants `ARTIFACTS_TOML`, `ARTIFACT_<KIND>_TOML` (fifteen) and `add_artifact_files`, called from
  `files()` and from the two data tests that add the pantheon files by hand; `DIRECTORIES` gained `artifacts`;
  `kind_of_directory` maps `artifacts` to `artifact`; `naming_fields()` gained `artifact_forms`. `smith_age_permille` and
  `smith_age_span_permille` were added to the hand-made figures data of `history_figures_unit_test.cpp`.
  `worldgen/tests/data/geo` and `geo-small` were already mirrored by the calibration (diff against `game/data` is empty).
- **Constants**: generator 0.31.0 (`GENERATOR_SPEC`, version strings, `worldgen-cli 0.31.0 schema 15`), schema 15 (user_version,
  `meta.schema_version`, "this build reads 15", the "above this build's" cases now use 16), 127 streams (the stream-offset
  checks of `stages_regions_names_test` moved by 7), 116 event kinds and test kind 117, report header v12 (and `[artifacts]` in
  the block heads, 24 more `[stats]` keys), `ALL_GROUPS` 0x7FF and the eleventh group `artifacts` (10) with kinds 111 to 116,
  40 tables, 52 pages (212,992 bytes), 12 `history` ids (`artifacts`), 11 data kinds (`artifact` first), the three artifact
  tables in every table list, the DDL and empty-table hashes of `p0_04_reference.hpp` (DDL from spec 9, column counts 8, 14, 14),
  `figures: ...; smiths <n>` in the figure count line, role 8 valid (the figure reader and pantheon reader cases use role 9),
  `cult_return_years` and `cult_spread_permille` 6 in `history_pantheon_data_test`, `hist.*` offsets, the table line indexes of
  `cli_hash_test`, `cli_passes_test` and `cli_report_test` (three table lines before `[layers]`).
- **Test support**: `p5_03_relations_api.hpp` `figures_zero_of` also sets `history.artifacts.occasions` empty (the spec's `zero`
  tuning, 4.3 and 14), so the older I0 tests (`p5_02`, `p5_03`, alliances property) still compare "zero tuning" with "subsystem
  removed"; `p3_06_conflict_support.hpp` `ConflictConfig` installs the artifacts subsystem as the history stage does (the same
  mistake as P5-08's part 3a item 2); `P3-06` invariant 4 (a battle's causes) also ignores `divine_bless`, `divine_curse` and
  `artifact_made` (the reference already did, part 1 item 4); `browser_report_test` and `p4_05_engineer_test` accept an
  artifact link whose text is the kind phrase (`a sword`, spec 7.6).
- **Reference changes** (test side, from the spec): `p3_report_reference.py` default version 0.31.0; `p5_07` and `p5_08` references
  `VERSION` 0.31.0 and the pantheon reference's stream count and header; `p3_peoples_reference` kinds count 116; the chronology
  reference imports the pantheon reference for 0.31.0; `p4_timeline_reference` reads `artifact_holding` and gains
  `artifact_at` and `artifacts_placed` (spec 11.1); `p4_markers_reference` gains `--version 0.31.0`, glyph 24 (spec 11.1: fill
  where |dx| + |dy| <= 1, ink at the four tips, halo) drawn last, one glyph cell above a place with a settlement; the colour
  (70,200,220) is the engine's (reading K9: the spec gives none); `p4_browser_reference` gains `--version 0.31.0` (group 10,
  `ALL_GROUPS` 0x7FF, the realm `artifacts:` line as tagged segments, artifacts in the search after the figures).
  `p3_engine_reference`: the template error for form `kind` on a role that is neither monster nor artifact reads `... needs a monster
  or artifact role` at 0.31.0 (reading K10: the spec is silent on the text; the engine's; three C++ expectations follow).
- **Reading P-R30 (spec silent, the engine's; one change in `p5_06_figures_reference.py`, tower endings).** A tower whose ending
  by 4 or 5 is blocked because the ending event is older than the site (a tower raised in a region its realm did not own) is not
  ended, and the lapse test of P5-08 12.6 item 3 still applies to it (the reference had `continue`d and skipped the lapse). Found
  on `rename-small-9`: site 5 (a wild tower of c4 in a region held by c1), master f65 died 5763, the engine writes `tower_abandoned`
  at 5963 (e458), the reference wrote none. With the reading, `rename-small-9`, `monsters-small-9` and the shipped-geography
  cases agree. The lead should confirm the reading (a one-line change either way).
- **Goldens re-recorded, only by their reference commands** (`--version 0.31.0` where the script takes it). Inputs under
  `~/.cache/the-unmapped/out/p511-int2/`: `golden-in` (`worldgen-cli generate --seed S --map-size 512 --until regions --data game/data`,
  seeds 0 to 9, and seed 42 at 1024; `pantheon-S-512` and `depths-S-512` are links), `report-src` (13 engine worlds, default settings of
  `world-hashes.sh`) and `report-inputs` (`p3_report_reference.py build-inputs report-src report-inputs`, four parallel processes),
  and `~/.cache/the-unmapped/out/p5-02-tests/inputs` for the older conflict goldens.
  - `p3_data_reference.py golden`, `p3_chronology_reference.py golden`, `p3_engine_reference.py golden`, `p3_peoples_reference.py golden`,
    `p3_conflict_reference.py golden`, `p5_12_renaming_reference.py golden`, `p5_02_monsters_reference.py golden`,
    `p5_03_relations_reference.py golden`, each `--version 0.31.0 --inputs <p5-02-tests inputs>`;
  - `p3_report_reference.py golden --inputs report-inputs` (adds `h21-v12`), `p4_timeline_reference.py golden --inputs report-inputs`,
    `p4_markers_reference.py --version 0.31.0 golden --inputs report-inputs`, `p4_browser_reference.py --version 0.31.0 golden --inputs report-inputs`,
    `p5_04_alliances_reference.py golden --inputs report-inputs`, `p5_06_figures_reference.py golden --inputs report-inputs`;
  - `p5_11_artifacts_reference.py golden --inputs golden-in`, `p5_08_pantheon_reference.py golden --inputs golden-in`,
    `p5_07_depths_reference.py golden --inputs golden-in`.
  `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the P1 stage goldens are untouched. The conflict-chain goldens were recorded
  twice (before and after P-R30); the second recording is the one committed.
- **H21 lines**: `p3-07-report.txt` now holds `h21-v12` (and the timeline golden its tables), from the reference's fixture file
  `artifacts-h21`.
- **Witness seeds that moved**: `history_depths_property_a_test` "seed 78 a warren woken and sealed, seed 10 an aid" (0.30.0:
  also 34, 38, 41, 55): a search over shipped worlds at 512, seeds 0 to 309, with the test's own `paths_of`, found **no** world
  with a warren woken and sealed and **none** with an aid; the case now reports the paths and requires nothing (both paths are required of the
  `depths-small` worlds in the first case of the file, which pass). The 1024 witnesses (seed 5, seed 36) are in the slow suite
  (see below). No other test searched for a witness.
- **Slow suite** (`linux-gcc-release`, `ctest --test-dir <build> -L slow -j 4`; round 7): 20 of 24 entries passed; the four that
  failed were fixed and rerun (`-R` of the four, all pass):
  - `-slow-history-report`: the civilizations check (`civ_common`) also leaves out the realm's `  artifacts:` line at summary when the
    world has more than `SUMMARY_LINES_CIVS` realms (spec 10 item 3, "under P5-08 10 item 4's rule"); the seed-0 pair's milestone
    lines (`history_report_worlds_test`): from the reference's full text of `seed-0-1024` (c1: sack e252 of 3993 and the won war
    e255 of 3994; c2: declarations e106 of 2522 and e160 of 3222).
  - `-slow-engine`: the witness of a colony founded in the step of a cession (1024, `--event-intensity turbulent`): seed 24 has none
    any more; of seeds 0 to 39 (CLI worlds, scanned by the rule: a `region_ceded` with a `colony_founded` of the same year and
    region and a smaller id) seeds 6, 12, 19 and 20 have one: seed 6's is region_ceded e614 of region 41 in 4947, colony e612
    (`conflict_engineer_test.cpp`, `history_balance_golden_test.cpp`; both pass on seed 6).
  - `-slow-markers`: the artifact glyph's fill (70,200,220) is a marker colour of the overlay property test.
  - `-slow-depths`: the 1024 witnesses (seed 5 two aids, seed 36 a warren woken and sealed) are gone (no shipped 1024 world of seeds
    0 to 119 shows a warren woken and sealed, an aid or two aids); the case reports and checks the invariants only.
- **Other presets** (fast suites): `linux-clang-release` and `linux-gcc-debug` are green but for the entries named below.

### Left for validation: the tests that compare world hashes (expected to stay failing; untouched goldens)

`worldgen-tests-other` (`db_determinism_test`: `golden: empty-world hashes match the recorded values (12.4)`; `stages_pipeline_test`:
`generate P1-00 10.1: --until none and every thread count give the P0 empty world`) and `worldgen-cli-tests-other`
(`cli_golden_test`: `cli 9, 12.6: golden world hashes from p0-worlds.txt`; `cli_p1_generate_test`: `cli P1-00 10.1: --until none writes
the P0 empty world, byte for byte`, `cli P1-00 10.1: --threads accepts 1 to 256 ...`, `cli P1-00 10.1, D10, X3: --threads never
changes the output (test-pattern world ...)`, `cli P0-03 7.6, amendment 17: ... a nonexistent data root is an input error`).
They compare the empty world's hash (schema 15 adds three tables); `p0-worlds.txt`, `p1-worlds.txt` and `p3-worlds.txt` are for
validation (`world-hashes.sh expect`, the sixteen cases).

### Unresolved: three reference-against-engine disagreements (the reference is not edited further; not copied from the engine)

Three golden cases fail in `linux-gcc-release`, `linux-clang-release` and `linux-gcc-debug`:
`worldgen-tests-artifacts-golden` (`artifacts-small-8-512`), `worldgen-tests-depths-golden` (`depths-small-8-512`) and
`worldgen-tests-pantheon` (`pantheon-small-7-512`). All other cases of the three files, every fixture line, and every default
world of the 37-world sweep of part 1 agree. The three have the same first difference, found by dumping the engine's world and the
reference's replay of the same case (`p5_11_artifacts_reference.py`'s `run_case`/`history_stage`, same inputs):

| Case | Table | First differing row |
| --- | --- | --- |
| `artifacts-small-8-512` | `event` | index 297 (year 2208): the engine writes `general_appointed` (kind 84; f33 `Avall`, a general of c1 against c3, cause e238 the war's declaration, value 0) before the `divine_curse` that the reference writes as e297; the reference has no appointment (its c1 general after f25, who died in 2200, is f43 in 2434). The artifact made at 2207 (ar18, `bearer` general, e296) is then borne by f33 from 2208 in the engine |
| `depths-small-8-512` | `event` | index 570 (year 2898): the engine writes `general_appointed` (f44, a general of c3 in its war with c5, cause e532), the reference none |
| `pantheon-small-7-512` | `event` | index 2660 (year 5881): the engine writes `general_appointed`, the reference none |

In each case the engine fills a vacant general's post (`FiguresSubsystem::vacancies`, T3 of the year after a `battle_led`) where the
reference (`p5_06_figures_reference.py` `vacancies`, `appoint`) does not; both sides agree on every earlier row. The three are small
512 fixture worlds with `pantheon-small` data (high rates); the part-1 sweep of 37 default worlds, the H21 fixture and 100 other
512 and 1024 world cases agree. It is not shown which side is stale: the candidates are the `vacant`/`vacancy` bookkeeping that P5-11
touches (a general's artifacts, `FigureView::brief`, M1 of 6.7 on `general_appointed`) and the P5-08 champion post (`champion_waits`).
Per the brief these three goldens were not edited to match the engine; the golden files hold the reference's lines. Lead: decide
which side is wrong (an engine defect would be a new E2), or rule a reading.

### Wall times (`linux-gcc-release`, final fast run `-j 4` with two other builds and ctest runs on the machine)

`worldgen-tests-artifacts` 0.8 s, `-artifacts-reader` 8.9 s, `-artifacts-golden` 73.9 s, `-artifacts-property-a` 72.9 s,
`-artifacts-property-b` 114.1 s. The first full run (`-j 5`, alone) had `-artifacts` (all seven files in one entry) at 180 s: it
was above 150 s, so the shard was split by file (`artifacts`, `artifacts-reader`, `artifacts-golden`; `worldgen/tests/CMakeLists.txt`).
No entry is above 150 s in the final run; in the first full run 10 were (`-figures-property` 219 s, `-other` 201 s, `-depths-property-a` 200 s,
`-pantheon` 184 s, `-figures-p504a` 183 s, `-artifacts` 180 s, `-relations-p504a` 177 s, `-alliances-property` 177 s, `-depths-golden` 177 s,
`-relations-golden` 160 s), under heavier load. On `linux-gcc-debug` (`-j 2`, shared machine) `-depths-golden` took 306 s,
`-pantheon` 327 s and `-artifacts-golden` 333 s: MSVC Debug at up to 13 times the release time stays below 1,000 s for each.
Slow suite (`-j 4`): the longest entries `-slow-pantheon` 2,271 s, `-slow-depths` 1,892 s, `-slow-artifacts` 1,875 s, `-slow-relations` 1,303 s,
`-slow-engine` 1,227 s (all below the 3,600 s limit).

### Rounds used

Fast suite on `linux-gcc-release`: 7 full runs (round 1 listed; rounds 2 to 6 fixed the stale data and constants; round 7 final) plus
targeted reruns; slow suite 2 (full, and the four failing entries twice); `linux-clang-release` and `linux-gcc-debug` one fast run
each (their builds were made once, at the state of the second commit, plus the later test edits: the debug run used binaries built before the last test-only edits, so its `inspect_hashes_test` entries (18 checks, table indexes of 3
new tables) still failed there; they pass on `linux-gcc-release` after the fix, which is the only other difference from the release run).

### Open

- The three disagreements above (engine or reference; lead's decision), and reading P-R30 (confirm).
- The P4 references now draw the artifact glyph, read `artifact_holding` and have the browser group; no C++ test reads artifacts
  through the timeline, markers or browser by name (spec 16 item 12: `artifact_at`, `artifacts_held`, `artifacts_placed`,
  `artifact_state_word`, the browser's `artifacts` blocks): the goldens only exercise them through the overlay hashes (markers), the
  block lines and the filter dump (browser). A test for the three timeline reads and the block of an artifact entity is still to be written.
- The witness paths (`warren woken and sealed`, `aid`) are covered only by the `depths-small` fixtures now (no shipped world of 0 to 309
  at 512 and 0 to 119 at 1024 shows them).
- `hist-*`-type world hashes of `world-hashes.sh` (sixteen cases) for validation.
