# FA-03 the six guilds: determinism audit

Determinism auditor, 2026-12-05. Branch `fa/03-guilds` at `71babcd`. Change audited: `git diff origin/main...HEAD -- worldgen/include worldgen/src tools/worldgen-cli tools/lint game/data` (generator 0.37.0, schema 18, report v18). I read spec `docs/specs/fa-03-guilds.md` r1 (sections 3, 4 to 8, 10.1, 12, 15 and 17), readings F-I1 to F-I16 (`fa-03-impl-notes.md`) and rulings L-G1 to L-G11 (`fa-03-integration-notes.md`). I read the code, ran the lint, and compared the bytes of the generated worlds across compilers and thread counts (below). I did not rebuild, reconfigure or run `ctest`.

## Verdict

**Pass with advisories.** I found nothing that can make world bytes or report text differ between GCC, Clang and MSVC, between thread counts or between runs. There are four advisories. None of them changes output today.

## What was checked

- **Streams and keys (143 to 150).**
  - The eight new streams are appended after `hist.pantheon.uncover` (`core/streams.hpp`, 150 in all), in the order of spec 10.1. The subsystem's key table `STREAM_NAMES` (`guilds.cpp:40`) follows the same order, so no earlier key moves.
  - Every key is built from stored ids or a loop counter. None comes from a container position or an iteration count:
    - `found` (s, 0, 0) and `place` (s, 0, 0) use the guild kind. Each is drawn at most once per step and kind. A kind is founded once.
    - `name` (s, t, 0/1) uses t = 0 to 15. It is drawn only at the founding.
    - `house_name` (h, t, 0) uses h = `next_site_id()`, which is unique per house.
    - `grow` (g, c, 0): the realm loop over `reach()` is a set copy, so it visits each c once.
    - `spread` and `word` (g, a, 0): the a-loop visits each realm once. The two keys are on different streams.
    - `drive` (g, c, 0): one c-loop. The loop stops for g after a success.
  - The engine runs T1 to T7 in every tick year, so T4 and T6 both run in the year E - 1 (advisory A1). Only `place` could be drawn in both, and today it cannot (see A1).
  - `history-sequential-rng` is clean. Every draw is keyed.
- **When draws happen.** Every gate on world state comes before the draw it controls, as spec 17 requires:
  - the budget (`budget`, Q4 only) for found, grow, spread, word, drive and house moves;
  - the candidate and place for `found`;
  - an empty T for `grow`;
  - "no motive" for `drive`.
  - The one exception is 4.3's `place` draw, which comes before its budget test, as spec 4.1 says.
  - A skipped draw leaves no trace.
- **Order.**
  - Each rule copies the guild ids from `guilds_` (a `std::map`) before its loop.
  - `closings` copies `chapters_` before closing any row.
  - `reach()` returns a sorted copy built from a `std::set`.
  - The spread snapshot S is taken before the realm loop.
  - Civilizations and settlements are scanned by id up to a count taken first.
  - `living_figures()` is copied before founding.
  - Ties on "most populous" go to the smallest id, through a strict `>` in ascending scans (`seat_of`, `wild_place`, growth, house moves).
  - Comparators:
    - candidates sort by (a desc, b desc, id asc), a total order;
    - `links()` uses `stable_sort` by civ, and the civs are unique after the de-duplication;
    - causes are sorted and made unique;
    - the report's realm list sorts by (count desc, id asc);
    - `open_chapters` sorts by settlement, which is unique per guild among open rows.
  - Relations go through the engine's total-order write.
  - The reader checks read census rows in primary-key order (settlement, year), and `lower_bound` relies on that order.
  - There is no unordered container, pointer key or pointer comparison, floating type, `<cmath>`, `<random>`, clock, locale or thread use in the new code.
- **Arithmetic.**
  - `checked_mul` is used for `E * open_permille` and `E * late_permille` (`guilds.cpp:525`), for `drive_permille * motive factor`, which is then clamped to 10^6 and then to 1000 (`:1026`), and for `over_step` (p ≤ 1000, years ≤ 12,000).
  - The weighted draw in 4.3 sums int64 populations (at least 1 each), and W ≥ |C| ≥ 1 before the `%` (`:592`).
  - `(g + u) % 3` and similar expressions take positive ids.
  - The `size_t` casts are explicit.
  - `by_fit` (9 entries) and `by_how` (5 entries) cover their codes.
