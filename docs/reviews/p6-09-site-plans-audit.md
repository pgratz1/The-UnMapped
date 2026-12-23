# P6-09 site plans: determinism audit

Stage P6-09 (generator 0.59.0, schema 35), branch `p6/09-site-plans` at 72487a6f, against main e53adf8e.
Spec `docs/specs/p6-09-site-plans.md` r2 with rulings R2-1 to R2-4 (`p6-09-round2-rulings.md`) and L-1 to L-24
(`p6-09-integration-notes.md`).

## Verdict: pass

No blocking finding. Nothing found in the change can make `world.db`, the world report or the golden pictures differ
between GCC, Clang and MSVC. Ten advisories follow; none changes output as built.

Limits of this audit, by its brief: nothing was built. MSVC was not compiled or run here (CI proves it). The one
binary used, `linux-gcc-release` `worldgen-cli`, has a file time of 04:37, four minutes before the commit time of the
last engine change 7dbdbb8a (04:41); the integration notes say it was built from that tree, and no engine file
changed after it, but this audit could not prove the binary equals the head.

## Blocking findings

None.

## Advisories

**A1. A discarded trial build is undone by restoring the counters only.**
`worldgen/src/derive/structures.cpp:1361` to `:1400` (`choose_great`): the trial `Maker` takes `World&` and the only
state it changes today is `World::counters` (every `w_.counters` increment in `structures_built.cpp:57`,
`structures_crypt.cpp:44` to `:89`, `structures_ground.cpp:109`, `:177`, `:240`, `structures_grow.cpp:619`, `:626`,
`:667`, `structures_mine.cpp:42`, `:62`), which line 1368 saves and line 1396 restores. Ids, room and link seqs, the
link counter, items and burrow state are members of the `Maker`, and the trial's results live in a local vector, so
nothing else leaks; the parent hold of a child mine is built once into that local vector and never reused by the real
pass. The protection is by convention: a later member of `World` that a `Maker` writes (a cache, a statistic) would
leak from a discarded trial into later rows or meta values. Fix: give `Maker` a `const World&` and a separate
`StructuresCounters&`, and hand the trial a scratch counter object.

**A2. The chronicles are derived ahead of `hooks` in two more places.**
`worldgen/src/derive/structures_stage.cpp:29` to `:62` (`chronicles_of`) and
`worldgen/src/inspect/structure_index.cpp:105` to `:144` (`read_chronicles`) each fill a `HooksInput` by hand, beside
the `hooks` stage itself. Kind-5 items store chronicle ids, so the three field lists must stay equal; a field added
to one only would show as a reader failure (ST8 or ST14), the same on every platform, not as a platform difference.
The reader's fallback for a world without `hooks` uses `derive::HooksTuning{}` (line 142) where the stage used the
content's tuning (engineer reading 1, still open): a `--until structures` world made with a hand-made hooks tuning
can fail its own reader. Coverage is thin: seed 102 at 1024 has 16 chronicles and no kind-5 item (12 lie at capitals,
4 at plot sites with no structure). Fix: one shared function that fills the `HooksInput` for all three callers; store
or refuse a non-shipped hooks tuning for `--until structures`; validation names a hash case with a kind-5 item or
adds it to the witness list of spec 27.5.

**A3. 51 meta keys as built, the spec says 50.**
`worldgen/include/worldgen/derive/structures.hpp:167` (`STRUCTURES_FIELD_COUNT` 40 since `great_min`, R2-1) plus the
11 counters; seed 102 stores 51 `structures.*` keys. Spec 17.3 and the ST0 row of 19 say 39 fields and 50 keys. For
the as-built revision; a reader written from the spec text would refuse the world.

**A4. The spec's fatal check on room indices is not in the code.**
Spec 16: "a level has fewer than 4093 rooms (fatal otherwise)". `Level::next_i` is never tested
(`structures_grow.cpp`, `structures_mine.cpp`, `structures_crypt.cpp`), while the keys 4093 to 4095 of a level are
taken by the cell count, the rich side and the count (`structures_crypt.cpp:66`, `structures_mine.cpp:27`,
`structures_grow.cpp:399`). The field ranges bound a level to about 200 indices, so no key collides today. Fix: a
`fail` in `add_room` when the index reaches 4093, or strike the sentence.

