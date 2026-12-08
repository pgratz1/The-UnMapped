# FA-01 vassalage: determinism and spec audit

Determinism auditor, 2026-12-02. Branch `fa/01-vassalage` at `ba5fff3`. Change audited: `git diff origin/main..HEAD -- worldgen/src worldgen/include tools/worldgen-cli tools/lint game/data/history` (generator 0.34.0, schema 16, report v15, kinds 121 to 128, streams 133 to 139). Spec `docs/specs/fa-01-vassalage.md` r2, readings V-R1 to V-R26 (`fa-01-impl-notes.md`), rulings L-V1 to L-V16 (`fa-01-integration-notes.md`). Read and reviewed only; no build, test or world run (a validation agent uses the worktree).

## Verdict

**Pass with advisories.** No blocking finding: nothing found can make the world bytes differ between GCC, Clang and MSVC, or between runs. Every condition of the submission, threat, call, protection, rebellion, tribute, forfeit, defiance, weak-overlord, release, absorption and shedding rules matches the spec in direction, inclusiveness and rounding (table below). Seven advisories.

## What was checked

- **Arithmetic.** Every expression of `vassalage.cpp` and the new seams in `conflict.cpp`, `conflict_war.cpp`, `alliances.cpp`, `figures.cpp`, `pantheon.cpp`, `artifacts*.cpp`, `renaming.cpp`: `int64` only, `checked_mul`/`checked_add` on every product and sum of non-constant terms, `floor_div`. Largest product: `r × 1000` in 5.1 with `r` ≤ 2^40 × 1000, about 1.1 × 10^18, below 2^63. No floating type, no `<cmath>`, no `<random>`. `size_t` to `int64` conversions are explicit casts. Temper indices are checked to 0..4 before they index a record (`record`, `vassalage.cpp:202`).
- **Draws.** Seven streams, appended to `streams.hpp` in the spec's order (139 in all). Every draw is keyed: 133 through the free `draw(key, start(w), w, L, 0)` with `start(w)` = `ctx.event_year(war)` (`vassalage.cpp:378`), so an ending that waits for a quiet budget draws the same value; 134 to 139 through `ctx.draw` at Y with the keys of 13.1. Each (stream, year, key) is drawn at most once: a T2 runs once a year, a quiet step's start year is never a tick year, a call or protection is made once per (war, civilization). No sequential generator. Draws come after their eligibility tests, so no draw depends on how many draws came before.
- **Iteration.** `bonds_` is a `std::map` by vassal, `vassals_of_` a `std::map` of ascending vectors rebuilt from it, `answered_` a `std::set`. Every rule loops over a key copy taken first and re-checks `live_bond` per key; claims come from `claim_pairs()` (a copy, ascending) and are re-checked with `has_claim`; shedding loops over a copy of the overlord keys. `open_principal_wars` and `serving` walk `wars_`, which is in declaration order. No unordered container, no pointer key or comparison (the report's sort of `RelationRow*` compares fields). `end_war`'s budget is a `std::map` by civilization id.
- **References across growth.** `end_war` copies its `ConflictWar` (`conflict_war.cpp:834`); `rebellions`, `tribute`, `releases` and `absorptions` copy the `Bond`; the `Bond&` of `refusal`, `protection` and `weak_overlords` lives in a map node that is not erased while used (the reference in `weak_overlords` is read only inside the argument list of the `free_vassal` that erases it); `yield_settlement` passes `s.region` by value before `cede_settlements` can found a refugee settlement; `absorb` walks settlements and regions by id. `vassals(c)` returns a span into `vassals_of_`, which `rebuild()` clears: every use copies it before a call that can rebuild (`submit` step 4, `answer`). This was the one pattern not covered by the lint; it is now (see "Lint").
- **Founding.** Vassalage founds nothing. `absorb` ends the vassal through `end_civilization` after every transfer and closes its relations from a key copy (`close_relations_of`).
- **Run order and seams.** Run order as 2.1 (`stages/history.cpp`); T2, T6 and Q4 rule order as 2.1's table. Conflict and alliances read vassal state only through `VassalView` (`bound`, `bloc_members`, deterrence, the formation and call tests). It changes within a step only (a) inside conflict's own `end_war` loop (a submission), which later wars of the same loop read in `wars_` order, and (b) in vassalage's run, after conflict and alliances. Both orders are fixed by the code and identical on every platform. A war declared outside conflict's T2 (P5-11b's deed war in T3, a rebellion in vassalage's T2) is answered once and skipped by the log through `answered_`.
- **Quiet steps.** 133 at `start(w)`; `end_war` sums the needs of the winner, the loser's cost, `submit_budget` and the freed rebel per civilization before it writes (V-R3); tribute, weak, release, absorption and shedding check the vassal's budget before they write, and a waiting due leaves `next` unchanged.
- **I0 (`zero` tuning).** Every gate returns before any draw: `submits` at A6 (`vassalage.cpp:337`), `threats` at B5/B3, `rebellions` at R4, `weak_overlords`, `releases`, `absorptions` at their permilles; with no bond, `bound` is false, `bloc_members(c)` is {c} ∪ A(c) (the same set as 0.33.0's own share plus allies, summed in another order, which integer addition does not notice), the formation and call tests are unchanged, and `end_war`'s `need` map asks exactly 0.33.0's budgets. So with `zero` the history equals the build without `VassalageSubsystem` except the catalogue rows and the content hash (invariant 14). Against 0.33.0's bytes it is not equal, and is not meant to be: kind 43's `rule`, kind 92's `strength` and F3 (deaths citing the founding) change every world whatever the vassalage tuning.
- **Setters (12).** `set_alliance_seams` and `set_vassalage`; both fatals in `ArtifactsSubsystem::prepare`; deed 1's commit answers the vassals after the allies and before the figures (`artifacts_deed.cpp:166`).
- **Schema and readers.** `SCHEMA_VERSION` 16, no DDL change; `docs/specs/schema.md` has the version line, section 5's row 16, the rows of 121 to 128 (region and settlement flags equal to the catalogue's), the values on 43, 92, 62, 82 and 117, and the `vassal` relation kind with the joined `war` rows opened by 123 and 128. The catalogue matches 14.1. `vassal_tables_problem` is called with the same inputs (events, participants, values, causes, relations, ascending civilization ids and their endings, catalogue) right after `artifact_tables_problem` by both `HistoryView::load` (`event_catalogue.cpp:1546`) and `read_history_tables` (`digest_tables.cpp:766`); V13 sits in the artifact checks where P5-11b's 8.6 was, in both. So both readers give the same first error. V1 to V12 are as 15.2, with L-V1 (the first overlapping row in key order) and L-V2 (P5-03 16.4's range form).
- **Data.** `history_vassalage_schema` has the 55 fields of 13.2 in order with the stated bounds; the two data checks and `figures_blight` with their exact messages; `game/data/history/vassalage.toml` is inside every bound and passes both checks.
- **Report, timeline, browser.** Text only, integer, ordered (`std::map`, `stable_sort` with field comparators, arrays indexed only after a range check).
- **Lint.** `python3 -B tools/lint/determinism_lint.py --self-test`: passed (24 snippet files). Scan: 204 C++ files, 14 CMake files, 0 findings.

