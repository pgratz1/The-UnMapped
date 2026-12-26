# P6-09d richer holds: world critic

2026-12-23. Generator 0.60.0, branch `p6/09d-richer-holds` at 8761fed0. Read on the three kept worlds of the calibration (`~/.cache/the-unmapped/out/p6-09d/calib/final/s2.db`, `s25.db`, `s42.db`; default 1024 worlds), with the `structure*` tables and `render --hold-plan`. No world was generated and nothing was built. 167 holds were counted (seed 2: 79, seed 25: 9, seed 42: 79) and 18 were looked at as pictures, level by level. Pictures are under `~/.cache/the-unmapped/out/p6-09d/critic/` unless a path says `calib/pictures/`.

## 1. Verdict

**Merge with follow-ups.** The stage turns a hold from "a hall and four sticks" into a place with floors, and the large dwarven holds are now good; but every added level of every hold is the same cross around a hub, and in goblin warrens those levels are a small annex under a far wider top level.

## 2. What works

- **The large dwarven hold is a place.** Seed 25 settlement 15 (Numdi, 6,000 people, 49 rooms; `s25-hold-15.png`): level -1 a ring of eleven halls around the gate hall with one great hall plainly the largest; level -2 seven long galleries leaving the centre with dwelling blocks at their ends and a hub of its own; level -3 a second quarter with rooms off four galleries. Three floors, three different pictures. Seed 2 settlement 41 (`calib/pictures/s2-hold-41.png`) is the same quality.
- **Nothing overlaps on one floor any more.** In every picture halls and galleries that crossed at 0.59.0 now lie on different levels.
- **The great hall is the largest hall** in all 18 holds looked at.
- **Wear reads at a glance in fallen warrens** (hatching for damaged, dark for collapsed): seed 42 settlement 75 (`s42-hold-75.png`).
- **Depth below the quarters.** Seed 25 settlement 7 (7,773 people) has six levels: three of quarters and three of delving, 69 rooms. Seed 42 settlement 54 (a hill hold, 1,954 people, 50 rooms, `s42-hold-54.png`) has two quarter levels and two mine levels whose drifts reach well outside the hold.

## 3. Findings

### F1. Every added level is the same cross, and two added levels of one hold are near copies (follow-up; the main one)

Seed 25 settlement 7, levels -2 and -3 (`s25-hold-7-L-2.png`, `s25-hold-7-L-3.png`): the same hub in the same place, four galleries on the same four sides with almost the same lengths (the west arm is the long one on both), ten small rooms hung on them. A player who has walked -2 has walked -3. The same holds for seed 2 settlement 12 levels -2 and -3 (`calib/pictures/s2-hold-12.png`) and seed 42 settlement 75. Across holds the recipe is as uniform: in seed 2, 26 of 58 goblin added levels are exactly "hub, 2 galleries, 5 rooms" and 16 are "hub, 3 galleries, 7 rooms"; in seed 42, 48 of 70 are one of two recipes. The hub is 12 m in every hold with a 20 m first room, whatever the people.

What a fix would be: a form per added level, drawn per level and never the form of the level above: (a) the present cross; (b) a spine, one long gallery through the hub with rooms on both sides; (c) a ring, galleries that close a loop around the hub; (d) two hubs joined by one gallery. Also offset the hub from the one above by a keyed draw, so the way down is a walk and not one stacked shaft, and give the hub of each level a use (store, forge, well, hall of the dead) so the levels have names.

### F2. Goblin added levels are cramped under a wide top level (follow-up)

Goblin warrens: an added level spans a median of 0.41 (seed 2), 0.38 (seed 25) and 0.39 (seed 42) of the top level's extent; typical figures are 150 m across on level -1 and 30 to 70 m on -2 (seed 25 settlement 9: 141 m, then 34 by 54 and 34 by 52 m). Added dwelling rooms have a median area of 24 to 32 m² against 130 to 336 m² for the plan's dwelling rows, and an added level holds 8 to 17 dwellings against 35 to 64 on level -1. So in a warren of 4,000 to 5,000 goblins the two lower levels together hold about a third of the dwellings of the top one; "quarters on levels below each other" is true by count and not by weight. Dwarven holds do not have the problem: their added levels span 0.92 to 1.05 of the top level, because the top level is compact.

