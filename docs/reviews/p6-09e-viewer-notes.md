# P6-09e viewer notes: sides and choice in the 2D viewer

Viewer engineer, 2026-12-27, on `p6/09e-matter-sides` (generator 0.63.0, schema 38). Spec sections 17, 18.1 and 19.
Only `gdext/` and `game/` changed; no library code. It builds on `docs/reviews/p6-09b-viewer-notes.md`.

## 1. What is shown

Everything is read through `MatterIndex` (`HistoryState::load_matters`, unchanged) and worded through the
library's functions (`matter_object_phrase`, `matter_object_entity`, `matter_state_text`, `matter_want_text`,
`matter_seal_text` and the word functions), so W1 to W7 of spec 18.1 hold in the viewer as in the dossier.

**Hooks tab, the great matter's block** (`ViewerModel::get_matter_lines`; parts in this order):

| Part | Line |
| --- | --- |
| `title`, `state` | as 09b; the state word through `matter_state_text` (W5: `asleep`) |
| `actors` | one line; each `<name> (<role word>[, <stance word> <toward>[, opposed in this matter]][; side <n>])`, the actor and the `toward` as links |
| `uncommitted` | the realms and factions of no side and every advocate: `<name>[ ([advocate of ending <n>, ]wants to <phrase>)]`; `none` |
| `sides_head`, `side` | `sides:[ (two-sided)]`, then per side `<n>. <lead>[ with <co-leads>] — wants to <phrase>; voice: <figure \| none>; opens by standing with <opener> (<service>[: <object \| hook title>]) \| opens by winning over <figure> (...) \| cannot be joined; court: <place \| none>[; the dark party]`; lead, co-leads, voice, opener and court are links |
| `heard_head`, `heard` | `heard in:`, then per rumour row `<settlement> — <of the matter \| side <n>>, <source word>; points at <name>`, both links |
| `endings_head`, `ending` | `endings:`, then per ending `<n>. <phrase>[; to <gainer>][; <loser> loses][; sealed \| hidden \| loosed \| exposed]; favoured by <actors \| no one>`; an advocate reads `<name> (advocate)` |
| `places` | as 09b with `, side <n>` after the place word |
| `keys` | `<thing> at <place>[ ([held by <realm>][; ]<reason word>[ <name>])]` with W4 (`in the keeping of`) |
| `dungeons` | as 09b |
| `crosses_head`, `cross` | `crosses:`, then one line per matter it has a link with: `<title>: <link word> <name>, <name>; <link word> ...` in row order (a run of one tie shares its word); the title is the link that opens that lesser matter |

**Lesser matters** stay one folded line each; an opened one shows the same parts except the keys and the great
dungeons (state, actors, uncommitted, sides, heard in, endings, places, crosses), indented.

