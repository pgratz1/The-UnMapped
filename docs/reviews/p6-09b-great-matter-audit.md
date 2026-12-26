# P6-09b the great matter: determinism audit

Determinism auditor. Branch `p6/09b-great-matter` at fa589ed1. Change audited: `git diff 908ba587..fa589ed1 -- worldgen/src worldgen/include tools/worldgen-cli tools/ci game/data worldgen/CMakeLists.txt` (generator 0.62.0, schema 37). Read in full: `worldgen/src/derive/matter.cpp`, `matter_kinds.cpp`, `matter_compose.cpp`, `matter_title.cpp`, `matter_checks.cpp`, `matter_internal.hpp`; `worldgen/src/inspect/matter_index.cpp`, `matter_report.cpp`; `worldgen/src/data/kinds_matter.cpp`; the diffs of `db/`, `stages/`, `version.hpp`, `cli.cpp` and `tools/ci/world-hashes.sh`. Spec `docs/specs/p6-09b-great-matter.md` sections 6, 7, 14.2, 14.3 and 21; rulings `p6-09b-lead-rulings.md` (L-B1 to L-B17).

## Verdict

**Pass with advisories.** No blocking finding. Nothing in the change can give different world bytes, report text or dossier text on another compiler or platform, or between two runs. This audit read code only: nothing was built or run except the lint (see "Not checked").

## Lint

- `DERIVE_DIRS` in `tools/lint/determinism_lint.py` gains `worldgen/include/worldgen/stages/matter` (L-B7). The stage has no file under `worldgen/src/stages/`: `run_matter` is in `worldgen/src/derive/matter.cpp`, which the prefix `worldgen/src/derive/` already covered, so the header is the only path that was outside. The headers of `plans`, `moods` and `creatures` were missing from the list as well and are added in the same edit. `tools/lint/README.md` lists the prefixes as they now are. No self-test case was needed: the rule and its pattern are unchanged, and `bad_derive.cpp` tests the rule under a derive path.
- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 27 snippet files, 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 368 C++ files and 18 CMake files scanned, 0 findings. No suppression comment in any file of the stage.
- No new rule: the stage shows no new pattern that a rule would catch.

## Blocking findings

None.

## What was checked, and the result

**No draw, no seed, no time.** No file of the stage includes `core/rng.hpp`, `history/draw.hpp`, `<random>`, `<chrono>`, `<ctime>`, `<locale>`, `<cmath>`, `<thread>` or `<unordered_*>`; there is no `static` or `mutable` state and no parallel step. The title's form index is `(subject + 31 * heart.region) % count` over stored non-negative ids (`matter_title.cpp:138`).

**Integer math.** No `float` or `double` anywhere in the change; the tuning and kind files hold integers and strings only. The score (`matter_kinds.cpp:61` to `:91`) is in `int64`: `events_w * n_e`, `realms_w * n_r`, `ruins_w * n_u` and `span * span_cap` are bounded by the field ranges of `FIELDS` (`matter.cpp:639`; weights at most 1000, caps at most 5000, years at most 12000) times a row count, far below 2^63; the ranges are enforced on both sources (the data schema `derive_matter_schema`, and `meta_range` with `parse_meta_value` in the reader). Every `/` and `%` has non-negative operands: `span * span_cap / e_year` only for `span > 0` with `e_year >= 1`; `might / 40` and `/ 60` after `max(0, might)`; `(E - since) / 5` after `max(0, ...)`; `map_size * great_reach_permille / 1000`; the two `%` of the title. So rounding is the same truncation everywhere. No shift, no unsigned wrap, no `size_t` stored: every count is cast to `int64` before it reaches a row.

**Sorts and choices.** Every sort is `std::stable_sort`, and each key is total or its ties are settled by a defined input order:

| Place | Key | Ties |
| --- | --- | --- |
| candidates, `matter_kinds.cpp:779` | `cand_before`: score descending, kind, subject_type, subject | none: `Build::keep` admits one candidate per (kind, subject) through an ordered `std::set` |
| X of a candidate, `:50`, `:414`, `:845`; events at a site, `matter.cpp:151`; core set, `:417`; `points_at`, `matter_compose.cpp:545` | plain integers or integer pairs, then `std::unique` | equal elements are identical, so the input order cannot show. The `points_at` sort added at integration is of this kind: its input order (hook site, target site, chronicle site, typed parameters in `seq` order) does not reach the result |
| vassals of a dominion, `matter_kinds.cpp:646` | (`since`, `a_id`) read through the row pointers, never the pointer values | table order of `relation` (ascending id) |
| `ranked_named`, `matter_compose.cpp:79` | (-count, id) | none |
| scars, `:210` | (-ruin_event, settlement) | none |
| stored events, `:243` | (-salience, id) | none |
| widening realms, `:598` | (founded_year, id) | none |
| widened events, `:630` | (event, role) with distinct events | none |
| meta keys, `matter.cpp:840` | the key string, ASCII | none (and the writer holds them in a `std::map`) |

