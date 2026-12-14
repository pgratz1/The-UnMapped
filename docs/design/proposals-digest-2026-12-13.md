# Second digest of `proposals.md` for the design conversation

Prepared 2026-12-13 from `docs/design/proposals.md`: the 57 entries after "The digest of 2026-12-01 applied to the design doc" (2026-12-01 to 2026-12-13), that entry itself (for what it left open), and one entry of 2026-12-12 filed at the top of the file instead of the bottom ("P6-03 roads: Paul's answers"), 59 entries in all. Read against `docs/design/design.md` as exported for 2026-12-11 (its status lines still read "December 1, 2026") and checked against `docs/questions-for-paul.md` (the Open section and the Decided rows from 2026-12-01 on). The process decision of 2026-12-13 has no proposals entry; it is taken from `CLAUDE.md`, "Merge gate".

The range covers the factions stage (FA-01 to FA-05), the mountain height change (P1-07), the first three stages of P6 (overview, P6-01, P6-02 roads, passes and the sea, P6-03 road network) and the 3D track's entries from V3D-11 to V3D-13. History bytes are closed: P6-02 was the last stage that changes them.

## How to use this digest

1. Part A lists what the design doc should say, section by section in the design doc's own order. Each item has text ready to paste, who decided it, and the proposals entries it comes from.
2. Each item is tagged NEW (the design doc is silent), CHANGES (the design doc says otherwise; its sentence is quoted) or ALREADY IN (nothing to do; listed compactly at the end of each section).
3. "Lead reading" means the lead ruled and Paul has not confirmed it by name (most were accepted in bulk by his approval of the factions stage on 2026-12-09). "(borderline)" means it may be too detailed for the design doc. "Not found" means no record of who decided it.
4. Part B lists decisions still open for Paul; Part C lists places where the design doc and the build differ and nobody has ruled.
5. Part D says what was left out on purpose, with counts. References in brackets (such as Q-FA-01-3) are question ids in `questions-for-paul.md`.

---

## Part A: changes for the design doc

### 1. Overview and pillars

**A1.1 NEW: generated props carry a non-commercial condition.** Add after the licence paragraph:
> Props generated with the AI asset pipeline are exported with a baker licensed for research and evaluation only. That is acceptable while the project stays non-commercial; a commercial release would need such props re-exported with another baker. A prop made this way is recorded as such where assets are listed.

- Decided by: Paul, 2026-12-02 (Q-AST-01-1 nvdiffrast, Q-AST-01-2 DINOv3 weights accepted).
- From: "Asset generation test: licence rulings (2026-12-02)"; "Asset generation test: findings for the design conversation (2026-12-02)".

ALREADY IN: AI-generated textures and assets allowed (section 1, "Licences for art", and section 7). This reversed the first digest's A1.1, which had listed AI-generated art among the exclusions; the design doc as applied already allows it, and Paul's ruling of 2026-12-01 that the rejected tree pack was "a ruling on that pack, not a rule" is consistent with it. The three lasting asset sources.

### 2. Scope

**A2.1 CHANGES: the History cell of the first playable version.** The cell reads: "wars, migrations, settlement founding and ruin, and alliances, trade, figures, monsters, the gods' acts and cults, the mountain depths and artifacts with their chain of holders". Proposed:
> ... wars, migrations, settlement founding and ruin, and alliances, trade, figures, monsters, the gods' acts, the mountain depths and artifacts with their chain of holders; vassalage; religions, cults and hidden cults; the six guilds and the knightly orders; roads, improved passes, harbours and sea routes.

- Decided by: Paul's approval of the factions stage, 2026-12-09, and of the P6 overview, 2026-12-09 (Q-P6-00-1, Q-P6-00-2).
- From: "Factions stage approved"; "P6 overview"; "P6-02 roads, passes and the sea".

ALREADY IN: "oceans to sail" deferred (history has sea routes and landings only, no sea battles); 16 km default map.

### 4. World generation: geography

**A4.1 CHANGES: mountains at 40% of their former height, in true metres.** The doc reads: "The cut is capped at 500 m." and "falling 6.5 °C per kilometre of height, so alpine ground starts near 1,000 m." Proposed:
> **Mountain height.** Land above sea level stands at 40% of the height the elevation stage first produced; the sea floor and the shore are unchanged. Every rule that reads height was scaled with it, so snow, rock, forest, biomes, rivers, regions and history are as they were. On a 1024 map peaks reach about 600 to 1,050 m. The world file stores the same numbers as before; one stored unit of height means 4 cm above sea level and 10 cm below.

> **Natural passes.** ... The cut is capped at 200 m. ...

