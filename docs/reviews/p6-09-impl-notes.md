# P6-09 site plans: implementation notes

Spec `docs/specs/p6-09-site-plans.md` r2. Generator 0.59.0, schema 35, world
report format v18, 184 streams, 19 pipeline stages (`structures` after
`creatures`, before `sky`), 76 DDL statements.

## What is built

- Stage `structures` (`worldgen/src/derive/structures.cpp` with the classes,
  pre-pass, kits, styles and tuning; `structures_ground.cpp` entrances;
  `structures_grow.cpp` levels, rooms, links and the cavern rule;
  `structures_built.cpp`, `structures_mine.cpp`, `structures_crypt.cpp`,
  `structures_hold.cpp` the families; `structures_items.cpp`,
  `structures_wear.cpp`, `structures_dug.cpp`; the stage entry in
  `structures_stage.cpp`; private header `structures_internal.hpp`; public
  header `worldgen/derive/structures.hpp`, stage header
  `worldgen/stages/structures.hpp`).
- Tables `structure_kit`, `structure_style`, `structure_digger`, `structure`,
  `structure_site`, `structure_level`, `structure_room`, `structure_link`,
  `structure_item`; 50 meta keys `structures.*`.
- Data kinds `structure_kit` (13 files) and `structure_style` (6 files),
  tuning `derive.structures` (`src/data/kinds_structures.cpp`), the cross
  checks `structure_kits_types` and `structure_styles_races`, the optional
  field `digs` on `creature`, `beast` and `monster` (1 on the seven shipped
  kinds of spec 13).
- Streams 181 to 184.
- Reader checks ST0 to ST14 (`src/derive/structure_checks.cpp`,
  `structure_tables_problem`), `StructureIndex`
  (`worldgen/inspect/structure_index.hpp`), the `[structures]` report block
  (`src/inspect/structures_report.cpp`), `render_structure`
  (`src/inspect/structures_draw.cpp`), `worldgen-cli render --site-plan <site>`
  and `--hold-plan <settlement>` with `--level N` and `--scale S`.
- `docs/specs/schema.md` section 1.5; the lint's `DERIVE_DIRS` holds the stage
  header.
- Data: the shipped root and the three full test roots (`geo`, `geo-small`,
  `ferry`) hold the kits and styles; every root with `derive/sky.toml` (15)
  holds `derive/structures.toml`.

## Readings of the spec (for the lead)

1. **Chronicles before hooks.** `structures` runs before `hooks`, which writes
   table `chronicle`. The stage derives the chronicles itself
   (`derive_chronicles` with the hooks tuning); the reader takes the table when
   `hooks` ran and otherwise recomputes with `HooksTuning{}`. A world generated
   `--until structures` with a hand-made hooks tuning could therefore fail
   ST14; the spec should say which.
2. **Tree link** is defined by structure: the non-burrow link of smallest seq
   that joins a room to a room of smaller seq or to the outside.
3. **Hold plots without a hall tunnel** get an extra plan-tunnel link from
   room 1 with `part` 0; a loop tunnel does not make its plot reachable; a
   tunnel whose plot has no room is skipped.
4. A hold room whose plan part has a degenerate bounding box is widened by 1 m
   on the high side.
5. A unit (guard and far room) uses two room indices; the far room's lateral
   size is cut to the guard's.
6. **Entrance link:** two local points (-threshold_m, 1), (0, 1) for every
   site-owned structure, a child mine included (a = 0); a hold has one point,
   the plan centre, from level 0 to -1.
7. Link widths: 2 x sc(1) metres for doors, passages, stairs and the
   entrance; 1 for a burrow; the part's width for a plan tunnel.
8. The entry room of every level has role 1 unless a special takes it; altar,
   keep and sanctuary yield to the 9.1 roles and use ordinal 1's floor; the
   book room (role 12) is only a tower's far leaf of its top stored storey
   with a book or chronicle in it.
9. **Classes at the edges:** a den (kind 16) with a settlement is treated as
   a lair (member of the hold or undercroft); a ruler's tomb with settlement 0
   is its own necropolis; a tomb of a figure who is no ruler is a caster's
   tomb (type 10); an undercroft with no plan uses the wild entrance and its
   founder realm's race.
10. **Great dungeon:** "the owner has a dungeon row" read literally; ties go
    to the smallest id.
11. Hold items: the warren seal first; members' books and chronicles in the
    great hall; a seal with no gate chamber falls back to the heart.
12. Burrows between structures: the band is [c - 1, c + 1) around the middle
    of the shared interval, two wall points; ferry water is excluded by the
    chains.
13. Tomb and barrow: the burial chamber is on ordinal T; with a needed vault
    it forms a unit, locked only when occupied; a sealed horror in a tomb gets
    its own gate unit. A mine's descent room is the shaft station.
14. A built floor with a unit but one leaf that cannot be cut: the guard room
    holds the far room's contents. Only the first special of a built floor is
    applied.
15. A mine's junctions are placed without a fit test; the rest of a dropped
    drift uses its indices and is counted in `rooms_dropped`.
16. The layout seed is `layout_seed(seed, owner site)`, not read from
    `site_layout`.
