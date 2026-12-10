# FA-04a Orders in battle, and order follow-ups

Status: **r2 (2026-12-08), as built.** The stage as implemented, integrated, calibrated, audited (pass, advisories A1 to A5, `docs/reviews/fa-04a-orders-in-battle-audit.md`), validated (`docs/reviews/fa-04a-orders-in-battle-validation.md`) and read by the world critic (`docs/reviews/fa-04a-orders-in-battle-world-critic.md`): generator 0.41.0, schema 20 unchanged, history report v21, 158 streams. Paul accepted the four recommendations of 16 on 2026-12-08 ("I accept all four recommendations"). r1 (2026-12-08) was the draft for approval; its text follows, corrected in place where the build differs.

**Changes since r1.**
1. 7.1: the calibrated values `battle_permille` 108, `seat_battle_permille` 95, `master_battle_permille` 67, `side_battle_max` 270 (r1's starting values 80, 70, 50, 200); the even-odds win chance with the cap is 55.95%, inside the lead's limit of 6 points over 50% for Paul's "about 55%" (10.2).
2. Lead rulings L-B1 (4: the engineer's reading I-3 of when an ended realm's god-regard pairs drop stands, and the reference follows it), L-B2 (the test readings T-A5, T-A6, T-A12 and T-A15 accepted), L-B3 (OB1 restated: reported, 22.0% as built), L-B4 (14.3: the hash case `fa-orders-exile-1024` re-picked to seed 255 in place of a twentieth case; nineteen cases) and the wars band 23 to 28 (10.1).
3. The engineer's readings I-1 to I-9 (`docs/reviews/fa-04a-impl-notes.md`), the test writer's readings T-A1 to T-A16 (`docs/reviews/fa-04a-tests-notes.md`) and the integration readings (`docs/reviews/fa-04a-integration-notes.md`) written into the sections they touch, each tagged with its id.
4. Invariant 6 item 2 reworded (a battle's causes of kind 136 or 139, not "a battle of kind 136 or 139").
5. 10.1 with the measured values; 10.2 as run; 14 as built (entries, files, fixture, goldens, replay, hash case, viewer checks and check worlds); `schema.md` section 6 and its changelog updated (7.2).
6. 17, "Open after FA-04a": the audit's advisories, validation's F1, the world critic's ten notes, two questions for Paul (Q-FA-04a-5 and 6) and the carried targets.

r1's status: written on `fa/04a-orders-in-battle` from Paul's answer to Q-FA-04-1 (2026-12-07: orders "should give some benefit in battles, etc."), FA-04 r3's open items (`docs/specs/fa-04-knightly-orders.md` 26, items 1 to 5), the world critic's notes on 0.39.0 (`docs/reviews/fa-04-knightly-orders-world-critic.md` F1 to F9), the audit's D-A2 (`docs/reviews/fa-04-knightly-orders-audit.md`), the lead ruling L-O10 (`docs/reviews/fa-04-integration-notes.md`) and FA-00 3.4. **Base: FA-04 as built, then P1-07** (generator 0.40.0, schema 20, history report v20; P1-07 left every history table byte-identical to 0.39.0, so every 0.39.0 measurement of FA-04 r3 17 is the 0.40.0 baseline). This stage gives generator **0.41.0**; **schema stays 20**; history report format **v21**; **158 streams** (no new stream).

**No schema version change.** No table or column is added. The change:
- adds one rule to conflict's battle (an order's term in the win chance, 1) through a new read-only view, and changes the orders' own rules (when a 137 is written, 2; the new-seat choice, 3.4; the emblem draw, 3.6);
- fixes a pantheon ordering defect (4), which changes world bytes;
- appends values to kinds 136, 137, 138 and 140 and one role to kind 140 (catalogue rows and `schema.md` section 6's code lists, no DDL: a role or value appended to an existing kind is a catalogue change with no schema bump, FA-03a's lead ruling R-g7);
- appends four required fields to `history.orders`;
- rewrites the templates of kinds 136 to 141 and parts of the history report (v21).

Normative text is here; FA-04 gets a pointer (12). "FA-04 7" means section 7 of FA-04 r3. Terms are FA-04 1's (S(o, Y), H(o), M(o, Y), battle, Q4, E, live, visible, cap(c), free town). Integer arithmetic only (int64, `div` floor division of non-negative values); keyed draws only; ordered containers only. Where the design is silent the simpler reading is taken and marked **simpler**.

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 1, 2, 5.1, 6 item 3, 11, 13, generator 0.42.0). 2: a 137 is written in its battle's T6 and year; the Q4 budget line is gone. 1.2: with `hunt_seat_only` 1 (shipped), a hunt order is near only in its seat's own region. 1.5: the battle names its orders as participants (`order`, `ordered`). 7.2, 7.3: 137 gains `clause` (0 to 3) and three closing phrases. 8: the first 138 of each order is pinned. 11: readers run O1 to O12, O14, O15 (new), O13 (L-C2); O8 checks the 137's year. 10.1: OR3 at least 18% (L-C6).

## 0. Items

| # | Source | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | Q-FA-04-1 (Paul), FA-04 26 item 1 | An order near its seat adds a bounded term to its realm's win chance; the battle cites it | 1 | yes |
| 2 | critic F3, validation F3 | A 137 is written only when the order's part mattered (its term decided the battle, or it fought at its seat), one per battle side, with the values `decisive` and `strength` | 2 | yes |
| 3 | critic F1 | A border founding gets an opening clause from its war's outcome (value `war` on 136) | 3.1 | yes (value) |
| 4 | critic F2 | Every founding, every fate and every disbanding pinned to the summary | 3.2 | report |
| 5 | critic F4 | A rebuilt or exiled seat avoids a town on the realm's war front; a seat lost to ruin names the ruin (value `ruin` on 138) | 3.3, 3.4 | yes |
| 6 | critic F5 | Fate lines carry the oath's fate | 3.5 | report |
| 7 | critic F7 | No emblem twice in a world while an unused one can be drawn; plural-safe chapter verbs; no "X the Gravewarden the hero" | 3.6 | yes |
| 8 | critic F8 | A mastery names the former master and how the office fell vacant (role `former`, value `vacancy` on 140) | 3.7 | yes (role, value) |
| 9 | L-O10, FA-04 26 item 2 | The pantheon applies realm ends before a deed's suppression; the exemption leaves P5-08 invariant 8 | 4 | yes |
| 10 | audit D-A2, FA-04 26 item 4 | `hunt_founder` fails on fit 0; the test seam refuses `ruler` for the hunt | 5 | no |
| 11 | critic F6, F7 (seat names), F9; betrayals; largest bloc | Deferred with reasons | 9 | no |

# Part 1. Rules

## 1. An order's term in battle (Q-FA-04-1; amends P3-06 7.3 item 3, P5-06 7.6, FA-04 2.4 and 7)

### 1.1 What it does, and what it does not

An order that serves a realm fights beside it in battles near its seat and makes that realm likelier to win them. Like a general's skill (P5-06 7.6) the term weighs **in the win chance only**: forces, casualties, the siege that follows (its A2), war scores, declarations, exhaustion and every strength read by alliances, vassalage or relations are unchanged. **Reason**: the win chance is the one place where the benefit is local and bounded; a term in `force` would move declarations, submissions, threats and blocs everywhere at once (FA-04 2.4).

- **Principals only**: the orders serving the battle's two principals x and y (as FA-04 7 and reading O-R11). An order serving a joined ally adds nothing. **simpler**.
- **Both sides** may have terms; each side's term is its own.
- **An order in exile** serves its host (S(o) = host), so it fights for the host, near its seat in the host's town.
- **An order keeping watch** has S(o) = 0 and fights no battle; an ended order neither.

### 1.2 The orders on a side (the view; no draw)

`battle_terms(ctx, c, R)` for a principal c and battlefield region R at year Y lists, in ascending faction id, every order o with:

1. o not ended and not keeping watch, and S(o) = c (state serving or in exile);
2. o created in an earlier step than the battle's (`created_serial < ctx.serial()`, FA-04 3.2's rule, as FA-04 7 reads it); so an order founded in T4 of the battle's year gives no term (T-A1);
3. its seat H(o) open, in region r, and **held**: for a town seat, its settlement standing and owned by c; for a wild seat, r owned by c (a seat that FA-04 6.2 would lose at the orders' next pass gives no term). "Standing" only: visibility is not read (T-A2). Seat, ownership and standing are read from the live state at the battle, so an earlier battle of the same T6 that sacks the seat removes the term for the later ones (audit, fixed battle order);
4. **near**: R = r, or R and r are neighbours (`GeoView::region(R).neighbours`, the test of FA-04 7 as built; the same pairs as `region_border`, which the readers use, I-4).

For each such o its **strength**

```
b(o) = battle_permille
     + (R = r                      ? seat_battle_permille   : 0)
     + (M(o, Y) != 0 and standing(M) = 1 ? master_battle_permille : 0)
```

M(o, Y) is the order's master read by `FigureView::brief` and `standing` at the battle (figures run after conflict, so the state is that of figures' last pass). "standing(M) = 1" is `FigureView::standing(M).status == 1` for M the order's living master as `master_of` gives it (I-7, T-A3); an exiled master (status 2) gives no master term. An o with b(o) = 0 is left out; with `side_battle_max` = 0 the list is empty. Each entry also carries the event that opened o's `serves` row in force (its **service event**: the 136, or the 139 with `outcome` 1 that took it into exile) and `at_seat` (R = r).

