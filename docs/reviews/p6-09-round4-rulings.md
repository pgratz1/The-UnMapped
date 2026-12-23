# P6-09 site plans: lead rulings for round 4

From Paul's answers of 2026-12-23 to the world critic's review. Each ruling amends spec r2 as amended by the round 2
and round 3 rulings; the as-built spec records them. Engine and reference implement them separately from this text.

## R4-1 Prizes before size (Paul, Q-P6-09-11: "prizes are more important than size")

`great_rank` ships as **1**: candidates are ordered largest (prizes, T, -owner id) first. The rule of R3-2 is unchanged.

## R4-2 Up to three great dungeons (Paul: several are welcome; the great matter and smaller quest lines use them)

New tuning field `great_count`, appended last after `great_rank` (required; range 1 to 8; meta key
`structures.great_count`; shipped **3**). 42 fields, 53 `structures.*` meta keys.

1. The **first** great dungeon is chosen exactly as in R3-1 (it is the floor: every world with a candidate has one).
   `structures.great` is its id, as today.
2. **Further** great dungeons, until `great_count` are chosen in all: the remaining **worthy** candidates are taken in
   their order, and each that is **fit** (R2-1: built with `great` = 1 it stores at least `great_min` rooms that are
   not collapsed; with `great_min` 0 every candidate is fit and no trial is made) is chosen. A candidate that is
   unworthy or unfit is never a further great dungeon; there is no fallback, so a world may have fewer than
   `great_count`.
3. Every chosen structure has `great` = 1 and is built as a great dungeon (9.5). A trial that is not chosen is undone
   as in round 2. The stored world must not depend on the order in which trials are made: a structure's rows are
   those of building it, with its final `great` value, in the build order the engine already uses. Say in your notes
   how ids and row order are kept independent of the trials.
4. ST3 becomes: `great` is 1 on at most `great_count` rows; the row `structures.great` names has `great` 1; the reader
   recomputes the whole set. The report's `[structures]` block names every great dungeon, the first one first.
5. No draw is added and no key changes. `floor_great` 0 gives none at all. `great_count` 1 gives exactly round 3.

## R4-3 Quarters on more levels (Paul: "bigger underground areas", for dwarven holds and goblin warrens alike)

`quarter_pop_2` ships as **1000** (was 3000) and `quarter_pop_3` as **3000** (was 8000). Data, the defaults in
`structures.hpp` and the mirrored constants only; the rule of 10.3 is unchanged.

## R4-4 Test side only

`-slow-sky` (`derive_sky_p608d_property_test.cpp:200`) compares an identity golden that does not exclude the tables
added by this stage: limit the comparison as the other identity tests do. (The three older stale slow identity goldens
stay for P6-10.)

## Not changed in round 4

- Dwarven halls that overlap gallery bands on one level (critic F3): P6-10, by the lighter fix (a gallery whose band
  crosses a hall drops a level). Paul, 2026-12-23: fine for now; the aim is multi-level, interesting dwarven holds.
