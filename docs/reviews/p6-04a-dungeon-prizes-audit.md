# P6-04a dungeon prizes: determinism audit

Change: `git diff 827eae2f..HEAD -- worldgen/ tools/worldgen-cli/ tools/lint/ game/data/` on `p6/04a-dungeon-prizes`
(head 2316b3df), without the test directories (31 files, +1773/-37): the new `worldgen/src/derive/sites_prizes.cpp`,
`place_dens` in `sites_place.cpp`, the changes to `sites.cpp`, `sites_dungeon.cpp`, `sites_internal.hpp` and
`site_checks.cpp`; `SiteIndex` (`site_index.cpp`), `sites_report.cpp`, `sites_draw.cpp`, `markers.cpp`; the
`dungeon_prize` DDL, writer and reader; the stage context's `beasts()` and `beast_populations()`; stream 165; the
tuning schema in `src/data/kinds_roads.cpp` and `game/data/derive/prizes.toml`. Spec
`docs/specs/p6-04a-dungeon-prizes.md` sections 3 to 9, 11, 12, 14 and 19, with the integration notes. Generator
0.48.0, schema 25, world report v7. Nothing was built or run except the lint.

**Verdict: pass with advisories.** No blocking finding. Six advisories.

## Blocking findings

None.

## Advisories

**A1. `PrizesTuning{}` no longer equals the shipped file (`worldgen/include/worldgen/derive/sites.hpp:137`, `:324`).**
The calibration commit (efdb44b9) changed only `game/data/derive/prizes.toml`: `lure_cells` 96 against the struct's
48, `lesser_max` 3 against 2, and most of the chances. The stage reads the tuning from the content
(`sites.cpp:705`) and the reader from the `prizes.*` meta keys (`site_index.cpp`, L-P9), so no world byte depends on
the struct and every platform still agrees. But the two-argument `derive_sites(input, t)` is documented as "With
PrizesTuning{} (the shipped values)" and now gives a different world from the stage, and spec 10 says the two are
equal. The calibration review says no test compares them; one does:
`worldgen/tests/p6_04a_engineer_test.cpp:27` (`prizes_tuning_from(shipped()) == PrizesTuning{}`), which fails until
the defaults move, as do the test-held `fields()` of `p6_04a_checks.hpp` and the reference's `FIELDS` (calibration item
1). Failure scenario: a tool or test that calls the two-argument overload, or builds `PrizesTuning{}`, describes a
world that `generate` never writes. Fix: set the struct's defaults to the calibrated values in the same change that
updates the test tables (or drop the overload and its comment).

**A2. A carried relic relies, without a check, on its lair having a dungeon row (`sites_prizes.cpp:834` to `851`,
`:872`).** `finish_prizes` puts a carried artifact into `prizes_at[g.lair]` and writes its link 4, but writes the prize
row only while iterating `out.dungeons`. Today every site of kind 1 gets a row by P6-04 8.1 (`dungeon_for`,
`sites_dungeon.cpp:152`), so nothing is lost. If a later rule lets a lair without a row take a relic, the engine would
write the link 4 and silently drop the prize, and only the reader's P2 would refuse the file afterwards. Fix:
`fail()` in `finish_prizes` when an entry of `prizes_at` has no dungeon row.

**A3. The lair choice and the planned neighbouring-region rule (`sites_prizes.cpp:786` to `804`).** As built it is
order-safe: sites are visited in ascending id (the site writer enforces ascending ids and the reader reads ORDER BY
the key), the test is strict (`dist < best_d`), so ties of D keep the smaller id, exactly (D, L id) of 4.3; D is
`octile5` of map coordinates, at most 5 x 256 when compared, with no risk of overflow. Points a neighbouring-region rule
would make fragile:
- The region test is one equality on the holding's region (`s.region != g.region`, line 794). Neighbours need
  `region_border`, which `SitesInput` does not carry; read it as a sorted vector, never into an unordered set, and
  keep the (D, id) tie-break across regions, not a per-region minimum taken in border-row order.