**A5. Input order is a precondition that only the plan parts check.**
`structures.cpp:91` (`by_id`), `:729` (census), `:804` (dungeons), `:809` (plans), `:922` (event values), `:964`
(event participants), `:885` (diggers, `binary_search`) search by key order; `World::occupant` (`:845`) and the
barrow burials (`structures_items.cpp:158`) take the first match in input order. Only plan-part seq order is tested
(`:690`). As built the order holds on both sides: the stage reads in-run rows whose writers refuse a key out of
order, the reader reads tables in key order, and `report` runs `StructureIndex::verify`, which recomputes every row.
Fix: key-order checks at the top of `World::World`, as `places.hpp` got after P6-06's audit A5.

**A6. The burrows between structures have no generated witness.**
`structures_dug.cpp:200` to `:307` (`cross_burrows`): 0 such links in seed 102 and in the 200 calibration worlds
(round 2 rulings). The path is integer only, in id order, with the total order (gap, seq, seq), but no cross-compiler
hash case runs it; it rests on the hand grid `undercroft_dug_necropolis`. Burrows inside a structure do occur (6 in
seed 102). Fix: a hash case or slow golden case on the `structures-dug` data, when validation picks the witnesses of
27.5.

**A7. The end year comes from two places.**
`structures_stage.cpp:90` takes `history_params().span`, `structure_index.cpp:166` takes the history tables' end
year. Equal in every generated world; the standing advisory A1 of P6-05.

**A8. MSVC portability details, proven only by CI.**
`structures.cpp:734` and `:735` use `std::prev` without `<iterator>` (found through other headers on all three
standard libraries today). `structures_draw.cpp:262` and `:263` are dead stores, overwritten at `:265` and `:266`.
Every narrowing in the stage is an explicit cast and every row column is `int64`, so C4244 and C4267 should stay
quiet; this audit could not compile to confirm.

**A9. Reader cost.**
ST2 builds a second `World` (`structure_checks.cpp:582`, `structure_classes`); ST8 resolves each item by a linear
`any_of` (`:349`); `structure_for` (`structures.cpp:1509`) reruns the pre-pass and every trial build on each call;
`report` loads the index twice (load, then verify with the full recomputation). Not measured. Cost only.

**A10. The lint was edited by the engineer.**
`tools/lint/determinism_lint.py:117`: `worldgen/include/worldgen/stages/structures` added to `DERIVE_DIRS`. The
change is right (rule `history-sequential-rng` now covers the stage header) and is accepted; the lint is the
auditor's file, so such an edit should come through the audit. No rule was added in this audit: the stage shows no
new pattern, and a `std::clamp` rule would meet 33 older uses.

## What was checked

Read in full: `worldgen/src/derive/structures.cpp`, `structures_internal.hpp`, `structures_grow.cpp`,
`structures_ground.cpp`, `structures_built.cpp`, `structures_mine.cpp`, `structures_crypt.cpp`,
`structures_hold.cpp`, `structures_items.cpp`, `structures_wear.cpp`, `structures_dug.cpp`,
`structures_stage.cpp`, `structure_checks.cpp`, `src/inspect/structures_report.cpp`; the load path of
`src/inspect/structure_index.cpp` (lines 98 to 330, 519 to 527); the rules and inputs of
`include/worldgen/derive/structures.hpp`; the diffs of `db/writer.cpp`, `stages/stage.cpp`, `db/schema.hpp`,
`core/streams.hpp`, `version.hpp`, the `digs` field in `data/kinds_creatures.cpp` and `kinds_history.cpp`,
`history/data_checks.cpp`. Searched, not read line by line: `structures_draw.cpp`, the rest of
`structure_index.cpp`, `tools/worldgen-cli/cli.cpp`, `data/kinds_structures.cpp`.

1. **Integer math.** No `float`, `double`, `<cmath>` or `std::clamp` in any file of the stage, the reader, the
   report or the drawing. `/`, `%` and `>>` appear only on values that are non-negative by construction (room
   widths, cell indices, counts, the ending bit mask with `ending` in 1 to 15); negative numerators go through
   `plan_div` and `plan_rnd` (`structures_grow.cpp:30` to `:41`, `:215`, `:220`, `:324`, `:325`, `:591`,
   `structures_mine.cpp:48`, `structures_ground.cpp:22`, `:114`). C++ division is the same on every compiler; this
   point guards agreement with the Python reference, which `check-world` confirms. Min and max pairs are written
   out, with `std::max(lo, hi)` where a scale can cross them (`structures_grow.cpp:154`, `structures_built.cpp:79`).
   Products are far inside `int64`. The hold's `layout_seed` is a `uint64` draw cast to `int64` (defined in C++20;
   35 of 83 are negative in seed 102, stored as signed integers).
