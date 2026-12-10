# FA-05 stage close: world critic's read

Generator 0.42.0, history report v22. The same sixteen default worlds at 1024 as the FA-04 and FA-04a reads: seeds 0 to 7 and 100 to 107, full and summary reports (files in `~/.cache/the-unmapped/out/fa-05/critic/`, `s<seed>.full.txt` and `.summary.txt`; the `.db` files are deleted). Counts are over those sixteen worlds: 83 foundings of orders (65 at 0.41.0), 123 `order_fought` (106), 15 `order_master` (15), 52 `order_seat_lost` (41), 3 `order_bereft` (4), 1,556 battles of kinds 22, 23, 71 and 85, 96 guilds, summary lengths 605 to 786 lines (bound 800).

## Verdict

Not blocking. FA-05 does what it set out to do: a battle now names its orders (350 of 1,556 battles), every `order_fought` is dated in its battle's year (123 of 123), the three-way closing clause replaced the single phrase, and the plural verbs and `tribute 1 time` are fixed. What is left is taste and rarity, not defects. The one thing I would still fix now is small: the doubled "with" in allied battles (F1).

## What works

- A battle that has an order at its side says so: "The House of Iver under Eliendfae the Butcher defeated the Zeeg Mob in South Downs and gave no quarter, with the Wardens of Ielaeitho and the Grey Tower Wardens at its side; 1,623 of the defeated and 296 of the victors fell." (seed 2, e462). One order and two orders both read well; the tail clause sits after the Butcher clause as specified. 350 of 1,556 battles carry it (22%); 100% of those with `ordered=1` print it.
- The 137 lines are in the year of the battle and follow it directly: seed 0 e378 (5021) then e379 (5021). Before, 106 of 106 were a year late.
- The closing clause varies: of 123 lines, "beneath the walls of its seat" 39, "in defence of its own hall" 38, "before the gates it was sworn to keep" 32, none 14. At 0.41.0 it was 102 of 106. 17 are decisive ("its charge turned the day"), 83 wins.
- Seat losses are in the summaries now: 25 of 52 (was 2 of 41), through the first-138-per-order pin. All 83 foundings are in the summaries. Faith changes 8 of 8, uncoverings 4 of 6, hidings 4 of 12.
- The founding openers of guilds are better spread: of 96 foundings, 39 uncited, 28 open on plague or hunger (was about half), 17 open "In the years after ..." for an occasion over 100 years old (the new `opener` words), the rest on war, monsters, a fallen city, a disputed throne.
- Late founding windows work. Humans and orcs found 12 orders (7 and 5) in seeds 0, 4, 5, 7, 100, 101, 102, 104, 106 and 107, in years 5184 to 5900, each with a cause: "Embittered by a long war lost, Aak'thuurz of the Kraashugum Horde founded the Sworn Band of the Shield Wall, sworn to the realm against the Duchy of Meas" (seed 101, 5900). They read like the older ones.

## Findings

| # | Severity | Note | Owner |
| --- | --- | --- | --- |
| F1 | minor | Allied battles read "with" twice in a row | FA-05 now (template) |
| F2 | minor | Human and orc orders are all border orders but one | accept |
| F3 | minor | An order sworn against a realm's own overlord, one year after it bowed | P6 or accept |
| F4 | minor | A hero founds a guild and a hunt order in one year (5 of 16 worlds) | accept |
| F5 | minor | Masters: 15 of 15 "After the death of"; none in summaries | accept |
| F6 | minor | Same seat lost five times in a row, no weariness | accept |
| F7 | info | The crushed-rebellion note was not seen in sixteen worlds | validation to count |
| F8 | minor | "Gathering the veterans of its campaigns" in 9 of 96 guild foundings | accept |
| F9 | info | Dwarves and orcs never vassals; dwarves found only holy and horror orders | accept (census) |

