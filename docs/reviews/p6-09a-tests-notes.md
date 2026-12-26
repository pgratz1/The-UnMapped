# P6-09a named monsters: tests notes

Test writer's notes for `docs/specs/p6-09a-named-monsters.md` r1 with the lead rulings L-A1 to L-A11
(`docs/reviews/p6-09a-lead-rulings.md`). Scope: spec 20.2 steps 2 and 4 and the new tests of 20.3. Everything here was
written from the spec; no engine change was read. The engine is still 0.60.0 on this branch.

**Limits of this work.** The test writer had no build slot: no C++ was configured, built or run. The C++ files below
have never been compiled. The Python references were run on worlds that already existed (0.60.0 worlds under
`~/.cache/the-unmapped/out/p6-09d/`) and on synthetic geographies; no world was generated.

## 1. What is in the tree

| Part | Files |
| --- | --- |
| A inventory | `worldgen/tests/reference/p6_09a_golden_inventory.py` (section 2) |
| B references at 0.61.0 | `p5_02_monsters_reference.py` (`use_061()`), `p6_09a_serve.py` (the served chain, the data roots, replay), `p3_data_reference.py` (version `0.61.0`), `p3_report_reference.py` (version `0.61.0`, report v24), `p6_08a_creatures_reference.py` (`use_061()`, give way, CP11), `p3_peoples_reference.py` (one branch for a 149-kind catalogue) |
| C tests | `worldgen/tests/history/p6_09a_api.hpp`, `p6_09a_checks.hpp`, `p6_09a_property_common.hpp`, `history_monsters_p609a_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`, `_property_test.cpp`, `_control_test.cpp`, `tools/worldgen-cli/tests/cli_monsters_p609a_test.cpp`, the `SHARD` and `SLOW` lines in both `CMakeLists.txt` |
| C fixtures | data root `worldgen/tests/data/named-monsters/` (from `p6_09a_serve.py named-root`), H33 `worldgen/tests/data/history-report/h33-v24.toml` and `.expected.txt` (from `p6_09a_h33_fixture.py`) |
| D golden | `worldgen/tests/golden/p6-09a-history.txt` (from `p6_09a_named_monsters_reference.py golden`; `check` confirms the committed file is current) |

`p6_04_sites_reference.py` and `p4_markers_reference.py` needed no change: neither tests `site.ending` against a
range, so ending 10 is already accepted. `worldgen/tests/history_report_fixture.hpp` gained three names in its
sparse-value condition (`floor`, `curse`, `maimed`: a 0 writes no row, as `landing` and `gate`).

The existing `SHARD monsters` and `SLOW slow-monsters` lines named their files by the glob `*history_monsters_*`,
which would also take the new files named by spec 20.3. Both lines now list their six files by name; their content is
unchanged.

## 2. Inventory of the golden files (spec 20.2 step 2)

Output of `python3 -B worldgen/tests/reference/p6_09a_golden_inventory.py` (the last line but one is this stage's own
golden file; the 74 files that existed before hold 156,695 lines: F 97,750, S-H 41,997, S-D 15,750, V 1,198):

```
file                         lines       F   (S-G)   (syn)     S-H (tuned)     S-D (tuned)       V  note
core_vectors.txt              2201    2201       0       0       0       0       0       0       0  vectors of the deterministic core; no world
fa-01-vassalage.txt            427      10       0       0     416     384       0       0       1  
fa-01a-vassalage.txt             5       5       0       0       0       0       0       0       0  
fa-02-faiths.txt               311      10       0       0     299     276       0       0       2  
fa-03-guilds.txt               387      49      14       0     336     312       0       0       2  
fa-03a-guilds.txt               24      15       0       0       0       0       0       0       9  
fa-04-orders.txt               279      18       0       0     252     196       0       0       9  
fa-04a-orders.txt              289      16       0       0     261     203       0       0      12  
fa-05-close.txt                318      14       0       0     288     224       0       0      16  
p0-worlds.txt                    8       0       0       0       0       0       0       0       8  whole-file hashes of the empty and pattern worlds: only meta and the catalogue move
p1-01-elevation.txt            929     929     483       0       0       0       0       0       0  
p1-02-hydrology.txt            460     460     253       0       0       0       0       0       0  
p1-03-climate.txt              775     775     528       0       0       0       0       0       0  
p1-04-biomes.txt              1083    1083     320       0       0       0       0       0       0  
p1-05-resources.txt           1050    1050     270       0       0       0       0       0       0  
p1-06-regions.txt             1720    1720     480       0       0       0       0       0       0  
p1-07-identity.txt             120      68      68       0      44       0       0       0       8  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p1-worlds.txt                    4       0       0       0       4       0       0       0       0  whole-file hashes of shipped worlds (step 10, validation)
p3-01-data.txt                   3       0       0       0       0       0       0       0       3  content hashes of the three data roots (step 10, validation)
p3-02-names.txt               5999    5999       0       0       0       0       0       0       0  keyed draws and names on hand inputs; no world
p3-03-chronology.txt          3272    3272     150    3122       0       0       0       0       0  
p3-04-engine.txt              4490    1765      10    1740    2418     758       0       0     307  
p3-05-peoples.txt            16256   11015       8   10981    5139       0       0       0     102  
p3-06-conflict.txt           34606   14764      12   14721   19713       0       0       0     129  
p3-07-report.txt              9541    2448       0       0    6889       0       0       0     204  
p3-worlds.txt                   11       0       0       0      11       0       0       0       0  whole-file hashes of shipped worlds (step 10, validation)
p4-01-timeline.txt            3685    3166       0       0     379       0       0       0     140  
p4-04-markers.txt             1192     844       0       0     344       0       0       0       4  
p4-05-browser.txt              392     332       0       0      56       0       0       0       4  
p5-02-monsters.txt            1836     821       0     819    1015       0       0       0       0  
p5-03-relations.txt           1290     900       0     900     390       0       0       0       0  
p5-04-alliances.txt            494       0       0       0     494       0       0       0       0  
p5-06-figures.txt              494       0       0       0     494       0       0       0       0  
p5-07-depths.txt               257      48       0      48     209     190       0       0       0  
p5-08-pantheon.txt            1292     940      11     929     352     320       0       0       0  
p5-11-artifacts.txt           1942    1469      11    1458     473     430       0       0       0  
p5-11a-followups.txt           308     154       0     154     154     140       0       0       0  
p5-11b-dark-deed.txt           352     176       0     176     176     160       0       0       0  
p5-12-renaming.txt             220     145       0     144      75       0       0       0       0  
p6-01-followups.txt              7       3       0       0       2       0       0       0       2  
p6-01-identity.txt             318     243     102       0      66       0       0       0       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-02-roads.txt                454      85       0       0     324     252       0       0      45  
p6-03-identity.txt             177     102     102       0      66      22       0       0       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-03-routes.txt               958     763       0       0       0       0     192     144       3  
p6-04-identity.txt             186     102     102       0      66      22       9       3       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-04-sites.txt               1190    1012       0       0       0       0     175     125       3  
p6-04a-identity.txt            201     102     102       0      66      22      24       8       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-04a-prizes.txt             1591    1294       0       0       0       0     294     210       3  
p6-05-identity.txt             198     102     102       0      66      22      21       7       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-05-marks.txt                685     584       0       0       0       0      98      70       3  
p6-06-identity.txt             213     102     102       0      66      22      36      12       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-06-spellbooks.txt           369     233       0       0       0       0     133      95       3  
p6-06a-ferries.txt            1122    1119       0       0       0       0       0       0       3  
p6-06a-identity.txt            204     102     102       0      66      22      27       9       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-07-hooks.txt                945     440       0       0       0       0     501     395       4  
p6-07-identity.txt             219     102     102       0      66      22      42      14       9  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-07a-identity.txt            146      70      70       0      44       0      26       0       6  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-07a-rock.txt                954     951     175       0       0       0       0       0       3  
p6-07b-floor.txt              3188    1517       0       0       0       0    1668    1261       3  
p6-07b-identity.txt            215     108     108       0      66       0      29       0      12  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-08-identity.txt             152      76      76       0      44       0      26       0       6  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-08-plans.txt               4163    2570      10       0       0       0    1590    1048       3  
p6-08a-creatures.txt           838     485       0       0       0       0     350     250       3  
p6-08a-identity.txt            316     148     148       0      88      22      68      17      12  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-08b-identity.txt            152      76      76       0      44       0      26       0       6  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-08b-plans.txt              3159    1236      11       0       0       0    1920    1344       3  
p6-08c-identity.txt            152      76      76       0      44       0      26       0       6  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-08c-plans.txt             14629   11423      15       0       0       0    3203    2537       3  
p6-08d-identity.txt            166      82      82       0      44       0      34       0       6  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-08d-sky.txt                1100    1097     280       0       0       0       0       0       3  
p6-09-identity.txt             176      92      92       0      44       0      34       0       6  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
p6-09-structures.txt          7206    6005      18       0       0       0    1197     931       4  
p6-09a-history.txt             466     461       0       0       0       0       0       0       5  
p6-09d-holds.txt             12438    8471       0       0       0       0    3963    2819       4  
p6-09d-identity.txt            186      96      96       0      44       0      38       0       8  identity record of a past version: not re-recorded, its test narrowed to the I-1 lines (step 9)
total                       157161   98211    4767   35192   41997    4021   15750   11299    1203  (1594 comment or blank lines besides)
```

