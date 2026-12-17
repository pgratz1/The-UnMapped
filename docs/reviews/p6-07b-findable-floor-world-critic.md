# P6-07b world critic (generator 0.52.0)

Sample: default worlds at 1024, seeds 25, 28, 115, 12, and 0, 36, 52, 80, 121, 123, 124, 126, 142, 144, 165, 193 (the thinnest by the prototype's F). I rebuilt 0.51.0-style floors (`floor_findables` 0, same data otherwise) to tell added items from old ones: 52 items were added in 14 worlds; seeds 12 and 193 needed none. Ids are `<seed>#p<prize id>` or `<seed>#h<hook id>`.

## Verdict

The floor works: every sampled world now has four findables, each in a dungeon with a hook, and no world is the one-hook desert seed 25 was. But the added items are mostly plain arms and armour in wolf-guarded former lairs, so the poorest worlds are no longer empty, only samey. Nothing is blocking; the follow-ups below are cheap.

## Findings

**F1. The items mostly belong; a few stories are weak (follow-up).** Of 52 added items: arms 16, armour 13, regalia 8, relic 8, staff 7; quality 1 in 31, 2 in 19, 3 in 2. Sources: monster raids 18, a smith's making 13, sacked towns 11, overruns 8, mine 1, monster appeared 1. The good ones read as stories: regalia of the Kob Mob lies in the barrows beside the sacked Kreegrunk Hole (28#p5); a staff of Glinnse the Learned, whose House of Nife was raided by the Ginonk Brood in year 2176, lies in the Eyrie of Ginonk (0#p3); the relic of the Duchy of Asheal lies where the Dead of the Red Downs came out against Cardstont (142#p5). Weak ones:
- A smith's blade cites the making of a different, named relic (25#p7: "Lae forged the Moon-Hammer of Whitwie", but the Moon-Hammer is kept by the Viawhask Court). A player will look for the Hammer. 13 of 52 do this.
- 142#p3 and #p4 (Barrows and Howes of Cealbury) both cite e545, the same hammer, so two dungeons of one town tell one story (the only repeat in 14 worlds).
- 9 of 52 items cite an event older than the dungeon (28#p5: sack of 5578, barrow founded 5646; 0#p5: a staff made in 2218 in barrows founded 3349). Nothing says how the item travelled.
- 11 of 52 items have events before year 3000, 41 in the last 3,000 years; the smith items cluster at the very end (25#p7 at 5962, 124#p8 at 5851).

**F2. The guards are monotonous and sometimes wrong for the place (follow-up, the highest value).** 49 of 52 items gained a beast guard: wolf 23 (26 of 54 guards across all 16 worlds), bear 13, giant spider 13. Only these three beasts pass `den_menace_min` (the data has five). Mismatches: bears and wolves in eyries (121#p1 Eyrie of Kixzug, bear; 124#p2 Eyrie of Gneegg-Skat, wolf; 142#p1 Eyrie of Keegg, bear); wolves in barrows where an undead host was just slain (123#p7 Oakscar Forest; 28#p8 Rout of Kuk II, a spider); a wolf on regalia of a sacked city (115#p13). The sentence a player reads is "a wolf pack lairs where the dead host rose". The `floor_guard` of 2 (neighbouring regions) never changes the three. No undead guard was added, so Paul's rule holds. One exception: 142#p5 is a relic in an empty barrow whose Dead host was slain only in 5992, with no guard (`floor_unguarded`).

**F3. Is the poorest world still boring? Less, not cured (follow-up).**
- Seed 25 (9 dungeons, 10 hooks): four items in four dead trolls' lairs, regions 7, 32, 4 and 38: Den of Snogg-Nux (arms q3, bear, from a raid of 76 dead), Skrokgrazz's Hollow (arms, bear), Nog's Hollow (armour, wolf), Den of Skrokgrazz (smith's arms, spider). Four hooks `prize_talk`, one sealed horror (Drurkhu), two roads, one book, one claim, one grievance. A player walks to four ex-lairs, kills a bear, a bear, a wolf and a spider, and gets four weapons or armour pieces, none with a name or a past. It is playable and no longer empty, but there is no relic, no reason for the player to care, and the only real story is the horror.
- Seed 28: 4 findables, 2 added: regalia and a relic, two good finds (28#p5, 28#p8), the best of the thin worlds. 14 hooks, only one story hook.
- Worst of the others: seed 126, 17 hooks and none a story hook (6 `prize_talk`, 4 claims, 3 roads, 3 books, 1 grievance); 52, 121 and 142 have one distinct find (relic, regalia, staff or artifact) each. Across 14 worlds the median is 2 distinct finds.

**F4. Prize talk now crowds the hook list and is stale (follow-up).** `prize_talk` is 87 of 261 hooks (33%, was 25%); 4 to 6 per world. 46 of 87 (53%) cite an event over 1,500 years old (median age 1,747; 25#h8 is year 2497). That is F7 of my earlier review for talk, which 6.5 did not take (it fixed books only).

**F5. Earlier findings: status.**
- F1 (cast-out relic asked back by its realm): fixed in this sample; the one `relic_lost` hook (115) is not a cast-out case. Not enough hooks to prove the cult giver works.
- F4 (`lair_near_town`): 17 hooks; 8 cite an overrun, 7 only `monster_appeared`, 1 undead rose, 1 divine monster; none cites a raid. So 7 of 17 (41%) are still the quiet-lair form, and the cap of 2 is exceeded in seeds 80 and 121 (3 each; I did not trace why, probably floor-row handling).
- F5 (roads): at most 3 `road_given_up` per world, 25's three became two (h4 and h5, different events). Better; no check of the bridge rule.
- F6 (one cult eats a world): seed 12 has 3 `hidden_cult_town` and none of the earlier seven `cult_exiles`; improved.
- F7 (books): oldest first now; talk still stale (F4 above).

**F6. A cap on quiet lair hooks is worth having (follow-up).** The census counts a raid-first rule as no change because the cap is never reached, but a limit on lair hooks without a raid or a death does remove 7 of 17 here. Hooks in these worlds still number 10 to 26 and every added item stays hooked through `prize_talk`, so the cost is nil. Do it: require `overrun`, a raid or a loss for `lair_near_town`.

## Patterns across seeds

- Items lie in 4 different regions in 12 of 14 worlds (3 in seeds 28 and 115).
- 73% of added items sit in a pure lair (38 of 52), 13 in ruins, 1 in a mine.
- 29 of 52 items are arms or armour; 31 of 52 are quality 1.
- Guards: wolf 44%, three beast kinds in total.

## Suggestions

1. Guard by place and size: no ground beast in an eyrie (no guard, or a bird beast added to the data); weight guards by the item's quality so a wolf guards no relic or regalia; add two or three beasts of menace 15 to 40 to `game/data/beasts/`, since only three pass the menace floor. Best value.
2. Smith items: name the smith and the realm, not the event of a relic that is elsewhere; or skip an event whose artifact is not at this dungeon.
3. T25 `prize_talk` year: use the newest event of the dungeon, not the prize event (F4); cap at 4 per world where story hooks exist.
4. `lair_near_town`: drop `monster_appeared`-only lairs (F6).
5. In worlds with no relic, regalia or staff in the findables (seed 25), raise one added item to a relic of the nearest living realm, instead of arms.

None of these blocks the merge.
