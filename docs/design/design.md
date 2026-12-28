# The Unmapped — Design Doc

Nov 14, 2026 · @Paul V. Gratz

## 1. Overview and pillars

The Unmapped is a single-player, first-person, open-world RPG whose world and history are generated from a seed. The tone is dark high fantasy and the core activity is exploration. It runs on flat screen and in VR from the first milestone.

A new world is generated once, in a dedicated "create world" phase. The generator builds geography, then simulates millennia of history among the gods and peoples of that world. Ruins, dungeons, cities, factions and quests all come from that simulated history. Later play sessions load the saved world.

Design pillars, in priority order:

1. **History explains the world.** Every site has a cause in the simulated past, and the player can discover it.
2. **Exploration is the reward.** Systems exist to make travelling and finding things interesting.
3. **Deterministic from the seed.** The same seed and generator version always give the same world.
4. **Flat and VR are equals.** Neither mode is a port of the other.
5. **Generator and game are separate programs.** The generator runs headless and is testable without the engine.

**Art direction.** The look is grounded, semi-realistic high fantasy in the manner of Oblivion and Skyrim, with all assets original or openly licensed.

- **Characters and creatures.** Naturalistic proportions and materials. The six races read as distinct peoples through build, face and dress.
- **Architecture.** Weathered medieval building, with a recognisable style per race and culture so a ruin's makers can be read from its stones.
- **Landscape.** Natural terrain, dense vegetation and weather. The dark tone comes from a muted palette, low light, fog and decay.
- **Materials and light.** Physically based materials, realistic lighting, and real darkness in dungeons where torches and light spells matter.
- **Interface.** Restrained and parchment-toned, staying out of the way of the world.

This style costs more than a stylized one in texture memory, vegetation and character work, so the VR budget in section 8 sets hard limits on it. Assets come from three lasting sources: code generators (section 7), sourced open-licence art, and AI-generated art. Greybox art fills in until one of them covers a need.

**Licences for art.** Every asset the project takes in is CC0, CC BY or CC BY-SA, recorded one by one with its source, author and licence beside the files, and credited in a generated credits file. Nothing non-commercial, no-derivatives or derived from a commercial game's assets is used, and no texture whose author cannot grant the rights. AI-generated textures and assets are allowed (Paul, December 1, 2026).

**Generated props.** Props made with the AI asset pipeline are exported with a baker licensed for research and evaluation only. That is acceptable while the project stays non-commercial; a commercial release would need such props exported again with another baker. A prop made this way is recorded as such where assets are listed.

## 2. Scope

The first playable version is a vertical slice: one generated world you can walk across in both modes, with one of each major content type. Breadth comes later.

| Area | In the first playable version | Deferred |
| --- | --- | --- |
| World | One continent, 16 km on a side by default and user-set at world creation, 9 natural biomes plus blighted waste | Multiple continents, oceans to sail, seasons |
| History | 6,000 years by default, simulated in active phases with quiet intervals; six races created by the gods in a fixed order, plus beasts and monsters; wars, migrations, settlement founding and ruin, and alliances, trade, figures, monsters, the gods' acts, the mountain depths and artifacts with their chain of holders; vassalage; religions, cults and hidden cults; the six guilds and the knightly orders; roads, improved passes, harbours and sea routes | Religion in play beyond the faiths and their quest lines; trade as an economy of goods and prices; family trees of dynasties; artifact lineages acted on in play (inheritance, an artifact's past taking effect in the player's hands); history mode |
| Sites | Cities, villages, ruins, and dungeons placed by history; interiors and dungeons filled with physics objects | Underground realms, megastructures |
| Play | Walk, fight, cast fixed spells learned from books, loot, level up, read the world's history, and talk to NPCs in text with a local LLM phrasing their lines | Spell research, voice dialogue, crafting, companions, player housing |
| Quests | Template quests instantiated from historical facts | Multi-stage story arcs (through the enrichment pass of section 14), faction reputation |
| Platforms | Linux and Windows desktop, PC VR through OpenXR | Steam Deck tuning |
| Assets | Generated assets, sourced open-licence art and AI-generated art; greybox elsewhere | Final art in the chosen semi-realistic style, audio, music |

Non-goals for the whole project, unless revisited: multiplayer, infinite worlds, standalone VR headsets, and voxel or destructible terrain.

## 3. Architecture

The project is two programs joined by one file. A headless generator turns a seed into `world.db`, and the Godot game reads that file every session.

```mermaid
flowchart TD
  subgraph GEN["World generator: headless C++ library and CLI, runs once per world"]
    S[Seed plus parameters] --> G[Geography: terrain, climate]
    G --> H[History: ages, gods, events]
    H --> D[Derivation: sites, quest hooks]
  end
  GEN -- writes --> DB[(world.db: SQLite file, read-only in the game)]
  DB -- reads --> GAME
  subgraph GAME["Game: Godot 4 project with a C++ GDExtension, runs every session"]
    W["World layer (C++): world readers, terrain and layout generators"] --> C["Game core (C++): chunk streaming, entities, actions, saves"]
    C --> SV[Save file: player state, deltas]
    C --> F[Flat rig and UI: mouse, keyboard, pad]
    C --> V[VR rig and UI: OpenXR and hands]
  end
```

The generator runs once per world and never links against the engine. The game never writes to `world.db`; player changes go to a save file.

Why the split:

- The generator can run thousands of seeds from the command line for tuning and regression tests.
- Determinism is checked by hashing the output file, with no engine in the loop.
- The history model, the hardest design problem, stays portable if the engine ever changes.
- The same C++ library is linked twice: into the CLI for generation, and into the GDExtension for reading the world and realizing chunks, cities and dungeons at runtime.

## 4. World generation: geography

Geography is generated first, as a stack of coarse raster maps that later stages read. The default world map is 1024 x 1024 cells at 16 m per cell, about 16.4 km on a side. Map size is a world-creation setting.

**Scale is compressed.** The map stands for a larger land, in the manner of the Elder Scrolls games. The history simulation counts abstract populations and armies (a city of 20,000, a host of 3,000), and the playable world shows a scaled-down version of each (a few dozen buildings, a few dozen soldiers). Distances are symbolic: a day's walk in play may stand for a week's march in history. The database stores the simulated figures; the runtime applies a per-settlement-kind scale rule.

**Map size means more land.** Cells are 16 m at every size, so maps of 512, 1024 and 2048 cells are 8.2, 16.4 and 32.8 km on a side, nominally 8, 16 and 32 km. A larger map shows more land at the same scale. The continent's outline, its large bays and the layout of its mountain belts are set as fractions of the map, so one continent fills every map. Hills, ridges, erosion, rivers, lakes and regions are set in metres and keep their size.

Stages run in a fixed order, and each writes its layer to the world database:

1. **Elevation.** Layered noise shaped by a continent mask, then hydraulic erosion.
2. **Hydrology.** Flow accumulation gives rivers and lakes; sea level sets the coast.
3. **Climate.** Temperature from latitude and elevation; rainfall from prevailing wind and rain shadow.
4. **Biomes.** A lookup on temperature and rainfall, plus special cases for coast, river and high peaks.
5. **Resources and habitability.** Per-cell scores for fertility, forage, timber, ore and fresh water, combined into a habitability score. The history simulation uses these to place peoples.
6. **Regions.** Cells are grouped into named regions of a few square kilometres, the unit the history simulation reasons about.

There are nine natural biomes: temperate forest, wet woodland, grassland, steppe, heath, highland moor, alpine, marsh and fen. Blighted waste is a tenth, assigned only by history, and marks land ruined by past events. Ocean and lake complete the list a world file stores.

**What phase P1 settled about the land**

These choices came out of building and reviewing the geography stages. The exact rules are in `docs/specs/p1-00` to `p1-06`.

*Mountains and passes*

- **Dramatic ranges are kept.** Long, steep ranges make better worlds than smooth walkable massifs. High peaks and steep flanks are barriers, and some of the map may be unreachable on foot.
- **History opens the mountains.** Civilizations build roads and improve passes over time, so what the player can reach in the present day depends on what history built. Magic such as levitation is another way over.
- **Mountain height.** Land above sea level stands at 40% of the height the elevation stage first produces; the sea floor and the shore are unchanged. Every rule that reads height is scaled with it, so snow, rock, forest, biomes, rivers, regions and history are unaffected. On a 1024 map peaks reach about 600 to 1,050 m. In the world file one stored unit of height means 4 cm above sea level and 10 cm below.
- **Natural passes.** Each range has a few passes at the true saddles of its divide, made by lowering the range there before erosion so rivers shape them like any other ground. The cut is capped at 200 m. About two passes in five are walkable end to end; the rest stay high cols.
- **Every world has real uplands.** The elevation stage guarantees a minimum share of high ground forming at least one range, at the two smaller map sizes.
- **Large maps may be unusual.** At the largest size an occasional world is nearly flat or has an extra-tall peak. This is accepted as natural variation.
- **Slope is reported.** The `report` command gives slope and walkability statistics as descriptions of a world, with no pass or fail.

*Water*

- **One terrain.** Elevation is final after the elevation stage. Hydrology reads it and does not carve it.
- **Rivers are rasters.** A world stores flow direction, upstream area, a river size class, lake ids and water depth per cell. A table of named rivers arrives with history.

*Climate*

- **A cool, northern land.** Sea-level temperatures run from about 5 to 9 °C north to south, falling about 16 °C per kilometre of height, so alpine ground starts near 400 m. There are no warm or arid lands.
- **Each world has its own temperature,** shifted by up to about 2 °C either way, and stored in the world file.
- **One prevailing wind per world,** drawn from eight directions and stored in the world file, so rain shadows fall differently in each world.
- **Latitude is symbolic.** The north-to-south temperature difference is the same at every map size, standing for the larger land the map represents.

*Biomes*

- **Where each new biome appears.** Heath is dry upland on the lee side of a range, steppe is the dry heart of a rain shadow, wet woodland follows rivers through open country, and fens are broad wetlands large enough to be a homeland.
- **Coasts.** The coastal rain bonus is small, so lee coasts read as dry.
- **Thresholds scale with map size.** Larger maps are drier inland, so each biome's rainfall bounds are scaled per size. Shares still vary from world to world: forest covers 27 to 64% of land and grassland 16 to 59% across the worlds measured.
- **Rivers, coasts and peaks** take one of the nine natural biomes and have no biome of their own.

*Resources and habitability*

- **Five scores per cell:** fertility, forage, timber, ore and fresh water. Forage is wild food (game, fowl, fish, reeds), set per biome with a bonus near the sea, a lake or a large river. It gives marsh, fen, wet woodland and coasts their value.
- **Scores are absolute,** from 0 to 255, and are not rescaled per world. A harsh world reads as harsh, and worlds differ in how generous they are.
- **Habitability** weighs farmland most. It is a weighted mean of fertility (70), forage (15), timber (10) and ore (5) in the shipped tuning, multiplied by a fresh-water factor between 0.25 and 1, and reduced by slope, flooding and very small walkable pockets. River plains get a fertility bonus. The weights are tuning data. History reweights it by race.

*Regions*

- **Size and borders.** Regions are about 2 km² each, roughly 13, 50 and 200 per map at the three sizes, bordered on ridges and large rivers.
- **Names.** Regions have names with identity. A plain compass name such as "East Wood" is kept by one region per kind of land in each world, the largest. Every other region draws its name from large hand-written lists held in data, and no name is numbered.
- **Land only.** There are no sea regions, and lakes belong to land regions.
- **Borders are recorded.** For each pair of neighbouring regions the world stores border length, lowest crossing, and whether it is walkable or a river. History uses this to find where a pass, road or bridge is worth building.

* **How borders are found.** Borders come from a travel cost that is cheap along valleys and dear over ridges. A large river is one draining more than about 4 km², and its two banks belong to different regions where both have a settlement site.
* **Uplands and islands.** Mountain massifs wider than about a kilometre form upland regions of their own; narrower ranges are divided along their crest. Islands are regions, and islets below about 0.3 km² are ignored as homes.
* **What each region records.** Its biome mix, resource means, walkable ground, river and coast, and how much rich ore lies near walkable ground, so history can site mines where they can be reached.
* **Known limits, accepted.** Coasts score below the interior, so ports come from history. Lowland regions differ little from each other, and lowland borders are political lines. Heath shows as a stripe on some mountain flanks.

Determinism rules for every stage:

- One 64-bit world seed. Each stage derives its own stream by hashing the seed with a stage name.
- Anything keyed by location hashes the seed with the coordinates, so results never depend on evaluation order.
- The same seed, parameters and generator version must give a byte-identical world file on every supported platform and compiler.
- The database records the generator version. A world is only guaranteed reproducible under the same version. The version is a hand-bumped MAJOR.MINOR.PATCH constant, raised by any change to output bytes, with golden hashes re-recorded in the same change. Upgrading the vendored SQLite counts as such a change.

Rules that make bit-identical output achievable:

- **Integer and fixed-point math** for everything that reaches the database, in both geography and history. Noise, erosion and climate use fixed-point or integer formulations.
- **No platform math in the output path.** Standard-library transcendental functions and random distributions differ between platforms, so the generator carries its own.
- **Own random generator.** One specified integer algorithm, with all sampling written in the project.
- **Fixed order everywhere.** No iteration over unordered containers, no dependence on pointer values or thread timing. Parallel work is split and merged in a fixed order.
- **Controlled compilation.** No fast-math flags, and floating point is kept out of generator results.
- **Reproducible database file.** SQLite is vendored at a pinned version with fixed page size and settings, rows are written in a defined order, and no timestamps are stored.
- **Tested continuously.** Golden-seed hashes are compared on Linux and Windows, with GCC, Clang and MSVC, in continuous integration.

Choices made in phase P0, specified exactly in `docs/specs/p0-01` to `p0-04`:

- **Fixed point.** One Q32.32 type, rounding half away from zero, with overflow treated as a fatal error.
- **Random numbers.** xoshiro256\*\* seeded through SplitMix64.
- **Streams and location keys.** SplitMix64-based hashing with domain tags.
- **Noise.** 2D integer gradient noise.
- **Hashes.** A project SHA-256 for file and content hashes.
- **Deferred to P1.** Sine, cosine, exponential and similar functions, written in fixed point when geography needs them.
- **Writing the file.** The world is built in memory and written with SQLite `VACUUM INTO`, which makes the file's bytes independent of write order.
- **No floating point in the database.** Enforced by never binding a floating-point value and by a `typeof` check. STRICT tables alone are not enough, since they accept a lossless real value.
- **Seed phrases.** A phrase is scrubbed before use: ASCII capitals become lowercase, every character other than a to z and 0 to 9 becomes a space, runs of spaces collapse to one, and leading and trailing spaces are dropped. The scrubbed text is hashed with a domain tag, so "Ashen Marches!", "ashen-marches" and "ASHEN  MARCHES" all give the same world. A phrase that scrubs to nothing is rejected. The scrubbed phrase is what is stored in `meta`.

A seed can also be given directly as a 64-bit number, in decimal or in hexadecimal with a `0x` prefix and up to 16 hex digits. Numbers and phrases are separate inputs everywhere a seed is accepted (command line, settings file, create-world screen), so a phrase made of digits is never mistaken for a number.

## 5. History simulation

History is an agent-based simulation over the finished geography that spans millennia and writes an event log. It simulates the eventful periods in yearly ticks and summarizes the quiet stretches between them. The log is the primary product; current world state is what remains after the last tick.

**Deep time: ages, active phases and quiet intervals**

The default history spans 6,000 years, of which roughly 1,200 are simulated in detail. That keeps generation fast while letting the oldest civilizations be truly ancient.

- **Ages.** History is divided into six ages, one per race. Each age opens when the gods bring a new race into the world.
- **Active phases.** Each age begins with an active phase of yearly ticks: the new race settles, meets its neighbours, and the first wars and alliances form. A final active phase runs up to the present day.
- **Quiet intervals.** Between active phases, the world advances in coarse steps of 25 years, and tension is checked after each. Populations drift toward what the land supports, ruling lines turn over as a count of generations, and long-lived figures and monsters simply persist. Ruins do not fade: every ruin, sacked ones included, stands to the present day.
- **Flare-ups.** A quiet interval can be interrupted. If a tension measure crosses a threshold (two expanding borders meet, a monster wakes, a god acts), a short active phase is inserted.
- **Records.** Quiet intervals write only a few summary events, such as "four centuries of peace under the same dynasty". Active phases write the detailed log.
- **Determinism.** The schedule of phases is derived from the seed and the world state, so the same seed gives the same history.

**Gods and the order of the races**

A pantheon of gods in three camps (good, neutral, evil) creates the races and keeps acting on the world. The order in which races appear is fixed in every world. The seed varies the dates, the places and the gods' names.

| Order | Race | Created by | Character | Consequence in history |
| --- | --- | --- | --- | --- |
| 1 | Elves | Good gods | Very long-lived, few in number | Their civilizations rise first and are the oldest in the present day |
| 2 | Goblins | Evil gods | Short-lived, numerous | Made in opposition to the elves; hostile to them from the first year |
| 3 | Dwarves | Neutral gods | Long-lived, mountain dwellers | Arrive into a world already at war; build in places the others avoid |
| 4 | Faeries | Good gods | Small, pixie-like humanoids; long-lived | Hidden communities in wild places; allies of the elves by origin |
| 5 | Humans | Neutral gods | Short-lived, adaptable, fast-growing | Spread quickly over land left open or ruined by older wars |
| 6 | Orcs | Evil gods | Strong, warlike | The last arrivals; their coming opens the most recent age of conflict |

The timing is uneven by design. The elves have the world to themselves for about the first third of history, and each later race arrives sooner after the one before. The seed shifts each date by a small amount and never changes the order.

| Race | Awakening, as a share of the span | With the 6,000-year default |
| --- | --- | --- |
| Elves | 0% | Year 0 |
| Goblins | About 35% | Around year 2,100 |
| Dwarves | About 55% | Around year 3,300 |
| Faeries | About 70% | Around year 4,200 |
| Humans | About 83% | Around year 5,000 |
| Orcs | About 93% | Around year 5,600 |

How the gods act:

- **Creation.** Each race's awakening is an event with a god, a year and a place, chosen to suit that race's preferred land.
- **Intervention.** During active phases gods can bless or curse a people, raise a champion, send a monster, or mark a site as sacred or profane. Each act is an event with causes and consequences like any other.
- **Alignment sets starting relations.** Races made by the same camp begin friendly, opposed camps begin hostile, and neutral races begin wary of both. History then moves these.
- **Present day.** The gods are part of what NPCs know and argue about. They do not act in the present day; a faith gives its members divine magic (section 9).

**World-creation settings**

The "create world" screen exposes these, each with a default. All are stored in `meta` so a world can be regenerated.

| Setting | Default | Range for the first version |
| --- | --- | --- |
| Seed | Random | A 64-bit number in decimal or hexadecimal (0x prefix), or a text phrase |
| Map size | 16 km on a side | 8, 16 or 32 km |
| History span | 6,000 years | 2,000 to 12,000 years |
| History detail | About 1,200 simulated years | Sparse, normal, dense (sets active-phase length and flare-up threshold) |
| Civilizations per race | 1 to 2, chosen from the seed | 1 to 4 |
| Races present | All six | Any subset; the order of appearance never changes |
| Monster pressure | Normal | Low, normal, high |
| Divine activity | Normal | Distant, normal, meddling |
| Event intensity | Normal | Calm, normal, turbulent |

**Entities**

- **Civilizations**: a society of one race, or a mix, with a culture template, values, a home region and relations to other civilizations.
- **Settlements**: hamlets, villages, towns, cities and fortresses, each with population, owner, founding year and status (thriving, declining, ruined).
- **Figures**: named individuals such as rulers, generals, heroes, outlaws and monsters, with birth and death years and ties to each other.
- **Factions**: groups inside or across civilizations, such as noble houses, cults, bandit bands and orders. History records cults, guilds and orders as factions. The generator records no families, so noble houses are written by the enrichment pass of section 14, within the history as recorded. Bandit bands may come as quest hooks.
- **Sites**: non-settlement places such as battlefields, tombs, shrines, lairs and mines.
- **Events**: typed records with a year, a location, participants and causes that point to earlier events.

**Peoples, beasts and monsters**

The world holds three kinds of living things, and all three act in history and appear in play. Every kind is defined in data files, so the roster can grow without code changes.

| Kind | Starting roster | Role in history | Role in play |
| --- | --- | --- | --- |
| Races | Elves, goblins, dwarves, faeries, humans, orcs | Form civilizations and factions; each has preferred biomes, lifespan, temperament and stances toward the others | Townsfolk, traders, quest givers, soldiers, bandits, enemies |
| Beasts | Wolves, bears, boar, deer, giant spiders | Populations per region that rise and fall with habitat; they limit settlement growth and feed it through hunting | Wildlife, prey and wilderness threats, placed by biome and regional population |
| Monsters | Trolls, ogres, giants, undead, wyverns, dragons | Rare named or grouped actors that raid, claim lairs, destroy settlements and are sometimes slain by heroes | Dungeon and lair inhabitants; named monsters carry their history into the encounter |

