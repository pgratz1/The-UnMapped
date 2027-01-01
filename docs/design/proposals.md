# Design proposals

`design.md` in this folder is read-only: it is exported from a working document and overwritten on each update. Record proposed changes, open questions and discovered problems here. Paul carries them back to the design conversation, and accepted items appear in the next export of `design.md`.

## How to add an entry

Add entries at the bottom, newest last, using this shape:

```
### <short title>

- Date:
- Raised by: <agent role or person>
- Design doc section:
- Problem: what is wrong, unclear or missing
- Proposal: the suggested change
- Interim choice: what was done in the meantime, if anything
- Status: open
```

Status values: `open`, `accepted`, `declined`, `superseded`.

## Entries

### P6-04a Dungeon prizes: schema 25, table `dungeon_prize`, lead rulings

**Date:** 2026-12-15. **Stage:** P6-04a (generator 0.48.0). **Design sections:** 6 (derived features), 7, 13.

- **Schema 25:** new table `dungeon_prize (id, site, kind, subkind, ref, quality, worth, civ, figure, source_event)`; site kind 16 `den` in `derived_site`; `event_site.link` 4 (a relic carried to a lair); `goal_type` 5 lesser item and 6 cache; `inhabitant_type` 6 beasts and 7 a drawn monster kind; 36 `prizes.*` meta keys; world report v7. History stays byte-identical.
- **What the design should say** (section 6): a dungeon's prize may be an artifact, a book, a monster's hoard, a lesser magic item or a cache; a lost or cast-out relic draws a monster (the nearest living lair in its region or a neighbouring one within about 3 km, else a den on the spot); lesser magic items are stored as records and named at runtime; no prize lies in a place a living realm holds.
- **Lead rulings L-P1 to L-P11, R-I1, R-I2** are listed in spec `docs/specs/p6-04a-dungeon-prizes.md` section 27 and written into its sections. The ones that shape the rules: L-P7 (every holding state that P6-04 places in a dungeon is a prize row), L-P9 (the reader takes the tuning from meta), L-P10 and L-P10a (the floor: one lesser item for a world that would have neither an artifact prize nor an item, by the best-placed source and else "arms of the fallen", source 16, at the greatest fallen fortress), L-P11 (neighbouring lairs, smallest distance then id, no preference for the own region).
- **Restated targets:** no goal type above 55% of dungeons with a goal (spec r1: 45%) and neither kind above 80% of lesser prizes (70%), because content and cache share trade against each other and Paul wants caches and ore kept.
- **Open for the design conversation:** the world critic finds many worlds still thin (93 of 200 with three or fewer items and artifacts) and the undead over-represented among dens and carried relics; whether a den's tenant should be a named monster would need history, which is closed.

### P6-04a dungeon prizes: Paul's answers (neighbouring lairs, no boring worlds)

**Date:** 2026-12-15. **Stage:** P6-04a. **Design sections:** 6 (derived features), 13.

- **A neighbouring region's monster may carry off a relic** (Q-P6-04a-5, "yes I think so"): the lair rule of spec 4.3 widens from the relic's own region to that region and its neighbours, within 192 cells (about 3 km). Measured before the change: 88 of 98 loose relics have no living lair in their own region.
- **No boring worlds** (Paul): "as a principal, we should also ensure no boring worlds where none of these things happen." The lead reads this as a rule for every stage that adds content by chance: besides the share of worlds with each outcome, a stage states and measures a floor for its poorest world, and adds a guarantee where chance alone leaves a world with none of the stage's outcomes. For P6-04a (lead ruling L-P10): a world in which no dungeon holds an artifact or a lesser magic item gets one lesser item without a draw, at the eligible dungeon with the highest item chance (smallest site id on a tie).
- Lead rulings of the same round: ore caches stay in abandoned mines (the calibration had set them to zero to lower the cache share), and the ceilings on the cache share (PZ5, PZ7) are restated to about half, since content and cache share trade against each other.
- Viewer (Paul): the zoomed view still shows jagged lines and shapes; the map should zoom in smoothly well past today's limit. A drawing-only follow-up.

### P6-05 Land marks: schema 24, table `land_mark`, lead rulings

**Date:** 2026-12-14. **Stage:** P6-05 (generator 0.47.0, schema 24). **Design sections:** 6 (derived features), 7.

The stage adds table `land_mark (id, kind, region, x, y, radius, year, event, strength)` and 32 `marks.*` meta keys; history is byte-identical to 0.46.0. The design doc speaks of history scarring the land in general terms; what was built: eight kinds of mark (battlefield, plague, famine, sacked, ruin, ravaged, refuge, corrupted), each a disc round a cell or a whole region, sized by its dead, never removed (the runtime softens a mark with age). Corrupted woods come from blights, horrors, dark sanctums and evil relics lost in the wild.

Lead rulings: L-K1 32 meta keys; L-K2 lakes inside a region count as land for the covered share; L-K3 the end year is the history's, from meta; L-K4 four inconsistent inputs are fatal rather than skipped; L-K5 `SiteIndex::settlement_cell` is public; L-K6 audit advisory A5 needs no test; L-K7 target LM8 (no crowded box of single glyphs) stays a reported figure.

Markers by zoom (Paul, 2026-12-14): crowded battlefields, barrows and graves are one group glyph with a count when zoomed out and single markers when zoomed in; and from zoom 2 roads and trails are drawn as smooth lines of constant on-screen width. Rivers and borders are to follow.

For the design conversation: (1) the world critic finds that a raid's mark is sized by the monster's might rather than the raid's dead, and that most refuges have one size (a rule question for Paul); (2) 2048 as the default world size: at 2048 the caps on artifacts (40) and orders (12) bind, figures pass the 1024 bound, and dungeons with content fall to 22%; the lead recommends a stage of its own that scales caps and rates with map area.

### P6-05 land marks and P6-04a dungeon prizes: Paul's answers

- Date: 2026-12-14
- Raised by: the specs' questions Q-P6-05-1 to 4 and Q-P6-04a-1 to 4, decided by Paul ("I agree with all the recommendations")
- Land marks: the causes are battles, plagues and famines that killed, sacks, every ruin, monster raids that killed, overruns, regions renamed for ravage, hidden refuges and sanctums, and as corrupted woods blights, regions named for a horror, dark sanctums, holds lost to a horror and evil relics lost in the wild; no mark is ever removed, the game softens it with age; sizes as shipped in `game/data/derive/marks.toml`, the same on every map size; every raid that killed leaves its own mark.
- Dungeon prizes: a relic lost or cast out at the end of history is carried off by a living monster with a lair in the same region within about 750 m, and otherwise guarded in a den at its cell (the dead for an evil relic, else the region's dangerous beasts, else creatures of a monster kind that has laired there); a lesser magic item is a stored record only at this stage; caches and lesser items lie only in places no living realm holds; a relic enshrined in a fallen temple makes that temple a dungeon.
- Status: decided.

### P6-04 sites and dungeons: Paul's answers (prizes, world size, markers by zoom)

- Date: 2026-12-14
- Raised by: the lead (questions Q-P6-04-1 to 8, Q-V3D-13-7), decided by Paul
- Q-P6-04-1 to 7: as recommended and as built (no stored names; one burial ground per capital; tombs for rulers and casters; which ruins are dungeons; barrows at 400 dead or a named figure; which dead walk; an empty tomb or barrow is no dungeon).
- Q-P6-04-8, dungeon prizes: changed. Paul: "28% sounds too low, we don't want books to be the primary/only prizes in many cases. I like the idea of a lost or cast-out artifact drawing a monster to it. Also we could have dungeon's prizes be lesser magic items or large caches of gold, jewels etc." The lead's reading: a follow-up stage P6-04a in derivation (history stays closed): an artifact lost or cast out at the end of history draws a derived lair with a dungeon record, and dungeons gain lesser prizes (lesser magic items; caches of gold and jewels). The design doc's dungeon records (section 7) should name these prize kinds.
- Q-V3D-13-7, 2048 as the default world size: Paul leans to yes "unless this causes a lot of rework"; he tests on 2048 worlds on the 3D track. Open until the history targets are measured at 2048 (P6-05 validation).
- Map clutter (graves, battlefields and barrows crowding one place): Paul: "show it as you are now but then to allow zooming it to show more detail". The lead's reading: grouped markers when zoomed out, the individual markers when zoomed in; specified in P6-05.
- Status: decided; P6-04a and the 2048 measurement outstanding.

### P6-03 roads: Paul's answers (colour, trails, old roads, realm land, winding, long bridges)

- Date: 2026-12-12
- Raised by: the lead (questions Q-P6-03-1 to 6), decided by Paul
- Design doc section: 7 (derived content: roads), 13 (P6)
- Problem: six choices of the road network stage were built on the lead's recommendation and waited for Paul.
- Decision (Paul, 2026-12-12): (1) the road colour, a light core in a dark brown case, stays; (2) trails are shown by default; (3) abandoned roads stay on the map as old roads, and the 3D view should show them "as broken down and maybe with their bridges in ruins" (for the 3D track); (4) a road may cut across regions "if both regions belong to the same or allied realms, otherwise it should stay in its region": lead ruling L-N7, a road's allowed ground is its recorded regions and every region held, in the year it was built, by its builder or by a realm allied with the builder; (5) the typical road 1.1 to 1.3 times the straight line is right; (6) "a bridge's viability should be based on distance it crosses", the longest bridge of the era "on the order of 2.5km", so "a sea island less than that distance from the shore could have a bridge but a lake island further than that would require a harbor and sea lane": lead ruling L-N8, a bridge may cross at most 156 cells (2.5 km) of lake or sea in a straight run, still only where the two ends have no land route; a town further out keeps its recorded road undrawn and counted, since the history is closed and can no longer give it a harbour.
- Status: decided; built in P6-03. Open for the design conversation: islands further than 2.5 km whose recorded road cannot be drawn (a harbour and sea lane would have to come from history).

### License decided: MIT

- Date: 2026-11-15
- Raised by: Paul, with the lead session
- Design doc section: 10 (tech stack table, "License: To be decided") and 12 (open question "License and distribution")
- Problem: the license was undecided, and the repository is now public.
- Proposal: record the project as open source under the MIT license, with no plan to sell it. Mark the open question as decided. Note for milestone 9: the newer Piper and espeak-ng are GPL-3. Linking them is allowed, and it makes any distributed build that includes them GPL-3 as a whole while the project's own source stays MIT. Running the voice engine as a separate process avoids that.
- Interim choice: `LICENSE` (MIT) added at the repository root.
- Status: accepted (merged into design.md, 2026-11-15)

### Build output outside the source tree

- Date: 2026-11-15
- Raised by: Paul, with the lead session
- Design doc section: 10 (build and CI)
- Problem: the working checkout lives in a Dropbox folder, so build trees and generated worlds written into the repository would be synced.
- Proposal: state in section 10 that all generated files go to a build root outside the tree (`$HOME/.cache/the-unmapped/` by default, overridable with `UNMAPPED_BUILD_ROOT`), and that in-source builds are refused.
- Interim choice: the rule is recorded in the "Build and test" section of `CLAUDE.md`, with a `.gitignore` as a backstop.
- Status: accepted (merged into design.md, 2026-11-15)

### Build root override and per-worktree build trees

- Date: 2026-11-15
- Raised by: build-engineer
- Design doc section: 10 (build and CI); CLAUDE.md "Build output lives outside the source tree"
- Problem: CMake presets cannot read an optional environment variable with a fallback, so `UNMAPPED_BUILD_ROOT` cannot change a preset's `binaryDir` directly. Separately, worktrees sharing one `build/<preset>/` directory would share a CMake cache, which CMake rejects.
- Proposal: presets default to `<root>/build/<source dir name>/<preset>/`, where root is `$HOME/.cache/the-unmapped` (Windows: `%LOCALAPPDATA%\the-unmapped`). `UNMAPPED_BUILD_ROOT` is applied with `cmake --preset P -B "$UNMAPPED_BUILD_ROOT/build/P"`, and configure warns when it is set but unused.
- Interim choice: implemented as above and documented in CLAUDE.md "Build and test".
- Status: accepted (merged into design.md, 2026-11-15)

### Pinned dependency versions for the prototype

- Date: 2026-11-15
- Raised by: build-engineer
- Design doc section: 10 (Dependencies row), 4 (reproducible database file)
- Problem: the design doc names the dependencies but not their versions or the libraries chosen for TOML parsing and image writing.
- Proposal: record SQLite 3.54.1, doctest 2.5.3, toml++ 3.4.0 and stb_image_write 1.18 (stb commit 9600522) as the pinned set. Changing the SQLite version or its compile options is treated like a schema change: spec update, proposals entry, new golden hashes.
- Interim choice: vendored in extern/ with checksums in extern/README.md.
- Status: accepted (merged into design.md, 2026-11-15)

### P0 world schema starts with meta and layer only

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 6, 13
- Problem: Section 6 lists 24 tables. Most of their column types, units and blob formats are unspecified, so creating them all in P0 would freeze guesses that later phases must change. Rule 7 makes every schema change a version bump plus a proposal, which would mean heavy churn during the prototype.
- Proposal: Schema v1 has `meta` and `layer` only. Each phase adds its tables in its stage spec. During the prototype: one schema version bump per merged branch that changes the schema, one proposals entry per phase listing that phase's changes, a schema reference at docs/specs/schema.md from P1 on, and no migrations (readers accept exactly the current version; old worlds are regenerated).
- Interim choice: As proposed, in docs/specs/p0-02-world-db.md section 5.
- Status: accepted (merged into design.md, 2026-11-15)

### layer table gets a surrogate id column

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 6 (layer: name, width, height, format, data)
- Problem: Keyed by name alone, `layer` would be a WITHOUT ROWID table. SQLite stores whole rows in the interior pages of those, which is unsuitable for multi-megabyte blobs.
- Proposal: Add `id INTEGER PRIMARY KEY`, keep `name` UNIQUE, and record in section 6 that every table is STRICT with no REAL columns.
- Interim choice: Done in schema v1.
- Status: accepted (merged into design.md, 2026-11-15)

### Layer blob compression is a project codec

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 6 ("compressed blobs"), 4 (reproducible file)
- Problem: Section 6 says layer blobs are compressed but names no format. A general-purpose compressor would be a new dependency whose output must be byte-identical everywhere.
- Proposal: Codec 1 is a project delta-zigzag-varint encoding with zero runs, defined exactly in p0-02. A general-purpose codec (zstd or deflate) may be added later only if it is single-threaded, pinned and proven byte-identical, with a schema bump.
- Interim choice: Codec 1 is the default; raw (codec 0) is supported.
- Status: accepted (merged into design.md, 2026-11-15)

### Fractional numbers in TOML are decimal strings

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 10 (Data files: TOML), 4 (no platform math)
- Problem: Parsing TOML floats goes through platform or parser floating-point code before it reaches fixed point.
- Proposal: The loader rejects TOML float literals. Fractions are written as quoted decimal strings ("0.35") and parsed by project code into fixed point; integers stay plain TOML integers.
- Interim choice: As proposed, in p0-03.
- Status: accepted (merged into design.md, 2026-11-15)

### Seed phrase normalization

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 5 (World-creation settings: "Any 64-bit value or a text phrase")
- Problem: The design does not say how a phrase becomes 64 bits, or whether case and Unicode form matter.
- Proposal: Decide whether phrases are case-insensitive or Unicode-normalized before the create-world screen exists.
- Interim choice: UTF-8 bytes after trimming ASCII whitespace, hashed with a domain tag. Case and normalization are significant. The phrase is stored in meta.seed_phrase, so the same seed entered as a number and as its phrase gives different files.
- Status: superseded (design.md section 4 now specifies scrubbed phrases; implemented in generator version 0.2.0)

### worldgen-cli command list in section 10

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 10 (repository tree: "generate, inspect, export map images") vs 13 and CLAUDE.md (generate, render, report, hash)
- Problem: The two sections disagree on the command set.
- Proposal: Align section 10 with section 13.
- Interim choice: p0-04 follows section 13.
- Status: accepted (merged into design.md, 2026-11-15)

### Generator version is a manual constant

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 4 ("The database records the generator version")
- Problem: The design doesn't say what the version is. A git-derived version would change every world file on every commit and break golden hashes.
- Proposal: A hand-bumped MAJOR.MINOR.PATCH constant, bumped by any change to output bytes, with golden hashes updated in the same branch. Upgrading the vendored SQLite counts as such a change.
- Interim choice: 0.1.0 for P0; 0.2.0 from the scrubbed seed phrases (first use of the bump rule).
- Status: accepted (merged into design.md, 2026-11-15)

### P0 core numeric choices

- Date: 2026-11-15
- Raised by: lead, from the spec-writer's decisions list
- Design doc section: 4 (rules that make bit-identical output achievable)
- Problem: Section 4 requires fixed-point math, an own random generator and seed-stream hashing but names none of them.
- Proposal: record the choices in docs/specs/p0-01-deterministic-core.md: one Q32.32 fixed-point type with round-half-away-from-zero and overflow as a fatal error; xoshiro256** seeded by SplitMix64; SplitMix64-based hashing with domain tags for streams and location keys; 2D integer gradient noise; project SHA-256 for file and content hashes. Sine, cosine, exp and similar are deferred to P1.
- Interim choice: approved by the lead for P0 so work can proceed; open to change at Paul's P0 review.
- Status: accepted (merged into design.md, 2026-11-15)

### P0 implementation findings for the design doc

- Date: 2026-11-15
- Raised by: lead, from the P0 engineers, test writers and determinism auditor
- Design doc section: 4, 6, 10
- Problem: implementing P0 settled details the design doc does not record.
- Proposal: note in the design doc, or leave to the specs with a pointer to `docs/specs/`: (1) the world file is built in memory and written with SQLite `VACUUM INTO`, which makes its bytes independent of write order; confirmed with SQLite 3.54.1. (2) STRICT tables coerce a lossless REAL instead of rejecting it, so "no floating point in the database" is enforced by never binding one and by a `typeof` check, not by STRICT alone. (3) The TOML parser's number conversion is pinned to `std::from_chars` on every compiler so that malformed or extreme float literals are reported identically everywhere. (4) A seed phrase in a settings file may not contain control characters other than TAB and LF, although one given on the command line may. (5) `worldgen-cli` reads its arguments as UTF-16 on Windows and writes text output in binary mode.
- Interim choice: recorded in the amendments sections of `docs/specs/p0-01` to `p0-04`.
- Status: accepted (merged into design.md, 2026-11-15)

## Phase P1 Geography, first pass (2026-11-15)

### Map size means more land at the same scale

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 4 (16 m cells, map size a setting), 5 (map size "8, 16 or 32 km")
- Problem: the design does not say whether a larger map shows more land at the same scale or the same land in finer detail, nor which features keep their physical size.
- Proposal: cells are 16 m at every size, so 512, 1024 and 2048 cells are 8.2, 16.4 and 32.8 km. A larger map is more land at the same scale. The continent's outline, its large bays and the layout of mountain belts are specified in fractions of the map, so one continent fills every map; hills, ridges, erosion, rivers, lakes and region sizes are specified in metres and keep their size. State the nominal sizes as 8, 16 and 32 km with 16 m cells.
- Interim choice: as proposed, in `docs/specs/p1-00-geography-overview.md` section 2.2.
- Status: accepted (merged into design.md, 2026-11-18)

### Climate's latitude span is a fraction of the map

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 4 (Climate: "temperature from latitude"; "scale is compressed")
- Problem: a 16 km map spans no real latitude. A gradient per kilometre would give an 8 km world almost no climate variety and a 32 km world four times as much.
- Proposal: the north-to-south temperature difference is a tuning value per map (a map-fraction quantity), the same at every map size, standing for the larger land the map represents.
- Interim choice: recorded in p1-00 section 2.2 for the climate spec (second pass).
- Status: accepted (merged into design.md, 2026-11-18)

### Generator tuning is data, and shipped tuning changes bump the version

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 10 ("Content rules live in TOML data files under game/data/ and worldgen config"), 4 (generator version)
- Problem: the design says tuning lives in TOML but not where, how it is identified in a world, or whether changing it is a version change.
- Proposal: tuning is a data kind `worldgen` in `game/data/worldgen/`, one definition per stage, every field required, covered by `content_hash`. A change to the shipped data bumps the PATCH version and re-records the shipped-data golden hashes; algorithm golden tests use a frozen fixture copy so tuning work does not churn them.
- Interim choice: as proposed, in p1-00 section 6 (needs P0-03 amendment 16 for kinds with a schema per id).
- Status: accepted (merged into design.md, 2026-11-18)

### Rivers are rasters in P1; a river table later if history needs one

- See P1-02 section 9 (the entry is written there in full).
- Status: accepted (merged into design.md, 2026-11-18)

### Elevation is final after the elevation stage; hydrology does not carve

- See P1-02 section 9.
- Status: accepted (merged into design.md, 2026-11-18)

### Biome categories and the biome table

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 4 (six starting biomes; special cases for coast, river and high peaks), 6 (`region.biome`)
- Problem: the biome layer needs codes for water cells; the design does not say whether coast, river and peak special cases are separate biomes; a world file does not say what its biome codes mean.
- Proposal: biome definitions carry a fixed integer `code` and a colour. Categories: the six land biomes plus `ocean` and `lake`. River cells take the biome of their land; coast and peak special cases choose among the six. `blighted_waste` is assigned only by history. The biome stage writes a `biome` table (code, key, name, colour, water) into the world (schema version 2).
- Interim choice: as proposed, in p1-00 section 6.6 and 9.2.
- Status: accepted (merged into design.md, 2026-11-18)

### The layer catalogue is part of the schema contract

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 6 (schema rules; "a schema reference lives at docs/specs/schema.md")
- Problem: layers are rows of the `layer` table, so the DDL does not change when a layer is added, yet a reader depends on each layer's type and units.
- Proposal: the layer catalogue (name, type, units, meaning) is part of the contract recorded in `schema.md`. Adding a layer needs no schema version bump; changing a catalogued layer does.
- Interim choice: as proposed, in p1-00 section 4 rule 3.
- Status: accepted (merged into design.md, 2026-11-18)

### P1 schema changes (one entry per phase)

- Date: 2026-11-15
- Raised by: spec-writer
- Design doc section: 6 (schema growth)
- Problem: the phase's schema changes need one proposals entry (P0-02 5.2 rule 3).
- Proposal: first pass (elevation, hydrology): none; schema stays at version 1. Second pass: version 2 adds table `biome`; version 3 (or the same bump, if in one branch) adds table `region`. Updated 2026-11-16 with the second-pass specs: version 2 adds table `biome` (P1-04); version 3 adds table `region`, with `bounds` stored as four integer columns `x_min`, `y_min`, `x_max`, `y_max` because tables hold no blobs, and a new table `region_border` (border length, lowest crossing, walkable and river flags per pair of neighbouring regions; P1-06), which is how history finds where a pass or a bridge is worth building. The layer catalogue gains `walk_area` (connected walkable ground; P1-05).
- Interim choice: as proposed, in p1-00 section 9.
- Status: accepted (merged into design.md, 2026-11-18)

## Phase P2 Godot bring-up and viewer v0 (2026-11-15)

### Godot extension runs from a copy of the project in the build tree

- Date: 2026-11-15
- Raised by: viewer-engineer
- Design doc section: 10 (build output stays outside the source tree; repository layout)
- Problem: Godot writes its cache (`.godot/`) inside the project and loads a GDExtension from a path relative to the project; the cache location cannot be configured. With `game/` in a synced folder, opening it directly writes `.godot/` into the repository, and a link from `game/` to the build tree would be machine-specific and trip CI's clean-checkout check.
- Proposal: state in section 10 that Godot is always run on a copy of the project assembled under the build tree (`<build>/game/`: links to `game/`'s entries, the extension's output in `bin/`, Godot's `.godot/` cache), and that `game/` is never opened directly.
- Interim choice: implemented (`gdext/cmake/assemble_project.cmake`); `CLAUDE.md` and `gdext/README.md` describe it. Saving `project.godot` from the editor with safe save breaks its link; the build warns.
- Status: accepted (merged into design.md, 2026-11-18)

### Pinned engine: Godot 4.7.2 and godot-cpp 10.0.0

- Date: 2026-11-15
- Raised by: viewer-engineer
- Design doc section: 10 (Engine row: "pinned in the repo to the newest stable version that Terrain3D supports")
- Problem: the design gives the rule but not the version.
- Proposal: record Godot 4.7.2-stable (Terrain3D 1.1.0 states "Supports Godot 4.5-4.8+"; 4.8 was at beta when pinned) and godot-cpp 10.0.0-stable targeting GDExtension API 4.7, vendored in `extern/godot-cpp/`. The extension is an optional part of the build (`UNMAPPED_BUILD_GDEXT`, off by default) so `worldgen` and `worldgen-cli` never need Godot.
- Interim choice: as proposed; evidence and checksums in `gdext/README.md`, `extern/README.md` and `tools/ci/godot-4.7.2-stable.sha512`.
- Status: accepted (merged into design.md, 2026-11-18)

### Friction writing Godot code purely in C++ (P2 findings)

- Date: 2026-11-15
- Raised by: viewer-engineer
- Design doc section: 3, 8, 10 (C++ only, no GDScript)
- Problem: observed while building viewer v0 with godot-cpp 10 and Godot 4.7.2: (1) every method, signal and property visible to Godot needs hand-written registration, and scene-to-code wiring is by node name, checked only at run time; (2) iteration is rebuild then restart, with no hot reload, and godot-cpp adds about 1,100 files and three minutes to a clean build; (3) godot-cpp's defaults clash with a normal C++ library (exceptions off, static MSVC runtime, files written into the source tree) and each needed an override; (4) headless testing has traps: Godot idles instead of exiting if the extension fails to load, and the headless display has no window size, so layouts collapse; (5) Godot changes the working directory to the project, so relative command-line paths break; (6) Godot's integer is 64-bit signed, so unsigned 64-bit layer cells are shown as text; (7) a layout bug was invisible to a headless pixel check and found only in a windowed run; (8) sanitizer builds of the extension are impossible against the stock editor.
- Proposal: keep C++ only, and plan for it: every screen gets a headless check scene from the start, as the viewer has; section 10's "headless Godot runs for scene tests" becomes one CTest per screen, run where the pinned editor is available; budget CI time and a compiler cache for godot-cpp; revisit hot reload when gameplay iteration starts.
- Interim choice: all handled in `gdext/` and `extern/CMakeLists.txt`.
- Status: accepted (merged into design.md, 2026-11-18)

### Walkable terrain: slope and flatness as acceptance criteria

- Date: 2026-11-15
- Raised by: world critic and spec-writer, via the lead
- Design doc section: 4 (geography), 7 (runtime terrain), 8 (first person in both modes)
- Problem: the design gives no target for how steep terrain may be. The first accepted-looking elevation candidate had mountain land with a median slope of 45 to 60 degrees: every range was a wall a first-person player cannot walk up, and neither the images nor the existing step statistics showed it.
- Proposal: state in section 4 that terrain must be walkable at 16 m cells: cliffs and crags are features, not whole mountainsides. Acceptance is by slope statistics in `report` (share of land steeper than 35 and 45 degrees, median slope of high ground, share of flat lowland), with bounds set from real terrain. Consequence: on a 16 km continent peaks are about 900 to 1,500 m, not 2,000 m and more, in keeping with the compressed scale of section 4.
- Interim choice: the elevation design was reworked to these targets (candidate v14) and Paul preferred the earlier, steeper candidate; see "High peaks may be inaccessible; history opens the passes" below. The review is in docs/reviews/p1-01-elevation-v13.md.
- Status: superseded

### Every world has real uplands

- Date: 2026-11-15
- Raised by: world critic, via the lead
- Design doc section: 4, 5
- Problem: about a quarter of generated continents had almost no mountains (one small massif on an undivided plain), which leaves dwarves nowhere to live and history no natural borders or passes.
- Proposal: require, by construction in the elevation stage, that every world has a minimum share of high ground forming at least one range. Do not relax the statistics to admit mountain-light worlds.
- Interim choice: adopted as a requirement for the elevation redesign.
- Status: accepted (merged into design.md, 2026-11-18)

### High peaks may be inaccessible; history opens the passes

- Date: 2026-11-15
- Raised by: Paul, at the review of the elevation candidates
- Design doc section: 4 (geography), 5 (history), 7 (runtime terrain)
- Problem: making all mountain land walkable (candidate v14) turned every continent into one smooth central massif. The candidate with long, dramatic ranges (v13) has high ground too steep to walk.
- Proposal: keep the dramatic ranges. Some areas of a map may be unwalkable, at least initially: high peaks and steep range flanks are barriers. Civilizations forge roads and passes through such regions over time, as part of the history simulation, so what the player can reach in the present day depends on what history built. Geography reports how much land is steep and whether natural passes exist; it does not require mountains to be walkable.
- Interim choice: the elevation stage follows v13 with somewhat more erosion (P1-01); walkability statistics in `report` become descriptions, not limits. This supersedes the entry "Walkable terrain: slope and flatness as acceptance criteria" as a requirement; the statistics stay.
- Status: accepted (merged into design.md, 2026-11-18)

### Natural passes through the ranges

- Date: 2026-11-15
- Raised by: world critic, via the lead
- Design doc section: 4 (geography), 5 (history)
- Problem: in the adopted elevation candidate the ranges are closed walls with open ends. Measured at 1024, a median of 1.3% of land above 500 m can be reached on foot, no walkable route climbs above about 250 m, and walkers go round a range (detours of 1.5 to 3 times, up to 10 times). There are no saddle passes, so history has no natural crossing to fortify, tax or fight over; every crossing must be a built road.
- Proposal: decide whether ranges should have a few natural passes. A cheap way: one more low-frequency noise lowers the mountains only where its zero line crosses a belt, giving one to three cols 500 to 800 m wide per range and leaving crests elsewhere alone. It changes every world's bytes but no outline or range layout.
- Interim choice: Paul decided on 2026-11-17 to add natural passes, together with the deferred fix for very steep smooth faces where a range meets the sea (P1-01 limitation 11), as one elevation revision. Until it merges: no passes in P1-01 as first merged. Low coastal cliffs also seal off a few lowland pockets (for example 12 km² on 1024 seed 18); they are left as they are.
- Update 2026-11-17, after five exploration rounds and two critic reviews (specified in P1-01, generator 0.6.0): passes sit at true saddles of each range's drainage divide and are a lowering of the range's envelope before erosion, so erosion and rivers shape them like any other ground. The cut at a col is capped by one tuning value (500 m, chosen by Paul on 2026-11-17 after comparing 400, 500 and 600; 400 to 600 m is the range that still looks natural), so pass height follows the terrain: naturally low saddles become low gates, others stay high cols. Walkability is an outcome, not a requirement: at 500 m about two passes in five are walkable end to end. Paul accepts this as realistic: history may improve a pass, and a player character with magic may find another way over. The steepest-step bound is 150 m at every map size again.
- Update 2026-11-17, after the merge of generator 0.6.0: Paul looked at the passes and accepts them as they are. The critic's follow-ups (low gates that cut a range nearly to the plain, a mountain lake sometimes erased on a crossing) are not to be pursued now; they stay listed in docs/reviews/p1-01b-elevation-passes-critic.md.
- Status: accepted (merged into design.md, 2026-11-18)

### Every world's hash depends on the shipped tuning files

- Date: 2026-11-16
- Raised by: generator-engineer, via the lead
- Design doc section: 10, 13 (determinism, golden hashes)
- Problem: once the `worldgen` tuning kind is registered (P1-01), the content hash of the loaded data is written into every world, including worlds generated with no geography stage. Any change to a shipped tuning file therefore changes every golden hash, the P0 ones included.
- Proposal: accept it and say so in section 13: a shipped tuning change is an output change, bumps the generator version and re-records all golden hashes (already the rule in "Generator tuning is data, and shipped tuning changes bump the version").
- Interim choice: as proposed; `p0-worlds.txt` was re-recorded with generator version 0.3.0.
- Status: accepted (merged into design.md, 2026-11-18)

### Second-pass geography: choices of taste for Paul

- Date: 2026-11-16
- Raised by: spec-writer, via the lead
- Design doc section: 4 (geography), 5 (history)
- Problem: the climate, biome, resource and region specs (P1-03 to P1-06) had to choose where the design is silent.
- Proposal: confirm or change each. (1) One prevailing wind per world, drawn uniformly from eight directions, so rain shadows differ between worlds. (2) A cool climate: 5 to 9 °C at sea level north to south, 6.5 °C per km of height, so alpine ground starts near 1,000 m. (3) Five natural biomes only: alpine, highland moor, forest, grassland, marsh; blighted waste stays a history overlay. (4) Resource and habitability scores are absolute, not relative to each map, so a poor world is poor. (5) Habitability weights fertility 45, fresh water 30, timber 15, ore 10; history reweights by race. (6) Regions of about 2 km² (roughly 12, 45 and 180 per map at 512, 1024 and 2048), bordered on ridges and large rivers, with placeholder names such as "East Wood II"; history gives cultural names later. (7) No sea regions; lakes belong to land regions.
- Interim choice: as listed; all numeric acceptance ranges in these specs are provisional until the first implementation sweep.
- Status: accepted (merged into design.md, 2026-11-18)

### Pass sites are stored in the world file

- Date: 2026-11-17
- Raised by: spec-writer, via the lead
- Design doc section: 5 (history), 6 (schema growth)
- Problem: history needs to know where the passes are (places to fortify, tax, fight over, build a road), and they cannot be recovered from the stored layers: a pass is a decision of the elevation stage, not a property the height field shows unambiguously.
- Proposal: a table `pass`, one row per pass in site order: range id, kind, whether the cut was capped, the col cell, the natural saddle height and the col height, and the crossing path. This is the first table beyond `meta` and `layer`, so the schema goes to version 2 with generator 0.6.0; the planned `biome` table then takes version 3 and `region` with `region_border` version 4.
- Interim choice: as proposed, specified in P1-01 section 9.1 and P1-00 section 9.3.
- Status: accepted (merged into design.md, 2026-11-18)

### Schema version 3: the biome table and the stored wind direction

- Date: 2026-11-17
- Raised by: spec-writer and world critic, via the lead
- Design doc section: 4 (geography), 6 (schema growth), 7 (runtime)
- Problem: the biome layer stores codes whose meaning lives in the data files, so a world file needs the biome definitions it was generated with; and the prevailing wind of a world, which the runtime will want for weather and vegetation, was computed by the climate stage but not stored.
- Proposal: schema version 3, with generator 0.8.0 (the biome stage). Table `biome` (id, key, name, colour, water flag), one row per biome definition, written by the biome stage. Table `climate` (one row: `wind_toward`, the direction the wind blows toward as one of eight codes), written by the climate stage; the climate layers do not change. Both tables exist in every world, empty when their stage did not run. `region` and `region_border` remain planned as version 4.
- Interim choice: as proposed, specified in P1-04, P1-03 and docs/specs/schema.md.
- Status: accepted (merged into design.md, 2026-11-18)

### Biome thresholds scale with map size

- Date: 2026-11-17
- Raised by: world critic and spec-writer, via the lead
- Design doc section: 4 (geography)
- Problem: rainfall depends on map size (air dries as it crosses land; median land rainfall is about 825, 755 and 680 mm at 512, 1024 and 2048 cells), so one fixed forest threshold made small maps almost all forest and large maps half open country.
- Proposal: each biome rule's rainfall bounds are multiplied by a per-size factor held in the tuning file (1.125, 1, 0.875), so forest starts at about 810, 720 and 630 mm. Thresholds are not set from each world's own rainfall quantiles: that would give every world the same shares and erase the differences that come from where the ranges lie and which way the wind blows. Measured on 108 worlds: forest 27 to 64% and grassland 16 to 59% of land, every biome present in every world, none above 65%. Marsh still grows with map size (about 1, 2.4 and 5.7% median), because larger maps have more flat lowland; accepted.
- Interim choice: as proposed, specified in P1-04.
- Status: accepted (merged into design.md, 2026-11-18)

### More natural biomes, per-world temperature, a thinner coastal forest

- Date: 2026-11-17
- Raised by: world critic (reviews of climate and biomes), decided by Paul
- Design doc section: 4 (geography), 5 (peoples and beasts by biome)
- Problem: with five natural biomes every range had the same rings (bare peak, moor) on its wet and dry sides, grassland was one undivided kind, rivers crossing open country had bare banks, marsh was thin ribbons that never formed a region, every world had the same temperatures, and the first kilometre of every coast was forest even on the dry side.
- Proposal (Paul, 2026-11-17: "add all of them for more variety"; yes to temperature; yes to the coast): four additions to the natural biomes: heath (dry upland on the lee side of a range), steppe (the dry heart of a rain shadow), wet woodland (along rivers through open country), and fens (marsh allowed to form broad wetlands, enough to be a homeland). Each world gets its own overall temperature, about 2 °C either way. The coastal rain bonus is reduced so lee coasts read as dry. The design doc's list of six biomes (five natural and blighted waste) grows accordingly; races, beasts and the runtime's planting should take the new biomes into account.
- Interim choice: to be specified as a revision of P1-03 and P1-04 after the first biome stage merges (generator 0.8.0); calibrated on real worlds and reviewed by the world critic before the spec is fixed.
- Status: accepted (merged into design.md, 2026-11-18)

### Large maps may have unusual worlds

- Date: 2026-11-18
- Raised by: validation specialist, decided by Paul
- Design doc section: 4 (geography)
- Problem: a sweep of twenty worlds at the largest map size found two outside elevation's hard acceptance bounds: one with almost no high ground (3% of land above 500 m; one short coastal range on a broad lowland continent) and one with a summit of 2,931 m against an intended maximum of 2,800 m. The mountain guarantee measures the footprint of the mountain belt, not the height reached, and the height scaling leaves the very top unbounded.
- Proposal (Paul, 2026-11-18): leave it; this is natural variation between worlds. The affected bounds at the largest size become descriptive: an occasional large world is nearly flat or has an unusually tall peak. This qualifies the earlier entry "Every world has real uplands", which still holds at the two smaller sizes.
- Interim choice: no change to elevation; the acceptance ranges for the largest size are widened in the specs with the next revision, and the two worlds stay recorded in docs/reviews/p1-04-biomes-validation.md.
- Status: accepted (merged into design.md, 2026-11-18)

### Schema version 4: the stored per-world temperature offset

- Date: 2026-11-18
- Raised by: spec-writer, via the lead
- Design doc section: 4 (geography), 6 (schema growth), 7 (runtime)
- Problem: each world now has its own overall temperature (Paul's decision of 2026-11-17), which the runtime and the history phase need to know and which cannot be recovered exactly from the temperature layer.
- Proposal: schema version 4, with generator 0.9.0. Table `climate` gains the column `temp_offset_dc` (tenths of a degree, between −20 and +20 with shipped tuning). Table `biome` keeps its shape and has twelve rows (ocean, lake, nine natural biomes, blighted waste). `region` and `region_border` move to version 5.
- Interim choice: as proposed, specified in P1-03, P1-04 (third version) and docs/specs/schema.md.
- Status: accepted (merged into design.md, 2026-11-18)

### Wild food (forage) as a fifth resource score; habitability treats water as a necessity

- Date: 2026-11-18
- Raised by: spec-writer and world critic, approved by the lead
- Design doc section: 4 (geography: resources, habitability), 5 (peoples), 6 (history: homelands, settlement)
- Problem: the resource scores valued land only as farmland, timber or ore, so marsh, fen, wet woodland and coasts were worth nothing, although the design has hunting and fishing feed settlements and wild-land peoples live there. The earlier habitability sketch added water as one bonus among others, so dry ground far from any river could still score well.
- Proposal: a `forage` score (wild food: game, fowl, fish, reeds), from a per-biome value held as data plus a bonus within 300 m of the sea, a lake or a large river. History uses it as a second food source and for peoples of wild places. Habitability is a weighted mean of fertility (55), forage (20), timber (15) and ore (10), multiplied by a fresh-water factor between 0.25 and 1 and reduced by slope, flooding and very small walkable pockets; there is no separate coast bonus, since the sea's value comes through forage. Steppe fertility is 0.7 and "fertile" land is fertility 0.65 or more, so forest (0.7) counts as clearable farmland. All scores are absolute (0 to 255), not normalized per world, so a harsh world reads as harsh. Small maps are mostly mountain: at the smallest size a world may have well under a third of its land walkable in one piece, and that bound is descriptive there. This revises item (5) of "Second-pass geography: choices of taste for Paul".
- Interim choice: as proposed, specified in P1-05 (second version), generator 0.10.0. The stage writes layers only; the schema stays at version 4, the layer catalogue gains `forage`, and `region` becomes layer 19. Weights and per-biome values are tuning data and can be changed without a code change.
- Status: accepted (merged into design.md, 2026-11-18)

### Habitability weights revised after the critic's review (design doc section 4 now out of date)

- Date: 2026-11-18
- Raised by: world critic, approved by the lead
- Design doc section: 4 (geography: resources and habitability)
- Problem: the design doc gives the habitability weights as fertility 55, forage 20, timber 15, ore 10. With those weights forest outscored grassland in every world reviewed, lake shores scored below the land behind them, and at the smallest map size some worlds had no rich ore reachable on foot (`docs/reviews/p1-05-resources-critic.md`).
- Proposal: weights fertility 70, forage 15, timber 10, ore 5; an alluvial fertility bonus of 0.15; a milder flood penalty (factor 0.75 on ground within 0.5 m of the water level); ore exposure that favours lower, less steep ground. The design doc could give the weights as tuning data ("farmland weighs most") instead of fixed numbers.
- Interim choice: as proposed, in spec P1-05 revision r2 and generator 0.10.0 (merged). All of it is tuning data in `game/data/worldgen/resources.toml`.
- Known limits, accepted for now: the banks of large rivers score slightly below their hinterland (wet biomes have low fertility); lowland regions differ little from each other (a fix needs code, for example low-frequency soil variation); coasts score below inland, so ports must come from forage and river mouths in the history phase; rich ore is often on crags nobody can walk to, so history should site mines by "ore near a walk area"; the smallest maps are tight and need homeland fallbacks.
- Status: open. Merged into design.md, 2026-11-21.

### Paul's decisions of 2026-11-18: heath stripe, fen patches and habitability limits stay as they are

- Date: 2026-11-18
- Raised by: lead, decided by Paul
- Design doc section: 4 (geography: biomes, resources and habitability)
- Problem: two world-critic follow-ups were open. Biomes: heath shows as a stripe along mountain flanks on some worlds, and fens are blocky patches on the largest maps (`docs/reviews/p1-04b-biome-variety-critic.md`). Resources: the limits listed in the entry above (river banks below their hinterland, little contrast between lowlands, habitability falling to zero along the sharp line where mountain flanks begin).
- Proposal: none needed in the design doc.
- Interim choice: Paul decided to leave the heath stripe and the fens as they are, and to accept the habitability limits for now. Soil variation between lowlands is to be reconsidered only if the regions stage or the history phase needs more contrast. The explored alternatives (a height-above-valley term for heath, with or without noise) stay on branch `p1/04c-heath-fen-explore` and are not merged.
- Status: decided. Merged into design.md, 2026-11-21.

### Schema version 5: regions, region borders and biome counts per region

- Date: 2026-11-18
- Raised by: spec-writer, approved by the lead
- Design doc section: 4 (Regions), 6 (table list, schema versions)
- Problem: the design plans schema version 5 with tables `region` and `region_border`, without their columns. Beast placement and race preferences need the biome mix of a region, not only its dominant biome, and history needs to know where ore can be reached.
- Proposal: schema version 5, with the regions stage, adds `region` (id, name, dominant biome, bounds as four integer columns, seed cell, landmass, cell counts of lake, river, coast and walkable ground, largest river class, main walk area, mean and highest elevation, the means of the six resource scores, the 90th percentile of habitability, and counts of rich ore and of rich ore within 300 m of walkable ground), `region_border` (one row per pair of neighbouring regions: border length, the height and cell of the lowest crossing, walkable and large-river pair counts, largest river class, and the smallest id and number of natural passes crossing it) and `region_biome` (cells of each biome in each region; new, not in the design's table list).
- Interim choice: as proposed, specified in P1-06 and `docs/specs/schema.md`; generator 0.11.0.
- Status: open. Merged into design.md, 2026-11-21.

### Regions: how borders, large rivers, uplands and counts are settled

- Date: 2026-11-18
- Raised by: spec-writer, approved by the lead
- Design doc section: 4 (Regions)
- Problem: the design says regions are "bordered on ridges and large rivers" and "roughly 12, 45 and 180 per map", but not how borders are found, what a large river is, or what happens to mountain land. A prototype on generator 0.10.0 worlds showed that a climbing cost puts borders along contour lines, not ridges.
- Proposal: (1) borders come from a travel cost that is cheap along valleys and dear over ridges (cost weighted by height above the nearest stream); (2) a large river drains more than about 4 km², and its two banks belong to different regions where both have a settlement site; (3) add "Mountain massifs wider than about a kilometre form upland regions of their own; narrower ranges are divided along their crest between the regions on either side"; (4) counts: with 2 km² regions the measured counts are 13, 49 and 200, since land is about 40% of the map. Either say "about 2 km² each, roughly 13, 50 and 200 per map", or keep 12, 45 and 180 and accept regions of about 2.3 km². Paul's choice. (5) Placeholder names have the form "Northwest Wood II" (sector, biome noun, numeral), built from data; islands of any size are regions.
- Interim choice: as proposed, with 2 km² regions (seed spacing 1200 m, a tuning value), specified in P1-06. Paul decided on 2026-11-18 to keep 2 km² regions and to restate the counts in the design doc as roughly 13, 50 and 200 per map. Revision r2 of the spec, after the world critic's review (`docs/reviews/p1-06-regions-critic.md`), added two rules before the merge: a natural pass is attached to at most one region border, the one its path crosses nearest the col, so that a pass is never counted on two borders; and two more name nouns, "Mere" for a region that is at least half lake and "Fells" for an upland region whose dominant biome is not alpine, heath or highland moor. Merged as generator 0.11.0 on 2026-11-19.
- Status: open (decided by Paul; design doc section 4 to be updated). Merged into design.md, 2026-11-21.

### Viewer: layer units and region names come from a copy of the catalogue

- Date: 2026-11-18
- Raised by: viewer-engineer
- Design doc section: 6 (world database), 8 (viewer), 10 (`worldgen` public API)
- Problem: the viewer now shows each cell's value in display units (metres, degrees Celsius, millimetres a year, score out of 255) and the names of its biome and region. worldgen's public API names the palette of a layer but not its unit or meaning, so the viewer restates the layer catalogue of spec P1-00 section 4 (`gdext/src/viewer/layer_catalogue.cpp`); a unit change in the catalogue would not reach the viewer unless someone edits that copy. Likewise worldgen's `RegionRecord` (what `report` reads of table `region`) leaves out the name, so the viewer takes it from column 1 of the raw row after worldgen's `read_region_rows` has checked the rows. Smaller friction from the same work: in godot-cpp 10, `const godot::String + "literal"` is an ambiguous overload in some contexts and every such literal needs wrapping in `godot::String(...)`; and a legend is a hand-built `ItemList` with generated swatch textures, since Godot has no colour-legend control.
- Proposal: worldgen gains a public, read-only layer catalogue (name, unit, decimal scale, special values) beside `registered_palette`, and the region record carries `name`. The create-world screen and the in-game map will need the same information, so it belongs with the data rather than in each screen.
- Interim choice: the viewer keeps its copy of the units of P1-00 4 and reads the name column itself; a layer it does not know is shown under "Other" with its raw value.
- Status: accepted by Paul on 2026-11-22 (P4 overview decision 1). Merged into design.md, 2026-11-23.

### Paul's decision of 2026-11-19: P1 Geography approved; the critic's recommendations accepted

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 4 (geography), 5 (history), 13 (phases)
- Problem: phase P1 ends with Paul's review. The world critic's review of the finished geography (`docs/reviews/p1-06-regions-critic.md`) closes with recommendations for the history phase.
- Proposal: none; a record. Paul read the review, accepted its recommendations and approved P1. For P3 this means: the default map size, 1024, is the reference size for tuning and judging history, since 512 worlds have room for few peoples and suit a short history, not all six races; history locates a pass by its col (`pass.col_x`, `col_y`) and the `region` layer; a border counts as a river border by the share of its length that follows the river, not by any river pair; islets below about 0.3 km² are ignored as homes; homelands in wild uplands are chosen by region and biome, since little of that ground is walkable; ports come from history (forage and river mouths), since coasts score below the interior; lowland borders are political lines.
- Interim choice: the P3 specs follow these points.
- Status: decided. Merged into design.md, 2026-11-21.

### History: quiet intervals advance in steps so that flare-ups can interrupt them

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 5 (Deep time: quiet intervals, flare-ups)
- Problem: a quiet interval "advances the world in one jump", yet it "can be interrupted" when a tension measure crosses a threshold. A single jump cannot be interrupted part-way, and the design does not say how often tension is checked.
- Proposal: a quiet interval is a sequence of quiet steps (25 years by default, tuning); after each step the tension measure is evaluated and, above the threshold, a flare-up (a short active phase) starts the next year. Consecutive quiet steps without change are written as one summary event spanning them.
- Interim choice: as proposed, in `docs/specs/p3-00-history-overview.md` 4.1 and 4.4.
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### History: the calendar starts at the first elven awakening

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 5 (Deep time, awakening table), 6 (`meta` end year)
- Problem: the design gives years relative to the span ("year 0", "around year 2,100") but does not fix year 0 or the present, nor whether there are months.
- Proposal: years are integers; year 0 is the first elven awakening; the present is year E, the history span (6,000 by default), stored as `meta.history_end_year`; events within a year are ordered by event id. Eras shown to players are derived at runtime.
- Interim choice: as proposed (P3-00 2.1).
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### History: P3 creates only the creator gods

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 5 (Gods and the order of the races), 13 (P3 and P5 rows)
- Problem: each awakening is "an event with a god, a year and a place", but the pantheon and god interventions are phase P5.
- Proposal: P3 writes one named creator god per race (with its camp) into table `god`, so that awakening events name their creator; the rest of the pantheon, domains and interventions come with P5, which adds columns with a schema bump. P3 defines the seam for interventions and for the divine script (design 14): an intervention source consulted once per tick, empty in P3; `meta.param.divine_script` records the script's hash or nothing.
- Interim choice: as proposed (P3-00 9.2).
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### History: territory is held by whole regions

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 5 (claim a region), 13 (P4 territory overlay by year)
- Problem: the design does not say at what grain territory is held, and P4's timeline must show it at any year cheaply.
- Proposal: a region is held by at most one civilization at a time; table `region_control` stores ownership intervals (region, from year, to year, civilization, causing event), and `settlement_census` the settlement states by year, so a viewer answers any year without replaying the log.
- Interim choice: as proposed (P3-00 6.4).
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### History: the event log stores facts, not summaries

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 6 (table `event`: `summary`, `site_id`), 14 (enrichment needs structure)
- Problem: the design's `event` table has a `summary` column, while its rules say that text shown to players is generated at runtime from records and templates. Sites do not exist before P6.
- Proposal: `event` holds kind, year and end year, phase, region, settlement and a salience score; participants with roles, integer values and causes are in `event_participant`, `event_value` and `event_cause`. Sentences are rendered from a catalogue of event kinds with templates (data), in the history report, the viewer and the game. `site_id` is added with the sites in P6. The catalogue of kinds, roles and value keys is part of the schema contract, as the layer catalogue is.
- Interim choice: as proposed (P3-00 6.2, 6.3).
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### History: event rules are code with TOML tuning in P3; roads and improved passes wait for P5

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 3 / 5 (event rules as hand-edited TOML; tick loop "build a road"; "Mountains, passes and roads in history"), 13 (P3 row)
- Problem: the design lists event rules among the TOML data and puts road building and pass improvement in the tick loop, while the P3 row of section 13 lists civilizations, settlements, wars and ruin only.
- Proposal: in P3 the rules are code from the stage specs, with every number in TOML tuning (kind `history`) and the report templates in data; whether conditions and effects should become data is decided in P5, once it is clear which rules need to vary. Roads and improved passes come with P5 (table `road`); P3 treats passes as fixed crossings.
- Interim choice: as proposed (P3-00 8.4, 15).
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### History: schema versions 6 and 7

- Date: 2026-11-19
- Raised by: spec-writer (P3-00)
- Design doc section: 6 (table list, schema versions)
- Problem: the design's table list is the target for all phases; P3 needs a subset, some tables the list does not have, and the `meta` keys for the world-creation settings.
- Proposal: schema 6 (chronology): `race`, `race_biome` (new: preferred biomes as rows), `culture`, `god` (creator gods), `age`, and the world-creation settings as required `meta` keys (including those P5 will use, so they need no later bump). Schema 7 (history engine): the event catalogue as tables `event_kind`, `event_kind_role` and `event_kind_value` (new; the world carries the kinds, roles, value keys and report templates it was generated with, so readers need no copy of the catalogue, and worldgen exposes the catalogue and the sentence renderer as library functions), `phase`, `event` (whose `kind` refers to `event_kind`), `event_participant`, `event_cause`, `event_value` (new), `civilization`, `settlement`, `settlement_census` (new), `region_control` (new), `relation` (with an end year). The later P3 stages add rows and catalogue entries, not columns.
- Interim choice: as proposed (P3-00 6.1); exact DDL in the P3-03 and P3-04 specs.
- Status: open (interim choice accepted by Paul, 2026-11-19; design doc to be updated). Merged into design.md, 2026-11-21.

### Paul's decisions of 2026-11-19: the P3 interim choices are accepted; names are ASCII and unique

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (history), 6 (world database), 13 (phase P3)
- Problem: the P3 overview (`docs/specs/p3-00-history-overview.md` section 15) and the first stage specs put fourteen questions to Paul, each with an interim choice.
- Proposal: none; a record. Paul accepted every interim choice: (1) quiet intervals advance in 25-year steps with tension checked after each; (2) year 0 is the first elven awakening and the present is the span; (3) P3 creates one named creator god per race, the rest of the pantheon is P5; (4) territory is held by whole regions; (5) events store facts and are rendered from templates, with no `summary` column, and `site_id` waits for P6; (6) event rules are code with their numbers in TOML in P3, data-driven rules are decided in P5; (7) roads and improved passes wait for P5; (8) 512 worlds run all races with fewer civilizations and are not judged for quality; (9) one culture per race in P3; (10) the history report is `report --history`; (11) the P5 world-creation settings are stored in `meta` from schema 6 and `--divine-script` is refused until P5; (12) the six cultures' first naming data stands as a starting point (a data edit later); (13) names are ASCII only (letters, space, apostrophe, hyphen); (14) names are unique across the whole world and across kinds.
- Interim choice: the P3 specs already follow these.
- Status: decided. Merged into design.md, 2026-11-21.

### History: with a subset of races the first one present opens history; every race keeps its creator god

- Date: 2026-11-19
- Raised by: spec-writer (P3-03)
- Design doc section: 5 (Gods and the order of the races; awakening table; world-creation settings, "Races present: any subset; the order of appearance never changes")
- Problem: the design dates each awakening as a share of the span, with the elves at year 0, and allows any subset of races, but does not say when history starts if the elves are left out, or whether the god of a race that is left out exists.
- Proposal: the first present race awakens at year 0; every later present race keeps its own share of the span and its own small shift from the seed, so its date does not depend on which other races were chosen. Ages are numbered over the present races only. Every race has its creator god in the world, present or not, so a god keeps its name whichever races are chosen; a god whose race is absent created nothing in that world.
- Interim choice: as proposed (`docs/specs/p3-03-chronology.md` C3, 5.2, questions 1 and 2).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### History: active phases scale with the history span; the detail level sets the simulated share

- Date: 2026-11-19
- Raised by: spec-writer (P3-04)
- Design doc section: 5 (Deep time: "of which roughly 1,200 are simulated in detail"; world-creation settings: history span 2,000 to 12,000, history detail sparse, normal, dense)
- Problem: the design gives the simulated years for the default span only. Fixed phase lengths cannot keep the share of simulated years sensible across the span range: 1,200 years would be 60% of a 2,000-year history and 10% of a 12,000-year one. The design also does not say how the last race's opening phase and the final phase meet when the last age is short.
- Proposal: phase lengths are tuned in years at the 6,000-year default and scaled in proportion to the span, so the detail level fixes the share (sparse about 12%, normal about 19-20%, that is 1,110-1,200 of 6,000 before flare-ups, dense about 28%). The final phase is at most its length and starts where the last opening phase ends, so with the shipped numbers the orcs' age is usually active from their awakening to the present. A floor (10%) and a cap (45%, flare-ups included) are guaranteed by the scheduler. Each flare-up is marked by a `flare_up` event.
- Interim choice: as proposed (`docs/specs/p3-04-simulation-engine.md` sections 4.1 and 5, questions 1 to 3 and 6).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### History: peoples expand within reach of their capital and spread by secession

- Date: 2026-11-19
- Raised by: spec-writer (P3-05)
- Design doc section: 5 (Tick loop: "found a settlement, claim a region"; races: humans "spread quickly over land left open or ruined")
- Problem: the design does not say how far a civilization expands. Without a limit, in a peaceful history the first two races fill every region they like long before the later races awaken: in the first prototype the elves and goblins held 46 of 50 regions of a 1024 world and the humans awoke on a bare peak.
- Proposal: a civilization founds settlements only in free regions within a few hops of its capital region (elves, dwarves and faeries 1, goblins and orcs 2, humans 3, from the race's `expansion`), and only in land it rates at least 70% as well as its home. A succession crisis in a large realm may split it, and the new civilization expands from its own capital; that is how a people spreads beyond its reach. At the present about 31 of 49 regions are held at 1024, leaving free land for later races and for conflict.
- Interim choice: as proposed (`docs/specs/p3-05-peoples.md` 9.3, 10.3, questions 2 and 5).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### History: a population density per race

- Date: 2026-11-19
- Raised by: spec-writer (P3-05)
- Design doc section: 5 (races: elves "few in number", goblins "numerous"; Peoples table)
- Problem: the race data has no field that says how many of a people a region supports; lifespans and growth rates describe time, not numbers.
- Proposal: a new race field `density_permille` (elves 300, goblins 900, dwarves 700, faeries 250, humans 1000, orcs 800) scales the capacity of every region for that race. A data change, not a schema change.
- Interim choice: as proposed (`docs/specs/p3-05-peoples.md` 5.1, 12.2, question 1).
- Status: accepted by Paul, 2026-11-19 (deriving density from age appeals to him but would be hard to tune; the explicit field stays); design doc to be updated. Merged into design.md, 2026-11-21.

### History: random pressures act only in active phases; migration waits for conflict

- Date: 2026-11-19
- Raised by: spec-writer (P3-05)
- Design doc section: 5 (Quiet intervals: "populations drift toward what the land supports"; tick loop item 4; item 5 "migrations")
- Problem: the design lists plague, famine and succession crises as tick-loop pressures and migrations among the consequences, but does not say whether quiet intervals have pressures or what a migration is before there are wars.
- Proposal: famine, plague and succession crises act only in yearly ticks (active phases and flare-ups); quiet steps write growth, foundings and the fading of ruins only, which is the design's peace. Colonists and the survivors of an abandoned settlement move; migrations of whole peoples (refugees) come with conflict (P3-06) or P5.
- Interim choice: as proposed (`docs/specs/p3-05-peoples.md` 10.5, questions 4 and 6).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### History: wars are limited, fought for a claimed region, and end with the active phase

- Date: 2026-11-19
- Raised by: spec-writer (P3-06)
- Design doc section: 5 (tick loop "declare war, sue for peace", "battles, sieges, sackings"; flare-ups "two expanding borders meet"; quiet intervals)
- Problem: the design lists wars, sieges and sackings but does not say what a war is fought for, how it ends, or what happens to a war when an active phase gives way to a quiet interval, in which nothing is fought.
- Proposal: neighbours build strain from their creators' camps, old grudges, land hunger and fear of a giant; strain becomes a claim on one border region, the claim is the casus belli of a war, and the war is fought for that region: it ends when the attacker has it, when a side is exhausted, after 40 years at most, or at the first quiet step after its active phase, by battles won and settlements taken. Wars are declared only in yearly ticks; in quiet intervals strain keeps building and the highest strain is the tension that starts a flare-up, whose war follows without a draw. Relation kinds `enmity` (good against evil, from the younger people's founding), `war` (attacker first) and `peace`; alliances and vassalage wait for figures and factions in P5.
- Interim choice: as proposed (`docs/specs/p3-06-expansion-conflict.md` 4, 5, 7, questions 1, 2, 5).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### History: no race is wiped out; newly awakened peoples are sheltered

- Date: 2026-11-19
- Raised by: spec-writer (P3-06)
- Design doc section: 5 (Peoples table: every race has a role in play), 13 (P5 exit: every race takes part)
- Problem: with conquest, the late and small peoples (orcs, faeries, humans) were conquered to extinction in most prototype worlds; the design gives every race a role in play but does not say whether a race may vanish from history.
- Proposal: the last settlement of a race's last civilization never falls to a siege, and a civilization is not attacked in its first 150 years (it may attack). Civilizations still end by conquest; races do not.
- Interim choice: as proposed (`docs/specs/p3-06-expansion-conflict.md` 7.2, 7.3, question 4).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### History: a fighting strength per race; goblins less aggressive than orcs

- Date: 2026-11-19
- Raised by: spec-writer (P3-06)
- Design doc section: 5 (races: elves "few in number", goblins "numerous", orcs "strong, warlike"; elves' civilizations "the oldest in the present day")
- Problem: the race data has readiness for war (`aggression`) but nothing for how well a people fights; without it the few elves fall to the numerous goblins, and with the shipped aggression the goblins, numerous and split into several hordes, start four wars in five while the orcs, the design's warlike race, start one in seven.
- Proposal: a new race field `prowess_permille` (elves 1600, dwarves 1400, orcs 1300, faeries 1200, humans 1000, goblins 800) scales armies and garrisons; goblin `aggression` 700 → 600; aggression enters the strain rate squared. A data change, not a schema change.
- Interim choice: as proposed (`docs/specs/p3-06-expansion-conflict.md` 5.2, 6.1, 12.2, questions 3 and 6).
- Status: accepted by Paul, 2026-11-19 (interim choice stands); design doc to be updated. Merged into design.md, 2026-11-21.

### Paul's decisions of 2026-11-19 on the peoples questions: density stays a field; faeries live in forest, wet or not

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (races; Peoples table)
- Problem: `docs/specs/p3-05-peoples.md` section 19 put eight questions to Paul. He answered questions 1 and 7; the other six stand open with their interim choices.
- Decision:
  1. Question 1 (population density per race): the interim choice stands, a race field `density_permille`. Paul likes the idea of deriving density from a race's age but expects it to be hard to tune.
  2. Question 7 (faeries): faeries definitely live in forested land, and the forest does not have to be wet. The shipped weights at 0.15.0 favour wet land (`fen` 800, `wet_woodland` 800, `marsh` 600, `temperate_forest` 100), so this is a data change: forest biomes become the faeries' first preference whether wet or dry. It changes where faeries awaken and settle, so it changes world bytes and comes with a generator version bump.
- Interim choice: the 0.15.0 weights ship as validated; the faerie weights are re-tuned as a separate data change (spec amendment to P3-05 12.2 with a measured sweep) after P3-06 is integrated, before Paul's review of P3.
- Status: question 1 accepted; question 7 decided, data change pending. Paul confirmed the timing on 2026-11-19: the faerie change ships after P3-06, as its own data change. 2026-11-20: specified to ship with the P3-08 follow-up change (`docs/specs/p3-08-followups.md` item 4, P3-05 r6 12.3, generator 0.17.0). Merged into design.md, 2026-11-21.

### Races: sub-peoples with their own lands (dark elves underground, hill dwarves above ground)

- Date: 2026-11-19
- Raised by: Paul (recorded by the lead)
- Design doc section: 5 (races and cultures), 4 (geography: nothing underground yet)
- Problem: each race has one culture and one set of land preferences. Paul suggests that some elves could be dark elves living underground, and some dwarves hill dwarves living above ground in hillier country. The design doc has no notion of a branch of a race with different lands.
- Proposal: allow a race several cultures, each with its own biome and site preferences, settlement kinds and name syllables; a civilization takes one culture at its founding (a second civilization of a race, or one born by secession, may take another). Hill dwarves fit the present geography (upland and hill regions above ground). Dark elves need somewhere underground: geography has no caves or underground layer, so either a first approximation (mountain and pass regions, settlements flagged as underground) or a later geography addition. Both touch the data kinds `race` and `culture` (schema of the data files, and table `culture`), so they need a spec.
- Interim choice: none taken; P3 continues with one culture per race. Suggested home: P5 History depth, or an earlier small stage if Paul wants hill dwarves sooner.
- Status: decided for P5 by Paul on 2026-11-22 (no sub-peoples inside P5's stages); the later options stay an open question in design.md section 12 (2026-11-23)

### Paul's decision of 2026-11-19: the remaining peoples questions go with their recommendations

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (Peoples; tick loop; quiet intervals)
- Problem: after questions 1 and 7, six questions of `docs/specs/p3-05-peoples.md` section 19 were still open.
- Decision: Paul's words: "The rest in peoples.md can go with their recommended resolution." So:
  2. Reach from the capital: a people expands only a few hops from its seat and spreads farther by splitting. Accepted.
  3. `--civs-per-race` 1 to 4 is a request; a second civilization needs free land three hops from the first. Accepted.
  4. No famine, plague or crisis in quiet steps; they write growth, foundings and fading. Accepted.
  5. Secession as the outcome of some crises. Accepted.
  6. Migration of whole peoples deferred; refugee migration with conflict or P5. Accepted.
  8. A plague that empties a settlement does not spread to its neighbours. Accepted.
- Interim choice: none needed; the spec as implemented at 0.15.0 stands. Only question 7 (faeries in forest) leads to a change.
- Status: accepted; design doc sections 5 and 6 to be updated. Merged into design.md, 2026-11-21.

### History: magical artifacts are made in response to conflicts

- Date: 2026-11-19
- Raised by: Paul (recorded by the lead); Paul is not sure whether it is for now or later
- Design doc section: 5 (history: figures, casters, wars), 6 (derivation: sites and quest hooks)
- Problem: the design has no account of where magical artifacts come from. Paul wants them made in response to conflicts, so that each has a history within those conflicts and with the people who made it.
- Proposal: an artifact is an entity of history with its own table (maker civilization and settlement, the event that occasioned it, kind, name, and a chain of holders and places). It is created by an event whose cause is a conflict event (a war declared, a siege endured, a capital sacked, a long enmity), and it then moves through later events: carried to battle, captured in a sack, lost when a settlement is ruined, hidden, recovered. Where it lies at the present is a site and a quest hook for derivation. The conflict events it needs exist from P3-06 (wars, battles, sieges, sackings, conquests); makers want the figures and casters of P5.
- Interim choice: not in P3. Suggested home: P5 History depth, with figures and casters, built on P3-06's event log; a schema change (new tables and event kinds) with its own spec. If Paul wants a first version sooner, a small stage after P3-07 could make artifacts from wars alone, with civilizations as makers.
- Status: open for the design conversation; timing decided by Paul on 2026-11-19: artifacts wait for P5. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-19: region names get identity; no numbered names

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 4 (regions)
- Problem: regions are named by a sector word and a noun, with a Roman numeral when the base name repeats (spec P1-06 RG11). Paul: "East Wood" is fine but "West Wood III" is pretty boring; the names should come from a large set chosen at random so that regions have more identity, and should not rely on numbering.
- Decision: replace the numeral with names drawn from a large hand-written set held in data (TOML). A spec amendment to P1-06 RG11 defines the scheme and the word lists; it changes the `name` column of table `region`, so it changes world bytes and comes with a generator version bump. No schema change.
- Interim choice: the amendment is written now; it is implemented after P3-06 is integrated (together with the faerie data change or just before it), before Paul's review of P3.
- Status: decided; spec amendment written (P1-06 r3, branch `p1/06-region-names`); its questions answered below. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-19: the chronology questions go with their recommendations

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (races, ages, creator gods)
- Problem: `docs/specs/p3-03-chronology.md` section 16 put six questions to Paul.
- Decision: Paul's words: "In the chronology.md file I accept all the recommendations." So:
  1. With a subset of races that leaves out the elves, the first present race awakens at year 0 and each later race keeps its own share of the span.
  2. Every race keeps its creator god in table `god`, with the same name and id whichever races are chosen; a god whose race is absent created nothing in that world.
  3. Data errors across kinds are input errors (exit 3, before generating), not stage failures.
  4. Test-pattern worlds record the history settings they were given.
  5. The world-hash cases `hist-span-2000-512` and `hist-races-elf-orc-1024` came with chronology, `hist-dense-1024` with the engine.
  6. The world report gained `[chronology]` without a format bump (report v2).
- Interim choice: none needed; all six are as implemented at generator 0.13.0.
- Status: accepted; design doc section 5 to be updated for points 1 and 2. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-19: the simulation engine questions go with their recommendations

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (active phases, quiet intervals, flare-ups, the event log)
- Problem: `docs/specs/p3-04-simulation-engine.md` section 19 put six questions to Paul.
- Decision: Paul's words: "all the p3-04-simulation-engine.md recommendations are accepted." So:
  1. Phase lengths scale with the history span; the detail level fixes the share of simulated years (sparse about 12%, normal 19 to 20%, dense 27 to 29%).
  2. The last age is mostly active: the orcs' opening phase usually runs into the final phase, the design's "most recent age of conflict".
  3. The simulated share has a floor of 10% and a cap of 45%, as tuning, guaranteed by the scheduler.
  4. The event catalogue is code; templates and salience are data.
  5. Resume is a library seam, not a `generate --resume` option, until P5's history mode needs a command.
  6. A `flare_up` event marks each flare-up.
- Interim choice: none needed; all six are as implemented at generator 0.14.0.
- Status: accepted; design doc section 5 to be updated for points 1 to 3 and 6. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-19: the expansion and conflict questions go with their recommendations

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (wars, flare-ups, quiet intervals, race characters), 13 (P5 exit: every race takes part)
- Problem: `docs/specs/p3-06-expansion-conflict.md` section 19 put ten questions to Paul.
- Decision: Paul's words: "also accept all the ones in p3-06-expansion-conflict.md." So:
  1. Wars are limited: fought for one claimed region, ended when the attacker has it, when a side is exhausted, after 40 years at most, or at the first quiet step after their active phase.
  2. Wars happen only in yearly ticks; strain builds in quiet steps; a flare-up always brings its war.
  3. A fighting strength per race, `prowess_permille` (elves 1600, dwarves 1400, orcs 1300, faeries 1200, humans 1000, goblins 800), and goblin `aggression` 700 to 600.
  4. No race is wiped out: the last settlement of a race's last civilization never falls, and a civilization is not attacked in its first 150 years.
  5. Coalition by fear in place of alliances; no vassals in P3; alliances and vassalage come with figures and factions in P5.
  6. Aggression enters strain squared.
  7. Armies march across two borders.
  8. The event-count expectation of P3-00 6.1 is corrected to about 400 to 1,500 events at default settings and up to about 4,000 with the heavier settings.
  9. Humans on land left open or ruined is weak in P3 and accepted; refugee migration in P5 is the stronger reading.
  10. "A world already at war when the dwarves arrive" holds in about 30 of 50 worlds and is accepted; no rule is added to force it.
- Interim choice: none needed; all ten are as specified and implemented for generator 0.16.0 (in integration).
- Status: accepted; design doc sections 5 and 13 to be updated. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-19: the history report questions go with their recommendations

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 13 (P3: a text history report)
- Problem: `docs/specs/p3-07-history-report.md` section 19 put six questions to Paul.
- Decision: Paul's words, after accepting the conflict questions: "And on the history-report.md also." So:
  1. The summary budget (250 events), the minimum salience (20) and the milestone count (6) are constants of the report format, not tuning; what matters is steered by the per-kind base salience, which is data stored in every world.
  2. The summary level has at most 250 event lines, none below salience 20, the threshold rising with the size of the log.
  3. No filters in report format v1.
  4. A world without history is refused (exit 3), not given a partial report.
  5. The report uses the islet threshold 1172 as a constant; if that tuning value ever changes, an islet flag is stored in the world with that change.
  6. The report goes to standard output by default.
- Interim choice: none needed; all six are as specified; P3-07 is not yet implemented.
- Status: accepted. Merged into design.md, 2026-11-21.

### Paul's decisions of 2026-11-19 on the region name questions

- Date: 2026-11-19
- Raised by: lead, recording Paul's decision
- Design doc section: 4 (regions), 5 (how history sentences read)
- Problem: the region names amendment (`docs/specs/p1-06-regions.md` r3, section 14) put five questions to Paul.
- Decision:
  1. The largest region of each base name keeps the plain name ("East Wood"); the others draw a name.
  2. A leading "The" of a name is lower-cased in the middle of a sentence ("awakened the Elves in the Scarred Downs"); names are stored capitalised. This applies to any entity name a sentence renders, civilizations included, and not at the start of a sentence.
  3. Only famous real places and well-known fiction and game names are excluded; incidental coincidences with obscure real places are not a concern.
  4. The word lists are data Paul may edit (`game/data/placenames/`); no decision needed.
  5. Trait steering stays as shipped.
- Interim choice: none needed. Point 2 is a change to the sentence renderer (spec P3-04 8.4), specified and implemented together with the region names.
- Status: accepted; implementation scheduled after P3-06; 2026-11-20: specified for the P3-08 follow-up change (`docs/specs/p3-08-followups.md` items 1 and 2: P1-06 r4, P3-04 r10 8.5, P3-07 r7). Merged into design.md, 2026-11-21.

### Region names: who keeps the plain name, and "The" inside history sentences

- Date: 2026-11-19
- Raised by: spec-writer (P1-06 r3)
- Design doc section: 4 (regions: placeholder names), 5 and 14 (history text)
- Problem: with names drawn from hand-written lists (Paul's decision above), two choices are left. (1) Which regions keep the plain sector-and-noun name ("East Wood"): one per base name, or none. (2) Many drawn names begin with "The" ("The Scarred Downs"), stored capitalised as civilization names already are ("The Warrens of Bonk-Gitch"), so sentences read "Fielie awakened the Elves in The Scarred Downs."
- Proposal: (1) the largest region of each base name keeps it, every other region draws a name (45% plain at 1024, 16% at 2048). (2) Names are stored with the capital; the sentence renderer of the history report lower-cases a leading "The " of any entity name inside a sentence, for regions and civilizations alike.
- Interim choice: (1) as proposed (`docs/specs/p1-06-regions.md` r3, RG11 4); (2) stored names as proposed, sentences unchanged until the report spec takes the rule up (P1-06 r3 14.5 question 2).
- Status: accepted by Paul 2026-11-19 (both points as proposed): see "Paul's decisions of 2026-11-19 on the region name questions"; point 2 is specified in `docs/specs/p1-06-regions.md` r3 14.6. Merged into design.md, 2026-11-21.

### Names: generated names are filtered; gods have their own style; every realm name has a realm form

- Date: 2026-11-20
- Raised by: spec writer, after the world critic's review of P3-05 (`docs/reviews/p3-05-peoples-world-critic.md` F5)
- Design doc section: 5 (the seed varies the gods' names; civilizations and settlements are named), 14 (records a model can narrate)
- Problem: names are built from per-culture syllables with no check on what the result spells. In eight reviewed worlds the generator made a goblin settlement whose first syllables form a racial slur (and two near misses), human towns starting with a crude word for a body part, and gods with ordinary English names ("Bald", "Buzz", "Gord"). Gods use the same short shapes as villages ("Krok", "Sten"), and 7 of 14 elven realms had bare one-word names, so a realm reads like a town ("Finen founded Voeledell").
- Proposal: three rules, specified in `docs/specs/p3-02-names.md` r5 section 11. (1) **Names are filtered**: a drawn name is redrawn when the word that holds its root contains a listed fragment (anywhere, or at a word start), or is exactly a listed word; the lists are shared data for every culture (`game/data/name_filters/`: slurs, crude words, ordinary English words the syllables can produce, famous real and fictional names). (2) **Gods have their own style**: each culture names its gods from its own list of root shapes, shipped as the culture's shapes of two or more syllables, so no god is a one-syllable word. (3) **Every realm name has a realm form**: no culture names a civilization with a bare root (a loader check); the elven bare form becomes "The House of {root}".
- Interim choice: as proposed; ships in the follow-up change after P3-06 together with the region names and the faerie weights, with that change's generator version bump. No schema change. The region namer keeps its own word checks (P1-06 V4, V5), since the history lists' fragments reject ordinary English words such as "night" and "tithe".
- Status: open; spec amendment written (P3-02 r5, branch `p3/02-names-filter`), questions in P3-02 11.10; 2026-11-20: ships with the P3-08 follow-up change (P3-02 r6: every word of the rendered name covered, the redraw stated; generator 0.17.0); the questions stay open. Merged into design.md, 2026-11-21.

### History: dwarves settle high ground; abandonment names where the survivors went; one quiet era per quiet stretch

- Date: 2026-11-20
- Raised by: spec writer (P3-08), after the world critics' reviews of P3-05 and P3-06 (`docs/reviews/p3-05-peoples-world-critic.md` F1–F4, `docs/reviews/p3-06-conflict-world-critic.md` F8, section 5)
- Design doc section: 5 (dwarves "in the uplands", faeries "hidden communities in wild places", quiet intervals "four centuries of peace under the same dynasty", abandonment and ruins), 6 (text rendered from records and templates), 14 (records a model can narrate)
- Problem: (1) every race settles the lowest farmland of its region, so dwarves build lowland forest cities; (2) an abandoned settlement's survivors and the blow that began its decline are not recorded, so the log reads as a people walking away after a small blow; (3) a quiet era closes at every event of its civilization, so the log fills with 25-year eras and "(0 generations)"; (4) victors of a lopsided battle lose more than the defeated; (5) a capture sentence ends "and 0 fled"; (6) small plagues and crises without outcome crowd the summary; (7) a people's last village can be abandoned by a coin toss.
- Proposal: specified in `docs/specs/p3-08-followups.md` (generator 0.17.0, no schema change): a per-race cell term in the site choice (dwarves: ore and height) and dwarven holds off the walkable ground are fortresses (P3-05 r6 6.2, 8.4); a new event kind `settlement_abandoned_to` naming the destination, and the decline's first blow as a second cause (P3-05 r6 8.5); one quiet era per civilization and quiet stretch (P3-04 r10 6.6); victors' losses from the smaller force (P3-06 r7 7.3); a three-word template form that drops a clause whose number is 0 (P3-04 r10 8.4); saliences by toll and outcome (P3-05 r6 10.2, 10.3); no chance abandonment of a last settlement (P3-05 r6 8.5). Plus the volume change of P3-08 6.4.
- Interim choice: as proposed, for the P3-08 implementation; the questions to Paul are in `docs/specs/p3-08-followups.md` 10.
- Status: open. Merged into design.md, 2026-11-21.

### History: four rule changes proposed by the world critic's review of conflict

- Date: 2026-11-20
- Raised by: lead, from the world critic's review of P3-06 (`docs/reviews/p3-06-conflict-world-critic.md`)
- Design doc section: 5 (history: wars, ruin, the elder peoples), 13 (P3)
- Problem: conflict (generator 0.16.0) gives the history causes, endings and ruins, and the review found nothing that blocks its merge. It found four things the design does not settle:
  1. **The last refuge cannot fall.** A people's last settlement is protected so that no race goes extinct. The guard is in use in 92 of 100 default worlds; one village holds 32 sieges in 352 years. It reads as absurd.
  2. **Only goblins act.** Goblins declare 81% of wars at defaults; elves and faeries declare none, however much they have lost, and orcs lose three times as often as they win.
  3. **Many wars change nothing.** 42% of default wars end with no sack, capture, cession or conquest, and the same pair fights over the same region up to 17 times.
  4. **A race can win though no civilization does.** The runaway guard measures land share per civilization only; in 38 of 100 default worlds one race has at least 60% of all people.
- Proposal:
  1. A last refuge falls: its survivors flee and found a hidden hamlet elsewhere. The guard stays only when there is nowhere to flee.
  2. Land lost by capture, sack or cession leaves a revenge claim that acts whatever the race's aggression, so elves retake ruins and dwarves avenge their holds. Orcs are made able to win their age (a larger levy, or a limit on declaring against much stronger foes).
  3. A won war always costs the loser: land, tribute, or a longer truce for a pair that keeps fighting over the same goal.
  4. Runaway is also measured per race, in the spec's sweep statistics and the validation sweep.
- Interim choice: P3-06 merges as specified. Points 1 to 4 are being specified as their own change, P3-09 "conflict balance" (generator 0.18.0, branch `p3/09-spec`), at the spec writer's most reasonable reading, after the already decided names and peoples follow-ups (P3-08, generator 0.17.0). The P3-09 spec will list the decisions for Paul to confirm before it is implemented.
- Status: accepted by Paul on 2026-11-20 (see "Paul's decision of 2026-11-20: the P3-09 conflict balance questions"). Merged into design.md, 2026-11-21.

### Paul's decisions of 2026-11-20 on the name filter questions

- Date: 2026-11-20
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (names of gods, peoples and places)
- Problem: the names filter amendment (`docs/specs/p3-02-names.md` section 11.10) put seven questions to Paul.
- Decision: Paul's words: "on 1, the short reject list is correct, the happy accidents should be preserved. I accept the rest of your recommendations on the names." So:
  1. The English-word list is the short one: only words that are crude, comic or modern-sounding are rejected (about 150). Ordinary English words that fit the setting stay as name roots ("The Kingdom of Gold", "Thorn Deep", "Moss Hollow"). The slur and crude-fragment lists are separate and unchanged.
  2. Region names do not share the filter; they keep their own exclusion list.
  3. No edits to the syllable lists; the filter does the work.
  4. Gods use each culture's `god_patterns` (its multi-syllable shapes). Epithets wait for the pantheon in P5.
  5. The elven bare realm form is "The House of {root}".
  6. Orcish two-letter apostrophe parts ("Am'gash") stay.
  7. The filter lists are plain text in the repository.
- Interim choice: points 2 to 7 are as shipped with P3-08 (generator 0.17.0). Point 1 differs from what P3-08 ships (the full list of 647 words): the short list is a data change to `game/data/name_filters/words.toml` that changes worlds, and ships with the next change after P3-08.
- Status: accepted; point 1 scheduled after P3-08; 2026-11-20: point 1 specified (`docs/specs/p3-02-names.md` r8, section 11.11, branch `p3/10-word-list`): `words.toml` holds 393 of the 647 words (with `mold` restored by the lead's interim choice) (crude, comic or modern-sounding words, and function words, inflected forms and plain slips), 254 are released; a data change only (no code, no schema change), shipping with P3-09 (0.18.0) or alone as 0.17.1. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-20: the P3-08 tuning questions go with their recommendations

- Date: 2026-11-20
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (history: settlements, famine and plague, war), 13 (P3)
- Problem: the P3-08 change spec (`docs/specs/p3-08-followups.md` section 10, branch `p3/08-spec`) put five tuning questions to Paul.
- Decision: Paul's words: "I accept all your recommendations in P3-08 tuning." So:
  1. Dwarven sites: dwarves take the high, ore-rich part of their regions (cell weights ore 400, height 600); most dwarven foundings are fortresses.
  2. Battle losses are computed from the smaller force, so a victor never loses more than the defeated, accepting that more sieges succeed.
  3. One quiet era per civilization per quiet stretch.
  4. Famine and plague-spread rates are halved.
  5. The sentence templates gain the three-word form (a wording chosen by a value).
- Interim choice: none needed; all five are as implemented in P3-08 (generator 0.17.0), which is in validation. The validation sweep and the world critic's review check whether the darker battles or the dwarven fortresses overshoot.
- Status: accepted. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-20: the P3-09 conflict balance questions go with the lead's recommendations

- Date: 2026-11-20
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (history: wars, ruin, the elder peoples), 13 (P3)
- Problem: the P3-09 change spec (`docs/specs/p3-09-conflict-balance.md` section 8, branch `p3/09-spec`) put eleven questions to Paul, four of them design-level (the entry "four rule changes proposed by the world critic's review of conflict").
- Decision: Paul's words: "I accept all your recommendations on P3-09 conflict balance." The lead's recommendations were the spec's, so:
  1. A race's last refuge falls into flight: it is sacked and its survivors found a settlement in hiding up to three borders away, out of every army's sight for 300 years, found again without an event. The old guard holds only when no free land is in reach.
  2. A lost war always costs the loser, also when the defender wins: the goal, else the loser's best non-capital region in the winner's reach, else a tribute of 100 permille of its people, carried off. Tribute as people is taken now and does not wait for wealth in P5.
  3. Revenge claims: a people that lost a settlement or region fights the taker at aggression at least 400 while the grudge lasts.
  4. Runaway is also measured per race, as statistics with typical ranges, not a hard bound; the share is watched in the validation sweep.
  5. Orcs starting about 25% of the wars of their own age is accepted, since they now win more than they lose.
  6. Faeries never strike back.
  7. The race fields `muster_permille`, `conceal_min` and `home_defense_permille`, with the shipped values.
  8. Local levies, odds weighed by terrain, an odds minimum that also stops flare-ups, and a shorter truce for the most warlike.
  9. Armies cross three borders against an enemy of the other camp.
  10. No conflict rule for map size; the automatic setting founds more civilizations per race on a larger map.
  11. The history report's summary: a per-age floor of 20, a shown declaration always with its ending, claims at salience 35, the notes; within the 250-line budget and minimum salience 20. The fill step is added only if the P3-07 implementer's measurements confirm it.
- Interim choice: none needed. The spec's figures were measured on a prototype at 0.16.0 and are re-measured after implementation on top of P3-08.
- Status: accepted; implementation follows P3-08. Merged into design.md, 2026-11-21.

### History: conflict balance beyond the four rule changes (P3-09)

- Date: 2026-11-20
- Raised by: spec writer (P3-09), after the world critic's review of P3-06 (`docs/reviews/p3-06-conflict-world-critic.md` F1–F7, F9)
- Design doc section: 5 (faeries "hidden communities in wild places"; orcs "strong, warlike", "their coming opens the most recent age of conflict"; goblins "hostile to elves from the first year"; "old wars leave grudges"), 2 (map size means more land), 13 (P3 exit: the history reads as coherent history)
- Problem: besides the four design-level changes of the lead's entry (flight of the last refuge, revenge, a cost for every lost war, runaway measured per race), the review's findings need rules the design does not state: faeries are besieged dozens of times in open view; orcs, the most warlike people, lose three wars in four in their own age; the same defender is attacked over the same wood up to 17 times; the goblin–elf feud is missing in a fifth of worlds; a 2048 world is nearly at peace; the summary drops whole ages and war endings.
- Proposal: specified in `docs/specs/p3-09-conflict-balance.md` (generator 0.18.0, no schema change; normative text in P3-06 20, P3-05 21, P3-01 3.2, P3-07 21): faerie settlements in their forest are concealed from armies, elves and faeries defend their own land more strongly (race fields `conceal_min`, `home_defense_permille`); orcs muster four times the standard levy (race field `muster_permille`), battles are fought with the levies near the battlefield, a people declares only wars whose odds, weighed by the terrain, reach a minimum, and peoples more warlike than goblins keep shorter truces; a defender that has withstood three wars over one region is not attacked over it again until it changes hands; good and evil armies cross three borders to reach each other; a larger map founds more realms per race; the history report's summary shows at least 20 events per age and every shown war with its ending.
- Interim choice: as proposed, for the P3-09 implementation; the questions to Paul were `docs/specs/p3-09-conflict-balance.md` 8 (items 5–11).
- Status: accepted by Paul on 2026-11-20 (see "Paul's decision of 2026-11-20: the P3-09 conflict balance questions go with the lead's recommendations"). Merged into design.md, 2026-11-21.

### Paul's notes of 2026-11-20 from reading a generated history (seed 42, generator 0.17.0)

- Date: 2026-11-20
- Raised by: Paul, recorded by the lead
- Design doc section: 5 (history: wars, the peoples, relations between civilizations), 13 (P3, P5)
- Problem: Paul read the summary history of seed 42 at map size 1024 and noted three things.
  1. **A defender sues for peace right after winning the last battle** (the dwarves in 3826, the elves in 4799 and 5625). Paul: "that maybe doesn't make sense?" The cause: a war ends when a side's dead pass a share of its people (exhaustion), the loser is decided by the count of battles won, and neither looks at who just won or by how much. In 3826 the Hold of Dulimin killed 991 goblins for 44 of its own, and those 44 took it over the threshold, so it "sued for peace".
  2. **Faeries are far too strong in battle**: they lose a handful where goblins lose thousands (4424: 881 goblins and 4 faeries fell). Paul: "maybe instead of getting involved in lots of battles the Faeries could be so hard to find that they often can't be conquered?" The cause: the defeated lose a share of their own force whatever the size of the victor's, so forty faeries can kill nine hundred.
  3. **Alliances and trade.** Paul: "we should probably add some kind of alliance and trade systems. I could imagine different races that are closely aligned forming trading partnerships that could enrich and strengthen both. Also during battles, one could imagine a close partner might come to the aid of an ally."
- Proposal:
  1. A side that has just won a battle does not sue for peace in that step, and the scale of battles counts in deciding who won a war, not only their number. Wording: "sued for peace" is used only where the loser yields.
  2. The dead of the defeated are bounded by what the victors' force can kill. Faeries avoid battle: an army entering their forest often finds no one (no battle, no siege), instead of being beaten by a stronger defence.
  3. Alliances and trade as a relation between civilizations: aligned peoples in contact form partnerships that add to both sides' growth and strength, and an ally may join a partner's war or battle.
- Interim choice: points 1 and 2 are added to the P3-09 "conflict balance" change (generator 0.18.0), which is being implemented, as an amendment to its spec; with P3-09's rule that a lost war always costs the loser, point 1 would otherwise make a victorious defender cede land. Point 3 is a new system (new relation kinds, a notion of wealth, allied armies) and is proposed for P5 History depth, with the artifacts made in response to conflicts; it is not specified in P3 unless Paul wants it earlier.
- Status: 1 and 2 accepted for P3-09 (Paul's notes are the decision; the rule details are the spec writer's and are measured); 3 decided by Paul on 2026-11-20: "P5 is where the alliances and trade and wealth should go." It joins "race relations and mixed settlements" in P5 History depth, with the artifacts made in response to conflicts. Merged into design.md, 2026-11-21.

### History: two ideas from the world critic's review of P3-08

- Date: 2026-11-20
- Raised by: lead, from the world critic's review of P3-08 (`docs/reviews/p3-08-followups-world-critic.md`)
- Design doc section: 4 (regions), 5 (history: the peoples)
- Problem: the review found P3-08 acceptable with follow-ups, nothing blocking. Most follow-ups are wording and data and are scheduled as a change after P3-09. Two are design-level:
  1. **Region names are drawn before history and never change.** Grim names are dense (15 of 29 drawn names in one world), so the elves' untroubled homeland of 6,000 years can be "Dreadlaw Hurst", while the largest and most fought-over regions keep plain compass names ("North Downs").
  2. **Upland dwarves have fallen silent.** On high, ore-rich ground they are out of everyone's reach: one dwarven realm has 17 events in 2,700 years, no wars and two lines in the summary. History only happens to mountain peoples when someone brings a war to them.
- Proposal:
  1. History renames regions: a region's defining event (a great sack, a long war, a founding, a plague) can give it its present-day name, with the old name kept in the record.
  2. Mountain peoples get history of their own: delvings, lost holds and mines as events, not only wars.
- Interim choice: neither is specified. Both suit P5 History depth (the first also needs the record of renamed places that sites and quests in P6 would use). The grim share of drawn region names can be lowered in data before then.
- Status: accepted by Paul on 2026-11-22 for P5 History depth (see "Paul's decision of 2026-11-22: regions renamed by history, and a history for the mountain peoples"); both listed as open questions in design.md section 12 (2026-11-21). Merged into design.md, 2026-11-23.

### Region names: the plain compass name, a second look

- Date: 2026-11-20
- Raised by: spec writer (P3-10), from the world critic's review of P3-08 (`docs/reviews/p3-08-followups-world-critic.md` F7)
- Design doc section: 4 (regions: placeholder names until history gives cultural names)
- Problem: Paul decided on 2026-11-19 that the largest region of each base name keeps the plain sector-and-noun name ("East Wood"). The largest region is often the most fought over, so the busiest regions carry the plainest names (seed 42 at 1024 keeps seven compass Woods, three of them side by side where the main feud is fought), and small maps stay mostly plain: 83% of regions at 512, 42% at 1024, 15% at 2048 (the P3-08 validation sweep's region rows).
- Proposal: keep one plain name per kind of land: the largest region of each land noun keeps its compass name (one "… Wood", one "… Downs" per world), every other region draws a name. Measured on the same rows: 33% plain at 512, 12% at 1024, 4% at 2048. Alternatives measured: plain names only for a base name that occurs once (68%, 18%, 4%); the middle-sized region of each base name keeps it instead of the largest (shares unchanged).
- Interim choice: unchanged until Paul answered; `docs/specs/p1-06-regions.md` r6 15.5 had the measurements.
- Status: accepted by Paul 2026-11-20 (see "Paul's decision of 2026-11-20: the P3-10 questions go with their recommendations"); normative in `docs/specs/p1-06-regions.md` r7 15.5. Merged into design.md, 2026-11-21.

### History: one quiet line for the world

- Date: 2026-11-20
- Raised by: lead and spec writer (P3-10), from the world critic's review of P3-08 (F3)
- Design doc section: 5 (quiet intervals: "four centuries of peace under the same dynasty"), 6 (text rendered from records)
- Problem: since P3-08 each civilization writes one `quiet_era` per quiet stretch, but every civilization writes its own line for the same stretch with the same years. In 40 default worlds at generator 0.18.0 every quiet row's eras share their years: 1,640 lines in 325 rows; with four civilizations per race a row holds up to 12 identical lines (0.17.0).
- Proposal: one world-level event per quiet stretch (`quiet_stretch`, P3-04 r12 20.1), with every living realm as a participant and their number as a value ("For 425 years, from 3392 to 3816, the land was quiet, and 5 realms kept the peace."). The per-realm count of ruling generations is derivable from the stored rows and is printed by the history report in each realm's milestones. Alternative: keep per-realm eras and hide those shorter than about 100 years in the report (25% of the lines at 0.18.0).
- Interim choice: the world-level line, in the P3-10 change (generator 0.19.0; `docs/specs/p3-10-followups.md` question 2).
- Status: accepted by Paul 2026-11-20 (see "Paul's decision of 2026-11-20: the P3-10 questions go with their recommendations"). Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-20: the P3-10 questions go with their recommendations

- Date: 2026-11-20
- Raised by: lead, recording Paul's decision
- Design doc section: 4 (regions), 5 (history: how it reads, where peoples settle)
- Problem: the P3-10 change spec (`docs/specs/p3-10-followups.md`, branch `p3/10-spec`: the follow-ups of the world critic's review of P3-08) put questions to Paul; the lead presented five with recommendations.
- Decision: Paul's words: "Yes I agree with the recommendations on all five." So:
  1. **Plain compass names.** One plain name per land type per world, kept by that land type's largest region ("East Wood"); every other region draws a name. This replaces the earlier rule that the largest region of each base name keeps it (decision of 2026-11-19, region name question 1). Measured by the spec writer: plain names fall from 83% / 42% / 15% of regions at map sizes 512 / 1024 / 2048 to 33% / 12% / 4%.
  2. **Quiet eras.** One world-level line per quiet stretch, with the realms that passed it as participants, instead of a line per realm.
  3. **Thousands separators** in the numbers of rendered sentences from 1,000 on, not in years.
  4. **Faerie and dwarven sites** as specified: faeries drawn inland and away from the coast, dwarves without a harbour bonus and with habitability in the site value. The lead watches the measured side effect (humans lost 15% of standing settlements in 20 worlds) in validation.
  5. **Two comic names stay** unfiltered ("Mammga", "The Twiwhiwou Ring"): each comes from an ordinary syllable of its culture.
  The lead also accepts the spec's technical question (a template placeholder for the cause clause of abandonment and dwindling sentences).
- Interim choice: none needed. P3-10 (generator 0.19.0) is implemented after P3-09.
- Status: accepted. Merged into design.md, 2026-11-21.

### History: six questions from the world critic's review of P3-09 (conflict balance)

- Date: 2026-11-20
- Raised by: lead, from the world critic's review (`docs/reviews/p3-09-conflict-balance-world-critic.md`, added with the P3-09 merge)
- Design doc section: 5 (history: wars and how they end, the races' roles)
- Problem: the review passes P3-09 with notes; nothing blocks the merge. War endings now read right, flights read well and no race goes extinct. Six things remain, each a rule or tuning choice:
  1. **A war is "won" when a third party takes the goal.** The attacker is given the win, and a tribute or cession, even when it lost the fighting (42 such endings in 100 worlds; in 19 the attacker took nothing, in 7 it also lost more battles than it won).
  2. **Faerie searches repeat.** A failed search for the faeries is faerie-like once and an anticlimax by the fourth (median 4 per world, up to 11); every one is in the summary; in 67 of 437 the searcher had already fought in that wood and still "found no one".
  3. **One wood fought over eleven times.** A sack empties a region, its owner resettles it, and that counts as a change of owner, which resets war-weariness.
  4. **Orcs are a threat only in aggregate.** They win more than they lose overall, but declare no war in 24 of 100 worlds and win none in 44.
  5. **Goblins start most wars** (76% overall; at least 90% in 24 of 100 worlds), and one race holds 700‰ or more of the people in 27 of 100 worlds (goblins in 21).
  6. **A refuge that "fled into hiding" founds colonies and declares wars while hidden** (7 of 46 flights).
- Proposal (the lead's recommendations):
  1. The attacker wins by aim only if it holds the goal itself; otherwise the war is decided by score with the last-battle rule, falling back to a truce.
  2. One failed search makes that wood weary for every claimant for a time; salience of the search drops below the default summary threshold except for the first in a world; a second sentence for wars that had already fought there.
  3. Resettlement by the same owner does not reset weariness.
  4. Orcs declare at shorter odds than other races (a per-race `odds_min`).
  5. Take 1 to 4 first and measure again; if goblins still lead nine wars in ten in a quarter of worlds, raise human aggression.
  6. A hidden refuge lies low: no colonies and no declarations for its hidden years.
- Interim choice: P3-09 merges as validated. These six go into the next change after Paul's answer (with P3-10, generator 0.19.0, or a change of their own).
- Status: accepted for 1 to 4 and 6; 5 answered (no change). See the decision entry below. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-20 on the six questions from the P3-09 review

- Date: 2026-11-20
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (history: wars and how they end, the races' roles)
- Problem: the entry "History: six questions from the world critic's review of P3-09 (conflict balance)" above.
- Decision: Paul's words: "let's take your recommendation for 1-4 and 6. On 5 it's ok for goblins to start most wars, do not increase human aggression". So:
  1. An attacker wins by aim only if it holds the goal itself; otherwise the war is decided by score with the last-battle rule, falling back to a truce.
  2. One failed search makes that wood weary for every claimant for a time; only the first failed search in a world reaches the default summary; a second sentence for wars that had already fought there.
  3. Resettlement of a region by the same owner does not reset weariness.
  4. Orcs declare war at shorter odds than other races (a per-race `odds_min`).
  5. Goblins starting most wars is accepted. Human aggression is not raised.
  6. A hidden refuge lies low: no colonies and no declarations for its hidden years.
- Interim choice: none needed. The five rule changes are added to the P3-10 change (generator 0.19.0), which follows the P3-09 merge.
- Status: accepted. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-20: orcs awaken with a quarrel

- Date: 2026-11-20
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (history: the races' roles, the orc age)
- Problem: the per-race odds accepted for orcs (decision above, item 4) cannot reach worlds where orcs never raise a claim: in 5 of the 9 worlds (of 40) where orcs declare no war, they have no quarrel with anyone, so about 80% of worlds would have an orc war against a target of 90%.
- Decision: Paul's words: "having the orcs start with a quarrel with a neighbor is reasonable". Orcs begin their history with a quarrel with a neighbour, in addition to the shorter odds. The rule is specified in the P3-10 change (generator 0.19.0), not held back until the target is measured.
- Interim choice: none needed.
- Status: accepted. Merged into design.md, 2026-11-21.

### Viewer: a history movie on the 2D map

- Date: 2026-11-21
- Raised by: lead, recording Paul's request
- Design doc section: 8 (viewer), 13 (phase P4 Viewer v1)
- Problem: Paul's words: "it would be nice to be able to visualize the rise and falls of civilizations using the godot 2d map, as a movie. Doesn't have to be soon, but something to put on the list". The viewer shows geography only; nothing shows how the realms grow, fight and fall over the years.
- Proposal: a time control on the 2D map of the viewer: a year slider with play, pause and speed, which colours each region by the civilization that holds it in that year and marks the standing settlements, with battles, sackings and falls shown as they happen and the year's sentences beside the map. The data is already in the world file: `region_control` stores ownership intervals and `settlement_census` the settlement states by year, so any year is answered without replaying the log. Saving the playback as a video file is a second step, after the playback works on screen. Candidate for P4 Viewer v1.
- Interim choice: none needed; not scheduled. To be placed when P4 is planned, after Paul's review of P3.
- Status: open; listed in design.md as a candidate for phase P4 and as an open question in section 12 (2026-11-21). Merged into design.md, 2026-11-23.

### Paul's decision of 2026-11-21: orcs at peace among goblins is accepted

- Date: 2026-11-21
- Raised by: lead, recording Paul's decision
- Design doc section: 5 (history: the races' roles, the orc age)
- Problem: with the awakening quarrel and the shorter odds, about 80% of default worlds have an orc war, against the 90% first aimed at. The rest are mostly worlds where only goblins, the orcs' own camp, are within reach.
- Decision: Paul's words: "Orcs surrounded by goblins and not fighting is fine on 20%of worlds, better than reopening and lots of changes". The share of worlds with an orc declaration is a reported statistic, not a merge condition. Orcs do not fight their own camp and do not seek distant enemies. Asked whether a longer orc age (about 1000 more years) should be tried, Paul decided on the same day: "leave it as is for now". After the second round of P3-10 the share is 71 of 100 default worlds, because an orc realm with one settlement holds back its quarrel; Paul on 2026-11-21: "71% is fine".
- Interim choice: none needed.
- Status: accepted. Merged into design.md, 2026-11-21.

### Paul's decision of 2026-11-21: faerie names keep their character, without the baby-talk sounds

- Date: 2026-11-21
- Raised by: lead, recording Paul's decision (question 2 of the world critic's review of P3-10)
- Design doc section: 5 (races and cultures: names)
- Problem: faerie names are built from soft consonants and bright vowels. At their best they read as light and fey (Lyfae Hollow, The Faeli Court, Atwia Glade); at their worst as baby talk (Wifleeflee Glade, Weebaema Glade, Eepou Glade, The Twiwhiwou Ring). The name filter removes crude names, not these. The alternatives were to leave the syllables alone, or to make them strange in a way that drifts toward the elven names.
- Decision: the middle option, which Paul accepted ("Agree the middle option is good"): keep the faerie character, and drop the sounds that cause the baby talk: no `p` and `b` onsets, fewer `ee` and `ou` nuclei, and no syllable repeated twice in a row. A change to the faerie culture's naming data (`game/data/cultures/faerie.toml`) and, for the repeated syllable, a naming rule if the data cannot express it.
- Interim choice: not part of P3-10 (generator 0.19.0), which is in validation. It goes into the next change that alters world bytes, with a spec. It is specified in P3-11 (generator 0.20.0; spec P3-02 section 14), which also removes the coda `p` (names ending in "-p"), since it sounds like the onsets ruled out. Paul, 2026-11-21: "Dropping the -p ending is fine".
- Status: accepted. Merged into design.md, 2026-11-21.

### History: the P3-10 orc and aim rulings (lead, awaiting Paul)

- Date: 2026-11-21
- Raised by: lead (rulings R1 and R2), written up by the spec writer
- Design doc section: 5 (history: the races' roles, the orc age, wars and how they end)
- Problem: the world critic failed P3-10 (generator 0.19.0) on two rules Paul decided on 2026-11-20 (`docs/reviews/p3-10-followups-world-critic.md` F1, F2).
  - F1, the orcs. The awakening quarrel and the shorter orc odds ("orcs awaken with a quarrel"; decision 4 of the P3-09 review) were meant to make the orcs warlike, and made them weaker. A new orc realm declares on its quarrel neighbour with one settlement, loses, flees, and its refuge lies hidden for 300 years, longer than what is left of the orc age. At 1024 defaults the orcs end with one standing settlement in 21 of 100 worlds (7 at 0.18.0) and do nothing after 5750 in 9 (0). In `calm` and `turbulent` they lose more wars than they win.
  - F2, aim. Decision 1 of the P3-09 review ("an attacker wins by aim only if it holds the goal itself") lets a war over a region the attacker already holds be won at its first check, with no battle, wherever the defender keeps one town there. In seed 23 the Urarz Horde takes tribute three times from the Kingdom of Durd, which keeps the town Fiecaes in the Horde's Ancient Holt. This happens in 22 wars in 100 default worlds. It is a gap in the rules, not a defect of the code (`docs/specs/p3-06-expansion-conflict.md` 22.5).
- Proposal (the lead's rulings, specified in P3-06 r17 section 22 and `docs/specs/p3-10-followups.md` section 12):
  - R1 (a): a realm with fewer than two standing settlements does not declare war on its awakening-quarrel claim. The claim stays open and is pursued once the realm has two. Only the quarrel claim is held back.
  - R1 (b): the years a fled refuge stays hidden become a race field: orcs 100, every other race 300 as now. A broken orc realm can then act again inside its own age.
  - R1, targets at 1024 defaults (100 worlds): orcs with one standing settlement at the present in at most 10 worlds; orcs doing nothing after 5750 in at most 2; orc wins at least orc losses; the same reported for `calm` and `turbulent`.
  - R2: a war is won by aim only when the goal has changed hands to the attacker during the war. Holding it at the declaration does not count: the defender's last settlement there must be gone. A realm may still claim a region it holds where another people keeps a town. If it wins that war by the score, the other people's settlements there pass to it with the peace. Wars won by aim with no battle in one year: at most 3 in 100 default worlds.
- Interim choice: the rulings are specified and go into P3-10 before its merge (generator stays 0.19.0). Paul's decisions of 2026-11-20 stand in their intent: orcs still awaken with a quarrel and declare at shorter odds, and an attacker still wins by aim only by holding its goal. The rulings add a condition to each.
- Status: confirmed by Paul on 2026-11-22 (see "Paul's decisions of 2026-11-22"); listed as an open question in design.md section 12 (2026-11-21). Merged into design.md, 2026-11-23.

### History and names: P3-11 orc arrival, wording and names (scope)

- Date: 2026-11-21
- Raised by: spec writer (P3-11, `docs/specs/p3-11-followups.md`), from the world critic's notes N1 to N4 of the P3-10 second round, the second-round validation and Paul's decision of 2026-11-21 on faerie names
- Design doc section: 5 (the orc age; races and cultures: names), 6 (text rendered from records)
- Problem: after P3-10 (generator 0.19.0) the orcs sit still for a median 232 years after their awakening (88 of 100 default worlds have 200 silent years or more). Claims and foothold cessions name a region where only towns are at stake ("ceded the Graven Thicket" when one town passed). Faerie names keep their baby-talk sounds. `tard` and faerie names ending in `-ass` pass the filter. Small counts are written as digits beside words ("one other settlement", "2 other settlements").
- Proposal: one change, generator 0.20.0, schema 7 unchanged.
  - Orcs arrive in numbers: a race field `awakening_population` (orc 1,200) starts the first orc settlement larger, and its first colony is not held back by pressure (corrected the same day: the population alone did not make it ready, since an orc village's kind cap is 7,999), with the target that the median first orc colony, declaration, sack or capture comes within 100 years of the awakening.
  - Two appended event kinds name the settlements of a claim on a region the holder does not hold and of a foothold cession.
  - The faerie syllables follow Paul's decision (no `p` or `b` onsets, fewer `ee` and `ou`), and no name repeats a syllable twice in a row, in every culture.
  - `tard` is filtered anywhere in a word.
  - Values one to nine are written as words in sentences.
  - One open question, non-blocking: a war fought over another region than the claim it cites (because that region became weary, was lost, or became the defender's capital) is kept as specified, and the report names the claim's region; the alternatives are a fresh claim at the declaration, or no war.
- Interim choice: as proposed; the design document is not affected (the orcs' "coming opens the most recent age of conflict" is served, not changed; Paul's decisions on the orc age's length and on orcs at peace among goblins stand).
- Status: scope record; the question of section 10 item 1 was decided by Paul on 2026-11-22: a fresh claim, option (b) (see "Paul's decisions of 2026-11-22"). Merged into design.md, 2026-11-23.

### History: the P3-11 orc targets, the lead's ruling (awaiting Paul)

- Date: 2026-11-22
- Raised by: lead, from the P3-11 validation (`docs/reviews/p3-11-followups-validation.md`) and the world critic's review (`docs/reviews/p3-11-followups-world-critic.md`)
- Design doc section: 5 (history: the orc age)
- Problem: at generator 0.20.0 the orcs act a median 9 years after their awakening (232 at 0.19.0), declare almost twice as many wars and win 168 against 95 lost. Two limits the lead set in the P3-10 rulings are each missed by one world over 100 default worlds: 11 worlds end with exactly one standing orc settlement (limit 10), and in 3 worlds the orcs do nothing after year 5750 (limit 2). Validation found no defect.
- Ruling: both misses are accepted and P3-11 merges. The limits were set to catch broken or frozen orc realms. The critic read all fourteen worlds: the eleven are a rise and fall by the orcs' own wars or a conquest by others in the last decades, each leaving ruins and a remnant; the three silent worlds are realms of four to six settlements at peace, which Paul accepted on 2026-11-21. For later measurements the two limits are restated as the critic suggests: one standing orc settlement with no war won and nothing sacked (6 worlds at 0.20.0), and silent after 5750 with at most two standing settlements (0 worlds).
- Left for a later balance pass, with the next change that alters world bytes: the first orc war is mostly declared with exactly two settlements and is then lost more often than won (29 lost, 19 won), so the quarrel war should be gated on strength (critic's F1); `shiva` joins the famous-name list; `fag` inside a word; the dwarven codas `din` and `rin` that hide stutters such as Clan Didin.
- Questions for Paul (from the critic): (1) orcs now sometimes declare war on goblins (12 declarations in 9 worlds): is evil turning on evil welcome? (2) should faerie near-repeats such as Feefi and Flaefla also go (6.6% of faerie names)? (3) is an orc age that is a gamble between collapse and conquest the intended spread?
- Interim choice: as ruled.
- Status: confirmed by Paul on 2026-11-22; the three questions answered (see "Paul's decisions of 2026-11-22"). Merged into design.md, 2026-11-23.

### Paul's decisions of 2026-11-22: the orc rulings confirmed, and four questions answered

- Date: 2026-11-22
- Raised by: Paul, in the session, answering the lead's summary of what awaited confirmation
- Design doc section: 5 (history: the orc age, wars and how they end; races and cultures: names)
- Decisions:
  1. The lead's P3-10 rulings R1 and R2 ("History: the P3-10 orc and aim rulings") are confirmed.
  2. The lead's ruling on the P3-11 orc targets ("History: the P3-11 orc targets, the lead's ruling") is confirmed, with the restated limits.
  3. Orcs declaring war on goblins: welcome. "It makes sense that evil would attack evil sometimes." No change.
  4. Faerie near-repeats such as Feefi, Flaefla and Gliglia: fine as they are. No change.
  5. The orc age as a gamble between collapse and conquest: fine. No change.
  6. A war fought over another region than the claim it cites: a fresh claim is written on the new goal at the declaration (option (b) of `docs/specs/p3-11-followups.md` section 10 item 1), so every war cites a claim on its own region. This replaces the shipped reading (a), the note "(The claim, since ..., was to ...)".
- Interim choice: decision 6 adds an event per such war and so changes world bytes. It is scheduled with the next change that alters world bytes, together with the items of `docs/specs/p3-11-followups.md` section 12; until then generator 0.20.0 keeps reading (a) and the history report's note.
- Status: accepted; decision 6 to be specified and implemented with the next balance change. Merged into design.md, 2026-11-23.

### Paul's decision of 2026-11-22: regions renamed by history, and a history for the mountain peoples

- Date: 2026-11-22
- Raised by: Paul, in the session, on the two ideas of "History: two ideas from the world critic's review of P3-08"
- Design doc section: 4 (regions), 5 (history: the peoples, trade, monsters), 12 (open questions)
- Decisions:
  1. **History renames regions**: accepted. A region's defining event (a great sack, a long war, a founding, a plague) can give it its present-day name, with the old name kept in the record.
  2. **Mountain peoples get history of their own**: accepted, with Paul's direction for the dwarves:
     - They are great forgers. They make wealth and weapons, and trade them to the other kingdoms. This joins the trade and wealth already placed in P5 (Paul, 2026-11-20: "P5 is where the alliances and trade and wealth should go"), and the artifacts made in response to conflicts.
     - The mines hold great dangers. Delving deep can wake something that wipes a hold or a whole realm out, leaving a lost hold as a ruin and a site. (Paul's example is the Balrog of The Lord of the Rings; the game needs its own deep horrors, from the monster data of design section 5.)
  3. The share of grim region names is lowered in data before P5, with the next change that alters world bytes.
- Interim choice: 1 and 2 go to P5 History depth, to be specified there (events for delvings, forging, trade in arms, a woken danger and lost holds; a record of renamed places for the sites and quests of P6). 3 joins the items of `docs/specs/p3-11-followups.md` section 12.
- Status: accepted; design doc sections 5 and 12 to be updated. Merged into design.md, 2026-11-23.

### Paul's approval of phase P3 History core, 2026-11-22

- Date: 2026-11-22
- Raised by: Paul, in the session, after reading the history reports of the phrase world and seeds 5 and 7 (generator 0.20.0)
- Design doc section: 13 (phases; the human checkpoint)
- Decision: "they look great for this stage, ready to move to the next phase." P3 is approved. P4 Viewer v1 and P5 History depth start, in parallel.
- Carried into P5 (first stage, since it alters world bytes): the items of `docs/specs/p3-11-followups.md` section 12 (a fresh claim at a declaration, the quarrel war gated on strength, fewer grim region names, the `became_city` wording, name-filter additions, a stored hidden-refuge flag and a recorded claim drop). Carried with it, without world changes: the world critic's notes on the history report (`docs/reviews/p3-07-history-report-world-critic-r17.md` B1 to B6) and the audit's advisory A3.
- Status: accepted; design doc section 13's status line to be updated (P3 complete and approved on 2026-11-22). Merged into design.md, 2026-11-23.

### Viewer v1: the library answers the year, the viewer draws it

- Date: 2026-11-22
- Raised by: spec-writer (P4-00, `docs/specs/p4-00-viewer-v1-overview.md`)
- Design doc section: 10 (world viewer: first version), 12 (open question "Layer catalogue in the library"), 13 (phase P4)
- Problem: the design lists what viewer v1 shows (territory, settlements and sites as markers, a timeline scrubber, a browser for civilizations, figures and events with causes) but not which side computes it. Three readings are needed. (1) The viewer keeps its own copy of the layer catalogue's units and reads region names from a raw column (entry of 2026-11-18). (2) If the viewer computed holders by year, summary sets or event text itself, it could disagree with `report --history`, and every P5 change to a history table would need a second edit in the extension. (3) Sites arrive in P6 and figures in P5, so "site markers" and a figures browser have nothing to show in P4.
- Proposal: (1) `worldgen` exposes the layer catalogue (group, unit, decimal scale, special values, display form, legends) and the region name in its public interface (spec P4-02), and the viewer's copy goes. (2) `worldgen` gains a read-only timeline over the history tables (holders, settlement states, relations, phase and events at a year; events by entity; the events an event caused), a civilization colour rule (a hue family per race, shades per civilization) and a year-dependent composite `territory` with `worldgen-cli render --composite territory --year Y` (spec P4-01); the extension reads history only through the library and issues no SQL of its own on history tables; event text stays in `render_event` and `history_note`. (3) Until P6, "site markers" are ruins, passes and the places of the year's events; the browser lists figures once P5 provides them through the library.
- Interim choice: as proposed, in specs P4-01 to P4-05. No world byte changes; no generator or schema version bump.
- Status: accepted by Paul on 2026-11-22 with the P4 overview's recommendations. Merged into design.md, 2026-11-23.

### Viewer v1: the history movie is playback, recorded with Godot's Movie Maker

- Date: 2026-11-22
- Raised by: spec-writer (P4-00)
- Design doc section: 12 (open question "History movie"), 13 (phase P4: candidate addition)
- Problem: where the movie falls in P4, and whether saving it as a video is wanted (entry "Viewer: a history movie on the 2D map"). An encoder in the extension would be a new vendored dependency.
- Proposal: the movie is the last P4 stage (P4-06): play, pause, speed, skipping quiet years, and the year's sentences beside the map, on top of the scrubber, territory and markers. No video encoder is built: Godot's Movie Maker mode (`--write-movie`, AVI with MJPEG or a PNG sequence, fixed frame rate) records the viewer, and P4-06 adds command-line options to play a span and quit so that one command records a movie into the build root. If Movie Maker proves unusable, the fallback is a PNG frame dump, not an encoder.
- Interim choice: as proposed.
- Status: accepted by Paul on 2026-11-22 (P4 overview decision 2). Merged into design.md, 2026-11-23.

### History depth: the P5 overview's readings

- Date: 2026-11-22
- Raised by: spec writer (P5-00, `docs/specs/p5-00-history-depth-overview.md`)
- Design doc section: 5 (history: everything "waiting for phase P5"), 6 (world database), 9 (magic), 12 (sub-peoples, renamed regions, mountain peoples), 13 (the P5 and P6 rows), 14 (the divine script)
- Problem: the P5 row of design 13 lists ten items and an exit check, without an order or a split, and the design is silent or unclear on several points the stages share:
  1. Sites: design 13 puts sites in P6 ("derived from history"), but design 5 stores passes as sites and design 6 has `monster.lair_site_id` and `spellbook.site_id`, so history refers to sites before P6 makes them.
  2. Spellbooks: design 6 `spellbook` is "where copies can be found" (a present placement), design 13 puts spellbook placement in P6, design 5 has casters write them in history.
  3. `race_relation` and `beast_population` are "at the end year" in design 6, while the viewer's timeline (P4) needs state by year.
  4. A civilization is "a society of one race, or a mix" (design 5); P3's civilization has one race.
  5. Paul's deep dangers can "wipe a hold or a whole realm out"; design 5 says no race dies out.
  6. Design 13's P6 row lists "world-creation settings wired to the command line"; P3-01 has wired all of them already, the divine script excepted.
  7. Design 14 places the divine script after the prototype; P3 refuses `--divine-script` "until P5".
- Proposal (the overview's readings):
  1. Twelve stage specs in a fixed dependency order: P5-01 the carried-over follow-ups (P3-11 section 12 and the report notes B1 to B6 and A3), then beasts and monsters; race relations, mixed settlements and migrations; wealth, trade and alliances with mines and forges; roads and improved passes; figures; mountain depths; pantheon and interventions; casters and spells; factions; artifacts; regions renamed by history. One new subsystem per stage; merges serial, implementation in parallel where dependencies allow.
  2. History creates a `site` table in P5 (first with P5-02) for the places it acts on (lairs, mines, towers, marked shrines, lost holds); P6 adds derived sites and dungeon records. P5 records books written; the `spellbook` placement table is P6's.
  3. Tables by year beside the end-year tables of design 6, as `settlement_census`.
  4. A civilization keeps a principal race; the racial mix is per settlement (`settlement_race`).
  5. A deep horror may end a realm; if it held its race's last settlements, the survivors flee as with any last refuge.
  6. P5-01 records a refuge still hidden at the present and a dropped claim as appended event kinds, so it needs no schema change.
  7. Event kind ids and schema versions are assigned in merge order; specs name kinds by key.
  8. The history report moves to format v2 with P5-01; within v2, a stage may append a block for its entity kind before `[stats]` and lines at the end of a civilization block.
  9. `--monster-pressure` takes effect with P5-02, `--divine-activity` with P5-08; `--divine-script` stays refused through P5. Nothing of the settings is left for P6 but the script.
  10. Event rules stay code with TOML numbers.
  11. Budget: each stage adds at most 5 s at 1024; the whole default `generate` stays under 60 s at the end of P5 (about 9 s at generator 0.20.0).
  12. Exit check: "takes part" means a participant of at least one event; each race, camp and monster kind has a hard and a sweep target (P5-00 8.3); a bloc of allies and vassals is held to the runaway bound.
- Interim choice: as proposed; the stage specs follow them. Four questions change the split or order and are put to Paul (P5-00 11): sites in P5, gods late with all five intervention kinds, renamed regions early, no sub-peoples in P5 (hill dwarves an optional stage after P5-07, dark elves after underground geography).
- Status: accepted by Paul on 2026-11-22 (see "Paul's decision of 2026-11-22: the P5 overview's questions go with their recommendations"). Merged into design.md, 2026-11-23.

### Paul's decision of 2026-11-22: the P4 overview's questions go with their recommendations

- Date: 2026-11-22
- Raised by: Paul, in the session, after reading section 11 of `docs/specs/p4-00-viewer-v1-overview.md`
- Design doc section: 10 (viewer), 12 (open questions "Layer catalogue in the library" and "History movie"), 13 (P4)
- Decisions, each as recommended:
  1. `worldgen` exposes the layer catalogue and region names through its public interface (stage P4-02); event text stays in `worldgen`.
  2. The history movie is the last stage (P4-06), as playback of the year bar. No video encoder of the project's own: Godot's Movie Maker records it.
  3. The viewer opens at the present day (year E).
  4. Civilization colours: one hue family per race, a shade per civilization.
  5. The walkthrough world of the exit check is seed 42 at 1024.
- Status: accepted; design doc section 12's two P4 questions to be marked decided. Merged into design.md, 2026-11-23.

### Paul's decision of 2026-11-22: the P5 overview's questions go with their recommendations

- Date: 2026-11-22
- Raised by: Paul, in the session, after reading the open questions of `docs/specs/p5-00-history-depth-overview.md`
- Design doc section: 5 (history), 6 (world database: sites), 12 (open questions: sub-peoples, history renames regions), 13 (P5, P6)
- Decisions, each as recommended:
  1. Sites: stage P5-02 creates the `site` table for the places history acts on (lairs, mines, towers, marked shrines, lost holds). P6 adds the sites derived from the event log and the dungeon records.
  2. The gods come late, as stage P5-08, after monsters and figures, so that all five kinds of intervention arrive together.
  3. Regions renamed by history come right after P5-01 (stage P5-12 in the overview's numbering); which events can rename a region is set in data, so later stages add their own.
  4. Sub-peoples: none inside P5's stages; one culture per race. Hill dwarves may be a small optional stage after the mountain depths (P5-07); dark elves wait for underground geography.
- Status: accepted; design doc sections 12 and 13 to be updated. Merged into design.md, 2026-11-23.

### The layer catalogue is code, not TOML data

- Date: 2026-11-22
- Raised by: spec-writer (P4-02, `docs/specs/p4-02-layer-catalogue.md` section 3)
- Design doc section: 10 (tech stack, "Data in TOML"; `worldgen` public API), 12 (open question "Layer catalogue in the library")
- Problem: hard rule 4 puts hand-edited content (races, beasts, cultures, biomes, event rules) in TOML. P4-02 moves the layer catalogue of spec P1-00 section 4 (each layer's type, range, unit, display form and legend) into `worldgen`'s public interface. It could be a TOML data kind or code.
- Proposal: code, a fixed table in `worldgen/inspect/layer_catalogue.hpp`. The catalogue is not tunable content: it describes what the stages' code writes, and changing a fixed layer's type, units or meaning is already a schema change (P1-00 4 rule 3), so a TOML copy could only disagree with the code. The palettes and ramps it uses are code already, and readers (the viewer, later the create-world screen and the in-game map) then need no data root to label a layer. Labels that do depend on data (biome and region names and colours) keep coming from the world's own tables.
- Interim choice: as proposed, in P4-02.
- Status: open. Listed as an open question in design.md section 12 (2026-11-23).

### History and report: P5-01 carried-over follow-ups (scope)

- Date: 2026-11-22
- Raised by: spec writer (P5-01, `docs/specs/p5-01-followups.md`), from the items Paul's approval of P3 carried into P5 ("Paul's approval of phase P3 History core, 2026-11-22"; `docs/specs/p3-11-followups.md` section 12) and the world critic's notes on the history report (`docs/reviews/p3-07-history-report-world-critic-r17.md` B1 to B6)
- Design doc section: 4 (region names), 5 (history: wars and claims, the orc age, refuges), 6 (text rendered from records), 13 (the text history report)
- Problem: at generator 0.20.0 a war re-aimed at its declaration cites a claim on another region (280 in 100 default worlds); the orcs fight their first war with two settlements, a camp and a colony a few years old, and lose it more often than they win (27 won, 32 lost); 9% of drawn region names are grim; the history report cannot say which refuges are still hidden or which claims were dropped; battle tolls repeat to the man and mix digits and words; a flare-up can last one year; the report's summary floods some worlds with plagues and runs to 1,300 lines with four civilizations per race.
- Proposal: one change, generator 0.21.0, schema 7 unchanged.
  - A fresh claim on the war's goal, caused by the old claim, written at a re-aimed declaration (Paul's decision 6 of 2026-11-22).
  - The awakening quarrel claim is held back until the realm's strength against its neighbour reaches a fair fight: the declaration odds without the aggression discount at 1000 (`history.conflict.quarrel_strength_permille`). Reading taken here: "gated on strength" is read with the measure the rules already compute at every declaration, applied to the quarrel claim only, so every later orc war keeps the short odds Paul decided on 2026-11-20.
  - 34 of the 40 grim words left in the common region-name lists move to barren land; spirits and curses stay.
  - Appended event kinds 41 `claim_dropped` and 42 `refuge_hidden` (a span over the refuge's hidden years) record what the world did not, as the P5 overview planned (events, not columns).
  - Battle tolls get a keyed factor of 80% to 120%; no flare-up shorter than 10 years; the `became_city` sentence without its figure; five name-filter entries; one number form per clause.
  - The history report becomes format v2, with P5's growth rule.
- Interim choice: as proposed; the design document is not affected. Questions for the lead (P5-01 section 10): the delay the strength gate puts on the first orc war; the `civs4` summary length (about 1,100 lines, against "about 1,000" for default worlds); keeping the two optional rules (tolls, short flare-ups).
- Status: open

### Paul's decision of 2026-11-22: the P5-01 critic's three notes go to P5-12

- Date: 2026-11-22
- Raised by: lead, from the world critic's review of P5-01 (`docs/reviews/p5-01-followups-world-critic.md`, F1 to F3)
- Design doc section: 13 (P5)
- Problem: at generator 0.21.0 some settlement names double a place suffix (`Sudsteadstead`, `Galwickwick`, `Stonton`, `Deasstead`), one region is named "Tarden" (the name filter does not cover region names), and the `refuges` list of the report's `[present]` section also lists refuges found long ago. Fixing names changes world bytes, so every reference and golden value would be recorded twice in a row.
- Decision (Paul: "carry them into P5-12"): P5-01 merges as it is; the three notes are fixed in P5-12 (regions renamed by history), the next stage that changes world bytes.

### Paul's decisions of 2026-11-22: the report length target restated, the quarrel threshold kept

- Date: 2026-11-22
- Raised by: lead, from the P5-01 validation sweep at generator 0.21.0 (`docs/specs/p5-01-followups.md` section 8, T18, T12 and T8; section 10 questions 1 and 2)
- Design doc section: 5 (the orc age), 13 (the text history report)
- Problem: T18 asked for at most 700 summary lines in every default world and at most 1,100 in every world with four civilizations per race; measured at 0.21.0, 100 default worlds give 321 to 754 lines (median 571) and 20 `civs4` worlds 890 to 1,353 (median 1,046). The orcs' strength gate delays their first declaration to a median 166 years after the awakening (59 at 0.20.0), in 81 of 100 worlds.
- Proposal: (1) "Restate the report length target": summary length, default worlds median at most 700 and maximum at most 800 lines; four civilizations per race median at most 1,100 and maximum at most 1,400. (2) `history.conflict.quarrel_strength_permille` stays 1000; no lower value is measured.
- Interim choice: P5-01 r1 section 8 and P3-07 r20 25.5 state T18 so; P5-01 questions 1 and 2 are closed. The design document is not affected.
- Status: accepted

### History: regions renamed by history, P5-12 (readings and scope)

- Date: 2026-11-22
- Raised by: spec writer (P5-12, `docs/specs/p5-12-renamed-regions.md`), from Paul's decision of 2026-11-22 ("regions renamed by history", decision 1), his decision on the P5 overview's question 3, and "the P5-01 critic's three notes go to P5-12"
- Design doc section: 4 (region names), 5 (history), 6 (world database), 12 (open question "history renames regions"), 13 (the text history report)
- Problem: the design says a region's defining event can give it its present-day name, with the old name kept, but not which events define a region, how often, how the name is built, which name each reader shows, or how sentences name a region that was renamed later. The P5-01 review also left three name and report notes for this stage.
- Proposal (P5-12's readings):
  1. A subsystem after conflict (steps T6 and Q4) reads the log; **rules in data** (`history.renaming`: kinds, value keys summed over a window, a least salience, a capital condition, a keyed chance, a weight, the forms) decide which events can rename, so later stages add their own kinds as data. Shipped: the fall of a realm, the sack of a capital, a great sack (1,500 dead), a slaughter in the region's battles (5,000 dead within a century), a great plague (3,000 dead), a realm's seat becoming a city.
  2. **Rarity**: at most two renamings per region, 300 years apart, the second for a weightier deed; at most 15% of a world's regions; at most one per century per 20 regions. Measured on the 0.21.0 sweep: a median of 4 of 49 regions at 1024.
  3. **Names** from English forms with the deed's people or place (`Edadbury's Fall`, `The Grave of Cear`, `The Red Wood`, `The Heart of Nife`), unique in the world, through the placename checks and the name filter at the joins; the namer's culture is recorded.
  4. **`region.name` stays geographic**; the new names are rows of a new table `region_name`. Sentences name a region as at the event (an old event keeps the old name); references outside sentences in the history report use the present name; the layer catalogue's `region_name()` keeps the geographic name; the timeline answers the name at a year, and the viewer's hover text follows the shown year.
  5. F1: a settlement root may not end in a fused place suffix of its kind (or its first syllable), nor in the suffix's first letter; the human syllables forbid `ass`. F2: the name filter applies to region names at the joins of their parts only. F3: the report's `[present]` lists only the refuges still hidden at E. The history report becomes format v3.
- Interim choice: as proposed. Questions for Paul (P5-12 17): the share of renamed regions; the wider F1 rule and V8's false positives (`Pinegrove`); English forms only, with the culture recorded for later per-culture lists.
- Status: open. Listed as an open question in design.md section 12 (2026-11-23).

### Schema 8: table `region_name` (P5-12)

- Date: 2026-11-22
- Raised by: spec writer (P5-12 7.2; P3-04 r21 23.4), hard rule 7
- Design doc section: 6 (world database), 12 (open question "history renames regions")
- Problem: renamed regions need a record of every name a region bore, with its year, its culture and the event that gave it (P5-00 6.1 planned it), and history must not rewrite geography's `region.name` (P3-00 7).
- Proposal: schema 7 → 8 with generator 0.22.0: `CREATE TABLE region_name (region INTEGER NOT NULL, from_year INTEGER NOT NULL, name TEXT NOT NULL, culture INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (region, from_year)) STRICT, WITHOUT ROWID`, executed after `relation`, written by the history stage; readers refuse version 7; the empty world grows by one page. Appended event kind 43 `region_renamed` (not a schema change by itself). `docs/specs/schema.md` updated. The schema number is the next free one at merge (P5-00 4.3); P5-12 merges straight after P5-01, so it is expected to be 8.
- Interim choice: as proposed.

### Viewer v1, P4-03: the year readout at the present, and keys in a C++-only screen

- Date: 2026-11-23
- Raised by: viewer engineer, implementing the viewer part of P4-03
- Design doc section: 10 (world viewer)
- Problem: (1) P4-03 4.4 leaves the age out of `%YearLabel` "when age is 0", and its check H2 takes the age from the report's `[ages]` line covering Y, which covers no line at E. But P4-01 section 4 puts the present in the last age, and the timeline gives that age at E, so the viewer reads "Year 6000 of 6000 (the present)   |   The Age of Orcs   |   no phase" while H2 as written expects no age part. (2) Writing the screen in C++ only, Godot's GUI focus navigation consumes the arrow keys (`ui_left`, `ui_right`) whenever a focusable Control has keyboard focus, before `_unhandled_key_input` sees them, so the year keys of P4-03 4.3 work only while no focusable control holds focus. A GDScript screen would hit the same; nothing in godot-cpp is missing. (3) Minor C++ friction: `godot::String + "literal"` is ambiguous in some expressions (a conditional operator with a `const String&`), so literals have to be wrapped in `godot::String(...)`; `Image::ptrw()` (godot-cpp low-level API) lets the territory image be redrawn in place without a copy.
- Interim choice: (1) the viewer follows the timeline (the age of the present is the last age) and the check takes the last `[ages]` line at E; P4-03 4.4 and H2 should say so. (2) The year buttons, the slider and the map view have `focus_mode` none in `viewer.tscn`; the layer list and the meta tree keep their focus behaviour, and while one has focus the arrows act on it. A later screen may read the year keys in `_input`, skipping them while a text field or dialog has focus, if the focus behaviour proves annoying in the walkthrough.
- Status: open. Listed as an open question in design.md section 12 (2026-11-23).

### Viewer v1, P4-04: markers are a library answer, with a CLI overlay

- Date: 2026-11-23
- Raised by: spec writer (P4-04, `docs/specs/p4-04-markers.md`)
- Design doc section: 10 (world viewer: "settlements and sites as markers"), 13 (P4 row)
- Problem: P4-00 3.1 had P4-04 draw markers in the extension and add nothing to `worldgen`. But which settlement is a capital in a year, when and by what a ruin fell (cleared from the row once it fades), where an event happened and which symbol it gets are rules over the history, and without a library answer the viewer would restate them (against V3) and no marker image could be made or compared without the viewer. The design also says nothing of marker shapes, sizes or of sites before P6.
- Proposal: `worldgen/inspect/markers.hpp` answers the markers of a year (settlements with kind, status, owner, population and capital; ruins with their year and event; event places with a symbol by kind key; passes) and defines integer glyph grids and a rasteriser; `worldgen-cli render --markers [--faded] [--year Y]` draws them over any layer or composite (P0-04 amendment 24), and `world-hashes.sh` compares the marker images across compilers. The viewer draws the same glyphs at screen size. Shape and size by kind rather than by a separate population band; one coloured ring per event place; site and figure markers reserved in the API for P5-02 and P5-06.
- Interim choice: as proposed, in P4-04 (open questions 1 to 5 there). No world byte changes; no generator or schema version bump.
- Status: open. Listed as an open question in design.md section 12 (2026-11-23).

### History: P5-01's T16 restated as a rate (P5-12)

- Date: 2026-11-23
- Raised by: lead, from the engineer's sweep of P5-12 at generator 0.22.0 (`docs/specs/p5-12-renamed-regions.md` r2 section 11, "T16 at 0.22.0"; `docs/specs/p5-01-followups.md` section 8, T16)
- Design doc section: 5 (history: wars and battles), 13 (P5 validation targets)
- Problem: P5-01's target T16 bounds the battles that repeat an earlier battle's sides and both tolls exactly at **at most 10** over the 100 default 1024 worlds (measured 9 at 0.21.0). P5-12 changes no battle rule, but its renamings shift the event ids that conflict keys its draws by, and the engineer measured **13 of 8,935 battles** at 0.22.0. A fixed count grows with the number of battles a sweep holds, so it measures the sweep as much as the rule.
- Proposal: restate T16 as a rate: **at most 2 repeated battles per thousand battles** of the sweep (13 of 8,935 is 1.5‰; 0.21.0's 9 was about 1‰). The second half of T16 (no battle sentence with a digit toll and a word toll in one clause: 0) is unchanged.
- Interim choice: none; the bound of 10 is not changed by the spec, and validation reports T16 as missed at 0.22.0 until Paul decides.
- Decision (Paul, 2026-11-23): "2 per thousand sounds pretty low, should be fine." T16 is at most 2 repeated battles per thousand battles of the default sweep; validation measured 13 of 8,935 (1.45 per thousand) at 0.22.0, so the target is met. The P5-02 spec states it so.

- Status: decided

### History: beasts and monsters, P5-02 (readings and scope)

- Date: 2026-11-23
- Raised by: spec writer (`docs/specs/p5-02-beasts-monsters.md`)
- Design doc section: 5 ("Peoples, beasts and monsters", "Beasts as pressure", "Monsters as actors", "Undead from history", "Flare-ups"), 6, 13
- Problem: the design gives beasts and monsters roles in history but no rules; P5-00 3.1 outlines the stage.
- Proposal (readings taken): beasts are counts per region and species that fill their habitat and retreat before people; predators slow and game speeds the **rate** of settlement growth only (never the size a settlement tends to), so P3's balance holds; no predator-prey coupling yet. Monsters are rare named actors created by one subsystem after renaming: wild kinds appear by habitat, the undead rise where at least 4,000 died within a century; they raid within a territory of borders, sleep and wake, age, may overrun one small settlement and make it their lair, and are slain or driven off by the realms they raided (no heroes before P5-06; a failed hunt costs nothing). Monster names are built from the syllables of a culture named in the monster data with the kind's own forms (monsters have no culture of their own; P5-00 4.5 reads "templates in each culture"), outposts from a new culture field `site_forms`. The waking of a great monster (`flare` kinds: dragons, giants) in a quiet step is a tension source; such a flare-up forces no war, so design 5's "a flare-up always brings its war" holds for flare-ups of strain only. Raids, sleep, hunts and risings happen in tick years only; quiet steps write appearances and deaths of age. `param.event_intensity` does not scale monsters.
- Interim choice: as proposed.

### Schema 9: beasts, monsters and sites (P5-02)

- Date: 2026-11-23
- Raised by: spec writer (P5-02 11), hard rule 7
- Design doc section: 6 (`beast_population`, `monster`, `site`)
- Problem: P5-02 needs the beast and monster definitions in the world, beast counts by year, named monsters and the first sites, and a record of how each dead settlement ended.
- Proposal: schema 8 → 9 with generator 0.23.0 (numbers the next free at merge): tables `beast`, `monster_kind` (echoes of the data, as `biome` and `race`), `beast_population` (region, beast, year, count; rows at year 0, at every phase end and at E − 1 when the count changed), `monster` (design 6 columns plus `born_event`, `death_event`, `status`, `hoard`), `site` (design 6 columns without P6's `layout_seed`, plus region, settlement, founder, monster, `ended_year`, `ending_event`, `ending`); column `settlement.ending` (how a dead settlement ended, derived from its `ruin_event` and checked on read). Entity types 8 `monster` and 9 `site` come into use. Event kinds 44 to 55 appended. Readers refuse version 8.
- Interim choice: as proposed.

### Paul's wish of 2026-11-23: abandoned places to explore (P5-02)

- Date: 2026-11-23
- Raised by: Paul (relayed by the lead), answered by the spec writer in P5-02 8
- Design doc section: 5 ("From history to play"), 6 (`site`)
- Wish: "Are there any conditions that can lead to an area of the map losing its owner without gaining a new one? I'd like there to be situations that can lead to abandoned points of interest that the player can explore." At 0.22.0 the only abandoned place is a ruin burned in a war (of 1,123 dead settlements in 100 default worlds, 1,071 sacked, 52 left by migration).
- Answer in P5-02: (a) a monster may **overrun** a small settlement and make it its lair: the settlement dies (ending `overrun`), the region is released when it was its owner's last there, and no realm founds a settlement in it while the monster lives; (b) a **ghost rule**: a hamlet or village struck below 300 by famine or plague may be abandoned and left standing, and every dead settlement records **how it ended** (`settlement.ending`: sacked, overrun, plague, famine, left) beside the unchanged status; (c) the first **sites**: lairs, and **watchtowers** raised on a frontier in war and left when the land is lost, the realm falls or the frontier is quiet, each with founder, years, ending code and ending event; (d) the timeline answers by year which sites stand, which monsters live and how each dead place ended. Targets: a median of at least three ghost places per default world, a monster-held place open at E in at least half of the worlds, standing settlements at E at least 95% of 0.22.0's.
- Later stages add: mines and forges worked out or lost (P5-04), lost holds and delvings (P5-07), shrines marked by gods (P5-08), towers and libraries (P5-09), each as a `site` kind with its own ending codes; P6 derives battlefields, barrows, tombs and dungeon records.
- Interim choice: as answered.
- Measured at the first calibration (engineer, generator 0.23.0, 100 default 1024 worlds): a lair on a former settlement open at the end in 44 worlds; overruns median 1 a world; a raid took the largest settlement at the nearest hop, so its targets were 67% towns, 8% fortresses and 18% villages, and only small non-capital places can be overrun.
- Decision (Paul, 2026-11-23): "44% is a bit low, I'd expect among all the settlements that exist this would be a more likely outcome than that. I'd say the monsters would attack smaller settlements preferentially as easier targets actually". P5-02 r1 6.4.1: a raid's target is a keyed weighted draw among the settlements in reach, with weights falling with the settlement's kind (hamlet, village, town, city, fortress), with each border crossed and for a capital; a kind's might raises its weight for towns, cities and fortresses, so dragons and giants still strike towns. Might does not widen what a kind may overrun (its `overruns` list). Targets restated: a lair on a former settlement open at the end in at least 65 of 100 default worlds, a living monster's lair at the end in at least 85, overruns median 2 to 4; standing settlements at the end at least 92% of 0.22.0's median (population stays 95%). Raid deaths are expected to fall (smaller targets lose fewer).

- Status: decided

### Paul's decisions of 2026-11-23 on P5-02's open questions

- Date: 2026-11-23
- Raised by: lead, recording Paul's answers to the open questions of `docs/specs/p5-02-beasts-monsters.md` r0
- Design doc section: 5 (flare-ups; beasts and monsters; sites), 13 (P5 validation targets)
- Decisions, in Paul's words "1. I accept the narrowing, 2. That's fine to drop, 3. Now is good if it's easy now, 4. And 5. I take the recommendation":
  1. A flare-up started by a monster (a dragon or giant appearing in a quiet stretch) forces no war; design 5's "a flare-up always brings its war" holds for flare-ups of strain between realms. The design doc should say so.
  2. If the `civs4` summary median passes 1,100 lines, the monster lines are dropped from the summary on those worlds (they stay in the full report); the bound is not raised.
  3. Outposts (watchtowers) are built in this stage, if that is easy; if it proves costly the engineer says so and they move to a later stage.
  4. How a settlement ended is a recorded cause (column `settlement.ending`), not a new settlement status.
  5. Ancient renamings: no change in this stage; later, death-toll thresholds relative to the population of the time.
- Also decided the same day: the territory colours of P4-03a stand ("the colors look good to me"); the share of renamings by capital sack stays ("if the capital is sacked the conquerors will want to rename it").
- Not decided by Paul (the lead's interim): in P4-04 the spec writer's five open questions take their recommended choices until Paul answers them.

- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### Viewer v1, P4-05: the report prints its civilization blocks from the lines the browser shows

- Date: 2026-11-23
- Raised by: spec writer (P4-05, `docs/specs/p4-05-browser.md`)
- Design doc section: 10 (world viewer: "a browser for civilizations, figures and events with their causes"), 13 (P4 row and exit check)
- Problem: the browser must show a civilization's block "as the history report shows it", with links, and must not parse report text (P4-00 V3). The report builds those lines in private code, so a second copy in the viewer, or in a browser module, would drift from the report.
- Proposal: `worldgen` builds each block as structured lines (literal, text, entity reference, event reference, sentence), and the report prints its `[civilizations]` blocks from them (report bytes unchanged). Sentences get a linked form (`render_event_linked`), with `render_event` as its text. A browser index answers the civilization list, filtered event lists, event details, search by name and the place of an event. Event kind groups are a library table by key. Monsters, sites and figures become further lists of the same form when P5 provides them.
- Interim choice: as proposed, in P4-05 (open questions 1 to 6 there). No world byte changes; no generator or schema version bump. The P4-04 world critic's F3 and F5 re-record `p4-04-markers.txt`.
- Status: decided (Paul's answers of 2026-11-24 and the approval of P4). Merged into design.md sections 5 and 12 (2026-11-25).

### Godot: a large image that changes in place must be drawn as tiles (found in P4-05)

- Date: 2026-11-23
- Raised by: lead, from the viewer engineer's measurement (P4-05 prelude)
- Design doc section: 10 (world viewer), and any in-game map
- Problem: Godot 4.7 has no partial update of an `ImageTexture`: `update()` uploads the whole image, and an RGB8 image is converted to RGBA8 on the way. The viewer's 1024 by 1024 territory picture was one texture, uploaded whole on every year change; with a real renderer the slowest change took 170 ms against the 50 ms budget (headless: 6 ms, so only a run with a renderer shows it).
- Proposal: any large picture that changes in place (the viewer's map, later the in-game map with its fog and markers) is drawn as tiles, each its own RGBA8 texture, and only tiles whose pixels changed are uploaded. Speed checks of such a picture run with a renderer, not headless.
- Interim choice: the viewer does this (`LayerMapView`, 128 by 128 cell tiles; the slowest year change is 21 ms, 34 ms to the next drawn frame, under a virtual display). Nothing in the design document changes; this is a note for the game's map.
- Status: decided (Paul's answers of 2026-11-24 and the approval of P4). Merged into design.md sections 5 and 12 (2026-11-25).

### Paul's decisions of 2026-11-23 on P5-02 (undead in ruins, summary length)

- Date: 2026-11-23
- Raised by: lead, from the integration of P5-02 and its validation
- Design doc section: 5 (history: monsters), 13 (P5)
- Problem: (1) the P5-02 spec r1 said a monster may overrun a settlement only if its lair is not a settlement; the code applied that only to a lair won by an overrun, so an undead host that rises in a ruined settlement may still overrun one living settlement, and the accepted sweep figures were measured so. (2) The summary history report of worlds with four civilizations per race has a median of 1,101 lines on the spec's 20 worlds against T18's bound of 1,100 (1,089 on 30 worlds).
- Decision (Paul, 2026-11-23): (1) "Keep that, makes them more scary." Spec r2 section 5 says so: `holds_settlement` is set only by an overrun. (2) "Fine": the one-line miss is accepted; T18's bound for that set is read as about 1,100.
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### History: race relations, mixed settlements and migrations, P5-03 (readings and scope)

- Date: 2026-11-23
- Raised by: spec writer (`docs/specs/p5-03-race-relations.md` r1)
- Design doc section: 5 ("Gods and the order of the races": alignment sets starting relations; "Peoples, beasts and monsters": stances, "Race relations", "Mixed settlements"; "Waiting for phase P5": migrations of whole peoples as refugees; "The plan for phase P5": mixed peoples, state by year), 6 (`race_relation`, `settlement_race`), 9 ("Disposition")
- Problem: the design names race relations, mixed settlements and refugee migrations but gives no rules; P5-00 3.1 outlines the stage.
- Proposal (readings taken): every pair of races has a disposition = the camp table + half the sum of the two races' own `stances` (a new race field; shipped: elves and faeries +200 each way, dwarves and goblins −100 each way) + a memory that wars, conquests, sacks, captures and expulsions lower, shelter given raises, and that returns toward 0 at 40 a century, bounded at ±250. Three bands (hatred at or below −500, friendship at or above 150, wariness between, with a hysteresis of 50); a change of band is an event, and so is the first meeting of two peoples (realms within three borders). Realms read their peoples' disposition in place of the camp table (minus their own grudge, as before), and an `enmity` row opens when two peoples come to hate each other, so old wars shape the choices of realms founded later. Race-level memory is kept apart from P3's grudge between two realms. A civilization keeps one principal race; each settlement records the share of each race and its standing there (ruling, accepted, tolerated, subject): conquest and cession keep the conquered as subjects under the new rulers (with a tenth of the town the conquerors' own people), refugees bring their race, colonies are of the founder's people only, and minorities pass slowly into the ruling people (a tenth of their share a century). People P3 leaves lost (no room, or no own settlement within reach, or driven out) seek shelter in another people's settlement within two borders whose people's disposition toward them is at least −200, nearest first, kin before strangers; they never found a settlement of their own (P3's flight of a last refuge stays the only such founding). A ruling people in hatred with a minority of at most half the town may expel it. `temperament` is not needed (aggression carries it). Trade as a path into mixed settlements waits for P5-04.
- Interim choice: as proposed. Open for Paul in the spec (28): whether realms read the disposition now (recommended) and whether expulsions stay (recommended).
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### Schema 10: race relations, settlement races and phrases (P5-03)

- Date: 2026-11-23
- Raised by: spec writer (P5-03 16), hard rule 7
- Design doc section: 6 (`race_relation`, `settlement_race`, `monster`)
- Problem: P5-03 needs dispositions per pair of races and the mix of each settlement by year, and the P5-02 follow-ups render raid and boldness sentences by monster kind and beast, which the world must carry.
- Proposal: schema 9 → 10 with generator 0.24.0 (the next free at merge): tables `race_relation` (race_a, race_b, year, disposition, band; rows at the meeting, at each turn, at phase ends when changed and at E − 1; the design's end-year table is each pair's last row, as `beast_population` holds its end state) and `settlement_race` (settlement, race, year, share, standing; rows when a settlement's mix or standings change, at phase ends and at E − 1); columns `beast.bold_phrases` and `monster_kind.raid_phrases` (the data's phrases joined with `|`). `settlement.ending` gains code 6 (fled for fear of a monster; a value, not a column). Event kinds 56 to 62 appended. Readers refuse version 9. With a split into P5-02a and P5-03 (P5-03 0), the columns are schema 10 and the tables schema 11.
- Interim choice: as proposed.
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### History: P5-02's follow-ups in P5-03 (readings)

- Date: 2026-11-23
- Raised by: spec writer (P5-03 part B), from `docs/reviews/p5-02-beasts-monsters-world-critic.md`
- Design doc section: 5 ("Monsters as actors", "Beasts as pressure", "From history to play")
- Readings taken: repeated raids are answered by hunts called sooner (the chance grows with every raid a realm remembers) and by a small place's flight for fear after three raids in fifty years (a new event and a new ending, `fled`); tribute to a monster waits for wealth (P5-04). A raid cites the monster's last raid on the same place. Tolls above a kind's cap grow at a quarter rate instead of stopping; the undead and wyverns take no plunder. Raid and boldness sentences vary by monster kind and beast (phrases in data, chosen by the event id). The summary always tells the three most destructive monsters' stories (appearance, worst raid, overrun, end) inside its budget, and lists the worst ended ones. Abandonment goes only to a settlement within two borders, else its people scatter (and may find shelter abroad, part A), and loses 5% to 20% on the road. Ruins left standing (overrun, plague, famine, left, fled) never fade, and no ruin fades while an open lair holds it; burned ruins fade as before (P6 can still derive old foundations from faded rows). Monster epithets do not repeat within a world while unused ones remain; undead hosts are named for the place they rose from; `bird` joins the name filter; the ravage form `The Hollow of` becomes `'s Waste`. Bold beasts are drawn by their menace, so bears and boar act too. An overrun's chance falls with the target's population; monster pressure also scales overruns and the slaughter that raises the dead. Named slayers, heroes and gods in monster stories wait for P5-06 and P5-08.
- Interim choice: as proposed; Paul's open points are in the spec (28 items 3 and 4).

### Viewer v1, P4-06: how the history movie keeps time

- Date: 2026-11-23
- Raised by: spec writer (P4-06, `docs/specs/p4-06-history-movie.md`)
- Design doc section: 10 ("Viewer v1 decisions": "History movie"), 13 (P4 row and exit check)
- Problem: the design asks for play, pause, speed and skipping quiet years, with the year's sentences beside the map, recorded with Godot's Movie Maker. It does not say what "quiet" is, what a movie of one civilization plays, what happens when the speed asks for more years than frames, or how a recording stays the same from run to run.
- Proposal: playback walks the browser's current event list (a selected civilization's story by default span, first to last event). Each year has a dwell of 1/speed seconds; with "skip quiet years" on, a year with nothing listed takes a tenth of that. A frame makes at most one year change and never passes a year with a listed event, so every such year is shown with its sentences and flashing places, and busy stretches run slower than the speed. Time comes only from the frame step, so Movie Maker's fixed frame rate gives the same years in the same frames on every run. The sentences appear in a ticker over the map's lower edge; the year slider moves to a row of its own with the play controls. No library change.
- Interim choice: as proposed (P4-06 open questions 1 to 7).
- Status: decided (Paul's answers of 2026-11-24 and the approval of P4). Merged into design.md sections 5 and 12 (2026-11-25).

### History: P5-03 r2, readings as built and calibrated

- Date: 2026-11-24
- Raised by: spec writer (`docs/specs/p5-03-race-relations.md` r2), from the build, the calibration and the lead's rulings on `p5/03-int` (generator 0.24.0)
- Design doc section: 5 ("Race relations", "Mixed settlements", "Waiting for phase P5"; "Monsters as actors"), 9 ("Disposition")
- Problem: the readings of the two P5-03 entries above were taken with r1's estimated values; calibration moved several, which changes how the readings play out.
- Readings now in force: a pair's memory is bounded at ±500 and returns toward 0 at 20 a century, and each war, conquest, sack, capture, expulsion and shelter moves it three times r1's amount; peoples meet when their realms lie within eight borders (in practice every pair that can reach the other); an abandonment's survivors go only to a settlement of their realm in the same region, else they are displaced and may find shelter with another people; a small place flees a monster after two raids in fifty years; hunts grow more likely by a small step per remembered raid. The report counts a settlement as mixed at the end by a fixed share of 100 per mille, independent of the tuning. A rendered event sentence always starts with a capital letter. With these values a default world has a median of one change of band between peoples: most pairs keep the feeling their camps give them.
- Interim choice: as built. Open for Paul in the spec (28): whether relations should move more (question 7, after the world critic's review) and the bound for lairs on former settlements (question 8).
- Status: decided (Paul's answers of 2026-11-24 and the approval of P4). Merged into design.md sections 5 and 12 (2026-11-25).

### History: P5-03a relations follow-ups (readings)

- Date: 2026-11-24
- Raised by: spec writer (`docs/specs/p5-03a-relations-followups.md` r1), from the P5-03 world critic's review (F1 to F10), validation, the audit (A1, A2) and Paul's direction of 2026-11-24 (friendlier relations more often)
- Design doc section: 5 ("Race relations": "each pair of races has a starting disposition that events move over time"; "Deep time": "the first wars and alliances form"; "Waiting for phase P5": "aligned peoples in contact form partnerships"; "Monsters as actors")
- Problem: the design names what moves a disposition only by example (old wars leave grudges). At 0.24.0 only war's events and shelter move it, so dispositions stay at their camps' bands for thousands of years and turn only toward hatred; peoples sealed in by closed borders never meet; the undead rise almost only late.
- Readings taken: three things warm a pair of peoples besides shelter given: long peace between neighbours (goodwill builds after a hundred years without war between them, up to a cap, while their lands touch), a common enemy (a realm at war with both, or a monster raiding both, within a hundred years), and shelter counted at twice P5-03's value. A turn names the causes of its own direction ("After long years of peace", "After wars against a common enemy"). Peoples whose lands lie within three borders across closed borders (no walkable crossing, no pass) have word of each other after three hundred years and meet "by word"; armies and refugees still need open borders. The undead threshold follows the size of the world (a fortieth of the world's people dead in one region within a century, at least 1,000). A realm expels a people at most once in sixty years. No schema change: the new facts are values of existing event kinds.
- Interim choice: as proposed; open for Paul in the spec (17): how warm peace makes neighbours, meetings by word, the undead threshold, the summary's milestones, the expulsion gap, T18's maximum.
- Status: open.
- Engineer's readings (implementation, 2026-11-24): the templates of `disposition_turned` and `refugees_arrived` with the cause words of 3.5 and 7.3 are longer than the 512-byte limit of `history.report`'s `template` (P3-10's reading); the limit is raised to 1024 bytes. A contribution of zero units (a memory field tuned to 0) is kept by neither list of 3.5. The new event values' range checks (10.4) report `corrupt table 'event': row <e>: value <k> <v> outside <a> to <b>`, with `years` bounded by E - 1.
- Defect fixed (pre-existing since 0.24.0): a host named for its place (P5-03 12.2, "the Host of the Hushed Sweep") has no root, and the renaming rule `ravage` filled `{name}` with the empty string, giving region names such as "'s Shadow" (16 of 100 default summaries at 0.24.0). Reading: a monster with no root gives the rule no `{name}`, as a missing role does (P5-12), so only the rule's forms without `{name}` or `{stem}` can be chosen ("The Forsaken {noun}"); when none can be filled the rule does not rename. `RenamingSubsystem::build_name` in `src/history/renaming.cpp`.
- Calibration (engineer, 2026-11-24; lead's rulings of the same day; 1024 defaults, seeds 0 to 99, and `--civs-per-race 4` seeds 0 to 29): peace between neighbours as specified (`peace_years` 100, `peace_memory_per_century` 60, `peace_memory_max` 300); meeting by word at `meet_sealed_hops` **5** and `meet_sealed_years` **150** (was 3 and 300: three borders left 15 worlds with a pair that never met although a chain of borders joined their lands); and `history.conflict`'s `border_friction` **200 -> 300**. Reading: warmer neighbours fight less, which is the point, but it took about three wars a world (25.7 to 22.5 mean, most from goblins against dwarves and elves); `peace_years` 200 or a slower peace (40 a century) gave the wars back only in part and moved most turns past 5500, and keeping peace from lifting a pair out of hatred gave back almost none on a first sample of 13 worlds (the largest loss is dwarves against goblins, a wary pair). `border_friction` adds the same drive to every pair in contact, so it restores most where peace took (a pair at D = +50 has drive 250 instead of 150). It is also the awakening quarrel's limit (a people with disposition at or above it is not a target); no pair of a newly awakened realm reaches 300 there. Results: wars median 25 (mean 27.0; 0.24.0: 25.5, mean 25.7); T16 1.65 per thousand; 33% of turns into friendship; friendship and hatred at E medians 3 and 4. Population at E: median 211,977 against the bound 214,500 (0.24.0: 217,827). Not expulsions (2.8 a world against 3.6, 1,350 people against 1,990) or flights; the variants of the sweep ranged from 209,500 to 220,200 with no rule of this stage clearly behind the difference, the conquests are more often captures than sacks (9 against 6 a world), and the good peoples hold a little less; no defect found. Proposed: restate G2's population bound to 205,000. RR1 and RR3 restated (lead): pairs whose lands are joined by any chain of borders meet in 99 of 100 worlds (the one exception: humans and orcs seven borders apart, both late); pairs with no land path (24 pairs in 4 worlds, a race alone on its land mass) are reported, not counted. MX3's maximum is restated to 15 (13 measured).

### History: alliances and trade, P5-04 (readings and scope)

- Date: 2026-11-24
- Raised by: spec writer (`docs/specs/p5-04-alliances-trade.md` r1), from Paul's direction of 2026-11-24 (more alliances forged) and the lead's scope ruling (alliances the centre, trade and wealth thin)
- Design doc section: 5 ("Deep time": "the first wars and alliances form"; the race table: faeries "allies of the elves by origin"; "Waiting for phase P5": "aligned peoples in contact form partnerships that strengthen both, and an ally may join a partner's war"; "The plan for phase P5": "Dwarves are great forgers", the exit check on blocs), 6 (`relation`, `site`)
- Problem: the design names alliances, trade, wealth and vassalage without rules; P5-00 3.1 put all four, with mines and forges, into P5-04.
- Readings taken: (1) an alliance is a symmetric `relation` row of kind `alliance` between two realms within three open borders, not lately at war, whose disposition (peoples' disposition less the realms' grudge) is at least −300, formed by a keyed yearly draw in active phases when a reason holds (a common enemy, fear of a great realm or bloc, long trade, friendship), at most three allies a realm; renewed every 150 years while a reason holds, else it lapses; broken by cooling below −350 or two refused defence calls; (2) elves and faeries ally by origin (race field `origin_allies`), wherever they live, never broken by refusal; (3) at a declaration the defender's allies are called, then the attacker's (rarely, only allies hostile to the enemy); an ally that joins opens a `war` row against the enemy and fights in its partner's battles with its levies near the battlefield (new kind `allied_battle` naming both sides' allies); allies take and pay nothing, the principals' peace decides, the allies' dead count in the war score, and a bled-out ally withdraws; calls are made only at a declaration (no chains); a realm in its shelter years is not attacked by allies either (P3's shelter rule kept); (4) a betrayal is a war declared on an ally; allies build strain at a quarter of the rate; the betrayed never re-ally with the betrayer; (5) a bloc is a realm with its direct allies; no alliance forms that puts either bloc above 500 per mille of the non-islet land, and a bloc above 700 sheds its smallest ally at the next step, so P5-00 8.3's 800 per mille / 1,000 years bound holds by construction; the coalition by fear of P3-06 5.1 reads bloc shares; a defender's allies deter declarations (30% of their force in the odds); (6) alliance events move race dispositions only through `RelationsSubsystem::credit` at fixed points with existing events (P5-03a audit A4); (7) trade is a symmetric `relation` row of kind `trade`, opened by a keyed draw in ticks and quiet steps between realms in reach whose disposition is at least −250, broken by war, cooling or loss of reach; its one effect is strength (5% of force per partner, up to three) plus a credit every 50 years; (8) wealth is left out: no rule needs a number; `civilization_census` is not written; (9) vassalage is deferred to a small stage after P5-06 Figures; (10) the tuning id is `history.alliances`, not P5-00 4.6's `economy`; (11) no schema change for parts A and B (relation kinds are text keys, kinds are appended); the report stays `v6` by P3-07 25.1's growth rule (a block `[alliances]` after `[peoples]`, lines appended to civilization blocks; joined `war` rows kept out of every war count so no line changes meaning); browser group `alliances` = 7; (12) the dwarves' mines and arms are a separable part C (site kind 3 `mine`, schema 11), recommended as the opening of P5-07 Mountain depths.
- Interim choice: as proposed. Open for Paul in the spec (24): battles shared or separate wars, spoils, the elf-faerie bond, betrayal and desertion, wealth and vassalage, part C now or in P5-07, the bloc bound by rule.
- Decision (Paul, 2026-11-24), on the spec's seven questions (P5-04 r2 24): (1) allies fight in the partner's battles (`allied_battle`), as recommended; (2) spoils, changed from the recommendation: "the ally should receive a share and if the other ally doesn't want to give it, it might sour the relationship" (r2 6.11: an ally that fought in a won war is owed a share of the tribute and plunder, never land, in proportion to its dead; the principal grants or withholds it by a keyed draw; a withheld share chills the peoples and leaves a grudge between the realms, and two in one term, or one that cools an alliance past breaking, end it as spurned); (3) elves and faeries start allied by origin, wherever they live, never broken by a refusal, faeries seldom sending armies, as recommended; (4) betrayal and desertion as recommended; (5) no wealth number, vassalage later (after figures), as recommended; (6) part C **now** (schema 11, generator 0.26.0), not with P5-07; (7) the bloc bound by rule (500 per mille to form, 700 to keep), as recommended. The lead's rulings of the same day: report format v7 (not v6 by the growth rule), browser group `alliances` = 7 with `ALL_GROUPS` 0xFF, tuning id `history.alliances`, P5-00 3.1 and 6.1 superseded on vassalage, `civilization_census` and `history.economy` (note in P5-00).
- Spec r3 (2026-11-24, spec writer): `p5-04-alliances-trade.md` brought to "as built and ruled", no design change: the lead's ruling A9 (no alliance or trade reopened in the step its row closed), `forgive` at every `alliance_formed` (the spec defect found in calibration), the calibrated values (with `border_friction` 520), the engineer's and the test writer's accepted readings, the mine glyph's cells, two reader messages, and the engineer's measured figures in 15.1 (validation re-measures).
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).
- Engineer's readings (implementation, 2026-11-24, `p5/04-impl`): (1) `ConflictSubsystem::join_war` takes the side code as an argument (`join_war(ctx, war, ally, side, event)`): the spec's form cannot tell the caller's side; (2) in an allied battle a side's dead go to its allies first (ascending id, floor of the force share), then the rest to the principal, the winners' side first (7.7 "in that order"); (3) a share of the spoils is owed only when the war's ending event is a `peace`, `war_won` or `civ_conquered` (the kinds 9.1's reader check accepts); a war ended by a side's `civ_ended` owes nothing; (4) calls to arms (`ally_joined_war`, `ally_refused`) are not summary candidates by themselves, only companions of their war (8.3); (5) alliance and trade lines print `<from>-<to>` with `<to>` the year of the closing event, or E when standing; the basis word `against a common enemy` is followed by ` against c<z>` as 10.2's form gives it; (6) `largest bloc: <bs> permille, ...`: the report text is ASCII (lint rule `non-ascii-literal`), so the per-mille sign is a word; (7) the fear reason reads the bloc shares of the step's start (the cache of 5); the bloc test of a formation reads them live; (8) reach (6.2) is a breadth-first search over the open borders from P(c) to the radius max(`ally_hops`, `trade_hops` + 1), equal to the smallest `PeoplesView::hops` within it; (9) the mine glyph (code 19) is the two diagonals of radius 2 with a head at each upper end, fill (60, 60, 60) with the halo, drawn 7 cells right of and 7 above the site's cell (one glyph cell), between ruins and standing settlements (rows dy = -3 to 3, columns dx = -3 to 3, F fill, H halo, . none: `HHHHHHH`, `HFFHFFH`, `HFFHFFH`, `HHHFHHH`, `HHFHFHH`, `HFHHHFH`, `HHH.HHH`; fill (60, 60, 60), halo the markers' halo (240, 240, 240)); (10) the `pass` value of an allied battle is checked only for not being negative (`HistoryView::load` reads no pass rows); (11) `alliances_years_median` is the lower median; (12) the relation checks of 9.1 are in `HistoryView::load`, which now reads table `relation`, after the checks of P5-03 16.4.
- Engineer's reading found in calibration (defect of the spec, for the lead): two realms that form an alliance kept the strain and claims they held on each other, so almost every betrayal (140 of 140 in the first sweep, 23% of ended alliances, 68 worlds) was a declaration on a claim older than the alliance, and `allied_strain_permille` could not move AL7. Reading taken: at an `alliance_formed` (origin included) conflict drops the pair's strain and claims in both directions, as a peace does (`ConflictSubsystem::forgive`, called from `open_alliance`); a betrayal then comes only from strain built while allied. Lead's ruling A9 is built (a pair whose alliance or trade closed in a step does not open one again in that step), and the test writer's readings A6, A10, A12 and A13.
- Calibration (engineer, 2026-11-24; 1024 defaults seeds 0 to 99, release; `--civs-per-race 4` seeds 0 to 29). Changed from the spec's starting values: `history.alliances` `ally_full_disposition` 300 -> **150** (defence calls were refused more often than answered, AL6), `defend_permille` 700 -> **1000**, `attack_permille` 200 -> **500**, `ally_wars_max` 2 -> **3** (AL5), `spoils_grant_permille` 450 -> **350**, `withheld_memory` 50 -> **100**, `withheld_grudge` 120 -> **400**, `withheld_to_break` 2 -> **1** (SP2: few shares are owed, so one kept share in a term ends the alliance at its renewal), `mine_permille` 20 -> **40**; `history.conflict` `allied_strain_permille` 250 -> **160** (AL7), `ally_deterrence_permille` 300 -> **50**, and `border_friction` 300 -> **520** (C1, the lead's last lever: with alliances and trade the wars fell from 25 to 21.5 at seeds 0 to 49 whatever deterrence, strength or memory did; without alliances and trade, `border_friction` 420 gave 25). Others as specified. Measured (default): formed median 14 (mean 14.4, every world at least 4), standing 9, across races 66%, elves and faeries allied in 100 of 100, wars with an ally 25.8% with 82% of joins in defence, refused 687 against joined 736, betrayal in 50 worlds and 14.5% of ended alliances, ended 525 (lapsed 82, broken 245, spurned 28, betrayed 76, with a realm 94; median length 294 years), bloc share median 368 and max 567 permille, never above 800, allied battles 1,585 of 7,622, shares granted 681 per mille of 119 owed (median 1 a world), spurned in 28 worlds (5.3% of ended), trade opened median 14.5 and standing 10, TR2 43%, a mine in 99 of 100 worlds (median 2 a world, the bottom of MC1's range: one mine per settlement and few dwarven towns of 200 on ore), arms sold in 85 of the 99, wars median 23 (mean 24.4), T16 1.44 per thousand, standing settlements median 83, population 208,364, 53% of turns into friendship, friendship at E median 4, summary median 577 (max 742). `civs4`: summary median 932 (max 1,070), wars median 88, formed median 61, bloc max 633. Timing `generate --seed 0 --map-size 1024`: 17.4 s against 15.5 to 18.9 s for 0.25.0 on the same machine.

### Schema 11: mine sites (P5-04 part C)

- Date: 2026-11-24
- Raised by: spec writer (P5-04 19.6), hard rule 7
- Design doc section: 5 ("Sites": mines; "Dwarves are great forgers"), 6 (`site`)
- Problem: dwarven mines are sites history acts on (P5-00 10.1) and need a site kind code, which is a code list change (P3-04 8.2).
- Proposal: only if part C of P5-04 is taken (in P5-04 or at the opening of P5-07): schema 10 → 11 with the generator of that merge; `site.kind` gains code 3 `mine` (founder civilization set, monster 0; endings 4 and 5 as outposts); no DDL statement changes and the empty world keeps 45 pages; readers refuse 10; event kinds `mine_opened` and `arms_sold` are appended.
- Interim choice: parts A and B only (no schema change); this entry waits for Paul's answer to P5-04 question 6.
- Decision (Paul, 2026-11-24): option C now. Schema 10 → 11 with generator 0.26.0 in the P5-04 merge, as proposed (event kinds `mine_opened` and `arms_sold` are 77 and 78 in P5-04 r2, after the spoils kinds; provisional until the merge order is fixed). P5-07 Mountain depths deepens the same mines and needs no second mine kind (P5-04 r2 6.14).
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### History: P5-03a r2, as built and calibrated

- Date: 2026-11-24
- Raised by: spec writer (`docs/specs/p5-03a-relations-followups.md` r2), from the build, the calibration, the lead's rulings and the audit on `p5/03a-int` (generator 0.25.0)
- Design doc section: 5 ("Race relations"; "Deep time"; "Waiting for phase P5"; "Monsters as actors")
- Problem: the readings of the entry above were taken with r1's estimated values and targets; calibration moved some values and some targets were restated against what a default world can give.
- Readings now in force: peace between neighbours as r1 proposed (goodwill after a hundred years without war, 60 a century, up to 300); peoples sealed in by closed borders meet by word within **five** borders after **150** years (r1: three and 300). `history.conflict`'s `border_friction` is **300** (was 200): warmer neighbours fought about three wars a world fewer, and friction, which adds the same drive to every pair in contact, gives them back most where peace took them; it is also the awakening quarrel's limit, which no newly awakened realm's pair reaches. A host named for its place gives a renaming no `{name}` (no more "'s Shadow"). Targets restated (1024 defaults, seeds 0 to 99, measured in brackets): every pair whose lands are joined by any chain of borders meets in at least 95 worlds (99); a race alone on its land mass is reported, not counted (24 pairs in 4 worlds), and no other race meets no one (0 worlds); turns a world at most 20 (16, median 3); at least 25% of turns into friendship (33%); at least 55% of turns before 5500 and 20% before 4500 (57%, 23%); friendship and hatred at E medians at least 3 (3 and 4); no end tally in more than 25 worlds (20); wars median 23 to 28 (25); repeated battles at most 2 per thousand (1.65); standing settlements median at least 81 (85) and population at E at least **205,000** (211,977; r1's 214,500 missed with no defect found: more captures than sacks); expulsions median at most 3, max at most 15 (2, 13); undead risings after 5500 at most 55% (48% of 190); summary lines median 550, max 689, `civs4` median 867.5, max 1,086, within the bounds.
- Interim choice: as built. Left for later: meeting across the sea; `word_since` 0 doubling as "unset" in year 0.
- Status: decided (Paul's answers of 2026-11-24 and the approval of P4). Merged into design.md sections 5 and 12 (2026-11-25).

### Paul's review of P4 Viewer v1 (2026-11-24)

- Section: 13 (phase P4); specs P4-04 section 16, P4-05 section 14, P4-06 section 14.
- Problem: the three viewer specs left eighteen choices open for Paul to judge in the running viewer (marker size by kind, one ring per event place, no markers without history, hidden refuges shown, markers on by default; the browser in a right-hand pane, follow on the filtered list, one level for list and block, highlight by dimming, the glyph changes, a click selects; quiet years at ten times the speed, playback of the browser's list, scrubbing pauses, the ticker over the map, the defaults, the two-row year bar, AVI recording).
- Decision (Paul, 2026-11-24, after using the viewer on seed 42 at generator 0.24.0): "the viewer works great, no concerns with it." The phase is approved and every interim choice stands as built. The lead's lean towards a ticker strip below the map is dropped. Recording on Windows remains untried.

### History depth: the rest of P5 after Paul's scope decision

- Date: 2026-11-24
- Raised by: lead (session of 2026-11-24; `docs/questions-for-paul.md` Q-P5-00-1), recorded by the spec writer with `docs/specs/p5-06-figures.md` r1
- Design doc section: 5 ("The plan for phase P5, history depth": twelve stages), 13 (the P5 row)
- Problem: P5-00 3.1 plans twelve stages; with P5-04's mines in, the lead proposed to keep figures, the pantheon and artifacts, defer roads and the mountain depths, and fold minimal casters into figures and cults into the pantheon.
- Decision (Paul, 2026-11-24): "take the recommendation except for mountain depths". The rest of P5 is: P5-06 Figures with a minimal form of casters folded in (towers and libraries, named books, rare blights; no spells); P5-07 Mountain depths, kept as a small stage on P5-04's mines; P5-08 Pantheon and interventions with cults folded in; P5-11 Artifacts. P5-05 Roads and improved passes go to P6. P5-09's spell invention (the `spell` table, `magic_schools`) and P5-10's factions (noble houses, bandit bands, orders) are deferred. P5-00 3.1 carries a note at each affected stage. The design doc's list of twelve stages (section 5) is out of date on these points; Paul brings it to the design conversation.
- Status: accepted

### History: figures, P5-06 (readings and scope)

- Date: 2026-11-24
- Raised by: spec writer (`docs/specs/p5-06-figures.md` r1)
- Design doc section: 5 ("Entities": figures; "Quiet intervals": ruling lines counted, long-lived figures persist; "Magic in history"; the tick loop item 3; "From history to play": tombs, an heir in exile), 6 (`figure`, `relation`)
- Problem: the design names figures (rulers, generals, heroes, outlaws), their ties and casters without rules or numbers; a default world has about 740 reigns, too many to name.
- Readings taken: (1) every realm has a ruling line of reigns drawn at their start (length about one `generation_years`, accession age and a temper from the race's `temper_weights`), advanced in T3 and, without ticking, in quiet steps (`draw_at`, a keyed draw at the reign's own start year); (2) rulers are named by deed: founders, the ruler under whom the realm declared war, broke faith, granted or kept spoils or fell, the rivals of a disputed succession, and the ruler at the end of the age (about 55 a world); the rest of the line is a count; (3) a succession crisis ends a reign; a split names the winner and the claimant (the new realm's founder), a failed claim may exile the claimant to the friendliest realm in reach; (4) generals named at declarations lead their war's battles (new kind `battle_led`, since a role cannot be added to a shipped battle kind) and may fall; (5) heroes rise after raids, hunt sooner and stronger, and slay (`monster_slain_by_hero`) or are slain (`hero_slain`); (6) minimal casters raise towers (site kind 4), write named books (table `book`) and rarely cause a blight; (7) effects bounded: tempers on strain (normalized per race), spoils and allied strain; a general's skill in the win chance only; a hero in hunts; a short reign in secession; (8) ruler names enter existing sentences (war declarations, betrayals, spoils, falls of realms) by a render form `{r:under}` that reads the `ruled` rows, not by new kinds; (9) epithets earned by deeds; (10) no birth is an event; (11) ties are `ruled`, `served`, `rival`, `parent` relation rows; deeds stay events; (12) report v8 with `[figures]` and a `rulers:` line per realm; browser group `figures` = 8.
- Interim choice: as proposed. Open for Paul in the spec (22): scope C, B or A; naming by deed or every reign of the active phases; regnal numbers; tempers by race; the last ruler of a conquered realm; epithets; births; the summary bound.
- Decision (Paul, 2026-11-24): "Option C, agree with all the recommendations except 3. I think humans and dwarves might have numbers some of the time the rest probably not, 6. If the deeds are substantial it can be more than two per world." So: scope C (minimal casters in this stage); rulers named by deed; tempers by race with each race's average kept; a conquered realm's last ruler falls with it; births are never events; default summary median bound 645. Changed: (3) a new human or dwarven ruler sometimes takes the name of an earlier recorded ruler of the same realm's line and bears a regnal number ("Balin II"; culture field `regnal_permille`, human 250, dwarven 200, the others 0; the first bearer never renumbered; a seceded realm begins its own line; column `figure.regnal`; P5-06 r2 6.14); (6) an epithet entry has an ordinary and a substantial threshold on a measured deed; the cap of two bearers per world holds for ordinary earnings only, a substantial deed gives the epithet however many bear it, held meaningful by the target that no epithet is borne by more than a tenth of a world's figures (P5-06 r2 6.10, FG11). The lead accepted readings (4), (6), (8), `draw_at`, outlaws deferred, report v8, group `figures` = 8 and tower glyph 20 the same day. Spec at r2.
- r3 (2026-11-25, spec writer; for the lead's review, no decision of Paul's reopened): the spec aligned with P5-04 as built at 0.26.0 (event kinds 79 to 92 final; 97 streams; `open_site` for kinds 3 and 4, P5-02's site loops testing kinds 1 and 2; a library's glyph to the upper left of its city, away from the mine's; one library per city; the cause-word kinds 10, 16, 31, 43, 45; figures and alliances stated point by point: rulers named only by `alliance_betrayed` and the two spoils kinds, generals only for a declaration's principals, no alliance rule for disputes or exiles), with Paul's two riders of 2026-11-24 (Q-RUINS-1, Q-P5-01-1): (1) no ruin fades: P3-05 8.6 removed, `ruin_fade_years` and `ghost_fade_years` removed, status 4 and kind 19 kept as defined but never written, the report's faded counts printed only when non-zero, and on the map ruins older than 1,500 years drawn as the faded marker behind the viewer's `Old ruins` switch (the lead's proposal); (2) a major calamity (a famine or plague that killed at least a tenth of its realm's people, by the census before it, or caused a settlement's ruin) is in the summary always, at most 8 a world, ranked first in its phase's calamity cap, inside the summary budget; measured on 0.26.0's stored worlds: 3 to 9 a default world (12 worlds), 21 to 29 a `civs4` world (8 worlds). Recalibration targets with them: a living monster at E in 85 of 100 default worlds, a lair on a former settlement in 65; undead in at least 9 of 30 `low` worlds and 6 of 10 at 2048, not more than half of them in the last 500 years; two undead rules for it (the slaughter threshold no longer raised below normal pressure; the population term scaled by the new `history.monsters.undead_regions_ref`, 64, so a 2048 world needs about what a 1024 world needs per region). T18's default bound 650 (645 for figures plus 5 for the riders).
- Engineer's readings (implementation, 2026-11-25; spec r3):
  1. The four two-word choices of 8.2 (`outcome`, `hosted`, `again`, `library`) are written in the spec as if the first word were for 0; the grammar's two-word choice gives its first word for 1 (P3-04 8.4). Shipped as `{outcome?, who broke away with the far lands|, who was driven out}`, `{hosted?went into exile with |fled into the wilds}`, `{again?again took|took}`, `{library?founded|raised}`, so that the sentences read as the spec's samples (a library is founded, a tower raised).
  2. `history.figures.epithets[].text` accepts an epithet or the slot `{slayer}` alone (4.4 types the text with the grammar `epithet`, which `{slayer}` does not match).
  3. The culture fields of 4.2 are appended inside the `naming` record, after `site_forms` (where `site_forms` is).
  4. In the cause maps of kinds 10, 16 and 31 `battle_led=war` and `blight=blight` follow `allied_battle=war` in that order; kinds 43 and 45 gain `battle_led=the slaughter`.
  5. `FigureView::Hero` gains `fall_permille` (the tuning `hero_fall_permille`, which the monsters' hunt applies, 7.7).
  6. `split_bonus_permille(civ)` (7.4) takes Y as the year of the figures' last step, their T3 of the year, which precedes peoples' T4.
  7. A crisis in the year of an accession whose reign is already named (by its founding, or by a deed read in T3): that ruler is the winner `ruler`; its `ruled` row is not opened again and its start event stays its record.
  8. 6.9's place of death by role: an exile at its host's capital region (its start event's region in the wilds or when the host has ended); a caster at its tower's region; any other figure at its realm's capital region while the realm stands, else at its start event's region; the settlement is the capital only for a ruler of a standing realm.
  9. A general who dies of age while serving leaves his side's slot empty but opens no vacancy (6.6 opens one only for a fall).
  10. L7 (`served` closed) also accepts `search_abandoned`: conflict's `war_end_event` of a war ended unfound (P3-06 r10 20.17).
  11. In Q4 an unnamed reign's next start is its planned end e, guarded below by the step's start Y (never needed: a reign's end lies at or after the step it is read in, unless a named ruler's death waited).
  12. Generals are appointed only in T3 (every `war_declared` is read there, being T2's).
  13. Peoples' Q3 is kept in `steps()` with no action (25.1 (a) leaves it to the engineer).
  14. F26 requires `skill` ≥ 1 while `skill_min` may be 0 (4.4): a tuning with `skill_min` 0 could write a world its readers refuse. Shipped 100; flagged for the spec (raise `skill_min`'s minimum to 1, or F26 to 0).
  15. The readers (report v8, browser, timeline, markers): `succession_disputed` and `exiled` enter the summary only as companions (of their crisis or secession; the exile also of its dispute); `fell_in_battle` is a companion of the war's last battle in the war frame and stays a candidate by itself; `[figures]` deeds count events naming the ruler at the event (`wars declared`, `won` = peaces and wins of its realm plus conquests, `realms conquered`), a general's battles by its general roles; figures of note are those with renown 1 or more; plurals by the existing rule (`1 war declared`, `1 reign`); a realm with no recorded ruler prints `rulers: 0 reigns, 0 recorded`; `rulers_by_deed` counts start events of 6.4 rule 3 only; `figure_age_median` is the lower median; a site with a settlement is a `library`; `figure_at`'s status 2 runs from the year of the figure's `exiled`; an open `served` row ends at E.
  16. Lead rulings G1 to G7 of 2026-11-25 as built (a hero slain in a T4 is no hero for the rest of that T4; L7 takes `search_abandoned`; a general dead of age leaves no vacancy; a skill is at least 1; a ruler named at a realm's end gets `ruled` opened and closed by that event; a split with `name_rulers` false still starts the new realm's reign 1; generals of a war closed by a principal's end stand down with that realm's ending event).
- Calibration (engineer, 2026-11-25; 100 default worlds at 1024, seeds 0 to 99, history replayed on cached geography and checked equal to `generate`): `history.figures` `temper_strain_permille` warlike 2000, peaceable 0 (from 1300, 700; FX2 needs the full spread: 1.41 and 1.44 on the two default sets, 1.24 at 1800/200), `temper_spoils_permille` grasping −400, just 400 (from ±200), `general_scale_permille` 850, `skill_min` 500, `skill_max` 800 (from 100, 300: FX1 49% at the starting values), `fall_loser_permille` 120, `fall_winner_permille` 25, `hero_hunt_permille` 20, `hero_might_permille` 1000; `history.monsters` `living_permille` 200, `overrun_people_ref` 3000, `undead_dead_permille` 28; monsters `rewake_ppm` dragon 700, giant 1000, ogre 2000, troll 1500, wyvern 2500, `lifespan_years` giant 4000, ogre 2000, troll 4000, wyvern 2000, undead 5000, `overrun_permille` 1000 (giant, ogre, troll, wyvern, undead), undead `wake_rate` 25000 and `max_alive` 5. Every other value as the spec's start. Not met: FG5's share of slayings by heroes (27.9% and 27.8%; the hero levers trade against M4a, M4b and M's slain bound, and `hero_scale_permille` is at its top); FG8's figures alive through a quiet step (20%, no lever); FG1's max (226 and 208 against 200, one world each); M4b on seeds 0 to 99 (63 against 65; 68 on 100 to 199). `epithet_substantial_max` not added: FG11 is met by the starting thresholds.
- Status: accepted

### Schema 12: figures and books (P5-06)

- Date: 2026-11-24
- Raised by: spec writer (P5-06 9.4), hard rule 7
- Design doc section: 5 (figures; "Magic in history": books), 6 (`figure`; `spellbook` later)
- Problem: figures need a table (design 6 `figure`), and minimal casters a site kind for towers and a stored name for each book.
- Proposal: schema 11 → 12 with the generator of the P5-06 merge (planned 0.27.0): table `figure` (design 6's columns plus epithet, race, culture, office year, start event, death event, place of death, status, reign number, temper, skill) and, with part C, table `book` (title, author, tower, year, event), appended after schema 11's last statement; `site.kind` gains code 4 `tower` (part C); entity type 6 comes into use; readers refuse version 11; the empty world grows by two pages (to be measured); event kinds 79 to 92 appended; relation kinds `ruled`, `served`, `rival`, `parent` (text keys).
- Interim choice: as proposed, with part C (question 1 of the spec). Without part C, `figure` only.
- Decision (Paul, 2026-11-24): scope C, so schema 12 holds `figure` and `book` and site kind 4 `tower`. With his decision on regnal numbers `figure` also gains the column `regnal` (after `reign_no`: 0 none, else 2 to 39, the bearer's rank among the recorded rulers of its civilization with the same name; P5-06 r2 9.1, 6.14). Everything else as proposed.
- r3 (2026-11-25): the schema text is unchanged; `settlement.status` code 4 `faded` stays valid for readers and fixtures but is no longer written from 0.27.0 (every ruin stays, P5-06 25.1), which `schema.md` notes at the `settlement` columns.
- Status: accepted

### Paul's answers of 2026-11-24 to the open questions

- Section: 13 (phase P5); `docs/questions-for-paul.md`, where each row has his words.
- Problem: 28 questions were open across the specs of P5-01, P5-02, P5-03, P5-03a, P5-04, P5-12 and P4-06, most of them rulings the lead had taken on a recommendation.
- Decision (Paul, 2026-11-24):
  - Scope of the rest of P5 (Q-P5-00-1): "take the recommendation except for mountain depths since we have the mines in this stage already." So: P5-06 figures with minimal casters, P5-07 mountain depths, P5-08 pantheon with cults, P5-11 artifacts; P5-05 roads to P6; P5-09 spell invention and P5-10 factions deferred.
  - P5-04's kept readings (a realm with an open mine is itself stronger; a share of spoils is counted in people; one withheld share can end an already cool alliance): agreed.
  - P5-03a: the three relaxed targets (population 205,000; 16 turns; 23% before 4500) accepted; peace alone can bring friendship, meeting by word, the undead threshold by population, milestones as a count, one expulsion per realm in 60 years, the summary bound by L(C): agreed. On peoples alone on a land mass: "down the road we need to deal with these situations. I think people disconnected like this could thrive and eventually build ships to come to the land but I don't know what stage we want to build that into." (open as Q-SEA-1.)
  - P5-03: realms read disposition, expulsions, flight for fear, the `civs4` bound of 1,150, one stage: agreed. Abandoned ruins: "I'd like these ruins to stay through till the end of simulation since we want to explore those in the later game." (Whether sacked ruins should also stay is open as Q-RUINS-1.) Lairs on former settlements, 62 and 66 worlds against 65: "Sounds fine." Whether relations move enough: "lets see what the critic says" (P5-03a's review).
  - P5-12: about one region in twelve renamed, the wider doubled-suffix rule, English forms only: agreed.
  - Calamities in large-world summaries (P5-01): "We should record these if the impact is significant." The lead takes it into the next stage that changes the report.
  - Weak names (`Thassie`, `fag` anywhere, dwarven `din`): "Leave them in."
  - Movie recording on Windows: not a concern for now; "we can come back and fix it if its broken."
  - Follow-ups (Paul, 2026-11-24, later the same day): "Agree with both proposals, roads and ships in P6." Contact by sea for peoples alone on a land mass is built with roads in one P6 stage; every ruin, sacked ones included, stays to the end of the history (scheduled with P5-06).
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### Paul's answers of 2026-11-25

- Section: 13 (phase P5); `docs/questions-for-paul.md` rows Q-P5-03a-M4 and Q-P5-04-8.
- Problem: two questions were left open by the merges of P5-03a and P5-04: the worlds with a living monster at the end and with a lair on a former settlement had fallen under their bounds (85 and 65 of 100), and calibration had made one withheld share of spoils end an alliance, against the reading Paul had agreed to.
- Decision (Paul, 2026-11-25):
  - Monsters and lairs: "Agree, we should recalibrate since the living monsters will be a major highlight of the game when players explore the land." The bounds stay at 85 and 65; P5-06 (spec r3, 25.3) tunes back to them.
  - Spoils: agreed with the recommendation. A first withheld share sours the alliance; a second, or one large kept share, ends it. To be built in the follow-up stage P5-04a, with the world critic's notes on P5-04.
  - The spoils target under that rule (Q-P5-04a-1, later the same day): "I'm good with the way that rule plays out, you can continue." SP2 is restated to a spurning in 10% to 35% of worlds; the P5-04a spec (r1, branch `p5/04a-spec`) is approved.
- Status: decided. Merged into design.md sections 5 and 12 (2026-11-25).

### The balance between the races at the end of history (Paul, 2026-11-25)

- Section: 5 (races), 13 (phases P5 and P6).
- Observation (Paul, in the viewer at 0.26.0 and the 0.27.0 preview): the elves are usually beaten down by the end, often to one region, and leave many ruins. Measured on 100 default worlds at 0.26.0, regions held at the end: goblins median 12 (mean 12.4), humans 3 (5.1), elves 2 (3.3), orcs 2 (3.4), faeries 2 (2.6), dwarves 2 (2.1); no race is ever wiped out.
- Decision (Paul, 2026-11-25): keep it as it is. "It will be interesting to see if dwarven weapons and the roads will make any difference in that."
- For later stages: no target on the spread between races. Validation of the stage that adds roads (P6) and of any change to arms reports this table again, against these figures, so the effect can be seen.
- Status: decided

### History: P5-04a relations and alliances follow-ups (readings)

- Section: 13 (phase P5); spec `docs/specs/p5-04a-relations-alliances-followups.md` r1 (generator 0.28.0, after P5-06; schema stays 12; report v9).
- Problem: the P5-04 and P5-03a reviews left alliances with refusals and betrayals that state no motive, a spurning that can follow a kept share by a century, 538 identical renewal lines in 16 worlds, a thaw worded as a decline, pairs that flip every few centuries, summary milestones that are a cap, and expulsions after a thousand years of subjection. Paul decided the spoils rule on 2026-11-25.
- Readings taken (the spec writer's; for the lead):
  - Spoils (Paul's rule): "large" is a share of at least 600 people or an ally that bore three tenths of its side's dead; a large or second kept share ends the alliance at once, in the same year, so cause and effect read together; a first sours it (memory, grudge, an even chance at the next renewal, a halved chance at the next call). SP2 is restated to 10% to 35% of worlds (question Q-P5-04a-1).
  - Refusals: the defence chance is a product of eight named factors and the smallest names the motive; weariness and a war of its own excuse a refusal (it does not count toward a break); a grasping ruler (P5-06) names the ruler. Attack refusals still write nothing.
  - Renewals: no event unless the pair fought together, shared spoils or changed its basis since; renewals fall on a fixed chain from the formation and `alliance_formed` carries `term`, so the report still counts them.
  - Dwarves' participation restated to 85%: sealed uplands are out of open-border reach; contact across closed borders comes with roads in P6.
  - Expulsions: a people held 800 years or more is expelled only within 150 years of a fresh turn into hatred; the elves' share of expulsions is history (they are the goblins' usual conquest), not a rule.
  - No schema change: value rows on seven kinds and a new code on kind 76's `reason` value, as P5-03a did.
- Status: proposed (r1, for the lead's approval).
### The design doc of 2026-11-25 read against the build (lead)

- Section: 5, 7, 9, 12, 13 (the changes of 2026-11-25: factions between P5 and P6, guilds, townspeople, rulers and their quest lines, style layers and site plans, land marked by history).
- Answer to the open question of section 12, "Rulers in the figures stage": yes. P5-06 (spec r3, generator 0.27.0, in validation) records a table `figure` and `ruled` relations between figures and realms, and at the end of history names the ruler of every living realm (`reigned_at_end`); two 1024 worlds checked (seeds 42 and 2026: 9 of 9 and 6 of 6 living realms have a ruler named at the end). One limit to know: a realm's reigns are counted, but a ruler becomes a recorded figure only by a deed (the founder, a ruler who declares a war, betrays an ally, shares or withholds spoils, is disputed, or reigns at the end), so a realm with 27 to 188 reigns has two or three recorded rulers (target FG2: median 3 to 8 per realm). The present ruler therefore has a founder and a few notable predecessors in the chronicle, not a full line. If quest lines need each ruler's immediate predecessor or family, that is a change to P5-06's naming rule, best taken in the factions stage or a follow-up.
- What the new sections ask of stages not yet specified:
  - Factions stage (after P5-11, before P6): tables for guilds and chapters, founding events citing a figure, spread along `trade` and `alliance` relations; goblin and orc counterparts of the company of arms and the college; thieves and assassins shared. It reads generals and casters of P5-06, so those need enough of both in every world (FG3 generals median 16, FG7 casters about 6 in a default world: enough).
  - P6: site plans (footprint, walls, gates, districts, roads, the ruler's seat as a landmark of the capital) stored in the world file; the four style layers need, per settlement and site, the founding race, the race shares, later holders, how it ended and the years, all of which the world file holds since schema 10.
  - Land marked by history needs a place and a year on every battle, sack, plague, famine, raid and renaming: all present. A battle has a region but no cell; if battlefields are to be placed on the ground, P6 must derive a cell for each (a keyed draw within the region near the goal), which is a derivation, not a change to history.
  - Per-race data for receptions (manner toward outsiders, the width of the individual spread) and the attack-on-sight window are runtime tuning; nothing in the generator.
- Nothing in the design changes of 2026-11-25 conflicts with what is built through 0.26.0 or with P5-06 and P5-04a as specified.
- Decision (Paul, 2026-11-25): keep the naming rule as it is for now. "Maybe the quest writer can create whatever backstory and family history is needed that fits within the history as written." So a ruler's predecessors and family beyond the recorded figures are written by the quest-line writer (design section 9) into the lore file, constrained by the world file: reign counts, the recorded rulers and their years, and the realm's events. The generator records no families.
- Status: decided. Merged into design.md sections 7, 9 and 12 (2026-11-25).

### P5-06 figures as validated: lead rulings on the missed targets (2026-11-25)

- Section: 5 (figures), 12 (living monsters as a highlight of play).
- Problem: validation of generator 0.27.0 (`docs/reviews/p5-06-figures-validation.md`) passed every build and comparison and found no defect in the stage, but measured narrow misses on targets of the spec, on default seeds 0 to 99 and 100 to 199: most figures in one world 226 and 208 (bound 200; medians 77 and 79 inside 60 to 120); monsters slain by heroes 27.9% and 27.8% (30% to 70%); figures alive through a quiet step 20.3% and 20.2% (at least 30%); the larger skill wins 55.7% and 54.3% (55% to 70%); the grasping-betrayal ratio 1.53 and 1.27 (at least 1.5); one world of 200 with the epithet `the Old` on more than a tenth of its figures; worlds with a lair on a former settlement 63 and 68 (Paul's bound 65).
- Ruling (lead): merge as measured. None of the misses makes a world read wrong (world critic: acceptable to merge, `docs/reviews/p5-06-figures-world-critic.md`), and the two targets Paul named are met or within sampling noise (a living monster at the end in 92 and 93 worlds against 85). The follow-up stage P5-04a, which changes world bytes anyway, takes them: raise the thresholds of `the Old` (the spec's 15.2 step 11; no per-world cap on substantial epithets is added, following Paul's "regardless of how many bear it"), retune the heroes' hunt and the quiet-step survival or restate those two bounds from what the worlds show, and take the world critic's F1 (towers never end; a new tower is founded on or beside a standing one) and F5 (the `[figures]` summary block lists only generals).
- Question for Paul (Q-P5-06-1 of the questions file): whether 63 and 68 worlds with a lair on a former settlement meets the bound of 65, stated as an average of two samples. Not blocking.
- Status: ruled by the lead; the lair bound is open with Paul.

### P5-04a spec r2: lead rulings on its questions L-1 to L-8 (2026-11-25)

- Section: 5 (figures, alliances), 12.
- Context: the spec of P5-04a was refreshed against P5-06 as built (r2) and carries P5-06's narrow misses and the world critic's notes. It puts eight questions to the lead and none to Paul.
- Rulings: L-1 a tower ending when its line of casters lapses is deferred (it needs a new ending code); a tower ends with its settlement or when its realm ends, by the existing codes. L-2 no schema version bump for tower endings: no table or column changes, the ending codes exist, and `schema.md` records that a site of kind `tower` may now carry them; the generator version bump covers the reader. L-3 `reign N` is dropped from the summary's ruler lines. L-4 monsters slain by heroes restated to at least 25%. L-5 figures alive through a quiet step restated to at least 15% overall, with 30% for elven and faerie figures as a reported figure only until first measured. L-6 the most figures in one world restated to 250. L-7 and L-8 retune as proposed (skill range 600 to 900; grasping allied strain 3000), within the guard targets.
- Why restate rather than tune (L-4 to L-6): the bounds were estimates set before any world had figures; the worlds read well at the measured values (world critic), and tuning toward them risks the monster targets Paul named, which now pass.
- Status: ruled by the lead.
### The bound on lairs in former settlements is an average of two samples (Paul, 2026-11-25)

- Section: 12 ("Living monsters are a highlight of play").
- Problem: the bound of at least 65 of 100 default worlds with a lair on a former settlement open at the end was measured at 63 (seeds 0 to 99) and 68 (seeds 100 to 199) at generator 0.27.0 (Q-P5-06-1).
- Decision (Paul, 2026-11-25): "Agreed, accept it as the average of the two samples". The bound is: at least 65 on the average of the two samples of 100 default worlds, neither sample below 60. The bound of 85 worlds with a living monster at the end is unchanged (92 and 93 measured).
- Status: decided. P5-04a holds both as guard targets.

### P5-04a as calibrated: lead rulings on the remaining misses (2026-11-26)

- Section: 5.
- Context: calibration (`docs/reviews/p5-04a-calibration.md`) brought the targets inside their bounds on both samples of 100 default worlds, with Paul's two monster bounds held (a living monster at the end in 94 and 93 worlds; a lair on a former settlement in 62 and 68, average 65), except for the items below.
- Rulings: AL7 (betrayals 16.8% and 16.3% of ended alliances against 15%; 23.1% before tuning) is accepted and restated to at most 18%. SP2 as a share of ended alliances (6.6% and 8.4% against 6%) is accepted as it trades against the share of large spoils; Paul's accepted form of SP2 (10% to 35% of worlds) is what validation checks. TW1 (towers ended 7% to 9% against 15%) is restated to at least 5%: the bound was an estimate and the caster-lapse ending is deferred (L-1). FG8 is measured as at 0.27.0 (at least 25 years of a quiet phase inside a life), bound at least 15%. `spoils_large_part_permille` stays at 401 (above the cap of 400, so the people threshold alone decides a large share); the spec records that. RR6 on seeds 100 to 199 (9 worlds against 5) and the turbulent set's refusals above joins are reported by validation and not tuned.
- Status: ruled by the lead.
### How often the deep takes a hold and a realm (Paul, 2026-11-26)

- Section: 5 (the mountain peoples), 12.
- Question (Q-P5-07-1): how often may a whole realm fall to a horror of the deep?
- Decision (Paul, 2026-11-26): "I agree that should be rare 8% sounds right, but an individual city/mine/delving could fall more often than that". A whole dwarven realm ends by the deep in at most 8% of dwarven realms; a single hold falls more often. The P5-07 spec's targets carry both: a hold lost in 15 to 40 of 100 default worlds (DP4), a waking in 25 to 55 (DP2), a realm ended in at most 8% of dwarven realms and at least once in 200 worlds (DP5).
- Status: decided.

### The deep: seals, the horrors, allies and other delvers (Paul, 2026-11-26)

- Section: 5 (the mountain peoples), 9 (quests), 12.
- Decisions (Paul, 2026-11-26, answers to Q-P5-07-2 to 4):
  - A sealed horror: "Agreed the PC may choose to go there and open it or may be told to go into the sealed place by a quest but otherwise it should stay sealed". In generated history a seal holds to the end; at runtime the player may open it by choice or be sent there by a quest. The record (the sealing event, the horror asleep, its lair under the hold) serves both.
  - The three horrors (Ymrach, Ysgarth, Zhakul): "Love it, sounds great". They ship as named.
  - Allies and the deep: "I think they might yes." An ally may answer a deep horror. The spec's r1 said no; r2 adds a rule.
  - Other delvers: "I was thinking that maybe other races that delve, like goblins might also run into these things but less frequently". Goblins delve and may wake a horror, less often than dwarves. The spec's r1 had dwarves only; r2 adds it.
- Work: P5-07's spec goes to r2 with the two additions before integration; the engine and calibration follow.
- Status: decided. For the design doc: section 5 (the deep is not the dwarves' alone; allies may come to a hold's aid against a horror) and section 9 (a sealed horror as a quest place).

### Schema 13: deep monsters (P5-07)

- Section: 5 (the mountain peoples), 12 (living monsters), hard rule 7.
- Problem: the deep horrors of the mountain depths need a `wake` value that the code list of schema 12 lacks.
- Proposal: schema 12 to 13 with generator 0.29.0. `monster_kind.wake` gains 3 `deep`. No table or column changes and the empty world is unchanged; readers refuse 12. A mine's depth is derived from its `delving_deepened` events, not stored in a `site.depth` column. No new `site.ending` or `settlement.ending` code: a fallen hold's mine ends with 4 and a lost hold has settlement ending 2, told apart by its ruin event (`hold_lost`).
- Status: approved by the lead with the spec (r1, 2026-11-26).

### History: P5-07 mountain depths (readings and lead rulings, 2026-11-26)

- Section: 5, 12.
- Spec `docs/specs/p5-07-mountain-depths.md` r1 is approved by the lead; Paul's four questions (Q-P5-07-1 to 4 of the questions file) are not blocking and the build carries the recommendations: a whole realm falls to the deep rarely (at most 8% of dwarven realms, at least one fall in 200 worlds); a seal holds to the end of history and the record is enough for the runtime to let the player break it; the three horrors ship as Ymrach, Ysgarth and Zhakul (a rename is data only while their ids sort after `wyvern`); allies do not answer a deep horror.
- Lead rulings on L-1 to L-7, all as the spec recommends: schema 13 for the one code; deep kinds stand outside the world cap and the one-lair-per-region test at a waking; the forge's depth adds 15 per level to conflict's force, set to 0 if the wars median or the allied-wars share move out of bounds; audit A1 of P5-04a is fixed by a credit that changes memory without a contribution; `settlement.ending` 2 for a lost hold; the `tagged` segment for `allies:` lines is taken if the viewer needs only the new kind; a deep flight without a sack event is accepted and P3-06's invariant 3 and the conflict reference widen.
- Guard: the dwarves' median of regions held at the end (2 at 0.28.0) and standing settlements (82 on seeds 0 to 99 against the bound of 81) must not fall; calibration lowers the fall rates before any other target is traded.
- Status: ruled by the lead.

### A realm's fall to the deep stays rare; 8% is a ceiling (Paul, 2026-11-26)

Status: decided. Q-P5-07-5. As calibrated for P5-07, single holds fall in about 20 of 100 default worlds (at most four in one world), and a whole dwarven realm ended in 1 of 200 worlds (about 0.3% of dwarven realms), against the bound "at most 8% of dwarven realms, at least one fall in 200 worlds". Asked whether 8% was a ceiling or a rate to reach, Paul took the recommendation: "Ok I take the recommendation on the 8%". The build stays as calibrated: a lost realm is a rare legend, lost holds are common. No retune is planned; the lower bound (at least one fall in 200 worlds) stays a target for later recalibrations.

### P5-07 spec r2 and as calibrated: lead rulings L-8 to L-12 and on the misses (2026-11-26)

Status: decided by the lead. Spec r2 (allies' aid at the gate and goblin deep warrens, after Paul's answer to Q-P5-07-4) put questions L-8 to L-12 to the lead; all were approved as the spec recommended (aid is never a war and leaves no event or grudge for a realm that stays away; a warren's depth sits on the settlement by events, with no site, forge or arms; kinds 94 and 96 are reused for warrens; one live warren per realm; goblins wake the deep at a fifth of the dwarves' rate). Rulings at integration: "one live warren" means a realm starts no new warren while it holds a live one (a warren lost and won back may leave two); `delving_permille` is the last field of the race record and absent means 0; the aid's hop count and the warren's age clock stand as built. Accepted misses: the goblins' mean regions (12.82 and 12.86 against 0.28.0's 12.1 and 12.6 plus 0.2; the median is 12 and the warren values do not move it); five holds lost in one world under high monster pressure (bound 4, met on both default samples).

### Schema 14: the pantheon and cults (P5-08)

- Section: 5 (gods, factions, sites), 6 (`god`, `faction`), hard rule 7.
- Problem: the rest of the pantheon needs a domain and a title per god, cults need a table, and shrines, temples, sanctums, champions and prophets need codes that schema 13 lacks.
- Proposal: schema 13 to 14 with generator 0.30.0 (`docs/specs/p5-08-pantheon-cults.md` 9). `god` gains `domain`, `title` and `race` (its statement replaced in place; creators keep ids 1 to n and their names, the nine pantheon gods follow). New table `faction` after `book` (cults are kind 1; the factions stage appends its kinds), with design 6's `civ_id` as `civ` (the founding realm), plus god, founder, seat, start and end years and events, ending and status. `site.kind` gains 5 shrine, 6 temple, 7 sanctum; `site.ending` gains 7 abandoned and 8 suppressed (towers may end with 7); `figure.role` gains 6 champion and 7 prophet; entity type 7 `faction` comes into use; relation kinds `cult_in` and `faith_of`. Readers refuse 13. The empty world gains one root page.
- Status: proposed with the spec (r1, 2026-11-27); the lead approves with the spec.

### History: P5-08 pantheon, interventions and cults (readings, 2026-11-27)

- Section: 2 (scope), 5, 6, 9, 14.
- **Mortal religions and temples.** Design 2's scope table defers "Mortal religions and temples", while the P5 plan takes cults with their sanctums, design 5 lists shrines among sites, design 9 names cult sanctums as a dungeon origin and an NPC schedule has a temple block. Reading: history records cults, temples, shrines and sanctums as entities and places (this stage); a religion as a system of play (priesthoods, services, blessings in play) stays deferred. Proposed wording for design 2: "Deferred: religion in play (priesthoods, services, divine favour during play); history records cults and their temples."
- **Factions across realms.** Design 5 says factions live "inside or across civilizations", design 6 gives `faction` a single `civ_id`. Reading: `civ` is the founding realm; presence in other realms is by relation rows (`cult_in`), as guild chapters may be later.
- **Who the gods watch.** Design 5 says gods "keep acting on the world" and that acts have "causes and consequences" but not why a god acts. Reading: each god keeps a regard for each realm built from deeds its domain cares about (a data table per god, like the renaming rules), never favours a realm of the opposed camp, and acts when the regard is strong; each act cites the deeds that moved it.
- **The five kinds and their effects.** Bless (plenty or valour for some decades), curse (pestilence, withering or defeat), raise a champion (a figure who serves as the realm's hero and general), send a monster (a wild or undead kind with a lair near the realm), mark a site (a shrine: sacred ground makes a settlement thrive and draws a cult's seat; profane ground is shunned by settlers for centuries).
- **Gods in the flare-up rule.** A god whose regard is strong in a quiet age can trigger a flare-up (design 5: "a god acts"), as a monster's waking does; it forces no war.
- **The divine script** stays refused through P5 (design 5); the stage fixes the intervention kinds, the engine's validation and a source/applier split so a script source can replace the seeded one later. The refusal text becomes "divine scripts are not supported yet".
- **Exit check.** Every god camp already takes part in an event (the creators' awakenings); the stage adds a target that a god of each camp acts in at least 80 of 100 default worlds.
- Questions Q-P5-08-1 to 5 (pantheon shape, rate of acts, hidden cults, cults across camps, divine script) and lead questions L-1 to L-12 are in the spec, section 21.
- Status: proposed with the spec (r1).

### P5-08 spec r1: lead rulings on its questions L-1 to L-12 (2026-11-27)

Status: decided by the lead. All twelve are approved as the spec recommends (`docs/specs/p5-08-pantheon-cults.md` 21): one schema bump to 14 for the `god` columns, the table `faction`, the site kinds 5 to 7, the site endings 7 and 8, the figure roles 6 and 7 and entity type 7 (L-1); cults as `faction` rows of kind 1 (L-2); the source and applier split of the interventions (L-3); sent monsters outside the world cap (L-4); the deep's stir in quiet steps, to be dropped if its target cannot be met without breaking DP2 (L-5); one live cult per god (L-6); the tower lapse with `tower_abandoned` and `tower_taken_up` (L-7); aid events written after the outcome (L-8); `renew_written_max` 3 (L-9); event kinds 100 to 110 (L-10); a prophet as founder when no recorded figure fits (L-11); pestilence on the capital's region and acts without disposition effects (L-12). Paul's questions Q-P5-08-1 to 5 are in the questions file; the build follows the recommendations meanwhile.
### The pantheon, its acts and cults: Paul's answers to Q-P5-08-1 to 5 (2026-11-27)

Status: decided. Paul: "I accept the recommendation on all five questions". So: (1) besides the six creator gods the pantheon has nine more, three per camp (good: harvest, oaths, lore; neutral: craft, wild, war; evil: war, death, ruin), each with a title and a name drawn per world; (2) gods act about 10 to 25 times in a default world, 2.5 times as often with `--divine-activity meddling` and under a third as often with `distant`; (3) a cult put down in its last realm may hide at a sanctum in the wild, lasts to the present day and does not re-emerge in history, so the player can find it; (4) a people may take up the cult of a god of the opposed camp, rarely (a tenth of the rate within a camp), and such cults are the ones rulers usually put down; (5) `--divine-script` stays refused in P5; the stage builds the seam a script will plug into. For the design conversation: design 2 defers "mortal religions and temples" while design 5 and 9 have shrines and cult sanctums, and design 6 gives `faction` one `civ_id` while design 5 lets factions span civilizations (readings in the P5-08 spec's proposals entries).

### The 3D heightmap preview starts early, in a second session (Paul, 2026-11-27)

Status: for the design conversation; no design change is needed to start. Design section 13 puts the "3D heightmap preview in the viewer" in P6, after P4 and P5, and section 11 lists it under "Later". Paul starts it now on a second machine, in parallel with P5, in its own Claude Code session (`docs/handoff-3d-terrain-viewer.md`: branches `v3d/*`, only `gdext/`, `game/` and `extern/`, reading the world file). The design may want to record: (1) that the preview is its own track beside P5 and P6 instead of a P6 item; (2) whether it is only a preview inside the viewer or already the fly-across test of section 7 that confirms Terrain3D (milestone 2), which decides how much of chunk upsampling, river carving and streaming its first stage takes on; (3) that Terrain3D is vendored in `extern/` as a second GDExtension, which section 10's layout does not yet show. Paul on (2), 2026-11-27: "Plain preview first": the first stage is a fly-over of the elevation and biome layers; the section 7 test is a later stage.

### P5-08 as calibrated: lead rulings on champions and on the misses (2026-11-27)

Status: decided by the lead. Calibration found that 29 to 31% of divine champions ever fought (target PN5: 50%), with no data lever. Rulings, now in the engine and the spec (6.3, 7.5): a god raises a champion only for a realm with an open war or a monster its hero could hunt; a champion raised in an open war whose side has no general takes command at once, and one whose general lives takes the post when that general dies; a champion hunts ahead of the realm's hero. Measured after recalibration on seeds 0 to 99 and 100 to 199: 71.2% and 72.3% fight. On the misses: CU6 (prophets among cult founders, 61.0% and 70.7%) is restated to at most 70% pooled over the two samples (66%), since a prophet is a fitting founder where a realm has no caster or recorded ruler; DP2 on seeds 100 to 199 (57 worlds with a waking, bound 55) is accepted as an average of the two samples (53.5); the goblins' region median of 14 on seeds 100 to 199 (bound 12; 12 on seeds 0 to 99) goes to validation as a reported guard.

### P5-08 as validated: lead rulings on integration, audit and the world critic (2026-11-28)

Status: decided by the lead. Integration defects: the divine growth factor applies to the growth term before the capacity cap (engine fixed); a creator god's cult spreads by camp, as any god's (the engine stood, spec 6.8 amended, in line with Paul's answer that cross-camp cults are rare); the pantheon has a finishing step in the final year that closes the cults of realms ended that year; a cult founded in a step spreads, is adopted or suppressed only from the next step; both history readers use one problem function. Readings P-R22 to P-R29 of the integration notes stand as built (P-R29: a ruler is not named from a deed once the realm has ended). Audit: A1 (in a quiet step divine growth uses the step's first year) is accepted as the reading of 7.1. Validation: goblin regions median 14 on seeds 100 to 199 against the guard of 12, no realm ended by the deep in 200 worlds against the floor of 1 in 200, and the option-set overshoots are reported and carried, not tuned. World critic: F1 (acts without echo) was checked against the cause table and is narrower than stated (see the lead note in the review); F1 to F10 are follow-ups for the next change that alters world bytes, the marker size (F10) for the viewer.

### Schema 15: artifacts (P5-11)

- Date: 2026-11-28
- Raised by: spec writer (P5-11)
- Design doc section: 5 (artifacts), 6 (tables), hard rule 7
- Problem: artifacts need a row each, a kind, a maker and a chain of holders and places; design 6 lists no artifact table, and P5-00 6.1 plans `artifact` and `artifact_holding` with entity type 10.
- Proposal: schema 14 to 15 with generator 0.31.0 (`docs/specs/p5-11-artifacts.md` 9). New tables after `faction` (40 tables): `artifact_kind` (an echo of the data kind `artifact`, as `monster_kind`: key, title, noun, class, battle, hunt and claim values), `artifact` (name, kind, home realm, maker kind, maker figure or god, maker realm and site, made year and event, occasion event, deep metal, status at the end) and `artifact_holding` (artifact, seq, from and to years, state kept, borne, hoarded, lost, buried or enshrined, holder type and id, the place for fixed-place states, opening and closing events; WITHOUT ROWID). `figure.role` gains 8 smith; entity type 10 `artifact` comes into use; event kinds 111 to 116. Readers refuse 14. For design 6: add `artifact` and `artifact_holding` to the table list.
- Interim choice: the spec's text; the lead approves with the spec.
- Status: open

### History: P5-11 artifacts (readings)

- Date: 2026-11-28
- Raised by: spec writer (P5-11)
- Design doc section: 2 (scope: "artifacts with lineages" deferred), 5 (artifacts, dwarves as forgers), 9 (ruler quest lines)
- Problem: design 5 says artifacts are "made in response to conflicts" with "a maker, an occasion and a chain of holders and places", but not who the makers are, which events count as occasions, how artifacts move, whether they can be destroyed or what they do; design 2 defers "artifacts with lineages" while design 5 asks for a chain of holders.
- Proposal (readings taken by the spec): (1) occasions are data (event kind and role): wars declared, sacks, conquests, disputed thrones, a hunt begun, a town overrun, a horror woken in the deep, and two acts of the gods (a champion raised, a cult founded), which read as conflict in the wide sense; (2) makers are named smiths (a new figure role) at a forge, preferably a dwarven hold with a deep mine, which forges also for allies and trade partners; casters at their towers; gods for their champions and temples; (3) a chain of holdings with six states, moved by the log's events (falls in battle, sacks, conquests, a hero slain, a monster slain, deaths and burials, a won war, a cult's flight), never destroyed, and lost things stay lost in history for the player to find; (4) small effects: a general's arms in the win chance, a hero's in the hunt, a home realm's strain toward the holder of its regalia or relic with the declaration citing the loss, a hunt motive against a hoarding monster; (5) design 2's "artifacts with lineages" is read as deferring lineages in play (inheritance rules, artifacts in the player's hands with their history acted on), not the history's record of holders.
- Interim choice: as the spec; Paul's questions Q-P5-11-1 to 7 are in its section 21 with recommendations, and the build follows them meanwhile.
- Status: open

### P5-11 spec r1: lead rulings on its questions L-1 to L-11 (2026-11-28)

Status: decided by the lead. All eleven are approved as the spec recommends: one schema bump to 15 (tables `artifact_kind`, `artifact`, `artifact_holding`, figure role 8 smith, entity type 10); the echo table `artifact_kind`; holdings of a moving holder carry no place; routine moves write no event and cite the triggering event in the holding; the artifacts subsystem runs last, in T3, T4, T6 and Q4; a general's artifacts act on the win chance only; a declaration of war cites the claim's event; the seat snapshot for capital moves within a step; the P5-08 follow-ups taken are the battle that cites a blessing or curse in force (critic F1) and the cool-down on a cult spreading back into a realm that suppressed it (F2), with the one-word name fix (F5), the rest left; event kinds 111 to 116; `raise_maker` beside `raise_divine`. Paul's questions Q-P5-11-1 to 7 are in `docs/questions-for-paul.md`; the build follows the recommendations meanwhile.

### P5-11 as built and calibrated: lead rulings (2026-11-28)

Status: decided by the lead. On the engineers' and the test writer's readings: a forge realm is one with an open mine at any depth (spec invariant 3; the formula `forge_depth >= 1` in 6.4 is corrected to that); `artifact.occasion_event` is the occasion and the reader checks that it is a cause of the making, not the first cause (a deep artifact also cites the older deepening); an artifact event that names a settlement takes that settlement's region; the report stat `cult_returns_barred` is dropped, since the world file cannot give it exactly; `wars_citing_artifacts` is defined from the holdings; region tags print as `rg<id>`; an artifact's marker is drawn one glyph cell above a settlement at the same place. On calibration: casters made 1% of artifacts with the spec's starting rows, so the occasions `tower_founded` and `book_written` were added for staffs (data); AR8 (most figures in a world, 250) is restated to 320, since each smith is a figure (263 and 301 measured; Paul's question Q-P5-11-4 on smiths is open and may change this); CU6 keeps P5-08's restated bound of 70% pooled; the drift in DP2, DP4 and FU5 on one sample goes to validation as measured.

### Artifacts: Paul's answers to Q-P5-11-1 to 7 (2026-11-28)

- Date: 2026-11-28
- Raised by: spec writer (P5-11 r2), recording Paul's answers
- Design doc section: 5 (artifacts), 9 (quest lines)
- Answers, in Paul's words: Q-P5-11-1 (how many artifacts): "8-20 sounds reasonable". Q-P5-11-2 (destroyed in history): "I'd say they are magical so very difficult to destroy but maybe that could be a quest line for later (like such and such item needs to be unmade to save a town/city)". Q-P5-11-3 (evil artifacts corrupt): "Actually, I really like that as a plot point, yes an evil relic corrupting a bearer would be great." Q-P5-11-4 (named smiths): "Agree, yes". Q-P5-11-5 (the fifteen kinds): "Agree". Q-P5-11-6 (lost things stay lost): "Yes". Q-P5-11-7 (regalia as a grievance): "yes".
- The reversal (Q-P5-11-3; the spec had recommended no corruption): `docs/specs/p5-11-artifacts.md` r2 6.11 adds the rule. An artifact given by a god of the evil camp and kept in a realm's treasury is tested every 25 years of its keeping, and may turn the reigning ruler's temper to warlike or grasping (event `artifact_corrupted`, kind 117) until the reign ends or the artifact leaves the realm; the corrupted ruler's wars cite it, and each new ruler faces it anew. The lead reads "a bearer" as the holder through the realm that keeps it (spec L-12), since relics are never borne.
- For the design conversation: (1) unmaking an artifact is a quest-line candidate for the game (design 9's quest lines), as Paul suggests; history never destroys one, so every artifact, the corrupting ones first, lies somewhere at the present day with its chain of holders as its case. (2) Corrupting relics are a plot point the game can build on: a court under a shadow at the present day, a relic that has turned a line of rulers, a player who carries it off and so lifts the corruption by the same rule history used. Design 5 could say that evil artifacts corrupt the rulers who keep them.
- Interim choice: as the spec r2; schema 15 unchanged (no column; kind 117 is a catalogue row).
- Status: decided by Paul (answers); the rule's form awaits the lead's approval of spec r2

### Artifacts: corruption also takes a bearer (Paul, 2026-11-28)

- Date: 2026-11-28
- Raised by: spec writer (P5-11 r3), recording Paul's decision
- Design doc section: 5 (artifacts), 6 (figures)
- Decision, in Paul's words: "Actually, I like the idea that it could also corrupt a hero or a general that bears the artifact". This supersedes the spec's lead question L-12 (r2: a bearer is not exposed) for generals and heroes; the ruler rule of r2 stands.
- The rule (`docs/specs/p5-11-artifacts.md` r3 6.12): a general or hero who bears arms or armour given by an evil god is tested every 10 years of bearing and may be corrupted once in its life (event `bearer_corrupted`, kind 118). A corrupted general puts cities to the sword (his side's siege falls are sacked more often, and each such sack cites him; epithet `the Butcher`); a corrupted hero forsakes the realm for the wilds (an outlaw who hunts no more and dies in exile; epithet `the Forsworn`). The god's own champion is immune: the corruption takes those who inherit or take the gift after it, by the existing moves (the next general takes up a kept arm), and a newly risen hero now takes up a kept evil arm, so the gift keeps finding hands. When a bearer dies, the artifact moves by the existing rules: buried with him, or back to the realm's treasury, where it can turn the next ruler.
- For the design conversation: an outlaw hero alive at the present day with a dark blade, and the graves and treasuries such blades come to, are quest hooks; design 6 could note that figures can be corrupted by what they carry.
- Interim choice: as the spec r3 (schema 15 unchanged; kind 118 is a catalogue row; reader check F28 allows an outlawed hero in exile).
- Status: decided by Paul (the rule's intent); its form awaits the lead's approval of spec r3

### Artifacts: the dark gift and enshrined relics, so that corruption has cases (2026-11-28)

- Date: 2026-11-28
- Raised by: spec writer (P5-11 r4), on the lead's direction after the engineer's measurement
- Design doc section: 5 (artifacts, gods)
- Problem: built as r2, the corruption rule had almost nothing to act on: on 40 default worlds 5 of 41 god-given artifacts were evil, only 2 worlds ever kept one (the rest lay enshrined at a temple, which corrupted no one), and no ruler was corrupted. Raising the chance could not help; the bearer rule of r3 drew on the same pool.
- Proposal (`docs/specs/p5-11-artifacts.md` r4 4.4a, 6.13): (1) the dark gift: when an evil god blesses a realm, or a realm takes an evil god's cult as its faith, the god may give a treasure (arms, armour or regalia kept in the ruler's hall; a relic for the faith's temple), told in the chronicle as "In answer to a dark blessing, <god> bestowed …"; two data rows and an optional camp filter on occasions, so good gods' blessings bring nothing. (2) An evil relic enshrined at a temple of its god's cult turns the rulers of every realm whose faith that cult is, by the same periods, draw and event as a kept one. Targets: evil artifacts in at least 50 of 100 worlds, an exposed ruler in at least 35, corrupted rulers in 20 to 60; the number of artifacts a world (8 to 20) and the smiths' majority kept.
- For the design conversation: design 5 could say that the evil gods give dark gifts and that a faith's relic can corrupt the rulers who keep that faith.
- Interim choice: as the spec r4; schema 15 unchanged, no new stream or event kind.
- Status: open (lead approval of spec r4)

### P5-11 spec r2: lead rulings L-12 to L-17 on corruption by evil relics (2026-11-28)

Status: decided by the lead. All six are approved as the spec recommends. In particular L-12: only the ruler of a realm that keeps an evil artifact at its seat is exposed, since relics are never borne (Paul's "a bearer" is read as the one who holds it); L-13: if fewer than 25 of 100 default worlds have a kept evil artifact, target CR1 is judged as 70% of the worlds that have one.

### P5-11 spec r3: lead rulings L-18 to L-23 on corrupted bearers (2026-11-28)

Status: decided by the lead; all six approved as the spec recommends. A god's own champion is immune and corruption takes the later bearers of the gift (L-18); the new move M15 lets a newly risen hero take up a kept evil arm, so the rule has cases (L-19); the bearer draw has its own stream; a corrupted general's sieges end in a sack more often and a corrupted hero turns outlaw; the event is a kind of its own, 118 `bearer_corrupted` (L-23). Paul is told the choices and may change them.

### P5-11 spec r4: lead rulings L-24 to L-27 (2026-11-28)

Status: decided by the lead; all four approved as the spec recommends: the optional occasion field `god_camp` and the two data rows of the dark gift (an evil god's blessing, an evil god's cult taken as a faith); the faith reading of the enshrined relic (L-25: an evil relic enshrined at an open temple of its god's cult exposes the ruler of every realm whose faith is that cult); the keys of the faith draws on stream 128; the restated targets. The widening is the lead's direction after the ruler rule never fired in 40 worlds; Paul was told and may scale it back.

### Artifacts: corrupted bearers made common, and the cursed blade's line stays (Paul, 2026-11-28)

Status: decided. After the first numbers (a corrupted general or hero in 18 and 8 of 100 worlds) Paul asked to "make this more common". Data now gives a dark gift with every curse and mark of an evil god, weighted to arms and armour, and a bearer faces a draw of 450 per mille every 10 years: a corrupted general or hero in 41 and 52 of 100 worlds, sacks citing one in 13 and 8. One realm's blade can turn a line of generals (up to 12 corrupted bearers in a world); offered a cap rule, Paul: "Leave it, that makes a good story". Lead rulings with it: the two extra evil occasion rows (`divine_curse`, `divine_mark`) stay; bounds restated to what is built: corrupted bearers in 25 to 55 worlds with at most 12 in one, corrupted rulers at most 12 in one world, corrupted heroes at least 10 per 100 worlds, artifacts changing hands at least 26%; repeated battles (T16: 3.03 per thousand on seeds 0 to 99) go to validation as measured.
### Terrain3D is pinned with Godot and godot-cpp as three versions (Paul, 2026-11-27)

Status: decided for the build; for the design conversation to record. Found by stage V3D-01 (`docs/specs/v3d-01-terrain-preview.md`). Terrain3D v1.1.0-stable builds against a commit of godot-cpp's master branch, not a godot-cpp release, so design section 7's rule ("Godot is pinned to the newest stable version that Terrain3D supports") does not settle which godot-cpp its source compiles with: against the vendored godot-cpp 10.0.0 it failed with 16 mechanical errors (renamed constants `Math_PI` and `Math_TAU`, `is_power_of_2` and `closest_power_of_2` only in `godot::Math`, an explicit `Vector2i` to `String` conversion). Paul's decisions: (1) godot-cpp stays at 10.0.0; Terrain3D is built from vendored source (`extern/terrain3d/`) by our CMake through a forced-include compatibility header (`extern/terrain3d-compat/terrain3d_compat.hpp`) and one edited vendored line, listed in `extern/README.md` and kept as a patch file; (2) the pin is three versions, Godot, godot-cpp and Terrain3D, changed together: a change to any of them means Terrain3D is rebuilt and the header and patch re-checked; (3) the limit: if an update needs more than 8 edited vendored lines, or any edit that changes behaviour, the build switches to the release's prebuilt libraries, fetched once into the tools folder with pinned digests like the Godot editor, not to a second godot-cpp; (4) the two `gdext` CI jobs build Terrain3D and are the guard. Confirmed on Windows: CI run 46087708271 on `v3d/01-terrain` (2026-11-27) passed `gdext-linux` and `gdext-windows`, so MSVC compiles Terrain3D through the header. The design may want to state the three-version pin in sections 7 and 10. Friction recorded with it, no design change asked: a second GDExtension is reachable from ours only through ClassDB with method and property names as text, so a renamed method is found at run time (the terrain check covers the calls in use); godot-cpp's `String + const char*` is ambiguous on a `const String`; Godot's rendering info reports 0 MB of video memory with the NVIDIA Vulkan driver, so the bench line's video memory is not measured there.

### 3D terrain track: Paul's review of 2026-11-28 (small-scale ruggedness, real textures, towns, the VR target)

Status: for the design conversation; recorded by the 3D viewer session after Paul flew stages V3D-01 to V3D-05 (`docs/specs/v3d-0*.md`). (1) Ruggedness: from a distance the world looks appropriately rough, but at human level everything is too smooth. Paul wants the terrain more rugged at small scales: some biomes more than others, more rugged the closer to the mountains, the mountains quite rugged, with boulders around mountain areas (as meshes or approximated by rugged ground, the implementer's call); towns, roads and paths flatten the terrain in their areas. This is design section 7's "chunk heightmaps upsample the 16 m elevation layer and add seeded detail noise"; the design may want to record the per-biome and near-mountain amplitude and the flattening by towns, roads and paths. (2) Textures: the generated placeholder textures are "distractingly generic" and the rock banding of V3D-04 "pretty artificial"; Paul thinks it is time to use open-source textures. He names, as candidates to look at and not yet checked, Skyrim Special Edition mods: Enhanced Vanilla Landscapes, Seasonal Landscapes and Seasonal Landscapes - Unfrozen (said to be CC BY-SA 4.0, with Nexus permission fields that contradict it), WOODLAND - Flora Overhaul (said to allow unrestricted reuse of its original tree and shrub models, low polygon counts), Trees of Iduna (attribution, Nexus-only, noncommercial) and Cathedral Landscapes (copyleft-style on original assets, some third-party restrictions). The 3D session's cautions, to be settled before any asset is vendored: a mod's textures may derive from the game's own copyrighted assets, which its author cannot relicense; Nexus-only or noncommercial terms rule out a public repository; CC BY-SA is share-alike and needs attribution records beside the MIT code; CC0 libraries (ambientCG, Poly Haven, Quaternius) avoid all three and are the session's recommended first source. Design section 1 has greybox art carrying the project until each generator is good enough; the design may want to say when and from which sources real art enters, and where it lives given the repository's size and Paul's Dropbox checkout. (3) Towns: a village partly clears the trees inside it, with fewer trees around it; nothing is built in water; towns should follow the terrain, with homes along roads that run straight or weave with the ground. Paul: wait for P6's site plans (design section 7) rather than build a viewer-side layout. (4) The fly-across test stays at 90 Hz for VR (Paul: "90 is better for VR, lets aim for that"); the preview holds the display's 60 on a flat screen at V3D-05.

### Artifacts: Paul's answers of 2026-11-28 in brief (the full entry is on the P5-11 branch)

Status: decided. Q-P5-11-1: "8-20 sounds reasonable". Q-P5-11-2: never destroyed in history; "magical so very difficult to destroy but maybe that could be a quest line for later (like such and such item needs to be unmade to save a town/city)": for the design conversation, a quest line of unmaking an artifact (design 9). Q-P5-11-3, reversing the recommendation: "an evil relic corrupting a bearer would be great", then "it could also corrupt a hero or a general that bears the artifact", and on the specified rule "This sounds great": the ruler of a realm that keeps an evil god's gift turns warlike or grasping, a general who bears one sacks what he takes, a hero turns outlaw, the god's own champion is immune (spec P5-11 r2 to r4). Q-P5-11-4 to 7: agreed as recommended (named smiths, the fifteen kinds, lost things stay lost, regalia as a grievance). Q-V3D-04-6 (rock banding) stays with the 3D track.
### 3D terrain: V3D-06 retuned after Paul's flight; what limits rugged ground from reading (2026-11-28)

Status: for the design conversation; recorded by the 3D viewer session. Paul flew V3D-06 and found detail on and off nearly alike, the roughness uniform, too little rise towards the mountains and no visible made ground under towns. The retune (values in `gdext/README.md`, "Rugged ground", for spec V3D-06's as-built revision) adds a seeded patch field (most ground at or below r1's roughness, down to a third; 7 to 8 % at twice or more), a hummock layer of 24 to 96 m whose amplitude follows the rough patches and a mountain weight (the distance to alpine ground, the 144 m relief and a new 784 m relief), boulder fields clustered by a 128 m noise (up to 156 per hectare), and terraces under every place (level at the footprint's mean height within 8 m of it, half the slope beyond, embankments of 16 to 96 m). Findings the design should know: (1) r1's pads were invisible for two reasons: most towns stand on river cells, where the noise is already zero, and pads on ground varying by more than 6 m were levelled only in part. (2) With the placeholder light and flat textures, relief of a few metres over tens of metres hardly reads from 20 m up; it reads at 2 m, in silhouettes and in the mountains. More shading contrast (a lower sun, ambient occlusion, or real textures with normal maps, already asked for in the review above) is what would let foothill hummocks show from the air; the ground is now ahead of the look. (3) Writing it purely in C++ raised no new friction: every rule is plain integer C++ outside Godot, unit-tested without the engine. Open for Paul: whether foothill hummocks of 10 to 15 m range over 64 m (seed 42 at 1024, about 900 m from alpine ground) are the "hilly and broken" he wants, or too much once lighting shows them.

### P5-11 merged: lead rulings at the merge and the follow-ups left (2026-11-29)

Status: decided by the lead; the follow-ups are for the next change that alters world bytes. (1) A hero's service ends at its `bearer_corrupted` event, so the one-living-hero check of P5-06 counts a Forsworn hero as gone (spec 6.12; confirmed). (2) T16, repeated battles, measured 3.03 per thousand on seeds 0 to 99 and 1.04 on seeds 100 to 199 against a bound of 2: accepted for this merge as measured, since the two samples pooled are at the bound and corruption deliberately adds wars by the same realm; to be looked at with the critic's F1. (3) Most figures in a world 274 against P5-06's 250: the bound is restated to 320 (AR8). (4) The viewer draws towers above artifact markers (check M11), `draw_markers` draws artifacts above towers; left as built. (5) The audit's advisories A1 (the spec's span of 10,000 years should read 12,000; a guard for `corrupt_periods`) and A2 (the kind draw before the figures null check) wait for the spec's as-built revision. (6) The world critic's notes (`docs/reviews/p5-11-artifacts-world-critic.md`), all follow-ups: F1 later events seldom cite a corruption (the spec says a corrupted ruler's declarations cite it; to be checked against the cause table first); F2 one artifact corrupting bearer after bearer reads as repetition where no line tells them apart; F3 a reign label such as "peaceable; corrupted to warlike" and an uneven use of `the Dark`; F4 a god's gift "in answer to a curse laid" has no motive; F5 up to six identical taking lines in one sack; F6 an epithet appears in lines older than the deed that earned it; F7 a Forsworn hero has no later story; F8 the summary's artifact order, and "kept by" a realm names no place. For the design conversation: F7 and F8 touch what the player finds (an outlaw hero with a relic is a ready quest hook for P6).

### Artifacts follow-ups: Paul's answers to the world critic's five rules (2026-11-29)

Status: decided by Paul after reading `docs/reviews/p5-11-artifacts-world-critic.md`; to be built as the follow-up stage P5-11a. (1) Corruption citations in war, sack and spoils decisions: "yes agree". (2) In place of a cap after two corruptions, Paul's rule: "a very wise or very strong individual can see the corruption of the blade and choose to cast out the item, but only some moderate percentage are strong enough to do this, so sometimes the line of corrupted individuals is long, other times shorter". (3) Grouped lines for same-step takings and hoardings: "OK". (4) Epithets only after the corruption: "OK". (5) Summary ordering by interest, with places and collapsed repeats: "OK". Lead's reading of (2), for the spec to settle: the test is made by a ruler, general or hero when an evil artifact comes to them (or at the first corruption draw), from a keyed draw weighted by a quality the figure already has (a general's skill, a ruler's temper or length of reign, a caster's standing); a cast-out artifact becomes lost at a named place, so the player can find it; the event is written and can be cited. For the design conversation: a figure who refuses a dark relic is a hook for townspeople's talk and quest lines.

### History: P5-11a artifact follow-ups (spec r1 and the lead's rulings, 2026-11-29)

Status: spec `docs/specs/p5-11a-artifact-followups.md` r1 approved by the lead; generator 0.32.0, schema 15 unchanged (kind 119 `artifact_cast_out` is a catalogue row; a cast-out artifact uses holding state 4 with holder type 5), history report format v13, stream 130. Readings L-1 to L-10 approved as the spec recommends: (L-1) a decision is "swayed" when the corrupted temper moved it toward its outcome; declarations keep citing every corruption in force; refusals, suppressions and battles gain no cause. (L-2) The sight test is made only when a corruption draw succeeds, once per artifact and reign or artifact and figure; champions, faith exposures and unnamed rulers are not tested. (L-3) Wisdom is a ruler's drawn temper and a long reign; strength a general's skill of at least 800 or a hero who has slain a monster; no camp factor. (L-4) The cast-out artifact lies at the highest free cell of the seat's region (else the seed cell, naming a settlement or site there); two may share a cell. (L-5) One kind 119 with the figure always present. (L-6) `the Dark`, `the Butcher` and `the Forsworn` lead their roles, ahead of `the Conqueror`; `the Wise`, `the Unbowed` and `the Steadfast` for those who resist. (L-7) Grouped report lines for kinds 112, 114 and 115, two names before `and <n> more`. (L-8) The summary lists evil artifacts first; the full level stays in id order; the seat is the capital at the end. (L-9) A new sack term for a warlike-corrupted ruler's side (`corrupt_ruler_sack_permille`, start 300), a rule change accepted so that such sacks exist to be cited; calibration keeps standing settlements at 81 or more. (L-10) The dark gift's wording through the value `gift`. Questions Q-P5-11a-1 to 3 go to Paul; the build proceeds on the recommendations, all of which are data. For the design conversation: a ruler, general or hero who saw through a dark relic and cast it out is a hook for townspeople's talk, and the relic in the wilds of the realm's own region is a quest site (design 9).

### P5-11a calibration: lead rulings L-11 to L-14 (2026-11-29)

Status: decided by the lead after the first calibration (`docs/reviews/p5-11-calibration.md`, "P5-11a"); Paul is told and may turn L-11 off (it is one data value). Calibration found that corruptions are still seldom cited (CI1 16.6% and 7.8% against 30%), because a corrupted figure often does nothing of note afterwards, and that the new sack term cannot change that even at its maximum (a ruler-corruption sack in 3 and 0 worlds). (L-11) The Butcher gives no quarter: when a side whose general carries a `bearer_corrupted` event wins a battle, the defeated side's dead rise by `corrupt_battle_permille` (new field of `history.artifacts`, start 250, range 0 to 1000; 0 turns the rule off) of the dead computed without it, never above the defeated force, and the battle cites the general's `bearer_corrupted` event as a cause. This gives the commonest corruption (86 to 98 generals per 100 worlds at 0.31.0) an aftermath a reader can follow. (L-12) CI2's floor (a ruler-corruption sack in at least 5 worlds of a sample) is dropped; the sack term stays, at 1000. CI1 stays at 30% and is measured again with L-11. (L-13) Corrupted heroes: the floor of 10 per 100 worlds is restated to 5 (7 and 6 measured), since heroes now cast the relic out most often (400 per mille) and a hero who resists is the better story. (L-14) T16 is a pooled bound: at most 2 repeated battles per thousand over seeds 0 to 199 (1.88 measured; 2.56 on seeds 0 to 99 and 1.23 on 100 to 199).

### P5-11a: the Butcher rule measured; lead ruling L-15 (2026-11-29)

Status: decided by the lead; one question goes to Paul (Q-P5-11a-4). With L-11 built (`corrupt_battle_permille` 250), corruptions cited rise to 22.5% on seeds 0 to 99 and 10.9% on 100 to 199 (16.0% pooled; 77 battles cite one), against CI1's 30%. Only 31 of 126 corrupted bearers win a battle afterwards, and corrupted rulers, about 60% of corruptions, seldom declare a war in what is left of their reign. (L-15) CI1 is restated to at least 15% pooled for this stage, as measured; no further rule is added here. Whether a corrupted ruler should always commit some act a reader can follow (a "dark deed" at the corruption itself) is Paul's question; if he wants it, it is a stage of its own. Also noted for the audit and the spec's as-built revision: a ruler corrupted through the faith is never tested for casting out, and a forced fixture shows one enshrined relic corrupting 88 rulers in turn; no generated world has shown a faith corruption.
### Artifacts follow-ups: three more answers from Paul (2026-11-29)

Status: decided by Paul. (1) The review of phase P5 waits for the P5-11a follow-ups ("We can wait for the 11a followups"). (2) Casting out as the lead read it (one test per figure and artifact, the relic lost at a named place, an event in the chronicle) "is fine but the artifact should be findable by the PC later (maybe a quest hook?)": the cast-out artifact keeps a place in the world file that P6's sites and quest hooks can use. (3) "Forsworn as a quest hook is also great": a Forsworn hero's later story stays out of history and goes to P6's quest hooks; and "lets make the wording make sense for the gift": the wording of an evil god's gift (critic's F4) joins P5-11a. Paul also looked through the seed 42 world: "I think the artifacts are used well"; and the `Old ruins` box stays off by default.

### A corrupted ruler's dark deed: a stage of its own after P5-11a (Paul, 2026-11-29)

Status: decided. Q-P5-11a-4: "I agree with your suggestion on merging P5-11a". P5-11a merges as built, with corruptions cited at about 16% pooled; whether and how a corrupted ruler always commits an act a reader can follow (turning on a neighbour, an ally or their own general at the corruption itself) is specified and calibrated as a small stage of its own after it.

### P5-11a: Paul's answers on casting out, the gift wording and the epithets (2026-11-29)

Status: decided by Paul in `docs/questions-for-paul.md`. Q-P5-11a-1, how often a figure sees the corruption and casts the artifact out (about one in four): "Sounds good". Q-P5-11a-2, the wording of an evil god's gift: "Sounds good". Q-P5-11a-3, the epithets `the Wise`, `the Unbowed` and `the Steadfast`, and a corruption epithet ahead of `the Conqueror`: "Great". All three stand as built in P5-11a.
### 3D terrain: V3D-08 real models, what CC0 sources cannot give (2026-11-28)

Status: for Paul's decision; recorded by the 3D viewer session (stage V3D-08, `gdext/README.md` "Real models and ground cover"). Poly Haven's trees are scans with every leaf or needle modelled (2 to 17 M triangles) and cannot be brought to a game budget with their outline, and its "shrubs" are 6 to 40 cm herbs; it has no standing dead tree. As built, the preview's trees and shrubs all come from WOODLAND's seven sets, slots without a model are drawn by their kind's other species (so the aspen stands for every broadleaf, Q-V3D-08-3), and snags are Poly Haven's fallen trunks. Decisions wanted: (1) broadleaf trees: keep the aspen everywhere, or find or make a lowland broadleaf (a modelled tree with leaf cards is the kind of asset needed; the WOODLAND mod's other trees are excluded by the author's statement); (2) the WOODLAND foliage textures are the files the mod ships under Skyrim's own texture names (a replacer's naming): the reading taken is that they are the author's work, the bark is CC0; (3) a written confirmation from the author before any public release (spec 16) now covers every tree and shrub in the preview.

### 3D terrain V3D-09: readers wanted for corrupted woods, and engine friction (2026-11-29)

Status: notes for the lead session; recorded by the 3D viewer session (stage V3D-09, spec section 12, `gdext/README.md` "Vegetation variety and corrupted woods"). None blocks the stage.

Readers wanted for corrupted woods (spec 7.2): (a) the renaming rule of a `region_name` row, so that a `ravage` rename (a region named after a horror) can mark its region; the row holds only its event, and recovering the rule would copy the renaming code; (b) the land a blight touched (cells, or at least a radius), now stood in by a fixed radius of 400 m full and 2,000 m to nothing around its place; (c) optionally a per-cell or per-region record of ravaged land by year, should the history later model land damage itself. Also: the design's scatter sets in each biome's TOML (Q-V3D-02-6) should in time take over the preview's C++ constants `COMMUNITY` (species by place) and the corruption effects of spec 7.4.

Engine friction met in V3D-08 and V3D-09 (Godot 4.7.2, Terrain3D 1.1.0, everything in C++), for the design's view of what pure C++ costs:
- Terrain3D's instancer LOD ranges overlap only through a fade margin, capped at 64 m; a longer crossfade between the near tier's models and the far tier has to be built outside it (the preview's own 64 m tiles and dither band).
- Godot's visibility range (and its fade) is per node, not per instance of a MultiMesh, so each LOD band needs its own node per tile; this is what multiplies draw calls.
- Shaders in the shadow pass cannot see the main camera (CAMERA_POSITION_WORLD is the light's there), so a distance fade that must agree between the picture and its shadows reads the camera from a global shader parameter set each frame.
- `StandardMaterial3D` clamps its albedo colour to 1, so a tint that lifts a dark texture needs a ShaderMaterial.
- With culling off, back faces keep the front normal (lit from the wrong side); two-sided bark and cards turn the normal to the viewer in the shader.

### V3D-09: juniper removed from the shrub communities (2026-11-29)

Status: as built, recorded in spec V3D-09 r2 (5.2) and `gdext/README.md` ("Vegetation variety", Tune 2 item 5). Spec r1's `COMMUNITY` shrub rows (slots 5 bush, 23 lilac, 6 juniper, 14 dwarf pine) gave the WOODLAND juniper a share in classes A, C, M and H. As built that share goes to the dwarf pine: A 0/0/300/700 -> 0/0/0/1000, C 500/0/500/0 -> 500/0/0/500, M 400/0/300/300 -> 400/0/0/600, H 100/0/700/200 -> 100/0/0/900; W and L unchanged. Why: on Paul's flight a young tree a few metres off drew as a flat card. It was the juniper at LOD 0, whose leaf atlas is one nearly opaque blob on a few large cards. Slot 6 stays in the manifest for `--look-v3d08 species`. A juniper or other low conifer shrub needs a new source; none is chosen. Nothing touches the design or a world file.

### P5-11a merged: what the reviews left open (2026-11-30)

Status: recorded by the lead at the merge. The determinism audit passed with two advisories (A1: `spoils_permille_drawn` returns the steady temper's term without a reign, harmless today; A2: the sight test uses the reign in place when the pass runs, which the spec's as-built revision must state). Validation passed on five Linux presets with every target met as restated by L-12 to L-15; not traced: six holds lost in one world on seeds 100 to 199 (bound 4) and goblins 8.8% of wakings there (bound 10%). The world critic's verdict is to merge; its notes go to the dark-deed stage: a Butcher's battle reads like any other (F1), `spoils_shared` and `alliance_betrayed` cite no corruption in its sixteen worlds (F2), a casting out names only a region and has no aftermath (F3), the summary ranks kept relics above hoarded and lost ones (F4), lines of five identical corruptions remain where nobody casts out (F5), a figure who casts out one relic and falls to another carries no epithet for the first (F6), seven of eleven deaths of figures who cast out cite the casting out as a cause (F7). Four of its questions are put to Paul as Q-P5-11a-5 to 8; its question whether a cast-out relic is ever found again is already answered (not in history; findable by the player, P6).

### History: P5-11b the dark deed (spec approved, readings L-B1 to L-B9) (2026-11-30)

Status: spec `docs/specs/p5-11b-dark-deed.md` r1 approved by the lead; Paul's questions Q-P5-11b-1 to 5 are in the questions file and the build proceeds on the recommendations. Confirmed readings: L-B1 only a ruler's corruption brings a deed (a bearer's corruption is its own act); L-B2 the deed is a keyed weighted choice among the deeds possible at that moment (war, claim, betrayal, expulsion, suppression of a cult, exile of its general or hero), with tyranny always possible, recorded on the corruption event; L-B3 the Butcher's clause renders from the battle's existing cause, no new value; L-B4 the rising sight counts the relic's whole line of corruptions; L-B5 the resisting epithet shows on the casting-out line only, no column (schema stays 15); L-B6 a ruler named by its casting out dies citing the realm's founding; L-B7 a dark ruler may drive out a people without hatred and put down a good or neutral cult, never its own faith; L-B8 in a quiet step a successful corruption waits for a budget of two events, so its deed is never dropped; L-B9 a deed's war is answered by alliances and figures in the same step. No schema change: kind 120 `tyranny` is a catalogue row, values are appended to kinds 117, 82 and 62, kind 67 gains motive 4. For the design conversation: a ruler's dark deed is a hook for townspeople's talk and for quests that set a wrong right (the people driven out, the cult put down, the exiled general), all with places and ids in the world file.

### P5-11b: lead rulings after calibration (L-B10 to L-B12) (2026-11-30)

Status: ruled by the lead. L-B10: the exile deed (6 in 200 worlds, with its weight at the cap) and the war deed (9 in 200) stay rare as built; both follow from their conditions (a living general or hero at the corruption; a claimed neighbour in a turn step), DD2 is met, and the claim, betrayal, expulsion and suppression deeds carry the stage (corruptions with an aftermath 71.5% pooled against 60%). A wider exile condition is a question for a later stage, not this one. L-B11: the engineer's readings R11b-1 to R11b-4 and R11b-16 stand as built (the two template corrections, a deed claim may be kind 39, a figure exiled by a deed is skipped by the bearer pass, values missing from an older catalogue read as 0), and the test writer's rule that an exiled general is not appointed again is settled at integration against the engine. L-B12: the guards G-B (betrayals at most 18% of ended alliances) and G-C (a suppression in 55 to 75 worlds) are measured by validation with the earlier stages' own definitions; the calibration script's counts (18.1%; 34 and 46 worlds, with 13 of 50 when deeds are off) used other denominators and decide nothing.

### P5-11b merged: rulings at integration and what the reviews left open (2026-11-30)

Lead rulings after integration. L-B13: a claim made as a dark deed cites the corruption and the claim's ordinary cause (spec 4.2 said the corruption only; 4.4 reuses the claim loop's body; both causes are true). L-B14: a deed war cites the corruption it follows in that year and need not cite an older corruption of the same realm still in force. The engine's readings P11b-R2 to R4 of the integration notes stand, and an exiled general is never appointed again. Left open by the reviews, for the next change that alters world bytes: validation found worlds with a cult suppression at 34 and 46 per 100 (bound 55 to 75; 61 and 60 at 0.30.0), 30 and 39 with the deed suppressions removed, so the drop came with P5-11 or P5-11a and is to be traced before any retuning; holds lost in one world (7, bound 4) and the goblins' share of wakings (11.1% on one sample, bound 10%) are carried again; the audit's advisories A1 and A2; the world critic's notes F1 to F8, of which the deed events missing from the summary (F2) is the most useful to a reader.
### 3D terrain V3D-10 part 1: the bench, the stereo proxy and what writing them in C++ showed (2026-11-29)

Status: as built, `gdext/README.md` ("Performance for VR"); for the spec's as-built revision. Nothing touches the design or a world file.

- **Route A works.** A C++ `XRInterfaceExtension` (godot-cpp 10.0.0, Godot 4.7.2) reporting two views, poses and projections drives the window viewport's multiview path in Forward+ with `use_xr`; it needs the project setting `xr/shaders/enabled=true` (the multiview shader variants are compiled only with it), now in `game/project.godot`. The eye views reach the window by `add_blit` in `_post_draw_viewport`. A screenshot of such a viewport is a layered texture: `RenderingServer::texture_2d_layer_get` per eye works, `DisplayServer::screen_get_image` returned nothing under Xvfb. V3D-11 can replace the interface with OpenXR's and keep the scene.
- **`Performance::TIME_PROCESS` cannot give per-frame percentiles**: it is the largest process time of the last second, refreshed once a second. The bench measures the main thread from the scene tree's `process_frame` to the renderer's `frame_pre_draw` instead (spec 6.2 names TIME_PROCESS).
- **Headless, global shader parameters read back nothing** (`global_shader_parameter_get` on the dummy renderer), so checks compare the preview's own value.
- **LOD scale without rebuilding materials**: the LOD switches are baked into material copies once per process; a global shader parameter (`unmapped_lod_scale`, dividing the distance, exactly 1 at `flat`) scales them all at once, and node visibility ranges are scaled where they are made.
- **Spec readings**: `--veg-shadows cards` means the cards past LOD 0 are dropped (8.2's `vr` row; the name reads the other way); P-fly is 5,892 frames at 1024 and 7,735 at 2048 (spec "about 8,100"); P-mountain's yaw and pitch are sines of 20 s; the result line ends with the cell used; `--alpha-edge a2c` is refused until step 2; `--perf-frames` and `--perf-display` are added for the check and the script; T103 and T105 are two short processes of their own.

### 3D terrain V3D-10 reduction round 1: what streaming costs in Godot, measured (2026-11-29)

Timed on the virtual display (main thread and render cpu, which run on one thread in Godot's default thread model), seed 42, P-fly:

- **A MultiMesh node is expensive to make and to free.** Making a `MultiMesh` with its buffer and a `MultiMeshInstance3D` and adding it to the tree costs the main thread about 5 to 7 us; the frame it is first drawn costs the renderer about 20 us more; freeing one costs 5 to 10 us, and at 2048 some frees of a `MultiMesh` took 70 us each (12 ms for 128 in one frame). V3D-09's near cell has a few hundred nodes (LOD 0 and 1 per 64 m tile per species variant), so the bursts of 4 cells a frame (up to 816 nodes, and up to 16 dropped cells' nodes freed at once by `queue_free`) were the hitches, not the GPU. Godot has no cheap pool: reusing a `MultiMesh` with another instance count reallocates its buffer, and padding to a capacity with `visible_instance_count` would change what `get_instance_count` and `get_buffer` report.
- **Cure as built**: nodes are made and freed under a per-frame budget (128 of each, more while a backlog drains), in attach order, and, at `vr` only, a cell's tile nodes (LOD 0 and 1) are made only while the cell is within their drawn range plus 192 m. `flat` keeps V3D-09's node set once settled.
- **Set the custom AABB before the buffer**: `MultiMesh::set_buffer` otherwise recomputes the AABB from every instance.
- **Proposal**: the open-world game's streaming (design section 6) should budget node creation per frame from the start and keep the number of engine objects per streamed cell small (one node per mesh and cell where the LOD can be chosen in the shader), since the per-object cost, not the GPU, limits fast travel. The spec's `vr` column could also name the lazy tiles and the budget (V3D-10 8.2 and 11.1).

### 3D terrain V3D-10 reduction round 2: lazy tiles at flat, pipeline prewarm, open-ground reeds (2026-11-29)

Status: as built, `gdext/README.md` ("Reduction round 2"); for the spec's as-built revision (V3D-10 8.2, 11.1, T100). Nothing touches the design or a world file.

- **T100's meaning changes** (Paul allowed lazy tiles at `flat`): "`--look-v3d09 all` builds the V3D-09 node set; `flat` draws the same pixels" (T104: identical images at `forest-2`, `rough-2`, `far`, `calm-2` and `forest-2` at 2048 with V3D-09's reeds).
- **Godot compiles pipelines lazily, some at draw time.** A fast flight meets new species and compiles 40-odd pipelines on the way, some stalling the frame; drawing every near material once, tiny, in front of the camera for the first three frames after an open removed them all (0 compilations in a flight). The game's streaming should prewarm its materials the same way at load (and per new material set), since the stall is per pipeline, not per object; Godot's own surface precompilation does not cover every multiview and shadow variant.
- **Cover streams ahead of what it draws at `vr`** (48 m), so no cover cell is late at 800 m/s; 8.2's `vr` cover radius stays the drawn radius.
- **Reeds (c10) only on open wet ground** (Paul, 2026-11-29): none on forest floor or carr and none within 5 m of a tree; `--look-v3d09 all` keeps the old rule and `--look-v3d09 reeds` restores it alone. The spec's reed text (V3D-09's fern pass) should say so.
- The real-display 24.4 ms frame at 2048 `vr` stereo could not be reproduced under Xvfb (pipeline caches warm there); the perf diag's new `pipelines` field on its frame lines will confirm the cause on Paul's next bench.

### 3D terrain V3D-10: a bench run hung on the real display; the bench has a watchdog (2026-11-30)

One `perf_bench.sh` run (`flat`, stereo proxy, 2048, KDE Wayland with the viewer on X11 through PRIME offload) froze after its first path: GPU idle, the main thread asleep in `poll`, for 16 minutes until stopped. Our path switch has no wait that can last for ever, and three runs of the same options under Xvfb completed, so the likeliest cause is the NVIDIA driver's present through Xwayland with vsync off (immediate mode). A hang inside the engine's present cannot be caught from C++ on the main thread; the bench now ends such a run from a helper thread after 60 s without a frame and names where it stopped (`gdext/README.md`, "Bench watchdog"). For the game this matters beyond the bench: a desktop session whose presentation can stall silently is a risk for the flat-screen build on Linux Wayland, and a native Wayland display driver or the FIFO present mode may be worth trying if it recurs.

### Paul's answers to Q-P5-11a-5 to 8 and Q-P5-11b-1 to 5 (2026-11-30)

Paul, 2026-11-30: "I agree with all recommendations on both P5 sets." So, as built at 0.33.0: the chance of a casting out rises with each corruption by the same relic (Q-P5-11a-5); a Butcher's battle says so in its sentence and the numbers stay (-6); the elves casting out more often than the goblins is character (-7); naming a cast-out relic's place more closely is left to P6's site plans (-8); every corruption of a ruler brings a dark deed (Q-P5-11b-1); a corrupted general or hero commits none (-2); tyranny is words only (-3); a dark ruler may drive out a people the realm does not hate and put down the cult of a good or neutral god, never its own faith (-4); no column for an earlier epithet (-5). Q-V3D-08-11 stays open: Paul will ask the WOODLAND author.

### 3D terrain V3D-10 merged (2026-11-30)

Merged from `v3d/10-terrain` at b1fab72 by a plain merge (V3D-11 is built on it). No world change. Paul's answers to Q-V3D-10-1 to 8 are in the spec's section 17 and the questions file. Open: the one hang of the `flat` level at headset resolution on the 2048 map with the NVIDIA driver (spec 18 (b), cause not found, the bench has a watchdog); the look of the `vr` level waits for the headset in V3D-11.

### Cult spread: Paul's answer to Q-P5-11b-6 (2026-12-01)

The artifacts stage cut `cult_spread_permille` from 20 to 6 (its calibration, FU5), and worlds with a cult suppression fell from 61 to about 30 in 100 (trace of 2026-11-30: cults are founded as often, they stopped travelling). Paul, 2026-12-01: "I think cults spreading is interesting so allowing that is good." The lead's reading: raise the value again in the next stage that changes world bytes (factions), tuned so that at least 55 to 60 worlds in 100 have a suppression and spreads are a visible part of a world's religious history, and keep `cult_return_years` 1500 so the repeated suppressions of one cult do not come back; the report's grouping, not a low chance, should keep spread lines from crowding a summary.

### Design principle: rare things differ from world to world (Paul, 2026-12-01)

Paul, 2026-12-01: "it makes sense for some rare things not to happen in every world but conversely there should be enough rare types of things that each world has different rare things happening to keep interest across different world play throughs." For the design doc (section 13's targets and the world critic's brief). The lead's reading, to be confirmed: (1) a rare kind of happening needs no floor per world, only a floor over many worlds, so that it does occur (a kind that occurs in 0 of 200 worlds is dead content, not rare); (2) the measure that matters is per world: each world should hold a few rare happenings, and two worlds should seldom hold the same set; (3) stages should prefer adding distinct rare kinds over raising the rate of one. Proposed measure for validation from the factions stage on, a "rarity census": a list of rare kinds (for example a realm ended by the deep, a hold lost, a war or exile as a dark deed, a ruler corrupted through a faith, a Forsworn hero, a hidden cult at the end, a tower taken up, a relic cast out, a betrayal, an undead host), and for 200 worlds the number of kinds in each world, the share of worlds with each kind, and how often two worlds share a set. Targets are Paul's to set after the first census.

### AI-generated assets: the V3D-09 ruling was about one pack (Paul, 2026-12-01)

The V3D-09 spec, the questions file and `CLAUDE.md` recorded Paul's licence policy of 2026-11-29 as excluding AI-generated assets. Paul, 2026-12-01: the decision was about one case, the 27-species tree pack described as "AI-generated under direction", and not about AI-generated assets in general; he has no objection to them in principle. The questions file and `CLAUDE.md` are corrected. The V3D-09 spec (its lines 5, 160, 500 and 570) still has the wider wording and is the 3D track's to correct at its next revision. The design doc's open question "Generative AI for assets" (section 12) is decided by Paul the same day: AI-generated textures and assets are allowed in this project (the lead's concerns about provenance of third-party packs, tool terms, quality and reception were heard and judged mostly not applicable to an open-source game that is never sold). For the design doc: mark the section 12 item decided and reword the sentence of section 11 that calls it an open question. The rest of the licence policy (CC0, CC BY or CC BY-SA, nothing non-commercial, no-derivatives or derived from a commercial game) is unchanged.

### Vassalage joins the factions stage (Paul, 2026-12-01)

Vassalage was decided for "a small stage after figures" (Q-P5-04-D5, 2026-11-24; design section 5, scope as revised on November 24) and the lead never scheduled it. Asked whether it should be a stage of its own, part of factions, part of P6 or dropped (the lead recommended its own small stage before factions), Paul decided: "Lets fold it into factions stage, it seems natural as a subphase of that." The factions stage therefore has vassalage as a sub-stage: a realm that submits keeps its ruler and land, pays tribute and follows its overlord to war, and may rebel or go free (the rules are the spec's to propose). The lead's reading: a sub-stage with its own spec and its own calibration of the conflict targets, built before the guilds and orders that read realm links. For the design doc: sections 5 (lines "Alliances, vassalage, trade and wealth come with phase P5" and the scope of November 24) and 13 should place vassalage in the factions stage; the P5 exit check's "allies and vassals" then applies to that stage.

### Rarity targets (Paul, 2026-12-01)

After the first rarity census (`docs/reviews/rarity-census-0.33.0.md`) the lead proposed light targets, measured and reported at each stage that changes world bytes and first checked at the factions merge, with nothing tuned only to meet them before factions adds its kinds. Paul: "Yes 1 makes sense. A ruler corrupted by faith and settlements ceded are two that seem like they should be more frequent, the others I'm OK with being super rare."

- Over 200 default worlds: each rare kind or derived happening occurs in at least 2% of worlds (4 of 200) unless accepted by name as rarer; no world has fewer than 5 items and at most 5% of worlds fewer than 8; the median of items per world is at least 17, and at least 20 once the factions stage is in; the mean pairwise similarity of the item sets is at most 0.30.
- Accepted as very rare (no floor): a last refuge held (1 world of 200), a realm ended by the deep (2), a race with no living realm (0; no race is wiped out, Q-P3-06).
- To be made more frequent, to the 2% floor at least, by the factions stage or its sub-stages: a ruler corrupted through a faith (2 worlds; the cult-spread retune of Q-P5-11b-6 should help, since more realms will hold a cult as their faith) and settlements ceded, kind 40 (2 worlds; vassalage reworks how wars end, so its spec should look at it).
- The lead reads the "Yes" as also confirming the three-point reading of the rare-things principle (a floor over many worlds, not in each world; variety per world is the measure; add kinds before raising rates). The census's three kinds that never occur (quiet era 4, plague 12, ruin faded 19) are to be checked by the next validation: retired kinds, or faults.

### Land marked by history: what history records (Paul, 2026-12-01)

The 3D session asked for three readers (entry "3D terrain V3D-09: readers wanted for corrupted woods"): (a) the renaming rule behind a `region_name` row, (b) the land a blight touched, (c) optionally a record of ravaged land by year. The lead recommended (a) and (b) as small values on existing events with the ground derived in P6, and against (c). Paul: "OK a sounds good", then "OK option 1 is fine by me."

- (a) The renaming rule is recorded as a value on kind 43 `region_renamed`, in the next stage that changes world bytes (the factions stage); no schema change.
- (b) Kind 92 `blight` gains a value for its strength in the same stage (the spec writer checks what the rule already computes); the extent on the ground is not history's.
- (c) History keeps no per-cell or per-region record of damaged land.
- P6 derives a stored table of land marks (kind, place, extent, year, causing event) for battlefields, plague and famine villages, blights, ravaged regions and the woods around refuges; the runtime and the 3D view read it. Until then the 3D preview keeps its fixed radius around a blight.
- For the design doc, section 7 "Land marked by history": history stores a mark's cause, place, year and, where it has one, a strength; the extent of every mark is derived in P6 into a stored table.

### The lead's readings confirmed (Paul, 2026-12-01)

The digest (`proposals-digest.md` B5) listed the lead's readings that Paul had been told of and had not confirmed: an evil relic enshrined at a temple corrupts the rulers of every realm whose faith that cult is; the scope wording for religions and artifact lineages (A2.1); a faction's presence across realms by relation rows (A6.2); the regard rule and the five divine acts' effects (A5.4, A5.5); the ruler-line suggestion (A9.3). Paul: "I take the lead recommendations on all of these." They stand as built and as worded in Part A of the digest. The split of open religions from hidden cults (digest C1) is a separate, still open point and may change the wording of A2.1.

### Design doc against build: Paul's rulings on digest C1 to C4 (2026-12-01)

Paul: "C1, C2, C3 I agree with recommendation; C4 Lets wait on this."

- C1, religion and cult: the design doc (section 9, 2026-12-01) stands. The factions stage makes the build follow it: a following taken up as a realm's faith is a religion, a following in hiding is a cult. How far this renames things in the world file (the `faction` kind, the report's `[cults]` block, event kinds 105 to 108) is for that stage's spec.
- C2, art: the design doc changes. Sourced art under the licence policy and AI-generated art (allowed, entry above) are a lasting base alongside the code-based generators, not placeholders; sections 1 and 7 should say so. Where the large art files live (repository size, the Dropbox checkout) stays open.
- C3, biome signatures: the design doc stands (data in each biome's TOML). Moving the preview's C++ constants (`COMMUNITY`, the corruption effects) into the data is owed work of the 3D track.
- C4, recorded rulers per realm (design: three to eight): no change; it waits for a fresh measurement, which the next validation run takes.

### Streaming lessons accepted as guidance (Paul, 2026-12-01)

The 3D session's proposal (entries "3D terrain V3D-10 reduction round 1" and "round 2"; digest A7.4 and B6) is accepted by Paul as guidance for the game's own streaming: engine objects created and freed are budgeted per frame, a streamed cell holds few engine objects with the level of detail chosen in the shader where possible, and every material is drawn once at load so that no shader compiles during fast travel. The game's streaming design may depart from them with a reason. For the design doc: the sentence of digest A7.4 under "Threading and budgets".

### The digest of 2026-12-01 applied to the design doc

- Date: 2026-12-01
- Raised by: the design conversation
- Design doc section: 1, 2, 5, 6, 7, 9, 10, 12, 13
- Applied: every item of Part A of `proposals-digest.md` as Paul confirmed it, with the decisions of Part B (B2 vassalage, B3 rarity targets, B4 land marks, B5, B6) and Part C (C1 to C3); C4 waits for a fresh measurement. The licence policy of A1.1 is written with AI-generated art allowed (A12.1). The dark healing of evil gods (section 9, Magic) is unchanged.
- Still open in design.md section 12: the WOODLAND author's confirmation, the headset figures, where large art files live, recorded rulers per realm.
- Status: decided. Merged into design.md (2026-12-01).

### P5 approved (Paul, 2026-12-01)

Paul ran the history browser on the current build and approved phase P5: "I think this generally works well. I agree with the findings." The known shortcomings (deed events missing from the summary, cult suppressions too rare, holds lost in one world above the bound, repeated wording, the three as-built spec revisions) are follow-ups for the factions stage, not blockers. The exit-check table that P5-00 8.3 promised for this review had not been produced; it is being measured at 0.33.0 (`docs/reviews/p5-exit-check.md`) and its misses join the follow-ups. The interim choices of the P5 specs' open questions stand as built. Next: the factions stage, starting with an overview spec that splits it into sub-stages (vassalage first).

### Factions: the FA-00 overview's readings, and Paul's answers (2026-12-01)

The overview spec `docs/specs/fa-00-factions-overview.md` (r2) is approved by the lead and by Paul. Its readings (its section 11, in full there): the split into FA-01 Vassalage, FA-02 Faiths, FA-03 Guilds, FA-04 Knightly orders and FA-05 Stage close, merged in that order; FA-02 extends the pantheon subsystem, vassalage runs after alliances, guilds and orders after the pantheon and before artifacts; a new `relation.kind` key is a schema change, a value appended to an existing event kind is not; guilds and orders are `faction` rows with new kinds, presence is relation rows by year, a mother house and an order's seat are sites; one new figure role `founder`; "a realm's capital has all four guilds" (design 9) read as: every standing capital is reached by the end of history; a vassal pays tribute in people and counts in its overlord's bloc; the rarity census is a standing measure with its script in the repository; budget at most 3 s per sub-stage and 10 s for the stage at 1024; the as-built revisions owed from P5 are docs-only work first; the report's `[cults]` block becomes `[faiths]`.

Paul's answers: "1, 2, 4, 5, 6 and 7 - the recommendation is fine; 3. I like the alternative so we dont end up with too few guilds."

- Q-FA-00-1: the world file keeps `faction.kind` 1 and the `cult_*` keys; only the rendered words, the report and the viewer tell religion from cult.
- Q-FA-00-2: history records hidden worship inside the settlements of realms that forbid it, by year (a schema change, in FA-02).
- Q-FA-00-3, against the recommendation: every world has its six guilds; when a side has no race present, its guilds are founded by renegades of the other side. For the design doc, section 9: say so where it describes the two sides' guilds.
- Q-FA-00-4: FA-05 is a sub-stage of its own.
- Q-FA-00-5: no noble houses and no bandit bands in this stage. For the design doc, section 5: noble houses wait for a decision on families; bandit bands may come as P6 quest hooks.
- Q-FA-00-6: guilds before orders.
- Q-FA-00-7: one level of vassalage; a realm that submits frees its own vassals.

### P5 exit check measured at 0.33.0 (2026-12-01)

`docs/reviews/p5-exit-check.md` fills in the table of P5-00 8.3 on 200 default worlds and 50 each at `meddling`, `distant` and low monster pressure. Passes: no hard bound of P3 broken in 350 worlds; every race founds a realm and takes part in a P5 event in every world; dwarves in mines in 99%; every monster kind in at least 13.5% of worlds; the largest bloc 571 per mille (years sampled every 50); no monster destroys more than 5.6% of a world's settlements; a default world takes about 10 s of wall time and 26 s of processor time against the 60 s budget. Misses: the evil camp intervenes in 89.0% of default worlds against 90% and in 47 of 50 `meddling` worlds against all; several races fall below 90% in one subsystem or another (goblins in depths 60.5%; orcs in artifacts 59.5%, pantheon 73.5%, monsters 74.0%; humans in artifacts 76.0%; dwarves in monsters 77.5%).

- The lead's reading: the per-race bar of 8.3 applies to the subsystems that concern a race, and the validation agent counted every subsystem for every race. Goblins delve by design less often than dwarves, and a race need not make or hold an artifact in nine worlds of ten, so those rows are read as character and not as defects, except orcs, who are below 75% in three subsystems; FA-05 looks at the orcs with the exit table of the factions stage. The evil camp's two misses go to FA-02 (faiths), which retunes the cults.
- Kinds 4 `quiet_era`, 12 `plague` and 19 `ruin_faded` are retired (replaced by 38 and 37; ruins no longer fade) and never emitted; the rarity census leaves them out from now on.
- Recorded rulers per realm (digest C4): over 2,274 realms the median is 3.5, the quartiles 2 and 6, the maximum 43; 54% of realms have three to eight, 28% one or two, 17% more than eight. The design's "typically three to eight" holds for the typical realm; whether the doc should change is Paul's (the lead recommends no change).

### Vassalage: Paul's answers to Q-FA-01-1 to 9 (2026-12-01)

Paul: "1-8 I agree with the recommendations. 9 I like your suggestion." For spec `docs/specs/fa-01-vassalage.md`:

1. A realm that submits keeps its land and gives up only its towns inside its overlord's land.
2. A much weaker realm with a claim laid against it may submit without a war (about a third of submissions).
3. A rebellion that ends in a truce frees the vassal.
4. A small vassal held 300 years or more, of the same or a friendly people, may be absorbed; never a race's last realm; a rare happening.
5. No dark deed of rebellion for now; a corrupted vassal's rebellion is only likelier.
6. A vassal keeps its alliances and swears no new ones, kin alliances of elves and faeries excepted.
7. An overlord that stays away when its vassal is attacked makes rebellion likelier for a century.
8. A vassal that twice refuses its overlord's call without excuse gives up a town.
9. (The lead's question.) The draft's rule that adds one to a battle's dead until its tolls differ from every earlier battle of the pair is dropped: it met the measure without making the battles read differently. T16 stays a reported rate with the bound of 2 repeated battles per thousand, pooled over both samples.

For the design doc, section 5 (Relations): the rules 1 to 8 in a sentence or two each, once the stage is built and calibrated.

### Vassalage as built (FA-01, generator 0.34.0)

- Date: 2026-12-02
- Raised by: the lead, at the merge of FA-01
- Design doc section: 5 (relations between realms, "Blocs")
- Problem: the design doc names vassalage but not its rules; the schema changed (version 16: relation kind `vassal`, event kinds 121 to 128, values on kinds 43 and 92).
- Proposal: describe vassalage in section 5 as built from Paul's answers Q-FA-01-1 to 9: one level; a vassal keeps its land, pays tribute in people, answers or refuses its overlord's calls, cedes a town when twice defiant; submission after a lost war or under threat; a truce frees a rebel; absorption is rare; an absent overlord invites rebellion. A bloc counts vassals.
- Lead rulings at integration (L-V1 to L-V16, `docs/reviews/fa-01-integration-notes.md`), the ones a player can see: a rebellion ended by conquest is lost when the rebel is conquered and neither won nor lost when the overlord is (L-V12); the `vassals:` report line lists ids (L-V11); restated targets: vassal calls joined at least 45% (L-V7), betrayals at most 20% of ended alliances (L-V8), largest bloc at most 620 per mille with the hard bound of 800 unchanged (L-V9); a vassal freed by its overlord's fall is accepted as rare for now (2 worlds in 200) and goes to the rarity census of FA-05 (L-V10).
- Interim choice: built as above.
- Status: open (for the design conversation)

### Paul's answers to Q-FA-01-10 and 11

- Date: 2026-12-02
- Raised by: the lead, from Paul's answers
- Design doc section: 5 (relations between realms)
- Problem: two questions left open at the merge of FA-01: whether the world critic's two faults (a rebellion "abandoned" in the year the overlord defended; vassal events missing from the summary) are fixed now or at the stage close, and whether a vassal freed by its overlord's fall (2 of 200 worlds) needs a rule change.
- Proposal: Paul accepted both recommendations ("I'm fine with both recommendations"): a short follow-up stage FA-01a before FA-02 Faiths, with the cheap wording notes; freed-by-fall stays as built and is decided at the rarity census of FA-05.
- Interim choice: FA-01a is started.
- Status: accepted

### Asset generation test: findings for the design conversation (2026-12-02)

`docs/reviews/asset-generation-test.md` reports the test of `docs/handoff-asset-generation-test.md`, run on the laptop (RTX 4090, 16 GB).

- AI props (FLUX.2 klein 4B for the concept image, TRELLIS.2-4B at its lowest tier for the mesh, a scripted Blender clean-up): 18 of 30 props accepted within three attempts (60%), 11 at the first (37%), judged strictly by an agent; Paul's own judgement and the headset check of the ten held props are still to come. Simple wooden and metal objects work; glass, thin-walled round vessels, objects with a distinct back, long flat furniture and subjects the image model does not know (bellows, tongs) fail. 40% of rejections come from the concept image, a quarter from geometry TRELLIS.2 invents on the unseen side.
- 16 GB is enough: 4.2 to 7.5 GB at the lowest tier. One accepted prop costs about five minutes of machine time, clean-up included; the real cost is judging attempts and rewording prompts.
- Cleaned props: median 2,000 triangles, three levels of detail, 1K textures (17 MiB uncompressed, about 2.8 MiB compressed), one convex hull, 52 s of clean-up.
- Licences, for Paul's ruling before any generated prop is kept: TRELLIS.2's export uses nvdiffrast, which is for research or evaluation only, so production needs another baker; the image encoder DINOv3 is under Meta's DINOv3 License (commercial use allowed, weapons and ITAR uses barred) and was taken from the ungated `timm` copy; the official TRELLIS.2 configuration names the non-commercial RMBG-2.0, replaced here by BiRefNet (MIT); Hunyuan3D 2.1's licence excludes the EU, the UK and South Korea.
- The sourced kit (MedievalKit 5.1.1, CC0 by the `LICENSE.txt` in its download, marked as made with AI on its listing): raw material, not usable as it is. Paul: "a bit plain but fine as a starter ... as is it is too basic", with the idea of varying textures and assembly by algorithm. It is far too heavy as shipped (a house is 634k triangles), has shells without interiors and one roof span.
- For the design doc, sections 1 and 7: generated props can cover the simple wooden and metal furnishings of a tavern, home or smithy; glass, ceramics and complex mechanisms need sourced or hand-made models for now. Proposed next tests: a better concept step (reference photographs, two views), a baker free of nvdiffrast, a building generator over the kit's module grammar with scanned materials, interiors, and characters.

### Asset generation test: licence rulings (2026-12-02)

Decided by Paul on 2026-12-02, after reading both licences. Recorded by the 3D track session; report `docs/reviews/asset-generation-test.md`, section "Licences".

- **nvdiffrast** (NVIDIA Source Code License, "research or evaluation purposes only") may stay in the export path of generated props. Reason: the project is academic research on CPU and GPU hardware and a learning exercise, with no financial gain intended.
- **DINOv3** (DINOv3 License) and the ungated `timm` copy of its weights are accepted.

Consequence for the design's art policy: generated props carry a condition the sourced CC0 and CC BY art does not. They are usable while the project stays non-commercial; a commercial release would need them re-exported with a baker other than nvdiffrast. A prop made this way should be recorded as such where assets are listed.

### Factions: FA-01a vassalage follow-ups as built (generator 0.35.0)

- Date: 2026-12-03
- Raised by: the lead, at the merge of FA-01a
- Design doc section: 5 (relations between realms)
- Problem: the world critic's review of FA-01 found a rebellion "abandoned" in the year its overlord defended, and vassal events missing from the summary; Paul chose to fix them before faiths (Q-FA-01-10) and confirmed four choices of the spec on 2026-12-02 ("Those four are fine, go ahead": the two release reasons, tribute every 100 years, the "long defiant" motive, six pinned events).
- Proposal: describe vassalage in section 5 with these readings: an abandonment lasts while the skipped war is open or for 100 years after the call, and any later defence ends it (R-a1); a vassal does not rebel while its overlord fights for it (R-a2); "old hatred" needs a recorded turn into hatred (R-a3); a release needs a reason in the world and runs before tribute (R-a4); tribute every 100 years at 40 per mille (R-a5); counted refusals are remembered and raise the chance of rebellion, and a cold refusal in the first century of a bond is "still bitter" (R-a6); at most six vassal events are pinned to the summary, and a shown rebellion brings the ending of its war (R-a7, L-A6); `vassals:` lists names (R-a8, revising L-V4 and L-V11).
- Lead rulings at integration (L-A1 to L-A6, `docs/reviews/fa-01a-integration-notes.md`) and on targets: a release in 3% of worlds pooled; the largest bloc accepted at 640 per mille in one sample for this stage (hard bound 800 holds), to the FA-05 census; tribute lines not grouped (the world critic's judgment).
- Interim choice: built as above. No schema change (schema 16; the `motive` code ranges of kinds 124 and 125 widen).
- Status: open (for the design conversation)

### Factions: Paul's answers to Q-FA-02-1 to 4 (2026-12-03)

- Q-FA-02-1 (may a realm change its faith): yes ("this is interesting I think it can happen").
- Q-FA-02-2 (hidden worship in towns keeps a following alive): agreed with the recommendation.
- Q-FA-02-3 (what an uncovering does): "Maybe they are exiled from the town, maybe they become enemies of the town/realm living in hiding in the wilderness? Is that feasible?" Built as: the faithful leave the town for the following's open sanctum in the region, or found a refuge in the wilds (a hidden site that lasts while the following does), or scatter; the god's regard for the realm falls. The exiles do not yet act against the realm; that is offered to FA-05 or P6's quest hooks.
- Q-FA-02-4 (the viewer shows hidden cults): agreed; always shown.
- Proposal for the design doc (sections 5 and 9): faiths are religions (a realm's open faith), cults and hidden cults; a realm may change its religion; a suppressed cult may hide in towns and be uncovered, its faithful fleeing to a refuge.

### Factions: FA-02 faiths as built (generator 0.36.0, schema 17)

- Schema change (hard rule 7): schema version 17 adds the `relation.kind` key `hidden_in` (a = following, b = settlement, by year). No table or column changes. Spec `docs/specs/fa-02-faiths.md` r3.
- Event kinds 129 `cult_hidden`, 130 `faith_changed`, 131 `cult_uncovered`; streams 140 to 142; history report format v17 (`[faiths]` replaces `[cults]`).
- Lead rulings (in the spec): L-F1 a `faith_changed` is the former faith's latest cult event, so a later suppression cites it; L-F2 the `[sites]` wording; L-F3 the bookkeeping-date exception of invariant 1; L-F4 a hidden row may close after its following's end year as the engine writes it; F-T11 a temple opened by a faith change is valid; F-T14 to F-T16 accepted as built.
- Calibrated values: `uncover_permille` 1, `uncover_min_years` 500, `convert_permille` 12, `overlord_faith_permille` 4000.
- Targets missed, lead rulings: betrayals 20.5% of ended alliances pooled against 20%, carried to the FA-05 census with no restatement; rebellions won or ended by truce 29.8% on seeds 100 to 199 against 30% (34.8% pooled), accepted; evil gods act in 83.5% of default worlds against P5's 90%, measured already below at 0.35.0, to FA-05.
- Q-FA-02-5, decided by Paul on 2026-12-04 ("I accept the recommendation on that question"): a vassal taking its overlord's faith (42.5% of default worlds against the band of 2% to 30%) is natural background and is removed from the rarity census; the rule stays as calibrated. FA-05's census script drops the item `faith_to_overlord`.
- Proposal for FA-05: the world critic's notes (a faith change states no reason; every suppression and hiding falls in the last third of history; uncoverings are 3 against 42 hidings in 16 worlds; faith changes and uncoverings are missing from the summary), the fixture witnesses dropped in integration, and exiles of an uncovered cult acting against the realm (Paul's Q-FA-02-3).

### Factions: Paul's answers to Q-FA-03-1 to 7 (2026-12-04)

Paul accepted every recommendation of the FA-03 guilds spec (`docs/specs/fa-03-guilds.md` r1), which is thereby approved:

- Q-FA-03-1: every standing capital holds all four guilds of its side at the end of history as a hard rule, with a rare last-year top-up ("I agree").
- Q-FA-03-2: the thieves are founded by a claimant in exile or another exile, the assassins by a forsworn hero, a Butcher general or a figure exiled by a dark deed, and a new founder figure is created where none fits ("That is fine").
- Q-FA-03-3: guilds never end in history; a guild that loses its mother house moves it ("Agree").
- Q-FA-03-4: guilds record history and change no other rule in this stage ("OK").
- Q-FA-03-5: a realm may rarely drive a guild out, with a bar of 300 years ("I like it as a quest hook"). Proposal: P6's quest hooks read a realm's barred guilds (a guild driven out and wanting back in, or working there in secret).
- Q-FA-03-6: guild names are built from emblem lists ("Good").
- Q-FA-03-7: founding windows from 20% to 35% up to 65% to 80% of history ("OK").
- Proposal for the design doc (sections 5 and 9): the six guilds are the company of arms and the college of mages (good and neutral races), the war band and the coven (evil races), and the thieves and the assassins (both sides); a capital has its side's two and the last two.

### Factions: FA-03 the six guilds as built (generator 0.37.0, schema 18)

- Schema 18: the six guilds (FA-03). New table `guild_kind`; new column `faction.subkind` (faction kind 2 is a guild); site kind 8 `guild house`; figure role 9 `founder`; relation kind `chapter`; event kinds 132 to 135 (`guild_founded`, `chapter_opened`, `guild_driven_out`, `guild_house_moved`); streams 143 to 150; history report format v18 (the `[guilds]` block and the realm `guilds:` lines); an empty world is 55 pages. Spec `docs/specs/fa-03-guilds.md` r3.
- Lead rulings (in full in the spec and `docs/reviews/fa-03-integration-notes.md`): L-G1 an empty world is 55 pages; L-G2 the forms of a chapter's closing event; L-G3 the P5-08 reader check covers cults only; L-G5 `guild_forms` holds 0 to 9 forms and an empty list means the definition's forms; L-G6 the 400-event budget is judged only at the shipped tuning; L-G7 a realm is live until its ending event; L-G9 a house move into a town that already holds the chapter opens none; L-G10 spec 5.3 overrides the sample of 11.2. The capital rule has two exemptions: a realm that drove the guild out within `return_years` (300), and a capital that is not standing and visible in the year before the end.
- Paul's decision of 2026-12-05 on the tests ("Probably the right choice is to fix those tests I think. Otherwise we are losing confidence we haven't broken those things when guilds are on, right?"): the older tests and goldens run on worlds with guilds on. The lead had first accepted running them with guilds off; that is overruled. The guild reference now replays a whole world (`fa_03_guilds_reference.py check-world --replay`) so the older goldens are re-recorded from the Python references with guilds on.
- Calibration against Paul's Q-FA-03-7: the first calibration widened the founding windows to 15% and 92% of history, against his answer; the lead accepted it unchecked and the spec's revision caught it. A recalibration put every window back inside the answer (open at 20%, close at 65% to 80% by guild). Consequence: no guild is founded after about year 4825 of 6000, and 41% of guilds have a founder of record, founded between years 3900 and 4825.
- Targets restated by the lead: colleges and covens founded by a caster at least 50% pooled (54.8% measured); worlds with a driving-out 5% to 35% (29% and 35%); a house move (65% and 68% of worlds) is natural background and leaves the rarity census. The drive motive `just` is switched off until a finer rate than 1 per mille exists (FA-03a).
- Accepted for this stage and left to FA-05: betrayals 22.1% of ended alliances against 20% pooled (20.5% at 0.36.0; guilds do not touch alliances, the draws shifted), and a largest bloc of 700 per mille in one world of 200 (soft bound 620; the hard bound 800 holds in every year).
- Open question to Paul (Q-FA-03-8): the recalibration removed heroes from the founders of the company of arms and the war band, so only generals found them (68% of them; the rest get a founder of record). Keep generals only, or let heroes found them again?
- Proposal: a follow-up stage FA-03a for the world critic's notes (bare lines for foundings by a founder of record, which bunch by guild kind; driving-out lines that name no town and no return; a `renegade 0` header; two summaries with no founding line) and the finer drive rate.

### Factions: FA-03a guild follow-ups as built (generator 0.38.0, schema 18 unchanged)

- Decided by Paul, 2026-12-06 (Q-FA-03-8): heroes found guilds, "as a way to better connect them into the story of the world". The company of arms and the war band are founded by a general or a hero (a hero who has slain a monster; `founder_slain_min` 1). The lead had first shipped generals only, because a hero is a candidate earlier than a general and lowers the general-founded share (68% to 55%); the target is restated to a recorded general or hero, at least 65% pooled (70.8% measured). Proposal for the design doc (section 5 or 9): name heroes beside generals as founders of the martial guilds.
- Decided by Paul, 2026-12-06 (Q-FA-03a-2): every standing capital holds its side's guilds, the thieves and assassins included; a capital is large enough that knowing a hidden guild is there does not find it. Finding it is the runtime's work.
- Decided by Paul, 2026-12-06 (Q-FA-03-9): FA-03a before FA-04.
- Lead rulings: R-g7, a participant role added to an existing event kind (role `settlement` on kind 134) is a change of the event catalogue and needs no schema version bump (the catalogue tables are data rows; no DDL, no new kind). Kind 132's template keeps the 0.37.0 order of its renegade choice. A return waits at least until the year after its driving-out. R-g9, the loader's generic messages stand for a leftover `drive_permille` and a repeated occasion word.
- Targets restated by the lead: foundings by a founder of record that cite an occasion, from at least 70% to at least 50% pooled (55.9% measured); the world critic advised that a wider occasion window would make the opening clauses more alike, and that the lack is variety of openers, not more citations.
- Accepted for this stage and left to FA-05: betrayals 20.9% of ended alliances against 20% pooled; a largest bloc of 640 per mille (soft bound 620; the hard bound 800 holds); renegade founders 35.3% on seeds 0 to 99 alone (21.4% pooled against 25%).
- Proposal, for FA-05 or the next change to guilds (world critic): more occasion classes and wording for old occasions; no death of a founder of record that cites the founding as its cause, and no fixed 25 years to it; a return that cites what changed in the realm; an aftermath for a just ruler's driving-out.


### Schema 19: knightly orders (FA-04), as built (generator 0.39.0)

- Design doc section: 9 (knightly orders), 5 (factions in history).
- Schema 18 -> 19 with no DDL change (hard rule 7): `faction.kind` 3 order with `subkind` the charge 1 to 6; `faction.status` 4 in exile and 5 keeping watch; `faction.ending` 3 disbanded; `site.kind` 9 order seat and `site.ending` 9 taken; the relation kinds `sworn` and `serves`, and `chapter` rows for orders; event kinds 136 to 141 (`order_founded`, `order_fought`, `order_seat_lost`, `order_bereft`, `order_master`, `order_chapter`); streams 153 to 158. Readers refuse schema 18. The empty world stays 55 pages. Spec `docs/specs/fa-04-knightly-orders.md` r3 and `docs/specs/schema.md`.
- Readings taken by the spec and approved by the lead: one code (`faction.subkind`) holds both the charge and the oath (border, pass, holy, horror, relic, hunt); every order has a recorded figure as founder (a ruler recorded by the deed, a hero or a god's champion), so no founder of record; a sixth charge, the hunt, founded by the hero or champion who slew a monster (added in r2 to bring heroes in as founders; `founders` lists are tuning).
- Decided by Paul, 2026-12-07 (Q-FA-04-2 to 8): agreed with the recommendations, as built: an order may end (disbanded); founders are rulers, heroes and champions; a world that founds no order by the close of the window gets one; the founding window is 20% to 80% of history; goblins and orcs found sworn bands and an order may be sworn to an evil god; at most two orders serve a realm and at most twelve are founded in a world; a dead master may be followed by the realm's champion or hero.
- Decided by Paul, 2026-12-07 (Q-FA-04-1): orders "should give some benefit in battles", in whatever stage makes most sense. As built an order fights beside its realm as a record only. The lead places the benefit in a follow-up stage FA-04a with its own spec and recalibration, since it moves wars, repeated battles and blocs. Proposal for the design doc (section 9): say that an order strengthens the realm it serves in battle.
- Lead rulings L-O1 to L-O9 are in `docs/reviews/fa-04-integration-notes.md` and the spec. L-O10: invariant 8 of P5-08 exempts a temple ended with code 8 by a `cult_suppressed` in the same step as its cult's realm-end ending. This is an ordering defect of the pantheon subsystem that existed before FA-04 and that orders' shifted draws exposed (seed 1 at 512 in a fixture root); the generator fix is carried to FA-04a and the exemption is removed then.
- Targets restated by the lead: founders who are a hero or champion, from at least 25% to at least 20% pooled (23.9% measured; calibration reached this only with the hunt charge, and the remaining lever would lower rulers' orders below the median of 3).
- Accepted for this stage and left to FA-05: betrayals 23.7% of ended alliances against 20% pooled (20.9% with orders off: orders change no alliance rule, the draws shifted); a largest bloc of 623 per mille on seeds 0 to 99 (soft bound 620; the hard bound 800 holds).
- Proposal, for FA-04a (world critic): more than one sentence for a border founding and for a mastery; founders and masters in the summary; `order_fought` grouped or thinned; a reason on an order's fate; no duplicate order names in a world.

### 3D terrain V3D-11: the VR viewer as built, and what Godot's OpenXR start-up allows from C++ (2026-11-30)

Status: as built, `gdext/README.md` ("VR viewer"); for the spec's as-built revision. Nothing touches the design or a world file.

- **Godot always registers its OpenXR interface**, also when OpenXR is off, and `OS::get_cmdline_args()` does not hold the engine's own options (`--xr-mode` is consumed), so an extension cannot tell "OpenXR not asked for" from "asked for and failed". The preview gives one reason for both (`OpenXR did not initialise (no runtime or no headset, or Godot started without --xr-mode on; see vr_view.sh)`); spec 3.3 step 1's `no OpenXR interface` cannot happen and T106's second case checks the one reason. Proposal for the game's start-up: decide XR at engine start (`--xr-mode` or the project setting), never later from the extension.
- **Refusals do not stop the run** (6.2 as written), unlike the flat viewer's refusals, which stop a scripted run.
- **A check needs a quit**: `--check` is refused with `--vr`, so T106 and T107 end by a test-only option `--vr-test-frames <n>` (not in the spec), which prints an `UNMAPPED-VR-CHECK` line and quits as Escape does. T106 runs headless in CTest (CI has no display); the Xvfb run was done by hand (no dialog, the flat window drew 570 counted frames).
- **The summary line is also printed in the fallback** (runtime `none`, the window's size as eye), and frames there count as focussed.
- **The start pose is placed again on the first focus**, when the head is first tracked (at open the head pose is still at the origin).
- **`vr_summary_line` lives in `perf`** (the parts table names both `vr_move` and `perf`).
- **Excused frames in the bench** (Q-V3D-10-8): the `UNMAPPED-PERF` path line and summary print `over 22.2 <q> (excused <x>)`, and V3 counts only frames that are not excused. The line format of V3D-10 6.3 changes.
- **W73 reading**: the launch script removes Steam's `LD_PRELOAD` and Steam runtime `LD_LIBRARY_PATH` entries for Godot by default (`UNMAPPED_VR_KEEP_STEAM_ENV=1` keeps them), to be confirmed in the headset session.
- **C++-only friction**: OpenXR-specific methods are called through `Object::call` on the `XRInterface` reference (no cast needed, no error when the method is missing); godot-cpp's `String + const char*` is ambiguous with GCC, so literals are wrapped in `godot::String`.

### V3D-11 headset feedback 1 (viewer engineer, 2026-12-01)

Findings from Paul's first headset session, fixed in `gdext/` (details in `gdext/README.md`, "Headset feedback 1"):

- **Terrain3D traps for anything that walks on the ground.** Its clipmap follows the camera given to `set_camera`, not the current one: in VR the head must be given, or the walker leaves LOD 0 after about 200 m and stands on geomorphed coarse geometry. Its LOD 0 mesh splits every quad along one diagonal, so a height query that matches the picture must use that triangulation; a corner maximum (kept for the flying camera's clearance) is metres off on rough ground. The game's walking code will need the same `ground_drawn` rule, or Terrain3D's collision built from the same heights.
- **Terrain3D's control map scales texture UVs**: scale bits 0 decode to 0.5, so a texture asset's `uv_scale` is half what it says. Every ground texture had been drawn at twice its intended size.
- **Atlas sources mix bark and foliage**: per-material tints must not assume an atlas is all leaves; the shaders now tint by leafiness of the texel.
- **The headset's eye is larger than the panel** (SteamVR asks 2368 x 2536 per eye on the Quest 3, not 2064 x 2208); the `vr` level's render scale is 0.87 so that the GPU budget measured on the proxy holds.

### V3D-11 relief preview: mountains drawn lower in the viewer, to inform a generator decision (viewer engineer, 2026-12-01)

Status: built in the viewer only (`gdext/README.md`, "Relief preview"); no world file, generator or schema change.

- In the headset Paul found the mountains too tall relative to the rest of the land. The 3D viewer now has `--relief <k>` (0.3 to 1.0, default 1): heights above sea level are drawn at k times their height, the sea floor and the shore line unchanged; snow, rock and forest stay where the world puts them (classified on the world's own heights and slopes), so only the shape changes. Pictures at k = 1 and 0.6: `~/.cache/the-unmapped/out/v3d11/relief/`.
- The option exists to judge a possible generator change (lower mountain heights, for example a lower elevation ceiling or a flatter upland curve in the `elevation` stage). Whether to change the generator, and by how much, is the lead session's and Paul's decision; such a change would alter world bytes (generator version bump and golden values).
- Note for that decision: the preview scales relief linearly above sea level, so slopes are k times as steep; a generator change would also move the rock-on-steep-slope and snow rules, which the preview deliberately keeps fixed.

### V3D-11 headset feedback 2: Godot measures visibility ranges to the box centre (viewer engineer, 2026-12-01)

Status: fixed in the viewer (`gdext/README.md`, "Headset feedback 2", item K); engine behaviour worth knowing for every later 3D screen.

- Godot 4.7 culls a `GeometryInstance3D`'s visibility range by the distance from the camera to the **centre** of its AABB, not to the box. The near tier had assumed the box: LOD 0 trees in 64 m tiles with a hard 15 to 20 m switch were drawn only within 15 to 20 m of a tile's centre, so in the headset tree shadows (cast only by LOD 0 in vr) were missing at the forest start and came on one tile at a time while walking. Any short-range LOD or detail switch on a large node has the same flaw; the fix is a per-instance switch in the shader with the node's range widened by the farthest instance from the box's centre, and boxes centred on the instances' ground.
- With C++ only this is found only by measuring (a `shadow casters` line, `viewport_get_render_info` shadow counts): no profiler view of what each pass culled is reachable from the extension. The C++-only rule itself added no extra cost here.

### Mountain height: Paul's verdict from the headset, relief 0.6 (3D track lead, 2026-12-01)

Status: open; a generator decision for Paul and the lead session.

- In the VR viewer at human scale Paul found the mountains too tall against the rest of the land. With the viewer's preview option `--relief 0.6` (land above sea level drawn at 60 % of its height; the world file unchanged) he judged the height "about right" on seed 42 at 1024 (2026-12-01).
- The preview only rescales the drawn shape. Snow, rock, tree line, rivers, climate and everything history reads still come from the world's own heights, so it is no substitute for a generator change. A real change would be in the elevation stage's tuning (peak heights or the height curve), changes every world's bytes, and needs a generator version bump, a spec change and new golden values; climate, biomes and passes follow from elevation and would shift with it.
- Proposed: when the generator is next opened for a world-changing stage, consider lowering relief above sea level by about 40 %, checked in the 3D viewer before it is fixed. Until then the 3D track keeps `--relief` as a viewing option only (default 1).

### V3D-11 headset feedback 3: ground lines of models, plants and boulders (viewer engineer, 2026-12-02)

Status: built in the viewer (`gdext/README.md`, "Headset feedback 3"); two points for later stages.

- Model assets do not say where their ground is. The LOLIPOP pines have their origin at the root tips, so the viewer reads the ground line from the mesh (slices plus a vertex-density test that tells modelled roots from a tapering trunk). It fits the current pack but is a heuristic: the asset preparation (`gdext/tools/vegetation_prep`) should write each model's ground line into the manifest (the optional key `ground_line_cm` now exists), so the game's runtime and later tools read one value.
- "Plants give way to boulders" is now a placement rule of the viewer only. When vegetation and boulders move into the game's runtime or into derived world data (P6 site plans), the same rule, with the footprint taken from the placed mesh rather than a circle, has to move with them.
- C++-only friction: nothing new of weight. A material parameter cannot follow a runtime quality change, so a second scale for one LOD switch needed a second global shader uniform plus per-material flags; and with no per-pass culling view reachable from the extension, the impostor distance's cost was judged by triangle counts, since GPU times under Xvfb varied by more than the effect.

### Mountain height at 0.4 (P1-07)

- Date: 2026-12-07
- Raised by: Paul (decision), spec writer (P1-07 r1)
- Design doc section: 4 (World generation: geography: "natural passes ... The cut is capped at 500 m"; "A cool, northern land ... falling 6.5 °C per kilometre of height, so alpine ground starts near 1,000 m")
- Problem: Paul decided, after headset sessions with `--relief 0.4`, that mountains should be 40% of their height: heights above sea level scale by 0.4, the sea floor and shore are unchanged, and every rule that reads height is rescaled with it so the world keeps its snow, biomes, rivers, regions and history (Q1, Q2, 2026-12-07). The design doc's figures are in the former heights.
- Proposal: in true metres the pass cut cap is 200 m, temperature falls 16.25 °C per kilometre of height, alpine ground starts near 400 m, peaks reach about 600 to 1,050 m on a 1024 map (at most 1,200 m), and walkable ground (`walk_area`) is ground up to a true slope of 15.6°. P1-07 r1 recommends doing it by a change of unit, not of stored values: one stored height unit above sea level is 4 cm (10 cm below), every stored value and tuning number is unchanged and read as a relief value, so every world is byte-identical to 0.39.0 but for `meta` (schema 19 → 20, the unit of a catalogued layer changes, no DDL). Height columns keep their `_dm` names.
- Interim choice: P1-07 r1 specifies the unit change (its section 2.2); the alternative of rescaled stored values is its section 15. Open questions Q-P1-07-1 (mechanism, tuning read as relief values) and Q-P1-07-2 (the true walk limit of 15.6°).
- Decided (Paul, 2026-12-07): the unit change (Q-P1-07-1), and the stored `walk_area` keeps its cells while the runtime decides what the character can walk from the true slope (Q-P1-07-2). Built and merged as generator 0.40.0, schema 20 (no DDL), world report v3 (2026-12-08; spec r2). Measured peaks on a 1024 map: 566 to 1,034 m over seeds 0 to 99. Lead rulings: L-M1, golden files that carry the generator or schema version are re-recorded from their Python references with only the version constants changed, the gate being that no other golden line differs; L-M2, the legend's zero stop reads `0.0 m`.
- Status: decided and built; the design doc's figures (section 4) are still to be updated in the design conversation

### Factions: FA-04a orders in battle

- Date: 2026-12-08
- Raised by: Paul (Q-FA-04-1, 2026-12-07: orders "should give some benefit in battles"), spec writer (FA-04a r1), lead
- Design doc section: 5 and 9 (knightly orders)
- Problem: at FA-04 an order fought beside its realm as a record only. The design does not say what an order does in a battle.
- Proposal: an order that serves one of the two warring realms, is near its own seat and holds it adds a term to its realm's chance to win a battle, by the multiplier a general's skill uses; only who wins changes. The winning side's orders are causes of the battle, and the chronicle line `order_fought` is written only when the order turned the day or fought at its seat.
- Decided (Paul, 2026-12-08: "I accept all four recommendations"): Q-FA-04a-1, the size of the benefit, about 55% at even odds; Q-FA-04a-2, fewer battle lines for orders; Q-FA-04a-3, no defence of the seat town in a siege; Q-FA-04a-4, only the orders of the two warring realms fight. Built and merged as generator 0.41.0 (schema 20 unchanged, history report v21; spec `docs/specs/fa-04a-orders-in-battle.md` r2), with the calibrated values `battle_permille` 108, `seat_battle_permille` 95, `master_battle_permille` 67 and `side_battle_max` 270 (55.95% at even odds).
- Lead rulings: L-B1, realms that ended drop their god-regard pairs with 0.40.0's timing (the engineer's reading I-3; the reference follows). L-B2, the test writer's readings T-A5, T-A6, T-A12 and T-A15 are accepted, and "about 55%" is met within 6 points. L-B3, the share of battles that cite an order is accepted as built at 22.0% (the spec expected 2 to 15%; the figure is reported, not bounded). L-B4, the cross-compiler case `fa-orders-exile-1024` is re-picked (seed 255) in place of a twentieth case. The pantheon ordering fix L-O10 of FA-04 is made in this stage.
- Open for Paul: Q-FA-04a-5 (no human or orc realm founds or serves an order, since both awaken after the founding window closes) and Q-FA-04a-6 (whether a hunt order should help in wars between realms).
- Status: decided and built; Q-FA-04a-5 and 6 decided on 2026-12-09 (see "Factions: FA-05 stage close")

### Factions: FA-05 stage close

- Date: 2026-12-09
- Raised by: spec writer (FA-05 r1), lead, Paul (Q-FA-04a-5, Q-FA-04a-6, Q-FA-05-1)
- Design doc section: 5 and 9 (factions), 13 (exit checks)
- Problem: the factions stage carried 84 open items from P5 and FA-01 to FA-04a (audit advisories, validation findings, world critic notes, targets missed), and three questions the design does not answer: whether humans and orcs should found knightly orders although they awaken late, whether an order sworn to hunt monsters should help in wars between realms, and how often evil gods must act.
- Proposal: a closing stage that triages every carried item (34 fixed, 33 accepted or restated, 14 deferred, 3 questions) and changes history in two places only: `order_fought` is written in its battle's year, and betrayals of allies fall under 20% of ended alliances (`history.conflict.allied_strain_permille` 160). A realm that awakens late gets its own founding window for orders (`late_window`), and a hunt order counts in battle only at its own seat (`hunt_seat_only`), both data fields in `game/data/history/orders.toml`.
- Decided (Paul, 2026-12-09: "for 1-3 I agree with your recommendations"): Q-FA-04a-5, late founding windows stay on (humans found orders in 76 of 200 default worlds and orcs in 62, against none before); Q-FA-04a-6, a hunt order helps only at its seat (4.8% of the battles that name an order, against 30% of citations before); Q-FA-05-1, the bar for evil gods is a floor of 80% of default worlds and 45 of 50 under `meddling`, not tuned for. Built and merged as generator 0.42.0 (schema 20 unchanged, history report v22; spec `docs/specs/fa-05-stage-close.md` r2).
- Lead rulings: L-C1, both data fields ship as 1 ahead of Paul's answer (which confirmed them). L-C2, reader check O14 runs before O15 and O13 in both readers and the reference. L-C3, the tightened V14 applies only to a 0.42.0 catalogue, told by the battle kinds holding the value `ordered`. L-C4, fixture data roots stay byte copies of `game/data` with both fields 1; "default 0" is the code default of a hand-made tuning that omits a field. L-C5, the `orders:` line names a master by display name. L-C6, the share of founders who are heroes or champions is restated from 20% to 18% (19.1% measured).
- Restated bounds: the largest bloc is soft 700 per mille (hard 800, never passed in 478 worlds); holds lost to the deep in one world at most 8 (Paul's Q-P5-07-1: "an individual city/mine/delving could fall more often than that"); the goblins' share of wakings is judged pooled over both samples.
- For the design doc: knightly orders belong to every people, the late ones included; an order's oath limits where it fights (a hunt order at its seat only); evil gods are active in most worlds, not all, and a world whose evil gods stay silent is a fair variation.
- Open: evil gods act in exactly 80.0% of default worlds (89% at 0.33.0, 83.5% at 0.36.0), so the new floor has no margin; a slow drift no single stage caused, to be traced at P6 or the next change to the pantheon.
- Status: decided and built

### Factions stage approved

- Date: 2026-12-09
- Raised by: Paul
- Design doc section: 5, 9 and 13
- Problem: none; a record of the phase review.
- Proposal: Paul reviewed the factions stage (vassalage, faiths, the six guilds, knightly orders; generator 0.42.0) in the viewer on seed 107 at 1024 and read the world critic's reviews: "The viewer worked great, I also read the world critics files. I think this looks great. Please carry on to the next step". The interim choices of the stage's questions stand as built. The open items of FA-05 (spec section 22) are follow-ups for P6, not blockers.
- Status: accepted

### P6 overview

- Date: 2026-12-09
- Raised by: spec writer (P6-00 r1), lead
- Design doc section: 4, 5, 6, 7, 9, 13
- Problem: the design leaves several points of P6 open or in tension. (1) Section 13 calls P6 "derivation", while sections 4 and 5 have civilizations build roads and improve passes during history. (2) Section 6 has `event.site_id` joined "in phase P6", which would change a history table. (3) `spellbook.spell_id` needs spells, which are deferred. (4) `quest_hook.giver_id` needs townspeople, which are runtime. (5) Section 6 says coordinates are whole cells, while section 7 stores plans with walls and gates. (6) Section 7's land mark "extent" has no form. (7) A buried artifact has no place in history. (8) The P6 row of section 13 names P4 and P5 as dependencies, not the factions stage.
- Proposal: (1) roads, improved passes and sea contact are a history stage (P6-02, the last that changes history bytes) and the polylines are derived after (P6-03). (2) A join table `event_site` written by derivation. (3) `spellbook` holds the `book` id until spells exist. (4) A hook's giver is an entity of the world file (realm, settlement, faction or living figure); the runtime picks the person. (5) Plan tables use integer plan units (interim one metre) from an anchor cell, an explicit exception for plans. (6) A land mark's extent is a centre cell and a radius in cells, or a whole region. (7) A derived grave site gives a buried artifact its place. (8) P6 also depends on the factions stage. Budget: P6 adds at most 14 s of processor time to a default 1024 world (40.4 s in all), under 2 minutes wall (interim).
- Decided (Paul, 2026-12-09): Q-P6-00-1, roads are built in history: "I agree, they do and should be integrated into the history. In particular I think this should have some impact on the dwarves who otherwise are pretty unreachable. They should build roads for their trade routes with friendly/neutral neighbors. Roads/paths/sea routes should also enrich the peoples on either side of them when engaged in trade." Q-P6-00-2, sea reach as recommended: "no sea battles, at least not now, maybe if it feels like a miss we can add it later." Q-P6-00-3, plans for every settlement that ever stood and every built site, without house plots: "Sounds good." Q-P6-00-4, spellbooks placed before spells exist: "Agreed." Q-P6-00-5, hooks given by an entity of the world file and resting on recorded facts: "Yes for now, lets see if that provides enough (it probably will)." Q-P6-00-6, a short look after P6-02 and the review after P6-10: "Sounds good."
- For the design doc: dwarves build roads for their trade routes with friendly and neutral neighbours, which makes them reachable; a road, path or sea route enriches the peoples at both ends while they trade over it; sea battles are left out for now and may be added if their absence is felt.
- Status: accepted (readings 2 to 8 stand as the specs' readings)

### P6-01 carried follow-ups

- Date: 2026-12-10
- Raised by: lead (spec P6-01 r2)
- Design doc section: 13
- Problem: the spec left four points to the lead. (L-1) Whether a rebellion ended by a truce should print the note "came to nothing". (L-2) Whether fixture H25's citation of wariness stays. (L-3) Whether battle kinds 22 and 23 take the new order clause. (L-4) What `HistoryView::load` does with a hand-made file the view used to accept and the digest reader refuses.
- Proposal: (L-1) keep the truce row without the note; only an abandoned search gives it. (L-2) Keep the citation. (L-3) Kinds 22 and 23 are unchanged; only the allied battle kinds 71 and 85 change their order clause. (L-4) The view returns the digest reader's first error for every file; tests that fed such files were corrected on the test side.
- Interim choice: built as proposed in generator 0.43.0. No schema change and no new rule of history.
- Status: accepted (lead rulings; no question for Paul)

### P6-02 roads, passes and the sea

- Date: 2026-12-10
- Raised by: spec writer (P6-02 r2), lead, Paul
- Design doc section: 4, 5, 13
- Problem: the design has civilizations build roads, improve passes and meet by sea during history, but gives no rules: whether built crossings decay, whether roads carry armies, whether sea lanes run both ways, what trade over a route gives, and how the dwarves, who are otherwise hard to reach, stay defensible once a road leads to their gate.
- Proposal: spec `docs/specs/p6-02-roads-passes-sea.md` r2 (generator 0.44.0, schema 21 with no DDL, history report v23), with the readings of its section 23 and the lead's rulings L-R1 to L-R6. Paul's answers of 2026-12-09: roads belong in the history, dwarves build roads for their trade routes with friendly or neutral neighbours, and a road, path or sea route enriches the peoples at both ends while they trade; no sea battles for now. Q-P6-02-1: built crossings stay ("agreed, keep it"). Q-P6-02-2: roads carry armies ("agreed, and exactly what I want. Dwarves should still retain some advantages since their homes are in the ground, so it should be tough but not impossible for an invader to attack them via a road"), which gives the gate rule of spec 9.7 (dwarves 350 per mille, attacker floor 20%). Q-P6-02-3: sea lanes run both ways. Q-P6-02-4: only trade over a built route enriches (15% more room per working route, at most 30%).
- Interim choice: built as specified; calibration may tune the gate bonus but not the attacker's floor.
- Status: accepted (Paul, 2026-12-09)

### P6-03 road geometry: no road over water, roads bend with the land

- Date: 2026-12-11
- Raised by: Paul (on the P6-02 viewer, where a road is drawn as a straight link between its towns and one crosses open sea)
- Design doc section: 4, 7, 13
- Problem: the design says roads are built in history and drawn in derivation, but not how a road runs over the ground.
- Proposal: Paul, 2026-12-11: a road never crosses the sea ("can't take a carriage on the water"); where the straight line would, it runs along the land just behind the beach. Roads are organic rather than straight: they bend around a big hill or a substantial lake. P6-03 (road network) derives each road's route cell by cell as a least-cost land path over slope and water, within the regions of the path that P6-02 recorded, and the viewers draw that route in place of the straight link.
- Interim choice: P6-02 merges with straight links in the viewer (its history is a land path region by region and never crosses water); P6-03 replaces the drawing.
- Status: accepted (Paul, 2026-12-11)

### P6-02 targets restated

- Date: 2026-12-10
- Raised by: lead, after calibration and the engineer's diagnosis
- Design doc section: 4, 5
- Problem: three targets of spec P6-02 could not be met by data: harbours and voyages in 60% and 40% of all worlds (a world whose second landmass is a single islet can have none), improved passes in 40% of all worlds (about half of worlds have no pass without a walkable crossing), and a gap of 80 per mille between the attacker's wins at a dwarven gate and in the open (69 measured, with the gate at the bottom of its band).
- Proposal: count the harbour and voyage targets over worlds with a second non-islet peopled coastal landmass and the improved-pass target over worlds with a pass border that has no walkable crossing; accept the gate as built (attackers win about 250 per mille at a gate against about 320 in the open; gap restated to 50).
- Interim choice: as proposed (spec r3).
- Status: accepted (Paul, 2026-12-10: "I'm good with both rulings")

### P6-02 as built: lead rulings L-R7 to L-R16

- Date: 2026-12-11
- Raised by: lead, from integration, calibration, the tests, the world critic and the viewer engineer
- Design doc section: 4, 5, 13
- Problem: points the spec P6-02 r2 left open or that the first worlds showed to read badly.
- Proposal: spec r3 records them. L-R7: an abandoned road is charged to its builder's budget, reader check R11 applies to battles only, roads wait for conflict's first step, and R12 counts a road in force at the event. L-R8: the battle values `landing` and `gate` are written only where they apply; a missing row reads as 0. L-R9: R8 accepts a founding year at or before the landfall. R-H1 and R-H2: a harbour opens only in a region its realm holds, at the largest coastal town that has a motive. L-R10 and L-R11: the road sentence's punctuation, and a pass sentence names both regions. L-R12: road sentences differ by motive, and a dwarven road reads as dwarven work (value `opener`). L-R13: landfalls, sea routes, improved passes, cuts (at most 8) and four realms' first roads are pinned to the summary. L-R14: a harbour needs a town that has stood 100 years (`harbour_min_years`). L-R15: a trade closing "lost with the roads" cites the road ending. L-R16: the harbour glyph is drawn at (0, +7) from its quay cell. `roads_by_race` prints six counts. Readings in other specs: P5-11b invariant 3 skips a general's appointment that cites a divine champion (the champion takes command by P5-08's rule); FA-02's `faiths_adopted_overlord` counts at its year.
- Interim choice: built as ruled in generator 0.44.0 (schema 21, no DDL change).
- Status: accepted (lead rulings; the harbour age of 100 years was reported to Paul on 2026-12-11 and can be changed only with a new generator version)

### Mountain height: Paul's decision, 40 % (3D track lead, 2026-12-07)

Status: decided by Paul; a generator change for the lead session to schedule. Follows "Mountain height: Paul's verdict from the headset, relief 0.6" (2026-12-01).

- Paul, 2026-12-07: "I have decided I want the mountains to be 40% their current size." He judged it over many headset sessions since 2026-12-04 with the viewer's `--relief 0.4` on seed 42 at 1024, which is the default of `gdext/tools/vr_view.sh` since V3D-12.
- What he saw is the viewer's preview: every height above sea level drawn at 0.4 times its value, linearly; the sea floor and the shore line unchanged; snow, rock, tree line, biomes, rivers and lakes still placed by the world's own, unscaled heights. He has not seen a world whose climate and biomes were computed from lowered heights.
- A generator change is therefore not the same picture. Lower land moves temperature by height, the snow line, rain shadow, biomes, passes, river slopes, and through them resources, regions and history. It changes every world's bytes: generator version bump, spec change (P1-01 elevation and what follows from it), new golden values.
- For the lead to decide with Paul: whether "40 %" means land heights scaled linearly (what the preview shows), a lower ceiling, or a flatter upland curve; and whether the rules that read height (snow line, tree line, temperature lapse) are rescaled with it so that the map keeps its present snow and alpine share, or left as they are so that the world becomes milder.
- On the 3D side: once worlds carry the lower heights, the viewer's `--relief` default returns to 1 and `vr_view.sh` stops adding `--relief 0.4`. The mountains stage (V3D-13) is specified to hold at both.

### Mountain height: the height rules scale with it (Paul, 2026-12-07)

Status: decided by Paul with the lead session; answers the two open points of the entry above.

- Paul, 2026-12-07: "We scaled the temperature etc rules with the height map scaling." And: "(and it is linear)". So the heights are scaled linearly to 40 % of what the generator produces today, and the rules that read height are rescaled with them; the map keeps its snow, rock and forest where the viewer's preview showed them.

### Terrain3D shading from C++: a text patch of its generated shader (V3D-13 r5, 2026-12-07)

Status: open, for information (viewer engineer).

- Problem: per-pixel ground detail on rock (seams, joints, cracks; spec V3D-13 4.8) has to run inside Terrain3D's material shader, which Terrain3D v1.1.0 generates at run time from its own `main.glsl` and inserts. There is no C++ hook to add a function or a few lines of fragment code: the only route without patching the vendored plugin is the shader override, filled with Terrain3D's generated code and then edited as text.
- Interim choice: `gdext/src/terrain/rock_shader.*` asks Terrain3D for the generated code (an empty override shader), inserts one block of functions before `void fragment()` and one block of pixel code at a fixed anchor line, and installs the result as the override after every material change. Two anchors must each occur exactly once; if either is missing the override is not installed and the status line says so (test U215 runs the patch on the vendored `main.glsl`, terrain check T145 on the live material). The shading code is GLSL in a C++ string, which compiles only when Godot builds the material, so its errors show at run time, not at build time.
- Proposal: keep this until a Terrain3D upgrade; on each upgrade U215 tells whether the anchors still hold. If ground shading grows further (13b's placed rock, wet rock, moss by aspect) it may be worth a small upstream request to Terrain3D for a documented insertion point (a user fragment include), rather than more text anchors.

### Terrain3D's per-vertex texture pair limits ground kinds (V3D-13 r7, 2026-12-07)
Status: open, for information (viewer engineer).

- Problem: Terrain3D draws two textures per control vertex (base and overlay) and weights a pixel's samples by (bilinear + id weight + texture height)^sharpness, with one `blend_sharpness` for the whole terrain. The ground kinds of spec V3D-13 4.7 compete with r4's own textures for those two slots: where three shares meet (partial coverage, r4's base and two rock tones) one is dropped and the drawn texture flips along the vertex grid (teeth one or two vertices long). Lowering the global sharpness to soften rock boundaries (r6, 0.2) visibly softened every biome edge too.
- Interim choice (r7): the colour map's scale is computed from the two drawn ids, so a dropped share no longer leaves a texture under-corrected; the rock kinds' sharpness is mixed in per pixel by a second text patch of the generated shader (three replaced lines: a field of Terrain3D's `material` struct, its construction and the sharpness line), keeping 0.5 elsewhere. Scree got texture slot 17, outside the 17 ground types, since Terrain3D allows 32 ids; it is only ever written as the overlay so the code that maps a base id to a ground type never sees it.
- Proposal: if ground variety on rock grows further (wet rock, moss by aspect, 13b's placed rock blending), consider a custom terrain material (our own shader with a third texture slot per vertex or a splat texture for rock kinds) instead of more text patches; the patches are checked by U215 on each Terrain3D upgrade. Writing the shader text from C++ strings is workable but has no compile feedback until run time: a broken patch shows only as Godot's SHADER ERROR in the log, so T145 should keep failing on any shader error.

### V3D-13 13b placed rock: findings for the design (viewer engineer, 2026-12-07)

Status: open, for the lead and Paul.

- **Placed rock is visual only.** The walker and camera pass through the pieces (spec V3D-13 5.0 item 8); collision waits for 13c. A walker pose on a steep face can stand inside a crag; the tour's 1.7 m places were chosen outside rock.
- **The ground's rock share and the rock weight disagree.** Rock-textured ground with rk = 0 (gully floors, Paul's pose 3) had no placed rock; 13b places boulders and small pieces on the larger of rk and the ground's rock share. The snow line of V3D-04 is likewise coarse: a cell's `snow_line` can be 192 where the drawn ground shows bare rock, so pieces approximate the drawn hold (full to 20°, none from 35°). One shared "what the ground shows" function for both would keep pieces and ground in step.
- **Broad bare domes.** A summit dome of rock texture at gentle drawn slope (Paul's pose 2) stays smooth: the ridge rule (rise above neighbours at 48 and 96 m) does not catch it, and placing crags on every gentle rock slope breaks the coverage targets. A rule for exposed summits (tors) is proposed for 13c.
- **C++ friction.** MultiMesh's instance buffer (20 floats: a 3 x 4 transform by rows, colour, custom data) is documented only in the engine source; shader code lives in C++ strings with no check until run time (a typo shows as a pink material in the headless check, not at compile time); a triangle winding mistake (Godot's front faces are clockwise) showed only in pictures. None blocks C++-only work.
- **Over-cover on isolated rock hills.** With coverage at 854 per mille of steep rock points (target 600 to 800), a small rock hill in grassland (pose range20) reads as a heap of pale blocks; the pieces are lighter than the dark rock ground they stand on. Proposed for the next round: lower `CRAG_P_STEEP` toward 750 and darken the tint toward the ground's measured albedo.

### V3D-13 13b round 2 (r6, bursty varied rock): findings for the design (viewer engineer, 2026-12-07)

- **A geology field is a world input the generator could own.** Round 2 picks rock families from a keyed field of districts (300 to 1,200 m) and pockets (40 to 150 m) computed in the viewer from the seed alone. Since the same field would steer ruins, caves, mines and the look of a region's stone, it belongs in `worldgen` as a stored layer (rock character per district) once P6 derivation starts; the viewer would then read it instead of hashing its own.
- **Tone must come from what Terrain3D draws, not from the generator's classes.** Pieces tinted from `rock_variant` and the colour map looked pale on dark rock ground; reading the imported control map (base, overlay, blend) under each piece fixed it. The viewer frees its images after the import, so placed rock now copies both maps first (64 MB at 4,096 x 4,096 for the control map alone). A shared "ground as drawn" sampler for every placed thing (rock, boulders, cover) would avoid each keeping its own copy.
- **k-free placement rules out 13a's drawn features for large pieces.** C masses may not use 13a's risers (their positions depend on the relief factor), or the crag list would change with `--relief` (T142). Large rock therefore follows the world slope and ridges only; only E block fields read the drawn parts.
- **Streaming cost hides outside the budget.** `queue_free` deletes a MultiMesh node and its buffers at the end of the frame, outside the 1 ms the rock measures for itself; a jump that dropped 30 chunks freed them all in one frame. Frees are now counted (4 a frame) as well as timed. A jump frame still costs about 1 to 2 ms more main-thread time than without rock (9.1 ms worst against 10.0 without, which the first jump dominates).
- **C++ friction.** Each MultiMesh instance's custom data (4 floats) is the only per-instance channel besides colour; the per-piece end distance, texture weights and snow use all eight, so any further per-instance input needs a second buffer or a texture. Large meshes split into more triangles to break flat faces show their facets more, not less; real relief on large masses needs a different prototype construction (displaced, not split).
- **Open after round 2:** a buttress district on an isolated hill (pose range20) still reads as a crown of similar blocks; steep coverage is 250 per mille, at the floor of the 250 to 400 target; districts reach 502 per mille, not the 800 hoped for.

### V3D-13 part 13k: fissures in the ground shading (viewer engineer, 2026-12-07)

- **Context.** Paul asked for larger cracks in the ground texture itself (refs 2 and 4). Spec V3D-13 4.8 r9 adds a fissure network to the rock shader insertion: three warped 3D plane sets (across the strike, along it, the bedding), each plane present per block of the other two by a hash.
- **Finding: a 3D cellular (Voronoi) field gives dashes, not cracks.** The first attempt cut a jittered 3D cell field with the ground; each cell face meets the surface in a segment of 1 to 3 m and a hash per face leaves disconnected dashes. Plane sets with per-block presence (the rule of the existing joints) give long cracks with T junctions and dead ends at the same cost or less. Worth remembering for any later procedural rock (placed pieces, cliffs).
- **Finding: per-pixel 3D lines smear where the surface lies nearly parallel to their planes.** A fade on the angle between the drawn normal and the set's normal removes most of it; at the current threshold (sin² 0.1 to 0.35) a few wide soft bands remain at grazing angles (pose `--at 410 394 --heading 100 --above 1.7`). A stricter threshold is the next step.
- **C++ friction.** All of this is GLSL text in a C++ string patched into Terrain3D's generated shader; the insertion's locals share fragment()'s scope with Terrain3D's own (every local carries a prefix as a precaution against clashes), shader errors surface only at run time in the log, and there is no way to read a compiled shader's instruction count from Godot, so cost can only be estimated by hand or timed.

### V3D-13 13b round 3 (r7, broken terrain): findings for the design (viewer engineer, 2026-12-07)

- **Variety comes from the shader, not from prototype count.** The rock nodes are per chunk and per prototype, so each prototype multiplies the draw calls (and the shadow cascades again); 48 prototypes broke the +10 % call bound. As built, 16 base meshes are varied per instance by a keyed displacement in the vertex shader. A later game-side renderer that batches by material instead of mesh would lift this limit; until then the number of distinct rock meshes is a draw-call budget item, not an art choice.
- **Downloaded rock materials sit beside generated ones.** The pieces use four CC0 Poly Haven materials (`game/assets/rock/`), toned to the ground's rock at each piece. Whether the shipped game keeps photographed rock on pieces while the ground stays on its own set (Q-V3D-13-4) is for Paul.
- **The older boulder models stay pale.** Their tint (`rock_tints_` in `terrain_preview_models.cpp`, and `boulder_buffer_tinted`) comes from the rock variant only; toning them by the colour map like the pieces needs the near task's inputs in `terrain_preview.hpp`, outside 13b's files. Left for a follow-up.
- **C++ friction.** Shader code in C++ raw strings is compiled only at run time, so a typo shows as a Godot error in the log, not a build failure (two in this round); MultiMesh custom data (4 floats) and colour (4) are the only per-instance channels, now all used (ground level, material and weathering, packed texture weights, end distance), so any further per-piece value must be packed into these.

### V3D-13 fissures round 2 and the old boulders' tone (viewer engineer, 2026-12-08)

- **Context.** Paul on round 1 of the fissures (spec V3D-13 4.8 r9): ruler-straight black pen strokes, soft dark smears, little at several poses, a fine net from 131 m, 2 to 3.5 ms in stereo. r11 replaces the network: four warped plane sets (two major to 420 m, two minor to 90 m), the distance to a plane measured along the surface, a groove-first profile; the old pale boulder models take the drawn rock's tone on rock ground.
- **Finding: smears come from the warp, not only from the base angle.** A trace can only wander if its plane is displaced along its normal, which tilts the plane locally; round 1 faded by the angle to the unwarped plane, so warped planes lying close to the surface still smeared. With noise derivatives the warped gradient is known per pixel, and dividing the distance by its projection on the surface gives a constant trace width and an exact fade. Analytic derivatives were cheap only from a texture.
- **Finding: one of the "pen strokes" was r5's joint set.** Its vertical planes aligned across seam rows and drew long straight thin lines on walls; it is now off while the fissures are on. Worth remembering: a straight line on a heightfield wall is almost always a vertical plane with too little wander.
- **Finding: a noise texture costs almost nothing.** Round 1's procedural hashes cost 2 to 3.5 ms; the texture version measured +0.2 ms GPU median on the mountain path and none on the walk path (stereo proxy, three alternating runs each). The GPU budget for ground shading detail is far larger than round 1 suggested; its cost was ALU in hashes, not the idea.
- **C++ friction.** A texture for the patched Terrain3D shader goes in through `set_shader_param` on Terrain3D's material by name (a string in the GLSL text and a string in C++, checked by nothing until run time); the uniform only exists after Terrain3D has re-read the override, so the order of `set_code` and `set_shader_param` matters and fails silently (an unset sampler reads zero: straight cracks, no error).
- **Open.** At the poses s1, s2 and s4 most visible rock is placed rock or rock beyond 300 m, where the major joints are thin; the far view shows few joints rather than none. One wide crack near the camera at pose k4 still reads as a soft dark stroke. Paul's headset judgement decides whether the major joints should be wider or more numerous.

### V3D-13 13b round 4 (r12, seen from afar, many forms, the district's rock): findings for the design (viewer engineer, 2026-12-08)

- **Finding: Godot's visibility range is measured to the centre of a node's box, in 3D.** A MultiMesh node that holds a chunk of instances on a mountain has a box hundreds of metres tall; a range widened by the chunk's horizontal half diagonal (5.4) is too short whenever an instance lies far from the box's centre, and the node switches off while the shader still hands its instances to it. That was Paul's "near the bigger boulders they all suddenly disappear": at quality `vr` the shader's LOD 0 band was halved (LOD scale 0.5) while the node's slack was not, so near a large piece the LOD 1 instance handed over to a LOD 0 node that was out of its own range. The rule for every instanced node: set an explicit box from the instances (`set_custom_aabb`, the shader's displacement included) and widen the range by that box's half diagonal; test the invariant (every drawing representation's node in range) in plain C++ (U224) and on the live nodes (T147).
- **Finding: instanced detail should not read the quality's LOD scale blindly.** The scale halved every rock distance at `vr`, so pieces appeared at half the distance in the headset that the flat pictures showed; the rock now has its own ranges in metres at every quality, which makes the headset match the pictures.
- **Finding: fades by sinking read as things rising out of the ground, and half-sunk pieces read as flat discs.** A dithered fade fixed to the object (hashed alpha in the piece's own frame, cells of about a pixel at two powers of two) is stable in stereo and does not swim; it costs a `discard` in every rock material.
- **Finding: Godot submits every instance of a MultiMesh node in range.** An instance the shader discards (an empty LOD interval, `VERTEX = 0`) still counts its triangles; the longer ranges took the mountain path from 3.95 M to 6.3 M triangles. Ordering each node's instances by reach and setting `set_visible_instance_count` from the camera's distance brought it back to about 4 M with no new draw calls. Godot has no per-instance visibility range; a prefix count is the only cheap per-instance cull, so instance order is a design tool for every instanced layer (trees, cover, boulders).
### V3D-13 part 2: a broken mid-distance dead tree (viewer engineer, 2026-12-08)

- **Context.** Paul in the headset: a bare dead tree "heavily distorted in the midfield", fine up close. It was the Quadra3D tree `qd_dead_blighted_2` (slot 20, "bent arch") at LOD 1 (40 to 150 m): a mess of large flat triangles. All four Quadra3D dead trees (slots 19 and 20) had the fault; their LOD 1 was collapse-decimated by `prep_pack.py` straight from 40,000 to 99,000 source triangles to 1,500, which merges connected twig tubes into sheets.
- **Fix.** `prep_pack.py` gains `lod1_twigs_first` (`pack_jobs.py` `TWIGS_FIRST` 14): before collapsing, the smallest loose bark parts are dropped down to 14 times the budget, so the collapse works on stem and branches at a ratio near LOD 0's. Two derived LOLIPOP dead trees whose LOD 1 came from a pack level of another shape now take LOD 1 from LOD 0's source with LOD 0's pruning seed: `lp_dead_fir_1` (the pack's LOD 2 bark was a bare pole) and `lp_dead_birch_2` (it had lost a stem); their floating parts are dropped before the reduction. Six glb files changed, nothing else (impostors and maps byte-identical); budgets unchanged.
- **Check.** Every model's LOD 0 and LOD 1 side by side in Blender (`~/.cache/the-unmapped/out/v3d13/trees/`), 74 models. New unit test U230 (`gdext/tests/vegetation_lods_test.cpp`): LOD 1's surface area at most 1.15 times LOD 0's (sound models 1.07 at most, the broken ones 1.24 to 1.58) and its box within LOD 0's widened by 0.3 of the height.
- **Finding.** A triangle budget alone hides this class of fault: the broken levels met their budgets and bounds. Surface area against the full model is a cheap, discriminating check for any decimated level; worth keeping for future packs.
- **Open.** The other derived dead trees still take LOD 1 from the pack's own lower level, pruned with another seed, so some branches differ at the 40 m switch (not distorted).

### V3D-13 fissures round 3 (viewer engineer, 2026-12-08)

- **Context.** Paul on round 2: "too thin and light, should be deeper and maybe leverage bumpmapping". Spec 4.8 r12: half-widths 0.10 to 0.40 m (major) and 0.025 to 0.10 m (minor) tapering to hairlines where a trace pinches out, a trough with a floor and two sloped walls in the normal, occlusion by visible depth instead of flat black, a worn lip on both sides, block relief (tone and a few degrees of tilt) either side of a major plane, denser sets, and on gentle ground shorter, narrower major pieces.
- **Finding: parallax for a groove needs no marching.** In the trace's cross-section the trough is two straight walls and a floor, so the eye's ray meets them analytically (two divisions); the per-view `VIEW` gives each eye its own hit, which is the stereo depth cue. Terrain3D's `v_camera_pos` is the main camera's, the same for both eyes: anything view-dependent in a patched Terrain3D shader must use `VIEW` and `INV_VIEW_MATRIX`, not it.
- **Finding: block relief must fade to nothing between planes.** A tone per block jumps wherever the nearest plane changes; weighting it by (second-nearest minus nearest distance) makes it continuous and keeps every tone edge on a crack.
- **Cost.** Alternating `--rock-fissures off`/`on`, three runs each, stereo proxy, `vr` quality, on a loaded machine: mountain path median +0.0 ms (pairwise +1.1, -0.3, +0.2), walk +0.2 ms; within the 0.7 ms budget, so the parallax step stays.
- **C++ friction.** All of this is GLSL in C++ string literals spliced into Terrain3D's generated shader; a typo surfaces only as a SHADER ERROR line in a run's log, never at build time, and the unit test can only count strings. A shader-compile step in the unit tests (Godot's compiler is not available without the engine) would catch these early.
- **Open.** Paul's headset judgement: from 131 m the summit's joints still read as thin dark lines (they are 2 to 6 pixels there); the walls' lit and shaded sides show only in sun, not on shaded faces.

### V3D-13 ground relief: mid-scale normals and fine normal strength (viewer engineer, 2026-12-08)

- **Context.** Paul: "are we using normal maps to sell the terrain roughness?" Spec 4.9 r13: a second insertion in the shader override samples one tileable relief texture (gradient and cavity of a noise height, made in C++ at start-up) twice in world space, at 5.9 m and 25.3 m cells turned against each other, with a strength per ground texture, a slope gate, a footprint fade and a slight darkening of hollows; and Terrain3D's per-texture `normal_depth` raised to 1.2 to 1.4 on mud, forest floor, steppe, sand, scree and rock. `--ground-relief on|off`. No geometry, map or water byte changes.
- **Finding: mid-scale relief must be stronger than it sounds.** RMS slopes of 0.16 and 0.10 (9 and 6 degrees) changed the picture by about one grey level at 30 and 150 m; under the viewer's high sun (39 degrees) and strong ambient light, normal detail reads weakly. Doubled (0.32, 0.20) it shapes rock summits and dry ground without a wet look; on grass (strength 0.35) it is barely visible under the ground cover. A low-sun option in the viewer would make such shading work easier to judge, and is where Paul says it shows; there is none today.
- **Finding: the relief needs no rock.** Tying it to the rock insertion would have lost it with `--rock-shading off`; the patch now takes each insertion separately.
- **Cost.** Alternating off/on, three runs each, stereo proxy, `vr` quality: mountain path median -0.1 ms, walk +0.3 ms (budget 0.5).
- **C++ friction.** As before: the GLSL lives in string literals and is only compiled at run time; the headless check now fails on a SHADER ERROR in the runs with the relief.
- **Open.** Paul's headset judgement; snow carries no relief (drift not tried); the strength table was judged on the high sun only.

### V3D-13 frame cost in the headset and fissures round 4 (viewer engineer, 2026-12-08)

- **Context.** Paul's headset run of the r12/r13 build: own median 6.6 ms, p95 10.4, 610 frames over 11.1 ms (the build of r11: 4.5, 6.7, 1). Every one of the three additions had measured under 0.3 ms on the virtual-display bench.
- **Finding: the old bench measured the wrong places, not the wrong resolution.** The stereo proxy already draws the headset's 2368 × 2536 eyes; the mountain path simply never stands over the scree and block districts where the cost was. A bench made from the headset trace itself (the worst still poses as a synthetic trace, replayed with `--replay ... --replay-speed frames --stereo-proxy`) reproduces the ordering: r11 7.1 to 8.2 ms, r12/r13 11.5 to 14.0 ms. Proposal: every headset trace's worst still poses become bench poses by default (a `--trace-poses` option that writes them), instead of hand-made paths.
- **Finding: GPU time on a shared laptop GPU is noisy.** In a 1600 × 900 window the frame rate was 35 fps and the GPU's clock wandered (GPU time of one still pose varied 6.6 to 12.4 ms within seconds); another engineer's runs on the same GPU add more. A small window (640 × 360, the eyes unchanged), the 10th percentile per run and the median of four alternating rounds gave usable numbers (still ±0.5 ms). A locked clock (`nvidia-smi -lgc`, needs root) would help; the lead could ask Paul.
- **Finding: the cost was the placed rock's instance order.** Ordered by reach from the node's box centre, a camera near the middle of a 256 m chunk drew every LOD 0 piece of it (collapsed in the vertex shader, still processed, in every shadow cascade): 6.6 M rock primitives, 3.8 to 5.1 ms. Sorting each node's instances by camera key and drawing the prefix (spec 5.0d) brings it to 1.8 M with the same look. Fissures cost 0.3 to 1.5 ms and the relief up to 0.9 at those poses; coarse-first searches and reads only where drawn cut them. After the cuts: +0.3 to +0.7 ms over r11 at the four poses.
- **Fissures round 4 (spec 4.8 r13).** The crack's own material replaces the rock texture inside a resolved groove; three sets with one drifting direction per area, irregular gaps, short oblique cross cracks ending at joints, empty stretches; the hard square cuts were r11's deliberate steps at other sets' blocks (removed); the soft curved band was a bedding seam seen up close (faded in from 10 to 25 m).
- **Pale patches (Paul's shot 5).** Not placed rock: ground-kind texture patches (they go with `--ground-kinds off`). For the ground-kinds owner.
- **C++ friction.** Godot's MultiMesh has no partial buffer update or per-instance cull, so the camera order re-uploads a node's whole buffer and keeps a CPU copy of it; GLSL still lives in C++ strings and fails only at run time (`SHADER ERROR` in a log); a CPU mirror of the shader's hashes and warps (for U227) has to be kept in step with the GLSL by hand.
- **Open.** Paul's headset verdict on both; fissure density from 41 m (fewer than round 3 by design; one constant, `FISSURE_JOINT_KEEP`, to raise); the groove walls read clean and smooth up close.

### V3D-13 trees on mountain slopes and a lower snow line (viewer only, 2026-12-08)

- **What.** Spec `docs/specs/v3d-13-mountains.md` 4.10, `gdext/src/terrain/alpine.*`: a per-mountain frame (foot and summit from a 96-cell window) gives each cell a relative height t; the tree line wanders (noise, shelter, north aspect); trees thin from t 0.50, are sparse stunted conifers and dead trees from 0.75 and stop at 0.90; shrubs go 60 per mille higher. Slope rule on the drawn slope: full to 32 degrees, none at 45, shrubs to 49. Never on cliffs, scree, wet gully floors or bare slab (control-map ground kinds). A forest-floor soil patch under trees on rock ground. Snow line lowered by `SNOW_LOWER_PM` 100 (a tenth of the mountain's height), lower in hollows and on shaded aspects, patchy at its edge, none above 50 degrees. `--tree-line on|off`. No `worldgen/` change, no water byte change.
- **Finding: why the slopes were bare.** The vegetation rule `rock >= 128` (world slope about 40 degrees) is only about 19 degrees drawn at relief 0.4, so it removed trees from nearly every mountain slope; and the upper mountains are alpine, heath and moor ground with little timber, so the species table offered no trees there either. The viewer now judges slope on the drawn surface. The generator's `rock` layer remains a world-slope quantity; a drawn-relief aware vegetation rule may belong in P6 derivation.
- **Numbers.** Mountain trees per height quarter, foot to summit: 20722, 21237, 924, 48 before; 49116, 71816, 11056, 245 after. Stereo proxy, alternating three runs: mountain path GPU median +0.3 ms, triangles +0.13 M, draw calls 2201 to 2736; walk path GPU -0.2 ms, triangles +0.04 M.
- **Open.** The steep faces of high massifs stay bare (correct by the slope rule, but large); a sheltered-spot rule above the tree line is a noise and aspect proxy, not a computed shelter; Paul's headset judgement.
- **C++ friction.** None new: tuning constants still need a rebuild per picture round, since there is no data file for viewer tuning; a TOML-backed viewer tuning file would cut picture rounds.

### V3D-13 r15: leaf litter only under groups of trees; stilted dead trees sunk (viewer engineer, 2026-12-08)

- **What.** Spec `docs/specs/v3d-13-mountains.md` 4.10.3 and 4.10.5 (r15), from Paul's headset review. The forest floor of r14 is replaced by leaf litter only in broken patches under and around groups of the placed mountain trees (a kernel sum of every tree candidate, noise at 10 and 3 m), written into the control and colour after the far tier; elsewhere the ground is r13's again (rock, fissures, scree, turf). The trees read the rock discounted by r14's share, so the same trees stand (mountain trees per quarter 49042, 71695, 11034, 243 against 49116, 71816, 11056, 245). The stilted Quadra3D dead trees and `yg_dead_oak_1` carry `ground_line_cm` in the manifest.
- **Finding: the ground and the trees are a cycle.** The trees read the drawn control (bare ground), and the litter reads the trees, so the litter is a second pass over the finished control and colour maps (about 120 ms at 1024). In the game runtime this argues for keeping "what the ground is" (rock, scree, soil) and "what is drawn on it" (litter, snow edges) as separate layers, so placement reads the first and decoration the second.
- **Finding: model ground lines belong to asset preparation.** The floaters were found only by measuring LOD 0's bark per slice; V3D-11's root heuristic sees no line in stilt roots. `ground_line_cm` is in cm at the slot's size (the model scaled to its slot's height), which made a first guess in model units a no-op. The preparation step (`gdext/tools/vegetation_prep`) should compute and write each model's line; the asset list's source (`variants.json`, outside the repository) does not carry these values yet, so a regenerated manifest would lose them until it does.
- **C++ friction.** None new. Identifying which model draws a given tree on screen took several picture runs and a temporary log; a debug option naming the model under the crosshair would cut that.

### V3D-13 r16: the 3D viewer after P1-07, `--relief 1` is the true surface (viewer engineer, 2026-12-09)

- **What.** Spec `docs/specs/v3d-13-mountains.md` section 16. The preview keeps the relief reading (a stored unit read as a decimetre) as the one frame its rules work in, reached only through `relief_mm` in `gdext/src/terrain/terrain_data.hpp`, which is built on `worldgen::height_mm`; `Relief::k` = 0.4 × `--relief`, so the default draws `height_mm` and gives, bit for bit, what `--relief 0.4` gave before (T143's field, control and colour hashes on seed 43 are the pre-P1-07 viewer's at 0.4). `--relief` ranges 0.75 to 2.5; `vr_view.sh` adds none. Texts go through `height_text` and the three-argument `format_layer_value` (P1-07 audit A3 closed: the 2D hover reads the water code from the elevation when a world has no water layer).
- **Finding: the frame, not the unit, is what the rules need.** Section 15 of the V3D-13 spec planned a `HEIGHT_CAL_PM` of 400 and a scaled copy of every viewer constant. Mechanism (b) made that unnecessary: the generator itself still tunes in the relief reading, so the viewer's thresholds keep their numbers and only the drawn scale moved. A future runtime that needs true slopes (walking, the character) should take them from `height_mm` explicitly and keep the placement rules on the relief reading, or the two will drift.
- **Finding: earlier checks were written against k = 1.** The terrain check's own copies (T2, T4, T6, T43, T44, T52) compared drawn heights with unscaled formulas; they now map their own heights through the run's relief or read the unrelieved band. No bound was changed.
- **C++ friction.** None new.

### V3D-13 r17: the first headset flight over 2048, far cards, trees on streams, stones, frame cost (viewer engineer, 2026-12-09)

- **What.** Spec `docs/specs/v3d-13-mountains.md` section 17, with the rules in `v3d-09-vegetation-variety.md` r3 (far cards) and `v3d-12-water.md` r18 (water filter, stones). Far dead trees take their model's bark tint and every card class a measured brightness; trees and cover keep off a stream's level side over a low bank (38,591 of 5.83 M tree candidates at 2048, 6,426 of 1.25 M at 1024); the stone cap scales with the map's area; the trace summary names `--relief 1`.
- **Finding: a far tier must be matched by measurement, not by colour rules.** Every earlier tuning of the cards matched albedo (texture means and tints), and each was right in its own terms, yet the cards drew 1.34 to 3 times as bright as their models: a separate colour rule for one class, a tint applied twice, a clamp on one side only, and the lighting of bent-up card normals. The check that settles it is cheap: one view rendered with every tree a model and again with every tree a card (`--impostor-scale 2000` and `100`), and the luminance of the pixels that differ. Proposed: make that comparison a standing check per class and world size, so a future asset or light change cannot reopen the step.
- **Finding: the water filter read the model, not what is drawn.** The tree rule used the strip's half width while the ribbon draws its sides level out to 2.5 m past it on a low bank. Rules that keep things out of drawn geometry should read the drawn extent; a wide white strip on flat ground stands 0.4 to 0.7 m over its banks on 7 to 8 % of section sides (V3D-12 r18 B), which is the deeper fault behind Paul's shot 3 and needs a decision on the strip's cross-section (carve a bed for every wide strip, or let its sides fall to the ground from the half width).
- **Finding: caps written for 1024 silently thin a larger world.** The stone cap kept 43 % of 2048's stones. Any count cap in the viewer should be per area (or per drawn range) unless it bounds memory; the others found by grep (`instance_cap` 1,000,000 at vr, tile caps per 64 m) are already per area or per tile.
- **Frame cost at 2048 is not the problem it looked.** With the stereo proxy and nothing else of ours on the GPU, the four poses of the headset trace take 3.5 to 5.4 ms GPU (median of three rounds), the 1024 reference 6.3 ms; the headset run's 543 frames over 11.1 ms came from GPU sharing. A per-class card brightness only centres the far/near match: at a 1024 alpine view the conifer cards draw 0.71 of their models where at the 2048 view they draw 1.01. A card lit with the model's own averaged normal response (baked lighting terms per view angle) would be the real fix; proposed for a later stage.
- **C++ friction.** Identifying what draws a given spot still takes temporary C++ (a probe of meshes, filter inputs and a 0.5 m map of water layers round the camera, removed before commit); a debug option that names the node, LOD and model under the crosshair would cut that to one run. Each 2048 picture costs about three minutes of load, which bounds the picture rounds.

### V3D-13 r17: the floor of mountain stands in four kinds (viewer engineer, 2026-12-09)

- **What.** Spec `docs/specs/v3d-13-mountains.md` 4.10.6, `gdext/src/terrain/alpine.*` and `apply_mountain_litter` in `detail.cpp`. Paul liked the mossy rock under the conifers (texture 8, `coast_sand_rocks_02`, drawn there by the ground kinds' turf patch) and asked for it wherever trees stand, with variants. A floor now covers every mountain stand, sparse ones included (a 20 m tree sum with a fraying, noisy edge), in four kinds from existing texture slots: thin moss with rock showing (7), mossy gravel (8), moss and litter (8 with 3 or 2), litter (3 needles, 2 leaves by the trees' V3D-02 kind). The kind follows the trees' density plus a 48 m noise, so a stand has no single floor. r15's litter rule is no longer drawn. No new texture: 14 of Terrain3D's 32 slots stay free.
- **Numbers (seed 42 at 1024).** 908,501 vertices at least half covered (r15: 35,976 with litter at least half): thin moss 366k, mossy gravel 429k, moss and litter 91k, litter 22k. Tree counts unchanged. The pass takes about 0.58 s at 1024 (r15: 0.14 s) and 3.4 s at 2048, on one thread.
- **Open.** Paul's headset judgement; thin moss and mossy gravel are close relatives from a distance; ground cover now follows the floor's ids (heath and moor tufts on it); the 2048 load cost (the pass could run in bands on the detail threads).
- **C++ friction.** None new; finding a pose that shows a given rule still takes a log line written for the purpose (the pass logs its densest and its highest sparse cell).

### V3D-13 fissures round 5: narrow cracks only (viewer engineer, 2026-12-09)

- **What.** Spec `docs/specs/v3d-13-mountains.md` 4.8 r14, after Paul's headset verdict on round 4 ("just the narrow dark cracks rather than these big ones"). The wide groove, its wall, floor and dust materials, the lip, the chipped edges and the parallax step are gone. Every fissure is a crack 2.4 to 10 cm wide (most under 5 cm) whose dark core replaces the rock texture by its exact pixel coverage, with a soft darkened shoulder that tilts the normal slightly. Round 4's pattern is unchanged; the joints are a little denser (keep 0.80, parallel cracks 0.50).
- **Finding: the saw-teeth came from texture filtering, not the groove.** GPU bilinear filtering has only 8-bit weights. The 160 m area warp spans 40 m per texel of the noise texture, so it moved every trace in slices of about 16 cm with jumps of centimetres. Those were the stepped edges and the floating strip up close, and they stayed on the narrow cracks until the shader filtered the coarse samples itself (four texel fetches). Any coarse noise read from a texture and used for sub-centimetre geometry needs this.
- **Trade-off.** From 131 m the joints are faint fine lines, not round 4's strokes: a 10 cm crack is under a pixel there. If big faces need structure from afar, that has to come from something other than the cracks (block tone, ledges).
- **Cost.** Bench of `k4/bench` (two alternating runs, GPU ms at the four poses): round 4 6.37, 5.36, 6.75, 5.08; round 5 6.44, 5.38, 6.38, 5.15. Equal within noise: the removed groove paid for the exact filter.
- **C++ friction.** None new. A constant `INV_VIEW_MATRIX` check failed because Terrain3D's own shader uses it: text checks on a patched shader must name the inserted line, not a bare identifier.
- **Open.** Paul's headset verdict; the faint look of big faces from afar.

### V3D-13 fissures round 6: a least width on screen (viewer engineer, 2026-12-09)

- **What.** Spec `docs/specs/v3d-13-mountains.md` 4.8 r17. Round 5's narrow cracks thinned and paled below a pixel, so they were almost gone from the middle distance. Now a crack's core is drawn at least 1.75 pixels wide for joints and 1 pixel for the minor sets, as an exact box coverage. Joints keep full darkness to their far fade (250 to 420 m); the minor sets pale with their true width. A widened weak trace is gated, not greyed. Every set fades where a pixel across its trace exceeds 0.45 to 0.9 m, and the shoulder shows only where it spans a pixel. Up close nothing changes.
- **Finding: the summit dome had no joints at all.** The faint lines seen from 131 m were the bedding seams. The dome's face lies near the joints' planes, and the angle fade (0.60 to 0.80, from the smear days of round 2) removed every joint there. Since round 5, widths are measured along the surface, so such a trace is a line, not a smear; the fade is now 0.35 to 0.55. On a dome the traces then read as stacked chevrons, close to contour lines. That is geometrically right for vertical joints, but Paul should judge it.
- **Cost.** One alternating bench run, stereo proxy (GPU ms at the four poses): round 5 6.43, 5.36, 6.44, 5.21; round 6 6.51, 5.41, 6.38, 5.07. Equal within noise.
- **C++ friction.** None new. Finding which term hid the joints needed a debug build that painted the pattern's inputs as colours, and each such probe is a rebuild. A runtime debug view of the shader terms (a uniform switch) would make such diagnoses one run.
- **Open.** Paul's headset verdict; the chevron look on domes; gentle ground, where the joints' strength follows 9 m noise, can show short dashes from the middle distance.

### V3D-13 r18: rock tone, far trees against the sun, low branches (viewer engineer, 2026-12-10)

- **What changed** (spec `v3d-13-mountains.md` section 18): the rock models take the hue and brightness of the drawn ground under them on every ground, with snow on their upper faces by the ground's snow share; far tree cards are dimmed by up to 15 % when seen against the sun; a tree whose low branches would pass into the slope is drawn with another variant of its slot or, if none clears, not drawn (seed 42: 1.5 % and 0.43 % of trees at 1024, 0.6 % and 0.17 % at 2048).
- **For Paul.** The tree of the shot is dropped, not replaced: every variant of its slot spreads low, and a conifer in its place cleared almost nowhere. If dropped trees on steep slopes show as gaps in the headset, the alternative is a manifest list of high-branching broadleaf variants to draw there.
- **C++ friction.** A spatial shader's `fragment()` cannot read the directional light's direction; only `light()` can, and writing `light()` means re-implementing Godot's lighting. The sun's direction therefore goes in by a global shader uniform that the extension must register at run time (`global_shader_parameter_add`, once per process) and set whenever the sun moves. Global uniforms registered from code are not listed in `project.godot`, so a scene opened in the editor without the extension shows a shader error.

### V3D-12 r19: pools on the drawn ground, canyon ends (viewer engineer, 2026-12-10)

- **What changed** (spec `v3d-12-water.md` r19): Paul's slabs with straight edges, square corners and a step between two levels (2048 headset run) were pools flooded on the ground before the canyons, cut beds and sunk beds were carved, and canyon floors that stopped in a square cross wall. Each pool is now re-levelled on the drawn ground (no higher than what it would spill into; drained by a canyon held lower through it; its own outflow fades out), and a canyon's floor narrows to its stream over 12 m at both ends of its run. Seed 42 at 2048: pool edge vertices more than 0.10 m over the drawn ground fell from 1,249 of 4,708 (26.5 %) to 120 of 3,987 (3.0 %); at 1024 to 96 of 1,801. 37 of 320 pools lowered at 2048, 2 removed. New terrain check T174.
- **Not changed, for Paul: the bank sheet (r18 B).** The fourth pose (`--at 910 1627 --heading 54`) is a wide white strip's level side over a low bank, not a pool; fixing it changes a ribbon's cross-section and needs the decision r18 B asks for (sink wide strips whatever their speed, or let a side fall to the ground from ±hw).
- **C++ friction.** None in Godot itself. Diagnosis needed a way to see one water node alone; that is now the environment variable `UNMAPPED_WATER_ONLY` (Inland, Ribbons, Sheet), read in C++, since a scene without scripts cannot toggle nodes from the editor at run time. Every look at a change is a full rebuild plus a headless render of about three minutes at 2048.
- **Numbering.** T140 was already taken by the rock checks of the other worktree; the new check is T174. Test ids collide easily between parallel worktrees; a reserved range per engineer would avoid renumbering at merge.
### V3D-13 r20: stretched texture on steep faces, tent peaks (viewer engineer, 2026-12-10)

- **What changed** (spec `v3d-13-mountains.md` section 20): the stripes on steep faces and the streaked snow came from Terrain3D v1.1.0 itself, not from a material without a steep path: it chooses top-down or side projection per control vertex from a one-sided normal (the vertex and its +x and +z neighbours), so on a face a few vertices wide some vertices draw it top-down. The viewer's shader override now decides per pixel from the drawn triangle and dithers between the two projections over 40.5 to 47.2 degrees. Crests of the mountain frame are lit with a normal smoothed over about 50 m; heights and silhouettes are unchanged.
- **For Paul.** The summit rounding is lighting only and modest; small tents made by the fine detail noise (smaller than one 16 m cell) are not reached. Rounding the drawn heights would move every reader of the ground (crags, trees, the foot, the pick) and was not done.
- **Upstream.** The one-sided normal in Terrain3D's projection choice is worth reporting to the Terrain3D project; the fix here is a text patch of its generated shader with seven anchors, which a Terrain3D upgrade may break (the viewer then warns and draws Terrain3D's own projection).
- **C++ friction.** A Godot shader function other than `fragment()` cannot read `FRAGCOORD` (the shader fails to compile, and Terrain3D's terrain then draws untextured with no error from the extension's side); per-pixel values must be passed in as parameters. Blending two projections cost 0.2 to 0.3 ms GPU in stereo even when only a narrow band of pixels took both, so the choice is dithered instead.

### V3D-13 r21: steep projections without sparkle (viewer engineer, 2026-12-11)

- **What changed** (spec `v3d-13-mountains.md` 20.4): r20's screen dither between top-down and side projection is gone. Near the camera (to 20 m, fading by 35 m) the projections are sampled and blended by slope, and the two side directions either side of Terrain3D's 45 degree snap are blended by the face's angle; farther away the choice is a switch against a world-anchored noise. The speckle and fans of streaks had a second cause: the face normal came from the screen derivatives of the world position, whose float steps (half a millimetre at 4 km from the origin) made it noisy per pixel within a few metres of the camera; it now comes from the view-space position. Measured sparkle (residual after removing parallax, band against plain rock): 3.0, 3.4 and 2.1 times before, 1.3, 1.65 and 0.8 after.
- **For Paul.** The cost is 0.3 ms GPU in stereo at both bench poses (aim 0.2) and 0.5 to 0.7 ms at the two close poses. Most of it is structure, not the second sample: with the near blend switched off (the world-anchored switch everywhere) the cost measured the same, and the loop around Terrain3D's reads alone is about 0.1 ms; getting under 0.2 likely means patching the projection into Terrain3D's function body instead of looping around its calls. The straight-edged panel of the headset shot could not be framed in a flat view at its pose; the direction blend is continuous across the snap, so it should soften, but it needs a headset look.
- **C++ friction.** (1) A Godot spatial shader's world position (`v_vertex` in Terrain3D, `MODEL_MATRIX * VERTEX` in general) is single precision, so any screen derivative of it near the camera is noise at world sizes over a kilometre or two; derivatives must be taken of `VERTEX` (view space) and turned with `INV_VIEW_MATRIX`. Nothing warns. (2) Godot gives no way to see a shader's register count or occupancy; the cost of a structure (a loop around Terrain3D's texture reads costs about 0.1 ms in stereo even with one iteration; duplicating the reads for a fast path costs more) can only be found by benchmarking variants, each a rebuild or a text substitution and a ten-minute bench. (3) Measuring sparkle needs the camera nudged by centimetres; `--at` takes whole cells, so the viewer now prints its start (`TerrainPreview: start X Y Z heading pitch`) for `--at-m` and `--alt`, and at one pose the walking floor jumps 2 m within 2 cm (a model's top), so that pose is nudged upward instead.

### P6-03 Road network as built: schema 22, lead rulings L-N1 to L-N9 and R-1, Paul's later answers (lead, 2026-12-13)

Spec `docs/specs/p6-03-road-network.md` r2 (as built) holds the detail. This entry records what the design conversation should know. It supersedes the entry "P6-03 road geometry" of 2026-12-11 where that says a road stays in its recorded regions and never crosses water.

- **Schema 22: the road network.** Table `road` (spec 13.1); `points` is a chain of direction steps between 16 m cells; kinds road, pass road, trail and sea route; the meta keys of spec 13.4 (among them `routes.bridge_cells` and `routes.shared_ground`); an empty world is 56 pages. No history byte changes: the stage only derives.
- **Roads in cells, smoothed in derivation.** The stored line is a chain of cells, smoothed by integer rules with keyed draws (stream 162); the runtime may smooth further. A finer stored geometry would need a plan-unit exception like P6-08's.
- **Ground under roads does not change with the year.** Every road and trail that ever existed is levelled by its width class; old roads stay as beds (Paul's Q-P6-03-3; his wish for the 3D view: old roads broken down, their bridges in ruins).
- **Trails.** Neighbouring settlements that stood together and that no road joins get a trail (at most three each, within 2.56 km), drawn while both stand; derived, never history.
- **The tuning kind `derive`** is adopted and required (L-N3), with its first id `routes` (`game/data/derive/routes.toml`); it enters the content hash.
- **World report v4** has the first derived section, `[routes]`.
- **Lead rulings.** L-N1: the first tier of the route search does not read `walk_area`. L-N2: the count of untraced trails, the bridge limit and the shared-ground switch are stored in `meta`. L-N4: a long way round inside the allowed ground is accepted. R-1: a history that lacks a road's building row is reported by the reader as the implementation does (the first row that shows it). Tier 4: a road with no route under the first three tiers may use any land cell; two ends on different land bodies with no bridge stay untraced and counted. L-N5 (lake strait bridges of 8 cells) is superseded by L-N8. L-N6: roads and trails are smoothed so they wind (typical road 1.1 to 1.3 times the straight line, Paul's Q-P6-03-5).
- **L-N7, roads across realm land** (Paul's Q-P6-03-4): a road may use its recorded regions and any region held, in the year it was built, by its builder or a realm allied with the builder. Paul, 2026-12-12, on whether a vassal's or overlord's land should count: "I can see it either way, lets leave it as it is" (it does not count).
- **L-N8, long bridges** (Paul's Q-P6-03-6): a bridge is a straight run of up to 156 cells (2.5 km) of lake or sea that lands on a different land body. Paul, 2026-12-12, confirmed that a bridge is used only where the two towns have no land route at all ("That sounds right"); it is never a shortcut round a bay, and trails never use one. Open design note, unchanged: an island further out than 2.5 km would need a harbour and sea lane from history, which is closed.
- **Joining roads (look rounds three and four).** Paul, 2026-12-12, on crops of two roads running side by side: "they should be merged into one road"; on mountain stair steps: "caused by the mountain so maybe its less egregious". As built: a later road runs on the cells of an earlier road where it would have run beside it. **L-N9 (lead ruling, accepted by Paul on 2026-12-13):** a cell of an earlier road is allowed ground for a later road or trail whatever region it lies in, and a road may leave its allowed regions only on such cells; the tuning field `shared_ground` (1 as shipped) switches it off. This is a narrow exception to L-N7, made because the alternative is two roads hugging a border side by side.
- **Paul, 2026-12-13, on L-N9 and the critic's remaining flaws:** "I'm fine with these as they are. The problems flagged seem minor. In fact I think it's expected that roads and trails in rough areas would jog around and try to find the path of least resistance. This should particularly be true for roads going up to the dwarven kingdoms, maybe even switchbacks could be necessary". So jogs and switchbacks in rough and mountain ground are wanted character, not a flaw to smooth away.
- **After validation (2026-12-13).** Target RN5 (road cells on shared ground) is restated from 50 to 400 per mille to 50 to 500: joining side-by-side roads raised the median from 327 to 406, 427 and 449 (seeds 0 to 99, 100 to 199, 2048), which is the effect Paul asked for. A twenty-first cross-compiler hash case, `p6-bridge-1024` (seed 57), holds lake bridges, which the sea case (seed 63) lacks; no seed of 0 to 199 has both a lake bridge and a sea route. No bridge over the sea occurs in 205 worlds, so the sea half of L-N8 is covered by fixtures only.
- **Known flaws carried** (spec section 32): straight coast legs where the grade limit and the cost cap forbid a bend; switchback stair steps and square jogs in mountain ground; short braids of old roads near junctions; roads hugging a region border; roads faint on warm-coloured realms.

### Merge gate in two levels (2026-12-13)

- Date: 2026-12-13
- Problem: a stage's tests took about six and a half hours locally on the five Linux presets and three to four hours of CI. Across about 40 merged stages the debug presets found one generator defect (FA-04's `by_charge` index), the sanitizer none, and Windows debug one compile failure (`/bigobj`, P6-02) and several timeouts.
- Proposal for the design doc (section 13, "Merge gate" and the validation specialist's step): two levels, as written in `CLAUDE.md`, "Merge gate". Every stage: the full suite on one release preset and the sanitizer preset, the stage's own entries and the golden entries on the other Linux presets, the world hashes across the Linux presets, the CI scope `stage`, the determinism audit, and images or a report. End of each phase: every preset in full, the slow suites, the viewer checks and the CI scope `full`.
- Status: decided by Paul, 2026-12-13 ("Yes, go ahead starting with P6-04"). The two Linux debug presets build at `-O1 -g` with assertions on; no world byte moves. The lead's choices within it: the slow suites, the Windows viewer job and the sanitizer job are not in the CI scope `stage`.

### P6-04 Sites and dungeon records as built: schema 23, lead rulings L-S1 to L-S13 (lead, 2026-12-14)

- Date: 2026-12-14
- Problem: design sections 5, 6 and 7 name battlefields, tombs and dungeons derived from history, and one `site` table with a `layout_seed` column, but give no rules for where they lie, who gets a tomb, or what makes a dungeon.
- As built (spec `docs/specs/p6-04-sites-dungeon-records.md` r4; generator 0.46.0, schema 23, world report v5):
  - **Schema 23.** Tables `derived_site` (kinds 11 battlefield, 12 barrow, 13 tomb, 14 grave, 15 ruin), `site_layout`, `dungeon` and `event_site`. An event's place is a join table (`event_site`), not a column on `event`.
  - **L-S1, a deviation from design section 6 and the P6 overview:** derived sites and layout seeds live outside history's `site` table, which is frozen since P6-02; the two tables share one id space and one kind code space, and `SiteIndex` gives the runtime the single list the design describes. Reason: every history table and older golden value stays byte-identical. The design may keep its single-table description as the logical model.
  - **Where a battle was fought:** at the pass, the built way, the landing or the settlement its record names, else near the seed cell of its region; every battle leaves a battlefield, and barrows when at least 400 died or a named figure fell.
  - **Who gets a tomb:** rulers and casters; anyone else a grave, and only when buried with an artifact (L-S2, L-S5, L-S6). The tombs of one settlement share one burial ground (L-S9), which P6-09 may plan as one necropolis.
  - **What is a dungeon (for design 5 and 7):** a fallen fortress or town, a monster's lair, a deep mine, a cult sanctum, and a tomb or barrow only when something is inside (L-S7). Inhabitants and goals are read from history at its end and never invented.
  - **The restless dead (L-S8),** a new inhabitant: a corrupted figure who never cast the relic out, someone buried with an evil relic, the fallen of a Butcher's battle.
  - **A hoard lies in its monster's last lair (L-S10);** mines no longer carry hoard goals.
  - **Markers (L-S12, L-S13):** derived sites are outlined, not set on a white plate; the battlefield is a small red blade.
  - Other rulings: L-S3 ("cell in its region" for derived sites only), L-S4 (two reader messages joined), L-S11 (levels count what is inside).
- Targets restated by the lead after measurement on 200 worlds: dungeons with an inhabitant or a goal at least 25% (from 40%; measured 30%); relaxed placements at most 5% (from 3%); a cult-sanctum dungeon in 30% of worlds pooled; an artifact goal in 25% of worlds pooled (from 50%; measured 28%), with any goal in at least 95%.
- For the design conversation: 70% of dungeons are empty (fallen fortresses, abandoned lairs, mines), which the lead reads as fair ("an empty ruined town is a fair dungeon") and which the runtime's own population of dungeons may change; whether more artifacts should end as a dungeon's prize (Q-P6-04-8); the single-table description of design 6 (L-S1).
- Status: built and merged 2026-12-14. Paul's questions Q-P6-04-1 to 8 are open; the build follows the recommendation of each.

### The digest of 2026-12-13 applied to the design doc; what Paul's answers mean for the build

- Date: 2026-12-15
- From: lead
- Design section: 5, 6, 7, 9, 12, 13
- Problem: the second digest (`proposals-digest-2026-12-13.md`) was waiting for the design conversation.
- Applied: the design agent applied Part A (commit fc96af37, working doc revision 270) and Paul answered Parts B and C (commit e0dc46ae, revision 286). `design.md` is current to 2026-12-13; the entries after the digest (P6-04, P6-05, P6-04a and Paul's answers to them) wait for an addendum.
- Paul's answers that give the build work, each still to be placed in a stage by the lead:
  - A ferry crossing is derived for a recorded road to a town farther offshore than a bridge can reach; history is not changed. It replaces the earlier note that such a town would need a harbour and sea lane from history. Today no default world has an untraced road, so it is a rule for the rare case; it changes table `road` or its checks, so it needs a spec and a version bump.
  - A stored layer of rock character per district, written in P6 derivation and owned by the generator; the 3D world reads it and it may steer ruins, caves, mines and building stone. A new item for P6, not in the overview spec's ten stages.
  - The hostility of an uncovered cult's exiles to the realm that cast them out is a quest hook (P6-07), with no change to history.
  - Large art files move out of the repository into versioned archives pinned by SHA-512 and fetched by a script (hosted on Paul's Dropbox for now, mirrored to GitHub Releases before a public release). A build-engineer task shared with the 3D track; not started.
- Paul's answers that need no build work: 1024 stays the default world size and 2048 an option (closes Q-V3D-13-7); noble houses are written by the enrichment pass; "typically three to eight" recorded rulers stands; the headset figures; the rarity floor restated (at most one world in 100 below 5 rare items, none below 3) and the bloc rule restated (growth by conquest and vassals up to four fifths), both to what the build measures.
- Status: recorded. Paul has asked the WOODLAND author for the written confirmation (Q-V3D-08-11 stays open until it comes).

### Paul's answers of 2026-12-15: the two new P6 items, mark sizes, art archives, layout references

- Date: 2026-12-15
- From: lead; decided by Paul ("I agree with all the recommendations")
- Design section: 5, 7, 13
- The derived ferry crossing goes into a small follow-up to the road network; the stored rock character layer is a stage of its own before P6-08 settlement plans, so that plans can read it for building stone.
- A raid's land mark is sized by its dead, like a battlefield's, and a refuge's by how long it stood; it rides with the next stage that touches marks.
- The large art files move to archives outside the repository after P6 closes.
- Thin dungeon worlds and the undead share of dens (Q-P6-04a-7) wait until the quest hooks are in place; it is the item that concerns Paul most.
- References for town and dungeon layout, found by Paul: MapGenerator (probabletrain; tensor-field streets), TownGeneratorOS (watabou; wards, walls and gates), Azgaar's Fantasy Map Generator, donjuan, @halftheopposite/dungeon, jamis/dnd-dungeon, Mipui. The lead's reading: references for method, reimplemented in our integer C++ and never copied or linked, since stored plans must be byte-identical and the project is MIT. The P6-08 spec writer reads the first two and verifies every licence.
- Status: recorded. The addendum `proposals-digest-2026-12-15.md` carries the entries since the last digest to the design conversation.

### Placed chronicles in P6-07, and books scattered through the world (Paul, 2026-12-15)

- Date: 2026-12-15
- From: Paul, on the lead's proposal
- Design section: 5, 7, 9
- Problem: the books history records are casters' spellbooks only, and the design doc leaves lore books wholly to the runtime, so no lore book has a place in the world file that a quest can name.
- Decision: Paul: "Yes, add placed chronicles to the P6-07 plan as well as later we should have generated lore books and other books scattered around for the player to find."
- The lead's reading: (1) P6-07 derives a table of great chronicles (such as a realm's annals at its capital or in its ruins, an order's roll of battles at its seat) from the frozen record, and a quest hook may name one; history is not changed. (2) Generated lore books and other books, found lying about in towns, homes and dungeons, are runtime or enrichment work after P6; they read the world file and are not stored in it. The other books are tales, songs, craft manuals, letters and diaries, and some may be wrong or biased about history (offered by the lead; Paul, 2026-12-15: "exactly what I had in mind (tales, etc)"). Their rules are still to be designed.
- Status: decided; (1) goes into the P6-07 spec, (2) waits for the milestone that fills interiors.

### P6-06 spellbooks: Paul's answers (2026-12-15)

- Date: 2026-12-15
- Raised by: the spec's questions Q-P6-06-1 to 4, decided by Paul ("All the recommendations sound good")
- Design section: 5, 6, 9
- The books of a sacked library are carried to the sackers' capital if it still stands, and those copies are otherwise lost; no book is lost entirely (one copy survives in the ruins of the tower where it was written); a world whose history wrote no book (2 of 200 measured) has no placed spellbooks; a caster's tomb holds the caster's last book only.
- Status: decided, as built by the spec.

### Schema 26: spellbooks (P6-06), as built (2026-12-16)

- Date: 2026-12-16
- Raised by: the lead, at the merge of P6-06 (hard rule 7)
- Design section: 5, 6, 9
- Schema 26 adds table `spellbook (id, book, place, state, site, settlement, from_site, event)`, derived after history by the stage `spellbooks`: one row per copy of a book history wrote, at the tower or library where it was written, in its author's tomb (the last book, as the tomb's dungeon goal), at the house of a college or coven its author founded or that had a chapter in the library's town, at the temple of a lore following and at the sanctums of the following its realm held, or, from a sacked town, at the sacker's capital. Every book has a copy. No history byte changes. World report v8 (`[spellbooks]`).
- Readings SB-R1 to SB-R6 are in section 18 of `docs/specs/p6-06-spellbooks.md`.
- Lead rulings. L-B1: reader check SP6 and invariant 3 apply only while `spellbooks.tomb_copy` is 1. L-B2: `most_at_one_site` counts only copies at a site. L-B3: `spellbooks.lost` counts every copy lost with the sackers' capital, before duplicates are removed. L-B4: the stage's precondition is that the world has regions, as for the marks stage. L-B5: a lore following without a seat gives no temple copy. L-B6: the guild chapter is the first in force and the faith the one with the smallest id. L-B7: the tuning files keep the test side's text, with the values of both sides.
- Measured on 200 default worlds: a book in 198 (none in seeds 56 and 124, where history wrote none), median 2 copies per book, no target missed.
- Status: built; nothing to decide.

### Both digests applied to the design doc; Paul's decisions of 2026-12-15 and 2026-12-16

- Date: 2026-12-16
- From: lead; decided by Paul
- Design section: 1, 5, 6, 7, 12, 13
- The design conversation applied the digests of 2026-12-13 and 2026-12-15 (commits fc96af37, e0dc46ae, 626ae5e8, 370b965b and 729b5b1f). The lead readings in both are accepted as applied, as are the three engineers' proposals (what generated props can cover, the extra 3D guidance, VR chosen at engine start).
- New for the build:
  - Settlement footprints, for P6-08: a village at most about 100 m across, a town about 200 m, a city about 300 m; a town spacing of about 500 m is accepted.
  - The art archives are the build engineer's task now, by `docs/handoff-art-archives.md`, landed between two 3D stages. This replaces "after P6 closes" of 2026-12-15. Hosted on Paul's Dropbox, mirrored to GitHub Releases before a public release. Generated props get an archive of their own. `CLAUDE.md` is updated when they land.
  - The next asset tests are a building generator and characters (`docs/handoff-asset-tests-2.md`), for the laptop session when Paul resumes it; the held props of the first test worked well in the headset.
- Confirmed, already placed: ferry crossings by derivation (P6-06a); the rock character layer (P6-07a); the hostility of an uncovered cult's exiles as a quest hook (P6-07), with no change to history.
- No build work: 1024 stays the default size and 2048 an option; noble houses come from the enrichment pass; "typically three to eight" recorded rulers stands; SteamVR asks 2368 by 2536 per eye and the `vr` level renders at 0.87 of that, about 2064 by 2208, at 90 Hz (closes Q-V3D-10-2); the rarity floor is at most one world in 100 with fewer than 5 rare items and none with fewer than 3; a bloc may grow by conquest and through its vassals, never past four fifths of the land; wilderness density is judged in early playtests, and minor wilderness places may be added in derivation later.
- Still open: the WOODLAND author's answer (Q-V3D-08-11, asked); thin dungeon worlds (Q-P6-04a-7), until the quest hooks are in.
- For the next digest: the design doc carries no dated build status any more (sections 5 and 13 point to `README.md` and `CHANGELOG.md`), and the table of schema versions in section 6 stops at version 22, so the digest must bring versions 23 to 26, and 27 when P6-06a is merged.
- Status: recorded.

### Schema 27: ferry crossings and mark sizes (P6-06a), as built (2026-12-16)

- Date: 2026-12-16
- Raised by: the lead, at the merge of P6-06a (hard rule 7)
- Design section: 5, 6, 7
- Schema 27 adds no table and no column. `road.trace` gains 4, a ferry road: a recorded road to a town on another land body that no bridge of at most `bridge_cells` reaches is traced as a land leg, one crossing of lake or sea and a land leg, chosen by an integer least-cost search with water at `ferry_permille` (4000) times a flat land step. The crossing is not ground and has no length limit; meta key `routes.ferry_permille`. History is unchanged. None of 200 default worlds has one.
- A raid's land mark is sized by its dead (`raid_base` 1, `raid_unit` 4, `raid_max` 12), and a hidden refuge's by the years it stood, the sanctums' measure; overruns keep the monster's might, since they record no dead. The drawing shows the youngest of stacked marks. World report v9 (`roads_by_trace` with five counts, `ferries`, `ferry_cells`).
- Readings: F-R1, "farther offshore than a bridge can reach" means that the two towns stand on different land bodies and no search finds a way with bridges; F-R2, the ferry belongs to the road's own row, not to a sea route; F-R3, a crossing has no length limit and is not ground, not a bridge and never levelled; K-R1, "how long it stood" runs from a refuge's hiding, or its sanctum's founding, to its town's ruin, the site's end or the end of history; K-R2, overruns record no dead; K-R3, the youngest shown mark is a drawing rule and the stored order is unchanged.
- Lead rulings. L-F1: a road whose two regions share no border row has no works cells and is traced, not refused. L-F2: a road row with one region only is allowed and traced; history never writes one.
- Drawing, approved by Paul on 2026-12-16 ("Looks great!"): the ferry's dashes and the marks' edge rings stay as they are.
- Status: built; nothing to decide.

### Schema 28: quest hooks and placed chronicles (P6-07), as built (2026-12-17)

- Date: 2026-12-17
- Raised by: the lead, at the merge of P6-07 (hard rule 7)
- Design section: 5 (Quest hooks), 6, 7, 9
- Five tables, written by the stage `hooks` after `spellbooks`: `quest_template (id, key, title, form, class, target_type, cap)`, `quest_template_param (template, seq, key, type)`, `chronicle (id, kind, subject_type, subject, from_year, to_year, events, state, site, settlement, from_site, event)`, `quest_hook (id, template, giver_type, giver_id, target_type, target_id, site, settlement, region, x, y, year, event, fallback, floor)` and `quest_hook_param (hook, seq, value)`. World report v10. History is unchanged.
- Against the design's table of section 6, `quest_hook` gains `giver_type`, the place columns, the year and the event, and its `params` are rows of a child table; `chronicle` is new.
- Lead rulings L-H1 to L-H7 are in the spec. At the merge: L-H8, the file's growth bound is restated from 16 KB to 32 KB (measured 28 KB in every world: five new tables); L-H9, talk of a prize reaches its cap of 6 in 78% of worlds and stays as built; L-H10, the hash case `p6-hooks-1024` (seed 85) is the twenty-third case, and the template `forsworn_hero` (4 worlds in 200) stays in no case.
- Status: built; nothing to decide. The thin worlds are settled by the next entry (P6-07b).

### A floor of four findable items (P6-07b), decided by Paul on 2026-12-16

- Date: 2026-12-16
- From: lead; decided by Paul ("Yes please go ahead")
- Design section: 5 (What a dungeon holds, Quest hooks)
- The measure, on 200 default worlds at 0.50.0: relics and lesser items in dungeons per world have a median of 4 and at most 31; 26 worlds hold one, 42 two and 25 three. 5,334 of 6,532 dungeons have no inhabitant, and every world has at least five empty dungeons with no prize.
- The decision: every world holds at least four relics or lesser items in its dungeons (caches and books do not count). The added ones lie in dungeons that a quest hook points at, and a dungeon that is empty gets beasts of its region as guards, not more undead. Worlds at or above the floor get no added item. History does not change.
- With it, the world critic's notes on weak hooks: a realm does not ask to recover an evil relic it cast out itself; one fallen town does not give several near-identical abandoned-road hooks; one faction does not fill the list.
- It settles Q-P6-04a-7. Stage P6-07b, after P6-07 and before the rock layer P6-07a.
- As built (generator 0.52.0, schema 28 unchanged, world report v11): 93 of 200 default worlds needed the floor and got 201 items, so every world holds at least four; 99.5% of the empty dungeons among them are guarded, and the undead fall from 44.2% to 37.9% of inhabited dungeons. Five item sources (16 to 20) exist for the floor only. Nineteen meta keys are new (`prizes.floor_*`, `hooks.*`), no table and no stream.
- Lead rulings R1 to R10 are in spec `docs/specs/p6-07b-findable-floor.md`. At the merge, L-K1: a faction is named by at most three hooks, templates taken in number order, so a later template can lose its only row (`cult_exiles` in 30 of 200 worlds against 38); accepted, since the same cult already has three hooks.
- Design text it touches: section 5, "What a dungeon holds" (the floor of four, guards from the region's beasts).
- Status: built.

### More mythical and magical creatures (P6-08a, P6-09a), decided by Paul on 2026-12-17

- Date: 2026-12-17
- From: Paul ("we'll need more variety than that. We should think of more mythical and magical monsters to add to the world in places where it makes sense"); list and order proposed by the lead, agreed by Paul ("These sound great, I agree with your recommendations")
- Design section: 4 (Peoples, beasts and monsters), 5 (Dungeons, What a dungeon holds), 13
- Problem: the beasts are wolves, bears, boar, deer and giant spiders, and the monsters trolls, ogres, giants, wyverns, dragons, undead and three deep horrors. Little of it is magical, and the guards P6-07b adds are only wolves, bears and giant spiders.
- Principle: each creature is tied to the thing that explains why it is there. The agreed list, as a starting point for the spec:
  - old battlefields and barrows: ghouls, barrow-wights, carrion birds grown too large;
  - corrupted woods and blighted land: twisted trees that walk, beasts warped by the blight;
  - old forests, faerie ones above all: tree-guardians, unicorns, a white stag, will-o'-the-wisps;
  - fens and marshes: hydras, hags, the drowned dead;
  - high mountains: griffins, rocs, stone-skinned basilisks;
  - lakes, rivers and coasts: water-horses, lake serpents;
  - abandoned towers of casters: bound elementals, animated armour, failed experiments;
  - fallen temples and shrines: gargoyles, a guardian the god left behind;
  - where an evil relic lies: creatures slowly changed by it.
- Not every creature is an enemy: a unicorn or a tree-guardian may be something the player is glad to find.
- P6-08a Creatures of place: a derivation stage after the settlement plans (P6-08) and before the site plans (P6-09), so that layouts are designed around who lives there. It places creatures as dungeon inhabitants and wilderness dwellers after history is finished; no history byte changes.
- P6-09a New named monsters: three or four kinds that act in history (candidates: hydra, griffin, hag, lake serpent), which raid, hoard and are slain by heroes as dragons are. It comes at the end of the phase, before the phase close (P6-10). It reopens history, which P6-02 had closed, so every world changes and the balance targets are measured again.
- Status: decided; specs to be written.

### Settlement plans (P6-08), Paul's answers of 2026-12-17

- Date: 2026-12-17
- From: lead (spec `docs/specs/p6-08-settlement-plans.md` r2); answers by Paul in the session (Q-P6-08-1 to 4)
- Design section: 7 (Style of built places, Cities and villages), 6 (schema 30)
- A town may span a river, as organically as the ground allows: the footprint grows over both banks, streets cross where they lead, and a bridge stands where a street crosses. Lakes and the sea still stop a town.
- The six layouts of the spec's section 14 are approved as each people's form.
- Dwarves: a walled gate court above ground (about 30% of the hold's radius) with the hold below. Paul added that a hold could be all underground but for the gate. Lead's reading: both occur; P6-08b lets a hold in steep ground show only its gate, and a hold on gentler land keeps the court.
- Faeries alone fell no trees inside their settlements.
- The schema and the readings P-1 to P-4 are in the spec's section 28.
- Status: in work.

### The faerie veil: faerie towns are hidden from the player too (Paul, 2026-12-17)

- Date: 2026-12-17
- From: Paul ("I think we want to keep them being smaller than other races so their towns will reflect that as well. Maybe some way to make them difficult for the player to find just like they are for in battles would be good, maybe they can make them invisible until you are right on top of them?"); details proposed by the lead
- Design section: 4 (Peoples), 5 ("Defence and concealment"), 7 (Cities and villages), 9 (faeries "shy and hard to find"), open question "Faeries in play"
- Decided: faeries stay smaller than the other peoples and their towns with them (the kit's `size` is 600 per mille of a human town's). A faerie town is hard for the player to find, as it is for armies in history.
- Proposed form, a **veil**: from outside, the player sees only forest where the town stands, until within a short distance (about 20 m from its edge to begin with); then the town fades in. The details below are the lead's, open to Paul:
  - signs that let an attentive player find it: a trail that gives out among the trees, lights between the trunks at dusk, music, a wood that is denser and stranger than the rest;
  - those who are welcome see it from farther off: a faerie player, one the elves or the faeries trust, or one led there by a guide or a quest;
  - the player's map shows a faerie town only once found;
  - a faerie ruin has no veil: the magic went with its people, so the ruin stands in plain sight;
  - a town held by another people has no veil, whoever founded it.
- Split of the work: which towns are veiled and at what distance is data, derived with the plans (P6-08b, from the race's kit and the owner at the end of history); the fading, the signs and the exceptions are runtime work after P6. History does not change. The world viewer keeps showing everything.
- For the runtime: the fade must be gentle in VR and must never place a building on the player; a quest giver or hook in a veiled town must come with a sign or a guide, so that no quest is impossible to reach.
- Confirmed by Paul on 2026-12-17 ("Both faerie veil choices are fine"): a fallen faerie town loses its veil, and those who are welcome see a veiled town from farther off. The other details stand as proposed until the runtime work takes them up.
- Status: decided; P6-08b to spec the data.

### WOODLAND: the author's confirmation, and its textures allowed (Paul, 2026-12-17)

**Date:** 2026-12-17. **Decided by:** Paul. **Design section:** 12 (art sources; design doc at bd011ee4). **Questions:** Q-V3D-08-11 (closed), Q-V3D-08-9 (ruling lifted).

- **The author's confirmation.** The author of the WOODLAND mod answered Paul in writing: "Permissions are open. I need to specify the license type on the mod page, but it's CC0/public domain. Of course, attribution is always welcome." The three vegetation sets that keep WOODLAND model shapes stay, and the author is credited.
- **Textures.** The earlier ruling "no WOODLAND texture" (Q-V3D-08-9, 2026-11-29) is lifted. The mod's textures may be used as well as its model shapes, apart from any part the mod credits to another author (the mountain flower model is credited to someone else). The origin of the bark and leaf textures was never established, so it is checked before any texture is taken in; the general rule on textures (licence policy: CC0, CC BY or CC BY-SA only) still stands.
- **For the 3D track, when it resumes:** set the three WOODLAND sets in the vegetation manifest to CC0 with the author's name and the confirmation date, and regenerate `game/assets/CREDITS.txt` so the author is credited. Nothing else has to change; the sets keep their Poly Haven bark and foliage unless the track wants the originals.
- **Status:** accepted.

### Schema 29: rock character per district (P6-07a), as built (2026-12-18)

- Date: 2026-12-18
- From: the lead, from spec `docs/specs/p6-07a-rock-character.md` r3 (Paul's decision of 2026-12-15: a stored layer of rock character, owned by the generator)
- Design section: 6 (world file), 7 (derivation), 12 (the 3D world reads it)
- What is stored: the layer `rock_district` (u16) and the table `rock_district` (schema 29), written by the derivation stage `rock` after `hooks`. Districts lie on a jittered 640 m lattice with warped borders. Each has a character (bare, boulder, buttress, pavement, jointed, scree), a rock type (granite, basalt, banded, limestone), a density and a joint direction. The shares are the 3D track's, lightly steered by steepness, height and ore; a district that would match its west or north neighbour is drawn once more; every world shows all six characters and all four types in its mountains (the floor, which no default world of 200 needed).
- Readings: R-1, the stage runs at the end of the pipeline although it reads only geography, so `--until` and the stage lists of earlier stages are unchanged; R-2, every lattice square has a row, also with no cells; R-3, the speckle pass removes single cells only, at junctions and the map's edge too (lead ruling L-R2).
- Lead rulings: L-R1 (the reader recomputes every cell; sites and warp nodes are precomputed), L-R2 (above), L-R3 (rock area per world, median 30 to 220 per mille).
- For the design doc: section 6's table list gains `rock_district`; the 3D world takes district character, type, density and jointing from the world file and keeps its seeded field only for older worlds.
- Status: built and merged at 0.53.0.

### Schema 30: settlement plans (P6-08), as built (2026-12-18)

- From: lead (spec `docs/specs/p6-08-settlement-plans.md` r4, as built, with lead rulings L-P1 to L-P20; Paul's Q-P6-08-1 to 4 and his answers of 2026-12-17 and 2026-12-18)
- Design section: 6 (world file), 7 (settlement and site plans), 12 (the 3D world builds towns from them)
- What is stored: three tables (schema 30). `plan_kit` is an echo of the new data kind `plan_kit` (`game/data/plan_kits/`, one kit per race); `site_plan` holds one row per settlement that ever stood, at its last standing year; `plan_part` holds outlines in integer metres from the anchor cell, as varint blobs. The derivation stage `plans` writes them after `rock` (streams 169 and 170; tuning `game/data/derive/plans.toml`).
- The grammar, one for six kits: a footprint of 16 rays stopped by open water, a neighbour's half and steep ground, with spikes trimmed; walls by the owner's kit; gates on the traced roads and harbours, and field gates up to a minimum per kind, never onto a shore; main streets that weave with the ground, keep off rivers and run straight into the centre; ring, grid streets and lanes by kit; bridges over rivers; the founder's old town and residents' quarters by share; landmark plots for seat, temples, guild houses, order houses, library and burial ground; quays and ferry landings; clearing, building stone from the rock layer, and decay classes for ruins.
- Against the overview's sketch: `site_plan` gains `owner_kit`, `year`, `cx`, `cy`, `radius`, `axis`, `walled`, `ruin`, `stone` and `layout_seed`; `plan_part` gains `race`, `width` and `ref`.
- Readings: P-1, the footprint is the claim and the surface polygon the built area of a mostly underground people (a dwarven hold shows a walled gate court); P-2, rivers run through towns under bridges, lakes and the sea stop them; P-3, a seat stands at a realm's end capital and at a ruined capital; P-4, the stone is the anchor district's rock type.
- Calibrated: `turn_mm` 85, elf `ring` 525, dwarf `square` 500.
- Decided on 2026-12-18 (Paul, on the first plan pictures: "roads can't go through buildings and important buildings shouldn't be back away from the roads"; the world critic measured that no street crosses a landmark plot, but 145 of 331 landmark plots touch no street and no square, and 83% of standing towns have no landmark). The follow-up P6-08b, richer race kits, opens with: every landmark plot fronts a street or the square, and seat, temples and guild houses front a main street or the square; every town and city has a square and a few civic plots even where history left it no seat, temple or guild; house lots line the streets; dwarven halls below ground are drawn as outlines and joined to the gate by tunnels; ruins are drawn as ruins. The lead ruled that P6-08 merges as the frame and P6-08b changes `plan_part` rows only.
- For the design doc: section 6's table list gains `plan_kit`, `site_plan` and `plan_part`; section 7 may say that a plan is stored per settlement as outlines, that each race builds by its kit, and that the 3D world builds the town from the plan and the `layout_seed`.
- Status: built and merged at 0.54.0; P6-08b to follow before P6-08a.

### Richer race kits (P6-08b), Paul's answers of 2026-12-18

- From: lead (spec `docs/specs/p6-08b-richer-race-kits.md` r1, section 28); answers by Paul in the session (Q-P6-08b-1 to 4): "The recommendations are all good."
- Design section: 7 (settlement plans)
- Civic buildings per people, in order (a village gets the first, a town three, a city five): humans market, hall, inn, smithy, well, granary; orcs war hall, smithy, market, well, granary, inn; elves hall, well, market, wayshrine, inn; dwarves hall, smithy, market, granary, well, inn, mostly below ground; goblins market, smithy, granary, well, hall; faeries well, hall, wayshrine, market.
- A faerie plan keeps 600 per mille of a human plan's radius, about a third of the area.
- Every goblin town and city gets a square (a muster ring in the warren) from the floor for plain towns, although the goblin kit builds none.
- Human stone walls get towers, one every fourth ray and at each gate (with the orc wall towers, in P6-08c).
- The lead split the stage: P6-08b frame rules (street access, the floor for plain towns, house lots, footprint quality, tunnels to halls below, drawing; generator 0.55.0, schema 31) and P6-08c kit character and the faerie veil (0.56.0, schema 32).
- Status: decided; built as recommended.

### Schema 31: town plans on their streets (P6-08b), as built (2026-12-19)

- From: lead (spec `docs/specs/p6-08b-richer-race-kits.md` r2, as built, with lead rulings L-B1 to L-B16; Paul's Q-P6-08b-1 to 4 and his rule of 2026-12-18)
- Design section: 6 (world file), 7 (settlement plans), 12 (the 3D world builds towns from them)
- Settlement plans now serve the people in them. Every landmark and civic plot fronts a street or the square; the seat, temples and guild houses front a main street or the square, directly or by a short access lane from one; halls below ground (dwarves, goblins) are joined to the gate court by tunnels (Paul, 2026-12-18: "roads can't go through buildings and important buildings shouldn't be back away from the roads"). No street, lane or lot crosses a plot, the burial ground included; the burial ground stands on its tomb's cell or up to 16 m beside it. Nothing stands on wet ground at any metre. Every village, town and city has a square and civic plots from its founder's kit (market, hall, inn, well, smithy, granary, wayshrine; one, three or five by size, two for a fortress), whatever history left it, with a few sliver and goblin plans and the dwarven fortresses short (P6-08c); a ruin keeps them. House lots line the streets, stored as rows of equal lots along one straight stretch of street: elves 8 × 12 m, goblins 4 × 6, orcs 6 × 10, humans 6 × 12. A town whose anchor sits on a shore is recentred up to 80 m when its footprint would cover under half its disc; the anchor stays in the town. Field gates keep 32 m from water. The 2D drawing shows halls below and tunnels as outlines, ruins by decay, and the river in a town at its true width. Schema 31: `plan_kit` gains `lot_w`, `lot_d`, `civic`, `tunnel`; new part kinds tunnel (11) and lot row (12); plot uses 17 to 23; street use 6 access. No history byte changes; only `meta` and the three plan tables move; no new stream. Next, P6-08c: elven terraces on the contours, dwarven holds in steep ground that show only their gate with squares and civic halls below, goblin warren arcs and tunnel loops, faerie trunk rings, orc and human wall towers and orc main streets that follow the grid, an old seat at a former capital and plots for shrines, sanctums and harbour houses, and the faerie veil as two distances per plan (`site_plan.veil`, `veil_welcome`), zero for a ruin or a town held by another people; schema 32, one new stream 171 `derive.plans.trunk`.
- Lead rulings worth the design's notice: a burial ground is never crossed by a street and may go unplaced where no clear spot lies within 16 m (3.4% and 2.4% of those due); the floor of a square and civic plots holds for 99.96% of towns and cities and 99.7% of villages, the rest being slivers with no room; a plan picture draws a river only at its true width.
- For the design doc: section 7 may say that every building plot stands on a street or the square, that an ordinary town has a square and the civic buildings of its people, that house lots are stored as rows along the streets (buildings themselves are the runtime's, from the plan and its `layout_seed`), and that halls below ground are reached by tunnels from the gate court.
- Status: built and merged at 0.55.0; P6-08c (kit character and the faerie veil) follows.

### Kit character (P6-08c), Paul's answers of 2026-12-19

- From: lead (spec `docs/specs/p6-08b-richer-race-kits.md` r3, section 28b); answers by Paul in the session (Q-P6-08c-1 to 3)
- Design section: 7 (settlement plans), 4 (peoples: dwarves)
- **Every town is governed, whatever history says.** A city or hold always has a great building. A town too has "some larger building that is where the local ruler/council would meet. They don't have to be in the history for that to be true, generally no town is going to be without some kind of governer or some such. History would only note it if something notable happened there." So a landmark from history (a seat of a realm, a temple of a cult, a chapter of one of the six guilds) is an addition to the ordinary fabric of a town, not the whole of it.
- **Ordinary guilds and commerce.** "Even small towns should have maybe a guild or two and some commerce/shops and things." The lead's reading: a town has one or two craft or trade guild halls of its own (local guilds, not chapters of the six great guilds of history, which keep their own plots) and shops along its main street and square; a city has more of both.
- **Names.** The great buildings of cities and holds as proposed: humans a keep, dwarves a great hall, elves a high house, faeries a moot tree, goblins a great burrow, orcs a chieftain's hall. For towns the lead proposes the governing house of each people: humans a reeve's hall, dwarves a thane's hall, elves a warden's house, faeries an elder's bower, goblins a boss's den, orcs a war chief's lodge. These are data words and may change without touching a rule.
- **Mountain dwarves and hill dwarves.** Most dwarves live underground in holds carved out of the mountains, showing only a gate. Hill dwarves, about a quarter of dwarven holds and towns, build a walled court above ground with their halls below it. The plan with a surface court is the hill dwarves' and the gate-only plan the mountain dwarves'. The target for gate-only plans moves from "a tenth to a half" to about three quarters (65% to 85%).
- For the design doc: section 7 may say that every town has a governing house, local guilds and shops; section 4 may name hill dwarves as the quarter of dwarves who build above ground.
- Status: decided; P6-08c is amended (spec r4) before integration.

### Mines at their holds, and underground realms in three dimensions (Paul, 2026-12-19)

- From: Paul, in the session, on seeing the P6-08c dwarf hold plan
- Design section: 7 (settlement and site plans), 4 (peoples: dwarves, goblins)
- **Mines stay attached.** A mine belongs to its settlement and is entered from it (the plan's mine head); a dwarven mine is part of its hold. "I agree they should be attached to the holds."
- **Think of dwarven and goblin places in three dimensions.** "Their equivalent of an open square would be a great hall carved underground I think. Also their quarters can be in multiple levels below each other. This can all come later but something to think about."
- The lead's reading, for P6-09 (site plans) or a later stage: a plan part below ground gains a level; the square of a below-ground people is a great carved hall (a tall chamber, the place of gathering and market), with the governing hall and civic halls opening off it; dwellings are stacked in levels joined by stairs and shafts; the mine's levels of P5-07 (depths 1 to 3, the sealed gate) continue downward from the same structure. As built at 0.56.0 everything below ground is one flat level: galleries with rows of halls, and a square below drawn as a plot.
- Status: recorded; not scheduled. To be taken up when P6-09 is specified.

### Schema 32: kit character, governed towns, the faerie veil and no slivers (P6-08c), as built (2026-12-20)

- From: lead (spec `docs/specs/p6-08b-richer-race-kits.md` r6, as built, with lead rulings L-C1 to L-C24; Paul's Q-P6-08c-1 to 3 and his answers of 2026-12-19)
- Design section: 6 (world file), 7 (settlement plans), 4 (peoples), 12 (the 3D world builds towns from them)
- Schema: `site_plan` gains `form` (1 hill hold, 2 mountain hold), the two veil distances and `sliver` (0 none, 1 moved, 2 steep ground, 3 old ruins ignored, 4 compact floor, 5 failed); `plan_kit` gains the kit fields of the new rules; plot uses 24 to 32 (dwellings, great building, governing house, guild hall, shop rows) and street use 8 (the link). Generator 0.56.0, world report v15, streams 171 and 172.
- Every city and hold has a great building of its people and every town a governing house, a guild or two and shops, whatever history recorded (Paul, 2026-12-19). Local guilds are not the six great guilds. Most dwarves live below ground: a mountain hold shows only its gate (about 70% of mountain holds), and hill dwarves, about a quarter, build above ground. No world is forced to have a hill hold. Mines stay attached to their holds.
- The faerie veil is stored as two distances per faerie plan (seen at all, seen plainly); what the player sees is the runtime's.
- A plan too narrow for its floors moves by up to 240 m and keeps a link street to its old gate, or takes steeper ground. A reader that levels ground under a town must follow the plan centre, not the settlement's cell.
- Lead rulings worth the design's notice: the share of plans moved far counts only plans moved by the sliver rule (L-C23); a bridge has the use of its street, the link included (L-C24).
- For the design doc: section 7 may say that every town is governed and has guilds and shops, name the governing houses and great buildings of the six peoples, describe hill and mountain holds, the veil's two distances and the rule that no plan is a sliver.
- Status: built and merged at 0.56.0. Next: P6-08a creatures of place, then P6-09 site plans.

### An enchantment or mood layer in the world file (V3D-14)

- Date: 2026-12-12
- Raised by: spec-writer (V3D-14 atmosphere)
- Design doc section: 7 (land marked by history, what makes each biome distinct)
- Problem: the 3D viewer wants moods for corrupted, enchanted and hallowed ground. Corruption is derived by the viewer from lairs, blights, lost holds and evil-held land (V3D-09 7.2), and a fairy mood can only be derived from who holds a region or lives in a settlement (race `faerie` in `region_control`, `settlement`, `settlement_race`). Neither is recorded as a fact of the land, so the game runtime would have to repeat the viewer's guesses, and hallowed ground (shrines, holy sites of the pantheon and faiths) has no reader at all.
- Proposal: the generator writes one per-cell (or per-region with extents) layer of land moods by year, or a table of mood sources with place, radius, strength and years: corrupted (the V3D-09 sources), enchanted (faerie realms, towers, artifacts' resting places), hallowed (shrines and holy sites). The viewer and the runtime then read it instead of deriving it.
- Interim choice: V3D-14 6.1 derives a `fairy_standin` mood from faerie-held regions and faerie settlements, named a stand-in in its status, options and code; corruption stays V3D-09's derivation.
- Status: open

### The dead wood: an evil forest by design, and a mood field in the biome TOML (V3D-14)

- Date: 2026-12-12
- Raised by: spec-writer (V3D-14 atmosphere)
- Design doc section: 7 (what makes each biome distinct: "The signatures are data: each biome's TOML file names its scatter sets, weather, movement rules ...")
- Problem: Paul asked whether the dead-wood forest is "meant to be an evil forest". In the build, dead stands come from two places: the history-only biome `blighted_waste` (V3D-09's community X, dead trees only) and corruption from history (V3D-09 7). The design does not say whether `blighted_waste` is evil land or only dead land. The design also says each biome's TOML names its weather, but the shipped biome files under `game/data/biomes/` have no weather or mood field, so V3D-14 codes the signatures of design line 535 (fen fog, steppe wind and sight lines, moor cloud, forest gloom) as viewer constants keyed by biome name.
- Proposal: (1) decide whether `blighted_waste` is evil (corrupted) ground or merely dead; (2) add a `[biome.<id>.atmosphere]` table to the biome TOML (fog visibility, fog colour, light factor, wind change, cloud cover, mist height), read by the viewer now and the runtime later, so the signatures are data as the design says. This changes the content hash of `game/data` and so every world's hash (P1-00 6.4), but no schema.
- Interim choice: V3D-14 treats `blighted_waste` as corrupted at 600 per mille and keeps the mood values as viewer constants (spec 6.4).
- Status: open

### Weather, a clock and the sun's path: what the design leaves open (V3D-14)

- Date: 2026-12-12
- Raised by: spec-writer (V3D-14 atmosphere)
- Design doc section: 7 ("The stored prevailing wind and per-world temperature feed weather and vegetation at runtime"), 9 (schedules are a function of the time of day; bad weather interrupts them), 8 (VR budget)
- Problem: (1) No latitude, day length, calendar, seasons or moon phases are defined, though NPC schedules depend on the time of day. (2) `temperature` and `rainfall` are annual means; nothing says how a day's weather or temperature is drawn from them, whether weather persists or moves across the map, or whether snow lies on the ground. (3) The VR budget names no share for atmosphere (sky, fog, particles), and volumetric fog costs 1.5 to 4 ms in stereo. (4) Comfort rules for atmospherics in VR (no head-locked fog or particles, soft lightning, readable nights) are not in the design.
- Proposal: (1) a world clock with a fixed latitude per world (or one for all), a day of about 24 game hours at a time scale to choose, seasons later; (2) runtime weather as a pure function of world seed, place and game time (keyed draws on the climate layers), so a revisit at the same time shows the same weather; (3) an atmosphere share of the VR frame budget of about 1.5 ms, with volumetric fog off by default; (4) the comfort rules of V3D-14 3 (R5, R6) adopted as project rules.
- Interim choice: V3D-14 fixes latitude 52° and a season-less day (sunrise 05:37), time set by option or button only, weather chosen once per run from the start cell's climate, a 1.5 ms total cap won back first by its part 0.
- Status: open

### V3D-14 part 0: the bank's cost is three water layers (viewer engineer, 2026-12-13)

- Date: 2026-12-13
- Raised by: viewer engineer (V3D-14 part 0)
- Design doc section: 8 (VR budget); spec V3D-14 4.5
- Problem: (1) Gate G0 (own median ≤ 5.4, p99 ≤ 9.6 ms at 2048, M4 GPU ≤ 9.0) cannot be reached without changing the approved look. The 2026-12-12 route is GPU-bound, mostly at the stream bank and the gully. At the bank's incident pose the inland water is 3.35 ms of the proxy's 8.7: the pool, the white sheet and the ribbons each cover the stream and each is partly visible, so every pixel there runs the full water shader and Godot's lighting three times (lighting 1.25 ms of it, the sun's shadow 0.6, the foam 1.0). r21's steep blend adds 0.93 ms close up, almost all of it the second and third projections' texture reads within 10 m; restructuring Terrain3D's loop made it slower. (2) C++-only friction: from a GDExtension, `RenderingDevice::get_captured_timestamp_*` returns only the viewport's own timestamp in 4.7.2, so per-pass GPU times need the engine's `--gpu-profile` command-line flag and parsing its printout; and GLSL in a Godot shader cannot be measured in parts other than by text substitution of the generated code, which is how this round measured (engineer's aids `UNMAPPED_WATER_SUB`, `UNMAPPED_TERRAIN_SUB`).
- Proposal: for Paul, in the headset: (a) one water surface per pixel on wide white streams: draw the white sheet's foam in the ribbon (and pool) shader where they overlap instead of as a layer under them (about -1 ms at the bank in the proxy; a look change to review); (b) the steep blend only within 5 m of the camera (about -0.3 to -0.5 ms close up; 0.6 % of pixels change visibly at the close pose); (c) or accept the caps of parts 1 to 4 as ceilings on today's figures (Q-V3D-14-5's review at each gate).
- Interim choice: nothing of the look changed; only the cap on node making after a jump is built (V3D-14 4.5).
- Status: open

### V3D-14 part 1: writing the sky in C++ only (viewer engineer, 2026-12-13)

- Date: 2026-12-13
- Raised by: viewer engineer (V3D-14 part 1)
- Design doc section: 3 (engine and language), 10 (layout); spec V3D-14 r4, 5.9
- Problem: friction found building the sky and day/night without GDScript. (1) Godot exposes no way to read a built-in material's generated shader (`ProceduralSkyMaterial` has no public shader RID; `RenderingServer` has `shader_get_code` but no `material_get_shader`). To keep the default picture byte-identical, the sky shader's first branch is Godot 4.7.2's procedural sky shader transcribed from the engine's own text; the parameters are copied at run time with `RenderingServer::material_get_param`. An engine upgrade must re-check that copy (the default pictures and the pinned hashes show it at once). (2) A second `DirectionalLight3D` (the moon) joins the procedural sky's light loop unless its `sky_mode` is `SKY_MODE_LIGHT_ONLY`; the procedural formula also mixes the sky toward the light's colour times its energy, so a dim low sun darkens the sky around it: the new branch never darkens. (3) godot-cpp's `String + "literal"` is ambiguous when the left side is a `const String` (two `operator+` overloads), so every concatenation in new code needs `godot::String(...)` on the literal. (4) The terrain check runs headless with the dummy renderer, so checks on picture brightness (T182, T183) cannot be CTest entries; they are measured by hand under Xvfb. (5) Each 2048 picture is a two-minute world load; the engineer's aid `UNMAPPED_SHOT_TIMES` takes several times of day in one run.
- Proposal: none needed from the design; recorded so that an engine upgrade re-checks the transcribed sky shader, and so that a future picture-based CTest (Xvfb or a GPU runner) is considered when the 3D viewer grows into the game.
- Interim choice: as built (spec V3D-14 r4, 5.9).
- Status: information

### V3D-14 part 1: the horizon step of the default sky (viewer engineer, 2026-12-13)

- Finding: the default picture (V3D-13's light, kept byte-identical by Q-V3D-14-2) shows a hard horizontal edge in the sky from a raised camera, about a sixth of the way down at `--at 787 1643 --heading 288 --above 82`. Cause: the procedural sky switches at the horizontal from its horizon colour to its ground colour, while the sea plane runs almost to the horizontal under V3D-08's depth fog, which stops at density 0.75 and mixes in linear colour; the far sea is therefore never the sky's colour, and the edge shows. Two further findings of the same round: the dusk "streak" Paul's lead saw is the sun's highlight on the sea behind the far coast (water shader `SPECULAR = 0.25`), and Godot's fog mixes in linear colour where V3D-08 computes the sky's ground as an sRGB mix.
- Proposal: at the next stage that may change the default picture, use the r4 horizon blend (the sky's lowest 2 degrees and its ground meet the fogged far sea, computed in linear colour) at every time, the afternoon included. The other presets already have it.
- Interim choice: the default picture is unchanged; the blend is on at every other preset (spec V3D-14 r4, 5.9).
- Status: open, for Paul

### V3D-14 part 1 follow-ups: shadow filter in stereo, glints, clouds (viewer engineer, 2026-12-13)

- Finding: (1) Godot 4.7's soft directional shadow filter turns its sample disc per pixel by a hash of `gl_FragCoord` (plus `taa_frame_count`, 0 without TAA). Still with a still camera, but fixed to the screen: in a headset it slides over the ground with the head and differs between the eyes, which Paul saw as sparkle. No engine setting gives a soft filter fixed to the world; the hard filter is the only stable choice short of TAA or an engine change. (2) At low light (moon at twilight, sun at dawn and dusk) shadows reach 100 to 200 m, past the trees' LOD 0, where the vr quality drops the shadow cards, so water and bark glint where far trees should shade them; turning the cards on costs +0.16 to +0.26 ms GPU. (3) Clouds drawn outside the radiance pass leave light and reflections unchanged, so the weather's cloud cover can be a sky-only change; a cover that should dim the light (overcast) must change the light table's factors explicitly (8.2 does).
- Proposal: (a) keep the hard filter in stereo until TAA or a world-fixed filter is possible; ask Paul in the headset whether the texel steps of the far split are acceptable or whether `--shadow-filter soft` reads better. (b) Decide whether low-light shadows of far trees are worth about 0.2 ms (cards on only while the casting light is below about 12°, which leaves the default picture unchanged). (c) Part 4 restates 8.2's cover column against `CLOUD_COVER_FAIR` 0.30 (clear 0.15 would be thinner than the fair default).
- Interim choice: (a) built; (b) not built; (c) the fair cover 0.30 at every weather until part 4 (spec V3D-14 r5, 5.10).
- Status: open, for Paul


### V3D-14 part 2: place moods in C++ only (viewer engineer, 2026-12-13)

- Date: 2026-12-13
- Raised by: viewer engineer (V3D-14 part 2)
- Design doc section: 3 (engine and language), 7 (biome signatures), 8 (VR budget); spec V3D-14 r6, 6.10
- Finding: (1) Every change of a sky material parameter, and of a light the procedural sky reads, makes Godot redraw the sky's radiance cubemap; there is no way from C++ to say "this parameter is view-only". A mood that moves the fog's colour every frame would redraw the radiance every frame, so the viewer re-applies moods in steps of 4 per mille of weight and pushes sky parameters only when they change. The engine offers no cheap path for a slowly changing environment; a game clock that moves the sun continuously will meet the same cost. (2) Godot's height fog (`fog_height`, `fog_height_density`) works in `FOG_MODE_DEPTH` but is independent of distance: it fogs the ground at the walker's feet as much as a far hollow, so "mist lying in the fen" needs a low level (2.5 m above the ground under the head) and a light density; a true ground mist that thickens with distance needs volumetric fog or a custom pass. (3) Seed 42 at 2048 has no `blighted_waste` cell; the dead wood Paul saw is corruption from history over temperate forest, which also reaches the moor and forest next to the start (corrupt 0.6 to 0.8), so the evil-wood mood there is V3D-09's derivation, not a biome. (4) The headless terrain check runs on the dummy renderer, so the moods' effect on brightness (T185's ratio) is again measured by hand under Xvfb.
- Proposal: (a) when the game clock comes, budget for radiance updates (Godot's `Sky.PROCESS_MODE_INCREMENTAL` or a fixed update rate) rather than per-frame sky changes; (b) decide at G2 whether the fen's mist is worth volumetric fog in VR (`--fog-mode volumetric`, built and off, cost in `p2/scripts/bench.sh`); (c) the open proposal "The dead wood: an evil forest by design" stands: if the dead wood should be evil by biome, the generator must place `blighted_waste` there or the biome TOML must carry a mood.
- Interim choice: as built (spec V3D-14 r6, 6.10).
- Status: open, for Paul

### V3D-14 part 2 follow-ups: shadow crawl far from the origin, pipeline rebuilds, low fog (viewer engineer, 2026-12-14)

- Date: 2026-12-14
- Raised by: viewer engineer (V3D-14 part 2 follow-ups, Paul's headset review)
- Design doc section: 3 (engine and language), 8 (VR budget and comfort); spec V3D-14 r7, 6.11
- Finding: (1) Shadow edges crawl when only the head moves, far from the world origin (the snow stop is about 10 km out). Godot 4.7 fits each directional split in world-space float: the split's radius from the frustum corners, then the map origin snapped to a unit derived from that radius. Float rounding of the radius changes the unit, and at tens of thousands of units from the origin the snapped grid moves by a fraction of a texel every frame. Measured: a 0.04 mm head sway changes about 1 per mille of the pixels at the snow stop, all on shadow edges, against 0.1 to 0.3 per mille near the origin; nothing reachable from a GDExtension (split distances, atlas size, light roll) removes it, and Terrain3D cannot be moved, so a floating origin is not possible today. A 2,048-cell world at 4 m a cell (8 km) has most of its area in this range. (2) `RenderingServer::directional_soft_shadow_filter_set_quality` re-creates every scene pipeline (about 30 ms of render CPU, a dropped headset frame), so any per-event call of it is a hitch; it is now called only on change. (3) Low-lying fog: Godot's height fog does not depend on distance and the volumetric fog swims and costs 1.5 to 4 ms in stereo, so the low fog is a C++-set full-view shader pass that reads depth (cheap, world-anchored). Writing it purely in C++ was straightforward, but the shader lives as a string in C++ with no editor checking.
- Proposal: (a) carry a small engine patch (compute the directional fit camera-relative, or the radius from the projection alone) in the pinned Godot, or ask Terrain3D for a world offset so the game can use a floating origin; decide before the world size goes to 2048 by default; (b) treat render-server quality setters as load-time only in the game's settings code; (c) keep the depth-reading fog pass as the pattern for weather fog in part 4.
- Interim choice: shadows as built (the crawl remains far from the origin); the filter set only on change; the low-fog pass as built (spec V3D-14 r7, 6.11).
- Status: open, for Paul

### V3D-14 r8: water and bog plants at the water's edge (viewer engineer, 2026-12-15)

- Date: 2026-12-15
- Raised by: viewer engineer (Paul's headset review of part 2: more water and bog plants beside slow water, and grasses growing out of the water to break the straight water edges)
- Design doc section: 6 (the world's look), 8 (VR budget); spec V3D-14 r8, 6.12
- Finding: (1) The viewer's water already knows what the plants need: the level grid (lakes, pools, channels with their depth over the drawn ground), the ribbons' wet half width and the white share q of every stream and channel. A plain C++ rule on those (`gdext/src/terrain/bog.cpp`) places reeds (c10) and sedges (c7) in clumps on the waterline of still and slow water, a few in the shallows (reeds to 0.40 m, sedges to 0.15 m), thinner on the bank behind, most in fen, marsh and moor, none beside fast or white water or on rock and snow; it costs nothing measurable in stereo (within the two-round noise at every bench pose, 2048 and 1024). (2) The existing water filter keeps every plant out of the water and every reed 0.4 m clear of a stream, which is what made the straight edges show; emergent plants need their own placement on the waterline rather than looser filter thresholds, so the filter itself is unchanged. (3) No asset suits a true rush or a water lily; the reed atlas's four stands and the tall grass serve as reeds, sedges and rushes. Writing it in C++ only was easy: the rule is plain C++ with unit tests on a synthetic pool and no Godot types.
- Proposal: (a) keep the waterline placement as the pattern for later shore dressing (driftwood, stones at the margin, water lilies on still water); (b) a CC0 rush (Juncus) and a floating-leaf plant (lily pads) asset, prepared as the reed atlas was, if the headset shows the margin reads too uniform; (c) red, steep stream banks are drawn by the steep shader, not the rock cover, so plants may stand at their foot; if that reads wrong the rule needs the steep shader's rock weight.
- Interim choice: as built (spec V3D-14 r8, 6.12); `--bog-plants on|off`, default on.
- Status: open, for Paul

### V3D-14 shadow noise far from the origin: what was done, and the engine fix still open (viewer engineer, 2026-12-15)

- Finding: the constant noise in tree shadows in the headset is Godot 4.7's directional shadow fit, computed in world-space float32 and snapped to a grid anchored at the world origin. Any head motion changes the split's radius in its last bits, and a few kilometres out that moves the texel grid by a random fraction of a texel every frame, on both light axes. Measured in a replay of Paul's recorded head motion: present on the 1024 world (6.3 km out: 55.8 % of tree-shadowed pixels change per frame) and in the base build a022d34c, so not caused by the V3D-14 look; the hard filter and the low morning sun made it more visible (spec V3D-14 6.13).
- Done in the extension (r8): finer texels near the head in the vr quality (first split 0.05, atlas 8192), a roll of the light that takes the coarse axis out of play, and the soft filter in stereo again. The change per frame fell to or below the base build's (1024 far forest: 7.9 %; near-origin floor 12.8 %).
- Still open, and the exact fix: (a) an engine patch that computes the fit relative to the camera (about three lines in `RendererSceneCull::_light_instance_setup_directional_shadow`), which needs a custom Godot build the project does not make; worth reporting upstream; or (b) a floating origin: Terrain3D forces its transform to identity, so it needs a Terrain3D source patch or re-import per shift, plus an offset in every world-space placement and world-hashed shader (grass, plants, boulders, water, fog, wind): weeks of work, and it touches most of the 3D viewer. Recommendation: (a) upstream, keep r8 until then; (b) only if the game world must reach 2048 and the residue is still seen.
- C++ friction: Godot's renderer internals (the fit) are not reachable from GDExtension, so the measure needed a float32 port of the engine's code into the extension's tests to reason about it; there is no partial override of the shadow fit through the API.
- Status: open, for Paul (choose whether to pursue the upstream patch).

### The rock character layer: what the 3D view needs from P6-07a (3D track, 2026-12-16)

- Raised by: the 3D terrain track, for the lead, before P6-07a's spec is written (Paul, 2026-12-16: "Tell the lead what the layer must hold for your rock placement to read it unchanged")
- Design doc section: 7 (rock and building stone), 13 (P6 stages); spec V3D-13 5.0a to 5.0c; code `gdext/src/terrain/crags.{hpp,cpp}` (`crag_geology`, `district_rock`, `joint_dir`)
- What placement reads today, all from a hash of the seed: per district a character, a rock type, a density and a joint direction; per pocket (about 96 m across, inside a district) a variation of character and density, and jointed blobs of 14 to 38 m.
- **Needed, per district (four values):**
  1. `character`, 0 to 5 in this order: bare, boulder, buttress, pavement, jointed, scree. Shares today 18, 18, 22, 12, 13, 17 percent.
  2. `rock_type`, 0 to 3 in this order: granite, basalt, banded, limestone. Weights per mille by character today: bare 400 300 300 0; boulder 500 150 150 200; buttress 250 350 300 100; pavement 200 0 300 500; jointed 250 300 350 100; scree 300 300 250 150.
  3. `density`, per mille, integer 100 to 1600. Today a quarter of the districts are sparse (100 to 350) and the rest even over 700 to 1600; that contrast is what Paul approved.
  4. `joint`, the direction of the rock's joints, whole degrees 0 to 359, one per district and unrelated to its neighbours'.
- **Needed, per cell:** which district the cell belongs to. Every cell of the map has one, lowland and water included (boulders stand on lowland too, and P6-08 wants building stone everywhere).
- **Form asked for:** a u16 layer of district ids (about 650 districts at 1024, 2,600 at 2048) and a small table with one row per district holding the four values. If a new table is unwanted, four u8 layers would do (density in steps of 10, joint in steps of 2 degrees); the viewer then loses only the district ids its coverage checks group by, and can find connected areas instead.
- **District shape:** sites on a jittered 640 m lattice, nearest site wins, the borders warped by up to 120 m over about 400 m, which gives districts of 300 to 1,200 m. No speckle: a district is one area.
- **Not needed in the layer:** pockets and blobs. They are finer than about six cells and stay derived at runtime from the seed, like every other fine detail of section 7. Nor is any colour, material or size: those stay in the viewer, keyed by `rock_type` and `character`.
- **What "unchanged" can mean.** The placement rules, sizes and look stay as they are. Individual rocks move unless the generator also reproduces today's hash for site positions and draws; that is not asked for. The viewer's field is in floating point, so the generator writes its own integer version in any case. Borders come in 16 m steps from the layer; the viewer jitters its lookups by up to a cell so that no stair shows.
- **If the generator lets geography steer the field** (for example limestone in lowland, granite in the high ranges), the 3D view takes it as it comes. Two limits keep the approved look: no character or rock type over about a third of the mountain area of a world, and neighbouring districts usually different.
- New codes may be appended to either list later; the viewer would draw an unknown one as bare or granite. Codes are never renumbered.
- Interim choice: the viewer keeps its own field until the layer exists, and switches in the V3D stage after P6-07a merges.
- Status: open, for the lead (P6-07a spec)

### V3D-14 fairy motes: what the particles want from an enchantment layer (viewer engineer, 2026-12-16)

- Finding: Paul's headset review found the haze sells the evil places but not the fairy ones. V3D-14 r9 (spec 6.14) lightens the fairy haze and adds world-anchored fireflies (night, fewer at dusk and twilight) and pale sparkles (day) near the head. Their number follows the `fairy_standin` weight at each mote's own place, which is a guess from ownership: 350 on every cell of a faerie-held region and up to 1000 round a faerie settlement, fading to 0 at 700 m. So the motes are as thick on bare rock or a farmed slope inside the realm as in its woods, they stop at a region's sale or conquest, and nothing else in the world (an old faerie wood after the realm fell, a wizard's tower, an artifact's resting place) can glow.
- What the particles would want from a real layer (the proposal "an enchantment or mood layer in the world file", 2026-12-12): (a) a strength per 16 m cell (or sources with a place, radius and falloff) that is a fact of the land by year, not of who owns it; (b) a kind per source (fae, arcane, holy, and later others) so each kind can choose its particles, colours and hours: fae fireflies and sparkles, arcane motes of another colour, hallowed ground a light but no insects; (c) focal places with a peak (rings, groves, springs, standing stones) rather than only a smooth kernel, so the density gathers where a story would put it; (d) optionally a preference for night or day per source. The particles need nothing more: the anchoring of 6.14 takes a weight per point and a kind and stays as built.
- Interim choice: as built, the stand-in weight (`--fairy-motes on|off`, default on).
- Status: open, for Paul (with the 2026-12-12 entry).

### White water at dusk (V3D-14 r10, 2026-12-17)

- Finding: after the stone rectangles were fixed (spec V3D-14 6.15), white water is still relatively brighter at dusk than by day: at `546 588` foam against the bank beside it is 3.3 : 1 at noon, 5.9 : 1 at 18:50 and 7.0 : 1 at 22:00 (linear luminance). The water is lit like the ground; the ratio does not change with specular, SSAO or moods off. It comes from the light's make-up at dusk (sky light against a low sun) on a bright surface beside a dark one.
- Interim choice: unchanged (the day look was approved). If Paul still finds it too bright at dusk, the night-light work could lower foam's albedo by the light level, at the cost of a dimmer foam than physical.
- Status: open, for Paul.

### V3D-14 r10: plant materials that glow at night, and what new plant assets should be checked for (viewer engineer, 2026-12-17)

- Finding: the two faults Paul saw on the flat screen (a silver pine against the moon, glowing seed heads) came from material rules made by day, not from the night light. Crowns have bent-up, viewer-facing normals, so any crown between the viewer and a low light caught Godot's grazing specular (now `FOLIAGE_SPECULAR` 0.1); and ground cover is tinted by mapping each atlas's mean onto the ground colour, which over-lifts a two-toned atlas whose light parts sit far above its mean (`lp_tall_grass`: 9 % of texels at 3 to 3.5 times the mean; now capped at 1.8 times).
- Proposal: when a plant asset is added (assets track), record the luminance spread of its colour atlas (the share of opaque texels above 3 times the alpha-weighted mean) in the manifest, and treat a share above about 2 % as needing a cap or a split atlas; and review each new plant at night against the moon and by day against the sun, since a sheen toward the light is invisible from the usual poses.
- Godot/C++ note: no friction specific to C++ here; the shader constants are generated from C++ constants (`foliage_specular_glsl`) so unit tests and the check read one value.
- Status: as built in V3D-14 r10 (6.16); the asset check is for the assets track.

### The flat rig's movement and collision core starts as viewer code (V3D-15, viewer engineer, 2026-12-17)

- Finding: design section 8 places the player rig's movement and collision in the game. V3D-15 needed them now for the flat preview (gravity, jump, ground following on the drawn surface, collision with trunks, boulders and crags), so they are built in the viewer's plain C++ core, with no Godot types: `gdext/src/terrain/flat_walk.*` (the step) and `walk_collide.*` (shapes, `resolve`, `nearest_free`). Obstacles are not physics bodies: they are derived per 16 m cell from the keyed placement the renderer already uses (the same picks as the near tier, so the circles match the drawn stems), cached and built on worker threads, and queried in microseconds (0.0003 ms a frame in a dense wood). Godot's physics would need a body per trunk across the near radius, built and torn down as the camera moves, and would not match the drawn models any better (spec V3D-15 6.4).
- Proposal: the game's flat and VR rigs reuse this core rather than Godot's physics for walking among placed vegetation and rocks; VR collision (stick movement blocked, the view fading in a trunk) is a later stage (Q-V3D-15-5).
- Godot/C++ note: Godot has no way to read held keys by physical key with modifiers in one call, so Alt+letter is read from the key event and the held movement keys from `Input` each frame; key events with Alt held are kept from the movement keys by hand.
- Status: as built in V3D-15, viewer code; for the design (section 8) when the game's rig is built.


### Collision against the drawn mesh, and scripted input for pictures (V3D-15 r3, viewer engineer, 2026-12-17)

- Finding: the flat walk's trunks clipped and the lake showed a straight cut because the flat camera's near plane was 1 m (VR's is 0.05 m); no collision radius could hide that. With the near plane at 0.05 m, collision must keep the eye at least the near plane's corner distance plus a margin from every drawn triangle (0.30 m), so circles round stems were replaced by slabs of each model's drawn bark (convex hulls every 0.25 m) and rocks by solids with a top to stand on. On the test world the eye's least distance to the drawn triangles, walking into 8 trees and up to 4 rocks from 16 directions at five places, is 0.314 to 0.320 m, and the walker stops at most 0.71 m short (one run in 181).
- Proposal: the game's rig keeps the camera's near plane and the body's radius tied (`walk_clearance`), and any new collidable art (buildings, ruins, site plans of design section 7) brings its collision from its drawn LOD 0 the same way (slabs or solids from the mesh), not from hand-made shapes that can drift from the art.
- Godot/C++ note: Godot has no way to feed key input to a running scene from outside under Xvfb without a tool such as xdotool (not installed, and a download is not allowed), so pictures taken "as a player" need a scripted input path inside the extension (`--walk-script`). In C++, `get_tree()` returns an incomplete type unless `scene_tree.hpp` is included by hand; GDScript callers never see such include-order errors.
- Status: as built in V3D-15 r3, viewer code.

### Shader displacement and CPU collision must share one definition (V3D-15 r4, viewer engineer, 2026-12-17)

- Finding: Paul fell into a crag because the crag shader moves every vertex by a keyed noise (up to 1.5 m on an 11 m piece) and the walk's solids were built from the undisplaced mesh. Godot gives no way to read back what a vertex shader drew, so the CPU side now carries a C++ copy of the GLSL (`crag_displace`, float arithmetic as the shader's); the same holds for the mist drift, which the shader computed as speed x clock and which jumped whenever the speed changed (now summed on the CPU and passed in).
- Proposal: any per-instance shape change that matters for collision, placement or the eye (rock variation, wind sway of large parts, terrain relief) is defined once in C++ and the shader text is generated from it or checked against it by a unit test on sample values; time-integrated motion is integrated on the CPU and passed as an offset, never as rate x global clock.
- Status: as built in V3D-15 r4 and V3D-14 r13, viewer code.

### Volume effects marched on world-fixed planes must integrate, not point-sample; and the VR jump's gravity (V3D-14 r16, V3D-15 r7, viewer engineer, 2026-12-18)

- Finding (mist): r15 fixed mist that slid with the head by sampling world-fixed planes, but each sample was a point standing for a whole spacing of ray, so every plane drew a hard line where it met the ground, the water or the mist slab's floor (terraces in the wood, a V on the lake). r16 integrates instead: each interval between two planes is clipped to the ray and takes the exact mean of the mist's height profile (a closed form) with its noise from a point fixed in the world. Fixed in the world and free of steps are separate properties; the unit test checks both (the same world intervals from two eyes; the depth's change for 0.1 mm of ray end a tenth of that for 1 mm).
- Proposal: any later volume effect (rain shafts, dust, ground fog in caves, spell clouds) follows the same rule: noise looked up at world-fixed points, every weight a continuous function of the ray's ends, with a plain-C++ mirror of the layout under unit test.
- Finding (jump): the VR jump uses the flat walk's Minecraft-like arc, `GRAVITY` 32 m/s² (3.3 g) and 9.8 m/s take-off: 1.5 m up in 0.31 s, 0.61 s in the air. In a headset that is a fall three times faster than the body expects, which is probably what Paul felt as "something about the arc". The view is not smoothed or rate-limited in the air.
- Question for Paul: keep one arc for both rigs, or give VR an Earth-like one (for example 9.8 m/s² with apex 1.0 m: 4.4 m/s, 0.9 s in the air; or apex 0.6 m: 3.4 m/s, 0.7 s)? Interim: unchanged.
- Godot/C++ note: shader text is assembled from C++ strings, so a GLSL error shows only when Godot compiles it at run time; the mist's layout and profile have C++ mirrors (`mist_march_samples`, `mist_column_mean`) so the unit tests exercise the arithmetic without Godot.
- Status: mist as built in V3D-14 r16 (7.12); jump question open.

## V3D-14 part 4: weather as built (viewer engineer, 2026-12-18)

- Finding: Godot's `GPUParticles3D` simulates on the GPU from the node's own clock and place, so its drops cannot be a function of the world place and a shared clock; precipitation is drawn as keyed, world-anchored `MultiMesh` drops animated in the vertex shader on the stage clock (spec 8.4 r17), like the fairy motes. Both eyes see the same drops, pictures are repeatable at a fixed `--wind-time`, and the whole layout has a plain-C++ mirror (`drop_place`) under unit test. Proposal: later falling or drifting effects (ash, spores, embers, leaves) use the same pattern.
- Godot/C++ note: the render counters (`RenderingServer::get_rendering_info`) are totals for the last drawn frame across all viewports; reading three of them a frame costs microseconds. Godot gives no per-eye split, so the trace's calls, primitives and objects are both eyes together.
- Question for Paul: snow at 400 drops a cell (200 in VR) and 40 mm flakes reads as light snowfall in the flat pictures; heavier snow costs about as much as storm rain. Keep it light, or go heavier? Interim: light.
- Question for Paul: clear's cloud cover is 0.15 as the spec says (r16's fair look was 0.30); light clouds now sits at 0.50. Is clear too bare? Interim: 0.15.

## V3D-14 r20 / V3D-15 r9: weather on slopes, flakes, falling into rocks (viewer engineer, 2026-12-19)

- Finding (precipitation): a drop's column stood on the ground at the drop's start while the wind carried it up to 28 m sideways, so on steep ground it ended in mid-air or in the slope. The drops now read a small height map (1 m texels over the 80 m of cells plus the drift's margin, rebuilt when the head enters another 16 m cell) and fall to the ground under wherever they are; rock tops come from the walk's collision cells, so they exist in the walk and VR only (the fly view and scripted pictures show drops passing through rocks). Godot/C++ note: a vertex-shader texture read was the simplest way to give 25,000 instances a per-place ground; `ImageTexture::update` replaces the whole 145 x 145 texture each time (no partial update), which is cheap at this size.
- Finding (collision): a rock's blocking outlines were hulls of its vertices, which on large crag pieces (vertices metres apart) missed where a face crosses a level; the VR walk then stood the feet on the ground under a face 2 to 4 m high. The outlines now include the triangles' level crossings. They are still convex, so in a hollow of a large crag they block more than the drawn rock; a non-convex outline (or per-triangle tests) would fix that if Paul meets invisible walls among big crags. Interim: convex.
- Question for Paul: cloud drift is now 12 + 36 x wind strength m/s (1.5 times r19), as asked. Snow flakes are a soft six-armed star or an irregular clump near and a soft speck far; is the star too crisp or the clump too blobby in the headset? Interim: half each.
- Build finding: `linux-clang-debug` with `-DUNMAPPED_BUILD_GDEXT=ON` does not build on this machine's clang (it was not configured for the extension on this branch before r20): 313 `-Wdouble-promotion` errors in 25 files of `gdext/` (for example `double x = 0.0f;` in `walk_collide.hpp`'s `Shape`, and `float` members passed where `double` is wanted in `viewer_check_zoom.cpp` and `water_test.cpp`), none in lines r20 changed. GCC and MSVC accept them, and CI builds the extension only with `linux-gcc-release` and `windows-msvc-release`, so nothing caught it. Proposal: a viewer-engineer task fixes them (explicit casts, `0.0` for double literals), and CI builds the extension with a Clang preset too.

## V3D-14 r21 / V3D-15 r10: findings from Paul's second headset run of 2026-12-19 (viewer engineer, 2026-12-19)

- Finding (VR lift): the eye's easing toward the ground (2 m/s up) was written for stepping onto things, not for running across a rock top while the ground under it falls away; at 6 m/s the eye sank up to 1.5 m into the rock. The view now never lags more than a step (0.6 m) below the feet (V3D-15 16.9). Lesson for the in-game walk: any rate limit on the view must be bounded by the body's own position, never only by time.
- Finding (precipitation): a drop's height must be a monotone function of its life, not "ground under where it is now plus the rest of the column"; with a drift faster than the fall up a slope the latter rises. Drops now fall in a straight line from above the highest surface under their path to the surface at their end place, end at their keyed place (so upwind of the head is never bare), and the wind is taken anew only at a life boundary (V3D-14 8.4 r21). The vertex shader repeats a C++ function term for term so that a unit test can check it; a shared description (one source for both) would be safer, but Godot's shader language cannot be generated from C++ without a build step of our own.
- Friction (Godot in C++): there is no sampling profiler available here (perf is blocked by `perf_event_paranoid`), and Godot's own profiler sees only scripts and engine sections, not GDExtension code, so main-thread hitches were found with a hand-made section timer (`SectionTime`, printed with `UNMAPPED_SECTION_TIMES=1`, kept for later rounds). Also: `ImageTexture` has no partial update (known from P4), and a `WorkerThreadPool` task cannot be cancelled, so a map job for a cell already left still runs to the end and is thrown away.
- Open (hitches): a tour jump still holds the main thread 23 to 30 ms in a drawn run (45, 36 and 26 ms before r20), now mostly the jump's wind (8 ms) and low-mist (16 ms) updates, which predate r20. Proposal: move those two to workers in a later round; standing and walking frames are 0.1 to 0.6 ms of main time.
- Question for Paul: the position readout (V3D-15 16.10) is on the left thumbstick's click, off at start, `--readout on` to start with it. Is low in the view (0.3 m down at 0.9 m) readable without being in the way?

## V3D-14 r22 / V3D-15 r11: findings from Paul's third headset run of 2026-12-19 (viewer engineer, 2026-12-19)

- Finding (VR walk): Paul plays seated without `--vr-eye`, so his eye is only about 1.15 to 1.2 m over his feet; the walk's tests had assumed 1.7 m. A view that lags behind the feet on a climb puts a low eye into the rock it climbs. T294 now runs with a seated head; proposal: keep a seated case in every walk test and decide whether a seated player should get a raised eye by default.
- Finding (VR walk): his one deep sinking was a landing from flight over a crag, which cut him to the ground inside it (V3D-15 16.11). A landing is now a placement into the nearest free place.
- Friction (collision): a rock's outline is a set of convex hulls at 0.1 m levels, so a step of 0.55 to 0.6 m (just under `STEP_UP_M`) can read as a wall, and a second stair of the same height stops the walker. Proposal: a finer or exact outline near the step height in a later round.
- Friction (Godot in C++): the first use of a shader or a font size compiles or rasterizes on the main or render thread, and GDExtension code has no hook to warm a pipeline ahead of time. What works is to make every material and node at open and draw it once out of sight (the drops, the low fog and the tour panel's glyphs, V3D-14 8.7 "r22 hitches"). Proposal: a small shared "warm at open" list in the extension for every material that appears later (lightning, new weather kinds), so this does not have to be found again by trace for each one.
- Finding (water): fen water's straight edges came from a per-piece stained flag shown by a threshold on an interpolated kind, and from a level grid that stopped one diagonal step too short (V3D-12 r22). Both are fixed generally. The edge check T135 counts an edge at alpha 0 as hidden, so it never saw the second cause; the load now prints a measure of edge vertices faded over open water (2,512 before, 380 after). Open: the 380 left (ends of channels, and rivers above their flood plain).
- Open (hitches): a tour jump's worst frame is 4 to 8 ms of main thread now (24 to 45 ms before). What is left is the near tier's first frames at the new place (terrain and cover, up to 7 ms), and a 9 to 12 ms frame now and then while running or flying across cells, which was there before this round.

### Gods as constellations, with a turning sky and seasonal favour (Paul, from his daughter's idea, 2026-12-19)

- Idea: each god of the world's pantheon has a constellation in the night sky. The sky turns over days and months, so each constellation is high at its own time of year. While a god's constellation stands high, that god's people get a boost of some kind (for example the elves while the elven god is high).
- Paul likes it; it is not yet decided or specified. Recorded by the 3D track lead so it reaches the design conversation.
- What it would need, by part:
  - Design: a calendar (length of the year, months or seasons, their names), which gods have a constellation (each race's creator god, or the whole pantheon), and what the boost is and whom it reaches. The boost is runtime gameplay and reads the world file only.
  - Generator: a constellation for each god from the seed (star positions and brightness on the sky sphere, a figure of lines, the season it culminates), stored in the world file so that the viewer, the lore and the game agree. That is a schema change (hard rule 7). The chronicle and lore books could then name the sky ("born under the Stag").
  - Viewer (after V3D-14): the night sky drawn from those stars instead of a fixed field, a date as well as a time of day, and the sky's turn with the date. V3D-14 fixes the day to one spring day at latitude 52 and has no running clock or seasons (its decision Q1), so this belongs with the stage that adds the calendar.
- Paul's answers (2026-12-19): the favour follows the season. The player sees the constellation in the night sky, but the effect holds all day and night while its season lasts. Cults and religions track it, and it may be tied to their quests and the like.
- Still open for the design: the calendar itself, which gods have a constellation, and what the boost is.

### V3D-14: lake mist and swaying plant shadows (Paul, 2026-12-18)

- Q-V3D-14-11: the mist over still water stays where nothing else draws the fog pass (a lake at dawn, dusk or twilight with no mood haze), at its cost of about 0.2 to 0.3 ms.
- Q-V3D-14-12: plant shadows sway by default; `--wind-shadows off` remains as an option.
- Paul judged both in the headset and confirmed them to the lead on 2026-12-20 ("they looked good to me"). No world byte and no code changes; the build already behaves this way.

### The digest of 2026-12-20 applied to the design doc; Paul's answers of 2026-12-20

- Applied: the design conversation applied `proposals-digest-2026-12-20.md` and Paul's answers (commits 94ccdb97, 46aba8a4, 50ce4f9c and 64d73ade). `design.md` is current to 2026-12-20.
- Calendar (Q-D20-1): a year of 210 days in fifteen periods of 14 days, one per god of the pantheon. A period is called a tide and is named for its god. The order is mixed by what each god governs: harvest at harvest time, the war gods in the campaigning season, death and ruin in winter, the creators spread through the year in the order their peoples awoke, and no camp holding more than two tides running. Seasons follow the sun.
- Constellations (Q-D20-2): all fifteen gods have one, generated from the seed and stored as a derived table. A schema addition, no history change.
- Favour (Q-D20-3): a creator god's tide favours its people (festivals, warmer receptions, a small edge for a player of that race); a domain god's tide favours its faithful (divine favour refills faster and has a higher cap) and gives a themed bonus to what it governs, such as smithing and enchanting in the craft god's tide. Cults hold rites in their god's tide. Effects are near 10 to 20%, and no quest is locked to a tide.
- Land moods (Q-D20-4): a derived table of mood sources shaped like `land_mark`, with corrupted, enchanted and hallowed ground, derived with the creatures of place (P6-08a).
- Blighted waste (Q-D20-5) is evil ground: the dead core of a blight, with the corrupted wood as the ring around it.
- Clock and weather (Q-D20-6): latitude 52 north; 20 game minutes per real minute, adjustable; weather a fixed function of seed, place and game time; schedules by clock hour, lamps by the sun; about 1.5 ms of the VR frame for atmosphere; visible seasons later, the cheap ones first.
- Local guilds (Q-D20-7): the player cannot join one as a faction. They give work through townspeople's tasks, and training and prices by town standing.
- Digest items Paul confirmed: A5.2, A6.1, A6.5, A7.1, the sliver rule of A7.3, A7.6 (as the intended form), A12.1, A12.2, and the faerie veil's behaviour (signs, on the map only once found, a gentle fade in VR, a sign or guide for quests) without the 20 m figure, which is tuning.
- Dropped from the design doc: the six governing-house names of A7.3. They stay in the kit data as working labels; the titles imply how each people governs its towns, which Paul has not decided.
- Still open (Q-D20-8, Q-D20-9): the moon and its phases, and which seasonal looks come first.
- What it means for the build: (a) P6-08a's spec gains the land-mood table beside the creatures of place (a schema bump with that stage); (b) a derived sky table, the constellations and the order of the tides, needs a stage of its own in P6 (the lead proposes P6-08d, after P6-08a; neither changes history); (c) the 3D track's later sky stage reads that table, and its clock moves from one fixed spring day to the 210-day year; (d) the governing-house names are labels in data only, so no text shown to a player should depend on them yet.

### Creatures of place and land moods (P6-08a), Paul's answers of 2026-12-20

- Paul accepted every recommendation of the spec's section 27 (Q-P6-08a-1 to 5): the roster of 27 kinds ships as listed (names are data); a fitting creature may take over a dungeon that earlier stages left to unnamed beasts or a drawn monster kind, never one held by a named monster, a horror, a cult or the restless dead; the wild starts sparse, with a floor of 12 creature places of 6 kinds, one not hostile, in every world; quest hooks for creatures wait for P6-10; hallowed ground comes from shrines of good gods, long-standing temples of gods not evil and places such a god blessed, enchanted ground from woods the faeries held long (which stay enchanted after they lose them), standing faerie towns, refuges, casters' towers and good relics at rest, and blighted waste is the dead core of a blight.
- Status: decided; the as-built entry follows at the merge.


### The cheapest seasonal looks, in the order the viewer could take them (3D track lead, 2026-12-20; for Q-D20-9)

- Asked for by the lead's digest of 2026-12-20. A view, not a decision. The costs are read from how the viewer draws today (V3D-14 as merged), not measured; each step would be measured in the headset before it is kept. The rule behind the order: a seasonal look is cheap when it is one number (the day of the year) fed to shaders and rules that already run, and dear when it needs new geometry, a new pass or a second set of assets. Atmosphere has about 1.5 ms of the VR frame, and none of steps 1 to 5 should add a pass.
- 1. The sun's path and the length of the day. The viewer already places the sun for latitude 52 on one fixed spring day; the date becomes an input. No drawing cost. With it come the long dusk of summer and the low winter sun, which change the look of every place more than any other step. The turning night sky comes with the sky table (P6-08d).
- 2. A seasonal temperature. Weather is to be a fixed function of seed, place and game time; the viewer already turns rain to snow by the local temperature and height. A yearly swing in that temperature moves the snow line down in winter and gives snow in the lowlands for part of the year, and shifts how often mist forms. No drawing cost.
- 3. Colour by season for grass, ground cover and broadleaf crowns: one tint curve per plant group over the year (fresh green, summer green, yellow and rust, grey-brown), applied in the plant shaders and equally to the far impostors, which are tinted cards, so near and far agree. Conifers keep their colour. Cost: a multiply; no new assets.
- 4. Lying snow as a look, not a depth: above the seasonal snow line, and after snowfall for a time, the terrain shader whitens ground by height and slope, and rocks and crowns whiten by how far a face looks up. No geometry, no footprints. This also answers Paul's wish of 2026-12-19 for snow that gathers on ground, rocks and trees. Cost: small per pixel, but it touches every material, so it is the first step that needs a careful headset measurement.
- 5. Ground cover by season: which flowers and seed heads a cell grows is already a list per place; a list per season is a rebuild of cover cells when the season turns (four times a year, or at load), not a per-frame cost. Fireflies and sparkles by season are a change of a rule.
- Later, each dearer: leaf fall (leaf cards can be thinned by an alpha threshold in the shader, but the impostors are baked with full crowns and would need a second atlas, and a bare wood lets far more light and far more distant objects through, which moves the frame cost of forests); ice on ponds and pools (a material and a collision change, plus the question of walking on it); falling leaves and blown snow as particles; snow with depth; frozen waterfalls.
- For the design, three things the order depends on. (a) Fifteen tides do not divide into four seasons: the viewer needs one function from the day of the year to a season phase, the same one the generator and the lore use, and the place of midwinter in the year of tides. (b) Whether evil land, blighted waste and enchanted woods follow the seasons or stand outside them (an enchanted wood in leaf in midwinter is cheap and tells the player something). (c) Whether a season changes where the player can go (ice, deep snow); if not, steps 1 to 5 are looks only and can come in any release.

### The great matter: a new P6 stage (Paul, design doc at 660225cb, 2026-12-20)

- Decision: the game has no scripted main quest. Every world has one great matter, the largest thing its history left unresolved (design section 5, "From history to play"). The generator chooses it in derivation and stores it as a derived record with its places. It is a schema change, and it has a floor: every world has one.
- For the build: a stage of its own with its own spec, named P6-09b here, after P6-09a new named monsters (which reopens history) and before P6-10 the phase close. How "largest" is scored is for the spec writer to propose and for Paul to rule on; the spec's questions get rows in the questions file then. Quest hooks (P6-07) and the creatures of place may be read by it; no merged stage changes.
- P6's remaining order as the lead plans it: P6-08a creatures of place and land moods (in integration), P6-08d the sky table (constellations and the order of the tides; the design doc's stage list does not name it yet), P6-09 site plans, P6-09a new named monsters, P6-09b the great matter, P6-10 phase close.
- Open (Q-GM-1): one great matter or several, judged in playtests; one is built.
- Recorded, no world-file change (design section 9): few townspeople have a task (about 3 in a village, 8 in a town, 15 in a city, tuning values), each offered once, and most of what they give is rumour pointing at stored hooks, quest lines and the great matter; guild, order and faith quest lines are about 15 to 20 quests in three or four acts, ruler lines 8 to 12; no endlessly repeating jobs, guild jobs being a small finite set each bound to a fact of the world; dialogue uses a very small helper model beside the dialogue model, recent events on the fact sheet, and NPCs overheard talking to each other. Section 12 also extends two open items (enrichment cost per Claude model; a local model against Claude on the same dossiers).

### The moon, seasonal looks and one great matter: Paul's answers of 2026-12-20

- Q-D20-8: the moon and its phases wait for the stage that stores the sky (P6-08d); its spec proposes them and the question returns then.
- Q-D20-9: the order of seasonal looks is the 3D track's list (its entry above): sun path and day length by date first, then a seasonal temperature for the snow line, colour by season, lying snow, ground cover by season, and leaf fall, ice and particles later. The three points that entry leaves to the design (a day-of-year to season function over the fifteen tides, whether enchanted and evil land follow the seasons, whether seasons gate movement) are still open and go to the design conversation with the next digest.
- Q-GM-1: one great matter per world is built; several are judged in playtests.

## V3D-08 T70: a cover hash that differed between runs (viewer engineer, 2026-12-20)

- Traced: the cover placement is deterministic (seed 42 at 512 and 1024, seed 43 at 512; 104 runs, half with six busy loops beside them, one hash per world and run kind). The difference was in the check: its T70 hash left out a kind wherever the run's own V3D-09 cover list of it was empty, so runs a and b on seed 42 at 512 hashed different subsets of the same placement. Fixed in `terrain_check_models.cpp`; the check adds the pair a42 and b42 on that world (V3D-08 spec, as-built note of 2026-12-20).
- Found along the way, not fixed: T172 (rock models toned by their ground) fails on seed 42 at 512 at the forest with boulders on, the same line in every run. A matter for the next V3D stage that touches rock models.
- For the design: a check that compares two configurations should hash a quantity defined independently of either configuration; T70 also no longer compares worker against main thread (run b went to workers in the V3D-09 trim), which the spec's row still says.

### Creatures of place and land moods as built (P6-08a, generator 0.57.0, schema 33; lead, 2026-12-21)

- Schema change (hard rule 7): schema 33 adds the tables `land_mood`, `creature_kind` (with the column `quest`), `creature_rule` (with the column `sources`) and `creature_place`; the quest template T26 `creature_sought` is a new row of `quest_template`. The stages `moods` and `creatures` run after `plans`, and `hooks` moves to the end of the pipeline so that a hook can point at a creature. Spec: `docs/specs/p6-08a-creatures-of-place.md` r4.
- Paul's decisions in the session. P-1 (2026-12-20): friendly creatures are rare, one or two per world and never none, and each has a quest reason. P-2 (2026-12-20): given the strength of evil in this world there is more corrupted ground than friendly creatures; every world has at least three corrupted rows, from seven further dark sources and a floor. P-3 (Q-P6-08a-6, 2026-12-20): the four reasons to seek a friendly creature and the two new friendly kinds are accepted for now. P-4 (Q-P6-08a-7, 2026-12-21): the two friendly creatures lie in different regions.
- For the design conversation: Paul may later tie the friendly-creature hooks to a larger quest line (P-3); the design doc's list of derived tables should name the land moods and the creatures of place, and its bestiary the 29 kinds as data.
- Lead rulings L-1 to L-21 and the rules R-1 on are in the spec (section 31 and before it). The ones that read the design: a creature never displaces a named monster, a horror, a cult or the restless dead (R-2); a mine of a standing hold or beside a standing town is worked and never a candidate (R-10); friendly places take the first row ids (L-14); once a friendly place stands, no other is placed in its region, also by the floor, so a world may have one (L-18); every later `creature_sought` hook takes a giver town other than the first's (L-20).
- Deviation to note: the creature roster is its own data kind `creature` beside `beast` and `monster` (creatures of place do not act in history; the named monsters that do are P6-09a).
- Status: built and merged at 0.57.0. Open items in the spec's section 32, for P6-10.

### Organic, terrain-bounded edges for land moods and land marks (Paul, 2026-12-21; planned as P6-08e)

- Paul, on the sample map of P6-08a: the corrupted lands are "so round"; it would be good to make them "more organic looking", and "things like rivers/running water/hills/mountains make a nice boundary for this sort of thing". He does not want a legend built into the CLI map for now.
- Cause: a point row of `land_mood` and of `land_mark` stores a centre, a radius and a strength, and every reader draws and tests a disc.
- Proposed rule (lead; the spec decides the details): the stored row keeps centre, radius and strength, and the radius becomes how far the mood can reach, not its shape. The covered cells are those reached by an integer spread from the centre whose cost rises steeply at a river or other running water, at a climb onto hills and at a mountain ridge, so a blight fills its valley or its bank of the river. One library function gives the shape, and the map, the 2D viewer, the 3D track and `mood_at` all use it, so no two readers disagree.
- Consequence: world bytes change, since creature anchors and anything else that tests "inside a mood" move; generator version bump, goldens re-recorded from the references, the sample regenerated. Whether the shape is stored (a schema change) or recomputed by the shared function is the spec's first question.
- Scheduled as a small stage, P6-08e, before the phase close. Whole-region rows (radius 0) are unchanged.

### Design doc at a37c63a1: the digest of 2026-12-21 applied, seasons across the tides, sound (Paul, 2026-12-21)

- Applied (1783609a): the entries "Creatures of place and land moods as built" and "Organic, terrain-bounded edges" above are in the design doc (the second as intent only, "Edges that follow the land"), and from the T70 entry the general rule for checks. The design's P6 stage list puts the edges stage after the great matter and before the phase close; the lead follows that order (the stage keeps the name P6-08e).
- Decided for P6-08d, the sky table (7c2f2796; Q-D20-9a): the year begins at the spring equinox on the first day of the first tide; midsummer day 52, autumn equinox day 105, midwinter day 157; the season phase is the day of the year over 210, with the sun's height and the day length from a sine of it held as an integer table shared by the generator, the lore and the 3D world; warmth lags by about 12 days. The eighth tide is the harvest god's, the twelfth the death god's, the thirteenth the ruin god's, and the war gods hold two of the fourth to seventh; the spec places the rest, the creators included, with no camp holding more than two running. The moon (Q-D20-8) is still for that spec to propose.
- Decided (d63de571; Q-D20-9b and 9c, which close the three follow-up points of Q-D20-9): land under a mood stands outside the seasons; seasons are looks only for now, with no ice to walk on and no snow that closes a way.
- Decided (a37c63a1; Q-D21-1): sound and music as assets made at development time, voice as a later milestone, and an audio test on the laptop to choose the models (`docs/handoff-asset-tests-3-audio.md`, for the laptop session when Paul hands it over). No world-file change.
- No change is asked of any merged stage.


### P6-08d the sky table as built (lead, 2026-12-22)

- Schema 34 (hard rule 7): five new tables, `sky_day`, `sky_tide`, `sky_constellation`, `sky_star` and `sky_line`, written by the derivation stage `sky` after `creatures` and before `hooks`; data kind `asterism` (sixteen shipped figures), tuning `derive.sky`, streams 177 to 180. No history byte and no earlier table changes. Spec `docs/specs/p6-08d-sky-table.md` r2.
- Paul's decisions. P-1 (2026-12-21, Q-P6-08d-1 to 6, all as recommended): the moon has a month of 30 days, seven moons a year, the first new moon drawn per world; the tilt is 21.34 degrees; no background stars are stored (the 3D track keeps its own fainter field); creators of absent peoples leave their tides free and the creators are spread as evenly as the rules allow; the sixteen figures and their names; the camp rule counts across the turn of the year. P-2 (2026-12-21): the constellations were too small; they are now 20 to 27 degrees across in three bands of height, and the chart carries names. P-3 (2026-12-21): more stars per figure so that the shapes are obvious (10 to 15). P-4 (2026-12-22): the Sheaf, the Claw and the Broken Tower redrawn from approved sketches.
- Lead rulings (spec section 24): L-1 the variety target is at least 8 distinct tide orders in 200 default worlds (62 measured; 64 are possible); L-2 midsummer and midwinter are days 52 and 157 by definition; L-3 to L-5 and the readings I-1 to I-4; the size bound SY9 restated to a world-file growth of at most 48 KB (40 KB measured, row payload about 13 KB).
- For the design conversation: (1) design 7 says the autumn equinox on day 105 "opens the eighth tide", but tide 8 runs from day 99 to 112, so the equinox falls in the middle of it; (2) at latitude 52 days of 8 to 16 hours need an axial tilt of 21.34 degrees, not Earth's 23.4; (3) the even spread of creators through the year is a preference, since a strict rule is impossible with six peoples present; (4) with the fixed tides and the spread preference, tides 9 to 15 are nearly the same in every default world, and loosening the spread would give far more orders (Q-P6-08d-7, open).
- Carried to P6-10: the audit's advisories A1 to A3, the chart's small zenith figures, the Gods-tab sky line of the 2D viewer, the three stale slow identity goldens.

- Q-P6-08d-7 (Paul, 2026-12-22): the even spread of the creators through the year stays as built; "variety in tides isn't a very important aspect of variety". Tides 9 to 15 being nearly the same in every default world is accepted, not an open item.

### Design doc at e9fe6e9a: outlaw camps as a P6 stage, life in the wild, what stays cleared (Paul, 2026-12-23)

- Four design commits since 833af7df (e53adf8e, da2c3186, d67cc14e, e9fe6e9a), `design.md` only. No change is asked of any merged stage.
- P6 gains a stage, outlaw camps (design 5 "Outlaws", 13 stage list): hostile people on the roads and in ruins come from their region's history (deserters and survivors of a lost war, exiles, the remnant of a guild driven out, cult exiles, raiders from a hostile neighbour); a region long at peace under a strong realm has few. Derivation places the camps and stores each with its place, its cause and the events behind it, so a camp can carry a quest hook and shows in the viewer. A schema change with its own spec and a floor for the poorest world; the spec writer proposes causes, counts and placement and Paul rules on them. It runs once history is final. The lead names it P6-09c and follows the design's order: P6-09 site plans, P6-09a new named monsters, P6-09b the great matter, P6-08e edges of moods and marks, P6-09c outlaw camps, P6-10 phase close.
- Runtime design, recorded here because derived records must serve it (no world-file change now): lesser enemies follow the theme of their dungeon (skeletons and lesser dead in a barrow, cultists in a sanctum, a monster's brood in a lair, vermin and regional beasts in an empty ruin), and the stored inhabitant is the chief occupant; a wilderness as busy as Skyrim's, with passive animals per biome and animals in settlements (design 7 "Animals"); what stays cleared (named monsters, creatures of place and dungeon occupants never return; a cleared camp stays cleared, with a small chance of a different band much later; wildlife renews over a few game weeks); hunting for meat and hides, while fishing, taming and mounts wait; attack on sight lasts about ten years after a raid; a player of another people may enter a faerie town and is out of scale there; spells that change the player's size are an open item; the order of seasonal looks is in design 7; one unique dog, Ollie, in every world, runtime only for now.
- New open items of design 12: wildlife and encounters, mounts, spells that change the player.
- For the specs to come: the outlaw camp spec should say how a camp relates to the `dungeon` inhabitant ("chief occupant") and to P6-09's structures when a camp sits in a ruin, and whether "a different band much later" needs anything stored (the lead reads it as runtime only).

### P6-09 site plans as built: stored interiors, great dungeons, deeper holds (lead and Paul, 2026-12-23)

- Schema 35 (hard rule 7): nine new tables, `structure`, `structure_site`, `structure_level`, `structure_room`, `structure_link`, `structure_item`, `structure_digger`, `structure_kit` and `structure_style`, written by the derivation stage `structures` after `creatures` and before `sky`; streams 181 to 184. No history byte and no earlier table changes. Spec `docs/specs/p6-09-site-plans.md` r3.
- A deviation from design section 7, which has interiors generated at runtime from a layout seed: the world file stores the room graph (rooms, levels, links, states, what lies where), so that quest hooks, the viewer and the game agree on what is inside a place; the runtime still makes the geometry and dressing. Battlefields and graves have no plan. Buildings on town plots have no stored interior; only dungeons under a town are stored (Q-P6-09-4).
- Paul's answers Q-P6-09-1 to 10 (2026-12-22) are in the questions file: layouts by kind of place (mine, cavern, built, crypt, hold), major catacombs, creatures that dig, holds in three dimensions.
- Paul, 2026-12-23. Q-P6-09-11: the great dungeon is chosen by prizes before size, "prizes are more important than size"; it will be tied to the bigger story and quest arc, and several great dungeons are welcome: they "give the big quest arc more to work with and some that turn out not to be part of the big arc could be used in smaller quest lines". Built as up to three per world, each with an occupant or a prize (194 of 200 default worlds have three). For P6-09b: the great matter should tie its places to the great dungeons where they fit; the others stay marked for smaller quest lines. Q-P6-09-12: quarters go below at lower populations (1,000 and 3,000), "bigger underground areas adds more to how interesting the world is without running into the problem of the cities being too big to fit that we have when they are on the surface. This applies to dwarven holds too." Q-P6-09-13: overlapping dwarven halls get the lighter fix for now (a gallery that would cross a hall drops a level). Q-P6-09-14: merged with thin goblin warrens (a hall and four galleries whatever the population), to be enriched in the next stage, planned as P6-09d richer holds.
- For the design conversation: (1) "Ultimately we want multi-level, interesting dwarven holds" (Paul): holds as real three-dimensional places, a great hall as the equivalent of a square, quarters below each other; (2) the player may need a 3D map of the place they are in to follow where they are, as in Daggerfall, whose map was notoriously hard to follow and which Daggerfall Unity's map partly fixes; (3) section 7 should say that the room graph of every interior is stored in the world file.
- The target "a burrow joins two structures in at least 2% of worlds" is dropped: none occurs in 200 default worlds; the rule stays and rests on fixtures.
- Carried to P6-10: the world critic's F4 to F10, the audit's advisories, site plans in the 2D viewer.

### V3D-16 frame cost: Paul's answers to its six questions (2026-12-20)

- Spec `docs/specs/v3d-16-frame-cost.md` r2, section 13. Paul: "Yes to all recommendations".
- Q-V3D-16-1: the targets are the goal (headset GPU median at most 4.5 ms and p95 at most 6.5 ms over the measured tour, heavy places p95 at most 8.5 ms, the hitch bounds, the desktop bounds, atmosphere at most 1.5 ms a stop). A target that needs a change to an accepted look comes back to Paul with its cost.
- Q-V3D-16-2: the desktop (RTX 2080 Ti, 3440 x 1440, 60 Hz) is the flat-screen reference machine, the laptop the VR one.
- Q-V3D-16-3: lower detail while flying above 20 m/s is allowed, restored within 2 s of slowing.
- Q-V3D-16-4: a vegetation budget per view at `vr` only, if the measurements show near vegetation is the cost; pictures first.
- Q-V3D-16-5: a third quality level `low` only if the desktop misses its bounds after the other parts.
- Q-V3D-16-6: a changed white-water look at fen and fairy streams is decided later on side-by-side pictures with their cost.
- For the lead: rows for the questions file, all six decided.


### V3D-16 part 0: findings from building the measuring tools in C++ (viewer engineer, 2026-12-20)

- Hiding a class "after it is built" cannot use visibility. Godot's per-node visibility also stops the near tier's own bookkeeping, and Terrain3D rebuilds its instancer when its node is hidden. The tools use a render layer mask of 0 instead (Terrain3D: its own `render_layers`, `cast_shadows` and `instancer_mode` properties). For the design: a cost switch for anything new (towns, creatures) should be a layer bit from the start, not a visibility toggle.
- Godot gives GPU time per pass only through the rendering device's captured timestamps, matched by name ("opaque", "alpha", "shadow"). The names are not a stable API: a Godot upgrade may break the pass split of `--attribute`, which then reads 0 for a pass and still gives totals.
- Godot has no frame callback between process and draw other than `frame_pre_draw` and `frame_post_draw` signals, so a span recorded at post-draw (the trace itself) falls outside the main thread's window and is carried to the next frame. Nothing is lost, but a span's frame is off by one.
- The existing debug-preset walk check (V3D-15, `--walk-check --at-forest` on the 1024 world) takes about 290 s on `linux-gcc-debug` against the step limit of 120 s, so `gdext-terrain-check` fails on that preset before and after V3D-16; T264 (V3D-14, mist across the fen edge) is flaky on the debug preset (one baseline run of two failed). Both predate V3D-16 and are left for the lead.
- Godot's overdraw view works in the stereo proxy's multiview path (W111): `--debug-draw overdraw --stereo-proxy` draws both eyes.
- V3D-16 part 1 (viewer engineer, 2026-12-21): writing Godot code purely in C++ against a vendored plug-in hides state. Terrain3D copies its render layers into its mesher once, at setup, so setting `render_layers` on the node changes nothing until something sets the mesher up again; the attribution's `terrain` class read 0.00 ms for a day because of it. A plug-in's setter is not a contract: a tool that changes one should check the result (here the frame's primitives), not the property.
- V3D-16 part 1: GPU work that a shader discards still costs its triangles. The stones along water were drawn per 512 m tile and collapsed in the vertex shader past 150 m, so a million triangles a frame went through the vertex stage for nothing. Node ranges, not shader cut-offs, should bound what is submitted; a shader cut-off is only the soft edge.
- V3D-16 part 1: Terrain3D's instancer draws one MultiMesh per 32 m cell, mesh and LOD; its far cards are 1,500 to 2,300 draw calls and about 1 to 1.3 ms at the heavy stops. The cell size is a constant of the vendored plug-in; making it larger (or drawing far cards ourselves in larger tiles) moves the far cut and the near-to-far hand-over to coarser steps, a visible trade for Paul to weigh.
- V3D-16 part 1b (viewer engineer, 2026-12-21): the ground's cost is its fragment shading, and it scales with the share of the screen the ground covers (29 % in the dense wood, 43 to 73 % on the mountain stops), so it will grow wherever a view is open ground, which towns on hillsides are. Its largest parts are Terrain3D's bilinear blend of four control cells (each with up to two textures, albedo and normal, anisotropic) and the V3D-13 side projections on steep ground (two or three texture passes). Every remaining saving there changes the look at range, so it is a quality-for-frame-time choice for Paul rather than a free fix: proposed as a distance-based ground level of detail (one cell, one projection and no normal texture past some tens of metres), measured on the real display and shown in pictures before any part is chosen. C++-only friction: Terrain3D generates its shader at run time, so measuring a part of it means patching generated text by anchor strings, which a plug-in upgrade silently breaks; the tool names every anchor it does not find. Godot also refuses `return` in `fragment()`, so a shader cannot be cut short; the measuring tool wraps the rest in a block that never runs.

### V3D-16 part 2a: one control cell past a distance, for Paul's decision (viewer engineer, 2026-12-21)

- Built behind `--ground-blend-far <m>` (off by default everywhere; spec r7, README "part 2a"). Past D the ground reads one control cell's textures instead of four, with a band from 0.75 D in which the four cells fade into that one, so no line shows. On the virtual display it saves about 1.5 ms at the open mountain stops 7 and 8 (D 40 to 160 alike) and nothing measurable in the wood or near slopes; the desktop's over-budget stops are 7 and 8, so it is aimed at the right places.
- The cost to the look: with Terrain3D's own choice of cell (`floor`) texture edges between rock, grass and scree turn into cell-grid sawtooth steps past D, plainly visible at 80 to 160 m. A dithered choice (one of the four cells by a hash of the ground position, the bilinear weights as chances; the default form) keeps the edges' course as a fine speckle and differs from today's picture on 1 to 3 % of pixels by more than 8 of 255 at D 80. Stills cannot show whether the speckle shimmers when moving; that needs the headset or the desktop.
- Recommendation: try `--ground-blend-far 80` (dither) at stops 7 and 8 in the headset; if the far edges do not sparkle, set it at `vr` (and on the desktop's `flat` if its stops 7 and 8 stay over 16.6 ms). Decision for Paul; nothing is turned on.
- For the design (C++ only): Terrain3D's ground shader is generated text, so every change is a substitution on anchors in it; a Terrain3D upgrade can silently move one. The patch is all-or-nothing and names a missing anchor, and its unit test holds the anchors, but only a run against the real shader proves them. A first draft also reused a name of our own earlier insertions (`unm_k`, the steep projection's loop variable), caught by the unit test before a run; Godot reports a ground shader compile error only in the log, so a grep for the "ground blend far" line and for shader errors belongs in every picture run.
- The desktop run of 2026-12-20 lost stop 9: no frame was drawn for 37.9 s while the loop kept running at about 7 ms an iteration, which matches Godot's 6.9 ms sleep when no window can draw (most likely the window was minimised or hidden by the window manager; not confirmed), and the scripted tour went on unseen. Fixed: the tour now waits for drawn frames, and a stop with under 300 still frames is flagged in the summary.

### V3D-16 part 2b: four equal control cells shaded once, and jump hitches (viewer engineer, 2026-12-21)

- Paul's decision (2026-12-21): a short hitch right after a tour jump matters little ("Players won't be jumping around much if at all"). The two jump-window targets of V3D-16 section 4 (J1: no jump over 33 ms; at most 3 late frames a jump) are dropped as goals and stay as reported figures only. Hitches while walking or flying still count. Recorded in the spec's section 4 (r8).
- Built behind `--ground-equal-cells on|off|show` (spec r8, README "part 2b"): where the four control words a ground pixel blends are equal, read the textures once. It is pixel-identical (0 differing pixels at ten views), but it is **off by default** because it saves nothing: it fires on 0 to 1.06 % of ground pixels, and the cost moved by -0.10 to +0.01 ms.
- Why the premise did not hold: the part 2a pictures differed only along texture edges, which suggested most pixels blend four identical cells. They do blend the same texture ids, but (a) the blend byte of the control word differs between neighbouring cells almost everywhere, since our passes write it from continuous fractions, and (b) Terrain3D detiles per control cell, so four equal words still draw four differently rotated and shifted copies of a texture. Their weighted mix is what softens the detiling seams. Reading one copy instead would change the look, and so would applying the height-blend sharpness once at weight 1 where two textures share a cell. An exact shortcut must also require equal detiling centres, which only the 15 to 20 m rock and coast textures meet on 4 m cells.
- For the design: the four-cell blend is mostly paying for detiling and blend variety, not for texture edges. A cheaper ground would have to give up one of those: detiling by a coarser grid than the control cells, or fewer distinct blend values. Each changes the look, so each is a choice for Paul and not a free shortcut. Part 2a's `--ground-blend-far` stays the measured option for the far ground.
- C++ only: copying a function of Terrain3D's generated shader also copied a `#define` inside it. Godot's preprocessor then failed with no message of its own, passed the raw text to the compiler, and the log showed only `Tokenizer: Unknown character '#'` at line 18. A grep for shader errors in every picture run caught it. The copy now leaves `#define` lines out, and a unit test holds that.

### V3D-16 part 3: the sky haze in the sky shader (viewer engineer, 2026-12-22)

- Built behind `--sky-haze pass|sky` (spec r9, README "part 3"), **off by default** (`pass` is pixel-identical to before). For Paul to judge: `sky` draws the canopy's sky haze in the sky shader and skips the full-view low-fog pass wherever the layer has no density and no mist is near. It saves 0.6 to 1.0 ms at the wooded and mountain stops 2, 6 and 7, and nothing where a mood gives the layer density (stops 3, 5 and 8 at noon, the fen at dusk).
- What differs to the eye: the haze over the sky matches within 1 or 2 of 255. Transparent things in front of the sky are no longer hazed, because the sky is drawn before them and the pass was drawn after them. The visible case is a thin band of distant sea just under the horizon in the dense wood, slightly bluer (up to 16 of 255, 0.12 % of the picture). Pictures are in `~/.cache/the-unmapped/out/v3d16/part3/shots/` (`pair-stop2.png` and others).
- Where the cost was, for the design: the full-view pass costs little for the pixels it shades. Most of its cost comes from the mist's march compiled into its shader, even while the march is switched off by a uniform (1.21 ms against 0.35 ms for the same pass built without it). Godot's depth copy adds 0.2 ms, which disappears only when no material reads the depth texture. A rule worth keeping: a rarely used costly branch in a full-view shader belongs in a separate shader variant, not behind a uniform. Candidate, not built: the pass without the march while no mist is near (about 0.6 to 0.85 ms where the layer has density).
- C++ only: a sky shader parameter that follows the player (the moods change as one walks) would redraw the sky's radiance each time it changes. The haze is therefore passed as a global shader parameter, so the sky material itself never changes. That the radiance then stays untouched is the intent and was not measured.

### V3D-16 part 4: the low-fog pass without the march while no mist is near (viewer engineer, 2026-12-22)

- Built and **on by default** (`--low-fog-lite on|off`, spec r10, README "part 4"), since the pictures are the same to the pixel. The pass draws a second material with no mist march wherever no mist is within the march's reach of the head. It saves about 1 ms at the dense wood (stop 2) and 0.55 to 0.85 ms at the ridge forest (stop 6) and the mountain forest (stop 8) in the transparent pass on the virtual display. It saves nothing at the fen and fairy streams (stops 3 and 5), where mist is near and the march must run. This acts on part 3's finding: a rarely used costly branch in a full-view shader belongs in a separate shader variant, not behind a uniform. It does not depend on `--sky-haze sky`, which stays Paul's choice.
- For the design: a "no visible change" switch between shader variants needs a CPU-side bound on where the costly branch can contribute. Here that bound is the march's reach (range, interval length, filter footprint) against the mist grid. The bound is held in a unit test (U498), so a change to the march's range or interval lengths that breaks it fails a test and does not show up as a pop. Both variants are drawn as no-ops during the existing warm-up frames, so the first switch builds no pipeline.
- C++ only: Godot has no way to compile a material's pipeline ahead of use except drawing it. The warm-up therefore draws the unused variant with alpha 0 for a few frames, and the pass's parameters are set on both materials every frame (about a dozen extra `set_shader_parameter` calls), so that either can be shown in the next frame.

### V3D-16 part 5: the far ground blend and the sky haze in the sky shader made the default (viewer engineer, 2026-12-22)

- Paul's decision (2026-12-22), after a headset tour with `--ground-blend-far 80 --sky-haze sky`: "generally I'd say that the changes are fine, really not much if any significant loss in visual quality". Both are now the default in every quality level and view, flat and VR: `--sky-haze sky` and `--ground-blend-far 80` with the dither pick. `--sky-haze pass` and `--ground-blend-far 0` switch back, to the pixel. Recorded in spec V3D-16 r11.
- Measured on the real display (laptop, stereo proxy): the far blend saves 0.61 / 0.57 ms at stops 7 / 8 and 0.20 ms at stop 6; the sky haze 0.28 to 0.30 ms at stops 2, 6 and 7 on top of `--low-fog-lite` (itself 0.17 to 0.57 ms). The virtual display's figures (parts 2a and 3) were two to three times larger; it gives direction only.

### V3D-16 part 6: the fairy stream's cost and the tour jump's heading (viewer engineer, 2026-12-22)

- The tour jump in VR now turns the rig so that the head faces the stop's heading whichever way the player stands in the room; before, only the rig faced it, so two headset runs looked at different things in their 30 s windows. Spec V3D-16 r12. Not tested in a headset.
- No drawing option was built. At the fairy stream's costly view no switchable candidate reached 0.3 ms on the virtual display: plants cut by distance (3.9 M fewer primitives) 0.1 ms, the white water's foam and flow under 0.1 ms of the frame, shadows of near plants 0.09 ms. The white sheet and the water tiles cost nothing there; the stream ribbons are all of the white water's share (0.9 ms of the transparent pass, 0.3 ms of the frame).
- For Paul and the lead to decide: the largest single item is the far tree cards drawn by Terrain3D's instancer, 2,219 draw calls for 0.57 M primitives (1.1 to 1.3 ms when hidden). The instancer's cell is 32 m, a constant of the vendored source. The choices are our own far-card tiles outside Terrain3D (larger MultiMeshes; a part of its own), a patch to the vendored instancer, or a shorter far range (`--far-end 2000` in place of `vr`'s 4,000: 0.2 to 0.76 ms and 1,200 to 1,700 calls on the virtual display, no visible change in the stream views, far forest lost past 2 km from a height).
- For the design: the virtual display does not reproduce the headset's cost at this stop (10.9 ms against 13 to 14.6) and cannot rank items below about 0.3 ms; its frame time holds still while millions of primitives come and go. Options for this stop have to be measured on the real display, which an agent may not open. A measuring session of a few minutes that Paul starts (`frame_cost.sh --attribute 3,4,5 --extra ...`) is the missing step.
- C++ only: nothing new. Sub-class attribution works by node name (`--attribute-names`), which depends on the names the preview gives its nodes; they are now listed in the README.

### V3D-16 part 7: a lean set for the headset, and where the plants' shadow cost is (viewer engineer, 2026-12-22)

- Built, all off by default: `--small-plant-shadows <m>`, `--vr-lean` (`--lod-scale 350 --impostor-scale 600 --small-plant-shadows 20 --shadow-distance 250`, the first shadow split kept at 20 m) and a toggle on the right controller's trigger that switches the set while running, without a rebuild. Spec V3D-16 r13. Not tested in a headset.
- The left X button asked for the toggle is taken (the time of day); the right trigger was free. Only the right grip and the right stick's click are still free; a few more headset switches and a menu is needed.
- For Paul to know before the trial: two of the three parts do almost nothing. Small plants (shrubs and stumps under 2 m) hold about a thousand of the 3.4 M triangles of the shadow pass at the fairy stream, and at `vr` they already stop casting 15 m out; grass, ferns and reeds never cast. Shadows ending at 250 m in place of 400 m take 4 draw calls, because past 20 m only the ground and rocks cast at `vr`. The plants' shadow cost measured on the real display (0.8 ms) is the trees' own LOD 0 meshes within 20 m, the silver birch above all. What the toggle shows in the headset is therefore the plants by distance: trees as cards from 90 m, full models and tree shadows to 14 m in place of 20 m.
- For Paul and the lead to decide: if tree shadows near the player are to cost less, the candidate is a cheaper caster for trees within 20 m (the LOD 1 mesh or the class card casting in place of the LOD 0 mesh). It changes the shape of the shadows at the player's feet, so it needs pictures first.
- For the design: a default option that depends on a LOD scale has two effects at `vr` that are easy to miss, since LOD 0 is also the only tree shadow caster there: `--lod-scale` moves the distance to which trees cast shadows.
- C++ only: switching quality values live needed the node ranges kept as their unscaled inputs beside each node, since Godot nodes hold only the final numbers; nothing else of note.

### V3D-16 part 8: a tree's LOD 1 stood beside its LOD 0 (viewer engineer, 2026-12-22)

- Paul in the headset: at the switch from the low to the full model a trunk "shifts 2 feet" and a dead birch's limbs change places. Measured on the prepared models (`measure_lod_shift.py`): 25 of the 36 LOLIPOP trees and dead trees derived from them had LOD 1 standing 5 cm to 1.69 m beside LOD 0 (maple large 1 1.69 m, oak big 2 1.11 m), and the derived dead trees carried limbs in LOD 1 that LOD 0 does not have. The viewer was not at fault: both LODs share one instance transform, scale and sway.
- Cause in the prep: each LOD was stood on the centre of its own lowest vertices, and each LOD of a derived dead tree was pruned by its own random draws. The fault has been in every tree picture since V3D-09; the dithered switch at 30 to 40 m hid most of it, and `--vr-lean` (14 m) showed it.
- Built: LOD 1's wood is LOD 0's wood less its thinnest twigs, the pack's lower LOD gives the leaf cards alone after being moved onto LOD 0. After: trunk offsets at most 3 mm, wood within 11 mm. Spec V3D-16 r14.
- For the lead to publish: 36 rebuilt glb files (LOD 1 only differs; LOD 0, impostors and maps unchanged) need a new version of the vegetation archive and the manifest's `tris`, `bytes` and `sha256` rows; they are in `~/.cache/the-unmapped/out/v3d16/part8/models-r3/` with `changed.tsv` and the rewritten `manifest.toml`. Until then nothing Paul sees changes. The new models need this branch's code: the LOD 1 budgets of oak, dead oak and dead birch are raised (7,200, 3,000, 2,200) because four models' main wood does not fit 6,000 or 1,500.
- For Paul to know: LOD 1 costs more triangles than before, 129,505 against 109,717 summed over the 36 models (18 %), since the main limbs kept exactly cost more than the pack's simplified ones. LOD 1 is drawn from 14 or 20 m to 150 m, so the forest views gain triangles: 4.83 M to 5.03 M primitives (4.2 %) in the fairy birch wood under `--vr-lean` on the virtual display, the shadow pass unchanged. The frame time was not measured on the real display.
- For the design: a prepared model needs a check that its LODs coincide, as it has for licences and budgets. `measure_lod_shift.py` is run by hand; a bound on it in the manifest checks (trunk offset and wood distance per asset) would have caught this in V3D-09. The bushes and lilacs were not rebuilt (`lp_lilac_3` stands 9 cm beside its LOD 0; their switch is hard at 30 m).
- C++ only: nothing new.

### V3D-16 part 9: the lower tree levels had less foliage and no shade of their own (viewer engineer, 2026-12-23)

- Paul in the headset: lower levels have less foliage, more sky shows through, woods look lighter with distance. Measured per model, alone before the sky, at its switch distances (the LOD study, 54 models): the mid model of a birch covered 17 to 39 % less of its crown than the full model and drew up to 40 % brighter; the far card covered 20 % less (median) and a dead tree's card 50 to 90 % less. The leaf maps' mipmaps were not a cause.
- Causes: the mid model's leaf cards came from the pack's own lower level, which has another crown and far fewer cards; at the `vr` level the mid model casts no shadow, so it is not shaded by itself as the full model is; the card's picture was the mean of four sides, a blurred blob.
- Built: the mid model's cards are the full model's own, fewer and larger, sized until the crown covers the same; the card shows one real side with the crown's shading; two measured values per model in the manifest (`lod1_shade`, `card_shade`). The living trees' mid model is now within 2 % (median) in cover and luminance at no cost in triangles. Spec V3D-16 r15.
- Not reached, for the lead: the dead trees' mid model (no cards to enlarge); the card's cover for models whose sides differ (22 models over 10 %); and the cards of the six pines and the dead trees are still 10 to 36 % dark because the last calibration step reset their value by a tool fault. The tool is corrected; one more measuring run (seven minutes) and `shades.py` closes that.
- For Paul to judge from the pictures: the card values were set against a lone tree. In a wood the far cards of birch and fir then read brighter than the trees before them, because trees in a wood shade each other and cards barely do. `models-r1-plain-cards` leaves the cards' brightness as it was. A second choice: `--veg-shadows on` gives the mid models their card's shadow for 6 triangles a tree, which also puts shadows on the ground under mid-distance woods; its cost needs the real display.
- For Paul to judge: pulling the switch nearer than `--vr-lean`'s 14 m saves little (1.6 to 3.1 % of primitives at the fairy stream at 10 and 7 m, 6 to 11 % in the mountain forest), and tree shadows end where the full model ends, so the shadows would come in at 7 to 10 m.
- For the lead to publish: 45 glb files and 102 impostor maps in `~/.cache/the-unmapped/out/v3d16/part9/models-r1/` with `changed.tsv` and the manifest; they need this branch's code (the two manifest keys).
- For the design: a level of detail needs a measured likeness to the level above it, not only a triangle budget. The study could become a check on prepared models (cover and luminance bounds per asset), as part 8 asked for alignment.
- C++ only: nothing new. The measuring aid is driven by environment variables like the earlier aids; a list of them in one place is overdue.


### V3D-16 part 9b: a boxed birch foot, bare trees that change shape, cards of another outline (viewer engineer, 2026-12-23)

- Paul in the headset with part 9's models: a grey box around the foot of mid-distance birches; a bare tree that is two stems far off and a wide tree near; a tall birch whose card has another outline than the tree.
- Causes: the birch pack draws the trunk's foot with the leaf material, so part 9 enlarged it with the leaf cards; a dead tree's mid model dropped its twigs to a small budget, and its card drew no twig thinner than 4 cm; a card showed the side nearest the mean cover, for one birch the narrow one.
- Built: the foot keeps its size; a dead tree made from a living one draws all of the full model's wood as its mid model; each card's opacity is set to a measured cover and a bare tree's card keeps its thin twigs; the card brightness of pines and dead trees is measured. Card cover is now 2.7 % off (median, 7.9 % before), eleven models over 10 % (23 before). Spec V3D-16 r16.
- For Paul to know: the dead trees' mid models cost more, 46,544 triangles against 24,891 summed over the 16 dead models (the living trees are unchanged). Dead trees are few, so a frame gains little (0.2 % at the place of his pictures).
- Not reached: a card is one side picture on two crossed planes, so a leaning tree still changes its outline at the card switch (90 m under `--vr-lean`). The cure is a second side picture for the second plane. For the lead: that is a change to the card layout the viewer's far tier reads and to the manifest checks, a part of its own.
- Not reached: bare trees' cards now cover 14 to 22 % too much at one of the two distances (the price of keeping twigs); one dead scan model keeps the old mid model; two pines and the dead firs still have cards 13 to 30 % dark.
- For the lead to publish: `~/.cache/the-unmapped/out/v3d16/part9b/models-r2/` replaces part 9's `models-r1` (151 changed files in `changed.tsv`); it needs this branch's code (raised budgets).
- For the design: the rule that tells a trunk part from a leaf card is a guess about one pack; a pack's material names do not say what is wood. A prepared model should be looked at per level, one picture each, before it is published.
- C++ only: nothing new.


### V3D-16 part 10: lean is the headset's default; vegetation archive v2 (viewer engineer, 2026-12-23)

- Decided by Paul (2026-12-23, after the headset runs with `--vr-lean`): the lean set is the default of the headset. Built: quality `vr` in a headset run and under the stereo proxy starts with plants by distance at 350 and 600 per mille, small plants' shadows within 20 m and shadows to 250 m; `--vr-lean off` starts with the former values; the right trigger still switches between the two. The flat screen is unchanged. Spec V3D-16 r17.
- For the design: the `vr` quality level itself still holds the former values (500, 800, 400 m), and the default is laid over it at start. If the set stays, the level's own table should take these values and the option and the toggle become a measuring aid; that changes the pictures and frame-cost stops taken at `--quality vr` on the flat screen, so it is a step of its own.
- Vegetation archive version 2: the models of parts 8 to 9b (150 changed files of 51 models) are in `unmapped-art-vegetation-v2.zip`, and the repository's manifest and the pin file describe it. Licences and sources are unchanged. For the lead to publish: the zip goes into the art folder under that name; version 1 stays there, since older commits pin it.
- For the design: an archive's `NOTICES/CREDITS.txt` is the checkout's at the time it is made, so the published terrain and rock archives carry the credits text of their day (the WOODLAND line has changed since). Rebuilding them gives other bytes; they were left as published. Whether a credits change should force new versions of every archive is a question for the lead.
- C++ only: nothing new.

### P6-09d richer holds (lead, 2026-12-24)

- Built (generator 0.60.0, schema 35 unchanged; spec `docs/specs/p6-09d-richer-holds.md` r5, as built): an underground hold stores its dwellings as quarter rooms along its galleries; halls and galleries never overlap (one that would cross another goes a level down); the largest hall is the great hall; each added quarter level has a hub hall with galleries and quarter rooms, joined hub to hub; a fallen hold shows wear. Design section 7 still describes interiors as generated at runtime; the stored room graph of P6-09 stands, and this stage only enriches the hold family.
- Decided by Paul, 2026-12-23. Q-P6-09d-1: added quarter levels hold dwellings ("no reason that going deeper should add no dwellings"); the recorded population is history's figure and the runtime decides how many homes are lived in. Q-P6-09d-2: the largest hall is the great hall. Q-P6-09d-3: three levels for now, "we'll see how it looks in flat/VR and see if we like it at that size".
- Lead rulings L-30 to L-37 (`docs/reviews/p6-09-integration-notes.md`, section "P6-09d"): no schema bump, since no table, column or code changes; `StructuresTuning{}` holds the shipped hold values (L-35).
- For the design, from the world critic: goblin warrens are 147 of 167 holds in the sample; Paul's wish for multi-level dwarven holds and a 3D map for the player (Q-P6-09-13) stands for later.
- Rounds 3 and 4 (Paul's Q-P6-09d-4, 2026-12-24: "just fix it now in this track"; spec r5, lead rulings L-38 to L-50): an added level takes its form from the hold's people (rough warrens with turning galleries and dens at least 4 m deep, hewn dwarven levels); cellar levels lie below the quarter levels; every hall or gallery moved down is joined to its level's hub, or to a part already joined, by a short right-angled passage that passes through no room; a fallen hold wears over the whole hold; holds keep items (annals at a capital, a strongroom for a prize). Every calibration target is met on 200 worlds. No follow-up stage is needed; the remaining points go to P6-10.

## P6-09d: cellars below the third level, and tenants for empty fallen holds (Paul, 2026-12-24)

Two decisions on the questions of spec `docs/specs/p6-09d-richer-holds.md` r3 section 22.

- **Q-P6-09d-5, decided: allow the cellars.** A hold whose sunk parts pile up at one spot may have a fourth or fifth level of small furnished cellars under its three levels (`hold_sink_levels` 1, as built in P6-09d). Design section 7's "three levels" for a hold reads as three levels of quarters, with cellars below where the plan needs them.
- **Q-P6-09d-6, decided: fix in P6-10, and wider than a hoard.** Paul: "Even if there is not much history there I'd imagine some creatures or bandits might come along and take over the hold. Alternately sometimes maybe undead take over. These can be mid-tier monsters/hostile mobs. Down the road we probably need to have even mid-tier with some random loot to keep it worth while exploring these. Later a quest could be written that changes that for some of these to be something aligned with whatever the quest is." So for P6-10: an empty fallen hold (no annals, books, prize or tenant from history) gets a tenant of the middle rank (creatures of the region, outlaws once P6-09c's camps exist, sometimes the undead) and a modest prize, capped per world; a schema bump if it needs new prize or tenant codes. For the design doc: such a place is a stock dungeon that a later quest line may take over and re-dress, and random loot for mid-tier places is a runtime matter to settle with the loot rules.

## P6-09a new named monsters: Paul's decisions (2026-12-24)

Paul agreed with the recommendation on each of Q-P6-09a-2 to 7 (spec `docs/specs/p6-09a-named-monsters.md` r1 section 25).

- **Kinds:** four new named monsters act in history: the hydra (great fens), the griffin (high crags), the hag (wet woods and fens) and the lake serpent (great lakes).
- **Danger:** none takes a town. The hydra can be killed only by a hero or a god's champion (a levy only maims it), so some worlds end with a hydra nobody could slay; the griffin, driven off, moves its eyrie and hoard; the hag's raids lay a wasting on a region; the serpent strikes only lakeside places.
- **Temper:** in history all four are raiders and nothing is stored about how they meet the player. For the runtime design: the hag may be bargained with at a price, the griffin left in peace or won over; the hydra and the serpent stay enemies.
- **How often:** each kind in about a third to three quarters of worlds, two to four in a history, never none (a floor gives one).
- **Serpent:** great lakes only; a sea serpent waits for shipping and sea battles.
- **Named and unnamed:** the creatures of place keep their unnamed kin, which give way in the region where a living named one of their kind lairs.
- For the design doc: section 5's monster roster gains the four kinds; section 6's note that history is reopened once at the end of P6 becomes generator 0.61.0, schema 36 (new code values, no table change).

## P6-09a new named monsters as built (lead, 2026-12-26)

Generator 0.61.0, schema 36, spec `docs/specs/p6-09a-named-monsters.md` r2 (as built), lead rulings L-A1 to L-A74.

- **Schema 36 with no table change.** The stage adds code values to stored columns (four monster kinds, event kind 149 `monster_moved`, site ending 10), so the schema version rises under hard rule 7 though no DDL changes.
- **Design section 5: thirteen kinds of named monster.** The roster gains the hydra, the griffin, the hag and the lake serpent. As built: a hag wakes only where people are in reach, and her raids lay a wasting on a region; a lake serpent raids only settlements on its own lake, within 16 cells of its shore, and a serpent on a lake with nobody near stays a legend (about two serpents in five never raid); a griffin driven off moves its eyrie and hoard, and its old lair is remembered as a former lair; a hydra maimed by a levy lives on, and only a hero or a champion slays it.
- **Never none.** A world in which none of the four woke by four fifths of its history gets one (13 of 200 worlds; always a hydra, late in history: P6-10 looks at the variety).
- **Measured on 200 default worlds:** griffin in 76.5%, hag 52%, hydra 58%, lake serpent 32%. One world (seed 129) holds three kinds of named monster, where the stage's floor is four (fifteen such worlds before the stage); P6-10 measures again after the great matter and outlaw camps.
- **Fewer holds lost to the deep** (88 to 70 over 200 worlds): accepted by Paul on 2026-12-26 (Q-P6-09a-8): nothing is changed, and P6-10 measures again.
- **Readings the lead kept** (detail in the rulings): several targets restated after measurement (a griffin move in 20 to 60% of griffin worlds; at least 40% of serpents raid; the bound on holds lost in one world reported only, seed 154 loses eleven); older test suites run their shipped-world cases on a control data root without the four kinds, while the stage's own goldens and validation cover real 0.61.0 worlds (L-A42).
- **A fault older than the stage, fixed here:** the town-plan writer could lay a lane or arc that bridged a river (about one world in a hundred failed its own report check); no world's bytes changed.
- For the design doc: section 5's roster and the four behaviours above; no change is asked of design principles.

## P6-09b the great matter: Paul's decisions (2026-12-24)

Paul's answers to Q-P6-09b-1 to 6 (spec `docs/specs/p6-09b-great-matter.md` r1 section 27).

- **Kinds:** all eleven may be a world's great matter (a horror awake, a horror sealed, a dark relic, regalia in a hoard, a scourge, a last refuge, a fallen realm, a long war, a dominion, a hidden faith, a blighted land), tuned so that none comes first in more than 3 worlds of 10.
- **A matter where the harm is done:** allowed as a world's great matter. Paul: "if written well 'lost' could be very compelling, 'lost' can maybe be even better in some cases than 'could fall'". It does not mean the player cannot complete it: the task is to undo or avenge the harm (retake the hold, restore the people, bring down whoever felled the realm). The spec's third state is renamed from "lost" so that it does not read as unwinnable (the spec writer picks the word; "fallen" is the lead's suggestion).
- **Found, not told:** nothing announces the great matter to the player; hooks and places lead to it. Only the tools (viewer, report) show it.
- **Lesser matters:** up to three are stored beside the great one, for smaller quest lines.
- **Great dungeons:** tied to the matter where they fit, the others stored as free.
- **Quiet worlds:** the fall-back ladder is accepted, with Paul's condition: "no boring worlds, we don't want the player to invest in a character for a world and then find out that there isn't much to do in that world". So a fall-back matter must meet the full richness floor (places, regions, actors, keys, events), and calibration reports the poorest world's matter by name for judgement.
- For the design doc: section 9's great matter gains the three states and the note that a matter may be one where evil has already won somewhere.

## P6-09b the great matter as built (lead, 2026-12-27)

Generator 0.62.0, schema 37, spec `docs/specs/p6-09b-great-matter.md` r3 (as built), lead rulings L-B1 to L-B26.

- **Schema 37: eight new tables** (`matter`, `matter_actor`, `matter_place`, `matter_event`, `matter_key`, `matter_dungeon`, `matter_hook`, `matter_candidate`) and a last derivation stage `matter`, which draws nothing. No history byte changes.
- **Design section 9: the great matter is stored.** Every world has one, chosen by score from what its history left, with a kind, a state (at large, contained, unredressed), a title, actors, places, events, keys, tied great dungeons and linked hooks; up to three lesser matters beside it. The player is not told; hooks and places lead to it.
- **Measured on 200 default worlds:** a scourge in 25%, a last refuge 22.5%, a fallen realm 16.5%, a dark relic 12.5%, a dominion 7.5%, a horror awake 6%, a long war 3.5%, a hidden faith 2.5%, a horror sealed 2%, regalia in a hoard 2%. A blighted land is a lesser matter only until it can carry three events (P6-09e). The ladder for quiet worlds was needed in 2 worlds, both at its second step. The poorest world is seed 160, "The Bound Crowns of Sildstordton".
- **Wording the lead ruled:** a war younger than 15 years is titled "The War for <place>", not "The Long War of ..."; a heart that is an unnamed ruin or grave prints as "the ruin of <settlement>" or "the grave of <figure>".
- **The world critic's verdict: accept with findings.** As stored, a matter says who is involved but not what each wants; scourges and horrors have one side; the choice can pass over a bigger or fresher story. Paul's decisions below send these to a follow-up stage.
- For the design doc: section 9 can describe the great matter as stored, with its eleven kinds and three states; the stage list gains P6-09e.

## The great matter: Paul's direction on quests and his decisions Q-P6-09b-7 to 11 (2026-12-26, 2026-12-27)

- **Quests from the great matter must not be shallow or conventional.** Paul: "Don't want them to be too shallow or too conventional, eg fetch quests (one or two fetch in a line is fine). For instance maybe the initial question giver needs to be convinced to tell the player about it by doing some work for them."
- **The model is Daggerfall's main quest:** "a great example of a very detailed set of quests that interact and intersect".
- **Competing choices by alignment:** "since we have different realms that are enemies that the players can align with there could be similar competing choices the play makes".
- **Q-P6-09b-7:** the critic's larger findings are built in a follow-up stage before the phase close, **P6-09e matter: sides and choice**.
- **Q-P6-09b-8:** a stance and a want are stored per actor, and the matter's possible endings with the actors that favour each.
- **Q-P6-09b-9:** scourges and horrors get a second side by rule, and the choice prefers a matter with two sides.
- **Q-P6-09b-10:** named living people become actors. Paul: "It doesn't always have to be a single actor, I can imagine if it is in the realms interest the ruler could represent that and it would unlock after service to that realm."
- **Q-P6-09b-11:** the score weighs deaths and recency, and two kinds are added: a realm besieged, an old enmity.
- **Ollie** (design 9's easter egg): Paul, 2026-12-27: "I think it's fine if the generator decides where he is." The generator chooses one standing town or city per world by a keyed draw and stores it; built in P6-10.
- For the design doc: section 9 on quests gains the three points of direction (depth, intersecting lines, choices by alignment) and the rule that a giver may speak for a realm and open up after service to it; Ollie's town is the generator's choice.

## P6-09e matter: sides and choice as built (lead, 2026-12-27)

Generator 0.63.0, schema 38, spec `docs/specs/p6-09e-matter-sides.md` r5 (as built), lead rulings L-E1 to L-E49.

- **Schema 38: matter sides and endings.** `matter_actor` gains eight columns (stance, side, want and its object, the ending favoured, the rule) and `matter_key` three (the reason a key bears on the matter); new tables `matter_side`, `matter_ending`, `matter_link`, `matter_rumour`; want and outcome code 12 `unleash`, side rule 11 (the dark party); kinds 14 `realm_besieged` and 15 `old_enmity`. Round 2 added no column or code, only new uses: an uncommitted actor with a want and an ending (an advocate), a voice who is not the lead's own ruler (a borrowed voice), a merged side whose co-leads are recomputed at load. No history byte changes.
- **Design 5 and 9: the great matter stores its sides.** One to four sides per matter, each with a lead, a want, a voice (a living ruler or master), what opens it (standing with the realm or order, with a service it would value) and a court; two to four endings with gainer, loser and favouring actors. The choice prefers a matter with two opposed sides within a margin of the leader's score, and weighs deaths and recency.
- **Design 5: no party of a matter stands on the side that works its own loss** (world critic R1, R3). A realm sacked, warred on or cast out by a side's lead is not placed with it; an ending no side leads has an advocate where history stores one.
- **Design 5 and 9: the dark side.** A matter of a dark kind may store a party that wants the thing woken or unleashed: a cult of an evil god, or a realm of an evil people with a grievance, an enmity or nearness. A realm of a good or neutral people is never the dark party. "Evil" is read from `god.camp` and `race.camp`; no realm or figure has an alignment of its own.
- **Design 5, Rumours: rumour settlements are stored** per matter and per side with what the talk points at; the runtime decides who talks. Rumours stored far from the sides (critic R7) are for P6-10.
- **Design 5: a kind for a realm divided by a disputed succession** (Q-P6-09e-9; critic R6), built in P6-10 and allowed as a world's great matter.
- **Not found stored** (spec 28, each with the reading taken): who fought a blight; a realm's wish about a monster (inferred from its wars); the settlements of a secession (only a count); what service a realm rewards (a hint from hooks and grievances); a wish to loose a horror (inferred); a co-lead's mark; a dynastic tie between realms.
- **Measured on 200 default worlds:** an old enmity 23.5%, a dominion 15%, a realm besieged 12.5%, a last refuge 12%, a scourge 10%, a long war 8.5%, seven kinds below 6% each. Every world has two sides that can be joined; both first sides voiced in 92.5%. The poorest world is seed 152, "The Blight on the Drowsing Reaches".
- **Accepted misses:** one world (seed 189) whose great matter is heard of in one settlement only, fixed in P6-10 (L-E47); keys whose only reason is nearness, 20.9% against 15% (L-E21).
- **The world critic: accept with findings, twice.** Left for P6-10: a borrowed voice that speaks against his own realm, great matters with one voiced side, uncommitted actors that want nothing. Left for quest generation: how a side's service becomes a line of quests.
- For the design doc: section 9 can describe sides, voices, openers, endings, the dark party and rumours as stored; section 5's list of kinds gains a realm besieged and an old enmity now, and a realm divided at P6-10.

## The great matter: Paul's decisions Q-P6-09e-1 to 9 (2026-12-27)

- **Q-P6-09e-1:** the choice prefers a two-sided matter within a margin, not strictly. Paul: "I agree, variety is good."
- **Q-P6-09e-2:** up to 5% of worlds may keep a one-sided great matter, each named by seed (none of 200 does).
- **Q-P6-09e-3:** the hold that sealed a horror wants its delvings reopened.
- **Q-P6-09e-4:** a realm the monster shields is stored as wanting it kept, as a temptation.
- **Q-P6-09e-5:** a god's side is led by its living cult; with no cult it cannot be joined.
- **Q-P6-09e-6:** no informant is stored. Paul: "Agreed, maybe with some rumors to be heard in an inn or pub to point the player towards the right direction."
- **Q-P6-09e-7:** peace is a stored ending.
- **Q-P6-09e-8:** dark endings are stored. Paul: "Agreed and the goal of an evil version of the great matter might be too unleash it, maybe given by a evil god cult or goblins."
- **Q-P6-09e-9:** Paul: "I do like a realm divided as a great matter". The kind is built in P6-10.

## External code review of 2027-01-01: architecture notes for the design conversation (lead, 2027-01-01)

An external review of commit 17dc1d4b (generator 0.63.0) is filed as `docs/reviews/2027-01-01-external-code-review.md`. Its six code findings (texture bounds in the 3D preview, a report or render that can overwrite its own input, predictable temporary files, a replacement fallback that can lose the old file, great-matter rings drawn on historical maps by the CLI but not the viewer, render options silently ignored in the plan, site-plan and sky modes) are fixed by stage P6-09f with amendments to P0-02, P0-04 and P6-09b. Its five architecture notes are for the design conversation; none changes the design doc today.

- **A. The cost of a derived concept is growing.** A new derived table touches the generator, schema and writer, readers, inspection indexes, reports, CLI rendering, viewer state and controls, goldens and compatibility tests. First step taken in P6-09f: a rule shared by the CLI and viewer lives once in `worldgen::inspect` (the temporal visibility of the great matter is the first). Later candidates: display eligibility of every overlay, and the render option table.
- **B. The viewer's `HistoryState` clears many caches by hand at reset.** Proposed for P6-10's list: group the per-world state into objects that are replaced wholesale at load, so a new overlay cannot leave stale state behind.
- **C. Validation at generation time and checks at load time need a boundary.** Generation keeps its full invariants; inspection keeps full validation on demand; the game's load path needs fast compatibility checks and incremental loading. Proposed: measure and state a load-time budget for a world (flat screen and VR) before gameplay code builds on the inspection indexes. For the design doc: section 7 or 10 could name the budget once Paul sets one.
- **D. Mutable game state beside generated history.** The world file is the immutable baseline; player-caused change (deaths, ownership, loot, quest outcomes, destroyed or restored structures, faction standing, the course of the great matter) is proposed to live in a separate save store with stable references to generated ids. For the design doc: section 9 (quests, consequences) and section 10 (repository and data layout) have no save-state design yet; this is a design question for Paul before the vertical slice.
- **E. Four explicit test categories.** Algorithm tests on fixtures, historical regression tests on control data roots, current-world integration tests on the shipped data, and statistical quality tests over seed populations. Proposed for P6-10: label every suite with its category in `docs/build-and-test.md`, and protect the current-world category (today `chrono_test::shipped_061()` and the 200-world sweeps).
- **Single-race worlds.** Five single-race worlds of 512 cells at seed 1 all fell back to the elder-seat great matter at floor 4. One seed proves nothing; P6-10's calibration brief gets a one-race sweep over seeds.
- **The review's closing advice,** a small playable vertical slice (one settlement, one dungeon, one quest, one persistent consequence) after P6 closes, is for Paul's P6 review.
