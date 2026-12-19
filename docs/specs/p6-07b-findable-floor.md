# P6-07b Findable floor and hook polish

Status: **r4, 2026-12-17, as built.** r3 (2026-12-16) was approved by the lead, with the rulings R1 to R7 on r1 and R8 to R10 on r2 worked in; r4 records the code as merged (list in 18.1), the lead ruling L-K1 (6.4), the measured targets (12) and the open items (20). Generator **0.52.0**, schema **28 unchanged** (no DDL, no new code value), world report **v11**, history report v23 unchanged, **no new stream** (165 streams; new keys on stream 165 only), no new site kind, glyph or event kind. Baseline: P6-07 (generator 0.51.0, schema 28, world report v10).

A change spec on P6-04a (`p6-04a-dungeon-prizes.md` r2, "P6-04a" below) and P6-07 (`p6-07-quest-hooks.md` r2 with L-H7, "P6-07" below). Section numbers without a prefix are this spec's. Derivation only: only the stages `sites` and `hooks` change behaviour; no history byte moves.

Why: Paul, 2026-12-16 (proposals, "A floor of four findable items (P6-07b)"): every world holds at least four relics or lesser items in its dungeons; the added ones lie in dungeons a quest hook points at; an empty dungeon that receives one is guarded by beasts of its region, never by more undead; worlds at or above the floor get nothing added; and (on the census of r1) the items should be relics and special items, not only plain arms. With it, the world critic's notes F1, F4, F5, F6 and F7 on P6-07 (`docs/reviews/p6-07-quest-hooks-world-critic.md`). It settles Q-P6-04a-7.

Read: P6-04a 2, 3, 6 to 9, 12, 14, 17, 18, 27 to 29; P6-07 2, 5 to 8, 12, 15, 16; the P6-07 world critic, implementation notes and audit (A1 to A7); the lead's rulings on r1 (R1 to R7, recorded in 18).

## 1. Purpose and scope

