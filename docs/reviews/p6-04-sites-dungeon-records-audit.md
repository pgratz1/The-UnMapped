# P6-04 sites and dungeon records: determinism audit

Change: `git diff 71898025..HEAD -- worldgen/src worldgen/include tools/worldgen-cli` on `p6/04-sites-dungeons`
(head efd2775f), production code only (29 files: `worldgen/src/derive/sites.cpp`, `sites_place.cpp`,
`sites_dungeon.cpp`, `site_checks.cpp`, `sites_internal.hpp`; `worldgen/include/worldgen/derive/sites.hpp`,
`stages/sites.hpp`; `src/inspect/site_index.cpp`, `sites_report.cpp`, `sites_draw.cpp`, the glyphs in `markers.cpp`;
the writer, reader, schema, pipeline and stage-context additions; `tools/worldgen-cli/cli.cpp`). Spec
`docs/specs/p6-04-sites-dungeon-records.md` sections 2 to 8, 11, 12, 13 to 16, 20 and 22. Generator 0.46.0, schema 23
(tables `derived_site`, `site_layout`, `dungeon`, `event_site`), world report v5, 164 streams.

**Verdict: pass with advisories.** No blocking finding. Four advisories.

## Blocking findings

None.

## Advisories

**A1. `SitesInput::end_year` has two sources (unused today).** The stage sets it from
`context.history_params().span` (`worldgen/src/derive/sites.cpp:596`), the reader path `sites_input_of` from
`history.tables.end_year` (`sites.cpp:546`). No rule of 5 to 8 reads it ("alive at E" is `monster.status`), so no
byte depends on it. If a later stage or a follow-up reads E through it, the generator and the reader checks could
disagree on a world whose history does not end at `span` (not a platform difference, but a check that fails on a
valid world). Fix: take E from one place in both paths (the history tables), or drop the field.

**A2. Unchecked dereferences in `anchor_for` (`sites_place.cpp:423` to `431`).** For a tomb, the death settlement
(`facts.settlement(...)`) and the tower (`facts.site(facts.tower_of(...))`) are dereferenced without a null test.
On the stage path `intents_of` has already failed cleanly for both (`sites.cpp:450` to `461`), so this is safe as
built. The public seam `site_anchor` (`sites_place.cpp:519`) accepts a hand-made intent and would dereference a null
pointer: undefined behaviour, which can crash on one compiler and read garbage on another. Fix: the same `fail(...)`
as `intents_of`.

**A3. Grave keys assume one figure per burial event (`sites_dungeon.cpp:31` to `34`, `48` to `57`).** `DerivedIndex`
keys a grave whose origin is a 116 by that event's first `figure` participant, and keys an L-S2 holding grave by
`holding_graves(e)` only when e is not a 116. If an open state-5 holding's event were a 116 that names a different
figure than the holding's `holder`, `intents_of` would make two graves with origin e (one keyed by the holder through
`grave_origin`, one by the 116's figure) and `DerivedIndex` would give both the 116's figure: `rest()` of the holder
would be 0, and S6 would reject a world the stage wrote. Today the catalogue gives kind 116 one `figure` role and
history writes the holder as that figure, so this cannot arise. The result is the same on every platform. Fix if the
catalogue ever changes: key the 116 graves through the same `(event, figure)` list as `intents_of`
(`grave_origin`), not through `role_first`.

**A4. H is the last `site` row, not the largest id (`sites.cpp:489`, `site_checks.cpp:76`).** Both take
`sites.back().id`. Correct because the writer enforces ascending ids (`require_next_id`) and every reader reads
`ORDER BY` the primary key; the spec's wording is "the largest `site.id`". Safe as built. A later caller that
builds `SitesInput` from an unsorted list would get a wrong H (and `by_id` lookups would also fail). Fix (cheap): a
`fail` when `sites` is not ascending, in `Facts` or `intents_of`.

## Lint

`python3 -B tools/lint/determinism_lint.py`: 247 C++ files, 16 CMake files, 0 findings; `--self-test` passes.
Every general rule (floating point, `<cmath>`, `<random>`, unordered containers, clocks, environment, threads,
`%zu`-style formatting, SQL without `ORDER BY`) already covers `worldgen/src/derive/` and `worldgen/src/inspect/`.
The keyed-draws-only rule `history-sequential-rng` covers `DERIVE_DIRS`, which named the routes stage header but not
the new `worldgen/include/worldgen/stages/sites.hpp`. Extended in this audit: `DERIVE_DIRS` gains
`worldgen/include/worldgen/stages/sites` (`tools/lint/determinism_lint.py`, `tools/lint/README.md`); still 0 findings,
self-test passes. `run_sites` itself is in `worldgen/src/derive/sites.cpp`, already covered.

