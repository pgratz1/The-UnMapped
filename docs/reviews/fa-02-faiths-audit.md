# FA-02 faiths: determinism audit

Determinism auditor, 2026-12-03. Branch `fa/02-faiths` at `d135a30`. Change audited: `git diff 6ee1dc9..d135a30 -- worldgen/src worldgen/include tools/worldgen-cli game/data tools/lint` (generator 0.36.0, schema 17, report v17). Spec `docs/specs/fa-02-faiths.md` r2 (sections 2 to 8, 10, 12 and 16), readings F-I1 to F-I14 (`fa-02-impl-notes.md`) and lead rulings L-F1 to L-F4 (`fa-02-integration-notes.md`). I read the code and did not build it or run tests or worlds, because validation was using the worktree. I ran the lint and extended it (below).

## Verdict

**Pass with advisories.** I found nothing that can make world bytes or report text differ between GCC, Clang and MSVC, between thread counts or between runs. There are three advisories.

## What was checked

- **Streams and keys.** The three new streams are appended after the 139th (`core/streams.hpp`, 142 in all) and after `HIDE` in the subsystem's key table (`pantheon.cpp` `STREAM_NAMES`, `pantheon_internal.hpp`), so no earlier key moves. Each new draw is keyed and taken once per key and year:
  - `cult_spread` (k, a, 0) (`pantheon_cults.cpp` `spreads`): the realm loop visits each a once per following and step, and stops at `spread_step_max`. Raising the cap therefore adds draws for later a without changing any key that was already drawn.
  - `convert` (k, c, 0) (`pantheon_faiths.cpp:178`): drawn once per pair, from the copied `cult_in` pair list.
  - `go_under` (k, c, 0) (`:246`): drawn once per suppression of (k, c). The suppression closes `cult_in`(k, c), and only `spreads` can reopen it, and only in a later step. The dark-deed path (artifacts, which run after the pantheon) needs an open `cult_in`, so it cannot suppress the same pair again in that year.
  - `uncover` (k, u, 0) (`:358`): drawn once per open row per step. A row opened in the same step is too young (`uncover_min_years` is at least 1).
  - The refuge name uses stream 112, keyed by the fresh site id.
  - `history-sequential-rng` is clean.
- **When draws happen.** Every gate on world state comes before the draw it controls: the return bar and the Q4 budget for a spread; conditions 1 to 4 and `convert_permille` 0 for a change of faith (F-I5); status 3 and `hidden_towns_max` 0 for going under; visibility, hostility, age and the Q4 budget for an uncovering. Going under draws before its town loop, and the Q4 budget stops only that loop (spec 16). Because every draw is keyed, a draw that does not happen leaves no trace.
- **Order.**
  - The spread snapshot S_k is a `std::set`. `links()` lists partners in ascending order, then the overlord and the vassals, then `stable_sort`s by civilization id, so a partner keeps its own event.
  - The towns for going under are the temple towns in temple order (pushed in ascending site order), then the rest by (population descending, id ascending).
  - `hidden_endings`, `uncoverings` and `end_cult` each copy `hidden_` (an ordered map) before they close any row.
  - Refuges end in the key order of `refuges_`, read from a copied id list.
  - `faith_moved_` is a `std::set` cleared at each run. `hidden_by_settlement_` is rebuilt from `hidden_` in (k, u) order.
  - Relation rows are written after a total `stable_sort` on (a_type, a_id, b_type, b_id, kind, since) (`engine.cpp:263`). A tie would need two `hidden_in` rows of one (k, u) opened in the same year, which cannot happen.
  - There is no unordered container, pointer comparison, floating type, `<cmath>`, `<random>`, clock or thread use.
- **Arithmetic.**
  - `factor()` (`pantheon_faiths.cpp:53`) clamps to 10^6 before each `checked_mul`, so the largest product is 10^6 × 4000.
  - The adoption chain (`pantheon_cults.cpp`) works the same way.
  - `over_step` computes `checked_mul(p ≤ 1000, L ≤ 12000)`.
  - The regard margin uses `checked_add`.
  - Every `telling` is a sum of positive ids taken mod 3.
  - Temper indices are range-checked.
  - All `size_t`/int64 casts are explicit.
- **Held references.**
  - `change_faith` keeps `const Settlement& t` across `append`, `open_relation` and `open_site`. None of these grows the settlement vector, so this is safe and the lint's rules are satisfied. The `faith_of_` iterator `f` is read before `faith_of_[c]` is assigned, and map iterators stay valid anyway.
  - `uncoverings` copies `region` and `god` before `append` and `open_site`, and uses `cell` (an optional held by value) afterwards.
  - The refuge and the temple are opened through `next_site_id` and `open_site` with no `Site&` held.
