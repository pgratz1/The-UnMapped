# World critic review: P5-11a artifact follow-ups (generator 0.32.0, report v13)

Material: `critic/INDEX.txt`: 15 default 1024 worlds (s0 s19 s28 s34 s42 s63 s73 s75 s82 s89 s103 s127 s156 s159 s198) and the phrase world. I read the artifact lines, citations and casting-outs of all of them, and the summaries of s34, s73, s82, s28 and s127. The totals below were counted with scripts over the full reports. In the 16 worlds there are 87 corruptions (51 `artifact_corrupted`, 36 `bearer_corrupted`) and 16 `artifact_cast_out`. These are 16 of 103 chances, or 15.5%.

## Verdict

Merge. The stage answers the previous review better than I expected. Chains now end, the gift reads as a temptation, the summaries are more useful, and no epithet runs ahead of its cause. What is left is mostly thin aftermath: a casting-out has no consequence, a Butcher's battle reads like any other, and the citations live only in the cause lists. No contradiction found.

## What works

- **Casting-out is a moment.** The sentence "saw X for what it was and cast it out into the wilds of R" is short and strong. The prefixes "Mindful of a bearer turned by it" and "Mindful of a ruler turned by it" tie the act to an earlier corruption and are right in the cases I checked.
  - s34 e853: Innliell the Unbowed (a general) casts out the Sword of Aetho. Its chain: made as a gift e299, corrupts the hero Iennenn the Forsworn e466, is borne by Innliell e788, and is cast out into Bazz's Waste. The cause list `[e299, e466, e788]` is exactly that chain.
  - s73: the Realm of Ielasie casts out the Spear of Varamo (e2309) and the Silver Sword of Othaevie (e3260). Both had turned a Butcher (e1849, e2543), and each is cast out by the next "Wise" ruler after the Butcher's death.
  - s63 e1315: the hero Kraz the Steadfast of the Skeebgneet Horde casts out a spear that corrupted a ruler of the Warrens of Greebslagg 1,500 years earlier (e527). It came to him in the plunder of a war won that same year.
- **Chains vary.** The max chain is 1 to 3 in s34, s63 and s198, and 4 to 5 in the others. In s34 five of eight evil relics end in a cast-out after 0 or 1 corruptions; the previous review's s34 had Inse corrupting five rulers (the worlds are not the same at 0.32.0, so this is a contrast of kind, not of one chain).
- **Citations make sense where they appear.** s19 gives a clean chain: e1530 corrupts Kruboz the Dark, e1534 "under Kruboz the Dark declared war" cites it, and the sacks e1548 and e1561 cite it. s73: "The Realm of Ielasie under Thermie the Dark kept the spoils of Goatherd's Thicket ... from the Court of Maese, its ally, which did not forget it" (e2096, cites e1949).
- **Epithets are consistent.** I found no epithet printed before its earning event, and none on a figure's lines after the tenure that earned it, in 16 worlds. Every corrupted ruler, general or hero carries `the Dark`, `the Butcher` or `the Forsworn`. The reign tag now shows the corrupted temper: "(reign 247, steady, warlike from 5540)", "(reign 38, warlike, grasping from 5742)".
- **No dead figure acts and no relic is in two places.** I checked every `battle_led`, `sacked` and `artifact_*` event against the death year, every held chain for ascending years, and every cast-out relic: its last holding is `lost in <the region of the event>`.
- **Grouped lines work.** "the Warrens of Gnuk took the Spear of Rovino, the Black Hammer of Snab and 4 more from the Realm of Vecal" (s127, e626 to e631); "the Zeegeetch Mob took Gnuzeegg's Crown, Zeekurk and Gnux-Guk's Shield from the Bogib Mob" (e1307 to e1309). The members I checked were each held by that realm.
- **Summaries.** The `[artifacts]` block now lists evil and cast-out relics first, names a seat ("kept by c1 ... at s98 Aenglondell") and collapses repeats ("corrupted by ar7 The Helm of Laronn x3 e332 to e904, ar6 Ithaethaemi x5 ...").

