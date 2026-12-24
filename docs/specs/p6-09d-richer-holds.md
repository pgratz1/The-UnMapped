# P6-09d Richer holds

Change spec, **r2, as built** (2026-12-24), with lead rulings L-30 to L-37 (section 24). Amends `docs/specs/p6-09-site-plans.md` (r4, as built; below "P6-09"). Generator **0.60.0**, schema **35 unchanged** (no DDL, no new code value; section 12), world report format **v19**, history report format v23 unchanged. No history byte changes.

Section numbers of P6-09 are written "P6-09 10.3"; plain numbers are this spec's.

## 0. Scope and words

In scope: the hold structure (type 13, family 5) of every below settlement. Out of scope: the town plan (`site_plan`, `plan_part`: untouched, byte for byte), every site-owned structure, the delving rule itself (P6-09 7.6, 10.5), critic notes F5 to F10 (P6-10), the 3D track.

- **Plan room**: a room with `part` > 0 (its geometry is a part of the town plan). **Added room**: a room with `part` 0 on a hall or quarter level of a hold, laid by this spec.
- **Hall level**: level −1. **Quarter levels**: −2 … −Q. **Delving levels**: below them (P6-09 10.5).
- **Hub**: the added hall of a quarter level, under the gate hall; the way down arrives in it.
- **Lot row**: a below `plan_part` of kind 12 whose `ref` is a gallery (P6-08c 10.10).

## 1. Purpose

Paul, 2026-12-23: underground holds must be richer; "bigger underground areas adds more to how interesting the world is"; "ultimately we want multi-level, interesting dwarven holds"; a dwarven or goblin realm's open square is a great hall carved underground, with quarters on levels below each other. As built, P6-09 stores a goblin warren as one hall and four galleries whatever its people (validation 4.1: settlement 12 of seed 2, 4,959 people, one gallery alone on each lower level), dwarven halls and galleries overlap on one level (critic F3), the great hall can be the smallest hall, and a fallen hold shows no wear (F4). This stage:

1. stores the dwellings the plan already laid along each gallery as rooms (H1);
2. gives every plan room a level on which it overlaps nothing (H2), and checks it;
3. names the largest hall the great hall (H3);
4. **adds rooms the plan does not hold**: on each quarter level a hub, galleries and quarter rooms, their number growing with the population (H4), with ways down from hub to hub (H5);
5. lets a fallen hold wear (H6).

**This reverses the answer to Q-P6-09-3** ("spread the halls the plan already laid over up to three depths, adding no dwellings"): H4 adds stored rooms, and dwellings, beyond the plan's parts (Q-P6-09d-1). The plan tables stay untouched; only the structure tables and `meta` move.

## 2. Terms

Everything of P6-09 2. Besides:

- Metre **cell** (x, y), plan units of the hold's plan: the square [x, x + 1) × [y, y + 1). Its **centre** in doubled coordinates is c = (2x + 1, 2y + 1). Doubled points: A′ = 2A.
- **Cover** of a room: a set of cells.
  - Part 0 (room 1 and every added room): the cells of its stored rectangle [u0, u1) × [v0, v1).
  - A plot (kind 7) or lot row (kind 12): the cells whose centre is **strictly inside** the part's polygon: inside by the even-odd rule over its edges in doubled coordinates (the crossing rule of P6-09 22 step 2), and on no edge (for an edge A′B′: cross(B′ − A′, c − A′) = 0 and c inside the edge's box means "on").
  - A gallery (kind 11, use 3; points A, B; width wd metres): the cells with dist(c, A′B′) < wd in doubled units, by integers: d = B′ − A′, e = c − A′, s = e · d. s ≤ 0: |e|² < wd². s ≥ |d|²: |c − B′|² < wd². Otherwise cross(d, e)² < wd² × |d|². (A = B takes the first branch.)
  A cover may be empty (a sliver); it then overlaps nothing.
- Two rooms **overlap** when their covers share a cell. For two part-0 rooms this is P6-09's rectangle test.
- **Group**: a plot hall alone, or a gallery with its lot rows. Members of one group are never tested against each other.
- P: the settlement's population at its plan year. a: the half side of room 1 in metres (P6-09 10.1). hs: sc, scale, pick, draw, chance, b_i, λ, K_S, K_G, K_W, K_O: P6-09 4.4, 7.1, 16.

## 3. Place in the code

No new stage, stream or table. The rules are in `structures_hold.cpp` (new file `structures_hold_rich.cpp` for H2 and H4 is suggested), `structures_wear.cpp` (H6), `structure_checks.cpp`, `structures_report.cpp`, `structures_draw.cpp`. The pre-pass (P6-09 4.4), ids, keys, the build order, the great dungeons (9.5; a hold is never a candidate, and the trial of a child mine builds its hold by the rules below) are unchanged.

**The switch.** Tuning field `hold_rich` (10): 0 gives P6-09 10.1 to 10.5 exactly as built, and H1 to H5 are not applied; 1 (shipped) applies them. `hold_wear` switches H6 alone. With both 0 every structure row equals 0.59.0. At `hold_rich` 0 a hold's plot halls and galleries (part kinds 7 and 11) are rooms, as they were at 0.59.0; only lot rows (kind 12) never are (L-32).

## 4. H1: the plan's rooms

P6-09 10.1 (room 1) and 10.2 (plot halls) stand, with the roles of H3 and the levels of H2. P6-09 10.3 is replaced by:

1. Each gallery (kind 11, use 3), in seq order, is a room of role **16 gallery**, `part` its seq, rectangle the bounding box of its two points (L-6 widening), `lots` 0.
2. Each lot row whose `ref` is that gallery, in seq order, is a room of role **6 quarter**, `part` the row's seq, rectangle the bounding box of its points (L-6 widening), `lots` the row's `use` (its dwellings).
3. The sum of `lots` over a gallery's rows is what 0.59.0 stored on the gallery. No dwelling is added or lost here.

