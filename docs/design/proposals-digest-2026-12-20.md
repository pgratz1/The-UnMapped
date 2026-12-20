# Third addendum to the digest of 2026-12-13, for the design conversation

Prepared 2026-12-20 by the build's lead. It covers the entries of `docs/design/proposals.md` filed after `proposals-digest-2026-12-15.md`: placed chronicles and books, P6-06 spellbooks, P6-06a ferries and mark sizes, P6-07 quest hooks and chronicles, P6-07b the findable floor, the creatures of place and new named monsters, P6-07a rock character, the settlement plans of P6-08, P6-08b and P6-08c with Paul's answers, the faerie veil, WOODLAND, mines and underground realms, gods as constellations, and the design-level proposals of the 3D track's V3D-14 and V3D-15. It also brings the table of schema versions in section 6 up to version 32, as the entry "Both digests applied" (2026-12-16) asked. Read against `design.md` as it stands on `main` at commit 29f7b27a.

Several decisions of the period are already in that text and need nothing: "No boring worlds" (section 5), placed chronicles and ordinary books (section 5, "Lore"), ferry crossings (sections 7 and 12), the size of a mark by its event (section 7), the WOODLAND author's confirmation and its textures (section 12), the 1024 default size (section 12), settlement footprints of about 100, 200 and 300 m (section 7) and the stored rock character (sections 12 and 13).

Tags as in the last digests: NEW (the doc is silent: add), CHANGES (the doc says otherwise: replace), "Lead reading" (the lead ruled; Paul has not confirmed it by name), "(borderline)" (may be too detailed).

## Part A: changes for the design doc

### 4. World generation, "Peoples, beasts and monsters"

**A4.1 NEW: creatures of place.** After the roster table:
> Beyond the roster, the world holds mythical and magical creatures, each tied to the thing that explains why it is there: ghouls, barrow-wights and carrion birds grown too large on old battlefields and barrows; twisted trees that walk and beasts warped by the blight on corrupted land; tree-guardians, unicorns, a white stag and will-o'-the-wisps in old forests, faerie ones above all; hydras, hags and the drowned dead in fens and marshes; griffins, rocs and stone-skinned basilisks on high mountains; water-horses and lake serpents in lakes, rivers and coasts; bound elementals, animated armour and failed experiments in abandoned towers; gargoyles and a guardian the god left behind in fallen temples and shrines; and creatures slowly changed by an evil relic where one lies. Not every creature is an enemy: a unicorn or a tree-guardian may be something the player is glad to find. They are placed after history, as dungeon inhabitants and wilderness dwellers, and change no history. A few new named monsters (candidates: hydra, griffin, hag, lake serpent) act in history as dragons do: they raid, hoard and are slain by heroes.

- Decided by: Paul, 2026-12-17 ("we'll need more variety than that ... in places where it makes sense"; "These sound great, I agree with your recommendations"). The list is the lead's starting point for the spec, agreed by Paul.

**A4.2 NEW: hill dwarves and mountain dwarves.** Beside the dwarves' description (and see A7.4):
> Most dwarves live in holds carved out of the mountains that show only a gate. Hill dwarves, about a quarter of dwarven holds and towns, build a walled court above ground with their halls below it.

- Decided by: Paul, 2026-12-19 (Q-P6-08c-1 to 3). That the two are plan forms of one dwarven culture, not two cultures, is a lead reading (see A12.1).

### 5. History simulation, "From history to play"

**A5.1 CHANGES: what a dungeon holds.** The doc says: "A dungeon may also be empty: an empty ruined town is a fair dungeon." Replace with:
> A dungeon may also be empty: an empty ruined town is a fair dungeon. But every world holds at least four relics or lesser magic items in its dungeons (caches and books do not count). Where chance leaves fewer, the missing ones are added in dungeons a quest hook points at, and an empty dungeon that gets one is guarded by beasts of its region, not by more undead. History does not change for it.

- Decided by: Paul, 2026-12-16 ("Yes please go ahead"; settles Q-P6-04a-7).

