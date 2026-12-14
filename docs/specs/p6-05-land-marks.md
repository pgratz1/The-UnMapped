# P6-05 Land marks

Status: **r2, as built, 2026-12-14.** Generator **0.47.0**, schema **24**, world report **v6**, history report v23 unchanged. Built as r1 with the lead's rulings L-K1 to L-K7 (29), the as-built facts of 30 and the measured targets of 19; open items in 31. Paul answered Q-P6-05-1 to 4 on 2026-12-14, all as recommended (26). r1 was the text below, approved for the build.

The third derivation stage of phase P6 (`p6-00-derivation-polish-overview.md` 3.1 row "P6-05 Land marks", 3.2, 4 items 38 and 42, 5.1 to 5.8, 6 row P6-05, 8 X7, 9 "Land mark extent", R6). Baseline: generator **0.46.0** (P6-04), schema 23, world report v5, history report v23, 148 event kinds, 164 streams, twenty-one `world-hashes.sh` cases. This stage is generator **0.47.0**, schema **24** (one new table, `land_mark`), world report **v6**, history report v23 unchanged, 148 event kinds, **164** streams (no draw). It changes no history byte and no row of any table that exists at 0.46.0 but `meta` (overview 5.2): `site`, `road`, `derived_site`, `site_layout`, `dungeon` and `event_site` included.

