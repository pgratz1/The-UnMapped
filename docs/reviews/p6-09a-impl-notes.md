# P6-09a named monsters: implementation notes

Generator engineer, 2026-12-24. Branch `p6/09a-named-monsters`, spec `docs/specs/p6-09a-named-monsters.md`, lead rulings `docs/reviews/p6-09a-lead-rulings.md`. Generator 0.61.0, schema 36 (no DDL), history report v24, world report v21, 185 streams, 149 event kinds.

## 1. What was built

| Spec | Where |
| --- | --- |
| 4.1, 4.3 fields and checks | `worldgen/src/data/kinds_history.cpp`, `kinds_creatures.cpp`, `worldgen/src/history/data_checks.cpp` |
| 6.1 kind ids | `number_monster_kinds` in `worldgen/src/history/monsters.cpp` |
| 6.2 to 6.4, 6.6 to 6.8 | new file `worldgen/src/history/monsters_myth.cpp`; call sites in `monsters.cpp` |
| 6.5 hero only | `MonstersSubsystem::hunts` in `monsters.cpp` |
| 8, 9 catalogue, templates, stream 185 | `event_catalogue.cpp`, `core/streams.hpp`, `history/report.toml` of every data root |
| 4.2 the four kinds, shipped tuning | `game/data/monsters/{griffin,hag,hydra,lake_serpent}.toml`, `game/data/history/monsters.toml`, `game/data/derive/creatures.toml` |
| 14 give way, CP0, CP11 | `worldgen/src/derive/creatures_anchor.cpp`, `creatures.cpp`, `creature_checks.cpp` |
| 12 reports | `worldgen/src/inspect/history_report.cpp`, `worldgen/src/history/digest.cpp`, `creatures_report.cpp`, `report.cpp` |
| 11 N1 to N8 | `monster_tables_problem` in `event_catalogue.cpp` |
| 10 schema 36 | `db/schema.hpp`, `docs/specs/schema.md` |

New public API: `number_monster_kinds`, `MonstersSubsystem::new_kind_ids`, `META_MONSTERS_NEW_KINDS`, `value_untold_when_zero`, `HistoryInputs::biome_layer`, `CreatureKin`, `creature_kin_from`, `creatures_kin_text`, `derive_creatures(input, tuning, kin)` (third argument defaulted), `CreaturesOutput::kin_removed`, `CreaturesMeta::kin` and `kin_removed`, `WorldWriter::set_stage_meta_text`, `StageContext::set_meta_text`, `HistoryResult::monster_new_kinds`, `HistoryTables::monster_new_kinds`, `HistoryDigest::myth_stats`, `HISTORY_REPORT_HEADER_V24`, `REPORT_HEADER_V21`.

## 2. Gates

- Control, run after every rule commit by one script (`~/.cache/the-unmapped/out/p6-09a/impl/ctl.sh`): I-2 (kinds-off copy of `game/data`, the five identity worlds: every `hash --detail` line but `file`, `schema`, `table meta` and the three catalogue tables equal to `p6-09a-identity.txt`; both history reports equal to the 0.60.0 reports but for the header, `generator_version` and the six new statistics lines) and I-3 (fixture roots `geo-small` seed 1 and `ferry` seed 251 at 512 against worlds made by the 0.60.0 binary from the 0.60.0 roots): pass at every commit. I-1 (shipped data, the geography, chronology and static lines of the golden): pass on the final build.
- `linux-gcc-release` target `worldgen-cli`: builds, 0 warnings. Determinism lint: 0 findings.
- Ten default 1024 worlds, seeds 0 to 9: all generate and pass `report` and `report --history` at both levels. Worlds with the kind (monster rows): griffin 4 (5), hag 3 (3), hydra 6 (6), lake serpent 0 (0). The floor acted in 3 worlds (a hydra each time); wastings in 3 worlds; no `monster_moved` and no maimed hydra in the ten; `kin_removed` 1 in one world.
- Since the ten worlds showed no move, no maiming and no lake serpent, each path was run once on a probe copy of the data with raised `wake_rate` and griffin `might` (not shipped): lake serpents appear and raid, a hydra is maimed, griffins move (kind 149, `; lairs 2`, `moved on`), `kin_removed` up to 10; every reader accepts those worlds.

## 3. Readings of the spec