2. **Draws.** Keyed only, streams 181 to 184, through `Maker::ds`, `dg`, `dw`, `dr` and one direct draw for the
   storeys (`structures.cpp:1309`); no `Rng`. Keys by purpose do not collide: K_S (0, 0..3), (1, 0..1), (b_i, 0..2),
   (node, 4..5), (4093..4095, 0); K_G (b_i, 8a + 0..4) with `attempts` at most 8, and 64, 65; K_W with w for loops
   (4096 lambda + a, b) and w + 1 for wear (seq, 0..3); K_O (b_i, 0..7), (b_i, 8 + j), and w + 2 for burrows. The
   ways 1 to 3 and 101 to 103 keep sites and holds apart. Draws are pure functions of their key, so no evaluation
   order matters. R2-3 changes the bound of the cuts only.
3. **Order.** No unordered container, no pointer comparison for order (`&k != &l` at `structure_checks.cpp:470` and
   the pointer difference at `structures_dug.cpp:20` are identity and index). Every sort is `std::stable_sort`
   (13 uses); every other choice is a linear scan with a strict comparison ending in an index or id. Rows are
   written in id and seq order and the writers refuse a key that does not ascend (`db/writer.cpp`,
   `require_next_id`, `require_next_pair`). No reference into `levels_`, `rooms_` or `links_` is held across a
   `push_back` (the vault burrow copies its points first, `structures_dug.cpp:57`).
4. **R2-1.** See A1. The trial is the full `Maker::make()` with `great` 1 on a copy of the `Pre`; "none fit" keeps
   the earlier of equals (`sound > best`); `great_min` 0 or no candidate makes no trial. The reader's ST14 runs the
   same `derive_structures`.
5. **Memory and blobs.** Every struct member has an initialiser; no `memcpy`, no struct bytes hashed or stored;
   outlines and link points use P6-08's varint encoder; empty blobs are stored as empty blobs.
6. **Reader checks.** One implementation (`structure_tables_problem`), called by `load` and `verify`; order: missing
   or non-canonical meta (general error, L-19), ST0 kits, styles, diggers, meta range and order, then ST1, ST2, the
   `great` pre-check, ST3 to ST13 per structure in id order, the totals, ST14. No map iteration. Indexing by row
   values is guarded by the earlier checks (type by ST1 before `in.kits[type - 1]` at `structure_checks.cpp:131`, rooms by ST7 before ST9 and
   ST11, `to_structure` by `pre_of` before the table index). A `FatalError` from the rules becomes a reader error.
   L-17 (`structures_ground.cpp:212`) is a half-open integer test; L-21 (`structure_checks.cpp:349` to `:363`) is a
   lookup by id.
7. **Drawing.** `structures_draw.cpp` is integer only (doubled pixel centres, cross products, integer line
   stepping), and so is the default scale of R2-4 (`:403` to `:415`). The stage golden holds `render --site-plan`
   pixel hashes, which the golden entries compare on each preset; `world-hashes.sh` does not compare these pictures
   across presets.
8. **Schema.** Nine tables, created last, `STRICT`; `SCHEMA_VERSION` 35, `GENERATOR_VERSION` 0.59.0, 184 streams,
   19 stages with `structures` after `creatures` and before `sky`. Seed 102 holds 76 tables and 51 `structures.*`
   keys (A3).
9. **Lint.** `determinism_lint.py`: 354 C++ files, 0 findings; `--self-test` passes (27 snippet files).

### Experiments (existing binary)

1. Seed 102 at 1024 with the shipped data, generated twice: `hash --detail` (98 lines) and `report` are byte
   identical between the two runs, and `report` (which runs `verify`, the reader's full recomputation) exits 0.
   This is the world where the first candidate for the great dungeon is unfit: `structures.great` is 198, a lair
   with 32 rooms, none collapsed.
2. A 512 world on `worldgen/tests/data/structures/structures-dug` did not run: the folder is not a complete data
   root (exit 3, required kinds missing). The burrow paths were therefore read, not run (A6).
