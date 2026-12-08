# P5-11a Artifact follow-ups

Status: **r2, as built (2026-12-01)**. r1 (2026-11-29) was approved by the lead with readings L-1 to L-10 and built at generator 0.32.0; r2 records the build: the lead's rulings L-11 to L-15 (`docs/design/proposals.md`), the engineer's readings R11a-1 to R11a-14 (`docs/reviews/p5-11-impl-notes.md`), the integration readings P11a-R1 to P11a-R4 (`docs/reviews/p5-11a-integration-notes.md`), the corrections of P5-11b section 9, the audit's A2 (`docs/reviews/p5-11a-artifact-followups-audit.md`), the shipped values, and pointers to the later amendments by P5-11b. See "Revision notes" at the end. Phase P5 History depth, change stage 11a: the follow-ups of P5-11 (`docs/specs/p5-11-artifacts.md` r4) from the world critic's review (`docs/reviews/p5-11-artifacts-world-critic.md` F1 to F3, F5, F6, F8), Paul's answers to its five rules (`docs/design/proposals.md`, "Artifacts follow-ups: Paul's answers to the world critic's five rules", 2026-11-29), the lead's merge rulings ("P5-11 merged: lead rulings at the merge and the follow-ups left", 2026-11-29) and the audit's advisories A1 and A2 (`docs/reviews/p5-11-artifacts-audit.md`). **Base: P5-11 as built and merged**: generator 0.31.0, schema 15 (40 tables), history report format v12, event kinds 1 to 118, 129 streams, browser groups 0 to 10.

This stage: generator **0.32.0**; **schema stays 15**; history report format **v13**; event kind **119** (`artifact_cast_out`, a catalogue row); **130** streams (`hist.artifacts.cast_out`).

**No schema version change.** No table or column is added or changed. Kind 111 gains one value, `gift` (6.3), as an `event_kind_value` row; P5-04a appended values to existing kinds the same way. Kind 119 is a catalogue row of `event_kind`, `event_kind_role` and `event_kind_value`, as kinds 117 and 118 were in P5-11 r2 and r3. The new holding of a cast-out artifact uses the existing state 4 `lost` with holder type 5 (a region). The new figure deed `cast_out` is a data enum value, not a stored code. `schema.md` changes only in its note on how a holding of state 4 opens: event 119 is now one of the events that can open it.

The form is that of P5-04a. The normative text is here, and P5-11, P5-06, P3-06, P5-04 and P3-07 get a pointer (section 19). Figures marked *measured* are from the critic's 12 worlds or from the lead's merge ruling. Every other figure is for calibration and validation.

## 1. Items

| # | Item (source) | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | Corruption citations (critic F1; Paul rule 1) | A sack decided with a warlike-corrupted ruler's term, a spoils decision moved by a corrupted temper and a grasping betrayal cite the corruption. Declarations and the Butcher's sacks already cite it | 4 | yes |
| 2 | Casting out (critic F2; Paul rule 2) | When a corruption draw would take a ruler, general or hero, that figure first faces one sight test. A wise or strong figure casts the artifact out into the wilds, and it stays lost. Event 119; epithets `the Wise`, `the Unbowed`, `the Steadfast` | 5 | yes |
| 3 | Epithets (critic F3, F6; Paul rule 4) | Every corrupted figure carries its epithet, with no cap. An epithet earned by a corruption or a casting-out shows only in event lines at or after the earning event | 6 | yes (figure rows), and report |
| 4 | Grouped lines (critic F5; Paul rule 3) | Same-year takings, hoardings and recoveries with one sentence form print as one chronicle line: `took A, B and 4 more from C` | 8.3 | report only |
| 5 | Summary (critic F8, F2; Paul rule 5) | `[artifacts]` ordered by interest; a kept artifact names its seat; repeats on the realm line collapse to `ar9 Inse x5`; the reign tag shows the corrupted temper (F3) | 8.4 to 8.6 | report only |
| 5a | The dark gift's wording (critic F4; Paul, 2026-11-29: moved into scope) | An evil god's gift is worded as a temptation: `<god> offered <artifact> to <realm> in its affliction`, not `In answer to a curse laid, … bestowed` | 6.3 | yes (one catalogue value; templates) |
| 6 | Housekeeping (audit A1, A2) | Spec text 12,000; a guard in `corrupt_periods`; the kind draw after the figures check | 7 | no |
| 7 | T16 (lead ruling (2)) | What calibration tries, with no rule change | 15.3 | data only |

## 2. Inputs, streams, draws

**Read** (beyond P5-11): `FigureView` reads of section 12.1 (drawn temper, corrupted temper, reign length, a general's skill, a hero's slain might, the drawn spoils term); `MonstersSubsystem::height_cell(ctx, region)` (P5-02 6.6.1, const; the highest free land cell of a region); the race field `generation`, through `FigureView::reign_permille`.

**Stream** appended to `core/streams.hpp` after `hist.artifacts.corrupt_bearer` (the 129th):

| # | Stream | Key (a, b, k) at year t | Drawn |
| --- | --- | --- | --- |
| 130 | `hist.artifacts.cast_out` | ruler: (artifact a, civilization c, reign number n ≥ 1); bearer: (artifact a, figure f, 0) | at most once per (a, c, n) and per (a, f) (5.2) |

The two key families are disjoint because k ≥ 1 for a ruler and k = 0 for a bearer. Civilization and figure ids may be equal as numbers, but the third word tells the families apart. One stream is enough, unlike P5-11's streams 128 and 129, which share k = j. Every draw is `D_at(hist.artifacts.cast_out; t; a, b, k)` at the period year t of the corruption draw that called it, made through the keyed `draw` as P5-11's corruption draws are (`artifacts_corrupt.cpp`), so a deferred Q4 evaluation gives the same value. u = `pick(…, 1000)`, and the figure casts the artifact out exactly when u < q. Streams 1 to 129 keep their keys. All arithmetic is int64 with checked multiplication; `div` is floor division of non-negative values; Y is the step's year.

# Part 1. Rules

## 3. What is cited today (diagnosis, from the code at 0.31.0)

| Decision | Reads a corrupted temper or general | Cites the corruption at 0.31.0 | Where |
| --- | --- | --- | --- |
| `war_declared` (T2, Q4) | strain through `tau()` (warlike 2000 against steady 1000) | **yes**, whenever the attacker's reign has a corruption in force (`reign_brief(a).corrupt_event`) | `conflict.cpp` declaration, P5-11 7.7 |
| `sacked` by a Butcher's side | `corrupt_sack_permille` (1000 shipped) | **yes**, the `bearer_corrupted` | `conflict_war.cpp` `fall`, P5-11 7.8 |
| `sacked` under a corrupted ruler | nothing: the sack chance has no temper term | no | `fall` |
| `spoils_shared`, `spoils_withheld` | `spoils_permille(winner)` through `tau()` (grasping −400) | no | `alliances.cpp` spoils settlement |
| `alliance_betrayed` (motive 0, grasping) | `temper(attacker) == 3` through `tau()` | no; it cites the `war_declared`, which may itself cite the corruption | `alliances.cpp` `betrayal` |
| `ally_refused` (factor f5, grasping) | `temper(z) == 3` | no | `alliances.cpp` `calls` |
| cult suppression | `temper_of(c)` | no | `pantheon_cults.cpp` |

The critic's counts (s183 1 of 14, s34 4 of 19, s65 2 of 10, s89 0 of 10) follow from this table. Half of all corruptions are grasping (`corrupt_warlike_permille` 500), and a grasping corruption is cited only by a declaration made while it is in force, which is rare because grasping leaves strain at 1000. A warlike corruption of a realm at peace that wins no war is cited by nothing. Bearer corruptions are cited only through sacks.

## 4. Corruption citations (item 1; amends P5-11 7.7, 7.8, P3-06 7.5, P5-04 6.6 and 6.11)

**In force.** A corruption of c is in force when `reign_brief(c).corrupt_event` ≠ 0. Its temper is τ' = `reign_brief(c).corrupt_temper` (new field, 12.1) and the reign's drawn temper is τ = `reign_brief(c).temper` (new field).

A decision **cites** the corruption event e_c when the rule below holds. The cause is added to the event's causes, which stay ascending and distinct. No draw, key or template changes because of a citation. Readers that look for one cause of these events must look for it by kind, as P5-04a already requires for battles.

