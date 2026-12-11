# P6-02 Roads, passes and the sea

Status: **r3, 2026-12-11, as built.** With Paul's answers to Q-P6-02-1 to 4, the lead rulings L-R1 to L-R16, R-H1 and R-H2 (26), the calibrated values (10.3, 17.4) and the target restatements Paul confirmed on 2026-12-10 (17.1). A history stage of phase P6 (`p6-00-derivation-polish-overview.md` 3.1, 5); the last stage that changes history bytes (overview 5.2, R1). Baseline: generator **0.43.0** (P6-01: templates and audit fixes, history rows identical to 0.42.0), schema 20, history report v22, 141 event kinds, 158 streams, nineteen `world-hashes.sh` cases. This stage is generator **0.44.0**, schema **21** (no DDL change), history report **v23**, 148 event kinds, 161 streams.

Design read: 4 ("History opens the mountains", "Borders are recorded"), 5 ("Mountains, passes and roads in history", alliances and trade, "Balance between the races"), 12 (peoples alone on a land mass, decided), 13. Specs read: P6-00 (whole), P5-04 3 to 7 (trade rows, warmth, the trade factor, mines and the site seam), P3-05 and P3-06 where they define open borders, expansion reach and fronts, P1-01 9.1 (`pass`), P1-06 3 and RG6, RG12 (`region.landmass`, `coast_cells`, `region_border`), `schema.md` at 20, FA-04 (structure), FA-05 9 and 17.1 (standing targets). Code read: `peoples_geo.cpp` (`border_cost`, `PeoplesGeo::neighbours`, `hops`, `near_sea`), `peoples.cpp` (`outward_target`, `shares`, `grow_years`), `conflict.cpp` (`reach_from`, `front_of`, `defence_at`, `graph_`), `relations.cpp` (meeting by open hops and by word), `engine.cpp` (`GeoView`), `stages/history.cpp` (subsystem order). Records of what was built: `docs/reviews/p6-02-impl-notes.md`, `-integration-notes.md`, `-calibration.md`, `-tests-notes.md`, `-roads-passes-sea-audit.md`, `-roads-passes-sea-world-critic.md`, `-viewer-notes.md`.

Paul's decisions binding here (2026-12-09): **Q-P6-00-1** roads are built in history; dwarves build roads for their trade with friendly or neutral neighbours; roads, paths and sea routes enrich the peoples at both ends while they trade. **Q-P6-00-2** a realm with a harbour reaches coasts within a sailing range for meeting, trade, colonies and war, as land reach does; no sea battles, no fleets, no naval events beyond harbour, voyage and landfall. **Q-P6-00-6** Paul takes a short look at reports and maps after this stage. **Q-P6-02-1** built crossings (cuts, improved passes, bridges) do not decay. **Q-P6-02-2** roads carry armies as they carry trade; a people whose homes are in the ground keeps a defender's advantage against an attack that reaches it over a built way, "tough but not impossible" (the gate, 9.7). **Q-P6-02-3** sea lanes run both ways. **Q-P6-02-4** only trade over a built route (a road or a sea route) enriches.

## 0. Contents

Part 1 rules (1 to 8), Part 1b effects (9), Part 2 data and catalogue (10, 11), Part 3 schema and checks (13; there is no section 12), Part 4 report and viewers (14), Part 5 targets and tests (15 to 21), Part 6 carried items, readings and questions (22 to 26), and what is open after this stage (27).

# Part 1. Rules

## 1. Purpose

Until now the map of reach was fixed at awakening: a border is open when a walker crosses it or a natural pass lies on it, and closed otherwise; the sea is a wall. This stage lets realms change that map. A realm builds a **road** between its towns and a trading partner's, improving the passes, bridging the rivers and cutting through the steep borders on its way; a road joins its two ends as neighbours. A coastal realm builds a **harbour**, sends **voyages** to the coasts of other land masses in sailing range, and through them meets, trades with, settles beside (**landfall**) and fights the peoples across the water. Trade that runs over a road or a **sea route** enriches both end towns: they hold more people. Dwarves, the keenest road builders, open their upland holds to their neighbours. History records the building at the level of regions, settlements, passes and harbours; P6-03 draws the polylines.

## 2. Terms

- N the map size; a cell (x, y) has index i = y × N + x. Layers read: `region` (u16), `water` (0 land, 1 river, 2 lake, 3 ocean). Distances in cells are Chebyshev (max(|dx|, |dy|)).
- **Landmass** L(R) = `region.landmass` (P1-06 RG6: the 8-connected land component). A realm's **home landmass** H(c) = L of its capital's region at the step, or, for a realm with no capital, L of its first settlement's region. A landmass is **peopled** at a step when a living visible realm holds a region on it.
- **Coastal region**: `region.coast_cells` ≥ `coast_min_cells`, not an islet (`GeoView::Region::islet`).
- **Border classes** of a `region_border` row b: **walk** (`walk_pairs` > 0), **pass** (`walk_pairs` = 0 and `pass_id` > 0), **closed** (`walk_pairs` = 0 and `pass_id` = 0). **River**: P3-05's large-river test (`river_pairs` × 16 × 1000 ≥ `river_border_share_permille` × `length_m`, with `length_m` > 0).
- **Built borders** B: the set of borders some road has built (6.4). B only grows: a built border stays built after its road is abandoned (Q-P6-02-1, decided).
- **Base graph**: the open graph as P3-05 4.4 builds it at load (walk and pass borders with `border_cost`, closed borders absent; no B, no road, route or lane). It never changes; peoples keeps it beside the open graph (`PeoplesGeo::base_graph()`, 3.3). Conflict copies it at prepare and reads it only for the gate (9.7).
- **Open graph**: the graph of `PeoplesGeo::neighbours` (P3-05 4.4) that peoples, conflict, alliances, relations' open meeting and figures read. This stage rebuilds it (5).
- **Physical graph**: `GeoView`'s every-border graph (monsters' range, relations' meeting by word and contact, the pantheon's `regions_by_hops`, the orders' neighbour scans). **Unchanged** by this stage: a road builds no border that the physical graph lacks, and a lane is not a border.
- **Alive, visible, free** (P5-04 6.2): alive and visible (`ConflictSubsystem::alive_visible`) and not lying low.
- d(x, y) = `ConflictSubsystem::disposition_of(x, y)`; band(x, y) = `DispositionView::band(r_x, r_y)` when the races differ, 2 when they are the same; met(x, y) = `DispositionView::met(r_x, r_y)` or the same race.
- **Warmth** wr(x, y) = clamp((d − `road_min_disposition`) × 1000 div (`road_full_disposition` − `road_min_disposition`), 0, 1000).
- **Lately at war** (x, y): at war, or `last_peace` year > Y − `road_after_war_years` (P5-04 6.2's form).
- **Trading** (x, y): an open `trade` relation (P5-04 6.8), read live.
- `D(stream; a, b, k)`, `chance_pm`, `div`, `clamp` as P5-04 3. Y the step's year (a quiet step's start), L the step's length.
- **Route**: a road of motive 1 or 2 (6.1) or a sea route (7.4); the kinds that carry trade and enrich.
- **Hewn**: a builder whose race has `gate_defense_permille` > 0 (10.2; dwarves in the shipped data). It chooses the words of a road sentence only (11.2).

## 3. Place in the step

### 3.1 Run order

`EngineConfig::subsystems` is: peoples, **roads**, conflict, renaming, monsters, relations, alliances, vassalage, figures, pantheon, guilds, orders, artifacts. `steps()` = T2, T6 (in E − 1 only), Q4. Not a tension source.