- **GodState index (P5-08 audit A2).** `GodState::def` is an index, and every read goes through `acts_of()` (`pantheon.cpp:281-289`). No `GodActs*` and no `&defs_` remains in the library (grep). `defs_` is not changed after `prepare`, so the references `acts_of` hands out for one call are stable. Closed.
- **Resume and per-step state.** Resume (`inputs.cpp`, P3-04 16.3 Y2) restarts the history from a world stopped at chronology and loads no subsystem state. `hidden_`, `refuges_`, `faith_moved_` and `hidden_by_settlement_` are members of a `PantheonSubsystem` built fresh in each `history_stage` call, and the run rebuilds them, so a resume cannot see a different Moved set, hidden row or pending ending. A pending ending (an ending event older than the row) is re-evaluated by state at every step and the finish, with no draw.
- **Q4 and T6.**
  - Q4 multiplies only probabilities, capped at 1000.
  - The budget is checked against the charged civilization: c for 106 and 129, o for 131, c for 130 (through the pair loop's check).
  - The T6 finish runs endings, temples and hidden endings with no draw.
- **Readers.** `faith_tables_problem` is called with the same inputs after `vassal_tables_problem` in both `HistoryView::load` (`event_catalogue.cpp:1562-1575`) and `read_history_tables` (`digest_tables.cpp:770-783`). The amended site checks (a kind 7 may also originate from a 131, refuge ending 7) are in the shared `monster_tables_problem` and `pantheon_tables_problem`. So F1 to F10 give the same first error in both readers. The checks run in a fixed order (value ranges, relation rows, sites by id, events by id). The `RelationRow*` vectors are used only for lookup, never for order.
- **Report, digest, timeline, browser.** Sorts are by ids or by (rank, id) with `stable_sort` over vectors already in key order. The stats use `std::set`, `std::map` and fixed arrays. Numbers print through the existing locale-free formatters. The new templates are ASCII. The timeline's four reads walk `relations_` in key order and sort and dedupe their output.
- **Data.** The new fields are optional with code defaults, and the check `pantheon_hidden` is added. Occasion row 15 is appended after row 14, so earlier occasions keep their order.
- **Lint.** `--self-test` passed (25 snippet files). The scan covered 206 C++ files and 14 CMake files with 0 findings. **Extended:** `history-member-held-reference` now covers the span from `hidden_in(` (`_SPAN_ACCESSORS`, into `hidden_by_settlement_`, which `rebuild_hidden_index()` clears). I added the fixture `tools/lint/selftest/bad_history_hidden_span_held.cpp` and updated `tools/lint/README.md`.

## Defects

None.

## Advisories

- **A1 (a temper of −1, `pantheon_cults.cpp:433` against `pantheon_faiths.cpp:57`).**
  - **The mismatch.** The P5-08 lambda used for adoption and suppression maps τ = −1 (no reign) to 1000. The new `temper_factor` used for a change of faith and an uncovering maps it to `steady`, as spec 1 requires for every temper record. In the shipped data `steady` is 1000 for both `temper_adopt_permille` and `temper_suppress_permille`, so no shipped world differs, and both mappings are deterministic.
  - **The risk.** A fixture whose `steady` is not 1000 would make an uncovering and a suppression in a realm with no reign weigh the same temper record differently. The spec's 5.1 also reads −1 as `steady` for adoption.
  - **Fix.** Use one helper in both places, or have the as-built spec state that P5-08's paths keep 1000.
- **A2 (`DivineView::hidden_in`, `pantheon.hpp:94`, `pantheon_faiths.cpp:426`).**
  - **The risk.** The span points into `hidden_by_settlement_`, which is cleared and rebuilt at every change of a hidden row. A future reader (FA-03 or FA-04, per spec 2.2) that kept it across a suppression, a closing or an uncovering would read freed memory. That is undefined behaviour, and whether it shows depends on the allocator. There is no caller today.
  - **Mitigation.** The lint now reports such a span inside its own file. A caller in another subsystem's file can only hold it across a pantheon call indirectly, which the rule does not see.
  - **Fix.** Return a `std::vector`, or document the lifetime on the virtual. Keep an eye on it in FA-03 and FA-04.
- **A3 (hidden ending rule 1, `pantheon_faiths.cpp:323-324`).**
  - **The gap.** A settlement that is not standing with `ruin_event` 0 (status `faded`, which `set_settlement_status` leaves without a ruin event) gives `ev` 0, so its row never closes. Since P5-06 every ruin stays and nothing sets `faded`, so this cannot happen in a current world, and it would be deterministic if it did.
  - **Fix.** Fail loudly on that case, or record it in the as-built spec.

## Earlier advisories

| Source | Status |
| --- | --- |
| P5-08 audit A2 (`GodState::acts` points into the subsystem) | closed (`GodState::def`, `acts_of`) |
| FA-01 A7 (`vassals()` span) | open, deferred to FA-05; the lint rule still covers it |
