# P6-03 Road network

Status: **r2, as built, 2026-12-13.** The first derivation stage of phase P6 (`p6-00-derivation-polish-overview.md` 3.1 row "P6-03 Road network", 5.1 to 5.7). Baseline: generator **0.44.0** (P6-02), schema 21, world report v3, history report v23, 148 event kinds, 161 streams, twenty `world-hashes.sh` cases. This stage is generator **0.45.0**, schema **22** (one new table), world report **v4**, history report v23 unchanged, 148 event kinds, **162** streams. It changes no history byte (overview 5.2). r2 describes the code at 3f045060 with the lead rulings L-N1 to L-N9 and R-1 and Paul's answers Q-P6-03-1 to 6 (revision history at the end).

Read: design 4 ("History opens the mountains", "Borders are recorded"), 6 (the `road` row), 7 (levelled ground under roads and paths, roads carved from their polylines, "the roads that once served them"); P6-00 whole; P6-02 r3 (2, 5, 6.4, 7, 8, 13, 14, 15, 27); P1-07 3 (`height_mm`); P1-05 R5 (`walk_area`); P1-02 (layers `water`, `river`; the ocean is one 4-connected body, invariant 8); P1-01 9.1 (`pass.path`); P1-06 (`region_border`, region bounds); P1-00 2.3 (D8 codes); P4-04 (marker drawing in cells). Reviews behind r2: `docs/reviews/p6-03-impl-notes.md`, `p6-03-integration-notes.md`, `p6-03-tests-notes.md`, `p6-03-road-network-audit.md`, `p6-03-viewer-notes.md`, `p6-03-calibration.md`, `p6-03-road-look.md`, `p6-03-road-network-world-critic.md`.

Paul's directions binding here. **2026-12-09** (Q-P6-00-1): roads are built in history, the polylines derived after. **2026-12-11**: "roads cannot cross the sea, can't take a carriage on the water, and in cases like that they should run just on the other side of the beach. I would also suggest that roads might be a little more organic than straight lines, like to avoid a big hill or substantial lake they should bend around them." From his review of the P6-02 maps: "its hard to tell what is a road and what is a river." **2026-12-12** (Q-P6-03-1 to 6, proposals "P6-03 roads: Paul's answers"): the road colour stays; trails shown by default; abandoned roads stay as old roads; a road may cross the regions of its builder and its allies; a typical road 1.1 to 1.3 times the straight line; a bridge of up to about 2.5 km where the two ends have no land route. On two roads side by side: "they should be merged into one road".

## 0. Contents

Part 1 rules (1 to 10), Part 2 data (11, 12), Part 3 schema, reader and checks (13 to 15), Part 4 report and drawing (16 to 19), Part 5 targets and tests (20 to 26), Part 6 carried items, readings, proposals, questions (27 to 31), Open after P6-03 (32), Points for the lead (33).

# Part 1. Rules

## 1. Purpose

