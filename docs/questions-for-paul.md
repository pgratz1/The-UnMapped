# Questions for Paul

A tally of every question the specs, reviews, `proposals.md` and `CLAUDE.md` put to Paul, as of 2026-11-25 (generator 0.28.0 on main with P5-04a).

**How to use it.** Write your answer in the `Answer` cell of a row, or change its status word. The lead then moves answered rows to section 2, records the decision in `docs/design/proposals.md`, and adds new questions at each merge. A question that was asked in a spec and again in `proposals.md` is one row with both sources. Where no decision could be found, the row says so.

**Count: open 1, decided 377, settled by phase approval 95.** (Rows that cover a range of question numbers are counted once per question.)

Contents: [1 Open](#1-open) | [2 Decided](#2-decided) | [3 Settled by phase approval](#3-settled-by-phase-approval)

---

## 1. Open

### Blocking

None.

### Not blocking

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-V3D-08-11 | Written confirmation from the WOODLAND author that the permission for the model shapes covers this use (three vegetation sets keep WOODLAND geometry; no WOODLAND texture is used). | Not needed for the merge; wanted before a public release. The sets can be replaced if it does not come. | `docs/specs/v3d-08-ground-cover-and-models.md` 20, `v3d-09-vegetation-variety.md` 17 | open; Paul will ask the author (2026-11-30; the repository is already public) |

(2026-11-30: Paul answered Q-P5-11a-5 to -8 and Q-P5-11b-1 to -5; the rows are in section 2.)

(2026-11-29: Paul answered Q-P5-11a-1 to -4 and closed Q-V3D-04-6; the rows are in section 2.)

(2026-11-28: Paul answered the seven questions of P5-11 artifacts; the rows are in section 2.)

(2026-11-27: Paul answered the five questions of P5-08 pantheon and cults; the rows are in section 2.)

(2026-11-26: Paul answered the five questions of P5-07 mountain depths; the rows are in section 2.)

(2026-11-25: Paul answered the two rows on monsters and lairs and on spoils; they are in section 2.)

Work the lead took from the answers (not questions): record a famine or plague in a large world's summary when its impact is significant (Q-P5-01-1), in the next stage that changes the report; recording a movie on Windows stays untested until a Windows machine is at hand (Q-P4-06-7).

---


## 2. Decided

### FA-03 guilds (answered by Paul on 2026-12-04; the test question on 2026-12-05)

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-FA-05-1 | Evil gods act in 83.5% to 89% of default worlds, against the P5 bar of 90% (and are absent from 3 of 50 `meddling` worlds). Lower the bar or make them act more? | Lead and spec writer: lower it: a floor of 80% of default worlds and 45 of 50 under `meddling`; a world whose evil gods stay silent is a fair variation. The build is not tuned for it. | spec FA-05 r1, section 20 | Decided 2026-12-09: as recommended; the bar is a floor of 80% of default worlds and 45 of 50 under `meddling`, and the build is not tuned for it. Paul: "for 1-3 I agree with your recommendations". Measured at 0.42.0: 80.0% (160 of 200) and 47 of 50, at the floor with no margin. |
| Q-FA-04a-6 | Should a hunt order (sworn to hunt monsters) help its realm in wars against other realms? As built every order's term counts; hunt orders are 117 of the 395 orders cited by battles in sixteen worlds. | Lead: either let a hunt order count only at its own seat, or leave it and treat the oath as the order's origin, not its limit. At 0.41.0 every charge counts alike; FA-05 (spec section 11) builds "a hunt order fights at its seat only" behind the data field `hunt_seat_only`, shipped on until you answer. | `docs/reviews/fa-04a-orders-in-battle-world-critic.md` | Decided 2026-12-09: as recommended; a hunt order helps in battle only at its own seat (`hunt_seat_only` 1, FA-05). Paul: "for 1-3 I agree with your recommendations". |
| Q-FA-04a-5 | No human or orc realm founds or serves a knightly order (0 of 200 default worlds). Both peoples awaken near years 4,930 to 5,640 of 6,000, after the founding window closes at year 4,800, so orders belong to elves, goblins, dwarves and faeries. Is that intended? | Lead: probably not; human knights are the type of a knightly order. Recommended: a realm that awakens late gets its own founding window, counted from its awakening FA-05 (spec section 10) builds it behind the data field `late_window`, shipped on until you answer; a no is a one-line data change before calibration. | `docs/reviews/fa-04a-orders-in-battle-validation.md` F1 | Decided 2026-12-09: as recommended; the late founding window stays on (`late_window` 1, FA-05). Paul: "for 1-3 I agree with your recommendations". |
| Q-FA-03-1 | Must every standing capital hold all the guilds of its side (two for its races' side, plus thieves and assassins) at the end of history, as a hard rule? Where spread has not reached a capital, a top-up in the last year founds the missing chapter (kept under 10% of all chapters). | Yes: the design says a realm's capital has all four guilds, and the game needs it. The spec does this. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "I agree" (2026-12-04). |
| Q-FA-03-2 | Who founds the thieves and the assassins? Thieves: a claimant in exile, else any exile. Assassins: a forsworn hero, a Butcher general or a figure exiled by a dark deed. Such figures are rare, so most assassins' guilds get a newly created founder (figure role `founder`). | Accept: a recorded figure where one fits, as the design asks, and a new founder otherwise. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "That is fine" (2026-12-04). |
| Q-FA-03-3 | Do guilds ever end? As specified a guild never ends; one that loses its mother house moves it to another chapter town. | Yes, guilds last to the present: the game needs all six in every world. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "Agree" (2026-12-04). |
| Q-FA-03-4 | Do guilds change history, or only record it? As specified they are founded, spread and are driven out, and change no other rule (no effect on wars, trade or figures). | Record only for now; effects can come with P6 or the runtime. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "OK" (2026-12-04). |
| Q-FA-03-5 | May a realm drive a guild out? As specified, rarely: the chapter closes, the guild is barred from that realm for 300 years, and the realm's capital is exempt from the all-guilds rule meanwhile. | Accept: it gives guilds a few stories without a stream of events. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "I like it as a quest hook" (2026-12-04). |
| Q-FA-03-6 | Guild names are built from emblem lists per culture, for example "the Company of the Grey Shield". | Accept. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "Good" (2026-12-04). |
| Q-FA-03-T | (asked in the session, 2026-12-05) The older tests were run with guilds switched off after integration. Keep that, or make them run with guilds on? | The lead had accepted guilds off. | session, `docs/reviews/fa-03-integration-notes.md` part 3 | Guilds on: "Probably the right choice is to fix those tests I think. Otherwise we are losing confidence we haven't broken those things when guilds are on, right?" Done before the merge by a whole-world replay in the reference. |
| Q-FA-03-8 | Who founds the company of arms and the war band? The final tuning lets only a general found them (68% of them have one; the rest get a new founder of record). Heroes were founders too in the first tuning and were removed in the recalibration. | Measured in FA-03a's calibration (2026-12-07): with heroes allowed, heroes found 18% of the martial guilds, but they found early and so also displace generals: general-founded falls from 68% to 59%, below the 60% target. FA-03a therefore ships generals only. A middle way is possible in a later stage: a hero founds only when the window is closing and no general has come. Lead's recommendation: generals only now, the middle way if you want heroes back. | `docs/specs/fa-03-guilds.md` r3 section 25, `docs/specs/fa-03a-guild-followups.md` 1.7 and 11 | Heroes found guilds too (2026-12-06): "I would like heroes to found guilds as a way to better connect them into the story of the world". FA-03a ships a general or a hero as founder of the two martial guilds; the target is restated to a recorded general or hero. |
| Q-FA-03a-2 | Hidden guilds in every capital: by the rule of Q-FA-03-1 every capital holds the thieves and the assassins at the end, so the two hidden guilds are the widest in every world (7 to 13 realms). Exempt them from the capital rule, so that they reach about half the realms and finding one is a discovery? | Keep as is: the design says a capital has all four, and hiding them is the runtime's work. | `docs/specs/fa-03a-guild-followups.md` 11, world critic F6 | The rule stands (2026-12-06): "the capitols will be big enough that knowing that the guild should be there is probably not enough for the player to easily find it, so it can stand." |
| Q-FA-03-9 | FA-03 is merged with the world critic's notes open (foundings by a founder of record read bare and bunch near four years; a driving-out names no town; a `renegade 0` header). Fix them in a short follow-up stage FA-03a before FA-04 Knightly orders? | Yes, as with FA-01a: a short FA-03a first. The lead proceeds this way unless told otherwise. | `docs/reviews/fa-03-guilds-world-critic.md` | "FA-03a before FA-04 is fine." (2026-12-06) |
| Q-FA-04-1 | Do knightly orders change other history? As specified an order is recorded at battles near its seat, but no battle, siege or war turns on it. The alternative is a small battle bonus near an order's seat, which moves wars and blocs and needs a recalibration. | Records only in this stage, as for guilds (Q-FA-03-4). The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I would say they should give some benefit in battles, etc. you dcan do this in whatever stage makes most sense". Lead: FA-04 merges with orders as records only; the benefit in battles is the follow-up stage FA-04a, before FA-05, with its own spec and recalibration. |
| Q-FA-04-2 | Can an order end? As specified, an order that loses its realm or seat keeps watch at its seat, goes into exile with a host realm, or (about one fate in five) is disbanded. The alternative: orders never end. | Yes, they may end; a disbanded order is a rare happening and a quest hook. The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I'm fine with the recommendation". As built. |
| Q-FA-04-3 | Who founds an order? As specified: a ruler, a hero or a god's champion, by a list per charge (a hero first for a pass or a sealed horror, a champion first for a holy order, a ruler for a border or a relic). The alternative adds the general who led a great war. | Rulers, heroes and champions. The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I agree with the recommendation". As built. |
| Q-FA-04-4 | An order in every world? As specified, a world that founds none by the close of the window gets one, founded by the ruler of its most populous realm (target: at most 10% of worlds rely on it). The alternative: a world may have no order. | Yes, at least one, so every world has an order to join. The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I agree with the recommendation". As built. |
| Q-FA-04-5 | Founding window for orders: 20% to 80% of history, as the guilds' windows (Q-FA-03-7), so every order is old at the present? The alternative: open to the end, so orders also follow the last great wars and seals. | 20% to 80%. The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I agree with the recommendation". As built. |
| Q-FA-04-6 | Dark orders: goblins and orcs found sworn bands by the same rules, and an order may be sworn to any god a realm favours, an evil one included. The alternative: no holy orders of evil gods. | Accept; the design names "a chieftain's sworn band". The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I agree with the recommendation". As built. |
| Q-FA-04-7 | How many orders: at most two serve a realm at once, at most twelve are founded in a world, calibration aims at a median of three to eight per world. The alternative: one per realm. | Accept. The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I agree with the recommendation". As built. |
| Q-FA-04-8 | Masters after the founder: when an order's master dies, its realm's champion or hero may take up the mastery; a ruler is master only as founder. The alternative: record only the founder. | Accept; it ties heroes and champions into orders. The build does this meanwhile. | `docs/specs/fa-04-knightly-orders.md` section 25 | Paul, 2026-12-07: "I agree with the recommendation". As built. |
| Q-FA-04a-1 | How large is an order's benefit in battle? As specified, an order near its own seat makes its realm likelier to win a battle there: at even odds 50% becomes about 55% (at most about a quarter of a great general's weight). Only the chance to win changes, not the dead and not sieges. | Accept. Alternative: also fewer dead for the order's side. The build uses the win chance only. | spec FA-04a r1, section 16  Accepted as recommended (Paul, 2026-12-08: "I accept all four recommendations"). |
| Q-FA-04a-2 | Fewer battle lines for orders. As specified, the chronicle shows an order at a battle only when it turned the day or fought at its own seat, one line per side (about a third of today's lines); in other battles the order is only a cause of the victory. | Accept. Alternative: every battle near the seat, grouped. The build writes a line only when the order mattered. | spec FA-04a r1, section 16  Accepted as recommended (Paul, 2026-12-08: "I accept all four recommendations"). |
| Q-FA-04a-3 | Should an order defend its seat town in a siege? Not in this stage: a garrison bonus would move sackings and standing settlements. | Leave out unless you want orders to hold towns. The build has no siege effect. | spec FA-04a r1, section 16  Accepted as recommended (Paul, 2026-12-08: "I accept all four recommendations"). |
| Q-FA-04a-4 | Orders of an ally. As specified, only the orders of the two warring realms fight; an ally's orders stay home. | Accept (simpler and bounded). Alternative: an ally's orders near the field add their weight. The build counts the principals only. | spec FA-04a r1, section 16  Accepted as recommended (Paul, 2026-12-08: "I accept all four recommendations"). |
| Q-V3D-11-1 to 6 | The VR viewer: walk where the head looks or the left hand points; snap or smooth turn; seated or standing; the Steam entry (a shortcut added by hand, or a SteamVR manifest); eye height tracked or fixed; fly speeds of 8 and 40 m/s up to 2 km. | Head; snap turn; standing; the shortcut (A); tracked with `--vr-lift`; yes for this stage. | `docs/specs/v3d-11-vr-viewer.md` 15 | Decided 2026-11-30: every recommendation, with one addition (a walking mode). |
| Q-V3D-12-1 to 11 | Water in the 3D viewer: narrow rivers drawn 8 m wide (1); floating in deep water (2); peat-brown water in marsh and fen (3); small rivers from 2 km (4); sea waves with the wind (5); trees kept back from water (6); ribbon draw ranges (7); every stream starts as a 0.4 m trickle (8); spray (9); riffles on wide rivers (10); stone density (11). | As recommended in the spec. | `docs/specs/v3d-12-water.md` 13 and r6 | Decided 2026-12-02 (1 rejected: "8m is pretty big, we'll need some way to show the beginnings of rivers on the mountains as being little trickles not 8m wide rivers", replaced by ribbons and the taper; 2 to 8 as recommended) and 2026-12-04 (9 to 11 as recommended). |
| Q-P1-07-A | Mountain height (Paul, 2026-12-07, after headset sessions with `--relief 0.4`: "mountains should be 40% of their current height"). What does 40% mean: heights scaled linearly, a lower ceiling, or a flatter upland curve? And are the rules that read height (snow line, tree line, temperature by height, slopes) rescaled with it or left alone? | Linear above sea level, sea floor and shore unchanged; the rules rescaled with it, so the world keeps its snow, biomes, rivers and regions. | the 3D session and the lead, 2026-12-07 | Paul, 2026-12-07: "I agree on both recommendations". The stage is pulled ahead of FA-04a ("Maybe pull that in since the v3d is starting to work on mountains"). |
| Q-P1-07-1 | Mechanism: keep every stored number and change what one stored unit of height means (4 cm above sea level), which leaves every layer and the history byte-identical, or rescale the stored heights and 32 tuning values? | Change the unit. | `docs/specs/p1-07-mountain-height.md` r1 | Paul, 2026-12-07: "On 1, yes I take the recommendation." |
| Q-P1-07-2 | `walk_area` keeps its cells, so it now marks a true slope of at most 15.6° instead of 35°. Keep it, or mark ground up to a true 35° walkable (which changes regions, settlement sites and every history)? | Two uses: the stored layer stays for history; the runtime decides what the character can walk from the true slope (P6 may add a stored player layer). | `docs/specs/p1-07-mountain-height.md` r1 | Paul, 2026-12-07: "I do want the PC to be able to walk those as much as possible"; then "OK agreed on your recommendation of the two uses". |
| Q-FA-03-7 | When are guilds founded? Each guild's founding window opens at 20% to 35% and closes at 65% to 80% of history, so guilds are old institutions by the present. | Accept. | `docs/specs/fa-03-guilds.md` r1 | As recommended: "OK" (2026-12-04). |

### FA-02 faiths (answered by Paul on 2026-12-03; Q-FA-02-5 on 2026-12-04)

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-FA-02-1 | May a realm change its faith? A realm that has held a faith at least 200 years may turn to another following already present in it when that god's regard is clearly the stronger, more readily as a vassal taking its overlord's faith; the forsaken god's regard falls. Expected in 5% to 40% of worlds. | Yes. It gives religious history a turn beyond "adopted once, held forever" and is the main new path to a ruler corrupted through a faith. The spec is built on yes. | [FA-02 section 24](specs/fa-02-faiths.md) | Yes: "this is interesting, I think it can happen." |
| Q-FA-02-2 | Does hidden worship in towns keep a following alive? As specified, a following put down in its last realm hides at a sanctum or ends, as in P5, and its hidden town presences end with it. | As specified: hidden town worship exists only while the following lives on somewhere. The alternative needs a new status and ending code. | [FA-02 section 24](specs/fa-02-faiths.md) | Agreed with the recommendation. |
| Q-FA-02-3 | What does uncovering a hidden cult do? As specified, a hostile ruler rarely (2% to 20% of worlds) roots out the hidden faithful of one town, and nothing else follows. | No consequences for now; the god's wrath or a martyr can come later if the critic finds it flat. | [FA-02 section 24](specs/fa-02-faiths.md) | "Maybe they are exiled from the town, maybe they become enemies of the town/realm living in hiding in the wilderness? Is that feasible?" Built so in spec r2 (7.2): the exiles open or join a refuge (a sanctum site) in the wild of the town's region and the god's regard for the realm falls as for a suppression. |
| Q-FA-02-4 | Does the viewer show hidden cults? It would name a hidden cult in a settlement's hover text at any year. | Always shown: the viewer is a map of the world file, and the runtime keeps them from the player. Alternative: a `Hidden cults` box, off by default. | [FA-02 section 24](specs/fa-02-faiths.md) | Agreed: always shown. |
| Q-FA-02-5 | A vassal taking its overlord's faith happens in 42.5% of default worlds; the rarity census listed it as a rare happening with a band of 2% to 30%. Drop it from the rarity census, or tune it down into the band? | Drop it from the census: the lead and the world critic read it as natural background (a vassal following its overlord's god), not a rare happening. The build keeps the rule as calibrated. | `docs/reviews/fa-02-faiths-validation.md` F1, spec FA-02 14 | Dropped from the rarity census ("I accept the recommendation on that question", 2026-12-04). |

### Asset generation test: licences (decided by Paul on 2026-12-02)

Recorded in `proposals.md` as "Asset generation test: licence rulings".

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-AST-01-1 | May nvdiffrast (NVIDIA Source Code License, research or evaluation use only) stay in the export path of generated props? | The test used it as the baker. | `docs/reviews/asset-generation-test.md`, "Licences" | Paul, 2026-12-02: yes, while the project is non-commercial; a commercial release would need the props re-exported with another baker. |
| Q-AST-01-2 | Are the DINOv3 License and the ungated `timm` copy of its weights acceptable? | The test used them. | `docs/reviews/asset-generation-test.md`, "Licences" | Paul, 2026-12-02: accepted. |

### FA-01 follow-ups (answered by Paul on 2026-12-02)

Recorded in `proposals.md` as "Paul's answers to Q-FA-01-10 and 11".

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-FA-01-10 | The world critic found two faults in vassalage that show in the history browser: a vassal rebels "abandoned in its hour of need" in the very year its overlord defended it (F1, a rule fault), and in the worlds with the most vassal events none of the submissions, rebellions or releases reaches the summary chronicle (F2, report only). Fix them now in a short follow-up stage FA-01a before faiths, or at the stage close (FA-05)? | Recommended: FA-01a now, with the cheap wording notes (reasons on releases and threat submissions, tribute lines grouped), since faiths builds on these reports. The build merges as it is either way. | `docs/reviews/fa-01-vassalage-world-critic.md` | Paul, 2026-12-02: "I'm fine with both recommendations." FA-01a now, before faiths. |
| Q-FA-01-11 | A vassal going free because its overlord fell happens in 2 of 200 worlds (the spec aimed at 5% to 40%). Tuning cannot raise it; a rule change could (for example a conquered overlord's vassals always go free rather than passing to the conqueror or ending with it). Accept it as very rare, or change the rule? | Recommended: accept for now and decide at the rarity census of FA-05, with the other rare happenings. | `docs/reviews/fa-01-vassalage-validation.md`, ruling L-V10 | Paul, 2026-12-02: "I'm fine with both recommendations." Accepted as very rare for now; decided at the FA-05 rarity census. |

### P5-11a and P5-11b, and V3D-10 (answered by Paul on 2026-11-30 and 2026-11-29)

Recorded in `proposals.md` as "Paul's answers to Q-P5-11a-5 to 8 and Q-P5-11b-1 to 5".

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-11a-5 | When one relic corrupts ruler after ruler of one realm and nobody casts it out (five in a row in two of the critic's worlds), should that be a doom the realm cannot shake, or should the chance of a casting out rise with each corruption? | Recommended: the chance rises a little with each corruption by the same relic, so very long lines stay rare but possible. For the dark-deed stage. | `docs/reviews/p5-11a-artifact-followups-world-critic.md`, F5 | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11a-6 | A Butcher's battle kills a quarter more of the defeated, but its sentence reads like any other battle. Should the sentence say it (for example "and gave no quarter"), and should the numbers be harsher still? | Recommended: say it in the sentence; leave the numbers. For the dark-deed stage. | the same review, F1 | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11a-7 | Elves cast a relic out about twice as often as goblins (it follows from temper and length of reign). Keep that as character, or even it out over the races? | Recommended: keep it as character. | the same review, "For Paul" 4 | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11a-8 | A cast-out relic names only its region in the chronicle, and the casting out has no aftermath. Should the chronicle name the place more closely (a peak, a ruin, a lake), ahead of P6's quest hooks? | Recommended: leave it to P6's site plans, where places get names; the world file already records the exact cell. | the same review, F3 | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11b-1 | Should every corruption of a ruler bring a dark deed: a war or a claim on a neighbour, a betrayed ally, a people driven out, a cult put down, its own general or hero exiled, or, when none is possible, a cruelty inside the realm? | Recommended: always; the choice is weighted by the new temper so that the bare cruelty stays rare. The build starts there. | `docs/specs/p5-11b-dark-deed.md` 20 (branch `p5/11b-spec`) | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11b-2 | Should a corrupted general or hero also commit a deed at the corruption? | Recommended: no. The general becomes the Butcher (and his battles now say so) and the hero the Forsworn; their corruption is the deed. | `docs/specs/p5-11b-dark-deed.md` 20 (branch `p5/11b-spec`) | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11b-3 | Should the fallback cruelty ("tyranny") cost lives? | Recommended: words only for now; a death toll can be added later as one data value. | `docs/specs/p5-11b-dark-deed.md` 20 (branch `p5/11b-spec`) | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11b-4 | How far may a dark ruler go: drive out a people the realm does not hate, and put down the cult of a good or neutral god (never its own faith)? | Recommended: yes, both. | `docs/specs/p5-11b-dark-deed.md` 20 (branch `p5/11b-spec`) | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11b-5 | A figure who cast out one relic and later fell to another shows `the Wise` only on its casting-out line and `the Dark` from its fall on. Showing the earlier epithet on every line in between needs a new column (schema 16). | Recommended: no column. | `docs/specs/p5-11b-dark-deed.md` 20 (branch `p5/11b-spec`) | Decided 2026-11-30: "I agree with all recommendations on both P5 sets." As recommended; the build already does this. |
| Q-P5-11b-6 | Cult suppressions fell when the artifacts stage (0.31.0) cut how readily a cult spreads to another realm (`cult_spread_permille` 20 to 6, to stop long streams of spread and re-suppression lines): a world now has a suppression in about 30 to 46 of 100 worlds (61 before) and 43 suppressions in 100 worlds (362 before, 256 of them repeats of one cult). Is the quieter religious history what you want, or should cults spread and be put down more often again? | Recommended: a middle value, tuned so about 55 to 60 worlds in 100 have a suppression, keeping the bar on a suppressed cult's return so the repeats do not come back. It changes world bytes, so it would ride with the next history stage (factions). Until then the build keeps 6. | trace of 2026-11-30 (`docs/reviews/p5-11b-dark-deed-validation.md`, miss 1; `p5-11-calibration.md` FU5) | Decided 2026-12-01: "I think cults spreading is interesting so allowing that is good." Spread is raised again, tuned in the factions stage; the bar on a suppressed cult's return stays (lead's reading). |
| Q-FA-01-1 | Does a realm that submits keep its land? | Yes: it gives up only its towns inside its overlord's land; the prize is a vassal, not a region. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-2 | May a much weaker realm submit without a war, when a claim is laid against it? | Yes, at about a third of all submissions. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-3 | Does a rebellion that ends in a truce free the vassal? | Yes. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-4 | Absorption: may a small vassal held 300 years or more, of the same or a friendly people, be taken wholly into its overlord's realm (never a race's last realm)? | Yes, as a rare happening (2% to 15% of worlds). | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-5 | Should a corrupted vassal's dark deed be able to be a rebellion (a new deed 8)? | Not now; corruption already raises the chance of rebellion. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-6 | Does a vassal keep its alliances but swear no new ones (kin alliances of elves and faeries excepted)? | Yes. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-7 | Does an overlord that stays away when its vassal is attacked make rebellion likelier for a century? | Yes. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-8 | Does a vassal that twice refuses its overlord's call without excuse give up a town? | Yes; one of the two paths that keep "settlements ceded" alive. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "1-8 I agree with the recommendations." |
| Q-FA-01-9 | (Lead) The spec ends repeated battles (T16) by adding one to a battle's dead until its tolls differ from every earlier battle of the pair. Take that rule? | The lead recommends against: it meets the measure without making the battles read differently. Keep T16 as a reported rate with the bound of 2 per thousand pooled. | `docs/specs/fa-01-vassalage.md` 27 | Decided 2026-12-01: "9 I like your suggestion." The rule is dropped; T16 stays a reported rate, bound 2 per thousand pooled. |
| Q-FA-00-1 | Religion and cult in the world file: rename the stored keys and faction kind, or only the words? | Keep `faction.kind` 1 and the `cult_*` event keys; only rendered words, the report and the viewer say religion, faith or cult. A rename costs a schema bump for no new fact. | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01: "the recommendation is fine." |
| Q-FA-00-2 | Should history record hidden cults inside the settlements of realms that forbid them? Today a cult hides only at a sanctum in the wild. | Yes: a hidden presence by year (a schema change), so the runtime and quest hooks can place a cult in a town. | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01: "the recommendation is fine." |
| Q-FA-00-3 | Guilds when `--races` leaves out both goblins and orcs (or every good and neutral race). | A side with no race founds no guilds, so such a world has four; "six" applies when both sides are present. | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01, against the recommendation: "I like the alternative so we dont end up with too few guilds." Always six; a missing side's guilds are founded by renegades of the other side. |
| Q-FA-00-4 | A closing sub-stage FA-05 for the carried items no other sub-stage owns, the full exit table and the census? | Yes, a small sub-stage of its own. | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01: "the recommendation is fine." |
| Q-FA-00-5 | Noble houses and bandit bands (design 5 lists them as factions; the generator records no families). | Neither in this stage; bandit bands later as P6 quest hooks, noble houses wait for a decision on families. | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01: "the recommendation is fine." |
| Q-FA-00-6 | Guilds before knightly orders, or orders first? | Guilds (FA-03) before orders (FA-04). | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01: "the recommendation is fine." |
| Q-FA-00-7 | May a vassal hold vassals of its own? | No: one level only; a realm that submits frees its own vassals. | `docs/specs/fa-00-factions-overview.md` 10 | Decided 2026-12-01: "the recommendation is fine." |
| Q-DIGEST-B2 | Vassalage was decided for "a small stage after figures" (Q-P5-04-D5) and never scheduled: its own stage, part of factions, P6, or dropped? | Its own small stage before factions. | `docs/design/proposals-digest.md` B2 | Decided 2026-12-01: "Lets fold it into factions stage, it seems natural as a subphase of that." |
| Q-DIGEST-B3 | Targets for rare happenings after the first rarity census, and which nearly dead items to lift. | Light targets now, checked at the factions merge: each rare kind in at least 2% of worlds unless accepted as rarer; no world under 5 items and at most 5% under 8; median at least 17, then 20 with factions; mean similarity at most 0.30. | `docs/design/proposals-digest.md` B3; `docs/reviews/rarity-census-0.33.0.md` | Decided 2026-12-01: "Yes 1 makes sense. A ruler corrupted by faith and settlements ceded are two that seem like they should be more frequent, the others I'm OK with being super rare." |
| Q-DIGEST-B4 | Should history record how far land was damaged (the 3D session's requests: the renaming rule of a renamed region, the extent of a blight, a record of ravaged land by year)? | The rule and a blight's strength as values on their events, the ground derived in P6 into a stored table of land marks; no land-damage record in history. | `docs/design/proposals-digest.md` B4; props "3D terrain V3D-09: readers wanted for corrupted woods" | Decided 2026-12-01: "OK option 1 is fine by me." |
| Q-DIGEST-B5 | Lead readings Paul had been told of and not confirmed: an enshrined evil relic corrupts the rulers of every realm of that faith; the scope wording for religions and artifact lineages (A2.1); a faction's presence across realms by relation rows (A6.2); the regard rule and the five acts' effects (A5.4, A5.5); the ruler-line suggestion (A9.3). | As the lead read them. | `docs/design/proposals-digest.md` B5 | Decided 2026-12-01: "I take the lead recommendations on all of these." |
| Q-DIGEST-C1 to C3 | Where the design doc and the build disagree: religion against cult; generated against sourced art; biome signatures as data. | C1 the doc stands and the factions stage follows it; C2 the doc changes (sourced and AI-generated art as a lasting base beside the generators); C3 the doc stands, the constants move to TOML as owed work. | `docs/design/proposals-digest.md` Part C | Decided 2026-12-01: "C1, C2, C3 I agree with recommendation; C4 Lets wait on this." C4 (recorded rulers per realm) waits for a fresh measurement. |
| Q-DIGEST-B6 | Should the 3D session's streaming lessons (objects budgeted per frame, few engine objects per cell, every material drawn once at load) go into the design doc for the game's own streaming? | Accept as guidance. | `docs/design/proposals-digest.md` B6 and A7.4 | Decided 2026-12-01: "OK I take your recommendation." |
| Q-V3D-10-1 to 8 | Performance for VR: forcing the discrete GPU, the headset resolution and refresh rate, 72 Hz as a fallback, the visual loss accepted at the `vr` level, foveated rendering, a `flat-high` level, the cap on bench rounds, and how to treat one slow frame that the viewer's own work does not explain. | As recommended. | `docs/specs/v3d-10-performance.md` 17 | Decided 2026-11-29 (1 to 7) and 2026-11-30 (8): the recommendations; Steam Link's resolution and refresh figures (2) are still to come, 90 Hz and 2064 x 2208 stand; a slow frame not explained by the viewer's own work is excused. |

### P5-11 artifacts (answered by Paul on 2026-11-28)

Recorded in `proposals.md` as "Artifacts: Paul's answers to Q-P5-11-1 to 7" (on the stage's branch until P5-11 merges).

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-11-1 | How many artifacts should a default world make: a handful (3 to 6), each a legend; 8 to 20, so most realms and great wars have one; or many (40 or more), as common treasure? | Recommended: 8 to 20, with a cap of 40. Enough that a third or more change hands and several lie lost at the present as quest hooks, few enough that each is named in the chronicle. The build is calibrated to that. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28: "8-20 sounds reasonable". |
| Q-P5-11-2 | May artifacts be destroyed in history (melted down by a conqueror, unmade by a god, broken in battle)? | Recommended: never. Every artifact then lies somewhere at the present day as a quest hook, and its chain of holders is its story; destruction can be a game event later. The build never destroys one. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28: "I'd say they are magical so very difficult to destroy but maybe that could be a quest line for later (like such and such item needs to be unmade to save a town/city)". Never destroyed in history; unmaking is a quest-line candidate for the game. |
| Q-P5-11-3 | Do evil artifacts corrupt their bearers (a relic of an evil god makes its holder's rulers grasping or warlike)? | Recommended: no, not in history. The relic records its god, so the game can give it a nature later; a corrupting rule would need its own calibration. The build has no corruption. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28, reversing the recommendation: "Actually, I really like that as a plot point, yes an evil relic corrupting a bearer would be great"; then "I like the idea that it could also corrupt a hero or a general that bears the artifact"; on the rule as specified (rulers, generals as the Butcher, heroes as the Forsworn, the champion immune): "This sounds great". Spec r2 to r4. |
| Q-P5-11-4 | Should the makers be named smiths (a new kind of figure, about 5 to 10 a world), so the chronicle says who forged a thing at which hold's forges, or is the forge realm alone the maker? | Recommended: named smiths. The design asks for a maker, and a named smith of a dwarven hold shows the dwarves as great forgers. The build has smiths as figures. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28: "Agree, yes". |
| Q-P5-11-5 | The kinds: five classes (arms, armour, regalia, relic, staff) and fifteen kinds (axe, chalice, crown, hammer, hauberk, helm, idol, orb, reliquary, ring, sceptre, shield, spear, staff, sword). Take these, or add others (bows, banners, horns, cloaks)? | Recommended: take the fifteen. They are data only, so more can be added at any time without code. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28: "Agree". |
| Q-P5-11-6 | Lost, buried and enshrined artifacts are never found again in history (no one digs ruins or opens graves); only a slain monster's hoard, a won war and a fleeing cult move an artifact out of another's keeping. Is that right, so the present day has artifacts waiting for the player, or should heroes or rulers sometimes recover lost artifacts in history? | Recommended: lost things stay lost. It keeps them for the player, and recovery by a hero already happens through hoards. The build does this. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28: "Yes". |
| Q-P5-11-7 | Should a realm's regalia or relic held by another realm be a grievance (more strain toward the holder, its declaration of war citing the loss) that comes back when the realm wins a war against the holder? | Recommended: yes. It makes artifacts matter to history and gives ruler quest lines a real motive; the strain is small and calibrated. The build does this. | `docs/specs/p5-11-artifacts.md` 21 (branch `p5/11-spec`) | Decided 2026-11-28: "yes". |
| Q-P5-11a-4 | Should a corrupted ruler always commit some act a reader can follow (a "dark deed" at the corruption itself, such as turning on a neighbour, an ally or their own general)? With the Butcher rule built, 16% of corruptions are cited by a later event (22.5% and 10.9% on the two samples); corrupted rulers, about 60% of corruptions, seldom declare a war in what is left of their reign. | Recommended: merge P5-11a as it is, and decide the dark deed as a small stage of its own, since it adds wars or betrayals and needs its own calibration. | `docs/design/proposals.md`, "P5-11a: the Butcher rule measured" (branch `p5/11a-int`) | Decided 2026-11-29: "I agree with your suggestion on merging P5-11a". P5-11a merges as it is; the dark deed is a small stage of its own, after it. |
| Q-P5-11a-1 | How strong is "moderate"? When an evil artifact would corrupt a ruler, general or hero, how often does that figure see the corruption and cast the artifact out? | Recommended: about 28% (one in four; the spec allows 20% to 40%), which gives lines of one to five corrupted figures with an occasional longer one. The build starts there; it is data. | `docs/specs/p5-11a-artifact-followups.md` 22 (branch `p5/11a-spec`) | Decided 2026-11-29: "Sounds good". About one in four; the calibrated values stand (24.5% and 21.5% measured). |
| Q-P5-11a-2 | The wording of an evil god's gift: "offered ... to <realm> in its affliction", "as the price of its favour", "under the mark it had set", "to bind it to the new faith". | Recommended: these phrases. They are data and can be reworded without a rule change. | `docs/specs/p5-11a-artifact-followups.md` 22 (branch `p5/11a-spec`) | Decided 2026-11-29: "Sounds good". The phrases stand. |
| Q-P5-11a-3 | Names for those who resist a dark relic: `the Wise` (ruler), `the Unbowed` (general), `the Steadfast` (hero); and every corrupted figure carries `the Dark`, `the Butcher` or `the Forsworn` even when it was also a conqueror. | Recommended: these names, with the corruption epithet ahead of `the Conqueror`. | `docs/specs/p5-11a-artifact-followups.md` 22 (branch `p5/11a-spec`) | Decided 2026-11-29: "Great". The names stand, with the corruption epithet ahead of `the Conqueror`. |

### The 3D terrain track, V3D-01 to V3D-05 (answered by Paul in the second session, 2026-11-27 and 2026-11-28)

Asked and answered in the laptop session; each spec records the question, the options and Paul's words. Recorded in `proposals.md` as "3D terrain track: Paul's review of 2026-11-28" and "Terrain3D is pinned with Godot and godot-cpp as three versions".

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-V3D-01-1 to 6 | The terrain preview's first stage (scope, Terrain3D vendoring and the version pin, camera, checks). | As recommended. | `docs/specs/v3d-01-terrain-preview.md` 14 | Decided 2026-11-27: all six recommendations accepted. |
| Q-V3D-02-1 to 6 | Biome ground and vegetation; the art for this stage. | Generated placeholders built in code, nothing licensed or vendored. | `docs/specs/v3d-02-biome-ground-and-vegetation.md` 17 | Decided 2026-11-27: recommendations accepted, with Paul's changes after flying it (spec r2). |
| Q-V3D-03-1 to 5 | Vegetation near the camera: tiers, radius, budgets. | As recommended. | `docs/specs/v3d-03-vegetation-near-camera.md` 16 | Decided 2026-11-27: accepted; Q-V3D-03-2 then changed by Paul to a far budget of 2,000,000 instances. |
| Q-V3D-04-1 to 5 | The look pass: mountains, snow line, shrubs, the sea's horizon. | Built on the recommendations while Paul was away. | `docs/specs/v3d-04-look-pass.md` 14, "Paul's review" | Decided 2026-11-28: reviewed and accepted (Q-V3D-04-6 stays open, section 1). |
| Q-V3D-05-1 to 8 | Markers for settlements, ruins and sites in 3D: models, beacons, labels, the tour, the jump view. | Built on the recommendations while Paul was away. | `docs/specs/v3d-05-markers.md` 16, "Paul's review" | Decided 2026-11-28: accepted as a map-mode view. Q-V3D-05-1 and -5 reversed by Paul (trees cleared in and thinned around towns; nothing stands in water) and deferred to P6's site plans; Q-V3D-05-6 decided as "lighten the mine beacon", built in V3D-06. |
| Q-V3D-06-1 to 5 | Rugged ground at walking height: vertex spacing, the amount of detail, boulders, level pads under places, where rock shows. | As recommended, except Q-V3D-06-4. | `docs/specs/v3d-06-rugged-ground.md` 19 | Decided 2026-11-28: 4 m at every map size; detail as recommended, then retuned twice on Paul's flights; boulders and rugged ground; pads under every place that ever stood (against the recommendation); rock from the detailed slope. Accepted after his second flight: "that looks good". |
| Q-V3D-04-6 | The banding of the rock on steep mountain faces in the 3D preview. | Left as built until the textures stage replaces the placeholder rock. | `docs/specs/v3d-04-look-pass.md`, "Paul's review" | Decided 2026-11-29: "The rock banding has already been addressed in the V3D revisions on my laptop". Closed; the fix arrives on `main` when the later `v3d/*` stages are merged. |
| Q-V3D-07-1 to 4 | Real ground textures and the lighting pass: sources, the texture set, tinting to the 2D map, the light. | As recommended. | `docs/specs/v3d-07-real-textures-and-light.md` 16 | Decided 2026-11-28: recommendations accepted; CC0 only, Poly Haven first and ambientCG second; tuned after Paul's flight. |
| Q-V3D-08-1 to 10 | Ground cover and real models: cover kinds, model sources, levels of detail, budgets, the WOODLAND source. | As recommended (1 to 6); 7 to 10 after the build. | `docs/specs/v3d-08-ground-cover-and-models.md` 19 and 20 | Decided 2026-11-28 and 2026-11-29: recommendations accepted; no WOODLAND texture is used, its model shapes may stay for now (Q-V3D-08-9). |
| Q-V3D-09-1 to 6 | Vegetation variety and corrupted woods: which history counts as evil, gaps to fill, WOODLAND shapes, the asset budget, meadow flowers, lilac; and the licence policy. | As recommended. | `docs/specs/v3d-09-vegetation-variety.md` 17 | Decided 2026-11-29: recommendations accepted, except lilac at 5% of lowland shrubs; licences CC0, CC BY and CC BY-SA, recorded per asset; no non-commercial, no-derivatives or commercial-game-derived assets; one tree pack described as AI-generated was rejected. Corrected 2026-12-01: Paul meant that pack only, not AI-generated assets in general. Decided 2026-12-01: AI-generated textures and assets are allowed. |
| Q-V3D-10-1 to 7 | The performance stage of the 3D track. | See the spec. | `docs/specs/v3d-10-*.md` (branch `v3d/10-spec`, not yet merged) | Decided 2026-11-29 in the second session; the spec records Paul's answers. |

### Answered by Paul on 2026-11-25 (in this file)

Recorded in `proposals.md` as "Paul's answers of 2026-11-25". Both go into work in flight: the recalibration into P5-06, the spoils rule into the follow-up stage P5-04a.

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-08-1 | The pantheon's shape: besides the six creator gods, nine more, three per camp (good: harvest, oaths, lore; neutral: craft, wild, war; evil: war, death, ruin), each with a title such as "the Keeper of Oaths" and a name drawn per world. Is this the pantheon you want, or more or fewer gods, or other domains? | Recommended: take it. Fifteen gods is enough for each realm to meet three or four of them in a history, and every domain answers deeds the history already records; more gods would mostly sit idle. The build ships the nine. | `docs/specs/p5-08-pantheon-cults.md` 21 (branch `p5/08-spec`)  "I accept the recommendation on all five questions" (2026-11-27) |
| Q-P5-08-2 | How often should gods act? The start is about 10 to 25 acts in a default world (one every few centuries), 2.5 times as many with `--divine-activity meddling` and under a third with `distant`. | Recommended: take it: each age has a few acts, and each one reads as an event. The build is calibrated to that. | `docs/specs/p5-08-pantheon-cults.md` 21 (branch `p5/08-spec`)  "I accept the recommendation on all five questions" (2026-11-27) |
| Q-P5-08-3 | A cult put down in its last realm may go into hiding at a sanctum in the wild and last to the present day. Should hidden cults stay hidden (a place for the player to find), or may they re-emerge in history later? | Recommended: stay hidden in this stage. The sanctum is a strong dungeon and quest place; re-emergence can be a later rule if hidden cults read as too static. The build keeps them hidden. | `docs/specs/p5-08-pantheon-cults.md` 21 (branch `p5/08-spec`)  "I accept the recommendation on all five questions" (2026-11-27) |
| Q-P5-08-4 | May a people take up the cult of a god of the opposed camp (an evil god's cult among elves or men, a good god's among goblins)? | Recommended: yes, rarely. Spread across the camps runs at a tenth of the rate within one, and such cults are the ones rulers usually put down, which angers their god. The build does this. | `docs/specs/p5-08-pantheon-cults.md` 21 (branch `p5/08-spec`)  "I accept the recommendation on all five questions" (2026-11-27) |
| Q-P5-08-5 | The divine script (`--divine-script`): keep it refused, as the design says for P5, or build a minimal form now? | Recommended: keep it refused. This stage fixes the kinds of intervention and the seam a script will plug into, so the experiment can come after the prototype. The build refuses it. | `docs/specs/p5-08-pantheon-cults.md` 21 (branch `p5/08-spec`)  "I accept the recommendation on all five questions" (2026-11-27) |
| Q-P5-07-5 | You said of a realm falling to the deep "8% sounds right". The bound I set was "at most 8% of dwarven realms, at least one fall in 200 worlds". As calibrated, single holds fall often (in about 20 of 100 worlds, up to four in one world) but a whole realm ended in only 1 of 200 worlds, about 0.3% of dwarven realms. Did you mean 8% as a ceiling, or should about 8% of dwarven realms end this way? | Recommended: keep it as built for P5-07 (a lost realm is a rare legend; lost holds are common) and, if you want it nearer 8%, raise it in the next stage that changes world bytes (P5-08), since it means a retune of how far the deep spreads after a first hold falls. | `docs/reviews/p5-07-calibration.md`, second calibration (DP5) | "Ok I take the recommendation on the 8%" (2026-11-26) |
| Q-P5-07-1 | How often may a whole realm fall to the deep? | Recommended: rarely. At most 8% of dwarven realms in 100 worlds, but at least one such fall in 200 worlds so that the story exists. A race's last realm never dies out: it flees to a hidden refuge. The build is calibrated to that bound. | P5-07 spec 21 | "I agree that should be rare 8% sounds right, but an individual city/mine/delving could fall more often than that" (2026-11-26). Taken as: a whole realm falls in at most 8% of dwarven realms; single holds fall more often, a hold lost in 15 to 40 of 100 worlds (the spec's target DP4). |
| Q-P5-07-2 | May a sealed horror be released later, in generated history (for example when the hold above it is sacked) or by the player? | Recommended: not in history; a seal holds to the end. The record (the sealing event, the horror asleep, its lair under the hold) is enough for the game to let the player break the seal. The build seals to the end. | P5-07 spec 21 | "Agreed the PC may choose to go there and open it or may be told to go into the sealed place by a quest but otherwise it should stay sealed" (2026-11-26) |
| Q-P5-07-3 | The three horrors of the deep: Ymrach (a wyrm of the lightless deep), Ysgarth (a host of eyeless things), Zhakul (a fire that walks in the roots of the world). Are the names and natures to your taste? | Recommended: ship these. A rename or a change of nature later is a data change only. The build ships them. | P5-07 spec 21 | "Love it, sounds great" (2026-11-26) |
| Q-P5-07-4 | Should allies answer a deep horror and join the hunt? | Recommended: not in this stage. Alliances are pacts against realms and a hunt is local; an allied hunt would be a rule for a later round on monsters. In the build allies do not answer; a hero of the realm may still slay the horror. | P5-07 spec 21 | "I think they might yes. Incidentally, I was thinking that maybe other races that delve, like goblins might also run into these things but less frequently" (2026-11-26) |
| Q-P5-06-1 | Your bound for worlds with a lair on a former settlement open at the end is at least 65 of 100 default worlds. After P5-06's recalibration (every ruin stays, monsters retuned) the two samples give 63 (seeds 0 to 99) and 68 (seeds 100 to 199); before it they gave 58 and 55. Worlds with a living monster at the end are 92 and 93 against 85. Is 63 and 68 close enough, or should the next stage tune until both samples reach 65? | Recommended: accept. The two samples average 65.5 and differ by sampling noise; state the bound as "at least 65 on the average of the two samples, neither below 60". The alternative is another tuning pass in P5-04a, which risks the other monster targets that now pass. The build ships as measured either way. | `docs/reviews/p5-06-figures-validation.md` (M4b) | "Agreed, accept it as the average of the two samples" (2026-11-25) |
| Q-P5-03a-M4 | P5-02's target M4 asks for a living monster at the end of history in at least 85 of 100 default worlds. Since 0.25.0 the undead rise through the whole history instead of mostly after year 5500 (as intended), so fewer worlds end with a late undead host as their one living monster: 82 and 83 worlds in two samples (0.24.0: 87 and 89). Restate the bound, or tune so that more monsters live at the end? | Recommended: recalibrate in P5-06 rather than restate. At 0.26.0 the figure fell again (77 and 81 worlds), and worlds with a lair on a former settlement fell to 58 and 55 against your bound of 65; P5-06's rule that every ruin stays will move both, so the lead will tune monsters and lairs back to 85 and 65 there. Built: nothing changed. | P5-03a validation finding 2 (`docs/reviews/p5-03a-relations-followups-validation.md`) | Agree, we should recalibrate since the living monsters will be a major highlight of the game when players explore the land |
| Q-P5-04-8 | Spoils, after calibration. You decided that an ally kept from its share "might sour the relationship", and agreed (Q-P5-04-3) that one withheld share would not by itself end an alliance. To reach the target of a spurned alliance in 20% to 60% of worlds, the engineer's calibration made one withheld share end the alliance at once (`withheld_to_break` 1; the spec began at 2). Measured on 100 worlds: a share is granted 68% of the time, 28 worlds have a spurning, 5% of ended alliances end that way. Keep one, or go back to two and accept fewer spurnings? | Recommended now (changed 2026-11-25 after the world critic's review, which finds the ending abrupt: the break can come up to 106 years after the withholding): go back to what you first agreed, a first withheld share sours the alliance and a second, or one large kept share, ends it; the lead will do this in the follow-up stage P5-04a unless you say otherwise. Built and merged at 0.26.0: one. | P5-04 spec r3 section 24; engineer's report | Agreed|
| Q-P5-04a-1 | Spoils, the target that goes with your rule of 2026-11-25. P5-04's plan aimed at an alliance spurned over spoils in a fifth to three fifths of worlds (SP2: 20% to 60%). Under your rule (a first kept share sours; a second, or one large, ends the alliance) most kept shares only sour, so a spurning becomes rarer: about 15 to 25 worlds in 100 by the spec writer's estimate (at 0.26.0 it was 28, nearly one per kept share). Restate SP2 to 10% to 35% of worlds (at most 6% of ended alliances), or tune toward 20% by making more kept shares "large"? | Recommended: restate to 10% to 35%; tuning toward 20 worlds would make keeping the spoils the usual end of an allied war again. The build carries the restated bound. | [P5-04a 15.1](specs/p5-04a-relations-alliances-followups.md) (branch `p5/04a-spec`) | "I'm good with the way that rule plays out, you can continue." (session, 2026-11-25): the target is restated to 10% to 35% of worlds; spec approved. |

### Answered by Paul on 2026-11-24 (in this file, and for group H in the session)

Paul's words are in the `Answer` column. Recorded in `proposals.md` as "Paul's answers of 2026-11-24 to the open questions".

#### A. P5 as a whole (P5-00 overview)

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-00-1 | Which of the remaining P5 stages to build, and which to defer to P6? Stages left: P5-05 roads, P5-06 figures, P5-07 mountain depths, P5-08 pantheon, P5-09 casters and spells, P5-10 cults and factions, P5-11 artifacts. With P5-04's mines now in, is P5-07 wanted after all? Also, the optional hill-dwarf stage after P5-07 (decided as "none inside P5's stages, optional if wanted"). | Lead's proposal (session of 2026-11-24): keep P5-06 figures, P5-08 pantheon and P5-11 artifacts; defer P5-05 roads to P6 and P5-07 mountain depths; fold minimal casters into figures (P5-09) and cults into the pantheon (P5-10). Decision pending, so no later stage is started. | Lead, session of 2026-11-24; [P5-00 3.1, 9.3](specs/p5-00-history-depth-overview.md); P5-04 spec 6.14 (branch `origin/p5/04-spec`) | I say we take the recommendation except for mountain depths since we have the mines in this stage already. |

#### B. P5-04 alliances and trade (merged 2026-11-25, generator 0.26.0)

Paul decided the seven questions of this spec on 2026-11-24 (section 2). These are readings the lead kept afterwards, listed in the spec as L2, L3 and L5.

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-04-1 | Is a realm with an open mine itself 5% stronger in war (`forge_strength_permille`), besides the arms its buyers gain? | Kept: "Dwarves are great forgers" should show in the dwarves' own wars; calibrated against check MC3. | Lead, session of 2026-11-24; `docs/specs/p5-04-alliances-trade.md` section 24, L5 (branch `origin/p5/04-spec`) | Agreed with recommendation |
| Q-P5-04-2 | A share of spoils is counted in people and nobody moves (as a tribute's people do). Is that enough until wealth exists? | Kept until wealth: the event's `share` is a number; no population moves to the ally. | Lead, session of 2026-11-24; same spec, section 24, L3 | Agreed with recommendation |
| Q-P5-04-3 | Should one withheld share be able to end an alliance that is already cool? | Kept ("the last straw reads true"): no rule ends an alliance at one withheld share, but its chill can take an alliance near -350 below the break line, and the break is then written as spurned. Strict alternative: ignore the latest withheld share in the cooling test, at the cost of one more rule. | Lead, session of 2026-11-24; same spec, section 24, L2 | Agreed with recommendation |

#### C. P5-03a relations follow-ups (spec r2 on branch `origin/p5/03a-spec-r2`, not merged)
 
The spec's section 17 says all six questions were decided by the lead "as r1 recommended". No decision by Paul was found for any of them. The first three rows are targets the lead relaxed.

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-03a-1 | Target: population at the end. Accept 205,000 in place of 214,500? | The lead restated it to 205,000; measured 211,977, so the new target is met. | Lead, session of 2026-11-24; P5-03a spec 11 (branch `origin/p5/03a-spec-r2`) | Agreed with recommendation |
| Q-P5-03a-2 | Target: most disposition turns in one world, 16 against 15. Accept? | Relaxed by the lead from 15 to 16. | Lead, session of 2026-11-24; same spec, 11 | Agreed with recommendation |
| Q-P5-03a-3 | Target: share of turns before year 4500, 23% against 25%. Accept? | Relaxed by the lead from 25% to 23%. | Lead, session of 2026-11-24; same spec, 11 | Agreed with recommendation |
| Q-P5-03a-4 | Can peace alone bring a pair of peoples to friendship (goodwill builds after 100 years without war between neighbours, capped at 300)? | Yes, cap 300 as shipped, tuned so that friendship has a median of 3 and hatred of 4 per world. Paul's direction of 2026-11-24 was "friendlier relations more often". | P5-03a spec 17 item 1, 3.2 (branch `origin/p5/03a-spec-r2`); proposals entry "P5-03a relations follow-ups (readings)" on the same branch | Keep as recommended |
| Q-P5-03a-5 | Do peoples within three borders but across closed borders (no walkable crossing, no pass) meet "by word"? | Yes, after five borders and 150 years (calibrated), 4.2. | Same spec, 17 item 2 | Agreed with recommendation |
| Q-P5-03a-6 | The undead threshold: scale it by the world's population? | Yes (section 6). | Same spec, 17 item 3 | Agreed with recommendation |
| Q-P5-03a-7 | Summary report milestones given as a count (plus quiet stretches) instead of a list? | Yes (9.2). | Same spec, 17 item 4 | Agreed with recommendation |
| Q-P5-03a-8 | At most one expulsion per realm in 60 years? | Yes (5.3). | Same spec, 17 item 5 | Agreed with recommendation |
| Q-P5-03a-9 | The 800-line summary limit (T18's maximum) applies only to worlds of 16 realms or fewer (restated as the length bound L(C) of P5-02 12.9). Accept? | Yes. | Same spec, 17 item 6; lead, session of 2026-11-24 | Agreed with recommendation |
| Q-P5-03a-10 | Races alone on a land mass never meet anyone (24 pairs in 4 of 100 worlds). Add meeting by sea later? | Not now: reported in `[peoples]`, not counted by the checks RR1 and RR3; sea contact waits for a later stage. | Same spec, 17.1; lead, session of 2026-11-24 | OK, down the road we need to deal with these situations. I think people disconnected like this could thrive and eventually build ships to come to the land but I don't know what stage we want to build that into. |

#### D. P5-03 race relations and P5-02 monsters ([P5-03 section 28](specs/p5-03-race-relations.md))

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-03-1 | Do realms read their peoples' disposition when they choose a quarrel? This is what lets old wars leave grudges that shape later choices, and it moves P3's approved war balance. | Yes, with check C1 (wars within +-10%; calibrated values give +8.5%). Built so, taken on recommendation. Alternative: record only. | [P5-03 28 item 1](specs/p5-03-race-relations.md); proposals "race relations ... P5-03 (readings and scope)" | Agreed |
| Q-P5-03-2 | Expulsions: may a ruling people in hatred with a minority drive it out (at most half a settlement)? | Yes, the darkest outcome of standing and the strongest reason for a refugee. Built so, taken on recommendation. Alternative: standing only. | [P5-03 28 item 2](specs/p5-03-race-relations.md) | Agreed with recommendation |
| Q-P5-03-3 | Do abandoned ruins left standing (overrun, plague, famine, left, fled) never fade? | Never (`ghost_fade_years` 0), and no ruin fades while an open lair holds it; burned ruins fade as before. Taken on recommendation. Alternative: a long fade (4,000 years). | [P5-03 28 item 3](specs/p5-03-race-relations.md); proposals "P5-02's follow-ups in P5-03 (readings)" | I'd like these ruins to stay through till the end of simulation since we want to explore those in the later game. |
| Q-P5-03-4 | Do settlers flee a place a monster keeps raiding (a small place flees after two raids in 50 years), and are hunts called sooner after repeated raids? | Yes (hunts sooner, flight for fear; tribute to a monster waits for wealth). Built so; no choice was needed beyond confirming. | [P5-03 28 item 4](specs/p5-03-race-relations.md); same proposals entry | Agreed with recommendation |
| Q-P5-03-5 | The `civs4` summary length. Paul's bound was "about 1,100"; measured median 1,112. Accept the lead's restatement to at most 1,150? | The lead's ruling in r2 (21 T18). Alternative: no `[peoples]` lines at summary in worlds of more than 16 realms. | [P5-03 28 item 5](specs/p5-03-race-relations.md); decided earlier: [P5-02](specs/p5-02-beasts-monsters.md) 23 item 4 | Agreed with recommendation |
| Q-P5-03-6 | One stage or two (P5-02a first, then P5-03)? | Built as one stage. No decision found; nothing depends on it now. | [P5-03 28 item 6](specs/p5-03-race-relations.md) | Agreed with recommendation |
| Q-P5-03-7 | Do race relations now move enough? With the calibrated memory a default world has a median of one change of band between peoples; most pairs keep the feeling their camps give them. Should dispositions move more (larger memory, smaller `band_margin`, stances nearer the bands)? | Shipped values. To be judged after the world critic's review of P5-03a. This is also the question P5-03a answers. | [P5-03 28 item 7](specs/p5-03-race-relations.md); P5-03a spec 17.1 (branch); lead, session of 2026-11-24 | Agreed, lets see what the critic says The world critic at 0.25.0 (2026-11-24, `docs/reviews/p5-03a-relations-followups-world-critic.md`): relations now move enough (every one of 12 default worlds ends with 2 to 5 friendships); its notes are on wording ("grew wary" is also used for a thaw from hatred) and on pairs that flip back and forth, taken into the next stage that changes world bytes. |
| Q-P5-03-8 | M4: a lair on a former settlement open at the end. Paul's bound (2026-11-23) is 65 of 100 worlds; two samples of 100 gave 62 and 66. Is the bound met, or keep it and calibrate further, or lower it? | No decision found. Validation figure pending. | [P5-03 28 item 8](specs/p5-03-race-relations.md); proposals "Paul's wish of 2026-11-23" (the 65 bound); lead, session of 2026-11-24 | Sounds fine |

#### E. P5-12 regions renamed by history ([spec section 17](specs/p5-12-renamed-regions.md))

The proposals entry is still marked "Status: open"; the spec was merged on its interim choices. No decision found.

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-12-1 | How many renamed regions? | About one region in twelve at 1024 (median 4 of 49), capped at 15%, a second name only after 300 years and for a weightier deed. Alternatives: more (median 5) or fewer (`world_max_permille` 100). | [P5-12 17 item 1](specs/p5-12-renamed-regions.md) | Agreed with recommendation |
| Q-P5-12-2 | The wider rule against doubled suffixes in names (also removes `Wentton`-type names and redraws `Pinegrove` and `Wanegrass`). | As specified. Alternative: the critic's two rules exactly, which leaves 21 `-ntton` names and keeps `Pinegrove`. | [P5-12 17 item 2](specs/p5-12-renamed-regions.md) | Agreed with recommendation |
| Q-P5-12-3 | Renamed regions in English forms only? | English only, with the namer's culture recorded so per-culture forms (a dwarven `The Halls of ...`) can be added as data later. | [P5-12 17 item 3](specs/p5-12-renamed-regions.md) | Agreed with recommendation |

#### F. Report and names leftovers

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-01-1 | Should a large world's summary keep a famine or a plague? At `civs4` and 2048 the summaries show almost no calamities (median 0.0%). | Not changed. Called "a report question for the critic and Paul". No decision found. | [P5-01 spec](specs/p5-01-followups.md) 12 and [P5-12 spec](specs/p5-12-renamed-regions.md) 18 | We should record these if the impact is significant |
| Q-NAMES-1 | Weak or unfortunate names: elven `Thassie` and others (`Whomoutwia`, `Kaaghdam`, `Tirkbumm`); `fag` anywhere for faerie names (`Shyfaglae`); dwarven coda `din` (`didin`). Filter them? | Not filtered; a names change if wanted, "with Paul". No decision found. | [P5-12 18 (G7)](specs/p5-12-renamed-regions.md); [P3-11 critic](reviews/p3-11-followups-world-critic.md) suggestions 1 and 7 | Leave them in |

#### G. P4 viewer

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P4-06-7 | Confirm the documented movie-recording command once on Windows (no CI job records). | Documented command at 1600x900; confirmed on Linux only. The review of 2026-11-24 approved the viewer but said recording on Windows remains untried. | [P4-06 14 item 7](specs/p4-06-history-movie.md); proposals "Paul's review of P4 Viewer v1" | I'm not super concerned about windows support, I don't have a windows box setup right now to test it, we can come back and fix it if its broken |


#### H. P5-06 figures (spec r2 on branch `p5/06-spec`, approved 2026-11-24; answered in the session)

The spec's "Plan for approval" is its first section, readable alone. Nothing is implemented yet; the interim choice is what the spec specifies.

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-P5-06-1 | Scope: A (rulers only), B (rulers, generals, heroes) or C (B with minimal casters: towers and libraries, named books, rare blights; about a quarter more work)? | C, since the scope decision of 2026-11-24 folds minimal casters into figures; B if the stage should be smaller (casters would then wait with the deferred P5-09). | [P5-06 22 item 1](specs/p5-06-figures.md) (branch `p5/06-spec`) || Paul, 2026-11-24: C ("Option C"); minimal casters in this stage. |
| Q-P5-06-2 | Which rulers are named? By deed (founders; the ruler under whom a realm declared war, broke faith, gave or kept spoils, or fell; the rivals of a disputed succession; the ruler at the end): about 55 a world, the rest of each line counted. Or every reign that begins in an active phase: about 360 a world, most of them goblin chiefs. | By deed. | Same spec, 22 item 2, 6.4 || Paul, 2026-11-24: By deed, as recommended. |
| Q-P5-06-3 | Regnal numbers ("Aldric II")? Names are unique in a world, so this needs an exception to the name registry. | No regnal numbers now. | Same spec, 22 item 3 || Paul, 2026-11-24: Changed: humans and dwarves sometimes carry regnal numbers, the other races not (spec r2 6.14). |
| Q-P5-06-4 | Rulers' tempers (steady, warlike, peaceable, grasping, just) lean by race, with each race's average quarrelling kept as now? Or the same mix for every race? | By race, average kept. | Same spec, 22 item 4, 4.1, 7.2 || Paul, 2026-11-24: By race, average kept, as recommended. |
| Q-P5-06-5 | The last ruler of a conquered realm: falls with the realm, or flees into exile (another heir in exile for P6)? | Falls with the realm (exiles come from disputed successions). | Same spec, 22 item 5, 6.4 rule 4 || Paul, 2026-11-24: Falls with the realm, as recommended. |
| Q-P5-06-6 | Epithets earned by deeds and kept with the name in every sentence ("Grishnak the Conqueror", "Maela Dragonslayer"), each used by at most two figures of a world? | Yes. | Same spec, 22 item 6, 6.10 || Paul, 2026-11-24: Changed: the cap of two applies to ordinary deeds; a substantial deed gives its epithet to any number (spec r2 6.10). |
| Q-P5-06-7 | Births are never events (a figure enters the record by an office or a deed; its birth year is on its row)? | Yes; a birth worth telling can come with P5-08's champions. | Same spec, 22 item 7 || Paul, 2026-11-24: Yes, as recommended. |
| Q-P5-06-8 | Summary length: one `rulers:` line per realm and a `[figures]` block of at most nine lines add about 20 lines to a default summary. Accept a default median bound of 645 (your bound of 2026-11-22 is 700)? | Yes. | Same spec, 22 item 8, 10.6 || Paul, 2026-11-24: Yes, 645, as recommended. |


Evidence is cited in each row: a `Decision (Paul, ...)` line or a "Paul's decision" entry in `docs/design/proposals.md` ("props"), or a spec revision note.

#### I. Follow-ups from the answers above

| # | Question | Recommendation / what the build does now | Source | Answer |
| --- | --- | --- | --- | --- |
| Q-SEA-1 | Peoples alone on a land mass (24 pairs in 4 of 100 worlds) never meet anyone. Paul: "people disconnected like this could thrive and eventually build ships to come to the land but I don't know what stage we want to build that into." Which stage takes ships and contact by sea? | Lead's proposal: with roads (P5-05, deferred to P6) as one "roads and ships" stage, since both change which lands can reach each other by year and so need the same recalibration of expansion and war. Until then such a race is reported in `[peoples]` as having met no one. Alternative: a small stage of its own after P5-07. | Q-P5-03a-10 (section 2); P5-03a spec 17.1 | Agreed (2026-11-24): "roads and ships in P6". |
| Q-RUINS-1 | Paul wants ruins to stay to the end of the simulation, to explore in the game. Ruins left by abandonment (overrun, plague, famine, left, fled) already never fade. Should ruins left by a sack (burned) also never fade? Today a sacked ruin fades after `ruin_fade_years`, and a default world ends with a median of about 19 ruins standing and a few faded. | Lead's proposal: yes, keep every ruin, with the report's summary listing at most 15 (as since P5-03a) and the viewer's "Faded ruins" switch reused for ruins older than a stated age. It changes world bytes, so it rides with the next generator stage. Alternative: sacked ruins keep fading (a burned village leaves little to explore). | Q-P5-03-3 (section 2); P5-03 spec 11, P3-05 (fading) | Agreed (2026-11-24): keep every ruin. The lead schedules it with P5-06, the next generator stage not yet in implementation, since more standing ruins move the lair and undead figures. |

### P5-04 alliances and trade (spec on branch `origin/p5/04-spec`)

| # | Question | Decision | Source |
| --- | --- | --- | --- |
| Q-P5-04-D1 | Do allies fight inside the partner's battles or in separate wars? | 2026-11-24: as recommended, allies fight in the partner's battles (`allied_battle`). | P5-04 spec 24 item 1; props "alliances and trade, P5-04" |
| Q-P5-04-D2 | Spoils of an allied war. | 2026-11-24: "the ally should receive a share and if the other ally doesn't want to give it, it might sour the relationship." | Same, item 2 |
| Q-P5-04-D3 | Elves and faeries and the alliance. | 2026-11-24: as recommended; allied by origin, never broken by a refusal. | Same, item 3 |
| Q-P5-04-D4 | Betrayal and desertion. | 2026-11-24: as recommended. | Same, item 4 |
| Q-P5-04-D5 | Wealth and vassalage. | 2026-11-24: as recommended; no wealth number, vassalage after figures. | Same, item 5 |
| Q-P5-04-D6 | Mines and arms (part C) now or with P5-07? | 2026-11-24: now; schema 11, generator 0.26.0. | Same, item 6; props "Schema 11: mine sites" |
| Q-P5-04-D7 | How is the bloc bound kept? | 2026-11-24: as recommended, by rule (500 to form, 700 to keep). | Same, item 7 |

### P5-02 monsters, P5-01 and P5-12 follow-ups, P5-00 overview

| # | Question | Decision | Source |
| --- | --- | --- | --- |
| Q-P5-02-D1 | Narrow the flare-up rule: a monster's flare-up forces no war. | 2026-11-23: "I accept the narrowing." | props "Paul's decisions of 2026-11-23 on P5-02's open questions" item 1 |
| Q-P5-02-D2 | Drop monster lines from the `civs4` summary if the median passes 1,100. | 2026-11-23: "That's fine to drop." | Same, item 2 |
| Q-P5-02-D3 | Build outposts (watchtowers) in P5-02. | 2026-11-23: "Now is good if it's easy now"; built. | Same, item 3 |
| Q-P5-02-D4 | How a settlement ended: a recorded cause or a new status? | 2026-11-23: a recorded cause (`settlement.ending`); "I take the recommendation." | Same, item 4 |
| Q-P5-02-D5 | Ancient renamings. | 2026-11-23: no change now; later, thresholds relative to the population of the time. | Same, item 5; also P5-12 critic finding 6 |
| Q-P5-02-D6 | Territory colours of P4-03a; share of renamings by capital sack. | 2026-11-23: "the colors look good to me"; "if the capital is sacked the conquerors will want to rename it." | Same entry, "Also decided" |
| Q-P5-02-D7 | Monsters take small settlements preferentially (lair on a former settlement open at the end, 44% was low). | 2026-11-23: "I'd say the monsters would attack smaller settlements preferentially as easier targets." Bound restated to 65 of 100 worlds (see open Q-P5-03-8). | props "Paul's wish of 2026-11-23" |
| Q-P5-02-D8 | May an undead host risen in a ruin overrun one living settlement? | 2026-11-23: "Keep that, makes them more scary." | props "Paul's decisions of 2026-11-23 on P5-02 (undead in ruins, summary length)" |
| Q-P5-02-D9 | The `civs4` summary median 1,101 against a bound of 1,100. | 2026-11-23: "Fine"; the miss accepted. | Same entry |
| Q-P5-01-D1 | T16, repeated battles: restate as a rate. | 2026-11-23: "2 per thousand sounds pretty low, should be fine." | props "P5-01's T16 restated as a rate" |
| Q-P5-01-D2 | The quarrel gate's cost in time (P5-01 question 1). | 2026-11-22: `quarrel_strength_permille` stays 1000. | props "report length target restated, the quarrel threshold kept"; [P5-01 10](specs/p5-01-followups.md) |
| Q-P5-01-D3 | The `civs4` summary length (P5-01 question 2) and T18. | 2026-11-22: default median at most 700, max 800; `civs4` median at most 1,100, max 1,400. | Same entry |
| Q-P5-01-D4 | The critic's three notes (doubled suffixes, `Tarden`, the report's refuges list). | 2026-11-22: "carry them into P5-12." | props "the P5-01 critic's three notes go to P5-12" |
| Q-P5-12-D1 | Should history rename regions, and give mountain peoples a history of their own? | 2026-11-22: both accepted; the share of grim region names lowered in data. | props "history renames regions and a history for the mountain peoples" |
| Q-P5-00-D1 | Sites in P5 or P6? | 2026-11-22: as recommended, P5-02 creates `site`. | props "the P5 overview's questions go with their recommendations" item 1 |
| Q-P5-00-D2 | Gods late with all five kinds of intervention? | 2026-11-22: as recommended, P5-08 after monsters and figures. | Same, item 2 |
| Q-P5-00-D3 | Renamed regions early? | 2026-11-22: as recommended, P5-12 right after P5-01. | Same, item 3 |
| Q-P5-00-D4 | Sub-peoples in P5? | 2026-11-22: none inside P5's stages; one culture per race; hill dwarves optional after P5-07, dark elves after underground geography. | Same, item 4; [P5-00 9.3, 11](specs/p5-00-history-depth-overview.md) |

### P4 viewer v1 (phase approved 2026-11-24)

On 2026-11-24 Paul, after using the viewer on seed 42 at generator 0.24.0: "the viewer works great, no concerns with it." Every choice below stands as built (props "Paul's review of P4 Viewer v1 (2026-11-24)"). The lead's lean towards a ticker strip below the map is dropped.

| # | Question | Decision | Source |
| --- | --- | --- | --- |
| Q-P4-04-1 | Marker shape and size by kind, not by population. | Stands as built. | [P4-04 16 item 1](specs/p4-04-markers.md) |
| Q-P4-04-2 | One ring per event place, with the highest symbol. | Stands as built. | P4-04 16 item 2 |
| Q-P4-04-3 | No markers on a world without history. | Stands as built. | P4-04 16 item 3 |
| Q-P4-04-4 | Hidden refuges drawn like any other. | Stands as built. | P4-04 16 item 4 |
| Q-P4-04-5 | Markers on by default, faded ruins off. | Stands as built. | P4-04 16 item 5 |
| Q-P4-05-1 | Browser in a right-hand pane with Browser and Legend tabs. | Stands as built. | [P4-05 14 item 1](specs/p4-05-browser.md) |
| Q-P4-05-2 | Follow walks the filtered list. | Stands as built. | P4-05 14 item 2 |
| Q-P4-05-3 | One level for list and block. | Stands as built. | P4-05 14 item 3 |
| Q-P4-05-4 | Highlight by dimming. | Stands as built. | P4-05 14 item 4 |
| Q-P4-05-5 | Glyph changes now (heavier ruins, haloed faded ruins, green plague). | Stands as built. | P4-05 14 item 5 |
| Q-P4-05-6 | A plain click on the map selects. | Stands as built. | P4-05 14 item 6 |
| Q-P4-06-1 | Quiet years at ten times the speed, not jumped. | Stands as built. | [P4-06 14 item 1](specs/p4-06-history-movie.md) |
| Q-P4-06-2 | Playback walks the browser's list. | Stands as built. | P4-06 14 item 2 |
| Q-P4-06-3 | Scrubbing during play pauses. | Stands as built. | P4-06 14 item 3 |
| Q-P4-06-4 | The ticker over the map's lower edge. | Stands as built; the lead's lean towards a strip below is dropped. | P4-06 14 item 4 |
| Q-P4-06-5 | Defaults: 10 years a second, skip on, ticker on. | Stands as built. | P4-06 14 item 5 |
| Q-P4-06-6 | The year bar's two rows. | Stands as built. | P4-06 14 item 6 |
| Q-P4-06-7a | Recording format (AVI at 30 fps; PNG sequence for editing). | Stands as built; confirming the command on Windows is open (Q-P4-06-7). | P4-06 14 item 7 |
| Q-P4-03-1 | Humans in teal. | 2026-11-23: "the colors look good to me." | [P4-03 12 item 1](specs/p4-03-history-view.md); props 2026-11-23 decisions |
| Q-P4-03-2 | Inner borders dimmed (not left out). | Same decision. | P4-03 12 item 2 |
| Q-P4-03-3 | Saturated realm colours. | Same decision. | P4-03 12 item 3 |
| Q-P4-03a-1 | Luma bound 175 for the border dim (not 190). | Same decision (colours stand). | [P4-03a 8 item 1](specs/p4-03a-territory-colour-followups.md) |
| Q-P4-03a-2 | Goblin 3 colour. | Same decision. | P4-03a 8 item 2 |
| Q-P4-03a-3 | Half strength for free borders. | Same decision. | P4-03a 8 item 3 |
| Q-P4-00-1 | Layer catalogue in the library. | 2026-11-22: as recommended. | props "the P4 overview's questions go with their recommendations" item 1; [P4-00 11](specs/p4-00-viewer-v1-overview.md) |
| Q-P4-00-2 | The history movie: last stage, playback, Godot's Movie Maker. | 2026-11-22: as recommended. | Same, item 2 |
| Q-P4-00-3 | The viewer opens at the present (year E). | 2026-11-22: as recommended. | Same, item 3 |
| Q-P4-00-4 | Civilization colours: a hue family per race, a shade per civilization. | 2026-11-22: as recommended. | Same, item 4 |
| Q-P4-00-5 | Walkthrough world: seed 42 at 1024. | 2026-11-22: as recommended. | Same, item 5 |

### P3 History core (approved 2026-11-22), questions explicitly decided

Paul's decisions of 2026-11-19 and later on the P3 specs; all "as recommended" unless stated.

| # | Question | Decision | Source |
| --- | --- | --- | --- |
| Q-P3-00-1 to 11 | P3-00 overview 15 items 1 to 11: quiet steps of 25 years; year 0 is the first elven awakening; one creator god per race; territory by whole regions; no stored event text; event rules in code with TOML numbers; roads wait for P5; small worlds not judged; one culture per race; report as `report --history`; settings stored from schema 6, `--divine-script` refused until P5. | 2026-11-19: every interim choice accepted (eleven rows in one). | props "the P3 interim choices are accepted; names are ASCII and unique"; [P3-00 15](specs/p3-00-history-overview.md) |
| Q-P3-02-1 to 3 | P3-02 10: first values of the six cultures' sounds; ASCII only; names unique across kinds. | 2026-11-19: accepted; "names are ASCII and unique". | Same entry; [P3-02 10](specs/p3-02-names.md) |
| Q-P3-03-1 to 6 | P3-03 16: subsets without elves; creator gods of absent races; data errors exit 3; test-pattern worlds record settings; hash cases; `[chronology]` without a format bump. | 2026-11-19: "I accept all the recommendations." | props "the chronology questions"; [P3-03 16](specs/p3-03-chronology.md) |
| Q-P3-04-1 to 6 | P3-04 19: phase lengths scale with span; last age mostly active; flare-up cap 45% floor 10%; catalogue in code; resume as a library seam; a `flare_up` event. | 2026-11-19: "all the recommendations are accepted." | props "the simulation engine questions"; [P3-04 19](specs/p3-04-simulation-engine.md) |
| Q-P3-05-1 | Population density per race. | 2026-11-19: stays a field (`density_permille`); Paul likes deriving it from age but expects it hard to tune. | props "peoples questions: density stays a field"; [P3-05 19](specs/p3-05-peoples.md) |
| Q-P3-05-7 | Faeries in forest. | 2026-11-19: faeries live in forested land, wet or not (data change, shipped in P3-08). | Same |
| Q-P3-05-2 to 6, 8 | Reach from capital; `civs-per-race` is a request; no pressures in quiet steps; secession; migration deferred; plague that empties a settlement does not spread. | 2026-11-19: "The rest ... can go with their recommended resolution." | props "the remaining peoples questions" |
| Q-P3-06-1 to 10 | P3-06 19: limited wars; wars in yearly ticks; prowess per race; no race wiped out; coalition by fear, no vassals; aggression squared; armies march two borders; event count estimate corrected; humans on open land; "already at war" when dwarves arrive. | 2026-11-19: "also accept all the ones in p3-06." | props "the expansion and conflict questions"; [P3-06 19](specs/p3-06-expansion-conflict.md) |
| Q-P3-07-1 to 6 | P3-07 19: report constants; summary size; no filters in v1; world without history refused; islet threshold; stdout default. | 2026-11-19: "And on the history-report.md also." | props "the history report questions"; [P3-07 19](specs/p3-07-history-report.md) |
| Q-P3-07-critic-1 | World critic: keep ids and refs on every line of the summary, or a plain form? | 2026-11-22: keep ids and refs (Paul's choice recorded as A9). | [P5-01 12](specs/p5-01-followups.md); [P3-07 critic](reviews/p3-07-history-report-world-critic.md) |
| Q-P3-08-1 to 5 | P3-08 10: dwarven sites; battle losses from the smaller force; one quiet era per quiet stretch; fewer famines and plague spreads; the three-word template form. | 2026-11-20: "I accept all your recommendations in P3-08 tuning." | props "the P3-08 tuning questions"; [P3-08 10](specs/p3-08-followups.md) |
| Q-P3-02-11.10-1 | English-word rule width in the name filter. | 2026-11-20: the short reject list; "the happy accidents should be preserved." | props "decisions of 2026-11-20 on the name filter questions"; [P3-02 11.10](specs/p3-02-names.md) |
| Q-P3-02-11.10-2 to 7 | Region names share the filter or not; syllable edits; god style; elven realm form; orcish apostrophe parts; public lists. | 2026-11-20: as recommended. | Same |
| Q-P3-09-1 to 11 | P3-09 8: flight of the last refuge; a lost war always costs the loser; revenge; runaway per race; orcs' share; faeries never strike back; race fields; local levies; three borders; no map-size rule; summary rules. | 2026-11-20: "I accept all your recommendations on P3-09 conflict balance." | props "the P3-09 conflict balance questions"; [P3-09 8](specs/p3-09-conflict-balance.md) |
| Q-P3-09-critic-1 to 6 | World critic's six questions on P3-09 (including goblins starting most wars, human aggression). | 2026-11-20: recommendations taken for 1 to 4 and 6; goblins may start most wars; do not raise human aggression. | props "decision of 2026-11-20 on the six questions from the P3-09 review"; [P3-10 10b](specs/p3-10-followups.md) |
| Q-P3-10-1 to 6 | P3-10 10: one compass name per land noun; one quiet era per quiet phase; cause clause placeholder; thousands separators; faerie and dwarven site data; `Mammga` stays. | 2026-11-20: "Yes I agree with the recommendations on all five." | props "the P3-10 questions"; [P3-10 10](specs/p3-10-followups.md) |
| Q-P3-10-7 | Orcs that never quarrel. | 2026-11-20: "having the orcs start with a quarrel with a neighbor is reasonable." | props "orcs awaken with a quarrel" |
| Q-P3-10-R1R2 | The lead's rulings on orc hidden years and aims won by holding the goal. | 2026-11-22: confirmed. | props "the orc rulings confirmed, and four questions answered" items 1, 2 |
| Q-P3-10-critic-1 | World critic: how often may the orcs end broken? Faerie names soft or stranger? | 2026-11-21 and 2026-11-22: faerie names keep their character; the orc age as a gamble is fine. | props "faerie names keep their character"; same 2026-11-22 entry items 4, 5 |
| Q-P3-11-1 | Orcs at war with goblins welcome? | 2026-11-22: "It makes sense that evil would attack evil sometimes." No change. | Same 2026-11-22 entry item 3; [P3-11 critic](reviews/p3-11-followups-world-critic.md) |
| Q-P3-11-2 | A war fought over another region than its claim. | 2026-11-22: a fresh claim on the new goal (option b), done in P5-01. | [P3-11 10 item 1](specs/p3-11-followups.md); same entry item 6 |
| Q-P3-11-3 | The faerie coda `p`. | 2026-11-22: stays removed. | [P3-11 10 item 3](specs/p3-11-followups.md) r3 |
| Q-P3-orcs-1 | Orcs at peace among goblins. | 2026-11-21: accepted. | props "orcs at peace among goblins is accepted" |
| Q-P3-names-1 | Faerie names: keep character, without the baby-talk sounds. | 2026-11-21: decided. | props "faerie names keep their character" |

### P1 Geography (approved 2026-11-19), questions decided by name

| # | Question | Decision | Source |
| --- | --- | --- | --- |
| Q-P1-01-8 | Pass cut cap `pass_max_cut_m`. | 2026-11-17: 500 m. | [P1-01 12 item 8](specs/p1-01-elevation.md) |
| Q-P1-03-7 | Per-world temperature offset. | 2026-11-17: uniform +-2 C in whole tenths. | [P1-03 12 item 7](specs/p1-03-climate.md); props "More natural biomes, per-world temperature" |
| Q-P1-03-1,2 | Wind direction per world; cool climate span. | 2026-11-18: accepted (the "choices of taste for Paul"). | props "Second-pass geography: choices of taste for Paul" |
| Q-P1-04-critic | Heath stripe, fen patches, habitability limits (critic options for Paul). | 2026-11-18: leave as they are. | props "Paul's decisions of 2026-11-18" |
| Q-P1-06-1 | Region names: placeholders or identity. | 2026-11-19: names with identity, no numerals. | [P1-06 12 item 1, 14.5](specs/p1-06-regions.md); props "region names get identity" |
| Q-P1-06-14.5 | The questions r3 raised (14.5). | 2026-11-19: answered; recommendations taken. | props "decisions of 2026-11-19 on the region name questions" |
| Q-P1-approval | P1 as a whole and the world critic's recommendations (1024 reference size, pass by col, river border share, islet threshold). | 2026-11-19: P1 approved, recommendations accepted. | props "P1 Geography approved" |

---

## 3. Settled by phase approval

P0 and P1 were approved by Paul on 2026-11-19 and P3 on 2026-11-22. Each question below was put with a stated interim choice, which the build follows, and no later objection was found. P4-01 and P4-02 are listed on the basis of the P4 approval of 2026-11-24; the lead's note named only P4-04 to P4-06, so check these.

<details>
<summary>P0 Foundation (approved 2026-11-19), 23 questions</summary>

- P0-01 1: Q32.32 fixed point.
- P0-01 2: round half away from zero.
- P0-01 3: overflow is a fatal error, never saturates.
- P0-01 4: xoshiro256** seeded by SplitMix64.
- P0-01 5: phrase normalization (decided in the design doc, 2026-11-15).
- P0-01 6: 2D gradient noise, 8 gradients, quintic fade.
- P0-02 1: schema version 1 holds `meta` and `layer` only.
- P0-02 2: schema-change workflow during the prototype.
- P0-02 3: `layer.id` surrogate column.
- P0-02 4: project codec 1 now, general codec later.
- P0-02 5: working database in memory.
- P0-02 6: map orientation, row 0 north.
- P0-02 7: `seed_phrase` is part of the file.
- P0-03 1: floats rejected, fractions as decimal strings.
- P0-03 2: lower-case file names only.
- P0-03 3: one kind per directory.
- P0-03 4: generator tuning as a data kind (settled by P1-00 item 3).
- P0-03 5: no Unicode normalization of strings.
- P0-04 1: no random default seed.
- P0-04 2: `report` writes to stdout.
- P0-04 3: the `--test-pattern` stage.
- P0-04 4: `render` contract is the pixel buffer.
- P0-04 5: the CLI command list follows section 13.

</details>

<details>
<summary>P1 Geography (approved 2026-11-19), 58 questions with a stated interim choice</summary>

- P1-00 1 to 10: map-size convention; stored-layer rule; tuning as a fixed-id `worldgen` kind; biome categories; layer additions are not schema changes; 15 s budget at 1024; `--threads` default; report format version; second-pass report keys; second-pass catalogue and schema.
- P1-01 1 to 16 (except item 8, decided above): lake_max_cells `int64`; lake share cap always applies; `step_p999_m` hard check; river density; pockets get mountains; no lakes on small maps; pass sites stored; report walkability measure; summits protected by rules; zero "switch" values removed; memory budget; 512 coverage; natural gaps tested first; engineer and code disagreements; findings in the code.
- P1-02 1 to 4: no endorheic lakes; uniform rain; river threshold 0.125 km2; chamfer 5-7 coast distance.
- P1-03 3 to 6, 8, 9: rainfall-weighted discharge not in P1; wind stored in table `climate`; lakes do not recharge the air; rainfall size dependence; one draw for the offset; range check of `temp_offset_dc`.
- P1-04 1 to 7: fixed two-pass window; `wet_window_m` bound 2000; new biome values; steppe fertility 0.6 (revisited in P1-05); fen at 512; rule-field checks; second-version questions resolved.
- P1-05 1 to 7: `forage` fifth score; steppe fertility 0.7; absolute scores; habitability weights 70/15/10/5; fertile threshold 0.65; small walkable pockets; timber without a rain term.
- P1-06 2 to 10: no sea regions; region size and count; borders by height above drainage; large river class 6; upland regions; table `region_biome`; region summary columns; passes linked to borders; islets are regions.

</details>

<details>
<summary>P3 History core (approved 2026-11-22), 14 questions with no explicit decision found (P3: 7, P4-01 and P4-02: 7)</summary>

- P3-01 1: shipped weights are first values (tuned in P3-05).
- P3-01 2: `--test-pattern` accepts history flags and ignores them.
- P3-01 3: cross-kind data conditions checked at the stage.
- P3-07 critic 2 and 3: unpursued claims stay in the chronicle; the summary opens with the chronicle (the report was approved as built; B-notes taken up in P5-01).
- P3-10 round-2 critic N1 and N2: orcs striking in their first century (answered by the P5-01 quarrel gate and Paul's 2026-11-22 answers); foothold cessions name the towns (P3-11 scope).
- P4-01 14 items 1 to 3: colours (later confirmed, 2026-11-23), no realm borders (done in P4-03), exact census only for population between rows.
- P4-02 10 items 1 to 4: no unit listing in `worldgen-cli`; catalogue as code; `RegionRecord` gains `biome`; descriptions not shown yet.

</details>
