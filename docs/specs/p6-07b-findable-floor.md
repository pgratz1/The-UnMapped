# P6-07b Findable floor and hook polish

Status: **r1, 2026-12-16**, for the lead's approval. Generator **0.52.0**, schema **28 unchanged** (no DDL, no new code value), world report **v11**, history report v23 unchanged, **no new stream** (165 streams; new keys on stream 165 only), no new site kind, glyph or event kind. Baseline: P6-07 (generator 0.51.0, schema 28, world report v10).

A change spec on P6-04a (`p6-04a-dungeon-prizes.md` r2, "P6-04a" below) and P6-07 (`p6-07-quest-hooks.md` r2 with L-H7, "P6-07" below). Section numbers without a prefix are this spec's. Derivation only: only the stages `sites` and `hooks` change behaviour; no history byte moves.

Why: Paul, 2026-12-16 (proposals, "A floor of four findable items (P6-07b)"): every world holds at least four relics or lesser items in its dungeons; the added ones lie in dungeons a quest hook points at; an empty dungeon that receives one is guarded by beasts of its region, never by more undead; worlds at or above the floor get nothing added. With it, the world critic's notes F1, F4, F5, F6 and F7 on P6-07 (`docs/reviews/p6-07-quest-hooks-world-critic.md`). It settles Q-P6-04a-7.

Read: P6-04a 2, 3, 6 to 9, 12, 14, 17, 18, 27 to 29; P6-07 2, 5 to 8, 12, 15, 16; the P6-07 world critic, implementation notes and audit (A1 to A7).

## 1. Purpose and scope

Measured on 200 default worlds at 0.50.0 (unchanged at 0.51.0, since P6-07 changes no sites row): findable prizes (`dungeon_prize` kinds 1 and 3) per world have median 4, maximum 31; 26 worlds hold one, 42 two, 25 three (93 under four, 187 items short). Every world has at least five dungeons (median 15) with no inhabitant and no prize.

| Here | Not here |
| --- | --- |
| P6-04a's floor raised from "one item when none" to "at least `floor_findables` (4) findables", spread over dungeons, regions and origins (4) | new prizes in worlds at or above the floor; caches, hoards or books as floor items |
| a beast guard for an empty dungeon that receives a floor item (4.5) | undead, drawn monster kinds or named monsters as guards; any history row |
| proof that every floor item is hooked by P6-07's T25 without a change to it (5) | a stored "added" flag; a hook template for floor items |
| hook polish F1, F4, F5, F6, F7 and audit A1 to A4, A7 (6) | F9's new templates (deferred, 6.6); F2 and F3 are this stage's floor |

## 2. Terms

As P6-04a 2 and P6-07 2, plus:

- **Findable** prize: a `dungeon_prize` row of kind 1 (artifact) or 3 (lesser item) (P6-07 2). F = the world's findables after P6-04a's pass 1 (P6-04a 3 item 6).
- N = `floor_findables`; **need** = max(0, N − F).
- **Candidate** dungeon: eligible by P6-04a 8.1 (no goal from 7.1 items 1 and 2, not held) with fewer than `lesser_max` lesser rows at the moment of the pick, and at least one remaining offer (4.2).
- **Undead** inhabitant: `inhabitant_type` 5; or type 1 (a monster) or 7 (a drawn kind) whose `monster_kind.wake` is 2 (dead).
- **Guardable** dungeon: `inhabitant_type` ≠ 0 and not undead; or `inhabitant_type` 0 and the guard rule 4.5 finds a beast.
- **Floor-only source**: sources 16 to 19 (4.2); never tried by P6-04a 8.1, laid only by the floor.

## 3. Order of work (amends P6-04a 3)

Items 1 to 6 of P6-04a 3 unchanged. Item 7 (pass 2) becomes:

- `floor_item` 0: no floor.
- `floor_item` 1 and `floor_findables` 0 (or absent): P6-04a 8.4 exactly as at 0.51.0.
- `floor_item` 1 and `floor_findables` ≥ 1: the floor of findables (4) replaces 8.4. Step 1 and step 2 of 8.4 do not run.

Items 8 and 9 (pass 3: lesser goals, prize ids, levels; writing) unchanged: they see the rows and inhabitants pass 2 leaves.

## 4. The floor of findables (new P6-04a 8.5)

### 4.1 When

Only when need > 0. A world with F ≥ N runs nothing here: its `dungeon` and `dungeon_prize` rows are byte-identical to 0.51.0 (invariant 11.1). The floor then lays one item per pick, pick k = 1 to need, until need is met or no candidate remains.

### 4.2 Offers

A dungeon d has an ordered list of **offers**; each pick takes d's first offer not yet used:

