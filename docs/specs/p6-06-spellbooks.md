# P6-06 Spellbooks

Status: **r1, 2026-12-15, approved by the lead for implementation; the four questions of section 20 are with Paul and built as recommended.** Generator **0.49.0**, schema **26**, world report **v8**, history report v23 unchanged, no new stream (165 streams), no new event kind, site kind or glyph. Baseline: P6-04a (generator 0.48.0, schema 25, world report v7, `derived_site` kinds 11 to 16, 48 DDL statements, an empty world 62 pages).

Read: P6-00 r2 (row P6-06, 5, 6, 8 X8, Q-P6-00-4); design 5 ("From history to play", "Magic in history"), 6 (`spellbook`, "How derivation reads the schema", "Waiting"), 9 ("Fixed spells from books"); P6-04 r4 (2, 5.1, 6.3, 7.1, 8.3, L-S6, L-S7); P6-04a r2 (2, 7.1, 7.2, PR6, 22 item 5); P5-06 (6.8, 9.3, `book`, towers and libraries); P5-08 (12.6 tower lapse and take-up; `faith_of`, temples, sanctums); FA-02 (refuges, kind 131); FA-03 (guild houses, `chapter`, 6 and 12.1); `schema.md` at version 25; the code under `worldgen/src/derive/` and `worldgen/include/worldgen/{derive,inspect,stages}/`.

## 0. Contents

1 purpose and scope; 2 terms; 3 place in the pipeline; 4 the places of a copy; 5 the fate of a place; 6 order of work; 7 tuning; 8 schema; 9 `SpellbookIndex`; 10 reader checks; 11 report; 12 viewer; 13 invariants; 14 targets; 15 determinism; 16 tests and golden values; 17 for the runtime; 18 readings; 19 proposals entry; 20 questions for Paul.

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

- E = `meta.history_end_year`. Settlement u **stands at E** when `ruined_year` is NULL.
- A site s (of `site` or `derived_site`) is **open at E** when it is a `site` row with `ended_year` NULL, or any `derived_site` row (derived sites never end, P6-04 S-R12).
- For a book b: its **author** f = `b.author` (role 5 caster); its **tower** T = `b.site` (kind 4; a **library** when `T.settlement` ≠ 0, else a **wild tower**); its **year** y = `b.year`; its **realm** c = the `civilization` participant of `b.event` (kind 91 `book_written`).
- **In force at y**, for a `relation` row: `since` ≤ y and (`until` NULL or y < `until`).
- **Faith of b**, X(b): the `a_id` of the `relation` row of kind `faith_of` with `a_type` 7, `b_type` 3, `b_id` = c in force at y; the smallest `a_id` when several (P5-08 allows one); 0 when none. Its row is **b's faith row**.
- **Lore following**: a `faction` of kind 1 whose `god` has `domain` 8 (lore).
- **Guilds of learning**: the `faction` rows of kind 2 whose `subkind` is the `guild_kind` id with `key` `college` or `coven` (found by key, never by number).
- **House** H(g) of a guild g: the kind-8 `site` row with `ended_year` NULL whose `origin_event` (a 132 or 135) names g in the role `guild`; the smallest id when several; none when there is none (FA-03 G-R4 says there is always one; none is not fatal here, the rule simply gives no copy).
- **Tomb** of a caster f: rest(f) of P6-04 7.1 when it is a `derived_site` row of kind 13 (rule 1, the tomb keyed on f, with L-S6 for two deaths in one event); else none. It must equal `SiteIndex::resting_place(f)` when that is of kind 13. The engineer shares the one function P6-04 uses.
- **Last book** of f: the `book` of largest id with `author` = f. This is exactly P6-04 8.3 item 3's book goal of f's tomb.
- **Sanctums of X**: the `site` rows of kind 7 whose `origin_event` (a 108 or a 131) names X in the role `faction`, ascending id.
- **Sacked town**: a settlement u with `ruined_year` not NULL whose `ruin_event` is of kind 25 `sacked`; its **sacker** S is that event's `attacker` participant. Roles and kinds are found by key through the event catalogue.

