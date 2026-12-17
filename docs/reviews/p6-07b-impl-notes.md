# P6-07b findable floor and hook polish: implementation notes

Generator engineer, branch `p6/07b-impl`, from spec `docs/specs/p6-07b-findable-floor.md` r3 (sections 3, 4, 6 to 10;
section 16 item 1). Generator 0.52.0, schema 28 (no DDL change), world report v11, history report v23 unchanged.

## Files

- `worldgen/include/worldgen/derive/sites.hpp`: sources 17 to 20, the guard and last-resort constants, the four meta
  keys `prizes.floor_added`, `_guarded`, `_short`, `_unguarded`, ten `PrizesTuning` fields (7.1), `PrizesField::late`,
  the four counts in `SitesResult` and `SiteCheckWorld`.
- `worldgen/src/derive/sites_prizes.cpp`: the census indexes of 4.2 in `PrizeFacts` (capitals, faiths, first temples,
  casters, raids), `lesser_rows` with the misses of pass 1 per dungeon (row and chance), and the class `FindableFloor`
  (4.1 to 4.7: eligibility, offers with R8, the pick key k1 to k12, laying, the guard of 4.6). The 8.4 floor runs
  unchanged when `floor_findables` is 0.
- `worldgen/src/derive/sites_internal.hpp`, `sites.cpp`: the counts and the four meta keys.
- `worldgen/src/derive/site_checks.cpp`: F1 extended to the new keys, F3 (the four counts against the recomputation).
- `worldgen/src/inspect/site_index.cpp`: late prizes keys and the counts read 0 when missing (R-7b-1).
- `worldgen/include/worldgen/derive/hooks.hpp`, `src/derive/hooks.cpp`, `hooks_templates.cpp`, `hook_checks.cpp`:
  five `HooksTuning` fields, `HooksField::late`, `hooks_detail::is_late_key` and `field_of_key` (A7),
  `check_hooks_input` (A3), 6.1 to 6.5, A1 and A2.
- `worldgen/src/data/kinds_roads.cpp`, `kinds_hooks.cpp`: the late fields are optional with default 0.
- `game/data/derive/prizes.toml`, `hooks.toml`: the fifteen fields at the shipped values.
- `worldgen/src/inspect/sites_report.cpp`, `hooks_report.cpp`, `report.hpp`, `report.cpp`: `findable_prizes`,
  `floor_findables = a/s/g/u`, `findable_prizes_hooked`, header v11.
- `worldgen/include/worldgen/version.hpp`: 0.52.0.
- `worldgen/tests/p6_07b_engineer_test.cpp` (new, `worldgen-tests-other`): field counts and defaults, A7, A3, and the
  floor on seed 0 at 512 through the readers. The engineer files of P6-04a, P6-06 and P6-07 were updated for the field
  counts and the v11 header; P6-04a's floor case now writes its scratch root without the late fields (8.4 mode).

The data roots under `worldgen/tests/data/` were not touched: their `prizes.toml` and `hooks.toml` lack the late
fields, so worlds made from them follow the 0.51.0 rules (the test writer decides whether to add them).

## Readings

1. **Fallen fortress for source 16**: as in pass 1, a lair on a town (history site kind 1) or a ruin (derived site
   kind 15) with origin fallen fortress and a town. A first build tested "derived" before "ruin" and never offered source 16 at a
   derived ruin; the comparison with the prototype found it (seeds 0, 1, 2, 6, 9, 13, 14).
