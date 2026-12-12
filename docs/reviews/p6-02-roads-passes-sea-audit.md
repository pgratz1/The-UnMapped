# P6-02 roads, passes and the sea: determinism audit

Change: `git diff origin/main...HEAD` on `p6/02-roads` (head 1a2af9e9), production code and data (`worldgen/src`,
`worldgen/include`, `tools/worldgen-cli`, `game/data`). Uncommitted report-text edits in the worktree were not
reviewed. Spec `docs/specs/p6-02-roads-passes-sea.md` r2 (sections 3, 5 to 10.1, 13, 18), impl notes I-1 to I-23 and
R-H1/R-H2, integration notes G-1 to G-15, and lead rulings L-R7 to L-R9. Generator 0.44.0, schema 21 (no DDL),
history report v23, 161 streams.

**Verdict: pass.** No blocking findings. Four advisories.

## What was checked

1. **Arithmetic.** No float, `<cmath>`, `<random>` or platform math in the new files or the diffs. Every product of
   two non-constant terms goes through `checked_mul` (`floor_pm`, `over_step` p × L ≤ 1000 × 12,000, `warmth`,
   `river_of`, the enrichment `share × (1000 + e)`, `rich_permille × W`, the gate's `garrison × (1000 + G)` and
   `sack_pm × 1000`); path costs through `checked_add`; `bu + 1` is bounded by the region count. Every `% 3` and
   `% 2` (`telling`, the gate parity) is of non-negative ids and years. Cell indices (`col_y × n + col_x`,
   `t.y × n + t.x`, `qy × n + qx`) are `int64` and bounds-checked before use. No shift, no `size_t` in a stored value
   (`borders` is `path.borders.size()` cast to `int64`, at most 15 by refusal).
2. **Random streams.** Streams 159 to 161 appended after the 158th in `core/streams.hpp`; keys made once in
   `prepare` from the seed and the names. Every call site draws through `ctx.draw` (year from the step), never the
   sequential generator. Keys, one pass per step: `build` (x, y, 1) with x < y once per trading pair
   (`roads.cpp:932`); (x, y, 2) once per ordered pair (`:967`); (c, u, 3) at most once per c (`:1022`); (c, pass id,
   4) at most once per c (`:1075`); `harbour` (c, t, 0) at most once per c (`roads_sea.cpp:302`); `voyage`
   (site, L, 0) at most once per harbour (`:390`). The motive code separates the four `build` uses, so no key repeats
   in a step. T6 of E − 1 draws nothing. Budget tests precede draws (I-13's after-draw refusal of a build short of
   budget is deterministic).
3. **Ordering.** No unordered container, no pointer key or pointer comparison in generation. All state is in
   `std::map`/`std::set` keyed by ids, or vectors indexed by region, cell or id. Every loop runs over ids copied
   before it (`endings`, `harbour_closings`, `voyages`) or over ordered maps. Comparators: the harbour-town sort
   (population descending, id ascending), `stable_sort` of pairs, causes and tuples, the report's routes by
   `since_event` (unique per row, R2), are strict total orders. `largest_town` keeps the first strict maximum over
   ascending ids (smaller id on ties); the keener takes x < y on equal `road_permille`; the realm road's far town is
   the max of (hops or NONE, population, −id).
4. **The path search** (`roads.cpp:106-198`). Dijkstra on an ordered `std::set` of (cost, borders, region); a node is
   relaxed only when (cost, borders, pred) is strictly smaller, so equal-key predecessors resolve to the smaller id and
   parallel border rows to the first in `(v, row)` adjacency order. Settled at most once per region; the search stops
   at the first settled target or when the settled cost exceeds `road_max_cost`; the read-back follows `pred` to 0.
   Bounded by regions × arcs. `road_search` (test seam) runs the same function with the limits lifted and classifies
   afterwards; the cost bound only cuts the search early, so the first target is the same.