- **References and views (P3-04 6.9; FA-02 A2).**
  - The guild code never calls `DivineView::hidden_in`.
  - `VassalView::vassals()` returns a span, which `links()` copies to a vector at once (`:335`).
  - `AllianceView::partners`, `FigureView::standing`, `reign_brief`, `temper`, `ctx.event_causes` and `site_brief` all return values.
  - `ConflictSubsystem::wars()` is a const reference, iterated in `driving_out` with no call that mutates conflict.
  - `found` and `house_moves` copy the `Settlement` before any write.
  - The loop-local `const Settlement&` references in growth and the fallback scans are not held across `append`, `open_relation` or `open_site`.
  - No founding takes place inside a loop over the live lists. Founding comes last in the step, over guild kinds 1 to 6.
  - The relation rows are opened and closed outside any loop over `relations()`.
  - `figure_name` returns a view into a growing vector (advisory A2).
- **Shared id sequences.**
  - Guild factions take ids from `PantheonSubsystem::next_faction_id()`, and `add_faction_seam` refuses any other id.
  - Houses take ids from `MonstersSubsystem::next_site_id()`.
  - Founders of record take ids from `FiguresSubsystem::next_figure_id()`, which `raise_founder` checks.
  - The pantheon's loops act on kind 1 only:
    - `spreads` checks `kind != 1`;
    - `faction_god` returns 0 for a guild;
    - the other paths go through `cult_in_`, `faith_of_` or temples, which hold kind 1 rows only.
  - The shift of later ids is deterministic, as spec 17 says.
