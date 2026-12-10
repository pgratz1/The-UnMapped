# FA-02 Faiths

Status: **r3 (2026-12-04), as built.** The stage is implemented, calibrated, audited and validated (generator 0.36.0, schema 17, history report v17); r3 writes in the lead's rulings L-F1 to L-F4 and F-T11, F-T14 to F-T16 (`docs/reviews/fa-02-integration-notes.md`), the engineer's readings F-I1 to F-I14 (`fa-02-impl-notes.md`), the calibrated values (`fa-02-calibration.md`), the measured targets (`fa-02-faiths-validation.md`) and the open items (25). Marked "(r3)" in the text; the delta is listed in the revision notes. r2 (2026-12-03) applied Paul's answers to Q-FA-02-1 to 4. Factions stage, sub-stage 2 (`fa-00-factions-overview.md` 3.1, the FA-02 paragraph; 3.4's FA-02 rows; Paul's answers Q-FA-00-1 and Q-FA-00-2 of 2026-12-01, both as recommended). **Base: FA-01a as built and merged** (`docs/specs/fa-01a-vassalage-followups.md` r2): generator 0.35.0, schema 16, history report format v16, event kinds 1 to 128, 139 streams, browser groups 0 to 10. The pantheon rules are read from `docs/specs/p5-08-pantheon-cults.md` r1a and the code at 0.35.0 (`worldgen/src/history/pantheon.cpp`, `pantheon_cults.cpp`); the as-built revision of P5-08 that FA-00 3.3 owes is being written separately, and section 20 lists what it must carry from here.

This sub-stage gives generator **0.36.0**, schema **17** (a new `relation.kind` key, `hidden_in`; no DDL), history report format **v17**, event kinds **129 to 131** (catalogue rows), streams **140 to 142**. No new subsystem: the rules live in the pantheon subsystem (FA-00 4.1), in a new source file `worldgen/src/history/pantheon_faiths.cpp` beside amended functions of `pantheon_cults.cpp`; the reader checks are in `worldgen/src/history/faith_checks.cpp`. The numbers (kinds 129 to 131, streams 140 to 142, schema 17) are as merged.

(r3) Every value once marked *to calibrate* is now the calibrated shipped value of `game/data/history/pantheon.toml` (10.2, 14.3); the mark is gone from the text. Every number is normative.

Where the overview offered a choice this spec takes the simpler one and says so (marked **simpler**).

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 6 item 4, 7 items 1 to 3). 13.1: the summary pins up to `SUMMARY_FAITH_PINNED` 4 faith events, every 130 then every 131 ascending, after the order pins; stat `faith_summary_pinned`. 2.2: `DivineView::hidden_in` returns a vector by value. 7.1: hidden ending rule 1 fails (`history: pantheon: hidden row in a fallen town with no ruin event`) on a town not standing with `ruin_event` 0. Conversion and suppression read the temper through `temper_or`, falling back to `steady`.

## 0. Items

