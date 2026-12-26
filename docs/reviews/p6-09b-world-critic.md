# P6-09b the great matter: world critic

Date: 2026-12-26. Branch `p6/09b-great-matter` at `5a5fb48c`. Worlds: seeds 0 to 199, size 1024, final tuning (`~/.cache/the-unmapped/out/p6-09b/calib/final/`).

**Read:** the full dossier of 20 worlds (0, 2, 3, 4, 6, 7, 9, 13, 14, 19, 21, 25, 34, 42, 63, 123, 124, 125, 160, 182); the history summary of 12 of them (0, 2, 7, 13, 14, 21, 34, 63, 123, 124, 125, 160), of which I studied 8 closely; the title, kind, state and score of all 200; and counts over all 200 dossiers made by a script. Outputs are in `~/.cache/the-unmapped/out/p6-09b/critic/` (`matter/<seed>.txt`, `hist/<seed>.txt`).

**Not read:** the full dossiers of the other 180 worlds. Statements about them rest on the counts and the header lines only, and say so.

## 1. Verdict

**ACCEPT WITH FINDINGS.** The stage does what its spec asks: every world names a matter with places, actors, keys and hooks, and in the richer kinds (fallen realm, dark relic, dominion, last refuge, hoard) the dossier reads as the world's own story. But about a third of worlds get a matter with one side only, the choice passes over a larger and fresher story in most of the doubtful worlds I checked, and the dossier does not yet store what Paul's direction of 2026-12-26 needs: what each party wants.

## 2. What works

- **The rich kinds read well.** Seed 42 "The Unavenged of Glalivedell": three hordes break an elven realm in three wars, an order goes into exile, keys sit with two of the hordes' neighbours. Seed 7 "The Twilight of Humans": three cities sacked in 5988 to 5994 with 6,649 dead, one city left. Seed 4 "The Bane of Lichenshaw": a god's spear turns three rulers over 2,300 years until one casts it out. Seed 19: a sceptre forged "in answer to a throne disputed" lies in a hydra's hoard.
- **Causes survive into the dossier.** Seed 14's troll is loosed by a god "angered by the felling of the wild"; seed 3 records an ally that "would not take up arms", hoping to profit.
- **Keys take the player across the map.** In the 20 worlds the key places sit in several regions and several kinds of place (a town, a grave, a lair, a tower).
- **Lesser matters usually touch the great one.** Of the 171 worlds with a lesser matter, 128 share an actor, place or artifact with matter 1.
- **Titles of most kinds read.** "The Unavenged of ...", "The Bane of ...", "The Yoke of ...", "The Hoard of ...", "The Bound Crowns of ..." are good and varied.

## 3. Findings

Severity is one of: **before merge**, **phase close** (the P6-10 list), **later** (the quest stage), or **for Paul**.

### F1. The dossier does not store what a party wants, and a third of worlds have only one side (for Paul; then phase close)

This is the answer to question 6; section 6 has the detail per world.

- Roles give standing, not intent. `witness` is the largest role (711 rows in 200 worlds) and it is a catch-all. In seed 3 it covers an ally that fought, an ally that refused "hoping to profit", and a vassal that marched for the other side. In seed 13 the two witnesses are realms at war with each other. A quest writer cannot tell these apart from the role.
- Three kinds are one-sided as stored: `scourge` (50 worlds), `horror_awake` (12), `horror_sealed` (4). That is 66 of 200. Every actor wants the same ending. Seeds 13, 63, 124, 125.
- Almost every actor is a realm, an order or a monster. Named living people appear only as bearers of a dark relic (seed 182, f188). A quest giver who must be won over has to be a person.
- Parties with a clear stake appear in the events or hooks but are not actors: the present holder of the heart (seed 2, the Warrens of Gnat hold Gritch Pit); the realm sheltering an exiled order (seed 42, the House of Finen, which also has three "relic lost" hooks; seed 2, the Bik Horde); orders a darkened ruler suppressed (seed 4); allies in the field (seed 6, the Circle of Flian and the Thorn Wardens of Vose).

### F2. The choice passes over a larger or fresher story (phase close)

I read the history summary closely for eight worlds chosen because their matter looked thin. In seven a reader would have named something else. This is a sample of the doubtful worlds, not a rate for all 200.