**Creatures of place.** Beyond the roster, the world holds mythical and magical creatures, each tied to the thing that explains why it is there:

- Old battlefields and barrows: ghouls, barrow-wights and carrion birds grown too large.
- Corrupted land: twisted trees that walk and beasts warped by the blight.
- Old forests, faerie ones above all: tree-guardians, unicorns, a white stag and will-o’-the-wisps.
- Fens and marshes: hydras, hags and the drowned dead.
- High mountains: griffins, rocs and stone-skinned basilisks.
- Lakes, rivers and coasts: water-horses and lake serpents.
- Abandoned towers: bound elementals, animated armour and failed experiments.
- Fallen temples and shrines: gargoyles and a guardian the god left behind.
- Where an evil relic lies: creatures slowly changed by it.

Some are no enemy: a unicorn or a tree-guardian may be something the player is glad to find. They are placed after history, as dungeon inhabitants and wilderness dwellers, and change no history. They are a data kind of their own, creature, beside beast and monster, with 29 kinds to start. Each kind has rules that say where it may live, and each placed creature stores the thing that explains it. A creature may take over a dungeon that was left to unnamed beasts; it never displaces a named monster, a horror, a cult or the restless dead. Every world has at least twelve creature places of six kinds.

Friendly creatures are rare: one or two in a world and never none, in different regions, and each is worth seeking for a reason of its own. The four to start are a unicorn whose horn cures what no healer can, a white stag that leads its follower to a place long lost, a firebird whose feather blesses its bearer, and a spring nymph whose token the faerie folk honour. Whether these searches are tied to a larger quest line is left open.

Thirteen kinds of named monster act in history as dragons do. Four of them are the hydra, the griffin, the hag and the lake serpent, and none of the four takes a town:

- **Hydra.** It lairs in a great fen. A levy can only maim it, and only a hero or a champion of a god slays it, so some worlds end with a hydra nobody could kill.
- **Griffin.** It lairs on a high crag. Driven off, it moves its eyrie and hoard to another crag, and the old eyrie stays known as a former lair.
- **Hag.** She wakes in wet woods and fens only where people are in reach. Her raids kill few and lay a wasting on the region.
- **Lake serpent.** It lives on a great lake and raids only settlements close to the shore of its own lake. A serpent on a lake with nobody near never raids and stays a legend, as about two in five do.

A griffin appears in about three quarters of worlds, a hydra and a hag in over half, a lake serpent in a third, and a world in which none of the four has woken by four fifths of its history gets one. The unnamed creatures of place of the same kinds give way in the region where a living named one lairs. In play the hag may be bargained with at a price and the griffin left in peace or won over; the hydra and the serpent stay enemies.

Interaction rules the simulation needs:

- **Race relations.** Each pair of races has a starting disposition that events move over time. Old wars leave grudges that shape later choices.
- **Mixed settlements.** Conquest, trade and migration can leave a settlement with several races, each with its own standing there.
- **Monsters as actors.** A named monster has a lair, a territory, a hoard and a kill list. Its death or survival is a historical event.
- **Beasts as pressure.** Beast populations are counts per region. High predator counts slow settlement growth and spawn events such as attacks on travellers.
- **Undead from history.** Undead arise at sites with enough violent death or broken burial rites, which ties them to specific past events.

**Magic in history.** Some figures are casters. They raise towers, either a library beside a city or a wild tower on its own ground, write named books that phase P6 places as spellbooks, and sometimes cause disasters such as a blight. A tower whose line of casters lapses stands empty and may later be taken up again. The invention of named spells, and each race's leaning toward certain schools, wait until after phase P5.

**Mountains, passes and roads in history.** Ranges are real barriers at the start of history. Passes are stored as sites, and they are places to fortify, tax and fight over. Realms build roads between their towns along a land path of regions: for trade, to open new land, to bind a realm together, and over passes. A road may improve a pass or cut through closed ground, and such a crossing stays open after the road is abandoned. Dwarves build roads for their trade with friendly or neutral neighbours, which makes the mountain peoples reachable. Roads carry armies as they carry trade, but a dwarven hold attacked along a built way fights at its gate, so taking it is hard, though it can be done. Region borders tell the simulation where a crossing is cheap and where it needs a road or a bridge.

**The sea and trade in history.** A coastal town that has stood a century may open a harbour. Ships make voyages and landfalls and open sea routes, which run both ways. There are no sea battles for now; a landing fights the defenders of the shore. Only trade over a built route, by road or by sea, enriches: each end town gains room to grow, up to about a third more. Roads and the sea close the main history, and the stages after them are derived from it.

**Food and homelands.** Forage is a second food source beside farming, so peoples of wild places can live where farmland is poor. Each race's preferred land is expressed over the nine natural biomes: forest of any kind suits faeries, high and ore-rich ground suits dwarves, and so on, set in the race data files.

**What phase P3 has settled about history**

These rules came out of building the history core and reading its output. Exact rules and numbers are in `docs/specs/p3-00` to `p3-10`, and the numbers are tuning data.

*Calendar and phases*

- **Years.** Years are integers. Year 0 is the awakening of the first race present, normally the elves, and the present is the history span. With a subset of races, each later race keeps its own share of the span.
- **Phase lengths scale with the span.** The detail setting fixes the share of years simulated in yearly ticks: about 12% for sparse, 19 to 20% for normal, and 28% for dense, with a floor of 10% and a cap of 45%.
- **The last age is mostly active.** The orcs' opening phase usually runs into the final phase, which makes theirs the most recent age of conflict.
- **Flare-ups.** After each quiet step, the highest strain between neighbours is the tension. Above the threshold a flare-up starts the next year, and it always brings its war.
- **Quiet stretches.** Famine, plague and succession crises act only in yearly ticks. Quiet steps bring growth and foundings. Each quiet stretch is recorded as one line for the whole world.

*Gods*

- **Creator gods.** Each race has one named creator god. Every race's god exists in every world, with the same name, even when that race is left out.
- **The rest of the pantheon,** its domains and its interventions came with phase P5 and are set out below. The simulation already has the place where interventions and the divine script of section 14 plug in.

*Land and expansion*

- **Territory.** A region is held by at most one civilization at a time, and the world stores ownership by year.
- **Reach.** A people founds settlements only in free regions within a few borders of its capital: one for elves, dwarves and faeries, two for goblins and orcs, three for humans. It settles only land at least 70% as good as its home.
- **Secession.** A succession crisis in a large realm may split it, and the new realm expands from its own capital. This is how a people spreads beyond its reach.
- **Room for later races.** At the default size about 31 of 49 regions are held at the present, which leaves free land for late arrivals and for conflict. A larger map founds more realms per race.
- **Where peoples settle.** Faeries live in forest, wet or dry, inland and away from the coast. Dwarves take the high, ore-rich part of their regions, and most dwarven foundings are fortresses. Most dwarves live in holds carved out of the mountains that show only a gate. Hill dwarves, about a quarter of dwarven holds and towns, build a walled court above ground with their halls below it.

*The character of each race, as data*

- **Numbers.** A density per race sets how many of a people a region supports: humans and goblins are many, elves and faeries few.
- **Fighting strength.** A prowess per race scales armies and garrisons, highest for elves and lowest for goblins. Orcs muster four times the standard levy.
- **Defence and concealment.** Elves and faeries defend their own land more strongly. Faerie settlements in their forest are hidden from armies.
- **Readiness for war.** Aggression per race drives how fast quarrels grow. Goblins starting most wars is accepted.

*War*

- **What a war is.** Neighbours build strain from their creators' camps, old grudges, land hunger and fear of a giant. Strain becomes a claim on one border region, and the war is fought for that region. Every war cites a claim on its own region: when a war is re-aimed at its declaration, a fresh claim is written for the new goal.
- **How a war ends.** When the attacker holds the region, when a side is exhausted, after 40 years at most, or at the first quiet step after its active phase. A side that has just won a battle does not sue for peace.
- **Winning.** An attacker wins by its aim only when the goal changes hands to it during the war. Holding the region at the declaration does not count. A realm may claim a region it holds where another people keeps a town, and if it wins on the score, those settlements pass to it with the peace. Otherwise the war is decided by battles, counted by scale as well as number, and may end in a truce.
- **Losing costs something.** The loser gives up the goal, or else its best outlying region within the winner's reach, or else a tribute of its people.
- **Revenge.** A people that lost a settlement or region keeps a claim against the taker and will fight for it whatever its usual temper, so elves retake ruins and dwarves avenge their holds.
- **Limits.** A people declares only wars whose odds, weighed by terrain, reach a minimum. A defender that has withstood three wars over one region is left alone there until it changes hands. Armies cross two borders, or three against the opposing camp.
- **Battles.** Levies near the battlefield fight. A victor never loses more than the defeated, and the dead of the defeated are bounded by what the victors could kill.
- **Shelter.** A new civilization is not attacked in its first 150 years, though it may attack.
- **Relations.** Enmity, war, peace, alliance and trade exist. Wealth is not kept as a number, since no rule needs one. Vassalage is set out below, with what the factions stage settled.

*No race dies out*

- **Flight.** When a race's last settlement falls, its survivors flee and found a hidden settlement up to three borders away, out of every army's sight for 300 years. Orcs hide for 100, so a broken orc realm can act again inside its own age. While hidden it founds no colonies and declares no wars.
- **Last resort.** Only when there is nowhere to flee does the last settlement hold.

*Faeries and orcs*

- **Faeries avoid battle.** An army entering their forest often finds no one. One failed search makes that wood weary for every claimant for a time. Faeries never strike back.
- **Orcs awaken with a quarrel** with a neighbour, and declare war at shorter odds than other races. They arrive in numbers: the first orc settlement starts large, and orcs act within years of awakening. The quarrel war itself waits until the orcs can meet that neighbour in a fair fight, and a realm with a single settlement holds it back. Orcs sometimes turn on goblins, since evil attacks evil at times. Their age is a gamble between collapse and conquest, and in some worlds orcs ringed by goblins stay at peace. All of this is accepted.

*Balance*

- **Runaway is measured** per civilization and per race, as reported statistics with typical ranges. No rule forces an outcome.
- **Reference size.** The default map, 1024 cells, is the reference for tuning and judging history. The smallest maps run all races with fewer civilizations and are not judged for quality.

*Events and their text*

- **Events store facts.** An event has a kind, years, a region, a settlement and a salience score, with participants, values and causes in their own tables. There is no stored summary sentence.
- **Sentences are rendered** from templates, in the history report, the viewer and the game. The catalogue of event kinds, roles and templates is part of the schema contract, and each world carries the catalogue it was generated with.
- **Readable history.** An abandonment names where the survivors went and the blow that began the decline. Numbers from one to nine are written as words, numbers of 1,000 and more with separators, and a leading "The" in a name is lower-cased inside a sentence.
- **The history report** is `report --history`. Its summary shows at most 250 events, none below a minimum salience, at least 20 per age, and every shown war with its ending.

*Names*

- **Rules.** Names use ASCII letters, spaces, apostrophes and hyphens, and are unique across the whole world and across kinds.
- **Filter.** A drawn name is redrawn when it spells a slur, a crude word, or a comic or modern-sounding word. Ordinary words that suit the setting stay, as in "Thorn Deep" or "Moss Hollow".
- **Gods and realms.** Gods are named from each culture's longer name shapes, so no god has a one-syllable name. Every realm name has a realm form, such as "The House of" a name for elves.
- **Faerie names** keep their light character without the sounds that read as baby talk. No name in any culture repeats a syllable twice in a row.
- **Cultures.** Each race has one culture for now.

**Phase P5 as built**

Phase P5 was built in this order, with small follow-up stages between:

1. The follow-ups from phase P3.
2. Regions renamed by history.
3. Beasts and monsters, with the first sites.
4. Race relations, mixed settlements and migrations.
5. Alliances, trade, mines and arms.
6. Figures with minimal casters.
7. The mountain depths.
8. The pantheon with cults.
9. Artifacts, with corruption and casting out.
10. The dark deed.

Every stage is built and approved. The factions stage followed, a stage of its own between phases P5 and P6: vassalage, faiths, the six guilds, knightly orders and a closing stage, with short follow-ups. Phase P6 began with roads, improved passes and the sea, which closed the main history; the stages after it are derived from the finished history. History is reopened once, at the end of phase P6, for the new named monsters. Spell invention is deferred. Event rules stay code, with their numbers in TOML.

Decisions that shape these stages:

- **History renames regions.** A region's defining event (the fall of a realm, a great sack, a slaughter, a great plague, a seat becoming a city) can give it its present-day name, and the old name stays on record. Which events can rename a region is set in data, so later stages add their own. Renamings are rare.
- **Dwarves are great forgers.** They make wealth and weapons and trade them to the other kingdoms, which ties the mountain peoples into trade and into the making of artifacts.
- **The deep is dangerous.** Delving deep can wake something that wipes out a hold or a whole realm, leaving a lost hold as a ruin and a site. The game uses its own deep horrors, drawn from the monster data. If the realm held its race's last settlements, the survivors flee as from any last refuge, so no race dies out.
- **Sites begin in phase P5.** History creates the places it acts on: lairs, mines, towers, marked shrines and lost holds. Phase P6 adds the sites derived from the event log, the dungeon records and the placement of spellbooks. Phase P5 records which books were written.
- **The gods come late,** after monsters and figures, so that all five kinds of intervention arrive together.
- **Mixed peoples.** A civilization keeps a principal race, and the racial mix is recorded per settlement.
- **State by year.** Race relations and beast populations are stored by year beside their end-year tables, so the viewer's timeline can show them.
- **Sub-peoples wait.** Each race keeps one culture through phase P5. Hill dwarves may follow as a small optional stage after the mountain depths, and dark elves wait for underground geography.
- **Settings.** Monster pressure takes effect with the monsters stage and divine activity with the pantheon stage. The divine script stays refused through phase P5.
- **Event rules** stay code with their numbers in TOML.
- **Budget.** A default world still generates in under 60 seconds at the end of phase P5.
- **Exit check.** Every race, god camp and monster kind is a participant in at least one event, and a bloc of allies and vassals is held to the same runaway bound as a single realm.
- **Guilds are founded in history.** The factions stage, which runs between phases P5 and P6, founds the guilds of section 9 during the simulation, each by a recorded figure where one fits (a great general or a monster-slaying hero for the company of arms, a noted caster for the college), and spreads their chapters along trade and alliance links, with events in the chronicle. Nothing about a guild is back-dated after history ends.

