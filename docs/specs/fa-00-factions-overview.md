# FA-00 Factions overview

Status: **r2, 2026-12-01, approved by the lead and by Paul** (Paul's answers to Q-FA-00-1 to 7 are recorded in section 10; question 3 was decided against the recommendation: always six guilds). The factions stage, which runs between phases P5 and P6; the counterpart of `p5-00-history-depth-overview.md`. Design doc sections 5 (History simulation: "Relations", "Guilds are founded in history", "Rare happenings", the decisions of November 24 to December 1), 6 (World database: `faction`, `relation`, `site`; "The target table against the build"), 9 (Guilds; Knightly orders and faiths; Magic, "Two sources: arcane and divine"; Rulers and their realms), 12 (Vassalage, Land marks, Religion and cult, Rare happenings) and 13 (the Factions and P6 rows). Depends on the approved P5 at generator 0.33.0, schema 15, history report format v14, 120 event kinds and 132 streams. Proposals read: the entries from "Cult spread: Paul's answer to Q-P5-11b-6" to "P5 approved (Paul, 2026-12-01)". Census figures are from `docs/reviews/rarity-census-0.33.0.md`.

This overview fixes what every factions sub-stage spec inherits: the split into sub-stages and their order (3), where the carried follow-ups land (3.4), the shared rules (4), the schema and catalogue plan (5), the rarity census as a standing measure (6), the exit check, budget and validation (7), what the report, timeline, browser and viewer are owed (8) and what the stage leaves to P6 and to the runtime (9). It specifies no subsystem's rules in detail. Values marked "interim" are this spec's reading where the design is silent; section 10 puts the ones that change the split or the schema to Paul, and section 11 lists the readings for `proposals.md`.

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 3, 4.1, 9). 7.3: the largest bloc's soft bound is **700** per mille (the bloc rule's shedding share), the hard bound `bloc_over_800_years` 0 stands; betrayals are bounded by B1, at most 20% of closed alliances pooled (19.3% at 0.42.0). The exit check of the stage was measured at 0.42.0 (FA-05 9); misses are listed in FA-05 22.

## 1. Purpose

P5 gave every world gods and their cults, monsters, figures, alliances, artifacts and the deep. The factions stage adds the organisations a player can join and the one realm link P5 left out:

- **Vassalage**: a realm may submit to another and stay a realm (design 5 "Relations"; proposals "Vassalage joins the factions stage").
- **Faiths**: an open religion is told apart from a hidden cult, in the build as in design 9 (proposals C1).
- **The six guilds**: company of arms, college of mages, their two counterparts among goblins and orcs, thieves and assassins, each founded in history by a recorded figure and spread in chapters along realm links (design 5 and 9).
- **Knightly orders**: sworn to a realm, a god or a cause, founded by a ruler or a hero, holding a seat of their own, able to outlive their realm (design 9).

A **faction** here means a row of the `faction` table: a cult, a guild or an order. A **following** is a god's faction of kind 1; it is a **religion** in a realm that holds it as its faith and a **cult** where it is hidden (design 9). A **chapter** is a guild's presence in one settlement. A **sub-stage** is one spec, one branch and one merge, as a P5 stage was.

**Exit check** (design 13, Factions row): every world has its six guilds, each with a founder and chapters, and the rarity targets of design 5 are checked. Section 7.1 turns this into measures; P3's and P5's hard bounds still hold on every seed.

**Not in this stage** (section 9): joining, ranks, favour, guild work and quest lines (runtime and the enrichment pass); chapter houses and order seats as buildings (P6 site plans); roads and contact by sea (P6); noble houses and bandit bands (question Q-FA-00-5); spell invention.

## 2. What the stage inherits unchanged

- Everything P5-00 section 2 lists: the calendar, phases and step order; H1 to H8; keyed draws; P3-04 6.9's rules for subsystems and the lint rules `history-live-iteration`, `history-held-reference`, `history-member-held-reference` and `history-sequential-rng`; the event log contract; rendering from stored templates.
- P3's and P5's settled rules as design 5 states them, in particular: no race dies out (flight of the last refuge), the shelter of a new civilization (150 years), every ruin stays, lost and enshrined artifacts are never recovered in history, a hidden cult does not re-emerge, a suppressed cult is barred from its realm for 1,500 years, the bloc rules (no alliance that puts a bloc above half the land; a bloc above seven tenths sheds its smallest ally) and the dark deed. A sub-stage rule that would break one of them is a design question for Paul, not a stage decision.
- P5-00's rules 4.1 to 4.6 (one subsystem per stage, draws, schema changes, kind numbering, names, data) as amended by the P5 stages; section 4 below restates only what changes or needs a number.
- The history report as built at v14, the timeline, the browser and the markers API of P4 and P5.

## 3. Sub-stage specs

### 3.1 Breakdown