- D is measured from the anchor. For a relic lost on a field the anchor is the region's seed cell, so a lair just over
  the border may be nearer the relic's field than D says; decide whether D stays anchor-based before calibrating
  `lure_cells` again.
- Group order does not matter now because a lair has no capacity. If the change adds one (one relic per lair, or a
  lair that may refuse), the groups' order (ascending key, line 788) becomes part of the output and must be stated.
- `live_lairs_` (line 164) excludes deep kinds and ended sites; P6-04 8.2's inhabitant (`lair_dweller_`) does not test
  `wake`. A lair in another region adds no new case, but the two definitions should be one before the rule widens.
- A2 above becomes live as soon as a taker can be anything but a kind-1 history site.

**A4. A second per-mille chance formula, outside the lint's reach (`sites_prizes.cpp:313`).** `chance(u, p)` is
`pick(u, 1000) < p`, as spec 2 defines it and as the reference computes it (`p6_04a_prizes_reference.py:217`); it is
pure integer and identical everywhere. It differs at the boundaries from history's `chance_pm` (a threshold on
`p x 2^32 div 1000`), which FA-05 made the only copy in history code; the lint rule `history-local-chance` covers
`HISTORY_DIRS` only, so a later derivation stage could add a third copy unnoticed. I did not extend the rule: this is
the only chance test in `worldgen/src/derive/` and it is the spec's. Fix, when a second derivation stage needs a
chance: move this one to a shared derive header, then extend `history-local-chance` to `DERIVE_DIRS` with that header
exempt.

**A5. The end year has two sources, and now reaches a row (`sites.cpp:657` against `:714`).** P6-05's A1 again:
`PrizeFacts` keeps the beast counts of rows with `year <= in.end_year` (line 172), which decides T2's weights and so
`dungeon.inhabitant` and its draw; the stage takes E from `history_params().span`, the reader path from
`meta.history_end_year`. Safe as built: the writer sets one from the other and the reader refuses a world where they
differ. Fix as P6-05 A1: one accessor for E.

**A6. The reader does not recompute a den's cell (`site_checks.cpp:250`, S4 at `:112`).** `den_checks` matches each
stored den to the plan by origin event and order and checks year, region, settlement and founder; S4 checks dry and in
region. A den moved to another free cell of its region, or beyond `den_max_cells` at level 0, passes `SiteIndex::load`.
Same coverage as P6-04's placements, and `check-world` of the reference covers the cells (0 differences on 28 worlds).
No platform risk; noted for invariant 3, which the reader does not fully hold.

## What was checked and found sound

- **Draws.** Stream 165 is appended last (`streams.hpp`), so no earlier stream key moves. Every draw is
  `history::draw(K_Z, w0, site, b, k)` with w0 1 (yield, b = source), 2 (item class or cache kind, b = source, taken only
  after a yield) and 3 (tenant, k 0 for T2, 1 for T3). Site ids are unique across `site` and `derived_site`, each
  dungeon runs `lesser_for` once, each source gives at most one row: keys are unique and no draw depends on how many came
  before. The den search uses stream 163 with w0 = 16 and the group key (an artifact id); P6-04's keys use w0 11 to 14,
  so none collides and none of P6-04's draws moves.
- **No sequential generator, floating point, `<cmath>`, unordered container, pointer-keyed order, thread, time or
  environment** in the diff (grep of every added line). `beasts_` is a vector of pointers sorted by beast id, not by
  address. `std::map` and `std::set` only, keyed by ids.
- **Ascending ids.** Every "smallest" or "largest by id" (`dead_kind`, `smith_`, `forge_made_`, `last_raid_`,
  `hero_slain_at_`, `last_delve_`, `site_on`, the lair loop, leavings, barrow arms, `open_holdings`) rests on input
  order. The writer enforces ascending keys for `event`, `figure`, `artifact`, `artifact_holding`, `monster`,
  `monster_kind`, `beast`, `beast_population`, `settlement_census` and `site` (`require_next_id` and the pair and tuple
  checks), and every table is read ORDER BY its key, so the in-run rows and the reader's rows have the same order.
  `beast_population` and `settlement_census` keys are unique, so "largest year <= E" has no ties. Census is also sorted
  explicitly. `H = sites.back().id` is the largest id for the same reason.
