# P6-02 roads, passes and the sea: world critic's read

Generator 0.44.0, history report v23. Sixteen default worlds at 1024: seeds 3, 13, 17, 23, 31, 42, 58, 64, 77, 90, 107, 128, 151, 166, 180, 199 (files in `~/.cache/the-unmapped/out/p6-02/critic/`, `s<seed>.full.txt`, `.summary.txt`, `.png`). Counts are over those sixteen worlds: 226 `road_built` (142), 4 `pass_improved` (143), 59 `harbour_built` (144), 29 `voyage` (145), 7 `landfall` (146), 2 `sea_route_opened` (147), 134 `road_abandoned` (148); 8 gate battles (`gate` 1 to 4); summary lengths 612 to 789 lines.

## Verdict

Ready for Paul's look, after one small wording fix (F1). Roads are in the story: 165 of 226 are cited by later events (122 battles, 24 `became_town`, 16 dispositions), harbours lead to voyages, voyages to meetings and landfalls, and the dwarven gate reads as an advantage in the prose. What is thin is the sea (two sea routes in sixteen worlds) and the passes and realm roads (four and two).

## What works

- Roads have consequences. 59 `battle_led` and 44 `battle` events cite a road as cause; 26 towns grew "With trade on its road" and cite it (seed 42 e211: "With trade on its road, Ellmoll grew into a town of 1,636", causes e112, e174); 19 trade closings read "lost with the roads between them".
- Harbours, voyages and landfalls chain: all 29 voyages cite their harbour (144), 7 landfalls cite the voyage and the settlement's founding (seed 42 e21, year 875: "Crossing the sea from Mofaesi Harbour, the Realm of Ithieglie founded Saelo on a shore where others dwelt", causes e9, e20), 7 voyages are cited by a `peoples_met` and 10 by a battle.
- The gate reads as an advantage and says so: "...fell, holding the gates of the hold" and "the delved gates were broken" (seed 199 e848, e1192). Eight gate battles: the defender held in 6, the gates were forced in 2 (25%, at the low edge of the 25 to 45% target; too few to judge). The battle cites the road that made the approach (seed 42 e816 causes e441, the cutting road).
- Roads end for stated reasons (town fell 0, lost 1, realm ended 2) with their age ("years" up to 1,270) and cite the road and the ending event.
- The `[roads]` block and the realm lines `roads: 9 built (1 open); harbours ...` give a reader the picture in few lines.

## Findings

| # | Class | Note |
| --- | --- | --- |
| F1 | fix before merge | Every `road_built` sentence has `,,` or `,.` after the partner |
| F2 | fix before merge | `pass_improved` names one region where it says "between" |
| F3 | follow-up | Roads and sea routes are straight lines across water on the map |
| F4 | follow-up | Summaries hold almost no road events; cuts and sea routes are absent |
| F5 | follow-up | 93% of road sentences are one opening; passes and dwarven roads are rare |
| F6 | follow-up | The sea is nearly empty: 2 sea routes, 7 landfalls, 17 of 29 voyages find "an empty shore" |
| F7 | follow-up | Harbour at year 1 and 4; fleets sail with the first realm |
| F8 | follow-up | Harbours are invisible on the map at scale 1 |
| F9 | follow-up | Trade lost "with the roads" does not cite the road ending |
| F10 | info | Road turnover: 134 of 226 abandoned, 25 within 100 years |

**F1. Comma after the partner (confirmed).** 224 of 226 `road_built` lines show the fault; the other two follow it with `, cutting...` and `, bridging...` and read as `with the Skrirk Horde,, bridging the rivers` (seed 58 e557). Examples: "For the trade between them, the House of Finen raised a road from Voeledell to Ellmoll, with the Realm of Ithieglie,." (seed 42 e174); "..., with the Court of Savala,, bridging the rivers on its way." (seed 199 e11). Motive 3 and 4 lines (no partner) are clean. The template ends the partner clause with a stray comma that should only appear when a work clause follows. This is in every road line, so it is the first thing Paul reads.

**F2. Pass sentence (confirmed).** All 4 `pass_improved` lines print one region only: "The Hold of Droum paved the way over the pass between Snowholt, high among the peaks." (seed 166 e809); "The Realm of Senni made a road over the pass between Mourner's Forest, ..." (seed 64 e446). The event holds two regions; the line should name both ("between Snowholt and X").

**F3. Straight lines over water.** Roads are drawn as chains of region seeds with straight Bresenham segments (spec 14.4). Seed 42 (image `seed42-road-over-sea.png`, crop `seed42-crop-west-coast.png`): a brown line runs from the north-west coast out over the open sea and back to the south-west town, for the open road Durkhin - Caciera (e862). Seed 13: the two sea routes (e1048, e1351) are drawn as straight dotted lines from the west island across the sea to the mainland, which is right for a route but also looks like the thin land lines. Roads are one pixel wide and nearly invisible at scale 1 on seeds 13 and 23. P6-03 replaces the links with polylines; until then a road over a bay will read as a defect. Follow-up (P6-03), or draw only roads whose chain stays on land.

**F4. Summaries.** Road events in summaries: seed 42 0 of 27 roads and 0 of 23 abandonments; seed 23 0 of 28 and 0 of 22, including two opening roads with cuts through the heights (e485 3542, e518 3742); seed 199 1 of 17. Seed 3 (5 roads) shows 2. The realm blocks show the count (`roads: 9 built (1 open)`) and `[roads]` lists all, so nothing is hidden, but the chronicle never tells the reader that the Hold of Muli cut a way through the mountains to the House of Elenaeth. The spec's own milestone rule for `cuts > 0` or `passes > 0` did not reach these. Both 4 `pass_improved` and both 2 sea routes (seed 13) are also not pinned. Suggest pinning the first `cuts > 0` road per world, all 143 and all 147.