## 3. Place in the pipeline

- Stage **`spellbooks`**, after `marks`, the twelfth stage; `STAGE_NAMES` gains it last; listed in `meta.stages`. `generate --until marks` skips it and leaves `spellbook` empty. It runs only when `history`, `routes`, `sites` and `marks` ran in the same run (fatal `spellbooks: input precondition: ...` otherwise, as P6-05).
- Code: `worldgen/src/derive/spellbooks.cpp` (the stage and rules), `spellbook_checks.cpp` (reader checks), public `worldgen/derive/spellbooks.hpp`, `worldgen/stages/spellbooks.hpp`; the fate and plunder helpers of 5 in `worldgen/derive/places.hpp` (`src/derive/places.cpp`), written so P6-07's chronicles can call them unchanged; the reader `worldgen/inspect/spellbook_index.hpp` (`src/inspect/spellbook_index.cpp`), the report in `src/inspect/spellbooks_report.cpp`.
- Inputs, as committed by the run (P6-04 S-R9): `book`, `figure`, `site`, `derived_site`, `settlement`, `event`, `event_participant`, `relation`, `faction`, `god`, and two not yet exposed: `StageContext::civilizations()` (for `capital`, `ended_year`) and `StageContext::guild_kinds()` (the engineer adds both to the committed rows). Tuning from `derive.spellbooks` (7).
- One thread; no draw (15). It writes `spellbook` rows and its meta keys (8.3) only.

## 4. The places of a copy

For each book b, the **candidates** are formed in this order (the order decides duplicates, 4.3). Each candidate is (place code, site s, event e). Place codes:

| Code | Place | Condition (all must hold) | Site s | Event e (the reason) | Switch |
| --- | --- | --- | --- | --- | --- |
| 1 | **written**: the tower or library where it was written | always | T | `b.event` (91) | none |
| 2 | **tomb**: the author's tomb | f has a tomb (2) and b is f's last book | the tomb | f's `death_event` | `tomb_copy` |
| 3 | **guild**: a guild of learning's house; for each guild of learning g ascending faction id, at most one candidate per g | (a) `g.founder` = f; or (b) T is a library and a `chapter` row (a = g, type 7; b = `T.settlement`, type 4) is in force at y; and H(g) exists | H(g) | (a) `g.founding_event` (132); else (b) that chapter row's `since_event` | `guild_copy` |
| 4 | **lore temple**: the seat of the lore following b was written under | X = X(b) ≠ 0 is a lore following | `X.seat` (its founding temple, kind 6) | b's faith row's `since_event` | `lore_temple_copy` |
| 5 | **sanctum**: each sanctum of the following b was written under, ascending site id | X = X(b) ≠ 0, any god | the sanctum | the sanctum's `origin_event` (108 or 131) | `sanctum_copy` |
| 6 | **remnant** (4.4) | b has no row after 4.3 | T | `b.event` | `remnant` |

Why each is traceable: 1 by `book.site`; 2 by `book.author` → `figure.death_event` → the tomb (`event_site` link 1); 3 by `faction.founder` or the `chapter` row; 4 and 5 by the `book_written`'s realm → `faith_of` → `faction` → `faction.seat` or the sanctum's origin event. Each row stores e, so the runtime need not replay the rule.

### 4.1 Consistency with P6-04 and P6-04a (hard)

