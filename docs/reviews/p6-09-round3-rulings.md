# P6-09 site plans: lead rulings for round 3

After the determinism audit (pass) and the world critic's review (`p6-09-site-plans-world-critic.md`, F1). Each
ruling amends spec r2 as already amended by `p6-09-round2-rulings.md`; the as-built spec records them. Engine and
reference implement them separately from this text.

## R3-1 The great dungeon must be worth delving (spec 9.5, R2-1, floor F1)

A candidate of 9.5 is **worthy** when its owner's `dungeon` row has an inhabitant (`inhabitant_type` not 0) or a goal
(`goal_type` not 0), or when the structure is not in use (its `state` is not 1). A working mine of a living hold with
nobody and nothing in it is not worthy.

The choice of R2-1 is made in two passes over the candidates in their order:

1. Over the worthy candidates only: the first fit one; when none is fit, the worthy candidate with the most rooms that
   are not collapsed (ties: earlier in the order).
2. Only when no candidate is worthy: R2-1 as built, over all candidates.

So a worthy candidate always beats an unworthy one, also a small worthy one against a large empty mine. Trial builds,
the restoring of counters, `great_min` 0 and `floor_great` 0 behave as in round 2 (with `great_min` 0 the first worthy
candidate is chosen without a trial; when none is worthy, the first candidate). No draw is added and no key changes.
ST checks recompute the choice the same way.

## R3-2 The order of candidates is a tuning field (spec 9.5; Paul's open question Q-P6-09-11)

New tuning field `great_rank`, appended last after `great_min` (required; range 0 to 1; meta key
`structures.great_rank`; shipped **0**). 0: the order of 9.5 as built, largest (T, prizes, -owner id) first. 1:
largest (prizes, T, -owner id) first. T and prizes are as defined in 9.5. The shipped value stays 0 until Paul answers.
Both values need test coverage (a hand grid for value 1 is enough).

The tuning now has 41 fields and 52 `structures.*` meta keys. Every test data root that carries `structures.toml`
gets the new field.

## R3-3 Audit advisory A8 (no world byte)

Include `<iterator>` where `std::prev` is used, and remove the two dead stores in `structures_draw.cpp`.

## Not changed in round 3 (carried to P6-10 or to Paul)

- Critic F2 (most goblin holds are one hall and four galleries on one level) and F3 (dwarven halls and gallery bands
  overlap on one level; from the P6-08c plans): put to Paul.
- Critic F4 to F10 and F12; audit A1, A2, A5 to A7 and A9. Audit A3 and A4 are corrections for the as-built spec.
- F11: the target "a burrow between two structures" is dropped; the rule stays.
