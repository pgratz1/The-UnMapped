# FA-04a integration notes

Branch `fa/04a-orders-in-battle`, 2026-12-08, from ed83748d (the engineer's and the test writer's branches merged).
Generator 0.41.0, schema 20, history report v21. Spec `docs/specs/fa-04a-orders-in-battle.md` r1. Scripts and logs:
`~/.cache/the-unmapped/out/fa-04a/int/` (`round.sh`, `gen.sh`, `replay.sh`, `inputs.sh`, `cmp.sh`, `gold1.sh`,
`gold3.sh`, `scripts/fa04a_witness.py`, `logs/`, `rlog1/`, `meas/`).

## Lead rulings applied

- **L-B1** (I-3 against T-A7, when a realm ended by `apply_realm_ends` drops its god-regard pairs): the engineer's
  timing stands. `p5_08_pantheon_reference.py` now follows it: `apply_realm_ends` puts the ended realms in
  `drop_later`, which joins the drop set at the start of the pantheon's next pass (`step`), so their pairs drop at the
  pass after it, as when `read_log` reads the ending. Invariant 8 holds with no exemption (below), so no stop.
- **L-B2** (T-A5, T-A6, T-A12, T-A15 as written): the C++ already reads T-A5 (I-1: the fallbacks run over attempts
  16 to 31 only) and T-A6 (`exposed` counts the two principals of an open war, neighbours by the geography, used by
  the exile and the rebuild only). T-A12 and T-A15 are test-side; the C++ readers accept H30 (a figure master of two
  orders and a 140 whose `former` is its `figure`). No C++ change was needed for L-B2.

## Readings taken here

1. **The reference's new reader checks on an older catalogue (O7, O8, O9, O11).** The C++ runs the new parts only
   when the event has the new value (I-9); the reference ran them always under `use_041`, and failed on H29 (FA-04's
   catalogue: `ruin` absent, and O9 indexed a fourteen-column fixture settlement row). **Reference changed** to I-9's
   rule (the spec's 11 says nothing of an older catalogue; FA-04's checks still run).
2. **H29 at v21.** H29 keeps FA-04's catalogue rows (the toml is unchanged; `fa_04_h29_fixture.py` swaps in
   `KINDS_039`/`TEMPLATES_039` while it builds, since importing `p3_report_reference` now serves 0.41.0); its expected
   file lists the v21 lines (header, `; fought 2`, 3.2's pins, `order_summary_pinned = 12` and the four new stats).
   `history_orders_report_test.cpp` checks both pin rules (FA-04's 6, FA-04a's 12).
3. **FA-04's adapter.** `fa04api::SUMMARY_ORDER_PINNED` stays 6 (FA-04's formula vectors, T-A14); the FA-04 world
   checks take 0.41.0's stats through `fa04_prop::stats_041` (FA-04's with 3.2's `order_summary_pinned`, then 8 item
   5's four), and the FA-04 catalogue tests read `fa04aapi::kind_defs`, `structure`, `placeholders`, `templates`.
4. **`p1-07-identity.txt`.** Its header says it is never re-recorded from a later generator. Since 0.41.0
   `cli_p1_07_identity_test.cpp` compares the schema, every layer, the geography tables and the chronology's tables
   (age, biome, climate, culture, god, pass, race, race_biome, region, region_biome, region_border) byte for byte and
   only the presence of the history tables, which FA-04a changes by design. All kept lines still match.
5. **Test SQL.** `history_orders_fa04a_test.cpp`'s corrupting statements named a column `entity`; the column is
   `entity_id` (a test defect; the O11 and O14 refusal cases now run).

## Integration items done

