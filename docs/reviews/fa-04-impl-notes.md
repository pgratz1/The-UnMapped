# FA-04 knightly orders: implementation notes

Generator engineer, branch `fa/04-impl`, from `docs/specs/fa-04-knightly-orders.md` r1 (every recommendation of its section 25, readings O-R1 to O-R13 as written). Generator 0.39.0, schema 19, history report v20.

## The two readings left to the engineer

- **O-R7 (a role inside a choice word): not accepted.** The template parser refuses `{`, `}`, `|` and `?` inside a choice word (`is_word` in `event_catalogue.cpp`), so the spec's fallback is used: every role stands outside the choice, optional roles with the form `all` (which renders nothing when absent and no leading space), and the choice words carry the spacing. See I-1 for the template texts as built.
- **O-R9 (the pass's col cell inside history): not readable.** `HistoryInputs` holds no `pass` table; conflict's `pass_defense` reads only `region_border.pass_id` (`conflict.cpp`, `defence_at`). A pass order's wild seat is therefore always `MonstersSubsystem::height_cell(ctx, r, the cells of the open seats, seat_spacing)` in the battle's region (the spec's fallback). Adding the pass rows to `HistoryInputs` would touch the resume path and every history input reader; not done.

## Readings (I-)

- **I-1 Templates (12.2) under O-R7.** 136: `{record?At the close of an age of wars, |}{charge?|after the long war, |...}` (the charge words lower case, so a record founding reads "At the close of an age of wars, after the long war, ..."; the renderer capitalises a sentence's first letter), `{founder} of {civilization} founded {order}{charge?|, sworn to the realm|, sworn to hold the pass|, sworn to |, sworn to keep the horror bound|, sworn to guard }{god:all}{artifact:all}, ...`; `{civilization:under}` dropped, since for a ruler founder it printed "X of Y under X". 137: `{master:under}` in place of `{master:all}` (the spec's form glued the master's name to the enemy's). 138: `{taker:all}` dropped from the text for the same reason (the taker stays a participant and a link); `{outcome?, and was disbanded|, and raised a new seat at }{site:all}`. 139: `When {civilization} fell, {order} {outcome?kept its watch at|left|was disbanded at} {former}{outcome?| for exile with |}{host:all}.` 140 and 141 as the spec. Words are taste; the critic reads them.
- **I-2** O-R9 as above.
- **I-3 The hero (2.2 fit 1, 8).** `FigureView::hero_of(c)` returns a living champion ahead of the hero (P5-08 PN5), so the spec's test would make a champion a "hero" founder (fit 1, role 6), which O7 refuses. New const seam `FiguresSubsystem::realm_hero(civ)` (the realm's hero proper, `hero_[civ]`); fit 1 and the master's hero candidate also require role 4.
- **I-4 Kind 136's role `charge` is named `guarded`** (spec defect D-1: role 6 `charge` and value 1 `charge` share a key, which the compiled catalogue refuses: "repeats a role or value key"). O3 reads the lair of a horror order from `guarded`.
- **I-5 Record founding (4.4).** The realm of 4.4 with no reign founds nothing and the record waits (the founder must be its ruler). w is c's ended war as a principal with the largest `end_event`; its foe is the 136's `foe`; x's `event` for the entry is the cause (no draw is keyed by it).
- **I-6** `PantheonSubsystem::order_state_seam` takes `std::optional<std::int64_t>` for `ended_year` (NULL while not ended).
- **I-7 O6 (spec defect D-2).** A 138 or 139 is placed at the former seat (6.1, 6.2: "settlement H(o)'s settlement"), while the new seat it opens stands in another town; O6's "`settlement` that event's settlement" is checked only for a seat opened by a 136.
- **I-8 O5.** "The event that opened the owner's faith" is accepted as a `cult_adopted`, `cult_founded` or `faith_changed`. A bad `until_event` reports `order chapter until_event <e> does not close it` (the spec gives the `since_event` text only).
- **I-9 "In force at its year" (O8, O11, O4 overlaps)** is judged by event ids (`since_event <= e < until_event`), since in E - 1 the T4 and T6 passes share a year.
- **I-10 Glyph 26.** "Inked at its edge" is read as: every cell outside the shield at Chebyshev distance 1 is ink, then the halo rule (radius 3 grid; the shield's body dx -1..1, dy -2..1, the point (0, 2)).
- **I-11 Realm line (14.1 item 3).** `  orders: fa<id> <name> (<charge>)[, ...][; sworn to it: fa<id> <name> (<state>)[, ...]]`; with no serving order, `  orders: sworn to it: ...`.
- **I-12 [figures] (14.1 item 5).** A ruler who founded an order with fit 0 shows `founded fa<id> <name>` in its deed list. The deed key `order` is appended to `figure_deed_keys()` (deed 14, the reign's tally) but not to the epithet data's enumeration in `kinds_history.cpp`, so no epithet uses it yet.
- **I-13 [orders] and [sites].** The seat named on an order line is its open seat at E, else its last one. A seat's `[sites]` line reads `seat of <name> (fa<k>)`; the site ending word list gains `taken` (9).
- **I-14 Timeline.** `orders_at(Y)`: founded by Y and `Y < ended_year` (the "in force" reading). `order_master_at` uses `born <= Y < died` as `figures_alive`.
- **I-15 Guild code counted every `chapter` row.** The report's `[guilds]` count, the realm `guilds:` line, the digest's guild statistics and `Timeline::chapters_at` now read the chapter rows of guilds (faction kind 2) only; an order's chapters are read by `orders_in` and the `[orders]` block.
- **I-16 Masters (8).** A vacant mastership is "dead" when the last named master is 0 or not alive by `brief`; "exiled" when alive with status 2. The 140's cause: the old master's death event, else its `exiled`, else the order's 136.
- **I-17 A ruler recorded by `found_order`** has its 136 as `start_event`, so its later `figure_died` cites the 136 (the generic rule). P5-11b L-B6 makes a ruler named by kinds 117, 119, 121, 125, 126, 127 cite its realm's founding instead, and V13 refuses a death citing those. The spec says the deed records a ruler "exactly as `cast_out`"; the lead should rule whether 136 joins that list (it would change no draw, only the cause). Seen in seed 2 at 1024: "Kit-Greegg of the Snoskrag Mob died at the age of 36. [causes e392]" (e392 its order's founding).
- **I-18** `found_order` names an unnamed reign whatever the figures tuning's `name_rulers` (the deed always records).
- **I-19** A rebuilt or exiled seat is named with the order's founding culture's seat forms.
- **I-20** The test seam's culture forms are keyed by culture key (`OrderCultureForms::culture`), mapped to culture ids at the first pass.
- **I-22 A ruler founder's reign must have begun by the pass's year** (`reign_brief(c).start <= Y`); in a quiet step a reign begun later in the step would give the founder an `office_from` after its 136 (P5-06 invariant 4). The record founding waits likewise.
- **I-21 6.1's budget.** "Waits for a later step" applies in Q4 only; in T6 of E - 1 no budget is read (as the spec).

## Spec defects

- **D-1** Kind 136 repeats the key `charge` as role 6 and value 1 (I-4).
- **D-2** O6's settlement rule cannot hold for a seat opened by a 138 or 139 (I-7).
- **D-3** 12.2's templates place roles inside choice words (O-R7) and glue `{master:all}` and `{taker:all}` to the preceding name (I-1).
- **D-4** 136's `{civilization:under}` repeats the founder when it is the ruler (I-1).
- **D-5** The record founding's two openers both start with a capital letter in the spec's text (I-1).

- **D-6** 13.1 forgets that the generic relation check (`digest_tables.cpp`, types 1 to 9) must admit `b_type` 10 for a relic order's `sworn` row; widened to 10.

## First numbers (20 default 1024 worlds, seeds 0 to 19, before calibration)

Orders per world 1 / 1 / 3 (min, median, max); founders ruler 30, hero 0, champion 1; record foundings 6; by charge border 26, pass 0, holy 3, horror 1, relic 1; at E serving 28, in exile 3, watch 0, disbanded 0; 139 outcomes 0/3/0, 138 rebuilt 22, disbanded 0; events 136: 31, 137: 114, 138: 22, 139: 3, 140: 8, 141: 3 (median 7 a world, max 43); summary median 700 lines. Only 5 battles at a pass fall in the founding window in the 20 worlds, so `pass` orders need a much higher `found_permille.pass` or a wider occasion; heroes rarely exist when an occasion comes. All 20 worlds pass both readers. Processor time seed 0 at 1024: 25.87 s against 25.64 s at 0.38.0 (three runs each, user time).

## Seams added to other subsystems

- `FiguresSubsystem`: `found_order`, `figure_death_event`, `realm_hero` (I-3); `Tally::order`, deed key 14 `order`.
- `PantheonSubsystem`: `add_faction_seam` accepts kind 3; `order_state_seam`; a faction row keeps its kind (2 or 3) from the seam.
- `MonstersSubsystem`: `open_site` accepts kind 9; `end_site_seam` ends an open kind 9 site with 7 or 9.
- `ArtifactsSubsystem::artifact_class`.
- `worldgen/src/history/chance.hpp` (`chance_scaled`, `chance_pm`, `chance_ppm`) replaces the copies in `peoples.cpp`, `monsters_deep.cpp` and `guilds.cpp` (FA-03a audit A1).
- Reader checks: `order_tables_problem` (O1 to O13) after `guild_tables_problem` in both readers; G3 admits kind 3; G4 to G6 skip an order's chapter rows; the site checks admit kind 9 (origins 136, 138, 139; endings 0, 7, 9; ending 9 only for kind 9).

## Not done here

Tests other than the engineer's small file (`worldgen/tests/fa_04_engineer_test.cpp`, CTest entry `worldgen-tests-orders-engineer`), references and goldens (test writer); calibration; the viewer (`gdext/`); the `world-hashes.sh` case; CLAUDE.md, README, CHANGELOG, proposals.

## Hunt charge (r2)

Charge 6 `hunt` as spec r2 gives it: `order_charge_words()` gains `hunt` (so `found_permille`, `founders` and `emblems` require it); `orders_founder` refuses `ruler` in `founders.hunt` with the existing message; `OrdersTuning` arrays hold six charges (code default `founders.hunt` = [`hero`]); the scan adds an entry per 88 in the window (c = its `slayer`, the slayer H = its `hero`, the monster); `hunt_founder` replaces the founder list for charge 6; the seat is 5.1's relic rule; the 136 gains role 9 `monster`; the `sworn` row points to the realm; kind 136 `charge` 1 to 6 and the template's seventh choice words with `{monster:all}`; O1, O3, O7 and FA-03 G3 widened; `orders_by_charge` six counts; the realm's "sworn to it" list covers charges 1 and 6; `order_charge_word(6)` = `hunt`; `schema.md`.

Readings:
- **H-1** "alive by `brief`" is tested for the slayer (`FigureView::brief(H).alive`) before the fit tests; the fit tests (role, standing status 1, not `bearer_corrupted`, not a master of an order not ended) are the same function as for charges 1 to 5 (`fit_ok`). A champion is never `bearer_corrupted`, so the corruption test is harmless for fit 2.
- **H-2** "H = `realm_hero(c)`" and "H = `champion_of(c)`" are read at the pass, in the order of `founders.hunt`; a slayer who is no longer the realm's hero or champion (replaced, outlawed, dead) founds nothing.
- **H-3** The `monster` participant is appended after `foe` (seq 9), so participants stay in seq order.
- **H-4** The engineer test `fa-04 engineer: a hunt founding` reads seeds 1 to 3 at 512 with the shipped data.

Checks: with `enabled = 0`, seeds 0 to 2 at 512 equal 0.38.0 (a `main` data root, the `fa04base` build) in all 37 tables but `meta` and the three catalogue tables. 20 default 1024 worlds (seeds 0 to 19, interim `found_permille.hunt` 900): every world generates and gives both report levels (both readers pass); orders per world median 4, max 8 (89 in all); founders ruler 73, hero 14, champion 2 (18.0% by a hero or champion); by charge border 55, pass 0, holy 15, horror 3, relic 3, hunt 13; hunt orders in 11 worlds, median 1, max 2 per world, all 13 by the realm's hero (fit 1); summary median 705 lines.

Fixture data roots that need the `hunt` fields of `found_permille`, `founders` and `emblems` before they load: `worldgen/tests/data/geo/history/orders.toml`, `worldgen/tests/data/geo-small/history/orders.toml`, and the fixture tunings `worldgen/tests/data/orders/orders-small.toml` and `orders-forced.toml` (their inline `found_permille` replaces the whole record); also the tuning strings in `worldgen/tests/history/fa_04_api.hpp` and `history_orders_data_test.cpp` (test writer).
