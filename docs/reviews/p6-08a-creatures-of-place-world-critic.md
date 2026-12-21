# P6-08a creatures of place and land moods: world critic review

Date 2026-12-20. Generator 0.57.0, `linux-gcc-release` build of the p6-08a worktree. Material: seeds 3, 17, 39, 41, 58, 64, 77, 90, 102, 115, 128, 140, 155, 171, 186, 199 at 1024, all under `~/.cache/the-unmapped/out/p6-08a/critic/` (`w<seed>.db`, `.report.txt`, `.hist.txt`, `.map.png` = `render --composite map --markers` at the end year; `w39`/`w90` also `.nomoods.png` and `.nocreat.png`; crops `crop-*.png` from scale-4 renders). Counts are from the tables `land_mood`, `creature_kind`, `creature_place` and the `[moods]` and `[creatures]` report blocks. The CLI prints no per-place "why" line (`creature_why_text` is library only), so I rebuilt the why from the rows and read the function's source for the wording.

## 1. Verdict
Not yet good to merge as a showcase of Paul's request: the machinery is sound (no world is empty, 14 to 20 kinds in every world, moods sit on the right ground), but the new, imaginative kinds are rare, the roster is dominated by barrow wights and ghouls, the corrupted and hallowed moods are almost without creatures, the blight core is seen in 1 world of 16, and creature glyphs cannot be told apart on the map. Fix F1 to F4 first (data and tuning, no new rules).

## 2. What works
- Every world has 34 to 65 creature places, 14 to 20 kinds, hostile and wary kinds both well represented, a white stag in all 16 worlds, floors never needed (`floor = 0/0/0/0` in all 16). No poor world: the thinnest, seed 41 (34 places, 15 kinds), still has griffins, water horses, selkies, tree wardens, a bound elemental.
- Places are explained by their ground: water horses on rivers, selkies on coasts, griffins and rocs on high ground, drowned dead at broken bridges, ghouls and crows at battlefields, gargoyles at fallen temples, misbegotten and elementals in towers. I found no obvious mismatch (checked w39: hydra at a lair in fen, roc and griffin on the same crag at (500,499) and (494,492), which is a nice pair).
- Fae wood reads well: seed 39 east (`crop-w39-east.png`) shows a teal hatched woodland with the purple faerie towns, a veil ring at the capital, and small foci squares. Seed 58's fae wood at (456,740) round a lake (`crop-w58-fae-wood.png`) is legible too.
- The blight of seed 58 (`crop-w58-blight.png`, radius 80, core 36, year 2217) is a dark purple-grey hatched disc with a dotted core and a road running through it; with the overlay off (`crop-w58-blight-bare.png`) it is a flat grey disc, so the overlay clearly adds the information. The core is visible as a denser dot field.
- Moods cover 11 to 182 per mille of land (median about 60); the toggles `--no-moods` and `--no-creatures` do what they say.

## 3. Findings (most serious first)

