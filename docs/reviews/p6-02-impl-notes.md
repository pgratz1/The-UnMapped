# P6-02 roads, passes and the sea: implementation notes

Generator engineer, 2026-12-10. Spec `docs/specs/p6-02-roads-passes-sea.md` r2, parts A and B of section 21.
Generator 0.44.0, schema 21 (no DDL), history report v23, 161 streams, 148 event kinds.

## Readings (I-n)

Each is the most reasonable reading where the spec is silent or ambiguous; the ones marked **ruling** need the lead.

- **I-1** The pass rows reach history through `HistoryInputs::passes` (copied from the pipeline context, or read from table `pass` on resume). The engine golden support (`p3_04_engine_golden_support.hpp`) compares them too.
- **I-2** `defence_at` reads the `region_border` row only when the edge kind is 0 (an unbuilt border); a built border's cost is the road's.
- **I-3** A sea lane can be cheaper than a pass plus a river border; the search takes the cheaper, as the cost rule says.
- **I-4** A landfall's eligibility (the target landmass, the voyage it follows) is fixed when the voyage is scanned; later changes in the step do not reopen it.
- **I-5** R8 accepts a founding year at or before the landfall's year (they share a step).
- **I-6** H(c), the realm's home, is its capital's region, else the region of its first settlement when it has no capital.
- **I-7** **ruling** The quiet-step budget of a 148 is charged to its builder, because the engine charges the first civilization participant and `builder` is role 1.
- **I-8** **ruling** R11 binds battle kinds only. `RelationsSubsystem::credit` lets a `disposition_turned` cite a `road_built`, which the earlier, wider R11 refused ("battle e427 and its crossing disagree").
- **I-9** P_R is added to the summary after P_O and P_F, each event alone (no units).
- **I-10** `routes_working_at_end` counts a route open at E whose two realms hold an open `trade` row at E; `enriched_settlements_at_end` counts their end towns.
- **I-11** In 6.2 a partner only needs fewer than `roads_max` open roads, not "no road this pass".
- **I-12** **ruling** The roads run before conflict (L-R1) but read conflict's state (dispositions, lying low, wars). Conflict prepares in its first step, so the roads make no pass until then. Without this guard, seeds 2 to 4 at 1024 aborted with "conflict: race 1 does not exist". The cost is that no road is built in the first step of history.
- **I-13** The Q4 budget must cover every event of one build (the 143s and the 142); otherwise the build is skipped.
- **I-14** A road is refused when its relation key (a, b, kind `road`) is already open.
- **I-15** A sea route does not count as "built this pass" for the per-pass limits of land roads.
- **I-16** Harbour motive 1 ("another landmass") reads L(C) != L(R_t).
- **I-17** The template of 142 puts `{partner:with}` after the builder ("X, with Y, built a road from A to B"). The spec's order produced "..., with Y,." at the end of the sentence.
- **I-18** `draw_road_links` is a separate function, and the CLI calls it before `draw_markers`, so the links lie under every glyph. `draw_markers` does not draw links, so the viewer engineer decides where to call it. Bresenham ties: with x major a tie steps toward +y; with y major a tie steps toward +x (the spec names only +y). A sea route draws the even-indexed pixels of each segment.
- **I-19** A harbour glyph has offset (0, 0) at its quay cell. Harbours draw in their own pass right after mines and sanctums, before standing settlements.
- **I-20** In the `[roads]` route line, "ends grew p0/q0 to p1/q1" uses each town's latest census row at or before the opening year, and at or before the closing year (or E). It is printed for trade and opening roads and for sea routes; realm and pass roads have none.
- **I-21** At summary level, `[roads]` lists only routes (motives 1 and 2, and sea routes), at most `SUMMARY_ROADS_MAX` (8), and every harbour with a landfall. At full level it lists every road and every harbour.