- **Seed 124.** Matter: a dragon that burned one town in 4958 and has slept since 4971. Passed over: the Court of Losoglie sacked four settlements of the Warband of Uralduru in 5845 to 5865 (e582, e596, e606, e613; 2,807 dead), leaving the orcs one settlement and a hidden refuge (e614). The lesser matter is a hidden cult of the orcs' own maker, founded in that court's seat in 5990 and put down in 5996. These are one story and the dossier does not join them.
- **Seed 13.** Matter: wyverns, 159 dead, asleep since 4937. Passed over: the Keeg Mob, which broke an alliance of 2,131 years (e674), has fought four wars each with three neighbours, lost a secession in 5945 and has an open war (e1195); and Clan Shughugark, down to one settlement after the sack of Uguu in 5995 (e1203, 1,537 dead).
- **Seed 34.** Matter: a league that lived 203 years and fell in 5228. Passed over: the Kingdom of Sordis, split by secession (e983) and its city Alordham sacked in 5997 with 5,105 dead (e1399); and four wars between the Warrens of Gux and the Court of Itheceithe.
- **Seed 123.** Matter: a war two years old. Passed over: the fall of the Warrens of Nagg in 5923 (e997) after four captures.
- **Seed 14.** Matter: a troll, 151 dead. Passed over: eight wars between the Grotch Mob and the House of Notholl (e1142 is the eighth).
- **Seed 21.** Matter: a cult put down in 4249. Passed over: the Kizz Horde splitting in 5834, when 12 settlements broke away (e1097), and the war between the halves (e1168).
- **Seed 125.** Matter: a wyrm sealed the year it woke. Passed over: five wars between the Court of Lieron and the Skrozz Horde (e829 is the fifth), and the sack of Winsirdstead with 2,609 dead (e439).

Likely causes, from the dossiers and the calibration report:

- No kind covers a realm being ground down now unless it is the last of its race or already fallen.
- No kind covers an old rivalry of many wars unless a war is open in the last year.
- The score has no term for deaths or for how recent the matter is (calibration 5.4 says the same of deaths).
- In 37 of 200 worlds the newest event of the great matter is older than year 5500.

### F3. "A war without end" and "The Long War" describe wars 2 to 32 years old (before merge for the wording)

All seven `long_war` great matters begin between 5968 and 5998: seeds 3 (5984), 73 (5983), 74 (5983), 110 (5985), 123 (5998), 176 (5968), 192 (5977). Seed 123's kind line reads "A war without end" over four events, all of 5998.

History knows the real long war. Seed 123's declaration says "the second war between them", and the first was in 5638 (e650). The dossier holds none of the earlier wars.

### F4. Unnamed places and things at the centre of a story (before merge where it is print only; else phase close)

- **Heart printed without its name: 29 worlds.** Seed 42's heart prints as "ruin (si345)" although the title names Glalivedell. Scar lines print "of <settlement>"; the heart line does not. Seed 4's heart is a true "den (si310)".
- **Key places "den", "ruin" or "grave": 145 of 582, in 111 worlds.** In 12 worlds every key place is unnamed (3, 14, 34, 46, 53, 60, 63, 75, 102, 127, 139, 146). A grave has an owner in history (seed 34: "the grave of Stuld") that the place line drops.
- **Great dungeons named "den" or "ruin": 103 worlds.** In seed 7 all three are unnamed. A great dungeon with no name is a poor destination.
- **Keys printed as "item (pzN)": 116 worlds.** Keys printed as "annals (chN)": 34 worlds.

How much it hurts: a title or a rumour cannot point at "den". For a heart it breaks the story; for one key place in four it is tolerable.

### F5. Keys do not say why they are keys (phase close)

A key line gives the thing, the place and the holder, with no reason. Some bind themselves on reading:

- Seed 34: Bardalead's Sword, forged for the fallen league and laid in its general's grave.
- Seed 160: the vassal's annals.
- Seed 2: the conqueror's spoils.

Others look bolted on:

- Seed 0: a hammer and a relic in a goblin hole as keys to a barrow host.
- Seed 13: a key held by the House of Ithagliefie, which is not an actor, 490 cells away.
- Seed 21: the keys are the warden's own crown and sceptre.
- Seed 123: a helm in an unnamed grave.

"Great" keys are the prize of a nearby great dungeon, bound by distance only. In 28 worlds no key is held by an actor of the matter.

### F6. Great dungeons are mostly near or free (phase close)

In 16 worlds all three great dungeons are "free" (14, 34, 40, 57, 69, 73, 81, 87, 117, 122, 136, 146, 150, 156, 159, 160). The tie "heart" (seeds 0, 4, 19, 21) is the one that feels bound. "Near" (seeds 6, 9, 125) is a neighbour, not a part of the story.