5. **The open graph.** `merge_open_graph` keeps per ordered pair the smallest (cost, kind, event) in a map per
   source, offered in both directions, so `edge(u, v)` and `edge(v, u)` agree; lists ascend by v. `rebuild` compares
   the new lists by value with `open_graph()` and calls `replace_graph` only on a difference; `graph_version` is a
   counter. `PeoplesGeo::replace_graph` clears the `hops` rows without resizing the outer vector; the `candidates`
   cache does not depend on the graph. Conflict recopies `graph_` at the start of its run when the version changed,
   and conflict and roads share steps T2, T6 and Q4, with roads first, so every later subsystem of the step (alliances,
   vassalage through `reaches`) sees the same graph as conflict. No reference to a `hops` row or a neighbour list is
   held across the roads pass (the only `replace_graph` call is in `rebuild`, inside the roads' own run;
   `realm_roads` copies its `hops` row).
6. **The gate and landing** (`conflict_war.cpp`, `conflict.cpp:defence_at`). The edge, the built-way test
   (conditions 2 then 3, the base-graph `reach_from` on `base_graph_` copied at prepare) and G(r_y) are read once
   per battle from the roads' last rebuild, which precedes conflict in the step, and from conflict's own state at the
   battle; nothing read is mutated later in the step. The win draw `u_win` and the siege and sack keys are unchanged;
   the decisive counterfactuals call the same `win_chance`. With no roads view, `gate_g` is 0, `over_built_way` false
   and the formulas are 0.43.0's. The battle's causes are re-sorted and de-duplicated when the edge event is added.
7. **References across growth (P3-04 6.9).** `build`, `harbours`, `landfalls` and `try_sea` hold settlement or
   harbour references across `ctx.append` and `open_site` only where neither mutates the referenced container
   (appends do not touch settlements; `open_site` grows the monsters' sites; `harbours_` is not modified in
   `try_sea`); `endings` reads its `Route&` only before `close_route`, which copies the route before erasing it;
   `voyages` copies its harbour. `founded_on_[...]` binds a `std::map` element (stable). The lint's
   `history-held-reference` and `history-live-iteration` rules report nothing.
8. **Initialisation.** `Route`, `Harbour`, `Voyage`, `Candidate`, `RoadPath`, `OpenEdge` and `RoadsView::Edge`
   have member initialisers; `RoadsStats` arrays are value-initialised; the search vectors are filled before use.
9. **Rows.** New `relation` rows go through `State::open_relation`/`close_relation` (written in key order as every
   relation); harbour sites through the monsters' `next_site_id`/`open_site`/`end_site_seam` (id order, kind 10,
   endings 4 and 5 only). L-R8's sparse values: the engine omits a zero `landing` or `gate` row of kinds 22, 71, 85
   by a name test after `append` has checked the value count (`engine.cpp:833`), so `kind.values[i]` is in range;
   `HistoryView::load` refills missing rows inside the kind's list and at its end. Resume reads `pass` rows from the
   table; only the id map `pass_row_` uses them, so row order is irrelevant.
10. **Readers.** `road_tables_problem` is one function called by the digest (`digest_tables.cpp:821`) and by
    `HistoryView::load` (`event_catalogue.cpp:1789`), both after `order_tables_problem`, with the same rows; the view
    calls `read_history_tables` first (P6-01 audit item 3), so the digest's earlier reads of the `region` and `pass`
    tables give the first error in both. Messages are built from integers only. Lookups in `RLog` test the event row
    before indexing.
11. **Inspection.** Timeline, report, browser and markers read stored rows into ordered containers; the Bresenham
    links (`draw_road_links`) are integer with fixed tie directions; harbour glyph and offsets are constants.
12. **Data and flags.** `game/data/history/roads.toml` and the race fields are integers and strings;
    `worldgen/CMakeLists.txt` only adds sources; no compiler flag changed.
