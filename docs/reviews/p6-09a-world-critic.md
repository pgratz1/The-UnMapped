# P6-09a new named monsters: world critic

2026-12-25. Generator 0.61.0, 1024, shipped data. Read-only review.

**What was read.** The nineteen kept worlds in `~/.cache/the-unmapped/out/p6-09a/calib/final/` (seeds 0 to 15, 69, 129, 195): every new-kind monster by script (72 monsters, 77 lairs: lair cell, biome, height rank in its region, distance to a lake, raid targets and distances, events caused, derived dungeon, prize and hook rows), full history reports of all nineteen written to scratch, and close reading of seeds 0, 2, 4, 5, 7, 9, 14, 69, 129 and 195. The 198 per-world JSON files of the final sweep against the 198 matching base files (0.60.0) for the pooled figures. One map (seed 7, biomes with markers).

**Not read.** No floor world is among the kept files (the eight floor worlds are seeds 36, 59, 84, 90, 131, 156, 187, 199), and none of the calibration's poorest-by-kind worlds except seed 5. Those are judged from their JSON lines only; F9 says what that leaves open.

## 1. Verdict

Pass with findings: the four kinds read as part of the history and three of them give it something no old kind gives, but the hag is deedless in almost half her appearances, three report lines read wrongly, and the stage costs the worlds about a third of their fallen dwarf holds.

## 2. What works

- **The hydra is the best addition.** Seed 9, Ukh'grakh the Many-Headed, is a chain a player can walk end to end: appears 1125 (e25); empties Lieninn in 2099 (e58, e59) and overruns Cevele in 2100 (e65), after which "Thistlethorn Tangle became known as the Haunt of Ukh'grakh" (e67); a hero rises and a smith forges the Silver Sword of Fecoe for the hunt (e169, e170); the hydra carries the sword off to its hoard in 3384 (e312); "Cillri Skyhunter of the House of Motheme was slain hunting Ukh'grakh" in 4967 (e874); and in 4976 "its wounds closed, and it was not slain" (e879). At the present it sleeps on the ruin with the sword, and the world holds three hooks on it (`relic_hoarded`, `lair_near_town`, `hero_lost`). Seed 14's Barz lives from 1400 to 5986, is twice driven off by the Grotch Mob and is slain by a hero fourteen years before the present (e1250). Seed 69's Azaark is maimed twice and still asleep at the end.
- **The hag, when she has neighbours, starts long chains.** Seed 4, Old Mother Geard: six raids in 25 years empty Elaenaedell (e56, e57), a road is given up (e61), the hero Fiennae slays her (e63) and founds a guild and an order (e65, e66); a god, "angered by a monster slain", sends a pestilence (e72) and then a dark spear (e73) that corrupts Fiennae in 2355 (e148) and turns the Court of Meithiell to conquest twelve centuries later (e253, e283). That is the tone the design asks for.
- **The griffin leaves ruins and treasure talk.** Seed 7, Meas the Sky-King, empties Iraenn and Elithaesdell (e86, e97), is driven off and moves 78 cells to the Drear Pikes (e104); the hunter founds the Red Lion Company, which still has houses at the present. Seed 0's Ashard dies of age on a hoard of 1,214 with a `prize_talk` hook on the nest.
- **Lair ground is right in every case checked.** All 35 griffin lairs sit on the highest free cell of their region (32 alpine, 3 highland moor); all 8 serpent lairs touch a lake; all 24 hag lairs are in fen, marsh or temperate forest; all 8 first hydra lairs are in fen. No fallback lair.
- **Moves are modest:** 78, 119 and 163 cells (1.2 to 2.6 km) in the three moves of the kept worlds.
- **No monster name is used twice** in any of the nineteen worlds, and no root equals a settlement's name.
- **Variety rose.** Kinds of named monster per world: median 5 at base, 7 now. Worlds with no living monster at the end: 6 at base, 3 now.

## 3. Findings

### Should fix in this stage

History closes again after this stage, so anything below that needs a rule or a stored template to change has no later slot.

**F1. Hag raids print small numbers as digits (text defect).** With the wasting clause the dead are written "2 died", "7 died", "8 died"; every other raid line spells them ("two died", "seven died"), and the spec's own sample reads "four died, and a wasting lay on the land for 40 years". Seed 4: e48 "2 died", e49 "7 died", e52 "8 died", beside e44 "one died". Across the nineteen worlds: 6 lines with "2 died", 4 with "7 died", 3 with "8 died", 2 each with "3 died" and "5 died"; "one" is still spelled. No non-hag raid line shows a digit below 10.