### F7. Repeated `last_refuge` titles (phase close)

Thirty worlds share seven titles:

| Title | Worlds |
| --- | --- |
| The Twilight of Elves | 8 |
| The Last Hearth of Elves | 7 |
| The Twilight of Humans | 4 |
| The Last Hearth of Humans | 4 |
| The Last Hearth of Faeries | 3 |
| The Twilight of Orcs | 2 |
| The Last Hearth of Orcs | 2 |

The "Last Days of <place>" form, which 14 worlds get, is unique every time and reads better. "The Twilight of Humans" also wants an article.

### F8. Awkward titles (later)

- Stacked genitives: "The Terror of the Howes of Skrig-Snaz's Shadow" (0), "The Terror of the Barrows of the Rout of Sneegg" (3, lesser), "The Terror of the Howes of the Leas of the Harvest" (45).
- A numeral: "The Terror of the Howes of the Windswept Leas II" (20).
- "... in the Dark" after an order's name: "The Starward Circle of Ag'shaakh in the Dark" (167).
- "The Terror of ..." heads 28 great matters and most lesser scourges.

### F9. Lesser matters from a two-event template (phase close)

Of 311 lesser matters, 63 have two events or fewer. These are the sealed horror ("woke ... shut away", the same year) and the hidden faith ("founded ... put down"). Examples: seed 4 lesser 2, seed 0 lesser 3, seed 124 lesser 2. They are records, not stories.

- 29 worlds have no lesser matter.
- In 43 of the 171 that have one, none crosses the great matter.
- Eight worlds have one party and no lesser matter: 14, 36, 46, 53, 91, 102, 122, 133.

### F10. The poorest world is poor by gathering, not by history (phase close)

Seed 160's dossier has three events. Its history has the rebellion of 5932 (e693) and then a war in which the vassal lost Ghalgraam Fort (e718), Shold Camp (e725) and Uruum Fort (e739, sacked), ending at one settlement of 1,217 people. None of that is in the dossier, and there are no scars. The world also has the Ashes League splitting in 5898 (e654).

### F11. Text faults

- **Seed 18, year 5579:** "where it had tolerated them for 0 years".
- **Appositive repeats the name:** "Kudrak's Sceptre, a sceptre" (19), "Bardalead's Sword, a sword" (34), "the Black Spear of Druzz, a spear" (182, in every event).
- **"woke again" runs with nothing between:** seed 6 lesser 2 (2176, 3246, 3250, 4446, 5593), seed 42 lesser 3. Thirteen dossiers have four or more.
- **Ruler and realm share a name:** "The Kingdom of Tead under Tead" (seed 3).
- **Hooks with no actor of the matter:** seed 123 (Clan Zoz), seed 34 (the Hold of Khirin), seed 125 (the Skrozz Horde).
- **A stale state:** seed 4 is "contained" because the spear was cast out, but its own hook shows the same court under another dark relic (the Silver Hammer of Lecan).
- The history reports of these stored worlds print `generator_version = 0.62.0`; CLAUDE.md says 0.61.0 on `main`. I take this to be the branch's bump.

## 4. Patterns across seeds

- **Kinds that carry several sides:** `dominion`, `long_war`, `fallen_realm`, `dark_relic`, `hidden_faith`, `last_refuge`, `hoard_regalia` (134 worlds). **Kinds that do not, as stored:** `scourge`, `horror_awake`, `horror_sealed` (66 worlds).
- **The calibration's 20 one-party worlds** are mostly truly one-sided. Seed 182 is the exception and is rich: a bearer court, its ruler, two gods, the expelled elves, a hidden cult that lost a key, an exiled order, a neighbour holding a key. The count misses parties that sit in hooks and lesser matters.
- **States:** unredressed 126, at large 54, contained 20. "Contained" matters are the quietest to play (seeds 21, 125).
- **Events of matter 1:** four or fewer in 22 worlds, including all four `horror_sealed` worlds (125, 142, 165, 194).
- **Hooks of matter 1:** one or none in 16 worlds; none in seed 146.

## 5. Dull worlds as a main story

Read in full:

