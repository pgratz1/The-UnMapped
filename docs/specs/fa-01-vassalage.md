# FA-01 Vassalage

Status: **r3 (2026-12-03), as built** at generator 0.34.0: the lead's rulings L-V1 to L-V16 (`docs/reviews/fa-01-integration-notes.md`), the audit's A3 and A4 (`docs/reviews/fa-01-vassalage-audit.md`) and the calibrated values (`docs/reviews/fa-01-calibration.md`; the shipped data wins); see the revision notes. Where FA-01a (`docs/specs/fa-01a-vassalage-followups.md`, generator 0.35.0) later changed a rule, this text keeps FA-01's rule and points to FA-01a, which is normative for 0.35.0 on. **r2, approved by the lead and by Paul, 2026-12-01** (Paul's answers to Q-FA-01-1 to 9, section 27). Factions stage, sub-stage 1 (`fa-00-factions-overview.md` 3.1). **Base: P5 as built and merged**: generator 0.33.0, schema 15, history report format v14, event kinds 1 to 120, 132 streams, browser groups 0 to 10.

This sub-stage gives generator **0.34.0**, schema **16** (a new `relation.kind` key, `vassal`; no DDL), history report format **v15**, event kinds **121 to 128** (catalogue rows), streams **133 to 139**, and one new subsystem, `vassalage` (tuning id `history.vassalage`). All numbers are "next free" (FA-00 4.3); the lead fixes them at merge.

Every value marked *to calibrate* is a starting value for the calibration of section 17. Every other number is normative.

## 0. Contents

| Part | Sections |
| --- | --- |
| 1. Rules | 1 Terms; 2 Place in the step and seams; 3 Submission; 4 Obligations; 5 Rebellion; 6 Other endings; 7 Blocs; 8 What vassalage changes in other rules |
| 2. Carried items | 9 Land marks (kinds 43, 92); 10 Dark-deed and critic items; 11 T16 (no rule change); 12 The artifacts setters |
| 3. Data and catalogue | 13 Streams and tuning; 14 Event kinds and templates; 15 Schema 16 and reader checks |
| 4. Report and viewers | 16 Report v15, timeline, browser, viewer |
| 5. Targets, tests | 17 Targets, census and calibration; 18 Invariants; 19 Determinism notes; 20 Tests required; 21 Golden values and CI; 22 Work split; 23 Amendments; 24 For P6 and the runtime; 25 Deferred; 26 Readings taken; 27 Questions for Paul (answered) |

# Part 1. Rules

## 1. Terms

- **Vassal** V and **overlord** O: civilizations joined by an open `vassal` relation row (a = V, b = O). A **bond** is one such row from its opening to its closing.
- **One level** (Paul, Q-FA-00-7): a civilization is a vassal of at most one overlord at a time, and a vassal has no vassals. Ov(c) is c's overlord (0 none); Vas(c) the vassals of c, ascending.
- **Free** (as P5-04 6.2): alive, visible and not lying low (`ConflictSubsystem::lying_low`).
- **Force** f(c) = `ConflictSubsystem::force(ctx, c)` (P3-06 6.1 as amended by P5-04 7.5 and P5-08). **Disposition** d(x, y) = `ConflictSubsystem::disposition_of(ctx, x, y)`. **Share** s(c) = `ConflictSubsystem::share(ctx, c)`. All read live unless a rule says "cached".
- **Temper** τ(c) = `FigureView::temper(c)`: the effective temper of c's reign (a corruption's while in force, P5-11 r2 7.7), −1 with no reign. A **temper record** is five integers {steady, warlike, peaceable, grasping, just} for τ = 0 to 4; for τ = −1 the record's `steady` value is used.
- **Seat region** R*(c): the region of c's capital when c has one, else c's home region.
- **Bound pair** (8.1): two civilizations that may not make war or claims on each other.
- **Factor chain**. Many chances below are a base times factors in a fixed order:
  ```
  p = base
  for each factor f in the stated order: p = min(1000000, p × f div 1000)
  p = min(p, cap)
  ```
  All int64, `div` floor division of non-negative values, every factor in [0, 5000] (r3, audit A4: f_hate of 5.1 reaches 1000 + `rebel_hate_permille` up to 5000; r2 said [0, 4000]; as FA-01a 10). The intermediate bound keeps every product below 2^63 (10^6 × 5000).
- **Draws**: `chance_pm(u, p)` as P3-05 3.3; D(stream; a, b, k) is the keyed draw at the step's year Y; D_at(stream; t; a, b, k) the keyed draw at year t (as P5-11b 2).
- **I**: the event-intensity multiplier of P3-05 10.1 (calm 500, normal 1000, turbulent 2000).

## 2. Place in the step and seams

### 2.1 Run order (confirms FA-00 4.1)

`EngineConfig::subsystems` becomes: peoples, conflict, renaming, monsters, relations, alliances, **vassalage**, figures, pantheon, artifacts. `steps()` = T2, T6, Q4. Not a tension source (reading R-1: a rebellion is a T2 decision of its own, and the strain of a bound pair raises no claim, so it cannot trigger a flare-up).

Why after alliances: vassal calls follow ally calls at the same declaration, and the bloc test (7) reads the alliances of the step. Why before figures: figures names the rulers of vassalage events (8.5) and appoints generals for a rebellion war in its own T2 read.

| Step | In this order |
| --- | --- |
| T2 | housekeeping (6.1); the log: each new `war_declared` not yet answered, ascending id, its calls (4.2, 4.3); rebellions (5.1); tribute dues (4.1); weak overlords (6.2); releases (6.3); absorptions (6.4); threat submissions (3.2); bloc shedding (7.3) |
| T6 | housekeeping (6.1) |
| Q4 | housekeeping; tribute dues; weak overlords; releases; absorptions; bloc shedding. No call, rebellion or threat submission (no declaration in a quiet step, P3-06 7.8) |

Submission at a war's end (3.1) is decided inside conflict's T6 and Q4 through the seam of 2.3; its writes are vassalage's.

(r3) Releases run before tribute dues from 0.35.0: changed by FA-01a 1.3.

### 2.2 What it sees

T2: conflict's declarations, claims and strain of the step, and alliances' calls, formations and lapses, all live. T6: conflict's battles, ends and conquests of the step. Q4: conflict's quiet ends. Civilizations founded in the step are invisible to it (P3-04 6.2). Its own changes reach conflict at conflict's next call, except where conflict calls it (2.3) or it calls a conflict seam.

### 2.3 Seams

**`VassalView`** (new, declared in `conflict.hpp` beside `AllianceView`; const, valid from construction; with no view set every reader is as at 0.33.0):

```cpp
class VassalView {
public:
    virtual ~VassalView() = default;
    [[nodiscard]] virtual std::int64_t overlord(std::int64_t c) const = 0;               // 0 none
    [[nodiscard]] virtual std::span<const std::int64_t> vassals(std::int64_t c) const = 0; // ascending
    [[nodiscard]] virtual std::int64_t bond_event(std::int64_t vassal) const = 0;        // its vassal_submitted, 0 none
};
```

**`VassalTerms`** (new, declared in `conflict.hpp`; implemented by `VassalageSubsystem`; conflict holds a mutable pointer set by the stage, nullptr: no submission and no independence war):

```cpp
class VassalTerms {
public:
    virtual ~VassalTerms() = default;
    // 3.1: eligibility and the draw, for war w ending with winner and loser (no write).
    [[nodiscard]] virtual bool submits(const StepContext& ctx, std::int64_t war, std::int64_t winner,
                                       std::int64_t loser) const = 0;
    // 3.3: the quiet-step budget a submission of loser to winner needs, per civilization (ascending ids).
    [[nodiscard]] virtual std::vector<std::pair<std::int64_t, std::int64_t>> submit_budget(
        const StepContext& ctx, std::int64_t vassal, std::int64_t overlord) const = 0;
    // 3.3: the submission's writes, caused by `cause`.
    virtual void submit(StepContext& ctx, std::int64_t vassal, std::int64_t overlord, std::int64_t how,
                        std::int64_t cause) = 0;
    // 5.3: an independence war ended with `winner` (0 a truce) by event `end_event`.
    virtual void rebellion_ended(StepContext& ctx, std::int64_t war, std::int64_t winner, std::int64_t end_event) = 0;
};
```

**`ConflictSubsystem`** gains (public): `set_vassals(const VassalView*)`, `set_vassal_terms(VassalTerms*)`, and:

| Member | Meaning |
| --- | --- |
| `bound(a, b) const → bool` | 8.1's predicate, read through the vassal and alliance views |
| `attacking_now(c) const → bool` | c is the attacker of an open principal war (the private `attacking`) |
| `serving(v, o) const → bool` | v has an open joined record in an open war in which o is a principal on v's side |
| `rebel_goal(ctx, v, o) const → region or 0` | 5.2's goal |
| `rebel_declare(ctx, v, o, cause) → war_declared id` | 5.2: the claim, then the declaration, the war flagged `independence` |
| `yield_footholds(ctx, from, to, cause) → event or 0` | 3.4: at most one `settlements_ceded` |
| `yield_settlement(ctx, s, from, to, cause) → event` | 4.4: one `settlements_ceded` of one settlement |
| `levy_people(ctx, c, people, event) → people taken` | 7.4's `casualties` without counting war dead (tribute and forfeit) |
| `absorb(ctx, v, o, event)` | 6.4's transfer and end |

`ConflictWar` gains `bool independence = false` (5.2).

**`AlliancesSubsystem`** gains `set_vassals(const VassalView*)` (7, 8.3) and makes `tuning()` readable by vassalage (already public). **`ArtifactsSubsystem`** gains `set_vassalage(VassalageSubsystem*)` (12). **`FiguresSubsystem`** reads the new kinds from its log (8.5).

**`VassalageSubsystem`** (`worldgen/include/worldgen/history/vassalage.hpp`; sources `worldgen/src/history/vassalage.cpp` for the rules and `vassalage_checks.cpp` for the reader checks of 15.3) implements `Subsystem`, `VassalView` and `VassalTerms`, and has:

```cpp
VassalageSubsystem(PeoplesSubsystem&, ConflictSubsystem&, AlliancesSubsystem&, RelationsSubsystem&, const data::ContentSet&);
VassalageSubsystem(PeoplesSubsystem&, ConflictSubsystem&, AlliancesSubsystem&, RelationsSubsystem&, VassalageTuning);  // test seam
void set_figures(const FigureView*);
void answer_declaration(StepContext&, std::int64_t war);   // 4.2 and 4.3 now, for a war declared outside conflict's T2
const VassalageTuning& tuning() const; const VassalageStats& stats() const;
```

`stages/history.cpp` sets: `conflict.set_vassals(&vassalage)`, `conflict.set_vassal_terms(&vassalage)`, `alliances.set_vassals(&vassalage)`, `vassalage.set_figures(&figures)`, `artifacts.set_vassalage(&vassalage)`.

**State** (ids only; ordered containers; P3-04 6.9 rules and the lint rules `history-live-iteration`, `history-held-reference`, `history-member-held-reference`, `history-sequential-rng` apply): bonds keyed by vassal id: {overlord, since year, bond event, next tribute year, weak_since (0 none), defiance, abandoned_until (0 none), abandoned_war, barred_until (0 none)}; the vassal lists per overlord (rebuilt at each change); the log cursor; the set `answered_` of war ids answered early (12); per kind 121 to 128 the count of events written (for `telling`, 14.1); the stats. Members are rebuilt by the resume replay as every subsystem's are (P3-04 16.3).

## 3. Submission

### 3.1 At a war's end (path A; amends P3-06 7.7, 7.8, 20.3, 21.6, 22.5)

In `end_war`, when the ending has a winner W and loser L (a `peace` or `war_won`, not a truce, not a war with `independence`), **before** the cost of 7.7, 20.3 and 22.5 is chosen, conflict asks `submits(ctx, w, W, L)`. When it answers yes, the submission **replaces** the cost: no cession of the goal, no foothold cession of 22.5, no 20.3 cession or tribute. The ending event is written as now; then `submit(ctx, L, W, 0, ending event)` (3.3); then 7.10's ally closing.

**Eligible** (all, read live; no draw when any fails):

| # | Condition |
| --- | --- |
| A1 | W and L are free and neither is a vassal (Ov(W) = Ov(L) = 0) |
| A2 | \|Vas(W)\| < `vassals_max` |
| A3 | f(L) × 1000 < `submit_force_permille` × f(W) |
| A4 | L is not at war (principal or joined) with W, an ally of W or a vassal of W, outside war w |
| A5 | the bloc test of 7.2 for (W, L) passes |
| A6 | `vassals_max` > 0 and `submit_permille` > 0 |

