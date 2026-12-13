# P6-03 road network: world critic (generator 0.45.0)

Eight worlds at 1024: seeds 42, 13, 7, 57, 63, 148, 101 (generated; only the report block read) and 177. Crops are 128 by 128 cells at 4x nearest (`docs/reviews/images/p6-03/critic-*.png`).

**Verdict.** The roads now read as roads: smooth, bending round hills, kept off the water, with a dark casing that sets them apart from rivers and borders. Two things keep it short of good: long ruler-straight and 45-degree runs, and a thin whole-map presence on pale or orange territories. Neither blocks the merge.

## Findings

**F1. Ruler runs and 45-degree diagonals with stair steps remain (7 of 8 worlds; clearest seed 7 window (520,400) and seed 13 window (780,380)).** Seed 7: a road runs about 45 cells on an exact diagonal with stair steps (`critic-s7-diagonal.png`). Seed 13: a road runs about 100 cells vertical, then jogs 45 degrees at a region border (`critic-s13-ruler.png`). Old roads are worse: dead-straight lines (`critic-s42-oldroad.png`, `critic-s7-diagonal.png` horizontal). Fix: apply wander and smoothing on straight stretches longer than about 20 cells, also to old roads. Blocking: no (the strongest candidate to fix first).

**F2. Parallel duplicate roads a few cells apart (seed 148 window (480,640), seed 148 window (700,400), seed 7 (760,300); 4 of 8 worlds).** Two roads run side by side 3 to 10 cells apart for 40 or more cells (`critic-s148-parallel.png`); in seed 7 a road loops 30 cells round to rejoin itself (`critic-s7-orange.png`). Reads as a mistake, not a second route. Fix: raise `shared_permille` or snap a new road onto an existing one within 6 cells. Blocking: no.

**F3. Roads are faint on whole-map view (all 8 worlds).** At 1x a road is a thin tan line; on yellow, ochre and orange territories it nearly vanishes (seeds 42, 63, 148 whole maps). In a crop the casing carries it, and on orange (`critic-s7-orange.png`) the core and the territory differ little. Roads still differ from rivers (blue) and borders (black); the check at crop scale passes everywhere. Fix: draw a one-pixel darker casing at low zoom, or a lighter core on warm territories. Blocking: no, the viewer can zoom.

**F4. Pass and junction kinks (seed 7 (520,400) lower right, seed 148 (700,400) jog).** Zigzags of 5 to 8 cells at a pass and at a region border. Fix: smooth across junctions. Blocking: no.

**F5. Old roads read close to trails and thin borders (seeds 42, 148, 57).** A pale tan thin line; confusable with a trail or a faint border (`critic-s42-oldroad.png`). It does read as old and unmaintained. Fix: make it dashed or darker grey. Blocking: no.

**F6. The lake bridge on seed 57 (783,610) is not clear.** The crossing north of the lake town (`critic-s57-lake.png`) shows only as a pale line over the water (old-road colour) with no case, so it looks like a line in the water, not a bridge. The live road beside it stays on land. Fix: give a bridge cell a casing on its two sides, over water. Blocking: no, but worth fixing before the ruling goes to Paul.

**F7. Sea routes are thin (seed 63 the only world of eight with one; 1 route).** The dashed line (`critic-s63-sea.png`) is readable, plausible and clear of land, but it hugs the coast and its end is far from the harbour glyph. Fix: end it on the quay cell. Blocking: no.

**F8. Trails are many but light (155 to 216 per world; 2 to 4 settlements unjoined, 7 to 15 untraced in 6 of 8 worlds).** Dotted brown trails do not clutter, join most towns and are clearly lighter than roads (`critic-s63-sea.png`). On green and dark ground they are weak. Trails beside a road are rare. No fix needed.

## What works

- Coasts: `road_beach_permille` is 0 or 1; every coast road keeps inland (seeds 13, 42, 148).
- Roads bend round hills and lakes and follow valleys (`critic-s42-good.png`, seed 148 long road: a reasoned arc, detour p90 4393 but visible only as a gentle curve).
- Fords and bridges show where a traveller expects, over rivers.
- Roads are distinct from rivers at every crop; trails, roads and old roads form three clear weights.
