# P6-05 land marks: determinism audit

Change: `git diff e5227c68..HEAD -- worldgen/src worldgen/include tools/worldgen-cli game/data/derive tools/lint` on
`p6/05-land-marks` (head f5cbe464), production code only (31 files, +2264/-29; the CLI change is in
`tools/worldgen-cli/cli.cpp`, not under `src/`): the stage `worldgen/src/derive/marks.cpp`, `mark_checks.cpp`,
`marks_internal.hpp`, `worldgen/include/worldgen/derive/marks.hpp`, `stages/marks.hpp`; `src/inspect/land_mark_index.cpp`,
`marks_report.cpp`, `marks_draw.cpp`, the grouped sites and headstone in `sites_draw.cpp`, glyph 32 in `markers.cpp`,
`SiteIndex::settlement_cell`; the writer, reader, schema, pipeline and stage-context additions; the tuning schema in
`src/data/kinds_roads.cpp` and `game/data/derive/marks.toml`. Spec `docs/specs/p6-05-land-marks.md` sections 3 to 5,
9 to 15, with the impl notes. Generator 0.47.0, schema 24 (table `land_mark`), world report v6. Nothing was built or
run except the lint.

**Verdict: pass.** No blocking finding. Four advisories. P6-04's A5 and A6 are closed.

## Blocking findings

None.

## Advisories

**A1. E has two sources, and is now read (`marks.cpp:532` against `:470`).** The stage takes E from
`context.history_params().span`, the reader path (`marks_input_of`) from `history.tables.end_year`, which is
`meta.history_end_year`. Unlike P6-04's A1 the value now reaches the database: the span of an open kind-7 site (M10,
M13, `marks.cpp:415`) is its strength and decides its radius. Safe as built: the writer sets
`meta.history_end_year` from `param.history_span` (`db/writer.cpp:158`) and the reader refuses a world where they
differ (`db/reader.cpp:135`), so both paths see one value on every platform. Fix (cheap, and closes P6-04's A1 with
it): give `StageContext` an accessor for the end year that the history stage wrote, or read the meta key in the stage,
so both paths name one source.

**A2. L5 identifies a stored row by its cell (`mark_checks.cpp:57` to `108`).** `identify` recovers the key of a
row of kind 5, 7 or 8 by searching settlements, kind-7 sites and state-4 holdings for the row's event and taking the
one at the row's cell, else the first. It does not know the row's source. Two intents of one event and kind that are
not told apart by cell (two artifacts lost by one event at one cell; a kind-7 site and a lost evil artifact with the
same origin event) would both identify as the first, and L5 would reject a world the stage wrote. Today it cannot
arise: every `artifact_lost` and `artifact_cast_out` names one artifact (`artifacts_moves.cpp:182`, `:291`, `:313`,
`:319`), a state-4 holding's event is never a 108 or 131, and settlements ruined by one event stand on different
cells. The outcome is the same on every platform. Fix if the catalogue changes: build `have` by matching each stored
row against the intents of its (event, kind) by full row value, rather than by a lookup of its own.

**A3. The stage's battlefield and the reader's are found two ways (`marks.cpp:517` to `525` against
`land_mark_index.cpp:70` to `78`).** The stage takes each kind-11 `derived_site` row by `origin_event`; the reader
takes `SiteIndex::battlefield_of`, the kind-11 site of an `event_site` link 1. They agree because `all_links`
writes link 1 for every origin (`sites_dungeon.cpp:312`) and P6-04's reader checks recompute the links, so a world
that loads has the same answer both ways. Safe as built. Fix (optional): one helper, used by both, from the derived
rows.

**A4. The stage's stated precondition is not checked (`stages/marks.hpp`, `marks.cpp:508` to `511`).** The header
says `run_marks` fails when the history, routes or sites of the same run are absent; the code checks only that
region rows exist. In the pipeline `marks` always follows `sites`, so it cannot run alone; if the history stage wrote
no events the stage writes no row and records `marks`, which L0 accepts. No platform difference. Fix: check
`meta.stages` of the run (or the in-run rows) for `history`, `routes` and `sites`, or correct the comment.

