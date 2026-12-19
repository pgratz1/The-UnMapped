# P6-07 quest hooks and placed chronicles: test writer's notes

Spec: `docs/specs/p6-07-quest-hooks.md` r2. Written from the spec alone, on branch `p6/07-tests` from `main` at
generator 0.50.0 (schema 27); the implementation branch was not read.

## Files

- Reference `worldgen/tests/reference/p6_07_hooks_reference.py`: every command of 18.2 (`golden [--check]`,
  `identity [--check]`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]`, `dump <db>`, `census`, `claims <db>...`,
  `selfcheck [--claims N]`, `inputs`). It recomputes the chronicles (4, 5, 10), the 25 templates with params (6), the
  floor (7.2), the meta keys (9.3), both report blocks (13), the reader checks C0 to C6 and H0 to H9 with exact messages
  (12) and invariants 2 to 7 (15). On a 0.50.0 world (no stage) it derives from the stored history; on a 0.51.0 world
  it also compares the stored five tables.
- `worldgen/tests/reference/p3_data_reference.py`: learns the kind `quest_hook` (`quest_hooks/`, fields number, title,
  form, cap) and the id `hooks` of `derive` (`kinds_051()`, version 0.51.0). `CURRENT` stays 0.50.0 until integration;
  the 0.50.0 content hash of `game/data` is unchanged (`e30a11fd...`, the golden's).
- Fixtures `worldgen/tests/data/hooks/`: `derive/hooks.toml` (all switches 1, `floor_hooks` 200, `floor_templates` 25),
  25 files `quest_hooks/<key>.toml` (caps 2 on T16, T18, T25; the others as 6.1), `grids.txt` (146 hand grids with
  hand-worked `expect` lines and the grid `fate` with `expectfate` lines). The shipped `game/data/quest_hooks/` and
  `game/data/derive/hooks.toml` and the copies in the test roots are the engineer's (8.1).
- Goldens: new `worldgen/tests/golden/p6-07-hooks.txt` (constants, codes, fields, meta keys, catalogue, 300 grid lines,
  16 fate and 8 `ruin_site_of` lines, 6 place messages, 24 reader corruptions on `hooks-small-1-512`, world cases
  `hooks-small` 0 to 4 at 512 and shipped 0 and 1 at 1024) and identity golden `p6-07-identity.txt` (from 0.50.0:
  shipped 0 and 1 at 1024, `roads-sea` 8 at 512; 73 lines each).
- C++: `worldgen/tests/derive/p6_07_checks.hpp` (`p607_f`: no new API), `p6_07_api.hpp` (switch `UNMAPPED_P607_API`,
  commented out), `p6_07_api_impl.hpp` (the only file calling new API; names the spec does not spell are marked GUESS),
  `p6_07_property_common.hpp`, tests `derive_hooks_p607_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`,
  `_property_a_test.cpp`, `_property_b_test.cpp`, and `tools/worldgen-cli/tests/cli_hooks_test.cpp` (its own switch).
  CTest entries of 18.5: `worldgen-tests-hooks`, `-hooks-unit`, `-hooks-golden`, `-hooks-property-a`, `-hooks-property-b`,
  `worldgen-tests-slow-hooks` (suite `hooks-slow` of the golden file), `worldgen-cli-tests-hooks`.

What runs before integration (`linux-gcc-release`, 0.50.0): the fixture files against the spec, the golden's constants,
codes, fields, meta keys and catalogue against `p607_f`, the grids' golden lines against the hand-worked lines and the
coverage the spec asks for, and the identity golden on `roads-sea-8-512` (and, slow, shipped 0 and 1 at 1024). All 20
non-slow cases pass (6105 assertions); the slow identity case passes (246). The partition checks pass.

## Commands

```
R=worldgen/tests/reference/p6_07_hooks_reference.py
python3 -B $R inputs                 # the input worlds (0.50.0 CLI) into ~/.cache/the-unmapped/out/p6-07/tests/in
python3 -B $R golden --check         # same
python3 -B $R identity --check       # same
python3 -B $R selfcheck              # grids against expects, golden, own reader, claims on sw seeds 0..19
python3 -B $R check-world <db> --tuning shipped [--cli <0.51.0 worldgen-cli>]
python3 -B $R census                 # the 200 sweep worlds of ~/.cache/the-unmapped/out/p6-06a-val/sw/
python3 -B $R claims <db>...
```

`check-world` on all 200 sweep worlds (0.50.0, derived by the reference): 0 failures of the reader or invariants.

## Readings (the most literal where the spec allowed two)

- **H-T1** "naming X as role" is the first participant in that role (`first_in_role`).
- **H-T2** "the realm's seat" for a giver place is its `capital`; a capital 0 falls to the home region's seed cell.
- **H-T3** A hook's place with no site and no settlement is the region's seed cell.
- **H-T4** `prize_site` of an artifact is the smallest `dungeon_prize` id of kind 1 with that ref.
- **H-T5** A realm's "host" or "overlord" relation is the first row in table order of that kind in force at E.
- **H-T6** Duplicates keep the larger event; an equal event id keeps the first in scan order.
- **H-T7** Drops the spec does not name (T2 lair site missing, T5 no region, T12, T13, T14 with no event) are counted
  apart from `skipped` by the reference; none happened in 200 worlds.
- **H-T8** The reader runs check by check over all rows (rows in id order), so the first error is of the first check
  that fails, naming its first misfit row (C2 names `k3` in the golden).
- **H-T9** A parameter may be 0 only where 6.2 says "else 0" or "0 none"; H4 resolves every other one.
- **H-T10** H6 tests the state each template asserts at E, as listed per template in the reference's `holds_at_e`.
- **H-T11** H4's cell: T1 with site 0 lies at the holding's cell; every other hook at its site's, settlement's or
  region seed cell, in that order.
- **H-T12** T17's host is read from the exile event also when it is the start event of the figure.
- **H-T13** The settlement of a T7 or T16 event is the event's `settlement` column.
- **H-T14** Floor step 1 (ii) takes the first chronicle of step 3's order (state 1 only, by events descending then id);
  a chronicle in state 2 or 3 is a T22 candidate of 6.2 already.
- **H-T15** Data messages: `quest_hook <id>: unknown template`, `template <key> has no data`, `number <n> differs`,
  `duplicate number <n>`, `bad form`, `title out of range`, `cap out of range` (the spec's words; the C++ tests check
  the prefix and the words only).
- **H-T16** An absent `derive.hooks` field reads as its shipped value (8.2).
- **H-T17** Field order in a template file: number, title, form, cap.
- **H-T18** `quest_hooks_section(reader)` (11, "13") returns both blocks, `[chronicles]` then `[quest_hooks]`, each line
  ended by LF. If it is meant to return only `[quest_hooks]`, adapt the one check in `derive_hooks_p607_test.cpp`.
- `hooks.capped` counts candidates beyond a cap at 7.1 and is not changed by the floor (floor T25 rows come from the
  capped list but do not lower `capped`). Floor T22 rows are checked by H6 as state 1 chronicles.
- The census's "undead" is `monster_kind.wake` 2.

## Census (16), seeds 0 to 199 at 1024 (0.50.0 worlds, the stage derived by the reference with ruling L-H7)

Re-run at integration with L-H7 (annals never plundered; `chronicles.survived` counts rolls only). Only CH3, HK6,
HK9, Q2 to Q4 and the poorest world by prize dungeons moved against the first census (pre-L-H7 figures in brackets).

| # | Bound | A (0..99) | B (100..199) | Pooled | |
| --- | --- | --- | --- | --- | --- |
| HK1 | min >= 10 | 10 / 16 / 25 / 53 | 11 / 13 / 23 / 47 | 10 / 14 / 24 / 53 | met (seed 25: 10) |
| HK2 | applied <= 10%, shorts 0 | 0% | 0% | 0%, no shortfall | met |
| HK3 | each ready template somewhere | T5 2, T13 4 | T5 2, T13 4 | every template present; T5 4, T13 8, T3 17, T14 17, T6 18 | met |
| HK4 | min 4; >= 80% with 6+ | 5 / 6 / 10 / 18; 96% | 5 / 5 / 9 / 19; 94% | 95% | met |
| HK5 | fallback <= 35% | 3.2% | 3.4% | 3.3% | met |
| HK6 | other template capped in > 50%: note | T25 83, T23 37 | T25 74 [76] | T21 167, T25 157 [159], T18 79, T23 61, T24 15 | **note: T25 capped in 78.5% of worlds** |
| HK7 | T16 90%, T18 85%, T18 or T19 90% | 97, 91, 98 | 95, 87, 98 | 96, 89, 98 | met |
| HK8 | median max share <= 350 | 240 (worst 461, seed 56) | 250 (worst 500, seed 115) | 240 | met |
| HK9 | >= 50% pooled; min(P, 6) each | 63.6% [62.7%] | 65.9% [64.4%] | 64.7% [63.5%]; no world below | met |
| HK10 | T24 >= 40% | 48% | 49% | 48.5% (T23 98.5%) | met |
| CH1 | left or plundered in 35% | 37% | 41% | 39% (all left: no annals is plundered) | met |
| CH2 | rolls in 60% | 92% | 90% | 91% | met |
| CH3 | chronicle in a dungeon in 25% (L-H7) | 25.0% [1%] | 30.0% [1%] | **27.5%** [1.0%] | met |

L-H7 settles the first census's CH3 miss: a left annals lies at `ruin_site_of(u)`, and of the ruined last capitals 55
worlds in 200 have a dungeon there (the lead's 27.5%, reproduced exactly).

Poorest worlds: fewest hooks seed 25 (10; B seed 142, 11); fewest templates seed 28 (5; B seed 115, 5); fewest prize
dungeons hooked seed 142 (1 of 1; A seed 25, 3 of 3); largest template share seed 115 (500 per mille; A seed 56, 461).

Q-P6-04a-7 (16.3), pooled: Q1 dungeons hooked median 14, min 5, none at 0 (dungeons 9 / 18 / 31 / 86); Q2 prize
dungeons unhooked median 4, at 0 in 43 [41] worlds, kinds 1 and 3 only median 0, at 0 in 187; Q3 findables median 8
[7], min 1, F <= 3 in 16 [18] worlds, kinds 1 and 3 <= 3 in 93, hooked findables <= 3 in 16 [18]; Q4 dens hooked 109
of 109 (undead 74), carried relics hooked 66 (by undead 36), hooked dungeons held by the undead 476 of 2,878 [2,821].

## Claims cross-check (18.2)

`claims` on shipped 0.50.0 worlds seeds 0 to 19 at 1024 (`p6_02_serve.replay_differences` with
`p3_conflict_reference.open_claims_at_end`): **0 mismatches**. T18 admits 86 claims in the 20 worlds (92 without the
`claim_years` bound); the replay of `claims_` holds 108 at E between two live realms; no claim T18 admits is missing
from the replay. The 16 held but not admitted are 6 older than `claim_years` and 10 that T18's other conditions of 6.2
leave out (not broken down by condition).

## Integration

1. Define `UNMAPPED_P607_API` in `worldgen/tests/derive/p6_07_api.hpp` and in `tools/worldgen-cli/tests/cli_hooks_test.cpp`;
   adapt `p6_07_api_impl.hpp` only (GUESS marks: `hooks_fields()` members, `HookTemplate::params`, `HooksInput` span
   names and `HookTemplateData`, `QuestHookRow::templ`, `PlaceFate` fields, `RoadIndex::load` arguments, the
   `FatalError` type).
2. Set `CURRENT = "0.51.0"` in `p3_data_reference.py` once `game/data/quest_hooks/` and `derive/hooks.toml` are in.
3. `python3 -B $R selfcheck` (about 15 minutes with the claims of 20 worlds; `--claims 0` skips them) and
   `python3 -B $R check-world <0.51.0 world> --tuning shipped --cli <0.51.0 worldgen-cli>` on new worlds: the stored
   five tables must equal the reference's (it compares them when the world holds them).
4. Moved goldens (L-M1: version constants and the new tables' lines only), all at integration, since each needs the
   0.51.0 data or 0.51.0 worlds: add a `0.51.0` branch / `STAMP_051` beside the `0.50.0` one in each reference, then
   - `p3-01-data.txt`: `python3 -B worldgen/tests/reference/p3_data_reference.py golden` (the three root hashes move);
   - `p3-07-report.txt`: `p3_report_reference.py --version 0.51.0 stamp-inputs`, then `--version 0.51.0 golden --inputs <stamped>`;
   - `p4-01-timeline.txt`: `p4_timeline_reference.py golden --inputs <same stamped inputs>` (only `table meta` lines);
   - `p4-05-browser.txt`: `p4_browser_reference.py --version 0.51.0 golden --inputs <same>` (its IndexError in
     `p5_08_pantheon_reference.pantheon_block` predates this stage);
   - `p6-02-roads.txt`: `p6_02_roads_reference.py golden --inputs ~/.cache/the-unmapped/out/p6-02/tests-r4/golden-in`
     (`constant version` and `constant schema` only);
   - `p4-04-markers.txt`: `p4_markers_reference.py --version 0.51.0 golden --inputs <eight worlds of 0.51.0>` (no marker change);
   - validation: `p0-`, `p1-`, `p3-worlds.txt` and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
   The C++ literals of older tests (report header v9, version 0.50.0 and schema 27 checks, identity tests that must drop
   the five new `table` lines) move with them.
5. Run `ctest -R 'hooks|partition'`, then `-L slow -R slow-hooks`. Split a property file before it passes 300 s.
