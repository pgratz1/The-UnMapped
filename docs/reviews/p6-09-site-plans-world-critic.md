# P6-09 site plans: world critic

Generator 0.59.0, branch `p6/09-site-plans` at 72487a6f, binary `linux-gcc-release`. Default 1024 worlds of seeds 2, 25 (the poorest world of the calibration), 102, 73 (the most structures) and 146 (the largest tables). About 30 pictures read, from `render --site-plan` and `--hold-plan`; counts by SQL on the `structure*` tables. Nothing was built and no test was run. Worlds, pictures and the run log are in `~/.cache/the-unmapped/out/p6-09/critic/` (below: `critic/`).

## 1. Verdict

The four dungeon families read as the places they are meant to be and can merge; one rule should be fixed first, because in two of five worlds, the poorest among them, the world's great dungeon is a working dwarven mine with nobody and nothing in it (F1).

## 2. What works

- **The families are distinct at a glance, without a legend** (weak spot (e)). A cavern is a string of chamfered chambers on winding passages (`critic/s2-lair-big-s9.png`, `critic/s102-great-s282.png`); a mine is a straight haulage way with long drifts and small workings (`critic/s2-great-L2-crop.png`); a built place is a divided block with doors; a crypt is galleries with burial chambers hanging off them (`critic/s73-necropolis-s131.png`). A goblin warren's delving level is a mine with winding ways, visibly not dwarven work (`critic/s25-hold-goblin-h7-L-3.png`).
- **A dwarven mine has levels and long corridors to the ore**, as Paul asked: seed 2 site 15 has four levels, each hung from the far end of the haulage way above, with drifts of 50 to 150 m. Every mine in the five worlds is a child of its hold.
- **Ruined towers read as ruins** (weak spot (f)): lost storeys, a top floor open to the sky, collapsed and damaged rooms, the stair still passable to the book room. `critic/s102-tower-ruin2-s40.png` (9 of 22 rooms collapsed) and `critic/s2-tower-ruin-s40.png` are the best of the set.
- **The major catacomb has many levels with the dead on each** (ruling R2-2 holds): seed 73 site 151, three levels, 70 rooms, 34 items, a sealed door (`critic/s73-catacomb-s151.png`); seed 2 site 64 has burials on both levels and no gallery tapers to a point (R2-3).
- **Tombs and sanctums tell a small story in their shape**: a way in, a stair, a guard room, the vault behind it (`critic/s2-tomb-s271.png`, `critic/s2-sanctum-s59.png`).
- **Dug ways are there and legible inside one structure**: a sealed barrow entered by a burrow (`critic/s2-barrow-dug-s143.png`), three burrows through a fallen undercroft (`critic/s146-undercroft-ruin-s200.png`).
- **The poorest world is not boring in its plans**: seed 25 has 38 structures, a seven-storey tower (site 21), a three-level lair (site 16), two undercrofts with four and five items, and a goblin capital with three delving levels (settlement 7). Its one weakness is F1.

## 3. Findings

### F1. The great dungeon can be an empty working mine (fix now)

Seed 2: the great dungeon is site 15 (structure 91), a mine in use by a living dwarven hold: 80 rooms on four levels, `dungeon` row with no inhabitant and no goal, no prize, **0 items** (`critic/s2-great-s15.png`). Seed 25, the poorest world: site 3 (structure 12), the same: 62 rooms, in use, 0 items. Rule 9.5 orders candidates by (levels, prizes, id), so an empty mine of three or four levels beats every dungeon with fewer levels. Both worlds have real candidates: seed 2 has a lair with an inhabitant and a prize (site 9, 13 rooms) and a fallen mine with two prizes (site 43); seed 25 has a three-level lair with a monster (site 16) and two taken undercrofts with two and three prizes (sites 22 and 19).

The floor F1 was meant to promise each world one large place worth delving. A staffed mine with nothing in it is large and not worth delving. By contrast seed 146's great dungeon is what the rule should give: a mine taken from its hold, 66 rooms, 12 collapsed, two prizes, a burrow (site 28, `critic/s146-great-L3-crop.png`). This is the real problem behind weak spot (g): a mine as the great dungeon is fine, an empty one is not.

