# FA-04a orders in battle: world critic's read

Generator 0.41.0, report v21. The same sixteen default worlds at 1024 as the FA-04 read: seeds 0 to 7 and 100 to 107, full and summary reports (files in `~/.cache/the-unmapped/out/fa-04a/critic/`, `s<seed>.full.txt`, `.summary.txt`; the `.db` files are deleted). Counts are over those 16 worlds: 65 foundings (63 at 0.39.0), 106 `order_fought` (271), 15 `order_master` (31), 41 `order_seat_lost` (49), 4 `order_bereft`, 4 `order_chapter` (8), 1,623 battles (kinds 22, 23, 71).

## Verdict

Nothing blocking. The 271 dull lines became 106 that mostly say something, the founding and seat-loss texts are clearly better, and the benefit shows up in the numbers. But the part an order plays in battle is almost invisible to a reader: it lives only in a cause id, and the 106 lines now share one sentence.

## What works

- The founding clause for border orders now says what the great war was: "Embittered by a long war lost, Ethro the Old of the House of Ieror founded the Stone March Wardens, sworn to the realm against the Sloz Mob" (seed 105, e157); "Victorious in a long war" 12, "Embittered" 8, "When a long war ended with no victor" 16 of 36 border foundings.
- Foundings are in the summary: 65 of 65 (was 36 of 63). Every summary I read carries each founding.
- The collapse of a realm reads as a story with the seat-loss line in it. Seed 106, years 5066 to 5071: the Zot Mob besieges and takes three towns in a row, and the Sworn Band of the Red Rampart loses its seat each time and raises a new one "at the Red Rampart Redoubt of Zognatch Pit" (e561, e567, e573) until "When the Krozz Mob fell, the Sworn Band of the Red Rampart was disbanded ... and its oath was broken with its realm" (e582). This is the old F4 chain turned into drama, because the cause is now named.
- The decisive line is good: "The Sworn Band of the Red Rampart fought beside the Skaneeg Mob against the House of Elill, and its charge turned the day" (seed 100, e507; also e989, e465, e848).
- Fates now carry a clause: "kept its watch at the Den of the Broken Lance ..., where its oath is kept still" (seed 103, e1231) against "was disbanded ... and its oath was broken with its realm".

## Findings

### F-A. A battle's order is visible only as a cause id (1)

395 of 1,623 battles (24%) cite one or two orders' founding events as causes (313 cite one, 82 two); the stat `battles_citing_orders` agrees (seed 0: 11, seed 105: 53). The prose never changes: "The House of Nife defeated the Baskeeb Mob in the Holt of Yews; 595 of the defeated and 218 of the victors fell." (seed 0, e378, causes e62, e174, e373) says nothing of the Grey Tower Wardens or the Long Bow Wardens. A reader sees the order only if they read the id list. One battle in four is not too many to cite, but it is too many to cite silently: nobody can feel the benefit the design asked for. A short tail clause ("with the Grey Tower Wardens beside them") on a battle that cites an order whose 137 is not written would carry it at no cost in events.

Of the 395 citations, 244 name a border order, 117 a hunt order, 55 a relic order, 41 a holy order, 10 a horror order, 10 a pass order. A hunt order sworn "to hunt what preys on the realm" is cited in 117 battles against other realms (seed 0 e528 cites the Long Bow Wardens e62 in a war with the Baskeeb Mob). The text of such an order says it hunts monsters; the rule makes it a standing army. That is a coherence gap.

### F-B. `order_fought` is shorter and better, but one sentence (2)

106 lines in 16 worlds (was 271); per world 0 to 17 (seed 105 has 17, seed 104 none, seed 1 one). 102 of 106 end "beneath the walls of its seat"; the other four are decisive away from the seat. Only 5 of 106 are decisive ("its charge turned the day"); 68 are wins, 38 are "stood in vain". The three `telling` values change nothing in the text, so the stream is really two sentences. Quote best: "The Wardens of ... stood in vain with the House of Ieror against the Skug Horde, beneath the walls of its seat" (seed 105, e424, e510, e1952, e2603: four such lines for the Stone March Wardens) is at least a loss; worst, the whole stream: a reader meets "beneath the walls of its seat" 102 times. The lines earn their place at the seat (the order defends its own home) but not as news. All 106 are dated one year after the battle they cite (e.g. seed 0 e379 is year 5022, battle e378 year 5021; seed 106 e562 in 5067 cites the battle e557 of 5066), which makes the sequence read oddly where the order's seat falls in between (seed 106 e561 before e562).

### F-C. Masters are fewer but not in the summary (5)

15 masters (was 31), 14 of them heroes and one a champion (seed 107 e1958, "Snoxskrak Chosen of Gnasnogg, a champion"), none a ruler. The sentence now names the dead master ("After the death of Kizz, Kitchskrok Trollbane, a hero of the Sloz Mob, swore the oath as master", seed 105 e705; "After the fall of Aecor Chosen of Lomand", e1654) and has three verbs, so the stutter is gone; but 12 of 15 use the vacancy "After the death of". Summary: 0 of 15 masters, 0 of 106 `order_fought`, 2 of 41 seat losses (seeds 0 and 101), 4 of 4 bereft lines. The `[orders]` block lists masters by name, and a realm's `orders:` line shows order names only. The order's part in battle in the summary is the `fought 6` count on an order line in `[orders]` (seed 105: "fa7 The Stone March Wardens ... fought 6"), plus the foundings. No summary battle line mentions an order.

