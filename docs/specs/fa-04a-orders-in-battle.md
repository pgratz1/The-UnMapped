# FA-04a Orders in battle, and order follow-ups

Status: **r1 (2026-12-08), for approval.** Written on `fa/04a-orders-in-battle` from Paul's answer to Q-FA-04-1 (2026-12-07: orders "should give some benefit in battles, etc."), FA-04 r3's open items (`docs/specs/fa-04-knightly-orders.md` 26, items 1 to 5), the world critic's notes on 0.39.0 (`docs/reviews/fa-04-knightly-orders-world-critic.md` F1 to F9), the audit's D-A2 (`docs/reviews/fa-04-knightly-orders-audit.md`), the lead ruling L-O10 (`docs/reviews/fa-04-integration-notes.md`) and FA-00 3.4. **Base: FA-04 as built, then P1-07** (generator 0.40.0, schema 20, history report v20; P1-07 left every history table byte-identical to 0.39.0, so every 0.39.0 measurement of FA-04 r3 17 is the 0.40.0 baseline). This stage gives generator **0.41.0**; **schema stays 20**; history report format **v21**; **158 streams** (no new stream).

**No schema version change.** No table or column is added. The change:
- adds one rule to conflict's battle (an order's term in the win chance, 1) through a new read-only view, and changes the orders' own rules (when a 137 is written, 2; the new-seat choice, 3.4; the emblem draw, 3.6);
- fixes a pantheon ordering defect (4), which changes world bytes;
- appends values to kinds 136, 137, 138 and 140 and one role to kind 140 (catalogue rows and `schema.md` section 6's code lists, no DDL: a role or value appended to an existing kind is a catalogue change with no schema bump, FA-03a's lead ruling R-g7);
- appends four required fields to `history.orders`;
- rewrites the templates of kinds 136 to 141 and parts of the history report (v21).

Normative text is here; FA-04 gets a pointer (12). "FA-04 7" means section 7 of FA-04 r3. Terms are FA-04 1's (S(o, Y), H(o), M(o, Y), battle, Q4, E, live, visible, cap(c), free town). Integer arithmetic only (int64, `div` floor division of non-negative values); keyed draws only; ordered containers only. Where the design is silent the simpler reading is taken and marked **simpler**.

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
2. o created in an earlier step than the battle's (`created_serial < ctx.serial()`, FA-04 3.2's rule, as FA-04 7 reads it);
3. its seat H(o) open, in region r, and **held**: for a town seat, its settlement standing and owned by c; for a wild seat, r owned by c (a seat that FA-04 6.2 would lose at the orders' next pass gives no term);
4. **near**: R = r, or R and r are neighbours (`GeoView::region(R).neighbours`, the test of FA-04 7 as built; the same pairs as `region_border`).

For each such o its **strength**

```
b(o) = battle_permille
     + (R = r                      ? seat_battle_permille   : 0)
     + (M(o, Y) != 0 and standing(M) = 1 ? master_battle_permille : 0)
```

M(o, Y) is the order's master read by `FigureView::brief` and `standing` at the battle (figures run after conflict, so the state is that of figures' last pass). An o with b(o) = 0 is left out; with `side_battle_max` = 0 the list is empty. Each entry also carries the event that opened o's `serves` row in force (its **service event**: the 136, or the 139 with `outcome` 1 that took it into exile) and `at_seat` (R = r).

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

With every term 0 this equals the built formula exactly (both the unled `battle_permille_of` and the led branch), so a world with the four fields of 7.1 at 0 has the 0.40.0 battles. `checked_mul` and `checked_add` as built; m ≤ 1000 + 1000 + 1000 + 1000.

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

