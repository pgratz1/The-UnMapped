# Changelog

This file holds the detail of every merged stage of The Unmapped, newest first. It is updated at every merge to `main`; the README keeps only the summary.

Entries are headed by the generator version where the stage changed the world, or by the date and stage name where it did not. The text of each entry is the stage's record from the README's former Status and Timeline sections.

## 0.54.0 (2026-12-18): P6-08 Settlement plans

- P6-08 merged on 2026-12-18 (generator 0.54.0, schema 30, world report format v13, history report format v23 unchanged; spec `docs/specs/p6-08-settlement-plans.md` r4, as built, with lead rulings L-P1 to L-P20; Paul's Q-P6-08-1 to 4). A derivation stage: it changes no history byte. Every `hash --detail` line is identical to 0.53.0 except `file`, `schema`, `table meta` and the three new tables.
- Every settlement that ever stood now has a plan in the world file. The new pipeline stage `plans` (`worldgen/src/derive/plans*.cpp`; data kind `plan_kit`, six kits in `game/data/plan_kits/`; tuning `game/data/derive/plans.toml`; streams 169 and 170) runs last and writes `plan_kit`, `site_plan` and `plan_part`: outlines in whole metres from the settlement's cell. A village is at most about 100 m across, a town about 200 m and a city about 300 m.
- One grammar, six kits. The footprint is sixteen rays that stop at open water, at a neighbour and at steep ground. On it come walls where the owner's people build them, gates where the traced roads and the harbour arrive, main streets that bend with the ground and cross rivers on bridges, a ring, grid streets or lanes by kit, the founder's old town and the quarters of the peoples who live there, and plots for the seat, temples, guild houses, order houses, library and burial ground. A dwarven hold shows only a walled gate court above ground; the rest of its claim lies below. A ruin keeps its plan with a decay class.
- A floor for the poorest world: every world has a walled plan, a placed seat, a temple or guild house plot, at least three gates in its largest plan and a ruin plan where a ruin exists. All 200 default worlds meet it.
- `worldgen-cli render --plan <settlement id>` draws a plan over the ground with the roads that reach it, each landmark in its own colour; `render --composite map --plans` outlines every footprint. `PlanIndex` (`worldgen/inspect/plan_index.hpp`) reads the tables and the reader checks recompute them. In the 2D viewer the Markers group has a `Plans` box, plans draw on the map and show in hover text (headless checks U0 to U3).
- Measured on default seeds 0 to 99 (and 100 to 199): no empty plan and no invariant failure; standing towns a median 142 (144) m across and cities 280 (280) m; a seat placed in 99.8% (99.9%) of capitals' plans; main streets that turn with the ground 56.0% (54.7%), bound 50%; plans with a ray cut by water, a neighbour or a slope 44.1% (43.9%); the three tables 90 KB median and at most 135 KB; no measurable processor time.
- Tests: golden files `p6-08-plans.txt` and `p6-08-identity.txt`, the reference `p6_08_plans_reference.py` (`check-world` 0 differences on 25 worlds); CTest entries `worldgen-tests-plans`, `-plans-unit`, `-plans-golden`, `-plans-property-a`, `-b`, `-slow-plans` and `worldgen-cli-tests-plans` (192 default entries, 49 slow). The full suites on `linux-gcc-release` and `linux-clang-asan` pass, 192 of 192, the twenty-three hash cases are identical on the five Linux presets, and the viewer checks pass. Four slow entries were repaired on the way (`-slow-plans` from 3,884 s to 106 s by a faster integer square root in the test helper; `-slow-floor`, `-slow-rock` and `worldgen-cli-tests-slow-geography` had stale expectations).
- The world critic's read (`docs/reviews/p6-08-settlement-plans-world-critic.md`): gates, bridges, quays and walls make sense with the ground, and no street crosses a landmark plot, but 44% of landmark plots touch no street, most towns have no landmark at all, and a dwarven hold is hard to read. Paul, on the first pictures: buildings must line up with the streets and important ones must stand on them. The follow-up P6-08b, richer race kits, opens with those rules (spec section 31).
- Reviews: `docs/reviews/p6-08-settlement-plans-audit.md`, `-validation.md`, `-world-critic.md`, `p6-08-impl-notes.md`, `-tests-notes.md`, `-integration-notes.md`, `-viewer-notes.md`.

## 0.53.0 (2026-12-18): P6-07a Rock character

- P6-07a merged on 2026-12-18 (generator 0.53.0, schema 29, world report format v12, history report format v23 unchanged; spec `docs/specs/p6-07a-rock-character.md` r3, as built, with lead rulings L-R1 to L-R3). A derivation stage: it changes no history byte. Every `hash --detail` line is identical to 0.52.0 except `file`, `schema`, `table meta`, `table layer`, the new `table rock_district` and the new layer `rock_district`.
- The rock of the land is now part of the world. The new pipeline stage `rock` (`worldgen/src/derive/rock.cpp`; tuning kind `derive`, id `rock`, `game/data/derive/rock.toml`; streams 166 to 168) runs last and divides the map into districts of about 640 m with warped borders. Each district has a character (bare, boulder, buttress, pavement, jointed or scree), a rock type (granite, basalt, banded or limestone), a density and a joint direction. Until now the 3D view made these up from the seed; now the generator owns them, so that town plans, ruins and caves can build in the stone of their place and the 3D world shows the same rock.
- The shares are those the 3D track tuned by eye, lightly steered by the land: steep ground leans to buttresses and scree, low ground to limestone, ore-rich ground to basalt. Neighbouring districts are drawn again once when they would match, so the rock changes as one walks.
- A floor for the poorest world: every world shows all six characters and all four rock types in its mountains. No default world of 200 needed it.
- `worldgen-cli render --composite rock` and `--composite rock_type` draw the districts; `RockIndex` (`worldgen/inspect/rock_index.hpp`) reads them, and the reader checks recompute every district from the stored tuning.
- Measured on default seeds 0 to 99 (and 100 to 199): characters 97 to 237 per mille of rock area and types 129 to 307 (bound 60 to 333); the largest character in a world at most 377 (329) per mille and the largest type 447 (406); neighbours with the same character 56 (58) per mille and the same type 131 (135); limestone 1.43 (1.14) times as common in the low third of districts as in the high third (bound 1.3 on the first sample); rock on 205 (194) per mille of land cells; single stray cells median 6, at most 12. The file is about 126 KB larger and a default world costs 0.04 s more processor time.
- Tests: golden files `p6-07a-rock.txt` and `p6-07a-identity.txt`, the reference `p6_07a_rock_reference.py` (`check-world` passes on 15 worlds); CTest entries `worldgen-tests-rock`, `-rock-unit`, `-rock-golden`, `-rock-property`, `-slow-rock` and `worldgen-cli-tests-rock` (186 default entries, 48 slow). The full suites on `linux-gcc-release` and `linux-clang-asan` pass, 186 of 186, the twenty-three hash cases are identical on the five Linux presets, and the viewer checks pass with no change to the 3D code.
- Reviews: `docs/reviews/p6-07a-rock-character-audit.md`, `-validation.md`, `p6-07a-impl-notes.md`, `-tests-notes.md`, `-integration-notes.md`. Open after it: the 3D track reads the layer in a stage of its own (spec section 19); the audit's advisories A1 and A3 to A5; the reference of P6-07b does not reproduce 35 hand-grid lines of its golden file (so at 0.52.0 too; the C++ test passes); the rest is in the closing section of the spec.

## 0.52.0 (2026-12-17): P6-07b Findable floor and hook polish

- P6-07b merged on 2026-12-17 (generator 0.52.0, schema 28 and history report format v23 unchanged, world report format v11; spec `docs/specs/p6-07b-findable-floor.md` r4, as built, with lead rulings R1 to R10 and L-K1; Paul's Q-P6-04a-7). A derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 19 is identical to 0.51.0 except `file`, `table meta`, `dungeon`, `dungeon_prize`, `quest_hook` and `quest_hook_param`.
- No world is poor in finds any more. Before, 93 of 200 default worlds held three or fewer relics and lesser items in their dungeons, and 26 held one. Now every world holds at least four (caches and books do not count), each added one in a dungeon that a quest hook points at. A world at or above four gets nothing added. What is added comes from the record: the realm that held the place, its smiths, its rulers and its fallen (item sources 16 to 20), spread over different regions and weighted away from plain arms.
- An empty dungeon that gets an item gets beasts of its region, or of a neighbouring one, as guards, not more undead.
- Better hooks: a realm no longer asks for the evil relic it cast out itself (a cult does), one fallen town no longer gives several abandoned-road hooks, one faction is named by at most three hooks, a lair that has raided comes before a quiet one, and the oldest books are sought first.
- Measured on default seeds 0 to 99 (and 100 to 199): 45 (48) worlds needed the floor and got 93 (108) items; 100% (99.1%) of their empty dungeons are guarded; arms and armour are 28.0% (32.4%) of the added items, and 65.6% (52.8%) are of quality 2 or better; wolves are 57.1% (54.7%) of the guards; undead fall from 44.2% to 37.9% of inhabited dungeons, pooled. The file size and the processor time are unchanged.
- The poorest worlds: 38 of 200 hold exactly four; the added finds of seed 25 are four plain arms; seed 25 has the fewest hooks, 10.
- Tests: golden files `p6-07b-floor.txt` and `p6-07b-identity.txt`, the reference `p6_07b_floor_reference.py` (`check-world` 0 differences on seeds 0 to 19, 25 and 100 to 119; 0 invariant failures in 200 worlds); CTest entries `worldgen-tests-floor`, `-floor-unit`, `-floor-golden`, `-floor-property`, `-slow-floor` and `worldgen-cli-tests-floor` (181 default entries, 47 slow). The full suites on `linux-gcc-release` and `linux-clang-asan` pass, 181 of 181, and so do both viewer checks.
- Reviews: `docs/reviews/p6-07b-findable-floor-audit.md`, `-validation.md`, `-world-critic.md`, `p6-07b-impl-notes.md`, `-tests-notes.md`, `-integration-notes.md`. Open after it: the guards are only wolves, bears and giant spiders, which Paul answered on 2026-12-17 with two new stages, creatures of place (P6-08a) and new named monsters (P6-09a); the rest is in the closing section of the spec.

## 0.51.0 (2026-12-17): P6-07 Quest hooks and placed chronicles

- P6-07 merged on 2026-12-17 (generator 0.51.0, schema 28, world report format v10, history report format v23 unchanged; spec `docs/specs/p6-07-quest-hooks.md` r3, as built, with lead rulings L-H1 to L-H10). A derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 19 is identical to 0.50.0 except `file`, `schema`, `table meta` and the five new tables.
- Quest hooks. The new pipeline stage `hooks` (`worldgen/src/derive/hooks.cpp`; tuning kind `derive`, id `hooks`, `game/data/derive/hooks.toml`; no stream and no draw, 165 streams) reads the world as it stands at the end of history and writes who asks, for what and where into `quest_hook` and `quest_hook_param`, from 25 compiled templates (`quest_template`, `quest_template_param`): lost and hoarded relics, sealed horrors, hidden cults and their exiles, dark deeds, orders in exile or on watch, lairs near towns, heirs in exile, claims, sought books and chronicles, the restless dead, and talk of a prize. A hook never names a dead giver or a ruined town, nothing in it is invented, and the runtime turns it into words.
- Chronicles (Paul's request of 2026-12-15). Every realm of at least 100 years leaves its annals, kept in its capital or lying in its ruins, and an order that fought leaves a roll of its battles, which the sackers of its seat may carry off. Table `chronicle`.
- A floor for the poorest world: at least ten hooks of at least four templates. No default world needed it: the poorest of 200 has 10 hooks (seed 25) and the fewest templates are 5.
- In the viewer: the Hooks tab (key H) with links to givers, targets and places, a realm's annals and an order's roll in their entries, hooks and chronicles in hovers at the end of history, and the headless checks Q0 to Q4 (`--expect-hook`).
- Measured on default seeds 0 to 99 (and 100 to 199): hooks median 25 (23), at most 53; templates in a world median 10 (9); a fallback giver for 3.2% (3.4%) of hooks; dungeons with a prize that a hook points at 63.6% (65.9%); a world whose annals lie in a ruin 37% (41%), a roll of battles 92% (90%), a chronicle inside a dungeon 25% (30%). The file is 28 KB larger (bound restated from 16 to 32 KB: five new tables), and a default world costs the same processor time as at 0.50.0, 27.9 s on the validation machine.
- Tests: golden files `p6-07-hooks.txt` and `p6-07-identity.txt`, the reference `p6_07_hooks_reference.py` (`check-world` 0 differences on seeds 100 to 119, `claims` 0 mismatches on seeds 0 to 19, 0 invariant failures in 200 worlds); CTest entries `worldgen-tests-hooks`, `-hooks-unit`, `-hooks-golden`, `-hooks-property-a` to `-c`, `-slow-hooks` and `worldgen-cli-tests-hooks` (176 default entries, 46 slow); the `world-hashes.sh` case `p6-hooks-1024` (seed 85; twenty-three cases). The full suites on `linux-gcc-release` and `linux-clang-asan` pass, 176 of 176.
- Reviews: `docs/reviews/p6-07-quest-hooks-audit.md`, `-validation.md`, `-world-critic.md`, `p6-07-impl-notes.md`, `-tests-notes.md`, `-viewer-notes.md`. Open after it: the critic's main finding, too few relics worth finding in the poorest worlds, which Paul decided on 2026-12-16 (Q-P6-04a-7) and the next stage P6-07b builds; the rest is in the closing section of the spec.

## 0.50.0 (2026-12-16): P6-06a Ferries and mark sizes

- P6-06a merged on 2026-12-16 (generator 0.50.0, schema 27 with no DDL change, world report format v9, history report format v23 unchanged; spec `docs/specs/p6-06a-ferries-and-mark-sizes.md` r3, as built, with lead rulings L-F1 and L-F2). A derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 99 is identical to 0.49.0 except `file`, `table meta` and `table land_mark`.
- Ferries. A recorded road to a town on an island that no bridge can reach is now traced to a landing, over the water by a ferry, and on from the far landing (`road.trace` 4; tuning field `ferry_permille`). Before, such a road was left untraced. None of 200 default worlds has one: it is a rule for the rare world, checked on a data root of its own and on seed 57 with it.
- Mark sizes. The mark a monster's raid leaves is sized by its dead, and the wild woods of a hidden refuge by how long it stood. The most common raid size fell from 47.8% to 28.0% of a world's raids at most (29.3% on seeds 100 to 199), and the most common refuge size from 84% to 27.7% (28.6%).
- Marks and ferries that can be seen: where marks lie on one another the youngest is shown, marks have a stronger tint and an edge ring that stands out from the ground, and a ferry is drawn as dashes with the road's dark edge. Paul approved the look on 2026-12-16.
- In the viewer: books left in a ruin show in its hover, the left pane scrolls so that the window fits a 1280 by 720 screen, and the headless checks R6, C4, L4 and W0 to W2.
- Measured on default seeds 0 to 99 (and 100 to 199): covered land median 77.0 (75.5) per mille, 35 (35) worlds without a refuge mark, a default world 25.6 s of processor time, as at 0.49.0.
- Tests: golden files `p6-06a-ferries.txt` and `p6-06a-identity.txt`, the reference `p6_06a_ferries_reference.py` (`check-world` 0 differences on seeds 0 to 19, and on seeds 57, 251 and 321 with ferries); CTest entries `worldgen-tests-ferries`, `-ferries-unit`, `-ferries-golden`, `-ferries-property`, `-slow-ferries` and `worldgen-cli-tests-ferries` (169 default entries, 45 slow). The full suites on `linux-gcc-release` and `linux-clang-asan` pass, 169 of 169. No hash case holds a ferry.
- Reviews: `docs/reviews/p6-06a-ferries-and-mark-sizes-audit.md`, `-validation.md`, `-world-critic.md`, `p6-06a-viewer-notes.md`. Open after it: the closing section of the spec.

## 0.49.0 (2026-12-16): P6-06 Spellbooks

- P6-06 merged on 2026-12-16 (generator 0.49.0, schema 26, world report format v8, history report format v23 unchanged; spec `docs/specs/p6-06-spellbooks.md` r2, as built, with lead rulings L-B1 to L-B7; Paul's Q-P6-06-1 to 4, all as recommended). A derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 19 is identical to 0.48.0 except `file`, `schema`, `table meta` and the new `table spellbook`.
- Every book that history's casters wrote now lies somewhere in the world. The new pipeline stage `spellbooks` (`worldgen/src/derive/spellbooks.cpp`, reader checks SP0 to SP8 in `spellbook_checks.cpp`; tuning kind `derive`, id `spellbooks`, `game/data/derive/spellbooks.toml`; no stream and no draw, 165 streams) runs after `marks` and writes one row per copy into table `spellbook (id, book, place, state, site, settlement, from_site, event)`. `SpellbookIndex` (`worldgen/inspect/spellbook_index.hpp`) reads it; the world report gains `[spellbooks]`.
- The rules. A copy lies in the tower or library where the book was written; a caster's last book also lies in the caster's tomb, where it is the tomb's prize; further copies lie at the house of a college or coven the author founded or that had a chapter in the library's town, at the temple of a lore following, and at the hidden sanctums of the following the realm held. When a library's town was sacked, the sackers carried its books to their capital if it still stands; otherwise those copies are lost. No book is lost entirely: the last copy survives in the ruins of the tower where it was written.
- In the viewer: books in the hover of towers, libraries, guild houses, temples, sanctums and tombs; plundered books in a capital's hover; each caster's books with their copies and cell links in the browser; the headless checks C0 to C3 (`--expect-plundered`). The check worlds are seeds 90, 272, 161 and 39 at 512 (39 replaces 3: a blight, a sanctum copy and plundered books).
- Measured on default seeds 0 to 99 (and 100 to 199): a world with a book 99% (99%); no book without a copy; copies per book median 2 (2), at most 7 (5); copies in two or more kinds of place in 99% (100%) of worlds with a book; a book in a dungeon 99% (100%); a book still kept in its place 94.9% (96.0%); a guild copy 77.8% (73.7%); a lore temple copy 42.4% (40.4%); plundered books 8.1% (9.1%); a sanctum copy 7.1% (11.1%); at most 12 copies at one site. The file is one page (4 KB) larger and the stage costs about 0.1 s of processor time at 1024 or less (not measured at 2048).
- The poorest worlds: seeds 56 and 124 have no book because history wrote none (Paul's Q-P6-06-3), and seed 27 has one book in one copy.
- Tests: golden files `p6-06-spellbooks.txt` and `p6-06-identity.txt`, the reference `p6_06_spellbooks_reference.py` (`check-world` 0 differences on 32 worlds); CTest entries `worldgen-tests-spellbooks`, `-spellbooks-unit`, `-spellbooks-golden`, `-spellbooks-property-a`, `-b`, `-slow-spellbooks` and `worldgen-cli-tests-spellbooks` (164 default entries, 44 slow). No hash case was added: 13 of the 22 hold books. The full suites on `linux-gcc-release` and `linux-clang-asan` pass, 164 of 164.
- Reviews: `docs/reviews/p6-06-spellbooks-audit.md`, `-validation.md`, `p6-06-integration-notes.md`, `p6-06-viewer-notes.md`. The world critic reads the stage together with P6-07. Open after it: no world of 200 has a book whose last copy lies in a ruined tower by that rule, or a copy lost because the sackers' capital fell, so fixtures alone cover both; books left in a ruin show only in the browser (the next stage adds them to the ruin's hover); audit A5 (the shared lookup header needs three preconditions before P6-07 uses it).

## 0.48.0 (2026-12-15): P6-04a Dungeon prizes

- P6-04a merged on 2026-12-15 (generator 0.48.0, schema 25, world report format v7, history report format v23 unchanged; spec `docs/specs/p6-04a-dungeon-prizes.md` r2, as built, with lead rulings L-P1 to L-P11). A derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 9 is identical to 0.47.0 except `file`, `schema`, `table meta`, `dungeon`, the new `table dungeon_prize`, and the den rows added to `derived_site`, `site_layout` and `event_site`.
- Dungeons now hold prizes (Paul's Q-P6-04-8: an artifact prize in 28% of worlds was too low, and books should not be the only prize). The work is part of the `sites` stage (`worldgen/src/derive/sites_prizes.cpp`; tuning kind `derive`, id `prizes`, `game/data/derive/prizes.toml`; stream 165 `derive.sites.prize`, 165 streams) and writes table `dungeon_prize (id, site, kind, subkind, ref, quality, worth, civ, figure, source_event)`: artifacts, monster hoards, lesser magic items (a stored record of class, quality 1 to 3, whose it was and the event it comes from; names and powers come at runtime) and caches of coin, plate, jewels, ore and grave goods. 36 `prizes.*` meta keys record the tuning; the reader recomputes every row.
- A lost or cast-out relic draws a monster. A living monster whose lair lies in the relic's region or a neighbouring one, within 192 cells (about 3 km), carries it off to its hoard (`event_site.link` 4; Paul, 2026-12-15); otherwise a den stands where the relic lies (site kind 16, glyph 33), held by the restless dead if the relic is evil, else by the region's dangerous beasts, else by creatures of a monster kind that has laired there. A relic still enshrined in a fallen temple makes that temple a dungeon.
- Lesser prizes come from sixteen sources tied to history (a fallen fortress's spoils and regalia, a lair's leavings, a mine's ore and smithwork, a sanctum's offerings, grave goods, an order's arms, the arms of a fallen fortress's defenders). None lies in a place a living realm still holds (Paul's Q-P6-04a-3).
- No boring worlds (Paul, 2026-12-15): a world with no artifact prize and no lesser item gets one item without a draw, at the best-placed source that laid none, or else the arms of the fallen at its greatest fallen fortress (`floor_item`, meta `prizes.floor_applied`; rulings L-P10 and L-P10a). The principle is recorded in `proposals.md` for every later stage.
- In the viewer: the Markers group's `Dens` box, den and dungeon hover text with tenants, items, caches and ` (carried off)`, browser lines, the headless checks S7 to S9 and M29. Also smooth zoom (Paul's request): rivers and every line widen gently with zoom, borders, coasts and realm fills are smooth curves, land-mark tints are stronger with soft edges, the zoom limit is 512 (one cell fills more than half the window), checks Z4 to Z8; `--raster-lines` restores the per-cell drawing. New library file `worldgen/inspect/map_lines.hpp`.
- Measured on default seeds 0 to 99 (and 100 to 199): a dungeon with an artifact prize in 71% (66%) of worlds; dungeons with content median 62% (61%) against 30% at 0.46.0; no world whose every prize is a book; a lesser item in 98% (96%) of worlds and a cache in all; caches 54.0% (53.2%) of goals and 77.2% (74.4%) of lesser prizes, against ceilings the lead restated to 55% and 80% so that mines keep their ore; coin 49.6% (49.7%) of caches against 50%; a dungeon of three or more levels in 99% (99%); a carried relic in 29 (17) worlds; dens in 39 (43) worlds; the floor applied in 5 (9) worlds, always its second step; no world without an artifact prize or a lesser item. The file is 4 KB larger and a default world costs +0.04 s of processor time. The reference `p6_04a_prizes_reference.py check-world --tuning shipped --cli` gave 0 differences on 48 worlds.
- Tests: golden files `p6-04a-prizes.txt` and `p6-04a-identity.txt`; CTest entries `worldgen-tests-prizes`, `-prizes-unit`, `-prizes-golden`, `-prizes-property-a`, `-b`, `-slow-prizes` and `worldgen-cli-tests-prizes` (158 default entries, 43 slow). No hash case was added: the twenty-two hold dens, carried relics and floor items, though no single case holds all three.
- Reviews: `docs/reviews/p6-04a-dungeon-prizes-audit.md` (both rounds), `-validation.md`, `-world-critic.md`, `p6-04a-calibration.md`, `p6-04a-integration-notes.md`, `p6-04a-impl-notes.md`, `p6-04a-tests-notes.md`, `p6-04a-viewer-notes.md`, `p6-05b-smooth-zoom-viewer-notes.md`. Open after it (spec section 29): the world critic's notes (93 of 200 worlds hold three or fewer items and artifacts; 61% of mines and 54% of lairs still empty; coin and plate dominate and ore has three values; the undead hold 74 of 109 dens and 36 of 60 carried relics; a ruin's cache records no realm; den tenants are unnamed); the floor's first step never fired in 240 worlds; a wild lair has no glyph; no check world has a den held by beasts; the audit's advisories; in the viewer the youngest of stacked raids is still not the one shown and marker glyphs change size in steps.

## 0.47.0 (2026-12-14): P6-05 Land marks

- P6-05 merged on 2026-12-14 (generator 0.47.0, schema 24, world report format v6, history report format v23 unchanged; spec `docs/specs/p6-05-land-marks.md` r2, as built, with lead rulings L-K1 to L-K7). The third derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 9 (and of seeds 0 to 2 at 2048) is identical to 0.46.0 except `file`, `schema`, `table meta` and the new `table land_mark`.
- History now marks the land. The new pipeline stage `marks` (`worldgen/src/derive/marks.cpp`, reader checks L0 to L5 in `mark_checks.cpp`; tuning kind `derive`, id `marks`, `game/data/derive/marks.toml`; no stream and no draw) runs after `sites` and writes table `land_mark (id, kind, region, x, y, radius, year, event, strength)` with kinds 1 battlefield, 2 plague, 3 famine, 4 sacked, 5 ruin, 6 ravaged, 7 refuge and 8 corrupted; a radius of 0 marks a whole region. `LandMarkIndex` (`worldgen/inspect/land_mark_index.hpp`) reads it; 32 `marks.*` meta keys record the tuning; the world report gains `[land_marks]`.
- The rules (Paul's Q-P6-05-1 to 4, all as recommended). Marks come from battles, plagues and famines that killed, sacks, every ruin, monster raids that killed, overruns, hidden refuges and sanctums; corrupted woods from blights, regions named for a horror, dark sanctums, holds lost to a horror and evil relics lost in the wild. Captures and sieges leave none. A mark's radius grows with its dead between a base and a cap per kind (a battlefield 1 to 12 cells, a blight 30, 50 or 80 by strength). Every raid leaves its own mark. A mark is never removed; the game softens it with age.
- Markers. Seven or more battlefields, barrows and graves within 6 cells are drawn as one group glyph with a count (glyph 32); the viewer shows them singly from zoom 6 (Paul: "allow zooming in to show more detail"), the CLI always grouped. A burial ground's headstone is moved clear of its capital's glyph.
- In the viewer: the Markers group's `Land marks` box (tints, and hatching for region marks), key rows, mark text in a cell's hover and in the event detail; the headless checks L0 to L3, S5, S6 and M28; a fourth check world (seed 3 at 512, a blight). Also lines by zoom (P6-05a, Paul's request): from zoom 2 roads, trails, sea routes and old roads are drawn as smooth lines of constant on-screen width (checks Z0 to Z3, option `--raster-lines` for the old drawing); rivers and borders are still drawn by cell.
- Measured on default seeds 0 to 99 (and 100 to 199): every battle, plague village, blight and refuge marked; a sacked mark in 99% (100%) of worlds, a refuge in 65% (65%), a corrupted mark in 73% (66%); marks cover a median 76.5 (75) per mille of the land against a bound of 150; marks per world median 388.5 on seeds 0 to 19; the file 16 KB larger; a default world +0.13 s of processor time. The reference `p6_05_land_marks_reference.py check-world` gave 0 differences on 200 worlds at 1024 and 20 at 2048. A new hash case `p6-marks-1024` (seed 68; twenty-two cases).
- Tests: golden files `p6-05-marks.txt` and `p6-05-identity.txt` (recorded from 0.46.0); CTest entries `worldgen-tests-marks`, `-marks-unit`, `-marks-golden`, `-marks-property-a`, `-b`, `-slow-marks` and `worldgen-cli-tests-marks` (152 default entries, 42 slow).
- Also measured, for Paul's question whether 2048 becomes the default size (20 seeds): most counts scale with area, but artifacts and orders sit at their caps (40 and 12), figures pass the 1024 bound of 320 in 13 of 20 worlds, and dungeons with content fall to 22%; a 2048 world costs 114 s of processor time, 558 MB and a 25 MB file.
- Reviews: `docs/reviews/p6-05-land-marks-audit.md`, `-validation.md`, `-world-critic.md`, `p6-05-integration-notes.md`, `p6-05-impl-notes.md`, `p6-05-tests-notes.md`, `p6-05-viewer-notes.md`. Open after it (spec section 31): the critic's notes (tints too faint; the corrupted wood a hard-edged disc; a raid's size follows the monster's might, not its dead; the hover shows the oldest of stacked raids, not the youngest; busy clusters of single glyphs beside a group); rivers and borders as lines need a library function; the audit's advisories A1 to A4; `LandMarkIndex::load` time not measured.

## 0.46.0 (2026-12-14): P6-04 Sites and dungeon records

- P6-04 merged on 2026-12-14 (generator 0.46.0, schema 23, world report format v5, history report format v23 unchanged; spec `docs/specs/p6-04-sites-dungeon-records.md` r4, as built, with lead rulings L-S1 to L-S13). The second derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 9 is identical to 0.45.0 except `file`, `schema`, `table meta` and the four new tables. The first stage merged under the two-level gate of 2026-12-13.
- History's battles, deaths and ruins now leave places on the map. The new pipeline stage `sites` (`worldgen/src/derive/sites*.cpp`; tuning kind `derive`, id `sites`, `game/data/derive/sites.toml`; streams 163 and 164) runs after `routes` and writes four tables: `derived_site` (kinds 11 battlefield, 12 barrow, 13 tomb, 14 grave, 15 ruin), `site_layout` (a layout seed for every site, for P6-09's plans), `dungeon` (origin, inhabitant, goal, levels) and `event_site` (which event happened at which site). History's own `site` table is untouched (L-S1); `SiteIndex` (`worldgen/inspect/site_index.hpp`) reads both as one list. Reader checks S1 to S8, D1 to D4, D1a, D1b and E1; the report's `[derived_sites]` block.
- The rules. Every battle leaves a battlefield, and barrows when at least 400 died or a named figure fell. Rulers and casters get tombs; the tombs of one settlement share one burial ground (one cell, one marker). A figure buried with an artifact gets a resting place even without a burial event. A dungeon is a fallen fortress or town, a monster's lair, a deep mine, a cult sanctum, or a tomb or barrow with something inside: an empty tomb is a place on the map, not a dungeon (L-S7). Inhabitants come from history: a living monster, a horror awake or sealed, a hidden cult, or the restless dead (L-S8: a corrupted figure who never cast the relic out, someone buried with an evil relic, the fallen of a Butcher's battle). Goals come from history: an artifact, a hoard (only at its monster's last lair, L-S10), a book or a seal. Nothing is invented to fill a dungeon.
- In the viewer: the Markers group's `Battlefields` and `Tombs and graves` boxes; derived markers drawn with a dark outline and no white plate; a burial ground's hover text with its settlement, tomb count and notable tombs; dungeon lines with origin, inhabitant, goal and levels; the headless checks S0 to S4 and M27 on the check worlds seed 90, 272 and 161 at 512.
- Measured on default seeds 0 to 99 and 100 to 199 at 1024: dungeons median 30 and 29 per world (at most 82); dungeons with an inhabitant or a goal 30.2% and 30.3% (median); tomb dungeons 15% of a world's dungeons; restless dead in 48% and 49% of worlds; a living-monster dungeon in 99% and 95%; barrows at 58.5% of battles; burial grounds median 13 per world, the largest holding up to 34 tombs; a tomb beside a road in 73% and 70% of worlds; the four tables about 32 KB, the file 16 KB larger; a default world 26.80 s of processor time against 26.79 s at 0.45.0.
- Targets restated by the lead: content (SD11) 25% from 40% (an empty ruined town or abandoned lair is a fair dungeon); relaxed placements (SD2) at most 5% from 3% (4.3% and 4.4%); a cult-sanctum dungeon in 30% of worlds pooled (28% and 38%); an artifact goal in 25% of worlds pooled from 50% (31% and 25%; Paul's open question Q-P6-04-8), with any goal in at least 95%.
- Checks run under the stage gate: the twenty-one hash cases identical on the five Linux presets (no new case: the existing ones hold a battlefield, a barrow, a burial ground, a restless-dead dungeon, a hoard goal and a grave); the full default suite on `linux-gcc-release` and `linux-clang-asan` (146 entries each; 41 slow entries exist, of which the two that P6-04 touches were run); the stage's and the golden entries on the other three Linux presets; the independent reference (`p6_04_sites_reference.py`) reproduces every row on 30 worlds; both determinism audits pass; `ctest -R gdext` 5 of 5 on `linux-gcc-release`. Not run, by the gate: the full debug suites and the slow suites, which wait for the end of P6. Reviews: `docs/reviews/p6-04-sites-dungeon-records-audit.md`, `-validation.md`, `-world-critic.md`, `p6-04-integration-notes.md`, `p6-04-impl-notes.md`, `p6-04-tests-notes.md`, `p6-04-viewer-notes.md`.
- Open after it (spec section 32): 12 to 19 battlefields and barrows crowding one ruin merge into a dark mass (the critic suggests one marker with a count), and the burial-ground marker is half hidden under its capital's marker; both go to P6-05, which changes the markers. 70% of all dungeons (fortresses, lairs and mines) are empty; three-level dungeons are 6 of 1,243; 78 of 100 worlds have no battlefield at a pass; no sampled world shows the restless dead by an evil relic; the audit's advisories A1 to A6; the reference check ran on seeds 0 to 19 only; Paul's questions Q-P6-04-1 to 8 are open and built as recommended.

## 2026-12-13: Stage gate and faster debug presets (build; no world change)

- Paul's decision of 2026-12-13, from P6-04 on: a stage is merged on directed tests and a reduced CI run, and the full suite on every preset with the full CI run moves to the end of each phase. The rules are in `CLAUDE.md`, "Merge gate".
- `linux-gcc-debug` and `linux-clang-debug` build at `-O1 -g` with assertions on (hidden preset `debug-o1` in `CMakePresets.json`), like the sanitizer preset. No world byte moves: the hash cases match between `linux-gcc-release` and the `-O1` debug build and the golden files. `linux-gcc-debug` ran its suite in 2,169 s against 7,731 s at `-O0`.
- `.github/workflows/ci.yml` has two scopes. `stage` (pushes, pull requests and the default by hand): lint, `linux-gcc-release`, `linux-clang-release` and `windows-msvc-release` without slow suites, their hash comparison, `gdext-linux`. `full` (by hand, `-f scope=full`): the whole former workflow. The sanitizer preset is left out of `stage` because its job took 151 minutes; it runs locally at every stage.
- Why: across about 40 merged stages the debug presets found one generator defect (FA-04's `by_charge` index), the sanitizer none, and Windows debug one compile failure (`/bigobj`, P6-02) and several timeouts, at six and a half hours of local tests and three to four of CI per stage.
- Not verified at this entry: the `full` scope on the new workflow (one run is started on `main` with this merge), and `linux-clang-debug`'s full suite at `-O1`.

## 0.45.0 (2026-12-13): P6-03 Road network

- P6-03 merged on 2026-12-13 (generator 0.45.0, schema 22, world report format v4, history report format v23 unchanged; spec `docs/specs/p6-03-road-network.md` r2, as built, with lead rulings L-N1 to L-N9 and R-1; Paul's Q-P6-03-1 to 6 and his later answers of 2026-12-12 and 2026-12-13). The first derivation stage: it changes no history byte. Every `hash --detail` line of seeds 0 to 9 is identical to 0.44.0 except `file`, `schema`, `table meta` and the new `table road`.
- Every road, trail and sea route that history recorded now has a route on the map. The new pipeline stage `routes` (`worldgen/src/derive/routes.cpp`, `routes_smooth.cpp`; tuning kind `derive`, id `routes`, `game/data/derive/routes.toml`; stream 162) traces each road cell by cell over the ground by cost: it bends round hills and lakes, climbs within a grade limit, fords or bridges rivers, keeps off beaches, and wanders gently on flat ground. Trails join each settlement to its neighbours. Table `road` holds the cells; `RoadIndex` (`worldgen/inspect/route_index.hpp`) reads them, with the reader checks W1 to W8.
- Paul's rules. A road stays in the regions history recorded for it, plus any region held in its building year by its builder or an ally of the builder (vassal bonds do not count). A road may leave that ground only on the cells of an earlier road, so roads that would run side by side join into one (L-N9, accepted by Paul). A bridge may cross up to 2.5 km of lake or sea (`bridge_cells` 156), lands on a different body of land than it leaves, and is used only where the two towns have no land route; a trail never uses one. An island further out than that keeps its road untraced and counted; none occurs in 205 worlds. Abandoned roads stay on the map as old roads.
- In the viewer: roads as a light tan core in a dark brown case, trails as dotted lines (shown by default, with their own box), sea routes dashed to their harbours, old roads as grey dashes with an `Old roads` box, bridges with a dark case over water, hover text for each, and the headless checks for routes on the check worlds seed 90, 272 and 161 at 512.
- Measured on default seeds 0 to 99 and 100 to 199 at 1024 (and seeds 0 to 4 at 2048): no road or sea route untraced; 89.7% and 91.3% (93.1%) of roads traced at the first tier and at most 1.4% at the third; a typical road 1.27 and 1.31 (1.20) times the straight line, pooled 90th percentile 2.34 and 2.36 (2.22); road cells on shared ground median 406 and 427 (449) per mille; beach cells median 1 per mille; trails per settlement median 3, settlements unjoined 2.1% and 2.4%; a bridge in every world; the `road` table is 2 per mille of the file, which grows by 16 KB; a default world takes 26.9 s of processor time against 26.4 s at 0.44.0. Side-by-side runs of 40 cells or more: 0 and 2 per 100 worlds.
- Target restated by the lead: shared ground (RN5) is 50 to 500 per mille, from 50 to 400. Joining side-by-side roads, which Paul asked for, raised it from 327 to 406 to 449.
- All five Linux presets pass (138 default entries, 40 slow), the twenty-one hash cases compare equal (new: `p6-bridge-1024`, seed 57, a world with lake bridges), the independent reference reproduces every road cell on 14 worlds, and both determinism audits pass. Reviews: `docs/reviews/p6-03-road-network-audit.md`, `-validation.md`, `-world-critic.md`, `p6-03-impl-notes.md`, `p6-03-tests-notes.md`.
- Open after it (spec section 32): straight legs along some coasts; old roads braided near junctions and doubled in places; roads that hug a region border; roads faint on warm realm colours; one road tight beside a river; shorter side-by-side runs (about 25 of 20 cells or more per 100 worlds); seed 7's typical road at 1.45 times the straight line; a later road cannot walk an earlier bridge as ordinary steps; the audit's advisories D2 and D3; `worldgen-tests-routes-property-a` is the longest routes entry (718 s on `linux-clang-debug`). Jogs and switchbacks in rough and mountain ground are wanted (Paul: roads "would jog around and try to find the path of least resistance", most of all on the way up to dwarven holds). For the 3D track: old roads shown broken down, with their bridges in ruins (Paul).

## 2026-12-12: V3D-13 Mountains (3D terrain track)

- V3D-13 merged on 2026-12-12 (branch `v3d/13-mountains`, head b78e975e; viewer only, no world change: nothing under `worldgen/`, no schema or golden change; spec `docs/specs/v3d-13-mountains.md` r21, sections 18 to 20.4 as built). Paul flew the build in the headset at 2048 and 1024 on 2026-12-12 and approved it ("good to go, no changes needed").
- Mountains in the 3D viewer: rock relief on the ground, placed rock with districts and forms (meshes generated in code, four CC0 Poly Haven rock materials in `game/assets/rock/`), joints and fissures drawn only at a distance, snow, crest lighting, mountain trees with a tree line, and litter textures. The viewer reads heights through `height_mm` and the default `--relief` is back to 1 (spec P1-07 section 14).
- Water r19 to r21 (`docs/specs/v3d-12-water.md`): pools lie on the drawn ground, streams follow the valley's low line, fast streams 2 m or wider get a carved bed (Paul, 2026-12-12), and the water model loads in 2.7 s on a 2048 map (8.1 s before).
- `gdext/src/terrain/terrain_data.hpp`: `relief_mm` takes its factor from `height_mm(1)` and `height_mm(-1)`, since the height helpers refuse 64-bit arguments since P6-01; the value is the same for every input. Check T143's pinned field hashes are re-recorded at 0.44.0 (the new history moves settlement pads; with markers off the ground is identical to 0.42.0).
- Terrain checks T173 to T178 and unit tests up to U304. CI run 49000420038 on b78e975e is green on every job; `ctest -R gdext` passes 5 of 5 on `linux-gcc-release` and `linux-gcc-debug` (the 3D track's report).
- Open after it: frame time at 2048 is near the budget (median 6.4 ms, p99 11.1 ms of 11.1), the first item of V3D-14; T178's bound of 100 per mille does not by itself separate water r21 from r20 (the wide-bed count does); the T70 cover-hash difference on seed 42 is still untraced; Paul's question whether 2048 becomes the default world size.

## 0.44.0 (2026-12-11): P6-02 Roads, passes and the sea

- P6-02 merged on 2026-12-11 (generator 0.44.0, schema 21 with no DDL change, history report format v23; spec `docs/specs/p6-02-roads-passes-sea.md` r3, as built, with lead rulings L-R1 to L-R16; Paul's Q-P6-00-1 to 6 and Q-P6-02-1 to 6). The last stage that changes history bytes.
- Peoples now build during history. A realm builds a road between two of its towns or to a trading partner's town, along a land path of regions; a road may improve a pass or cut a way through closed ground, and such a crossing stays open after the road is abandoned (Paul). Dwarves build roads for their trade with friendly or neutral neighbours. A coastal town that has stood 100 years may open a harbour; ships make voyages, a voyage may end in a landfall on another landmass, and two harbours that trade open a sea route, which runs both ways. Only trade over a built route enriches: each end town gains 15% more room per working route, at most 30%, and its growth cites the route.
- Roads carry armies as they carry trade. A dwarven hold attacked along a built way defends at its gate (race field `gate_defense_permille`, dwarves 350; the attacker's chance is never below `gate_floor_permille` 200): "tough but not impossible" (Paul). A force that lands from the sea fights against `landing_defense`. There are no sea battles.
- New: the subsystem `worldgen/history/roads.hpp` (`src/history/roads.cpp`, `roads_sea.cpp`, reader checks in `road_checks.cpp`; tuning id `history.roads`, `game/data/history/roads.toml`), which runs after peoples and before conflict; site kind 10 `harbour` and two relation kinds (the schema change); event kinds 142 to 148 (148 kinds); three streams (161); the battle values `landing` and `gate`, written only where they apply; the value `opener` on road buildings, so road sentences differ by motive and a dwarven road reads as dwarven work; report v23 with the roads block, the stat `roads_by_race` and summary pins for landfalls, sea routes, improved passes, cuts and each realm's first road; the timeline's road reads; the browser's thirteenth kind group `roads`; the harbour glyph, drawn below its quay cell.
- In the viewer: the Markers group's `Harbours` and `Roads` boxes, roads as solid links between towns and sea routes as dashed links, hover text for a harbour, a road and a sea route, the headless checks R0 to R2, M25 and B22, and the check worlds seed 90, 272 and 55 at 512. A road is drawn as a straight link between its towns, so a link can cross water; P6-03 derives the real route (Paul, 2026-12-11: no road over water, roads bend around hills and lakes).
- Tuning moved with it: `history.conflict.border_friction` 520 to 440, which keeps wars in their band.
- Measured on default seeds 0 to 99 and 100 to 199 at 1024, pooled: a road in every world, road events median 27 and at most 81; a dwarven road to another race in 95% of worlds, and the dwarves' share of trades opened 28.5% against 21.5% at 0.42.0; a harbour and a voyage in every one of the 56 worlds with a second real landmass (33.5% of all worlds) and a landfall in 53 of them; an improved pass in 58.2% of the worlds that have a pass with no walkable crossing, a cut in 66.5% of all worlds; 55.1% of trades run over a built route; attackers win 272 per mille of battles at a dwarven gate against 322 on other built ways; dwarven realms ended by conquest 31, as at 0.42.0; wars median 26, standing settlements 85.5, betrayals 16.1%, largest bloc at most 660, a living monster at the end in 194 worlds, evil gods active in 82.5%, summary median 726.5 lines; a default world takes 26.35 s of processor time against 26.12 s. In the world critic's sixteen worlds 165 of 226 roads are cited by a later event and 134 are abandoned, median about 400 years after building.
- Targets restated by the lead and confirmed by Paul (2026-12-10): harbours and voyages are counted over worlds with a second real landmass, improved passes over worlds with a pass that has no walkable crossing, and the gap between gate and open battles is 50 per mille (measured 50).
- All five Linux presets pass (132 default entries, 39 slow), the twenty hash cases compare equal (new: `p6-sea-1024`, seed 63), `check-world --replay` gives 0 differences on 50 worlds, and both determinism audits pass. Reviews: `docs/reviews/p6-02-roads-passes-sea-audit.md`, `-validation.md`, `-world-critic.md`, `p6-02-calibration.md`, `p6-02-integration-notes.md`, `p6-02-impl-notes.md`, `p6-02-tests-notes.md`, `p6-02-viewer-notes.md`.
- Open after it (spec section 27): the sea is thin (2 sea routes in the critic's sixteen worlds); 28 of 60 trade closings "lost with the roads" cite no ending, since reach was lost another way; the largest bloc reaches 726 in one 512 world (soft bound 700, hard 800 holds); the audit's advisories A4 and A6 (cost only); the viewer's check R1 needs a harbour still open at the landfall; on the debug presets under load the longest entries take up to 1,156 s (`-guilds-fa03a-property-a`).

## 0.43.0 (2026-12-10): P6-01 Carried follow-ups

- P6-01 merged on 2026-12-10 (generator 0.43.0, schema 20 and history report format v22 unchanged; spec `docs/specs/p6-01-carried-followups.md` r2, as built, with lead rulings L-1 to L-4). The first stage of P6: the small items carried from the factions stage that change no rule of history.
- The only change a reader of a world sees is one sentence. An allied battle that names a knightly order no longer doubles "with": the templates of event kinds 71 and 85 now read ", and <order> fought on the winning side". Every history table of a 0.43.0 world is identical to 0.42.0 except `meta` and those two templates (checked on 25 worlds against a 0.42.0 build).
- `history.orders.world_orders_max` is limited to 12, the most orders a battle can name. `HistoryView::load` now runs the digest reader's checks first and returns its first error, so both readers refuse the same files. The catalogue-version gate of reader check V14 is a named helper. The report builds its order-master index once and reads the relation table once. The height helpers take 32-bit arguments (the 64-bit overloads are deleted) and `format_layer_value("water_depth", v)` without a cell gives both the lake and the sea depth.
- libstdc++ assertions (`-D_GLIBCXX_ASSERTIONS`) are on in the Linux debug and sanitizer presets (FA-04's audit item D-A1). All tests pass with them and no assertion fired.
- Measured on default seeds 0 to 99 at 1024: the rebellion note "came to nothing" appears in 1 world, from an abandoned search (a truce never gives it); an evil god acts in 83 worlds; a world file is about 6.76 MB (median 6,756,352 bytes on seeds 0 to 9), the base for P6's size budget; a default world takes 25.7 s of processor time. All five Linux presets pass, the nineteen hash cases compare equal, and the determinism audit passes.
- Open after it: the audit's advisories A1 (the report's `BlockBuilder` can be copied while holding a pointer to its own index) and A2 (the history tables are read up to three times on the report path); `fa_04_orders_reference.py` still bounds `world_orders_max` at 64; on the debug presets `-orders-fa04a-property-a` and `-close-property-a` take 617 to 716 s.

## 0.42.0 (2026-12-09): FA-05 Stage close

- FA-05 merged on 2026-12-09 (generator 0.42.0, schema 20 unchanged, history report format v22; spec `docs/specs/fa-05-stage-close.md` r2, as built). The last sub-stage of the factions stage: it triages the 84 items carried from P5 and FA-01 to FA-04a (34 fixed, 33 accepted or restated, 14 deferred, 3 questions to Paul) and measures the stage's exit checks. The stage now goes to Paul for review.
- History changes in two places. An order's `order_fought` line is written in the year of its battle (it was dated a year later), and betrayals of allies are rarer (`history.conflict.allied_strain_permille` 160): 19.3% of ended alliances against 22.7%, under the bound of 20%.
- Humans and orcs found knightly orders: a realm that awakens after the world's founding window has closed gets a window of its own (`late_window` in `game/data/history/orders.toml`; Paul's Q-FA-04a-5). Humans found an order in 76 of 200 default worlds and orcs in 62, against none before.
- A hunt order helps in a battle only at its own seat (`hunt_seat_only`; Paul's Q-FA-04a-6): 4.8% of the battles that name an order.
- A battle names the orders that helped win it: the role `order` and the value `ordered` on battle kinds 22, 23, 71 and 85, and a clause in the sentence. Kind 132 gains `opener` and kind 137 `clause`, so foundings and order battles read differently from one another. Every founding and about half of the lost seats reach the summaries, a master is named on the realm's `orders:` line, and plural order names take plural verbs.
- Reader checks O15 new, O8, V14 and G10 amended (O14 runs before O15 and O13); a template choice may hold 17 words; lint rule `history-local-chance`; the rarity census `tools/census/rarity_census.py`. No new table, kind or stream.
- Restated bounds (lead, `proposals.md`): largest bloc soft 700 per mille (hard 800); holds lost to the deep in one world at most 8; hero or champion founders of orders at least 18%; evil gods active in at least 80% of default worlds (Paul's Q-FA-05-1).
- Measured on 200 default worlds: betrayals 19.3% of ended alliances; wars median 26; T16 1.39 per thousand; standing settlements 86; a living monster at the end in 192 worlds; largest bloc 605 per mille and never above 800; orders median 4, at most 12; battles that name an order 21.7%; `order_fought` median 5; six guilds in every world; every present race in a guild chapter or an order in every world; summary median 704 lines; a default world 26.4 s of processor time. 478 worlds over fifteen settings generated with no abort, and `check-world --replay` gives 0 differences on 20 worlds.
- Misses, reported and not tuned: evil gods act in 80.0% of default worlds (at the new floor, 89% at 0.33.0); goblins are 8.9% of the deep's wakings against 10 to 30%; a depth-3 mine in 33 worlds of seeds 0 to 99 against 40 to 90; the largest bloc reached 726 per mille in one 512 world (soft 700); the rarity census's poorest world shows 4 rare items against 5.
- The cross-compiler case `fa-orders-exile-1024` is now seed 138 (six orders, one human order in exile and a goblin one keeping watch at the end, an orc order, two decisive battles, 39 battles naming an order); nineteen cases.
- Viewer: the new headless checks O6 (`--expect-battle-order`: a battle names its order, with a link to it) and M24 (`--expect-ended-tower`); the check worlds are seed 81 (main), 20 (depths and vassal) and 282 (pantheon) at 512.
- Tests: CTest entries `worldgen-tests-close`, `-close-property-a`, `-close-property-b` and `-slow-close` (123 default entries, 36 slow); golden `worldgen/tests/golden/fa-05-close.txt`, fixture H31.
- Open after it, for the follow-ups after Paul's review: allied battle sentences with a doubled "with" (28 lines in 16 worlds); the "came to nothing" rebellion note, seen in none of 16 worlds; the audit's advisories A1 to A5; the misses above.
- Reviews: `docs/reviews/fa-05-stage-close-audit.md` (pass), `-validation.md` (pass), `-world-critic.md`, `fa-05-calibration.md`, `fa-05-integration-notes.md`, `fa-05-impl-notes.md`, `fa-05-tests-notes.md`.

## 0.41.0 (2026-12-09): FA-04a Orders in battle

- FA-04a merged on 2026-12-09 (generator 0.41.0, schema 20 unchanged, history report format v21; spec `docs/specs/fa-04a-orders-in-battle.md` r2, as built). The follow-up to knightly orders that Paul asked for on 2026-12-07: orders "should give some benefit in battles".
- An order that serves one of the two warring realms, is near its own seat and holds it adds a term to its realm's chance of winning a battle there, by the same multiplier as a general's skill. Only who wins changes: the dead, the spoils and every other rule are as before. At even odds an order's side wins about 56% of the time (Paul accepted "about 55%", Q-FA-04a-1); the shipped values are `battle_permille` 108, `seat_battle_permille` 95, `master_battle_permille` 67 and `side_battle_max` 270 in `game/data/history/orders.toml`.
- The winning side's orders are causes of the battle. The chronicle line `order_fought` is written only when the order turned the day or fought at its own seat, at most one per battle side and one per order and war (Q-FA-04a-2): 4 lines in a median world, against about 17 order events before.
- Not in this stage (Paul's Q-FA-04a-3 and 4): an order does not defend its seat town in a siege, and an ally's orders stay home.
- From the world critic's notes on FA-04: three openers for a border founding in place of one sentence, every founding pinned to the summary, the ruined seat named, a new seat raised away from the war front, an order's fate with its reason, emblems used once per world, and masteries that read differently.
- A pantheon ordering defect older than FA-04 is fixed (lead ruling L-O10): a cult is no longer suppressed in the step in which its realm's ending closes it, and the exemption in the P5-08 checks is removed.
- New: values on kinds 136, 137, 138 and 140, the role `former` on kind 140, reader checks O7 to O9 and O14 (O11 amended), report v21 (`; fought n[, decisive d]` on order lines, twelve summary pins, four stats), the API `OrderTerm`, `OrderBattleView`, `OrderPart`, `ConflictSubsystem::set_orders` and `OrdersSubsystem::battle_terms`. No new table, kind or stream.
- Measured on 200 default worlds (seeds 0 to 99 and 100 to 199): battles that cite an order 22.0% (reported; the spec expected 2 to 15% and the lead accepted the built figure); sides with an order's term won 57.9% on 20 worlds; a decisive order in 31% of worlds; order events median 11, at most 53; wars median 25; T16 1.52 per thousand; standing settlements 84; a living monster at the end in 197 worlds; summary median 702.5 lines; a default world 26.3 s of processor time. `check-world --replay` gives 0 differences on 20 worlds.
- The cross-compiler case `fa-orders-exile-1024` is now seed 255 (an order in exile, one keeping watch and one disbanded at the end, three decisive battles, 86 battles citing an order); the list stays at nineteen cases.
- Viewer: the new headless check O5 (`--expect-order-battle`) follows a battle to the order among its causes; the check worlds are seed 81 (main and library), 85 (depths and vassal) and 282 (pantheon) at 512, three history worlds. The terrain check's peace cell now requires its whole square to be free of corruption (T91: 0.1% of 4,976 trees).
- Open after it, for FA-05 or the next change to orders: no human or orc realm founds or serves an order in 200 worlds, since both peoples awaken after the founding window closes (Q-FA-04a-5); hunt orders are 30% of the orders cited in wars between realms (Q-FA-04a-6); betrayals 22.7% of ended alliances against 20% and the largest bloc 656 per mille against the soft 620; the audit's advisories A1 to A4; the world critic's notes (a battle's sentence never names the order that helped win it; 102 of 106 `order_fought` lines end "beneath the walls of its seat"; masters and lost seats missing from summaries; "Wardens of the Last Stand was disbanded"; a hero founding a guild and an order in one year).
- Reviews: `docs/reviews/fa-04a-orders-in-battle-audit.md` (pass), `-validation.md` (pass), `-world-critic.md`, `fa-04a-calibration.md`, `fa-04a-integration-notes.md`, `fa-04a-impl-notes.md`, `fa-04a-tests-notes.md`.

## 0.40.0 (2026-12-08): P1-07 Mountain height

- P1-07 merged on 2026-12-08 (generator 0.40.0, schema 20 with no DDL change, world report format v3, history report format v20 unchanged; spec `docs/specs/p1-07-mountain-height.md` r2, as built). Paul's decision of 2026-12-07 after headset sessions: mountains are 40% of their former height.
- Done by a change of unit, not of stored values: one stored height unit above sea level is 4 cm (it was 1 dm); below sea level it stays 1 dm, so the sea floor and the shore are unchanged. Every layer, every table and the whole history are byte-identical to 0.39.0; only `meta` (the two versions) and the texts that print a height differ.
- In true metres: peaks on a 1024 map reach about 570 to 1,030 m (at most 1,200 m), alpine ground starts near 400 m, the pass cut cap is 200 m, and temperature falls 16.25 °C per kilometre of height.
- The stored `walk_area` keeps its cells (Paul's Q-P1-07-2): the runtime decides what the character can walk from the true slope.
- New API: `HEIGHT_LAND_MM`, `HEIGHT_SEA_MM`, `height_mm` and `water_depth_mm` (`worldgen/stages/elevation.hpp`); `height_text` and a `format_layer_value` that knows water (`worldgen/inspect/layer_catalogue.hpp`). A reader of the `elevation` layer must convert through `height_mm`.
- World report v3: the `[geography]` heights are true metres (`elevation_m`, `land_above_m` at 20, 200, 400, 600 and 800 m, `max_step_m`, `step_p999_m`, `pass_col_m`), `slope_over` is labelled with the true angles 15.6 and 21.8, and `slope_p50_above_200m` replaces `slope_p50_above_500m`.
- Viewer: elevation hover text, the legend and the water depth text read in true metres; every headless check green.
- Measured against 0.39.0 on seeds 0 to 99 at 1024 and the nineteen cross-compiler cases: every layer and table hash but `meta`, both history reports but the version line, and the territory images are identical; the highest point is exactly 0.4 times the old one in every world (566 to 1,034 m); a default world costs the same processor time (26.3 s against 26.0 s).
- Goldens: the world hashes are re-recorded (the file hash carries the versions); golden files that hold a version line or a whole-report hash were re-recorded from their Python references with only the version constants changed, and no other golden line moved (lead ruling L-M1). A new identity golden (`p1-07-identity.txt`, recorded from 0.39.0) holds the layer and table hashes that must never move with this stage.
- Open after it (audit advisories): the overflow guard of `true_tan4`, no range check in `height_mm`, and the viewer's raw `water_depth` text. For the 3D track: read heights through `height_mm` and set `--relief` back to 1 (spec section 14).
- Reviews: `docs/reviews/p1-07-mountain-height-audit.md` (pass), `-validation.md` (pass), `p1-07-integration-notes.md`, `p1-07-tests-notes.md`.

## 0.39.0 (2026-12-07): FA-04 Knightly orders

- FA-04 merged on 2026-12-07 (generator 0.39.0, schema 19 with no DDL change, history report format v20; spec `docs/specs/fa-04-knightly-orders.md` r3, as built). The fourth sub-stage of the factions stage.
- A realm founds a knightly order on an occasion in its history, and the occasion decides the order's charge and oath: a border order after a great war, a pass order after a battle won at a pass (a fortress in the wilds), a holy order sworn to a god, an order that guards a sealed horror, an order that keeps a relic, and a hunt order founded by the hero or champion who slew a monster. Each people names its own form (knights, wardens, an oath-guard, a chieftain's sworn band, thorn-wardens).
- Every order has a recorded founder: the ruler (recorded by the deed), the realm's hero or a god's champion. Later a hero or champion may take up the mastery.
- An order holds a seat on the map, fights beside its realm near its seat (a record; no battle turns on it yet), and a holy order opens chapters in other realms of its god's faith. When its seat is taken it raises a new one or loses it; when its realm falls it follows a host into exile, keeps watch alone over what it guards, or is disbanded.
- Every world has at least one order: a world that founds none by the close of the founding window (20% to 80% of history) gets one from its largest realm (5% of worlds).
- New: `faction` kind 3, site kind 9 `order seat`, relation kinds `sworn` and `serves`, event kinds 136 to 141 (`order_founded`, `order_fought`, `order_seat_lost`, `order_bereft`, `order_master`, `order_chapter`; 141 kinds), six streams (158), tuning id `history.orders`, the report's `[orders]` block and realm `orders:` lines.
- Paul's answers of 2026-12-07 (Q-FA-04-1 to 8): the rules stand as built, and orders "should give some benefit in battles", which the follow-up stage FA-04a adds with its own recalibration.
- Measured on 200 default worlds (seeds 0 to 99 and 100 to 199): orders median 3 (at most 11); border orders in 81% of worlds, hunt 52.5%, holy 35%, relic 28%, pass 9%, horror 6%; founders: rulers 76.1%, heroes and champions 23.9% (target restated from 25% to 20%); a hero or champion as master of 75.5% of orders; at the end 606 orders serve their realm, 28 are in exile, 13 keep watch and 31 are disbanded; order events median 18 (at most 138).
- Guards: wars median 24, repeated battles 1.82 per thousand, standing settlements 84, a living monster at the end in 98 and 98 worlds, summary median 708 lines, a default world 26 s of processor time (unchanged).
- Viewer: order seats as markers (glyph 26, box `Order seats`), hover text with the order, its year and its fate, towns list their orders, the Factions tab gains an `Orders` section, headless checks O0 to O4, M23 and B21. Check worlds re-picked (seeds 270, 368, 282 and 402 at 512). Merged with the 3D track's V3D-11 to V3D-12 with every viewer check green.
- The cross-compiler case `fa-orders-exile-1024` (seed 60; nineteen cases) holds foundings by a ruler and a hero, four charges, lost and rebuilt seats, masters, chapters and an order keeping watch. It holds no order in exile at the end, so its name overstates it.
- A defect found on the way: the statistics indexed a six-entry array with the hunt charge 6 (out of bounds, seen only as an abort in debug builds); fixed, no world byte changed. The audit advises `-D_GLIBCXX_ASSERTIONS` on the debug and sanitizer presets so that such an index fails in tests.
- Missed and carried to FA-05: betrayals 23.7% of ended alliances (bound 20%; 20.9% with orders off, so shifted draws rather than a rule), largest bloc 623 per mille on seeds 0 to 99 (soft bound 620; the hard bound 800 holds). Turbulent worlds reach 175 order events.
- Open after it, for FA-04a (world critic): 33 of 63 foundings use the same border sentence and every mastery the same one; the summary shows 36 of 63 foundings and no masters; `order_fought` is a dull stream (271 lines in 16 worlds); fates are rare and give no reason; dwarves found one order in 16 worlds; two worlds repeat an order's name. Also a pantheon ordering defect that orders exposed (a temple suppressed in the step its realm ends; lead ruling L-O10 exempts it in one check until FA-04a fixes it).
- Reviews: `docs/reviews/fa-04-knightly-orders-audit.md` (pass, with a delta audit of the hunt charge), `-validation.md` (pass with misses reported), `-world-critic.md` (nothing blocking), `fa-04-calibration.md`, `fa-04-integration-notes.md`.

## 2026-12-07: 3D terrain track V3D-11, V3D-11a and V3D-12 (no world change)

- Merged from the 3D track's branches `v3d/12-water` (547d0fe3), `v3d/11-terrain` (b7e517aa) and `v3d/11a-prop-room` (fb318b99), named by Paul; CI runs 47897055520 and 47897062087 green on the branch heads. Nothing under `worldgen/`, `tools/`, `game/data/`, `extern/` or `.github/` changed.
- V3D-11 the VR viewer (spec `docs/specs/v3d-11-vr-viewer.md`): the world at human scale on a headset through Godot's built-in OpenXR, walking and flying, snap turn, started by `gdext/tools/vr_view.sh` (which passes `--relief 0.4` unless told otherwise); CTest entry `gdext-vr-script-check` (Linux, Terrain3D on).
- V3D-11a the prop room (spec `docs/specs/v3d-11a-prop-room.md`): a room to hold and judge props in the headset, loaded at run time from a folder; CTest entry `gdext-prop-room-check`.
- V3D-12 water (spec `docs/specs/v3d-12-water.md` r8, as built): see-through water with depth colour, streams as ribbons at their true width that start as 0.4 m trickles, rapids, foam and stones, peat-brown water in marsh and fen, sea waves with the prevailing wind.
- `gdext-terrain-check` keeps its 900 s timeout. No CI job builds the viewer in a debug build, which is how a debug-only abort went unseen on the track.

## 0.38.0 (2026-12-07): FA-03a guild follow-ups

- FA-03a merged on 2026-12-07 (generator 0.38.0, schema 18 unchanged, history report format v19). It closes the world critic's notes on FA-03 and takes Paul's answers of 2026-12-06 (Q-FA-03-8, Q-FA-03a-2).
- Heroes found guilds: the company of arms and the war band are founded by a general or by a hero who has slain a monster (Paul: "to better connect them into the story of the world"). On 200 default worlds a general founds 55.0% of them, a hero 15.8% and a new founder of record 29.2%; a hero founds a guild in 58 worlds.
- A founding by a founder of record cites an occasion where one lies within 200 years (a war, a plague, a dark reign and others) and opens with it. 52.3% of all foundings cite an occasion.
- Each guild's founding year is drawn inside its window instead of falling on the window's closing year, so foundings no longer bunch near four years.
- A driving-out names the towns whose chapters closed (kind 134 gains the role `settlement`), and a guild may return to the realm once the bar of 300 years has run out (a `chapter_opened` with `how` 5). Of the drivings-out whose bar ended at least a century before the present, 82.8% saw a return.
- The driving-out chance is now per million (`drive_ppm`), which switches the motive of a just ruler back on at a low rate. A moved mother house avoids a town that holds another guild's house. Guild names always carry their emblem.
- The rule that every standing capital holds its side's guilds stays for the thieves and assassins too (Paul: a capital is big enough that knowing the guild is there does not find it).
- No new table, event kind or schema change; two new streams (152). The report's summary pins every founding, and end-of-age chapters are grouped by guild and year. The cross-compiler case `fa-guilds-renegade-1024` is now seed 12, a world with a driving-out and its return.
- Guards on 200 default worlds: six guilds in every world, guild events median 96 (at most 186), wars median 25, repeated battles 1.69 per thousand, standing settlements 85, summary median 699 lines, generation time unchanged.
- Viewer: no viewer code changed. New headless check K3 follows a driving-out to its towns and to the guild's return. The check worlds were re-picked (seeds 119, 90 and 59; three history worlds instead of four).
- Missed and carried to FA-05: betrayals at 20.9% of ended alliances (bound 20%); a largest bloc of 640 per mille (soft bound 620; the hard bound 800 holds). The target for foundings by a founder of record that cite an occasion is restated from 70% to 50% (55.9% measured), on the world critic's advice that a wider window would make the openings more alike.
- Open after it (world critic): half the cited foundings open with the same plague clause; every founder of record's death cites the founding, most exactly 25 years later; returns come 304 to 321 years after the driving-out and cite nothing else.
- Reviews: `docs/reviews/fa-03a-guild-followups-audit.md` (pass, five advisories), `-validation.md` (pass), `-world-critic.md` (accept with notes), `fa-03a-calibration.md`.

## 0.37.0 (2026-12-06): FA-03 the six guilds

- FA-03 merged on 2026-12-06 (generator 0.37.0, schema 18, history report format v18). It is the third sub-stage of the factions stage, with the rules Paul decided on 2026-12-04 (Q-FA-03-1 to 7).
- Every world now founds six guilds in its history: a company of arms and a college of mages (good and neutral peoples), a war band and a dark college (evil peoples), and a thieves' guild and an assassins' guild (both sides, hidden). Each is founded by a figure already in the chronicle where one fits (a general, a tower's caster, an exile, a forsworn hero, a Butcher) and otherwise by a new founder of record. Names come from emblem lists per culture ("The White Hart Company", "The House of the Black Lily").
- A guild has a mother house (a site on the map) and opens chapters: in its own realm, along trade, alliance and vassal links, by word, and at a court's capital. Every standing capital holds the guilds of its side at the end of history.
- A realm may, rarely, drive a guild out (`guild_driven_out`); the guild is barred from it for 300 years, which P6's quest hooks can use. A guild that loses its mother house moves it (`guild_house_moved`). Guilds never end and change no other rule of history.
- Founding windows are those Paul accepted: each opens at 20% of history and closes at 65% to 80%, so guilds are old institutions by the present and none is founded after about year 4825 of 6000.
- Schema 18 adds the table `guild_kind`, the column `faction.subkind`, site kind 8 (guild house), figure role 9 (founder) and the relation kind `chapter`. Event kinds 132 to 135, eight new streams (150). The report gains the `[guilds]` block and `guilds:` lines per realm. The cross-compiler check gains an eighteenth case, `fa-guilds-renegade-1024` (seed 6).
- Tests: the guild reference replays a whole world with guilds on (0 differences on 60 worlds), so every older test and golden runs on worlds with guilds, as Paul decided on 2026-12-05.
- On 200 default worlds: six guilds in every world; a general founds 68% of the martial guilds and a caster 55% of the colleges; 41% of guilds have a founder of record; chapters median 78 and 75.5; guild events median 97 and 95.5 (at most 214); a driving-out in 29% and 35% of worlds; a house move in 65% and 68%. Wars (median 25 and 27), standing settlements and generation time are unchanged; repeated battles are down to 0.82 per thousand.
- Viewer: a Factions tab listing each guild with its founder, house and chapters; guild houses as markers with their own box and hover text; a settlement's hover text names its guilds; headless checks K0 to K2, M22 and B20. The check worlds were re-picked (seeds 93, 61, 90 and 54), and the terrain check uses seed 43.
- Missed and carried to FA-05: betrayals at 22.1% of ended alliances (bound 20%); a largest bloc of 700 per mille in one world of 200 (soft bound 620; the hard bound 800 holds).
- Open for a follow-up stage FA-03a: foundings by a founder of record read bare and bunch near four years; a driving-out names no town; whether heroes should found the martial guilds again (Q-FA-03-8).
- Reviews: `docs/reviews/fa-03-guilds-audit.md` (pass, four advisories), `-validation.md` (pass on both passes), `-world-critic.md` (acceptable to merge, with notes), `fa-03-calibration.md` (with the recalibration inside Paul's windows).

## 0.36.0 (2026-12-04): FA-02 faiths

- FA-02 merged on 2026-12-04 (generator 0.36.0, schema 17, history report format v17). It is the second sub-stage of the factions stage, with the rules Paul decided on 2026-12-03 (Q-FA-02-1 to 4).
- Words: a realm's open faith is its religion, a following without a realm is a cult, and one that worships in secret is a hidden cult. The report block `[cults]` is now `[faiths]`.
- Faith travels further: followings spread more readily and along vassal bonds, and a vassal may take up its overlord's faith.
- A realm may change its religion (event `faith_changed`): after long years under one god whose regard has soured, it may forsake that god for another following already present in it. The forsaken god remembers.
- A suppressed cult may go into hiding in up to two towns (`cult_hidden`). Centuries later a hostile ruler may uncover it (`cult_uncovered`): the faithful flee to the cult's sanctum, found a refuge in the wilds, or scatter, and the god's regard for the realm falls. A hidden cult that is never found lasts to the present, where P6's quest hooks can use it.
- A faith change can be the occasion for an evil relic, and a ruler can be corrupted through a faith.
- Schema 17 adds only the relation kind `hidden_in`. Event kinds 129 to 131, three new streams (142). The cross-compiler check gains a seventeenth case, `fa-faith-corruption-1024` (seed 105).
- On 200 default worlds: a faith change in 19% and 22% of worlds, a cult gone into hiding in 38% and 54%, a hidden cult at the end in 31% and 48%, an uncovering in 14% and 24%; worlds with a cult suppression are back at 56% and 68% (34% and 46% at 0.33.0). Wars (median 25 and 25.5), standing settlements and generation time are unchanged.
- Viewer: the Gods tab lists religions, cults, hidden cults and ended followings with links to their realms, towns and refuges; a settlement's hover text names a hidden cult at any year; sanctums and refuges say what they are; headless checks G0 to G2.
- Missed and carried to FA-05: betrayals at 20.5% of ended alliances (bound 20%); a vassal taking its overlord's faith happens in 42.5% of worlds, above the census band of 2% to 30%, and Paul dropped it from the rarity census as natural background (Q-FA-02-5, 2026-12-04); evil gods act in 83.5% of worlds against 90% (already so at 0.35.0).
- Reviews: `docs/reviews/fa-02-faiths-audit.md` (pass, three advisories), `-validation.md` (pass), `-world-critic.md` (pass with notes: a faith change states no reason, suppressions and hidings all fall after year 4000, uncoverings are rare and always found a refuge, faith changes and uncoverings are missing from the summary).

## 0.35.0 (2026-12-03): FA-01a vassalage follow-ups

- FA-01a merged on 2026-12-03 (generator 0.35.0, schema 16 unchanged, history report format v16). It fixes the two faults the world critic found in vassalage, which Paul chose to fix before faiths (Q-FA-01-10), with the cheap wording notes.
- A vassal no longer rebels as "abandoned in its hour of need" after its overlord defended it. The grievance lasts only while the skipped war is open or for 100 years after, any later defence clears it, and a vassal does not rebel while its overlord is fighting for it. A note names the war that was skipped.
- Vassal stories reach the summary: up to six vassal events are always shown, from the most eventful bonds, a shown rebellion comes with the ending of its war, and vassal events count as milestones of their realms.
- A release needs a reason and says it (reward for recent service, or the overlord's own wars). "Old hatred" needs a recorded turn to hatred. A threat submission names the claim behind it, a crushed rebellion is marked, and the `vassals:` line gives names. New motives: "still bitter at its submission" for a refusal early in a bond, "long defiant" for a rebellion after repeated refusals. Tribute is due every 100 years at twice the rate, so half the lines.
- No new table, event kind or random stream. On 200 default worlds: none of the three faults (a false "abandoned", a bond missing from the summary, a release without a reason) in any world; a bond at the end in 53% and 54% of worlds, a rebellion in 40% and 37%; wars median 25.5 and 26; summary median 681.5 and 691 lines. Missed and accepted: the largest bloc reaches 640 per mille in one sample (soft bound 620, hard bound 800 holds).
- Reviews: `docs/reviews/fa-01a-vassalage-followups-audit.md` (pass, two advisories), `-validation.md` (pass), `-world-critic.md` (merge with follow-ups, listed for FA-05).

## 2026-12-02: asset generation test

- The asset generation test of the 3D track is merged (branch `assets/01-generation-test`; no world change, no code under `worldgen/`, `gdext/` or `game/`). Scripts are in `tools/asset-test/`, the report is `docs/reviews/asset-generation-test.md`. No generated asset is committed.
- 30 props were generated on Paul's laptop (FLUX.2 klein, then TRELLIS.2, then a scripted Blender clean-up), about five machine minutes per usable prop. Paul judged all 30 in the headset: 25 usable (83%); rejected were the broom, hand cart, bed, anvil and bellows. The session's own rule from still images gave 18 of 30 and was too strict.
- The CC0 MedievalKit is raw material, not a finished kit (Paul: "a bit plain but fine as a starter ... as is it is too basic").
- Licences, decided by Paul on 2026-12-02: nvdiffrast may stay in the export path while the project is non-commercial (a commercial release would need the props re-exported with another baker); the DINOv3 License and the ungated `timm` copy of its weights are accepted.

## 0.34.0 (2026-12-02): FA-01 vassalage

- FA-01 merged on 2026-12-02 (generator 0.34.0, schema 16, history report format v15). It is the first sub-stage of the factions stage, with the rules Paul decided on 2026-12-01.
- A realm that loses a war may submit to the winner instead of paying the ordinary cost, and a weak realm may submit to a stronger neighbour under threat (about a fifth of submissions). A vassal keeps its land, pays tribute in people, is called to its overlord's wars (it answers about half the calls), and is defended by its overlord. One level only: a vassal has one overlord and no vassals of its own.
- A bond ends by rebellion (won, or ended by a truce, which frees the vassal), by the overlord's fall, weakness or release, or rarely by absorption. A vassal that defies two calls gives up a town; an overlord away at war raises the chance of rebellion for a century and a half. Event kinds 121 to 128, table rows of relation kind `vassal`, seven new streams (139), tuning in `game/data/history/vassalage.toml`.
- On 200 default worlds: a submission in 70% and 68% of worlds, a bond standing at the end in 52%, a rebellion in 40% and 39%, ended bonds lasting a median of 645 and 877 years. Worlds in which settlements are ceded rose from 2 to 14 per 100, as Paul asked. Wars (median 25 and 24.5), standing settlements and world generation time are unchanged; no bloc ever holds more than 800 per mille of the land.
- Also recorded for P6's land marks: the renaming rule as a value on `region_renamed` and a strength of 1 to 3 on `blight`.
- Report v15: the `[vassalage]` block, the realm lines `overlord:` and `vassals:`, new stats. Viewer: the border between a vassal and its overlord is drawn dim instead of black, the hover text names the overlord, a legend row, and the headless check V0 on a sixth check world (seed 53 at 512).
- Open: a vassal freed by its overlord's fall is very rare (2 worlds in 200); the world critic's notes (a rebellion "abandoned in its hour of need" in the year its overlord defended it; submissions, rebellions and releases missing from the summary of the busiest worlds; releases and threat submissions that name no reason; long runs of tribute lines); the 24 unit cases of the rule conditions were retired for want of test seams and replaced by the audit's reading and a replay of 110 worlds against the reference.

## 2026-11-30: 3D terrain track, V3D-10 performance for VR

- V3D-10 merged on 2026-11-30 (no world change). It measures the 3D preview and cuts its load until a headset frame rate is met.
- A bench (`--perf`) flies five fixed camera paths and prints frame times; a stereo proxy (`--stereo-proxy`) draws two eye views at the Quest 3's panel size without a headset; two quality levels, `flat` (the picture of V3D-09) and `vr` (shorter shadows, nearer ground cover, tree cards from about 50 m).
- On Paul's laptop the `vr` level meets every target at 90 Hz on the 1024 and 2048 maps.
- Open: one hang of the `flat` level at headset resolution on the 2048 map, likely in the NVIDIA driver, cause not found (the bench now has a watchdog); the look of `vr` waits for the headset in V3D-11.

## 0.33.0 (2026-11-30): P5-11b the dark deed

- P5-11b merged on 2026-11-30 (generator 0.33.0, schema 15 unchanged, history report format v14). It answers Paul's decision of 2026-11-29 that a corrupted ruler must always commit an act a reader can follow.
- Every ruler corrupted by an evil artifact, kept or through a faith, now commits one dark deed: a war on a claimed neighbour, a claim on a neighbour's land, the betrayal of an ally, the expulsion of a people, the suppression of a cult, the exile of a general or hero, or tyranny (words only, when nothing else is possible or by draw). The deed's event cites the corruption.
- 71.5% of corruptions are now cited by a later event (16% before); 87.7% of deeds are something other than tyranny. Claims are the most common deed (60 of 200 worlds), wars and exiles the rarest (9 and 5).
- The chance that a later ruler sees through an artifact and casts it out rises with each ruler it has already corrupted, so a relic's line of victims tends to end. A Butcher's battle sentence takes its clause from the battle's cause, and a figure who cast out one relic keeps that epithet.
- Viewer: check B19 follows a ruler's corruption to its deed in the browser.
- Open: worlds with a cult suppression are 34 and 46 per 100 against 61 and 60 two stages ago, not caused by the deeds and not yet traced; deed events are missing from the summary report (world critic).

## 0.32.0 (2026-11-30): P5-11a artifact follow-ups

- P5-11a merged on 2026-11-30 (generator 0.32.0, schema 15 unchanged, history report format v13). It answers the world critic's review of artifacts with the rules Paul decided on 2026-11-29.
- Casting out: when an evil artifact would corrupt a ruler, general or hero, a wise or strong one may see the corruption and cast the artifact out, remembered as "the Wise", "the Unbowed" or "the Steadfast". About one corruption in four ends this way (24.5% and 21.5% on two samples of 100 worlds), so a line of corrupted holders is sometimes long and sometimes short. The relic is then lost at a definite place in the realm's home region, which P6's quest hooks can use.
- Corruption has consequences a reader can follow: sacks by the side of a ruler turned warlike, spoils decisions and betrayals by a grasping one cite the corruption, and a Butcher gives no quarter (a quarter more of the defeated die in a battle such a general wins, and the battle cites the corruption). About 16% of corruptions are cited by a later event; a small stage of its own will make a corrupted ruler always commit a dark deed.
- A corrupted figure's epithet ("the Dark", "the Butcher", "the Forsworn") leads its other epithets and prints only from the corruption on. An evil god's gift is worded as a dark gift ("offered ... in its affliction", "as the price of its favour").
- Report v13: same-step takings, hoardings and losses are grouped into one line, the summary's artifact lines are ordered by interest with the seat named and repeats collapsed, and a reign's tag shows a corrupted temper.
- In the viewer a cast-out artifact shows as a lost artifact with its marker, hover text and event; headless check B18 on a fifth check world.
- Measured on default seeds 0 to 99 (and 100 to 199): a casting out in 29 (36) worlds, a corrupted general or hero in 26 (38), 77 battles won by a Butcher, wars median 26 (25), standing settlements 84.5 (86). The world critic's verdict: merge; no contradiction in sixteen worlds.
- Reviews: `docs/reviews/p5-11a-artifact-followups-audit.md`, `-validation.md`, `-world-critic.md`.

## 2026-11-29: 3D terrain track, V3D-07 to V3D-09

- Stages V3D-07 to V3D-09 of the 3D terrain track merged on 2026-11-29 (built in the second session, flown and tuned with Paul; no world change, nothing under `worldgen/` or `tools/`).
- V3D-07 real textures and light: each ground type has a scanned CC0 texture set (Poly Haven, ambientCG) packed for Terrain3D at load and tinted to keep the 2D map's brightness per biome; the generated rock banding is gone (closes Q-V3D-04-6), rock is chosen per mountain by a seeded patch field, and repetition is hidden by detiling and a seeded colour map; a lower sun, terrain shadows and ambient occlusion make relief read. `--textures generated` and `--look-v3d06` restore the earlier look.
- V3D-08 ground cover and real models: grass, ferns, leaf litter, twigs and small stones around the camera, placed by keyed draws in 2 m tiles and faded out by 80 m; real tree, shrub, snag and boulder models with four levels of detail, the last an impostor. `--look-v3d07` restores the earlier look.
- V3D-09 vegetation variety and corrupted woods: consistent tree and shrub sets (mainly LOLIPOP, CC BY 4.0) placed by community rules from altitude, aspect, wetness, slope and distance to the coast (oak and maple lowland woods, birch by rivers and fens, pine heath, fir on mountain flanks, stunted pine at the tree line); a corruption value per place read from the history (lairs, living monsters, blight, undead, lost holds, evil-held land) turns woods dead and gnarled and recovers as the shown year passes the cause; bracken, reed and silver grass cover.
- About 255 MB of art is now vendored under `game/assets/` (terrain textures and vegetation), each asset recorded in a manifest with its source and licence, with the licence texts beside them and a generated `game/assets/CREDITS.txt` that a test keeps in step. Paul's licence policy of 2026-11-29: CC0, CC BY or CC BY-SA only; nothing non-commercial, no-derivatives, AI-generated or derived from a commercial game. Three sets still use model shapes (no textures) from the WOODLAND mod; the author's written confirmation is wanted before a public release (Q-V3D-08-11).
- Specs as built: `docs/specs/v3d-07-real-textures-and-light.md` r2, `v3d-08-ground-cover-and-models.md` r4, `v3d-09-vegetation-variety.md` r2. Next on the track: V3D-10 performance.

## 0.31.0 (2026-11-29): P5-11 artifacts, schema 15

- P5-11 artifacts merged on 2026-11-29 (generator 0.31.0, schema 15, history report format v12): each world holds named artifacts, a median of 16 to 19 and at most 40, of fifteen kinds in five classes, made by smiths, by commission of a ruler, by casters and by gods, each for an occasion in the chronicle; an artifact is kept by a realm, borne by a general, hero or champion, hoarded by a monster, lost on a battlefield, buried with its bearer or enshrined in a temple, and passes on through battles, sacks, conquests, a slain monster's hoard and a fleeing cult; lost, buried and enshrined artifacts stay where they are for the player to find.
- An artifact given by a god of the evil camp corrupts (decided by Paul on 2026-11-28): a ruler whose realm keeps one, or whose faith enshrines one, may turn warlike or grasping and is remembered as "the Dark"; a general who bears one may become "the Butcher", whose sacks are harsher; a hero may become "the Forsworn", an outlaw who hunts no more; the god's own champion is immune.
- On 200 default worlds a ruler is corrupted in about half and a general or hero in 41 to 52 of each hundred, up to twelve in one world.
- In the viewer artifacts have markers, hover text, their own tab and event group.

## 2026-11-28: 3D terrain track, V3D-01 to V3D-06

- Beside the phases runs a 3D terrain track, started early on 2026-11-27 in a second session and merged on 2026-11-28 (stages V3D-01 to V3D-06, reviewed and accepted by Paul; no world change): a generated world can be flown over in 3D on the vendored Terrain3D plug-in, with ground textures and vegetation by biome built in code as placeholders, full vegetation density near the camera, a look pass for mountains, snow and the sea's horizon, markers with beacons and labels for settlements, ruins and sites, and ground that is rugged at walking height (the 16 m elevation upsampled to 4 m with seeded detail, level pads under every place that ever stood, and boulders near the camera).
- It is built with the CMake option `UNMAPPED_BUILD_TERRAIN3D` (off by default) and opens `game/viewer3d/terrain_preview.tscn` (`gdext/README.md`, "Terrain preview").

## 0.30.0 (2026-11-28): P5-08 pantheon, divine acts and cults, schema 14

- P5-08 the pantheon, divine acts and cults (generator 0.30.0, schema 14, history report format v11) is merged: besides the six creator gods each world has nine more, three in each camp, with a domain and a title; a god keeps a regard for each realm from the realm's deeds and, when it is strong, blesses or curses the realm, raises a champion for a realm at war or troubled by a monster, sends a monster against it, or marks a place as sacred or profane, each act an event that cites the deeds behind it; an act can give rise to a cult with a temple, which spreads along trade and alliance links, becomes a realm's faith or is suppressed and hides in a sanctum in the wild; shrines, temples and sanctums are sites, and the viewer shows them as markers and lists gods and cults in a Gods tab.
- A default world has a median of 13 to 14 divine acts and 3 cults; the meddling setting doubles the acts and the distant setting leaves a third.
- With it come three follow-ups: a mine's deepening can stir the deep earlier in history, a caster's tower stands empty when its line lapses and may be taken up again, and an alliance writes at most one renewal line a term.

## 0.29.0 (2026-11-26): P5-07 mountain depths, schema 13

- P5-07 mountain depths (generator 0.29.0, schema 13) is merged: dwarven mines are delved deeper over the centuries, and the deepest may wake one of three horrors of the deep.
- A hold seals the horror behind its gate, or falls and becomes a ruin with a lair; allies within reach may send aid to the gate.
- Goblins delve deep warrens under their largest settlements and wake the same horrors less often.
- In 100 default worlds a hold is lost to the deep in about 20, and a whole realm falls to it about once in 200 worlds.

## 0.28.0 (2026-11-26): P5-04a relations and alliances follow-ups

- P5-04a relations and alliances follow-ups (generator 0.28.0, history report format v9) merged on 2026-11-26: it answers the world critic's notes on alliances and figures.
- An ally that refuses a call to arms now has a motive (fear of the foe, weariness of war, a grasping ruler and others), and some refusals are excused; a betrayal states its motive.
- A first withheld share of spoils sours an alliance and a second, or a large one, ends it.
- Renewals are written only when something happened in the term.
- A battle won with newly bought dwarven arms says so.
- Two peoples who put aside a hatred do not turn again for centuries, and a people settled for 800 years is expelled only soon after a fresh turn to hatred.
- Wizard towers are kept apart and end with their settlement or realm.
- The report's summary names a ruler, a hero, a caster and a general for each world and lists living monsters first.
- In a default world calls to arms are now joined more often than refused (917 joined against 782 refused over 100 worlds), a living monster stands at the end in 94 of 100 worlds, and about three in ten of the monsters slain fall to a hero.

## 0.27.0 (2026-11-25): P5-06 figures, schema 12

- P5-06 figures (generator 0.27.0, schema 12, history report format v8) merged on 2026-11-25: history now has named people.
- Each realm has a line of rulers with regnal numbers and epithets, whose temper bends the realm's wars; a succession can be disputed and the loser exiled to another realm; generals are appointed, lead battles and fall in them; heroes rise against monsters and slay them or are slain; casters found towers, which are places on the map (a library beside a settlement or a tower in the wild), and write books.
- A default world has about 77 figures.
- No ruin fades any more: ruins older than 1,500 years are drawn as old ruins.
- A realm's summary now lists its major calamities.
- Monsters were recalibrated so that a living monster stands at the end in 92 of 100 default worlds.
- The history report has a `[figures]` block, and the viewer has a Figures tab and tower markers.
- Targets narrowly missed and left for the follow-up stage are listed in `docs/reviews/p5-06-figures-validation.md`.

## 0.26.0 (2026-11-25): P5-04 alliances, trade, mines and arms, schema 11

- Alliances, trade, mines and arms (P5-04) merged on 2026-11-25 (generator 0.26.0, schema 11; history report format v7): realms form alliances, in friendship, against a common enemy or after trade, renew them, let them lapse, break or betray them; an ally called to a war joins, refuses or withdraws, fights in its partner's battles and is owed a share of the spoils, and a withheld share ends the alliance; elves and faeries begin allied; no bloc of allies may hold more than seven tenths of the land; realms open trade with neighbours; dwarves open mines, which are places on the map, and sell arms; a default world has about 14 alliances, of which nine stand at the end, an ally in a quarter of its wars, 15 trade links and two mines; the history report has an `[alliances]` block, and the viewer shows mines as markers and lists alliance events as their own group.

## 0.25.0 (2026-11-25): P5-03a relations follow-ups

- Its follow-ups (P5-03a) merged on 2026-11-25 (generator 0.25.0; history report format v6): peoples now also grow friendlier, through a century of peace between neighbours, a shared enemy or shelter given to refugees, so about a third of the changes of disposition are toward friendship where almost none were; peoples shut in by a closed pass can meet by word carried through others; settlers of another people join a town in varying numbers; the undead rise where many have died and through the whole history rather than mostly in its last centuries; and the summary is shorter (about 550 lines for a default world).

## 0.24.0 (2026-11-24): P5-03 race relations, mixed settlements and migrations, schema 10

- Race relations, mixed settlements and migrations (P5-03) merged on 2026-11-24 (generator 0.24.0, schema 10): each pair of races that has met holds a disposition (hatred, wariness or friendship) that starts from the races' natures and moves with what their realms do to each other (wars, conquests, sackings, shelter given), and realms weigh it when they choose a quarrel; a settlement records the peoples living in it, so refugees and conquest make mixed towns (about eight in a default world), and a hated minority can be expelled; settlers flee a place a monster keeps raiding, bold beasts trouble the villages near them, a monster's raids follow on from its earlier ones, and a ruin left by flight, plague or famine stays on the map; the history report (format v5) has a `[peoples]` block.

## 2026-11-24: P4-06 history movie; P4 approved

- The history movie (P4-06) merged on 2026-11-24: Play runs the year bar through the browser's current list of events (a whole history, one civilization's story or only the wars) at 1 to 500 years per second, quiet years pass ten times faster and no year with an event is skipped; a ticker shows each year's sentences and a ring flashes at each event's place; `--play FROM TO --quit-at-end` under Godot's Movie Maker mode records a movie whose frames are the same on every run.
- With it every stage of P4 is merged;
- Paul reviewed the running viewer and approved the phase on 2026-11-24.

## 0.23.0 (2026-11-23): P5-02 beasts and monsters, schema 9

- Beasts and monsters (P5-02) merged on 2026-11-23 (generator 0.23.0, schema 9): five kinds of beast live in the regions that suit them, and six kinds of monster (dragon, ogre, undead host and others) wake, take a lair, raid the settlements around it, preferring small ones, and are hunted, slain or die out; a monster can overrun a settlement and lair in its ruin, and settlements now also end by plague, famine or being left, so a default world has about three overrun places and three ghost towns to explore, about eight monsters and twelve watchtower outposts; a ravaged region can take a name from its monster, and the history report (format v4) lists monsters and sites.

## 0.22.0 (2026-11-23): P5-12 regions renamed by history, schema 8

- Regions renamed by history (P5-12) merged on 2026-11-23 (generator 0.22.0, schema 8): a region keeps its geographic name until history gives it another, after a conquest, the sack of a capital, a great slaughter or a plague ("After the slaughter, the Grove of Wrecks became known as the Red Wood"); about four regions in a default world are renamed, the report and the timeline use the name in force at the time, doubled human name endings are gone, and the name filter also applies where the parts of a region name join.

## 0.21.0 (2026-11-23): P5-01 carried-over follow-ups

- Of P5, the first stage (P5-01, carried-over follow-ups) merged on 2026-11-23 (generator 0.21.0), from the world-critic reviews of the history report and Paul's decisions: a war is fought over the land it was declared for, orcs go to war within a few decades of awakening, grim region names are rarer, a battle's dead are counted once, and the history report (format v2) is shorter and lists open wars and standing claims; a default world has about 25 wars and 680 events.

## 2026-11-23: P4-05 browser of civilizations and events

- The browser of civilizations and events (P4-05) merged on 2026-11-23: a right pane lists the civilizations and a filtered list of events (by civilization or place, six kind groups, year range); selecting a civilization shows its block of the history report with names as links and highlights its land, selecting an event jumps to its year, marks its place and shows participants, causes and effects, and with Follow on the year bar steps through the filtered list; names can be searched and a click on the map selects what is under it.
- The map is drawn as tiles so that a year change redraws in 21 ms where it took 170 ms, markers draw at double size at the fitted zoom, ruins are bolder and plague rings green.

## 2026-11-23: P4-04 settlement and place markers

- Settlement and place markers (P4-04) merged on 2026-11-23: one marker per settlement that exists in the year shown, shaped by kind (hamlet to city, fortress), filled with its owner's colour, with marks for capitals, declining settlements, ruins and passes, and a coloured ring where a battle, siege, sack or plague happened that year; `worldgen-cli render --year Y --markers` draws the same overlay on any view, and in the viewer the markers sit above every view, scale with zoom and say on hover what a place is and how a ruin ended.

## 2026-11-23: P4-03a territory colour follow-ups

- The colour follow-ups (P4-03a) merged the same day, from the world critic's review: an olive fourth goblin shade, darker pale shades, borders in free land drawn as a darker line of the land's colour in place of black, and the hover text names a region as it was called in the year shown.

## 2026-11-23: P4-01 timeline, P4-02 layer catalogue, P4-03 history view

- Of P4, the stages P4-01 (the timeline in the library: who holds which region in any year, civilization colours, and `render --composite territory [--year Y]`) and P4-02 (the layer catalogue and region names in the library, used by the viewer) are merged; the history view (P4-03) merged on 2026-11-23: the viewer reads a world's history, opens on a territory view at the present, and a year bar (buttons, slider and keys) steps through the years, to the next event or the next change of holder; each realm has a fixed colour by race, borders are black only between different holders, and pointing at the map says who holds the land and since when.

## 2026-11-22 and later: the old Status row 'Current phase'

- P4 Viewer v1 and P5 History depth, started 2026-11-22 in parallel.

## 0.20.0 (2026-11-22): P3-11 orc arrival, wording and name follow-ups

- Orc arrival, wording and name follow-ups (P3-11) merged on 2026-11-22 (generator 0.20.0), from the second world-critic review of P3-10 and Paul's decision on faerie names: orcs awaken in numbers and send out their first colony at once, so they act within about a decade of awakening where they used to wait two centuries, and the last age is the most violent; claims and ceded footholds name the towns at stake; faerie names lose their `p` and `b` sounds, no name in any culture repeats a syllable twice in a row, and counts from one to nine are written as words; a default world has about 25 wars and 680 events.

## 2026-11-22: P3-07 history report

- The history report (P3-07) merged on 2026-11-22 (no world change): `worldgen-cli report --history` prints a world's history as text, at a summary level of the most notable events or in full; its text is identical on every compiler and platform, like the world itself.

## 0.19.0 (2026-11-21): P3-10 wording, site and conflict follow-ups

- Wording, site and conflict follow-ups (P3-10) merged on 2026-11-21 (generator 0.19.0), from two world-critic reviews and Paul's decisions: the log names plague outbreaks and quiet stretches of at least fifty years and says why wars and migrations happen, each land type has one plain compass name, faeries live inland and dwarves on high ground, an attacker wins a war only by holding its goal with no defender left standing in it, orcs awaken with a quarrel and stay hidden for a shorter time, and the long test suites now run in continuous integration; a default world has about 23 wars and 680 events.

## 0.18.0 (2026-11-20): P3-09 conflict balance

- Conflict balance (P3-09) merged on 2026-11-20 (generator 0.18.0), from the world-critic review of conflict and Paul's decisions: a people's last refuge can flee into hiding instead of being destroyed, a lost war costs the loser land or tribute, the winner of the last battle never loses the war, faeries are hard to find rather than strong in battle, and no race goes extinct in 375 test worlds; a default world has about 23 wars and 730 events.

## 0.17.0 (2026-11-20): P3-08 names and peoples follow-ups

- Names and peoples follow-ups (P3-08) merged on 2026-11-20 (generator 0.17.0), from the world-critic reviews and Paul's decisions: regions have names without numerals drawn from word lists ("the Wood of Stags"), generated names pass a filter, faeries live in forest, dwarves found fortresses on high, ore-rich ground, and the event log is quieter (a default world has about 650 events).

## 0.16.0 (2026-11-20): P3-06 expansion and conflict

- Expansion and conflict (P3-06) merged on 2026-11-20 (generator 0.16.0): civilizations claim neighbouring land and go to war over it, with battles, sieges, sacked and captured settlements, truces and ceded regions; a default world has about 24 wars and 820 events, and most ruins are now made by war.

## 0.15.0 (2026-11-20): P3-05 peoples

- Peoples (P3-05) merged on 2026-11-20 (generator 0.15.0): each race founds civilizations in the lands that suit it, settlements grow from hamlets to cities, peoples colonise within reach of their capitals, famine and plague strike in active phases, realms split by secession and failing settlements are abandoned; a default world has about ten civilizations, ninety settlements and 550 events.

## 0.14.0 (2026-11-19): P3-04 simulation engine, schema 7

- The simulation engine (P3-04) merged on 2026-11-19 (generator 0.14.0, schema 7): the history stage divides the span into simulated phases and quiet intervals and writes an event log with causes, civilizations, settlements and region control;

## 0.13.0 (2026-11-19): P3-03 chronology, schema 6

- Chronology (P3-03) merged on 2026-11-19 (generator 0.13.0, schema 6): a world now records which races are present, the year each awakens, the ages between, and a named creator god for each race.
- All seven stage specs are approved.

## 2026-11-19: P3-02 names

- Names (P3-02) merged the same day (no world change): a library that builds names for gods, civilizations and settlements from each culture's syllables, unique across a world, and the keyed random draws every history decision uses.

## 0.12.0 (2026-11-19): P3-01 history data and settings

- History data and settings (P3-01) merged on 2026-11-19 (generator 0.12.0): the six races, their cultures and the history tuning are data files, and `generate` accepts the world-creation settings (history span, detail, races present and others), which do not change a world yet.

## 2026-11-22: P3 History core approved (overview)

- P3 History core, started 2026-11-19 and reviewed and approved by Paul on 2026-11-22: the overview and the first three stage specs are approved.

## 2026-11-19: geography phase approved, P3 started

- Paul reviewed and approved the geography phase on 2026-11-19 and accepted the world critic's recommendations, among them the default map size (1024) as the reference size for history.
- P3 History core started the same day with its overview spec: the shared model of years, ages, peoples and the event log that the history stages build on.

## 0.11.0 (2026-11-19): regions, schema 5

- Regions, the last geography stage, merged on 2026-11-19 (generator 0.11.0, schema 5): land is divided into named regions of about 2 km² each, roughly 13, 50 and 200 per map, with borders on ridge crests and large rivers, upland regions of their own for wide massifs, and placeholder names such as "Northwest Steppe II" until history renames them.
- Three new tables give the history simulation each region's summary (area, biomes, mean resource scores, walkable ground, reachable ore) and each border's length, lowest crossing, river and pass.
- A world-critic review (`docs/reviews/p1-06-regions-critic.md`) led to a revision before the merge (each pass belongs to one border; mountain and lake regions get fitting names).
- Validated on 271 worlds (`docs/reviews/p1-06-regions-validation.md`): a default world takes about 9 seconds and 6.5 MB.
- The viewer gained a regions view, a legend and a description of the cell under the mouse.

## 0.10.0 (2026-11-18): resources and habitability

- Resources and habitability merged on 2026-11-18 (generator 0.10.0, schema still 4): six score layers (fertility, ore, timber, fresh water, forage and habitability, each 0 to 255 and absolute, so a harsh world reads as harsh) and a layer of walkable areas, for the history simulation to place homelands, farms, mines and settlements.
- Habitability weighs farmland most, then wild food, timber and ore, and treats fresh water as a necessity.
- Validated on 271 worlds; a world-critic review (`docs/reviews/p1-05-resources-critic.md`) led to a tuning revision before the merge and records the remaining limits.

## 0.9.0 (2026-11-18): biome variety revision, schema 4

- A variety revision merged the same day (generator 0.9.0, schema 4;
- Paul's decisions of 2026-11-17): heath, steppe, wet woodland along large rivers and fens on wet lowland bring the count to nine natural biomes, each world draws its own temperature offset of up to 2 °C either way (stored in the world file), and the coastal forest ring is thinner.
- Validated on 271 worlds; a world-critic review (`docs/reviews/p1-04b-biome-variety-critic.md`) notes two follow-ups, a visible heath stripe on some worlds and blocky fen patches on the largest maps.

## 0.8.0 (2026-11-18): biomes, schema 3

- Biomes merged on 2026-11-18 (generator 0.8.0, schema 3): alpine, highland moor, marsh, forest and grassland by rules held as data, with forest thresholds scaled to map size; the biome definitions and the world's wind direction are stored in the world file.

## 0.7.0 (2026-11-17): climate

- Climate merged the same day (generator 0.7.0): temperature falls with height and from south to north, and each world has one prevailing wind that makes ranges wet on the windward side and dry in the lee.

## 0.6.0 (2026-11-17): natural passes, schema 2

- Generator 0.6.0 (2026-11-17) added natural passes at saddles of each range's drainage divide, after five more exploration rounds and three critic reviews: a pass is cut by at most 500 m, so naturally low saddles become low gates and others stay high cols, and about two in five are walkable end to end at the default map size.
- Pass sites are stored in a `pass` table for the history simulation (the first schema change, version 2).
- Very steep faces are bounded by a final slope-relaxing step.

## 2026-11-16: P1 elevation and hydrology, with the exploration rounds

- P1: elevation and hydrology are merged, so `generate` writes a continent with ranges, passes, rivers and lakes.
- Elevation followed five rounds of design exploration and two world-critic reviews (`docs/reviews/`): irregular continents, long segmented ranges with 2,000 to 2,500 m peaks, valleys cut by erosion, and a guaranteed share of mountains in every world.

## 2026-11-22: P0, P1 and P2 complete (closing sentence of the old Status)

- P0 Foundation, P1 Geography (reviewed and approved by Paul on 2026-11-19) and P2 Godot bring-up and viewer v0 are complete

## 2026-11-15 to 2026-11-19: P0 Foundation

**What "P0 done" means.** The phase's exit check is that an empty world file is byte-identical across all three compilers and that `worldgen-cli hash` proves it in continuous integration. It does: eight test worlds, six empty and two holding test layers, are identical across all seven build configurations, and each matches its recorded golden hash. CI repeats the comparison on every push. With geography stages merged the comparison covers twelve worlds, four of them full maps with elevation and hydrology at 512 and 1024.

**Since P0 was first completed**

- Paul reviewed P0 and merged its fourteen proposals into the design document.
- Seed phrases are now scrubbed, a design change made at that review. This changed the bytes of phrase worlds, so the generator version went from 0.1.0 to 0.2.0 and all golden hashes were re-recorded: the first use of the version rule.

### What P0 delivered

| Stage | Spec | What it is |
| --- | --- | --- |
| Deterministic core | [`p0-01`](docs/specs/p0-01-deterministic-core.md) | One fixed-point number type (32 integer and 32 fractional bits), the project random generator (xoshiro256\*\*), seed streams derived by hashing the seed with a stage name or coordinates, integer gradient noise, integer square roots, SHA-256 |
| World database | [`p0-02`](docs/specs/p0-02-world-db.md) | A reproducible SQLite file: pinned build options, a `meta` and a `layer` table, a compact layer codec, a writer that makes the bytes independent of write order, and a read-only reader |
| TOML loader | [`p0-03`](docs/specs/p0-03-toml-loader.md) | Settings file, data-file discovery and validation in a fixed order, a content hash, and no floating point on the path to the generator |
| `worldgen-cli` | [`p0-04`](docs/specs/p0-04-worldgen-cli.md) | `generate`, `render`, `report` and `hash` |

Around them: about 300 automated test cases, 2,201 golden vectors for the core produced by an independent Python reference, a second independent Python check of world-file contents, a lint for constructs that break determinism, and a CI job that compares world hashes across every compiler.

In P0 this process caught, before anything reached `main`: a rolled-back stage leaving a gap in layer ids, a Windows-only path where a failed file rename could report success, a case where a failed write to standard output exited with success, and a TOML parser setting that gave different error lists on different compilers.

## Known gaps and notes (Status of 2026-11-22)

The old Status table said "Last updated: 2026-11-22". Its other rows:

- Current milestone: Milestone 0, Geography generator: met and approved by Paul on 2026-11-19. Now working towards milestone 1, History generator
- `main`: Builds and passes all tests on Linux (GCC, Clang, Clang with sanitizers) and Windows (MSVC), in debug and release
- Next phase: P6 Derivation and polish, after P4 and P5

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

## Phase timeline as it stood in the README

-  P0 Foundation: delivers Repository layout, CMake presets, vendored dependencies, CI on three compilers, the deterministic core, the reproducible SQLite layer, the TOML loader, `worldgen-cli`; depends on none; status: Done 2026-11-15, reviewed 
-  P1 Geography: delivers Elevation, erosion, hydrology, climate, biomes, resources and regions, each writing its layer; image export per layer; depends on P0; status: In progress since 2026-11-15: first three specs approved, shared foundation, elevation and hydrology merged (2026-11-16); natural passes merged (2026-11-17, generator 0.6.0, schema 2); climate merged (2026-11-17, generator 0.7.0); biomes merged (2026-11-18, generator 0.8.0, schema 3); biome variety revision merged (2026-11-18, generator 0.9.0, schema 4); resources and habitability merged (2026-11-18, generator 0.10.0); regions merged (2026-11-19, generator 0.11.0, schema 5). Done 2026-11-19, reviewed and approved by Paul 
-  P2 Godot bring-up and viewer v0: delivers Godot version pinned, C++ extension building on Linux and Windows, `world.db` reader bound into Godot, 2D map with switchable layers; depends on P0; parallel with P1; status: Done 2026-11-15, awaiting Paul's hands-on review. Godot 4.7.2 and godot-cpp 10.0.0 pinned; the extension builds and its headless check passes on Linux and Windows 
-  P3 History core: delivers Race and culture definitions, ages and the awakening schedule, active phases and quiet intervals, civilizations, settlements, wars, ruin, the event log, a text history report; depends on P1; status: In progress since 2026-11-19: overview and all seven stage specs approved; history data and settings (generator 0.12.0), names, and chronology (generator 0.13.0, schema 6) merged (2026-11-19); simulation engine (generator 0.14.0, schema 7) merged (2026-11-19); peoples (generator 0.15.0) merged (2026-11-20); conflict (generator 0.16.0) and the names and peoples follow-ups (generator 0.17.0) merged (2026-11-20); conflict balance (generator 0.18.0) merged (2026-11-20); wording, site and conflict follow-ups (generator 0.19.0) merged (2026-11-21); orc arrival, wording and name follow-ups (generator 0.20.0) merged (2026-11-22); the history report merged (2026-11-22). Done 2026-11-22, reviewed and approved by Paul 
-  P4 Viewer v1: delivers Timeline scrubber, territory by year, settlement and site markers, browser for civilizations and events; depends on P2, P3; parallel with P5; status: Done 2026-11-24, reviewed and approved by Paul: the timeline, layer catalogue, history view, markers, browser of civilizations and events, and the history movie (P4-01 to P4-06) 
-  P5 History depth: delivers God interventions, beast populations, named monsters, figures and factions, race relations, casters and spellbooks; depends on P3; status: In progress since 2026-11-22: P5-01 (generator 0.21.0) and P5-12 regions renamed by history (generator 0.22.0, schema 8) merged (2026-11-23); P5-02 beasts and monsters (generator 0.23.0, schema 9) merged (2026-11-23); P5-03 race relations, mixed settlements and migrations (generator 0.24.0, schema 10) merged (2026-11-24); P5-03a relations follow-ups (generator 0.25.0) merged (2026-11-25); P5-04 alliances, trade, mines and arms (generator 0.26.0, schema 11) merged (2026-11-25); P5-06 figures (generator 0.27.0, schema 12) merged (2026-11-25); P5-04a relations and alliances follow-ups (generator 0.28.0) merged (2026-11-26); P5-07 mountain depths (generator 0.29.0, schema 13) merged (2026-11-26); P5-08 pantheon, divine acts and cults (generator 0.30.0, schema 14) merged (2026-11-28); P5-11 artifacts (generator 0.31.0, schema 15) merged (2026-11-29); every stage of P5 is merged and Paul's review of the phase is next; a factions stage (guilds founded in history) follows P5 before P6 
-  3D terrain track: delivers A generated world flown over in 3D on Terrain3D: terrain, biome ground and vegetation, markers; the design's 3D heightmap preview, started before P6; depends on P2; reads the world file only; status: In progress since 2026-11-27 in a second session: V3D-01 terrain preview, V3D-02 biome ground and vegetation, V3D-03 vegetation near the camera, V3D-04 look pass, V3D-05 markers and V3D-06 rugged ground and boulders merged (2026-11-28), each flown and accepted by Paul; next: real textures and light, then ground cover and real models 
-  P6 Derivation and polish: delivers Sites, dungeon records, quest hooks and spellbook placement derived from history; world-creation settings on the command line; 3D heightmap preview; depends on P4, P5; status: Not started 

Preamble: The first block of work is the world generator prototype: seven phases, P0 to P6, that together deliver milestones 0 and 1 and a viewer. Game milestones 2 to 10 follow. Phases marked "parallel" can run at the same time once their dependencies are done.

## Milestones, full text

- Milestone 0, Geography generator. Reached when: `worldgen-cli` writes a world with all geography layers; maps look plausible in image export and in the viewer; identical file hash on Linux and Windows. Status: Met, approved by Paul 2026-11-19: all geography layers are written (P1), the viewer shows them (P2), and the file hash is identical across GCC, Clang and MSVC on Linux and Windows 
- Milestone 1, History generator. Reached when: Default history generates in under two minutes; races appear in order; the event log reads as coherent history; sites and quest hooks derived. Status: In progress (P3 started 2026-11-19; P3 to P6) 
- Milestones 0 and 1 carry the most design risk, since they decide whether generated history is interesting. Milestones 2 and 3 carry the most technical risk.

## What the world file holds, by generator version

- `worldgen-cli` writes world files and inspects them.
- A generated world currently holds a table of mountain passes and a table of biome definitions, the world's wind direction and temperature offset, and eleven geography layers (elevation; water, water depth, flow direction, flow accumulation, rivers, lakes and distance to the coast from hydrology; temperature and rainfall from climate; biomes) on a 512, 1024 or 2048 cell map at 16 m per cell.
- Since generator 0.13.0 it also holds the first history tables: the races present, the year each awakens, the ages between, and a named creator god for each race.
- Since 0.14.0 it also holds a history: phases, an event log with causes, civilizations, settlements with their populations, and which civilization holds each region; since 0.15.0 that history is of peoples growing, colonising, suffering famine and plague, and splitting; since 0.16.0 they also press claims on each other's land and fight wars, with battles, sieges, sacked and captured settlements, truces and ceded regions; since 0.18.0 wars end with a winner, tribute or a truce, and a people driven from its last home can flee into hiding; since 0.19.0 the log also records plague outbreaks and long quiet stretches, and gives the cause of wars and migrations; since 0.20.0 the orcs act from their first years, and claims and cessions of single towns name them; since 0.21.0 a war is fought over the land it was declared for; since 0.22.0 (schema 8) history can rename a region, and the table `region_name` records each name with the year it began; since 0.23.0 (schema 9) beasts and named monsters live in it, with their lairs and raids; since 0.24.0 (schema 10) the races hold dispositions toward each other and settlements record the peoples living in them; since 0.25.0 those dispositions also warm, through long peace, a common enemy and shelter given; since 0.26.0 (schema 11) realms hold alliances and trade links, and dwarven mines are sites; since 0.27.0 (schema 12) it records named figures (rulers, claimants, generals, heroes and casters) and the books casters write, wizard towers are sites, and no ruin fades; since 0.28.0 an ally that refuses a call or betrays an alliance has a stated motive, and a withheld share of spoils sours an alliance before it ends one; since 0.29.0 (schema 13) dwarven mines and goblin warrens are delved deep, and a horror woken there is sealed in or takes the hold; since 0.30.0 (schema 14) fifteen gods act on the realms and cults rise, spread and are suppressed; since 0.31.0 (schema 15) named artifacts are made, borne, lost, hoarded and enshrined, and those of evil gods corrupt their keepers. `report --history` prints that history as a readable text.

## The 2D viewer, first description

The viewer lists every layer and composite view in the file in groups, shows the selected one as a map with pan and zoom beside a legend, describes the cell under the mouse (coordinates, value, biome and region name), and lists the metadata. Godot always runs on a copy of the project assembled in the build tree, never on `game/` itself.

## Agent roles and the P0 process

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

## Other notes moved from the README

- This is an early-stage project. There is no game yet. What exists today is the foundation of the world generator: a toolkit that writes reproducible world files and proves they are identical on every compiler. See [Status](#status) for exactly where things stand.
- That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 2,000 m, three passes, four lakes and about 200 river sources:
- Map captions: The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain: The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one: Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas: Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:
- A 1024 world takes about 9 seconds on six cores. `--until elevation` stops after elevation, `--until none` writes an empty world, and `--test-pattern` writes three small test layers that exercise hashing, noise and the layer codec.
- Other checks:

```
python3 -B tools/lint/determinism_lint.py                              # banned-construct lint
tools/ci/world-hashes.sh local linux-gcc-release linux-clang-release   # compare world hashes across built presets
```
- Other checks: **The world viewer (optional).** The Godot extension is off by default, so nothing above needs Godot. To build it and open a world in the viewer:
- Vendored libraries: SQLite 3.54.1, doctest 2.5.3, toml++ 3.4.0, stb_image_write 1.18 and godot-cpp 10.0.0 (used only when the Godot extension is built). Versions, sources, licenses and checksums are in [`extern/README.md`](extern/README.md).
- Repository layout as it stood:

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
- **Build output lives outside the source tree.** The build tree is `~/.cache/the-unmapped/build/<source dir name>/<preset>/` (`%LOCALAPPDATA%\the-unmapped\...` on Windows), and an in-source build is refused. The command-line tool is at `tools/worldgen-cli/worldgen-cli` inside the build tree.
- Commands: | `generate` | Writes a world file from `--seed N` (decimal or `0x` hex) or `--seed-phrase TEXT` (scrubbed; a phrase is never read as a number). Options: `--out`, `--map-size 512\|1024\|2048`, `--settings FILE`, `--data DIR`, `--until STAGE\|none`, `--threads N`, `--test-pattern`, `--force` | | `hash` | Prints the SHA-256 of the file (equal to `sha256sum`). `--detail` adds separate hashes of the schema, each table and each layer, to locate a difference; `--expect HEX` checks against a known value |
