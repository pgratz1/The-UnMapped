# FA-05 integration notes

Branch `fa/05-stage-close`, 2026-12-09, from cc0e9d58 (the engineer's branch `fa/05-impl` and the test writer's
branch `fa/05-tests` merged with no conflict). Generator 0.42.0, schema 20, history report v22. Spec
`docs/specs/fa-05-stage-close.md` r1 with L-C1. Scripts and logs: `~/.cache/the-unmapped/out/fa-05/int/`
(`round.sh`, `gen.sh`, `replay.sh`, `inputs.sh`, `cmp.sh`, `gold1.sh`, `gold3.sh`, `scripts/measure.py`, `logs/`,
`rlog1/` to `rlog3/`, `fx/`, `h12/`, `meas-0-19.txt`).

## What disagreed and how it was settled

1. **Reader-check order (T-2; FA-04a left the two sides apart).** The C++ always ran O14 after O7 to O12 and before
   O13 (`order_checks.cpp`), at 0.41.0 and 0.42.0 alike; the reference ran O14 after O13 at 0.41.0 and before it at
   0.42.0. **Reference changed** to the C++ order for every catalogue that holds O14: O1 to O12, O14, then O15 (only
   when the catalogue holds `ordered`), then O13 (`fa_04_orders_reference.py`, `reader_problems`). The C++ is
   unchanged. Proposed ruling **L-C2**.
2. **V14 tightened on an older catalogue.** The C++ applied 13's tightened V14 (motive 3 cites a turn into hatred,
   `change` 0, between the two realms' races) to every world, the reference only under `use_042()`. H24 to H31 hold a
   motive-3 rebellion (`fa_01a_h25_fixture.py`, e1947, and H25's e1939 era) that cites e1395, a turn of goblins and
   orcs into **wariness** (`change` 2): the fixture author read e1395 as a hatred turn, and the fixture holds no
   hatred turn of the two races, so both readers refused H24 to H31 at 0.42.0. **Both sides changed**: the tightened
   form runs only when the catalogue is 0.42.0's (kind 22 holds `ordered`), as FA-04a I-9 does for checks of new
   values; otherwise FA-01a's V14 (any `disposition_turned`) stands (`vassalage_checks.cpp`, `v14_ok` in
   `fa_01_vassalage_reference.py`). H31, the one fixture with the 0.42.0 catalogue, is fixed at the source:
   `fa_05_h31_fixture.py` turns a motive-3 rebellion without a hatred turn into motive 0 (long chafing) citing its
   submission only; its expected file did not change. Proposed ruling **L-C3**.