History (P6-02) records each road as a building event (142) with its two towns and its path of regions, each sea route as an event (147) between two harbours, and the passes it improved (143). It records no ground. This stage traces each of them as a chain of cells on the 16 m grid: a road keeps to land, climbs gently, bends round hills and lakes, crosses rivers at fords and bridges, crosses ranges along the recorded pass or cut, runs just behind the beach on a coast, keeps to the recorded regions and the land of its builder and allies, and joins the ground of earlier roads, so junctions form and two roads do not run side by side. A road to a town on another land body (an island) bridges at most 2.5 km of lake or sea in a straight line. Each chain is then smoothed into gentle bends. The stage adds trails (Paul's "paths") between neighbouring settlements that no road joins, and traces sea routes over open water. Everything is stored in one table, `road`, read through the library reader `RoadIndex`. The 2D map draws roads as cased lines, trails as dotted lines, sea routes as dashed lines and old roads as broken grey cased lines, by year. Nothing here changes history.

## 2. Terms and inputs

- N the map size; a cell (x, y) has index i = y × N + x; y grows southward. D8 codes and the 8-neighbour order are P1-00 2.3: 0 E (+1, 0), 1 SE (+1, +1), 2 S (0, +1), 3 SW (−1, +1), 4 W (−1, 0), 5 NW (−1, −1), 6 N (0, −1), 7 NE (+1, −1). A step is **orthogonal** (codes 0, 2, 4, 6) or **diagonal** (1, 3, 5, 7).
- Layers read: `elevation` e (i16), `water` (0 dry, 1 river, 2 lake, 3 ocean), `river` (class 0 to 15), `walk_area` (u16; tiers 2 to 4 only, 6.3), `region` (u16). **Land** means `water` ∈ {0, 1}; lakes and the ocean are never land. A **water cell** is one with `water` ≥ 2.
- h(i) = `height_mm(e(i))` (P1-07 3.2): 40 × e on land and lake cells, negative under the sea. g_raw(u, v) = |h(v) − h(u)| × 1000 div R (4.2), the grade of a step in per mille.
- **Beach cell**: a land cell with an ocean cell among its 8 neighbours. **Coast cell at sea**: an ocean cell with a non-ocean cell among its 8 neighbours.
- **Corner rule**: a diagonal step from (x, y) to (x + dx, y + dy) has the two corner cells (x + dx, y) and (x, y + dy). For a land step it is forbidden when both corner cells have `water` ≠ 0. For a step between two ocean cells it is forbidden when both have `water` ≠ 3.
- **Land bodies**: labelled once per world before any trace. Scan cells in ascending index; each unlabelled land cell starts a breadth-first fill (bodies numbered 1, 2, …) over 8-neighbour steps onto land cells, a diagonal step refused by the land corner rule. Water cells have body 0.
- Inputs from history: the stage reads the rows the pipeline committed in the same run (the history tables as written, byte for byte, and `StageContext::region_controls()` and `relations()`), not a reader over the file (reading I-1; see audit D2 in 32). Tables used: `region` (bounds), `region_border`, `pass` (`path`), `settlement` (x, y, `region`, `founded_year`, `ruined_year`, `ruin_event`), `site` (kind 10 harbours: quay x, y), `region_control`, `relation` rows `road`, `sea_route` and `alliance`, and events 142 and 147 with their participants (`builder`, `partner`, `from`, `to`, the `region` path of a 142 in seq order, the two `site` of a 147) and the value `motive` of a 142. Roles and values are found by name through the event catalogue.
- E is the history's end year. A settlement **stands** in year Y when `founded_year` ≤ Y and (`ruined_year` is NULL or Y < `ruined_year`).
- `div` is floor division of non-negative values, `floor_div` floor division of signed values; every product of two non-constant terms is a `checked_mul`; every path or piece sum goes through `path_add`, which raises `routes: path cost overflow`.
- **BRIDGE_CLASS** = 3 and **PASS_ROAD_MOTIVE** = 4, constants in `worldgen/derive/routes.hpp` (not tuning). A road cell with `water` 1 is a **river bridge** when `river` ≥ BRIDGE_CLASS, else a **ford**. A water cell of a land row is a **bridge cell** (6.5).

## 3. Place in the pipeline

- A pipeline stage named **`routes`**, after `history`, the last of nine, listed in `meta.stages`; `generate --until history` skips it and `--until routes` is the full run. It runs only when `history` ran in the same run (there is no resume path into `routes`); a world generated with `--until` an earlier stage has an empty `road` table.
- Code: `worldgen/src/derive/` (`routes.cpp` the stage and the tracer, `routes_trace.cpp` the cost grid, search, bridges and `realm_regions`, `routes_smooth.cpp` the smoothing, `routes_trails.cpp` the trail pairs, `routes_points.cpp` the codec, `route_checks.cpp` the reader checks, `routes_internal.hpp`); public `worldgen/derive/routes.hpp` and `worldgen/stages/routes.hpp`; the reader `worldgen/inspect/route_index.hpp` (`src/inspect/route_index.cpp`), the report `src/inspect/routes_report.cpp`, the drawing `src/inspect/routes_draw.cpp`. Tuning: the fixed-id tuning kind **`derive`** (required in every data root, lead ruling L-N3), id `routes`, file `game/data/derive/routes.toml` (11), entering `content_hash`.
- It writes only the table `road`, its `meta.stages` entry and three meta keys (13.4).
- It runs on one thread. Each trace reads the cells of the rows traced before it (9), so the rows are traced in a fixed sequence.

## 4. The cost grid

### 4.1 Wander

A smooth integer field that bends otherwise straight least-cost lines. With s = `wander_cells` and the key K_w = `stream_key(seed, "derive.routes.wander")` (stream 162):

```
v(X, Y) = draw(K_w, 0, X, Y, 0) mod 1001                       X, Y >= 0 lattice coordinates
X = x div s, Y = y div s, fx = x mod s, fy = y mod s
n(x, y) = ( v(X, Y)     (s - fx)(s - fy) + v(X + 1, Y)     fx (s - fy)
          + v(X, Y + 1) (s - fx) fy      + v(X + 1, Y + 1) fx fy ) div (s * s)          0..1000
wander(i) = wander_permille * n(x, y) div 1000
```

`draw` is P3-02's `history::draw` (w0 = 0 here; the smoothing draws with w0 = 1, 9.5). The lattice may run one beyond the map edge; its draws are keyed like any other. Example: s = 8, (x, y) = (10, 3), v(1, 0) = 0, v(2, 0) = 1000, v(1, 1) = 0, v(2, 1) = 1000: fx 2, fy 3, n = 16000 div 64 = 250.

### 4.2 Step cost

For a step u → v of a land trace (roads and trails), with `shared` = whether v is a shared cell of the trace (9.2) and `steep` = whether the step is steep (6.3):

```
L = 5 (orthogonal) or 7 (diagonal);   R = 16000 (orthogonal) or 22627 (diagonal)      mm of run
g_raw = |h(v) - h(u)| * 1000 div R
g = min(g_raw, grade_cap_permille)
base = L * (1000 + g * g * 1000 div (G * G))                    G = grade_ref_permille
wd = shared ? wander(v) * shared_wander_permille div 1000 : wander(v)        (J1)
F = 1000 + (v is a beach cell ? shore_permille : 0) + wd
river = water(v) = 1 ? (river(v) >= BRIDGE_CLASS ? bridge_cost : ford_cost) : 0
c = base * F div 1000 + river
c = c * shared_permille div 1000           if shared
c = c * steep_factor                       if steep (tiers 2 to 4)
c = c * steep_factor                       at tier 4 when region(v) is in neither P nor the realm land (6.3)
w(u, v) = c
```

`step_cost(u, v, shared, steep)` computes c up to the steep factor; tier 4's factor is applied by the search.

For a step of a sea trace (7): base = L × 1000, F = 1000 + (v is a coast cell at sea ? `sea_shore_permille` : 0) + wander(v) (no J1), river 0, the shared factor as above, no steep factor.

Every w ≥ 500, so a least-cost path never repeats a cell (bridge moves aside, 6.5).

Worked examples (G 100, `shore_permille` 1500, wander 150, no river): an orthogonal step from e 1000 to e 1040, not shared: g = 100, base = 10000, F = 1150, w = 11500; onto a beach cell: F = 2650, w = 26500; on a shared cell with `shared_wander_permille` 0: F = 1000, w = 10000 × 650 div 1000 = 6500 (7475 with `shared_wander_permille` 1000). A flat diagonal step with wander 0: 7000.

## 5. The search

Every trace is a single-source, single-target Dijkstra over cells with the integer weights of 4.2 and a move rule (6, 7, 8) that says which steps exist.

- **Key and order.** Each cell carries (d, pred). The source has (0, −1). Cells are settled once, in ascending (d, cell index), from a binary heap keyed on (d, cell index).
- **Update.** When u is settled, each neighbour v in the 8-neighbour order that the move rule allows is offered (d_u + w(u, v), u); then, for a road with bridges (6.5), its bridge moves in ascending direction code. v takes an offer when (d, pred) is lexicographically smaller than its own; settled cells take no offer.
- **Result.** The search ends when the target is settled; the path is read back through pred, the straight run of a bridge move inserted between a cell and a predecessor that is not its 8-neighbour, and reversed. The path is defined by the costs alone.
- **Bounds.** The search fails when the heap empties, or when it has settled `max_settled` cells other than the target without settling the target. Each move rule also confines it to a set of cells.

## 6. Roads

### 6.1 Which roads

One row for each `road_built` (142) event, kind 1 (**road**) for motives 1, 2 and 3 and kind 2 (**pass road**) for motive 4. Source: the `from` town's cell a; target: the `to` town's cell b. P = (P_0, …, P_m) the event's `region` participants in seq order; P_0 holds the from town and P_m the to town. idx(r) = the position of region r in P, −1 when r is not in P.

### 6.2 Works and end cells

For each k in 0 to m − 1, the border b_k = the `region_border` row of (P_k, P_{k+1}) (either order; none when no row) gives works cells by its natural class:

| Class of b_k | Works cells |
| --- | --- |
| walk (`walk_pairs` > 0) | none |
| pass (`walk_pairs` = 0, `pass_id` > 0) | the cells of `pass.path` of that pass whose region is P_k or P_{k+1} |
| closed (`walk_pairs` = 0, `pass_id` = 0) | the land cells of P_k or P_{k+1} within Chebyshev distance `cut_radius` of (`low_x`, `low_y`) (the cut) |

**End cells**: the land cells within Chebyshev distance `end_radius` of a or b. A cell is **special** when it is a works or an end cell.

### 6.3 Realm land, ground cells, allowed cells, order and tiers

- **Realm land** (lead ruling L-N7, Paul's Q-P6-03-4): with Y = the 142's year and c = its `builder`, C = {c} and every civilization at the other end of a `relation` row of kind `alliance` with c at either end, `since` ≤ Y and (`until` NULL or Y < `until`). Vassal bonds do not count (Paul: "lets leave it as it is"). The realm land is the set of regions r with a `region_control` row (r, from, to, civ) with civ ∈ C, `from_year` ≤ Y and (`to_year` NULL or Y < `to_year`); empty when c < 1. Library: `derive::realm_regions(control, relations, builder, year)`, ascending ids.
- **Ground cells** (lead ruling L-N9): with `shared_ground` = 1, the cells (land and bridge cells) of every row of kind 1 or 2 that comes before this row in the order of 9, ended or not, as stored (smoothed). With `shared_ground` = 0 there are none.
- **Allowed cells**, tiers 1 to 3: a land cell (inside the box at tier 3) whose region is in P or the realm land, or which is a ground cell. A **foreign** cell is an allowed cell whose region is in neither; it can only be a ground cell, so a road leaves its regions only onto an earlier road and comes back from it. Tier 4: every land cell.
- **Order**, tiers 1 and 2: a step u → v (or a bridge from takeoff u to landing v) is in order when u or v is foreign, or region(u) or region(v) is realm land, or idx(region(v)) ∈ {idx(region(u)), idx(region(u)) + 1}. With empty realm land and no ground cells this is r1's rule.
- **Soundness** (tiers 2 to 4): a step u → v is sound when v is special, or walkable(v) and g_raw(u, v) ≤ `grade_max_permille`, where walkable(v) = `walk_area`(v) > 0, or (`shared_walk` = 1 and v is a shared cell) (J2). A step that is not sound is **steep**.

The road is traced with the first tier that finds a path:

| Tier | Cells | Move rule (besides land, the corner rule and `max_settled`) | Steps |
| --- | --- | --- | --- |
| 1 strict | allowed cells | in order | allowed only when v is special or g_raw ≤ `grade_max_permille` (L-N1: `walk_area` is not read); never steep |
| 2 relaxed | allowed cells | in order | every step; a steep step costs × `steep_factor` |
| 3 open | allowed cells inside the box: the union of the bounds of the regions of P, grown by `tier3_margin` cells on each side, clipped to the map | none | as tier 2 |
| 4 whole map | every land cell | none | as tier 2, and a step onto a cell whose region is in neither P nor the realm land costs × `steep_factor` again; stored as **trace 3** |
| 0 none | | | the row is stored with `cells` 0 and no points |

Before tier 1: if body(a) = 0 or body(b) = 0 the row is tier 0 with no search; if body(a) ≠ body(b) and `bridge_cells` = 0 it is tier 0; if body(a) ≠ body(b) and `bridge_cells` > 0, every tier also offers bridge moves (6.5). A road whose two ends share a land body never bridges. A path found at any tier is smoothed (9.5) before it is stored; a trace-3 row whose cells leave the tier-3 box was found at tier 4.

Lakes and the ocean are never entered at any tier except on a bridge (6.5), so a road bends round a lake and never runs over the sea (Paul, 2026-12-11).

### 6.4 Accepted detours

A road may still be much longer than the straight line when the straight line crosses a closed border into a region that is neither on its path nor realm land nor an earlier road (lead ruling L-N4, now rare under L-N7 and L-N9).

### 6.5 Bridges (lead rulings L-N5, L-N8; Paul's Q-P6-03-6)

Only for a road whose two town cells lie on different land bodies (where the ends have no land route; Paul confirmed), never for a trail. B = `bridge_cells` (156 = 2.5 km). From a settled land cell u, for each direction code d = 0 to 7, with prev = u and sum = 0, for j = 1, 2, …, B + 1, c_j = u + j × (DX[d], DY[d]), stopping at the map edge:

1. If c_j is a water cell (lake or sea, mixed): stop when j > B, or (tier 3) c_j is outside the box. Else sum += w_j, w_j = L × 1000 + `bridge_cost` (L 5 or 7 by d), × `shared_permille` div 1000 when c_j is a shared cell, × `steep_factor` at tier 4 when region(c_j) is in neither P nor the realm land (an ocean cell has region 0); prev = c_j; continue.
2. Else (a land cell v = c_j): when j ≥ 2, body(v) ≠ body(u), v is an allowed cell of the tier, the step is in order from u to v (tiers 1 and 2), and at tier 1 v is special or g_raw(prev, v) ≤ `grade_max_permille`: offer v with weight sum + w(prev, v), w the tier's ordinary step weight (4.2, with soundness and tier 4's factor) from the last water cell, and predecessor u. Stop in any case.

No corner rule applies on the run (entry, along, landing). A run of a river cell at j = 1, or longer than B, offers nothing. An islet between the two ends may serve as a stepping stone. When the chain read back holds a cell twice (two bridges over one water cell), that tier fails and the next runs. A town further than B cells of water from any other body keeps its row at tier 0 (counted in `roads_by_trace`).

## 7. Sea routes

One row for each `sea_route_opened` (147) event, kind 4 (**sea route**). Source: the from harbour's quay cell (`site.x`, `site.y` of the first `site` participant); target: the to harbour's quay cell. Move rule: from the land source only to an 8-neighbouring ocean cell; between two ocean cells with the ocean corner rule; from an ocean cell to the target when it is an 8-neighbour (the first and last steps keep no corner rule). No box beyond `max_settled`. A sea route has trace 1, or trace 0 if the search fails. When the two quays are the same cell the row holds that one cell. Sea routes are not smoothed.

## 8. Trails

### 8.1 Pairs

A pair (s, t) with s < t (settlement ids) is a **candidate** when all hold:

1. their standing intervals overlap by at least one year: max(f_s, f_t) < min(u_s, u_t), f the `founded_year`, u the `ruined_year` or E + 1 when NULL;
2. `region`(s) = `region`(t), or the two regions share a `region_border` row with `walk_pairs` > 0;
3. o(s, t) = 5 × max(|dx|, |dy|) + 2 × min(|dx|, |dy|) ≤ 5 × `trail_max_cells`;
4. no row of kind 1 or 2 has {`from_settlement`, `to_settlement`} = {s, t}.

Candidates are taken in ascending (o, s, t). A candidate is traced when s and t each have fewer than `trails_max` traced trails; when the trace finds a path the trail is stored and both counts rise; when it fails the pair is dropped with no row and counted in meta `routes.trails_untraced` (13.4).

### 8.2 Trace

Tier 1 of 6.3 only, with P = (`region`(s)) or (`region`(s), `region`(t)), no works cells, the end cells of s and t, no realm land, the ground cells of every road row (all of them precede every trail) when `shared_ground` = 1, no bridge, and every cell within Chebyshev distance `trail_margin` of the box spanned by the two settlement cells. A trail between two land bodies fails. The chain is smoothed (9.5) with the trail's smaller offsets.

### 8.3 Years

`built_year` = max(f_s, f_t); `ended_year` = min(`ruined_year`(s), `ruined_year`(t)) over those not NULL, NULL when both stand at E; `ending_event` = the `ruin_event` of the settlement whose `ruined_year` is `ended_year` (the smaller id when both fell that year), 0 when open. `built_event` 0, `builder` 0, `partner` 0. A trail is drawn and counted only while both settlements stand.

## 9. The network: order, shared cells and smoothing

### 9.1 Order

Rows are traced in this order and get their ids in the same order, starting at 1:

1. **Roads and sea routes**, one sequence in ascending building event id (142s and 147s interleaved).
2. **Trails**, in the order of 8.1.

### 9.2 Shared cells

After a row is traced and smoothed, its cells are marked in a mask by cell: bit road for rows of kinds 1 and 2, bit trail for kind 3, bit sea for kind 4 (rows of trace 0 mark nothing). A cell is **shared** for a road or pass road when it has the road bit, for a trail when it has the road or trail bit, for a sea route when it has the sea bit. The ground cells of 6.3 are the cells with the road bit. The mask ignores years: a later road reuses an abandoned bed (the ground stays levelled, design 7). The shared discount (`shared_permille`), J1 (no wander on a shared cell at `shared_wander_permille` 0) and J2 (a shared cell is walkable) draw a later road onto an earlier one where their ways run together; L-N9 lets it ride an earlier road through land it could not otherwise enter.

### 9.3 Near field (roads only)

With R = `near_cells` > 0, a cell is **near** for a road when a cell of an earlier row of kind 1 or 2 lies within Chebyshev distance R of it. Only the smoothing of roads reads it (9.5 S6); the search does not.

### 9.4 Where smoothing runs (lead ruling L-N6)

For a road (the tier that found it, before tier 4 is stored as 3) and for a trail, the found chain c[0..m−1] is replaced by `smooth_land(grid, rule, c, shared, tuning, K_w)` before it is stored and marked. With N = `smooth_cells` = 0, or m < 3, the chain is returned unchanged, so `smooth_cells` 0 reproduces the unsmoothed rows byte for byte. Tier-0 rows and sea routes are not smoothed. Smoothing never changes `trace`.

### 9.5 The smoothing rules

Notation: orig(x) = the position of cell x in c, or −1; cell (x, y) as a point is (256 x, 256 y) (FP = 256); `octile5(dx, dy)` = 5 max(|dx|, |dy|) + 2 min(|dx|, |dy|); cheb the Chebyshev distance; P = `smooth_pull_cells`, A = `smooth_offset_permille`, X = `smooth_cost_permille`; "open" = tier 3 or 4. **cell_ok(v)**: v is land, inside the rule's box (tier 3, trails), and (tier 4, or region(v) in P or the realm land, or v is a ground cell with orig(v) ≥ 0). line(x, y) for cells x ≠ y: D = cheb(x, y), dx, dy the offsets; for k = 0..D the cell (x.x + floor_div(2 k dx + D, 2 D), x.y + floor_div(2 k dy + D, 2 D)).

**S1 Fixed positions.** i is fixed when i = 0 or i = m − 1; or c[i] is a water cell (a bridge), and then also i − 1 and i + 1; or c[i] is a shared cell. River and works cells are not fixed.

**S2 Spans.** The result starts as [c[0]]; occ starts as every cell of c. Walk b = 1..m − 1; at each fixed b with previous fixed a (a = 0 at the start): if b − a ≥ 2 the span (a, b) is smoothed (S3, then S7 at level 0), appending its cells after c[a] up to c[b]; else c[b] is appended. Then S8.

**S3 Key positions of a span (a, b).** w(u, v) = the search's weight at the row's tier: tier 1 `step_cost(u, v, shared(v), false)`; tiers 2 to 4 `step_cost(u, v, shared(v), !sound)` with 6.3's soundness (J2), × `steep_factor` at tier 4 when region(v) is in neither P nor the realm land. W[k] = the sum of w(c[t−1], c[t]) for t = a+1..k (W[a] = 0). keys = [a]; i = a; while i < b: candidates in this order: b if b − i ≤ P; then i + k N for k = floor(P / N) down to 1, each only if i + k N < b. The first candidate j whose line(c[i], c[j]) is valid (S6 with i, j) and whose cost satisfies cost × 1000 ≤ (W[j] − W[i]) × (1000 + `smooth_pull_permille`) (exact, 128 bits) is the next key; if none, the next key is min(b, i + N).

**S4 Control polygon** for a mode in {2, −2, 1, −1, 0, CLAMP}, over a key list. amax0 = N × 256 × A div 1000, for a trail × `smooth_trail_permille` div 1000. count = 0, negative = false. For each consecutive key pair (K, K') with cells (px, py), (qx, qy), dx = qx − px, dy = qy − py: append the key point (256 px, 256 py); oct = octile5(dx, dy); parts = max(1, (oct + (5 N) div 2) div (5 N)); if parts = 1 and 2 oct ≥ 5 N then parts = 2; seg = min(oct div parts, 5 N); amax = amax0 × seg div (5 N); lo = amax div 2; len = max(1, isqrt(dx² + dy²)); from = c[K]; last = idx(c[K]) and end = idx(c[K']) (not open). For r = 1..parts − 1:
- bx = 256 px + floor_div(r × 256 dx, parts), by likewise; (X, Y) = (floor_div(bx + 128, 256), floor_div(by + 128, 256));
- mag = lo + pick(draw(K_w, 1, X, Y, 0), amax − lo + 1); d1 = draw(K_w, 1, X, Y, 1); if count = 0 then negative = (pick(d1, 2) = 1), else if pick(d1, 4) ≠ 0 then negative = not negative; count += 1; o = −mag if negative else mag (the draws are made in every mode);
- place(off) = (clamp(bx + floor_div(−dy × off, len), 0, 256 (N_map − 1)), clamp(by + floor_div(dx × off, len), 0, 256 (N_map − 1)));
- modes 2, −2, 1, −1, 0: the point place(floor_div(o × mode, 2));
- CLAMP: for off in o, −o, floor_div(o, 2), floor_div(−o, 2), 0 in order: pt = place(off), cell = the cell of pt (rounded as (X, Y)); off = 0 is accepted outright; another off is accepted when side_ok(from, cell): every cell x of line(from, cell) after its first (just cell when from = cell) has cell_ok(x), is not foreign (tiers 1 to 3), has orig(x) ≥ 0 or (`water` 0, not beach, not shared), and when not open and region(x) is not realm land, idx(x) ≥ cur and (end < 0 or idx(x) ≤ end), cur starting at last and becoming idx(x). On acceptance with off ≠ 0, last = cur; on any acceptance from = cell; the point is pt.
After the last pair append the last key point; key_at[k] = the polygon index of key k.

