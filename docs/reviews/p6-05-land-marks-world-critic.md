# P6-05 Land marks: world critic review

Date 2026-12-14, generator 0.47.0, branch `p6/05-land-marks`. Worlds: the validation sweep files `w3, w12, w40, w68, w99, w131, w150, w170` at 1024 (seed 68 holds M8, M11, M12 and M13; 99, 150 and 170 hold corrupted marks; 3, 12, 40, 68, 131 and 170 hold refuges). Images in `~/.cache/the-unmapped/out/p6-05/critic/` (`sheetA.png`, `blight_pair.png`, `sheetB.png`, `sheetV.png`) and the viewer crops of validation.

## Verdict

Mergeable with follow-ups. Every mark I traced sits where its event puts it, with a sensible size and year. The map stays readable; the weak point is that the area tints are too faint to read as scars, and the corrupted wood is a hard-edged grey-purple disc.

## What works

- Traceability. Twelve marks of seven kinds followed to their events, all right: seed 68 battle e826 (year 4299, 159 dead, radius 2), plague e2125 (Zarkkib Hole, 195 dead, radius 4, year 5942), famine e1672, sack e2087 (Rosedinford, 2,345 dead, radius 8), sack e322 with its ruin mark 78 (same year and cell, radius 7 and 12), raid e1278, refuge e1405 (5167 to 5466), hold lost e1566 (Ninkha), blight e863 (strength 1, radius 30). Seed 131: plague e108 (1,423 dead, radius 8), `settlement_abandoned_to` e204 gives a ruin, cast-out relic e1436 gives a small corrupted mark. Radius grows with dead, year equals the event year, region equals the event region.
- Overview legibility. At 1 cell per pixel, marks change 1.1% to 1.7% of pixels (seeds 12 and 68). No dark mass anywhere. The region hatching (ravage, deep) is visible and quiet.
- Group glyphs with counts (`12`, `10`, `7`) in the viewer crop read well when zoomed out, and the zoomed-in form shows the singles on an orange ruin patch without confusion.
- The burial-ground headstone sits clear of the capital's plate and can be found (`sheetV.png`, top left: grey stone above and right of the white target glyph), but it is small and looks like the other grey stones around it.

## Findings

**F1 (most noticed). The tints are too faint to read as scars.** a = 6/16 over saturated realm colours, and 3/16 for marks older than 1,500 years (a third of marks). In seed 68 the sacked, plague and famine marks are almost invisible at CLI scale 1; at scale 6 they are a faint orange or brown halo. A player sees glyphs and the hatching, not "burnt ground". The ruin mark (radius up to 12) under a raid mark is covered by it (priority 6 before 5) and shows only at old strength. Suggest a = 8 for kinds 1, 4, 5, 6 and a stronger old value (4); or an outline ring at the mark's edge.

**F2. The corrupted wood is a geometric stamp, and its colour is wrong.** Seed 68 mark 233 (blight e863, `Butcher's Grove`, centre 219,848, radius 30): a perfect disc whose edge cuts straight through a forest and the coast (`blight_pair.png`). (90,20,90) at 6/16 over green gives a dull grey-green, not purple; it reads as a faded patch. In the viewer over a purple realm (`sheetV.png`, top right) it is a darker purple disc on purple with a hard edge. Suggest: dither or feather the last 3 cells of the disc edge, take the edge radius from a hash of the cell (+-3 cells), tint toward purple with a = 8, and read the stored `strength` to thicken the centre.

**F3. Marks carry no size information from the event's own scale for raids and refuges.** Raid radius comes from the monster's might (strength 300 or 1500), so nine dead from an undead (seed 131, e1349, radius 5) and 46 dead from an ogre (seed 68, e1481, radius 3) differ the wrong way round. Every refuge in seeds 3, 12, 40, 68, 131 and 170 but one has strength 300 or an equal cap and radius 9 (`refuge` list: 9, 9, 9, 9...). Refuges of two years (seed 68 mark 612, Aleack, 5998 to 5999) get radius 6. The scale carries no story. Suggest: raid radius from `rad(raid, dead)` with the might as a bonus; refuge radius from years, and no mark under 20 years hidden or a radius from isqrt(years) with base 2.

**F4. Towns raided many times show one disc but 15 to 21 rows.** Seed 12, Sneenk-Nug (s14, still standing): 21 raid marks in years 2044 to 2188, same cell, same radius. Seed 68, Ogli Hollow: 15 raids then a ruin. Visually these collapse into one tint (shown mark is the smallest id, so the oldest raid sets year and strength), which is fine as a map, but the runtime reading "older marks are more overgrown" would use year 2044 for a place raided until 2188. Suggest the shown mark of a kind at a cell be the youngest, as spec 4.4 R-4 already says for the ground channels. Not a drawing flaw otherwise.

**F5. Crowded glyph clusters near towns are busy but not a dark mass.** Seed 12 around (341,274) has 57 point marks in a 61-cell box and the box at about (330,270) holds up to ten single battlefield, barrow and grave glyphs with two battlefield squares (`sheetB.png`). The red checker glyphs on yellow compete with the settlement plates; the town square is still readable. Seed 68 (507,423): 10 sites in a 13 by 13 box, two battlefield plates and barrows, easy to read (`sheetA.png`, top left). It does not matter for the map; the group threshold of 7 leaves clusters of 4 to 6 ungrouped, and a threshold of 5 would tidy them.

**F6. Marks are young in the record.** Marks by half-millennium in seeds 12, 40, 68, 150: 40% to 70% of all marks are from year 5500 or later, 60 to 90% from after 4000, and nothing before year 2000 in seeds 3, 12, 40 and 68. This follows the history's own late skew (events per half-millennium 97 / 665 in seed 40) and is not a defect of this stage, but the land shows a young world; "oldest civilizations visibly old" has no ground evidence. Suggest the history critic's earlier notes about quiet ages carry over; no change here.

**F7. Region marks (M8, M12) and point marks look similar in kind.** The hatching tells ravaged (orange) from deep (purple) only by hue, and the hatch period is 4 cells at every scale: at 1 pixel per cell it is a fine stipple. Acceptable.

**F8. Minor.** M15 relic marks (strength 0, radius 4) are tiny and indistinguishable from a blight edge; seed 131 mark 438 (cast out relic at Keencombe) has no visible tint at scale 1. Marks per kind per seed vary widely (plague 70 to 316), so the plague tint is the commonest and the faintest.

## Patterns across the 8 seeds

- Corrupted marks: 1 (seeds 3, 131), 0 (12, 40), 7 (68), 2 (99), 6 (150), 4 (170). A radius above 10 appears only in seed 68 (30).
- Refuges: 1, 5, 3, 4, 0, 2, 0, 1; radius 9 in 14 of 17.
- Marks per world 306 to 698; the sixth part sits inside 13-cell boxes with the town glyphs.
- Most repeated rows per settlement: 21, 18, 14, 11, 10, 13, 16, 9 (raids except seed 3 and 150: plague).

## Suggestions

1. Raise the tint for kinds 1, 4, 5 and 6 to 8/16 and the old tint to 4/16.
2. Feather the edge of the corrupted disc and tint nearer to purple (a = 8); vary the edge by a cell hash.
3. Draw raid and refuge radii from the deaths and the years, not the monster's might or a constant cap.
4. The shown mark of a kind at a cell should be the youngest.
5. Group threshold 5 instead of 7 at the CLI scale, optional.