- **E-1** (8.2). The spec's two-word choice `{maimed?|; its wounds ...}` would print the clause for 0, since a two-word choice gives the first word only for 1. The templates use three words (0, 1, many); likewise `curse`.
- **E-2** (4.1). Check 4 names its fields in the order of the 4.1 table; `hero_only` is not among them (L-A12). The new checks are registered directly after `monster_deep_biomes`.
- **E-3** (4.1, 4.3). The halves of `monster_lair_biomes` and `creatures_kin` that need another kind (a biome key, a creature or monster key) run in `history::check_history_data`, where the content set is at hand.
- **E-4** (0, 16). The kinds-off root must also drop `kin`: `creatures_kin` refuses a pair whose monster kind is gone. The control script does so.
- **E-5** (6.7). `max(500, g - W)` is applied only where W(r) > 0, so a world without wastings keeps g(r) as at 0.60.0 even where g was already below 500.
- **E-6** (6.3). Lair ground applies to `create` (appearance, rising, the floor) and to a move of 6.6. A sent monster (`prepare_sent`) and a lair on a ruin or an overrun settlement keep their as-built cells.
- **E-7** (6.8). "The step's ordinary creations" are a rising and a wild appearance; a deep waking or a sent monster in the same step does not hold the floor back. E is `params.span`; in a quiet step the year is the step's first year.
- **E-8** (8.2). The fixture roots' `history/report.toml` gained the same three template changes as the shipped file (a template is required per catalogue kind); they keep nine kinds (L-A6).
- **E-9** (8.1, 12). The three values are stored only when non-zero, and the history report's value list `{... key=value}` leaves them out when 0 (`value_untold_when_zero`); `landing` and `gate` print as before. Without this the control's reports differ on every appearance, raid and driving off.
- **E-10** (11 N7). The view hands `monster_tables_problem` the values with missing rows filled in as 0, so the check cannot tell a stored 0 from an absent row. N7 reads: `floor` and `maimed` 0 or 1, `curse` 0 to 1000; message `value <key> <v> outside 0 to <top>`. N8 counts values of 1.
- **E-11** (11 N6). An earlier lair of a monster must be ended; with ending 3 or 10 it ends in the next lair's origin year, with any other ending not after it.
- **E-12** (11 N2). A lair opened by a 149 must be that event's `lair` (not its `former`).
- **E-13** (12). `; lairs <n>` is printed only for a monster with a lair of ending 10 (n counts all its lairs). Read literally ("more than one lair"), every monster that overran a settlement gains the text and the 0.60.0 reports of the identity worlds no longer match (seen: 5 of 5 worlds). `; maimed <n>` is appended at the end of the line, after the hoard.
- **E-14** (12, L-A13). The report reads only the world file, and `monster_kind` does not store the new fields, so "which kinds are new" cannot be derived at report time without a hard-coded key. The history stage writes a third meta key, `monsters.new_kinds` (the kind ids joined by `,`, empty when none), and the statistic counts over it. This departs from spec 10 ("No other key"); it is recorded in `schema.md`.
- **E-15** (12). World report: no build ever emitted v20 (P6-09d shipped v19); the header goes from v19 to v21 as the spec names it.
- **E-16** (14). `kin_removed` counts the anchor instances with at least one candidate removed by the rule ("and which got no place of that kind" always holds, since the removal is in every pass). The region compared is the layer value at the candidate's cell; CP11 compares `creature_place.region`.
- **E-17** (10). A world file without `creatures.kin` or `creatures.kin_removed` reads as an empty list and 0 (the stage always writes both). `creatures.kin` needed a text setter for stage meta keys (printable ASCII, at most 4096 bytes).
- **E-18** (6.6). The roam draw's weight is `min(H_k(r), 1000000)`; targets need 1 to `roams` borders from the old lair, no lair, not an islet, and the habitat test of 6.2. The new lair's name is drawn as any lair's (`lair_name` with the new site id).

## 4. L-A3: the content hash and absent optional fields

