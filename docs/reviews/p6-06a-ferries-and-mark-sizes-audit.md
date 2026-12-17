# P6-06a Ferry crossings and mark sizes: determinism audit

Auditor: determinism-auditor, 2026-12-16. Branch `p6/06a-ferries` at 649ebc1f; scope
`git diff 3ef0bbd0 649ebc1f -- worldgen/src worldgen/include game/data` (no change under `tools/worldgen-cli/` source;
`gdext/` out of scope). Spec `docs/specs/p6-06a-ferries-and-mark-sizes.md` r1, lead rulings L-F1 and L-F2.

## Verdict

**Pass.** No blocking finding. Five advisories below.

## Blocking findings

None.

## Advisories

**A1. `Type::accepts` on a record rejects the off value of `Field::optional_off`.**
`worldgen/src/data/schema.cpp:296-304` adds a field whose absent value (0) lies outside its type, and
`content.cpp:345-346` puts that value into the record. `Type::accepts` for a record (`schema.cpp:256-271`) checks
every field against its type, so a record holding the sentinel is "not accepted" by its own schema. Today
`derive.routes` is a top-level record and nothing calls `accepts` on it, so no output moves. If the schema is ever
nested, or a validation pass re-checks loaded records, an absent `ferry_permille` would be refused. Fix: let
`accepts` treat a field's own `default_value` as valid, or keep a separate `off` marker on `Field`.

**A2. E is still read from two places, and M9 now depends on it too.** The stage takes
`context.history_params().span` (`worldgen/src/derive/marks.cpp:541`); the reader takes `history.tables.end_year`
(`marks.cpp:479`). M9's years stood (`marks.cpp:383`) now uses this value, as M10 and M13 did already. The two are
equal because the reader refuses a world whose `history_end_year` differs from the span (P3-04 9.4), so the output
is the same on every platform. This is P6-05's advisory A1 carried, now covering one more source. Fix: one helper for
E that both sides call.

**A3. The reader does not check where a ferry is allowed.** W1 and W7 (`worldgen/src/derive/route_checks.cpp:163-166`,
`290-318`) check the shape of a trace-4 row: one water run, a land cell on each side, the water corner rule inside
the run. They do not check that the two ends lie on different land bodies, that no bridge was in reach, or that the
legs keep to P, the realm land or earlier roads. W8 skips trace 4 (`route_checks.cpp:372`). So a corrupt row with a
crossing between two cells of one body, or with legs that wander freely, passes the reader. This matches spec 2.7 as
written (invariant 1 is replayed by the reference only). The reader never refuses a row the generator writes; it only
misses some corrupt rows. Fix, if wanted: recompute the land bodies in the reader and require body(front) ≠
body(back), with each leg on its own end's body.

**A4. Sites read crossing cells as road cells.** `RoadCells::beside` and the gate anchor in P6-04 read the whole
chain, crossing cells included (impl reading 9). A site's own cell still needs `water == 0`, so no site lies on the
water, but in a ferry world a crossing cell can be chosen as an anchor and so move sites. The result is deterministic
and does not arise in shipped worlds (FE1). It is worth an explicit rule in a later spec.

**A5. A failed ferry search is silent.** The ferry search's class A covers the whole of body(a), with no box
(`worldgen/src/derive/routes_trace.cpp:612-660`). On a large continent at 2048 it can reach `max_settled` before it
reaches the island, and the row is then trace 0 with no diagnostic. The result is deterministic. A meta count of
ferry searches that fail would make it visible to validation.

## What was checked and found sound

- **Ferry search (`routes_trace.cpp:595-667`).** It runs on the existing `search`, settling cells in the strict order
  (d, cell index) from a hand-written binary heap. A cell is relaxed when (cost, predecessor) is lexicographically
  smaller, and `NO_PRED` is INT32_MAX, so ties have one answer. Every path sum goes through `path_add` and every
  product through `checked_mul`, so an overflow would stop the run with an error on every platform, never wrap. The
  bound: a water step weighs at most 7 × 100,000 = 700,000. A 2048 map has 4.2 M cells, so a path costs at most about
  2.9e12, far below 2^63. Land steps reuse tier 4's `step_cost × steep_factor`, which is already bounded.
  Neighbours are bounds-checked before the corner cells are formed, so `c1` and `c2` always lie inside the map,
  including when a body or the water touches the edge. No search box is used. The moves follow the spec table
  (A-A and B-B with the land corner rule `water != 0`; A-W and W-B with no corner rule; W-W with the water corner
  rule `water <= 1`; everything else refused), so a path is A cells, then one run of W cells, then B cells. There is
  no draw, no float and no unordered container.