| # | Item | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | Vocabulary | "religion" for a following held as a realm's faith, "cult" for one present without being a faith, "hidden cult" for one in hiding; keys and codes unchanged (Q-FA-00-1) | 3 | report and viewer only |
| 2 | Spread retune | `cult_spread_permille` 6 back to 20 (kept by calibration); up to `spread_step_max` spreads per cult and step; vassal bonds are spread links | 4 | yes |
| 3 | Faith change | a realm may turn from its faith to another following present in it (kind 130); a vassal leans to its overlord's faith | 5 | yes |
| 4 | Hidden worship in towns | a suppression may drive a following under in up to two of the realm's settlements (kind 129, relation `hidden_in`, Q-FA-00-2) | 6 | yes (schema 17) |
| 5 | Endings of hidden worship; uncovering | a hidden presence ends with its town, its following, or open worship there; rarely a ruler roots it out (kind 131), driving the faithful to a refuge in the wild (site kind 7) and angering their god (Q-FA-02-3) | 7 | yes |
| 6 | Faith corruption | measured; a second relic occasion on kind 130 (P5-11's existing rule, data) | 8 | yes |
| 7 | Grouped spread lines; `[faiths]` | spreads are summary candidates and are grouped when one following spreads into several realms in one step; `[cults]` becomes `[faiths]` | 13 | report |
| 8 | Carried items | FA-00 3.4's FA-02 rows | 9 | some |

# Part 1. Rules

## 1. Terms

- **Following** k: a `faction` row of kind 1 (P5-08 calls it a cult). Its god g(k), its founding realm `civ`(k), its status at E (1 present, 2 hidden, 3 ended).
- **Worship of k in realm c at year y** (read from relation rows, never stored):
  - **religion** when `faith_of`(k, c) is in force at y;
  - **cult** when `cult_in`(k, c) is in force at y and `faith_of`(k, c) is not.
- **Hidden presence** of k in settlement u: a `hidden_in`(k, u) row in force (6). A following with status 2 (at a sanctum, P5-08 6.9) is a **hidden cult**.
- **Following word at year y** (for the report and the viewer, a pure read): `religion` when some realm holds k as its faith at y; else `cult` when k's status at y is 1; `hidden cult` when 2; `ended` when 3; nothing before its founding.
- **Faith** F(c): the following of c's open `faith_of`, 0 none. **Overlord** Ov(c), **vassals** Vas(c): FA-01's `VassalView` (0 / empty with no view set).
- **Hostile**(k, c) (P5-08 6.9's suppression eligibility, unchanged): camp(g(k)) is opposed to the camp of c's race, or F(c) ≠ 0 and camp(g(F(c))) is opposed to camp(g(k)). Opposed means good against evil.
- **Temper** τ(c) = `FigureView::temper(c)` (the effective temper, a corruption's while in force), −1 with no reign; a temper record {steady, warlike, peaceable, grasping, just} is indexed by τ, and τ = −1 uses `steady` for the new factors of this stage (5.2's `temper_convert_permille`, 7.2's `temper_suppress_permille`). (r3, as built, reading F-T1, audit A1) P5-08's own paths, adoption (5.1) and suppression (5.3), keep their as-built factor 1000 for τ = −1; on the shipped data `steady` is 1000 in both records, so the two readings agree there.
- **Moved**(c): c's faith was taken up (107) or changed (130) earlier in this step. Cleared at the start of each pantheon run.
- **Factor chain** (FA-01 1): p = base; for each factor f in the stated order p = min(1000000, p × f div 1000); then p = min(p, cap). int64, `div` floor of non-negative values.
- Draws: D(stream; a, b, k) is the keyed draw at the step's year Y (a quiet step's start); `chance_pm` as P3-05 3.3. L is the step's length in years. Q4 means a quiet step.

## 2. Place in the step and seams

### 2.1 Run order (unchanged)

`EngineConfig::subsystems` stays: peoples, conflict, renaming, monsters, relations, alliances, vassalage, figures, pantheon, artifacts. The pantheon's run in T4 and Q4 becomes (new steps in bold; P5-08 6.12 item 3 and the code at 0.35.0 otherwise):

| # | Step | Rule |
| --- | --- | --- |
| 1 | the log (regard, ended realms) | P5-08 6.2 |
| 2 | realm endings | P5-08 6.10 (a following that ends also closes its hidden rows, 7.1) |
| 3 | temples | P5-08 6.10 |
| 4 | **hidden endings** | 7.1 |
| 5 | fade; flare (Q4) | P5-08 6.2, 6.6 |
| 6 | settled count (E4); foundings | P5-08 6.7 |
| 7 | spreads (amended) | 4 |
| 8 | faith, change, suppression with going under (amended) | 5, 6 |
| 9 | **uncoverings** | 7.2 |

The finish in T6 of the last year (P5-08 6.10, integration E3) runs realm endings, temples and **hidden endings** in that order, with no event and no draw.

**Why in the pantheon** (FA-00 4.1): every row it touches (`cult_in`, `faith_of`, temples, sanctums) is the pantheon's, and the step's other changes are already visible to it, since it runs after every subsystem but artifacts.

**What it sees**: as P5-08 6.12 item 4. Vassal bonds are read live through `VassalView` (FA-01 ran earlier in the step). A following founded in this step takes no part in 4 to 7 until the next step (E4, unchanged). A hidden row opened in this step is not an uncovering candidate (its age is 0, below `uncover_min_years` ≥ 1 when uncovering is on).

### 2.2 Seams

- **`PantheonSubsystem::set_vassals(const VassalView*)`** (new; nullptr: no vassal link, as 0.35.0). `stages/history.cpp` sets `pantheon.set_vassals(&vassalage)`.
- `AllianceView::partners`, `FigureView::temper`, `MonstersSubsystem` site seams: unchanged.
- **`DivineView::Faith`** (P5-11 r4 7.9): `event` is the event that opened the open `faith_of`, now a `cult_adopted` **or a `faith_changed`**; `since` its year. No signature change.
- **`DivineView::hidden_in(std::int64_t settlement) const → std::span<const std::int64_t>`** (new, default empty): the followings with an open hidden row at u, ascending. No reader at this stage outside the pantheon; it is for FA-03 and FA-04 (a chapter or an order's seat beside a hidden cult) and costs nothing to add now. (r3) Lifetime: the span points into `hidden_by_settlement_`, which is cleared and rebuilt at every change of a hidden row (`rebuild_hidden_index`); a caller must not hold it across any pantheon call that may suppress, close or uncover (audit A2, open, 25). The lint rule `history-member-held-reference` covers the span inside its own file.
- **`GodState::acts`** (P5-08 audit A2, 9 item 5): the member `const GodActs* acts` becomes `std::int64_t def = -1` (the index into `defs_`, −1 for the tuning's `creator` record), read through a private `const GodActs& acts_of(const GodState&) const`. No behaviour change.

### 2.3 State (ids only; ordered containers; the lint rules `history-live-iteration`, `history-held-reference`, `history-member-held-reference`, `history-sequential-rng` apply)

Added to `PantheonSubsystem`:

- `hidden_`: `std::map<std::pair<faction, settlement>, std::int64_t>`, the open hidden rows and their opening event (a 129);
- `faith_moved_`: `std::set<civ>` (Moved, 1), cleared at each run;
- `refuges_`: `std::map<site, faction>`, the open refuges (kind 7 sites opened by a 131, 7.2), ascending site id; erased when `end_cult` ends them (7.1);
- (r3, as built) `hidden_by_settlement_`: the index behind `DivineView::hidden_in`, rebuilt from `hidden_` in (k, u) order at each change of a hidden row;
- the event that opened each open `cult_in` row is already kept (`cult_in_`), and the open faith's event and year (`faith_of_`, `faith_since_`); 5.2 reads them for its causes and condition 2. No other member is needed.

Rebuilt by the resume replay as every member is (P3-04 16.3).

## 3. Vocabulary (Q-FA-00-1, decided as recommended)

The world file keeps `faction.kind` 1, the keys `cult_founded`, `cult_spread`, `cult_adopted`, `cult_suppressed`, the relation keys `cult_in` and `faith_of`, and `faction.status`. A following can be a religion in one realm and a cult in another at once, so the words are read by year (1) and only these change:

| Where | Before (v16, 0.35.0) | After |
| --- | --- | --- |
| report block | `[cults]` | `[faiths]` (13.1) |
| report counts | `cults: <n> (present, hidden, ended)` | `faiths: <n> (religions, cults, hidden, ended)` |
| report following line | `in c…; faith of c…` | `religion of c…; cult in c…; hidden in s…` |
| report realm line `faith:` | one entry | unchanged in form; a later faith appends `, then fa…` |
| `[sites]` temple and sanctum lines | `temple of <cult>`, `hidden sanctum of <cult>` | `temple of <following>`, `sanctum of the hidden cult <following>` |
| viewer Gods tab | cults | religions, cults, hidden cults, ended (13.4) |
| templates | unchanged except 106's cause words (11.2) | new kinds 129 to 131 use "faithful", "faith", "hidden" |

The constant `SUMMARY_CULTS_MAX` (6) is renamed `SUMMARY_FAITHS_MAX` (6).

## 4. Spread (amends P5-08 6.8)

**Retune** (proposals "Cult spread", Paul 2026-12-01). The fall of worlds with a suppression from 61 to about 30 in 100 is traced (proposals, trace of 2026-11-30): P5-11's calibration of target FU5 cut `cult_spread_permille` from 20 to 6; cults are founded as often and stopped travelling, so fewer realms hold a hostile following. FA-02 sets **`cult_spread_permille` = 20** (kept by calibration, 14.3) and keeps `cult_return_years` 1500. (r3) The trace is confirmed (14.4).

**Links.** For a realm a, its **link list** Λ(a) is, by ascending civilization id, every c in `AllianceView::partners(a)` (with its opening event, as now) and, when `vassal_faith` = 1 and the vassal view is set, Ov(a) and every member of Vas(a) not already listed, each with the bond's `vassal_submitted` (`VassalView::bond_event` of the vassal of the pair). A civilization that is both a partner and a vassal link carries the partner's event (alliance before trade before vassal).

**Rule** (T4 and Q4), for each following k with status 1, ascending, k ≤ the settled count:

```
S_k = the realms with an open cult_in(k, ·) now, ascending           // snapshot: a realm reached in this step is no source
n = 0
for each civilization a ascending, alive and visible, with no open cult_in(k, a), while n < spread_step_max:
    from = the smallest c in Λ(a) with c in S_k; none: next a (no draw)
    skip if a has a cult_suppressed of k with year y, Y − cult_return_years < y ≤ Y (P5-11 12.2; no draw)
    Q4: skip if quiet_events_left(a) = 0 (no draw)
    affinity, p as P5-08 6.8 (T4: cult_spread_permille × affinity div 1000; Q4: min(1000, that × L))
    if chance_pm(D(hist.pantheon.cult_spread; k, a, 0), p):
        append cult_spread (as P5-08 6.8; causes: k's cult_founded and from's link event when not 0, ascending, distinct)
        open cult_in(k, a); n = n + 1
```

`spread_step_max` (10.2) is int(1, 16), shipped **2**, code default 1 (0.35.0's "at most one spread per cult per step"). Each candidate a is drawn at most once per step, so the keys (k, a) at Y are unique. The vassal link changes no chance (**simpler**: no factor of its own).

## 5. Faith (amends P5-08 6.9)

The pass runs over the pairs (k, c) with an open `cult_in`, in (k, c) order, as now (skip a pair when k is not settled, the row has closed, c is not alive and visible, k's status is not 1, or, in Q4, `quiet_events_left(c)` = 0). For each pair, in this order, at most one of 5.1, 5.2 and 6 succeeds (r3, reading F-T2: the three are tried as 5.1, 5.2, 5.3; a pair whose change was eligible but not drawn may still be put down in the same pass):

### 5.1 Adoption (amended eligibility and one factor)

Eligible: F(c) = 0, not Moved(c), c's capital standing and visible (as built), and one of: R(g(k), c) ≥ `adopt_regard`; `civ`(k) = c; **`vassal_faith` = 1 and k = F(Ov(c))** (the overlord's faith).

```
p = adopt_permille; factors: temper_adopt_permille[τ(c)] (1000 when τ = −1, 1), then overlord_faith_permille when k = F(Ov(c)) and vassal_faith = 1
cap 1000; Q4: min(1000, p × L)
chance_pm(D(hist.pantheon.adopt; k, c, 0), p)
```

On success: as P5-08 6.9 (temple at the capital when it has none, `cult_adopted`, `faith_of` opened, regard); Moved(c) = true; next pair.

### 5.2 Faith change (new, kind 130 `faith_changed`)

Eligible, with F = F(c) and g' = g(F):
1. F ≠ 0, F ≠ k, not Moved(c);
2. Y − (the year `faith_of`(F, c) opened) ≥ `convert_min_years`;
3. c's capital standing and visible;
4. R(g(k), c) ≥ `convert_regard` and R(g(k), c) ≥ R(g', c) + `convert_margin`.

```
p = convert_permille; factors: temper_convert_permille[τ(c)], then overlord_faith_permille when k = F(Ov(c)) and vassal_faith = 1
cap 1000; Q4: min(1000, p × L)
chance_pm(D(hist.pantheon.convert; k, c, 0), p)
```

(r3, reading F-I5) With `convert_permille` 0 nothing is drawn (I0, 15 item 10).

On success, in this order:
1. s = the next site id when the capital has no open temple, else 0; s's name by P5-08 4.4 (`temple_forms` of c's culture, stream `hist.pantheon.site_name`, key s).
2. Append **`faith_changed`** (130): region the capital's region, settlement the capital; participants `civilization` c, `faction` k, `god` g(k), `former` F, `former_god` g', `site` s (0–1); values `overlord` (1 when the overlord factor applied, else 0), `telling` = (c + k) mod 3; causes, ascending and distinct: the event that opened `cult_in`(k, c) (a 105 or 106), the event that opened `faith_of`(F, c) (a 107 or 130), and, when `overlord` = 1, the bond's 121.
3. Close `faith_of`(F, c) with it; open `faith_of`(k, c) with it. `cult_in`(F, c) stays open: the former faith is now a cult in c, and may later be put down when it is hostile (6). (r3, lead ruling L-F1) The 130 becomes the latest cult event in c of **both** k and F (the event a later suppression cites, P5-08 6.9 item 3, whose list of causes thereby gains the 130): a later `cult_suppressed` of the former faith in c cites the 130, so the chronicle reads "forsook, then put down".
4. When s ≠ 0: `open_site` kind 6 at the capital (`founder_civ` c, origin Y and the event), a temple of k.
5. Regard, each by P5-08 6.2's `add` with this event, in this order: g(k) +`faith_points`; every god of the camp opposed to g(k)'s, ascending id, −`rival_faith_points`; c's creator when its camp differs from g(k)'s and it was not in that list, −`rival_faith_points`; then g' −`forsake_points` (a forsaken god may turn its wrath on the realm, through P5-08 6.3 with this event among its causes). (r3, reading F-I2) Each add is made as listed, an add of 0 points included.
6. Moved(c) = true; next pair.

A realm changes its faith at most once a step and holds a new faith at least `convert_min_years` before it may change again (condition 2). Changing back to a former faith is allowed when the conditions hold (**simpler**: no memory of former faiths).

**Artifacts** (8): the faith exposure of P5-11 6.13 reads F(c), so a change lifts an exposure by the old faith and may begin one by the new.

**Figures**: kind 130 with role `civilization` joins P5-06 6.4 rule 3's deed list (the ruler is named, as for 107 and 108).

### 5.3 Suppression

Eligibility, chance and stream as P5-08 6.9 (hostile(k, c), k ≠ F(c) read after 5.1 and 5.2, `suppress_permille` × `temper_suppress_permille`[τ], Q4 × L). Its body (P5-08 6.9 items 1 to 3, the function `suppress`, also used by the dark deed 5 of P5-11b) gains section 6's going under, after the sanctum decision.

## 6. Going under: hidden presence (Q-FA-00-2, decided as recommended)

**Where it comes from.** Design 9: "Cults are hidden worship of a god the realm forbids." A realm forbids a following when it puts it down; a realm whose faith is opposed to a following's god puts it down through the existing hostility rule. So every hidden presence is opened by a suppression (**simpler**: no second source; reading F-R3).

**Rule.** At the end of `suppress(k, c)` (both the chance path and P5-11b's deed path), after the `cult_suppressed` e and after the status decision (sanctum, or the end of k):

```
skip when k has status 3 (it ended with e) or hidden_towns_max = 0
if not chance_pm(D(hist.pantheon.go_under; k, c, 0), hidden_permille): done
T = c's standing, visible settlements without an open hidden_in(k, ·), in this order:
      first those whose temple of k ended with e (ascending temple site id),
      then the rest by (population descending, id ascending)
for each u in T, at most hidden_towns_max:
    Q4: stop when quiet_events_left(c) = 0
    append cult_hidden (129): region u's region, settlement u; participants faction k, god g(k),
        civilization c, settlement u; value telling = (k + u) mod 3; cause e
    open hidden_in(k, u) with it
```

(r3, lead ruling on F-T16, as built) T is read at the suppression: c's standing settlements at e, so a town sacked later in the same year may still have been taken. (r3, reading F-I5) `hidden_permille` 0 with `hidden_towns_max` above 0 still draws stream 140 (keyed draws are stateless, so no other draw moves).

A following driven into its sanctum (status 2) keeps its town presences elsewhere and gains these. A following that ends with e gains none, and its earlier rows close with it (7.1): a following never lives on in towns alone (**simpler**; reading F-R4, Q-FA-02-2).

`hidden_in`: a = the faction (type 7), b = the settlement (type 4); opened by a `cult_hidden`; closed by 7.1 or 7.2. At most one row per (k, u) in force.

## 7. Hidden presence: endings and uncovering

### 7.1 Hidden endings (T4 and Q4 step 4; T6 finish)

For each open row (k, u), ascending (k, u), the first that applies:

1. **The town fell**: u is not standing: close with u's `ruin_event`.
2. **Open worship**: o = u's owner has an open `cult_in`(k, o): close with the larger of u's `owner_event` and the event that opened `cult_in`(k, o). (The faithful came into the open; this also keeps a hidden presence out of any realm whose faith is k, since a faith needs `cult_in`.)

An ending event older than the row's opening event waits, as P5-08 6.10's temples do. (r3, reading F-T5) "The first that applies" is strict: when rule 1 applies but its event waits, rule 2 is not tried in that step. (r3, audit A3) Rule 1 takes u's `ruin_event`; a settlement not standing with `ruin_event` 0 (status `faded`) would never close its row. Since P5-06 every ruin stays and nothing sets `faded`, so this cannot occur in a current world (open, 25). **The following ended**: `end_cult` (P5-08 6.10, 6.9) closes every open row of k with k's ending event, ascending u, then (r2) ends every open refuge of k (7.2) by `end_site_seam` with code 7 (abandoned) and k's ending event, ascending site id, then ends k's temples as before. (r3, reading F-I12) `MonstersSubsystem::end_site_seam` accepts an open kind 7 site for this; only `end_cult` calls it so. No event is written by any of these.

(r3, lead ruling L-F3) **Dates.** The row's `until` is the year of the bookkeeping of the step that closes it (P3-04 10, `close_relation`), not its closing event's year: in a quiet or long step it may be a year or more after the cession, capture or ending that closed it. A reader that asks whether a closed row was in force reads it as ended from its closing event's year (by event ids). (r3, lead ruling on F-T14) In the same way, a realm ended after the pantheon's run is read by the next step's log (P5-08 6.10), so the followings it ends, and their rows closed by the faction's ending event, carry an `until` a step after the faction's `ended_year`; 0.35.0's `cult_in` and `faith_of` rows already behave so. (r3, lead ruling on F-T15) Because the hidden endings run at step 4 and spreads at step 7 (2.1), a spread into a town's owner leaves the row in force beside the new open `cult_in` for the rest of that step; the next step's rule 2 closes it with that spread.

A realm's end does not close a row: the town keeps its hidden faithful under its next owner (they close only by 1, 2, the following's end or 7.2).

### 7.2 Uncovering (T4 and Q4 step 9; rare; kind 131 `cult_uncovered`)

For each open row (k, u), ascending (k, u), with o = u's owner:

```
skip unless o is alive and visible, u standing and visible, hostile(k, o), and Y − since ≥ uncover_min_years
Q4: skip when quiet_events_left(o) = 0 (no draw)
p = uncover_permille; factor temper_suppress_permille[τ(o)]; cap 1000; Q4: min(1000, p × L)
if chance_pm(D(hist.pantheon.uncover; k, u, 0), p):
    r = u's region
    j = the smallest id of an open kind 7 site of k in r (k's sanctum of P5-08 6.9, or a refuge of k), 0 none
    if j ≠ 0:                                  refuge = 2, s = j
    else if cell = sites.height_cell(ctx, r):  refuge = 1, s = next_site_id()   // P5-08's sanctum cell rule, region r only; no draw
              name = place_name(o's culture, sanctum_forms, hist.pantheon.site_name, key s, god g(k))   // as a sanctum
    else:                                      refuge = 0, s = 0
    append cult_uncovered (131): region r, settlement u; participants faction k, god g(k),
        civilization o, settlement u, site s (only when s ≠ 0); values telling = (u + o) mod 3, refuge;
        cause the row's cult_hidden
    close hidden_in(k, u) with it
    if refuge = 1: open_site kind 7 at cell, region r, settlement 0, name, founder_civ o, origin Y and the 131;
        refuges_[s] = k
    add(g(k), o, −suppress_points, the 131, Y)                 // P5-08 6.2, the same call and points as a suppression
```

**What it means** (Q-FA-02-3, Paul 2026-12-03: "maybe they become enemies of the town/realm living in hiding in the wilderness"). The faithful are driven out of the town (the row closes). They hide in the wild of that town's region: at a new **refuge** (refuge 1), with their brethren at the following's sanctum or an earlier refuge in that region (refuge 2), or, when the region has no free wild cell, they scatter (refuge 0). Their god's regard for the realm falls by `suppress_points`, so its wrath may follow through P5-08 6.3 with the 131 among its causes. No relation row, no war, no figure, no new stream or tuning field: the cell is `MonstersSubsystem::height_cell(ctx, r)` exactly as `suppress` places a sanctum (the two-argument form, the region's free height cell, no draw), and the name is the one keyed draw of stream 112 per new site, as for every shrine, temple and sanctum.

(r3, as built) **Details.** The temper factor takes `steady` for τ = −1 (1). With `uncover_permille` 0 nothing is drawn (reading F-I5). The following's sanctum counts as a site to join only while the following has status 2 and the sanctum is open in r; refuges are looked up in `refuges_` by ascending site id; region and openness are read through `MonstersSubsystem::site_brief` (reading F-I11). The height cell is the same call as the sanctum's (P5-06's `height_cell` with no avoid list and radius 0), so a refuge may stand on a cell next to the sanctum.

**A refuge** is a site of kind 7 (no new site kind) whose `origin_event` is a 131; a sanctum is a kind 7 site whose `origin_event` is a 108 (P5-08 6.9). A refuge:
- never changes `faction.status`. Status 2 keeps P5-08 9's meaning exactly: a 108 with `hidden` 1 sent the following to its one sanctum. A following of status 1 with refuges is present (it still holds an open `cult_in`); one of status 2 stays hidden at its sanctum and may gain refuges.
- keeps nothing alive. When a following's last `cult_in` closes, P5-08 6.9 decides as before (sanctum or end; a refuge is not a place to hide in that rule), and its realms falling ends it as before (P5-08 6.10); either way `end_cult` ends its refuges (7.1). With Q-FA-02-2's rule that town presence alone keeps nothing alive, a following lives on only through an open `cult_in` or a sanctum.
- is never a source of spread, adoption, suppression, going under or uncovering, and holds no `hidden_in` row. It ends only with its following (code 7, the following's ending event); a status-2 following never ends, so its refuges stand to E.

At most one draw per row and step.

## 8. Faith corruption (FA-00 6: at least 4 of 200 worlds)

**The measure.** A ruler corrupted through a faith is a kind 117 `artifact_corrupted` whose causes hold the event that opened the corrupted realm's faith, a 107 or (new) a 130 (P5-11 6.13, as amended in 2.2). Stat `rulers_corrupted_by_faith` is redefined so (13.1). At 0.33.0: 2 worlds of 200.

**Why it is rare.** It needs an evil god's following held as a faith and an evil relic enshrined at an open temple of that following. The relic comes from P5-11's occasion row 14 (`cult_adopted.civilization`, `god_camp` evil, chance 500, enshrined at the adoption's new temple). Evil followings rarely travelled at `cult_spread_permille` 6, and no realm could take one up after it already held a faith.

**What this stage changes.**
1. More spread (4) and the vassal's lean to its overlord's faith (5.1) put evil followings in more realms that can adopt them.
2. Faith change (5.2) lets a realm with a faith turn to an evil following present in it; it is then exposed to any evil relic already enshrined at that following's temples (6.13's faith reading, unchanged).
3. **Occasion row 15** (data, `history.artifacts` occasions, appended after row 14, so earlier rows' order and draws are unchanged): `faith_changed.civilization`, chance **500** (kept by calibration), bearer `site`, classes 0 / 0 / 0 / 1000 / 0 (relic), `god_camp` evil. Kind 130's god participant is `god` (the new faith's), so P5-11 6.4 makes the artifact god-given with no code; its first holding is P5-11 6.5's relic rule (enshrined at the 130's `site` when it names an open temple, else kept by c). The cause words of `artifact_made` gain `faith_changed=a faith embraced` (r3, reading F-I4: in the first `{@causes:...}` list, "In answer to a faith embraced, ..."; the trailing list, `cult_adopted=to bind it to the new faith`, is unchanged).

(r3) Measured: FX4 holds, 7 of 200 default worlds (1 and 6), every one through a **107**; no generated world of 200 has a ruler corrupted through a 130, so that path is covered by fixtures only (25).

# Part 2. Carried items (FA-00 3.4)

## 9. Carried items

| # | Item (source) | Handling |
| --- | --- | --- |
| 1 | Cult suppressions 34 and 46 worlds against 55 to 75 (proposals "Cult spread"; P5-11b) | Traced (4); retuned (4, 14.3); target CU4 (14.1) |
| 2 | The cult-spread retune; grouped spread lines | 4; 13.1 items 3 and 6 |
| 3 | A ruler corrupted through a faith to the 2% floor (proposals "Rarity targets") | 8; target FX4; census item `faith_corruption` (14.2) |
| 4 | No cross-compiler hash case holds a deed from a faith corruption (P5-11b) | New `world-hashes.sh` case `fa-faith-corruption-1024` (18) |
| 5 | `GodState::acts` points into the subsystem (P5-08 audit A2) | 2.2: an index, no behaviour change; test 17.2 item 11 |
| 6 | Champions barely 5% of acts with every `favour.champion` at its cap; `meddling` sent monsters alive 20.7%; no hidden cult at 512 in 20 worlds (P5-08) | Reported, not tuned: the faith rules do not touch champions or sent monsters (FA-00 3.4: "tuned only if the faith rules touch them"). Validation reports PN5, PN6 and, at 512 seeds 0 to 19, worlds with a hidden cult at a sanctum and worlds with a hidden presence in a town at E (the second is new and should close the gap; no target) |
| 7 | `p5_07_h19_fixture.py` cannot run: `p3_data_reference` refuses `cult_forms` (P5-08) | The test writer teaches `p3_data_reference.py` the culture fields of P5-08 (`cult_forms`, `temple_forms`, `sanctum_forms`, `sacred_forms`, `profane_forms`) and later stages, so the H19 script runs again; no golden moves (17.4) |
| 8 | P5 exit-check misses whose subject is the pantheon: evil gods intervene in 89% of default worlds against 90%, absent from 3 of 50 `meddling` worlds (`docs/reviews/p5-exit-check.md`) | Measured as guard PN3 (14.1). Not tuned here: acts are not faith rules, and the act rates feed every P5 guard. `forsake_points` (5.2) adds wrath toward realms that forsake a god and may lift it; a remaining miss goes to FA-05 |

# Part 3. Data and catalogue

## 10. Streams and tuning

### 10.1 Streams (appended to `core/streams.hpp` after the 139th, in this order; 142 in all)

| # | Stream | Key (a, b, k) | Year | Drawn |
| --- | --- | --- | --- | --- |
| 140 | `hist.pantheon.go_under` | (k, c, 0) | Y | once per suppression of k in c whose following did not end (6) |
| 141 | `hist.pantheon.convert` | (k, c, 0) | Y | once per eligible pair per step (5.2) |
| 142 | `hist.pantheon.uncover` | (k, u, 0) | Y | once per eligible hidden row per step (7.2) |

A suppression of (k, c) happens at most once in a year (it closes `cult_in`(k, c), and `cult_return_years` bars its return), so 140's keys are unique per year. Streams 116 `adopt` and 115 `cult_spread` keep their keys. Stream 112 `hist.pantheon.site_name` (key: the site id, unique) also names each refuge (7.2, r2); no stream is added for it.

### 10.2 `history.pantheon` (appended fields, in this order, after `cult_return_years`; each **optional**, absent = its code default, so the fixture roots of earlier stages load unchanged, as FA-01a's fields)

| Field | Type | Shipped (r3: calibrated) | Code default | Rule |
| --- | --- | --- | --- | --- |
| `spread_step_max` | int(1, 16) | 2 | 1 | 4 |
| `vassal_faith` | int(0, 1) | 1 | 0 | 4, 5.1, 5.2 |
| `overlord_faith_permille` | int(0, 4000) | **4000** (the cap; r2: 2000) | 1000 | 5.1, 5.2 |
| `convert_permille` | int(0, 1000) | **12** (r2: 8) | 0 | 5.2 (0: no change of faith) |
| `convert_regard` | int(0, 100000) | 100 | 0 | 5.2 |
| `convert_margin` | int(0, 100000) | 50 | 0 | 5.2 |
| `convert_min_years` | int(0, 10000) | 200 | 0 | 5.2 |
| `temper_convert_permille` | record {steady, warlike, peaceable, grasping, just} int(0, 4000) | 600, 1000, 1000, 1300, 800 | all 1000 | 5.2 |
| `forsake_points` | int(0, 100000) | 80 | 0 | 5.2 |
| `hidden_permille` | int(0, 1000) | 500 | 0 | 6 (0: no hidden presence) |
| `hidden_towns_max` | int(0, 8) | 2 | 0 | 6 |
| `uncover_permille` | int(0, 1000) | **1** (r2: 3) | 0 | 7.2 (0: none) |
| `uncover_min_years` | int(1, 10000) | **500** (r2: 50) | 50 | 7.2 |

**Changed shipped value**: `cult_spread_permille` 6 → **20** (4). (r3) Unchanged by calibration and shipped as listed: `cult_spread_permille` 20, `spread_step_max` 2, `vassal_faith` 1, `convert_regard` 100, `convert_margin` 50, `convert_min_years` 200, `temper_convert_permille`, `forsake_points` 80, `hidden_permille` 500, `hidden_towns_max` 2, `adopt_permille` 15, `cult_return_years` 1500. The test data roots `worldgen/tests/data/geo/` and `geo-small/` mirror the shipped `pantheon.toml`, `artifacts.toml` and `report.toml` (reading F-I10).

**Data check** `pantheon_hidden`: `hidden_permille <p> needs hidden_towns_max above 0` (when p > 0 and the max is 0).

**Fixture tuning `faiths-small`** (in memory, as P5-08's `pantheon-small`): `pantheon-small` with `spread_step_max` 3, `convert_permille` 300, `convert_min_years` 20, `convert_regard` 30, `convert_margin` 0, `hidden_permille` 1000, `uncover_permille` 200, `uncover_min_years` 10, so that each new path occurs in a 512 world. (r3, reading F-T10) **`faiths-forced`**: `faiths-small` with `convert_permille`, `hidden_permille` and `uncover_permille` 1000, `convert_regard` and `convert_margin` 0, `convert_min_years` and `uncover_min_years` 1, `suppress_permille` 600. **`zero`** (I0, 15 item 10): shipped values with every new field at its code default and `cult_spread_permille` 6.

`--divine-activity` does not scale the faith rules (as P5-08's cult rules); `--event-intensity` neither. No new world-creation setting (FA-00 4.6).

### 10.3 Other data

`history.artifacts` occasion row 15 and the `artifact_made` cause words (8). `history.report`: the templates of 11.2, the cause words of 106, the summary flags of 106, 130 and 131.

## 11. Event kinds and templates

### 11.1 Catalogue (appended after 128; caused 1 for every kind; charged civilization = first civilization role)

| id | key | region | settlement | roles (seq: role, type, min–max) | values (seq: key, range) |
| --- | --- | --- | --- | --- | --- |
| 129 | `cult_hidden` | 1 | 1 | 1 `faction` faction 1–1; 2 `god` god 1–1; 3 `civilization` civ 1–1; 4 `settlement` settlement 1–1 | 1 `telling` 0–2 |
| 130 | `faith_changed` | 1 | 1 | 1 `civilization` civ 1–1; 2 `faction` faction 1–1; 3 `god` god 1–1; 4 `former` faction 1–1; 5 `former_god` god 1–1; 6 `site` site 0–1 | 1 `overlord` 0–1; 2 `telling` 0–2 |
| 131 | `cult_uncovered` | 1 | 1 | 1 `faction` faction 1–1; 2 `god` god 1–1; 3 `civilization` civ 1–1; 4 `settlement` settlement 1–1; 5 `site` site 0–1 (r2) | 1 `telling` 0–2; 2 `refuge` 0–2 (r2: 0 scattered, 1 a new refuge, 2 joined a kind 7 site of the following) |

No value is appended to an existing kind. **Browser** (amends P4-05 4.4; no new group, `ALL_GROUPS` unchanged): 129 to 131 in `gods` (9). `event_symbol` plain.

### 11.2 Templates and salience (data, `history.report`; words are taste, the structure is not)

| Kind | Sal. | Summary? | Template |
| --- | --- | --- | --- |
| 106 `cult_spread` (changed) | 25 | **yes** (was no) | `{faction} spread from {from} into {civilization}{@causes:trade_opened=the roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty\| along \|}.` |
| 129 | 20 | no | `{telling?Driven from the temples of\|Put down by\|Outlawed by} {civilization}, the faithful of {faction} {telling?went into hiding in\|kept their rites in secret in\|gathered in hidden rooms of} {settlement}.` |
| 130 | 50 | yes | `{civilization}{civilization:under} {telling?turned from\|forsook\|put aside} {former} and took {faction} as the faith of the realm{overlord?, as its overlord had\|}.` |
| 131 | 40 | yes | `{civilization}{civilization:under} {telling?uncovered\|rooted out\|broke} the hidden faithful of {faction} in {settlement} and drove them out{refuge?; they scattered into the wild\|; they fled into the wild and made a hidden camp there\|; they fled to their brethren hidden in the wild}.` (r2) |

The three-word form gives w0, w1, w2 for 0, 1, other; the two-word form `{v?A|B}` gives A for 1 and B otherwise (P3-04 8.4, 8.5). **Companions** (P3-07 24.2): 129 is a companion of the `cult_suppressed` it cites and never a summary candidate alone. **Cause words** (P5-08 8.2's list for the acts' `{@causes:…}`) gain `faith_changed=a faith forsaken`, so a wrathful act caused by 5.2's `forsake_points` reads "Angered by a faith forsaken, …"; (r2) they also gain `cult_uncovered=its faithful driven out`, for a wrathful act caused by 7.2's regard fall. The 131 template names no site (as 108's names no sanctum); the refuge is named in `[sites]` and `[faiths]` (13.1).

Samples (illustrative names): `The Children of Saene spread from the Kingdom of Harl into the Hold of Durn and the House of Glaefaenn along the bonds of alliance.` (grouped, 13.1 item 6) · `Put down by the Horde of Krog, the faithful of the Children of Saene kept their rites in secret in Gubmire and Snaggle.` (grouped) · `The Hold of Durn under Balin II forsook the Hammer of Thrain and took the Children of Saene as the faith of the realm, as its overlord had.` · `The Kingdom of Harl under Aldred rooted out the hidden faithful of the Teeth of Murn in Dunmere and drove them out; they fled into the wild and made a hidden camp there.`

## 12. Schema 17 and reader checks

### 12.1 Schema 17 (hard rule 7)

`relation.kind` gains the key **`hidden_in`** (a = a faction, type 7; b = a settlement, type 4; asymmetric; opened by `cult_hidden`; closed by `cult_uncovered`, the settlement's ruin event, the event that made worship open there (7.1 rule 2), or the faction's ending event). `faith_of` may now be opened and closed by `faith_changed` (no key change). (r2) A `site` of kind 7 may also be opened by a `cult_uncovered` (a refuge, 7.2) and such a site may end with the existing code 7; a kind 7 opened by a `cult_suppressed` still never ends. No DDL statement changes; no table or column is added; no code list of a coded column changes. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` become **17**; readers refuse version 16 worlds (`world schema version 16, this build reads 17`). The empty world keeps its page count; its bytes change (the version), so `p0-worlds.txt` is re-recorded.

`docs/specs/schema.md`: the version line; section 5's row "16 → 17 with generator 0.36.0 (FA-02): relation kind `hidden_in`; `faith_of` also opened and closed by `faith_changed`; site kind 7 also opened by `cult_uncovered` and then ending 0 or 7; event kinds 129 to 131; no DDL change; readers refuse 16. Proposals 'Schema 17: hidden worship (FA-02)'"; section 6's rows of 129 to 131. Proposals entry text: the paragraph above.

### 12.2 Checks (one function `faith_tables_problem` in `worldgen/src/history/faith_checks.cpp`, called by both readers, `HistoryView::load` and the digest's `read_history_tables`, after `vassal_tables_problem`, so both give the same first error; forms as FA-01 15.2; the first failing row in id or key order)

| # | Check | Reason text |
| --- | --- | --- |
| F1 | a `hidden_in` row has a_type 7 (a faction row) and b_type 4 (a settlement); its `since_event` is a 129 of year `since` naming a as `faction` and b as `settlement` | `hidden_in since_event <e> is not a cult_hidden of the pair` |
| F2 | no two `hidden_in` rows of one (faction, settlement) in force in one year | `hidden_in rows overlap for fa<k> in s<u> in <year>` |
| F3 | every 129 opens exactly one `hidden_in` row and cites exactly one event, a `cult_suppressed` of the same year naming the same faction and civilization | `cult_hidden and its cause disagree` |
| F4 | a closed `hidden_in` row whose `until_event` is a 131 is named by it (faction and settlement); every 131 closes exactly one row and cites that row's 129 | `cult_uncovered does not close its hiding` |
| F5 (r3, L-F4) | for a faction with status 3: a `hidden_in` row of it open at E fails; a closed row fails only when its `until` > the faction's `ended_year` **and** its `until_event` is not the faction's `ending_event` (a row closed by the ending event may carry a later `until`, the ending having been read by the next step's log, 7.1) | `hidden_in of an ended faction fa<k>` |
| F6 | `faith_of`'s `since_event` is a 107 or a 130 naming the faction (as `faction`) and the civilization; a closed row's `until_event` is a 130 naming the civilization with the faction as `former`, the civilization's ending event, or the faction's `ending_event` (amends P5-08 9) | `faith_of since_event <e> or until_event <e> does not fit` |
| F7 | every 130: `former` ≠ `faction`; a `faith_of`(former, civ) row closes with it and a `faith_of`(faction, civ) row opens with it; it cites the event that opened `cult_in`(faction, civ) and the event that opened `faith_of`(former, civ); with `overlord` 1 it also cites a 121 naming the civilization as `vassal` | `faith_changed and its rows disagree` |
| F8 | a 117 caused by a faith exposure (P5-11 6.13's cause triple) cites a 107 or a 130 that opened the realm's faith in force at the 117 (amends P5-11's check of 6.13) | as P5-11's text |
| F9 (r2) | every 131: `refuge` 0 exactly when it has no `site`; with `refuge` 1 its site is of kind 7, `origin_event` this 131, region the 131's region, `settlement` 0, `founder_civ` the 131's civilization; with `refuge` 2 its site is a kind 7 open at the 131's year (r3: `origin_year` at most that year and no `ended_year` or one above it), in the 131's region, whose `origin_event` (a 108 or a 131, older than this 131) names the same faction | `cult_uncovered e<id> and its refuge disagree` |
| F10 (r2) | a kind 7 site whose `origin_event` is a 131: ending 0 while the faction's status is 1 or 2; ending 7 with `ending_event` the faction's `ending_event` (and its year) when the status is 3 | `refuge si<id> does not end with its faction` |

(r3, as built, readings F-I6, F-I7, F-I13) Order inside `faith_tables_problem`: the value ranges of kinds 129 to 131 first (as `vassal_tables_problem` does for its kinds), then F1, F2, F5, F6 over the relation rows in key order, then F10 over the site rows in id order, then F3, F4, F7, F8, F9 over the events in id order; the first failure is the error. F4's row part reports with the relation row's prefix, its event part with the event's (same reason text). F8 identifies a 117 by faith exposure as one that cites a 107 or a 130, and requires the `faith_of` row opened by that event to be in force at the 117's year (since <= Y < until). F9 reports with the event prefix.

Ranges of the new values are checked by the generic value check (P5-03 16.4). P5-08 9's faction checks are unchanged. (r3, lead ruling on F-T11) P5-08 9's kind 6 check is amended too: a temple may be opened by a 130 (5.2 item 4); the shared site check accepts any event that names the temple as `site`, which in a generated world is a 105, 107 or 130. (r2) P5-08 9's site check is amended: a kind 7's `origin_event` is a `cult_suppressed` naming it as `sanctum` **or a `cult_uncovered` naming it as `site` with `refuge` 1**; a kind 7 has `ending` 0, or 7 when its origin is a 131 (`ending <k> is not … for a sanctum` unchanged in form). The status-2 check (`faction <k> hidden without a sanctum`) reads the 108 as before.

# Part 4. Report and viewers

## 13. Report v17, timeline, browser, viewer (amends P3-07, new section for v17; P4-01, P4-05)

### 13.1 History report

1. Header **`# worldgen history v17`** at both levels; the growth rule holds.
2. **`[faiths]`** replaces `[cults]` in the same place (after `[pantheon]`):
   ```
   [faiths]
   faiths: <n> (religions <r>, cults <c>, hidden <h>, ended <e>); realms with a faith at E <f>; hidden in <t> settlements at E; faiths changed <x>; uncovered <u>
     fa<id> <name>, of g<id> <name>: <word>; founded <year> e<id> by f<id> <name> at si<id> <temple> in s<id> <name>[; religion of c<id> <name> since <year>[, …]][; cult in c<id> <name>[, …]][; hidden in s<id> <name> since <year>[, …]][; refuge at si<id> <name> since <year>[, …]][; spread <m>[: c<id> <name> <year>[, …][ and <j> more]]]; <end part>
   ```
   (r2) "refuge at" lists the following's refuges (kind 7 sites opened by a 131) open at E, ascending site id, with their origin year (r3, reading F-I14: `si<id> <name> since <origin year>`, the site's tagged name, as the temple and sanctum parts); for an ended following those open in its ending year before the ending event. The sanctum stays in the end part as before.
   (r3, reading F-I8, as built) "cult in" lists the `cult_in` rows open at E, or closed by the following's ending event, of realms not in the "religion of" list, in (since, civilization) order; "hidden in" lists the `hidden_in` rows by the same rule, ascending settlement. `realms with a faith at E` and `hidden in <t> settlements at E` count rows with no `until`.
   `<word>` is the following word at E (1); r + c = the followings with status 1, h status 2, e status 3. "religion of" lists the realms with `faith_of` in force at E; "cult in" the realms with `cult_in` and no `faith_of` of it at E; "hidden in" the open `hidden_in` rows at E (settlement, `since`), ascending settlement id; for an ended following the three lists are those in force in its ending year before the ending event, as 0.35.0's "in" list. "spread <m>" counts its 106 events, then lists each target realm with the event's year, in event order: at full every one, at summary at most 4 then ` and <j> more`; the part is left out when m = 0. End part as P5-08 10 item 3 (`present`, `hidden at si<id> <name> since <year> e<id>`, `ended <year> e<id> suppressed|its realms fell`). x counts 130 events, u 131 events, t the open `hidden_in` rows at E, f the realms with a `faith_of` in force at E. All entity references are segments (block lines, P4-05). **Full**: every following in id order. **Summary**: by word (religion, cult, hidden cult, ended), then id; at most `SUMMARY_FAITHS_MAX` (6), then `  and <n> more`. `faiths: none` when the table is empty.
3. **`[civilizations]`** `faith:` line: `  faith: fa<id> <name> since <year> e<id>` as before for a realm with one faith row; each later row appends `, then fa<id> <name> since <year> e<id>`, in `since` order (tagged segments).
4. **`[sites]`** (r3, lead ruling L-F2): the kind phrase stands mid-line, where v16's kind word stood, and names its entities as `<name> (<tag>)` as the rest of the block does; v16's `, of fa<k> <name>` part is dropped (reading F-I3). A temple's phrase is `temple of <following> (fa<k>)`, a sanctum's `sanctum of the hidden cult <following> (fa<k>)`, (r2) a refuge's `refuge of the faithful of <following> (fa<k>), driven from <settlement> (s<id>)` (the 131's settlement), each followed by the line's usual ` in rg... at x y, since ...` part; for example `si82 <name>: refuge of the faithful of <name> (fa17), driven from <name> (s9) in rg... at x y, since ...`. An ended refuge has the existing ending word `abandoned`.
5. **Chronicle**: the templates of 11.2. **Summary candidates**: 106, 130 and 131 (11.2); 129 is the companion of its 108 (a summary 108 brings its 129s). The summary budget B and its threshold rule are unchanged (P5-02 12.9), so the event count stays within B.
6. **Grouped lines** (amends P5-04a 12.4's grouping, which today covers kinds `settlement_mixed`, `standing_changed` and P5-11a's 112, 114, 115): consecutive listed events of kind 106 of one year whose sentences are equal with the `civilization` role's text replaced by the marker, and of kind 129 of one year equal with the `settlement` role's text replaced, form one line, with the names joined `A, B and C` (`A and B` for two) and the event references `e<id>, e<id>`. A following's spreads of one step are appended consecutively (4), so they group when their source and link kind agree; so do one suppression's 129 lines.
7. **Milestones** (P3-07 24.5 `own`): 130 with the realm as `civilization`; 131 likewise.
8. **`[stats]`** (full; appended after `vassal_summary_pinned`, in this order): `faiths_changed` (130), `faiths_changed_overlord` (130 with `overlord` 1), `faiths_adopted_overlord` (107 whose civilization had at its year an overlord whose faith in force was the faction), `spreads_by_vassal_link` (106 citing a 121), `spreads_max_per_faith` (the most 106 of one faction), `cults_gone_under` (129), `suppressions_gone_under` (108 cited by a 129), `cults_uncovered` (131), `hidden_presences_at_end` (open `hidden_in` rows at E), `religions_at_end` (followings with a `faith_of` in force at E), `realms_with_faith_at_end`, then (r2) `uncovered_refuges` (131 with `refuge` 1), `uncovered_joined` (131 with `refuge` 2), `uncovered_scattered` (131 with `refuge` 0), `refuges_at_end` (kind 7 sites opened by a 131 and open at E). **Redefined**: `rulers_corrupted_by_faith` counts 117 citing a 107 or a 130 (8). The P5-08 stats `cults_*` keep their keys and meanings. The new stats print at full always, zero when the catalogue lacks the kinds (as FA-01a 4.5).
9. **Length**: the default summary median at most **740** lines on each sample (FA-01a: 683, 694; spreads become candidates inside the same budget and `[faiths]` gains at most 6 spread parts on existing lines). FA-00's 800 stays the hard ceiling.

### 13.2 Timeline (amends P4-01)

From the `relation` rows it holds (in force at Y: since ≤ Y < until, P3-04 10):

```cpp
std::vector<std::int64_t> hidden_at(std::int64_t settlement, std::int64_t year) const;       // followings, ascending
std::vector<std::int64_t> hidden_places_at(std::int64_t faction, std::int64_t year) const;  // settlements, ascending
std::int64_t worship_at(std::int64_t faction, std::int64_t civ, std::int64_t year) const;   // 0 none, 1 cult, 2 religion
std::int64_t following_word_at(std::int64_t faction, std::int64_t year) const;              // 0 none, 1 religion, 2 cult, 3 hidden cult, 4 ended
```

Library (r3, as built: `worldgen/history/timeline.hpp`, namespace `worldgen::history`): `std::string_view following_word(std::int64_t code)` → `""`, `religion`, `cult`, `hidden cult`, `ended`. `faith_at` is unchanged and sees changes of faith. Dumps D(Y) gain `hidden <k> <u> <since>` per row in force, ascending (k, u). (r2) Refuges are sites: `sites_existing` and `site_at` show them with no change (an ended refuge as an ended temple); a refuge is told from a sanctum by its `origin_event`'s kind (131 against 108). No new timeline read.

### 13.3 Browser (amends P4-05)

Kind groups as 11.1. `block` for a faction returns its `[faiths]` line (r3, reading F-I9: `cult_block` keeps its name and signature and returns the full-level line, every spread listed); `civilization_block`'s `faith:` line as 13.1 item 3. "Filter by faith" (FA-00 8) is the existing participant filter on a selected faction; `EventFilter` gains no field. `search` finds followings by name as before.

### 13.4 Viewer (viewer engineer)

- **Gods tab**: the followings in four sections at the shown year, `Religions`, `Cults`, `Hidden cults`, `Ended` (`following_word_at`), each entry with its god; a religion lists the realms that hold it, a following with hidden presence lists its towns, and (r2) one with refuges lists them.
- **Settlement hover**: `, hidden cult: <name>[, <name>]` when `hidden_at(u, year)` is not empty (interim: always shown, the viewer being a map of the world file; Q-FA-02-4). Temple hover unchanged; sanctum hover `<name> (sanctum of the hidden cult <following>), since <year>`; (r2) refuge hover (a kind 7 site whose origin event is a 131) `<name> (refuge of the faithful of <following>, driven from <settlement>), since <year>`. A refuge draws with the sanctum glyph (23) through the existing `MarkerIndex`, which already hides a site after its ending year; the viewer engineer confirms this holds for kind 7, which could not end before r2. Territory hover `, faith: <name>` unchanged (it follows `faith_at`, so a change of faith shows).
- **Headless checks**: **G0** (option `--expect-hidden-cult`): on a check world with an open `hidden_in` row at the present, the settlement's hover names the following, and at a year before the row's `since` it does not; the Gods tab lists at least one religion. The viewer engineer names the check world (a 512 seed; the pantheon world, seed 50, if it has one at 0.36.0). **B16** expects kinds 100 to 108 and 129 to 131 in `gods`.
- **Markers**: none (no new site kind). The 3D track is told that `Timeline` gains only the reads of 13.2 and `MarkerIndex` and the colour API are unchanged, so `gdext-terrain-check` needs no change.

# Part 5. Targets, invariants, tests

## 14. Targets, census and calibration

### 14.1 Targets (1024 defaults; A = seeds 0–99, B = 100–199)

(r3) Measured by validation at 0.36.0 on the shipped values, 200 default worlds generated afresh (`docs/reviews/fa-02-faiths-validation.md` 3); the calibration's figures (`fa-02-calibration.md`) are the same. Both readers read all 200 worlds, and `fa_02_faiths_reference.py check-world --tuning shipped` finds 0 problems in all of them.

Held (FA-00 7.3 as restated by FA-01 and FA-01a):

| Target | Bound | FA-01a measured (A, B) | r3: 0.36.0 measured (A, B; pooled) | Mark |
| --- | --- | --- | --- | --- |
| Wars, median | 22 to 28 each | 25.5, 26 | 25, 25.5 | pass |
| Standing settlements, median | at least 81 | 84, 84.5 | 84, 85.5 | pass |
| T16 repeated battles | at most 2 per thousand pooled | 1.99 pooled | 2.27, 1.43; 1.88 | pass |
| M4 a living monster at E | at least 85 of 100 each | | 94, 100 | pass |
| M4b a lair on a former settlement | average of A and B at least 65, neither below 60 | | 80, 84 | pass |
| Betrayals of ended alliances | at most 20% pooled (L-V8) | 18.6% | 21.6%, 19.5%; **20.5%** | **miss by 0.5 point**; lead ruling: carried to the FA-05 census with no restatement |
| Largest bloc | at most 620 (soft); `bloc_over_800_years` 0 every world (hard) | 567, 640 (accepted) | 594, 613; 0 | pass |
| CI1 corruptions cited | at least 60% pooled | | 82.1%, 76.3%; 78.9% | pass |
| AR8 most figures in a world | at most 320 | | 264, 278 | pass |
| VS1 worlds with a submission | FA-01 17.1: 40 to 85 | | 71, 71 | pass |
| VS4 worlds with a bond at E | FA-01 17.1: 25 to 70 | | 62, 54 | pass |
| VS6 worlds with a rebellion | FA-01 17.1: 20 to 60 | | 34, 38 | pass |
| VS6 won or truce, of ended rebellions | FA-01 17.1: 30% to 60% each | | 39.7%, **29.8%**; 34.8% | B 0.2 point under; lead ruling: accepted (the fall predates FA-02: 44.4% at 0.35.0 and 43.3% at 0.36.0 on seeds 0 to 59) |
| PN1 divine acts | median 8 to 25 each; max at most 60 | | 14 (max 28), 14 (max 27) | pass |
| PN3 camps act | a god of each camp in at least 80 worlds each; evil gods' share of worlds reported against P5's 90% (9 item 8) | | good 99, 98; neutral 100, 100; evil 85, 82; evil share 83.5% | pass; the evil share below 90% is not this stage's doing (86.7% at 0.35.0 against 83.3% at 0.36.0 on seeds 0 to 59) and goes to FA-05 |
| PN5, PN6 | reported (9 item 6) | | PN5 a champion in 49, 57 worlds, 70.1% of them fight; PN6 sent monsters 10.8% of the living at E | reported |
| Summary lines, median | at most 740 each (13.1 item 9) | 683, 694 | 689.5 (max 819), 690.5 (max 810) | pass |
| Timing | `generate` seed 0 1024 release at most +3 s over 0.35.0 (FA-00 7.2) | | 0.35.0 25.87 s, 0.36.0 25.84 s mean user time (three runs each) | pass (noise) |

Faith targets (restated from P5-08 15.1 and P5-11's FU5; FA-00 7.1 "Faiths"):

| Target | Definition | Bound | r3: measured (A, B; pooled) | Mark |
| --- | --- | --- | --- | --- |
| FX0 (hard) | invariants 15.1 and 15.2 | no violation in any world | 0 in 200 default and 105 variant worlds | pass |
| CU1 | followings founded | median at least 3 each; at least one in 85 worlds each | 3, 3; 96, 98 worlds | pass |
| CU2 | followings in two realms or more at some year | at least 50% pooled (P5-08: 40%) | 95%, 97%; 96% | pass |
| CU3 | worlds with a faith at some year | at least 95 each (FA-00 7.1; P5-08: 50) | 96, 96 | pass |
| CU4 | worlds with a `cult_suppressed` | 55 to 75 each (FA-00 3.4; 0.33.0: 34, 46) | 56, 68 | pass |
| CU5 | worlds with a following hidden at a sanctum at E | 10 to 50 each | 16, 23 | pass |
| CU6 | prophets of founders | at most 70% pooled | 68.5%, 61.4%; 64.9% | pass |
| FU5 (restated) | repeated suppression and spread | at most 2 followings with six or more suppressions per sample (kept); spreads per following median at most 6, max at most 20 (was 4 and 12; the retune raises them on purpose) | 1, 1; median 6, 6, max 18, 18 | pass |
| FX1 | worlds with a 130 | 5% to 40% each | 19, 22 | pass |
| FX2 | worlds with a 129; worlds with an open `hidden_in` at E | 25% to 70% each; the second at least 20% pooled | 38, 54; 31, 48 (39.5%) | pass |
| FX3 | worlds with a 131 | 2% to 20% pooled | 14, 24; 19.0% | pass |
| FX4 | worlds with a ruler corrupted through a faith (8) | at least 4 of 200 pooled | 1, 6; 7 of 200 (all through a 107) | pass |
| FX5 | vassal faith: `spreads_by_vassal_link`, `faiths_adopted_overlord`, `faiths_changed_overlord` | reported; each above 0 in at least 1 of 200 worlds | 82, 84, 3 worlds of 200 (`faiths_changed_overlord` 0 on A) | pass |

Variants (20 worlds each, 5 at 2048; `--map-size 512`, `--monster-pressure high`, `--divine-activity meddling` and `distant`, `--civs-per-race 4`, `--map-size 2048`): every world passes both readers and `check-world`, no hard bound is crossed (validation 4). Reported only: `meddling` sent monsters alive 22.7% (P5-08's carried item); no uncovering under `distant`; summary medians 958 (`civs4`) and 914 (2048), above a bound that holds for default worlds only. At 512, 3 of 20 worlds hold a following hidden at a sanctum at E and 4 of 20 a hidden presence in a town (9 item 6's gap is closed).

### 14.2 Rare happenings for the census (FA-00 6; definitions read from the world file)

| Item | Definition | Band | r3: worlds of 200 (A, B; pooled) |
| --- | --- | --- | --- |
| `faith_changed` | a 130 | 5% to 40% | 19, 22; 20.5% |
| `faith_to_overlord` | a 130 with `overlord` 1, or a 107 counted by `faiths_adopted_overlord` | 2% to 30% (removed from the census by Paul, 2026-12-04, Q-FA-02-5) | 43, 42; **42.5%** |
| `hidden_in_homeland` | a 129 whose `civilization` is the faction's `civ` (a religion driven into hiding in its own homeland) | 2% to 30% | 15, 18; 16.5% |
| `cult_uncovered` | a 131 | 2% to 20% | 14, 24; 19.0% |
| `faith_corruption` | a 117 citing a 107 or a 130 | at least 2% | 1, 6; 3.5% |
| `hidden_at_end` | an open `hidden_in` row at E | 20% to 60% (an item only while at most 75%) | 31, 48; 39.5% |
| `exile_refuge_at_end` (r2) | a kind 7 site whose `origin_event` is a 131, open at E | at most 20% (FX3's ceiling); reported, no floor | 13, 21; 17.0% |

The census script gains these definitions in this branch; validation ran it at the merge.

(r3) **`faith_to_overlord`** is above its band, as it was at the interim values (39%): it counts the `faiths_adopted_overlord` worlds, which the overlord lean puts near 40%, while FX5's `faiths_changed_overlord` needs `overlord_faith_permille` at its cap 4000 to happen at all (3 of 200; at 1000 it is 0). It is not rare, so the band does not fit it. The lead recommends removing it from the rarity census; the decision is open with Paul (25).

### 14.3 Calibration (data only; a separate Sonnet agent; history replayed on cached geography and checked equal to `generate`)

In order:
1. CU4, CU2 and FU5 by `cult_spread_permille` (12 to 30), then `spread_step_max` (1 to 3).
2. FX1 by `convert_permille`, then `convert_regard` and `convert_margin`.
3. FX2 by `hidden_permille`; FX3 by `uncover_permille`.
4. CU3 by `adopt_permille`.
5. FX4 re-measured; if below 4 of 200: occasion rows 14 and 15 chance 800, then 1000. Still below: reported with the count of worlds holding an evil faith and an evil relic at a temple of it.

After each step every held target of 14.1 is checked; a step that breaks one is undone and reported. **At most 8 sweeps** on seeds 0–49, then A and B once. A miss is reported, not looped on.

(r3) **Done** in 5 of the 8 sweeps (`docs/reviews/fa-02-calibration.md`). At the interim values only FX3 was out of its band (34% pooled) and FX5's `faiths_changed_overlord` was 0 in 200 worlds, so steps 1, 2 (but for the FX5 fix), 4 and 5 changed nothing. Final values: `uncover_permille` 3 to **1**, `uncover_min_years` 50 to **500** (FX3 from 34% to 19%), `convert_permille` 8 to **12** and `overlord_faith_permille` 2000 to **4000** (FX5's overlord changes from 0 to 3 of 200). Every other value of 10.2 and occasion row 15 (500) is unchanged. The sweeps were plain `generate` runs; the replay-equality check of the method above was not available in the CLI and was not run.

### 14.4 Validation's first measures

Before any FA-02 sweep: the 0.35.0 baseline time (release, seed 0, three runs); the **trace check** of 4 (at 0.35.0, data only: worlds with a suppression on seeds 0–99 with `cult_spread_permille` 6 and 20); worlds with a ruler corrupted through a faith at 0.35.0.

(r3) **Results.** The trace check was run on 0.36.0 with the FA-02 rules switched off by data (`spread_step_max` 1, `vassal_faith` 0, `convert_permille`, `hidden_permille`, `uncover_permille` 0), seeds 0 to 49: worlds with a suppression 18 of 50 at `cult_spread_permille` 6 and 29 of 50 at 20 (spreads per following median 4 and 6, max 12 and 18). The trace is confirmed. Baseline time: 14.1's timing row. Worlds with a ruler corrupted through a faith at 0.33.0: 2 of 200 (8).

## 15. Invariants (every seed; property tests and `check-world`)

1. **No hidden worship in the open** (FA-00 7.1, hard): no `hidden_in`(k, u) row is in force in a year in which u's owner has `cult_in`(k, ·) or `faith_of`(k, ·) in force, read from the rows by year (except an ending event older than the row, which waits, 7.1). (r3, lead ruling L-F3) A closed row counts as ended from its closing event's year (in force by event ids), not from its `until` (7.1, Dates); and a row may stay in force beside an open `cult_in` of the town's owner until the next step when the following spread into that owner later in the same step (2.1's order). No other overlap is allowed.
2. **Every open faith has an open following** (FA-00 7.1, hard): every `faith_of`(k, c) in force at a year has k's status 1 at that year and `cult_in`(k, c) in force; at most one `faith_of` per realm per year.
3. **Going under**: every 129 is in the step of its `cult_suppressed` e (same year, cites e); at most `hidden_towns_max` per e; its settlement belonged to e's civilization, was standing at e and had no open `hidden_in` of the faction (r3, F-T16: held in the event's year, the census owner at the year or just before; a town sacked later in that year qualifies); the towns are 6's first ones (replayed); no 129 cites an e after which the faction's status is 3.
4. **Faith change**: every 130 satisfies 5.2's conditions at its year (replayed, the draw included); a realm has at most one 107 or 130 per step; two `faith_of` rows of a realm open at least `convert_min_years` apart when the second is opened by a 130.
5. **Spread**: at most `spread_step_max` 106 of one faction per step; each 106's `from` had `cult_in` of the faction at the start of the step and a link to the civilization in force at the event (an `alliance`, `trade` or `vassal` row; r3, F-T13: in force by event ids); no 106 into a realm within `cult_return_years` of its 108 of that faction (P5-11 12.2).
6. **Uncovering**: every 131 satisfies 7.2's conditions at its year (replayed) and closes the row its 129 opened. (r2) Its `refuge` and site are 7.2's (replayed: the smallest open kind 7 of the faction in the region, else the region's free height cell, else none); a refuge's cell is a free height cell of the 131's region; F9 holds; a 131 never changes `faction.status`; every wrathful act that cites a 131 is an act of the 131's `god` on its `civilization`.
7. **Endings**: a `hidden_in` row of a faction with status 3 is closed by its `ended_year`, or later only when it is closed by the faction's `ending_event` (r3, L-F4 and F5); a row closed without a 131 is closed by 7.1's event (replayed). (r2) F10 holds: a refuge stands exactly while its faction's status is 1 or 2.
7a. **A refuge keeps nothing alive** (r2): every faction's status, ending code, ended year and ending event are those P5-08 6.9 and 6.10 give with refuges and hidden rows ignored (replayed; the reference's end decisions never read either), and a status 2 faction has its one sanctum opened by a 108 whatever refuges it has.
8. **Faith corruption**: F8 holds; every 117 by faith exposure has an enshrined evil relic at an open temple of the realm's faith in force (P5-11 6.13, replayed with 130 as an opening).
9. **Artifacts row 15**: every artifact made on a 130 is a relic of an evil god whose first holding follows P5-11 6.5.
10. **I0** (proof obligation): with the `zero` tuning, the pantheon writes no event of kinds 129 to 131 and no `hidden_in` row, draws none of streams 140 to 142, writes at most one 106 per faction and step, and the history tables equal those `fa_02_faiths_reference.py` computes under its 0.35.0 rules, except the catalogue rows of kinds 129 to 131 and the content hash.
11. Every invariant of P5-08 13 (item 6 reading "at most `spread_step_max` spreads per cult per step"; item 7 accepting a 130 as the opening of `faith_of`; item 8 reading "status 2 has exactly one kind 7 site opened by a 108", r2), P5-11, P5-11b, FA-01 18 and FA-01a 6 holds as amended.

## 16. Determinism notes (for the auditor)

- Three keyed streams (140 to 142), keyed by faction, civilization and settlement ids stored in the world; each (stream, year, key) drawn at most once (10.1). No sequential generator.
- Every loop runs over ids or keys copied before the loop: the `cult_in` pairs (copied, as today), the spread snapshot S_k, the hidden rows (`hidden_` keys copied before 7.1 and 7.2 close any). Relations are opened and closed only outside loops over `relations()` (P3-04 6.9 rule 1). Members hold ids; `faith_moved_` is an ordered set; `hidden_` an ordered map.
- Integer arithmetic, int64, `checked_mul` on every product of two non-constant terms; the factor chain's bound of 10^6 (10^6 × 4000 < 2^63). Temper indices checked before indexing (τ = −1 maps to `steady`); `static_cast` between `std::size_t` and `std::int64_t` everywhere (MSVC `/W4`).
- `telling` values are functions of ids (11.1), so the reference replays them with no counter.
- (r2) A refuge's place uses no draw: the region's free height cell as `suppress` finds a sanctum's, and the existing kind 7 joined is the smallest site id. Its name is stream 112 keyed by its site id, which is unique. Refuges are ended in ascending site id from the ordered `refuges_`.
- The quiet-step budget changes whether an event is written, never a draw's value: 140 is drawn before the town loop, and a town not taken for want of budget is simply not taken (6).
- Report changes are text only, integer and ordered, and part of the cross-platform contract.
- (r3) Audit (`docs/reviews/fa-02-faiths-audit.md`): pass with advisories A1 to A3 (25). The lint rule `history-member-held-reference` now also covers the span returned by `hidden_in(` (fixture `tools/lint/selftest/bad_history_hidden_span_held.cpp`). Validation: byte-identical worlds over two runs and `--threads` 1, 4 and 8; all 17 hash cases identical on the five Linux presets.

## 17. Tests required

### 17.1 Shards (FA-00 4.7)

New CTest entries with their own `SHARD` lines: `worldgen-tests-faiths` (data, unit, reader and report files), `-faiths-golden`, `-faiths-property-a`, `-faiths-property-b`, and the slow entry `-slow-faiths`. Nothing is added to `-pantheon*`, `-figures-property*`, `-figures-p504a*`, `-relations-p504a*`, `-vassalage*` or `-other`. Adapter `worldgen/tests/history/fa_02_api.hpp`.

### 17.2 Required tests (numbered)

1. **Data**: each field of 10.2 (bounds, absence giving the code default, the record shape), the check `pantheon_hidden`, the changed `cult_spread_permille`, occasion row 15 and its cause words.
2. **Spread**: the link list Λ (a partner and a vassal link to the same realm carries the partner's event; overlord and vassal links with `vassal_faith` 0 and 1); the snapshot (a realm reached in the step is no source); `spread_step_max` 1 and 3; the return bar with no draw; Q4 budget with no draw; the cause list with a 121.
3. **Adoption**: the overlord's faith making a realm eligible with low regard; the factor; Moved blocking a second faith event in the step.
4. **Faith change**: each of conditions 1 to 4 false in turn; the chance at u = p − 1 and u = p; the temple at the capital and none when it has one; the rows (old `faith_of` closed, new opened, `cult_in` of the old kept); the regard order (g(k), rivals ascending, creator, g'); `forsake_points` cited by a later wrathful act; the `overlord` value and its cause; a change back to a former faith.
5. **Going under**: the town order (temple towns first, then population, then id); `hidden_towns_max`; a town already hidden skipped; a following that ends with the suppression gets none; a following sent to its sanctum keeps its rows and gains new ones; the deed path (P5-11b deed 5) writes them too; Q4 budget stopping the loop after the draw.
6. **Endings**: ruin; open worship by a change of owner and by a spread into the owner, each closing with the larger event; an older event waits; a following's end closes its rows before its temples; a realm's end leaves the rows; the T6 finish.
7. **Uncovering**: hostility false; age below `uncover_min_years`; owner not visible; the temper factor; the row closed with its 129 cited. (r2) The refuge: a new refuge (`refuge` 1) at the region's free height cell, named by `sanctum_forms` of the owner's culture with stream 112 keyed by its site id, `founder_civ` the owner, origin the 131; joining (`refuge` 2) the following's sanctum in the region and, in a second uncovering in the region, its earlier refuge (the smaller id when both stand); scattering (`refuge` 0) in a region with no free height cell, with no site participant; the regard of g(k) for the owner falling by exactly `suppress_points` with the 131 as the log's event, and a later wrathful act citing it; the refuge ending with code 7 and the following's ending event when the following ends (by suppression in its last realm and by its realms falling), after its hidden rows and before its temples; a refuge standing to E for a status 2 following; a following with refuges but no open `cult_in` ending as in P5-08 (a refuge keeps nothing alive); a refuge is never a spread source nor a sanctum for P5-08 6.9's hide decision.
8. **Faith corruption**: a realm that changes to an evil faith with a relic at its temple is exposed from the change year and its 117 cites the 130; a change away lifts the exposure; row 15 makes a relic enshrined at the new temple.
9. **Templates**: 106 with each cause word; 129, 130 (with `overlord` 0 and 1), 131 at each `telling` and each `refuge` (r2); the acts' cause words `faith_changed` and `cult_uncovered` (r2).
10. **Reader**: F1 to F10 (r2: and P5-08 9's amended site check) on corrupt fixtures, exact messages, both readers the same first error; a schema 16 world refused with the version message.
11. **`GodState`**: the acts read through the index equal the definitions for every creator and pantheon god (P5-08 audit A2).
12. **Report v17** on fixture **H26** (`worldgen/tests/data/history-report/h26-v17.toml`, from `fa_02_h26_fixture.py`, built from H25): every following word, a faith changed with and without the overlord, a spread by a vassal link, grouped spread and going-under lines, a following hidden in towns and at a sanctum, an uncovering of each `refuge` value with a refuge in `[faiths]` and `[sites]` (r2), a realm with two faiths (`then`), more than 6 followings at summary, the new stats; both levels.
13. **Timeline and browser**: the four reads of 13.2 at the edges of rows; `following_word`; the dump lines; the group of 129 to 131; the `[faiths]` block in `block`.
14. **Property** (seeds 0–9 at 512 with `faiths-small` and with the shipped tuning; slow: seeds 0–19 at 1024 shipped, 0–4 `--divine-activity meddling`, 0–4 `civs4`): invariants 1 to 11, and resume (P3-04 16.3) with a hidden row, a faith change and a pending spread across the resume point.

### 17.3 Golden file and reference

`worldgen/tests/golden/fa-02-faiths.txt` from an independent `worldgen/tests/reference/fa_02_faiths_reference.py` (fixtures under `worldgen/tests/data/faiths/`: `faiths-small`, `zero`, and `faiths-forced` with a scripted suppression, change and uncovering): per case the hash of the `faith_of`, `cult_in` and `hidden_in` rows, of the kind 7 sites (r2: refuges included), of the events 105 to 108 and 129 to 131 with values and causes, of the 117 events by faith, the stats of 13.1 item 8, and `check-world` for section 15 (`--replay` for items 3 to 6). Existing references gain: `p5_08_pantheon_reference.py` (4, 5, 7.1, the renamed constant), `p5_11_artifacts_reference.py` (row 15, F8), `p3_report_reference.py` (v17), `p4_browser_reference.py` (the group, the block), `p3_data_reference.py` (0.36.0 fields; default version 0.36.0).

### 17.4 Carried test item

`p3_data_reference.py` learns the culture fields of P5-08 and later stages so that `p5_07_h19_fixture.py` runs again (9 item 7); the H19 fixture's bytes must come out unchanged.

## 18. Golden values and CI

Every world file and history golden is re-recorded once, after the cross-preset comparison (generator 0.36.0, schema 17, report v17), by their references, never from C++ output. Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`; `p1-0*` only where they carry `game/data`'s content hash. `world-hashes.sh` gains the case **`fa-faith-corruption-1024`** (FA-00 7.4): the validation specialist picks a seed at default settings whose history holds a 117 citing a 107 or 130 with its dark deed (P5-11b `deed` value); if no seed in 0–199 has one, the first such seed under `--divine-activity meddling`. Validation reports which cases hold kinds 129, 130 and 131.

(r3, as built) The case is **`fa-faith-corruption-1024` = `generate --seed 105 --map-size 1024`, default settings**, the seventeenth case of `world-hashes.sh`. Of the seven default worlds with a ruler corrupted through a faith (seeds 80, 102, 105, 107, 113, 146, 198; all through a 107), seed 105 holds the most: 5 faith corruptions with their dark deeds (5, 3, 2, 2, 5), 12 kind 129, 2 kind 130 and 2 kind 131 events. It is the only case with a 130; 129 and 131 also occur in `geo-phrase-512` (4, 2), `hist-dense-1024` (1, 1) and `geo-seed-1-1024` (129 once). The re-recorded goldens moved as listed in the integration notes, part 2; `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `fa-01a-vassalage.txt` and `p1-0*` did not move.

## 19. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | rules in the pantheon (`pantheon_faiths.cpp`, amended `pantheon_cults.cpp`, `pantheon.hpp`), `set_vassals`, `GodState`, artifacts row 15 and the faith opening event, catalogue, streams, data, schema version, reader checks (`faith_checks.cpp`) | generator engineer | 2 to 8, 10 to 12 |
| B | report v17, digest, timeline, browser library | the same engineer, after A | 13.1 to 13.3 |
| C | tests and references | test writer, from this spec | 15, 17 |
| D | calibration (data only) | separate Sonnet agent | 14.3 |
| E | goldens, sweeps, census, trace check | validation | 14, 18 |
| F | viewer | viewer engineer | 13.4 |
| G | world critic | after E: spread lines in summaries, faith changes, hidden towns, uncoverings | |

Part A also updates `docs/specs/schema.md` (12.1).

## 20. Amendments

The P5-08 and FA-01 amendments are for the agent writing their as-built revisions (not done in this branch's spec work).

| Spec | Section | What |
| --- | --- | --- |
| P5-08 | 4.2 (tuning: appended fields, `cult_spread_permille` 20) | 10.2 |
| P5-08 | 5 (state: `GodState::def`, `hidden_`, `faith_moved_`) | 2.2, 2.3 |
| P5-08 | 6.8 (snapshot, `spread_step_max`, vassal links, the 121 cause and cause word) | 4, 11.2 |
| P5-08 | 6.9 (adoption eligibility and factor; faith change; going under in the suppression body; r3: item 3's list of a suppression's causes gains the 130, the latest cult event of both faiths, L-F1) | 5, 6 |
| P5-08 | 9 (r3: the kind 6 check accepts a temple opened by a 130, F-T11) | 12.2 |
| P5-08 | 6.10 (hidden endings; `end_cult` closes hidden rows and ends refuges; the finish; r2: "sanctums never end" holds for kind 7 sites opened by a 108 only) | 7.1, 7.2 |
| P5-08 | 9 (r2: site check, a kind 7 also opened by a 131 and then ending 0 or 7), 13 item 8 (one sanctum opened by a 108), 11.2 (refuge hover), 20 (refuges for P6) | 7.2, 12.2, 13.4, 15, 21 |
| P5-08 | 6.12 (run order of 2.1; quiet steps: 129 to 131 charged to their first civilization) | 2.1 |
| P5-08 | 8.1, 8.2 (106's summary flag; acts' cause word `faith_changed`) | 11 |
| P5-08 | 9 (`faith_of` opened and closed by 130), 10 item 3 (`[cults]` → `[faiths]`), 11.1, 11.2 (Gods tab, hover), 13 items 6 and 7, 15.1 (CU targets) | 12, 13, 14.1, 15 |
| P5-11 | 4.4a (row 15), 6.13 (the faith's opening event 107 or 130), 10 item 10 (`rulers_corrupted_by_faith`), its check of 6.13's causes | 8, 12.2 F8 |
| P5-11 | 12.2 FU5 (restated) | 14.1 |
| P5-11b | 4.1 deed 5: its suppression may write 129 (through `suppress`) | 6 |
| P5-06 | 6.4 rule 3 (kind 130 in the deed list) | 5.2 |
| P5-04a | 12.4 (grouped kinds 106 and 129) | 13.1 item 6 |
| P3-07 | new section for v17; 24.2 (129 a companion of 108); 24.5 (`own` for 130, 131) | 13.1 |
| FA-01 | 2.3 (`stages/history.cpp` also sets `pantheon.set_vassals`); 24 (FA-02 reads `VassalView`) | 2.2 |
| P4-01, P4-05 | timeline reads, kind groups | 13.2, 13.3 |
| `schema.md` | version 17, sections 5 and 6 | 12.1 |

## 21. For P6 and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6 quest hooks | a hidden cult in a town (which following, since when, put down by whom); a faithful uncovered; a realm that forsook its god; a temple of a former faith standing in a realm of another | `hidden_in` rows with their 129 and 131, 130, temples (sites of kind 6) with `faith_of` by year |
| P6 quest hooks (r2) | a hostile hidden camp near the town that drove it out: exiled faithful of a following, enemies of the realm that uncovered them, at a cell in that town's region | kind 7 sites whose `origin_event` is a 131 (its `settlement`, `civilization`, `faction`, `god`), open at E |
| P6 site plans | a temple per open kind 6 site; hidden rooms in the towns of open `hidden_in` rows at E; (r2) a hidden camp per open refuge | sites, relation rows |
| Runtime | open religions to join where the player's people are welcome; cults found through trust or notoriety in their towns (design 9); NPC faith by settlement at the present | `faith_of`, `cult_in`, `hidden_in` at E; `Timeline::worship_at`, `hidden_at` |
| FA-03, FA-04 | holy places and faiths for orders sworn to a god; a chapter beside a hidden cult | `faith_of`, temples, `DivineView::hidden_in` |

Each question is a query on the relation rows and the log; nothing needs a replay.

## 22. Deferred

| Item | Why | To |
| --- | --- | --- |
| A following kept alive by town presence or a refuge alone after its last realm puts it down | Q-FA-02-2 decided (Paul 2026-12-03: as recommended) | none |
| Hidden cults that re-emerge (sanctum or town) | settled rule (FA-00 2, design 5) | none |
| Hidden worship opened without a suppression (a faith forbidding a following without putting it down) | every forbidding acts through 6.9's hostility rule (reading F-R3) | none |
| Schisms, two followings of one god | P5-08 L-6 | none |
| Further consequences of an uncovering: deaths, a martyr, exiles who raid or return, a refuge that grows into a following's new seat | r2 takes the cheapest form of Q-FA-02-3 (exile to a refuge, the god's regard falls; 7.2) | FA-05 critic; raids from a camp to P6 or the runtime |
| `--divine-activity` scaling the faith rules | FA-00 4.6 allows it; not needed for the targets | FA-05 if the critic asks |
| Evil gods' interventions below 90% of worlds (P5 exit check) | act rules are outside this stage (9 item 8) | FA-05 |
| Champions' share of acts; `meddling` sent monsters alive | faith rules do not touch them (9 item 6) | FA-05 census |
| Prayers, favour, ranks; new gods | runtime; design 9 | runtime |

## 23. Readings taken (for `proposals.md`, "Factions: FA-02 faiths readings")

- **F-R1** "Religion" and "cult" are read by year from `faith_of` and `cult_in`; the world file keeps its keys (Q-FA-00-1).
- **F-R2** A realm may change its faith to a following present in it when its god's regard is clearly the stronger, at most once in `convert_min_years`; the forsaken god's regard falls.
- **F-R3** Every hidden presence in a town is opened by a suppression: a realm forbids a following by putting it down.
- **F-R4** A following that ends leaves no hidden presence; a following hidden at its sanctum keeps its town presences.
- **F-R5** A hidden presence ends with its town, with open worship of the following there, with the following's end, or by a rare uncovering; never with a realm's end.
- **F-R6** A vassal bond is a spread link; a vassal may take its overlord's faith without the regard test and leans to it (FA-00 3.1's interim).
- **F-R7** Spreads are summary candidates and are grouped by step; the spread chance returns to about 20 per mille (proposals "Cult spread").
- **F-R8** The schema bump is for the relation key `hidden_in` alone; new kinds are catalogue rows (FA-00 4.3). (r2) Refuges reuse site kind 7 and ending code 7, so they add no DDL or code.
- **F-R9** (r2, Q-FA-02-3) An uncovering drives the hidden faithful out of the town to a refuge in the wild of its region (a kind 7 site placed and named as a sanctum is, region only), or to the following's kind 7 site already in that region, or, with no free wild cell, scatters them; the god's regard for the uncovering realm falls by `suppress_points`, as for a suppression. No relation, war or figure.
- **F-R10** (r2) A refuge never changes a following's status and keeps nothing alive; it ends, abandoned (code 7), with its following's ending event. P5-08's "sanctums never end" is read as holding for sanctums opened by a suppression.

## 24. Questions for Paul

All four were answered by Paul on 2026-12-03 (the lead moves the rows of `docs/questions-for-paul.md` to its decided section and records them in `proposals.md`):

- Q-FA-02-1: **answered, yes** ("this is interesting, I think it can happen"). 5.2 stands.
- Q-FA-02-2: **answered, as recommended**. 6 and 7.1 stand; r2 adds that a refuge also keeps nothing alive (7.2).
- Q-FA-02-3: **answered**: "Maybe they are exiled from the town, maybe they become enemies of the town/realm living in hiding in the wilderness? Is that feasible?" Taken in its cheapest form in r2 (7.2, F-R9, F-R10): exile from the town, a refuge in the wild of its region, the god's regard falls as for a suppression.
- Q-FA-02-4: **answered, as recommended** (always shown). 13.4 stands.

The questions as put in r1:

- **Q-FA-02-1. May a realm change its faith?** As specified (5.2), a realm that has held its faith at least 200 years may turn to another following already present in it when that god's regard for the realm is clearly the stronger, more readily as a vassal following its overlord's faith; the forsaken god's regard falls and its wrath may follow. Expected in 5% to 40% of worlds. **Recommendation:** yes; it gives religious history a turn beyond "adopted once, held forever" and is the main new path to a ruler corrupted through a faith. Alternative: faiths stay fixed for a realm's life, and the faith-corruption floor rests on spread alone. *Interim: yes.*
- **Q-FA-02-2. Does hidden worship in towns keep a following alive?** As specified, a following put down in its last realm hides at a sanctum in the wild or ends, as in P5, and its hidden town presences end with it; hidden town worship exists only while the following lives on somewhere. **Recommendation:** yes, as specified; it keeps P5's rules for a following's life untouched. Alternative: a following with hidden town worship lives on in hiding even without a sanctum, which needs a new status meaning and a new ending code. *Interim: as specified.*
- **Q-FA-02-3. What does uncovering a hidden cult do?** As specified, a ruler hostile to a following, rarely (2% to 20% of worlds), roots out its hidden faithful in one town; the hiding ends and nothing else follows. **Recommendation:** take it as a small rare happening; consequences (the god's wrath, deaths, a martyr) can come later if the critic finds it flat. Alternative: an uncovering angers the god as a suppression does. *Interim: no consequences.*
- **Q-FA-02-4. Does the viewer show hidden cults?** The viewer is a map of the world file, so it names a hidden cult in a settlement's hover text at any year. **Recommendation:** always show them in the viewer (the runtime, not the viewer, keeps them from the player). Alternative: a `Hidden cults` box, off by default. *Interim: always shown.*

## 25. Open after this stage (r3)

For FA-03, FA-04, FA-05 or the next change that alters world bytes:

| # | Item | Source | To |
| --- | --- | --- | --- |
| 1 | A1: τ = −1 maps to 1000 in P5-08's adoption and suppression paths and to `steady` in 5.2 and 7.2 (1); equal on the shipped data. Fix: one helper, or keep the split as written here | audit | next change to the pantheon |
| 2 | A2: the span of `DivineView::hidden_in` dies at the next change of a hidden row (2.2). Matters for FA-03 and FA-04, its first callers: return a `std::vector` or never hold the span across a pantheon call | audit | FA-03, FA-04 |
| 3 | A3: hidden ending rule 1 never closes a row in a settlement not standing with `ruin_event` 0 (`faded`); cannot occur since P5-06 (7.1). Fix: fail loudly | audit | next change to the pantheon |
| 4 | Fixture witnesses dropped in part 2 when the content moved (P2-6): `alliances-small`'s withheld share and spurned alliance (no `spoils_withheld` or `alliance_spurned` on stress seeds 0 to 14), `pantheon-report` seed 19 (`certain act`, `stir`, `ended suppressed`), `artifacts-h21` seed 17 (`claim cited`); each still happens in other golden cases | integration notes part 2 | FA-05 restores them |
| 5 | No generated world of 200 has a ruler corrupted through a 130; all seven through a 107 (8). The 130 path is covered by fixtures only | validation F4 | FA-05 census |
| 6 | `fa_02_faiths_reference.py check-world --replay` needs `--tuning shipped` on a shipped world (its default tuning is `faiths-small`; without it every table differs at row 0); the usage line does not say so. Its replay also runs at `--divine-activity normal` whatever the world's setting | validation F9, integration notes | test writer, next stage |
| 7 | Three debug test entries above 600 s (`worldgen-tests-vassalage-carried-b`, `-vassalage-property-b`, `-artifacts-p511a-property-c`; about 2,000 s on Windows debug against 3,600 s): split before FA-03 adds tests to them. `-faiths` and `-faiths-golden` are near 500 s on `linux-gcc-debug` | validation F8 | before FA-03 |
| 8 | Betrayals of ended alliances 20.5% pooled against 20% (14.1): carried to the FA-05 census, no restatement | validation F2, lead | FA-05 |
| 9 | Census item `faith_to_overlord` 42.5% against 2% to 30% (14.2): removed from the rarity census by Paul's decision of 2026-12-04 (Q-FA-02-5); FA-05's census script drops the item | validation F1, lead | FA-05 |
| 10 | VS6 won-or-truce 29.8% on B against 30%: accepted (14.1) | validation F3, lead | none |
| 11 | Evil gods act in 83.5% of default worlds against P5's 90% (not this stage's doing) and `meddling` sent monsters alive 22.7% | validation F5, F6 | FA-05 |
| 12 | `faiths_changed_overlord` in 3 of 200 worlds only, none on seeds 0 to 99, even at the cap of `overlord_faith_permille` | calibration note 3 | FA-05 census |
| 13 | The world critic's notes F1 to F7 (`docs/reviews/fa-02-faiths-world-critic.md`, "Findings"): F1 a faith change gives no reason; F2 faith events sit in the last third of every history; F3 uncovering is too rare to be the payoff of hiding, and only `refuge` 1 was seen; F4 serial suppressions of one following with no reason given; F5 the summary drops kinds 130 and 131 where they matter; F6 "religion" and "cult" are not defined in `[faiths]`; F7 the overlord clause of 130 was not seen in the critic's 16 worlds | world critic | FA-05 or the next faith change |

## Revision notes

- r1 (2026-12-03): first text, from FA-00 r2 (3.1, 3.4, 4 to 8, Q-FA-00-1 and 2 as recommended), design 5 and 9, P5-08 r1a and the code at 0.35.0 (`pantheon.hpp`, `pantheon_cults.cpp`, `pantheon.toml`), P5-11 r4 (4.4a, 6.5, 6.7, 6.13), proposals "Cult spread" and "Rarity targets", and FA-01 r2 and FA-01a r2 for form and base.
- r2 (2026-12-03): Paul's answers to Q-FA-02-1 to 4. Q-FA-02-1, 2 and 4 confirm r1's interim choices (no rule change). Q-FA-02-3: an uncovering now exiles the faithful to a refuge and angers their god. No new stream, tuning field, site kind, ending code or DDL; schema stays 17. Sections touched, each change marked "(r2)" in the text: status line; 0 (item 5); 2.3 (`refuges_`); 7.1 (`end_cult` ends refuges, after hidden rows, before temples); 7.2 (the refuge, the regard fall, what a refuge is and is not); 10.1 (stream 112 also names refuges); 11.1 (131: role 5 `site` 0–1, value 2 `refuge` 0–2); 11.2 (131 template, sample, the acts' cause word `cult_uncovered`); 12.1 (kind 7 also opened by a 131, ending 0 or 7; `schema.md` row); 12.2 (F9, F10, P5-08 9's site check amended); 13.1 items 2 (`refuge at` part), 4 (`[sites]` refuge tail), 8 (four stats); 13.2 (refuges through the existing site reads); 13.4 (Gods tab, refuge hover, marker note); 14.2 (`exile_refuge_at_end`); 15 items 6, 7, new 7a, 11; 16 (refuge determinism); 17.2 items 7, 9, 10, 12; 17.3 (kind 7 sites hashed); 20 (P5-08 6.10 and 9, 13, 11.2, 20 rows); 21 (two P6 rows); 22 (two rows); 23 (F-R8 note, F-R9, F-R10); 24 (answers). FX3 is unchanged.
- r3 (2026-12-04), as built: no rule changes beyond the lead's rulings on readings; marked "(r3)". Status line and the preamble (numbers as merged; calibrated values). 1 (τ = −1: `steady` for the new factors, 1000 kept by P5-08's paths, F-T1, audit A1). 2.2 (lifetime of `hidden_in`'s span, A2). 2.3 (`hidden_by_settlement_`). 4 (retune kept, trace confirmed). 5 (F-T2), 5.1 (τ = −1), 5.2 (no draw at `convert_permille` 0, F-I5; item 3 L-F1: the 130 is the latest cult event of both faiths, a later suppression of the former faith cites it; item 5 adds of 0, F-I2). 6 (T read at the suppression, F-T16; `hidden_permille` 0 still draws, F-I5). 7.1 (F-T5; A3; `end_site_seam` and kind 7, F-I12; L-F3 dates: `until` is the step's bookkeeping year; F-T14; F-T15). 7.2 (details: temper, no draw at 0, joining the sanctum only while status 2, F-I11, the height cell). 8 (F-I4 cause words; FX4 measured, all through a 107). 10.2 (shipped values: `overlord_faith_permille` 4000, `convert_permille` 12, `uncover_permille` 1, `uncover_min_years` 500; unchanged list; F-I10; `faiths-forced`, F-T10). 12.2 (F5 as fixed, L-F4; F9's "open at"; check order and prefixes, F-I6, F-I7, F-I13; P5-08 9's kind 6 check accepts a 130, F-T11). 13.1 items 2 (F-I8, F-I14) and 4 (L-F2, F-I3). 13.2 (`following_word` in `worldgen/history/timeline.hpp`). 13.3 (F-I9). 14.1 to 14.4 (measured values and marks, lead rulings on the misses, variants, census, calibration done, trace check). 15 items 1 (L-F3), 3 (F-T16), 5 (F-T13), 7 (L-F4). 16 (audit and validation). 18 (case `fa-faith-corruption-1024`, seed 105, seventeen cases). 20 (P5-08 6.9 item 3 and 9). New 25 (open items). Section 13.4 (viewer) is unchanged from r2.
