# World critic review: P5-11 artifacts (generator 0.31.0)

Material: 12 default 1024 worlds (s0 s1 s2 s14 s17 s34 s65 s77 s89 s103 s125 s183).

## Verdict

Merge with follow-ups. Artifacts have stories. Corruption is mostly flavour: it rarely changes later events, and the dozen-bearer world reads as repetition. No contradiction found.

## What works

- Provenance. s17 Raeno: bestowed 2258 e125, hoarded by the Host of Spindleholt e127, recovered e129, corrupts the realm e199 and e326, hoarded by Gutgneezz the Grey e434. It still lies in that hoard, which is a quest.
- s183: the Eyeless of Khammdi woke (e1160), took Mailimurin Hold, hoarded five arms (e1164 to e1168), was slain e1267 and the arms were recovered (e1268 to e1272).
- Resting places vary: tower (s0 "at si23 Siatowhie's Moonspire"), grave, hoard, bearer, realm.
- s34: a corrupted general (e1361) is cited by three sacks (e1399, e1409, e1415).
- Checked, no defect: an artifact in two places (the `held:` chains are ordered), held by the dead (s34 ar2 buried e1135 after the death e1134), a good god's relic corrupting. All 37 corruption lines name evil or war gods. s0 and s1 have no corruption.

## Findings

**F1 (follow-up): corruption has almost no aftermath.** Events citing a corruption event, other than the ruler's death: s183 1 of 14, s34 4 of 19, s65 2 of 10, s89 0 of 10. The spec says "wars cite it". Suggestion: a war, sack or spoils decision swayed by a corrupted temper cites the corruption event.

**F2 (follow-up): the dozen-bearer world is repetition.** One relic corrupts every ruler in turn.
- s34 ar3 at e578, e890 and e1366; Inse (ar9) five times (e1237, e1458, e1878, e2122, e2265) in near-identical sentences.
- s183 Silver Helm at e328, e454, e1071 and e1668.
- The only arc is the Sword of Aetho: Forsworn hero e466, Butcher e853, buried with him e1135.
- Suggestions: after two corruptions of one realm the next ruler may cast the relic out, which ends the arc. Print repeats as "Inse x5".

**F3 (follow-up): labels contradict.** s183 "Oner the Dark ... reign 23, peaceable; corrupted to warlike"; s34 Ithmonn "steady; corrupted to warlike"; Maeleth corrupted to both warlike and grasping. Not every corrupted ruler has `the Dark` (s183 Elosefe, s34 Ithmonn). Suggestion: show the corrupted temper in the reign tag and apply the epithet consistently.

**F4 (follow-up): the god's gift is unmotivated.** s34 e298: Slakkugg "sent a pestilence upon the Court of Cooglie"; e299, same year: "In answer to a curse laid, Slakkugg ... bestowed the Sword of Aetho ... upon the Court of Cooglie". It reads as though the cursed realm answered. The temptation is never stated. 137 of 288 makings are "the coming of war". Suggestion: for evil gifts use bargain wording ("offered, in its affliction").

**F5 (follow-up): identical lines in bulk.** s183 e1615 to e1620 (six takings in one sack); e1164 to e1168 (five hoardings); s34 e2329 to e2332. Across the 12 worlds there are 89 takings, and the most in one year is 6. Suggestion: group same-step takings and hoardings in one line: "took the Sword of Mulibramm, the Hauberk of Drudin and 4 more".

**F6 (follow-up): the epithet runs ahead of the deed.** s125 e996 "Kuk-Grugg the Forsworn ... took up the hunt", but he is corrupted only at e1008, and he slew the monster at e1007 first. Suggestion: no epithet before the corruption event.

**F7 (follow-up): the Forsworn is a dead end.**
- s77 Krunkbag e644 and s125 Kuk-Grugg e1008 "forsook the realm for the wilds", died in exile aged 43 and 46, and the relic returns to the realm.
- The betrayal leaves no mark on the realm.
- Suggestion: the relic goes into the wilds (a hoard at a place) or the Forsworn turns on the realm, which gives a quest.

**F8 (follow-up): the summary is the weak part.**
- The `[artifacts]` block shows 8 of 36 (s34) in no stated order, and the Butcher and Forsworn chains appear only in the full report.
- "Kept by c1 The Court of Cooglie" is not a place a player can go. 28 of 36 in s34 are of this kind.
- The realm line repeats names: "corrupted by ar9 Inse e1237, ar9 Inse e1458, ar9 Inse e1878 ...".
- Suggestions: list evil, hoarded, buried, lost and enshrined first; name the seat for "kept"; collapse repeats.

## Patterns

- Evil relics come from goblin-camp gods, and elves are corrupted as recipients (s34 has 8 evil relics, all Slakkugg's).
- Of 288 makings, 31 were buried, 16 recovered, 13 hoarded and 6 lost.

## Suggestions as rules

1. Corruption citations in war, sack and spoils decisions.
2. A cap or casting-out after two corruptions of one realm by one relic.
3. Grouped lines for same-step takings and hoardings.
4. Epithets only after the corruption.
5. Summary ordering by interest, with places and collapsed repeats.