**F1. The new and flagship creatures are nearly absent; two old-fashioned kinds dominate.** Over the 16 worlds (771 places): barrow wight 129, ghoul 97, tree warden 77, water horse 61, great bat 54, drowned dead 52, carrion crow 50. Barrow wights and ghouls alone are 29% of all places (47% of the hostile ones on battlefields and barrows). At the other end: unicorn 1 (seed 128, one world of 16), forsaken warden 3 (3 worlds), blight hound 3 (2 worlds), walking thorn 2 (2 worlds), relic thrall 1 (1 world), hydra 4 (3 worlds), fen hag 9, and **shade 0** (never placed). Seven of the 27 kinds appear in fewer than 4 worlds of 16. Paul asked for "twisted trees that walk", "unicorns", "creatures changed by an evil relic": these are the ones he will not meet. The undead spirit of the request ("more than beasts and undead") is met by water horses and selkies, but the ones that tell the story (blight, relic, hallowed) are missing. Suggest: raise `new_kind_permille`/weights for the rare kinds, lower `fill_battlefield`/`fill_barrow` or cap barrow wight and ghoul per world (a `world_max` like the roc's, say 12), and a per-world floor of "one creature of each mood that exists" (see F2).

**F2. The moods that history says are special have almost no creatures.** Point mood rows with a creature place inside their radius (+1 cell), 16 worlds: fae towns (N2) 6 of 154; fae foci rings 1 of 105, groves 2 of 52, springs 1 of 51; hallowed shrines 5 of 16, old temples 6 of 60, blessings 2 of 62; restless dead 0 of 14 (their own inhabitant, accepted), relic at rest (C6) 0 of 4 (and the evil-relic thrall exists in one world); dark sanctum (C3) 1 of 3. Only towers (48 of 93) and lost relics and lost holds are populated. So the "heart of an enchanted wood" is almost never a unicorn (see F1), the corrupted wood is empty of walking thorns and blight hounds, and hallowed ground is empty. The wild tree wardens mostly sit on the plain "old forest" rule (mood 0: seed 39 has 7 wardens, 2 on enchanted ground). Result: the moods are pretty on the map but are not places to find anything. Suggest a mood-anchored floor: every N1 wood with a grove gets its unicorn or warden at the grove, every blight with a core gets a blight hound or thorn, every hallowed temple of at least 300 years a warden, with the existing "gentle" count raised from 1.

**F3. Friendly creatures: exactly one per world.** The temper counts per world (hostile/wary/friendly) are 40/20/1, 27/17/1, 27/21/1, 18/15/1 and so on; friendly is 1 in 15 of the 16 worlds (the white stag) and 2 in seed 128 (stag plus the unicorn). Wary is 13 to 23. The design says some are glad finds; in practice a player finds one white stag per world and 2 or 3 selkies. `floor_gentle = 1` is met by the stag, which masks that gentle kinds are rare. Raise `floor_gentle` to 3 and let tree warden and selkie count as gentle only if friendly, or make the unicorn and tree warden "friendly" at enchanted foci.

**F4. Blights and the blight core are seen in 1 world of 16.** `blight_cores` is 0/0 in 15 worlds and 1 in seed 58 (the cores/`4053` pair). Corrupted moods in total (by_mood first number): 0 in six worlds (17, 41, 64, 90, 115, 199), 1 to 4 in seven, 7 and 8 in seeds 77 and 58. Seed 58 is therefore the only world where the dead core and its ring can be shown; the other 15 worlds have no waste at all (this follows the history, which blights rarely, and is not a fault of the stage, but it means the signature picture of the request will mostly not be there). Moods that are there are weak: seed 39's corrupted rows are four, one with a hound, nothing visible at map scale.

**F5. Creature glyphs cannot be told from other markers and from each other.** In `crop-w39-north.png` against `crop-w39-north-nocreat.png` the creature overlay adds one red-black checked diamond (at about (275,165)): the same red checker that the burial and battlefield sites already use around the town below it, and a gentle creature would not be told from a hostile one. At full-map scale (`w39.map.png`, `w58.map.png`) the creature glyphs are invisible among the markers; mood hatching is also nearly invisible at 1 pixel per cell (seed 39 with and without moods differ only by faint teal lines). Suggest a glyph per temper (green friendly, grey wary, red hostile) and a larger plate when the group is 5 or more; and for moods a stronger tint at scale 1.

**F6. Text defects in the why line (`creature_why_text`, `src/inspect/creature_index.cpp:325`).**
- A single creature prints the capitalised kind name, a group the lower-case plural: `1 Forsaken warden (wary), ...`, `1 Griffin (wary), ...` but `3 griffins (wary), ...`; the capital after a count is wrong, as the brief feared. Use the lower-case singular (add a `singular` or lower-case the first letter after a count).
- The line never says why: it gives a site tag and a biome (`in the wild: temperate forest`), not the `noun` ("a unicorn of the enchanted wood") that the roster wrote for that. The kind's `noun`/why column is stored and not used in the text, so `at the barrow s123` is all a reader gets. Append or replace with the noun.
- `drawn to a123` (artifact reference with no space: `a` is the artifact tag but reads as the article); `in the wild` is used for tree wardens that stand on an old forest, with no word "enchanted" or "old".
- Plurals: `animated armours`, `misbegotten` (same plural, OK), `drowned dead`: only "animated armours" reads oddly (`suits of animated armour`).
- Repeated lines: stable (no duplicates at a site in seeds 39 and 90).

**F7. Several creatures stand on top of each other at the same crag.** Seed 39: griffin (3) at (494,492) lair and a roc at (500,499) 7 cells apart, plus a griffin at (445,502): reads as a crag with eyries, good; but great bats 16 at (661,318) and 13 in the wild at (661,409), 12 at (378,580): bat colonies of 12 to 16 are larger than the "8 to 30" worlds in a lair and look more like swarms than place dwellers. Minor.

**F8. Enchanted woods begin very late.** Fae wood rows begin in years 4584 to 5517 of 6000 (seeds 17, 39, 58); fae towns' enchantment at 4805 and 5422. The enchantment is true to the rule (400 years of faerie hold plus the awakening schedule) but means an enchanted wood has at most 1,400 years, and the oldest elven or faerie woods are never "ancient". Seed 17 has nine fae woods and no unicorn. Note only.

## 4. Patterns across seeds
- Kinds placed: 14 to 20 per world (median 16); worlds with the kind: stag, tree warden, water horse, great bat, ghoul, barrow wight, drowned dead 16 of 16; crow and selkie 15; wisp and griffin 14; roc, basilisk, bound elemental 11; armour 10; misbegotten and lake serpent 9; hag and gargoyle 8; deep crawler 7; forsaken warden, hydra 3; blight hound, thorn 2; relic thrall, unicorn 1; shade 0.
- Places per world 34 to 65 (median 46); roles: 5 to 14 tenants, 0 to 3 successors, 4 to 27 haunts, 11 to 27 wild, 1 to 9 crossings.
- Dungeons occupied 10 to 20 of 16 to 35 (about 55%); lairs empty 1 to 6 (of 2 to 15), mines empty 1 to 3 (of 1 to 5).
- Land moods: 25 to 85 rows per world; corrupted 0 to 8, enchanted 15 to 72, hallowed 5 to 14.

## 5. Suggestions
1. Rebalance the roster by data: cap barrow wights and ghouls per world, widen the rules of unicorn, walking thorn, blight hound and shade (shade needs a sanctum with an evil camp and a corrupted ruin, which almost never occurs).
2. Add a mood floor: a creature (preferably the kind named for it) at the core of each blight, at each fae grove with a long-lived wood, at each old hallowed temple.
3. Raise `floor_gentle` and reduce the white stag's role as the only friend.
4. Glyphs by temper and a stronger mood tint; make the CLI print `creature_why_text` for a place (it cannot be read otherwise, which this review had to reconstruct).
5. Fix the capitalisation and make the why line carry the noun.

## 6. Best examples for Paul
1. The blight of seed 58: `~/.cache/the-unmapped/out/p6-08a/critic/crop-w58-blight.png` (with the overlay) and `crop-w58-blight-bare.png` (without); full map `w58.map.png`.
2. The faerie wood of seed 39 east: `crop-w39-east.png` (teal hatched wood, purple faerie towns, veil ring, foci).
3. The fae wood round a lake in seed 58: `crop-w58-fae-wood.png`.
4. As a counter-example of the glyph problem: `crop-w39-north.png` against `crop-w39-north-nocreat.png`.

## Second read (r2)

Date 2026-12-21, generator at spec r2. Worlds: seeds 0 to 7, 100 to 107, and the poorest 25 and 121 at 1024, under `~/.cache/the-unmapped/out/p6-08a/critic-r2/` (`w<seed>.db`, `.creat.txt` = `report --creatures`, `.report.txt`, `.hist.txt`; maps `w0`, `w3`, `w25`, `w102`, `w105`, `w121` `.map.png`; scale-4 `w0.s4.png` and crops `g-*.png`). The creatures report now prints one line per place with its why. The CLI prints no hook text, so T26 is judged from the `quest_hook` rows and the spec's template.

### Verdict
Good to merge. Every one of F1 to F8 is answered or reduced to a note; the new findings below are small and none needs a rule change before merge.

### Status of F1 to F8
- F1 (rare kinds absent): fixed. Over 18 worlds: unicorn 7, firebird 8, nymph 12 (plus walking thorn, shade 23, blight hound 19, hydra 5). Barrow wight and ghoul are no longer 29%: ghouls 84 and wights 85 of about 1,000 places, behind great bats 98 and carrion crows 100 (see G2).
- F2 (moods without creatures): fixed for hearts. Every enchanted grove, ring or spring that holds a friendly creature names it; hallowed shrines hold firebirds; corrupted sanctums and cursed relics hold shades and hounds.
- F3 (one friendly per world): fixed, deliberately: exactly 2 in all 18 worlds (`by_temper` last field), rare, as Paul decided.
- F4 (corrupted ground missing): fixed. `by_mood` first field is 3 to 45 (median 13); 18 of 18 worlds have more corrupted rows than friendly creatures (poorest: seed 121, 3; seed 25, 4). Corrupt floor needed in 1 world (seed 121).
- F5 (glyphs): fixed. In `g-stag-w0.png` the friendly glyph is a bright green diamond with a white rim, readable on forest and clearly unlike the orange wary triangle; hostile marks are dark crosses. At full-map scale (`w0.map.png`) the green diamonds are small but findable, the orange triangles are plentiful.
- F6 (why text): fixed. Lines now read `A firebird of the hallowed ground (friendly), on hallowed ground of the sacred shrine in Central Moor.` and `6 blight hounds (hostile), in the den in Brinemouth Forest, on corrupted ground (cursed relic), after a host of the restless dead.` Singular and plural are cased right and the noun is used; no "the the" and no doubled spaces in 18 files.
- F7 (stacked crags): not looked at again; minor, unchanged in kind.
- F8 (late woods): note only, unchanged; friendly creatures live in woods of year 4100 to 5500.

### (a) Corrupted ground
Seed 0 has 8 corrupted rows, from sources 21 and 23, all radius 3 to 5 cells, dated 2071 to 5870 and each citing an event. The creatures on them carry the cause in brackets (`blight`, `overrun`, `profane shrine`, `cursed relic`, `dark sanctum`, `horror's land`): every one of the 23 corrupted lines I grepped names a cause. Where it lies makes sense (fallen fortresses after an overrun, shrines, wilds on a blight).

### (b) Friendly creatures and T26
Rare and reasoned: unicorn at a fae grove, white stag at a fae ring, nymph at a fae spring, firebird at a hallowed shrine. T26 has exactly 2 hooks in 18 of 18 worlds, one per friendly place, giver the nearest standing town (20 to 48 cells away in seeds 0, 25, 121), reason from the creature's kind, year taken from the place's event. The structure is what a player needs (who, what, where, why), but I could not read the sentence: it is runtime or viewer text.

### (c) Variety
Friendly kinds over 36 creatures: nymph 12, firebird 8, stag 9, unicorn 7, no kind dominates. Hostile and wary rosters still lean on bats and crows (about 20% of all places), see G2.

### (d) Poorest worlds
Seed 25: 28 places, 13 wary, 4 corrupted rows, 2 friendly, 62 enchanted rows. Seed 121: 25 places, 3 corrupted rows. Neither is boring: the stag and nymph stand in the same fae wood, there are corrupted shades, and T26 gives two reasons to travel. They are still thin against 50 to 75 in the average world.

### New findings
- **G1. The two friendly creatures often share one wood.** Seeds 25, 105 and 121 put both in the same region (e.g. stag and nymph in The Torn Forest, 18 cells apart; one giver town for both in seed 121). Two hooks then send a player to one place. Suggest a minimum gap (`kind_gap_cells` 24 exists; apply it, or prefer different regions) when choosing the second.
- **G2. Great bats and carrion crows are 20% of all places** (98 and 100 of about 1,000), as the old barrow wights were. Suggest a `world_max` of about 8 each.
- **G3. A shade "of the dark sanctum" stands in fallen fortresses** (`on corrupted ground (overrun)`); noun and place disagree. The noun should follow the mood source or change to "of the dead".
- **G4. Corrupted rows are tiny** (radius 3 to 5 cells in seed 0, small pink squares in `g-corrupt-w0.png`); the ground is real but barely visible at map scale. Not blocking.
- **G5. Four friendly kinds only**, so seeds 0 and 100 to 107 repeat nymph/stag/firebird pairs; acceptable for now (Paul accepted the four reasons).

### Images for Paul
1. `/home/pgratz/.cache/the-unmapped/out/p6-08a/critic-r2/g-stag-w0.png` (friendly glyph in a fae wood)
2. `/home/pgratz/.cache/the-unmapped/out/p6-08a/critic-r2/g-corrupt-w0.png` (corrupted ground, hostile crosses)
3. `/home/pgratz/.cache/the-unmapped/out/p6-08a/critic-r2/w0.map.png` (whole-map read)
