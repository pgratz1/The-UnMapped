# P6-04a dungeon prizes: viewer notes

Viewer engineer, 2026-12-14. Spec `docs/specs/p6-04a-dungeon-prizes.md` section 16, with the lead's rulings: den glyph
33 (not 32), checks S7, S8, S9 and M29 (P6-05 holds S5, S6 and M28), and S8 tests the tables' link 4 rows, not the
same-region lair rule. Generator 0.48.0, schema 25.

## Library part: already done

The generator engineer had built it: `GLYPH_DEN` 33 and `MARKER_DEN` (139, 90, 43) in `worldgen/inspect/markers.hpp`,
the den glyph in `markers.cpp`, `MarkerOptions::dens` (default true), and the dens drawn last by `draw_site_markers`
(`sites_draw.cpp`); `p4-04-markers.txt` was re-recorded with dens at integration. Nothing under `worldgen/` changed
here and no golden moved. `SiteIndex::derived(Y)` returns kinds 11 to 14 only, so the viewer adds the dens itself.

## Built (all under `gdext/` and `game/viewer/viewer.tscn`)

- **Entries.** `HistoryState::update_markers` appends the dens of Y (kind 16, `origin_year` <= Y) to the derived list
  while the option `dens` is on. Den ids are above every other derived id (reader check S1), so the list stays
  ascending and dens are drawn and hit above the other derived sites, as `draw_site_markers` draws them. Entry glyph
  `den`, fill `MARKER_DEN`; `marker_glyph_name` and `marker_glyph_key` know glyph 33.
- **Box and key.** `Dens` (`MarkDens`, after `Tombs and graves`, on by default), model option `dens`, key row `den`.
- **Hover.**
  - Den: `den[ of <tenant>] where <artifact> was <lost|cast out>, <year>` and its dungeon line (`HistoryState::den_text`).
    The artifact is the den's smallest artifact prize (the group's key); `cast out` when its origin event is
    `artifact_cast_out`.
  - Dungeon line (`dungeon_text`): `, beasts <plural>` and `, drawn <kind name>`; lesser goals `holds the <class> of
    <figure>`, `holds a <quality> <class>[ of <civilization>]`, `holds a cache of <cache word>, worth <worth>`;
    ` (carried off)` after a carried artifact, in `holds` too; then `; also <prize>, ...` for the other prizes in
    rank order, at most three, then ` and <k> more`.
  - Fallen temple: it has no glyph after it ends, so its dungeon line follows the hover of the artifact enshrined
    there (`fallen_temple_text`). A standing temple's hover already appended its dungeon line (P6-04).
- **Browser.** An artifact's entry: `lies in the den at (<x>, <y>)` or `carried to the lair of <monster> (<x>, <y>)`,
  the place a `cell` link. A figure's entry: `<class> lies in <site word> (<x>, <y>)` for each lesser item naming it.
  The event detail's `at: lair (<x>, <y>)` for link 4 needed no change (`site_place_text` already names kind 1 `lair`).
- **Checks** (`check_prizes` in `viewer_check.cpp`; options `--expect-den`, `--expect-carried`, `--expect-lesser`;
  also run with `--expect-dungeon` or a loaded history):
  - S7: the first den's entry, hover (built by the check from its own `SiteIndex`), the mouse over its glyph at zoom 8,
    and its key artifact's `lies in the den` line.
  - M29: the model's derived pixels with dens equal `draw_site_markers`; the Dens box removes and restores the den
    entries, key row and every `MARKER_DEN` pixel; `markers-<E>.png` shows a den's mouth and equals the map.
  - S8: a carried prize whose holding event has an `event_site` link 4 row to its lair: the lair's dungeon text names
    the artifact ` (carried off)` and ends the lair's place hover (a wild lair has no glyph; its text is checked
    alone), the holding event's `at: lair` line and the artifact's `carried to the lair of` line.
  - S9: a dungeon with an item goal and one with a cache goal, shown in their places' hovers (the Faded box is on
    during S9, since old ruins are drawn only with it); a figure's item line; a fallen temple's line (reported).
  - Amended: S0, `expected_marker_rows` and the key rows include the dens (S0 turns Dens off with the other two boxes);
    S3's dungeon text is now one function, `expected_dungeon_text`, with prizes, and S3 covers inhabitant types 6
    and 7; the artifact hover checks of M19 and M21 add `fallen_temple_text`.
- **Script.** `scan_check_worlds.sh` adds the witnesses `den`, `carried`, `tenant_beasts`, `tenant_drawn`,
  `fallen_temple`, `goal_item` and `goal_cache` (from the tables). `headless_check.cmake` requires a den in seed 90
  and accepts the eight counts of `dungeon_inhabitants` (its six-count pattern failed at efdb44b9 already).

## Check worlds (512): unchanged

The scan of seeds 0 to 299 found every witness in the current set: seed 90 a den (drawn tenant, cast out), an item
goal and cache goals; seed 161 two carried artifacts (seed 161 is one of 24 of 300 seeds with `carried`); seed 272
a beasts tenant and a fallen temple. Seed 90 runs S7, M29 and S9 (`--expect-den --expect-lesser`), seed 161 S8 and S9
(`--expect-carried --expect-lesser`), seed 272 all of them without expect options.

## Readings

1. A den's drawn tenant is named by the kind's `noun` (`den of a host of the restless dead`), since `monster_kind`
   has no plural and the report names a kind by its singular `name`; the dungeon line uses the `name` (`drawn Undead`).
2. The `; also` list joins with commas and ends ` and <k> more`, without a comma.
3. ` (carried off)` also follows a carried artifact that is the goal (`holds <artifact> (carried off)`), so S8 sees it
   whether or not the artifact is the goal.
4. A fallen temple's dungeon line goes on its enshrined artifact's hover, the one glyph at its place after it ends.
5. The lair's monster in `carried to the lair of` is the dungeon's monster inhabitant, else the site's monster.

## Crops

In `~/.cache/the-unmapped/out/p6-04a/viewer/crops/` (windowed under `xvfb-run`, zoom 8): `den-seed90-si294.png`,
`cache-seed90-si30.png` (the hidden sanctum), `carried-lair-seed161-si63.png` (the ruin of Zab-Keek, with the Faded
box on) and `markers-group-seed90.png` (the boxes with `Dens`, and the key with its `den` row). The status line with
the hover lies below the captured viewport, so the hover texts are quoted from the check's lines:

- den, seed 90 si294 at (259, 373): `den of a host of the restless dead where The Helm of Ninaelie was cast out,
  5526; dungeon: lair, 3 levels, drawn Undead, holds The Helm of Ninaelie; also The Helm of Thaevor`
- cache, seed 90 si30: `The Hidden Fane of Drisnok (sanctum of the hidden cult The Starward Circle of Drisnok), since
  4366; dungeon: cult sanctum, 2 levels, cult The Starward Circle of Drisnok, holds a cache of offerings, worth 150;
  also a rare relic`
- carried, seed 161 si63: `Zab-Keek, ruin of a village, ruined in 5572: The Dead of Barleywold drove the people
  from Zab-Keek and made it their lair; 959 escaped.; dungeon: fallen fortress, 3 levels, monster The Dead of
  Barleywold, holds The Axe of Maendcie (carried off); also Grozz's Hammer (carried off)`

## Open

- No witness in the check worlds of a den with a beasts tenant (seeds 129 and 151 have one).
- A wild lair still has no glyph, so a relic carried to it shows only in the browser and the event detail.