- **160** dominion: two parties, three events, a rebellion already lost (but see F10).
- **124** scourge: one raid, asleep for a thousand years.
- **13** scourge: 159 dead, asleep since 4937.
- **125** horror sealed: sealed the year it woke, nothing left to want.
- **123** long war: four events of one year.
- **14** scourge: 151 dead, already driven back. The god's grievance is its one good thread.
- **63** horror awake: three events, one realm.
- **34** fallen realm: a short-lived league 770 years gone, with no heir.

By header and counts only, likely the same: 142, 165, 194 (`horror_sealed`); 36, 46, 53, 91, 102, 122, 133 (one-party scourges with no lesser matter); 28, 136, 157, 159 (scourges under score 500).

**The ladder worlds.** Seed 34 is acceptable in shape but stale. Seed 123 is not a "long war".

**The quiet scourges.** Seed 124 is the dullest matter I read. Its world is not dull (F2).

## 6. Question 6: parties, endings and non-fetch steps

| Seed | Kind | Title | Parties with a stake | Judgement | Multi-sided |
| --- | --- | --- | --- | --- | --- |
| 0 | scourge | The Terror of the Howes of Skrig-Snaz's Shadow | House of Nife (lost Nisath); Baskeeb Mob (holds two keys, one a dark relic) | The host has no advocate; the interest is the corrupt court holding the keys | weak |
| 2 | fallen_realm | The Ashes of Gritch Pit | Snoskrag Mob (conqueror, two keys); exiled Broken Lance; Court of Ienriend (joined the kill); Warrens of Gnat (hold the heart, not an actor) | Restoration against two holders | yes |
| 3 | long_war | The War for the Bare Sward | Sneegg Horde; Kingdom of Tead; House of Vefal (ally); Asherdtos League (refused); House of Roelaele (vassal of the Horde) | Best stances of the 20, all filed as `witness` | yes |
| 4 | dark_relic | The Bane of Lichenshaw | Court of Meithiell; the god Krixbuk; Realm of Sices (grievance); Grusnox Horde; two suppressed orders (not actors) | Destroy, hide or reclaim the spear | yes |
| 6 | last_refuge | The Last Days of Nelenn | Realm of Mocaen; Skitskrot (enemy, at war); Zib-Dreegg (expelled the elves, holds a relic key); Flian (ally, not an actor) | A full board | yes |
| 7 | last_refuge | The Twilight of Humans | Mirwon League; Graagh Horde; Skiz-Sleet Horde (key holder, once turned by a relic) | The right story; a generic title | yes |
| 9 | horror_awake | The Loss of Gronnour's Furnace | Hold of Brurd; Realm of Ilcienn; Hold of Thraidba | One ending; they differ only over the hammer and the hold | weak |
| 13 | scourge | The Terror of the Eyrie of Bitgratch | Two goblin realms, enemies of each other (not stored) | A sleeping brood; a bigger story passed over | no |
| 14 | scourge | Krunk Stonehide, Scourge of the Derd League | Derd League; the god Dirhil | Two-sided only if the god's grievance is a stored want | no, as stored |
| 19 | hoard_regalia | The Hoard of Mork's Wallow | Zeegeetch Mob (disputed throne); Draz Horde (key); Warrens of Gitch (hunter); Realm of Eliennmie (grievance) | Whoever returns the sceptre picks the line | yes |
| 21 | hidden_faith | The Hidden Fire of Sinrie | The cult; Warrens of Sneezz; the god Sinrie | Two sides, no third; 750 years quiet | yes, thin |
| 25 | dominion | The Yoke of the Mard League | Mard League; two vassals with grievances; Brun League (its enemy, holds a key) | The clearest shape for competing choices | yes |
| 34 | fallen_realm | The Ashes of Reald | Warrens of Gux; Kingdom of Sordis (old ally); no heir | Nobody is left to want it restored | weak |
| 42 | fallen_realm | The Unavenged of Glalivedell | Three hordes; exiled Kept Flame Wardens; House of Finen (not an actor); Tourdbaim Throne; Circle of Seeskflie | The richest of the 20 | yes |
| 63 | horror_awake | The Loss of Midinmai's Delving | Warrens of Greebslagg; Realm of Iethnel (a claim nearby, only in a hook) | One ending | no |
| 123 | long_war | The War for Sprayholt | Kingdom of Edum; House of Onnglel; Druli and Kikbur Thrones | Sides exist; no past in the dossier | yes, thin |
| 124 | scourge | The Terror of Ithesori's Deep | Sliskuk Mob | One party, one raid | no |
| 125 | horror_sealed | The Sleeper of Drulithain's Delving | Khalidrai Throne; House of Olon | Nothing to resolve unless someone wants the deep ways reopened | no |
| 160 | dominion | The Bound Crowns of Sildstordton | Duchy of Sedbreard; Warband of Urakh | Two sides, very unequal; under-gathered | yes, thin |
| 182 | dark_relic | The Curse on the Warrens of Kokrob | Kokrob and its ruler; two gods; expelled elves and the Realm of Nolca; a hidden cult; the Nokkotch Mob (key) | Counted "one-party"; it is not | yes |