1. **Misses** of d, by (p_i descending, source ascending): an item source i of d's list (P6-04a 8.2, 1 to 15) whose condition held, whose yield draw failed, and whose chance p_i > 0; only when d ended pass 1 with fewer than `lesser_max` lesser rows (so every source was reached). A source of chance 0 is switched off and is never an offer (this settles P6-04a 29 item 4 for this floor; 8.4 keeps its reading).
2. The **floor-only source** of d's kind, when its condition holds:

| i | Where | Condition | Prize, `subkind` | `civ`, `figure` | `source_event` | `quality` |
| --- | --- | --- | --- | --- | --- | --- |
| 16 | fallen fortress (P6-04a 2) | always (P6-04a 8.2, "arms of the fallen") | item a/a | s.`owner_civ`, 0 | s.`ruin_event` | 1 |
| 17 | lair: a history `site` of kind 1 with `settlement` 0 | some monster m with `lair_site` = the site (any status) is named in role `monster` by an event of kind `monster_raid` (48): x = the largest such event id over all such m | item a/a ("spoils of its raids") | x's `civilization` participant (role 2, the raided realm), 0 | x | 1 |
| 18 | mine (not held, so ended) | always | item a/a ("arms the miners left") | the mine's `founder_civ`, 0 | as source 8: the mine's 93 of largest id, else its `origin_event` | 1 |
| 19 | barrow (kind 12) | always | item a/a ("arms of the battle's dead") | 0, 0 | the barrow's `origin_event` (its battle) | 1 |

"Item a/a" is `weighted(draw(K_Z, 2, site, i, 0), [1, 1])` over arms and armour, as P6-04a 8.2; the keys (2, site, 17 to 19, 0) are new and used by nothing else. An offer whose `source_event` would be 0 is not an offer (audit A1, so T25 can always name the row). Sanctums (11) and the tombs of rulers (13) and casters (14) yield items at chance 1000 and have no floor-only source; dens and fallen temples hold an artifact and are never eligible. A pure lair whose monsters never raided has no floor-only source: nothing in its history put an item there.

The **prospective item** of d is its next offer's row, computable before the pick since every draw is keyed.

### 4.3 The pick

For pick k, every candidate d is scored by the key below, compared lexicographically; the smallest wins. Candidates are visited in ascending site id with a strict `<`, so the smallest site id wins a full tie.