- **I-22** **ruling** R12 reads "in force" at the event: a route row closed in the promotion's year by a later event still serves it. Section 9.2 has peoples read the working routes "as the last roads pass left them", so a promotion can cite a road that the same step's roads pass then abandons. Seed 7 at 1024 failed R12 as written ("promotion e468 cites a road that does not serve it").
- **I-23** Fixture: `worldgen/tests/p3_01_history_data.hpp` gains `ROADS_TOML` (a copy of the shipped `roads.toml`) and the templates of kinds 142 to 148, so that the in-memory data roots load (`missing definition 'history.roads'`). This is the test writer's file; they may redo it.

## Failing default entries (linux-gcc-release, 47 of 125), by cause

All of these are expected movements; none is a behaviour break found so far.

- **Version and count literals**:
  - schema 20, 0.43.0, `# worldgen history v22`
  - 141 kinds, 158 streams, 15 history ids, race field counts, relation kinds and relation types, the `ALL_GROUPS` value
  - Entries: `-climate`, `-biomes`, `-resources`, `-regions`, `-chronology-property`, `-engine`, `-engine-r12`, `-followups-p601`, `-engineer-a`, `-engineer-b`, `-artifacts`, `-artifacts-reader`, `-depths` (part), and the CLI entries `passes-climate`, `biomes`, `resources-generate`, `regions`, `history-settings`, `chronology`, `engine`.
- **Goldens, world bytes and history** (every history changes):
  - Entries: `-engine-worlds`, `-peoples`, `-conflict`, `-conflict-worlds`, `-balance`, `-history-report`, `-timeline`, `-renaming`, `-monsters`, `-markers`, `-browser`, `-relations-golden`, `-alliances`, `-figures`, `-depths-golden`, `-pantheon`, `-artifacts-golden`, `-guilds-golden`, `-followups-p601-property`, `-other` (p0 worlds, the empty meta), and CLI `-conflict`, `-territory` (links drawn), `-other`.
- **Old invariants that now see the new rows**:
  - a relation is between two civilizations, or symmetric with a < b (road rows are settlement pairs, asymmetric)
  - the relation-kind whitelists
  - "host beyond migrate_hops" (P5-03 invariant 5, which measures hops on the geographic graph while roads open the graph)
  - P5-03a 12a, a warming turn citing a `road_built` through `credit`
  - Entries: `-conflict`, `-relations`, `-balance`.
- **Harnesses that build their own subsystem list without roads**, so a configuration with the zero tuning no longer equals the one without the subsystem, and the world no longer equals the harness's stage:
  - the I0 tests of alliances (`-alliances-property`) and relations
  - `-engineer-c`: `history_stage` on synthetic inputs without `passes` (I-1)
- **A bound**: `-pantheon-property-c` (195 against 194).

## Files

New:
- `worldgen/include/worldgen/history/roads.hpp`
- `worldgen/src/history/roads.cpp`
- `worldgen/src/history/roads_sea.cpp`
- `worldgen/src/history/roads_internal.hpp`
- `worldgen/src/history/road_checks.cpp`
- `worldgen/src/data/kinds_roads.cpp`
- `game/data/history/roads.toml`, with copies in `worldgen/tests/data/geo{,-small}/history/`
- `worldgen/tests/p6_02_engineer_test.cpp`

Changed:
- Core:
  - `version.hpp` (0.44.0)
  - `db/schema.hpp` (21)
  - `core/streams.hpp` (159 to 161)
  - `db/writer.hpp` (`PassRow ==`)
- Data:
  - `data/schema.hpp`, `kinds.cpp`, `kinds_history.cpp` (race fields `road_permille`, `sea_permille`, `gate_defense_permille`)
  - `game/data/races/*.toml`
  - `game/data/history/report.toml` and its two fixture copies