Of the 20: multi-sided in 11, thinly in 3, weakly in 3, not in 3 plus seed 14 as stored.

**Non-fetch steps the stored material supports today:**

- **Persuasion:** a vassal with a grievance (25, 160, 19, 4); an ally that refused (3); a key held by a realm that is not a friend (0, 7, 9, 19, 42).
- **Investigation:** hidden cults and sanctums (21, 182, 34, 19); chronicles sought and annals as keys (42, 2, 25, 125).
- **Choosing an heir:** the disputed throne of seed 19; who takes a ruined hold or town back (9, 63, 2).
- **Making an ally of a witness:** an exiled order (2, 42, 6 lesser); a hunter's realm (19, 21 lesser).
- **Betrayal:** only where history already shows it, as in seed 13's broken alliance, which is not in the dossier.

**Is it derivable?** In part.

- A fixed table from (kind, role) to a default want gives the two obvious sides with no storage: a vassal wants freedom, an overlord wants the yoke kept.
- It cannot give a third position, tell two actors of the same role apart, or say anything for a `witness`.
- The facts that would tell them apart are in history: alliances, refused calls, hatred between peoples, standing claims, who holds the heart now. The quest writer gets the dossier, not history.

So a stored stance and want per actor is needed. It can be computed in derivation from what history already holds.

## 7. Recommendations

- **R1 (F1, for Paul; schema change).** Store per actor a `stance` (ally of, enemy of, vassal of, refused, sheltering, holding, hunting, victim) with the actor it points at, and a `want` from a short list (destroy, keep sealed, reopen, recover, restore, keep, throw off, possess, expose, keep hidden). Split `witness` this way. Store two to four endings per matter with the actors that favour each.
- **R2 (F1).** Promote to actors: the present holder of the heart, the realm sheltering an exiled order, every key holder, orders named in the matter's events, and the living ruler or order master of each main party as a figure.
- **R3 (F1, for Paul).** Require two parties with opposed wants for rank 1, or give the one-sided kinds a second side by rule:
  - the god that loosed a monster, with its faithful (seed 14);
  - a realm the monster shields from a rival;
  - rival claimants to the scar's land (seed 63);
  - for a sealed horror, the hold that wants its mines back against the allies who held the gate (seed 125).
- **R4 (F2).** Add score terms for deaths and for recency of the last event. Consider two kinds: a realm besieged (most of its settlements lost within about 150 years, still alive: seeds 124, 13, 34, 160) and an old enmity (four or more wars between two living realms: seeds 14, 125, 13).
- **R5 (F2, F10).** Gather more around the subject: the wars that follow a rebellion (160), the earlier wars of the same pair (123), and other matters sharing a god or a realm with the subject (124).
- **R6 (F3).** Call the kind "a war without end" only above a stated age or count of wars. Otherwise print "a war begun" and title it "The War for ...". At ladder step 2, prefer any candidate with events in more than one year.
- **R7 (F4).** Print the heart as "the ruin of <settlement>" and a grave as "the grave of <figure>". Name every great dungeon. Print a prize by its name or kind and a chronicle by its title.
- **R8 (F5).** Store and print a reason per key (forged for, taken from, buried with, named in, held by an actor, prize of a tied dungeon). Prefer keys with a reason other than distance.
- **R9 (F7).** Title every `last_refuge` by its place or realm: "The Last Days of Beck", "The Twilight of the Mirwon League".
- **R10 (F9).** Give the sealed horror and the hidden faith a third stored event, as L-B14 proposes for blights. Do not count a two-event lesser matter toward GM10.
- **R11 (F11).** Fix "0 years" (omit the clause under one year), drop the appositive when the name contains the noun, and merge runs of "woke again".

**Proposals entry for the lead to add** (I did not edit `docs/design/proposals.md`): "The great matter must offer competing endings: store stance and want per actor and the endings each favours (P6-09b critic, R1 to R3); decide whether a one-sided matter may be rank 1."
