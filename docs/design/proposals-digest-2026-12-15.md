# Addendum to the digest of 2026-12-13, for the design conversation

Prepared 2026-12-15 by the build's lead. It covers the entries of `docs/design/proposals.md` filed after `proposals-digest-2026-12-13.md`: P6-04 sites and dungeon records, P6-05 land marks and P6-04a dungeon prizes, each with Paul's answers. Read against `design.md` at working doc revision 286.

Tags as in the last digest: NEW (the doc is silent: add), CHANGES (the doc says otherwise: replace), "Lead reading" (the lead ruled; Paul has not confirmed it by name), "(borderline)" (may be too detailed).

## Part A: changes for the design doc

### 5. History simulation, "From history to play"

**A5.1 CHANGES: points of interest.** The doc says: "A sacked town becomes a ruin; a battle leaves a battlefield and barrows; a dead ruler gets a tomb; a monster's lair persists until someone in history kills it." Replace with:
> A sacked town becomes a ruin. Every battle leaves a battlefield, and one in which many died or a named figure fell also leaves barrows. Dead rulers and casters get tombs, and the tombs of one town share a burial ground. Anyone else gets a grave of their own only when buried with an artifact. A monster's lair persists until someone in history kills it.

- Decided by: Paul, 2026-12-14 (Q-P6-04-1 to 7).

**A5.2 CHANGES: dungeons.** The doc says: "Each dungeon has an origin type from its history (tomb, mine, fallen fortress, cult sanctum, lair), which selects its layout rules and inhabitants." Replace with:
> Each dungeon has an origin type from its history (tomb or barrow, mine, fallen fortress or town, fallen temple, cult sanctum, lair, den), which selects its layout rules and inhabitants. A tomb or barrow is a dungeon only when something is inside. Ruined villages and hamlets have no interior unless a monster laired there.

- Decided by: Paul, 2026-12-14 (Q-P6-04-4, Q-P6-04-7, Q-P6-04a-4).

**A5.3 NEW: the restless dead.**
> The dead walk in three kinds of place: the tomb of a ruler, general or hero who was corrupted and never cast the relic out; the resting place of someone buried with an evil relic; and the barrow of a battle in which a Butcher gave no quarter.

- Decided by: Paul, 2026-12-14 (Q-P6-04-6).

**A5.4 NEW: what a dungeon holds.**
> A dungeon's prize is an artifact, a book, a monster's hoard, a lesser magic item, or a cache of coin, jewels, arms or ore. A lesser magic item is stored as a record of its kind, its quality, whose it was and the event it comes from; its name and powers come at runtime. Lesser items and caches lie only in places no living realm holds. A dungeon may also be empty: an empty ruined town is a fair dungeon.

- Decided by: Paul, 2026-12-14 (Q-P6-04-8, Q-P6-04a-2, Q-P6-04a-3). The last sentence is a lead reading.

**A5.5 NEW: lost relics draw monsters.**
> A relic lost or cast out at the end of history does not lie unguarded. The nearest living monster with a lair in its region or a neighbouring one, within about 3 km, carries it off to its hoard. Otherwise a den stands where it lies: the dead for an evil relic, else the region's dangerous beasts or monsters of a kind that has laired there.

- Decided by: Paul, 2026-12-14 and 2026-12-15 (Q-P6-04a-1, Q-P6-04a-5).

**A5.6 NEW: no boring worlds.** Beside the paragraph on rare happenings:
> No world is boring. A share of worlds is not enough as a target: every stage that adds content by chance also states and measures a floor for its poorest world, and guarantees something where chance alone would leave a world with none of it.

- Decided by: Paul, 2026-12-15 ("we should also ensure no boring worlds where none of these things happen"). The wording as a rule for every stage is a lead reading.

**A5.7 NEW: placed chronicles.** Beside the line on lore ("Books, inscriptions and dialogue are rendered from event records"):
> Some great chronicles are placed by the generator, as spellbooks are: a realm's annals in its capital or surviving in its ruins, an order's roll of battles at its seat. They can be sought for the history they tell, and a quest hook may point at one.

- Decided by: Paul, 2026-12-15, for stage P6-07. The two examples are the lead's.

**A5.8 NEW: ordinary books.**
> Besides spellbooks and placed chronicles, the world is scattered with generated books for the player to find: lore books told from the event records, and tales, songs, craft manuals, letters and diaries. Some are wrong or biased about history.

- Decided by: Paul, 2026-12-15. Runtime or enrichment work after P6 (lead reading). Paul confirmed the kinds ("exactly what I had in mind (tales, etc)"); that some are wrong or biased is the lead's suggestion in the same list.

### 6. World database

**A6.1 NEW (borderline): derived sites.**
> Sites derived from the event log live in a table of their own beside history's, so that history stays unchanged; the two share one id space and are read as a single list. The `site` row above describes that list.

- Lead reading (L-S1).

### 7. Runtime world realization, "Land marked by history"

**A7.1 NEW: marks stay, and what makes them.**
> A mark is never removed; the game softens it with age. Every raid that killed leaves its own mark, so each stays traceable. Corrupted woods come from blights, regions named for a horror, dark sanctums, holds lost to a horror and evil relics lost in the wild. Captures and sieges leave no mark.

- Decided by: Paul, 2026-12-14 (Q-P6-05-1 to 4).

**A7.2 NEW (borderline): the size of a mark.**
> A mark's size follows its event: battlefields, plague pits, famine and raids by their dead, a blight by its strength, a refuge by how long it stood.

- Decided by: Paul, 2026-12-15. Raids by their dead and refuges by age are decided but not built yet.

### 13. World generator prototype

**A13.1 NEW (borderline): the world viewer by zoom.**
> In the world viewer, crowded markers show as one group with a count when zoomed out and separate when zoomed in, and lines keep a constant width on screen.

- Decided by: Paul, 2026-12-14.

## Part B: open, nothing to apply yet

- **Thin dungeon worlds** (Q-P6-04a-7): 93 of 200 worlds hold three or fewer artifacts and lesser items in their dungeons, and the undead hold 74 of 109 dens. Paul, 2026-12-15: wait until the quest hooks are in place; this is the item that concerns Paul most.
