# P6-00 Derivation and polish overview

Status: **r3, 2026-12-17** (adds P6-08a and P6-09a); r2, 2026-12-15 (r1 of 2026-12-09 approved with Paul's answers to Q-P6-00-1 to 6). r2 adds the stages P6-04a (merged), P6-06a and P6-07a and P6-07's placed chronicles (Paul, 2026-12-15; proposals entries "Paul's answers of 2026-12-15" and "Placed chronicles in P6-07"); see the revision notes. Merged so far: P6-01 to P6-05 and P6-04a (generator 0.48.0, schema 25, world report v7, 165 streams); the numbers of 5.4 are r1's plan, and each merged spec holds the numbers it took. The last phase of the world generator prototype (design doc section 13, row "P6 Derivation and polish"); the counterpart of `p5-00-history-depth-overview.md` and `fa-00-factions-overview.md`. Design doc sections read: 4 ("History opens the mountains", borders), 5 ("Mountains, passes and roads in history", "Sites begin in phase P5", "From history to play"), 6 (the target tables `site`, `event`, `road`, `quest_hook`, `spellbook`; "The target table against the build"), 7 ("Land marked by history", "Style of built places", "Cities and villages", "Dungeons"), 9 (what the runtime reads: quests, spellbooks, guilds, orders, faiths, rulers' seats), 11 (milestone 1), 12 (decided: peoples alone on a land mass, land marks) and 13. Written on `p6/00-overview` from main at generator 0.42.0, schema 20, world report format v3, history report format v22, 141 event kinds, 158 streams, nineteen `world-hashes.sh` cases. Carried items are from `fa-05-stage-close.md` 0 and 22, `CLAUDE.md` ("Open after it" for P1-07 and FA-05, the 3D track) and `docs/questions-for-paul.md` section 1. Proposals read: "Land marked by history: what history records (Paul, 2026-12-01)", the P5 scope entries (roads and ships to P6, Paul 2026-11-24), "Factions" (the P6 notes of 2026-11-25).

This overview fixes the split into stages and their order (3), where every carried item lands (4), the shared rules (5), the schema plan (6), the budget and validation (7), the exit check (8) and the questions for Paul (10). It specifies no stage's rules in detail. Values marked **interim** are this spec's reading where the design is silent; section 11 lists the readings for `proposals.md`.

## 1. Purpose

History is finished: P3, P5 and the factions stage simulate 6,000 years and freeze the result. P6 turns that record into what the game needs on the ground, and builds the one part of history the design moved here:

- **Roads, improved passes and contact by sea.** Design 4 and 5: civilizations build roads and improve passes as they grow, which opens land that was unreachable, and peoples alone on a land mass in time reach other lands by ship (design 12, decided; Paul 2026-11-24: "roads and ships in P6", one stage).
- **Derivation**, a final pass over the frozen record (design 5 "From history to play"): the road network as polylines; the sites history implies but did not store (battlefields, barrows, tombs) with `layout_seed`; dungeon records with an origin type; the stored table of land marks (design 7); spellbook placement from the books history wrote; quest hooks bound to real entities.
- **Site plans** for settlements and sites, stored in the world file so they are identical on every machine (design 7: footprint, walls, gates, districts and roads; trees cleared within and thinned around; nothing built in water; towns that follow the terrain).
- **Polish**: the follow-ups carried from the factions stage and P1-07 (4).

**Exit check** (design 13): milestone 1 criteria complete; every quest hook points at real entities; history reads as coherent in the viewer. Section 8 makes these measurable.

**Not P6** (design 9, 13, 14): townspeople, receptions, memory of the player, joining and ranks, guild work, quest lines of guilds, orders, faiths and rulers, the lore file and the enrichment pass, generated lore books and other books lying about in towns, homes and dungeons (tales, songs, manuals, letters; Paul, 2026-12-15, still to be designed), the divine script, spell invention and the `spell` table, buildings, interiors, dungeon geometry and clutter (runtime, from the plans and `layout_seed`), vegetation and boulder placement (runtime and the 3D track). These read the world file and never change it. Noble houses and families stay undecided (Q-FA-00-5).

## 2. What P6 inherits unchanged

- Every hard rule of `CLAUDE.md` and the shared rules of P5-00 4 and FA-00 4: keyed draws only in history, P3-04 6.9 and the lint rules `history-*`, the event log contract, rendering from stored templates.
- History as approved at FA-05 (0.42.0): every settled rule of design 5 (no race dies out, every ruin stays, lost and enshrined artifacts never recovered, a hidden cult never re-emerges, the bloc rules, the dark deed, six guilds, orders, faiths, vassalage). A P6 rule that would break one is a question for Paul.
- The standing targets and hard bounds as restated by FA-05 (9, 17; bloc soft 700 and hard 800, betrayals at most 20%, evil gods at least 80% of default worlds).
- The report, timeline, browser and marker APIs of P4 to FA-05, and the 3D track's reading of them.

## 3. Stage specs

### 3.1 Breakdown

Names, tables and kinds are tentative; each spec fixes them. "World bytes" means the stage changes some byte of a default world; "history bytes" means it changes a history table.

