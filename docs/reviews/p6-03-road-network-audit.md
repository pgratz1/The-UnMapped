# P6-03 road network: determinism audit

Change: `git diff origin/main...HEAD -- worldgen tools/worldgen-cli game/data cmake` on `p6/03-road-network`
(head 6058a67a), production code and data only (`worldgen/src`, `worldgen/include`, `tools/worldgen-cli/cli.cpp`,
`game/data/derive/routes.toml`, `worldgen/CMakeLists.txt`). Spec `docs/specs/p6-03-road-network.md` sections 3 to 15,
21 and 23; impl notes `docs/reviews/p6-03-impl-notes.md` whole (I-1 to I-8, L-N1 to L-N3, tier 4 and land bodies, L-N5
lake strait bridges, L-N6 smoothing). Generator 0.45.0, schema 22 (table `road`), world report v4, 162 streams.

**Verdict: pass with advisories.** No blocking finding. Six advisories.

## Blocking findings

None.

## Advisories

**A1. Overflow headroom at the tuning extremes (fatal, not divergent).** Every product and sum on the trace and
smoothing paths goes through `checked_mul` / `checked_add`, so an overflow is the same `FatalError` on every compiler;
nothing can wrap. Headroom with the shipped file at 4096: largest step weight 7 x 401,000 x 3,400 div 1000 + 12,000 =
9.56e6, times 8 steep, times 8 again at tier 4 outside P = 6.1e8; a path of 2^24 cells < 1.1e16; the smoothing
comparison `cost * 1000 <= (W_j - W_i) * 1050` over at most 256 positions < 1.7e14. All far below 2^63. At the bounds
of section 11, though, tier 4 applies `steep_factor` twice (`routes_trace.cpp:428-434`, `:485-487`), so w reaches about
2.1e14, not spec 11's "< 2.2e12"; then in `routes_smooth.cpp:364` both `checked_mul(cost, 1000)` (a 1,024-cell pull at
tier 4) and `checked_mul(W[j-a] - W[i-a], 1000 + smooth_pull_permille)` can exceed 2^63 (about 4.4e20) and abort a
generation whose search succeeded. Scenario: a hand-made root with `grade_ref_permille` 10, `grade_cap_permille` 5000,
`shore_permille` 10000, `steep_factor` 100, `smooth_pull_cells` 1024, and one road found only at tier 4. Same abort on
GCC, Clang and MSVC, so no byte differs. Fix: compare the pull in 128 bits (or `mul_div`), and restate spec 11's bound
with the tier-4 factor and the lake-bridge weight; the path-sum overflow also surfaces as the generic `checked_add`
message, not spec 11's `routes: path cost overflow`.