- History:
  - `event_catalogue.{hpp,cpp}` (kinds 142 to 148, `landing` and `gate` on 22, 71 and 85, site kind 10, `RoadTables`)
  - `digest_tables.cpp`
  - `inputs.{hpp,cpp}`
  - `monsters.cpp` (the site seams take kind 10)
  - `peoples.{hpp,cpp}`, `peoples_geo.cpp` (graph replacement, enrichment)
  - `conflict.{hpp,cpp}`, `conflict_war.cpp` (landing, the gate, built-way battles)
  - `relations.{hpp,cpp}` (`crossing_voyage`)
  - `stages/history.cpp` (subsystem order)
- Report and browsing:
  - `digest.{hpp,cpp}`, `inspect/history_report.{hpp,cpp}` (v23)
  - `timeline.{hpp,cpp}`
  - `inspect/history_browser.{hpp,cpp}`
  - `inspect/markers.{hpp,cpp}`
  - `tools/worldgen-cli/cli.cpp`
- Docs: `docs/specs/schema.md`

## API names for the test writer's adapter

Roads subsystem:
- `worldgen::history::RoadsTuning` and `roads_tuning_from(const data::ContentSet&)`; code defaults have `enabled` 0.
- `RoadsView`: `enrich_permille`, `enrich_cause`, `edge` (returns `Edge{kind, event}`), `landing_defense`, `gate_floor`, `crossing_voyage`.
- `RoadsSubsystem(PeoplesSubsystem&, const data::ContentSet&)`:
  - wiring: `set_conflict`, `set_relations`, `set_sites`
  - reads: `tuning()`, `stats()` (`RoadsStats`), `built()`, `routes()` (`Route`)
- Test seams:
  - `lane_list(n, region_layer, water_layer, coastal, qx, qy, sail_cells)`
  - `road_path(...)`, which returns `RoadPath{regions, borders, cost, bridges, passes, cuts}`

Seams added to other subsystems:
- `PeoplesGeo`: `base_graph()`, `open_graph()`, `graph_version()`, `replace_graph`
- `PeoplesSubsystem::set_roads`, `ConflictSubsystem::set_roads`, `RelationsSubsystem::set_roads`
- `ConflictSubsystem::prepared()`, `over_built_way`, `gate_floored(p_gate, p_plain, g)`

Readers:
- `road_tables_problem(const RoadTables&)` and `read_road_pass_rows` (`event_catalogue.hpp`)

Timeline:
- `RoadLink`, `roads_at(Y)`, `border_built_at(a, b, Y)`, `landmasses_voyaged(civ, Y)`

Report:
- `HISTORY_REPORT_HEADER_V23`
- `SUMMARY_ROADS_PINNED` (6) and `SUMMARY_ROADS_MAX` (8)
- `HistoryDigest::road_stats` and `road_summary_pinned`
- `RegionInfo::landmass`

Browser:
- `EventGroup::roads` (12), `ALL_GROUPS` 0x1FFF

Markers:
- `GLYPH_HARBOUR` (27), `MARKER_HARBOUR`, `MARKER_ROAD`, `MARKER_SEA_ROUTE`
- `RoadLinkMarker`, `YearMarkers::roads`
- `MarkerOptions::harbours` and `MarkerOptions::roads`
- `draw_road_links(rgb, width, height, scale, links)`

## Defect fixes after calibration

Defects 1 to 4 of `p6-02-calibration.md` and the lead's ruling on I-17. Measured on default seeds 0 to 39 at 1024 (`linux-gcc-release`), before / after.