**F2. A roaming griffin is "driven back to its lair" and "driven from" it in the same year.** All three moves in the kept worlds read as a contradiction: seed 7, 2104, e103 "The Realm of Rasglae drove Meas the Sky-King back to its lair in Illwood." then e104 "Driven from Meas' Aerie, Meas the Sky-King took a new lair at the High Nest of Meas in the Drear Pikes."; the same pair at seed 11 (e612, e613) and seed 12 (e3136, e3137).

**F3. The hag is not "near people", and 11 of 24 hags do nothing.** The spec's purpose table puts her "deep in a wet wood, a fen or an old forest, near people"; no rule asks for people. Hags with no raid in their whole life: seed 1 m3, 5 m2, 7 m4, 10 m4, 11 m1, m2 and m10, 13 m5, 15 m4 and m10, 195 m1. At their appearance the nearest living settlement lay 482 cells away (seed 5), 492 and 481 (seed 11), 300 (seed 13), 293 (seed 1), 263 (seed 10): four to eight kilometres. Each lives exactly 600 years and dies ("Old Mother Edum, a hag of the old wood, died of great age in Ryebank Plain", seed 5, e23). Over the 198 worlds, 41 of the 134 worlds with a hag have no hag raid at all, against 4 of 149 for the griffin and 4 of 104 for the hydra. Each deedless hag leaves a one-level dungeon with no inhabitant, no goal and no prize (see F7).

**F4. The wasting line repeats itself, twice over.** (a) The clause is added to every raid: seed 4 has six lines in 25 years ending ", and a wasting lay on the land for 40 years" (e44 to e55), although only the first lays a new wasting and the rest renew it. (b) With the phrase "laid a wasting on" the sentence says it twice: "Old Mother Geard laid a wasting on Lomo; 7 died, and a wasting lay on the land for 40 years." (seed 4, e49); 24 such lines in the nineteen worlds.

**F5. A lake serpent raids across dry land.** In 2 of the 4 serpents that raid, the target is on a different lake from the lair: seed 0, Vifaegli Coldcoil "rose from the lake against Thourd Hold" five times (e826 to e841), Thourd Hold being 63 cells from the lair and on another lake; seed 4, Rafa of the Deep Water on Gudteardford, 65 cells away. That is 6 of 36 serpent raids. The spec expected "nearly always" its own lake. The purpose table calls it "a monster of one water".

### For Paul or the lead to decide (L-A39)

**F6. The worlds are not poorer in general, but they lose fallen holds.** Pooled over the 198 worlds read at both versions:

| | base | 0.61.0 |
| --- | --- | --- |
| standing settlements, sum (median) | 17,060 (85) | 16,804 (82.5) |
| population, sum | 43.65 M | 43.30 M |
| ruined settlements, sum | 5,080 | 5,271 |
| monster raids, median (sum) | 55 (11,669) | 77 (15,760) |
| killed by monsters, sum | 871,546 | 1,121,733 |
| settlements fled, sum | 686 | 886 |
| heroes risen / slain | 657 / 60 | 872 / 86 |
| wars declared, median | 26 | 26 |
| mines opened, sum | 646 | 597 |
| worlds with a deep waking (wakings) | 105 (129) | 88 (109) |
| worlds with a lost hold (holds lost) | 48 (88) | 35 (62) |
| worlds with more than 150 raids | 0 | 4 (most: 186, seed 152) |

Standing settlements fall by 1.5% and population by 0.8%; ruins rise by 4%; a world gets a third more heroes. That is a fair trade and the worlds do not read harried: in the ten read closely the new kinds' raids come in bursts of a few years between long sleeps, and each burst ends in a flight, a hero or a hunt. Per-seed before and after cannot be compared (seed 5 goes from 62 to 82 standing, seed 2 from 88 to 67): the new draws change the whole history, so only the pooled figures mean anything.

The cost is narrower and sharper than "mines fell 8%": **holds lost fall by 30% and the worlds that have one fall from 48 to 35**; the median world now has no deep waking (median 1 at base, 0 now). A dwarf hold lost to the deep is the darkest ruin the generator makes and the seat of the great dungeons of P6-09d. The share within deep wakings is unchanged, as L-A39 says, but the absolute loss is real content. I would not block on it; I would not leave it unsaid either.

### P6-10

