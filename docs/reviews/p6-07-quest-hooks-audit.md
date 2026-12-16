# P6-07 quest hooks and placed chronicles: determinism audit

Determinism auditor, 2026-12-16. Branch `p6/07-quest-hooks` at `cdc71f9f`, change `ade55433..HEAD` limited to
`worldgen/include`, `worldgen/src`, `tools`, `game/data` and `docs/specs/schema.md` (tests not reviewed). Spec
`docs/specs/p6-07-quest-hooks.md` r2 with amendment L-H7; implementation notes `docs/reviews/p6-07-impl-notes.md`.

## Verdict

**Pass.** No blocking defect. Seven advisories, none of which changes a byte today.

Lint: `python3 -B tools/lint/determinism_lint.py --self-test` passed (27 snippet files). The full scan read 280 C++
files and 16 CMake files with 0 findings. I added no rule: nothing I found here can be caught by a pattern. The nearest
candidate, binary searches over spans that nobody checks are in key order (A3), needs a runtime check, not a lint rule.
Nothing was built. Every doubt below was settled by reading the code.

## What was checked

1. **Bit identity.**
   - No floating point and no `<cmath>`, `<random>` or `std::rand` in the new code. No draw: the stage takes no stream,
     so there are still 165.
   - No unordered container. Every map and set is keyed by integers, `std::string` or `std::string_view`.
   - Relation pointers are kept in table order and never sorted by address.
   - Every sort is a `stable_sort` on a total key:
     - candidates: rank, then (target, giver); they are unique after the duplicates rule 5.6;
     - the 9.2 order: (template, target_type, target_id, giver_type, giver_id). It is unique: a T25 floor row never
       shares a target with a regular T25 row, and floor T22 rows use only state-1 chronicles;
     - kept chronicles: (−events, id);
     - duplicates: the key, then the event id descending, with the first one scanned kept on a tie (reading 16).
   - Arithmetic:
     - d² is int64, at most about 2³³;
     - `near_cells²` is at most 2²⁰;
     - `isqrt_u64` is the project's own;
     - rank negations are int64.
   - The writers enforce contiguous ids and ascending keys (`require_next_id`, `require_next_pair`), so row order is
     defined.
   - `hook_title_valid` gives the same answer whether `char` is signed or unsigned.
   - Every narrowing is an explicit `static_cast`. The MSVC release build in CI scope `stage` is the backstop.
2. **Generator and reader agree.** Both sides build `HooksInput` from the same tables, in the same order:
   - relations sorted by primary key (`engine.cpp:266`) against `relation` read back in primary-key order;
   - holdings grouped by artifact (`artifacts.cpp:924`);
   - dungeons sorted by site (`sites_prizes.cpp:897`);
   - `resting` from the one function `derive::resting_places`, through `SiteIndex`;
   - E as P6-06 15;
   - template caps from `quest_template`, after H2 has passed.

   C5 runs before the hook checks, so the reader's T12 to T14 and T22 read stored chronicles equal to the generated
   ones. H6 rebuilds the per-template condition sets before givers are resolved, and the floor's sources are covered:
   every unpointed prize dungeon is in T25's set, and every chronicle is in T22's set. H7 uses the same n and K as the
   generator.

   I walked through every case in the brief:
   - **State at E:** every test is `ended_year`, `died`, `ruined_year` or `until` NULL, on both sides.
   - **Realm ended in the last step:** `live()` reads `ended_year` the same way on both sides.
   - **Capital 0:** no annals are written, and `seat()` falls back to `home_region`, which history always sets
     (`engine.cpp:1088`).
   - **Sites without a cell:** every `site_place` caller first checks that the site exists or is open.
   - **Giver 0:** `give()` takes the fallback.
   - **N = 0:** the candidate is dropped and counted the same way on both sides.
   - **Floor rows:** H6 and H7 hold.

   Every template writes exactly its parameter count (checked for all 25), and every typed parameter resolves or is 0.
   I found no generated world that the reader would refuse. A1 and A2 are the two places where a future change
   upstream could make this happen.
3. **The claim table of spec 6.3, against `conflict.cpp`, `conflict_war.cpp`, `alliances.cpp` and `vassalage.cpp`.**
   - Every `claims_` write:
     - 1568 (`update_strain`) and 1851 (`deed_claim`) write only to a free key;
     - 1726 (a declaration whose goal moved) writes a fresh claim, and the war row opened after it covers both claims
       through (d);
     - 1908 (`rebel_declare`) writes to a free key, since the pair was bound and the submission forgave it. A war row
       follows.
   - Every erase:
     - 1385 (`housekeeping`), 2019 (`absorb`) and `conflict_war.cpp:889` (conquest) are covered by (a);
     - 1714 (`claim_dropped`) is covered by (c);
     - every `drop_pair` sits beside an `open_relation(... "war")` with a larger event id: `declare` 1756/1757 and
       `join_war` 2135/2136. In `close_war`, `close_allies` and `withdrawals` there is no claim to drop, because
       `at_war` counts open allies;
     - `forgive` from `open_alliance` (`alliances.cpp:580`, straight after the row opens) is covered by (e) by id;
     - `forgive` from `submit` (`vassalage.cpp:420` to `431`) clears the vassal against {overlord, its allies, its
       vassals}, which is exactly the set in (f).
   - `claim_event` (1253) is the only place a kind 20 or 39 is made, and `claim_dropped` is emitted only at 1710.

   **I found no case where T18 names a claim that history no longer holds.** The other direction is by design (A6).
