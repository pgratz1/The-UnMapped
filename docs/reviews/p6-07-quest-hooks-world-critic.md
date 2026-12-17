# P6-06 and P6-07 world critic (generator 0.51.0)

Sample: shipped seeds 0 to 19 and 25 and 28 at 1024 (527 hooks), plus turbulent-7 and monsters-high-7 for dungeon counts. All 22 worlds I read have at least 10 hooks, 5 templates and no floor row. Hooks cited as `<seed>#<hook id>`.

## Verdict

The hooks are sound and honest: no dead givers, no ruined-town givers, 12 of 527 on fallback, no contradictory states. But the stage turns a thin dungeon layer into rumours. About a quarter of all hooks (129) are `prize_talk`, and 127 of those send the player to an empty dungeon holding coin or a trinket. Half the worlds hold two or fewer relics or lesser items, and the poorest (seed 25) has one hook worth walking to. The project owner's concern is justified. The change to make first is below, under F2.

## Findings

**F1. A realm asks for the relic it threw away because it was evil.** `relic_lost` is given by `a.civ`. In 7 of the 13 `relic_lost` hooks the relic was cast out, and all 7 are evil relics, so the realm that saw through the dark blade asks the player to recover it. Examples: 10#1 (Black Sword of Zirk, Skrugreegg Mob, year 4920), 10#2 (Hauberk of Iegles, Court of Innelaeth, den 335), 18#2 (Lin, Circle of Isk), 5#3 (Silver Shield of Glecann, Realm of Saethoth). The player reads "recover" for a relic the giver wants gone. Make the cast-out case a different giver (the nearest town or the god's cult) or a different form (destroy, not recover).