- `fa_01_api_impl.hpp`: `Config::order_view` and `conflict.set_orders(cfg.order_view ? &orders : nullptr)`;
  `p3_06_conflict_support.hpp`'s full configuration also sets the view (it was missing: `-conflict` failed on 0.41.0
  golden tables). `fa_04a_api_impl.hpp` binds `hunt_seam_message` (the seam constructor with `founders.hunt =
  [ruler]` throws the data check's message). `h30-v21` in `fixture_names()`. `UNMAPPED_FA04A_API` defined.
- Data mirrors: the geo and geo-small roots and `p3_01_history_data.hpp` already equal game/data (the engineer).
- Version gates: `GENERATOR_SPEC` 0.41.0 in every adapter, 0.41.0 added to the gate lists, the version literals,
  `# worldgen history v21` in the tests and H22 to H29's expected files, stat offsets from the end +4
  (`history_report_blocks_test.cpp`, `_v3_test.cpp`, `_v4_test.cpp`), the shipped listing hash `ad9d2a55...`, the
  `ymrach` witness of the monsters golden (it is back in `p5-02-monsters.txt`).
- References: `p3_data_reference.py` 0.41.0 (`KINDS_041`: the four fields after `chapter_max`; `strip_041` for older
  versions; `content_hash_041`; `CURRENT` 0.41.0), `fa_03_serve.content_hash_on` gives the 0.41.0 hash when
  `fa_04a_serve` is on; `p3_report_reference.py` v21 (`use_version("0.41.0")`, the default: `fa_04a_serve._on()` then
  0.39.0's chain, header v21, `h30-v21`, stamp 0.41.0), `p4_markers_reference.py` and `p4_browser_reference.py`
  learn `--version 0.41.0` (browser default 0.41.0). The C++ meta content hash of game/data equals the reference's.

## Replay and comparisons

- `fa_04_orders_reference.py check-world --tuning shipped --replay` on C++ 0.41.0 worlds of game/data: **0 differences
  and 0 problems** on default seeds 0 to 9 at 512 and 0 to 9 at 1024 (20 worlds), in the first round: no difference
  between the C++ and the reference had to be reconciled.
- The 13 report inputs (`p3_report_reference.py --version 0.41.0 build-inputs`) equal the C++ worlds table for
  table (meta included), and the C++ report equals the reference's at both levels on all 13.
- `selfcheck --version 0.41.0` (the reference's replay from geography with every rows check) on shipped seeds 0 to 19
  at 1024: 0 problems.
- **L-O10 witness.** C++: P5-08 invariant 8 with no exemption passes in `-artifacts-p511a-property-a` (the witness,
  artifacts-small-a seed 1 at 512) and every pantheon property entry. Python: the served 0.41.0 chain on
  artifacts-small-a seed 1 at 512 with P5-11a's `run_problems` (P5-11's and P5-08's invariants): 0 problems
  (`PYTHONPATH=<int>/scripts python3 -B worldgen/tests/reference/fa_04a_serve.py fa04a_witness 1`).

## Goldens re-recorded (from the references; never from C++ output)

Phase 1 (`gold1.sh`, older references through `fa_04a_serve.py`, same inputs as FA-04's part 2): `p3-04-engine`,
`p3-05-peoples`, `p3-06-conflict`, `p5-12-renaming`, `p5-02-monsters`, `p5-03-relations`, `fa-01-vassalage`,
`fa-02-faiths`, `p5-08-pantheon`, `p5-11a-followups`, `p5-11-artifacts` (`golden-p511`), `p5-07-depths`,
`p5-11b-dark-deed`, `fa-03-guilds`; `fa-04-orders` with `fa_04_orders_reference.py golden --version 0.41.0 --inputs
~/.cache/the-unmapped/out/fa-04-tests2/inputs --data game/data` (only world lines moved: T-A14);
`p3_data_reference.py golden` (`p3-01-data`: game/data and geo `ad9d2a55...`, geo-small `59198b7b...`).
Phase 3 (`gold3.sh`, on the 13 report inputs): `p3-07-report` (`p3_report_reference.py --version 0.41.0 golden`),
`p4-01-timeline`, `p4-04-markers` (`--version 0.41.0`), `p4-05-browser` (`--version 0.41.0`), `p5-04-alliances`,
`p5-06-figures`. Also: H29's expected file (`fa_04_h29_fixture.py`), the claim-note hashes of
`history_report_v3_test.cpp` (`p3_report_reference.py fixture h12-v3`, the test's SQL, `report --level`).
Unchanged on re-run: `fa-04a-orders.txt` (`golden-041 --inputs ~/.cache/the-unmapped/out/fa-04a/inputs --data
game/data`: byte-identical to the test writer's), `p3-03-chronology`, `fa-01a-vassalage`, `fa-03a-guilds`, H30.

## Results

| Check | Result |
| --- | --- |
| `ctest --preset linux-gcc-release` | 118 of 120; left only `worldgen-tests-other` (the no-data hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`) and `worldgen-cli-tests-other` (`p0-worlds.txt`, `p1-worlds.txt` through `cli_golden_test.cpp`, `cli_p1_generate_test.cpp`) |
| `ctest --preset linux-clang-debug` | 118 of 120, the same two; no warning |
| `-slow-orders`, `-slow-orders-b`, `-slow-orders-fa04a` (gcc release) | pass (515 s, 264 s, 784 s); the other slow entries not run |
| determinism lint | 0 findings |
| `fa_04_orders_reference.py self-test`, `fa_04a_serve.py self-test` | 108 checks, 0 failures; 0 failures |

## For the calibration (measured, not tuned; tuning 70/80/50/200)

Shipped seeds 0 to 19 at 1024 (the reference's records of 1.6, `selfcheck --version 0.41.0`): 538 battle sides had a
term and 341 won (63.4%, inside the expected 52 to 65%; the test writer's 42 to 46% came from the `orders-small`
fixture worlds at 512, whose orders sit near fronts where their realm defends); 638 records, 5 decisive; a decisive
137 in 2 of 20 worlds (10%, against OB3's 25%). Every 137 written in seeds 0 to 9 is at the seat. Why decisive is
rare: a term of at most 200 per mille moves p by at most about 4.5 points at even odds and usually 2 to 3, so u must
fall in a narrow band (5 of 638 records); and a decisive part can still give no 137 when the order already has one
for that war (one per order and war, usually its first at-seat battle) or when the Q4 quiet budget skips it.

## Left

- The world-hash files and no-data hashes (validation).
- The calibration of 10.2 (OB3 is short).