**S5 Curve** of polygon pieces j0..j1, with optional outer points B (before) and A (after). For piece j (V_j → V_{j+1}): chord(j) = max(1, octile5(V_{j+1} − V_j)); pv = V_{j−1} if j > 0, else B if given; nx = V_{j+2} if j + 1 is not the polygon's last index, else A if given. m0 = V_{j+1} − V_j when pv is none, else floor_div((V_{j+1} − pv) × chord(j), dp + chord(j)), dp = max(1, octile5(V_j − pv)); m1 = V_{j+1} − V_j when nx is none, else floor_div((nx − V_j) × chord(j), chord(j) + dn), dn = max(1, octile5(nx − V_{j+1})), per coordinate. S = 4 (max(|dX|, |dY|) div 256 + 1), dX, dY = V_{j+1} − V_j. For s = 0..S (s = 1..S for every piece after the first): h00 = 2s³ − 3s²S + S³, h10 = s³ − 2s²S + sS², h01 = −2s³ + 3s²S, h11 = s³ − s²S; per coordinate num = h00 V_j + h10 m0 + h01 V_{j+1} + h11 m1, cell = clamp(floor_div(num + 128 S³, 256 S³), 0, N_map − 1); push the cell. push(c): if the list is not empty and cheb(last, c) > 1, first push_one each interior cell of line(last, c) in order; then push_one(c). push_one(c): nothing if c equals the last cell; else if c is already in the list at position p, truncate the list to 0..p; else, while the list has at least 2 cells and cheb(second-to-last, c) ≤ 1, remove the last cell; append c.