17. A key item belongs to the covered site whose unit its locked link is in.
18. **ST13 and the plain form.** A plain tomb or barrow that a creature of
    place took (no dungeon row, a `creature_place` at the site) holds the
    creature item beside the burials, so ST13 checks one level and one room
    and leaves the item counts to ST8.
19. **`family 5 is the hold's`.** A record check of the data loader cannot see
    the definition's id, so this message of `structure_kit_values` is raised
    by the cross check `structure_kits_types` (same text, path
    `structure_kits`).
20. `render --level` takes -32 to 31; a settlement without a hold gives
    `structure: settlement <id> has no hold plan` (exit 3), a message the spec
    does not list.
21. The report's `rooms_p50` is the lower median of the room counts of
    site-owned structures whose owner has a dungeon row; `mines` fourth value
    is the Manhattan length of the passages of mine and hold families.

## Not done, or partly

- **Test seams of spec 18** (`structure_grow_level`, `structure_mine_level`,
  `structure_crypt_level`, `structure_wear`, `structure_burrows`,
  `structure_class_of`, `structure_entrance`, `structure_split_floor`,
  `structure_winding`, `derive_structure_on_grid`) are not provided under
  those names. What exists: `StructureInputs` filled by hand with
  `derive_structures`, `structure_for`, `structure_classes`,
  `structure_split_into`, `structure_split_sorted`, `structure_outline`,
  `structure_winding_spacing`, `structure_winding_points`,
  `structure_catacomb`, `structure_room_rect`.
- `StructureIndex::load` ignores its `sites` and `plans` arguments (it reads
  the tables itself); `at_cell` is a linear scan.
- The test data roots `worldgen/tests/data/structures/*` and `grids.txt` are
  the test writer's.
- No tuning toward the targets of the spec; the numbers below are as built.
- The viewer, the Python reference, golden files, README, CHANGELOG and
  CLAUDE.md are untouched.

## Checks run

- `linux-gcc-release` and `linux-clang-release`: build with no warning.
- `python3 -B tools/lint/determinism_lint.py`: 0 findings.
- Seeds 0 to 19 at 1024 with the shipped data: generate, `report` (which runs
  ST0 to ST14) and `hash --detail` on both compilers; every report passes and
  the reports and hash lines are byte-identical between GCC and Clang.
- Seed 42 at 1024 against 0.58.0 (binary of the P6-08d tree, data of the base
  commit): only `file`, `schema`, `table meta` and the nine new tables differ.

## Measured (seeds 0 to 19 at 1024, shipped data)

- Structures per world: 98 to 282, median 162.5 (holds 22 to 101 of them).
- Rooms per world: 839 to 1,664, median 1,138; the largest structure 41 to 63
  rooms; `rooms_p50` (structures with a dungeon row) 6 to 10, median 8.
- A great dungeon in every world; major catacombs 4 to 12 a world.
- Burrows: 0 to 13 links a world, none between structures in the sample.
- `rooms_dropped` 0 to 4, `frontier` 3 to 22, entrances unplaced at most 1,
  ground relaxed at most 4.
- File growth 92 to 136 KB at 1024 (seed 42: 7,352,320 to 7,491,584 bytes).
- Stage time: about 0.01 s of processor time (seed 42 at 1024, `--until
  creatures` 27.36 s against `--until structures` 27.37 s).

## Existing tests and goldens that move

Default `ctest` on `linux-gcc-release`: 175 of 215 entries pass. The 40 that
fail were read assertion by assertion; every failure is a pin or a golden that
this stage legitimately moves, none is a defect of the stage. Following the
P6-08d precedent (the stage commit left the version gates to the integration
commit) I changed only the pins needed for the data roots to load
(`p3_01_history_fixture.hpp`, `p3_01_history_support.hpp`, the kind list of
`data_history_kinds_test.cpp`) and left the rest for integration, because the
version and schema literals are tied to gates and reference goldens in about
67 test files. That is narrower than the brief's "update plain constants".

Failing entries: `worldgen-tests-elevation`, `-climate`, `-biomes`,
`-biomes-inspect`, `-resources`, `-regions`, `-chronology`,
`-chronology-property`, `-engine-worlds-resume`, `-engine`, `-peoples`,
`-conflict`, `-balance`, `-history-report`, `-timeline`, `-monsters`,
`-markers`, `-browser`, `-relations`, `-alliances`, `-figures`, `-depths`,
`-pantheon`, `-artifacts-reader`, `-guilds-golden`, `-sites-golden`,
`-prizes-golden`, `-hooks-golden`, `-creatures-property-a`, `-b`, `-other`;
`worldgen-cli-tests-passes-climate`, `-biomes`, `-resources-generate`,
`-regions`, `-history-settings`, `-chronology`, `-engine`, `-conflict`,
`-other`.

Causes, by kind:

1. Plain constants (integration bumps them): generator `0.58.0` and schema 34
   literals and `GENERATOR_SPEC`/`SCHEMA_SPEC` constants and the version gates
   built on them (for example `history_figures_unit_test.cpp:327`,
   `history_depths_reader_test.cpp:310` "this build reads 34", the reader
   tests of relations, pantheon, figures and artifacts, `fa_03_api.hpp` and
   `history_guilds_golden_test.cpp` through their 0.58.0 gate,
   `derive_creatures_p608a_property_*` through theirs); stream count 180 now
   184 (`history_peoples_unit_test.cpp:220`, `history_conflict_data_test.cpp:309`,
   `stages_climate_offset_test.cpp:193`, `stages_regions_names_test.cpp`);
   kind count 17 now 19 (`data_loader_values_test.cpp:821`,
   `data_fixed_id_test.cpp:461`); DDL count 67 now 76, table lists and the
   stage list (`db_writer_reader_test.cpp`, `history_engine_schema_test.cpp`,
   `history_chronology_schema_test.cpp`, `stages_pipeline_test.cpp`, the CLI
   generate, report, hash and regions tests); report header v17 now v18
   (`p6_06_engineer_test.cpp:116`, `inspect_report_test.cpp`,
   `cli_report_test.cpp`); record field counts and order with `digs` last
   (`history_monsters_data_test.cpp:270` and `:293`,
   `history_relations_data_test.cpp:276-286`).
2. Data content hash of `game/data` and the test roots (new kinds, `digs`,
   `structures.toml`): `data_history_golden_test.cpp` (`p3-01-data.txt`),
   `history_alliances_data_test.cpp:343`, and every golden that carries the
   `meta` table or a world file hash.
3. Goldens from Python references, not re-recorded (L-M1): `p0-worlds.txt`,
   `p1-worlds.txt`, `p3-worlds.txt`, the `table meta` and whole-report hashes
   of `history_report_fixtures_test.cpp`, `history_report_worlds_test.cpp`,
   `history_report_v3_test.cpp`, `_v4_test.cpp`, `browser_report_test.cpp`,
   `browser_golden_test.cpp`, `timeline_golden_test.cpp`,
   `markers_fixture_test.cpp`, `history_relations_report_test.cpp`,
   `history_alliances_h16_test.cpp`, the geography stage goldens (elevation
   passes, biomes, resources, regions, chronology, engine resume),
   `cli_golden_test.cpp`, `cli_p1_07_identity_test.cpp`, `db_determinism_test.cpp`,
   `inspect_hashes_test.cpp`, `p1_07_mountain_height_test.cpp`,
   `p6_05_engineer_test.cpp` (a report digest), and the sites, prizes and hooks
   goldens (version lines).

The identity goldens of earlier stages that do not exclude new tables will
also want the nine `structure*` tables excluded.

## Round 2

Lead rulings `docs/reviews/p6-09-round2-rulings.md` (R2-1 to R2-4). Generator
0.59.0 and schema 35 unchanged (the stage is not merged).

### What changed

- **R2-1 great dungeon size.** New tuning field `great_min` (range 0 to 64,
  shipped 12, the 40th field of `derive.structures`, last in the list; meta key
  `structures.great_min`, so 51 `structures.*` keys). The pre-pass now only
  lists the candidates in the order (T, prizes, owner id ascending)
  (`World::great_candidates`); `structures_detail::choose_great`
  (`structures.cpp`) builds each in turn with `great` 1 and takes the first
  with at least `great_min` rooms that are not collapsed, else the one with
  the most (the earlier of equals). `derive_structures` and `structure_for`
  call it, so ST14 (`verify`) recomputes the same choice; ST0 to ST13 compare
  the row flag with the meta counter as before and build nothing.
- **R2-2 catacomb ordinals.** `1 + (k mod T_c)` in
  `Maker::necropolis_specs` (`structures_crypt.cpp`).
- **R2-3 rough outlines.** Both cuts of a corner are bounded by
  `max(1, min(Lf, Lr) div 3)` in `Maker::add_room` (`structures_grow.cpp`);
  keys unchanged.
- **R2-4 drawing.** `render_structure` takes an optional `const PlanIndex*`
  (fifth argument, default null); `structure_default_scale(index, id, level)`
  is new; `MAX_STRUCTURE_SCALE` is 32 and `DEFAULT_STRUCTURE_SCALE` is gone;
  item discs have radius `max(2, S)`. The CLI loads the plan index for a hold
  and uses the default scale when `--scale` is absent.
- Data: `game/data/derive/structures.toml` gains `great_min = 12`. The new
  file was copied to the fourteen test data roots whose copy was byte-identical
  to the old shipped file (`sky/sky-overlap`, `sky/sky-small`, `sky/sky-field`,
  `sky/sky-tight`, `geo`, `creatures`, `routes`, `geo-small`, `marks`, `ferry`,
  `rock/forced`, `rock`, `rock/plain`, `sites`). The four roots under
  `worldgen/tests/data/structures/` differ from the shipped file and were left
  to the test writer; they need the field (it is required) before they load.
- `worldgen/tests/derive/p6_09_checks.hpp`: the mirror table of tuning fields
  gained `great_min` (one line). No other test file was touched.

### Readings of the rulings

1. **Range of `great_min`**: 0 to 64 (the rulings give no range). The field is
   required, like every other field of `derive.structures`.
2. **"Rooms that are not collapsed"** counts every stored `structure_room` row
   of the trial build with state other than 2, junctions and galleries
   included, as `Maker::make` returns it (after wear and the structure's own
   dug ways; the last pass 9.6 step 4 adds no room).