Suggested rule: a candidate must have an inhabitant or a goal (or its structure's state must not be 1, in use); among those the present order. Only when none qualifies fall back to today's rule. No draw is needed.

### F2. Most goblin holds are a hall and four sticks on one level (later; put to Paul)

Goblin holds are the commonest structure of every world, and 80 to 90% of them store exactly five rooms on one level: seed 2, 65 of 79 holds; seed 102, 75 of 83; seed 73, 116 of 132; seed 146, 97 of 124. The picture is a 20 m great hall and four galleries 2 m wide lying 30 to 60 m away, joined by hairlines (`critic/s2-hold-small-h12.png`; the same for the capital of seed 25, settlement 7, 7,000 people: `critic/s25-hold-goblin-h7-L-1.png`). Quarters reach a second level only from 3,000 people (`quarter_pop_2`), which in seed 2 is 10 of 66 goblin holds, and a third in one hold per world or none. Goblin holds have almost no seat or civic halls (seed 73: 7 seat halls and 44 civic halls in 132 holds, nearly all dwarven).

Against Paul's decision (goblin realms in three dimensions, great halls underground, quarters on several levels) only the largest warrens qualify. The geometry comes from the P6-08c goblin plan, so this stage records it faithfully. For P6-10: lower `quarter_pop_2` and `quarter_pop_3` (for example 1,000 and 3,000) so that a mid-sized warren stacks its galleries, and give the goblin kit below-ground civic plots.

### F3. Dwarven holds read as a heap: halls and galleries overlap on one level (later; before the 3D track builds holds)

Weak spot (a). Seed 2 settlement 41 (`critic/s2-hold-form2-h41-L-1.png`): the seat hall overlaps a civic hall, three gallery bands cut through halls, and one civic hall lies on the gallery to the south-east. Seed 25 settlement 15 (`critic/s25-hold-form2-h15.png`) and the hill hold seed 2 settlement 71 (`critic/s2-hold-form1-h71-L-1.png`, a wheel of eight spokes over five halls) are the same. As a picture it is ugly but still says "hub with halls and quarters". As data it matters more: rooms that overlap at one floor height cannot be built as stored. It affects every dwarven hold with galleries (11 to 17 per world here). The origin is the P6-08c placement. A mitigation inside this stage, if the plan cannot move: a gallery whose band overlaps a hall goes to a lower quarter level whatever the population.

The great hall is also the smallest hall of a large hold (20 m against a seat hall of 60 m in settlement 41). In a hill hold it is the gate hall by rule; the name promises more than the room gives.

### F4. A fallen hold shows no wear at all (later)

Rule 12.3 never touches a hold room that comes from a plan part. So every ruined hold is intact: 12 of 13 decayed holds in seed 2 have no damaged or collapsed room, 39 of 39 in seed 73, 33 of 33 in seed 146. Seed 146 settlement 56 fell, stands at decay 3 and is held by a monster, and its picture is that of a living hold (`critic/s146-hold-ruin-h56.png`). A ruined tower shows its age and a ruined dwarven city does not, which is the wrong way round for this world's tone. Suggestion: allow state 1 (damaged) on hold halls and galleries by the ordinary `damage_<d>` chance, and collapse on galleries that hold no item path.

### F5. Every floor of a tower is the same four rooms (later)

Weak spot (d). Seed 2 site 47: seven levels, each four rooms of 4 m, with one wall that sits at one of two positions; seed 25 site 21 and seed 146 site 105 the same (`critic/s2-tower-use-s47.png`). Towers are 8 to 12 m across, which is a fair size for a caster's tower and reads well at scale. But the only room with a role is the book room on the top storey: 3 or 4 of 80 tower rooms per world. Paul's "rooms on each floor" is met, "laid out like a building" only just. Suggestion: one role per storey from a short list (hall at the ground, store in the cellar, workroom, bedchamber), and one or two rooms on the upper storeys instead of four so floors differ.

### F6. Mine levels repeat one herringbone and the workings are small (later)

Weak spot (b). Workings are 4 to 12 m (mean 7 to 8 m) at the ends of drifts 100 m long, so at any scale that shows a level they are dots; the whole-structure picture of a great mine is hairlines (`critic/s2-great-s15.png`). At scale 5 the level reads well (`critic/s2-great-L2-crop.png`). It matters little: the long drifts are what Paul asked for. What is missing is variety: every level of every mine is a straight spine with drifts at right angles, and the levels of one mine differ only in lengths. For P6-10: one larger stope per level (16 to 24 m) where the ore was, and a drift that bends.

### F7. A temple confined to one cell stays a two-room hut (later)

Seed 102 site 49, the fallen temple that was the four-room great dungeon before R2-1: three levels of two rooms on a 12 by 16 m footprint (`critic/s102-temple-s49.png`). R2-1 moved the great flag to a lair, which is right, but the temple with its relic is still the smallest "temple" one could draw. The calibration names the cause (a town plan reserves the cell).

### F8. Undercrofts and outposts are grids (later)

An undercroft, "the cellars of a fallen town", is one solid block of 26 m with no passage: one large house's cellar (`critic/s73-undercroft-s128.png`). An outpost, "a monster's camp: a rough house", is a three by four grid of equal 4 m rooms (`critic/s25-outpost-s4.png`). Both are legible as built places and neither says what it is. Seed 73 has 51 outposts. For P6-10: a corridor or yard in the undercroft; fewer, unequal rooms for the outpost.

### F9. Items: visible, sensibly placed, but all alike and sometimes outside their room (later; drawing only)

Weak spot (c). Placement is right everywhere looked at: the inhabitant in the red room, the prize in the vault behind it, the dead in their chambers, books in the book room. In small plans the discs are plain. Two flaws: every kind is the same white disc, so a monster, a hoard, a burial and a key cannot be told apart; and the row of discs runs out of its room (four discs across the inhabitant room into the vault in `critic/s146-undercroft-ruin-s200.png`; a disc outside the tower wall in `critic/s102-tower-ruin2-s40.png`). In a great mine at default scale the four items of seed 146 site 28 cannot be found. Suggestion: colour by item kind, wrap the row inside the room.

### F10. Whole-structure pictures of large plans waste their space (later; drawing only)

Every panel uses the bounding box of the whole structure, so a four-level mine is four panels that are each three quarters empty, at 1 px per metre. A panel cropped to its own level (with the shaft squares kept) would show a great mine at two or three times the scale.

### F11. No burrow joins two structures (later; drop the target)

Weak spot (h). None in the five worlds, as in the calibration's 200. It does not matter: burrows inside a structure and into sealed barrows are present in every world looked at (6 to 14 burrow links) and carry Paul's "monsters may dig connections". The 2% target can be dropped, or the rule kept for fixtures only.

### F12. Half the ruined barrows and a third of sealed crypts are one intact chamber (later, accepted)

Barrows are one room by rule and are a third to a half of all structures (195 of 447 in seed 73). As a plan each is a square with a disc. Accepted as what a barrow is; noted so that nobody reads the structure count as a count of dungeons.

## 4. Patterns across seeds

- Great dungeon: an empty working mine in 2 of 5 worlds (seeds 2, 25), a taken mine with prizes in 1 (146), a three-level lair of 32 rooms with a prize in 2 (102, 73).
- Goblin holds with exactly five rooms: 80 to 90% in 4 of 5 worlds; seed 25 has 7 of 9 holds at five rooms.
- Ruined holds with any wear: 1 of 85 across seeds 2, 73 and 146.
- Towers: 4 rooms on every floor in 4 of 5 worlds' largest tower; book rooms 3 or 4 per world.
- Mines: none without a parent hold in any world; all dwarven.
- A burrow between structures: 0 of 5.

## 5. Suggestions

1. **Before merge (F1):** the great dungeon must have an inhabitant or a goal, or not be in use; fall back to the present rule only when no candidate qualifies.
2. P6-10: `quarter_pop_2` and `quarter_pop_3` lower, and a gallery that overlaps a hall moves down a level (F2, F3).
3. P6-10: wear on fallen holds by the ordinary damage chance (F4).
4. P6-10: tower storeys with a role each and fewer rooms above the ground floor (F5); one large stope per mine level (F6).
5. Drawing only, any time: item colour by kind and discs kept inside the room (F9); panels cropped to their level (F10).
6. Drop the cross-structure burrow target (F11).

## 6. Pictures most worth showing Paul

1. `~/.cache/the-unmapped/out/p6-09/critic/s73-catacomb-s151.png`: the three-level major catacomb.
2. `~/.cache/the-unmapped/out/p6-09/critic/s102-tower-ruin2-s40.png`: a ruined tower with collapsed rooms and an open top.
3. `~/.cache/the-unmapped/out/p6-09/critic/s2-great-L2-crop.png`: one level of a dwarven mine at scale 5.
4. `~/.cache/the-unmapped/out/p6-09/critic/s2-lair-big-s9.png`: a creature's cavern with its vault.
5. `~/.cache/the-unmapped/out/p6-09/critic/s2-hold-form2-h41-L-1.png`: the mountain hold as a heap (F3), beside `s2-hold-small-h12.png` for F2.
