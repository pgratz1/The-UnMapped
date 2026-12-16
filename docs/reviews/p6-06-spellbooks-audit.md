# P6-06 spellbooks: determinism audit

Change: `git diff cb6d0c1b abf834ac -- worldgen/src worldgen/include tools/worldgen-cli game/data worldgen/CMakeLists.txt`
on `p6/06-spellbooks`. The review covers commit abf834ac, not the working tree, without the test directories: the new
`worldgen/src/derive/spellbooks.cpp`, `spellbook_checks.cpp`, `spellbooks_internal.hpp`, `places.cpp`, the
headers `derive/spellbooks.hpp`, `derive/places.hpp`, `stages/spellbooks.hpp`, `inspect/spellbook_index.hpp`,
`src/inspect/spellbook_index.cpp` and `spellbooks_report.cpp`, the `spellbook` DDL, writer and reader, the stage
context's `civilizations()` and `guild_kinds()`, `STAGE_NAMES` and `implemented_stages()`, the tuning schema in
`src/data/kinds_roads.cpp` and `game/data/derive/spellbooks.toml`, and report v8. Spec
`docs/specs/p6-06-spellbooks.md` r1, sections 2 to 8, 10, 13 and 15, with the lead rulings L-B1 to L-B7. Generator
0.49.0, schema 26, world report v8. Nothing was built or run except the lint.

**Verdict: pass with advisories.** No blocking finding. Five advisories. A1 is a reader defect against L-B1 that is
not a platform risk. The integrator's working tree already fixes it, and the fix must be in the merged commit.

## Blocking findings

None.

## Advisories

**A1. SP6 ignores L-B1 (`worldgen/src/derive/spellbook_checks.cpp:108` to `119`, at abf834ac).** SP6 runs whatever
`spellbooks.tomb_copy` is. Failing case: generate any default world whose history has a caster tomb with a book goal
(`dungeon.goal_type` 3, almost every world), using a data root with `tomb_copy = 0`. The stage correctly writes no
place-2 row. `SpellbookIndex::load` then returns `spellbook: the tomb s<site> holds book b<goal> and no copy`, so
`report` fails on a world the generator itself wrote. Every platform agrees, so no world byte is at risk. The working
tree at the time of this audit adds `w.meta.tuning.tomb_copy != 1 ||` to the skip test, which is the ruling. That
change must be in the merge commit, and a test must generate with `tomb_copy = 0` and then load.

**A2. Two copies of the "first participant in a role" lookup (`worldgen/src/derive/places.cpp:19` to `41`,
`worldgen/src/derive/spellbooks.cpp:119` to `133`).** `places.cpp` has its own `row_by_id` and `first_in_role`.
`BookFacts` has `by_id` and `role_first`. Both copies are identical today: they find the role by key through the
compiled catalogue, scan in ascending `seq` and do not test `entity_type`. Failing case: a later change adds an
entity-type test to one copy, for example after a catalogue change that gives a role to two entity types. The
sacker (`places`) and the realm, guild or following (`BookFacts`) would then be read by different rules. Generator and
reader would still agree, because both use the same code path, so the only trace would be the reference's
`check-world`. Fix: one helper in `places.hpp` (or a shared derive header) that both use. P6-07 should call that same
helper.

**A3. A third hand-built `SitesInput` (`worldgen/src/derive/spellbooks.cpp:368` to `395`).** The stage builds the tomb
set through `derive::resting_places`. That is the function P6-04's `SiteIndex` uses (`site_index.cpp:166`), so the
tomb rule exists in only one copy, as spec 2 asks. Its input, however, is filled field by field, separately from the
sites stage (`sites.cpp:740`) and from the reader's `sites_input_of`. The grids stay empty, and `end_year` comes from
`history_params().span` while the reader takes it from meta (the two-source note of P6-04a A5 and P6-05 A1).
`Facts` and `DerivedIndex::rest` read neither, so the result is the same. Failing case: if a later P6-04 change makes
`rest()` read a field this copy leaves empty, such as `end_year` for a burial year, `artifact_holdings` filtered by
year, or a grid, the stage's tombs differ from the reader's. Every world with a caster tomb would then fail SP5 or
SP7. That would be the same on every platform, but it would break `report` for every world. Fix: one
`sites_input_from(StageContext&)` helper that the sites and spellbooks stages share.

**A4. House and sanctum lookups do not test the origin event's kind (`worldgen/src/derive/spellbooks.cpp:91` to
`104`).** Spec 2 defines H(g) through a 132 or 135 and the sanctums through a 108 or 131. The code takes any kind-8
or kind-7 `site` whose origin event has a `guild` or `faction` role. Today only those kinds open such sites, so the
result is the same. Failing case: a future history kind that opens a kind-7 site and has a `faction` role, for example
a refuge for an order. It would silently add sanctum copies on the generator and reader alike. The test-side
reference, which reads spec 2 literally (L-P5), would differ. Fix: add the kind test by key (`guild_founded`,
`guild_house_moved`, `cult_suppressed`, `cult_uncovered`). Alternatively, record in the spec that any opener counts.

**A5. `places.hpp` before P6-07 reuses it (`worldgen/include/worldgen/derive/places.hpp:26` to `70`).** The header is
safe to reuse as it stands. It is pure, its only static is the catalogue id of `sacked` (initialised thread-safely
from a compiled constant), and it holds no pointer past a call. Each lookup is a binary search, so P6-07 must meet
three preconditions that nothing checks:
- every `PlaceWorld` span must be in key order, and nothing asserts it. With unsorted input the result is silently
  "not found", not an error;
- `place_fate` takes a site only. A chronicle kept in a settlement with no site, such as a capital's annals, needs a
  settlement form, which should be added to this header and not written inline;
