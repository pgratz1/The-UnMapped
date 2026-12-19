# P6-07b findable floor and hook polish: determinism audit

Determinism auditor, 2026-12-17. Branch `p6/07b-findable-floor` at `bb67f8e2`, change `b031c1e3..HEAD` limited to
`worldgen/src`, `worldgen/include`, `tools` and `game/data` (tests not reviewed). Spec
`docs/specs/p6-07b-findable-floor.md` r3, sections 3, 4, 6, 8, 9 and 13; implementation notes
`docs/reviews/p6-07b-impl-notes.md`.

## Verdict

**Pass.** No blocking defect. Five advisories, none of which changes a byte today.

Lint: `python3 -B tools/lint/determinism_lint.py --self-test` passed (27 snippet files). The full scan read 280 C++
files and 16 CMake files with 0 findings. I added no rule, because nothing here is a pattern a line scanner can catch.
Nothing was built. Every doubt was settled by reading the code.

Accepted readings, not reviewed as findings: smithwork of record is offered when `smithwork` is 0; a barrow's levels
keep the as-built rule; T21's "both ends fallen" reading. The last one cannot arise: `t21` (`hooks_templates.cpp:931`)
drops a road unless one end stands, so `one_per_ruin` never sees two fallen ends.

## What was checked

1. **Arithmetic.**
   - No floating point, no `<cmath>`, `<random>` or `std::rand` in the new code.
   - Guard weights use `checked_mul` and `checked_add` (`pool`, `sites_prizes.cpp`). Their sum inside
     `history::weighted` also uses `checked_add` (`draw.cpp:47`), so a count × menace overflow is fatal, never silent.
   - `floor_short` uses `checked_add`.
   - No 64-bit to narrower conversion. The new `int` members (`Offer::source`, `tier`) only widen into `int64` keys
     and brace lists. Sizes are cast to `int64` explicitly. The iterator-range copies
     (`misses.insert(..., m.begin(), m.end())`, `census_.assign`) copy between identical element types.
     `std::array<std::int64_t, 3>{raid == 0 ? 1 : 0, dd, m.id}` (T16) only widens.
2. **Ordered containers and total orders.**
   - No unordered container, and nothing is keyed or sorted by address.
   - `FindableFloor` keeps `std::map`s for the per-pick counts and pools and `std::set`s for laid events and Given.
   - Offers: misses are sorted by `stable_sort` on (−p, source). Source codes are unique within a dungeon, so the
     order is total.
   - The pick visits `dungeons_` in vector order with a strict `<` on `std::array<int64_t, 12>`. `out.dungeons` is
     sorted by site (`finish_prizes` binary-searches it), so a full tie goes to the smallest site, as spec 4.4 asks.
   - Neighbours: region borders are doubled, sorted and de-duplicated, and summed in ascending region. Beasts come
     from `pf_.beasts()` in ascending id.
   - Indexes: capitals, faiths and casters are sorted vectors; temples a `std::map`. Census rows are sorted by
     (settlement, year), the primary key, and `record_realm` scans s's run backwards. Raids are sorted unique
     (event, monster) pairs, and `lair_raid_` takes the last, which is the largest raid.
   - Hooks: faction sets are sorted unique vectors. T21's ruins and events are `std::set`s, walked after
     `stable_sort` on the total rank (−bridges, −ended, id).
3. **Draw keys on stream 165** (`kz(in, w0, site, b, k)`, `sites_prizes.cpp:452`).
   - New keys: 5r uses (2, site, 5, 0). Floor items use (2, site, 16..20, r ≥ 0). The guard uses (4, site, 0, g) with
     g from 0 to 3.
   - Pass 1 uses (1, site, 1..15, 0) and (2, site, 1..15, 0). Tenants use (3, site, 0, 0/1). 8.4's
     (2, site, 16, 0) runs only when `floor_findables` is 0.
   - w0 4 and b 17 to 20 were unused before this stage. (2, site, 5, 0) feeds a pass-1 decision only when source 5
     yields, which needs `owner_civ` ≠ 0, while 5r needs `owner_civ` = 0.
   - Derived site ids continue after history's, so `site` never names two places.
   - The pass-1 miss rows evaluate the same (2, site, i, 0) that a forced yield later uses, for the same decision.
     That is one draw read twice, not a key reused for something else.
   - No key is used for two different decisions, and no 0.51.0 decision moved.
4. **Forced re-run equals the offer.**
   - Every draw in `lesser_rows` is keyed, and no source reads earlier rows. `out` is read only for the
     `lesser_max` break.
   - Before a pick the dungeon has fewer than `lesser_max` rows (`pick`). Each lay adds exactly one base row or one
     extra, so the `lesser_max` break never cuts a row that pass 1 kept.
   - The guard turns an inhabitant 0 into 6. The only source that reads the inhabitant tests for type 4, a cult
     (`sites_prizes.cpp:767`), so later re-runs reproduce the earlier rows.
   - 5r and source 5 build the same row: civ c, `forge_of(c)`, a/a from (2, site, 5, 0) and worth 0.
   - `lay` asserts that the forced row matches the offer with a `FatalError` (`sites_prizes.cpp:1349`). The
     reasoning above says it cannot fire.
