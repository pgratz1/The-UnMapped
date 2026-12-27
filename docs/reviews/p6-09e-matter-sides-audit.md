# P6-09e matter, sides and choice: determinism audit

Determinism auditor, 2026-12-27. Branch `p6/09e-matter-sides` at 93672dad. Change audited: `git diff 985a9565..HEAD -- worldgen/src worldgen/include tools/worldgen-cli/src game/data` (generator 0.63.0, schema 38; engine commits e8b28324, fd04c0e0, 49fdac7d). Read in full: `worldgen/src/derive/matter_sides.cpp`, `matter_links.cpp`, `matter_rumours.cpp`; the whole diff of the other `matter*.cpp`, `matter_internal.hpp`, `derive/matter.hpp`, `inspect/matter_index.*`, `inspect/matter_report.cpp`, `data/kinds_matter.cpp`, `db/`, `stages/`, `version.hpp` and `game/data`. Spec `docs/specs/p6-09e-matter-sides.md` sections 5, 14, 15, 20, 21, 22; `p6-09e-impl-notes.md`; the P6-09b audit.

## Verdict

**PASS, with advisories.** No defect. Nothing in the change can give different world bytes, report text or dossier text on another compiler or platform, or between two runs. This audit read code and ran the lint only: nothing was built, tested or generated (see "Not reviewed").

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 27 snippet files, 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 371 C++ files and 18 CMake files scanned, 0 findings. No suppression comment in any file of the stage.
- Coverage: the three new sources are under `worldgen/src/derive/`, the headers under `worldgen/include/worldgen/derive/` and `worldgen/include/worldgen/stages/matter`, all already in `DERIVE_DIRS`; `inspect/` and `db/` are in `SQL_DIRS`. The stage adds no directory. **The lint file is unchanged**, and no new rule was added: the stage shows no new pattern a rule would catch.

## Defects

None.

## What was checked, and the result

**No draw, no seed, no time, no float.** The matter sources include only `<algorithm>`, `<array>`, `<cstddef>`, `<cstdint>`, `<initializer_list>`, `<iterator>`, `<limits>`, `<map>`, `<new>`, `<optional>`, `<set>`, `<span>`, `<string>`, `<string_view>`, `<tuple>`, `<utility>`, `<vector>`. No `float` or `double`, no `<cmath>`, `<random>`, `<chrono>`, `<locale>`, `<thread>`, no unordered container, no `std::hash`, no `std::clamp`, no `std::getenv`, no `std::to_string` or stream. The only `static` objects are `constexpr` word arrays in `matter_index.cpp`. No mutable shared state and no parallel step. The tuning and kind files hold integers and strings only.

**Containers and pointers.** `std::vector`, `std::map`, `std::set`, `std::array`, keyed by integers, integer pairs or tuples, or (two lookups in `MatterFacts`) by a relation kind string with integers; the string order never reaches a row, only membership and a per-key list that is sorted. Row pointers are compared only with `nullptr`. `matter_links` takes a span of `const Composed*` in rank order and never compares or orders the pointers.

**Row order and the writer.** Sides, endings and rumours are vectors built in the stated order and emitted with `seq` from 1 (`matter.cpp:679` to `:695`); links leave an ordered `std::set` of the five-column key (`matter_links.cpp:73`). The four new writers refuse a row out of key order (`writer.cpp`, `require_next_pair`, and an explicit tuple test for `matter_link`), so a wrong order is a fatal error, not a different file. The four readers go through `read_rows`, which orders by the primary key. The four DDL statements are the last of `DDL_STATEMENTS`, `STRICT`, integer columns only, no default or timestamp. A script compare of the six changed or new DDL strings in `schema.hpp` against spec 15.1: all six equal byte for byte.

**Codes against spec 15.2.** `role` 1 to 14, `stance` 0 to 10, `want` 0 to 12, place `role` 1 to 8, `reason` 1 to 8, `rule` 1 to 11, `service` 0 to 7, `seal` 0 to 2, `tie` 1 to 5, `source` 1 to 3, `open_type` 0, 3, 6, 7, `point_type` 1, 3 to 10, fifteen kinds with `floor_only` for 12 and 13: the constants in `derive/matter.hpp`, the `KINDS` table and the GM3 ranges in `matter_checks.cpp` agree with the spec. `SCHEMA_VERSION` is 38 and `GENERATOR_VERSION` 0.63.0.

**Meta keys and the reader.** The 47 fields and 25 counts are two `constexpr` tables (`FIELDS`, `COUNTS`, `matter.cpp:1008`, `:1060`) that drive the data schema, the meta keys written, their ranges on reading and the recomputation, so no field can be written without its key. `MatterTuning{}` equals the shipped `derive/matter.toml` in all sixteen new fields and `keys_bound_max` 4. The reader takes the tuning from `meta` and the kind bases from the stored `matter_kind` rows (`matter_checks.cpp:490` to `:500`), never from the shipped files, and recomputes all twelve tables and the counts with the same `run_matters` (GM7, GM8). Relaxed thresholds (2, 334, 2) are compiled, as spec 14.2 says.

