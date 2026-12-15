# P6-04a Dungeon prizes (generator 0.48.0): world critic

Date 2026-12-15. Material: 200 finished 1024 worlds (seeds 0 to 199), 16 read in full (0, 5, 25, 36, 40, 60, 75, 90, 105, 118, 124, 135, 142, plus ruins and dens in 150 to 199 by aggregate), the viewer crops, the spec (r1) and the round-2 rulings. Dump and aggregate scripts were throwaway and are not committed.

## Verdict

The stage fixes most of F1 of the P6-04 critique (dungeons with no goal fell from about 70% to 45%, and every world now has a lesser item or an artifact), but the prizes are still mostly coin and plate in sacked ruins, carried relics are explained by monsters that often did not yet exist, and a minority of worlds remain thin, so it is worth merging with follow-ups.

## What works

- Variety inside one world is real: a mean of 6.5 distinct prize classes per world (hoard, artifact laid, carried, denned, arms, armour, relic, staff, regalia, coin, jewels, plate, ore, offerings); only 3 worlds show 3 or fewer. Seed 60 has a hoard, a laid artifact, deep-mine jewels with Moundthirk arms, a mine's ore, a hero's arms. Seed 90 has hoards, a lair that keeps a relic, a hidden cult's relic, an offerings cache.
- Most stories can be followed. Mine prizes cite `delving_deepened` and `mine_opened` (seed 118 s11: Clan Noudthoun's deepening of 4340 gives jewels and armour). Arms in a hero's lair cite `hero_slain` and name the hero (seed 5 s30, Feessvee; seed 118 s24, Ofytwi). Relics in ruins cite `order_seat_lost`, `cult_founded`, `cult_adopted` (seed 105 s141: House of Ieror's arms from the order seat lost in 3298 and a relic from a cult founded in year 176).
- Cast-out artifacts become dens (117 of 271 artifact prizes cite `artifact_cast_out`): a ruler threw a relic away and something now lives on it (seed 5 s541, the Silver Shield of Glecann).
- Floor items read as part of the world, not a patch: they are arms left in a sacked fortress and cite the sack (seed 142 s34 Cealbury 5826; seed 25 s19 Surdbrald 5539; seed 0 s111 Mierelo 4200).

## Findings

**F1. Carried relics: the monster often did not exist when the relic was lost (follow-up, high priority).** Of 60 carried relics in 200 worlds, 31 were lost before the tenant monster was born, by up to 3,144 years (seed 5 s77: the Silver Spear of Aendfol, lost 2642, taken by a Zhakul born 5786; seed 53 s42: lost 2809, monster born 5379; seed 5 s85: lost 5417, monster born 5900). `event_site` link 4 ties the loss event to the lair, so the browser will say a relic was "carried off" by something that came later. Also 36 of 60 go to Undead lairs and 12 to dragons. Suggested rule: only monsters born before the loss year (or within a short span after it) may take a group; otherwise it is a den or a laid relic.

**F2. Ruin caches and floor arms have no owner (follow-up).** The spec's `civ` = `settlement.owner_civ`, which is 0 once a town is ruined. Every cache and floor item in a fallen fortress prints `civ=0` (seed 25 p2 and p3, seed 142 p1 and p2, seed 0 p10 and p11, seed 124 p6 and p7). The answer to "whose arms lie here" is only in the source event. Use `founder_civ` (or the owner at the ruin event). 109 items in 200 worlds have civ 0.

**F3. The poorest worlds are still thin (follow-up).** Seed 142 has 2 prizes in 15 dungeons: a 1,368-worth jewel cache and floor arms at one site; three deep mines (levels 4, 4, 3), four lairs, a giant's lair and seven bookless-prize tombs hold nothing. Seed 25 has 5 prizes in 9 dungeons and its one item is the floor arms; seed 0 has 11 prizes (floor arms again the only item); seed 36 has 17 prizes of which one is an item (floor arms) and 14 are coin or plate. The floor gives one item but these worlds are still caches with a single token. 93 of 200 worlds have 3 or fewer items and artifacts; median 4. The floor applied in only 14 worlds.

**F4. Deep and active mines and lairs are still empty (follow-up).** Goal none: mines 61% (400 of 654), lairs 54% (1,628 of 3,037), levels 4 mines 82 of 92, level 3 mines 176 of 301. 180 dungeons with a living monster have no goal. The deepest hall of the mountain depths ending in nothing is the weakest anticlimax left; this is the remaining F1 of the P6-04 review. A held mine is ineligible by 8.1, so the empties are mostly the ones still working. Suggest a depth-3 lesser source (the smith's work) that ignores `held` for goal, or let a waking horror's mine keep a hoard.

**F5. Caches are monotone in kind, and mine ore has three values (follow-up).** 2,112 of 3,419 prizes are caches (62%); coin 1,049 (50% of caches), plate 729, jewels 159, ore 162, offerings 13. Ore worth takes only 400, 800 or 1,200 (116, 41, 5), jewels in mines 800 in 31 of 159, offerings 150 to 750. Town caches (848 sacked, 528 overrun) are the same shape every time: coin or plate with a worth from the town's population (worths from 1 to 1,964). A player will see "a cache of coin" about every other dungeon. The cache has no name; it needs a trait (whose treasury, strongroom or cellar) which the history can supply (the sacker, the overrun monster).

**F6. Dens are almost all undead (follow-up).** Of 109 dens with a tenant, 74 are Undead, 34 beasts, 1 none; all tenants unnamed. Cast-out relics are evil-leaning so the dead is explicable (T1), but 68% of dens one kind is monotone. Carried relics repeat it (36 of 60 undead). Suggest T2 (beasts) before T1 for a relic that is not evil.

**F7. The distance and terrain of a carried relic are plausible (fine).** Octile distance from loss anchor to lair, 2 to 196 cells, median about 80, all on the same landmass; the neighbour rule (L-P11) moved no relic across water. Only 6 pairs cross biome 4 and 10 (the same type). Not checked: terrain along the line (the layer is compressed; I did not decode it).

**F8. Source years skew late (fine, note).** Median source event year 5035; 52% of prizes cite events after 5000 and 11% before 3000; ancient stories rare. Old relics do appear (seed 105 year 176 cult_founded relic, seed 5 year 2626 artifact_made laid in a bone-house) but the old ruins are few. Linked to F8 of the earlier critique: this is history's late sacking skew, not the prize rules'.

**F9. Repeated shape (fine, minor).** `order_seat_lost` supplies 264 items (seed 5 has six in a row, s283, s363, s391, s394, s397 all Slatch Horde armour or arms in year 5408 to 5411 ruins); seed 105 has seven ruins from the House of Ieror and Court of Ellcen. A realm's lost seats read as a run, which is true to history. Worths out of scale: seed 90 s273 1,948 coin next to s264 127 and graves worth 2 to 3; population scaling is intended and fine.

## Patterns across seeds

- 200 of 200 worlds have at least one item or artifact; 14 depend on the floor.
- Prize totals: caches 2,112, hoards 364, artifacts 271 (62 lost, 64 hoarded, 117 cast out), items 667 (arms 222, armour 232, relic 201, regalia 12, staff 5).
- Dungeons with no goal: lairs 54%, mines 61%, ruins 40%, tombs 23% (book goals), barrows 87%; sanctums and temples 0%.
- Poorest worlds by prize count: 142 (2), 110 (4), 25, 52, 123 (5 each).

## Suggestions

1. Carried relic rule: require monster `born` at or before loss year plus a small allowance; otherwise den.
2. `civ` of ruin prizes: `founder_civ` or the owner at the ruin event.
3. A source for deep and held mines (depth 3) so level 4 is not empty; raise `smithwork` or add a deep-mine hoard.
4. Give a second lesser item to worlds under 3 items (floor_item as a minimum of 3, not 1).
5. Vary den tenants: weigh T2 above T1 unless the relic is evil; name tenants where a monster of that kind lived nearby.
6. Print a cache trait derived from its source event (who sacked, whose strongroom) so coin differs by story.
