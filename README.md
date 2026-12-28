# The Unmapped

[![ci](https://github.com/pgratz1/The-UnMapped/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/pgratz1/The-UnMapped/actions/workflows/ci.yml)

A single-player, first-person, open-world RPG whose world and history are generated from a seed. Dark high fantasy, exploration first, on flat screen and PC VR. The world generator is a headless C++20 library; the game will be a Godot 4 project whose logic lives in a C++ extension.

**This is an early-stage project.** There is no game yet. What exists today is a world generator that writes reproducible world files and proves they are identical on every compiler, plus viewers for them. See [Status](#status).

![The world viewer playing the history of one orc realm of a generated world: territory by year, settlements and ruins, wars and plagues, and the events as sentences](docs/images/viewer-history-movie.gif)

*The world viewer playing the four centuries of one realm's generated history (the Kogh'muuz Horde, seed 42, generator 0.44.0): territory by year, settlements and ruins as markers, and each event as a sentence. Every name, border and war comes from the seed.*

![The 3D terrain preview flying over a generated world](docs/images/v3d-fly-over.gif) ![The 3D terrain preview walking through a forest of the same world](docs/images/v3d-forest-walk.gif)

*The 3D terrain preview on a generated world (seed 42, map size 1024): a fly-over and a walk through a forest. The ground, the woods and every place on it come from the same world file.*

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

The project is in the world generator prototype, phase P6 (Derivation and polish), the last of P0 to P6. P0 to P5 and the factions stage are done and approved. The generator is at version 0.63.0, schema 38, history report format v24. The record of every merged stage is in [`CHANGELOG.md`](CHANGELOG.md).

What exists today:

- **Geography.** Elevation, rivers, climate, biomes, resources and regions, on a 512, 1024 or 2048 cell map.
- **History.** Six races awaken in turn and found civilizations that grow, split, claim land and fight wars. Monsters, alliances and trade, named rulers, generals, heroes and casters, fifteen gods with cults, named artifacts, and the roads, harbours and sea routes that peoples build are all part of the record. A default world has about 1,000 events.
- **Places derived from history.** Roads traced over the ground; battlefields, barrows, tombs and burial grounds where the record puts them; and dungeon records (a fallen fortress, a lair, a deep mine, a tomb with something inside) with the inhabitant and the prize history left there. History also marks the land: battlefields, plague and famine pits, sacked and ruined places, ground ravaged by monsters, hidden refuges and corrupted woods. Every spellbook its casters wrote lies somewhere in the world: in a tower, a tomb, a guild house, a temple, or the capital of whoever sacked the library.
- **Town plans.** Every settlement that ever stood has a plan stored in the world file: its outline on the ground, walls and gates where its people build them, main streets that follow the land and the roads that arrive, lanes, bridges, quarters, rows of house lots along the streets, a square, and plots for the seat, temples, guild houses and the market, hall, inn or smithy of an ordinary town. Every building plot stands on a street or the square and no street runs through one. Each of the six races builds by its own kit (dwarves show a walled gate court above ground, with halls below joined to it by tunnels). `worldgen-cli render --plan <settlement>` draws one.
- **Site plans.** Every dungeon, ruin, tower, tomb, lair, mine and underground hold has its rooms stored in the world file: rooms on levels, the ways between them, what is collapsed, sealed or dug through by something that burrows, and where the prize lies. A mine has drifts and workings, a cavern rough chambers, a tower rooms on each floor with storeys lost to ruin, and a dwarven or goblin hold halls and quarters on up to three levels below its gate. Every world has up to three great dungeons, each with an occupant or a prize. `worldgen-cli render --site-plan <site>` and `--hold-plan <settlement>` draw them.
- **Quest hooks.** Reasons to set out, read from the same record: a relic carried off to a lair, a horror sealed under a lost hold, a hidden cult, an heir in exile, an order that still keeps its watch. A world has about 24, each with someone who asks and a place to go. Realms leave their annals and knightly orders their rolls of battles, kept in a capital or lying in its ruins.
- **A history report** (`worldgen-cli report --history`) that reads the history as text.
- **A 2D viewer** in Godot: layers, territory by year, markers, a browser of civilizations and events, and a history movie.
- **A 3D terrain preview** on Terrain3D: a world flown over, with scanned ground textures, tree species by place, ground cover, woods corrupted by the history, and markers.
- **Identical worlds** on Linux and Windows with GCC, Clang and MSVC, checked in CI.

Now: P6 (overview spec [`p6-00`](docs/specs/p6-00-derivation-polish-overview.md)), which turns the recorded history into places: roads, dungeons and their prizes, marks on the land, placed spellbooks, ferry crossings, quest hooks and chronicles are done, with at least four relics or magic items to find in every world, and the rock of every mountain district is stored (its character, rock type, density and jointing), and every settlement has a street plan with its buildings on the streets; the peoples' towns differ by kit, creatures of place and moods of the land are placed, the sky and its constellations are stored, and every dungeon and hold has a room plan. Four new named monsters act in history, and every world stores its great matter: the largest unresolved thing its history left, with its actors, places, keys and the hooks that lead to it, and now the sides a player can take in it, what each wants, who speaks for each, how it can end, and the settlements where talk of it is heard. Organic edges of moods and marks, outlaw camps and the phase close follow.

## Timeline

The work is the world generator prototype: seven phases, P0 to P6, that deliver milestones 0 and 1 and a viewer. Game milestones 2 to 10 follow. The detail of each stage is in the changelog.

| Phase | Delivers | Status |
| --- | --- | --- |
| **P0 Foundation** | Repository, CMake presets, CI on three compilers, deterministic core, reproducible SQLite layer, `worldgen-cli` | Done 2026-11-15 |
| **P1 Geography** | Elevation, hydrology, climate, biomes, resources, regions | Done 2026-11-19, approved by Paul |
| **P2 Viewer v0** | Godot and C++ extension, 2D map with switchable layers | Done 2026-11-15 |
| **P3 History core** | Races, ages, civilizations, settlements, wars, event log, history report | Done 2026-11-22, approved by Paul |
| **P4 Viewer v1** | Timeline, territory by year, markers, browser, history movie | Done 2026-11-24, approved by Paul |
| **P5 History depth** | Monsters, race relations, alliances, figures, depths, gods and cults, artifacts | All stages merged 2026-11-29, artifact follow-ups and the dark deed on 2026-11-30; approved by Paul 2026-12-01 |
| **3D terrain track** | A world flown over in 3D on Terrain3D | In progress since 2026-11-27; V3D-01 to V3D-16 merged (frame cost for VR, with rebuilt tree detail levels, on 2026-12-23; performance for VR on 2026-11-30; the VR viewer, the prop room and water on 2026-12-07; mountains on 2026-12-12; atmosphere with sky, day and night, place moods, wind, mist and weather, and walking with collision on the flat screen and in VR, on 2026-12-20). Open: frame time near the budget on a 2048 map; one driver hang at the flat level with headset resolution on a 2048 map. An asset generation test (2026-12-02): 25 of 30 AI-generated props judged usable in the headset ([report](docs/reviews/asset-generation-test.md)). |
| **Factions** | Vassalage, faiths, the six guilds, knightly orders | Vassalage merged 2026-12-02, its follow-ups 2026-12-03, faiths 2026-12-04, the six guilds 2026-12-06, guild follow-ups and knightly orders 2026-12-07, orders in battle 2026-12-09, the stage close 2026-12-09; approved by Paul 2026-12-09 |
| **P6 Derivation and polish** | Sites, dungeons, quest hooks and spellbooks derived from history; settings on the command line | Started 2026-12-09; stages P6-01 to P6-10; P6-01 carried follow-ups merged 2026-12-10; P6-02 roads, passes and the sea merged 2026-12-11; P6-03 road network merged 2026-12-13; P6-04 sites and dungeon records and P6-05 land marks merged 2026-12-14; P6-04a dungeon prizes merged 2026-12-15; P6-06 spellbooks and P6-06a ferries and mark sizes merged 2026-12-16; P6-07 quest hooks and chronicles merged 2026-12-17; P6-07b the findable floor merged 2026-12-17; P6-07a rock character merged 2026-12-18; P6-08 settlement plans merged 2026-12-18; P6-08b town plans on their streets merged 2026-12-19; P6-08c kit character and the faerie veil merged 2026-12-20; P6-08a creatures of place and land moods merged 2026-12-21; P6-08d the sky table merged 2026-12-22; P6-09 site plans merged 2026-12-23; P6-09d richer holds merged 2026-12-24; P6-09a new named monsters (hydra, griffin, hag, lake serpent act in history) merged 2026-12-26; P6-09b the great matter merged 2026-12-27; P6-09e matter: sides and choice merged 2026-12-27 |

Game milestones: 0 Geography generator (met 2026-11-19); 1 History generator (in progress); 2 Walkable terrain; 3 VR parity; 4 Biomes and wilderness; 5 Settlements; 6 Dungeons; 7 Core play; 8 History in play; 9 Voice dialogue; 10 Spell research (2 to 10 not started). The full milestone text is in the changelog.

## What works today

`worldgen-cli` writes world files and inspects them: `generate`, `report`, `render` and `hash`. Below, one world from the seed phrase "The Unmapped" (cut short; the full text is in [`docs/sample-world.md`](docs/sample-world.md)).

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v23
[meta]
content_hash = a16cc745018cedc0da6794409d891cf74205b09897dde367da2ad272d76546f9
format = the-unmapped-world
generator_version = 0.63.0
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
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history,routes,sites,marks,spellbooks,rock,plans,moods,creatures,structures,sky,hooks,matter
...

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
dd6a03f9ade0159cca52156c554eec11786fbc1e25593d9270d9946fbba873ce

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

Full report and the rest of the output: [`docs/sample-world.md`](docs/sample-world.md). The history of the same world, as a readable report (`--level full` lists every event):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v24
level = summary
...
[ages]
a1 The Age of Elves: 0-2093, 2094 years; Elves (ra1) made by Esis (g1, good); 1 civilization founded: 1 at the awakening, 0 by secession
a2 The Age of Goblins: 2094-3326, 1233 years; Goblins (ra2) made by Slatbeex (g2, evil); 2 civilizations founded: 2 at the awakening, 0 by secession
[chronicle]
threshold = 46
events = 1173
shown = 232
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  settlements: 9 founded, 4 held at the end, 4 ruined
  wars: 0 declared, 6 defended; won 0, lost 4, drawn 2, open 0
  fate: alive in 6000: 1 region, 4 settlements, population 4635
  milestones: 4
...
[present]
year: 6000
civilizations alive: 11 of 11
...
...
```

The summary of this world is 710 lines: the ages, a chronicle of the 232 most notable of its 1,173 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

Full excerpt: [`docs/sample-world.md`](docs/sample-world.md).

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use, so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. Its relief map:

![Shaded relief map of the world generated from the phrase "The Unmapped"](docs/images/p1-elevation-map.jpg)

Rainfall, biomes, habitability and regions of the same world (captions in the sample file):

![Rainfall map of the same world](docs/images/p1-rainfall.jpg)
![Biome map of the same world](docs/images/p1-biomes.jpg)
![Habitability map of the same world](docs/images/p1-habitability.jpg)
![Region map of the same world](docs/images/p1-regions.jpg)

A city and two of the three great dungeons of the same world, as the generator planned them (`render --plan`, `render --site-plan`): the human city of Meam on its rivers, an undercroft on two levels with its vault, and a deep mine on four levels.

![Plan of the city of Meam: walls, gates, streets, lots, the square and its great buildings, with two rivers crossed by bridges](docs/images/p6-town-plan.png)
![Plan of a great dungeon, an undercroft on two levels with a vault](docs/images/p6-great-dungeon-undercroft.png)
![Plan of a great dungeon, a mine with drifts and workings on four levels](docs/images/p6-great-dungeon-mine.png)

An underground hold of another world, one panel per level (`render --hold-plan`): the great hall and the other halls on the first level, and below them a hub hall on each level with galleries and dwellings, joined by ways down.

![Plan of an underground hold on three levels: halls, galleries and quarter rooms](docs/images/p6-hold-plan.png)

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

**The world viewer (optional).** The Godot extension is off by default, so nothing above needs Godot. To build it and open a world in the viewer:

```
tools/ci/fetch-godot.sh                                   # downloads and verifies the pinned Godot 4.7.2 editor into ~/.cache/the-unmapped/tools/
tools/ci/fetch-art.sh                                     # downloads and verifies the art archives (about 280 MB; the art is not in the repository)
cmake --preset linux-gcc-release -DUNMAPPED_BUILD_GDEXT=ON
cmake --build --preset linux-gcc-release
B=~/.cache/the-unmapped/build/$(basename "$PWD")/linux-gcc-release
"$B/tools/worldgen-cli/worldgen-cli" generate --seed 42 --test-pattern --out ~/.cache/the-unmapped/out/seed42.db --force
~/.cache/the-unmapped/tools/godot-4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64 --path "$B/game" -- ~/.cache/the-unmapped/out/seed42.db
```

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
worldgen/     C++ library with no engine dependencies (include, src, tests with golden values and Python references)
tools/        worldgen-cli, the determinism lint (lint/) and the world hash script (ci/)
gdext/        C++ GDExtension for Godot: world reader binding, the 2D viewer's logic, the 3D terrain preview
game/         Godot project: viewer scenes (layout only, no scripts) and the shipped data
extern/       vendored third-party libraries at pinned versions
docs/         design/ (the design document and proposals), specs/ (one spec per stage), reviews/
```

Vendored libraries: SQLite 3.54.1, doctest 2.5.3, toml++ 3.4.0, stb_image_write 1.18 and godot-cpp 10.0.0 (used only when the Godot extension is built). Versions, sources, licenses and checksums are in [`extern/README.md`](extern/README.md).

## How the project is developed

The code is written by Claude Code agents with narrow roles, coordinated by a lead session and directed by Paul. Separating the roles that write code from the roles that test and judge it keeps a stage from grading itself.

The roles are lead, spec writer, generator engineer, test writer, determinism auditor, validation specialist, world critic, viewer engineer and build engineer. A stage moves through them in order: spec, implementation and tests written separately, determinism audit, validation, merge. Each phase ends with a human review. The role table is in the changelog, and the role definitions are in [`.claude/agents/`](.claude/agents). The working rules are in [`CLAUDE.md`](CLAUDE.md).

## Documents

| Document | What it is |
| --- | --- |
| [`CHANGELOG.md`](CHANGELOG.md) | Every merged stage, newest first |
| [`docs/sample-world.md`](docs/sample-world.md) | A full sample world report and history report |
| [`docs/design/design.md`](docs/design/design.md) | The design document: the specification for the whole project. Exported from a working document and read-only in this repository |
| [`docs/design/proposals.md`](docs/design/proposals.md) | Proposed changes, open questions and findings to carry back to the design |
| [`docs/specs/`](docs/specs) | The approved spec for each generator stage, with amendments made during implementation |
| [`CLAUDE.md`](CLAUDE.md) | Hard rules, how work is organized, and the build and test reference |
| [`tools/lint/README.md`](tools/lint/README.md) | The determinism lint's rules |
| [`worldgen/tests/reference/README.md`](worldgen/tests/reference/README.md) | The independent Python references and how to regenerate golden vectors |

## License

[MIT](LICENSE). Vendored libraries keep their own licenses, listed in [`extern/README.md`](extern/README.md).
