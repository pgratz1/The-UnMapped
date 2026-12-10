# FA-04a implementation notes (generator engineer)

Spec: `docs/specs/fa-04a-orders-in-battle.md` r1, with the interim choices of its section 16. Generator 0.41.0,
schema 20 unchanged, history report v21. These are the readings taken where the spec left a choice, numbered for the
lead.

## Readings

- **I-1 (3.6, the emblem loop).** Attempts t = 0 to 15 reject a used emblem (any earlier order of the world, any
  state) and are otherwise the built test; attempts t = 16 to 31 are the built loop without the emblem test. The
  built fallback (the stem with a numeral) runs over the attempts 16 to 31 only, the "built loop"'s own attempts; an
  attempt of 0 to 15 rejected for its emblem is never a fallback stem.
- **I-2 (3.3, `ruin`).** `ruin` is `settlement_ending_code(kind of ruin_event, kinds of its causes)`, the function
  the engine uses for `settlement.ending`. A seat town that is not standing with `ruin_event` 0 gets 5, as the
  engine's ending code does for an unknown ruin event (no faded settlement exists since P5-06).
- **I-3 (4, `drop_next_`).** `apply_realm_ends` collects the realm ends from `end_cursor_` and runs `endings`, but
  does not put the realms into `drop_next_` directly: they wait in `drop_later_` and join `drop_next_` at the start
  of the pantheon's next pass, after that pass's own drop. So a fallen realm's regard pairs drop at the step after
  the pantheon's next pass, as when `read_log` reads the ending. Taken literally ("`drop_next_` += that
  civilization") the pairs would drop at the start of the very next pass, before `read_log` reads that pass's deed
  events, which could add a pair for the ended realm that is then never dropped.
- **I-4 (11, O14).** O14 runs after O7 to O12 and before O13 (so a corrupt 137 reports first). Its "neighbour" is
  read from table `region_border` (both directions): `OrderTables` gains `borders`, read by both history readers with
  `db::read_region_border_rows`.
- **I-5 (5, the seam).** The test-seam constructor applies the one data check that can reach `hunt_founder` with the
  ruler fit (`ruler` in `founders.hunt`), with the data check's message text; the other checks of `orders_founder`
  work on words, which the seam does not have.
- **I-6 (2, the budget).** A group whose chosen order is skipped for the Q4 budget is read all the same:
  `parts_seen_` moves past it (the spec's "Then `parts_seen_` = the last battle read").
- **I-7 (1.2, the master).** "standing(M) = 1" is `FigureView::standing(M).status == 1` for M = M(o, Y) as
  `master_of` (alive by `brief`).
- **I-8 (3.4, exposure).** Every open war of `wars()` counts, independence wars included; the owner is the region's
  owner in the state at the choice.
- **I-9 (11, older catalogues).** The new parts of O7, O8, O9 and O11 run only when the event has the new value
  (`value` returns -1 otherwise), so a reader given an older catalogue keeps the FA-04 checks.

## L-O10, the traced cause confirmed

On the 0.40.0 tree with the exemption removed, `P5-11a 13, 16 item 8: artifacts-small-a ...` fails with
`8: temple 44 of ended faction 12 open, 8: temple 47 of ended faction 12 open` on seed 1. The world: e930
`civ_conquered` (3030, c2 by c4, conflict's T6); e936 `artifact_corrupted` (3031) whose deed is e937
`cult_suppressed` of fa12 by c6 (3031, T3, causes e813 and e936); fa12 ended 3030 by e930 with code 2 (the T4 of 3031
closed c2's row after the suppression had closed c6's); si44 and si47 ended 3031 by e937 with code 8. With the fix
(`apply_realm_ends` in `deed_suppress`) and no exemption the same case passes on 0.41.0, as do the
`-pantheon-property-*` and `-artifacts-p511a-property-a` entries.

## Checks run

- `linux-gcc-release` and `linux-clang-debug` build with no warning; determinism lint: 0 findings.
- Section 1, terms at 0: with the four fields at 0 the battle list of every side is empty, so the win chance is the
  built formula (algebraically: with m = 1000 the one formula is `battle_permille_of`). On seeds 0, 1 and 2 at 512
  against the 0.40.0 binary: with the orders off (`enabled` 0 in both) every history table is identical (the catalogue
  tables `event_kind*` excluded, which gain the new values and templates); with the orders on and the four fields at
  0 the event table is identical up to the first 137 the 0.40.0 world wrote (seed 0 e337, seed 1 e255; seed 2 has none
  and differs only in `event_value`, the new values), since with no term no part is recorded and no 137 is written.
- With the test adapters' `GENERATOR_SPEC` set to 0.41.0 for the run only (not committed: the test writer's), the
  default `ctest` on `linux-gcc-release`: 74 of 117 entries pass, among them every invariant suite of the orders,
  pantheon (P5-08 invariant 8 with no exemption), faiths, depths, vassalage and `-artifacts-p511a-property-a`. The 43
  that fail do so on changed bytes only: golden hashes, golden stats and fixture report lines, the report header v20,
  the version literal 0.40.0, the content hashes of the data roots, the catalogue counts of kinds 136 to 140 and FA-04's
  templates (`history_orders_data_test.cpp`), the stats' positions (`history_report_blocks_test.cpp` 684), and
  `p3_06_conflict_support.hpp` 709, whose list of a battle's cause kinds must admit 136 and 139 (spec 11, "Amended
  older checks").
- A first look at the starting values (for the calibration, not a measurement): shipped seeds 0 to 3 at 1024 give
  1 to 5 137s a world, all at the seat, 10 to 22 battles citing an order, and no decisive 137 (also none on seeds 0
  to 2 at 512); with the fields at their maxima (500, 500, 0, 1000) seed 0 at 1024 writes two decisive 137s, so the
  rule works and OB3 (at least 25% of worlds) is for 10.2's step 3. A decisive part is also lost when the same order
  already has a 137 for that war (2: one per order and war).
