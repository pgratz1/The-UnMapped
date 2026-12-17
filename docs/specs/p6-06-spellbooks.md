# P6-06 Spellbooks

Status: **r2, as built, 2026-12-16.** Generator **0.49.0**, schema **26**, world report **v8**, history report v23 unchanged, no new stream (165 streams), no new event kind, site kind or glyph. Built as r1 with the lead's rulings L-B1 to L-B7 (21), each written into the section it changes, and the audit's advisories A1 to A4 closed in integration; as-built facts in 22; measured targets in 14; open items in 23. Paul decided the four questions of 20 on 2026-12-15, all as recommended. Baseline: P6-04a (generator 0.48.0, schema 25, world report v7, `derived_site` kinds 11 to 16, 48 DDL statements, an empty world 62 pages).

Read: P6-00 r2 (row P6-06, 5, 6, 8 X8, Q-P6-00-4); design 5 ("From history to play", "Magic in history"), 6 (`spellbook`, "How derivation reads the schema", "Waiting"), 9 ("Fixed spells from books"); P6-04 r4 (2, 5.1, 6.3, 7.1, 8.3, L-S6, L-S7); P6-04a r2 (2, 7.1, 7.2, PR6, 22 item 5); P5-06 (6.8, 9.3, `book`, towers and libraries); P5-08 (12.6 tower lapse and take-up; `faith_of`, temples, sanctums); FA-02 (refuges, kind 131); FA-03 (guild houses, `chapter`, 6 and 12.1); `schema.md` at version 25; the code under `worldgen/src/derive/` and `worldgen/include/worldgen/{derive,inspect,stages}/`.

## 0. Contents

1 purpose and scope; 2 terms; 3 place in the pipeline; 4 the places of a copy; 5 the fate of a place; 6 order of work; 7 tuning; 8 schema; 9 `SpellbookIndex`; 10 reader checks; 11 report; 12 viewer; 13 invariants; 14 targets; 15 determinism; 16 tests and golden values; 17 for the runtime; 18 readings; 19 proposals entry; 20 questions for Paul (decided); 21 rulings; 22 as built; 23 open after it.

## 1. Purpose and scope

History wrote named books (table `book`, P5-06 6.8): a caster wrote each at the tower or library it mastered. This stage, the pipeline stage **`spellbooks`**, derives where **copies** of each book lie at the end of history, into a new table `spellbook`, one row per copy. Every copy has a **place rule** (4) that names the recorded rows behind it, and a **state** (5) that says whether keepers still hold it, it lies abandoned, it was carried off in a sack, or it lies in its author's tomb. Every book has at least one copy (4.4).

| In P6-06 | Not here | Where |
| --- | --- | --- |
| copies of the books history wrote, at sites and settlements of the world file | the spell a book teaches; the `spell` table | spell invention, after P6 (Q-P6-00-4, reading R4) |
| | merchants' stock, a copy carried by a townsperson | runtime (design 9) |
| | great chronicles (a realm's annals, an order's roll of battles) | P6-07, its own table; it may reuse the fate and plunder rules of 5 |
| | generated lore books, tales, songs, letters lying about | runtime or enrichment after P6 (proposals, 2026-12-15) |
| | hooks that send the player to a book | P6-07 (a hook may name a `spellbook` row) |
| | a shelf or room for a copy inside a plan | P6-08, P6-09 |

History is closed: no history byte, no `site`, `derived_site`, `site_layout`, `dungeon`, `event_site`, `dungeon_prize`, `land_mark` or `road` row changes (overview 5.2). `spellbook` holds **casters' books only**.

## 2. Terms

- E = `meta.history_end_year`. Settlement u **stands at E** when it exists and `ruined_year` is NULL (`derive::settlement_stands`).
- A site s (of `site` or `derived_site`) is **open at E** when it is a `site` row with `ended_year` NULL, or any `derived_site` row (derived sites never end, P6-04 S-R12); an id of neither table is not open (`derive::site_open_at_end`).
- **First in role**: the first participant by `seq` of an event in a role, the role found by key through the compiled event catalogue, with no test of `entity_type`; 0 when none. One function, `derive::first_in_role` (`places.hpp`), serves every lookup of this stage and of 5 (audit A2).
- For a book b: its **author** f = `b.author` (role 5 caster); its **tower** T = `b.site` (kind 4; a **library** when `T.settlement` ≠ 0, else a **wild tower**; a book whose tower is no `site` row is fatal, `spellbooks: book b<id> has no tower s<site>`); its **year** y = `b.year`; its **realm** c = the first `civilization` participant of `b.event` (kind 91 `book_written`).
- **In force at y**, for a `relation` row: `since` ≤ y and (`until` NULL or y < `until`).
- **Faith of b**, X(b): the `a_id` of the `relation` row of kind `faith_of` with `a_type` 7, `b_type` 3, `b_id` = c in force at y; when several are in force, the one with the smallest `a_id`, and among rows of that `a_id` the first in table order, which is the smallest `since` (L-B6); 0 when none. That row is **b's faith row**.
- **Lore following**: a `faction` of kind 1 whose `god` has `domain` 8 (lore).
- **Guilds of learning**: the `faction` rows of kind 2 whose `subkind` is the `guild_kind` id with `key` `college` or `coven` (found by key, never by number), ascending faction id.
- **House** H(g) of a guild g: the kind-8 `site` row with `ended_year` NULL whose `origin_event` is of kind `guild_founded` (132) or `guild_house_moved` (135), found by key (audit A4), and whose first participant in the role `guild` is g; the smallest such site id; none when there is none (FA-03 G-R4 says there is always one; none is not fatal here, the rule simply gives no copy).
- **Tomb** of a caster f: rest(f) of P6-04 7.1 when it is a `derived_site` row of kind 13, that is rule 1: the tomb keyed on f, else by L-S6 the tomb of smallest id whose `origin_event` is f's `death_event` (which may be keyed on another figure); else none. As built the stage computes rest(f) with P6-04's own function `derive::resting_places` over the input of `stages::sites_input_from` (audit A3), and `derive::caster_tombs` keeps the pairs whose figure has role 5 and whose site is a kind-13 row; the reader takes rest(f) from `SiteIndex::resting_place`, which is built by the same function. There is one copy of the tomb rule.
- **Last book** of f: the `book` of largest id with `author` = f. This is exactly P6-04 8.3 item 3's book goal of f's tomb.
- **Sanctums of X**: the `site` rows of kind 7 whose `origin_event` is of kind `cult_suppressed` (108) or `cult_uncovered` (131), found by key (audit A4), and whose first participant in the role `faction` is X, ascending id, open or ended (5.2 decides).
- **Sacked town**: a settlement u with `ruined_year` not NULL and `ruin_event` ≠ 0 whose `ruin_event` is of kind `sacked` (25, by key); its **sacker** S is the first `attacker` participant of that event.

