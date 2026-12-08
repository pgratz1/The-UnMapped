# FA-04 Knightly orders: world critic's read

Generator 0.39.0, report v20. Sixteen default worlds at 1024: seeds 0 to 7 and 100 to 107, summary and full reports (files in `~/.cache/the-unmapped/out/fa-04-critic/`, `s<seed>.summary.txt`, `.full.txt`, `.db`). Counts below are over those 16 worlds: 63 foundings, 271 `order_fought`, 31 `order_master`, 8 `order_chapter` (in 4 worlds), 49 `order_seat_lost`, 3 `order_bereft`.

## Verdict

The orders are well tied to figures and causes: every founder is a named ruler, hero or champion, and every founding cites an event. But they read as a thin, repetitive layer. A border order is a template with a different noun, the stream of `order_fought` lines is dull, the summary hides most of what the full report shows, and no order's death or exile has a visible story. None of this blocks the merge. All of it can wait for FA-04a.

## What works

- Every founding cites a cause and names the founder and the realm. The founder is a figure the reader has met: 16 hunt orders say "having slain Old Beegsleerk" (seed 0, e62, citing the hero's kill e60), and the holy order of seed 3 is founded by "Naesill Chosen of Camo", a champion.
- Charges that carry a real cause read well:
  - Relic: "To keep a treasure of the realm, Dreezsnaz the Old of the Sneegg Horde founded the Faithful Hand Sworn, sworn to guard the Black Idol of Greekotch" (seed 3, e81, citing the god's gift e80).
  - Pass: "Where its people had held the pass, Kuz of the Warrens of Zozdrank founded the Eagle Gate Sworn, sworn to hold the pass" (seed 6, e405, citing the battle at the pass).
  - Horror: "Above the sealed deep, Graimdro the Old ... founded the Oath-Guard of the Last Door, sworn to keep the horror bound" (seed 7, e414).
- The exile line reads as a story: "When the Kotch Horde fell, the Sworn Band of the Shield Wall left the Den of the Shield Wall at Dreekutch for exile with the Warrens of Snank" (seed 104, e1221). "Kept its watch" (seed 107, e641) and "was disbanded" (seed 107, e663) are clear.
- `[orders]` block and realm `orders:` lines are present in all 16 worlds. Counts match: seed 107 "orders: 8 ... keeping watch 1, disbanded 1; seats lost 12".

## Findings

### F1. One sentence is repeated: the border order carries the founding (33 of 63 foundings, charge 1)

"X of the House of Nife founded the Last Stand Wardens, sworn to the realm against the Baskeeb Mob, with its seat at ..." (seed 0, e178). This form opens 33 of 63 foundings, and 49 of 63 have no opening clause at all (relic 8, holy 3, pass 2, horror 1 do). Counting only the fit-0 border orders:

- The cause is nearly always a truce or peace ("made peace after 16 years of war, neither the victor", seed 0 e177; seed 104 e497 a peace). The text never says so. The great war, the thing the design asks for ("usually after a great war"), is missing from the line. It is only in the cause link.
- Only the foe's name is given, not the war's years or the lost region. Compare the relic and pass lines, which carry a "Where..." or "To keep..." clause. A line like "After the war with X, which ended in a draw in year 3238" would fit the dark tone far better than the bare oath.
- Two sub-forms ("with its seat at", "raised the", "raising its hall at") are the only variety. They are chosen without regard to the story.

For FA-04a: give charge 1 an opening clause from the cause (war ended, region ceded, truce) and say who was the foe's last victory.

### F2. The summary hides most orders

Every summary has an `orders:` line per realm (all 16 worlds), but foundings are missing from the summary event list in several worlds: seeds 1 and 100 show 0 of 2; seed 105 shows 1 of 5; seed 5 shows 1 of 5; seed 103 shows 2 of 7; seed 101 shows 2 of 6; seed 107 shows 3 of 8. Over the 16 worlds the summary holds 36 of 63 foundings. Of 49 seat losses only 5 are in a summary, no `order_master` (0 of 31) and no `order_fought` (0 of 271). Exile and bereft lines (3) are in the summary only when other pins carry them. A reader of the summary meets an order only as a name in a `orders:` line. Orders that outlast their realm (seed 103, 104, 107) are not mentioned except in `orders:` and `[orders]`. Suggest pinning foundings and fates (bereft, disbanded) like the vassal pins.

### F3. `order_fought` is a dull stream (271 lines)

- 93 of 271 say "stood in vain with", 86 add "beneath the walls of its seat"; the rest "fought beside". The wording has three shapes.
- Seed 107 (30 lines): the Hunting Horn Wardens "stood in vain with the Court of Rasen against the Warrens of Krob" (e191), again (e262 against the Slig Horde), and so on; the Old Charter Sworn and the Grey Tower do the same eight times between years 4327 and 5785 (e940 to e1851).
- Seed 101 has 40 lines, seed 103 31, seed 5 29. Two or three orders of one realm fight the same battle in a row (seed 107 e438, e439, e440 in year 3351; e655 to e657 in 3673) and each gets its own line, a duplicate of the battle line above.
- The line gives no result for the order (who of it fell, who led). "under X" appears rarely.

For FA-04a (when orders get a battle benefit) these lines should carry the effect; until then group them by battle or drop to full level only (as is, they are not in the summary, which is right).

### F4. Seat losses stutter: a new seat lost again at once

Seed 107: the Wardens of the Burning Lair lost the Burning Lair Watch to ruin, and raised a new seat (e613, 3655); lost again (e626, 3659); lost again (e634, 3661); then bereft (e641, 3662): four seats in seven years. The Hunting Horn Wardens of the same world lose five seats from 3322 to 3674 and are disbanded (e663), all "to ruin". Seed 107 has 12 seat losses, seeds 101, 103 and 105 have 7 each. 26 of 49 losses are "to ruin" and 23 "to the enemy". The wording never says which ruin (plague, flight, sack) although the cause is cited; "lost X to ruin" repeats in 26 lines. A new seat in a town about to fall, with a sack by the same foe in the same year, is implausible: the realm "raised a new seat" three times in the middle of its collapse. Suggest the rule choose a seat away from the enemy, or say "fell back to" and name the cause.

### F5. Fates have thin stories

Only 3 of 63 orders are bereft (two exile, one watch), 3 are disbanded (shown in `[orders]` in 3 of 16 worlds), 0 were chapters at E in 12 of 16 worlds (chapters in seeds 3, 5, 102 only, 8 events). The exile in seed 103 (the Broken Lance of the Greexskrak Horde, e1202) is the one case with a host and a year. The design sells "orders can outlive their realm"; here there are three examples in 16 worlds, and no order is ever "keeping watch" over a ruin that a reader could later find except seed 107. The disbanded line (seed 107 e663 "lost the Hunting Horn Watch of Siecofae to ruin, and was disbanded") gives no reason beyond the ruin. Consider a flavour clause on the fate: "the last knight died" and "the oath is kept still".

### F6. Races are unevenly served

By the realm named in the founding: goblins and orcs (Horde, Mob, Warrens) 32 of 63, elves 14, faeries 6, humans 8, dwarves 1 (a Clan, seed 7). Dwarves are the one race with a mine, pass, and horror story and have 1 order in 16 worlds. The 1 is the horror order (seed 7, e414), which is fine, but dwarves never found a pass order. Note that 24 of the 32 goblin/orc foundings are charge 1 border orders (orcs found them after every peace); it makes the orcs the most pledged of knights.

### F7. Names: duplicates and thin seat names

- Duplicate order stems inside one world: seed 103 has the Sworn Band of the Broken Lance (Greexskrak Horde) and the Wardens of the Broken Lance (Nonalie) at once; seed 101 has two "Red Rampart" orders (e282, e758), 1,500 years apart. Within one world this reads as a bug or a deliberate rivalry that is never remarked.
- The holy order's seat has an unrelated name: "Wardens of Camo ... seat at the Bower of the Seventh Seal" (seed 3 e179); "Sworn of Sisstus ... the Den of the Open Hand" (seed 5 e763); "Wardens of Ielaeitho ... the Morning Hymn Watch" (seed 102 e23). These are fine but never link back.
- The order name "Wardens of Camo was welcomed" and "The Sworn of Sisstus came to" use a plural noun with "was" (seed 3 e712, seed 102 e642): "Wardens of Camo was welcomed in Brili Deep". The stuttering master line: "Minfa the Gravewarden the hero took up the mastery" (seed 3 e551, e823, e1177): an epithet followed by "the hero". Seen in 3 of 6 master lines of seed 3.

### F8. Masters read as filler (31 lines)

All 31 `order_master` lines are "After the death of its master, X the hero took up the mastery of the Y" (31 of 31 use the same sentence; only the name varies). Every master is a hero. No ruler or champion ever becomes master, and the founder is never named as the first master or the dead master, so "the death of its master" is a death the reader never met. Seed 3 gets 6 in one world (e314 to e1267), all of one form. Nothing says how the death happened.

### F9. Chapters follow only gods (8 lines in 3 worlds)

`order_chapter` appears only for holy orders (3 in seed 3 and 5, 2 in seed 102) and uses two wordings ("welcomed in" and "came to"/"opened a chapter house in"). Fine, and the realm names read. Count is low: 8 events in 16 worlds. No chapter is ever closed or cited at the end (chapters at E 0 in all 16 worlds, including seed 5, which opened three; they closed with no event, as designed, but the `[orders]` header says "chapters at E 0" and the reader meets no ending).

## Patterns across seeds

- Charge mix (63 foundings): border 33, hunt 16, relic 8, holy 3, pass 2, horror 1. Fit: 45 at fit 0 (a ruler), 16 hero (fit 1), 2 champion (fit 2). 3 of 16 worlds have a champion's order.
- Orders per world 2 to 8, median 3.5. Worlds with a fate event (bereft): 3 of 16. Worlds with 4 or more seat losses: 6 of 16.
- Hunt orders (16) all cite the hero's kill and name the monster: the strongest wording of the set.
- Summary shows 36 of 63 foundings (57%).

## For follow-up (FA-04a) versus blocking

Blocking: none.

Follow-up, ordered by weight: F1 (border founding clause), F2 (summary pins), F3 (fought stream), F4 (seat-loss repetition), F5 (fates), F8 (masters), F7 (names and grammar), F6 (race balance), F9.