The side's term: **T_c = min(side_battle_max, Σ b(o))** over the list.

### 1.3 The win chance (replaces P5-06 7.6's formula; one formula for led and unled battles)

With A and D the sides' forces as built (`local_force`, allies' effort added; trade, forge, arms sales and divine force already inside them, P5-04 7.5, P5-07 6.3, P5-08 7.1), def(R) as P3-06 6.3, skill and borne arms as P5-06 7.6 and P5-11 7.2 (0 without a general):

```
m_x = 1000 + skill(G_x) + arms(G_x) + T_x
m_y = 1000 + skill(G_y) + arms(G_y) + T_y
a2  = A × m_x div 1000
d1  = D × def(R) div 1000
d2  = d1 × m_y div 1000
p   = a2 × 1000 div (a2 + d2)          // 500 when a2 + d2 = 0
u   = D(hist.conflict.battle_win; w, 0, 0)       // the existing draw, unchanged
x wins  ⇔  chance_pm(u, p)
```

With every term 0 this equals the built formula exactly (both the unled `battle_permille_of` and the led branch), so a world with the four fields of 7.1 at 0 has the 0.40.0 battles. `checked_mul` and `checked_add` as built; m ≤ 1000 + 1000 + 1000 + 1000. As built, one function (`led_battle_permille_of`, `conflict_war.cpp`) serves led and unled battles; with no general skill and arms are 0, and with m_x = m_y = 1000 it equals `battle_permille_of` character for character (audit). Checked on seeds 0 to 2 at 512 against the 0.40.0 binary: with the four fields at 0 the event table is identical up to the first 137 the 0.40.0 world wrote, since no part is recorded (impl notes).

**Composition, in order**: forces carry trade, forge, arms sales and divine favour (multiplicative, in `strengthened`); the defence multiplies D; then skill, borne arms and the order term add inside one multiplier per side. The Butcher's extra dead (P5-11a L-11), tolls, casualties and the siege are computed as built from A, D and the outcome. The battle's kind (`battle_led` only when a general is named) and its values are unchanged.

### 1.4 Decisive (no draw)

For the winning side W with T_W > 0: p'_W = the win chance of 1.3 recomputed with T_W = 0 (the other side's term kept). W's orders were **decisive** when W would have lost with p'_W:

```
x won:  decisive_x = not chance_pm(u, p'_x)
y won:  decisive_y =     chance_pm(u, p'_y)      // x would have won without y's orders
```

The same u; `chance_pm` is monotone in p, so decisive means u fell in the band the term added. The losing side is never decisive.

### 1.5 Citing the order

The battle's causes gain the service event of every entry of the **winning** side's list (the orders that fought beside the victor), added after the arms, relic, divine and Butcher causes and before the existing sort and unique step. The losing side's orders are not cited. A battle's war is still its smallest `war_declared` cause (FA-04 1; P5-04a: a reader looks for the `war_declared` cause, not the first).

### 1.6 The record conflict keeps (for the orders' next pass)