| # | Term (smaller is better) | Serves |
| --- | --- | --- |
| k1 | floor items already laid in d by this floor | D: at most one per dungeon while another candidate exists |
| k2 | [d's inhabitant is undead] | F3: no added prize behind the dead while another exists |
| k3 | floor items already laid in d's `region` | D: not all in one region |
| k4 | [d holds a findable] (from pass 1 or this floor) | spread over new places |
| k5 | [d is not guardable] (0 for every d when `floor_guard` is 0) | C: a guard can be given |
| k6 | [the prospective item's (source, `subkind`) or its `source_event` equals that of an item already laid by this floor] | D: not four identical items |
| k7 | [d holds any prize] | prefer an empty dungeon (C) |
| k8 | offer tier: 0 for a miss, 1 for a floor-only source | a failed real source is the better story |
| k9 | −p_i for a miss, 0 otherwise | P6-04a 8.4's "highest chance" |

So the placement prefers empty dungeons (k7), but only after spread, the undead test and guardability; an inhabited, non-undead dungeon with no goal (a living monster that never raided) ranks as an empty one would at k5 and loses only at k7.

### 4.4 Laying

The chosen d takes its prospective item. For a miss, d's lesser rows are recomputed with that source forced to yield (no yield draw for it; every other draw with its normal key), as 8.4 step 1. For a floor-only source, its row is appended. In both cases d's lesser rows stay in ascending source code, the floor-only sources (16 to 19) after every source of 1 to 15; d had fewer than `lesser_max` rows before the pick, so no earlier row is dropped. When no candidate remains, the floor stops; the shortfall is `prizes.floor_short`.

### 4.5 The guard (Paul: "beasts of its region as guards, not more undead")

When `floor_guard` ≥ 1 and the chosen d has `inhabitant_type` 0, at the pick that lays its first floor item:

| # | Rule | Result |
| --- | --- | --- |
| G1 | the beasts of d's region R at E (P6-04a 2) with `menace` ≥ `den_menace_min`, count > 0 and count × menace > 0: `weighted(draw(K_Z, 4, site, 0, 0), [count × menace])` in ascending beast id | `inhabitant_type` 6, the beast id |
| G2 | only when `floor_guard` is 2: the same over the neighbouring regions of R (P6-04a 2), each beast's weight Σ over those regions of count × menace (`checked_mul`, `checked_add`); `weighted(draw(K_Z, 4, site, 0, 1), …)` | 6, the beast id ("a pack come down from the next valley") |
| G3 | otherwise | stays 0; `prizes.floor_unguarded` +1 |

Never type 5 or 7, never an undead kind. The guard is a stored `dungeon` row value as in P6-04a's tenant rule; no `beast_population` or `monster` row is written. A dungeon that already has an inhabitant keeps it. A dungeon taking a second floor item is not re-guarded. G3 can happen only when no guardable candidate existed at that pick (k5).

### 4.6 Goals and levels

Unchanged rules, applied in pass 3: the lesser goal is the dungeon's lesser row of smallest prize id (P6-04a 7.1 item 3), so a floor item in an empty dungeon becomes its goal (5) and one beside a cache leaves the cache as goal; levels by P6-04a 9 (a guard adds a level to a fortress, a lair or a barrow; a barrow's new goal adds one).

### 4.7 Counts

`prizes.floor_added` (items laid), `prizes.floor_short` (= max(0, N − findables after the floor)), `prizes.floor_guarded` (G1 or G2 given), `prizes.floor_unguarded` (G3). `prizes.floor_applied` = 1 exactly when `floor_added` > 0 (P6-04a's meaning kept: the floor laid something).

## 5. Why every floor item is hooked (B)

The sites stage runs before `hooks`, so the floor cannot read hooks; the direction is settled from the hooks side, with no change to P6-07's T25.

**Claim.** With T25's shipped cap κ = 6 ≥ N = 4: (a) in every world, the dungeons holding a findable that a hook points at number at least min(D_f, κ), where D_f is the world's number of dungeons holding a findable; (b) in every world the floor touched (F < N before it), every findable lies in a dungeon a hook points at; (c) every world has at least min(F_after, 4) findables in hooked dungeons.

**Proof.** T25's candidates are the prize dungeons no row of T1 to T24 points at, ranked (q, −worth, site) with q = 0 for a dungeon whose best prize is a findable (P6-07 6.2). A dungeon holding a findable has q = 0 whatever else it holds, and every other prize dungeon has q ≥ 1. So T25 keeps the unhooked findable dungeons first, up to κ. Hence the findable dungeons hooked are those of T1 to T24 plus min(κ, the rest) ≥ min(D_f, κ): (a). A floor world ends with F_after ≤ N findables, so D_f ≤ N ≤ κ and all are hooked: (b). If D_f ≤ κ all findables are hooked; else at least κ ≥ 4 hooked dungeons each hold one: (c). The one exception in all three is a T25 candidate dropped because no standing settlement exists (P6-07 5.2), which leaves the world with no hook at all; and a 0-event row, which 4.2 excludes. ∎

So no rank or cap changes. The faction cap (6.4) never touches T25 (its givers are towns, its only parameter a prize), and the hook polish only removes rows of T1 to T24, which can only add T25 candidates. The claim rests on data: a hand-made data root with a T25 `cap` below N loses (b); the report line `findable_prizes_hooked` (10) shows it. No cross-kind data check is added.

The critic's "count the floor against the hooked set" is therefore met by counting against the whole dungeon list: by (c) the two counts agree up to 4.

## 6. Hook polish (amends P6-07 6.2 and 7.1)

Each rule is behind a new optional field of `derive.hooks` (7.2); an absent field gives the 0.51.0 rule.

### 6.1 F1 — taken (another giver)

When `relic_cast_out_cult` is 1 and T1's `cast_out` parameter is 1 (the open holding's event is a 119), T1's natural giver is not a realm: it is (7, f), f the smallest `faction` id of kind 1 (a cult) with `god` = a.`god`, a.`god` ≠ 0, and `ended_year` NULL (hidden cults included). None: the fallback N(place, 0) with `fallback` 1. Template, form (`recover`), target and parameters are unchanged. Reading H-R16: a relic a realm cast out because it saw the evil in it is sought by the cult of its dark god (or, failing one, rumoured in the nearest town); the realm never asks for it back. Chosen over a `destroy` form, which would need a new template, a fifth form value and a changed H2 (a schema-contract change of `quest_template.form`); the runtime may still let the player destroy what the cult seeks.

### 6.2 F4 — taken (ranks last)

When `lair_raid_first` is 1, T16's rank is ([raid = 0], d², m) in place of (d², m): a lair that raided the giving town ranks before every quiet lair. Restated from the critic's "require a raid": requiring one would remove T16 from most worlds (11 of 68 cite a raid) and break HK7's 90%.

### 6.3 F5 — taken (one per ruin, one per event)

When `road_one_per_ruin` is 1, T21's candidates, after duplicates (P6-07 5.6) and sorted by rank, are walked in rank order before the cap: the **ruin** of a candidate is the end (`from_settlement` or `to_settlement`) that does not stand, 0 when both stand. A candidate is dropped when its ruin ≠ 0 and an earlier kept T21 candidate has the same ruin, or when an earlier kept one has the same event. Dropped candidates count in `hooks.capped`. Then the cap (3). The critic's "only where bridges ≥ 1" is deferred: 53 of 63 roads have no bridge, and the rank already puts bridges first.

### 6.4 F6 — taken (a cap per faction)

When `faction_cap` ≥ 1: the **factions of a row** are its giver when `giver_type` is 7, plus the value of every parameter of type 7 (T8 to T10 `faction`, T14 `order`), as a set. In 7.1, templates are capped in number order (1 to 24, then 25) as now; within template n, candidates are walked in rank order and one is kept when fewer than `cap` rows of n are kept and, for each of its factions, fewer than `faction_cap` regular rows of templates ≤ n already name it. A candidate refused for a faction counts in `hooks.capped`, and the walk continues to the next candidate (so T23 passes to a book of the other guild). Floor rows (P6-07 7.2) ignore it. Shipped 3 (the critic asked 2; see 18 item 2).

### 6.5 F7 — taken (books oldest first)

When `books_oldest_first` is 1, T23's rank is (event year ascending, event id ascending), and T23's duplicates rule (P6-07 5.6) keeps the candidate with the smallest event id. The critic's second half (T25 dated by a recent event of the dungeon) is deferred: no rule names "a recent event of a dungeon" yet.

### 6.6 F9 — deferred

Buried or enshrined relics and blighted woods each need a new template: a compiled catalogue entry, a data file, `HOOK_TEMPLATE_COUNT` 26 or 27, new `quest_template` rows (every world's bytes), the report's `by_template` width, H2, the viewer's scan witnesses, and for the blight a `land_mark` input to `hooks`. That is a stage of its own; to P6-10's triage. Buried dark blades are already T6 and T24; evil grave goods are prizes of tombs (P6-04a L-P7).

### 6.7 Audit advisories (P6-07 audit)

| # | Verdict | Change |
| --- | --- | --- |
| A1 | taken | T25 takes its event through the same rule as every template: a prize whose `source_event` does not resolve drops the candidate (`hooks.skipped` +1). 4.2 also keeps floor items from having event 0. No byte moves today. |
| A2 | taken | T1 with prize site 0: when the holding's `region` does not resolve, skip (`hooks.skipped` +1); H4 checks such a row's `region`, `x`, `y` against the open holding. No byte moves today. |
| A3 | taken | `check_hooks_input(const HooksInput&)`: an O(n) pass beside `check_place_world`, run before the first lookup by the stage and the reader, refusing a span out of key order (`hooks: input <table> rows are not in key order`; tables `figure`, `faction`, `monster`, `monster_kind`, `artifact`, `artifact_holding` (grouped by artifact), `artifact_kind`, `book`, `region`, `race`, `god`, `road`, `dungeon`, `dungeon_prize`, `spellbook`, `event_value`); the reader returns it as `quest_hook: hooks: …`. |
| A4 | taken (text) | P6-07 4.2 R2 reads "h live and cap(h) ≠ 0", as built. |
| A5 | deferred | unreachable (annals pass `plunder` 0); with P6-10. |
| A6 | none | by design. |
| A7 | taken | the `hooks.` prefix is stripped by a checked comparison; a key without it is a `FatalError`. |

## 7. Tuning

### 7.1 `derive.prizes` (P6-04a 10), two fields appended after `floor_item`

| Field | Type | Shipped | Absent | Meaning |
| --- | --- | --- | --- | --- |
| `floor_findables` | int(0, 16), optional | 4 | 0 | N of 4; 0: P6-04a 8.4 (0.51.0 rule) |
| `floor_guard` | int(0, 2), optional | 2 | 0 | 4.5: 0 none, 1 own region (G1), 2 own then neighbouring regions (G2) |

37 fields. The canonical encoding includes the defaults of absent fields (P6-04a 10), so a root without them still changes its content hash. The copies in the test roots carry neither field. `PrizesTuning{}` equals the shipped file.

### 7.2 `derive.hooks` (P6-07 8.2), five fields appended after `floor_templates`

| Field | Type | Shipped | Absent | Rule |
| --- | --- | --- | --- | --- |
| `relic_cast_out_cult` | int(0, 1) | 1 | 0 | 6.1 |
| `lair_raid_first` | int(0, 1) | 1 | 0 | 6.2 |
| `road_one_per_ruin` | int(0, 1) | 1 | 0 | 6.3 |
| `faction_cap` | int(0, 1000) | 3 | 0 (no cap) | 6.4 |
| `books_oldest_first` | int(0, 1) | 1 | 0 | 6.5 |

Fifteen fields. These five read **0 when absent**, unlike the ten of P6-07, which read their shipped values (P6-07 implementation reading 2); the constraint of this stage is that an absent new field gives the 0.51.0 rule. `HooksTuning{}` equals the shipped file. Test-root copies of `hooks.toml` (`geo`, `geo-small`, `ferry`, `routes`, `sites`, `marks`, `prizes`, `spellbooks`, `hooks`) are not changed.

## 8. Schema, meta and streams

- **No DDL change and no new code value**: schema stays 28. Floor-only sources 16 to 19 are not stored (`dungeon_prize` has no source column); inhabitant type 6 and goal type 5 exist since schema 25.
- **Meta keys**, written in key order with the existing ones in every world that runs the stage: `prizes.floor_findables`, `prizes.floor_guard`, `prizes.floor_added`, `prizes.floor_short`, `prizes.floor_guarded`, `prizes.floor_unguarded`; `hooks.relic_cast_out_cult`, `hooks.lair_raid_first`, `hooks.road_one_per_ruin`, `hooks.faction_cap`, `hooks.books_oldest_first`. **A missing new key reads as 0** (as P6-03's `routes.shared_ground`); a present one must be canonical and in range, else `meta_value_invalid`. So a 0.51.0 world still passes every 0.52.0 reader check (the recomputation runs the 0.51.0 rules), and no schema bump is needed (reading R-7b-1).
- **Streams**: none new. Stream 165 `derive.sites.prize` gains the keys (2, site, 17 to 19, 0) for the item class and (4, site, 0, 0 or 1) for the guard. No 0.51.0 draw moves: w0 4 and sources 17 to 19 were unused, and a floor candidate is never a tenant-rule site (it holds no artifact), so key (3, site, …) is untouched.
- **Library**: `SOURCE_RAID_SPOILS` 17, `SOURCE_MINERS_ARMS` 18, `SOURCE_BATTLE_DEAD` 19, `FLOOR_GUARD_NONE` 0, `_REGION` 1, `_NEIGHBOURS` 2; `PrizesTuning` gains two members; `SitesResult` and `PrizeOutcome` gain `floor_added`, `floor_short`, `floor_guarded`, `floor_unguarded`. `lesser_prizes_of` still knows nothing of either floor. `HooksTuning` gains five members.

## 9. Reader checks

### 9.1 `site_tables_problem` (amends P6-04a 14)

- **F1** amended: `prizes.floor_applied` 1, or any of `floor_added`, `floor_guarded`, `floor_unguarded` > 0, only with `prizes.floor_item` 1 (`meta: prizes.<key> is <v> while prizes.floor_item is <w>`).
- **F2** amended: `prizes.floor_applied` equals [recomputed `floor_added` > 0] under 8.5, or the 8.4 recomputation when `floor_findables` is 0.
- **F3** new, after F2: the four counts equal the recomputation (`meta: prizes.<key> is <v> and does not fit the prizes`), in key order.
- **D2** amended: inhabitants as P6-04a 6, then the guard 4.5 for the dungeons the recomputed floor chose (first match).
- **D3**, **D4**, **P4**, **P5**: unchanged text; the recomputation now includes 8.5.

### 9.2 Hook checks (amends P6-07 12)

- **C1** amended: the five new `hooks.*` keys may be absent (read 0).
- **H4** amended: a T1 row with `site` 0 has the open holding's `region`, `x`, `y` (A2).
- **H6**, **H8**, **H9**: unchanged text; the recomputation applies 6.1 to 6.5 with the tuning from meta.
- New first step: `check_hooks_input` (A3), after `check_place_world`.

## 10. World report v11

Header `REPORT_HEADER_V11`. In `[derived_sites]`, after `floor_item`:

```
findable_prizes = <rows of dungeon_prize of kind 1 or 3>
floor_findables = <prizes.floor_added>/<prizes.floor_short>/<prizes.floor_guarded>/<prizes.floor_unguarded>
```

In `[quest_hooks]`, after `findables_hooked`:

```
findable_prizes_hooked = <kind 1 and 3 rows at a dungeon pointed at>/<kind 1 and 3 rows>
```

Other lines unchanged. A 0.51.0 world printed by 0.52.0 shows `0/0/0/0` (missing keys read 0).

## 11. Invariants (every seed)

1. **Identity** (hard): every table except `meta`, `dungeon`, `dungeon_prize`, `quest_hook` and `quest_hook_param` is byte-identical to 0.51.0 (history, `derived_site`, `site_layout`, `event_site`, `land_mark`, `road`, `spellbook`, `chronicle`, `quest_template`, `quest_template_param` included); both history reports identical but for `generator_version`. In a world with F ≥ N, `dungeon` and `dungeon_prize` are identical too.
2. **The floor** (hard with shipped tuning): findables after the floor ≥ N unless `floor_short` > 0, and `floor_short` > 0 only when no candidate remained.
3. **Hooked** (hard with shipped data): 5's (a) to (c).
4. **Spread** (hard, by 4.3): no dungeon holds two floor items while a candidate with none had an offer at that pick; no region holds two while a candidate in a region with none had one; no two floor items share (source, subkind) or `source_event` while a candidate without that repeat existed (at equal k1 to k5).
5. **Guards** (hard): every floor dungeon that had `inhabitant_type` 0 has type 6 after the floor unless `floor_guard` is 0 or G3 applied (`floor_unguarded`); the floor writes no type other than 6; the undead count of the world is unchanged by the floor.
6. **Origins** (hard): every floor item has `source_event` ≠ 0, quality 1 for sources 16 to 19, and a condition of 4.2 that holds.
7. **Hook polish** (hard with shipped tuning): no T1 row with `cast_out` 1 has a giver of type 3; no two T21 rows share a ruin or an event; no faction is named by more than `faction_cap` regular rows; T23 rows are the oldest eligible copies after the faction cap.
8. P6-04a 17 items 2 to 7 and 9, and P6-07 15 items 2 to 8, still hold.

## 12. Targets

1024 defaults, A seeds 0 to 99, B 100 to 199; 2048 seeds 0 to 9 reported. Measured by the references' census in validation.

| # | Target | Bound | Basis |
| --- | --- | --- | --- |
| FF1 | poorest world | at least 4 findables in every default world (hard); `floor_short` 0 in every default world | Paul; offers expected in every world (18, measurement 1) |
| FF2 | items added | the worlds with F < 4 at 0.51.0 receive exactly need each (expected 93 worlds, 187 items, pooled); worlds changed in `dungeon`/`dungeon_prize` = exactly those | census |
| FF3 | hooked | 100% of floor items in a dungeon a hook points at (hard, 5 (b)); every default world at least min(F, 4) findables hooked (hard, 5 (c)) | 5 |
| FF4 | guarded | at least 95% of floor dungeons that were empty end guarded (pooled); report G1, G2, G3 | 18, measurement 2 |
| FF5 | inhabited share | dungeons with an inhabitant, pooled: reported before (expected 1,198 of 6,532, 18.3%) and after (expected up to about 21%) | proposals entry |
| FF6 | undead share | undead among inhabited dungeons, pooled: reported before and after; after ≤ before (hard: 11.5) | critic F3 (42% in 22 worlds) |
| FF7 | spread | floor items in at least min(need, regions with a candidate) distinct regions in every floor world (hard, 4.3); no item class above 60% of floor items and no source above 60% (reported; a miss of either is a note for the lead) | D |
| FF8 | variety of origin | share of floor items by source 1 to 19 reported; misses expected rare (P6-04a 29 item 5) | |
| HP1 | F1 | no T1 cast-out row given by a realm (hard); share given by a cult vs the fallback reported | 6.1 |
| HP2 | F4 | T16 rows citing a raid: reported before (16%) and after; HK7 still holds | 6.2 |
| HP3 | F5 | no world with two T21 rows from one ruin or event (hard); T21 rows per world reported | 6.3 |
| HP4 | F6 | largest number of regular rows naming one faction ≤ 3 (hard); worlds where the cap removed a row reported; T23 rows per world before and after | 6.4 |
| HP5 | F7 | median age (E − year) of T23 rows reported before (1,349) and after | 6.5 |
| HP6 | P6-07 targets | HK1 to HK10 and CH1 to CH3 hold as measured at 0.51.0 (HK1 min 10, HK4 min 4 templates, HK9 min(P, 6) hard) | P6-07 16 |
| SZ | cost | `generate` +0.1 s processor time at most at 1024; file size unchanged (rows fit existing pages) | |

**Poorest world** (Paul's principle), reported by seed for A and B: fewest findables, fewest findables hooked, fewest inhabited dungeons, fewest hooks and templates.

## 13. Determinism

- Integers only: weights by `checked_mul`/`checked_add`; no floating point.
- Every choice is keyed (stream 165) or a total order: offers by (p desc, source asc); picks by the key of 4.3 over ascending site with strict `<`; beasts in ascending id; neighbouring regions from P6-04a's sorted, de-duplicated border vector (`Facts::borders_`); the regions' sums in ascending region then beast id. Sorted vectors and id-keyed `std::map`/`std::set` only.
- The prospective item is computed from keyed draws only, so scoring a candidate draws nothing that laying would not draw identically.
- Hook rules: faction sets as sorted vectors; T21's seen ruins and events as `std::set<std::int64_t>`; all walks in rank order after `stable_sort` on a total key.
- E as before (two sources, P6-04a 29 item 2).

## 14. Tests, reference and golden values

### 14.1 Tests (test writer, from this spec alone)

1. Data: the two prizes fields and five hooks fields, bounds, absent = 0 giving the 0.51.0 rows, shipped values, `PrizesTuning{}` and `HooksTuning{}` equal the shipped files.
2. Grids (`worldgen/tests/data/floor/grids.txt`): F = N − 1, N, N + 1 (nothing at N); each offer type (a miss, sources 16 to 19, a chance-0 source not offered, an event-0 offer refused, a raidless lair with no offer); each key k1 to k9 deciding a pick, and the site-id tie; a dungeon taking a second item only when candidates run out; `lesser_max` reached; `floor_short`; G1, G2 (`floor_guard` 2 and 1), G3; an inhabited non-undead dungeon not re-guarded; an undead dungeon skipped while another exists; goals (item goal in an empty dungeon, cache kept beside an item) and levels.
3. Hooks: 6.1 with a cult, a hidden cult, an ended cult, god 0; 6.2 ranks; 6.3 a shared ruin, a shared event, both ends standing; 6.4 a faction as giver and as parameter, the walk passing to the next candidate, floor rows exempt, cap 0; 6.5 rank and duplicates; A1 to A3 and A7 on corrupt inputs with exact messages; each field 0 reproducing the 0.51.0 rows.
4. Reader: F1 to F3, D2, C1 with missing keys, H4 for A2, on corrupt copies with exact first errors; a 0.51.0 world (from the identity fixture) read by 0.52.0 without error.
5. Report v11 lines.
6. Property (shipped seeds 0 to 9 at 512, and the fixtures of 14.3): invariants 1 to 8; determinism and `--threads 1`.
7. Slow suite `floor-slow`: shipped seeds 0 and 1 at 1024 (world cases and identity), seed 3 at 2048.

### 14.2 Reference

`p6_04a_prizes_reference.py` and `p6_07_hooks_reference.py` gain `use_052()` (as `fa_04_orders_reference.py use_041()`): 8.5 with offers, keys, guards and counts; the hook rules 6.1 to 6.5 and A2. A new driver `worldgen/tests/reference/p6_07b_floor_reference.py` imports both: `golden [--check]`, `identity`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]` (every table both references compare), `census` (every target of 12, including the before-and-after figures, recomputing the 0.51.0 floor from the same world), `selfcheck`. Where the spec allows two readings it takes the most literal (P6-04a L-P5).

### 14.3 Fixtures

- `floor-small`: the `prizes-small` world at 512 with `worldgen/tests/data/floor/derive/prizes.toml`: every item chance 0 (no misses, so sources 16 to 19 carry the floor), `floor_findables` 16, `floor_guard` 2.
- `floor-miss`: the same with every item chance 1 per mille and `floor_findables` 6 (misses carry it).
- `hooks-polish`: the `hooks-small` world with its `hooks.toml` plus the five fields at shipped values and `faction_cap` 1.

### 14.4 Golden files

- **New** `worldgen/tests/golden/p6-07b-floor.txt` (fields, keys, grid results, world cases `floor-small` and `floor-miss` 0 to 2 at 512 and shipped 0 and 1 at 1024: counts, the hashes of `dungeon`, `dungeon_prize`, `quest_hook`, `quest_hook_param`, both report blocks, meta lines).
- **New** identity golden `p6-07b-identity.txt` from 0.51.0: shipped 0 and 1 at 1024 and one 1024 seed with F ≥ 4 chosen by census (the test writer records the seed): every `hash --detail` line but `file`, `table meta` and the four tables of 11.1, plus `dungeon` and `dungeon_prize` for the F ≥ 4 world; both history report hashes.
- **Moved by L-M1** (version constants only): every golden carrying the generator version or the world report header, and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`. Beyond that, only the shipped world cases of `p6-04a-prizes.txt` and `p6-07-hooks.txt` may move (shipped seed 0 at 1024 is a floor world; the hook polish moves shipped hooks); any other moved line is a defect. `prizes-small`, `hooks-small` and the test roots keep 0.51.0 rules (no new field).
- **Hash cases**: none added; validation lists which of the twenty-two cases are floor worlds (P6-04a 20.5: `geo-seed-0-512`, `hist-races-elf-orc-1024`, `hist-span-2000-512` had a floor item).

### 14.5 CTest entries

`worldgen-tests-floor` (data, reader, report), `-floor-unit`, `-floor-golden`, `-floor-property`, `worldgen-tests-slow-floor`, `worldgen-cli-tests-floor`; none in an existing entry.

## 15. Viewer

No viewer code. A floor item reads as any lesser item (P6-04a 16: `holds a fine arms of <realm>`), a guard as `, beasts <plural>`; the Hooks tab lists the changed rows. Validation runs the headless check on the check worlds (seed 90, 272, 161, 39 at 512); if a `--expect-hook` key or a witness no longer holds after the polish, the viewer engineer re-picks with `scan_check_worlds.sh` and changes only the options. `headless_check.cmake` must accept the two new report lines.

## 16. Work split

1. Generator engineer: 3, 4, 6, 7, 8, 9, 10 (`sites_prizes.cpp`, `hooks.cpp`, `hooks_templates.cpp`, `site_checks.cpp`, `hook_checks.cpp`, the report, the tuning schemas, the shipped files); 0.52.0.
2. Test writer, separately: 14.
3. Determinism auditor: 13, the key reuse of 8, and that 4.3 scores without extra draws.
4. Validation: the stage gate of `CLAUDE.md`, the census of 12, the identity of 11.1 on seeds 0 to 19.
5. World critic: the sixteen poorest worlds of A and B: do the floor items read as belonging; are the guarded dungeons and the polished hooks better than at 0.51.0.

## 17. Readings for proposals

- **R-7b-1** New meta keys read 0 when missing, so a 0.51.0 world reads under 0.52.0 and no schema bump is needed; the new keys change no table and no code value.
- **R-7b-2** "Findable" is a relic or lesser item prize; caches, hoards, books and chronicles do not count (Paul).
- **R-7b-3** The floor's items come from what each place's history offers: a failed real source first, else the arms of a fallen town, the spoils of a monster's raids, the arms miners left, or the arms of a battle's dead. A place whose history offers nothing gets nothing.
- **R-7b-4** "In dungeons that a quest hook points at" is met by the prize talk hook, which ranks findables first with a cap of 6 above the floor of 4; no new hook.
- **R-7b-5** A guard is a pack of the region's (else the neighbouring regions') dangerous beasts, stored like a den's beasts; never the dead.
- **R-7b-6** A relic cast out is sought by its god's cult, or rumoured in the nearest town; the realm that cast it out does not ask for it.
- **R-7b-7** A faction is named by at most three regular hooks; a road given up gives one hook per ruined town and per event; quiet lairs rank after raiders; lost books oldest first.

**Proposals entry** ("A floor of four findable items, as specified (P6-07b)", filed by the lead): every world holds at least four relics or lesser items in its dungeons; the added items come from the place's own history, are spread over dungeons, regions and origins, lie where the prize-talk hook already points, and an empty dungeon that receives one is guarded by beasts of its region or the next. No schema change (new meta keys read 0 when missing); world report v11. Hook polish as R-7b-6 and R-7b-7. History unchanged.

## 18. Points for the lead

Rulings needed:

1. **Sources 17 to 19** (4.2): new floor-only origins for lairs that raided, ended mines and barrows, so the floor can reach the empty lairs and mines the critic names. Without them only fortresses (16) and misses offer, and FF1 depends on measurement 1.
2. **`faction_cap` 3** against the critic's 2: at 2 the two guilds of learning would cut T23 from 4 rows in many worlds. Choose after measurement 4.
3. **Absent hooks fields read 0** (7.2), contrary to P6-07's convention for its ten fields.
4. **No schema bump** (R-7b-1), as P6-03's precedent; world report v11.
5. **A chance-0 source is never an offer** in 8.5 (8.4 unchanged).
6. **`floor_guard` 2** (neighbouring regions) shipped; 1 if Paul's "of its region" is read strictly.

Measurements to run before approval (200 default worlds at 0.51.0, seeds 0 to 199 at 1024; a sqlite script over the world files or the references):

1. For each world with F < 4: need, and the candidates with an offer, by type (miss with p > 0; 16; 17; 18; 19); any world with fewer offers than need (would give `floor_short`). Also the count of eligible empty lairs whose monsters never raided.
2. For those candidates: guardable by G1, only by G2, not at all; and how many hold an undead inhabitant.
3. Undead share of inhabited dungeons, pooled and per world (type 5; type 1 or 7 with `wake` 2).
4. Regular hooks per faction (giver type 7 or a type-7 parameter): worlds with a faction above 2 and above 3; T23 rows per world with caps 2 and 3.
5. T21 rows dropped by 6.3; T16 rows with raid ≠ 0 at 0.51.0.
6. T1 rows with `cast_out` 1, and how many have a not-ended cult of the artifact's god.

## 19. Questions for Paul

- **Q-P6-07b-1** (design): a relic cast out for its evil is now sought by its dark god's cult (6.1), a `recover` hook whose giver the player may refuse or betray. The alternative is a separate `destroy` quest form given by the realm that cast it out. Recommended: the cult, as specified; a destroy form can come with the runtime's quest steps.

## 20. Deferred

F9 (6.6); F5's bridge requirement (6.3); F7's recent event for T25 (6.5); F8 (claims between trading realms, tribute as a grievance); audit A5; a stored source column for prizes; guards for findables that worlds at or above the floor already hold unguarded.

## Revision notes

- r1 (2026-12-16): first version.
