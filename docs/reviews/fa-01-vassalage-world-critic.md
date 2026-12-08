# World critic review: FA-01 vassalage (generator 0.34.0)

Material: 17 default 1024 worlds, seeds 0 to 15 and 19, full and summary reports (`~/.cache/the-unmapped/out/fa01-critic`, deleted after the review). Whole-sample counts: 23 submissions (19 after a war, 4 under threat), 13 vassal calls joined, 12 refused, 8 overlord defences, 295 vassal tribute lines (11 are forfeits), 10 rebellions, 10 releases, 0 absorptions. 4 worlds (3, 7, 8, 15) have no bond; seeds 5, 12 and 19 have the most.

## Verdict

Merge, with follow-ups. The best bonds read as real stories (s13 Thon Throne under the Gagg Horde, s5 Saethoth, s12 Gruzz Horde), but one rebellion motive contradicts the event beside it, releases and rebellions often carry no stated reason, and the summary chronicle drops the submissions, rebellions and releases of exactly the worlds that have the most of them.

## What works

- Submissions follow their cause: 19 of 23 sit in the same year as the `peace` that ended a war and cite it (s12 e558 then e559; s13 e319 then e320; s2 e691 then e692; s19 e387 then e388).
- Bonds have a life in the long ones. s13 c6 under c3: submitted e320 (3434), rebelled "Long chafing" e464 (4189) and lost (the crushed rebellion shows as e471 `tribute`), rebelled again "Grown strong" e652 (4820), "fought to a standstill and went free" e673 (4829). s5 c1: e292 (3481), "Bearing an old hatred ... rose" e708 (4848), war_won e720, "won its freedom" e721 (4860). s19 Warrens of Gitch: 1,744 years, two calls answered (e940, e1049), rebellion e1535, freedom e1603.
- A rebellion opens with a claim and a war ("Claimed the same year. The second war between them."), so a reader can follow it (s12 e1026, e1027, e1028).
- The `[vassalage]` block is a good one-line-per-bond digest (s19: `c4 ... 3338-5082, after a war, e388; tribute 34 times, 23438 people; joined 2, refused 0; rebelled e1535; won e1603`).
- Few bonds, and rarely stacked: 1 to 3 in most worlds. It does not feel tidy or over-run.

## Findings

### F1. A rebellion "abandoned in its hour of need" in the year its overlord came to its defence (s19 e1534, e1535)

> 5042 e1534 The Zeegeetch Mob took up arms for its vassal the Warrens of Gitch against the Bogib Mob. [causes e388, e1532]
> 5042 e1535 Abandoned in its hour of need, the Warrens of Gitch under Gnitskeeg threw off the yoke of the Zeegeetch Mob. [causes e388, e1389]

The overlord defended, then the vassal rebels as if abandoned. The motive cites e1389, a war declared on Gitch 150 years earlier (4892) that the overlord never joined. The sentence contradicts the line before it, and its cause is too old to be the reason. A player reading the history sees an oath-breaker with no cause. Direction: motive 6 (abandoned) should require that an unanswered protection call is recent (a few years) and that no `overlord_defended` exists for that war; and the cause should be the war the overlord skipped, or the clause should be left out. A skipped call writes no event (spec 14.1), so the reader cannot check this: either write a quiet event for a call not answered or leave out the motive.

### F2. The summary drops the vassal stories in the worlds that have the most (s5, s12, s19)

Counts of events in full against summary chronicle: s19 submissions 5/0, rebellions 3/0, releases 2/0; s12 submissions 3/0, rebellion 1/0, release 1/0; s5 2/0, 1/0, 1/0. Small worlds keep them (s4 2/2, 2/2, 2/2; s14 all). Yet s12 keeps a salience-35 `vassal_refused` (e1375) and a salience-30 `overlord_defended` (e2016) while e559, e872 and e1026 (60 to 70) are left out. The `[vassalage]` block lists the bonds, but with ids and `e`-numbers only, so the reader of the summary meets s19's 1,744-year bond and its rebellion as a bare line. The submissions and rebellions are the events a player would want. Direction: raise the summary rank of kinds 121, 125 and 126 above that of companion kinds 124 and 128 (which only follow a war), or reserve a small per-world quota (two to three lines) for vassalage events; add them to the realm's `milestones` count if they are not already.

### F3. Releases and rebellions often give no reason a reader can see

- s2 e774 "The Krok Horde was released from its oath by the Snoskrag Mob" (5554), cause e692 (the submission, 472 years earlier). The same year the overlord's neighbour starts a war elsewhere; nothing shows why the overlord let go.
- s14 e659 tribute, then e660 "The Gox-Greezz Mob was released from its oath by the Grotch Mob" (5129): the vassal pays tribute and is freed in the same year, after 1,344 years, with e284 as the only cause.
- Rebellions cite the submission (e320, e292, e388, e549) as cause, not what changed: s13 e652 "Grown strong" cites e320 though the war that follows (e654) is what the reader sees; s19 e2079 "Bearing an old hatred" is a vassal that bowed "fearing war" 58 years before (e2021).