- **Arithmetic.** Worths use `checked_mul`/`checked_add` then `cap` (`min(worth_max, max(1, v))`): an overflow is a
  fatal error on every platform, never a wrap. T2's weights are `checked_mul(count, menace)` and `history::weighted`
  sums with `checked_add`. No shift of a signed value, no `size_t` in a stored value (prize ids and goal ids are cast
  from sizes of vectors far below 2^31). The report's `worth_sum` is an unchecked sum of values at most 10^9 each, far
  from 2^63.
- **Row order.** `dungeon_prize` rows are built per dungeon in ascending site (the dungeons are stable-sorted by site),
  artifact rows ascending by artifact, then the hoard, then the lesser prizes in source order; ids are assigned from 1
  as they are appended, and the writer refuses any id that is not the next. Dens are sorted by (origin event, key) with
  a unique key, take ids L + 1 upward, are placed in that order and appended after P6-04's rows, so `site_layout` and
  `derived_site` stay ascending. `event_site` is stable-sorted by (event, site, link) and de-duplicated on (event, site),
  so a carried link that repeats an existing row is dropped and the link 1 to 3 row kept.
- **Identity with 0.47.0 (L-P4).** The stage writes no history table; the new `written_rows` entries for beasts only
  feed the in-memory committed rows. `place_all` runs unchanged before the dens, and the den mask is P6-04's final mask
  rebuilt (initial mask plus every P6-04 cell, which is what `place_all` ends with), so rows of kinds 11 to 15 and their
  draws are untouched. Layout seeds depend on the id only. `all_dungeons` ignores kind 16 (`dungeon_for` returns none),
  `all_links` adds only the dens' own origin links, and `marks` reads only kind-11 rows, so `land_mark` cannot move. The
  integrator's identity run (seeds 0 to 4) agrees.
- **Engine and reader agree by construction.** The reader runs the same `plan_prizes` and `finish_prizes` on the
  stored rows with the tuning from meta; the engine's plan uses an index without dens, the reader's with dens, and every
  use of the index in the plan (`all_dungeons`, `site_info`, `rest_of`) ignores kind 16.
- **Pointers held.** `plan.groups` is grown by index, not through a held reference; `open` and `prizes_at` hold
  pointers into the input spans, which do not change during the stage.
- **Lint.** `python3 -B tools/lint/determinism_lint.py --self-test`: 27 snippet files, 0 failures. The scan: 257 C++
  files, 16 CMake files, 0 findings. `sites_prizes.cpp` is under `worldgen/src/derive/`, so the general rules and
  `history-sequential-rng` (`DERIVE_DIRS`) cover it; the history-only rules (`history-local-chance`, the held-reference
  rules) do not, see A4. No rule was added.

## Round 2 delta audit

Scope: `git diff efc0bca9 9a124a5f -- worldgen/src worldgen/include game/data/derive` (L-P11 neighbouring lairs, L-P10
floor item, L-P10a floor second step with source 16, audit A1 and A2), read against `r2-rulings.md`. Read only; no
build, no tests but the lint.

**Verdict: pass with advisories.** No blocking finding.

Checked:

- **L-P11 (`sites.cpp` 189-194, 202-216; `sites_prizes.cpp` 813-834).** `region_border` rows are copied into a vector
  of both orientations, stable-sorted and de-duplicated; `borders()` is a binary search. Living lairs are a sorted,
  unique vector (`living_near` is the old `live_lairs_` set's exact condition: alive at E, wake not 3, kind-1 lair site
  not ended; `horror` reads the same `wake`). The candidate loop walks `facts.in.sites` in ascending id and keeps a
  candidate only on a strictly smaller distance, so the choice is the smallest (D, id) with no container-order tie;
  the own region gets no preference. The reader passes `region_border` from `read_region_border_rows`
  (`site_index.cpp` 568-576), which is order-independent through the same sort.
