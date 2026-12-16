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

## Second look (2026-12-13, head 91bc06dc)

Eight worlds at 1024 (seeds 13, 7, 148, 57, 27, 23, 37, 233), territory composite with `--markers --faded`, 32 crops of 128 by 128 cells at 4x. Work files are in `~/.cache/the-unmapped/out/p6-03/critic2/` (`q<seed>.png` are the four-crop sheets). The sea route of seed 13 was not found in two crops of the island, so F7 is not re-judged.

| Finding | Status | Evidence |
| --- | --- | --- |
| F1 ruler runs and 45-degree stairs | Improved. Live roads on open ground are smooth and wander (`critic2-13-junction.png`); old roads are smoothed too. Right-angle jogs remain in mountain ground (see N1). | `critic2-13-junction.png` |
| F2 parallel duplicates | Improved for live roads (merged; seed 148 (480,640), (700,400) show one road). Doubled old roads remain (N2). | `critic2-23-doubled-old.png`, `critic2-37-doubled-old.png` |
| F3 faint on whole map | Still there, less so: cream core with brown casing shows on yellow and orange at 1x in seeds 13, 27, 23; old roads and trails vanish at 1x. | whole maps `r<seed>.png` |
| F4 pass and junction kinks | Improved: junctions are clean in seeds 148, 13 and 233. Kinks remain only in the N1 mountain cases. | `critic2-13-junction.png` |
| F5 old roads like trails or borders | Fixed: a grey cased line, clearly heavier than a trail and unlike a border. | `critic2-57-bridge.png` |
| F6 bridge unclear | Fixed: the lake crossing in seed 57 (720,550) is cased over the water and reads as a causeway. | `critic2-57-bridge.png` |
| F7 sea routes | Not re-judged (not found). | n/a |

(F8, trails: unchanged, light and dotted, no clutter.)

### New findings, most visible first

- **N1. Square corners and a hook loop on roads in rough ground.** Seed 27 window (330,340): a road in the orange mountain region zigzags with 90-degree corners and a small closed hook beside a town (`critic2-27-knot.png`). Seed 7 (760,300) and seed 23 (850,440) show the same square jogs on mountain roads (`critic2-7-mountain-steps.png`). The smoothing is not applied (or is undone) where the route follows steep ground. Seen in 3 of 8 worlds.
- **N2. Old roads are doubled or braided.** Seed 23 (380,380): two grey old roads 3 to 5 cells apart for about 60 cells round a lake (`critic2-23-doubled-old.png`). Seed 37 (580,180): two near-parallel grey lines (`critic2-37-doubled-old.png`). Seed 57 (700,350): a web of six or more old roads crossing and running side by side (`critic2-57-oldweb.png`). The live-road merge was not applied to old roads or to old against live. 4 of 8 worlds.
- **N3. Roads hug region borders for long stretches.** Seed 37 (140,320) runs about 80 cells along a border (`critic2-37-border-hug.png`); seeds 27 (380,170) and 13 (330,240) do the same for 30 to 50 cells. The cream and black lines read as one double line. 3 of 8 worlds.
- **N4. Road beside a river for 100 cells** (seed 23 (720,250)): distinct by colour, but tight; minor.

Good: seed 233 and seed 148 are clean; bridges and fords read as crossings; roads avoid water and bend round lakes.

### Verdict

Good enough to merge, with N1 to N4 as known flaws. First fixes, most visible first: (1) the merge of old roads, and of old on live, so doubled and braided greys go (N2); (2) smoothing of square corners and hooks on mountain routes (N1); (3) a one-cell offset or a penalty for running along a region border (N3).

Crops copied: `docs/reviews/images/p6-03/critic2-57-bridge.png`, `critic2-57-oldweb.png`, `critic2-27-knot.png`, `critic2-23-doubled-old.png`, `critic2-37-doubled-old.png`, `critic2-7-mountain-steps.png`, `critic2-13-junction.png`, `critic2-37-border-hug.png`.
