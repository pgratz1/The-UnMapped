# P6-09a named monsters: determinism audit

Determinism auditor, 2026-12-24. Branch `p6/09a-named-monsters` at 10b22d8c. Change audited: `git diff 5b16d58c..10b22d8c -- worldgen/src worldgen/include tools/worldgen-cli/src game/data` (39 files; generator 0.61.0, schema 36). Spec `docs/specs/p6-09a-named-monsters.md` sections 3 to 11, 13, 14, 17 and 18; rulings `p6-09a-lead-rulings.md`; `p6-09a-impl-notes.md`.

## Verdict

**Pass with advisories.** No blocking finding. Nothing in the diff can give different world bytes or report text on another compiler or platform, and the rules of P3-04 6.9 are kept. This audit read code only: nothing was built or run except the lint (see "Not checked").

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 27 snippet files, 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 356 C++ files and 18 CMake files scanned, 0 findings. The scan covers the new file `worldgen/src/history/monsters_myth.cpp` (rules `history-sequential-rng`, `history-live-iteration`, `history-held-reference`, `history-member-held-reference`, `history-local-chance`).
- No lint rule was added: the stage shows no new pattern that a rule would catch.

## Blocking findings

None.

## What was checked, and the result

**Draws.** One new draw, `hist.monsters.roam` (stream 185, registered last in `core/streams.hpp`, so no earlier stream key moves): `monsters_myth.cpp:212`, key (monster id, 0, 0) with the step's year. It is made only after the target list is known to be non-empty (`:208`), and the list is built in ascending region id (`:199`), so neither the number of draws nor the choice depends on any container order. The key is used once per monster and year: the only writer of kind 51 is `MonstersSubsystem::hunts` (`monsters.cpp:1719`), which returns after the driving off, and `hunts` is called once per monster per year (`monsters.cpp:1324`). The lair name of a move is drawn with the new site id, as for an overrun's lair. The floor, the wasting, lair ground, prey and the give-way rule draw nothing. No existing draw changed its stream, key or position: in `hunts` both draws are made before the new `maimed` test (`monsters.cpp:1695` to `1699`), and `wild_appearance` keeps its loop and key.