**Uninitialised data.** `ActorOut`, `KeyOut`, `SideOut`, `EndingOut`, `RumourOut`, the four `db::Matter*Row` types and the index types give every member a default. The `best_key` tuples are read only after `best` is set; `nearest` only after `best`.

**Evaluation order.** No full expression holds two calls with side effects. `rows += add(...) ? 1 : 0`, `fits && ++per_side[...] <= ...` and the brace lists are sequenced. Step 6 of the actors copies `m.actors[i]` by value before `add_actor` can grow the vector (`matter_compose.cpp:138`).

**Sorted-range preconditions** (checked because the debug presets and MSVC debug iterators assert them). `std::set_union` in `matter_links.cpp:106` and every `std::binary_search` over X read `cand.x`, which `Build::keep` and `floor_candidate` sort and make distinct and which `widen` never writes; `struck` comes from a `std::set`; `naming_both` intersects two `of_entity` lists (ascending, distinct); `aggrieved` uses `upper_bound` on an `of_entity` list; `rows_of` in the reader runs after `check_seq`.

**Reader bounds.** Every index taken from a stored value is range-checked first: GM3 bounds the codes that index the report's count arrays (sizes 9, 15, 12, 13, 8, 11, 9, 4) and gives `lead`, `ending` at least 1; GM4 bounds `side`, `lead`, `voice`, `place`, `ending` by the row counts of the matter; GM9 bounds `a` and `b` of a link before the dossier reads `rows()[k.b - 1]`.

**Text.** The dossier and the report block are built from stored names, compiled words and `num`; the title rule counts the bytes `" of "` with `std::string_view::find`. No locale, no case mapping.

**MSVC hazards.** Narrowing from `std::size_t` or `int64` is cast everywhere it occurs in the diff (`static_cast<int>(i) + 1`, the index types in `matter_index.cpp`); the rest are `int` to `int64`, which widen. `std::min` and `std::max` have matching argument types or an explicit template argument. See A7 for one construct only a compile can confirm.

**Build and scripts.** `cmake/`, `extern/` and `tools/ci/` are untouched; `worldgen/CMakeLists.txt` adds three sources. `tools/worldgen-cli/src` has no change (the report code is in `inspect/`). The dossier is still compared across presets as `<preset>-<case>.matter.txt`.

## Comparators and choices

Every sort is `std::stable_sort`; there is no `std::sort`, `min_element` or `max_element` in the stage.

| Place | Key | Ties |
| --- | --- | --- |
| causes of an event, `matter.cpp:189`; partners, `:210`; hidden towns, `:348`; X of K8, `matter_kinds.cpp:590` | plain ids, then `std::unique` | equal elements are identical |
| step 2 order, `std::stable_partition`, `matter.cpp:823` | a pure predicate (two distinct years in X) | stable: the total order of the candidates stays inside each part |
| vassals of a dominion, `matter_kinds.cpp:708` (now also read whole as `aux`) | (`since`, `a_id`) through row pointers | table order of `relation`; equal keys are the same realm |
| bound keys, great keys, floor keys, `matter_compose.cpp:589`, `:620` | tuples that now start with `unreasoned` and still end in (type, ref) | none |
| links, `matter_index.cpp:276` | (a, b, tie, type, ref), the primary key | none |
| rumours by town, `matter_index.cpp:315` | (settlement, matter, seq) | none |
| meta keys, `matter.cpp:1236` | the key string, ASCII | none |

"Best of" loops, each a strict comparison over an ascending scan or an ordered map, so a tie keeps the smaller id: FAITHFUL (status, then id, `matter_sides.cpp:186`), SHIELD (`:247`), ENEMY (`:269`), VICTIM (`:284`), SUCCESSOR's seceder (explicit `civ < away`) and kin (`:328`), DARK steps 2, 3 and 4 (`:466`, `:495`, `:519`; step 4 over (d², id)), the expellers of K6 (`:654`), the foe of a service (`:1245`), the town to retake (`:1280`), the border town (`matter_rumours.cpp:112`), the cult's court (`matter.cpp:379`), K14's foe and beast (`matter_kinds.cpp:963`, `:970`), the latest race band (`matter.cpp:429`, over rows in key order), M(o) (`matter.cpp:219`, the larger event id). "First" choices read vectors in their stated order: sides in `seq`, actors in `seq`, `quest_hook` and `faction` in ascending id. The choice `pick` (`matter.cpp:734`) walks the list by index and returns at the first match.

## Overflow bounds

All arithmetic is `int64`, on non-negative operands wherever a `/` occurs, with divisors forced to at least 1 (`deaths_div`, `window`, `e_year`).

