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

## Round 2

Determinism auditor, 2026-12-27. Branch `p6/09e-matter-sides` at 4207d485. Change audited: `git diff 49fdac7d..HEAD -- worldgen/src worldgen/include tools/worldgen-cli/src game/data` (engine commits 771ccfef, a4beaa68, e7761bb2; generator 0.63.0 and schema 38 unchanged; nine files, all `matter*` under `worldgen/src/derive`, `worldgen/src/inspect` and the two headers; `game/data` and `tools/worldgen-cli/src` have no change). The whole diff was read, with the code around it in `matter_sides.cpp`, `matter_compose.cpp`, `matter.cpp`, `matter_checks.cpp` and `matter_index.cpp`; spec r3 head table and section 22; the impl notes "Round 2" and "Round 2 integration".

### Verdict

**PASS, with advisories.** No defect. Nothing added in round 2 can give different world bytes, report text or dossier text on another compiler or platform, or between two runs. Read and lint only: nothing was built, tested or generated.

### Lint

- `--self-test`: passed, 27 snippet files, 0 failures. The lint: 371 C++ files and 18 CMake files, 0 findings. No suppression comment in the stage.
- **The lint file is unchanged.** Round 2 adds no directory and no pattern a rule would catch.

### Defects

None.

### What was checked

- **No draw, no float, no time.** The diff adds the includes `<functional>`, `<initializer_list>`, `<iterator>`, `<string_view>` only. No `float`, `double`, `<cmath>`, `<random>`, unordered container, `std::hash`, `std::sort`, `min_element`, `max_element`, `std::clamp`, `std::getenv`, `std::to_string`. No product and no division is added.
- **Containers.** New: `bond_since_` (`std::map` keyed (kind string, smaller realm, larger realm)), `parted_` (map keyed (smaller, larger) realm), `took`, `refused`, `latest` (maps keyed by realm id), `plus`, `kinds`, `held`, RL(s) (sets of ids). Every key is unique by construction; the kind string in `bond_since_` only separates `alliance` from `vassal` and is never iterated into a row. No pointer is compared or ordered; row pointers are tested against `nullptr` before every read in the new helpers (`realm_of`, `cast_out`, `dead`, `own_voice`, `host_of_cult`, V+, `bar_of`, `advocate_candidates`).
- **Order of appended things.** Sides: `merge_sides` (`matter_sides.cpp:989`) walks t ascending and s ascending, erases t and keeps the rest in order; `co_leads` of a side is in merge order, which is the `seq` order of the merged sides. Actors: co-leads follow their lead at step 4 (`matter_compose.cpp:128`); voices are appended in side order from `voice_figure`; advocates are appended last, in ending order (`add_advocates`, `:2019`), and nothing adds an actor after `assign_stances` in `finish_sides` (`:2201`), so "the last `advocates` rows" holds when `widen` and the next `assign_stances` cut them (`matter_compose.cpp:818`, `matter_sides.cpp:2096`). Targets: leads and their co-leads in side order, then role 1 in actor order (`targets_of`, `:1635`). Routes are vectors in `seq` order; a duplicate entry in a route only repeats a refused side.
- **Order-free where the scan order is not stated.** V+ (`:1547`) inserts into a set from `caused_by`, `participants` and X, so their order cannot matter. `bar_of` returns the first bar in the fixed order B1, B2 (a), B2 (b), B3, B4; which realm of RL(s) triggers it is not stored.
- **Sorted-range preconditions.** `std::set_union` of X and W (`matter_compose.cpp:775`): X is sorted and distinct (round 1), W leaves `refuge_wars` sorted and made distinct (`matter.cpp:410`); the union stays sorted, so the later `binary_search` calls over `c.x` (`matter_sides.cpp:1694` and the older ones) hold, and `c.x.front()` / `back()` are still the least and greatest id. `upper_bound` in `cast_out` (`matter.cpp:355`) is over an `of_entity` list. `binary_search` over `victims_plus` (`:1710`): assigned from a set.
- **Index arithmetic.** `for (i = declared.size() - 1; i-- > 0;)` (`matter_compose.cpp:337`) runs only when `declared` is not empty and reads `declared[i + 1]` in range. `take` tests `events_max` before each insert. Counts `taken` are at most 3 and 4. `resize(size - advocates)`: `advocates` counts only rows this object appended. All new narrowing is cast (`static_cast<int>(...)`, `static_cast<std::ptrdiff_t>(t)`, `static_cast<std::int64_t>(m.advocates)`); `MatterCoLead{rank, i + 1, seq}` widens an `int`. `dead(x)` is three values each clamped at 0; its negation in `by_dead` cannot overflow below the bound of A4.
- **References across growth.** `merge_sides` copies `lead_t` before the `push_back` and the `erase`, and leaves the inner loop at once. `add_advocates` holds `ActorOut&` only on the path that does not grow `actors`; the new row is a local pushed at the end. `stance_of` reads `m.actors[i]` and writes a copy.
- **Evaluation order.** No full expression holds two calls with side effects; `taken += take(...) ? 1 : 0` is sequenced; the two `matter_object_entity` calls in one argument list (`matter_report.cpp:516`) are pure.
- **Uninitialised data.** `SideOut::co_leads`, `co_lead_seqs`, `voice_figure`, `court_realm`, `Composed::victims_plus`, `advocates`, `MatterCoLead` and `MatterSide::co_leads` have defaults; `find_voices` resets the two voice fields of every side.
- **Reader.** The new GM9 clause (`matter_checks.cpp:398`) indexes `sides[a.side - 1]` and `endings[d.ending - 1]` after GM3 (`side >= 0`, `ending >= 1`) and GM4 (`:271`, `:302`) bound both. GM7 recomputes every row with the same `run_matters`, so V+, the bars, the merges, the voices and the advocates are checked row for row on every load with history.
- **`co_leads` at load.** `MatterResult::co_leads` is filled by `emit` in (matter, side, merge) order from `co_lead_seqs`; `matter_tables_problem` hands the caller the list of its own recomputation only after GM7 found every stored row equal (`matter_checks.cpp:591`), and `MatterIndex::load` indexes `sides[c.side - 1]` of rows that equal the recomputed ones. The dossier reads `m.actors[co - 1]` of the same rows. It cannot differ from what the stage computed unless a stored row differs, which GM7 refuses first. See A8 for the load without the inputs.
- **Kind and role names.** The 29 event kind names the diff passes to `HookFacts::kind` and `is_kind` all exist in the catalogue (`kind` fails on an unknown one). Role names read as absent when unknown, alike on every platform; the impl notes confirm them against the catalogue.
- **Text.** The wording functions of 18.1 build strings from compiled words and stored names; no locale, no number formatting beside `num`. They reach no stored byte.
- **MSVC hazards.** Lambdas with two `return` statements return one type (`Id{0}` in `end_of`). GCC builds with `-Wshadow -Wconversion -Wsign-conversion`, which covers what `/W4` reports as C4456 to C4458 and C4244/C4267 for this diff; no local of the diff has the name of a namespace-scope function it could hide. See A7.

