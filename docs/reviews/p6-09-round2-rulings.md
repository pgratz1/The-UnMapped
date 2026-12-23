# P6-09 site plans: lead rulings for round 2

After calibration (`p6-09-calibration.md`) and a first look at the pictures. Each ruling amends spec r2; the as-built
spec records them. Engine and reference implement them separately from this text.

## R2-1 The great dungeon must be large (spec 9.5, target SS11)

New tuning field `great_min` (shipped 12; 0 switches the rule off; meta key `structures.great_min`). The candidates of
9.5 are taken in their order (largest (T, prizes, -owner id) first). A candidate is **fit** when, built with `great`
= 1, it stores at least `great_min` rooms that are not collapsed. The great dungeon is the first fit candidate; when
none is fit, the candidate with the most such rooms (ties: earlier in the order). A candidate that is not chosen is
built as an ordinary structure, exactly as if it had never been tried. No draw is added and no key changes. ST checks
recompute the choice the same way.

## R2-2 Every level of a major catacomb holds burials (spec 9.3)

The ordinal of a tomb with no row, the k-th such, in a major catacomb is `1 + (k mod T_c)` (was `1 + (k mod (T_c - 1))`).
The notable dead still lie deepest; the plain line fills every level, the deepest included.

## R2-3 Rough outlines do not taper long rooms to points (spec 7.8)

Both cuts of a corner are bounded by the room's shorter side: with `S = max(1, min(Lf, Lr) div 3)`,
`cf_c = 1 + pick(draw(K_O, w, kappa, b_i, 2c), S)` and `cr_c = 1 + pick(draw(K_O, w, kappa, b_i, 2c + 1), S)`.
Keys are unchanged. (A gallery 2 m wide and 40 m long now loses at most 1 m at each corner.)

## R2-4 Drawing only (no world byte): `render --site-plan` and `--hold-plan`

- A hold's hall and quarter rooms (rooms with `part` > 0) are drawn with the outline of their plan part, not its
  bounding box; a room on another level is drawn only as the faint outline it has today.
- The default scale is the largest whole scale at which the picture is at most 1600 px wide and 1200 px high, at
  least 1 and at most 32; `--scale` accepts 1 to 32.
- An item glyph is at least 5 px across at any scale.

## Not changed in round 2

- Burrows into a neighbouring structure occur in no default world of 200 (tombs of one town already share one
  necropolis, so separate neighbours on one plan are rare). Kept as built; reported to Paul.
- The great dungeon is a mine in 155 of 200 worlds. Put to Paul (Q-P6-09-11).
- `ground_relaxed` 4.3% against 3% follows P6-04's placement; bound restated to 5%, as for P6-04.
- Plain barrows stay one chamber (7.7); the crypt median target is restated to crypts of more than one room.
