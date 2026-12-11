# P6-02 roads, passes and the sea: viewer notes

Viewer engineer, 2026-12-11. Spec `docs/specs/p6-02-roads-passes-sea.md` r2, part D of section 21 (14.4). Generator 0.44.0. No change under `worldgen/`.

## Built

- **Markers group.** Two boxes in `game/viewer/viewer.tscn`: `Harbours` (`MarkerOptions::harbours`, follows `Sites`) and `Roads` (`MarkerOptions::roads`). Model option names `harbours` and `roads`.
- **Harbours.** Glyph 27 `harbour` in fill `MARKER_HARBOUR` at the quay cell. It is in draw layer 0 and listed after the other layer-0 sites, so it draws just above mines and below settlements, the order `draw_markers` uses.
- **Links.** `ViewerModel::get_road_links()` is handed to `LayerMapView::set_road_links`. The view draws the links after the image and the mask and under every glyph, from cell centre to cell centre: roads solid, sea routes dashed.
- **Key list.** New rows `harbour`, `road` and `sea route`. The two line icons are glyphs that `get_marker_glyph` builds.
- **Hover.**
  - A harbour: `<name> (harbour of <realm>), since <year>`.
  - A town: `, roads: <n>`, after its orders.
  - A cell within one cell of a link: `road from A to B (<motive>), built by <realm>[ with <realm>], since <year>`, or the sea-route form.
- **Browser.** The group `roads` comes from worldgen's list; no viewer code was needed.
- **Checks.**
  - The check draws `draw_road_links` before `draw_markers`, as the CLI does. Every `markers-<Y>.png` comparison (M6 and the others) therefore covers the links and passes.
  - New checks R0, R1, R2, M25 and B22 (`check_roads` in `viewer_check.cpp`), with the options `--expect-roads`, `--expect-landfall` and `--expect-pass-improved`.
  - B13, B17 and B20 now expect 13 groups, with `roads` last.
- **Scan script.** New witnesses `road`, `landfall`, `pass_improved`, `sea_route` and `harbour`.

## Check worlds (512; scan of seeds 0 to 199)

| Seed | Role | Witnesses |
| --- | --- | --- |
| 90 | real world | every earlier real-world check, plus M13 to M18, B16, G0, B18, O4, R0, R2 |
| 128 | vassal and sea world | V0, V1, G1, R1, M25; its `markers-<E>.png` is rendered |
| 55 | refuge and exile world | G2, O1 |

These are three history worlds, as before. Every one of the 200 seeds was scanned. Only 11 have a landfall and 20 a harbour open at E. None combines those with the real-world requirements, or a landfall with a refuge and an exile.

## Results

All five gdext entries pass on `linux-gcc-release`:

| Entry | Time |
| --- | --- |
| headless check | 96 to 104 s |
| terrain check | 405 s |
| terrain tests | 111 s |
| prop room | 7 s |
| VR script | 4 s |

`gdext-terrain-check` stays on seed 43. Its T91 peace cell measures 0.7% of 3,901 trees, against a bound of 3%.

## Open (library side, for the lead)

1. **Kind 143 names only one region.** The sentence renders `{region}` as the first region only, as in "widened the way over the pass between East Downs". R2 therefore requires both regions as links of the detail and at least one in the sentence, and prints an info line.
2. **Kind 142 can print a doubled comma.** With a partner and a `works` clause it reads "..., with the Glisslee Court,, cutting a way ...". With a partner and no works it ends "with the Gnuz Mob,."
3. **Harbours are hidden under their towns.** A harbour draws below settlements (spec 14.4), and its quay lies within its town's glyph. On seed 128 at E, harbour si5 shows none of its fill, in the CLI and the viewer alike. M25 prints an info line. Consider drawing harbours above settlements, or at an offset.
4. **Harbour founded in year 1.** On seed 128, harbour si1 reads "since 1", while its landfall comes in 1150. This may be correct, but is worth a look.
