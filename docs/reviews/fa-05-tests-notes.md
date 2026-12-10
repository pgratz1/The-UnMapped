# FA-05 tests: notes of the test writer

Spec: `docs/specs/fa-05-stage-close.md` r1 with lead ruling L-C1 (C1 and C2 built behind `late_window` and
`hunt_seat_only`, shipped 1). Written from the spec alone on branch `fa/05-tests` (generator 0.41.0 in the tree),
without the engineer's branch. Everything that needs 0.42.0 waits behind `UNMAPPED_FA05_API` in
`worldgen/tests/history/fa_05_api.hpp`; the formula vectors and the golden lines run now.

## Files

| File | What it covers |
| --- | --- |
| `worldgen/tests/reference/fa_04_orders_reference.py` | `use_042()` (implies `use_041()` and `fa_03_guilds_reference.use_042()`): 10's and 11's fields (`CLOSE_FIELDS`, after `side_battle_max`), 12's catalogue (`KINDS_042`: 137 `clause`; the battle kinds' role and value constants), 2.2's battle templates (`BATTLE_TEMPLATES_041` and `battle_template_042`), 5.1 and 5.2's templates of 137 to 139. In the replay: H1 (step 5 in every tick year's T6, never in T4 or Q4; in E - 1 after steps 1 to 4, then the record founding), no Q4 budget for a 137, `clause`, C1 (`window_c`, the scan's entries and 4.2's skip), C2 (`battle_terms`). Rows: O8 amended, O14 then O15 before O13 (13), `violations_042` (14 items 1, 2, 4, 8, 9, 10), FA-04's invariant 3 with C1's windows, 6 item 3's pins (`summary_pins_042`), 6 item 7's master on the `orders:` line. Pure: `clause_of`, `opener_of`, `window_of`, `term_near`, `summary_pins_042`, `faith_pins`, `tribute_part`, `betrayal_share`. Commands: `self-test` (134 checks, 26 at 0.42.0), `golden-042`, `vectors-042 NAME`, `root-042 SRC DST`, `selfcheck ... --version 0.42.0`, `check-world` (0.42.0 by the world's `generator_version`). |
| `worldgen/tests/reference/p3_conflict_reference.py` | The battle writes its `order` participants (the winner's list of FA-04a 1.2, ascending) and `ordered` whenever the catalogue holds `ordered` (0 with no orders' view). |
| `worldgen/tests/reference/fa_03_guilds_reference.py` | `use_042()`: 132's `opener` (`KINDS_042`), the seventeen-word opener, 133 and 135 words (`TEMPLATES_042`); the founding writes `opener`; G13 checks it (reading T-1). |
| `worldgen/tests/reference/fa_01_vassalage_reference.py` | `use_042()`: V14 for motive 3 (13), the bond line's `time`/`person` (6 item 5); `world_inputs` passes the world's `--monster-pressure` and `--divine-activity` (item 20); `serve_version_of` knows 0.42.0. |
| `worldgen/tests/reference/p3_report_reference.py` | `use_version("0.42.0")` (V22): header v22, P_F in the summary floor after P_O, `faith_summary_pinned` after FA-04a's stats, the crushed note for truce and `search_abandoned` endings ("came to nothing"), `FIXTURE_NAMES_V22`. The module default stays 0.41.0 (integration switches it). |
| `worldgen/tests/reference/p3_data_reference.py` | 0.42.0 (`KINDS_042` with the two fields, `strip_042`, `content_hash_042`, `CURRENT` 0.42.0). |
| `worldgen/tests/reference/p3_engine_reference.py` | `RENDER_R42`: a choice may hold seventeen words (reading T-3). |
| `worldgen/tests/reference/fa_05_serve.py` | `use_042()` (the whole 0.42.0 chain: the catalogue of 12 compiled into `pe.COMPILED` and `COMPILED_039`), `fa_05_serve.py MODULE ARGS`, `self-test` (12's rows, root-042's rows and fields, the opener's seventeen words, V14 on hand rows). |
| `worldgen/tests/reference/fa_05_h31_fixture.py` | Writes H31 (`h31-v22.toml`, `.expected.txt`) from H30; 0 problems in the reference's order, guild and 0.42.0 checks. |
| `worldgen/tests/reference/p5_07_depths_reference.py` | Invariant 12 sees a secession through the settlement's census (item 17). |
| `worldgen/tests/reference/p5_04_alliances_reference.py` | `check-world` reads schemas 12 to 20 and admits war rows opened by 123 and 128 (item 81). |
| `worldgen/tests/reference/fa_02_faiths_reference.py` | `check-world` defaults to `--tuning shipped`; usage line (item 35; the replay already read the world's divine activity). |
| `worldgen/tests/golden/fa-05-close.txt` | 9 formula vectors, fields, kind, template and constant lines, and the nine world cases of 16.3 from the whole-world replay at 0.42.0 (geographies from the 0.41.0 `worldgen-cli`, data root `root-042`). |
| `worldgen/tests/history/fa_05_api.hpp`, `fa_05_api_impl.hpp` | Adapter: constants, fields, catalogue additions, the normative template text, contents (`orders-late`), generated worlds (tags `fa05-*`), the switch; the impl holds the span-12000 world and the seams of 7 items 2, 4, 8. |
| `worldgen/tests/history/fa_05_checks.hpp` | `fa05_f` (the port of the vectors), `fa05_check` (O8, O15, the opener, V14, 14 on rows, pins, B1) and `fa05_prop` (one world's checks, the golden case lines with Python's table hashes). |
| `history_close_fa05_test.cpp` | Golden vectors and lines and the spec's figures (run now); data (16.2 item 1), templates, catalogue rows, the 0.41.0 catalogue read (H30), H1 and the battles' orders on rows (items 2, 3), rendered values (item 4), readers (item 6), H31 (item 5), code-only fixes (item 7). |
| `history_close_fa05_property_a_test.cpp` | orders-small 0-9 and orders-forced 0 at 512 with the golden cases, zero (I0), orders-late (C1), both fields at 0, resume. |
| `history_close_fa05_property_b_test.cpp` | shipped 0-9 at 512 (budget), threads; slow suite `close-fa05-slow`: shipped 0-19 at 1024 with the golden cases, turbulent and civs4 0-4 at 1024, span 12000 0-2 at 512 with GU0's capital rule. |
| `tools/census/rarity_census.py` | Section 8, with `--self-test` (three worlds from fixture tables, every derived definition). |
| Older checks (no case added) | `fa_04_checks.hpp` invariant 3 with C1's windows; `history_conflict_data_test.cpp`, `history_alliances_catalogue_test.cpp` admit the appended role and value of kinds 22, 23, 71; `history_orders_fa04a_test.cpp` admits 137's `clause` (catalogue rows, template structure); `history_guilds_fa03a_test.cpp` admits the `opener` choice. |

CTest entries (new): `worldgen-tests-close`, `-close-property-a`, `-close-property-b`, `-slow-close`.

## Verification done here (no 0.42.0 C++ exists)

- Reference self-tests: `fa_04_orders_reference` 134 checks, `fa_05_serve`, `fa_04a_serve`, `fa_03_guilds_reference` (162), `fa_01_vassalage_reference units` (148), `fa_02_faiths_reference units` (66), `rarity_census --self-test`: 0 failures. `p3_data_reference.py check` fails on `culture.dwarven.naming.cult_forms` at 0.41.0 as before (P5-08's open item).
- The 0.41.0 path is unchanged: the FA-04a world case `orders-small-0-512` replays to its golden lines.
- The 0.42.0 replay with the rows checks (`selfcheck --version 0.42.0 --data root-042`): 0 problems on orders-small 0, 1, 2, 4, orders-forced 0 and zero 0 at 512. C1 is seen working (orders-small 4 founds two orders after the world's Y_close in a late race's window).
- `linux-gcc-release` (switch off, 0.41.0): the four new entries, `-partition`, `-alliances`, `-guilds-fa03a`, `-orders-fa04a`, `-other` and the P3-06 catalogue case pass; the run-now cases (24 cases, 67 assertions) show the C++ port of the vectors equal to the golden file.
- `rarity_census.py` on three real 0.41.0 worlds at 512: runs, every section written.
- Not verifiable without the C++: everything behind the switch (the readers' first errors, the v22 text, H1 in the engine, the rendered words).

## For integration (in this order)

1. game/data at 0.42.0 (the two fields after `side_battle_max`, the templates of 2.2 and 5, the calibrated `allied_strain_permille`) and its mirrors (`worldgen/tests/data/geo{,-small}/history/{orders,report}.toml`, `p3_01_history_data.hpp`'s `ORDERS_TOML` with both fields 0 and the report rows).
2. `hrtest::fixture_names()` gains `"h31-v22"`; define `UNMAPPED_FA05_API`; `fa_05_api_impl.hpp` compiles against the real names (adapt that file only).
3. The older adapters at 0.42.0: `fa04aapi::GENERATOR_SPEC`, `REPORT_HEADER_SPEC` v22, `SUMMARY_LINES_MAX` 800; FA-04/FA-04a stats now end with `faith_summary_pinned` (report stats, offsets from the end +1); the expected files of H22 to H30 read the v22 header (rerun their fixture scripts at 0.42.0 or edit the header lines); other older checks that list a battle's roles or values (kind 85's, the browser's and markers' references) as they surface.
4. References: `p3_report_reference.py` default `use_version("0.42.0")`; `fa_04_orders_reference.py check-world DB --tuning NAME --replay` switches by `generator_version`. Check-world on the C++ worlds (`UNMAPPED_FA03_KEEP_WORLDS=<dir>`): 0 differences on shipped 0-19 at 1024, 0-9 at 512 and the fixture worlds (16.3); `fa_01_vassalage_reference.py check-world --replay` and `fa_02_faiths_reference.py check-world --replay` likewise on a `--monster-pressure` and a `--divine-activity` world.
5. Re-record from the references, never from C++, after the cross-preset comparison and after calibration (17.2 moves `allied_strain_permille`):
   - `fa-05-close.txt`: `fa_04_orders_reference.py golden-042 --inputs DIR --data game/data` (the world cases; recorded here with `root-042`, i.e. 160).
   - `fa-04a-orders.txt` world cases: `fa_04_orders_reference.py golden-041 --version 0.42.0 --inputs DIR --data game/data` (its vectors, kind and template lines stay FA-04a's; as T-A14); `fa-04-orders.txt` likewise with `--version 0.42.0 golden`.
   - Every world golden through `fa_05_serve.py` in place of `fa_04a_serve.py`: `p3-01-data` (content hash: templates and fields), `p3-04-engine`, `p3-05-peoples`, `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`, then the world hashes (`p0`, `p1`, `p3-worlds.txt`) by validation.
   - Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, the kept lines of `p1-07-identity.txt`, the p1 goldens, `fa-01a-vassalage.txt`, `fa-03a-guilds.txt` (formula vectors).
6. Item 34 (FA-02's dropped fixture witnesses: `alliances-small` 75 and 76, `pantheon-report` seed 19, `artifacts-h21` seed 17): re-pick seeds on the 0.42.0 C++ worlds (a scan over seeds 0 to 49 of each fixture tuning); not possible before the engine exists.
7. Item 47: `cli_history_test.cpp` already says "nineteen" (16.4 keeps nineteen cases); nothing to change.

## Readings (for the lead)

- **T-1 (13, G10)** "G10 (amended) when the catalogue holds 132's `opener`" names the 133 check; the 132's occasion is G13's. The opener is checked in G13 with G13's message (`guild_founded e<id> occasion <o> band <b> and its causes disagree`), from the cause of class `occasion`.
- **T-2 (13, O15)** O15 runs right after O14, so the order is O1 to O12, O14, O15, O13; its message has the event row prefix (`corrupt table 'event': row <b>: battle e<b> names orders that do not match its causes`).
- **T-3 (5.3)** A seventeen-word choice is above the renderer's limit of nine words (P5-08 12.3); the limit must rise to at least 17 (the spec is silent). The reference allows 17 (`RENDER_R42`).
- **T-4 (16.2 item 4)** "Templates at each value" is checked on the rendered events of generated worlds and on H31's sentences (the choice forms are P3-04 8.4's, already tested); no hand-made event per value.
- **T-5 (1)** T6 in E - 1 runs 1, 2, 3, 4, 5, then FA-04 4.4's record founding (kept); the order of 5 and the record founding cannot matter (a record order has no parts).
- **T-6 (7 items 3, 7)** The fatal texts of a hidden row in a fallen town with `ruin_event` 0 and of non-dense ids have no seam (the readers keep both unreachable); not tested in C++. Items 2 and 4 are compile-time checks in `fa_05_api_impl.hpp`; item 5 uses FA-03a's seam; item 8 compares `vacancy_of` with O11's port.
- **T-7 (6 item 3)** "The first 138 of each order": the earliest 138 of the order by id whatever its outcome; one already in P_O is not added again.
- **T-8 (H31)** H29's two 137s cited battles of 5706 and 5828; in H31 each cites a battle of 9999 of the same war (rows only, as H29's era), so O8's year rule holds.
- **T-9 (H31)** The truce and `search_abandoned` rebellions use H24's two open bonds (c9 under c2 with the one tribute, c5 under c2), since two war rows of one pair in one year collide in `relation`'s key.
- **T-10 (H31)** H28's six 132s all cite occasions older than 100 years; the trade e1982 and the cult events e1983 to e1986 move to 9750 (with the rows they open or close), so one 132 cites a fresh occasion.
- **T-11 (2.1)** With the 0.42.0 catalogue and no orders' view (a world without orders data), a battle writes `ordered` 0 and no `order` participant.
- **T-12 (10)** C1 filters the scan's entries by the entry's realm's Y_open(c) and 4.2's skip by [Y_open(c), Y_close(c)); a race with no awakening year keeps the world's window.
- **T-13 (14 item 1)** "No 137 in a Q4 step" is checked on rows as no 137 in a quiet phase.
- **T-14 (10)** FA-04's invariant 3 (non-record foundings inside the window) reads the realm's window when `late_window` is 1 (reference and `fa_04_checks.hpp`).
- **T-15 (3.3)** An `alliance` row with NULL or 0 `until_event` is open; closed rows are those with a non-zero `until_event`.
- **T-16 (8.2)** Derived items that only repeat a kind (`faith_changed`, `cult_uncovered`, `guild_driven_out`, `order_god_across_realms`, `settlements_ceded`, `vassal_absorbed`, tower taken up, last refuge held, the tyranny deed) keep the kind item but are still judged in section F against their band; `vassal_released`'s band is read as at least 3% (FA-01a's floor); `exile_refuge_at_end`'s as at most 20%; an accepted-by-name item is `accepted`. Sample A is seeds below 100.
- **T-17 (8.3)** A realm served an order when a `serves` row names it; a dwarven order of charge 1 or 2 is one founded by a dwarven realm.
- **T-18 (10)** `orders-late` is orders-small with `late_window` 1 (the shipped value; the fixtures carry the shipped value, hand-made roots 0). L1 and L2 are reported, not bounded, in the tests.
- **T-19 (16.3)** The golden's world cases follow `allied_strain_permille` and must be re-recorded after calibration; the vector, kind, template and constant lines do not depend on it.

## Spec ambiguities not settled by a reading

- 16.2 item 2's "a part whose order fell between T4 and T6 of the step gets a 137": rows cannot show the step's order; the case reports 137s whose realm ended in their year and leaves the rule to the replay.
- 6 item 7's "the master being M(o, Y) at the year the line is read for" is read with the year of FA-04's `realm_orders` (E, or the realm's last year minus one, as the `orders:` line already uses).