**F2. The poorest worlds have almost nothing to find.** Counting relics and lesser items (prize kinds 1 and 3), a world has median 2 to 3 of them; 11 of 22 have 2 or fewer (seeds 0, 1, 2, 3, 9, 13, 14, 15, 17, 25, 28). Adding books in dungeons and chronicles gives F median 6.5, minimum 2 (seed 25), 5 in seed 28 and in seed 0.
- Seed 25: 9 dungeons. Five prizes, and only one is a lesser item (27 coin-worth); four are caches, laid in empty former lairs (Den of Snogg-Nux, Nog's Hollow, Den of Skrokgrazz). The only things with a story are the sealed horror at Drurkhu (25#1) and one book in a tomb (25#7). Three of the 10 hooks are the same dead road (F5).
- Seed 28: no relic, cult or chronicle hook at all. Of 14 hooks, 6 are prize talk, 3 are books and 3 are roads from one town (Mandron Hold, 28#3 to 28#5).
- Across the 22 worlds, 563 of 690 dungeons (82%) have no inhabitant. 127 of the 129 `prize_talk` hooks point at an empty dungeon. By prize kind, 52% are caches (23 of 67 worth 60 or less), 34% lesser items, 13% hoards and 1 a relic.

**Single change I would make first:** raise the P6-04a floor from "one artifact or lesser item" to four relics or lesser items per world (kinds 1 and 3 only; books and caches do not count). Lay the extras in dungeons that a hook already points at, and give each an inhabitant when the dungeon is empty. Count the floor against the hooked set, not the whole dungeon list. That also fixes F3.

**F3. The dead are not too many by count, but they hold the best things.** Undead are 7.7% of all dungeons (53 of 690), yet 42% of inhabited ones (53 of 127) and 43% of inhabited hooked ones (51 of 118).
- The rest are spread: kind 4 troll 16, 5 undead 23, 1 dragon 10, and so on; only 3 dungeons have beasts.
- Relic holders: of 10 `relic_hoarded`, 4 are held by undead and 5 by deep horrors (kinds 7 and 9, 4,000 power and up), 1 by a giant and none by a dragon. Of 6 `relic_lost` carried off by a monster, 4 are undead.
- The idea to give dens of non-evil relics to beasts is already the rule (evil relic, restless dead; otherwise beasts). It touches almost nothing: there are 7 dens in 24 worlds, 6 evil ones with undead and 1 with beasts. The undead come from lairs, barrows and tombs, not dens. So lay the new findables in fortresses and lairs and guard them with beasts, as in F2.

**F4. `lair_near_town` is mostly a quiet lair.** Only 11 of 68 cite a raid; 57 say "a lair is 30 to 100 cells away" and nothing else (18#7: Faefielo's Deep, lair from year 300, `raid=0`). 23 of 68 (34%) are undead barrows. Require a raid, a death or a lost hero, or make the lair-only form rank last.

**F5. `road_given_up` is dull and crowds poor worlds.** 63 hooks (12%); 40 end at a town that is itself a ruin, so the road is just a corpse of the town. 25#4, 25#5 and 25#6 are three hooks from one event (the fall of Ashaevo Glade, year 5902), each from a different neighbour town. Only 10 of 63 have a bridge. Keep it only where bridges are at least 1, and at most one per ruin.

**F6. One cult can eat a world's hooks.** Seed 12: 7 of 31 hooks are the Starward Circle of Eloglies (three `hidden_cult_town`, 12#3 to #5, and four `cult_exiles`, 12#6 to #9), a good-camp lore cult. Seed 19 has three for the Children of Nocesi. Cap the hooks of one faction at two.

**F7. Stale rumours.** `prize_talk` takes the prize's source year: 49 of 129 are more than 1,500 years old and the year is not the cause of anything today (0#14 to #16 are years 2071 to 2451). `book_sought` has median age 1,349 years, 30 of 73 over 1,500; the cap of 4 (hit in 7 of 22 worlds) keeps the newest and drops the oldest books, the best lore. Keep the oldest first for books, and for talk use a recent event of the dungeon.

**F8. Small oddities.** In 9 of 51 `claim_unpressed` hooks the two realms trade at the end (24 are at peace), so the giver asks for action against a partner. `vassal_grievance` is "tribute" in 14 of 15 hooks: a routine payment is not a grievance. 5#21 to #23 (`chronicle_sought`) are all on fallback.

**F9. History offers quests that no template takes.** Buried relics (36 in 22 worlds) and enshrined ones (35) have no hook except one dark blade (`dark_blade_rest`, 5#4); 71 of 384 final holdings, 3.2 a world. Blight marks (land mark kind 8, 34) and plague or famine marks (260) have no "cleanse the wood" template. No `forsworn_hero` hook appears in 22 worlds. A relic in a monster's hoard and a hero lost there should be one story, not two hooks.

## Books and chronicles

- Books: median 9 a world (2 in seed 6, 17 in seeds 7 and 10), about 2 copies each (419 copies). By place: 165 left in ruined towers or libraries (39%), 84 entombed with the author (20%), 52 in lore temples, 41 in guild houses, 23 in sanctums, 9 plundered, 1 remnant. That is where a reader looks. Books in dungeons: 1 to 8 a world, median 4.
- Chronicles: 220 annals kept at standing capitals (about 10 a world), 7 left in ruins (0.3 a world), 51 rolls, 1 plundered. Only 3 of 24 worlds (seeds 5 and 12, monsters-high-7) have a chronicle inside a dungeon, against the 25% target. A ruin that holds a realm's annals is the most atmospheric find, and it is almost never a dungeon. `chronicle_sought` is 9 hooks in 22 worlds, 6 on fallback givers.

## What works

- Clusters tell one story: 19#1, #2 and #10 (Khunbroli's Delving: two stolen relics and the lair); 10#1 and #7 (Larvi's lair holds the cast-out sword); 7#12 and #5 (Dribgreegg's Waste took a hero and threatens Sligrurk).
- Fresh tensions: `claim_unpressed` median age 41 years, `vassal_grievance` 37, `heir_in_exile` 26.
- `sealed_horror` (25#1, 7#1, 7#2, 18#6) is the best hook in the set: a named horror, a lost hold, a sealed gate.
- `dark_deed_wrong` (10#5, 10#6): the same Rune-Axe corrupts one realm twice and goblins ask for justice.
- Floor not needed in any sampled world; no stub rows; variety 5 to 14 templates.

## Suggestions (rules and parameters)

1. Floor: four kind 1 or 3 prizes per world, laid in hooked dungeons, guarded by beasts where empty (F2, F3).
2. T1: no `recover` hook for a cast-out evil relic (F1).
3. T21: require a bridge, one per ruin; T16: require a raid or death; per-faction cap of 2 on T8 and T10 (F4 to F6).
4. T25: use the newest event of the dungeon, not the prize's year; T23 ranks oldest first (F7).
5. New templates: buried or enshrined relic, blight wood (F9).