**F5. Sameness.** 210 of 226 road lines open "For the trade between them" (motive 1); 14 "Seeking trade beyond the heights" (motive 2); 1 realm road and 1 pass road ("To master the pass, the Skrirk Horde raised a road from Gruz Pit to Keegg-Kreeb, over the pass", seed 58 e587). 20 lines "cutting a way through the heights", 10 "bridging the rivers"; the rest are bare. Roads are the common event and read the same; vary the motive-1 opener by distance, works and the trade's age. Dwarves (about 46 of 226 roads) are not distinguishable from others in the prose. Paul asked for dwarves to open their holds by road; the sentence does not say so (only the gate battles of seeds 17, 23, 42, 58 and 199 show it).

**F6. The sea is thin.** 59 harbours but 2 sea routes (both seed 13, years 5562 and 5814), 7 landfalls in 6 worlds, 29 voyages of which 17 end "and found an empty shore" and nothing follows; 7 voyages are cited by a meeting. In 9 of 16 worlds (17, 58, 64, 90, 107, 151, 166, 180, 199) there is no harbour or voyage at all. The sea is a flavour here, not a path: only the landfall worlds 3, 23, 31, 42, 77, 128 show a people crossing. Not a defect, but the stage's "contact by sea" is rarely visible. Consider a higher `harbour_trade_permille` or sea-route odds, or accept.

**F7. Harbours at year 1.** Seed 23 e8 (year 1) "Looking to the sea, the House of Elenaeth founded Marecadell Harbour", e9 voyage the same year ("sailed ... to Northwest Isle, and found an empty shore", distance 184); seed 42 e24 year 1000 is fine but e8 year 1 "Alone on its shores, the Realm of Ithieglie founded Mofaesi Harbour" with a voyage in year 1 to an inhabited land (met the House of Finen). 6 of 59 harbours are in years 1 to 20 (seeds 3, 13, 23, 42, 77, 128). A fleet on the first day of the age reads wrong; it is the first-pass rule with no draw ("a harbour opened in this pass voyages with no draw"). Suggest a minimum realm age (say 50 years) before a first harbour.

**F8. Harbour glyph.** In the three images (seeds 13, 23, 42) the harbour glyph is a tiny anchor beside the town square and is not told apart from other small marks (flags, tower marks) at scale 1. Not checked at the viewer's zoom. Hidden under the town in the sense that it is 1 to 2 pixels beside it.

**F9. Trade lost with roads.** 19 `trade_broken` with reason 2 print "lost with the roads between them"; none cites the road ending (0 of 19 have a second cause). Seed 42 e825 (year 4309): the Realm of Ithieglie and the Tourdbaim Throne, cause e623 only, while the road ending the same year (e824) is Thradko - Caciera, between the Throne and the House of Finen, not Ithieglie. A reader cannot follow the chain; cite the abandonment, and say which road.

**F10. Turnover.** 134 of 226 roads are abandoned, median 397 years after building; 25 within 100 years (seed 42 e1816, 34 years). 107 end by the town falling or being lost, which is the dark-fantasy tone wanted (a road to a dead town). Contradictions I looked for and did not find: a road to a ruined town built later (none), a harbour of an ended realm left open (none in the `[roads]` lists), a road in the same year between realms I could confirm at war (my war check was crude; 8 hits were false). Three pairs are built again after being abandoned (seeds 58, 107, 166), which is fine.

## Patterns across seeds

- Roads in every one of 16 worlds (5 to 28); harbours in 7 of 16; voyages in 7; landfalls in 6; sea routes in 1; improved passes in 4 (seeds 58, 64, 128, 166); cuts in 9; realm and pass roads in 2 (seeds 151 and 58).
- Gate battles in 5 of 16 worlds (17, 23, 42, 58, 199), always at the dwarves' holds: held 6, broken 2.
- Summary length rose to 612 to 789 (v22 median 704): inside the bound of 800, seed 23 at 784 and seed 166 at 789 are near it.

## Suggestions

1. Fix the `road_built` template comma (F1) and the `pass_improved` second region (F2): both are one-line data edits.
2. Pin the first cut road, every improved pass and every sea route in summaries (F4).
3. Hold the first harbour until the realm is 50 years old (F7).
4. Give the trade-broken line the road ending as a cause (F9).
5. Draw links only over land, or leave to P6-03 and tell Paul (F3).
6. Vary road openers by works and distance, and give dwarves a line of their own (F5).

## Look at first (Paul)

1. **Seed 42**: roads, a harbour year 1 with a voyage, a landfall in 875, the `Durkhin - Caciera` line over the sea (`images/p6-02/seed42-road-over-sea.png` and `seed42-crop-west-coast.png`), two gate battles in the Heights of Wyrms (e632 held, e816 broken).
2. **Seed 13**: the only two sea routes (e1048, e1351) with the island of Slonk's Shadow; `images/p6-02/seed13-sea-route.png`.
3. **Seed 23**: 28 roads, 16 harbours, cuts through the heights, a harbour in year 1, a landfall in 1550, and a long chain of roads abandoned when towns fall; `images/p6-02/seed23-roads.png`.
