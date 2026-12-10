# P6-02 roads, passes and the sea: test writer's notes

Spec `docs/specs/p6-02-roads-passes-sea.md` r2, part C (sections 16, 19, 20). Written from the spec alone. The
engineer's branch was not read.

## What was added

- `worldgen/tests/reference/p6_02_roads_reference.py`: the reference. Commands: `golden [--check]`, `vectors [NAME]`,
  `fixtures [--check]`, `check-world DB [--tuning NAME] [--data ROOT]` (reader checks R1 to R13 and the row
  invariants of 16), `selfcheck` (0 failures, including corrupt copies of a hand-made world). `check-world --replay`
  exits 2 ("not built", reading T-1).
- `worldgen/tests/reference/p6_02_serve.py`: serves the older references with the 0.44.0 catalogue (kinds 142 to 148,
  and `landing` and `gate` appended to 22, 71 and 85). `self-test` gives 0 failures. It does not serve the roads
  subsystem.
- `worldgen/tests/data/roads/roads-small.toml`, `roads-sea.toml`, `zero.toml`: edits over the shipped
  `history/roads.toml`.
- `worldgen/tests/golden/p6-02-roads.txt`: constants, streams, catalogue rows, appended values, salience, summary flags,
  template hashes, fields, race fields, stats keys, fixture hashes, 25 formula vectors, and the nine world cases marked
  `PENDING`.
- `worldgen/tests/history/p6_02_api.hpp` and `p6_02_api_impl.hpp`: the adapter. The switch `UNMAPPED_P602_API` is off.
  `P602_REQUIRE_INTEGRATED()` also needs generator 0.44.0.
- `worldgen/tests/history/p6_02_checks.hpp`: the C++ port of the reference (`p602_f`: the rules and the vectors;
  `p602_check`: R1 to R13 and the invariants). `p6_02_property_common.hpp`: the check every property world runs.
- Test files `history_roads_p602_test.cpp`, `_unit_`, `_golden_`, `_property_a_` to `_d_`. CTest entries
  `worldgen-tests-roads`, `-roads-unit`, `-roads-golden`, `-roads-property-a` to `-d`, and the slow entries
  `-slow-roads` (suite `roads-slow`: shipped seeds 0 to 19 at 1024) and `-slow-roads-b` (suite `roads-b-slow`: civs4,
  `--races elf,dwarf` and span 12000).

## What runs now and what waits for the engineer

These cases run now and pass on `linux-gcc-release`, with `worldgen-tests-partition` passing too:

- the golden's constants, catalogue, fields, race fields, stats keys and fixture hashes against the adapter;
- the template hashes (142 to 148 from the adapter; 7, 8, 9, 22, 71 and 85 from the 0.43.0 `report.toml` with the
  opener and clauses of 11.2; both transforms are idempotent, so these cases still hold after the engineer edits the
  file);
- the port's 25 vectors against the golden, which shows that the Python and C++ readings agree.

Every other case returns with a MESSAGE until the code is integrated:

- the data checks;
- the shipped race fields;
- the catalogue rows written to a world;
- corrupt copies refused by both readers;
- report v23;
- the engine's search, quay, lanes, merge and gate functions compared with the port;
- the timeline;
- resume;
- I0;
- all property worlds.

With the switch turned on, `p6_02_api_impl.hpp` names library symbols that are guesses (every one is marked GUESS):

- `worldgen/history/roads.hpp`, `RoadSearchInput`, `road_path`, `harbour_quay`, `lane_list`, `merge_open_graph`;
- `gate_*_permille`, `gate_value_of`;
- `Config::roads`;
- the timeline's `roads_at`, `border_built_at` and `landmasses_voyaged`;
- `inspect::event_kind_group`.

The integrator maps these to the real names.

## Readings

- T-1: the whole-world replay (`check-world --replay`) and the golden world cases are not built. They need a roads
  model inside the `p3_conflict_reference` chain, which is larger than this task. The golden holds `case <name> PENDING`.
  This needs a lead ruling or a follow-up task.
- T-2: the fixtures are edits over the shipped content, as in FA-04. The witness seed of roads-sea and a gate witness
  can only be chosen on the built engine. `-property-b` reports missing witnesses and does not fail on them.
- T-3: message forms. A field out of bounds gives `history.roads <field> <v> is outside <lo> to <hi>`. The named
  checks start with `roads ` (for example `roads pass_build %d is above road_max_cost %d`).
- T-4: templates are asserted as the spec prints them. If the wording changes, the adapter's table and the golden's
  template lines change together; the structure of the choices does not change.
- T-5: R8 says a landfall's `founding_event` is a cause "of the same year", which conflicts with the Q4 waiting list.
  The port accepts a founding year at or before the landfall's year.
- T-6: invariant 1 counts bridges with the shipped river share of 500.
- T-7: on the shipped tuning only `enabled` 1 and `gate_floor_permille` 200 are asserted, and every field is checked
  to lie within its bounds.
- T-8: event-value `seq` is 1-based (`landing` is 4 on kind 22), as the spec's 11.1 table gives it.
- T-9: in the serve script, `caused` = 1 for kinds 142 to 148 is a guess.

## Spec ambiguity

- A-1: are the zero values of `landing` and `gate` written as rows on every battle of kinds 22, 71 and 85, as FA-05
  does for `ordered`?
  - If yes, every older fixture world's `event_value` changes. That contradicts 10.2's "older fixture goldens keep
    their rows", and those goldens would need real re-recording, not an L-M1 stamp change.
  - If no, R11 and R13 must treat a missing row as 0. The port does that either way.

## Older goldens and tests at risk at integration

None were re-recorded. Changing them now would fail or skip them before integration. These need changes in the
integration step:

- the `0.43.0` literals in the adapters `fa_01*`, `fa_02`, `fa_03*`, `fa_04*`, `fa_05`, `p5_04a`, `p5_06`, `p5_08`,
  `p5_11*` and `p6_01` `_api.hpp`;
- the `0.43.0` literals in `p0_04_reference.hpp`, `p1_07_mountain_height_test.cpp`, `data_history_golden_test.cpp`,
  `db_writer_reader_test.cpp`, `history_alliances_data_test.cpp` and the CLI tests `cli_history_conflict`,
  `cli_history_settings`, `cli_p1_07_identity` and `cli_passes`;
- the references `p3_report`, `p4_browser`, `p4_markers` and `p6_01`;
- the `v22` header literals in `history_report_v2/v3/v4/blocks`, `history_report_checks.hpp`,
  `history_figures_views/h17`, `history_alliances_h16`, `history_renaming_readers`, `p3_07_engineer`,
  `history_relations_report` and `cli_history_report_test`;
- `SCHEMA_SPEC` 20, `STREAMS` 158 and `KINDS` 141 in the adapters `p5_04*`, `p5_06`, `p5_11b`, `fa_04*` and `fa_05`.

The H32 report fixture and the v23 report reference (`p3_report_reference`) are not written. They are owed with T-1.