For every entry of either side, conflict appends to `order_parts_` (in battle order, winner's side first, ascending faction id within a side) a record `{battle, war, civ, enemy, order, strength = b(o), at_seat, won, decisive}`. The record is a member, rebuilt by the resume replay as every member is (P3-04 16.3). Nothing else reads it.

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

`OrdersSubsystem` implements `OrderBattleView`. `stages/history.cpp` calls `conflict.set_orders(&orders)` after constructing the orders (as it sets figures on conflict). With `enabled` 0 the list is empty (I0, 6 item 12). The lint rules `history-member-held-reference` and `history-held-reference` apply: `battle_terms` returns by value; the orders copy `order_parts()` (or the tail they need) before their loop.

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

Then `parts_seen_` = the last battle read. So: **at most one 137 per battle side, at most one per order and war, and only when the order's part mattered**: its term turned the battle (`decisive` 1, always with `won` 1), or it fought at its own seat (`at_seat` 1, won or lost). Orders that fought without mattering leave their mark only as the battle's cause (1.5) when their side won. No draw.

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

Kind 138 gains the value **`ruin`** (seq 4, 0 to 6): with `how` 0, the code that `settlement.ending` holds for the seat's settlement (1 sacked, 2 overrun, 3 plague, 4 famine, 5 left, 6 fled; schema.md), computed by the function that writes that column; otherwise 0. Template: `{order} lost {former}{how?| to the enemy| with its land}{ruin?| when its town was sacked| when its town was overrun| when plague emptied its town| when famine emptied its town| when its town was left| when its people fled}{outcome?, and was disbanded|, and raised a new seat at }{site:all}.`

### 3.4 A new seat away from the front (F4; amends FA-04 5.2)

A town u of realm r is **exposed** at Y when u's region, or a neighbour of it, is owned by a civilization e such that a war of `ConflictSubsystem::wars()` with `open` true has r and e as its two principals. With `set_conflict` null no town is exposed.

5.2 becomes, for the new seat in realm r (rebuild in s, FA-04 6.2; exile in the host, 6.1 and 6.3's test "with a free town"):

1. cap(r) when it is a free town and not exposed;
2. else the most populous free town of r that is not exposed (then smallest id);
3. else cap(r) when it is a free town; else the most populous free town of r (the built rule);
4. else none.

No draw. The host test of FA-04 6.3 ("with a free town") is unchanged; only the choice of town changes.

### 3.5 The oath's fate (F5; amends FA-04 12.2)

Kind 139's template gains a closing clause by `outcome`: `{outcome?, where its oath is kept still|| and its oath was broken with its realm}` before the full stop (0 watch, 1 exile, 2 disbanded). No rule change: the census bands of the fates hold (FA-04 17.2), so their rates stay with FA-05 (9).

### 3.6 Names and grammar (F7; amends FA-04 4.6, 12.2)

- **Emblems once a world**: in the order name loop (stream 154, keys (o, t, 0) and (o, t, 1)), attempts t = 0 .. 15 also reject an attempt whose emblem equals the emblem of any earlier order of the world (any state); attempts t = 16 .. 31 run without that test (the built loop); the fatal message after t = 31 is unchanged. Seat names (stream 155) use the order's emblem as built.
- **141**: `{order} {telling?opened a chapter house in|found welcome in|came to} {settlement} of {civilization}, where {god} was worshipped.` (no verb that agrees with a plural name).
- **140**: 3.7 (no `{fit?the hero|the champion}` after a figure's display name, which may end in an epithet).

### 3.7 Masters (F8; amends FA-04 8, 12.1, 12.2)

Kind 140 gains the role **`former`** (seq 4, figure, 1-1: `masters_[o]`, the master whose vacancy this fills; always set, since a founding sets it) and the value **`vacancy`** (seq 3, 0 to 3) from the 140's cause: 0 a `figure_died`; 1 any other death (`fell_in_battle`, `hero_slain`, or another kind returned by `figure_death_event`); 2 an `exiled`; 3 the order's 136 (FA-04 8's last fallback). Template: `{vacancy?After the death of |After the fall of |After the exile of |When the mastery passed from }{former}, {figure}, {fit?a hero|a champion} of {civilization}, {telling?took up the mastery of|was raised to the mastery of|swore the oath as master of} {order}.` Sample: `After the fall of Minfa the Gravewarden, Orrel, a hero of the Kingdom of Harl, took up the mastery of the Order of the Grey Tower.`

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

`read_log` and `finish` collect realm ends only from events at or after `end_cursor_` and advance it the same way; the regard deeds of those events are still read by `read_log` from `cursor_` as built. In the witness the fall is applied first, `cult_realms(k)` is 1 at the suppression, so `last` is true: the cult hides at a sanctum (the `hist.pantheon.hide` draw, now made) or ends by the suppression with code 1, and its temples end with code 8 and the suppression's event, never after their cult. P5-08 6 holds: a cult ended by its realms' fall ends its temples with code 7 and that fall's event.

**The exemption L-O10** is removed from P5-08 invariant 8 in `worldgen/tests/history/p5_08_checks.hpp` and `worldgen/tests/reference/p5_08_pantheon_reference.py` (the only copies), and the replay of 14.3 must show no temple ended after its cult in any world of the sweeps.

## 5. Audit D-A2 (no world change)

`hunt_founder` fails with `history: orders: hunt founder of fit 0` when its loop meets the ruler fit (unreachable with data that passed `orders_founder`). The test-seam constructor `OrdersSubsystem(PeoplesSubsystem&, OrdersTuning, std::vector<OrderCultureForms>)` applies the data checks of FA-04 11.3 to the tuning it is given and fails with the same message text (`history: orders: orders founders hunt word ruler is unknown`), so no path reaches the loop with `ruler`.

## 6. Invariants (every seed; property tests and `check-world --replay`)

FA-04 16's invariants hold, with these changes and additions:

1. **Term** (replayed): every battle's win chance is 1.3's with 1.2's lists; with the four fields of 7.1 at 0, or `enabled` 0, every battle (kind, participants, values, causes, outcome) equals the same world built with `set_orders(nullptr)`.
2. **Cites**: every cause of a battle of kind 136 or 139 is the service event of an order then serving the battle's `winner` (its `serves` row opened by that event, in force at the battle by event ids), founded by an event with a smaller id than the battle, whose seat in force at the battle (a kind 9 site with origin event < battle and no ending event < battle) lies in the battle's region or a neighbour. Conversely (replay only) every order on the winning side's list is cited.
3. **Decisive**: every 137 with `decisive` 1 has `won` 1 and cites a battle that cites the order's service event; replayed, its side's term was decisive by 1.4.
4. **137 written only when it mattered**: every 137 has `decisive` 1 or `at_seat` 1; at most one 137 cites a given battle for a given `civilization`; at most one per (order, war) (FA-04 16 item 8).
5. **Bound**: T_c ≤ `side_battle_max`; each 137's `strength` ≤ `battle_permille` + `seat_battle_permille` + `master_battle_permille`, and `strength` ≥ `seat_battle_permille` + `battle_permille` when `at_seat` is 1 (replay; the reader checks only the range).
6. **`war`, `ruin`, `vacancy`, `former`** agree with 3.1, 3.3 and 3.7 (O7, O9, O11 below).
7. **New seats**: every seat opened by a 138 or 139 is in a town that was not exposed at its year whenever 3.4 item 1 or 2 found one (replay).
8. **Emblems**: no two orders of a world share an emblem unless the earlier attempts 0 to 15 of the later one all drew used emblems (replay).
9. **P5-08 invariant 8** holds with no exemption (4).
10. **Budget** (hard, FA-04 16 item 13): at most 150 order events in any default world; reported for the variants of 10.3, where the bound is now expected to hold too (validation F3 of FA-04).
11. Every invariant of P5-02 to FA-04 holds as amended (10).
12. **I0**: with `zero`, the orders write no row, event or relation, draw none of streams 153 to 158, and every battle is as with `set_orders(nullptr)` (the list is empty).

# Part 3. Data, catalogue, report

## 7. Data and catalogue

### 7.1 `history.orders` (appended after `chapter_max`; required; `game/data/history/orders.toml`, both fixture roots, `p3_01_history_data.hpp`'s `ORDERS_TOML`)

| Field | Type | Shipped (starting; calibrated by 10.2) | Default (hand-made tuning) | Rule |
| --- | --- | --- | --- | --- |
| `battle_permille` | int(0, 500) | 80 | 0 | 1.2 |
| `seat_battle_permille` | int(0, 500) | 70 | 0 | 1.2 |
| `master_battle_permille` | int(0, 500) | 50 | 0 | 1.2 |
| `side_battle_max` | int(0, 1000) | 200 | 0 | 1.2 |

At the starting values one order at its seat under a living master gives 200, the side's cap: at even odds p moves from 500 to 545 (1200 / 2200); a general's skill is 600 to 900 (`figures.toml`), so the term is a quarter to a third of a general's. Fixture tunings `orders-small` and `orders-forced` take the shipped values; `zero` has `enabled` 0. No new data check (the ranges suffice); 5's seam check is the existing `orders_founder` message.

### 7.2 Catalogue (appended values and role; no schema bump, R-g7)

| Kind | Appended | Range |
| --- | --- | --- |
| 136 `order_founded` | value 5 `war` | 0-3 |
| 137 `order_fought` | value 4 `decisive`; value 5 `strength` | 0-1; 0-1500 |
| 138 `order_seat_lost` | value 4 `ruin` | 0-6 |
| 140 `order_master` | role 4 `former` figure 1-1; value 3 `vacancy` | ; 0-3 |

`schema.md` section 6's rows of 136, 137, 138 and 140 gain them (the lead's proposals entry at merge: "FA-04a: values and a role on kinds 136 to 140, no schema bump").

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
6. **Length**: default summary median at most **770** lines on each sample (FA-04: 704.5, 709.5).

Timeline, browser and markers: no change of API. The browser shows the new causes and roles through its generic event detail.

## 9. Deferred and not taken

| Item | Why | To |
| --- | --- | --- |
| Critic F6: dwarves found one order in 16 worlds | No rule singles out a race; dwarves found few border orders because they fight few great wars, and their horror and pass orders follow seals and passes. The per-race count is measured here (OB7, reported); a rule waits for FA-05's census | FA-05 |
| Critic F7, seat names: a holy order's seat is named by an emblem its name lacks | Taste; the `[orders]` line and the 136 link seat and order. A fix needs new culture forms | FA-05 critic |
| Critic F9: chapters only for holy orders, few, closing without an event | `order_god_across_realms` is 24% pooled, inside its band (FA-04 17.2); chapters of other charges are a new rule | FA-05 |
| Critic F5: fates rare | Every fate item is inside its census band (FA-04 17.2); only the wording changes (3.5) | FA-05 census |
| An order's term in sieges of its seat or in raids and hunts | Would move standing settlements, sacks and M4; Q-FA-04a-3 | later, if Paul asks |
| Betrayals of ended alliances, 23.7% pooled against 20% (20.9% with orders off) | No alliance rule is touched here; the rise came from shifted draws, not a rule. Tuning it here would mix two calibrations. Reported (10.1) | FA-05 |
| Largest bloc 623 on seeds 0 to 99 against the soft 620 | As above; the hard bound holds | FA-05 |
| `p5_04_alliances_reference.py check-world` (schema 12; war rows opened by 123 and 128) | Not touched by this stage's rules | the next change to alliances, or FA-05 |
| Audit D-A1 (`-D_GLIBCXX_ASSERTIONS`) | Build engineer's | build engineer |

# Part 4. Targets, tests

## 10. Targets and calibration

### 10.1 Targets (1024 defaults; A = seeds 0-99, B = 100-199; the 0.39.0 values are those of FA-04 r3 17, which equal 0.40.0's)

| Target | Definition | Bound | 0.39.0 A / B / pooled |
| --- | --- | --- | --- |
| OB1 | battles citing an order (`battles_citing_orders` over all battles), pooled | reported; expected 2% to 15% | 0 (no rule) |
| OB2 | 137 per world | median at most 6 on each sample (was OR8, median at most 15) | 9.5 / 11 / 10 |
| OB3 | worlds with a 137 with `decisive` 1 | at least 25% pooled | n/a |
| OB4 | sides with a term that won, over sides with a term (from the property suite's counter of 1.6 records, or the replay) | reported; expected 52% to 65% | n/a |
| OB5 | order events per world, default | median at most 40; max at most 150 (hard) | 17 / 18.5 / 18; max 138 |
| OB6 | order events in the variants of 10.3 | reported; at most 150 expected, `turbulent` included | `turbulent` 175, `civs4` 148 |
| OB7 | per race: worlds where a realm of the race founded or served an order | reported (critic F6) | critic: dwarves 1 of 63 foundings in 16 worlds |
| OB8 | temples ended after their cult's ending (P5-08 invariant 8, no exemption) | 0 in every world of the sweeps (hard) | exempted (L-O10) |
| Wars, median | | 23 to 28 each sample (brief; FA-04 had 22 to 28) | 24 / 25 / 24 |
| T16 repeated battles | | at most 2 per thousand pooled | 1.52 / 2.08 / 1.82 |
| Standing settlements, median | | at least 81 | 82 / 88 / 84 |
| Largest bloc | | soft 620 (reported, FA-05); hard: `bloc_over_800_years` 0 | 623, 0 / 600, 0 |
| M4, M4b | | at least 85 of 100; average at least 65, neither below 60 | 98, 80 / 98, 85 |
| OR1 to OR7, OR9, OR10, OR12 | FA-04 17.1 | FA-04's bounds (OR8 replaced by OB2) | FA-04 17.1 |
| Census | FA-04 17.2 | FA-04's bands | FA-04 17.2 |
| CI1, AR8, GU1', GU2, GU6, GU7, RB1, RB2, OC1, OC2, DR1, DR2, RT1, SU1, SU2 | FA-04 17.3 | FA-04's bounds | FA-04 17.3 |
| Betrayals (reported, carried) | | 20% pooled, carried to FA-05 | 25.2 / 22.3 / 23.7 |
| Summary length | | median at most 770 each sample | 704.5 / 709.5 |
| Timing | `generate` seed 0 1024 release, three runs | at most 3% over 0.40.0 (26.3 s) | 26.0 s at 0.39.0 |

### 10.2 Calibration (data only; a separate Sonnet agent; at most 6 sweeps on seeds 0-49, then A and B once; a miss is reported, not looped on)

Fields: the four of 7.1, inside their ranges. Order: (1) measure at the starting values; (2) if any guard (wars, T16, standing settlements, bloc hard bound, M4) breaks, halve all four fields and re-measure, at most twice; (3) if OB3 is below 25%, raise `seat_battle_permille` and `battle_permille` by half, keeping every guard, at most twice; (4) OB2 is ruled by the rule of 2, not by data. After each step every target of 8.1 is checked; a step that breaks one is undone and reported. Betrayals and the soft bloc are reported, never tuned here.

### 10.3 Variants

As FA-04 17.5 (ten worlds a set; five at 2048 and span 2000; three at span 12000): each passes FA-04's OR0, the invariants of 6 and both readers; OB6 is reported per set.

## 11. Reader checks (amend FA-04 13.2; `order_tables_problem`, both readers, the same first error)

| # | Change | Reason text |
| --- | --- | --- |
| O7 | adds: `war` as 3.1 from its cause and `record` | as built |
| O8 | replaces "no other 137 of the order cites a battle of the same war" by 6 item 4 in full, and adds: `decisive` 1 implies `won` 1 | as built |
| O9 | adds: `ruin` = the `settlement.ending` of `former`'s settlement when `how` is 0, else 0 | as built |
| O11 | adds: `former` is the order's previous master (the 136's `founder` or the `figure` of the order's latest earlier 140); `vacancy` agrees with the 140's cause kind as 3.7 | as built |
| **O14** (new) | 6 item 2's first sentence, for every battle cause of kind 136 or 139 | `battle e<id> cites order fa<k> that did not fight beside its winner` |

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
| `worldgen-tests-orders-fa04a` | the FA-04a data, template, reader, report and unit files |
| `-orders-fa04a-property-a`, `-b` | the property file in two parts (`orders-small` seeds 0-9 at 512; shipped seeds 0-9 at 512) |
| `-slow-orders-fa04a` | shipped seeds 0-19 at 1024, and `turbulent` and `civs4` seeds 0-4 |

The removal of L-O10 edits `p5_08_checks.hpp` (used by the `-pantheon*` entries); no test case is added there. Adapter `fa_04a_api.hpp`, checks `fa_04a_checks.hpp`.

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

### 14.3 Reference and goldens

- `fa_04_orders_reference.py` learns this stage behind `use_041()` (as FA-03a's `use_038()`): 1.2 to 1.6 in the Python chain, with `p3_conflict_reference.py`'s battle reading the orders' view (attached by `fa_04a_serve.attach_orders`, which installs the orders after the guilds and gives conflict the view), 2, 3.1 to 3.7, the catalogue rows, the templates, O14 and the amended checks. `p5_08_pantheon_reference.py` learns 4 and drops L-O10. `fa_04a_serve.py` runs the older references at 0.41.0; `p3_data_reference.py` (0.41.0, the four fields), `p3_report_reference.py` (v21) follow.
- `check-world --tuning shipped --replay` compares every history table with the file: 0 differences on shipped seeds 0-19 at 1024, 0-9 at 512 and the fixture worlds before the merge (validation widens it to 0-39 at 1024).
- **Golden file** `worldgen/tests/golden/fa-04a-orders.txt` from the reference: formula vectors (1.2's b(o), 1.3's p with and without terms, 1.4's decisive at the band edges, 3.4's seat choice, 3.6's emblem loop, 3.7's vacancy), the catalogue and template lines, and world cases `orders-small` seeds 0-4, `orders-forced` 0, `zero` 0 at 512 and shipped seeds 0 and 1 at 1024 with the battles citing orders, the 137 to 140 values and `table history`. `fa-04-orders.txt` and every world golden are re-recorded once from their references after the cross-preset comparison (generator 0.41.0, report v21); `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `p1-07-identity.txt` (its geography lines) must not move.
- **Hash case**: `world-hashes.sh` gains the twentieth case **`fa-orders-exile-end-1024`** (FA-04 26 item 9). Rule for the validation specialist: the lowest default seed in 0 to 299 at 1024 whose history holds an order with status 4 at E, a 136 with `record` 1, a battle citing an order and a 137 with `decisive` 1; if no seed holds all four, the lowest that holds the first, third and fourth, with the gap stated in the script's comment (the record path then stays with the fixtures and the replay).

### 14.4 Viewer (viewer engineer; no viewer code change expected)

- Check worlds: world bytes change, so `gdext/scripts/scan_check_worlds.sh` re-picks the seeds of O0 to O4, G0 to G2, M12 and the others if a witness is lost (FA-04 14.4's list); `gdext-terrain-check` keeps seed 43 and must stay green.
- New check **O5** (`--expect-order-battle`): the first battle citing an order: its event detail lists the order's service event as a cause link; following it selects the order; the order's events include its 137 with `decisive` 1 when the world has one (rendered text from the library). B20 and B21 unchanged (kinds 132 to 141).

## 15. Readings (for the lead's proposals entry "Factions: FA-04a orders in battle")

- **A-R1** The term weighs in the win chance only, as a general's skill (1.1).
- **A-R2** Principals only; both sides may have terms; an exile fights for its host; a watch fights no battle (1.1).
- **A-R3** A seat that would be lost at the next pass gives no term (1.2 item 3).
- **A-R4** Conflict records each term's part; the orders write the 137 at their next pass (1.6, 2); no same-step cycle (1.7).
- **A-R5** A battle cites the winner's orders by their service events, never the loser's (1.5).
- **A-R6** A 137 only when the order's part mattered, one per battle side (2).
- **A-R7** The pantheon applies pending realm ends before a deed's suppression (4).
- **A-R8** Betrayals and the soft bloc stay with FA-05 (9).

## 16. Questions for Paul

Each with the recommendation and the interim choice this stage builds on, so nobody waits.

- **Q-FA-04a-1. How large is an order's benefit?** As specified, an order near its seat makes its realm likelier to win a battle there, at most about a quarter of a great general's weight (at even odds 50% becomes about 55%), and only the win chance: no fewer dead, no stronger walls. **Recommendation:** accept; larger effects move the war calibration of FA-01. Alternative: also fewer dead for the order's side. *Interim: win chance only, at the starting values of 7.1 as calibrated.*
- **Q-FA-04a-2. Fewer battle lines.** As specified, the chronicle shows an order at a battle only when it turned the day or fought at its own seat, one line per side (about a third of today's lines); other battles show the order only as a cause of the victory. **Recommendation:** accept. Alternative: every battle near the seat, grouped. *Interim: only when it mattered.*
- **Q-FA-04a-3. Orders defending their seat town in a siege.** Not in this stage: a garrison bonus would move sacks and standing settlements. **Recommendation:** leave out unless you want orders to hold towns. *Interim: no siege effect.*
- **Q-FA-04a-4. Orders of an ally.** As specified, only the orders of the two principal realms fight; an ally's orders stay home. **Recommendation:** accept (simpler, bounded). Alternative: an ally's orders near the field add their term. *Interim: principals only.*

## Revision notes

- r1 (2026-12-08): first text, from FA-04 r3 (2.4, 7, 12, 14, 16, 17, 19.4, 23, 26), the FA-04 world critic (F1 to F9), audit (D-A2), integration notes (L-O10), Q-FA-04-1 to 8, FA-00 3.4, P3-06 6 and 7.3, P5-06 7.6, and the code as built at 0.40.0 (`conflict_war.cpp`'s win chance and causes, `conflict.cpp`'s `strengthened`, `orders.cpp`'s `fought` and `hunt_founder`, `pantheon.cpp`'s `read_log` and `finish`, `pantheon_cults.cpp`'s `endings` and `suppress`).
