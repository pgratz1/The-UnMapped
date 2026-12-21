# P6-08a creatures of place and land moods: viewer notes

Viewer engineer, 2026-12-20. Spec `docs/specs/p6-08a-creatures-of-place.md` r1, sections 14, 18 and 19. Generator
0.57.0, schema 33. Nothing under `worldgen/` changed: `LandMoodIndex`, `CreatureIndex`, `draw_land_moods`,
`draw_creature_glyphs`, `creature_why_text` and the code words were enough. Nothing in `gdext/src/terrain/` changed.

## Built (under `gdext/` and `game/viewer/viewer.tscn`)

- **Load.** `HistoryState::load` reads `LandMoodIndex::load` after the land marks and the spellbooks, then
  `CreatureIndex::load` (with null road, rock and plan indices: the reader takes its inputs from the world itself, so
  it need not wait for the model's `PlanIndex`). A failure leaves the rest loaded, with worldgen's code and message
  (`moods_error_code`, `creatures_error_code`).
- **Mood overlay.** Moods tint cells, so they are drawn like the land marks, into the map's tiles.
  `HistoryState::update_land_moods` runs `draw_land_moods` for Y over a black buffer and decodes each tinted cell into
  a code (tint of mood m at 10 or 6 of 16, plus a bit for the blight core). The decoding is exact: the 13 possible
  colours over black all differ, which the function checks before it decodes. `LayerMapView` applies `mood_pixel(base,
  code)` (the library's blend, `(c (16 - a) + t a + 8) div 16`) before the land marks, in the raster tiles and in the
  smooth view's colour strip from zoom 2, so the hatch stays at every zoom. The overlay is recomputed when the set of
  rows holding at Y changes (rows of N2 and H2 end). It travels with the `land_marks_changed` signal.
- **Glyphs.** The model lists the fae foci (type `focus`, glyph 35, `MOOD_COLOUR_ENCHANTED`) and then the creature
  places (type `creature`, glyph 34, fill by temper; a place with a site at its cell + (6, 6), `cell_x`/`cell_y` keep
  the cell) after the derived sites and before the history glyphs, the order of `draw_creature_glyphs` between
  `draw_site_markers` and `draw_markers`. Both are `small` (hidden with the hamlets below zoom 0.5).
  `marker_glyph_name` and `marker_glyph_key` know glyphs 34 and 35.
- **Boxes and key.** `Land moods` (`MarkMoods`, option `moods`) and `Creatures` (`MarkCreatures`, option
  `creatures`) after `Land marks`, on by default. Key rows `corrupted ground`, `enchanted ground`, `hallowed ground`,
  `blighted waste` (edge-tint swatches on the map's land), `fae focus`, and `hostile creature`, `wary creature`,
  `friendly creature`.
- **Hover.**
  - Cell: after the land marks, `; mood: <mood word> (<source word>, <from_year>[ to <to_year>])` for each row
    holding at Y, ascending id, at most three, then `; and <k> more`, then `; blighted waste` in a C1 core
    (`ViewerModel::describe_land_moods`).
  - Creature glyph: `creature_why_text`.
  - Focus glyph: `fae <ring|grove|spring> of the fae wood of <region name at Y>, since <from_year>`.
  - Dungeon line: when `occupant_of(site)` is a creature place (a tenant or successor), the line ends with
    `; creatures: <creature_why_text>`; a successor's text already carries `, after <tenant>`. Types 1 to 7 were
    already named by the dungeon line.

## Checks (`viewer_check_creatures.*`)

New options `--expect-moods`, `--expect-fae-wood`, `--expect-blight-core`, `--expect-creatures`,
`--expect-successor`, `--expect-crossing`, `--expect-gentle`. The checks read the world through their own
`LandMoodIndex` and `CreatureIndex`.

- **MD0**: at three years the model's `draw_land_moods` equals the check's, and the tiles equal the view's image with
  the check's moods and the model's routes (Land marks off); one cell of each mood holding at E has the check's own
  mood text in its hover; the box removes the tint, key rows, focus entries and hover line, and restores them.
- **MD1**: a fae wood tints only woodland cells of its region where nothing else covers (woodland by biome code), and
  a focus entry's fill and hover.
- **MD2**: a blight's core: its centre's hover says `blighted waste`, and the core-tinted cells lie in its core.
- **CR0**: the creature entries at E equal the check's places (cell, offset, temper colour), the model's
  `draw_creature_glyphs` equals the check's, the box removes and restores entries and key rows, and a mouse motion
  over a wild place's glyph at zoom 8 hits it, with hover `creature_why_text`.
- **CR1**: a successor's dungeon text ends with `; creatures: <text>` naming the tenant it followed.
- **CR2**: a crossing place's entry at its cell (no offset) and hover `... at the broken bridge of road r<n>`.
- **CR3**: a wary or friendly creature's entry colour, hover and key row.
- **M30**: `image_with_markers` draws `draw_land_moods` (before the marks) and `draw_creature_glyphs` (after the
  derived sites) with the default options, so every `markers-<Y>.png` comparison includes them.
- Amended: `expected_marker_rows` holds the focus and creature rows; `expected_marker_legend` the eight new rows
  (every history check world has moods and creatures); H6 expects the mood text after the marks text;
  `expected_dungeon_text` adds the occupant part; the route checks, R6 and L0 run with `Land moods` off, as they
  compare tiles cell by cell with the land marks off; W0 to W2 turn the two new boxes on with the others.
- Scan witnesses (`scan_check_worlds.sh`): `mood_corrupted`, `mood_enchanted`, `mood_hallowed`, `fae_wood`,
  `focus_ring`, `focus_grove`, `focus_spring`, `blight_core`, `creature_<tenant|successor|haunt|wild|crossing>`,
  `creature_gentle`, `creature_floor`.

## Check worlds (512): unchanged

The four history worlds hold every witness the checks need (scan of the four at 0.57.0):

| Seed | Witnesses | Run with |
| --- | --- | --- |
| 90 | three moods, fae wood, ring, grove, spring; tenant, haunt, wild, crossing, gentle | `--expect-moods --expect-fae-wood --expect-creatures --expect-crossing --expect-gentle` |
| 272 | the same and a successor | `--expect-moods --expect-creatures --expect-successor` |
| 161 | three moods, fae wood, ring, grove; tenant, haunt, wild, crossing, gentle | `--expect-moods --expect-creatures` |
| 39 | three moods, fae wood, foci, a blight core; tenant, haunt, wild, gentle | `--expect-moods --expect-blight-core` |

No check world has a floor creature (`creature_floor`); no check needs one.

Witness lines from the run: seed 90, `fae ring of the fae wood of The Fallen Wood, since 5060`, wild place
`3 selkies (wary), in the wild: Steppe`, crossing `8 drowned dead (hostile), at the broken bridge of road r31`; seed
272, successor `; creatures: 1 Forsaken warden (wary), in the fallen temple s40, after wolves`; seed 39, blight 1 at
(340, 225), core 7, `...; mood: corrupted (blight, 5775); ...; and 1 more; blighted waste`.

## Results (`linux-gcc-release` with `-DUNMAPPED_BUILD_GDEXT=ON -DUNMAPPED_BUILD_TERRAIN3D=ON`)

- `gdext-headless-check`: passed in 96 s (all eight viewer runs `UNMAPPED-CHECK: PASS`), headless throughout.
- `gdext-terrain-check` (seed 43, Terrain3D on): passed in 850 s of its 900 s limit, run alone afterwards; nothing of the 3D track changed, but the margin is thin.
- Rounds: one crash at extension load on the way (a `godot::String` at namespace scope in the check file, constructed
  before the engine interface is bound; now a `std::string`), and two check failures fixed (MD1 read `woodland` by
  cell where it is by biome code; R6 compared tiles with the moods on).

## Review images

Rendered by `worldgen-cli render --markers` from the check's worlds (the viewer's pixels equal these, M30):

- `~/.cache/the-unmapped/out/p6-08a/viewer/images/seed39-blight-crop.png`: seed 39 at 512 around the blight at
  (340, 225), scale 2, enlarged 3 times: the corrupted wood, the core dots, hostile creature glyphs.
- `~/.cache/the-unmapped/out/p6-08a/viewer/images/seed39-blight-crop-without.png`: the same with `--no-moods
  --no-creatures`.
- `~/.cache/the-unmapped/out/p6-08a/viewer/images/seed90-fae-focus-crop.png`: seed 90 around the ring at (261, 72):
  the fae wood's hatch on its woodland and the focus glyphs.
- Whole maps beside them: `seed39-map-markers.png`, `seed39-map-markers-without.png`, `seed90-territory-markers.png`.

## Readings and open points

1. **Creatures by year.** Spec 14.2 shows a place from the latest of its event's year and its site's `origin_year`;
   the viewer does that, but the library's `draw_creature_glyphs` draws every place at every year. So `render
   --markers --year Y` for an early Y shows creatures the viewer does not, and M30 (which draws with the library)
   cannot see the difference. For the lead: give `draw_creature_glyphs` the same year rule.
2. `CreatureIndex::load` ignores the `LandMoodIndex` it is given and loads the moods again, and both readers
   recompute their stage on load, so a history world pays the mood work twice at open. Not measured.
3. The browser lines of spec 19 (`creatures: <why text>` in a site's or an event's detail, a link that centres the
   map) are not built; they were outside this task.
4. The focus hover's wording and the dungeon line's `; creatures:` lead are the viewer's choice; the spec names
   neither.
5. A single creature reads with the kind's capitalised name (`1 Forsaken warden`, `1 White stag`), from
   `creature_why_text`. Library text, for the lead.
6. The blight core's dark dots are faint on the corrupted wood's purple land-mark disc; for the world critic.
7. The key rows assume every history world has moods and creatures (true of the four check worlds).

## Browser lines and re-run after fix round 1

Viewer engineer, 2026-12-20, on 0b403e58 (library fix round 1). Nothing under `worldgen/` or `gdext/src/terrain/`
changed.

- **Browser (spec 19).** `ViewerModel::get_event_detail` gains `creatures`: one row per creature place whose `event`
  is the event or whose `site` is one of the event's `event_site` sites (the `at:` lines), ascending place id, at
  every year (as the spellbook copies); text `creature_why_text`, target `cell<y*N+x>` of the place's own cell (not
  the glyph's +6 offset). The pane prints `creatures: <text>` as a link after the `marked:` lines; a click centres the
  map (the existing `centre_requested` path).
- **Reading.** The browser has no site detail (a site is a link target that selects its place), so the spec's "a
  site's detail" is read as the event detail's sites; a site's creatures already show in its dungeon hover
  (`; creatures:`).
- **CR4** (`viewer_check_creatures.cpp`, required with `--expect-creatures`): the first place with an event in the
  browser; the detail's rows equal the check's own list (text, target, place id), the pane's parsed text holds the
  first line after `select_event`, and `meta_clicked` on its target leaves the place's cell centre within 1 px of the
  view's centre. Witnesses: seed 90 e15 `1 Bound elemental (hostile), in the abandoned tower s1`, seed 272 e138, seed
  161 e376 `10 great bats (wary), in the empty lair s19`, seed 39 e113 `4 deep crawlers (hostile), in the abandoned
  mine s2`. No check world's event holds more than one place, so ordering of several lines is not exercised.
- **Re-run.** `gdext-headless-check` on `linux-gcc-release` with GDExt and Terrain3D on, headless, after the fix round
  (`HistoryState::creature_from_year` calling `CreatureIndex::shown_from` now compiled): passed in 97 s, all eight
  viewer runs `UNMAPPED-CHECK: PASS`, first round. `gdext-terrain-check` not run.

## r2

Viewer engineer, 2026-12-21, on cb1f9263 (spec r2, generator 0.57.0, schema 33). Nothing under `worldgen/`, `tools/`
or `gdext/src/terrain/` changed. Build tree `linux-gcc-release` with `-DUNMAPPED_BUILD_GDEXT=ON
-DUNMAPPED_BUILD_TERRAIN3D=ON -DUNMAPPED_ART_SOURCE=fetched` (a separate tree, `.../p6-08a/linux-gcc-release-gdext`).

### What r2 broke, and the fixes

- **Mood overlay.** r2's `draw_land_moods` draws fill (4 of 16), hatch (8) and an edge ring (12, with the contrast
  rule that halves the colour where the base's luma is within 48 of it), and the blend lost its `+ 8`. The viewer's
  decoder still expected r1's two tints, so `update_land_moods` threw on the first cell and the map lost its moods
  and, through the same update, its routes (MD0, MD1, R0, R3, R5, Z0, M6, M27 to M29 failed). The overlay code now has
  nine tints, `3 (mood - 1) + level` with level 1 fill, 2 hatch and 3 edge, plus bit 0x10 for the core. `mood_pixel`
  applies the contrast rule against the real base, so the decoding over black stays exact: all 19 pixels differ.
  The legend swatch is the edge tint.
- **Glyphs by temper.** Creature entries name glyph `creature` (34), `wary creature` (36) or `friendly creature` (37).
  The tile painter draws glyph 37's outline white, and so does the key row (a second colour). Before this the model
  drew triangles over the library's ring and star.
- **Texts.** The crossing phrase is `at the broken bridge on the road from <A> to <B>` (CR2 adjusted). A friendly
  glyph's hover adds `; sought for: <blessing|cure|guide|token>` (spec 19). The browser's `creatures:` lines and the
  dungeon's `; creatures:` part keep the why text alone (`HistoryState::creature_text(id, sought)`). A heart's hover
  is the library's why text (`at a fae ring in ...`).
- **Hooks.** A type-13 target is named by its kind's noun, or `<count> <plural>`. It links to the hook's cell (the
  place's cell), by the existing default of `get_hook_line`. Q0 covers the T26 rows like every other template.
- **CR0.** A wild place hidden under an artifact or tower glyph (seed 272, the firebird at (278, 78)) is skipped for
  the next wild place.

### New checks

- **CR5** (required with `--expect-creatures`): one or two friendly places at E. Each must be glyph 37 in
  `CREATURE_FRIENDLY` at its cell (+ the site offset), with a hover equal to the why text plus `; sought for:`, naming
  the kind.
- **CR6** (`--expect-dark-place`, new option): the first shown place whose mood row is corrupted. Its hover must cite
  the row's source word.
- **Q5** (with `--expect-hook creature_sought`, added to all four worlds): the first T26 row, under its data title.
  - The line reads `<town> -> <creature>`.
  - The giver links to the town's entry, and the target links to the place's cell from the check's own
    `CreatureIndex` (helper `expected_creature_place`).
  - The kind is friendly, and following the target centres the map on that cell.

Witnesses:

| Seed | CR5 | CR6 | Q5 |
| --- | --- | --- | --- |
| 90 | `A white stag of the oldest wood (friendly), at a fae ring in Northwest Fells.; sought for: guide` | none (note) | `Thurd Hold -> a white stag of the oldest wood at Northwest Fells (4322)` |
| 272 | | `A shade of the dark sanctum (hostile), in the fallen fortress of Skognirk, on corrupted ground (overrun).` | |
| 39 | unicorn, `cure` | `5 blight hounds (hostile), in the old lair in The Forsaken Downs, on corrupted ground (profane shrine).` | |

Seeds 90 and 161 have no creature place on corrupted ground (they have corrupted rows, but no place on them), so
CR6 is not asked of them. Check worlds are unchanged.

### Results

| Entry | Result | Time |
| --- | --- | --- |
| `gdext-headless-check` | pass, all eight runs `UNMAPPED-CHECK: PASS` | 97 s |
| `gdext-terrain-check` | pass | 877 s of 900 |
| `gdext-terrain-tests` | pass | 95 s |
| `gdext-prop-room-check` | pass | 3 s |
| `gdext-vr-script-check` | pass | 0.3 s |

It took three rounds.

### Open points

1. Spec 19 names the r2 checks CR3 (friendly), CR4 (heart) and MD3 (dark source). The lead's brief named them CR5,
   CR6 and Q5, and CR3 and CR4 were already taken by r1, so the brief's names are built. There is no separate heart
   check: in all four worlds the friendly places are hearts (fae rings and groves), so CR5 shows their hover.
2. The spec's scan witnesses `dark_source`, `corrupt_floor`, `creature_friendly` and `creature_heart` are not added
   to `scan_check_worlds.sh`, since no check world had to change. `hook_creature_sought` comes from the existing
   `hook_<key>`.
3. `gdext-terrain-check` has 23 s of margin.

## r4

Viewer engineer, 2026-12-21, on 2737f53a (friendly places in different regions, a second giver for `creature_sought`). No viewer code and no check expectation changed: the check worlds keep their witnesses (CR5, CR6 on seeds 272 and 39, Q5). On `linux-gcc-release` with the extension and Terrain3D: `gdext-headless-check` pass in 101 s, `gdext-terrain-tests` pass in 95 s, `gdext-prop-room-check` 3 s, `gdext-vr-script-check` 0.3 s; `gdext-terrain-check` not run (r4 changes nothing it reads). The terrain tests first failed because the build tree was configured with `UNMAPPED_ART_SOURCE=checkout`, whose art binaries left the repository; reconfigured with `fetched`, they pass.