Why after peoples: the landfall test (7.3) sees the step's foundings live. Why before conflict: the overview places it before conflict's reach test, so a graph changed in a pass is read by conflict and every later subsystem in the same step, and by peoples from the next step. It reads the trade rows, dispositions and alliances as the previous step left them (alliances and relations run later); that one-step lag is harmless (a trade opened in year Y is built on from Y's next step).

**Waiting for conflict** (L-R7, reading I-12). The roads read conflict's state (dispositions, lying low, wars), and conflict prepares in its own first step. So a roads pass runs only once `ConflictSubsystem::prepared()` holds: the roads make no pass, write nothing and draw nothing in the first step of history, and no road is built in it.

### 3.2 Steps of a pass

| Step | In this order |
| --- | --- |
| T2, Q4 | 1 harbour closings (7.5); 2 route and road endings (8); 3 landfalls (7.3); 4 working state and enrichment (9); 5 harbour openings (7.1); 6 voyages (7.2); 7 trade roads and sea routes (6.2, 7.4); 8 opening roads (6.3); 9 realm roads (6.5); 10 pass roads (6.6); 11 graph rebuild (5.2) |
| T6 of E − 1 | 1, 2, 4, 11 (no draw, no building) |

Every loop runs over ids copied before it: civilizations ascending, open harbours by site id, open roads and routes by opening event id, pairs (x, y) ascending with x < y unless stated. Civilizations and settlements founded in the step are invisible (P3-04 6.2), except to the landfall test, which reads settlement rows only.

### 3.3 Seams

| Seam | Owner | Used by | Meaning |
| --- | --- | --- | --- |
| `PeoplesSubsystem::replace_graph(std::vector<std::vector<PeoplesNeighbour>>)` | peoples | roads 5.2 | swaps the open graph, clears the `hops` cache, increments `graph_version()` |
| `PeoplesGeo::graph_version()`, `open_graph()` | peoples | conflict, roads 5.2 | conflict recopies `graph_` at the start of any pass whose version differs from its copy's; the rebuild compares with `open_graph()` |
| `RoadsView::enrich_permille(settlement)`, `enrich_cause(settlement)` | roads | peoples 9.2, 9.3 | e(s) and the opening event of the oldest working route at s, as the last roads pass left them |
| `RoadsView::edge(u, v)` | roads | conflict 9.4 | `Edge{kind, event}` of the open-graph edge (u, v): kind 0 border, 1 road, 2 sea route, 3 lane; event as 5.3 |
| `RoadsView::landing_defense()` | roads | conflict 9.4 | the tuning value |
| `RoadsView::gate_floor()` | roads | conflict 9.7 | `gate_floor_permille` |
| `PeoplesGeo::base_graph()` | peoples | conflict 9.7 | the base graph (2), unchanged by `replace_graph` |
| `RoadsView::crossing_voyage(R_a, R_b)` | roads | relations 9.5 | the voyage cause of a meeting across water, 0 none |
| `ConflictSubsystem::prepared()` | conflict | roads 3.1 | conflict has run its first step |
| `MonstersSubsystem::next_site_id`, `open_site`, `end_site_seam` | monsters | roads 7 | as P5-04 7.16, kind 10 |
| `RelationsSubsystem::credit` | relations | roads 6.7, 7.4 | as P5-03a 3.5 |
| `HistoryInputs::passes` | the stage | roads 6.4, 6.6 | the `pass` rows, copied from the pipeline context, or read from table `pass` on resume (reading I-1) |

Pure functions in the library, called by the subsystem and by the tests alike (`worldgen/history/roads.hpp`, `conflict.hpp`): `road_search(...)` (6.4; returns `RoadSearch{optional<RoadPath> path; string_view refused}`, the search run with the limits lifted and then classified in the order zero, borders, cost, cuts, or `none` when no target is reached; the subsystem refuses on a non-empty `refused`), `harbour_quay(n, water, cell, port_radius)` (7.1; −1 for no quay), `lane_list(...)` (7.1), `merge_open_graph(region_count, edges)` (5.2; edges `OpenEdge{u, v, cost, kind, event}`), `road_opener(motive, telling, hewn)` (11.2), and the gate's `gate_battle_permille`, `gate_siege_permille`, `gate_sack_permille` and `gate_value_of` (9.7). The floor of 9.7 lives in those gate functions only.

Wiring in `stages/history.cpp`: `RoadsSubsystem roads(peoples, content)`; `roads.set_conflict(&conflict)`, `set_relations(&relations)`, `set_sites(&monsters)`; `peoples.set_roads(&roads)`, `conflict.set_roads(&roads)`, `relations.set_roads(&roads)`, and alliances reads the log for 9.8. With no roads view set, every reader behaves exactly as at 0.43.0 (I0, 16 item 9).

## 4. What a road changes: the reach model before and after

### 4.1 Before (0.43.0)

The open graph holds an edge per `region_border` row of class walk (cost 1) or pass (cost `pass_cost` 3), plus `river_cost` (2) on a river border; closed borders have no edge. Lists sorted by region, built once.

| Reader | Function | Reads |
| --- | --- | --- |
| Peoples: expansion | `outward_target` (P3-05 9.3) | open neighbours of held regions (cost), `hops` from the capital ≤ `reach_base` + expansion × `reach_per_expansion` div 1000 (dwarves: 1) |
| Peoples: plague, abandonment, migration | `neighbours`, `hops` (P3-05 11, P5-03 11.1) | open neighbours, hops |
| Conflict: claims, fronts, battles, deterrence, `reaches` | `reach_from(graph_, presence, march_hops / enmity_hops)`, `front_of`, `defence_at` (P3-06 5.1, 6.3) | the copy `graph_` (cost, then previous region); the border row of (from, region) for the pass and river terms |
| Relations: meeting | P5-03 6.2.4, P5-03a 4.2 | `PeoplesView::hops` ≤ `meet_hops` (open); else the physical graph ≤ `meet_sealed_hops` for `meet_sealed_years` (by word) |
| Alliances: ally and trade reach | P5-04 6.2 | BFS on `PeoplesGeo::neighbours`, ≤ `ally_hops`, `trade_hops` |
| Vassalage, alliances' calls | `ConflictSubsystem::reaches` | conflict's fronts |
| Figures: exile host | P5-06 | BFS on `neighbours` ≤ `exile_hops` |
| Guilds, orders, faiths | links (trade, alliance, vassal, faith), the physical graph for seat placement and sanctums | no open-graph read |
| Monsters | `hops_from` (physical) | the physical graph |

### 4.2 After (0.44.0)

The open graph is rebuilt by 5.2 from: borders (with B), open roads, open sea routes and lanes. Every reader of 4.1 keeps its code and reads the new graph; what each sees:

| Change | Open-graph effect | Peoples | Conflict | Relations, alliances, vassalage, figures |
| --- | --- | --- | --- | --- |
| Improved pass (a pass border in B) | cost `pass_cost` (+ river) → `road_cost` | cheaper expansion across it | cheaper march; the pass defence term stays (the border row is unchanged; P-R5) | no change in hops |
| Bridge (a river border in B) | cost − `river_cost` → `road_cost` | cheaper | cheaper; the river defence term stays | none |
| Cut (a closed border in B) | a new edge, cost `road_cost` | a new neighbour: dwarves expand out of a sealed basin | a new front; a gate battle when it is the only way in (9.7) | one fewer hop or a new reach |
| Road (open, any motive) | an edge between its first and last region, cost `road_cost` | its far end is one hop from its near end (expansion reach from a capital, plague, migration) | its ends are one border apart: fronts and battles along the road (Q-P6-02-2); a defender with a gate defence holds its gates (9.7) | trade reach, ally reach, meeting, exile within one hop |
| Sea route (open) | an edge between its two harbour regions, cost `sea_cost` | as a road | as a lane | as a road |
| Lane (open harbour, voyaged landmass) | an edge between the harbour's region and each coastal region of that landmass in range, cost `sea_cost` | overseas colonies (7.3), migration by sea | war across water, landing battles (9.4) | meeting, trade, alliances, calls across water |

A lane may be cheaper than a pass plus a river border; every reader takes the cheaper, as the cost rule says (reading I-3). The physical graph, and so meeting by word, contact, monsters' range and sanctums, does not change.

## 5. The open graph

### 5.1 Edges

Each edge is (u, v, cost, kind, event) with u ≠ v:

1. **Border** for each `region_border` row (a, b) with b ∈ B: cost `road_cost`, event the event that first put it in B (the 143 for a pass, else the 142). Not in B: walk or pass as P3-05 `border_cost`; closed: no edge. Event 0.
2. **Road** for each open `road` relation (6.4) whose first and last regions differ: cost `road_cost`, event its 142.
3. **Sea route** for each open `sea_route` relation (7.4): between its two harbours' regions when they differ, cost `sea_cost`, event its 147.
4. **Lane** for each open harbour h of founder c and each region C of its lane list (7.2) with L(C) ≠ L(R_h) and a voyage of c to L(C) recorded: cost `sea_cost`, event that voyage (the 145).

### 5.2 Rebuild (step 11 of every pass)

Collect every edge of 5.1 in both directions (`merge_open_graph`). For each ordered pair (u, v) keep one edge: the smallest (cost, kind, event), kind order border 0 < road 1 < sea route 2 < lane 3. So `edge(u, v)` and `edge(v, u)` agree. Each list sorted by v ascending. `replace_graph` with it when it differs from `open_graph()` (compare lists by value; unchanged lists do not bump the version). The edge table (kind and event per pair) is kept by the roads subsystem for `RoadsView::edge`.

### 5.3 Who cites an edge

`edge(u, v).event` > 0 for a built border, road, sea route or lane. Conflict's battles cite it (9.4); peoples' landfalls cite their voyage (7.3).

## 6. Roads

### 6.1 Motives

| Code | Motive | Who | Ends | Cause | Enriches |
| --- | --- | --- | --- | --- | --- |
| 1 | `trade` | the keener of two trading realms | a town of each | the pair's `trade_opened` (72) | yes, while working |
| 2 | `opening` | a realm seeking trade with a met realm out of trade reach | a town of each | the pair's `peoples_met` (57); the younger realm's `civ_founded` when the races are the same | yes, while working |
| 3 | `realm` | a realm joining its capital to a far town of its own | its capital and that town | the larger of the town's `founding_event` and its region's `owner_event` | no |
| 4 | `pass` | a realm holding both sides of a pass | a town on each side | the larger of the two regions' `owner_event` | no |

The **keener** of x and y: the larger `road_permille` of their races, then the smaller id. The **builder** writes the road; the **partner** is the other realm (motives 1 and 2 only).

### 6.2 Trade roads (step 7)

For each trading pair (x, y), x < y: skip unless both are alive, visible and free; d(x, y) ≥ `road_min_disposition`; band(x, y) ≥ 1; not at war; no open road of motive 1 or 2 and no open sea route between them; no road or sea route between them closed earlier in this pass (as P5-04's A9); the builder b has built no land road in this pass and has fewer than `roads_max` open roads (as builder or partner); the partner has fewer than `roads_max` open roads (it need not be free of a road this pass; reading I-11). A sea route opened in the pass does not count as a road built in it (reading I-15). Then

```
p = trade_road_permille × road_permille(r_b) div 1000 × wr(x, y) div 1000          T2
p = min(1000, p × L)                                                              Q4
```

If p > 0 and `chance_pm(D(hist.roads.build; x, y, 1), p)`: try the land path (6.4) from b's towns to the partner's; if found, build it (6.4, motive 1). Else try a sea route (7.4). Else nothing (the draw is spent; the key does not repeat in the step).

### 6.3 Opening roads (step 8)

For each civilization x ascending, alive, visible, free, with `road_permille(r_x)` > 0, no road built in this pass and fewer than `roads_max` open roads; for each y ascending, y ≠ x, alive, visible, free, with fewer than `roads_max` open roads: skip unless met(x, y), d(x, y) ≥ `road_min_disposition`, band(x, y) ≥ 1, not lately at war, not trading, no open road or sea route between them, none closed earlier in this pass, and **not in trade reach**: hops(x, y) > `history.alliances.trade_hops` with hops as P5-04 6.2 (the smallest `PeoplesView::hops` between their presences; none counts as out of reach). Then

```
p = opening_permille × road_permille(r_x) div 1000 × wr(x, y) div 1000            T2; Q4 as 6.2
```

If `chance_pm(D(hist.roads.build; x, y, 2), p)`: try the land path (6.4) from x's towns to y's; if found, build it (motive 2, builder x, partner y) and go to the next x; else go on to the next y. At most one opening road per x per pass.

### 6.4 The land path and the building

**Search graph.** Nodes are regions. A region may be entered when its owner (live) is 0, the builder or the partner. Each `region_border` row (a, b) is an arc both ways with build cost w:

| Border | w | Works |
| --- | --- | --- |
| in B | `road_cost` | none |
| walk, not river | `road_cost` | none |
| walk, river | `bridge_build` | a bridge |
| pass (river or not) | `pass_build` | an improved pass |
| closed, `low_dm` ≤ `cut_max_height` | `cut_build` | a cut |
| closed, `low_dm` > `cut_max_height` | no arc | |

**Search.** S = the regions holding a standing visible settlement of the builder (for motive 3, the capital's region only); T = the regions holding one of the partner's (motive 3: the far town's region; motive 4: the far side, 6.6). Multi-source Dijkstra on the key (cost, borders, region id) over an ordered set: every s ∈ S starts at (0, 0) with predecessor 0. A node v is updated from u when (cost_u + w, borders_u + 1, u) < (cost_v, borders_v, pred_v) lexicographically; parallel border rows between two regions are offered in (v, row) adjacency order, so the first wins a tie. Nodes are settled once, in ascending (cost, borders, id); the first settled node in T ends the search, and the search also stops when the settled cost exceeds `road_max_cost` (this only cuts it short: the first target is the same). The path is read back through the predecessors. **Refused**, tested in this order, when the path has 0 borders, more than `road_max_borders` borders, a cost above `road_max_cost`, or more than `cuts_max` cuts. (S ∩ T is never empty for motives 1 and 2 only when the two realms hold towns in one region; such a path has 0 borders and is refused: they need no road.) A road is also refused when a `road` relation with the same key (from, to) is already open (reading I-14).

**Ends.** The from town: the builder's standing visible settlement in the path's first region with the largest population, then the smaller id (motive 3: the capital). The to town: the same for the partner in the last region (motive 3: the far town; motive 4: 6.6).

**Budget in Q4.** The builder is the charged civilization. `quiet_events_left(builder)` > 0 is tested before the draw (else the candidate waits). After a successful draw the build needs budget for every event it writes (its 143s and the 142); when the budget is short the build is skipped (reading I-13).

**Writes, in this order** (charged civilization the builder):

1. For each pass border on the path not in B, in path order: append **`pass_improved`** (143; region: the region holding the pass's col cell (`pass.col_x`, `col_y`) when it is one of the border's two, else the smaller; settlement 0; participants the builder `builder`, the two regions ascending as `region`; values `pass` = the border's `pass_id`, `capped` = that pass row's `capped`, `telling` = (pass id + Y) mod 3; cause the motive's cause). A border with a `pass_id` and no `pass` row does not occur in a generated world; a synthetic input with one writes `capped` 0 and the smaller region, and its world fails R5.
2. Append **`road_built`** (142; region the from town's region, settlement the from town; participants `builder`, `partner` (motives 1 and 2), `from`, `to`, and the path's regions in path order as `region`; values `motive`, `borders`, `bridges`, `passes`, `cuts` (works on borders not already in B), `works` = 3 if cuts > 0, else 2 if passes > 0, else 1 if bridges > 0, else 0, `telling` = (from id + Y) mod 3, `opener` = `road_opener(motive, telling, hewn(builder))` (11.2); causes the motive's cause and the step's 143s of item 1, ascending).
3. Add every border of the path to B (its event: the 143 for a pass border, else the 142).
4. Open relation **`road`** (a = from, b = to, both type 4; asymmetric) with the 142.
5. Record the road: opening event, motive, builder, partner, from, to, path, idle clock (9.1; for motive 2, idle from the 142 itself until trade opens).
6. Motives 1 and 2: `credit(r_builder, r_partner, road_memory, the 142)`.

### 6.5 Realm roads (step 9)

For each civilization c ascending, alive, visible, free, with `road_permille(r_c)` > 0, a capital, no road built in this pass, fewer than `roads_max` open roads and fewer than `realm_roads_max` open roads of motive 3: the far town u = c's standing visible settlement other than the capital, not the `to` of an open road of c, with the largest open-graph hop distance from the capital's region (unreachable counts above every number), then the larger population, then the smaller id; skip unless that distance is above `realm_road_hops` or unreachable. p = `realm_road_permille` × `road_permille(r_c)` div 1000 (Q4 as 6.2); `chance_pm(D(hist.roads.build; c, u, 3), p)`: the land path (6.4, partner none, entering only regions owned by c or nobody) from the capital's region to u's region; if found, build it (motive 3).

### 6.6 Pass roads (step 10)

For each civilization c ascending, alive, visible, free, with `road_permille(r_c)` > 0, no road built in this pass and fewer than `roads_max` open roads: the first `region_border` row (a, b) in (a, b) order of class pass, not in B, with both a and b owned by c and each holding a standing visible settlement of c. p = `pass_road_permille` × `road_permille(r_c)` div 1000 (Q4 as 6.2); `chance_pm(D(hist.roads.build; c, pass_id, 4), p)`: the path is exactly [a, b] (no search; w = `pass_build` ≤ `road_max_cost` is a data check), from town the largest in a, to town the largest in b; build it (motive 4; one 143 and one 142).

### 6.7 Limits

At most one land road built per realm per pass, as builder (a partner may take part in several; a sea route does not count). Open roads per realm (builder or partner) < `roads_max` before a build. One open route (motive 1 or 2 road, or sea route) per pair of realms. A pair whose road or sea route closed in the pass builds none in it.

## 7. Harbours, voyages, landfalls, sea routes

### 7.1 Harbours (step 5)

**Harbour town.** A settlement t of c that passes every test of this filter, in this order (R-H1, L-R14):

1. standing and visible, of kind ≥ `harbour_kind_min` (P3-05 codes: 2 village);
2. `PeoplesGeo::near_sea(t)` (within `port_radius` of an ocean cell);
3. never had a harbour (one harbour per settlement ever, so harbour names are unique);
4. its region R_t is held by c (`owner` = c), so every closing event of 7.5 is later than the opening;
5. old enough: Y − founded_year(t) ≥ `harbour_min_years`.

The filter draws nothing. Its **quay** q(t): among land cells (`water` 0) with an ocean cell among their 8 neighbours, within Chebyshev distance `port_radius` + 1 of t's cell, the one of smallest (distance, cell index). No quay: not a harbour town.

**Lane list** Λ(q) (computed once per quay and cached; geography is static): a breadth-first search over ocean cells, 8-connected, unit steps. Sources: the ocean cells 8-adjacent to q, at distance 1. A cell is expanded while its distance is below `sail_cells`. For every reached ocean cell o (distance δ) and every 8-neighbour cell of o whose `region` value C is not 0: reach(C) = min(reach(C), δ). Λ(q) = the coastal regions C ≠ R(q) with a reach, as (C, reach(C)) ascending C. Islets are not coastal regions (2), so an islet is never in a lane list.

**Openings.** For each civilization c ascending, alive, visible, free, with `sea_permille(r_c)` > 0 and fewer than `harbours_max` open harbours: t = c's harbour town with the largest population, then the smaller id, **among those whose quay gives a motive** of the table below (R-H2); none: skip. The motive is the first that holds:

| Code | Motive | Holds when | Factor | Cause |
| --- | --- | --- | --- | --- |
| 1 | `alone` | no other realm alive and visible holds a region on H(c), and Λ(q(t)) holds a region C with L(C) ≠ L(R_t) | `harbour_alone_permille` | t's `founding_event` or R_t's `owner_event`, the larger |
| 2 | `trade` | c trades with some y that has an open harbour h_y whose region is in Λ(q(t)), with no open road or sea route between c and y | `harbour_trade_permille` | the smallest-id such pair's `trade_opened` |
| 3 | `sea` | Λ(q(t)) holds a region of another landmass | 1000 | as motive 1 |

`p = min(1000, harbour_permille × sea_permille(r_c) div 1000 × factor div 1000)` (Q4: min(1000, p × L)); in Q4 `quiet_events_left(c)` > 0 first. If `chance_pm(D(hist.roads.harbour; c, t, 0), p)`: id = `next_site_id()`; append **`harbour_built`** (144; region R_t, settlement t; participants c `civilization`, t `settlement`, id `site`; values `motive`, `telling` = (id + Y) mod 3; cause as the table); `open_site` (kind **10**; name `harbour_forms[(id − 1) mod n]` with `{settlement}` as P5-04 6.12's mine names, `The ` lowered when not at the start; region R_t; cell q(t); settlement t; `founder_civ` c; `monster` 0; origin Y and the 144). Record the harbour with Λ(q(t)) and the flag "opened in this pass".

Since a harbour town is at least `harbour_min_years` old, so is the town of every voyage (7.2).

### 7.2 Voyages (step 6)

For each open harbour h ascending by site id, founder c alive: the **candidate landmasses** are {L(C) : C ∈ Λ(h), L(C) ≠ L(R_h)} without the landmasses c has voyaged to, ordered by (min reach(C) over C ∈ Λ(h) on that landmass, landmass label).

- A harbour opened in this pass voyages, with no draw, to the first `voyages_first` candidates in order.
- Any other harbour voyages to at most its first candidate, if `chance_pm(D(hist.roads.voyage; h, L, 0), p)` with p = `voyage_permille` × `sea_permille(r_c)` div 1000 (Q4 as 6.2).

Each voyage (in Q4 after `quiet_events_left(c)` > 0): C* = the region of Λ(h) on L of smallest (reach, id); append **`voyage`** (145; region C*, settlement 0; participants c `civilization`, h `site`, h's town `settlement`, and as `met` the realms other than c, alive and visible, that hold a region on L, ascending, at most 4; values `landmass` L, `distance` reach(C*), `peopled` 1 when `met` is not empty else 0, `telling` = (h + Y) mod 3; cause h's 144). Record voyaged(c, L) = the 145. Lanes to L open at the rebuild (5.2).

### 7.3 Landfalls (step 3)

For each settlement s with id above the landfall cursor, ascending (then the cursor = the last settlement id): c = `founder_civ`(s), L = L(R_s). A **landfall** when c is alive, L ≠ H(c), voyaged(c, L) exists, and no settlement with `founder_civ` c other than s has ever stood on L. The test (L and the voyage it follows) is made once, when s is scanned; later changes in the step do not reopen it (reading I-4). Then (no draw; in Q4 it needs `quiet_events_left(c)`, else the settlement is kept on a waiting list for the next pass): append **`landfall`** (146; region R_s, settlement s; participants c `civilization`, s `settlement`, the site of voyaged(c, L) as `site`; values `landmass` L, `peopled` 1 when another realm alive and visible held a region on L at the step, `telling` = (s + Y) mod 3; causes s's `founding_event` and voyaged(c, L), ascending). A landfall from the waiting list is written in a later year than its settlement's founding (R8, L-R9).

A settlement of c on L with no voyage (land won across water by a cession, a refuge settled after flight) writes no landfall.

### 7.4 Sea routes (step 7, the sea branch of 6.2)

For a trading pair whose draw of 6.2 succeeded and whose land path failed: the from harbour h_b = the builder's open harbour of smallest site id whose Λ holds the region of an open harbour of the partner; h_p = that partner harbour of smallest site id; none: nothing. Append **`sea_route_opened`** (147; region R(h_b), settlement h_b's town; participants `builder`, `partner`, `from` = h_b's town, `to` = h_p's town, and the two harbours as `site` (from first); values `distance` = reach(R(h_p)) in Λ(h_b), `telling` = (h_b + Y) mod 3; causes the pair's `trade_opened` and both 144s, ascending); open relation **`sea_route`** (a = h_b, b = h_p, both type 9); record it as a route; `credit(r_b, r_p, road_memory, the 147)`.

### 7.5 Harbour closings (step 1; no event, no draw)

As P5-04 6.12's mines, open harbours ascending: ending **5** (the founder ended; its `ending_event`), else **4** (t not standing: its `ruin_event`; t's owner not c: the event that last changed t's owner; R_t's owner not c: R_t's `owner_event`). `end_site_seam(site, that event's year, that event, ending)`. Its lanes close at the rebuild. A closing whose event is 0 or older than the harbour's 144 stops generation with an error; it cannot occur while every owner change goes through `State::set_region_owner` with its event (7.1 test 4).

## 8. Endings of roads and sea routes (step 2)

For each open road and sea route, ascending by opening event id, the first reason that holds:

| `reason` | When | Breaking event |
| --- | --- | --- |
| 2 `ended` | the builder or the partner has ended | its `ending_event` (the builder's first) |
| 0 `ruined` | an end town is not standing; for a sea route, an end harbour has ended | its `ruin_event`; the harbour's `ending_event` |
| 1 `lost` | an end town is not owned by its realm (from: the builder; to: the partner, or the builder for motives 3 and 4) | the event that last changed its owner |
| 3 `idle` | a route (motive 1, 2, sea) that has not worked (9.1) for `idle_years` | the event that began the idle spell |

Append **`road_abandoned`** (148; region and settlement the from town's; participants `builder`, `partner` (when the road had one), `from`, `to`; values `reason`, `way` (1 road, 2 sea route), `years` = Y − its opening year, `telling` = (from + Y) mod 3; causes the opening event and the breaking event, ascending, the breaking event only when it differs and is below the new id); close the relation with it; drop the record. The charged civilization is the builder, whether or not it is alive, since the engine charges the first civilization participant and `builder` is role 1 (L-R7, reading I-7). In Q4 without the builder's budget the ending waits (the route has stopped working already, 9.1). Built borders stay in B.

# Part 1b. Effects

## 9. Working routes, enrichment and the readers

### 9.1 Working (step 4)

A route r between x and y **works** at the pass when: x and y are trading; not at war with each other; no region of its path (a road) is owned by a realm at war with x or y (the "lost pass"); both end towns stand and are held by x and y; for a sea route both harbours are open. When a route stops working its idle clock starts: (Y, the breaking event: the `trade_broken`, the `war_declared` of the open war between them, the `owner_event` of the path region held by the enemy, or, for a motive 2 road not yet trading, its own 142). When it works again the clock clears.

### 9.2 Enrichment (peoples; amends P3-05 9.1)

W(s) = the number of working routes with s as an end town. e(s) = min(`rich_max_permille`, `rich_permille` × W(s)). `PeoplesSubsystem::shares` multiplies each standing settlement's share by (1000 + e(s)) div 1000 (floor), after its P3-05 computation and before any reader takes it, as last left by the roads pass. So an enriched town grows toward a larger target, and when its route stops working it drains back at `decline_permille` (P3-05 9.1), with no event. The kind cap (`cap_of`) is unchanged; the ladder promotes the town as its people grow.

### 9.3 What enrichment shows in the chronicle (amends P3-05 kinds 7, 8, 9)

A `became_village`, `became_town` or `became_city` of a settlement with e(s) > 0 adds the cause `enrich_cause(s)`: the opening event (142 or 147) of its oldest working route (smallest event id). The templates of 7, 8 and 9 gain the opener `{@causes:road_built=trade on its road,sea_route_opened=trade by sea|With |, }` (11.2). Since peoples reads e(s) as the last roads pass left it, a promotion may cite a route that the same year's roads pass then abandons; R12 counts that route as in force (13.2). The report counts these promotions (`promotions_by_trade`) and prints each route's growth in `[roads]` (14.1).

### 9.4 Conflict (amends P3-06 6.3, 7.3; P5-04 7.7; P5-06)

- `graph_` is recopied when `graph_version()` changed (3.3).
- `defence_at`: for a front entry whose step (from, region) has `edge(from, region).kind` 2 or 3 (a sea route or a lane): `terms.landing` = true, which adds `landing_defense` to the defence; the border row is not read for it (no row exists unless the two regions also share a border, in which case the merged edge is the border's and no landing occurs). The border row, with its pass and river terms, is read for an edge of kind 0, built or not (P-R5).
- Each battle of kinds 22, 23, 71 and 85 whose front entry's edge has an event > 0 adds that event to its causes (causes re-sorted ascending and de-duplicated). Kinds 22, 71 and 85 carry the value **`landing`**: 1 when the edge kind is 2 or 3. The value is written only when it is 1 (L-R8); a missing row reads as 0 everywhere. A siege that follows a landing battle costs nothing more: the cost of war across water is the landing term and the march cost (`sea_cost`).
- The gate (9.7) adds the value **`gate`** to the same kinds and a defence for peoples whose homes are in the ground.
- Nothing else changes: a claim, a declaration, the end decision and the strain read reach through the graph.

### 9.5 Relations (amends P5-03 6.2.4)

A `peoples_met` found by the open-hops branch (not by word) whose two key regions lie on different landmasses adds the cause `crossing_voyage(R_a, R_b)`: the smallest-id 145 whose harbour's landmass and `landmass` are the two landmasses (either way round); else the smallest-id 145 whose `landmass` is either; 0 adds nothing.

A route's `credit` (6.4 item 6, 7.4) may later be cited by a `disposition_turned`, so a 142 or a 147 may be a cause of a warming turn (P5-03a 12a admits both kinds).

### 9.6 Unchanged

The engine, renaming, monsters, vassalage, figures, pantheon, guilds, orders and artifacts change no code: they read reach through the functions of 4.1 or not at all. Alliances changes one rule, the cause of 9.8. The evil-gods drift (overview item 4) has no rule here; P6-01's trace sends none. Calibration lowered `history.conflict.border_friction` from 520 to 440 (17.4); no conflict rule changed for it.

### 9.7 The gate (Q-P6-02-2; amends P3-06 6.3 and 7.3 to 7.7 (battle, siege, sack); P5-06 7.6; FA-04a 1.3, 1.4)

Paul: roads carry armies, but a people whose homes are in the ground keeps an advantage, so that taking it over a road is "tough but not impossible". No draw, no stream, no new event.

**G(r)** = the race field `gate_defense_permille` (10.2) of race r; dwarves 350, every other race 0.

**Approach over a built way.** In `battle` (P3-06 7.3), with x the side that strikes, y the side whose presence the target region is, e the target front entry and h = `front_hops(x, y)`, the battle is **over a built way** when all of these hold:

1. e.from ≠ e.region (not a shared region);
2. the final step is built: `edge(e.from, e.region).kind` is 1 (a road link), or it is 0 with event > 0 and its `region_border` row is of class closed (a cut). An improved pass or a bridge is not a built approach: the pass and the river border were open edges of the base graph, and each keeps its own defence term (P-R5);
3. e.region is unreachable from x's presence in the base graph within h borders: `reach_from(base_graph, presence(x), h).cost[e.region − 1]` = −1. So the front exists only because of a built way.

Conditions 2 and 3 are tested in that order, and 3 only when 2 holds (one extra `reach_from` per such battle). Condition 2 excludes a landing (edge kinds 2 and 3) and a battle at a pass (a road link and a cut have no pass row), so a battle over a built way is of kind 22, 71 or 85, never 23, and never has `landing` 1.

**Gate battle**: over a built way and G(r_y) > 0, r_y the race of the principal y (allies of either side do not change it).

**The battle term.** In a gate battle `defence_at` gives def_g = def + G(r_y), where def is P3-06 6.3's defence of the entry (with home defence; `landing` is 0 here). Every win chance of the battle uses the floored chance (`gate_battle_permille`)

```
p_g = led_battle_permille_of(attack, defend, def_g, m_x, m_y)     (FA-04a 1.3)
p_0 = led_battle_permille_of(attack, defend, def,   m_x, m_y)     (the same without the gate)
F   = max(p_g, min(p_0, gate_floor_permille))
```

for the chance that decides the battle (m_x = m_x0 + t_x, m_y = m_y0 + t_y) and for each counterfactual of FA-04a 1.4 (the decisive test), each with its own m_x, m_y. The win draw `u_win` and every key are unchanged. So the gate never takes the attacker's chance below `gate_floor_permille` (200), and where the terms of 0.43.0 (terrain, pass, river, fort, general, arms, orders) already have it below the floor the gate adds nothing. Outside a gate battle F = p as at 0.43.0.

Attacker's chance at equal forces (attack = defend), m_x = 1000, G = 350, floor 200 (integer, as the formulas):

| Defender's other terms | def without gate | without the gate | gate battle |
| --- | --- | --- | --- |
| none, open ground (cover 0) | 1000 | 500 | 425 |
| none, upland (cover 500) | 1500 | 400 | **350** |
| none, cover 1000 | 2000 | 333 | 298 |
| general 900, arms 150, orders 270 (m_y = 2320), cover 0 | 1000 | 301 | 242 |
| the same, cover 500 | 1500 | 223 | 200 (floor; unfloored 188) |
| the same, cover 500, a fortress in the region | 2000 | 177 | 177 (the gate adds nothing; unfloored 154) |

The design point is the second row: a hold in its uplands, reached over a road, with no general or order on either side, falls to an equal host about one time in three (Paul's "tough but not impossible"; the target band of DW4 is 25% to 45% of gate battles won by the attacker).

**The siege** (`gate_siege_permille`). A siege that follows a gate battle won by x (`ConflictSubsystem::siege`; the siege's cause is that battle) uses the garrison g_g = garrison × (1000 + G(r_y)) div 1000, garrison as 0.43.0 (with home defence), and the floored chance

```
ps = max(siege_permille_of(left, g_g), min(siege_permille_of(left, garrison), gate_floor_permille))
```

The siege draw and key are unchanged; the last-refuge rule runs after it as before.

**The sack** (`gate_sack_permille`). When that siege fell and `fall` draws for a sack, sack_g = sack_pm × 1000 div (1000 + G(r_y)) and the chance is max(sack_g, min(sack_pm, `gate_floor_permille`)), sack_pm as 0.43.0 (with the Butcher's and the corrupted ruler's terms, capped at 1000 first). A fled refuge is always sacked, as before.

**Unchanged.** The declaration odds, deterrence, claims, the end decision, casualties (`loser_dead_of` reads forces, not def), the order and general terms and FA-04a's "decisive" rule (it reads the floored chances above). A battle that is not a gate battle, and every battle of a world with no road, behaves as at 0.43.0; with no roads view set, or with `enabled` 0, there is no built edge and so no gate (I0).

**The value `gate`** (kinds 22, 71, 85; 0 to 6; `gate_value_of`), t = (e.region + Y) mod 2. Like `landing`, it is written only when it is not 0 (L-R8); a missing row reads as 0.

| `gate` | When |
| --- | --- |
| 0 | not over a built way (no row) |
| 1 + t | a gate battle the defender y won (the gates held) |
| 3 + t | a gate battle the attacker x won (the gates were forced) |
| 5 | over a built way, G(r_y) = 0, y won |
| 6 | over a built way, G(r_y) = 0, x won |

Values 5 and 6 print nothing; they let DW4 compare gate battles with other battles over built ways from the rows alone. Causes: as 9.4, the battle cites the edge's event (the road's 142, or the 142 that cut the border).

### 9.8 Trade lost with the roads (amends P5-04 6.8; L-R15)

In the alliances pass a `trade_broken` with `reason` 2 (reach lost) adds one cause: the `road_abandoned` (148) of largest id that (a) is above the pair's **watermark** and (b) has its `builder`, or its `partner` when it has one, equal to either realm of the pair. None: no extra cause. The watermark is the engine's last event id at the most recent `trade_breaks` pass in which the pair passed both tests (disposition and reach, that is no reason held); at the trade's opening it is its `trade_opened` id. It is set in quiet steps too. The 148s are read from the log in `read_log` (the same cursor as `war_declared`), so a 148 of the step's roads pass is seen. A trade whose reason-2 break waits for quiet budget keeps its old watermark. A reach lost with no road ending that touches the pair (a conquest, or a third pair's road) cites nothing new. The reason text is unchanged; causes stay ascending and unique. No draw, no stream.

# Part 2. Data and catalogue

## 10. Streams and data

### 10.1 Streams (appended to `core/streams.hpp` after the 158th; 161 in all)

| # | Stream | a, b, k | Section |
| --- | --- | --- | --- |
| 159 | `hist.roads.build` | (x, y, 1) x < y; (x, y, 2) ordered; (c, u, 3); (c, pass id, 4) | 6.2 to 6.6 |
| 160 | `hist.roads.harbour` | (c, t, 0) | 7.1 |
| 161 | `hist.roads.voyage` | (harbour site, landmass, 0) | 7.2 |

Each (stream, year, a, b, k) is drawn at most once: one pass per step, keys distinct by motive.

### 10.2 Race fields (optional, appended after `delving_permille`; absent = 0, as `delving_permille`)

| Field | Type | Meaning | dwarf | human | elf | orc | goblin | faerie |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `road_permille` | int(0, 1000) | readiness to build roads (6) | 1000 | 600 | 300 | 300 | 150 | 50 |
| `sea_permille` | int(0, 1000) | readiness to build harbours and sail (7) | 50 | 700 | 500 | 300 | 150 | 100 |
| `gate_defense_permille` | int(0, 1000) | defence of a people whose homes are in the ground against a host that came over a built way (9.7); also makes a builder hewn (2, 11.2); last in the race record | 350 | 0 | 0 | 0 | 0 | 0 |

The spelling `defense` follows `home_defense_permille` and `landing_defense`. Read by conflict into `ConflictRace` beside `home_defense`. Calibration kept these values (17.4). The fixture roots `geo` and `geo-small` hold no race fields, so they build nothing; their race files equal the shipped ones without these three lines.

### 10.3 Tuning `history.roads` (new fixed id of kind `history`; `game/data/history/roads.toml` and both fixture roots)

All required, in this order. The column "Value" is the shipped value after calibration (17.4); "Start" is r2's starting value where calibration moved it. The code defaults have `enabled` 0 and `harbour_min_years` 0.

| Field | Type | Value | Start | Meaning |
| --- | --- | --- | --- | --- |
| `enabled` | int(0, 1) | 1 | | 0: no pass writes or draws (I0) |
| `road_cost` | int(1, 10) | 1 | | open-graph cost of a built border, road or route arc |
| `bridge_build` | int(1, 100) | 3 | | search cost of bridging a river border |
| `pass_build` | int(1, 100) | 2 | 4 | of improving a pass |
| `cut_build` | int(1, 100) | 12 | 8 | of cutting a closed border |
| `cut_max_height` | int(0, 1000000) | 12500 | | height units (4 cm, P1-07): a closed border is cut only when its `low_dm` is at most this (500 m) |
| `cuts_max` | int(0, 15) | 2 | | cuts on one road |
| `road_max_borders` | int(1, 15) | 4 | 6 | borders on one road |
| `road_max_cost` | int(1, 1000) | 24 | | search cost of one road |
| `road_min_disposition` | int(−2000, 2000) | −100 | | least disposition for motives 1 and 2 |
| `road_full_disposition` | int(−2000, 2000) | 150 | | full warmth |
| `road_after_war_years` | int(0, 100000) | 50 | | |
| `trade_road_permille` | int(0, 1000) | 20 | 30 | yearly chance of a trade road at full warmth and keenness |
| `opening_permille` | int(0, 1000) | 6 | 10 | of an opening road |
| `realm_road_permille` | int(0, 1000) | 4 | | of a realm road |
| `pass_road_permille` | int(0, 1000) | 25 | 10 | of a pass road |
| `realm_road_hops` | int(1, 16) | 3 | | a town farther than this from the capital wants a road |
| `realm_roads_max` | int(0, 16) | 2 | | open realm roads per realm |
| `roads_max` | int(0, 16) | 6 | | open roads per realm |
| `idle_years` | int(1, 100000) | 300 | | a route idle this long is abandoned |
| `road_memory` | int(0, 1000) | 20 | | `credit` at a route's opening |
| `rich_permille` | int(0, 1000) | 150 | | share gained per working route (9.2) |
| `rich_max_permille` | int(0, 1000) | 300 | | cap |
| `coast_min_cells` | int(1, 100000000) | 32 | | coastal region (2) |
| `sail_cells` | int(1, 4096) | 320 | 160 | sailing range in cells (5.12 km) |
| `sea_cost` | int(1, 100) | 3 | | open-graph cost of a lane or sea route |
| `harbour_permille` | int(0, 1000) | 120 | 8 | yearly chance of a harbour |
| `harbour_alone_permille` | int(0, 10000) | 3000 | | factor for motive 1 |
| `harbour_trade_permille` | int(0, 10000) | 3000 | 2000 | factor for motive 2 |
| `harbour_kind_min` | int(1, 5) | 2 | | least settlement kind for a harbour |
| `harbour_min_years` | int(0, 100000) | 100 | (new, L-R14) | least age of a harbour town (7.1 test 5) |
| `harbours_max` | int(0, 8) | 2 | | open harbours per realm |
| `voyages_first` | int(0, 8) | 2 | | voyages at a harbour's opening |
| `voyage_permille` | int(0, 1000) | 60 | 20 | yearly chance of a later voyage |
| `landing_defense` | int(0, 10000) | 700 | 600 | defence added at a landing (9.4) |
| `gate_floor_permille` | int(0, 500) | 200 | | the least chance, per mille, to which the gate may lower an attacker's win, siege or sack chance (9.7); Paul's "not impossible", not a calibration lever |
| `harbour_forms` | array(string(64), 1, 4) | `["{settlement} Harbour", "The Quays of {settlement}", "{settlement} Haven"]` | | harbour names |

A field out of its bounds gives the loader's form `'history.roads.<field>' is <v>; expected an integer from <lo> to <hi>`. Checks (with the history data checks; messages as P5-04 4.2's form, the check name with no `roads ` prefix): `roads_dispositions` (`road_min_disposition <a> is not below road_full_disposition <b>`); `roads_forms` (`harbour_forms[<i>] '<form>' must contain {settlement} once`); `roads_costs` (`pass_build <a> is above road_max_cost <b>`); `roads_rich` (`rich_permille <a> is above rich_max_permille <b>`). Tuning `zero` (I0): `enabled` 0.

## 11. Event kinds

### 11.1 Catalogue (appended after 141; caused 1 for every kind)

| id | key | region | settlement | roles (seq: role, type, min-max) | values (seq: key, range) |
| --- | --- | --- | --- | --- | --- |
| 142 | `road_built` | 1 | 1 | 1 `builder` civ 1-1; 2 `partner` civ 0-1; 3 `from` settlement 1-1; 4 `to` settlement 1-1; 5 `region` region 2-16 | 1 `motive` 1-4; 2 `borders` 1-15; 3 `bridges` 0-15; 4 `passes` 0-15; 5 `cuts` 0-15; 6 `works` 0-3; 7 `telling` 0-2; 8 `opener` 0-10 |
| 143 | `pass_improved` | 1 | 0 | 1 `builder` civ 1-1; 2 `region` region 2-2 | 1 `pass` 1-2^31; 2 `capped` 0-1; 3 `telling` 0-2 |
| 144 | `harbour_built` | 1 | 1 | 1 `civilization` civ 1-1; 2 `settlement` settlement 1-1; 3 `site` site 1-1 | 1 `motive` 1-3; 2 `telling` 0-2 |
| 145 | `voyage` | 1 | 0 | 1 `civilization` civ 1-1; 2 `site` site 1-1; 3 `settlement` settlement 1-1; 4 `met` civ 0-4 | 1 `landmass` 1-2^31; 2 `distance` 1-4096; 3 `peopled` 0-1; 4 `telling` 0-2 |
| 146 | `landfall` | 1 | 1 | 1 `civilization` civ 1-1; 2 `settlement` settlement 1-1; 3 `site` site 1-1 | 1 `landmass` 1-2^31; 2 `peopled` 0-1; 3 `telling` 0-2 |
| 147 | `sea_route_opened` | 1 | 1 | 1 `builder` civ 1-1; 2 `partner` civ 1-1; 3 `from` settlement 1-1; 4 `to` settlement 1-1; 5 `site` site 2-2 | 1 `distance` 1-4096; 2 `telling` 0-2 |
| 148 | `road_abandoned` | 1 | 1 | 1 `builder` civ 1-1; 2 `partner` civ 0-1; 3 `from` settlement 1-1; 4 `to` settlement 1-1 | 1 `reason` 0-3; 2 `way` 1-2; 3 `years` 0-2^31; 4 `telling` 0-2 |

Every value of 142 to 148 is always written, `opener` included (L-R12, a catalogue row as FA-03a R-g7 and FA-05's `opener` on 132). Appended to existing kinds (FA-03a R-g7; catalogue rows only): value **`landing`** (0-1) on 22 `battle` (seq 4), 71 `allied_battle` (seq 5), 85 `battle_led` (seq 5); then value **`gate`** (0-6, 9.7) on 22 (seq 5), 71 (seq 6), 85 (seq 6), so `gate` is the last value of those kinds. `landing` and `gate` are the only values of `value_omitted_when_zero`: the engine omits a zero row of them after its value-count check, `HistoryView::load` fills a missing row inside a kind's value list, or at its end, with 0, and every reader, C++ and Python, reads a missing row as 0 (L-R8). Charged civilization: the first civilization role (148: the builder, 8). **Browser** (amends P4-05 4.4): group **12 `roads`**, kinds 142 to 148; `ALL_GROUPS` 0x1FFF. Milestones (P3-07 24.5 `own`): 146 and the first 145 of each realm for its `civilization`; 142 with `cuts` > 0 or `passes` > 0 for its `builder`.

### 11.2 Templates and salience (data, `history.report`; words are taste, the structure is not)

Each is one sentence, within the 2,048-byte limit; every choice has at most 17 words; roles stand outside choice words (optional roles in the form `all`, or `with` for `{partner:with}`, which renders `, with <names>,` when the role has a participant and nothing otherwise); openers are lower case (the renderer capitalises). A two-word choice renders word 1 for value 1, word 2 otherwise; longer choices index from 0.

**The road opener** (L-R12). `opener` = `road_opener(motive, telling, hewn)`, a pure function: motive 1: `telling` when not hewn, 3 + (`telling` mod 2) when hewn; motive m in 2 to 4: 2m + 1, plus 1 when hewn (so 5 or 6, 7 or 8, 9 or 10). `telling` is still written but the 142 template reads only `opener`. The two eleven-word choices of 142, indexed by `opener`:

| `opener` | Opening clause | Verb |
| --- | --- | --- |
| 0 | `for the trade between them, ` | `built a road` |
| 1 | `as goods began to pass between them, ` | `laid a road` |
| 2 | `that its merchants might travel in safety, ` | `raised a road` |
| 3 | `for the trade between them, ` | `hewed a road of cut stone` |
| 4 | `to carry the wares of its forges to market, ` | `laid a way of fitted stone` |
| 5 | `seeking trade beyond the heights, ` | `built a road` |
| 6 | `to open its hold to the world beyond, ` | `delved a way` |
| 7 | `to bind its realm together, ` | `built a road` |
| 8 | `to join its halls beneath the mountains, ` | `cut a road of stone` |
| 9 | `to master the pass, ` | `raised a road` |
| 10 | `to hold the high pass, ` | `hewed a road of cut stone` |

| Kind | Sal. | Summary? | Template |
| --- | --- | --- | --- |
| 142 | 30 | yes | `{opener?<the eleven clauses>}{builder}{partner:with} {opener?<the eleven verbs>} from {from} to {to}{works?\|, bridging the rivers on its way\|, over the pass\|, cutting a way through the heights}.` The partner clause stands directly after the builder (L-R10), so its closing comma is always followed by a space and a verb |
| 143 | 35 | yes | `{builder} {telling?made a road over\|widened the way over\|paved the way over} the pass between {region:all}{capped?, high among the peaks\|}.` Both regions, in participant order (smaller id first), joined by " and " (L-R11) |
| 144 | 30 | yes | `{motive?\|alone on its shores, \|for its trade across the water, \|looking to the sea, }{civilization} {telling?built\|raised\|founded} {site} at {settlement}.` |
| 145 | 40 | yes | `{telling?ships\|sailors\|a fleet} of {civilization} sailed from {site} to {@region}{peopled?, and met \|, and found an empty shore}{met:all}.` |
| 146 | 55 | yes | `{telling?landing from \|coming ashore from \|crossing the sea from }{site}, {civilization} founded {settlement}{peopled? on a shore where others dwelt\|, the first of its people in those lands}.` |
| 147 | 30 | yes | `{builder} and {partner} opened a sea route between {from} and {to}{telling?, their ships plying the water\| for their trade\|}.` |
| 148 | 15 | no | `{way?the road\|the sea route} between {from} and {to} {reason?was abandoned when its town fell\|was given up when its town was lost\|fell out of use when its realm ended\|fell into disuse}.` |
| 22, 71, 85 | unchanged | unchanged | the value `landing` adds `{landing?, having crossed the sea\|}` after the victors' dead clause, before the final full stop (after any order clause; never a second "with"); then the value `gate` adds `{gate?\|, holding the gates of the hold\|, and the delved gates stood\|, forcing the gates of the hold\|, and the delved gates were broken\|\|}` (seven words, indexed from 0; 0, 5 and 6 print nothing). `landing` and `gate` are never both set (9.7), so at most one clause prints |
| 7, 8, 9 | unchanged | unchanged | the opener `{@causes:road_built=trade on its road,sea_route_opened=trade by sea\|With \|, }` (9.3) |

Samples: `To carry the wares of its forges to market, the Hold of Durn, with the Kingdom of Harl, laid a way of fitted stone from Karak Dum to Harl, cutting a way through the heights.` / `For the trade between them, the House of Finen, with the Realm of Ithieglie, built a road from Voeledell to Ellmoll.` / `The Hold of Durn made a road over the pass between the Grey Fells and the Dunwater Vale, high among the peaks.` / `Alone on its shores, the Kingdom of Esk built Esk Harbour at Esk.` / `Ships of the Kingdom of Esk sailed from Esk Harbour to the Far Strand, and met the Wood of Ilith.` / `Landing from Esk Harbour, the Kingdom of Esk founded Seahold, the first of its people in those lands.` / `With trade on its road, Harl became a city.` / for a battle with `gate` 3, the battle sentence as built followed by `, forcing the gates of the hold.` (the winner is the attacker; for 1 and 2 the winner is the hold, so each clause reads of the winner).

The `trade_broken` template (P5-04) is unchanged; its reason 2 reads "was lost with the roads between them" and, with 9.8, cites the road ending.

**No dull stream**: 148 is not a summary candidate; 142 of motives 3 and 4 are summary candidates only with `works` ≥ 2.

**Summary pins** (amends FA-05 6; L-R13; `road_pinned` in `digest.cpp`, constants beside `SUMMARY_VASSAL_PINNED` in `digest.hpp`). After P_O and P_F, the floor gains P_R, each event alone (no units), built in two parts:

1. every event of kind 146, 147, 143 (any `capped`) or 142 with `cuts` > 0, in ascending event id, each taken while fewer than `SUMMARY_ROADS_PINNED` (**8**) are taken;
2. then, in ascending event id, each realm's earliest 142 (the 142 of smallest id per `builder`; a later 142 of a builder already seen is never a candidate, even when its first was taken in part 1), skipped when already taken in part 1, added until `SUMMARY_FIRST_ROADS_PINNED` (**4**) have been added by this part.

So |P_R| ≤ 12, and `road_summary_pinned` = |P_R|. First voyages are milestones (11.1), not pins. The budget B is unchanged; the floor counts toward it.

# Part 3. Schema and checks

## 13. Schema 21 and reader checks

### 13.1 Schema 21 (hard rule 7)

- **No DDL change** (its values `landing`, `gate` and `opener` are catalogue rows, its race fields live in the data). No table or column; the empty world stays 55 pages, its bytes change (`user_version`, `meta.schema_version`), so `p0-worlds.txt` is re-recorded.
- **Codes**: `site.kind` **10 harbour** (`settlement` its town, never 0; `founder_civ` its builder; `monster` 0; x, y its quay cell; `origin_event` its 144; `ending` 0 open, 4 the founder lost the land, 5 the founder's realm fell; no new ending code). `relation.kind` **`road`** (asymmetric, a = the from settlement, b = the to settlement, both type 4; opened by a 142, closed by a 148 with `way` 1) and **`sea_route`** (asymmetric, a = the from harbour, b = the to harbour, both type 9 of kind 10; opened by a 147, closed by a 148 with `way` 2).
- **Sparse values** (L-R8): `event_value` holds a `landing` or `gate` row of kinds 22, 71 and 85 only when the value is not 0. A missing row is 0.
- Why a site and not a settlement flag: a flag is a new column (DDL); a site row already holds a place, years, an opening event, an ending, a marker and a hook for P6-03 and P6-08, as mines do. Why relation rows: the timeline reads roads by year from `since` and `until` as it reads `trade` and `chapter`; no new table.
- `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` become **21**; readers refuse 20 (`world schema version 20, this build reads 21`). The overview's 5.4 table moves: the next free `site.kind` is **11** (P6-04 starts there), the next free marker glyph **28**, browser group **13**.
- `docs/specs/schema.md`: a section 5 row "20 -> 21 with generator 0.44.0 (P6-02): site.kind 10 harbour; relation kinds road and sea_route; event kinds 142 to 148; values landing and gate on 22, 71 and 85; no DDL change; the empty world stays 55 pages; readers refuse 20. Proposals 'Schema 21: roads and harbours (P6-02)'", the text on `site` and `relation`, section 6's rows. The lead adds the proposals entry at merge.

### 13.2 Checks (one function `road_tables_problem` in `worldgen/src/history/road_checks.cpp`, called by both readers after `order_tables_problem`, so both give the same first error; forms and prefixes as FA-04 13.2)

Order: kind 10 sites in id order (R1), `road` rows in key order (R2), `sea_route` rows (R3), then events 142 to 148 and the battles in id order (R4 to R11, then R13 on the same battle), then R12. A check of a value runs only when the catalogue holds it (FA-04a I-9). The checks read a value that the catalogue holds and the event lacks as 0 when `value_omitted_when_zero` holds for it, and as absent otherwise (`RLog::value`).

| # | Check | Reason text |
| --- | --- | --- |
| R1 | a kind 10 site: `settlement` != 0 with `region` its region; `founder_civ` the 144's `civilization`; `origin_event` a 144 naming it as `site`, of year `origin_year`; ending 0 (open), or 5 with `ending_event` the founder's `ending_event`, or 4 with another event, of year `ended_year`; no settlement has two kind 10 sites | `harbour si<id> does not fit its events` |
| R2 | a `road` row: a_type = b_type = 4; `since_event` a 142 with `from` a and `to` b, of year `since`; open, or `until_event` a 148 with `way` 1, the same `from` and `to`, citing the 142, of year `until` | `road row s<a>-s<b> does not fit its events` |
| R3 | a `sea_route` row: a_type = b_type = 9, both kind 10; `since_event` a 147 naming a then b as `site`; closed as R2 with `way` 2 | `sea_route row si<a>-si<b> does not fit its events` |
| R4 | every 142: opens exactly one `road` row; its `region` participants, in seq order, have `borders` + 1 entries, the first the `from` town's region and the last the `to` town's, each consecutive two sharing a `region_border` row; `bridges` + `passes` + `cuts` ≤ `borders`; `works` as 6.4; the number of 143 among its causes equals `passes`; `partner` present exactly for motives 1 and 2; motive 1 cites a 72 naming builder and partner; motive 2 cites a 57 of their races or, for one race, a `civ_founded` of one of them; `from` owned by `builder` and `to` by the partner (or builder) at its year (census as FA-03 F-I10: the census row at or before its year, or the row before that) | `road_built e<id> and its path disagree` |
| R5 | every 143: its two regions share a border of class pass whose `pass_id` is `pass`, and that pass has a `pass` row; `capped` that pass row's; cited by exactly one 142 of the same year and builder whose path crosses that border; no earlier 143 on the same border | `pass_improved e<id> and its pass disagree` |
| R6 | every 144: opens exactly one kind 10 site at its `settlement`; `settlement` owned by `civilization` at its year | `harbour_built e<id> and its harbour disagree` |
| R7 | every 145: `site` a kind 10 site of `civilization`, open at its year; `landmass` = the event region's `region.landmass` != the site region's; at most one 145 per (`civilization`, `landmass`); its cause the site's 144 | `voyage e<id> and its harbour disagree` |
| R8 | every 146: `settlement`'s `founder_civ` = `civilization` and its `founding_event` a cause of a year at or before the 146's (L-R9: the waiting list of 7.3); a 145 of (`civilization`, `landmass`) a cause, whose `site` is `site`; `landmass` the settlement's region's; at most one 146 per (`civilization`, `landmass`) | `landfall e<id> and its voyage disagree` |
| R9 | every 147: two kind 10 sites, of `builder` then `partner`, open at its year; a 72 between the pair among its causes; opens exactly one `sea_route` row | `sea_route_opened e<id> and its harbours disagree` |
| R10 | every 148: closes exactly one row of its `way`, whose opening event is a cause; `years` its year − the opening's year; `reason` 2 only when builder or partner has `ended_year` ≤ its year, 0 only when an end town has `ruined_year` ≤ its year or (way 2) an end harbour has `ended_year` ≤ its year | `road_abandoned e<id> and its road disagree` |
| R11 | binds battles only (L-R7, reading I-8): on a battle (22, 23, 71, 85), a cause of kind 142, 143, 145 or 147 is allowed; `landing` 1 exactly when a battle of 22, 71 or 85 cites a 145 or a 147, so a battle with no `landing` row cites neither; a 23 never cites a 145 or 147. Other kinds may cite these kinds where their own rules say so (9.3, 9.5, 9.8, 7.3) | `battle e<id> and its crossing disagree` |
| R12 | a 7, 8 or 9 citing a 142 or 147: that route's row is in force at the event (L-R7, reading I-22): `since` ≤ year, and year < `until`, or year = `until` and the closing event's id is greater than the promotion's; and the settlement is its `from` or `to` | `promotion e<id> cites a road that does not serve it` |
| R13 | a battle of 22, 71 or 85 with `gate` > 0: `landing` 0; a 142 among its causes whose `region` participants hold the battle's region; for `gate` 1 to 4, (gate − 1) mod 2 = (event region + year) mod 2; a 24 `siege` citing a battle with `gate` 1 or 2 does not exist (the defender won, so no siege followed) | `battle e<id> and its gate disagree` |

**Amended existing checks**: the generic relation type check admits `road` (4, 4) and `sea_route` (9, 9), and P3-06's relation check skips them (they belong to the roads subsystem); P5-02 11.4's site checks and `monster_tables_problem`'s shared site check accept kind 10 (origin 144; ending 0, 4, 5); P5-03's `peoples_met` cause check accepts a 145; P5-03 invariant 5 (a migration host within `migrate_hops`) measures hops on the open graph: the geographic open borders, the borders in B (every 142's path and every 143), roads, and sea routes between their harbours' regions; P5-03a 12a admits `road_built` and `sea_route_opened` among the kinds that carry goodwill; the battle cause checks of P3-06, P5-04a and FA-05 O15 accept causes of kinds 142, 143, 145 and 147 (O15 reads only causes of kinds 136 and 139; P3-06's support leaves them out of the one `war_declared` cause); FA-05's last-value check reads `gate` as the last value of 22, 71 and 85, with `ordered` two places before it; P3-05's promotion checks accept a cause of 142 or 147; P5-04's `trade_broken` cause check accepts a 148 (9.8); the value checks of 22, 71 and 85 admit `landing` and `gate` after the existing values.

# Part 4. Report and viewers

## 14. Report v23, timeline, browser, markers, viewer, the 3D track

### 14.1 History report (amends P3-07; new section for v23)

1. Header **`# worldgen history v23`** at both levels.
2. **`[roads]`** (new block directly after `[orders]`):
   ```
   [roads]
   roads: <n> (trade <a>, opening <b>, realm <c>, pass <d>); open at E <o>; abandoned <x>; passes improved <p>; cuts <k>; bridges <g>
   sea: harbours <h> (open at E <ho>); voyages <v>; landfalls <l>; sea routes <s> (open at E <so>)
     e<id> <year> road s<id> <name> (c<id>) - s<id> <name> (c<id>): <motive word>, <borders> borders[, <p> passes][, <k> cuts][, <g> bridges]; <state>[; ends grew <p0>/<q0> to <p1>/<q1>]
     e<id> <year> sea route s<id> <name> (c<id>) - s<id> <name> (c<id>) by si<id> - si<id>; <state>[; ends grew ...]
     si<id> <name>: harbour of c<id> <name> at s<id> <name>, <from>-<to or E> (<open, lost or fell>)[; voyages L<l> <year> e<id>[, ...]][; landfalls s<id> <year>[, ...]]
   ```
   Motive words `trade`, `opening`, `realm`, `pass`. `<state>`: `open` or `abandoned <year> e<id> (<reason word>)`, reason words `ruined`, `lost`, `ended`, `idle`. `ends grew`: each end town's latest census row at or before the opening year, and at or before the closing year or E; printed for routes only (motives 1 and 2 and sea routes; realm and pass roads have none). **Full**: every road, sea route and harbour, by opening event id, harbours after routes. **Summary**: the two count lines, the routes only (at most `SUMMARY_ROADS_MAX` 8, by opening id) and every harbour with a landfall. `roads: none` and `sea: none` when empty. All references are segments (P4-05).
3. **`[civilizations]`**: after `orders:`, `  roads: <n> built (<o> open)[; harbours si<id> <name>[, ...]][; landfalls on L<l> <year>[, ...]]`, printed when not empty; tagged segments.
4. **`[sites]`**: a harbour is headed `si<id> <name>: harbour of c<id> <name>`, the realm rendered as in `[roads]`, with the block's usual tail; ending words as mines. The origin-event branch of kinds 5 to 9 does not take kind 10.
5. **Chronicle**: 11.2's templates; pins P_R.
6. **`[stats]`** (full; appended after FA-05's): `roads_built` (`<m1>/<m2>/<m3>/<m4>`), `roads_open_at_end`, `roads_abandoned` (`<r0>/<r1>/<r2>/<r3>`), `passes_improved`, `cuts`, `bridges`, `roads_by_race` (six counts by builder race, race ids 1 to 6 in order, 0 for a race not present; D-2), `routes_working_at_end` (routes open at E whose two realms hold an open `trade` row at E), `harbours_built`, `harbours_at_end`, `voyages`, `landfalls`, `sea_routes`, `landings`, `battles_citing_roads`, `gate_battles` (battles with `gate` 1 to 4), `gate_battles_won_by_attacker` (`gate` 3 or 4), `built_way_battles_other` (`gate` 5 or 6), `built_way_battles_other_won_by_attacker` (`gate` 6), `gate_sieges` (`<n>/<fell>`: sieges citing a battle with `gate` 3 or 4, and those with `fell` 1), `gate_sacks` (sackings citing such a siege), `promotions_by_trade`, `enriched_settlements_at_end` (the end towns of the routes counted by `routes_working_at_end`), `landmasses_peopled_at_end`, `road_events`, `road_summary_pinned`. Printed always (zero with an older catalogue).
7. **Length**: the default summary median stays at most **800** lines (FA-05 17.1).

### 14.2 Timeline (amends P4-01)

```cpp
struct RoadLink { std::int64_t opened; int way; int motive; std::int64_t builder, partner, from, to;
                  std::int64_t from_site, to_site; std::vector<std::int64_t> regions; };
std::vector<RoadLink> roads_at(std::int64_t year) const;               // rows in force (since <= Y < until), by opening id
bool border_built_at(std::int64_t a, std::int64_t b, std::int64_t year) const;  // a 142 or 143 of year <= Y built it
std::vector<std::int64_t> landmasses_voyaged(std::int64_t civ, std::int64_t year) const;
```

`sites_existing` and `site_at` include kind 10. Dumps D(Y) gain `road <opened> <way> <from> <to> <regions...>` per link and `built <a> <b>` per built border, ascending.

### 14.3 Browser (amends P4-05)

Group 12 `roads` (11.1). A harbour (type 9, kind 10) is selectable through the site link as other sites; `civilization_block` gains the `roads:` line; `search` finds harbours by name. `EventFilter` gains no field. The browser reads a missing `landing` or `gate` row as 0 and lists it (L-R8).

### 14.4 Markers and the 2D viewer (viewer engineer)

After this stage alone the 2D viewer shows: harbours as glyphs, and every road and sea route in force at the shown year as straight links (the drawn polylines come with P6-03, which replaces the links).

- **Glyph 27 `harbour`** (`GLYPH_HARBOUR`; `MarkerOptions::harbours`, the Markers group's `Harbours` box after `Sites`, on by default), drawn at the offset (0, +7) from the site cell (the quay) (L-R16, amended by the lead from (−7, +7) to stay clear of the temple glyph); `site_glyph_offset` gives it, and `draw_markers`, the viewer's model (`offset_x`, `offset_y`) and its hit test follow. Fill `MARKER_HARBOUR` (40, 90, 160); an anchor on a 3-cell grid (`p4_markers_reference.py --version 0.44.0` holds the same reading). Draw order: in its own pass right after mines and sanctums, before standing settlements.
- **Links** (`MarkerOptions::roads`, the Markers group's `Roads` box, on by default): `draw_road_links(rgb, width, height, scale, links)` in `worldgen/inspect/markers.hpp` (`RoadLinkMarker`, `YearMarkers::roads`), a function separate from `draw_markers`. A land road is the chain of cells: the from town's cell, the `seed_x`, `seed_y` of each interior path region, the to town's cell; a sea route the two quay cells. Each segment by integer Bresenham (step along the major axis; error term doubled; a tie steps toward +y when x is the major axis and toward +x when y is), one pixel wide at scale 1: roads every pixel in `MARKER_ROAD` (120, 80, 40), sea routes the even-indexed pixels of each segment in `MARKER_SEA_ROUTE` (60, 110, 190). The CLI's `render --markers` calls `draw_road_links` before `draw_markers`, so the links lie under every glyph. The viewer draws the same links from cell centre to cell centre after the image and the mask and under every glyph, roads solid and sea routes dashed; its markers images are compared with the CLI's through the same two calls.
- **Key list**: rows `harbour`, `road` and `sea route`; the two line icons are glyphs that `get_marker_glyph` builds.
- **Hover**: a harbour `<name> (harbour of <realm>), since <year>`; a settlement `, roads: <n>` (links in force at an end), after the orders; a cell within one cell of a link `road from A to B (<motive>), built by <realm>[ with <realm>], since <year>`, or the sea-route form.
- **Headless checks**: **R0** (`--expect-roads`): at the present the first open road's link pixels equal `render --markers`'s; the Roads box removes them; its 142 in the browser group `roads` with its path regions as links. **R1** (`--expect-landfall`): the first 146: its town appears in its year, its harbour glyph and hover, the sentence links the harbour. **R2** (`--expect-pass-improved`): the first 143's sentence links both regions. **M25**: glyph 27's pixels equal the CLI's at the offset (0, +7); draw order. **B22**: group `roads` lists kinds 142 to 148; B13, B17 and B20 expect 13 groups, `roads` last. `scan_check_worlds.sh` gains the witnesses `road`, `landfall`, `pass_improved`, `sea_route` and `harbour`. Check worlds at 512: seed 90 (the real world: every earlier real-world check, M13 to M18, B16, G0, B18, O4, R0, R2), 128 (vassal and sea: V0, V1, G1, R1, M25) and 55 (refuge and exile: G2, O1).
- **The 3D track** is told: `MarkerIndex` gains site kind 10 (a quay at the coast, which the preview may draw), `Timeline` the reads of 14.2; ground under roads waits for P6-03's polylines. `gdext-terrain-check` stays green on seed 43.

# Part 5. Targets and tests

## 15. For P6-03, the other derivation stages and the runtime

| Who | Reads | From |
| --- | --- | --- |
| **P6-03 road network** | each road: from and to towns (cells), the path regions in order, each border's class and its crossing (`low_x`, `low_y`; for a pass the `pass.path` and col), the years served, the building and abandoning events, the motive; each sea route: the two quay cells, years, events; each harbour's quay | 142 participants and values, `road` and `sea_route` rows, kind 10 sites, `region_border`, `pass` |
| P6-04, P6-05 | an abandoned road for the land mark "the roads that once served it"; a harbour of a ruined town | 148 with reason 0 or 1, kind 10 sites ended with 4 |
| P6-07 quest hooks | an improved pass held by an enemy; a landfall colony cut off; a harbour lost | 143, 146, kind 10 endings, `region_control` |
| P6-08 plans | a quay plot in a harbour town; gates on roads (P6-03) | kind 10 sites open at E |
| Runtime | which passes have a built road (the walkable built way of design 7), which towns trade by road or sea, where harbours stand | 143 and 142 rows, open `road` and `sea_route` rows at E, kind 10 sites |

Each is a query on rows; nothing needs a replay. B is derived from the 142s' paths and the borders' classes (`border_built_at`).

## 16. Invariants (every seed; property tests and `check-world --replay`)

1. **B grows only**; every border on a 142's path is in B from its year; a 143 is written once per pass border.
2. **Paths** (replayed): every 142 is the search result of 6.4 at its pass (allowed owners, costs, tie-break), within `road_max_borders`, `road_max_cost` and `cuts_max`.
3. **Caps**: at most one 142 per builder per pass; open roads per realm ≤ `roads_max`, motive 3 ≤ `realm_roads_max`; at most one open route per pair of realms; open harbours per realm ≤ `harbours_max`; one harbour per settlement ever; every harbour town at least `harbour_min_years` old at its 144.
4. **Lanes**: a lane exists only to a landmass voyaged by its harbour's founder; every 146 has its 145; every 145 is the founder's first to its landmass.
5. **Endings**: every road open at E has both towns standing and held by its realms and both realms alive, unless the breaking event's year is E − 1 and was written after the last pass; every 148 is the first reason of 8 at its pass.
6. **Working and enrichment** (replayed): e(s) at each pass as 9.2; an idle route is abandoned exactly in the first pass with Y − idle start ≥ `idle_years` (or later only for want of quiet budget).
7. **Graph**: the open graph after each pass equals 5.2's rebuild from the rows in force (the reference rebuilds it from B, `road`, `sea_route`, kind 10 sites and the 145s).
7a. **Gate** (replayed): every battle's `gate` is 9.7's from the front entry, the edge, the base graph and the races; a gate battle's win chance is F; a siege after a gate battle uses g_g and the floored chance, a sack the floored sack_g; no chance lowered by the gate is below `gate_floor_permille` unless it was below it without the gate (then it is unchanged). Property form without a replay: every battle with `gate` > 0 has R13's shape, and no battle with `gate` 1 to 4 lies in a world whose races all have `gate_defense_permille` 0.
7b. **Fix-round rules in row form** (`lr_violations`, reference and C++ port): each 142's `opener` is `road_opener` of its motive, `telling` and builder's race; each harbour town's age at its 144; each extra cause of a reason-2 `trade_broken` is a 148 of 9.8's shape. No report line at either level holds `,,`, `,.` or ` ,`; each 143 names both regions as they were called at the event.
8. **Budget** (hard): road events (142 to 148) at most **250** in any default world.
9. **I0** (proof obligation): with `zero` (`enabled` 0), the roads write no row, event or relation and draw none of streams 159 to 161; peoples' shares, conflict's battles, sieges and sacks (no gate: there is no built edge) and relations' meetings are 0.43.0's; every history table equals the same build without `RoadsSubsystem`, except the catalogue rows of 142 to 148, the appended `landing` and `gate` rows and the content hash. Harnesses whose "without" configuration installs no roads (`figures_zero_of`) set `history.roads.enabled` 0.
10. Every invariant of P5-02 to FA-05 holds as amended (13.2, 23).

## 17. Targets and calibration

### 17.1 New targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199)

| # | Target | Bound |
| --- | --- | --- |
| RD1 | a road (any 142) in every default world | every world of D (X5 of the overview) |
| RD2 | a landfall in the worlds with more than one peopled landmass at any time | at least 50% of them pooled (X5) |
| RD3 | trades with a route: of `trade_opened` events, the share whose pair had a working route at some pass during the trade | 25% to 60% pooled |
| RD4 | enrichment: settlements with e(s) > 0 at E, median per world; worlds with a promotion citing a route | at least 3; at least 50% |
| RD5 | road events per world | median at most 60; max at most 250 (hard, 16 item 8) |
| RD6 | a harbour; a voyage, counted over the worlds with a second non-islet peopled coastal landmass (lead ruling, confirmed by Paul 2026-12-10: islets are not coasts, 2) | in at least 60% and 40% of those worlds |
| RD7 | an improved pass, counted over the worlds with a pass border that has no walkable crossing (class pass, 2; lead ruling, confirmed by Paul 2026-12-10); a cut, over all worlds | in at least 40% and 25% of those worlds (census items) |
| RD8 | routes abandoned idle, of routes abandoned | at most 60% (roads should mostly end by history, not neglect) |
| DW1 | a dwarven realm builds or is partner of a road to a realm of another race | at least 60% of worlds with dwarves |
| DW2 | dwarves' share of trades opened, alliances formed and wars (either side), against 0.42.0 on the same seeds | trades up by at least a quarter of the 0.42.0 share, pooled; the other two reported |
| DW3 | dwarven regions held at E (DP9, carried) | median at least 2 on A |
| DW4 | the gate holds (9.7): of battles over a built way, the attacker's share of wins against a gate defender, g = `gate_battles_won_by_attacker` / `gate_battles`, against the same share against other defenders, o = `built_way_battles_other_won_by_attacker` / `built_way_battles_other`, pooled over A and B | g between 250 and 450 per mille, and g at least 50 per mille below o (restated from 80 by the lead, confirmed by Paul 2026-12-10, who accepts about 250 at a dwarven gate against about 320 in the open); with fewer than 30 gate battles pooled, reported only. Also reported: `gate_sieges` fell share against the share of all sieges that fell |
| DW5 | dwarven realms ended by conquest (a dwarven civilization whose `ending_event` is a `civ_conquered`), counted over A and B against 0.42.0 on the same seeds (FA-05's standing targets, carried) | at most the 0.42.0 count plus the larger of 5 and a quarter of it |

### 17.2 Standing targets that move (FA-05 17.1; measured A / B and against 0.42.0)

| Target | Bound | Hard? |
| --- | --- | --- |
| Wars, median | 23 to 28 each sample | no |
| T16 repeated battles | at most 2 per thousand pooled | no |
| Standing settlements, median | at least 81 | no |
| Largest bloc | soft 700; `bloc_over_800_years` 0 | the second is hard |
| B1 betrayals | at most 20% pooled | no |
| M4, M4b | as FA-05 | no |
| Summary length | median at most 800 | no |
| Peoples met: pairs never met at E | reported against 0.42.0; races alone on a landmass that meet another people by E in at least 50% of such cases | no |
| Regions per race (design 5 balance; item 45) | the table of median regions per race against 0.42.0, reported; no bound but DW3 | no |
| DP1 depth-3 mines, GW2 goblin share of wakings (items 5, 6) | 40 to 90 worlds on A; 10% to 30% pooled; reported, restated with the lead if still outside | no |
| Census (item 9) | fewest items in a world at least 5, with the new items `landfall`, `pass_improved_capped`, `harbour_lost`, `cut` | no |
| Processor time, `generate` seed 0 at 1024, release | at most 0.43.0's measured time + 3 s (three runs); at 2048 + 12 s | the budget of overview 7.1 |

### 17.3 Calibration (data only; a separate Sonnet agent; at most 8 sweeps on seeds 0 to 49, then A and B once; a miss is reported, not looped on)

May move: every probability, cost and cap of `history.roads` but `gate_floor_permille` (Paul's floor), the race fields `road_permille`, `sea_permille` and `gate_defense_permille` (the dwarves' within 200 to 600; other races stay 0), `rich_permille` and `rich_max_permille`, `landing_defense`, `sail_cells`; and, last and only if wars leave 23 to 28 after the roads fields, `history.conflict.border_friction` (520), in steps of 40. Order: (1) sweep at the starting values, all targets; (2) RD1, RD2, RD6 by `trade_road_permille`, `harbour_permille`, `voyages_first`; (3) DW1 to DW3 by the dwarves' `road_permille` (fixed at 1000; so `opening_permille`, `cut_max_height`, `cuts_max`), then DW4 and DW5 by the dwarves' `gate_defense_permille`; (4) wars and blocs by `road_max_borders`, `sea_cost` and `landing_defense`, then `border_friction`; (5) RD4 by `rich_permille`. After each step every guard of 17.2 is checked; a step that breaks a hard bound is undone. The calibrated values are in 10.3 and 17.4.

### 17.4 Calibrated values and measured results (`docs/reviews/p6-02-calibration.md`)

Seven sweeps and a baseline with `enabled` 0 (the stand-in for 0.42.0, run on seeds 0 to 49). Moved: the eight `history.roads` fields marked in 10.3, and `history.conflict.border_friction` from 520 to **440** (480 left wars at 29 on A). Kept: `gate_floor_permille`, the dwarves' `road_permille` 1000 and `gate_defense_permille` 350 (370 gave g of 188 and 264 in two samples, noise at 40 to 65 gate battles), `sea_permille`, `rich_permille`. `harbour_min_years` (100) came with the fix round after calibration.

Measured at the calibrated values (A / B): RD1 100 / 100 worlds; RD2 22 of 23 / 24 of 24; RD4 enriched median 9 / 8, promotion worlds 90% / 93%; RD5 median 28 / 26, max 88 / 69; RD8 5% / 5%; DW1 96 / 97 of 100; DW2 dwarves' share of trades 26.3% against 20.4% on seeds 0 to 49; DW3 median 2 / 2; DW4 pooled g 250 (30 of 120), o 319, a gap of 69; DW5 8 against 8 on seeds 0 to 49; wars median 28 / 27; standing settlements 83 / 87; largest bloc max 637 / 660, no year above 800; betrayals 16.6% / 15.1%; summary median 728.5 / 726.5 lines; processor time median 26.4 / 26.3 s. RD6 counted over all worlds was 34% / 31% for both a harbour and a voyage; over its restated denominator, on seeds 0 to 39 every one of the 18 worlds with two landmasses of coastal non-islet regions has a harbour (impl notes, R-H2). RD7 counted over all worlds was 33% / 32% for an improved pass; over its restated denominator, 10 of the 21 worlds of seeds 0 to 39 with a pass border have one, and 11 of the 21 cannot (7 with a side never held, 4 with the two sides never held by one realm at once). RD3 is not measured by calibration. These figures predate the fix round of L-R10 to L-R16 (which changes world bytes); validation's figures are in `docs/reviews/p6-02-roads-passes-sea-validation.md`.

## 18. Determinism notes (for the auditor)

- Three keyed streams (159 to 161), keys made of civilization, settlement, pass, site ids and landmass labels stored in the world, and motive codes. No sequential generator. Budget tests come before draws; a build refused after its draw for want of budget for all its events (6.4) is deterministic.
- The path search is Dijkstra over an ordered set on integer keys (cost, borders, region id) with a total predecessor tie-break; the BFS of 7.1 has integer distances independent of queue order; both use vectors indexed by region or cell, never unordered containers.
- The open graph is rebuilt in a defined order (5.2) and compared by value; `graph_version` is a counter. Conflict's copy and peoples' `hops` cache are refreshed only through it. No reference to a `hops` row or a neighbour list is held across the roads pass.
- Lane lists are cached per quay cell (geography is static); a cache hit and a recomputation give the same list.
- Site ids come from the monsters' sequence; every later id after the first harbour differs from 0.43.0. Event ids shift after the first road event.
- Integer arithmetic only; products of two non-constant terms through `checked_mul`; p × L ≤ 1000 × 12,000.
- `telling` and `opener` values are functions of stored ids, years and race fields, no draw.
- The gate (9.7) draws nothing and adds no key: it changes only the per-mille chances compared with the existing draws. Its base reach is `reach_from` on the base graph (integer, vectors by region); its floor is `max` and `min` of integers, in the gate functions only.
- Sparse values (L-R8): the engine omits a zero `landing` or `gate` row by the name list `value_omitted_when_zero`, the one source for the engine, `HistoryView` and `RLog`; the Python references mirror it.
- `harbour_closings` stops generation on a closing event that is 0 or older than the harbour's opening; unreachable while owner changes go through `State::set_region_owner`.
- Report, timeline, browser, Bresenham links: integers from stored rows (cross-platform contract).

## 19. Tests required

### 19.1 Shards (new entries only; overview 5.5; each planned under 300 s on `linux-gcc-debug`)

| Entry | Files |
| --- | --- |
| `worldgen-tests-roads` | `history_roads_p602_test.cpp`: data and checks (10), catalogue rows (11.1), templates at each value (11.2), readers R1 to R13 and the amended checks on corrupt copies, report v23 on H32 |
| `worldgen-tests-roads-unit` | `history_roads_p602_unit_test.cpp`: the rules on hand-made states (19.2 items 2 to 9a), the L-R13 pins and the L-R12 opener |
| `worldgen-tests-roads-golden` | `history_roads_p602_golden_test.cpp`: the golden vectors and fixture worlds |
| `worldgen-tests-roads-property-a` to `-d` | `history_roads_p602_property_test.cpp` in four parts: `roads-small` seeds 0 to 4, 5 to 9; shipped seeds 0 to 4, 5 to 9 at 512 |
| `worldgen-tests-slow-roads`, `-slow-roads-b` | slow suites `roads-slow` (shipped seeds 0 to 19 at 1024) and `roads-b-slow` (`civs4` 0 to 4, `--races elf,dwarf` 0 to 4, span 12000 seeds 0 to 1 at 512) |

Adapter `worldgen/tests/history/p6_02_api.hpp` with `p6_02_api_impl.hpp`, checks `p6_02_checks.hpp` (the C++ port of the reference), `p6_02_property_common.hpp`; the engineer's own `worldgen/tests/p6_02_engineer_test.cpp`. Older tests that list a battle's values, the catalogue size, the stream count or `[stats]` offsets admit the appended items (headers of existing entries; no case added). The engine tests' test kind and "missing kind" are 149, and the over-version schema case is 22.

### 19.2 Required tests

1. **Data**: every field of 10.2 and 10.3, bounds (the loader's message form), absence, each check's message; `zero`.
2. **Search**: each border class and its cost; owners refused; the tie-break (two paths of equal cost and borders, smaller predecessor); each refusal (0 borders, borders, cost, cuts); motive 3 entering only own or empty land.
3. **Writes of 6.4** in order: 143s before the 142, values (`works` at each level, `opener`), causes, B, the relation, credit.
4. **Trade, opening, realm and pass roads**: each skip; the keener; one build per realm per pass; the sea branch of 6.2; Q4 with and without budget; a pair closed in the pass.
5. **Harbours**: harbour town (each test of the filter, including the region held and `harbour_min_years`: on `roads-sea` seed 8 at 512 the first harbour waits for year 100 on the town founded in year 0, and with 99 it opens in year 99 with every earlier event the same), the largest town with a motive, quay (ties), lane list on a hand-made 32 × 32 map with two islands (distances, coastal and islet regions, the range edge); each motive and factor; one per settlement ever; closings 4 and 5.
6. **Voyages and landfalls**: the first `voyages_first` without draw; later voyages; `met` capped at 4; landfall with and without a voyage; a second settlement on L; Q4 waiting list.
7. **Endings**: each reason in its order; the charged civilization (the builder); idle start events of each kind; B kept.
8. **Graph**: 5.2's merge (each kind pair, ties), version unchanged when the lists are equal, conflict's recopy, `hops` cleared.
9. **Effects**: e(s) and the share; promotions citing a route; a landing battle's defence, value and cause; a battle across an improved pass citing its 143; a meeting across water citing its voyage; a reason-2 `trade_broken` citing a 148 (both paths of 9.8 witnessed in `roads-slow`).
9a. **Gate** (9.7) on hand-made states: each of conditions 1 to 3 failing alone (a shared region; an improved pass, a bridge, a walk border and a lane as the final step; a region reachable in the base graph); a road link and a cut as the final step; a dwarven and a human defender; each `gate` value 0 to 6 and t; the table of 9.7 row by row (exact integers, the floor binding and not binding, the fortress row); FA-04a's decisive test under the floor; a siege's g_g and floored chance; a sack's sack_g with the Butcher's term; the template at each `gate` value; `gate_defense_permille` absent = 0 and its bounds; `gate_floor_permille` bounds.
10. **Reader**: R1 to R13 and the amended checks, exact messages, both readers the same first error; a schema 20 world refused. Under L-R8 a corruption of `landing` or `gate` writes a row (`INSERT OR REPLACE`), and R13's corruption adds a gate or flips the parity of 1 to 4.
11. **Report v23** on fixture **H32** (`worldgen/tests/data/history-report/h32-v23.toml` and `.expected.txt`, from `p6_02_h32_fixture.py`, built from H31): roads of each motive and `works` with their `opener`, a 143 capped, 148 reasons and ways, harbours of each motive, a voyage with and without `met`, a landfall, a sea route, a landing battle, gate battles with `gate` 1 to 4 and one of 5 or 6, a siege after a forced gate, a promotion citing a road, the realm `roads:` line, pins, stats; both levels. As built H32 does not hold a 148 of reason 0 or 2 or a harbour ending 5.
12. **Timeline, browser, markers**: 14.2 at row edges; dumps; group 12; glyph 27 at its offset and the links (Bresenham ties).
13. **Property** (19.1's seeds): invariants 1 to 10 with 7a and 7b; resume (P3-04 16.3) with an open road, an idle clock and a waiting landfall across the resume point.
14. **I0**: `zero` against a build without the subsystem.

### 19.3 Reference

An independent `worldgen/tests/reference/p6_02_roads_reference.py` with the model `p6_02_roads_model.py`: the roads subsystem in the Python chain, installed by `p3_conflict_reference.World` between peoples and conflict on every 0.44.0 history run, with the graph rebuild feeding the chain's peoples, conflict, alliances, relations and figures readers, the shares of 9.2, the battle terms and causes of 9.4, the gate of 9.7 (base graph, battle, siege and sack chances, the value), the meeting cause of 9.5 and the trade cause of 9.8 (`trade_breaks_044`); harbour sites from the same sequence as the engine. The model falls back to the shipped `history.roads` for a served fixture root that predates the roads, and gives inputs built without a world file the road rows that the C++ harness gives (one landmass, coast cells and seeds, the borders as given, no pass rows). Commands: `golden`, `vectors`, `fixtures`, `check-world [--tuning shipped|small|zero] [--replay]`, `selfcheck`. `check-world --tuning shipped --replay` compares **every history table** with the file: 0 differences on shipped seeds 10 to 29 at 1024 and 0 to 9 at 512 before the merge (validation widens it). `p6_02_serve.py` runs the older references at 0.44.0 (`use_044()` on each reference that holds a version switch, as `fa_05_serve.py` does). References learned: `p3_data_reference.py` (0.44.0, the tuning, race fields and templates), `p3_report_reference.py` (v23), `p4_timeline_reference.py`, `p4_browser_reference.py` and `p4_markers_reference.py` (`--version 0.44.0`: group 12, glyph 27 at (0, +7), the links); the references of P3-06 (relation whitelist), P5-03 (invariant 5) and P5-03a (12a) as 13.2.

### 19.4 Fixtures

- `roads-small` (a fixture root from `geo-small` with `roads.toml` at high probabilities and the race fields): roads of every motive, passes, cuts and harbours in seeds 0 to 9 at 512.
- `roads-sea`: seed **8** of `roads-small`'s sea variant at 512, for voyages, landfalls, landings and a sea route.
- `zero`: `enabled` 0 (I0).
- A gate witness: a seed of `roads-small` (dwarves present) whose history holds a battle with `gate` 3 or 4 followed by a siege, named by the test writer.
- H32 as 19.2 item 11.
- The fixture roots `geo` and `geo-small` carry `history/roads.toml` and `history/conflict.toml` beside the shipped ones (10.2: no race fields), so their content hash differs from `game/data`'s since 0.44.0 (P3-01 test 9 says so).

## 20. Golden values and CI

- **Golden file** `worldgen/tests/golden/p6-02-roads.txt` from the reference: the search vectors (hand-made graphs: costs, tie-breaks, refusals), the lane list vectors of 19.2 item 5, the enrichment and idle vectors, the gate vectors (F, the siege and sack chances over a grid of forces, def, m_x, m_y, G and the floor, including 9.7's table), the streams and kinds lines, the v23 templates' hashes and salience, and the world cases `roads-small` seeds 0 to 4, `roads-sea` (seed 8), `zero` 0 at 512 and shipped seeds 0 and 1 at 1024, each with the kind 10 sites, the `road` and `sea_route` rows, the events 142 to 148 with values and causes, the battles with `landing` and `gate`, B, the stats of 14.1 item 6, and `table history`.
- Every world file and history golden is re-recorded once, after the cross-preset comparison, by its reference, never from C++ output (generator 0.44.0, schema 21, report v23); files that carry only the version as L-M1. Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, the geography lines of `p1-07-identity.txt`, the formula vectors of `fa-01a-vassalage.txt` and `fa-03a-guilds.txt`. `p4-04-markers.txt` and the `markers.txt` hashes move (glyph 27, links).
- **Hash case** `p6-sea-1024` (the twentieth; overview 5.6). Witness rule: the lowest default seed of 0 to 299 at 1024 whose history holds a 146, a 143, a 142 with `cuts` > 0, a 147, a 148, a battle with `landing` 1 and a battle with `gate` 1 to 4. When no seed holds all seven, the seed holding a 146 with the most of the other six, then the smaller seed; the comment in `world-hashes.sh` names the missing witnesses. `cli_history_test.cpp` says "twenty".

## 21. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the subsystem, the seams in peoples, conflict, relations and alliances, the gate in conflict (9.7) and the race field, data, catalogue, streams, schema 21, reader checks | generator engineer | 1 to 13 |
| B | report v23, timeline, browser, `draw_road_links`, glyph 27 | generator engineer | 14.1 to 14.3, the library part of 14.4 |
| C | tests, reference, fixtures, golden | test writer | 16, 19, 20 |
| D | viewer boxes, hover, checks R0 to R2, M25, B22, scan witnesses | viewer engineer | 14.4 |
| E | audit | determinism auditor | 18 |
| F | calibration | Sonnet agent | 17.3 |
| G | validation: presets, sweeps of FA-05 9's sets, standing and new targets (DW4 and DW5 with the 0.42.0 counts), regions per race against 0.42.0, census, hash case | validation specialist | 16, 17, 20 |
| H | world critic: sixteen default worlds (seeds 0 to 7, 100 to 107), full and summary (including how the gate clauses read), and the territory and marker images at three years of four of them, for Paul's short look (Q-P6-00-6) | world critic | 11.2, 14 |

# Part 6. Carried items, readings, questions

## 22. Carried items (overview 4)

| # | Item | Here |
| --- | --- | --- |
| 4 | evil-gods drift | no rule (9.6); reported in validation |
| 5 | GW2 goblin share of wakings | re-measured; restated with the lead if still outside (17.2) |
| 6 | DP1 depth-3 mines | re-measured; dwarves reached by roads may grow and delve (17.2) |
| 7 | DP9 dwarven regions | DW3 (17.1) |
| 8 | largest bloc | watched (17.2); the hard bound holds |
| 9 | census | four new items (17.2) |
| 45 | regions per race, dwarves' participation | 17.2, DW1, DW2 |
| Q-P5-03a-10 | races alone on a land mass never meet | meeting by sea (9.5); the measure of 17.2 |
| 21 | conflict's edge-condition seam | not taken: this stage changes reach and the defence term, not the end decision |

## 23. Readings (for the lead's proposals entry "P6-02 roads, passes and the sea")

- **P-R1** Subsystem placed between peoples and conflict (overview 3.1); it reads trade and dispositions one step late (3.1), and makes no pass before conflict's first step (L-R7).
- **P-R2** A road joins its two ends as open-graph neighbours: the measure of a road in a model of reach by hops (4.2). Without it a road on walkable ground would change nothing, and the dwarves would stay as far as before.
- **P-R3** Built borders never decay: a cut or improved pass stays passable after its road is abandoned; the road's link and its enrichment end (Q-P6-02-1, decided by Paul).
- **P-R4** Lanes run both ways: the far shore can sail back along a lane its people did not open (Q-P6-02-3, decided by Paul).
- **P-R5** An improved pass keeps its pass defence and a bridged river its river defence: the border row is unchanged; only marching is cheaper.
- **P-R6** "Paths" in Paul's answer read as roads through passes; trade over open country without a built route does not enrich (Q-P6-02-4, decided by Paul).
- **P-R7** Enrichment is a larger share of the region's room for the end towns (9.2), the smallest existing mechanism visible in history (population, promotions citing the route); trade strength (P5-04 7.5) is unchanged.
- **P-R8** A harbour is a site of kind 10 (13.1), one per settlement ever, ended like a mine; no new ending code. It opens only in a region its realm holds, at the largest town whose quay gives a motive, and only at a town at least `harbour_min_years` old (R-H1, R-H2, L-R14).
- **P-R9** "Neutral or better" reads as a disposition at least `road_min_disposition` and a band other than hatred.
- **P-R10** No claim motive: a claim already needs reach (P3-06 5.2), so a road "to a settlement it wants" is the opening road (6.3) and the realm road (6.5).
- **P-R11** Landfall is the first settlement of a realm on another landmass reached by its own voyage; land won across water by war writes none (7.3).
- **P-R12** A war across water needs no new event: the lane is a front, the battle carries `landing` and cites the voyage, and the defender gains `landing_defense` (Q-P6-00-2: no sea battles).
- **P-R13** The physical graph (meeting by word, monsters, sanctums, seat scans) is unchanged (2).
- **P-R14** Site kind 10 is taken here; P6-04's codes start at 11 (13.1).
- **P-R15** Roads carry armies (Q-P6-02-2, decided by Paul). "Homes in the ground" reads as a race field, `gate_defense_permille`, set for dwarves only; goblins delve warrens but are left at 0 (their towns stand above ground in the data), a value calibration or Paul may change.
- **P-R16** "Reached over a road" reads as 9.7's approach: the final step into the battle region is a road link or a cut, and the region lies outside the attacker's reach in the base graph. An improved pass or a bridge is not a gate approach: those borders were open before any road, and keep their own pass and river terms (P-R5).
- **P-R17** "Tough but not impossible" reads as a floor: the gate never lowers an attacker's battle, siege or sack chance below `gate_floor_permille` (200), and never raises one. Terms of 0.43.0 that already put the chance below 200 are unchanged; the floor bounds the gate, not the older defence.
- **P-R18** The gate touches the battle, the siege and the sack only, not the declaration odds or deterrence: a realm does not foresee the gate when it declares. DW5 guards against more dwarven realms being conquered.
- **P-R19** A dwarven road says it is dwarven work: `gate_defense_permille` > 0 marks a hewn builder, whose road sentence takes its own opener and verb (11.2, L-R12). One field serves both, so a race given a gate defence later also builds hewn roads.

**Readings in other specs** (taken while building this stage; the other spec files are not edited here). P5-11b invariant 3 skips a `general_appointed` that cites a `divine_champion`: that is a champion taking command of an open war (P5-08), not an answer to the declaration. FA-02's `faiths_adopted_overlord` (FA-02 13.1 item 8) is counted "at its year", as the C++ does: the `vassal` and `faith_of` rows in force at the 107's year (since ≤ Y < until).

## 24. For the runtime

The runtime reads, with no replay: the built ways at E (`border_built_at` over the 142 paths, the 143 pass ids) to know which steep crossings have a road (design 7: "roads and improved passes from history are the built ways through"); the open `road` and `sea_route` rows and kind 10 sites to place trade traffic, caravans and ships; the 145 and 146 rows for the story of a colony overseas; the 148 rows for ruins beside an abandoned road. The drawn ways come from P6-03.

## 25. Questions for Paul (rows Q-P6-02-1 to 4 in `docs/questions-for-paul.md`, decided 2026-12-09)

All four are **decided** (Paul, 2026-12-09); the rules above follow them with no alternative left open.

**Q-P6-02-1. Do built crossings decay?** Decided: no. A cut, improved pass or bridge stays in B after its road is abandoned; the road's link and trade end (2, 6.4 item 3, 8; P-R3). Paul: "agreed, keep it."

**Q-P6-02-2. Do roads carry armies?** Decided: yes, as they carry trade (4.2, 9.4); calibration holds wars in their band. Paul: "agreed, and exactly what I want. Dwarves should still retain some advantages since their homes are in the ground, so it should be tough but not impossible for an invader to attack them via a road." That second sentence is the gate of 9.7: the race field `gate_defense_permille` (dwarves 350), the floor `gate_floor_permille` (200), the value `gate`, targets DW4 and DW5 (P-R15 to P-R18).

**Q-P6-02-3. Do sea lanes run both ways?** Decided: yes; the far shore may follow a lane back to trade, meet or strike at the harbour without a harbour of its own (5.1 item 4, 5.2; P-R4). Paul: "agreed."

**Q-P6-02-4. What enriches?** Decided: only trade that runs over a built route (a road, a road through a pass, a sea route): its two end towns gain `rich_permille` (15%) more room per working route, at most `rich_max_permille` (30%), and their promotions cite the route (9.2, 9.3; P-R6). Paul: "Agreed".

The target restatements of 17.1 (RD6 and RD7 over the worlds that can hold them, DW4's gap of 50 with the gate result accepted) are lead rulings that Paul confirmed on 2026-12-10.

## 26. Questions for the lead

1. The subsystem order (3.1) follows the overview: before conflict, after peoples. Running after alliances would remove the one-step lag but make conflict read the new graph a step later. Confirm.
2. Schema 21 for site kind 10 and two relation keys (13.1); P6-04's site codes move to 11. Confirm.
3. Two existing kinds' templates change (7, 8, 9 gain a cause opener; 22, 71, 85 a `landing` clause) and three kinds gain a value (R-g7). Confirm, or prefer new kinds.
4. Relations gains a cause on `peoples_met` (9.5) and peoples on promotions (9.3): two small code changes in subsystems the overview did not name. Confirm.
5. The census items (17.2) and the twentieth hash case's witnesses (20) are the validation specialist's to pick; the lead fixes the census bands.
6. Calibration's last lever is `history.conflict.border_friction` (17.3). Confirm, or name another.

**Lead rulings (2026-12-09, L-R1 to L-R6).** L-R1: the order stands, after peoples and before conflict; the one-step lag on trade is accepted. L-R2: schema 21 with site kind 10 and the two relation kinds; P6-04's site codes start at 11. L-R3: the existing kinds take the template changes and the new values (R-g7's precedent); no new kinds for them. L-R4: the cause on `peoples_met` and on promotions is accepted. L-R5: validation picks the census items and the twentieth hash case's witnesses; the lead sets the census bands after calibration's first table. L-R6: `history.conflict.border_friction` is calibration's last lever. Implementation starts after P6-01 merges.

**Lead rulings during the build (2026-12-10 and 2026-12-11).**

- **L-R7**: the engineer's readings are accepted: I-7, a 148 is charged to its builder (8); I-8, R11 binds battles only (13.2); I-12, the roads wait for conflict's first step (3.1); I-22, R12 counts a road in force at the event (13.2).
- **L-R8**: `landing` and `gate` are written only on battles where they apply, never as zero rows; every reader reads a missing row as 0 (11.1, 13.1).
- **L-R9**: R8 accepts a founding year at or before the landfall (13.2).
- **R-H1**: a harbour opens only in a region its realm holds (7.1 test 4). **R-H2**: the harbour town is the largest coastal town whose quay gives a motive, ties by the smaller id (7.1).
- **I-17**: 11.2 stood as r2 wrote it (the partner clause after `{to}`) and the template was corrected to it; L-R10 later replaced that order.
- **D-2**: `roads_by_race` prints six counts in race id order (14.1 item 6). R5 requires the pass row (13.2).
- **L-R10**: the partner clause of 142 stands directly after the builder (11.2). **L-R11**: 143 names both regions (11.2). **L-R12**: the value `opener` on 142 and the hewn wording of dwarven roads (11.1, 11.2). **L-R13**: the summary pins in two parts, 8 and 4 (11.2). **L-R14**: `harbour_min_years` 100 (7.1, 10.3). **L-R15**: a reason-2 `trade_broken` cites the road ending (9.8). **L-R16**: the harbour glyph at (0, +7) from its quay, amended from (−7, +7) (14.4).
- **Targets** (confirmed by Paul, 2026-12-10): RD6 and RD7 are counted over the worlds that can hold them; the gate result (attackers win about 250 per mille at a dwarven gate against about 320 in the open) is accepted, with DW4's gap restated from 80 to 50 (17.1).

The audit's advisories A1 (`ConflictSubsystem::gate_floored` deleted) and A2 (`RLog::value` reads an omitted value as 0) are closed by the fix round; A3 is this revision.

## Revision notes

- r1 (2026-12-09): first text, from P6-00 r1 and Paul's answers to Q-P6-00-1, -2 and -6 of 2026-12-09, at generator 0.43.0 (P6-01) and schema 20.
- r2 (2026-12-09): Paul's answers to Q-P6-02-1 to 4 recorded as decided (header, 2, 25, readings P-R3, P-R4, P-R6). New: the gate (9.7) for answer 2: the race field `gate_defense_permille` (dwarves 350, others 0, last in the race record), the tuning field `gate_floor_permille` (200), the base graph and the seams `PeoplesGeo::base_graph()` and `RoadsView::gate_floor()`, the battle value `gate` (0 to 6) on kinds 22, 71 and 85 with its clause, reader check R13, invariant 7a, six stats, targets DW4 and DW5, calibration of the dwarves' field, tests 9a, gate golden vectors, a gate witness fixture and hash case witness, readings P-R15 to P-R18. Still schema 21, no DDL. The lead rulings' last sentence now reads "Implementation starts after P6-01 merges."
- r3 (2026-12-11, as built): the lead rulings L-R7 to L-R16, R-H1, R-H2, the rulings on I-17 and D-2, and the target restatements confirmed by Paul on 2026-12-10, written into the clauses they amend (3.1, 3.3, 6.2, 6.4, 7.1, 7.3, 7.5, 8, 9.3, 9.4, 9.6, 9.7, 11.1, 11.2, 13.1, 13.2, 14.1, 14.4, 16, 17.1); new 9.8 (trade lost with the roads), 17.4 (calibrated values and results), the field `harbour_min_years`, the value `opener` on 142, reading P-R19, readings in other specs, and 27. The calibrated values of `history.roads` and `border_friction` 440 (10.3). The engineer's readings I-1 to I-23 where they fix the rule, the integration readings G-1 to G-15 and the test writer's readings where they fix a test or a reference. The race fields follow `delving_permille` (10.2). Closes the audit's A3.

## 27. Open after P6-02

1. **Road links are straight lines** between region seeds, so a road can cross a bay on the map and roads are faint at scale 1 (world critic F3). P6-03 replaces the links with polylines.
2. **The sea is thin** (world critic F6): in sixteen worlds two sea routes, seven landfalls, and 17 of 29 voyages that find an empty shore with nothing after.
3. **The abandonment rate** (world critic F10): 134 of 226 roads abandoned in sixteen worlds, 25 within 100 years.
4. **Trade lost with the roads that cites no ending**: 28 of 60 reason-2 trade closings cite no 148, because reach was lost another way (a conquest, or a third pair's road; 9.8).
5. **Audit A4**: the cost of `towns_of` (a scan of every settlement) and `largest_town` per region, so `pass_roads` costs civilizations × pass borders × settlements per pass, and each search rebuilds two region-sized vectors; watch the 2048 and 12,000-year cases.
6. **The geo fixture roots' `roads.toml`**: the tests notes record the open reading that the `geo` and `geo-small` roots keep the values from before calibration; the files at r3 hold the calibrated values (10.3), and whether those roots should follow the shipped tuning or keep their own is not ruled.
7. Validation's findings: see `docs/reviews/p6-02-roads-passes-sea-validation.md`.