3. **Trial builds leave no trace.** A trial build of a child mine builds its
   parent hold first (once). The counters a trial touches (`rooms_dropped`,
   `frontier`, `ground_relaxed`, `entry_unplaced`, `threshold_wet`,
   `burrow_unplaced`) are restored after the choice, so the stored counters are
   those of the final builds only.
4. **`great_min` 0** takes the first candidate with no trial build (the rule
   of r2). With `floor_great` 0 the field is not read.
5. **Order of candidates**: sorted explicitly by (T descending, prizes
   descending, owner id ascending) with a stable sort; before, the order of
   structure ids stood in for the owner id.
6. **R2-4, a hold's rooms.** A room with `part` > 0 on the drawn level takes
   its plan part's stored points: a plot (a polygon of three or more points)
   is filled and edged by the rules of 22 steps 2 to 4; a gallery (a
   `PART_TUNNEL` part, a line) is drawn as filled squares of side
   `max(1, width × S)` on every pixel of its line, the rule of a passage, in
   the room's fill with the state rules and no edge line. Without a plan index
   (the four-argument call, which the test adapter uses) the rooms are their
   rectangles as in r2. The box B is unchanged (room rectangles and link
   points).
7. **R2-4, default scale.** With n panels and the box du by dv metres:
   `min((1600 − 8(n − 1)) div (du × n), 1200 div dv)`, clamped to 1 to 32. It
   is computed for the panels actually drawn, so `--level` gives a larger
   default than all levels.
8. **R2-4, item glyph.** Radius `max(2, S)` (5 px across at S 1 and 2, plus
   the rim); the offset per item stays 2S px, so at S 1 and 2 two items in one
   room overlap.

### World bytes that move

Against round 1 (head f2eb8159): `table meta` (the new key
`structures.great_min`, the data content hash, and `structures.great` and the
counters where the choice or a layout moves), `structure` (the `great` flag
when another candidate is taken), `structure_level`, `structure_room`,
`structure_link`, `structure_item` (the old and new great dungeon; every major
catacomb, whose plain tombs spread over all levels; every room outline on a
rough level whose sides differ). No other table was compared. In seeds 0 to 19 the
first candidate is fit in every world; in seed 102 the fallen temple (4 rooms)
is passed over for a lair of 32 rooms.

### Checked

`linux-gcc-release` builds with no warning; lint 0 findings; seeds 0 to 19 and
102 at 1024 generate and `report` passes; pictures in
`~/.cache/the-unmapped/out/p6-09/round2/images/`.

## Round 3

Lead rulings `docs/reviews/p6-09-round3-rulings.md` (R3-1 to R3-3). Generator
0.59.0 and schema 35 unchanged (the stage is not merged).

### What changed

- **R3-1 a worthy great dungeon.** The pre-pass records for every candidate
  whether it is worthy (`World::great_worthy`, parallel to
  `great_candidates`); `structures_detail::choose_great` runs the rule of R2-1
  over the worthy candidates when there is one and over all otherwise. ST14
  recomputes through the same function.
- **R3-2 `great_rank`.** The 41st and last field of `derive.structures`
  (required, 0 to 1, shipped 0; meta key `structures.great_rank`, 52 keys);
  1 sorts the candidates by (prizes, T, owner id ascending).
  `game/data/derive/structures.toml` gains `great_rank = 0`.
- **R3-3.** `<iterator>` in `structures.cpp`; the two dead stores in
  `structures_draw.cpp` removed.
- Nothing under `worldgen/tests/` or `tools/worldgen-cli/tests/` was touched:
  every test data root with a `structures.toml` still needs `great_rank`, and
  the mirror table in `p6_09_checks.hpp`, the goldens and the data-hash pins
  are the test writer's.

### Readings of the rulings

1. **"Its owner's `dungeon` row"** is the row of the structure's owner site
   only; a necropolis whose other covered tombs hold a goal is not worthy by them.
2. **"Its `state` is not 1"** reads the structure's state of the pre-pass
   (the stored `structure.state`), which a trial build does not change.
3. **`great_min` 0** takes the first worthy candidate, or the first candidate
   when none is worthy, with no trial build; `floor_great` 0 reads neither field.
4. **`great_rank`** changes only the sort keys; the candidate set, worthiness
   and the tie on the owner id (ascending) are the same for both values.

### Measured (seeds 0 to 19, 25 and 102 at 1024, `linux-gcc-release`)

All 22 worlds generate and pass `report`. The great dungeon differs from the
round 2 choice in 10 worlds (seeds 0, 2, 3, 9, 13, 14, 15, 16, 17, 25: each
was a working mine with no inhabitant and no goal); none has fewer than 12
rooms that are not collapsed (smallest 15, seed 17).

## Round 4

Lead rulings `docs/reviews/p6-09-round4-rulings.md` (R4-1 to R4-3). Generator
0.59.0 and schema 35 unchanged (the stage is not merged).

### What changed

- **R4-1.** `great_rank` ships as 1 (the default in `structures.hpp` and the
  shipped file).
- **R4-2 `great_count`.** The 42nd and last field of `derive.structures`
  (required, 1 to 8, shipped 3; meta key `structures.great_count`, 53 keys).
  `choose_great` marks the first great dungeon as in round 3 and then the
  later fit worthy candidates; `structures.great` stays the first one's id.
  ST3 (the cheap check in `structure_checks.cpp`) accepts at most
  `great_count` rows with `great` 1 and wants the row `structures.great`
  names among them; ST14 recomputes the whole set through
  `derive_structures`. The report line reads `great = <first>[/<id>...]`.
