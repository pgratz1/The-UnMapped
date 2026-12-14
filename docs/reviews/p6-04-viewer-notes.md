# P6-04 sites and dungeon records: viewer notes

Viewer engineer, 2026-12-14. Spec `docs/specs/p6-04-sites-dungeon-records.md`, part D (section 17). Generator 0.46.0, schema 23. No change under `worldgen/`: `SiteIndex`, the glyphs 28 to 31, `draw_site_markers` and the code words were enough.

## Built

- **Load.** `HistoryState` loads `SiteIndex::load(reader, &history)` with the history, before the first marker step. A failure leaves the history, markers and routes loaded and shows `sites: <code>: <message>` under the file name, as the routes' error is shown.
- **Drawing.** The derived sites are marker entries of type `derived`, drawn at screen size like every other glyph (not into the map's cells as the routes are). `HistoryState::update_markers` keeps the ids of `SiteIndex::derived(Y)` that pass the boxes, and a change of that list counts as a change of the markers. `ViewerModel::rebuild_marker_order` puts them first, in ascending id order, so every history glyph is drawn above them (the order of 16.2). The glyph names are `battlefield`, `barrow`, `tomb` and `grave` (`marker_glyph_name` and `marker_glyph_key` know bases 28 to 31). The fill is `MARKER_BATTLE` or `MARKER_BARROW`; a tomb and a grave have no fill cells. Each derived site is drawn from its origin year on and never ends.
- **Boxes.** `Battlefields` and `Tombs and graves` (`MarkBattlefields`, `MarkTombs` in `game/viewer/viewer.tscn`) come after `Old roads`, both on by default. They map to `MarkerOptions::battlefields` and `tombs`, and do not depend on `Sites`.
- **Key list.** Rows `battlefield`, `barrow`, `tomb` and `grave`, placed after the route rows and before `artifact`, each shown while its box is on.
- **Hover.**
  - `LayerMapView::marker_at` hits history glyphs first. Among derived glyphs it returns the first hit in list order, which is the smallest id.
  - Texts come from `HistoryState::derived_site_text` and `dungeon_text` (17).
  - The dungeon line is added to mines, sanctums and refuges, and to the derived tombs and barrows.
  - A ruin's dungeon is added to its settlement's ruin hover (`ruin_dungeon_text`: its kind 15 row, otherwise a lair on it).
- **Browser.**
  - An event's detail gains `at: <site word> (<x>, <y>)` for each `event_site` row.
  - A figure's block gains `rests in <site word> (<x>, <y>)`.
  - An artifact whose open holding is state 5 gains `in the <site word> of <figure>`. The figure name is a link.
  - The new link target `cell<y N + x>` makes `follow_link` emit `centre_requested(x, y)`. The screen then centres the map on that cell at the current zoom.
- **Checks.**
  - New checks S0 to S3 (`--expect-sites`, `--expect-tomb`, `--expect-grave`, `--expect-dungeon`).
  - M27: `image_with_markers` now draws routes, then `HistoryState::draw_site_markers`, then the markers. Every existing `markers-<Y>.png` comparison therefore covers derived sites, and S0 adds an explicit M27 line at E.
  - Old checks amended:
    - `expected_marker_rows` and `expected_marker_legend` include the derived entries and rows.
    - M7, M10, M16, M18 and G2 expect the dungeon suffix.
    - B14 ignores the viewer's own `rests in` line, which S1 checks.
- **Scan witnesses.** `battlefield`, `barrow`, `tomb_ruler`, `tomb_caster`, `grave`, `dungeon_<tomb|mine|fortress|sanctum|lair>`, `monster_inhabitant`, `horror_awake`, `horror_sealed` and `cult_inhabitant`, all taken from the world report's `[derived_sites]`.

## Check worlds (unchanged from P6-03; 512)

| Seed | Role | New |
| --- | --- | --- |
| 90 | real world | S0, S1, S3 (all five origins; inhabitants 1, 3, 4), M27 |
| 272 | vassal and sea world | S0, S2 (one grave), S3 |
| 161 | refuge, exile and sea-route world | S0, S2 (one grave), S3 |

Seed 90 has no grave, which is why `--expect-grave` is given to the other two worlds. `headless_check.cmake` requires the witnesses from the world reports: in seed 90 a battlefield, a ruler's tomb, and inhabitants of type 1 and of type 2 or 3; in seed 272 a grave. No world has an awake horror (type 2) in a dungeon. S3 accepts type 3 for "2 or 3".

## Results (`linux-gcc-release`)

| Entry | Result | Time |
| --- | --- | --- |
| `gdext-headless-check` | pass | 64 s |
| `gdext-terrain-check` | pass | 402 s (busy machine, two jobs) |
| `gdext-terrain-tests` | pass | 99 s |
| `gdext-prop-room-check` | pass | 3 s |
| `gdext-vr-script-check` | pass | 1 s |

The 3D track needed no source change.

Crops (4x, nearest, from `worldgen-cli render --composite territory --markers` at E, which M27 shows is pixel-equal to the viewer's map with markers) are in `~/.cache/the-unmapped/out/p6-04/viewer/`:

- `crop-battlefield-barrows-s90.png`: battlefield si67 at (225, 321) and barrow si68
- `crop-tombs-capital-s90.png`: 16 tombs around Gneenkkonk (321, 216)
- `crop-ruin-lair-s90.png`: ruin of Ithomand (337, 397) with lair si8
- `crop-grave-s272.png`: grave si184 at (185, 106)

## Readings

- **V-1.** Derived glyphs are screen-size marker entries, not cells of an overlay. "The derived overlay equals `draw_site_markers`" (S0) is read as two checks: the model's entries equal `SiteIndex::derived(E)` (id, cell, glyph, fill), and the model's own scale-1 drawing (`HistoryState::draw_site_markers`) equals worldgen's drawing from the check's own index. The pixels of the map are then covered by M27. Drawing into cells would have made a 7-cell glyph 70 px wide at zoom 10, next to 14 px history glyphs.
- **V-2.** Derived entries are `small`: they are hidden below zoom 0.5 with the hamlets, and are hit one glyph cell beyond their glyph (P4-05 F6).
- **V-3.** The dungeon line describes the dungeon at E (the record has no years), so it is shown at every year in which its place is drawn.
- **V-4.** The text reads `1 level` rather than the spec's `1 levels`.
- **V-5.** A pass battle's suffix reads ` at the pass into <region>`, the wording of the chronicle's `battle_at_pass`. No check world has a pass battlefield (`battlefields_at_pass = 0` in all three).
- **V-6.** A lair in the wild (origin 5) has no glyph. S3 checks its dungeon text through `HistoryState::dungeon_text`. A lair on a ruin shows its dungeon on the ruin's hover.
- **V-7.** The tomb and grave hover names the figure resting there. When none rests there, it names the figure of the origin event.

## Open

1. No check world has a dungeon inhabited by an awake horror (type 2), and none has a pass battlefield.
2. Cell links (`cell<i>`) centre the map but select nothing. Selecting a derived site in the browser waits for a site entry in the browser index.
