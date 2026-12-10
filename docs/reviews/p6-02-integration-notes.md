# P6-02 integration notes, part 1

Generator 0.44.0, schema 21, history report v23. Branch `p6/02-roads`, with `p6/02-impl` and `p6/02-tests` merged in. Part 1 makes the tree build and brings the default suite on `linux-gcc-release` and `linux-clang-release` to green, except for the goldens that depend on calibrated history. No golden file was edited or re-recorded.

## Lead rulings

- **L-R7** The engineer's readings I-7, I-8, I-12 and I-22 are accepted.
- **L-R8** `landing` and `gate` are written only on battles where they apply, never as zero rows. As built:
  - the engine's write-out skips a zero value when `value_omitted_when_zero(kind, value)` is true (kinds 22 `battle`, 71 `allied_battle`, 85 `battle_led`; values `landing` and `gate`);
  - `HistoryView::load` fills a missing `event_value` row inside the kind's value list with 0, and does the same for missing trailing rows;
  - the engine's own W5 check still sees every value in memory.
- **L-R9** R8 accepts a founding year at or before the landfall. The port's check (`p6_02_checks.hpp`) already read it that way.

## Readings made in integration

- **G-1 Seams for the adapter.** The tests call five pure functions. Each is now a free function in the library, and the subsystem calls the same function, so the tested code and the running code are one:
  - `road_search(...)` returns a `RoadSearch {optional<RoadPath> path; string_view refused;}`. It runs the search with the limits relaxed, classifies the result in the spec's order (zero, borders, cost, cuts; `none` when no target is reached), and always returns the raw path. The subsystem refuses on a non-empty `refused`.
  - `harbour_quay(n, water, cell, port_radius)` returns -1 when there is no quay.
  - `merge_open_graph(region_count, edges)` takes `OpenEdge {u, v, cost, kind, event}`.
  - The gate values come from `gate_battle_permille`, `gate_siege_permille`, `gate_sack_permille` and `gate_value_of`. The member `ConflictSubsystem::gate_floored` is now unused and can be removed in part 2.
- **G-2 T-3 message forms.** The test's guessed messages for bounds and named checks are replaced by the loader's real forms:
  - `'history.roads.<f>' is <x>; expected an integer from <lo> to <hi>`;
  - the check name with no `roads ` prefix.

  The test writer should copy these into `p6_02_roads_reference.py`.
- **G-3 Sparse rows in the corruption tests.** Under L-R8 the r11-landing corruption has no row to `UPDATE`, so the test writes `INSERT OR REPLACE INTO event_value`.
- **G-4 R12 in the port.** Following I-22, R12 counts a route as in force at the event when `y < until`, or when `y == until` and the closing event's id is greater than the event's.
- **G-5 P5-03 invariant 5** (migration hops; `p5_03_relations_checks.hpp`). The fallback reach search also walks the end regions of `road` and `sea_route` rows in force at the year, and the check is skipped when a voyage exists by that year. A people may now move along a road or by sea, as spec 9.2 allows.
- **G-6 P5-03a 12a.** The set of kinds that may carry goodwill gains `road_built` and `sea_route_opened`.
- **G-7 P3-06 relation check.** `p3_06_conflict_support.hpp` skips `road` and `sea_route` rows. These rows belong to the roads subsystem, not to conflict.
- **G-8 Harnesses with their own subsystem list.** Roads are installed right after peoples, wired as in `stages/history.cpp`:
  - `ConflictConfig` in `p3_06_conflict_support.hpp`;
  - `fa_01_api_impl.hpp` (`Config::roads`, default on).

  The zero-tuning chain `figures_zero_of` in `p5_03_relations_api.hpp` turns roads off (`history.roads.enabled = 0`), because the "without" configurations of the I0 tests install no roads.
