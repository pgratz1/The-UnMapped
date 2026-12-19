# P6-07 viewer notes: quest hooks and chronicles

Viewer part of spec P6-07 section 14, on generator 0.51.0. No library code changed.

## What is built

- `HistoryState` loads `HookIndex` after the routes (`history_state_hooks.cpp`). When the road index was not loaded it loads its own for the call, since the index keeps no pointer to it.
- **Hooks tab**: the sixth tab of the Browser's entity tabs. Key **H** (free in the viewer; only the 3D preview uses it) or `--tab hooks`. A header `N quest hooks at the end of history (E)`, then each template's title with its count, then one indented, wrapping line per hook: `<giver> -> <target>[ at <place>] (<year>)[ [floor]]` (`ViewerModel::get_hook_lines`, `viewer_model_hooks.cpp`).
- **Entry lines**:
  - A faction ends with `roll of battles: n battle(s), <place>, <state>` and `hooks:` with its hook lines.
  - A civilization ends with `annals: <place> (x, y), <state>`.
  - These come from `get_faction_tail` and `get_civilization_tail`, so the B4 block check is unchanged.
- **Hovers, at E only**: `; hooks: <titles>` and `; chronicles: <kind> of <subject> (<state>)` on sites, derived sites, burial grounds, standing settlements and ruins.
- **Checks** Q0 to Q4 (`viewer_check_hooks.*`, `--expect-hook <key>`). The scan script prints `hook_<key>`, `chronicle_left`, `chronicle_plundered` and `chronicle_carried`. Each check world has its `--expect-hook` list in `headless_check.cmake`.

## Readings

- **Links**:
  - A giver or target selects its entity, and a site selects its place.
  - A monster, race, road, chronicle or derived site has no browser entry, so it is a cell link to the hook's cell.
  - A place is always a cell link.
  - Following a link keeps the Hooks tab in front.
- **Text**:
  - ` at <place>` is dropped when the target is the place.
  - A site without a name reads `<site word> of <town>`, or `<site word> (x, y)` when it has no town.
  - A chronicle is named `<kind word> of <subject>` (`annals of The Beetkink Horde`).
  - A roll with one battle reads `1 battle`.
- **Hovers**:
  - Hovers list distinct titles, at most three, then ` and <k> more`.
  - The quest text shows only at the end of history, because hooks describe the present.
- **Which hooks belong to a settlement**: hooks placed at the settlement with no site, hooks whose target is the settlement, hooks with a settlement parameter equal to it, and hooks at its derived ruin site (kind 15) or its kind-1 site.
- Annals left in a ruin sit at the derived ruin site. For that reason the ruin hover shows them, and Q3 falls back to a ruin when no glyph site holds a left chronicle.

## Deviations and limits

- No check world has `regalia_held`, `dark_blade_rest` or `heir_in_exile`. The four worlds were kept.
- With six tabs the tab bar scrolls, so `Civilizations` hides behind the arrows while Hooks is in front.
- The existing checks M7, O0, O2, S0, S7, the prize and book checks, B14 and B17 now expect the quest suffix or six tabs.

## Busy worlds

- The busiest default 1024 world among seeds 1 to 7 has 35 hooks (seed 5).
- Seed 5 at 2048 has 60 hooks under 17 headings. There Q0 passes with 162 links checked and a fill time of 0 ms, and Q1 to Q4 pass.
- The check worlds have 40, 32, 27 and 31 hooks. On linux-gcc-release `gdext-headless-check` passed in 203 s and `gdext-terrain-check` in 715 s (timeout 900).

## Pictures

- `p6-07-viewer-hooks-s90.png`: the Hooks tab on seed 90 at 512.
- `p6-07-viewer-hooks-1024.png`: the Hooks tab on seed 5 at 1024.
- `p6-07-viewer-hover.png`: a ruin with a dungeon, two hooks and the annals left there.

## How to run

```
"$GODOT" --path "$B/game" -- <world.db> --tab hooks
"$GODOT" --path "$B/game" -- <world.db> --check --expect-hook prize_talk
ctest --test-dir "$B" -R '^gdext-headless-check$' -V
```