- **House move fallback (`7a81087`, L-G9; `guilds.cpp:891-956`).**
  - U accepts every open chapter whose town is standing and visible and whose owner is live and of the side. The fallback's pass 0 asks the same and also that the realm is not barred. So a town of pass 0 that holds a chapter would already be in U, and only pass 1 (any live realm) can land on an existing chapter.
  - In that case `opened` = 0 and no relation is opened, so `open_relation` can no longer be fatal and G12 reads it consistently.
  - `closed_by_.at({g, v})` is always set, because the house chapter is only ever removed by `close_chapter`.
  - The name draw (stream 146, key h') comes after the budget test.
- **End sweep and capital top-up.**
  - In T6 of E - 1 the order is: closings, house moves, 4.4 late founding, then the end sweep (spec 3.1, 8). The sweep includes the guilds just founded, as section 8 places it after 4.4.
  - In T4 and Q4 the order is: closings, driving out, house moves, capitals, growth, spread, founding.
  - Each opening is guarded by `chapters_.count` against a duplicate `open_relation`.
  - The sweep has no budget test, which is correct because it runs in T6, not Q4.
- **Guilds off (I0).**
  - `run` returns before `prepare` when `enabled` is 0, so no stream is keyed or drawn and `sync_deeds` is never called.
  - The figures changes are inert without guild events: the `guild_driven_out` branch in `read_log`, role 9 in `epithets`, and the `conflict_detail::standing` qualifications forced by the new member `standing` (the same function as before).
  - The pantheon changes are inert without kind 2 rows.
  - Measured: seed 42 at 512 with `enabled = 0` has no kind 2 faction, no event of kinds 132 to 135, no `chapter` row, no kind 8 site and no role 9 figure.
- **Reader checks G1 to G12.** One function, `guild_tables_problem`, is called by both readers (`event_catalogue.cpp:1608`, `digest_tables.cpp:799`) straight after `faith_tables_problem`. Both pass the same tables (events, participants, values, causes, relations, factions, sites, figures, settlements, census in key order, guild kinds), so the first error is the same in both.
- **Schema (hard rule 7).**
  - `SCHEMA_VERSION` is 18.
  - The `faction` DDL gains `subkind` and the writer binds it as ?14.
  - `guild_kind` is appended to `DDL_STATEMENTS` (41) and written in id order through `require_next_id`.
  - `GENERATOR_VERSION` is 0.37.0.
  - `docs/specs/schema.md` has the row for version 18.
  - The proposals entry is still owed (advisory A4).
- **Report, timeline, markers, browser.** These changes are integer text only. They use ordered maps and sets, sorts with id tie-breaks, `FIT_WORDS` indexed after a clamp, and census lookups in key order.
- **Lint.** `--self-test` passed (25 snippets). The scan found 0 findings in 211 C++ files and 14 CMake files. I found no new pattern class worth a rule: the only stale-view hazard (A2) is a single accessor with one caller that copies at once, which a lexical rule would not catch reliably. No lint change.

## Byte comparison

Worlds written under `~/.cache/the-unmapped/out/fa-03-audit/`, with `--data` set to the checkout's `game/data`. The binaries were the existing `linux-gcc-release` and `linux-clang-debug` builds at 0.37.0, built after the last source change.

| Case | gcc `--threads 1` vs gcc `--threads 4` vs clang-debug `--threads 4` | Guilds / events 132 to 135 / chapters / houses / founders of record |
| --- | --- | --- |
| seed 42, 512 | world.db and full history report identical | 6 / 92 / 83 / 15 / 1 |
| seed 7, 512, `--monster-pressure high` | identical | 6 / 65 / 62 / 9 / 2 |
| seed 105, 1024 | identical | 6 / 139 / 138 / 7 / 1 |
| seed 42, 512, `history.guilds.enabled = 0` (gcc vs clang, threads 4) | identical | 0 / 0 / 0 / 0 / 0 |

MSVC was not available here; the CI `compare-hashes` job covers it.

## Findings

No blocking findings.

### A1 (advisory): T4 and T6 both run in the year E - 1, so "one step per year" in spec 10.1 does not hold

- **Where:** `guilds.cpp:36`, `:363-372`, `:592`; engine `active_phase` runs `TICK_STEPS` T1 to T7 every tick year.
- **The fragility:** in E - 1, the T4 pass runs `foundings(false)` and the T6 pass then runs `foundings(true)`, both at year E - 1. Stream 144 (`place`, key (s, 0, 0)) is drawn in 4.3 by both. Today a T4 draw always leads to a founding: `budget` is true outside Q4, and C was non-empty for the draw. 4.4 then skips that kind, so the key is never drawn twice.
- **Failure scenario:** a later change adds a wait after the T4 draw, for example a new condition, or the budget applied in T4 for an E - 1 that lies in a quiet stretch. T6 would then redraw the same value. That is still deterministic, but the two draws would be correlated, which breaks the spec's "each (stream, year, key) at most once".
- **Fix:** key the T6 (4.4) draws with k = 1, or correct spec 10.1 and 17 to say why the draw cannot repeat. A spec-text fix in the as-built revision is enough for now.

### A2 (advisory): `FiguresSubsystem::figure_name` returns a `std::string_view` into `figures_` (`figures.cpp:655`)

- **The fragility:** the view dangles once `new_figure` (`:1066`, `figures_.push_back`) grows the vector. This is the same class as FA-02's A2 (`DivineView::hidden_in`).
- **Current use:** the only caller, `guilds_names.cpp:131`, copies it into a `std::string` straight away, after `raise_founder` and before any further figure is created. It is safe today.
- **Failure scenario:** a caller that keeps the view across a `raise_founder`, `raise_maker` or new general would read freed memory, and the bytes that reach a name or the report could then differ by allocator and platform.
- **Fix:** return `std::string`, or document "copy at once" at the declaration (`figures.hpp:172`).

### A3 (advisory): the test seam accepts more than six definitions

- **Where:** `GuildsSubsystem(PeoplesSubsystem&, GuildsTuning, std::vector<GuildDef>)`; `prepare` checks at `guilds.cpp:217-221`; the array at `guilds.hpp:205`.
- **The fragility:** `prepare` checks only that the orders are 1 to n. `by_kind_` is `std::array<std::int64_t, 7>`, so a seam with seven definitions indexes `by_kind_[7]` in `foundings` (`:521`, `:678`). That is out of bounds and undefined behaviour, which can differ by compiler.
- **Current exposure:** none in shipped worlds. The data path is guarded by `check_guilds_six` (`kinds_guilds.cpp:100`).
- **Fix:** fail in `prepare` unless `defs_.size() <= 6`.

### A4 (advisory, merge gate): the proposals entry for schema 18 is missing

- **Where:** `docs/specs/schema.md:173` cites the proposals entry "Schema 18: the six guilds (FA-03)", but `docs/design/proposals.md` has no such entry yet.
- **Why it matters:** hard rule 7 requires a proposals entry for a schema change, besides the version bump and the spec update, which are both done.
- **Fix:** the lead adds the entry at merge (FA-02's schema 17 entry was added the same way).

## Not determinism, noted in passing

- Fit 5 (`FORSWORN`, `guilds.cpp:471`) does not check status. `Standing::place_region` is set only for status 2 (F-I3), so a forsworn hero of status 1 gets no place. This is deterministic, but the test writer's reference should agree.
- L-G9 can put a sided guild's house in a town of the other side, through pass 1 onto a chapter whose closing is waiting. This is deterministic and G12-consistent, and the spec text is pending the lead's ruling.