Cost only, not determinism: `LandMarkIndex::load` runs `derive_marks` twice (once in L5, once for `source`,
`land_mark_index.cpp:84` to `93`), and the report path loads the history, `SiteIndex` and `LandMarkIndex` and then
builds a third `MarksInput` (`marks_report.cpp:56` to `101`), in the pattern of P6-01's A2.

## Lint

`python3 -B tools/lint/determinism_lint.py --self-test`: 27 snippet files, 0 failures.
`python3 -B tools/lint/determinism_lint.py`: 256 C++ files, 16 CMake files, 0 findings. The general rules (floating
point, `<cmath>`, `<random>`, unordered containers, clocks, environment, threads, `%zu` formatting, SQL without
`ORDER BY`) already cover `worldgen/src/derive/` and `worldgen/src/inspect/`, so `marks.cpp`, `mark_checks.cpp`,
`marks_internal.hpp`, `land_mark_index.cpp`, `marks_report.cpp` and `marks_draw.cpp` are scanned. The keyed-draws
rule `history-sequential-rng` covers `DERIVE_DIRS`, which named the routes and sites stage headers but not the new
`worldgen/include/worldgen/stages/marks.hpp`. Extended in this audit: `DERIVE_DIRS` gains
`worldgen/include/worldgen/stages/marks` (`tools/lint/determinism_lint.py`, `tools/lint/README.md`); still 0 findings,
self-test passes. No new pattern seen that is worth a rule.

## What was checked

- **Arithmetic.** Every value written or printed is an integer. The radius rule `mark_radius` (`marks.cpp:261`) is
  `min(max, base + isqrt_u64(s div unit))` through the core's exact `isqrt_u64`; `s` < 0 reads 0, `unit` ≥ 1 is
  enforced by the loader and by the function. Strengths are sums of two stored `dead` values, a census peak, a
  monster kind's `might`, a span of at most 12,000 years or a blight strength 1 to 3: no overflow in `int64`. The
  radius is at most `*_max` ≤ 128 = `MARK_RADIUS_MAX`, and the data check `marks_radii` keeps `base` ≤ `max`. The
  cover test `dx² + dy² ≤ r²` is in `int64` with |dx|, |dy| < 2048. Report counts (`covered` and `land` ≤ 4,194,304
  at 2048, times 1000) fit `int64`; the p50 is the lower median by an integer index. Tint
  `(c(16 − a) + t·a + 8) / 16` in `uint32`; the group centre is integer division of non-negative sums; the headstone
  offset `q(v) = sign(v)((|v|C + d div 2) div d)` is integer with `d` ≥ 1 on that branch. No `float`, `double` or
  `<cmath>` anywhere in the change (lint confirms).
- **Draws.** None. No stream is added (no file under `worldgen/src/history/` or the stream registry changes), no
  `Rng` or `splitmix64_next` in the new code; every value is a function of stored rows and the tuning.