13. **Lint.** `python3 -B tools/lint/determinism_lint.py --self-test`: 26 snippet files, 0 failures. Plain run: 223
    C++ files, 16 CMake files, 0 findings. No rule added: no finding shows a new pattern worth banning.
14. **Runs.** With the existing `linux-gcc-release` and `linux-clang-release` builds (read-only), seeds 1, 13 and 107
    at 1024 and a second run of seed 13: each world's SHA-256 is identical across the two compilers and across the two
    runs. Seed 13 holds 12 roads, 13 harbours, 6 voyages, 2 sea routes, 7 abandonments and 16 non-zero `landing` or
    `gate` rows; seeds 1 and 107 hold roads and gate rows but no harbour.

## Advisories

- **A1** `worldgen/src/history/conflict_war.cpp:426`, `worldgen/include/worldgen/history/conflict.hpp:778`.
  `ConflictSubsystem::gate_floored` is unused (G-1 said it would go in part 2) and restates the floor of
  `gate_battle_permille`. Harmless now; a later edit to one copy would not reach the other. Fix: delete the member.
- **A2** `worldgen/src/history/road_checks.cpp:117-130` with L-R8. `RLog::value` returns −1 for a missing row, while
  the sparse `landing` and `gate` mean 0 when missing. R11 (`landing >= 0 && ...`) and R13 (`gate > 0`) are correct
  under that convention, but a later check written as `value(e, "landing") == 0` would misread every ordinary battle.
  The name list `value_omitted_when_zero` is the one source for the engine and `HistoryView`; the Python references
  must mirror it (integration notes, last section). Fix when next touched: let `RLog::value` return 0 for an omitted
  value, using `value_omitted_when_zero`.
- **A3** `worldgen/src/history/roads.cpp:1144` and `roads_sea.cpp:191`, `:257-261`. Behaviour that the spec text does
  not yet say: a 148 is charged to the builder even when it has ended (I-7, L-R7; spec 8 says the first alive of
  builder and partner, else the world); a harbour town must lie in a region its realm holds and the town is the
  largest with a motive (R-H1, R-H2); `harbour_closings` aborts generation when a closing event is 0 or older than
  the opening. All deterministic; the abort is unreachable while every owner change goes through
  `State::set_region_owner` with its event. For the spec's as-built revision.
- **A4** `worldgen/src/history/roads.cpp:208`, `:673`, `:734-750`, `:1047-1063`. Cost, not output: `towns_of` scans
  every settlement and is called by `largest_town` per region, so `pass_roads` costs civs × pass borders ×
  settlements per pass, and each `search` rebuilds two region-sized vectors. A default world's processor time is
  reported unchanged; note for the 2048 and 12,000-year cases if the history time grows.

## Blocking findings

None.

## Delta audit (c65ac0c1 to ed489ca6)

Scope: `git diff 1a2af9e9..ed489ca6 -- worldgen/src worldgen/include tools/worldgen-cli/src game/data` (engineer
commits c65ac0c1 and 7ae65bd1, lead commits 61eb4f68 and 626fa537), read against the impl notes' sections "Report
defects after tests round two" and "Fix round after the world critic (L-R10 to L-R16)". No build run (read-only
audit; the validation agent holds the build trees).

**Verdict: pass.** No blocking finding.

What was checked:

1. **`opener` on 142 (L-R12).** `road_opener` (`roads.cpp:502`) is a pure integer function of the motive (1 to 4),
   `telling` = (from + y) mod 3 (both non-negative, so `telling % 2` has no sign issue) and `hewn`; no draw, no new
   stream. `hewn` comes from `race_hewn_`, a `std::map` keyed by race id filled in `prepare` from the race record's
   `gate_defense_permille` (absent = false), which the data content hash covers. Catalogue: `opener` appended as seq 8,
   always written, so the value rows stay in seq order. The template indexes eleven words per choice by value; ranges
   0 to 10 are reached exactly.
