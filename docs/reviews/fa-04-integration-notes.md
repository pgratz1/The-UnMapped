# FA-04 integration notes (part 1)

Branch `fa/04-knightly-orders`, 2026-12-07. Merged `fa/04-impl` (519f1421, generator 0.39.0, schema 19, report v20)
and `fa/04-tests` (db7dac53) with merge commits; no conflicts. Spec `docs/specs/fa-04-knightly-orders.md` r1.

## Lead rulings applied

- **L-O1** Kind 136's role 6 is `guarded` (the value keeps `charge`). The C++ already used it; the reference's
  catalogue row and participants, its O3 check, the C++ port `fa_04_checks.hpp` (O3), the adapter's catalogue row and
  the H29 fixture script now read and write `guarded`. Before the fix the reference's O3 refused every horror order of
  a C++ world (orders-small seed 2, orders-forced seed 0).
- **L-O2** O6's settlement rule for a 136-opened seat only: both sides already did so (I-7, R-T6).
- **L-O3** Caps judged at a founding only: both sides already did so (R-T7; the property files print
  `exile_over_cap`).
- **L-O4** Templates 136 to 139, in `game/data/history/report.toml`, both fixture roots, the reference
  (`TEMPLATES_O_R7`) and the adapter (`fa04api::templates()`):
  - 136 `{record?At the close of an age of wars, |}{charge?||where its people had held the pass, |hallowed by the
    favour of its god, |above the sealed deep, |to keep a treasure of the realm, }{founder} of {civilization} founded
    {order}{charge?|, sworn to the realm|, sworn to hold the pass|, sworn to |, sworn to keep the horror bound|, sworn
    to guard }{god:all}{artifact:all}{foe:against}, {telling?with its seat at|raising its hall at|and raised} {site}.`
    A record founding is always of charge 1, so "after the long war" could not stand beside "At the close of an age
    of wars"; the border opener is dropped and the war is named by its foe (`, sworn to the realm against the
    Kingdom of Edod`). The other openers are lower case (the renderer capitalises a sentence's first letter);
    `{civilization:under}` is dropped (it repeated a ruling founder).
  - 137 `... against {enemy}{master:under}{at_seat?...}` (the engineer's form: " under <master>").
  - 138 the engineer's form without `{taker:all}` (the taker stays a participant).
  - 139 `When {civilization} fell, {order} {outcome?kept its watch at|left|was disbanded at} {former}{outcome?| for
    exile with |}{host:all}.` (the engineer's form; the watch names the seat).
  - The test placeholders follow (137 `{master:under}`, 138 without `taker`, 139 with `{former}`); H29's expected
    lines were rewritten by `fa_04_h29_fixture.py`.
- **L-O5** The reference's pass seat uses `height_cell` only (`PASS_COL_CELL = False`); the C++ already did.
- **L-O6** The hero is `realm_hero` (role 4): both sides already did so (I-3, R-T5).
- **L-O7** Kind 136 joins the V13 deed list: `figures.cpp` (a ruler whose `start_event` is a 136 dies citing its
  realm's founding), `artifact_checks.cpp` (V13 refuses a death citing a 136), `fa_01_vassalage_reference.py`
  (`DEED_KINDS_V13`), `p5_06_figures_reference.py` (`F3_DEED_KEYS`) and `fa_01_checks.hpp` (`is_deed_v13`).
- **L-O8** A ruler founder's reign must have begun by the founding year: the C++ did (I-22); the reference now
  checks `lines[c]["s"] <= year` for the founder and for the record founding's candidates. O4, O8, O11 compare event
  ids and the chapter counts exclude orders on both sides; the relation check admits `b_type` 10 (C++ D-6).

## Readings (who departed, spec section)

1. **The record founding's realm (4.4, 2.2).** The C++ chose the most populous realm and waited when it had no begun
   reign (I-5); the reference chose among realms with a reign (R-T8). 2.2 says "a realm with no reign is skipped",
   and a record founding that happens tells more than one that waits. **C++ changed** (`record_founding`: realms
   without a begun reign are no candidates).
2. **The record founding's seat with no war (4.4, 5.1).** The C++ stopped at cap(c) when w = 0; the reference ran 5.1
   ch 1's whole chain (cap(c) when free, else the most populous free town). 4.4 says "the seat by 5.1 for ch 1".
   **C++ changed** (`seat_place`).
3. **`Timeline::orders_at` at the ending year (14.2).** The C++ used `Y < ended_year` (I-14); the spec's line says
   "not ended before it" (R-T21). **C++ changed**: an order is listed in its ending year.
4. **The `[sites]` seat line (14.1 item 4).** The report's site lines are indented two spaces; the H29 test looked
   for the line without its indent. **The test was wrong**; it now expects the block's indent.
5. **The border opener (12.2 under L-O4).** See L-O4: "After the long war" is gone; the foe is named. Words are taste;
   the critic reads them.
6. **Glyph 26 (14.4, I-10).** The reference's markers rule now has `--version 0.39.0` with the engineer's reading
   of the shield; a new unit case (19.2 item 15) checks the grid against it, the town corner (+7, +7), the wild cell,
   a seat drawn over a guild house and an artifact over a seat.

## Done in part 1

- Adapter: `UNMAPPED_FA04_API` defined; `fa01api::impl::Config::orders` installs `OrdersSubsystem` as
  `stages/history.cpp` does; `hrtest::fixture_names()` lists `h29-v20`.
- `fa-04-orders.txt` re-recorded with `fa_04_orders_reference.py golden --inputs DIR` (geographies generated by the
  merged `worldgen-cli`, histories replayed by the reference; the template lines from L-O4). No case is PENDING.
- Whole-world replay, `check-world --tuning <t> --replay`: 0 differences and 0 problems on default seeds 0 to 9 at
  512 and 0 to 4 at 1024, on `orders-small` seeds 0 to 4, `orders-forced` 0 and `zero` 0 at 512 (one round; the
  only problems were L-O1's O3 refusals, found by the rows checks, not the replay).
- References: `p4_markers_reference.py` learns 0.39.0 (glyph 26, kind 9 sites at (+7, +7) or their own cell, drawn
  after the guild houses); `fa_04_orders_reference.py root-039` copies a root that already holds `orders.toml`
  unchanged (`fa_04_serve.py self-test` passes). Not done, as no FA-04 test needs them: `p3_report_reference.py`
  v20, `p4_timeline_reference.py`, `p4_browser_reference.py` and the markers golden at 0.39.0 (part 2, with the
  older goldens; the markers reference serves the report at the 0.38.0 reference's text).
- FA-04 entries on `linux-gcc-release`: `worldgen-tests-orders`, `-orders-unit`, `-orders-golden`,
  `-orders-property-a` to `-d`, `-orders-engineer` and both partition checks pass. The seams test of 19.2 item 10
  still reports "not testable" (R-T19).
- Determinism lint: 0 findings.

## Entries failing only because the older goldens and world-hash files are stale

Full `ctest --preset linux-gcc-release` (default entries, 117): 74 pass, 43 fail; the slow entries `-slow-orders` and
`-slow-orders-b` pass. Every failure was read in a rerun with `--output-on-failure`; none points at an FA-04 rule.
They fall in four groups, all for part 2 (none re-recorded here):

1. **Golden values and world hashes at 0.38.0** (table hashes, report hashes, chronicle sentences, stats, browser and
   timeline dumps, `p0`/`p1`/`p3-worlds` lines): `worldgen-tests-climate`, `-biomes`, `-resources`, `-regions`,
   `-engine-worlds`, `-peoples`, `-conflict`, `-conflict-worlds`, `-balance`, `-history-report`, `-timeline`,
   `-renaming`, `-monsters`, `-markers` (glyph 26 moves `p4-04-markers.txt`), `-browser`, `-relations-golden`,
   `-relations`, `-figures`, `-depths-golden`, `-depths`, `-pantheon`, `-artifacts-golden`, `-guilds-golden`,
   `-engineer-b`, `-engineer-c`, `-other`; `worldgen-cli-tests-passes-climate`, `-biomes`, `-resources-generate`,
   `-regions`, `-chronology`, `-engine`, `-conflict`, `-other` (schema 18 against 19 in the refusal text too).
2. **Version and format gates**: the catalogue count (`cat.kinds.size() == 135`, now 141), the report header
   (`# worldgen history v19`) and its block list (`[orders]` after `[guilds]`): `-engine`, `-engine-r12`,
   `-chronology-property`, `-history-report`, `-artifacts`, `-artifacts-reader`, `-alliances`.