- **R-H1 (defect 1, harbour closed by an older event).** Spec 7.1 asks only for a standing visible settlement of c; it does not say the region must be c's, while 7.5 closes on "R_t's owner not c" with R_t's `owner_event`. Reading: a harbour town must also lie in a region c holds (`state.region(R_t).owner == c`), so every closing event of 7.5 is later than the opening. `harbour_closings` now fails generation if a closing would cite an event older than the harbour's 144 (an invariant, never seen). Seed 13 with `harbour_permille` 40: `report --history` failed (`site row 81: ended_year 5611 before origin_year`), now clean; `report` and `report --history` clean on all 40 worlds.
- **R-H2 (defect 2, only the largest coastal town tested).** Spec 7.1 says "t = c's harbour town with the largest population". Reading: t is the largest harbour town (then smaller id) whose quay gives a motive of the table; towns without one are skipped. No new stream. Effect on seeds 0 to 39 is nil for harbour worlds (18 / 18): the cause of calibration's "11 multi-landmass worlds without a harbour" is not this rule but spec 2's definition of a coastal region, which excludes islets (`GeoView::Region::islet`, `islet_max_dry_cells` 1172). In seeds 1, 2, 4 and 7 the only other landmasses are single islet regions (233 to 608 cells), so no lane list ever holds another landmass (debug trace: 0 of about 950 openings with another landmass in range). Every world of seeds 0 to 39 with two landmasses of coastal non-islet regions (18) has a harbour. RD6's denominator should be those worlds; 60% of all worlds cannot be met while islets are not coasts.
- **Defect 3 (improved passes).** Not a defect: spec 2 makes a pass border one with `walk_pairs` = 0 and `pass_id` > 0, and only 21 of 40 worlds have one (1 or 2 each; 12 worlds have no `pass` row at all). Of those 21, 10 get a 143; of the other 11, 7 have a pass border with a side never held by any realm (mountain regions without towns) and 4 have both sides held but never by one realm at the same time, which 6.6 needs. So RD7's ceiling is about 52% of worlds and the probabilities cannot move it; worlds with an improved pass: 10 of 40 before and after.
- **I-17.** The 142 template has `{partner:with}` after `{to}` as spec 11.2 (`game/data/history/report.toml` and the two fixture roots `worldgen/tests/data/geo*/history/report.toml`).

Other counts, before / after: worlds with a voyage 18 / 18, with a sea route 3 / 2, landfalls 12 / 17.

## Report defects after tests round two

- **D-1 (fixed).** `history_report.cpp` `[sites]`: the origin-event branch for kinds 5 to 9 also caught kind 10, so a harbour was headed `sanctum of the hidden cult fa0`. The branch now runs for kinds 5 to 9 only, and the head is `harbour of c<id> <name>` (14.1 item 4, reading T-R9; rendered through `named`, the form of the `[roads]` block). No other site-kind word map in `worldgen/` (browser, markers) had the slip.
- **D-2 (fixed, lead ruling: 14.1 item 6 stands).** `roads_by_race` prints six counts for race ids 1 to 6, a zero for a race not present.
- **R5 (fixed).** 13.2 R5 says "`capped` that pass row's", so the row is required. `road_tables_problem` now gives `pass_improved e<id> and its pass disagree` when the 143's pass has no row, as the reference. (A synthetic input with a pass border and no pass row can still make a 143 with `capped` 0, tests notes round two; its world fails the readers. Real worlds always hold the row.)
- **P5-11b stress seed 14 (diagnosis, no change).** e273 is the deed war of c3 (T3, year 972), answered by no general (the appointment did not happen at the declaration). In a later step of the same year the pantheon raises c3's champion (e283 `divine_champion`), and by P5-08's rule (lead ruling in `proposals.md`) the champion takes command of an open war at its raising: e284 `general_appointed` citing {e273, e283}. Not a defect against P5-11b or P5-06: it is a champion's appointment, not an answer to the declaration. Invariant 3 (spec P5-11b 11 item 3, and both checks) excludes later appointments only by year (T11b-12). Smallest fix, test side only: invariant 3 also skips a `general_appointed` that cites a `divine_champion` (or whose figure is a champion). No world byte changes. Not introduced by a road rule: the stress maps now run roads, which shifts that world's stream so the case is reached; the same sequence was possible at 0.43.0.
- **F-T9 (diagnosis).** FA-02 13.1 item 8 defines `faiths_adopted_overlord` as a 107 "whose civilization had at its year an overlord whose faith in force was the faction"; C++ reads the `vassal` and `faith_of` rows by year (since <= Y < until), the reference (reading F-T9) by event ids, so a bond or faith opened later in the 107's own year counts in C++ only. C++ follows the letter of the spec; the reference's reading is the more causal one. Recommendation: the lead rules for the event-order reading and amends 13.1 item 8, after which the C++ stat follows (report text only, no world byte).
- **Stale test seen (not mine):** `history_report_v3_test.cpp` (claim note on h12-v3) still holds the 0.43.0 (v22) report hashes at both levels; it needs the reference's text at 0.44.0.
- **Stale test seen (not mine):** `history_report_worlds_test.cpp:254-255` (slow; P3-07 r17 24.11 item 8) expects `2116 e62 order_founded` and `2116 e61 guild_founded` among c1's milestones on civs4 seed 0 at 1024, ids of 0.43.0's world; P6-02 changes that history.
- **Results (linux-gcc-release, after the fixes):** `-roads`, `-browser`, `-relations*`, `-slow-browser` pass; the P3-07 fixture hashes (H32 included) pass; `-history-report` fails only on the stale v3 hashes and `-slow-history-report` only on the stale milestone ids above. Lint 0 findings.