2. **Summary pins (L-R13).** `road_pinned` (`digest.cpp:1926`) walks `events_` in ascending id twice; part 2 keys on
   a `std::set<Id>` of builders. No sort, no comparator, no unordered container; caps 8 and 4 applied in id order, so
   the selection is a function of the event table alone. Pins are `add`ed after P_O and P_F in that vector's order.
3. **`roads_by_race` (D-2).** Fixed loop over race ids 1 to 6 with `std::map::find`; report text only.
4. **`[sites]` harbour head (D-1).** Kind 10 now excluded from the origin-event branch; the head goes through
   `named`/`block_line_report_text`, the same path as `[roads]`. Report text only, deterministic.
5. **R5 and `RLog::value` (audit A2).** R5 now requires the pass row; `RLog::value` returns 0 for a missing row only
   when `value_omitted_when_zero` holds, reached only with `seq >= 1`, so `k` is never null there. Closes A2.
6. **`harbour_min_years` (L-R14).** Integer field, range 0 to 100000, in the schema and all three TOML roots; the
   filter `ctx.year() - t.founded_year >= harbour_min_years` (`roads_sea.cpp:264`) is integer, draws nothing and
   comes before the quay, motive and draw, so it changes only which towns are candidates, not stream consumption
   order within a candidate.
7. **Reason-2 `trade_broken` cites a 148 (L-R15).** `read_log` (`alliances.cpp:699`) runs before `trade_breaks` in
   both `t2` and `q4`, and reads every event id from the cursor in ascending order, so `road_ends_` is ascending and
   holds the same 148s whether the step is quiet or full. The watermark `reach_seen` is `ctx.last_event_id()` at the
   pass in which the pair passed both tests; `trade_breaks` iterates a snapshot of `trades_` keys (`std::map<Pair,
   Trade>`, ascending), so events appended earlier in the same loop raise the watermark identically on every
   platform. A break that waits for quiet budget keeps its old watermark, as ruled. Causes `{opened_event, r}` are
   ascending and unique (`opened_event <= reach_seen < r`), and `r` is an event already in the log, so every cause id
   is smaller than its event's id. The only `Trade{...}` construction (`alliances.cpp:1387`) sets `reach_seen` to the
   opening event. Resume restarts from geography, so no history state needs restoring.
8. **Harbour glyph (L-R16).** `site_glyph_offset` returns `{0, SITE_GLYPH_OFFSET}` for kind 10; integer constant.
9. **`gate_floored` removed (audit A1).** Declaration and definition gone, no remaining caller. Closes A1.
10. **General scan of the diff.** No floating point, no `<cmath>` or `<random>`, no sequential generator, no
    unordered container, no pointer-keyed ordering, no reference held across a container's growth (the `it` into
    `trades_` in `trade_breaks` is not held across `append_pair_event`/`close_trade`, which erase only the current
    key after its last use, as before).
11. **Lint.** `determinism_lint.py --self-test`: 26 snippet files, 0 failures. Plain run: 223 C++ files and 16 CMake
    files, 0 findings. No new rule: nothing in the delta is a pattern the lint could catch that it does not already.

### Advisories (delta)

- **A5** `worldgen/src/history/alliances.cpp:1297-1307`. The watermark advances only in a pass where the pair passes
  both tests. A pass where the disposition test fails (reason 1) but the break waits for quiet budget, followed by a
  recovery of disposition and then a loss of reach, cites the newest touching 148 above the older watermark, which may
  predate the dip. This is exactly L-R15's wording and is deterministic; noted so the Python reference keeps the same
  rule (watermark not advanced on reason 1) rather than "last pass in reach".
- **A6** `worldgen/include/worldgen/history/alliances.hpp:289`. `road_ends_` keeps every 148 of the history and is
  never pruned; `road_end_cause` stops at the watermark, so the cost per call is bounded by the 148s since then. Cost
  and memory only (tens of entries in a default world); prune entries below the smallest live watermark if a 12,000-year
  or 2048 case ever shows it.

### Blocking findings (delta)

None.