### New comparators and choices

`std::stable_sort` only; no comparator object is added (every new sort is over pairs or plain ids with `operator<`).

| Place | Key | Ties |
| --- | --- | --- |
| W of a last refuge, `matter.cpp:410` | event id, then `std::unique` | equal elements are identical |
| takings and battles of the last war, `by_dead`, `matter_compose.cpp:310` | (−dead(x), event id) | none: the id is unique |
| realms that refused, `matter_sides.cpp:1956` | (−count, realm id), from an ordered map | none |
| realms against a monster, `matter_sides.cpp:2010` | (−latest event id, realm id) | none |

"First that holds" and "latest" choices, and what breaks a tie:

| Place | Rule | Tie |
| --- | --- | --- |
| `bond_since_`, `matter.cpp:198` | `max` of `since_event` over the rows of a pair | a maximum of integers; no choice of row |
| parted, `matter.cpp:238` | strict `e > slot.first` over two ascending scans (`vassal_freed`, then `vassal_rebelled`) | event ids are unique, so the two kinds cannot tie |
| K(a), `matter.cpp:340` | reverse scan of `of_entity`, first `artifact_cast_out` | unique ids |
| foe of a last refuge, `matter.cpp:382` | first threat realm in core order | core order is the candidate's stated order |
| end of a war, `end_of`, `matter_compose.cpp:301` | first event of W above v of four kinds | W ascending |
| the caps of 4.3.1, `:324` to `:347` | list order, counting events newly held | lists are totally ordered (above; `earlier` by descending declaration id) |
| merge target, `matter_sides.cpp:993` | the smallest earlier kept side passing the four tests | s ascending |
| pass 1 voices, `:1071`; pass 2, `:1086` | side order; candidates in the order co-leads, served realm, the order's realm, the cult's host; first alive figure not yet speaking | vectors in stated order |
| host of a cult, `:1043` | latest event per realm (ascending scan overwrites), then the smallest live realm id | ordered map |
| co-lead stance, `:1148` | first of tests 1, 2, 5 | fixed list |
| side by route, `:1829` | first route entry with no bar | route in `seq` order |
| L-E33, `allied_across`, `:1731` | a boolean over sides in `seq` order | no choice |
| want of the uncommitted, `:1838` | rows 1 to 8 in order; row 2 takes the first lead in target order | targets vector |
| ending wanted, `:1910` | first ending in `seq` order | vector |
| advocate, `:2044` | first qualifying candidate not yet taken; orders ascending id, then the sorted realms; realms tied to both parties in ascending id | total (table above) |
| heir realm in the dossier, `matter_index.cpp:613` | first realm in actor order | stored `seq` |

