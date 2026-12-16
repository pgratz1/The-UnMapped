# P6-06a ferries and mark sizes: world critic

Generator 0.50.0. Worlds: seeds 0 to 11 at 1024 (shipped data); seed 57 at 1024 and seeds 251, 321 at 512 with `worldgen/tests/data/ferry`. Crops are in `/home/pgratz/.cache/the-unmapped/out/p6-06a/critic/` (c1 to c10; worlds deleted). Rendered with `render --composite territory --markers`, scale 4 or 8, and the engineer's viewer pictures.

## Verdict

The sizes are now right in the data and the ferries are traced sensibly, but a player cannot see either: the mark tints are too faint for size to read, and the ferry crossing is a hairline that a reader will miss.

## What works

- Sizes follow the dead. In the 12 worlds every world has 7 to 10 distinct radii among kind 6 marks (radius 1 to 10), where before most raids looked alike. Refuge radii run 4 to 16 and the long-standing one (seed 10, 826,183, 2,578 years, radius 16) is the biggest mark in the world.
- Ferries land at sensible shores. Seed 57: the roads from the north reach island town Git (781,593) by one short crossing and three roads share it (c6). Seed 251 and 321: crossings are short, at narrows, with no needless open-sea leg. The road is never drawn over water, as Paul asked.
- Jogs in the land legs read as character (c8).
- The dark dashed crossing is not mistaken for the white sea route in the viewer (ferry-high-zoom.png).

## Findings

**F1. Mark tints are too faint to show size (drawing only).** Seed 9 (722,530, 32 stacked marks, c1), seed 10 raids at 551,379 (c4), the refuge at seed 10 (c3) and seed 9 (647,603, c2): a radius 5 raid is a barely warmer smudge, a radius 16 refuge a faint pink disc on rock. On a coloured realm the tint is lost (c4 hatching of the region mark is far stronger than any radius). The viewer's raid-stack.png shows the same. The new size data cannot be seen. Fix: raise tint alpha or add a thin ring at the radius edge; scale alpha by strength. The viewer engineer's finding is right.

**F2. The ferry is nearly invisible (drawing only).** Seed 321 y5340 (c10) and seed 251 y5780 (c9): at map zoom the crossing is a few dark dots; the road appears to end at the shore and restart across the water. ferry-low-zoom-crop.png shows two dots. Only at high zoom (ferry-high-zoom.png) is it readable, as a thin black diagonal. The legend row "ferry" is itself almost unreadable. Fix: longer dashes, a light case, and always at least 2 px at low zoom; a small landing mark at each end.

**F3. An ended ferry leaves dangling old roads (drawing only).** Seed 251 at year 6000 (c7): the old-road grey dashes run to the water's edge on both shores with nothing across, since an old crossing is not drawn (spec 2.9). It reads as a broken road. Fix: draw old ferries as faint grey dashes or end the old legs with a landing mark.

**F4. Straight, diagonal crossings (drawing only).** Seed 251 viewer picture: the crossing is a perfectly straight line to the fortress, at an odd angle to the shore; it reads as a sea route line. Fix: colour distinction (see F2) or draw at the landing's normal.

**F5. Refuges are few, so refuge size variety cannot be judged (changes world bytes if fixed).** Seeds 0, 1, 6, 7 have no refuge mark; 5 more have 1 or 2. Spec MS3 spread on pooled counts holds, but per world a player seldom sees two refuges to compare. Not a defect of this stage.

**F6. Youngest on top is not checkable by eye.** In stacks (c1, c5) the glyphs (ruin X, battlefields) cover the marks, so the order of tints cannot be seen at all. The year rule is a text rule only (hover). After F1 is fixed recheck.

**F7. Ferry road detours (note, no fix).** Seed 57 (c6): the road from Zeenk (865,411) is 434 cells with a long land detour to the one narrow crossing. Reasonable, and shipped data bridges these, so it matters only for the test root.

## Patterns

- Radius spread: 12 of 12 worlds have at least 5 distinct raid radii. Refuge present in 8 of 12.
- Region marks (radius 0) are 0 to 3 per world and clearly visible by hatching; point marks are not.
- Ferries: 4 roads, 3 roads, 1 road in the three test worlds; every one lands at a narrow.

## Suggestions

1. (drawing only) Mark tint: stronger alpha with an edge ring; this is the single change that makes the stage visible.
2. (drawing only) Ferry stroke and old ferry, as F2, F3.
3. Recheck F6 after tints change.