## 3. Place in the pipeline

- Stage **`spellbooks`**, after `marks`, the twelfth stage; `STAGE_NAMES` and `implemented_stages()` gain it last; listed in `meta.stages`. `generate --until marks` (or any earlier stage) skips it and leaves `spellbook` empty.
- Precondition (L-B4): the stage cannot see which stages ran; as `sites` and `marks`, it fails `spellbooks: input precondition: no region rows` when the run has no region rows. The prefix rule of `stages_until` guarantees that `history`, `routes`, `sites` and `marks` ran before it.
- Code: `worldgen/src/derive/spellbooks.cpp` (the tuning, the rules, the stage), `spellbooks_internal.hpp` (`BookFacts`, the lookups of 2), `spellbook_checks.cpp` (reader checks SP2 to SP8); public `worldgen/derive/spellbooks.hpp`, `worldgen/stages/spellbooks.hpp`; the fate and plunder helpers of 5 in `worldgen/derive/places.hpp` (`src/derive/places.cpp`), written so P6-07's chronicles can call them unchanged (23 item 2); the reader `worldgen/inspect/spellbook_index.hpp` (`src/inspect/spellbook_index.cpp`), the report in `src/inspect/spellbooks_report.cpp`.
- Inputs, as committed by the run (P6-04 S-R9): `book`, `figure`, `site`, `derived_site`, `settlement`, `civilization`, `event`, `event_participant`, `relation`, `faction`, `god`, `guild_kind`. `StageContext::civilizations()` and `StageContext::guild_kinds()` are new: `CommittedRows` gains both, filled from `write_civilization` and `write_guild_kind`. The tombs come from `stages::sites_input_from(StageContext&)` (`stages/sites.hpp`), the one builder of `SitesInput` for the sites and spellbooks stages. Tuning from `derive.spellbooks` (7).
- One thread; no draw (15). It writes `spellbook` rows, its `meta.stages` entry and its meta keys (8.3) only.

## 4. The places of a copy

For each book b, the **candidates** are formed in this order (the order decides duplicates, 4.3). Each candidate is (place code, site s, event e). Place codes:

| Code | Place | Condition (all must hold) | Site s | Event e (the reason) | Switch |
| --- | --- | --- | --- | --- | --- |
| 1 | **written**: the tower or library where it was written | always | T | `b.event` (91) | none |
| 2 | **tomb**: the author's tomb | f is a `figure` row, f has a tomb (2) and b is f's last book | the tomb | f's `death_event` | `tomb_copy` |
| 3 | **guild**: a guild of learning's house; for each guild of learning g ascending faction id, at most one candidate per g | H(g) exists, and (a) `g.founder` = f ≠ 0; or else (b) T is a library and a `chapter` row (a = g, type 7; b = `T.settlement`, type 4) is in force at y, the first in force in table order (L-B6). When (a) holds, (b) is not looked at | H(g) | (a) `g.founding_event` (132); (b) that chapter row's `since_event` | `guild_copy` |
| 4 | **lore temple**: the seat of the lore following b was written under | X = X(b) ≠ 0 is a lore following and `X.seat` ≠ 0 (L-B5: a seat of 0 gives no candidate) | `X.seat` (its founding temple, kind 6) | b's faith row's `since_event` | `lore_temple_copy` |
| 5 | **sanctum**: each sanctum of the following b was written under, ascending site id | X = X(b) ≠ 0, any god | the sanctum | the sanctum's `origin_event` (108 or 131) | `sanctum_copy` |
| 6 | **remnant** (4.4) | b has no row after 4.3 | T | `b.event` | `remnant` |

Why each is traceable: 1 by `book.site`; 2 by `book.author` → `figure.death_event` → the tomb (`event_site` link 1); 3 by `faction.founder` or the `chapter` row; 4 and 5 by the `book_written`'s realm → `faith_of` → `faction` → `faction.seat` or the sanctum's origin event. Each row stores e, so the runtime need not replay the rule.

### 4.1 Consistency with P6-04 and P6-04a (hard)