3. **Older hand-made data roots without the new required definition** (`missing definition 'history.orders'`, and
   `report_events` refusing a report table without rows for kinds 136 to 141), so the error-count tests see one or
   two more errors: `-engine` (the 16.2 item 16 cases), `-engineer-a` (`data_history_kinds_test.cpp`),
   `-peoples` (`history_peoples_data_test.cpp`), `-alliances` (`history_alliances_data_test.cpp`),
   `worldgen-cli-tests-history-settings`.
4. **Older test-side stage wirings without `OrdersSubsystem`**, whose I0 cases compare a zero tuning with a
   configuration that leaves a subsystem out: `-alliances-property` (P5-04 7.14), `-relations-golden` and
   `-monsters` (their with/without comparisons). The FA-01 wiring (`fa_01_api_impl.hpp`) already installs the
   orders.

## Open for the lead

- The readings above (1 to 3 change C++ behaviour the spec left to a reading; 5 changes words).
- Spec text to correct in the as-built revision: D-1 to D-6 and the rulings L-O1 to L-O8.

## Part 1b (hunt charge)

Merged `fa/04-impl` (3f39a53d: the sixth charge, 6 `hunt`, in the C++ and `game/data`) and `fa/04-tests` (33cdbfb6:
the reference, the port, the tests, the fixtures and the golden) into this branch with merge commits; no conflicts
(the two branches touch disjoint files). Lead rulings: H-1 to H-3 accepted as the engineer wrote them (the reference's
R-T23 reads the same: the slayer must be alive and still `realm_hero(c)` or `champion_of(c)` at the founding pass;
role `monster` is appended last, seq 9); L-O9 (below).

