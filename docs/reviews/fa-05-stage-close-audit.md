# FA-05 stage close: determinism audit

Stage: FA-05 (spec `docs/specs/fa-05-stage-close.md` r1 with L-C1; readings I-1 to I-12 of
`docs/reviews/fa-05-impl-notes.md`; proposed rulings L-C2 to L-C5 of `docs/reviews/fa-05-integration-notes.md`),
generator 0.42.0, schema 20 unchanged, history report v22. Branch `fa/05-stage-close` at `12f6fd39`, diff
`60ec3cfe..HEAD` over `worldgen/src`, `worldgen/include`, `tools/worldgen-cli` (test files only: version literals),
`game/data`, `tools/lint` (unchanged before this audit) and `tools/census`. Tests and Python references not reviewed.
Nothing was built. One world was generated with the existing `linux-gcc-release` binary (seed 3 at 512, under
`~/.cache/the-unmapped/out/fa-05/audit/`): `report --history --level full` passes both readers; its three 137s have
their battle's year and a greater id; 74 battles carry `ordered`, 3 of them 1.

**Verdict: PASS.** No blocking findings; six advisories. One lint rule added (`history-local-chance`).

## What was checked

| Area | Where | Result |
| --- | --- | --- |
| H1: 137 in its battle's year | `orders.cpp:517-543`, `fought` `orders.cpp:1300-1360`; `stages/history.cpp:170-171` | Step 5 now runs in every tick year's T6; T4 and Q4 no longer call it. Conflict fights only in T6 (`conflict.cpp:1299-1302`; T2 declares, Q4 ends and decays), and conflict precedes orders in `config.subsystems`, so every record is read in the step and year of its battle: no 137 can be written in Q4, and `budget()` is always true in T6. The candidate test reads `o.state`, `o.serves` and `fought_`, which only the orders' own passes change; `master_of` is the orders' state too. In E - 1 the order is scan, closings, fallen, seats lost, fought, record founding (I-1), a fixed order. No draw in `fought`; `telling` and `clause` are integer functions of ids and `at_seat`. Ids after the first 137 shift relative to 0.41.0, and with them every key built from an event, faction, site or figure id (stream 153's (e, c, ch) included); this is a generator-version change, not a resume hazard: P3-04 16.3's resume re-runs the history stage from the stored inputs, and no subsystem state is restored mid-history. The one new input, `awakening_` (`orders.cpp:239-243`), comes from `HistoryInputs::races`, which R1 already round-trips. |
| `upper_bound` tail (7 item 9) | `orders.cpp:1304-1309` | `order_parts_` is appended only at `conflict_war.cpp:311`, after `ctx.append` of the battle, so `battle` is non-decreasing; the comparator `seen < r.battle` gives the first record past `parts_seen_`, the same set the old filter copied. The tail is copied into `parts` before any `ctx.append`, so no reference into conflict's vector crosses a write. |
| Battle `order` role and `ordered` value | `conflict_war.cpp:247-257, 288-291`; catalogue `event_catalogue.cpp:142-150, 299-302, 331-334` | Participants and causes come from the one vector `terms_w` (from `battle_terms`, a walk of `orders_`, a `std::map`, so ascending faction id). Participants are pushed after every earlier role of each kind (22/23: winner, loser; 71: allies; 85: allies, generals), so `seq` follows the catalogue's role order. Values: 22 `{winner_dead, loser_dead, ordered}`, 23/71/85 `{..., pass, ordered}`, matching the appended value lists. Causes are still `stable_sort` + `unique`; each order has its own service event, so participants and the 136/139 causes are in one-to-one correspondence, which O15 checks. |
| C1 `late_window` | `orders.cpp:367-380` (`window_of`), `644-654` (scan), `796-811` (`foundings`) | With 0: the scan's extra filter is skipped, `foundings` returns outside the world window exactly as 0.41.0, and inside it `window_of` returns the world window so the per-entry skip never fires: the 0.41.0 rule. With 1: no new stream; the only draw is the existing `keys_[FOUND]` with key (event, civ, charge), now also made for entries of late realms in years outside the world window, which is the meaning 4.2 already gives it. Products `span * permille` are `checked_mul` with E <= 12,000 and permille <= 1000; `floor_div` handles a negative span (a race awakening after E gives an empty window, deterministically). Map lookups only. |
| C2 `hunt_seat_only` | `orders.cpp:489-492` | One comparison after the existing `near_region` test; with 0 the condition is false, the 0.41.0 rule. No draw. |
| Section 7 fixes | `chance.hpp`; `conflict.cpp`, `conflict_internal.hpp:13,21-22`, `relations.cpp:44-47`, `renaming.cpp:44-45`, `figures.cpp:89-90`, `monsters.cpp:117-120`; `pantheon.hpp:141-149`, `pantheon_cults.cpp:433-434`, `pantheon_faiths.cpp:58-61, 326-329, 431`; `figures.cpp:686-688`; `artifacts_deed.cpp:98-107`; `orders.hpp` `vacancy_of`; `orders.cpp:367-430` (`foes_of`); `digest.cpp:771-780`, `order_checks.cpp:60-66`, `history_report.cpp` `Report` constructor | Each removed `chance_*` copy is the same formula as `chance_detail::chance_scaled` (min(2^32, floor(max(0,p) 2^32 / scale)), then `chance(u, Fx)`); the `using` declarations bind the same names, so every call site is unchanged. `temper_or(tau, t, 1000)` and `temper_or(tau, t, t[0])` reproduce the two removed expressions exactly. `hidden_in` by value has no production caller (only the views); `figure_name` by value is copied into a `std::string` at its one caller. `vacancy_of` is the removed ternary, shared with O11. `foes_of` builds the same `std::set` once per `new_seat_place` instead of per town; `wars()` cannot change during the call (const). The new fatal paths are unreachable on generated worlds: a non-standing town always has status `ruined` with its event (`engine.cpp:1184-1198`; `faded` is no longer set by any subsystem since P5-06), and a deed is judged only for a living realm. The dense-id guards only throw. All agree with the engineer's one-world byte witness and the integration's 15-world replay. |
| Relation check in both readers (7 item 12) | `digest_tables.cpp:533-551, 1115-1174`; `event_catalogue.cpp:1440-1466` | One function, `relation_rows_problem`; the text is byte-for-byte the old digest text (`corrupt()` added the same `corrupt table 'relation': ` prefix). Both readers pass id lists read in primary-key order (ascending), searched with `lower_bound`, as the old `has_id`. |
| O8 amended, O15, G13 opener, V14 | `order_checks.cpp:98-114, 507-512, 631-653`; `guild_checks.cpp:511-542`; `vassalage_checks.cpp:419-447` | Shared functions (`order_tables_problem`, `guild_tables_problem`, `vassal_tables_problem`) called by both readers with the same rows (V14's new `civilizations` span: the digest's `t_.civilizations`, the view's `civilization_rows`, both primary-key order), so the first error is the same. O15 compares sorted vectors; event order is ascending id. Each new check runs only when the catalogue holds its value (`value(...) == -1` or `value_seq(...) > 0`), so older fixtures keep their checks; L-C3's V14 gate keys on `battle` holding `ordered`, the 0.42.0 catalogue. |
| 17-word choices | `event_catalogue.cpp:749-790` | Words are stored in `std::vector<std::string> words_n`; `choice_word` indexes by value with a bounds test. No fixed buffer, array or table sized for 9 in the renderer or the viewer (grep of `worldgen/` and `gdext/src`). The 132's `opener` (0 to 16) is `guild_opener`, an integer function of `occasion` (0 to 8) and two event years. |
| Report v22 and digest | `digest.cpp:365-420, 488-497, 1864-1890, 2038-2046, 2339`; `history_report.cpp:1242-1320, 3543-3546` | Pins in ascending id with fixed caps (`SUMMARY_FAITH_PINNED` 4), `std::set` for membership; `report_master_of` walks events in id order and figure rows in id order; integer years; ASCII literals. |
| Data | `kinds_orders.cpp:198-199`, `orders.toml`, `report.toml` | Two integer fields 0 to 1, shipped 1; template text only otherwise. |
| Census | `tools/census/rarity_census.py` | Opens worlds read-only (`mode=ro`), sorts every key it prints; outside the output path. |
| Floats, RNG, containers | whole diff | No `float`, `double`, `<cmath>`, `<random>`, sequential generator, unordered container, pointer key, time, locale or thread. |
| Lint | `tools/lint/determinism_lint.py` | Before the new rule: self-test 25 snippets passed, scan of 217 C++ and 16 CMake files 0 findings. After: self-test 26 snippets passed, scan 0 findings. |

## The rule `history-local-chance`

Sound and cheap, so added. In `HISTORY_DIRS`, except `worldgen/src/history/chance.hpp`, `draw.hpp` and `draw.cpp`, it
reports a definition (a function whose `)` is followed by `{`, after `const`/`noexcept`/a trailing return, or a lambda
`chance_pm = [`) of `chance_pm`, `chance_ppm` or `chance_scaled`, and any free or namespace-qualified call of
`chance(` (the `Fx` form every copy of the formula must end in). Not reported: `using chance_detail::...`,
declarations, members (`.chance(`), other names (`chance_of`, and P5-02's public `chance_ppb`, which wraps
`chance_scaled`). Run against the 0.41.0 copies of `relations.cpp` and `monsters.cpp` it reports both definitions and
calls; on the tree it reports nothing. Snippet `tools/lint/selftest/bad_history_local_chance.cpp`; README rows added.
Blind spot: a copy that compares the draw by hand without calling `chance(`.

## Blocking findings

None.

## Advisories

- **A1.** The `order` role allows 0 to 12 participants (`event_catalogue.cpp:145, 301, 333`), but
  `world_orders_max` accepts 1 to 64 (`kinds_orders.cpp:187`) and orders in exile serve a host realm, so a hand-made
  tuning above 12 can put 13 orders on one side and make the battle's append fail. Deterministic (the same failure
  on every compiler) and impossible with the shipped 12. Raise the role's maximum to 64 or cap `world_orders_max` at 12.
- **A2.** In E - 1's T6, steps 1 to 4 run before 5 (I-1), so an order disbanded or sent into exile by that pass's
  `fallen` loses the 137 for a battle of the same T6. Deterministic and as the spec's table; invariant 14.1's
  "every record that FA-04a 2 would accept" should say "after steps 1 to 4 of that pass".
- **A3.** The relation check now runs in both readers, but the view still runs none of the digest reader's
  `regions`, `phases`, `civilizations`, `settlements`, `census` and `region_control` checks, which come before
  `relations()` in `Checks::run` (`digest_tables.cpp:250-261`). A file with a defect in one of those and a bad
  relation row gives different first errors. Older than FA-05; the A5 fix closes only the relation part.
- **A4.** L-C3's gate (`vassalage_checks.cpp:433-436`) tells the catalogue version by `battle` holding `ordered`. Sound
  today; a named helper (for example `catalogue_holds(cat, "battle", "ordered")`, shared with O15's test) would keep
  the gates of later stages from each picking their own proxy.
- **A5 (cost only).** `report_master_of` (`history_report.cpp:1244`) walks every event for each serving order of each
  realm line; the 138 pin (`digest.cpp:1867-1873`) uses `std::find` on the pin list per event; `HistoryView::load`
  reads table `relation` twice (`event_catalogue.cpp:1460, 1555`). Small at present sizes.
- **A6.** The two new fatal texts of 7 items 3 and 10 turn paths that were silent at 0.41.0 into aborts. Both are
  unreachable by reading (above); validation's seed sweeps are the check that no world aborts.

## Files written by this audit (uncommitted)

- `docs/reviews/fa-05-stage-close-audit.md`
- `tools/lint/determinism_lint.py` (rule `history-local-chance`, filter `_local_chance`)
- `tools/lint/README.md` (rule row, snippet row, history-only rule lists)
- `tools/lint/selftest/bad_history_local_chance.cpp`
