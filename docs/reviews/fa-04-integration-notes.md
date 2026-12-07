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

## Part 2: older tests and goldens at 0.39.0, calibrated data (2026-12-07)

Generator 0.39.0 at the calibrated data of 9672020a (`found_permille` border 250, hunt 1000). Scripts and logs:
`~/.cache/the-unmapped/out/fa-04-int2/` (`gen.sh`, `inputs.sh`, `cmp.sh`, `gold1.sh`, `gold3.sh`, `replay.sh`,
`round.sh`, `slow.sh`, `logs/`, `rlog1/`). The procedure of FA-03a's part 2, one version on: the older references run
through `fa_04_serve.py` (orders on), nothing copied from C++ output.

### Whole-world replay and report comparison

- `fa_04_orders_reference.py check-world --tuning shipped --replay` on worlds generated by the merged `worldgen-cli`
  on game/data: **0 differences and 0 problems** on default seeds 0 to 9 at 512 and 0 to 9 at 1024 (15 to 130 s a
  world). Hunt orders in seeds 0 and 4 at 512.
- The 13 report inputs (`p3_report_reference.py --version 0.39.0 build-inputs` from the C++ worlds) equal the C++
  worlds table for table, and the C++ report equals the reference's at both levels on all 13 (after the fixes below).

### References brought to 0.39.0

- `p3_data_reference.py`: `use_version("0.39.0")` (`KINDS_039`: `history.orders` in 11.3's field order, the culture
  fields `order_forms`, `order_holy_forms`, `order_seat_forms`, optional, absent = []), `content_hash_039`,
  `CURRENT` 0.39.0; `strip_039` only below 0.39.0. Its content hash of game/data equals the C++ meta
  (`d399006a...`). `fa_03_serve.content_hash_on` gives it when `fa_04_serve` is on.
- `p3_report_reference.py`: v20 (`use_version("0.39.0")`, the default): header, `[orders]` after `[guilds]`, the
  realm `orders:` line after `guilds:`, the seat site head and ending word 9 `taken`, the deed `founded fa<id>
  <name>` of a ruler founder (fit 0) after the corruptions and before a casting out, 137/140/141 not summary
  candidates, P_O after the guild pins, the milestone roles (136 civilization; 139 host when outcome 1), the 13 order
  stats, schema 19, fixture `h29-v20`. The blocks come from `fa_04_orders_reference.py` (`realm_orders` split out of
  `realm_orders_line` for the browser).
- `p4_timeline_reference.py`: reads `faction`; the dump D(Y) gains `order <o> <seat> <serves> <master>` and `ochapter
  <o> <u> <since>` (14.2), and `timeline_support.hpp` writes the same lines from the `Timeline` reads.
- `p4_browser_reference.py --version 0.39.0` (default): kinds 136 to 141 in `factions`, orders in the search after the
  guilds, the `orders:` line with tagged segments.
- `p4_markers_reference.py --version 0.39.0` serves the report at v20.
- `fa_04_serve.py`: one module state when run as a script (`__main__` imports `fa_04_serve`; before, a served
  reference that imported it by name saw `ON` false), and `SERVING`; `fa_03_guilds_reference.run_named` runs the
  0.39.0 chain when served (`use_orders_chain`), so `fa-03-guilds.txt` is recorded on order worlds.
- `fa_04_orders_reference.py` and `fa_04_api.hpp`: the shipped `found_permille` constants follow the calibration
  (border 250, hunt 1000).

### Reference fixes (found by the comparison)

- The figure deed printed `founded <name> (fa<id>)`; 14.1 item 5 says `founded fa<id> <name>`. **The reference was
  wrong.**
- `chapters at E <k>: ...` (14.1 item 2): the C++ names the owner of each open chapter in settlement order (a realm
  with two chapters twice); the reference named the distinct owners ascending. The spec says neither. **Reading for
  the lead**; the reference now follows the C++.
- `p5_11_artifacts_reference.py` (check of moves, used by the P5-11a and P5-11b goldens): an absorption (kind 127)
  is M11 by the overlord (FA-01 6.4) and the simulation already moved artifacts on it, but the check's move table and
  quiet-move rule did not know the kind (a stale check since FA-01; seed 7 of the stress golden now has one).

### C++ defect fixed (a plain departure)

- The `[pantheon]` god line `; cult fa<id> <name>` took the last faction of the god of any kind, so a holy order
  sworn to the god was printed as its cult (civs4 seeds 0, 3, 7, 12, hist-dense). P5-08 10 item 2 names the cult,
  and 19.3 says the references count kind 1 only. `cult_of_god` in `history_report.cpp` now takes kind 1 only
  (report text only, no world byte).

