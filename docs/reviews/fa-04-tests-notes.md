# FA-04 tests: notes of the test writer

Spec: `docs/specs/fa-04-knightly-orders.md` r1 (approved by the lead with every recommendation of 25 and the readings
O-R1 to O-R13 of 24 as written). Written from the spec alone on branch `fa/04-tests` (generator 0.38.0 in the tree),
without the engineer's branch. Everything that needs 0.39.0 waits behind `UNMAPPED_FA04_API` in
`worldgen/tests/history/fa_04_api.hpp`; the formula vectors, the golden file's fixed lines and the fixture contents run
now.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/reference/fa_04_orders_reference.py` | The reference: constants of 11.1, 12.1, 12.2 (and reading R-T4's templates), the tuning of 11.3 with its data checks, 11.4 and 11.5, the fixtures (`fixtures`), the pure rules (windows, great war, fate of 6.1, host of 6.3, seat places of 5.1 and 5.2, col cell, names of 4.6, pins of 12.2), `Orders` (the subsystem of 3 to 9 in the Python chain, installed after the guilds), the rows checks O1 to O13 (`reader_problems`), the invariants of 16 on rows (`violations`), the draw-level checks of 153, 156, 157 and 158 (`draw_problems`), the stats of 14.1 item 7, the `[orders]` block, the realm `orders:` line and the seat's `[sites]` head, the formula vectors and the golden file. Commands: `self-test` (44 checks), `fixtures`, `check-world DB [--tuning NAME] [--replay] [--data ROOT]`, `selfcheck DB --tuning NAME [--data ROOT]`, `i0 DB` (16 item 14 against a 0.38.0 world), `root-039 SRC DST`, `golden [PATH] --inputs DIR`, `vectors NAME`. |
| `worldgen/tests/reference/fa_04_serve.py` | `use_039()` / `use_orders_chain()`: the 0.38.0 chain plus the catalogue rows 136 to 141, the orders installed on every history run (`attach_orders`, `ORDER_OVERRIDE`), the faction rows with orders, the deed `order` in P5-06's deed table, the passes' col cells on the history inputs. `fa_04_serve.py MODULE ARGS` runs an older reference at 0.39.0; `self-test`. |
| `worldgen/tests/reference/fa_04_h29_fixture.py` | Writes H29 (`h29-v20.toml`, `.expected.txt`) from H28 with an order era (reading R-T13). |
| `worldgen/tests/reference/p3_conflict_reference.py` (amended) | `World` installs `fa_04_orders_reference.Orders` after the guilds when the run's data carry order data, and runs it in T4, T6 and Q4 after the guilds. |
| `worldgen/tests/reference/p3_peoples_reference.py` (amended) | `catalogue_kinds()` knows the 141-kind catalogue. |
| `worldgen/tests/reference/p3_data_reference.py` (amended) | `strip_039`: a 0.39.0 root is read without its order items (the orders reference reads them itself). |
| `worldgen/tests/reference/fa_03_guilds_reference.py`, `worldgen/tests/history/fa_03_checks.hpp` (amended) | 13.2's amendments: G3 allows faction kind 3; G4 to G6 and FA-03's invariants see the guilds' chapter rows only (`chapters()`). No change on a 0.38.0 world. |
| `worldgen/tests/golden/fa-04-orders.txt` | 14 formula vectors (count and SHA-256), the streams, kinds, salience and template lines, the fixture hashes, and nine world cases from the whole-world replay (20): orders-small 0-4, orders-forced 0, zero 0 at 512, shipped 0 and 1 at 1024 (table hashes and the stats). |
| `worldgen/tests/data/orders/*.toml` | The fixture tunings of 11.3 as edits over the shipped `history.orders`. |
| `worldgen/tests/data/history-report/h29-v20.*` | H29 and its expected lines. |
| `worldgen/tests/history/fa_04_api.hpp`, `fa_04_api_impl.hpp` | Adapter and switch: constants, catalogue rows, templates, tuning, data of 11.5, fixtures, contents, generated worlds (tags `fa04-*`), the integration functions. |
| `worldgen/tests/history/fa_04_checks.hpp` | `fa04_f`: the vectors' port (line for line); `fa04_check`: O1 to O13, the invariants, the draw checks, the stats, `exile_over_cap`. |
| `worldgen/tests/history/fa_04_property_common.hpp` | One world's checks, paths, golden stats, table comparison. |
| `history_orders_data_test.cpp` | 19.2 items 1 and 11: fields, records, every data check's message, culture fields, shipped lists, catalogue rows and template structure, fixtures (their contents run now). |
| `history_orders_reader_test.cpp` | Item 12: O1 to O13 on corrupt copies of an orders-forced world, both readers equal to the port's first problem; schema 18 refused. |
| `history_orders_report_test.cpp` | Items 13, 14: H29's lines, pins and readers; timeline reads, words, browser group and faction block on a generated world. |
| `history_orders_unit_test.cpp` | Items 2 to 7 as arithmetic on hand values (run now); item 10's seams (integration). |
| `history_orders_golden_test.cpp` | The golden file's vectors, streams, kinds, salience, templates and fixtures (run now). |
| `history_orders_property_{a,b,c,d}_test.cpp` | Item 16: a orders-small 0-4 (golden stats), b orders-small 5-9, forced 0, zero 0 with I0, threads; c shipped 0-4 and the slow suite `orders-slow` (shipped 0-19 at 1024); d shipped 5-9, resume and the slow suite `orders-b-slow` (civs4 0-4, `--races goblin,orc` 0-4). |

CTest entries: `worldgen-tests-orders`, `-orders-unit`, `-orders-golden`, `-orders-property-a` to `-d`, `-slow-orders`,
`-slow-orders-b`. Nothing is added to an existing entry (10 item 4).

## What the reference was checked against

- I0 (16 item 14) on a real 0.38.0 world: `i0 w512-0.db` gives 0 differences in every history table (the orders with
  `zero` change nothing; the amended chain still equals the C++ 0.38.0 output).
- `selfcheck` (the 0.39.0 replay and every rows check on the replayed rows): 0 problems on seeds 0 to 4 at 512 with
  shipped, orders-small and orders-forced, and on the 1024 golden worlds; the FA-03 checks (amended) pass on the
  replayed orders-small worlds 1 and 4.
- `root-039` (a copy of game/data with 11.3 to 11.5 and 12.2's report rows) gives the same replay as game/data with
  the spec's values (seed 1, orders-small).
- Not yet against C++ output (none exists): `check-world --replay` on the engineer's worlds is the integration check.

## Readings

- **R-T1** A root without `history/orders.toml` (game/data at 0.38.0) is read with 11.3's shipped values and 11.5's
  culture forms, so the replay runs now; a 0.39.0 root is read as it is.
- **R-T2** 11.3 gives no message for a bound or a missing field; the reference writes `history.orders <field> <v> is
  outside <lo> to <hi>`; the C++ data test requires only a refusal naming the field.
- **R-T3** O1 to O13's message prefixes are FA-03 12.2's (`corrupt table 'faction': row <id>: `, `'relation': row
  (...)`, `'site': row <id>`, `'event': row <id>`); the C++ test compares the readers with the port.
- **R-T4 (O-R7)** The renderer of P3-04 8.4 refuses a placeholder inside a choice word (the Python renderer: "unclosed
  placeholder"). The reference uses O-R7's fallback: 136 `{charge?...|, sworn to |...|, sworn to guard }{god:all}
  {artifact:all}`, 138 `{outcome?, and was disbanded|, and raised a new seat at }{site:all}`, 139 `{outcome?kept its
  watch at its seat|went into exile with |was disbanded}{host:all}` (139's watch no longer names the seat: `{former}` is
  1-1 and cannot leave the choice). The C++ template test checks the structure (choice counts, placeholders) and reports
  a difference in words; the golden `template` lines hash these forms.
- **R-T5** The hero candidate (2.2 fit 1, 8) is the realm's living hero of role 4, not `FigureView::hero_of`'s answer,
  which gives the champion first (P5-08 PN5); O7 and O11 require role 4 for fit 1. Switch `HERO_ROLE_ONLY`.
- **R-T6** O6 "settlement that event's settlement" holds for a seat opened by a 136 only: a 138 or 139 names the former
  seat's town (12.1, 6.1, 6.2), and the seat it opens is in a town (5.2), so the check is `settlement != 0` there.
- **R-T7** Invariant 4 (caps, one order of a charge per realm) is judged at each founding (4.2): an exile (6.3) may give
  a host a third order or a second of one charge, which no rule forbids. The property tests print `exile_over_cap`.
- **R-T8** The record founding (4.4) chooses among realms with a reign (2.2: "a realm with no reign is skipped"); with
  w = 0 the seat is 5.1 ch 1 with no region (cap(c) when free, else the most populous free town); in T6 of E - 1 it runs
  whatever Y_close (with `close_permille` 1000, Y_close = E).
- **R-T9** 6.2's "an ending event older than the seat's origin event waits" compares the cause x (when not 0) with the
  seat's origin event; a cause 0 takes the order's latest event.
- **R-T10** 9.2: an owner with no faith closes the chapter with u's `owner_event`; when that is older than the row's
  opening the closing waits, possibly to E.
- **R-T11** "The former master's exiled (82)" is the latest 82 naming that figure as `figure`; an outlaw (status 2 by
  `bearer_corrupted`) has none, so the cause is the 136.
- **R-T12** A watching order's chapters stay to 9.2; 9.2 runs over every order not ended. Orders founded in a step
  take part in no rule in that step, also in T6 of E - 1 when E - 1 is a tick year (FA-03's practice).
- **R-T13** H29 is H28 with every order event in 9999 (H28 reaches E - 1): three orders are founded for realms that
  ended long before (c6, c7, c8) so that each 139 outcome appears, and seat losses cite old events. The rows are
  reader-valid, not a replayable history. No 140 (no living hero or champion besides f247) and no ruler recorded by the
  deed (every live realm of H28 has a recorded ruler): both are covered by generated worlds.
- **R-T14** The order line's `seat si<id>` is the seat held at E (or held last), the full level adding every seat.
- **R-T15** A realm with no order serving it but orders sworn to it prints `  orders: sworn to it: ...`.
- **R-T16** Seats are named with the order's founding culture's seat forms, also when rebuilt or in exile.
- **R-T17** A ruler recorded by `found_order` takes epithets at the end like any ruler; "no epithet" (3.4) is read as
  "the deed names no epithet of its own". The deed `order` is added to P5-06's deed table (no epithet rule uses it).
- **R-T18** The rules that need state (4.2's skips, 4.3's writes, 6 to 9) are tested on generated worlds (rows checks,
  draw checks) and by the whole-world replay, not by C++ unit cases on hand-made states: the spec gives no test seam.
- **R-T19** 19.2 item 10's seams have no test entry in the spec; `seam_problems` reports "not testable" until the
  engineer names one; the rows checks stand in.
- **R-T20** The 0.39.0 content hash of a root (meta) is not served by `fa_04_serve.py`; the replay tables do not hold
  it.
- **R-T21** `orders_at(year)` "not ended before it" includes an order whose ending year is the year asked.

## Spec problems found

1. **O6 against 6.1 and 6.2** (R-T6): a seat opened by a 138 or 139 cannot have "that event's settlement".
2. **Invariant 4 against 6.3** (R-T7): an exile can break "at most `realm_orders_max` orders serve one realm" and "no
   realm has two orders of one charge serving it"; seen in the replay (orders-small seed 1 at 512, c5 in 4217 to 4768).
3. **12.2 and the renderer** (R-T4): the nested roles of 136, 138, 139 do not parse; 137's `{master:all}` and 138's
   `{taker:all}` render glued to the word before ("against EskAldred", "to the enemythe Kark Horde": H29); 136 at a
   record founding prints both prefixes ("At the close of an age of wars, After the long war, Grark ..."); `{founder}
   of {civilization}{civilization:under}` repeats a ruling founder ("Grark of the Slatch Horde under Grark").
4. **Charge 2 (pass) is very rare**: no battle at a pass (kind 23, or 71 or 85 with `pass`) in seeds 0 to 9 at 512 and
   0, 1 at 1024, and 2 in 4 earlier validation worlds; OR5's 10% for pass orders and the orders-small claim "every charge
   in a 512 world" (11.3) look out of reach (calibration's and validation's call).
5. **Heroes as founders**: no fit 1 in 15 replayed 512 worlds (heroes rare at 512); OR3 is a calibration matter.
6. **O11 "alive at its year"** is read on the figure's `died` (NULL or >= year).
7. 14.1 item 3 leaves the line's form open when only `sworn to it:` exists (R-T15).

## API names the adapter expects (fa_04_api_impl.hpp and the data paths)

- `game/data/history/orders.toml` with `[history.orders]` and the fields of 11.3 (records inline:
  `found_permille = { border = .., pass = .., holy = .., horror = .., relic = .. }`, `founders = { relic = [..], .. }`,
  `fate = { watch = .., exile = .., end = .. }`), culture lines `order_forms`, `order_holy_forms`, `order_seat_forms`.
- `worldgen::history::Timeline::orders_at`, `order_charge_of`, `order_seat_at`, `order_serves_at`, `order_master_at`,
  `order_chapters_at`, `orders_in` (14.2); `worldgen::history::order_charge_word`, `order_state_word` (assumed in
  `timeline.hpp`).
- `worldgen::inspect::BrowserIndex::faction_block(const LoadedHistory&, std::int64_t)` returning lines with `.text`.
- `fa01api::impl::Config::orders` (the test stage wiring, as `guilds`) for `world_without_orders` (I0).
- `hrtest::fixture_names()` gains `"h29-v20"`.
- Readers: `order_tables_problem` behind both readers (13.2) with the messages of R-T3; `world schema version 18, this
  build reads 19`.

## Not covered, and why

- Markers (19.2 item 15: glyph 26, the town corner, the draw order) and the viewer: not in this brief (part B/F).
- `p4_timeline_reference.py`, `p4_browser_reference.py`, `p4_markers_reference.py`, `p3_report_reference.py` v20 and
  the P5-08 and FA-02 references' "kind 1 only" (19.3's list): not changed; the report's v20 text is checked through
  H29's expected lines from this reference's block functions.
- The golden world cases use the spec's interim values (*to calibrate*); after calibration of 17.4 they must be
  re-recorded by the reference (`golden --inputs DIR --data game/data`).
- OR targets, census and variants (17): validation's.