**FA-01 Vassalage.** A realm that submits keeps its ruler and its land, pays tribute to its overlord, follows it to war, and may rebel or go free (Paul, 2026-12-01; the rules are the spec's to propose). Expected parts:
- *Submission*: at a war's end, in the end decision of P3-06 21.6, a beaten realm may submit in place of ceding its goal or paying a one-off tribute; a weak realm threatened by a strong neighbour may also submit without a war. The spec decides both paths and the odds.
- *Obligations*: tribute counted in people, as kind 33 already is; the vassal is called to its overlord's wars as an ally is, and the call cannot simply be refused without cost; a vassal declares no war on its overlord's allies or other vassals.
- *Endings*: rebellion (a war of independence, or a refusal of tribute that brings one), going free when the overlord ends, falls into its own submission or is long weakened, release by the overlord, and, as a rare happening, absorption of a long-held vassal.
- *War endings and kind 40*: the spec gives `settlements_ceded` (kind 40, near-dead at 2 worlds in 200) a path where its rules touch war endings, for example a vassal that loses a rebellion cedes the settlements of the claimed region, or a submission cedes the towns another people keeps in the overlord's land. Target: kind 40 in at least 2% of default worlds (section 6).
- *Blocs*: a vassal counts in its overlord's bloc for the bloc rules and for the runaway bound (design 5 exit check: "a bloc of allies and vassals is held to the same runaway bound as a single realm").
- *Calibration*: the spec restates the conflict targets with the lead (section 7.3) and calibrates against them, since submission replaces some cessions, conquests and tributes.
- *Carried items*: those assigned to FA-01 in 3.4.

Reads: conflict (claims, wars, end decision, strain, tribute), alliances (`AllianceView`, calls to war, blocs, spoils), relations (disposition), figures (rulers, tempers, the dark deed). Leaves out: vassals of vassals beyond one level (interim: a vassal cannot have vassals; its own vassals go free at its submission), noble houses, any wealth number.

**FA-02 Faiths.** The build follows design 9's words: a following taken up as a realm's faith is a religion with temples in its settlements; a following in hiding is a cult. Expected parts:
- *Vocabulary*: rendered words, the report and the viewer say "faith" or "religion" for a following held as a realm's faith and "cult" for one in hiding or not yet adopted. Whether keys and codes change in the world file is question Q-FA-00-1 (recommendation: they do not).
- *Hidden worship inside realms*: a following put down in a realm, or the following of a god the realm's faith forbids, may keep a hidden presence in some of its settlements, recorded by year, so that the runtime can place a cult in a town (design 9: "Cults are hidden worship of a god the realm forbids"). Question Q-FA-00-2 asks whether history records this (recommendation: yes).
- *Cult-spread retune* (proposals "Cult spread"): `cult_spread_permille` back towards 20, `cult_return_years` 1500 kept, the report's spread lines grouped (not the chance held down), and at least 55 to 60 worlds in 100 with a suppression; the spec also traces the fall from 61 to about 30 worlds that came with P5-11 or P5-11a.
- *Faith corruption*: "a ruler corrupted through a faith" lifted to the 2% floor (4 of 200 worlds; census 2). More realms holding a faith should help; the spec measures and, if needed, adds a path (an evil god's gift enshrined at its own temple, P5-11's existing rule).
- *Carried items*: those assigned to FA-02 in 3.4.

Reads: pantheon (gods, regard, cults, temples, sanctums, `faith_of`, `cult_in`, `DivineView::temple_lasts`), artifacts (enshrined evil relics), alliances and trade (the spread links), FA-01's vassal links (interim: a vassal may take its overlord's faith as a spread link). Implemented inside the pantheon subsystem (4.1). Leaves out: prayers, favour and ranks (runtime); new gods.

**FA-03 The six guilds.** Founded in history during the simulation, never back-dated (design 5). Expected parts:
- *The six*: company of arms and college of mages for the good and neutral peoples; their two counterparts for goblins and orcs (a war band and a dark college, names from data); thieves and assassins, single guilds that work across both sides (design 9 "Two systems").
- *Founding*: each by a recorded figure where one fits (a great general for the company or war band, a noted caster with a tower for a college), at a founding place and year, named from the founding culture's name lists ("the Company of the Grey Shield"). Where no recorded figure fits by a late year, a founder is recorded with the founding (new figure role, 5.3), still inside history. The spec chooses fitting founders for the thieves and assassins (interim candidates: an exiled claimant, a Forsworn hero, a general exiled by a dark deed).
- *Chapters*: opened in settlements by size, spreading along trade, alliance and vassal links so that a guild's map is explained by the past (design 9); closed when a settlement is ruined or its realm drives the guild out. The founding chapter is the guild's mother house.
- *Capitals*: design 9 says a realm's capital has all four guilds of its side. Interim reading: by the end of history every standing capital holds a chapter of each guild of its side that exists, the links deciding the order and the time, and an isolated realm reached last by word, as peoples meet by word (P5-03a).
- *Rivalries* are a runtime matter; history records at most a chapter driven out (a rare happening).

Reads: figures (generals, casters, exiles, outlaws), towers, alliances and trade, FA-01 vassal links, settlements and their sizes, the dark deed (exiles). Leaves out: membership, ranks, quest lines, guild work, hidden guilds' discovery (runtime); the building (P6).

**FA-04 Knightly orders.** Sworn where the company of arms is hired (design 9). Expected parts:
- *Founding*: by a ruler or a recorded hero, usually after a great war or to guard something: a pass, a border, a holy place (a shrine or temple of FA-02's faith), a sealed horror, a relic.
- *Sworn to* a realm, a god or a cause; most orders belong to one realm, and an order sworn to a god or a cause may cross realms where its story makes sense of it.
- *A seat*: a fortress or chapter house as a `site` row, at a capital, a pass, a border region or a holy place.
- *Outliving the realm*: an order whose realm fell may guard the ruin or serve in exile with a friendly realm; this is a rare happening the spec bands.
- *Each people's own form* (elven wardens, a dwarven oath-guard, a chieftain's sworn band) from culture data.
- *In history*: an order may fight in its realm's battles or in the defence of its seat, and its master may be a recorded figure; the spec decides how far.

Reads: figures (rulers, heroes, generals), conflict (great wars), pantheon and FA-02 (gods, holy places, faiths), monsters and depths (sealed horrors), artifacts (relics), FA-01 (realm links). Leaves out: membership and the "road to the ruler" (runtime), the seat's building (P6).

