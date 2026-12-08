# FA-04 knightly orders: determinism audit

Stage: FA-04 (spec `docs/specs/fa-04-knightly-orders.md` r1, with lead rulings L-O1 to L-O8 of
`docs/reviews/fa-04-integration-notes.md`), generator 0.39.0, schema 19, report v20.
Branch `fa/04-knightly-orders` at `4790c0ab`, diff `main...HEAD` over `worldgen/include`, `worldgen/src`,
`tools/worldgen-cli` (no change there) and `game/data`. Tests not reviewed. Nothing was built and no world
was generated for this audit (the brief excludes builds while calibration runs in the worktree).

**Verdict: PASS.** No blocking findings; six advisories.

## What was checked

| Area | Where | Result |
| --- | --- | --- |
| Streams 153 to 158 | `core/streams.hpp` | Appended after `hist.guilds.return` in the spec's order with the spec's names; `all_stream_names` is 158 long. `orders.cpp` `STREAM_NAMES` maps them to `keys_` in the same order, keys made once in `prepare` with `stream_key(seed, name)`. |
| Keyed draws only | `orders.cpp`, `orders_names.cpp` | Every draw is `ctx.draw(key, a, b, k)` (year = the step's year). No sequential generator, no `<random>`, no `std::rand`. |
| 153 `found` (e, c, ch) | `orders.cpp:627` | One draw per scanned occasion entry; the scan reads each event id once (`scanned_`), and the two entries of one great war differ in c. Entries scanned in T6 never reach `foundings` (T6 does not call it, and E - 1 >= Y_close). |
| 154 `name` (o, t, 0/1), 155 `seat_name` (h, t, 0) | `orders_names.cpp:173-174, 210` | o is a fresh faction id and h a fresh site id at each call; t = 0 to 15. Form, emblem and seat draws use different k or streams. |
| 156 `fate` (o, x, 0) | `orders.cpp:941` | x is the served realm's `ending_event`. An order handled once per fall; an exile host is live when chosen, so a later fall of the host has another x. A T4 and a T6 pass in E - 1 cannot draw the same (o, x). |
| 157 `master` (o, 0, 0), 158 `chapter` (o, a, 0) | `orders.cpp:1170, 1260` | Run in T4 and Q4 only (`run` returns from T6 before `masters`/`chapters`), at most once per order (and realm) per pass, one pass per year. |
| Budget before draws | `orders.cpp:622, 921, 1040, 1110, 1167, 1257` | Every Q4 budget test precedes the draw it guards, so the budget decides whether an event is written, never a draw's value. |
| Integer math | whole diff | No `float`, `double` or `<cmath>`. `y_open_`/`y_close_` by `checked_mul` then `floor_div` (`orders.cpp:210-211`); `over_step` `min(1000, checked_mul(p, L))`; populations by `checked_add`; great war by `checked_add(won[0], won[1])`; fate weights at most 3,000; `(o + x) % 3` on ids. |
| Division and modulus | `orders.cpp:940-942`, `orders_names.cpp:155, 173-174, 199, 210` | The fate modulus runs only when `total != fate_end`, so `total >= 1` even under a test-seam tuning with `fate_end` 0; the data check `orders_fate` also requires `end >= 1` when enabled. Form, emblem and seat-form lists are checked non-empty (fatal) before `% size()`. |
| `chance.hpp` (FA-03a A1) | `worldgen/src/history/chance.hpp` | `chance_scaled` is character for character the removed copies (`min(1<<32, floor_div(checked_mul(max(0,p), 1<<32), scale))`, then `chance(u, Fx::from_raw(raw))`). Used by `peoples.cpp`, `monsters_deep.cpp`, `guilds.cpp` (`chance_ppm`, same scale 1,000,000) and `orders.cpp` (`chance_detail::chance_pm`, qualified, so no clash with `conflict_detail::chance_pm`). Guild arithmetic is unchanged. Five other copies remain (A1). |
| Containers and order | `orders.hpp:220-231`, `orders.cpp` | Only `std::map`, `std::set` and vectors. Orders run in ascending faction id from id lists copied before each loop; civilizations and settlements by id up to a count taken first; chapter keys copied before `chapter_closings` closes any (`orders.cpp:1201`), `disband` copies chapter towns before closing. Ties: `most_populous_free`, the record realm and the host use strict `>` over ascending ids (smallest id wins). `sorted_unique` is `stable_sort` on int64. |
| P3-04 6.9 and held references | `found`, `fallen`, `seats_lost`, `masters`, `chapters`, `disband` | Orders and civilizations are copied (`const Order ord = orders_.at(o)`, `const Civilization civ = ...`) before appends; settlement references are used only before any write. `Order&` in `disband` and `fallen` point into a `std::map` (stable) and are re-fetched after the writes. No founding inside a loop over a live list: `foundings` walks a copy of `entries_`. `conflict_->wars()` is held only in `scan` and `record_founding`, where no conflict call runs. Lint rules `history-held-reference`, `history-member-held-reference`, `history-live-iteration` clean. |
| FA-02 audit A2 | grep | `DivineView::hidden_in` is not called by the orders. |
| Shared id sequences | `found`, `fallen`, `seats_lost` | Faction id from `pantheon_->next_faction_id()`, site ids from `next_site_id()` (h in `fallen` and `seats_lost` taken after the decision, before the writes, as 6.1 requires), a recorded ruler from `next_figure_id()` checked again in `found_order`. `found_order` → `name_reign` draws the regnal key (c, reign number), which no other path can draw for that reign in the step (the reign was unnamed). |
| Off switch | `orders.cpp:353-356` | With `enabled` 0 `run` returns before `prepare`: no stream key, no draw, no id, no row. With no orders, deed 14 is 0, the L-O7 death rule never matches, and the guild code's kind-2 filter (I-15) selects the same rows as before. |
| Threads and resume | `engine.cpp` | The history engine has no threads; `run` reads only `ctx`, its own ordered members and other subsystems' deterministic seams. `ctx.serial()` is a step counter. Members are rebuilt by replaying history, as for every subsystem. |
| Seams | `figures.cpp`, `pantheon.cpp`, `monsters.cpp`, `artifacts.cpp`, `stages/history.cpp` | `add_faction_seam` keeps `row.kind`; every pantheon rule that walks `cults_` reaches a faction through cult presence or tests `kind == 1` (`pantheon_cults.cpp:346, 635`), so an order row is never treated as a cult. `open_site`/`end_site_seam` admit kind 9 with endings 7 or 9 only. `artifact_class` is bounds-checked. The stage order is peoples ... guilds, orders, artifacts as 3.1. |
| Reader checks O1 to O13 | `order_checks.cpp`, `event_catalogue.cpp:1638-1655`, `digest_tables.cpp:803-821` | One function `order_tables_problem`, called by both readers directly after `guild_tables_problem` with the same rows (events, participants, values, causes, relations, factions, sites, figures, settlements, census, civilizations; `end_year` is unused). Value ranges first, then O1/O2 in faction id order, O3 to O5 in relation key order, O6, O7 to O12 in event id order, O13. Only `std::map`/`std::set` inside. Same first error in both readers. |
| Report v20, digest, timeline, browser, markers | `history_report.cpp`, `digest.cpp`, `timeline.cpp`, `history_browser.cpp`, `markers.cpp` | Text from stored rows in row order or after `stable_sort` on ids (pointer vectors sorted by `b_id`, never by address); integers via `db::format_i64`; ASCII words from fixed tables; no locale, no streams with formatting state. Pins walk `events_` in id order with a cap. Glyph 26 is integer grid code; `draw_sites({9})` has a fixed place in the draw order. |
| Data | `kinds_orders.cpp`, `orders.toml`, culture files | Integer fields with ranges; `orders_fate` guards the modulus. |
| Lint | `tools/lint/determinism_lint.py` | `--self-test` passed (25 snippets); the scan of 217 C++ and 14 CMake files gave 0 findings. No rule added (this audit writes only this file; see A1 for a proposed rule). |

## Blocking findings

None.

## Advisories

- **A1 (FA-03a A1, partly closed).** `chance.hpp` is used by peoples, monsters_deep, guilds and orders, but spec 10 item 2
  names "monsters" and `monsters.cpp:117-126` still defines its own `chance_scaled`/`chance_pm`/`chance_ppm`. Other
  local copies: `conflict.cpp:49` (declared in `conflict_internal.hpp:21`), `relations.cpp:46`, `renaming.cpp:44`,
  `figures.cpp:89`. All are identical to the header today, so no byte can differ, but a later edit to one copy could
  diverge silently. Suggestion: move them to `chance.hpp` in the next change that touches those files; the auditor will
  then add a lint rule `history-local-chance` (a definition of `chance_pm`, `chance_ppm` or `chance_scaled` outside
  `chance.hpp`).
- **A2 (FA-03a A4, still open; extended).** `digest.cpp:2404` still indexes `events_[i]` with `i = d.row.id`. The new
  `OLog::row` in `order_checks.cpp:59-62` also assumes dense ids (`events[e - 1]`) without checking `id == e`, unlike
  the faction, site and figure lookups beside it. The readers guarantee dense ids today, so both readers agree.
- **A3 (FA-03a A5, still open).** `guild_checks.cpp:529` `side = -1` is unchanged. It affects only the error text of a
  corrupt file, which is the same in both readers.
- **A4.** `Entry::war` holds an index into `ConflictSubsystem::wars()` (`orders.cpp:430, 521, 668`). It is used only
  within the pass that took it, and `wars()` is append-only, so this is safe. If conflict ever prunes or reorders
  `wars()`, the border seat would silently read another war. Suggestion: key by the war's declaration or end event, or
  add a comment on `wars()` that it is append-only.
- **A5 (pre-existing, widened by D-6).** The generic relation type check (`digest_tables.cpp:540-543`, a_type 1 to 9,
  b_type 1 to 10) runs only in the digest reader. I found no equivalent in `HistoryView::load`, so a corrupt row with
  an out-of-range type would be refused by one reader and not by the other. This did not start with FA-04. Suggestion:
  move the check into a shared function, as the stage checks are.
- **A6.** No cross-compiler run was made here, and no hash case yet holds orders by design. Since every default
  world now has at least one order, the eighteen existing cases already compare 136 and the record founding across
  compilers. The fate, master and chapter streams (156 to 158) and the exile and rebuild paths need the new case
  (below).

## Hash case requirement (spec 20, `fa-orders-exile-1024`)

The case must hold all of the following, so that every FA-04 stream and seam runs across compilers:

- 136 from a drawn occasion (`record` 0, stream 153), and among the worlds of the case list a 136 with `record` 1;
- 136 with `fit` 1 or 2, and a 136 with `fit` 0 whose ruler was recorded by `found_order` (a new figure id, regnal draw);
- 139 with `outcome` 1 (stream 156 with W > `fate.end`, a host, a new seat named by stream 155) and 139 `outcome` 0;
- 138 with `outcome` 0 (a rebuilt seat, `end_site_seam` ending 9);
- 140 (stream 157) and 141 (stream 158, so an order of charge 3);
- 137;
- preferably a wild seat (charge 2, `height_cell` with `seat_spacing`) and charge 4 or 5.

Validation should report which of the nineteen cases holds each of kinds 136 to 141 and each charge, fit and outcome,
and note any item no case holds.

## Delta: the hunt charge (r2)

Scope: `git diff a2f4ff00 0bf75008 -- worldgen/src worldgen/include tools/worldgen-cli`, non-test code: the hunt
charge (3f39a53d), integration 1b, the part 2 change to the `[pantheon]` god line (`cult_of_god`) and the
`by_charge` fix (0bf75008). Lint at 0bf75008: 217 C++ files, 14 CMake files, 0 findings.

Checked:

- Every array, table and switch sized or indexed by charge: `OrdersTuning::found_permille`, `founders`, `emblems`
  (size 6, filled by `charge_index` over `order_charge_words()`, now 6 words; read with `charge - 1` at
  `orders.cpp:491`, `:531`, `:659`, `orders_names.cpp:153`); `OrdersStats::by_charge` (size 6, `charge - 1` at
  `orders.cpp:832` since 0bf75008); `digest.cpp:2200-2209` (size 6, guarded 1..6, `ch - 1`); `order_checks.cpp`
  RANGES and O1 (1..6) and the sworn-row switch (case 6 civ; the `default` now only charge 5, since O1 bounds the
  subkind); `guild_checks.cpp:332` (1..6); `seat_place` and the oath switch in `found` (both fail on an unknown
  charge); `order_charge_word` (case 6). Faction status words (1, 3, 4, 5), site kind 9 in `markers.cpp` and the
  browser's 141-row `GROUPS` table are unchanged since the stage audit and still consistent. No off-by-one remains.
- The former bug: `by_charge[6]` wrote one element past the array, into `by_fit[0]` by layout. `stats_` is read by
  generation only through `founded` (`orders.cpp:368`, `:381`, `:636`), which the write did not reach, so the
  recorded world bytes stand; it was still undefined behaviour and the fix is correct.
- The hunt founding draw: `ctx.draw(keys_[FOUND], word(event), word(civ), word(charge))`, keyed, distinct from the
  other charges by the charge word and from other occasions by the event id; no sequential generator, no new
  stream (158 unchanged by this delta). `hunt_founder` makes no draw and reads figure state only.
- Iteration: `entries_` is a vector filled in event order; `foundings` iterates a copy, so `found` cannot
  invalidate it (P3-04 6.9); `orders_` is `std::map`, `founded_for`, `sworn_*` are `std::set`. The entry holds ids
  only; `Founder` and `Place` are values.
- Integer math only; the participant `monster` (role 9, optional) is appended after the fixed roles, in a fixed
  place.
- Report text: `orders_by_charge` now prints six counts (format v20); the `sworn to it` line includes charge 6;
  `cult_of_god` keeps the last kind-1 faction in id order, deterministic.

Advisories:

- D-A1. Neither the asan preset nor the release presets check `std::array` bounds, which is why the `by_charge`
  write passed `linux-clang-asan` (the write stays inside the `OrdersStats` object, so ASan sees no redzone).
  Suggest `-D_GLIBCXX_ASSERTIONS` (and `_LIBCPP_HARDENING_MODE` where libc++ is used) on the `linux-clang-asan` and
  debug presets; it adds checks only and changes no world byte. Build engineer's call.
- D-A2. `hunt_founder` skips fit 0 by returning 0 for "now"; correct only because the data kind refuses `ruler` for
  `hunt` (`kinds_orders.cpp:217`). A comment exists; an assertion would make it explicit.

Verdict for the delta: **pass**, no blocking findings.