What a fix would be: for warrens, longer added galleries (the plan's are 16 to 30 m; let an added gallery reach two to three times `span_max`, or continue as a second leg at an angle), more rooms per gallery, and room sizes drawn up to the plan rows' width. Lengths should differ between the galleries of one level.

### F3. Warrens differ from dwarven holds on the top level only (follow-up)

The top levels are different places: a dwarven hold is a wheel of seat and civic halls about a gate hall; a warren is one great hall and four far gallery clusters with no other hall. Below that the difference is chamfered corners and smaller rooms; an added level of seed 25 settlement 7 (goblin) and of seed 25 settlement 15 level -3 (dwarf) are the same cross. And the warren top level is itself one recipe: 45 of 66 goblin holds in seed 2 store exactly one hall, four galleries and eight dwelling rows on level -1. The galleries still lie 60 to 120 m from the hall, joined by hairline tunnels (`s25-hold-11.png`), which is the geometry of the earlier review's F2.

What a fix would be: make the goblin added level a burrow and not a small dwarven floor: winding passages (rule 7.8 of P6-09 gives the outlines already), a pit or den instead of a square hub, rooms of unequal size, a dead end or two; and keep the dwarven level formal, with a pillared hub and straight galleries.

### F4. A level that only a sunk group uses: half of them are a flaw (follow-up; answer to the lead's question 6)

Fifteen such levels in seeds 2 and 42. Six hold one or two rooms and read as a defect: a whole floor and its own shaft for one empty corridor: seed 2 settlement 45 level -3 (one gallery 14 by 6 m, `s2-hold-45.png`), seed 2 settlement 116 level -2 (4 by 9 m), seed 42 settlement 91 level -3 (4 by 9 m), seed 42 settlement 97 level -3 (1 by 11 m), seed 42 settlement 86 level -2, seed 42 settlement 131 level -2 (two bare galleries, `s42-hold-131.png`). The larger ones are full of rooms but are not a floor: seed 2 settlement 71 level -2 (`s2-hold-71.png`) is seven galleries around an empty middle, each reached by its own shaft from the gate hall, with no way from one gallery to the next on their own level. The same ring of six to eight shaft marks around the gate hall shows in seed 25 settlement 15 and seed 2 settlement 41.

What a fix would be: any level that ends with a room and no hub gets a hub under room 1, and the sunk galleries of that level join the hub by a door or tunnel on their level, with one way down to the hub (this also thins the ring of shafts). A level that would still hold fewer than three rooms: either move its group up (trim the gallery where it crosses) or keep it and say what it is, a hidden cellar or strongroom with one item, which would turn the flaw into a find.

### F5. Wear reads in warrens; no worn dwarven hold was seen (follow-up, small)

Counts over the fallen holds (decay 2 or more): seed 2, 13 holds, plan rooms 58 damaged of 146, added rooms 17 damaged and 6 collapsed of 48; seed 42, 20 holds, plan rooms 99 damaged of 240, added rooms 39 damaged and 38 collapsed of 148. In a three-level ruin this is right: seed 42 settlement 75 (decay 4) has every top-level room damaged, five rooms collapsed on -2 and four on -3, and a collapsed gallery on -2 that cuts off its rooms. Two gaps:

- Plan rooms never collapse, so a fallen warren of one level shows hatching only and no blocked way: 8 of 13 fallen holds in seed 2 and 8 of 19 fallen warrens in seed 42 (for example seed 2 settlement 36, ten damaged rooms of twelve, none collapsed).
- The one fallen dwarven hold of the three worlds, seed 42 settlement 55 (decay 2, 13 rooms on three levels, held by a monster), has no damaged room at all (`s42-hold-55.png`). Seeds 2 and 25 have no fallen dwarven hold. Paul's "multi-level, interesting dwarven holds" in ruin is therefore not shown by any kept world.

What a fix would be: let a plan dwelling row or a dead-end plan gallery collapse when no item path runs through it; and a floor: a hold of decay 2 or more has at least one damaged room, and of decay 3 or more at least one collapsed.

### F6. The poorest hold: a place, but a thin one (accepted; one small fix)

Poorest world by holds is seed 25 (nine holds). Its poorest hold, settlement 11 (Krok-Dreegg, 2,459 people, 19 rooms; `s25-hold-11.png`): a great hall, three gallery clusters with dwellings and one gallery with none, and a level -2 of eight rooms in 32 by 26 m. It is worth a visit as a goblin town, not as an underground realm. The smallest holds of all are hamlets and read as such: seed 2 settlement 117 (241 people, 7 rooms: the hall, four galleries, two dwelling blocks; `s2-hold-117.png`) and seed 42 settlement 49 (fallen, 7 rooms). Their weakness is the bare gallery: two of four galleries in settlement 117 serve nothing. Seed 25's best holds carry the world well (settlement 15, 49 rooms; settlement 7, 69 rooms on six levels), so the floor of RH7 holds in substance.

What a fix would be: a plan gallery with no dwelling row gets one added room at its end (a store or den), so no corridor leads nowhere.

### F7. Almost nothing lies in a hold (note for P6-10; not this stage's rule)

`structure_item` rows exist in 4 of 79 holds in seed 2, in none of 9 in seed 25 and in 9 of 79 in seed 42. The new lower levels of a fallen warren are therefore rooms with nothing in them; wear gives them mood and nothing gives them a reason. One left thing per fallen hold with added levels (the goblins' hoard room, a dwarven strongroom on the deepest quarter level) would pay for the walk down.

### F8. Drawing: a whole-hold picture of a deep hold is unreadable (later; drawing only)

Seed 25 settlement 7 at default scale is six panels 164 px high (`s25-hold-7.png`). This is the earlier review's F10 and still open; `--level` works well.

## 4. The lead's questions

1. **Cramped lower levels?** Yes in warrens (0.4 of the top level's reach, dwellings a fifth the size), no in dwarven holds. Lower galleries should be longer and unequal in warrens, and the levels more varied in shape everywhere (F1, F2).
2. **Warrens against dwarven holds?** Different on the top level, the same below it but for rough corners and size (F3).
3. **Levels distinguishable?** The hall level, the level of sunk plan galleries and an added level are three different pictures; two added levels are not (F1). A dwarven hold of 3,000 or more people is the only case with three distinct floors.
4. **Wear?** Reads well on multi-level warrens: about 40% of plan rooms damaged, a quarter to a half of added rooms damaged or collapsed. Single-level ruins show damage only, and no kept world has a worn dwarven hold (F5).
5. **Poorest hold of the poorest world?** Seed 25 settlement 11: a modest goblin town on two levels, acceptable; the world's best two holds are good (F6).
6. **Sunk-only levels under three rooms?** Yes, they read as a flaw: a floor for one empty corridor (F4). The larger hub-less ones are a lesser flaw of the same cause.

## 5. The earlier review's findings (`p6-09-site-plans-world-critic.md`)

| Finding | State after this stage |
| --- | --- |
| F2 goblin holds are a hall and four sticks on one level | Mostly closed: dwelling rows are stored (13 rooms on level -1 as a rule), a second level from 1,000 people and a third from 3,000; 49 of 66 warrens in seed 2 have two or more levels. Left: the far clusters on hairlines, no civic halls, and the sameness of F1 to F3 above. |
| F3 dwarven holds overlap on one level; the great hall is the smallest hall | Closed. |
| F4 a fallen hold shows no wear | Closed for warrens. Not shown for dwarven holds (F5 above). |
| F10 whole-structure pictures waste space | Open (F8 above). |
| F1, F5 to F9, F11, F12 | Not this stage's; unchanged. |

## 6. Patterns across the three worlds

- Holds are goblin by a wide margin: 147 of 167 (seed 2: 66 of 79; seed 25: 8 of 9; seed 42: 73 of 79). What a player meets underground is mostly a warren, so F2 and F3 weigh more than the good dwarven pictures suggest.
- Fallen holds: 13 in seed 2, 20 in seed 42, none in seed 25; one of the 33 is dwarven.
- Added-level reach against the top level: goblin median 0.38 to 0.41 (141 levels over the three worlds), dwarf 0.92 to 1.05 (18 levels).
- Sunk-only levels: 15 in seeds 2 and 42, six of them with one or two rooms, all in holds under 3,000 people and 13 of 15 in dwarven holds.

## 7. Suggestions, as rules or parameters

1. A form per added level (cross, spine, ring, two hubs), never the form of the level above; the hub offset from the one above; a use for each hub (F1).
2. For the goblin kit: added galleries two to three times as long, of unequal length, with a second leg; rooms up to the plan rows' size; winding passages and a den for a hub (F2, F3).
3. A hub on every level that holds a room, sunk galleries joined to it on their level, one way down per level (F4).
4. A level of fewer than three rooms is moved up or made a strongroom with an item (F4, F7).
5. Collapse for plan dwelling rows off the item path; a wear floor by decay (F5).
6. One room at the end of a gallery that serves no dwelling (F6).
7. Restate RH3's second bound only after 3 and 4; as measured it reports a real flaw.

## 8. The three most telling pictures

1. `~/.cache/the-unmapped/out/p6-09d/critic/s25-hold-15.png`: the stage at its best, a dwarven hold of three distinct floors.
2. `~/.cache/the-unmapped/out/p6-09d/critic/s25-hold-7-L-2.png` beside `s25-hold-7-L-3.png`: two added levels of the largest warren, near copies, small in a wide frame (F1, F2).
3. `~/.cache/the-unmapped/out/p6-09d/critic/s42-hold-75.png`: a fallen warren with wear on three levels (F5); and for the flaw of F4, `s2-hold-45.png` (level -3 is one empty corridor) and `s2-hold-71.png` (seven galleries, seven shafts, no floor).

## r3 read (2026-12-24)

Generator 0.60.0, branch `p6/09d-richer-holds`, the 200 r3 worlds of the calibration (`~/.cache/the-unmapped/out/p6-09d/r3-calib/final/s<seed>.db`, default 1024). Nothing was built or generated. 21 holds in 11 worlds (seeds 0, 1, 2, 4, 8, 18, 21, 23, 25, 42, 60, 74) were rendered whole and level by level with `render --hold-plan` (68 pictures under `~/.cache/the-unmapped/out/p6-09d/r3-critic/`, script `render.sh` beside them); counts come from the calibration's `holds.jsonl` (12,763 holds: 11,015 warrens, 1,748 dwarven) and from the `structure_room` and `structure_link` tables of seeds 0 to 39.

**Verdict: merge after fixes.** One fix is needed, the dwarven joins (R1). Everything else r2 asked for is answered, and the warrens, which are 86% of all holds, are now the better half of the stage.

### What r3 fixed

- **Warren levels are no longer cramped or alike (r2 F1, F2, F3): closed.** Seed 25 settlement 7, levels -2 and -3 (`s25-hold-7-L-2.png`, `s25-hold-7-L-3.png`): at r2 two near-identical small crosses; now -2 is one long zigzag run with spurs and the hub off to the south-west, -3 a four-armed burrow about a den at the centre, both as wide as the hall level, with dens of very different sizes and chamfered, uneven outlines. Seed 2 settlement 12 level -2 (`s2-hold-12-L-2.png`) and seed 1 settlement 27 level -2 are the same quality. A warren level now looks dug, and a dwarven added level looks built (seed 4 settlement 51 level -3, `s4-hold-51-L-3.png`: a square hub, three straight galleries, square halls in rows, the strongroom at the end of the longest gallery). The two peoples differ below the hall level.
- **Thin deep levels (r2 F4): closed.** Seed 2 settlement 45 level -3 was one empty corridor; it is now a cellar of seven rooms about a hub (`s2-hold-45.png`). Seed 2 settlement 116 level -2 was a 4 by 9 m stub; now a hub, a gallery and three store chambers (`s2-hold-116.png`). No level of the 21 holds is a lone room.
- **Wear (r2 F5): closed.** A one-level fallen warren now shows dark collapsed rows and dashed blocked tunnels, not only hatching: seed 1 settlement 37 (`s1-hold-37.png`). Fallen dwarven holds exist in number (160 in 200 worlds) and read as ruins: seed 23 settlement 74 (decay 4, `s23-hold-74.png`) has a hatched great hall, most galleries hatched and five of seven halls on level -3 dark; seed 0 settlement 43 (`s0-hold-43.png`) has every way from the cellar hub but one caved in.

### Findings

**R1. Dwarven joins are a fan of diagonals through the level. Fix before merge.**
Every sunk gallery or hall is joined to its level's hub by one straight line, and all the lines leave the hub from the corner or edge point nearest their target. A dwarven hold has a median of five joins (1,697 of 1,748 have three or more), so the hub level of nearly every dwarven hold shows a star of three to eight diagonal passages at arbitrary angles, converging on one corner of the hub, crossing each other near it and crossing plan galleries on the way: seed 18 settlement 23 level -2 (`s18-hold-23-L-2.png`: seven joins, several through the added north-south spine and the gallery beside it), seed 21 settlement 51 level -2 (`s21-hold-51-L-2.png`: four joins sweeping across the hold's middle to one corner), seed 8 settlement 36 level -2 (`s8-hold-36-L-2.png`: the join to the seat hall runs through the long east-west gallery), seed 25 settlement 15 level -2 (`s25-hold-15-L-2.png`: three joins laid on top of the north gallery), seed 42 settlement 55 levels -2 to -4 (`s42-hold-55.png`: on -3 and -4 the joins are the longest things on the level). 1,183 of 1,748 dwarven holds (68%) have at least one join that crosses another room or gallery. In warrens it is rare (272 of 11,015 hold a join at all) and a crooked passage suits a burrow.

Why it must be fixed here and not in P6-10: (a) it is the first thing the eye meets on the level that should be the formal heart of "multi-level, interesting dwarven holds", and it contradicts everything else r3 made orderly; (b) it is stored geometry, not drawing: a passage that runs through a gallery with no link between them makes the room graph and the plan disagree, and the 3D track will have to guess whether that is a junction, a bridge or a wall; (c) any fix moves the bytes of `structure_link`, so it is cheaper before the goldens are recorded than after.

What would read right, in order of preference; none needs a path search:
1. **Chain, do not star.** Join each sunk head to the nearest part of its level that is already connected (the hub, an already-joined sunk gallery, an added leg), nearest first, by integer distance then seq. Dwarven sunk galleries lie side by side and their inner ends cluster near the centre, so most joins become a short stub between neighbouring gallery ends and only the nearest reaches the hub. The fan and nearly all crossings go; the level becomes a ring of gallery ends about the hub, which is what a dwarven level should look like.
2. **Square the passage.** Store the join as two legs (three points) along the hold's two axes, leaving the hub through the middle of the side that faces the target, one door per side in order. Fewer crossings than now, no diagonals, but long passages remain.
3. If neither can be done in this stage: a join that would cross a room ends at that room instead (a door into the crossed gallery, which is already connected or will be), so the graph matches the plan.
Bound to keep: RH15's 10% for dwarven holds taken alone, and at most two joins on one side of a hub.

Also for the picture (P6-10): a join is stored 2 m wide but is drawn as a wedge that widens to the gallery it meets, which makes the fan look heavier than it is; draw it at its stored width like the other passages.

**R2. Warren levels are more corridor than dens. Follow-up (P6-10).**
On a rough population level there are 30 m of gallery for each den at the median (dwarven: 9 m), 23% of the legs (3,193 of 13,859 in seeds 0 to 39) have no room on them, and 120 of those are 60 to 80 m long. Seed 60 settlement 19 level -2 (`s60-hold-19.png`): a west leg the width of the hold with nothing on it. Seed 60 settlement 17 level -2: two legs to the north-west, one den. Seed 74 settlement 67 (19,649 goblins, the largest hold of 200 worlds; `s74-hold-67-L-2.png`): eight legs, 532 m of gallery, ten dens, on each of two levels; `hold_rooms_max` 10 gives a warren of 19,649 the same ten dens as one of 6,000. The reach was scaled to the hall level and the room count was not. Rule: a leg laid with no room gets one den at its far end (no draw); and let the count rise past ten for large holds, or take dens per metre of leg (one per 12 to 15 m) in place of a count by people.

**R3. Sliver dens. Follow-up (P6-10); trivial to take with R1 since bytes move anyway.**
Answer to the question on room size: dens do not look too small as a class; they look uneven, which is right for a burrow, and the large ones (seed 25 settlement 7, seed 1 settlement 27) are good. What reads wrong is the thin tail: 28% of rough quarter rooms are 4 m deep or less and 4.4% (626 of 14,156) are strips 2 m deep, drawn as a second corridor beside the gallery: seed 60 settlement 19 level -2 (two strips on the middle leg), seed 60 settlement 23 level -2 (a strip on the north-east leg), seed 74 settlement 67 level -2 (three), seed 2 settlement 12 level -2 (the north-west den). Rule: d at least 2 steps (4 m) in 7.4 step 6. Together with the calibration's `hold_row_deep_max = 7` this lifts RH13 clear of its bound; I would take both. Large warrens stay at 49% of their rows (people 3,000 and more), which is acceptable.

**R4. One recipe on a third of rough levels: it does not show. Restate the bound.**
Seed 60 settlements 17, 19, 22 and 23 are all "6 legs, 5 rooms" on level -2 (`s60-hold-17.png`, `-19`, `-22`, `-23`). They share a family likeness (a den with two three-legged arms), but the hub lies in a different place each time, its size runs from a closet to a hall larger than the dens, the arms turn different ways and the legs differ threefold in length; no two would be taken for each other. The count is the same and the place is not. RH14's likeness is carried by its first two bounds (alike levels 0 of 2,926; a turn on every rough level). Restate the recipe bound to 40%, or drop it; if a rule is wanted, a drawn plus or minus one on the room count is enough. One world (the highest of 200) has the recipe on 91% of its rough levels, which is worth a look for the floor only.

**R5. Seed 42 settlement 55 reads as a fall; the target's wording is wrong, not the hold.**
`s42-hold-55.png`: a hatched gallery beside the gate on -1, a damaged hall and gallery on -2, hatched chambers on -3 and -4, two rooms dark. With 66 people recorded and a monster inside, a great hall still whole above broken cellars is a good picture. Restate RH16's witness as "a damaged room on the hall level, and a collapsed room or blocked way"; great halls are damaged in 63 of 160 fallen dwarven holds, which is enough. No change to the rule.

**R6. Strongrooms and items: right places, small marks. Follow-up (P6-10).**
The strongroom at the far end of the deepest level's longest gallery is exactly right and pays for the walk: seed 4 settlement 51 level -3 (`s4-hold-51-L-3.png`), seed 23 settlement 74 level -3, seed 1 settlement 27 level -2 (at the end of a damaged run, a collapsed den beyond it). Annals lie in the seat or great hall as they should. Three notes: (a) on a cellar level the arms are short, so the strongroom sits against the hub beside the way down (seed 0 settlement 43 level -2), which is no hiding place; hang it from the leg farthest from the hub or behind a chamber; (b) the vault is 4 by 4 m in all 187 cases of seeds 0 to 39 and is the smallest room of every hold; a dwarven treasury deserves `vault` scaled by the hold (8 to 12 m in a hold of 3,000); (c) two items in one room are drawn as overlapping discs that hide the room (seed 4 settlement 51, seed 0 settlement 43). Standing holds hold an item in 10.5% of cases: accepted for this stage, as the spec says why.

**R7. Dwarven added parts sit to one side of the plan's parts. Follow-up (P6-10), small.**
On dwarven levels the added galleries and halls are neat and compact, and the sunk plan galleries are 8 to 10 m wide diagonals of the town plan; the two do not belong to one design. Seed 25 settlement 15 level -2: plan galleries fill the west and north, the one added gallery with seven halls runs east. Seed 8 settlement 36 level -2 the same. R1's chain rule would tie them together; beyond that, aligning the hold's frame to the plan's longest gallery would help. Not a flaw a player would name.

**R8. Reading the pictures. Follow-up (P6-10).**
Beyond the legend already listed: a scale bar (one cannot tell a 30 m level from a 300 m one; I misjudged seed 74 settlement 67 by a factor of two until I read the table); the join at its stored width (R1); items as small marks inside their room; and a label for the way down, since the two light-blue squares on a level (the shaft from above and the shaft below) cannot be told apart.

### The lead's questions

1. r2's findings: fixed, all three (above).
2. The joins: a visible flaw, and a stored one; fix before merge, by chaining to the nearest connected part (R1).
3. The recipe: does not show as sameness; restate the bound (R4).
4. Den size: not too small as a class; the 2 m strips are the fault; a minimum depth and `hold_row_deep_max` 7 (R3).
5. Seed 42 settlement 55: reads as a fall; restate the witness (R5).
6. Items and strongrooms: sensible, the strongroom well placed on population levels; too near the hub on cellar levels, and always 4 by 4 m (R6).
7. New: warren corridors without dens (R2); the split between plan parts and added parts in dwarven holds (R7).

### Patterns across the 200 worlds

- Dwarven holds with three or more joins: 1,697 of 1,748; with a crossing join: 1,183 (68%). Warrens with any join: 272 of 11,015.
- Rough population levels: 30 m of gallery per den at the median, 38 m at the 90th percentile; hewn 9 m and 17 m. Legs with no room: rough 23%, hewn 3% (seeds 0 to 39).
- Rough quarter rooms 2 m deep: 4.4%; 4 m or less: 28%. Hewn: none and 6.6%.
- Recipes on rough population levels: (6 legs, 5 rooms) 34.8%, (6, 6) 23.5%, (6, 7) 10.5%, (7, 7) 10.0%.
- Fallen dwarven holds: 160; great hall damaged in 63, an item in 118, a strongroom in 96.

### The four most telling pictures

1. `~/.cache/the-unmapped/out/p6-09d/r3-critic/s18-hold-23-L-2.png`: the fan of seven joins through a dwarven level (R1); `s21-hold-51-L-2.png` shows the same with four.
2. `~/.cache/the-unmapped/out/p6-09d/r3-critic/s25-hold-7-L-2.png` beside `s25-hold-7-L-3.png`: the warren witness, two levels now plainly different and as wide as the hall level.
3. `~/.cache/the-unmapped/out/p6-09d/r3-critic/s23-hold-74.png`: a fallen dwarven hold of three levels that shows its fall, with the strongroom at the far end of the lowest.
4. `~/.cache/the-unmapped/out/p6-09d/r3-critic/s74-hold-67-L-2.png`: the largest warren of 200 worlds, eight long galleries and ten small dens (R2, R3).