**FA-05 Stage close.** A small sub-stage that changes world bytes only where it must: the carried items no other sub-stage owns (3.4), the census and the full exit-check table of 7.1 at the stage's last generator version, the critic's reading of the stage as a whole, and the as-built revisions of FA-01 to FA-04. Question Q-FA-00-4 asks whether this is a stage of its own (recommendation: yes).

### 3.2 Order and dependencies

| Sub-stage | Depends on | Can be implemented in parallel with |
| --- | --- | --- |
| FA-01 Vassalage | P5 (0.33.0) | specs of FA-02 to FA-04 only |
| FA-02 Faiths | FA-01 | FA-03 implementation (not merge) |
| FA-03 Guilds | FA-01 | FA-02 |
| FA-04 Knightly orders | FA-02, FA-03 | none |
| FA-05 Stage close | FA-01 to FA-04 | none |

Why this order:

1. **Vassalage first** (Paul): it changes how wars end, every later sub-stage reads realm links, and it needs its own calibration of the conflict targets before anything else moves them.
2. **Faiths second**: the cult-spread retune moves many worlds' religious history, and orders sworn to a god and holy places need faiths settled. It is also the smallest of the remaining sub-stages, so the census sees an early gain on faith corruption.
3. **Guilds third**: they are the exit check's main item and the heaviest work (six factions a world, chapters by year). They read only realm links, so their implementation may start while FA-02 is in review; the merge waits for FA-02 (merges are serial, P5-00 3.2).
4. **Orders fourth**: they read nearly everything (great wars, heroes, holy places, vassal and faith links, guild seats for spacing) and add the most rare happenings, which suits the stage's last census before the close.

Specs may be written ahead, in any order. Merges are serial: every merge changes world bytes, re-records the golden values and passes the cross-preset comparison again. The lead fixes the merge order; it is the order above unless the lead says otherwise.

### 3.3 Documentation task before FA-01 (no world change)

The as-built revisions owed from P5 are done by the spec writer as a docs-only task, before the specs that amend them are approved:

| Spec | What the revision records | Needed before |
| --- | --- | --- |
| P5-11b | the readings of its integration notes; audit A1 (spec 12 says the budget wait never changes what a corruption is) | FA-01 (vassalage touches deeds) |
| P5-11a | section 9 of P5-11b; its 6.3 cause words that are not in the data; audit A2 (the sight test uses the reign in place when the pass runs) | FA-01 |
| P5-08 | readings P-R22 to P-R29, audit A1, the mine opened and lost in one step (for P5-04), audit A3 | FA-02 |
| P5-07 (also open in `CLAUDE.md`) | the readings of its integration notes | FA-05 |
| P5-04 13 item 14, P5-04a 21.4 | one arms sale per trade and ordered pair; the tower rule | FA-01 |

### 3.4 Where the carried follow-ups land

Every open item listed in `CLAUDE.md` "for the next change that alters world bytes" and in Paul's approval of P5 is assigned here; a sub-stage spec lists the items it takes in a section "Carried items".

| Item | Source | Sub-stage |
| --- | --- | --- |
| The renaming rule as a value on kind 43 `region_renamed` | proposals "Land marked by history" (a) | FA-01 |
| A strength value on kind 92 `blight` (the spec writer checks what the rule already computes) | same, (b) | FA-01 |
| Dark-deed events in the summary | P5-11b critic F2; Paul's approval | FA-01 |
| An expulsion deed with no dark clause; a corrupted ruler's death by age citing the corruption; `turned to war` before a betrayal and the reign tag `warlike, warlike from`; `gave no quarter` once in 16 worlds | P5-11b critic F1, F3, F5, F7 | FA-01 |
| T16 repeated battles (2.53 per thousand on seeds 0 to 99; bound 2 pooled) | P5-11, P5-11b | FA-01 (it recalibrates conflict) |
| `ArtifactsSubsystem::set_alliances` has two overloads and the view one switches off deed 3 | P5-11b audit A2 | FA-01 (it adds a realm-link view) |
| `p3_conflict_reference.py check-world` names 0.27.0; the stale reference checks of P5-03 (invariant 4, the old reader error text), P5-12 (`max_weight`) and P5-02 (invariants 5 and 11) | P5-04a validation D1, P5-03, P5-03a | FA-01's test writer |
| The three dead kinds of the census (quiet era 4, plague 12, ruin faded 19): retired or faults | proposals "Rarity targets" | FA-01's validation |
| Cult suppressions (34 and 46 worlds against 55 to 75), the cult-spread retune, grouped spread lines | proposals "Cult spread"; P5-11b | FA-02 |
| A ruler corrupted through a faith to the 2% floor; no cross-compiler hash case holds a deed from a faith corruption | proposals "Rarity targets"; P5-11b | FA-02 |
| `GodState::acts` points into the subsystem | P5-08 audit A2 | FA-02 |
| Champions barely 5% of acts with every `favour.champion` at its cap; `meddling` sent monsters alive 20.7%; no hidden cult at 512 in 20 worlds | P5-08 | FA-02 (reported; tuned only if the faith rules touch them) |
| `p5_07_h19_fixture.py` cannot run (`p3_data_reference` refuses `cult_forms`) | P5-08 | FA-02's test writer |
| The viewer draws towers above artifacts while `draw_markers` draws artifacts above towers | P5-11 | FA-03 (first sub-stage to add a marker) |
| Holds lost in one world above the bound (seven against 4) and goblins above 10% of wakings | P5-07, P5-11a, P5-11b | FA-05 |
| One artifact corrupting a realm up to three times; 17 corrupted rulers in one turbulent world | P5-11b critic F6; P5-11 | FA-05 |
| A tower whose land is lost and won back inside one quiet step stays open; no check world has an ended tower | P5-04a audit A2 | FA-05 |
| Repeated wording and the earlier critics' notes still standing (P5-04a F1 to F5, P5-07 F1 to F4, P5-11a F1 to F7) | Paul's approval | FA-05's critic re-reads; each still standing is fixed in FA-05 or recorded as accepted |
| Misses of the P5 exit-check table (`docs/reviews/p5-exit-check.md`, being measured at 0.33.0) | Paul's approval | the sub-stage whose subject it is; else FA-05 |
| Recorded rulers per realm (design 9 says three to eight; C4 waits for a measurement) | proposals C4 | FA-01's validation measures it; no rule change in this stage |
| Test entries near their timeouts (`-figures-property`, `-figures-p504a`, `-relations-p504a`, `-other` on `windows-msvc-debug`; `gdext-terrain-check` on `linux-clang-debug`) | `CLAUDE.md` | the build engineer, before FA-01 adds tests (4.7) |