## Previous findings F1 to F8

| Old | Status |
| --- | --- |
| F1 corruption has no aftermath | Partly closed. 100 cited events in 16 worlds (36 `battle_led`, 17 `sacked`, 7 casts, 4 `war_declared`, 2 `spoils_withheld`). Never cited: `spoils_shared` and `alliance_betrayed` (0). See F1 and F2 below. |
| F2 dozen-bearer repetition | Partly closed. The summary collapses to "x5" and casting ends some chains. Chains of 5 remain in s89, s127 and s156, with identical chronicle lines. See F5. |
| F3 labels contradict | Closed (tag and epithets). One new gap, F6. |
| F4 unmotivated gift | Closed. See "Gift wording" below. |
| F5 identical lines in bulk | Closed for takings and hoardings. See F8 for what remains. |
| F6 epithet ahead of deed | Closed. Zero early epithets. |
| F7 Forsworn dead end | Deferred to P6, as agreed. Still true: Iennenn, Snogdreeb, Gneeb and Sneenk all died in exile with no mark on the realm. |
| F8 weak summary | Mostly closed. See F4 below. |

## Gift wording

All 86 gifts (9 good or neutral "bestowed", 77 evil "offered") are consistent with their causes. I checked the form against the cause kind in the world files:

- "in its affliction": 32 of 32 follow a `divine_curse`. This is the best of the four. The god curses a realm and then offers it a weapon, e.g. s34 e298 and e299 and s159 e923 and e924.
- "under the mark it had set": 15 of 15 follow a `divine_mark`.
- "to bind it to the new faith": 12 of 12 follow `cult_adopted`.
- "as the price of its favour": 16 of 16 follow a `divine_bless`.
- Good and neutral gods still read "In answer to a champion raised ... bestowed X upon ...". That is correct, and the contrast with the evil form is clear.

Only the fourth reads ambiguously: "Ak'urukh the Red Banner offered Krizz's Sword to the Warrens of Krax as the price of its favour" (s89 e301). "Price" could be paid by the god or by the realm. It is acceptable, but see F7.

## Findings