3. **Fixture data roots (spec 10: "fixture roots and `ORDERS_TOML` carry 0").** With both fields 0 in
   `worldgen/tests/data/geo{,-small}` and `p3_01_history_data.hpp`, P3-01's invariant that these are identical copies
   of game/data broke (`data_history_golden_test.cpp` "geo is a copy of game/data", "the spec listings ... hash to
   the game/data value"; `data_history_kinds_test.cpp` "identical copies, byte for byte"; P5-02's data test), and
   `shipped_content()` (18 uses) would no longer be the shipped content. The reference's `root-042` also writes the
   shipped values. **Chosen**: the mirrors stay byte-identical to game/data (both fields 1); "hand-made default 0" is
   read as the code default of a hand-made tuning (`CLOSE_FIELDS` column 5, the C++ `OrdersTuning{}`) and the
   fixtures that want 0 name it (`small_fields_zero()`). Proposed ruling **L-C4** (spec 10's parenthetical to be
   corrected).
4. **The master on the `orders:` line (6 item 7, I-8).** The C++ printed the figure row's bare `name`; the reference
   (`realm_orders_line`) prints `_fig`, the display name with regnal number and epithet, as both sides already do for
   the order block's `masters` list. No report world showed the difference (masters there carry neither), but a ruler
   master would. **C++ changed** to `named(v, 6, m)` (the display name, a tagged segment as before). The browser
   reference did not know 6 item 7 at all (its `orders:` segments had no master): **reference changed**
   (`p4_browser_reference.py`: `, master ` and a tagged figure segment). Proposed ruling **L-C5**.
5. **Reference serving at 0.42.0** (no rule in question; plumbing). `fa_05_serve._on()` called
   `fa_01_vassalage_reference.use_042()`, whose `use()` serves the conflict reference at 0.33.0 and resets the
   compiled catalogue, so `p3_report_reference.py --version 0.42.0` built worlds on the 128-kind catalogue ("unknown
   placeholder `{ordered?`"); and a served chain that calls `fa_03_guilds_reference.unuse_038()` left the guild side
   at 0.38.0 under a 0.42.0 catalogue (`guild_founded` short of `opener`). Fixed: `_on()` sets the vassalage flag
   only and turns the guild side on itself, and the catalogue hook re-applies `f3.use_042()`.
   `p4_markers_reference.py` and `p4_browser_reference.py` learn `--version 0.42.0` (browser default 0.42.0);
   `p3_report_reference.py` defaults to 0.42.0; `fa_05_h31_fixture.py`'s catalogue edits are idempotent (H30's rows
   already come from a 0.42.0 module).
6. **Agreed, no change**: the 17-word choice limit (I-10, T-3); the 132's opener checked in G13 with G13's message
   (I-4, T-1); E − 1's T6 order 1, 2, 3, 4, 5, then the record founding (I-1, T-5); "the first 138 of each order" in
   ascending id whatever its outcome, once (I-9, T-7); C1's per-entry window (I-11, T-12); 3.3's closed rows (T-15).

## Rulings proposed to the lead

- **L-C2**: O14 runs after O7 to O12 and before O13 at 0.41.0 and 0.42.0, then O15, then O13 (the C++ order).
- **L-C3**: V14's tightened form applies only to a 0.42.0 catalogue; H31's motive-3 rebellion becomes motive 0.
- **L-C4**: the fixture roots and `ORDERS_TOML` stay byte copies of game/data (fields 1); spec 10's "carry 0" is
  read as the hand-made code default.
- **L-C5**: the `orders:` master is printed by its display name (regnal number, epithet), as the `masters` list.

## Goldens re-recorded (from the references; never from C++ output)

Inputs: the C++ 0.42.0 report sources and replay set from `gen.sh` (game/data), the report inputs from
`p3_report_reference.py --version 0.42.0 build-inputs` (`inputs.sh`), and the older stages' geography inputs as
FA-04a.

- Phase 1 (`gold1.sh`, older references through `fa_05_serve.py`): `p3-04-engine`, `p3-05-peoples`,
  `p3-06-conflict`, `p5-12-renaming`, `p5-02-monsters`, `p5-03-relations`, `fa-01-vassalage`, `fa-02-faiths`,
  `p5-08-pantheon`, `p5-11a-followups`, `p5-11-artifacts`, `p5-07-depths`, `p5-11b-dark-deed`, `fa-03-guilds`;
  `p3-01-data` (`p3_data_reference.py golden`: game/data and geo `1899f29a...`, geo-small `8e2a0598...`);
  `fa-04-orders` (`fa_04_orders_reference.py golden --version 0.42.0 --inputs ~/.cache/the-unmapped/out/fa-04-tests2/inputs --data game/data`:
  only `stat`/`table` world lines moved); `fa-04a-orders` (`golden-041 --version 0.42.0 --inputs
  ~/.cache/the-unmapped/out/fa-04a/inputs --data game/data`: world lines only).
- Phase 3 (`gold3.sh`, on the report inputs): `p3-07-report` (`p3_report_reference.py --version 0.42.0 golden`),
  `p4-01-timeline`, `p4-04-markers` and `p4-05-browser` (`--version 0.42.0`), `p5-04-alliances`, `p5-06-figures`.
- Unchanged on re-run: `fa-05-close.txt` (`golden-042 --inputs ~/.cache/the-unmapped/out/fa-05/tests/inputs --data
  game/data`: byte-identical to the test writer's, which used `root-042` with the same shipped values),
  `fa-03a-guilds`, `fa-01a-vassalage`, `p3-03-chronology`, `core_vectors`, `p3-02-names`, the p1 goldens and
  `p1-07-identity`.
- Fixture expected files: H22 to H28 the v22 header (L-M1: no other line differs from the reference's v22 report,
  checked line by line on `p3_report_reference.py fixture` worlds), H24 and H25 also 6 item 5's `tribute 1 time` and
  `1 person`; H29 rewritten by `fa_04_h29_fixture.py` (header and the masters of 6 item 7); H30's header and four
  `orders:` lines per level taken from the reference's v22 report of the unchanged `h30-v21.toml`
  (`fa_04a_h30_fixture.py` cannot run at 0.42.0: it picks up the 0.42.0 catalogue and reports "PROBLEM sentences");
  H31 rewritten by `fa_05_h31_fixture.py` (L-C3).
- Test hashes: `history_report_v3_test.cpp`'s claim-note pair from `p3_report_reference.py fixture h12-v3`, the
  test's SQL and `report --level` (`e6adbb39...`, `4451f613...`); the 0.26.0 listing hash of
  `history_alliances_data_test.cpp` set to p3-01-data's game/data value.

## Older tests edited (superseded rules)

- Ten-word choices refused → seventeen allowed, eighteen and nineteen refused: `history_engine_render_test.cpp`,
  `history_alliances_p504a_unit_test.cpp`.
- Hand-written battle rows without `ordered`: value `ordered` 0 added in `history_monsters_render_test.cpp`,
  `history_engine_r17_test.cpp`, `history_engine_r19_test.cpp`.
- Battle templates: `p5_04_alliances_data.hpp`'s `with_p506_templates` inserts 2.2's clause (used by the conflict,
  alliances, peoples and monsters catalogue tests).
- `history_orders_data_test.cpp`: 137's `at_seat` choice is `clause`'s (four words); 137 has one more value.
- `history_close_fa05_test.cpp` (test writer's own): `chapter_opened`'s how 5 keeps FA-03a's "long after it was
  driven out" (5.2 rewords how 2 only); a leading "The" of an order's name is lower case mid-sentence.
- `fa_04_api.hpp`: the shipped tuning and `tuning_of` carry `late_window` and `hunt_seat_only`, so FA-04's
  invariant 3 reads C1's window (T-14); `int_fields()` keeps FA-04's eleven.
- `fa_04_property_common.hpp`, `fa_04a_property_common.hpp`: `order_summary_pinned` is skipped after 0.41.0 (FA-05's
  pin rule; `-close-property-a` checks it on the same cases).
- `history_balance_unit_test.cpp`: notes on vassal kinds (FA-01a's threat-submission note) are outside P3-09's note
  golden.
- Stats offsets +1 for `faith_summary_pinned` (`history_report_v4_test.cpp`, `_blocks_test.cpp`, `_v3_test.cpp`);
  version literals 0.42.0 and `# worldgen history v22` in the adapters and tests; `h31-v22` in `fixture_names()`.
- Witnesses lost to moved histories (as FA-02's integration): `spoils_shared` in alliances-small and `aid` in
  depths-small seeds 0 to 9 are no longer required there; both happen in the report worlds (civs4 seeds 0, 3, 7, 12
  and seed-0 at 1024) and in shipped seeds 0, 2, 7, 9 at 1024 (aid).

## Results

| Check | Result |
| --- | --- |
| `check-world --tuning shipped --replay` (`fa_04_orders_reference.py`, 0.42.0) | 0 differences, 0 problems on shipped seeds 0 to 9 at 1024 and 0 to 4 at 512, in the first round and again after every change |
| C++ report against `p3_report_reference.py` on the 13 report inputs | 26 of 26 texts byte-equal |
| `ctest --preset linux-gcc-release` | 121 of 123; left `worldgen-tests-other` (no-data hashes of `db_determinism_test.cpp`, `stages_pipeline_test.cpp`) and `worldgen-cli-tests-other` (`p0-worlds.txt`, `p1-worlds.txt` through `cli_golden_test.cpp`, `cli_p1_generate_test.cpp`): validation's |
| `linux-clang-debug` | builds with no warning; `-close`, `-close-property-a`, `-close-property-b` pass (the full set not run there) |
| determinism lint, self-test | 0 findings; 25 snippets, 0 failures |
| `fa_04_orders_reference.py self-test`, `fa_05_serve.py self-test` | 134 checks, 0 failures; 0 failures |

## First measurement (shipped game/data, `allied_strain_permille` 160, seeds 0 to 19 at 1024)

`scripts/measure.py` on the C++ worlds:

- Betrayals (3.3): 13 of 71 closed `alliance` rows, **18.3%** (20 worlds only; B1 is pooled over 200).
- Wars (`war_declared` per world): median **25**, min 7, max 50.
- Orders founded by humans: **9 in 8 worlds**; by orcs: **8 in 7 worlds** (L1, L2: at least 1 of 200).
- Battles naming an order: **338 of 1,603 (21.1%)**; a world with one in 18 of 20.

## Left

- World-hash files and no-data hashes (validation); calibration of 17.2; the slow entries (not run here).
- `fa_04a_h30_fixture.py` does not run at 0.42.0 (above); H30's expected file was edited from the reference's report.
- `fa_01a_h25_fixture.py` still writes a motive-3 rebellion citing a wariness turn (valid under L-C3 for its
  catalogue).
- Item 34 (FA-02's dropped fixture witnesses) not re-picked.