A gallery with no lot row is still stored (a passage). A hold with no gallery has room 1 and its plot halls on the hall level.

## 5. H2: a level for every plan room

`quarter_levels_max` (L, shipped 3) bounds the levels a plan room may take. Room 1 lies on level −1.

1. **Order of groups**: plot halls by (class, seq), class 0 for use 10, 1 for uses 11, 27, 30, 31, 2 otherwise; then galleries by seq, each with its rows.
2. For each group in that order, for k = 1 … L: the group takes level −k when no room of it overlaps a room already placed on level −k (room 1 and the groups before it). The first such k wins.
3. No level is free: the group is **unroomed**: none of its parts gets a room or a link (as an unserved plot, L-3 and L-4), and `structures.hold_unroomed` += its number of parts. A group that took a level below −1 adds 1 to `structures.hold_sunk`.

So a gallery whose band crosses a hall, or a hall that lies over another, drops a level; nothing is moved sideways and no plan part changes. The spread of P6-09 10.3 (gallery g on level −1 − (g mod q)) is gone: galleries stay with the plan on the hall level unless they must sink; the lower levels are filled by H4.

## 6. H3: the great hall

After H2, the **halls** of a hold are room 1 and its plot-hall rooms. The **great hall** is the hall first in the order (rectangle area (u1 − u0) × (v1 − v0), larger first; the hall that P6-09 10.1 and 10.2 would name, first; smaller seq). It has role 3. The other halls: room 1 role 1 (gate hall); a plot of use 11, 27, 30 or 31 role 4; any other plot, a below square included, role 5. Exactly one room of a hold has role 3, and no hall is larger than it. Hubs (7) are never larger than room 1 and are not halls in this sense.

P6-09 10.7 reads: "the first seat hall" is the stored plot room of smallest seq whose plot has use 11, 27, 30 or 31, whatever its role (it may be the great hall). P6-09 10.6 reads: a mine-head plot with no room (unserved or unroomed) gives `parent_room` 1.

## 7. H4: added quarter levels

### 7.1 How many levels

Q_P = min(L, 1 + [P ≥ `quarter_pop_2`] + [P ≥ `quarter_pop_3`]); it is no longer cut by the number of galleries. **Floor**: with `hold_floor` 1, the hold first in the order (its settlement stands at E, first; larger P; smaller settlement id) has Q_P at least min(2, L); `structures.hold_floored` is 1 when that raised it, else 0. Levels −2 … −Q_P are the **added levels**. Q = max(Q_P, the deepest level H2 gave a group). Level rows −1 … −Q are written (kinds as P6-09 10.4), also for a level that ends with no room.

### 7.2 How many rooms

Per added level, the same for each level of a hold:

- quarter rooms **n_r** = min(`hold_rooms_max`, `hold_rooms_min` + P div `hold_room_people`);
- galleries **n_g** = min(4, max(2, (n_r + 2) div 3)); 0 when n_r = 0.

| P (shipped 4, 1000, 10) | levels (hall + added) | n_g | n_r | added rooms tried, with hubs |
| --- | --- | --- | --- | --- |
| under 1,000 | 1 + 0 | | | 0 |
| 1,000 to 1,999 | 1 + 1 | 2 | 5 | 8 |
| 2,000 to 2,999 | 1 + 1 | 2 | 6 | 9 |
| 3,000 to 3,999 | 1 + 2 | 3 | 7 | 22 |
| 4,959 (seed 2, settlement 12) | 1 + 2 | 3 | 8 | 24 |
| 6,000 and more | 1 + 2 | 4 | 10 | 30 |

So a hold stores at most L − 1 added levels of 1 + 4 + `hold_rooms_max` rooms: 30 added rooms as shipped, 42 at the field maxima.

### 7.3 Laying an added level −k (k = 2 … Q_P, downward)

Local frame of the hold (En = C, φ of P6-09 10). λ = 64 − k. A room c of the level **fits** when P6-09 7.3 (a) and (b) hold among the added rooms of the level and no cell of c's rectangle is in the cover of a plan room of the level. (c) and (d) do not apply. **L-30:** a plan room has no stored local rectangle (it is "boxed"), so (a) and (b) are tested against the level's added rooms only, never against a plan room; a plan room is kept clear by the cover rule alone. This one fit test serves the hub, the galleries and the quarter rooms, and the loops of step 4 skip plan rooms before any draw. (The first build ran the general fit test over every room of the level, read a plan room as a rectangle at the origin, and so pushed the hub off centre and dropped quarter rooms on every level with a sunk plan room; fixed.) Room indices: the hub 0, galleries 1 … n_g, quarter rooms n_g + 1 … n_g + n_r; a dropped room keeps its index.

