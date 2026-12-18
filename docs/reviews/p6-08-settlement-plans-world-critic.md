# P6-08 Settlement plans: world critic review

Date 2026-12-18. Generator 0.54.0 (release build of branch `p6/08-settlement-plans`). Material: seeds 0 to 11 at 1024, freshly generated (1,358 plans), 45 plans rendered at scale 3 under `~/.cache/the-unmapped/out/p6-08/critic/png/` (names `<founder kit>-k<kind>-w<seed>-p<plan id>.png`; plan id = rank, settlement id is given below as `sid`). Counts come from `plan_part` rows decoded in Python (`~/.cache/the-unmapped/out/p6-08/critic/rows.json`). Settlement kinds as in the rows: 1 hamlet, 2 village, 3 town, 4 city, 5 hold or keep.

## 1. Verdict

The frame is sound and the six kits are told apart at a glance (dwarf, orc, human and goblin especially), but most towns and many cities show no landmark at all, landmark plots float beside the streets instead of standing on them, and a 22,000-person city is a bare fan of lines; as places to explore they are thin until P6-08b adds house lots and landmark access.

## 2. What works

- Race silhouettes are distinct: orc rotated palisaded grid (w6 p75), human round or fan walled radial-concentric (w11 p77, w1 p81), goblin spoked wheel (w8 p7, w7 p20), elf loose contour tangle with no wall (w10 p1, w2 p70), faerie tiny ring with four gates (w3 p68, w0 p66), dwarf small walled gate court with a hatched hold around it (w0 p62, p31).
- Ground is respected: footprints stop at coasts and lakes, walls break at rivers (water gates), streets bridge rivers in dark grey (w11 p77, w1 p81, w6 p75), harbour towns get quays (w0 p1, w3 p1), main streets run to gates where roads arrive. Plots on water: none seen. No empty plan, 4 unplaced landmarks in 12 worlds, no street to nowhere beyond the intended blind lanes.
- Rivers through a walled town read well (w1 p81: the river runs under a wall gap and three bridges, seat on the bank).

## 3. Findings (most serious first)

### F1. Landmark plots do not stand on the street network. Fix before merge or first thing in P6-08b.
Paul's point, measured on 331 landmark plots (uses 11 to 15; burial grounds left out) in seeds 0 to 11. A street is counted as touching when a street sample lies within half its width plus 2.5 m of the plot edge, or the plot meets the square.
- A street or lane crossing a landmark plot: 0 of 331 (the raster marking works; the one pair of crossings in the human count was the burial ground, left out).
- A landmark plot touching no street and no square: **145 of 331 (44%)**. By use: seat 56 of 120 (47%), temple 16 of 57 (28%), guild house 42 of 88 (48%), order house 30 of 65 (46%), library 1 of 1. By settlement kind: towns 91 of 242 (38%), holds 32 of 38 (84%), cities 8 of 14 (57%), villages 14 of 36 (39%). By founder kit: goblin 76 of 141 (54%), faerie 11 of 26, dwarf 34 of 39 (87%), elf 16 of 83, human 18 of 40, orc 0 of 17 (the grid always reaches).
- Seen: seat in w11 p77 (red, in the north wedge, no street within 40 m), human city w4 p69 (red seat beside, not on, the radial), goblin w8 p7 (five of seven plots unreached), elf w10 p1 and w0 p1 (orange and teal plots in a field), dwarf w0 p31 (three plots around the gate court, no street).
- Cause: the main streets and ring are laid before plots; plots then take any free slot (11.2) and nothing links them afterwards (lanes only ensure a lane meets a street, not a plot). Recommendation: P6-08b, but the stage's own claim "plots touch streets" should be made an invariant now: after 11.2 add one short access lane (use 5) from each unreached landmark plot's nearest edge to the nearest laid street or square, or prefer slots within `width/2 + 3` of a street (add as the first key of the preference). Also report the untouched share as a meta counter.

### F2. Most towns and many cities have no landmark, and no square, at all. P6-08b (floor concern).
- Standing towns: 410 of 495 have no landmark (83%) and 369 of 495 have no square; standing cities 28 of 35 with no landmark; holds 103 of 122 (84%). 759 of 1,358 plans have no square.
- Only 52 plans of 1,358 hold three or more landmarks (goblin 21, elf 18, human 6, dwarf 5, orc 1, faerie 1). Human and orc plans only ever show seat, temple, a guild or order house; library 1 in the whole sample; no harbour building, market, gate tower. "Human/orc cities few landmark kinds" confirmed.
- Worst: human city w4 p101 (sid 101, pop 22,853): fan of 10 streets, wall, four gates, **no seat, no square, no plot, nothing**, and a half footprint pushed to a lake shore (see F5). Human city w1 p81 (sid 81, ruin) likewise only a square. Goblin city w7 p20 (sid 20, pop 7,130) and dwarf town w0 p62 (pop 4,579) are lines only.
- The "no boring worlds" floor is not met per plan: a world's largest settlements can be empty outlines. Recommendation: floor per plan of kind 3 and up: a square (retry smaller down to 6 m, then at the centre ignoring the grid) and, when the settlement is a capital or holds a temple site, its plot, plus the F1 access lane.

