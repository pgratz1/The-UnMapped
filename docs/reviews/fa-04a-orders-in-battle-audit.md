# FA-04a orders in battle: determinism audit

Stage: FA-04a (spec `docs/specs/fa-04a-orders-in-battle.md` r1, readings I-1 to I-9 of
`docs/reviews/fa-04a-impl-notes.md`, lead rulings L-B1 and L-B2 of `docs/reviews/fa-04a-integration-notes.md`),
generator 0.41.0, schema 20 unchanged, report v21. Branch `fa/04a-orders-in-battle` at `873a4e3e`, diff
`4aa95090..HEAD` over `worldgen/src`, `worldgen/include`, `tools/worldgen-cli` (test files only: version literals and
the P1-07 identity test) and `game/data`. Tests not reviewed. Nothing was built and no world was generated; the OB1
question was answered from the code and the calibration's saved rows.

**Verdict: PASS.** No blocking findings; five advisories.

## What was checked

| Area | Where | Result |
| --- | --- | --- |
| Unified win chance | `conflict_war.cpp:48-55, 164-191`; `conflict.cpp:528` | With m_x = m_y = 1000, `a2 = floor(A*1000/1000) = A` and `d2 = d1` exactly, so `led_battle_permille_of` equals `battle_permille_of`; with T = 0 it is the removed led branch character for character. `bx`/`by` are now computed for unled battles too, but stay 0 (guarded by `gx.figure != 0`) and `ArtifactView::battle_permille` is const, so no call order or state changes. The `battle_win` draw is still made once with the same key; decisiveness reuses `u_win` (no new draw). |
| Overflow | same | All products through `checked_mul`/`checked_add` (fatal, identical on every compiler, never UB). Data ranges: each b-field 0 to 500, `side_battle_max` 0 to 1000, so T <= 1000 and m <= 1000 + skill + arms + 1000; with forces below 2^40, `A*m` and `a2*1000` stay below 2^53. Strength b(o) <= 1500, the reader's range of `strength`. |
| Orders' view read by conflict | `orders.cpp:438-472`, `stages/history.cpp:152` | `battle_terms` is const, walks `orders_` (`std::map`, ascending faction id), returns `OrderTerm`s by value; no span or reference into orders' members crosses the call. It reads orders' state from their last pass (T4 of the year, or earlier) and figures' from their last pass; `created_serial < ctx.serial()` excludes an order founded in the battle's step. Seat ownership and standing are read from the live state at the battle, so an earlier battle of the same T6 that sacks the seat removes the term for later battles: deterministic (fixed battle order) and as spec 1.2 item 3 reads. `serves_event` is non-zero whenever `serves` is (`orders.cpp:906, 1029, 1148, 1159`), so no cause 0 is pushed. |
| Cited orders and `order_parts_` | `conflict_war.cpp:281-306` | Winner's terms appended to causes before the existing `stable_sort` + `unique`, so cause order is by id. Parts appended in battle-event order, winner's side then loser's, ascending faction id inside a side (the order of `battle_terms`). No container or pointer order. |
| 137 from the records | `orders.cpp:1249-1306` | `fought` copies the unread tail (`battle > parts_seen_`) before any append, so no reference into conflict's vector is held across `ctx.append`. Groups by (battle, civ) contiguous in record order; the two sides of a battle differ in civ. Choice by largest strength then smallest id (total order). One per order and war through `fought_` (`std::set`). `budget` reads `quiet_events_left` only, no draw. `parts_seen_` advances past a group skipped for the Q4 budget (I-6). E - 1's T6 pass does not call `fought`, so no 137 is written in a battle's step. |
| Pantheon ordering fix | `pantheon.cpp:360-367, 418-476`; `pantheon_cults.cpp:614-621` | `apply_realm_ends` and `read_log` scan ascending ids from `end_cursor_`; `read_log`'s regard pass from `cursor_` is unchanged. `ended_realms_` is read only by `endings` (`pantheon_cults.cpp:155`), so events consumed early are not lost to another consumer. `drop_later_` joins `drop_next_` after the pass's own drop (I-3, L-B1): pairs drop at the pass after next. `endings` makes no draw; the extra `hist.pantheon.hide` draw is keyed (k, 0, 0) and made at most once per cult. `deed_possible` (artifacts, before the weighted deed draw) calls `suppress_target` before `apply_realm_ends`; this is safe because `suppress_target` reads only c's own `cult_in`/`faith_of` rows and the corrupted realm c is alive (`civ_alive`, `artifacts_corrupt.cpp:125-150`), so another realm's end cannot change it (A3). |
| Emblems once a world | `orders_names.cpp:172-197` | `std::set<std::string>` for membership only. Keys (o, t, 0/1) for t = 0 to 31 on stream 154, each drawn once per order; o is a fresh faction id. Rejected attempts 0 to 15 are never fallback stems (I-1). |
| New seat away from the front | `orders.cpp:360-420` | `exposed` reads `wars()` (append-only) into a `std::set` and region owners; `new_seat_place` walks settlement ids ascending with strict `>` (smallest id at a tie), then the built rule. No draw. |
| 136 `war`, 138 `ruin`, 140 `former`/`vacancy` | `orders.cpp:879-889, 1187-1230, 1355-1372` | Integer values from stored event kinds and participants; `ruin_code` uses the engine's `settlement_ending_code`, which tests kinds by membership (cause order irrelevant). |
| Reader O7 to O11, O14 | `order_checks.cpp:401-595`, `event_catalogue.cpp:1651-1656`, `digest_tables.cpp:245-247, 950-958` | Both readers read `region_border` with `db::read_region_border_rows` and pass the rows to the one function `order_tables_problem`; O14 puts both directions into a `std::set` and uses `any_of` (boolean), so row order cannot change the result or the first error. Events walked in id order. Same first error in both readers. |
| Report v21, digest | `history_report.cpp:1206-1217, 1996`; `digest.cpp:1828-1848, 2200-2297` | Counts over `events()` in id order; pins in ascending id with the cap 12; integer stats via `n()` and `joined()`. Text from stored rows and fixed ASCII templates. |
| Data | `kinds_orders.cpp:194-197`, `orders.toml` | Four integer fields with ranges; shipped 108/95/67/270. |
| Floats, RNG, containers | whole diff | No `float`, `double`, `<cmath>`, `<random>`, sequential generator, unordered container, pointer key, time, locale or thread. |
| Lint | `tools/lint/determinism_lint.py` | `--self-test` passed (25 snippets); the scan of 217 C++ and 16 CMake files gave 0 findings. No new pattern found that warrants a rule; no rule added. |