- **Land bodies (`routes.cpp:436-475`).** This code is unchanged from P6-03. Bodies are filled breadth-first from
  each unlabelled land cell in ascending cell order, with the land corner rule. The labels depend only on the
  layers, never on roads traced earlier, and the ferry code only compares labels for equality.
- **Legs and chain (`routes.cpp:285-340`).** Leg A and leg B are traced with `tiers` and no bridge, so each stays on
  its own body: trace and smoothing use the same corner rule as the labelling, and smoothing never steps onto water
  (`routes_smooth.cpp:317`). The three parts lie on disjoint cell sets, so the chain is simple and 8-connected, as W2
  and W7 require. Leg B does not see leg A, because `mark_road` runs after `finish`. The legs are not counted in
  `whole_map_`.
- **`SHARED_FERRY` (bit 8).** Every reader of the mask goes through `SharedCells::at` with an explicit bit set (roads
  `SHARED_ROAD`, trails `SHARED_ROAD | SHARED_TRAIL`, sea `SHARED_SEA`) or through `LandRule::on_ground`
  (`SHARED_ROAD` only). The near field is updated only for `SHARED_ROAD` (`routes.cpp:386`). So a crossing cell is
  never ground, never a shared cell for bridges, trails or smoothing, and never near. Only `trace_ferry` reads the bit.
- **Shipped identity.** `road()` runs exactly as before when the two bodies are equal, and for two bodies with
  `bridge_cells > 0` until the tiers fail. The ferry runs only after that failure, and FE1 measured no tier-0 row in
  shipped worlds. `road_rule` builds the same `idx`, realm, works, ends and ground as before; only the statements
  are reordered. The scratch is reset at every search.
- **L-F1 and L-F2.** Both replace a `throw FatalError` (`fail`, `routes.cpp:44`), so no world that generated before
  can change. The history reader (`worldgen/src/history/road_checks.cpp:329-336`) already accepts a path of one
  region and requires each consecutive pair to share a border, so in a real world `add_works` always finds the row.
- **W1 and W7.** For every accepted tuning the generator writes trace 4 only when `ferry_permille > 0`, and it writes
  the same value to meta (`routes.cpp:754`), which is what W1 reads. The generator's crossing (`water >= 2`, one
  run) is exactly the reader's. The water corner rule is identical on both sides. The steps onto and off the water
  are exempt on both sides, and leg cells keep the land corner rule. A corrupt trace-4 row is refused when it has no
  run, two runs, a run at either end, a diagonal through two land corners inside the run, any water off the run, or
  `ferry_permille` 0. W2 guarantees that a trace-4 row has cells before W7 reads `front()`.
- **Meta key and absent field.** An absent `ferry_permille` gives 0. The stage writes it always.
  `RoadIndex::load` accepts only 0 or 1,000 to 100,000 in canonical form, and anything else is `meta_value_invalid`.
  The default goes into the record, so the canonical encoding and the content hash include it.
- **Marks.** M6 is `mark_radius(raid_*, dead)`. `mark_radius` floors the value at 0 before `isqrt_u64`, so 0 or a
  negative dead gives `raid_base`, and `raid_unit >= 1` by its type. M9 is
  `max(1, ruined_year.value_or(E) − year)` and uses the same settlement lookup as `settlement_point`. M7 and M8 are
  unchanged. The field list (`marks.cpp:200-219`) holds 35 names and 35 pointers in the same order as the schema
  (`raid` group after `raid_min_dead`). The reader recomputes the marks with the same `derive_marks`.
- **Drawing.** `shown_before` is a total order on (rank, larger year, larger id), and ids are distinct. The region
  marks are sorted with `stable_sort` on that order. The ferry dash pass and the skips in the road and old-road
  passes read only the row's trace and the water layer.
- **`RoadIndex`.** `crossing_cells_` is stable-sorted. `ferries_` is built in row id order, which is what
  `lower_bound` needs. A bridge wins over a ferry on the same cell. `width_at` skips crossing cells.
- **Report v9.** `by_trace[5]` is safe because `RoadIndex::load` (W1) runs first. Crossing cells are left out of the
  road cells, fords and bridges, and the bridge statistics skip ferry rows.
- **Lint.** `determinism_lint.py --self-test`: 27 snippets, 0 failures. Scan: 269 C++ and 16 CMake files, 0 findings.
  No new construct needed a rule: the new code uses the existing checked integer helpers and ordered containers.