> **A cool, northern land.** Sea-level temperatures run from about 5 to 9 °C north to south, falling about 16 °C per kilometre of height, so alpine ground starts near 400 m. ...

- Decided by: Paul, 2026-12-07 ("mountains to be 40% their current size", after headset sessions; "it is linear"; the height rules scale with it), and Q-P1-07-1 (a change of unit, not of stored values), 2026-12-07.
- From: "Mountain height at 0.4 (P1-07)"; "Mountain height: Paul's decision, 40 %"; "Mountain height: the height rules scale with it"; "Mountain height: Paul's verdict from the headset, relief 0.6"; "V3D-11 relief preview".

ALREADY IN: history opens the mountains; borders record where a pass, road or bridge is worth building; map sizes 512, 1024 and 2048.

### 5. History simulation

**A5.1 NEW: noble houses and bandit bands.** After the list of entities ("**Factions**: groups inside or across civilizations, such as noble houses, cults, bandit bands and orders."), add:
> History records cults, guilds and orders as factions. Noble houses wait for a decision on families, which the generator does not record; bandit bands may come as quest hooks.

- Decided by: Paul, 2026-12-01 (Q-FA-00-5).
- From: "Factions: the FA-00 overview's readings, and Paul's answers".

**A5.2 CHANGES: roads, passes and the sea in history.** The doc reads: "Civilizations improve passes and build roads across steep ground as they grow, which opens land that was unreachable." Proposed replacement for the paragraph's last two sentences:
> Realms build roads between their towns along a land path of regions: for trade, to open new land, to bind a realm together, and over passes. A road may improve a pass or cut through closed ground, and such a crossing stays open after the road is abandoned. Dwarves build roads for their trade with friendly or neutral neighbours, which makes the mountain peoples reachable. Roads carry armies as they carry trade, but a dwarven hold attacked along a built way fights at its gate, so taking it is hard but not impossible. A coastal town that has stood a century may open a harbour; ships make voyages and landfalls and open sea routes, which run both ways. There are no sea battles for now; a landing fights the defenders of the shore. Only trade over a built route enriches: each end town gains room to grow, up to about a third more. Roads are the last part of history; everything after them is derived.