## Fix round after the world critic (L-R10 to L-R16)

Lead rulings L-R10 to L-R16 and the audit's A1 and A2 (`p6-02-roads-passes-sea-world-critic.md`, `p6-02-viewer-notes.md`, `p6-02-roads-passes-sea-audit.md`). They change world bytes (templates, a catalogue row, the harbour rule, trade causes); no schema, table, kind or stream changes. Every rule below is what the Python reference must mirror.

- **L-R10 (142 comma).** The `{partner:with}` form is unchanged (it renders `, with <names>,` when the role has a participant and nothing otherwise). The 142 template now places it directly after `{builder}`, before the verb, so its closing comma is always followed by a space and a verb: `..., the House of Finen, with the Realm of Ithieglie, built a road from A to B.`; without a partner `..., the Hold of Durn built a road from A to B.` The works clause still follows `{to}`.
- **L-R11 (143 regions).** `{region}` becomes `{region:all}`: both `region` participants in participant order (smaller id first, as written), joined by " and ". Template: `{builder} {telling?made a road over|widened the way over|paved the way over} the pass between {region:all}{capped?, high among the peaks|}.`
- **L-R12 (road sentences by motive; dwarven work).** New value **`opener`** on kind 142, seq 8 (after `telling`), range 0 to 10, always written (not in `value_omitted_when_zero`); a catalogue row only (FA-03a R-g7), as FA-05's `opener` on 132. `hewn` = the builder's race has `gate_defense_permille` > 0 (absent = 0; dwarves 350 in the shipped data). `road_opener(motive, telling, hewn)` (`worldgen/history/roads.hpp`, a pure function): motive 1: `telling` when not hewn, `3 + telling mod 2` when hewn; motive m in 2 to 4: `2m + 1`, plus 1 when hewn (so 5/6, 7/8, 9/10). `telling` is unchanged ((from + Y) mod 3) and still written, though the template no longer reads it. The template indexes two eleven-word choices by `opener` (word i for value i):
  - openers: 0 `for the trade between them, ` 1 `as goods began to pass between them, ` 2 `that its merchants might travel in safety, ` 3 `for the trade between them, ` 4 `to carry the wares of its forges to market, ` 5 `seeking trade beyond the heights, ` 6 `to open its hold to the world beyond, ` 7 `to bind its realm together, ` 8 `to join its halls beneath the mountains, ` 9 `to master the pass, ` 10 `to hold the high pass, `
  - verbs: 0 `built a road` 1 `laid a road` 2 `raised a road` 3 `hewed a road of cut stone` 4 `laid a way of fitted stone` 5 `built a road` 6 `delved a way` 7 `built a road` 8 `cut a road of stone` 9 `raised a road` 10 `hewed a road of cut stone`
  - Full template (shipped `game/data/history/report.toml` and both fixture roots `worldgen/tests/data/geo*/history/report.toml`): `{opener?<openers>}{builder}{partner:with} {opener?<verbs>} from {from} to {to}{works?|, bridging the rivers on its way|, over the pass|, cutting a way through the heights}.`
