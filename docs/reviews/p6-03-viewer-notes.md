# P6-03 road network: viewer notes

Viewer engineer, 2026-12-12. Spec `docs/specs/p6-03-road-network.md`, part D of section 26 (section 18). Generator 0.45.0, schema 22. No change under `worldgen/`: the viewer needed no new accessor. It reads the `water` layer itself through `read_layer_values`, rather than through an accessor on `RoadIndex`.

## Built

- **Overlay.** `HistoryState` loads `RoadIndex::load` with the history, together with the `water` layer. For the shown year and options it runs worldgen's `draw_routes` at scale 1 over a sentinel buffer of colour (1, 2, 3), which no route colour uses (a `static_assert` checks this). The painted cells and their colours make up the overlay (signal `routes_changed`, separate from `markers_changed`). `LayerMapView::set_route_overlay` writes the overlay into the bytes its tiles show, so only changed tiles are uploaded.
  - The overlay applies to every view of the world. It scales with the zoom like the map and lies under every glyph.
  - `get_image()` stays the plain image, so the layer and composite pixel checks are unchanged. `get_shown_image()` returns the image with the routes.
  - The P6-02 screen-space links (`get_road_links`, `set_road_links`) are removed.
- **Boxes.** `Roads`, then `Trails`, `Sea routes` and `Old roads`, all on by default (worldgen's `MarkerOptions`, the "meanwhile" choices of Q-P6-03-2 and 3).
- **Key list.**
  - Four rows (`road`, `trail`, `sea route`, `old road`), each shown while its box is on.
  - The `road` icon is a cased line. A key row may now carry a second colour, which the icon uses as its ink.
- **Hover.** `HistoryState::route_text` uses the four forms and the precedence of section 18, with ` (and <n> more)`. A town's `, roads: <n>` is unchanged.
- **Checks.**
  - R0 is amended:
    - The overlay equals `draw_routes` computed from the check's own `RoadIndex` and water layer.
    - The map with its markers equals `markers-<E>.png`.
    - The core-cell hover names the road's towns and builder.
    - The Roads box removes every core and casing cell.
    - The road's `road_built` is in the group `roads`.
  - New checks R3, R4 and R5, with the options `--expect-trail`, `--expect-sea-route` and `--expect-old-road`.
  - M26: `image_with_markers` draws `HistoryState::draw_routes`, then `draw_markers`.
  - No check depends on route cells. They depend only on the rules of 17.4, on witnesses, and on equality with worldgen.
  - The P6-02 checks R1, R2, M25 and B22 are unchanged.
- **Scan witnesses.** `trail`, `sea_route_drawn`, `old_road`, `bridge` and `tier2`, all taken from the world report's `[routes]` section.

## Check worlds (512; scan of seeds 0 to 299)

| Seed | Role | New |
| --- | --- | --- |
| 90 | real world | R0, R3, R5 (`--expect-trail --expect-old-road`) |
| 272 | vassal and sea world | R0 (no sea route row at 0.45.0) |
| 161 | refuge, exile and sea-route world (was 55) | G2, O1, R4 (`--expect-sea-route`) |

Only 18 of the 300 seeds have a sea route row. Seed 272 has none. Seed 110 has all four of 272's witnesses and a sea route, but its landfall cites a closed harbour, so R1 would fail (P6-02 notes). Seed 161 is the only one that adds a sea route to the refuge and exile world's witnesses, so the check still uses three worlds.

## Results (`linux-gcc-release`)

| Entry | Result | Time |
| --- | --- | --- |
| `gdext-headless-check` | pass | 93 s |
| `gdext-terrain-check` | pass | 202 s |
| `gdext-terrain-tests` | pass | 52 s |
| `gdext-prop-room-check` | pass | 3 s |
| `gdext-vr-script-check` | pass | 0.4 s |

The 3D track needed no source change: nothing in `gdext/src/terrain/` used the removed API.

## Readings

- **V-1.** Section 18 places the routes "after the image and the mask". Here they are drawn into the cells, so the dimming mask lies over them, as it lies over the map. A route of a dimmed region dims with it. The order of glyphs over routes is as specified.
- **V-2.** The R5 hover and the R4 hover pick a cell that no road in force touches, since the precedence of section 18 gives a road first.
- **V-3.** R0's off test reads the hover separator `   |   road from`, because an old road's text `old road from` contains `road from`.

## Open

1. Harbours are still hidden under their towns (P6-02 notes, item 3; spec 27).
2. On a year change the map's tiles are diffed twice: once for the territory image and once for the overlay. Each pass is about 1 to 2 ms at 1024. Not measured with `--bench`.