**What the first P5 stages settled** (Paul's decisions of November 23 to 25, 2026)

- **Abandoned places.** Land can lose its owner without gaining a new one. A monster may overrun a small settlement and make it its lair; a hamlet or village struck low by plague or famine may be left standing empty; a small place raided repeatedly may flee for fear. Every dead settlement records how it ended: sacked, overrun, plague, famine, left or fled.
- **Monsters prefer easy targets.** A raid's target is a weighted draw that favours small settlements, while dragons and giants still strike towns. An undead host risen in a ruin may still overrun one living settlement.
- **Living monsters are a highlight of play.** The targets stay at a living monster in at least 85 of 100 default worlds at the end of history, and a lair on a former settlement in at least 65 on the average of two samples of 100 default worlds, with neither sample below 60.
- **Every ruin stays.** No ruin fades before the end of history, sacked ones included, so all of them are there to explore.
- **Monster flare-ups force no war.** The rule that a flare-up always brings its war holds for flare-ups of strain between realms. A dragon or giant appearing in a quiet stretch brings none.
- **First sites.** Lairs, watchtowers raised on a frontier and later left, and dwarven mines.
- **Race relations.** Each pair of peoples has a disposition built from their gods' camps, each race's own stances, and a memory of events that fades slowly. It falls into three bands: hatred, wariness and friendship. Wars, conquests, sacks and expulsions lower it. Long peace between neighbours, a common enemy and shelter given raise it. A change of band is an event that names its causes. Realms read their peoples' disposition when choosing wars.
- **Meeting.** Two peoples meet when their realms come within reach. Peoples sealed apart by closed borders meet by word after a time.
- **Mixed settlements.** Conquest and cession keep the conquered as subjects under new rulers, refugees bring their race to the place that shelters them, and minorities pass slowly into the ruling people. A ruling people in hatred with a minority may expel it, at most once in sixty years per realm.
- **Alliances.** Realms in reach and on tolerable terms ally for a reason: a common enemy, fear of a great realm, long trade or friendship. Allies are called at a declaration of war and fight in their partner's battles. Elves and faeries begin allied by origin wherever they live. A war declared on an ally is a betrayal, and the betrayed never ally with the betrayer again.
- **Spoils.** An ally that fought in a won war is owed a share of tribute and plunder, never land. A first withheld share sours the alliance; a second, or one large kept share, ends it.
- **Blocs.** No alliance forms that would put a bloc above half the land, and a bloc above seven tenths sheds its smallest ally. A bloc may still grow by conquest and through its vassals, never past four fifths of the land.
- **Trade and arms.** Trade between realms on tolerable terms strengthens both. Dwarves open mines and sell arms, and a realm with an open mine is itself stronger.
- **Balance between the races.** By the end goblins usually hold the most land (a median of 12 regions against 2 or 3 for each other race in 100 default worlds) and the elves are often beaten down to one region with many ruins. This is kept, with no target on the spread. Validation reports the table again when roads or arms change, so their effect can be seen.
- **Calamities in reports.** The summary of a large world records a calamity when its impact is significant.

**What the later P5 stages settled** (Paul's decisions of November 24 to December 1, 2026)

- **The pantheon.** Besides the six creator gods, every world has nine more, three per camp, each with a domain, a title and a name drawn per world. The good gods are of harvest, oaths and lore; the neutral gods of craft, the wild and war; the evil gods of war, death and ruin. Every creator god exists in every world under the same name, even when its race is absent.
- **Why gods act.** Each god keeps a regard for each realm, built from the deeds its domain cares about, and never favours a realm of the opposed camp. When the regard is strong the god acts, and the act cites the deeds that moved it. A god acts about 10 to 25 times in a default world. The "meddling" setting gives about two and a half times as many acts, and "distant" under a third. A god whose regard is strong in a quiet age can start a flare-up; like a monster's waking, such a flare-up forces no war.
- **The five acts.** A blessing brings plenty or valour for some decades, and a curse pestilence, withering or defeat; a battle fought while either is in force cites it. A god raises a champion only for a realm with an open war or a monster to hunt. The champion serves as the realm's hero and general, and takes command of the war at once if the realm has no general. A sent monster is a wild or undead kind with a lair near the realm. A marked site is a shrine: sacred ground makes a settlement thrive and draws a cult's seat, and settlers shun profane ground for centuries.
- **Cults.** A god's following begins as a cult, founded by a prophet or a recorded figure, with its seat at a shrine or temple. A realm may take a cult as its faith; cults spread from realm to realm, and rulers put down the ones they will not have. A people rarely takes up a god of the opposed camp (about a tenth as often as one of its own camp), and those are the cults usually put down. A cult put down in its last realm may hide at a sanctum in the wild. There it lasts to the present day and does not re-emerge in history, so the player can find it. A suppressed cult does not return to the realm that put it down for 1,500 years.
- **Cults are seen to spread.** Cults spreading between realms is a visible part of a world's religious history, and a suppression happens in more than half of default worlds. The history report groups spread lines to keep summaries short, and the spread rate is not held down for that.
- **Figures.** Every realm has a counted line of reigns, and a ruler is recorded by a deed (section 9). The other recorded figures are generals, named when their realm declares war, who lead its battles with a skill that weighs in the outcome and may fall; heroes, who rise after monster raids and hunt monsters, slaying or slain; casters, who raise towers and write named books; smiths, who forge artifacts; and champions and prophets, from the gods. Each ruler has a temper drawn from its race's leanings (warlike, peaceable, grasping, just and so on), which weighs in its realm's quarrels and its handling of spoils. A disputed succession may split a realm or send a claimant into exile with a friendly realm. Births are never events, and the generator records no families.
- **Regnal numbers and epithets.** Human and dwarven rulers sometimes take the name of an earlier recorded ruler of their line and bear a number ("Balin II"); the other peoples do not. Figures earn epithets by their deeds. An ordinary epithet is held by at most two figures in a world; a substantial deed earns its epithet however many already bear it.
- **The deep.** A dwarven mine deepens through three levels, and each level makes its realm's forges stronger. At the deepest level the delvers may wake a horror; the shipped horrors are Ymrach, Ysgarth and Zhakul. The hold may seal the horror at its gate, and a seal holds to the end of history. Otherwise the horror takes the hold, leaving a ruin with its lair beneath, and may take further holds. Allies within reach may send aid to the gate; a realm that stays away earns no grudge. Goblins delve deep warrens under their large settlements and wake the same horrors, less often than dwarves. A lost hold is common, in about one default world in five. A realm ended by the deep is a rare legend: at most 8% of dwarven realms, which is a ceiling, and at least once in 200 worlds.
- **Artifacts.** A default world makes 8 to 20 artifacts, at most 40, in five classes (arms, armour, regalia, relics, staffs) and fifteen kinds. Each is made on an occasion of conflict in the wide sense: a war declared, a sack, a conquest, a disputed throne, a hunt, a town overrun, a horror woken, a champion raised, a cult founded or a tower raised. Its maker is a named smith at a forge (most often a dwarven hold with a mine), a ruler's commission, a caster or a god. Artifacts move with history's events between six states: kept by a realm; borne by a general, hero or champion; hoarded by a monster; lost; buried; or enshrined at a temple. History never destroys one. What is lost, buried or enshrined is never found again in history, so every artifact lies somewhere at the present day for the player. A realm whose regalia or relic another realm holds bears a grievance, and its wars against the holder cite the loss.
- **Corruption.** An artifact given by an evil god corrupts those who hold it. A ruler whose realm keeps one, or whose faith is the cult at whose temple one is enshrined, may turn warlike or grasping and be called "the Dark". A general who bears evil arms becomes "the Butcher": he sacks what he takes, and in a battle he wins he gives no quarter. A hero becomes "the Forsworn", an outlaw who hunts no more. The god's own champion is immune, but those who take up the gift after him are not, so one blade can turn a line of generals. Evil gods give such gifts with their blessings, curses and marks, and to realms that take their cult as faith. Corruption is common: a corrupted general or hero appears in about half of default worlds.
- **Casting out.** A very wise or very strong figure may see a relic's corruption and cast it out: a ruler of steady temper or long reign, a general of great skill, or a hero who has slain a monster. About one corruption in four ends this way. The chance rises with each corruption by the same relic, so long lines of corrupted figures stay possible but rare. Elves cast a relic out more often than goblins, as a matter of character. The relic is then lost at a definite place in the realm's own region, which the world file records for the player to find. Those who resist are named "the Wise", "the Unbowed" or "the Steadfast".
- **The dark deed.** Every corruption of a ruler brings a deed a reader can follow: a war or claim on a neighbour; a betrayed ally; a people driven out, even one the realm does not hate; the cult of a good or neutral god put down (never the realm's own faith); its own general or hero exiled; or, when none of these is possible, a cruelty within the realm, told in words only. A corrupted general or hero commits no further deed, since the corruption is itself the deed. Later wars, sacks and decisions over spoils cite the corruption that swayed them.
- **Rare happenings.** Some rare things do not happen in every world, but every world should hold enough of them that worlds differ from one another. A rare kind needs a floor over many worlds and none within each world; a kind that never occurs in 200 worlds is dead content. The measure is per world: each world holds a few rare happenings, and two worlds seldom hold the same set. Stages prefer adding distinct rare kinds to raising the rate of one. Validation reports a rarity census over 200 default worlds. The targets, first checked at the factions merge: each rare kind occurs in at least 2% of worlds unless accepted by name as rarer; almost no world has fewer than 5 rare items (at most one world in 100, and none fewer than 3) and at most 5% of worlds fewer than 8; the median per world is at least 17, and at least 20 once the factions stage is in; and the mean similarity between two worlds' sets is at most 0.30. A last refuge held, a realm ended by the deep, a race with no living realm and a vassal freed by its overlord's fall may stay very rare. A vassal taking its overlord's faith and a guild moving its mother house are ordinary background and are left out of the count. A ruler corrupted through a faith and settlements ceded should become more frequent, to the 2% floor at least.
- **No boring worlds.** No world is boring. A share of worlds is too weak a target by itself: every stage that adds content by chance also states and measures a floor for its poorest world, and guarantees something where chance alone would leave a world with none of it.

**What the factions stage settled** (Paul's decisions of December 1 to 9, 2026)

- **Vassalage.** One level only: a vassal holds no vassals, and a realm that submits frees its own. A realm submits after a lost war, or, when much weaker and faced with a claim, under threat without a war. It keeps its land and gives up only its towns inside its overlord's land. A vassal pays tribute in people each century, counts in its overlord's bloc, keeps its alliances but swears no new ones (kin alliances of elves and faeries excepted), and is called to its overlord's wars. A vassal that twice refuses without excuse gives up a town, and refusals are remembered and make rebellion likelier. An overlord that stays away when its vassal is attacked invites rebellion while that war lasts or for a century, unless it defends the vassal later; no vassal rebels while its overlord fights for it. A rebellion that ends in a truce frees the vassal; one ended by the rebel's conquest is lost. An overlord releases a vassal only for a reason the world shows, such as long service or a war of its own. A small vassal held 300 years or more, of the same or a friendly people, may rarely be absorbed, though never a race's last realm. A corrupted vassal rebels more readily, and rebellion is never counted as a dark deed.
- **Faiths in history.** A realm's open faith is its religion. A following forbidden by a realm is a cult; a cult put down may go under in up to two of that realm's towns as a hidden cult, recorded by year, as well as at a sanctum in the wild. A realm that has long held its religion, and whose god's regard has soured, may forsake it for another following already present. Followings spread along trade, alliance and vassal bonds, and a vassal often takes its overlord's faith, which is ordinary background. A hidden cult may be uncovered: its faithful leave the town for their following's open sanctum in the region, found a refuge in the wilds that lasts while the following does, or scatter, and the god's regard for the realm falls. The world file keeps every following as a cult; only the words in play tell them apart.
- **Guilds in history.** Every world founds six guilds; where one side has no people, renegades of the other side found its guilds. The company of arms and the war band are founded by a general or by a hero who has slain a monster; the college and the coven by a caster; the thieves by a claimant in exile or another exile; the assassins by an exile, a Forsworn hero, a Butcher or a figure exiled by a dark deed. Where no recorded figure fits, a founder of record is created, and the founding cites a recent occasion where there is one. Each guild is founded in its own window, opening between a fifth and a third of history and closing between two thirds and four fifths, so guilds are old by the present. Chapters spread by growth, along trade, alliance and vassal links, by word and to courts. Guilds never end and change no other rule of history. A realm may rarely drive a guild out; the guild is barred for 300 years and may then return. A guild that loses its mother house moves it. At the end of history every standing capital holds its side's two guilds and the thieves and assassins, unless it drove one out within the bar; the hidden guilds are there too, and finding them is the player's work.
- **Knightly orders in history.** An order's charge is also its oath: a border (after a great war), a pass (after a battle won there), a god (a holy order), a sealed horror, a relic or regalia, or the hunt (founded only by the hero or champion who slew a monster). Every founder is a recorded figure: a ruler, a hero or a god's champion. Orders are founded between a fifth and four fifths of history, and a people that awakens after that window gets a window of its own, so humans and orcs found orders too; goblins and orcs found sworn bands, and an order may be sworn to an evil god. Every world has at least one order, at most two serve a realm at once, and at most twelve are founded in a world. A holy order opens chapters in realms of its god's faith. When a master dies, the realm's champion or hero may take up the mastery.
- **Orders in battle.** An order serving one of two warring realms, near its own seat and holding it, makes its realm likelier to win a battle there (about 55% at even odds). Only who wins changes; an order does not defend its seat in a siege, an ally's orders stay home, and a hunt order fights only at its own seat. The chronicle names an order at a battle only when it turned the day or fought at its seat.
- **An order's fate.** A seat taken is rebuilt in a free town or lost. When its realm falls an order follows a host into exile, keeps watch over a site, a relic or a pass, or is disbanded.
- **The evil gods** act in most worlds but not all: at least four default worlds in five, and nearly every world under "meddling". A world whose evil gods stay silent is a fair variation.

**Tick loop (active phases)**

1. Settlements grow or shrink from local resources and recent events.
2. Civilizations act on goals: found a settlement, claim a region, declare war, sue for peace.
3. Figures are born, rise, act on ambitions and die.
4. Random pressures fire with seeded probability: plague, famine, monster incursion, succession crisis, blight.
5. Consequences resolve: battles, sieges, sackings, migrations, abandonments.
6. Every change is appended to the event log with links to its causes.

**From history to play**

A final pass turns the end state and the log into things the player meets:

- **Points of interest.** A sacked town becomes a ruin. Every battle leaves a battlefield, and one in which many died or a named figure fell also leaves barrows. Dead rulers and casters get tombs, and the tombs of one town share a burial ground. Anyone else gets a grave of their own only when buried with an artifact. A monster's lair persists until someone in history kills it.
- **Dungeons.** Each dungeon has an origin type from its history (tomb or barrow, mine, fallen fortress or town, fallen temple, cult sanctum, lair, den), which selects its layout rules and inhabitants. A tomb or barrow is a dungeon only when something is inside. Ruined villages and hamlets have no interior unless a monster laired there.
- **The restless dead.** The dead walk in three kinds of place: the tomb of a ruler, general or hero who was corrupted and never cast the relic out; the resting place of someone buried with an evil relic; and the barrow of a battle in which a Butcher gave no quarter.
- **What a dungeon holds.** A dungeon’s prize is an artifact, a book, a monster’s hoard, a lesser magic item, or a cache of coin, jewels, arms or ore. A lesser magic item is stored as a record of its kind, its quality, whose it was and the event it comes from; its name and powers come at runtime. Lesser items and caches lie only in places no living realm holds. A dungeon may also be empty: an empty ruined town is a fair dungeon. Every world still holds at least four relics or lesser magic items in its dungeons (caches and books do not count). Where chance leaves fewer, the missing ones are added in dungeons a quest hook points at, and an empty dungeon that gets one is guarded by beasts of its region, so the floor adds no undead. History does not change for it.
- **Lesser enemies.** The inhabitant stored for a dungeon is its chief occupant. The rooms on the way to it hold lesser enemies that follow the theme of the place, as far as makes sense: skeletons and lesser dead in a barrow or a tomb, cultists in a sanctum, a monster’s brood or its scavengers in a lair, vermin and the region’s beasts in an empty ruin or mine. No enemy stands where it does not belong, so no bear waits in a barrow. The world file stores the chief occupant and its room; the runtime places the lesser enemies by the theme of the place, and they need not be the same from one playthrough of a world to the next.
- **Lost relics draw monsters.** A relic lost or cast out at the end of history does not lie unguarded. The nearest living monster with a lair in its region or a neighbouring one, within about 3 km, carries it off to its hoard. Otherwise a den stands where it lies: the dead for an evil relic, else the region’s dangerous beasts or monsters of a kind that has laired there.
- **Quest hooks.** Unresolved tensions in the end state become quest templates: a stolen heirloom never recovered, an heir in exile, a lair near a village, a lost expedition. History also leaves ready hooks, each with its places and years in the world file: a relic lost or cast out at a known place; a court under a corrupting relic; a Forsworn hero alive in the wilds with a dark blade, and the graves and treasuries where such blades came to rest; a horror sealed under a hold; a hidden cult at its sanctum; the wrongs of a dark deed, such as a people driven out, a cult put down or a general exiled; a realm's regalia held by its enemy; a guild driven out of a realm and wanting back in, or working there in secret; an order in exile, one keeping watch over a ruin, relic or pass, and a disbanded order; a hidden cult in a town, and the refuge of an uncovered cult, whose faithful may work against the town or realm that cast them out; a road given up, with its broken bridges; and a friendly creature to be sought, told of in the town nearest to it. The later lives of exiles and outlaws are left to quest hooks; history does not record them.
- **Hook floor and limits.** Every world has at least ten hooks of at least four kinds. A realm does not ask the player to recover an evil relic it cast out itself, one fallen town does not give several near-identical hooks, and no one faction fills the list.
- **The great matter.** The game has no scripted main quest. Every world has one great matter: the largest thing its history left unresolved, such as a horror awake in a lost hold, an evil relic corrupting a line of rulers, a dragon on a realm’s regalia, or a people reduced to its last refuge. The generator chooses it in derivation and stores it in the world file as a derived record with its places, so the choice is the same for everyone, can be measured across worlds and shows in the viewer. Resolving it is optional and has no deadline. The game never announces it and gives it no journal entry until the player acts on it; a first-time player is led to it lightly, since it is the matter rumours speak of most often and from farthest away, and the oldest chronicles point at it. Its quest line is written on demand, when the player first picks up its trail, as a ruler’s line is. It needs things held by several realms and found in several kinds of place, so working towards it takes the player across the map. Every world has one, by the rule of no boring worlds. Where they fit, its places are the great dungeons of section 7.
  - **What is stored.** A matter has a kind, a state (at large, contained or unredressed), a title, its actors, its places (heart, approach, seats and records), the events behind it, the keys that bear on it (artifacts, books and chronicles, each with the reason it bears on the matter), the great dungeons tied to it and the quest hooks that lead to it. Up to three lesser matters of other kinds are stored beside the great one, for smaller quest lines, and where matters cross (a shared actor, place or hook) is stored too.
  - **Kinds.** Thirteen: a horror awake, a horror sealed, a dark relic, regalia in a hoard, a scourge, a last refuge, a fallen realm, a long war, a dominion, a hidden faith, a blighted land, a realm besieged and an old enmity. A realm divided, a realm split by a disputed succession with the claimants as its sides, is to be added and may be a great matter. An old enmity is the most common great matter, in about a quarter of worlds; no other kind passes about one world in six.
  - **Sides.** A matter stores one to four sides. Each side has a lead (a realm, an order or a cult), what it wants, a voice (a living ruler or order master who speaks for it), what opens it to the player (standing with that realm or order, with a service it would value) and a court. No party stands on the side that works its own loss. Every world has two sides that can be joined.
  - **Endings.** A matter stores two to four endings, each with who gains, who loses and which actors favour it. Peace is a stored ending of an open war or an old enmity. An ending no side leads has an advocate where history stores one. The record does not mark an ending good or evil.
  - **The dark side.** A matter of a dark kind may store a party that wants the thing woken or unleashed: a cult of an evil god, or a realm of an evil people with a grievance, an enmity or nearness. A good or neutral people is never the dark party.
  - **How it is chosen.** Candidates are scored, with weight for deaths and for how recent the events are. A matter with two opposed sides is preferred when its score is within a margin of the leader, since variety is wanted. A quiet world falls back by steps (its best candidate below the bar, loosened thresholds, its greatest dungeon, the seat of its oldest realm), and a fall-back matter must still meet the full floor of richness.
  - **Rumours.** The settlements where a matter and each of its sides are heard of are stored, with what the talk points at, so that talk in an inn can point the player the right way. The runtime decides who talks. No informant is stored; a side’s service is the gate.
  - **Left to the runtime.** Read by inference and not stored: a realm’s wish about a monster, a wish to loose a horror, what service a realm rewards, and who fought a blight. How a side’s service becomes a line of quests belongs to quest generation.
- **Reasons to travel.** Exploring pays for itself. Power is scattered by history: each spellbook has a few copies in particular towers, tombs, guild houses and sanctums, and relics and lesser items lie in particular dungeons. Each people teaches what it is known for, so training sends a player across borders. The map starts blank, and charting regions, passes, ruins and roads is a progression of its own, with rulers and guilds paying for maps.
- **Rumours carry the hooks.** A hook is heard of far from its giver. Townspeople and inns in other realms speak of its place and its matter, so the player learns of a sealed hold or an exiled order from three realms away and has a reason to go. Nothing in the frozen world worsens while the player waits; the tides of section 7 give the only pressure of time, and a mild one.
- **Life in the wild.** The wilderness is as busy as Skyrim’s: there is something to see, hunt or fight every minute or two of travel. Passive animals fill each biome beside the beasts of the roster (small game, birds, fish, herds), and settlements keep livestock and working animals. What the player meets follows the region’s stored beast counts, its biome, the hour and the land’s mood.
- **Outlaws.** Hostile people on the roads and in the ruins come from the history of their region: deserters and survivors of a lost war, exiles, the remnant of a guild driven out, cult exiles, raiders from a hostile neighbour. A region long at peace under a strong realm has few. Their camps are part of the permanent world: derivation places them and stores each with its place, its cause and the events behind it, so a camp can carry a quest hook and shows in the viewer.
- **What stays cleared.** The player’s acts mark the world. A named monster, a creature of place and a dungeon’s chief occupant never return once killed. The lesser enemies of a cleared dungeon stay gone for about a season, some fifty game days; after that the place may fill again with lesser enemies that fit it, without its chief. An outlaw camp stays cleared, with a small chance that a different band takes the empty camp much later. Wildlife renews over a few game weeks, so hunting stays possible.
- **Hunting.** Wild animals can be hunted for meat and hides. Fishing and taming are left for later.
- **Lore.** Books, inscriptions and dialogue are rendered from event records, so what the player reads is true of that world. Some great chronicles are placed by the generator, as spellbooks are: a realm’s annals in its capital or surviving in its ruins, an order’s roll of battles at its seat. They can be sought for the history they tell, and a quest hook may point at one. Besides spellbooks and placed chronicles, the world is scattered with generated books for the player to find: lore books told from the event records, and tales, songs, craft manuals, letters and diaries. Some are wrong or biased about history. These ordinary books are runtime or enrichment work after phase P6.

The simulation runs to the target year and then stops; the world is frozen during play. A later "history mode" could resume the simulation from the player's present, with the player's deeds added to the event log as real history. To keep that door open, player actions that matter (a monster slain, a ruler killed, a town saved) are recorded in the save file using the same event format as the generator.

## 6. World database

A world is one SQLite file, `world.db`, and its schema is the contract between the generator and the game. The game opens it read-only. Player changes live in a separate save file.

| Table | Holds | Key columns |
| --- | --- | --- |
| `meta` | Seed, generator version, schema version, parameters, end year | `key`, `value` |
| `layer` | Raster maps stored as compressed blobs | `name`, `width`, `height`, `format`, `data` |
| `region` | Named regions and their summary stats | `id`, `name`, `biome`, `bounds` |
| `civilization` | Peoples and culture parameters | `id`, `name`, `culture`, `home_region` |
| `settlement` | Cities, villages, forts and their state | `id`, `name`, `kind`, `civ_id`, `x`, `y`, `founded`, `status`, `population` |
| `figure` | Named individuals | `id`, `name`, `civ_id`, `born`, `died`, `role` |
| `faction` | Groups and their allegiance | `id`, `name`, `kind`, `civ_id` |
| `site` | Ruins, tombs, lairs, battlefields, dungeons | `id`, `name`, `kind`, `x`, `y`, `origin_event`, `layout_seed` |
| `event` | The history log | `id`, `year`, `type`, `region_id`, `site_id`, `summary` |
| `event_participant` | Who took part in an event and how | `event_id`, `entity_type`, `entity_id`, `role` |
| `event_cause` | Links from an event to its causes | `event_id`, `cause_event_id` |
| `relation` | Ties between figures, factions and civilizations | `a_type`, `a_id`, `b_type`, `b_id`, `kind`, `since` |
| `road` | Roads, pass roads, trails and sea routes between settlements, derived after history | `id`, `kind`, `width`, the two ends, builder, years built and ended, `points` |
| `quest_hook` | Quest templates bound to specific entities | `id`, `template`, `giver_type`, `giver_id`, `target_type`, `target_id`, its place (site, settlement, region, cell), `year`, `event`; parameters as rows of a child table, templates in a table of their own |
| race | Races present in this world and their traits | id, name, lifespan, preferred\_biomes, temperament, creator\_god\_id, awakening\_year |
| race\_relation | Disposition between each pair of races, by year | race\_a, race\_b, disposition |
| settlement\_race | Racial mix of each settlement | settlement\_id, race\_id, share, standing |
| beast\_population | Beast counts per region, by year | region\_id, species, count |
| monster | Named monsters and monster groups, living or slain | id, name, kind, lair\_site\_id, born, died, slain\_by |
| spell | Fixed spells in this world, including ones invented in its history | id, name, school, effect, form, params, inventor\_figure\_id, year |
| spellbook | Where each copy of a book history wrote lies, and how it got there; every book has at least one copy | id, book, place, state, site, settlement, from\_site, event |
| god | The pantheon of this world | id, name, alignment, domain |
| age | The six ages and the race each one introduced | id, name, start\_year, end\_year, race\_id |
| phase | Active phases and quiet intervals, in order | id, age\_id, kind, start\_year, end\_year, trigger |
| chronicle | Placed chronicles: a realm’s annals or an order’s roll of battles, and where each lies | id, kind, subject, years covered, state, site, settlement, event |
| site\_plan, plan\_part | The stored plan of every settlement that ever stood, as outlines in metres from its anchor cell, with the kit of its builders | settlement, kit, year, centre, radius, walls, ruin, stone, form, veil distances, layout\_seed; parts as blobs |
| rock\_district | Rock character per district, with a layer of district ids | id, character, rock type, density, joint direction |
| land\_mood | Sources of the land’s moods (corrupted, enchanted, hallowed), derived after history | id, mood, source, place (region, cell), radius or whole region, core, from\_year, to\_year, event, cause, strength, parent |
| creature\_place | Creatures of place: where each lives and what explains it, derived after history; kinds and placement rules in creature\_kind and creature\_rule | id, kind, place (site or region and cell), count, mood, event |
| sky\_day | The year and the sky, derived after history: one row for each of the 210 days; the order of the tides in sky\_tide; the constellations in sky\_constellation, sky\_star and sky\_line | day, its tide, the sun and the length of the day, the moon |
| structure | Stored interiors, derived after history: one row for each place with an interior; its levels, rooms, links and placed items in structure\_level, structure\_room, structure\_link and structure\_item; the sites it holds in structure\_site | id, type, family, owner, parent structure and room, plan and part, race |

Rules:

- Coordinates are integer world-map cells. Site plans are the one exception: they use integer plan units (one metre for now) from an anchor cell. Sub-cell placement is derived at runtime from `layout_seed`.
- Text shown to players is generated at runtime from records and templates. The database stores facts and names.
- Schema changes bump `schema_version`. The game refuses a world it cannot read and says why.
- The save file stores player state, discovered locations, and per-site deltas such as looted containers, moved objects and killed inhabitants.

**Schema growth during the prototype.** The table above is the target. The schema starts small and each phase adds what it needs.

- Schema version 1, from phase P0, has `meta` and `layer` only. Each later phase adds its tables in its stage specs.
- One schema version bump per merged branch that changes the schema, and one proposals entry per phase listing that phase's changes.
- A schema reference lives at `docs/specs/schema.md` from phase P1 on.
- No migrations during the prototype. Readers accept exactly the current version, and older worlds are regenerated.
- Every table is STRICT and has no REAL columns.
- `layer` has an integer `id` primary key with a unique `name`, so large blobs are stored efficiently.
- Layer blobs use a project codec: delta, zigzag and variable-length integers with zero runs, defined in `docs/specs/p0-02-world-db.md`. Raw storage is also supported. A general-purpose compressor may be added later only if it is single-threaded, pinned and proven byte-identical, with a schema bump.

Schema versions so far:

| Version | Generator | Adds |
| --- | --- | --- |
| 1 | 0.1.0 | `meta`, `layer` |
| 2 | 0.6.0 | `pass`: one row per mountain pass, with its range, kind, col cell, saddle and col heights, and crossing path |
| 3 | 0.8.0 | `biome`: the biome definitions the world was generated with; `climate`: one row holding the prevailing wind |
| 4 | 0.9.0 | `climate` gains the per-world temperature offset; `biome` has twelve rows |
| 5 | 0.11.0 | `region`, with bounds as four integer columns, and `region_border` |
| 6 | 0.13.0 | Chronology: race, race\_biome, culture, god and age tables, and the world-creation settings stored in meta |
| 7 | 0.14.0 | History engine: the event catalogue tables, phase, event with its participants, causes and values, civilization, settlement, settlement census by year, region control by year, and relation |
| 8 | 0.22.0 | Regions renamed by history: region\_name, one row per later name of a region with its year, culture and event; the geographic name in region is never rewritten |
| 9 | 0.23.0 | Beasts and monsters: beast, monster\_kind, beast\_population by year, monster and site tables, and how each settlement ended |
| 10 | 0.24.0 | Race relations and mixed settlements: race\_relation and settlement\_race, both by year |
| 11 | 0.26.0 | Alliances, trade, mines and arms: mines as a kind of site, and alliance and trade as kinds of relation; no new tables |
| 12 | 0.27.0 | Figures: figure (with reign number, temper, skill and regnal number) and book; towers as a kind of site |
| 13 | 0.29.0 | Mountain depths: monsters that wake from the deep; a mine's depth is derived from its events, with no column |
| 14 | 0.30.0 | Pantheon and cults: god gains domain, title and race; new table faction (cults first); shrines, temples and sanctums as kinds of site; champions and prophets as figure roles |
| 15 | 0.31.0 | Artifacts: artifact\_kind, artifact and artifact\_holding; smiths as a figure role |
| 16 | 0.34.0 | Vassalage: vassal as a kind of relation; no new tables |
| 17 | 0.36.0 | Faiths: hidden worship in a town as a kind of relation, by year; no new tables |
| 18 | 0.37.0 | Guilds: guild\_kind; faction gains a subkind; guild houses as a kind of site; founders as a figure role; chapters as a kind of relation |
| 19 | 0.39.0 | Knightly orders: orders as a faction kind, with their charge as subkind, exile, watch and disbanding; order seats as a kind of site; sworn and serves as kinds of relation; no new tables |
| 20 | 0.40.0 | Mountain height: one stored height unit means 4 cm above sea level and 10 cm below; stored values unchanged |
| 21 | 0.44.0 | Roads in history: harbours as a kind of site; road and sea route as kinds of relation; no new tables |
| 22 | 0.45.0 | The road network: road, holding every road, pass road, trail and sea route as a chain of cells, derived after history |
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
| 33 | 0.57.0 | Land moods and creatures of place: land\_mood, creature\_kind, creature\_rule and creature\_place; the quest template creature\_sought |
| 34 | 0.58.0 | The sky table: sky\_day, sky\_tide, sky\_constellation, sky\_star and sky\_line |
| 35 | 0.59.0 | Site plans: the stored interiors of dungeons, towers, mines, tombs, lairs, temples and underground holds, in nine structure tables |
| 36 | 0.61.0 | New named monsters that act in history (hydra, griffin, hag, lake serpent): new code values, no table change |
| 37 | 0.62.0 | The great matter and up to three lesser matters, with actors, places, events, keys, dungeons and hooks, in eight matter tables |
| 38 | 0.63.0 | A matter’s sides, endings, rumours and crossings: four new matter tables, and new columns for actors and keys |

The layer catalogue (each layer's name, type, units and meaning) is part of the contract and is kept in `docs/specs/schema.md`. Adding a layer needs no schema version bump; changing a catalogued layer does.

Version 5 also adds `region_biome`, the cells of each biome in each region. From version 7 the `event` table holds facts only, with no summary column; `site_id` is not used: a join table written in derivation links events to the sites derived from them, so the history tables are never rewritten. Later history stages add rows and catalogue entries, and the event catalogue is part of the contract in the same way the layer catalogue is.

Versions 22 to 35 add only tables derived from the finished history. Version 36 reopens history once, for the new named monsters of section 5, and every world changes with it. Versions 37 and 38 again add only derived tables, those of the great matter.

**How derivation reads the schema.** A spellbook holds the id of the book history wrote until spells exist. A quest hook's giver is an entity of the world file (a realm, settlement, faction or living figure), and the runtime picks the person. A land mark's extent is a centre cell and a radius in cells, or a whole region. A buried artifact gets its place from a derived grave site. Roads are stored as chains of 16 m cells, smoothed in derivation; the runtime may smooth them further. A quest hook stores its place, year and event, so the runtime replays nothing. A settlement plan is centred where its plan says, which may lie up to a few hundred metres from the settlement’s cell, and any reader that levels ground under a town follows the plan. Land moods and creatures of place are derived after the settlement plans, in the stages moods and creatures, and quest hooks are derived last, so that a hook can point at a creature. The stored interiors are derived after the creatures, in the stage structures, since a creature may be the occupant of a place. The sky is derived next and before the hooks, in the stage sky: one row for each day of the year, the order of the tides, and the constellations with their stars and lines.

**The target table against the build, at schema 35.** The target table above differs from what is built in these ways:

- **Added:** `region_name`, `beast`, `monster_kind`, `book`, `artifact_kind`, `artifact` and `artifact_holding`.
- **Added in derivation:** `derived_site`, `site_layout`, `dungeon`, `dungeon_prize`, `event_site`, `land_mark`, `quest_template`, `chronicle`, `rock_district`, `plan_kit`, `site_plan` and `plan_part`.
  - **Added in derivation for moods and creatures:** `land_mood`, `creature_kind`, `creature_rule` and `creature_place`.
  - **Added in derivation for the sky:** `sky_day`, `sky_tide`, `sky_constellation`, `sky_star` and `sky_line`.
  - **Added in derivation for stored interiors:** `structure`, `structure_site`, `structure_level`, `structure_room`, `structure_link`, `structure_item`, `structure_digger`, `structure_kit` and `structure_style`.
- **Kept by year:** `race_relation`, `beast_population` and `settlement_race` hold their state by year, and the end state is each one's last row.
- **Waiting:** `spell`. Spell invention is deferred; `spellbook` places the books history wrote.
- **`site`** gets `layout_seed` only in phase P6. Sites derived from the event log live in a table of their own beside history’s, so that history stays unchanged; the two share one id space and are read as a single list, which is what the site row of the target table describes.
- **`god`** has a camp, a domain, a title and a race.
- **`faction`:** `civ_id` is the founding realm, and a faction's presence in other realms is held as relation rows. Kind 1 is a following (a cult), 2 a guild and 3 an order, each with a subkind; the guild kinds have a table of their own.

## 7. Runtime world realization

The game builds playable space on demand from `world.db`, and every piece is a pure function of the world seed and its coordinates. Nothing fine-grained is stored in the database.

**Wilderness**

- The world is split into 128 m chunks. A chunk manager keeps a ring of chunks around the player loaded and frees the rest.
- Chunk heightmaps upsample the 16 m elevation layer and add seeded detail noise, then stitch to neighbours. The detail is uneven: rougher in some biomes and toward the mountains, and the mountains themselves are quite rugged, with boulder fields around them. Ground under every place that ever stood, and under roads and paths, is levelled into terraces, so the ground does not change with the year shown.
- Terrain rendering starts on the Terrain3D plugin, fed region by region through its API. The fallback is custom chunk meshes with distance-based level of detail. The test below decides.
- Vegetation, rocks and props are scattered per chunk from biome rules, drawn with instancing.
- Rivers and lakes are carved into chunk heightmaps from the database layers, and roads from their stored chains of cells. A river channel is narrower than a 16 m cell, so the runtime traces, smooths and cuts it from the stored flow rasters.

**Roads on the ground.** A road never crosses the sea; where a straight line would, it runs along the land behind the beach. Roads are organic: they bend round hills and lakes, and a typical road is 1.1 to 1.3 times the straight distance. In rough and mountain ground they jog and climb by switchbacks, above all on the way up to the dwarven holds, and that is wanted character. A road crosses only land its builder or the builder's allies held when it was built; a vassal's or an overlord's land does not count. Where it would run beside an earlier road it joins that road. A bridge crosses at most about 2.5 km of lake or sea, and only where the two towns have no land route at all, never as a shortcut. A recorded road to a town farther offshore than a bridge can reach gets a ferry crossing, derived without changing history. Neighbouring settlements that stood together and that no road joins get a trail. Roads given up in history stay as old roads, and the 3D world shows them broken down, with their bridges in ruins.

**The year and the sky.** A year has 210 days in fifteen periods of 14 days, one for each god of the pantheon. Such a period is called a tide, and each tide is named for its god.

- **Constellations.** Every god has a constellation, and it stands high in the night sky during its own tide. The fifteen figures are drawn by hand and shipped as data, each 20 to 27 degrees across with ten to fifteen stars so that its shape is plain, and they lie in three bands of height. A world places them by its order of tides, adds loose stars of its own, and stores the result in the world file as derived tables; fainter background stars are not stored and are left to the 3D world.
- **Order of the tides.** The tides run in a mixed order by what each god governs: harvest at harvest time, the war gods in the campaigning season, death and ruin in winter, the creators in the order their peoples awoke, spread as evenly through the year as the other rules allow, and no camp holding three tides running, counted across the turn of the year. The creator of a people absent from a world leaves its tide free. The even spread is a preference and gives way to the fixed tides. A default world has 64 possible orders, and the ninth to fifteenth tides are nearly the same in every world, which is accepted: the order of the tides is a small part of what makes worlds differ.
- **Seasons.** Seasons follow the sun. The year begins at the spring equinox, on the first day of the first tide, and has four seasons of 52.5 days: midsummer, the longest day, falls on day 52 in the fourth tide; the autumn equinox on day 105, which falls within the eighth tide; and midwinter, the longest night, on day 157 in the twelfth tide.
- **Sun and warmth.** The season phase is the day of the year divided by 210, and the sun’s height and the length of the day follow a sine of it, held as an integer table that the generator, the lore and the 3D world share. Warmth lags the sun by about 12 days, so the warmest days fall near day 64 and the coldest near day 169.
- **Fixed tides.** Three tides are fixed by this: the eighth is the harvest god’s, the twelfth the death god’s and the thirteenth, with the coldest days, the ruin god’s. The war gods hold two of the fourth to seventh tides, the summer campaigning season.
- **Length of day.** The sky is tilted by 21.34 degrees, which at latitude 52 gives days of 8 to 16 hours, the longest on day 52 and the shortest on day 157.
- **The moon.** The moon has a month of 30 days, so a year has seven moons, and the day of the first new moon is drawn for each world.

**A god’s favour.** While its tide lasts a god favours its own, by day and by night. A creator god’s tide favours its people: festivals and markets in their towns, warmer receptions among them and a small edge for a player of that race. A domain god’s tide favours its faithful: for a player sworn to that faith, divine favour refills faster and its cap rises a little. A domain god also lends a bonus to what it governs, such as smithing and enchanting in the craft god’s tide. Cults hold their rites in their god’s tide, so a hidden cult is easier to find then and quest hooks may be timed by it; in the death god’s tide the restless dead are bolder. Effects stay near 10 to 20%, and no quest is locked to a tide.

**Clock and weather.** The world sits at a fixed latitude of 52 degrees north, so a day runs from about 8 hours of light at midwinter to 16 at midsummer. By default 20 game minutes pass in one real minute, so a day lasts 72 minutes; the player may change the scale. Weather is a fixed function of the world seed, the place and the game time, drawn from the stored climate, so a revisit at the same hour shows the same weather and nothing is simulated while the player is away; quests and divine acts may override it locally. Townspeople keep their schedules by the clock hour, while lamps and shutters follow the sun. Atmosphere takes about 1.5 ms of the VR frame as a working target. Visible seasons come after the calendar and the sky, the cheap ones first, in this order: the sun’s path and the length of the day by date, a seasonal temperature for the snow line, colour by season, lying snow, and ground cover by season; leaf fall, ice and seasonal particles come later. Land under a mood stands outside the seasons: an enchanted wood is in leaf at midwinter, and corrupted land and blighted waste look the same all year, which tells the player what ground they are on. For now seasons change how the land looks and never where the player can go: no ice to walk on and no snow deep enough to close a way.

**Steep ground and weather.** Some high ground is too steep to walk, by design. The world file's walkable-ground layer serves history and keeps its cells; with the mountains at their present height it marks ground up to a true slope of about 16°. The runtime decides what the character can walk from the true slope of the ground it draws. The runtime keeps those slopes as they are; roads and improved passes from history are the built ways through, and spells such as levitate give casters others. The stored prevailing wind and per-world temperature feed weather and vegetation at runtime.

**What makes each biome distinct**

The nine land biomes are all cool and northern (alpine, highland moor, heath, steppe, grassland, temperate forest, wet woodland, fen and marsh), so several could blur together on foot. Each biome gets a signature across five channels, and no two biomes may share more than two of them:

- **Silhouette.** Vegetation height and density, and small-scale ground shape: tussocks, peat hags, scree, reed beds, standing water.
- **Light and weather.** Fog in the fens, wind and long sight lines on the steppe, low cloud on the moor, dim green light under forest canopy.
- **Movement.** Each biome changes how the player travels. Fen slows and hides deep water, forest blocks sight, alpine ground forces the player onto passes, steppe leaves them exposed.
- **Life and resources.** One or two beasts, a gatherable and a hazard that belong mainly to that biome, driven by the stored resource and beast layers.
- **A landmark type.** Something visible from a distance that occurs only there, such as tors on the moor, standing stones on the heath or ancient giant trees in the forest.

The signatures are data: each biome's TOML file names its scatter sets, weather, movement rules, gatherables and landmark types.

**Animals.** Each biome has its own wild animals beside the beasts of the roster, as a starting set held in data. Birds, frogs and other small life are ambient: seen and heard, not hunted.

| Land | Passive | Wary or dangerous |
| --- | --- | --- |
| Temperate forest and wet woodland | Red deer, squirrel, hare, woodpecker, owl | Wolf, bear, boar, giant spider |
| Grassland and steppe | Wild horse, bustard, hare, lark | Wolf, wild cattle that charge if pressed |
| Heath and highland moor | Grouse, hare, red deer, curlew | Wolf, adder |
| Fen and marsh | Heron, duck, frog, otter | Adder, with leeches as a hazard |
| Alpine | Mountain goat, marmot, eagle, ptarmigan | Bear, lynx |
| Coasts, lakes and rivers | Gull, seal, beaver, kingfisher | None |

Settlements keep animals too. Farms and villages have sheep, cattle, pigs, chickens and a dog; towns and cities have dogs, cats, pigeons and draught horses or oxen. Each people has its own: elves keep deer and hounds, dwarves goats and mules, goblins rats and wolves, orcs boar and war dogs, and faeries keep none, with birds and wisps about them. Wild horses and draught animals appear as part of the scene; riding them waits for mounts.

**Ollie.** Every world has one dog unlike the others: Ollie, a golden doodle, friendly to every player whatever their people. Ollie is an easter egg: he lives in one town or city, chosen at random for each world, and nothing points the player to him. Ollie can become the player’s companion, perhaps as the reward of a short quest; what that quest is and what a companion dog does are open.

**Land marked by history**

History alters the ground. The runtime lays these marks over the natural biome wherever the database records the cause, with its place and year, and older marks are more overgrown:

- Battlefields: grave mounds, broken arms, earthworks. History records a battle's region and year; phase P6 derives the exact ground within the region.
- Plague and famine villages: fields gone wild, burial pits.
- Land burnt by a dragon or ravaged by monsters: dead trees, scorched rock, the renamed region around it.
- The forest around a hidden refuge, especially a faerie one: denser, stranger, harder to cross.
- Sacked and abandoned places, and the roads that once served them.
- Corrupted woods: near places of evil history, which are a blight, a region named for a horror, a dark sanctum, a hold lost to a horror or an evil relic lost in the wild, the woods grow darker, sickly and strange.

Every mark traces back to events the player can learn about, so the land is evidence for the history. History stores a mark's cause, place, year and, where it has one, a strength; it keeps no record of damaged ground. The extent of every mark is derived in phase P6 into a stored table of land marks (kind, place, extent, year and causing event), which the runtime and the 3D view read. A mark is never removed; the game softens it with age. Every raid that killed leaves its own mark, so each stays traceable. Captures and sieges leave no mark. A mark’s size follows its event: battlefields, plague pits, famine and raids by their dead, a blight by its strength, a refuge by how long it stood. The land also has moods, stored as a derived table of sources that the 3D world and the game both read: corrupted ground, from the causes of corrupted woods; enchanted ground, from forest long held by faeries, with rings, groves and springs as focal places; and hallowed ground, from shrines marked by a good god’s act, long-standing temples and places a god blessed. Blighted waste is evil ground: it is the dead core of a blight, and the corrupted wood is the ring around it.

**Land moods.** Beside its marks, the land has moods, stored in the world file as a derived table of mood sources (kind, place, reach or whole region, years, strength and cause), which the 3D world and the game both read. There are three:

- **Corrupted.** Ground that evil has touched: a blight, whose dead core is blighted waste; a horror’s land; a dark sanctum, a long-standing temple of an evil god or a profaned shrine; a hold lost to a horror; an evil relic lost or at rest; the restless dead; a place an evil god cursed; a town overrun by monsters; the field of a Butcher’s battle, a sack by a corrupted ruler’s side, and the court of a ruler who did a dark deed.
- **Enchanted.** Woods the faeries held long, which stay enchanted after they lose them, with rings, groves and springs as their focal places; standing faerie towns and faerie refuges; casters’ towers; and a good relic at rest.
- **Hallowed.** A shrine of a good god, a long-standing temple of a god who is not evil, and a place such a god blessed.

Evil is strong in this world, so corrupted ground outnumbers friendly creatures, and every world has at least three corrupted places; where history leaves fewer, its darkest recorded sack, raid or battle becomes one. A mood, like a mark, does not end, except that a faerie town’s or a temple’s mood ends with the town or with the temple’s suppression.

**Edges that follow the land.** A mood or a blight that spreads from a point is bounded by the land: rivers and running water, hills and mountain ridges stop it, so it fills its valley or its bank of a river and is never a plain disc. The same holds for land marks that spread from a point.

**Terrain approach: Terrain3D first, with a test**

Terrain3D supplies level of detail, texturing, collision that follows the player, holes for cave and dungeon mouths, and foliage instancing. Custom chunk meshes would mean writing all of those, in exchange for full control of threading and streaming.

Constraints that come with Terrain3D:

- **Regions.** Terrain data lives in regions of about one square kilometre. The 16 km default fits its region grid at 1 m vertex spacing; a 32 km world needs wider vertex spacing or larger regions.
- **Streaming.** All regions cannot be held in memory at once, so the game adds and removes regions around the player through the API. Height and texture data for a region is generated on a worker thread first.
- **Engine version.** Godot is pinned to the newest stable version that Terrain3D supports, even when a newer Godot exists. Godot, godot-cpp and Terrain3D are pinned as three versions that change together. Terrain3D is built from vendored source through a small compatibility header. If an update would need more than eight edited vendored lines, or any edit that changes behaviour, the build uses the release's prebuilt libraries instead.
- **Fixed world.** No floating origin, as noted under threading and budgets.

The interface that hides the choice: terrain sits behind a small C++ interface with three calls (height at a point, request or release an area, cut a hole). The rest of the game uses only that, so switching to custom meshes later stays contained.

The deciding test:

1. Generate a default 16 km world.
2. Fly across it at speed with player-following collision on, on flat screen in milestone 2 and in VR in milestone 3.
3. Record the worst frame time while regions load and unload.
4. Keep Terrain3D if VR holds 90 Hz throughout. Switch to custom chunk meshes if region loading causes hitches that cannot be fixed from outside the plugin.

Other reasons to switch later: worlds well beyond 32 km, or open-world terrain a heightmap cannot express, such as overhangs.

**Style of built places: four layers**

Every city, town, village, tower, hold, mine, lair and ruin takes its look from four independent layers, so no kit is authored per race and biome pair:

| Layer | Decides | Source in the world file |
| --- | --- | --- |
| Site kind | Layout grammar: what a city, town, tower, mine or lair consists of | Settlement and site kind, population |
| Builder race and culture | Form: proportions, roof shapes, defences, street pattern, ornament | Founding race, mixed-race shares, later holders |
| Biome | Material and adaptation: timber, stone, turf, thatch; stilts in fen, terraces on slopes | Biome and resource layers at the site |
| History | Age and condition: burnt, abandoned intact, overgrown, reoccupied, renamed | Founding year, how it ended, later holders |

This needs six race kits, nine material palettes and a set of adaptation rules.

- **Races are strongly distinct.** A player who has travelled for a while can tell who built a place by looking at it. The races differ in layout grammar as well as ornament: dwarves build mostly underground: a mountain hold shows only its gate, and a hill hold, about a quarter of dwarven holds, a walled court above its halls, with tunnels from the gate court to the halls below; faeries build small within living trees, at about a third of a human town’s area; goblins dig warrens, and every goblin town has a muster ring as its square; and elves, humans and orcs build above ground in forms that cannot be mistaken for one another. Each race's kit is fixed in its own spec.
- **Biome sets material.** The same dwarven hold reads as dwarven whether it is cut into alpine granite or dug under a moor; an elven town in forest is built differently from one on the steppe. A town’s building stone is the rock of the district it stands in.
- **History shows.** A place left by plague stands intact with belongings in place; a sacked one is burnt and broken; one overrun by monsters is a lair. A town founded by one people and held by another shows the work of both, and a mixed settlement has quarters in each people's style.

Built in two tiers:

1. **Site plans at world creation**, in phase P6: footprint, walls, gates, streets, districts, landmark and civic plots and rows of house lots, stored in the world file per settlement as outlines in metres, so they are identical on every machine. Each people builds by its own kit, and the 3D world builds the town from its plan and its layout seed.
2. **Geometry at runtime**: buildings, interiors and loose objects are generated from the plan and a seed when the player approaches.

Interiors load behind a door, as in Skyrim. Seamless interiors were considered for VR and set aside for their performance cost.

Cities are the most expensive kind. The layers are proved first on a vertical slice: one race's village in two biomes, plus its ruined form.

**Cities and villages**

- A settlement's footprint, wealth, culture and age come from the database and drive a layout generator: walls, gates, streets, plots, landmark buildings.
- Exteriors are part of the open world. Building interiors load as separate scenes behind doors, which keeps streaming simple.
- Ruined settlements use the same generator with a decay pass driven by years since abandonment and cause of ruin.
- A settlement clears the trees within it and thins them around it; faeries alone fell no trees inside their settlements. Nothing is built in water, but a town may span a river as organically as the ground allows: it grows over both banks, and a bridge stands where a street crosses. Lakes and the sea stop a town. A town follows the terrain, with homes along roads that run straight or weave with the ground. Settlements stay compact, since neighbours stand about 500 m apart: a village is at most about 100 m across, a town about 200 m and a city about 300 m. These rules belong to phase P6's site plans.
- Every town is governed and lives by trade, whatever history recorded. A city or hold has a great building of its people (humans a keep, dwarves a great hall, elves a high house, faeries a moot tree, goblins a great burrow, orcs a chieftain’s hall). A town has a governing house, a guild or two of its own and shops along its main street and square; a city has more of both. Every village, town and city has a square and the civic buildings of its people (market, hall, inn, well, smithy, granary, wayshrine, in each people’s order): one for a village, three for a town, five for a city. A landmark from history (a realm’s seat, a cult’s temple, a chapter of one of the six great guilds) is added to this fabric.
- Roads never run through buildings. Every building plot fronts a street or the square, and the seat, temples and guild houses front a main street or the square. House lots are stored as rows along the streets, each people with its own lot size; the buildings themselves are made at runtime.
- No plan is a sliver: a town with too little room for its square and civic buildings moves a short way, joined to its old gate by a street, or takes steeper ground.
- Faerie towns are hidden from the player as they are from armies in history. From outside, a veiled town is only forest until the player is close to its edge; then it fades in. Those who are welcome see it from farther off. A fallen faerie town, or one held by another people, has no veil. The world file stores two distances per faerie town, seen at all and seen plainly; the fade and its signs are the runtime’s. The intended behaviour: an attentive player finds signs (a trail that gives out, lights between the trunks at dusk, music, a denser wood); the map shows a faerie town only once it has been found; in VR the fade is gentle and never places a building on the player; and a quest that leads into a veiled town comes with a sign or a guide. The world viewer shows everything.
- A mine belongs to its settlement and is entered from it; a dwarven mine is part of its hold. Dwarven and goblin places are thought of in three dimensions, with a mine’s levels continuing downward from the settlement.
  - The intended form: their square is a great hall carved underground, with the governing and civic halls opening off it, and their quarters lie in levels one below another, joined by stairs and shafts.
  - Underground places are welcome to be large, since they do not have a surface city’s problem of being too big to fit.
  - A dwarven hold or goblin warren gains a lower level of quarters at 1,000 people and another at 3,000, up to three levels for now, and the added levels hold dwellings. The largest hall of a hold is its great hall.
  - The aim is multi-level dwarven holds that are interesting to explore; how many levels suit is judged on the flat screen and in VR.
  - A hold’s quarters grow with its people: rows of dens along galleries, with more rows and deeper levels as the population rises.
  - Form follows the people: dwarven holds are cut square, and their halls never overlap a gallery; goblin warrens are rough, with dens at least two cells deep.
  - Every level is one connected whole, its stair heads joined to the hub or to each other by right-angled passages.
  - A hold carries items and a strongroom.
  - A fallen hold wears as a whole, with collapsed rooms and broken links, and an empty one gets a tenant of middling strength (creatures, outlaws, sometimes the undead) and a modest prize, up to a cap for each world; a later quest may replace the tenant with one that fits it.
  - Surface buildings may have cellars.

**Dungeons**

- Each dungeon is a separate interior scene, built at runtime from its stored room graph, its site record and `layout_seed`.
- Layout is graph-first, and the graph is stored in the world file, so that quest hooks, the viewer and the game agree on what is inside a place. Every dungeon, tower, mine, tomb, lair, temple and underground hold has one: its levels, its rooms with a role and an outline, its links (doors, shafts, tunnels and sealed ways), what lies where, and the room of its inhabitant. The runtime fits modular room pieces to the graph and makes the geometry and the dressing. Battlefields and graves have no interior, and buildings on town plots have none stored; only a dungeon under a town is.
  - The layout follows the kind of place. A mine has levels and long galleries, a lair is rough-hewn, a tower has rooms on each floor, a crypt has its chambers, and a ruin has collapsed rooms.
  - **Great dungeons.** Every world has up to three great dungeons of at least twelve rooms, chosen for their prizes before their size. The great matter ties its places to them where they fit; those it does not use stay marked for smaller quest lines.
  - **A map of the place.** In a large place of many levels, a dwarven hold above all, the player may need a map in three dimensions of where they are. It must be easier to follow than Daggerfall’s.
- The origin type selects the kit, inhabitants and loot tables. A tomb and a mine should feel different.

**Physical objects**

Interiors and dungeons are dense with loose objects, and every one is a physics body the player can pick up and use. Nothing loose is painted-on decoration.

- **What counts.** Cups, plates, bottles, books, candles, tools, weapons, coins, bones, sacks, crates, stools and chairs. Large furniture is physical too, though heavy.
- **Generated clutter.** Furniture pieces carry surface slots (a table top, a shelf, a floor corner). Each room draws clutter sets by its purpose, its owner's culture and wealth, and for ruins and dungeons its age and cause of decay. Placement is deterministic from the site's `layout_seed`.
- **Objects are items.** Every loose object has mass, material, value and an owner. Any of them can be carried, stowed in inventory, sold, thrown or used as an improvised weapon. Books can be read and candles lit.
- **Interaction.** Grab, hold, carry, rotate, place, stack and throw. Containers, doors, drawers and levers move physically. Heavy objects need two hands in VR and slow the player on flat screen.
- **Consequences.** Objects make noise when they fall or break, and NPCs hear it. Taking an owned object is theft if seen. Fragile objects break.
- **Persistence.** An object stays where the player leaves it. Moved, taken and broken objects are saved as per-site deltas.

Keeping it affordable:

- Objects spawn already at rest and asleep, so an untouched room costs almost nothing to simulate.
- Each object uses a simple convex collision shape. Small objects share instanced meshes.
- A cap limits how many bodies are awake at once; distant ones are put back to sleep.
- Interiors and dungeons are separate scenes, which bounds the object count. The working target is up to 1,000 objects per scene with about 100 awake, to be confirmed by measurement in VR.
- Outdoors, physics objects are limited to settlements and camps, and thinned by distance.

Physics uses the Jolt engine built into Godot 4.

**Generated assets**

Textures, models and other assets are generated by code wherever the result meets the art direction. Sourced open-licence art and AI-generated art are a lasting base alongside the generators (Paul, December 1, 2026), under the licence policy of section 1. The 3D preview already uses scanned CC0 ground textures and openly licensed tree, shrub and boulder models. Large art files live outside the repository, as versioned archives (one per asset set, say). The repository keeps each archive's address and SHA-512 digest together with the licence manifests and the credits; a fetch script downloads the archives to the build root and verifies them, as it does the pinned Godot editor, so the build itself never uses the network. Paul's Dropbox hosts the archives for now, and they are mirrored to GitHub Releases before a public release.

**What generated props can cover.** A first test of AI-generated props showed that simple wooden and metal furnishings of a tavern, home or smithy can be generated. Glass, ceramics, thin round vessels and complex mechanisms need sourced or hand-made models for now. A sourced CC0 building kit is raw material only, too heavy and plain as shipped. Paul checked the first props in the headset and found that they worked well. The next tests are a building generator over the kit, with interiors, and characters.

| Asset class | Generation approach | Expected reliance on generation |
| --- | --- | --- |
| Terrain and surface materials | Procedural physically based materials per biome and rock type, built from layered noise and weathering rules | High |
| Rocks and cliffs | Noise-displaced meshes with generated levels of detail | High |
| Vegetation | Procedural trees and plants per biome, with species varied per world | High |
| Buildings | Grammar-based architecture from parametric parts (walls, roofs, openings, trim), with rule sets per race and culture | High |
| Dungeon pieces | Parametric rooms, corridors and features, styled by origin type and aged by decay rules | High |
| Props and clutter | Parametric generators for bottles, books, furniture, tools and weapons, each emitting its own collision shape | High |
| Heraldry, signs, banners | Generated from civilization and faction records | High |
| Books and inscriptions | Text rendered from history, as already planned | High |
| Characters | Parametric bodies and faces per race over a shared base mesh and rig; generated clothing and armour patterns | Medium: base meshes and rigs are made or sourced |
| Creatures | Parametric variation over a base mesh and rig per kind | Medium |
| Animation | Procedural where it works (inverse kinematics, physics-driven motion) over a small set of base clips | Low to medium |
| Audio | Generated music and effects with recorded natural sound, made at development time | Medium: to be settled by the audio test |

How generation is organized:

- **Seeded and deterministic.** Every generated asset is a function of a seed and parameters, so a world's look is reproducible like its history.
- **World flavour.** Some parameters come from the world: a culture's building style, a region's tree species and a faction's colours are fixed at world creation.
- **Cached per world.** Assets are generated at world creation or on first need, then cached on disk beside the save. The cache can always be rebuilt from the seed.
- **Off the frame path.** Generation runs on worker threads and produces levels of detail and collision shapes along with the visible mesh.
- **One library.** Generators live in the C++ extension as an asset-generation module with a command-line preview tool, so each can be tuned without launching the game.
- **Quality gate.** A generator replaces a placeholder only when its output holds up next to the art direction at close range in VR.

AI-generated textures and assets are allowed, as a build-time aid for base materials and meshes and as finished art.

**Sound and music.** Audio is made at development time and shipped as assets, under the same licence policy as the art; nothing is generated while the game runs.

- **Music** is generated with open models, chosen by ear and kept only where it holds up, the main theme included; a theme written by a person is the fallback if generation gives none worth keeping. The style is orchestral and ambient, in the manner of the Elder Scrolls scores from Morrowind on. Music follows the world: a set for each kind of place (wilderness by biome, towns by people, dungeons by origin, combat), a layer for each land mood so that corrupted, enchanted and hallowed ground sound different, and day and night variants.
- **Natural sound** is recorded sound under open licences: streams and rivers, wind, rain, birdsong, fire.
- **Effects** for which no good recording exists are generated: footstep variations, creature voices, spells, doors.
- **Sound reads the world.** Footsteps follow the ground texture and rock type, a stream sounds by its stored flow, and wind and rain follow the weather function. All sound is positional, which matters most in VR.

**Threading and budgets**

- All generation and mesh building runs on worker threads. The main thread only attaches finished results.
- Main-thread attach work is capped per frame, so the frame rate holds while streaming.
- Guidance from the 3D terrain track, which the game's streaming may depart from with a reason: creating and freeing engine objects is budgeted per frame, and each streamed cell holds few engine objects, with level of detail chosen in the shader where possible. Every material is drawn once at load, so no shader compiles during fast travel. The cost per object, more than the GPU, limits fast travel.
- More guidance from the 3D track, on the ground and what stands on it: what the ground is (rock, scree, soil) and what is drawn on it (litter, snow edges) are kept as separate layers, so placement reads the first and decoration the second; walking and placement read the ground as drawn; each model's ground line is written once in asset preparation; plants give way to boulders; and placement rules take true slopes explicitly where the character needs them.
- Navigation meshes bake per chunk on workers.
- With Terrain3D the world stays fixed and centred on the origin, which keeps single precision adequate at 16 km. A floating origin is needed only for the custom-mesh fallback or for worlds well beyond 32 km.

## 8. Flat screen and VR

Both modes share one game core and differ only in the player rig and the presentation of interface. Mode is chosen at startup: the game tries to start an OpenXR session and falls back to desktop if none is available. A command-line flag forces either mode. The choice is made when the engine starts, by a command-line flag or a project setting, and never later from the game's own code, since the engine cannot afterwards tell a VR session that was never asked for from one that failed.

| Concern | Shared core | Flat rig | VR rig |
| --- | --- | --- | --- |
| Movement | Character body, collision, stamina | Mouse and keyboard, gamepad | Stick locomotion with snap or smooth turn; teleport as a comfort option |
| Interaction | An interactable interface: use, take, open, talk | Crosshair raycast and a key; hold to grab, carry, rotate and throw objects | Physical grab with either hand, two hands for heavy objects; ray pointer for distant targets |
| Combat | Hit resolution, damage, stamina costs | Animated swings on input | Real swing motion: the weapon is a physical object in the hand, and its contact, speed and direction feed the same hit resolution |
| Inventory and menus | Data model and actions | Screen-space panels | World-space panels on the off hand; body slots for quick items |
| Map and journal | Discovered locations, known history | Full-screen map | A held map and book the player opens |
| Dialogue | Topic and response model | Screen-space list | Floating panel near the speaker, selected by ray |
| Spellcasting | Known spells, mana, cast resolution | Quick slots and crosshair aim | Spell bound to a hand, aimed by pointing; gesture casting is an open question |

**VR melee.** Melee in VR depends on the player's real swing, in the manner of modded Skyrim VR.

- **Contact decides the hit.** The weapon has a collision shape, and a hit lands where and when it touches the target. There is no attack button.
- **Motion decides the damage.** Damage scales with weapon speed at contact, the weapon's mass and type, and the character's skill. Slow touches and wrist flicks fall below a speed threshold and do little or nothing.
- **Direction matters.** A thrust and a slash are told apart by the motion relative to the blade, so weapons behave according to their type.
- **Blocking is positional.** A shield or weapon blocks when it is physically between the attacker's weapon and the player.
- **Stamina still applies.** Each swing above the threshold costs stamina, which keeps flailing from beating measured play.
- **Same rules underneath.** Flat-screen attacks produce the same contact, speed and direction values from their animations, so both modes share one damage model and stay balanced against each other.
- **Bows and thrown objects** are also physical: draw length and release set the arrow's speed, and any held object can be thrown.

Rules that keep the two in step:

- Game logic never reads raw input. It reads actions such as move, interact and attack, which each rig produces.
- Interface logic is separated from its view. Each screen has one model and two views.
- Every milestone's exit criteria are checked in both modes.

Performance targets: 90 Hz in VR on the development machine with no dropped frames while streaming, and 60 Hz or better on flat screen. The VR budget sets the limits for draw calls, shadow distance and vegetation density; flat screen raises them through settings.

## 9. RPG systems

The first version keeps the ruleset small so effort goes to the world. Each system below is the minimum that makes exploration meaningful.

- **Character.** Three attributes (might, agility, will), skills that improve with use, and levels that grant perk points. No classes. Details below.
- **Combat.** Real-time melee and bows with stamina. Light and heavy attacks, block, dodge. Enemies have simple perception and a small set of behaviours.
- **Inventory and equipment.** Weight-limited inventory, equipment slots, item quality tiers. Every loose object in the world is an item that can be carried or stowed. Named items can carry a history record.
- **Dialogue.** Topic-based underneath, with a local LLM phrasing the lines. An NPC's topics come from what that person would know: their settlement, their faction, nearby sites, recent events. Details below.
- **Quests.** Instantiated from `quest_hook` rows. Initial templates: recover an item, clear a lair, find a lost person or place, deliver news.
- **Knowledge.** A journal that fills in as the player learns history from books, inscriptions and talk. Learning a fact can reveal a site on the map.
- **Death and saving.** Save anywhere outside combat. Death reloads the last save.

**Peoples and creatures in play.** Who and what the player meets in a place follows from the database: a settlement's racial mix, a region's beast populations, a lair's named occupant. NPC attitudes toward the player's race, and toward each other, start from the race and faction relations that history produced. The player's own race feeds into those attitudes, as described next.

**Player race.** The player chooses any of the six races at character creation, including goblin and orc. The choice leaves the generated world untouched: the same seed gives the same history and the same places whoever walks through them. What changes is how people react.

- **Disposition.** Every NPC has a disposition toward the player that starts from the relation between their race and the player's, as history left it. An elf-founded town that fought goblins for a thousand years is cold to a goblin player.
- **Local variation.** Disposition is then adjusted by the settlement's racial mix and its own history, the NPC's faction, and the NPC's personal record. A mixed trading town is more tolerant than an isolated hold.
- **Effects.** Disposition sets the tone of dialogue, how much an NPC will share, prices, and which services and quests are offered. Low disposition usually means a cold reception, being shunned or refused service. Attack on sight is rare and needs a fresh cause, such as a raid or battle by the player's people against that settlement within about the last ten years; the window is a tuning value.
- **Earned standing.** The player's deeds move disposition over time, per settlement and per faction, so a shunned outsider can win acceptance and a welcome one can lose it.
- **Dialogue.** Disposition and its reasons go into the NPC's fact sheet, so the wording reflects both the attitude and the history behind it.
- **Start.** The player begins in or near a settlement where their race is present, when the world has one.
- **Mechanical differences.** Races differ in small starting skill leanings and one or two traits. No race is locked out of any skill, school of magic or quest.

Progression, magic and dialogue are specified in the subsections below.

### Progression

Skills rise through use, and levels add deliberate choices on top. The two layers answer different questions: use decides what you are good at, and perks decide how you play it.

- **Skills.** Each skill gains experience when used successfully against a meaningful challenge. Skill level scales the basic numbers: damage, cost, success chance.
- **Starting skill list.** Blades, blunt weapons, archery, block, armor, athletics, stealth, speech, lore, arcana (spell research), and one skill per school of magic.
- **Character level.** Total skill gains fill a level bar. Each level gives one attribute point and one perk point.
- **Perk trees.** Every skill has a small tree of perks gated by that skill's level. Perks change how a skill works, such as a new move, a new spell form or a cheaper cost, and avoid flat percentage bonuses.
- **Limits.** Skills cap at 100. Perk points are scarce enough that one character cannot fill every tree.
- **Training and books.** Trainers and skill books give experience in a skill, with a cap per level, so exploration feeds progression.

**Traits at character creation.** Borrowing from Daggerfall, the player may take optional advantages paid for with disadvantages. Examples: a larger mana pool with no regeneration in daylight, resistance to one element with weakness to another, or faster skill growth in one area and slower in another. Traits are defined in data files and are limited in number.

### Magic

Magic is a major system with two sources of spells: fixed spells learned from books found in the world, and new spells the player designs through research. Both are built from the same components, so one ruleset covers them.

**Anatomy of a spell**

| Component | What it sets | Examples |
| --- | --- | --- |
| School | Which skill governs it | Elemental, warding, restoration, conjuration, illusion, necromancy |
| Effect | What it does | Combat: damage, heal, shield, summon, slow, fear, raise dead. Utility: light, detect, open lock, levitate, slowfall, water breathing, recall |
| Element | The damage type, for effects that deal damage | Fire, frost, shock, poison, pure magic |
| Form | How it is delivered | Self, touch, bolt, cone, burst, rune placed on a surface |
| Parameters | How much and how reliably | Magnitude, duration, area, range, chance of success |
| Scaling | How each parameter grows | A base value plus growth with the caster's school skill |
| Cost | What it takes | Mana and cast time, both computed from the parts above |

**Two sources: arcane and divine** (Paul, December 1, 2026)

|  | Arcane | Divine |
| --- | --- | --- |
| Comes from | Study | A god, through membership in a faith or cult |
| Learned by | Books, the college of mages, research | Rank in the faith; prayers are granted |
| Can be researched | Yes | No |
| Powered by | Mana | Favour |
| Lost if | Never | The player leaves the faith or acts against it |

- **Schools by source.** Elemental, illusion and conjuration are arcane. Restoration is divine and comes from good and neutral gods; necromancy and curses are divine and come from evil gods. Warding is shared and can be had from either source.
- **Healing is exclusive to faiths.** No arcane spell heals. Good and neutral gods heal through restoration, evil gods through dark healing. A caster without a faith relies on potions or a temple.
- **Domains.** Each god has a domain in the world file, and a faith grants a few prayers particular to its god beside its school, so the choice of faith matters.
- **Favour.** Divine magic is powered by favour, a resource separate from mana. Rising in the faith's ranks raises how much favour the player can hold, and favour is built up through the faith's work: its tasks and its quest line, with prayer at a shrine and offerings as lesser sources. The grant is a standing arrangement; no god steps into the present-day world.
- **Rank unlocks prayers.** Higher standing opens stronger prayers. Skill in a divine school still grows by use.
- **Both paths at once.** A player may study at the college and serve a faith together and so hold both kinds of magic. It takes more time, since each has its own ranks, work and skills.
- **One faith.** A player holds one faith, so healing from a good or neutral god and necromancy from an evil one do not combine.
- **Evil gods' healing.** The faiths of evil gods grant dark healing: vampiric prayers that mend the caster by drawing life from another. It builds on necromancy and is governed by that school's skill, so followers of evil gods have healing of their own and it comes at someone's cost.

The fixed spells, casting rules and research below describe arcane magic. Prayers use the same anatomy and the same cost formula, with favour in place of mana, and cannot be researched.

**Fixed spells from books**

- A fixed spell is a named, authored combination of components. Some are common; others were invented by a figure in this world's history and carry that record.
- Spellbooks are items placed by history: in mage towers, libraries, tombs of known casters, cult sanctums and merchants' stock.
- Reading a book teaches its spell if the reader's school skill meets its requirement. A book beyond the reader stays readable later.
- Learning a spell also teaches its components, which is how research material is gathered.

**Casting**

- Mana comes from will and regenerates over time. Cast time and mana cost fall as school skill rises.
- Spells are equipped to a hand or a quick slot. Each effect carries the chance of success its designer gave it, so a spell can be strong and unreliable or modest and dependable.
- Enemies and NPC casters use the same spells and rules as the player.

**Ideas adopted from Daggerfall's spellmaker**

- **Spells grow with the caster.** Each parameter is a base value plus growth with school skill, so a spell learned early stays useful instead of being replaced every few levels.
- **Chance as a lever.** Chance of success is a parameter with a cost like any other. Lowering it frees budget for magnitude or duration.
- **Elements and resistances.** Element is chosen separately from school. Races, beasts and monsters have resistances and weaknesses by element, defined in data files.
- **Utility magic for exploration.** Levitate, slowfall, water breathing, open lock, light and detect give casters their own ways through the world and its dungeons. Level and dungeon generators must allow for them.
- **Recall.** The caster sets an anchor and later teleports back to it. This is the game's fast travel for those who have the spell; there is no map-click travel.

**Spell research**

Research lets the player compose a new spell from components they know, inside hard constraints.

1. **Compose.** Pick one effect, one form and, for damage, one element the player knows. Then set each parameter's base value, its growth with skill, and the chance of success.
2. **Budget.** Every choice costs power points. The total may not exceed a budget set by arcana skill and the relevant school skill.
3. **Compatibility.** A rules table says which effects work with which forms and schools. Illegal pairs cannot be selected.
4. **Derived cost.** Mana and cast time come from one formula over the components. The player cannot set them directly.
5. **Work.** Research takes in-game time, reagents and a suitable place such as a library or a tower. The best places belong to mage orders that history produced, and access depends on the player's standing with them. Harder designs take longer and can fail, with partial knowledge kept.
6. **Result.** The new spell is named by the player, stored in the save file, and can be written into a book.

Constraints that keep research in check: one effect per spell at first, with a perk unlocking a second; parameter caps per school skill; and the same cost formula for fixed and researched spells, so a researched spell cannot undercut an equivalent fixed one.

All schools, effects, forms, compatibility rules and formula constants live in data files.

### Townspeople

Every named NPC in a settlement has a record, generated from the settlement's site plan and a seed, so the same world always holds the same people.

**The NPC record**

- **Identity.** Name from their culture's name lists, race, age, and household: who they live with and are related to.
- **Role.** Occupation, workplace building and home building. Roles follow the settlement's kind, size and resources: a mining town has miners and smiths, a fen village has fishers and reed cutters.
- **Schedule.** A daily timetable of blocks (work, meals, tavern, temple, sleep) drawn from a template for the role, with small per-person shifts and a weekly variation such as a market day. A blacksmith works the smithy by day and goes home at night.
- **Temperament.** A few seeded traits, among them how open the person is to strangers.
- **Knowledge.** Which local events and people they know about, for the fact sheet used in dialogue.

**Schedules are timetables.** An NPC's place is a function of the time of day, so the game puts everyone where they belong when the player arrives, with no simulation of the town while the player is away. Bad weather, danger and festivals interrupt the timetable. All six races keep the same daytime hours for now; night-active goblins and orcs were considered and set aside as more trouble than they are worth.

**How many people are realized.** On the player's first visit the game generates full records for up to about two hundred residents, starting with those whose roles the settlement needs. The rest of the recorded population appears as background figures. A background figure the player engages with gets a full record at that moment, drawn from the same seed, and keeps it.

**Attitude, person by person.** An NPC's disposition (see Player race above) is the sum of five layers, and each layer carries a reason the NPC can voice:

| Layer | Source | Example |
| --- | --- | --- |
| Their people's view of the player's | Race relations at the present year | Elves and goblins have hated each other for 2,000 years in this world |
| Local history | Events at this settlement | The town was sacked by goblins 80 years ago, or it has a goblin quarter and is used to them |
| The individual | Temperament, role and personal history | An innkeeper or trader is more tolerant, a guard less; someone lost family in a raid |
| The player's deeds | Reputation earned in play | The player cleared the lair that threatened the town |
| The moment | Current behaviour | Weapon drawn, caught stealing |

The individual layer is a bell-shaped spread around the settlement's baseline, with its width set per race in data. A goblin player in an elven town meets mostly cold receptions, a few people openly hostile and a few willing to deal fairly. Earned reputation can in time outweigh race.

**The range of receptions.** A cold reception is what a player meets among a people who are enemies of their own, such as a goblin among elves. It is one end of a range:

- **Own kind and friends.** People are warm to a player of their own race or of a friendly one. Elves are quite welcoming to an elf or a faerie.
- **Neither friend nor enemy.** The reception follows the host race's general manner toward outsiders, a value set per race in data. Dwarves are somewhat suspicious of all outsiders; humans are relatively gregarious; elves are reserved; faeries are shy and hard to find; goblins and orcs are rough with everyone, their own kind included.
- **Enemies.** Usually cold, and hostile only with a fresh cause as described under Player race.

Which peoples count as friends and enemies comes from the world's race relations, so it can differ between worlds.

**Memory of the player.** An NPC remembers their dealings with the player: what was said, trades, favours, slights, tasks given and how they ended. The memory is kept in the save file, moves that NPC's disposition, and goes into their fact sheet, so a person the player has dealt with for a long time becomes distinct from their neighbours.

**Quest givers.** Few townspeople have a task for the player: about three in a village, eight in a town and fifteen in a city, as tuning values. Each task is offered once and no two in a settlement are alike. What most townspeople give is talk: rumours of quest hooks, of the quest lines, of the great matter and of places nearby, told in conversation or overheard, as section 5 sets out. A task grows out of the NPC's role and the world around them, and its target is a real place or people in the world file. A blacksmith might need mithril for an important weapon and send the player to the nearest dwarven hold that mines it. Relations between the peoples involved, the road there and what lives along it all come from history, so the same kind of task plays differently in each world.

### Guilds

Six guilds of four kinds cut across realms, and the player can join them. The same four kinds exist in every world:

| Kind | Work |
| --- | --- |
| Company of arms | Fighting for hire, guarding, hunting monsters |
| College of mages | Study and teaching of magic, spell research |
| Thieves | Theft, smuggling, information |
| Assassins | Killing for pay |

- **Made by history.** Each guild has a founding place and year, a founder who is a figure in the chronicle, and chapter houses in settlements. Its name is generated per world from the founding culture's name lists, such as "the Company of the Grey Shield". The factions stage of the history simulation creates them (section 5).
- **Local guilds.** Besides the six guilds of history, towns have craft and trade guilds of their own, one or two in a town and more in a city. They belong to the town’s fabric and are separate from the six. The player cannot join one as a faction. Local guilds give work through the townspeople’s tasks (commissions, deliveries, disputes), and training and better prices once the town thinks well of the player.
- **Chapters.** At the present day every standing capital holds the two guilds of its side and the thieves and the assassins, unless it drove one of them out in the last 300 years. Other settlements have some or none by size, and small places usually have none. A guild's reach follows trade, alliance and vassal links, so its map is explained by the world's past. A guild may have been driven from a realm and be barred from it, or have come back.
- **Two systems.** The company of arms and the college of mages span the realms of the good and neutral peoples. Goblin and orc realms have their own counterparts to those two, separate organisations with their own names, ranks and quest lines, such as a war band where the others have a company of arms. The thieves and the assassins are single guilds that work across both sides. A world therefore has six guilds and six quest lines. In a world where one side has no people, that side's guilds were founded by renegades of the other side.
- **Rivalries.** The guilds are rivals, and a player belongs to one at a time. Thieves and assassins sit closest to each other and still do not mix well. Quitting a guild is final for that guild and opens the others to the player.
- **Ranks.** Advancement needs both skill levels and completed work, which ties the guilds to progression by use.
- **Membership and attitude.** Fellow members treat the player better whatever the player's race. Membership is one more layer of disposition. Joining depends on disposition as well, with no bar by race: a goblin who wins the good opinion of a human or elven chapter can join it, which in practice takes a charismatic or lucky character.
- **Hidden guilds.** Thieves and assassins have no sign on the door. The player finds them through NPCs who trust them, or by being noticed for their crimes.

**Quest lines, written once per world.** Each guild has one bespoke quest line, written after history is finished by the enrichment pass of section 14 so that it ties into that world's past:

1. **Dossier.** The game builds a brief for the guild: its history and founder, its chapters, and candidate figures, sites, monsters, ruins and rival realms.
2. **Plan.** The model returns a structured plan, constrained by a grammar: an arc of about fifteen to twenty quests in three or four acts, with turns of fortune, a rival or a betrayal inside the guild, and an ending that changes the guild and the player’s place in it. A quest may run through several stages and places. Each quest is built from a fixed library of quest forms (fetch, escort, hunt, investigate, infiltrate, steal, defend) with targets chosen from the dossier. The model also writes the prose: briefings, letters, rumours and the ending.
3. **Validation.** The game checks that every target exists and can be reached and that every stage can be completed. A failed plan is retried, then replaced by the fallback.
4. **Storage.** The result goes in the lore file beside the world file, so the world itself stays bit-identical.

With no model, a rule-based writer builds each arc from the same quest forms with plainer text, so every world has quest lines. Claude gives the richest result and a local model a middling one.

**Guild work.** The game has no endlessly repeating jobs that differ only in their target. Besides its quest line, a guild has a small, finite set of jobs by rank. Each is bound to a particular fact of the world, such as a named lair, a real debt or a road given up, and is offered once; when they are done, they are done. They use the same quest forms and the same generator as the townspeople's tasks.

### Knightly orders and faiths

Beside the six guilds, a world has knightly orders and faiths the player can join (Paul, December 1, 2026).

**Knightly orders**

- **Sworn, where the company of arms is hired.** An order is sworn to a realm, a god or a cause and stays with it.
- **Founded in history** by a ruler, a recorded hero or a god's champion, for one of six charges that are also its oath: a border, a pass, a god, a sealed horror, a relic, or the hunt of monsters. Every people founds orders, and every world has at least one. An order strengthens the realm it serves in battle near its own seat. The factions stage creates them with the guilds.
- **Reach follows the founding story.** Most orders belong to one realm. An order sworn to a god or a cause may cross realms where its founder's or its god's story makes sense of it.
- **A seat of its own.** Each order holds a fortress or chapter house as a site, built in its race's kit.
- **Orders can outlive their realm.** An order whose realm fell may still guard a ruin or serve in exile.
- **Each people's own form,** such as elven wardens, a dwarven oath-guard, or a chieftain's sworn band among goblins and orcs.
- **A road to the ruler.** Rank in a realm's order counts toward an audience with its ruler.

**Faiths**

- **Religions** are the open worship of a people's gods, with temples in settlements. Joining is easy where the player's people are welcome.
- **Cults** are hidden worship of a god the realm forbids, such as an evil god's following inside a good realm. They are found as the thieves and assassins are, through trust or notoriety.
- **Made by history.** The pantheon stage of phase P5 creates the fifteen gods and their followings. The world file records every following as a cult. In play a following taken up as a realm's faith is a religion, and one in hiding, in a town of a realm that forbids it or at a sanctum in the wild, is a cult. A realm may have changed its religion in history, and the faithful of an uncovered cult may live on at a refuge in the wilds. Temples destroyed in sacks, shrines marked by a god's act and cults driven from cities are the material of their quest lines.
- **The gods are distant.** In the present day a god does not act in the world. What a faith gives its members beyond standing is magic, set out under Magic.

**Membership.** Orders and faiths are separate from the guilds and from each other: a player may hold one guild, one order and one faith together, unless alignment or the story rules a pairing out, as an order sworn to a good god rules out an evil god's cult.

**Quest lines.** Each order and each faith has a quest line, written by the same process as the guild lines and of the same length and depth. It is written on demand when the player joins, as a ruler's line is written at the first audience. This is a trial arrangement, to be judged by how well it works.

### Rulers and their realms

Every realm standing at the end of history has a living ruler the player can meet.

- **Rulers are figures.** The figures stage of phase P5 names the ruler of every living realm at the end of history. A realm's reigns are counted, and a ruler becomes a recorded figure by a deed: founding the realm, declaring a war, betraying an ally, sharing or withholding spoils, a disputed succession, or reigning at the end. The present ruler therefore has a founder and a few notable predecessors in the chronicle, typically three to eight recorded rulers per realm. The generator records no families.
- **Seats.** The ruler holds court in a seat at the realm's capital, built in that race's kit under the style layers of section 7: a castle, a tower, a hall or whatever that people builds. The seat is a landmark of the capital's site plan. Lesser holdings of the realm, such as border towers and forts, follow the same kit.
- **Audience.** Reaching the ruler takes standing with the realm. Disposition, deeds and guild rank all count, and a player of an enemy people has the hardest road.

**The ruler's quest line.** Each realm has one quest line given by its ruler, written once per world by the same process as the guild quest lines above (dossier, structured plan, validation, lore file, and a rule-based writer when there is no model). It is shorter than a guild line, about eight to twelve quests. Its dossier is the realm's own history: settlements lost and who holds them now, old enemies and grudges, claims never won, allies, and things of value left behind. An elven realm that has lost several towns might ask the player to drive out the monsters that took one of its cities and bring back what was left there. Where a line needs a ruler's family or the predecessors history did not record, the quest writer supplies them in the lore file, held to what the world file states: the count of reigns, the recorded rulers and their years, and the realm's events.

- **Written on demand.** A ruler's line is written when the player first gains an audience with that ruler, by Claude or the local model, whichever the player has set up, and then kept in the lore file. A world with ten realms therefore costs nothing for the rulers the player never meets. The guild lines are still written at world creation.
- **Rival realms.** Working for a realm's enemy lowers the player's reputation in that realm. Its ruler turns cold or hostile, which in practice closes that ruler's quest line. No separate rule forbids serving two rulers; disposition does the work.
- **Artifacts.** Ruler lines send the player after artifacts: a realm's lost regalia or relic is a grievance history records. A court under a corrupting relic may ask to be rid of it, and carrying the relic off lifts the corruption by the same rule history used.

The world file stays frozen during play. What the player changes through these quests, such as a ruin cleared and resettled, is recorded in the save file.

**Quests that history sets up**

- **Unmaking an artifact.** Since history never destroys an artifact, unmaking one, for instance to save a town or city, is a quest line the game can offer.
- **Sealed horrors.** A horror sealed under a hold stays sealed unless the player chooses to open it or a quest sends them there.
- **What townspeople know.** A figure who saw through a dark relic and cast it out, and a ruler's dark deed, are among the facts townspeople talk about.

### Local LLM dialogue

NPC conversation is driven by game facts and phrased by a small language model running on the player's machine. The game decides what an NPC knows and what a conversation can change; the model supplies the wording and personality.

How a line is produced:

1. **Fact sheet.** The game builds a short brief for the NPC from `world.db` and the save: identity, race, role, settlement, faction, mood toward the player, and the specific facts they know.
2. **Player input.** The player picks a topic or, on flat screen, types freely. Free text is first mapped to the closest known topics.
3. **Generation.** The model writes the NPC's reply from the fact sheet, the topic and the recent exchange. Output is constrained by a grammar to a small structure: spoken text plus an optional intent.
4. **Intents.** Anything with a game effect (offer a quest, reveal a site, trade, refuse, end the talk) is an intent the game validates and executes. The model's prose alone never changes game state.
5. **Streaming.** Text streams into the dialogue panel as it is generated.

Rules:

- **Grounded.** The prompt tells the model to speak only from the fact sheet. Facts that unlock content (a site location, a quest) come from intents the game checks against the database.
- **Always optional.** A template renderer produces every line without a model. It is the fallback when the model is disabled, missing or too slow, and it is what milestone 7 ships.
- **Local only.** Dialogue during play makes no network calls, and models are files the player can swap. The optional enrichment in section 14 is the only feature that may use a hosted model, and only at world creation or when a ruler's quest line is written at the player's first audience.
- **Off the frame path.** Inference runs on its own thread with a bounded share of GPU memory, or on CPU, so VR frame rate holds while an NPC is talking.
- **Not part of world determinism.** The world is reproducible from its seed; NPC phrasing may vary between runs.
- **Memory.** Each NPC keeps a short summary of past talks with the player in the save file.
- **A helper model.** A very small model runs beside the dialogue model, on the CPU. It sorts what the player said into known topics and intents and picks which memories go on the fact sheet. The dialogue model only writes the line.
- **Recent events.** The fact sheet carries what has lately happened nearby, from the event records of the save file, so an NPC can speak of a lair cleared or a ruler killed.
- **Overheard talk.** NPCs talk to each other, and the player overhears them. Their lines are written ahead of time, while the player approaches. Conversation and overheard talk are how rumours reach the player.

Implementation: llama.cpp linked into the C++ GDExtension, loading quantized GGUF models. The default model should be small, in the 1 to 4 billion parameter range, and chosen by test at milestone 8. One model instance serves all NPCs; only the fact sheet changes.

**Voice, later.** Voice is a separate milestone after the first playable version. Speech-to-text turns the player's speech into the same free-text input, and text-to-speech reads the NPC's reply with a voice picked per NPC from race, sex and age. Candidates to evaluate are whisper.cpp for speech-to-text and a local neural text-to-speech engine such as Piper. Newer Piper and espeak-ng are GPL-3: a distributed build that links them becomes GPL-3 as a whole, while the project's own source stays MIT. Running the voice engine as a separate process avoids that. Voice matters most in VR, where typing is awkward. NPCs speak from a fixed cast of about 30 to 40 voices, by people, sex and age. Each NPC is given one voice with a small offset of pitch and pace, stored with the NPC, and goblins, orcs and faeries get a processing chain on top. Common barks, such as greetings and combat shouts, are made ahead of time with a larger model; live dialogue is spoken sentence by sentence by a small model that can run on the CPU, since in VR the GPU is full. The voice model and its voices must be free for the project to ship, and no voice is cloned from a real person without that person’s consent.

## 10. Tech stack and repository layout

All code is C++20. The generator is a library with a command-line front end, and the game is a Godot 4 project whose logic lives in a C++ GDExtension that links the same library.

| Piece | Choice | Notes |
| --- | --- | --- |
| Engine | Godot 4.7.2 with godot-cpp 10.0.0 and Terrain3D 1.1.0 (vendored in extern/terrain3d/ with its compatibility header), the newest stable Godot that Terrain3D supported when pinned | Forward+ renderer; OpenXR from core |
| Generator language | C++20, CMake | No engine headers in the core library |
| Game code | C++ through GDExtension for gameplay, interface logic and generation | No GDScript; Godot scenes and resources hold layout, assets and tuning data |
| Database | SQLite, bundled | One writer (generator), read-only in game |
| Terrain | Terrain3D plugin, to be confirmed in milestone 2 | Fallback: custom chunk meshes |
| Tests | doctest for the generator and the game library; one headless check scene per Godot screen, run as a test wherever the pinned editor is available | Golden-seed tests for determinism |
| Build and CI | CMake presets; GitHub Actions on Linux and Windows | Linux is the primary development platform |
| License | MIT | Open source with no plan to sell; the repository is public. Godot and Terrain3D are MIT as well |
| NPC dialogue | llama.cpp linked in C++, small quantized GGUF model | Grammar-constrained output; template fallback; voice engines evaluated at milestone 9 |
| Physics | Jolt, built into Godot 4 | Many sleeping rigid bodies per interior; awake-body cap tuned for VR |
| Data files | TOML | Hand-edited definitions for races, beasts, monsters, cultures, biomes and event rules; SQLite is for generated output only |
| Dependencies | Vendored in extern/ at pinned versions | SQLite 3.54.1, doctest 2.5.3, toml++ 3.4.0 and stb\_image\_write 1.18, with checksums in extern/README.md; builds work offline. Changing the SQLite version or its compile options is treated like a schema change |
| World viewer | Built in Godot through the C++ extension | Map layers, timeline, entity and event browser; later the create-world screen and in-game map |
| Narrative enrichment | Claude through the API, or a local model through llama.cpp, or none | Optional, at world creation only; output is a separate lore file and never the world file |

```
the-unmapped/
  worldgen/            C++ library, no engine dependencies
    include/worldgen/  public API
    src/geo/           elevation, hydrology, climate, biomes
    src/history/       entities, tick loop, events
    src/derive/        sites, dungeons, quest hooks
    src/db/            schema, writers, readers
    tests/
  tools/
    worldgen-cli/      generate, render, report, hash
    (the world viewer lives in the Godot project, under game/viewer/)
  gdext/               C++ GDExtension: world readers, runtime generators, gameplay, LLM dialogue
  game/                Godot project: scenes, assets and data, no scripts
    core/              actions, entities, save system
    world/             chunk manager, terrain, scatter, settlements, dungeons
    rigs/flat/
    rigs/xr/
    ui/models/         one model per screen
    ui/flat/
    ui/xr/
    data/              biome rules, races, beasts, monsters, culture and quest templates, spell components, perk trees, name tables
  docs/                this design doc, schema reference, decisions log
  CLAUDE.md            build commands, conventions, test instructions
```

Conventions for the handoff:

- Content rules live in TOML data files under `game/data/` and `worldgen` config, so tuning does not need a rebuild.
- `worldgen-cli generate --seed N --out world.db` must work before any game code depends on it.
- `worldgen-cli render --db world.db --layer biome --out biome.png` gives a quick visual check of any layer.
- Every generator stage has a golden-seed test that compares a hash of its output.

**Build output stays outside the source tree.** The working checkout may sit in a synced folder, so nothing generated is written into the repository.

- Build trees, generated worlds, images and reports go under a build root: `$HOME/.cache/the-unmapped/` by default, and `%LOCALAPPDATA%\the-unmapped\` on Windows.
- Build trees are at `build/<source directory name>/<preset>/` under that root, so each git worktree gets its own.
- `UNMAPPED_BUILD_ROOT` overrides the root. CMake presets cannot read an optional variable, so it is applied with `cmake --preset P -B "$UNMAPPED_BUILD_ROOT/build/P"`.
- In-source builds are refused by the top-level CMake file.

**Numbers in data files.** The TOML loader rejects floating-point literals. Fractions are written as quoted decimal strings such as "0.35" and parsed by project code into fixed point; integers stay plain TOML integers. Further loader and command-line details are in `docs/specs/p0-03` and `p0-04`.

**World viewer.** A viewer for generated worlds is built in Godot as the first thing in the C++ extension. It proves the extension build, the `world.db` reader binding and the pinned engine version long before gameplay work starts.

- **First version:** 2D map with switchable layers (elevation, rivers, climate, biomes, regions, territory), settlements and sites as markers, a timeline scrubber that shows the world at any year, and a browser for civilizations, figures and events with their causes.
- **By zoom:** crowded markers show as one group with a count when zoomed out and separate when zoomed in, and lines keep a constant width on screen.
- **Later:** the create-world screen and the in-game map grow out of the viewer. The 3D terrain preview is its own track (section 13), with its code under gdext/src/terrain/, its scene under game/viewer3d/ and its vendored art (about 255 MB) under game/assets/, each asset with a licence manifest and a generated credits file.
- **Guardrails:** `worldgen` and `worldgen-cli` never depend on Godot. The command-line tool exports map images and a text history report from the start, for automated tests and for use before the viewer exists.

**Viewer v1 decisions.**

- **The library answers, the viewer draws.** `worldgen` exposes the layer catalogue, region names, and a read-only timeline over history: who holds each region in a year, settlement states, relations, and the events of a year or an entity. Event text is rendered in `worldgen`. The extension reads history only through the library, so the viewer and the history report cannot disagree.
- **Opening view.** The viewer opens at the present day.
- **Colours.** Each race has a hue family and each civilization a shade within it.
- **Markers before phase P6.** Until sites exist, markers show settlements, ruins, passes and the places of the year's events. Figures appear in the browser once phase P5 provides them.
- **History movie.** The last stage of the viewer phase plays history on the 2D map: play, pause, speed, skipping quiet years, with the year's sentences beside the map. Recording uses Godot's Movie Maker mode, and the project builds no video encoder of its own.
- **Walkthrough world.** The exit check for the viewer phase is walked through on seed 42 at the default map size.

**Running Godot.** Godot is always run on a copy of the project assembled under the build tree, holding links to the entries of `game/`, the extension's built library, and Godot's own cache. `game/` is never opened directly, which keeps generated files out of the repository. The extension is an optional part of the build, off by default, so `worldgen` and `worldgen-cli` never need Godot.

**Working in C++ only.** Building the viewer showed what the no-GDScript rule costs, and the rule stays.

- Everything Godot can see (methods, signals, properties) needs hand-written registration, and scenes are wired to code by node name, checked only at run time.
- Iteration is rebuild and restart, with no hot reload. godot-cpp adds about 1,100 files and three minutes to a clean build, so a compiler cache matters.
- Layout bugs can pass a headless pixel check and show only in a window.
- Sanitizer builds of the extension cannot load into the stock editor.

The response: every screen gets a headless check scene from the start, continuous integration budgets time and a compiler cache for godot-cpp, and hot reload is revisited when gameplay iteration begins.

**Tuning is data.** Generator tuning lives in `game/data/worldgen/`, one file per stage, and its content hash is written into every world. Changing shipped tuning therefore changes every world file: it bumps the generator version and re-records all golden hashes. Algorithm tests use a frozen copy of the tuning so that tuning work does not disturb them.

## 11. Milestones

Milestones run in order, and each ends with something that can be checked. The generator in milestones 0 and 1 needs no game engine. The Godot viewer is built alongside it as the first use of the C++ extension.

| # | Milestone | Exit criterion |
| --- | --- | --- |
| 0 | Geography generator | `worldgen-cli` writes a `world.db` with all geography layers; maps look plausible in image export and in the Godot viewer; the same seed gives an identical file hash on Linux and Windows |
| 1 | History generator | Default settings (6,000 years, about 1,200 simulated) generate in under 2 minutes; races appear in the fixed order; all six races, the gods, beasts and monsters take part; the event log reads as coherent history in the viewer's timeline and browser; sites and quest hooks are derived; golden-seed tests pass |
| 2 | Walkable terrain | Godot streams chunks from a `world.db`; the player can cross the map on flat screen without hitches; terrain sits behind its interface and the fly-across test passes on flat screen |
| 3 | VR parity | The same build starts in VR or flat; the fly-across test holds 90 Hz in VR, which confirms the terrain approach or triggers the switch; action layer and both rigs in place |
| 4 | Biomes and wilderness | Six biomes with generated materials, rocks and vegetation, plus scatter, rivers, lakes and roads; settlements appear as placeholder markers at correct locations |
| 5 | Settlements | One generated city and several villages with exteriors, enterable interiors furnished with physics objects, and placeholder inhabitants |
| 6 | Dungeons | Graph-based dungeons for two origin types, enterable from the world, with locks, keys and a goal room; rooms are full of physics objects that can be grabbed in both modes while VR holds 90 Hz |
| 7 | Core play | Combat, book-learned spells, skill progression with perks, inventory, dialogue and saving work in both modes against placeholder enemies and NPCs |
| 8 | History in play | Quests instantiate from hooks; books and dialogue render real history; a local LLM phrases NPC text dialogue from fact sheets with the template fallback intact; journal reveals sites. First playable version complete |
| 9 | Voice dialogue | The player speaks to NPCs and hears replies, all on local models, in both modes; VR holds 90 Hz while an NPC is speaking |
| 10 | Spell research | The player composes, researches and casts a new spell within the budget and compatibility rules; a researched spell never beats the cost formula |
| 11 | Narrative enrichment | A lore file with validated quest lines and chronicles is produced by Claude and, in reduced form, by a local model; the game plays the quest lines; a world with no lore file still plays fully |
| 12 | Divine script (experimental) | A scripted world is reproducible from seed, settings and script, and the world critic judges scripted worlds against unscripted ones |

Milestones 0 and 1 carry the most design risk, since they decide whether generated history is interesting. Milestones 2 and 3 carry the most technical risk. Milestones 9 and 10 are independent and can run in either order.

## 12. Open questions

These need a decision before or during the milestone noted. Defaults in this doc stand until changed.

Decided so far:

- **Name:** The Unmapped.
- **Language:** C++20 for everything, with no GDScript.
- **World size:** 16 km on a side by default, user-set at world creation.
- **History:** millennia deep, 6,000 years by default, simulated in active phases with quiet intervals between. Span and detail are user-set.
- **Inhabitants:** six races created by the gods in a fixed order (elves, goblins, dwarves, faeries, humans, orcs), plus beasts and monsters, all active in history and in play.
- **Living world:** frozen during play. History mode is a later feature, and the save format keeps it possible.

* **Repository layout:** the layout in section 10 replaces the existing skeleton.
* **World viewer:** built in Godot through the C++ extension, with image and report export from the command-line tool.
* **Scale:** compressed, with abstract simulated populations and a scaled-down playable world.
* **Determinism:** byte-identical world files on every supported platform and compiler.
* **Race timing:** a long elven age, then races arriving progressively closer together.
* **Data files:** TOML.
* **Dependencies:** vendored in `extern/` at pinned versions.
* **Also decided:** any of the six races is playable; first person only; physical object interaction and swing-driven VR melee; PC VR only; semi-realistic art direction with generated assets wherever possible.

- **License:** MIT, open source, with a public repository.
- **Phase P0 outcomes:** the numeric core, schema approach, data-file number format, pinned dependency versions and build-output rule are recorded in sections 4, 6 and 10.

* **Mountains:** dramatic ranges with natural passes; some high ground is unwalkable until history builds a way through.
* **Climate:** a cool northern land, one prevailing wind per world, and a per-world temperature shift.
* **Biomes:** nine natural biomes plus blighted waste.
* **Resources:** five absolute scores including forage, with habitability treating fresh water as a necessity.
* **Regions:** about 2 km² each, land only, named from hand-written lists with one plain compass name per kind of land.
* **Engine:** Godot 4.7.2 with godot-cpp 10.0.0; C++ only is confirmed after the viewer work.

- **Narrative enrichment:** an optional pass at world creation writes quest lines and lore to a separate file, using Claude, a local model, or neither. A divine script is a later experiment. Details are in section 14.

* **Geography approved:** phase P1 was approved on November 19, 2026, with the default map as the reference size for history.
* **History core:** limited wars fought for a claimed region, a cost for every lost war, revenge claims, flight in place of extinction, hidden faeries, and orcs that awaken with a quarrel. Details are in section 5.
* **Events:** stored as facts and rendered from templates the world carries.
* **Names:** ASCII, unique, filtered for crude and modern-sounding words, with ordinary fitting words kept.
* **Phase P5 additions:** alliances, trade and wealth; artifacts made in response to conflicts; roads and improved passes.

- **History core approved:** phase P3 was approved on November 22, 2026.
- **Orcs:** they arrive in numbers, may turn on goblins, and their age is a gamble between collapse and conquest.
- **Phase P5 plan:** built in ten stages with follow-ups between, as listed in section 5; roads moved to P6, spell invention deferred, and factions a stage of their own after P5.
- **Mountain peoples:** dwarves forge and trade, and the deep holds dangers that can end a hold or a realm.
- **Viewer v1:** the library answers and the viewer draws; the history movie is the last stage, recorded with Godot's Movie Maker mode.

Still open:

- [x] **Name collision check.** Search Steam and itch.io for "The Unmapped". (Before any public repo)
- [x] **Roster.** Decided: the six races and the starting beasts and monsters in section 5 stand for now. (Before milestone 1)
- [x] **Player race.** Decided: the player picks any of the six races, evil ones included. The world is the same whatever the pick, and NPC attitudes respond to it. (Milestone 7)
- [x] **Perspective.** Decided: first person only in both modes, for now. (Milestone 3)
- [x] **VR interaction depth.** Decided: grabbing is fully physical in both modes, and VR melee is driven by real swing motion. (Milestone 3)
- [x] **Target headsets.** Decided: PC VR only, through OpenXR. Standalone headsets are out of scope. (Milestone 3)
- [ ] **Terrain approach.** Terrain3D is the starting choice. The fly-across test in section 7 confirms it or triggers the switch to custom chunk meshes. (Milestones 2 and 3)
- [ ] **Art direction and asset sources.** The direction is decided: grounded, semi-realistic fantasy in the manner of Oblivion and Skyrim. Assets are generated wherever possible, as section 7 describes. Sourced art follows the licence policy of section 1, and the 3D preview already uses scanned CC0 textures and openly licensed models. Still open: how far generation can carry characters and animation, and which base meshes and rigs must be made or sourced. (Milestone 4)
- [ ] **Magic.** The six schools, the component lists and the cost formula in section 9 are a starting proposal that needs tuning. (Milestone 7)
- [x] **License and distribution.** Decided: open source under the MIT license, with no plan to sell. The repository is public. (Any time)

* [ ] **Dialogue model.** Which small model ships as the default, and what is the minimum hardware that runs it alongside VR rendering? (Milestone 8)
* [ ] **Free-text input.** Typed free text on flat screen is assumed, with topic picking always available. Should VR get an on-screen keyboard before voice arrives? (Milestone 8)
* [ ] **Voice engines.** Speech-to-text and text-to-speech choices, including licenses and per-race voices. (Milestone 9)

- [ ] **VR casting.** Point-and-trigger is assumed. Hand gestures per spell form would be more immersive and cost more to build. (Milestone 7)
- [ ] **Perk tree size.** How many perks per skill, and how many perk points over a full character? (Milestone 7)
- [ ] **Research limits.** One effect per spell is assumed at first. How far should multi-effect spells go? (Milestone 10)

* [x] **Gods during play.** Decided: the gods are distant and act only in history. In the present day a faith gives its members divine magic through favour, as section 9 sets out, and nothing else. (Milestone 8)
* [ ] **Faeries in play.** Small flying NPCs need their own scale of settlement and movement. Are faeries meetable everywhere or only at hidden sites? Their towns are veiled (section 7), so they are hard to find; how a faerie player sees the veil is part of this question. A faerie player character also raises scale and flight questions, most of all in VR. Decided: a player of another people may enter a faerie town once it is found, and is out of scale there, a giant among small houses. Spells that change the player’s size, noted below, would let such a player meet the town at its own scale. (Milestone 5)
* [ ] **Spells that change the player.** Some spells are to change the player’s size, and with it the player’s abilities: small enough for a faerie town or a narrow way, large enough to force a door. To be designed with the magic system: which schools hold them, what each size can and cannot do, how long they last, and what they mean for the VR rig and for collision. (Milestones 7 and 10)
* [ ] **Wildlife and encounters.** Decided: a wilderness as busy as Skyrim’s, lesser enemies that follow the theme of their place, and outlaws that come from their region’s history, with outlaw camps stored in the world file, what stays cleared, and hunting, as section 5 sets out. The starting animals of each biome and settlement are in section 7. Still open: how a region’s beast counts become the animals a player meets, by day and by night; the lists of lesser enemies for each kind of dungeon and occupant, which the runtime places; and fishing and taming, which wait. (Milestones 4 and 7)
* [ ] **Mounts.** Wanted, and left until much later. (After the first playable version)
* [ ] **A map of the place you are in.** Large places of many levels need a map in three dimensions, read from the stored room graph: what it shows before a room is visited, how levels are told apart, and how it is held and turned in VR. Daggerfall’s map was hard to follow, and Daggerfall Unity’s partly mends it; ours should start from that lesson. (Milestone 4)
* [x] **Awakening spacing.** Decided: a long elven age, with later races arriving progressively closer together, as tabled in section 5. (Milestone 1)

- [ ] **Object budgets.** 1,000 objects per interior with about 100 awake is a working target. Measure in VR and set real limits. (Milestone 6)
- [ ] **Hand presence in VR.** Do held objects collide with the world and resist the hand, or snap to the hand and pass through? Full collision is more convincing and harder to tune. (Milestone 3)

* [x] **Generative AI for assets.** Decided: AI-generated textures and assets are allowed, alongside the code-based generators and sourced open-licence art. (Milestone 4)
* [ ] **Generation timing.** Cached at world creation is assumed. Generating everything on demand would shorten world creation and risk hitches. (Milestone 4)

- [ ] **Mana recovery.** Regeneration over time is assumed. Daggerfall restored spell points mainly by resting, which makes each cast a bigger decision. (Milestone 7)
- [ ] **Fast travel.** Only the recall spell is assumed. Should non-casters get an alternative, such as paid carriage between settlements? (Milestone 7)

* [x] **Seed phrases.** Should a typed seed phrase ignore case and Unicode form, so "Ashen Marches" and "ashen marches" give the same world? Decided: yes. Phrases are lowercased, and everything except letters and digits becomes a space, as section 4 describes. (Milestone 2)

- [ ] **Enrichment cost.** How large is a hosted enrichment run for a default world, and what cap is sensible? Measure on real worlds, for each Claude model, and test whether a small pay-as-you-go balance, or the API credit that comes with some plans, covers a world. Free chat plans carry no API access, so the no-cost path is the local model or none. (Milestone 11)
- [ ] **Enrichment models.** Which Claude model for the hosted pass, and which local model is the recommended fallback? (Milestone 11)
- [ ] **Local fallback scope.** How much should the local pass attempt: full quest lines, or chronicles and rumours only? Decide from output quality: give a local model and Claude the same dossiers from real worlds (a guild line, a ruler line and the great matter) and compare what passes validation and how it reads. (Milestone 11)
- [ ] **Bundled lore.** Should the project ship ready-made lore files for a few recommended seeds, so players without any model still see enriched worlds? (Milestone 11)

* [x] **Two war rulings.** Decided: a realm with one settlement holds back its awakening quarrel, a fled orc refuge hides for 100 years where others hide for 300, and a war is won by aim only when the goal changes hands during the war.
* [x] **History renames regions.** Decided: yes, in phase P5, with the old name kept on record.
* [x] **Mountain peoples' own history.** Decided: yes, in phase P5. Dwarves are great forgers who trade wealth and weapons, and delving deep can wake dangers that destroy a hold or a realm.
* [x] **Layer catalogue in the library.** Decided: `worldgen` exposes the layer catalogue and region names through its public interface.
* [x] **History movie.** Decided: it is the last stage of the viewer phase, as playback recorded with Godot's Movie Maker mode.
* [ ] **Sub-peoples.** Each race keeps one culture through phase P5. Hill dwarves exist as a form of dwarven settlement (section 7), and have no culture of their own yet. Still open for later: hill dwarves as a culture, and dark elves once geography has an underground.
* [x] **Renaming details.** Decided: about one region in twelve is renamed, new names use English forms only for now, and the wider rule against doubled place suffixes applies. (Phase P5, regions renamed by history)
* [x] **Layer catalogue as code.** Settled by the approval of phase P4: the catalogue is a fixed table in code, since it describes what the stages' code writes. (Phase P4)
* [x] **Viewer technical readings.** Settled by the approval of phase P4 on November 24, with every interim choice of the viewer specs standing as built: markers answered by the library with a command-line overlay, the report's civilization blocks built from the same structured lines the browser shows, and the year readout and key handling at the present day. (Phase P4)
* [ ] **Maps drawn as tiles.** Godot uploads a whole texture on any change, so a large picture that changes in place, such as the in-game map, should be drawn as tiles. A note for the game's map; nothing to decide until it is built. (Milestone 7)

- [x] **Ruins.** Decided: every ruin stays to the end of history.
- [x] **Peoples alone on a land mass.** Decided: they can thrive and in time reach other lands by ship. Contact by sea is built with roads in one stage of phase P6.
- [x] **Withheld spoils.** Decided: a first withheld share sours an alliance and a second ends it.
- [x] **Balance between the races.** Decided: kept as it is, and watched when roads and arms change.
- [x] **When guilds enter history.** Decided: the factions stage, which founds the guilds, is a stage of its own between phases P5 and P6.
- [x] **Rulers in the figures stage.** Decided: the figures stage names every living realm's ruler and its notable predecessors, and its naming rule stays as it is. The quest writer supplies any further family history, within the history as recorded.
- [ ] **Movie recording on Windows.** Untried; to be fixed if it proves broken.

* [x] **Pantheon.** Decided: nine gods beside the creators; about 10 to 25 acts a world; hidden cults last; cross-camp cults are rare; cults are seen to spread.
* [x] **The deep.** Decided: lost holds are common and a lost realm rare, with 8% as a ceiling; seals hold; allies and goblins take part.
* [x] **Artifacts.** Decided: 8 to 20 a world, never destroyed in history; lost things stay lost; held regalia is a grievance.
* [x] **Corruption.** Decided: it takes rulers, generals and heroes and is common, with casting out in about one case in four, and every corrupted ruler commits a dark deed.
* [x] **Rare happenings.** Decided: each world should hold its own, with the targets in section 5.
* [x] **Vassalage.** Decided and built in the factions stage: one level only, as section 5 sets out.
* [x] **Land marks.** Decided: history records a mark's cause, place, year and strength, and phase P6 derives the ground into a stored table.
* [x] **Religion and cult.** Decided: open religions are told apart from hidden cults as section 9 says, and the factions stage makes the build follow.
* [x] **Sourced and AI-generated art.** Decided: both are a lasting base alongside the generators.
* [x] **Streaming lessons from the 3D track.** Decided: accepted as guidance.
* [x] **Biome signatures as data.** Decided: the design stands; moving the 3D preview's constants into the biome files is owed work of the 3D track.
* [x] **The WOODLAND author's confirmation.** Three vegetation sets in the 3D preview keep model shapes from the WOODLAND mod. Decided: its author confirmed in writing on December 17, 2026 that the mod is CC0, with attribution welcome, so the sets stay and the author is credited. The mod’s textures may be used as well as its model shapes, apart from any part the mod credits to another author.
* [x] **Headset figures.** Decided: SteamVR asks for 2368 by 2536 per eye on the Quest 3. The VR quality level renders at 0.87 of that, about 2064 by 2208 per eye, at 90 Hz, and the budget is measured there.
* [x] **Where large art files live.** Decided: art is published as versioned archives outside the repository, pinned by digest and fetched by a script, as section 7 sets out.
* [x] **Recorded rulers per realm.** Decided: "typically three to eight" stands. Measured over 2,274 realms, the median is 3.5 and just over half of realms have three to eight.

- [x] **Mountain height.** Decided: land stands at 40% of the height first generated, and every height rule was scaled with it.
- [x] **Roads in history.** Decided: roads, improved passes and sea routes are built in history; no sea battles for now, to be added if their absence is felt.
- [x] **Knightly orders in battle.** Decided: an order helps its realm win near its own seat.
- [x] **Default world size.** Decided: the 1024 map stays the default, and 2048 stays an option. History was tuned and judged at 1024.
- [x] **Islands beyond bridge range.** Decided: where a recorded road leads to a town farther offshore than a bridge can reach, derivation draws a ferry crossing for it. History is not changed.

* [x] **Rock character.** Decided: the generator stores a layer of rock character per district in P6 derivation, which the 3D world reads.
* [x] **Noble houses.** Decided: written by the enrichment pass within the recorded history; the generator records no families.
* [x] **Exiles of an uncovered cult.** Decided: their hostility to the realm that cast them out comes as a quest hook, with no change to history.

- [ ] **Wilderness density.** A default world has about 1 settlement or ruin per square kilometre of land, close to Skyrim's figure, and towns about 500 m apart, which is accepted: it keeps walks short. It has about 0.3 places to enter and explore per square kilometre, well below Skyrim. Minor wilderness places placed in derivation (caves, camps, old shrines, standing stones, abandoned huts), plain or with a thin derived cause, can be added at any time without touching history. To be judged in early playtests and added if the land feels empty. (Milestone 2)
- [ ] **Audio test.** Which music model, which effects model and which voice model? A test on the laptop decides: music tracks across the kinds of place from each candidate, a small set of effects, and a voice comparison measured for delay with the VR viewer running. It also answers whether a generated main theme is good enough. (Milestones 7 and 9)
- [ ] **Great matters: one or several.** One great matter per world is the working answer. Up to three lesser matters of other kinds are stored beside it for smaller quest lines, as section 5 sets out. Whether they serve exploration well, and whether more is wanted, is judged in playtests. (Milestone 6)

* [x] **Land moods.** Should the world file record moods of the land (corrupted, enchanted, hallowed) as a fact by place and year, with a kind, a strength and focal places such as rings, groves and springs, so that the 3D world and the game read one source? Decided: yes, as a derived table of mood sources shaped like the land marks (kind, place, radius or region, years, strength and focal places), with all three kinds, derived together with the creatures of place. Section 7 names their sources. (Milestone 2)
* [x] **Blighted waste.** Is the history-only biome evil (corrupted) ground or only dead ground? Decided: evil ground. The waste is the dead core of a blight, and the corrupted wood is the ring around it. (Milestone 2)
* [ ] **Clock, sky and weather.** No latitude, day length, calendar, seasons or moon phases are defined, though schedules depend on the time of day; nor how a day’s weather is drawn from the stored annual climate. Decided, as section 7 sets out: a fixed latitude of 52 degrees north, a year of 210 days, 20 game minutes to the real minute, weather as a fixed function of world seed, place and game time, and about 1.5 ms of the VR frame for atmosphere. The moon is decided too, as section 7 sets out. The order of seasonal looks is decided as well, as section 7 sets out. (Milestones 2 and 7)
* [ ] **Gods as constellations.** Each god of the pantheon has a constellation in the night sky. The sky turns with the year, so each stands high in its own season, and while it does the god’s people have its favour, day and night alike; cults and religions track it, and their quests may use it. The constellations would be generated from the seed and stored in the world file, so that the sky, the lore and the game agree. Decided: all fifteen gods have one, and the calendar and the favour are as section 7 sets out under the year and the sky. The fourteen-day period is called a tide. The figures are drawn by hand and shipped as data, and the moon is decided, both as section 7 sets out. (Milestone 7)

## 13. World generator prototype: phases and agent roles

The first block of work delivers milestones 0 and 1 plus the Godot viewer, in seven phases. Each phase ends with a check that can be run, and with a review by Paul in the viewer or the exported images. The current state of the build is kept in the repository’s README and CHANGELOG, and this document describes the design.

### Phases

| Phase | Delivers | Depends on | Exit check |
| --- | --- | --- | --- |
| P0 Foundation | Repository restructured to section 10; CMake presets; vendored dependencies; continuous integration on Linux (GCC, Clang) and Windows (MSVC); the deterministic core (fixed-point type, random generator, seed-stream hashing, integer noise); reproducible SQLite layer; TOML loader; `worldgen-cli` with `generate`, `render`, `report` and `hash` commands | Nothing | An empty world file is byte-identical across all three compilers, and the `hash` command proves it in continuous integration |
| P1 Geography | Elevation, erosion, hydrology, climate, biomes, resources and regions, each writing its layer; image export per layer | P0 | Milestone 0 criteria: plausible maps, identical file hash on every platform, golden-seed tests per stage |
| P2 Godot bring-up and viewer v0 | Godot version pinned; C++ extension building on Linux and Windows; `world.db` reader bound into Godot; 2D map with switchable layers | P0; runs alongside P1 | The viewer opens a world file from P1 and shows every layer |
| P3 History core | TOML definitions for the six races and their cultures; ages and the awakening schedule; active phases, quiet intervals and flare-ups; civilizations, settlements, wars, ruin; the event log with causes; text history report | P1 | Default world generates in under 2 minutes; races appear in the fixed order at the scheduled times; golden-seed tests pass |
| P4 Viewer v1 | Timeline scrubber, territory overlay by year, settlement and site markers, browser for civilizations and events with cause links; the last stage plays history as a movie on the 2D map, with regions coloured by their holder year by year | P2, P3 | Paul can follow one civilization from awakening to the present without leaving the viewer |
| P5 History depth | God interventions and cults; beast populations; named monsters; figures with minimal casters, towers and books; race relations and mixed settlements; alliances, trade, mines and arms; artifacts with corruption; refugee migrations; regions renamed by history; the mountain depths; a site table for the places history acts on. All merged | P3 | Across a sweep of seeds, every race, god camp and monster kind takes part, and no world is empty or runaway |
| Factions | Guilds, knightly orders and faiths founded in history, with their chapters, seats and events; vassalage as a sub-stage; religions told apart from hidden cults | P5 | Every world has its six guilds, each with a founder and chapters; the rarity targets of section 5 are checked |
| P6 Derivation and polish | Sites, dungeon records, quest hooks and spellbook placement derived from history; roads and improved passes with contact by sea; site plans for settlements and sites and the table of land marks, stored in the world file | P4, P5, Factions | Milestone 1 criteria complete; every quest hook points at real entities; history reads as coherent in the viewer |

**Phase P6 in stages.** P6 runs in these stages: carried follow-ups; roads, passes and the sea; the road network; sites and dungeon records; land marks; dungeon prizes; spellbooks; ferries and mark sizes; quest hooks and placed chronicles; the findable floor; rock character; settlement plans, in three steps (the frame, towns on their streets, kit character and the faerie veil); creatures of place and land moods; the sky table, with the constellations and the order of the tides; site plans, with the stored interiors of dungeons and holds; new named monsters, which reopen history; the great matter, chosen once history is final, and its sides and endings; edges of moods and marks that follow the land; outlaw camps; phase close. Paul takes a short look after the roads stage and reviews the phase after its close. P6 adds at most about 14 s of processor time to a default world, an interim figure. Derivation also stores a layer of rock character per district, owned by the generator: the 3D world reads it, and it may steer ruins, caves, mines and each region's building stone.

**The 3D terrain track.** A second track builds the 3D terrain preview beside P5 and P6, in its own session on its own branches, touching only the extension, the Godot project and vendored code; the lead merges its green stages. It began as a plain preview, and the fly-across test of section 7 that decides the terrain approach is a later stage of it. Its stages run from a first preview through vegetation, textures and models, performance for VR, the VR viewer, water and mountains to atmosphere (sky, day and night, wind, weather).

**Models per agent role.** The spec writer, generator engineer, test writer, determinism auditor and viewer engineer run on the most capable model; validation, build and world critic run on a cheaper one.

**The project's records.** `README.md` stays short: the idea, the status, the timeline, a cut sample and how to build. `CHANGELOG.md` records every merged stage. `docs/sample-world.md` holds the full sample world. `docs/questions-for-paul.md` is the one tally of questions put to Paul.

P1 and P2 run in parallel once P0 is done, as do P4 and P5 once P3 is done. P0 deserves care: every later phase inherits its determinism rules, and retrofitting them is expensive.

### Agent roles

Work is done by Claude Code subagents with narrow roles, coordinated by a lead session. Separating the people who write code from the people who test and judge it keeps a stage from grading itself.

| Role | Owns | Does | Stays out of |
| --- | --- | --- | --- |
| Lead | Task assignment, merges, `docs/design/proposals.md` | Reads the design doc, breaks each phase into stage tasks, hands them to the other roles, merges finished work | Writing stage code itself |
| Spec writer | `docs/specs/` | Turns a design-doc section into a stage spec: inputs, outputs, algorithm in integer terms, invariants, database rows written, and the tests that must exist | Code |
| Generator engineer | `worldgen/` | Implements one stage at a time from its spec | Tests for its own stage; the Godot side |
| Test writer | `worldgen/tests/` | Writes unit, property and golden-seed tests from the spec, without reading the implementation first | Implementation code |
| Validation specialist | Test runs, seed sweeps, defect reports | Builds every preset, runs the tests, sweeps a few hundred seeds, collects statistics and images, debugs failures back to a cause | New features |
| Determinism auditor | The banned-construct lint and its rule list | Reviews every change to `worldgen/` for floating point in the output path, unordered iteration, platform math and timing dependence | Everything else; it reviews and reports |
| World critic | Review notes under `docs/reviews/` | Reads history reports and maps from many seeds and judges them against the design: is the order right, are the old civilizations old, is anything dull, empty or absurd. Cites seeds and event ids | Code |
| Viewer engineer | `gdext/`, `game/viewer/` | Builds the Godot extension, the `world.db` binding and the viewer | `worldgen/` internals |
| Build engineer | CMake, `extern/`, continuous integration | Keeps all presets building and the cross-platform hash check running | Stage logic |

### How a stage moves through the roles

1. The lead picks the next stage from the phase table and asks the spec writer for its spec.
2. Paul or the lead approves the spec. Open design questions go to `docs/design/proposals.md`.
3. The generator engineer and the test writer work from the spec separately.
4. The determinism auditor reviews the change.
5. The validation specialist builds the presets and runs the tests the merge gate asks for, runs a seed sweep, and records the golden hashes.
6. The world critic reviews the output once a stage changes what a world looks like or how its history reads.
7. The lead merges when every check passes. A failed check returns to the engineer with the defect report.

### Rules for all agents

- **The design doc is read-only.** `docs/design/design.md` is exported from the working doc and is overwritten on each update. Proposed changes go in `docs/design/proposals.md` and are brought back to the design conversation.
- **Spec before code.** No stage is implemented without an approved spec.
- **The schema is a contract.** Changes to the database schema need a version bump, a spec update and a proposal entry.
- **Checks that compare.** A check that compares two configurations hashes a quantity defined independently of both.
- **Merge gate.** Two levels. Every stage: the full tests on one release build and the sanitizer build, the stage's own tests on the other Linux builds, the cross-compiler world hashes, a reduced set of continuous-integration jobs (both Linux release builds, Windows release and the viewer on Linux), the determinism audit, and images or a report for any change of output. At the end of each phase, before Paul's review: every build including the Windows debug build, the slow tests, the viewer checks and the full continuous integration. A fault found only there is traced back through the phase's stages.
- **Small steps.** One stage per branch, merged when green.
- **Human checkpoint.** Each phase ends with Paul reviewing the result before the next phase starts.

### What the prototype leaves out

Runtime terrain, cities, dungeons as playable spaces, gameplay, dialogue and VR all wait for milestone 2 onward. The prototype ends with a world file, a viewer, and confidence that generated history is worth playing in.

## 14. Narrative enrichment by language models

A language model can make a generated world's stories richer in two optional ways: an enrichment pass that writes quest lines and lore from the finished history, and a divine script that lets the model direct the gods. Both come after the prototype. The game is complete without either.

### Principles

- **The world file is untouched.** Model output never goes into `world.db`, so worlds stay bit-identical for a given seed, settings and generator version.
- **Structure from the simulation, story from the model.** The simulation decides what happened. The model tells it well and finds the threads worth following.
- **Everything is validated.** Model output is structured, and every reference must resolve to a real entity, place and year in the world. Anything that fails is regenerated or dropped.
- **Never during play.** Models with network access run only at world creation. Dialogue in play stays on the small local model of section 9.

### Providers and fallback

The same pass runs on any of three providers, chosen at world creation. All three produce the same file format and go through the same validation.

| Provider | Needs | Expected result |
| --- | --- | --- |
| Claude through the API | The player's own API key and a network connection at world creation | The fullest result: long quest lines, distinct voices per race, coherent chronicles |
| A local model | A model file run through llama.cpp, the same runtime as dialogue. A larger model than the dialogue one is practical here, since the pass can take as long as it needs | A reduced result: shorter quest lines and plainer prose, in smaller batches with tighter validation |
| None | Nothing | Template quests and template lore from sections 5 and 9, which every world has anyway |

Rules for providers:

- The choice is the player's. Nothing requires a key, and the default is whichever provider is already set up, falling back to none.
- A key is kept in the player's own configuration, never in a world file, a save or the repository.
- Before a hosted run starts, the game shows an estimate of its size and a cap the player can set.
- If a run fails partway, what passed validation is kept and the rest falls back to templates.
- The lore file records which provider and model wrote it.

### The enrichment pass

After the generator finishes, the pass reads the event log and writes a separate lore file beside the world, keyed to the world's hash.

- **Quest lines.** Multi-stage arcs built on real causal chains in the history: an heirloom lost in a war, the exiled line that wants it, the tomb where it lies. Each step names real entities and sites, and the arc is stored as a graph of steps with conditions.
- **Chronicles.** A prose history for each race and civilization, written in that people's voice and from its point of view. Two peoples may tell the same war differently.
- **Lives and legends.** Biographies of notable figures, and legends that have grown around real events.
- **Books and inscriptions.** Full texts for in-world books, replacing template text where present.
- **Rumours.** Short leads NPCs can pass on, each pointing at a real quest line or site.

The pass works in pieces (one civilization, one region, one age at a time), each given only the records it needs. During play the small dialogue model performs this material: a quest line's facts go into NPC fact sheets like any others.

Lore files can be shared. Since a seed gives the same world for everyone, a lore file written for that world works for any player who has it.

### The divine script (experimental)

The gods already intervene in history. A divine script lets a model choose those interventions for dramatic effect, where the generator would otherwise pick them from the seed.

- **What it is.** A data file listing interventions: which god, which kind (bless, curse, raise a champion, send a monster, mark a site), roughly when, and at whom. Only intervention kinds the simulation already supports are allowed.
- **How it is made.** The world is generated once without a script. The model reads that history, writes a script to sharpen it, and the world is generated again with the script as an input.
- **Determinism.** A world becomes a function of seed, settings and script. The script's hash is stored in the world, and the script travels with it, so the result is reproducible and bit-identical for anyone holding the same script.
- **Without a script,** the gods act as the seed dictates, exactly as in the base design.
- **Providers.** The same three as the enrichment pass.

This depends on the intervention system from phase P5, and it is an experiment: it stays only if scripted worlds read better than unscripted ones in the world critic's reviews.

### What is deliberately excluded

- A model deciding events inside the simulation. It breaks reproducibility, and bookkeeping over thousands of years is what the simulation does well.
- Calls to a hosted model during play, which would add delay, cost and a network dependency to every conversation.