### F-D. Hunt orders and heroes' guilds duplicate each other

Seed 105: Fielind Trollbane founds the Sworn Swords of the Hunting Horn (guild, e40) and the Wardens of the Black Arrow (order, e41) in one year, in one town, for the same reason. Seed 0 does the same with Saerigle Wyrmbane. A hero who founds two bodies in the same line of text reads as bookkeeping. Not blocking.

### F-E. New: grammar of plural names

3 lines still match "Wardens ... was disbanded" or "was welcomed"; for example e1289 "the Wardens of the Last Stand was disbanded at the Last Stand Watch". The 141 template is fixed ("found welcome in", "came to"), but the fate template (kind 139) uses "was". Minor.

## The earlier notes

| Note | Status | Evidence |
| --- | --- | --- |
| F1 one border sentence in 33 of 63 foundings | Fixed | The war opener is one of three; 36 border foundings, 16 "no victor", 12 "Victorious", 8 "Embittered"; the rest open on charge: relic 7 ("To keep a treasure of the realm"), holy 5, horror 3. The seat clause varies ("with its seat at" / "raising its hall at" / "and raised the"). |
| F2 summary hides orders | Fixed for foundings, unchanged for the rest | Foundings 65 of 65 in summaries (was 36 of 63). Masters 0 of 15, fought 0 of 106, seat losses 2 of 41. |
| F3 `order_fought` is dull | Better, not fixed | 106 against 271; 5 decisive; 102 share a closing phrase. |
| F4 seat losses stutter | Better | Cause now named: 22 "to the enemy", 17 "when its town was sacked", 1 plague, 1 "with its land"; "to ruin" 0 (was 26). Quick repeats remain in 2 worlds (seed 106 three seats in four years, seed 103 two seats in two years); in these the seat is raised in a town about to fall (e561 to e573) but reads as the collapse of the realm. |
| F5 fates have thin stories | Better | 4 bereft lines in 16 worlds (was 3), now with a clause "oath is kept still" / "oath was broken with its realm". Still 4 in 16 worlds; no reason given beyond "the realm fell". |
| F6 races uneven | Unchanged | Dwarves found 2 of 65 (a holy order, Clan Dradintuk, seed 7 e351; a horror order, Clan Nirgurn, seed 7 e405); no dwarven pass or border order. Charges: border 36, hunt 13, relic 7, holy 5, horror 3, pass 1. Goblin and orc realms (Horde, Mob, Warrens) still found most. |
| F7 names and grammar | Mostly fixed | No order name repeats inside a world (I found no duplicates in the 16). "Wardens of Camo was welcomed" is gone (141 reworded). 3 plural-with-"was" lines remain in fates (F-E). |
| F8 masters filler | Better | Name of the dead master given; 3 verbs; 14 of 15 heroes, no ruler; vacancy variants "After the fall of" seen once (e1654). |
| F9 chapters rare | Unchanged | 4 chapter lines in 3 worlds (seeds 3, 5, 102); "found welcome in" / "came to" read fine. |

## Patterns across seeds

- Orders per world 1 to 8 (65 in 16); worlds with no `order_fought`: seed 104 (1 order only). Heaviest: seed 105 (8 orders, 17 fought), seed 107 (6, 13), seed 101 (6, 12).
- At the end: serving all but 4 orders (2 disbanded, 1 watch in these worlds).
- 80 of 106 fought lines come from border orders; hunt 15; relic 6; holy 5; pass 1.
- Seat losses cluster in the same worlds as before (seeds 101 to 107 hold 33 of 41).

## For the stage close FA-05: notes

1. Give a battle that cites an order a visible tail clause in its text, for the orders whose 137 is not written (the common case: 395 cited battles against 106 lines). It is the one gap between the rule and what a reader sees.
2. Decide whether a hunt order, "sworn to hunt what preys on the realm", should count in battles against realms (117 of 395 citations). Either restrict the term to border, pass, holy and relic orders, or give the hunt order's citations a different wording.
3. Give `order_fought` a second variant, one for a seat not defended in the town's name, and vary "beneath the walls of its seat" (102 of 106).
4. Date a 137 in the battle's year or say "that year"; they are now written one year late (106 of 106), and some come after a seat-loss line that cites a later siege.
5. Put masters and seat losses in the summary, or let the realm's `orders:` line give the master's name. Summary shows 0 of 15 masters and 2 of 41 seat losses.
6. Give masters more than "the death of": 12 of 15 are deaths; allow "the master was exiled" and "the master fell in battle", which exist in the data but are rare.
7. Dwarves: 2 orders in 16 worlds, none a pass or border order. A dwarven realm with an open mine and a pass should found a pass order; the census should check it.
8. The kind 139 template uses "was" with plural names ("Wardens of the Last Stand was disbanded"); take the plural out as was done for 141.
9. Guild and order founded by one hero in one year in one town (seeds 0 and 105): consider a different year or founder for the order.
10. The fate rate is still 4 bereft in 16 worlds; the design says orders may outlive their realm. Leave it to the census of FA-05.