| Term | Bound |
| --- | --- |
| `n_d` (`matter_kinds.cpp:95`) | three stored values per event (`dead`, `winner_dead`, `loser_dead`), each clamped at 0 and below 2³¹, over at most 2 × 10⁶ events: below 2⁵⁴. See A4 |
| `n_d / deaths_div`, capped | at most 5000 |
| `recent_cap × max(0, window − age) / window` (`:105`) | product at most 5000 × 12000 = 6 × 10⁷ |
| S | base at most 5000 plus seven capped terms of at most 5000: at most 40000 |
| margin test `score < S(p₀) − sides_margin` (`matter.cpp:740`) | right side between −10000 and 40000; a comparison only |
| K14 `1000 × lost` against `permille × (lost + held)` (`matter_kinds.cpp:946`) | `lost` is a settlement count plus the stored `settlements` values of the secessions; in a generated world at most the settlement count, so below 10¹⁰. See A4 |
| K14 and K15 bonus | 60 × min(4, lost) + 60 and 50 × min(6, wars): at most 300 |
| d² of 9.6 and 12.5; `dark_reach_cells²`; `radius²` | at most 2 × 4096² = 3.4 × 10⁷ |
| wars sums, counts, `seq` values | row counts |

## The advisories of the P6-09b audit

- **A1 (widening unproven): worse.** Still no widened world (0 of 200, calibration). The path now also runs `assign_stances` again (`matter.cpp:806`, `:853`).
- **A2 (pointers dereferenced on an invariant held elsewhere): left as it was.** Spec 22 says the null tests were added in `matter_kinds.cpp` with `fail(...)`; that file has no `fail` call, and the sites stand unguarded at `:255`, `:311`, `:434`, `:451`. The new code does test: K2, K3, K4 and K13 in `matter_sides.cpp` (`:552`, `:575`, `:600`, `:731`).
- **A3 (two sources for an input): one more.** `race_relation` is the fifth: the stage reads the rows as written (`StageContext::race_relations`), the reader reads the table. Both are in key order (the writer refuses another order; `MatterFacts` checks it, `matter.cpp:176`) and GM7 would fail loudly.
- **A4 (products bounded by ranges, not checked): left as it was;** spec 22 restates the bounds, as asked. See A4 below for the two new sums.
- **A5 (`events()[e.event - 1]`): left as it was** (`matter_report.cpp:536`).
- **A6 (two open wars on one declaration): left as it was.** K15's exclusion reads the pair of the K8 candidate kept, so the same first-row rule now also decides it.

## Advisories

- **A1. Paths no generated world reaches.** Beside the widening: the fallback side and its ending (rule 10, `matter_sides.cpp:1363`, `:1165`; none in 300 worlds), the K7 extra without a conqueror (`:127`), and `sideless`. Ladder step 2 with the partition is reached by seed 123 only, `side_pass` by 12 seeds, a dark great matter by seed 21. All deterministic by reading, none under the cross-compiler hash. Suggest: P6-10 adds them to the list of paths unproven outside fixtures, and validation takes seeds 123, 38 and 21 into the `world-hashes.sh` cases if they are not there.
- **A2. Spec 22 claims null tests that were not written** (above). Either add the four tests or strike the line in the as-built spec. Safe today.
- **A3. `race_relation` has two sources** (above). No action while the reader runs on every hash case.
- **A4. Two new sums of stored values.** `n_d` and K14's `sec` add `event_value` rows whose size is bounded by history, not by this code; the code sums three values per event where spec 5 writes `dead(x)`, so the bound is 2⁵⁴, not 2⁵². A hand-made world with huge values would overflow in the reader as in the stage. Suggest the as-built spec states the three values, and P6-10 considers clamping each value or `checked_add`.
- **A7. One construct only a compile on MSVC confirms.** `in_force_.find(std::make_tuple(kind, ...))` (`matter.cpp:269`) looks up a `std::set<std::tuple<std::string, ...>, std::less<>>` with a tuple holding a `std::string_view`. It is standard C++20 and cannot change output, but only GCC has built this branch. CI scope `stage` settles it.

## Not reviewed

- Nothing was compiled, tested or generated, by the brief: the MSVC points are from reading; the three-compiler hash comparison and CI are validation's.
- The Python reference, the tests, the fixtures, the goldens and the test data roots (another agent has uncommitted files there).
- `gdext/` and the viewer.
- The role and value names passed to `names`, `role_first` and `value` were not checked against the catalogue (an unknown name reads as absent on every platform alike). The 56 event kind names were checked: all exist, and `HookFacts::kind` fails on an unknown one.
- `HookFacts`, `nearest_town`, `ruler_at_end`, `last_seat`, `latest_naming` and the existing table readers were taken as audited earlier; the diff does not touch them.
- Whether the rules match the spec in meaning (which side, which ending): only that each is a function of the stored rows in a defined order.
