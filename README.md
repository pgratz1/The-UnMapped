# The Unmapped

[![ci](https://github.com/pgratz1/The-UnMapped/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/pgratz1/The-UnMapped/actions/workflows/ci.yml)

A single-player, first-person, open-world RPG whose world and history are generated from a seed. Dark high fantasy, exploration first, on flat screen and PC VR. The world generator is a headless C++20 library; the game will be a Godot 4 project whose logic lives in a C++ extension.

**This is an early-stage project.** There is no game yet. What exists today is the foundation of the world generator: a toolkit that writes reproducible world files and proves they are identical on every compiler. See [Status](#status) for exactly where things stand.

![The world viewer playing the history of one human realm of a generated world: territory by year, settlements and ruins, wars and plagues, and the events as sentences](docs/images/viewer-history-movie.gif)

*The world viewer playing the four centuries of one realm's generated history (the Ghuughzuz Horde, seed 42, generator 0.30.0): territory by year, settlements and ruins as markers, and each event as a sentence. Every name, border and war comes from the seed.*

## Contents

- [The idea](#the-idea)
- [Status](#status)
- [Timeline](#timeline)
- [What works today](#what-works-today)
- [Build and run](#build-and-run)
- [How it is built to be reproducible](#how-it-is-built-to-be-reproducible)
- [Repository layout](#repository-layout)
- [How the project is developed](#how-the-project-is-developed)
- [Documents](#documents)
- [License](#license)

## The idea

A new world is generated once, from a seed. The generator builds the geography, then simulates several thousand years of history among the gods and peoples of that world: six races created in a fixed order, their civilizations, wars, migrations, monsters and ruin. Every ruin, dungeon, city, faction and quest in the playable world comes from that simulated history, so every place has a cause the player can discover.

Design pillars, in priority order:

1. **History explains the world.** Every site has a cause in the simulated past.
2. **Exploration is the reward.** Systems exist to make travelling and finding things interesting.
3. **Deterministic from the seed.** The same seed and generator version always give the same world, byte for byte.
4. **Flat screen and VR are equals.** Neither mode is a port of the other.
5. **Generator and game are separate programs.** The generator runs headless and is testable without the engine.

The project is two programs joined by one file:

```
seed + settings ──► worldgen (C++ library + CLI) ──► world.db (SQLite) ──► game (Godot 4 + C++ extension)
                    runs once per world              read-only in play     runs every session
```

The full design is in [`docs/design/design.md`](docs/design/design.md).

## Status

*Last updated: 2026-11-22.*

| | |
| --- | --- |
| **Current phase** | P4 Viewer v1 and P5 History depth, started 2026-11-22 in parallel. Of P4, the stages P4-01 (the timeline in the library: who holds which region in any year, civilization colours, and `render --composite territory [--year Y]`) and P4-02 (the layer catalogue and region names in the library, used by the viewer) are merged; the history view (P4-03) merged on 2026-11-23: the viewer reads a world's history, opens on a territory view at the present, and a year bar (buttons, slider and keys) steps through the years, to the next event or the next change of holder; each realm has a fixed colour by race, borders are black only between different holders, and pointing at the map says who holds the land and since when. The colour follow-ups (P4-03a) merged the same day, from the world critic's review: an olive fourth goblin shade, darker pale shades, borders in free land drawn as a darker line of the land's colour in place of black, and the hover text names a region as it was called in the year shown. Settlement and place markers (P4-04) merged on 2026-11-23: one marker per settlement that exists in the year shown, shaped by kind (hamlet to city, fortress), filled with its owner's colour, with marks for capitals, declining settlements, ruins and passes, and a coloured ring where a battle, siege, sack or plague happened that year; `worldgen-cli render --year Y --markers` draws the same overlay on any view, and in the viewer the markers sit above every view, scale with zoom and say on hover what a place is and how a ruin ended. The browser of civilizations and events (P4-05) merged on 2026-11-23: a right pane lists the civilizations and a filtered list of events (by civilization or place, six kind groups, year range); selecting a civilization shows its block of the history report with names as links and highlights its land, selecting an event jumps to its year, marks its place and shows participants, causes and effects, and with Follow on the year bar steps through the filtered list; names can be searched and a click on the map selects what is under it. The map is drawn as tiles so that a year change redraws in 21 ms where it took 170 ms, markers draw at double size at the fitted zoom, ruins are bolder and plague rings green. The history movie (P4-06) merged on 2026-11-24: Play runs the year bar through the browser's current list of events (a whole history, one civilization's story or only the wars) at 1 to 500 years per second, quiet years pass ten times faster and no year with an event is skipped; a ticker shows each year's sentences and a ring flashes at each event's place; `--play FROM TO --quit-at-end` under Godot's Movie Maker mode records a movie whose frames are the same on every run. With it every stage of P4 is merged; Paul reviewed the running viewer and approved the phase on 2026-11-24. Of P5, the first stage (P5-01, carried-over follow-ups) merged on 2026-11-23 (generator 0.21.0), from the world-critic reviews of the history report and Paul's decisions: a war is fought over the land it was declared for, orcs go to war within a few decades of awakening, grim region names are rarer, a battle's dead are counted once, and the history report (format v2) is shorter and lists open wars and standing claims; a default world has about 25 wars and 680 events. Regions renamed by history (P5-12) merged on 2026-11-23 (generator 0.22.0, schema 8): a region keeps its geographic name until history gives it another, after a conquest, the sack of a capital, a great slaughter or a plague ("After the slaughter, the Grove of Wrecks became known as the Red Wood"); about four regions in a default world are renamed, the report and the timeline use the name in force at the time, doubled human name endings are gone, and the name filter also applies where the parts of a region name join. Beasts and monsters (P5-02) merged on 2026-11-23 (generator 0.23.0, schema 9): five kinds of beast live in the regions that suit them, and six kinds of monster (dragon, ogre, undead host and others) wake, take a lair, raid the settlements around it, preferring small ones, and are hunted, slain or die out; a monster can overrun a settlement and lair in its ruin, and settlements now also end by plague, famine or being left, so a default world has about three overrun places and three ghost towns to explore, about eight monsters and twelve watchtower outposts; a ravaged region can take a name from its monster, and the history report (format v4) lists monsters and sites. Race relations, mixed settlements and migrations (P5-03) merged on 2026-11-24 (generator 0.24.0, schema 10): each pair of races that has met holds a disposition (hatred, wariness or friendship) that starts from the races' natures and moves with what their realms do to each other (wars, conquests, sackings, shelter given), and realms weigh it when they choose a quarrel; a settlement records the peoples living in it, so refugees and conquest make mixed towns (about eight in a default world), and a hated minority can be expelled; settlers flee a place a monster keeps raiding, bold beasts trouble the villages near them, a monster's raids follow on from its earlier ones, and a ruin left by flight, plague or famine stays on the map; the history report (format v5) has a `[peoples]` block. Its follow-ups (P5-03a) merged on 2026-11-25 (generator 0.25.0; history report format v6): peoples now also grow friendlier, through a century of peace between neighbours, a shared enemy or shelter given to refugees, so about a third of the changes of disposition are toward friendship where almost none were; peoples shut in by a closed pass can meet by word carried through others; settlers of another people join a town in varying numbers; the undead rise where many have died and through the whole history rather than mostly in its last centuries; and the summary is shorter (about 550 lines for a default world). Alliances, trade, mines and arms (P5-04) merged on 2026-11-25 (generator 0.26.0, schema 11; history report format v7): realms form alliances, in friendship, against a common enemy or after trade, renew them, let them lapse, break or betray them; an ally called to a war joins, refuses or withdraws, fights in its partner's battles and is owed a share of the spoils, and a withheld share ends the alliance; elves and faeries begin allied; no bloc of allies may hold more than seven tenths of the land; realms open trade with neighbours; dwarves open mines, which are places on the map, and sell arms; a default world has about 14 alliances, of which nine stand at the end, an ally in a quarter of its wars, 15 trade links and two mines; the history report has an `[alliances]` block, and the viewer shows mines as markers and lists alliance events as their own group. P5-06 figures (generator 0.27.0, schema 12, history report format v8) merged on 2026-11-25: history now has named people. Each realm has a line of rulers with regnal numbers and epithets, whose temper bends the realm's wars; a succession can be disputed and the loser exiled to another realm; generals are appointed, lead battles and fall in them; heroes rise against monsters and slay them or are slain; casters found towers, which are places on the map (a library beside a settlement or a tower in the wild), and write books. A default world has about 77 figures. No ruin fades any more: ruins older than 1,500 years are drawn as old ruins. A realm's summary now lists its major calamities. Monsters were recalibrated so that a living monster stands at the end in 92 of 100 default worlds. The history report has a `[figures]` block, and the viewer has a Figures tab and tower markers. Targets narrowly missed and left for the follow-up stage are listed in `docs/reviews/p5-06-figures-validation.md`. P5-04a relations and alliances follow-ups (generator 0.28.0, history report format v9) merged on 2026-11-26: it answers the world critic's notes on alliances and figures. An ally that refuses a call to arms now has a motive (fear of the foe, weariness of war, a grasping ruler and others), and some refusals are excused; a betrayal states its motive. A first withheld share of spoils sours an alliance and a second, or a large one, ends it. Renewals are written only when something happened in the term. A battle won with newly bought dwarven arms says so. Two peoples who put aside a hatred do not turn again for centuries, and a people settled for 800 years is expelled only soon after a fresh turn to hatred. Wizard towers are kept apart and end with their settlement or realm. The report's summary names a ruler, a hero, a caster and a general for each world and lists living monsters first. In a default world calls to arms are now joined more often than refused (917 joined against 782 refused over 100 worlds), a living monster stands at the end in 94 of 100 worlds, and about three in ten of the monsters slain fall to a hero. P5-07 mountain depths (generator 0.29.0, schema 13) is merged: dwarven mines are delved deeper over the centuries, and the deepest may wake one of three horrors of the deep. A hold seals the horror behind its gate, or falls and becomes a ruin with a lair; allies within reach may send aid to the gate. Goblins delve deep warrens under their largest settlements and wake the same horrors less often. In 100 default worlds a hold is lost to the deep in about 20, and a whole realm falls to it about once in 200 worlds. P5-08 the pantheon, divine acts and cults (generator 0.30.0, schema 14, history report format v11) is merged: besides the six creator gods each world has nine more, three in each camp, with a domain and a title; a god keeps a regard for each realm from the realm's deeds and, when it is strong, blesses or curses the realm, raises a champion for a realm at war or troubled by a monster, sends a monster against it, or marks a place as sacred or profane, each act an event that cites the deeds behind it; an act can give rise to a cult with a temple, which spreads along trade and alliance links, becomes a realm's faith or is suppressed and hides in a sanctum in the wild; shrines, temples and sanctums are sites, and the viewer shows them as markers and lists gods and cults in a Gods tab. A default world has a median of 13 to 14 divine acts and 3 cults; the meddling setting doubles the acts and the distant setting leaves a third. With it come three follow-ups: a mine's deepening can stir the deep earlier in history, a caster's tower stands empty when its line lapses and may be taken up again, and an alliance writes at most one renewal line a term. Beside the phases runs a 3D terrain track, started early on 2026-11-27 in a second session and merged on 2026-11-28 (stages V3D-01 to V3D-06, reviewed and accepted by Paul; no world change): a generated world can be flown over in 3D on the vendored Terrain3D plug-in, with ground textures and vegetation by biome built in code as placeholders, full vegetation density near the camera, a look pass for mountains, snow and the sea's horizon, markers with beacons and labels for settlements, ruins and sites, and ground that is rugged at walking height (the 16 m elevation upsampled to 4 m with seeded detail, level pads under every place that ever stood, and boulders near the camera). It is built with the CMake option `UNMAPPED_BUILD_TERRAIN3D` (off by default) and opens `game/viewer3d/terrain_preview.tscn` (`gdext/README.md`, "Terrain preview"). P3 History core, started 2026-11-19 and reviewed and approved by Paul on 2026-11-22: the overview and the first three stage specs are approved. History data and settings (P3-01) merged on 2026-11-19 (generator 0.12.0): the six races, their cultures and the history tuning are data files, and `generate` accepts the world-creation settings (history span, detail, races present and others), which do not change a world yet. Names (P3-02) merged the same day (no world change): a library that builds names for gods, civilizations and settlements from each culture's syllables, unique across a world, and the keyed random draws every history decision uses. Chronology (P3-03) merged on 2026-11-19 (generator 0.13.0, schema 6): a world now records which races are present, the year each awakens, the ages between, and a named creator god for each race. All seven stage specs are approved. The simulation engine (P3-04) merged on 2026-11-19 (generator 0.14.0, schema 7): the history stage divides the span into simulated phases and quiet intervals and writes an event log with causes, civilizations, settlements and region control; Peoples (P3-05) merged on 2026-11-20 (generator 0.15.0): each race founds civilizations in the lands that suit it, settlements grow from hamlets to cities, peoples colonise within reach of their capitals, famine and plague strike in active phases, realms split by secession and failing settlements are abandoned; a default world has about ten civilizations, ninety settlements and 550 events. Expansion and conflict (P3-06) merged on 2026-11-20 (generator 0.16.0): civilizations claim neighbouring land and go to war over it, with battles, sieges, sacked and captured settlements, truces and ceded regions; a default world has about 24 wars and 820 events, and most ruins are now made by war. Names and peoples follow-ups (P3-08) merged on 2026-11-20 (generator 0.17.0), from the world-critic reviews and Paul's decisions: regions have names without numerals drawn from word lists ("the Wood of Stags"), generated names pass a filter, faeries live in forest, dwarves found fortresses on high, ore-rich ground, and the event log is quieter (a default world has about 650 events). Conflict balance (P3-09) merged on 2026-11-20 (generator 0.18.0), from the world-critic review of conflict and Paul's decisions: a people's last refuge can flee into hiding instead of being destroyed, a lost war costs the loser land or tribute, the winner of the last battle never loses the war, faeries are hard to find rather than strong in battle, and no race goes extinct in 375 test worlds; a default world has about 23 wars and 730 events. Wording, site and conflict follow-ups (P3-10) merged on 2026-11-21 (generator 0.19.0), from two world-critic reviews and Paul's decisions: the log names plague outbreaks and quiet stretches of at least fifty years and says why wars and migrations happen, each land type has one plain compass name, faeries live inland and dwarves on high ground, an attacker wins a war only by holding its goal with no defender left standing in it, orcs awaken with a quarrel and stay hidden for a shorter time, and the long test suites now run in continuous integration; a default world has about 23 wars and 680 events. Orc arrival, wording and name follow-ups (P3-11) merged on 2026-11-22 (generator 0.20.0), from the second world-critic review of P3-10 and Paul's decision on faerie names: orcs awaken in numbers and send out their first colony at once, so they act within about a decade of awakening where they used to wait two centuries, and the last age is the most violent; claims and ceded footholds name the towns at stake; faerie names lose their `p` and `b` sounds, no name in any culture repeats a syllable twice in a row, and counts from one to nine are written as words; a default world has about 25 wars and 680 events. The history report (P3-07) merged on 2026-11-22 (no world change): `worldgen-cli report --history` prints a world's history as text, at a summary level of the most notable events or in full; its text is identical on every compiler and platform, like the world itself. P0 Foundation, P1 Geography (reviewed and approved by Paul on 2026-11-19) and P2 Godot bring-up and viewer v0 are complete |
| **Next phase** | P6 Derivation and polish, after P4 and P5 |
| **Current milestone** | Milestone 0, Geography generator: met and approved by Paul on 2026-11-19. Now working towards milestone 1, History generator |
| **Work in flight** | P1: elevation and hydrology are merged, so `generate` writes a continent with ranges, passes, rivers and lakes. Elevation followed five rounds of design exploration and two world-critic reviews (`docs/reviews/`): irregular continents, long segmented ranges with 2,000 to 2,500 m peaks, valleys cut by erosion, and a guaranteed share of mountains in every world. Generator 0.6.0 (2026-11-17) added natural passes at saddles of each range's drainage divide, after five more exploration rounds and three critic reviews: a pass is cut by at most 500 m, so naturally low saddles become low gates and others stay high cols, and about two in five are walkable end to end at the default map size. Pass sites are stored in a `pass` table for the history simulation (the first schema change, version 2). Very steep faces are bounded by a final slope-relaxing step. Climate merged the same day (generator 0.7.0): temperature falls with height and from south to north, and each world has one prevailing wind that makes ranges wet on the windward side and dry in the lee. Biomes merged on 2026-11-18 (generator 0.8.0, schema 3): alpine, highland moor, marsh, forest and grassland by rules held as data, with forest thresholds scaled to map size; the biome definitions and the world's wind direction are stored in the world file. A variety revision merged the same day (generator 0.9.0, schema 4; Paul's decisions of 2026-11-17): heath, steppe, wet woodland along large rivers and fens on wet lowland bring the count to nine natural biomes, each world draws its own temperature offset of up to 2 °C either way (stored in the world file), and the coastal forest ring is thinner. Validated on 271 worlds; a world-critic review (`docs/reviews/p1-04b-biome-variety-critic.md`) notes two follow-ups, a visible heath stripe on some worlds and blocky fen patches on the largest maps. Resources and habitability merged on 2026-11-18 (generator 0.10.0, schema still 4): six score layers (fertility, ore, timber, fresh water, forage and habitability, each 0 to 255 and absolute, so a harsh world reads as harsh) and a layer of walkable areas, for the history simulation to place homelands, farms, mines and settlements. Habitability weighs farmland most, then wild food, timber and ore, and treats fresh water as a necessity. Validated on 271 worlds; a world-critic review (`docs/reviews/p1-05-resources-critic.md`) led to a tuning revision before the merge and records the remaining limits. Regions, the last geography stage, merged on 2026-11-19 (generator 0.11.0, schema 5): land is divided into named regions of about 2 km² each, roughly 13, 50 and 200 per map, with borders on ridge crests and large rivers, upland regions of their own for wide massifs, and placeholder names such as "Northwest Steppe II" until history renames them. Three new tables give the history simulation each region's summary (area, biomes, mean resource scores, walkable ground, reachable ore) and each border's length, lowest crossing, river and pass. A world-critic review (`docs/reviews/p1-06-regions-critic.md`) led to a revision before the merge (each pass belongs to one border; mountain and lake regions get fitting names). Validated on 271 worlds (`docs/reviews/p1-06-regions-validation.md`): a default world takes about 9 seconds and 6.5 MB. The viewer gained a regions view, a legend and a description of the cell under the mouse. Paul reviewed and approved the geography phase on 2026-11-19 and accepted the world critic's recommendations, among them the default map size (1024) as the reference size for history. P3 History core started the same day with its overview spec: the shared model of years, ages, peoples and the event log that the history stages build on. |
| **`main`** | Builds and passes all tests on Linux (GCC, Clang, Clang with sanitizers) and Windows (MSVC), in debug and release |

**What "P0 done" means.** The phase's exit check is that an empty world file is byte-identical across all three compilers and that `worldgen-cli hash` proves it in continuous integration. It does: eight test worlds, six empty and two holding test layers, are identical across all seven build configurations, and each matches its recorded golden hash. CI repeats the comparison on every push. With geography stages merged the comparison covers twelve worlds, four of them full maps with elevation and hydrology at 512 and 1024.

**Since P0 was first completed**

- Paul reviewed P0 and merged its fourteen proposals into the design document.
- Seed phrases are now scrubbed, a design change made at that review. This changed the bytes of phrase worlds, so the generator version went from 0.1.0 to 0.2.0 and all golden hashes were re-recorded: the first use of the version rule.

**Known gaps and notes**

- Geography is complete as planned: elevation, hydrology, climate, biomes, resources and regions. History does not exist yet.
- Region limitations (`docs/reviews/p1-06-regions-critic.md`): lowland borders are plain distance borders, not natural lines; some large rivers run inside a region; placeholder names repeat heavily on the largest maps (up to "Northeast Wood XXIX"); islets of any size are regions.
- Resource score limitations (`docs/reviews/p1-05-resources-critic.md`): the banks of large rivers score slightly below their hinterland, lowland areas differ little from each other, and rich ore is often on crags that cannot be reached on foot. Small maps (512) are mostly mountain and leave little room for homelands.
- Biome limitations (`docs/reviews/p1-04-biomes-critic.md`), being addressed by the revision in progress: every range has the same ring of moor on its wet and dry sides; the first kilometre of most coasts is forest; marsh is thin ribbons; rivers through grassland have bare banks.
- At the largest map size about one world in twenty has very little high ground or a peak above the intended maximum (`docs/reviews/p1-04-biomes-validation.md`, defects D1 and D2); to be fixed in elevation.
- Climate limitations (`docs/reviews/p1-03-climate-critic.md`): rainfall depends on map size (small maps are wetter); every world has the same temperature range; the wind direction is not stored yet; passes do not channel moisture.
- Known elevation limitations are listed in section 11 of the elevation spec and in `docs/reviews/p1-01b-elevation-passes-critic.md`. The main ones: low gates on small maps can cut a range down nearly to the plain; a pass sometimes erases a mountain lake on its crossing; about two in five small (512) worlds get no pass; on a rare small map a range drops into the sea as a very steep smooth face (512, seed 41); filled basins among peaks can look smooth; a few worlds get ring-shaped ranges. Rivers on gently sloping lowland run in angular steps (`docs/reviews/p1-02-hydrology-critic.md`).
- The only registered data kind is generator tuning (`game/data/worldgen/`); biomes, races and the rest come with their phases.
- The noise primitive's output stays within about two thirds of its nominal range, which is normal for this kind of noise; the P1 elevation spec needs to account for it.
- The `render` image-size limit is tested only on the "too large" side.
- The sanitizer build's test suite takes about four minutes, mostly one noise range test.
- Agent-written commits before 2026-11-15 credit "Claude Fable 5.2" although Opus subagents wrote them; later commits credit the model that wrote them.

## Timeline

The first block of work is the world generator prototype: seven phases, P0 to P6, that together deliver milestones 0 and 1 and a viewer. Game milestones 2 to 10 follow. Phases marked "parallel" can run at the same time once their dependencies are done.

### World generator prototype

| Phase | Delivers | Depends on | Status |
| --- | --- | --- | --- |
| **P0 Foundation** | Repository layout, CMake presets, vendored dependencies, CI on three compilers, the deterministic core, the reproducible SQLite layer, the TOML loader, `worldgen-cli` | — | **Done** 2026-11-15, reviewed |
| **P1 Geography** | Elevation, erosion, hydrology, climate, biomes, resources and regions, each writing its layer; image export per layer | P0 | **In progress** since 2026-11-15: first three specs approved, shared foundation, elevation and hydrology merged (2026-11-16); natural passes merged (2026-11-17, generator 0.6.0, schema 2); climate merged (2026-11-17, generator 0.7.0); biomes merged (2026-11-18, generator 0.8.0, schema 3); biome variety revision merged (2026-11-18, generator 0.9.0, schema 4); resources and habitability merged (2026-11-18, generator 0.10.0); regions merged (2026-11-19, generator 0.11.0, schema 5). **Done** 2026-11-19, reviewed and approved by Paul |
| **P2 Godot bring-up and viewer v0** | Godot version pinned, C++ extension building on Linux and Windows, `world.db` reader bound into Godot, 2D map with switchable layers | P0; parallel with P1 | **Done** 2026-11-15, awaiting Paul's hands-on review. Godot 4.7.2 and godot-cpp 10.0.0 pinned; the extension builds and its headless check passes on Linux and Windows |
| **P3 History core** | Race and culture definitions, ages and the awakening schedule, active phases and quiet intervals, civilizations, settlements, wars, ruin, the event log, a text history report | P1 | **In progress** since 2026-11-19: overview and all seven stage specs approved; history data and settings (generator 0.12.0), names, and chronology (generator 0.13.0, schema 6) merged (2026-11-19); simulation engine (generator 0.14.0, schema 7) merged (2026-11-19); peoples (generator 0.15.0) merged (2026-11-20); conflict (generator 0.16.0) and the names and peoples follow-ups (generator 0.17.0) merged (2026-11-20); conflict balance (generator 0.18.0) merged (2026-11-20); wording, site and conflict follow-ups (generator 0.19.0) merged (2026-11-21); orc arrival, wording and name follow-ups (generator 0.20.0) merged (2026-11-22); the history report merged (2026-11-22). **Done** 2026-11-22, reviewed and approved by Paul |
| **P4 Viewer v1** | Timeline scrubber, territory by year, settlement and site markers, browser for civilizations and events | P2, P3; parallel with P5 | **Done** 2026-11-24, reviewed and approved by Paul: the timeline, layer catalogue, history view, markers, browser of civilizations and events, and the history movie (P4-01 to P4-06) |
| **P5 History depth** | God interventions, beast populations, named monsters, figures and factions, race relations, casters and spellbooks | P3 | **In progress** since 2026-11-22: P5-01 (generator 0.21.0) and P5-12 regions renamed by history (generator 0.22.0, schema 8) merged (2026-11-23); P5-02 beasts and monsters (generator 0.23.0, schema 9) merged (2026-11-23); P5-03 race relations, mixed settlements and migrations (generator 0.24.0, schema 10) merged (2026-11-24); P5-03a relations follow-ups (generator 0.25.0) merged (2026-11-25); P5-04 alliances, trade, mines and arms (generator 0.26.0, schema 11) merged (2026-11-25); P5-06 figures (generator 0.27.0, schema 12) merged (2026-11-25); P5-04a relations and alliances follow-ups (generator 0.28.0) merged (2026-11-26); P5-07 mountain depths (generator 0.29.0, schema 13) merged (2026-11-26); P5-08 pantheon, divine acts and cults (generator 0.30.0, schema 14) merged (2026-11-28); next: artifacts; a factions stage (guilds founded in history) follows P5 before P6 |
| **3D terrain track** | A generated world flown over in 3D on Terrain3D: terrain, biome ground and vegetation, markers; the design's 3D heightmap preview, started before P6 | P2; reads the world file only | **In progress** since 2026-11-27 in a second session: V3D-01 terrain preview, V3D-02 biome ground and vegetation, V3D-03 vegetation near the camera, V3D-04 look pass, V3D-05 markers and V3D-06 rugged ground and boulders merged (2026-11-28), each flown and accepted by Paul; next: real textures and light, then ground cover and real models |
| **P6 Derivation and polish** | Sites, dungeon records, quest hooks and spellbook placement derived from history; world-creation settings on the command line; 3D heightmap preview | P4, P5 | Not started |

```
P0 ██████████ done ──┬─► P1 Geography ██ done ──► P3 History core ──┬─► P5 History depth ──┬─► P6 Derivation
                     │                              (you are here)         │                      │
                     └─► P2 Viewer v0 ██ done ─────────────────────────────┴─► P4 Viewer v1 ──────┘
```

### Milestones

| # | Milestone | Reached when | Status |
| --- | --- | --- | --- |
| 0 | Geography generator | `worldgen-cli` writes a world with all geography layers; maps look plausible in image export and in the viewer; identical file hash on Linux and Windows | **Met**, approved by Paul 2026-11-19: all geography layers are written (P1), the viewer shows them (P2), and the file hash is identical across GCC, Clang and MSVC on Linux and Windows |
| 1 | History generator | Default history generates in under two minutes; races appear in order; the event log reads as coherent history; sites and quest hooks derived | In progress (P3 started 2026-11-19; P3 to P6) |
| 2 | Walkable terrain | Godot streams terrain from a world file; the player can cross the map on flat screen without hitches | Not started |
| 3 | VR parity | The same build starts in VR or flat; the fly-across test holds 90 Hz in VR | Not started |
| 4 | Biomes and wilderness | Six biomes with generated materials, rocks and vegetation; rivers, lakes and roads | Not started |
| 5 | Settlements | A generated city and villages with enterable interiors furnished with physics objects | Not started |
| 6 | Dungeons | Graph-based dungeons for two origin types, full of physics objects, in both modes | Not started |
| 7 | Core play | Combat, book-learned spells, skill progression, inventory, dialogue and saving in both modes | Not started |
| 8 | History in play | Quests from hooks, books and dialogue rendered from real history, local-LLM dialogue. First playable version | Not started |
| 9 | Voice dialogue | Speaking to NPCs and hearing replies, all on local models | Not started |
| 10 | Spell research | Composing, researching and casting new spells within the rules | Not started |

Milestones 0 and 1 carry the most design risk, since they decide whether generated history is interesting. Milestones 2 and 3 carry the most technical risk.

### What P0 delivered

| Stage | Spec | What it is |
| --- | --- | --- |
| Deterministic core | [`p0-01`](docs/specs/p0-01-deterministic-core.md) | One fixed-point number type (32 integer and 32 fractional bits), the project random generator (xoshiro256\*\*), seed streams derived by hashing the seed with a stage name or coordinates, integer gradient noise, integer square roots, SHA-256 |
| World database | [`p0-02`](docs/specs/p0-02-world-db.md) | A reproducible SQLite file: pinned build options, a `meta` and a `layer` table, a compact layer codec, a writer that makes the bytes independent of write order, and a read-only reader |
| TOML loader | [`p0-03`](docs/specs/p0-03-toml-loader.md) | Settings file, data-file discovery and validation in a fixed order, a content hash, and no floating point on the path to the generator |
| `worldgen-cli` | [`p0-04`](docs/specs/p0-04-worldgen-cli.md) | `generate`, `render`, `report` and `hash` |

Around them: about 300 automated test cases, 2,201 golden vectors for the core produced by an independent Python reference, a second independent Python check of world-file contents, a lint for constructs that break determinism, and a CI job that compares world hashes across every compiler.

## What works today

`worldgen-cli` writes world files and inspects them. A generated world currently holds a table of mountain passes and a table of biome definitions, the world's wind direction and temperature offset, and eleven geography layers (elevation; water, water depth, flow direction, flow accumulation, rivers, lakes and distance to the coast from hydrology; temperature and rainfall from climate; biomes) on a 512, 1024 or 2048 cell map at 16 m per cell. Since generator 0.13.0 it also holds the first history tables: the races present, the year each awakens, the ages between, and a named creator god for each race. Since 0.14.0 it also holds a history: phases, an event log with causes, civilizations, settlements with their populations, and which civilization holds each region; since 0.15.0 that history is of peoples growing, colonising, suffering famine and plague, and splitting; since 0.16.0 they also press claims on each other's land and fight wars, with battles, sieges, sacked and captured settlements, truces and ceded regions; since 0.18.0 wars end with a winner, tribute or a truce, and a people driven from its last home can flee into hiding; since 0.19.0 the log also records plague outbreaks and long quiet stretches, and gives the cause of wars and migrations; since 0.20.0 the orcs act from their first years, and claims and cessions of single towns name them; since 0.21.0 a war is fought over the land it was declared for; since 0.22.0 (schema 8) history can rename a region, and the table `region_name` records each name with the year it began; since 0.23.0 (schema 9) beasts and named monsters live in it, with their lairs and raids; since 0.24.0 (schema 10) the races hold dispositions toward each other and settlements record the peoples living in them; since 0.25.0 those dispositions also warm, through long peace, a common enemy and shelter given; since 0.26.0 (schema 11) realms hold alliances and trade links, and dwarven mines are sites; since 0.27.0 (schema 12) it records named figures (rulers, claimants, generals, heroes and casters) and the books casters write, wizard towers are sites, and no ruin fades; since 0.28.0 an ally that refuses a call or betrays an alliance has a stated motive, and a withheld share of spoils sours an alliance before it ends one; since 0.29.0 (schema 13) dwarven mines and goblin warrens are delved deep, and a horror woken there is sealed in or takes the hold; since 0.30.0 (schema 14) fifteen gods act on the realms and cults rise, spread and are suppressed. `report --history` prints that history as a readable text.

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v2
[meta]
content_hash = 29471d7c951368e991c9387bf7ebce860ba4db926584fd813e1e51c2f0b5cb1c
format = the-unmapped-world
generator_version = 0.30.0
history_end_year = 6000
param.civs_per_race = auto
param.divine_activity = normal
param.divine_script =
param.event_intensity = normal
param.history_detail = normal
param.history_span = 6000
param.map_size = 1024
param.monster_pressure = normal
param.races = elf,goblin,dwarf,faerie,human,orc
schema_version = 14
seed = 15629206466951235176
seed_phrase = the unmapped
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history
[tables]
age = 6
beast = 5
beast_population = 627
biome = 12
book = 4
civilization = 11
climate = 1
culture = 6
event = 1109
event_cause = 968
event_kind = 110
event_kind_role = 270
event_kind_value = 127
event_participant = 2535
event_value = 1690
faction = 3
figure = 77
god = 15
layer = 19
meta = 17
monster = 16
monster_kind = 9
pass = 3
phase = 24
race = 6
race_biome = 48
race_relation = 61
region = 51
region_biome = 255
region_border = 126
region_control = 42
region_name = 7
relation = 210
settlement = 90
settlement_census = 1386
settlement_race = 170
site = 52
[layers]
elevation i16 1024x1024 codec=1 bytes=1175180 min=-2306 max=19803
water u8 1024x1024 codec=1 bytes=34948 min=0 max=3
water_depth u16 1024x1024 codec=1 bytes=640156 min=0 max=2306
flow_dir u8 1024x1024 codec=1 bytes=236314 min=0 max=8
flow_accum u32 1024x1024 codec=1 bytes=468500 min=0 max=120835
river u8 1024x1024 codec=1 bytes=27457 min=0 max=8
lake u32 1024x1024 codec=1 bytes=2234 min=0 max=4
coast_dist i16 1024x1024 codec=1 bytes=1022256 min=-6579 max=5008
temperature i16 1024x1024 codec=1 bytes=274872 min=-65 max=84
rainfall u16 1024x1024 codec=1 bytes=1019690 min=497 max=4535
biome u8 1024x1024 codec=1 bytes=48513 min=1 max=12
fertility u8 1024x1024 codec=1 bytes=164027 min=0 max=255
ore u8 1024x1024 codec=1 bytes=185325 min=0 max=255
timber u8 1024x1024 codec=1 bytes=113153 min=0 max=255
fresh_water u8 1024x1024 codec=1 bytes=360860 min=0 max=255
forage u8 1024x1024 codec=1 bytes=196390 min=0 max=255
habitability u8 1024x1024 codec=1 bytes=255314 min=0 max=199
walk_area u16 1024x1024 codec=1 bytes=24902 min=0 max=2
region u16 1024x1024 codec=1 bytes=23636 min=0 max=51
[geography]
cells = 1048576
land_cells = 419430
ocean_cells = 629146
land_fraction = 0.4000
landmasses = 1
largest_landmass_share = 1.0000
coastline_m = 60320
coast_ratio = 1.6421
land_solidity = 0.8933
elevation_m = 0.1 4.3 41.8 64.2 114.9 538.2 941.0 1531.7 1980.3
depth_m = 2.9 140.8 230.6
land_above_m = 50:0.8351 500:0.2686 1000:0.0842 1500:0.0119 2000:0.0000
max_step_m = 77.2
step_p999_m = 60.8
slope_over = 35:0.3103 45:0.2163
slope_p50_above_500m = 1.1798
lowland_flat_share = 0.0162
edge_parallel_run_m = 2288
passes = 3
natural_gaps = 0
passes_capped = 1
pass_col_m = 257.8 316.7 579.4
passes_walkable = 2
lakes = 4
lake_cells = 12438
lake_share_of_land = 0.0297
largest_lake_cells = 7820
river_cells = 8370
river_share_of_land = 0.0200
river_sources = 208
river_mouths = 49
major_rivers = 15
longest_river_m = 11685
largest_basin_share = 0.2881
wind_toward = NW
temp_offset_c = -1.0
temperature_c = -6.5 -0.7 4.2 6.1 7.7
rainfall_mm = 497 553 706 1457 4535
land_below_0c = 0.1249
rain_contrast = 2.6347
biome_share = temperate_forest:0.2927 grassland:0.1449 marsh:0.0053 highland_moor:0.1038 alpine:0.1533 blighted_waste:0.0000 heath:0.0798 steppe:0.1646 wet_woodland:0.0182 fen:0.0374
biome_patches = 475
scores_p50 = fertility:72 ore:0 timber:26 fresh_water:139 forage:89 habitability:40
scores_p90 = fertility:255 ore:81 timber:255 fresh_water:235 forage:180 habitability:142
fertile_share = 0.3921
habitable_share = 0.4303
ore_rich_share = 0.0668
walk_areas = 2
walk_main_share = 0.6155
walk_share = 0.6259
regions = 51
region_area_km2 = 0.82 1.78 5.25
region_borders = 126
region_borders_walkable = 95
region_borders_river = 19
region_borders_pass = 3
regions_isolated = 0
regions_upland = 9
[chronology]
races_present = 6
awakening_years = 0 2094 3327 4226 5036 5638
age_years = 2094 1233 899 810 602 362
age_years_min = 362
gods = 15
[history]
end_year = 6000
phases_opening = 6
phases_quiet = 11
phases_flare = 6
phases_final = 1
simulated_years = 1412
simulated_permille = 235
events = 1109
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 6
events_colony_founded = 82
events_became_village = 19
events_became_town = 58
events_became_city = 3
events_settlement_dwindled = 5
events_famine = 42
events_plague = 0
events_plague_spread = 77
events_succession_crisis = 17
events_civ_seceded = 3
events_settlement_abandoned = 0
events_capital_moved = 7
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 36
events_war_declared = 19
events_battle = 34
events_battle_at_pass = 0
events_siege = 36
events_sacked = 5
events_settlement_captured = 15
events_peace = 6
events_truce = 7
events_region_ceded = 6
events_civ_conquered = 1
events_settlement_abandoned_to = 5
events_refugees_settled = 0
events_tribute = 4
events_war_won = 4
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 92
events_quiet_stretch = 10
events_claim_settlements = 8
events_settlements_ceded = 0
events_claim_dropped = 0
events_refuge_hidden = 0
events_region_renamed = 7
events_monster_appeared = 7
events_undead_rose = 5
events_monster_woke = 6
events_monster_slept = 10
events_monster_raid = 73
events_settlement_overrun = 6
events_monster_slain = 8
events_monster_driven_off = 2
events_monster_died = 4
events_beasts_bold = 1
events_outpost_built = 17
events_outpost_abandoned = 12
events_settlement_fled = 2
events_peoples_met = 14
events_disposition_turned = 4
events_refugees_arrived = 3
events_settlement_mixed = 14
events_standing_changed = 2
events_people_expelled = 0
events_alliance_formed = 18
events_alliance_renewed = 6
events_alliance_lapsed = 2
events_alliance_broken = 1
events_alliance_betrayed = 1
events_ally_joined_war = 6
events_ally_refused = 8
events_ally_withdrew = 1
events_allied_battle = 8
events_trade_opened = 23
events_trade_broken = 6
events_spoils_shared = 1
events_spoils_withheld = 1
events_alliance_spurned = 0
events_mine_opened = 1
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 63
events_succession_disputed = 7
events_exiled = 4
events_reigned_at_end = 9
events_general_appointed = 10
events_battle_led = 31
events_fell_in_battle = 2
events_hero_rose = 2
events_monster_slain_by_hero = 1
events_hero_slain = 0
events_tower_founded = 4
events_book_written = 4
events_blight = 1
events_delving_deepened = 3
events_deep_woken = 1
events_deep_sealed = 1
events_hold_lost = 0
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 3
events_divine_curse = 2
events_divine_champion = 0
events_divine_monster = 3
events_divine_mark = 3
events_cult_founded = 3
events_cult_spread = 21
events_cult_adopted = 4
events_cult_suppressed = 1
events_tower_taken_up = 0
events_tower_abandoned = 3
civilizations = 11
civilizations_alive = 10
settlements = 90
settlements_standing = 74
regions_held = 26
census_rows = 1386
relations = 210
region_names = 7
beasts = 5
monster_kinds = 9
beast_populations = 627
monsters = 16
sites = 52
race_relations = 61
settlement_races = 170
figures = 77
books = 4
population = 200416
population_elf = 3454
population_goblin = 86903
population_dwarf = 10987
population_faerie = 6847
population_human = 84204
population_orc = 8021
settlements_standing_elf = 4
settlements_standing_goblin = 38
settlements_standing_dwarf = 4
settlements_standing_faerie = 11
settlements_standing_human = 14
settlements_standing_orc = 3
regions_held_elf = 1
regions_held_goblin = 10
regions_held_dwarf = 1
regions_held_faerie = 5
regions_held_human = 7
regions_held_orc = 2

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
28027c74406d716703122a68a2328b854397af28050a8f41d344dfec83d4c57b

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v11
level = summary
...
[ages]
a1 The Age of Elves: 0-2093, 2094 years; Elves (ra1) made by Esis (g1, good); 1 civilization founded: 1 at the awakening, 0 by secession
a2 The Age of Goblins: 2094-3326, 1233 years; Goblins (ra2) made by Slatbeex (g2, evil); 2 civilizations founded: 2 at the awakening, 0 by secession
a3 The Age of Dwarves: 3327-4225, 899 years; Dwarves (ra3) made by Nukgarin (g3, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a4 The Age of Faeries: 4226-5035, 810 years; Faeries (ra4) made by Sofosh (g4, good); 2 civilizations founded: 2 at the awakening, 0 by secession
a5 The Age of Humans: 5036-5637, 602 years; Humans (ra5) made by Birdsten (g5, neutral); 2 civilizations founded: 1 at the awakening, 1 by secession
a6 The Age of Orcs: 5638-5999, 362 years; Orcs (ra6) made by Uul'duk (g6, evil); 3 civilizations founded: 1 at the awakening, 2 by secession
[chronicle]
threshold = 51
events = 1109
shown = 229
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: The Ashes of Vaenies (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Simi (s2)
  peak regions: 2, 1675-2497
  peak population: 8727 in 3326
  settlements: 8 founded, 4 held at the end, 3 ruined
  wars: 1 declared, 7 defended; won 2, lost 4, drawn 2, open 0
  adversaries: 14
    The Warrens of Skruz-Snugg (c2): 3 wars, won 1, lost 1, drawn 1, open 0, 2498-4272; now at peace
    The Gnokkirk Horde (c3): 5 wars, won 1, lost 3, drawn 1, open 0, 2494-5738; now at peace
  events: 159
  fate: alive in 6000: 1 region, 4 settlements, population 3454
  milestones: 6
...
[present]
year: 6000
civilizations alive: 10 of 11
...
c10 The Warrens of Beenkgnazz: 1 region, 4 settlements, population 1470
c11 The Bink-Zark Mob: 1 region, 4 settlements, population 8238
regions: 51; held 26, free 25
settlements: 90; thriving 67, declining 7, ruined 16
settlement kinds: hamlet 2, village 26, town 51, city 3, fortress 8
largest settlement: Tuldham (s73), population 23803
ruins: 16
  s1 Vaenies in The Ashes of Vaenies (rg34): ruined 3987, e334 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s7 Gnix in Gnix's Fall (rg44): ruined 5222, e583 sacked by The Duchy of Rudgor (c7); last held by The Gnokkirk Horde (c3)
  s16 Slug in Gnix's Fall (rg44): ruined 5956, e1057 sacked by The Duchy of Rudgor (c7); last held by The Warrens of Skruz-Snugg (c2)
  s17 Skrink-Snib in The Mute Steppe (rg30): ruined 5070, e507 overrun by The Host of the Mute Steppe (m10); last held by The Warrens of Skruz-Snugg (c2)
  s19 Snunkskink Hole in Hound's Wolds (rg25): ruined 3004, e148 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s33 Skreekkox in The Steppes of Bones (rg7): ruined 2995, e142 overrun by Old Gagg (m6); last held by The Warrens of Skruz-Snugg (c2)
  s47 Geeb Pit in Skragbazz's Shadow (rg42): ruined 3214, e199 overrun by Skragbazz (m7); last held by The Gnokkirk Horde (c3)
  s67 Greegzag in Yewholt (rg39): ruined 5756, e850 abandoned for fear of The Host of the Bloody Downs (m12), survivors to Arvies (s5); last held by The Warrens of Skruz-Snugg (c2)
  s68 Sotwee Glade in Knight's Weir (rg41): ruined 5735, e834 abandoned after plague, survivors to Shoflall (s72); last held by The Miaflie Court (c6)
  s71 Twaess in Knight's Weir (rg41): ruined 5819, e902 abandoned after plague, survivors to Glaewie Glade (s64); last held by The Miaflie Court (c6)
  s74 Rossie in The Ashes of Vaenies (rg34): ruined 5763, e861 abandoned for fear of The Host of the Bloody Downs (m12), survivors to Simi (s2); last held by The Realm of Lecier (c1)
  and 5 more
hidden refuges: 0 of 0 founded by flight
open wars: 0
standing claims: 9
  e445 4626 The Realm of Lecier (c1) on The Warrens of Skruz-Snugg (c2): Yewholt (rg39)
  e930 5838 The Gnokkirk Horde (c3) on The Warrens of Beenkgnazz (c10): The Grieving Edge (rg45)
  e956 5852 The Warrens of Beenkgnazz (c10) on The Gnokkirk Horde (c3): Skragbazz's Shadow (rg42)
  e995 5914 The Gnokkirk Horde (c3) on The Duchy of Rudgor (c7): Gnarlmark (rg33)
  e1044 5955 The Gnokkirk Horde (c3) on The Warrens of Skruz-Snugg (c2): The Bloody Downs (rg32)
  e1060 5958 The Duchy of Rudgor (c7) on The Gnokkirk Horde (c3): Skrab's Barrow (rg24), for Grutch (s18), Kix Hole (s28), Geenk Hole (s29)
  e1065 5959 The Warrens of Beenkgnazz (c10) on The Duchy of Rudgor (c7): Gnix's Fall (rg44), for Skrork-Zot Hole (s9)
  e1092 5985 The Gnokkirk Horde (c3) on The Bink-Zark Mob (c11): Hailreach (rg37)
  e1099 5996 The Bink-Zark Mob (c11) on The Duchy of Rudgor (c7): The Forsaken Steppe (rg35)
renamed regions: 7
  rg24: Skrab's Barrow since 5851, e953 after e952 civ_conquered; formerly Wayfarer's Steppes
  rg32: The Bloody Downs since 5660, e700 after e699 battle; formerly The Reaped Barrows
  rg34: The Ashes of Vaenies since 3987, e338 after e334 sacked; formerly Stagbarrow Tangle
  rg35: The Forsaken Steppe since 5665, e713 after e710 settlement_overrun; formerly Drover's Fall
  rg42: Skragbazz's Shadow since 3214, e200 after e199 settlement_overrun; formerly Ragsike Leas
  rg44: Gnix's Fall since 5222, e585 after e583 sacked; formerly South Downs
  rg47: The Silent Wood since 5814, e898 after e897 plague_outbreak; formerly Waneshaw
[monsters]
monsters: 16; awake 0, asleep 3, slain 9, died 4
  m16 Draidin Flame-Under-Stone: Zhakul, sealed in The Burning Deep of Draidin (si52), lair The Burning Deep of Draidin (si52) in The Stunted Needles (rg22), since 5983 e1090, raids 0, killed 0, hoard 0
  m5 Ithaenelae the Pale: Dragon, asleep, lair Ithaenelae's Deep (si5) in North Peaks (rg14), since 2538 e97, raids 0, killed 0, hoard 0
  m14 The Host of Gnix's Fall: Undead, asleep, lair The Howes of Gnix's Fall (si39) in Gnix's Fall (rg44), since 5762 e858, raids 3, killed 535, hoard 0
  m11 The Restless of Gnix: Undead, slain by The Duchy of Rudgor (c7), lair The Howes of Gnix (si30) in The Forsaken Steppe (rg35), since 5255 e613, raids 12, killed 2007, hoard 0, ended 5735 e836
  and 12 more
[sites]
sites: 52; open 17; lairs 22, outposts 17, mines 1, towers 4, shrines 3, temples 5, sanctums 0
[peoples]
pairs: 15; met 14; hatred 4, wariness 6, friendship 4
  Elves and Goblins: hatred -570, met 2094 e31, turned 5738 e841 from wariness
  Elves and Humans: friendship 207, met 5036 e464, turned 5836 e929 from wariness
  Dwarves and Faeries: friendship 344, met 4226 e377, turned 5051 e487 from wariness
  never met: Elves and Dwarves
mixed: 11 settlements at E; refugees: 3 arrivals, 2943 people; expelled: 0 times, 0 people
[alliances]
alliances: 18 formed, 12 standing at E; ended: 2 lapsed, 1 broken, 0 spurned, 1 betrayed, 2 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2512-5041, against c1 The Realm of Lecier, e87; renewed 16; joined 2, refused 0; spoils 1 granted, 1 withheld; soured e152; betrayed e470
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4226-E, by origin, e372; renewed 11; joined 1, refused 0
  c1 The Realm of Lecier and c6 The Miaflie Court: 4226-E, by origin, e373; renewed 11
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e382; renewed 11
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e490; renewed 6
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e508; renewed 6
  c3 The Gnokkirk Horde and c9 The Warband of Kal: 5646-E, in friendship, e673; renewed 2; joined 1, refused 1
  c2 The Warrens of Skruz-Snugg and c9 The Warband of Kal: 5655-E, against c7 The Duchy of Rudgor, e686; renewed 2
  c9 The Warband of Kal and c10 The Warrens of Beenkgnazz: 5862-E, against c7 The Duchy of Rudgor, e963
  c2 The Warrens of Skruz-Snugg and c10 The Warrens of Beenkgnazz: 5904-E, in friendship, e992
  and 3 more
calls to arms: 6 joined (4 in defence, 2 in attack), 8 refused, 1 withdrew; wars with an ally: 6 of 19
spoils: 2 owed, 1 granted, 1 withheld; 918 people owed, 447 granted
largest bloc: 293 permille, c9 with c2, c3 in 5655
trade: 23 opened, 14 standing at E; broken 6 (war 6, cooled 0, out of reach 0); arms sold 2
[figures]
figures: 77; rulers 55, claimants 4, generals 10, heroes 2, casters 4, champions 0, prophets 2; alive at the end 11
  f30 Keenk: general of The Warrens of Skruz-Snugg (c2), Goblin, 5018-5061; 6 battles led, 3 won; died 5061 e495
  f31 Simie: caster of The Liemouvie Ring (c5), Faerie, 4780-5180; 2 books; died 5180 e563
  f39 Asherd: general of The Duchy of Rudgor (c7), Human, 5184-5225; 4 battles led, 3 won; fell in battle 5225 e595 in Gnix's Fall (rg44)
  f19 Losithi: general of The Realm of Lecier (c1), Elven, 3688-3987; 3 battles led, 1 won; fell in battle 3987 e340 in The Ashes of Vaenies (rg34)
  f51 Tirstean the Gravewarden: hero of The Duchy of Rudgor (c7), Human, 5748-5825; slew The Restless of Gnarlmark (m13); died 5825 e912
  f68 Gronni: ruler of The Hold of Girinnam (c4), Dwarven, 5821-E, reigned 5952-E (steady); alive
  and 71 more
books: 4
[pantheon]
gods: 15; acts: 11 (bless 3, curse 2, champion 0, monster 3, mark 3); flares: 2
  g15 Gededus the Hunter in the Green (neutral, wild): acts 4 (curse 1, monster 3); cult fa1 The Teeth of Gededus
  g2 Slatbeex the Maker of Goblins (evil, creation): acts 2 (mark 2)
  g11 Naenmi the Lamp of the Wise (good, lore): acts 2 (bless 1, mark 1); cult fa2 The Hidden Ring of Naenmi
  g14 Teackhear the Shield of Battles (neutral, war): acts 2 (bless 2); cult fa3 The Teeth of Teackhear
  g12 Iere the Keeper of Oaths (good, oaths): acts 1 (curse 1)
[cults]
cults: 3 (present 3, hidden 0, ended 0)
  fa1 The Teeth of Gededus, of g15 Gededus: founded 3195 e190 by f11 Skob-Zazz at si9 The Bone-House of Gededus in s7 Gnix; in c3 The Gnokkirk Horde, c2 The Warrens of Skruz-Snugg, c7 The Duchy of Rudgor, c1 The Realm of Lecier, c5 The Liemouvie Ring, c4 The Hold of Girinnam, c6 The Miaflie Court, c9 The Warband of Kal, c11 The Bink-Zark Mob, c10 The Warrens of Beenkgnazz; faith of c3 The Gnokkirk Horde since 3417; present
  fa2 The Hidden Ring of Naenmi, of g11 Naenmi: founded 5103 e530 by f31 Simie at si24 The Moon-Glade of Naenmi in s63 Fiwiety Hollow; in c5 The Liemouvie Ring, c6 The Miaflie Court, c1 The Realm of Lecier, c4 The Hold of Girinnam, c7 The Duchy of Rudgor; faith of c5 The Liemouvie Ring since 5134; present
  fa3 The Teeth of Teackhear, of g14 Teackhear: founded 5783 e880 by f52 Kreekslonk at si40 The Pit of Teackhear in s51 Grugg Pit; in c3 The Gnokkirk Horde, c9 The Warband of Kal, c2 The Warrens of Skruz-Snugg, c10 The Warrens of Beenkgnazz, c7 The Duchy of Rudgor; faith of c9 The Warband of Kal since 5852, c7 The Duchy of Rudgor since 5967; present
```

The summary of this world is 643 lines: the ages, a chronicle of the 229 most notable of its 1,109 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 2,000 m, three passes, four lakes and about 200 river sources:

![Shaded relief map of the world generated from the phrase "The Unmapped"](docs/images/p1-elevation-map.jpg)

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

![Rainfall map of the same world](docs/images/p1-rainfall.jpg)

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

![Biome map of the same world](docs/images/p1-biomes.jpg)

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

![Habitability map of the same world](docs/images/p1-habitability.jpg)

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

![Region map of the same world](docs/images/p1-regions.jpg)

A 1024 world takes about 9 seconds on six cores. `--until elevation` stops after elevation, `--until none` writes an empty world, and `--test-pattern` writes three small test layers that exercise hashing, noise and the layer codec.

| Command | Does |
| --- | --- |
| `generate` | Writes a world file from `--seed N` (decimal or `0x` hex) or `--seed-phrase TEXT` (scrubbed; a phrase is never read as a number). Options: `--out`, `--map-size 512\|1024\|2048`, `--settings FILE`, `--data DIR`, `--until STAGE\|none`, `--threads N`, `--test-pattern`, `--force` |
| `report` | Prints the metadata, row counts per table, each layer's type, size and value range, and geography statistics |
| `render` | Exports a layer as a PNG with `--layer NAME` and a palette, or a shaded relief map with `--composite map`; `--scale 1..16` |
| `hash` | Prints the SHA-256 of the file (equal to `sha256sum`). `--detail` adds separate hashes of the schema, each table and each layer, to locate a difference; `--expect HEX` checks against a known value |

Output goes under `~/.cache/the-unmapped/out/` unless `--out` says otherwise, never into the current directory. `worldgen-cli <command> --help` lists every option.

## Build and run

Requirements: CMake 3.25 or newer, Ninja, and GCC, Clang or MSVC with C++20. Everything else is vendored in [`extern/`](extern/README.md); the build never uses the network.

```
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
```

Presets: `linux-gcc-debug`, `linux-gcc-release`, `linux-clang-debug`, `linux-clang-release`, `linux-clang-asan`, `windows-msvc-debug`, `windows-msvc-release`.

**Build output lives outside the source tree.** The build tree is `~/.cache/the-unmapped/build/<source dir name>/<preset>/` (`%LOCALAPPDATA%\the-unmapped\...` on Windows), and an in-source build is refused. The command-line tool is at `tools/worldgen-cli/worldgen-cli` inside the build tree.

Other checks:

```
python3 -B tools/lint/determinism_lint.py                              # banned-construct lint
tools/ci/world-hashes.sh local linux-gcc-release linux-clang-release   # compare world hashes across built presets
```

**The world viewer (optional).** The Godot extension is off by default, so nothing above needs Godot. To build it and open a world in the viewer:

```
tools/ci/fetch-godot.sh                                   # downloads and verifies the pinned Godot 4.7.2 editor into ~/.cache/the-unmapped/tools/
cmake --preset linux-gcc-release -DUNMAPPED_BUILD_GDEXT=ON
cmake --build --preset linux-gcc-release
B=~/.cache/the-unmapped/build/$(basename "$PWD")/linux-gcc-release
"$B/tools/worldgen-cli/worldgen-cli" generate --seed 42 --test-pattern --out ~/.cache/the-unmapped/out/seed42.db --force
~/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64 --path "$B/game" -- ~/.cache/the-unmapped/out/seed42.db
```

The viewer lists every layer and composite view in the file in groups, shows the selected one as a map with pan and zoom beside a legend, describes the cell under the mouse (coordinates, value, biome and region name), and lists the metadata. Godot always runs on a copy of the project assembled in the build tree, never on `game/` itself.

[`CLAUDE.md`](CLAUDE.md) has the full build and test reference: every preset, the test executables and their run times, the lint, the hash comparison script and where golden values live.

## How it is built to be reproducible

"The same seed gives the same world" is a hard rule, and it means byte-identical files on Linux and Windows with GCC, Clang and MSVC. Floating-point results, standard-library random distributions and container iteration order all differ between platforms, so the generator avoids them:

- **Integer and fixed-point math only** for anything that reaches the world file. No floating point, no standard-library math functions.
- **One project random generator**, with a separate stream for each stage derived by hashing the seed with the stage's name. Anything keyed by location hashes the seed with the coordinates, so results never depend on evaluation order.
- **Fixed order everywhere.** No iteration over unordered containers, no dependence on pointer values, thread timing or the clock.
- **A reproducible database file.** SQLite is vendored at a pinned version with fixed options; the world is built in memory and written out in one step that makes the bytes depend only on the content.
- **Checked continuously.** Golden hashes are compared on every compiler in CI, and a lint rejects banned constructs.

A change that alters output bytes must bump the generator version and re-record the golden values in the same change.

## Repository layout

```
worldgen/     C++ library with no engine dependencies
  include/    public headers: core, db, data, stages, inspect
  src/        core (fixed point, random, hashing, noise), db, data, stages, inspect
  tests/      doctest tests, golden values, and the independent Python references
tools/
  worldgen-cli/   the command-line tool and its integration tests
  lint/           the determinism lint
  ci/             the cross-compiler world hash script
gdext/        C++ GDExtension for Godot: world reader binding and the viewer's logic
game/         Godot project: the world viewer scene (layout only, no scripts)
extern/       vendored third-party libraries at pinned versions
docs/
  design/     the design document and proposals for changing it
  specs/      one approved spec per generator stage
  reviews/    world critic reviews (from P1 on)
```

Vendored libraries: SQLite 3.54.1, doctest 2.5.3, toml++ 3.4.0, stb_image_write 1.18 and godot-cpp 10.0.0 (used only when the Godot extension is built). Versions, sources, licenses and checksums are in [`extern/README.md`](extern/README.md).

## How the project is developed

The code is written by Claude Code agents with narrow roles, coordinated by a lead session and directed by Paul. Separating the roles that write code from the roles that test and judge it keeps a stage from grading itself.

| Role | Does |
| --- | --- |
| Lead | Breaks each phase into stage tasks, assigns them, approves specs, merges finished work |
| Spec writer | Turns a design section into an exact stage spec |
| Generator engineer | Implements one stage from its spec |
| Test writer | Writes the stage's tests from the spec, without reading the implementation first |
| Determinism auditor | Reviews every change for anything that could differ by compiler or platform; owns the lint |
| Validation specialist | Builds every preset, runs seed sweeps, verifies content independently, records golden values |
| World critic | Judges generated maps and histories against the design (from P1 on) |
| Viewer engineer | Builds the Godot extension and the world viewer (from P2 on) |
| Build engineer | Owns CMake, vendored dependencies and CI |

A stage moves through them in order: spec, then implementation and tests written separately, then the determinism audit, then validation, then merge. The merge gate is that tests pass on every build preset, golden hashes are recorded and match across platforms, and the audit passes. Each phase ends with a human review.

In P0 this process caught, before anything reached `main`: a rolled-back stage leaving a gap in layer ids, a Windows-only path where a failed file rename could report success, a case where a failed write to standard output exited with success, and a TOML parser setting that gave different error lists on different compilers.

The role definitions are in [`.claude/agents/`](.claude/agents), and the working rules are in [`CLAUDE.md`](CLAUDE.md).

## Documents

| Document | What it is |
| --- | --- |
| [`docs/design/design.md`](docs/design/design.md) | The design document: the specification for the whole project. Exported from a working document and read-only in this repository |
| [`docs/design/proposals.md`](docs/design/proposals.md) | Proposed changes, open questions and findings to carry back to the design |
| [`docs/specs/`](docs/specs) | The approved spec for each generator stage, with amendments made during implementation |
| [`CLAUDE.md`](CLAUDE.md) | Hard rules, how work is organized, and the build and test reference |
| [`tools/lint/README.md`](tools/lint/README.md) | The determinism lint's rules |
| [`worldgen/tests/reference/README.md`](worldgen/tests/reference/README.md) | The independent Python references and how to regenerate golden vectors |

## License

[MIT](LICENSE). Vendored libraries keep their own licenses, listed in [`extern/README.md`](extern/README.md).