`(S-G)` and `(syn)` are counted inside F, `(tuned)` inside S-H or S-D (readings T-1 and T-2).

**What rests on a heuristic.** The script classifies lines by their shape; it does not run a reference. `--rules`
prints the rule of every file.

- By shape alone, no heuristic: `core_vectors.txt`, `p0-worlds.txt`, `p1-01` to `p1-06`, `p1-07-identity.txt`,
  `p1-worlds.txt`, `p3-01-data.txt`, `p3-02-names.txt`, `p3-worlds.txt`, `fa-01a-vassalage.txt`, `p6-01-identity.txt`,
  `p6-03-identity.txt`.
- Every other file has at least one heuristic rule. There are four: (1) a case is a fixture because of its name
  (`syn-`, `stress-`, `-small-`, hand grids): 20 files; (2) a case is shipped or tuned, history, because of its name:
  25 files; (3) the same, derived: 28 files; (4) a line without a case name is a catalogue, count or format line (V):
  26 files. A case whose name does not say which data root it reads is classified wrongly by these rules. The
  columns most at risk are `(syn)` (35,192 lines: F only if the C++ test reads a nine-kind root) and `(tuned)`
  (15,320 lines: a fixture tuning over game/data, which moves).
- The script cannot tell which data root a C++ test hands to a `syn` case. That needs a reading of each test and is
  owed at step 7.

## 3. Readings of the spec

- **T-1** A shipped-world line that holds only geography, chronology or a static data table is class F (sub-class
  S-G): I-1 says it must not move.
- **T-2** A synthetic case is F only when its test reads a nine-kind root; a fixture tuning over game/data moves.
- **T-3** The `maimed` clause on kind 51 has three texts (`{maimed?|a|a}`): a two-text choice gives its first text
  for the value 1 and would print nothing.
- **T-4** The content hash at 0.61.0 hashes the absent value of every absent optional field (L-A3); the older
  versions of `p3_data_reference.py` drop the new fields before hashing.
- **T-5** Messages of the `creatures_kin` data check are in data order, the count message first.
- **T-6** On a geography with no `biome` or `water` layer (the synthetic seam) every candidate set of a lair ground
  other than `any` is empty, so the lair is the wild cell. The fixture lines of the golden file rest on this.
