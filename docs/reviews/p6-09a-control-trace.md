# P6-09a control trace (lead ruling L-A44)

Validation, 2026-12-25, branch `p6/09a-named-monsters` on 0e84d39c, generator 0.61.0, `linux-gcc-release`. Logs and
scripts: `~/.cache/the-unmapped/out/p6-09a/trace/`.

## Verdict

**No I-3 fault.** On the synthetic seam the engine writes the same history as 0.60.0. Both classes are test-side: the
catalogue of 8.1 (kind 149 `monster_moved`) reached neither the older goldens nor the hand-copied data listing.

## Class 1: synthetic and stress hashes

| Site | Cause |
| --- | --- |
| `history_conflict_property_test.cpp:49`, `history_peoples_property_test.cpp:53` | Only the tables `event_kind`, `event_kind_role`, `event_kind_value` differ (3 per case; 28 and 26 cases). The other 18 table hashes equal the golden. |
| `history_conflict_property_test.cpp:51`, `history_peoples_property_test.cpp:56` | The engine's report has one key more, `events_monster_moved = 0`; every other key and value is equal. |
| `history_conflict_unit_test.cpp:160` (and `:96`, `:186`, `:281`) | The map of table hashes differs in the same three catalogue tables only. |

These are class V by L-A1 (the event-kind count and the catalogue rows of 8.1). The three suspects are cleared: the
zero `biome` layer, the control assembly in `chrono_test::shipped()` and the engine all give the 0.60.0 rows.

Evidence:

- Set differences of the failing comparisons, computed from the logs (`*-0.log`): conflict
  `{+events_monster_moved = 0}` 28 times, peoples the same 26 times, the unit test the three catalogue tables 12 times,
  nothing else.
- The served Python references on the kinds-off root (`p6_09a_serve.py kinds-off`, then `ref_control.py`, which runs
  `golden_text` of `p3_conflict_reference` and `p3_peoples_reference` on the 0.61.0 chain without world inputs): for
  the 31 conflict cases (16 syn, 12 stress, 3 norefuge) and the 26 peoples cases every line equals the committed
  golden except, per case, the three catalogue table lines and the new report line
  (`ref-control-conflict.diff`, `ref-control-peoples.diff`). The reference's catalogue hashes are the engine's:
  `event_kind 172e38c6…`, `event_kind_role 90979d5d…`, `event_kind_value 49f4c2da…`.

Changed: in `worldgen/tests/golden/p3-06-conflict.txt` (31 cases) and `p3-05-peoples.txt` (26 cases), the three
catalogue lines replaced and the line `<case> report events_monster_moved = 0` inserted, all taken from the
reference's output; the script asserts that each recomputed case then equals the reference line for line. 124 and
104 lines moved, all class V. No value came from the C++ engine.

Not changed: the world cases of those two goldens and `p3-04-engine.txt` carry the same three stale catalogue hashes
(and lack the report line). Their inputs (`~/.cache/the-unmapped/out/p3-06-tests/inputs`, `p3-08-tests/inputs`) no
longer exist, so the references could not be rerun on them; they stay for step 7. The identity goldens are records
and are untouched.

## Class 2: data tests on hand-made roots

Root cause, two parts, both in the hand-copied listing `worldgen/tests/p3_01_history_data.hpp`, which was still the
0.60.0 data while the built-in catalogue and `game/data/derive` (read from disk by `geography_directories()`) are 0.61.0:

1. Check `report_events`: "event kind 'monster_moved' has no entry". `REPORT_TOML` had no entry for kind 149. Every
   root built from the listing gained one error, so `errors.size() == 1U` and `l.ok()` failed. This is
   `history_alliances_data_test.cpp:144` (88), `:68`, `:79` and on; `p3_01_history_support.hpp:126`;
   `data_history_kinds_test.cpp:62` (24); `history_monsters_data_test.cpp:58`, `:246`;
   `history_renaming_data_test.cpp:43`, `:129`, `:217`; `history_relations_data_test.cpp:56`, `:65`.
2. Check `creatures_kin` (P6-09a 4.3): "kin[0]: 'hag' is not a monster". Hidden behind 1: the listing had nine monster
   kinds, the shipped `derive/creatures.toml` names the four new ones.

Neither the `lair_biomes` throw of L-A41 nor a content hash was the cause at the named sites.

Changed (listing only, mirroring `game/data`): `REPORT_TOML` gets the entry of kind 149 and the clauses `curse` and
`maimed` of 8.2; `MONSTERS_TOML` gets `prey_shore_cells`, `curse_max_permille`, `floor_after_permille`; the four
monster files are added to `monster_files()`. The listing now hashes to the same content hash as `game/data` on disk
(`ea3f2582…`).

## Result (single files, `-sf=`, after round 2)

Green: `history_conflict_property_test`, `history_peoples_property_test`, `history_conflict_unit_test`,
`history_renaming_data_test`, `data_history_settings_test`.

Still red, each a stale expectation and not a load failure (for the test writer, steps 6 and 10):

| Site | What it expects |
| --- | --- |
| `history_alliances_data_test.cpp:342`, `data_history_golden_test.cpp:46`, `:53` | Content hash pins (`fc624a32…`; now `ea3f2582…`), and the fixture hashes of `p3-01-data.txt`: step 10, from `p3_data_reference.py`. |
| `data_history_kinds_test.cpp:411`, `:421`, `:430` | "game/data and the two fixture roots are identical copies": by L-A6 the fixtures keep nine kinds and no new fields, so the test must be narrowed. |
| `history_monsters_data_test.cpp:288`, `:329`, `:415`, `:715` | Nine monsters, 58 tuning fields (61 now), the 0.60.0 `monster_raid` template. |
| `history_relations_data_test.cpp:237`, `:276` to `:278` | Field counts and "last fields" of a monster record and of `history.monsters` (the new optional fields come after them). |