**Chance** (factor chain, cap `submit_max_permille`):

```
r      = f(L) × 1000 div max(1, f(W))                                         // < submit_force_permille by A3
f_weak = (submit_force_permille − r) × 1000 div submit_force_permille
w      = clamp((d(W, L) − submit_min_disposition) × 1000 div (submit_full_disposition − submit_min_disposition), 0, 1000)
f_disp = submit_disposition_floor + (1000 − submit_disposition_floor) × w div 1000
p      = chain(submit_permille; f_weak, f_disp, submit_temper_overlord[τ(W)], submit_temper_vassal[τ(L)])
submits = chance_pm(D_at(hist.vassalage.submit; start(w); w, L, 0), p)
```

start(w) is the war's declaration year, so an ending that waits for a quiet budget (3.3) draws the same value.

**Why replace the cost** (reading R-2; FA-00 3.1 "in place of ceding its goal or paying a one-off tribute"): a beaten realm that submits keeps its ruler and its land (Paul, 2026-12-01) and pays in tribute and service from then on. The footholds it holds inside its overlord's land pass (3.4), which keeps kind 40 alive.

### 3.2 Under threat (path B; T2 only)

After rebellions and the other T2 rules, for each open claim (a, b) of conflict in ascending (a, b) (`ConflictSubsystem::has_claim`, read live):

| # | Condition |
| --- | --- |
| B1 | a and b are free; neither is a vassal; b is not at war (principal or joined) with a, an ally of a or a vassal of a; a and b are not allied |
| B2 | Y ≥ founded(b) + `history.conflict.shelter_years` |
| B3 | \|Vas(a)\| < `vassals_max`; the bloc test of 7.2 for (a, b) passes |
| B4 | rb < `threat_force_permille`, with rb = (f(b) + Σ f(z) over z ∈ A(b) ∪ Vas(b), z ≠ a, z not allied with a, `reaches(z, a)`) × 1000 div max(1, f(a)) |
| B5 | `threat_permille` > 0 |

```
f_weak = (threat_force_permille − rb) × 1000 div threat_force_permille
f_disp = as 3.1 with d(a, b)
p      = chain(threat_permille × I div 1000; f_weak, f_disp, submit_temper_overlord[τ(a)], submit_temper_vassal[τ(b)])   // cap submit_max_permille
submits = chance_pm(D(hist.vassalage.threat; a, b, 0), p)
```

On yes: `submit(ctx, b, a, 1, claim_event(a, b))`. A claim submitted to drops with the bond's forgiveness (3.3 step 3). Each b submits at most once per step: after b submits, later claims against b in the loop fail B1.

### 3.3 The submission's writes (`submit(ctx, V, O, how, cause)`)

In this order:

1. Append **`vassal_submitted`** (121): region R*(V), settlement 0; participants V `vassal`, O `overlord`; values `how` (0 after a war, 1 under threat), `telling`; cause `cause`.
2. Open relation `vassal` (a_type 3, a = V, b_type 3, b = O) with it.
3. `ConflictSubsystem::forgive(V, z)` for z ∈ {O} ∪ A(O) ∪ Vas(O), ascending, z ≠ V: the strain and claims of each pair, both ways, are dropped (P5-04 7.2's seam).
4. For each u ∈ Vas(V) ascending: append **`vassal_freed`** (126) with `how` 3, cause the submission; close (u, V)'s `vassal` row with it; drop u's bond.
5. `yield_footholds(ctx, V, O, submission)` (3.4).
6. `RelationsSubsystem::credit(r_V, r_O, −submit_memory, submission)`.
7. Record the bond: since Y, bond event the submission, next tribute year Y + `tribute_years`, every other field 0.

**Quiet steps.** In Q4 (path A only), `end_war` first asks `submit_budget(ctx, L, W)`: V needs 1 plus 1 when 3.4 would write an event; each u of step 4 needs 1. Together with the ending's own needs (the winner 1), if any civilization lacks `quiet_events_left`, the whole ending waits (P3-06 7.8, `end_war` returns false). The draw is keyed at start(w), so a waiting ending decides the same way later.

### 3.4 Footholds surrendered (the kind 40 path)

`yield_footholds(ctx, V, O, cause)`: the candidate regions are those held by O in which V has at least one standing settlement (visible or not, as P3-06 20.27 counts them) and in which V's capital does not stand. If none, return 0. Else R = the candidate with the most such settlements, then the most people in them, then the smallest id; append **`settlements_ceded`** (40): region R; participants V `from`, O `to`, then every standing settlement of V in R ascending (at most 62, P3-06 23.2); cause `cause`; pass them by 20.27 item 1's procedure (each settlement's excess over 2 × C(R, r_O) goes to V's nearest other standing settlement; `set_settlement_owner(s, O, e)`); no `set_region_owner`; `wronged(V, O)` gains R (20.5). One event per submission at most (reading R-3: the budget of a quiet step and the readability of one line; further footholds stay and may be claimed later only after the bond ends, since the pair is bound).

## 4. Obligations

### 4.1 Tribute (T2 and Q4)

For each bond ascending by vassal, when the step covers its due year (T2: Y ≥ next; Q4: Y + L − 1 ≥ next):

```
k = 1                                         in T2
k = 1 + (Y + L − 1 − next) div tribute_years  in Q4
P = Σ population over V's standing visible settlements that are not hidden (P3-06 20.1)
n = P × tribute_permille div 1000 × tribute_temper[τ(O)] div 1000 × k
```

- No tribute when V is its race's last refuge (one standing settlement and the only alive civilization of its race; P3-06 20.3 item 2's exemption).
- If n > 0: in Q4 the event needs `quiet_events_left(V)` ≥ 1, else the due waits (next unchanged). Append **`vassal_tribute`** (122): no region; participants V `payer`, O `payee`; values `people` n, `periods` k, `forfeit` 0, `telling`; cause the bond event. Then `levy_people(ctx, V, n, event)` (P3-06 7.4's procedure with `note_reduction`, without adding to any war's dead).
- next += k × `tribute_years` (also when n = 0 or the exemption applies).

(r3) Shipped values and the 122 template changed by FA-01a 1.6, 3.1 and 3.3 (`tribute_years` 100, `tribute_permille` 40; "in N souls").

The overlord gains no people (P3-06 20.3: no wealth or captives are counted; FA-00 reading 8).

### 4.2 The call to the overlord's wars (T2)

**Reading the log.** Read every event from the cursor to `last_event_id()` ascending; advance the cursor; for each `war_declared` w (attacker a, defender b) not in `answered_` (an id found there is skipped and erased), act in this order: the protection call (4.3) when b is a vassal; then **defence calls** to each V ∈ Vas(b) ascending (side 0, partner b, enemy a); then **attack calls** to each V ∈ Vas(a) ascending (side 1, partner a, enemy b).

A call to V is **made** only when all hold (live); otherwise nothing is written:

- V is free and V ∉ {a, b};
- V is not at war with the enemy e already and not allied with e;
- the war is open (`war_open(w)`);
- `reaches(V, e)`;
- Y ≥ founded(e) + `shelter_years`.

**Chance** (cap 1000):

```
base = side 0 ? call_defend_permille : call_attack_permille
f1   = call_weary_permille  if last_war_end(V).year ≥ Y − call_weary_years, else 1000      // weariness
f2   = max(0, 1000 − call_busy_permille × open_wars_of(V))                               // a war of its own
f3   = call_temper[τ(V)]                                                                 // its ruler
f4   = max(call_cold_floor, min(1000, 1000 + d(V, partner)))                              // cold toward its overlord
p    = chain(base; f1, f2, f3, f4)
join = chance_pm(D(hist.vassalage.call; w, V, 0), p)
```

- **Join**: append **`vassal_joined_war`** (123): participants V `vassal`, partner `overlord`, e `enemy`; values `side`, `telling`; causes w and the bond event, ascending. `ConflictSubsystem::join_war(ctx, w, V, side, event)` (P5-04 7.6: the vassal fights as a joined ally, takes its share of the dead, never takes or sacks, and is owed no spoils, since the alliances subsystem keeps no joined record for it). `credit(r_V, r_partner, +join_memory, event)`.
- **Refusal**: the **motive** is the code k ∈ 1 to 4 with the smallest f_k among those below 1000, the smaller code at a tie; 0 when none is below 1000. Codes: 0 reluctance, 1 weary, 2 a war of its own, 3 its ruler, 4 cold toward its overlord. Append **`vassal_refused`** (124): participants as a join; values `motive`, `counted` (0 for motives 1 and 2, else 1); causes w, the bond event, and for motive 1 the event of `last_war_end(V)`; ascending without repeats. Then:
  - **Excused** (`counted` 0): nothing else.
  - **Counted** (`counted` 1): the **forfeit**: n = P(V) × `forfeit_permille` div 1000 (P as 4.1, the last-refuge exemption applies); if n > 0, append `vassal_tribute` with `people` n, `periods` 0, `forfeit` 1, `telling` 0, cause the refusal, and `levy_people`. `add_grudge_seam(partner, V, refuse_grudge)`; `credit(r_V, r_partner, −refuse_memory, refusal)`; defiance += 1; if `defiance_max` > 0 and defiance ≥ `defiance_max`: the **defiant town** (4.4), then defiance = 0.

**No chain.** As P5-04 6.5: calls are made only at a declaration, and a vassal that joins does not call anyone.

(r3) The refusal motive gains code 5 "still bitter at its submission" and counted refusals are remembered for the bond: changed by FA-01a 1.4 and 1.7. The war rows opened by 123 (and by 128, 4.3) are joined war rows, as P5-04's rows opened by 68 (as built; integration rows 11, 18, 21).

### 4.3 The overlord's protection (T2)

When the defender b of w is a vassal and its overlord O ≠ a, a **protection call** to O is made when O is free, not at war with a, not allied with a, the war is open, `reaches(O, a)`, and `open_wars_of(O)` < `vassal_wars_max`:

```
σ = min(1000, (f(O) + f(b)) × 1000 div max(1, f(a)))
p = chain(protect_permille; max(0, 1000 − call_busy_permille × open_wars_of(O)), protect_temper[τ(O)], σ)
join = chance_pm(D(hist.vassalage.protect; w, O, 0), p)
```