**A5.2 NEW (borderline): quest hooks, their floor and their limits.** At the end of "Quest hooks":
> Every world has at least ten hooks of at least four kinds. A realm does not ask the player to recover an evil relic it cast out itself, one fallen town does not give several near-identical hooks, and no one faction fills the list.

- Decided by: Paul, 2026-12-16, for the limits (with the floor of A5.1). The ten-of-four floor is a lead reading from the P6-07 spec.

### 6. World database

**A6.1 CHANGES: target table rows.** Three rows change and two are added:
- `spellbook` (the doc says "Where copies of each spell can be found | id, spell\_id, site\_id, settlement\_id, author\_figure\_id"): "Where each copy of a book history wrote lies, and how it got there | id, book, place, state, site, settlement, from\_site, event". Every book has at least one copy.
- `quest_hook` (the doc says `id`, `template`, `giver_id`, `target_type`, `target_id`, `params`): `id`, `template`, `giver_type`, `giver_id`, `target_type`, `target_id`, its place (site, settlement, region, cell), `year`, `event`, with parameters as rows of a child table and the templates in a table of their own.
- NEW row `chronicle`: "Placed chronicles: a realm's annals or an order's roll of battles, where each lies | id, kind, subject, years covered, state, site, settlement, event".
- NEW row `site_plan` with `plan_part`: "The stored plan of every settlement that ever stood, as outlines in metres from its anchor cell, with the kit of its builders | settlement, kit, year, centre, radius, walls, ruin, stone, form, veil distances, layout\_seed; parts as blobs".
- NEW row `rock_district`: "Rock character per district, with a layer of district ids | id, character, rock type, density, joint direction".

- Decided by: the schema entries 26, 28, 29 and 30 to 32 as built (hard rule 7). The column lists are (borderline).

**A6.2 NEW: schema versions 23 to 32.** Add to the table:

| Version | Generator | Adds |
| --- | --- | --- |
| 23 | 0.46.0 | Sites and dungeon records: derived\_site (battlefields, barrows, tombs, graves, ruins), site\_layout, dungeon and event\_site, derived after history |
| 24 | 0.47.0 | Land marks: land\_mark, with kind, place, radius or whole region, year, causing event and strength |
| 25 | 0.48.0 | Dungeon prizes: dungeon\_prize; lesser items and caches as goals, beasts and drawn monster kinds as inhabitants; dens as a kind of derived site |
| 26 | 0.49.0 | Spellbooks: spellbook, one row per copy of a book history wrote |
| 27 | 0.50.0 | Ferry roads as a kind of road trace; no new tables |
| 28 | 0.51.0 | Quest hooks and placed chronicles: quest\_template, quest\_template\_param, chronicle, quest\_hook and quest\_hook\_param |
| 29 | 0.53.0 | Rock character: rock\_district, with a layer of district ids |
| 30 | 0.54.0 | Settlement plans: plan\_kit, site\_plan and plan\_part |
| 31 | 0.55.0 | Town plans on their streets: plan\_kit gains house lots, civic buildings and tunnels; tunnels and lot rows as kinds of plan part; no new tables |
| 32 | 0.56.0 | Kit character: site\_plan gains the hold form, the two veil distances and the sliver outcome; new plot uses for dwellings, great buildings, governing houses, guild halls and shops; no new tables |

- Decided by: the "Schema NN ... as built" entries and the merge records (hard rule 7).

**A6.3 CHANGES: history reopened once more.** The doc says: "Version 21 is the last that changes history. Later versions add tables derived from the finished history." Replace with:
> Versions 22 to 32 add only tables derived from the finished history. History is reopened once more at the end of phase P6, for the new named monsters of section 4, and every world changes then.

- Decided by: Paul, 2026-12-17 (P6-09a "reopens history, which P6-02 had closed").