For every entry of either side, conflict appends to `order_parts_` (in battle order, winner's side first, ascending faction id within a side) a record `{battle, war, civ, enemy, order, strength = b(o), at_seat, won, decisive}`. A record's `war` is the battle's smallest `war_declared` cause, the loser's records carry `decisive` 0, and the records are appended after the battle event is written, so its id is known (T-A4). The record is a member, rebuilt by the resume replay as every member is (P3-04 16.3). Nothing else reads it. `order_parts_` is never trimmed (audit A2).

### 1.7 Place in the step: no cycle

Battles are fought only in conflict's T6 (P3-06 7.3). The subsystem order is peoples, conflict, ..., guilds, orders, artifacts (FA-04 3.1); the orders run in T4, Q4 and (in E - 1) T6. So a battle in T6 of year Y reads the orders' state **as left by the orders' T4 pass of Y** (or an earlier pass), which nothing changes between that pass and conflict's T6. The orders read the battle's record at their next pass (T4 or Q4 of a later step; never in E - 1's T6, which runs FA-04 3.2's steps 1 to 4 only), so no order event is written in the step of the battle and no rule reads a value written later in its own step. Figures' state is read as for generals. No new draw: the sequence of draws of a world with orders is that of 0.40.0 up to the first battle whose outcome a term changes.

### 1.8 Seams (amend FA-04 3.4)

In `worldgen/include/worldgen/history/conflict.hpp` (an interface defined by conflict, as `AllianceView`, so conflict includes no orders header):

```cpp
struct OrderTerm { std::int64_t order = 0, strength = 0, service_event = 0; bool at_seat = false; };
class OrderBattleView {
public:
    virtual ~OrderBattleView() = default;
    [[nodiscard]] virtual std::vector<OrderTerm> battle_terms(const StepContext&, std::int64_t civ,
                                                              std::int64_t region) const = 0;   // 1.2, by value
    [[nodiscard]] virtual std::int64_t side_battle_max() const = 0;
};
struct OrderPart { std::int64_t battle = 0, war = 0, civ = 0, enemy = 0, order = 0, strength = 0;
                   bool at_seat = false, won = false, decisive = false; };
// ConflictSubsystem:
void set_orders(const OrderBattleView*);                         // nullptr: no term (every T = 0)
[[nodiscard]] const std::vector<OrderPart>& order_parts() const;  // 1.6; callers copy before a loop
```

`OrdersSubsystem` implements `OrderBattleView`. `stages/history.cpp` calls `conflict.set_orders(&orders)` after constructing the orders (as it sets figures on conflict). As built, the test wiring does the same: `fa_01_api_impl.hpp`'s `impl::Config::order_view` (default true) chooses `&orders` or `nullptr`, and `p3_06_conflict_support.hpp`'s full configuration sets the view too (integration notes). With `enabled` 0 the list is empty (I0, 6 item 12). The lint rules `history-member-held-reference` and `history-held-reference` apply: `battle_terms` returns by value; the orders copy `order_parts()` (or the tail they need) before their loop.

## 2. When a 137 is written (critic F3; replaces FA-04 7)

Step 5 of an orders pass (FA-04 3.2) no longer scans battles itself. It reads the records of 1.6 whose `battle` is greater than the last battle it has read (`parts_seen_`, a member), groups them by (battle, side) in record order, and for each group (winner's side, then loser's side):

```
cand = the group's records r with:  order r.order not ended and not keeping watch, S(r.order) = r.civ now,
                                    (r.order, r.war) not in fought_,  and  (r.decisive or r.at_seat)
skip if cand is empty
o = the r of cand with the largest strength, then the smallest order id
skip if Q4 and quiet_events_left(r.civ) = 0
append order_fought (137): region the battle's region, settlement 0; participants order o, civilization r.civ,
    enemy r.enemy, master M(o, Y) when not 0;
    values won, at_seat, telling = (o + battle) mod 3, decisive, strength;  cause: the battle
add (o, r.war) to fought_
```

Then `parts_seen_` = the last battle read. A group whose chosen order is skipped for the Q4 budget is read all the same, so its 137 is lost; and the battles after the last T4 or Q4 pass (E - 1's T6 does not run step 5) never get a 137 (I-6, T-A13). A decisive part also gives no 137 when the order already has one for that war, usually its first battle at the seat (integration notes). A 137 is dated at the pass that writes it, usually the year after its battle (the world critic's F-B: 106 of 106 in sixteen worlds; open, 17). So: **at most one 137 per battle side, at most one per order and war, and only when the order's part mattered**: its term turned the battle (`decisive` 1, always with `won` 1), or it fought at its own seat (`at_seat` 1, won or lost). Orders that fought without mattering leave their mark only as the battle's cause (1.5) when their side won. No draw.

The `master` named is M(o, Y) at the pass, as built. Kind 137 stays out of the summary (salience 15, not a candidate).

# Part 2. Follow-ups

## 3. The critic's notes taken

### 3.1 The border founding's clause (F1; amends FA-04 4.3 item 3, 12.2)

Kind 136 gains the value **`war`** (seq 5, 0 to 3), written for every 136:

| `war` | When |
| --- | --- |
| 0 | `charge` is not 1, or `record` is 1 (the record founding keeps its own opener), or the cause is not a 27, 28 or 34 |
| 1 | the cause is a 27 `peace` or 34 `war_won` whose `winner` is the founding realm |
| 2 | the cause is a 27 or 34 whose `loser` is the founding realm |
| 3 | the cause is a 28 `truce` |

Template (data; words are taste, the structure is not): the opener `{war?|victorious in a long war, |embittered by a long war lost, |when a long war ended with no victor, }` stands between the `record` opener and the `charge` opener (the border's charge opener stays empty). Sample: `Embittered by a long war lost, Aldred II of the Kingdom of Harl founded the Order of the Grey Tower, sworn to the realm against the Duchy of Esk, with its seat at Harl March Commandery.`

### 3.2 Summary pins (F2; amends FA-04 12.2)

`SUMMARY_ORDER_PINNED` becomes **12** (`digest.hpp`). P_O is filled, each added while |P_O| < 12: every 139, ascending id; then **every 136**, ascending; then every 138 with `outcome` 1, ascending. Kinds 137, 140 and 141 stay out of the summary; the summary's `[orders]` block keeps its masters per order (FA-04 14.1 item 2). The budget B is unchanged and the floor counts toward it. (12 is `world_orders_max`, so every founding of a world is pinned unless fates crowd it; fates are rare, FA-04 17.1.)

### 3.3 The ruin named (F4; amends FA-04 6.2, 12.1, 12.2)

Kind 138 gains the value **`ruin`** (seq 4, 0 to 6): with `how` 0, the code that `settlement.ending` holds for the seat's settlement (1 sacked, 2 overrun, 3 plague, 4 famine, 5 left, 6 fled; schema.md), computed by the function that writes that column; otherwise 0. As built `ruin` is `settlement_ending_code(kind of ruin_event, kinds of its causes)`, the engine's function; a seat town that is not standing with `ruin_event` 0 gets 5, as the engine's code gives for an unknown ruin event (I-2). Template: `{order} lost {former}{how?| to the enemy| with its land}{ruin?| when its town was sacked| when its town was overrun| when plague emptied its town| when famine emptied its town| when its town was left| when its people fled}{outcome?, and was disbanded|, and raised a new seat at }{site:all}.`

### 3.4 A new seat away from the front (F4; amends FA-04 5.2)

A town u of realm r is **exposed** at Y when u's region, or a neighbour of it, is owned by a civilization e such that a war of `ConflictSubsystem::wars()` with `open` true has r and e as its two principals. With `set_conflict` null no town is exposed.

5.2 becomes, for the new seat in realm r (rebuild in s, FA-04 6.2; exile in the host, 6.1 and 6.3's test "with a free town"):

1. cap(r) when it is a free town and not exposed;
2. else the most populous free town of r that is not exposed (then smallest id);
3. else cap(r) when it is a free town; else the most populous free town of r (the built rule);
4. else none.

No draw. The host test of FA-04 6.3 ("with a free town") is unchanged; only the choice of town changes. Every open war of `wars()` counts, independence wars included, and the owner is the region's owner in the state at the choice (I-8). Only a war's two principals expose a town (a joined row does not), a neighbour is a `region_border` pair, and the rule applies to FA-04 6.1's exile and 6.2's rebuild only, never to 5.1's founding places (T-A6, accepted by L-B2).

### 3.5 The oath's fate (F5; amends FA-04 12.2)

Kind 139's template gains a closing clause by `outcome`: `{outcome?, where its oath is kept still|| and its oath was broken with its realm}` before the full stop (0 watch, 1 exile, 2 disbanded). No rule change: the census bands of the fates hold (FA-04 17.2), so their rates stay with FA-05 (9).

### 3.6 Names and grammar (F7; amends FA-04 4.6, 12.2)

- **Emblems once a world**: in the order name loop (stream 154, keys (o, t, 0) and (o, t, 1)), attempts t = 0 .. 15 also reject an attempt whose emblem equals the emblem of any earlier order of the world (any state); attempts t = 16 .. 31 run without that test (the built loop); the fatal message after t = 31 is unchanged. The built fallbacks (the " of " and " at " place forms, then the numerals) run over attempts 16 to 31 only; an attempt of 0 to 15 rejected for its emblem is never a fallback stem (I-1, T-A5, accepted by L-B2). Seat names (stream 155) use the order's emblem as built. The world critic found no order name repeated inside a world in sixteen worlds.
- **141**: `{order} {telling?opened a chapter house in|found welcome in|came to} {settlement} of {civilization}, where {god} was worshipped.` (no verb that agrees with a plural name).
- **140**: 3.7 (no `{fit?the hero|the champion}` after a figure's display name, which may end in an epithet).

### 3.7 Masters (F8; amends FA-04 8, 12.1, 12.2)

Kind 140 gains the role **`former`** (seq 4, figure, 1-1: `masters_[o]`, the master whose vacancy this fills; always set, since a founding sets it) and the value **`vacancy`** (seq 3, 0 to 3) from the 140's cause: 0 a `figure_died`; 1 any other death (`fell_in_battle`, `hero_slain`, or another kind returned by `figure_death_event`); 2 an `exiled`; 3 the order's 136 (FA-04 8's last fallback). The cause is read as built (the old master's death event, else its latest `exiled`, else the 136), and the kind of that cause decides (T-A8). The mapping exists twice, in `orders.cpp` and in O11 of `order_checks.cpp` (audit A1). Template: `{vacancy?After the death of |After the fall of |After the exile of |When the mastery passed from }{former}, {figure}, {fit?a hero|a champion} of {civilization}, {telling?took up the mastery of|was raised to the mastery of|swore the oath as master of} {order}.` Sample: `After the fall of Minfa the Gravewarden, Orrel, a hero of the Kingdom of Harl, took up the mastery of the Order of the Grey Tower.`

## 4. The pantheon's ordering fix (L-O10; amends P5-08 6.10 and 6 item 3, P5-11b 4.1 S)

**The defect.** A realm that ends in conflict's T6 of year Y is read by the pantheon only at its T4 of Y + 1 (`read_log`, then `endings`). Artifacts' dark deed of suppression (`deed_suppress`, P5-11b deed 5) runs in T3 of Y + 1, before that T4. When the suppressing realm c holds the only other `cult_in` row of the fallen realm's cult k, the suppression sees two realms (`cult_realms(k)` = 2, so `last` is false), closes c's row and ends c's temples with code 8; the T4 then closes the fallen realm's row and ends k with code 2 and the fall's event of year Y, so temples end after their cult's ending (witness: `artifacts-small-a` seed 1 at 512 at 0.39.0, fa12, si44 and si47).

**The order.** Every pantheon entry point called from outside the pantheon's own pass that can end a temple or a cult first applies the realm ends that the log holds past the pantheon's end cursor. Today that is `deed_suppress` only; `suppress_target` stays const and unchanged (the target among c's own rows does not depend on another realm's end).

```
apply_realm_ends(ctx):              // P5-08 6.10, no draw
  for e = end_cursor_ .. ctx.last_event_id(), ascending:
      if kind(e) is civ_ended, civ_conquered or vassal_absorbed (as read_log):
          ended_realms_ += (its civilization, or vassal for 127, e);  drop_next_ += that civilization
  end_cursor_ = ctx.last_event_id() + 1
  endings(ctx)                       // closes cult_in and faith_of rows, ends a cult left with no realm (code 2), its temples 7
```

`read_log` and `finish` collect realm ends only from events at or after `end_cursor_` and advance it the same way; the regard deeds of those events are still read by `read_log` from `cursor_` as built.

**As built (I-3, lead ruling L-B1).** `apply_realm_ends` does not add the realms to `drop_next_` directly: they wait in `drop_later_` and join `drop_next_` at the start of the pantheon's next pass, after that pass's own drop. So a fallen realm's god-regard pairs drop at the pass after the pantheon's next pass, with 0.40.0's timing, as when `read_log` reads the ending. Read literally, the pseudocode above would drop them at the start of the very next pass, before `read_log` reads that pass's deed events, which could add a pair for the ended realm that is never dropped. The test writer's T-A7 read it literally; L-B1 ruled for I-3 and `p5_08_pantheon_reference.py` follows it (`drop_later`). `apply_realm_ends` runs the whole of `endings`, the temple sweep of P5-11 6.13 included (T-A7). The deed choice (`artifacts_deed.cpp`) judges a suppression before `deed_suppress` applies pending realm ends; this is safe because `suppress_target` reads only the corrupted realm's own rows and that realm is alive (audit A3). In the witness the fall is applied first, `cult_realms(k)` is 1 at the suppression, so `last` is true: the cult hides at a sanctum (the `hist.pantheon.hide` draw, now made) or ends by the suppression with code 1, and its temples end with code 8 and the suppression's event, never after their cult. P5-08 6 holds: a cult ended by its realms' fall ends its temples with code 7 and that fall's event.

**The exemption L-O10** is removed from P5-08 invariant 8 in `worldgen/tests/history/p5_08_checks.hpp` and `worldgen/tests/reference/p5_08_pantheon_reference.py` (the only copies), and the replay of 14.3 must show no temple ended after its cult in any world of the sweeps. As built: the witness passes with no exemption in `-artifacts-p511a-property-a` and every pantheon property entry, and OB8 is 0 in 200 default worlds (10.1). The engineer traced the witness on 0.40.0 (e930 `civ_conquered` in 3030, e937 `cult_suppressed` in 3031, si44 and si47 ended by e937 after fa12 ended by e930; impl notes).

## 5. Audit D-A2 (no world change)

`hunt_founder` fails with `history: orders: hunt founder of fit 0` when its loop meets the ruler fit (unreachable with data that passed `orders_founder`). The test-seam constructor `OrdersSubsystem(PeoplesSubsystem&, OrdersTuning, std::vector<OrderCultureForms>)` applies the data checks of FA-04 11.3 to the tuning it is given and fails with the same message text (`history: orders: orders founders hunt word ruler is unknown`), so no path reaches the loop with `ruler`. As built the seam applies the one data check that can reach `hunt_founder` with the ruler fit (`ruler` in `founders.hunt`); the other checks of `orders_founder` work on words, which the seam does not have (I-5).

## 6. Invariants (every seed; property tests and `check-world --replay`)

FA-04 16's invariants hold, with these changes and additions:

1. **Term** (replayed): every battle's win chance is 1.3's with 1.2's lists; with the four fields of 7.1 at 0, or `enabled` 0, every battle (kind, participants, values, causes, outcome) equals the same world built with `set_orders(nullptr)`.
2. **Cites**: every cause of kind 136 or 139 of a battle (kinds 22, 23, 71 and 85) is the service event of an order then serving the battle's `winner` (its `serves` row opened by that event, in force at the battle by event ids), founded by an event with a smaller id than the battle, whose seat in force at the battle (a kind 9 site with origin event < battle and no ending event < battle, T-A11) lies in the battle's region or a neighbour. Conversely (replay only) every order on the winning side's list is cited.
3. **Decisive**: every 137 with `decisive` 1 has `won` 1 and cites a battle that cites the order's service event; replayed, its side's term was decisive by 1.4.
4. **137 written only when it mattered**: every 137 has `decisive` 1 or `at_seat` 1; at most one 137 cites a given battle for a given `civilization`; at most one per (order, war) (FA-04 16 item 8).
5. **Bound**: T_c ≤ `side_battle_max`; each 137's `strength` ≤ `battle_permille` + `seat_battle_permille` + `master_battle_permille`, and `strength` ≥ `seat_battle_permille` + `battle_permille` when `at_seat` is 1 (replay; the reader checks only the range).
6. **`war`, `ruin`, `vacancy`, `former`** agree with 3.1, 3.3 and 3.7 (O7, O9, O11 below).
7. **New seats**: every seat opened by a 138 or 139 is in a town that was not exposed at its year whenever 3.4 item 1 or 2 found one (replay).
8. **Emblems**: no two orders of a world share an emblem unless the earlier attempts 0 to 15 of the later one all drew used emblems (replay).
9. **P5-08 invariant 8** holds with no exemption (4).
10. **Budget** (hard, FA-04 16 item 13): at most 150 order events in any default world; reported for the variants of 10.3, where the bound is now expected to hold too (validation F3 of FA-04). As measured: at most 53 in 200 default worlds and at most 101 (`civs4`) in the variants.
11. Every invariant of P5-02 to FA-04 holds as amended (10).
12. **I0**: with `zero`, the orders write no row, event or relation, draw none of streams 153 to 158, and every battle is as with `set_orders(nullptr)` (the list is empty).

# Part 3. Data, catalogue, report

## 7. Data and catalogue

### 7.1 `history.orders` (appended after `chapter_max`; required; `game/data/history/orders.toml`, both fixture roots, `p3_01_history_data.hpp`'s `ORDERS_TOML`)

| Field | Type | Shipped (calibrated, 10.2; r1's starting value) | Default (hand-made tuning) | Rule |
| --- | --- | --- | --- | --- |
| `battle_permille` | int(0, 500) | **108** (80) | 0 | 1.2 |
| `seat_battle_permille` | int(0, 500) | **95** (70) | 0 | 1.2 |
| `master_battle_permille` | int(0, 500) | **67** (50) | 0 | 1.2 |
| `side_battle_max` | int(0, 1000) | **270** (200) | 0 | 1.2 |

At the shipped values one order at its seat under a living master gives 108 + 95 + 67 = 270, the side's cap: at even odds p moves from 500 to 559 (1270 × 1000 div 2270), a win chance of 55.95%, inside the lead's limit of 6 points over 50% for Paul's "at even odds 50% becomes about 55%" (Q-FA-04a-1). A general's skill is 600 to 900 (`figures.toml`), so the cap is 30% to 45% of a general's weight. The cap is the binding term: no value set inside the limit moves the even-odds figure further. Fixture tunings `orders-small` and `orders-forced` are edits over the shipped values and take them; `zero` has `enabled` 0. The values are mirrored byte for byte in `worldgen/tests/data/geo/history/orders.toml`, `geo-small/history/orders.toml`, `p3_01_history_data.hpp`'s `ORDERS_TOML`, `fa_04a_api.hpp` (`battle_fields`), `fa_04a_checks.hpp` and `fa_04_orders_reference.py` (`BATTLE_FIELDS`). No new data check (the ranges suffice); 5's seam check is the existing `orders_founder` message.

### 7.2 Catalogue (appended values and role; no schema bump, R-g7)

| Kind | Appended | Range |
| --- | --- | --- |
| 136 `order_founded` | value 5 `war` | 0-3 |
| 137 `order_fought` | value 4 `decisive`; value 5 `strength` | 0-1; 0-1500 |
| 138 `order_seat_lost` | value 4 `ruin` | 0-6 |
| 140 `order_master` | role 4 `former` figure 1-1; value 3 `vacancy` | ; 0-3 |

`schema.md` section 6's rows of 136, 137, 138 and 140 gain them, and its changelog a "no schema change" row for 0.41.0 (done with r2; the lead's proposals entry at merge: "FA-04a: values and a role on kinds 136 to 140, no schema bump").

### 7.3 Templates (data, `history.report`; salience unchanged)

| Kind | Template (changes from FA-04 12.2 in 1 to 3.7) |
| --- | --- |
| 136 | FA-04's, with 3.1's `{war?...}` opener after `{record?...}` |
| 137 | `{order} {won?fought beside\|stood in vain with} {civilization} against {enemy}{master:under}{at_seat?, beneath the walls of its seat\|}{decisive?, and its charge turned the day\|}.` |
| 138 | 3.3 |
| 139 | `When {civilization} fell, {order} {outcome?kept its watch at\|left\|was disbanded at} {former}{outcome?\| for exile with \|}{host:all}{outcome?, where its oath is kept still\|\| and its oath was broken with its realm}.` |
| 140 | 3.7 |
| 141 | 3.6 |

Every role stays outside a choice word (O-R7). A two-word choice renders word 1 for value 1; longer ones index from 0 (P3-04 8.4).

## 8. Report v21 (amends FA-04 14.1, P3-07)

1. Header **`# worldgen history v21`** at both levels.
2. **`[orders]`**: each order line gains, after its masters and before its chapters, `; fought <n>[, decisive <d>]` when n > 0 (n its 137s, d those with `decisive` 1). The header line is unchanged.
3. **Summary pins**: 3.2.
4. **Chronicle**: the templates of 7.3.
5. **`[stats]`** (full; appended after `order_summary_pinned`, in this order): `orders_fought_at_seat` (137 with `at_seat` 1), `orders_fought_decisive` (137 with `decisive` 1), `battles_citing_orders` (battles, kinds 22, 23, 71 and 85, with a cause of kind 136 or 139), `order_seats_lost_by_ruin` (`<s1>/.../<s6>`, 138 by `ruin` 1 to 6). Printed always, zero when the catalogue lacks the values.
6. **Length**: default summary median at most **770** lines on each sample (FA-04: 704.5, 709.5; measured at 0.41.0: 701 and 706.5).

As built, `battles_citing_orders` counts the four battle kinds 22 `battle`, 23 `battle_at_pass`, 71 `allied_battle` and 85 `battle_led` (audit A5). FA-04's adapter keeps `SUMMARY_ORDER_PINNED` 6 for FA-04's formula vectors, and its world checks take 0.41.0's stats (integration reading 3).

Timeline, browser and markers: no change of API. The browser shows the new causes and roles through its generic event detail.

## 9. Deferred and not taken

| Item | Why | To |
| --- | --- | --- |
| Critic F6: dwarves found one order in 16 worlds | No rule singles out a race; dwarves found few border orders because they fight few great wars, and their horror and pass orders follow seals and passes. The per-race count is measured here (OB7, reported); a rule waits for FA-05's census | FA-05 |
| Critic F7, seat names: a holy order's seat is named by an emblem its name lacks | Taste; the `[orders]` line and the 136 link seat and order. A fix needs new culture forms | FA-05 critic |
| Critic F9: chapters only for holy orders, few, closing without an event | `order_god_across_realms` is 24% pooled, inside its band (FA-04 17.2); chapters of other charges are a new rule | FA-05 |
| Critic F5: fates rare | Every fate item is inside its census band (FA-04 17.2); only the wording changes (3.5) | FA-05 census |
| An order's term in sieges of its seat or in raids and hunts | Would move standing settlements, sacks and M4; Q-FA-04a-3 (Paul, 2026-12-08: leave out, as recommended) | later, if Paul asks |
| Betrayals of ended alliances, 23.7% pooled against 20% (20.9% with orders off); 22.7% at 0.41.0 | No alliance rule is touched here; the rise came from shifted draws, not a rule. Tuning it here would mix two calibrations. Reported (10.1) | FA-05 |
| Largest bloc 623 on seeds 0 to 99 against the soft 620; 656 on seeds 100 to 199 at 0.41.0 | As above; the hard bound holds | FA-05 |
| `p5_04_alliances_reference.py check-world` (schema 12; war rows opened by 123 and 128) | Not touched by this stage's rules | the next change to alliances, or FA-05 |
| Audit D-A1 (`-D_GLIBCXX_ASSERTIONS`) | Build engineer's | build engineer |

# Part 4. Targets, tests

## 10. Targets and calibration

### 10.1 Targets (1024 defaults; A = seeds 0-99, B = 100-199; the 0.39.0 values are those of FA-04 r3 17, which equal 0.40.0's)

Measured at 0.41.0 with the shipped values of 7.1 (`docs/reviews/fa-04a-orders-in-battle-validation.md` 4, which agrees with `docs/reviews/fa-04a-calibration.md` on every shared figure; same 200 worlds, zero errors).

| Target | Definition | Bound | 0.39.0 A / B / pooled | **0.41.0 measured A / B / pooled** | Result |
| --- | --- | --- | --- | --- | --- |
| OB1 | battles citing an order (`battles_citing_orders` over all battles of kinds 22, 23, 71 and 85), pooled | **reported; 22.0% as built** (L-B3; r1 expected 2% to 15%, written for a rule that cited only orders at their seat) | 0 (no rule) | 21.5 (1,897 of 8,835) / 22.5 (2,016 of 8,963) / **22.0** (3,913 of 17,798) | reported. The calibration's 53.9% used plain `battle` lines as denominator (audit A5) |
| OB2 | 137 per world | median at most 6 on each sample (was OR8, median at most 15) | 9.5 / 11 / 10 | 5 / 4 / 4 | pass |
| OB3 | worlds with a 137 with `decisive` 1 | at least 25% pooled | n/a | 28 / 34 / 31 (89 decisive of 1,161 137s) | pass |
| OB4 | sides with a term that won, over sides with a term (the reference's records of 1.6) | reported; expected 52% to 65% | n/a | 57.9% on seeds 10 to 29 (383 of 662 sides, 760 records, 17 decisive; validation); 63.4% on seeds 0 to 19 at r1's starting values (341 of 538; integration) | reported, inside the band. The test writer's 42% and 46% (T-A16) were `orders-small` fixture worlds at 512, whose orders sit where their realms defend |
| OB5 | order events per world, default | median at most 40; max at most 150 (hard) | 17 / 18.5 / 18; max 138 | 10 / 11 / 11; max 53 | pass |
| OB6 | order events in the variants of 10.3 | reported; at most 150 expected, `turbulent` included | `turbulent` 175, `civs4` 148 | most in a world: 512 19, 2048 35, `civs4` 101, `calm` 26, `turbulent` 50, `meddling` 29, `distant` 19, `goblin,orc` 3, `human` 3, span 2000 4, span 12000 34 (93 worlds) | pass |
| OB7 | per race: worlds where a realm of the race founded or served an order | reported (critic F6) | critic: dwarves 1 of 63 foundings in 16 worlds | of 200: elf 166, goblin 163, dwarf 48, faerie 18, human 0, orc 0 (serving adds no race) | reported; humans and orcs awaken after the founding window closes (validation F1; 17) |
| OB8 | temples ended after their cult's ending (P5-08 invariant 8, no exemption) | 0 in every world of the sweeps (hard) | exempted (L-O10) | 0 (of 15 ended cults in 200 worlds) | pass |
| Wars, median | | **23 to 28 each sample** (lead; FA-04 had 22 to 28) | 24 / 25 / 24 | 25 / 26 / 25 | pass |
| T16 repeated battles | | at most 2 per thousand pooled | 1.52 / 2.08 / 1.82 | 1.10 / 1.94 / 1.52 | pass |
| Standing settlements, median | | at least 81 | 82 / 88 / 84 | 83 / 88 / 84 | pass |
| Largest bloc | | soft 620 (reported, FA-05); hard: `bloc_over_800_years` 0 | 623, 0 / 600, 0 | 610, 0 / 656, 0 / 656, 0 | hard holds; soft missed on B, carried to FA-05 |
| M4, M4b | | at least 85 of 100; average at least 65, neither below 60 | 98, 80 / 98, 85 | 99, 82 / 98, 87 / 197, 84.5 | pass |
| OR1 orders, median / max | FA-04 17.1 | 3 to 8; at most 12 | | 3, 10 / 3, 11 / 3, 11 | pass |
| OR2 only the record order | | at most 10% | | 5 / 5 / 5 | pass |
| OR3 hero or champion founders | | at least 20% pooled | | 23.0 / 20.1 / 21.5 | pass |
| OR4 ruler founders | | at least 30% | | 77.0 / 79.9 / 78.5 | pass |
| OR5 worlds with border, pass, holy, horror, relic (%) | | border, holy, relic 10; pass 5; horror 2 | | 81, 5, 33, 6, 26 / 77, 9, 32, 9, 24 / 79, 7, 32.5, 7.5, 25 | pass |
| OR6 record after the close | | 0 | | 0 / 0 / 0 | pass |
| OR9 hero or champion master | | at least 30% | | 76 / 72 / 74 | pass |
| Census | FA-04 17.2 | FA-04's bands | 12, 6, 12.5, 19, 24, 74 | worlds in 200, pooled: an order in exile at the end 5.5%, keeping watch 3.5%, disbanded 10%, an order outliving its realm 8%, a 141 24%, a 138 68.5% (reported) | all in band; the fall follows the shifted draws and the term, no fate rule changed |
| CI1, AR8, GU1', GU2, GU6, GU7 | FA-04 17.3 | FA-04's bounds | FA-04 17.3 | CI1 76.5 / 74.6 / 75.6; AR8 278 / 252 / 278; GU1' 67.5 and GU2 52.0 pooled; GU6 2.9 pooled; GU7 median 93, max 201 | pass |
| RB1, RB2, OC1, OC2, DR1, DR2, RT1, SU1, SU2 | FA-04 17.3 | FA-04's bounds | FA-04 17.3 | RB1 18.8 and RB2 0 pooled (A alone 26.3); OC1 55.4, OC2 53.2; DR1 23.5, DR2 6.5, RT1 96.3; SU1 0, SU2 0 | pass |
| Betrayals (reported, carried) | ended alliances that end by betrayal | 20% pooled, carried to FA-05 | 25.2 / 22.3 / 23.7 | 20.4 / 24.9 / **22.7** (202 of 889) | miss, carried to FA-05 |
| Summary length | | median at most 770 each sample | 704.5 / 709.5 | 701 / 706.5 / 702.5 | pass |
| Timing | `generate` seed 0 1024 release, three runs | at most 3% over 0.40.0 (26.3 s) | 26.0 s at 0.39.0 | **26.32 s** processor time (26.34, 26.31, 26.32; wall 9.4 to 9.5 s) | pass |

### 10.2 Calibration (data only; a separate Sonnet agent; at most 6 sweeps on seeds 0-49, then A and B once; a miss is reported, not looped on)

Fields: the four of 7.1, inside their ranges. Order: (1) measure at the starting values; (2) if any guard (wars, T16, standing settlements, bloc hard bound, M4) breaks, halve all four fields and re-measure, at most twice; (3) if OB3 is below 25%, raise `seat_battle_permille` and `battle_permille` by half, keeping every guard, at most twice; (4) OB2 is ruled by the rule of 2, not by data. After each step every target of 8.1 is checked; a step that breaks one is undone and reported. Betrayals and the soft bloc are reported, never tuned here.

**As run** (`docs/reviews/fa-04a-calibration.md`; two of the six sweeps). The lead set a limit over step 3: no value set may move the win chance at even odds by more than 6 points, which with one multiplier per side means T ≤ 272. Sweep 1 at the starting values (80, 70, 50, 200; even odds 54.5%) kept every guard, so step 2 did not apply, and gave OB3 16% (8 of 50 worlds). Step 3 then raised all four fields by 35% in proportion (cap 270, 55.95%) in place of by half (cap 300, 56.5%, over the limit); sweep 2 gave OB3 24% on seeds 0 to 49 with every guard kept, and 31% pooled on A and B. No third sweep: the cap is the binding term. A decisive 137 is rare by construction: a term of at most 270 moves p by at most about 6 points at even odds, and a decisive part gives no 137 when its order already has one for that war (2).

### 10.3 Variants

As FA-04 17.5 (ten worlds a set; five at 2048 and span 2000; three at span 12000): each passes FA-04's OR0, the invariants of 6 and both readers; OB6 is reported per set. As run: 93 worlds, generation and both report levels with exit 0; OB6 above.

## 11. Reader checks (amend FA-04 13.2; `order_tables_problem`, both readers, the same first error)

| # | Change | Reason text |
| --- | --- | --- |
| O7 | adds: `war` as 3.1 from its cause and `record` | as built |
| O8 | replaces "no other 137 of the order cites a battle of the same war" by 6 item 4 in full, and adds: `decisive` 1 implies `won` 1 | as built |
| O9 | adds: `ruin` = the `settlement.ending` of `former`'s settlement when `how` is 0, else 0 | as built |
| O11 | adds: `former` is the order's previous master (the 136's `founder` or the `figure` of the order's latest earlier 140); `vacancy` agrees with the 140's cause kind as 3.7 | as built |
| **O14** (new) | 6 item 2's first sentence, for every battle cause of kind 136 or 139 | `battle e<id> cites order fa<k> that did not fight beside its winner` |

**As built.** The new conditions of O7, O8, O9 and O11 use FA-04's messages for those rows and run in FA-04's order (T-A10); they run only when the event has the new value (`value` returns -1 otherwise), so a reader given an older catalogue keeps the FA-04 checks (I-9; the reference was changed to the same rule in integration, reading 1, after it failed on H29's FA-04 catalogue). O8 also refuses a second 137 of a battle side (T-A10). O9 on a fixture's fourteen-column settlement row uses the derived ending (T-A10). O14 has the prefix of the event row (`corrupt table 'event': row <b>: `) and reads its neighbours from table `region_border` in both directions: `OrderTables` gains `borders`, read by both history readers with `db::read_region_border_rows` (I-4). In the C++ (`order_checks.cpp`) O14 runs after O7 to O12 and before O13 (I-4); the reference (`fa_04_orders_reference.py` `reader_problems`) runs it after O13, as T-A10 reads it. The two orders differ only on a world that fails both O13 and O14; the difference is open (17).

**Amended older checks**: every check or reference that lists the cause kinds a battle may cite (P5-04a's arms, P5-11's relic and divine acts, P5-11a's Butcher; the test writer greps `p5_04a_checks.hpp`, `p5_11_*`, `p5_11a_*` and the references) admits kinds 136 and 139; P5-08 invariant 8 loses L-O10 (4).

## 12. Amendments

| Spec | Section | What |
| --- | --- | --- |
| P3-06 | 7.3 item 3 | the win chance of 1.3 |
| P5-06 | 7.6 | one multiplier per side with the order term (1.3) |
| P5-08 | 6.10, invariant 8 | `apply_realm_ends` before a deed's suppression; no exemption (4) |
| P5-11b | 4.1 S | `deed_suppress` applies the realm ends first (4) |
| FA-04 | 2.4, 3.4, 5.2, 4.6, 6.2, 7, 8, 12, 13.2, 14.1, 16, 17, 19.4, 23 L-O10, 26 | pointers to 1 to 11 |
| `schema.md` | 6 | 7.2 |

As applied with r2 (2026-12-08): P3-06, P5-06, P5-08, P5-11b and FA-04 each carry a dated amendment note after their status paragraph that points here and states the changed rule; their sections are not rewritten. `schema.md` section 6's rows of 136, 137, 138 and 140 hold the appended values and role, and its changelog has a "no schema change" row for 0.41.0.

## 13. Determinism notes (for the auditor)

- No new stream and no new draw site but the reused stream 154 keys t = 16 .. 31 (already in its range); 1.4's decisiveness reuses the battle's u. The pantheon fix makes the existing `hist.pantheon.hide` draw (key (k, 0, 0)) in cases where it was skipped; each (stream, year, key) is still drawn at most once (one suppression per cult and realm).
- `battle_terms` iterates `orders_` (an ordered map) and returns ids by value; conflict sums in that order; `order_parts_` is appended in battle order. Orders read it by battle id past `parts_seen_`.
- The orders' state read by conflict is that of the orders' last pass (1.7); the figures' state that of figures' last pass. Fixed subsystem and step order, no thread, no pointer order.
- 1.3: products bounded as built (forces < 2^40, multipliers ≤ 4000).
- Exposure (3.4) reads `wars()` (append-only, A4 of FA-04's audit) and region ownership; integer comparisons only.
- `apply_realm_ends` scans the log in ascending id with its own cursor; `read_log`'s regard pass is unchanged.
- Report text is from stored rows, integers and ordered lists (part of the cross-platform contract).

## 14. Tests required

### 14.1 Shards (new entries only; nothing added to an existing entry; FA-04 19.1's sizes)

| Entry | Files |
| --- | --- |
| `worldgen-tests-orders-fa04a` | `history_orders_fa04a_test.cpp`: golden vectors and lines, the spec's worked figures, data, the seam of 5, templates and catalogue, reader O7, O8, O9, O11, O14, H30, the pantheon witness, battles and 137s on rows |
| `worldgen-tests-orders-fa04a-property-a` | `history_orders_fa04a_property_a_test.cpp`: `orders-small` seeds 0-9 and `orders-forced` 0 at 512 with the golden stats, `zero` (I0, 6 item 12), the four fields at 0 against the world without the view (6 item 1), resume |
| `worldgen-tests-orders-fa04a-property-b` | `history_orders_fa04a_property_b_test.cpp`: shipped seeds 0-9 at 512 (budget), threads |
| `worldgen-tests-slow-orders-fa04a` | the slow suite `orders-fa04a-slow` of the property-b file: shipped seeds 0-19 at 1024 with the golden cases, `turbulent` and `civs4` seeds 0-4 at 1024 (OB6 reported) |

As built: 120 default entries and 35 slow. Nothing was added to an existing entry; the removal of L-O10 edits `p5_08_checks.hpp` (used by the `-pantheon*` entries) and the battle-cause check of `p3_06_conflict_support.hpp` admits kinds 136 and 139, both headers of existing entries with no case added. Support headers: adapter `fa_04a_api.hpp` with `fa_04a_api_impl.hpp` (the integration calls, `hunt_seam_message`; switch `UNMAPPED_FA04A_API`, defined), checks `fa_04a_checks.hpp` (`fa04a_f`, the port of the vectors; `fa04a_check`: O7 to O14, `violations`, `stats_041`, `summary_pins`, `fought_part`), `fa_04a_property_common.hpp` (one world's checks: FA-04's and the earlier stages', then FA-04a's and P5-08 invariant 8). Times in validation: `-orders-fa04a-property-a` 699 s on `linux-gcc-debug` (the longest debug entry), `-slow-orders-fa04a` 857 s on `linux-gcc-release`; every entry under its 3,600 s timeout.

### 14.2 Required tests

1. **Data**: the four fields (bounds, absence, the shipped values); the test seam refusing `ruler` in `founders.hunt` (5).
2. **Term**: 1.2's list for each condition (state, earlier step, seat held and not held, town and wild seat, region and neighbour and neither, master alive, exiled, none); b(o) per case; T capped; `side_battle_max` 0.
3. **Win chance**: 1.3 against the built formulas with every term 0 (led and unled, at a pass, allied); both sides with terms; generals and borne arms with terms; the exact floors.
4. **Decisive**: u at the edges of [p'_W, p) for x and for y; a loser never decisive.
5. **Cites**: the winner's orders cited (136 and a 139 exile service event), the loser's not; sorted and unique with arms, relic, divine and Butcher causes.
6. **137 rule**: one per battle side, the largest strength then smallest id, `at_seat` without decisive, decisive without `at_seat`, neither (no line), (order, war) once, S changed between the battle and the pass (no line), Q4 budget, no 137 in E - 1's T6.
7. **Seat choice**: exposed and not exposed by region and by neighbour; each fallback of 3.4; exile and rebuild.
8. **Emblems**: a used emblem rejected at t ≤ 15, accepted at t ≥ 16.
9. **Templates**: 136 at each `war`; 137 at each `won`, `at_seat`, `decisive`; 138 at each `how` and `ruin`; 139 at each `outcome`; 140 at each `vacancy` and `fit`; 141 at each `telling`.
10. **Pantheon fix**: a hand-made state with a realm ended in T6 and a deed suppression in T3 of the next year: the cult ends by the suppression (or hides), every temple ends with 8 and the suppression's event, never after the cult; without a pending end the built behaviour; `finish` unaffected.
11. **D-A2**: `hunt_founder` fatal on fit 0 (through the seam with checks off is impossible: the seam test asserts the refusal).
12. **Reader**: O7, O8, O9, O11 and O14 on corrupt copies of an `orders-forced` world, exact messages, both readers the same first error.
13. **Report v21** on fixture **H30** (`worldgen/tests/data/history-report/h30-v21.toml` and `.expected.txt`, from `fa_04a_h30_fixture.py`, built from H29): a decisive 137, an at-seat 137, a battle citing an order, each `war`, a `ruin`, a 140 of each `vacancy`, the pins, the order line's `fought`, the stats; both levels.
14. **Property** (14.1's seeds): the invariants of 6 and FA-04 16; resume (P3-04 16.3) with an order's term in a battle and an unread record across the resume point; I0 and 6 item 1 (fields 0 equal `set_orders(nullptr)`).

**As built.** Items 2 to 6 and 10 need test seams the spec does not name (a hand-made conflict or pantheon state); they are covered by the formula vectors (arithmetic), the rows checks on generated worlds, the witness world of 4 (`artifacts-small-a` seed 1 at 512) and the reference's whole-world replay, which compares every history table; the C++ cases say "not testable" where a seam is missing (T-A12, accepted by L-B2). Item 14's resume restarts from a chronology world only (P3-04 16.3), so no record of 1.6 can straddle a resume point; the test compares the resumed world with the generated one on worlds whose battles cite orders (T-A9). H30 is built from H29, whose realms have one living hero (f247 of c9), so its four 140s all name f247, the first with `former` f254 and the others with `former` f247 equal to `figure`; O11 refuses neither, and the C++ readers accept H30 (T-A15, accepted by L-B2). H30's battle cites the war e1921, which ended in 6130 (rows only). H29 keeps FA-04's catalogue rows and its expected file lists the v21 lines; `history_orders_report_test.cpp` checks both pin rules, FA-04's 6 and FA-04a's 12 (integration reading 2). A defect of the first test text (a corrupting statement naming the column `entity` for `entity_id`) was fixed in integration (reading 5).

### 14.3 Reference and goldens

- `fa_04_orders_reference.py` learns this stage behind `use_041()` (as FA-03a's `use_038()`): 1.2 to 1.6 in the Python chain, with `p3_conflict_reference.py`'s battle reading the orders' view (attached by `fa_04a_serve.attach_orders`, which installs the orders after the guilds and gives conflict the view), 2, 3.1 to 3.7, the catalogue rows, the templates, O14 and the amended checks. `p5_08_pantheon_reference.py` learns 4 and drops L-O10. `fa_04a_serve.py` runs the older references at 0.41.0; `p3_data_reference.py` (0.41.0, the four fields), `p3_report_reference.py` (v21) follow.
- `check-world --tuning shipped --replay` compares every history table with the file: 0 differences on shipped seeds 0-19 at 1024, 0-9 at 512 and the fixture worlds before the merge (validation widens it to 0-39 at 1024). **As run**: integration, 0 differences and 0 problems on default seeds 0 to 9 at 512 and 0 to 9 at 1024 in the first round (nothing to reconcile), and `selfcheck --version 0.41.0` (the replay from geography with every rows check) 0 problems on seeds 0 to 19 at 1024; validation, after calibration, **0 differences and 0 problems on seeds 10 to 29 at 1024** (20 worlds) and `selfcheck` 0 problems on the same. The 13 report inputs of `p3_report_reference.py --version 0.41.0 build-inputs` equal the C++ worlds table for table, and the C++ report equals the reference's at both levels on all 13. `self-test` of `fa_04_orders_reference.py`: 108 checks (66 at 0.39.0, 42 at 0.41.0), 0 failures.
- As built the reference's switch is `use_041()` in `fa_04_orders_reference.py` (FA-04's constants kept as `*_039`; `check-world` switches by the world's `generator_version`), with `fa_04a_serve.py` (`use_041()` for the whole chain, `attach_orders`, `fa_04a_serve.py MODULE ARGS`) and `fa_04a_h30_fixture.py`. `p3_data_reference.py` (0.41.0: `KINDS_041`, `strip_041`, `content_hash_041`), `p3_report_reference.py` (v21, `use_version("0.41.0")`), `p4_markers_reference.py` and `p4_browser_reference.py` (`--version 0.41.0`) and `p5_11b_dark_deed_reference.py` (deed 5 calls `apply_realm_ends`) follow.
- **Golden file** `worldgen/tests/golden/fa-04a-orders.txt` from the reference: formula vectors (1.2's b(o), 1.3's p with and without terms, 1.4's decisive at the band edges, 3.4's seat choice, 3.6's emblem loop, 3.7's vacancy), the catalogue and template lines, and world cases `orders-small` seeds 0-4, `orders-forced` 0, `zero` 0 at 512 and shipped seeds 0 and 1 at 1024 with the battles citing orders, the 137 to 140 values and `table history`. `fa-04-orders.txt` and every world golden are re-recorded once from their references after the cross-preset comparison (generator 0.41.0, report v21); `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `p1-07-identity.txt` (its geography lines) must not move.
- **As recorded.** `fa-04a-orders.txt` holds 15 formula vectors, the fields, kind and template lines, the stats keys and the nine world cases (from `golden-041 --inputs DIR --data game/data`); it was re-run after calibration from the references. `fa-04-orders.txt` at 0.41.0 keeps FA-04's vectors, kinds and template lines and only its world lines move (T-A14). Re-recorded from the references (never from C++): `p3-01-data` (content hashes of the data roots), `p3-04-engine`, `p3-05-peoples`, `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`, `fa-04-orders`, `fa-04a-orders`, H29's expected file and the claim-note hashes of `history_report_v3_test.cpp`. Unchanged: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `fa-01a-vassalage.txt`, `fa-03a-guilds.txt`. One test expectation moved with the world: `history_monsters_golden_test.cpp` no longer expects a `ymrach` among the `monsters-small` fixtures (the kind is still witnessed by two world cases of `p5-02-monsters.txt`). **`p1-07-identity.txt`** (integration reading 4): its header says it is never re-recorded from a later generator, so since 0.41.0 `cli_p1_07_identity_test.cpp` compares the schema, every layer, the geography tables and the chronology's tables (age, biome, climate, culture, god, pass, race, race_biome, region, region_biome, region_border) byte for byte, and of the history tables only their presence, which FA-04a changes by design. All kept lines match. The world-hash files `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the no-data hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp` were recorded by validation after the cross-preset comparison (all nineteen cases identical on five Linux presets; Windows in CI); they move because the content hash of the shipped data moved with the four fields.
- **Hash case** (lead ruling L-B4, in place of r1's twentieth case `fa-orders-exile-end-1024`; the list stays at **nineteen** cases). `fa-orders-exile-1024` is re-picked to **seed 255** at 1024 (the old seed 60 held no exile at the end); `tools/ci/world-hashes.sh` has the seed and a comment. r1's rule could not be met: in default seeds 0 to 299 at 1024 twenty worlds hold an order in exile at the end and sixteen a record founding, and none holds both, since a record founding exists only where no other order was founded (FA-04 4.4). Among the twelve seeds that hold an exile, a battle citing an order and a decisive 137 (the lowest is 87), the lead asked for the richest. Seed 255 holds eight orders (border 5, holy 1, relic 2; seven founded by a ruler, one by a hero); at the end five serving, one in exile, one keeping watch, one disbanded; 27 `order_fought`, 3 decisive; 86 battles citing an order; seats lost (138) with both outcomes and `how` 0 and 1; masters (140); a chapter (141); bereft orders (139) with outcomes 0 and 1; 59 order events; a summary of 782 lines. It holds no record founding and no wild seat (none in 300 worlds with an exile), which stay with the fixtures and the replay (17). SHA-256 of the world file `a5ea7d248676382cf7bafb0f68337e37557b0edecee44038e875b9159a564d52`.

### 14.4 Viewer (viewer engineer; no viewer code change expected)

- Check worlds: world bytes change, so `gdext/scripts/scan_check_worlds.sh` re-picks the seeds of O0 to O4, G0 to G2, M12 and the others if a witness is lost (FA-04 14.4's list); `gdext-terrain-check` keeps seed 43 and must stay green.
- New check **O5** (`--expect-order-battle`): the first battle citing an order: its event detail lists the order's service event as a cause link; following it selects the order; the order's events include its 137 with `decisive` 1 when the world has one (rendered text from the library). B20 and B21 unchanged (kinds 132 to 141).

**As built.** The headless check has the new check O5 with the option `--expect-order-battle`, and `scan_check_worlds.sh` reports the items `battle` and `decisive`. The check worlds at 512 are three history worlds: seed **81** (main; the library check M12, O0, O2, O3, O5), seed **85** (depths and vassal; M13 to M15, V0, V1, O4) and seed **282** (pantheon; M16 to M18, B16, G0 to G2, O1). `gdext-terrain-check` keeps seed 43; its check T91 now requires the whole 1 km square of the peace cell to be free of corruption (measured 0.1% of 4,976 trees).

## 15. Readings (for the lead's proposals entry "Factions: FA-04a orders in battle")

- **A-R1** The term weighs in the win chance only, as a general's skill (1.1).
- **A-R2** Principals only; both sides may have terms; an exile fights for its host; a watch fights no battle (1.1).
- **A-R3** A seat that would be lost at the next pass gives no term (1.2 item 3).
- **A-R4** Conflict records each term's part; the orders write the 137 at their next pass (1.6, 2); no same-step cycle (1.7).
- **A-R5** A battle cites the winner's orders by their service events, never the loser's (1.5).
- **A-R6** A 137 only when the order's part mattered, one per battle side (2).
- **A-R7** The pantheon applies pending realm ends before a deed's suppression (4).
- **A-R8** Betrayals and the soft bloc stay with FA-05 (9).

Lead rulings on the build (`docs/reviews/fa-04a-integration-notes.md` and the lead's brief for r2):

- **L-B1** The engineer's I-3 stands against the test writer's T-A7: realms ended by `apply_realm_ends` drop their god-regard pairs with 0.40.0's timing (through `drop_later_`); the reference follows (4).
- **L-B2** The test readings T-A5 (3.6), T-A6 (3.4), T-A12 (14.2) and T-A15 (H30) are accepted as written; no C++ change was needed.
- **L-B3** OB1 is accepted as built at 22.0% pooled over all four battle kinds and restated from "expected 2% to 15%" to "reported; 22.0% as built" (10.1). The calibration's 53.9% used a wrong denominator (audit A5).
- **L-B4** The hash case `fa-orders-exile-1024` is re-picked to seed 255 in place of a twentieth case; the list stays at nineteen (14.3).
- The wars band is 23 to 28 on each sample (10.1).

Readings not listed elsewhere: T-A16 (OB4 low in the fixture worlds) is answered by the measurement of 10.1. Of the test writer's two unsettled ambiguities, the 138 sentence with `how` 0 and `ruin` 0 is never produced (I-2 gives 5 to a fallen town with no ruin event), and "exiled" in 14.2 item 2 is a master of status 2, which gives no master term (1.2).

## 16. Questions for Paul

**Answered.** Paul, 2026-12-08: "I accept all four recommendations". The build follows each recommendation: win chance only, at the values of 7.1 (Q-FA-04a-1); a 137 only when the order mattered (Q-FA-04a-2); no siege effect (Q-FA-04a-3); principals only (Q-FA-04a-4). The text below is r1's.

Each with the recommendation and the interim choice this stage builds on, so nobody waits.

- **Q-FA-04a-1. How large is an order's benefit?** As specified, an order near its seat makes its realm likelier to win a battle there, at most about a quarter of a great general's weight (at even odds 50% becomes about 55%), and only the win chance: no fewer dead, no stronger walls. **Recommendation:** accept; larger effects move the war calibration of FA-01. Alternative: also fewer dead for the order's side. *Interim: win chance only, at the starting values of 7.1 as calibrated.*
- **Q-FA-04a-2. Fewer battle lines.** As specified, the chronicle shows an order at a battle only when it turned the day or fought at its own seat, one line per side (about a third of today's lines); other battles show the order only as a cause of the victory. **Recommendation:** accept. Alternative: every battle near the seat, grouped. *Interim: only when it mattered.*
- **Q-FA-04a-3. Orders defending their seat town in a siege.** Not in this stage: a garrison bonus would move sacks and standing settlements. **Recommendation:** leave out unless you want orders to hold towns. *Interim: no siege effect.*
- **Q-FA-04a-4. Orders of an ally.** As specified, only the orders of the two principal realms fight; an ally's orders stay home. **Recommendation:** accept (simpler, bounded). Alternative: an ally's orders near the field add their term. *Interim: principals only.*

## 17. Open after FA-04a (for FA-05 or the next change to orders)

**Audit advisories** (`docs/reviews/fa-04a-orders-in-battle-audit.md`):
1. A1: the vacancy mapping exists twice (`orders.cpp` and O11 in `order_checks.cpp`); a shared helper in `orders.hpp` would remove the risk.
2. A2: `fought` rescans the whole of `order_parts_` each pass to find the unread tail; keep an index or use `lower_bound` on `battle` (cost only).
3. A3: the deed choice judges a suppression before `deed_suppress` applies pending realm ends, safe only while `suppress_target` reads the corrupted realm's own rows and that realm is alive; a comment or an earlier `apply_realm_ends`.
4. A4: `exposed` rebuilds the foe set from `wars()` for every candidate town; compute it once per `new_seat_place` (cost only).

**Validation F1 (question for Paul, Q-FA-04a-5).** No human or orc realm founds or serves an order in 200 default worlds: humans awaken in years 4,932 to 5,006 and orcs in 5,543 to 5,637 at 1024, after the founding window closes at 800 per mille of history (year 4,800 of 6,000); only a record founding can come later. Orders belong to elves, goblins, dwarves and faeries only.

**Question for Paul, Q-FA-04a-6.** Should a hunt order, "sworn to hunt what preys on the realm", help in wars between realms? 117 of 395 cited battles in the critic's sixteen worlds cite a hunt order (critic F-A and note 2).

**The world critic's notes** (`docs/reviews/fa-04a-orders-in-battle-world-critic.md`, "For the stage close FA-05"):
1. A battle that cites an order says nothing of it in its text (395 cited battles against 106 137 lines); a tail clause would show the benefit.
2. A hunt order is cited in battles against realms (117 of 395 citations): restrict the term to border, pass, holy and relic orders, or word the hunt order's citations apart (Q-FA-04a-6).
3. `order_fought` needs a second variant: 102 of 106 end "beneath the walls of its seat", and the three `telling` values do not change the text.
4. A 137 is dated a year after its battle (106 of 106) and can follow a seat-loss line of a later siege; date it in the battle's year or say "that year".
5. Masters and seat losses are missing from the summary (0 of 15 masters, 2 of 41 seat losses); or name the master on the realm's `orders:` line.
6. 12 of 15 masteries open "After the death of"; the exile and fall variants are rare.
7. Dwarves found 2 orders in 16 worlds, none a pass or border order; the census should check a dwarven pass order.
8. The 139 template says "was" after plural names ("the Wardens of the Last Stand was disbanded").
9. One hero founds a guild and an order in the same year and town (seeds 0 and 105).
10. Fates stay rare (4 bereft lines in 16 worlds); left to FA-05's census.

**Carried targets.** Betrayals 22.7% pooled against 20%, and the largest bloc 656 on seeds 100 to 199 against the soft 620 (hard bound held in all 200 worlds), both to FA-05 (9, 10.1).

**Hash case.** `fa-orders-exile-1024` (seed 255) holds no record founding and no wild seat; no seed of 0 to 299 at 1024 holds both a record founding and an exile (14.3).

**Reader order.** The C++ runs O14 before O13 and the reference after it (11); a corrupt world failing both would give the two a different first error. To align at the next change to the order checks.

## Revision notes

- r2 (2026-12-08), as built: see "Changes since r1" at the top. Sources: `docs/reviews/fa-04a-impl-notes.md`, `fa-04a-tests-notes.md`, `fa-04a-integration-notes.md`, `fa-04a-calibration.md`, `fa-04a-orders-in-battle-audit.md`, `-validation.md`, `-world-critic.md`, `game/data/history/orders.toml`, the decided rows Q-FA-04a-1 to 4 of `docs/questions-for-paul.md` and the lead's rulings L-B1 to L-B4.
- r1 (2026-12-08): first text, from FA-04 r3 (2.4, 7, 12, 14, 16, 17, 19.4, 23, 26), the FA-04 world critic (F1 to F9), audit (D-A2), integration notes (L-O10), Q-FA-04-1 to 8, FA-00 3.4, P3-06 6 and 7.3, P5-06 7.6, and the code as built at 0.40.0 (`conflict_war.cpp`'s win chance and causes, `conflict.cpp`'s `strengthened`, `orders.cpp`'s `fought` and `hunt_founder`, `pantheon.cpp`'s `read_log` and `finish`, `pantheon_cults.cpp`'s `endings` and `suppress`).