### Fixes by side

- **Fixture data roots** (data): `worldgen/tests/data/geo/history/orders.toml` and `report.toml`, and the same two
  files of `geo-small`, are now copies of `game/data`'s. Every other `history/*.toml` of both roots is byte-identical
  to the shipped file, so the roots are meant to mirror it; their `orders.toml` still held r1's interim values (border
  120 ...) without the `hunt` fields, and their 136 template lacked the seventh `charge` words and `{monster:all}`.
  The fixture tunings `orders-small` and `orders-forced` and the tuning strings of `fa_04_api.hpp` and
  `history_orders_data_test.cpp` already held `hunt` (test writer, R-T22).
- **L-O9, reference** (`fa_04_orders_reference.py`, `realm_orders_line`): an order serving an ended realm in its last
  year is no longer listed again after `sworn to it:`. The C++ (`realm_orders_line` in `history_report.cpp`) already
  left serving orders out of the sworn list, so the double listing was the reference's reading of 14.1 item 3
  (R-T27), not the spec's text alone: "the orders ... sworn to it that serve elsewhere or keep watch" is read at the
  same year as the serving list. The self-test case "14.1 item 3 sworn to it: charge 6" now expects the single
  listing. No fixture and no golden world held such a line, so H29 and `fa-04-orders.txt` do not change for it.
- **Reading B-1, test** (`history_orders_property_d_test.cpp`, suite `orders-b-slow`): the civs4 and `--races
  goblin,orc` worlds at 1024 are no longer held to the order-event budget of 16 item 13. The spec binds the budget to
  "any default world (shipped tuning only, as FA-03 L-G6)"; civs4 seed 4 at 1024 has 169 order events (123 of them
  `order_fought`, no hunt order), and a world with four realms a race is not a default world. Both are still checked
  against every reader check and invariant, and print their counts. **For the lead**: if the budget is meant to hold
  at civs4 too, this is a calibration miss (the calibrated `found_permille` with more realms), not an integration one;
  restore `true` in the two calls and tune in part 2. The shipped default worlds stay under the budget (OR7 max 113).

### Checks

- `fa_04_orders_reference.py self-test`: 66 checks, 0 failures (after L-O9).
- `check-world --tuning <t> --replay` on worlds generated by the merged `worldgen-cli` (the fixture tunings applied to
  a copy of `game/data` by replacing the fixture's keys in `history/orders.toml`): **0 differences and 0 problems** on
  shipped seeds 0 to 9 at 512 and 0 to 4 at 1024, `orders-small` 0 to 4, `orders-forced` 0 to 2 and `zero` 0 at 512,
  in one round (24 worlds). Hunt orders in 8 of them, among them `orders-forced` 0 and shipped 0 and 1 at 1024.
  No difference had to be traced: the two sides agree on the hunt charge as written.
- `fa-04-orders.txt` re-recorded with `golden --inputs <those worlds> --data game/data`: byte-identical to the test
  writer's file (recorded from `root-039`), which confirms R-T24. H29 re-written by `fa_04_h29_fixture.py`: unchanged.
- `linux-gcc-release`: `worldgen-tests-orders`, `-orders-unit`, `-orders-golden`, `-orders-property-a` to `-d`,
  `-orders-engineer`, both partition checks, `-slow-orders` and `-slow-orders-b` pass (the last after B-1).
- Determinism lint and its self-test: 0 findings.

### Readings for the lead

1. B-1 above (the budget at civs4).
2. Spec 11.3 item: `founders.hunt` has no count message for three words; a third distinct word can only be `ruler`,
   which `orders_founder` refuses, so both sides give that message (test writer's ambiguity 2; agreed).
3. L-O9's text for the as-built revision of 14.1 item 3: "the orders of charge 1 or 6 sworn to it that, at the same
   year, neither serve it nor have ended".