**F1. Allied battles.** All 28 `allied_battle` lines with an order read like this: "The Skaneeg Mob defeated the Warrens of Skozzsneeg, with the Zeexsnuzz Mob, in the Fey Leas, with the Sworn Band of the Red Rampart at its side" (seed 107, e1098, 5589; also seed 102, e453, "with the Thraimmho... with the House of Iver, in Northwest Steppe, with the Hidden Crown Sworn at its side"). Two "with" clauses back to back, and it is not clear whether the order is the victor's or the ally's. Suggest "..., and the Sworn Band of the Red Rampart at its side" when the ally clause is present, or move the order before the place.

**F2. Human and orc orders.** Of their 12 orders, 11 are border orders and one is holy (seed 102, "Knights of Stammol", 5762). None is a hunt, relic, horror or pass order. Expected, since they have 600 years; the border opener is fine ("Embittered by a long war lost", "When a long war ended with no victor"). Accept.

**F3. Order against the overlord.** Seed 107: the Seltar League submits to the Warrens of Krob (5183, e1279, "swore fealty") and one year later its ruler Hildod II founds the Brotherhood of the Red Rampart "sworn to the realm against the Warrens of Krob" (5184, e1280). The war was lost, so it follows the rule, and it is a good story (the vassal's hidden grudge), but nothing says the order is sworn against its own overlord. P6 could use it as a quest. Accept.

**F4. Hero founding a guild and an order.** In seeds 0, 5, 7, 105 and 107 one hero founds a company of arms (guild) and a hunt order in the same year, for the same slaying ("With monsters preying on the land, ..., Saerigle Wyrmbane founded the Sworn Swords ..."; and the order in the same line of years, seed 0, 2116). 5 of 16 worlds, up from 2 at 0.41.0 because heroes now found guilds (FA-03a). Spec item 67 accepted it. Still reads as bookkeeping, but it ties the two systems together. Accept.

**F5. Masters.** 15 of 15 open "After the death of" (spec accepts); 0 of 15 in the summary chronicle, but the realm's `orders:` line now names the master where there is one (3 of 66 lines). That is the spec's fix and it is enough. Two are champions, the rest heroes; no ruler.

**F6. Seat chains.** Seed 107: the Hunting Horn Wardens lose their seat five times (e402, e416, e441, e609, e617: 3324, 3334, 3353, 3806, 3807), each time "when its town was sacked" or "to the enemy", each time raising a new one nearby. It is a good wandering order, but three losses in 29 years (3324 to 3353) and two in a year (3806, 3807) read as repetition. Seed 5 has nine losses, seed 103 nine, seed 107 eight. Accept; the line now names its cause.

**F7. Crushed note.** The note "The rebellion came to nothing" (spec 6 item 6) appears 0 times in the sixteen worlds. Seed 107 has a rebellion (e853) that is freed (e870), which is not a crush. This may only mean no world has the case. Validation should count it over 100 worlds.

**F8. Sameness of guild founding.** "gathering the veterans of its campaigns" in 9 of 96. The 39 uncited foundings still cite the realm's founding thousands of years back (max 4,501); accepted by the spec.

**F9. Races.** In sixteen worlds, vassal submissions: goblins 11, elves 5, faeries 2, humans 1, dwarves 0, orcs 0; overlords goblins 15, humans 2, dwarf 1, orc 1. Dwarf orders: 8 events in 7 worlds, all holy or horror charges. See Part 2.

## The earlier notes marked fixed by FA-05 (spec section 0)

| Item | Status | Evidence |
| --- | --- | --- |
| 60 a battle says nothing of its order | Fixed | 350 battles name them; F1 for allied battles |
| 61 102 of 106 share one clause | Fixed | 39, 38, 32, 14 none |
| 62 137 dated a year late | Fixed | 123 of 123 in the battle's year |
| 63 masters and seat losses missing from summary | Fixed for seat losses (25 of 52), masters by the `orders:` line | see F5 |
| 66 plural names with "was" | Fixed | 0 lines with a plural order name before "was" or "is"; kind 138 "and disbanded"; 139 "disbanded at"; 135 "fled" (2 lines); 133 "came by word to" (131 lines), "was heard of" 0 |
| 27 `tribute 1 times` | Fixed | "tribute 1 time, 780 people" (seed 0 or 1 bond line); no "1 times" anywhere |
| 53 stale occasions read fresh | Fixed | 17 guild foundings open "In the years after ..."; a cited occasion is at most 100 years old unless it carries that opener |
| 40 faith events missing from summary | Fixed | faith changes 8 of 8, uncoverings 4 of 6, hidings 4 of 12 (the cap is 4 per world) |
| 24 crushed note for truces | Not seen | F7 |
| 58 humans and orcs have no orders (C1) | Fixed | 12 orders, F2 |
| 59 hunt order counts in wars (C2) | Fixed | 16 battles cite a hunt order (was 117 of 395); 14 `order_fought` lines are hunt orders (at their own seat by the rule) |
| 64 vacancy openers | Standing (accepted) | 15 of 15 "After the death of" |
| 67 hero founds both | Standing (accepted) | F4 |
| 68 fates rare | Standing (accepted) | 3 bereft lines in 16 worlds (seed 103: "kept its watch ... where its oath is kept still", e1231; "disbanded ... its oath was broken with its realm", e1910) |

Item 16's older notes (P5-04a, P5-07, P5-11a) were not re-read in full; I saw no renewal stream, no `deep:` omission and no Butcher stuttering in the sixteen worlds. Tribute is up to 9 times in a bond line and acceptable.

# Part 2. The factions stage as a whole, for Paul

**What a summary now teaches.** Every summary carries each of the six guilds by founder, house and chapters, every order founding with its charge and seat, the realm's faith, hidden cults at the end, and vassal bonds with tribute counts. A reader learns who stood sworn to what, who bowed to whom and which creed spread. What the summary still leaves out is the chapters (136 opened in seed 103, 6 in the summary across all sixteen worlds) and the fighting of orders (0 of 123 lines).

**Three strongest stories.**
1. Seed 107, the Hunting Horn Wardens. Founded 2118 by the hero Caevie Wyrmbane after he slew the Screamers of Gronix; seat sacked in 3324, lost again in 3334, 3353, 3806 and 3807, each time raised "at the Hunting Horn Watch of Maefaenaedell", "at Faesemi", "at Feglies", "at Eliglodell". An order that wanders from the ruin of one town to the next.
2. Seed 107, the Free Company of the Blue Pennon: its house is left in ruins (3324), moves again (4681), is banished by Khour the Dark of the Harndroud Throne (5819, "Its ruler's heart darkened") and flees to Gardbury of the Seltar League the same year. A guild with a life across 2,500 years.
3. Seed 107, House of Caefigle: vassal of the Warrens of Krob from 2756, "Abandoned in its hour of need ... rose" in 4287 (the Warrens had not helped when the Slig Horde attacked in 4194), freed in 4294. Cause, act, result, in the lines.

**Three weakest patterns.**
1. Orders come almost only from border charges and from goblin, elf and (late) human and orc realms; 51 of 83 foundings are border (38) or hunt (13), and most orders have one or two fought lines. They are set pieces, not actors; the 15 masters are never news.
2. Chapters (1,451 `chapter_opened` in sixteen worlds, about 90 a world) are the largest stream of the stage and are almost invisible in summaries; a reader of the full chronicle meets them as a flood.
3. Guild and cult foundings are late and tied to the plague (28 of 96 open on plague and hunger); the early ages have kings and wars, not guilds. I did not re-count the dark guilds' timing this round.

**Implausible or incoherent.** A hero who founds a guild and a hunt order in one year (5 of 16 worlds, F4) is fine; the vassal who swears an order against his own overlord (F3) is a good seed for a quest, not an error. I found no order with a founder who had died and no hunting order that fights wars.

**A people left out.** Dwarves: never a vassal in the sixteen worlds (0 of 19 submissions), and orders only holy or horror (8 events in 7 worlds, none border or pass). Orcs: never a vassal in these worlds, eight order events. Faeries: two vassal submissions, seven order events in 3 worlds. All six races found guilds and share faiths. The dwarf gap is consistent with a people that is walled in; if Paul wants a dwarven pass order, it needs a rule.