- **Order.** Sources are visited in ascending id of their own table: events (M1 to M4, M6 to M9, M11, M12, M14),
  settlements (M5), sites (M10, M13), holdings in (artifact, seq) order (M15). Intents are sorted with
  `std::stable_sort` on the tuple (event, kind, key) and numbered 1, 2, …; a duplicate key is fatal
  (`marks.cpp:434` to `444`), so the order is total and the input order cannot show through. Rows are written in that
  order and the writer enforces ascending ids (`write_land_mark`, `require_next_id`). Meta keys `marks.<field>`
  (32 of them; the spec's 29 is stale, impl note 2) go through `set_meta_integer`, written in key order with the
  others. "First" lookups are by id or `seq`: `role_first` and `first_monster` scan participants in ascending
  `seq`, `monster_cause` sorts the causes before scanning, `peak` is a max over the census rows of a settlement.
- **Containers.** Sorted vectors, `std::set` and `std::map` over integers only; no unordered container. The
  drawing's `std::vector<const SiteRow*>` in `site_groups` is ordered by `index.derived(year)` (ascending id), never
  by pointer value. `LandMarkIndex` keeps `by_top_`, `by_event_`, `by_region_` as stable-sorted pairs;
  `at_cell` stable-sorts its result.
- **Inputs (the P6-03 D2 pattern).** The stage reads in-run rows: `context.events()`, participants, values,
  causes, settlements, sites, monsters, monster kinds, artifacts, holdings, gods (as P6-04 did), and, new,
  `settlement_census()` and `derived_sites()`, recorded as written by `write_settlement_census` and
  `write_derived_site` (`stage.cpp:242` to `248`, `378` to `384`, appended at commit). The census rows arrive in
  (settlement, year) order because the writer refuses any other (`writer.cpp:947`), which `peak`'s `lower_bound`
  needs; the derived sites are filtered to kind 11 and stable-sorted by battle. The reader checks, the index, the
  report and the drawing read the same facts from `LoadedHistory` (tables, ORDER BY the key), `SiteIndex`, the
  `region` layer and table `region`. The two paths agree on every input: the dense value vectors of `HistoryView`
  give 0 where the in-run rows have no row, which is what `MarkFacts::value` returns for a missing row; E is equal
  by the meta check (A1); battlefields agree through P6-04's link checks (A3). There is no resume path into
  `marks`.
- **Writes.** `run_marks` writes only `land_mark` rows and `marks.<field>` meta keys; the two new recording hooks
  write nothing. No history or earlier table is touched (the impl notes' identity check against 0.46.0 agrees: only
  `file`, `schema`, `table meta` and `table land_mark` differ). No REAL column in the DDL; no timestamp.
- **Reader checks.** L0 to L5 run in order and return the first failure; L5 recomputes every intent with the
  stage's own `derive_marks` and the meta tuning, compares the multisets by sorted identity (stable sort, deterministic
  naming of the subject), then order, then full row values. `LandMarkIndex::load` returns their first error, and every
  consumer (report, CLI render) loads through it; `FatalError` from `derive_marks` is turned into the same text on
  every platform. Meta values are parsed as canonical decimals with the loader's ranges.
- **Drawing (PNG hashes).** `draw_land_marks` picks per cell the minimum of (kind rank × 2^40 + id) over the
  covering point marks, so the result does not depend on visiting order; per region the first region mark by the
  same key after a stable sort; region hatching on (x + y) mod 4 = 0 only where no point mark is shown; ocean
  (region 0) untinted. Grouped sites are greedy in ascending id with a Chebyshev test, drawn in ascending seed
  before the free sites; `burial_clear` is computed once from the glyph table (a function-local static, no thread
  dependence in output). Overlay order in the CLI: land marks, routes, site markers, history markers, as spec 14.1.
  The count label of glyph 32 is a viewer matter and is not drawn by the library.
- **Threads, time, environment, UB.** One thread, no clock, no environment, no `char` arithmetic, no shifts; every
  `size_t` index is from a checked non-negative value; no `size_t` is stored or printed except through `format_u64`
  in error texts.

## State of P6-04's advisories

- **A5** (two "first" lookups relying on input order): **closed.** `last_corruption_` now keeps the largest event with
  `std::max` (`sites.cpp:141` to `144`) and `first_fallen_` the smallest figure with `std::min` (`:180` to `183`);
  the result no longer depends on the visiting order. No byte moved (impl notes' identity runs).
- **A6** (`SiteIndex::from_rows` leaves `burial_` unsorted): **closed.** `std::stable_sort(ix.burial_...)` after
  filling it (`site_index.cpp:175`); the new `settlement_cells_` is sorted the same way in `set_settlement_cells`.
- A1 to A4: not taken by this stage (spec 15.3, 24 item 3); A1 is now load-bearing, see this audit's A1.