**F7. Twenty-four of 77 new-kind lairs are empty dungeons.** A lair whose monster died or was slain without hoard gets a `dungeon` row with inhabitant 0, goal 0, one level and no prize (all eleven deedless hags; also slain griffins with hoards: seed 9 m10 hoard 379 and m13 hoard 359, seed 10 m17 hoard 890, none with a prize row). A player who walks to "The Black Hearth of Edum" finds nothing and no record of anything. This is the old kinds' rule, but the hag multiplies it.

**F8. Lairs stack on one cell.** Because the eyrie is the region's highest free cell and a closed lair frees it, later monsters take the same cell under a new name: seed 7 has four sites at (438, 530): "Meas' Aerie | Kig's Hollow | The Eyrie of Grib | The Barrows of the End of Tokgru"; seed 7 (748, 499) "The High Nest of Breld | Brick's Aerie"; seed 9 (563, 625) "The High Nest of Bard | The High Nest of Ashim"; seeds 12 and 15 likewise; seed 1 has two hags' hovels on (720, 356). Eighteen stacked cells in the nineteen worlds, ten of them involving a new kind. Two aeries of two griffins on one crag is good history if it is told as one place; as built it is two sites, two names and two dungeon rows at one point.

**F9. The floor is unread.** Eight worlds of 198 (4%) get the floor monster and every one is a hydra, alive at the end, with 3 to 15 raids, so by the numbers it acts and does not sit idle. Whether a hydra that appears at or just after year 3,600 reads as arbitrary could not be judged: no floor world was kept. The rule starts it at one fixed year share in every world, which a reader of two floor worlds would notice.

**F10. A hydra that overruns a hamlet lives outside the fen under a fen name.** Seed 7, Dark'muurz Fenmaw: "The Mire of Dark'muurz" is the ruin of a hamlet in temperate forest, 60 cells from its wallow; seed 9, "The Mire of Ukh'grakh" is in temperate forest in Thistlethorn Tangle, 133 cells from the fen. Two of the three hydras that overran anything. The story is good; the name is wrong for the ground.

### Notes

**F11. The griffin ranges farther than the dragon.** `range_hops` 3 against the dragon's 2. Raids at 300 to 427 cells from the nest (4.8 to 6.8 km on a 16.4 km map) are common: seed 0 Ashard up to 423 cells, seed 11 Alean 427, seed 3 Duntreld 405. Half of all new-kind raids are griffin raids (2,177 of 4,342). Plausible for a flier, but "harried the high pastures of" is said of lowland towns and goblin holes alike.

**F12. Hag pronoun.** "Old Mother Geard, a hag of the old wood, made its lair"; the spec's own prose says "her raids". "Granny" and "Old Mother" with "its" jars.

**F13. Some griffin names are plain English words.** Human syllables with the bare `{root}` form give "Brick" (seed 7), "Dont" (seed 5), "Tint" and "Stid" (seed 13), "Bard" (seed 9), and with a form "Beam Goldwing" (seed 2), "Cecksack Goldwing" (seed 12). The hag forms carry such roots better ("Granny Gock") than a sky-king does.

**F14. Lifespans are exact.** Every unhunted hag dies 600 years after she appears (1125 to 1725, 1225 to 1825, 575 to 1175, 2945 to 3545, 1475 to 2075) and every griffin near 1,500 (400 to 1900, 1800 to 3300, 1900 to 3400). In the `[monsters]` list of seed 12 three griffins in a row read "since 400 ... ended 1900", "since 1800 ... ended 3300", "since 1900 ... ended 3400". The old kinds do the same; the new ones make it visible because they are seldom killed.

**F15. The summary report shows none of the three new behaviours.** At summary level seeds 4, 7 and 9 print no `monster_moved`, no wasting line and no "wounds closed" line (salience 35, 15 and 30 under thresholds near 76); only seed 11 shows its move. The consequences do show (ruins "abandoned for fear of Meas the Sky-King", `; maimed 1` in `[monsters]`), so nothing is lost for a careful reader.

**F16. One village raided 21 times.** Seed 2, Safel Coldcoil against Guk-Snogg: seven raids in 5094 to 5107 with 109 to 168 dead each (e725 to e734), 21 raids in all, and the village of 3,787 stands. Below the wyvern's 25 on Skraz Pit in seed 9, so not new, but the serpent's narrow prey makes it the usual case where one village holds the shore.

## 4. Patterns across seeds

