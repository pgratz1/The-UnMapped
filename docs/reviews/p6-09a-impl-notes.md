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