Measured on 200 default worlds at 0.50.0 (unchanged at 0.51.0, since P6-07 changes no sites row): findable prizes (`dungeon_prize` kinds 1 and 3) per world have median 4, maximum 31; 26 worlds hold one, 42 two, 25 three (93 under four, 187 items short; counted after 8.4's one item, so F before it, as 2 defines it, leaves need 201: measured, 12). r1's floor, prototyped by the lead, reached 4 in 199 of them, but 198 of its 200 items were arms or armour of quality 1 and 166 of 195 guards were wolves. r2 keeps r1's structure and makes the items come from what the realm had (relics, staves, regalia), with quality, variety of class and guard, and a last resort so that every default world reaches 4.

| Here | Not here |
| --- | --- |
| P6-04a's floor raised from "one item when none" to "at least `floor_findables` (4) findables", spread over dungeons, regions, classes and origins (4) | new prizes in worlds at or above the floor; caches, hoards or books as floor items |
| the realm of record of a fallen town, for the floor only (4.2) | that realm in pass 1's sources 1 and 5 (carried to P6-10, 20) |
| a beast guard for an empty dungeon that receives a floor item (4.6) | undead, drawn monster kinds or named monsters as guards; any history row |
| proof that every floor item is hooked by P6-07's T25 without a change to it (5) | a stored "added" flag or source column; a hook template for floor items |
| hook polish F1, F4, F5, F6, F7 and audit A1 to A4, A7 (6) | F9's new templates (deferred, 6.6) |

## 2. Terms

As P6-04a 2 and P6-07 2, plus:

- **Findable** prize: a `dungeon_prize` row of kind 1 (artifact) or 3 (lesser item). F = the world's findables after P6-04a's pass 1 (P6-04a 3 item 6).
- N = `floor_findables`; **need** = max(0, N − F).
- **Candidate** dungeon: eligible by P6-04a 8.1 (no goal from 7.1 items 1 and 2, not held) with fewer than `lesser_max` lesser rows at the moment of the pick, and a next offer (4.3).
- **Undead** inhabitant: `inhabitant_type` 5; or type 1 (a monster) or 7 (a drawn kind) whose `monster_kind.wake` is 2 (dead).
- **Pure lair**: a dungeon whose site is a history `site` of kind 1 with `settlement` 0. **Raided**: some monster m with `lair_site` = the site (any status) is named in role `monster` by an event of kind `monster_raid` (48); else **quiet**.
- **Floor-only source**: sources 16 to 20 (4.3); never tried by P6-04a 8.1.
- Kinds and values are found by name through the catalogue (`settlement_founded` 3, `civ_seceded` 15, `capital_moved` 17, `monster_raid` 48 and its value `dead`); a missing value reads 0.

## 3. Order of work (amends P6-04a 3)

Items 1 to 6 of P6-04a 3 unchanged. Item 7 (pass 2) becomes:

- `floor_item` 0: no floor.
- `floor_item` 1 and `floor_findables` 0 (or absent): P6-04a 8.4 exactly as at 0.51.0 (every field of 7.1 below is then unread).
- `floor_item` 1 and `floor_findables` ≥ 1: the floor of findables (4) replaces 8.4. Step 1 and step 2 of 8.4 do not run.

Items 8 and 9 (pass 3: lesser goals, prize ids, levels; writing) unchanged: they see the rows and inhabitants pass 2 leaves.

## 4. The floor of findables (new P6-04a 8.5)

### 4.1 When

Only when need > 0. A world with F ≥ N runs nothing here: its `dungeon` and `dungeon_prize` rows are byte-identical to 0.51.0 (invariant 11.1). The floor lays one item per pick, pick k = 1 to need, until need is met or no candidate remains.

### 4.2 What the realm had (R1, R2)

For a realm c ≠ 0 and a year Y:

- **faith(c, Y)**: some `relation` row of kind `faith_of` with `a_type` 7 (faction), `b_type` 3, `b_id` = c, `since` ≤ Y and (`until` NULL or `until` ≥ Y) (in force at Y, the convention of `artifact_checks.cpp`).
- **temple(c, Y)**: some history `site` of kind 6 with `founder_civ` c and `origin_year` ≤ Y (raised by then, whether or not it stood at Y).
- **caster(c, Y)**: the `figure` of role 5 with `civ` c and `office_from` ≤ Y of largest `office_from`, ties smallest id; 0 when none (in office by then, alive or not at Y).
- **capital(s)** for a settlement s: some event of kind `settlement_founded`, `civ_seceded` or `capital_moved` has `event.settlement` = s. (These are the only three paths by which history sets a capital: `peoples.cpp` founding and secession, `capital_moved` in peoples and conflict.)

**Realm of record** rec(s) of a fallen town s (R1), when `floor_realm_of_record` is 1: s.`owner_civ` when ≠ 0; else the `owner_civ` of s's `settlement_census` row of largest `year` among those with `owner_civ` ≠ 0 and `year` ≤ Y_s (Y_s = the year of s.`ruin_event`); else s.`founder_civ`. The census writes a row whenever the owner changes (`engine.cpp`, census step), so this is the last owner the step record saw before the ruin; a town founded and ruined in one step gives its founder. With the field 0, rec(s) = s.`owner_civ` (0 for every ruin of the default worlds, 493 of 493).

**Class draw** (R2) for a source i ∈ {16, 17} at dungeon site `site`, realm c, year Y, repeat index r (4.3): `weighted(draw(K_Z, 2, site, i, r), w)` over the classes with w > 0 in ascending subkind:

| `subkind` | Class | w |
| --- | --- | --- |
| 1 | arms | 1 |
| 2 | armour | 1 |
| 3 | regalia | `floor_regalia_weight` when i = 16 and capital(s), else 0 |
| 4 | relic | `floor_relic_weight` when c ≠ 0 and (faith(c, Y) or temple(c, Y)), else 0 |
| 5 | staff | `floor_staff_weight` when c ≠ 0 and caster(c, Y) ≠ 0, else 0 |

With only arms and armour the list is [1, 1], P6-04a 8.2's "item a/a". The item's `figure` is caster(c, Y) for a staff and 0 for every other class.

### 4.3 Offers

A dungeon d has an ordered list of **offers**; each pick takes d's first offer not yet used. The order is 1 to 4 below, except that a floor-only source 16 or 17 at r = 0 whose class draw gives regalia, relic or staff comes before every other offer of d (R8):

1. **Misses** of d, by (p_i descending, source ascending): an item source i of d's list (P6-04a 8.2, 1 to 15) whose condition held, whose yield draw failed, and whose chance p_i > 0; only when d ended pass 1 with fewer than `lesser_max` lesser rows (so every source was reached). A source of chance 0 is never an offer.
2. **Smithwork of record** (R1), written 5r: d a fallen fortress, s.`owner_civ` = 0 (so pass 1's source 5 did not hold), c = rec(s) ≠ 0 and forge(c) (P6-04a 8.3) exists with an event ≠ 0. Row as source 5 with that c: item a/a by `weighted(draw(K_Z, 2, site, 5, 0), [1, 1])` (unused in pass 1, since source 5 did not yield), `civ` c, `figure` forge's smith, `source_event` forge's event, `quality` 1 + [depth ≥ 2] + [depth ≥ 3], p = `smithwork`. Only when `floor_realm_of_record` is 1.
3. The **floor-only source** of d's kind, when its condition holds (repeat index r = 0):

| i | Where | Condition | Prize | `civ` | `source_event` (Y = its year) | `quality` |
| --- | --- | --- | --- | --- | --- | --- |
| 16 | fallen fortress | always ("arms of the fallen") | class draw, realm rec(s) | rec(s) | s.`ruin_event` | 1 + [s.`kind` ≥ 3 or capital(s)] when `floor_quality` 1, else 1 (R10) |
| 17 | raided pure lair | x = the largest id of a 48 naming in role `monster` a monster with `lair_site` = the site; m = x's monster | class draw, realm c = x's `civilization` participant ("spoils of its raids") | c | x | 1 + [`floor_raid_dead` ≥ 1 and dead(x) ≥ `floor_raid_dead`] + [`floor_raid_count` ≥ 1 and raids(m) ≥ `floor_raid_count`] |
| 18 | mine (not held, so ended) | always ("arms the miners left") | item a/a | the mine's `founder_civ` | as source 8: the mine's 93 of largest id, else its `origin_event` | 1 |
| 19 | barrow (kind 12) | always ("arms of the battle's dead") | item a/a | 0 | the barrow's `origin_event` | 1 |
| 20 | quiet pure lair | `floor_last_resort` ≥ 1 (R6; "arms of one who sought the beast and did not return") | item a/a | 0 | origin(L) below | 1 |

   dead(x) = x's value `dead`; raids(m) = the number of 48 events naming m in role `monster`. origin(L) for the lair site L: the `born_event` of the monster L.`monster` when that monster exists, else of the monster of smallest id with `lair_site` L, else L.`origin_event`. The history reader guarantees that every monster's `born_event` is a recorded event that names it (`monster_tables_problem`: `monster_appeared`, `undead_rose`, `divine_monster` or `deep_woken` of year `born`), so origin(L) is non-zero whenever the lair has a monster; the third fallback covers hand-made worlds only.
4. **Repeats** (R6), only when `floor_last_resort` is 2 and d has a floor-only source of step 3: that source again with repeat index r = 1, 2, … (the number of floor items of that source already in d). The row is step 3's with the draw `(2, site, i, r)` in place of `(2, site, i, 0)`; `civ`, `figure` (the same caster for a staff), `source_event` and `quality` are those of r = 0.

"Item a/a" is `weighted(draw(K_Z, 2, site, i, r), [1, 1])`. The keys (2, site, 16 to 20, r ≥ 0) are used by nothing else in this mode (8.4's (2, site, 16, 0) does not run). An offer whose `source_event` would be 0 is not an offer (audit A1, so T25 can always name the row). Sanctums (11) and the tombs of rulers (13) and casters (14) yield items at chance 1000 and have no floor-only source; dens and fallen temples hold an artifact and are never eligible. A pure lair whose monster has a hoard has a hoard goal and is never eligible (P6-04a 8.1).

The **prospective item** of d is its next offer's row, computable before the pick since every draw is keyed. Its **source** for 4.4 is i (5 for 5r).

### 4.4 The pick

For pick k, every candidate d is scored by the key below, compared lexicographically; the smallest wins. Candidates are visited in ascending site id with a strict `<`, so the smallest site id wins a full tie. "Laid" means laid by this floor at an earlier pick.

| # | Term (smaller is better) | Serves |
| --- | --- | --- |
| k1 | items laid in d | at most one per dungeon while another candidate exists; second items last (R6) |
| k2 | [the prospective source is 20] | quiet lairs only when no other first item is left (R6) |
| k3 | [the prospective `source_event` equals that of an item laid] | the same event never twice at equal k1, k2 (R4) |
| k4 | [d's inhabitant is undead] | no added prize behind the dead while another exists (F3) |
| k5 | items laid in d's `region` | not all in one region |
| k6 | items laid with the prospective `subkind`, plus 1 when it is arms or armour (1 or 2) | variety of class, a rarer find before a first blade (R4, R9) |
| k7 | items laid with the prospective source | variety of origin (R4) |
| k8 | [d holds a findable] (from pass 1 or this floor) | spread over new places |
| k9 | [d is not guardable] (0 for every d when `floor_guard` is 0) | a guard can be given |
| k10 | [d holds any prize] | prefer an empty dungeon |
| k11 | offer tier: 0 miss, 1 smithwork of record, 2 sources 16 to 20 and repeats | a failed real source is the better story |
| k12 | −p_i for a miss or 5r, 0 otherwise | P6-04a 8.4's "highest chance" |

**Guardable**: `inhabitant_type` ≠ 0 and not undead; or `inhabitant_type` 0 and the pool of 4.6 is not empty. An inhabited, non-undead dungeon with no goal ranks as an empty one would at k9 and loses only at k10.

### 4.5 Laying

The chosen d takes its prospective item. For a miss or 5r, d's lesser rows are recomputed with that source forced to yield (no yield draw for it; 5r with c = rec(s); every other draw with its normal key), as 8.4 step 1, so the row takes its source-code place. For sources 16 to 20 the row is appended: d's lesser rows are those of sources 1 to 15 in source-code order, then its floor-only rows by ascending r. d had fewer than `lesser_max` rows before the pick, so no earlier row is dropped. When no candidate remains, the floor stops; the shortfall is `prizes.floor_short`.

### 4.6 The guard (Paul: "beasts of its region as guards, not more undead"; R5)

When `floor_guard` ≥ 1 and the chosen d has `inhabitant_type` 0, at the pick that lays its first floor item. R = d's region; a beast b **qualifies** with weight w_R(b) = count × menace (`checked_mul`) when `menace` ≥ `den_menace_min` and count > 0 (count of the beasts of R at E, P6-04a 2); its **neighbour weight** w_N(b) = Σ over the neighbouring regions of R (P6-04a 2, ascending region) of the same product (`checked_add`), counting only regions where b qualifies. **Given** = the set of beasts this floor has already set as a guard.

The first non-empty group of the four, in this order, gives the guard by `weighted(draw(K_Z, 4, site, 0, g), weights)` over its beasts in ascending beast id:

| g | Group | Weight | Only when |
| --- | --- | --- | --- |
| 0 | w_R > 0, not given | w_R | `floor_guard` ≥ 1 |
| 1 | w_N > 0, not given | w_N | `floor_guard` 2 |
| 2 | w_R > 0, given | w_R | `floor_guard` ≥ 1 |
| 3 | w_N > 0, given | w_N | `floor_guard` 2 |

Result: `inhabitant_type` 6, `inhabitant` the beast id ("a pack come down from the next valley" for g 1 and 3); the beast joins Given. No group: stays 0, `prizes.floor_unguarded` +1. The pool of 4.4 is the union of the allowed groups. Never type 5 or 7, never an undead kind; no `beast_population` or `monster` row is written. A dungeon that already has an inhabitant keeps it; a dungeon taking a second floor item is not re-guarded.

### 4.7 Goals and levels

Unchanged rules, applied in pass 3: the lesser goal is the dungeon's lesser row of smallest prize id (P6-04a 7.1 item 3), so a floor item in an empty dungeon becomes its goal (5) and one beside a cache of smaller source leaves the cache as goal; levels by P6-04a 9 (a guard adds a level to a fortress, a lair or a barrow).

As built: a barrow's levels keep the as-built P6-04 rule, 1 + [dead ≥ 2 × `barrow_min_dead`] + [inhabited], with no goal term (P6-04a 9's table differs from the code), so a barrow's new floor goal adds no level; its guard does.

### 4.8 Counts

`prizes.floor_added` (items laid), `prizes.floor_short` (= max(0, N − findables after the floor)), `prizes.floor_guarded` (a group gave a guard), `prizes.floor_unguarded`. `prizes.floor_applied` = 1 exactly when `floor_added` > 0.

## 5. Why every floor item is hooked

The sites stage runs before `hooks`, so the floor cannot read hooks; the direction is settled from the hooks side, with no change to P6-07's T25.

**Claim.** With T25's shipped cap κ = 6 ≥ N = 4: (a) in every world, the dungeons holding a findable that a hook points at number at least min(D_f, κ), D_f the world's number of dungeons holding a findable; (b) in every world the floor touched, every findable lies in a dungeon a hook points at; (c) every world has at least min(F_after, 4) findables in hooked dungeons.

**Proof.** T25's candidates are the prize dungeons no row of T1 to T24 points at, ranked (q, −worth, site) with q = 0 for a dungeon whose best prize is a findable (P6-07 6.2). Every floor item is a kind-3 row, whatever its class, so a dungeon holding one has q = 0, and every other prize dungeon q ≥ 1. So T25 keeps the unhooked findable dungeons first, up to κ, and the findable dungeons hooked number at least min(D_f, κ): (a). The floor lays exactly need items or stops short, so F_after ≤ N; each findable dungeon holds at least one findable, so D_f ≤ F_after ≤ N ≤ κ (second items in one dungeon only lower D_f), and all are hooked: (b). If D_f ≤ κ all findables are hooked; else at least κ ≥ 4 hooked dungeons each hold one: (c). Every floor row has `source_event` ≠ 0 (4.3: 5r by its condition, 20 by origin(L), the others by the A1 rule), so T25 can name it. The one exception is a T25 candidate dropped because no standing settlement exists (P6-07 5.2), which leaves the world with no hook at all. ∎

No rank or cap changes. The faction cap (6.4) never touches T25, and the hook polish only removes rows of T1 to T24, which can only add T25 candidates. A hand-made data root with a T25 `cap` below N loses (b); the report line `findable_prizes_hooked` (10) shows it.

## 6. Hook polish (amends P6-07 6.2 and 7.1)

Each rule is behind a new optional field of `derive.hooks` (7.2); an absent field gives the 0.51.0 rule.

### 6.1 F1 (another giver)

When `relic_cast_out_cult` is 1 and T1's `cast_out` parameter is 1 (the open holding's event is a 119), T1's natural giver is (7, f), f the smallest `faction` id of kind 1 (a cult) with `god` = a.`god`, a.`god` ≠ 0, and `ended_year` NULL (hidden cults included). None: the fallback N(place, 0) with `fallback` 1. Template, form (`recover`), target and parameters are unchanged. Reading H-R16: a relic a realm cast out because it saw the evil in it is sought by the cult of its dark god (or, failing one, rumoured in the nearest town); the realm never asks for it back. Decided by the lead (Q-P6-07b-1 closed, 19).

### 6.2 F4 (ranks last)

When `lair_raid_first` is 1, T16's rank is ([raid = 0], d², m) in place of (d², m): a lair that raided the giving town ranks before every quiet lair.

### 6.3 F5 (one per ruin, one per event)

When `road_one_per_ruin` is 1, T21's candidates, after duplicates (P6-07 5.6) and sorted by rank, are walked in rank order before the cap: the **ruin** of a candidate is the end (`from_settlement` or `to_settlement`) that does not stand, 0 when both stand. A candidate is dropped when its ruin ≠ 0 and an earlier kept T21 candidate has the same ruin, or when an earlier kept one has the same event. Dropped candidates count in `hooks.capped`. Then the cap (3).

### 6.4 F6 (a cap per faction)

When `faction_cap` ≥ 1: the **factions of a row** are its giver when `giver_type` is 7, plus the value of every parameter of type 7 (T8 to T10 `faction`, T14 `order`), as a set. In 7.1, templates are capped in number order (1 to 24, then 25) as now; within template n, candidates are walked in rank order and one is kept when fewer than `cap` rows of n are kept and, for each of its factions, fewer than `faction_cap` regular rows of templates ≤ n already name it. A candidate refused for a faction counts in `hooks.capped`, and the walk continues to the next candidate. Floor rows (P6-07 7.2) ignore it. Shipped 3 (accepted by the lead: 14 factions above it in 20 worlds, 17 hooks cut; 2 would cut 39).

**L-K1** (lead ruling, r4): accepted as built. Since templates are walked in number order, a faction already named three times by lower templates loses a later template's only row. Over 200 default worlds `cult_exiles` falls from 38 to 30 worlds, `hidden_cult_sanctum` from 42 to 40 and `hidden_cult_town` from 85 to 84; no other template loses a world, and the cult is still the subject of three hooks. Carried to P6-10: one row of each template before a second one. A T25 candidate refused for a faction is not a row, so the hooks floor may still take it (T25 rows name no faction). The exemption of floor rows never fires in 200 default worlds (no `quest_hook` row has `floor` 1), and its test (grid `fcap`) cannot make the floor add a row.

### 6.5 F7 (books oldest first)

When `books_oldest_first` is 1, T23's rank is (event year ascending, event id ascending), and T23's duplicates rule (P6-07 5.6) keeps the candidate with the smallest event id.

### 6.6 F9 (deferred)

Buried or enshrined relics and blighted woods each need a new template (catalogue entry, data file, `HOOK_TEMPLATE_COUNT`, new `quest_template` rows in every world, the report's `by_template` width, H2, the viewer's witnesses, a `land_mark` input). A stage of its own; to P6-10's triage.

### 6.7 Audit advisories (P6-07 audit)

| # | Verdict | Change |
| --- | --- | --- |
| A1 | taken | T25 takes its event through the same rule as every template: a prize whose `source_event` does not resolve drops the candidate (`hooks.skipped` +1). No byte moves today. |
| A2 | taken | T1 with prize site 0: when the holding's `region` does not resolve, skip (`hooks.skipped` +1); H4 checks such a row's `region`, `x`, `y` against the open holding. No byte moves today. |
| A3 | taken | `check_hooks_input(const HooksInput&)`: an O(n) pass beside `check_place_world`, run before the first lookup by the stage and the reader, refusing a span out of key order (`hooks: input <table> rows are not in key order`; tables `figure`, `faction`, `monster`, `monster_kind`, `artifact`, `artifact_holding` (grouped by artifact), `artifact_kind`, `book`, `region`, `race`, `god`, `road`, `dungeon`, `dungeon_prize`, `spellbook`, `event_value`); the reader returns it as `quest_hook: hooks: …`. |
| A4 | taken (text) | P6-07 4.2 R2 reads "h live and cap(h) ≠ 0", as built. |
| A5 | deferred | unreachable (annals pass `plunder` 0); with P6-10. |
| A6 | none | by design. |
| A7 | taken | the `hooks.` prefix is stripped by a checked comparison; a key without it is a `FatalError`. |

## 7. Tuning

### 7.1 `derive.prizes` (P6-04a 10), ten fields appended after `floor_item`

All optional; absent reads 0. Every field but `floor_findables` is read only when `floor_findables` ≥ 1.

| Field | Type | Shipped | Meaning (0: off) |
| --- | --- | --- | --- |
| `floor_findables` | int(0, 16) | 4 | N of 4; 0: P6-04a 8.4 (the 0.51.0 rule) |
| `floor_guard` | int(0, 2) | 2 | 4.6: 1 groups 0 and 2, 2 all four |
| `floor_realm_of_record` | int(0, 1) | 1 | rec(s) and 5r (4.2, 4.3) |
| `floor_relic_weight` | int(0, 1000) | 3 | class weight of relics (4.2) |
| `floor_staff_weight` | int(0, 1000) | 3 | class weight of staves |
| `floor_regalia_weight` | int(0, 1000) | 4 | class weight of regalia (source 16) |
| `floor_quality` | int(0, 1) | 1 | source 16's two quality steps |
| `floor_raid_dead` | int(0, 1000000) | 60 | source 17's step on the raid's dead |
| `floor_raid_count` | int(0, 1000) | 10 | source 17's step on the monster's raids |
| `floor_last_resort` | int(0, 2) | 2 | 1 quiet lairs (source 20); 2 also repeats |

The bounds 60 and 10 are the lead's, from the deciles of the 97 source-17 items of r1's prototype (dead: 6 15 24 31 42 52 56 63 70 91 240; raids: 1 1 2 3 3 4 5 7 8 10 28), aiming at a third to a half of items at quality 2 or more and quality 3 rare (FF11). 45 fields. The canonical encoding includes the defaults of absent fields (P6-04a 10). The copies in the test roots carry none of the ten. `PrizesTuning{}` equals the shipped file.

### 7.2 `derive.hooks` (P6-07 8.2), five fields appended after `floor_templates`

| Field | Type | Shipped | Absent | Rule |
| --- | --- | --- | --- | --- |
| `relic_cast_out_cult` | int(0, 1) | 1 | 0 | 6.1 |
| `lair_raid_first` | int(0, 1) | 1 | 0 | 6.2 |
| `road_one_per_ruin` | int(0, 1) | 1 | 0 | 6.3 |
| `faction_cap` | int(0, 1000) | 3 | 0 (no cap) | 6.4 |
| `books_oldest_first` | int(0, 1) | 1 | 0 | 6.5 |

Fifteen fields. These five read **0 when absent**, unlike the ten of P6-07 (accepted by the lead). `HooksTuning{}` equals the shipped file. Test-root copies of `hooks.toml` are not changed.

## 8. Schema, meta, streams and inputs

- **No DDL change and no new code value**: schema stays 28. Floor sources are not stored; inhabitant type 6, goal type 5 and item subkinds 1 to 5 exist since schema 25.
- **Meta keys**, written in key order with the existing ones in every world that runs the stage: `prizes.<field>` for the ten fields of 7.1, `prizes.floor_added`, `prizes.floor_short`, `prizes.floor_guarded`, `prizes.floor_unguarded`; `hooks.<field>` for the five of 7.2. **A missing new key reads as 0** (as `routes.shared_ground`); a present one must be canonical and in range, else `meta_value_invalid`. So a 0.51.0 world passes every 0.52.0 reader check (the recomputation runs the 0.51.0 rules) and no schema bump is needed (R-7b-1).
- **Streams**: none new. Stream 165 `derive.sites.prize` gains (2, site, 5, 0) for 5r, (2, site, 16 to 20, r) for floor items and (4, site, 0, g), g 0 to 3, for the guard. No 0.51.0 draw moves: w0 4 and sources 17 to 20 were unused, (2, site, 5, 0) is drawn in pass 1 only when source 5 yields (never with `owner_civ` 0), and a floor candidate is never a tenant-rule site (it holds no artifact), so (3, site, …) is untouched.
- **Inputs**: none added. `SitesInput` already holds every row the new rules read: `settlement_census` (rec), `relations` (all rows, so `faith_of`), `sites` (temples, lairs), `figures` (casters), `events` with their `settlement` column (capitals), `event_participants` and `event_values` (raids), `monsters` (origin). `sites_input_from` and `sites_input_of` fill all of them.
- **Library**: `SOURCE_RAID_SPOILS` 17, `SOURCE_MINERS_ARMS` 18, `SOURCE_BATTLE_DEAD` 19, `SOURCE_SEEKERS_ARMS` 20, `FLOOR_GUARD_NONE` 0, `_REGION` 1, `_NEIGHBOURS` 2, `FLOOR_LAST_NONE` 0, `_QUIET` 1, `_REPEAT` 2; `PrizesTuning` gains ten members; `SitesResult` and `PrizeOutcome` gain the four counts. `lesser_prizes_of` still knows nothing of either floor. `HooksTuning` gains five members.

## 9. Reader checks

### 9.1 `site_tables_problem` (amends P6-04a 14)

- **F1** amended: `floor_added`, `floor_applied`, `floor_guarded` and `floor_unguarded` (checked in this key order, so `floor_added` is named first) are > 0 only with `prizes.floor_item` 1 (`meta: prizes.<key> is <v> while prizes.floor_item is <w>`).
- **F2** amended: `prizes.floor_applied` equals [recomputed `floor_added` > 0] under 8.5, or the 8.4 recomputation when `floor_findables` is 0.
- **F3** new, after F2: the four counts equal the recomputation (`meta: prizes.<key> is <v> and does not fit the prizes`), in key order.
- **D2** amended: inhabitants as P6-04a 6, then the guard 4.6 for the dungeons the recomputed floor chose (first match).
- **D3**, **D4**, **P4**, **P5**: unchanged text; the recomputation includes 8.5 with the tuning from meta.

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

Other lines unchanged. A 0.51.0 world printed by 0.52.0 shows `0/0/0/0`.

## 11. Invariants (every seed)

1. **Identity** (hard): every table except `meta`, `dungeon`, `dungeon_prize`, `quest_hook` and `quest_hook_param` is byte-identical to 0.51.0; both history reports identical but for `generator_version`. In a world with F ≥ N, `dungeon` and `dungeon_prize` are identical too. As built: P6-07's identity golden is not re-recorded; its thin world `roads-sea` seed 8 at 512 is a floor world, so the tests that compare against it (`-hooks-golden`, `-spellbooks-golden`, `-ferries-golden`) drop its three lines (`dungeon`, `dungeon_prize`, `[derived_sites]`) on both sides, and this stage's golden holds them (14.4).
2. **The floor** (hard with shipped tuning): findables after the floor ≥ N unless `floor_short` > 0, and `floor_short` > 0 only when no candidate (repeats included) remained.
3. **Hooked** (hard with shipped data): 5's (a) to (c).
4. **The pick** (hard): every pick is the minimum of 4.4's key over the candidates of that pick. Consequences checked directly: no dungeon takes a second floor item while a candidate with none had an offer; no source-20 item while a candidate with none had an offer of another source; no two floor items share `source_event` while a candidate at the same k1 and k2 without that repeat existed.
5. **Guards** (hard): every floor dungeon that had `inhabitant_type` 0 has type 6 after the floor unless `floor_guard` is 0 or no group applied (`floor_unguarded`); no beast is given twice while an allowed group 0 or 1 beast of that dungeon was not given; the floor writes no type other than 6; the undead count of the world is unchanged by the floor.
6. **Origins** (hard): every floor item has `source_event` ≠ 0 and a condition of 4.3 that holds; `quality` in 1 to 3 for 5r, 16 and 17, 1 for 18 to 20; `subkind` 3 only from source 16 with capital(s), 4 only with faith or temple, 5 only with a caster and then `figure` = caster(c, Y), else `figure` 0 (5r: the smith); a source-16 item's `civ` is rec(s).
7. **Hook polish** (hard with shipped tuning): no T1 row with `cast_out` 1 has a giver of type 3; no two T21 rows share a ruin or an event; no faction is named by more than `faction_cap` regular rows; T23 rows are the oldest eligible copies after the faction cap.
8. P6-04a 17 items 2 to 7 and 9, and P6-07 15 items 2 to 8, still hold.

## 12. Targets

1024 defaults, A seeds 0 to 99, B 100 to 199; 2048 seeds 0 to 9 reported. Measured (r4) by the references' census in validation (`docs/reviews/p6-07b-findable-floor-validation.md`); 0 invariant failures in 200 worlds by both censuses.

| # | Target | Bound | Basis | Measured: A / B / pooled | Verdict |
| --- | --- | --- | --- | --- | --- |
| FF1 | poorest world | at least 4 findables and `floor_short` 0 in every default world (hard) | Paul; R6 | below 4: 0 / 0 / 0; short: 0; exactly 4: 23 / 15 worlds | met |
| FF2 | items added | the worlds with F < 4 at 0.51.0 receive exactly need each; worlds changed in `dungeon`/`dungeon_prize` = exactly those | census | floor worlds 45 / 48 / 93, items 93 / 108 / 201 = need in each (r3's 187 was an estimate that counted 8.4's item, 14 worlds); no other world changed | met |
| FF3 | hooked | 100% of floor items in a dungeon a hook points at (hard, 5 (b)); every default world at least min(F, 4) findables hooked (hard, 5 (c)) | 5 | 93 / 108 / 201 of 201; no world below | met |
| FF4 | guarded | at least 95% of floor dungeons that were empty end guarded (pooled); groups 0 to 3 and none reported | r1 census: 195 of 196 | 100% / 99.1% / 99.5% (197 of 198); g0 130, g1 42, g2 21, g3 4, none 1 | met |
| FF5 | inhabited share | dungeons with an inhabitant, pooled: before and after reported | proposals entry | 611 → 702 of 3,350 / 587 → 693 of 3,182 / 1,198 → 1,395 of 6,532 | reported |
| FF6 | undead share | undead among inhabited dungeons, pooled: after ≤ before (hard: 11.5) | critic F3 | 529 unchanged; 44.2% → 37.9% | met |
| FF7 | spread | floor items in at least min(need, regions with a candidate) distinct regions in every floor world; share by source reported | | misses 0; by source 16: 105, 17: 62, 18: 2, 20: 1, 5r: 31 | met |
| FF8 | second items | worlds that needed source 20 or a repeat listed by seed | R6 | seed 25 only (one source-20 item, no repeat) | as expected |
| FF9 | class (R7) | arms and armour at most 45% of floor items where history offers another class; the five classes reported | R7 | 28.0% / 32.4% / 30.3% (61 of 201); arms 31, armour 30, regalia 42, relic 48, staff 50 | met |
| FF10 | guard kinds (R7) | no one beast kind above 60% of the floor's guards, pooled | R7 | wolves 57.1% / 54.7% / 55.8% (110 of 197) | met |
| FF11 | quality (R7) | quality 2 or more in at least a third of floor items, pooled; quality 3 reported, a note above 15% | R7, R3 | 65.6% / 52.8% / 58.7%; quality 3 1.5% | met |
| HP1 | F1 | no T1 cast-out row given by a realm (hard); cult vs fallback reported | 6.1 | realm 0; cult 34 / 39 / 73, fallback 27 / 17 / 44 (cult 62%) | met |
| HP2 | F4 | T16 rows citing a raid: before and after reported; HK7 still holds | 6.2 | 17.7% → 17.7% / 21.6% → 21.6% / 19.5% → 19.5% (r3's "before 16%" was not the census's recomputation); the T16 cap does not bind, so no kept row moves | reported |
| HP3 | F5 | no world with two T21 rows from one ruin or event (hard); T21 rows per world reported | 6.3 | no sharing; median 3, max 3 | met |
| HP4 | F6 | largest number of regular rows naming one faction ≤ 3 (hard); worlds where the cap removed a row reported | 6.4 | 3 / 3 / 3; cap cut a row in 52 / 49 / 101 worlds (L-K1) | met |
| HP5 | F7 | median age (E − year) of T23 rows before and after reported | 6.5 | 948 → 1,582 / 855 → 1,574 / 875 → 1,576 (r3's "before 1,349" was not the recomputation) | reported |
| HP6 | P6-07 targets | HK1 to HK10 and CH1 to CH3 hold as measured at 0.51.0 (HK1 min 10, HK4 min 4 templates, HK9 min(P, 6) hard) | P6-07 16 | hooks min 10 / 11 / 10 (seed 25), median 23.5, max 46; templates min 5; HK2 floor 0 worlds; HK9 63.1%, no world below; CH3 27.5% (at its bound in A, as at 0.51.0) | met |
| SZ | cost | `generate` +0.1 s processor time at most at 1024; file size unchanged | | seed 0 with the new fields 0 and shipped: 25.61 s both; median 26.75 s over 200; file size identical in all 200 | met |

**Poorest world** (Paul's principle), by seed, A / B: fewest findables 4 (23 / 15 seeds); fewest hooked 4 (the same); fewest of a class other than arms and armour 0 (seeds 25, 47 / 173); fewest inhabited dungeons 2 (seed 93) / 1 (seed 100); fewest hooks 10 (seed 25) / 11 (seed 115); fewest templates 5. At 2048 (seeds 0 to 9) findables are 9 to 30 and no floor is needed.

## 13. Determinism

- Integers only: weights by `checked_mul`/`checked_add`; no floating point.
- Every choice is keyed (stream 165) or a total order: offers by (p desc, source asc), then 5r, the floor-only source, repeats by r; picks by 4.4's key over ascending site with strict `<`; beasts in ascending id; neighbouring regions from P6-04a's sorted, de-duplicated border vector, summed in ascending region; Given as a `std::set<std::int64_t>`.
- rec(s): the census rows are sorted by (settlement, year) (primary key); a binary search finds s's run, scanned backwards. faith, temple and capital are existence tests (order-free); caster by (office_from desc, id asc).
- The prospective item is computed from keyed draws only, so scoring draws nothing that laying would not draw identically; the per-pick counts (k1, k5 to k7) and the set of laid events are sorted maps keyed by id.
- Hook rules: faction sets as sorted vectors; T21's seen ruins and events as `std::set<std::int64_t>`; all walks in rank order after `stable_sort` on a total key.
- E as before (P6-04a 29 item 2).

## 14. Tests, reference and golden values

### 14.1 Tests (test writer, from this spec alone)

1. Data: the ten prizes fields and five hooks fields, bounds, absent = 0 giving the 0.51.0 rows, shipped values, `PrizesTuning{}` and `HooksTuning{}` equal the shipped files.
2. Grids (`worldgen/tests/data/floor/grids.txt`): F = N − 1, N, N + 1 (nothing at N); rec(s) from `owner_civ`, from the last non-zero census row (a later census row of owner 0 ignored, a row after Y_s ignored), from `founder_civ`, and with `floor_realm_of_record` 0; faith at `since` = Y, `until` = Y and `until` = Y − 1; a temple raised at Y and at Y + 1; a caster with `office_from` Y and Y + 1, two casters (largest `office_from`, then smallest id); capital by each of the three event kinds; each class weight 0; quality steps at 59/60 dead and 9/10 raids, and each step's field 0; each offer type (a miss, 5r, sources 16 to 20, a repeat, a chance-0 source not offered, an event-0 offer refused, a hoard lair not eligible); `floor_last_resort` 0, 1, 2; each key k1 to k12 deciding a pick, and the site-id tie; `lesser_max` reached; `floor_short`; guard groups 0 to 3 under `floor_guard` 1 and 2 and the no-guard case; an inhabited non-undead dungeon not re-guarded; goals (item goal in an empty dungeon, cache kept beside an item) and levels.
3. Hooks: 6.1 with a cult, a hidden cult, an ended cult, god 0; 6.2 ranks; 6.3 a shared ruin, a shared event, both ends standing; 6.4 a faction as giver and as parameter, the walk passing to the next candidate, floor rows exempt, cap 0; 6.5 rank and duplicates; A1 to A3 and A7 on corrupt inputs with exact messages; each field 0 reproducing the 0.51.0 rows.
4. Reader: F1 to F3, D2, C1 with missing keys, H4 for A2, on corrupt copies with exact first errors; a 0.51.0 world (from the identity fixture) read by 0.52.0 without error.
5. Report v11 lines.
6. Property (shipped seeds 0 to 9 at 512, and the fixtures of 14.3): invariants 1 to 8; determinism and `--threads 1`.
7. Slow suite `floor-slow`: shipped seeds 0, 1 and 25 at 1024 (world cases and identity), seed 3 at 2048.

### 14.2 Reference

`p6_04a_prizes_reference.py` and `p6_07_hooks_reference.py` gain `use_052()` (as `fa_04_orders_reference.py use_041()`): 8.5 with rec, classes, offers, keys, guards and counts; the hook rules 6.1 to 6.5 and A2. A new driver `worldgen/tests/reference/p6_07b_floor_reference.py` imports both: `golden [--check]`, `identity`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]`, `census` (every target of 12, with the before-and-after figures, recomputing the 0.51.0 floor from the same world), `selfcheck`. Where the spec allows two readings it takes the most literal (P6-04a L-P5). The lead's prototype of r1 (`lead-floor-proto.py`, patching `floor_item` of `p6_04a_prizes_reference.py`) is a starting point, not a reference.

### 14.3 Fixtures

- `floor-small`: the `prizes-small` world at 512 with `worldgen/tests/data/floor/derive/prizes.toml`: every item chance 0 (no misses, so 5r and sources 16 to 20 carry the floor), `floor_findables` 16 (so quiet lairs and repeats are reached), the other fields shipped.
- `floor-miss`: the same with every item chance 1 per mille and `floor_findables` 6 (misses carry it).
- `hooks-polish`: the `hooks-small` world with its `hooks.toml` plus the five fields at shipped values and `faction_cap` 1.

### 14.4 Golden files

- **New** `worldgen/tests/golden/p6-07b-floor.txt` (fields, keys, grid results, world cases `floor-small` and `floor-miss` 0 to 2 at 512 and shipped 0, 1 and 25 at 1024: counts, the hashes of `dungeon`, `dungeon_prize`, `quest_hook`, `quest_hook_param`, both report blocks, meta lines).
- **New** identity golden `p6-07b-identity.txt` from 0.51.0: shipped 0 and 1 at 1024 and one 1024 seed with F ≥ 4 chosen by census (the test writer records the seed): every `hash --detail` line but `file`, `table meta` and the four tables of 11.1, plus `dungeon` and `dungeon_prize` for the F ≥ 4 world; both history report hashes.
- **Moved by L-M1** (version constants only): every golden carrying the generator version or the world report header, and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`. Beyond that, only the shipped world cases of `p6-04a-prizes.txt` and `p6-07-hooks.txt` may move; any other moved line is a defect. `prizes-small`, `hooks-small` and the test roots keep 0.51.0 rules.
- **Hash cases**: none required; validation lists which cases are floor worlds.

As built (r4):

- The identity golden holds shipped 0, 1 and **5** at 1024 (seed 5 has F = 12, the first F ≥ 4 seed), and keeps the `schema` line.
- P6-07's identity golden is not re-recorded: the `-hooks-golden`, `-spellbooks-golden` and `-ferries-golden` tests drop the three lines of the thin `roads-sea` seed 8 world at 512 (`dungeon`, `dungeon_prize`, `[derived_sites]`) on both sides (11.1).
- Re-recorded from their references only (L-M1; `STAMP_052`, `use_052`, `--052`): `p3-01-data`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p6-02-roads`, `p6-06a-ferries`, `p6-07-hooks` (constants, the five new fields, shipped cases), `p6-04a-prizes` (constants, the ten fields, report lines, shipped 0 and 1 at 1024); `p0-`, `p1-`, `p3-worlds.txt` and the pinned hashes of `db_determinism_test.cpp`, `stages_pipeline_test.cpp` and `history_report_v3_test.cpp`. The ferry root's `derive/hooks.toml` and `prizes.toml` are copies of `game/data/derive/`; the other test roots keep the 0.51.0 files.
- **Hash case added** by validation: `p6-hooks-1024` (seed 85 at 1024; F = 5, no floor item, holds T9 and T12), the 23rd case of `world-hashes.sh`. Four other cases are floor worlds: `fa-orders-exile-1024` (2 added), `hist-dense-1024` (3), `hist-races-elf-orc-1024` (4), `hist-span-2000-512` (4).

### 14.5 CTest entries

`worldgen-tests-floor` (data, reader, report), `-floor-unit`, `-floor-golden`, `-floor-property`, `worldgen-tests-slow-floor`, `worldgen-cli-tests-floor`; none in an existing entry. As built: the engineer's `p6_07b_engineer_test.cpp` runs in `worldgen-tests-other`; 181 default entries.

## 15. Viewer

No viewer code. A floor item reads as any lesser item (P6-04a 16: `holds a fine relic of <realm>`), a guard as `, beasts <plural>`; the Hooks tab lists the changed rows. Validation runs the headless check on the check worlds (seed 90, 272, 161, 39 at 512); if a `--expect-hook` key or a witness no longer holds, the viewer engineer re-picks with `scan_check_worlds.sh` and changes only the options. `headless_check.cmake` must accept the two new report lines.

As built: the check accepts the new lines unchanged (it reads layers and the history report). The witness of `hidden_cult_sanctum` moved: seed 90 lost its only T9 row to the faction cap (L-K1, 6.4: F1 gives two T1 rows to the same cult, which T8 already names), so seed 90 no longer expects it and seed 272 does. No other check changed.

## 16. Work split

1. Generator engineer: 3, 4, 6, 7, 8, 9, 10 (`sites_prizes.cpp`, `hooks.cpp`, `hooks_templates.cpp`, `site_checks.cpp`, `hook_checks.cpp`, the report, the tuning schemas, the shipped files); 0.52.0.
2. Test writer, separately: 14.
3. Determinism auditor: 13, the key reuse of 8, and that 4.4 scores without extra draws.
4. Validation: the stage gate of `CLAUDE.md`, the census of 12, the identity of 11.1 on seeds 0 to 19.
5. World critic: the sixteen poorest worlds of A and B: do the floor items read as belonging (a relic of the realm's faith, a staff of its caster, the regalia of a fallen capital); are the guarded dungeons and the polished hooks better than at 0.51.0.

## 17. Readings for proposals

- **R-7b-1** New meta keys read 0 when missing, so a 0.51.0 world reads under 0.52.0 and no schema bump is needed.
- **R-7b-2** "Findable" is a relic or lesser item prize; caches, hoards, books and chronicles do not count (Paul).
- **R-7b-3** The floor's items come from what each place's history offers: a failed real source first, else the smithwork of the town's last realm, the arms or treasures of a fallen town, the spoils of a monster's raids, the arms miners left, the arms of a battle's dead; as a last resort the arms of one who sought a quiet beast, then a second item in a place already used.
- **R-7b-4** "In dungeons that a quest hook points at" is met by the prize talk hook, which ranks findables first with a cap of 6 above the floor of 4; no new hook.
- **R-7b-5** A guard is a pack of the region's (else the neighbouring regions') dangerous beasts, a kind not yet used by the floor first; never the dead.
- **R-7b-6** A relic cast out is sought by its god's cult, or rumoured in the nearest town; the realm that cast it out does not ask for it.
- **R-7b-7** A faction is named by at most three regular hooks; a road given up gives one hook per ruined town and per event; quiet lairs rank after raiders; lost books oldest first.
- **R-7b-8** The realm of a fallen town, for the floor, is its last owner on the census before its ruin, else its founder; the floor's item from a town or a raid is a relic when that realm had a faith or a temple by then, a staff when it had a caster, regalia when the town was once a capital, each weighted against plain arms and armour.

**Proposals entry** ("A floor of four findable items, as specified (P6-07b)", filed by the lead): every world holds at least four relics or lesser items in its dungeons; the added items come from the place's own history, often a relic, staff or regalia of the realm that held it, with quality from the town's rank or the raider's might; they are spread over dungeons, regions, classes and origins, lie where the prize-talk hook already points, and an empty dungeon that receives one is guarded by beasts of its region or the next, varied by kind. No schema change (new meta keys read 0 when missing); world report v11. Hook polish as R-7b-6 and R-7b-7. History unchanged.

## 18. Points for the lead

Ruled on r1 (2026-12-16) and worked in: accepted as written: no schema change, new meta keys reading 0, the pick's structure, `floor_guard` 2, misses of chance 0 not offered, the section 5 proof, F1 with the cult (Q-P6-07b-1 closed), F4, F5, F6 with cap 3, F7, F9 deferred, the audit items, the hooks fields reading 0. Changes: R1 realm of record and 5r (4.2, 4.3; pass 1 carried, 20); R2 classes (4.2); R3 quality (4.3, 7.1); R4 variety as counts, moved above the emptiness and guard terms (k6, k7); R5 guard pool (4.6); R6 last resort (4.3 steps 3 and 4, k1, k2); R7 targets FF9 to FF11.

Readings taken where the rulings left a choice; a different ruling changes only the named lines:

1. **"By then"** (4.2): a temple counts when raised at or before Y and a caster when in office at or before Y, alive or not; a faith only when in force at Y, as R2 says.
2. **The event test** (k3) sits below k1 and k2, not first: R6 orders second items and quiet lairs last, which a first-place event test would break.
3. **k8 ([holds a findable])** is read as one of the "emptiness" tests R4 names, so the variety counts rank above it.
4. **5r** takes source 5's place in the row order and tier 1 (between misses and floor-only sources); its class stays arms or armour (R2 names 16 and 17 only).
5. **Repeats** repeat only the floor-only source (a second miss or 5r is an ordinary next offer); a repeat keeps its first's event, so k3 ranks it last at its k1.
6. **Guard groups**: "not given" outranks "own region" (R5's order); the draw key carries the group.
7. **capital(s)** is read from three event kinds, not from `civilization.capital`, which holds only the last capital and is not in `SitesInput`.
8. **Ten fields**, every one switching a rule off at 0, so tests can isolate each ruling; three class weights and two raid bounds are numbers the prototype may retune.

Measurements for the lead's prototype of r2 (200 default worlds): FF1, FF2, FF8 to FF11 first; the class availability per source (R2's figures: faith 21 + 21, temple 25 + 24, caster 24 + 25, capital 5 of 190 items); how many items take source 20 or a repeat.

### 18.1 As built (r4)

Where the code and r3 differed, the code is right as merged and the text above follows it:

1. **Fallen fortress for source 16**: as in pass 1, a lair on a town (history site kind 1) or a derived ruin (kind 15) whose origin is a fallen fortress with a town.
2. **Y_s** (4.2): the year of `ruin_event`; with none, `ruined_year`; with neither, no bound on the census.
3. **5r** is offered whatever `smithwork` is (only misses need p > 0); its k12 is −`smithwork`.
4. **Class draw**: classes of weight 0 are left out of the list given to `weighted` (same subkind as keeping them).
5. **Quality of source 16**: every fallen fortress has kind ≥ 3, so its quality step always holds; the capital term is redundant.
6. **Barrow levels** (4.7): the as-built P6-04 rule, no goal term.
7. **F1** (9.1) checks `floor_added` first; F1 and F3 walk their keys in key order.
8. **T21's ruin** (6.3): with both ends fallen the `from` end is the ruin; this cannot arise, since T21 drops a road unless one end stands.
9. **Faction cap and T25**: a T25 candidate refused for a faction is not a row and may be taken by the hooks floor (6.4).
10. **A3**: `artifact_holding` is checked non-strictly by artifact, `event_value` strictly by (event, seq), `dungeon` by site, the rest by id; the check runs in the stage and in both readers.
11. **Source 19** is offered only at barrows that are dungeons (P6-04 L-S7), mostly of the restless dead; quiet-lair origin(L) takes `L.monster` first even when that monster's `lair_site` has moved (seed 25).

## 19. Questions for Paul

- **Q-P6-07b-1** (design), **closed by the lead** (2026-12-16): a relic cast out for its evil is sought by its dark god's cult (6.1); a destroy form can come with the runtime's quest steps. No question for Paul remains open in this spec.

## 20. Deferred and carried

- **Carried to P6-10** (R1): pass 1's sources 1 and 5, and 8.4's source 16, read s.`owner_civ`, which is 0 for every ruin (493 of 493 in 200 default worlds), so source 1's caches and 8.4's source 16 name no realm and source 5 has never yielded in any world. Using rec(s) there would move `dungeon_prize` in nearly every world, so this stage keeps them; P6-10 decides.
- F9 (6.6); F5's bridge requirement (6.3); F7's recent event for T25 (6.5); F8 (claims between trading realms, tribute as a grievance); audit A5; a stored source column for prizes; guards for findables that worlds at or above the floor already hold unguarded; classes and quality for sources 18 to 20.

Open after this stage (r4), for P6-10 or the next change to prizes or hooks:

- **L-K1** (6.4): one row of each template before a second one; a real test of the floor-row exemption.
- **Audit advisories** (`docs/reviews/p6-07b-findable-floor-audit.md`; none moves a byte): A1 `faith` and `caster` probe from year 0 (probe from the smallest `int64`); A2 the forced-row check of `lay` compares only the forced row (compare every row once a source reads the inhabitant); A3 `lair_origin` relies on monsters in id order and scans them per repeat offer; A4 `check_hooks_input` runs twice on the reader path; A5 `sites_report.cpp` casts a parsed `u64` to `int64` relying on `SiteIndex::load`'s bound.
- **World critic** (`docs/reviews/p6-07b-findable-floor-world-critic.md`): 13 of 52 smith items cite the making of a named relic that lies elsewhere (25#p7); seed 142 has two dungeons of one town citing one event (e545); seed 25's four items are plain arms and armour in four ex-lairs; `lair_near_town` still takes quiet lairs (7 of 17; require an overrun, a raid or a loss); `prize_talk` is 33% of hooks and 53% cite events over 1,500 years old; guards come from only three beast kinds (wolf, bear, giant spider), some wrong for the place (beasts in eyries, wolves on regalia). The narrow guard roster is answered by Paul's decision of 2026-12-17: stages P6-08a and P6-09a (proposals, "More mythical and magical creatures (P6-08a, P6-09a)").
- F8 and F9 of P6-07 (above) stay open.
- T25 `prize_talk` is capped in 86% of worlds (78% at 0.51.0); HK9 holds.
- The hooks reference counts one hook more than the table on seed 25 (11 against 10); the floor census is right.

## Revision notes

- r1 (2026-12-16): first version.
- r2 (2026-12-16): the lead's rulings R1 to R7. The realm of record rec(s) and the smithwork of record 5r (4.2, 4.3); class draw by the realm's faith, temples, casters and capitals for sources 16 and 17 (4.2); quality steps for 16 and 17 (4.3); source 20 for quiet lairs and repeats as the last resort, with k1 and k2 (4.3, 4.4); the pick key re-ordered (event test k3, variety counts k6 and k7 above the emptiness and guard terms); the guard pool of four groups (4.6); eight new prizes fields (7.1), the draw keys (8); inputs confirmed sufficient (8); invariants 4 to 6, targets FF1, FF8 to FF11, tests and fixtures updated; section 5 restated for second items and sources 5r and 20; Q-P6-07b-1 closed by the lead; the P6-10 carried item (20); measurements of r1 removed (done by the lead).
- r3 (2026-12-16): the lead's rulings on r2, from its prototype on 200 default worlds (201 items in 93 worlds, every world at 4, no second item in a dungeon, none behind the undead): R8, a regalia, relic or staff of source 16 or 17 is its dungeon's first offer, since smithwork of record hid it (arms and armour 77% of items under r2); R9, arms and armour start the variety count at 1 (30% after both); R10, source 16 has quality at most 2, so that quality 3 stays rare. All readings of section 18 are accepted, with the ten fields and the weights 3, 3 and 4. FF9 and FF10 restated. Approved for implementation.
- r4 (2026-12-17): as built (generator 0.52.0, schema 28, world report v11). Measured targets in 12 (FF2's 201 items; HP2 and HP5 "before" figures 17.7% and 875 corrected); barrow levels (4.7); F1's key order (9.1); lead ruling L-K1 on the faction cap (6.4); P6-07's identity golden not re-recorded (11.1, 14.4); the hash case `p6-hooks-1024`, the CTest count and the viewer witness moved to seed 272 (14.4, 14.5, 15); the as-built list (18.1); open items (20).
