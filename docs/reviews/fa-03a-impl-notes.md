# FA-03a implementation notes

Generator engineer, 2026-12-06, branch `fa/03a-impl`, from `docs/specs/fa-03a-guild-followups.md` r1. Generator 0.38.0, schema 18 unchanged, history report v19, 152 streams. Lead ruling: R-g7 confirmed (the `settlement` role on kind 134 is a catalogue change); martial founders built with option B (1.7).

## Where the rules are

| Spec | Code |
| --- | --- |
| 1.1 occasions, band | `GuildsSubsystem::occasion`, `foundings`, `found` (`worldgen/src/history/guilds.cpp`); class table `guild_occasion_kinds`, `guild_occasion_of`, `guild_band` (`worldgen/src/history/guild_checks.cpp`, declared in `event_catalogue.hpp`) |
| 1.2 record year | `GuildsSubsystem::record_years` (called once from `prepare`), `record_year_` |
| 1.3 towns, returns | `driving_out` (role 3 `settlement`, `pending_`), `returns` (run after `house_moves` in T4 and Q4) |
| 1.4 drive rate | `driving_out`, local `chance_ppm` |
| 1.5 new house town | `house_moves` (`choose`) |
| 1.6 names | `holds_of`, `with_of` (`guilds_names.cpp`); data |
| 1.8 audit A3 | `prepare` |
| 3.1, 3.2 data | `worldgen/src/data/kinds_guilds.cpp` (fields, `guild_occasion`, `guild_form_emblem` for guilds and cultures), `kinds.cpp` (culture kind checks); `game/data/history/guilds.toml`, `game/data/guilds/*.toml`; copied to `worldgen/tests/data/geo/` and `geo-small/` |
| 3.3 catalogue, templates | `event_catalogue.cpp` (132 values, 134 role); `game/data/history/report.toml` (copied to both fixture roots) |
| 4 report v19 | `history_report.cpp` (header, `[guilds]` header and lines, realm `guilds:` line, grouped end chapters); `digest.cpp` (pins, milestones, stats) |
| 5 reader checks | `guild_checks.cpp` (G10, G11 amended; G13) |
| 2.2 streams | `core/streams.hpp` |

## Readings

1. **`drive_permille` refusal message.** The loader reports an unknown key before any schema check runs, so a tuning that still holds `drive_permille` fails with the generic load error `unknown key "history.guilds.drive_permille"; expected one of ...`, not the spec's `history.guilds: drive_permille is replaced by drive_ppm`. Producing the spec's text would need a phantom optional field in the schema, which would enter the canonical encoding and the content hash. The load still fails, which is the rule; the exact text is for the spec to restate or the lead to rule on.
2. **Duplicate occasion words** are reported with the same message as an unknown word (`guild <key> occasion <word> is unknown`), following the precedent of `guild_founder` for founder words; the spec gives only the one message.
3. **The `renegade` clause of kind 132.** A two-word choice of the renderer is "word 1 for value 1, word 2 otherwise" (`{years?year|years}`), so the spec's `{renegade?|, a renegade among its own people}` would print the clause for every guild that is not renegade. The template keeps FA-03's `{renegade?, a renegade among its own people|}`, which gives the intended text. The other choices of 3.3 (nine words for `occasion`, `fit`, `band`; six for `how`; three for `telling`) are indexed by value and are as written.
4. **A return is in a later year than its driving-out.** G10 asks for the 134 "of an earlier year"; with `return_years` 0 a return could otherwise be drawn in the step of the 134 (returns run after driving out). `returns` waits while the 134's year is not before Y. No effect at the shipped or fixture values (`return_years` 300 and 50).
5. **Occasion search.** The window's first event is found by binary search on `event_year` (the log is in year order, P3-04), and the scan runs down from the last event, taking the first match: the largest id, as 1.1. Events with year > Y (none expected) are skipped.
6. **A founding with no occasion keeps FA-03's causes exactly** (`{deed_event}` or `{P's founding event}`), including FA-03's handling when that id is 0. With an occasion, the list is ascending, distinct, without 0.
7. **K(s) of the band** is the guild kind's data side (`guild_kind.side`), not K'(s); a renegade dark college still gets band 2 when founded by a general (it cannot be: colleges are founded by casters) and the reader replays the same function.
8. **The set U' of 1.5** excludes the settlements holding the current house of any other guild as held in the subsystem at that moment; a guild that moved earlier in the same step counts at its new house.
9. **Pending entries** are dropped only at a step with Y >= B; the counter `returns_dropped` of `GuildsStats` (not stored) counts only drops because c was reached. The report's `guild_returns_by_other` is computed from rows as 4.5 says: after a 134 (g, c), the first later 133 of g naming c whose `how` is not 5, or 135 of g naming c with `opened` 1, counts it; a 133 `how` 5 citing the 134 ends the search.
10. **Grouped end chapters (4.3)** apply at full only. The item is the span from the settlement's link to the end of the civilization's link that follows it; the text before the item has "had a house by" replaced by "had houses by". At summary FA-03's grouping by town is unchanged.
11. **`renegade guilds <x>`** in the `[guilds]` header counts the 132 with `renegade` 1, as FA-03's header did.
12. **Fixture tunings** `worldgen/tests/data/guilds/guilds-small.toml`, `guilds-forced.toml` and `zero.toml` are written by `fa_03_guilds_reference.py` and read by the test adapter, so they are left to the test writer (3.1 gives their values).
13. **G13 on a cause of a class kind that names another realm.** With `occasion` 0 any cause of a class kind fails G13, as 5 says; the generator never writes one (founders' deed kinds are not class kinds).

## Determinism notes for the auditor

- Stream 151 is drawn with `history::draw` at year Y_open(s), once per guild kind in `prepare` (also on resume); stream 152 once per pending entry and T4 or Q4 step with Y >= B, after the budget check.
- `chance_ppm` is a local copy of the project's `chance_scaled(u, p, 1000000)`; `checked_mul` on `drive_ppm * factor` and on `p * L`.
- `pending_` and the occasion map of the record branch are `std::map`; every loop runs in ascending key or id order.