**S6 Validity** of a piece q[0..L] replacing positions i..j (q[0] = c[i], q[L] = c[j]). For every p = 1..L: cell_ok(q[p]); if p < L: refuse when occ holds q[p] and not i < orig(q[p]) < j, and refuse a new cell (orig = −1) that is a water cell, a beach cell, a shared cell, or (a road with R > 0) near (9.3); the step u = q[p−1] → v = q[p]: refused by the land corner rule; when not open refused unless in order (6.3); accepted when orig(u) ≥ 0 and orig(v) = orig(u) + 1; otherwise accepted only when v is special or g_raw(u, v) ≤ `grade_max_permille` (a new step is never steep, `walk_area` is not read). Then: wet = the cells of q[1..L] with `water` 1 and wet_b those with river class ≥ BRIDGE_CLASS, twet and twet_b the same over c[i+1..j]; refuse when wet > twet or wet_b > twet_b; cost = Σ w(q[p−1], q[p]) (S3's w); refuse unless cost × 1000 ≤ (W[j] − W[i]) × (1000 + X), exact.

**S7 Pieces** chunks(keys, level). T = max(1, N div 2), F = max(2, N div 4). At entry: B = the point of the built result's cell at index |result| − 1 − T if |result| > T + 1, else index 0, given only when |result| ≥ 2; A = the point of c[min(m − 1, keys.back() + T)], given only when keys.back() < m − 1. Polygons are built when first needed, per mode, over this call's whole key list. For k = 0..|keys| − 2, i = keys[k], j = keys[k+1], outer = (k = 0 or k = |keys| − 2), the first of these that accepts or splits ends the piece:
1. level < 2: for the tangent modes joined (B and A as above) then chord (neither; only when outer), and in each for the polygon modes 2, −2, 1, −1, CLAMP (J3): the curve of polygon pieces key_at[k]..key_at[k+1]; accepted when it starts at c[i], ends at c[j] and is valid (S6 with i, j). Acceptance: occ drops c[i+1..j−1] and gains the curve's cells; the curve's cells after c[i] are appended.
2. level = 0 and j − i > N: split with the keys i, i + N, i + 2N, … (< j), j and run chunks(sub, 1).
3. j − i ≤ N: mode 0, joined then chord (both); accepted as in 1.
4. level < 2 and j − i > F: split with the keys i, i + F, … (< j), j and run chunks(sub, 2).
5. Revert: append c[i+1..j].

**S8 Loops.** out = empty. For each cell v of the built chain in order: best = the smallest position q in out of one of v's eight neighbours with q + 4 ≤ |out| and loop_step_ok(out[q], v); when there is one, out keeps positions 0..best; then v is appended. loop_step_ok(u, v): `water` 0 at u and v; the land corner rule; when not open, in order; v special or g_raw(u, v) ≤ `grade_max_permille`. out is the stored chain.

**Guarantees.** Every stored chain still meets W2, W7 and W8, invariants 3 and 4 (no new steep step; a tier-3 chain keeps its box; no new cell on foreign ground). S8 can cut a fixed bridge neighbour or shared cell out with a loop; the ends and the bridge water cells always remain, in order (reading R3-1). Smoothing refuses a map wider than 8192 cells (`routes: smoothing on a map wider than 8192 cells`) and a piece of more than 2^15 steps (`routes: smoothing piece of more than 2^15 steps`).

## 10. Row values

| Column | Kind 1 road, 2 pass road | Kind 3 trail | Kind 4 sea route |
| --- | --- | --- | --- |
| `width` | 2 | 1 | 0 |
| `from_settlement`, `to_settlement` | the 142's `from`, `to` | s, t (s < t) | the 147's `from`, `to` (the harbours' towns) |
| `from_site`, `to_site` | 0, 0 | 0, 0 | the 147's two `site` participants, from first |
| `builder`, `partner` | the 142's `builder`, its `partner` or 0 | 0, 0 | the 147's `builder`, `partner` |
| `built_year`, `built_event` | the 142's year and id | 8.3, 0 | the 147's year and id |
| `ended_year`, `ending_event` | the `road` relation row's `until` and `until_event` (the 148), NULL and 0 while open | 8.3 | the `sea_route` row's `until`, `until_event` |
| `trace` | 0 to 3 (6.3; tier 4 as 3) | 1 | 1, or 0 on a failed search |
| `cells`, `points` | the smoothed chain (13.2), bridge cells included | the smoothed chain | the traced chain |

A row is **in force** in year Y when `built_year` ≤ Y and (`ended_year` is NULL or Y < `ended_year`). A row of kind 1 or 2 with `ended_year` ≤ Y is an **old road** in year Y. Width classes: 0 none (water), 1 trail, 2 road; 3 reserved.

# Part 2. Data

## 11. Tuning `derive.routes` (fixed id `routes` of the kind `derive`; `game/data/derive/routes.toml`)

Fields in this order; the first 26 required, the last three optional with the absent value shown, which gives r1's rule. `RoutesTuning{}` equals the shipped file. The test roots `geo`, `geo-small` and `worldgen/tests/data/routes` keep r1's interim values (`grade_max_permille` 280, `wander_cells` 8, `wander_permille` 300), `bridge_cells` 8, smoothing off and the optional fields absent, so their rows are the unsmoothed rows of the earlier rules.

| Field | Type | Shipped | Test roots | Meaning |
| --- | --- | --- | --- | --- |
| `grade_ref_permille` | int(10, 1000) | 100 | 100 | the grade at which a step costs twice a flat one |
| `grade_cap_permille` | int(100, 5000) | 2000 | 2000 | grades above this cost as this |
| `grade_max_permille` | int(10, 2000) | 360 | 280 | the largest grade of a tier-1 step and of a sound step (calibration: 280 gave 78% tier 1) |
| `shore_permille` | int(0, 10000) | 1500 | 1500 | surcharge on a beach cell |
| `ford_cost` | int(0, 1000000) | 4000 | 4000 | surcharge on a ford cell |
| `bridge_cost` | int(0, 1000000) | 12000 | 12000 | surcharge on a river bridge cell and on each bridge water cell |
| `wander_cells` | int(2, 64) | 16 | 8 | lattice spacing of the wander field |
| `wander_permille` | int(0, 1000) | 900 | 300 | its largest surcharge |
| `shared_permille` | int(100, 1000) | 650 | 650 | factor on a shared cell |
| `steep_factor` | int(1, 100) | 8 | 8 | factor on a steep step (tiers 2 to 4) and on tier 4's cells outside P and the realm land |
| `cut_radius` | int(0, 32) | 6 | 6 | cells round a cut's low point |
| `end_radius` | int(0, 8) | 2 | 2 | cells round a town that any step may enter |
| `tier3_margin` | int(0, 1024) | 64 | 64 | growth of the tier-3 box |
| `sea_shore_permille` | int(0, 10000) | 500 | 500 | surcharge on a coast cell at sea |
| `trail_max_cells` | int(1, 4096) | 160 | 160 | the largest trail distance (o div 5; 2.56 km) |
| `trails_max` | int(0, 8) | 3 | 3 | trails per settlement |
| `trail_margin` | int(0, 1024) | 32 | 32 | growth of a trail's box |
| `max_settled` | int(1024, 67108864) | 4194304 | 4194304 | cells one search may settle |
| `bridge_cells` | int(0, 160) | 156 | 8 | the longest bridge in water cells (6.5); 0 = off |
| `smooth_cells` | int(0, 64) | 24 | 0 | N, spacing of the side points; 0 = smoothing off |
| `smooth_pull_cells` | int(0, 1024) | 256 | 256 | P, the longest straight pull in traced positions |
| `smooth_pull_permille` | int(0, 1000) | 50 | 50 | the extra cost a straight pull may add |
| `smooth_offset_permille` | int(0, 500) | 350 | 250 | A, the largest side offset in per mille of N |
| `smooth_trail_permille` | int(0, 1000) | 800 | 800 | a trail's offsets in per mille of a road's |
| `smooth_cost_permille` | int(0, 1000) | 200 | 200 | X, the most a smoothed piece may cost above its traced cells |
| `near_cells` | int(0, 16) | 2 | 0 | R of 9.3; 0 = off |
| `shared_wander_permille` | optional int(0, 1000), absent 1000 | 0 | absent | J1: share of the wander term kept on a shared cell |
| `shared_walk` | optional int(0, 1), absent 0 | 1 | absent | J2: a shared cell is walkable at tiers 2 to 4 |
| `shared_ground` | optional int(0, 1), absent 0 | 1 | absent | L-N9: earlier road cells are allowed ground at tiers 1 to 3 |

Bounds give the loader's form `'derive.routes.<field>' is <v>; expected an integer from <lo> to <hi>`. Data checks: `routes_costs`, `ford_cost <a> is above bridge_cost <b>`; `routes_smoothing` (audit A3), when `smooth_cells` > 0 and `smooth_pull_cells` > 16 × `smooth_cells`: `smooth_pull_cells <P> is above 16 times smooth_cells <N>` (`smooth_cells` 0 accepts any `smooth_pull_cells`). The old name `lake_bridge_cells` is refused as an unknown field.

**Range of w.** At the bounds: base ≤ 7 × (1000 + 5000² × 1000 div 10²) < 1.8 × 10^9, F ≤ 12000, so a step before its factors is below 2.2 × 10^10; with `steep_factor` applied twice (tier 4) w < 2.2 × 10^14 (< 2^48); a bridge water cell weighs at most (7000 + 10^6) × 100. Path and piece sums go through `path_add` (`routes: path cost overflow`); S3's pull test and S6's cost cap compare exactly in 128 bits. With the shipped values a step weighs at most (7 × 401000 × 3400 div 1000 + 12000) × 8 × 8 < 2^30.

## 12. Streams

| # | Stream | draw(key, w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 162 | `derive.routes.wander` | (0, X, Y, 0), X and Y lattice coordinates | 4.1 |
| 162 | (same key) | (1, X, Y, 0) side magnitude and (1, X, Y, 1) side turn, (X, Y) the anchor cell of a side point | 9.5 S4 |

One stream, appended after the 161st (overview 5.1). w0 separates the two uses; the hash input is the whole tuple. No other draw: tiers, trail pairs, bridges and ties are decided by integers alone.

# Part 3. Schema, reader and checks

## 13. Schema 22

### 13.1 DDL (hard rule 7)

```sql
CREATE TABLE road (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, width INTEGER NOT NULL,
  from_settlement INTEGER NOT NULL, to_settlement INTEGER NOT NULL,
  from_site INTEGER NOT NULL, to_site INTEGER NOT NULL,
  builder INTEGER NOT NULL, partner INTEGER NOT NULL,
  built_year INTEGER NOT NULL, built_event INTEGER NOT NULL,
  ended_year INTEGER, ending_event INTEGER NOT NULL,
  trace INTEGER NOT NULL, cells INTEGER NOT NULL, points BLOB NOT NULL) STRICT
```

(one line in the code, `DDL_ROAD`). Rows are inserted in ascending `id`. The table is created in every world, empty unless `routes` ran; the empty world grows from 55 to 56 pages (229,376 bytes). `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` are **22**; readers refuse 21 (`world schema version 21, this build reads 22`). `docs/specs/schema.md` is at version 22. Codes: `kind` 1 road, 2 pass road, 3 trail, 4 sea route; `width` 0 to 2; `trace` 0 to 3.

### 13.2 `points`

A chain code, exactly these bytes:

1. n = the number of cells, as an unsigned minimal LEB128 varint (n = 0 is the single byte 0x00).
2. When n > 0: x_0 and y_0 of the first cell, each an unsigned minimal LEB128 varint.
3. When n > 1: n − 1 D8 codes (the step from each cell to the next, each to an 8-neighbour), packed two per byte, the first code of each pair in the low nibble; when n − 1 is odd the last byte's high nibble is 0.

A bridge of j water cells is j + 1 equal steps, so every step stays an 8-neighbour step. Example: cells (10, 5), (11, 5), (12, 6), (12, 7) give the blob `04 0A 05 10 02`. An empty chain (trace 0) is `00`.

### 13.3 Library functions (`worldgen/derive/routes.hpp`, pure)

`encode_points`, `decode_points` (refuses a non-minimal varint, a code above 7, a first cell or a step outside the map, a non-zero padding nibble and trailing bytes), `wander_at`, `build_cost_grid`, `step_cost`, `sea_step_cost`, `step_grade`, `trace_land(grid, LandRule, from, to, SharedCells, tuning)`, `trace_sea`, `smooth_land(grid, rule, cells, shared, tuning, key[, SmoothStats*])`, `trail_candidates`, `octile5`, `realm_regions`, `road_table_problem`, `routes_tuning_from`. `LandRule` holds the tier, `idx` by region, the box, works and end cells, `bridge` and the land bodies, the trail flag, `realm` by region and the `ground` mask; `SharedCells` holds the mask, its bits and (roads) the near field. Constants `BRIDGE_CLASS`, `PASS_ROAD_MOTIVE`, `BRIDGE_CELLS_MAX` 160, `ROAD_KIND_*`, `SHARED_ROAD` 1, `SHARED_TRAIL` 2, `SHARED_SEA` 4, and the meta keys below.

### 13.4 Meta keys (lead rulings L-N2, L-N8, L-N9)

Written by `routes` with every other meta key in ascending key order, canonical decimal, through `StageContext::set_meta_integer`:

| Key | Value | Read by |
| --- | --- | --- |
| `routes.bridge_cells` | the run's `bridge_cells` | W7 (B_r); absent = 0; above 160 or not canonical = `meta_value_invalid` |
| `routes.shared_ground` | the run's `shared_ground` (0 or 1) | W8; absent = 0; any other text = `meta_value_invalid` |
| `routes.trails_untraced` | the candidate pairs of 8.1 whose trace failed | report v4; missing or invalid in a world that ran `routes` = `meta_value_invalid` |

The readers never read the tuning present when they run.

## 14. `RoadIndex` (`worldgen/inspect/route_index.hpp`, `src/inspect/route_index.cpp`)

```cpp
struct RoadRow {
    std::int64_t id; int kind; int width;
    std::int64_t from_settlement, to_settlement, from_site, to_site, builder, partner;
    std::int64_t built_year, built_event; std::optional<std::int64_t> ended_year; std::int64_t ending_event;
    int trace; std::vector<std::int32_t> cells;               // decoded, cell indices
};
enum class Crossing : std::uint8_t { none = 0, ford = 1, bridge = 2 };
class RoadIndex {
public:
    static db::Result<RoadIndex> load(const db::WorldReader& world, const history::LoadedHistory* history);
    static RoadIndex from_rows(std::vector<RoadRow> rows, std::int32_t n);  // test seam: no layers, crossing() gives none
    const std::vector<RoadRow>& rows() const;
    const RoadRow* row(std::int64_t id) const;
    std::vector<std::int64_t> in_force(std::int64_t year) const;
    std::vector<std::int64_t> old_roads(std::int64_t year) const;  // kinds 1, 2 with ended_year <= year
    std::vector<std::int64_t> at_cell(std::int32_t cell) const;
    std::vector<std::int64_t> of_settlement(std::int64_t s) const;
    int width_at(std::int32_t cell) const;
    Crossing crossing(std::int32_t cell) const;
    std::int32_t map_size() const;
};
std::vector<std::int64_t> read_layer_values(const db::WorldReader&, std::string_view name);  // as db::Result
```

`load` reads the table, the meta keys of 13.4 and, when the table has rows, the layers `water`, `river` and `region` and, through `history`, the events and tables of 15; it runs `road_table_problem` and returns its first error. `history` may be null only when the table is empty. `crossing(cell)`: for a cell on a row of kind 1 to 3, `bridge` when `water` ≥ 2 (a bridge cell, lake or sea) or `water` 1 with river class ≥ BRIDGE_CLASS, `ford` when `water` 1 below it, else `none`. The per-cell index is a sorted vector of (cell, id) pairs; no unordered container. Every consumer (world report, `render`, the viewer, the 3D track) loads through it, so every consumer gives the same first error (reading N-R4). The history readers do not read `road`.

## 15. Reader checks (`road_table_problem`, `worldgen/src/derive/route_checks.cpp`)

Rows in id order, checks in this order per row, the first failure returned with the prefix `road: `. B_r and the ground switch come from meta (13.4).

| # | Check | Message |
| --- | --- | --- |
| W1 | ids 1, 2, … with no gap; `kind` 1 to 4; `width` the kind's; `trace` 0 to 3, 1 for a trail, 0 or 1 for a sea route | `row r<id> has a bad code` |
| W2 | `points` decodes with n = `cells`; `cells` = 0 exactly when `trace` = 0; no cell twice | `row r<id> has bad points` |
| W3 | kinds 1, 2: `built_event` is a 142 of year `built_year` whose `from`, `to`, `builder` and `partner` (0 when absent) are the row's; kind 2 exactly when its `motive` is 4; `ended_year`, `ending_event` are its `road` relation row's `until` and `until_event` (NULL and 0 when open); sites 0 | `row r<id> does not fit e<event>` |
| W4 | kind 4: `built_event` is a 147 with the row's `from`, `to`, `builder`, `partner` and its two `site` participants as `from_site`, `to_site`; years and ending as its `sea_route` row | `row r<id> does not fit e<event>` |
| W5 | kind 3: `built_event`, `builder`, `partner`, sites 0; s < t; years and ending as 8.3 | `trail r<id> does not fit its settlements` |
| W6 | every row of kinds 1, 2, 4 before every trail, the k-th of them belonging to the k-th 142 or 147 by event id | `rows out of order at r<id>` |
| W7 | the first cell is the from town's cell (kind 4: the from quay) and the last the to town's (quay); kind 4: every cell but the first and last ocean, the ocean corner rule on every step but the first and last; kinds 1 to 3: every cell land or on a bridge, the land corner rule on every diagonal step whose ends are both off bridges. A **bridge** (kinds 1, 2 only) is a maximal run of consecutive water cells with a chain cell before and after it, both land, at most B_r cells long, and every step from the cell before to the cell after the same (dx, dy); land bodies are not tested | `row r<id> leaves its ground at cell <x>,<y>` |
| W8 | kinds 1, 2 with `trace` 1 or 2: the first cell's region is P_0, the last's P_m; for every land cell (bridge water cells skipped) the region is in P or the realm land (6.3, from the world's `region_control` and `relation` rows with the row's `builder` and `built_year`), or, with `routes.shared_ground` 1, the cell is a cell of a row of kind 1 or 2 read so far; between consecutive land cells the position in P rises by 0 or 1 when both regions are in P and neither cell is foreign or realm land. Kind 3: the same with P = the regions of its two settlements and no realm land | `row r<id> strays from its regions` |

W6 as built (ruling R-1): a non-trail row whose `built_event` is not the next uncovered 142 or 147, or that follows a trail, fails at that row; a 142 or 147 still uncovered when the first trail is read fails at that trail; one still uncovered after the last row fails at `r<rows + 1>`.

What the reader cannot check (optimality, smoothing, tuning bounds, the trail caps, land bodies) is invariant 7's, run by the reference and the property tests.

# Part 4. Report and drawing

## 16. World report v4 (`report`)

Header `# worldgen report v4`. Every v3 line is unchanged. A section **`[routes]`** is appended after the last v3 section when `meta.stages` holds `routes`. Integers only; pQ of a list x of n values sorted ascending is x[(n − 1) × Q div 100], 0 when n = 0.

```
[routes]
roads = <rows of kinds 1, 2>
roads_by_trace = <t0>/<t1>/<t2>/<t3>
pass_roads = <rows of kind 2>
trails = <rows of kind 3>
trails_untraced = <meta routes.trails_untraced>
sea_routes = <rows of kind 4>
road_cells = <distinct cells of kinds 1, 2>
road_cells_shared_permille = <cells of road_cells on two or more rows of kinds 1, 2, x 1000 div road_cells>
road_detour_p50_permille = <p50 of detour over rows of kinds 1, 2 with cells >= 2>
road_detour_p90_permille = <p90 of the same>
road_beach_permille = <beach cells of road_cells x 1000 div road_cells>
fords = <distinct ford cells of kinds 1 to 3>
bridges = <distinct river bridge cells and bridge water cells of kinds 1 to 3>
trail_cells = <distinct cells of kind 3>
settlements_unjoined = <settlements that ever stood and are an end of no row of kinds 1 to 3>
trails_per_settlement_p50 = <p50 over settlements that ever stood of the trails with it as an end>
open_at_end = <roads>/<trails>/<sea_routes in force at E>
points_bytes = <sum of length(points)>
```

detour = len × 1000 div o, len the sum over the row's steps of 5 (orthogonal) or 7 (diagonal), bridge steps included, and o the octile5 distance between its first and last cells (0 when o = 0). A settlement ever stood when `founded_year` ≤ E and (no ruin or `founded_year` < `ruined_year`). Keys with a zero denominator print 0. The text is part of the cross-platform contract.

## 17. Drawing (library; `worldgen/inspect/markers.hpp`, `src/inspect/routes_draw.cpp`)

### 17.1 What is removed

P6-02's straight links: `draw_road_links`, `RoadLinkMarker`, `YearMarkers::roads`, `MARKER_ROAD`, `MARKER_SEA_ROUTE`, their use in the CLI and the viewer (`get_road_links`, `set_road_links`), and their reference code (`p4_markers_reference.py --version 0.44.0` keeps its branch for older golden lines).

### 17.2 The function

```cpp
struct MarkerOptions { ...; bool roads = true; bool trails = true; bool sea_routes = true; bool old_roads = true; };
void draw_routes(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                 const RoadIndex& index, std::span<const std::uint8_t> water, std::int64_t year,
                 const MarkerOptions& options);
```

It draws in cells: cell (x, y) covers output pixels [x k, (x + 1) k) × [y k, (y + 1) k) at scale k. It checks the scale and the buffer and `water` sizes (FatalError as P4-04 4) and draws nothing for an empty table. The CLI's `render --markers` and the viewer call it before `draw_markers`, so every glyph lies above every route.

### 17.3 Colours (Paul's Q-P6-03-1: a light core in a dark case)

| Name | RGB | Use |
| --- | --- | --- |
| `ROUTE_ROAD_CORE` | (250, 236, 196) | road and pass road cells |
| `ROUTE_ROAD_EDGE` | (58, 34, 16) | the road's case on dry cells |
| `ROUTE_BRIDGE_EDGE` | (24, 20, 18) | the case on water beside a road cell on water (a bridge) |
| `ROUTE_TRAIL` | (140, 88, 38) | trail dots |
| `ROUTE_SEA` | (238, 242, 246) | sea route dashes and harbour leads |
| `ROUTE_OLD_ROAD` | (178, 164, 142) | old road cells |
| `ROUTE_OLD_ROAD_EDGE` | (92, 84, 74) | the old road's case, dry and on water |

The near-black case (darker than r1's) keeps a road readable on the warm orange and yellow realm fills (world critic, look round two).

### 17.4 Pixel rules (in this order; a later pass overwrites an earlier one)

A **cased line** of a cell list: mark the listed cells; for each listed cell (list order) and each of its 8 neighbours (order E, SE, S, SW, W, NW, N, NE) inside the image and not listed: on a dry neighbour (`water` 0) the case colour; on a wet neighbour of a listed wet cell (`water` ≠ 0, river included) the bridge case colour; nothing on a wet neighbour of a dry cell; then the core colour on every listed cell. Positions p count a row's cells from 0.

1. **Old roads** (`old_roads`): one cased line of the cells of every row of `old_roads(year)` at positions p with p mod 6 < 4 on dry land and every cell on water, in `ROUTE_OLD_ROAD` with `ROUTE_OLD_ROAD_EDGE` as both cases (broken, cased, and continuous over a bridge).
2. **Sea routes** (`sea_routes`): for each row of kind 4 in force, the cells at positions p with p mod 6 < 4, and at each end cell e the cells e + (0, k) for k = 1 to `SITE_GLYPH_OFFSET` − 1 (6; rows inside the map), in `ROUTE_SEA`, so the route reaches its harbour glyph.
3. **Trails** (`trails`): for each row of kind 3 in force, the cells at even positions p, in `ROUTE_TRAIL`.
4, 5. **Roads** (`roads`): one cased line of the cells of the rows of kinds 1 and 2 in force, each cell once, in `ROUTE_ROAD_CORE` with `ROUTE_ROAD_EDGE` and `ROUTE_BRIDGE_EDGE`.

At scale 1 a road is a line three pixels wide; the case never covers a river beside a road on land, so a river stays visible, and a bridge shows as the core across the water with a near-black case. With every box off nothing is drawn.

## 18. The 2D viewer (as built; `docs/reviews/p6-03-viewer-notes.md`)

- **Map.** `HistoryState` loads `RoadIndex` with the history and the `water` layer, runs `draw_routes` at scale 1 for the shown year and options over a sentinel buffer, and the painted cells form an overlay (signal `routes_changed`) that `LayerMapView::set_route_overlay` writes into its cell tiles, so it scales with the zoom and only changed tiles upload. The overlay lies under every glyph; the dimming mask lies over it (reading V-1). `get_image()` stays the plain image; `get_shown_image()` includes the routes.
- **Markers group.** `Roads` (drawn roads), then `Trails`, `Sea routes` and `Old roads`, all on by default (Paul's Q-P6-03-2 and 3).
- **Key list.** Rows `road` (a cased line icon), `trail`, `sea route`, `old road`, each shown while its box is on.
- **Hover.** At a cell, the first of: a road core or casing cell (the in-force road of smallest id with a core cell at or 8-next to the cell); a drawn trail cell; a drawn sea route cell; an old road cell. Texts: `road from <A> to <B>, built by <realm>[ with <realm>] in <year>` (a pass road adds ` over the pass`); `trail between <A> and <B>, since <year>`; `sea route from <A> to <B>, opened by <realm> with <realm> in <year>`; `old road from <A> to <B>, built by <realm> in <year>, abandoned in <year>`; ` (and <n> more)` when more rows of that class meet there. A settlement's `, roads: <n>` is unchanged.
- **Headless checks.** R0 (amended, `--expect-roads`): the overlay equals `draw_routes` from the check's own `RoadIndex`; the map with markers equals `markers-<E>.png`; the core-cell hover names the towns and builder; with `Roads` off no core or case pixel remains; the road's 142 is in group `roads`. R3 (`--expect-trail`), R4 (`--expect-sea-route`), R5 (`--expect-old-road`). M26: every `markers-<Y>.png` comparison draws `draw_routes` then `draw_markers`. R1, R2, M25 and B22 unchanged. Scan witnesses `trail`, `sea_route_drawn`, `old_road`, `bridge`, `tier2` from the `[routes]` section. Check worlds at 512: seed 90 (main; R0, R3, R5), 272 (vassal and sea; R0), 161 (refuge, exile and sea route, in place of 55; G2, O1, R4).

## 19. The 3D track (told, not specified)

- **Read** `RoadIndex` only. Each row's `cells` is a centre line of 16 m cells; the runtime may smooth it further as it smooths rivers (design 7).
- **Level** the ground under every land cell of every row of kinds 1 to 3 that ever existed, whatever the shown year. `width_at(cell)` gives the class: interim 2 m for a trail (1) and 4 m for a road (2). Sea routes are not ground.
- **Crossings**: `crossing(cell)` names fords and bridges; a run of bridge water cells is one straight span of up to 2.5 km.
- **Old roads** stay levelled. Paul (2026-12-12) wants them shown "as broken down and maybe with their bridges in ruins": a note for the track's road stage, not a rule here (P6-05 may add land marks).
- `gdext-terrain-check` stays green on seed 43; the track adopts roads in its own V3D stage.

# Part 5. Targets and tests

## 20. For later stages and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6-04 sites | ruins and battlefields beside roads; a road through a battle region | `RoadIndex::at_cell`, `of_settlement` |
| P6-05 land marks | "the roads that once served" a sacked or abandoned place; ruined bridges | rows with `ended_year` and the place as an end; `crossing` |
| P6-07 quest hooks | islands whose road stays untraced (tier 0) | rows with `trace` 0 |
| P6-08 plans | a gate where a road or trail meets the footprint; main streets from the entering roads | `of_settlement`, the first and last cells |
| Runtime | built ways through steep ground, road surfaces and bridges, caravans on in-force roads, ships on sea routes | every column |

## 21. Invariants (every seed; property tests and the reference)

1. **Coverage**: every 142 has one row of kind 1 or 2 (2 exactly for motive 4), every 147 one row of kind 4; no other rows of those kinds.
2. **Chains**: every row with cells is 8-connected and simple, starts at its from cell and ends at its to cell (W2, W7).
3. **Ground**: no cell of kinds 1 to 3 is a water cell except on a bridge of a road whose ends lie on different land bodies, at most `bridge_cells` long; every interior cell of kind 4 is ocean; the corner rules hold.
4. **Regions and soundness**: a tier-1 or tier-2 road keeps W8 as amended; every step of a tier-1 road onto a non-special cell has g_raw ≤ `grade_max_permille`; a tier-3 road found at tier 3 lies in its box; no cell of a tier-1 to tier-3 road or a trail is foreign unless it is a cell of an earlier road row; a trail is tier 1.
5. **Tiers**: a row's tier is the first that finds a path (each lower tier fails on the same shared and ground cells); tier 0 only for an end on no land body, ends on different bodies with no bridge within `bridge_cells`, or a search that fails at every tier.
6. **Trails**: the pairs are exactly 8.1's in order; no settlement is an end of more than `trails_max` trails; no trail duplicates a road's two ends.
7. **Optimality** (replayed by the reference): each chain is the result of 5 under its tier's rule with the shared, ground and near cells of the rows before it, then smoothed by 9.5.
8. **Years**: 10 and 8.3; `in_force(Y)` changes only in years of a 142, 147, 148, a founding or a ruin.
9. **History identity** (overview 5.2): every history table, every layer and every table but `road` and `meta` equal 0.44.0's on the same seed and parameters.
10. **Timeline**: for every Y, `in_force(Y)` of kinds 1, 2 and 4 by `built_event` equals `Timeline::roads_at(Y)` by `opened`.
11. **Determinism**: two runs give identical bytes; the result does not depend on the thread count of the earlier stages.

## 22. Targets and calibration

### 22.1 Targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199; also 2048 seeds 0 to 9)

| # | Target | Bound |
| --- | --- | --- |
| RN1 | every 142 and 147 traced (`trace` > 0) | all rows of 200 worlds; a tier-0 row is reported with its seed |
| RN2 | road tiers | tier 1 at least 85% of road rows pooled; tier 3 at most 2% |
| RN3 | no road or trail cell on a lake or the ocean | hard (invariant 3; bridges of 6.5 excepted) |
| RN4 | road detour (16) | per-world `road_detour_p50_permille` median 1080 to 1500; pooled p90 at most 2500 |
| RN5 | shared ground | `road_cells_shared_permille` median 50 to 500 over worlds with at least 2 roads (restated by the lead on 2026-12-13 from 50 to 400: joining side-by-side roads, look rounds three and four, raised it from 327 to 406, 427 and 449) |
| RN6 | coast | `road_beach_permille` median at most 50 |
| RN7 | trails | `trails_per_settlement_p50` median 1 to 3; `settlements_unjoined` at most 15% of the settlements that ever stood, median |
| RN8 | size | the `road` table (pages × page size) at most 2% of the world file at 1024, median; `points_bytes` reported |
| RN9 | time | `generate` seed 0 at 1024, release, three runs: at most 0.44.0's processor time + 3 s; at 2048 + 12 s (overview 7.1) |
| RN10 | bridges | a bridge in at least 80% of the worlds with a road; fords and bridges per road reported |

**Measured values: see `docs/reviews/p6-03-road-network-validation.md`** (validation at code head 91bc06dc: every target met; RN5 406 / 427 / 449 against the restated bound). Paul (Q-P6-03-5): a typical road 1.1 to 1.3 times the straight line is right, with an occasional world above. RN1 reads with L-N8: a road to an island more than 2.5 km out stays tier 0 by rule; validation reports such rows with their seed.

### 22.2 Reported only

Tier counts by motive; rows found at tier 4 (stored 3); bridge rows and bridge lengths; rows with foreign cells (L-N9) and their longest run; old road cells at E; trails per region; side-by-side runs (cells 3 to 10 from an earlier road in runs of at least 10).

### 22.3 Calibration (as done)

One calibration round (`docs/reviews/p6-03-calibration.md`) moved `grade_max_permille` from 280 to 360 for RN2. The wander pair 900/16 was chosen by eye (`p6-03-road-look.md`). The smoothing fields and the switches of J1, J2 and L-N9 come from the look rounds of the impl notes. Every move changes only the `road` table and `meta`.

## 23. Determinism notes (for the auditor)

- Integer arithmetic only; `height_mm` on i16 inputs; grades by floor division; products of variable terms through `checked_mul`; path and piece sums through `path_add`; S3's and S6's cost comparisons exact in 128 bits (`mul_u64_wide`); every division of a possibly negative value is `floor_div`. The Hermite products are bounded by `N_MAX` 8192 and `S_MAX` 2^15 (every weight below 2^47) and both are enforced (9.5).
- One keyed stream (162) with w0 = 0 (lattice) and w0 = 1 (side points), keyed by coordinates; no sequential generator.
- The search's order is the total order (d, cell index) and its update the lexicographic (cost, predecessor) minimum, so the chain is fixed by the costs; neighbours in the 8-neighbour order, then bridge moves by direction code.
- Land bodies are labelled in ascending cell order. `realm_regions` sorts and deduplicates (order-free).
- Traces run in the fixed order of 9 on one thread; the shared mask and near field are vectors by cell, set after each row. The smoothing scratch is reset from touched lists.
- Trail candidates are a vector sorted by (o, s, t); region adjacency from `region_border` rows sorted by (a, b).
- The codec is exact bytes; rows written in id order; no REAL column. Meta keys are written in key order.
- The drawing reads integers from rows and layers; colours are constants; the hover's choice is by smallest id.
- Realm land is taken from the rows history committed in the same run, while W8 recomputes it from the tables; equal because `routes` runs only after `history` in one run (audit D2).
- The meta keys changed inside 0.45.0 (`routes.lake_bridge_cells` became `routes.bridge_cells`, `routes.shared_ground` added; audit D1): a 0.45.0 world made before 3f045060 reads as `bridge_cells` 0 and `shared_ground` 0, so every 0.45.0 golden and hash is recorded from 3f045060 or later.
- No unordered container, no pointer value, no clock, no thread count in any output.

## 24. Tests required

### 24.1 Shards

| Entry | Files |
| --- | --- |
| `worldgen-tests-routes` | `derive_routes_p603_test.cpp`: data, fields, optional fields, the checks `routes_costs` and `routes_smoothing`, codec, reader W1 to W8 on corrupt copies (exact messages), meta keys, report v4, `draw_routes` |
| `worldgen-tests-routes-unit` | `derive_routes_p603_unit_test.cpp`: cost, wander, search, tiers, bridges, realm land, ground, J1 on hand grids |
| `worldgen-tests-routes-golden` | `derive_routes_p603_golden_test.cpp` |
| `worldgen-tests-routes-property-a`, `-b` | `derive_routes_p603_property_a_test.cpp`, `_b_test.cpp`: `roads-small` seeds 0 to 9 at 512; shipped seeds 0 to 9 at 512 |
| `worldgen-tests-slow-routes` | suite `routes-slow` in the property-b and golden files |
| `worldgen-cli-tests-routes` | `cli_routes_test.cpp` |

Adapter `worldgen/tests/derive/p6_03_api.hpp` with `p6_03_api_impl.hpp`; checks `p6_03_checks.hpp` (the C++ port of the reference, smoothing included); engineer smoke test `worldgen/tests/p6_03_engineer_test.cpp`.

### 24.2 Required tests

1. **Data**: every field's bounds and absence; the optional fields' ranges and absent values; `routes_costs`; `routes_smoothing` (161 against 10 refused, 160 accepted, any value with smoothing off); the old name `lake_bridge_cells` refused; `RoutesTuning{}` equal to the shipped file; the kind `derive` required.
2. **Cost**: 4.2's examples; each term alone; J1 (`shared_wander_permille` scales only shared cells); the bound of w.
3. **Wander**: 4.1's example; lattice edges; s = 2 and 64; `wander_permille` 0.
4. **Search**: equal costs (smaller predecessor wins); offer order; `max_settled`; the land and sea corner rules.
5. **Roads**: tier 1 over a walk border, a pass, a cut, by grade only (L-N1); tier 2 when the only link is steep; tier 3 and tier 4; tier 0 for different bodies with `bridge_cells` 0; a lake and a sea bridge, a strait at the `bridge_cells` limit, no trail over water; realm land (builder, ally either end, vassal not counted, alliance and region years) changing tier 3 into tier 1; ground cells (a later road rides an earlier road across a foreign region with `shared_ground` 1, not with 0).
6. **Trails**: each candidate test of 8.1; order and cap; a failed trace counted in meta; years of 8.3.
7. **Network**: a second road joins and leaves the first; the order of 142 and 147 rows; a trail along a road.
8. **Sea**: opposite coasts; one quay shared; a headland.
9. **Smoothing**: `smooth_cells` 0 returns the chain; a grid with smoothing on equals the port; the per-row check (ends and bridge cells kept in order, R3-1).
10. **Reader**: W1 to W8 each by a corrupted copy, first error and message; W8 with a foreign cell on an earlier road under `routes.shared_ground` 1 and 0; bad meta values; schema 21 refused; `RoadIndex` queries at row edges, `width_at`, `crossing`.
11. **Report v4**: `[routes]` on a fixture world, every key, `trails_untraced` from meta; absent under `--until history`.
12. **Drawing**: each pass of 17.4 on a 32 × 24 canvas through `RoadIndex::from_rows`; cased lines and bridge cases; broken old roads; sea leads; scale 3 equals scale 1 scaled; every box off; the FatalErrors.
13. **Property**: invariants 1 to 11 on 24.1's seeds; history identity against `--until history`.

Not covered on its own (tests notes): J2, tier 4's factor with realm land on a hand grid, L-N9's `side_ok` refusal; seed 3 at 2048 only in the reference comparison.

### 24.3 Reference

`worldgen/tests/reference/p6_03_routes_reference.py` recomputes the `road` table from 2 to 10 with its own Dijkstra, wander, bridges, realm land, ground, smoothing and codec, written from the rule text without the C++. Commands: `golden [--check] [--inputs DIR]`, `vectors`, `identity`, `inputs`, `fixture-tuning`, `rows`, `check-world <db> [--tuning shipped|small|DIR] [--cli PATH]` (every row cell for cell, the meta keys and the `[routes]` lines), `selfcheck`. At 3f045060: 0 differences on shipped seeds 0 to 9, 23, 27 and 148 at 1024, seed 3 at 2048 and geo-phrase-512. `p4_markers_reference.py --version 0.45.0` draws 17.4; `p3_data_reference.py` knows the kind `derive`, its optional fields and stream 162.

### 24.4 Fixtures

`roads-small` and `roads-sea` (P6-02) at 512 with the test root's `derive/routes.toml`; hand grids `worldgen/tests/data/routes/grids.txt` (ties, corners, sea corner, coast, lake, hill, pass, cut, steep, split, lake split, river, network, trails, sea, smooth, with `control` and `alliance|vassal` lines).

## 25. Golden values and CI

- **Golden file** `worldgen/tests/golden/p6-03-routes.txt` from the reference: constants, fields, colours, keys, cost, wander and codec vectors, grid probes, rows, reader lines, `[routes]` lines and draw hashes of the grids, canvas hashes, and the world cases `roads-small` 0 to 4 and `roads-sea` 8 at 512 and shipped 0 and 1 at 1024.
- **Identity golden** `worldgen/tests/golden/p6-03-identity.txt`: every layer and every table but `meta` of shipped 0 and 1 at 1024 and `roads-sea` 8 at 512, from 0.44.0; it must not move.
- Every world file and report golden is re-recorded once by its reference at 0.45.0, schema 22, world report v4, from 3f045060 or later (audit D1). Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, the geography lines of `p1-07-identity.txt`, `p6-02-roads.txt`'s history lines. `p4-04-markers.txt` and every case's `markers.txt` move.
- **Hash case**: no new case. `p6-sea-1024` (seed 63) is reused; validation reports which witnesses it holds (a tier-1 road over a pass or cut, a shared cell, a river bridge, a trail, a sea route, an old road at E, a bridge over water, a foreign ground cell).

## 26. Work split (as run)

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the stage, tuning kind, stream 162, schema 22, codec, `RoadIndex`, reader checks, report v4, the rulings L-N1 to L-N9 | generator engineer | 2 to 16 |
| B | `draw_routes`, the removal of the links, the CLI | generator engineer | 17 |
| C | tests, reference, fixtures, golden files | test writer | 21, 24, 25 |
| D | the map overlay, boxes, key list, hover, checks, scan witnesses | viewer engineer | 18 |
| E | audit and delta audit | determinism auditor | 23 |
| F | calibration | Sonnet agent | 22.3 |
| G | validation | validation specialist | 21, 22, 25 |
| H | world critic and look rounds | world critic, lead | 17, 18 |

# Part 6. Carried items, readings, proposals, questions

## 27. Carried items

| Source | Item | Here |
| --- | --- | --- |
| Overview 4 item 37 | Ground levelled under roads and paths | 19: `RoadIndex::width_at`, every row ever |
| P6-02 27 item 1, critic F3 | Straight road links cross bays and are faint | closed: traced, smoothed chains, cased lines (6, 9, 17) |
| P6-02 viewer notes item 3, critic F8 | Harbours hidden under their towns | not taken (32) |
| P6-02 27 item 5 (audit A4) | `towns_of` cost in history | not taken: history is frozen |
| P1-07 audit A2 | `height_mm` range | does not arise: inputs are i16 |

## 28. Readings

- **N-R1** (replaced by L-N7 and L-N9) A road keeps to the regions history recorded, in order, and to the land of its builder and allies in the building year; it leaves them only onto an earlier road's cells (tiers 1 and 2), and otherwise only at tiers 3 and 4.
- **N-R2** (replaced by L-N1) Tier 1 reads "walkable" as a grade of at most `grade_max_permille` per step, except over the recorded pass, the recorded cut and the towns' own ground; `walk_area` decides only which steps of tiers 2 to 4 are steep.
- **N-R3** "Cost rising with true slope" is the grade along each step from `height_mm`, squared.
- **N-R4** `road` has one reader, `RoadIndex` (lead ruling).
- **N-R5** Paul's "paths" are trails (kind 3), rows of `road`.
- **N-R6** Sea routes are rows of `road` (kind 4) with their harbours in `from_site`, `to_site`.
- **N-R7** Shared and ground cells ignore years: a later road reuses an abandoned bed.
- **N-R8** Crossings are classified, not stored: BRIDGE_CLASS 3 is a constant and a water cell of a land row is a bridge.
- **N-R9** The P6-02 link API is removed (lead ruling).
- **N-R10** The 2D viewer draws routes in cells, so its images equal the CLI's.
- **N-R11** "Where the two ends have no land route" reads as "the two town cells lie on different land bodies" (6.5).
- **N-R12** Earlier means earlier in the row order of 9, ended or not.
- Engineer readings I-1 (rows from the pipeline), I-4 (the sea corner rule spares the first and last steps), I-6 (roles by name); test readings T-3, T-4, T-7 (superseded by R-1), A-2 (a missing `builder` reads 0), A-3 (`crossing` on a cell of a land row and a sea route is the land row's), R3-1, R3-2 (W8-path is now mostly unreachable on a world, since interior path regions are realm land; W8 is covered by the L-N9 case and the grids).

## 29. Proposals entries (filed by the lead on 2026-12-13 as one entry, "P6-03 Road network as built")

1. **"Schema 22: the road network (P6-03)."** Table `road` with the columns of 13.1; `points` a D8 chain code (13.2); kinds road, pass road, trail, sea route; the meta keys of 13.4; the empty world is 56 pages.
2. **"Roads in cells, smoothed in derivation."** The stored polyline is a chain of 16 m cells, smoothed by integer rules (9.5); the runtime may smooth further. A finer stored geometry would need a plan-unit exception like P6-08's.
3. **"Ground under roads does not change with the year."** Every road and trail that ever existed is levelled by its width class; old roads stay as beds.
4. **"Trails."** Neighbouring settlements that stood together and that no road joins get a trail (at most three each, within 2.56 km), drawn while both stand; derived, never history.
5. **"The tuning kind `derive`."** Adopted with its first id, `routes`; it enters `content_hash`.
6. **"World report v4."** The first derived section, `[routes]`.
7. **"Bridges of up to 2.5 km and islands beyond."** Already recorded in "P6-03 roads: Paul's answers"; the open design note there (a harbour and sea lane for an island further out would have to come from history) stays open.
8. **"Earlier roads are shared ground (L-N9)."** The lead's ruling after Paul's "they should be merged into one road"; accepted by Paul on 2026-12-13.

## 30. Questions for Paul (decided 2026-12-12; proposals "P6-03 roads: Paul's answers")

| Question | Decision | Here |
| --- | --- | --- |
| Q-P6-03-1 Road colour | a light core in a dark brown case, kept | 17.3 |
| Q-P6-03-2 Trails by default | shown, with a `Trails` box | 17.2, 18 |
| Q-P6-03-3 Abandoned roads | kept as old roads; in 3D "broken down and maybe with their bridges in ruins" | 17.4, 19 |
| Q-P6-03-4 Regions | a road may cross regions of the same or allied realms, else stays in its regions (L-N7) | 6.3 |
| Q-P6-03-5 Winding | 1.1 to 1.3 times the straight line, an occasional world above | 22.1 |
| Q-P6-03-6 Bridges | a bridge's viability by its length, about 2.5 km at most, only where the ends have no land route (L-N8) | 6.5 |

Open to Paul's objection: L-N9 (9.2, 6.3), the lead's ruling on his remark about side-by-side roads.

## 31. Questions for the lead (settled)

1. One reader (`RoadIndex`): confirmed (lead ruling 1).
2. Removal of the link API: confirmed (lead ruling 2).
3. Sea routes and trails as rows of `road`: built.
4. No new hash case: `p6-sea-1024` kept; validation reports its witnesses.
5. Calibration: one round, `grade_max_permille` 280 to 360.

# Open after P6-03

## 32. Known flaws and follow-ups

1. **Straight coast legs.** Where the grade limit and the cost cap (`smooth_cost_permille`) refuse every bend, a piece keeps its traced cells: ruler-straight 45-degree legs with a sharp corner (seed 27 road 6). Loosening the cap to 400 gave only small wiggles.
2. **Mountain switchback stair steps.** On steep ground every bent or straight short piece fails the grade, so traced switchback legs of 4 to 6 cells stay (seed 37 road 10).
3. **Detour above the band in one sample world.** Seed 7's median is about 1.45 (the search alone gives about 1.54); the detour comes from terrain. Paul accepts an occasional world above 1.3.
4. **Islands beyond 2.5 km.** Their recorded roads stay tier 0 and counted; a harbour and sea lane for them would need history (open design note).
5. **Tier 4 and foreign ground.** Tier 4 does not treat ground cells as allowed ground; an open-tier road still pays `steep_factor` on a foreign ground cell.
6. **Bridges are not shared ground for walking.** A later road cannot walk an earlier road's bridge as ordinary steps; bridge water cells are crossed only by the bridge move of a road between land bodies.
7. **Long rides on another realm's road.** Under L-N9 a road may ride far on an earlier road through foreign land (465 cells at 1024, 534 at 2048); detour p90 on seed 3 at 2048 rose by a fifth.
8. **Audit D2.** Realm land comes from the rows committed in the same run; a later resume path into `routes` must load both spans from the stage's reader, or refuse `routes` without history in the same run.
9. **Audit D3.** S8 (`unloop`) shares the scratch `pos` with the rasteriser and assumes the built chain holds no cell twice; safe as built; fix by asserting `pos[v] < 0` before it is set.
10. **Viewer.** Harbour glyphs still hidden under their towns (P6-02 viewer notes item 3); the dimming mask lies over the routes (V-1); the map's tiles are diffed twice on a year change (about 1 to 2 ms each at 1024).
11. **Region order at a junction.** A short spur can remain where a trace turns off an earlier road (seed 23 window).

## 33. Points for the lead

1. `route_index.hpp`'s comment on `crossing` still says a lake cell (`water` 2, L-N5) is a bridge; the code treats every water cell of a land row (`water` ≥ 2, sea included) as a bridge, as 14 now says. Comment only.
2. Reading T-3 says `max_settled` 2 fails and 3 succeeds on a one-step probe; the code stops after settling `max_settled` cells other than the target, which 5 now states. The golden probe passes against the implementation, so the probe grid presumably settles another cell first; worth a glance by the test writer, no world is affected (4,194,304 is never reached).
3. The proposals entry "P6-03 road geometry: no road over water, roads bend with the land" (2026-12-11) still says roads keep "within the regions of the path that P6-02 recorded" and never cross water; L-N7, L-N8 and L-N9 supersede both. It may want a status note pointing to "P6-03 roads: Paul's answers".
4. The entries of 29 items 1 to 6 and 8 are not in `proposals.md` yet; the rows Q-P6-03-1 to 6 belong in the decided section of `docs/questions-for-paul.md`.
5. R-1 is recorded only in the integration notes and this brief; no lead ruling text says the implementation's reading was taken. 15 states it as built.

## Revision notes

- r1 (2026-12-11): first text, from P6-00 r1, P6-02 r3, design 4, 6 and 7, P1-00, P1-01, P1-02, P1-05, P1-06, P1-07, P4-04, the P6-02 viewer notes and the world critic's F3, and Paul's directions of 2026-12-11.
- r2 (2026-12-13), as built at 3f045060:
  - Tier 1 reads the grade only, not `walk_area`; soundness belongs to tiers 2 to 4 (L-N1). 2, 6.3.
  - Meta keys `routes.trails_untraced`, `routes.bridge_cells`, `routes.shared_ground`; report reads `trails_untraced` from meta (L-N2, L-N8, L-N9; audit A6, D4). 13.4, 16.
  - Tuning kind `derive` required (L-N3). 3.
  - Long detours from the recorded regions accepted (L-N4), now rare. 6.4.
  - Land bodies; tier 4 over the whole map stored as trace 3; an end on no body is tier 0 (impl notes "Untraced roads"). 2, 6.3.
  - Bridges: first L-N5 (lake straits of 8 cells, `lake_bridge_cells`), then L-N8 (Paul's Q-P6-03-6): straight runs of up to `bridge_cells` 156 cells of lake or sea, landing on another body, only between different bodies, never for trails; W7 and `crossing` amended. 6.5, 14, 15.
  - Realm land of builder and allies in the building year; vassals not counted (L-N7, Paul's Q-P6-03-4); W8 amended. 6.3, 15.
  - Smoothing (L-N6) with look round two's rules (fixed positions, polygon with turning sides and clamping, end tangents, piece validity with river counts and a cost cap, levels 0 to 2, loops), the near field, look round three's J1 to J3, and the L-N9 restrictions; `smooth_cells` 0 off; stream 162 gains the side draws (w0 = 1); invariant 7 restated (audit A6). 9.4, 9.5, 12, 21.
  - Earlier road cells as allowed ground at tiers 1 to 3 (L-N9, `shared_ground`); W8 amended. 6.3, 9.2, 15.
  - W6's missing-opening row as the implementation reports it (R-1). 15.
  - Tuning table: 29 fields, shipped and test-root values, `routes_smoothing` (audit A3), the range of w restated (audit A1). 11.
  - Overflow, smoothing bounds and fatal messages (audit A1, A2, A5); D1 and D2. 2, 9.5, 23.
  - Drawing as built: new colours, cased bridges, broken cased old roads, sea route leads to the harbour glyph (look round two; Paul's Q-P6-03-1 and 3). 17.
  - Viewer as built: overlay, boxes, hover, checks R0 and R3 to R5, M26, check world 161 (viewer notes). 18.
  - `RoadIndex::from_rows` (integration N-2). 14.
  - Calibration: `grade_max_permille` 360; wander 900/16 by eye. 11, 22.3.
  - Questions decided (Paul, 2026-12-12); targets kept with a pointer to validation; sections 32 and 33 new.