## What was checked

- **Floating point and platform math.** None in the 29 files: no `float`, `double`, `<cmath>`, `<random>` or
  `std::rand`. Heights through `height_mm` on the stored i16 (`sites_place.cpp:246`); distances by `octile5`
  (integers).
- **Random streams.** Two keyed streams, appended after the 162nd (`streams.hpp`: 164 names). Placement:
  `history::draw(stream_key(seed, "derive.sites.place"), kind, encode_i64(key), 0, level)` with key the battle id
  for kinds 11 and 12 and the figure id for 13 and 14 (`sites_place.cpp:308`, `502`), as spec 11; one draw per
  level 0 or 1 search, none at levels 2 and 3. Layout: `draw(stream_key(seed, "derive.sites.layout"), 0,
  encode_i64(id), 0, 0)` (`sites.cpp:424`). No sequential generator, no year or loop counter in a key; keys are
  stored ids, so a draw does not depend on how many came before.
- **`layout_seed` conversion.** `u < 2^63 ? (int64)u : -(int64)(~u) - 1` (`sites.cpp:428`): `~u < 2^63`, so the cast
  and the negation are defined and give the two's-complement value on every compiler (no implementation-defined
  unsigned-to-signed conversion). S3 recomputes it with the same function.
- **Weights and overflow.** `w = (5 rmax + 1 - D) * f` by `checked_mul`; the sum inside `history::weighted` by
  `checked_add`; the pick by 128-bit products (`draw.cpp:38`). Bound of spec 6.2 holds (w < 5.2e7, sum < 5.5e13).
  `rmax * fallback_factor` by `checked_mul`. Other arithmetic: cell indices `y * n + x` in int64; `2 *
  barrow_min_dead` at most 2e6; `permille` `a * 1000` on counts; `b.dead` the sum of two stored casualty values.
  No shift of a signed value; the pass path is decoded as explicit little-endian u32 (`sites_place.cpp:52`).
- **Orders and sorts.** Every sort is `std::stable_sort` on a total key: intents by (`origin_event`, `kind`, key),
  unique per intent (`sites.cpp:486`); links by (`event`, `site`, `link`) then `unique` on (`event`, `site`), so link
  1 wins over 3 as spec 7.2 (`sites_dungeon.cpp:283`); settlements of a region by (`founded_year`, `id`); road cells
  by (cell, row index), `SiteIndex` by (cell, id), (site, link index); all pair or integer keys. Maps are `std::map`
  keyed by integers or strings; no unordered container. Pointers are stored only as row references and compared
  never (the `t - derived_.data()` in `rest()` is an index). Candidates are collected in ascending cell index;
  levels 2 and 3 keep the first of the smallest D in ascending index (`sites_place.cpp:331`), the total order (D,
  index).
- **"Smallest" and "largest" by id.** `deep_last_` and `mine_last_` overwrite in ascending event order (largest id);
  `lair_dweller_` and `burial_holding_` use `emplace` over ascending monsters and holdings (smallest); `last_book_`
  overwrites over ascending books; `tower_of` keeps the last qualifying event in ascending order; the 86's battle is
  the first battle in its ascending causes. Inputs are in key order: the stage reads the rows the pipeline wrote, in
  writer-enforced key order (`event_participant` and `event_value` by (`event`, `seq`), `event_cause` by (`event`,
  `cause`), `artifact_holding` by (`artifact`, `seq`)); the reader path reads `HistoryView` rows and sorts causes.