**Map**, `Great matter` box (key G): the 09b rings are kept; each settlement of a rumour row of matter 1 gets a pale
circle (`LayerMapView::set_matter_rumours`, 1.5 cells, at least 5 px). **Hovers at E**: a place's part reads
`; great matter: <place word>, side <n> (<lead>[ with <co-leads>])` when the place is a side's court or the place
of an actor on a side; a rumour settlement's hover gains `; great matter: heard here (<of the matter | side <n>>,
<source word>)` (`; lesser matter <rank>: heard here (...)` for a lesser one).

**Entries.** An actor's tail line: `great matter: <role word> in <title>[; <stance word> <toward>[, opposed in
this matter]][; leads side <n> | ; side <n> | ; uncommitted][; wants to <phrase>][; advocate of ending <n>]`
(a voice is an actor of role 10, so a figure that speaks for a side says so). A settlement's entry gains
`heard here: <title> (<of the matter | side <n>: <lead>>)` per row of `MatterIndex::heard_in`.

## 2. Readings and departures from spec 19

1. **Advocates** are no stored flag: the viewer marks an actor of side 0 whose `ending` is an ending of side 0
   (the stored form of 10.3).
2. **A borrowed voice** cannot be told from the rows alone and is not marked in the block. The check's
   `--expect-borrowed-voice` tests "a side opened by a faction whose voice is the ruler of a realm at E".
3. **`opposed in this matter`** (L-E9): the test of 9.4 over two stored sides is private to the dossier
   (`matter_report.cpp`), so `HistoryState::matter_sides_opposed` repeats it with `derive::matter_opposed`.
   A public function in `matter_index.hpp` would remove the copy (for P6-10).
4. **The rumour hover part** starts with the rank text (`; great matter: heard here`) and not with `heard here:`,
   so that the older checks that cut a hover at the matter parts need no change.
5. `uncommitted`, `, side <n>` on places, the `crosses:` group for the great matter and the hover's side are
   additions the lead's brief asked for beyond spec 19. The spec's `<lead> — <want word> <object>` is printed
   `<lead> — wants to <phrase>`, the dossier's words.
6. Names: a structure (type 24) is named by its owner site, a lesser item and a copy as the 09b keys, an event
   `event <id>` (`HistoryState::matter_entity_name`).

## 3. Checks (`viewer_check_matter.*`)

The check builds every expected line of the block from its own `MatterIndex` (`load_matter_index`) and the
library's word functions and compares text and link targets line by line, folded and with every lesser matter
opened; every link must be followable.

- **GM-V0** the block (title, state, actors, uncommitted, places, keys, dungeons, lesser lines), `%HookList`
  shows it above the hooks, the lesser blocks open and fold, the hook tags. **GM-V1 to GM-V3** as 09b.
- **GM-V4** the side lines equal the stored sides (all matters), lead names against the record, voices have entries.
- **GM-V5** the ending lines with every favouring actor, advocates marked.
- **GM-V6** `--expect-sides <n>`, `--expect-two-sided`, `--expect-dark-side`, `--expect-merged-side`,
  `--expect-borrowed-voice`, `--expect-advocate`; a `(reported)` line on every world.
- **GM-V7** the `heard in:` lines; every rumour settlement stands at E, its entry holds its `heard here:` lines and
  its hover the part; key G draws one circle per rumour settlement of matter 1, none with the box off or before E;
  each sided place's hover names its side.
- **GM-V8** the `crosses:` lines equal `matter_link`; every key has a reason; the entry of every actor of every
  matter (god, realm, figure, faction, monster) holds its full tail line.

`--expect-lesser-matter <key>` stays.

## 4. Check worlds

Kinds at 0.63.0 (none of the nine re-picked; the expectations in `headless_check.cmake` were moved):

| World | Seed, size | Great matter | Lesser matters | GM-V6 (reported) |
| --- | --- | --- | --- | --- |
| real, `loaded` | 415, 512 | fallen_realm | last_refuge, old_enmity, scourge | see the log |
| library, depths, pantheon | 90, 512 | horror_sealed | old_enmity, dark_relic, scourge | |
| vassal and sea | 388, 512 | old_enmity | scourge | |
| refuge, exile, sea route | 401, 512 | last_refuge | old_enmity, fallen_realm, scourge | |
| blight and spellbooks | 53, 512 | old_enmity | horror_sealed, scourge | |
| ferry (ferry data root) | 251, 512 | last_refuge | hidden_faith, old_enmity, scourge | |
| ruin books | 283, 512 | horror_awake | last_refuge, scourge | |
| lake serpent | 322, 512 | old_enmity | realm_besieged, hidden_faith, scourge | |
| moved monster | 213, 512 | scourge | none | |
| **sides 21** (new) | 21, 1024 | horror_sealed | hidden_faith, scourge | 3 sides, two-sided, dark party, merged side (asserted) |
| **sides 183** (new) | 183, 1024 | hidden_faith | fallen_realm, old_enmity, scourge | 2 sides, merged side (asserted) |
| **sides 42** (new) | 42, 1024 | fallen_realm | old_enmity, hidden_faith, scourge | 2 sides, borrowed voice (asserted) |
| **sides 14** (new) | 14, 1024 | old_enmity | scourge | 2 sides, advocate (asserted) |
| **sides 87** (new) | 87, 1024 | last_refuge | fallen_realm, scourge, horror_sealed | 2 sides (W2 wording) |

The five new worlds are at the reference size, where the calibration named them; their dossiers equal those of
`r2b/worlds/`. Each takes about 12 s to generate and the entry went from 113 s to 180 s. Among the nine older
worlds the log reports great matters of 2 to 4 sides, two with a dark party and two with an advocate.

## 5. Results (`linux-gcc-release`, GDEXT and TERRAIN3D on; tree `~/.cache/the-unmapped/build/p6-09e/linux-gcc-release-gdext`)

Four rounds (one failed to compile on a shadowed name; the checks passed on their first run). Log of the last,
on the committed code: `~/.cache/the-unmapped/out/p6-09e/viewer/round4/ctest.log`.

- `gdext-headless-check` passed (180 s, sixteen viewer runs, 169 GM lines, none failed).
- `gdext-terrain-check` passed (941 s). **T143 unchanged**: `2e5f49469241b5d0 0dec45899d6fae57 8adc8ca5fadcb727`.
- `gdext-terrain-tests` passed (94 s), `gdext-prop-room-check` and `gdext-vr-script-check` passed.
- Seed 21: GM-V0 317 links checked; GM-V7 4 rumour rows, 9 settlements over all matters, 3 circles, 4 sided
  places; GM-V8 27 links, 6 of 6 keys with a reason, 21 actors' entries.

Not run: the debug presets, Windows, CI. The new code follows the MSVC rules but was compiled with GCC only.

## 6. Images (Xvfb, seed 21 at 1024, year 6000)

- `~/.cache/the-unmapped/out/p6-09e/viewer/seed21-hooks-tab-great-matter-sides.png`: the block down to the first
  rumour lines (three sides, one merged, one dark); the rest is below the fold of the pane.
- `~/.cache/the-unmapped/out/p6-09e/viewer/seed21-map-great-matter-rumours.png`: the box on at zoom 4, the rings
  and the pale circles at Hammkhan, Elethildell and Neeslit Hole, the heart's hover.

## 7. Not done

- The scan witnesses of spec 19 (`side_dark`, `matter_two_sided`, ...) were not added to `scan_check_worlds.sh`;
  GM-V6's reported line gives the same facts per check world.
- A borrowed voice is not marked in the block (reading 2); `matter_sides_opposed` is a copy (reading 3).
- The block is long (about 40 wrapped lines for seed 21) and is not folded by group; the matters are still not
  browser entities, the tail's title is plain text and the lesser blocks show no events or hooks.
- The pale circles are faint on light territory colours at low zoom; a legend row for ring and circle is missing.
- No witness among the check worlds for a side that cannot be joined (opener 0), a figure opener, `matter_floor`
  or an event object.
- For the 3D track: `MatterIndex` grew (sides, endings, rumours, links, `heard_in`); nothing to draw, no terrain
  code changed.