Every "best of" loop is a strict comparison over an ascending scan, so a tie keeps the smaller id: the refuge's seat and foe (`matter_kinds.cpp:385`, `:440`), the hidden faith's town (explicit id tie-break, `:679`), K13's realm (`:823`), the record (`matter_compose.cpp:325`), and the three key steps, whose tuple keys end in (type, ref) (`:428`, `:456`, `:487`). `best` in step 1 is a pointer into `bound` used only to read the item; no pointer is compared or stored.

**Containers.** Only `std::vector`, `std::map`, `std::set` and `std::array`, all keyed by integers, integer pairs or `std::string_view`. No unordered container, no `std::hash`, no map keyed by pointer. `MatterFacts` checks the key order of every input it searches (`require_order`, `matter.cpp:117` to `:129`) and fails with a fixed text otherwise; `event_site` needs no order because the lists are sorted and made distinct. `HookFacts` (`hooks_internal.hpp`, `hooks*.cpp`) is unchanged by this stage; `of_entity` is ascending and distinct (`hooks.cpp:54`).

**The choice, the ladder and the widening (7, L-B3, L-B10).** `run_matters` walks `regular` in the total order by index; the first eligible candidate that fails the floor test is kept by position (`matter.cpp:457` to `:476`), then steps 1 to 4 in fixed order. `widen` (`matter_compose.cpp:584`) applies rule 1 over realms in (founded_year, id), rule 2 over regions in ascending id and rule 3 over the race's events then all events in ascending id, and recomputes `richness` from the rows at each step; nothing in it depends on anything but the rows. The lesser matters are taken in the same index order with ordered sets for the core test. The path is deterministic by reading; see A1 for what exercises it.

**Row order and the writer.** `emit` lays places, actors and keys by `seq` in composition order, events in ascending id (an ordered `std::set`, or the sorted vector after a widening), hooks in ascending hook id, matters by rank, and `matter_dungeon` in ascending structure id from `greats_` (built from `structure` in id order). The eight `write_matter_*` functions each call `require_next_id` or `require_next_pair` (`writer.cpp:1796` to `:1897`), so a row out of key order is a fatal error, not a different file. `matter_kind` is written from the compiled `KINDS` in number order, `forms` joined in the data's array order. The 46 meta keys go through `set_stage_meta_integer` into `std::map<std::string, std::string>` and are written in key order (`writer.cpp:149`). The stage calls only `write_matter_*` and `set_meta_integer` with `matter.` keys: it writes no earlier table. It is the twentieth entry of `STAGES` and of `STAGE_NAMES`, after `hooks`, and refuses to run unless `hooks` and `structures` ran in the same run (`matter.cpp:887`). The eight DDL statements are the last of `DDL_STATEMENTS`, so no earlier table's root page moves; all are `STRICT` with integer or text columns and no default, timestamp or autoincrement.

**SQL.** The change adds eight `INSERT` statements and no `SELECT`. The eight readers in `rows.cpp` go through `read_rows` and `WorldReader::visit_table_rows`, which appends `ORDER BY` every primary-key column `COLLATE BINARY` (`reader.cpp:738` to `:746`); every matter table has a primary key. The other tables the reader path uses are read by their existing readers the same way.

**Text reaching the database.** `title`: bytes of the data's forms and of stored names, joined by code (`matter_title.cpp`); the one case rule compares the four bytes `The ` and writes `the `; the length test is in bytes; the fallback cuts the heart's name only before a byte that is not a UTF-8 continuation byte, with the test done on `unsigned char` (`:164`), so `char` signedness does not matter. `label` is checked with `ch >= 0x20 && ch <= 0x7E`, which gives the same answer for signed and unsigned `char` (`matter.cpp:724`). Numbers in every text are `db::format_i64`. No `std::to_string`, no stream, no `printf`, no locale, no case mapping from `<cctype>`.