5. **Class draw** (`floor_class`). Weight-0 classes are left out, and the result maps back through `kinds`.
   `history::weighted` never returns an index of weight 0 anyway, so leaving them in would give the same subkind.
   Arms and armour keep weight 1, so the list is never empty.
6. **Guard groups.** Groups 0 to 3 are tried in order. Groups 1 and 3 are skipped unless `floor_guard` is 2. Given is
   tested per beast, the draw is keyed by g, and the guard is set only at a dungeon's first floor item with
   inhabitant 0. `guardable` reads the same pool.
7. **Realm of record and capitals.**
   - `record_realm`: owner, else the last census owner with year ≤ Y_s, else the founder.
   - `capital`: an existence test over the events `settlement_founded`, `civ_seceded` and `capital_moved`.
   - `faith` and `temple`: existence tests, independent of order.
   - `caster`: largest `office_from`, with ties to the smallest id through the strict `>`.
8. **References across a change.**
   - `State&`, `DungeonTableRow&` and `const Pool&` point into vectors that never resize, or into `std::map`
     elements, which stay put.
   - `next_offer` returns by value, and `lay` copies the offer before it pushes to `extra`.
   - No span is held across a change.
9. **Readers.**
   - `site_tables_problem` recomputes through the same `finish_prizes`, with the tuning from meta. A missing late key
     reads 0 (`site_index.cpp`), and the four counts are bounded at 1e9.
   - F1 checks its keys in key order and F3 checks the four counts.
   - `check_hooks_input` runs in `HookFacts`, in `hook_problem` and in `chronicle_problem`. The chronicle reader maps
     its message to `quest_hook: hooks: input …`.
   - `hooks_meta_from` reads a missing late key as 0.
10. **Identity under 0.51.0 rules.**
    - With `floor_findables` 0 the 8.4 path is unchanged. The misses are still concatenated in dungeon order.
    - `force == SOURCE_FALLEN_ARMS` maps to `fallen_arms`, which behaves as `i != force` did.
    - The five hook fields read 0 when absent, which gives the old ranks, the old duplicate rule and the old caps.
    - `keep_capped` with `faction_cap` 0 counts `capped` exactly as before, and T25 rows name no faction.
11. **Build flags.** No CMake or flag change in the diff.

## Defects

None.

## Advisories

**A1. Probes from (civ, 0, 0) assume non-negative years (`sites_prizes.cpp:326` `faith`, `:339` `caster`).**
`lower_bound` starts at `since` or `office_from` 0, so a row with a negative year would be skipped silently. History
years start at 0, so this is safe today. Fix: probe from `std::numeric_limits<std::int64_t>::min()`.

**A2. The forced-row equality depends on the guard not touching any source condition.**
After a guard, a later lay re-runs `lesser_rows` with inhabitant 6. Today only `sites_prizes.cpp:767`
reads the inhabitant (type 4), so earlier rows are reproduced. The `FatalError` at `:1349` checks only the forced row:
a future source that read the inhabitant would silently change an earlier non-forced row of that dungeon. Fix: when
such a source is added, compare every row of the re-run with the previous rows plus the new one, not only the forced
row.

**A3. `lair_origin` (`sites_prizes.cpp:1050`) relies on `in.monsters` in ascending id without its own check,** and
scans all monsters on every repeat offer of every pick. Both stage and reader feed primary-key order, and `Facts`
already binary-searches the same span, so this is safe. The cost is small at the shipped `floor_findables` 4.

**A4. `check_hooks_input` runs twice on the reader path** (in `hook_problem` and again in `HookFacts`). This costs
time only.

**A5. `sites_report.cpp:241` casts `parse_canonical_u64(...).value_or(0)` to `int64`.** This is safe only because
`SiteIndex::load` has already rejected values above 1e9. If that order changes, a value above 2^63 would print
negative. Fix: share the bound or reuse the `SiteCheckWorld` counts.

## P6-07 advisories

| P6-07 | State | Where |
| --- | --- | --- |
| A1 | closed | `prize_candidate` returns false on an unresolved event, and the caller counts `hooks.skipped` (`hooks.cpp`). Every floor offer also requires `source_event` ≠ 0 (4.3). |
| A2 | closed | `t1` skips when the prize site is 0 and the region does not resolve. H4 checks a site-0 T1 row against the first open holding, which is the same row `open_holding` picks. |
| A3 | closed | `check_hooks_input` covers the sixteen spans, with `artifact_holding` checked non-strictly by artifact. It runs in the stage before the first lookup and in both readers. |
| A4 | closed (text) | P6-07 4.2 R2 now matches the code (spec 6.7). |
| A7 | closed | `field_of_key` strips the prefix by a checked comparison; `meta_range` and `is_late_key` test the prefix first. |

A5 (deferred to P6-10) and A6 (by design) stay as recorded.
