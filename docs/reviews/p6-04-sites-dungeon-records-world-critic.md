# P6-04 Sites and dungeon records: world critic

Date 2026-12-14. Method: seeds 200 to 215 at 1024, default settings, generator of the p6-04 worktree; each world's `[derived_sites]` report read, and the tables `derived_site`, `dungeon`, `event_site` joined (python sqlite) to figures, settlements, artifacts, monsters, books and the layers `water` and `elevation`; four maps rendered with `--markers` at scale 4 and cropped. Files are in `~/.cache/the-unmapped/out/p6-04/critic/`.

## 1. Verdict

Placement is sound and the records are consistent, but the stage is not yet good enough to be called a map a player wants to read: about 94% of the dungeons are empty shells and the tombs and battlefields turn each capital into an unreadable blob. Merge is acceptable if the lead accepts the two "tune" items (F1, F2) as the next change; they do not need new schema.

## 2. What works

- No derived site in water in 16 worlds (about 1,700 tombs, 1,300 battlefields). Tombs are 7 to 9 cells from their death town at the median and never more than 27; barrows are at most 7 cells from their battlefield. Rulers' tombs sit with their own capital, even in ruined towns (174 of 978 tombs lie beside a town that fell), which reads well: "the kings' tombs outlast the city".
- Coherence held: no artifact is a goal of two dungeons, no inhabitant is a dead monster (statuses 1 and 2 only), 4,027 `event_site` rows with 3,928 origin links and 98 resting links.
- Caster tombs with a book (for example seed 200 #214 "tomb of Niera the Learned, died 4006, goal: The Song of the Waking") are the best single thing in the stage: a place, a person, a prize.
- Sanctum dungeons with a living cult (seed 200 #65, #69, #75, #88) are readable and relate to the faiths stage.

## 3. Findings (most serious first)

**F1. Almost every dungeon is empty. Tune.** Dungeons per world 35 to 400 (median about 140). Only 3 to 17 per world have an inhabitant or a goal (seed 200: 14 of 262; seed 205: 10 of 400; seed 212: 3 of 116). Across 16 worlds roughly 94% have inhabitant type 0 and goal type 0. Goals by type are mostly books (a caster tomb) and hoards; artifact goals appear in 3 dungeons across the 16 worlds although the worlds hold 3 to 40 artifacts each (seed 206 and 207 only). Origins: tomb about 77% (seed 200: 228 of 262; seed 205: 342 of 400), mine 1 to 8, fallen fortress 2 to 42, sanctum 0 to 4, lair 3 to 19. A "tomb" dungeon with two levels and nobody in it is not an interesting record; the runtime has nothing to differentiate it but a seed. Suggestions: (a) make only tombs of figures with a reason a dungeon (a caster with a book, a ruler whose artifact was buried or whose temper was corrupted, a ruler of a ruined realm, a barrow from a battle with a fallen named figure), leaving the rest as surface monuments; this would cut tomb dungeons to a dozen or two and put the few good ones against the lairs and fortresses; (b) give a tomb an inhabitant from the history that already exists: undead where a host rose at a ruin, a figure of status "the Forsworn" or a corrupted ruler as "the dark ruler", a cult whose faith the ruler followed; (c) allow an artifact lost in the region (holding state 4 with a region but no site) to be assigned to the nearest dungeon of the same region, as the spec's goal rule 1 allows only an exact site.

**F2. Tombs and battlefields clutter the map at the capitals. Tune.** Seed 200: 114 tombs for 20 settlements, 35 round one capital; seed 209: 28 round one; seed 205: 25 and 24 in seed 213. Battlefields: 283 in seed 205 (barrows 189). Crops `crop-200-tomb.png`, `crop-209-tomb.png` show a white blob of crosses on the capital hiding the settlement glyph and the tower beside it; `crop-205-bf.png` (a battlefield-and-barrow heap on the lake-shore town; the capital glyph is only just visible) and `crop-214-bf.png` do the same for fields at a hill town. Every battlefield sits 9 to 12 cells from a town at the median, so battlefields of one long siege land on the same ring. They are not wrong, but the map is no longer readable at full-world scale, and a player cannot tell the capital from the necropolis. Recommendation (Q-P6-04-2): one burial ground per capital (see section 5). Similarly merge battlefields of one town and war into one field with several events (the `event_site` link exists for that).

**F3. Glyphs at map scale (seed 200, 205, 209, 214 crops). Tune.** The five kinds can be told apart in isolation: tomb is a small black cross, battlefield a red x on white, barrow a grey mound, ruin the black X. But they are 1 cell wide and are drawn in white boxes so a cluster merges into a single white shape, and the tomb cross is visually the same as the gold cross of history's shrine at lower zoom (crop-205-bf, gold cross by the black X). The black X of a ruin and the red x of a battlefield are easy to mix. Suggestions: one colour family for dead places (grey for burials), draw clusters as one glyph with a count, and keep red only for battle.

**F4. Battlefields almost never at passes or on roads. Accept with a note.** `battlefields_at_pass` is 1 in seed 200 and 0 in the other 15 worlds, and `battlefields_beside_road_permille` is 0 to 151 (seed 208: 13; seed 215: 0). The design's idea of battles at passes and along roads rarely shows on the map; history seldom has a pass battle. Not a placement defect. If wanted, it is a history rule (campaigns follow roads), not a derivation rule.

**F5. A monster's hoard is the goal of two dungeons. Fix now (small).** Seed 200: dungeon #1 "The Den of Kreezzsnab" and #4 "Kreezzsnab's Hollow" both give "hoard of Mossback Kreezzsnab (62)"; #2 and #28 both give Geet's hoard (20); seeds 201, 202 each have one more. A monster that moved lair leaves one lair and one ruin-lair; only the monster's current lair should hold the hoard (or only the last). Cheap rule change in 8.3 item 4.

**F6. Levels are uniform. Tune with F1.** Tombs 2, barrows 1 or 2, almost all dungeons are 1 or 2 levels (p50 2); 3 or 4 levels occur in 1 to 6 dungeons per world, from mines and fortresses. Fine as a record but means origin dictates levels. A deep tomb for a long-reigning ruler (or the Butcher) would carry meaning.

**F7. Tomb coverage is nearly every ruler. Accept.** 978 tombs for 1,051 rulers in 16 worlds. Of the sampled sentences, a dead ruler has no clue of reign length or fate in the record (only `died`); the lore pass can read the figure row.

## 4. Patterns across seeds (16 worlds)

- Battlefields 9 to 283 (median 75), barrows 3 to 189 (about 55% of battlefields), tombs 25 to 153 (median 54), graves 0 to 5, ruins 5 to 53.
- Dungeons 35 to 400 (median 140); tomb share 71 to 88%.
- Dungeons with inhabitant or goal: 3 to 17 per world; 0 inhabitants in seed 208.
- Peaks: 15 derived sites (all tombs bar a few barrows) within the top 1% of land height; not many given 4,000 sites, so no peak problem.
- Placement fallbacks (levels 1 to 3) 1 to 21 per world (seed 201: 21; seed 200: 17; seed 211: 17), fine.
- `resting_artifacts` 0 to 5 per world, always equal numerator and denominator.

## 5. Q-P6-04-2: one tomb per ruler or a necropolis per capital?

Keep one record per ruler (the data is right and the lore needs it), but present and play them as a burial ground: draw one glyph per capital with a count, and in P6-09 plan one necropolis dungeon per capital with the individual tombs as chambers, the notable ones (corrupted ruler, caster with a book, artifact buried) marked. That removes the clutter (F2) and the 100-tomb-dungeon imbalance (F1) with no loss of record. Fewer, richer dungeons would give a player more reason to enter any of them.

## 6. Suggestions as rule changes

1. 8.1: tomb dungeons only for casters with a book, rulers with a corrupted temper or a buried artifact; others "monuments".
2. 8.2: add an inhabitant for tombs (undead of the figure, a following of the faith, a horror) where history has an object for it.
3. 8.3 item 4: hoard only for the monster's current lair site.
4. 8.3 item 1: nearest dungeon of the region for lost artifacts with no site.
5. 16: draw clusters as one glyph with a count; recolour burials to one family.
6. Tuning `barrow_min_dead`: barrows are about 55% of battles, at the top of the intended 20% to 60%; raise by a third for a cleaner map.

## 7. Crops

- `/home/pgratz/.cache/the-unmapped/out/p6-04/critic/crop-200-tomb.png` (tomb blob, 35 tombs round one capital)
- `/home/pgratz/.cache/the-unmapped/out/p6-04/critic/crop-209-tomb.png`
- `/home/pgratz/.cache/the-unmapped/out/p6-04/critic/crop-205-bf.png` (battlefields and barrows by a lake town)
- `/home/pgratz/.cache/the-unmapped/out/p6-04/critic/crop-214-bf.png`

## Second look after r3 (commit 79861777)

Method: eight worlds of seeds 100 to 199 (146, 196, 103, 170, 172, 101, 194, 166), tables read from the 200-world set, plus all 100 `dungeon` tables pooled; map crops at 4x of nine places (`/home/pgratz/.cache/the-unmapped/out/p6-04/critic-r3/`).

**Verdict: mergeable with listed follow-ups.** Nothing blocks.

State of F1 to F7:

- F1 (empty dungeons): partly answered. Pooled over seeds 100 to 199: 3,116 dungeons (about 31 a world, down from a median near 140); every tomb or barrow dungeon (494) now has something inside; 146 restless dead (129 in tombs). But 2,187 of 3,116 (70%) still have no inhabitant and no goal: 1,104 of 1,259 fallen fortresses, 755 of 959 lairs, 328 of 347 mines. Artifact goals are 29 in 100 worlds (1 to 2 per world).
- F2 (tomb clutter): answered. One burial cell per capital (up to 30 tombs on one cell, seed 196); no tomb blob.
- F3 (glyphs): mostly answered. No white plates; tomb grey, battlefield small red, barrow green. Clusters still merge through their black outlines (see a).
- F4 (battlefields at passes): unchanged, accepted. 78 of 100 worlds have none.
- F5 (hoard of two dungeons): answered. Zero duplicate hoards in 100 worlds.
- F6 (uniform levels): partly. Levels 1 (683), 2 (554), 3 (6 in 100 worlds); the deep tomb is practically never seen.
- F7: accepted, unchanged.

Judgement on the lead's concerns:

(a) Battlefield clustering: real but moderate. Seeds 146 and 196 have 12 to 19 battlefields and barrows within a 25-cell box round one ruin or capital (best crops `crop-bf146.png` and `crop-bf196.png`). The six-cell red blades stay readable one by one only where isolated. In the cluster they overlap and the black outlines join into a dark mass beside the barrows. The ruin X stays visible. It is no longer the white blob of the first review. Follow-up: when more than about six battlefield or barrow glyphs fall within radius 6, draw one glyph with a count, or hide the barrows first at low zoom.

(b) Burial headstone: valid. In `crop-b146.png` and `crop-b196.png` the grey headstone sits at the capital's lower-left edge, half under its plate, beside the tower, order seat and guild house. It is small and grey on grey, and it is easy to miss. A player will find it only by hovering. Follow-up: offset the burial glyph so that it clears the settlement plate (the draw order puts the plate on top), or give it a one-cell lighter body.

New findings: none that block. Seed 166's crop shows the headstone with a lone barrow and no cluster, so r3 reads cleanly away from capitals.
