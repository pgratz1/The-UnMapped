# World critic review: FA-01a vassalage follow-ups (generator 0.35.0, report v16)

Material: default 1024 worlds, seeds 0 to 19, both report levels (`~/.cache/the-unmapped/out/fa-01a-critic`). 16 worlds have a bond; seeds 3, 7, 8, 15, 16 and 18 have none. Totals: 29 submissions (4 under threat), 14 rebellions, 11 releases, 16 refusals, 3 absorptions.

## Verdict

Merge with follow-ups. The FA-01 faults are fixed (the false abandonment, the silent summary, the tribute flood, the bare `vassals:` line). What is left is thin motive wording and one ending note that does not cover every ending.

## What works

- F1 gone: no rebellion in 20 worlds has an `overlord_defended` for the same vassal. The two "abandoned" rebellions carry the new note and read well: s19 e550 (3520) "(No help had come from the Zeegeetch Mob when the Slitch Horde made war on the Warrens of Gitch in 3462.)", s5 e990 (5613) "...when the Zeezz Mob made war on the Realm of Saethoth in 5572". Both cite the skipped war.
- F2: every world with a bond shows its submission in the summary. Every world with a rebellion shows it: s1, s4, s9, s17, s19 and s13 show it with its ending; s0 shows the rebellion and the war's ending e865 but not as a vassal ending. s19 gives a full story: e388 submission, e550 abandoned, "rebellion was crushed" e586, e827 crushed e848, e1588 and a standstill e1620.
- F5: five "(The rebellion was crushed; X remained a vassal of Y.)" notes (s13 e850, e1445; s19 e586, e848, e2534), and `rebelled e827 (lost)` on the bond lines.
- F8: all four threat submissions name the claim (s0 e549, s5 e1204, s19 e1240, s6 e1107).
- F7: `vassals: 3; at the end: c6 The Realm of Raeliell, c10 The Zeezz Mob` (s5).
- F3: releases now carry a cause: s19 e1724 "in reward for its service", cause e1647, a recent joined war.
- Tribute no longer dominates the chronicle (see F3 below).

## Findings

**F1. Rebellion motives are mostly boilerplate.** The 14 rebellions split: motive 0 "Long chafing under its yoke" 5, motive 7 "Long defiant of its overlord's summons" 4, motive 6 abandoned 2, motive 4 "Under a proud ruler" 2, motive 2 "Grown strong" 1. Motives 1, 3 and 5 never fire. "Long chafing" cites only the submission and appears alone in five worlds (s0 e858, s1 e882, s4 e727, s9 e730, and s13 e462). A reader learns nothing about why it rose then. "Long defiant" does cite a refusal (s19 e827 cites e691; s13 e827 cites e765), so it reads as a cause. Suggestion: draw "chafing" only when the bond is old, or when the vassal has paid tribute at least twice; give a young bond with no stated reason a different, honest line.

**F2. A crushed rebellion is marked only when its war ends in `peace` or `war_won`.** s0 e858 (5978) is "(lost)" on the bond line, but its war ended by `search_abandoned` e865 ("found no one; the war ended after four years") with no "crushed" note; the reader sees a hunt and no sign that the Twiwhiwae Ring stayed a vassal. Extend the note to `search_abandoned`, `truce` and `settlements_ceded` endings (or any ending that leaves the bond in force).

**F3. Tribute: acceptable as is, no grouping needed.** Lines per world (20 worlds): 0 0 0 0 0 0 0 0 1 1 1 1 4 9 14 15 22 33 36 41; median 1 (9 among the 12 worlds that have any), max 41 (s19), against 69 in FA-01. None reach the summary. The wording "in 252 souls" reads clean and fixes the "sent its due ... carried off" mismatch. A single bond makes at most about 17 lines (s19 c4, 17), spread over centuries, one per hundred years, so no scene repeats. A cap of 40 might be exceeded in rare worlds, but a full report is a record. Small blemish: the bond line says `tribute 1 times` (six bonds).

**F4. Refusal motives remain narrow.** 16 refusals: 7 "Grown cold", 6 "At its ruler's word", 1 "Still bitter at its submission" (s12 e563, two years after e559, correct), 1 "Loath to march", 1 busy; none in codes 2 and 3 beyond this. "Grown cold" repeats word for word in one bond (s12 e1387, e1471, e1613, e1810: Neex Horde, 4 times in 423 years). Fine as a record; the motive is not a cause. Follow-up: a short clause naming the grievance when a hatred or a recent war is on file.

**F5. A long bond with no end but absorption reads flat.** s13 c4: submitted e532 (4282), two crushed rebellions, 4 joins, 4 refusals, then absorbed e1610 (5960) after "1,678 years" with only the submission as its cause. The story of two failed risings and a final swallowing is shown in the summary, but the absorption does not say why then.

**F6. Releases are few and kind.** 11 freedoms: 4 won, 5 standstill, 2 "in reward for its service", 1 "when it bowed to another" (s12 e1221, a good one). The "own wars" reason never appeared. Fine.

**F7. Small things.** (a) s5 e990: the vassal won three battles alone (e940, e945, e953), yet is "abandoned" 24 years after; true to the rule, a little odd. (b) s19 e550 rose 49 years after the war ended; within the 100-year bound, but "hour of need" is a stretch. Consider shortening `abandoned_years` toward 40. (c) s12: four submissions, no rebellion, one absorbed, three refusals "Grown cold" under one overlord; a world where the oath never breaks. Fine.

## Counts

Rebellion motives (0 to 7): 5/0/1/0/2/0/2/4. Refusal motives (0 to 5): 1/1/0/6/7/1. Releases 11, absorptions 3, crushed notes 5 (one rebellion with none, s0).

## Suggestions

1. Make "Long chafing" conditional (age of bond, tribute paid) or give it a cause.
2. Extend the crushed note to every ending that leaves the bond in force (s0 e865).
3. Add a grievance clause to "Grown cold" repeats and an absorption cause.
4. Print `tribute 1 time`.