It also carries two drawing follow-ups of P6-04 (crowded battlefields, barrows and graves shown grouped when zoomed out, Paul's ruling of 2026-12-14; the burial-ground headstone hidden under its capital) and closes P6-04's audit advisories A5 and A6.

Read: design 7 ("Land marked by history"), 12 (decided: "Land marks"); P6-00 whole; P6-04 r4 (1 to 6, 13, 16, 17, 27, 32); P6-03 r2 (headings; `RoadIndex`); FA-01 9.1 and 9.2 (kind 43's `rule`, kind 92's `strength`); P5-02 (monsters, `settlement.ending`); P5-07 (holds lost); P5-08 and FA-02 (sanctums, refuges); P5-11 and P5-11a (artifacts, evil, the cast-out cell); V3D-09 7.2 (the 3D track's corruption sources); `schema.md` at version 23 (DDL, the event catalogue); the P6-04 audit (A5, A6) and the world critic's second look; Paul's rulings of 2026-12-14 sent by the lead.

## 0. Contents

Part 1 rules (1 to 7), Part 2 data (8), Part 3 schema, reader and checks (9 to 12), Part 4 report and drawing (13 to 16), Part 5 targets and tests (17 to 22), Part 6 carried items, readings, proposals, questions (22 to 27), Part 7 as built: rulings, facts, open items (29 to 31).

# Part 1. Rules

## 1. Purpose

History records where and when the land was hurt or changed: battles by region (with P6-04's battlefield cell), plagues and famines by settlement, sacks, ruins, monster raids and overruns, holds lost to horrors, blights with a strength, regions renamed for ravage or for a horror, hidden refuges, sanctums, and relics cast out at a definite cell. It keeps no record of the damaged ground (design 7). This stage, the pipeline stage **`marks`**, derives from the frozen record one row of the new table **`land_mark`** for each such cause: its kind, region, centre cell, extent (a radius in cells, or a whole region), year, causing event and strength. The runtime and the 3D track dress the ground from these rows (dead trees, earthworks, fields gone wild, denser woods), and every mark names the event a player can learn about, so the land is evidence for the history.

### 1.1 Scope and non-goals

| In P6-05 | Not here | Where |
| --- | --- | --- |
| which causes mark the land; each mark's centre, radius or region, year, event, strength | the look of a mark on the ground, its falloff inside the radius, how age overgrows it | runtime and the 3D track (18) |
| one row per cause, kept for ever | marks that end or are healed | none: a mark never ends (R-3); age is the runtime's |
| abandoned roads | a mark row for them | none: `road` rows with `ended_year` already say it (`RoadIndex::old_roads`, `crossing`; R-6) |
| the grouped drawing of crowded derived sites; the burial-ground offset | new derived sites, dungeon prizes | P6-04a (23) |
| | a hidden cult in a town (FA-02 `hidden_in`) | P6-07 hooks |
| | live-state corruption (a living monster's lair, a land held by an evil race) | the 3D track, as today (18) |

## 2. Terms and inputs

- N the map size; cell (x, y), index i = y × N + x, y southward. **Cells are 16 m at every map size** (design 4, proposals "cells are 16 m at every size", `CELL_M` in `worldgen/src/geo/grid.hpp`), so every radius and distance in cells below means the same ground at 512, 1024 and 2048; nothing in this stage scales with N. Counts per world grow with the map's area (about 4 times from 1024 to 2048).
- Layers read: `region` (u16). Tables read (the rows the pipeline committed in the same run, as P6-04 S-R9): `region` (`seed_x`, `seed_y`), `event`, `event_participant`, `event_value`, `event_cause` (roles and values by name through the event catalogue), `settlement`, `settlement_census`, `site`, `monster`, `monster_kind`, `artifact`, `artifact_holding`, `god`; P6-04's battlefields through `SiteIndex` (`battlefield_of`), built in the same run.
- E the history's end year, taken from the history tables (not from the settings; P6-04 A1's lesson). As built (L-K3): E is the history's end year as meta gives it (`meta.history_end_year`, 6000 by default). The stage reads it from `history_params().span` and the reader from `history.tables.end_year`; the P3-04 reader check makes them equal (audit A1, 31).
- `isqrt(n)` is floor(√n) of a non-negative int64, exact (an integer routine; the Python reference uses `math.isqrt`). `div` is floor division of non-negative values.
- A **battle** is an event of kind 22, 23, 71 or 85; its **dead** D_b = `winner_dead` + `loser_dead` (P6-04 2).
- The **might** of a monster m is `monster_kind.might` of m's kind (shipped 200 ogre to 7000 zhakul).
- An artifact a is **evil** when `a.god` ≠ 0 and that god's `camp` = 2 (P5-11 6.12; P6-04 2).
- A site's **span** = (its `ended_year`, or E when NULL) − `origin_year`, at least 1.
- A settlement's **peak** = the largest `population` of its `settlement_census` rows, else its `population`.
- **The cell of a settlement** is its (`x`, `y`); **of a site**, its (`x`, `y`) in `site` (or `derived_site` through `SiteIndex`).

## 3. Place in the pipeline

- A pipeline stage named **`marks`**, after `sites`, the last of eleven, listed in `meta.stages`. `generate --until sites` skips it; `--until marks` is the full run. It runs only when `history`, `routes` and `sites` ran in the same run. A world without it has `land_mark` empty.
- Code: `worldgen/src/derive/marks.cpp` (the stage and the sources), `mark_checks.cpp` (reader checks), `marks_internal.hpp`; public `worldgen/derive/marks.hpp`, `worldgen/stages/marks.hpp`; the reader `worldgen/inspect/land_mark_index.hpp` (`src/inspect/land_mark_index.cpp`), the report `src/inspect/marks_report.cpp`, the drawing `src/inspect/marks_draw.cpp`. Tuning: the fixed-id tuning kind `derive`, id **`marks`**, file `game/data/derive/marks.toml` (8), entering `content_hash`.
- It writes the `land_mark` rows, its `meta.stages` entry and the meta keys of 9.3, on one thread. It never writes, updates or deletes a row of any other table but `meta`. No history code changes. **No random draw** (no stream): every value is an integer function of the record and the tuning.

## 4. Mark kinds and their sources

### 4.1 Kinds

| Code | Word | On the ground (for the runtime; not stored) |
| --- | --- | --- |
| 1 | `battlefield` | grave mounds, broken arms, earthworks |
| 2 | `plague` | burial pits, fields gone wild |
| 3 | `famine` | fields gone wild, empty barns |
| 4 | `sacked` | burnt ground and fallen walls round a town that was sacked |
| 5 | `ruin` | a ruined or abandoned place and its fields gone back to the wild |
| 6 | `ravaged` | dead trees, scorched rock, land ravaged by monsters |
| 7 | `refuge` | denser, stranger wood, hard to cross |
| 8 | `corrupted` | dark, sickly, strange woods |

### 4.2 Sources

Each mark comes from exactly one **source** row of this table. "Every" means every event or row that meets the condition; a cause that meets two sources (a `hold_lost` that is also its town's ruin event) gives one mark for each. A **region mark** has `radius` 0 and covers every cell of its region; its (x, y) is the region's seed cell. Every other mark is a **point mark** with `radius` ≥ 1.

| # | Source: every … | Kind | Centre (x, y) | Year | `event` | `strength` (unit) | Radius |
| --- | --- | --- | --- | --- | --- | --- | --- |
| M1 | battle b | 1 | the cell of `battlefield_of(b)` (P6-04) | b's year | b | D_b (dead) | `rad(battle, D_b)` |
| M2 | event of kind 37 `plague_outbreak`, 13 `plague_spread` or 12 `plague` with `dead` > 0 | 2 | its `settlement`'s cell | its year | it | `dead` | `rad(plague, dead)` |
| M3 | event of kind 11 `famine` with `dead` > 0 | 3 | its `settlement`'s cell | its year | it | `dead` | `rad(famine, dead)` |
| M4 | event of kind 25 `sacked` | 4 | its `settlement`'s cell | its year | it | `dead` | `rad(sack, dead)` |
| M5 | settlement s with `ruined_year` not NULL | 5 | s's cell | `ruined_year` | s's `ruin_event` | s's peak (people) | `rad(ruin, peak)` |
| M6 | event of kind 48 `monster_raid` with `dead` ≥ `raid_min_dead` | 6 | its `settlement`'s cell | its year | it | the might of its `monster` | `rad(ravage, might)` |
| M7 | event of kind 49 `settlement_overrun` | 6 | its `settlement`'s cell | its year | it | the might of its `monster` | `rad(ravage, might)` |
| M8 | event of kind 43 `region_renamed` with `rule` 7 (`ravage`) | 6 | region mark: the seed cell of its `region` | its year | it | the might of the monster of its **monster cause** (below), 0 when none | 0 |
| M9 | event of kind 42 `refuge_hidden` | 7 | its `settlement`'s cell | its year | it | `end_year` − `year` + 1 (years hidden) | `rad(refuge, years)` |
| M10 | `site` of kind 7 (sanctum or refuge) whose origin event's `god` participant is **not** of camp 2 | 7 | the site's cell | `origin_year` | `origin_event` | the site's span (years) | `rad(refuge, span)` |
| M11 | event of kind 92 `blight` | 8 | the cell of its `site` participant (the caster's tower) | its year | it | `strength` (1 to 3) | `blight_radius_<strength>` |
| M12 | event of kind 43 with `rule` 8 (`deep`) | 8 | region mark: the seed cell of its `region` | its year | it | the might of the monster of its monster cause, 0 when none | 0 |
| M13 | `site` of kind 7 whose origin event's `god` participant **is** of camp 2 (a **dark sanctum**) | 8 | the site's cell | `origin_year` | `origin_event` | the site's span (years) | `rad(dark, span)` |
| M14 | event of kind 96 `hold_lost` | 8 | its `settlement`'s cell | its year | it | the might of its `monster` | `rad(horror, might)` |
| M15 | artifact a that is evil, with an open (`to_year` NULL) `artifact_holding` row of state 4 (lost) whose (`x`, `y`) is inside the map | 8 | the holding's (`x`, `y`) | the holding's `from_year` | the holding's `event` | 0 | `relic_radius` |

- **Radius rule** for a source group g with tuning fields `g_base`, `g_unit`, `g_max` (8): `rad(g, s) = min(g_max, g_base + isqrt(s div g_unit))`, s ≥ 0. Always ≥ 1 since `g_base` ≥ 1.
- **Monster cause** of a kind-43 event e: among the causes of e (`event_cause`), ascending id, the first that has a participant of entity type monster; its monster is the first such participant (by `seq`). None: strength 0.
- **Region** of a mark: for a point mark, the `region` layer at (x, y) (so a mark always lies in its region, overview X7; a tower or relic cell outside its event's region is then recorded under the region it stands in, R-5); for a region mark, the 43's `region`.
- A kind-7 site's origin event is a 108 `cult_suppressed` (role `sanctum`) or a 131 `cult_uncovered` (role `site`); both name a `god`. A site of kind 7 whose origin event names no god is fatal: `marks: sanctum s<id> has no god`.
- M2 accepts the retired kind 12 for completeness; no world of schema 24 holds one.
- A point mark whose centre would come from a participant or site that does not exist is fatal: `marks: e<event> has no place` (it cannot happen in a world the history readers accept).
- Also fatal (L-K4): a blight (M11) whose `strength` is outside 1 to 3; a ruined settlement (M5) with no ruin event (`ruin_event` 0); a kind-7 site with no god (above); a battle with no battlefield (M1, `e<id> has no place`).
- As built: the settlement of an event is its `settlement` column, else its first `settlement` participant. The stage finds a battle's battlefield as the kind-11 `derived_site` row with that `origin_event`; the reader through `SiteIndex::battlefield_of` (link 1); P6-04's link checks make them agree (audit A3).

### 4.3 What is not a mark (readings R-1, R-6)

- Captures (26), sieges (24), claims and cessions: no lasting ground.
- Region renamings by rules 1 to 6 (conquest, sacks, slaughter, plague, heartland): their causing events already leave point marks (M1, M2, M4, M5); a whole-region mark is kept for ravage and the deep, the two design 7 names.
- Abandoned roads and ruined bridges: the `road` row (P6-03) already holds the chain, the end year and the ending event; the runtime reads `RoadIndex::old_roads(year)` and `crossing(cell)`. A mark row would repeat it.
- Lairs and living monsters, and regions held by an evil race: live state at a year, not a mark history left; the 3D track keeps reading them (18).
- A buried artifact: P6-04's grave and its restless dead already mark it.
- `divine_mark` (104), divine curses (101), tyranny (120): no ground named in the design; deferred (24 item 2).

### 4.4 Ending and overlap

A mark never ends and is never replaced (R-3): history's damage stays, and "older marks are more overgrown" (design 7) is the runtime's reading of `year` against the year shown or played. Marks may overlap any number of times (a town struck by five plagues has five plague rows at its cell); the runtime combines them (R-4 suggests the strongest effect per ground channel, the youngest mark breaking ties). A region mark and point marks in it combine likewise.

## 5. Order and ids

Every mark is an **intent** with a key: the settlement id for M5, the site id for M10 and M13, the artifact id for M15, 0 otherwise. The intents are sorted ascending by (`event`, `kind`, key) and numbered 1, 2, … in that order, which is also the row order. No two intents share (`event`, `kind`, key): an event is the cause of at most one mark of a kind, except a ruin event that ruins several settlements (M5, keyed by settlement) and a holding event of several artifacts (M15, keyed by artifact).

## 6. Worked example

`battle_base` 1, `battle_unit` 50, `battle_max` 12. A battle with 380 + 620 dead: D_b = 1000; 1000 div 50 = 20; isqrt 4; radius 5 cells (80 m), at P6-04's battlefield cell. A battle with 9,000 dead: isqrt(180) = 13; 1 + 13 = 14, capped at 12 (192 m). A strength-2 blight from a tower at (412, 288): a corrupted mark of radius `blight_radius_2` (50 cells, 800 m) centred on the tower. A region renamed by rule 8 after a zhakul woke: a corrupted region mark with strength 7000 and radius 0, at the region's seed cell.

## 7. For the runtime and later stages

| Who | Reads | How |
| --- | --- | --- |
| Runtime (ground dressing) | every mark with its kind, centre, radius or region, year (age) and strength; the cause by its event | `LandMarkIndex::rows`, `at_cell` |
| 3D track | corrupted woods (M11 to M15) in place of its fixed blight radius; ruins, plague and overrun fields; battlefield earthworks; refuge woods | 18 |
| P6-07 quest hooks | a mark as a hook's place (a corrupted wood round a cast-out relic, a dark sanctum, a refuge wood) | `of_event`, `row` |
| P6-08 settlement plans | none required; a ruin's plan may read its ruin mark's radius as the extent of its fields gone wild | `of_event` |

The record answers "what marked this ground, when, how strongly" without replaying history.

# Part 2. Data

## 8. Tuning `derive.marks` (fixed id `marks` of the kind `derive`; `game/data/derive/marks.toml`)

Fields in this order, all required. `MarksTuning{}` equals the shipped file. The id is required in every data root that has the kind `derive` (`geo`, `geo-small`, `worldgen/tests/data/routes`, `worldgen/tests/data/sites` gain the shipped file; `worldgen/tests/data/marks` the fixture values of 21.4). Shipped values are first proposals (Q-P6-05-3); every radius is in 16 m cells, the same ground at every map size.

| Field | Type | Shipped | Meaning (metres at shipped) |
| --- | --- | --- | --- |
| `battle_base`, `battle_unit`, `battle_max` | int(1, 64), int(1, 100000), int(1, 128) | 1, 50, 12 | M1: 1,000 dead → 5 cells (80 m); max 192 m |
| `plague_base`, `plague_unit`, `plague_max` | same | 1, 20, 8 | M2: 100 dead → 3 (48 m); max 128 m |
| `famine_base`, `famine_unit`, `famine_max` | same | 1, 20, 8 | M3 |
| `sack_base`, `sack_unit`, `sack_max` | same | 2, 50, 10 | M4 |
| `ruin_base`, `ruin_unit`, `ruin_max` | same | 2, 50, 12 | M5: a peak of 200 → 4 (64 m), 5,000 → 12 |
| `raid_min_dead` | int(0, 1000000) | 1 | M6: a raid that killed nobody leaves no mark |
| `ravage_base`, `ravage_unit`, `ravage_max` | same | 2, 100, 12 | M6, M7: ogre 3 cells, dragon 9 (144 m) |
| `refuge_base`, `refuge_unit`, `refuge_max` | same | 6, 25, 20 | M9, M10: 100 years → 8 (128 m); max 320 m |
| `blight_radius_1`, `_2`, `_3` | int(1, 128) each | 30, 50, 80 | M11: 480 m, 800 m, 1.28 km |
| `dark_base`, `dark_unit`, `dark_max` | same | 6, 50, 24 | M13 |
| `horror_base`, `horror_unit`, `horror_max` | same | 4, 100, 20 | M14: zhakul 7000 → 12 (192 m) |
| `relic_radius` | int(1, 64) | 4 | M15 (64 m) |

Loader messages as P6-04 10: `'derive.marks.<field>' is <v>; expected an integer from <lo> to <hi>`. Data check `marks_radii`: for each group g in field order, `<g>_base <a> is above <g>_max <b>`; and `blight_radius_1 <a> is above blight_radius_2 <b>`, `blight_radius_2 <a> is above blight_radius_3 <b>`; all failing messages, in that order, joined by `; ` (P6-04 L-S4's form).

`MARK_RADIUS_MAX` = 128 (the bound of every radius field; a constant).

# Part 3. Schema, reader and checks

## 9. Schema 24

### 9.1 DDL (hard rule 7)

Every table of schema 23 is unchanged. One table, executed after `event_site`:

```sql
CREATE TABLE land_mark (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, strength INTEGER NOT NULL) STRICT
```

(`DDL_LAND_MARK`.) Rows ascending `id` (= the order of 5). Created in every world, empty unless `marks` ran. Expected empty world: 61 pages (one root page more than 60); as built, 61 pages (249,856 bytes) and 47 tables, `land_mark` listed between `guild_kind` and `layer`. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` are **24**; readers refuse 23 (`world schema version 23, this build reads 24`). `schema.md` gains the DDL, the codes of 9.2 and a changelog row.

### 9.2 Codes

`land_mark.kind` 1 battlefield, 2 plague, 3 famine, 4 sacked, 5 ruin, 6 ravaged, 7 refuge, 8 corrupted. `radius` 0 a region mark, 1 to 128 a point mark. `strength` ≥ 0, its unit by source (4.2).

### 9.3 Meta keys

Written by `marks` through `StageContext::set_meta_integer`, canonical decimal, in key order with the other keys: **`marks.<field>`** for every field of 8 (32 keys; r1's "29" was a slip, L-K1), the run's tuning, so the reader recomputes radii exactly. Missing or not canonical in a world that ran `marks` = `meta_value_invalid`.

### 9.4 Library functions (`worldgen/derive/marks.hpp`, pure)

`mark_radius(base, unit, max, s)`, `isqrt_u64` (or the core's own, if one exists), `marks_tuning_from`, `marks_tuning_from_meta`, `land_mark_tables_problem`; constants `MARK_BATTLEFIELD` 1 … `MARK_CORRUPTED` 8, `MARK_RADIUS_MAX` 128, the source numbers `SOURCE_M1` … `SOURCE_M15`, and the meta key names.

## 10. `LandMarkIndex` (`worldgen/inspect/land_mark_index.hpp`)

```cpp
struct LandMarkRow { std::int64_t id; int kind; std::int64_t region, x, y; std::int32_t radius;
                     std::int64_t year, event, strength; int source; };   // source 1..15, decided at load (4.2)
class LandMarkIndex {
public:
    static db::Result<LandMarkIndex> load(const db::WorldReader& world, const history::LoadedHistory* history,
                                          const SiteIndex* sites);
    static LandMarkIndex from_rows(std::vector<LandMarkRow>, std::vector<std::uint16_t> region_layer, std::int32_t n); // test seam; sorts by id
    bool has_marks() const;                                  // `marks` ran
    const std::vector<LandMarkRow>& rows() const;            // ascending id
    const LandMarkRow* row(std::int64_t id) const;
    std::vector<std::int64_t> in_year(std::int64_t year) const;          // year <= Y, ascending id
    std::vector<std::int64_t> at_cell(std::int32_t cell, std::int64_t year) const;  // marks covering the cell (9.5 cover), year <= Y, ascending id
    std::vector<std::int64_t> of_event(std::int64_t event) const;        // ascending id
    std::vector<std::int64_t> of_region(std::int64_t region) const;      // region marks only, ascending id
};
std::string_view land_mark_word(int kind);      // "battlefield", "plague", "famine", "sacked", "ruin", "ravaged", "refuge", "corrupted"
std::string_view land_mark_source_word(int source);  // "battle", "plague", "famine", "sack", "ruin", "raid", "overrun",
                                                     // "ravaged land", "hidden refuge", "sanctum", "blight", "horror's land",
                                                     // "dark sanctum", "hold lost", "cursed relic"
bool mark_covers(const LandMarkRow& m, std::int32_t x, std::int32_t y, std::span<const std::uint16_t> region_layer, std::int32_t n);
```

**Cover** (one rule for the reader, the drawing, the viewer and the 3D track): a point mark covers (x, y) when (x − mx)² + (y − my)² ≤ radius², inside the map (the disc is clipped at the edge, R-7); a region mark covers every cell whose `region` layer value is its `region`. `load` reads `land_mark`, the meta keys of 9.3, the `region` layer, and through `history` and `sites` the inputs of 2; it runs `land_mark_tables_problem` and returns its first error. `history` and `sites` may be null only when `land_mark` is empty. `source` is not stored; `load` decides it from the event's kind (and, for an M10 or M13, from the god's camp). Indexes are sorted vectors; `at_cell` tests the rows whose bounding box holds the cell (a sorted list by `y − radius`), no unordered container. Every consumer (report, `render`, the viewer, the 3D track, P6-07) loads through it.

## 11. Reader checks (`land_mark_tables_problem`, `worldgen/src/derive/mark_checks.cpp`)

In this order; the first failure is returned. Prefix `land_mark: `.

| # | Check | Message |
| --- | --- | --- |
| L0 | a world without `marks` in `meta.stages` has no row; a world with rows has a history | `land_mark: rows in a world without marks`; `land_mark: the table has rows but the world has no history` |
| L1 | ids 1, 2, … with no gap, ascending | `land_mark: m<id> is out of place` |
| L2 | `kind` in 1 to 8; `radius` in 0 to `MARK_RADIUS_MAX`; `strength` ≥ 0; (x, y) inside the map; `region` an id of `region` | `land_mark: m<id> has a bad value` |
| L3 | `event` an existing event whose kind is allowed for the row's `kind` (table below); `year` = its year, except M5 (the settlement's `ruined_year`), M10, M13 (the site's `origin_year`) and M15 (the holding's `from_year`), each of which must also equal the event's year | `land_mark: m<id> does not fit e<event>` |
| L4 | place: a point mark: `radius` ≥ 1 and `region` = the `region` layer at (x, y); a region mark: `radius` 0, (x, y) the seed cell of `region` | `land_mark: m<id> has a bad place` |
| L5 | coverage and values: the rows are exactly the intents of 4.2 with the values of 4.2 (radius with the meta tuning), in the order of 5 | `land_mark: <battle e<id>|event e<id>|settlement t<id>|site s<id>|artifact a<id>> has <n> marks of kind <k>` for a missing or extra mark; `land_mark: m<id> has bad values` for a wrong value; `land_mark: rows out of order at m<id>` |

Allowed event kinds by mark kind (L3): 1: 22, 23, 71, 85; 2: 12, 13, 37; 3: 11; 4: 25; 5: any event that is some settlement's `ruin_event`; 6: 43, 48, 49; 7: 42, 108, 131; 8: 43, 92, 96, 108, 131, and the kinds that open a state-4 holding (the `event` of an `artifact_holding` row of state 4). L5 recomputes everything, so L3 and L4 exist to give a telling message first.

## 12. Determinism notes (for the auditor)

- Integer arithmetic only: `isqrt` exact on int64 (squares in `checked_mul`; the cover test (dx² + dy²) with |dx|, |dy| ≤ 2048 fits in int64); no floating point anywhere, the drawing included.
- No random draw; no stream. Every value is a function of rows stored in the world and the tuning.
- Sources are visited in ascending id of their own table (events, settlements, sites, artifacts); intents sorted by (`event`, `kind`, key) with `std::sort` on a total order; "first" is always by id or `seq`.
- Inputs are the rows committed in the same run; `SiteIndex` built from them (P6-04 S-R9, P6-03 audit D2 carried: a resume path into `marks` must load through the readers).
- E from the history tables.
- No REAL column; rows written in id order; meta keys in key order. No unordered container, pointer value, clock or thread count in any output.

# Part 4. Report and drawing

## 13. World report v6 (`report`)

Header `# worldgen report v6`. Every v5 line is unchanged. A section **`[land_marks]`** is appended after `[derived_sites]` when `meta.stages` holds `marks`. Integers only.

```
[land_marks]
marks = <rows>
by_kind = <1>/<2>/<3>/<4>/<5>/<6>/<7>/<8>
region_marks = <rows with radius 0>/<of kind 6>/<of kind 8>
by_source = <M1>/<M2>/.../<M15>
radius_p50 = <p50 of radius over point marks>
radius_max = <largest radius>
at_max_permille = <point marks whose radius equals their group's max> x 1000 div <point marks>
battles_marked = <battles with a mark>/<battles>
plague_villages_marked = <settlements with an M2 event that have a mark>/<settlements with an M2 event>
blights_marked = <blights with a mark>/<blights>
refuges_marked = <42 events and kind-7 sites with a mark>/<42 events and kind-7 sites>
covered_land_permille = <land cells covered by any mark at E> x 1000 div <land cells>
```

Zero denominators print 0. p50 as P6-03 16 (the lower median). The text is part of the cross-platform contract.

As built: the land of `covered_land_permille` is every cell with `region` layer > 0, lakes inside a region included (L-K2). In `at_max_permille` the fixed-radius sources (M11, M15) never count in the numerator but count in the denominator.

## 14. Drawing

### 14.1 Land marks (`draw_land_marks`, `src/inspect/marks_draw.cpp`)

```cpp
struct MarkerOptions { ...; bool land_marks = true; bool site_groups = true; };   // site_groups: 15.1
void draw_land_marks(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                     const LandMarkIndex& index, std::span<const std::uint16_t> region_layer, std::int64_t year,
                     const MarkerOptions& options);
```

Marks are areas, not glyphs: they are tinted onto the map and never crowd as glyphs do, so the grouping rule of 15.1 does not apply to them (Paul's ruling 1 asked to apply it "if they can crowd"; R-8). For each map cell, the **shown mark** is, among the marks of `in_year(year)` that cover it (10), the first by (kind priority, then smallest id), priority 8 corrupted, 6 ravaged, 1 battlefield, 4 sacked, 2 plague, 3 famine, 5 ruin, 7 refuge; point marks before region marks. A region mark tints only the cells with (x + y) mod 4 = 0 (a hatching), and only where no point mark is shown. Each pixel of a tinted cell: `out = (c × (16 − a) + t × a + 8) div 16` per channel, t the kind's colour, a = 6, or 3 when `year − mark.year ≥ OLD_RUIN_YEARS` (an old mark, P5-06 25.1's age). Colours (constants `MARK_COLOUR_<KIND>`): battlefield (170, 30, 30), plague (120, 160, 40), famine (170, 150, 60), sacked (120, 40, 20), ruin (110, 100, 90), ravaged (200, 90, 20), refuge (20, 110, 60), corrupted (90, 20, 90). Water cells are not tinted: as built (L-K2), the untinted water is `region` layer 0 (the open sea); a lake inside a region is tinted, and a region mark covers the lakes of its region. Nothing when `land_marks` is false.

**Order of the whole overlay** (CLI `render --markers` and the viewer): `draw_land_marks`, `draw_routes`, `draw_site_markers`, `draw_markers`.

### 14.2 CLI

`render ... --markers` draws land marks with the rest; `--no-land-marks` turns them off (default on). No new composite: the overlay is drawn over every composite, as roads are (overview's "marks composite" is read as this overlay, R-9). File names unchanged.

## 15. P6-04's drawing follow-ups

### 15.1 Grouped sites (Paul, 2026-12-14: "as you are now but then to allow zooming it to show more detail")

`draw_site_markers` gains a **grouped form**, used when `options.site_groups` is true:

1. Let S be the sites of `index.derived(year)` of kinds 11 (battlefield, when `battlefields`), 12 barrow and 14 grave (when `tombs`), ascending id. Tombs are not grouped: burial grounds are already one glyph (P6-04 L-S9).
2. **Groups**, greedily: for each s in S in ascending id that is not yet in a group, let G(s) = the members t of S not yet in a group with cheb(t, s) ≤ `SITE_GROUP_RADIUS` (6 cells, 96 m), s included. When |G(s)| ≥ `SITE_GROUP_MIN` (7), G(s) becomes a group; otherwise s stays free (and may join a later group).
3. Each group is drawn once, at its **centre** (floor of the mean x, floor of the mean y of its members), as glyph **32 `site_group`**: radius 4; body (class 2) the cells with max(|dx|, |dy|) = 3, and the cells with |dx| = |dy| ≤ 2 (a framed cross); outline by P6-04 16.1's rule; fill `MARKER_BATTLE` when the group holds a battlefield, else `MARKER_BARROW`. Groups are drawn in ascending id of their seed, before the free sites.
4. Free sites are drawn as in P6-04 16.2.

The constants `SITE_GROUP_RADIUS` and `SITE_GROUP_MIN` are in map cells, so a group is the same ground at every map size. `LandMarkIndex` is not involved. A function `site_groups(const SiteIndex&, std::int64_t year, const MarkerOptions&)` returns the groups (seed, centre, members ascending) for the viewer's hover and label.

**CLI**: `render --markers` always draws the grouped form (the overview form; `MarkerOptions::site_groups` defaults to true). **Viewer**: grouped when the map zoom is below `SITE_GROUP_ZOOM` (a viewer constant, initial 6 screen pixels per cell, which the viewer engineer may set once from the review), the individual glyphs at or above it.

### 15.2 The burial-ground headstone (critic's second look (b))

A tomb glyph of a burial ground (a kind-13 site with `burial_settlement` ≠ 0) is drawn clear of its settlement's plate. With (dx, dy) = tomb cell − settlement cell, d = max(|dx|, |dy|) and C = `BURIAL_CLEAR` = r_s + 3 + 1, r_s the largest radius `marker_glyph` gives any settlement `GlyphKey` (a constant computed from the glyph table; 8 when r_s is 4): when d ≥ C the glyph is at its cell; when 0 < d < C its centre is the settlement cell + (q(dx), q(dy)) with q(v) = sign(v) × ((|v| × C + d div 2) div d); when d = 0 (a level-3 placement), the settlement cell + (−C, +C). The offset is a function `burial_glyph_offset(tomb, settlement)`, used by the drawing, the viewer's hit test and its hover; the row's cell is unchanged. Both forms of 15.1 apply it. As built, C = 10 cells (`inspect::burial_clear()`, computed once from the glyph table).

### 15.3 Audit advisories closed (no world byte)

- **A5**: `sites.cpp` takes the largest corruption of a figure with `std::max` and the smallest fallen figure of a battle with `std::min`, so neither depends on input order.
- **A6**: `SiteIndex::from_rows` stable-sorts `burial_` after filling it, as `by_cell_`. As built, `SiteIndex::from_rows` requires its rows in id order (as `load` gives them); a caller with another order sorts first.
- As built: `SiteIndex::settlement_cell` is public API (L-K5). No test of A5 is required (L-K6).

P6-04's A1 to A4 are not taken here (24 item 3).

## 16. The 2D viewer

- **Load.** `HistoryState` loads `LandMarkIndex` after `SiteIndex`; a load error is shown as the history error is.
- **Markers group.** A box `Land marks`, on by default, after `Tombs and graves`; key list rows for the eight kinds with their colours (shown while the box is on), and a row `old mark (1500 years or more)`.
- **Hover.** History markers first, then derived glyphs (a group glyph reads `<n> sites: <b> battlefields, <r> barrows, <g> graves, <first year> to <last year>; zoom in to see them`), then marks: a cell covered by marks at the shown year adds `; marked: <kind word> (<source word>, <year>)` for each covering mark, smallest id first, at most four, then `; and <k> more` (one line, as P6-04 S-R19). A region mark reads `(<source word> of <region name at the shown year>, <year>)`.
- **Group label.** At zoom below `SITE_GROUP_ZOOM`, each group glyph has a text label with its member count beside it.
- **Browser.** An event's detail gains `marked: <kind word> at (<x>, <y>), <radius> cells` (or `, the whole region`) for each mark of `of_event`, a link that centres the map on the cell.
- **Headless checks.** L0 (`--expect-land-marks`): the overlay equals `draw_land_marks` from the check's own index at three years; the hover of a cell inside a battlefield mark names `battlefield (battle, <year>)`; with the box off no tinted pixel remains. L1 (`--expect-blight-mark`): a blight's mark covers the tower and has the radius of its strength; its event detail has the `marked:` line. L2 (`--expect-region-mark`): a region mark hatches its region and its hover names the region. L3 (`--expect-refuge-mark`): a mark of kind 7 from a 42 or a kind-7 site. S5 (`--expect-site-group`): at a zoom below `SITE_GROUP_ZOOM` a group glyph and its label are drawn and equal `site_groups`; at or above it its members' glyphs are drawn. S6 (`--expect-burial-offset`): a burial ground with d < C is drawn at `burial_glyph_offset` and hit there. M28: every `markers-<Y>.png` comparison draws land marks, routes, derived sites (grouped), then markers.
- **Check worlds.** P6-04's (seeds 90, 272, 161 at 512) where they hold the witnesses; scan witnesses `mark_<kind>` for the eight kinds, `mark_region_ravage`, `mark_region_deep`, `mark_blight`, `mark_dark_sanctum`, `mark_relic`, `site_group`, `burial_offset`. Blights (about one world in three at 1024) and rule-8 renamings are rare at 512: the scan script picks a fourth world at 512 for L1 and L2 if none of the three holds them, and reports a witness it cannot find in seeds 0 to 499 to the lead.

### 16.1 As built (viewer notes, both parts)

- **Load and overlay.** `HistoryState` loads `LandMarkIndex` after `SiteIndex`; a failure shows `land marks: <code>: <message>` and leaves the rest loaded. The tints and the region hatching are drawn into the map tiles over whatever view is shown (every layer, not only the territory composite), with the library's formula, before the routes; overlay order as the CLI (14.1). Only changed tiles are uploaded.
- **Box and key.** `Land marks`, after `Tombs and graves`, on by default; key rows `<kind word> mark` for the eight kinds and `old mark (1500 years or more)` (a checkered swatch), shown while the box is on and the world has marks.
- **Hover.** The marks text is added to the cell's hover only, never to a glyph's: `; marked: <kind> (<source>[ of <region name at Y>], <year>)`, at most four, then `; and <k> more`. A group hover uses the singular for a count of 1 and keeps zero counts.
- **Groups.** `SITE_GROUP_ZOOM` = 6 screen pixels per cell (unchanged). Below it a group glyph 32 with a count label; at or above it the members. Crossing the zoom redraws glyphs only, uploading no tile.
- **Browser.** `marked: <kind> at (x, y), <r> cells` (or `, the whole region`) per mark of `of_event`, a link that centres the map.
- **Checks.** L0 to L3, S5, S6 and M28 with the options of 16; amended H6, S0, `expected_marker_rows` and the legend; R0 to R5 run with the box off. Four check worlds at 512: seed 90 (main; L0, S5, S6, M28), 272 (vassal and sea; L0, S5, S6, M28), 161 (refuge, exile and sea route; L0, L2, L3, S5, S6) and 3 (blight; L1, the smallest seed with a blight mark, run alone). `gdext-headless-check`'s viewer step has 240 s and its CTest entry 600 s (was 300).
- **P6-05a, lines by zoom** (Paul, 2026-12-14; viewer only, `render` keeps the raster form). From `VECTOR_ZOOM` = 2 screen pixels per cell, roads and pass roads, trails, sea routes (with their harbour stubs), old roads and bridges are drawn as screen-space lines of constant width (road and old road a 6 px case and 2 px core; sea route 2 px dashes 8 on 4 off; trail 2 px dots every 4 px), from each chain smoothed by two Chaikin passes once per world (display code, floats, nothing reaches the world). At zoom 2 they equal the overlay's cells, so the cross-over does not jump. Below 2 the tiles show the raster overlay as before. Markers already keep their size on screen. Checks Z0 to Z3; option `--raster-lines` keeps routes in the cells at every zoom. Terrain, territory colours, land-mark tints and hatching stay in the cells, and so do **rivers and borders**, which are drawn into the composite images by the library (31).

# Part 5. Targets and tests

## 17. Invariants (every seed; property tests and the reference)

1. **Coverage** (hard, X7): every battle has exactly one battlefield mark; every event of M2 to M4, M6, M7, M9, M11, M14 meeting its condition one mark; every ruined settlement one ruin mark; every kind-7 site one mark (kind 7 or 8 by its god); every kind-43 event of rule 7 or 8 one region mark; every evil artifact lost at a cell one mark; no other row.
2. **Place** (hard, X7): every mark's event exists and is of an allowed kind (11); a point mark lies in its region with radius 1 to 128 and its centre inside the map; a region mark has radius 0 at its region's seed.
3. **Battlefields on P6-04's cells**: every M1 mark's centre is the cell of its battle's `derived_site` row.
4. **Values and order**: rows exactly 4.2 and 5 with the meta tuning.
5. **Identity** (hard, overview 5.2): every table that exists at 0.46.0 except `meta` equals 0.46.0's on the same seed and parameters; both history reports byte-identical.
6. **Determinism**: two runs give identical bytes; the thread count of earlier stages changes nothing.
7. **Groups** (drawing): every grouped site lies within `SITE_GROUP_RADIUS` of its group's seed; no site is in two groups; every group has at least `SITE_GROUP_MIN` members.

## 18. The 3D track (told, not specified; its own V3D stage, overview 4 item 38)

- Read `LandMarkIndex` only (and `mark_covers`), never the table.
- **Corrupted woods**: V3D-09 7.2's rows 6 (blight, fixed radii 400 and 2,000 m) and 7 (hold lost) are replaced by the corrupted marks (M11 to M15) with their radii; rows 8 and 9 (ruins with ending 2 or 3) by the ruin, overrun and plague marks; rows 1 to 5 (lairs and living monsters) and 10 (evil land) stay as they are, being state at a year. How strength and age set c(Y) inside the radius is the track's (Q-P6-05-2).
- Battlefield earthworks and mounds within battlefield marks (P6-04 18 deferred them here); fields gone wild in plague, famine and ruin marks; dead trees and scorched rock in ravaged marks; denser, stranger wood in refuge marks.
- Old roads and ruined bridges: `RoadIndex::old_roads` and `crossing` (R-6).
- `gdext-terrain-check` stays green on seed 43 at 512 in this branch: nothing in `gdext/src/terrain/` changes here.

## 19. Targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199; X = 2048 seeds 0 to 9; FA-05's variant sets for the invariants)

Every target is for 1024. Rows marked "X too" are also measured at 2048 and reported (Paul leans to 2048 as the default size); their bound applies there unless stated.

| # | Target | Bound | X too |
| --- | --- | --- | --- |
| LM1 | invariants 1 to 4 and 7 (X7: every battle, blight, plague village and hidden refuge has a mark) | hard, every world of every set | yes |
| LM2 | identity, invariant 5 | hard; `hash --detail` differs from 0.46.0 only in `file`, `schema`, `table meta` and `table land_mark`; both history reports only in `generator_version` | yes (seeds 0 to 2) |
| LM3 | kinds present | battlefield, plague, ruin and ravaged marks each in at least 95% of default worlds; sacked and refuge in at least 50%; corrupted (any of M11 to M15) in at least 50% (interim; the lead restates after the first measurement, since its sources are history's) | yes, reported |
| LM4 | extent | `covered_land_permille` per-world median at most 150 at 1024 (marks dress places, they do not cover the map); reported at 2048 | yes |
| LM5 | radii | `at_max_permille` at most 300 pooled (a group whose marks mostly hit the cap is mis-tuned) | yes |
| LM6 | size | `land_mark` at most 64 KB at 1024, per-world median; at 2048 at most 256 KB | yes |
| LM7 | time | `generate` seed 0, release: at most 0.46.0's processor time + 0.2 s at 1024; + 0.8 s at 2048; `LandMarkIndex::load` under 50 ms at 1024 | yes |
| LM8 | drawing | at the CLI's form, no 13 × 13 box of the map holds more than `SITE_GROUP_MIN` − 1 free battlefield, barrow and grave glyphs (the critic's dark mass gone); groups per world reported | reported |

Reported only (A, B and X): marks per world by kind and by source (median, max); region marks per world; refuge marks from 42 against kind-7 sites; corrupted marks by source; blights by strength; rows per settlement (most marks at one cell); the file growth of seed 0.

**Calibration**: at most one round (a Sonnet agent) on the radius fields for LM4 and LM5. Any other miss goes to the lead. A move changes only `land_mark` rows and `meta`.

### 19.1 Measured (validation review; no calibration round was needed)

A = 1024 seeds 0 to 99, B = 100 to 199, X = 2048 seeds 0 to 9 and 10 to 19.

| # | A | B | X | Verdict |
| --- | --- | --- | --- | --- |
| LM1 | `check-world` clean; battles 9,824 of 9,824, plague villages 6,513 of 6,513, blights 35 of 35, refuges 135 of 135 marked | 9,306/9,306, 6,634/6,634, 19/19, 148/148 | 20 worlds clean; battles 4,726/4,726 and 4,354/4,354, blights 7/7 and 8/8 | pass (invariant 7 by ctest and the drawing check) |
| LM2 | seeds 0 to 9: only `file`, `schema`, `table meta`, `table land_mark`; history reports only `generator_version` | | seed 0 only | pass |
| LM3 | battlefield, plague, ruin, ravaged 100%; sacked 99%; refuge 65%; corrupted 73% | 100%; 100%; 65%; 66% | refuge 9 of 20 (45%), corrupted 18 of 20 | pass at 1024; 2048 reported |
| LM4 | median 76.5 (13 to 191) | 75 (14 to 177) | 56.5 and 60 | pass |
| LM5 | 38.3 pooled (max 121) | 41.5 (max 265) | 52.2 and 45.0 | pass |
| LM6 | 16 KB median, max 32 KB | 16 KB, max 28 KB | 52 and 54 KB, max 92 KB | pass (`dbstat` pages, an upper bound) |
| LM7 | seed 0: +0.13 s user (mean of two runs) | | +0.16 s | pass on `generate`; `LandMarkIndex::load` not measured |
| LM8 | at most 10 free glyphs in a 13 x 13 box; 64 worlds over 6 | max 10; 60 worlds over 6 | max 10; 18 of 20 | reported, accepted as built (L-K7) |

Reported: marks per world median 388 (max 993) A, 405 (820) B, about 1,700 to 1,800 X; region marks median 2; most marks at one cell median 12 (max 36 at 1024); `radius_p50` median 4, `radius_max` at most 80; seed 0's file grows 12,288 bytes at 1024 (0.18%). Corrupted sources present in A (B): M11 31% (18%), M12 19% (17%), M13 9% (14%), M14 24% (25%), M15 45% (39%); M8 92% (83%).

Hash cases (21): the eight kinds appear in the 13 cases with history (refuge and corrupted in 6); M12 and M13 in none. No 1024 world of seeds 0 to 199 holds all of M8, M11, M12, M13 and M15, so no twenty-second case was added (21); seed 68 at 1024 holds M8, M11, M12 and M13 (31).

## 20. Tests required

### 20.1 Shards (new entries only, overview 7.4)

| Entry | Files |
| --- | --- |
| `worldgen-tests-marks` | `derive_marks_p605_test.cpp`: data and `marks_radii`, schema 24 refusal of 23, meta keys, reader L0 to L5 on corrupt copies (exact messages, first error), report v6, `draw_land_marks`, the grouped form, the burial offset, A5 and A6 |
| `worldgen-tests-marks-unit` | `derive_marks_p605_unit_test.cpp`: each source M1 to M15 on hand grids, `isqrt` and `mark_radius` at edges, order and keys, cover |
| `worldgen-tests-marks-golden` | `derive_marks_p605_golden_test.cpp` |
| `worldgen-tests-marks-property-a`, `-b` | `marks-small` seeds 0 to 9 at 512; shipped seeds 0 to 9 at 512 |
| `worldgen-tests-slow-marks` | suite `marks-slow`: shipped seeds 0 and 1 at 1024, seed 3 at 2048 |
| `worldgen-cli-tests-marks` | `cli_marks_test.cpp`: `--until sites` and `--until marks`, report v6 absent and present, `render --markers` with and without `--no-land-marks` |

Adapter `worldgen/tests/derive/p6_05_api.hpp` (with `_impl.hpp`), checks `p6_05_checks.hpp`.

### 20.2 Required tests

1. **Data**: every bound; `marks_radii` each message and all at once; `MarksTuning{}` equal to the shipped file; the id required.
2. **Radius**: `mark_radius` at s = 0, at the cap and one below; `isqrt` at 0, 1, 2^62, 2^63 − 1.
3. **Sources** (grids): each of M1 to M15, with the conditions' edges (`dead` 0 and 1; `raid_min_dead`; rule 6, 7, 8 on kind 43; a 43 with no monster cause; a sanctum of a good, neutral and evil god; a lost artifact evil and not, open and closed, with a cell outside the map; a ruin event of two settlements; a `hold_lost` that is also a ruin event; a tower outside its event's region).
4. **Order**: ties of (`event`, `kind`) broken by key.
5. **Reader**: L0 to L5 each by one corrupted copy, among them a mark kind with a disallowed event, a point mark of radius 0, a wrong radius under the meta tuning, a missing meta key, two rows swapped.
6. **Report v6**: every key on a fixture world; absent under `--until sites`.
7. **Drawing**: tint arithmetic per pixel, kind priority, hatching, old marks, water untouched; overlay order; grouped form (6 sites: none grouped; 7: one group; two overlapping candidate groups resolved by id; centre flooring; fill colour without a battlefield); `site_groups` matches the drawing; the burial offset for d = 0, 1, C − 1, C.
8. **Property**: invariants 1 to 7 on 20.1's seeds; identity against `--until sites`.
9. **A5, A6**: `from_rows` with burial tombs out of order; the stage's two lookups on reversed input give the same rows.

### 20.3 Reference

`worldgen/tests/reference/p6_05_land_marks_reference.py` reads a generated world file and recomputes, from this text without the C++, every `land_mark` row, the meta keys and the `[land_marks]` lines. Commands: `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped|DIR]`, `dump <db>` (rows by source, for 19's reported counts), `selfcheck`. `p4_markers_reference.py --version 0.47.0` draws 14.1, 15.1 and 15.2; `p3_data_reference.py` knows the id `marks`.

### 20.4 Fixtures

`marks-small`: the `sites-small` world at 512 with `worldgen/tests/data/marks/derive/marks.toml` (small `*_max` so that caps are reached; `raid_min_dead` 50); hand data `worldgen/tests/data/marks/grids.txt` (regions, settlements with census rows, sites, monsters with kinds, artifacts and holdings, gods, and events with participants, values and causes) for 20.2 items 3, 4 and 7.

## 21. Golden values and CI

- **Golden file** `worldgen/tests/golden/p6-05-marks.txt` from the reference: constants, codes, fields, radius vectors, grid rows, reader lines, the `[land_marks]` lines, drawing hashes of the grids (land marks, groups, burial offset), and the world cases `marks-small` 0 to 4 at 512 and shipped 0 and 1 at 1024 (`table land_mark` hashes).
- **Identity golden** `worldgen/tests/golden/p6-05-identity.txt`: every layer, every table that exists at 0.46.0 except `meta` (`derived_site`, `site_layout`, `dungeon`, `event_site`, `road`, `site` included), both history reports, of shipped 0 and 1 at 1024 and `roads-sea` 8 at 512, recorded from 0.46.0; it must not move.
- **Older goldens.** Only (a) by L-M1, version constants (generator 0.47.0, schema 24, world report header v6): the `table meta` lines, the world-file hashes of `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, and whole-report hashes (which also cover the appended `[land_marks]` of a world that ran `marks`); the table lists of fixtures that print the empty new table (`p3-07-report.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt`, `p6-02-roads.txt`, `p6-04-sites.txt`'s constants) and `p3-01-data.txt` (the data roots now hold `derive/marks.toml`); and (b) the marker goldens: `p4-04-markers.txt` and every hash case's `markers.txt` (land marks under the overlay, grouped sites, the burial offset). Every `table` line of a table that exists at 0.46.0 other than `meta` stays.
- **Hash cases**: twenty-one at 0.46.0. Validation reports which of the eight kinds and of M8, M11, M12, M13, M15 the cases hold; if any of them is missing from every case, it proposes one 1024 case `p6-marks-1024` (the twenty-second) holding all, else none is added.

### 21.1 Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the stage, tuning id, schema 24, `LandMarkIndex`, reader checks, report v6; A5 and A6 | generator engineer | 2 to 13, 15.3 |
| B | `draw_land_marks`, the grouped form, the burial offset, the CLI | generator engineer | 14, 15.1, 15.2 |
| C | tests, reference, fixtures, golden files | test writer | 17, 20, 21 |
| D | box, key rows, hover, group label and zoom, browser lines, checks L0 to L3, S5, S6, M28, scan witnesses | viewer engineer | 16 |
| E | audit | determinism auditor | 12 |
| F | calibration (one round) | Sonnet agent | 19 |
| G | validation (A, B and X; the variant sets) | validation specialist | 17, 19, 21 |
| H | world critic: map crops with marks and grouped sites, hover texts, of 16 worlds (eight at 2048) | world critic | 14 to 16 |

# Part 6. Carried items, readings, proposals, questions

## 22. Carried items

| Source | Item | Here |
| --- | --- | --- |
| Overview 4 item 38 | The 3D preview's fixed radius around a blight | 18: the track switches to `land_mark` in its own V3D stage |
| Overview 4 item 42 | Kind 43's `rule` and kind 92's `strength` kept for land marks | M8, M11, M12: read, not changed |
| Overview 8 X7 | Every battle, blight, plague village and hidden refuge has a mark | 17 invariant 1, LM1 |
| P6-04 25 item 2, 18 | Battlefields' extent and earthworks | M1 on P6-04's cell |
| P6-04 25 item 8, 1.1 | Abandoned roads and ruined bridges | 4.3: no row; `RoadIndex` |
| P6-04 critic, second look (a); Paul 2026-12-14 | Crowded battlefields, barrows and graves | 15.1: grouped when zoomed out, individual when zoomed in; the CLI draws the grouped form |
| P6-04 critic, second look (b) | The burial headstone under its capital | 15.2 |
| P6-04 audit A5, A6 | Input-order lookups; unsorted `burial_` | 15.3, closed |
| Paul 2026-12-14 (Q-P6-04-8) | Dungeon prizes as P6-04a | not here. **P6-04a may add `derived_site` and `dungeon` rows**: this stage reads only battlefields (`battlefield_of`) and does not assume the derived-site or dungeon tables are final; if P6-04a merges first, the identity golden is recorded from its version and 0.46.0 above reads as that version |
| Paul 2026-12-14 (2048 default) | Size-dependent numbers | 2: every radius in 16 m cells, the same ground at every size; 19: targets at 1024, "X too" at 2048 |

## 23. Readings (for `proposals.md` with the entry of 25)

- **R-1** The causes are design 7's list read as M1 to M15: raids, overruns and holds lost as "ravaged by monsters"; sacks and ruins as "sacked and abandoned places"; kind 42 refuges and kind-7 sanctums of non-evil gods as "hidden refuges"; blights, rule-8 regions, dark sanctums, holds lost and evil relics lost at a cell as "places of evil history". The relic is an addition (design 7's list says "such as"); it gives P6-07's cast-out hooks a visible clue (Q-P6-05-1).
- **R-2** A plague village is a settlement with a plague event that killed (M2); every such event marks.
- **R-3** Marks never end and are never replaced; age is the runtime's.
- **R-4** Overlapping marks are combined by the runtime; the stored rows are not merged.
- **R-5** A point mark's region is the region of its centre cell (so X7's "lies in its region" holds by construction); the event's region may differ for a tower or relic.
- **R-6** Abandoned roads need no mark row (4.3).
- **R-7** "Extents inside the map" (X7) is read as a centre inside the map and a radius at most 128; a disc is clipped at the map edge.
- **R-8** Land marks are areas drawn as tints, so they do not crowd; Paul's grouping rule applies to glyphs only.
- **R-9** The overview's "marks composite" is an overlay over every composite (14.2), as roads are.
- **R-10** Strength has a unit by source (dead, people, might, years, blight strength 1 to 3, 0 for a relic); the stored row needs no unit column, since the event's kind names the source.
- **R-11** No meta key but the tuning echo; the reader recomputes radii from it.
- **R-12** A faerie refuge is not made larger in the record: the race is read through the event's founder; the runtime makes it "stranger" (design 7). Folded into Q-P6-05-1.

## 24. Deferred and open

1. The runtime's falloff, the combination of overlapping marks, and how age overgrows a mark (Q-P6-05-2).
2. Divine marks (104), divine curses (101) and tyranny (120) as land marks: no ground named in the design.
3. P6-04's audit advisories A1 to A4 (not taken: no world byte, and this stage does not touch the code they name beyond A5); P6-04's other open items (32) stay with P6-04a or P6-10.
4. P6-04a's new rows: a later stage may add marks for new derived sites (a dragon's lair drawn by a cast-out relic would already carry M15's corrupted mark).
5. `SITE_GROUP_ZOOM` is set once by the viewer engineer from Paul's look; the library constants stay.

## 25. Proposals entry (for the lead to file as one entry, "P6-05 Land marks")

1. **"Schema 24: land marks (P6-05)."** Table `land_mark (id, kind, region, x, y, radius, year, event, strength)`, kinds 1 battlefield, 2 plague, 3 famine, 4 sacked, 5 ruin, 6 ravaged, 7 refuge, 8 corrupted; `radius` 0 a whole region, else a disc in 16 m cells; written by the derivation stage `marks` after `sites`; no other table changes; world report v6 (`[land_marks]`); generator 0.47.0; empty world expected 61 pages.
2. **"Which history leaves a mark."** R-1, R-2 and 4.3.
3. **"Marks never end."** R-3, R-4.
4. **"Land mark extent."** Overview R6 as built: a radius from the cause's strength by an integer square-root rule with tuning in `derive.marks`, or a whole region for ravage and the deep.
5. **"Crowded derived sites by zoom (Paul, 2026-12-14)."** Grouped with one glyph and a count when zoomed out, individual when zoomed in; the CLI draws the grouped form.

## 26. Questions for Paul (decided)

**Decided 2026-12-14: Paul answered Q-P6-05-1 to 4 all as recommended; the build stands as below.**

Each with a recommendation the build follows meanwhile. The lead adds rows Q-P6-05-1 to 4 to `docs/questions-for-paul.md`.

**Q-P6-05-1. Which causes mark the land?** **Recommendation:** design 7's list as 4.2 reads it: battles, plagues and famines that killed, sacks, every ruin, monster raids that killed, overruns, regions renamed for ravage, hidden refuges and sanctums, and for corrupted woods blights, regions named for a horror, dark sanctums, holds lost to a horror and evil relics lost in the wild. Not captures, sieges or other renamings; no extra size for faerie refuges in the record (the game makes them stranger). **Meanwhile:** as recommended.

**Q-P6-05-2. Do old marks fade away?** **Recommendation:** no mark is ever removed; the game softens it with age (more overgrown, as design 7 says) but a trace stays, as every ruin stays. The 2D viewer shows marks 1,500 years old or more at half strength. **Meanwhile:** as recommended; the 3D track decides its own curve.

**Q-P6-05-3. How large are the marks?** **Recommendation:** a battlefield from 16 m for a skirmish to about 190 m for the greatest battles; plague and famine pits up to about 130 m round their village; a ruin's wild fields up to about 190 m; a monster's ravage from about 50 m (ogre) to 160 m (the greatest horrors); a hidden refuge's wood about 130 to 320 m; a blight 480 m, 800 m or 1.3 km by strength; a region renamed for ravage or a horror marked whole. The same sizes on every map size. **Meanwhile:** as recommended (8).

**Q-P6-05-4. Should every raid leave its own mark?** A town raided twenty times gets twenty ravaged marks at one place, which the game combines. **Recommendation:** yes, each raid that killed, so every raid stays traceable; the game shows the youngest and strongest. Alternative: one mark per monster and town, at its last raid. **Meanwhile:** as recommended.

## 27. Points for the lead

1. The overview's table sketch is kept exactly (no `end_year`, no source column); 10's `source` is decided at load.
2. No stream is added; the stream registry stays at 164.
3. The twenty-one hash cases may lack a blight or a rule-8 region at 1024; validation checks before proposing a twenty-second (21).
4. If P6-04a is merged first, re-base the identity golden and the version numbers (22).
5. Paul's ruling 1 is written as decided (15.1), not as a question.

# Part 7. As built (r2)

Sections 29 to 31; 28 is not used.

## 29. Rulings (lead, 2026-12-14)

- **L-K1** There are 32 `marks.*` meta keys, one per field of 8; 9.3's "29" was a slip.
- **L-K2** Untinted water is `region` layer 0; lakes inside a region are tinted and count as land for `covered_land_permille` (13, 14.1).
- **L-K3** E is the history's end year from meta (6000 by default) (2).
- **L-K4** Fatal: a blight strength outside 1 to 3, a ruin with no ruin event, a kind-7 site with no god, a battle with no battlefield (4.2).
- **L-K5** `SiteIndex::settlement_cell` is public API (15.3).
- **L-K6** Audit advisory A5 (P6-04) needs no test (15.3).
- **L-K7** Target LM8 stays "reported": a group needs 7 sites within 6 cells of one seed, so a 13 by 13 box not centred on a site can hold up to 10 single glyphs. Accepted as built (19.1).

## 30. As built

- Code as 3; generator 0.47.0, schema 24, world report v6, history report v23, 164 streams, 148 event kinds. No implementation defect was found in integration.
- The `land_mark` DDL is as 9.1. **`docs/specs/schema.md` still lacks it** (its DDL section is at version 23; `p3_report_reference.py` takes the DDL from this spec when stamping 0.47.0): open (31).
- Headstone clearance `BURIAL_CLEAR` = 10 cells (15.2).
- `SiteIndex::from_rows` requires rows in id order (15.3).
- Intents are sorted with `std::stable_sort` on (event, kind, key); a duplicate key is fatal.
- `LandMarkIndex::load` runs the reader checks L0 to L5 and returns the first error; every consumer loads through it.
- The viewer as 16.1, P6-05a included.
- Goldens: `p6-05-marks.txt` (from `p6_05_land_marks_reference.py`, `check-world` 0 differences on 200 worlds at 1024 and 20 at 2048), the identity golden `p6-05-identity.txt` (208 lines, recorded from 0.46.0, checked by hand: no C++ reader), and the older goldens re-recorded by L-M1 (integration notes).

## 31. Open after this stage

1. Audit A1: E has two sources (stage `history_params().span`, reader `meta.history_end_year`); safe by the P3-04 meta check; give `StageContext` one accessor (closes P6-04's A1 too).
2. Audit A2: L5 identifies a stored row of kind 5, 7 or 8 by its cell; two intents of one event and kind on one cell would be rejected. Cannot arise with today's catalogue; fix if it changes.
3. Audit A3: the battlefield is found by `origin_event` in the stage and by `battlefield_of` in the reader; one helper would do.
4. Audit A4: `run_marks` does not check that `history`, `routes` and `sites` ran in the same run, as its header says; check or correct the comment.
5. Cost (audit): `LandMarkIndex::load` runs `derive_marks` twice, and the report path builds a third `MarksInput` (as P6-01's A2).
6. No hash case holds M12 or M13; seed 68 at 1024 holds both (and M8, M11, not M15).
7. `LandMarkIndex::load` time (LM7's 50 ms) not measured; LM2 at 2048 ran on seed 0 only.
8. No sampled world has a deep horror's region mark (`mark_region_deep`); no check world has one.
9. Rivers and borders as lines in the viewer need a library function (composites without them, plus their geometry, or a render flag); a request to the lead.
10. Trail dots are faint at high zoom on brown ground; thicker dots would make the cross-over jump. The hover is not refreshed when a zoom crosses `VECTOR_ZOOM` with the pointer still.
11. 2048 (validation Part B, input to Paul's world-size question): artifacts (cap 40) and orders (cap 12) reach their caps in most worlds; figures median 376, above 320 in 13 of 20 worlds; dungeons with content 22.2% against 33.5% at 1024 (bound 25%); guild events up to 499 (bound 400); cults do not grow with area; refuge marks in 45% of worlds; summary median 1,148.5 lines; 4.2 times the processor time, 3.6 times the memory, 3.9 times the file.
12. For the 3D track: its preview should switch its fixed blight radius to `land_mark` (18).
13. `SITE_GROUP_ZOOM` stays 6 until Paul's review (24 item 5).

## Revision notes

- r2 (2026-12-14): as built. Rulings L-K1 to L-K7 (29) written where they apply; as-built facts (30) from the integration, impl and viewer notes; measured targets (19.1) from the validation review; viewer as built with P6-05a (16.1); Paul's answers to Q-P6-05-1 to 4 (26); open items (31). No rule changed.

- r1 (2026-12-14): first text, from design 7 and 12, P6-00 r1, P6-04 r4, P6-03 r2, FA-01 9.1 and 9.2, `schema.md` at version 23, V3D-09 7.2, the P6-04 audit and critic, the lead's brief and Paul's three rulings of 2026-12-14 (grouping by zoom, P6-04a, 2048 as a likely default).
