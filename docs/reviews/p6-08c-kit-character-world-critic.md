# P6-08c kit character and the faerie veil: world critic review

Date 2026-12-19. Binary: the p6-08c-gdext release build (22:30, after the sliver-rule commit; the p6-08c tree's own binary at 16:19 predates the rule and refuses the shipped data). Material: seeds 200 to 211 at 1024 (about 1,700 plans), reports in `w2NN.report.txt`, 49 plans rendered at scale 4 in `png/` (names `<role>-<race>-k<settlement kind>-st<status>-w<seed>-p<settlement id>.png`; kinds 1 hamlet, 2 village, 3 town, 4 city, 5 hold). Counts come from `plan_part`/`site_plan` rows in sqlite and the `[plans]` blocks.

## 1. Verdict
The stage delivers most of Paul's list: every town, city and hold in 12 worlds has a governing building, a guild hall and a square, cities and holds have great buildings, orc grids with wall towers and human radial cities are convincing, no plan is empty and no sliver survives; what is short is the mountain-dwarf share (62%, below 65 to 85%), readability of the below-ground plans, goblin and elven character, and the long "link" bar drawn on moved plans.

## 2. What reads well
- Human city w201 p99 (15,153): great building, ring and radial streets, shop rows, guild halls, chapter houses, river bridged, walls and towers. A place.
- Orc town w201 p109: grid-true streets, wall towers at corners and gates, big seat plot, temple, chapter houses. Orc village w200 p146 is a small walled grid. Clearly orc.
- Governing buildings: standing towns 317 of 317, cities 28 of 28, holds 94 of 94 have a seat, great building or governing house (across 12 worlds); all report `gov_missed`, `great_missed`, `shop_missed`, `floor_missed`, `landmarks_unreached` at 0. Towns all hold a guild hall (317 of 317).
- Faerie villages: a ring of 10 to 20 trunks, a well, a square, a street through two gates, and the veil circle (20 m) with the welcome circle (150 m). Small, ringed, veiled, as Paul wanted (w201 p84, w200 p118, w201 p137).
- Ruin w202 p50 (decay 2): streets dotted, lots faint, "sacked ruin" cross: reads as a ruin (the 08b critic's F6 is closed).
- Elf towns now show a governing house, shops and some terrace dashes (w200 p110, w201 p93, w202 p50).

## 3. Findings
**F1. Mountain dwarves are 62% of dwarf towns and holds, under Paul's 65 to 85% (follow-up).** 56 gate-only of 90 standing dwarf plans of kind 2 and up in seeds 200 to 211; per world 30% to 100% (w207: 5 of 19). The hill count is the quarter Paul named only in some worlds (w207 has 14 hill holds). Check the `gate_only_mm` 500 and the form choice; pool over 100 worlds before tuning.

**F2. The link bar on a moved plan is a fat pale stick (follow-up).** `smallest-dwarf-k5-st1-w200-p102.png` and `largest-dwarf-k5-st1-w201-p43.png`: a cream bar about 100 to 150 m long, wider than any street and drawn heavier than the plan itself, running from a 27 to 50 m hold out to empty ground. It is the first thing the eye sees and looks like a glitch. Moved plans: 14 in 12 worlds (8 standing), `moved_max` up to 224 m (w207). Draw the link as a thin cased road or dashes and say "old road to the first site" in the legend; the plan's tiny size beside a 150 m bar also invites the question why the plan was moved so far.

**F3. Below-ground plans are faint and hard to read (follow-up).** Mountain holds (w202 p46, w203 p27) show a 6 to 8 m gate court with two yellow gates, then pale translucent boxes and dashed tunnels. Seat, temple and order plots are only coloured dashed outlines, with no fill; the great hall is not distinguishable from a smithy except by outline colour. The hill hold (w203 p38, w201 p42) has a wall ring 20 to 30 m across inside a 100 m disc of halls: the court looks like a coin on a plate. Paul's "mostly under the mountain" is met by data, but the picture does not tell it. Fill below-ground plots at a stronger alpha, or draw the great hall as a filled plot with the governing outline.

**F4. Goblin warrens are surface-sparse and the "lots below" are stamped slabs (follow-up).** w201 p14 (7,999 people, the largest goblin town) and w200 p11 and p24: the dense part is a 40 m hatched core with big coloured civic plots, while the lots below are pale rectangles with ticks placed far out (100 m) in cardinal positions, outside any street, looking like four paving slabs. Arcs and loops are only short brown hooks (about 20 m) beside one lot cluster; I could not see "arcs and loops" as a warren. A goblin town of 8,000 reads smaller than a human village of 1,500.

**F5. Elven terraces are nearly invisible (note).** The green dash terraces are 1 px lines in w200 p110 and w202 p50; elf towns read as a human town with green lots. Make them a filled band or contour hatching.

**F6. Hamlets and the poorest plans (note, within the floor).** 29 plans of 8 or fewer parts across 12 worlds, almost all hamlets of 100 to 240 people. The poorest, human hamlet w201 p136 (100 people, radius 16): one 20 m street, no square, and half the footprint on the river (`smallest-human-k1-st1-w201-p136.png`). It is a place by the floor's letter (a street, gates) but not one that would invite a visit; the footprint straddling a river bank with a translucent half is odd. Faerie hamlets w201 p137 (12 m) are a trunk ring and a zigzag road: acceptable by Paul's "small".

**F7. Overlapping river and street bands in ruined mixed plans (note).** w201 p93 (elf, goblin quarter in one plan): the river is drawn as a translucent band twice across the plan with bridges, plus a dashed line to the east gate. Legible but busy.

**F8. Faerie seats are large (note).** w201 p77: the seat plot (red) is as large as the village's square-and-trunk ring, so the "elder's bower" outweighs the village.

## 4. Counts across seeds 200 to 211
- Gate-only share of dwarf plans (standing, kind 2+): 56 of 90 (62%); hill 34.
- Moved plans (sliver > 0): 14 (8 standing, 6 other); `sliver_failed`, `sliver_forced` and `needle_undone` 0 in all 12; veiled faerie places 2 to 11 per world.
- Standing plans with governing building: towns 100%, cities 100%, holds 100%; villages 4% (14 of 366) have one, hamlets 3% (1 of 34) (not required).
- Great building: cities 19 of 28 standing, holds 79 of 94 (the rest use a seat instead; `great_missed` 0).
- Standing villages with radius under 20 m: 18.

## 5. Closed from the P6-08b critic
- F1 (rule 1): holds, still 0 crossings.
- F2 cities with no landmark: closed (all cities and holds have governing buildings and guild halls).
- F4 faerie and dwarf have no lots: closed (dwellings and lots below, 3,131 in w200).
- F5 slivers: closed (no needle, 14 moved plans, none a glitch except the link bar F2).
- F6 ruins read as standing: closed at decay 2 (seen) and 4.
- F7 far seat: partly closed (human seats now near the square; faerie and dwarf seats not checked everywhere).
- Still open: F3 legends for below-ground (now a legend exists; strengthening needed, F3 above), goblin city small (F4), orc main streets (now grid-true: closed).

## 6. Blockers
None. Nothing contradicts Paul's decisions; F1 is a measured shortfall against the 65 to 85% bound on a 12-world sample.

## 7. Best pictures (paths)
1. `~/.cache/the-unmapped/out/p6-08c/critic/png/largest-human-k4-st1-w201-p99.png` (human city)
2. `~/.cache/the-unmapped/out/p6-08c/critic/png/largest-orc-k3-st1-w201-p109.png` (orc grid with wall towers)
3. `~/.cache/the-unmapped/out/p6-08c/critic/png/veiled-faerie-k2-st1-w201-p84.png` (veiled faerie ring; also `typical-human-k3-st1-w200-p139.png` for a walled human town)

Worst for contrast: `smallest-dwarf-k5-st1-w200-p102.png` (link bar), `largest-goblin-k3-st1-w201-p14.png` (goblin city).