The side of a non-lead still reads the side of the actor it points at as assigned so far (leads and co-leads first, then actor order); that order is the stored `seq`, as in round 1.

### The round 1 advisories

- **A1 (paths no generated world reaches): worse by a little.** New and unreached in 200 worlds: a widened matter with an advocate (impl notes I-25), and the cut-and-find-again of advocates in `widen`. Advocates as such are thin (3 rows in 200 worlds). Reached by named seeds and so under any hash case that holds them: merges (21, 183), the borrowed voice (42), the caster-out (70), L-E33 (14), W (60, 87). `check-world` against the Python reference found 0 differences on 200 worlds, which is the stronger proof for the reached paths. The widening still leaves hooks, services and rumours of the first pass in place (as round 1); deterministic, and the reader repeats it.
- **A2 (spec 22 claims null tests not written): same.** `matter_kinds.cpp` still has no `fail` call and spec r3 section 22 still has the line. Every new helper tests its pointers.
- **A3 (`race_relation` has two sources): same.** Round 2 adds no second source: the new facts read `relation`, `event`, `event_participant`, `event_cause`, `faction`, `civilization` and `artifact_holding` through `HookFacts` and `MatterFacts` alone.
- **A4 (sums of stored values): better in part.** Spec section 0 now defines dead(x) as the three values and `MatterFacts::dead` clamps each at 0; section 22 still writes 2⁵² where the bound is 2⁵⁴, and there is still no clamp from above. Round 2 adds no sum over events (W only orders by dead(x) of one event).
- **A5 (`events()[e.event - 1]`): same**, now `matter_report.cpp:560`.
- **A6 (two open wars on one declaration): same.** `end_of` in 4.3.1 takes the first end above a declaration and below the next, so two declarations with one end give the end to the later one only; a defined choice.
- **A7 (the mixed `string` / `string_view` lookup): fixed.** `in_force_` is a `std::set<ForceKey>` with the default comparator and `in_force` builds a `ForceKey` (`matter.cpp:290`); `bond_since_` is looked up with a tuple of the key's own types (`:294`), `partners_` with a `std::pair<std::string, Id>` (`:420`). No heterogeneous comparison is left in the stage; `partners_` keeps `std::less<>` to no effect. What stays of A7: round 2 has been built by GCC only, so Clang (`-Wunused-lambda-capture` and its like) and MSVC `/W4` are confirmed by CI scope `stage`, not by this reading.

### New advisories

- **A8. `MatterSide::co_leads` is empty when the index is loaded without its inputs.** `MatterIndex::load` fills it only from the recomputation, which runs only when `history`, `sites` and `hooks` are all given (`matter_index.cpp:176`); otherwise `matter_tables_problem` returns before `want` exists and every side reads as having no co-lead, with no error. The dossier always passes all three (`matter_report.cpp:140`), so no compared text is touched. The viewer passes `sites_` and `hooks_` only when it has them (`gdext/src/viewer/history_state_matter.cpp:31`). `from_rows` leaves the field as given. Suggest the header says so beside the field, and P6-10 considers a flag "co-leads known" or deriving the list from stored rows (a role 10 actor of a side that is neither its lead nor routed there cannot be told from the rows today).
- **A9. `side_by_route` carries a dead switch.** `bool bars = true` (`matter_sides.cpp:1767`) is never changed, so `!bars ||` (`:1830`) is constant. Harmless and the same on every compiler; an analyser may flag it. Suggest removing it, or making it the parameter it was meant to be.
- **A10. GM9's loser clause and bar B1 are not the same rule.** The reader excuses a side's lead and voice; the engine also never bars a voice or a patron and keeps a co-lead from being the loser only for `recover` and `possess` through the holder test of the merge. A co-lead that an ending of another outcome names the loser would be written by the stage and refused by its own reader: a loud failure alike on every platform, never a different file. None in 200 worlds. Suggest the test writer pins it with a fixture, or the lead rules whether the clause excuses co-leads.

### Not reviewed in round 2

- Nothing was compiled, tested or generated (another agent holds the build slot). The Python reference, the tests, fixtures and goldens, `gdext/`, and whether the rules match the spec in meaning were not reviewed.
