# FA-05 Stage close

Status: **r2, as built, 2026-12-09.** Built on `fa/05-stage-close` from r1 (2026-12-08) with the lead's rulings L-C1 to L-C6 and Paul's decisions of 2026-12-09 on Q-FA-04a-5, Q-FA-04a-6 and Q-FA-05-1 ("for 1-3 I agree with your recommendations"); the readings of the engineer (I-1 to I-12), the test writer (T-1 to T-19) and integration are folded into the sections they concern, and the measured values are in 9 and 17. What is left open is in 22. The last sub-stage of the factions stage (`docs/specs/fa-00-factions-overview.md` r2, 3.1 "FA-05 Stage close", 3.4, 6, 7). Written on `fa/05-stage-close` from FA-04a r2 as built (generator 0.41.0, schema 20, history report v21, 141 event kinds, 158 streams) and the carried lists of FA-01 to FA-04a, the P5 items FA-00 3.4 assigns here, `docs/reviews/p5-exit-check.md`, `docs/reviews/rarity-census-0.33.0.md`, `docs/design/proposals.md` ("Rarity targets", "Factions: FA-04a orders in battle") and the open rows Q-FA-04a-5 and Q-FA-04a-6 of `docs/questions-for-paul.md`.

This stage gives generator **0.42.0**; **schema stays 20** (no table, column or coded value; roles and values appended to existing kinds are catalogue rows, FA-03a's lead ruling R-g7); history report format **v22**; **158 streams** and **141 kinds** (nothing new). It adds no subsystem.

**What changes world bytes**, and why each is needed:
- **H1** (moves history): an `order_fought` (137) is written in its battle's year by the orders' T6 pass, not a year later (1). Event ids after the first 137 shift, so keyed draws that key on event ids move; history is compared as distributions.
- **H2** (data only): the betrayal calibration of `history.conflict.allied_strain_permille` (3). As built no value moved: B1 was met at the shipped 160 (3.2).
- Rows without a rule: a battle's `order` participants and `ordered` value (2), the 132's `opener` value (5.3), the 137's `clause` value (5.1); the shipped templates (5), which enter `content_hash`.
- **C1** late founding windows (10) and **C2** hunt orders at their seat only (11): built behind the fields `late_window` and `hunt_seat_only` of `history.orders`, both shipped **1** (lead ruling L-C1, then Paul's yes to Q-FA-04a-5 and Q-FA-04a-6 on 2026-12-09). Each is one data field and one rule; with a field 0 the 0.41.0 rule holds exactly.

Everything else is report text (6), code with no world byte (7), measurement (8, 9), restated bounds (4) or deferred (0).

Normative text is here; earlier specs get pointers (19). Terms are FA-04 1's and FA-04a's (S(o, Y), H(o), M(o, Y), battle, T4, T6, Q4, E, Y_open, Y_close, live, visible). Integer arithmetic only (int64, `div` floor division of non-negative values); keyed draws only; ordered containers only. Where the design is silent the simpler reading is taken and marked **simpler**.

## 0. Carried items and their disposition

Dispositions: **a** fixed in FA-05 (section named); **b** accepted as built, with the bound restated where there is one and the reason; **c** deferred, with an owner; **d** a question for Paul. Items already closed by an earlier sub-stage (for example FA-04's turbulent order events, closed by FA-04a's OB6) are not repeated.

### 0.1 Carried targets and P5 items (FA-00 3.4)

| # | Source | Item | Disp. | Where, reason |
| --- | --- | --- | --- | --- |
| 1 | FA-02 25.8, FA-03 25.1, FA-03a, FA-04 26.7, FA-04a 17 | Betrayals 22.7% pooled of ended alliances against 20% | a | 3: met at 0.42.0 with no value moved (19.3% pooled) |
| 2 | FA-01a 8.1, FA-03 25.2, FA-04 26.8, FA-04a 17 | Largest bloc 656 per mille on B (soft 620; hard 800 holds) | b | 4.1: soft bound restated to 700, the shedding share of the bloc rule |
| 3 | P5-07, P5-11a, P5-11b, FA-00 3.4 | Holds lost in one world above 4 (5 to 7 seen) | b | 4.2: DP4's per-world bound restated to 8 (Paul, Q-P5-07-1) |
| 4 | P5-07, P5-11a, P5-11b | Goblin share of wakings outside 10% to 30% on one sample (7.6%, 8.8%) | b | 4.2: GW2 judged pooled over A and B |
| 5 | P5-08 | Goblin regions median 14 on B against the guard 12 | b | 4.2: reported (the guard was for dwarves' regions not to fall) |
| 6 | P5-11b F6, P5-11, P5-11a | One artifact corrupting a realm up to three times; 17 corrupted rulers in one turbulent world; a chain of seven at 512; 430 figures in one turbulent world | b | 4.2: `cast_repeat_permille` already raises each later casting out; AR8 binds default worlds only; Paul accepted corruption counts ("that makes a good story") |
| 7 | P5-04a audit A2 | A tower whose land is lost and won back between two figures passes stays open | b | 4.2: P5-04a 21.4 read as "a tower ends when, at a figures pass, its land is not its realm's"; a fix needs a log scan of owner changes, which no reader misses |
| 8 | FA-00 3.4, 8 | No check world has an ended tower | a | 16.5 (check M24) |
| 9 | `p5-exit-check.md` miss 1, FA-02 25.11 | Evil gods intervene in 89% (83.5% at 0.36.0) of default worlds against 90% | d | Q-FA-05-1, decided 2026-12-09: floor 80% of default worlds and 45 of 50 under `meddling` (20); measured 80.0% and 47 of 50 (9) |
| 10 | `p5-exit-check.md` miss 2 | Per-race participation under 90% (orcs in artifacts 59.5%, goblins in depths 60.5%, and others) | b | 9: reported per race; a subsystem that does not centre on a race has no bar (the exit check's own reading) |
| 11 | `p5-exit-check.md` miss 3, proposals C4 | Rulers per realm: 28% of realms record one or two | b | 9: reported; Paul's C4 ("Lets wait on this") |
| 12 | P5-08, FA-02 25.11 | Champions about 5% of acts; `meddling` sent monsters alive about 21%; 61 acts in one `meddling` world; flare-ups median 5.5 at 2048 | b | 9: reported under the variants |
| 13 | P5-08 DP5 | No realm ended by the deep in 200 worlds (floor 1) | b | 8: accepted as very rare by name (proposals "Rarity targets") |
| 14 | P5-11, FA-02 25.5 | No generated world has a ruler corrupted through a 130, or move M12 | b | fixtures cover both; census item `faith_corruption` counts both paths |
| 15 | P5-04a | Large shares 27.3% on B against 30%; RR6 9 worlds against 5; refusals above joins in `turbulent` and 2048 | b | 9: reported |
| 16 | FA-00 3.4, Paul's P5 approval | The earlier critics' notes: P5-04a F1 to F5, P5-07 F1 to F4, P5-11a F1 to F7 | b | The FA-05 world critic re-reads them (16.6); most were closed by P5-07, P5-08, P5-11a, P5-11b and FA-01 (renewals capped, `deep:` lines, aid after the outcome, Butcher clauses, deaths no longer citing a casting out). A note still standing is recorded as accepted in the critic's review; FA-05 adds no rule for it |
| 17 | P5-07 validation D1 | `p5_07_depths_reference.py check-world` invariant 12 cannot see a settlement leave by secession (seed 55) | a | 16.3, test writer |

### 0.2 FA-01 and FA-01a

| # | Source | Item | Disp. | Where, reason |
| --- | --- | --- | --- | --- |
| 18 | FA-01 L-V10, FA-01a 9 | `freed_by_fall` rare (0 to 2 worlds of 100) | b | 8: accepted as very rare by name (Paul, 2026-12-02) |
| 19 | FA-01a audit A1 | V14 for motive 3 accepts any `disposition_turned` | a | 13 (V14 tightened) |
| 20 | FA-01a validation F1 | `check-world --replay` ignores `--monster-pressure` | a | 16.3, test writer |
| 21 | FA-01 audit A6 | No test seam for conflict's edge conditions | c | the next stage that changes conflict's end decision |
| 22 | FA-01 audit A7 | `vassals()` returns a span | b | the lint rule `history-member-held-reference` covers its use |
| 23 | FA-01a critic F1 | "Long chafing" (motive 0) is boilerplate | c | needs a rule (motive from the bond's age or tribute); the next change to vassalage |
| 24 | FA-01a critic F2 | No "crushed" note when a rebellion's war ended by `search_abandoned` or a truce | a | 6 item 6 |
| 25 | FA-01a critic F4, 9 | "Grown cold" repeated; refusal motives narrow | c | needs a cause search in relations; the next change to vassalage |
| 26 | FA-01a critic F5 | An absorption states no cause | b | the line gives the bond's years; no rule records why then |
| 27 | FA-01a critic F6 | `tribute 1 times` | a | 6 item 5 |
| 28 | FA-01a critic F7, 8.1 F6-1 | Grievance windows read long; up to 85 tribute lines in a world | b | the critic accepted tribute as is; `abandoned_years` is calibrated (FA-01a 8.2) |
| 29 | FA-01a 9 | Bonds by marriage, plague or gift; early threat path; release reason "a new ruler"; a former overlord now a fellow vassal; submission openers | c | new paths: a later vassalage stage or P6 quest hooks; openers are taste |
| 30 | FA-01a 9 | H21 to H23 fixture scripts of their own | c | test housekeeping at the next change to those fixtures |

### 0.3 FA-02

| # | Source | Item | Disp. | Where, reason |
| --- | --- | --- | --- | --- |
| 31 | FA-02 audit A1 | τ = −1 read two ways (1000 and `steady`) | a | 7 item 1 |
| 32 | FA-02 audit A2 | `DivineView::hidden_in` returns a span that goes stale | a | 7 item 2 |
| 33 | FA-02 audit A3 | Hidden ending rule 1 and a town with `ruin_event` 0 | a | 7 item 3 |
| 34 | FA-02 25.4 | Fixture witnesses dropped (`alliances-small` 75 and 76; `pantheon-report` seed 19; `artifacts-h21` seed 17) | a | 16.3, test writer |
| 35 | FA-02 25.6 | `fa_02_faiths_reference.py check-world --replay` needs `--tuning shipped` and replays at `normal` divine activity | a | 16.3, test writer |
| 36 | Q-FA-02-5 | `faith_to_overlord` out of the census | a | 8.2 |
| 37 | FA-02 25.12 | `faiths_changed_overlord` in 3 of 200 worlds | b | reported; FX5's floor of 1 holds |
| 38 | FA-02 critic F1, F4 | A faith change states no reason; serial suppressions with no motive | c | each needs a cause rule; the next change to the pantheon |
| 39 | FA-02 critic F2, F3, F7 | Faith events late in history; uncovering rare (only `refuge` 1 seen); the overlord clause unseen | b | the census bands hold (8); timing follows the cult rules and the windows |
| 40 | FA-02 critic F5 | Kinds 130 and 131 missing from the summary | a | 6 item 4 |
| 41 | FA-02 critic F6 | Religion and cult blur in `[faiths]` | b | the block's sections and the viewer's Gods tab sections (`Religions`, `Cults`, `Hidden cults`) name them |

### 0.4 FA-03 and FA-03a

| # | Source | Item | Disp. | Where, reason |
| --- | --- | --- | --- | --- |
| 42 | FA-03 25.5 | Capital misses in 12000-year worlds not proved exempt | a | 16.2 (slow case on span 12000) |
| 43 | FA-03 25.7 (audit A1) | Stream 144's T6 draw shares the T4 key in E − 1 | b | safe as built (FA-03 4.3, 10.1: never drawn twice); a new key would move end-of-age chapters for no reader gain |
| 44 | FA-03 25.11 (audit A2) | `FiguresSubsystem::figure_name` returns a view | a | 7 item 4 |
| 45 | FA-03 25.12 (audit A3) | The guild test seam accepts more than six definitions | a | 7 item 5 |
| 46 | FA-03 25.14, 25.15 | No reference dump of a guild's browser block; no public `guild_block` | c | the next browser change |
| 47 | FA-03 25.17 | "sixteen cases" in `cli_history_test.cpp` | a | 16.3, test writer |
| 48 | FA-03 25.4, FA-03a 12 | Outlaw founders 4% of worlds; RB1 35.3% on A alone | b | both bounds hold pooled (2% to 30%; 25%) |
| 49 | FA-03a audit A1, FA-04 audit A1 | Local copies of `chance_pm`, `chance_ppm` and kin; a lint rule `history-local-chance` | a | 7 item 6 |
| 50 | FA-03a audit A3 | `occasion()` allocates per candidate | c | only if profiling shows a cost (the timing guard holds at 26.3 s) |
| 51 | FA-03a audit A4, FA-04 audit A2 | `guild_returns_by_other`, `OLog::row` and `digest.cpp` assume dense event ids | a | 7 item 7 |
| 52 | FA-03a audit A5, FA-04 audit A3 | G13's `side` stays −1 with no matching `guild_kind` | b | unreachable in a valid file; only a corrupt file's error text |
| 53 | FA-03a critic F1 | Cited occasions up to 199 years old read as fresh | a | 5.3 (`opener`); the pestilence share follows the occasion rule (b) |
| 54 | FA-03a critic F2, F4, F5 | Uncited founders cite the realm's founding; returns 304 to 321 years after; a just ruler's driving-out has no aftermath | b | rules as Paul decided (Q-FA-03a-2) and the bar of `return_years` |
| 55 | FA-03a critic F3 | Founders of record die 25 years after founding, citing it | c | a figures life rule; the next change to figures |
| 56 | FA-03a critic F6 | "The Sworn Swords ... was driven from"; also 133's "was heard of" | a | 5.2 |
| 57 | FA-03a critic F7, F8, F9 | End-of-age chapters not grouped by town; name repeats across worlds; dark guilds crowd 4000 to 4750 | b | grouping by guild and year reads correctly; names are data; the windows are Paul's (Q-FA-03-7) |

### 0.5 FA-04 and FA-04a

| # | Source | Item | Disp. | Where, reason |
| --- | --- | --- | --- | --- |
| 58 | FA-04a validation F1, Q-FA-04a-5 | No human or orc realm founds or serves an order | d | C1 (10), built; Paul: yes (2026-12-09) |
| 59 | Q-FA-04a-6, FA-04a critic 2 | A hunt order's term counts in wars between realms | d | C2 (11), built; Paul: yes (2026-12-09) |
| 60 | FA-04a critic 1 | A battle that cites an order says nothing of it | a | 2 |
| 61 | FA-04a critic 3 | 102 of 106 137s end "beneath the walls of its seat"; `telling` changes nothing | a | 5.1 |
| 62 | FA-04a critic 4 | Every 137 dated a year after its battle | a | 1 (H1) |
| 63 | FA-04a critic 5 | Masters and seat losses missing from the summary | a | 6 items 3 and 7 |
| 64 | FA-04a critic 6 | 12 of 15 masteries open "After the death of" | b | the vacancy follows the cause (3.7 of FA-04a); deaths are the common vacancy |
| 65 | FA-04a critic 7, FA-04 critic F6 | Dwarves found few orders, no pass or border order | b | no rule singles out a race; per-race founding reported in the census (8.3) |
| 66 | FA-04a critic 8 | "the Wardens of the Last Stand was disbanded" (139, also 138) | a | 5.2 |
| 67 | FA-04a critic 9 | One hero founds a guild and an order in one year and town | b | both follow the same slaying; they read as one story, and a rule against it would cost hunt orders (OR3) |
| 68 | FA-04a critic 10, FA-04 critic F5 | Fates rare | b | every fate item is inside its census band (8) |
| 69 | FA-04a audit A1 | The vacancy mapping exists twice | a | 7 item 8 |
| 70 | FA-04a audit A2 | `fought` rescans `order_parts_` | a | 7 item 9 |
| 71 | FA-04a audit A3 | The deed choice judges a suppression before pending realm ends | a | 7 item 10 (a comment and an assertion; no behaviour change) |
| 72 | FA-04a audit A4 | `exposed` rebuilds the foe set per town | a | 7 item 11 |
| 73 | FA-04a 17 | Reader order: C++ runs O14 before O13, the reference after | a | 13: the reference follows the C++ (L-C2) |
| 74 | FA-04a 14.3, FA-04 validation F1 | The hash case holds no record founding and no wild seat | b | 16.4: a record founding and a wild seat never meet an exile in one world; the record path draws nothing |
| 75 | FA-04 validation F3 | Single-race variant sets found exactly one order a world | b | the record founding is the design (Q-FA-04-4); reported in 9 |
| 76 | FA-04 validation F4 | `fa-04-calibration.md` still says OR3 25% | c | the lead's documents |
| 77 | FA-04 audit A4 | `Entry::war` is an index into `wars()` | b | safe while `wars()` is append-only (FA-04 audit) |
| 78 | FA-04 audit A5 | The generic relation type check runs only in the digest reader | a | 13 |
| 79 | FA-04 audit D-A1 | `-D_GLIBCXX_ASSERTIONS` on the debug and asan presets | c | the build engineer |
| 80 | FA-04 26.11, FA-03 22 | Chapters beside hidden cults | b | no rule needs it; the runtime places both |
| 81 | FA-04 26.12 | `p5_04_alliances_reference.py check-world` expects schema 12 and refuses war rows opened by 123 and 128 | a | 16.3, test writer |

### 0.6 Outside the history subsystems

| # | Source | Item | Disp. | Owner |
| --- | --- | --- | --- | --- |
| 82 | FA-02 25.7, FA-03 25.16, FA-01a, P5-11a, `CLAUDE.md` | Debug test entries at 600 to 935 s under load (`-figures-property`, `-figures-p504a`, `-vassalage-carried-b`, `-vassalage-property-b`, `-artifacts-p511a-property-c`, `-orders-fa04a-property-a`; `-slow-vassalage` 1,591 s) | c | the build engineer; FA-05 adds tests only in new entries (16.1) |
| 83 | P5-11b, FA-03a, FA-04 | `gdext-terrain-check` near or over 300 s on `linux-clang-debug` | c | the 3D track and the build engineer |
| 84 | P1-07 audit A1 to A3; design height figures | `true_tan4` overflow guard, `height_mm` range, the viewer's raw `water_depth` text | c | the next change to geography; A3 to the viewer engineer |

**Count**: a 34, b 33, c 14, d 3 (84 items; item 9 is the one new question, items 58 and 59 are the open rows Q-FA-04a-5 and 6). All three questions were decided by Paul on 2026-12-09 as recommended (20). As built, every item marked a was done except item 34 (FA-02's dropped fixture witnesses), which was not re-picked and stays open (22).

# Part 1. Changes that alter worlds

## 1. The 137 in its battle's year (H1; FA-04a critic 4; amends FA-04 3.2, FA-04a 2)

**The defect.** Conflict fights battles in its T6 (P3-06 7.3). The orders read the records of FA-04a 1.6 at their next T4 or Q4 pass, so every 137 is dated at least a year after its battle (106 of 106 in the critic's worlds) and can follow a seat-loss line of a later siege. The battles of E − 1's T6 never get a 137 (FA-04a I-6).

**The rule.** The orders' `steps()` stay T4, T6, Q4. FA-04 3.2's table becomes:

| Step | In this order |
| --- | --- |
| T4, Q4 | 1 scan; 2 chapter closings; 3 realms fallen; 4 seats lost; 6 masters; 7 chapters; 8 foundings, then the record founding |
| T6, every tick year | 5 fought (FA-04a 2) |
| T6 in E − 1 | 1, 2, 3, 4, then 5, then the record founding when the world has no order (FA-04 4.4) |

Step 5 is removed from T4 and Q4. In T6 the orders run after conflict (FA-04 3.1), so step 5 reads the records conflict appended in this T6 and writes each 137 in the battle's year Y = `ctx.year()`. Nothing between conflict's T6 and the orders' T6 changes S(o), H(o) or an order's state (only the orders' own passes do), so the candidate test of FA-04a 2 ("not ended and not keeping watch, S(r.order) = r.civ now") gives what it gave at the battle. M(o, Y) is read at the orders' T6 (figures run before the orders, so a master who fell in the battle is not named). The Q4 budget line of FA-04a 2 is removed: a 137 is never written in Q4. `parts_seen_`, `fought_` and the choice of one record per battle side are unchanged. No draw. In E − 1 the record founding stays last, after the 137s of that year's battles (reading I-1); the order cannot matter, since a record order has no parts. An order disbanded or sent into exile by step 3 of E − 1's pass is no longer a candidate in that pass's step 5, so it gets no 137 for a battle of the same T6 (audit A2; as the table says).

**Why T6 and not conflict itself**: the orders keep writing their own kind (FA-04a 1.7); conflict still writes nothing of the orders. Within the step, the order of subsystems already makes the orders read conflict's same-step events (FA-04 3.1).

**What it moves.** Event ids after the first 137 of a world shift, so every keyed draw keyed by an event id moves (stream 153's key (e, c, ch) among them). 137s are written where FA-04a lost them (E − 1, and parts whose order's Q4 budget was spent), so OB2 may rise; its bound holds (17).

## 2. A battle names its orders (FA-04a critic 1; amends P3-06 12, P5-04 8.1, P5-06 8.1, FA-04a 1.5)

### 2.1 The rows

Kinds 22 `battle`, 23 `battle_at_pass`, 71 `allied_battle` and 85 `battle_led` each gain, appended after their last role and value (catalogue rows; 12):

- role **`order`**, faction, 0 to 12: the orders of the winning side's list of FA-04a 1.2, one participant each, in ascending faction id (the list order). These are exactly the orders whose service events FA-04a 1.5 adds to the battle's causes.
- value **`ordered`**, 0 to 1: 1 when the winning side's list is not empty.

Conflict writes both when it writes the battle (the list is known before the event is appended, since the causes are). No draw; no event id changes, so this alone moves no history. The participants and the causes come from one vector (from `battle_terms`, ascending faction id); each order has its own service event, so the two are in one-to-one correspondence. The participants follow every earlier role of the kind, so their sequence numbers are 3 on 22 and 23, 5 on 71 and 7 on 85; `ordered` is value 3 on 22 and value 4 on 23, 71 and 85 (`schema.md` 6). With the 0.42.0 catalogue and no orders' view (a world without orders data), a battle writes `ordered` 0 and no `order` participant (reading T-11). The role's maximum of 12 matches the shipped `world_orders_max`; a hand-made tuning above 12 can put a thirteenth order on one side and make the append fail (audit A1, open in 22).

### 2.2 The text

In each of the four templates, insert immediately before the `; ` that opens the casualty clause (in 85 after the Butcher clause `{@causes:bearer_corrupted=...}`):

```
{ordered?, with |}{order:all}{ordered? at its side|}
```

A two-word choice renders its first word for value 1 (P3-04 8.4, as FA-04a's `{decisive?...|}`); `{order:all}` renders nothing with no participant and joins several with `, ` and ` and `. Sample: `The House of Nife defeated the Baskeeb Mob in the Holt of Yews, with the Grey Tower Wardens and the Long Bow Wardens at its side; 595 of the defeated and 218 of the victors fell.`

As built, 350 of 1,556 battles in the critic's sixteen worlds name an order, and every one with `ordered` 1 prints the clause. In an `allied_battle` the clause follows the ally clause, so the sentence reads "with" twice ("defeated the Warrens of Skozzsneeg, with the Zeexsnuzz Mob, in the Fey Leas, with the Sworn Band of the Red Rampart at its side"; 28 lines in 16 worlds). This is world critic F1, carried to the follow-ups after Paul's review (22).

## 3. Betrayals (H2; data only)

### 3.1 What raised the share

The share is `alliance` rows closed by a 67 over `alliance` rows closed before E (3.3). From the specs and reviews:

| Version | Pooled | What changed |
| --- | --- | --- |
| 0.33.0 | 17.9% A, 16.3% B | P5's bound 18% |
| 0.34.0 FA-01 | 19.0% | vassalage: threat submissions and the bloc counted with vassals; FA-01's calibration saw G-B rise to 20.3% with `threat_permille` 25 and return with 15 (`fa-01-calibration.md`). Bound restated to 20% (L-V8) |
| 0.36.0 FA-02 | 20.5% | no alliance or conflict rule; moved ids |
| 0.37.0 FA-03 | 22.1% | no alliance or conflict rule; moved ids |
| 0.38.0 FA-03a | 20.9% | as above |
| 0.39.0 FA-04 | 23.7% (20.9% with orders off) | no alliance or conflict rule; moved ids |
| 0.41.0 FA-04a | 22.7% (20.4% A, 24.9% B) | the order term shifts who wins battles, so which realms grow and declare |

A betrayal is a war declared by one ally on another (`AlliancesSubsystem::betrayal`, P5-04 6.6), so it follows conflict's strain between allies, which runs at `allied_strain_permille` of the usual rate (P5-04 7.2), plus the deed betrayals (motive 4, P5-11b). One rule change raised the share (FA-01, about 2 points); the rest moves within the sampling spread (A and B differ by 4.5 points at 0.41.0; the pooled standard error on 889 ended alliances is about 1.4 points).

### 3.2 The calibration

Target **B1**: the share at most **20%** pooled over A and B. Field: `history.conflict.allied_strain_permille` (shipped 160, range 0 to 1000), moved down only, never below **100**. Steps in 17.2. If the guards of 17.1 hold and B1 is still missed at 100, or a guard breaks first, the step is undone and B1 is restated by the lead to the measured pooled share rounded up to a whole percent, at most **23%**; above 23% it is a miss reported to Paul's review. Nothing else is tuned for B1.

**As built**: no step was taken. Sweep 1 at the shipped 160 gave 19.6% on seeds 0 to 49 (38 of 194), so step 3 of 17.2 did not apply; A and B at 160 gave 20.0% (95 of 474) and 18.6% (94 of 506), **19.3% pooled** (189 of 980), inside B1, so the fallback was not needed. `allied_strain_permille` stays **160** and needs no code change (reading I-12). No betrayal rule changed between 22.7% at 0.41.0 and 19.3%; H1, C1 and C2 change which battles are won, and the cause of the fall was not traced.

### 3.3 Definition

```
closed(w)   = rows of relation kind `alliance` with until_event != 0 (a NULL or 0 until_event is open; reading T-15)
betrayed(w) = those rows whose until_event is an event of kind 67
B1 = Σ_w betrayed(w) / Σ_w closed(w), over the 200 worlds of A and B
```

The calibration measured 0.42.0 by this definition (3.2). The recomputation of 0.41.0 and the motive split of the 67s were not run.

## 4. Restated bounds (no world change)

### 4.1 Largest bloc

The soft bound on the largest bloc (`bloc_share_max_permille` with vassals, max over a sample) becomes **700 per mille**; the hard bound stands (`bloc_over_800_years` 0 in every world, design 5 exit check). **Reason**: the bloc rule itself sheds the smallest ally of a bloc above `bloc_lapse_share` 700 (P5-04, `alliances.toml`), and no member may join above `bloc_share_max` 500; a bloc between 620 and 700 has grown by conquest after it formed, which the rule allows. Measured maxima since FA-01: 600 to 700 per sample, never above 700. **At 0.42.0**: 605 on A and 588 on B; the hard bound holds in all 478 worlds of the sweep. The soft bound is for 1024 defaults: one world of the 512 set reached 726 (the `civs4` set 688), a reported miss (22).

### 4.2 Others

| Bound | Was | Becomes | Reason |
| --- | --- | --- | --- |
| DP4 most holds lost in one default world (P5-07) | ≤ 4 | ≤ **8**, reported per sample and per variant | Paul, Q-P5-07-1: "an individual city/mine/delving could fall more often than that"; DP4's world count (15 to 40 worlds) and DP5 are unchanged |
| GW2 goblin wakings, share of all wakings (P5-07) | 10% to 30% each sample | 10% to 30% **pooled** over A and B, at least one goblin waking in each sample | 7.6% to 13.9% across merges with no rule change: the per-sample count is small |
| P5-08's guard on goblin regions | median ≤ 12 | reported | the guard protected dwarven regions (GW5, DP9), which hold |
| P5-04a 21.4, tower endings | implicit | stated: a tower ends when, at a figures pass, its town is not standing or not its realm's, or (wild) its region is not its realm's | audit A2: a loss and recovery between two passes leaves it open; no reader or check sees a contradiction |

Measured at 0.42.0 (validation; A, B, pooled): DP4 28 and 25 worlds, at most 6 holds lost in one (bound 8 holds); GW2 10.1% (7 of 69) and 7.6% (5 of 66), **8.9% pooled (12 of 135), a miss** of the restated band (the validations before FA-05 read the bound as "at most 10%", P5-11b measured 9.8% pooled); the goblin regions guard 13.5 and 14 (reported). Two P5-07 rows outside 4.2 also miss on A: **DP1** worlds with a depth-3 site 33 on A against 40 to 90 (B 48; not measured since 0.29.0, so the stage that moved it is unknown) and **DP9** dwarven regions at E median 1.5 on A against at least 2 (mean 2.05; B 2). FA-05 moved no depth value; all three go to 22.

# Part 2. Text and report

## 5. Templates (data, `history.report`; salience unchanged)

### 5.1 Kind 137 (FA-04a critic 3)

Value **`clause`** appended (seq 6, 0 to 3): 0 when `at_seat` is 0, else 1 + `telling`. Template:

```
{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}{clause?|, beneath the walls of its seat|, in defence of its own hall|, before the gates it was sworn to keep}{decisive?, and its charge turned the day|}.
```

(The `clause` choice has four words and indexes from 0; it replaces the former `at_seat` choice.) As built, of 123 lines in the critic's worlds: "beneath the walls of its seat" 39, "in defence of its own hall" 38, "before the gates it was sworn to keep" 32, no clause 14.

### 5.2 Verbs that do not agree with a plural name (FA-04a critic 8, FA-03a critic F6)

| Kind | Was | Becomes |
| --- | --- | --- |
| 138 | `{outcome?, and was disbanded\|, and raised a new seat at }` | `{outcome?, and disbanded\|, and raised a new seat at }` |
| 139 | `{outcome?kept its watch at\|left\|was disbanded at}` | `{outcome?kept its watch at\|left\|disbanded at}` |
| 135 | `{how?left the ruins of\|left\|was driven from}` | `{how?left the ruins of\|left\|fled}` |
| 133 | `{how?...\|was heard of by word and came to\|...}` (how 2) | `came by word to` (the other words unchanged) |

Every other template keeps its text; the 133's `how` 5 keeps FA-03a's "long after it was driven out". The renderer's rule that no role stands inside a choice word holds.

### 5.3 Kind 132: a stale occasion (FA-03a critic F1)

Value **`opener`** appended (0 to 16): 0 when `occasion` is 0; else `occasion` when the cited occasion event's year is at least Y − `OCCASION_LATE_YEARS` (Y the 132's year), else `occasion` + 8. `OCCASION_LATE_YEARS` = **100**, a constant in `worldgen/include/worldgen/history/guilds.hpp` (report wording, not a rule). The value `occasion` is unchanged and still read by the checks. The template's `{occasion?...}` opener is replaced by `{opener?...}` with seventeen words: words 0 to 8 as today, then

```
In the years after the war, |In the years after a city fell, |In the years after plague and hunger, |In the years after the monsters' raids, |In the years after a cult was put down, |In the years after the new roads of trade, |In the years after a darkened reign, |In the years after the throne was disputed, 
```

for `opener` 9 to 16 (each followed by the template's `{telling?in|at|within}` as today, lower case after the comma).

**Choice limit.** A choice may hold up to **seventeen** words (was nine, P5-08 12.3), so that this choice parses; a choice of eighteen or more is refused (readings I-10, T-3; `event_catalogue.cpp`, the reference's `RENDER_R42`). The "cited occasion" is the one qualifying cause of class `occasion` that FA-03a's G13 already finds; its year enters the function `guild_opener` (I-4).

## 6. Report v22 (amends P3-07, FA-01a 4, FA-02 13.1, FA-04 14.1, FA-04a 8)

1. Header **`# worldgen history v22`** at both levels.
2. **Chronicle**: the templates of 2.2 and 5.
3. **Summary pins (orders)**: `SUMMARY_ORDER_PINNED` stays 12. P_O is filled, each added while |P_O| < 12: every 139 ascending; every 136 ascending; every 138 with `outcome` 1 ascending; **then the first 138 of each order, ascending id** (new): the earliest 138 of the order by id whatever its outcome, not taken twice when it is already in P_O (readings I-9, T-7). 137, 140 and 141 stay out. As built, 25 of 52 seat losses in the critic's worlds reach the summary (2 of 41 at 0.41.0).
4. **Summary pins (faiths)**, new: `SUMMARY_FAITH_PINNED` **4** (`digest.hpp`). P_F, after P_O: every 130 ascending, then every 131 ascending, each added while |P_F| < 4. The floor counts toward the budget B as before.
5. **`[vassalage]` bond line**: `; tribute <n> time, <p> people` when n = 1, `times` otherwise (`history_report.cpp`'s bond line); `person` when p = 1.
6. **Notes** (FA-01a 4.2): the crushed note's row also admits endings of kind 28 `truce` and 35 `search_abandoned` (no `winner` condition for these two), with the text `The rebellion came to nothing; <V> remained a vassal of <O>.`; for 27 and 34 the row and text are unchanged. The rest of the condition (the war's declaration cites a claim that cites a 125 of (V, O); the `vassal` row (V, O) in force after the ending's year) is unchanged. H31 holds both new endings. The note appeared 0 times in the critic's sixteen worlds and has not been counted over more (critic F7; 22).
7. **`[civilizations]` `orders:` line** (FA-04 14.1 item 3): each serving order reads `fa<id> <name> (<charge word>[, master f<id> <name>])`. The master is the figure of o's latest 136 (`founder`) or 140 (`figure`) with year at most Y, shown when that figure's `died` is absent or after Y; Y is E for a living realm and max(0, ended year − 1) for an ended one, the year the line already uses for "serving" (I-8). An exiled master is shown (the report reads rows, not `standing`). The master's name is its **display name**, with regnal number and epithet, as in the `[orders]` block's `masters` list (lead ruling **L-C5**). The `sworn to it:` list is unchanged. Tagged segments (type 6), so the master is a link in the viewer; the browser's block shows the same `, master ` segment.
8. **`[stats]`** (full; appended after `order_seats_lost_by_ruin`): `faith_summary_pinned` (|P_F|). Printed always.
9. **Length**: default summary median at most **800** lines on each sample (FA-00 7.3; FA-04a's 770 was a stage margin); 0.41.0: 701 and 706.5; 0.42.0: 703.5 and 704.

As built, the C++ report equals `p3_report_reference.py` v22 byte for byte on the 13 report inputs (26 of 26 texts).

Unchanged: every block's header and the other line forms; the timeline, browser and markers APIs (a battle's `order` role and the new values show through the generic event detail).

# Part 3. Code with no world byte

## 7. Fixes (each leaves every world byte unchanged; the replay and the goldens show it)

1. **FA-02 A1**: one free inline helper `temper_or(tau, table, fallback)` in `pantheon.hpp` returns the table entry for a temper 0 to 4 and `fallback` otherwise; P5-08's adoption and suppression paths pass 1000, FA-02 5.2 and 7.2 pass the table's `steady` entry t[0] (I-2: the helper takes the temper and the table, so that a fallback can be a table entry).
2. **FA-02 A2**: `DivineView::hidden_in` returns `std::vector<std::int64_t>` by value.
3. **FA-02 A3**: hidden ending rule 1 fails (`history: pantheon: hidden row in a fallen town with no ruin event`) on a town not standing with `ruin_event` 0.
4. **FA-03 A2**: `FiguresSubsystem::figure_name` returns `std::string`.
5. **FA-03 A3**: the guild test-seam constructor fails in `prepare` with more than six definitions (`history: guilds: more than six guild definitions`). Already built by FA-03a 1.8; no change (I-3).
6. **FA-03a A1, FA-04 A1**: `chance_pm`, `chance_ppm` and `chance_scaled` live only in `worldgen/src/history/chance.hpp`; the local copies in `guilds.cpp`, `monsters.cpp`, `conflict.cpp`, `relations.cpp`, `renaming.cpp`, `figures.cpp`, `peoples.cpp` and `monsters_deep.cpp` are removed. The determinism auditor added the lint rule **`history-local-chance`**: in the history directories, except `chance.hpp`, `draw.hpp` and `draw.cpp`, it reports a definition of `chance_pm`, `chance_ppm` or `chance_scaled` and any free or namespace-qualified call of `chance(`; `using chance_detail::...`, members and other names (`chance_of`, P5-02's `chance_ppb`) are not reported. Self-test snippet `tools/lint/selftest/bad_history_local_chance.cpp`. Blind spot: a copy that compares the draw by hand without calling `chance(`.
7. **FA-03a A4, FA-04 A2**: each object that indexes events by `id - 1` (the digest's `Digester`, the order checks' `OLog`, the report's `Report`) checks once, at construction, that every event's id equals its position plus 1, and fails with `history: digest: event ids are not dense`; the per-site lookups are unchanged (I-5). The readers' existing checks keep it unreachable.
8. **FA-04a A1**: one function `vacancy_of(kind)` in `orders.hpp`, used by `orders.cpp` and O11.
9. **FA-04a A2**: `fought` finds the unread tail of `order_parts_` by `std::upper_bound` on `battle` (records are appended in ascending battle id).
10. **FA-04a A3**: `artifacts_deed.cpp` states, at the suppression's judgement, that `suppress_target` reads only the corrupted realm's own rows; the history code has no `assert`, so the check is a `FatalError` in `deed_possible`'s suppression case: `history: artifacts: a deed suppression judged for the ended realm c<id>` (I-6).
11. **FA-04a A4**: `exposed` computes the foe set once per `new_seat_place` (`foes_of`).
12. **FA-04 A5**: the generic relation type check is one function, `relation_rows_problem` (declared in `event_catalogue.hpp`, defined in `digest_tables.cpp`), called by the digest reader's relation checks and by `HistoryView::load` after the event checks and before the `region_name` checks, the digest reader's point (I-7). The view reads table `relation` once more for it. The view still runs none of the digest reader's earlier table checks (regions, phases, civilizations, settlements, census, region control), so a file with a defect there and a bad relation row can give different first errors (audit A3, older than FA-05; 22).

**Byte identity.** The fixes were committed first, at 0.41.0; on that commit shipped seed 0 at 512 gave the same 62 lines of `hash --detail`, `meta` included, and byte-identical full history reports as the 0.41.0 build. The two new fatal texts of items 3 and 10 are unreachable by reading; no world of validation's 478 aborted (audit A6, closed).

# Part 4. Measures

## 8. The rarity census

### 8.1 The script

**`tools/census/rarity_census.py`** (Python 3.8, standard library only, `sqlite3` read-only; written by the test writer, run by validation; not part of `ctest`; outside the lint's scope). Usage:

```
python3 -B tools/census/rarity_census.py --worlds DIR [--seeds A-B] --out DIR [--compare FILE]
python3 -B tools/census/rarity_census.py --self-test
```

Inputs: world files `DIR/<label>-<seed>.db` (default worlds at 1024 made by validation). It refuses a world whose `meta.schema_version` is not 20. Outputs in `--out`:
- `census.md`: the sections A to E of `docs/reviews/rarity-census-0.33.0.md`, plus a section F "Banded items" (8.2) and G "Targets" (8.4), each with A, B and pooled columns;
- `items.tsv`: lines `<item>\t<worlds A>\t<worlds B>\t<worlds pooled>\t<band or ->\t<met|miss|accepted|reported>`, sorted by item key;
- `per_world.tsv`: lines `<seed>\t<item count>\t<item keys, comma separated>`, ascending seed;
- with `--compare FILE` (an earlier `items.tsv`): a column of the earlier pooled count and the difference.

`--self-test` builds three small worlds from fixture tables in memory and checks every derived definition once. The script is kept for later stages (FA-00 6).

### 8.2 Items

**Kind items** (automatic, as 0.33.0): every event kind that occurs in 1% to 75% of the 200 worlds, one item each, except the **retired** kinds 4, 12 and 19 and the **background** kinds 135 `guild_house_moved` (FA-03 16.2) and 138 `order_seat_lost` (FA-04 17.2), which are never items.

**Derived items** (read from the world file; an item while it occurs in at most 75% of worlds; band where one is set, else the 2% floor):

| Source | Items (definitions in the source) | Band |
| --- | --- | --- |
| 0.33.0 census, "Definitions" | race with no living realm; last refuge held; realm ended by the deep; ruler corrupted through a faith; dark deed by kind 1 to 7; goblin warren woke a horror; Forsworn hero; Butcher general; artifact hoarded by a monster at the end; hidden cult sanctum at the end; tower taken up after empty; artifact recovered from a hoard; god-made artifact; plague ruined a settlement; realm never beaten | 2% floor |
| FA-01 17.2 | `rebellion_won`, `rebellion_lost`, `vassal_absorbed`, `freed_by_fall`, `vassal_released`, `abandoned_rebellion`, `defiant_town`, `settlements_ceded` | as FA-01 17.2 (`vassal_released` 3% to 30%, restated by FA-01a to 3% pooled as a floor) |
| FA-02 14.2 | `faith_changed`, `hidden_in_homeland`, `cult_uncovered`, `faith_corruption`, `hidden_at_end`, `exile_refuge_at_end`; **not** `faith_to_overlord` (Paul, Q-FA-02-5) | as FA-02 14.2 |
| FA-03 16.2 | `guild_by_outlaw`, `guild_driven_out` (5% to 35%), `guild_founder_fell`, `guild_realm_ended`, `guild_dark_heart`; **not** `guild_house_moved` | as FA-03 16.2 |
| FA-04 17.2 | `order_outlived_realm`, `order_in_exile_at_end`, `order_keeps_watch_at_end`, `order_guards_horror`, `order_god_across_realms`, `order_disbanded`, `order_relic`; **not** `order_seat_taken` | as FA-04 17.2 |

A derived item that only repeats a kind item ("dup" in 0.33.0) keeps the kind item.

**Accepted as very rare by name** (no floor; reported): last refuge held, realm ended by the deep, race with no living realm (proposals "Rarity targets"), `freed_by_fall` (FA-01 L-V10, Paul 2026-12-02).

### 8.3 Reported, not items

Per race, worlds in which a realm of the race founded an order, and worlds in which one served an order (FA-04a OB7; FA-04a critic 7); worlds with a dwarven order of charge 1 or 2; under C1 (10) the same for humans and orcs separately. A realm served an order when a `serves` row names it; a dwarven order of charge 1 or 2 is one founded by a dwarven realm (T-17).

### 8.4 What "met" means

- A banded item is **met** when its pooled share of the 200 worlds lies in its band; A and B are reported.
- An item with no band is **met** when it occurs in at least 4 of 200 worlds, or is accepted by name.
- The targets of FA-00 6, each judged on the 200 worlds: fewest items in a world at least 5; worlds with fewer than 8 items at most 5%; median items per world at least 20; mean pairwise Jaccard similarity at most 0.30; a ruler corrupted through a faith in at least 4 worlds; kind 40 in at least 4 worlds.
- The census is run on **0.41.0** (main before the merge) and on **0.42.0**, and the 0.42.0 table is compared item for item with 0.41.0 and with 0.33.0. Any item that dies (0 worlds) or rises above 75% is named.
- **Nothing is tuned to meet the census in FA-05.** Misses go to Paul's review with the critic's notes.

### 8.5 As measured at 0.42.0 (200 default worlds at 1024)

The census was run on 0.42.0 only; the comparison with 0.41.0 and 0.33.0 of 8.4 was not run. Items: 38 met, 4 accepted by name (`freed_by_fall` 0 worlds, `last_refuge_held` 3, `race_no_living_realm` 0, `realm_ended_by_deep` 1), 57 reported, **no band miss**; no item other than the two accepted ones is at 0 worlds. Targets: fewest items in a world **4 against at least 5 (miss)**; worlds with fewer than 8 items 4.0% (met); median items 23.5 (met); mean Jaccard 0.263 (met); a ruler corrupted through a faith in 6 worlds (met); kind 40 in 25 worlds (met). Order worlds by founding race (of 200): dwarf 82, elf 161, faerie 44, goblin 165, human 76, orc 62; a dwarven order of charge 1 or 2 in 21. The script reads `faction.civ`, so its served counts equal its founded counts; a later host is not separated.

Readings of the script (T-16): derived items that only repeat a kind keep the kind item but are still judged in section F against their band; `vassal_released`'s band is read as at least 3%; `exile_refuge_at_end`'s as at most 20%; sample A is seeds below 100.

## 9. Exit check of the factions stage (FA-00 7.1, 7.2, 7.3 at 0.42.0)

Measured by validation on the merged head after calibration. **Sets** as planned: D default 1024 seeds 0 to 199 (A = 0 to 99, B = 100 to 199); 512 seeds 0 to 49; 2048 seeds 0 to 19; `calm`, `turbulent`, `--civs-per-race 4`, `--monster-pressure low`, `--monster-pressure high`, `--divine-activity meddling`, `--divine-activity distant` seeds 0 to 19 each; `--races goblin,orc`, `--races human`, `--races elf,dwarf` seeds 0 to 9 each; `--history-span 2000` seeds 0 to 9; `--history-span 12000` seeds 0 to 4. **As run** (the lead capped the sets): D seeds 0 to 199; 512 seeds 0 to 19; 2048 seeds 0 to 9; `calm`, `turbulent`, `civs4`, monster `low` and `high`, `distant` seeds 0 to 19; `meddling` seeds 0 to 49; the three race sets and span 2000 seeds 0 to 4; span 12000 seeds 0 to 2: **478 worlds** (200 D, 278 variant), every `generate` and `report --history` at both levels exited 0. A "hard" row is judged on every world of every set; a defect otherwise.

| Row | Hard | Over the sweep (bound) | Measured at 0.42.0 | Sets |
| --- | --- | --- | --- | --- |
| Six guilds (GU0) | six guilds at E, each with a founder who is a participant of its 132, a founding year before E and an open chapter in a standing settlement of its side; renegade guilds where a side is empty | | holds: no world of 478 without all six | all |
| Chapters at capitals (GU0) | every standing capital holds its side's guilds at E, exemptions as FA-03 15 item 2 | median chapters per guild reported; at least two realms per guild in 90% of worlds | 2,018 of 2,031 capital and guild pairs on D, the 13 others exempt; GU6 2.8% pooled | all; span 12000 by 16.2 |
| Founders that fit | | GU1' martial guilds by a recorded general or hero at least 65% pooled; GU2 colleges and covens by a caster at least 50% pooled (FA-00's 60% restated by FA-03 and FA-03a) | 68.5%, 52.2% | D |
| Founding not crowded | | GU3 at most half of guilds founded in the last 500 years | not measured (0% at 0.41.0; no founding window moved) | D |
| Orders | each order has a founder, an oath and a seat (OR0) | an order in at least 90% of worlds; OR1 median 3 to 8, max at most 12 | an order in all 478 worlds; D median 4, max 12; every variant at most 12 | all; median D |
| Faiths | reader checks F1 to F10 pass | a suppression in at least 55% of worlds; median cults at least 3; a faith in at least 95% | 0 reader errors; suppression 65%; cults median 3; a faith 96% | D |
| Vassalage | no `vassal` row open after either side ended (VS8) | a submission in 40% to 85% of worlds (VS1) | 0 rows in 478 worlds; VS1 62 and 68 | all; band D |
| Rarity census | | 8.4 | 8.5: no band miss; fewest items 4 (miss) | D |
| Not runaway | no bloc above 800 per mille for more than 1,000 years (`bloc_over_800_years` 0); at most 200 events per simulated year; P3-00 12.3's bounds | largest bloc soft 700 (4.1), reported per world | `bloc_over_800_years` 0 in every world; most events in a year 32 on D, 48 at 2048; largest bloc 605 on D, **726 at 512** (soft bound exceeded; 688 `civs4`, 586 `turbulent`, others below 540) | all |
| P5 participation: god camps | every present race founds a civilization and takes part in a P5 subsystem's event | each god camp in at least 90% of D worlds, **evil restated to a floor of 80% of D worlds and 45 of 50 under `meddling`** (Q-FA-05-1, 2026-12-09) | good 97.5%, neutral 100%, **evil 80.0%** (A 83, B 77 of 100); `meddling` 50, 50 and 47 of 50; `distant` 13, 18 and 6 of 20 | D; `meddling`; `distant` |
| P5 participation: monster kinds | | each kind in at least 10% of D worlds | troll 98%, ogre 85.5%, undead 82%, wyvern 80.5%, dragon 65.5%, giant 42.5%, ymrach 25.5%, ysgarth 25%, zhakul 13.5% | D |
| Every race in the factions | | each present race in a guild's chapter list or an order in at least 90% of worlds (faeries reported) | all six races in 200 of 200 worlds | D |
| Budget | | `generate` seed 0 1024 release at most **27.1 s** processor time (three runs); at most 4 min at 2048; `report --history` at most 2 s (8 s at 2048) | 26.35, 26.41, 26.36 s (wall 11.1 s); 2048: 105.4 s (wall 44 s); report 0.02 s and 0.05 s | D seed 0; 2048 seed 0 |
| Standing targets | | 17.1 | 17.1: all met but OR3, restated (L-C6) | D |

The evil-gods share is at its new floor with no margin. It fell from 89% at 0.33.0 and 83.5% at 0.36.0 to 80.0% with no god rule changed by the factions stage; FA-05 did not cause it, and the drift is open for P6 or the next change to the pantheon (22).

Not measured: the per-race shares by subsystem of the P5 participation row (orders only, from the census), VS7 and the bond lengths. The variant sets' medians and maxima (wars, standing settlements, summary length, orders, order and guild events, figures, living monsters) are in the validation review; every per-world cap of a default world (150 order events, 400 guild events, 12 orders) holds in every set: order events reach 103 with `civs4`, guild events 344 at 2048.

The `[stats]` and the world file are the sources; the scripts of the earlier validations are reused. The table, the census and the critic's notes are what Paul's review of the factions stage reads (FA-00 7.1).

# Part 5. C1 and C2 (built; Paul's yes of 2026-12-09)

Both are built (lead ruling L-C1 before Paul's answer, then Paul: "for 1-3 I agree with your recommendations", 2026-12-09). Each adds one required field to `history.orders`, appended after `side_battle_max`, C1's first, and one rule; with its field 0 the 0.41.0 rule holds exactly (audit).

**Fixture roots (lead ruling L-C4).** The fixture data roots `worldgen/tests/data/geo` and `geo-small` and the `ORDERS_TOML` of `p3_01_history_data.hpp` stay byte copies of `game/data`, with both fields **1**, so P3-01's invariant that they are copies of the shipped data holds and `shipped_content()` stays the shipped content. "Default 0" means the code default of a hand-made tuning that omits the field (`OrdersTuning{}` in C++, `CLOSE_FIELDS` in the reference); a fixture that wants 0 names it (`small_fields_zero()`). r1's "fixture roots and `ORDERS_TOML` carry 0" was wrong and is withdrawn.

## 10. C1: late founding windows (Q-FA-04a-5)

**Field**: `late_window` int(0, 1); shipped **1**; code default 0 for a hand-made tuning that omits it (L-C4 above; `orders-small`, `orders-forced` and the fixture roots take the shipped values).

**Rule** (amends FA-04 1 Y_open/Y_close, 3.3, 4.1, 4.2). For a civilization c of race r with A = `race.awakening_year` of r:

```
if late_window = 1 and A > Y_open:
    Y_open(c)  = A + (E − A) × open_permille  div 1000
    Y_close(c) = A + (E − A) × close_permille div 1000
else:
    Y_open(c) = Y_open;  Y_close(c) = Y_close
```

- 4.1: an event e gives an entry (e, c, ch) only when year(e) ≥ Y_open(c); 3.3's "events before Y_open give no occasion" reads Y_open(c) per entry.
- 4.2: the first skip becomes `skip unless Y_open(c) <= Y < Y_close(c)`.
- 4.4 (the record founding) is unchanged: it still waits for the world's Y_close and a world with no order.
- No draw is added; the draws of 4.2 are made for entries that were skipped before.
- As built (I-11, T-12): A is read from `HistoryInputs::races` (present races only). The scan keeps its world-window filter and, with `late_window` 1, drops the entries whose event year is below Y_open(c) of the entry's civilization; `foundings` skips an entry unless Y_open(c) ≤ Y < Y_close(c), and returns at once outside the world's window only when `late_window` is 0. An entry with civilization 0, or a race with no awakening year, keeps the world's window. A race awakening after E gives an empty window (`floor_div` of a negative span); the products are `checked_mul`.
- FA-04's invariant 3 (a founding other than the record one lies inside the window) reads the realm's window Y_open(c), Y_close(c) when `late_window` is 1 (T-14).

At 1024 with E = 6000: humans (A 4,932 to 5,006) get about 5,145 to 5,786; orcs (A 5,543 to 5,637) about 5,634 to 5,927. Every other race awakens before Y_open and keeps the world window.

**What it moves**: orders founded by humans and orcs, late in history; every keyed draw after the first such founding (faction, site and figure ids); the order term in late battles; betrayals and the bloc through who wins.

**Targets**: L1 worlds where a human realm founded an order, and L2 the same for orcs: reported, expected low (few great wars, heroes or relics in 600 years); at least **1 of 200** each, else the lead decides whether the rule stays. OR1 (median 3 to 8, max at most 12), OR2, OR5, OB5 (max 150) hold. OR6 becomes "a 136 with `record` 0 after Y_close(c) of its `civilization`: 0". No calibration field; if L1 is 0, report it.

**Measured** (200 default worlds): a human realm founded an order in **76** worlds (A 31, B 45) and an orc realm in **62** (30, 32), far above the floor of 1; OR1 median 4, max 12; OR6 0. In the critic's sixteen worlds humans and orcs found 12 orders in years 5184 to 5900, eleven of them border orders and one holy (critic F2, accepted: they have about 600 years).

**Checks and tests**: invariant 14 item 9; the replay; one fixture world (`orders-late`, `orders-small` with `late_window` 1, at 512) in `-close-property-a`, where L1 and L2 are reported, not bounded (T-18); formula vectors of Y_open(c) and Y_close(c) in the golden.

## 11. C2: a hunt order fights at its seat only (Q-FA-04a-6)

**Field**: `hunt_seat_only` int(0, 1); shipped **1**; code default 0 for a hand-made tuning that omits it (L-C4).

**Rule** (amends FA-04a 1.2 item 4): for an order of charge 6 with `hunt_seat_only` 1, "near" is R = r only (the battle in the seat's own region), so its b(o) always holds `seat_battle_permille`. Other charges unchanged. No draw.

**What it moves**: fewer battles with a term (the critic counted 117 of 395 citations from hunt orders), so who wins some battles, and everything downstream of a battle.

**Targets**: OB1 reported (expected below 22.0%); OB3 at least 25% pooled kept (a miss is restated by the lead, since hunt orders gave part of the decisive 137s); wars, T16 and the guards of 17.1 hold. Measured before the betrayal step (17.2).

**Measured**: battles naming an order 21.7% of all battles (A 22.1, B 21.2); a hunt order among the named orders in 4.8% of the battles that name one (3.4, 6.3); OB3 36.5% pooled, so no restatement; wars and T16 hold (17.1). In the critic's worlds 16 battles cite a hunt order (117 of 395 citations at 0.41.0), and the 14 `order_fought` lines of hunt orders are at their own seat.

**Checks and tests**: FA-04a invariant 1 (term replayed) with the field; a formula vector for a hunt order in a neighbour region (no term) and in its own (term).

# Part 6. Catalogue, schema, checks, tests

## 12. Catalogue and schema

| Kind | Appended | Range |
| --- | --- | --- |
| 22 `battle`, 23 `battle_at_pass`, 71 `allied_battle`, 85 `battle_led` | role `order` faction; value `ordered` | 0-12; 0-1 |
| 132 `guild_founded` | value `opener` | 0-16 |
| 137 `order_fought` | value `clause` | 0-3 |

Each appended after the kind's last role or value (next sequence number: role `order` 3 on 22 and 23, 5 on 71, 7 on 85; value `ordered` 3 on 22, 4 on 23, 71 and 85; `opener` 7 on 132; `clause` 6 on 137). `docs/specs/schema.md` section 6's rows carry them, and its changelog a "no schema change" row for 0.42.0. **Schema stays 20** (FA-00 4.3; R-g7). Proposals entry text for the lead: "FA-05: a role and a value on the battle kinds 22, 23, 71 and 85, values on 132 and 137; no schema bump." No new stream, kind, table, column, code or relation key. `history.conflict.allied_strain_permille` keeps its value 160 (3); `history.orders` gains `late_window` and `hunt_seat_only` (10, 11).

## 13. Reader checks (both readers, the same first error)

| # | Change | Reason text |
| --- | --- | --- |
| O8 (amended) | when the catalogue holds 137's `clause`: the 137's year equals its battle's year; `clause` = 0 when `at_seat` 0, else 1 + `telling` | as built |
| **O15** (new, in `order_checks.cpp` after O14) | for every battle (22, 23, 71, 85) when the catalogue holds `ordered`: its `order` participants are exactly the orders whose service events (a 136 or a 139 with `outcome` 1 opening the `serves` row in force) are its causes of kind 136 or 139, ascending; `ordered` = 1 exactly when there is one | `corrupt table 'event': row <b>: battle e<b> names orders that do not match its causes` (T-2) |
| G13 (amended; r1 said G10, which is the 133's check) | when the catalogue holds 132's `opener`: `opener` as 5.3 from `occasion`, the year of the cause of class `occasion` that G13 finds, and the 132's year | G13's message: `guild_founded e<id> occasion <o> band <b> and its causes disagree` (I-4, T-1) |
| V14 (tightened, FA-01a A1) | **only when the catalogue is 0.42.0's**, told by kind 22 `battle` holding the value `ordered` (lead ruling **L-C3**): a 125 with `motive` 3 cites a 58 whose `race_a` and `race_b` are the rebel's and the overlord's races (either order) and whose `change` is 0 (a turn into hatred). With an older catalogue FA-01a's V14 stands (any `disposition_turned`) | as built (V14's message) |
| Generic relation type check | also in `HistoryView::load` (7 item 12) | unchanged text |
| Reader order (lead ruling **L-C2**) | O1 to O12, then O14, then O15 (only when the catalogue holds `ordered`), then O13, in both C++ readers and the reference, for every catalogue that holds O14 (0.41.0 and 0.42.0). The C++ always ran this order; the reference changed | |

A check of a new value runs only when the catalogue has it (FA-04a I-9), so older fixtures keep their checks. **Why L-C3**: H24 to H30 hold a motive-3 rebellion citing a turn of goblins and orcs into wariness (`change` 2), which the tightened V14 refuses; under the gate those fixtures keep FA-01a's rule. H31, the one fixture with the 0.42.0 catalogue, was fixed at its source: `fa_05_h31_fixture.py` turns a motive-3 rebellion without a hatred turn into motive 0 citing its submission only (its expected file did not change). `fa_01a_h25_fixture.py` still writes the wariness citation, valid for its catalogue. A named helper for such catalogue gates is open (audit A4; 22).

## 14. Invariants (every seed; property tests and `check-world --replay`)

Every invariant of P5-02 to FA-04a holds as amended, and:

1. **137 timing**: every 137 has the year of the battle it cites and a greater id; no 137 is written in a Q4 step (checked on rows as no 137 in a quiet phase, T-13); every record of FA-04a 1.6 that FA-04a 2 would accept, judged after steps 1 to 4 of that pass, gets its 137 in the same step, E − 1 included (audit A2).
2. **Battle orders**: 13's O15 on every battle.
3. **Betrayal**: a 67 still exists only as P5-04 6.6 and P5-11b deed 3 write it (unchanged rules; only a value moves).
4. **Opener** as 5.3; **clause** as 5.1.
5. **Code-only changes** (7) change no world byte: shown once by the engineer (16.2 item 9).
6. **Pins**: P_O and P_F as 6 items 3 and 4; every 130 and 131 of a world appears in its summary while |P_F| < 4.
7. **Bloc**: `bloc_over_800_years` 0 in every world of every set.
8. **Budget** (hard): at most 150 order events in any default world.
9. (C1, `late_window` 1) every 136 with `record` 0 has Y_open(c) ≤ year < Y_close(c) for its `civilization`.
10. (C2, `hunt_seat_only` 1) a hunt order's service event is a battle cause only when the battle's region is its seat's region.

As built, the property suites and the replay hold every invariant; `check-world --tuning shipped --replay` gave 0 differences and 0 problems on shipped seeds 0 to 9 at 1024 and 0 to 4 at 512 (integration, after every change) and on seeds 20 to 39 at 1024 (validation). The audit's one-world check (seed 3 at 512) found its three 137s in their battles' year.

## 15. Determinism notes (for the auditor)

- H1 moves where step 5 runs, not what it computes: it reads `order_parts_` (appended in battle order) past `parts_seen_`, groups in record order, no draw. Subsystem order fixes that conflict's T6 precedes the orders' T6.
- The battle's `order` participants come from `battle_terms` (ordered map, ascending faction id), the same list that yields the causes; written in that order.
- `opener` and `clause` are integer functions of stored values and event years.
- 7's refactors must leave every world byte unchanged: the cross-preset comparison and the replay show it; `history-local-chance` is a lint rule only.
- The census script reads world files and is outside the output path.
- C1: integer products bounded by E ≤ 12,000 and permilles ≤ 1000. C2: one comparison. C1's one new input, the races' awakening years, comes from `HistoryInputs::races`, which resume already round-trips; no new stream (the existing founding key (e, c, ch) is drawn for entries that were skipped before).
- Ids after the first 137 shift against 0.41.0, and with them every key built from an event, faction, site or figure id: a version change, not a resume hazard (resume re-runs the history stage from the stored inputs).
- A choice's words are held in a vector; no buffer is sized for nine words in the renderer or the viewer.
- Report text from stored rows, integers and ordered lists (cross-platform contract).

## 16. Tests required

### 16.1 Shards (new entries only; nothing added to an existing entry)

| Entry | Files |
| --- | --- |
| `worldgen-tests-close` | `history_close_fa05_test.cpp`: catalogue rows of 12, templates of 2.2 and 5 at each value, the golden vectors and lines, readers (O8, O15, G13's opener, V14, the generic check in both readers), report v22 on H31, the code-only fixes of 7 that have a seam (items 2, 4, 5, 8) |
| `worldgen-tests-close-property-a` | `history_close_fa05_property_a_test.cpp`: `orders-small` seeds 0 to 9 and `orders-forced` 0 at 512 with their golden cases, `zero` (I0), invariants of 14, the pins of 6 items 3 and 4; resume (P3-04 16.3) on worlds whose battles name orders; C1's `orders-late`; both fields at 0 |
| `worldgen-tests-close-property-b` | `history_close_fa05_property_b_test.cpp`: shipped seeds 0 to 9 at 512, threads |
| `worldgen-tests-slow-close` | the slow suite `close-fa05-slow` of the property-b file: shipped seeds 0 to 19 at 1024 with the golden cases; `turbulent` and `civs4` seeds 0 to 4 at 1024; `--history-span 12000` seeds 0 to 2 at 512 with GU0's capital rule and its exemptions checked from the rows (item 42) |

Support headers: adapter `fa_05_api.hpp` with `fa_05_api_impl.hpp` (the span-12000 world and the seams of 7 items 2, 4 and 8), checks `fa_05_checks.hpp` (the port of the vectors, the row checks, one world's checks and golden case lines). Older checks that list a battle's roles or values, or the 137's values, admit the appended ones (headers of existing entries, no case added).

**As built, older tests edited for superseded rules** (no case added): ten-word choices refused became seventeen allowed and eighteen and nineteen refused (`history_engine_render_test.cpp`, `history_alliances_p504a_unit_test.cpp`); hand-written battle rows gain `ordered` 0 (`history_monsters_render_test.cpp`, `history_engine_r17_test.cpp`, `history_engine_r19_test.cpp`); `p5_04_alliances_data.hpp`'s `with_p506_templates` inserts 2.2's clause; `history_orders_data_test.cpp` reads 137's four-word `clause` choice; `fa_04_api.hpp`'s shipped tuning carries both new fields (FA-04's invariant 3 reads C1's window); `order_summary_pinned` is skipped after 0.41.0 in the FA-04 and FA-04a property headers (checked by `-close-property-a`); the `[stats]` offsets +1 for `faith_summary_pinned`; version literals 0.42.0 and `# worldgen history v22`. Witnesses lost to moved histories and no longer required: `spoils_shared` in `alliances-small` and `aid` in `depths-small` seeds 0 to 9 (both occur in the report worlds and in shipped worlds at 1024).

**Measured** (validation): every entry passes on the five Linux presets (123 of 123; slow 36 of 36). Longest entries: `-orders-fa04a-property-a` 156 s release, 690 s `linux-gcc-debug`, 733 s `linux-clang-debug`; `-close-property-a` 143, 638 and 681 s; `-slow-close` 877 s. All are far below the 3,600 s timeout; `windows-msvc-debug` is expected at about three times the debug figures.

### 16.2 Required tests

1. Catalogue: the appended roles and values with their ranges; a world of 0.41.0's catalogue read by both readers without the new checks.
2. H1: a 137's year equals its battle's; a part recorded in E − 1's T6 gets its 137; a part whose order fell between T4 and T6 of the step (realm ended in conflict's T6) gets a 137, since S(o) is unchanged until the next T4; none in Q4. Rows cannot show the step's order, so the last case reports the 137s whose realm ended in their year and leaves the rule to the replay.
3. Battle rows: the `order` participants equal the cited service events for led, unled, at a pass and allied battles; none on the loser's side; `ordered` 0 with no list.
4. Templates: each battle kind with 0, 1 and 2 orders; 137 at each `clause` and `decisive`; 138 and 139 at each `outcome`; 133 and 135 at each `how`; 132 at each `opener`. As built these are checked on the rendered events of generated worlds and on H31's sentences (the choice forms are P3-04 8.4's, already tested), not on a hand-made event per value (T-4).
5. Report v22 on **H31** (`worldgen/tests/data/history-report/h31-v22.toml` and `.expected.txt`, from `fa_05_h31_fixture.py`, built from H30): a battle naming two orders, a 137 of each `clause`, a stale and a fresh 132, a 135 and a 133 with `how` 2, a 138 and a 139 that disband, `tribute 1 time`, a rebellion ended by a truce and one by `search_abandoned`, a 130 and a 131 pinned, an `orders:` line with a master, `faith_summary_pinned`; both levels. Built as: H29's two 137s cite battles of year 9999 of the same war, so O8's year rule holds (T-8); the truce and `search_abandoned` rebellions use H24's two open bonds, c9 under c2 with the one tribute and c5 under c2, since two war rows of one pair in one year collide in `relation`'s key (T-9); H28's six 132s all cited occasions older than 100 years, so the trade e1982 and the cult events e1983 to e1986 move to 9750 with the rows they open or close, and one 132 cites a fresh occasion (T-10); the motive-3 rebellion without a hatred turn becomes motive 0 (L-C3).
6. Readers: O8, O15, G13's opener and V14 on corrupt copies of an `orders-forced` world (and a vassalage fixture for V14), exact messages, both readers the same first error.
7. Code-only fixes: `hidden_in` and `figure_name` by value (compile-time checks in `fa_05_api_impl.hpp`); 7 item 5 through FA-03a's seam; `vacancy_of` against O11's port. The fatal texts of 7 items 3 and 7 have no seam, since the readers keep both unreachable, and are not tested in C++ (T-6).
8. Property: 14's invariants on 16.1's seeds; resume.
9. Byte identity of 7: on shipped seed 0 at 512, a build with only 7 applied equals 0.41.0, `meta` included (7, "Byte identity").

### 16.3 Reference, goldens and test-writer items

- `fa_04_orders_reference.py` learns H1, 2 and 5.1 behind `use_042()`; `p3_conflict_reference.py` writes the battle's `order` role and `ordered`; `fa_03_guilds_reference.py` learns 5.2's 133 and 135 and 5.3; `fa_01_vassalage_reference.py` V14 and the notes of 6 item 6; `p3_report_reference.py` v22; `p3_data_reference.py` 0.42.0 (templates, `allied_strain_permille`, C1/C2 fields if built); `fa_05_serve.py` runs the older references at 0.42.0. The reference runs O14 before O13 (13, L-C2). As built also: `p3_engine_reference.py` allows seventeen-word choices (`RENDER_R42`); `p4_markers_reference.py` and `p4_browser_reference.py` learn `--version 0.42.0` (the browser's default), and the browser reference's `orders:` segments carry 6 item 7's `, master ` and a tagged figure segment (L-C5); `p3_report_reference.py` defaults to 0.42.0; `fa_04_orders_reference.py check-world` switches by the world's `generator_version`. `fa_05_serve._on()` sets the vassalage flag only and turns the guild side on itself, and its catalogue hook re-applies the guild reference's `use_042()`, so a served chain never builds a world on an older catalogue.
- `check-world --tuning shipped --replay`: planned 0 differences on shipped seeds 0 to 19 at 1024 and 0 to 9 at 512 before the merge, widened by validation to 20 to 39 at 1024. **As run**: 0 differences and 0 problems on seeds 0 to 9 at 1024 and 0 to 4 at 512 (integration) and 20 to 39 at 1024 (validation); seeds 10 to 19 at 1024 and 5 to 9 at 512 were not replayed.
- **Golden** `worldgen/tests/golden/fa-05-close.txt` from the references: catalogue and template lines, `opener` and `clause` vectors, the betrayal share definition on two worlds, world cases `orders-small` seeds 0 to 4, `orders-forced` 0, `zero` 0 at 512 and shipped 0 and 1 at 1024 (battles naming orders, 137 years, `table history`); C1 and C2 vectors if built. Every world golden is re-recorded once from its reference after the cross-preset comparison (generator 0.42.0, report v22); `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt` and the kept lines of `p1-07-identity.txt` must not move.
- **As recorded**: the world cases of `fa-05-close.txt` follow `allied_strain_permille` (T-19); since it stayed 160, the test writer's file (recorded with `root-042`, the same shipped values) was byte-identical on re-run from game/data. Re-recorded from the references through `fa_05_serve.py`: `p3-01-data`, `p3-04-engine`, `p3-05-peoples`, `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`, and the world lines only of `fa-04-orders` and `fa-04a-orders`; unchanged: `fa-05-close`, `fa-03a-guilds`, `fa-01a-vassalage`, `p3-03-chronology`, `core_vectors`, `p3-02-names`, the p1 goldens and `p1-07-identity`. Validation recorded `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the no-data hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp` (they move with `meta`'s version).
- **Fixture expected files**: H22 to H28 take the v22 header only (no other line differs from the reference's v22 report), H24 and H25 also `tribute 1 time` and `1 person`; H29 is rewritten by `fa_04_h29_fixture.py` (header and masters); H31 by `fa_05_h31_fixture.py`. **H30**: `fa_04a_h30_fixture.py` cannot run at 0.42.0 (it picks up the 0.42.0 catalogue and reports "PROBLEM sentences"), so H30's expected file was edited from the reference's v22 report of the unchanged `h30-v21.toml`: the header and four `orders:` lines per level (open, 22).
- Test-writer items: `p5_07_depths_reference.py` invariant 12 sees a secession (item 17); `fa_01_vassalage_reference.py check-world --replay` honours `--monster-pressure` (item 20); the FA-02 fixture witnesses restored by re-picked seeds at 0.42.0, or the item named in the tests notes with the golden case that still holds it (item 34); `fa_02_faiths_reference.py` usage line and replay at the world's `--divine-activity` (item 35); `cli_history_test.cpp` says "nineteen" (item 47; twenty if 16.4 adds a case); `p5_04_alliances_reference.py check-world` reads schema 20 and admits war rows opened by 123 and 128 (item 81); the census script (8.1). As built: items 17, 20, 35, 81 and the census are done (`p5_04_alliances_reference.py` reads schemas 12 to 20; `fa_02_faiths_reference.py check-world` defaults to `--tuning shipped`); item 47 needed no change (`cli_history_test.cpp` already said "nineteen"); item 34 was not done, since its seeds can only be re-picked on 0.42.0 worlds (22).

### 16.4 Hash cases

Nineteen cases stay. `fa-orders-exile-1024` keeps seed 255 if at 0.42.0 it still holds an order in exile at E, a battle naming an order and a decisive 137; otherwise validation re-picks among default seeds 0 to 299 at 1024 by those three, preferring a seed with a wild seat, and (if C1 is built) one with a human or orc order. A record founding is not sought: it exists only in a world with no other order (FA-04 4.4), so it never meets an exile, and it draws nothing; it stays with the fixtures and the replay (item 74).

**As built**: seed 255 at 0.42.0 holds no order in exile at E (9 orders, 51 battles naming an order, 2 decisive 137, no wild seat), so validation re-picked. Of default seeds 0 to 299 at 1024, 17 hold all three witnesses; two of them (16 and 138) also hold a human and an orc order, one (172) a wild seat but no human or orc order. The case is now **seed 138** (`--seed 138 --map-size 1024`): six orders (four border, one holy, one hunt; hosts goblin, elf, goblin, human, human, orc), one in exile at E (a human border order), one keeping watch (goblin), 16 `order_fought` of which 2 decisive, 39 battles naming an order, 6 seat losses, 2 `order_bereft`, 4 masters, 1 chapter; no wild seat; summary 718 lines. Nineteen cases; all identical across the five Linux presets (`compare`), and `world-hashes.sh expect` passes on each.

### 16.5 Viewer (viewer engineer; no viewer code change expected)

- Check worlds: world bytes change, so `gdext/scripts/scan_check_worlds.sh` re-picks the seeds if a witness is lost, and gains the items `battle_order` (a battle with an `order` participant) and `tower_ended` (a kind 4 site with an ending). `gdext-terrain-check` keeps seed 43 and stays green.
- New check **O6** (`--expect-battle-order`): the first battle naming an order: its rendered text (from the library) holds the order's name, its event detail lists the order as a participant link, and following it selects the order.
- New check **M24** (`--expect-ended-tower`): an ended tower is drawn and has hover text at its ending year − 1, and is not drawn at its ending year (markers draw open sites only); its browser block names the ending event.
- Existing O1 (`--expect-order-exile`) keeps an order in exile on a check world (FA-00 8's FA-05 line).

**As built** (no viewer code changed; both checks run through the generic event detail, links and markers):
- O6 takes the first battle of kinds 22, 23, 71 or 85 with a participant of role `order`: the library's rendered sentence in its event detail holds the order's name, the detail lists the participant `order` with the link `fa<o>`, and following it selects the order on the Factions tab.
- M24 takes the first tower (site kind 4, ascending id) with an ending; information only in a world with none. At its ending year − 1 it has an entry with glyph `tower` and M11's hover text, also under the mouse unless another tower covers it, and no entry in its ending year. "Its browser block names the ending event" is read as: the viewer has no browser block for a site, so the check follows the tower's link `si<id>`, which selects its place (its town, or its region for a wild tower), and requires the site's `ending_event` among that place's events at full.
- `scan_check_worlds.sh` gains the witnesses `battle_order` (a battle line whose refs hold `order=fa<id>`) and `tower_ended` (a `tower` or `library` line in `[sites]` with `; ended`). Of seeds 0 to 399 at 512, 379 have `battle_order` and 391 `tower_ended`; no seed has every real-world requirement. Check worlds at 512, three history worlds: seed **81** the real world (O0, O2, O3, O5, O6, M12, M24), seed **20** depths and vassal (M13 to M15, V0, V1, O4; replaces 85), seed **282** pantheon (G0 to G2, O1, and B18, moved from the real world since 81 lacks a cast-out artifact). `gdext-terrain-check` keeps seed 43.

### 16.6 World critic

Reads sixteen default worlds at 1024 (seeds 0 to 7 and 100 to 107, as FA-04a), full and summary: the changes of 2 and 5 and 6; then the stage as a whole for Paul's review, including the earlier notes of item 16, each marked fixed, standing-accepted or new.

**As read** (not blocking): items 27, 40, 53, 58, 59, 60, 61, 62, 66 fixed; 63 fixed for seat losses and, for masters, through the `orders:` line; 24 not seen (F7); 64, 67, 68 standing, accepted. Item 16's older notes were not re-read in full; no renewal stream, `deep:` omission or Butcher stutter was seen. New notes: F1 the double "with" of allied battles (2.2; carried, 22) and F7 the unseen crushed note (6 item 6; carried, 22); F2 to F6, F8 and F9 accepted (human and orc orders nearly all border orders; an order sworn against its own overlord a year after the submission, a seed for P6; a hero founding a guild and a hunt order in one year in 5 of 16 worlds; masters all opening "After the death of" and absent from summaries; one seat lost five times; "gathering the veterans" in 9 of 96 guild foundings; dwarves and orcs never vassals and dwarves founding only holy and horror orders).

## 17. Targets and calibration

### 17.1 Targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199)

| Target | Bound | 0.41.0 | 0.42.0 (A / B; pooled) |
| --- | --- | --- | --- |
| Wars, median | 23 to 28 each sample | 25 / 26 | 25 / 26 |
| T16 repeated battles | at most 2 per thousand pooled | 1.52 | 1.35 / 1.44; 1.39 |
| Standing settlements, median | at least 81 | 83 / 88 | 81.5 / 89 |
| A living monster at the end (M4) | at least 85 of 100 each sample | 99 / 98 | 95 / 97 |
| A lair on a former settlement (M4b) | average at least 65, neither below 60 | 82 / 87 | 80 / 81 |
| Summary length, default median | at most 800 lines each sample | 701 / 706.5 | 703.5 / 704 |
| Processor time, `generate` seed 0 1024 release | at most 27.1 s (three runs) | 26.32 s | 26.30, 26.32, 26.30 s (calibration); 26.35, 26.41, 26.36 s (validation) |
| B1 betrayals (3) | at most 20% pooled (fallback 3.2) | 22.7% | 20.0% / 18.6%; **19.3%** |
| Largest bloc | soft 700; hard `bloc_over_800_years` 0 | 656; 0 | 605 / 588; 0 (726 at 512, 4.1) |
| OB2 137 per world, median | at most 6 each sample | 5 / 4 | 4 / 5 |
| OB3 worlds with a decisive 137 | at least 25% pooled | 31% | 34 / 39; 36.5% |
| OB5 order events | median at most 40; max at most 150 | 11; 53 | 12, max 75 / 12.5, max 51 |
| OR1 orders, median / max | 3 to 8; at most 12 | 3; 11 | 4.5 / 4; max 12 |
| OR2 worlds with only the record order | at most 10% | | 1 / 0 |
| **OR3** founders who are heroes or champions | at least **18%** pooled (restated from 20%, lead ruling **L-C6**) | 21.5% | 20.1 / 18.2; **19.1%** |
| OR4 ruler founders | at least 30% | | 80.9% pooled |
| OR5 worlds with a border, pass, holy, horror, relic order | as FA-04a | | 91, 7, 49.5, 17.5, 34.5% pooled |
| OR6 record founding after the close | 0 | | 0 |
| OR9 hero or champion master | at least 30% | | 83.5% pooled |
| GU1', GU2 | 65%, 50% pooled | | 68.5%, 52.2% |
| RB1, RB2 | 25% pooled, 0 | | 19.1%, 0 |
| OC1, OC2 | unchanged | | 56.9, 53.5 pooled |
| DR1, DR2, RT1 | as FA-04a | | 16.5, 4, 91.3 pooled |
| SU1, SU2 | 0 | | 0, 0 |
| Guild events, median / max | max under 400 | | 94.5 / 199 |
| CI1 corruptions cited | at least 60% pooled | | 77.0% |
| AR8 most figures in a world | at most 320 | | 294 |
| GU6 chapters by the top-up | at most 10% | | 2.8% |
| VS1 to VS6 | as FA-01a | | all met (VS1 62 / 68; VS3 27.3%; VS5 52.8%; VS6 32 worlds) |
| DP and GW rows (as restated in 4.2) | as P5-07 | | DP2 to DP6, GW1 met; **GW2 8.9% pooled, DP1 33 on A, DP9 1.5 on A missed** (4.2) |
| Census | reported (8.4) | | 8.5 |

**Calibration as run**: one sweep (seeds 0 to 49 at the shipped values), then A and B once; no value moved (3.2). **OR3** missed FA-04a's 20% (19.1% pooled; 21.5% at 0.41.0); no order field may be moved by this calibration, and the lead restated the bound to **18%** pooled (**L-C6**), so the row is met as restated.

### 17.2 Calibration (data only; a separate Sonnet agent; at most 6 sweeps on seeds 0 to 49, then A and B once; a miss is reported, not looped on)

1. Sweep 1 at the shipped data with the FA-05 code (and C1, C2 if built): every target of 17.1.
2. If C2 is built and OB3 falls below 25% on the sweep: report it; no field is moved for it (the lead restates).
3. B1: if above 20% on seeds 0 to 49, `allied_strain_permille` 160 → 130, measure; if still above, → 110, then → 100; after each step every guard of 17.1 is checked, and a step that breaks one is undone and ends the B1 steps.
4. A and B once at the final value; B1 judged pooled; the fallback of 3.2 if missed.

No other field is moved. The census is reported, not tuned.

## 18. For P6 and the runtime

- A battle's `order` participants answer "which orders fought where they won" without replaying the term; P6's quest hooks (an order's victories near its seat) read them.
- 137s now share their battle's year, so a by-year chronicle of an order needs no offset.
- The realm `orders:` line's master is the report's view of M(o, E); the runtime reads it from the 136 and 140 rows as before.

## 19. Amendments

| Spec | Section | What |
| --- | --- | --- |
| P3-06 | 12 (kinds 22, 23) | role `order`, value `ordered` (2) |
| P5-04 | 8.1 (kind 71); AL7 | role and value (2); betrayal bound B1 (3) |
| P5-06 | 8.1 (kind 85) | role and value (2) |
| P5-04a | 21.4 | the tower ending as read in 4.2 |
| P5-07 | targets DP4, GW2 | 4.2 |
| P5-08 | the goblin regions guard | reported (4.2) |
| P5-00 | 8.3, the row "Every god camp" | evil camp: floor 80% of default worlds, 45 of 50 under `meddling` (Q-FA-05-1, 20) |
| P5-08 12.3 (through P3-04 8.4) | the words of a choice | at most seventeen (5.3) |
| P3-07 | report format | v22 (6) |
| FA-00 | 7.3 | largest bloc soft 700 (4.1); betrayals B1 (3) |
| FA-01a | 4.2, 4.3; V14 | the note of 6 item 6; `time`/`times` (6 item 5); V14 (13) |
| FA-02 | 13.1; 2.2; 7.1 | P_F (6 item 4); `hidden_in` by value; A3's failure (7) |
| FA-03 | 11.2 (133, 135); 3.2 | wording (5.2); `figure_name`, seam (7) |
| FA-03a | 3.3 (132); 12.2 G10 | `opener` (5.3) |
| FA-04 | 3.2; 4.1, 4.2; 12.1, 12.2; 14.1 item 3; 17.1 OR3 | step table (1); C1's per-realm window (10); 138 and 139 wording (5.2); `orders:` master (6 item 7); OR3 at least 18% (L-C6) |
| FA-04a | 2; 7.2, 7.3; 8; 11; 10.1 OR3 | H1 (1); `clause` (5.1); pins (6 item 3); O8, O15, reader order (13); C2 amends 1.2 and C1 FA-04 4.1, 4.2 (both built); OR3 at least 18% (L-C6) |
| `schema.md` | 5, 6 | 12 |

Each has a dated amendment note (2026-12-09) after its status paragraph pointing here, as FA-04a r2 did; `schema.md` has the rows of 12 and a changelog row.

## 20. Questions for Paul

All three were decided by Paul on 2026-12-09: "for 1-3 I agree with your recommendations".

- **Q-FA-04a-5** (10). **Recommendation**: yes, build C1: human knights are the type of a knightly order, and the change is one field and one window rule. Built before the answer behind `late_window`, shipped 1 (lead ruling L-C1). **Decided**: yes; late founding windows stay on.
- **Q-FA-04a-6** (11). **Recommendation**: yes, build C2: an order sworn to hunt monsters defends its own hall but does not march to the realm's wars; the critic found the opposite incoherent. Built behind `hunt_seat_only`, shipped 1 (L-C1). **Decided**: yes; hunt orders help only at their seat.
- **Q-FA-05-1. Evil gods acting in fewer than 90% of worlds.** P5's exit check wants each god camp to intervene in at least 90% of default worlds; evil gods were at 89% at 0.33.0 and 83.5% at 0.36.0, and absent from 3 of 50 `meddling` worlds against "every world". The acts follow each god's regard for realms of its camp and their deeds; nothing in the factions stage aims at them. **Recommendation**: accept the measured share with a floor of 80% for default worlds and "at least 45 of 50" under `meddling`; a rule to raise it (an evil god acting for a corrupted ruler, say) can come with P6's quest hooks. **Decided**: the bar is restated to a floor of **80%** of default worlds and **45 of 50** under `meddling`. Measured at 0.42.0: 80.0% pooled (A 83, B 77 of 100) and 47 of 50, at the floor with no margin; the drift since 0.33.0 is open (22).

## 21. Readings (for the lead's proposals entry "Factions: FA-05 stage close")

- **C-R1** An `order_fought` is written by the orders' T6 pass in its battle's year (1).
- **C-R2** A battle names the orders that fought beside its victor as participants; the text says so (2).
- **C-R3** Betrayals are calibrated by `allied_strain_permille` alone, with a fallback restatement to at most 23% (3). As built B1 was met at the shipped 160 (19.3% pooled).
- **C-R4** The largest bloc's soft bound is 700, the shedding share of the bloc rule; the hard 800 stands (4.1).
- **C-R5** DP4's per-world bound is 8; GW2 is pooled; P5-08's goblin regions guard is reported; P5-04a 21.4's tower ending is read at the figures pass (4.2).
- **C-R6** The rarity census script lives in `tools/census/`; retired kinds and natural background (135, 138, `faith_to_overlord`, `order_seat_taken`) are never items; `freed_by_fall` joins the very rare by name; nothing is tuned to meet the census in FA-05 (8).
- **C-R7** A stale guild occasion (older than 100 years) opens "In the years after" (5.3).
- **C-R8** No twentieth hash case: a record founding never meets an exile (16.4). `fa-orders-exile-1024` is seed 138 at 0.42.0.
- **C-R9** A choice may hold up to seventeen words (5.3).

Lead rulings of 2026-12-09, written into the sections named:

- **L-C1** C1 `late_window` and C2 `hunt_seat_only` are built and ship as 1 (Part 5); Paul then answered yes to both.
- **L-C2** The order readers run O14 before O13: O1 to O12, O14, O15, O13, in both C++ readers and the reference (13).
- **L-C3** The tightened V14 applies only to a 0.42.0 catalogue, told by `battle` holding the value `ordered` (13).
- **L-C4** The fixture data roots and the `ORDERS_TOML` mirror are byte copies of `game/data`, both fields 1; "default 0" is the code default of a hand-made tuning that omits a field (Part 5).
- **L-C5** The `orders:` line names the master by display name (6 item 7).
- **L-C6** OR3, founders who are heroes or champions, is restated from 20% to 18% pooled; measured 19.1% (17.1).

Paul's decisions of 2026-12-09: Q-FA-04a-5 yes, Q-FA-04a-6 yes, Q-FA-05-1 the evil camp's floor 80% and 45 of 50 under `meddling` (20).

## 22. Open after it

For Paul's review of the factions stage, then the follow-ups after it, P6 or the next change to the part named.

- **World critic F1** (carried to the follow-ups after Paul's review): an `allied_battle` with an order reads "with" twice ("..., with the Zeexsnuzz Mob, in the Fey Leas, with the Sworn Band of the Red Rampart at its side"; 28 lines in 16 worlds), and it is unclear whose side the order is on. The critic suggests "and" for the order clause when the ally clause is present, or the order before the place.
- **World critic F7** (carried): the crushed note "The rebellion came to nothing" (6 item 6) appeared 0 times in sixteen worlds; it is covered by H31 only. Count it over 100 default worlds.
- **The other critic notes** F2 to F6, F8 and F9 are accepted (16.6).
- **Evil gods** at 80.0% of default worlds and 47 of 50 under `meddling`: at the restated floor with no margin, a drift from 89% at 0.33.0 that FA-05 did not cause. For P6 or the next change to the pantheon.
- **Misses reported, not tuned**: GW2 goblin share of wakings 8.9% pooled against 10% to 30%; DP1 depth-3 worlds 33 on A against 40 to 90; DP9 dwarven regions median 1.5 on A against at least 2; the largest bloc 726 in one 512 world against the soft 700 (the hard bound holds everywhere); the census's fewest items in a world 4 against 5; OR3 19.1%, met only as restated (L-C6).
- **Audit advisories**: A1, the `order` role allows 12 participants while `world_orders_max` accepts up to 64 (raise the role's maximum or cap the field at 12); A2, an order ended by step 3 of E − 1's pass gets no 137 for that year's battles (written into 1 and 14 item 1); A3, `HistoryView::load` still runs none of the digest reader's earlier table checks, so first errors can differ on a file with two defects (older than FA-05); A4, a named helper for catalogue-version gates such as L-C3's; A5, cost only (`report_master_of` walks every event per serving order, the 138 pin uses `std::find`, the view reads `relation` twice). A6 is closed: no world of 478 aborted on the new fatal texts.
- **Tests and fixtures**: `fa_04a_h30_fixture.py` cannot run at 0.42.0, and H30's expected file was edited from the reference's report (16.3); `fa_01a_h25_fixture.py` still writes a motive-3 rebellion citing a wariness turn (valid under L-C3 for its catalogue); FA-02's dropped fixture witnesses (item 34) were not re-picked; the replay did not cover shipped seeds 10 to 19 at 1024 and 5 to 9 at 512; the recomputation of B1 at 0.41.0 and the motive split of the 67s, the census at 0.41.0 and its comparison, VS7, GU3 and the per-race shares by subsystem were not measured.
- **Test time**: on the debug presets `-orders-fa04a-property-a` takes 690 s (`linux-gcc-debug`) to 733 s (`linux-clang-debug`) and `-close-property-a` 638 to 681 s; split them before a stage adds tests to them (`windows-msvc-debug` at about three times).
- **Carried from section 0** with disposition c: items 21, 23, 25, 29, 30, 38, 46, 50, 55, 76, 79, 82, 83, 84, with the owners named there.

## Revision notes

- r1 (2026-12-08): first text, from FA-00 r2 (3.1, 3.4, 6, 7, 8), FA-04a r2 (17 and the code it names), FA-04 r3 (1 to 4, 12 to 14, 17, 26), FA-03a r2 (9, 12), FA-03 r3 (16.2, 22, 25), FA-02 r3 (14.2, 22, 25), FA-01 r3 (17.2, 25), FA-01a r2 (4.2, 8, 9), P5-07's targets, the reviews named in 0, `docs/reviews/p5-exit-check.md`, `docs/reviews/rarity-census-0.33.0.md`, `docs/reviews/fa-01-calibration.md`, proposals "Rarity targets" and "Factions: FA-04a orders in battle", the questions file, `game/data/history/{orders,alliances,conflict,report}.toml` and `worldgen/src/history/{alliances,figures}.cpp`, `worldgen/src/inspect/{history_report,markers}.cpp`, `worldgen/src/history/event_catalogue.cpp` (the `all` and `with` forms) at 0.41.0.
- r2 (2026-12-09), as built: the lead's rulings L-C1 to L-C6 and Paul's decisions of 2026-12-09 (20, 21); C1 and C2 built and shipped on (Part 5), with r1's "fixture roots carry 0" withdrawn (L-C4); the engineer's readings I-1 to I-12, the test writer's T-1 to T-19 and the integration notes folded into 1, 2, 3, 5, 6, 7, 8, 10, 13, 14, 15 and 16 (the 132's opener checked in G13, not G10; the seventeen-word choice; the master's year and display name; V14's catalogue gate; the reader order); the measured values of calibration and validation in 3, 4, 8.5, 9 and 17 with the misses named; the hash case on seed 138 (16.4); the viewer's checks O6 and M24, the scan witnesses and the check worlds 81, 20 and 282 (16.5); the critic's read (16.6); `schema.md` rows; section 22. Sources: `docs/reviews/fa-05-impl-notes.md`, `fa-05-tests-notes.md`, `fa-05-integration-notes.md`, `fa-05-calibration.md`, `fa-05-stage-close-validation.md`, `fa-05-stage-close-audit.md`, `fa-05-stage-close-world-critic.md`, `gdext/README.md`.