- A caster's tomb holds a copy of the author's **last book only**, the same book P6-04 8.3 item 3 names as the tomb's goal. So, when `tomb_copy` is 1, every `dungeon` row with `goal_type` 3 has exactly one `spellbook` row (`book` = `goal`, `site` = the dungeon's site, place 2), and no place-2 row names a book at a tomb whose `goal_type` 3 names another (check SP6). When `tomb_copy` is 0 no place-2 row exists and SP6 is skipped (L-B1).
- A caster's tomb with a book always has a `dungeon` row (L-S7: it has a goal). When an artifact is the goal (P6-04a 7.1 item 1 comes first), the copy is still there: `spellbook` is the record of books, and `dungeon.goal` names only the first prize.
- `dungeon_prize` holds no book row (P6-04a 7.2) and this stage writes none. `goal_type` 3 appears only on casters' tombs, so no other dungeon names a book.
- Copies at other sites that are dungeons (a sanctum, origin 4; a library town's ruin is the separate kind-15 or kind-1 site) are extra contents; they never change `dungeon` or `dungeon_prize`.

### 4.2 Plunder and fate

Each candidate of places 1, 3, 4 and 5 then passes the fate of its place (5). Place 2 never does: a tomb copy has state 4.

### 4.3 Duplicates

A book has at most one row per (site, settlement) after fate: a later candidate whose (site, settlement) equals an earlier row's is dropped, so the earlier candidate (the smaller place code) wins (also two copies plundered from one town to one capital make one row). A copy that the fate rule loses (5.2, F2) makes no row; it is counted in `spellbooks.lost` before duplicates are removed (L-B3).

### 4.4 The floor: no lost book

When `remnant` is 1 and b has no row after 4.3 (every candidate was lost in a sack whose sacker has no standing capital), b gets one row of place 6 at T: state 2, `settlement` `T.settlement`, `from_site` 0, event `b.event` ("a copy the plunderers missed"), counted in `spellbooks.remnants`. So with shipped tuning **every book has at least one copy**, and a world with at least one book has at least one findable copy. A world whose history wrote no book has no row (4.5). In 200 default worlds the rule never fired (14); fixtures and hand grids cover it.

### 4.5 A world with no book

History is closed and this stage invents no book, author or title. Such a world writes no `spellbook` row and prints `books = 0`. In 200 default worlds at 1024 there are two, seeds 56 and 124 (14, BK1): in 56 history made no caster and no tower, in 124 four casters and two towers but no `book_written`. Paul accepted this (Q-P6-06-3).

## 5. The fate of a place

Two helpers in `worldgen/derive/places.hpp`, pure functions of committed rows given as a `PlaceWorld` (spans of `settlement`, `civilization`, `event`, `event_participant`, `site`, `derived_site`, each in key order), reused by P6-07:

### 5.1 `plunder_target(u)`

For a settlement u: when u is a sacked town (2), S its sacker, C = `S.capital`: returns kind **capital** with C when S is a `civilization` row with `ended_year` NULL, C ≠ 0, C ≠ u and C stands at E; returns **lost** otherwise (also when the sack names no attacker). For any other u (missing, standing, ruined with no ruin event, or ruined by another kind of event): **none**. The result (`Plunder`) also carries the sack event and the sacker.

### 5.2 `place_fate(s)` for a copy at site s, u = `s.settlement`

u is the `settlement` column of s in either table (`site_settlement`; `places: site s<id> does not exist` is fatal for an id of neither table). Options (`FateOptions`): `plunder` (the switch of 7) and `keeper_ended` (place 5 only: the sanctum's following has `ended_year` set). The first that applies (`PlaceFate.rule` 1 to 4):

| # | Condition | Result: `state`, `site`, `settlement`, `from_site`, event |
| --- | --- | --- |
| F1 | `plunder` is 1, u ≠ 0, `plunder_target(u)` = C | 3 plundered, 0, C, s, `u.ruin_event` (the row's event is the sack) |
| F2 | `plunder` is 1, u ≠ 0, `plunder_target(u)` = lost | no row (`lost`; counted in meta `spellbooks.lost`, L-B3) |
| F3 | s is open at E, and u = 0 or u stands at E, and not `keeper_ended` | 1 kept, s, u, 0, the candidate's event |
| F4 | otherwise (the site ended: a tower lapsed, 7, or lost with its land or realm, 4 or 5; a temple suppressed or abandoned; the town ruined but not sacked; a sanctum whose following ended; or a sacked town with `plunder` 0) | 2 left, s, u, 0, the candidate's event |

Place 2 (tomb) skips 5.2: state 4 entombed, site the tomb, `settlement` the tomb's `settlement` (P6-04 5.1: the tower's), `from_site` 0.

Notes: an overrun town's library (ending 2) gives F4: the copy lies in the monster's ruin. A wild tower (u = 0) is never plundered. A town taken by another realm by conquest or cession stands, so its library's copies are kept by the new owner (the successor holds them). A remnant (4.4) is always state 2 at T, even in a sacked town. In 200 default worlds every plundered copy reached a standing capital; F2 never fired (14).

## 6. Order of work

1. Read the inputs (3); fatal on a missing input as P6-05.
2. For each book b, ascending id: candidates of 4 in the table's order (guilds ascending faction id, sanctums ascending site id); fate (5); duplicates (4.3); remnant (4.4).
3. Stable-sort all rows ascending by (`book`, `place`, `site`, `settlement`); ids from 1, contiguous, in that order.
4. Write the rows, then the eight meta keys in key order (8.3).

The total order of every choice ends in an id: books, guilds and sanctums by id; one faith row by smallest `a_id`, then table order (L-B6); one chapter by table order (L-B6); one house by smallest site id; the tomb by P6-04's keyed order.

## 7. Tuning `derive.spellbooks` (fixed id `spellbooks` of the kind `derive`; `game/data/derive/spellbooks.toml`)

Required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `worldgen/tests/data/routes`, `sites`, `marks` and `prizes` get a copy; `worldgen/tests/data/spellbooks` the fixture's, all switches 1). The files keep the test side's comment text; the values are those both sides wrote (L-B7). `SpellbooksTuning{}` equals the shipped file field for field. Every field is a meta key; the reader takes the tuning from meta (as P6-04a L-P9). Loader messages as P6-04 10. No cross-field check. Schema `derive_spellbooks_schema` (`src/data/kinds_roads.cpp`), id `DERIVE_SPELLBOOKS_ID`.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `tomb_copy` | int(0, 1) | 1 | place 2; with 0, SP6 is skipped (L-B1) |
| `guild_copy` | int(0, 1) | 1 | place 3 |
| `lore_temple_copy` | int(0, 1) | 1 | place 4 |
| `sanctum_copy` | int(0, 1) | 1 | place 5 |
| `plunder` | int(0, 1) | 1 | F1 and F2; 0: copies in sacked towns stay, state 2 |
| `remnant` | int(0, 1) | 1 | the floor of 4.4 |

Six fields, in this order (`spellbooks_fields()`). Place 1 has no switch.

## 8. Schema 26

### 8.1 DDL (hard rule 7)

Every table of schema 25 unchanged. One table, created last, after `dungeon_prize` (49 statements; `DDL_SPELLBOOK`, `SPELLBOOK_TABLE`):

```sql
CREATE TABLE spellbook (id INTEGER PRIMARY KEY, book INTEGER NOT NULL, place INTEGER NOT NULL, state INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT NULL) STRICT
```

Rows ascending (`book`, `place`, `site`, `settlement`), ids 1, 2, … contiguous. (`book`, `site`, `settlement`) is unique. Empty in a world without the stage. `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 26; readers refuse 25. The empty world grows by one page, to 63 pages (258,048 bytes, confirmed); a 1024 world file grows by exactly 4,096 bytes (20 of 20 seeds measured).

Design 6 lists `spell_id` and `author_figure_id`: `book` stands for the spell until spells exist (R4), and the author is `book.author` (no copy of it here).

### 8.2 Codes

| Column | Values |
| --- | --- |
| `place` | 1 written, 2 tomb, 3 guild, 4 lore temple, 5 sanctum, 6 remnant |
| `state` | 1 kept, 2 left, 3 plundered, 4 entombed |
| `site` | a `site` or `derived_site` id; 0 only for state 3 |
| `settlement` | the settlement the copy lies in (the capital for state 3); 0 in the wild |
| `from_site` | the site plundered (state 3), else 0 |
| `event` | the reason of 4's table, or the sack (state 3) |

### 8.3 Meta keys

Written in key (byte) order in every world that runs `spellbooks`, each required there (`meta_value_invalid` when missing, non-canonical or out of range): the six `spellbooks.<field>` of 7 (0 to 1); `spellbooks.lost` (copies lost by F2, counted before duplicates, L-B3; 0 to `INT64_MAX`); `spellbooks.remnants` (place-6 rows; 0 to `INT64_MAX`).

### 8.4 Library (`worldgen/derive/spellbooks.hpp`)

Constants `PLACE_WRITTEN` 1 … `PLACE_REMNANT` 6, `COPY_KEPT` 1 … `COPY_ENTOMBED` 4; `SpellbooksTuning`, `SpellbooksField`, `spellbooks_fields()`, `spellbooks_tuning_from`; `META_SPELLBOOKS_PREFIX`, `META_SPELLBOOKS_LOST`, `META_SPELLBOOKS_REMNANTS`, `spellbooks_meta_keys()` (the eight in byte order), `SpellbooksMeta` and `spellbooks_meta_from(meta)` (names the first bad key); `SpellbooksInput` (the spans of 3 and `tombs`, the (figure, tomb) pairs, ascending figure; no end year), `caster_tombs(resting, figures, derived_sites)`; `derive_spellbooks(input, t)` returning `SpellbooksResult{rows, lost, remnants}`; `SpellbookCheckWorld{ran, meta}` and `spellbook_tables_problem(rows, world, input, dungeons)`. In `db`: `SpellbookTableRow`, `StageWriter::write_spellbook`, `read_spellbook_rows`. In `places.hpp` (5): `FATE_KEPT` 1 to `FATE_PLUNDERED` 3, `PlaceWorld`, `first_in_role`, `settlement_stands`, `site_open_at_end`, `site_settlement`, `PlunderKind`, `Plunder`, `plunder_target`, `FateOptions`, `PlaceFate`, `place_fate`.

## 9. `SpellbookIndex` (`worldgen/inspect/spellbook_index.hpp`)

```cpp
struct SpellbookRow { std::int64_t id, book; int place, state; std::int64_t site, settlement, from_site, event; };
class SpellbookIndex {
public:
    static db::Result<SpellbookIndex> load(const db::WorldReader& world, const history::LoadedHistory* history,
                                           const SiteIndex* sites);   // runs SP0 to SP8; history and sites
                                                                      // may be null only when spellbook is empty
    static SpellbookIndex from_rows(std::vector<SpellbookRow> rows);  // test seam, rows in id order; ran() true
    const std::vector<SpellbookRow>& rows() const;                     // ascending id
    std::vector<const SpellbookRow*> of_book(std::int64_t book) const;        // ascending id
    std::vector<const SpellbookRow*> at_site(std::int64_t site) const;        // site != 0, ascending id
    std::vector<const SpellbookRow*> at_settlement(std::int64_t s) const;     // site 0 rows (plundered), ascending id
    bool ran() const;                                                  // the stage ran
};
std::string_view copy_place_word(int place);  // "", "written", "tomb", "guild", "lore temple", "sanctum", "remnant"
std::string_view copy_state_word(int state);  // "", "kept", "left", "plundered", "entombed"
db::Result<std::string> spellbooks_section(const db::WorldReader& world);   // 11
```

Sorted vectors of (key, id, row index), searched by binary search; no unordered container. The tombs come from `SiteIndex::resting_place` (2).

## 10. Reader checks (`spellbook_tables_problem`)

There is one reader, `SpellbookIndex::load`; the report section and the viewer load through it, so every consumer gives the same first error (`corrupt_layer`, or `meta_value_invalid` for SP1). The history readers run no SP check, as for P6-05's land marks. Order: SP0 (in the loader and again in the checks, same text), SP1 (keys in byte order), the errors for a missing input, then SP2 to SP8. A `FatalError` from the shared helpers (for example `places: site s<id> does not exist`) is returned with the prefix `spellbook: `. The reader recomputes the rows with the tuning from meta and compares (SP7).

| # | Check | Message |
| --- | --- | --- |
| SP0 | a world without the stage has no row | `spellbook: rows in a world without spellbooks` |
| SP1 | the eight meta keys (8.3) present, canonical and in range | `meta: <key> is missing or not valid` (`meta_value_invalid`) |
| SP2 | ids contiguous from 1, rows strictly ascending (`book`, `place`, `site`, `settlement`), (`book`, `site`, `settlement`) unique; the first failing row named | `spellbook: c<id> is out of place` |
| SP3 | `book` a `book` row; `place` 1 to 6; `state` 1 to 4; `site` a site of either table or (state 3 only) 0; `settlement` 0 or a settlement; `from_site` 0 or a site; `event` an event (tested in this order) | `spellbook: c<id> names a missing <column>` |
| SP4 | state 3 ⇔ `site` 0 and `from_site` ≠ 0; place 2 ⇔ state 4; place 6 ⇒ state 2 and `site` = `book.site` | `spellbook: c<id> has state <s> at place <p>` |
| SP5 | place 2: `site` is the author's tomb (2) and `book` the author's last book | `spellbook: c<id> is not its author's tomb` |
| SP6 | only when `spellbooks.tomb_copy` is 1 (L-B1): every `dungeon` row with `goal_type` 3 has a place-2 row (`goal`, its site) | `spellbook: the tomb s<site> holds book b<goal> and no copy` |
| SP7 | the rows are exactly those of 6 (recomputed), compared book by book, ascending | `spellbook: rows disagree at b<book>` |
| SP8 | `spellbooks.lost`, then `spellbooks.remnants`, equal the recomputation | `meta: spellbooks.<key> is <v> and does not fit the copies` |

With `tomb_copy` 0 a place-2 row fails SP7, so none may exist (L-B1).

## 11. World report v8

Header `REPORT_HEADER_V8`. A new block after `[land_marks]`, only when the stage ran (its absence otherwise, as the other derived blocks):

```
[spellbooks]
books = <book rows>
copies = <spellbook rows>
copies_by_place = <1>/<2>/<3>/<4>/<5>/<6>
copies_by_state = <1>/<2>/<3>/<4>
copies_per_book = <p50>/<max>
books_with_one_copy = <n>
lost = <spellbooks.lost>
most_at_one_site = <largest count of rows at one site, rows with site ≠ 0 only (L-B2); 0 when none>
```

`copies_per_book` is taken over every `book` row (a book with no row counts 0): p50 is the sorted counts' element at index (n − 1) × 50 div 100, as P6-04's percentile; `0/0` when there is no book. Other blocks unchanged.

## 12. Viewer (as built; `docs/reviews/p6-06-viewer-notes.md`)

No new glyph or marker box; nothing new on the map. Everything is under `gdext/`; no library code changed for the viewer.

- **Reading**: `HistoryState` loads `SpellbookIndex::load(reader, history, sites)` after the land marks (`spellbook_index()`, `spellbooks_error_code()`, `spellbooks_error_message()`); a failure leaves the rest of the history loaded. The words are `copy_place_word` and `copy_state_word` only.
- **Hover**: `books_text(site)` appends `; books: <title> (<state word>)`, comma-joined in row id order, at most three, then ` and <k> more`, to every site glyph's hover (tower, library, guild house, temple, sanctum; after the site text), to a single tomb's hover after its dungeon line, and to each notable tomb of a burial ground after that tomb's dungeon line. `plundered_books_text(settlement)` appends `; books: <title> (plundered from <site name>)`, same limits, last in a standing settlement's hover. A tomb's dungeon line (P6-04 17) is unchanged; its `holds <title>` and the books line name the same book (4.1).
- **Browser**: `ViewerModel::book_lines(figure)`, at the end of a figure's entry (`get_figure_block`): per book of the figure, ascending id, `<title>, <year>: <n> copies` (`1 copy` for one) and one line per copy `  <place word> at <name> (<x>, <y>), <state word>`, then ` from <site name>` for state 3; the `<name> (<x>, <y>)` piece is a cell link (for state 3 the capital's cell, from `SiteIndex::settlement_cell`). The event detail of a `book_written` gains `copies: <n>`, printed after the `marked:` lines.
- **Readings**: (1) a copy is named in hovers from the year of its row's event and of its book on, with its present state word, so a capital shows no plundered copy before the sack; the browser lists every copy at every year. (2) `1 copy`, not `1 copies`. (3) A site without a name in a copy line (a tomb, a derived site) is named by its settlement, else by its site word. (4) A copy at a site with no glyph at the shown year (an ended tower or temple, a left copy in a ruin) shows only in the browser (23 item 3). (5) C1 below takes the first written copy whose site has a glyph at E.
- **Headless checks** (`viewer_check_spellbooks.cpp`; option `--expect-plundered`; they run with it, with `--expect-dungeon` or on any world with a loaded history, and open the world themselves through `load_history`, `SiteIndex` and `SpellbookIndex`):
  - **C0** every author's book and copy lines (text and link target) at the end of the figure's entry, and `copies` in the detail of each `book_written`;
  - **C1** the hover of the first written copy (place 1) whose tower or library has a glyph at E ends with that site's books line and names the copy; when no such tower stands at E, the first written copy in the last year its tower stands (`ended_year` − 1), with that year's books line;
  - **C2** the first tomb whose dungeon `goal_type` is 3: the hover holds `holds <title>` and after it `; books: … <title> (entombed)`;
  - **C3** the first plundered copy: its capital's hover ends with the capital's plundered-books line (`--expect-plundered`; reported, not failed, without the option when the world has none).
  - Amended, since the books line is now part of these hovers: the tower hovers of M11 and M24, the library hover of M12, the faith-site hovers of M16 and G2, the guild-house hover of K0 and the burial-ground hover of S1.
- **Check worlds** (512): seed 90 (main), 272 (vassal and sea; `--expect-plundered`), 161 and **39**, which replaces seed 3 as the fourth history world ("blight and spellbooks world": a blight's mark, so L1 is unchanged, and a tomb, guild, lore-temple, sanctum and plundered copy; `--expect-plundered`; `headless_check.cmake` requires a sanctum copy and a plundered copy in its `[spellbooks]` block). Results: 90 C0 5 authors, 29 lines, C1 at E, C2, C3 reported (none); 272 C0 3 authors, C1 in year 674, C2, C3; 161 C0 1 author, C1 in year 4700, C2, C3 reported; 39 C0 6 authors, 40 lines, C1 at E, C2, C3.
- Scan witnesses (`scan_check_worlds.sh`, from table `spellbook`): `book_tomb`, `book_guild`, `book_lore_temple`, `book_sanctum`, `book_remnant` (places 2 to 6) and `book_plundered` (state 3). Of seeds 0 to 149 at 512: tomb 141, guild 103, lore temple 69, sanctum 13, plundered 12, remnant 0.
- 3D track: told that `SpellbookIndex` exists; nothing to draw.

## 13. Invariants (every seed)

1. **History and derived identity** (hard): every table that exists at 0.48.0 except `meta` is byte-identical to 0.48.0's on the same seed and parameters; both history reports identical but for `generator_version`; the `[routes]`, `[derived_sites]` and `[land_marks]` blocks identical.
2. **Every book has a copy** (hard, `remnant` 1): each `book` row is the `book` of at least one row.
3. **Tomb agreement** (hard): 4.1, SP5, and SP6 when `tomb_copy` is 1 (L-B1).
4. **Traceable**: every row's `event` exists and is of the kind its place or state names (91; the author's death; 132 or the chapter's opening; 107 or 130; 108 or 131; 25 for state 3).
5. **States**: kept only at an open site in a standing town or the wild; plundered only at a standing capital of a live realm; entombed only at place 2.
6. **Ranges and order** of 8.
7. **Determinism**: two runs identical; earlier stages' thread count changes nothing.

## 14. Targets (1024 defaults, A seeds 0 to 99, B 100 to 199; measured by the reference's `census` in validation, 0.49.0)

| # | Target | Bound | A | B |
| --- | --- | --- | --- | --- |
| BK1 | worlds with a book | reported (history decides; expected ≥ 98%); worlds without a book listed by seed | 99.0%; none in seed 56 | 99.0%; none in seed 124 |
| BK2 | every book has a copy | hard, every world | 0 books without a copy (936 books) | 0 (885 books) |
| BK3 | copies per book | median 2 to 4 pooled; max reported | median 2, max 7 | median 2, max 5; pooled median 2, max 7 |
| BK4 | variety | of worlds with a book, at least 90% hold copies at two or more place codes | 99.0% | 100.0% |
| BK5 | a copy in a dungeon (a site with a `dungeon` row) | at least 80% of worlds with a book | 99.0% | 100.0% |
| BK6 | a kept copy (state 1) | at least 90% of worlds with a book | 94.9% | 96.0% |
| BK7 | rare kinds | a plundered copy, a lore-temple copy and a sanctum copy each in at least 2% of worlds (rarity census items `book_plundered`, `book_lore_temple`, `book_sanctum`); remnants reported | plundered 8.1%, lore temple 42.4%, sanctum 7.1% (tomb 99.0%); remnants 0, lost 0 | 9.1%, 40.4%, 11.1% (tomb 100.0%); remnants 0, lost 0 |
| BK8 | guild copies | at least 40% of worlds | 77.8% of worlds with a book | 73.7% |
| BK9 | crowding | `most_at_one_site` at most 25 in every default world | max 12 (seed 48) | max 12 (seed 103) |
| BK10 | size and time | at most one page (4 KB) per world median; `generate` +0.2 s processor time at 1024, +0.8 s at 2048 | +4,096 bytes in 20 of 20 seeds (rows median 16, max 60 over 200 worlds); the stage costs 0.1 s or less at 1024 (`--until marks` against the full pipeline, seeds 0 to 2; noise about 0.3 s) | same |

No target is missed. Notes:

- The remnant rule (4.4) and rule F2 (5.2) never fired in 200 worlds (`spellbooks.remnants` and `spellbooks.lost` 0 everywhere); only fixtures and hand grids exercise them.
- BK3's median of 2 lies at the bottom of its band of 2 to 4 in both sets.
- BK10 at 2048 was measured for neither size nor time; the 0.48.0 binary cannot be compared directly (its build tree ran 3.7 s slower on every 1024 seed, a difference of the build trees, not of the stage). A default 1024 world costs about 26.5 s of processor time.

Poorest world (Paul's "no boring worlds"): with no book, seeds 56 and 124 (4.5). With a book: A seed 27, one book with one copy, place 1 only (a library; the book was written in year 5968, 30 years before the end, so its author has no tomb and no one else holds a copy); then seeds 83 (1 book, 2 copies, places 1 and 2) and 89 (1 book, 3 copies, places 1 to 3). B seed 158, one book with two copies (places 1 and 2); then 131 and 184 (2 books, 3 copies each) and 192 (1 book, 3 copies, places 1 to 3). These are history's; the switches are the only tuning, and history is closed.

## 15. Determinism notes

- No draw: every copy follows from stored rows, so no stream is added (stream 166 stays free). Variety comes from history.
- Integer ids only; sorted vectors and id-keyed `std::map`/`std::set`; no unordered container; every choice ordered as 6. The relation pointers held by `BookFacts` are kept in table order and never compared or sorted by address.
- Relation rows read by (kind, key) in table order; "in force" by integers. The writer enforces ascending keys for every input table and the reader reads each ORDER BY its primary key COLLATE BINARY, so the run's rows and the reader's rows come in the same order.
- The rules read no E. P6-04's rest(f) gets its input from `sites_input_from` (E from `history_params().span`) in the stage and from meta in the reader, and reads neither field that differs (the two-source note of P6-04a 29 item 2 applies).
- No REAL column; rows written in the order of 8.1.
- The `places.hpp` lookups are binary searches over spans in key order (23 item 2).

## 16. Tests and golden values

### 16.1 Tests as built

1. Data (`derive_spellbooks_p606_test.cpp`): the six fields in order in the shipped file and the fixture, bounds, `SpellbooksTuning{}` equal to the shipped file, the id required.
2. Places, fate, duplicates, floor and tomb agreement (`derive_spellbooks_p606_unit_test.cpp`): 45 hand-worked grids of `grids.txt`, each case of the r1 list present (places 1 to 5 true and false; a guild by founder and by chapter in force at y, opened in y, closed in y; a wild tower; a lore and a non-lore faith; two sanctums of one following; an ended following; each switch at 0; tower endings 4, 5 and 7, a suppressed temple, an overrun and an abandoned town; F1 to a standing capital; F2 for a sacker ended, a capital ruined, capital 0, the sacker's own town; `plunder` 0; two plundered copies to one capital; a founder guild that also had a chapter; every candidate lost; `remnant` 0; a caster with three books; a tomb with an artifact goal; two casters dying in one event), and `derive_spellbooks` on each grid against the golden's lines.
3. Reader (`derive_spellbooks_p606_test.cpp`): SP0 to SP8 on corrupt copies with exact first errors (SP0 on a `--until marks` world); schema 26, a schema-25 copy refused; the eight meta keys in key order.
4. Report v8 and its block after `[land_marks]`; a world with no book (no row, `books = 0`); `SpellbookIndex` accessors, words and `from_rows`.
5. Property A (`derive_spellbooks_p606_property_a_test.cpp`): invariants 1 to 6 on shipped seeds 0 to 9 at 512; invariant 7 (two runs, and four threads for the earlier stages).
6. Property B (`derive_spellbooks_p606_property_b_test.cpp`): invariants 1 to 6 on `spellbooks-small` seeds 0 to 9 at 512; each switch at 0 removes its place (seed 1), and the `tomb_copy` 0 world holds a book-goal tomb and loads (L-B1).
7. Slow suite `spellbooks-slow` (golden and property-B files): the world cases and identity of shipped 0 and 1 at 1024; a tomb whose dungeon goal is an artifact still holds its caster's last book (shipped 42 at 1024); a world with no book (shipped 56 at 1024); invariants on shipped 3 at 2048.
8. CLI (`cli_spellbooks_test.cpp`): `spellbook` in `hash --detail`, report v8, `--until marks` leaves the table empty.
9. Engineer test `worldgen/tests/p6_06_engineer_test.cpp` (in `worldgen-tests-other`).

Support: adapter `worldgen/tests/derive/p6_06_api.hpp` with `p6_06_api_impl.hpp` (the only file calling the new API; switch `UNMAPPED_P606_API`, defined), checks `p6_06_checks.hpp`, helpers `p6_06_property_common.hpp`.

### 16.2 Reference

`worldgen/tests/reference/p6_06_spellbooks_reference.py`: recomputes from a world file, without the C++, the rows, the two counts, the meta keys and the `[spellbooks]` block, and runs SP0 to SP8 with exact messages (SP6 only when `tomb_copy` is 1, L-B1). It reads P6-04's tombs from `derived_site` and `figure` (rule 1 of 7.1 with L-S6) and checks them against the world's `dungeon` goals. Commands `golden [--check]`, `identity`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]`, `dump <db>`, `census`, `selfcheck`, `inputs`. Where two readings are possible it takes the most literal one (P6-04a L-P5). `p3_data_reference.py` knows the id `spellbooks`. `check-world --tuning shipped --cli` gave 0 differences on 32 worlds in integration (1024 seeds 0 to 19, 512 seeds 0 to 9, 2048 seeds 0 and 1) and on six more in validation (1024 seeds 3, 27, 56, 100, 124, 150).

### 16.3 Fixtures

`spellbooks-small`: the `prizes-small` world at 512 with `worldgen/tests/data/spellbooks/derive/spellbooks.toml` (all switches 1). Hand grids in `worldgen/tests/data/spellbooks/grids.txt` (45 grids with `expect` lines checked by the reference's `selfcheck`: books, towers with endings, libraries in sacked, overrun and standing towns, capitals, guilds with founders and chapters, `faith_of` rows, lore and other gods, sanctums, tombs and dungeon goals).

### 16.4 Golden files

- **New** `worldgen/tests/golden/p6-06-spellbooks.txt` (constants, codes, fields, meta keys, grid results, the reader corruptions on `spellbooks-small` 1 at 512, world cases `spellbooks-small` 0 to 4 at 512 and shipped 0 and 1 at 1024: row counts, the `spellbook` table hash, the block, the meta lines).
- **New** identity golden `worldgen/tests/golden/p6-06-identity.txt`, recorded from 0.48.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but `file`, `schema`, `table meta` and `table spellbook`, both history report hashes, and the hashes of the `[routes]`, `[derived_sites]` and `[land_marks]` blocks. `p6-04-identity.txt`, `p6-05-identity.txt` and `p6-04a-identity.txt` did not move.
- **Moved** by L-M1 (only version constants and the new table's lines): `p3-01-data.txt`, `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt`, `p6-02-roads.txt` (test writer); `p4-04-markers.txt` (integration, `p4_markers_reference.py --version 0.49.0 golden --inputs <dir>`: no marker change); by validation `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, the five pinned hashes of `db_determinism_test.cpp` and the two of `stages_pipeline_test.cpp`.
- **Hash cases**: none added. 13 of the twenty-two cases hold `spellbook` rows (not the `empty-*` and `pattern-*` cases or `hist-races-elf-orc-1024`, whose races write no book); all 13 hold a tomb copy and a guild copy, and `fa-faith-corruption-1024` and `geo-phrase-512` hold plundered copies.

### 16.5 CTest entries

`worldgen-tests-spellbooks` (`derive_spellbooks_p606_test.cpp`), `-spellbooks-unit`, `-spellbooks-golden`, `-spellbooks-property-a`, `-spellbooks-property-b`, `worldgen-tests-slow-spellbooks` (suite `spellbooks-slow` of the golden and property-B files), `worldgen-cli-tests-spellbooks` (`cli_spellbooks_test.cpp`). None went into an existing entry. Measured under load: `-spellbooks-property-b` 318 s and `-property-a` 275 s on `linux-gcc-release`, 587 s and 541 s on `linux-clang-asan`, 418 s and 375 s on `linux-gcc-debug`, 347 s and 310 s on `linux-clang-debug`; `-slow-spellbooks` 337 s on `linux-gcc-release` (23 item 4).

## 17. For the runtime

The game reads `SpellbookIndex` (or the table): for a site or a settlement, the copies there, each with its book (title, author, year from `book`), why it is there (`place`, `event`) and its state. "Kept" copies have owners (a library, a guild, a temple) and are bought, borrowed or stolen; "left" ones lie in empty or ruined places; "entombed" ones are in a tomb's dungeon (its `dungeon` row); "plundered" ones sit in a capital, taken in the sack the `event` names. Nothing needs replaying. The spell a book teaches comes with spell invention.

## 18. Readings (for `proposals.md`)

- **SB-R1** Copies are derived from the places design 9 names (mage towers, libraries, tombs of known casters, cult sanctums) plus a college's or coven's house and a lore god's temple; merchants' stock stays the runtime's.
- **SB-R2** A tomb holds the author's last book only, so it agrees with P6-04's book goal.
- **SB-R3** A sacked town's copies are carried to the sacker's standing capital, or lost; a book whose every copy is lost keeps a remnant at its tower, so no book is lost (Q-P6-06-1, 2).
- **SB-R4** No draw: copies follow from recorded rows only.
- **SB-R5** `spellbook` has `book` for `spell_id` and no author column (`book.author`).
- **SB-R6** Chronicles are not books of this table; P6-07 places them and may reuse 5.

## 19. Proposals entry ("Schema 26: spellbooks (P6-06)", filed by the lead)

Schema 26 adds table `spellbook (id, book, place, state, site, settlement, from_site, event)`, derived after history by the stage `spellbooks`: one row per copy of a book history wrote, at the tower or library where it was written, in its author's tomb (the last book, as the tomb's dungeon goal), at the house of a college or coven its author founded or that had a chapter in the library's town, at the temple of a lore following and at the sanctums of the following its realm held, or, from a sacked town, at the sacker's capital. Every book has a copy. No history byte changes.

## 20. Questions for Paul (decided)

All four decided by Paul on 2026-12-15, as recommended ("All the recommendations sound good").

**Q-P6-06-1. Books in a sacked library.** The sackers carry them to their capital if it still stands at the present day; otherwise those copies are lost. (Alternatives were: burnt, or left in the ruin.)

**Q-P6-06-2. Can a book be lost entirely?** No; if every copy was lost, one copy survives in the ruins of the tower where it was written, so every book in the chronicle can be found.

**Q-P6-06-3. A world whose history wrote no book.** It has no spellbooks in the world file and the stage invents none (history is closed); the game's merchants and common spells cover it. Two of 200 default worlds (seeds 56 and 124).

**Q-P6-06-4. What a caster's tomb holds.** The caster's last book only (the one already named as the tomb's prize), so other books are found in towers, guild houses and temples.

## 21. Rulings (lead, 2026-12-15)

Each is written into the section named.

- **L-B1** (test reading SB-T8) Reader check SP6 and invariant 3's SP6 part apply only when `spellbooks.tomb_copy` is 1; with 0 no place-2 row may exist and SP6 is skipped (4.1, 7, 10, 13, 16.1, 16.2).
- **L-B2** `most_at_one_site` counts rows with `site` ≠ 0 only (11).
- **L-B3** `spellbooks.lost` counts every candidate lost by F2, before duplicates (4.3, 5.2, 8.3).
- **L-B4** The stage's precondition is the engineer's: no region rows, as the marks stage; it cannot see which stages ran (3).
- **L-B5** A lore following with seat 0 gives no lore-temple copy (4).
- **L-B6** The guild chapter of rule (b) is the first in force; the faith is the one with the smallest id (2, 4, 6).
- **L-B7** The tuning files keep the test side's text; the values are those of both sides (7).
- Audit advisories A1 (SP6 against L-B1), A2 (one `first_in_role`), A3 (one `sites_input_from`) and A4 (house and sanctum openers tested by kind) were closed in integration with no world byte moved (2, 3, 10).

## 22. As built

- Code as listed in 3; `version.hpp` 0.49.0; 49 DDL statements; 12 stages; an empty world 63 pages; 165 streams.
- Identity against 0.48.0 on 1024 seeds 0 to 19: every `hash --detail` line equal but `file`, `schema`, `table meta` and the new `table spellbook`.
- Integration found no difference in the engine's rows; it fixed SP6 (A1) on both sides and an unused participant in grid `overrun`. Validation removed an unused constant `SITE_TEMPLE` that broke the three clang presets under `-Werror` (no behaviour change).
- The gate: all 22 hash cases identical across the five Linux presets and `expect` passes on each; the full default suite on `linux-gcc-release` and `linux-clang-asan` (164 of 164); the stage's, golden and partition entries on the other three Linux presets; `-slow-spellbooks`, `-slow-sites`, `-slow-marks` and `-slow-prizes`; lint clean; a sweep of 200 worlds at 1024 with no failure and no invariant failure; the five viewer and terrain checks with the extension.

## 23. Open after it

1. No sampled world shows a remnant copy (place 6) or an F2 loss: none in 200 default worlds at 1024, none in seeds 0 to 149 at 512 and none in the check worlds. Fixtures and hand grids are the only coverage; C0 would cover a remnant's browser line.
2. Audit A5: `places.hpp` before P6-07 reuses it. Its spans must be in key order and nothing asserts it (unsorted input gives a silent "not found"); `place_fate` takes a site only, so a chronicle kept in a settlement with no site (a capital's annals) needs a settlement form added to the header, which P6-07's spec should name; `site_settlement` throws `places: site s<id> does not exist`, and each consumer's reader must map that to its own prefix as `spellbook_tables_problem` does.
3. Copies in state `left` at a ruin or an ended site have no hover (viewer reading 4); spec P6-06a 4.1 adds them to a ruin's hover.
4. `-spellbooks-property-a` and `-spellbooks-property-b` are among the longest entries of the suite (up to 587 s under `linux-clang-asan`); split them before more tests go in.
5. Seeds 56 and 124 at 1024 have no book because history wrote none (Q-P6-06-3, accepted).
6. BK3's median sits at the bottom of its band, and BK10 at 2048 is not measured (14).

## Revision notes

- r2 (2026-12-16): as built. Rulings L-B1 to L-B7 written into the sections they change (21): SP6 and invariant 3 only with `tomb_copy` 1 (4.1, 10, 13), `most_at_one_site` (11), `lost` before duplicates (4.3, 5.2, 8.3), the precondition (3), a seat-0 lore following (4), the first chapter and the smallest faith (2, 4, 6), the tuning files (7). Audit A1 to A4 as closed: one `first_in_role`, one `sites_input_from`, openers by kind (2, 3). Terms, fate helpers, library and reader as built (2, 5, 8.4, 9, 10, 11); the viewer as built with its readings, checks C0 to C3 and the check worlds 90, 272, 161 and 39 (12); measured targets, no miss (14); tests and goldens as built (16); Paul's answers (20); as built (22); open items (23).
- r1 (2026-12-15): first text, on 0.48.0 (schema 25, 165 streams, twelve stages with `spellbooks`).
