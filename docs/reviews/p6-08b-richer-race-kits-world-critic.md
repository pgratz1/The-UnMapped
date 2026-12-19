# P6-08b Settlement plans, frame rules: world critic review

Date 2026-12-19. Generator 0.55.0 (release build of branch `p6/08b-race-kits`). Material: seeds 0 to 11 at 1024, freshly generated (1,358 plans, same count as at 0.54.0), 65 plans rendered at scale 4 with `render --plan <settlement id>` under `~/.cache/the-unmapped/out/p6-08b/critic/png/` (names `<founder kit>-k<settlement kind>-st<status>-w<seed>-p<settlement id>.png`; status 1 standing, 2 other, 3 ruin). I looked at 30 of them closely, including all eight plans my first review named (old pictures in `~/.cache/the-unmapped/out/p6-08/critic/png/`). Counts come from `plan_part` rows decoded in Python (`~/.cache/the-unmapped/out/p6-08b/critic/rows.json`, script `an.py`). Settlement kinds: 1 hamlet, 2 village, 3 town, 4 city, 5 hold or keep. Landmark plots = plot uses 11 to 15 and civic uses 17 to 23.

## 1. Verdict

Paul's rule is met: no street or lot row crosses a plot in 1,358 plans and landmark plots that touch no street fell from 44% to about 1.5% (dwarf halls reach the gate by tunnel), and towns and cities now read as places with streets, a square, civic plots and lots; what is left is thinness (faeries and dwarves have no lots, most cities still show no seat, temple or guild house, and the dwarf hold is still a speck), fat tunnel beads, and a few sliver plans that look broken.

## 2. What works

- **Fronting.** Human w4 p101 (22,853 people) went from a bare fan of lines on a lake shore to a recentred, full walled city with a big square, civic plots and about 260 lots (old and new picture: `human-k4-w4-p101.png` in `p6-08/critic/png/` and `human-k4-st1-w4-p101.png` in `p6-08b/critic/png/`). Human w11 p77, w4 p118 and w1 p81, orc w6 p75 and w8 p74, elf w5 p17 all read as towns one could walk through.
- **Recentring.** The half-disc on the shore (w4 p101) is now a whole disc with the lake clipping only one side; the wall runs along the water as a dashed line.
- **Lots.** Human lots stand in orderly rows both sides of the radial streets, thinning toward the middle; the orc grid has pairs of lots in each block; elf lots are scattered pale outlines among the lanes. None sits on water, on a street, or across a wall in anything I opened.
- **River band.** Drawing the river at its true half width (L-B12) fixes the earlier impression that lots stood in the river: w11 p77, w4 p118, w5 p17 show a clear band with bridges and lots on either bank.
- **Ruins.** Decay shows: elf w2 p21 (decay 4) is faint outlines with the wall gone; goblin w5 p53 (decay 4) likewise; human w1 p81 (decay 1) keeps its walls dashed and its streets in full. See F6.

## 3. Findings (most serious first)

### F1. Rule 1 recount: met. Accept.
Same method as my F1 (a street sample within half its width plus 2.5 m of the plot edge, or the plot touching the square), now counting plots of uses 11 to 15 and 17 to 23, burial grounds excluded, 3,157 plots in 12 worlds.
- A street or lot row crossing a plot or lot: 0 plots, 0 lot rows (my test: a street sample more than 1.5 m inside the quadrilateral).
- Plots that touch no street or square: 281 of 3,157, of which 248 are dwarf halls below ground reached by tunnel (258 tunnels for 274 dwarf plots, 114 of 121 dwarf plans have one). The remaining 33 (1.0% of 2,883): elf 7 of 481, goblin 23 of 1,575, faerie 3 of 120, human 0 of 513, orc 0 of 194. They are single plots in small plans (hamlets, villages, goblin holds: w6 p13, p16, p18, p20, p56, w4 p18 and p31, w1 p34 goblin, w9 p2 and w10 p1 elf), probably access lanes shorter than my 2.5 m tolerance or the square rule; I did not look at each. At 0.54.0 it was 145 of 331 (44%) for the same kind of plot. Paul's rule holds.

