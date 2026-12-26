# P6-09b viewer notes: the great matter in the 2D viewer

Viewer engineer, 2026-12-26, on `p6/09b-great-matter` (generator 0.62.0, schema 37). Spec section 18; lead rulings
L-B13, L-B14. Only `gdext/` and `game/` changed; no library code.

## 1. What was built

- **Reading.** `HistoryState::load_matters` runs at the end of `HistoryState::load`, after the hooks:
  `MatterIndex::load(reader, history, sites, hooks)`. A failure sets `matters_error_code` and
  `matters_error_message` and leaves everything else loaded. The owner of each great structure comes from
  `StructureIndex::load` (the viewer kept no structure index; only the owners are kept).
- **Hooks tab.** `ViewerModel::get_matter_lines` is the tab's first block, above the hooks: `The great matter:
  <title>` in bold, `<label>; <state word>`, then one line each `actors:`, `places:`, `keys:` and `great dungeons:`;
  then one line per lesser matter, `Lesser: <title> (<label>)`, a link (`matter<rank>`) that shows or folds its
  state, actors and places. An actor links to its browser entry, a place to its cell, an artifact key to its entry,
  a key's holder to the realm, a great dungeon to its owner's cell. No seventh tab.
- **Hook tags.** A hook line ends ` [great matter]` and ` [lesser <rank>]` for its `matter_hook` rows.
- **Map.** The Markers group's `Great matter` box (`%MarkMatter`, key G, off by default, marker option
  `great_matter`): at E, the square rings of spec 17 in `MARKER_MATTER`, radius 2 round the heart and 1 round the
  other places of matter 1, above every glyph. `--great-matter` turns the box on at the start (for screenshots).
- **Hover, at E.** A site's or settlement's hover ends `; great matter: <place word>` or `; lesser matter <rank>:
  <place word>`, then `; great dungeon: <tie word>` for a great structure it owns.
- **Entity entries.** A civilization, figure, god, faction, monster or artifact that is an actor or the subject:
  `great matter: <actor word> in <title>` (`lesser matter <rank>: ...` for a lesser one).
- **Checks.** `viewer_check_matter.{hpp,cpp}`, GM-V0 to GM-V3, run on every world that has the tables.
  `scan_check_worlds.sh` prints `matter_<key>`, `lesser_<key>`, `matter_floor`, `great_tied`, `great_free`,
  `great_heart`.

## 2. Readings of the spec

1. **`--expect-lesser` was taken.** It is S9's flag (a dungeon with a lesser goal, P6-04a) and takes no value. The
   new option is `--expect-lesser-matter <kind key>`. The spec's line should be changed to match.
2. **One line per group, not one per row.** "`actors:`, `places:`, `keys:`, `great dungeons:` lines" is read as four
   lines with their rows separated by commas, each `<name> (<word>)`; this is the form in which "a free great
   dungeon reads `<site> (free)`" fits, and it keeps the block short above the hooks. A great dungeon a lesser
   matter took reads `<site> (lesser <rank>: heart)`.
3. **A hook linked to several matters** carries every tag in rank order (` [great matter] [lesser 2]`), after
   ` [floor]`.
4. **Places with no glyph.** A lair has no glyph, an ended site (a hold's sealed delvings) has none, a ruin's glyph is
   hidden while the `Old ruins` box is off, and a heart of form 3 or 4 is no entity. A settlement's hover therefore
   also carries the places at its derived ruin, a lair on it and its ended sites, and the cell's own hover names
   every such place after the lair part (`HistoryState::matter_cell_text`). Without this GM-V1 fails on long wars
   (hearts of form 3) and GM-V2 on every free delving.
5. **The tail line stands before the annals, the roll and the hooks** of an entry, since Q1 and Q3 require those to
   be the entry's end. A subject that is no actor reads `subject` in place of the actor word. Gods and artifacts get
   the line too (the spec names four entity kinds).
6. **Ring size.** A band one cell wide and at least 2 px, never closer than 3 px per cell of radius to its cell, so
   the rings can be seen with the whole map in view. Where two places share a cell (a heart that is also a scar,
   seed 0 at 1024) the two rings fill the square and cover the glyph, as `render --markers --matter` does.
7. **A world whose stage chose no matter** shows `No great matter in this world.`; a world without the stage shows
   nothing and GM-V0 reports it.

## 3. Check worlds (the set P6-09a left; none re-picked)

| World | Seed | Great matter | Lesser matters asserted |
| --- | --- | --- | --- |
| real, `loaded` | 415 | last_refuge | fallen_realm, scourge, dark_relic |
| library, depths and pantheon | 90 | dark_relic | hidden_faith, scourge, horror_sealed |
| vassal and sea | 388 | fallen_realm | scourge |
| refuge, exile and sea route | 401 | last_refuge | fallen_realm, scourge |
| blight and spellbooks | 53 | scourge | horror_sealed |
| ferry (ferry data root) | 251 | last_refuge | hidden_faith, fallen_realm, scourge |
| ruin books | 283 | horror_awake | last_refuge, scourge |
| lake serpent | 322 | scourge | hidden_faith |
| moved monster | 213 | scourge | none |

**Kinds no check world holds as its great matter:** `dominion`, `long_war`, `hidden_faith`, `horror_sealed`,
`hoard_regalia`, and the floor kinds `great_delve` and `elder_seat` (no check world stands on the floor, so
`matter_floor` is not witnessed). `blighted_land` is never the great matter (L-B14) and no check world has it as a
lesser matter either; nor `long_war`, `dominion`, `horror_awake` or `hoard_regalia` as a lesser one.

Run by hand on the stored 1024 worlds of the final tuning (`calib/final/<seed>.db`, `--expect-history library`), GM-V0
to GM-V2 pass on the witnesses of the missing kinds: dominion 25, long_war 3 and 123 (the ladder world, no lesser
matter), hidden_faith 21, horror_sealed 125, hoard_regalia 19 (with a `blighted_land` lesser matter), and on 0, 6, 2,
4 and 9. These are not registered checks.

Ties seen on the check worlds: heart, holds a key, near, on its land, kin and free; every check world but 401 and the
ferry world and 90 has a free great dungeon.

## 4. Checks that moved

- Q0 (`viewer_check_hooks.cpp`) strips the matter tags before it tests a hook line's end; GM-V0 checks the tags.
- The three `ends_with` helpers that cut a hover at `; hooks: ` or `; chronicles: ` also cut at the three matter
  parts. S6's expected tomb-ground hover adds `matter_sites_text`.
- No other check changed. T143 did not move.

## 5. Results (`linux-gcc-release`, GDEXT and TERRAIN3D on; tree `~/.cache/the-unmapped/build/p6-09b/linux-gcc-release-gdext`)

Three build-and-check rounds; the last on the committed code (log `~/.cache/the-unmapped/out/p6-09b/viewer/round3/ctest.log`):

- `gdext-headless-check` passed (113 s, eleven viewer runs): GM-V0, GM-V1 and GM-V2 pass on the nine history worlds,
  GM-V3 on every `--expect-matter` and `--expect-lesser-matter` of section 3 (52 GM lines, none failed).
- `gdext-terrain-check` passed (943 s). **T143 unchanged**: `2e5f49469241b5d0 0dec45899d6fae57 8adc8ca5fadcb727`.
- `gdext-terrain-tests` passed (103 s), `gdext-prop-room-check` and `gdext-vr-script-check` passed.
- Round 1 failed on Q3 (the tail line stood after the annals) and on GM-V2 (a free delving and a hidden ruin had no
  hover); both were fixed in the viewer (readings 4 and 5), not by loosening a check.
- GM-V0 on seed 415: `'The Last Hearth of Goblins' (A last refuge; unredressed): 3 actors, 8 places, 3 keys, 3 great
  dungeons (2 free), 3 lesser matters, 38 links checked, 9 hook lines tagged`.

Not run: the debug presets, Windows, CI. The new code follows the MSVC rules (explicit casts, no `std::getenv`) but
has only been compiled with GCC.

## 6. Screenshots (Xvfb, seed 0 at 1024, year 6000)

- `~/.cache/the-unmapped/out/p6-09b/viewer/seed0-hooks-tab-great-matter.png`: the Hooks tab's block.
- `~/.cache/the-unmapped/out/p6-09b/viewer/seed0-map-great-matter-rings.png`: the box on at zoom 6, the heart's ring
  (also a scar) and the approach town's, the hover on the heart.

## 7. For the 3D track

`MatterIndex` exists (`worldgen/inspect/matter_index.hpp`; `great()`, `at_site`, `at_settlement`, `of_entity`,
`dungeons()`); there is nothing to draw. No 3D check and no terrain code changed; `MarkerIndex`, `Timeline` and the
colour API are untouched.

## 8. Left open

- The spec's `--expect-lesser` (reading 1).
- The entity tail's title is plain text; it could link to the Hooks tab.
- The block is not searchable and the matters are not browser entities; the lesser blocks show no events (the
  dossier of `report --matter` has them).
- Six tabs still pass the pane's width (P6-10 takes the tab bar); with Hooks in front the Civilizations tab is
  scrolled out.
- Witnesses for the five great kinds and the floor that no check world holds would need new check worlds (each
  about 10 s of the headless check).