**F1 (follow-up): a Butcher's battle reads like any other battle.** Spec item 1 wanted a Butcher's battles to read differently.
- The line is "The House of Therfi under Indthaeth the Butcher, with the Draind Throne, defeated the Kruk Mob in the Forsaken Wood; 126 of the defeated and 31 of the victors fell." (s159 e1190). The only mark is the epithet.
- Over all worlds, the loser/winner dead ratio is 4.29 in the 54 Butcher battles and 3.94 in the other 1,186. That is no visible "no quarter".
- Repetition is worse than for ordinary battles. s159 e1190, e1196 and e1200 are three near-identical lines in three consecutive years. s28 e1248, e1254, e1261, e1264 and e1278 are five battles against the Kob Mob.
- The corruption citation is only in the `[causes ...]` list; the prose never says why. The same holds for citing sacks (s75 e354: "The Court of Olse sacked Slubslog of the Warrens of Skat; 565 died and 1,319 fled", citing e280, a Butcher corrupted 53 years earlier).
- Suggestion: add a clause when a battle or sack cites a corruption: "... under Indthaeth the Butcher, who gave no quarter, defeated ...". Raise the loser's dead by a fixed permille for a Butcher's win (the loser's share is a data value). Let the line say "no prisoners were taken" for a Butcher's sack.

**F2 (follow-up): half the corruption kinds are never cited.** The 100 cited events are all battles, sacks, declarations and `spoils_withheld`. In 16 worlds there is no cited `spoils_shared` (C5) and no `alliance_betrayed` (C6), and 4 `war_declared`. The old target was "wars cite it" and now only 4 of about 35 corrupted declarations do. This is part of the accepted 16%, and I raise it only so the dark-deed stage knows. The corruptions with the most unexplained consequence are the grasping ones. s127 has 14 corruptions (9 rulers) and 0 citations; s198 has 8 and 0. Both are runs of identical "turned the heart of the Realm of Vecal under X the Dark to greed" lines with no effect on spoils, trade or alliances.

**F3 (follow-up): a casting-out has no consequence and no stated place.**
- 0 of 16 casts are cited by a later event except `figure_died`. The relic is "lost in rg43" for ever (Paul's rule, accepted), and nothing else records it.
- The place is a whole region ("into the wilds of Bazz's Waste", "of the Drowned Woods"). A player can find the region but not the spot. Compare monster hoards ("m10 Gix-Dreegg Stonehide") and towers ("si27 Cithnae's White Tower"), which are definite places.
- Regions repeat. s34 has Bazz's Waste twice (e853, e890) and the Drowned Woods twice (e1231, e2227). s73 has Bittershaw twice (e2309, e3260). Two relics of one god in one region do make a nice quest, but there is no line to say so.
- Suggestion: (a) name the nearest landmark or settlement in the text ("... into the wilds of Bazz's Waste, near the Withered Hurst"), or the cell for P6. (b) Let a region that holds a cast-out relic be the place a later sack, hunt or raid of a hero may cite, once only (a "relic lost" cause for `hero_rose` or `monster_*`). (c) Show the first cast-out in the realm's summary: it is currently the best story in the world and the realm line only says "cast out ar2 The Sword of Aetho e853".

**F4 (follow-up): the summary hides hoarded, lost and buried relics behind kept ones.** s34 shows eight of 38. The eight are: ar14 (borne by a Butcher), ar2, ar3, ar19 (kept, corrupted 1), ar20, ar9, ar21 (cast out) and ar30 (kept, evil, no corruption). "And 30 more" hides ar11 "in the hoard of m10 Gix-Dreegg Stonehide" and ar13 "lost in rg16 North Downs", which are better quest hooks than a kept ar30 at s39 Gnink-Beenk. s82 puts ar29 and ar30 (kept at the capital, no corruption) above any lost one. The order is by interest, but "kept at a seat" outranks "hoarded by a monster".
- Suggestion: rank within evil as hoarded or lost, then cast out, then borne, then kept. Reserve at least two of the eight lines for hoarded, lost or buried relics of any camp.

**F5 (follow-up): long chains of identical lines remain where nobody casts out.**
- s89: Krizz's Sword corrupts c2 five times (e510, e602, e738, e1155, e1478) and Skig three times (e872, e1066, e1893). The ruler lines read "turned the heart of the Warrens of Krax under Konk-Sneezz the Dark to war" / "under Kribazz the Dark to greed" / "under Gnitch the Dark to greed".
- s127: Ithaethaemi corrupts the Realm of Vecal five times, and Lisie, Laeielae and Liethis each read "turned the heart of the Realm of Vecal under X the Dark to greed" (e381, e456, e692).
- A ruler's casting-out chance looks fixed. s127's elven realm failed ten times, which is plausible at about 16% (0.17 for ten fails), but nothing says that the line is a doom rather than bad luck.
- The reigns are short (s89 Konk-Sneezz 3 years, Gnitch 2 years). That is a good effect, but unstated.
- Suggestion: after a second corruption of one realm by the same relic, raise the sight chance by a data step (the P5-11a spec has the dial, and I suggest 150 per mille per earlier corruption by that artifact in that realm). Give the third and later `artifact_corrupted` of one relic in one realm a different sentence ("again, as it had turned X before it") using the earlier event as a cause.

**F6 (minor): the cast-out ruler who later falls loses the epithet.** s34 e2227 reads "Aendthend of the Court of Itheceithe saw Laecill ... and cast it out"; there is no "the Wise" there. Her record shows "Aendthend the Dark ... corrupted by ar14 The Black Axe of Guzz, cast out ar21 Laecill". That is a fine arc (she cast out one relic and fell to another 115 years later, e2312), but the first half has no epithet. The rule that corruption epithets lead the name replaces the earned epithet only after e2312, so between e2227 and e2312 she is bare. Suggestion: print the earned epithet at the cast-out event and until a corruption event replaces it. Say "the Wise, later the Dark" in the full report's figure line.

**F7 (minor): wording.**
- "for what it was" never says what it was. When no earlier corruption is cited (s34 e1231, e2227; s73 e403, e1499; s82 e2677), the line has no cause for the casting: "Ceriegli the Wise ... saw Inse ... for what it was". Suggestion: "saw the evil in X" or "saw whose gift X was and cast it out".
- "as the price of its favour" (16 gifts) is ambiguous (see above). Suggestion: "as the price of its favour" to "as the price of its blessing" or "for the favour it had shown".
- A figure_died cites the cast-out as its cause in 7 of 11 deaths of "Wise", "Unbowed" or "Steadfast" figures (s34 e1233 "Ceriegli the Wise ... died at the age of 462 [causes e1231]"). This reads as though the casting killed the figure. In s63 Kraz dies two years after (e1320 vs e1315) and Elasi two years after (s73 e3262). Suggestion: cite the figure's tenure start, as for rulers who did not cast out.
- "turned the heart of Kirkgnitch the Butcher" (s89 e738): the epithet is printed on the very event that earns it. It reads as if the title came first. Suggestion: print the epithet from the event after the corruption. The same holds for "turned the heart ... under Konk-Sneezz the Dark", which at e510 is already "the Dark" before the corruption has happened in the text.

**F8 (minor): the relics of one god cluster on one realm.** s34 has 8 evil relics, all from Slakkugg and all but one given to c1 or c2 (the elves). s127 has Koggsnot's three relics on the Realm of Vecal; each relic corrupts it several times (x3, x5, x2). This is not wrong (a god has a favourite), but together with F5 it makes one elven realm a repeat story. Casting-out rates by race are 10 elven and 6 goblin out of 51 and 52 corruptions of those races, and none among dwarves, humans or orcs, who are corrupted 6 times in all.

## Patterns across seeds

- 7 of 16 worlds have a max chain of 4 or more on one relic; 3 of 16 reach 5.
- Cast-outs: 16 in the 15 numbered worlds (the phrase world has one more), 8 worlds with at least one (s34 5, s73 4, s63 2, s156 1, s159 1, s28 1, s82 1, s42 1). Rulers 8, generals 5 and heroes 3.
- All 16 relics cast out are the work of evil gods. This is right, since only evil relics corrupt.
- Citations: 100 events in 16 worlds. 9 worlds have no more than 3, and s127, s198 and s89 have none or 2 despite 10 or more corruptions each.
- Corruption by race: goblins 46, elves 34, dwarves 4, humans 1, orcs 1.
- All 75 evil gifts I classified match their cause kind (curse, mark, adoption, blessing).

## Suggestions as rules

1. A Butcher's win adds a data permille to the loser's dead and its line carries the clause "who gave no quarter" (F1). A sack that cites a Butcher says "no prisoners were taken".
2. Name the nearest landmark for a cast-out place, and give it one later hook, or give it the cell for P6 (F3).
3. Summary: rank hoarded, lost and buried relics above kept ones, and reserve two lines for them (F4).
4. Raise the sight chance by a data step per earlier corruption of one relic in one realm (F5) and use a different sentence on the third.
5. Print the earned epithet at the cast-out until a corruption replaces it (F6).
6. Reword "for what it was" and "as the price of its favour" (F7). Cite the tenure, not the cast-out, as the cause of the casting figure's death.

## For Paul (at most five)

1. Should a cast-out relic ever be found again? Today it never is. A quest to find one in its region is the best use of F3, but it changes Q-P5-11-6.
2. Should repeated corruption of one realm by one relic make a doom (a realm that cannot shake it) or an escape (rising chance of a casting-out)? s89 and s127 are five-in-a-row.
3. Should a Butcher's war be harsher in the numbers as well as the words (F1)? A change in the dead changes the history of every world with a Butcher (a third of them).
4. Are goblin and elf casting-out rates acceptable (elves cast out twice as often as goblins), or should the "wise" epithets be evenly spread over races?
5. Is a god's "price of its favour" gift to be read as the god's price or the realm's? It is data, and can be reworded.