- **L-P10 step 1 (`sites_prizes.cpp` 640-674, 953-977).** No draw. A miss is recorded only for an item row whose chance
  draw failed in a dungeon that passed 8.1's early exits (no goal from 7.1 items 1 and 2, not held), and only when the
  dungeon ends below `lesser_max` (a source cut by the cap is never evaluated). Misses are appended in ascending
  dungeon site (the `out.dungeons` stable sort at 897) and 8.2 source order; the strict `>` keeps the first of the
  highest chance, so the order (chance desc, site, source) is total. The forced re-run uses the normal keys for every
  draw, and since the forced source's predecessors draw exactly as before, the forced item is always laid.
- **L-P10a step 2 (979-1008).** Only reached when step 1 had no miss. Eligibility mirrors `lesser_for`'s fortress
  branch (origin fallen fortress, town present, site kind 1 or ruin, no goal, not held, below `lesser_max`), so the
  forced call always lays source 16 and `floor_applied` is never set without a row. W-town is the same function as
  source 1 (`w_town`, with the `worth_max` cap); strict `>` in ascending site gives smallest site on ties. Source 16 is
  appended after every fortress source, so its row follows the dungeon's other lesser rows (R2a-4).
- **Keys of stream 165.** `kz` is the only user of `derive.sites.prize`; its keys are (1, site, 1..15, 0) chance,
  (2, site, 1..15, 0) subkind, (3, site, 0, 0..1) tenants. Source 16 never takes a chance draw (`i != force`) and its
  one draw is (2, site, 16, 0), unused elsewhere: no collision.
- **Goal, levels, row ids.** The loop is split into a first pass (heads and lessers) and a last pass that assigns
  goals, ids and levels in dungeon order exactly as the single loop did; nothing in `lesser_for` reads another
  dungeon's state, so splitting moves no byte.
- **Meta.** `prizes.floor_applied` is written unconditionally after the field loop in `run_sites` (every world in
  which the stage passes its empty-regions exit); `lure_neighbours` and `floor_item` join `prizes_fields()` and so
  meta. `SiteIndex::load` requires the key, range 0 to 1.
- **Absent fields = round 1 but meta.** `prizes_tuning_from` reads every field from the record and the schema supplies
  0 for an absent optional field, so `lure_neighbours` 0 gives the same-region test and `floor_item` 0 skips both
  steps; `force` 0 never equals a source, so every chance draw is taken as before. The only behaviour change is A2's
  `fail()`, which replaces a silently dropped prize.
- **A1 closed.** Every `PrizesTuning{}` default equals the shipped `prizes.toml` (35 fields compared).
- **A2 closed.** `finish_prizes` 900-909: every site in `prizes_at` must have a `dungeon` row (binary search over the
  site-sorted dungeons), otherwise `fail()`.
- **Lint.** Self-test 27 snippet files, 0 failures; scan 257 C++ files, 16 CMake files, 0 findings. No rule added:
  the new code uses sorted vectors and maps only.

Advisories:

- **R2-A1 (integrator's note).** `site_checks.cpp` 397-400 checks only that `floor_applied` = 1 needs `floor_item` = 1.
  This is advisory, not blocking: the reader recomputes `finish_prizes` with the meta tuning (419-428), so the floor's
  `dungeon_prize` row, goal and levels are compared like every other row and a wrong floor in the tables is caught.
  What escapes is only a meta flag that disagrees with the rows (it feeds the report's `floor_item` line). Cheapest
  check, one line after line 428: `if (w.floor_applied != (outcome.floor_applied ? 1 : 0)) return "meta:
  prizes.floor_applied disagrees with the recomputed floor";` (it subsumes the present check).
- **R2-A2.** Step 1 admits a miss whose source chance is 0 (the draw then always fails), so with a hand-made tuning
  that switches a source off the floor may lay it anyway when it is the only miss. Deterministic either way; shipped
  tuning has no zero chance. The spec should say whether chance 0 is eligible.
- **R2-A3.** Round 2 moves world bytes at the unmerged 0.48.0 with no version bump (lead ruling). Any 0.48.0 world or
  golden recorded from round 1 is stale and unreadable by `SiteIndex::load` (no `prizes.floor_applied`); make sure
  none survives in golden files or check worlds before merge.
