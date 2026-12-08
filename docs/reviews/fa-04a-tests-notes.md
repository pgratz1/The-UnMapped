# FA-04a tests: notes of the test writer

Spec: `docs/specs/fa-04a-orders-in-battle.md` r1. Written from the spec alone on branch `fa/04a-tests` (generator 0.40.0 in
the tree), without the engineer's branch. Everything that needs 0.41.0 waits behind `UNMAPPED_FA04A_API` in
`worldgen/tests/history/fa_04a_api.hpp`; the formula vectors run now.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/reference/fa_04_orders_reference.py` | `use_041()` (14.3's switch; the FA-04 constants are kept as `*_039`): 7.1's four fields (`FIELDS_041`, after `chapter_max`), 7.2's catalogue (`KINDS_041`), 7.3's templates with structure and placeholders, 8 item 5's stats, `SUMMARY_ORDER_PINNED` 12. Pure functions: `order_strength`, `side_term`, `win_p`, `built_p`, `decisive_of`, `fought_pick`, `war_value`, `ruin_value`, `vacancy_of`, `new_seat_choice`, `exposed_of`, `emblem_ok`, `summary_pins_041`. In the replay (`Orders` with `V041`): the view `battle_terms`/`side_battle_max` (1.2), the 137 pass from conflict's records (`fight_041`, 2), the war value (3.1), the ruin value (3.3), the new seat away from the front (`new_seat_place`, 3.4), the emblem rule (3.6), `former` and `vacancy` (3.7). Rows: O7, O8, O9, O11 amended inside `reader_problems` (FA-04's messages, its order) and O14 at its end; `violations_041` (6 items 3, 4, 5, 10); `stats_041`; the order line's `fought` part; 3.2's pins. Commands: `self-test` (108 checks: 66 at 0.39.0, 42 at 0.41.0, among them a hand world with every new value and each new reader message), `golden-041 [PATH] --inputs DIR [--data ROOT]`, `vectors-041 NAME`, `root-041 SRC DST`, `selfcheck ... --version 0.41.0` (prints OB4 and the replay's new-seat and emblem log), `check-world DB --tuning T --replay` (switches to 0.41.0 by the world's `generator_version`). |
| `worldgen/tests/reference/p3_conflict_reference.py` | `fight`: with the orders' view (`order_view`, set by `Orders` at 0.41.0) the win chance of 1.3, the same `hist.conflict.battle_win` draw, 1.4's decisiveness, 1.5's causes (the winner's service events), 1.6's records (`order_parts`). Without the view the built code runs unchanged (checked: `check-world --replay` on a 0.40.0 world, 0 differences). Its battle-cause check admits kinds 136 and 139 (11, "Amended older checks"). |
| `worldgen/tests/reference/p5_08_pantheon_reference.py` | 4: `apply_realm_ends` (realm-end cursor `end_cursor`, behind `APPLY_REALM_ENDS`), `read_log` and `t6` (the reference's `finish`) collect realm ends from that cursor; L-O10 removed from invariant 8. |
| `worldgen/tests/reference/p5_11b_dark_deed_reference.py` | deed 5 calls `apply_realm_ends` before the suppression (4). |
| `worldgen/tests/reference/fa_04a_serve.py` | `use_041()` (the whole 0.41.0 chain for `run_named`), `attach_orders`, `fa_04a_serve.py MODULE ARGS` (an older reference served at 0.41.0), `self-test`. |
| `worldgen/tests/reference/fa_04a_h30_fixture.py` | Writes H30 (`h30-v21.toml`, `.expected.txt`) from H29: 7.2's values on H29's events, war openers 1 to 3, a battle citing fa24's 136 and fa29's exile 139, a decisive at-seat 137, a seat lost to ruin (`ruin` 1), a 140 of each `vacancy`, twelve pins. 0 problems in the reference's O1 to O14 and `violations_041`. |
| `worldgen/tests/golden/fa-04a-orders.txt` | 15 formula vectors, the fields, kind and template lines, the stats keys, and the nine world cases of 14.3 from the whole-world replay at 0.41.0 (geographies from the 0.40.0 `worldgen-cli`, data root `root-041`). |
| `worldgen/tests/history/fa_04a_api.hpp`, `fa_04a_api_impl.hpp` | Adapter: constants, fields, catalogue additions, templates, structure, contents, generated worlds (tags `fa04a-*`), the switch; the impl holds the two integration calls. |
| `worldgen/tests/history/fa_04a_checks.hpp` | `fa04a_f` (the port of the vectors) and `fa04a_check` (O7 to O14 merged with FA-04's checks in 13.2's order, `violations`, `stats_041`, `summary_pins`, `fought_part`). |
| `worldgen/tests/history/fa_04a_property_common.hpp` | One world's checks (FA-04's and the earlier stages', then FA-04a's, P5-08 invariant 8), paths, golden stats. |
| `history_orders_fa04a_test.cpp` | Golden vectors and lines (run now), the spec's worked figures (run now); data (item 1), the seam of 5 (item 11), templates and catalogue (item 9), reader O7, O8, O9, O11, O14 (item 12), H30 (item 13), the pantheon witness (item 10), battles and 137s on rows (items 2 to 6). |
| `history_orders_fa04a_property_a_test.cpp` | orders-small 0-9, orders-forced 0 at 512 with the golden stats, zero (I0, 6 item 12), the four fields at 0 against the world without the view (6 item 1), resume. |
| `history_orders_fa04a_property_b_test.cpp` | shipped 0-9 at 512 (budget), threads; slow suite `orders-fa04a-slow`: shipped 0-19 at 1024 with the golden cases, turbulent and civs4 0-4 at 1024 (OB6 reported). |
| `worldgen/tests/history/p5_08_checks.hpp` | L-O10 removed from invariant 8 (4). |
| `worldgen/tests/history/p3_06_conflict_support.hpp` | The battle-cause check admits kinds 136 and 139. |

CTest entries (new): `worldgen-tests-orders-fa04a`, `-orders-fa04a-property-a`, `-orders-fa04a-property-b`,
`-slow-orders-fa04a`. Nothing added to an existing entry; `p5_08_checks.hpp` and `p3_06_conflict_support.hpp` are
headers of existing entries (edited, no case added).

## Verification done here (no 0.41.0 C++ exists)

- `self-test` 108 checks, 0 failures; `fa_04a_serve.py self-test` 0 failures.
- `linux-gcc-release` (switch off, 0.40.0): the four new entries and `worldgen-tests-partition` pass; the run-now
  cases (23, 74 assertions) show the C++ port of the vectors equal to the golden file. With L-O10 removed,
  `worldgen-tests-artifacts-p511a-property-a` fails on 0.40.0 worlds by design (the witness) until the engine fix.
- The 0.39.0 path of the edited conflict reference: `check-world --replay` on a 0.40.0 world (orders-small geography
  seed 0 at 512, shipped tuning): 0 differences.
- `selfcheck --version 0.41.0` (the 0.41.0 replay with the rows checks O1 to O14, FA-04 16, 6 and the draws on the
  replayed rows): 0 problems on orders-small seeds 0 to 4, orders-forced 0 and zero 0 at 512 and shipped 0 and 1 at
  1024. OB4 in the sample: orders-small seed 1, 69 sides with a term, 29 won (42%); seed 4, 24 and 11; shipped 0 at
  1024, 11 and 10. Decisive records are rare in these worlds (1 in orders-small seed 1, 0 elsewhere).
- H30 passes the reference's O1 to O14 and `violations_041`.
- The pantheon fix on the L-O10 witness (artifacts-small-a seed 1 at 512, served chain): at 0.39.0 without the fix,
  invariant 8 (no exemption) reports temples 44 and 47 of fa12; with `APPLY_REALM_ENDS` alone it applies c2's end
  (e930) before the deed of 3031 and reports nothing; at the full 0.41.0 chain the history diverges earlier (battles)
  and the case does not arise (0 problems).
- Not verifiable without the C++: that conflict's term, causes and records are what 1.3 to 1.6 say, the pantheon's
  step order, the C++ readers' first errors, the v21 text of the other report blocks, every C++ case behind the switch
  (the vector cases run now).

## For integration (in this order)

1. game/data at 0.41.0 (7.1's fields after `chapter_max`, 7.3's report rows) and its mirrors:
   `worldgen/tests/data/geo/history/{orders,report}.toml`, `geo-small`'s, and `p3_01_history_data.hpp`'s `ORDERS_TOML`
   and report rows. The fixture tunings `worldgen/tests/data/orders/*.toml` do not change (edits over shipped, 7.1).
2. `fa_01_api_impl.hpp`: `impl::Config` gains `bool order_view = true;`; the wiring calls
   `conflict.set_orders(cfg.order_view ? &orders : nullptr)` after constructing the orders (1.8); `stages/history.cpp`
   does the same with `&orders`. Bind `fa04aapi::hunt_seam_message` (5) in `fa_04a_api_impl.hpp`. Add `"h30-v21"` to
   `hrtest::fixture_names()`. Define `UNMAPPED_FA04A_API`.
3. The FA-04 adapter at 0.41.0: `fa04api::GENERATOR_SPEC` "0.41.0", `REPORT_HEADER_SPEC` v21, `SUMMARY_ORDER_PINNED`
   12, `kind_defs()`, `templates()`, `structure()`, `placeholders()`, `int_fields()` and `stats_keys()` from
   `fa04aapi`; `fa_04_checks.hpp`'s `stats()` and `summary_pins()` take 3.2 and 8 item 5 (`fa04a_check::summary_pins`,
   `stats_041`) and its `reader_problems` the amended checks (or the FA-04 reader cases call
   `fa04a_check::reader_problems`). H29's expected file and FA-04's catalogue, template and data tests follow 0.41.0.
4. `p3_data_reference.py` (0.41.0: the four fields in 11.3's order, content hash), `p3_report_reference.py` (v21: the
   header, `[orders]` with `fought`, 3.2's pins in the summary floor, the four stats; the order parts can call
   `fa_04_orders_reference`'s `orders_block`, `stats_of_tables`, `summary_pins` with `use_041()`),
   `p4_browser_reference.py` (the new causes and roles through the generic detail; probably no change),
   `p4_markers_reference.py` (serves the report at v21). Not done here.
5. Check-world on the C++ worlds: `UNMAPPED_FA03_KEEP_WORLDS=<dir>`, then
   `fa_04_orders_reference.py check-world DB --tuning NAME --replay` (0 differences on shipped 0-19 at 1024, 0-9 at
   512 and the fixture worlds, 14.3). Then re-record from the references, never from C++:
   - `fa-04a-orders.txt`: `fa_04_orders_reference.py golden-041 --inputs DIR --data game/data` (DIR: worlds of the
     nine cases' seeds and sizes; only their geography is read). Recorded here with `--data <root-041>`: the world
     cases must be re-run after calibration (10.2) changes the shipped fields.
   - `fa-04-orders.txt`: `fa_04_orders_reference.py --version 0.41.0 golden --inputs DIR --data game/data` (its
     vectors, kinds and template lines stay FA-04's, its world cases are 0.41.0's: reading T-A14). H29: `fa_04_h29_fixture.py` at 0.41.0 changes its expected file (v21 header, stats) and its
     catalogue (7.2): rerun it after switching (`f4.use_041()` before `build`) or retire H29's report case in favour
     of H30.
   - Every world golden through `fa_04a_serve.py` in place of `fa_04_serve.py`, as FA-04's part 2 did
     (`~/.cache/the-unmapped/out/fa-04-int2/gold1.sh` and `gold3.sh` are the command lists): `p3-01-data`,
     `p3-04-engine`, `p3-05-peoples`, `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`,
     `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`,
     `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`,
     `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`, `fa-04-orders` (all with orders, so battles move). Should not
     move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `p1-07-identity.txt`'s geography lines,
     the p1 goldens, `fa-01a-vassalage.txt` and `fa-03a-guilds.txt` (formula vectors). Then the world hashes after the
     cross-preset compare (validation's), with the twentieth hash case of 14.3.
6. Version gates as at every stage: 0.41.0 in the adapters' `GENERATOR_SPEC`, report header v21 in the tests and the
   expected files of H22 to H29, the 13 + 4 order stats closing `[stats]` (offsets from the end +4).

## Readings (for the lead)

- **T-A1 (1.2 item 2)** "created in an earlier step": the faction entry's step serial below the battle's; an order
  founded in T4 of the battle's year gives no term.
- **T-A2 (1.2 item 3)** "standing and owned by c": standing only (visibility not read), as the text.
- **T-A3 (1.2)** `standing(M) = 1` is the figure's status 1; M(o, Y) the order's living master as built.
- **T-A4 (1.6)** A record's `war` is the battle's smallest `war_declared` cause; the loser's records carry `decisive`
  0; records are appended after the battle event is written (its id is known).
- **T-A5 (3.6)** Attempts 0 to 15 accept the first attempt whose name passes the registry, the name filter and the
  repeat test and whose emblem no earlier order (any state) holds. When none does, the built procedure runs on
  attempts 16 to 31 only (keys t = 16 .. 31): the first acceptable attempt, else the " of " / " at " place fallbacks
  over those attempts, else the numerals, else the fatal message. 3.6 says "attempts 16 .. 31 run without that test
  (the built loop)" and does not say whether the fallbacks read attempts 0 to 15 too; the reference says no.
- **T-A6 (3.4)** Applies to 6.1's exile and 6.2's rebuild only (FA-04 5.2), not to 5.1's founding places. A
  neighbour is a `region_border` pair; only a war's two principals count (a joined row does not expose a town).
- **T-A7 (4)** `apply_realm_ends` runs the whole `endings` (as the reference's, which includes the temple sweep of
  P5-11 6.13). Its `drop_next_` drops the ended realms' regard pairs at the pantheon's next step, which is the T4 of
  the same year when a T3 deed applied them (one step earlier than before the fix); a deed of the regard log for the
  fallen realm read after the drop is not re-dropped (it cannot act: candidates must be alive).
- **T-A8 (3.7)** `vacancy` reads the 140's cause as built (the old master's death event, else its latest `exiled`,
  else the 136): the kind of that cause decides.
- **T-A9 (14.2 item 14)** P3-04 16.3's resume restarts from a chronology world only, so a record of 1.6 cannot straddle
  a resume point; the test compares the resumed world with the generated one on worlds whose battles cite orders.
- **T-A10 (11)** The new conditions of O7, O8, O9, O11 use FA-04's messages for those rows and run in FA-04's order;
  O8 also refuses a second 137 of a battle side; O14 comes after O13, with the prefix of the event row
  (`corrupt table 'event': row <b>: `). O9 on a fixture's fourteen-column settlement row uses the derived ending.
- **T-A11 (6 item 2)** "seat in force at the battle": origin event below the battle's id and no ending event below
  it.
- **T-A12 (14.2 items 2 to 6, 10)** The unit tests of the term list, the 137 rule and the pantheon fix need test
  seams the spec does not name (a hand-made conflict or pantheon state). Covered instead by the vectors (arithmetic),
  the rows checks on generated worlds, the witness world of 4 (artifacts-small-a seed 1 at 512), and the reference's
  whole-world replay, which compares every history table; the C++ cases say "not testable" where a seam is missing.
- **T-A13 (2)** A group skipped for the quiet budget is still read (`parts_seen_` passes it), so its 137 is lost; and
  the battles after the last T4 or Q4 pass (E - 1's T6 does not run step 5) never get a 137.
- **T-A14 (14.3)** `fa-04-orders.txt` at 0.41.0: its vectors, kinds and template lines stay FA-04's (FA-04's
  formulas, checked by `fa_04_checks.hpp`'s `fa04_f`, unchanged; as FA-03a's R-T10); its fixture lines and world
  cases follow the version run. The new vectors are in `fa-04a-orders.txt`.
- **T-A15 (H30)** H28's realms have one living hero (f247 of c9), so the four 140s all name f247 (the first with
  former f254, the others with former f247 = figure). A C++ reader that refuses a figure master of two orders, or a
  140 whose `former` is its `figure`, would need the fixture changed; the spec's O11 refuses neither. H30's battle
  cites the war e1921, which ended in 6130 (rows only, as H29's era).
- **T-A16 (10.1 OB4)** In the reference's sample the sides with a term won 42% (orders-small seed 1) and 46% (seed 4),
  below the 52% to 65% expected: an order near its seat fights mostly where its realm defends. Reported for the
  calibration agent; not a test failure.

## Spec ambiguities not settled by a reading

- 3.3's 138 template drops "to ruin" from `how` 0 and adds the `ruin` clause: with `how` 0 and `ruin` 0 (impossible
  unless a standing town is "ruined") the sentence would read "lost X, and ..."; no rule produces it.
- 14.2 item 2 lists "exiled" among the master conditions of 1.2: read as a master of status 2 (exiled) giving no
  master term (status must be 1).