### Re-recorded (from the references, on order worlds)

`p3-01-data` (game/data and geo `d399006a...`, geo-small `9fa9846a...`), `p3-04-engine`, `p3-05-peoples`,
`p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`,
`p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`,
`p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds` and
`fa-04-orders` (calibrated). Unchanged on re-run: `p3-03-chronology`, `fa-01a-vassalage`, `fa-03a-guilds`
(`golden-038`), H29 (`fa_04_h29_fixture.py`), the order fixture tunings (`fixtures`). The h12-v3 claim-note hashes
of `history_report_v3_test.cpp` come from the reference (`fixture h12-v3` at `--version 0.39.0`, the test's SQL,
`report`; the same steps at 0.38.0 reproduce the old values). Command lines: `gold1.sh`, `gold3.sh`.

### Data roots (orders on or off)

- `worldgen/tests/data/geo` and `geo-small`: `history/orders.toml` is again a copy of game/data's (calibration round
  2 had not reached them). **On**: they mirror the shipped data.
- The in-memory listing `p3_01_history_data.hpp`: `ORDERS_TOML` (game/data's), the six report rows of 136 to 141,
  the cultures' three order form lines and the naming field list; `add_order_files()`. **On**: it mirrors game/data
  (its listing hash is p3-01's game/data value).
- The hand-made roots of `data_history_kinds_test.cpp` and `data_history_settings_test.cpp` (built from the listing
  pieces) gain `add_order_files()`. **On**: the shipped tuning, as for guilds; their purpose is a data error elsewhere.
- The shared zero tuning `p503api::figures_zero_of` (I0 of P5-02, P5-03, P5-04, P5-06 and the engineer tests):
  `history.orders.enabled` 0. **Off**: the configurations "without" a subsystem install no orders (as for guilds).
- `ConflictConfig` (`p3_06_conflict_support.hpp`) installs `OrdersSubsystem` after the guilds in the full
  configuration, as `stages/history.cpp` does.

### Version gates and mechanical updates

Generator 0.39.0 in the version checks and the older adapters' `GENERATOR_SPEC` (FA-01's and FA-03's gates accept
0.39.0), schema 19 (and 20 as the version above this build), report header v20 (tests and the expected files of H22
to H28), 141 kinds (`KINDS_SPEC` of P5-04a and P5-11b), 158 streams (offsets from the end +6), 13 order stats
closing `[stats]` (offsets from the end +13), the history ids with `orders` (15), `[orders]` in the heading lists,
the test kind of the engine state test 142 (was 136), kind 142 as the missing kind of the reader tests, site kind 10
as the bad site kind (9 is a seat), the culture naming record of 27 fields with the three order fields optional,
kinds 136 to 141 in the browser's group table, the seat fill (80, 110, 170) among the marker colours, the
`found_permille` hunt shipped value 1000 in `history_orders_unit_test.cpp`.

### Witnesses changed

- `fa_04_engineer_test.cpp` "a hunt founding": seeds 1 to 3 at 512 hold no hunt order after calibration round 2; now
  seeds 0 and 4, the default 512 seeds with one (the replay logs).
- `history_relations_unit_test.cpp` (P5-03 24.3): `standing_changed` happens again among the golden seeds, so it is
  back in the expected set (FA-03 part 3 had left it out).

### Expectations loosened

- `artifacts-h21.toml`: the promised path `maker 2` (a ruler's commission) no longer happens on seed 17, which H21
  fixes; `maker 2` stays covered by seven other cases of `p5-11-artifacts.txt` (as FA-02 part 2 dropped "claim cited").
- FA-01a 3.3's openers check `In bowing, ` and `Still bitter at its submission, ` without the following `the `: the
  vassal of the sample world is now `Clan Durgarin`, named without an article.
- `p3_06_conflict_support.hpp` (no open relation row names an ended realm): a `sworn` row is exempt, since 13.1 keeps
  it open at E while the order keeps watch or is in exile.

### Left

- The world-hash files: `worldgen-cli-tests-other` (`cli_golden_test.cpp`, `cli_p1_generate_test.cpp` against
  `p0-worlds.txt`) and `world-hashes.sh expect`, for validation.
- The no-data world hashes of `db_determinism_test.cpp` (the five `empty-*` cases) and `stages_pipeline_test.cpp`
  (lines 496 and 509) fail in `worldgen-tests-other`: earlier parts took them from the C++ (meta
  `generator_version` and schema), which this part was not allowed to do; they belong with the world-hash files
  (C++ values: empty-phrase `633fe28a...`, empty-seed-0 `03bf32f2...`, empty-seed-1 `1de06ec3...`, empty-seed-42
  `5df61a07...`, empty-seed-max `ff48b06c...`, the test pattern of line 509 `58ba1aa0...`).
- **Defect for the lead** (pantheon, both sides agree, so not FA-04's): `worldgen-tests-artifacts-p511a-property-a`,
  P5-08 invariant 8 on artifacts-small-a seed 1 at 512: cult fa12 ends in 3030 with ending 2 and the realm's
  conquest e930, but its temples si44 and si47 end in 3031 with code 8 by the suppression e937. The step of 3031
  closes the c6 `cult_in` row by the suppression first and then applies the realm's end of e930 (its `cult_in` rows
  carry until 3031 with event 930), so the cult ends "its realms fell" dated 3030 after its temples were already
  suppressed in 3031. P5-08 6 (a realm's end) says the temples end with code 7 and that event. Reproduce: the
  test, or `p5_11a_followups_reference` world case `artifacts-small-a-1-512` through `fa_04_serve.py`.
- **Stale check, both sides** (`worldgen-tests-slow-alliances`, P5-04a 16 item 13 on civs4 seed 6 at 1024): `4.2:
  e3078 motive 1 against f2 700`. The refusal's ally c6 has the war row of c24's declaration (closed by e3082, after
  the refusal's id) and the row of c28's `vassal_joined_war` against it; the check counts busy wars from the rows
  open at the event id, while the rule (C++ and the reference's simulation, which agree: the replay finds no
  difference) counts the wars open in the conflict state when the call is judged. `p5_04_alliances_reference.py
  check-world` flags the same event (and its reader check still refuses site kinds above 4). Left for the lead: the
  check (`p5_04a_checks.hpp` `open_wars_at`, the reference's) should read the state, not loosened here.

### Results

| Check | Result |
| --- | --- |
| `ctest --preset linux-gcc-release` | 114 of 117 (four rounds); left: `worldgen-cli-tests-other` (`p0-worlds.txt`), `worldgen-tests-other` (the no-data world hashes), `worldgen-tests-artifacts-p511a-property-a` (the pantheon defect above) |
| `ctest --preset linux-gcc-release-slow` | 32 of 34 in the run, then `-slow-history-report` passes after its witness; left: `-slow-alliances` (the stale check above). Slowest `-slow-relations` 852 s, `-slow-alliances` 772 s, `-slow-figures` 715 s |
| `check-world --tuning shipped --replay` | 0 differences, 0 problems: default seeds 0 to 9 at 512 and 0 to 9 at 1024 |
| report inputs (13) | equal to the C++ worlds table for table; C++ report equal to the reference's at both levels |
| `fa_04_serve.py self-test`, `fa_04_orders_reference.py self-test`, determinism lint | 0 failures, 66 checks 0 failures, 0 findings |

## Part 2c

The two checks left by part 2, fixed by the lead's rulings; no generator code and no golden file changed.

- **Busy count (P5-04a 16 item 13, civs4 seed 6 at 1024, e3078).** The difference was not one of timing within a step:
  at e3078 c6 had two open war rows, c24's declaration (e3044) and c28's `vassal_joined_war` against it (e3047), and
  the check counted both (f2 = 700) where conflict's `open_wars_of` counts one war (a joined record belongs to its
  joiner, here the vassal c28). The exact count is derivable from the tables, so `open_wars_at` in
  `p5_04a_checks.hpp` and `p5_04_alliances_reference.py` now counts a joined row only for its joiner: the `ally` of an
  `ally_joined_war` (as before), the `vassal` of a `vassal_joined_war` and the `overlord` of an `overlord_defended`.
  The reference's reader check accepts the site kinds of the world's schema (up to 9 at schema 19).
- **L-O10 (P5-08 invariant 8, artifacts-small-a seed 1 at 512, fa12 and si44, si47).** Invariant 8 exempts a temple
  ended with code 8 by a `cult_suppressed` of the same cult, after the cult's ending event and at most one year after
  the cult's ending year, when the cult ended by its realms' fall (`p5_08_checks.hpp`, `p5_08_pantheon_reference.py`;
  the only copies). Marked L-O10, to be removed in FA-04a with the pantheon's ordering fix.

Results: `worldgen-tests-artifacts-p511a-property-a` passes (268 s); `worldgen-tests-slow-alliances` passes
(1,314 s, run alongside the other); the served `p5_11a_followups_reference` run problems on artifacts-small-a seed 1
at 512: 0. The served `p5_04_alliances_reference.py check-world` on civs4 seed 6 no longer flags e3078 or any site; it
still reports two stale items outside these rulings: its schema check wants 12, and its relation reader check refuses
21 war rows opened by `vassal_joined_war` or `overlord_defended` (FA-01's joined rows).