- **L-R13 (summary pins).** P_R is now built in two parts (`road_pinned` in `digest.cpp`; constants beside `SUMMARY_VASSAL_PINNED` in `digest.hpp`): (1) every event of kind 146, 147, 143 (any `capped`) or 142 with `cuts` > 0, in ascending event id (= year order), taking each while fewer than `SUMMARY_ROADS_PINNED` (**8**, was 6) are taken; (2) then, in ascending event id, each realm's earliest 142 (the 142 of smallest id per `builder`; a later 142 of a builder already seen is never a candidate, even when its first was taken in part 1), skipped when already taken in part 1, added until `SUMMARY_FIRST_ROADS_PINNED` (**4**) of them are added. Part 2's cap counts only the roads it adds, so |P_R| <= 12. The old pins of each realm's first 145 and of 143 only when `capped` 1 are gone (the ruling lists landfalls, sea routes, improved passes and cuts; first voyages stay milestones). P_R is still added after P_O and P_F, each alone; `road_summary_pinned` = |P_R|. The 142 candidacy rule (motives 3 and 4 only with `works` >= 2) and gate battles are unchanged.
- **L-R14 (harbour age).** New required field `harbour_min_years` of `history.roads`, int(0, 100000) (a negative value is refused by the range check), placed after `harbour_kind_min` in the schema and the three TOML files (shipped and both fixture roots), value 100; code default 0. Position: it is the last condition of the harbour-town filter of 7.1 (after kind >= `harbour_kind_min`, `near_sea`, never had a harbour, region held by c): `Y - founded_year(t) >= harbour_min_years`. So a younger town is not a candidate and the next largest eligible town is tried; the test comes before the quay, the motive, p, the budget and the draw, and draws nothing. Voyages are unchanged (a harbour's town is at least 100 years old when it opens, so every voyage is too).
- **L-R15 (trade lost with the roads).** In the alliances pass a `trade_broken` with `reason` 2 adds one cause: the `road_abandoned` (148) of largest id that is (a) above the pair's watermark and (b) has the builder or the partner (when present) equal to either side of the pair; none: no extra cause. The watermark is the engine's last event id at the most recent `trade_breaks` pass in which the pair passed both tests (disposition and reach, i.e. no reason); at the trade's opening it is its `trade_opened` id. The 148s are read from the log in `read_log` (the same cursor as `war_declared`, so a 148 of the step's roads pass is seen). A trade whose reason-2 break waits for quiet budget keeps its old watermark. A reach lost with no road ending touching the pair (a conquest, or a third pair's road) cites nothing new; the reason text is unchanged. Causes stay ascending and unique.
- **L-R16 (harbour glyph).** `site_glyph_offset` gives a kind-10 site (-7, +7) from its cell (the quay), was (0, 0). `draw_markers` and every reader of the offset (the viewer's model records `offset_x`/`offset_y`, its hit test in `layer_map_view.cpp`) follow; the CLI's `render --markers` draws there. The viewer has no offset table of its own, but its headless check M25 (`gdext/src/viewer/viewer_check.cpp`, around line 6656) expects the harbour entry's offset (0, 0) and must expect (-7, +7). Note: a temple is also drawn at (-7, +7) from its town; a harbour's quay lies within `port_radius` + 1 cells of its town, so a harbour and a temple of one town can overlap.
- **Audit A1.** `ConflictSubsystem::gate_floored` deleted (declaration and definition); the floor lives in the battle, siege and sack code only.
- **Audit A2.** `RLog::value` (`road_checks.cpp`) returns 0 for a value the catalogue has but the event lacks when `value_omitted_when_zero(kind, name)` holds (`landing`, `gate` on 22, 71, 85); -1 otherwise as before. R11 now also requires a battle whose `landing` row is omitted to cite no voyage or sea route.