- **G-9 Markers test.** `cli_markers_test.cpp` builds its expected image with `draw_road_links` and then `draw_markers`, as the CLI does (spec 14.4).
- **G-10 FA-05's last-value check.** On kinds 22, 71 and 85 the last value is now `gate`, with `ordered` two places before it. Kind 23 is unchanged.
- **G-11 R4 owner in the port.** The C++ reader reads R4's owners as F-I10, as the spec's "(census, as FA-03 F-I10)" says: the census row at or before the year, or the row before it. The port read only the first, and failed roads-small seed 6 (e354 and e560: the `to` town changed hands later in the road's year). The port (`p6_02_checks.hpp` `r4_ok`) now accepts either.
- **G-12 Fixture race files.** Spec 10.2 says fixture roots without the three race fields build nothing. So `data_history_kinds_test.cpp` compares the `geo` and `geo-small` race files with the shipped ones minus those lines. The test's listing `p3_01_history_data.hpp` gained the fields, and its `REPORT_TOML` now mirrors `game/data`.
- **G-13 Template transform.** `p504data::with_p506_templates` gains P6-02's changes:
  - the promotion opener on 7 to 9;
  - the landing and gate clauses on 22, 71 and 85, after the victors' dead.

  So the older catalogue tests compare against the current templates.
- **G-14 Test-only ids.** The engine tests' test kind and "missing kind" are now 149, and the over-version schema case is now 22.
- **G-15 R13 corruption.** Under L-R8 a zero gate is an absent row, so R13 cannot see a gate taken away. The r13-gate corruption instead adds a gate (5, which needs a road cause) or flips the parity of 1 to 4.

## Open, for the lead

- **I-17 (needs a ruling).** The 142 template puts `{partner:with}` after the builder, which disagrees with spec 11.2. The golden template hash follows the spec, so the `-roads-golden` template check fails until the lead rules: either the spec takes I-17, or the template goes back to the spec's order.
- **`-pantheon-property-c`** (`history_pantheon_property_c_test.cpp:87`, `nn <= m`). This is P5-08 PN2: on one world, seed 7 at 512, the normal setting must give no more divine acts than `meddling`. The values are 195 normal against 194 meddling. It is an ordering seen on one seed, not a count that a stage should keep, and roads shift it by one act. Left unchanged. Recommendation: the test writer restates PN2 over several seeds, or as a ratio.

## Failing default entries

Rounds: 4 of 6. After round 4, `linux-gcc-release` and `linux-clang-release` give the same result, 81 of 132 default entries passed and 51 failed, followed by one fix to `-engine-state`. Every failing entry is listed below.

**A. Goldens and hashes of a generated history** (not edited; they move with P6-02's history):
- `-engine-worlds`, `-conflict-worlds`, `-balance` (golden and notes), `-peoples` (table hashes), `-conflict` (table hashes of the N1, Q5, Y3 and refuge cases), `-renaming` (rename-small rows; geo-seed-42-512 names and report lines), `-monsters`, `-relations`, `-relations-golden`, `-alliances` (golden rows), `-figures`, `-depths`, `-depths-golden`, `-pantheon`, `-artifacts-golden`, `-artifacts-p511a-property-d`, `-artifacts-p511b-property-c`, `-timeline`, `-markers` (T2 hashes), `-browser` (T3 hashes), `-history-report`, `-other` (world hashes), `worldgen-cli-tests-conflict`, `worldgen-cli-tests-other`, `worldgen-cli-tests-history-settings` (the meta hash of an `--until none` world).
- Golden stats: `-vassalage-golden`, `-faiths-golden`, `-guilds-property-a`, `-b`, `-d`, `-guilds-fa03a-property-a`, `-orders-property-a`, `-b`, `-orders-fa04a-property-a`, `-close-property-a`.
- `-followups-p601-property`: I1 against 0.42.0, the I3 and I4 sentence hashes, and the 8.2 witnesses (seed lists).
- `-engine`: `report_events` counts 148 messages against the golden file's 141.
- The reference's expected report lines of fixtures H22 to H31 (header `v22`, golden data): `-artifacts-p511a`, `-artifacts-p511b`, `-vassalage-reader`, `-vassalage-fa01a`, `-faiths`, `-guilds`, `-guilds-fa03a`, `-orders`, `-orders-fa04a`, and `-close` (also the golden file's `header` constant).

**B. World-dependent witnesses** (the chosen world changed):
- `-vassalage-property-a`: `overlord_defended` no longer occurs on vassalage-small seeds 0 to 9.
- `-orders-fa04a` O14: the corrupted battle (e194) now has an `order_fought` (e195), so O15's message comes first. Port and readers still agree.
- `-pantheon-property-c`: PN2, 195 against 194 (see above).

**C. Needs a ruling:** `-roads`, the 142 template against the golden hash (I-17).

## Python reference lines for the test writer

- `p3_conflict_reference.py`: the relation-kind whitelist of the conflict check skips `road` and `sea_route` (G-7).
- `p5_03_relations_reference.py check-world`, invariant 5: walk road and sea-route ends in force at the year, and skip when a voyage exists by that year (G-5).
- `p5_03a` reference, check 12a: the positive kinds gain `road_built` and `sea_route_opened` (G-6).
- `p6_02_roads_reference.py`:
  - R4 owner as F-I10 (G-11);
  - R12 in force at the event (G-4);
  - R8 founding year at or before the landfall (L-R9);
  - the T-3 message forms (G-2).
- Every Python history reader (`p3_report_reference.py`, `p3_engine_reference.py` and the readers built on them): read `event_value` as sparse for `landing` and `gate` on kinds 22, 71 and 85, with a missing row read as 0 (L-R8).
- The adapters' `figures_zero_of` equivalents in the references: `history.roads.enabled = 0` (G-8).