- **Join**: append **`overlord_defended`** (128): participants O `overlord`, b `vassal`, a `enemy`; value `telling`; causes w and the bond event. `join_war(ctx, w, O, 0, event)`; `credit(r_b, r_O, +join_memory, event)`.
- **Not joined**: no event. The bond records abandoned_until = Y + `abandoned_years` and abandoned_war = w (5.1's factor and motive 6). (r3) Abandonment, its end at a later defence and the field `last_defended` are changed by FA-01a 1.1 and 1.7.

### 4.4 The defiant town

When a counted refusal brings defiance to `defiance_max`: the candidates are V's standing settlements s, visible and not hidden, not V's capital, in a region R of `front(O, V)` (P3-06 5.1) such that R is not held by V, or V has at least two standing settlements in R. If none, nothing more happens. Else s = the most populous candidate, then the smallest id; `yield_settlement(ctx, s, V, O, refusal)` appends **`settlements_ceded`** (40) with region R, participants V `from`, O `to`, s `settlement`, cause the refusal, and passes s as 3.4 does (no region changes owner).

### 4.5 No war on the overlord, its allies or its other vassals

See 8.1. A vassal may make war on anyone else, as attacker or defender; its overlord is not called to its offensive wars.

## 5. Rebellion

### 5.1 Rebellions (T2)

For each bond ascending by vassal V (overlord O), **eligible** when all hold:

| # | Condition |
| --- | --- |
| R1 | Y − since ≥ `rebel_min_years`, and Y ≥ barred_until |
| R2 | V and O are free; V is not `attacking_now`; not `serving(V, O)` |
| R3 | `reaches(V, O)` and `rebel_goal(ctx, V, O)` ≠ 0 |
| R4 | `rebel_permille` > 0 |

```
F_O       = f(O) div max(1, open_wars_of(O))
r         = f(V) × 1000 div max(1, F_O)
f_str     = min(rebel_strength_cap, r × 1000 div rebel_force_permille)
f_busy    = open_wars_of(O) > 0 ? rebel_busy_permille : 1000
f_hate    = 1000 + rebel_hate_permille × min(1000, max(0, −d(V, O))) div 1000
f_aband   = abandoned_until ≥ Y ? rebel_abandoned_permille : 1000
p         = chain(rebel_permille × I div 1000; f_str, f_busy, f_hate, f_aband,
                  rebel_temper[τ(V)], rebel_overlord_temper[τ(O)])          // cap rebel_max_permille
rebels    = chance_pm(D(hist.vassalage.rebel; V, O, 0), p)
```

**Motive** (first that holds): 5 a dark heart, when `reign_brief(V).corrupt_event` ≠ 0; 6 abandoned, when abandoned_until ≥ Y; else the code with the largest factor among 1 (f_busy), 2 (f_str), 3 (f_hate), 4 (rebel_temper[τ(V)]), counting only factors above 1000, the smaller code at a tie; 0 when none is above 1000.

On yes, in order:

1. Append **`vassal_rebelled`** (125): region R*(V); participants V `rebel`, O `overlord`; values `motive`, `telling`; causes, ascending without repeats: the bond event; by motive, 1 the largest `war_declared` id among O's open principal wars, 3 `DispositionView::hatred_event(r_V, r_O)` when not 0, 5 the corruption event, 6 abandoned_war.
2. `credit(r_V, r_O, −rebel_memory, rebellion)`.
3. w = `rebel_declare(ctx, V, O, rebellion)` (5.2).
4. The war's answer now: `AlliancesSubsystem::answer_declaration(ctx, w, false)` (P5-11b 4.2: betrayal cannot apply, trade broken, ally calls), then this subsystem's own 4.2 and 4.3 for w (O's other vassals are called to defend O); w goes into the alliances' `answered_` set by its own seam. Figures reads w in its own T2 run later in the step, as any T2 declaration.

A vassal rebels at most once per step, and its bond stays open through the war (the `vassal` row closes only by 5.3 or 6).

(r3) Eligibility (R2b), the factor f_defy, motives 3 and 7, motive 1's cited war (audit A5) and f_aband's reading are changed by FA-01a 1.1, 1.2 and 2.3.

### 5.2 The war of independence (amends P3-06 7.2, 21.6, 22.5; design 5 "Every war cites a claim")

`rebel_goal(ctx, V, O)`: the claim goal P3-06's claim loop would choose for V against O, `claim_goal(ctx, V, O, allowed_goals(ctx, O, live_front(V, O)), wanted_held(V))` (P5-11b 4.1 C's helper); 0 when the allowed list is empty.

`rebel_declare(ctx, V, O, cause)`: append the claim of V on O over G (kind 20, or 39 when O does not hold G, as the claim loop) caused by `cause` (as P5-11b's `deed_claim`, with no strain change), then declare as 7.2 "Declaring" does (`war_declared` citing the claim; peace row closed, war row opened, strains zeroed, claims dropped, the war created), with `independence` = true. Fatal (`history: conflict: rebel_declare(<v>, <o>): <reason>`) when 5.1's conditions do not hold.

An independence war is fought as any war (battles, sieges, sacks, captures, allies, generals, weariness's count), with two differences at its end:

- **Ends.** 21.6 item 1 (aim achieved) and item 2 apply unchanged: a rebel that takes its goal wins by aim, keeping what it took.
- **Costs.** When the rebel V wins: no cost (no cession, foothold cession or tribute); its prize is its freedom. When the overlord O wins: 20.3's cost as for any defender's victory. A truce costs nothing. The independence flag never asks `submits` (3.1).

### 5.3 How a rebellion ends (`rebellion_ended`, called by `end_war` after its costs and before 7.10's ally closing)

| Ending of w | Effect |
| --- | --- |
| V wins (`peace` or `war_won`) | append **`vassal_freed`** (126) `how` 0, cause the ending; close the bond's row with it |
| truce | `vassal_freed` `how` 1, cause the truce; close the row |
| O wins | the bond stays; barred_until = Y + `rebel_bar_years`; defiance = 0; abandoned_until = 0; no event |

`credit(r_V, r_O, ...)` is not called again (the war's end credits through P5-04's joined-war rule only for allies). In Q4 an ending that would free V needs `quiet_events_left(V)` ≥ 1 besides the ending's own needs, else it waits (7.8).

**A side's end during the war.** V conquered: the bond closes with V's ending event (P3-06 8.1, 7.6); no 126. O conquered by V (O's `civ_conquered` names V as `conqueror`): 6.1 writes `vassal_freed` `how` 0.

**How a rebellion counts** (r3, lead ruling L-V12; the report's `rebellions:` line and the stats `rebellions_won`, `rebellions_truce`, `rebellions_lost`): an ended war is never "open at E". The rebellion is **won** when V wins (`peace` or `war_won`) or conquers O (126 `how` 0); a **truce** when it ends in a truce; **lost** when O wins, and also when V is the realm conquered (by O or by any realm); when O falls to another realm or ends otherwise during the war, V goes free (126 `how` 2) and the rebellion is **neither won nor lost** (it counts in the total only). Only a rebellion whose war is open at E is "open at E".

## 6. Other endings

### 6.1 Housekeeping (T2, T6, Q4, first)

For each bond ascending by vassal:

- V has ended: drop the bond (its row was closed with V's ending event by conflict's housekeeping or conquest); no event.
- O has ended: the row is already closed with O's ending event E. Append **`vassal_freed`** with `how` 0 when E is a `civ_conquered` whose `conqueror` is V, else `how` 2; cause E. In Q4 it needs `quiet_events_left(V)` ≥ 1, else it waits for the next step with the bond marked closed. Drop the bond.

### 6.2 A long-weakened overlord (T2, Q4)

For each bond: weak now when f(O) × 1000 < `weak_force_permille` × f(V). Not weak: weak_since = 0. Weak and weak_since = 0: weak_since = Y. Weak and Y − weak_since ≥ `weak_years`: append `vassal_freed` `how` 4; causes the bond event and the event of `last_war_end(O)` when it is not 0, ascending; close the row; drop the bond. No draw. Q4 budget: V, else it waits.

### 6.3 Release (T2, Q4)

Eligible: Y − since ≥ `release_min_years`; d(O, V) ≥ `release_min_disposition`; `serving(V, O)` is false (V is not fighting for O now); `release_permille` > 0.

```
p = chain(release_permille; release_temper[τ(O)])           // T2, cap 1000
p = min(1000, chain(...) × L)                                // Q4
release = chance_pm(D(hist.vassalage.release; V, O, 0), p)
```

On yes: `vassal_freed` `how` 5, cause the bond event; close; `credit(r_V, r_O, +release_memory, event)`. Q4 budget: V.

(r3) A release needs a reason, cites it, and runs before tribute dues: changed by FA-01a 1.3.

### 6.4 Absorption (T2, Q4; rare)

Eligible: Y − since ≥ `absorb_min_years`; f(V) × 1000 ≤ `absorb_force_permille` × f(O); r_V = r_O or d(O, V) ≥ `absorb_min_disposition`; V is not the only alive civilization of its race ((r3) at 0.34.0 every alive civilization was counted; FA-01a 2.3 counts only visible ones, audit A2); V is at war with no one (no open `war` row of V); `absorb_permille` > 0.

```
p = chain(absorb_permille; absorb_temper[τ(O)])   (Q4: min(1000, p × L))
absorb = chance_pm(D(hist.vassalage.absorb; V, O, 0), p)
```

On yes (Q4 budget: V needs 1):

1. Append **`vassal_absorbed`** (127): region R*(V), settlement V's capital (0 when none); participants V `vassal`, O `overlord`; values `years` (Y − since), `telling`; cause the bond event.
2. `ConflictSubsystem::absorb(ctx, V, O, event)`: every standing settlement of V ascending passes to O (`set_settlement_owner(s, O, event)`, no toll, no excess rule); every region V holds passes to O (`set_region_owner(R, O, event)`); `end_civilization(V, event)` (it is V's `ending_event`); every open relation of V is closed with it in `RelationKey` order, the `vassal` row included; claims and strains of V dropped. O's capital does not move.
3. Drop the bond.

**What other subsystems do with it** (seams to add; each reads kind 127 where it reads `civ_conquered`, with `overlord` as the conqueror): relations (the absorbed peoples stay as subjects under new rulers, P5-03's rule for a change of owner without war); artifacts (V's kept artifacts pass to O as on a conquest, P5-11's move for `civ_conquered`); figures (V's living figures end as with any realm's end, P5-06); pantheon (V's cults close by its finishing rule). Renaming has no rule for it. Monsters, alliances: V's alliances and trades close with step 2.

## 7. Blocs (amends P5-04 6.2, 6.3, 6.7, 7.3, 10.5; design 5 exit check)

### 7.1 The bloc

```
members(c) = {O} ∪ M(O)   when c is a vassal of O
members(c) = {c} ∪ M(c)   otherwise
M(x)       = A(x) ∪ Vas(x) ∪ ⋃_{z ∈ A(x)} Vas(z)
bs(c)      = min(1000, Σ_{m ∈ members(c)} s(m))
```

So a vassal counts in its overlord's bloc wherever its overlord is counted, and the bloc of a vassal is its overlord's. One free function `bloc_members(const AllianceView*, const VassalView*, c)` (declared in `conflict.hpp`, ascending, distinct) is the only definition, used by alliances (6.2's cache), conflict's fear (P5-04 7.3) and the threat rb (3.2 uses A and Vas directly, not the bloc). The digest's statistics use the same rule on the relation rows (16.1).

### 7.2 The bloc test of a submission

A submission of L to W passes when bs(W) + s(L) ≤ `history.alliances.bloc_share_max` (500): no submission puts a bloc above half the land (design 5 "Blocs"). L's own allies do not join W's bloc (they are L's, and L's bloc becomes W's only through L).

The alliance formation test (P5-04 6.3) reads bs as 7.1 defines it, with the vassals of both sides counted.

### 7.3 Shedding (T2, Q4, vassalage's last rule)

P5-04 6.7 item 2 sheds allies first, in the alliances step. Then, for each civilization O ascending with Vas(O) not empty, A(O) empty and bs(O) > `bloc_lapse_share` (700): while bs(O) > 700 and Vas(O) is not empty, the vassal with the smallest s (then the larger id) goes free: `vassal_freed` `how` 6, cause the bond event; close; drop. In Q4, when that vassal has no budget, O's pass stops (as P5-04 6.7 item 2).

## 8. What vassalage changes in other rules

### 8.1 Bound pairs (amends P3-06 5.3, 7.2, 5.4; P5-11b 4.1 W and C)

`bound(a, b)` is true when any holds: Ov(a) = b; Ov(b) = a; Ov(a) = Ov(b) ≠ 0; Ov(a) ≠ 0 and b is allied with Ov(a); Ov(b) ≠ 0 and a is allied with Ov(b).

- **Claims** (5.3 and 23.2): no claim (a, b) is raised for a bound pair. Strain still builds (it feeds nothing but tension's claimed pairs, which a bound pair never is).
- **Declarations** (7.2 candidates, the flare-up pair of 7.2 item 2, P5-11b's `deed_war_target` and `deed_claim_target`): a bound pair is never a candidate. The only war between a vassal and its overlord is 5.2's.
- **Ally calls** (P5-04 6.5): a call to z is not made when `bound(z, e)` (a vassal is never called against its overlord, its overlord's allies or vassals, and an overlord's ally never against the overlord's vassal).

### 8.2 Alliances (amends P5-04 6.3, 6.4)

- No alliance forms (6.3) between a pair of which either is a vassal. Origin alliances (6.4) still form (kin of one camp know each other, P5-04 reading 25) unless the pair is bound.
- A vassal keeps its alliances, renewals and trades. An overlord and its vassal never ally.

### 8.3 Fear and deterrence (amends P5-04 7.3, 7.4)

- Fear of blocs reads bs of 7.1.
- Deterrence: the sum over z ∈ allies(b) gains the vassals of b (same conditions: z ≠ a, not allied with a, `reaches(z, a)`); a vassal's overlord is not added to the vassal's deterrence (protection is a draw, 4.3).

### 8.4 Spoils

A vassal that joined (4.2) or an overlord that came to protect (4.3) is not an ally in the alliances subsystem's records: no spoils are owed to it (P5-04 6.11 reads only its own joined records). A war won by submission (3.1) has tribute 0 in `WarSpoils`.

### 8.5 Figures (amends P5-06 6.4 rule 3)

The deeds that name a ruler gain: `vassal_submitted` (the vassal and the overlord), `vassal_rebelled` (the rebel), `vassal_freed` with `how` 0 or 1 (the vassal), `vassal_absorbed` (the overlord). Templates name them with `{role:under}`.

### 8.6 Temper and corruption (summary)

The ruler's effective temper enters every decision through a record: the overlord's in 3.1, 3.2, 4.1, 4.3, 5.1, 6.3 and 6.4, the vassal's in 3.1, 3.2, 4.2 and 5.1. A corrupted ruler's temper is warlike or grasping (P5-11), so a corrupted vassal rebels more often and bows less, and a corrupted overlord takes more tribute and absorbs more; a rebellion by a corrupted vassal cites the corruption (motive 5), which counts in P5-11b's `corruptions_aftermath`.

**No new dark deed** (brief item; reading R-4). A deed "force a neighbour to submit" is not added: a submission is the weaker realm's choice and is drawn on its own temper; making a corruption a path to vassals would make the dark deed a path to a bloc, against the runaway bound; and the dark heart already shows in vassalage through motive 5 and the temper records. A "corrupted vassal rebels" deed is not added either (Paul, Q-FA-01-5, 2026-12-01: not now).

### 8.7 Grudges, strain, dispositions

Grudges and `wronged` sets of a pair are unchanged by a bond (they decay as every grudge). Disposition memory moves only through `RelationsSubsystem::credit` at fixed points of this subsystem's run with an event of the step (P5-03a audit A4): submission −`submit_memory`, a join or protection +`join_memory`, a counted refusal −`refuse_memory`, a rebellion −`rebel_memory`, a release +`release_memory`.

# Part 2. Carried items (FA-00 3.4)

## 9. Land marked by history (proposals "Land marked by history", Paul 2026-12-01)

### 9.1 Kind 43: the renaming rule

Kind 43 `region_renamed` gains the value **`rule`** (appended; no schema change). Its code is fixed in code, in `renaming.hpp`, by the rule's data key:

| Code | Key | Code | Key |
| --- | --- | --- | --- |
| 1 | `conquest` | 5 | `plague` |
| 2 | `capital_sack` | 6 | `heartland` |
| 3 | `great_sack` | 7 | `ravage` |
| 4 | `slaughter` | 8 | `deep` |

The renaming subsystem sets it to the code of the rule that renamed the region. The stage check `renaming_rules` (P5-12 4) gains: `renaming rule '<key>' has no rule code` for a data key not in the table. A later stage that adds a rule appends a code. Reading R-5: codes are fixed in code so that the world file says which rule acted without carrying the data.

### 9.2 Kind 92: the blight's strength

What the rule already computes (`FiguresSubsystem::blights`, `figures.cpp`): the region (its tower's), the struck settlements and their dead (each population × `blight_toll_permille` div 1000), and the total `dead`, already stored. The toll per mille is one tuning value for every blight, so it says nothing per event. Kind 92 gains the value **`strength`** (appended):

```
strength = 1 + (dead ≥ blight_strong_dead ? 1 : 0) + (dead ≥ blight_great_dead ? 1 : 0)       // 1 to 3
```

with two fields appended to `history.figures` (13.3). A blight on an empty region has strength 1: the land is blighted, nobody died. P6 derives the extent from it (FA-00 9). Reading R-6.

## 10. Dark-deed and critic items (P5-11b critic F1, F2, F3, F5, F7)

| Item | Rule | Changes worlds |
| --- | --- | --- |
| F1 expulsion deed | Template 62 (data): `{turned?Its heart turned by a dark gift against\|Hating} the {race:plural}, {civilization}{civilization:under} drove them out of {settlement}, …` (rest unchanged). Under P3-04 8.4's two-word form, value 1 takes the first word, so a deed (`turned` 1) opens with the dark clause and an ordinary expulsion with "Hating". (The shipped row of 0.33.0 is `{turned?Turned against\|Hating}`; P5-11b 6.2 printed the two words in the other order.) | report only |
| F2 deeds in the summary | The **deed event** of an event 117 with `deed` d ≠ 0 is the event of P5-11b check 8.1 (the first event x > e of the same year, of d's kind, citing e). It becomes a **companion** of its 117 (P3-07 24.2's sense): at both levels it is shown whenever the 117 is shown, printed directly after it. | report only |
| F3 deaths by age | P5-06 6.9 as amended by P5-11b 5.5: a `figure_died` with `how` ≠ 2 whose figure's `start_event` is of kind 117, 119, 121, 125, 126 or 127 cites the civilization's `founding_event` in place of the `start_event`. With `how` 2 (in exile) it keeps the `start_event`. | yes |
| F5 temper and deed | (a) Template 117 (data): `{artifact}, {artifact:kind} of {god:titled}, turned the heart of {civilization}{civilization:under}{deed? to darkness\| to war\| to conquest\| to treachery\| against its own subjects\| against the gods of others\| against its own captains\| to cruelty}.` (eight words, deed 0 to 7 in order; `temper` stays stored and is read by the reign tag). (b) `[figures]` reign tag (P5-11a 8.6): each corruption x of the reign prints `, <word> from <year>` only when x's temper differs from the temper in force before it (the drawn temper for the first, else the previous turn's); otherwise `, dark from <year>`. | report only |
| F7 the Butcher's clause | (a) No rule change: the clause renders exactly when a `battle_led` cites a `bearer_corrupted` (P5-11b 5.1). (b) Report rule (P3-07): a battle kind (22, 23, 71, 85) that cites a `bearer_corrupted` is a summary candidate in its own right, ranked at max(stored salience, 55) (`SUMMARY_BUTCHER_SALIENCE`, `digest.hpp`; the stored salience is unchanged). (r3, lead ruling L-V5) A candidate is not guaranteed a line: when the world's summary threshold is above 55 the battle is not shown. (c) Validation checks that the count of full-level lines containing ` gave no quarter` equals `battles_by_butchers` on the sweep and reports both; a difference is a defect. | report only |

## 11. T16: no rule change

No rule changes for T16 (Paul, Q-FA-01-9, 2026-12-01). T16 (repeated battles per thousand, P5-02 21.4) stays a reported rate with the bound of at most 2 repeated battles per thousand, pooled over both samples (17.1). The calibration agent reports it and may not tune conflict only to move it.

## 12. `set_alliances` overloads (P5-11b audit A2)

`ArtifactsSubsystem::set_alliances(AlliancesSubsystem*)` is renamed **`set_alliance_seams(AlliancesSubsystem*)`** (it sets the view and the seams). `set_alliances(const AllianceView*)` sets the view only. **Fatal** at the subsystem's first step (`prepare`): when the alliance view is set, the seams are not, and any deed weight `war` or `betray` is above 0 (`history: artifacts: deed weights need set_alliance_seams`). Likewise, when `ConflictSubsystem::has_vassals()` (a vassal view is set), any deed weight `war` is above 0 and `set_vassalage` was not called: `history: artifacts: deed weights need set_vassalage`. Deed 1's commit (P5-11b 4.2) calls, after `AlliancesSubsystem::answer_declaration`, `VassalageSubsystem::answer_declaration(ctx, w)` (4.2 and 4.3 now; w into vassalage's `answered_`), then the figures' answer.

Test-writer items of FA-00 3.4 (stale references) are in 20.4; the census's dead kinds and the rulers per realm are settled (17.4).

# Part 3. Data and catalogue

## 13. Streams and tuning

### 13.1 Streams (appended to `core/streams.hpp` after the 132nd, in this order; 139 in all)

| # | Stream | Key (a, b, k) | Year | Drawn |
| --- | --- | --- | --- | --- |
| 133 | `hist.vassalage.submit` | (w, L, 0) | start(w) | once per eligible ending (3.1) |
| 134 | `hist.vassalage.threat` | (a, b, 0) | Y | once per eligible claim per T2 (3.2) |
| 135 | `hist.vassalage.call` | (w, V, 0) | Y | once per call made (4.2) |
| 136 | `hist.vassalage.protect` | (w, O, 0) | Y | once per protection call made (4.3) |
| 137 | `hist.vassalage.rebel` | (V, O, 0) | Y | once per eligible bond per T2 (5.1) |
| 138 | `hist.vassalage.release` | (V, O, 0) | Y | once per eligible bond per step (6.3) |
| 139 | `hist.vassalage.absorb` | (V, O, 0) | Y | once per eligible bond per step (6.4) |

Keys are ids stored in the world; each (stream, year, key) is drawn at most once (one step per year for T2 rules; a quiet step's start year is not a tick year).

### 13.2 `history.vassalage` (new fixed id of kind `history`; `game/data/history/vassalage.toml` and both fixture roots)

Every field required. "Default" is the code default of a hand-made tuning (every rule off, I0 of 18). A temper record is {`steady`, `warlike`, `peaceable`, `grasping`, `just`}, each int(0, 4000). (r3) Column "Shipped 0.34.0" holds the calibrated values (17.3, `docs/reviews/fa-01-calibration.md`), with the start in parentheses where it differs. FA-01a 3.1 later changed five shipped values (`abandoned_years` 100, `rebel_abandoned_permille` 4000, `tribute_years` 100, `tribute_permille` 40, `release_permille` 5) and appended three optional fields; `game/data/history/vassalage.toml` holds the current values.

| Field | Type | Shipped 0.34.0 | Default | Rule |
| --- | --- | --- | --- | --- |
| `vassals_max` | int(0, 16) | 3 | 0 | A2, B3 |
| `submit_permille` | int(0, 1000) | 550 (start 450) | 0 | 3.1 |
| `submit_force_permille` | int(1, 1000) | 700 | 1000 | A3 |
| `submit_min_disposition` | int(−2000, 2000) | −700 | −1000 | 3.1 |
| `submit_full_disposition` | int(−2000, 2000) | 400 | 1000 | 3.1 |
| `submit_disposition_floor` | int(0, 1000) | 150 | 1000 | 3.1 |
| `submit_temper_overlord` | record | 1000, 800, 1200, 1400, 1100 | all 1000 | 3.1, 3.2 |
| `submit_temper_vassal` | record | 1000, 500, 1400, 900, 1000 | all 1000 | 3.1, 3.2 |
| `submit_max_permille` | int(0, 1000) | 900 | 1000 | 3.1, 3.2 |
| `threat_permille` | int(0, 1000) | 15 | 0 | 3.2 |
| `threat_force_permille` | int(1, 1000) | 350 | 1000 | B4 |
| `tribute_years` | int(1, 1000) | 50 (FA-01a: 100) | 50 | 4.1 |
| `tribute_permille` | int(0, 1000) | 20 (FA-01a: 40) | 0 | 4.1 |
| `tribute_temper` | record | 1000, 1000, 700, 1500, 1000 | all 1000 | 4.1 |
| `call_defend_permille` | int(0, 1000) | 850 | 0 | 4.2 |
| `call_attack_permille` | int(0, 1000) | 750 (start 650) | 0 | 4.2 |
| `call_weary_years` | int(0, 1000) | 50 | 0 | 4.2 |
| `call_weary_permille` | int(0, 1000) | 900 (start 600) | 1000 | 4.2 |
| `call_busy_permille` | int(0, 1000) | 100 (start 300) | 0 | 4.2, 4.3 |
| `call_temper` | record | 1000, 1200, 700, 700, 1100 | all 1000 | 4.2 |
| `call_cold_floor` | int(0, 1000) | 500 (start 300) | 1000 | 4.2 |
| `forfeit_permille` | int(0, 1000) | 30 | 0 | 4.2 |
| `refuse_grudge` | int(0, 2000) | 100 | 0 | 4.2 |
| `defiance_max` | int(0, 10) | 2 | 0 | 4.4 (0 off) |
| `protect_permille` | int(0, 1000) | 600 | 0 | 4.3 |
| `protect_temper` | record | 1000, 1200, 900, 600, 1300 | all 1000 | 4.3 |
| `vassal_wars_max` | int(1, 16) | 2 | 2 | 4.3 |
| `abandoned_years` | int(0, 1000) | 150 (start 100; FA-01a: 100) | 0 | 4.3 |
| `rebel_permille` | int(0, 1000) | 6 (start 4) | 0 | 5.1 (per tick year) |
| `rebel_max_permille` | int(0, 1000) | 300 | 1000 | 5.1 |
| `rebel_min_years` | int(0, 10000) | 50 | 0 | R1 |
| `rebel_bar_years` | int(0, 10000) | 150 | 0 | 5.3 |
| `rebel_force_permille` | int(1, 4000) | 700 | 1000 | 5.1 |
| `rebel_strength_cap` | int(1000, 4000) | 2000 | 1000 | 5.1 |
| `rebel_busy_permille` | int(0, 4000) | 1500 | 1000 | 5.1 |
| `rebel_hate_permille` | int(0, 4000) | 1000 | 0 | 5.1 |
| `rebel_abandoned_permille` | int(0, 4000) | 3000 (start 2000; FA-01a: 4000) | 1000 | 5.1 |
| `rebel_temper` | record | 1000, 1600, 500, 1200, 800 | all 1000 | 5.1 |
| `rebel_overlord_temper` | record | 1000, 1100, 700, 1400, 600 | all 1000 | 5.1 |
| `weak_force_permille` | int(0, 4000) | 600 | 0 | 6.2 (0 off) |
| `weak_years` | int(1, 10000) | 100 | 100 | 6.2 |
| `release_permille` | int(0, 1000) | 2 (FA-01a: 5) | 0 | 6.3 (per tick year) |
| `release_min_years` | int(0, 10000) | 200 | 0 | 6.3 |
| `release_min_disposition` | int(−2000, 2000) | 0 | 0 | 6.3 |
| `release_temper` | record | 300, 0, 1000, 0, 1000 | all 1000 | 6.3 |
| `absorb_permille` | int(0, 1000) | 1 | 0 | 6.4 (per tick year) |
| `absorb_min_years` | int(0, 10000) | 300 | 0 | 6.4 |
| `absorb_force_permille` | int(0, 1000) | 300 | 0 | 6.4 |
| `absorb_min_disposition` | int(−2000, 2000) | 150 | 0 | 6.4 |
| `absorb_temper` | record | 1000, 1200, 600, 1500, 800 | all 1000 | 6.4 |
| `submit_memory`, `join_memory`, `refuse_memory`, `rebel_memory`, `release_memory` | int(0, 1000) each | 30, 15, 30, 60, 40 | 0 | 8.7 |

**Data checks** (P3-01's form, messages exact):
- `vassalage_disposition`: `submit_full_disposition <a> is not above submit_min_disposition <b>`.
- `vassalage_force`: `threat_force_permille <a> is above submit_force_permille <b>` (a threat needs a weaker realm than a lost war).

`--event-intensity` scales `threat_permille` and `rebel_permille` by I (3.2, 5.1); no other setting reads this tuning. No new world-creation setting (FA-00 4.6).

### 13.3 Other tuning (appended fields; data)

| Id | Field | Type | Start | Default | Rule |
| --- | --- | --- | --- | --- | --- |
| `history.figures` | `blight_strong_dead` | int(0, 10^9) | **220** shipped (start 200; about a third of blights) | 0 | 9.2 |
| `history.figures` | `blight_great_dead` | int(0, 10^9) | **390** shipped (start 1000, at which no blight reached strength 3; about a sixth) | 0 | 9.2 |

(r3) Calibrated in integration part 2 on seeds 0 to 99 at 1024: 35 blights, strengths 1/2/3 in 49%, 34% and 17% (BL met).

Data check `figures_blight`: `blight_strong_dead <a> is above blight_great_dead <b>`.

## 14. Event kinds and templates

### 14.1 Catalogue (appended after 120; caused 1 for every kind; charged civilization = first civilization role)

| id | key | region | settlement | roles (seq: role, type, min–max) | values (seq: key, range) |
| --- | --- | --- | --- | --- | --- |
| 121 | `vassal_submitted` | 1 | 0 | 1 `vassal` civ 1–1; 2 `overlord` civ 1–1 | 1 `how` 0–1; 2 `telling` 0–2 |
| 122 | `vassal_tribute` | 0 | 0 | 1 `payer` civ 1–1; 2 `payee` civ 1–1 | 1 `people` ≥ 1; 2 `periods` ≥ 0; 3 `forfeit` 0–1; 4 `telling` 0–2 |
| 123 | `vassal_joined_war` | 0 | 0 | 1 `vassal`; 2 `overlord`; 3 `enemy` (civ, 1–1 each) | 1 `side` 0–1; 2 `telling` 0–2 |
| 124 | `vassal_refused` | 0 | 0 | 1 `vassal`; 2 `overlord`; 3 `enemy` | 1 `motive` 0–4; 2 `counted` 0–1 |
| 125 | `vassal_rebelled` | 1 | 0 | 1 `rebel`; 2 `overlord` | 1 `motive` 0–6; 2 `telling` 0–2 |
| 126 | `vassal_freed` | 0 | 0 | 1 `vassal`; 2 `overlord` | 1 `how` 0–6; 2 `telling` 0–2 |
| 127 | `vassal_absorbed` | 1 | 2 | 1 `vassal`; 2 `overlord` | 1 `years` ≥ 0; 2 `telling` 0–2 |
| 128 | `overlord_defended` | 0 | 0 | 1 `overlord`; 2 `vassal`; 3 `enemy` | 1 `telling` 0–2 |

Appended values on existing kinds: 43 `rule` (1–8, 9.1); 92 `strength` (1–3, 9.2).

**`telling`** = n mod 3, with n the number of events of the same kind appended earlier in the world (the subsystem's counter). For a `vassal_tribute` with `forfeit` 1, `telling` is 0 (its counter still advances).

**Codes.** 121 `how`: 0 after a war, 1 under threat. 124 `motive`: 0 reluctance, 1 weary, 2 a war of its own, 3 its ruler, 4 cold toward its overlord. 125 `motive`: 0 long chafing, 1 its overlord at war, 2 grown strong, 3 old hatred, 4 its ruler's temper, 5 a dark heart, 6 abandoned. 126 `how`: 0 won in war, 1 by a truce, 2 its overlord fell, 3 its overlord submitted to another, 4 its overlord long weakened, 5 released, 6 let go by the bloc rule.

(r3) The ranges of 124 `motive` (0–5) and 125 `motive` (0–7) are widened by FA-01a 3.2.

**Browser** (amends P4-05 4.4; no new group, `ALL_GROUPS` unchanged): 121 to 124, 126 and 128 in `alliances`; 125 in `war`; 127 in `realms`. `event_symbol` plain for all.

### 14.2 Templates and salience (data, `history.report`; words are taste, the structure is not)

The two-word form `{v?A|B}` gives A for 1 and B otherwise; the three-word form gives w0, w1, w2 for 0, 1, other; a longer choice indexes from 0 (P3-04 8.4, 8.5, P5-08's nine-word limit).

| Kind | Sal. | Template |
| --- | --- | --- |
| 121 | 60 | `{how?Fearing war,\|After its defeat,} {vassal}{vassal:under} {telling?bowed to\|swore fealty to\|bent the knee to} {overlord}{overlord:under} and became its vassal.` |
| 122 | 10 | `{payer} {telling?paid tribute to\|sent its due to\|rendered tribute to} {payee}{forfeit? as a forfeit for its refusal\|}; {people} {people?was\|were} carried off.` |
| 123 | 30 | `{vassal}{vassal:under} {telling?marched at the call of\|answered the summons of\|took the field for} its overlord {overlord} against {enemy}.` |
| 124 | 35 | `{motive?Loath to march\|Weary of war\|With a war of its own to fight\|At its ruler's word\|Grown cold toward its overlord}, {vassal}{vassal:under} would not answer the summons of {overlord} against {enemy}{counted?, and paid a forfeit for it\|}.` |
| 125 | 70 | `{motive?Long chafing under its yoke\|Seeing its overlord at war\|Grown strong\|Bearing an old hatred\|Under a proud ruler\|Its heart turned by a dark gift\|Abandoned in its hour of need}, {rebel}{rebel:under} {telling?rose against\|threw off the yoke of\|renounced its oath to} {overlord}.` |
| 126 | 55 | `{vassal}{vassal:under} {how?won its freedom from\|fought to a standstill and went free of\|went free at the fall of\|went free of\|slipped free of the waning power of\|was released from its oath by\|was let go by} {overlord}{how?\|\|\| when it bowed to another\|\|\| as its realm grew too great}.` (both choices have seven words, `how` 0 to 6) |
| 127 | 70 | `{vassal}, a vassal of {overlord}{overlord:under} for {years} {years?year\|years}, {telling?was taken into its realm\|passed wholly under its rule\|ceased to be a realm of its own}.` |
| 128 | 30 | `{overlord}{overlord:under} {telling?came to the defence of\|marched to protect\|took up arms for} its vassal {vassal} against {enemy}.` |

(r3) The templates of kinds 40, 122, 124, 125 and 126 are changed by FA-01a 3.3.

Companions (P3-07 24.2): 123, 124 and 128 are companions of the `war_declared` they cite and never summary candidates alone; 122 is a summary candidate only when `forfeit` is 1; 125 and its `war_declared` are each other's companions. Every new kind with salience ≥ the summary minimum is a candidate.

Samples (illustrative names): `After its defeat, the Hold of Durn bowed to the Kingdom of Cear under Aldred and became its vassal.` · `Seeing its overlord at war, the Hold of Durn under Balin II threw off the yoke of the Kingdom of Cear.` · `The Hold of Durn went free of the Kingdom of Cear when it bowed to another.`

# Part 4. Schema, readers, report

## 15. Schema 16 and reader checks

### 15.1 Schema 16 (hard rule 7)

`relation.kind` gains the key **`vassal`** (a = the vassal, b = the overlord, both type 3; asymmetric; opened by `vassal_submitted`, closed by `vassal_freed`, `vassal_absorbed` or a side's ending event). No DDL statement changes; no table or column is added. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` become **16**; readers refuse version 15 worlds. The empty world keeps its page count; its bytes change (the version), so `p0-worlds.txt` is re-recorded. `docs/specs/schema.md`: the version line; section 5's row "15 → 16 with generator 0.34.0 (FA-01): relation kind `vassal`; event kinds 121 to 128; values `rule` on 43 and `strength` on 92; no DDL change; readers refuse 15. Proposals 'Schema 16: vassal relations (FA-01)'"; section 6's rows of 121 to 128, and the rows of 43, 92 and of 62, 82 and 117 brought up to date (they still lack P5-11b's values `turned`, `driven`, `deed`).

### 15.2 Event and relation checks

One function `vassal_tables_problem` (in `vassalage_checks.cpp`), called by both readers (`HistoryView::load` and the digest's `read_history_tables`) after `monster_tables_problem` and the artifact checks, so both give the same first error. Forms: `corrupt table 'event': row <k>: <reason>` and `corrupt table 'relation': row (<a_type>, <a_id>, <b_type>, <b_id>, <kind>, <since>): <reason>`; the first failing row in id (key) order. (r3) As built, the function checks the `vassal` rows first (V1 to V3), then the value ranges, then the events (V4 to V13) in id order; tests corrupt one thing at a time, so only a world with two faults tells this order apart.

| # | Check | Reason text |
| --- | --- | --- |
| V1 | a `vassal` row has a_type = b_type = 3, a ≠ b, its `since_event` a `vassal_submitted` of year `since` naming a as `vassal` and b as `overlord` | `vassal since_event <e> is not a vassal_submitted of the pair` |
| V2 | a closed `vassal` row's `until_event` is a `vassal_freed` or `vassal_absorbed` naming the pair, or the `ending_event` of a or b | `vassal until_event <e> does not end the bond` |
| V3 | no civilization is a of two `vassal` rows in force in one year, nor a in one and b in another in force in one year; (r3, L-V1) when two rows overlap both fail, and the error names the first of them in key order | `vassal rows overlap for c<c> in <year>` |
| V4 | every 121 opens exactly one `vassal` row; `how` 0 cites a `peace` or `war_won` whose loser is the vassal and winner the overlord; `how` 1 cites a kind 20 or 39 with the overlord as `claimant` and the vassal as `holder` | `vassal_submitted how <h> and its cause disagree` |
| V5 | 122, 123, 124, 125 and 128 fall in a year in which their pair's row is in force (vassal, overlord) | `<key> outside a bond` |
| V6 | 122 `forfeit` 0 has `periods` ≥ 1 and cites the bond's 121; `forfeit` 1 has `periods` 0 and cites a 124 of the pair with `counted` 1 | `vassal_tribute forfeit <f> and its cause disagree` |
| V7 | 123, 124 and 128 cite a `war_declared` whose principals are the overlord (123, 124) or the vassal (128) and the `enemy`; 123's `side` is 0 when the overlord is the defender | `<key> does not follow its war` |
| V8 | every 125 is cited by a claim (20 or 39) of the rebel on the overlord in the same year, and that claim by a `war_declared` with the rebel as attacker | `vassal_rebelled without its war` |
| V9 | 126 `how` 0 or 1 cites a `peace`, `war_won`, `truce` of a war whose declaration cites a 125 of the pair, or (`how` 0) a `civ_conquered` of the overlord with the vassal as `conqueror`; `how` 2 cites the overlord's `ending_event`; `how` 3 cites a 121 naming the overlord as `vassal` | `vassal_freed how <h> and its cause disagree` |
| V10 | every 127 is its vassal's `ending_event` | `vassal_absorbed is not the vassal's end` |
| V11 | a kind 40 cites a `peace` or `war_won` (as before), a 121 or a 124 | `settlements_ceded without its cause` |
| V12 | 43 `rule` in 1–8; 92 `strength` in 1–3 | (r3, L-V2) P5-03 16.4's form, as every other range check of both readers: `value <key> <v> outside <lo> to <hi>` (for example `value rule 9 outside 1 to 8`); r2's `<key> <value> outside its range` was a paraphrase of it |
| V13 | no `figure_died` with `how` ≠ 2 cites an event of kind 117, 119, 121, 125, 126 or 127 | `figure_died cites a deed of its life` (replaces P5-11b check 8.6's text) |

(r3) V9 for `how` 5 and the new check V14 are changed and added by FA-01a 5.

Ranges of the new values are checked by the generic value check (P5-03 16.4). The amended P3-06 claim-cause check accepts a claim citing a 125 (as it accepts P5-11b's deed claim citing a 117).

## 16. Report v15, timeline, browser, viewer (amends P3-07; new section 38)

### 16.1 History report

**Version**: `# worldgen history v15` at both levels; the growth rule holds.

**`[vassalage]`** (new block after `[alliances]`):

```
[vassalage]
vassalage: <n> submitted (<a> after a war, <t> under threat), <m> standing at E; ended: <r> won in war, <u> by a truce, <f> at the overlord's fall, <o> by the overlord's submission, <w> by weakness, <l> released, <s> let go, <b> absorbed, <x> with the vassal's end
  c<v> <name> under c<o> <name>: <from>-<to|E>, <after a war|under threat>, e<id>[; tribute <k> times, <p> people][; joined <j>, refused <r>][; rebelled e<id>[, e<id>…]][; <ending word> e<id>]
calls: <j> joined (<d> in defence, <a> in attack), <r> refused (<x> excused); overlords came <c>
rebellions: <n>; won <w>, truce <t>, lost <l>, open at E <o>
```

Ending words: `won`, `truce`, `overlord fell`, `overlord bowed`, `outgrew`, `released`, `let go`, `absorbed`, `ended`. A protection call not answered writes no event, so the report does not count it (the report reads only the world file). (r3) The `rebellions:` line counts by L-V12 (5.3, "How a rebellion counts"). FA-01a 4.3 marks lost rebellions on the bond lines. Lines by (from, v, o). **Full**: every line. **Summary**: the three count lines and the bond lines standing at E or ended by rebellion (`how` 0, 1) or absorption, at most `SUMMARY_VASSALS_MAX` (8, `digest.hpp`) by (from, v, o), then `  and <x> more`; with more than `SUMMARY_LINES_CIVS` civilizations, the count lines only. `vassalage: none` when no 121 exists.

**`[civilizations]`** (appended at the end of each block, after `allies:`): `  overlord: c<id> <name> <from>-<to|E>` per bond in which the realm was the vassal (tagged segments, P5-07's kind 6, so the viewer links them), and `  vassals: <n>[; at the end: c<id>, c<id>]`; full lists each bond as `    c<id> <name>: <from>-<to|E>, <ending word>`. (r3, lead rulings L-V4 and L-V11, as built at 0.34.0) The end list gives **ids only**, each kept linkable as an entity segment with no name (it prints the tag; P4-05 audit A1); the `vassals:` line is printed only for a realm that had vassals (reading V-R15). FA-01a 4.4 later names the vassals as `allies:` does (revising L-V4 and L-V11).

**Chronicle**: the templates of 14.2 and 10; the companions of 14.2 and 10 (F2); the summary candidacy of F7 (b).

**`renamed regions:`** (P5-12's list): each line appends ` (<rule key>)` from the value `rule`.

**`[stats]`** (full; appended in this order): `vassal_submissions`, `vassal_submissions_war`, `vassal_submissions_threat`, `vassal_bonds_at_end`, `vassal_tribute_events`, `vassal_tribute_people`, `vassal_forfeits`, `vassal_calls_joined`, `vassal_calls_refused`, `vassal_calls_excused`, `overlords_defended`, `rebellions`, `rebellions_won`, `rebellions_truce`, `rebellions_lost`, `vassals_freed_fall`, `vassals_freed_submission`, `vassals_freed_weak`, `vassals_released`, `vassals_let_go`, `vassals_absorbed`, `settlements_ceded_submission`, `settlements_ceded_defiance`, `wars_ended_in_submission_permille` (121 with `how` 0 × 1000 div the `peace` and `war_won` of non-independence wars; `-` when none), `blights_by_strength` (`<s1>/<s2>/<s3>`; printed always, `0/0/0` when the catalogue has no `blight` kind). FA-01a 4.5 appends three stats after it. **Redefined** (as FA-00 7.3 asks): `bloc_share_max_permille` and `bloc_over_800_years` use 7.1's bloc, read from the `alliance` and `vassal` rows by year.

**Length**: a default world adds about 2 to 6 submissions, their companions and 0 to 3 rebellions with their wars. Bound T18 kept (default median at most 800 lines). (r3) The summary's pinned vassal stories, notes and milestones are added by FA-01a 4.1 and 4.2 (report v16).

### 16.2 Timeline (amends P4-01)

From the `relation` rows it holds:

```cpp
struct VassalBond { std::int64_t vassal, overlord, since, since_event; };
std::int64_t overlord_at(std::int64_t civ, std::int64_t year) const;                 // 0 none
std::vector<std::int64_t> vassals_of(std::int64_t civ, std::int64_t year) const;     // ascending
std::vector<VassalBond> vassal_bonds_at(std::int64_t year) const;                    // ascending (vassal)
std::vector<std::int64_t> bloc_at(std::int64_t civ, std::int64_t year) const;        // 7.1's members, ascending
```

In force at Y: since ≤ Y < until (P3-04 10). Dumps D(Y) gain `vassal <v> <o> <since>` per row in force, ascending.

### 16.3 Browser

Kind groups as 14.1. `civilization_block` lists the `overlord:` and `vassals:` lines as tagged segments. No new search field.

### 16.4 Viewer (viewer engineer)

- **Territory hover** (P4-03a): after the realm name, `, vassal of <overlord name>` when Ov at the shown year ≠ 0, and `, vassals: <n>` when n > 0.
- **Borders**: a border between regions of a vassal and its overlord at the year is drawn with the inner-border dim of P4-03a (10/16 above luma 175, 12/16 otherwise), not black, in `render_territory` (library) and the viewer alike; the legend gains a row `vassal and overlord` with a tooltip. `world-hashes.sh`'s territory hashes change.
- **Headless check** V0 (option `--expect-vassal`): on a check world with a bond at the default year, the hover text names the overlord and the border pixels equal `worldgen-cli render --composite territory`'s. The viewer engineer names the check world (a 512 seed with a bond at the present); B17 and the group checks expect the new kinds in their groups. (r3) As built: seed 53 at 512.
- **Markers**: none. The 3D track is told that `MarkerIndex`, `Timeline` and the colour API gain only the reads above, and no new site.

# Part 5. Targets, invariants, tests

## 17. Targets, census and calibration

### 17.1 Targets (1024 defaults; A = seeds 0–99, B = 100–199; from `[stats]`, `check-world` and the census)

Restated conflict targets (proposals for the lead, FA-00 7.3: FA-01 recalibrates; later sub-stages hold these bands):

| Target | Definition | 0.33.0 | Bound proposed |
| --- | --- | --- | --- |
| G-W wars | `war_declared` per world, median, rebellions included | 25.5 (25) | 22 to 28 on each sample |
| T16 | repeated battles per thousand (P5-02 21.4) | 2.53 (0.51) | at most 2 pooled (reported, 11) |
| G-S standing settlements | median at E | 85 (86.5) | at least 81 |
| G-C conquests | worlds with a `civ_conquered` | 61.5% | 45% to 75% pooled |
| G-X cessions | `region_ceded` per world, median | measured first by validation | within 60% to 110% of 0.33.0's median |
| G-T tribute | kind 33 per world, median | measured first | within 50% to 110% of 0.33.0's (submission replaces some) |
| G-B betrayals | of ended alliances | 17.9% (16.3%) | at most **20%** pooled ((r3) L-V8; r2: 18%) |
| G-L largest bloc | `bloc_share_max_permille` (with vassals), max over worlds | within 570 | at most **620** ((r3) L-V9; r2: 570); `bloc_over_800_years` 0 in every world (hard, stands) |
| G-A alliances | formed, median | 14.5 | 10 to 18 (vassals form none) |
| CI1 | corruptions cited | 71.5% pooled | at least 60% pooled |
| AR8 | most figures in a world | 269 | at most 320 |
| T18 | summary length, default median | 681 | at most 800 |
| M4 | a living monster at the end | 96 (97) | at least 85 of 100 |

New measures (bands to confirm with the lead):

| Target | Definition | Band |
| --- | --- | --- |
| VS1 | worlds with a `vassal_submitted` | 40% to 85% of each sample (FA-00 7.1) |
| VS2 | wars ending in submission | `wars_ended_in_submission_permille` 50 to 200 pooled |
| VS3 | submissions under threat | 15% to 50% of submissions pooled |
| VS4 | bonds at E | worlds with a bond at E 25% to 70%; median bonds at E reported |
| VS5 | vassal calls joined | at least **45%** of calls made pooled ((r3) L-V7; r2: 50% to 85%) |
| VS6 | rebellions | in 20% to 60% of worlds; won or truce 30% to 60% of ended rebellions |
| VS7 | bond length | median years of ended bonds reported; at least 100 |
| VS8 | one level | no vassal of a vassal, one overlord per vassal, no row open past a side's end (hard, every world) |
| K40 | kind 40 | in at least 2% of default worlds (4 of 200; FA-00 6) |
| BL | blight strengths | each of 1, 2, 3 at least 15% of blights pooled |
| timing | `generate` seed 0 1024 release | at most +3 s over 0.33.0 (FA-00 7.2; validation measures the 0.33.0 baseline first, three runs) |

(r3) **As measured at 0.34.0** (`docs/reviews/fa-01-calibration.md`, the shipped values of 13.2 and 13.3; A / B): VS1 70 / 68 worlds; VS2 55 / 68 per mille; VS3 27.0% / 14.3% (20.6% pooled); VS4 52% / 52%, median 1 bond; VS5 52.9% / 46.9% (49.8% pooled); VS6 40 / 39 worlds, won or truce 55.7% / 41.5%; VS7 median 645 / 877 years; K40 14 / 14 worlds; BL 49%, 34%, 17% (after the blight calibration, 13.3); G-W 25.0 / 24.5; T16 1.53 / 1.09 (1.31 pooled); G-S 83 / 83; G-C 63% / 62%; G-X 8 / 7.5; G-T 4 / 4; G-B 19.1% / 19.0%; G-L 600 / 605, `bloc_over_800_years` 0; G-A 14 / 14.5; AR8 274 / 241; T18 684.5 / 692; M4 97 / 97. The lead's rulings: VS5, G-B and G-L restated as in the tables (L-V7 to L-V9); G-L's bound of 570 was already missed at 0.33.0 (584 on the same measure).

### 17.2 Rare happenings for the census (FA-00 6; definitions read from the world file)

| Item | Definition | Band |
| --- | --- | --- |
| `rebellion_won` | a 126 with `how` 0 or 1 | 5% to 40% |
| `rebellion_lost` | a `war_declared` citing (through its claim) a 125, ended by a `peace` or `war_won` with the overlord as winner | 5% to 40% |
| `vassal_absorbed` | a 127 | 2% to 15% |
| `freed_by_fall` | a 126 with `how` 2 | 5% to 40%; (r3, L-V10) measured 0 and 2 worlds of 100, accepted as rare for now and carried to FA-05's rarity census |
| `vassal_released` | a 126 with `how` 5 | 3% to 30% |
| `abandoned_rebellion` | a 125 with `motive` 6 | 2% to 20% |
| `defiant_town` | a 40 citing a 124 | 2% to 20% |
| `settlements_ceded` | a 40 | at least 2% |

The census script (its place is the build engineer's, FA-00 6) gains these definitions in this branch. Validation runs it at the merge and reports the table of FA-00 6 against 0.33.0, item for item.

### 17.3 Calibration (data only; a separate agent; history replayed on cached geography and checked equal to `generate`)

In order: VS1 and VS2 by `submit_permille`, `submit_force_permille` and `vassals_max`; VS3 by `threat_permille`; VS6 by `rebel_permille` and `rebel_force_permille`; VS5 by the call factors; the 6.x endings by their permilles; K40 cannot be raised by data except through VS1 (a miss is reported with the count of submissions that had a foothold candidate); BL by the two blight fields. T16 is reported after each step and is never a tuning target (11). After every step every guard of 17.1 is checked; a step that breaks one is undone and reported. **At most 8 sweeps** on seeds 0–49, then A and B once. A miss is reported, not looped on.

### 17.4 Validation's carried measurements (FA-00 3.4)

The P5 exit check (proposals "P5 exit check measured at 0.33.0") settled two carried items, so they are not validation tasks: kinds 4, 12 and 19 are retired and never emitted (4 and 12 defined and replaced by 38 and 37, 19 retired by P5-06), and the census leaves them out; rulers per realm are measured (median 3.5). Validation still measures:

- The 0.33.0 baseline time (release, seed 0, three runs; the exit check measured a default world at about 10 s wall and 26 s of processor time) and the medians G-X and G-T at 0.33.0 before any FA-01 measurement.

## 18. Invariants (every seed; property tests and `check-world`)

1. **One level** (VS8): at every year each civilization is the vassal of at most one overlord, and no vassal is an overlord.
2. Every `vassal` row is opened by a 121 and closed by a 126, a 127 or a side's ending event; no row is in force in a year after either side's `ended_year`.
3. No `war_declared` names a bound pair (8.1, read at the declaration's year from the `vassal` and `alliance` rows), except one citing (through its claim) a 125 of that vassal and overlord; no claim (20, 39) names a bound pair except one citing a 125.
4. **Replay of submissions.** At each `peace` or `war_won` of a non-independence war, the reference recomputes A1 to A6, the chance and stream 133; it finds a 121 `how` 0 citing the ending exactly when the draw succeeds, and then no `region_ceded`, foothold cession or `tribute` caused by the ending. At each T2, B1 to B5 and stream 134 for every claim.
5. Every 121 is followed, in the same year, by at most one kind 40 citing it, which passes only settlements of the vassal standing in a region the overlord held at the event; no region changes owner with it.
6. Tribute: for each bond, the sum of `periods` of its 122 with `forfeit` 0 equals the number of due years ≤ the bond's last step year, less the dues waiting at its end; each 122's `people` follows 4.1 from the replayed populations.
7. Calls: for each `war_declared` and each vassal of a principal at its year, a 123 or 124 exists exactly when the call was made (4.2's conditions, replayed); with `defiance_max` > 0, a kind 40 cites a 124 exactly when the defiance count reaches it and a candidate exists.
8. Rebellions: every 125 has its claim and `war_declared` in the same year, the war's attacker the rebel; every independence war ends in a 126 (`how` 0 or 1), a bond that stays (the overlord won), or a side's end; a rebel winner pays and receives no cession or tribute by 20.3.
9. No 125 of a vassal in a year below its barred_until (replayed from its last lost rebellion).
10. Absorption: after a 127, the vassal has no standing settlement and no region; every settlement it had standing at the event is owned by the overlord with the 127 as its owner event.
11. Blocs (G-L): no 121 or `alliance_formed` makes bs (7.1) of a member exceed `bloc_share_max` at its year.
12. Every 43 has `rule` equal to the code of the renaming rule the reference replays; every 92 has `strength` of 9.2 from its `dead`.
13. No `figure_died` with `how` ≠ 2 cites a kind of V13; every deed event of a 117 is printed after it at the summary level when the 117 is.
14. **I0** (proof obligation): with the `zero` vassalage tuning, every history table equals the same build with `VassalageSubsystem` not installed and no vassal view or terms set, except the catalogue rows of kinds 121 to 128 and the content hash of `history.vassalage`. Streams 133 to 139 are never drawn.
15. Every invariant of P3-06, P5-04, P5-04a, P5-06, P5-11 and P5-11b holds as amended here.

## 19. Determinism notes (for the auditor)

- Seven keyed streams (133 to 139), keyed by ids stored in the world; stream 133 at the war's declaration year, so a waiting ending draws the same value; no sequential generator (lint rule `history-sequential-rng`).
- Every loop runs over ids taken before the loop (bonds by vassal ascending, claims by (a, b), declarations by event id); members are re-read by id after each append (`history-live-iteration`, `history-member-held-reference`). `answered_` is an ordered set; bonds an ordered map.
- Integer arithmetic only, int64, `checked_mul` on every product of two non-constant terms, the factor chain's intermediate bound of 10^6. **MSVC `/W4`**: every conversion between `std::size_t` and `std::int64_t` is an explicit `static_cast`; no narrowing in brace initialisation; temper indices are checked (`τ` −1 maps to `steady`) before indexing a record (`static_cast<std::size_t>(τ)` only for τ in 0..4).
- No founding of a settlement or civilization by this subsystem; `absorb` ends a civilization through `end_civilization` only, after every transfer; P3-04 6.9's rules on relation passes (copy keys first) hold.
- The quiet-step budget changes when an event is written; the draw of 133 is the same, and the conditions are read when the ending is written ((r3) audit A3, as FA-01a 10; r2 said "never what"): every draw is keyed by ids and a year that waiting does not move (133), but a waiting ending re-reads A1 to A5 and the chance at the later step, so it can end in submission at one step and with the ordinary cost at the next; other decisions are re-drawn only at a new step year in which the state differs (134 to 139 are drawn at most once per step year).
- Report changes are text only, integer and ordered, and part of the cross-platform contract.

## 20. Tests required

### 20.1 Shards (FA-00 4.7)

New CTest entries with their own `SHARD` lines in `worldgen/tests/CMakeLists.txt`: `worldgen-tests-vassalage` (data, unit, reader and report files), `-vassalage-golden`, `-vassalage-property-a`, `-vassalage-property-b`, and the slow entry `-slow-vassalage`. Nothing is added to `-figures-property`, `-figures-p504a`, `-relations-p504a` or `-other`; the build engineer has split those before this branch adds tests (FA-00 3.4). The carried items' tests (9, 10 and 12; 11 has none) go into `-vassalage` too, not into the shards of the stages they amend. Adapter `worldgen/tests/history/fa_01_api.hpp`.

### 20.2 Required tests (numbered)

1. **Data**: every field of 13.2 and 13.3 (bounds, absence, the record shape), the checks `vassalage_disposition`, `vassalage_force`, `figures_blight` and `renaming_rules`' new message.
2. **Factor chain**: the intermediate bound at 10^6, the cap, a factor of 0, the order of factors (a test where reordering changes the result).
3. **Submission, path A** (hand-made worlds): each of A1 to A6 false in turn; the chance at u = p − 1 and u = p; the cost replaced (no 29, 33 or foothold 40 by 22.5); the vassal's own vassals freed (`how` 3); the foothold surrender with two candidate regions (the one with more settlements; then more people; then the smaller id); a capital in the region excluded; a quiet-step ending that waits for the vassal's budget and later decides the same.
4. **Path B**: B1 to B5 each false; allies and vassals of b in rb (one out of reach, one allied with a); one submission per b per step; the claim dropped.
5. **Tribute**: T2 and Q4 (k periods), the last-refuge exemption, n = 0 advancing next, the overlord's temper, a waiting due.
6. **Calls**: each silent condition; the four factors and the motive (ties to the smaller code); excused and counted refusals; the forfeit and the grudge; defiance reaching `defiance_max` with and without a candidate town (each candidate rule: capital, single settlement in a held region, a foothold region); the protection call joined and not joined (abandoned_until set); no call against a bound enemy (8.1).
7. **Rebellion**: R1 to R4; motive priority (5 before 6 before the factors); the claim, the war and the answer in the same step (ally calls and vassal calls); independence ends (won, truce, lost with 20.3's cost, barred_until); aim achieved by the rebel; the overlord conquered by the rebel (`how` 0); the rebel conquered (no 126).
8. **Endings**: housekeeping `how` 2 and 0; weakness over `weak_years` with a reset; release in T2 and Q4 (×L); absorption with transfers, the vassal's end, its relations closed, its kept artifact moved to the overlord, its peoples as subjects; the race's last realm never absorbed.
9. **Blocs**: 7.1's members (an ally's vassal included; a vassal's bloc is its overlord's); the submission bloc test; formation with vassals; shedding by `how` 6 after allies; fear and deterrence with vassals.
10. **Bound pairs**: claims, declarations, the flare-up pair, deed war and claim targets, ally calls.
11. **Carried items**: 43 `rule` for each of the eight rules; 92 `strength` at the band edges; template 62 with `turned` 0 and 1; template 117 for each deed; the reign tag with a same-temper and a different-temper turn; F2's companion at summary; F3's death causes (how 0, 1 and 2; a ruler named by a 121); F7's summary candidacy; 12's two fatal messages and the deed war answered by vassalage in the same step.
12. **Reader**: every check of 15.2 on corrupt fixtures, each with its exact message; both readers give the same first error.
13. **Report v15** on fixture **H24** (`worldgen/tests/data/history-report/h24-v15.toml`, from `fa_01_h24_fixture.py`, built from H23): a bond of each ending, a rebellion of each outcome, a forfeit and a defiant town, the `[civilizations]` lines, the summary selection with more than 8 bonds, the stats, both levels.
(r3, lead ruling L-V6) **Items 3 to 10 as hand-made scenes are retired.** The library has no seam to build such a state (`State` is built only by the engine; conflict's, alliances' and relations' wars, claims and budgets are private), so the 24 scene cases (`history_vassalage_rules_test.cpp`) were deleted. The rules of items 3 to 10 are covered at world level by the reference's replay (`check-world --replay`, every 121 to 128, kind 40 and `vassal` row, with invariants 4, 6, 7 and 11 recomputed from the stream keys) and by the audit's condition table; the edges (each condition false in turn, u = p − 1 and u = p) have no test (audit A6, deferred to FA-05 by FA-01a 9).

14. **Property** (seeds 0–9 at 512 with the fixture tuning `vassalage-small`, which raises every chance so that each kind occurs, and with the shipped tuning; slow: seeds 0–19 at 1024 shipped, 0–4 `turbulent`, 0–4 `civs4`): invariants 1 to 15, I0 with `zero`, and resume (P3-04 16.3) with a bond, a rebellion war and a due tribute across the resume point.

### 20.3 Golden file and reference

`worldgen/tests/golden/fa-01-vassalage.txt` from an independent `worldgen/tests/reference/fa_01_vassalage_reference.py` (fixtures under `worldgen/tests/data/vassalage/`: `vassalage-small`, `vassalage-forced` with a scripted rebellion and absorption, `zero`): per case the hash of the `vassal` rows, of the events 121 to 128 with their values and causes, the kind 40 events, the stats of 16.1, and `check-world` for section 18. The reference gains, in the existing references: `p3_conflict_reference.py` (bound pairs, path A, the independence war), `p5_04_alliances_reference.py` (7.1's bloc, 8.2, 8.3), `p5_06_figures_reference.py` (8.5, F3), `p5_11_artifacts_reference.py` (12's answer), `p5_12_renaming_reference.py` (9.1), `p3_report_reference.py` (v15), `p4_browser_reference.py` (the groups).

(r3) As built, by the lead's rulings at integration:
- **L-V3**: `vassalage-forced` on seed 0 at 512 has one realm per race, so 6.4's "not the only alive civilization of its race" never holds and it cannot absorb; the case reports the absence and does not fail. Absorptions occur in `vassalage-small` (seeds 1, 3, 5, 6, 8, 9). A fixture with two realms of a race would need another golden case.
- **L-V13**: the fixture roots `geo` and `geo-small` keep byte copies of `game/data`'s history files (P3-01 2, checked by `data_history_kinds_test`), the calibrated `vassalage.toml` and blight bands included.
- **L-V14**: P5-04 18.3's coverage case (every kind 63 to 78 on alliances-small) runs with vassalage off (its gates at 0, the I0 of 18.14), since with the shipped vassalage `alliance_spurned` and `spoils_withheld` no longer occur on those seeds; P5-04 13's invariants are still checked with vassalage on by the shipped-data cases.
- **L-V15**: the I0 comparisons of the older stages (relations, monsters, alliances, P5-03's engineer test) set vassalage at zero in the "with" run through `p503api::figures_zero_of`, the helper they already use for the later subsystems.
- **L-V16**: fixtures H21, H22 and H23 were re-run with F3 (10: a death by age cites the realm's founding in place of a deed of its life) and their expected lines cut from the v15 report; H17 to H20 hold no such death and are unchanged.

### 20.4 Stale reference checks (FA-00 3.4, the test writer)

In the same pass: `p3_conflict_reference.py check-world` names 0.27.0 (update to the current version); `p5_03_relations_reference.py` invariant 4 (a colony founded in the year its region is ceded; a same-year `settlement_mixed`) and its old reader error text (lines 1317 and 1726 at 0.24.0); `p5_12_renaming_reference.py`'s `max_weight` (a false positive when two rules share a cause kind); `p5_02_monsters_reference.py` invariants 5 and 11 (superseded by P5-03 9.1 and 9.2).

## 21. Golden values and CI

Every world file and history golden is re-recorded once, after the cross-preset comparison (generator 0.34.0, schema 16, report v15). Must not move: `core_vectors.txt`, `p1-0*`, `p3-02-names.txt`, `p3-03-chronology.txt`. r2 planned the `world-hashes.sh` case `fa-civs4-1024` (four civilizations per race; FA-00 7.4). (r3) **Not built**: `world-hashes.sh` keeps sixteen cases at 0.34.0; the four `civs4` worlds (seeds 0, 3, 7 and 12 at 1024) serve as report inputs of the references instead. Validation reports which cases hold each new kind.

## 22. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the subsystem, its seams in conflict, alliances, figures, relations, artifacts, pantheon, catalogue, data, readers | generator engineer | 1 to 8, 13 to 15 |
| B | carried items 9, 10 and 12 (11 changes no rule) | the same engineer, after A | 9, 10, 12 |
| C | report v15, timeline, browser library | the same engineer, after B | 16.1 to 16.3 |
| D | tests and references | test writer, from this spec | 18, 20 |
| E | calibration (data only) | separate agent (Sonnet) | 17.3 |
| F | goldens, sweeps, census, carried measurements | validation | 17, 21 |
| G | viewer | viewer engineer | 16.4 |
| H | world critic | after F: submissions, rebellions, the chains of tribute lines, the deed fixes | |

Part A touches `vassalage.hpp`, `vassalage.cpp`, `vassalage_checks.cpp`, `conflict.hpp`, `conflict.cpp`, `conflict_war.cpp`, `alliances.hpp`, `alliances.cpp`, `relations.cpp`, `figures.cpp`, `artifacts.hpp`, `artifacts_deed.cpp`, `artifacts_moves.cpp`, `pantheon.cpp` (absorption's cults, through the existing finishing rule), `renaming.cpp`, `event_catalogue.cpp`, `kinds_history.cpp`, `core/streams.hpp`, `db/schema.hpp`, `stages/history.cpp` and the data roots. It also updates `docs/specs/schema.md` (15.1): the version line, section 5's row for schema 16, and in section 6 the rows of kinds 121 to 128, the new values on 43 and 92, and the P5-11b values still missing on kinds 62 (`turned`), 82 (`driven`) and 117 (`deed`).

## 23. Amendments

| Spec | Section | What |
| --- | --- | --- |
| P3-06 | 5.3, 7.2, 5.4 (bound pairs); 7.7, 7.8, 20.3, 21.6, 22.5 (3.1, 5.2, 5.3); 4.3 (the `vassal` relation, deferred there) | 3, 5, 8.1 |
| P3-07 | new section 38 (v15); 24.2 companions (14.2, F2); battle candidacy (F7) | 10, 16.1 |
| P3-04 | 6.4's subsystem list (vassalage after alliances) | 2.1 |
| P5-04, P5-04a | 6.2 bloc, 6.3, 6.4, 6.5 (bound calls), 6.7 item 2 (shedding order), 7.3, 7.4, 10.5 (stat definitions) | 7, 8 |
| P5-06 | 6.4 rule 3 (new deeds), 6.9 (F3) | 8.5, 10 |
| P5-11, P5-11b | 4.2 (deed 1's answer), 4.4 seams, 5.5 (F3), the `set_alliances` setters, 6.2 templates 62 and 117 | 10, 12 |
| P5-12 | 4 (the stage check), 7 (kind 43's `rule`) | 9.1 |
| P5-03 | owner changes by kind 127 | 6.4 |
| P4-01, P4-03a, P4-05 | timeline reads, territory borders and hover, kind groups | 16 |
| `schema.md` | version 16, sections 5 and 6 | 15.1 |

## 24. For P6 and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6 quest hooks | a vassal's grievance (refusals, forfeits, a lost rebellion), a defiant town given up, an absorbed realm's former seat, a rebellion won | 122, 124, 125, 126, 127, the kind 40 events, with places and years |
| P6 land marks | kind 43's `rule`, kind 92's `strength` | 9 |
| Runtime | townspeople's talk of the overlord, tribute and old rebellions; NPC disposition between a vassal's and its overlord's peoples | the `vassal` rows, the events, `race_relation` |
| FA-02, FA-03 | vassal links for faith spread and guild chapters | `Timeline::vassals_of`, `VassalView` |

Each question is a query on the log and the relation rows; nothing needs a replay.

## 25. Deferred

| Item | Why |
| --- | --- |
| Vassals of vassals | Paul, Q-FA-00-7 |
| An overlord's faith spreading to its vassals | FA-02 (it reads `VassalView`) |
| A dark deed of its own for vassalage | 8.6; Paul, Q-FA-01-5: not now |
| Tribute in wealth or goods | design 5: no wealth number |
| A vassal's ruler installed by its overlord | needs succession rules beyond P5-06 |
| Several foothold regions surrendered at once | R-3 |

## 26. Readings taken (for `proposals.md`, "Factions: FA-01 vassalage readings")

- **R-1** Vassalage is not a tension source; the strain of a bound pair raises no claim.
- **R-2** A submission at a war's end replaces the war's cost; the beaten realm keeps its land, except its footholds in the overlord's land.
- **R-3** At most one `settlements_ceded` per submission or defiance (the region with most of the vassal's settlements).
- **R-4** No new dark deed; corruption bears on vassalage through the effective temper and the rebellion motive 5.
- **R-5** Kind 43's `rule` codes are fixed in code by rule key.
- **R-6** Kind 92's `strength` is a band of the blight's dead (1 to 3).
- **R-7** A vassal's bloc is its overlord's; a bloc counts allies, vassals and allies' vassals (7.1); vassals are shed only after allies, by the 700 per mille rule.
- **R-8** A rebellion is a war that writes a fresh claim first (design 5's "every war cites a claim"), fought as any war; a rebel that wins or makes a truce goes free with no cession or tribute; a rebel that loses pays 20.3's cost and stays a vassal.
- **R-9** A vassal forms no new alliance except by origin; it keeps its alliances and trades.
- **R-10** Tribute is taken in people every 50 years, carried off, with no gain to the overlord. (r3) Changed by FA-01a 1.6 and R-a5: every 100 years at 40 per mille.
- **R-11** Telling variants are chosen by the count of earlier events of the kind (mod 3), not drawn.
- **R-12** The schema bump is for the new relation key alone (FA-00 4.3); new kinds and appended values are catalogue rows.
- **R-13** A death by age of a figure named by a deed of its life (117, 119, 121, 125, 126, 127) cites the realm's founding (critic F3; amends P5-11b 5.5, which had kept the 117).

## 27. Questions for Paul (answered 2026-12-01)

Paul: "1-8 I agree with the recommendations. 9 I like your suggestion." Questions 1 to 8 are decided as recommended, so the rules of sections 3 to 8 stand as written; question 9 (the lead's) is decided as the lead suggested (section 11). Recorded in `proposals.md`, "Vassalage: Paul's answers to Q-FA-01-1 to 9".

- **Q-FA-01-1. Does a realm that submits keep its land?** As specified it keeps everything but its towns inside its overlord's land; the war's prize is a vassal, not a region. **Recommendation:** yes. Alternative: it also cedes the war's goal, which makes submission a harsher peace and rarer.
- **Q-FA-01-2. Submission without a war.** A much weaker realm with a claim laid against it may bow before any war is declared. **Recommendation:** yes, at about a third of all submissions.
- **Q-FA-01-3. A rebellion that ends in a truce frees the vassal.** **Recommendation:** yes: a vassal that fought its overlord to a standstill is no longer held.
- **Q-FA-01-4. Absorption.** A small vassal held 300 years or more, of the same people or a friendly one, may be taken wholly into its overlord's realm and end; never a race's last realm. **Recommendation:** yes, as a rare happening (2% to 15% of worlds).
- **Q-FA-01-5. A dark deed for vassals.** Should a corrupted vassal's dark deed be able to be a rebellion (a new deed 8)? **Recommendation:** not now; corruption already raises the chance of rebellion and the rebellion says so. Revisit after the critic reads FA-01's worlds.
- **Q-FA-01-6. Vassals and alliances.** A vassal keeps the alliances it had but swears no new ones (kin alliances of elves and faeries excepted). **Recommendation:** yes.
- **Q-FA-01-7. The overlord's protection.** An attacked vassal calls its overlord; an overlord that stays away makes rebellion likelier for a century ("abandoned in its hour of need"). **Recommendation:** yes.
- **Q-FA-01-8. The defiant town.** A vassal that twice refuses its overlord's call without excuse gives up a town to it. **Recommendation:** yes; it is one of the two paths that keep "settlements ceded" alive in the history.
- **Q-FA-01-9 (the lead's). The draft's T16 rule.** The draft added one to a battle's dead until its tolls differed from every earlier battle of the pair. **Suggestion:** drop it; it met the measure without making the battles read differently. T16 stays a reported rate, at most 2 repeated battles per thousand pooled over both samples.

## Revision notes

- r1 (2026-12-01): first text, from FA-00 r2 (3.1, 3.4, 4 to 8, Paul's answers of 2026-12-01), design 5 and 6, P3-06 r24, P5-04 r3, P5-04a r2, P5-11b r1 and its world critic's F1, F2, F3, F5 and F7, and the headers at 0.33.0.
- r2 (2026-12-01): approved by the lead and by Paul. Paul's answers to Q-FA-01-1 to 9 recorded (27); 1 to 8 as recommended, no rule changed. Q-FA-01-9: the draft's T16 rule (adding to a battle's dead until its tolls are unique, the tuning key `history.conflict.toll_unique`) dropped with its amendments, tests, invariant, determinism note and reading; section 11 now says T16 stays a reported rate, bound at most 2 per thousand pooled (17.1, 17.3). Invariants renumbered 1 to 15, readings R-1 to R-13. 17.4: the dead kinds and rulers per realm are settled by the P5 exit check; the census leaves out kinds 4, 12 and 19. 22: `schema.md` work listed, with the P5-11b values missing on kinds 62, 82 and 117.
- r3 (2026-12-03, as built at 0.34.0; text only, no rule invented): status line. **Lead rulings** (`docs/reviews/fa-01-integration-notes.md`): L-V1 (15.2 V3, the first overlapping row in key order), L-V2 (15.2 V12, P5-03 16.4's range message), L-V3 (20.3, `vassalage-forced` cannot absorb), L-V4 and L-V11 (16.1, `vassals:` ids only, printed only for a realm that had vassals; later revised by FA-01a 4.4), L-V5 (10 F7 (b), a candidate not guaranteed a line), L-V6 (20.2, scene cases retired), L-V7 to L-V9 (17.1, VS5 45% pooled, G-B 20% pooled, G-L 620), L-V10 (17.2, `freed_by_fall` to the FA-05 census), L-V12 (5.3 and 16.1, how a rebellion counts), L-V13 to L-V16 (20.3, fixtures, the P5-04 coverage case, the I0 helper, H21 to H23). **Audit** (`docs/reviews/fa-01-vassalage-audit.md`): A3 (19, the waiting ending's conditions are read when it is written) and A4 (1, every factor in [0, 5000]). **Calibration** (`docs/reviews/fa-01-calibration.md`; shipped data wins): 13.2's column "Shipped 0.34.0" (`submit_permille` 550, `call_attack_permille` 750, `call_weary_permille` 900, `call_busy_permille` 100, `call_cold_floor` 500, `rebel_permille` 6, `rebel_abandoned_permille` 3000, `abandoned_years` 150), 13.3's blight bands 220 and 390, 17.1's measured values. Also as built: the reader's check order (15.2), `blights_by_strength` printed always (16.1), V0's check world seed 53 (16.4), the `fa-civs4-1024` hash case not built (21). **Pointers to FA-01a** where it later changed a rule: 2.1 (order), 4.1 (tribute), 4.2 (refusal motive 5, refusals kept), 4.3 (abandonment), 5.1 (rebellion), 6.3 (release), 6.4 (visible realms), 13.2 (values and fields), 14.1 (motive ranges), 14.2 (templates), 15.2 (V9, V14), 16.1 (report v16), 26 R-10.