- Decided by: Paul, 2026-12-09 (Q-P6-00-1 roads in history, dwarves' trade roads, enrichment; Q-P6-00-2 no sea battles "at least not now"; Q-P6-02-1 crossings stay; Q-P6-02-2 roads carry armies, dwarves keep an advantage; Q-P6-02-3 both ways; Q-P6-02-4 only built routes enrich); 2026-12-10 (Q-P6-02-5, targets). The harbour's century is lead ruling L-R14, reported to Paul on 2026-12-11.
- From: "P6 overview"; "P6-02 roads, passes and the sea"; "P6-02 targets restated"; "P6-02 as built: lead rulings L-R7 to L-R16".

**A5.3 CHANGES: vassalage.** The doc reads: "Vassalage comes with the factions stage, as a sub-stage of it." Proposed, as a new bullet after "Blocs":
> **Vassalage.** One level only: a vassal holds no vassals, and a realm that submits frees its own. A realm submits after a lost war, or, when much weaker and faced with a claim, under threat without a war. It keeps its land and gives up only its towns inside its overlord's land. A vassal pays tribute in people each century, counts in its overlord's bloc, keeps its alliances but swears no new ones (kin alliances of elves and faeries excepted), and is called to its overlord's wars. A vassal that twice refuses without excuse gives up a town, and refusals are remembered and make rebellion likelier. An overlord that stays away when its vassal is attacked invites rebellion while that war lasts or for a century, unless it defends the vassal later; no vassal rebels while its overlord fights for it. A rebellion that ends in a truce frees the vassal; one ended by the rebel's conquest is lost. An overlord releases a vassal only for a reason the world shows, such as long service or a war of its own. A small vassal held 300 years or more, of the same or a friendly people, may rarely be absorbed, never a race's last realm. A corrupted vassal rebels more readily; rebellion is not a dark deed.

And change the Relations bullet's last sentence to: "Vassalage is set out below."
- Decided by: Paul, 2026-12-01 (Q-FA-00-7; Q-FA-01-1 to 8); 2026-12-02 (Q-FA-01-10 and -11, and "Those four are fine": release reasons, tribute each century, refusals remembered, summary pins). The outcome of a rebellion ended by conquest is lead ruling L-V12 (lead reading).
- From: "Vassalage: Paul's answers to Q-FA-01-1 to 9"; "Vassalage as built (FA-01)"; "Paul's answers to Q-FA-01-10 and 11"; "Factions: FA-01a vassalage follow-ups as built".

**A5.4 CHANGES: the phase status paragraph.** The doc reads: "Every stage is merged, at generator 0.33.0 and schema 15. ... Next comes the factions stage, a stage of its own between phases P5 and P6: it founds the guilds, the knightly orders and the faiths of section 9, and holds vassalage as a sub-stage. Then comes phase P6." Proposed:
> Every stage is merged, at generator 0.33.0 and schema 15, and Paul approved phase P5 on December 1, 2026. The factions stage followed (vassalage, faiths, the six guilds, knightly orders and a closing stage, with short follow-ups), and Paul approved it on December 9 at generator 0.42.0. Phase P6 began with roads, passes and the sea, the last stage that changes history; everything after it is derived from the finished history.

- Decided by: Paul, 2026-12-01 (P5 approved), 2026-12-09 (factions approved), 2026-12-09 (Q-P6-00-1).
- From: "P5 approved (Paul, 2026-12-01)"; "Factions stage approved"; "P6 overview".

**A5.5 NEW: what the factions stage settled.** A new block after "What the later P5 stages settled":

> **What the factions stage settled** (Paul's decisions of December 1 to 9, 2026)
>
> - **Faiths in history.** A realm's open faith is its religion. A following forbidden by a realm is a cult; a cult put down may go under in up to two of that realm's towns as a hidden cult, recorded by year, as well as at a sanctum in the wild. A realm that has long held its religion, and whose god's regard has soured, may forsake it for another following already present. Followings spread along trade, alliance and vassal bonds, and a vassal often takes its overlord's faith, which is ordinary background rather than a rare happening. A hidden cult may be uncovered: its faithful leave the town for their following's open sanctum in the region, found a refuge in the wilds that lasts while the following does, or scatter, and the god's regard for the realm falls. The world file keeps every following as a cult; only the words in play tell them apart.
> - **Guilds in history.** Every world founds six guilds; where one side has no people, renegades of the other side found its guilds. The company of arms and the war band are founded by a general or by a hero who has slain a monster; the college and the coven by a caster; the thieves by a claimant in exile or another exile; the assassins by an exile, a Forsworn hero, a Butcher or a figure exiled by a dark deed. Where no recorded figure fits, a founder of record is created, and the founding cites a recent occasion where there is one. Each guild is founded in its own window, opening between a fifth and a third of history and closing between two thirds and four fifths, so guilds are old by the present. Chapters spread by growth, along trade, alliance and vassal links, by word and to courts. Guilds never end and change no other rule of history. A realm may rarely drive a guild out; it is barred for 300 years and may then return. A guild that loses its mother house moves it. At the end of history every standing capital holds its side's two guilds and the thieves and assassins, unless it drove one out within the bar; the hidden guilds are there too, and finding them is the player's work.
> - **Knightly orders in history.** An order's charge is also its oath: a border (after a great war), a pass (after a battle won there), a god (a holy order), a sealed horror, a relic or regalia, or the hunt (founded only by the hero or champion who slew a monster). Every founder is a recorded figure: a ruler, a hero or a god's champion. Orders are founded between a fifth and four fifths of history, and a people that awakens after that window gets a window of its own, so humans and orcs found orders too; goblins and orcs found sworn bands, and an order may be sworn to an evil god. Every world has at least one order, at most two serve a realm at once, and at most twelve are founded in a world. A holy order opens chapters in realms of its god's faith. When a master dies, the realm's champion or hero may take up the mastery.
> - **Orders in battle.** An order serving one of two warring realms, near its own seat and holding it, makes its realm likelier to win a battle there (about 55% at even odds). Only who wins changes; an order does not defend its seat in a siege, an ally's orders stay home, and a hunt order fights only at its own seat. The chronicle names an order at a battle only when it turned the day or fought at its seat.
> - **An order's fate.** A seat taken is rebuilt in a free town or lost. When its realm falls an order follows a host into exile, keeps watch over a site, a relic or a pass, or is disbanded.
> - **The evil gods** act in most worlds but not all: at least four default worlds in five, and nearly every world under "meddling". A world whose evil gods stay silent is a fair variation.

- Decided by: Paul, 2026-12-01 (Q-FA-00-1 to 3), 2026-12-03 and 2026-12-04 (Q-FA-02-1 to 5), 2026-12-04 to 2026-12-06 (Q-FA-03-1 to 9, Q-FA-03a-2), 2026-12-07 (Q-FA-04-1 to 8), 2026-12-08 (Q-FA-04a-1 to 4), 2026-12-09 (Q-FA-04a-5, -6, Q-FA-05-1). The guild return after the bar, the founding occasion and the order's chapters and fates are as built (lead readings, accepted with the stage on 2026-12-09).
- From: "Factions: the FA-00 overview's readings"; "Factions: Paul's answers to Q-FA-02-1 to 4"; "Factions: FA-02 faiths as built"; "Factions: Paul's answers to Q-FA-03-1 to 7"; "Factions: FA-03 the six guilds as built"; "Factions: FA-03a guild follow-ups as built"; "Schema 19: knightly orders (FA-04)"; "Factions: FA-04a orders in battle"; "Factions: FA-05 stage close".

**A5.6 CHANGES: who founds the martial guilds.** The doc reads: "each by a recorded figure where one fits (a great general for the company of arms, a noted caster for the college)". Proposed: "each by a recorded figure where one fits (a great general or a monster-slaying hero for the company of arms, a noted caster for the college)".
- Decided by: Paul, 2026-12-06 (Q-FA-03-8: heroes found guilds "to better connect them into the story of the world").
- From: "Factions: FA-03a guild follow-ups as built".

**A5.7 CHANGES: rare happenings.** The doc's bullet ends: "A last refuge held, a realm ended by the deep and a race with no living realm may stay very rare." Proposed addition:
> A vassal freed by its overlord's fall may also stay very rare. A vassal taking its overlord's faith and a guild moving its mother house are ordinary background and not counted as rare.

- Decided by: Paul, 2026-12-02 (Q-FA-01-11, freed-by-fall decided at the census) and 2026-12-04 (Q-FA-02-5, faith to overlord); house moves out of the census is a lead reading (FA-03); freed-by-fall accepted by name at FA-05 (lead reading).
- From: "Paul's answers to Q-FA-01-10 and 11"; "Factions: FA-02 faiths as built"; "Factions: FA-03 the six guilds as built"; "Factions: FA-05 stage close".

**A5.8 NEW: more ready quest hooks** (borderline). Add to the list of ready hooks in "From history to play":
> ... a guild driven out of a realm and wanting back in, or working there in secret; an order in exile, one keeping watch over a ruin, relic or pass, and a disbanded order; a hidden cult in a town, and the refuge of an uncovered cult; a road given up, with its broken bridges.

- Decided by: Paul, 2026-12-04 (Q-FA-03-5: "I like it as a quest hook"), 2026-12-07 (Q-FA-04-2: a disbanded order as a quest hook, as recommended); the rest is a lead reading.
- From: "Factions: Paul's answers to Q-FA-03-1 to 7"; "Schema 19: knightly orders (FA-04)"; "Factions: FA-02 faiths as built".

ALREADY IN: vassalage in the factions stage; a bloc of allies and vassals held to the runaway bound; guilds founded in history and nothing back-dated; a ruler corrupted through a faith and settlements ceded made more frequent (both met at FA-02 and FA-05); the rarity targets (the median per world reached 23.5).

### 6. World database

**A6.1 CHANGES: schema versions.** The table ends at version 15, and the doc reads: "Since version 15 the generator has reached 0.33.0 with the schema unchanged." Proposed rows and sentence:

> | 16 | 0.34.0 | Vassalage: vassal as a kind of relation; no new tables |
> | 17 | 0.36.0 | Faiths: hidden worship in a town as a kind of relation, by year; no new tables |
> | 18 | 0.37.0 | Guilds: guild\_kind; faction gains a subkind; guild houses as a kind of site; founders as a figure role; chapters as a kind of relation |
> | 19 | 0.39.0 | Knightly orders: orders as a faction kind, with their charge as subkind, exile, watch and disbanding; order seats as a kind of site; sworn and serves as kinds of relation; no new tables |
> | 20 | 0.40.0 | Mountain height: one stored height unit means 4 cm above sea level and 10 cm below; stored values unchanged |
> | 21 | 0.44.0 | Roads in history: harbours as a kind of site; road and sea route as kinds of relation; no new tables |
> | 22 | 0.45.0 | The road network: road, every road, pass road, trail and sea route as a chain of cells, derived after history |
>
> Since version 22 the generator has reached 0.45.0.

And in "The target table against the build": add `guild_kind` to **Added**, and to `faction`: "kind 1 is a following (cult), 2 a guild, 3 an order, with a subkind".
- Decided by: each stage's approved spec (hard rule 7); stages approved by Paul with the factions stage (2026-12-09) and P6-02 and P6-03 by their questions (2026-12-09 to 2026-12-13).
- From: "Vassalage as built"; "Factions: FA-02 faiths as built"; "Factions: FA-03 the six guilds as built"; "Schema 19: knightly orders (FA-04)"; "Mountain height at 0.4 (P1-07)"; "P6-02 roads, passes and the sea"; "P6-03 Road network as built".

**A6.2 CHANGES: the `road` table.** The target table reads: "`road` | Road and trail polylines between settlements | `id`, `kind`, `points`". Proposed:
> `road` | Roads, pass roads, trails and sea routes between settlements, derived after history | `id`, `kind`, `width`, the two ends, builder, years built and ended, `points`

And add under Rules:
> Roads are stored as chains of 16 m cells, smoothed in derivation; the runtime may smooth them further.

- Decided by: lead (spec P6-03 r2, as built); Paul's answers on the network, 2026-12-12 and 2026-12-13.
- From: "P6-03 Road network as built".

**A6.3 CHANGES: P6's readings of the schema.** The doc reads: "`site_id` joins it with the sites in phase P6" and "Coordinates are integer world-map cells." Proposed:
> Events are joined to the sites derived from them by a join table written in derivation, so the history tables are not rewritten. A spellbook holds the id of the book history wrote until spells exist. A quest hook's giver is an entity of the world file (a realm, settlement, faction or living figure), and the runtime picks the person. A land mark's extent is a centre cell and a radius in cells, or a whole region. A buried artifact gets its place from a derived grave site. Site plans are the one exception to whole cells: they use integer plan units (one metre for now) from an anchor cell.

- Decided by: Paul, 2026-12-09 (Q-P6-00-4 spellbooks, Q-P6-00-5 givers); the join table, plan units, land mark extent and grave site are lead readings of the P6-00 spec ("readings 2 to 8 stand as the specs' readings").
- From: "P6 overview".

### 7. Runtime world realization

**A7.1 NEW: how roads run on the ground.** Add under Wilderness, after the sentence on carving roads:
> A road never crosses the sea; where a straight line would, it runs along the land behind the beach. Roads are organic: they bend round hills and lakes, and a typical road is 1.1 to 1.3 times the straight distance. In rough and mountain ground they jog and climb by switchbacks, above all on the way up to the dwarven holds; that is character, not a flaw. A road crosses only land its builder or the builder's allies held when it was built, not a vassal's or overlord's; where it would run beside an earlier road it joins it instead. A bridge crosses at most about 2.5 km of lake or sea, and only where the two towns have no land route at all, never as a shortcut. Neighbouring settlements that stood together and that no road joins get a trail. Roads given up in history stay as old roads; the 3D world shows them broken down, with their bridges in ruins.

- Decided by: Paul, 2026-12-11 (Q-P6-02-6: no road over water, roads bend), 2026-12-12 (Q-P6-03-1 to 8: colour, trails shown, old roads, realm and allied land, winding, long bridges, bridges not as shortcuts, vassal land not counted), 2026-12-13 (Q-P6-03-9 joining roads, L-N9; Q-P6-03-10, jogs and switchbacks wanted).
- From: "P6-03 road geometry: no road over water, roads bend with the land"; "P6-03 roads: Paul's answers"; "P6-03 Road network as built".

**A7.2 CHANGES: what the character can walk.** The doc reads: "Some high ground is too steep to walk, by design." Proposed addition:
> The world file's walkable-ground layer serves history and keeps its cells; since the mountains were lowered it marks ground up to a true slope of about 16°. The runtime decides what the character can walk from the true slope of the ground it draws.

- Decided by: Paul, 2026-12-07 (Q-P1-07-2).
- From: "Mountain height at 0.4 (P1-07)".

**A7.3 NEW: what generated props can cover** (proposal; not confirmed). Add to "Generated assets":
> A first test of AI-generated props showed that simple wooden and metal furnishings of a tavern, home or smithy can be generated; glass, ceramics, thin round vessels and complex mechanisms need sourced or hand-made models for now. A sourced CC0 building kit is raw material only, too heavy and plain as shipped.

- Decided by: not found (proposal of the asset generation test report; Paul's own judgement of the ten held props is still to come). Paul's remark on the kit ("a bit plain but fine as a starter") is recorded.
- From: "Asset generation test: findings for the design conversation (2026-12-02)".

**A7.4 NEW: lessons of the 3D track for the game's runtime** (borderline; not confirmed).
> Guidance for the runtime, from the 3D preview: what the ground is (rock, scree, soil) and what is drawn on it (litter, snow edges) are kept as separate layers, so placement reads the first and decoration the second; walking and placement read the ground as drawn, with the same triangulation; each model's ground line is written once in asset preparation; plants give way to boulders; placement rules keep their own frame and take true slopes explicitly where the character needs them.

- Decided by: not found (viewer engineer's proposals).
- From: "V3D-11 headset feedback 1"; "V3D-11 headset feedback 3"; "V3D-13 r15"; "V3D-13 r16".

ALREADY IN: ground under every place, road and path that ever existed is levelled so it does not change with the year; roads that once served ruined places as land marks; rocks and cliffs generated in code (the placed rock of V3D-13 uses code-made meshes with four CC0 rock materials, Q-V3D-13-4, approved 2026-12-12); trees cleared in towns and towns following the terrain as P6 site plans.

### 8. Flat screen and VR

**A8.1 NEW: choose VR at start-up** (not confirmed). After "Mode is chosen at startup":
> The choice is made when the engine starts (a command-line flag or a project setting), not later from the game's own code, since the engine cannot tell "VR not asked for" from "VR asked for and failed" afterwards.

- Decided by: not found (viewer engineer's proposal).
- From: "3D terrain V3D-11: the VR viewer as built".

ALREADY IN: 90 Hz in VR on the development machine; the VR budget; Paul flew the 2048 and 1024 worlds in the headset (V3D-13 approved 2026-12-12).

### 9. RPG systems

**A9.1 CHANGES: guilds.** The doc reads: "Four guilds cut across realms, and the player can join them." and "**Chapters.** A realm's capital has all four." Proposed:
> Six guilds of four kinds cut across realms, and the player can join them. ...
>
> **Chapters.** At the present day every standing capital holds the two guilds of its side and the thieves and the assassins, unless it drove one of them out in the last 300 years. Other settlements have some or none by size. A guild's reach follows trade, alliance and vassal links, so its map is explained by the world's past. A guild may have been driven from a realm and be barred from it, or have come back.

And to "Two systems" add: "In a world where one side has no people, that side's guilds were founded by renegades of the other side."
- Decided by: Paul, 2026-12-01 (Q-FA-00-3), 2026-12-04 (Q-FA-03-1, -5), 2026-12-06 (Q-FA-03a-2).
- From: "Factions: the FA-00 overview's readings"; "Factions: Paul's answers to Q-FA-03-1 to 7"; "Factions: FA-03a guild follow-ups as built".

**A9.2 CHANGES: knightly orders.** The doc reads: "**Founded in history** by a ruler or a recorded hero, usually after a great war or to guard something: a pass, a border, a holy place." Proposed:
> **Founded in history** by a ruler, a recorded hero or a god's champion, for one of six charges that are also its oath: a border, a pass, a god, a sealed horror, a relic, or the hunt of monsters. Every people founds orders, and every world has at least one. An order strengthens the realm it serves in battle near its own seat.

- Decided by: Paul, 2026-12-07 (Q-FA-04-1, -3, -4), 2026-12-09 (Q-FA-04a-5, -6).
- From: "Schema 19: knightly orders (FA-04)"; "Factions: FA-04a orders in battle"; "Factions: FA-05 stage close".

**A9.3 CHANGES: cults.** The doc reads: "In play a following taken up as a realm's faith is a religion, and one in hiding at a sanctum is a cult". Proposed:
> In play a following taken up as a realm's faith is a religion, and one in hiding, in a town of a realm that forbids it or at a sanctum in the wild, is a cult. A realm may have changed its religion in history. The faithful of an uncovered cult may live on at a refuge in the wilds.

- Decided by: Paul, 2026-12-01 (Q-FA-00-2), 2026-12-03 (Q-FA-02-1 to 4).
- From: "Factions: Paul's answers to Q-FA-02-1 to 4"; "Factions: FA-02 faiths as built".

ALREADY IN: the world file keeps every following as a cult (Q-FA-00-1); orders outliving their realm; each people's own form of order; membership of one guild, one order and one faith.

### 12. Open questions

**A12.1 CHANGES: decided items and the open list.** Add as decided:
> - [x] **Vassalage.** Decided and built in the factions stage (one level; section 5).
> - [x] **Mountain height.** Decided: land at 40% of its former height, the height rules scaled with it.
> - [x] **Roads in history.** Decided: roads, passes and sea routes are built in history; no sea battles for now, to be added if their absence is felt.
> - [x] **Knightly orders in battle.** Decided: an order helps its realm win near its own seat.

And add to "Still open": the default world size (Part B4); islands beyond bridge range (Part B5). The four items left open on 2026-12-01 stay (WOODLAND, headset figures, large art files, recorded rulers; see Parts B and C).
- Decided by: as in A4.1, A5.2, A5.3, A5.5.

### 13. World generator prototype: phases and agent roles

**A13.1 CHANGES: status.** The doc reads: "Status on December 1, 2026: P0 through P4 are complete. ... Every stage of P5 is merged through the dark deed, at generator 0.33.0 and schema 15, and awaits Paul's review. Next come the factions stage (guilds, knightly orders, faiths and vassalage) and then P6. The 3D terrain track has merged its stages V3D-01 to V3D-10." Proposed:
> Status on December 13, 2026: P0 through P5 and the factions stage are complete. Paul approved P5 on December 1 and the factions stage on December 9 (generator 0.42.0). P6 is under way: its carried follow-ups, roads, passes and the sea (the last stage that changes history) and the road network are merged, at generator 0.45.0 and schema 22. The 3D terrain track has merged V3D-01 to V3D-13 (to mountains); next is atmosphere.

And the track paragraph: "Stages V3D-01 to V3D-10 are merged; the headset stage is next." becomes "Stages V3D-01 to V3D-13 are merged, among them the VR viewer, water and mountains; atmosphere (sky, day and night, wind, weather) is next."
- From: "Factions stage approved"; "P6-02 roads, passes and the sea"; "P6-03 Road network as built"; README status.

**A13.2 CHANGES: the P6 row and P6's plan.** The P6 row's "Depends on" reads "P4, P5". Proposed: "P4, P5, Factions". Add below the table:
> P6 runs in ten stages: carried follow-ups; roads, passes and the sea; the road network; sites and dungeon records; land marks; spellbooks; quest hooks; settlement plans; site plans; phase close. Paul takes a short look after the roads stage and reviews the phase after its close. P6 adds at most about 14 s of processor time to a default world (interim).

- Decided by: Paul, 2026-12-09 (Q-P6-00-6 review points); the dependency, stage list and budget are lead readings of the P6-00 spec.
- From: "P6 overview".

**A13.3 CHANGES: the merge gate.** The doc reads: "**Merge gate.** Tests pass on every preset, golden hashes are recorded, the determinism audit passes, and images or a report are attached." and "5. The validation specialist builds all presets, runs the tests and a seed sweep, and records the golden hashes." Proposed:
> **Merge gate, two levels.** Every stage: the full tests on one release build and the sanitizer build, the stage's own tests on the other Linux builds, the cross-compiler world hashes, a reduced set of CI jobs (both Linux release builds, Windows release and the viewer on Linux), the determinism audit, and images or a report for any change of output. At the end of each phase, before Paul's review: every build including the Windows debug build, the slow tests, the viewer checks and the full CI; a fault found only there is traced back through the phase's stages.

- Decided by: Paul, 2026-12-13, from P6-04 on (proposals entry "Merge gate in two levels"; `CLAUDE.md`, "Merge gate"). Reason given there: across about 40 stages the debug builds found one generator defect, the sanitizer none, and Windows debug one compile failure and many timeouts.

ALREADY IN: the factions row and its exit check; Paul's review at the end of each phase; models per agent role.

---

## Part B: decisions still open

**B1. The WOODLAND author's confirmation** (Q-V3D-08-11; carried from 2026-12-01). Still the one open row of the questions file. Paul will ask the author; wanted before a public release.

**B2. Where large art files live** (carried). About 255 MB of art is vendored, plus four rock materials since V3D-13, in a synced checkout. No entry in the range moves it.

**B3. Recorded rulers per realm** (carried, digest C4). The fresh measurement exists: over 2,274 realms at 0.33.0 the median is 3.5, the quartiles 2 and 6; 54% of realms have three to eight, 28% one or two, 17% more than eight. The lead recommends no change to "typically three to eight". No decision found.

**B4. Should 2048 become the default world size?** Paul's question, raised at the V3D-13 review (Q-V3D-13-7; no recommendation yet). Relevant facts: the design's reference size for history is 1024; at 2048 the headset frame time sits at the budget (p99 11.1 ms of 11.1), though the bench says GPU sharing caused most of it; a 2048 picture takes about three minutes to load; history was tuned and judged at 1024.

**B5. Islands beyond bridge range.** A town more than 2.5 km offshore whose recorded road cannot be drawn keeps its road undrawn and counted, since history is closed and can no longer give it a harbour and sea lane. Paul's answer assumes a harbour and lane; the open design note asks whether that is acceptable or needs a change in history. No bridge over the sea occurs in 205 worlds.

**B6. Exiles of an uncovered cult acting against the realm.** Paul's idea in Q-FA-02-3 ("enemies of the town/realm living in hiding in the wilderness"). Built only as a refuge; the action was offered to FA-05 or P6's quest hooks. Not found among FA-05's fixes; no decision found.

**B7. A geology field owned by the generator.** The viewer computes rock districts from the seed alone; the viewer engineer proposes a stored layer of rock character per district in P6 derivation, which would also steer ruins, caves, mines and a region's stone. No decision found.

**B8. Generated props.** Paul's own judgement and the headset check of the ten held props are still to come, and the proposed next tests (better concept step, a baker without the research licence, a building generator over the kit, interiors, characters) are not scheduled.

**B9. Headset figures** (Q-V3D-10-2; carried). See Part C1.

**B10. Noble houses** wait for a decision on families (Q-FA-00-5); long-standing, not urgent.

---

## Part C: where the design doc and the build disagree

**C1. Headset resolution.** Section 12 reads: "Until then 90 Hz at 2064 by 2208 stands." The viewer engineer measured that SteamVR asks 2368 by 2536 per eye on the Quest 3, and the `vr` quality level renders at a scale of 0.87 so the budget measured on the proxy holds. Q-V3D-10-2 still lists the figures as to come. Nobody has ruled which figure the design states.

**C2. Rarity: fewest items in a world.** Section 5 reads: "no world has fewer than 5 rare items". The FA-05 census at 0.42.0 found a world with 4 (every other target met: median 23.5, 4.0% of worlds under 8). Reported as a miss, not tuned, carried to P6; nobody has ruled.

**C3. Blocs above seven tenths.** Section 5 reads: "a bloc above seven tenths sheds its smallest ally." The lead's FA-05 reading (spec 4.1): a bloc may grow past seven tenths by conquest after it formed, and since vassals count in a bloc and only allies are shed, one 512 world reached 726 per mille; the hard bound of 800 holds in all 478 worlds. Either the doc adds "a bloc may still grow by conquest, never past four fifths", or the rule is tightened. Lead reading only.

---

## Part D: left out on purpose

59 entries were read. Entries whose design-level content Part A or B carries are not repeated; the rest stay in the specs and reviews.

**Records (4 entries):** the digest applied, P5 approved, P5 exit check (its retired kinds 4, 12 and 19 and the per-race subsystem shares, which the lead read as character), factions approved. Carried: status (A5.4, A13.1), rulers (B3).

**Factions (13 entries).** Left out:
- event kind ids, stream counts, report format versions, page counts;
- calibrated tuning values (tribute rates, drive and return rates, uncover and convert rates, battle terms 108, 95, 67 and 270 per mille, founding windows per guild);
- restated targets (betrayals 20%, vassal calls 45%, soft bloc bounds 620 then 700, martial founders 65%, caster founders 50%, occasions 50%, hero founders of orders 18%, holds lost per world 8);
- lead rulings L-V1 to 16, L-A1 to 6, L-F1 to 4, L-G1 to 10, R-g7 to 9, L-O1 to 10, L-B1 to 4, L-C1 to 6, except where Part A names them;
- the test decision Q-FA-03-T (older tests on guild-on worlds) and the L-O10 pantheon ordering fix;
- world critic notes and audit advisories carried to P6 (wording, summaries, repeated lines);
- the evil gods' slow drift to exactly 80.0%, to be traced.

**Mountain height (5 entries).** Left out: the viewer's `--relief` option and its history, golden re-recording rules L-M1 and L-M2, height column names.

**P6 (8 entries).** Left out: P6-01's lead rulings L-1 to L-4 (a report note, a fixture citation, battle sentence clauses, reader behaviour); P6-02's L-R7 to L-R16 (budget accounting, reader checks, sentence punctuation, summary pins, glyph placement); the tuning kind `derive`, world report v4, road target RN5, cross-compiler cases; road colours and trail display in the 2D viewer (Q-P6-03-1, -2); known road flaws carried (straight coast legs, braids near junctions, roads hugging borders, faint roads on warm realm colours).

**Asset test (2 entries).** Left out: model names, memory and time figures, triangle and texture budgets, the other tools' licences (RMBG-2.0 replaced, Hunyuan3D's regional exclusions).

**3D track (27 entries).** Left out:
- engine friction (Terrain3D shader text patches and their anchors, the two-texture limit per vertex, MultiMesh instance channels and ordering, visibility ranges measured to box centres, GLSL in C++ strings, global shader uniforms, single-precision derivatives);
- six rounds of rock fissures, four of placed rock, ground relief normals, steep projections and the dead-tree LOD fix;
- bench method (trace poses, GPU noise on a shared laptop), far card brightness, pools and canyon ends, the bank-sheet decision (carve a bed; Paul, water r21, 2026-12-12);
- viewer-only tree line, snow line, leaf litter and mountain floors;
- upstream requests to Terrain3D and debugging aids.
Carried: VR at start-up (A8.1), runtime lessons (A7.4), headset resolution (C1), geology field (B7), 2048 frame cost (B4).

Note for the lead: the entry "Factions: Paul's answers to Q-FA-03-1 to 7" holds a stray `PLACEHOLDER-` before its last bullet, and the entry "P6-03 roads: Paul's answers" sits at the top of `proposals.md` instead of the bottom.