**A2. Unchecked products in the smoothing curve.** `routes_smooth.cpp:309-316` (`S * S`, `S2 * S`, `s * s * s`,
`3 * s2 * S`, ...), `:264` (`dx * dx + dy * dy`) and `:276-278` (`o * half`, `-dy * o`, `dx * o`) are plain `int64`
products. They are safe as built: a polygon piece spans at most about 1.5 `smooth_cells` plus twice the offset (at most
~160 cells with `smooth_cells` 64 and `smooth_offset_permille` 500), so S <= ~650, S^3 < 2^29, and the Hermite terms
stay below 2^49 at n = 4096 (the impl notes' 2^47 is for 1024). Spec 23 says every product of two variable terms goes
through `checked_mul`; either route these through it or write the bound beside them, so that a later widening of
`smooth_cells` does not silently overflow.

**A3. Smoothing work is not bounded by a budget.** `keys_of` (`routes_smooth.cpp:335-373`) tries up to
`smooth_pull_cells / smooth_cells` straight lines of up to `smooth_pull_cells` cells per key, and when none passes it
advances only `smooth_cells` positions: O(span x (P/N) x P) cell checks. Shipped (P 256, N 24) that is about 2,800 checks
per chain cell, measured under 0.1 s a world. At the bounds (N 1, P 1024) it is about 10^6 per cell, minutes to hours
on a long road. Deterministic, but an unbounded run is a hazard; a data check `smooth_pull_cells <= 16 *
smooth_cells` (or a per-chain budget like `max_settled`) would close it.

**A4. Lint: `history-sequential-rng` does not cover `src/derive/`.** The general rules (float types, `<cmath>`,
`<random>`, unordered containers, clocks, two draws in one expression, SQL order) already scan `worldgen/src/derive/`
and `worldgen/include/worldgen/derive/`, and give 0 findings. The rule that bans the sequential generator is scoped to
`HISTORY_DIRS` (`tools/lint/determinism_lint.py:102-104`), but spec 12 has the same "keyed draws only" rule for the
derivation stages, and P6-04 to P6-09 will add more of them. Recommended: a `DERIVE_DIRS = ("worldgen/src/derive/",
"worldgen/include/worldgen/derive/")` added to the `only_dirs` of `history-sequential-rng` (renamed in its message to
"history or derivation code"), with a self-test snippet. Not done here, since this audit is read-only on the worktree;
I will make the change on the lead's go-ahead.

**A5. Null dereference instead of a FatalError on malformed inputs.** `routes.cpp:211-215` dereferences
`by_id(w_.regions, r)` without a check (the ids are checked only against the largest region id, `:172`), and
`routes.cpp:241-243` indexes `rule.idx` with a settlement's region without a range check. Region ids are gapless
(P1-06) and settlement regions are valid in every generated world, so this cannot fire today; a gap would be undefined
behaviour rather than the stage's usual `routes: ...` error. Fix: `fail(...)` on a null row or an out-of-range region.

**A6. Spec text owed (documentation only).** Spec 12 still says stream 162 has one draw; L-N6 adds `draw(K_w, 1, X, Y,
k)` for k 0 and 1 (no collision: the lattice uses w0 = 0, the anchors w0 = 1, and the hash input is the whole tuple).
Spec 11 lacks `lake_bridge_cells` and the four smoothing fields; spec 13 or 16 lacks the meta keys
`routes.trails_untraced` and `routes.lake_bridge_cells`; invariant 7 must read "the chain of 5, then smoothed by
L-N6"; spec 23's "integers only, checked products" should mention A2's bound.

## What was checked

1. **Integer only.** Every new source (`src/derive/*.cpp`, `routes_internal.hpp`, `derive/routes.hpp`,
   `stages/routes.hpp`, `inspect/route_index.*`, `routes_report.cpp`, `routes_draw.cpp`, the CLI hunk): no `float`,
   `double`, `<cmath>`, `<random>`, `<chrono>`, locale or environment use. Grades by floor division on `height_mm` of
   i16 values (`dh` <= 4.6e6 mm, `dh * 1000` < 2^33); the wander blend <= 1000 x 64^2; `isqrt_u64` and `floor_div`
   from the core; the detour (`len * 1000 / o`) and permille statistics of the report < 2^37 at 4096. Overflow headroom
   in A1 and A2.
2. **The search** (`routes_trace.cpp:295-378`). A binary heap on `std::pair<int64, int32>` (d, cell): a strict total
   order, and stale entries are skipped by `e.first != d`. An offer is taken on lexicographically smaller (d, pred)
   (`:306`), so the chain is fixed by the costs whatever the heap does. Neighbours in D8 code order; lake-bridge moves
   after them, directions ascending, and an ordinary step and a bridge from one u never reach one cell. Readback inserts
   a bridge's cells by exact division (`dy / k`). Work bounded by `max_settled` and the tier's cells; bridges read at most
   8 (B + 1) cells per settled cell. Land bodies (`routes.cpp:282-324`): breadth-first from cells in ascending index,
   numbered in order; only equality of labels is used. Trail candidates: a vector, `stable_sort` on (o, s, t), a strict
   order on distinct pairs; counts in a `std::map`. Region adjacency by `lower_bound` on rows the writer forces into
   ascending (a, b), a < b. Works and end cells sorted and unique. Anchor offsets: keyed by the anchor cell only. No
   unordered container, no ordering or keying by a pointer value (`EventFacts` and `relation_of` hold pointers as
   values only).
3. **Draws.** Only `history::draw` with `K_w = stream_key(seed, "derive.routes.wander")`: the lattice `(K_w, 0, X, Y,
   0)` with X, Y >= 0, and the smoothing anchors `(K_w, 1, X, Y, 0)` and `(K_w, 1, X, Y, 1)` with non-negative anchor
   cells; `pick` is the integer multiply-high of P3-02. Distinct input tuples, no other use of stream 162, no sequential
   generator in any derive file. The cached lattice (`n / s + 2` per side) covers X + 1 at the map edge and equals
   `wander_at`.
4. **Threads.** The stage runs on one thread and starts no thread; rows are traced in the order of 9 (events in
   ascending id, then trails), `mark` updates the shared mask after each row, tier-0 rows mark nothing, and smoothing
   runs before `mark`. The scratch buffers are reset by touched lists; their state between traces is all-unreached.
5. **Rows, meta and codec.** Rows are built in id order and written through `write_road`, which enforces the next id;
   meta keys go through `set_stage_meta_integer` into a `std::map` written in key order with the writer's keys, which it
   refuses to overwrite. `encode_points` / `decode_points` (`routes_points.cpp`): LEB128 minimal both ways (a 0x00 group
   after a continuation is refused), at most 5 bytes, D8 codes low nibble first, padding nibble and trailing bytes
   checked, the count bounded by n^2: the round trip is exact. `points` is never an empty blob (`00` for trace 0), and
   `bind_blob` binds a non-null pointer anyway. Reader checks W1 to W8 (`route_checks.cpp`) read only the world: B for
   the lake-bridge rule from `meta.routes.lake_bridge_cells` (absent = 0, more than 32 refused; `route_index.cpp:70-79`),
   E from `meta.history_end_year` (equal to `param.history_span`, which the stage uses), `trails_untraced` from meta
   (`routes_report.cpp:158-168`); the only compiled constants are `BRIDGE_CLASS` 3 and `PASS_ROAD_MOTIVE` 4. The
   generator's lake bridge, corner exemptions and the reader's W7 agree step for step (entry, run and landing exempt;
   the step after the landing is ordinary on both sides); smoothing keeps W2, W7 and W8 (occupancy, corner rule, region
   order, no new water, beach or shared cell).
6. **History identity.** `git diff --stat origin/main...HEAD` shows no change under `worldgen/src/history`,
   `worldgen/include/worldgen/history`, `worldgen/src/geo`, `worldgen/src/core`, or in any stage source but
   `stage.cpp` and `pipeline.hpp`, which only copy the history rows into `CommittedRows` as written (each table's key
   order is enforced by the writer) and add `routes` last in `STAGE_NAMES` and `implemented_stages()`. `stages_until`
   always runs a prefix of the list from `elevation`, so `routes` runs only after `history` in the same run; there is no
   resume path into `routes` (I-1). A run with `--until history` or earlier leaves `road` empty; the report prints
   `[routes]` only when `meta.stages` holds `routes`, and `RoadIndex::load` refuses rows without a history.
7. **Off switches.** `smooth_cells` 0: `Smoother::run` returns the chain unchanged before touching the scratch
   (`routes_smooth.cpp:62-64`), so rows, the shared mask and every later trace are as in 7c37650c. `lake_bridge_cells`
   0: a road between two land bodies returns tier 0 before any search (`routes.cpp:196-199`), exactly the pre-L-N5
   rule, and `rule.lake_bridge` stays 0 so the bridge scan and the repeated-cell test are skipped; ends on one body never
   bridge whatever the value. The `road` rows are then identical; `meta` differs from pre-L-N5 worlds only by the key
   `routes.lake_bridge_cells = 0`, as intended.
8. **Lint.** `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 26 snippet files. Scan: 236 C++ files and
   16 CMake files, 0 findings. Extension recommended in A4. No compiler flag changed (`cmake/` untouched).
9. **Text contract.** `[routes]` (`routes_section`): ASCII literal keys, values by `db::format_i64`, integer
   percentiles `x[(n - 1) q div 100]` over `stable_sort`ed vectors, sets and maps of integers; no float formatting, no
   locale. The library adds no hover text (the viewer's strings are outside this audit). `draw_routes` writes constant
   colours in a fixed pass order over rows by ascending id.

## Not checked

- No binary of the head: `~/.cache/the-unmapped/build/p6-03/linux-gcc-release/tools/worldgen-cli/worldgen-cli` is
  from 03:26, older than 6058a67a (03:31), and holds no smoothing field, so nothing was run; per the brief, nothing was
  rebuilt. The cross-compiler identity of the smoothed rows rests on the validation's `world-hashes.sh compare`
  (GCC, Clang, MSVC), which has not yet run on this head; the impl notes report one `--threads 1` against default
  comparison with smoothing on.
- The tests and the Python reference (the routes entries fail on shipped tuning until the reference replays L-N6,
  impl notes), the viewer (`gdext/`), the 3D track, and the spec's calibration targets.
- The correctness of the `[routes]` values against spec 16 beyond their determinism.