## Defects

None.

## Advisories

- **A1 (5.3, `conflict_war.cpp:884`).** In Q4 `end_war` adds 1 to the rebel's budget whenever an independence war ends with the rebel's win or a truce, also when the bond has already ended during the war (by weakness, release or shedding, V-R4), where `rebellion_ended` writes no 126. Such an ending can wait one quiet step longer than it needs. Same result on every platform. Fix: add the need only when `terms_->overlord(a) == b` (or let `submit_budget`'s sibling answer it).
- **A2 (6.4, `vassalage.cpp:917`).** The "only alive civilization of its race" count takes every alive civilization, including one founded earlier in the same step by peoples, which 2.2 calls invisible to vassalage. It can allow an absorption the spec would refuse. Fix: count only `ctx.visible` civilizations, or record the reading in the spec.
- **A3 (spec 3.3, 19).** "The quiet-step budget changes when an event is written, never what" holds for the draw of 133 only. A waiting ending re-reads A1 to A5 and the chance at the later step, so it can end in submission at one step and with the ordinary cost at the next. That is deterministic, but the spec's sentence overstates it. Fix in the as-built revision: "the draw is the same; the conditions are read when the ending is written".
- **A4 (spec 1, 5.1).** `f_hate` reaches 5000 with `rebel_hate_permille` 4000, beyond the factor range [0, 4000] that the spec gives for the chain (noted by the engineer). The product stays far below 2^63. Fix the spec's bound, or cap `rebel_hate_permille` at 3000.
- **A5 (5.1 motive 1, `vassalage.cpp:754`).** When O's only open wars are joined ones, `f_busy` applies and motive 1 can be chosen, but `open_principal_wars(O)` is empty, so the 125 cites no war. The spec is silent; the sentence still reads true. Fix: cite the largest war O has joined, or record the reading.
- **A6 (L-V6).** The 24 retired scene cases leave the edges of A1 to A6, B1 to B5, R1 to R4 and the chances at u = p − 1 and u = p without tests. This audit read them (table below), but a later edit has no test to catch a flipped comparison. Recommend a small test seam for `ConflictSubsystem` (inject wars, claims and forces) before FA-05.
- **A7 (`vassals()`, `vassalage.hpp:122`).** The view hands out a span into a vector that `rebuild()` frees at every bond change. Every current use is safe, but the API invites use-after-free (undefined behaviour, so a different result per standard library). The lint now catches the local form (below). The longer-term fix is a copy (`std::vector`) or a stable storage that `rebuild()` does not free.

## Lint

The rule `history-member-held-reference` now also covers a `std::span<...>`, `auto` or `auto&` initialized by `vassals(` that is used after a call that rebuilds `vassals_of_` (directly, or through `free_vassal`, `open_bond`, `submit` and every function of the file that reaches `rebuild()`). Files: `tools/lint/determinism_lint.py` (`_SPAN_ACCESSORS`, the pattern and the filter), `tools/lint/selftest/bad_history_vassal_span_held.cpp` (three findings and four near misses), `tools/lint/README.md`. The current code passes it.

## Condition table

`v.cpp` = `worldgen/src/history/vassalage.cpp`, `c.cpp` = `conflict.cpp`, `cw.cpp` = `conflict_war.cpp`, `a.cpp` = `alliances.cpp`. "As spec" means the comparison, the operands, their order and the rounding agree.

| Spec | Condition or formula | Code | Verdict |
| --- | --- | --- | --- |
| 3.1 | asked before the cost, not for a truce or an independence war; replaces 7.7, 22.5, 20.3 | `cw.cpp:851`, 855-866, 899-901 | as spec |
| A1 | W, L free (alive, visible, not lying low); Ov(W) = Ov(L) = 0 | `v.cpp:341` (`free_civ`, `bonds_.count`) | as spec; a bond waiting for its 126 counts as a vassal (V-R2) |
| A2 | \|Vas(W)\| < `vassals_max` | `v.cpp:345` (`>=` refuses) | as spec, strict |
| A3 | f(L)·1000 < `submit_force_permille`·f(W) | `v.cpp:351` (`>=` refuses) | as spec, strict; f(W) = 0 refuses |
| A4 | L not at war, principal or joined, with W, A(W), Vas(W), outside w | `v.cpp:355-366`, `at_war_except` `c.cpp:2035` | as spec (joined: the ally against its side's enemy, as `at_war`) |
| A5 | bs(W) + s(L) ≤ `bloc_share_max` | `v.cpp:232-234`, 368 | as spec, inclusive; bs capped at 1000 |
| A6 | `vassals_max` > 0 and `submit_permille` > 0 | `v.cpp:337` | as spec, first, no draw |
| 3.1 r | f(L)·1000 div max(1, f(W)) | `v.cpp:371` | as spec, floor |
| 3.1 f_weak | (sfp − r)·1000 div sfp | `v.cpp:372-373` | as spec; > 0 by A3 |
| 3.1 w, f_disp | clamp((d − min)·1000 div (full − min), 0, 1000); floor + (1000 − floor)·w div 1000 | `v.cpp:236-243` | as spec; a negative numerator floors then clamps to 0, same as the spec |
| 3.1 p | chain(submit; f_weak, f_disp, overlord temper τ(W), vassal temper τ(L)), cap `submit_max_permille` | `v.cpp:374-377`, chain `v.cpp:136-148` | as spec: order, 10^6 bound, cap after |
| 3.1 draw | stream 133 at start(w), key (w, L, 0) | `v.cpp:378-379` | as spec |
| 3.2 | claims ascending (a, b), live re-check | `v.cpp:951-953` | as spec |
| B1 | a, b free; neither a vassal; b not at war with a, A(a), Vas(a); a, b not allied | `v.cpp:956-969` | as spec |
| B2 | Y ≥ founded(b) + `shelter_years` | `v.cpp:971` (`<` refuses) | as spec, inclusive |
| B3 | \|Vas(a)\| < `vassals_max`; bloc test (a, b) | `v.cpp:972` | as spec |
| B4 | rb = (f(b) + Σ f(z), z ∈ A(b) ∪ Vas(b), z ≠ a, not allied with a, reaches(z, a))·1000 div max(1, f(a)) < `threat_force_permille` | `v.cpp:976-992` | as spec, strict; helpers deduplicated, ascending |
| B5 | `threat_permille` > 0 (and `vassals_max` > 0) | `v.cpp:947` | as spec |
| 3.2 p | chain(threat·I div 1000; f_weak, f_disp(d(a, b)), τ(a), τ(b)), cap `submit_max_permille`; stream 134 (a, b, 0) at Y | `v.cpp:993-1001` | as spec |
| 3.2 | once per b per step | `v.cpp:956` (`bonds_.count(b)` after a submission) | as spec |
| 3.3 1-7 | 121 at R*(V), cause; row; forgive {O} ∪ A(O) ∪ Vas(O) ascending, z ≠ V; free Vas(V) `how` 3; footholds; credit −`submit_memory`; bond (next = Y + `tribute_years`) | `v.cpp:393-437`, `open_bond` 299-308 | as spec, in order |
| 3.3 Q4 | V 1, +1 when 3.4 writes; each freed u 1; with the ending's own needs; the whole ending waits | `v.cpp:382-391`, `cw.cpp:521-549` | as spec |
| 3.4 | regions held by O with a standing settlement of V (visible or not), not V's capital's region; most settlements, then most people, then smallest id; one 40, no region moves, `wronged` | `c.cpp:1901-1938`, `cede(..., false)` | as spec |
| 4.1 | due: T2 Y ≥ next, Q4 Y + L − 1 ≥ next; k = 1, or 1 + (Y + L − 1 − next) div `tribute_years` | `v.cpp:795-799` | as spec |
| 4.1 n | P·`tribute_permille` div 1000 · temper(τ(O)) div 1000 · k, P over seen settlements; last refuge pays none | `v.cpp:800-805` | as spec, each floor in the spec's order |
| 4.1 | n > 0: Q4 budget or the due waits (next unchanged); next += k·`tribute_years` also when n = 0 | `v.cpp:806-820` | as spec |
| 4.2 log | cursor to last id ascending; `answered_` skipped and erased; protection, defence calls, attack calls | `v.cpp:527-569` | as spec |
| 4.2 made | V free, V ∉ {a, b}; not at war with e; not allied with e; war open; reaches(V, e); Y ≥ founded(e) + `shelter_years` | `v.cpp:607-610` | as spec (+ a live bond) |
| 4.2 f1 | `call_weary_permille` when last_war_end(V).year ≥ Y − `call_weary_years` | `v.cpp:614-616` | as spec, inclusive; needs a last war end (V-R9) |
| 4.2 f2-f4 | max(0, 1000 − busy·open_wars(V)); call temper τ(V); max(floor, min(1000, 1000 + d(V, partner))) | `v.cpp:617-621` | as spec |
| 4.2 p | chain(defend or attack; f1, f2, f3, f4), cap 1000; stream 135 (w, V, 0) | `v.cpp:622-624` | as spec |
| 4.2 motive | smallest f_k < 1000, the smaller code at a tie, 0 none | `v.cpp:636-642` (strict `<` keeps the smaller code) | as spec |
| 4.2 counted | 0 for motives 1, 2; else 1; causes w, bond, weary event (motive 1) ascending, unique | `v.cpp:648-652` | as spec |
| 4.2 forfeit | P·`forfeit_permille` div 1000; last refuge none; 122 (n, 0, 1, telling 0), counter advances; levy | `v.cpp:661-675` | as spec |
| 4.2 then | grudge `refuse_grudge`; credit −`refuse_memory`; defiance += 1; ≥ `defiance_max` > 0: town, then 0 | `v.cpp:676-687` | as spec |
| 4.3 made | O ≠ a, free, not at war with a, not allied with a, war open, reaches(O, a), open_wars(O) < `vassal_wars_max` | `v.cpp:574-578` | as spec, strict |
| 4.3 p | σ = min(1000, (f(O) + f(b))·1000 div max(1, f(a))); chain(protect; busy, protect temper τ(O), σ); stream 136 (w, O, 0) | `v.cpp:579-586` | as spec |
| 4.3 not joined | abandoned_until = Y + `abandoned_years`, abandoned_war = w | `v.cpp:597-600` | as spec (a call that is not made sets nothing) |
| 4.4 | seen settlements of V, not the capital, in a region of front(O, V) not held by V or with ≥ 2 standing settlements of V; most populous, then smallest id | `c.cpp:1943-1966` | as spec (the front is ascending, so `binary_search` is valid) |
| R1 | Y − since ≥ `rebel_min_years` and Y ≥ barred_until | `v.cpp:708` | as spec, inclusive |
| R2 | V, O free; V not attacking; not serving(V, O) (+ not at war with O, V-R6) | `v.cpp:711-713`, `serving` `c.cpp:1849` | as spec |
| R3 | reaches(V, O) and rebel_goal ≠ 0 | `v.cpp:715` | as spec |
| R4 | `rebel_permille` > 0 | `v.cpp:692` | as spec |
| 5.1 F_O, r, f_str | f(O) div max(1, wars(O)); f(V)·1000 div max(1, F_O); min(cap, r·1000 div `rebel_force_permille`) | `v.cpp:718-722` | as spec |
| 5.1 f_busy, f_hate, f_aband | wars(O) > 0; 1000 + hate·min(1000, max(0, −d)) div 1000; abandoned_until ≥ Y | `v.cpp:723-729` | as spec; 0 means none for abandoned_until |
| 5.1 p | chain(rebel·I div 1000; f_str, f_busy, f_hate, f_aband, rebel temper τ(V), overlord temper τ(O)), cap `rebel_max_permille`; stream 137 (V, O, 0) | `v.cpp:730-735` | as spec |
| 5.1 motive | 5 corrupt, then 6 abandoned, then the largest factor > 1000 among (f_busy, f_str, f_hate, temper), smaller code at a tie | `v.cpp:739-752` (strict `>`) | as spec |
| 5.1 writes | 125 causes by motive; credit −`rebel_memory`; `rebel_declare`; alliances' answer; own 4.2 and 4.3; `answered_` | `v.cpp:753-776` | as spec (A5) |
| 5.2 | claim (20 or 39) caused by the rebellion, then the declaration, `independence` | `c.cpp:1872-1897` | as spec |
| 5.2 costs | rebel win: none; overlord win: 20.3; truce: none; never `submits` | `cw.cpp:851-866` | as spec |
| 5.3 | win: 126 `how` 0; truce: `how` 1; overlord win: barred_until = Y + `rebel_bar_years`, defiance 0, abandoned 0; after the costs, before the ally closing | `v.cpp:439-460`, `cw.cpp:918-920` | as spec (A1) |
| 6.1 | V ended: drop; O ended: 126 `how` 0 if conquered by V, else 2, cause E; Q4 budget or wait with the bond closed | `v.cpp:492-524` | as spec |
| 6.2 | weak when f(O)·1000 < `weak_force_permille`·f(V); not weak resets; Y − weak_since ≥ `weak_years` frees `how` 4 | `v.cpp:825-856` | as spec, strict and inclusive as written |
| 6.3 | Y − since ≥ min; d(O, V) ≥ min; not serving; p = chain(release; temper τ(O)), Q4 min(1000, p·L); stream 138 | `v.cpp:859-890` | as spec |
| 6.4 | Y − since ≥ min; f(V)·1000 ≤ `absorb_force_permille`·f(O); same race or d(O, V) ≥ min; not the race's only realm; no open war; p as 6.3; stream 139 | `v.cpp:893-932` | as spec, inclusive (A2) |
| 6.4 writes | 127 at R*(V), V's capital; transfers, `end_civilization`, relations closed, claims and strain dropped | `v.cpp:933-942`, `c.cpp:1984-2014` | as spec |
| 7.1 | members: {O} ∪ M(O) for a vassal, else {c} ∪ M(c); M = A ∪ Vas ∪ Vas(A); ascending, distinct; bs = min(1000, Σ s) | `c.cpp:603-623` (`bloc_members`), `v.cpp:223-229`, `a.cpp:463`, 477 | as spec |
| 7.3 | O ascending with Vas(O) ≠ ∅, A(O) = ∅, bs(O) > `bloc_lapse_share`; smallest s, then larger id; Q4 stops at a vassal without budget | `v.cpp:1008-1035` | as spec, strict |
| 8.1 | bound: Ov(a) = b, Ov(b) = a, Ov(a) = Ov(b) ≠ 0, b allied with Ov(a), a allied with Ov(b); used by claims, tension, declarations, deed targets, ally calls | `c.cpp:1840-1847`; uses `c.cpp:1537`, 1587, 1638, 1773, 1793; `a.cpp:848` | as spec |
| 8.2 | no formation when either is a vassal; origin alliances unless bound | `a.cpp:1232`, 1198 | as spec |
| 8.3 | deterrence gains Vas(b) under the allies' conditions; fear reads 7.1 | `c.cpp:1204-1211`, 1473 | as spec |
| 9.1 | `rule` by fixed key table; stage check message | `renaming.cpp:152` | as spec (V-R14 prefix) |
| 9.2 | 1 + (dead ≥ strong) + (dead ≥ great) | `figures.cpp:2038` | as spec, inclusive |
| 10 F3 | death with `how` ≠ 2 by a deed of kinds 117, 119, 121, 125, 126, 127 cites the founding | `figures.cpp:1375` (exile is the only `how` 2) | as spec |
| 14.1 | `telling` = n mod 3 of the kind's earlier events; forfeit 0 with the counter advanced | `v.cpp:258-262`, 666 | as spec |

## Files

- `docs/reviews/fa-01-vassalage-audit.md` (this report).
- Lint (uncommitted with this report, see below): `tools/lint/determinism_lint.py`, `tools/lint/selftest/bad_history_vassal_span_held.cpp`, `tools/lint/README.md`.