2. **8.4 mode** (`floor_findables` 0): the four counts are 0 and F1 requires them 0 when `floor_item` is 0.
3. **5r** is offered whatever `smithwork` is (only misses need p > 0, 4.3 step 1); its k12 is −`smithwork`.
4. **Y_s**: the year of `ruin_event`; with none, `ruined_year`; with neither, no bound.
5. **Class weights**: classes of weight 0 are left out of the weighted draw (kinds and weights in class order).
6. **Levels of a barrow** keep the as-built P6-04 rule (spec 4.7 "unchanged"; P6-04a 9's table differs from the code).
7. **F1 and F3** check their keys in key order; messages `meta: prizes.<key> is <v> while prizes.floor_item is <w>`
   and `meta: prizes.<key> is <v> and does not fit the prizes`.
8. **T21's ruin** (6.3): when both ends have fallen, the `from` end is the ruin.
9. **Faction cap** (6.4): a T25 candidate refused for a faction is not a row, so the hooks floor (P6-07 7.2, "T25
   candidates not yet rows") may still take it; it counts in `hooks.capped` either way.
10. **A3**: `artifact_holding` is checked non-strictly by artifact (grouped), `event_value` strictly by (event, seq),
    `dungeon` by site, the rest by id. The stage runs it after `check_place_world`; the reader too, and
    `chronicle_tables_problem` returns its error as `quest_hook: hooks: …`.

## Identity (11.1)

Shipped seeds 0 to 19 at 1024 against `out/p6-07/tests/w051/`, table by table: every world passes. In the 9 worlds with
four or more findables, `dungeon` and `dungeon_prize` are unchanged; elsewhere only `meta`, `dungeon`,
`dungeon_prize`, `quest_hook` and `quest_hook_param` differ. Scripts in `out/p6-07b/impl/scripts/`.

## Prototype comparison

On the 45 thin seeds among 0 to 99 (F < 4 in `g3-<seed>.jsonl`), each pick compared by site, source event, class,
quality, realm, figure and guard: 42 seeds identical. Seeds 46 and 80 are identical too (the script flagged a dungeon
that already had a monster and was rightly not guarded). Seed 25, pick 4: I lay a quiet-lair item at site 2, a lair
that ended in 5685 whose `monster` 2 no longer has `lair_site` 2; the prototype requires a monster whose lair is the
site. Spec 4.3 takes origin(L) from `L.monster` first, so site 2 is eligible and wins the site-id tie. The spec wins.

Over 54 worlds (seeds 0 to 19 and the thin seeds): no world short, at least 4 findables in every world, 93 items added
(0 to 4 per world), 91 guards given, none unguarded.

## Cost

Whole generation at 1024, seeds 0 to 2, one after another: 14.62 s wall at 0.51.0, 14.67 s at 0.52.0 (noise on a
shared machine). `report` on a 1024 world, with the floor recomputed by the reader, 0.9 s.

## Builds

`linux-gcc-release` and `linux-clang-debug` (fresh configure, 558 targets) build with no warning; the determinism lint
and its self-test are clean.

## Older tests (not fixed, for the test writer)

Full default suite on `linux-gcc-release`: 160 of 176 entries pass. The 16 that fail, all from version pins, hashes that
cover `meta` or the data root, or tables this stage is allowed to change:

- Version pins (`GENERATOR_VERSION == "0.51.0"`, `worldgen-cli 0.51.0`, report header v10, engine version tables):
  `-other` (`data_history_golden_test`, `db_writer_reader_test` empty meta), `-alliances`, `-figures`,
  `-guilds-golden` (`fa03aapi::engine_is_038()` does not know 0.52.0, so `drive_permille` is looked up and throws),
  `worldgen-cli-tests-passes-climate`, `-conflict`, `-other` (`cli_conventions`, `cli_geography`),
  `-history-settings`, `-resources-generate` (meta list).
- Hashes over `meta`, the data root's content hash or whole reports: `-history-report` (fixture tables and report
  hashes), `-timeline`, `-markers`, `-browser`, `-relations`, `-other` (`db_determinism_test` golden worlds),
  `worldgen-cli-tests-other` (`cli_golden_test`, `cli_audit_test` report of seed 0).
- `-hooks-golden`: the P6-07 identity golden's `dungeon` line for roads-sea 8 at 512, a thin world (allowed by 11.1).
- `-ferries`: the ferry data root must equal `game/data` but for `routes.toml`; `hooks.toml` and `prizes.toml` now
  differ (copy the two files into `worldgen/tests/data/ferry/derive/`).

## For the determinism auditor

- `FindableFloor` (`sites_prizes.cpp`): every map and set is ordered; candidates are scanned in ascending site id with
  a strict `<` on the twelve-term key; the per-pick counts are `std::map`s. The forced re-run of `lesser_rows` for a
  laid miss or 5r must reproduce the offered row (asserted with a `FatalError`).
- The class draw filters weight-0 classes before `history::weighted`; the guard weights use `checked_mul` and
  `checked_add`.
- `check_hooks_input` runs in the stage and both readers; the reader maps its message to `quest_hook:`.
- The late fields default to 0 in the schemas and in the readers (R-7b-1): a 0.51.0 world reads back under its own
  rules (checked: `report` on `w051/shipped-0-1024.db` passes and prints `floor_findables = 0/0/0/0`).