## 4. Shared rules for every sub-stage

### 4.1 One subsystem per sub-stage, and the step order

- FA-01, FA-03 and FA-04 each add one `Subsystem` in its own source files under `worldgen/src/history/` (interim names `vassalage`, `guilds`, `orders`; tuning ids `history.vassalage`, `history.guilds`, `history.orders`). FA-02 adds no subsystem: it extends the pantheon subsystem in its own source file (as P5-07 extended monsters with `monsters_deep.cpp`), since cults are the pantheon's rows. FA-05 adds none.
- **Run order.** At 0.33.0 `EngineConfig::subsystems` is peoples, conflict, renaming, monsters, relations, alliances, figures, pantheon, artifacts, with artifacts last because it reads every other subsystem's events of the step. Interim placement: **vassalage after alliances** (it reads the step's alliance calls and blocs, and figures and the pantheon read vassal links); **guilds and orders after pantheon, before artifacts**, in that order, so that artifacts stays last and may cite a guild's or an order's events. Each spec confirms its place and states why.
- **Changes to existing subsystems** go through seams named in the spec, which amends the earlier spec in the same branch (P5-00 4.1). Expected seams: FA-01 into conflict's end decision, declaration choice and battle sides, and into alliances' bloc test; FA-02 into the pantheon's cult rules and artifacts' faith corruption; FA-03 and FA-04 into figures (a founder figure, an order's master).
- **Shared-step visibility, quiet steps and persistence** as P5-00 4.1: each spec states what it sees of other subsystems' same-step changes, which of its events a quiet step may write with a bound, and how its state persists through quiet steps. Factions persist; a chapter or order seat ends only by an event.
- **Tension.** Vassalage may be a tension source (an overlord's weakness, a rebellion brewing); guilds and orders are not (interim). A flare-up started by vassalage brings its war, as strain between realms does.

### 4.2 Draws and determinism

Keyed draws only; stream names `hist.<subsystem>.<decision>` (`hist.vassalage.*`, `hist.pantheon.*` for FA-02, `hist.guilds.*`, `hist.orders.*`), appended to `streams.hpp` after the 132 existing streams in merge order, each listed in its spec. Keys are entity ids or ids stored in the world. Dense ids, total orders ending in an id, the P3-04 6.9 rules and the lint rules apply to every new row and loop. Every sub-stage goes through the determinism auditor.

### 4.3 Numbering and versions

Everything numbered is assigned in **merge order**; a spec says "next free" and lists its items in the order they are to be appended, and the lead fixes the numbers at merge.

| Item | Last used at 0.33.0 | Next free |
| --- | --- | --- |
| Generator version | 0.33.0 | 0.34.0 (FA-01), one minor step per merge |
| Schema version | 15 | 16 |
| History report format | v14 | v15 |
| Event kind id | 120 `tyranny` | 121 |
| Stream | 132 | 133 |
| Entity type code | 10 `artifact` | 11 (none expected, 5.3) |
| `figure.role` | 8 smith | 9 |
| `site.kind` | 7 sanctum | 8 |
| `site.ending` | 8 suppressed | 9 |
| `faction.kind` | 1 cult | 2 |
| `faction.ending` | 2 its realms fell | 3 |
| `faction.status` | 3 ended | 4 |
| Browser kind group | 10 `artifacts` (`ALL_GROUPS` 0x7FF) | 11 |
| Marker glyph | 24 artifact | 25 |

**What is a schema change** (hard rule 7; P5 practice): a new table or column; a new code in a coded column (`faction.kind`, `site.kind`, `site.ending`, `figure.role`, `faction.status` and the like), as schema 11, 12 and 14 counted them; a new `relation.kind` key (interim, following schema 11, which listed `alliance` and `trade`). Each needs one schema version bump per merged branch, a `docs/specs/schema.md` update and a proposals entry. **Not a schema change**: a new event kind or a value appended at the end of an existing kind's value list (catalogue rows, as P5-11b appended `deed`, `driven` and `turned`; the land-marks decision relies on this for kinds 43 and 92); a new stream; new data fields. Every sub-stage keeps `gdext-headless-check` and `gdext-terrain-check` green in its branch.

### 4.4 The `faction`, `relation` and `site` tables

Plan only; each spec fixes the DDL.

- **One `faction` table for all three.** Guilds (FA-03) and orders (FA-04) are `faction` rows with new `kind` codes, as cults are kind 1 (design 6: "`civ_id` is the founding realm, and a faction's presence in other realms is held as relation rows"; P5-08 lead ruling L-2). The existing columns are used as built: `civ` the founding realm, `god` (an order sworn to a god; 0 otherwise), `founder` a figure, `seat` a site, founding and ending years and events, `ending`, `status`. A guild's or order's sub-type (which of the six guilds; what an order is sworn to) needs one more column or an echo table; FA-03 chooses (interim: a column `faction.subkind`, 0 for cults, and an echo table `guild_kind` of the `guild` data, as `artifact_kind` echoes its data).
- **Presence as relation rows**, by year with `since`, `until` and their events, the pattern of `cult_in` (faction to civilization) and `faith_of`. Expected keys: `vassal` (a = the vassal civilization, b = the overlord; FA-01); a hidden-presence key, faction to settlement (FA-02, if Q-FA-00-2 is yes); `chapter`, faction to settlement (FA-03); `sworn`, faction to a civilization, god, site or region (FA-04); an order's service in exile, faction to the host civilization (FA-04).
- **Sites.** A guild's mother house (FA-03) and an order's seat (FA-04) are `site` rows of new kinds, with `settlement` the settlement they stand in or 0 in the wild, `founder_civ`, `origin_event` the founding, and endings by the existing codes where they fit (4 the founder lost the land, 5 the founder's realm fell) and new ones where not (an order that keeps its seat after its realm fell keeps the site open). Ordinary chapters are relation rows, not sites; P6's site plans place their buildings.
- **No other new table is expected.** A table is added only where relation rows cannot answer a by-year question the viewer needs (P5-00 4.3, "state by year").

### 4.5 Figures, names and data

- **Figure roles.** Interim: one new role, 9 `founder`, for a guild's or order's founder recorded with the founding where no existing figure fits (design 5: "each by a recorded figure where one fits"). Existing figures who found a guild or order keep their role, and the founding is an event naming them. An order's master, if FA-04 records one, is the spec's choice (a role or a founding figure only). Births stay non-events and families unrecorded (design 5, 9).
- **Entity types.** None new: factions are type 7, seats are sites (9), founders are figures (6).
- **Names.** Guild names, order names and site names are new name kinds of P3-02's builder with templates in each `culture`, unique across the world and kinds, filtered, drawn by keyed draws in creation order (P5-00 4.5). Each spec measures rejects and the critic reads the names. Repeated name stems (P5-07 critic F4, "Thark Hold of the Hold of Khairthain") are checked on every new name kind.
- **Data.** Expected new data: a `guild` data kind (six definitions: side, work, name forms, founder roles, chapter sizes) and order forms per culture; the tuning ids of 4.1. All enter `content_hash`. Event rules stay code with their numbers in TOML.

### 4.6 Settings

No new world-creation setting is expected (interim). `--event-intensity` may scale vassalage's pressures, and `--divine-activity` FA-02's, each spec saying whether. `--divine-script` stays refused.

### 4.7 Tests and shards

Each sub-stage's tests go into CTest entries of their own (`worldgen-tests-vassalage`, `-faiths`, `-guilds`, `-orders`, with `-property-*` parts and a `-slow-*` entry), never into the entries near their timeouts (`-figures-property`, `-figures-p504a`, `-relations-p504a`, `-other`). The build engineer splits those before FA-01 adds any test that lands in them. Each sub-stage has its own golden file `worldgen/tests/golden/fa-NN-<name>.txt` from an independent reference in `worldgen/tests/reference/`, and its own history report fixture.

## 5. Schema and catalogue plan

### 5.1 By sub-stage (outline; each spec fixes the DDL and the numbers)

| Sub-stage | Tables, columns, codes | Relation keys | Event kinds (outline, by key) | Schema |
| --- | --- | --- | --- | --- |
| FA-01 | none expected; values appended on kinds 43 (`rule`) and 92 (strength) | `vassal` | submitted (a realm became a vassal), vassal called to war, vassal refused, tribute paid by a vassal (or kind 33 with the vassal relation as cause; the spec chooses), rebelled, went free, released, absorbed | next (16) for the relation key |
| FA-02 | `faction.status` or `relation` for hidden presence; possibly a `faction.ending` code (a cult gone into hiding) | hidden presence | cult went into hiding in a realm, faith changed (a realm turns from one faith to another), hidden cult uncovered (rare); kinds 105 to 108 unchanged (Q-FA-00-1) | next, if Q-FA-00-2 is yes |
| FA-03 | `faction.kind` guild, `faction.subkind`, echo table `guild_kind`, `site.kind` mother house, `figure.role` 9 founder | `chapter` | guild founded, chapter opened, chapter closed, chapter driven out (rare), guild master fell (rare) | next |
| FA-04 | `faction.kind` order, `site.kind` order seat, a `faction.ending` or `status` code for an order in exile | `sworn`, service in exile | order founded, order sworn, seat raised, order fought, order held its seat, order went into exile, order ended | next |
| FA-05 | none expected | none | none expected | none |

### 5.2 What every new row records for P6, the runtime and narration

As P5-00 6.2: a name; start and end years and events; the place it is tied to (region, settlement, site or cell); its state at the end (present, hidden, in exile, ended); its participation in events, so that a guild's spread, an order's service or a vassal's history is a query on the log. A guild records its founder, founding place and year, side, and its chapters by year; an order records whom it is sworn to, its founder, its seat and where it serves at the end; a following records where it is a religion and where it is hidden at each year.

## 6. The rarity census as a standing measure

**Definition.** A **rarity census** reads 200 default worlds (map 1024, seeds 0 to 199) and lists **items**: every event kind that occurs in 1% to 75% of worlds, plus derived happenings read from the world file (the definitions of `docs/reviews/rarity-census-0.33.0.md`, "Definitions") that occur in at most 75% of worlds. It reports, per item, the worlds that hold it; per world, the number of items; and the mean Jaccard similarity of item sets over all pairs. The census script is kept in the repository from FA-01 on (its place is the build engineer's), so that every sub-stage runs the same measure.

**Paul's targets** (proposals "Rarity targets"; design 5 "Rare happenings"), first checked at the factions merge, that is, at FA-05:

| Measure | 0.33.0 | Target at the end of the stage |
| --- | --- | --- |
| Each rare kind or derived happening | 7 below 2% | in at least 2% of worlds (4 of 200), unless accepted by name as rarer |
| Accepted as very rare (no floor) | | a last refuge held, a realm ended by the deep, a race with no living realm |
| Fewest items in a world | 2 | at least 5 |
| Worlds with fewer than 8 items | | at most 5% |
| Median items per world | 17 | at least 20 |
| Mean pairwise similarity | 0.296 | at most 0.30 |
| A ruler corrupted through a faith | 2 worlds | at least 4 (FA-02) |
| Settlements ceded, kind 40 | 2 worlds | at least 4 (FA-01) |

**Every sub-stage:**

1. names the rare happenings it adds, each with a definition the census can read from the world file and an **intended band** (the share of default worlds it aims at, for example 5% to 25%), and adds them to the census definitions in its branch;
2. prefers several distinct rare kinds to one raised rate (design 5);
3. runs the census at its merge and reports the table of this section against the previous merge, item for item; nothing is tuned only to meet the targets before FA-05 (proposals "Rarity targets");
4. reports any item of its own that falls outside its band, and any earlier item that dies (0 worlds) or rises above 75%.

Interim bands that the sub-stage specs confirm or replace:

| Sub-stage | Candidate rare happenings | Interim band |
| --- | --- | --- |
| FA-01 | a vassal's rebellion won; a vassal absorbed; vassals freed by their overlord's fall; settlements ceded | 5% to 40%; absorbed 2% to 15%; ceded at least 2% |
| FA-02 | a realm that changed its faith; a hidden cult uncovered; a ruler corrupted through a faith; a religion driven into hiding in its own homeland | 2% to 30% each |
| FA-03 | a guild founded by an outlaw or exile; a chapter driven out of a realm; a guild master fallen in battle; a guild whose founding realm ended | 2% to 30% each |
| FA-04 | an order that outlived its realm; an order guarding a sealed horror or a relic; an order sworn to a god across realms; an order's seat taken | 5% to 40%; guarding a horror at least 2% |

## 7. Exit check, budget and validation

### 7.1 Exit-check measures

Measured on default worlds, map 1024, seeds 0 to 199, all races, unless stated. "Hard" means every such world, a defect otherwise.

| Item | Hard | Over the sweep |
| --- | --- | --- |
| Six guilds | every default world has the six guilds at the end, each with a founder figure who is a participant of its founding event, a founding year before the end, and at least one open chapter in a standing settlement of its side | with a races subset that leaves a side empty, the world still has six: that side's guilds are founded by renegades of the other side (Paul, Q-FA-00-3) |
| Chapters at capitals | every standing capital holds a chapter of each guild of its side at the end (reading of 3.1) | median chapters per guild reported; at least two realms per guild in 90% of worlds (interim) |
| Founders that fit | | at least 60% of companies and war bands founded by a general, and of colleges by a caster with a tower (interim; FA-03 confirms) |
| Founding not crowded at the end | | at most half of all guilds founded in the last 500 years (interim; P5-07 F2 crowding) |
| Orders | each order has a founder, an oath and a seat | an order in at least 90% of worlds; median orders reported (interim band 3 to 8) |
| Faiths | every open faith row has an open following; a hidden presence never in a realm whose faith is that following | a suppression in at least 55% of worlds; median cults at least 3; a faith in at least 95% of worlds |
| Vassalage | a vassal has one overlord; no vassal of a vassal (interim); no vassal relation open after either side ended | a vassalage in a band FA-01 sets (interim 40% to 85% of worlds) |
| Rarity census | | the targets of section 6 |
| Not runaway | P3-00 12.3 and P5-00 8.3: no bloc (a realm with its allies and vassals) above 800 per mille of non-islet regions for more than 1,000 consecutive years; event count at most 200 per simulated year | the largest bloc's share reported per world |
| P5 participation | every present race founds a civilization and takes part in a P5 subsystem's event | P5-00 8.3's table holds: each god camp intervenes in at least 90% of worlds, each monster kind in at least 10% |
| Every race in the factions | | each present race has a realm in a guild's chapter list or an order in at least 90% of worlds (faeries hidden in forest may be lower; FA-03 reports) |

FA-05 reports the whole table at the stage's last version; Paul's review reads it with the critic's notes.

### 7.2 Budget

At 0.27.0 a default 1024 world took 25.6 s of processor time (release); P5's design budget is 60 s at the end of P5 (design 5 "Budget"). FA-01's validation measures the 0.33.0 baseline first (release, seed 0, three runs).

| | 1024 (reference) | 2048 |
| --- | --- | --- |
| Each sub-stage adds at most | 3 s | 12 s |
| Whole stage adds at most, over the 0.33.0 baseline | 10 s | 40 s |
| Whole `generate` at the end of the stage | **under 60 s** (design 5's P5 budget still holds) | under 4 min |
| `report --history` | 2 s | 8 s |

A sub-stage over its share is a defect to report; the lead may trade shares. No budget applies to debug or sanitizer builds, but every test entry stays well inside its 3600 s timeout on `windows-msvc-debug` (4.7).

### 7.3 Sweeps, targets and regressions

Each sub-stage runs P5's sweeps (P5-00 8.2: default 1024 seeds 0 to 199, 512 seeds 0 to 49, 2048 seeds 0 to 19, `calm` and `turbulent`, four civilizations per race, `--races` subsets, each setting value it touches) and reports its own statistics, its census rows, the exit rows of 7.1 that concern it, timing and the summary's length, and regressions pair for pair on the same seeds against the previous merge.

The **standing targets** at 0.33.0, which a sub-stage keeps unless its spec restates them with the lead:

| Target | Bound | 0.33.0 |
| --- | --- | --- |
| Wars per world, median | 23 to 28 | 25.5 (25) |
| T16 repeated battles | at most 2 per thousand, pooled over two samples | 1.52 pooled |
| Standing settlements, median | at least 81 | 85 (86.5) |
| A living monster at the end | at least 85 of 100 worlds | 96 (97) |
| A lair on a former settlement | average of two samples at least 65, neither below 60 | 73, 77 at 0.31.0 |
| Betrayals of ended alliances | at most 18% | 17.9% (16.3%) |
| Largest bloc | at most 570 per mille (now with vassals) | within |
| Corruptions cited by a later event | at least 60% pooled | 71.5% |
| Summary length, default median | at most 800 lines | 681 |
| Most figures in a world | at most 320 | 269 |
| Realm ended by the deep | at most 8% of dwarven realms; at least 1 in 200 worlds | 0 to 2 |

**FA-01 recalibrates the conflict targets** (Paul: "with its own calibration of the conflict targets"): its spec restates, with the lead, the bands of wars, conquests outright (61.5% of worlds at 0.33.0), cessions, tribute, standing settlements and blocs as vassalage changes how wars end, and adds the vassal bands. Later sub-stages hold FA-01's bands.

P3's hard bounds (P3-00 12.3) and P5's hard bounds stay defects on any seed.

### 7.4 Golden cases

The sixteen cases of `world-hashes.sh` are re-recorded at every merge. Added (interim): FA-01 one case that exercises vassal chains under pressure (`fa-civs4-1024`: four civilizations per race, seed chosen by the validation specialist so that a vassal rebels), and FA-02 a world whose history holds a ruler corrupted through a faith with its deed (closing the P5-11b gap). Each sub-stage adds its golden vectors and a history report fixture (H24 onward).

## 8. Report, timeline, browser and viewer

What each sub-stage owes; each spec fixes the lines and the API.

| Sub-stage | History report | Timeline and library | Browser | Viewer |
| --- | --- | --- | --- | --- |
| FA-01 | v15: realm lines `overlord:` and `vassals:` (tagged segments, as `allies:`); vassalage in `[alliances]` or its own block; dark-deed events shown in the summary (critic F2); the deed wording fixes of 3.4 | `overlord_at(civ, year)`, `vassals_of(civ, year)`; the bloc read with vassals | vassal kinds in the `war` or `alliances` group (no new group expected) | territory hover names the overlord; the territory legend shows a vassal's tie (a border style or a mark; FA-01 with the viewer engineer); a headless check |
| FA-02 | `[cults]` becomes `[faiths]` with religions and cults told apart; grouped spread lines; the realm line `faith:` unchanged in form | the faith and hidden presence of a realm and a settlement at a year | the `gods` group keeps the cult kinds; filter by faith | the Gods tab tells religions from cults; settlement hover names a hidden cult only when the viewer shows hidden things (interim: always, as a map of the world file) |
| FA-03 | `[guilds]` block: each guild with founder, founding, chapters (summary: a count and the capitals) | `guilds_at`, `chapters_at(settlement, year)` | new kind group `factions` (11) for guild and order kinds | a Factions tab; the Markers group's `Guild houses` box (glyph 25); settlement hover lists chapters; fix the tower and artifact draw order |
| FA-04 | `[orders]` block; realm line `orders:` | `orders_at`, `order_seat_at` | kinds in `factions` | the Markers group's `Order seats` box (glyph 26); order hover text; orders in the Factions tab |
| FA-05 | the summary length checked again; no new block | none | none | a check world with an ended tower and an order in exile |

Rules: a new kind ships its base salience and template; the summary budget is that of P3-07 and spec P5-02 12.9 (`SUMMARY_LINES_CAP`), with the default median at most 800 lines (7.3); a kind that reads only with its head is added to the companion table; each block has a summary form. Each format change moves the format version by one at its merge. Every sub-stage that changes `MarkerIndex`, `Timeline` or the colour API keeps `gdext-terrain-check` green, since the 3D track's markers read them, and tells the 3D track which new sites it may draw.

## 9. What the stage leaves to P6 and to the runtime

History records; P6 derives and places; the runtime plays.

| Who | Does | What history records for it |
| --- | --- | --- |
| P6 | site plans for settlements and sites: chapter houses in the settlements that hold chapters, an order's fortress or chapter house in its race's kit, temples, the seat of a ruler | chapters by year, the mother house and the order seat as sites with their cells, temples as sites |
| P6 | quest hooks from factions: an order guarding a ruin or serving in exile, a cult hidden in a town, a vassal's grievance or claim, a chapter driven out | the endings, oaths, hidden presences and events with places and years |
| P6 | the land-marks table | kind 43's rule and kind 92's strength (FA-01) |
| Runtime | joining a guild, order or faith; ranks; favour and prayers; guild work and randomized jobs; hidden guilds found by trust or notoriety; rivalries and the one-guild rule; an order's road to an audience | which guilds, orders and faiths exist, where, since when, founded by whom, on which side, sworn to whom |
| Enrichment pass | the six guild quest lines at world creation; order and faith lines on demand (design 9, 14) | the dossier material: founder, founding, chapters, rivals, sites, monsters, ruins |
| Runtime | NPC membership and disposition by faction | factions' presence by settlement at the present |

Nothing about a guild, order or faith is back-dated after history ends (design 5). History records no membership of named NPCs and no ranks.

**Rule for every sub-stage:** a section "For P6 and the runtime" lists what of its output P6 turns into sites, hooks or placements and what the runtime reads, and checks that the record answers each without replaying the simulation.

## 10. Questions for Paul (answered 2026-12-01)

**Paul, 2026-12-01:** "1, 2, 4, 5, 6 and 7 - the recommendation is fine; 3. I like the alternative so we dont end up with too few guilds." So: Q-FA-00-1, 2, 4, 5, 6 and 7 as recommended. Q-FA-00-3: **every world has its six guilds**; when a side has no race present, its guilds are founded by renegades of the other side (FA-03 proposes who they are and how the founding reads). Wherever this overview says a world may have four guilds, or that "six" applies only when both sides are present, this ruling replaces it.

Only those that change the split or the schema; each with the recommendation, which the specs follow until Paul decides.

**Q-FA-00-1. Religion and cult in the world file.** Design 9 and ruling C1 tell an open religion from a hidden cult, and C1 leaves to this stage "how far this renames things in the world file". Recommendation: the world file keeps `faction.kind` 1 and the keys `cult_founded`, `cult_spread`, `cult_adopted` and `cult_suppressed` (catalogue keys are a contract, and a following can be a religion in one realm and a cult in another at once); religion or cult is read by year from `faith_of` and the hidden presence, and only rendered words, the report and the viewer change. Alternative: new kind keys and a separate faction kind for religions, which costs a schema bump and every reader's update for no new fact.

**Q-FA-00-2. Hidden cults inside realms.** At 0.33.0 a cult hides only at a sanctum in the wild. Design 9 describes cults as hidden worship inside a realm that forbids the god, found through trust or notoriety. Recommendation: FA-02 records a hidden presence of a following in settlements of realms that put it down or whose faith forbids it, by year (relation rows; a schema change), so the runtime and quest hooks can place a cult in a town. Alternative: the runtime invents hidden cults from the world's faiths with no history behind them.

**Q-FA-00-3. Guilds when a side has no race.** With `--races` leaving out both goblins and orcs, there is no one to found the war band and the dark college (and leaving out all good and neutral races empties the other side). Recommendation: a side with no race present founds no guilds of its own, so such a world has four guilds; the exit check's "six" applies to worlds with both sides present. Alternative: always six, the missing side's counterparts founded by renegades of the other side.

**Q-FA-00-4. A closing sub-stage.** Recommendation: FA-05 as a small sub-stage of its own for the carried items no other sub-stage owns (the deep's bounds, repeated corruption, critics' notes), the full exit table and the census at the stage's last version, rather than spreading them over FA-02 to FA-04, where they would blur those calibrations. Alternative: fold them into FA-04.

**Q-FA-00-5. Noble houses and bandit bands.** Design 5 lists noble houses and bandit bands among factions, but the generator records no families (design 5, 9) and the Factions row of design 13 names only guilds, orders and faiths. Recommendation: neither in this stage; bandit bands may come later from Forsworn heroes and exiles as P6 quest hooks; noble houses wait for a decision on families. Alternative: a fifth sub-stage for bandit bands.

**Q-FA-00-6. Guilds before orders.** Recommendation: guilds (FA-03) before orders (FA-04), since guilds are the exit check's main item and orders read faiths, guilds and realm links; the order changes no scope. Alternative: orders first, because a ruler's or hero's order is closer to the war rules just recalibrated by FA-01.

**Q-FA-00-7. One level of vassalage.** Recommendation: a vassal cannot hold vassals of its own (its vassals go free at its submission), which keeps blocs and calls to war simple and readable. Alternative: chains of vassals, which needs a by-year tree in the viewer and the bloc rule.

## 11. Readings taken here (proposals entry)

To be recorded in `docs/design/proposals.md`, "Factions: the FA-00 overview's readings":

1. The split into FA-01 Vassalage, FA-02 Faiths, FA-03 Guilds, FA-04 Knightly orders and FA-05 Stage close, and the order of 3.2; specs ahead in any order, merges serial.
2. FA-02 extends the pantheon subsystem; vassalage runs after alliances; guilds and orders after the pantheon and before artifacts, which stays last.
3. Numbers assigned in merge order from the "next free" values of 4.3; a new `relation.kind` key is a schema change, as schema 11 counted `alliance` and `trade`; a value appended to an existing event kind is a catalogue row, not a schema change (P5-11b practice; the land-marks decision).
4. Guilds and orders are `faction` rows with new kinds; presence is relation rows by year; a guild's mother house and an order's seat are sites; ordinary chapters are not sites.
5. One new figure role, `founder`, for a founder recorded with the founding where no existing figure fits; no new entity type.
6. "A realm's capital has all four" guilds (design 9) is read as: by the end of history every standing capital holds a chapter of each guild of its side, with links deciding the order and an isolated realm reached last by word.
7. Interim founders for the thieves and assassins: an exiled claimant, a Forsworn hero or a general exiled by a dark deed, else a recorded founder.
8. A vassal pays tribute in people (no wealth number, as P5-04 ruled); a vassal counts in its overlord's bloc for the bloc rules and the runaway bound.
9. The rarity census is a standing measure from FA-01 on, with the script kept in the repository; each sub-stage names its rare happenings with bands; the targets are checked at FA-05.
10. The budget of 7.2: each sub-stage at most 3 s at 1024, the stage at most 10 s over the 0.33.0 baseline, and design 5's 60 s still the ceiling.
11. The as-built revisions of P5-07, P5-08, P5-11a and P5-11b, with the P5-04 and P5-04a text corrections, are docs-only work before the sub-stage specs that amend them.
12. The carried follow-ups land as 3.4 assigns them.
13. No new world-creation setting; `--divine-script` stays refused.
14. The report's `[cults]` block becomes `[faiths]` in FA-02 (subject to Q-FA-00-1, which changes words only).