1. **Hub** (role **5**): hs = max(1, (a × `hold_hub_permille`) div 2000) steps. Candidates f ∈ [i − hs, i + hs), r ∈ [j − hs, j + hs) for (i, j) in the order (max(|i|, |j|), j, i), max(|i|, |j|) ≤ `hold_hub_search`; the first that fits. None: the level gets no added room and `structures.hold_bare` += 1.
2. **Galleries** j = 0 … n_g − 1 (role **16**): ρ = pick(draw(K_S, w, κ, 4096 λ + 4092, 0), 4); side σ_j = (j + ρ) mod 4 of the hub, γ = 0, centred slide. Length ℓ_0 = sc(`span_min` + pick(draw(K_S, w, κ, b_i, 0), `span_max` − `span_min` + 1)); the gallery is 1 step wide and ℓ steps long away from the hub's wall ((ℓ, 1) for σ 0 and 2, (1, ℓ) for 1 and 3). Tried with ℓ = ℓ_0, ℓ_0 div 2, ℓ_0 div 4, skipping a value below 2; the first that fits. None: dropped, `structures.rooms_dropped` += 1. Its link is the door of P6-09 7.3.
3. **Quarter rooms** (role **6**, ordinary size, P6-09 7.1), each by attempts t = 0 … `attempts` − 1: the parent g = the placed galleries of the level in placement order, picked by pick(draw(K_G, w, κ, b_i, 8t + 1), their count); the side σ = base + 2 × pick(draw(K_G, w, κ, b_i, 8t + 2), 2), base 1 when g lies on hub side 0 or 2, else 0 (its two long sides); γ = 0; slide s = lo + pick(draw(K_G, w, κ, b_i, 8t + 4), hi − lo + 1) over the range of P6-09 7.3. With no gallery placed the parent is the hub and σ = pick(draw(K_G, w, κ, b_i, 8t + 2), 4). The first attempt that fits places it, with a door; none: dropped (counted). `lots` = max(1, (wf × wr) div 4): one dwelling per 16 m² (`HOLD_LOT_STEPS` 4, a constant).
4. **Loops**: P6-09 7.9 over the added rooms of the level (the hold kit's `loops_max` 1, `loop_permille` 300).
5. **Rough**: when the hold's resolved shape is 2 or 4 (a goblin warren) the added rooms get outlines by P6-09 7.8. Plan rooms never have outlines (L-12 stands for them). No passage is laid, so nothing winds.

Each added level thus has a hub the way down arrives in, two to four galleries leaving it on different sides, and quarter rooms opening off the galleries.

## 8. H5: links, ways down, order of rows

- **Halls** (P6-09 10.2): a hall on level −1 keeps its plan tunnels (kind 7). A hall that sank: each of its hall tunnels (use 1) becomes a link of the hold's descent kind (shaft when its level is not −2), `a` room 1, `b` the hall, `level` −1, `to_level` its level, `part` the tunnel's seq, one point: the plot's centroid. A loop tunnel (use 2) stays kind 7 with `a` = `b`, on the hall's level.
- **Galleries**: on level −1 a plan tunnel (kind 7, `part` the gallery's seq) from room 1, as built; on a lower level a link of the descent kind (shaft when not adjacent), one point, the gallery's first point, as P6-09 10.3.
- **Lot rows**: a link of kind 7 from the gallery room (`a`) to the row room (`b`), `part` the row's seq, on their level, no points (the geometry is the part's; each dwelling opens on its gallery, `lot_quads`).
- **Hubs**: the hub of level −k is entered by a link of the descent kind with one point, the hub's middle (f0 + f1, r0 + r1), mapped to plan units; `a` the hub of the nearest added level above that has one, else room 1; `b` the hub; a shaft (kind 5) when the two levels are not adjacent.
- **Delving** (P6-09 10.5): the first delving level lies at index −max(Q, 1) − 1 and is reached by the link at C as built, with `a` the deepest placed hub when there is one, else room 1. Nothing else of 10.5 changes.
- **Room order** (P6-09 12.5, a hold): room 1; plot halls in seq order; each gallery in seq order followed by its rows in seq order; per added level downward: the hub, the galleries, the quarter rooms, in placement order; the delving levels. **Link order**: the entrance; the links of halls in tunnel seq order; per gallery its own link, then its rows' links; per added level: the hub's link, the tree links in room order, the loops; the delving levels. A tree parent always has the smaller seq.
- **Widths** (L-34): a lot row's link has the row part's width; a sunk hall's descent link has the default width of a descent link, not its tunnel's.

## 9. H6: a fallen hold wears

With `hold_wear` 1 and decay d ≥ 2, P6-09 12.3 applies to a hold as follows:

- Added rooms are ordinary rooms: steps 1 (collapse), 3, 4 and 6 apply to them. Room 1 is kept, as the structure's first room: it never collapses, and it may be damaged by step 6 (L-34).
- Plan rooms never collapse. Step 6 (damage) applies to them: state 1 when chance(draw(K_W, w + 1, κ, room seq, 2), `damage_<d>`).
- Kept rooms and tree paths as built, so the way to every item stays passable.

With `hold_wear` 0: plan rooms and room 1 are never touched (as built); added rooms still follow 12.3, being rooms with `part` 0.

## 10. Tuning `derive.structures`

Eight **optional** fields, appended after `great_count` in this order. The shipped file gains all eight; `StructuresTuning{}` still equals the shipped file. A file without a line takes the "absent" value, which gives the 0.59.0 rule. As P6-07b, the content hash covers the values of absent fields.

**L-35, as built:** a default-constructed `StructuresTuning{}` holds the **shipped** values of the eight fields (`hold_rich` 1, `hold_floor` 1, `hold_wear` 1), not the absent ones (0, 0, 0). The lead's earlier ruling (e) asked for the absent values; the engine differs and this is accepted as built. The absent values are applied by the data kind (`kinds_structures.cpp`) when a file lacks a line. No world byte depends on the member initialisers: the loader sets all 50 fields from the record and the reader sets all 50 from meta. A caller that default-constructs the tuning for a data root without the eight lines would get `hold_rich` 1 where the loader gives 0 (audit A5, section 25).

| Field | Range | Shipped | Absent | Use |
| --- | --- | --- | --- | --- |
| `hold_rich` | 0–1 | 1 | 0 | 3; H1 to H5 |
| `hold_floor` | 0–1 | 1 | 0 | 7.1 |
| `hold_room_people` | 1–1000000 | 1000 | 1000 | 7.2 |
| `hold_rooms_min` | 0–16 | 4 | 4 | 7.2 |
| `hold_rooms_max` | 0–16 | 10 | 10 | 7.2 |
| `hold_hub_permille` | 250–1000 | 600 | 600 | 7.3 |
| `hold_hub_search` (steps) | 0–32 | 16 | 16 | 7.3 |
| `hold_wear` | 0–1 | 1 | 0 | 9 |

**50 fields.** `structures_order` gains, last: `hold_rooms_min is above hold_rooms_max`. With `hold_rich` 0 the five middle fields and `hold_floor` are read and echoed but change nothing. `HOLD_LOT_STEPS` 4 is a constant. No kit or style field changes; the hold kit's `span_*`, `room_*`, `loops_max` and `loop_permille` now also serve 7.3.

## 11. Streams and keys

No new stream (184). New keys, all on quarter levels of a hold (w = 101), where 0.59.0 drew nothing: K_S (w, κ, 4096 λ + 4092, 0) the side turn; K_S (w, κ, b_i, 0..1) sizes; K_G (w, κ, b_i, 8t + 1, 2, 4); K_W loops and wear by the existing keys; K_O (w, κ, b_i, 0..7) outlines. A level has at most 21 room indices, so key 4092 is free. A delving level's λ follows its index, so where Q differs from 0.59.0's q a delving level is laid with other draws.

## 12. Schema, codes, meta, hash lines

- **Schema 35, no DDL change, no new code value.** Three codes are used more widely, and `schema.md` says so with a changelog row for 0.60.0: `structure_room.role` 16 also in family 5; `structure_room.part` and `structure_link.part` may name a part of kind 12; `structure_room.state` 1 on a plan room. Whether this needs schema 36 is a point for the lead (21 item 1).
- **Meta**: the eight fields and four counters `structures.hold_sunk`, `structures.hold_unroomed`, `structures.hold_bare`, `structures.hold_floored`: **65 keys** (53 + 12), in every world that ran `structures`; with `hold_rich` 0 the counters are 0.
- **`hash --detail` against 0.59.0 on the same seed**: `file`, `table meta`, `table structure_room`, `table structure_link` always; `table structure_level` and `table structure_item` where a hold's levels or room numbers move (expected in nearly every world); `table structure` only where a child mine's `parent_room` moves. Not moving: `schema`, every layer, `structure_kit`, `structure_style`, `structure_digger`, `structure_site`, `site_plan`, `plan_part` and every other table; both history reports differ only in `generator_version`.
- The shipped data root's content hash moves (the tuning file), so `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp` and the three `*-worlds.txt` files move with it.

## 13. Reader checks (amendments to P6-09 19)

| # | Change |
| --- | --- |
| ST0 | the 65 meta keys; the new order message |
| ST5 | role 16 in families 4 and 5; `part` a part of kind 7, 11 or 12 (12 only with role 6, 11 only with role 16 when `hold_rich` is 1); a plan room has state 0, or 1 when `structures.hold_wear` is 1 and `decay` ≥ 2; with `hold_rich` 1 a hold has exactly one room of role 3 |
| ST6 | as built for site-owned structures and for holds with `hold_rich` 0. With `hold_rich` 1, for a hold: **no two rooms of one level overlap by their covers** (2), plan rooms included; a gallery and its own lot rows (the rows joined to it by kind-7 links), and two rows of one gallery, are not tested. Message as built: `x<id> rooms <a> and <b> overlap`, the pair of smallest (a, b) |
| ST7 | a kind-7 link's `part` is a kind-11 part, or a kind-12 part with `a` a gallery room and `b` the row's room; a descent link from room 1 may carry `part` > 0 (a sunk hall's tunnel) |
| ST14 | recomputes H1 to H6 under the meta tuning; the four counters match |

**ST5 messages for the great hall (L-33).** A hold with a second room of role 3 gives `structure: x<id> room <seq> is malformed`, naming the second role-3 room; a hold with none gives `structure: x<id> room 1 is malformed`. Both readers give both messages. They are the reader cases `d_st5_two_great` and `d_st5_no_great` of the reference and of the golden file (19 reader cases).

ST6 needs the plan parts, which the reader already resolves for ST5. Invariant 3 of section 17 (the great hall is the largest) is proved by ST14 and by the property scan, not by a check of its own.

## 14. Determinism notes

- Integers only. Cover tests in doubled coordinates: |coordinates| ≤ 2 × 4096 + 1; cross products ≤ 2 × 16385² ≈ 5.4 × 10⁸, squared ≈ 2.9 × 10¹⁷; wd² × |d|² ≤ 64² × 5.4 × 10⁸. All int64, no narrowing before the range test.
- Strictness: a centre on a polygon edge, or at distance exactly wd, is not covered, so parts that share an edge never overlap.
- Every order ends in an id or index: groups (class, seq), levels (k), halls (area, the as-built choice, seq), the floor hold (standing, P, settlement id), hub candidates (ring, j, i), gallery lengths (three values in order), attempts (t).
- `div` on negative local coordinates through `plan_div`; `hold_rooms_min` ≤ `hold_rooms_max` is a data check and an ST0 check, and n_r is written min(max, min + x), never `std::clamp`.
- A hold reads only its own plan and settlement, except the floor of 7.1, which is decided in the pre-pass from the settlement table (one sequential scan), so threads change no byte.
- A level bitmap over the hold's box is an implementation choice; the result is the set test of section 2.

## 15. World report v19

Header `# worldgen report v19`; every v18 line unchanged in form. In `[structures]`, after `child_mines`:

```
hold_rooms = <plan rooms of holds>/<of them lot rows>/<hubs>/<added galleries>/<added quarter rooms>
hold_levels = <hall and quarter levels of holds>/<of them with 5 or more rooms>/<structures.hold_bare>
hold_fit = <structures.hold_sunk>/<structures.hold_unroomed>/<structures.hold_floored>
hold_rooms_p50 = <lower median of room_count over holds>/<smallest>/<largest>
hold_wear = <damaged plan rooms>/<collapsed added rooms>
```

The `holds` line keeps its four counts (its second is still "room 1 has role 3"). Its third count is **holds with quarters on 2 or more levels**: holds whose role-6 rooms lie on at least two distinct levels (L-31; the first build counted holds with a role-6 room below level −1, which is a different number now that lot rows are role-6 rooms on the hall level). With `hold_rich` 0 the five lines are printed with the values the tables give.

## 16. Drawing, viewer, 3D (brief)

`render --hold-plan` is unchanged in rule: one panel per level. What it now shows: on the hall level the gate hall, the halls and each gallery with its rows of dwellings, drawn by their plan polygons (P6-09 22 step 2, which gains the kind-12 polygon; role 6 fill); a sunk hall or gallery on the panel of its own level; on each added level the hub (civic-hall fill), its galleries (gallery fill) and quarter rooms, with outlines in a warren; stairs or shafts from hub to hub; hatching on damaged and collapsed rooms of a fallen hold. The pixel hashes of hold pictures move. The viewer needs no code change (check X1 still finds a hold with quarters on two levels). For the 3D track: P6-09 24's "do not build hold interiors yet" is lifted once this stage is merged; a plan room's true shape is still the plan part's.

## 17. Invariants (every seed; with `hold_rich` 1)

1. Identity: every layer and table of 0.59.0 other than those of section 12 is byte-identical.
2. **No two rooms of one level of a hold overlap** by their covers (the exemption of ST6 apart); P6-09 invariant 4 stands for part-0 rooms everywhere.
3. A hold has exactly one great hall and no hall larger than it.
4. The sum of `lots` over the plan rooms of a hold equals the dwellings of its roomed galleries' lot rows; every added quarter room has `lots` ≥ 1.
5. Every room of a hold is reached from the entrance; every added level with a hub has at most 4 added galleries and at most `hold_rooms_max` added quarter rooms, each opening off a gallery or the hub.
6. A plan room is never collapsed; with `hold_wear` 0 it is intact. The way to every item is passable (P6-09 invariant 5).
7. `site_plan` and `plan_part` are untouched; a plan part gives at most one room.
8. With `hold_rich` 0 and `hold_wear` 0 the nine tables equal those of 0.59.0.
9. Every table equals the recomputation (ST14), at any thread count, on every platform.

## 18. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; 2048 seeds 0 to 9 reported)

Measured with the shipped values, with no tuning change (one sweep), on the 200 default worlds; "A; B" in the last column (`docs/reviews/p6-09d-calibration.md`).

| # | Target | Bound | Measured (A; B) |
| --- | --- | --- | --- |
| RH1 | invariants 1 to 9 | hard, every world of A and B and seed 3 at 2048 | met in A and B: 0 differences and 0 invariant problems in 200 worlds. Seed 3 at 2048 **not measured** in the calibration (the slow entry holds it) |
| RH2 | rooms per hold by population, pooled, by people (0.59.0: goblin 5 in every band, dwarven 11 to 16) | under 1,000: median at least 8; 1,000 to 2,999: median at least 15, none below 9 where the level is not bare; 3,000 and more: median at least 28; at most 200 in one hold (SS4 stands) | met. Under 1,000: median 12; 12. 1,000 to 2,999: median 21, fewest 15; 21, fewest 16. 3,000 and more: median 37, fewest 32; 37, fewest 30. Most in one hold 67; 68. By people, pooled (race 2 and race 3 of the `structure` rows): 12 and 17, 21 and 28, 37 and 43 |
| RH3 | used levels (hall and quarter levels of holds) | at least 90% hold 5 or more rooms, at least 98% hold 3 or more; `hold_bare` 0 in at least 99% of worlds | 5 or more: 96.1%; 96.8%, met. 3 or more: 97.3%; 97.8% (97.6% pooled), **missed, not restated** (below). `hold_bare` 0 in every world, met |
| RH4 | witness | seed 2 settlement 12 (4,959 people): three levels, at least 6 rooms on each, at least 30 in all | met: levels of 13, 12 and 12 rooms, 37 in all |
| RH5 | overlap | none in any world (hard, ST6); `hold_unroomed` at most 1% of below parts pooled and 0 in at least 90% of worlds; `hold_sunk` reported by people | no overlap, met. `hold_unroomed` 26 of 129,228; 26 of 134,794 below parts (0.02%), met. 0 in 85%; 85% of worlds, **missed, not restated** (below). `hold_sunk` 4,417; 4,780 (median 38.5; 42 a world, most 143); a level deeper than the people give in 659 of 2,330 holds under 1,000 people, 365 of 7,507 from 1,000 to 2,999, none of 2,926 above |
| RH6 | added rooms dropped | at most 10% of those tried; SS5 (5% over all structures) stands | met: 2.9%; 3.1%. SS5 0.9%; 0.9% |
| RH7 | **floor (the poorest world)** | every world: a hold with at least 2 levels of 6 or more rooms each and at least 20 rooms in all. `hold_floored` is reported (expected 0: every world of A and B already has a hold of two levels). Validation names the poorest world and its largest hold | met in 200 of 200 worlds; `hold_floored` 0 in every world. Poorest world: seed 169, best hold settlement 25 (4,015 people): levels of 14, 12 and 12 rooms, 38 in all. Poorest of A: seed 17, settlement 22 (6,815 people): 12, 15 and 15 rooms, 42 in all |
| RH8 | wear | among holds of decay ≥ 2: at least 80% show a damaged or collapsed room (0.59.0: 1 of 85); damaged plan rooms 15 to 50% | met: 98.6% of 1,209; 98.9% of 1,109. Damaged plan rooms 39.3%; 40.8% |
| RH9 | size | the nine tables at most **256 KB** at the median and **512 KB** at most (SS12's bounds stand; 0.59.0: 110 and 212; estimate here about 200 and 400); the world file at most 160 KB larger than 0.59.0 at the median; outline blobs at most 15% | met: median 174; 184 KB, most 348; 352 KB. World file +66; +68 KB at the median (most +148 KB). Outline blobs 6.4%; 6.5% |
| RH10 | time | `generate` at most +0.3 s of processor time at 1024; `StructureIndex::load` at most 200 ms (restated from 120 ms: ST6 reads covers), `verify` at most 800 ms | `generate` met: seed 42, 27.46 s against 27.46 s at 0.59.0. `load` and `verify` **not measured** (no command prints them; the whole `report` of seed 42, which runs `verify`, takes 1.04 s of processor time) |
| RH11 | older targets | SS3, SS5 to SS17 re-measured and reported; SS9's "quarters on two or more levels in 60% of worlds" stands; SS16 is re-measured with holds in it | as at 0.59.0 and inside their bounds, but for the mine passage below. SS3 160; 175. SS9 quarters on two or more levels in 100% of worlds (83.2%; 85.3% of holds). SS16 with holds: collapsed 12.2%; 12.9%, damaged 34.0%; 34.1% |

`hold_room_people`, `hold_rooms_min` and `hold_rooms_max` are the knobs for RH2 and RH9, in that order; at most three calibration sweeps, then report the miss.

**The two misses.** Neither bound is restated; both are carried to the follow-up stage P6-09e (section 25). The three knobs act only on the added levels and move neither.

- **RH3, 3 or more rooms on 97.6% of used levels against 98%.** Of 27,435 used levels 671 hold one or two rooms. 669 of them are **sunk-only levels**: levels below −Q_P that exist only because a sunk group took them (H2); they hold that group's rooms and nothing else, since H4 adds a hub, galleries and quarter rooms only on levels −2 … −Q_P. The other two are the hall levels of holds of 96 and 111 people. Of the levels H4 furnishes and the hall levels of larger holds, two of 26,122 hold fewer than 3 rooms. The world critic reads the thin sunk-only levels as a real flaw (a whole floor and its own shaft for one empty corridor), so the bound stays.
- **RH5, `hold_unroomed` 0 in 85% of worlds against 90%.** 30 of 200 worlds have an unroomed group: 52 parts in all, at most 6 in one world (seed 92). An unroomed group is a plan group with no free level within `quarter_levels_max`.

**Not measured.** RH1 on seed 3 at 2048 and the 2048 set (seeds 0 to 9); RH10's `StructureIndex::load` and `verify` times; SS17's rich-side share; SS6 with the instrumented reference (1.0% by the census approximation).

**Not traced.** SS17's passage per mine level fell to 374 m (A) and 358 m (B) from 419 m and 418 m at 0.59.0, and the mine family's median rooms rose from 17 and 18 to 19, although this stage should not touch site-owned mines. Both stay inside their bounds. The census script is the same, so the cause is either which structures it now counts as mine levels (child mines of holds) or a merge on the branch.

Other figures: the smallest hold has 2 rooms (seed 21 settlement 25, 96 people, one level); 207 of the 2,330 holds under 1,000 people have fewer than 9 rooms, which RH2 allows.

## 19. Tests

**Entries (new; names as built).** `worldgen-tests-structures-p609d` (file `derive_structures_p609d_test.cpp`; data: the eight fields, absent values, the order message, 65 meta keys; reader: ST5, ST6 and ST7 corruptions, first error from both readers; report v19), `-structures-p609d-unit` (vectors and hand grids), `-structures-p609d-golden`, `-structures-p609d-property` (shipped seeds 0 to 9 at 512 and the fixtures: invariants 1 to 9 by an independent scan, threads 1 and 4; at `hold_rich` 0 it allows rooms of part 0 and of part kinds 7 and 11, L-32), `worldgen-tests-slow-structures-p609d` (identity against 0.59.0 at 1024, seeds 0 and 1; seed 2 at 1024 for RH4; seed 3 at 2048), `worldgen-cli-tests-structures-p609d` (file `cli_structures_p609d_test.cpp`; report v19, `render --hold-plan` with and without `--level`). Nothing is added to an existing entry. 226 default entries, 55 slow.

**Unit vectors.** Covers: a rectangle; a square plot; a rotated plot with a centre on an edge; a gallery along an axis and at 45 degrees, width 2 and 3, a centre at distance exactly wd; a zero-length gallery; an empty cover. n_r and n_g for P = 0, 999, 1000, 2999, 3000, 6000, 10⁶ and for `hold_rooms_min` = `hold_rooms_max` = 0. hs for a = 2, 10, 14, 32 at 250, 600 and 1000. The great-hall order with equal areas.

**Hand grids** (`grids.txt` of a new fixture directory `worldgen/tests/data/holds/`; each a `StructureInputs` by hand): a warren of 400 people (rows as rooms, one level); a warren of 1,000 (hub, 2 galleries, 5 rooms); a warren of 4,959; a dwarven hold whose gallery band crosses a hall (the gallery and its rows sink); two halls one over another (the later class sinks); a below square under room 1 (it sinks; the hub of level −2 moves off centre); a group with no free level at `quarter_levels_max` 1 (unroomed, its mine head gives `parent_room` 1); a seat hall larger than the below square (roles 3, 5); a hub with no place (`hold_hub_search` 0: bare level, the next hub hangs from room 1 by a shaft); a gallery that fits only at a quarter of its length; a level where every quarter room drops; a warren with delving depth 2 (the delving link leaves the deepest hub); a fallen hold of decay 4 (damaged plan rooms, collapsed added rooms, items reachable); the same with `hold_wear` 0; the floor hold (largest of three under 1,000); `hold_rich` 0 (equal to the P6-09 grid of the same plan).

**Reference.** `p6_09_structures_reference.py` gains `use_060()` (the 0.59.0 rules stay runnable), the covers, H1 to H6, the five report lines and the hold picture; `check-world` and `census` learn RH2 to RH9. `p3_data_reference.py` learns the eight optional fields. As built: the reference draws no hold picture, so the pixel hashes of rich holds have no independent source; `check-world` prints each `[structures]` report line that differs instead of only counting them (L-37); its reader cases hold `d_st5_two_great` and `d_st5_no_great` (L-33); `check-world --tuning shipped --cli` gave 0 differences on the 200 calibration worlds.

**Goldens.** New `worldgen/tests/golden/p6-09d-holds.txt` (fields, meta keys, the vectors, the grids, reader corruptions, world cases shipped seeds 0 to 4 at 512 and 0 to 2 at 1024: table hashes, `[structures]` lines, two `--hold-plan` pixel hashes each, one a warren). New identity golden `p6-09d-identity.txt`, recorded from 0.59.0: every `hash --detail` line but those of section 12.

**P6-09 tests and goldens that move.** `p6-09-structures.txt`: the world cases under shipped tuning (`structures-small`, shipped 0 and 1 at 1024: the five table hashes, the meta lines, the `[structures]` lines, hold pictures) are re-recorded from the reference with `use_060()`; the cases of `structures-deep`, `-dug` and `-flat`, whose tuning files keep 42 lines, keep their nine table hashes and move only in meta and report lines (invariant 8 makes this a test). In `derive_structures_p609_test.cpp`: 53 meta keys become 65, 42 fields 50, report v18 v19. The quarter cases q = 1, 2, 3 of the P6-09 unit file stay valid at `hold_rich` 0 and are run so; the eight P6-09 hold grids run at `hold_rich` 0 and `hold_wear` 0 and keep their rows (L-34). `p6-09-identity.txt` stays (it excludes the nine tables). Older goldens by L-M1 only (version constants, header v19, world-file and whole-report hashes, `p3-01-data.txt`).

**Hash cases.** None added when the 23 cases hold a hold with two added levels, a sunk group and a fallen hold with wear; validation reports the witnesses, a missing one adds `p6-holds-1024`. As built: no case was added (23 cases), and the validation review does not report the three witnesses (section 25).

## 20. Readings and proposals material

- R-1: "a gallery that would cross a hall drops a level" (round 4, "not changed") is read as H2: by true shapes, for halls as for galleries, in a fixed order, with a counted last resort.
- R-2: the lot rows of a gallery are dwellings of the hold and may be stored without adding any; the added rooms of H4 are new dwellings, sized by constant.
- R-3: the great hall is a role, not a part; relabelling moves no room.
- For the lead to file in `proposals.md`: "Richer holds (P6-09d): added rooms beyond the plan's parts, reversing Q-P6-09-3; design section 7 should say that a hold's lower levels are derived, not planned" and, if item 1 of section 21 is ruled so, "Schema 35 codes widened at 0.60.0".

## 21. Points for the lead

1. **Schema number.** No DDL and no new code value, but three codes are used in new places (12). Written as schema 35 with a `schema.md` note, on the precedent of R-g7 (FA-03a). Schema 36 with no DDL would be the stricter reading of hard rule 7; it would also move the `schema` hash line and every reader's refusal.
2. **The spread of R4-3 is replaced**, not extended: plan galleries stay on the hall level unless they must sink. Lower levels come from H4.
3. **ST6 in `load`** costs cover tests per hold; should RH10's 200 ms be missed, the cover part moves to `verify`.
4. **F4 is taken** (H6), as damage on plan rooms and ordinary wear on added rooms; collapse of a plan gallery is left out (it would cut dwellings the plan still draws).
5. Fixture roots keep 42-line tuning files on purpose (19); the shipped copy in `structures-small` gains the eight lines.

## 22. Questions for Paul

1. **Q-P6-09d-1 Added quarters hold dwellings.** The new rooms on lower levels are homes the town plan never counted (one per 16 m², so a large warren gains some 40 to 90 dwellings while its recorded population stays the same). *Recommendation:* yes; the plan's people are a figure of history, and the runtime decides how many of the homes are lived in.
2. **Q-P6-09d-2 The great hall is the largest hall.** In a dwarven hold the king's seat hall is often the largest room; it would then be the great hall, and the below square a lesser hall. *Recommendation:* yes.
3. **Q-P6-09d-3 Three levels for now.** A hold keeps at most a hall level and two quarter levels (plus delving levels and child mines). Deeper cities are a later stage. *Recommendation:* keep three here and measure first.

Decided by Paul on 2026-12-23, all three as recommended: added quarter levels hold dwellings (going deeper has no reason to add none); the largest hall is the great hall; three levels for now, to be judged on the flat screen and in the headset.

## 23. Open items

- The plan itself still lays overlapping below parts; this stage sorts them onto levels and does not fix P6-08c.
- A sunk hall is reached by a shaft or stair from the gate hall at its centroid; its plan tunnel is no longer walked.
- Hubs stack near the plan centre; an added level has no hall but its hub, and no civic rooms (critic F2's "below-ground civic plots" for the goblin kit is a plan change).
- Small holds under `quarter_pop_2` gain only their lot rows as rooms.
- Not measured before calibration: lot rows per hold, the share of sunk groups, the size estimate of RH9.

## 24. Lead rulings

From `docs/reviews/p6-09-integration-notes.md`, section "P6-09d". Each is written into the section named.

| # | Ruling | Section |
| --- | --- | --- |
| L-30 | The fit test of an added room tests (a) and (b) against the level's added rooms only; a plan room has no local rectangle and is kept clear by its cover. An engine defect, fixed; it moved `structure_room`, `structure_link` and the hold counters in `meta` | 7.3 |
| L-31 | The third count of the report's `holds` line is "holds with quarters on 2 or more levels": role-6 rooms on two distinct levels. No world byte | 15 |
| L-32 | At `hold_rich` 0 a hold's halls and galleries (part kinds 7 and 11) are rooms, as at 0.59.0; the property test allows them | 3, 19 |
| L-33 | ST5's one-great-hall failure has the reader cases `d_st5_two_great` and `d_st5_no_great`, with their messages | 13, 19 |
| L-34 | Three earlier rulings hold as built: the eight P6-09 hold grids run at `hold_rich` 0 and `hold_wear` 0; a lot row's link has the row part's width and a sunk hall's descent link the default width; room 1 of a worn hold may be damaged and is never collapsed | 8, 9, 19 |
| L-35 | `StructuresTuning{}` holds the shipped values of the eight hold fields. This differs from the earlier lead ruling (the absent values) and is accepted as built; no world byte depends on it | 10 |
| L-36 | Compile fixes in the new tests (an ambiguous `vectors()`, references bound to temporaries, a string built from a byte vector). No rule changes | none |
| L-37 | The reference's `check-world` prints the differing report lines | 19 |

## 25. Open after this stage

**For P6-09e, hold follow-ups** (pending Paul's decision on timing):

- The two missed targets of section 18: RH3's share of used levels with 3 or more rooms (97.6% against 98%) and RH5's worlds with no unroomed lot (85% against 90%). Neither is restated.
- World critic F1: every added level is the same cross around a hub, and two added levels of one hold are near copies (same hub place, same sides, nearly the same lengths). Suggested: a form per added level (cross, spine, ring, two hubs), never the form of the level above; the hub offset from the one above; a use for each hub.
- World critic F2: a goblin warren's added levels are cramped under a wide hall level (a median of about 0.4 of its reach; added dwelling rooms of 24 to 32 m² against 130 to 336 m² for the plan's rows), so the lower levels hold about a third of the dwellings of the top one. Dwarven holds do not have the problem (0.92 to 1.05).
- World critic F3: goblin and dwarven added levels are alike but for rough corners and size; the warren's hall level is itself one recipe (one hall, four galleries, eight rows), with far gallery clusters on thin tunnels.
- World critic F4: a sunk-only level is thin and has no hub: a floor and a shaft for one or two rooms, or several galleries each on its own shaft from the gate hall with no way between them on their level. Suggested: a hub on every level that holds a room, sunk galleries joined to it on their level, one way down; a level of fewer than three rooms moved up or made a strongroom with an item. This is also the cause of the RH3 miss.
- World critic F5: wear is missing where it should show: a fallen hold of one level shows damage only and no blocked way, since plan rooms never collapse; and the one fallen dwarven hold of the three worlds read (seed 42 settlement 55, decay 2) has no damaged room. Suggested: collapse for a plan dwelling row or dead-end gallery off every item path, and a wear floor by decay.
- World critic F6: a plan gallery with no dwelling row leads nowhere (small holds). Suggested: one added room at its end.
- World critic F7: few items lie in holds (`structure_item` rows in 4 of 79, 0 of 9 and 9 of 79 holds of the three worlds), so the new lower levels of a fallen warren are empty.

**For P6-10, the phase close:**

- Audit A1: the burrow joins (`structures_dug.cpp`) and the general `Maker::fits` still read a plan room as a rectangle at the origin, the pattern of L-30. Unreachable with the shipped data (the hold kit has `burrows` 0). Fix the test or let the data check refuse `burrows` 1 for family 5.
- Audit A2: the reader's cover test trusts a gallery's width (section 14 assumes at most 64); a hand-edited world with a huge `plan_part.width` overflows in ST6 instead of being refused. Bound the width in ST5 or the plan check.
- Audit A3: plan rooms take the room index 4000 + n; a level of 93 plan rooms would reach key 4092 of section 11. Safe as built, since no draw uses a plan room's index.
- Audit A4: ST7 does not check the `part` of a descent link (section 13 says only that a descent link from room 1 may carry one); only ST14 ties it to the rules.
- Audit A5: `StructuresTuning{}` and an absent line give different values (L-35); the struct's comment should name both sets.
- Not measured: RH1 on seed 3 at 2048 and the 2048 set; RH10's `StructureIndex::load` and `verify` times (point 3 of section 21 stands until they are); SS17's rich-side share and SS6 with the instrumented reference.
- Not traced: the drop of mine passage per level (374 and 358 m against 419 and 418 m at 0.59.0) and the rise of the mine family's median rooms.
- The hash-case witnesses of section 19 (a hold with two added levels, a sunk group, a fallen hold with wear) are not reported for the 23 cases.
- The reference draws no hold picture.
- World critic F8: a whole-hold picture of a deep hold is unreadable at the default scale (six panels; `--level` works). Drawing only.
- MSVC is proven only by CI.

## Revision notes

- r1 (2026-12-23): first version, from Paul's decision of 2026-12-23, the world critic's F2 to F4 and validation's oddity 1.
- r2 (2026-12-24): as built. Lead rulings L-30 to L-37 written into sections 3, 7.3, 8, 9, 10, 13, 15 and 19 and listed in section 24; the measured values of the 200 default worlds beside targets RH1 to RH11, with the two misses (RH3's three-room share, RH5's worlds with no unroomed lot) stated and carried, not restated; the test entry names as built; section 25, what is open for P6-09e and P6-10.