**A6.4 CHANGES: the build against the target, at schema 32.** The heading "The target table against the build, at schema 22" becomes "at schema 32". In its list:
- "Added" gains: the derived tables `derived_site`, `site_layout`, `dungeon`, `dungeon_prize`, `event_site`, `land_mark`, `quest_template`, `chronicle`, `rock_district`, `plan_kit`, `site_plan` and `plan_part`.
- The doc says "**Waiting:** `spell` and `spellbook`. Spell invention is deferred, and phase P6 places spellbooks from the books history wrote." Replace with: "**Waiting:** `spell`. Spell invention is deferred; `spellbook` places the books history wrote."

- Decided by: as A6.2.

**A6.5 NEW (borderline): how derivation reads the schema.** Add to that paragraph:
> A quest hook stores its place, year and event, so the runtime replays nothing. A settlement plan is centred where its plan says, which may lie up to a few hundred metres from the settlement's cell, and any reader that levels ground under a town follows the plan.

- Lead reading, from the P6-07 and P6-08c specs as built.

### 7. Runtime world realization

**A7.1 NEW (borderline): building stone.** In "Biome sets material":
> A town's building stone is the rock of the district it stands in.

- Lead reading (P6-08 reading P-4), on Paul's decision of 2026-12-15 that plans read the rock layer for building stone.

**A7.2 CHANGES: site plans as stored.** The doc says: "**Site plans at world creation**, in phase P6: footprint, walls, gates, districts and roads, stored in the world file so they are identical on every machine." Replace with:
> **Site plans at world creation**, in phase P6: footprint, walls, gates, streets, districts, landmark and civic plots and rows of house lots, stored in the world file per settlement as outlines in metres, so they are identical on every machine. Each people builds by its own kit, and the 3D world builds the town from its plan and `layout_seed`.

- Decided by: Paul, 2026-12-17 and 2026-12-18 (Q-P6-08-1 to 4, Q-P6-08b-1 to 4).

**A7.3 CHANGES: cities and villages.** The doc says: "A settlement clears the trees within it and thins them around it, and nothing is built in water." Replace that sentence, and add after the bullet:
> A settlement clears the trees within it and thins them around it; faeries alone fell no trees inside their settlements. Nothing is built in water, but a town may span a river as organically as the ground allows: it grows over both banks and a bridge stands where a street crosses. Lakes and the sea stop a town.
>
> - Every town is governed and lives by trade, whatever history recorded. A city or hold has a great building of its people (humans a keep, dwarves a great hall, elves a high house, faeries a moot tree, goblins a great burrow, orcs a chieftain's hall), and a town a governing house (a reeve's hall, a thane's hall, a warden's house, an elder's bower, a boss's den, a war chief's lodge), a guild or two of its own and shops along its main street and square; a city has more of both. Every village, town and city has a square and the civic buildings of its people (market, hall, inn, well, smithy, granary, wayshrine, in each people's order): one for a village, three for a town, five for a city. A landmark from history (a realm's seat, a cult's temple, a chapter of one of the six great guilds) is an addition to this fabric, not the whole of it.
> - Roads never run through buildings. Every building plot fronts a street or the square, and the seat, temples and guild houses front a main street or the square. House lots are stored as rows along the streets, each people with its own lot size; the buildings themselves are made at runtime.
> - No plan is a sliver: a town with too little room for its square and civic buildings moves a short way, joined to its old gate by a street, or takes steeper ground.

- Decided by: Paul, 2026-12-17 (rivers, faerie trees), 2026-12-18 ("roads can't go through buildings and important buildings shouldn't be back away from the roads") and 2026-12-19 (governed towns, guilds and shops, the great buildings). Lead readings: the names of the governing houses (data words), the local guilds being separate from the six (see A9.1), and the sliver rule.

**A7.4 CHANGES: dwarven holds and the races' forms.** The doc says: "dwarves build mostly underground with little showing above, faeries build small within living trees, goblins dig warrens". Replace with:
> dwarves build mostly underground: a mountain hold shows only its gate, and a hill hold, about a quarter of dwarven holds, a walled court above its halls, with tunnels from the gate court to the halls below; faeries build small within living trees, at about a third of a human town's area; goblins dig warrens, and every goblin town has a muster ring as its square