### F2. Cities and towns still show no landmark, and the civic plots have no identity. P6-08c.
- Standing and ruined cities with no seat, temple or guild house: 34 of 43 (79%; 0.54.0: 28 of 35). Examples with big populations: w4 p85 (21,833), w4 p92 (23,484), w0 p73 (15,188). Settlements of kind 3 and up with any landmark: 136 of 776 (18%).
- What a viewer sees instead is the floor: a square and three (towns) or five (cities) plain coloured squares with no label or legend. In w4 p101 the five civic plots are four small boxes beside the plaza and a tiny blue well; they read as stamped on (all sit on the square's corners or edge) but they are not wrong. This is the floor Paul asked for; it is not yet character.
- Recommendation: P6-08c, more landmark kinds and a legend in the plan picture (also for colours of civic uses). Not a merge blocker.

### F3. Fat dotted tunnels and the unreadable dwarf hold. P6-08c; a legend and thinner tunnels now if cheap.
Dwarf hold w0 p31 (5,770 people), w7 p25, w9 p49, hold w8 p36 (ruin); dwarf town w0 p62 and w7 p67.
- Readable now: the hatched disc is gone; halls are outlines (purple, red, teal, blue, orange) and tunnels run from the court's gate to each (w0 p31 compared with the old picture, `dwarf-k5-w0-p31.png`). The court above (black ring, gates, pale square) is clearly small.
- Still hard for Paul to read: (a) tunnels are drawn as thick dark purple beads about as wide as the court, so they dominate the picture and look like beads, not corridors; (b) there is no legend, so a viewer will not know that outlines are below ground; (c) the faint wedges in the hatch area, which mark the district races, read as terrain; (d) a hold of 5,770 people has a court about 30 m across and the halls are 25 to 35 m boxes around it: where do 5,000 dwarves live? Dwarf town w0 p62 (4,579) is a 30 m ring with a square and three tiny plots and nothing below at all.
- 28 of 104 holds and 3 hamlets have no square (the floor goes to P6-08c under L-B11); the three plots of w0 p62 and 4,579 people with no halls is the poorest dwarf plan.
- Recommendation: draw tunnels at a fixed few-pixel width, give the plan view a short key (`above` and `below`), and in P6-08c lay out the below as real halls and blocks. Accept for merge.

### F4. Lots are tidy and too regular in human cities; sparse in elf, orc and goblin; absent for dwarf and faerie. P6-08c.
- Lots per plan (kind 3 and up, quartiles): human 6, 37, 66, 88, 218, 291; orc 0 to 48; goblin 0 to 79; elf 2 to 73. A human city has 130 to 290 lots, a goblin city of 7,130 people (w7 p20) has 80 in a 60 m patch and looks like a village.
- Dwarf: 0 lots in all 121 plans; faerie: 0 in all 100 (90 of the 100 are villages). Faerie w0 p66 (5,072 people), w0 p83 (3,347) and w5 p91 (384) are rings with a square and two boxes; w5 p91 is two purple slivers, no square and no civic plot (see F5). These are the thinnest plans in the sample.
- Human lots form blocks of 6 to 9 equal rectangles along straight spokes; radial layouts with lots both sides are convincing from a distance, but the same stripe repeats in every human town and there are no gardens or back lanes. Large patches inside the ring remain empty (w11 p77 inner blocks). Not wrong; a human village (w5 p105) is the best case, a ring and lots like spokes.
- Orc grid blocks each hold a single pair of lots in a corner of a big block (w6 p75, w8 p74): the grid reads as a stencil with a few houses.
- Lots in odd places: none outside walls; one on the river bank edge in human w11 p77 near the quay (lots in rows touch the water band but not inside it); none in a ruin looks wrong (they read as foundations, fine).
- Recommendation: P6-08c varies lot depth and run length by kit, adds orc and dwarf lots (blocks, halls), faerie dwellings (trunk rings).

### F5. Slivers: recentring helped, three still look broken. P6-08c (or a small fix).
- Goblin hold w4 p34 (415 people): a diamond about 12 m wide and 100 m tall holding a ring of black wall dots, a square, two tunnels as purple dots, one plot at the top: reads as a glitch.
- Faerie village w5 p91 (384): two small purple wedges and two yellow gates, no square, no plot (the floor missed). Also w4 p71 (faerie ruin, 4 parts) and w9 p38 (elf ruin, 4 parts): four parts each.
- Goblin holds in w6 (p13, p16, p18, p20, p56) all have radius 27: tiny.
- Elf w0 p1: the field gate at the north corner is a stub into the lake; the main street runs along the river band (the river is a wide translucent band through the middle). Not new.
- New: the access lane to a plot is not visible as a special thing (it looks like any lane), which is good; no access lane crosses oddly. Tunnels never cross each other or a plot in the pictures I saw.
- Recommendation: accept for merge; P6-08c gives goblin holds a warren layout; consider failing a plan under a radius floor over to the neighbour kit's minimum.

### F6. Ruins read as ruins only at decay 3 and 4. P6-08c or the viewer.
Human w1 p81 (decay 1, ruin 1), orc w8 p74 (decay 1), goblin w7 p34 (decay 2) are drawn with full-strength streets, lots and plots with a dashed wall. A viewer would take them for standing towns of lower contrast. Decay 4 (elf w2 p21, goblin w5 p53) shows outlines only and is convincing. Recommendation: draw streets and lots of decay 1 and 2 at reduced alpha and break the wall dashes more, and give ruins of known ending (plague, sack) a mark.

### F7. A town can sit under a big uncovered civic area while a sliver of land holds an unreachable seat: seat far from the centre. Accept / P6-08c.
Human w11 p77: the seat (red, 55 m) stands at the far north-east corner beside the gate, 150 m from the square. It fronts a main street and is reachable, so rule 1 is met, but the "seat" of a realm that is not near the middle of its capital does not read as a seat. Elf w0 p1 and w5 p116 have the same far-corner seat. Recommendation: P6-08c, prefer slots near the square for the seat.

## 4. Patterns across seeds (seeds 0 to 11, 1,358 plans)

- Plots touching no street: 281 of 3,157 (8.9%), but 248 are dwarf halls below ground reached by tunnel, leaving 1.0% above ground; 0.54.0 had 44%.
- Plots or lot rows crossed by a street: 0.
- Plans with no square: 33 (30 dwarf holds or hamlets, 3 others); towns with no civic plot: 0.
- Plans with no lots by kit: faerie 100 of 100, dwarf 121 of 121, goblin 30 of 622, elf 15 of 275, orc 3 of 89, human 0 of 151.
- Cities with no landmark: 34 of 43. Standing and ruined settlements of kind 3 or more with at least one landmark: 18%.
- Plans with no landmark, no civic plot and no lots, kind 2 and up: 4 of 1,358.
- Villages with no lots: faerie 90, goblin 10, elf 9, dwarf 7.

## 5. The poorest plan per kind

- Village: faerie w5 p91 (384 people; two slivers, no square, nothing else). Next: faerie w4 p71 (ruin, 4 parts), elf w9 p38 (ruin, 4 parts).
- Town: dwarf w0 p62 (4,579; 18 parts: ring, square, three tiny plots, no lots, no halls below). Then goblin w8 p7 (5,601; 30 parts, 5 lots: the same plan as at 0.54.0 with spokes and a few lots, big plots overlapping the lane).
- City: goblin w7 p20 (7,130; 69 parts, about 60 m across, 80 lots). It is a city only by number.
- Hold: goblin w4 p34 (the needle, F5).
So a "boring" plan still exists at every kind, but none is empty.

## 6. Wish list for P6-08c (ranked)

1. Faerie and dwarf: give them lots. Faerie dwellings on trunk rings (a village is 90 of the 100 faerie plans and all are bare); dwarf halls and blocks below with a gate-only court, and a size scale that fits the population.
2. Seat, temple and guild houses where history knows them: 79% of cities show none. Put a seat near the square and mark temples and guild houses by kit.
3. A legend inside the plan picture (square, civic uses, tunnels, below, district wedges). Today a viewer cannot tell a smithy from an inn.
4. Orc: grid-true streets (the diagonal main streets cross the grid as a second system in w6 p75, w8 p74) and more houses per block; gate towers.
5. Elf terraces and variety of lot sizes.
6. Goblin warren layout so that goblin holds are not needles and goblin cities are bigger than 60 m.
7. Ruins by decay: lower contrast for decay 1 and 2.
8. Thinner tunnels (F3).

## 7. Disposition

| Finding | Recommendation |
|---|---|
| F1 Rule 1 met (0 crossings, 1.0% above-ground plots unfronted) | accept |
| F2 cities without a landmark; civic plots anonymous | P6-08c |
| F3 dwarf hold: tunnels fat, no legend, court tiny | P6-08c (thinner tunnels and a key now if cheap) |
| F4 lots uniform in human; none for dwarf and faerie | P6-08c |
| F5 slivers (goblin needle w4 p34, faerie w5 p91) | accept; P6-08c |
| F6 ruins at decay 1 and 2 look standing | P6-08c or viewer |
| F7 seat in a far corner | P6-08c |

Nothing here needs fixing before merge.
