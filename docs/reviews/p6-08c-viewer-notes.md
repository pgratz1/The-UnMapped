# P6-08c viewer notes (with the drawing polish P6-08d)

Drawing and viewer only (spec `docs/specs/p6-08b-richer-race-kits.md` r4, sections 8.1, 8.2, 8.5 [D], 11, 16 and 20
[C] and [D]; lead ruling L-C6). Generator 0.56.0, schema 32: no world byte, table or tuning changed
(`tools/ci/world-hashes.sh expect linux-gcc-release` gives 23 ok on the extension tree).

## What is drawn, and how

The one colour table stays in `worldgen/include/worldgen/inspect/plan_index.hpp`; `render --plan`
(`worldgen/src/inspect/plans_draw.cpp`) and the viewer (`gdext/src/viewer/plan_shapes.cpp`) draw the same parts in the
same order: footprint, surface, districts, terraces, lot rows, streets (arcs with a casing), bridges, walls, gates,
towers, plots (the governing plots last), tunnels and galleries, trunk rings, quays and landings, then the veil rings
and the ruin mark. All library drawing is integer.

| Thing | Drawing |
| --- | --- |
| governing house (31), great building (30), seat (11), old seat (27) | filled in their use colour and edged 2 px in `PLAN_GOVERNING_EDGE` (30, 20, 15), drawn after every other plot: the plots a reader finds first (`plan_governing_plot`) |
| local guild hall (32) | `PLAN_PLOT_GUILD_HALL`, hatched (dark diagonal every 4 px) in `render --plan` so that it stands apart from the market, guild house and shops, which are all ochres; plain fill in the viewer |
| shop row (12, width 1) | a lot row with a 2 px `PLAN_SHOP` outline and a 2 m `PLAN_SHOP` stripe along its front edge (points 0 to 1, the street side); below ground its dashed outline is `PLAN_SHOP` |
| wall and gate towers (15) | filled `PLAN_TOWER` (half strength from decay 3); a gate tower (use 2) edged 1 px in the gate colour |
| goblin arcs (5, use 7) | as a street, over a casing 2 m wider in `PLAN_WALL` at half the street strength |
| galleries (11, use 3), hall tunnels and loops | thin dashed centre lines, 1 px (scale 1 and 2) or 2 px (scale 3 and up) in `render --plan`, 2 screen pixels in the viewer, pattern (i div 3) mod 2 = 0 |
| halls below (below plots) | a light tint of their use colour (`plan_below_tint`: (use + 3 x `PLAN_BELOW_TONE`) div 4 at 8/16) under a 2 px dashed outline in the use colour |
| below lot rows (rows of halls) | `PLAN_BELOW_TONE` (235, 230, 245) at 8/16 under a 1 px dashed outline, dividers dashed |
| below district (6) | `PLAN_BELOW_TONE` at 3/16 under its dashed outline |
| elven terraces (13) | dash 6 on 2, 1 or 2 px by scale, `PLAN_TERRACE` darkened to (60, 85, 40) (the spec's (110, 130, 80) vanished on grass) |
| faerie trunks (14) | a disc of the trunk's width at each point, `PLAN_TRUNK` |
| veil (P6-08c 11) | two rings at the veil and welcome distances outside the footprint (each footprint vertex moved away from C, `plan_veil_ring`): `PLAN_VEIL` solid, `PLAN_VEIL_WELCOME` dashed; `render --plan --no-veil`, the viewer's `Veil` box |
| ruin mark (8.5 (b)) | a cross at C in `plan_ruin_colour` of the ending; arms 6 x max(1, scale div 2) px and lines of radius max(1, scale div 2) in `render --plan` (the spec's fixed 6 px vanished at scale 4); 6 screen px arms, 2 px lines in the viewer (`PlanShape::Kind::mark`) |
| ruins of decay 1 and 2 | the 8.5 (a) table in `plan_decay_style`: fresh fills 8/16, plots 10/16 with an outline, streets 10/16; weathered fills 4/16, plots 6/16 with an outline, dotted streets at 10/16 |

**Legend panel** (8.5 (d), `render_plan_picture`, `plan_panel_rows`, `plan_font_5x7`): the rows of `plan_legend()`
whose thing occurs in the plan (river and road when drawn), then one `<race> quarter` row per district race, then
`veil <m> m` and `welcome <m> m` for a veiled plan and `<ending> ruin` for a ruin. Swatches: filled box, 2 px line,
below box (light tone, outlined), ring, hatched box, cross. `--no-legend` omits it.

**Hover** (`ViewerModel::describe_plans`): `; lots below: <n> (<race>)`, `; shops: <n> (<race>)`, `; shops below:`,
`; tower`, `; trunks: <points>`, `; gallery`, `; arc`, `; <use word>: <site name>` for 24 to 26 and 28, `; old seat:
<civilization>`, `; chapter house: <faction>`, `; <great word>` (30), `; <governing word>` (31), `; guild hall` (32);
`plan_text` supplies the counts, the veil and `, hill dwarf hold` / `, mountain dwarf hold`. Before this change the
hover looked up every plot's ref as a site, so an old seat, a chapter house, a great building, a governing house and a
guild hall were named after an unrelated site.

**Key list**: after `below` the rows `arc`, `gallery`, `lots below`, `terrace`, `trunk`, `tower`, `shop row`; after
`wayshrine` the plot rows `shrine` to `great building`, `governing house`, `guild hall`.

**Veil box**: `MarkVeil` in `game/viewer/viewer.tscn` (after `Plans`), model option `veil`, default on;
`LayerMapView::set_plan_veil_shown`.

## Checks

New headless checks (`gdext/src/viewer/viewer_check_plans.cpp`, `check_plans_p608c`), on seed 90 at 512 with
`--expect-veil --expect-below-lots --expect-great --expect-governed --expect-dwarf-forms`:

| Check | What | Seed 90 |
| --- | --- | --- |
| U6 (amended) | below plots: a tint of at most 8/16 and a dashed outline | 33 plots, 30 tints, 233 dashes |
| U8 | a veiled plan's hover `, veiled N m`, `PlanIndex::veil` agrees, two veil shapes | p49, 20 m |
| U9 | `, n lots (m below)`, a below row's `; lots below:` or `; shops below:`, no strong fill, dashed outline | p32 |
| U10 | a standing city's seat, old seat or great building named by its word | p40 `great hall` |
| U11 | `, t trunks` | p41, 13 |
| U12 | a street at decay 1 has strength 10/16 (`plan_part_shapes`) | p1 |
| U13 | every ruin has one ruin mark at C in its ending's colour | 30 of 30 |
| U14 | tunnel and gallery shapes are 2 px at zoom 12 and 48 | 687 of 687 |
| U15 | a governed town: governing word, `, g guild halls`, `, n shops`, `; shops:` | p29 `boss's den` |
| U16 | `, hill dwarf ` and `, mountain dwarf ` agree with `form` | p43, p32 |

The key's plot row for use 24 reads `shrine plot` in the viewer: the library's `shrine` collided with the Shrines
box's marker row, so M16 (which removes `shrine` with that box) failed with plans on. The library legend keeps
`shrine` (spec 8.2).

Scan witnesses (`gdext/scripts/scan_check_worlds.sh`): `veiled`, `gate_only`, `trunk_ring`, `below_lots`,
`great_building`, `chapter_house`, `mine_head`, `tower`, `terrace`, `old_seat`, `arc`, `governing_house`,
`guild_hall`, `shop_row`, `hill_hold`, `mountain_hold`. Seed 90 holds all but `old_seat` (U10 takes a seat or a great
building as well), so the check worlds stay 90, 272, 161 and 39 at 512 with the ferry (251) and ruin-books (87) worlds.

Runs on `linux-gcc-release` with the extension and Terrain3D (`~/.cache/the-unmapped/build/p6-08c-gdext/`), on a
loaded machine (load average about 8):

| Run | Result | Time |
| --- | --- | --- |
| `gdext-headless-check` | pass | 113 s (90 s before the M16 fix) |
| `gdext-terrain-check` | pass | 476 s (with the other two at `-j 2`) |
| `gdext-terrain-tests` | pass | 101 s |
| `ctest -R 'plans|markers|partition' -LE slow` | 21 of 21 | 303 s |
| `world-hashes.sh generate` and `expect linux-gcc-release` | 23 ok | 288 s |
| determinism lint | 0 findings | |

## Pictures

`render --plan --scale 4` (with the legend panel) of worlds made by the built CLI at 1024, in
`~/.cache/the-unmapped/out/p6-08c/viewer/png/` (round 4; rounds 1 to 3 beside it): seed 0 settlements 1 (elf town:
terraces, shop rows), 10 (goblin town: arcs, lots, guild hall hatched), 14 (goblin city: arcs, great building,
governing house), 30, 31 (hill dwarf hold), 32, 60 (human city: wall and gate towers, shop rows, governing edge), 62
(dwarf hold: court above, tinted halls along dashed galleries), 66 and 83 (faerie towns: trunk rings, towers), 68
(human city), 79 (orc city: grid, great building); seed 7 settlements 20, 25 (mountain hold), 26; ruins s7-9 (decay
1, sacked), s0-39 (decay 2, plague), s0-49 (decay 3, sacked), s0-12 (decay 4, overrun); s0-44 (veiled faerie
village, both rings); and `s0-map-plans-crop.png` (`render --composite map --plans --scale 4`, 400 px around
settlement 14).

`render --composite map --plans` drew every footprint outline with the map's cell width as the row stride, so at a
scale above 1 the outlines landed in the top-left corner of the image (fixed in `draw_plan_outlines`, whose width and
height are now the map's in cells like `draw_land_marks`; no test pinned its pixels).

## What still looks weak

- Terraces read only at scale 3 and up and then faintly; the terrace is a line on a light green fill.
- Ruins of decay 3 and 4 still draw their gates in full yellow; the walls fade, the gates do not.
- A hill or mountain hold looks like any dwarf hold in a picture; the form is only in the hover and the report.
- Civic plots (17 to 23) and the plain hall share ochres and browns; the legend tells them apart only by a small swatch.
- The legend panel at scale 1 and 2 uses the 5x7 font unscaled, which is small in a large picture.
- In the viewer the guild hall is a plain fill (the library hatches it); the viewer has no hatch shape.
- The composite map at scale 4 shows only footprint outlines (spec 21), so a newcomer cannot tell towns apart there.

## As built, for spec sections 8 and 20

For section 8 (drawing):

1. Tunnels and galleries are dashed strokes 1 px (scale 1 and 2) or 2 px (from scale 3) wide in `render --plan`, 2
   screen pixels in the viewer, not discs of radius 1 (8.5 (c)).
2. Below plots are a tint of their use colour (`plan_below_tint`, 8/16) under a 2 px dashed outline in the use colour;
   below lot rows and the below district use `PLAN_BELOW_TONE` (235, 230, 245) at 8/16 and 3/16. U6 now accepts a
   fill of at most `PLAN_BELOW_FILL16`/16 and a dashed outline.
3. Governing plots (11, 27, 30, 31) are drawn after every other plot with a 2 px `PLAN_GOVERNING_EDGE`.
4. Arcs have a casing 2 m wider in `PLAN_WALL` at half the street strength.
5. Shop rows have a 2 m `PLAN_SHOP` stripe along their front edge besides the 2 px outline.
6. `PLAN_TERRACE` is (60, 85, 40), not (110, 130, 80).
7. The guild hall is hatched in `render --plan` and its legend swatch.
8. The ruin mark grows with the scale (arms 6 x max(1, S div 2), radius max(1, S div 2)).
9. The legend panel's font is doubled from scale 3; the panel goes to a strip on the right when it would be wider than
   half the picture, taller than it, or cover the footprint's box. It adds the veil rows and an `<ending> ruin` row.
   `render --plan` gains `--no-legend` and `--no-veil`; the CLI refuses both without `--plan`.
10. The decay table of 8.5 (a) is in `plan_decay_style`; `derive_plans_p608b_test.cpp`'s 8.3 case was changed to
    those rows, taken from the spec, not from the C++ output. `cli_plans_test.cpp` and `cli_plans_p608b_test.cpp` pass
    `--no-legend` where they check that the picture is the square plan box.
11. `draw_plan_outlines` takes the map size in cells (the stride fix above).

For section 20 (viewer): the hover texts as listed above; the `Veil` box; U6 amended as in item 2; U8 to U16 on seed
90 at 512 (flags `--expect-veil --expect-below-lots --expect-great --expect-governed --expect-dwarf-forms`), U11, U13
and U14 required only when the world holds a witness; the scan witnesses of `scan_check_worlds.sh`; no check world
added or changed (90, 272, 161, 39 and the ferry and ruin-books worlds).

## The sliver rule (spec r5 10.16; integration notes 12.6)

Drawing and viewer only; no world byte moves (`world-hashes.sh expect linux-gcc-release`: 23 ok).

| Thing | Drawing (`render --plan` and the viewer alike) |
| --- | --- |
| link street (kind 5, use 8) | a road leading in, P6-03's road style at street width: a core in `PLAN_LINK_CORE` (250, 236, 196) over a casing 2 m wider in `PLAN_LINK_CASE` (58, 34, 16); drawn also in ruins (street16, or dotted at 8/16 where the streets are gone). Legend row `link` with a cased swatch; key row `link`; hover `; link` |
| link bridge (kind 6, use 8) | the same core over `PLAN_LINK_BRIDGE_CASE` (24, 20, 18), as P6-03 draws a road's bridge |
| moved plan (sliver 1 to 4) | marker unchanged at the anchor. `plan_box` now holds the anchor: when the anchor lies beyond max r_k from C, the box is the smallest square, centred on the union, holding C +- (max r_k + 48) and the anchor +- 48 (unmoved plans keep their box). Hover from `plan_text` (`, moved <d> m`); a cell near the link outside the footprint, the marker cell included, reads `; plan: <plan text>; link` |
| steep plan (sliver 2) | three contour rings (`plan_steep_rings`: the footprint drawn toward C at 1/4, 2/4, 3/4), thin dashed `PLAN_STEEP` (230, 205, 135) at 12/16 (faint on light ground) over the footprint fill, under districts; legend row `steep ground` |
| hill / mountain dwarf hold (item 4) | the footprint edged 2 px at 14/16 in `PLAN_HOLD_HILL` (95, 130, 50) or `PLAN_HOLD_MOUNTAIN` (75, 85, 135) (`plan_hold_colour`); legend rows `hill hold`, `mountain hold` |
| local guild hall in the viewer (item 4) | now hatched as in `render --plan`: diagonal 1 px lines every 2 m at 8/16, clipped to the plot |

A library fix on the way: `PlanIndex::at_cell` pre-filtered plans by a reach around the anchor, so a moved plan (seed 90's p40, moved 160 m) was never found by a hover inside its footprint and check U10 failed. The filter now measures from C. The check's `hover_holds` searches around C as well as the anchor.

Checks: U16 also wants the form's footprint edge; new U17 (`--expect-link`, on seed 90, which holds two moved plans with a link, so no check world was added): a moved plan's marker cell names `, moved <d> m` and `; link`, the link is drawn cased with the right widths and colours, and `plan_box` frames the anchor; a steep plan, when there is one, draws its rings (seed 272: p61, 105 dashes). Scan witnesses `link` and `steep_plan`.

Runs (`linux-gcc-release` with the extension and Terrain3D, loaded machine): `ctest -R 'gdext-|plans|markers|partition' -LE slow -j 3` 26 of 26 in 507 s (headless check 96 s, terrain check 408 s); lint 0 findings; `world-hashes.sh expect` 23 ok.

Pictures: `~/.cache/the-unmapped/out/p6-08c/viewer2/png/s<seed>-<settlement>.png` at scale 4 (the eight plans of 12.4).

Weak points: the square box of a far-moved plan is mostly empty map (40/67: 1272 px for a 79 m plan); the legend panel may cover the link's outer end (32/123); the steep rings are concentric about C and say nothing of which way the ground falls; no check world holds a link bridge.

- Critic F2 (link reads as a glitch): the link street is now drawn like the traced road outside a plan, 4 m (`PLAN_LINK_WIDTH_M`) in `PLAN_ROAD` brown with small dark dashes along its middle (`PLAN_LINK_DASH`, 1 m, 2 on 6 off); in a ruin it is dotted with no dashes; a link bridge keeps a dark casing 2 m wider. Same in `render --plan`, its legend swatch and the viewer.
- U17 now wants the link's core at road width and either its dashes or, in a ruin, several dotted core runs; it passes on the check worlds, and `world-hashes.sh expect` holds every case (no world byte moved).