- `site_settlement` throws `places: site s<id> does not exist`. Each caller's reader must map that to its own prefix,
  as `spellbook_tables_problem` does at `spellbook_checks.cpp:156`, or the first error differs between consumers.

Fix: add a debug-time order assertion or a precondition comment to `PlaceWorld`, and name the settlement-only form in
P6-07's spec.

## What was checked and found sound

- **No draw, no stream.** The stage reads stored rows only. `streams.hpp` is untouched (165 streams), and no earlier
  key can move.
- **No floating point, `<cmath>`, `<random>`, unordered container, pointer-keyed order, thread, time, locale or
  environment** in any added line (grep of the diff). The relation pointers in `BookFacts::faiths_` and `chapters_`
  are kept in table order and never compared or sorted by address. The containers are `std::map` and `std::set`
  keyed by ids or id tuples, plus sorted vectors. `SpellbookIndex`'s keys are `(key, id, row index)`, and ids are
  unique, so the index never decides an order.
- **Every choice is totally ordered.** Books are visited in ascending id. Guilds of learning come in ascending faction
  id: they are found through `guild_kind.key` `college` or `coven` by text and never by number. The house is the
  smallest open kind-8 site id (`emplace` over ascending sites keeps the first). Sanctums come in ascending site id.
  The faith row has the smallest `a_id` (L-B6). Among rows with the same `a_id` the first in table order wins, which
  is the smallest `since`, because the relation primary key is `(a_type, a_id, b_type, b_id, kind, since)`. The
  chapter is the first row in force in table order, again the smallest `since` (L-B6). The tomb comes from P6-04's
  `resting_places`, filtered to casters and kind 13 and stable-sorted by (figure, site). Duplicates keep the first
  candidate in place order 1 to 5, and the final rows are stable-sorted by (`book`, `place`, `site`, `settlement`),
  a key unique within a book after 4.3. Ids are assigned from 1 in that order.
- **Table order is guaranteed both in the run and in the reader.** The writer enforces ascending keys for `book`,
  `figure`, `site`, `settlement`, `faction`, `event`, `god`, `civilization`, `guild_kind`, `event_participant`
  `(event, seq)` and `relation` (the full primary-key tuple). The reader reads every table ORDER BY its primary key
  COLLATE BINARY. `std::string` `<` and SQLite BINARY collation both compare bytes, so `relation.kind` sorts the same
  way. The in-run rows and the reader's rows therefore come in the same order, and no rule relies on an order that the
  writer does not enforce.
- **`civilizations()` and `guild_kinds()`.** Both are filled from `StageContext::write_civilization` and
  `write_guild_kind`. History calls each exactly once per row, after the run (`history.cpp:216`, `:239`). Both are
  appended to the committed rows in writing order and returned as spans of `pipeline.rows()`. The spellbooks stage
  writes neither table and nothing is appended to the committed rows while it runs, so no span is invalidated. No
  earlier stage reads the new vectors. The pipeline has no resume path that would need to load them from a file.
- **The tomb lookup is shared, not copied.** The stage calls `derive::resting_places`. The reader goes through
  `SiteIndex::resting_place`, which is built by the same function (`site_index.cpp:166`). `caster_tombs` only
  filters, and `DerivedIndex::rest` reads no field that differs between the two inputs (A3).
- **Readers and the order of checks.** `SpellbookIndex::load` is the only reader. `spellbooks_section` and any later
  consumer go through it, so every consumer gives the same first error. The history readers run no SP check, the same
  arrangement as P6-05's land marks. The order is: SP0 (in `load` and again in `problem`, with the same text), SP1
  (`meta_value_invalid`, keys in byte order), the two errors for a missing input, then SP2 to SP8 in spec order. A
  `FatalError` from the shared helpers is mapped to a `spellbook:` prefix.
- **Meta keys.** The stage writes eight keys in byte order through `set_meta_integer`, the canonical text. The reader
  parses them with `parse_canonical_u64` and checks the range: 0 to 1 for the switches, 0 to `INT64_MAX` for `lost`
  and `remnants`. The report reads the same keys. `lost` is counted before duplicates (L-B3), and
  `most_at_one_site` counts `site != 0` only (L-B2).
- **Integer widths.** All columns are `int64`. The only `size_t` to `int64` casts are row positions and counts far
  below 2^31. No signed shift, and no sum that can overflow. The report's p50 uses the same formula as P6-04
  (`(n - 1) * 50 / 100`).
- **No earlier table can move.** `spellbook` is the last DDL statement (49) and `spellbooks` the last stage. The
  stage writes only its table, its `meta.stages` entry and its meta keys. The tuning file changes the content hash in
  `meta` only, and no draw is keyed on the content hash. The empty world gains one page.
- **Edge worlds.** A world with no book writes no row, both counts are 0 and the report shows `books = 0` and
  `copies_per_book = 0/0`. `--until` any stage up to `marks` leaves `spellbook` empty, and SP0 refuses rows there.
  The pipeline is a prefix, so `spellbooks` never runs without `history`, `routes`, `sites` and `marks` (L-B4's
  region test is enough). A wild tower (`settlement` 0) is never plundered, and a site of neither table is fatal with
  the `places:` prefix.
- **Lint.** On an export of abf834ac: `python3 -B tools/lint/determinism_lint.py --self-test` gave 27 snippet files
  and 0 failures, and the scan covered 269 C++ files and 16 CMake files with 0 findings. The new files are under
  `worldgen/src/derive/`, so the general rules and `history-sequential-rng` cover them. No new pattern justified a new
  lint rule: the A2 and A4 issues are not visible to a lint.