- **Row write order.** `derived_site` ascending id, `site_layout` ascending id (history's then derived), `dungeon`
  ascending site, `event_site` ascending (`event`, `site`); each enforced by the writer (`require_next_id`,
  `require_next_pair`), so a wrong order is a `FatalError`, not a different file. Meta keys through
  `set_meta_integer` (key order, canonical decimal). No REAL column in the four DDL statements; no timestamp.
- **Thread count.** `run_sites` runs on one thread and reads only committed rows and layers; nothing reads the
  thread count. See the measurement below.
- **History identity (lead ruling L-S1).** The stage writes only the four new tables and two meta keys; `site` and
  every table of 0.45.0 are untouched. The pipeline change is the collection of eight more row lists in
  `written_rows` (copies of rows written; nothing read back by history). The history readers, the history report and
  `MarkerIndex` do not read the new tables. The stage cannot affect an earlier stage: it runs last.
- **Uninitialised and out-of-range reads.** Row structs are value-initialised (`db::DerivedSiteRow{...}`,
  `DungeonTableRow d;` with member defaults); layer sizes are checked (`require_layers`); cells are bounds-checked
  (`cell_of`, the path decode, the road chain through `decode_points`); `SiteIndex::load` builds `seeds` sized to
  the site count after S2 has checked one layout row per id. The glyph tables index `kind - 11` only for kinds 11 to
  14 (`derived(year)` filters them).
- **Text.** `[derived_sites]` and every reader message use `db::format_i64` / `format_u64` and string
  concatenation; no `printf`, stream, locale or `size_t` formatting; "\n" only. The p50 index is
  `(size - 1) * 50 / 100` in int64.
- **SQL.** The four tables are read through the generic `read_rows`, which appends `ORDER BY` every primary-key
  column; `event_site` is `WITHOUT ROWID` with PK (`event`, `site`).
- **Drawing.** `draw_site_markers` draws in ascending id, integer colours and glyph grids, `uint64` pixel offsets
  after a buffer-size check.

## Measurement

`linux-gcc-release` and `linux-clang-release` built from this worktree (head efd2775f). Seeds 0, 1 and 2 at 512,
`generate --threads 1` and with the default thread count, then `hash --detail` and `report` (script and outputs in
`~/.cache/the-unmapped/out/p6-04/audit/`). For each seed the four worlds (two compilers, two thread counts) give
one SHA-256 of the world file, identical `hash --detail` text (67 lines, including the `derived_site`,
`site_layout`, `dungeon` and `event_site` table hashes) and identical world reports with `[derived_sites]`.
Coverage of those worlds: 8 to 74 battlefields, 0 to 10 barrows, 23 tombs (19 rulers, 4 casters) on seed 0, 2 graves
with 2 of 2 resting artifacts on seed 1, 16 ruins on seed 0, 0 to 7 placement fallbacks, dungeons of origins 1, 2, 3
and 5, goal types 0 and 3; no pass battlefield, no sealed horror and no cult inhabitant (those paths are covered by
code reading only).

## Not checked

- The Windows builds (MSVC). Nothing in the change is compiler- or library-sensitive beyond what is listed above;
  CI's `compare-hashes` covers it.
- The test files, the Python reference and the viewer (`gdext/`), per the brief.
- 1024 and 2048 worlds; the measurement used 512.

## r3 delta audit (commit 6ca38371)

Scope: `git diff 8f8dadb4 6ca38371 -- worldgen/src worldgen/include tools/worldgen-cli/src` (15 files, +380/-48),
read against spec sections 2, 6.5, 8.1, 8.2a, 8.4 and 31. Nothing was built or run except the lint.

**Verdict: pass.** No blocking finding. Two new advisories (A5, A6); A1 to A4 unchanged.

### What was checked

- **Arithmetic.** All new code is integer: the restless-dead joins, the burial-ground placement, the
  `levels` sums (`1 + bit + bit`), the cap `min(levels, LEVELS_MAX)` that now applies to every origin (the mine's
  value is the same as before, since the cap moved from the mine branch to the end), the outline rule of the
  derived glyphs (`markers.cpp`, integer cell grid, `iabs`) and the report's `burial_grounds` and
  `dungeons_with_content` counts. No float, no `<cmath>`, no overflow risk (values are small counts and ids).
- **Draws.** No new draw and no new stream. A later tomb of a burial ground takes the first tomb's cell with no
  search and no draw (`sites_place.cpp:491` to `503`), as spec 6.5 and the stream table (163, "only for searched
  rows") require; the restless dead and the hoard rule draw nothing (8.2a "No draw"). Streams 163 and 164 keep
  their key parts.
- **Iteration and row order.** New containers are `std::map`, `std::set` and vectors sorted with
  `std::stable_sort` over integer keys or pairs (total orders): `evil_artifacts_`, `evil_buried_`
  (sorted then `unique`), `butcher_battles_` (pushed in event order, which ascends), `resting_` (pairs
  (rest, figure)), the place-time `grounds` map and the reader's S8 map, the report's `grounds` map, the drawing's
  `tomb_cells` set. No unordered container, no pointer key or pointer order. `ruler_of_corruption`
  (`sites.cpp:454`) takes the smallest `a_id` over all matching `ruled` rows, so it does not depend on the order of
  `relation` rows, which differs between the in-run pipeline rows and the loaded tables.
- **Order of the "first" in a burial ground.** The generator keys the ground by the first ruler's tomb in intent
  order; the reader check S8 by the first in `derived_site` row order. Intents are sorted by
  (origin_event, kind, key) and numbered in that order (`sites.cpp:568` to `574`), S7 enforces that row order, and a
  ruler tomb's settlement is never 0 (`intents_of` fails otherwise), so both sides pick the same row and no two
  settlements share a ground key.
- **Inputs.** The new inputs `artifact`, `god` and `relation` are read from the pipeline's committed rows in the
  stage (`stage.cpp:340` to `348`, `CommittedRows::append`) and from `LoadedHistory` in the report, index and checks,
  as the other history rows already are (spec S-R9; no resume path into `sites`). `by_id(in.gods, ...)` is a binary
  search and needs gods in ascending id; the `god` table is written once by `chronology` in id order and loaded
  ordered, as for the other `by_id` users.
- **Reader checks against the generator.** The definition of the ruler of a 117 (`since_event <= e`, `until`
  NULL or `until_event > e`, smallest `a_id`) matches spec 2 word for word, including a reign opened by the 117
  itself. `walks` compares the largest 119 against the largest corruption as spec 2 says. D1 still recomputes every
  dungeon row through `dungeon_for` and compares inhabitant and goal, so D1a (type 5 only on a barrow or tomb;
  inhabitant 0 only on a barrow; a figure inhabitant has died) and D1b (a hoard only at its monster's `lair_site`,
  a history site of kind 1) are structural restatements that agree with `sites_dungeon.cpp:191` to `214` and
  `:258`. The row omission for an empty tomb or barrow (`sites_dungeon.cpp:263` to `266`) is seen by D1's
  (site, origin) comparison. S8 agrees with the placement rule. S4 still holds for a later tomb (the first tomb's
  cell passed it). The report's per-type array widened to six with the index guard widened to `<= 5`.
- **Threads, time, environment, UB.** None introduced. No `char` arithmetic, no shifts, no `size_t` stored.
- **Lint.** `python3 -B tools/lint/determinism_lint.py`: 247 C++ files, 16 CMake files, 0 findings. No new
  pattern seen that is worth a rule.

### Advisories

**A5. Two "first" lookups rely on input order instead of computing it (`sites.cpp:141`, `:177`).**
`last_corruption_[f] = e.id` keeps the last event visited, and `first_fallen_.emplace(b, f.id)` keeps the first
figure visited; spec 2 and 8.2a want the largest corruption and the smallest fallen figure. Both are correct
because events and figures arrive in ascending id in both the pipeline and the loaded tables (which `by_id` on
figures already assumes). Safe as built. Fix if touched: `std::max` for the corruption, `std::min` (or a check)
for the fallen figure, so the result does not depend on that order.

**A6. `SiteIndex::from_rows` builds `burial_` in input order (`site_index.cpp:165`) but `burial_settlement`
(`:217`) binary-searches it.** `load` fills it from `derived_site` rows, which are in ascending id, so the load path
is sound; `from_rows` (tests and the viewer's hand-made indexes) sorts `by_cell_` but not `burial_`, so an
out-of-order input would give a wrong 0. Inspection only, no world byte or report text. Fix: `std::stable_sort`
`burial_` after filling it, as for `by_cell_`.

### State of A1 to A4

- **A1** (`SitesInput::end_year` with two sources): unchanged; the r3 rules do not read `end_year`.
- **A2** (unchecked dereferences in `anchor_for`): unchanged, now at `sites_place.cpp:423` to `436`. A later tomb
  of a burial ground never reaches `anchor_for`; the first still does, guarded as before by `intents_of`.
- **A3** (grave keys assume one figure per burial event): unchanged; the new `resting_` list in `DerivedIndex` is
  keyed by figure id and does not use the grave key.
- **A4** (H is the last `site` row): unchanged.