**Integer math.** No `float`, `double`, `<cmath>` or `<random>` in the diff. Products go through `checked_mul` and `checked_add` in `int64` (`monsters.cpp:541`, `monsters_myth.cpp:280`, `:313`). The roam weights are capped at 10^6 each and summed by `history::weighted` with `checked_add` and a 128-bit comparison (`draw.cpp:38` to `62`), so the result is exact whatever the sum (the spec's "below 10^9" is not needed for correctness; see A6). Narrowing: cell indices to `uint32` are at most 2048 x 2048; `near_lake_` stores -1, 0 or 1 in `int8`; the biome layer value indexes a 256-entry table (`monsters_myth.cpp:79`, `:130`); `set_stage_meta_text` rejects bytes outside 0x20 to 0x7E with a test that gives the same answer for signed and unsigned `char` (`writer.cpp:1921`). No shift of a signed value, no `size_t` stored.

**Ordering.** Every loop whose order reaches the database runs over ascending ids or row-major cells: `prepare_shore` (row-major), `lair_cell` (the region's land cells row-major, strict comparisons so ties keep the smaller y then x; `monsters_myth.cpp:126` to `152`), `roam` targets (region id), `floor_appearance` (kinds by a stable sort on `floor_rank` over ascending index, regions ascending with a strict `>`; `:321` to `:336`), `apply_wastings` (insertion order, and the sum is order-free), `lay_wasting` (replace in place). `number_monster_kinds` is a `std::stable_sort` on `id_rank` alone over the loader's canonical order (`monsters.cpp:379`), so equal ranks keep the canonical order on every standard library. `taken_cells` sorts plain integers. No `std::unordered_*`, no pointer comparison, no time, locale or thread dependence. The give-way rule reads the `monster` and `site` rows by id into per-kind region flags (`creatures_anchor.cpp:177` to `207`); the count `kin_removed` is a sum over instances.

**P3-04 6.9.** `roam` collects its targets before changing anything, copies the monster's fields (`root`, `lair`) before `sites_.push_back`, holds no `Site&` across the push, and fetches the monster again after `end_site` (`monsters_myth.cpp:214` to `249`). The caller in `hunts` holds a `Monster&`, which a push to `sites_` does not invalidate. The loop of `monsters_year` runs over monster ids, not over `sites_`. `floor_appearance` calls `create` outside any loop over the live lists (it returns straight after). No founding, no `open_relation` or `close_relation`; `tension()` is untouched. Lair counts stay consistent: `++lair_count_` for the new region, `end_site` decrements the old one and its shunned count.

**Kind ids (L-A5).** No code in `worldgen/src` assumes ids 1 to 6 wild or 7 to 9 deep: every reader takes a kind's nature from `monster_kind.wake` (`sites.cpp:392`, `sites_prizes.cpp:172`, `hooks_templates.cpp:417`, `digest.cpp:3595`, `event_catalogue.cpp:3149`) and no kind key is hard-coded outside data. There is no fixed-size array indexed by monster kind. Inside the history engine the kind index is the position in `kinds_`, which after `number_monster_kinds` equals id - 1 for any data set; figures and the pantheon take the same list through `sites_->kinds()` (`figures.cpp:251`, `pantheon.cpp:248`), the pantheon by key. Section 6.1's numbering is stable for any data set: all ranks 0 gives the canonical order of 0.60.0. The Python references were not read.

**Loops over monster kinds outside the subsystem (L-A4).** The engineer's table in `p6-09a-impl-notes.md` section 5 is complete as far as my search goes (`monster_kinds`, `kinds()`, `lair_site`, `wake` across `worldgen/src`). All are ordered: the den tenant of `sites_prizes.cpp:484` counts in a `std::map` keyed by kind id; the pantheon's weighted draw runs over the god's list in kind order.

**The 0.60.0 path with the new fields absent (control I-2).** Each switch was traced; none has a default that differs from its absent value (`MonsterKindDef` and `MonstersTuning` defaults equal the schema's defaults in `kinds_history.cpp:1517` to `1527` and `:1626` to `:1628`):

- `habitat_allows` with `habitat_min` 0 is `h >= 1`, the former `h > 0`; the shore term is added only for `shore_weight > 0`.
- `lair_cell` with `lair_ground` 0 calls `wild_cell(ctx, region, false)` unchanged.
- `raid_target` tests `prey_shore` first; `near_lake` is never called otherwise.
- `hunts`: `maimed` is false without `hero_only`, and both branches reduce to the old conditions.
- `roam` returns at once for `roams` 0; `apply_wastings` returns while no wasting was laid, and leaves `growth_` alone where the loss is 0 (reading E-5).
- `floor_appearance` returns before any work for `floor_after_permille` 0 or no floor kind; the T4 and Q4 call order of `rise` and `wild_appearance` is the old one.
- The values `floor`, `curse` and `maimed` are passed as 0 and left out of `event_value` by `value_omitted_when_zero` (`engine.cpp:238`); the view fills missing rows with 0 (`event_catalogue.cpp:1484`, `:1504`).
- `prepare_ground` asks for the biome layer only when a kind has `lair_ground` `biome`, so hand-made inputs without it still run.
- The prior defaults `prey_shore_cells` 4 and `curse_max_permille` 150 are not "off" values but act only behind a kind's `prey` or `curse_permille`.

**Reader checks against the writer.** N1 to N6 and N8 accept everything `roam`, `create` and `raid` can write: a move's cause list is exactly the driving off of the same year and monster; the new lair's `origin_event` is the 149 naming it as `lair`; the old lair ends in the new one's origin year with code 10 and the 149 as `ending_event`; `lair_site` is the lair of the largest id. The new block N5/N6 indexes by `s.monster` and by site id only after the earlier checks have bounded both (`event_catalogue.cpp:3031`). N7 is looser than the spec by ruling L-A25 (A3). CP11 and the generator agree: the generator compares the region of the candidate's cell (`creatures_anchor.cpp:205`) and a place's `region` column is that same layer value (`:811`); CP7 recomputes the places with the stored kin text. Readers of `site.ending`: none tests a range that excludes 10; `structures.cpp:1338` reads a bit mask in which bit 10 is clear, so a left eyrie is not a fallen site; the report's `ENDING` table has ten words and is read through the range-checked `word()`.

**Content hash (L-A3).** Confirmed: the loader adds the default of every absent optional field to the record before hashing (`content.cpp:345`), so every data root's hash moves at 0.61.0, fixture roots included. This is consistent on every platform; the pins move as the implementation notes say.

**Report text (history v24, world v21).** Built from `db::format_i64`, `num()` and string joins only; no stream formatting, locale or float. `monsters_new_kinds` is read from the meta key in stored order; the `; lairs` and `; maimed` texts appear only for a lair of ending 10 or a `maimed` value of 1, so a kinds-off world prints the v23 body. The browser's `GROUPS` table is searched by key, so the row inserted mid-table moves nothing.

**L-A27: is there a path that loads content without `check_history_data`?** `check_history_data` has one caller, `chronology_stage` (`stages/chronology.cpp:277`).

- Every world that `worldgen-cli generate` writes with a history or creatures has passed it: `history` and `creatures` refuse to run unless their earlier stages ran in the same run, and there is no entry that resumes a pipeline at a later stage. `--until none` and a stop at a geography stage skip the check, but then no monster or creature code runs.
- Library callers can skip it: `stages::history_stage(content, inputs)`, a `MonstersSubsystem` built from content, `derive::derive_creatures` and `history_inputs_from_world` (no caller in `worldgen/src`; test and replay code). On such a path the two cross-kind halves behave differently. An unknown `kin` key is not silent: `creature_kin_from` finds no row and `derive_creatures` stops with `creatures: input precondition`. An unknown `lair_biomes` key **is** silent: `prepare_ground` (`monsters_myth.cpp:80` to `86`) marks only the biomes it finds, the candidate set is empty and the lair falls back to the wild cell. That is deterministic and cannot happen through the CLI, so it is advisory (A1).

## Advisories

- **A1 (L-A27).** `worldgen/src/history/monsters_myth.cpp:80`: `prepare_ground` ignores a `lair_biomes` key that is not in the world's `biome` rows. Suggested: fail with `history: monsters: lair_biomes '<key>' is not a biome` when a key matches no row, so that a caller that skipped `check_history_data` cannot get a quiet fallback.
- **A2.** `worldgen/src/history/digest_tables.cpp:889`: the meta key `monsters.new_kinds` feeds the history report (cross-platform text) but no reader checks it. A malformed text reads as "none", and ids that are out of range, repeated or not ascending are printed as given. Suggested: in the digest reader, require ascending ids within 1 to the number of `monster_kind` rows, and a corrupt-meta error otherwise.
- **A3.** `worldgen/src/history/event_catalogue.cpp:3284`: N7 accepts a stored row of 0 for `floor`, `curse` and `maimed` (L-A25), so the writer's rule "stored only where it applies" is not enforced by a reader, and two files with different bytes read alike. The digest reader sees the raw rows and could refuse a stored 0 there. Safe as built, since the engine never writes one.
- **A4.** `worldgen/src/history/monsters_myth.cpp:212`: the roam key (monster, 0, 0, year) is unique only because `hunts` is the one writer of kind 51 and runs once per monster per year. A later second path to a driving off (a champion's or an order's) would reuse the key in the same year. Suggested: a comment at `roam` naming this condition, or a per-monster `roamed_year` guard.
- **A5.** `worldgen/src/history/monsters_myth.cpp:100`: `taken_cells` is a second copy of the "taken" set inside `wild_cell` (`monsters.cpp:1777`), with a different loop over settlements. They agree today; a change to one (a new site kind that does not take its cell, say) would make an `any` lair and a `high` lair disagree. Suggested: `wild_cell` calls `taken_cells`.
- **A6.** Spec section 18 states that the roam weight sum is below 10^9. The code does not need it (checked `int64` sum, 128-bit comparison) and nothing bounds the number of targets at 10^3, so the sentence should say "the sum is checked" in the as-built revision.
- **A7.** `worldgen/src/derive/creatures.cpp:250`: `creature_kin_from` accepts a kin text that names one creature twice; the data check `creatures_kin` refuses it, but the reader (CP0) does not. Harmless (the flags are a union), noted for the reader's completeness.

## Not checked

- No build and no test on any preset; MSVC `/W4` and Clang warnings were judged by reading only (GCC release built clean per the implementation notes). MSVC is proven only by CI scope `stage`.
- `world-hashes.sh local` and `compare` across presets, and the control gates I-1 to I-3, are validation's; I traced the control by reading.
- The Python references, the tests, the goldens and the viewer (`gdext/`) were not read. L-A5 for the references is open on my side.
- `tools/worldgen-cli/src` does not exist in this tree; the CLI sources have no change in the audited range.
- The timeline's lair-by-year read and the section 15 library texts (viewer engineer's task) were not audited.
- Calibration is still changing values in `game/data`; this audit covers the code and the fields, not the final numbers. A value change cannot affect determinism, only the hash pins.
- Template wording (reading E-1) and whether `template_problem` accepts the three-word choices were not checked; a refused template fails at load on every platform alike.
