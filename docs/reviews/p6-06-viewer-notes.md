# P6-06 spellbooks: viewer notes

Viewer engineer, 2026-12-16. Spec `docs/specs/p6-06-spellbooks.md` section 12, generator 0.49.0, schema 26, on
branch `p6/06-viewer` from 29e16158 (the library part, integrated and audited). Nothing under `worldgen/` or
`tools/worldgen-cli/` changed; no golden moved.

## Built (all under `gdext/`)

- **Reading.** `HistoryState` loads `SpellbookIndex::load(reader, history, sites)` after the land marks
  (`spellbook_index()`, `spellbooks_error_code()`/`_message()`); a failure leaves everything else as it is. The words
  are `copy_place_word` and `copy_state_word` only.
- **Hover.** `books_text(site)`: `; books: <title> (<state word>)`, row id order, at most three, then ` and <k> more`.
  Appended to every site glyph's hover (in `describe_marker`, after `site_marker_text`: tower, library, guild house,
  temple, sanctum), to a single tomb's hover (`derived_site_text`, after the dungeon line) and to each notable tomb of a
  burial ground (`burial_ground_text`, after that tomb's dungeon line). `plundered_books_text(settlement)`: `; books:
  <title> (plundered from <site name>)`, appended last to a standing settlement's hover.
- **Browser.** `ViewerModel::book_lines(figure)`, the end of `get_figure_block`: per book of the figure, ascending id,
  `<title>, <year>: <n> copies` and per copy `  <place word> at <name> (<x>, <y>), <state word>[ from <site name>]`,
  the `<name> (<x>, <y>)` piece a `cell` link (the capital's cell, from `SiteIndex::settlement_cell`, for state 3).
  `get_event_detail` gives `copies` for a `book_written`; the screen prints `copies: <n>` after the `marked:` lines.
- **Checks** (`viewer_check_spellbooks.cpp`, option `--expect-plundered`; run with it, `--expect-dungeon` or a loaded
  history). The check opens the world itself (`load_history`, `SiteIndex`, `SpellbookIndex`) and builds its texts.
  - C0: every author's book and copy lines (text and link target) at the end of the figure's entry; `copies` in the
    detail of each `book_written`.
  - C1: the hover of the first written copy (place 1) whose tower or library has a glyph at E ends with that site's
    books line and names the copy; when no such tower stands at E, the first written copy in the last year its tower
    stands (`ended_year - 1`), with the books line of that year.
  - C2: the first tomb whose dungeon `goal_type` is 3: the hover holds `holds <title>` and, after it, `; books: ...
    <title> (entombed)`.
  - C3: the first plundered copy: its capital's hover ends with the capital's plundered-books line; reported without
    the option when the world has none.
  - Amended (the books line is now part of these hovers): the tower hovers of M11 and M24, the library hover of M12,
    the faith-site hovers of M16 and G2, the guild-house hover of K0 and the burial-ground hover of S1 append
    `books_text`. No other check changed.
- **Script.** `scan_check_worlds.sh` adds `book_tomb`, `book_guild`, `book_lore_temple`, `book_sanctum`,
  `book_remnant` (place 2 to 6) and `book_plundered` (state 3), from table `spellbook`.

## Readings

1. A copy is named in the hovers from the year of its row's event and of its book on (the event is the copy's reason:
   the writing, the death, the founding or chapter, the faith row, the sanctum's founding, or the sack), with its
   present state word; the browser lists every copy at every year. So a capital does not show a plundered copy before
   the sack.
2. `1 copy`, not `1 copies` (the spec writes `<n> copies`).
3. A site without a name in a copy line (a tomb, a derived site) is named by its settlement, else by its site word.
4. Copies at a site without a glyph at Y (an ended tower or temple, a left copy in a ruin) show only in the browser.
5. C1's "first written copy's tower or library" is the first whose site has a glyph at E: at seed 90 the first six
   written copies lie at ended towers.

## Check worlds (512)

Scan of the four check worlds and of seeds 0 to 149 (`~/.cache/the-unmapped/out/p6-06/viewer/scan-*.txt`). Of 150
seeds: `book_tomb` 141, `book_guild` 103, `book_lore_temple` 69, `book_sanctum` 13, `book_plundered` 12,
`book_remnant` 0. The present worlds held tomb (all), guild (90), lore temple and plundered (272), no sanctum and no
remnant. Seed 39 replaces seed 3 as the fourth history world (`blight and spellbooks world`): it has a blight's mark
(L1 unchanged) and a tomb, guild, lore-temple, sanctum and plundered copy; `headless_check.cmake` requires a sanctum
and a plundered copy in its `[spellbooks]`. No other world changed.

| World | C0 | C1 | C2 | C3 |
| --- | --- | --- | --- | --- |
| 90 (main) | 5 authors, 29 lines, 11 details | si53 at E | si62 | reported (none) |
| 272 (`--expect-plundered`) | 3 authors, 18 lines | si1 in 674 (no written copy's tower stands at E) | si86 | s11 from si40 |
| 161 | 1 author, 3 lines | si29 in 4700 | si139 | reported (none) |
| 39 (`--expect-plundered`) | 6 authors, 40 lines, 11 details | si52 at E | si99 | s27 from si18 |

Lines in `~/.cache/the-unmapped/out/p6-06/viewer/headless-C-lines.txt`.

## Timings (`linux-gcc-release`, another agent's suites running)

`gdext-headless-check` 121.6 s, `gdext-terrain-check` 535.9 s (timeout 900), `gdext-terrain-tests` 114.9 s,
`gdext-prop-room-check` 4.8 s, `gdext-vr-script-check` 0.5 s; all five passed. The extension targets (`unmapped_gdext`,
`unmapped_terrain3d`, `gdext-terrain-tests`, `gdext-trace`, `worldgen-cli`) built with no warning; the worldgen test
executables were not rebuilt here (untouched).

## Screenshots

`~/.cache/the-unmapped/out/p6-06/viewer/browser-caster-f41-seed39.png`: the entry of Rollelae the Learned (seed 39)
with `The Lay of the First Stars, 5006: 3 copies`, `written at Rollelae's White Tower (145, 147), left`, `lore temple
at Barn Deep (336, 225), plundered from The Moon-Glade of Allfaer`, `sanctum at The Secret Pit of Allfaer (359, 262),
kept`. `map-sanctum-seed39.png`: zoom 8 on that sanctum; the status line with the hover lies below the captured
window, as in P6-04a, so hover texts are quoted from the check lines, for example C2 at seed 90: `tomb of Ienond the
Learned of The Court of Fielill, died 700; dungeon: tomb, 2 levels, holds On Starlight and Shadow; books: On
Starlight and Shadow (entombed)`.

## Open

- No check world (and no seed of 0 to 149) holds a remnant copy (place 6); C0 would cover its line.
- A left copy at a ruin or an ended site has no hover (reading 4); the ruin's hover could list them if wanted.
- The 3D track has nothing to draw; it is told that `SpellbookIndex` exists.
