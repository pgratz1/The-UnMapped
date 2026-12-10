# P6-01 Carried follow-ups

Status: **r2, 2026-12-10, as built** (r1 approved 2026-12-09 with lead rulings L-1 to L-3, section 17; L-4 at integration, section 5; the readings of `docs/reviews/p6-01-impl-notes.md` I-1 to I-9, `p6-01-tests-notes.md` T-1 to T-8 and `p6-01-integration-notes.md` are written into the sections they touch; what is left is section 18). The first stage of P6 (`docs/specs/p6-00-derivation-polish-overview.md` r1, 3.1 row P6-01, 4, 5, 7). Written on `p6/01-followups` from main at fcc864b2: generator 0.42.0, schema 20, history report format v22, 141 event kinds, 158 streams, nineteen `world-hashes.sh` cases. Sources: FA-05 r2 (`fa-05-stage-close.md` 2.2, 6, 13, 16, 17.1, 22), `docs/reviews/fa-05-stage-close-audit.md` (A1, A3, A4, A5), `fa-05-stage-close-world-critic.md` (F1, F7), `fa-05-stage-close-validation.md` (F1), `p5-exit-check.md`, `fa-02-faiths-validation.md`, `p1-07-mountain-height-audit.md` (A1 to A3), FA-01 5.3 and the code named in each section.

This stage gives generator **0.43.0**. **Schema stays 20** (no table, column, code, key, kind, role, value or stream). **History report format stays v22**: no line form of the report changes; only the stored templates of two kinds change, and the report renders stored templates (R-5). It adds no rule of history: every history row other than the `template` column of `event_kind` rows 71 and 85 is byte-identical to 0.42.0 (invariant I1).

Integer arithmetic only; nothing here adds a draw, a container iteration or a float.

## 0. Items (overview 4) and what each changes

| # | Item | Section | World bytes | History rows | Report text |
| --- | --- | --- | --- | --- | --- |
| 1 | Critic F1: doubled "with" in allied battles | 1 | yes (`meta.content_hash`, `event_kind.template` of 71 and 85) | no | yes (rendered sentences of 71 and 85 with `ordered` 1); format unchanged |
| 2 | Critic F7: "came to nothing" never seen | 2 | no | no | no |
| 4 | Evil-gods drift: trace only | 3 | no | no | no |
| 11 | Audit A1: `world_orders_max` above the `order` role's 12 | 4 | no (shipped); fixture worlds only if 4.2 says so | no (shipped) | no |
| 13 | Audit A3: `HistoryView::load` lacks the digest's earlier checks | 5 | no | no | no (error texts of corrupt files only) |
| 14 | Audit A4: named catalogue-version gate | 6 | no | no | no |
| 15 | Audit A5: cost only | 7 | no | no | no |
| 16 | H30 fixture script; H25's wariness citation | 8.1 | no | no | no |
| 17 | FA-02's dropped fixture witnesses | 8.2 | no | no | no |
| 18 | Replay gaps | 8.3 | no | no | no |
| 24 | H21 to H23 fixture scripts | 8.4 (deferred) | no | no | no |
| 29 | `fa-04-calibration.md` says OR3 25% | 8.5 (lead) | no | no | no |
| 32 | P1-07 A1, A2: `true_tan4` guard text; `height_mm` range | 9 | no | no | no |
| 33 | P1-07 A3: raw `water_depth` text in the viewer | 10 | no | no | no (viewer and legend text only) |

Not in this stage: every other row of overview 4 (items 3, 5 to 10, 12, 19 to 23, 25 to 28, 30, 31, 34 to 47), with the landings the overview gives. Item 24 is deferred (8.4).

# Part 1. Template (world bytes)

## 1. The order clause of allied and led battles (item 1)

**Defect.** Kinds 71 `allied_battle` and 85 `battle_led` render the ally roles with the form `with` (", with A and B,", `event_catalogue.cpp` render, `Form::with`) and then FA-05 2.2's order clause `{ordered?, with |}{order:all}{ordered? at its side|}`. With an ally present the sentence reads "with" twice, and "its side" can be read as the loser's ally's (critic F1: "defeated the Warrens of Skozzsneeg, with the Zeexsnuzz Mob, in the Fey Leas, with the Sworn Band of the Red Rampart at its side").

**Rule.** The template language has no switch on whether a role has participants, and none is added. In the templates of kinds **71 and 85 only**, in `game/data/history/report.toml`, replace the substring

```
{ordered?, with |}{order:all}{ordered? at its side|}
```

by

```
{ordered?, and |}{order:all}{ordered? fought on the winning side|}
```

Nothing else in either template changes; in 85 the clause still follows `{@causes:bearer_corrupted=gave no quarter| and |}`. Kinds 22 and 23 keep FA-05 2.2's clause (no ally role, so no doubling; the critic read them as good). Both choices are two-word choices (P3-04 8.4): value 1 renders the first word, 0 the empty second; `{order:all}` renders nothing with no participant and joins several with `, ` and ` and `.