### F3. Dwarf holds are unreadable without a key. P6-08b (or viewer legend now).
Dwarf w0 p31 (sid 31, kind 5, pop 5,770) and w0 p62: the whole picture is a 20 m walled ring with two or three 8 m stubs, the pale centre square, and a huge hatched disc around it (radius 50 to 80 m) split into wedges. Hall plots (red, purple, teal, 25 to 35 m) sit in the hatched area, much larger than the court itself, so a viewer reads them as buildings outside the gate. The hatching is the "below" claim, drawn in the same tan as the ground, with no legend note, no depth, no stair or tunnel. What is above (the court) is under 5% of the drawn area. Recommendations: draw "below" parts in a clearly different fill (dark with a rim), label them in the legend, and in P6-08b give halls and tunnels as outlines inside the hatch; also draw the court larger or the below smaller, since a "town" of 4,579 people with a 10 m court is hard to believe.

### F4. Orc and goblin forms: confirmed, plus detail.
- Orc w6 p75 (sid 75) and w2 p99: main streets run diagonally (the rotated "axis") across the grid as a second, crossing system; at the centre they pile up into a thick dark knot with bridges (grey blobs) over the river. The grid itself is a rotated square, good, but looks like a stencil with a wall box; no gate tower, no yard. Orc hold w0 p89 is the same grid boxed in a 70 m square with the river through its middle.
- Goblin spoked wheel w8 p7, w7 p20: lanes are radial dashes that never join a ring, an unwalled town has no boundary but hatching; the warren wedges (hatched sectors) run out beyond the wall. Goblins make 330 of 495 standing... no: 330 of the 806 plans of kind 3 are goblin, so the wheel is the most common town picture in the sample. Dullest village: goblin w1 p31 (sid 31, pop 1,209) and w11 p143: three spokes, three gates, nothing else.
- The two most alike: **elf and faerie** (both loose unwalled curved street rings with few landmarks; w4 p57 elf village and w3 p68 faerie village differ mostly by size) and, at village scale, **goblin and elf**. Human and orc cities differ (radial against grid) but share walls and gates and read as the same "walled town" at small scale (orc k2 w9 p95, sid 96, is a human-style radial: it is a human-founded plan under an orc owner, fine, but nothing shows the owner).

### F5. Odd shapes and slivers.
- Centre on a shore: human city w4 p101 (sid 101) is a half-disc against a lake, a gate and a straight wall segment on the water line; footprint/nominal disc = under 0.5 in 237 of 1,358 plans and under 0.25 in 13. The worst: orc hamlet w9 p104 (sid 105, ratio 0.03) and w9 p105 (0.09): a 3-street hand. Cities in this group: w4 p34 (0.15), w2 p66, w5 p85.
- Human city w11 p77 (sid 77): vertical straight wall edge down the lake shore, river passes as a shaded channel under the wall, a good picture otherwise.
- Elf w2 p70 and goblin w7 p20: field-gate and street stubs end at nothing; streets run in dead-end spurs on both sides. Acceptable as lanes but the main-street fans have no cross links.
- Elf field gate onto a shore: confirmed in w0 p1 (the west yellow gate at the water, a field gate with no landing).
- Ruins are not visible as ruins: w1 p81 (decay 1) and w2 p21 (decay 4) render like standing towns. If the viewer meant to show decay, it does not (check the 2D drawing; the plan row carries `decay`).

### F6. Gates and streets are mostly coherent
Gates sit where roads arrive; the main street follows the road bearing; a trail gate is narrower. Harbour towns have the quay lead and a dark quay line (elf w0 p1, w3 p1) but the lead tangles into the ring at the water (two bridges, one over the other). House lots missing: every block is empty fill, so a town reads as "walls and avenues". P6-08b.

## 4. Patterns across seeds (seeds 0 to 11, 1,358 plans)

- Walled shares: human 61 of 71 towns walled, all 34 cities, all dwarf holds; goblins 14 of 330 towns; elves 4 of 50.
- Parts per plan: village 11 to 14, town 15 to 30, city 33 to 35; average streets human 12, orc 16 to 24, goblin 5, elf 7, dwarf 3 (a dwarf town has 3 streets).
- Landmark share: plans with zero landmarks in kind 3 and up: goblin 306, human 88, dwarf 85, orc 32, elf 28, faerie 2.
- Landmarks per settlement of kind 3: 83% none, 7% three or more.
- Rays cut (footprint clipped by water, neighbour or slope): 3,642 across 12 worlds, about 2.7 per plan.

## 5. Suggestions (rules and parameters)

1. Add the F1 access lane or slot preference, and a meta counter `plans.landmarks_unreached`; target under 10%.
2. Floor per plan (F2): squares for every town up and a plot for every known site of the town; the capital always has a seat plot.
3. Dwarf: below drawn distinctly (F3); court size scaled with population; wall only the court as now.
4. Orc: the main street diagonal should follow the grid axis (rotate the axis to the nearest grid line) so the grid is the only system.
5. Goblin: add a ring or a cross lane that joins the spokes; vary spoke count by population.
6. Elf: gate onto a shore: drop field gates whose outward 32 m touches water (L-P19 uses 16 m).
7. Shore-centred cities (F5): when a footprint ratio is under 0.4, allow the centre search to try offsets away from open water up to 80 m, or keep the plan but rotate the axis inland.
8. Ruins: draw by decay (broken walls, no fill) in the 2D picture.

## 6. Disposition

| Finding | Recommendation |
|---|---|
| F1 plots away from streets (44%) | fix before merge (an invariant or counter), full lanes in P6-08b |
| F2 empty towns and cities | P6-08b, but a floor now for capitals |
| F3 dwarf hold unreadable | P6-08b, legend now |
| F4 orc and goblin forms | P6-08b (known) |
| F5 shore slivers and ruin look | P6-08b / accept |
| F6 gates, streets, quays | accept |