- A caster's tomb holds a copy of the author's **last book only**, the same book P6-04 8.3 item 3 names as the tomb's goal. So every `dungeon` row with `goal_type` 3 has exactly one `spellbook` row (`book` = `goal`, `site` = the dungeon's site, place 2), and no place-2 row names a book at a tomb whose `goal_type` 3 names another (check SP6).
- A caster's tomb with a book always has a `dungeon` row (L-S7: it has a goal). When an artifact is the goal (P6-04a 7.1 item 1 comes first), the copy is still there: `spellbook` is the record of books, and `dungeon.goal` names only the first prize.
- `dungeon_prize` holds no book row (P6-04a 7.2) and this stage writes none. `goal_type` 3 appears only on casters' tombs, so no other dungeon names a book.
- Copies at other sites that are dungeons (a sanctum, origin 4; a library town's ruin is the separate kind-15 or kind-1 site) are extra contents; they never change `dungeon` or `dungeon_prize`.

### 4.2 Plunder and fate

Each candidate of places 1, 3, 4 and 5 then passes the fate of its place (5). Place 2 never does: a tomb copy has state 4.

### 4.3 Duplicates

A book has at most one row per (site, settlement) after fate: a later candidate whose (site, settlement) equals an earlier row's is dropped, so the smaller place code wins (also two copies plundered from one town to one capital make one row). A copy that the fate rule loses (5.2) makes no row.

### 4.4 The floor: no lost book

When `remnant` is 1 and b has no row after 4.3 (every candidate was lost in a sack whose sacker has no standing capital), b gets one row of place 6 at T: state 2, `settlement` `T.settlement`, `from_site` 0, event `b.event` ("a copy the plunderers missed"). So with shipped tuning **every book has at least one copy**, and a world with at least one book has at least one findable copy. A world whose history wrote no book has no row (4.5).

### 4.5 A world with no book

History is closed and this stage invents no book, author or title. Such a world writes no `spellbook` row and prints `books = 0`; validation reports how many such worlds there are (14, BK1). At 0.27.0 a tower stood in 99% of default worlds and books had a median of 8 (P5-06 FG7), so this is expected rarely (measured by the lead on 200 default worlds at 0.48.0: median 9 books, at most 21, none on seeds 56 and 124); Q-P6-06-3 asks Paul whether that is acceptable.

## 5. The fate of a place

Two helpers in `worldgen/derive/places.hpp`, pure functions of committed rows, reused by P6-07:

### 5.1 `plunder_target(u)`

For a settlement u: when u is a sacked town (2), S its sacker, C = `S.capital`: returns C when `S.ended_year` is NULL, C ≠ 0, C ≠ u and C stands at E; returns **lost** otherwise. For any other u (standing, or ruined by another kind of event): **none**.

### 5.2 `place_fate(s)` for a copy at site s, u = `s.settlement`

The first that applies:

| # | Condition | Result: `state`, `site`, `settlement`, `from_site`, event |
| --- | --- | --- |
| F1 | `plunder` is 1, u ≠ 0, `plunder_target(u)` = C | 3 plundered, 0, C, s, `u.ruin_event` (the row's event is the sack) |
| F2 | `plunder` is 1, u ≠ 0, `plunder_target(u)` = lost | no row (counted in meta `spellbooks.lost`) |
| F3 | s is open at E, and u = 0 or u stands at E, and (place 5 only) the sanctum's following has `ended_year` NULL | 1 kept, s, u, 0, the candidate's event |
| F4 | otherwise (the site ended: a tower lapsed, 7, or lost with its land or realm, 4 or 5; a temple suppressed or abandoned; the town ruined but not sacked; a sanctum whose following ended; or a sacked town with `plunder` 0) | 2 left, s, u, 0, the candidate's event |

Place 2 (tomb) skips 5.2: state 4 entombed, site the tomb, `settlement` the tomb's `settlement` (P6-04 5.1: the tower's), `from_site` 0.

Notes: an overrun town's library (ending 2) gives F4: the copy lies in the monster's ruin. A wild tower (u = 0) is never plundered. A town taken by another realm by conquest or cession stands, so its library's copies are kept by the new owner (the successor holds them). A remnant (4.4) is always state 2 at T, even in a sacked town.

## 6. Order of work

1. Read the inputs (3); fatal on a missing input as P6-05.
2. For each book b, ascending id: candidates of 4 in the table's order (guilds ascending faction id, sanctums ascending site id); fate (5); duplicates (4.3); remnant (4.4).
3. Sort all rows ascending by (`book`, `place`, `site`, `settlement`); ids from 1, contiguous, in that order.
4. Write the rows, then the meta keys (8.3).

The total order of every choice ends in an id: books, guilds and sanctums by id; one faith row by smallest `a_id`; one house by smallest site id; the tomb by P6-04's keyed order.

## 7. Tuning `derive.spellbooks` (fixed id `spellbooks` of the kind `derive`; `game/data/derive/spellbooks.toml`)

Required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `worldgen/tests/data/routes`, `sites`, `marks` and `prizes` get a copy; `worldgen/tests/data/spellbooks` the fixture's). `SpellbooksTuning{}` equals the shipped file field for field. Every field is a meta key; the reader takes the tuning from meta (as P6-04a L-P9). Loader messages as P6-04 10. No cross-field check.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `tomb_copy` | int(0, 1) | 1 | place 2 |
| `guild_copy` | int(0, 1) | 1 | place 3 |
| `lore_temple_copy` | int(0, 1) | 1 | place 4 |
| `sanctum_copy` | int(0, 1) | 1 | place 5 |
| `plunder` | int(0, 1) | 1 | F1 and F2; 0: copies in sacked towns stay, state 2 |
| `remnant` | int(0, 1) | 1 | the floor of 4.4 |

Six fields, in this order. Place 1 has no switch.

## 8. Schema 26

### 8.1 DDL (hard rule 7)

Every table of schema 25 unchanged. One table, created last, after `dungeon_prize` (49 statements; `DDL_SPELLBOOK`, `SPELLBOOK_TABLE`):

```sql
CREATE TABLE spellbook (id INTEGER PRIMARY KEY, book INTEGER NOT NULL, place INTEGER NOT NULL, state INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT NULL) STRICT
```

Rows ascending (`book`, `place`, `site`, `settlement`), ids 1, 2, … contiguous. (`book`, `site`, `settlement`) is unique. Empty in a world without the stage. `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 26; readers refuse 25. The empty world grows by one page, to 63 pages (258,048 bytes; the engineer confirms).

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

Written in key order in every world that runs `spellbooks`, each required there (`meta_value_invalid` when missing, non-canonical or out of range): the six `spellbooks.<field>` of 7; `spellbooks.lost` (copies lost by F2, ≥ 0); `spellbooks.remnants` (place-6 rows, ≥ 0).

### 8.4 Library (`worldgen/derive/spellbooks.hpp`)

Constants `PLACE_WRITTEN` 1 … `PLACE_REMNANT` 6, `COPY_KEPT` 1 … `COPY_ENTOMBED` 4; `SpellbooksTuning` and `spellbooks_tuning_from`, field table `spellbooks_fields()`; `SpellbooksInput`, `derive_spellbooks(input, t)` returning the rows and the two counts; `StageWriter::write_spellbook`, `read_spellbook_rows`. In `places.hpp`: `plunder_target`, `place_fate` (5).

## 9. `SpellbookIndex` (`worldgen/inspect/spellbook_index.hpp`)

```cpp
struct SpellbookRow { std::int64_t id, book; int place, state; std::int64_t site, settlement, from_site, event; };
class SpellbookIndex {
public:
    static db::Result<SpellbookIndex> load(const db::WorldReader& world, const history::LoadedHistory* history,
                                           const SiteIndex* sites);   // runs spellbook_tables_problem
    static SpellbookIndex from_rows(std::vector<SpellbookRow> rows);  // test seam, rows in id order
    const std::vector<SpellbookRow>& rows() const;                     // ascending id
    std::vector<const SpellbookRow*> of_book(std::int64_t book) const;        // ascending id
    std::vector<const SpellbookRow*> at_site(std::int64_t site) const;        // ascending id
    std::vector<const SpellbookRow*> at_settlement(std::int64_t s) const;     // site 0 rows (plundered), ascending id
    bool ran() const;                                                  // the stage ran
};
std::string_view copy_place_word(int place);  // "", "written", "tomb", "guild", "lore temple", "sanctum", "remnant"
std::string_view copy_state_word(int state);  // "", "kept", "left", "plundered", "entombed"
db::Result<std::string> spellbooks_section(const db::WorldReader& world);   // 11
```

Sorted vectors only.

## 10. Reader checks (`spellbook_tables_problem`, after `site_tables_problem` and the land-mark checks, in both readers, same first error)

The reader recomputes the rows with the tuning from meta and compares (SP7). Order:

| # | Check | Message |
| --- | --- | --- |
| SP0 | a world without the stage has no row | `spellbook: rows in a world without spellbooks` |
| SP1 | the eight meta keys (8.3) present and in range | `meta: <key> ...` (`meta_value_invalid`) |
| SP2 | ids contiguous from 1, rows ascending (`book`, `place`, `site`, `settlement`), (`book`, `site`, `settlement`) unique | `spellbook: c<id> is out of place` |
| SP3 | `book` a `book` row; `place` 1 to 6; `state` 1 to 4; `site` a site of either table or (state 3 only) 0; `settlement` 0 or a settlement; `from_site` 0 or a site; `event` an event | `spellbook: c<id> names a missing <column>` |
| SP4 | state 3 ⇔ `site` 0 and `from_site` ≠ 0; place 2 ⇔ state 4; place 6 ⇒ state 2 and `site` = `book.site` | `spellbook: c<id> has state <s> at place <p>` |
| SP5 | place 2: `site` is the author's tomb (2) and `book` the author's last book | `spellbook: c<id> is not its author's tomb` |
| SP6 | every `dungeon` row with `goal_type` 3 has a place-2 row (`goal`, its site) | `spellbook: the tomb s<site> holds book b<goal> and no copy` |
| SP7 | the rows are exactly those of 6 (recomputed) | `spellbook: rows disagree at b<book>` |
| SP8 | `spellbooks.lost` and `spellbooks.remnants` equal the recomputation | `meta: spellbooks.<key> is <v> and does not fit the copies` |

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
most_at_one_site = <largest count of rows at one site, 0 when none>
```

p50 as P6-04's percentile over books (0 when no book). Other blocks unchanged.

## 12. Viewer

No new glyph or marker box; nothing new on the map.

- **Hover**: a site with rows (tower, library, tomb, guild house, temple, sanctum) appends `; books: <title> (<state word>)`, comma-joined in row id order, at most three, then ` and <k> more`; a settlement with plundered rows appends `; books: <title> (plundered from <site name>)`, same limits. A tomb's dungeon line (P6-04 17) is unchanged; its `holds <title>` and the books line name the same book (4.1).
- **Browser**: a caster figure's entry gains, per book ascending id, `<title>, <year>: <n> copies` and one line per copy `  <place word> at <site name or settlement name> (<x>, <y>), <state word>` (the place a cell link; for state 3 the capital, then ` from <site name>`). The event detail of a `book_written` gains `copies: <n>`.
- **Headless checks** (`viewer_check_spellbooks.cpp`; option `--expect-plundered`):
  - **C0** for every caster with a book in the check world, the browser lines equal those built from `SpellbookIndex`;
  - **C1** the hover of the first written copy's tower or library lists its title and state;
  - **C2** a tomb whose `goal_type` is 3: the dungeon line and the books line name the same title;
  - **C3** a plundered copy in its capital's hover (`--expect-plundered`; reported, not failed, without the option).
- Scan witnesses (`scan_check_worlds.sh`): `book_tomb`, `book_guild`, `book_lore_temple`, `book_sanctum`, `book_plundered`, `book_remnant`. The lead keeps the check worlds unless one witness is missing from all of them.
- 3D track: told that `SpellbookIndex` exists; nothing to draw.

## 13. Invariants (every seed)

1. **History and derived identity** (hard): every table that exists at 0.48.0 except `meta` is byte-identical to 0.48.0's on the same seed and parameters; both history reports identical but for `generator_version`; the `[routes]`, `[derived_sites]` and `[land_marks]` blocks identical.
2. **Every book has a copy** (hard, `remnant` 1): each `book` row is the `book` of at least one row.
3. **Tomb agreement** (hard): 4.1, SP5, SP6.
4. **Traceable**: every row's `event` exists and is of the kind its place or state names (91; the author's death; 132 or the chapter's opening; 107 or 130; 108 or 131; 25 for state 3).
5. **States**: kept only at an open site in a standing town or the wild; plundered only at a standing capital of a live realm; entombed only at place 2.
6. **Ranges and order** of 8.
7. **Determinism**: two runs identical; earlier stages' thread count changes nothing.

## 14. Targets (1024 defaults, A seeds 0 to 99, B 100 to 199; all **interim**, no measurement yet)

| # | Target | Bound |
| --- | --- | --- |
| BK1 | worlds with a book | reported (history decides; expected ≥ 98%); worlds without a book listed by seed |
| BK2 | every book has a copy | hard, every world |
| BK3 | copies per book | median 2 to 4 pooled; max reported |
| BK4 | variety | of worlds with a book, at least 90% hold copies at two or more place codes |
| BK5 | a copy in a dungeon (a site with a `dungeon` row) | at least 80% of worlds with a book |
| BK6 | a kept copy (state 1) | at least 90% of worlds with a book |
| BK7 | rare kinds | a plundered copy, a lore-temple copy and a sanctum copy each in at least 2% of worlds (rarity census items `book_plundered`, `book_lore_temple`, `book_sanctum`); remnants reported |
| BK8 | guild copies | at least 40% of worlds |
| BK9 | crowding | `most_at_one_site` at most 25 in every default world |
| BK10 | size and time | at most one page (4 KB) per world median; `generate` +0.2 s processor time at 1024, +0.8 s at 2048 |

Poorest world (Paul's "no boring worlds"): validation names the world with the fewest copies in each set and its place codes. A miss on BK4 to BK8 is reported with the census, not tuned here: the switches are the only tuning, and history is closed.

## 15. Determinism notes

- No draw: every copy follows from stored rows, so no stream is added (stream 166 stays free). Variety comes from history.
- Integer ids only; sorted vectors and id-keyed `std::map`/`std::set`; no unordered container; every choice ordered as 6.
- Relation rows read by (kind, key) in table order; "in force" by integers; E from meta in the reader and from `history_params().span` in the stage (the two-source note of P6-04a 29 item 2 applies).
- No REAL column; rows written in the order of 8.1.

## 16. Tests and golden values

### 16.1 Required tests

1. Data: bounds, `SpellbooksTuning{}` equal to the shipped file, the id required.
2. Places (hand grids): each of places 1 to 5 with its condition true and false; a guild by founder and by chapter (in force at y, opened in y, closed in y); a wild tower (no chapter rule); a lore and a non-lore faith; two sanctums of one following; a following ended (sanctum copy left); each switch at 0.
3. Fate: kept; left for tower endings 4, 5 and 7, a suppressed temple, an overrun town, an abandoned town; F1 to a standing capital; F2 for a sacker ended, a capital ruined, capital 0; `plunder` 0.
4. Duplicates: two plundered copies to one capital make one row; a founder guild that also had a chapter (one row, event 132).
5. Floor: every candidate lost gives a remnant; `remnant` 0 gives none; a world with no book writes no row and prints `books = 0`.
6. Tomb agreement: a caster with three books (copy of the last only); a tomb with an artifact goal still holds the copy; two casters dying in one event (L-S6).
7. Reader: SP0 to SP8 on corrupt copies with exact messages; schema 26 refuses 25; the eight meta keys.
8. Report v8 on fixtures; `SpellbookIndex` accessors and words; `from_rows`.
9. Property: invariants 1 to 7 on shipped seeds 0 to 9 at 512 and on the fixture world; identity against 0.48.0.

### 16.2 Reference

`worldgen/tests/reference/p6_06_spellbooks_reference.py`: recomputes from a world file, without the C++, the rows, the two counts, the meta keys and the `[spellbooks]` block. It reads P6-04's tombs from `derived_site` and `figure` (rule 1 of 7.1 with L-S6) and checks them against the world's `dungeon` goals. Commands `golden [--check]`, `identity`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]`, `dump <db>`, `census`, `selfcheck`. Where two readings are possible it takes the most literal one (P6-04a L-P5). `p3_data_reference.py` learns the id `spellbooks`.

### 16.3 Fixtures

`spellbooks-small`: the `prizes-small` world at 512 with `worldgen/tests/data/spellbooks/derive/spellbooks.toml` (all switches 1). Hand grids in `worldgen/tests/data/spellbooks/grids.txt` (books, towers with endings, libraries in sacked, overrun and standing towns, capitals, guilds with founders and chapters, `faith_of` rows, lore and other gods, sanctums, tombs and dungeon goals).

### 16.4 Golden files

- **New** `worldgen/tests/golden/p6-06-spellbooks.txt` (constants, codes, fields, grid results, world cases `spellbooks-small` 0 to 4 at 512 and shipped 0 and 1 at 1024: row counts, the `spellbook` table hash, the block, the meta lines).
- **New** identity golden `worldgen/tests/golden/p6-06-identity.txt`, recorded from 0.48.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but `file`, `schema`, `table meta` and `table spellbook`, and both history reports without `generator_version`. `p6-04-identity.txt`, `p6-05-identity.txt` and `p6-04a-identity.txt` must not move.
- **Moved** by L-M1 (only version constants and the new table's lines): `p3-01-data.txt`, `p3-07-report.txt`, `p6-02-roads.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt`, `p4-04-markers.txt`; by validation `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
- **Hash cases**: none added if the twenty-two cases together hold a tomb copy, a guild copy and a plundered copy (validation checks); else one case `p6-books-1024` with a plundered copy.

### 16.5 CTest entries (new only; none into entries near their timeouts)

`worldgen-tests-spellbooks` (`derive_spellbooks_p606_test.cpp`: data, schema, reader, report, words), `-spellbooks-unit` (the grids), `-spellbooks-golden`, `-spellbooks-property-a`, `-b`, `worldgen-tests-slow-spellbooks` (suite `spellbooks-slow`: shipped 0 and 1 at 1024, 3 at 2048), `worldgen-cli-tests-spellbooks` (`cli_spellbooks_test.cpp`: `report` block, `--until marks` leaves the table empty). Adapter `worldgen/tests/derive/p6_06_api.hpp`.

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

## 20. Questions for Paul

**Q-P6-06-1. Books in a sacked library.** **Recommendation:** the sackers carry them to their capital if it still stands at the present day; otherwise those copies are lost. Alternatives: burnt (lost always), or left in the ruin. **Meanwhile:** as recommended.

**Q-P6-06-2. Can a book be lost entirely?** **Recommendation:** no; if every copy was lost, one copy survives in the ruins of the tower where it was written, so every book in the chronicle can be found. Alternative: allow lost books that exist only in the chronicle (a quest hook could seek one). **Meanwhile:** as recommended.

**Q-P6-06-3. A world whose history wrote no book.** **Recommendation:** it has no spellbooks in the world file and the stage invents none (history is closed); the game's merchants and common spells cover it. Validation reports how often it happens. **Meanwhile:** as recommended.

**Q-P6-06-4. What a caster's tomb holds.** **Recommendation:** the caster's last book only (the one already named as the tomb's prize), so other books are found in towers, guild houses and temples. Alternative: every book the caster wrote. **Meanwhile:** as recommended.

## Revision notes

- r1 (2026-12-15): first text, on 0.48.0 (schema 25, 165 streams, twelve stages with `spellbooks`).