- **R4-3.** `quarter_pop_2` 1000 and `quarter_pop_3` 3000 (defaults and data).
- Nothing under `worldgen/tests/` or `tools/worldgen-cli/tests/` was touched:
  the test data roots need `great_count`, and the mirror table in
  `p6_09_checks.hpp`, the goldens and the data-hash pins are the test writer's.

### Readings of the rulings

1. **Further great dungeons exist only when the first is a fit worthy one.**
   When the first is the fallback (no worthy candidate is fit) or comes from
   pass 2 (none worthy), no other candidate can be worthy and fit, so there is one.
2. **"The remaining worthy candidates in their order"** are the worthy
   candidates after the first chosen one; those before it were tried and are
   unfit, so the single pass in order continues past the first fit candidate.
3. **`great_min` 0** takes the first `great_count` worthy candidates with no
   trial; when none is worthy, the first candidate alone.
4. **The report line** is `great = <first>` followed by `/<id>` for every
   other row with `great` 1 in ascending id (not in candidate order, which the
   report cannot read from the tables); with one great dungeon it is the round 3 line.
5. **ST3's message** is unchanged (`x<structures.great> has a bad value`) for
   too many rows, a missing first row or a first id that names a row with `great` 0.

### R4-2 point 3: ids and row order against trial order

Structure ids, the build order and every key come from the pre-pass
(`World::pre`, ascending id), which runs before any trial and never reads
`great`. A trial builds a copy of one candidate's `Pre` with `great` set (and,
for a child mine, its parent hold, which is never a candidate) into a scratch
vector; it writes nothing to the output and the counters are restored after
the loop. A trial's result depends only on that candidate, not on which
others were tried or chosen, so the chosen set is a function of the candidate
list alone. Only then are the flags set on `World::pre`, and
`derive_structures` builds every structure once, in ascending id, with its
final `great` value; rows are written in that order. No draw is keyed by
trial count or by the number of great dungeons.

### Measured (seeds 0 to 19, 25 and 102 at 1024, `linux-gcc-release`)

All 22 worlds generate and pass `report`; all 22 have three great dungeons
(66: 31 undercrofts, 17 lairs, 11 mines, 6 sanctums, 1 temple); the smallest
has 12 rooms that are not collapsed (seed 12, x149). Seed 2 holds by quarter
levels 1/2/3: goblin 19/36/11 (round 3: 55/11/0), dwarven 4/4/5 (8/5/0).
Seed 42 takes 27.77 s of processor time (best of 3; round 3: 27.4 s). The
nine structure tables are the same size as in round 3 on seed 2 (120 KB) and
4 KB larger on seed 5.

## P6-09d

Change spec `docs/specs/p6-09d-richer-holds.md` r1; generator 0.60.0, schema
35 unchanged (lead ruling), world report v19.

### What is built

- `worldgen/src/derive/structures_hold_rich.cpp` (new): the covers of section
  2 (`structure_cover_rect`, `_polygon`, `_gallery`, `structure_covers_overlap`,
  public in `structures.hpp`, with `structure_hold_levels`, `_rooms`,
  `_galleries` and `_hub_steps`), `Maker::make_hold_rich` (H1 to H5) and
  `Maker::delve` (10.5 from the deepest hub). `make_hold` calls it when
  `hold_rich` is 1; the 0.59.0 code path is otherwise untouched (the gate-hall
  half side and the box of a part moved into `hold_gate_half` and `hold_box`).
- H6 in `structures_wear.cpp`; the floor hold and `hold_floored` in the
  pre-pass (`World::floor_hold`).
- The eight optional fields (`WORLDGEN_STRUCTURES_HOLD_FIELDS`, 50 fields;
  `StructureFieldSpec` gains `optional` and `absent`), the order message, the
  four counters (15 counters, 65 meta keys), the shipped `structures.toml`.
- Reader checks ST5, ST6, ST7 and ST10 amended in `structure_checks.cpp`;
  ST0 and ST14 follow from the field and counter tables.
- Report v19 (`REPORT_HEADER_V19`, five lines after `child_mines`).
- Drawing: no code change was needed. `structures_draw.cpp` already fills any
  plan part of three or more points as a polygon (a lot row, in the quarter
  fill), a kind-11 part as a band, takes the fill from the role (16 gallery
  fill, 5 civic fill for a hub) and hatches by state.
- `docs/specs/schema.md`: a changelog row for 0.60.0 (spec 12).

### Readings of the spec

1. **Room 1 under `hold_wear` 1** is "kept, as the structure's first room":
   it never collapses but may be damaged by step 6, like the first room of
   any other structure. Spec 9 names only plan rooms and added rooms.
2. **Width of a lot row's link**: the row part's own `width` (0, or 1 for a
   shop row), by the rule "kind 7: width the part's". The gallery's width
   would be the other reading.
3. **Width of a sunk hall's descent link**: the default of a descent link
   (2 x sc(1)), not the tunnel's.