Yes. `content_hash` is computed over the validated content set, and the loader adds the default of every absent optional field to the record (`worldgen/src/data/content.cpp`, the `default_value` branch). So the hash of every data root moves at 0.61.0 even where no file changed, and the three `*-worlds.txt` files, `p3-01-data.txt` and the pinned hashes move with it. (The fixture roots' `report.toml` also changed, E-8.)

## 5. L-A4: loops over the monster kinds outside `monsters*.cpp`

| Place | What it does | New kinds |
| --- | --- | --- |
| `pantheon.cpp` `sendable_kinds` (and `prepare`, by key) | a sent monster's kind, from the god's `monsters` list in the data | none unless a god's file lists one (none does) |
| `figures.cpp` `prepare` | might and `slayer_epithet` per kind, by index | all four (a slayer's epithet) |
| `derive/sites.cpp` `Facts::horror`, `sites_prizes.cpp` `wake_` | wake per kind id | all four read as wild (wake 1) |
| `sites_prizes.cpp` den tenant (T3) | the kind with most monsters laired in the region, wake 1 or 2 | any of the four |
| `sites_prizes.cpp` lure of a lost relic | the living monster with the nearest lair | any of the four |
| `derive/structures.cpp` diggers | kinds whose data set `digs` | none (no new kind digs) |
| `derive/marks.cpp`, `hooks_templates.cpp` | kind row by id for might and names | all four |
| `derive/creatures.cpp` `creature_kin_from` | kin keys to ids | the four of the kin list |
| readers (`event_catalogue.cpp`, `digest.cpp`, `structure_checks.cpp`) | row checks by id and `wake` | no choice made |

## 6. L-A5: hard-coded kind ids

None found in `worldgen/src` or `tools/worldgen-cli`: every reader takes a kind's nature from `monster_kind.wake` or its key, and the pantheon resolves a god's monsters by key. With the shipped data the nine old kinds keep ids 1 to 9 (`id_rank` 0) and the four new ones are 10 to 13. The Python references were not examined (not this role's files).

## 7. Not done

- Section 15 (viewer, markers, browser text): only kind 149's browser group (`monsters`) is set. The "former lair of" hover text, the monster block's list of lairs and the headless checks are the viewer engineer's.
- Tests, goldens, Python references: untouched; existing tests that pin versions, headers, stream or kind counts, content hashes or shipped worlds fail at 0.61.0 by design. No test target was built or run.
- Calibration: the spec's values ship as written. In the ten worlds no lake serpent appears and no griffin moves.
- Other presets, MSVC, CI, `world-hashes.sh`.
- The derive readers named in spec 11 (`site_checks.cpp`, `SiteIndex`, `MarkerIndex`, the structures pre-pass) needed no change: none tests the range of `site.ending`; the timeline already resolves a monster's lair by year.
- The proposals entry for schema 36 (the lead's).

## 8. For the auditor

- `near_lake_` is a `mutable` cache filled on demand in settlement-id order of the queries; its content depends only on the settlement's cell.
- `roam` copies the monster's fields before `sites_.push_back` and re-fetches the monster after `end_site` (lint rule `history-member-held-reference` passes).
- `lair_cell` scans a region's land cells row-major and keeps the earlier cell on ties.
- `apply_wastings` sums in the order laid; `lay_wasting` replaces in place.
- `floor_appearance` makes no draw; its kind order is a stable sort by `floor_rank` over ascending ids.

## 9. Report refusals (L-A28, L-A31, L-A32, L-A35; 2026-12-25)

### 9.1 `site_plan: p<N> part <M> is malformed`: the writer (plans), an older defect

- **What the reader refused.** A bridge part (kind 6) whose use is 7 (arc; seeds 111, 19, and 4 at 2048) or 5 (lane; seed 71). PL3 (`plan_use_valid`) allows a bridge the uses 1 to 4 and 8, as P6-08 9.3 ("Lanes skip this section: they are dry by construction") and P6-08c 10.3 ("Arcs ... have no bridge (they are dry)") state. The reader is right.
- **Root cause.** The stage tests a lane's or an arc's samples for water on one polyline and stores another. An arc run is tested at the samples p..q of the whole arc, and the stored piece starts at sample p, a point inside a chord; a joined lane's closing piece (p, end) ends on a sample of the tested step (p, e). A reader samples the stored piece, and the samples of the shorter segment round onto other metres (integration reading R-2 of P6-08c already met this for the raster marks). One of those metres can be river. The last step of the stage, "bridges from the final street pieces" (P6-08b 5.1), then gave such a street a bridge with the street's use, 5 or 7. Example, seed 111, plan 153: arc piece (−13, −13), (−7, −17), (−1, −13), bridge (−3, −14) to (−1, −13).
- **Not new in 0.61.0.** No rule of P6-09a is involved: the plans code is unchanged since 0.60.0 and nothing in it reads a monster. It needs a town of a kit with arcs or lanes on a narrow river channel, about one plan in 15,000. The base sweep at 0.60.0 happened to hold none in 200 worlds; the new histories place towns elsewhere.
- **Fix** (`plans_character.cpp` `arcs`, `plans_parts.cpp` `lanes` and the assembly). An arc piece with a river sample among the samples of the stored piece is not laid. A lane whose closing piece (p, end) has a river sample ends at its last point p and has not joined: a warren keeps it as a blind lane, any other kit counts it in `lanes_blind`, both as P6-08 9.4 already has them. The assembly stops with `plans: a bridge on a dry street in plan <N>` if a bridge of another use is ever formed, so `generate` cannot write a world that `report` refuses. Both tests are on river only, not on built ground or plots, so that a plan the reader accepted before keeps every byte.
- **For the as-built spec.** P6-08 9.4 and P6-08c 10.3: "dry" is tested on the stored piece's own samples for river, with the two outcomes above. The Python references of the plans (`p6_08*`) do not hold this rule and will differ on such a plan (none in a pinned world is known).

### 9.2 `land_mark: artifact a6 has 1 marks of kind 8`: the reader (marks)

- **Root cause.** P6-05 audit advisory A2, which said "cannot arise with today's catalogue; fix if it changes". L5 names a stored relic mark (M15) by the first open lost holding of its event on its cell. In seed 104 a troll died of age holding three artifacts, so one event left three holdings lost on one cell (a6, a9, a16); only a16 is evil, and M15 marks only evil artifacts. The writer wrote the one mark for a16; the reader named the row a6, and so counted one mark for a6 and none for a16. A hoard of several artifacts lost in one event was rare before; monsters that move and die of age make it less so.
- **Fix** (`mark_checks.cpp` `identify`). The reader names the artifact with M15's own conditions (P6-05 4.2 row M15: evil, state 4, open, inside the map), and the nth stored row of one event, kind and cell names the nth such artifact, in holding order, which is the key order of P6-05 5. The writer and every stored byte are unchanged; the kept world of seed 104 now passes.

### 9.3 Audit A1 (L-A35)

The check at data load exists since the first build (`data_checks.cpp`, `monster_lair_biomes`, P6-09a 4.1 check 2: `lair_biomes[i] '<key>' is not a biome`). The open path was a library caller that skips `check_history_data`. `prepare_ground` now stops with `history: monsters: monsters/<kind>.toml: lair_biomes '<key>' is not a biome` when a key names no row of the world's `biome` table.

### 9.4 L-A31: the ysgarth (stated cause, no fix)

No rule takes its place. A deep kind is chosen in `deep_wake_at` by one weighted draw over the deep kinds with room (`wake_rate` 500, 350, 150), keyed by the mine's site id; the new kinds are not deep kinds and are not in that draw, and `max_alive` did not bind. Two things moved:

- **Fewer wakings.** 109 against 129 in the same 198 worlds; worlds with any waking 88 against 105; mines opened 597 against 646. Of the 32 worlds that lost their ysgarth, 23 have no deep waking at all now and 9 have another deep kind; 19 other worlds gained one. Seeds 25, 37 and 49 read side by side: each had one waking at 0.60.0 (years 5262, 5808, 4527) and has none at 0.61.0, with the same or more mines. The waking draw is keyed by the site id and the year, and every new lair takes a site id, so every such draw is drawn again.
- **The share.** The ysgarth's expected share is 35%: 45 rows of 129 at base, where it had 50; 38 of 109 now, where it has 34. Both are within one standard deviation (about 5). The bound of 38 worlds was set from a base that stood above its expectation.

So G-8 measures a re-draw of all wakings and about 15% fewer of them, not a crowding out. Why mines and wakings are fewer (the raids on holds, by F6's guess) is not traced further.

### 9.5 L-A32: seeds 9 and 12 at 512 (stated cause, no fault)

"No candidate region" by the world's living cap. `caps_allow` (P5-02 6.3) needs fewer living monsters than `living_permille` × regions div 1000 = 200 × 13 div 1000 = 2 (seed 9; 11 regions and 2 for seed 12). Both worlds hold two living monsters from before year 4800 = 6000 × 800 div 1000 to the end (seed 9: a dragon of 2427 and the undead of 4212; seed 12: a dragon of year 14 and the undead of 2360), so 6.8 step 3 applies in every step: nothing, and the test is made again. At 1024 every one of the 200 worlds holds a new kind.

### 9.6 Verification (`~/.cache/the-unmapped/out/p6-09a/fix/verify.sh`, `verify.log`)

- Build and lint clean (0 findings); control gate I-1, I-2, I-3 `CONTROL PASS`.
- 200 worlds at 1024 (`calib/fix200/`): 0 refused by the world report or either history level. Against `calib/final/`: 0 of the 198 worlds there differ (per-world line, world report, stats block); seeds 104 and 111 are new lines. The 2048 seeds 0 to 9 (`calib/fix2048/`): 0 refused, 0 of 9 differ, seed 4 new.
- The calibration table moves only by the two added worlds (198 to 200 read), for example G-2 82.5 to 83, G-9 77 to 76.5, NM6 22.7% to 23.0%, NM5 maimed 16.2% to 16.0%, ysgarth 32 worlds unchanged. No value was tuned.
- CTest `named-monsters`: 5 of 7 pass. `worldgen-tests-named-monsters` fails on stale shipped values (`floor_after_permille` 800 against the test's 600, the lake serpent's fields; L-A33). `-property-a` fails in "17: --monster-pressure high, seeds 0 to 3 at 512", seed 0: `2: lairs 12 and 14 are open together in region 6`. Lair 14 is the lair of a zhakul woken from a mine (`deep_woken`, 4603) in the region of a griffin's lair (4528 to 4620). A deep waking makes no `caps_allow` test (P5-07), so the test's invariant 2 is too wide for deep lairs; history is untouched by this change. For the lead and the test writer.

## 10. Critic round (L-A53 to L-A58; 2026-12-25)

Commits: the rules, the data, the calibrated values, these notes. Files: `worldgen/src/history/monsters.cpp`,
`monsters_myth.cpp`, `event_catalogue.cpp`, `worldgen/include/worldgen/history/monsters.hpp`,
`worldgen/src/data/kinds_history.cpp`; data `game/data/monsters/hag.toml`, `lake_serpent.toml`,
`game/data/history/report.toml` and its three identical copies under `worldgen/tests/data/{geo,geo-small,ferry}/history/`.
The root `worldgen/tests/data/named-monsters/` (the test writer's) is not touched.

### 10.1 Two optional fields of kind `monster` (thirteen now)

| Field | Type | Absent | Meaning |
| --- | --- | --- | --- |
| `near_people` | boolean | `false` | 10.2 |
| `own_water` | boolean | `false` | 10.3 |

They follow `floor_rank` in the schema, in this order. The loader adds the default of an absent field to the record, so
the content hash includes both defaults (L-A3) and moves for every root. Load checks, both record checks in
`kinds_history.cpp` beside the stage's other record checks (`data_checks.cpp` holds only the checks that need another
definition, and neither of these does):

- `monster_myth_wild` (check 4) gains `near_people` as the last field of its chain, after `floor_rank`: message
  `near_people needs wake 'wild'`.
- new check `monster_own_water`, directly after `monster_myth_wild`: `own_water = true` with `prey` other than `shore`
  gives `own_water needs prey 'shore'`.

`new_kind_ids` (the meta key `monsters_new_kinds`) counts a kind with either field set. No new meta key, no new draw,
no new stream.

### 10.2 `near_people` (L-A53): a kind wakes near people

Words. A settlement is *living* in a step when it passes the candidate test of P5-02 6.4.1 before range and prey:
status thriving or declining, visible (`created_step` below the engine's serial, as `StepContext::visible`),
`owner_civ >= 1`, and `1 <= region <= region_count`. A region is *peopled* when it holds a living settlement.
`near(k, r)` for a kind `k` with `near_people`: some peopled region `q` has `hops(r, q) <= range_hops_k`, where `hops`
is the breadth-first border count of `hops_from(r)` (P5-02 15; `r` itself at 0). For a kind without the field
`near(k, r)` is true.

Where it applies, and nowhere else:

1. **Wild appearance (P5-02 6.3.1, P6-09a 6.2).** The peopled regions are computed once at the start of
   `wild_appearance` from the state as it stands (after `rise` of the same step failed, so nothing has been created
   in between). A region is a candidate of kind `k` when `islet == 0`, `H_k(r) >= max(1, habitat_min_k)`, the caps
   allow, **and `near(k, r)`**. A region that is not a candidate gets no draw; the draws of the others are unchanged
   (`hist.monsters` WAKE keyed by region and kind id). The loop order (kinds ascending id, regions ascending id) and
   the first success ending the step's attempts are unchanged.
2. **The floor (6.8).** The peopled regions are computed again at that point (same state: `wild_appearance` created
   nothing). A region is a candidate of floor kind `k` only when `near(k, r)` also holds; a floor kind with no
   candidate is passed over for the next in `floor_rank` order, as before.

It does not apply to roaming (6.6), to a monster sent by a god, or to `rise`. The test is made once, at the
appearance: the people may leave later. The lair cell rule (6.3) is unchanged.

### 10.3 `own_water` (L-A54): a shore kind strikes only on its own water

A *lake body* is a maximal set of cells of layer `water` with the value 2 (lake) joined through their **8**
neighbours inside the map. (Rivers and the ocean are not part of a body and do not join two bodies.) A body *touches*
a cell `c` when it holds one of the **4** neighbours of `c` inside the map (the neighbours of `shore_cell`, spec 0).
`own(m)` is the set of bodies that touch the cell of monster `m`'s current lair (at most 4).

P6-09a 6.4, amended: a settlement `u` at cell `(x, y)` is a candidate of a kind with `prey = shore` and `own_water`
only if some cell `(xx, yy)` with `max(|xx - x|, |yy - y|) <= prey_shore_cells`, inside the map, is a lake cell of a
body in `own(m)`. (This implies 6.4's `near_lake(u)`; both tests are made.) If `own(m)` is empty, the lair touching
no lake (the fallback cell of 6.3), the monster has no candidate. With no candidate there is no RAID_TARGET draw,
as before. Everything else of 6.4.1 (range in hops, weights, the capital factor, ascending id) is unchanged.

The implementation numbers the bodies once in `prepare` (row-major order of each body's first cell, only when some
kind has the field); the numbering does not reach the output.

### 10.4 The raid value `curse` (L-A55, F4a): stored only by the raid that lays a new wasting

At a raid of monster `m` (kind with `curse_permille > 0`) into region `R` in year `y`: *the wasting lies* when the
list of 6.7 holds an entry `(R, m)` with `until > y` (tested on the list as it is at the raid: entries that expired
are dropped only where 6.2.2 applies the wastings, so the year test is made explicitly). The event's value `curse`
is `curse_years` when no wasting of `m` lies on `R`, else 0 (no row, as 8.1's rule for 0). The state rule of 6.7 is
unchanged: every such raid sets or replaces the entry with `until = y + curse_years` and the raid's event id. So a
reader can no longer read a renewal from the value: a raid with no `curse` row by a monster whose kind has a wasting
is a renewal. The digest's `wastings_laid` counts the new layings only (it counts raids with `curse > 0`).

**Stored, not report text.** The values are rows of `event_value`; it is this stage's own value.

### 10.5 The value `moved` on `monster_driven_off` (L-A55, F2)

Kind 51 `monster_driven_off` has the values `maimed` (seq 1) and **`moved` (seq 2)**. `moved` is 1 when the roaming
of 6.6 that follows this event takes a new lair, that is when the kind has `roams > 0`, the monster holds no
settlement, and 6.6 step 1 finds at least one target region; else 0. It is computed directly before the event is
appended, from the same state 6.6 reads (the event and the sleep change nothing 6.6 step 1 reads), so `moved = 1`
if and only if the next event is the `monster_moved` this event causes. Like `maimed` it is written only when 1,
read as 0 when missing, left out of the full report's value list at 0, and bounded 0 to 1 by reader check N7
(`value_untold_when_zero`). A catalogue change with no schema bump beyond this stage's 36 (FA-03a R-g7).
No reader check ties `moved` to the following `monster_moved`; N4 already demands the converse cause. Proposed for
the spec: N4 also demands `moved = 1` on that cause.

**Stored, not report text**, and the template of `monster_driven_off` is older than this stage (P5-02; the stage had
added its `maimed` clause). With `moved = 0` the sentence is the earlier one byte for byte, so no old world's report
changes; I-2 and I-3 pass.

### 10.6 Templates (`history.report`; stored in `event_kind.template`) and the hag's phrase

| Kind | Before | After |
| --- | --- | --- |
| `monster_raid` | `{monster} {monster:raid} {@settlement}; {dead?no one died\|one died\|# died}{curse?\|, and a wasting lay on the land for a year\|, and a wasting lay on the land for # years}.` | `{monster} {monster:raid} {@settlement}{curse?\|, and a wasting lay on the land for a year\|, and a wasting lay on the land for # years}; {dead?no one died\|one died\|# died}.` |
| `monster_driven_off` | `{civilization} drove {monster} back to {monster:its} lair{monster:where}{maimed?…}.` | `{civilization} drove {monster}{moved? from\| back to} {monster:its} lair{monster:where}{maimed?…}.` (a two-text choice: the first text at 1, the second otherwise) |

F1's cause: the report writer spells a number only when every number of its clause is 1 to 9 (P3-04 r19 22.1), and a
clause is cut only by `; ` or `, ` in a *literal*, not inside a choice. The two choices stood in one clause, so the 40
of the wasting turned the dead into digits. The clause moves before the literal `; `, which puts the two numbers in
two clauses; the report writer is unchanged. A raid of any other kind (no `curse`) reads as before, byte for byte.

`game/data/monsters/hag.toml`, `raid_phrases[0]`: `laid a wasting on` becomes `came hungry to the doors of` (F4b; the
count of phrases is unchanged, so the phrase draw is unchanged; the text is stored in `monster_kind.raid_phrases`,
this stage's own row).

Examples (seed 4 and seed 7 at 1024, the final values; `calib2/final/4.full.txt`, `7.full.txt`):

- before: `Old Mother Geard laid a wasting on Lomo; 7 died, and a wasting lay on the land for 40 years.` After:
  `Old Mother Geard came hungry to the doors of Lomo, and a wasting lay on the land for 40 years; seven died.`
- a renewal (the wasting of the same hag still lies on the region): `Old Mother Geard came by night among
  the cradles of Elaenaedell; two died.` (seed 4, e48, nine years after e44 laid it)
- before: `The Realm of Rasglae drove Meas the Sky-King back to its lair in Illwood.` then `Driven from Meas' Aerie,
  Meas the Sky-King took a new lair at the High Nest of Meas in the Drear Pikes.` After: `The Realm of Rasglae drove
  Meas the Sky-King from its lair in Illwood.` and the second sentence unchanged.

For the viewer engineer: `viewer_check_monsters.cpp` looks for the clause followed by a full stop, and
`viewer_check_browser.cpp` lists the values left out at 0 by name (`floor`, `curse`, `maimed`); both need `moved` and
the new clause position.

### 10.7 L-A57 (F13): nothing changed

"Dont", "Brick", "Tint" are roots drawn from the human culture's syllables (`naming_culture = "human"`), shown bare
by the griffin's fifth name form `{root}`. The stage added no syllable or name table; its only name data are the
forms. Nothing was removed. If the bare names are still unwanted, the lever in this stage's data is to drop the form
`{root}` from `griffin.toml` (four forms; it changes the form draw of every griffin, hence world bytes).

### 10.8 L-A56 (F6): the trace, and a lever proposed (nothing changed)

Measured on the 200 final worlds of this round (`calib2/meas.py`, `f6.py`) and on the earlier sweeps' per-world lines.

1. **The new kinds do not take the mines directly.** Of their 4,387 raids, 189 fall on a dwarf realm (griffin 81,
   hydra 64, hag 35, serpent 9) and 48 on a settlement that holds a mine at the time. They made 295 settlements flee,
   2 of them dwarf-founded, 1 with a mine. A mine ends only when its town is no longer standing or changes owner
   (P5-04 6.12), and opens only for a standing town of 200 people of a mining race in an ore region the realm owns
   (`mine_openings`); no rule of the new kinds touches either.
2. **Mines follow the regions the dwarves hold.** Against the earlier sweep with few new monsters (`calib/m0`,
   same seeds, 197 worlds): mines 656 to 591, regions held by dwarves at E 510 to 451, standing dwarf settlements
   1,756 to 1,621. Mines per dwarf-held region are unchanged (1.29, 1.31). Paired per world the mine difference is
   -0.33 (standard error 0.14) and the region difference -0.30 (0.13). Why dwarves hold fewer regions is not found:
   it is not flight (above), not the shunning of P5-02 7.2 (only an overrun lair shuns, and the new kinds overrun
   nothing), and the new kinds raise no hero that slays a deep horror (4 deep horrors slain by heroes, all raised
   by old kinds' raids). What remains is the indirect course of the realms' histories.
3. **A good part of F6 is the spread between sweeps.** The same rules give 597 and 603 mines (before the round), 634
   (final) and 619 (sweep 2), against 646 at base; holds lost 62, 62, 69 and 74 against 88, in 35, 35, 34 and 38
   worlds against 48. Each new draw changes a whole history, so two sweeps differ like independent samples: the
   standard error of a 200-world sum is about 28 mines and 17 holds. The fall in holds lost (88 to 62 to 74) is
   one to one and a half of those.

**Lever proposed, inside the new kinds' rules:** a boolean `spares_mines` on a kind (absent false): a settlement that
holds an open mine is no candidate of 6.4.1 for that kind. Estimate: it removes about 48 raids and 1 flight per 200
worlds, so at most one or two mines and no measurable number of holds. A wider form, sparing every settlement of a
mining race, removes 189 raids (4% of the new kinds' raids) and 2 flights and leaves the dwarves outside the new
monsters' stories. I do not expect either to bring back the 20 to 26 holds; I would leave the rules as they are and
measure holds lost again at the phase close over more seeds (400 worlds halve the error).

## 11. Trace of V3-1 (2026-12-26; trace only, nothing built or changed)

**Result.** V3-1 is not a lane and not the dry rule. Both failing parts are the **bridge of a quay lead** (part kind 6 is a
bridge; use 4 is the use of its street, the quay lead, P6-08 9.1 and 17). The writer is right; invariant 4 as written,
and as the reference reads it, has a gap. It is latent since the reference's scan exists: a 0.56.0 world fails the
same way.

### 11.1 What the two parts are

| world | plan | failing part | its street | gate | quay |
|---|---|---|---|---|---|
| seed 129 | 33 (kit 2, unwalled, centre moved to (45, −45)) | 19: bridge, use 4, ref 10, (14, −14) to (18, −18), width 4 | 10: quay lead, use 4, (0, 0) to (20, −20), ref harbour 18 | 5: water gate (22, −18) to (18, −22) | 34: (0, 0) to (8, 8) |
| seed 45 | 100 (kit 2, unwalled, centre (0, 0)) | 11: bridge, use 4, ref 7, (25, −25) to (18, −18), width 4 | 7: quay lead, use 4, (32, −32) to (18, −18), ref harbour 70 | 3: water gate (16, −20) to (20, −16) | 20: (32, −32) to (40, −32) |

Neither plan stores a lane (no part of kind 5, use 5); plan 33 has seven arc pieces, none involved. A quay lead runs
from the quay centre Q_h, which is outside the footprint or the build ring, to the gate G_k on the build ring (9.1),
so all of it but its last 1.5 m is outside the build ring by construction. 9.3 gives every street a bridge over each
run of river samples, the quay lead included (17: "a bridge carries its street's use"; PL3 allows a bridge the uses 1
to 4 and 8). When a river runs between the quay and the gate, the bridge is outside the build ring too.

Invariant 4 (P6-08 24) exempts quay leads from "built" but lists kind 6 whole: "every point of kinds 5 (uses 1 to 3 and
5), 6 and the square is built ... gates, quay leads, quays, landings and the burial ground may leave it". P6-08c
amended it for the link and its bridges (use 8) only. The reference's scan (`invariant_failures_056`, the two tests
`kind == 6 and use != 8`) follows that text, so every bridge on a quay lead more than 1.5 m outside the ring fails.

### 11.2 Not the dry rule (question 1)

- The dry rule (e74b6d24) touches `Builder::lanes` (the closing piece) and `Builder::arcs`, and adds a refusal of a
  bridge of use 5 or 7 in the assembly. Quay leads are stored in `plans_frame.cpp` (`store_street(..., STREET_QUAY,
  ...)`) and their bridges by 9.3; neither changed. `git log main..HEAD` over the five plans sources shows that one
  commit only.
- By the reference alone: a copy of `p6_08_plans_reference.py` with the two L-A36 conditions taken out (the lane's
  `if any(riv_s(samples([Pi, end])[0]))` made false, the arc's `and not any(riv_s(...))` removed) derives seeds 129
  and 45 again: `site_plan` equal, and 0 of 145 and 0 of 144 plans differ in any `plan_part` row from the stored
  world. The 0.60.0 rule writes the same two worlds' plans byte for byte; the dry rule changed nothing in them.
- Latent, shown: the kept world `~/.cache/the-unmapped/out/p6-08c/critic/w207.db` (generator 0.56.0, seed 207) holds
  one bridge of use 4 (plan 22, part 12), and today's reference with `--056 check-world ... --tuning shipped` gives
  `FAIL 4: p22 part 12 kind 6 use 4 point -13,6 is not built`. That world was not among P6-08c's 40.
- Why 0 failures at 0.60.0 on these seeds: of all world files kept under `out/` (about 7,000 with a `plan_part`
  table, 520 of them 0.60.0), the only bridges of use 4 are these three. The new histories happen to put two harbour
  towns of kit 2 on a river mouth.

### 11.3 On the ground (question 2)

Images: `~/.cache/the-unmapped/out/p6-09a/v31/129-plan-33.png` and `45-plan-100.png` (`render --plan`, 8 px per m).

- Seed 129: the lead is 21 samples, 19 of them outside the build ring by more than 1.5 m (27.6 m at the quay). The
  bridge's 5 samples are 8.3, 6.9, 5.5, 4.1 and 2.8 m outside the ring (Euclidean, to the ring's polygon), all inside
  the footprint. It carries the lead over a small river that runs along the west side of the gate court to the sea,
  2 m short of the water gate.
- Seed 45: the lead is 15 samples; the bridge is 8 samples, (25, −25) to the gate point (18, −18): 9.9, 8.5, 7.1,
  5.7, 4.2 and 2.8 m outside, then two within 1.5 m. The river runs through the water gate: the main street has its
  own bridge (part 10, use 1, (18, −18) to (7, −7)) inside, and the two meet at the gate.
- Each is a bridge over river samples only (no open water: 9.1's lead has none), crosses no wall (both plans are
  unwalled, and a lead ends at its gate), and no plot: the plots lie inside the ring, the lead outside. The picture
  is the right one: a causeway from the water gate over the stream to the quay.
- Seen in passing in seed 45, not traced: the below lots of the hold are drawn under the river mouth. They are
  underground parts; whether that is wanted is a question for P6-10.

### 11.4 How common, and the fix (question 3)

- 53 kept worlds at 0.61.0: 11 quay leads, 2 bridges of use 4, 2 failures of invariant 4 (seeds 129, 45). Every
  bridge of use 4 on record fails (3 of 3 with w207); it will recur wherever a harbour lead crosses a river.
- **Fix: no writer change.** (1) The reference: in `invariant_failures_056`, exempt `kind == 6 and use == 4` from both
  tests of invariant 4 (footprint and built), as the link's bridges are (`use not in (4, 8)`); invariant 3 still
  binds the lead (river samples under a bridge part, no open water). (2) The as-built spec, P6-08 24 invariant 4:
  "... kinds 5 (uses 1 to 3 and 5), 6 (but the bridges of quay leads) ...; gates, quay leads and their bridges ... may
  leave it", with a proposals entry if the lead wants one.
- **What moves: nothing stored.** No world byte, none of the 24 hash cases, no pin, no golden (the scan's output is
  not in a golden; no C++ test holds invariant 4, the engine's reader PL1 to PL7 has no built test for bridges). Only
  the reference's verdict on seeds 129 and 45 (and w207) goes from 1 failure to 0.
- The other way, a writer that lays no bridge outside the ring, would break "roads never cross water without a
  bridge" or drop the lead, and would change world bytes. I do not recommend it.