- Decided by: Paul, 2026-12-17 (a hold all underground but for its gate; faeries smaller) and 2026-12-19 (hill and mountain dwarves). No world is forced to have a hill hold (lead reading). The goblin square is from Q-P6-08b-1 to 4.

**A7.5 NEW: the faerie veil.** In "Cities and villages":
> Faerie towns are hidden from the player as they are from armies in history. From outside, a veiled town is only forest until the player is close to its edge; then it fades in. Those who are welcome see it from farther off. A fallen faerie town, or one held by another people, has no veil. The world file stores two distances per faerie town, seen at all and seen plainly; the fade and its signs are the runtime's. The world viewer shows everything.

- Decided by: Paul, 2026-12-17 ("maybe they can make them invisible until you are right on top of them?"; "Both faerie veil choices are fine"). Lead readings, open to Paul until the runtime takes them up: the starting distance of about 20 m; signs for an attentive player (a trail that gives out, lights between the trunks at dusk, music, a denser wood); the map shows a faerie town only once found; a gentle fade in VR that never places a building on the player; a quest that leads into a veiled town comes with a sign or a guide.

**A7.6 NEW: mines and the underground in three dimensions.** In "Style of built places" or "Dungeons":
> A mine belongs to its settlement and is entered from it; a dwarven mine is part of its hold. Dwarven and goblin places are thought of in three dimensions: their square is a great hall carved underground, with the governing and civic halls opening off it, their quarters lie in levels one below another, joined by stairs and shafts, and a mine's levels continue downward from the same structure. This belongs with the site plans and may come later.

- Decided by: Paul, 2026-12-19 ("I agree they should be attached to the holds"; "This can all come later but something to think about"). The form of levels, stairs and the carved hall is a lead reading for the site plans stage.

### 9. RPG systems, "Guilds"

**A9.1 NEW: local guilds.** After "Made by history":
> Besides the six guilds of history, towns have craft and trade guilds of their own, one or two in a town and more in a city. They are part of the town's fabric, not chapters of the six.

- Decided by: Paul, 2026-12-19 ("even small towns should have maybe a guild or two"; he confirmed the reading that local guilds are separate from the six: "I agree with that reading"). Whether the player can join a local guild is not decided.

### 12. Open questions

**A12.1 CHANGES: sub-peoples.** The doc says: "Still open for later: hill dwarves as a small optional stage after the mountain depths, and dark elves once geography has an underground." Replace with:
> Hill dwarves exist as a form of dwarven settlement (section 7), not yet as a culture of their own. Still open for later: hill dwarves as a culture, and dark elves once geography has an underground.

- Lead reading.

**A12.2 CHANGES: faeries in play.** The doc says: "Are faeries meetable everywhere or only at hidden sites?" Add after it:
> Their towns are veiled (section 7), so they are hard to find; how a faerie player sees the veil is part of this question.

- Lead reading.

**A12.3 NEW: land moods.** Open:
> **Land moods.** Should the world file record moods of the land (corrupted, enchanted, hallowed) as a fact by place and year, with a kind, a strength and focal places such as rings, groves and springs, so that the 3D world and the game read one source? Today the 3D preview derives corruption from history and a stand-in faerie mood from who holds the land, and hallowed ground has no source. (Milestone 2)

- From the 3D track (2026-12-12, 2026-12-16). Open for Paul.

**A12.4 NEW: blighted waste.** Open:
> **Blighted waste.** Is the history-only biome evil (corrupted) ground or only dead ground? The 3D preview treats it as corrupted for now. (Milestone 2)

- From the 3D track (2026-12-12). The other half of that proposal, weather and mood values in the biome files, is already decided ("Biome signatures as data").

**A12.5 NEW: clock, sky and weather.** Open:
> **Clock, sky and weather.** No latitude, day length, calendar, seasons or moon phases are defined, though schedules depend on the time of day; nor how a day's weather is drawn from the stored annual climate. Proposed: a world clock with a fixed latitude, weather as a pure function of world seed, place and game time so that a revisit shows the same weather, and an atmosphere share of the VR frame budget of about 1.5 ms. (Milestones 2 and 7)

