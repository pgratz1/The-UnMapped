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
