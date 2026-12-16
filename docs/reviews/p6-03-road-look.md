# P6-03 road look (tuned by eye, generator 0.45.0)

Seeds 42, 13, 7 at 1024, territory with markers, crops of 128 cells at 4x. Detour p50/p90 are per mille of the straight distance (seed 42 / 13 / 7). Candidates written p/c = `wander_permille`/`wander_cells`.

| Candidate | p50 | p90 | Judgement |
|---|---|---|---|
| 300/8 (baseline) | 1310/1100/1611 | 1830/1566/1818 | Long ruler-straight runs, 45-degree kinks. |
| 600/8 | 1310/1107/1585 | 1845/1585/1840 | No visible change. |
| 600/12 | 1310/1111/1537 | 1807/1559/1794 | A few extra jogs; still ruled. |
| 900/12 | 1320/1111/1554 | 1817/1551/1776 | Marginally softer. |
| 900/16 | 1335/1100/1544 | 1837/1548/1726 | Chosen: slightly more bends on the coast and hill crops, no cell-scale jitter. |
| 1000/16 | 1334/1104/1550 | 1865/1548/1717 | Like 900/16. |
| 1000/24 | 1286/1093/1533 | 1793/1548/1857 | Right-angle jogs appear. |
| 1000/32 | 1310/1104/1495 | 1787/1568/1859 | Worse: long straight arms joined by right-angle jogs. |
| 1000/48 | 1310/1098/1590 | 1774/1572/1768 | As 1000/32. |
| 700/32 | 1310/1104/1511 | 1776/1556/1867 | Straight, with a few jogs. |

## Choice
900/16, chiefly because nothing is clearly better: it adds a little bend and no jitter. Detour medians are unchanged by any pair (seed 42 1.31 to 1.34, seed 7 1.5 to 1.6, outside 1.10 to 1.30; the p90 is under 2.5 everywhere). The detour comes from terrain, not from the field.

## Still wrong
No pair removes the ruled look. Two causes the two values cannot reach: (1) the eight step directions make a straight line cheapest on flat ground whatever the field, since a bend costs extra steps that a surcharge of at most one step's cost rarely repays; (2) `shared_permille` 650 makes a road re-use an earlier road, so the second road copies the first one's straight run. Raising the field only adds right-angle jogs (1000/32).
A rule that would work: a smoothing pass over the stored points, after the trace and before storage, that replaces runs of cells by a cubic through every Nth point (keeping the ends, towns, fords and bridges, and never moving a point into water or above the grade limit), or a larger neighbourhood of step directions (16 knight moves). Evidence: `images/p6-03/w900-16-s42-flat.png` against `base-s42-flat.png` (the Y-shaped road is straight in both). Images in `docs/reviews/images/p6-03/` (seed 42 crops flat, hill, coast; baseline and 900/16).