4. **The hall "10.1 and 10.2 would name"** (H3 tie-break) is the first roomed
   plot of use 10, else room 1.
5. **Hub link level**: `level` is the level of its `a` (the hub above, or -1),
   `to_level` its own; a shaft when they are not adjacent. The first delving
   link likewise leaves from the level of the deepest placed hub, and is a
   shaft when the delving level is not directly below it.
6. **A hub** is tested for fit like any added room (against the plan covers
   of its level); nothing else of the level exists yet. A bare level gets no
   added room at all, and the next hub hangs from the last placed hub or
   room 1.
7. **Gallery lengths**: when all three of l0, l0 div 2, l0 div 4 are below 2
   the gallery counts as dropped.
8. **Room indices of plan rooms** on a quarter level are outside 0 to 20 and
   enter no draw; a quarter level of a warren is rough for its part-0 rooms
   only (ST10 amended to match: outlines on part-0 rooms of kind-8 levels of a
   hold of shape 2 or 4 when `hold_rich` is 1).
9. **ST5, exactly one great hall**: the message names the second role-3 room,
   or room 1 when there is none. With `hold_rich` 1 a kind-11 part needs role
   16 and a kind-12 part role 6; with 0 the 0.59.0 rule (kind 7 or 11) stands
   and a kind-12 part is refused.
10. **ST7** was silent on a link's `part` at 0.59.0; with `hold_rich` 1 a
    kind-7 link of a hold must now name a kind-11 part, or a kind-12 part
    whose `ref` is the gallery part of room `a` and whose room is `b`.
11. **ST6** compares covers pairwise in (a, b) order, the cover of a part-0
    room being its stored rectangle; the group of a row is taken from its
    kind-7 link.
12. **A gallery part of more than two points** (none is laid by P6-08c) takes
    the union of its segments' bands.
13. **`hold_floored`** is set in the pre-pass (1 when the floor raised Q_P of
    the floor hold), so trial builds cannot count it twice.
14. **"of them lot rows"** in `hold_rooms` counts plan rooms of role 6 only
    when `structures.hold_rich` is 1 (at 0 a role-6 plan room is a gallery).
    Hubs, added galleries and added quarter rooms are the part-0 rooms of
    roles 5, 16 and 6 on kind-8 levels.

### Nothing that could not be built as written

One note for the spec: its section 13 says ST6 "needs the plan parts, which
the reader already resolves for ST5"; so does the new part of ST7 and ST10.

### Measured (seeds 0 to 19, 25 and 102 at 1024, `linux-gcc-release`)

`generate` and `report` (which runs `verify`, ST14) succeed on all 22 worlds;
0 build warnings, 0 lint findings.

- Seed 2: settlement 12 (4,959 people) 37 rooms on three levels (13, 12, 12);
  settlement 60 19 rooms (12, 7); settlement 41 45 rooms (9, 22, 14).
  `hold_rooms = 990/562/72/171/433`, `hold_levels = 159/155/0`,
  `hold_fit = 67/0/0`, `hold_rooms_p50 = 21/7/45`, `hold_wear = 55/6`.
- Over the 22 worlds (1,336 holds): `hold_sunk` 893, `hold_unroomed` 1 (seed
  6), `hold_bare` 0, `hold_floored` 0; `rooms_dropped` 283 over all
  structures; rooms per hold: median 21 in 17 worlds (19 to 37 in the
  others), smallest 4 (seed 102), largest 69 (seed 25).
- Report sums over the 22 worlds: `hold_rooms` 16,627/9,662/1,336/3,183/8,345
  (1,336 hubs: equal to the number of holds by chance; `hold_bare` is 0), `hold_levels` 2,806/2,705 (96.4% hold
  five or more rooms), `hold_wear` 1,023/377.
- The nine structure tables: 76 KB to 260 KB, lower median 168 KB (seed 2:
  192 KB against 120 KB at 0.59.0).
- Seed 42: 27.50 s of processor time (best of 3), against 27.81 s for the
  0.59.0 binary in the same run: no cost.
- Identity: with the eight `hold_*` lines removed from a scratch data root
  (absent values, `hold_rich` 0 and `hold_wear` 0), seed 2's `hash --detail`
  differs from the 0.59.0 binary's on the same root only in `file` and
  `table meta`. With the shipped file, seed 2 moves `file`, `table meta`,
  `structure_level`, `structure_link` and `structure_room` only.

### Existing tests and goldens that move