- **T-7** The raised rates of the `named-monsters` root are the test writer's choice (the spec says "raised"):
  `wake_rate` 4000, 4000, 8000, 20000; `raid_permille` 600, 600, 500, 500; `rewake_ppm` 200000; `max_alive` 3 for
  griffin and hag; `habitat_min` 1 for hydra and lake serpent. The root has no `kin` (its creature set is
  `geo-small`'s).
- **T-8** Give way reads the region of the instance's own cell (spec 14, "an anchor instance whose cell's region").
- **T-9** In report v24 `; lairs <n>` follows the lair reference and `; maimed <n>` follows the hoard or the ending.
- **T-10** CP11 runs after CP10. The CP0 message for an unknown key in `creatures.kin` is the reference's wording.
- **T-11** I-3 cannot be compared against 0.60.0 in a test: the identity golden holds shipped worlds only. The
  control test holds I-3 by: both fixture roots load with every new field absent, and a `geo-small` world shows no
  kind 149, no new value, no ending 10 and zero kin. The older golden tests of those roots hold the rest.
- **T-12** Invariant 3 is scanned in its sound form: a lair off its candidate set is an error only when some
  candidate cell of its region was never the cell of a settlement or an earlier site.
- **T-13** The floor and the wasting use a quiet step's first year.
- **T-14** A god-sent or risen monster's lair keeps P5-02's cell; 6.3 applies to appearances and moves.

## 4. Ambiguities found

- **A-1** 4.1 check 4 (`monster_myth_wild`) names five fields and not `hero_only`. A `deep` or `risen` kind with
  `hero_only = true` is accepted by the reference. If that is not intended the spec needs the sixth name.
- **A-2** 16 I-2 says the five new stats "read 0". `monsters_new_kinds` is one count per new kind; with no new kind in
  the data the reference prints `0/0/0/0` (the four shipped keys). The tests accept `0` or `0/0/0/0`.
- **A-3** The spec gives no text for the range and enum messages of 4.1 and 4.3 or for N7. The C++ tests ask only
  that the refusal names the field; the golden's wording is the reference's.
- **A-4** N6 for a lair of ending 10 cannot be reached without N3 firing first. The reader case uses a code-3 lair
  (site 22). In the engine an older reader check may fire before N1 to N8 on some cases; the test then reports the
  message and compares the port only.

## 5. Assumptions about engine names

The spec's section 3 names files, `monster_tables_problem` and `creature_tables_problem`, and no new function. The
tests call only API that exists at 0.60.0. They assume:

1. Field names and types of 4.1, 4.3 and `kin` as written in the spec, readable through `Record::name_at` and
   `value_at`; absent fields are present in the record with their absent values (L-A3).
2. `derive/creatures.toml` writes `kin` on one line as an inline array (`kin = [{ creature = ..., monster = ... }]`);
   the kin data case edits that line.
3. `history/monsters.toml` has a line that starts `floor_after_permille`; the kinds-off root edits it.
4. Meta keys `creatures.kin`, `creatures.kin_removed`, `param.history_span`, `schema_version`, `generator_version`.
5. Messages: N1 to N6 and N8 as the port in `p6_09a_checks.hpp` writes them, in the form
   `corrupt table '<t>': row <key>: <text>`; CP11 as the spec gives it.
6. Report v24 fragments at the places of T-9; world report line `kin_removed = <n>` inside `[creatures]`;
   `monster_kinds = 13`.
7. The synthetic seam (`conflict_test::inputs_of(make_synthetic(seed), ...)`, `eng::history_stage`) runs the 0.61.0
   monsters rules with no `biome` or `water` layer (T-6). If the seam gains layers the fixture lines move.
8. Existing names used without a compile: `wd::Value::as_record`, `as_array`, `as_bool`, `as_string`;
   `db::Layer::grid`; `p607b_f::detail_lines`; `p608aapi::index_problem`; `chrono_test::world_params`,
   `params_with`, `world_dir`; `fa01api::draw`; `worldgen::history::weighted`; `wi::SiteIndex::load`,
   `wi::MarkerIndex::load`; `tltest::open_reader`, `tltest::load`; `hrtest::report_of`, `fixture_world`.

**Integration steps.** Define `UNMAPPED_P609A_API` in `p6_09a_api.hpp` and in `cli_monsters_p609a_test.cpp`; add
`"h33-v24"` to `hrtest::fixture_names()` (not done here: the 0.60.0 readers refuse the fixture); bring the identity
golden `p6-09a-identity.txt` and `p6_09a_identity.py` from the lead's branch (the control and CLI tests read it; it is
not on this branch); move the version constants of the older adapters. Until the switch is on, every case that needs
0.61.0 returns with a MESSAGE; the unit file, the two golden-against-adapter cases of the first file and the first
cases of the golden and control files run without it (the control one needs the identity golden).

## 6. Reader cases (H33 with one corruption each)