- From the 3D track (2026-12-12). Open for Paul.

**A12.6 NEW: gods as constellations.** Open:
> **Gods as constellations.** Each god of the pantheon has a constellation in the night sky. The sky turns with the year, so each stands high in its own season, and while it does the god's people have its favour, day and night alike; cults and religions track it, and their quests may use it. The constellations would be generated from the seed and stored in the world file, so that the sky, the lore and the game agree. Still open: the calendar, which gods have a constellation, and what the favour is. (Milestone 7)

- Paul, 2026-12-19, from his daughter's idea: he likes it; not yet decided. The answers on season and visibility are his.

### 13. World generator prototype

**A13.1 CHANGES: phase P6 in stages.** The doc says: "P6 runs in ten stages: carried follow-ups; roads, passes and the sea; the road network; sites and dungeon records; land marks; spellbooks; quest hooks; settlement plans; site plans; phase close." Replace with:
> P6 runs in these stages: carried follow-ups; roads, passes and the sea; the road network; sites and dungeon records; land marks; dungeon prizes; spellbooks; ferries and mark sizes; quest hooks and placed chronicles; the findable floor; rock character; settlement plans, in three steps (the frame, towns on their streets, kit character and the faerie veil); creatures of place; site plans; new named monsters, which reopen history; phase close.

- Decided by: Paul, 2026-12-15 to 2026-12-19 (the follow-ups and new stages above). The names of the steps are the lead's.

## Part B: open, nothing to apply yet

- **Gods as constellations** (A12.6): the calendar (length of year, months or seasons, names), which gods have a constellation (each creator, or the whole pantheon), and what the favour is and whom it reaches. A stored sky is a schema change.
- **Land moods** (A12.3): whether the generator stores a mood layer or a table of mood sources, and with which kinds.
- **Blighted waste** (A12.4): evil ground or dead ground.
- **Clock, sky and weather** (A12.5): latitude, day length, seasons, the time scale, and the VR atmosphere share.
- **The faerie veil's details** (A7.5): the lead readings stand until the runtime work.

## Part C: notes that need no doc change

- **V3D-14, decided by Paul on 2026-12-20:** the mist over still water stays where nothing else draws the fog pass (Q-V3D-14-11), and plant shadows sway by default (Q-V3D-14-12). Viewer behaviour, already built.
- **Engine findings of V3D-14 and V3D-15 (viewer engineer), for the game's engineers, not the design:** the directional shadow fit crawls far from the origin (an engine patch or a floating origin, open for Paul before 2048 becomes a default); radiance redraws on every sky change, so a game clock needs a budgeted update rate; render quality setters belong at load time; volume effects integrate between world-fixed planes; precipitation and motes are keyed, world-anchored instances; shader displacement that matters for collision is defined once in C++; collision of new art comes from its drawn LOD 0, with the camera's near plane tied to the body's radius; the flat rig's movement and collision core is plain C++ and may serve the game's rigs; materials are warmed at open; a seated player in VR has a lower eye.
- **Viewer questions for Paul, tracked in the questions file:** the VR jump arc, snowfall weight, clear-sky cover, snow flake shapes, the position readout, the water's bank cost, the horizon blend, far shadows at low light, white water at dusk, and the bog plants' assets.
- **Rock character needs of the 3D track (2026-12-16):** met by the stored layer of P6-07a (character, rock type, density, joint direction per district and a district id per cell); the design text of sections 12 and 13 already covers it.
- **Spellbooks (Paul, 2026-12-15):** a sacked library's books go to the sackers' capital if it stands; no book is lost entirely; a world whose history wrote none has none placed; a caster's tomb holds the last book only. Detail below the design's level; the row of A6.1 carries the table.
- **Layout references** found by Paul are for method only, reimplemented in our integer C++ and never copied or linked (lead reading).
- **Art archives:** the timing moved to between two 3D stages (2026-12-16); section 7 already describes the archives.