Samples (from sentences in `p3-06-conflict.txt` at 0.42.0):
- 71, one order, winner ally: `With new-bought arms, the Realm of Ithieglie, with the Hold of Dulimin, defeated the Grork Horde in the Brake of Antlers, and the Wardens of the Iron Gate fought on the winning side; 776 of the defeated and 207 of the victors fell.`
- 85, loser ally: `The Warband of Ghom defeated the House of Nife under Miecie the Hammer, with Clan Durgarin, in West Wood, and the Sworn Band of the High Beacon fought on the winning side; 1,140 of the defeated and 224 of the victors fell.`
- 85, Butcher and two orders: `... in South Downs and gave no quarter, and the Wardens of Ielaeitho and the Grey Tower Wardens fought on the winning side; ...`
- `ordered` 0: the sentence is exactly as at 0.42.0.

**Test data roots.** Every test data root whose `history/report.toml` is a copy of the shipped one (at least `worldgen/tests/data/geo/` and `worldgen/tests/data/geo-small/`; the test writer lists the rest with a grep for the old clause in `report.toml` files and C++ test headers such as `p5_04_alliances_data.hpp`'s `with_p506_templates`) takes the same two edits. The hand-built fixtures H22 to H31 keep the templates they store; they are files of their own catalogue and are not edited.

As built (I-1, I-2): the edited roots are `game/data`, `worldgen/tests/data/geo/` and `geo-small/` (byte-identical copies of the shipped `report.toml`) and the C++ listing `worldgen/tests/p3_01_history_data.hpp`. `with_p506_templates` (`p5_04_alliances_data.hpp`) inserts 1's clause into a template that holds `{winner_ally:with}` (71 and 85) and FA-05's into the others. `fa_05_api.hpp` keeps `battle_templates_042()` as the 0.42.0 text and adds `ORDER_CLAUSE_ALLIED`, `order_clause_of(kind)` and `battle_templates_043()`, the shipped text, which the FA-05 tests of shipped data and generated worlds read.

**What changes.** `meta.content_hash` and `meta.generator_version`; the `template` column of `event_kind` rows 71 and 85; the rendered text of every 71 and 85 with `ordered` 1 in the report, the browser and the viewer. No event, participant, value, cause, relation or other row; no draw (rendering is outside history). No line form of the report, so v22 stays (R-5). Summary length is unchanged (same lines).

**Proof.** Template lines and render vectors in the golden (11.3); I1 by the identity golden (11.2); every 71 and 85 with `ordered` 1 of `geo-seed-42-512` (which has allied battles naming orders at 0.42.0, e.g. e295, e359, e564) rendered by C++ equals the reference, and no rendered 71 or 85 contains both `, with ` before the region and ` at its side`.

# Part 2. Measures (no world byte)

## 2. The "came to nothing" note (item 2)

**Reading of the code.** `crushed_note` (`worldgen/src/history/digest.cpp`) writes `The rebellion came to nothing; <V> remained a vassal of <O>.` for an ending of kind 28 `truce` or 35 `search_abandoned` that closes a war whose declaration cites a claim citing a 125 of (V, O), when the `vassal` row (V, O) is in force after the ending's year (`since <= year` and `until` absent or `> year`).

- **A truce can never give it in a generated world.** `end_war` calls `VassalageSubsystem::rebellion_ended` with winner 0, which frees the vassal (`FreedHow::truce`, FA-01 5.3, Paul's Q-FA-01-3) and closes the `vassal` row in the truce's year, so `until > year` fails. H31's truce case is a hand-made file and stays valid for the reader.
- **An abandoned search can.** `abandon_search` (`conflict_war.cpp`) closes the war without calling `rebellion_ended`, so the bond stays in force and the note is written. This needs every settlement of the searched side in the target region to be concealed and `search_years` unfound draws in a rebellion war: rare by construction.

**Rule.** No code change. FA-05 6 item 6 is amended (14) to say that the truce row cannot occur in a generated world. New invariant I3 (12) makes the truce reading a tested fact.

**Count (validation).** On default seeds 0 to 99 at 1024 (0.43.0; history identical to 0.42.0): from the world file, every war whose declaration cites a claim citing a 125 (a rebellion war), tabulated by the kind of its `relation` row's `until_event` (27 `peace`, 34 `war_won`, each split by winner V or O; 28; 35; a conquest; open at E), and the counts of the lines `The rebellion came to nothing;` and `The rebellion was crushed;` in `report --history --level full`. **Accept as rare** when the note count equals the number of 35 endings of rebellion wars with the bond in force (including 0 of 0). **Defect** (back to the engineer, report text, v23) when they differ.

## 3. Evil-gods drift: trace (item 4; report only)

An Opus agent runs it alongside validation. No tuning, no rule change, no committed instrumentation; a rule, if one is needed, goes to P6-02 (overview R8). The floor of 80% stays.

**Known figures** (share of default 1024 worlds where an evil god acts): 0.33.0 178 of 200 = 89.0% (`p5-exit-check.md`); 0.35.0 52 of 60 against 50 of 60 at 0.36.0 on the same seeds (`fa-02-faiths-validation.md` F5); 0.36.0 85 A, 82 B; 0.42.0 83 A, 77 B, 80.0% pooled (`fa-05-stage-close-validation.md` F1). Under `meddling`: 47 of 50 at 0.33.0 and at 0.42.0. With p near 0.83 the standard error on 200 worlds is about 2.7 points.

**Mechanism to test (from `pantheon.cpp`).** One candidate per act tick for the whole world: `best_candidate` takes the pair (g, c) of greatest |regard| over all gods that passes `is_candidate`; it acts only if the act draw passes and `kind_weights` is not all zero. `is_candidate` refuses a pair when |regard| < `act_threshold`, regard is 0, the realm is not alive and visible, the god rests (`god_rest_years`), the pair rests (`pair_rest_years`), no contribution of the regard's sign lies within `regard_memory_years`, regard > 0 and c is the god's foe, or regard < 0 and c's faith is the god's cult. An evil god can therefore be crowded out by stronger pairs of other gods.

**T1, by version (world files only).** For each of 0.33.0, 0.34.0, 0.35.0, 0.36.0, 0.37.0, 0.38.0, 0.39.0, 0.41.0 and 0.42.0 (0.40.0 has 0.39.0's history), build `linux-gcc-release` at the merge commit that set that `GENERATOR_VERSION`, generate default seeds 0 to 99 at 1024 with that commit's `game/data`, and read `[stats]` of `report --history --level full`: `divine_acts`, `divine_good`, `divine_neutral`, `divine_evil`, `divine_creators`, `divine_flares`. Table per version: worlds with `divine_evil` > 0; medians of the five counts.

**T2, at 0.42.0 and at most one other version** (the version before the largest single drop of T1), with a local counting patch in `PantheonSubsystem` that writes nothing to the world: per world, per act tick, the camp of the best candidate (or none), the act draw's outcome; per evil god, ticks where one of its pairs passed `is_candidate` but was not the best, and for its strongest pair the first failing clause in the order listed above; the greatest |regard| any evil pair and any other pair reached. Aggregate over the worlds without an evil act.

**Output:** `docs/reviews/p6-01-evil-gods-trace.md`: T1, T2, one paragraph attributing the drift (version, mechanism, numbers) or saying it is within sampling spread, and a recommendation for P6-02 (a rule or none). Budget: at most nine versions, two instrumented; a version that does not build is reported and skipped.

# Part 3. Code with no world byte

Each section leaves every byte of every shipped world unchanged; I2 (12) proves it.

## 4. `world_orders_max` (item 11; audit A1)

**Defect.** The `order` role of kinds 22, 23, 71 and 85 allows 0 to 12 participants (`event_catalogue.cpp`), while `history.orders.world_orders_max` accepts 1 to 64 (`kinds_orders.cpp`, `i("world_orders_max", 1, 64)`). With more than 12 orders a side can list 13 and the append fails.

**Rule.** The field's range becomes **1 to 12** (`i("world_orders_max", 1, 12)`); the loader refuses 13 or more with its usual out-of-range error. The role's maximum stays 12 (raising it would change `event_kind_role` in every world). Shipped value 12: no shipped byte changes; the content hash is of the data, not the schema.

**4.2 Fixtures.** `worldgen/tests/data/orders/orders-small.toml` and `orders-forced.toml` hold 24, and `fa_04_orders_reference.py` mirrors it (`world_orders_max=24`). All three become 12. The test writer first counts orders founded (stat `orders_founded`) in every world case of these tunings in the goldens (`fa-04-orders`, `fa-04a-orders`, `fa-05-close`) and in the property seeds at 0.42.0: if none exceeds 12, those worlds are unchanged but for `content_hash`; otherwise the changed cases are re-recorded from the reference and named in the tests notes.

As built (I-3, T-7): the two fixtures hold 12, and `fa_04_api.hpp`'s bound and `history_orders_data_test.cpp` follow. At 0.42.0 orders-small seeds 0 to 9 found at most 9 orders and orders-forced at most 10 but for seed 4 (14), which no test or golden uses; so no test or golden world moves, only the two fixtures' content hashes (`fa-04-orders.txt`, two `fixture` lines). `fa_04_orders_reference.py` sets its fixture value to 12 but keeps the bound 64 in its field table (18).

**Test.** A tuning with 13 is refused, with 12 accepted (and 0 refused).

## 5. One first error for both history readers (item 13; audit A3)

**Defect.** `history::read_history_tables` (the digest reader, `digest_tables.cpp` `read_and_check`) checks, in order: history present; the chronology section; `inspect::history_stats`; then `Checks::run`: regions, phases, events' phases, civilizations, settlements, census, region control, relations, region names, monster tables, gods and races (and the subsystem checks after them). `HistoryView::load` (`event_catalogue.cpp`) runs none of the checks before relations, so a file with a defect there and a later one gives different first errors. P6's derivation stages read through both (overview 5.3).

**Rule.** At its start, `HistoryView::load(world)` calls `history::read_history_tables(world)`. If that returns an error whose code is not `history_missing`, `load` returns that error unchanged (code and message). With `history_missing` or success, `load` goes on exactly as at 0.42.0. Its own checks stay (now unreachable on any file the digest refuses). So for every file the digest reader refuses, both readers give the same first error; a file the digest accepts and the view refuses is unchanged (none is known).

Callers that already call `read_history_tables` first (`load_history`, `build_history_report`) read the tables twice. Accepted: `report --history` on seed 0 at 1024 must stay under **0.05 s** (validation; 0.02 s at 0.42.0).

**Tests.** For a 512 world, one corrupt copy per check of `Checks::run` before `relations` (regions, phases, events' phase, civilizations, settlements, census, region control), each also with a bad `relation` row: `HistoryView::load` and `read_history_tables` give the same code and message, the digest's message for the first defect. On a `--until regions` world and on a P0 empty world, `HistoryView::load` gives the result the test writer records from 0.42.0 (tests notes). Existing tests that expect a view-only message on a file the digest refuses earlier take the digest's message; the test writer lists them.

As built (I-4, T-4): the digest reader runs at the very start of `load`, before the catalogue read. On a `--until regions` world and a P0 empty world the digest gives `history_missing` and `load` returns ok, as at 0.42.0.

**Lead ruling L-4 (integration, 2026-12-09).** The rule also covers the converse r1 did not name: `HistoryView::load` returns the digest reader's first error for hand-made files the view used to accept (no generated world is such a file). No production seam is added; the affected tests were fixed on the test side:
- `history_engine_property_test.cpp`: the stub worlds' synthetic `regions` stage also writes table `biome` from the shipped definitions, so the digest accepts them (it refused them with `biome 3 is not a biome`).
- Cases whose point is an out-of-order year (`history_engine_r17_test.cpp`, an event of year 5 after events of 5999; the declaration-note case of `history_conflict_r19_test.cpp`) assert the refusal: the view's error equals the digest's first error (`corrupt table 'event'`).
- Cases where the year is not the point date their rows 5999 (`history_engine_r19_test.cpp` 22.1 and 22.2, the flare-up case of `history_conflict_r19_test.cpp`).

## 6. Named catalogue-version gate (item 14; audit A4)

**Rule.** In `worldgen/include/worldgen/history/event_catalogue.hpp`:

```
// True when the catalogue's kind `kind` holds the value key `value` (or role `role`).
[[nodiscard]] bool catalogue_holds_value(const EventCatalogue& c, std::string_view kind, std::string_view value) noexcept;
[[nodiscard]] bool catalogue_holds_role(const EventCatalogue& c, std::string_view kind, std::string_view role) noexcept;
// L-C3: the catalogue of 0.42.0 or later (kind 22 `battle` holds `ordered`).
[[nodiscard]] bool catalogue_from_042(const EventCatalogue& c) noexcept;
```

An absent kind gives false. V14 (`vassalage_checks.cpp`, the `tight` flag) uses `catalogue_from_042`. A later stage that gates a tightened check on a catalogue adds one named `catalogue_from_<version>` beside it. The checks that read a value as -1 when absent (O8, O15, G13's opener) are unchanged.

**Tests.** `catalogue_from_042` is true on the compiled catalogue and on H31's, false on H30's; both `holds` functions false for an unknown kind, role or value.

## 7. Cost (item 15; audit A5)

1. `report_master_of` (`history_report.cpp`) walks every event for each serving order. Replace by an index built once per report: for each order id, its 136 (`founder`) and 140 (`figure`) events in ascending id as (year, figure); M(o, Y) is the figure of the last entry with year ≤ Y, shown when its `died` is absent or after Y. Events ascend by id with non-decreasing year, so the result is the same.
2. `HistoryView::load` reads table `relation` twice (the relation check and the later read); read it once and use the rows at both points.
3. The 138 pin's `std::find` (`digest.cpp`) scans a list of at most `SUMMARY_ORDER_PINNED` = 12: **accepted**, no change.

As built (I-5, I-6): the index `OrderMasters` (a `std::map` from order id to (year, figure) in ascending event id) is built once in `Report`'s constructor and passed to each `BlockBuilder`; a `BlockBuilder` made alone (`civilization_block`, the browser) builds its own once, on its first realm block that reaches the orders line (audit A1, 18). A 136 or 140 with no `order` participant lands under id 0, which no order has. The relation rows are read once at the relation check (the earlier point) and reused by the P5-04 9.1 block, so a read error surfaces where it did.

**Proof.** Every report golden and fixture expected file unchanged.

# Part 4. Tests, fixtures and documents

## 8. Test-writer and validation items

**8.1 Fixture scripts (item 16).** `fa_04a_h30_fixture.py` must run at 0.43.0: it builds on the 0.41.0 catalogue explicitly (through `fa_04a_serve.py` or a version argument) and writes the expected file with the reference's v22 report. Done when a run reproduces the committed `h30-v21.toml` and `h30-v21.expected.txt` byte for byte. `fa_01a_h25_fixture.py`'s motive-3 rebellion that cites a wariness turn stays (valid for its v16 catalogue under L-C3); the script's header says so. Changing it would rebuild H25 to H31 (each script builds on the one before), which this stage does not do (question L-2).

**8.2 Witnesses (item 17).** Re-pick at 0.43.0, searching seeds 0 to 49 at each fixture's usual size: `alliances-small` with a `spoils_withheld` and an `alliance_spurned`; `pantheon-report` with a certain act, a stir and a cult ended suppressed; `artifacts-h21` with a claim citing a corruption. Each found witness becomes an assertion in the property file (12). One not found is named in the tests notes with the golden case that still holds it.

**8.3 Replay (item 18).** Validation runs `check-world --tuning shipped --replay` as FA-05 14 did, on shipped seeds 10 to 19 at 1024 and 5 to 9 at 512 at 0.43.0: 0 differences and 0 problems expected. A difference is reported to the lead, never tuned. The references learn 0.43.0 by version constants only (L-M1).

**As built.** 8.1: the script builds on the 0.41.0 catalogue (`unuse_042()` then `use_041()`) and reproduces both files byte for byte; it still prints three PROBLEM lines and exits 1 (18). `fa_01a_h25_fixture.py`'s header says the wariness citation stays (L-2). 8.2 (T-6): alliances-small can be built by C++ only on the stress geographies (seeds 0 to 7, 9, 12 to 14); seeds 3, 5 and 7 hold both kinds, asserted in the property file. `pantheon-report` and `artifacts-h21` are built only by the references, so their witnesses are asserted by `p6_01_followups_reference.py witnesses` (run through `fa_05_serve.py`): pantheon-report seed 3 (a certain act, a stir and a cult ended suppressed), artifacts-h21 seed 1 (a claim citing a corruption). 8.3: the references learn 0.43.0 by `STAMP_043` and version aliases only.

**8.4 Deferred (item 24).** H21 to H23 predate the `order` role and hold no clause this stage changes, so their scripts stay as they are (overview: "else def").

**8.5 The lead's document (item 29).** `fa-04-calibration.md`'s OR3 line gets a note that the bound is 18% (L-C6). The lead's task, not the engineer's.

**8.6 World file size (overview 7.1).** Validation measures `world.db` size at 0.42.0 and 0.43.0 on default seeds 0 to 99 at 1024 and 0 to 9 at 2048 (median, max), the base for P6's size bound.

## 9. Height helpers (item 32; P1-07 A1, A2)

1. **`true_tan4` guard text.** `require_s2` in `geography.cpp` accepts 0 ≤ S2 < 2^34, so 10^8 S2 < 2^61; the producers give S2 < 2^33. The comments in `worldgen/include/worldgen/inspect/geography.hpp` and P1-07 section 7 (amendment, 14) say exactly this. Add `static_assert(TAN_SCALE2 <= (std::numeric_limits<std::int64_t>::max() >> 34));` beside `TAN_SCALE2`.
2. **`height_mm` range.** In `worldgen/include/worldgen/stages/elevation.hpp`: `height_mm(std::int32_t e)` and `water_depth_mm(std::int32_t d, std::uint8_t w)`, both returning `std::int64_t` and exact for every argument (|100 e| < 2^38); add deleted overloads `height_mm(std::int64_t) = delete` and `water_depth_mm(std::int64_t, std::uint8_t) = delete`, so a 64-bit argument does not compile on any compiler. The existing `static_assert`s stay. No caller exists outside the header at 0.42.0 (grep of `worldgen/src`, `gdext/src`, `tools/worldgen-cli`).

**Tests.** The boundary values `height_mm(INT32_MAX)`, `height_mm(INT32_MIN)`, `water_depth_mm(65535, 2)` and `(65535, 3)`; `true_tan4(2^34 - 1)` returns, `true_tan4(2^34)` is fatal. The deleted overloads are checked at compile time (`requires` expression in the test).

As built (I-7, T-5): a `std::uint32_t` argument is ambiguous and also does not compile (as are `long` on MSVC and `long long` on Linux); there is no caller. `p1_07_mountain_height_test.cpp` loops over `std::int32_t` values. `true_tan4(2^34 - 1)` gives `163.8400`; `2^34` and `-1` raise `FatalError`.

## 10. `water_depth` text without a cell (item 33; P1-07 A3; viewer engineer)

**Defect.** The form without a water code, `format_layer_value("water_depth", v)` (`layer_catalogue.cpp`), prints `<v> units deep`. It is used by the legend's grey rows (min and max) and by the viewer's hover when the `water` layer cannot be read (`viewer_model.cpp`). Viewer text only: not in `report`, `hash` or any golden.

**Rule.** For `water_depth` the one-argument form gives:
- v = 0: `0 m (no standing water)` (unchanged);
- v > 0: `land_metres2(v) + " m deep in a lake, " + tenths(v) + " m at sea"`, e.g. 25 gives `1.00 m deep in a lake, 2.5 m at sea`, 1731 gives `69.24 m deep in a lake, 173.1 m at sea`;
- v < 0 (never in a valid world): `tenths(v) + " m deep"`.

The three-argument form is unchanged. The header comment in `layer_catalogue.hpp` and P1-07 8.2 are amended (14).

**Viewer.** No viewer code change expected (the hover keeps the context form; the legend uses the library). The headless check's literal list (`viewer_check.cpp`, the `format_layer_value` checks) adds `format_layer_value("water_depth", 25) == "1.00 m deep in a lake, 2.5 m at sea"`, and a check that the `water_depth` legend's min and max rows contain ` m deep in a lake, ` or are the zero text. Check worlds are unchanged (no history row changes). `gdext-terrain-check` stays green.

**Tests.** The literals of `inspect_layer_catalogue_test.cpp` (`"25 units deep"` and the others) and `p1_07_mountain_height_test.cpp` become the new texts; a vector line in the golden (11.3).

**As built (I-8).** The library text is in `worldgen/src/inspect/layer_catalogue.cpp` and its header comment; -5 gives `-0.5 m deep`. **No viewer code changed.** The headless check (`gdext/src/viewer/viewer_check.cpp`) gained two checks: the literal `format_layer_value("water_depth", 25) == "1.00 m deep in a lake, 2.5 m at sea"` beside the existing `format_layer_value` literals, and the `water_depth` legend's min and max rows containing ` m deep in a lake, ` or being the zero text. Check worlds unchanged.

## 11. Goldens

**11.1 Re-recorded from references** (never from C++ output), after the cross-preset comparison: the files that carry the data's content hash, the version or the templates of 71 and 85, or sentences or hashes over them: at least `p3-01-data.txt` (`p3_data_reference.py`), `p3-06-conflict.txt` (`p3_conflict_reference.py`), `p3-07-report.txt` (`p3_report_reference.py`), `fa-05-close.txt` (template lines 71 and 85, `vector battle_template`, any `table history` line that covers `event_kind`; `fa_04_orders_reference.py`), and the version-stamped files per L-M1. Validation records `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the no-data hashes that move with `meta`. **Gate:** a diff of every golden file between 0.42.0 and 0.43.0 touches only lines that carry the version, a content hash, the templates of 71 or 85, a rendered 71 or 85 with `ordered` 1, a hash over any of these, or the cases of 4.2. Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `p1-07-identity.txt`'s lines.

**11.2 Identity golden** `worldgen/tests/golden/p6-01-identity.txt`, recorded once by the test writer from worldgen-cli 0.42.0 (main fcc864b2, `linux-gcc-release`, `--data <checkout>/game/data`), never re-recorded (P1-07's precedent): `hash --db <world> --detail` of `geo-seed-42-512` (`--seed 42 --map-size 512`), `hist-span-2000-512` (`--seed 7 --map-size 512 --history-span 2000`) and `geo-seed-1-1024` (`--seed 1 --map-size 1024`), dropping `file`, `table meta` and `table event_kind`; plus `template <id> <sha256 of the template text>` for every kind 1 to 141 from 0.42.0's `report.toml`.

**11.3 Stage golden** `worldgen/tests/golden/p6-01-followups.txt` from the new reference `worldgen/tests/reference/p6_01_followups_reference.py` (it reuses `p3_engine_reference.py`'s renderer and `p3_data_reference.py`): `template 71 <sha>`, `template 85 <sha>`; `vector render_71_85 <n> <sha>` over hand-built events of both kinds (0, 1 and 2 orders; no ally, a winner ally, a loser ally, both; `pass` 0 to 2; for 85 the Butcher cause present or absent; `winner_dead` and `loser_dead` 0, 1 and 2); `vector water_depth_text <n> <sha>` for v in {0, 1, 15, 25, 1731, 32768, 65535, -5}; `bound world_orders_max 1 12`; world case `geo-seed-42-512`: `table allied_order_sentences <n> <sha>` (event id and rendered text of every 71 and 85 with `ordered` 1, ascending id).

**As built.** `render_71_85` holds 972 lines (T-1: 2 kinds x 3 order counts x 4 ally sets x 3 passes x 1 or 2 Butcher states x 3 x 3 deaths; the Butcher cause is a `bearer_corrupted` event). It is checked by the reference only (T-2): since 5 the view refuses a hand-built battle with no war or civilization behind it, so C++ checks its renderer on the 29 sentences of the world case. I1's `event_kind` check (T-3) compares each row's template (71 and 85 against 11.3, the rest against 11.2) and the ids 1 to 141; the other `event_kind` columns are not covered. `hist-span-2000-512` is generated in C++ with the library's defaults for the other settings, which match the CLI's. Re-recorded (11.1 gate passes): `p3-01-data.txt` 3 lines, `p3-04-engine.txt` 10, `p3-05-peoples.txt` 34, `p3-06-conflict.txt` 165 (43 `table event_kind`, 122 sentences, each the old one with its last `, with X at its side;` turned into `, and X fought on the winning side;`), `p3-07-report.txt` 125, `p4-01-timeline.txt` 34, `p4-04-markers.txt` 2, `p4-05-browser.txt` 10, `fa-04-orders.txt` 2, `fa-05-close.txt` 3; the literals of `history_report_v3_test.cpp:316-317` re-taken from `p3_report_reference.py`. Validation recorded `p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (7) and six literals in `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.

## 12. Invariants and tests

**Invariants** (every seed):
- **I1** History rows: every table that `hash --detail` lists, except `meta` and `event_kind`, equals 0.42.0; in `event_kind` only the `template` of rows 71 and 85 differs.
- **I2** No shipped world changes beyond I1 from sections 4 to 10.
- **I3** Every `truce` ending a rebellion war is followed in the same year by a 126 with `how` 1 citing it, and the `vassal` row (V, O) is not in force after the truce's year (2).
- **I4** No rendered 71 or 85 holds both `, with ` before its region and ` at its side`; every 71 and 85 with `ordered` 1 ends its order clause with ` fought on the winning side`.

I3 is vacuous on both 512 cases (no rebellion war, T-8); it bites in the slow suite and in validation's count of 2.

**CTest entries** (new only; nothing added to existing entries, overview 7.4):

| Entry | File and content |
| --- | --- |
| `worldgen-tests-followups-p601` | `p6_01_followups_test.cpp`: 1's templates and render vectors against 11.3; 4's bound; 5's reader cases; 6's gate; 9's height boundaries; 10's texts |
| `worldgen-tests-followups-p601-property` | `p6_01_followups_property_test.cpp`: I1 against 11.2 on the two 512 cases; I3, I4 and 11.3's world case on `geo-seed-42-512`; 8.2's witnesses |
| `worldgen-tests-slow-followups-p601` | the slow suite `followups-p601-slow` of the property file: I1 on `geo-seed-1-1024`; I3 and I4 on shipped seeds 0 to 9 at 1024 |

Each has the 3600 s timeout. Adapter header `p6_01_api.hpp` if the tests need seams.

**Hash cases.** The nineteen cases stay; every case's `meta` moves and its history text moves wherever a 71 or 85 names an order. No witness is at risk: history rows are identical (I1), so `fa-orders-exile-1024` (seed 138), `fa-guilds-renegade-1024` (seed 12) and `fa-faith-corruption-1024` (seed 105) keep theirs. All nineteen must be identical across the presets before golden recording.

**Targets.** No rule changes, so FA-05 17.1's standing targets hold by I1 and are not re-measured; calibration does not run. Validation reports 2's count, 3 alongside, 8.3, 8.6, the `report --history` time of 5 and the processor time of `generate` seed 0 at 1024 (at most 27.1 s).

## 13. Determinism notes

Templates are data and enter only `content_hash`; no keyed draw reads `content_hash` (it is written to `meta` only, `generate.cpp`, `writer.cpp`). The reader change (5) runs only when a file is read. Sections 6, 7 and 9 change no output. Section 10 is viewer text outside the cross-platform contract. The T2 patch of 3 is local and never committed.

## 14. Amendments (dated notes after each status paragraph, as FA-05 19)

| Spec | Section | What |
| --- | --- | --- |
| FA-05 | 2.2 | kinds 71 and 85 take 1's clause |
| FA-05 | 6 item 6 | a truce never gives the note in a generated world (2) |
| FA-01a | 4.2 | the same |
| FA-04 | its tuning table (`world_orders_max`) | range 1 to 12 (4) |
| P1-07 | 7; 8.2 | guard text (9.1); the one-argument `water_depth` text (10); A1 to A3 closed |
| P3-04 / P5-11 readers | the reader sections naming `HistoryView::load` | the digest's checks first (5) |

No `schema.md` change (no catalogue row changes; templates are data).

## 15. Readings (for the lead's proposals entry "P6-01 carried follow-ups")

- **R-1** The order clause of 71 and 85 reads ", and <orders> fought on the winning side" (1); 22 and 23 keep FA-05's.
- **R-2** The "came to nothing" note can come only from an abandoned search; a truce frees the vassal (2).
- **R-3** `world_orders_max` is capped at the role's 12; the role is not raised (4).
- **R-4** `HistoryView::load` runs the digest reader first and returns its error (5).
- **R-5** A template change that alters no line form keeps the report format version.

## 16. For the runtime

Nothing new to read. The runtime renders events from `event_kind.template`, so it gets 1's sentences from the world file.

## 17. Questions

For Paul: none.

For the lead:
- **L-1** Keep the unreachable truce row of the note (recommended: it is harmless and H31 tests it) or remove it, which changes H31's expected file and makes this stage report v23.
- **L-2** Keep H25's wariness citation under L-C3 (recommended) or rebuild H25 to H31 so that it cites a turn into hatred.
- **L-3** Should kinds 22 and 23 also take 1's clause, for one wording everywhere? Recommended: no.

**Lead rulings (2026-12-09, L-P1).** L-1: keep the truce row (no report change, v22 stays). L-2: keep H25's wariness citation; H25 to H31 are not rebuilt. L-3: no; kinds 22 and 23 keep FA-05's clause. The spec is approved for implementation with these. L-4 (at integration): section 5.

## 18. As built, and open after P6-01

**Measured** (validation, `docs/reviews/p6-01-carried-followups-validation.md`; default worlds at 1024, `linux-gcc-release`):
- "Came to nothing" (2): 1 in 100 worlds (seed 46, from a `search_abandoned`, e1201), only from an abandoned search; of 44 rebellion wars, 23 ended by peace, 10 by truce, 9 by `war_won`, 1 by `search_abandoned`, 1 open. Note count equals the 35 endings: accepted as rare.
- Evil god acts (3): `divine_evil` > 0 in 83 of 100 worlds (seeds 0 to 99), not traced by validation; the trace of 3 (`docs/reviews/p6-01-evil-gods-trace.md`) is not in this branch.
- I1 held on seeds 0 to 19 at 1024 and 100 to 104 at 512; all nineteen hash cases identical across five presets.
- File size (8.6): median 6,756,352 bytes at 1024 (seeds 0 to 9; min 6,680,576, max 6,840,320); seed 0 identical to 0.42.0.
- Processor time of `generate` at 1024: median 25.74 s (seeds 0 to 4; bound 27.1).
- Debug entries above 600 s: `-orders-fa04a-property-a` 674 s (gcc) and 716 s (clang), `-close-property-a` 617 s and 653 s; as at FA-05, under 3600 s.

**Merged with this stage:** `-D_GLIBCXX_ASSERTIONS` on the debug and asan presets (FA-04's audit D-A1, branch `build/glibcxx-assertions`).

**Open:**
- Audit A1 (`docs/reviews/p6-01-carried-followups-audit.md`): `BlockBuilder` keeps a pointer into itself (`masters_ = &own_masters_`) while it can be copied and moved; safe as used (temporaries only). Fix: delete its copy and move, or hold an `std::optional<OrderMasters>` and resolve at each use.
- Audit A2: `HistoryView::load` discards the `HistoryTables` it builds, so the report path reads the tables three times and the viewer's load twice; a later stage may add a `load(world, const HistoryTables&)` form.
- `fa_04_orders_reference.py` still bounds `world_orders_max` at 64 in its field table (no golden line depends on it); correct it at the next change to that reference.
- Pre-existing (tests notes): `fa_04a_h30_fixture.py` prints three PROBLEM lines and exits 1 (its invariant 5 checks battle strengths 150 and 200 against the later calibrated bounds); `fa_04_orders_reference.py fixtures --version 0.42.0` stops with `KeyError 'orders-late'` after writing the two fixtures it needs.

## Revision notes

- r1 (2026-12-09): first text, from P6-00 r1 (3.1, 4, 5, 7), FA-05 r2 (2.2, 6, 13, 16, 17.1, 22), the FA-05 audit, critic and validation reviews, `p5-exit-check.md`, `fa-02-faiths-validation.md`, the P1-07 audit, FA-01 5.3, and the code: `game/data/history/report.toml`, `event_catalogue.cpp` (catalogue, renderer, `HistoryView::load`), `digest_tables.cpp`, `digest.cpp` (`crushed_note`, the 138 pin), `conflict_war.cpp` (`end_war`, `abandon_search`), `vassalage.cpp` (`rebellion_ended`), `vassalage_checks.cpp`, `pantheon.cpp` (`is_candidate`, `best_candidate`, the act choice), `kinds_orders.cpp`, `history_report.cpp` (`report_master_of`), `geography.cpp`, `elevation.hpp`, `layer_catalogue.cpp`, `viewer_model.cpp`.
- r2 (2026-12-10, as built): lead ruling L-4 (5); readings I-1 to I-9 and T-1 to T-8 and the integration notes written into 1, 4.2, 5, 7, 8, 9, 10, 11 and 12; section 10 as built (no viewer code, two headless checks); section 18 (measured values, `-D_GLIBCXX_ASSERTIONS`, open items).