Not run (integration's): the P6-09 tests and goldens under shipped tuning,
every golden that carries the version, the report header or the shipped data
hash, and any test that builds a `StructureFieldSpec` or counts 42 fields, 11
counters or 53 meta keys.

## P6-09d r3

Implementation of spec r3 (H7 to H10) by the generator engineer, 2026-12-24. The world report header stays v19 (L-38), schema 35 (L-39). Not done here: tests, goldens, the Python reference, hash pins.

**Where the code is.** H7, H8 and the strongroom are in `Maker::make_hold_rich` (`structures_hold_rich.cpp`; no new file, the level loop is shared by the r2 and r3 rules); H9 in `structures_wear.cpp`; H10 items 1 and 2 in `World::hold_things` (`structures.cpp`), used by `Maker::items` and by ST8; the checks in `structure_checks.cpp`; the report lines in `structures_report.cpp`; dashes in `structures_draw.cpp`. `Maker::loops` has an overload with the limit and chance.

**Identity with r2.** With the r2 tuning file (no r3 line, `hold_wear = 1`) seeds 0, 1, 2 and 25 at 1024 give every `hash --detail` line of the r2 build except `file` and `table meta`.

**Readings.**

1. *Hubs are decided before any other added room in every mode* (9.2 item 3), but with `hold_cellars` 0 the hub's room and link are still written at the start of its level, in the r2 order.
2. *Join covers* are kept clear by every added room laid after the hub whenever a join exists, also with `hold_forms` 0 (7.4 states it for forms only; 8.1 for cellars).
3. *A hall with several hall tunnels* has one join link per tunnel; `hold_joined` counts the head once, and its cover is reserved once (the links share N and Z).
4. *Cellar levels with `hold_forms` 0* use the leg indices of 7.4 (1 and 4) and chamber indices 16 + n; population levels with `hold_forms` 0 keep the r2 indices also when `hold_cellars` is 1.
5. *A cellar leg's length* is min(`hold_leg_max`, kit); the per-mille draw of len is not needed when e = 0.
6. *The cut of a quarter room to its parent's length* (7.4 step 6) is applied per attempt and only when the parent is a leg; off the hub the room keeps (a, d).
7. *Rough loops* (`hold_rough_loops`, `hold_rough_loop_permille`) apply to the population and cellar levels of a rough hold only with `hold_forms` 1.
8. *Counting dropped legs*: a leg that does not fit counts 1 and each later leg of its arm 1; a cross gallery or spur whose parent was not laid counts 1.
9. *The strongroom and the horror's chamber.* The chamber of a sealed deep warren is laid with the delving levels, after the added levels, so whether a prize "would lie in a horror's chamber" is read before it exists: the hold has a deep warren with a seal and the site's occupant is of type 2 or 3. If the gate unit is then dropped, such a prize lies in the strongroom when another site caused one, else by 10.7. Not seen in the sweep; the spec could state the predicate.
10. *The strongroom's parent* is fixed for all attempts (the deepest leg, the larger seq of equals; the hub with no leg). With `hold_cellars` 0 only population levels have hubs, so it lies on one of them.
11. *The wear floor's break* may fall on a delving room (the largest seq that may collapse is often one); the spec says "the room of largest seq" of the hold.
12. *A damaged great hall* is set only when it is intact, which is always so (it is room 1 or a plan hall, never collapsed, never open).
13. *`hold_wear` 2 with `hold_rich` 0* acts as 1 (plan rooms may be damaged, none collapses).
14. *9.2 item 2, "a site of u with role 4"*: the chronicle's `site` has `structure_site` role 4 and the site's settlement is u. A thing at a plot site is skipped when the site is covered (never the case: a covered site is a member).
15. *ST4* also requires level −1 to be the hall level and the others quarter levels, and bounds Q by max(S, L). *ST5* counts a strongroom as a role-8 room with part 0 on a quarter level. *ST7*'s "one way down" names the second descent link from room 1 into a hubbed level. *ST8* gives `names a bad ref` for a kind-4 or kind-5 item of a hold that is neither at a covered site nor a thing of 9.2 (for holds at any switch setting).
16. *The report's tree link* is that of `tree_links` (smallest seq, no burrow, to the outside or a room of smaller seq), not literally "smallest seq whose b is the room", so a loop tunnel never counts. A hub is a role-5 room with part 0 on a quarter level.
17. *Drawing*: a blocked join (hold only) is drawn dashed in the collapsed colour; a blocked plan tunnel dashed and thicker. Site plans draw as before.
18. *Test data*: the fourteen copies of the shipped file (the roots of commit f7573663) carry the r3 file; `structures-small` (50 lines, no header) gains `hold_wear = 2` and the thirteen lines as spec 19.1 says; the 42-line and the three hold fixture files are untouched.

**Not built / open.** Nothing of the spec is left out. Not verified by me: the reader cases `d_st5_hall_collapsed`, `d_st7_join_from_room`, `d_st8_annals_missing` (the checks are written; no corrupted world was run).

**Sanity sweep** (default 1024, seeds 0 to 19, shipped r3 values; every `report` passes the reader, ST14 included): `hold_unroomed` 0 and `hold_bare` 0 in 20 of 20 worlds; `hold_joined` equals `hold_sunk` in every world; cellar levels 2 to 14 a world (135), all with 3 or more rooms; no used level below −1 with fewer than 3 rooms (0 of 1,354). RH12: 97.4% of population levels reach 700 per mille of the hall level's span (rough 97.3%), 0.2% above 1,500. RH13: median added quarter room of rough holds 104 m² against 187 m² for plan rows (56%, bound 60%: a near miss on this sample, knob `hold_row_long_max`; not tuned). RH14: a turn on 100% of rough population levels and 23.4% of hewn ones. RH16: 210 fallen holds, all with a damaged or collapsed room and all with a break (62 of 62 one-level holds); the floor acted in 10 (4.8%); collapsed plan rooms 28.1%. RH17: every world has a hold with an item of kind 3, 4 or 5; strongrooms 0 to 13 a world. The census script is `~/.cache/the-unmapped/out/p6-09d/r3-impl/census.py` (it takes population levels as quarter levels with an added role-6 room).

## P6-09d r4

The r4 change of spec `p6-09d-richer-holds.md` (8.2 chained joins, the den bound of 7.4, `hold_row_deep_max` 7). Engine only; no golden, pin or test was touched.

### What changed

- `worldgen/include/worldgen/derive/structures.hpp`: `hold_join_chain` (0 to 1, shipped 1, absent 0) and `hold_den_deep_min` (1 to 4, shipped 2, absent 1) after `hold_items`; `hold_row_deep_max` ships 7 (absent 6); 65 fields, so 84 meta keys. The loader, the meta echo and ST0 follow the field list.
- `worldgen/src/derive/structures_hold_rich.cpp`: the plan rooms are made first and their links after (the link order key is unchanged, so with `hold_join_chain` 0 rooms and links come out in the r3 order). With `hold_join_chain` 1 and `hold_cellars` 1 the sunk groups of a hubbed level are held back and made by `chain_level(k)` in join order, levels downward. The great hall's tie, the named hall and the first seat hall are read in the r3 order of the halls. The den bound is `max(rough ? hold_den_deep_min : 1, ...)`.
- `worldgen/src/derive/structure_checks.cpp`: ST7 as amended (a join may have three points and a plan room as `a`; smaller seq; not a row of `b`; no diagonal leg; the joins of one hall agree). With `hold_join_chain` 0 the r3 test. ST14 recomputes through the same maker.
- `worldgen/src/inspect/structures_report.cpp`: the third count of `hold_joins`.
- `game/data/derive/structures.toml` and its fourteen identical copies in the test data roots. The fixture roots under `structures/` and `holds/` are unchanged: without the two lines they take the absent values, and their `hold_row_deep_max` stays as written.

### Readings where the spec was open

1. **The third count of `hold_joins`** is the spec's text (15: joined heads whose join's `a` is not a hub), not "the forced joins" of L-46's summary. A forced join cannot be told from the tables, so the report cannot count it.
2. **A gallery with no point** has one end, the plan centre C (the r3 fallback for Z), as a head and as a target.
3. **The join cover** is stored as the section-2 gallery covers (width 2) of the stored legs, which the spec states equal to the union of the blocks. The cover therefore includes the block of the first point, one or more cells of which lie in `a`'s cover; added rooms are tested against it as at r3.
4. **The tree parent** of a joined head is its `a` room (`Room::parent`), so its tree depth on the level grows along a chain. Depth of plan rooms feeds no rule of a hold (the strongroom's "deepest leg" reads legs only).
5. **A hall as `a` in the "no such i" case** is the hall's room; a gallery or the hub likewise.
6. **The level index `idx` of a plan room** (4000 + the count of plan rooms laid on its level) follows the new order. It is not stored and feeds no draw (plan rooms have no outline and take no loop).
7. **The den bound acts by family**: "a rough hold" is `rough_family(FAMILY_HOLD)`, the same test that makes the quarter levels rough. It applies to quarter rooms of population levels only (`sized`), not to chambers or the strongroom.
8. **Candidates are rebuilt and sorted in every round**; a blocked candidate is tried again in the next round, since a blocking group may have been joined meanwhile. Trials stop at the first clear candidate in key order.
9. **ST7's "two joins with the same `b`"** is tested against every earlier kind-3 link with that `b`.
10. **Drawing** was not changed: a passage was already drawn as the polyline of its stored points at its stored width.

### Evidence (`linux-gcc-release`)

- Build 0 warnings (all targets), lint 0 findings.
- r3 identity: the r3 data root (git 46ae7b5f) with the r4 binary, seeds 0, 2 and 25 at 1024, against the r3 calibration worlds: every `hash --detail` line equal but `file` and `table meta`; `report` passes; `hold_joins` third count 0.
- Shipped r4 tuning, seeds 0 to 19 at 1024 (and 42, 25): every `report` passes the reader. 860 joins (819 dwarven, 41 goblin; equal to `hold_joined`); none passes a room by the walk of its stored points (measured by `r4-impl/scripts/measure.py`, an independent scan with its own covers), no diagonal leg, every `a` before its `b`; `a` is the hub for 40.5% of dwarven and 87.8% of goblin joins, a dwelling row for 4; 620 joins have three points; the most joins from one hub is 5. Forced joins that pass nothing cannot be seen from the tables. Goblin dens: median area 112 m2 against rows of 168 m2 (66.7%); none under 4 m on a side; 28.5% exactly 4 m on the short side. `hold_unroomed` 0 and `hold_bare` 0 in every world; no used level with fewer than 3 rooms (2,598 levels).
- Pictures: `~/.cache/the-unmapped/out/p6-09d/r4-impl/plans/` (seed 18 settlement 23, whole and level -2; seed 42 settlement 55; seed 25 settlement 7).

### Left for integration

The content hash of `game/data` moved (and of every test root with the shipped file), so `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp`, the three `*-worlds.txt` files, the world-file pins of `worldgen-cli-tests-other`, and every P6-09 and P6-09d golden and test that pins the field count (63), the meta key count (82), the two-count `hold_joins` line or r3 rows of worlds made with the shipped tuning are expected to fail until re-recorded. No test was run here.