| Stage | Content | Adds (tentative) | World / history bytes; schema | Roles beyond the usual four |
| --- | --- | --- | --- | --- |
| **P6-01 Carried follow-ups** | The cheap items of 4: the doubled "with" of allied battles, a count of the "came to nothing" note, FA-05's audit advisories A1, A3, A4, A5, P1-07's A1 to A3, the fixture repairs and replay gaps, and a trace (report only) of the evil-gods drift. No new rule of history. | no table, kind or stream; template text; reader checks in `HistoryView::load` in the digest reader's order | world bytes yes (templates enter `content_hash`); history rows no; schema no; history report v23 if a line changes | viewer engineer (P1-07 A3); world critic not needed (one sentence; the lead reads it) |
| **P6-02 Roads, passes and the sea** | A history subsystem (interim name `roads`, tuning `history.roads`, run after peoples' founding and before conflict's reach test; the spec places it). A realm builds a road across a border it holds both sides of, or to a settlement it wants, and improves a pass (table `pass`) so that a closed or steep border becomes a crossing; a coastal realm builds a harbour and makes voyages, so that a people alone on a land mass meets, trades with, settles beside and fights others across the water within a sailing reach. Reach is read by peoples (expansion), conflict (claims, wars), relations (meeting), alliances, guilds and orders (spread by word and links). History records the building at the level of regions, settlements and passes; the polylines are P6-03's. Recalibrates the standing targets with the lead. The last stage that changes history bytes (5.2). | event kinds from 142 (outline: `road_built`, `pass_improved`, `harbour_built`, `voyage`, `landfall`; perhaps `road_abandoned`); streams from 159; a relation key or a site kind for a harbour if the by-year question needs one | world and history bytes yes; schema only for a new key or code (next free) | viewer (browser kind group, timeline readers, hover); world critic yes |
| **P6-03 Road network** | The first derivation stage (pipeline stage interim `routes`, code in `worldgen/src/derive/`). Traces every road and improved pass of P6-02 on the cost grid (walkable cells, slope from `height_mm`, rivers crossed at fords or bridges), adds trails between neighbouring settlements no road joins, and sea routes between harbours. Each row has a kind (road, pass road, trail, sea route), its endpoints, the years it served and its building event. | table `road` (design 6: `id`, `kind`, `points`; plus endpoints, years and events); library reader `RoadIndex` | world bytes yes; history bytes no; schema yes | viewer (roads by year on the 2D map); tell the 3D track (ground levelled under roads, design 7); world critic (map images) |
| **P6-04 Sites and dungeon records** | Derived sites: a battlefield for each battle at a cell within its region (a keyed draw near the goal, proposals "Factions" 2026-11-25), barrows of the fallen, a tomb for each recorded ruler and caster who died at home, a grave for each buried artifact (whose holding has no place today), a ruin site for each ruined settlement. `site.layout_seed` for every site; the join of events and sites (design 6 `event.site_id`, read as a table, 11 R2). A dungeon record for each site with an interior: origin type (tomb, mine, fallen fortress, cult sanctum, lair; design 5), inhabitant (a living monster, a hidden cult, a horror sealed or awake, none), goal (an artifact, a hoard, a book, a seal) and levels. | `site.kind` from 10 (battlefield, barrow, tomb, grave, ruin); column `site.layout_seed`; tables `event_site` and `dungeon`; marker glyphs from 27 | world bytes yes; history bytes no (the `site` rows history wrote keep every value; 5.2); schema yes | viewer (marker boxes, hover, browser); world critic yes |
| **P6-04a Dungeon prizes** (r2: merged 2026-12-15) | A change stage on P6-04 (Paul's Q-P6-04-8): every lost or cast-out artifact lies in a dungeon (a nearby lair carried it off, or a den at its cell), lesser items and caches from each dungeon's history, a floor so that no world lacks an artifact or item prize. Spec `p6-04a-dungeon-prizes.md`. | table `dungeon_prize`; site kind 16 den; glyph 33; stream 165 | world bytes yes; history bytes no; schema 25 | as P6-04 |
| **P6-05 Land marks** | The stored table of design 7: for each battlefield, plague and famine village, land burnt or ravaged by monsters (with kind 43's `rule`), blight (kind 92's `strength`), wood around a hidden refuge, sacked or abandoned place and the roads that once served it, and corrupted wood (a blight, a region named for a horror, a dark sanctum), a mark with its kind, place, extent, year, causing event and strength. Extent is derived from the cause and its strength (interim: a centre cell and a radius in cells, or a whole region). | table `land_mark` | world bytes yes; history bytes no; schema yes | viewer (a marks composite and hover); 3D track switches its corrupted woods from a fixed radius to the table (its own V3D stage); world critic yes |
| **P6-06 Spellbooks** | Copies of each book history wrote (`book`), placed where design 9 puts spellbooks: the author's tower or library, the author's tomb (P6-04), a cult's sanctum or temple, a lore god's temple, a college's guild house. Merchants' stock is the runtime's. | table `spellbook` (design 6; `book` in place of `spell_id` until spells exist, 11 R4); casters' books only (r2: chronicles are P6-07's) | world bytes yes; history bytes no; schema yes | viewer (hover, browser line); critic not needed alone (read with P6-07) |
| **P6-06a Ferry crossings and mark sizes** (r2; Paul, 2026-12-15) | A small follow-up to the road network: a ferry crossing derived for a recorded road to a town beyond bridge range (no history change). It also takes the new land-mark sizes: a raid's mark by its dead, a refuge's by how long it stood. Rules in its own spec. | rows or a code in `road`, its checks; `land_mark` radii | world bytes yes; history bytes no; schema if a code is added | viewer if crossings are drawn; tell the 3D track |
| **P6-07 Quest hooks** | Hooks from the end state and the log (design 5 "Quest hooks"): the ready hooks (a relic lost or cast out at a known cell; a court under a corrupting relic; a Forsworn hero alive in the wilds and the graves where dark blades came to rest; a horror sealed under a hold; a hidden cult at its sanctum or in a town; the wrongs of a dark deed; regalia held by an enemy; an order in exile or keeping watch; a guild driven out; the faithful of an uncovered cult) and the unresolved tensions (a lair near a village, an heir in exile, a standing claim, a vassal's grievance, a hero lost to a monster). Each hook names a template from data, a giver entity, a target entity and its parameters, and a reader check proves every id real and every asserted state true at the end year. (r2) Also the hostility of an uncovered cult's exiles to the realm that cast them out, as a hook (Paul, 2026-12-15). (r2) **Placed great chronicles** (Paul, 2026-12-15): a table of chronicles derived from the frozen record (such as a realm's annals at its capital or in its ruins, an order's roll of battles at its seat), which a hook may name; P6-06's fate and plunder helpers are there to reuse. | table `quest_hook` (design 6); an echo table of the template data, as `guild_kind` echoes its data; data kind `quest_hook`; (r2) a chronicle table | world bytes yes; history bytes no; schema yes | viewer (a Hooks tab in the browser; the guild browser block of carried item 27; chronicles in hover and browser); world critic yes |
| **P6-07a Rock character** (r2; Paul, 2026-12-15) | A stored layer of rock character per district, owned by the generator, so that the 3D world reads it in place of its own seeded field, and ruins, caves, mines and building stone may follow it. Before P6-08, so plans can read it for building stone. Rules in its own spec. | a layer (catalogue entry) | world bytes yes; history bytes no; schema only if the layer catalogue change needs one | tell the 3D track (it switches to the layer in a V3D stage) |
| **P6-08 Settlement plans** | A stored plan for every settlement that ever stood (Q-P6-00-3): footprint, walls, gates on the roads of P6-03, districts by race share and use, main streets, landmark plots (the ruler's seat at a capital, temples, guild houses, order houses), and a clearing ring (trees cleared within, thinned around). Plans follow the terrain (slope bands from `height_mm`), never cover water, and do not overlap. A ruin keeps the plan of its last standing year with a decay class from its ending. Race kits as data (layout grammar per race; design 7). | tables `site_plan` and `plan_part` (outline: polygons and polylines in plan units); data kind `plan_kit` | world bytes yes; history bytes no; schema yes | viewer (plan drawing at high zoom); tell the 3D track (clearing, pads, layout); world critic yes (map images) |
| **P6-08a Creatures of place** (r3; Paul, 2026-12-17) | Mythical and magical creatures, each tied to the place that explains it (battlefields, corrupted woods, old forests, fens, mountains, waters, casters' towers, fallen temples, evil relics), as dungeon inhabitants and wilderness dwellers, placed after history; some are no enemies. Before P6-09, so that site plans know who lives there. Proposals "More mythical and magical creatures (P6-08a, P6-09a)". | data files for the creatures; new `dungeon.inhabitant_type` codes or a table (the spec decides) | world bytes yes; history bytes no; schema likely | viewer (hover, report); world critic yes |
| **P6-09 Site plans** | Plans for the other built sites: towers, mines and holds (mostly underground for dwarves; warrens for goblins), temples, sanctums and refuges, guild houses, order seats in the wild, lairs and tombs (an entrance and a footprint only). | rows in the P6-08 tables; kit entries | world bytes yes; history bytes no; schema only for new codes | as P6-08 |
| **P6-09a New named monsters** (r3; Paul, 2026-12-17) | Three or four new kinds that act in history (candidates: hydra, griffin, hag, lake serpent): raids, hoards, hunts by heroes. Reopens history, so the balance targets are measured again. | monster data files; new event texts where a kind needs them | world bytes yes; **history bytes yes**; schema only if the spec needs it | viewer checks; world critic yes |
| **P6-10 Phase close** | As FA-05: the triage of what P6-02 to P6-09 left open, the exit-check table of 8 at the last version, the rarity census, the critic's read of the phase, the as-built revisions of P6-01 to P6-09 and `schema.md`. Changes world bytes only where it must. | none expected | where it must | world critic (phase read) |

**Paul's review** falls after P6-10, on the 2D viewer with roads, sites, marks, hooks and plans, the exit-check table and the critic's notes; it ends the prototype (design 13 "Human checkpoint"). Question Q-P6-00-6 asks whether he also wants a look after P6-02, the last change to history.

### 3.2 Order and dependencies

| Stage | Depends on | May be specified or implemented alongside |
| --- | --- | --- |
| P6-01 | FA-05 (0.42.0) | specs of P6-02 and P6-03 |
| P6-02 | P6-01 | spec of P6-03 |
| P6-03 | P6-02 (reads its events) | spec of P6-04 |
| P6-04 | P6-03 (ruins and battlefields beside roads; graves) | P6-05 and P6-06 specs |
| P6-04a | P6-04, P6-05 (merged after it) | none |
| P6-05 | P6-03 (abandoned roads), P6-04 (battlefield cells) | P6-06 implementation |
| P6-06 | P6-04 (tombs), P6-04a (the tombs' goals) | P6-05 implementation |
| P6-06a | P6-03 (road table), P6-05 (marks) | P6-07 spec |
| P6-07 | P6-04, P6-04a, P6-06 (and P6-05 when a hook names a mark); its chronicles read the same records and P6-06's fate helpers | P6-08 spec |
| P6-07a | none beyond geography (P1) | P6-08 spec |
| P6-08 | P6-03, P6-04, P6-07a (building stone) | P6-09 spec |
| P6-08a | P6-04, P6-04a, P6-05, P6-08 | P6-09 spec |
| P6-09 | P6-08, P6-08a | none |
| P6-09a | P6-09 (every derived table is made again from the new history) | P6-10 |
| P6-10 | all | none |

Why this order: the follow-ups first, so the readers that derivation relies on (A3) are fixed before anything reads through them; the roads stage next, because it is the only change to history and every derived table depends on the frozen record, so it must come before them (once it is merged, history stays byte-identical for the rest of the phase); quest hooks before plans, because hooks are milestone 1's criterion and plans are not, so that a phase cut short still meets the exit check. (r2) Merge order: P6-01 to P6-05 and then P6-04a are merged; then P6-06, P6-06a, P6-07, P6-07a, P6-08, P6-09, P6-10. Merges are serial and each re-records the golden values; the lead fixes the order.

## 4. Where the carried follow-ups land

Dispositions: **P6-nn** a stage takes it; **acc** accepted as built (reason); **def** deferred past P6 (owner); **hand** in hand elsewhere. Items closed earlier are not repeated.

| # | Source | Item | Lands | Reason, what is done |
| --- | --- | --- | --- | --- |
| 1 | FA-05 critic F1 | An allied battle with an order reads "with" twice and hides whose side the order is on | P6-01 | template: "and" for the order clause when the ally clause is present, or the order before the place |
| 2 | FA-05 critic F7 | "The rebellion came to nothing" seen 0 times in 16 worlds | P6-01 | count over 100 default worlds; if 0, find why the trigger never fires and fix it, else accept as rare |
| 3 | FA-05 critic F2 to F6, F8, F9 | Accepted notes | acc | FA-05 16.6 |
| 4 | FA-05 22, Q-FA-05-1 | Evil gods act in 80.0% of default worlds, at the floor, drifting since 0.33.0 | P6-01 (trace), P6-02 (any rule) | an Opus agent traces the drift and reports; a rule change, if one is needed, rides on P6-02's calibration; the floor of 80% stays |
| 5 | FA-05 22 (GW2) | Goblin share of wakings 8.9% pooled against 10% to 30% | P6-02 | re-measured after roads change who delves where; restated with the lead there if still outside |
| 6 | FA-05 22 (DP1) | Depth-3 mines in 33 worlds on A against 40 to 90 | P6-02 | as 5: dwarves sealed in uplands gain reach by passes (proposals: "contact across closed borders comes with roads in P6") |
| 7 | FA-05 22 (DP9) | Dwarven regions median 1.5 on A against at least 2 | P6-02 | as 6 |
| 8 | FA-05 22 | Largest bloc 726 per mille in one 512 world (soft 700) | P6-02, P6-10 | roads widen reach, so P6-02 watches blocs; hard bound 800 holds; reported at P6-10 |
| 9 | FA-05 8.5, 22 | Census: fewest items in a world 4 against 5 | P6-02, P6-10 | P6-02 adds rare kinds (a landfall, a pass road through a range, a harbour lost); checked at P6-10 |
| 10 | FA-05 22 | OR3 met only as restated (18%) | acc | L-C6 |
| 11 | FA-05 audit A1 | `order` role allows 12 participants while `world_orders_max` accepts up to 64 | P6-01 | the data check caps the field at 12; no world byte |
| 12 | FA-05 audit A2 | An order ended in step 3 of E − 1 gets no 137 | acc | as specified (FA-05 1, 14 item 1) |
| 13 | FA-05 audit A3 | `HistoryView::load` runs none of the digest reader's earlier table checks | P6-01 | both readers give the same first error; derivation reads through them (5.3) |
| 14 | FA-05 audit A4 | No named helper for catalogue-version gates (L-C3) | P6-01 | one helper |
| 15 | FA-05 audit A5 | Cost only (`report_master_of`, `std::find`, `relation` read twice) | P6-01 | done if cheap; otherwise def until a budget row shows it |
| 16 | FA-05 22 | `fa_04a_h30_fixture.py` cannot run at 0.42.0; `fa_01a_h25_fixture.py` writes a motive-3 rebellion on a wariness turn | P6-01 | test writer |
| 17 | FA-05 0 item 34 | FA-02's dropped fixture witnesses not re-picked | P6-01 | test writer |
| 18 | FA-05 22 | Replay not run on shipped seeds 10 to 19 at 1024 and 5 to 9 at 512 | P6-01 | validation runs them at 0.43.0 |
| 19 | FA-05 22 | VS7, GU3 and the per-race shares by subsystem not measured; B1 and the census not recomputed at 0.41.0 | P6-10 (first three), acc (last two) | the comparisons with 0.41.0 are superseded |
| 20 | FA-05 22, 0 item 82 | `-orders-fa04a-property-a` and `-close-property-a` at 638 to 733 s on debug presets; older long entries | hand | build engineer splits them before P6-02; P6 tests go only into new entries (7.4) |
| 21 | FA-05 0 item 21 (FA-01 A6) | No test seam for conflict's edge conditions | def | the next stage that changes conflict's end decision; P6-02 changes reach, not the end decision (if its spec does, it takes the item) |
| 22 | FA-05 0 items 23, 25 | "Long chafing" boilerplate; "Grown cold" repeated | def | need rules in vassalage; no P6 stage changes vassalage |
| 23 | FA-05 0 item 29 | New vassal paths (marriage, plague, gift; a new ruler's release) | P6-07 (hooks), def (paths) | a vassal's grievance and an heir's claim become hooks; new paths wait for a vassalage stage |
| 24 | FA-05 0 item 30 | H21 to H23 fixture scripts of their own | P6-01 if its template change touches them, else def | test housekeeping |
| 25 | FA-05 0 item 38 | A faith change states no reason; serial suppressions with no motive | def | the next change to the pantheon; P6-02 takes it only if item 4 sends a pantheon rule there |
| 26 | FA-05 0 item 46 | No reference dump of a guild's browser block; no public `guild_block` | P6-07 | the next browser change: the Hooks tab lists hooks by faction |
| 27 | FA-05 0 item 50 | `occasion()` allocates per candidate | def | only if P6-02's timing shows it |
| 28 | FA-05 0 item 55 | Founders of record die 25 years after founding | def | the next change to figures |
| 29 | FA-05 0 item 76 | `fa-04-calibration.md` still says OR3 25% | P6-01 | lead's documents |
| 30 | FA-05 0 item 79, FA-04 D-A1 | `-D_GLIBCXX_ASSERTIONS` on the debug and asan presets | hand | build engineer, under way |
| 31 | FA-05 0 item 83 | `gdext-terrain-check` near or over 300 s on `linux-clang-debug` | hand | 3D track and build engineer |
| 32 | P1-07 audit A1, A2 | `true_tan4` overflow guard; `height_mm` has no range check | P6-01 | no world byte; P6-03 and P6-08 call `height_mm` on every cell |
| 33 | P1-07 audit A3 | The viewer's raw `water_depth` text | P6-01 | viewer engineer |
| 34 | P1-07 | The design doc's height figures | hand | proposals "Mountain height at 0.4 (P1-07)"; Paul's design conversation |
| 35 | 3D track (Paul, 2026-11-28) | Trees cleared in towns and thinned around them; nothing standing in water | P6-08 | the plan's clearing ring and water rule; the 3D track reads them in a V3D stage |
| 36 | 3D track (Paul, 2026-11-28) | Town layouts that follow the terrain | P6-08 | slope bands in the layout rules |
| 37 | Design 7, 3D track | Ground levelled under roads and paths | P6-03 | polylines with a width class; the track levels them |
| 38 | Proposals 2026-12-01 (land marks) | The 3D preview's fixed radius around a blight | P6-05 | the track switches to `land_mark` |
| 39 | Proposals (V3D-09) | "Plants give way to boulders" moves if vegetation moves into derived data | acc | vegetation stays runtime in P6 |
| 40 | `CLAUDE.md`, V3D-10 | Flat-level hang at headset resolution; the look of `vr` | def | 3D track |
| 41 | Questions file 1 | Q-V3D-08-11, WOODLAND confirmation | def | Paul; not generator work |
| 42 | FA-01 (kinds 43, 92), proposals 2026-12-01 | `rule` and `strength` stored for land marks | P6-05 | read, not changed |
| 43 | P5-11a, design 5 | Cast-out and lost artifacts at a definite cell | P6-07 | ready hooks; a buried artifact's place comes from P6-04's grave |
| 44 | Q-FA-03-5, Q-FA-02-3, Q-FA-00-5, FA-05 18 | A guild driven out as a hook; the faithful of an uncovered cult; bandit bands as hooks; an order's victories near its seat | P6-07 | templates; bandit bands as outlaws from Forsworn heroes only (interim) |
| 45 | Proposals (P5, races balance) | The regions-per-race table reported again when roads change; dwarves' participation | P6-02 | validation reports it against 0.42.0 |
| 46 | `p5-exit-check.md`, proposals C4 | Rulers per realm (28% record one or two) | acc | Paul: "Lets wait on this" |
| 47 | Design 9, 13 | Spell invention; townspeople, receptions, quest lines, lore file | def | after P6 (1) |

Count: 47 items. P6-01 takes 14, P6-02 seven, P6-03 to P6-08 one to three each, P6-10 two; accepted 6; deferred 9; in hand 4 (items 4, 8, 9, 19, 23 and 24 are split between two dispositions).

## 5. Shared rules for every P6 stage

### 5.1 Determinism

The hard rules of `CLAUDE.md` apply to every derived table as to history: integer and fixed-point arithmetic only, keyed draws only (stream names `hist.roads.*` for P6-02 and `derive.<stage>.<decision>` for derivation, appended to the stream registry from 159 in merge order and listed in each spec), keys made of ids stored in the world, ordered containers and total orders ending in an id, no pointer values, threads or clocks. Geometry (paths, polygons, extents) is in integer cells or integer plan units with a stated rounding rule; a path search names its cost function, its tie-break and its expansion order. Every stage goes through the determinism auditor.

### 5.2 History frozen after P6-02

From P6-03 on, a stage leaves every history table and every pre-existing `site` value byte-identical: only `meta`, new tables, new columns of `site` and new catalogue rows may differ. Each stage proves it with an identity golden in the manner of `p1-07-identity.txt` (the hashes of every history table at the previous version). A change to history after P6-02 is a follow-up stage the lead opens and Paul hears of.

### 5.3 Derivation reads the world file

Each derivation stage is a pipeline stage after `history` (listed in `meta.stages`, skipped by `generate --until history`), with its code under `worldgen/src/derive/` and its tuning as a fixed-id tuning kind `derive` in `game/data/derive/` (interim), which enters `content_hash`. It reads earlier tables only through the library readers (`HistoryView`, the digest reader, the geography readers), never history's in-memory state, so that its output is a function of the stored world, the seed and its tuning. A Python reference can then recompute the stage from a generated world file and compare table by table.

### 5.4 Schema, numbering and versions

Hard rule 7 and FA-00 4.3: a new table or column, a new code in a coded column, or a new `relation.kind` key is a schema change: one bump per merged branch, a `schema.md` update and a proposals entry. A new event kind, a value appended to a kind, a stream or a data field is not. Numbers are assigned in merge order:

| Item | Last used at 0.42.0 | Next free |
| --- | --- | --- |
| Generator version | 0.42.0 | 0.43.0 (P6-01), one minor step per merge |
| Schema version | 20 | 21 |
| History report format | v22 | v23 |
| World report format | v3 | v4 (the first stage that prints a derived table) |
| Event kind id | 141 | 142 (P6-02 only; derivation writes no event) |
| Stream | 158 | 159 |
| Entity type code | 10 artifact | 11 (none expected: hooks target existing types; a road or mark, if a hook needs one, is the spec's case) |
| `site.kind` | 9 order seat | 10 |
| `site.ending` | 9 taken | 10 |
| Browser kind group | 11 `factions` (0xFFF) | 12 (P6-02 if its kinds need one) |
| Marker glyph | 26 order seat | 27 |
| `world-hashes.sh` cases | 19 | 20 |

### 5.5 Goldens and tests

- Each stage has a golden file `worldgen/tests/golden/p6-NN-<name>.txt` from an independent Python reference in `worldgen/tests/reference/`, never regenerated to make a C++ test pass. Derivation references read a generated world file (5.3); P6-02's replays history as `check-world --replay` does.
- Files that carry the generator or schema version are re-recorded as L-M1 rules: only version constants change, and no other line may differ.
- Tests go into CTest entries of their own (`worldgen-tests-roads`, `-routes`, `-sites`, `-marks`, `-spellbooks`, `-hooks`, `-plans`, with `-property-*` parts and a `-slow-*` entry), never into the entries near their timeouts (4 item 20).
- Each derivation stage adds reader checks (both readers, the same first error) for its tables: every id it stores resolves to a row of the right type.

### 5.6 Hash cases

Every merge re-records the nineteen cases; derived tables enter each case's detail lines and the world report automatically. P6-02 adds one case (interim `p6-sea-1024`: a seed, chosen by validation, where a people alone on a land mass makes landfall). P6-08 checks that the existing cases hold at least one capital, one ruin and one mixed settlement with plans; else it adds a case.

### 5.7 Viewer and the 3D track

- Every stage keeps `gdext-headless-check` and `gdext-terrain-check` green in its branch. `MarkerIndex`, `Timeline` and the colour API keep their signatures; additions are new functions. A stage that adds a site kind tells the 3D track which kinds it may draw.
- Every stage that adds a table adds a library reader in `worldgen/inspect/` that the viewer and the 3D track use (no second reading of the rules in `gdext/`), a headless check that the viewer shows it, and a check world named by the scan script.
- The 3D track consumes roads, marks and plans in its own V3D stages; P6 gives it readers and a note of what changed, not code in `gdext/src/terrain/`.

### 5.8 Each stage's sections

As the factions specs: carried items, readings for `proposals.md`, "For the runtime" (what the game reads and whether the record answers it without replaying anything), questions for Paul with a recommendation and what the build does meanwhile.

## 6. Schema plan (outline; each spec fixes the DDL)

| Stage | Tables, columns, codes | Expected bump |
| --- | --- | --- |
| P6-01 | none | none |
| P6-02 | event kinds; perhaps a harbour as `site.kind` or a relation key between regions or settlements (the spec chooses the smaller) | 21 only if a code or key is added |
| P6-03 | `road` (`id`, `kind`, `from_type`, `from_id`, `to_type`, `to_id`, `built_year`, `built_event`, `ended_year`, `ending_event`, `width`, `points` as a blob of cells in the P0-02 codec or a child table; the spec chooses) | next |
| P6-04 | `site.layout_seed` (a keyed hash of the seed and the site id, also on history's own sites); `site.kind` 10 onward; `event_site (event, site)`; `dungeon (site, origin, inhabitant_type, inhabitant, goal_type, goal, levels)` | next |
| P6-05 | `land_mark (id, kind, region, x, y, radius, year, event, strength)`; region-wide marks with `radius` 0 (interim) | next |
| P6-04a (merged) | `dungeon_prize`; `derived_site.kind` 16 den; codes in `dungeon` and `event_site` | 25 |
| P6-06 | `spellbook (id, book, place, state, site, settlement, from_site, event)` (r2: as its spec r1) | 26 |
| P6-06a | perhaps a code in `road` for a ferry crossing; mark radii need none | next only for a new code |
| P6-07 | `quest_hook (id, template, giver_type, giver_id, target_type, target_id, params)` with `params` as integer child rows, not text; `quest_template` echo; (r2) a table of placed chronicles | next |
| P6-07a | a layer of rock character per district (layer catalogue entry) | next if the catalogue change needs it |
| P6-08 | `site_plan (id, owner_type, owner_id, kit, anchor_x, anchor_y, unit, decay, clear_inner, clear_outer)`; `plan_part (plan, seq, kind, use, points)` | next |
| P6-09 | codes in the P6-08 tables | next only for new codes |

Every table is STRICT with no REAL column and is written in a defined order (design 6). No table is added where an existing one answers the question.

## 7. Budget and validation

### 7.1 Budget

At 0.42.0 `generate` seed 0 at 1024 (release, three runs) takes 26.4 s of processor time (11.1 s wall), 105.4 s at 2048, and `report --history` 0.02 s (FA-05 9). Milestone 1 asks under 2 minutes for a default world; design 5's P5 budget was under 60 s.

| | 1024 | 2048 |
| --- | --- | --- |
| P6-02 adds at most | 3 s | 12 s |
| Each derivation stage adds at most | 3 s | 12 s |
| All of P6 adds at most, over 0.42.0 | 14 s (40.4 s in all) | 56 s |
| Whole `generate` at P6-10 | under 60 s processor time and under 2 minutes wall | under 4 minutes |
| World file size | P6-01's validation measures the 0.42.0 size; plans and roads together at most double it (interim) | the same ratio |

A stage over its share is a defect to report; the lead may trade shares. No budget binds debug or sanitizer builds, but every test entry stays well inside 3600 s on `windows-msvc-debug`.

### 7.2 Sweeps

P6-02 runs FA-05 9's sweeps and its standing targets (FA-05 17.1) and restates, with the lead, those that roads move; it reports the regions-per-race table against 0.42.0 (item 45). A derivation stage sweeps default 1024 seeds 0 to 199 and 2048 seeds 0 to 9, and runs its invariants on every world of FA-05's variant sets; it reports its own statistics, timing and file size. P6-10 runs the whole exit table of 8.

## 8. Exit check of P6 (measured at P6-10)

"Hard" means every world of every sweep set, a defect otherwise. Default worlds are 1024, seeds 0 to 199.

| # | Criterion (design 11, 13) | Hard | Over the sweep (interim bounds) |
| --- | --- | --- | --- |
| X1 | Generates within budget | every `generate` and `report` exits 0 | 7.1; default under 2 minutes wall |
| X2 | Races appear in the fixed order | chronology tests and invariants pass | |
| X3 | All six races, the gods, beasts and monsters take part | FA-05 9's P5 participation rows | evil gods at least 80% of default worlds, 45 of 50 under `meddling` |
| X4 | Not runaway, standing targets | P3, P5 and FA hard bounds | FA-05 17.1 as P6-02 restates it |
| X5 | Roads | every `road` row is 8-connected, on land except sea routes, ends at a settlement, site or pass col; every road event of P6-02 has a row | a road in every default world; a landfall in the worlds that have more than one inhabited land mass, at least 50% of them |
| X6 | Sites and dungeons derived | every site has an existing `origin_event` and a land cell in its region; every dungeon's site exists; no derived site in water | every battle has a battlefield; every recorded ruler who died at home has a tomb; every buried artifact has a grave; each of the five origin types in at least 90% of default worlds, cult sanctum and mine in at least 30% |
| X7 | Land marks | every mark's event exists, is of a kind its mark kind allows, and lies in its region and year; extents inside the map | every battle, blight, plague village and hidden refuge has a mark |
| X8 | Spellbooks | every copy's book, site and settlement exist | every book has at least one copy unless every place it could lie is gone (reported) |
| X9 | Every quest hook points at real entities | the reader check: giver, target and every id in its parameters resolve to rows of the right type, and the state the template asserts holds at the end year | at least 10 hooks in every default world; every ready-hook template in at least one world of 200 where its condition holds |
| X10 | Plans | every settlement that ever stood has a plan; no plan part on a water cell; no two plans overlap; every gate lies on a road | the slope bound of each kit holds for 99% of plan cells |
| X11 | Golden-seed tests | every preset green; every `world-hashes.sh` case equal across GCC, Clang and MSVC | |
| X12 | History reads as coherent in the viewer | headless checks of every new view pass | the critic's read of the phase; Paul's review in the viewer |
| X13 | Rarity census | | FA-00 6's targets, fewest items in a world at least 5 |

## 9. For proposals.md

The lead records these as one entry "P6 overview".

- **Roads in history and in derivation.** Design 13 calls P6 "derivation", while design 4 and 5 have civilizations build roads and improve passes during history, opening land. Reading: P6-02 is a history stage (the building and its effects); P6-03 derives the polylines (Q-P6-00-1).
- **`event.site_id`.** Design 6 has the event table join sites "in phase P6". Reading: a join table `event_site` written by derivation, so that history tables stay byte-identical (5.2).
- **`spellbook.spell_id` before spells exist.** Reading: the table holds the `book` id; a spell column comes with spell invention (Q-P6-00-4).
- **`quest_hook.giver_id` without townspeople.** Reading: the giver is an entity of the world file (a realm, settlement, faction or living figure); the runtime picks the person (Q-P6-00-5).
- **Plans and the cell rule.** Design 6: "Coordinates are integer world-map cells. Sub-cell placement is derived at runtime from `layout_seed`." Design 7 stores plans with walls and gates, which need a finer unit. Reading: plan tables use integer plan units (interim one metre) relative to an anchor cell, an explicit exception for plans; everything else stays in cells.
- **Land mark extent.** Design 7 names "extent" without a form. Reading: a centre cell and a radius in cells, or a whole region; a finer shape is the runtime's.
- **Buried artifacts' place.** An artifact in state 5 is held by a dead figure and has no place in history. Reading: P6-04's grave gives it one; history is unchanged.
- **Budget.** Design 5's 60 s for P5 and milestone 1's 2 minutes: P6 keeps both (7.1).
- **Design 13 dependencies.** The P6 row says "P4, P5"; it also depends on the factions stage.

## 10. Questions for Paul

Each has a recommendation, which the stage specs follow until Paul decides. Rows Q-P6-00-1 to 6 are in `docs/questions-for-paul.md` section 1.

**Q-P6-00-1. Roads in history, or roads drawn after history?** Design 4 and 5 say roads and improved passes are built during history and open land that was unreachable; design 13 lists them under derivation. Building them in history changes who reaches whom, so wars, settlements and blocs move and the conflict targets are recalibrated once more. Drawing them after history leaves history as approved and gives the map roads that explain nothing. **Recommendation:** in history (P6-02), with the polylines derived after (P6-03). **Meanwhile:** as recommended.

**Q-P6-00-2. How far does the sea reach?** Decided: peoples alone on a land mass can reach other lands by ship. Open is whether ships are only a way to meet and settle, or also a way to trade, raid and make war across water. **Recommendation:** a realm with a harbour reaches coasts within a sailing range for meeting, trade, colonies and war, as land reach does; no fleets, sea battles or naval events beyond voyage and landfall. **Meanwhile:** as recommended.

**Q-P6-00-3. Which places get a stored plan, and how detailed?** **Recommendation:** every settlement that ever stood (ruins included, since every ruin stays to be explored) and every built site; a plan holds footprint, walls, gates, districts, main streets and landmark plots (the ruler's seat, temples, guild and order houses), not house plots, which the runtime lays out from `layout_seed`. Alternative: standing settlements only, or house plots stored too (larger files, slower generation). **Meanwhile:** as recommended.

**Q-P6-00-4. Spellbooks before spells.** Spell invention is deferred, so no spell table exists. **Recommendation:** P6-06 places copies of the books history wrote now, by title and author, and the spell a book teaches is attached when spell invention comes. Alternative: wait for spells. **Meanwhile:** as recommended.

**Q-P6-00-5. Quest hooks: who gives them, and which ones?** **Recommendation:** a hook names its giver as an entity of the world file (a realm, settlement, guild, order or faith, or a living figure), and the runtime chooses the person who speaks; P6 stores the ready hooks of design 5 and the unresolved tensions that rest on recorded facts only (a lair near a village, an heir in exile, a standing claim, a vassal's grievance), with no invented events: "a lost expedition" is a hero who fell to a monster at its lair. No cap per world beyond a per-template cap in data. **Meanwhile:** as recommended.

**Q-P6-00-6. Review points.** **Recommendation:** one review at the end of P6 (after P6-10), plus a short look at the history reports and maps after P6-02, since it is the last change to history and moves wars and settlements. **Meanwhile:** the lead goes on after P6-02 unless Paul asks to look first.

## 11. Readings taken here

- **R1** P6-02 is the last stage that changes history bytes; later stages prove identity (5.2).
- **R2** `event_site` is a table, not a column of `event` (9).
- **R3** Derivation reads the stored world through the library readers and has its own tuning kind (5.3).
- **R4** `spellbook` holds `book` ids until spells exist (9, Q-P6-00-4).
- **R5** Plan coordinates are integer plan units from an anchor cell (9).
- **R6** Land mark extent is a centre and radius or a whole region (9).
- **R7** Hooks before plans, so the milestone-1 criterion is met first (3.2).
- **R8** The evil-gods drift is traced in P6-01 and fixed, if at all, in P6-02 (4 item 4).

## Revision notes

- r3 (2026-12-17): stage rows for P6-08a creatures of place and P6-09a new named monsters (Paul, 2026-12-17). P6-09a reopens history at the end of the phase, so every statement here that P6-02 is the last change to history holds only until then.

- r2 (2026-12-15): stage rows for P6-04a (merged, Paul's Q-P6-04-8), P6-06a ferry crossings and mark sizes, and P6-07a rock character (Paul, 2026-12-15: a small follow-up to the road network; a stored rock layer before P6-08); P6-07 also takes the cult exiles' hostility as a hook and the placed great chronicles (Paul, 2026-12-15); P6-06 holds casters' books only; generated lore books and other books scattered through the world added to "Not P6"; order, dependencies and the schema plan updated. No stage's rules specified here.

- r1 (2026-12-09): first text, from design sections 4, 5, 6, 7, 9, 11, 12 and 13, FA-00 r2, P5-00, FA-05 r2 (0, 9, 18, 22), `schema.md` at version 20, `CLAUDE.md` and the questions file.