**MSVC hazards.** No `std::clamp`, no `std::getenv`. Every narrowing is written as a cast (`static_cast<int>` in `matter_index.cpp:182` to `:223`, `matter_compose.cpp:50`, `:57`, `matter_checks.cpp:198`, `:285`; `static_cast<std::size_t>` for every index); the remaining conversions are `int` to `int64`, which widen. `std::min` and `std::max` are called with both arguments `int64` or with an explicit template argument. No two calls with side effects share a full expression, so no result depends on evaluation order. Compilation itself was not tried (see "Not checked").

**Reader and reports.** `matter_tables_problem` recomputes with the same `run_matters` from stored rows and compares every row and count (GM5 to GM8). `MatterIndex::build` sorts integer tuples. `great_matter_section` and `matter_dossier` (`matter_report.cpp`) write rows in stored order, count through fixed arrays whose index ranges GM3 enforces before use, and use `std::set<int64>` for distinct counts; `draw_matter_rings` is integer cell arithmetic with a bounds test per cell and draws the heart last by iterating the places in reverse. `tools/ci/world-hashes.sh` now saves `<preset>-<case>.matter.txt` and compares it across presets with the other history texts, so the dossier is under the cross-compiler check.

**Build.** `cmake/`, `extern/` and the SQLite configuration block are untouched; `worldgen/CMakeLists.txt` adds the eight source files only.

## Advisories

- **A1. The widening has no generated world behind it.** Calibration reports no thin and no widened world in 200 (L-B13), so the L-B3 path at `matter.cpp:472` and `widen` at `matter_compose.cpp:584` are reached only by fixtures, and no case of `world-hashes.sh` compares their output across compilers. The code is deterministic by reading. Suggest: validation names one fixture or seed with `matter.widened` 1 in the hash cases if one exists at any map size, or P6-10 adds the line to the list of paths unproven outside fixtures (with ferry roads, the remnant rule and forced joins).
- **A2. Pointers dereferenced on an invariant held elsewhere.** `matter_kinds.cpp:207` to `:209` reads `h->state` with no null test; it is safe because `artifact_loc` returns form 0 for an artifact with no open holding and the loop has already skipped form 0 (`:204`). The same holds for `m->lair_site` at `:264` (`living_monster` passed), `u->population` at `:679` (`stands` passed), `*e` at `:734` (ids from `of_kind`) and `civ->ended_year` at `:403`. A later change to one of those helpers would turn a rule change into undefined behaviour, which differs by compiler. Suggest a null test with `fail(...)` at each, as `MatterFacts` does for its inputs.
- **A3. Two sources for four inputs.** The stage takes E from `history_params().span`, n from `context.map_size()`, `rest(f)` from `resting_places` and `structures.great` from the writer's stage meta (`matter.cpp:901`, `:938`, `:894`, `:939`); the reader takes them from `HistoryTables::end_year`, `meta.param.map_size`, `SiteIndex::resting_place` and the stored meta (`matter_index.cpp:77` to `:128`). They agree by construction, and GM7 fails loudly if they ever do not; nothing at generation time checks it. This is the two-source note of P6-06 15 again, now with two more values. No action needed while the reader runs in the gate on every hash case.
- **A4. Products are bounded by ranges, not checked.** The score uses plain `*` and `+` where the history engine uses `checked_mul` and `checked_add`. With the ranges of `FIELDS` the largest term is below 10^10. If a later stage widens a range or adds a term from an unbounded stored value, the bound should be restated in spec 21 or the helpers used. `matter_kinds.cpp:151` (`150 * d.lost`) and `:246` are bounded only by row counts, then capped by `bonus_cap`.
- **A5. `events()[e.event - 1]` in the dossier** (`matter_report.cpp:333`) assumes event ids are 1, 2, ... with no gap, as other reports do; GM4 has checked only that the event exists. Safe for any world the digest reader accepts. A lookup by id would not depend on the convention.
- **A6. A second open war on one declaration.** `long_wars` makes one candidate per `war_declared` event; when two open `war` rows share a `since_event`, `Build::keep` keeps the first in table order (`matter_kinds.cpp:42`, `:526`). That is deterministic (ascending relation id), but the heart and the two parties then come from whichever row has the smaller id, a rule the spec does not state. For the as-built spec, not a defect.

## Not checked

- Nothing was compiled or run, by the brief (another agent holds the build slot): the MSVC points above are from reading, and the three-compiler hash comparison and CI scope `stage` are validation's.
- The Python reference, the tests and the goldens were not read.
- `gdext/` (the viewer's use of `MatterIndex`) is outside the world file and was not read.
- `HookFacts`, `resting_places`, `ruin_site_of` and the existing table readers were taken as audited at P6-04 to P6-07b; the diff does not touch them.