## Blocking findings

None.

## Advisories

- **A1.** The vacancy mapping (`figure_died` 0, `exiled` 2, `order_founded` 3, else 1) exists twice:
  `orders.cpp:1360-1363` and `order_checks.cpp` (O11). They agree today. A later edit to one copy would make the reader
  refuse every new world rather than change bytes silently, but a shared helper in `orders.hpp` would remove the risk.
- **A2.** `fought` (`orders.cpp:1256-1260`) rescans the whole of `order_parts_` every pass to find the unread tail, and
  `order_parts_` is never trimmed. Cost only (hundreds to a few thousand records a world). Suggestion: keep an index of
  the first unread record, or `lower_bound` on `battle`, since records ascend by battle id.
- **A3.** The deed choice (`artifacts_deed.cpp:97`) judges suppression before `deed_suppress` applies pending realm
  ends (`pantheon_cults.cpp:615`). It is safe only because `suppress_target` depends on c's own rows and c is alive; if
  either premise changes, `deed_suppress` fails fatally after the deed was drawn. Suggestion: a comment at
  `suppress_target` stating the premise, or call `apply_realm_ends` before the deed choice.
- **A4.** `exposed` (`orders.cpp:360-390`) rebuilds the foe set from `wars()` for every candidate town in
  `new_seat_place`. Cost only; compute the foes once per call of `new_seat_place`.
- **A5 (measurement, not determinism).** The stat `battles_citing_orders` (`digest.cpp:2207-2214`) counts the four
  battle kinds (`battle`, `battle_at_pass`, `allied_battle`, `battle_led`), while the calibration's OB1 denominator
  (`cal/sweep.py`, `nb`) counts only chronicle lines of kind `battle`. From the saved rows `fA.jsonl`/`fB.jsonl`,
  battles citing an order are 3,913 of 17,798 battles of all four kinds: **22.0% pooled** (21.5%, 22.5%), not 53.9%.
  The code cites the service event of every order on the winning side's list (any order with a held seat in or next to
  the battlefield region; b(o) >= 108 > 0 always), not only decisive ones, so a rate of about one battle in five is
  what spec 1.5 gives; it is still above the spec's expected 2% to 15%, which the spec should restate or the
  calibration should report as measured.

## OB1 in brief

A battle cites an order whenever the winning principal has at least one order passing 1.2 (serving, founded in an
earlier step, seat held, battle in or next to the seat's region): since `battle_permille` is 108, every such order has
b > 0, so citing does not depend on the term deciding anything. The 53.9% is inflated by a denominator that counts only
plain `battle` lines (3,640 of 8,835 battles in seeds 0 to 99) against a numerator over all four kinds; the true pooled
rate is 22.0%. That level is plausible for orders seated at capitals near the fronts their realms fight on.