4. **P6-06 audit A5 is settled.**
   - `check_place_world` (`places.cpp:49`) runs before the first lookup in the spellbooks stage (`spellbooks.cpp:85`),
     the spellbooks reader (`spellbook_checks.cpp:58`, after SP2, which does no lookup), `HookFacts`
     (`hooks.cpp:48`) and both hook readers (`hook_checks.cpp:63`, `:221`).
   - `settlement_fate` and `ruin_site_of` match spec 10.2.
   - `with_prefix` maps errors to `chronicle: places: …` and `quest_hook: places: …`.
   - No other caller of `places.hpp` exists in `worldgen/src` or `gdext/`.
5. **Earlier tables cannot move.**
   - The stage runs last and writes only its five tables and meta.
   - The four new `StageContext` accessors only append to `CommittedRows`, which keeps one copy of each table
     (spec 25 item 3).
   - The content hash and `meta.stages` move, as allowed. The identity measurements in the implementation notes (seeds
     0 to 19 at 1024) agree.
6. **The 24 readings.** None contradicts the spec. Readings 2, 3, 5, 6, 7, 10, 11, 13, 14, 19 and 20 pick one of two
   possible meanings. For reading 6 (T3's `taken` is the event actually used, h.`event` when no 112 qualifies) and
   reading 11 (H4 does not check the cell of a T1 row with `site` 0), the "most literal" reference of 18.2 must make the
   same choice. Otherwise `check-world` will report a difference that is not a defect of the generator.

## Defects

None.

## Advisories

**A1. T25 writes `source_event` without checking that the event exists (`worldgen/src/derive/hooks.cpp:445` to
`447`).**
- What happens: `prize_candidate` stores `c.event = p->source_event` and the year 0 when the event is missing. Every
  other template goes through `set_event` and skips such a candidate. P6-04a 10 allows `source_event` 0 ("0 when
  none"). A prize dungeon whose best prize has `source_event` 0 would make the generator write a hook with event 0.
- Failing case: H4 then refuses the world with `quest_hook: h<id> names a missing event`, so `report` fails for it.
- Why it is safe today: a hoard is above 0 only after a `monster_raid` (`monsters.cpp:1370` to `1390`), and every
  other source gives a stored event. A change to P6-04a's sources could make it reachable.
- Fix: use `set_event` and count a skip, or fail in the generator.

**A2. T1 with no prize site writes the holding's cell unchecked (`hooks_templates.cpp:229`).**
- What happens: H4 requires `region` to resolve and, by reading 11, does not check the cell.
- Failing case: a lost holding with `region` 0 would be written by the generator and refused by H4.
- Why it is safe today: with every `derive.prizes` setting, P6-04a carries off or dens every lost relic, so the prize
  site is never 0.
- Fix: check the open holding's cell in H4 (as spec H4 asks) and skip in the generator when the region does not
  resolve.

**A3. Spans outside `PlaceWorld` have no key-order check.**
- What happens: `HookFacts` binary-searches the figures, factions, monsters, monster kinds, artifacts, artifact kinds,
  books, regions, races, gods, roads, dungeons (by site), dungeon prizes, spellbooks and event values. It also groups
  `artifact_holding` by contiguous artifact (`hooks.cpp:73` to `80`).
- Failing case: rows out of order turn a lookup into a silent "not found". An artifact whose holdings are not
  contiguous keeps only its last run.
- Why it is safe today: every producer sorts, and the reader reads in primary-key order.
- Fix: a cheap order check over `HooksInput`, as 10.1 does for `PlaceWorld`.

**A4. Chronicle rule R2 asks for a live host (`chronicles.cpp:89`), where spec 4.2 asks only cap(h) ≠ 0.**
- Why it is safe today: the result is the same while a `serves` row closes with its host (`close_relations_of`).
- A literal reference would differ only for a `serves` row that outlives its host.

**A5. `settlement_fate` S1 can return `from_site` 0 (`places.cpp:170`).** This happens when the plundered settlement
has no kind-15 ruin, and spec 9.2 says `from_site` ≠ 0 for state 3. The stage cannot reach it, because annals pass
`plunder` 0 (L-H7). A future caller could.

**A6. T18 leaves out claims that history still holds (by design, recorded for the reader of 6.3).**
- Which claims:
  - a claim between realms allied at E, made during the alliance. `best_claim` (`conflict.cpp:1602` to `1606`) does
    not test `allied`, so history can still press it;
  - claims older than `claim_years`;
  - claims on pairs bound at E;
  - claims whose target region or town the holder lost.
- Why it is not a defect: 6.3 claims only one direction, that a claim passing (a) to (g) is held.

**A7. `meta_range` and `set_meta_field` call `key.substr(6)` (`hooks.cpp:624`, `642`).** On a key shorter than six
bytes this would throw `std::out_of_range`. They are only called with `hooks_meta_keys()`, so it is safe as built.
