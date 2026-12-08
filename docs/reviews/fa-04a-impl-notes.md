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