Why it matters: a dark-fantasy history gets its weight from old grudges that can be followed. "Was let go" or "released" with no event of a cause is a gift, not a story. Direction: add the real cause to the event (the overlord's war, the vassal's ruler's reign event, the old war) and print a short clause (`... was released from its oath by X, whose war with Y left it no strength to hold it`). A release by the overlord should be rare, and its cause should be an event in the last century.

### F4. The refusal motive is almost always one phrase (11 of 12), and one vassal refuses for a thousand years without a consequence

"Grown cold toward its overlord" is motive 4 in 11 of 12 refusals (motives 1 once; 0, 2, 3 never). s12 Rethglo refuses 5 times (e1155, e1375, e1708 and two more) as "Grown cold" under the same overlord from 4617 to the end and neither rebels nor is freed; s13 e1118 and e1350 are word for word the same, 285 years apart. A refusal is also a three-line event: the refusal, `vassal_tribute ... as a forfeit for its refusal; 167 were carried off` and `settlements_ceded` (s12 e1375, e1376, e1377; e1708, e1709, e1710; s13 e1350, e1352). A player is told that the vassal was punished by losing people and a town, but the third sentence, "The House of Rethglo gave up Sneegrurk Hole in the Drowsing Rises to the Warrens of Geeb-Kreek", does not say why (the cause is only in the id). Direction: (a) make "grown cold" depend on an event (a former war, a figure's temper) and print the grievance; (b) let a vassal that has been refused and fined twice draw a rebellion with motive 3 or 4 so that grievances run to something; (c) give the kind 40 template a vassal clause when its cause is a refusal (`For its refusal, the House of Rethglo gave up ...`).

### F5. A crushed rebellion is silent and leaves a bond that looks unbroken

s13 e464 (4189) rebellion, e469 battle, e470 peace, e471 `tribute/50` "The Thon Throne paid tribute to the Gagg Horde; 272 were carried off." Nothing says the revolt failed or that the Thon Throne is still a vassal. `[stats]` counts it as "lost 1" and the bond line shows `rebelled e464, e652`. Likewise s19 e2079 (Duchy of Deas) and s5. The reader gets a revolt and then a plain war tribute, which reads like any war. Direction: write the outcome of a lost rebellion into the tribute (`... was crushed, and paid tribute; it remained its overlord's vassal`), or add an event for a failed rebellion (the spec avoids new kinds, so a new `rebellion_ended` value on `tribute` or a template variant for the war's `peace` line would do).

### F6. Tribute is the dullest line in the history: 295 lines in 17 worlds, up to 69 in one (s5, s19), strictly rotating three openers

s5: 69 lines; s19: 69; s12: 52. Each is "`X paid tribute to Y; 127 were carried off.`", "`X sent its due to Y; ...`", "`X rendered tribute to Y; ...`" in fixed order (telling = n mod 3), all citing the one submission event. "Sent its due" followed by "carried off" is a contradiction in kind: something sent is not carried off. "Carried off" also reads as a raid; whether it means slaves or goods is unclear. s13 has no tribute for the first 549 years of the bond (3434 to 3983, e412 is the first), then one every 50 years. Direction: one line per bond per few centuries at most (a "tribute continued" count in the bond line is enough); say "sent X souls" or keep "were carried off" for war tribute (kind 34) only; or fold the periods into one event (`periods` already exists in the data); explain the start in s13.

### F7. The `vassals:` line gives ids only, `allies:` gives names

Summary s19: `vassals: 2; at the end: c7, c13`; `allies: 7; at the end: c16 The Warband of Thul`. A summary reader has to find c7 elsewhere. The viewer links tagged segments, but a text report is read as text. Direction: print `c7 Clan Mairk, c13 The Warrens of Dreenk` as the allies line does (the bond lines of the `[vassalage]` block, `c5 The Gruzz Horde under c3 The Neex Horde`, already do).

### F8. Threat submissions do not show the threat (s0 e549, s6 e1107)

"Fearing war, the Twiwhiwae Ring under Flatygla bowed to the Duchy of Deas ..." cites e504; "Fearing war, the Kingdom of Deshus under Bild II bowed to the Warband of Shu'thoz ..." cites e1102, a claim six years earlier (5824) with a plague and a succession crisis in the year before (e1104, e1105). The chain exists but the text names neither the claim nor the weakness. Direction: add a clause from the cause (`... after the Warband of Shu'thoz laid claim to the Fallen Wood`), as the war templates do with "(Claimed since ...)". Four of 23 submissions are threats; with the clause they will be the strongest.

### F9. Openers and tidiness

"After its defeat," opens 19 of 23 submissions; rebellions use "Bearing an old hatred" 5 of 10 times; the rest of the rebellion and release wording varies well. All 23 bonds are the vassal's first loss in the war that ends: none comes through a marriage, a plague or an overlord's gift. About 14 of 23 submissions fall in the last 700 years, so a world's early ages have no bonds (three oldest: s19 e388 3338, s13 e320 3434, s5 e292 3481). No absorption in 17 worlds (spec 6.4 calls it rare, fine) and no "overlord fell" release. Direction: lower the share of motive 3 in rebellion or tie it to a recorded earlier war between the pair, and let the threat path fire in the earlier ages.

### F10. Smaller notes

- s19 c7 Clan Mairk is vassal of c13 (4925 to 5033) and later, in 5437, of c5 which holds c13 as vassal since 5240: a vassal's former overlord is now a fellow vassal. It reads well, but nothing in the text says so.
- s12 e563: a vassal that submitted at e559 refuses the summons two years later because it is "Grown cold toward its overlord"; two years after defeat is early for that phrase.
- `ally_refused` (e1966) and `vassal_refused` differ in effect: the ally's "its ally did not forget it" has a grudge clause, the vassal's has the forfeit; fine.