| # | Event | Condition (all at the decision, read live) | Rule change besides the cause |
| --- | --- | --- | --- |
| C1 | `war_declared` | as 0.31.0: the attacker has a corruption in force | none |
| C2 | `sacked` (Butcher) | as 0.31.0 | none |
| C3 | `sacked` (corrupted ruler) | the taker x has a corruption in force with τ' = 1 (warlike) and `corrupt_ruler_sack_permille` > 0 | **new term**: P3-06 7.5 item 1's sack chance becomes `min(1000, sack_base + h × sack_hostility div 1000 + [Butcher] corrupt_sack_permille + [C3] corrupt_ruler_sack_permille)` |
| C4 | `spoils_withheld` | the principal (the winner) has a corruption in force and s = `spoils_permille(winner)` − `spoils_permille_drawn(winner)` < 0 | none (the grant already reads τ') |
| C5 | `spoils_shared` | as C4 with s > 0 | none |
| C6 | `alliance_betrayed` | motive 0 (the grasping temper), with a corruption in force on the betrayer, τ' = 3 and τ ≠ 3 | none |
| B (L-11, as built) | `battle_led` and the other battle kinds won by a side whose general carries a `bearer_corrupted` event | `corrupt_battle_permille` > 0 | **new term** ("the Butcher gives no quarter"): the defeated side's dead rise by `dead × corrupt_battle_permille div 1000`, where dead is the loser's dead after the toll spread, by `min(extra, max(0, force − dead))` so never above the defeated force and never lower; the battle cites the general's `bearer_corrupted`. Only the winning principal's general counts (allies field none), and a general counts by his `bearer_corrupted` whether or not he still bears the artifact (P11a-R1) |

As built: a sack's causes (the siege event, the 118, the 117) are sorted and made distinct in one place (R11a-7). For C4 and C5, s is computed after the grant and the cause is added only when a corruption is in force on the winner's reign; s = 0 cites nothing. C6 reads `reign_brief(attacker)` (R11a-6). `spoils_permille_drawn` returned the steady temper's term for a realm with no reign at 0.32.0 (P5-11a audit A1); P5-11b fixed it to return 0 (12.1). No world byte depended on it, since C4 and C5 need a corruption in force and so a reign.

Reading of "swayed" (**L-1**): a decision cites the corruption only when the corruption moved that decision in the direction of its outcome. C4 and C5 compare the corrupted grant term with the drawn one. In C6, the drawn temper alone would not have given motive 0. In C3 the cited corruption added the term. C1 is kept as built: a declaration made while a corruption is in force always cites it, since strain builds over years and cannot be split between causes. With the shipped table only C4 and C5 arise from s ≠ 0. τ' = 3 against any drawn temper other than grasping gives s < 0 (−400, or −800 against `just`). τ' = 1 against `just` gives −400. τ' = 1 against `grasping` gives +400, which is C5.

Not cited (**L-1**): `ally_refused` (a refusal is the absence of a war decision, and its motive value already names the grasping factor), cult suppression, and battles (a Butcher's `battle_led` already cites its arms' `artifact_made`). They are listed in section 20. As built, L-11 (row B above) makes a battle won by a Butcher cite his `bearer_corrupted`; the other exclusions stand.

**Faith corruptions.** A corruption by faith (P5-11 6.13) is an ordinary in-force corruption of the reign and cites by C1 to C6 the same way.

**Visibility.** As P5-11 7.7: a corruption written in a T3 pass acts on conflict's T6 sieges of the same year (C3 reads the view live), on the spoils of the same year's T6, and on the next year's T2 declarations and betrayals.

## 5. Casting out (item 2; Paul: "a very wise or very strong individual can see the corruption of the blade and choose to cast out the item, but only some moderate percentage are strong enough to do this, so sometimes the line of corrupted individuals is long, other times shorter")

### 5.1 Who and when

**When.** The test comes at the moment of temptation. It is made exactly when a corruption draw of P5-11 6.11 (a kept exposure) or 6.12 (a bearer) succeeds, that is, when u < p for a ruler or u < `corrupt_bearer_permille` for a bearer, and **before** the corruption is written. If the figure passes the sight test, it casts the artifact out and is not corrupted. If it fails, the corruption follows exactly as at 0.31.0, with the τ' already drawn.

**Who.**

| Figure | Tested | Key |
| --- | --- | --- |
| the reigning ruler of c, for an artifact **kept** by c (6.11), when `name_rulers` is true | yes, at most once per (artifact, reign) | (a, c, n), n = `reign_brief(c).number` |
| a general (role 3) or hero (role 4) bearing an evil artifact (6.12) | yes, at most once per (artifact, figure) | (a, f, 0) |
| a ruler exposed **by faith** (6.13) | no: the relic lies in a temple and is not the ruler's to cast (as built, L-15: faith corruptions are rare in generated worlds, the integration sweep finding them in one world of 52, turbulent 512 seed 1, and a forced fixture shows one enshrined relic corrupting 88 rulers in turn; one realm gets at most one faith corruption per period of `corrupt_years` and per reign) | — |
| a champion (role 6) | no: it is immune and draws nothing (P5-11 L-18) | — |
| a ruler with `name_rulers` false | no: there is no figure to be wise (the event needs one) | — |

A ruler whose test failed and who is corrupted is tested no more for that artifact in that reign. If the corruption is lifted (the artifact leaves and comes back in the same reign), a later successful draw corrupts again with no test (`cast_tested_`, 5.5). A bearer is corrupted at most once in its life (P5-11 6.12), so its one test per artifact is all it gets. A bearer of two evil artifacts is tested once on each, the smaller id first.

Reading (**L-2**): the test happens only at a corruption draw that succeeds, not at the first evaluated period and not when the artifact arrives. Tested at arrival, with a ruler's per-period chance of 80 per mille every 55 years, most rulers would be tested long before the relic ever reached for them, and most relics would be cast out before corrupting anyone. Chains would then be 0 or 1 long, which is not Paul's "sometimes long". Tested at temptation, the length of a line of corruptions is roughly geometric in q: with q ≈ 0.28, P(chain ≥ 5 | it starts) ≈ 0.72⁵ ≈ 19%, and chains also end by the existing moves (taken, buried, lost).

### 5.2 The chance (integers, per mille)

```
ruler (figure of the reign, temper τ = reign_brief(c).temper, the drawn one; t the period year):
    q = cast_out_permille.ruler
      + cast_temper_permille[τ]                                   // may be negative
      + (reign_permille(c, t) ≥ cast_reign_long_permille ? cast_reign_permille : 0)
general f (B = brief(f)):
    q = cast_out_permille.general + (B.skill ≥ cast_skill_min ? cast_skill_permille : 0)
hero f:
    q = cast_out_permille.hero + (B.slew_might > 0 ? cast_slayer_permille : 0)
q = clamp(q, 0, cast_max_permille)
if cast_max_permille = 0: no test, no draw (I3)
u = pick(D_at(hist.artifacts.cast_out; t; key of 5.1), 1000); cast out iff u < q
```

**The reign read (as built, audit A2; P5-11b 9).** The ruler's test reads **the reign in place when the pass runs**: n = `reign_brief(c).number`, the drawn temper τ and `reign_permille(c, t)` against that reign's start. For a period deferred past a succession (Q4), this is the later reign, which is also the reign P5-11 r4 corrupts, and the key word n is that reign's number. P5-11b 5.3 later adds the rising term `min(n_a × cast_repeat_permille, cast_repeat_max_permille)` before the clamp (n_a: the artifact's earlier events 117 and 118).

Wisdom and strength come from qualities figures already have (**L-3**). A ruler's wisdom comes from the drawn temper (a just or peaceable ruler sees more clearly than a warlike or grasping one, whom the gift feeds) and from a long reign so far (`reign_permille` as P5-06's `the Old` measures it, in per mille of the race's generation, at year t). A general's strength is his skill (600 to 900 shipped, at least `cast_skill_min` 800, so about a third of generals). A hero's strength is having slain a monster (`slew_might` > 0 at the pass). No camp factor: an evil people is already shielded by `corrupt_camp_permille` before the draw.

Starting values (taste, calibrated in 15.2): `cast_out_permille` {ruler 200, general 200, hero 200}, `cast_temper_permille` {steady 50, warlike −150, peaceable 100, grasping −150, just 250}, `cast_reign_permille` 150 at `cast_reign_long_permille` 500, `cast_skill_permille` 200 at `cast_skill_min` 800, `cast_slayer_permille` 200, `cast_max_permille` 600. These give means of about 295 for rulers (temper mean +20, about half the reigns long), 267 for generals and 260 for heroes: about 28% of temptations end in a casting-out. **Shipped** after calibration: `cast_out_permille` {ruler 150, general 170, hero 400}; every other value of this paragraph as started.

### 5.3 Where it goes (a definite place; Paul, 2026-11-29)

Paul confirmed the lead's reading on 2026-11-29: one test per figure and artifact (5.1), the relic lost at a named place, and an event of its own. He added one requirement: **the player must be able to find the cast-out artifact later.** Its holding row therefore carries a definite place that P6's sites and quest hooks read as they stand, with no other table and no recomputation.

The artifact becomes **lost in the wilds**. Its new holding is state 4 with holder type 5 (a region), and its place columns are:

| Column | Value |
| --- | --- |
| `holder`, `region` | R: `seat(c)`'s region when c is alive and its seat is not 0, else c's home region (as event 118's region). c is the ruler's realm, or the bearer's `figure.civ` |
| `x`, `y` | the cell: `height_cell(ctx, R)` (P5-02 6.6.1: the highest land cell of R not taken by a standing settlement or open site, ties as there) when there is one, else R's seed cell (`field_place`) |
| `settlement` | 0 for a height cell (free by construction). For the seed-cell fallback, the standing settlement on that cell when there is one, else 0 |
| `site` | 0 for a height cell. For the fallback, the open site on that cell when there is one (the smallest id), else 0 |

As built (R11a-2): the height cell is `MonstersSubsystem::height_cell(ctx, R)`, which takes every settlement's cell and every open site's cell of R; without the monsters subsystem (a test seam) the seed cell is used. On the seed-cell fallback, "standing settlement" is status thriving or declining, and the site is the smallest-id open site (`SiteBrief::open`) on the cell. No generated world at 0.32.0 used the fallback.

So the place is always a region and a cell of that region. A settlement or site is named whenever one stands on the cell. The cell is fixed when the holding opens and never changes, and the holding stays open to E. P6 reads (`region`, `x`, `y`, `settlement`, `site`) of the open holding of every artifact whose `status` is 4 and whose holding event is a kind 119, and makes the site or quest hook there. Two artifacts cast out in one region may share a cell (a cairn of cast-away things), which P6 may treat as one site. `artifact_place_at` and the timeline's `artifact_at` give this place for any year from the event on.

It never re-enters history (Q-P5-11-6, Paul: "Yes"; P5-11 invariant 6): no move of 6.7 reads a region-held lost artifact. It lies at a named region and a fixed cell, which is a place the player can find. The timeline's `artifacts_placed` includes it, so the map draws glyph 24 there. Nothing else in the viewer changes.

Reading (**L-4**): lost is a better fit than buried or enshrined. *Buried* (state 5) is held by a dead figure, and the caster is alive. *Enshrined* (state 6) needs an open site, and a temple can be suppressed, which moves its relics by M14 and would bring the artifact back into history against Q-P5-11-6. A sealed site would need a new site kind and a schema code. The highest free cell of the realm's own region reads as "carried up into the hills and cast away", is near the court (a quest starts there), and is computed by an existing const function with no draw.

### 5.4 The event, the figure's mark and the ruler's name

**Event 119 `artifact_cast_out`** (8.1 of section 10). The participants are the artifact, the civilization c, the artifact's god and the **figure** who cast it out. For a ruler:

- f = `reign_brief(c).figure` when the reign is named;
- otherwise f = `figures.next_figure_id()`, taken before the append, and the reign is **named by the deed** after the append: P5-06 6.4 rule 3 with `artifact_cast_out` added to its kinds, record event e, no event appended, `office_from` the reign's start, as `corrupt_reign` does. It is fatal when the figure created does not have id f.

The causes are the open holding's `event`, the artifact's `made_event` and the artifact's **latest corruption event** (the largest id among its events 117 and 118), when it has one. They are listed ascending and distinct. **L-5**: this last cause is what links the end of a line of corruptions to its last victim.

**The mark.** The figure earns the deed **`cast_out`** (new `history.figures` deed, appended after `corrupted`): 1 when an event 119 names the figure, else 0. The figure also earns an epithet by the entries of 6.1: `the Wise` (ruler), `the Unbowed` (general), `the Steadfast` (hero). The report's figure line gains the deed `cast out ar<id> <name>` (8.6).

**`FiguresSubsystem::cast_out(StepContext& ctx, std::int64_t figure, std::int64_t civ, std::int64_t event)`**, for `ArtifactsSubsystem` only. It names the reign as above for a ruler (fatal if c has no reign, is ended, or has a corruption in force). For a general or hero it is fatal unless the figure lives, has role 3 or 4 and is not corrupted; as built, "lives" is status 1 or 2 (`Brief::alive`), while `corrupt_bearer` requires status 1 (R11a-3; an uncorrupted hero of status 2 cannot occur with the shipped rules). The artifact's latest corruption of L-5 is kept as `Artifact::last_corruption`, set when its event 117 or 118 is appended (R11a-5). It sets the deed. Nothing else changes: a general keeps serving his war, minus the arms; a hero stays its realm's hero.

### 5.5 The pass (amends P5-11 6.11, 6.12; order unchanged)

The corruption pass keeps its place and its order: at the end of every step after the seats, lifting in T3, T4, T6 and Q4, then in T3 and Q4 the rulers' draws (civilizations ascending, their exposures in ascending artifact id, periods ascending) and the bearers' draws (artifacts ascending). The test sits inside each successful draw:

```
rulers, kept exposure of a by c, period j at t (after P5-11's in-force and Q4 budget checks, and its draw u, p, τ'):
    if u < p:
        n = reign_brief(c).number
        if cast_max_permille > 0 and name_rulers and (a, c, n) ∉ cast_tested_:
            insert (a, c, n) into cast_tested_
            if pick(D_at(cast_out; t; a, c, n), 1000) < q_ruler(c, t):
                cast_out_of(ctx, c, a, role 1); periods(h) = j; stop a's periods (next artifact)
                continue with c's next exposure
        corrupt(ctx, c, a, τ', 0)                                    // as 0.31.0
faith exposure: unchanged (no test)
bearers, a borne by f, period j at t (after P5-11's checks and its draw u):
    if u < corrupt_bearer_permille:
        if cast_max_permille > 0 and (a, f) ∉ cast_tested_:
            insert (a, f) into cast_tested_
            if pick(D_at(cast_out; t; a, f, 0), 1000) < q_bearer(f):
                cast_out_of(ctx, f's civ, a, B.role); periods(h) = j; next a
        corrupt_bearer(ctx, f, c, a, B.role)                         // as 0.31.0
cast_out_of(ctx, c, a, role):
    R, cell by 5.3; f by 5.4
    append artifact_cast_out e (year Y, region R, settlement 0; causes 5.4; value role)
    move(a, Y, e, lost at (R, cell))                                 // P5-11 6.2
    figures.cast_out(ctx, f, c, e)
```

The event is charged to c in Q4. Its budget is the one P5-11's check takes before the corruption draw: the casting-out replaces the corruption, so a period still writes at most one event. `cast_tested_` is an ordered set (`std::set<std::tuple<int64, int64, int64, int64>>`) of (family 0 ruler or 1 bearer, a, c or f, n or 0), held as ids. Resume rebuilds it by the replay. P5-11 6.10 item 6 ("the corruption pass moves no artifact") becomes: it moves an artifact only by `cast_out_of`, and creates a figure only through `corrupt_reign` or `cast_out` (a ruler named by the deed). Loops run over ids up to a count taken first, and members are re-read by index after every append and move (lint rule `history-member-held-reference`).

As built (R11a-4): the test is skipped when `history.figures.name_rulers` is false or `cast_max_permille` is 0, and then nothing is inserted into `cast_tested_` and stream 130 is not drawn. The `n` and `q_ruler(c, t)` above are read from the reign in place when the pass runs (5.2, audit A2). P5-11b 3.2 later adds the Q4 deed-budget wait before the test.

P5-11 6.7's "No other event moves an artifact" now reads: "No other event moves an artifact, apart from the casting-out of 5.5 (event 119, written by the corruption pass)."

## 6. Epithets (item 3; critic F3, F6; amends P5-06 4.3, 6.10, P5-11 4.3)

### 6.1 Every corrupted figure is remembered by it

Shipped `epithets` (`game/data/history/figures.toml` and both fixture roots) are reordered so that, in each role, the `corrupted` entry is **first** and the `cast_out` entry **second**, each with `min` 1 and **`substantial` 1**. P5-06's rule `substantial > 0 and v ≥ substantial` then picks them whatever `epithet_repeat_max` says. This is a data change: P5-06's code already exempts a substantial deed from the cap.

| role | first | second | then (unchanged order) |
| --- | --- | --- | --- |
| ruler | `the Dark` (corrupted) | `the Wise` (cast_out) | `the Conqueror`, `the Faithless`, `the Last`, `the Victorious`, `the Old`, `the Founder` |
| general | `the Butcher` (corrupted) | `the Unbowed` (cast_out) | `the Unbeaten`, `the Hammer` |
| hero | `the Forsworn` (corrupted) | `the Steadfast` (cast_out) | `{slayer}` |

New data check **`figures_epithet_deed_first`**. For each role, an entry with deed `corrupted` or `cast_out` comes before every other entry of its role, `corrupted` before `cast_out`, and each has `min` 1 and `substantial` 1. The message is `epithets[<k>]: deed <d> must lead its role with min 1 and substantial 1`. The `zero` fixture tuning keeps the list as shipped.

Reading (**L-6**): `the Dark` moves ahead of `the Conqueror` and `the Faithless`. A corrupted conqueror is now remembered as dark, which is the story the critic asked to see told consistently. The cost is that a few conquerors lose `the Conqueror`. The epithet counts of FG11 are judged without the three corruption and three cast-out texts (15.1).

### 6.2 No epithet before the deed (Paul rule 4: "OK")

**The earning event** of a figure f, `HistoryView::epithet_event(f)` (new, computed at load, 0 none), is set only when f's stored `epithet` is not empty:

- the smallest id among f's corruption events: events 118 whose `figure` is f, and events 117 whose ruler `ruler_at_event(civ, e)` is f;
- else the smallest id among events 119 whose `figure` is f;
- else 0.

**The rule.** When the text of event e is rendered (`render_event`, `render_event_linked`; every place a chronicle sentence, milestone or browser detail is made), every display name of f inside it (a participant, `{civilization:under}`, any form that names a figure) omits the epithet when `epithet_event(f)` ≠ 0 and e < `epithet_event(f)`. A regnal number is still shown. Lines that are not event sentences (`[figures]`, `[artifacts]`, realm lines, hover text) show the name as at E. The rule is exact for the shipped data because of 6.1's check: a figure with a corruption carries the corrupted epithet, and one with a casting-out and no corruption carries the cast-out epithet.

As built (R11a-9): `epithet_event` is computed in `HistoryView::load` after the reigns, from the participants in event order; the rule is applied in the renderer at every figure name it produces, so the browser's linked text and milestones follow; the name without epithet keeps the regnal number. P5-11b 5.4 extends the rule (the earning 117 or 118 itself omits the epithet; template 119 uses `{figure:bare}`).

Sample: s125's e996 (critic F6) becomes `Kuk-Grugg of … took up the hunt`, and e1008 onward reads `Kuk-Grugg the Forsworn`.

### 6.3 The dark gift's wording (critic F4; Paul, 2026-11-29; amends P5-11 8.1, 8.2, 4.4a)

**Diagnosis.** P5-11's `artifact_made` template begins `In answer to <cause word>, ` and uses `bestowed … upon` for every god. For the evil occasions (`divine_curse`, `divine_mark`, `divine_bless` with `god_camp` evil, `cult_adopted` with `god_camp` evil), the result reads as though the cursed realm had answered (s34 e298 to e299: `sent a pestilence upon the Court of Cooglie`, then `In answer to a curse laid, Slakkugg … bestowed …`). The temptation is never stated.

**Value.** Kind 111 gains a third value, **`gift`** (range 1–3), appended after `deep`:

- 1: `maker_kind` 1 to 3;
- 2: `maker_kind` 4 and the god's camp is not 2;
- 3: `maker_kind` 4 and the god's camp is 2 (evil).

It is derived from the row at the making, with no draw. Reader check (after P5-11's checks of 111): `gift` equals this rule, `artifact_made gift <g> does not match maker_kind and the god's camp`.

**Template** (data, `history.report`; replaces P5-11 8.2's row with the r4 cause words):

```
{@causes:war_declared=the coming of war,sacked=the sack of a city,civ_conquered=a realm conquered,succession_disputed=a throne disputed,hero_rose=a hunt begun,settlement_overrun=a town overrun,deep_woken=a horror woken in the deep,divine_champion=a champion raised,cult_founded=a cult founded|In answer to |, }{maker:all}{god:titled}{maker_kind?| forged| forged| wrought|}{gift?|| bestowed| offered} {artifact}, {artifact:kind},{maker_kind?| for| for| for|}{gift?|| upon| to} {civilization}{maker_kind?|| at the forges of ||}{maker_realm:all}{@causes:divine_curse=in its affliction,divine_mark=under the mark it had set,divine_bless=as the price of its favour,cult_adopted=to bind it to the new faith| |}.
```

The leading map is the nine words as shipped (`war_declared`, `sacked`, `civ_conquered`, `succession_disputed`, `hero_rose`, `settlement_overrun`, `deep_woken`, `divine_champion`, `cult_founded`). The shipped map has no words for `tower_founded` or `book_written` (r1 listed `a tower raised` and `a book written` as shipped words, which they were not), so a staff's sentence has no `In answer to` prefix (R11a-1, P11a-R2, P5-11b 9). The four evil occasions move from the leading map to the trailing one, so they never print `In answer to`. `@causes` takes the first cause whose kind its map lists (P3-04 8.4). An artifact's causes are its occasion and at most a `delving_deepened`, so at most one of the two maps renders. An evil god's champion gift keeps `In answer to a champion raised`, and its verb becomes `offered … to`.

Samples (critic's s34; illustrative names):

- `Slakkugg the Plague-Bringer offered the Sword of Aetho, a sword, to the Court of Cooglie in its affliction.`
- `Kraalzo the Red Banner offered Driz, a spear, to the Warrens of Geeb-Kreek as the price of its favour.`
- `Murn the Hollow Keeper offered the Reliquary of Snutch, a reliquary, to the Gub Horde to bind it to the new faith.`
- A good god, unchanged: `In answer to a champion raised, Ormala the Keeper of Oaths bestowed the Silver Helm of Ithil, a helm, upon the House of Finen.`

Rule changes: none. The occasions, chances and holdings stay as P5-11 r4.

## 7. Housekeeping (item 6; audit A1, A2; no world change)

- **A1.** P5-11 6.13 and 14 read "j ≤ 12,000 (`MAX_HISTORY_SPAN` 12,000 over `corrupt_years` ≥ 1)". `corrupt_periods` gains the faith family's guard: it is fatal when j ≥ `FAITH_KEY_OFFSET`, with the message `history: artifacts: kept exposure of c<c> to ar<a> exceeds its periods`.
- **A2.** In 6.3's making, when the class κ' is not staff and e has no god participant (the smith case), and `figures_` is null, return false **before** the kind draw on stream 123. In the shipped build `figures_` is always set, so no world byte changes.

# Part 2. History report v13 (amends P3-07; new section 36)

## 8. Report text

### 8.1 Version

The header is **`# worldgen history v13`** at both levels, and `report --help` prints it. The growth rule holds.

### 8.2 Epithets

Section 6.2 applies to every chronicle sentence at both levels.

### 8.3 Grouped artifact lines (critic F5; Paul rule 3: "OK"; extends P5-04a 12.4)

In `[chronicle]` (both levels), consecutive listed events of kind `artifact_taken`, `artifact_hoarded` or `artifact_recovered` of **one year** form a **group** when their sentences are equal with the **artifact span** replaced by a marker. The artifact span is the artifact's linked name, then `, `, then its kind form (`artifact_kind_text`), then the `,` that follows it when the next character is `,`. A group of two or more prints as one line, as P5-04a 12.4 prints its groups:

`<year> e<id>[, e<id>…] <key>/<salience>: <sentence with the marker replaced by the joined names>`

The names are joined **without** their kind forms: `A and B`; `A, B and C`; for n ≥ 4, `A, B and <n−2> more`, with the first two in event order. Each name keeps its link in the viewer's text. The summary set and the shown count are unchanged (they count events, not lines), and the events stay one per artifact.

Examples (critic's s183 e1615 to e1620; illustrative names):

- `1503 e1615, e1616, e1617, e1618, e1619, e1620 artifact_taken/40: After the sack of a city, the Gub Horde took the Sword of Mulibramm, the Hauberk of Drudin and 4 more from the Kingdom of Cear.`
- `1342 e1164, e1165, e1166, e1167, e1168 artifact_hoarded/50: After the fall of a hold, the Eyeless of Khammdi carried Kazrak, the Helm of Durn and 3 more off from Mailimurin Hold to its hoard.`
- `1445 e1268, e1269 artifact_recovered/50: After the slaying of its keeper, the Kingdom of Cear recovered Kazrak and the Helm of Durn from the hoard of the Eyeless of Khammdi.`

Not grouped (**L-7**): `artifact_lost` (its verb `was` would need agreement) and `artifact_buried` (one per grave). Both are in section 20.

### 8.4 `[artifacts]` (amends P5-11 10 items 2, 8, 9)

- **Count line**: append `, cast out <k>` after `bearers corrupted <b>` (k: events 119).
- **A kept artifact names its seat**: `; kept by c<id> <name> at s<id> <name> since …`, where the settlement is the holder's `civilization.capital` at E. The ` at …` part is left out when the capital is 0. A kept holding open at E is always of an alive realm (P5-11 invariant 1).
- **A cast-out artifact** (open holding of state 4 opened by an event 119): the present part is `; cast out by f<id> <name> of c<id> <name> into rg<id> <name> since <year> e<id>` in place of `; lost in rg<id> <name> since …`. The figure is shown by its name as at E.
- **Summary order** (critic F8; Paul rule 5: "OK"): by rank, then by the existing key (holdings descending, id ascending). The ranks are 0 evil (`; evil`), sub-ordered by its events 117 to 119 descending first; 1 hoarded; 2 buried; 3 lost (cast out included); 4 enshrined; 5 borne; 6 kept. The first `SUMMARY_ARTIFACTS_MAX` (8) are shown, then `  and <n> more`. **Full** stays in id order (**L-8**).
- **Full**: the `corrupted:` line also lists the artifact's event 119, as `<year> cast out by f<id> <name> of c<id> <name> e<id>`, in event id order with the corruptions. As built (R11a-11), the line is printed, still headed `corrupted:`, when the artifact has a 119 and no corruption.
- As built (R11a-11): an evil artifact is rank 0 whatever its state, ordered by its count of events 117, 118 and 119 descending; a non-evil artifact is ranked by its status. P5-11b 10.4 later replaces this summary order (hoarded, lost and buried relics above kept ones, with two reserved lines).

Example (summary; illustrative):

```
artifacts: 36 (kept 28, borne 2, hoarded 1, lost 3, buried 1, enshrined 1); made by smiths 22 (for other realms 4), casters 3, gods 11; of deep iron 1; changed hands 12; evil 8, rulers corrupted 9, bearers corrupted 4, cast out 2
  ar9 Inse, an idol: made 1102 e1100 by g3 Slakkugg for c1 The Court of Cooglie; kept by c1 The Court of Cooglie at s14 Cooglie since 1102 e1100; evil, corrupted 5
  ar3 The Sword of Aetho, a sword: made 1020 e299 by g3 Slakkugg for c1 The Court of Cooglie; buried with f88 Gorbag the Butcher in rg12 the Greyfells since 1135 e1135; evil, corrupted 2
  ar5 Driz, a spear: made 1210 e640 by g3 Slakkugg for c4 the Gub Horde; cast out by f141 Maela the Steadfast of c4 the Gub Horde into rg7 the Hollow Downs since 1388 e1402; evil, corrupted 3
```

### 8.5 `[civilizations]` `artifacts:` line (amends P5-11 10 item 3, r2 8, r3 9)

- **Collapsed repeats** in the part `corrupted by`: the realm's events 117 and 118 are grouped by artifact, ordered by each artifact's first event. An artifact with one event prints `ar<id> <name> e<id>`. One with n ≥ 2 prints `ar<id> <name> x<n> e<first> to e<last>`. `REALM_PART_MAX` (4) counts the collapsed entries, then ` and <n> more`.
- **New part**, last: `; cast out ar<id> <name> e<id>[, …]`, the realm's events 119 (civilization c), ascending, with the same cap.

Example: `  artifacts: made for it ar9 Inse e1100; holds ar9 Inse; corrupted by ar9 Inse x5 e1237 to e2265, ar3 The Sword of Aetho e853`

### 8.6 `[figures]` (amends P5-11 10 item 8, r3 9; critic F3)

- **Reign tag.** It becomes `(reign <n>, <drawn temper>[, <τ'> from <year>]…)`, with one ` , <temper word> from <year>` for each event 117 of the reign, ascending. At summary it is the same without `reign <n>, `. Example: `reigned 1210-1262 (reign 23, peaceable, warlike from 1237)`, or `(reign 4, steady, warlike from 1300, grasping from 1350)`.
- **Deeds.** A ruler's `corrupted to <temper> by ar<id> <name>` becomes `corrupted by ar<id> <name>`, since the tag now carries the temper. Every role gains `cast out ar<id> <name>` for an event 119 naming the figure. Order as built (P11a-R3): the `corrupted by` deeds in event order, then the `cast out` deeds in event order.

### 8.7 `[stats]` (full; appended after P5-11 r4's three, in this order)

| Stat | Definition |
| --- | --- |
| `artifacts_cast_out` | events 119 |
| `cast_out_by_rulers`, `cast_out_by_generals`, `cast_out_by_heroes` | events 119 by `role` 1, 3, 4 |
| `cast_out_after_corruption` | events 119 whose artifact has an event 117 or 118 of smaller id |
| `corruption_chain_max` | the largest number of events 117 and 118 of one artifact |
| `corruptions_cited` | events 117 and 118 cited by at least one `war_declared`, `sacked`, `spoils_withheld`, `spoils_shared` or `alliance_betrayed` |
| `sacks_by_corrupted_rulers` | `sacked` citing an event 117 |
| `spoils_by_corrupted` | `spoils_withheld` or `spoils_shared` citing an event 117 |
| `betrayals_by_corrupted` | `alliance_betrayed` citing an event 117 |
| `battles_by_butchers` | battles citing an event 118 (L-11; as built, appended last, so the block has eleven stats) |

As built (L-11): `corruptions_cited` also counts citations by the four battle kinds.

### 8.8 Length

At summary, the grouping removes lines (about 2 to 6 a world with takings). Each event 119 is a summary candidate (salience 50), estimated at 0 to 3 a world. `[artifacts]` and realm lines keep their counts, and a collapsed realm line is shorter. The bound is **T18 kept**: default median ≤ 750, `civs4` median ≤ 1,100.

# Part 3. Data, catalogue, readers, seams

## 9. Data and tuning

`history.artifacts` (`game/data/history/artifacts.toml` and both fixture roots) appends, all required, in this order:

| Field | Type | Start | Code default | Meaning |
| --- | --- | --- | --- | --- |
| `cast_out_permille` | record {`ruler`, `general`, `hero`} int(0, 1000) | 200, 200, 200 | 0, 0, 0 | base sight chance by role (5.2) |
| `cast_temper_permille` | record {`steady`, `warlike`, `peaceable`, `grasping`, `just`} int(−1000, 1000) | 50, −150, 100, −150, 250 | 0 each | added for a ruler by its drawn temper |
| `cast_reign_permille` | int(0, 1000) | 150 | 0 | added for a ruler whose reign so far is long |
| `cast_reign_long_permille` | int(0, 10000) | 500 | 0 | "long": `reign_permille(c, t)` at least this |
| `cast_skill_permille` | int(0, 1000) | 200 | 0 | added for a general of high skill |
| `cast_skill_min` | int(0, 10000) | 800 | 0 | "high skill": at least this |
| `cast_slayer_permille` | int(0, 1000) | 200 | 0 | added for a hero who has slain a monster |
| `cast_max_permille` | int(0, 1000) | 600 | **0** | the cap on q; **0 turns casting out off** (no test, no draw; I3) |
| `corrupt_ruler_sack_permille` | int(0, 1000) | 300 | **0** | C3's term (0: no term and no C3 citation; I4) |
| `corrupt_battle_permille` (L-11, as built, last) | int(0, 1000) | 250 | **0** | the Butcher's battle term of 4 row B (0 off) |

**Shipped** (after calibration): `cast_out_permille` {150, 170, 400}, `corrupt_ruler_sack_permille` 1000 (L-12), `corrupt_battle_permille` 250, every other field at its start value. `history.artifacts` has 32 fields at 0.32.0 (37 after P5-11b).

The `artifacts-small` fixture (P5-11 4.6) adds `cast_out_permille` {500, 500, 500}, `cast_max_permille` 1000 and `corrupt_ruler_sack_permille` 1000, so that both outcomes of the test and C3 occur. The `zero` fixture tuning keeps the shipped values.

`history.figures`: the `deed` enum gains **`cast_out`**, appended last. `epithets` are reordered and extended as 6.1, with the check `figures_epithet_deed_first`. `history.report`: template 119 (10.2).

## 10. Catalogue

### 10.1 Kind 119 (appended after 118)

| id | key | caused | region | settlement | roles (seq: role, entity type, min–max) | values |
| --- | --- | --- | --- | --- | --- | --- |
| 119 | `artifact_cast_out` | 1 | 1 | 0 | 1 `artifact` artifact; 2 `civilization` civ; 3 `god` god; 4 `figure` figure | `role` (1–4; only 1, 3, 4 occur) |

- `civilization` c is the ruler's realm, or the bearer's `figure.civ`. `god` = `artifact.god` (camp 2). `figure` is the one who cast it out (for a ruler, the recorded ruler named as 5.4). `role` is the figure's role. Region R as 5.3; year Y. Causes as 5.4. Charged civilization (Q4): c.
- Browser: group **`artifacts`** (10) (`history_browser.cpp` gains `{"artifact_cast_out", EventGroup::artifacts}`); `ALL_GROUPS` is unchanged. `event_symbol` is plain. Marker: no new glyph, since the artifact's glyph 24 is drawn at its new place by `artifacts_placed`. No companion; it is not a companion of any kind.
- Viewer (viewer engineer, the only viewer work): the headless check B16's expectation for the `artifacts` group includes kind 119 when the check world has one (no new check world).

### 10.2 Template and salience (data, `history.report`)

| key | sal. | template | summary? |
| --- | --- | --- | --- |
| `artifact_cast_out` | 50 | `{@causes:artifact_corrupted=a ruler turned by it,bearer_corrupted=a bearer turned by it\|Mindful of \|, }{figure} of {civilization} saw {artifact}, {artifact:kind} of {god:titled}, for what it was and cast it out into the wilds of {@region}.` | yes |

P5-11b 5.4 and 6.2 (0.33.0) change this template to `{figure:bare}{role?| the Wise|| the Unbowed| the Steadfast} of {civilization} saw the evil in {artifact}, {artifact:kind} of {god:titled}, and cast it out …`; the row above is the 0.32.0 text.

`@causes` takes the first cause whose kind is listed (P3-04 8.4), so the prefix appears only when the casting-out ends a line of corruptions. Samples (illustrative): `Aldric II the Wise of the Kingdom of Cear saw the Crown of Aldmar, a crown of Ghor the Red Banner, for what it was and cast it out into the wilds of the Greyfells.` · `Mindful of a bearer turned by it, Maela the Steadfast of the Gub Horde saw Driz, a spear of Kraalzo the Red Banner, for what it was and cast it out into the wilds of the Hollow Downs.` Salience 50, as the corruption it answers.

## 11. Reader checks (both readers, the one function of P5-11 9; after the checks of 118; `corrupt table 'event': row <k>: <reason>`)

1. `role` is 1, 3 or 4 and equals the `figure` participant's `role`: `artifact_cast_out role <r> is not the figure's`.
2. The `god` participant is the artifact's `god` and its `camp` is 2: `artifact_cast_out: ar<a> is not of an evil god`.
3. The artifact's holding closed by e (`until_event` = e) is (state 1, holder c) for role 1, or (state 2, holder the figure) for roles 3 and 4: `artifact_cast_out: ar<a> not held by c<c> or f<f> before e<e>`.
4. The holding opened by e has state 4, holder type 5, `holder` = `region` = the event's region, (`x`, `y`) in the map, `settlement` 0 or a settlement whose cell is (`x`, `y`), and `site` 0 or a site whose cell is (`x`, `y`): `artifact_cast_out: ar<a> not lost by e<e> at a definite place`.
5. For role 1, the figure is the ruler of c at e (`ruled` row open); for roles 3 and 4, it is alive at the event's year and `figure.civ` = c: `artifact_cast_out: f<f> not of c<c> at e<e>`.
6. The causes include the closed holding's `event` and the artifact's `made_event`, and the artifact's largest-id event 117 or 118 below e when there is one: `artifact_cast_out: ar<a> does not cite its holding, making and last corruption`.

P5-06's check on a ruler named by the deed accepts a record event of kind 119. P5-11's holding check (an opening event of state 4) accepts kind 119.

## 12. Seams

### 12.1 `FigureView` (amends P5-06 7.1, P5-11 7.3 and 7.7)

- `ReignBrief` gains `temper` (the drawn temper, 0 to 4; −1 with no reign) and `corrupt_temper` (τ' while a corruption is in force, else −1).
- `Brief` gains `skill` (role 3: the figure's `skill`; else 0) and `slew_might` (the might slain so far, as the deed `slew_might`; else 0).
- `virtual std::int64_t reign_permille(std::int64_t civ, std::int64_t year) const` (default 0): max(0, year − reign start) × 1000 div the generation of c's race; 0 with no reign.
- `virtual std::int64_t spoils_permille_drawn(std::int64_t civ) const` (default 0): `temper_spoils_permille` at the drawn temper; 0 with no reign.

### 12.2 `FiguresSubsystem`

`cast_out(ctx, figure, civ, event)` (5.4); the deed `cast_out` (a ruler's tally counted per reign, like `corrupted`; a flag for generals and heroes); rule 3's kinds gain `artifact_cast_out`.

### 12.3 `ArtifactView`

`virtual std::int64_t corrupt_ruler_sack_permille() const` (default 0), read by conflict in `fall` beside `corrupt_sack_permille()`.

### 12.4 Conflict and alliances

- `fall` (C3): read x's `reign_brief`. When `corrupt_temper` = 1 and the term > 0, add it and cite `corrupt_event`.
- Spoils (C4, C5): compute s after the grant. When the outcome matches the sign of s and a corruption is in force, cite it.
- `betrayal` (C6).

Both subsystems already hold `figures_`; conflict holds `artifacts_`.

### 12.5 `HistoryView`

`epithet_event(figure)` (6.2), with the renderers reading it.

## 13. Invariants (every seed; property tests and `check-world`)

1. Every event 119 passes section 11. Its year is at least the closed holding's `from_year` + `corrupt_years` (role 1) or + `corrupt_bearer_years` (roles 3 and 4).
2. At most one event 119 or one first event 117 per (artifact, reign), and at most one event 119 per (artifact, figure). No event 117 or 118 names the casting figure and that artifact in the same year as the 119.
3. **Replay.** The successful corruption draws of P5-11's replay (invariants 12 and 17) are exactly the events 117, 118 and 119 of kept and borne exposures. The reference replays stream 130 at each successful draw with 5.2's q, using the tested set, and finds a 119 exactly where u < q and a 117 or 118 where u ≥ q or the pair was already tested. Faith exposures give 117 only.
4. After an event 119, the artifact's holding opened by it is open at E: it stays in state 4 at the same place to E. Its cell (`x`, `y`) lies in region `region` (checked against the `region` layer). It is the height cell of 5.3 when one existed at the event, else the seed cell, with `settlement` and `site` as 5.3's table.
4a. Every `artifact_made` has `gift` as 6.3. Every one whose god is of camp 2 renders `offered … to` and no `In answer to` for the four evil occasions.
5. **Citations.** Every `sacked` whose taker had a warlike corruption in force at the sack's step cites it, provided `corrupt_ruler_sack_permille` > 0; and the same holds for C4 to C6 by their conditions. No event of these kinds cites an event 117 not in force at its year or of another realm. C1 and C2 as P5-11 invariants 11 and 15. As built: the sack of a falling refuge (P3-06 20.1, cited by a `refugees_settled`) has no sack chance for C3's term to sway and cites nothing (P11a-R4); with `corrupt_battle_permille` > 0, every battle won by a side whose general carries a `bearer_corrupted` cites it (L-11, 4 row B).
6. **Epithets.** With the shipped data, every figure named by an event 118, or recorded ruler of an event 117, carries its role's corrupted epithet. Every figure named by an event 119 and by no corruption carries its role's cast-out epithet. No other figure carries those six texts.
7. **Report.** No chronicle sentence of an event e names a figure f with its epithet when e < `epithet_event(f)`. Every grouped line covers two or more listed events of one kind and one year.
8. Every invariant of P5-11 holds, with 6.7's sentence and 6.10 item 6 as amended.

## 14. Determinism notes (for the auditor)

- There is one new keyed stream, 130, with keys of ids and the reign number, at the fixed period year t. The test sits after P5-11's draw and before the corruption is written, so the keys and order of streams 128 and 129 are unchanged.
- `cast_tested_` is an ordered set of id tuples, rebuilt by the replay. Iteration in the pass is unchanged (civilizations ascending, artifacts ascending, periods ascending).
- `height_cell` is const and draws nothing; its ties are as P5-02 6.6.1.
- Products: the q sums are below 3000 before the clamp; `reign_permille` is (year − start) × 1000, checked. No floating point and no unordered container.
- **I3** (proof obligation): with `cast_max_permille` 0, every history table is byte-identical to the same build with the test removed, apart from the catalogue rows of kind 119 and the content hashes of `history.artifacts` and `history.figures`. Stream 130 is never drawn and no figure gains `cast_out`.
- **I4**: with `corrupt_ruler_sack_permille` 0, no sack chance changes and no `sacked` cites an event 117.
- The report changes (6.2, 8) are text only. They are part of the cross-platform contract (`world-hashes.sh`), integer and ordered.

## 15. Targets and calibration

### 15.1 Targets (1024 defaults; A = seeds 0–99, B = 100–199)

| Target | Definition | Bound |
| --- | --- | --- |
| **CO1** | share cast out | events 119 ÷ (events 119 + events 117 of kept exposures + events 118): 20% to 40% on each sample ("a moderate percentage") |
| **CO2** | chain lengths | over the evil artifacts of A ∪ B with at least one event 117 or 118: lengths 1, 2, 3 and 4 each in ≥ 3 artifacts and length ≥ 5 in ≥ 1 ("sometimes long, other times shorter") |
| **CO3** | lines ended | `cast_out_after_corruption` ≥ 5 on each sample, and at least one 119 with no earlier corruption of its artifact |
| **CO4** | roles | events 119 of all three roles on A ∪ B |
| **CO5** | worlds | a 119 in ≥ 15 worlds of each sample |
| **CI1** | citations (F1) | `corruptions_cited` ÷ (events 117 + 118) ≥ 30% pooled on each sample (critic's 12 worlds at 0.31.0: 7 of 53, about 13%) |
| **CI2** | C3 visible | `sacks_by_corrupted_rulers` ≥ 1 in ≥ 5 worlds of each sample; sacks citing any corruption ≤ 8% of sacks pooled |
| **CB1** (guard, Paul) | worlds with a corrupted bearer | **25 to 55** of 100 on each sample (Paul's restated bound kept; expected from 41 and 52 to about 33 and 42, since casting removes about q of the bearer temptations) |
| **CB2** (guard) | corrupted bearers in one world | ≤ 12; corrupted heroes ≥ 10 per 100 worlds |
| **CR1**, **CR2** (guards) | corrupted rulers | CR1 20 to 60 of 100; at most 12 in one world |
| **AR1**, **AR3**, **AR4** (guards) | artifacts, changed hands, lost at E | as P5-11 (AR3 ≥ 26% as restated); AR4 median 2 to 8 with casting-out included |
| **AR8** (guard) | figures a world | max ≤ 320 (a ruler named by a casting-out adds a figure only where the reign was unnamed) |
| **FG11** (guard) | epithets | P5-06's bound, counted without the six texts of 6.1 |
| **C1**, **G2**, **T18**, **M4a/b**, **PN**, **CU** (guards) | as P5-11 15.1 | unchanged |
| **T16** (guard) | repeated battles | ≤ 2 per thousand; see 15.3 |
| **timing** | `generate` seed 0 1024 release | ≤ +0.1 s over 0.31.0 |

**As built (lead rulings, `proposals.md`, 2026-11-29):** L-12 drops CI2's floor (a ruler-corruption sack in at least 5 worlds of a sample); the sack term stays, at 1000. L-13 restates CB2's floor for corrupted heroes to at least 5 per 100 worlds. L-14 restates T16 as a pooled bound: at most 2 repeated battles per thousand over seeds 0 to 199. L-15 restates CI1 to at least 15% pooled for this stage. Measured at the merge (0.32.0, A and B): corruptions ending in a casting out 24.5% and 21.5%; a casting out in 29 and 36 worlds; CI1 22.5% and 10.9% (16.0% pooled; 77 battles cite a Butcher); a corrupted general or hero in 26 and 38 worlds; corrupted heroes 5 and 6 per 100 worlds; T16 2.60 and 1.23 (1.90 pooled); wars median 26 and 25; standing settlements 84.5 and 86.

### 15.2 Calibration (data only, a separate agent, in this order; history replayed on cached geography, checked equal to `generate`)

1. CO1 by `cast_out_permille` (all three together), then CO4 and CO2 by the bonuses (`cast_temper_permille`, `cast_skill_permille`, `cast_slayer_permille`) and `cast_max_permille`.
2. CB1, CR1: if casting pushes a sample below the floor, raise `corrupt_bearer_permille` or `corrupt_permille` by at most 15% before lowering q. If CB1 still misses, report it to the lead (restating the floor to 20 would be Paul's call, since he set the bound).
3. CI1 and CI2 by `corrupt_ruler_sack_permille`.
4. After every step check C1, G2, T16, T18, AR1 to AR8, CR, CB, M4a, M4b, PN and CU. A step that breaks one is undone and reported. At most **6 sweeps** on seeds 0–49, then A and B once. A miss is reported, not looped on.

### 15.3 T16 (lead ruling (2); no rule change)

*Measured* at 0.31.0: 3.03 repeated battles per thousand on A and 1.04 on B, against a bound of 2. The lead accepted this for the merge because corruption deliberately adds wars by the same realm. The stage changes T16 in two ways. Casting-out shortens lines of corruption, which lowers it. C3 adds sacks but no battles, so it should leave T16 about where it is. Calibration measures T16 after step 3 and, only if A is still above 2, tries in this order (each its own sweep, within the 6):

1. q toward the upper end of CO1 (40%);
2. `corrupt_warlike_permille` 500 → 400 (fewer warlike corruptions, so fewer strained declarations), with CR4 (both tempers occur) and FX2 as guards;
3. `corrupt_years` 55 → 65 (fewer ruler corruptions), with CR1 as a guard.

No conflict value moves. If T16 on A ∪ B pooled is at most 2 but A alone is not, report both. Whether to restate T16 as a pooled bound (the merge ruling's reading) is the lead's decision.

## 16. Tests required

The new tests go to `worldgen-tests-artifacts` and `-artifacts-property` (the property file split into `-artifacts-property-a` and `-b` first if either would run above 1700 s on `windows-msvc-debug`), and the history-report tests to `-history-report`. None goes to the `windows-msvc-debug` entries that already run above 1700 s.

As built: the P5-11a tests are their own CTest entries `worldgen-tests-artifacts-p511a` (unit and report files), `-artifacts-p511a-property-a` (with the reader file), `-b` (shipped seeds, determinism, resume and the slow suite) and `-c` (I3, I4 and the golden case; split from `-b` at integration), with the adapter `p5_11a_api.hpp` and the helpers `p5_11a_property_common.hpp`. Golden file `p5-11a-followups.txt` (from `p5_11a_followups_reference.py`), fixture H22 `h22-v13.toml` (from `p5_11a_h22_fixture.py`). In the viewer, the artifacts check B17 expects kinds 111 to 119 (10.1 named B16, which is the pantheon check), and a new check B18 (option `--expect-cast-out`) runs on a fifth check world, seed 42 at 512 (seed 43 from 0.33.0).

1. **Data**: the nine `history.artifacts` fields (bounds, absence, negative temper values); the deed `cast_out`; `figures_epithet_deed_first` (each failure, its message); the reordered shipped list.
2. **Casting out, unit** (fixtures with a hand-placed evil artifact, kept and borne):
   - no test while the corruption draw fails, and a test exactly at a successful one;
   - q for each role at each bonus edge: temper table, `reign_permille` = `cast_reign_long_permille` − 1 and at it, skill 799 and 800, `slew_might` 0 and 1, the clamp at 0 and at `cast_max_permille`;
   - u = q − 1 casts and u = q does not;
   - once per (a, c, n): the artifact leaves and returns in the same reign, and the next successful draw corrupts with no test;
   - a new reign is tested again; once per (a, f); two evil artifacts on one bearer;
   - a champion and a faith exposure are never tested; `name_rulers` false is never tested; `cast_max_permille` 0 draws nothing;
   - Q4 with and without budget (the deferred test gives the same result);
   - the place: `height_cell` of the seat's region, the seed cell when no cell is free, the home region when the seat is 0 or the realm has ended;
   - the event's participants, value, causes (with and without an earlier corruption), region;
   - the move (state 4, type 5) and that no later move touches it;
   - an unnamed reign named by the deed with id f, and the fatal when the id differs;
   - `cast_out`'s refusals; the deed and the epithets.
3. **Citations, unit**: C3 with the term at 0 and above 0, with and without a Butcher on the same side (both terms, both causes); C4 and C5 by the sign of s for each pair (τ', τ) of the shipped table, and no cause when s = 0; C6 with τ = 3 (no cause) and τ ≠ 3; causes ascending and distinct; C1 and C2 unchanged.
4. **Epithets, rendering**: `epithet_event` for each source; a sentence before and at the earning event, with a participant and with `{civilization:under}`; a regnal number kept; non-event lines unchanged; the viewer's linked text equal.
4a. **Place and wording**: a cast-out artifact's holding row (region, cell, settlement and site at a height cell and at a seed-cell fallback with and without a settlement or site on it); `artifact_at` and `artifact_place_at` give it from the event to E; `gift` 1, 2 and 3 with the reader check and its failure; `artifact_made` rendered at each `gift` and for each of the four evil occasions, a good god's champion and an evil god's champion.
5. **Housekeeping**: A1's fatal (a fixture span forced past the offset by a tiny `corrupt_years` in a test build, or the guard called directly); A2's order (no stream 123 draw when `figures_` is null).
6. **Reader**: every check of section 11 on corrupt fixtures, and the record-event and holding-opening allowances.
7. **Report v13** on fixture **H22** (`h22-v13.toml`, from H21): a group of each of the three kinds (2, 3 and 6 events), a non-group of equal kinds with different takers, the seat on a kept line and its absence at capital 0, a cast-out line, the summary order with every rank, the collapsed realm part with one and five events, the `cast out` realm part, the reign tag with two corruptions, the deeds, the ten stats, both levels.
8. **Property** (seeds 0–9 at 512 with `artifacts-small` and shipped; slow: 0–19 at 1024 shipped and 0–4 turbulent): invariants 1 to 8; I3 and I4; resume (P3-04 16.3) with a casting-out before the resume point.

**Reference** (test writer): `p5_11_artifacts_reference.py` gains the test of 5.2 at each successful replayed draw (stream 130, the tested set, the place through its existing height-cell mirror of P5-02 6.6.1) and `check-world` for 13. `p3_conflict_reference.py` gains C3's term and cause. `p5_04_alliances_reference.py` gains C4 to C6. `p5_06_figures_reference.py` gains the deed, the order and the check. `p3_report_reference.py` gains the v13 grouping, order, collapse and epithet rule. `p4_browser_reference.py` gains kind 119 in group 10.

## 17. Golden values and CI

Every world file and every history golden is re-recorded once, after the cross-preset comparison (generator 0.32.0, schema 15, report v13). `worldgen/tests/golden/p5-11-artifacts.txt` gains the hash of the events 119 and the ten stats of 8.7. Must not move: `core_vectors.txt`, `p1-0*`, `p3-02-names.txt`, `p3-03-chronology.txt`. `world-hashes.sh` keeps its cases; validation reports which hold an event 119 and a grouped line.

## 18. Work split (for cost)

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | rules: casting out, citations, epithet data and check, A1, A2, catalogue 119, reader checks | one generator engineer | 4, 5, 6.1, 7, 9 to 12.4 |
| B | report v13 and `epithet_event` | the same engineer, after A | 6.2, 8, 12.5 |
| C | tests and references | test writer, from this spec | 13, 16 |
| D | calibration (data only) | a separate agent, after A and B | 15.2, 15.3 |
| E | goldens | validation, once, after D | 17 |
| F | world critic | after E | 12 worlds as P5-11's review, chains and summaries |
| G | viewer | viewer engineer, a few lines | 10.1 |

**Part A, files.** `core/streams.hpp` (stream 130); `src/data/kinds_history.cpp` (the nine fields, the deed, the check); data `history/artifacts.toml`, `history/figures.toml`, `history/report.toml` (`game/data` and both fixture roots) and the `artifacts-small` values; `event_catalogue.cpp` (kind 119, the value `gift` of 111); `artifact_checks.cpp` (section 11, the `gift` check); `artifacts.cpp` (writes `gift`); `artifacts.hpp`, `artifacts_internal.hpp`, `artifacts.cpp` (A2, `corrupt_ruler_sack_permille()`), `artifacts_corrupt.cpp` (the test, `cast_out_of`, `cast_tested_`, A1); `figures_view.hpp`, `figures.hpp`, `figures.cpp` (12.1, 12.2); `conflict_war.cpp` (C3); `alliances.cpp` (C4 to C6). **Part B, files.** `src/history/event_catalogue.cpp` and the HistoryView loader (`epithet_event`, the renderer); `src/inspect/history_report.cpp`; the digest (the stats); `history_browser.cpp` (kind 119).

## 19. Amendments

| Spec | Section | What |
| --- | --- | --- |
| P5-11 | 8.1 and 8.2 (`gift`, the `artifact_made` template; 4.4a's cause words), 3 (streams), 4.3 (fields), 6.7 (the last sentence), 6.10 item 6, 6.11, 6.12 (the test inside the draw), 6.13 and 14 (12,000; A1), 6.3 (A2), 7.7, 7.8, 8 (kind 119), 9 (checks), 10 (v13), 11.1 (group 10), 13, 15 | 4, 5, 7, 8, 10, 11 |
| P5-06 | 4.3 (deed `cast_out`, epithets and their order), 6.4 rule 3 (kind 119), 7.1 (`Brief`, `ReignBrief`, two reads) | 5.4, 6.1, 12.1 |
| P3-06 | 7.5 item 1 (C3's term) | 4 |
| P5-04 | 6.6 (betrayal cause), 6.11 (spoils causes) | 4 |
| P3-07 | new 36 (v13) | 8 |
| P5-04a | 12.4 (groups: three more kinds, the `and <n> more` form) | 8.3 |

## 20. Deferred, with reasons

| Item | Why |
| --- | --- |
| Critic F7 (the Forsworn's later story: a relic in the wilds, or turning on the realm) | deferred to P6's quest hooks (Paul, 2026-11-29) |
| A ruler exposed by faith renouncing the relic | the relic is not the ruler's; it would need a faith change rule (P5-08) |
| `ally_refused`, cult suppression and battles citing a corruption | L-1; a refusal already names its grasping motive, and the others are not war, sack or spoils decisions |
| Grouping `artifact_lost` and `artifact_buried` | L-7 |
| A viewer view of chains (grouped browser rows, a chain panel) | viewer scope; only kind 119's group is in this stage |
| A cast-out artifact found again in history | lost stays lost (Q-P5-11-6, Paul: "Yes"); finding it is the player's |

## 21. Readings for the lead to confirm

- **L-1** (4): "swayed" means that the corrupted temper moved the decision toward its outcome. Declarations keep citing every corruption in force. `ally_refused`, suppressions and battles gain no cause.
- **L-2** (5.1): the sight test is made only when a corruption draw succeeds, once per (artifact, reign) or (artifact, figure). Champions, faith exposures and rulers under `name_rulers` false are not tested.
- **L-3** (5.2): wisdom is the ruler's drawn temper plus a long reign. Strength is a general's skill of at least 800, or a hero having slain a monster. There is no camp factor.
- **L-4** (5.3): Paul confirmed that the artifact is lost at a named place with a definite row. Left to the lead: that place is the highest free cell of the seat's region (else the seed cell, naming a settlement or site standing there), and two cast-out artifacts may share a cell.
- **L-10** (6.3): the dark gift's wording uses the new value `gift` and a trailing `@causes` map. The four evil occasions read `offered … to <realm> <phrase>`, and an evil god's champion gift reads `offered`.
- **L-5** (5.4): one kind 119 whose `figure` participant is always present. An unnamed ruler is named by the deed. The event cites the artifact's latest corruption.
- **L-6** (6.1): `the Dark`, `the Butcher` and `the Forsworn` lead their roles and are uncapped (substantial 1), and `the Dark` comes before `the Conqueror`. The new texts `the Wise`, `the Unbowed` and `the Steadfast` come second.
- **L-7** (8.3): grouping covers kinds 112, 114 and 115, joins names only, and names two before `and <n> more`.
- **L-8** (8.4): the summary order puts evil artifacts first, sorted by their corruptions. The full level stays in id order. The seat is the capital at E.
- **L-9** (4, C3): a new sack term for a warlike-corrupted ruler's side (`corrupt_ruler_sack_permille`, start 300), so that sacks have a corruption to cite. Without it, C3 has nothing to cite, since the sack chance reads no temper.

L-1 to L-10 were approved by the lead (`proposals.md`, 2026-11-29). Rulings after calibration, written into this revision:

- **L-11** (4 row B, 9): the Butcher gives no quarter (`corrupt_battle_permille` 250).
- **L-12** (15.1): CI2's floor dropped; the ruler sack term at 1000.
- **L-13** (15.1): corrupted heroes at least 5 per 100 worlds.
- **L-14** (15.1): T16 pooled over seeds 0 to 199.
- **L-15** (15.1, 5.1): CI1 at least 15% pooled for this stage; a ruler corrupted through the faith is never tested for casting out.

## 22. Questions for Paul

The ids are Q-P5-11a-1 to 3. The lead adds rows for them to `docs/questions-for-paul.md`.

- **Q-P5-11a-1. How strong is "moderate"?** The spec aims for about one figure in four (20% to 40% of temptations) to see the corruption and cast the artifact out. That gives lines of one to five corrupted figures, with an occasional longer one. **Recommendation:** about 28%, as specified. Lower it if you want long lines to be common.
- **Q-P5-11a-2. The wording of an evil god's gift.** The spec uses `offered … in its affliction`, `as the price of its favour`, `under the mark it had set` and `to bind it to the new faith` (6.3). **Recommendation:** these phrases. They are data, and can be reworded without a rule change.
- (Where a cast-out artifact goes is decided: Paul, 2026-11-29, a named place with a definite row.)
- **Q-P5-11a-3. Names for those who resist.** The spec uses `the Wise` (ruler), `the Unbowed` (general) and `the Steadfast` (hero), and every corrupted figure now carries `the Dark`, `the Butcher` or `the Forsworn` even when it was also a conqueror. **Recommendation:** these names, and the corruption epithet taking precedence over `the Conqueror`.

## 23. Text for the lead (`proposals.md` and `schema.md`)

- `proposals.md`, "History: P5-11a artifact follow-ups (readings)": the readings L-1 to L-9 above. There is no schema change: kind 119 is a catalogue row, and a cast-out artifact uses state 4 with holder type 5. For the design conversation: a ruler, general or hero who saw through a dark relic and cast it out is a hook for townspeople's talk, and the relic in the wilds of the realm's own region is a quest site (design 9).
- `schema.md`: under `artifact_holding`, state 4 may be opened by an event 119 (holder type 5, settlement and site 0). Under `event_kind`: 119 `artifact_cast_out`.

## Revision notes

- r1 (2026-11-29): first text, from the critic's review, Paul's five answers, the lead's merge rulings and the audit. Amended in place the same day for Paul's two scope changes: F4 is in scope (6.3: value `gift`, the template), and a cast-out artifact must have a definite place for P6 (5.3, reader check 4, invariant 4). F7 is deferred to P6.
- r2, as built, 2026-12-01 (text only; no rule changed, no world byte): 4 the Butcher's battle rule as row B (L-11, P11a-R1), the sack causes (R11a-7), C4 to C6 as built (R11a-6), and the note on `spoils_permille_drawn` (audit A1, fixed in P5-11b); 5.1 faith exposures (L-15); 5.2 the sight test reads the reign in place when the pass runs (audit A2, P5-11b 9), the shipped `cast_out_permille`, a pointer to P5-11b 5.3; 5.3 `height_cell` and the fallback (R11a-2); 5.4 R11a-3 and R11a-5; 5.5 R11a-4; 6.2 R11a-9 and a pointer to P5-11b 5.4; 6.3 the leading map is the nine shipped words, `tower_founded` and `book_written` deleted (R11a-1, P11a-R2, P5-11b 9); 8.4 R11a-11 and a pointer to P5-11b 10.4; 8.6 the deed order (P11a-R3); 8.7 `battles_by_butchers` and the battle citations in `corruptions_cited`; 9 `corrupt_battle_permille` and the shipped values; 10.2 a pointer to P5-11b's template; 13 item 5 the refuge sack (P11a-R4) and L-11; 15.1 L-12 to L-15 and the merge's measurements; 16 the CTest entries, B17 and B18 as built; 21 L-11 to L-15.