| Case | Edit | Check |
| --- | --- | --- |
| `n1-ending-11` | site 111 `ending` = 11 (integration: an ended lair; on the open lair 113 an older check fires first) | N1 |
| `n2-origin-year` | site 112 `origin_year` = 9998 | N2 |
| `n3-ending-event` | site 111 `ending_event` = 2090 | N3 |
| `n4-lair-of-another-monster` | site 112 `monster` = 36 | N4 |
| `n4-cause` | cause of event 2091: 2090 becomes 2089 | N4 |
| `n5-lair-site` | monster 37 `lair_site` = 111 | N5 |
| `n6-overlap` | site 22 `ended_year` = 4115 | N6 |
| `n7-curse-1001` | value 3 of event 2093 (integration: `n7-curse-0` is dropped, the engine's reading E-10) | N7 |
| `n7-maimed-2` | value 1 of event 2087 = 2 | N7 |
| `n7-floor-2` | value 1 of event 2085 = 2 | N7 |
| `n8-second-floor` | a row (2088, 1, 1) added to `event_value` | N8 |

CP11 by corruption is in the property file on the first shipped world of seeds 0 to 9 with a living monster of a kin
kind; an older creature check may refuse the edited row first, which the case reports.

## 7. Self-checks run, and what could not run

With `use_061()` not called:

- `p6_09a_serve.py replay` of `s18.db` (0.60.0 data through the new chain): 0 differences. The same replay at the
  base commit: 0 differences.
- `p6_08a_creatures_reference.py`: `vectors`, `grids`, `selfcheck` and `check-world s18.db --tuning shipped`
  byte-identical to the base commit's output.
- `p3_data_reference.py`: `golden -` reproduces `p3-01-data.txt`; `check` gives the same 1,525 checks and the same 14
  failures as the base commit (the failures are older than this stage).
- `p3_report_reference.py`: report hashes of H31 and H32 at 0.44.0 and H32 at 0.60.0 identical to the base commit's.
  They differ from the H31 hashes in `p3-07-report.txt` at the base commit too.
- `p6_09a_golden_inventory.py --self-test`: 0 failures.
- **Could not run:** `p5_02_monsters_reference.py units` fails at the base commit (`cult_forms` refused by the data
  reader when run directly, an assertion when served), so its self-test proves nothing either way.

At 0.61.0 (reference only):

- `p6_09a_serve.py self-test`: 0 failures.
- The 0.61.0 history on the geography of `s18.db` and `s42.db` with the shipped values of 4.2: 0 problems from N1 to
  N8, the invariants of 17 and the P5-02 invariants; with the raised root on `s18.db` and `s25.db`: 0 problems, 14 and
  10 moves, 411 wastings, 1 maimed hunt.
- Creatures with a hand-made kin on a 0.60.0 world: 12 removals, CP11 clean on the recomputed places and firing on
  the old ones.
- H33: 0 problems; `p6_09a_named_monsters_reference.py check`: the committed golden is current.

**Not checked at all:** any C++ (not compiled); the reference against an engine at 0.61.0; 0.61.0 on a real
geography made with 13 monster kinds in the content hash (no such world exists yet).

## 8. Golden lines owed (spec 20.2 step 6)

`p6-09a-history.txt` ends with twelve `pending` lines: shipped seeds 0 to 4 at 512, shipped seeds 0, 1, 7 and 42 at
1024, and the `named-monsters` root on seeds 0 to 2 at 512. Each needs a world file of that geography; with
`golden --inputs DIR` (files `DIR/<case>.db`) the reference writes `world <case> ...` and the same line set as the
fixtures. The report hashes of those worlds are also owed (`pending <case> reports`). The five `named-syn-N` cases on
synthetic geographies stand in until then; no maimed hunt and no floor appearance occurs in them (H33 and the unit
vectors hold those rules; the slow suite asks for a maimed hunt in four named-root worlds at 1024).

## 9. Spec coverage not reached

- The browser block of a lair of ending 10 and the artifact reads across a move (spec 20.3, timeline and index
  tests): the timeline, `SiteIndex` and `MarkerIndex` are covered, these two are not.
- Invariant 10 on worlds is the port's CP11 scan; the count `kin_removed` is checked only as present and not
  negative (the creatures reference's `check-world --061` recomputes it).
- Invariant 11 (the floors of the derivation stages) and targets NM1 to NM9 are validation's.
- Invariant 2 between events is scanned by lair spans in event order, skipping lairs on a settlement's cell.
- No test holds two wastings of two hags in one region on a world; the unit vectors do.

## 10. Steps 6 to 11 (2026-12-25, engine 0.61.0 at 62b9175f): state, NOT finished

Two full runs of the default suite on `linux-gcc-release` were made (the cap is three). The scope of steps 6 to 8
proved larger than one session: this section says what is done, what is red and what the lead must rule on. Logs,
the per-entry triage (`r1-triage.txt`, `r2-triage.txt`) and the scripts (`full.sh`, `summ.py`, `bump.py`) are in
`~/.cache/the-unmapped/out/p6-09a/goldens/`.

### 10.1 Done

- **L-A33.** Shipped values as calibrated in `p6_09a_serve.py` (kind tables, `SHIPPED_TUNING` 800),
  `p3_data_reference.py` and `p6_09a_api.hpp`. The stopped `check` was integration note D-19 (a relative `game/data`):
  `p6_09a_serve.py` and `p6_09a_named_monsters_reference.py` now change to the repository root themselves. The
  fixture root `named-monsters` keeps `floor_after_permille` 600 by its own edit, so no fixture line moved.
  `ctl.sh shipped` keeps its argument.
- **L-A36.** `p6_08_plans_reference.py`: a lane's closing piece and an arc's stored piece are tested for river on
  their own samples. `--056 check-world` on seed 111 at 1024: 0 failures. Reading taken: the lane rule applies to
  any closing piece, joined or ended at the keep of a warren (the impl notes say "closing piece").
- **L-A37.** Marks reference and C++ port: a relic mark is named with M15's conditions, the nth row of one event,
  kind and cell the nth artifact. Hand grid `relic-hoard` (rows worked by hand); 31 lines added to
  `p6-05-marks.txt`, no other line moved.
- **L-A38.** Invariant 2 of `p6_09a_checks.hpp` skips a pair of lairs when either monster is of a kind with
  `wake = "deep"`.
- **New entry `worldgen-tests-named-monsters-refusals`** (`derive_refusals_p609a_test.cpp`): relic-hoard, shipped
  seed 104 (both marks readers) and seed 111 (plans load and verify, no bridge of use 5 or 7) at 1024. Passes.
- **Step 7, `p6-09a-history.txt`.** The twelve pending world cases are recorded, each behind the replay gate (0
  differences in every history table against the engine's world file), with both history report hashes (the report
  reference on the stored tables; all 24 equal the engine's text). The golden test compares them. 408 lines added.
- **Step 6, version constants (class V).** In 91 test files: 24 version chains, 30 `GENERATOR_SPEC`/`VERSION`
  constants, 49 world report headers (v21), 35 history report headers (v24), 38 schema values (36), 21 literals,
  the catalogue count 149 and the stream count 185. Golden lines moved, all of the form `constant version`,
  `constant schema`, `constant report_header`, `constant streams`, `constant schema_refusal`: p6-02-roads 2,
  p6-04a-prizes 3, p6-06a-ferries 4, p6-07-hooks 4, p6-07a-rock 1, p6-07b-floor 3, p6-08a-creatures 3, p6-08c-plans 4,
  p6-08d-sky 3, p6-09-structures 2, p6-09d-holds 2. **These 31 lines were changed by substituting the constant, with
  the reference's constant changed alike; no reference's `golden` command was rerun** (each needs input worlds for
  its world cases). That is short of L-A1's wording and is to be confirmed when step 8 reruns each reference.
- **All seven entries of 20.3 pass**, and the refusals entry.

### 10.2 The control root in the older history suites (for the lead to rule)

`chrono_test::shipped()`, from which every history suite before P6-09a takes its content, now returns the control
root of I-2 (game/data without the four kinds, without `kin`, floor 0), assembled in memory;
`chrono_test::shipped_061()` is game/data as it is. The derivation suites (`p603api::shipped()` and later) and the
P6-09a suites read `shipped_061()`. The synthetic seam hands the engine a `biome` layer of zeros. This settles the
data root of the `syn` cases (reading T-2: the control root, so their lines are a gate and must not move), **but it
also moves the world cases of those suites to the control root**, where spec 20.2 step 7 asks for re-recording or
retirement. It is one line to undo. What it bought between the two runs: conflict-worlds 980 errors to 6, balance
1087 to 8, engine 388 to 12, pantheon 63 to 1, figures 57 to 4, depths-golden, artifacts-golden, relations-golden
and alliances-property green. No line was retired, so there is no `RETIRED_AT_061` list yet.

### 10.3 Red after run 2: 71 of 234 entries, 401 failing checks in 3,989 reports

Not triaged to the end. By class, with the largest sites:

| Class | Where | Step |
| --- | --- | --- |
| Shipped-world history lines read through loaders that do not go through `chrono_test::shipped()` | `history_report_worlds_test.cpp:132` (1,984), `timeline_support.hpp` (about 60), `markers_support.hpp` (about 55), `browser_report_test.cpp` and `browser_support.hpp` (104), `cli_history_conflict_test.cpp:93` (60), `history_report_fixtures_test.cpp` (102: V lines of the fixtures' reports and tables) | 7, 6 |
| Shipped-world derived lines, live again since the version gates opened | structures and p609d (about 560 over eight entries), `derive_plans_p608c_golden_test.cpp` (169) and `derive_plans_p608c_test.cpp` (42), creatures-golden, spellbooks-golden, ferries-golden, sites-, prizes-, hooks-golden, the two `cli-tests-structures` entries | 8 |
| **Unexplained, may be a control fault:** synthetic and stress hashes differ on the control root | `history_conflict_property_test.cpp:49` and `:51` (112), `history_peoples_property_test.cpp:53` and `:56` (104), `history_conflict_unit_test.cpp:160` (5). Conflict rose from 22 errors to 129 when its cases stopped throwing. By I-3 these lines must not move; either the zero `biome` layer, the control assembly or the engine differs from 0.60.0 on the synthetic seam. Not traced | 6 |
| Data tests on hand-made in-memory roots | `history_alliances_data_test.cpp:144` (88), `p3_01_history_support.hpp:126` (39), `data_history_kinds_test.cpp:62` (24), monsters, renaming and relations data tests | 6 or L-A41 |
| World-file pins (validation's) | `db_determinism_test.cpp:385`, `cli_golden_test.cpp`, `cli_p1_generate_test.cpp`, `stages_pipeline_test.cpp`, `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp` | 10 |
| Small, one to seven errors each, not read | about 35 entries (list in `r2-triage.txt`): schema refusal texts (`history_engine_schema_test.cpp:224`), template hashes of the P6-01 identity (`p6_01_followups_test.cpp:108`), CLI geography entries | 6, 9 |

### 10.4 Not started

- Step 8 (derived references on 0.61.0 worlds behind `check-world`), step 9 (the shared I-1 helper for the identity
  tests; all identity goldens are untouched), step 11's witness triage, the `RETIRED_AT_061` list, the hash V lines
  of `p3-07-report.txt`, `p4-01`, `p4-04`, `p4-05` (they need their references run).
- A sensible split for fresh agents: (a) trace the synthetic hashes of 10.3 first, since it decides whether the
  control holds on the seam; (b) step 9 with the small V leftovers; (c) step 8, one agent for plans and structures,
  one for the rest; (d) the report, timeline, marker and browser goldens once 10.2 is ruled.

## 11. Round 2 (2026-12-25, second golden round; engine 0.61.0, head dcf1be4e at the start)

Result: full default suite on `linux-gcc-release`, 230 of 234 entries pass; the four red entries fail only on
validation's pins (11.6). No golden was written from C++ output. Logs and scripts:
`~/.cache/the-unmapped/out/p6-09a/goldens2/` (`r1-summary.txt`, `r1-triage.txt`; one full-suite round used of three).

### 11.1 The control root, one helper (L-A42 condition (a))

`worldgen/tests/p6_09a_control_root.hpp` (standard library only) assembles the root from `game/data`: the four kind
files dropped, `kin` removed, `floor_after_permille` 0. `p6_09a_control_content.hpp` loads it once in memory
(`control_root::content()`) and gives a scratch copy (`directory()`); the CLI tests use `clitest::control_data()`.
Moved to it: `chrono_test::shipped()` (already), the history-report worlds, timeline, markers and browser
(`timeline_support.hpp`), every derive suite (`p603api::shipped()`), `cli_history`, `cli_history_conflict`,
`cli_history_report`, `cli_structures_p609`, `cli_structures_p609d`, `cli_monsters_p609a`'s kinds-off root, the
floor witness of `p6_04a_engineer_test.cpp`. Consequence to note: the derive property suites of earlier stages no
longer run on real 0.61.0 worlds; `derive_refusals_p609a_test.cpp` and the P6-09a suites use `shipped_061()`.

### 11.2 V and F lines re-recorded from the references (L-M1 extended)

| Golden | Lines (new/old) | Class | How |
|---|---|---|---|
| `p3-04-engine.txt` | 41/30 | 10 world cases x 3 catalogue hashes, 10 `report events_monster_moved = 0`, 1 `report_events` | served reference (`p6_09a_serve`) on the control root, world cases included |
| `p3-05-peoples.txt` | 32/24 | 8 x 3 catalogue hashes, 8 new report lines | same |
| `p3-06-conflict.txt` | 48/36 | 12 x 3 catalogue hashes, 12 new report lines | same |
| `p3-07-report.txt` | 278/128 | header; 46+47 report hashes (v24); 34 fixture `table meta`; 6 new stats keys x 12 worlds; case `h33-v24` | `--version 0.61.0 golden` on the 0.60.0 inputs stamped 0.61.0 |
| `p4-01-timeline.txt` | 141/35 | 35 fixture `table meta`; case `h33-v24` (106) | reference at 0.61.0, same inputs |
| `p4-04-markers.txt` | 48/2 | header, 1 `table meta`, `h33-v24` (46) | `--version 0.61.0` on eight real control-root worlds; every world line unchanged |
| `p4-05-browser.txt` | 18/11 | header, `groups`, 1 `table meta`, `h33-v24` (7); 8 world `details` hashes, see 11.5 | `--version 0.61.0` |
| `p6-02-roads.txt` | 2/2 | history header v24, `kind_count 149` | constants of the reference (its world cases cannot be replayed, 11.4) |
| `fa-05-close.txt` | 1/1 | history header v24 | constant |
| `p6-09-structures.txt`, `p6-09d-holds.txt` | 1/1 each | `generator_version 0.61.0` | full `golden`, no other line differs |
| `data/history-report/h22..h32 *.expected.txt` | 2/2 each | header v24 | substitution of the header only |

No line was retired: the inputs of the P3-04/05/06 world cases are geography only, so they were regenerated with the
CLI on the control root (`--until regions`; the references check `region` against `p1-06-regions.txt`) and all 30
world cases reproduce with only the lines above differing. `RETIRED_AT_061` is not used.
The inputs: `goldens2/hist-inputs` (geography), `goldens2/report-inputs` (`stamp61.py`: version, schema, kind 149,
the three values and the templates of 48 and 51 from the reference's constants and the root's `report.toml`; the
three catalogue hashes equal the trace's reference values), `goldens2/marker-inputs`. Also generated on the control
root, outside the repository: `p6-06a/tests/in/shipped-57-1024.db`, `p6-06a-val/sw/w25.db`.
Reference changes: 0.61.0 branches in `p4_timeline`, `p4_markers`, `p4_browser` (kind 149 in group `monsters`);
constants in the P6-02 to P6-09 references; `chronicle_lines` of `p3_conflict_reference.py` (KeyError 6).
Hard-coded hashes of `history_report_v3_test.cpp` (h12-v3): from the reference at 0.61.0; the full text differs from
0.60.0 in the header and the five closing `[stats]` lines.

### 11.3 L-A43: the eleven goldens with substituted `constant` lines

Each reference's `golden`, written to scratch (`gold.py`), against the committed file:
empty diff: p6-04a-prizes, p6-06a-ferries (on a new control-root input, which also confirms I-2), p6-07a-rock,
p6-08a-creatures, p6-08c-plans, p6-08d-sky, p6-09-structures, p6-09d-holds.
Constant lines equal, world cases not reproducible: p6-07-hooks (142 other lines; its inputs are 0.50.0 worlds),
p6-07b-floor (211; the inputs of the recorded versions are gone, as step 7 says), p6-02-roads (world cases pending
without inputs; with the P6-02 inputs the replay stops on the curse clause because `p6_02_serve` is 0.60.0).
Several references still printed stale constants before this round; they are bumped now.

### 11.4 Tests changed for the stage's rules

- L-A6: fixture roots keep nine kinds (`data_history_kinds_test.cpp`, `history_monsters_data_test.cpp`,
  `derive_ferries_p606a_test.cpp`).
- Step 9: `p6_09a_identity.hpp` (`narrowed`, `without_clauses`) is the one helper of the identity tests; it drops the
  three catalogue lines and the history report hashes (the six lines of I-2/I-3, not I-1's longer list). Identity
  goldens are untouched.
- N5/N6: the hand-made scenes of `history_monsters_render_test.cpp` and `history_monsters_p503a_test.cpp` left the
  old lair open after an overrun; the lair now ends with the overrun (ending 3) as P5-02 6.6 says.
- A made-up kind is 150; schema refusals read 36 and 37 is the unsupported one; stats and stream offsets.
- `derive_creatures_p608a_golden_test.cpp`: `kin_removed = 0` closes `[creatures]` on the control root.

### 11.5 Ambiguity for the lead (T-R2-1)

The browser's event detail lists `value floor 0` (and would list `curse`, `maimed`) for an event without the row,
as `landing` and `gate` since L-R8; the history report leaves a 0 out (L-A20). Section 15 is silent. The browser
reference now follows L-R8 for the three values, and its eight world `details` hashes moved for that reason; they
equal the C++ output, computed independently. This is a reader change on the control root, not an I-2 fault (I-2
covers `hash --detail` and the reports). If the lead wants a 0 left out of the detail, engine and reference both
change.

### 11.6 Entries red only for validation's pins (step 10)

- `worldgen-tests-alliances`: `history_alliances_data_test.cpp:342` (content hash).
- `worldgen-tests-other`: `db_determinism_test.cpp:385`, `data_history_golden_test.cpp:46` and `:53`,
  `stages_pipeline_test.cpp:498` and `:511`.
- `worldgen-cli-tests-other`: `cli_golden_test.cpp:132`, `:135`; `cli_p1_generate_test.cpp:92` to `:95`, `:116`,
  `:154`, `:171`, `:174`, `:175`.
- `worldgen-cli-tests-history-settings`: `:554` (`p3-01-data.txt`), and `:528`, `:542`, which build their
  expectation from the same file's content hashes (three roots).

### 11.7 Not done

Step 10; step 11's witness triage; `check-world` of the derived references on 0.61.0 worlds; other presets.

## 12. Round 3 (2026-12-25, after the critic round; engine 0.61.0, head 8962ae49 at the start)

Scope: the rules and stored texts of the impl notes' section 10 (L-A53 to L-A65). The references were written from
that rule text, not from the C++. Logs and scripts: `~/.cache/the-unmapped/out/p6-09a/goldens3/` (`replay_all.sh`,
`py1.sh`, `py2.sh`, `stamp3.py`, `full.sh`, `r1-summary.txt`, `r1-triage.txt`, `r1b-ctest.log`).

### 12.1 References

- `p5_02_monsters_reference.py`: `MYTH_ABSENT` gains `near_people`, `own_water`; `lake_bodies`, `own_bodies`,
  `on_own_water` (10.3), `near_people_ok` and `Monsters.peopled` (10.2), `curse_value` (10.4), `moved` in
  `driven_off` through `roam_target_list` (10.5); `APPENDED_061` and `SPARSE_061` gain (51, 2, `moved`);
  `template_061`, `TEMPLATE_48_061`, `TEMPLATE_51_061` (10.6). Row checks: invariant 4 also demands the lair's own
  water, 7 is the laying rule, `moved` if and only if the next event is the move it causes, and a `near_people`
  monster born by 44 has a settlement in range.
- `p3_data_reference.py`: the two booleans after `floor_rank`; `near_people` last in `monster_myth_wild`'s chain; the
  check `monster_own_water` directly after it. `p3_report_reference.py`: `moved` is left out at 0.
- `p6_09a_serve.py`: hag `wake_rate` 55 and phrase, `SHIPPED_MYTH` with the two fields, the root writer.
  `p6_09a_h33_fixture.py`: the griffin's driving off carries `moved` 1.
- `p6_09a_named_monsters_reference.py`: the vectors of 12.4, the reader case `n7-moved-2`, `left` on the `events` line.

### 12.2 Readings

- T-R3-1. A lake body is identified in the vectors by its first cell in row-major order, so no line depends on the
  numbering (10.3 says the numbering does not reach the output).
- T-R3-2. 10.4 tests `until > y` on the list as it stands; the row check reads the same thing from the rows: the
  wasting of monster `m` lies on region `R` at a raid when `m`'s last raid into `R` was less than `curse_years`
  before (every such raid sets the entry).
- T-R3-3. "Living" (10.2) cannot be read back from the rows for the step of an appearance. The row checks (Python and
  C++) demand a settlement within `range_hops` that was founded before the appearance and is not yet a ruin at it.
  That is the necessary half; the exact rule is held by the replay.
- T-R3-4. The fixture root `named-monsters` takes both new fields and the new templates and phrase (it exists to make
  every rule fire); its `floor_after_permille` stays 600 and its raised rates are unchanged, so the hag's
  `wake_rate` stays 4000 there.
- T-R3-5. The browser's event detail lists `value moved 0` for a driving off without the row, by round 2's reading
  T-R2-1 (L-R8). Five world `details` hashes of `p4-05-browser.txt` moved for that reason; it is a reader line on the
  control root, not an I-2 fault, and it falls with T-R2-1 if the lead rules the other way.

No disagreement was found between the rule text and the engine: the first replay after the reference edits gave 0
differences, and no reference line was adjusted to the engine afterwards.

### 12.3 Replay gate

`p6_09a_serve.py replay`, every history table against the world file:

- the 47 kept worlds of `calib2/final` (seeds 0 to 15 among them), 1024, shipped root: 47 of 47 with 0 differences.
  Row checks on the same 47: 0 problems. They hold: a hag in 18 worlds, a hag raid in 16, a wasting laid in 16, a
  renewal (a raid with no `curse` row) in 14, a serpent in 14, a serpent raid in 4, `moved` = 1 in 4, a floor
  appearance in 13.
- the twelve world cases of the golden file, generated again with the CLI at this head (shipped 0 to 4 at 512; 0, 1,
  7, 42 at 1024; `named-monsters` 0, 1, 2 at 512): 0 differences each (the golden is recorded only behind this gate).
- `named-monsters` seeds 0 and 1 at 1024: 0 differences. The five named-root worlds hold 811 hag raids (133 laid, 678
  renewals), 179 serpent raids and 10 moves.

### 12.4 Re-recorded, from the references only

| File | Lines (new/old) | What |
|---|---|---|
| `golden/p6-09a-history.txt` | 494/369 | the twelve world cases and five synthetic fixtures (rules, `left`), 8 new `check` lines, `catalogue value 51 2`, `choice 51`, `template 48`, `template 51`, the `w16` grid with `bodies` (1), `same_body` (12), `own` (24), `own_prey` (20), `people` (18), `curse` (11), `moved` (12), `reader n7-moved-2`, H33's hashes and lines |
| `golden/p3-04-engine.txt` | 20/20 | the lines `table event_kind` and `table event_kind_value` (10 each) |
| `golden/p3-05-peoples.txt` | 68/68 | the same two tables (34 each) |
| `golden/p3-06-conflict.txt` | 86/86 | the same two tables (43 each) |
| `golden/p3-07-report.txt` | 5/5 | case `h33-v24`: four tables and the full report hash |
| `golden/p4-01-timeline.txt` | 4/4 | case `h33-v24`: four tables |
| `golden/p4-05-browser.txt` | 7/7 | `h33-v24` links and details; five world `details` hashes (T-R3-5) |
| `golden/p4-04-markers.txt` | 0 | regenerated on eight new control-root worlds: no line differs |
| `data/history-report/h33-v24.toml`, `.expected.txt` | 14/14, 2/2 | catalogue, hag phrase, `moved`, two sentences |
| `data/named-monsters/` | 3 files | `report.toml` (now byte-equal to the shipped file), `hag.toml`, `lake_serpent.toml` |

The P3-04/05/06 files are the served references on the control root (`kinds-off`, written again from `game/data`)
with round 2's geography inputs; P3-07, P4-01 and P4-05 ran on round 2's stamped inputs brought to the new catalogue
by `stamp3.py` (the value row and the two templates, checked against `template_061`). Every moved line of an older
golden is a catalogue hash or an H33 line, apart from T-R3-5: no I-2 finding.

`p3_01_history_data.hpp`: the hag and serpent listings and the two templates (the two kind listings equal the
shipped files). `p6_09a_control_root.hpp` is unchanged: `near_people` and `own_water` occur only in `hag.toml` and
`lake_serpent.toml`, which the control root drops; a property case asserts that no control kind sets either.

### 12.5 Tests

- `p6_09a_api.hpp`: `Myth` with the two fields (thirteen), `CHOICE_51`, `TEMPLATE_48`, `TEMPLATE_51`.
  `p6_09a_checks.hpp`: the port of 10.2 to 10.5, N7 for `moved`, and the scans (run by every `p609a_prop::scan`).
- Unit (`history_monsters_p609a_unit_test.cpp`): six cases on the vectors: bodies through corners, a river and the
  ocean joining nothing; a lair touching nothing by a corner, nothing on the sea, two lakes; own water against
  `near_lake`; `near`; `curse` on the laying raid only; `moved`.
- Main: absent values, the catalogue lines, the stored templates and phrase in a world, eight data cases with the
  two messages word for word, `n7-moved-2`, H33's sentences and rows.
- Property: the rules stated directly on `named-monsters` 0 to 2 at 512 with witnesses of each (a renewal, a serpent
  raid, `moved` 1 and 0), 0 raids across land; the shipped kinds of the two rules.
- Older tests brought along: `without_clauses` reads the `moved` choice as ` back to` (identity helper); the fixture
  writer leaves `moved` 0 out; the template pins of `history_monsters_data_test.cpp` and
  `history_relations_partb_test.cpp`; `maimed,moved` in `history_monsters_render_test.cpp`; record offsets in
  `history_relations_data_test.cpp`; `cli_sites_test.cpp` moved to the control root (a P6-04 file that still
  generated from `game/data`; its glyph count failed on the moved seed 0 world).

No new test file, so no new `SHARD` line.

### 12.6 Suite result

Full default suite on `linux-gcc-release`, one round (`r1`): 230 of 239 passed. Three of the nine red entries were
test faults, fixed and rerun alone after a rebuild (`r1b`: `worldgen-tests-relations`,
`worldgen-tests-named-monsters-refusals`, `worldgen-cli-tests-sites`, with the partition entries). The second full
round was not spent. Red after that:

Validation's pins only:

- `worldgen-tests-alliances`: `history_alliances_data_test.cpp:342`.
- `worldgen-tests-other`: `db_determinism_test.cpp:385`, `data_history_golden_test.cpp:46` and `:53`,
  `stages_pipeline_test.cpp:498` and `:511`.
- `worldgen-cli-tests-other`: `cli_golden_test.cpp:132`, `:135`; `cli_p1_generate_test.cpp:92` to `:95`, `:116`,
  `:154`, `:171`, `:174`, `:175`.
- `worldgen-cli-tests-history-settings`: `cli_history_settings_test.cpp:528`, `:542`, `:554`.
- `worldgen-cli-tests-engine`: `cli_history_test.cpp:161` counts the cases of `tools/ci/world-hashes.sh` (23); the
  script holds 24 since validation's provisional case `p6-named-1024` (54c22e09). Left for validation, with the case.

The viewer engineer's:

- `gdext-headless-check`: `gdext/cmake/headless_check.cmake:277`, "the seed 178 world has no order_chapter (O4);
  choose another seed": the check world moved with the rules. The run stops there, so the checks after it
  (`viewer_check_monsters.cpp`, `viewer_check_browser.cpp`) did not run; the impl notes (10.6) say both need `moved`
  and the new clause position. `gdext-terrain-check`, `gdext-terrain-tests`, `gdext-prop-room-check` and
  `gdext-vr-script-check` pass.

### 12.7 For the lead

- **A witness is owed.** `derive_refusals_p609a_test.cpp` (L-A37) asked seed 104 at 1024 for a hoard lost on one cell
  with a later evil artifact. The seed 104 world no longer holds one, and none of the 47 kept worlds does. The count
  is now a message, not a failure; the readers' acceptance of the world stays a hard check and the rule stays held by
  the hand grid `relic-hoard`. Validation's sweep can name a new seed.
- T-R3-5 (with T-R2-1): the browser's `value moved 0`.
- L-A63 (N4 demanding `moved = 1`) is already held by the references' row check and the C++ scan, in both
  directions; only the engine's reader does not demand it.
- Not done: other presets, the slow suites (the 1024 world cases and the NM5 to NM8 witnesses of
  `named-monsters-slow` were not run; their golden lines are recorded behind the replay gate).

## 13. Round 4 (2026-12-25, the final values; engine 0.61.0, head 0b78e057 at the start)

Scope: one shipped tuning value, `prey_shore_cells` 4 to 16 (672e6fd1; L-A66, L-A69). No rule and no code changed.
Logs and scripts: `~/.cache/the-unmapped/out/p6-09a/goldens4/` (`py4.sh`, `py4.txt`, `hoard.py`, `run.sh`,
`r1-summary.txt`).

### 13.1 Copies of the value

- Follow the shipped file (16): `p6_09a_serve.py` `SHIPPED_TUNING`, `p3_data_reference.py` `MONSTERS_FIELDS_061`
  (shipped column; the absent value stays 4), the hand listing `MONSTERS_TOML` of `p3_01_history_data.hpp`,
  `p6_09a_api.hpp` `tuning_fields()` (shipped column).
- Nothing to change: `p6_09a_control_root.hpp` and `without_p609a_tuning` name the field, not its value; the control
  root is written from `game/data` and holds no `shore` kind.
- **T-R4-1. The fixture root `named-monsters` stays at 4.** It is a fixture with its own tuning (T-7, T-R3-4: its
  `floor_after_permille` is 600 and its rates are raised); 16 is a calibration of the shipped worlds, and the rule
  fires in the fixture at 4 (179 serpent raids in five worlds, 12.3). The suite thereby holds the rule at both
  values: 16 in the shipped world cases, 4 in the fixture and the `w16` vectors. `write_named_root` now names
  `prey_shore_cells=4` explicitly; `named-root` reproduces the committed root with no difference, so no fixture
  golden moved.

### 13.2 Replay gate

`p6_09a_serve.py replay` on the 53 kept worlds of `calib3/final` (1024, shipped root): 53 of 53 with 0 differences;
row checks on the same 53: 0 problems. They hold: a hag in 23 worlds, a hag raid in 21, a wasting laid in 21, a
renewal in 19, a serpent in 18, a serpent raid in 9 (4 of 47 before), `moved` = 1 in 6, a floor appearance in 13.
The twelve world cases, generated again with the CLI at this head: 0 differences each (the golden's own gate).
`self-test`: 0 failures.

### 13.3 Re-recorded, from the references only

- `golden/p6-09a-history.txt`: 61 of 1026 lines, all of three shipped world cases: `shipped-1-512` (10),
  `shipped-2-512` (25), `shipped-0-1024` (26). The other nine world cases, the fixtures, the vectors, the data and
  catalogue lines do not move (the line `absent history.monsters.prey_shore_cells 4` is the absent value).
- Older goldens, regenerated from their references on the control root written from `game/data` at this head
  (`p3-04-engine`, `p3-05-peoples`, `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers` on eight new
  control-root worlds, `p4-05-browser`): no line differs in any of them. No I-2 finding, nothing re-recorded.

### 13.4 Witnesses

- The rule witnesses of the suite (hag raid, wasting, renewal, serpent raid, `moved`, floor, NM5 to NM8) are taken
  in the fixture root, which did not change; they hold.
- `derive_refusals_p609a_test.cpp`, seed 111 (L-A36): passes at the final values.
- The same file, seed 104 (L-A37, 12.7): still owed. `hoard.py` scans the 53 kept worlds for the shape (one event
  leaving two or more open lost holdings on one cell, the first not evil, a later one evil): none holds it. The case
  stays a MESSAGE with the readers' acceptance as the hard check; the rule stays held by the hand grid `relic-hoard`.

### 13.5 Run

`linux-gcc-release`, build and `ctest -R 'named-monsters|refusals|history-report|browser|markers|timeline|data|golden|partition'`,
one round: 43 of 43 entries passed. The pin entries of 12.6 that the expression does not select were not run
(validation's full suite is next), and the content hash moved with the shipped file, so those pins are due again.

### 13.6 For the lead

- The spec's table 4.3 (`docs/specs/p6-09a-named-monsters.md` line 128) still gives 4 as the shipped value of
  `prey_shore_cells`; the shipped file and the references hold 16. A line for the as-built spec.
- The seed 104 witness (13.4).

## 14. Round 5 (2026-12-26, the slow identity cases; engine 0.61.0, head f6e650b6 at the start)

Result: `ctest -L slow -j 3` on `linux-gcc-release`, **56 of 56** (7979 s; was 50 of 56). Test files only (commit
8726eca1); no golden, no engine or data file and no expectation about 0.61.0 behaviour changed. Scripts and logs:
`~/.cache/the-unmapped/out/p6-09a/goldens5/` (`r1.sh`, `r2.sh`, `slow.sh`; `r1-ctest.log`, `r2-ctest.log`, `slow.log`).
Two fix-and-run rounds of three were used, and one full slow run.

### 14.1 What each entry needed

| Entry | File | Change |
| --- | --- | --- |
| `worldgen-tests-slow-sky` | `derive_sky_p608d_property_test.cpp` | both sides through `p609a_identity::narrowed` (the three catalogue lines and the two report hashes leave; 78 of 83 lines held) |
| `-slow-structures` | `derive_structures_p609_property_b_test.cpp` | the same (83 of 88) |
| `-slow-structures-p609d` | `derive_structures_p609d_golden_test.cpp` | the same (88 of 93) |
| `-slow-rock` | `derive_rock_p607a_property_test.cpp` | `narrowed`, and the four hooks tables (`quest_hook`, `quest_hook_param`, `quest_template`, `quest_template_param`) leave both sides: they moved by design after 0.52.0 (P6-07b, P6-08a) |
| `-slow-floor` | `derive_floor_p607b_golden_test.cpp` | `quest_template` and `quest_template_param` leave both sides (P6-08a's template 26 and its parameters); the case was already narrowed |
| `worldgen-cli-tests-slow-other` | `cli_creatures_p608a_test.cpp`, `cli_plans_p608c_test.cpp` | the two identity cases generate with `--data clitest::control_data()` (`make(..., control = true)`) and compare through `narrowed`; the creatures case also drops `table sky_*` and `table structure*`, which the 0.56.0 record does not hold |

The sky, structures and holds cases already ran on the control root (`p603api::shipped()`); the default cases of the two
CLI files still generate from `game/data`, as before.

### 14.2 Notes

- The validation review names one differing line for the floor case (`table quest_template`). `same_lines` reports
  only the first difference per world; `table quest_template_param` differs as well (round 1), for the same cause.
- The validation review gives the CLI creatures case as a control-root matter only. On the control root 28 lines were
  still left over: the sky and structure tables of P6-08d and P6-09, the old fault of step 9. Every other line of the
  0.56.0 record, the hook rows of templates 1 to 25 included, equals the control-root world.
- What the dropped hooks lines held is held elsewhere: hooks 1 to 25 by `p6-08a-identity.txt` (default and slow), the
  rows by the hooks and floor world cases.
- The slow identity cases, like the default ones, say nothing about a real 0.61.0 world (L-A46; condition (c) of L-A42).

### 14.3 Rerun in the default suite

`worldgen-tests-floor-golden`, `-rock-property`, `-sky-property`, `-structures-property-b`, `-structures-p609d-golden`,
`worldgen-cli-tests-plans-p608c`, `-creatures` and the two partition entries: all pass. No new test file, no new
`SHARD` line. Other presets were not built.