- New-kind monsters with at least one raid, nineteen worlds: griffin 30 of 32, hydra 8 of 8, hag 13 of 24, serpent 4 of 8.
- Worlds with the kind but no raid by it, 198 worlds: hag 41 of 134, serpent 18 of 63, griffin 4 of 149, hydra 4 of 104.
- Hydras: 8 in nineteen worlds; 6 alive at the end, 2 slain by a hero (seeds 12, 14), none by a levy; maimed in seeds 9, 11, 15 and 69.
- Moves: 3 in nineteen worlds (seeds 7, 11, 12), each one move.
- Kin places removed: 0 in 6 worlds, 1 in 5, 2 to 4 in 7, 7 in one (seed 12, which still has seven griffin places).
- Slayer epithets seen: Skyhunter and Witchbane; no Hydrabane or Serpentbane in nineteen worlds (the two hydra slayers carry no such epithet in the report, and both slain serpents fell to a realm's hunt, not a hero).

## 5. The three worlds with three kinds

None is boring; one is thin.

- **Seed 129** (griffin, ogre, troll; 4 monsters) is among the richest histories of the set: 52 wars, 85 battles, 25 sacks, 35 ruins, 7 cults of which 2 hidden, 10 orders, 7 dark deeds, 40 hooks of 15 templates. Its griffin made 20 raids and emptied four settlements. Its lack is at the present: **no monster is alive and no lair is open**, so a player has no named monster to meet.
- **Seed 195** (hag, troll, undead; 12 monsters) is lively: five risings of the dead, three hags of whom two were slain by heroes, 77 raids, 29 ruins, 9 orders, three monsters asleep at the end.
- **Seed 69** (hydra, troll, wyvern; 7 monsters) is the thin one: 15 battles, 6 sacks, 10 ruins, 20 hooks of 6 templates, one mine. What it has is the stage's own gift: Azaark the Many-Headed, 16 raids, 2,223 dead, maimed twice, asleep on a hoard of 245 at the present. At base this world had one kind.

So the count of kinds is a poor measure of dullness here: the world with the fewest monsters is the busiest in every other way, and the thinnest world is held up by its hydra. L-A30's course (report, let P6-09b and P6-09c add to these worlds, re-measure at P6-10) is sound. For P6-10 I would measure seed 69 by hooks and ruins, and seed 129 by "a living named monster or an open lair at the present".

## 6. Suggestions

1. **F1:** make the number in the `dead` choice print as words below ten when a second choice follows it in the template, as it does when it is last.
2. **F2:** give `monster_driven_off` a text for a monster that then moves, or let `monster_moved` stand alone for that year: "The Realm of Rasglae drove Meas the Sky-King from Meas' Aerie; it took a new lair at ...".
3. **F3:** let a hag appear only in a region with a living settlement within her `range_hops`, or weight her `wake_rate` by the people in reach (0 with none). Her share of worlds will fall; raise `wake_rate` to hold NM1.
4. **F4:** write the clause only when the raid lays a new wasting on the region (no entry for that monster and region before), and drop "laid a wasting on" from her `raid_phrases` in favour of a phrase that does not name it ("blighted the byres of").
5. **F5:** for `prey = shore`, take as candidates only settlements near the lake of the lair cell (the `lake` layer's id), not any lake.
6. **F6:** if the lost holds are wanted back, the cheapest lever is the griffin: `range_hops` 3 to 2, or a lower `raid_permille`, since it makes half the new raids. That its raids are what closes mines is my guess from where it nests, not something I measured; a kinds-off run with only the griffin removed would show it. Otherwise record the fall as accepted.
7. **F7, F8:** a later monster that takes a cell where a closed lair lies reuses that site (one place, two tenants in its record); an ended lair with no hoard and no deed gets no dungeon row, or a tenant by the rule Paul decided for empty fallen holds (Q-P6-09d-6).
8. **F9:** keep one floor world (seed 199: 21 hydra events, 15 raids, one maiming) for the P6-10 critic, and consider spreading the floor's year by a keyed draw over the last 40% of the span.
9. **F10:** name an overrun lair by the overrun's own forms ("The Ruin of ...") when the cell's biome is not one of the kind's `lair_biomes`.
10. **F12 to F14:** a per-kind pronoun field used by the three monster templates; drop the bare `{root}` weight for the griffin or name it from the elven or dwarven syllables; jitter `lifespan_years` by a keyed draw of about a sixth.

## 7. Against the design doc

Nothing contradicts section 5. It lists hydras, hags, griffins and lake serpents as creatures of place and says history "is reopened once, at the end of phase P6, for the new named monsters"; the nouns keep the named one apart from its lesser kin ("a hydra of many heads" against "a hydra of the deep fen"). One line is strained by F3: "A named monster has a lair, a territory, a hoard and a kill list". Eleven of 24 hags have only the lair.
