# Digest of `proposals.md` for the design conversation

**Applied.** The design conversation merged this digest into `design.md` on 2026-12-01 (commit 7ef66c9; `proposals.md`, "The digest of 2026-12-01 applied to the design doc"). It is kept as a record; later proposals are not in it. Still open in the design doc: the WOODLAND author's confirmation, the headset figures, where large art files live, recorded rulers per realm.

Prepared 2026-12-01 from `docs/design/proposals.md` (188 entries plus the entry template, 2026-11-15 to 2026-12-01), read against `docs/design/design.md` as exported on 2026-12-01 and checked against `docs/questions-for-paul.md`.

## How to use this digest

1. Part A lists what the design doc should say, section by section in the design doc's own order. Each item has text ready to paste, who decided it, and the proposals entries it comes from.
2. Each item is tagged NEW (the design doc is silent), CHANGES (the design doc says otherwise; its sentence is quoted) or ALREADY IN (nothing to do; listed compactly at the end of each section).
3. Items marked "lead reading" were decided by the lead session and are still yours to confirm; "(borderline)" means it may be too detailed for the design doc.
4. Part B lists questions nobody has answered yet; Part C lists places where the design doc and the build differ and nobody has ruled.
5. Part D says what was left out on purpose (tuning values, spec readings, audits, tests), with counts, so nothing is dropped silently. References in brackets (such as Q-P5-11-3) are question ids in `questions-for-paul.md`.

---

## Part A: changes for the design doc

### 1. Overview and pillars

**A1.1 NEW: the art licence policy.**
> **Licences for art.** Every asset the project takes in is CC0, CC BY or CC BY-SA, recorded one by one with its source, author and licence beside the files, and credited in a generated credits file. Nothing non-commercial, no-derivatives, AI-generated, or derived from a commercial game's assets is used, and no texture whose author cannot grant the rights.

- Decided by: Paul, 2026-11-29 (Q-V3D-09, licence policy), after the 3D track's review of open art sources; CC0 first (Poly Haven, then ambientCG) decided 2026-11-28 (Q-V3D-07).
- From: "3D terrain track: Paul's review of 2026-11-28 (small-scale ruggedness, real textures, towns, the VR target)"; "3D terrain: V3D-08 real models, what CC0 sources cannot give". The question of when sourced art replaces generated art is in Part C (C2).

ALREADY IN: MIT licence and public repository (section 10); the five pillars.

### 2. Scope

**A2.1 CHANGES: religions, temples and artifact lineages in the scope table (lead reading).**
The table's Deferred column reads: "Mortal religions and temples, trade economy, dynasties in depth, artifacts with lineages, history mode". History now records cults with their shrines, temples and sanctums, and artifacts with their full chain of holders; section 9 already makes faiths joinable. Proposed Deferred text:
> Religion in play beyond the faiths and their quest lines; trade as an economy of goods and prices; family trees of dynasties; artifact lineages acted on in play (inheritance, an artifact's past taking effect in the player's hands); history mode.

And for the History cell of the first playable version, add:
> ... and alliances, trade, figures, monsters, the gods' acts and cults, the mountain depths and artifacts with their chain of holders.

- Why/decided by: lead reading of 2026-11-27 and 2026-11-28, awaiting Paul (the section 9 text of 2026-12-01 already goes further).
- From: "History: P5-08 pantheon, interventions and cults (readings, 2026-11-27)"; "History: P5-11 artifacts (readings)"; "The pantheon, its acts and cults: Paul's answers to Q-P5-08-1 to 5".

ALREADY IN: one continent, nine natural biomes plus blighted waste, 6,000-year default.

### 4. World generation: geography

Nothing needs changing. Every geography and P0 entry has been merged.

ALREADY IN:
- Map size means more land; latitude is symbolic; per-world temperature and wind.
- Dramatic ranges kept; history opens the mountains; natural passes with a 500 m cap, about two in five walkable.
- Every world has real uplands; large maps may be unusual.
- One terrain; rivers as rasters; slope is reported, not required.
- Nine natural biomes with size-scaled thresholds; heath stripe and fens accepted.
- Forage as a fifth score; absolute scores; habitability weights 70/15/10/5.
- Regions of about 2 km² (13, 50, 200 per map); how borders are found; upland regions; islets.
- Names without numerals; one plain compass name per kind of land.
- The P0 choices: fixed point, xoshiro256**, SplitMix64 streams, `VACUUM INTO`, the `typeof` check, the manual generator version and seed-phrase scrubbing.

### 5. History simulation

**A5.1 CHANGES: ruins no longer fade.**
Section 5 contradicts itself. Under Deep time it says "Populations drift toward what the land supports, ruling lines turn over as a count of generations, ruins decay, and long-lived figures and monsters simply persist." Under Calendar and phases it says "Quiet steps bring growth, foundings and the fading of ruins." But "Every ruin stays" (first P5 stages) says the opposite. Proposed:
> ... ruling lines turn over as a count of generations, and long-lived figures and monsters simply persist. Ruins do not fade: every ruin, sacked ones included, stands to the present day.
> Quiet steps bring growth and foundings.

- Decided by: Paul, 2026-11-24 ("I'd like these ruins to stay through till the end of simulation"; sacked ruins too, Q-RUINS-1).
- From: "Paul's answers of 2026-11-24 to the open questions"; "History: figures, P5-06 (readings and scope)" (r3 riders).

**A5.2 CHANGES: the gods do not act in the present day.**
Under "How the gods act", the line "Present day. The gods are part of what NPCs know and argue about. Whether gods act during play is an open question." is stale: sections 9 and 12 already decide it. Proposed:
> **Present day.** The gods are part of what NPCs know and argue about. They do not act in the present day; a faith gives its members divine magic (section 9).

- Decided by: Paul (section 12, "Gods during play", already decided). The design doc contradicts itself; no proposals entry.

**A5.3 NEW: the pantheon.**
> **The pantheon.** Besides the six creator gods, every world has nine more, three per camp, each with a domain, a title and a name drawn per world. The good gods are of harvest, oaths and lore; the neutral gods of craft, the wild and war; the evil gods of war, death and ruin. Every creator god exists in every world under the same name, even when its race is absent.

- Decided by: Paul, 2026-11-27 (Q-P5-08-1).
- From: "The pantheon, its acts and cults: Paul's answers to Q-P5-08-1 to 5 (2026-11-27)"; "Schema 14: the pantheon and cults (P5-08)".

**A5.4 NEW: why and how often the gods act.**
> **Why gods act.** Each god keeps a regard for each realm, built from the deeds its domain cares about, and never favours a realm of the opposed camp. When the regard is strong the god acts, and the act cites the deeds that moved it. A god acts about 10 to 25 times in a default world. "Meddling" gives about two and a half times as many acts, and "distant" under a third. A god whose regard is strong in a quiet age can start a flare-up; like a monster's waking, such a flare-up forces no war.

- Decided by: Paul, 2026-11-27, for the rate (Q-P5-08-2). The regard and the god's flare-up are lead readings approved with the spec, awaiting Paul.
- From: "History: P5-08 pantheon, interventions and cults (readings, 2026-11-27)"; "P5-08 spec r1: lead rulings on its questions L-1 to L-12".

**A5.5 NEW: what each kind of act does (lead reading).**
> **The five acts.** A blessing brings plenty or valour for some decades, and a curse pestilence, withering or defeat; a battle fought while either is in force cites it. A god raises a champion only for a realm with an open war or a monster to hunt. The champion serves as the realm's hero and general, and takes command of the war at once if the realm has no general. A sent monster is a wild or undead kind with a lair near the realm. A marked site is a shrine: sacred ground makes a settlement thrive and draws a cult's seat, and settlers shun profane ground for centuries.

- Why/decided by: lead readings and rulings of 2026-11-27 and 2026-11-28 (the champion rule was made so that champions actually fight), awaiting Paul.
- From: "History: P5-08 pantheon, interventions and cults (readings)"; "P5-08 as calibrated: lead rulings on champions and on the misses"; "P5-11 spec r1: lead rulings on its questions L-1 to L-11".

**A5.6 NEW: cults in history.**
> **Cults.** A god's following begins as a cult, founded by a prophet or a recorded figure, with its seat at a shrine or temple. A realm may take a cult as its faith; cults spread from realm to realm, and rulers put down the ones they will not have. A people rarely takes up a god of the opposed camp (about a tenth as often as one of its own camp), and those are the cults usually put down. A cult put down in its last realm may hide at a sanctum in the wild. There it lasts to the present day and does not re-emerge in history, so the player can find it. A suppressed cult does not return to the realm that put it down for 1,500 years.

- Decided by: Paul, 2026-11-27 (Q-P5-08-3 and -4); the 1,500-year bar is a lead ruling (2026-11-28).
- From: "The pantheon, its acts and cults: Paul's answers"; "P5-08 as validated: lead rulings"; "P5-11 spec r1: lead rulings L-1 to L-11".

**A5.7 NEW: cults should be seen to spread.**
> Cults spreading between realms is a visible part of a world's religious history: a suppression happens in more than half of default worlds. The history report groups spread lines to keep summaries short; it does not hold the spread rate down for that.

- Decided by: Paul, 2026-12-01 (Q-P5-11b-6: "cults spreading is interesting so allowing that is good"); the lead retunes to 55 to 60 worlds in 100 in the factions stage.
- From: "Cult spread: Paul's answer to Q-P5-11b-6 (2026-12-01)".

**A5.8 NEW: figures as built.**
> **Figures.** Every realm has a counted line of reigns, and a ruler is recorded by a deed (section 9). The other recorded figures are these:
> - generals, named when their realm declares war, who lead its battles with a skill that weighs in the outcome and may fall;
> - heroes, who rise after monster raids and hunt monsters, slaying or slain;
> - casters, who raise towers and write named books;
> - smiths, who forge artifacts;
> - champions and prophets, from the gods.
>
> Each ruler has a temper drawn from its race's leanings (warlike, peaceable, grasping, just and so on), which weighs in its realm's quarrels and its handling of spoils. A disputed succession may split a realm or send a claimant into exile with a friendly realm. Births are never events, and the generator records no families.

- Decided by: Paul, 2026-11-24 (figures scope and recommendations).
- From: "History: figures, P5-06 (readings and scope)"; "Schema 12: figures and books (P5-06)"; "The design doc of 2026-11-25 read against the build (lead)".

**A5.9 NEW: regnal numbers and epithets.**
> Human and dwarven rulers sometimes take the name of an earlier recorded ruler of their line and bear a number ("Balin II"); the other peoples do not. Figures earn epithets by their deeds. An ordinary epithet is held by at most two figures in a world; a substantial deed earns its epithet however many already bear it.

- Decided by: Paul, 2026-11-24 (his two changes to the figures recommendations).
- From: "History: figures, P5-06 (readings and scope)".

**A5.10 CHANGES: magic in history.**
"Magic in history" says casters "found towers and libraries, invent named spells, write the spellbooks the player later finds". Proposed:
> **Magic in history.** Some figures are casters. They raise towers, either a library beside a city or a wild tower on its own ground, write named books that phase P6 places as spellbooks, and sometimes cause disasters such as a blight. A tower whose line of casters lapses stands empty and may later be taken up again. The invention of named spells, and each race's leaning toward certain schools, wait until after phase P5.

- Decided by: Paul, 2026-11-24 (minimal casters; spell invention deferred). The tower lapse is a lead ruling of 2026-11-27.
- From: "History depth: the rest of P5 after Paul's scope decision"; "P5-08 spec r1: lead rulings L-1 to L-12".

**A5.11 CHANGES: relations now include alliances and trade.**
Under War: "Relations. Enmity, war and peace exist now. Alliances, vassalage, trade and wealth come with phase P5." Proposed:
> **Relations.** Enmity, war, peace, alliance and trade exist. Wealth is not kept as a number, since no rule needs one. Vassalage is deferred.

- Decided by: Paul, 2026-11-24 (no wealth number, vassalage later). Vassalage's place is open (Part B, B2).
- From: "History: alliances and trade, P5-04 (readings and scope)".

**A5.12 CHANGES: "Waiting for phase P5" and the twelve-stage plan are out of date.**
The list "Waiting for phase P5" and the numbered plan of twelve stages describe work that is done, moved or dropped. The tick loop's "build a road" also belongs to P6 now. Proposed replacement for both:
> **Phase P5 as built.** Phase P5 was built in this order:
> 1. the follow-ups from P3;
> 2. regions renamed by history;
> 3. beasts and monsters with the first sites;
> 4. race relations, mixed settlements and migrations;
> 5. alliances, trade, mines and arms;
> 6. figures with minimal casters;
> 7. the mountain depths;
> 8. the pantheon with cults;
> 9. artifacts, with corruption and casting out;
> 10. the dark deed.
>
> Small follow-up stages ran between them. Roads and improved passes moved to phase P6, together with contact by sea. Spell invention is deferred beyond P5. Factions and guilds are a stage of their own between P5 and P6. Event rules stay code, with their numbers in TOML.

- Decided by: Paul, 2026-11-24 (scope of the rest of P5, "except for mountain depths"), and the merges since.
- From: "History depth: the rest of P5 after Paul's scope decision"; "Paul's answers of 2026-11-24 to the open questions"; "A corrupted ruler's dark deed: a stage of its own after P5-11a".

**A5.13 NEW: the mountain depths as built.**
> **The deep.** A dwarven mine deepens through three levels, and each level makes its realm's forges stronger. At the deepest level the delvers may wake a horror; the shipped horrors are Ymrach, Ysgarth and Zhakul. The hold may seal the horror at its gate, and a seal holds to the end of history. Otherwise the horror takes the hold, leaving a ruin with its lair beneath, and may take further holds. Allies within reach may send aid to the gate; a realm that stays away earns no grudge. Goblins delve deep warrens under their large settlements and wake the same horrors, less often than dwarves. A lost hold is common, about one default world in five. A realm ended by the deep is a rare legend: at most 8% of dwarven realms (a ceiling, not a target), and at least once in 200 worlds.

- Decided by: Paul, 2026-11-26 (Q-P5-07-1 to -5: the rarity, the seal, the names "Love it", allies "might yes", goblins delve).
- From: "How often the deep takes a hold and a realm (Paul, 2026-11-26)"; "The deep: seals, the horrors, allies and other delvers"; "A realm's fall to the deep stays rare; 8% is a ceiling"; "P5-07 spec r2 and as calibrated: lead rulings L-8 to L-12".

**A5.14 NEW: artifacts as built** (extends "Magical artifacts, made in response to conflicts" under "Waiting for phase P5").
> **Artifacts.** A default world makes 8 to 20 artifacts, at most 40, in five classes (arms, armour, regalia, relics, staffs) and fifteen kinds. Each is made on an occasion of conflict in the wide sense: a war declared, a sack, a conquest, a disputed throne, a hunt, a town overrun, a horror woken, a champion raised, a cult founded or a tower raised. Its maker is one of these:
> - a named smith at a forge, most often a dwarven hold with a mine;
> - a ruler's commission;
> - a caster;
> - a god.
>
> Artifacts move with history's events between six states: kept by a realm; borne by a general, hero or champion; hoarded by a monster; lost; buried; or enshrined at a temple. History never destroys one. What is lost, buried or enshrined is never found again in history, so every artifact lies somewhere at the present day for the player. A realm whose regalia or relic another realm holds bears a grievance, and its wars against the holder cite the loss.

- Decided by: Paul, 2026-11-28 (Q-P5-11-1 to -7, as recommended apart from corruption).
- From: "Artifacts: Paul's answers to Q-P5-11-1 to 7"; "Artifacts: Paul's answers of 2026-11-28 in brief"; "History: P5-11 artifacts (readings)"; "Schema 15: artifacts (P5-11)".

**A5.15 NEW: evil artifacts corrupt.**
> **Corruption.** An artifact given by an evil god corrupts those who hold it:
> - A ruler whose realm keeps one, or whose faith is the cult at whose temple one is enshrined, may turn warlike or grasping and be called "the Dark".
> - A general who bears evil arms becomes "the Butcher". He sacks what he takes, and in a battle he wins he gives no quarter.
> - A hero becomes "the Forsworn", an outlaw who hunts no more.
>
> The god's own champion is immune, but those who take up the gift after him are not, so one blade can turn a line of generals. Evil gods give such gifts with their blessings, curses and marks, and to realms that take their cult as faith. Corruption is common: a corrupted general or hero appears in about half of default worlds.

- Decided by: Paul, 2026-11-28 (Q-P5-11-3, reversing the recommendation: "an evil relic corrupting a bearer would be great"; "make this more common"; on long lines of corrupted bearers, "Leave it, that makes a good story"). Exposure through an enshrined relic of the realm's faith is a lead ruling of which Paul was told; he may scale it back (Part B, B5). The Butcher's harsher battles are a lead ruling that Paul accepted on 2026-11-30 (Q-P5-11a-6).
- From: "Artifacts: corruption also takes a bearer"; "Artifacts: the dark gift and enshrined relics"; "Artifacts: corrupted bearers made common, and the cursed blade's line stays"; "P5-11a calibration: lead rulings L-11 to L-14".

**A5.16 NEW: casting out.**
> **Casting out.** A very wise or very strong figure may see a relic's corruption and cast it out: a ruler of steady temper or long reign, a general of great skill, or a hero who has slain a monster. About one corruption in four ends this way. The chance rises with each corruption by the same relic, so long lines of corrupted figures stay possible but rare. Elves cast a relic out more often than goblins, as a matter of character. The relic is then lost at a definite place in the realm's own region, which the world file records for the player to find. Those who resist are named "the Wise", "the Unbowed" or "the Steadfast".

- Decided by: Paul, 2026-11-29 (his rule in place of a cap; "about one in four", "Sounds good"; the epithets, "Great"; the cast-out relic "should be findable by the PC later") and 2026-11-30 (Q-P5-11a-5 and -7).
- From: "Artifacts follow-ups: Paul's answers to the world critic's five rules"; "Artifacts follow-ups: three more answers from Paul"; "P5-11a: Paul's answers on casting out, the gift wording and the epithets"; "Paul's answers to Q-P5-11a-5 to 8 and Q-P5-11b-1 to 5".

**A5.17 NEW: the dark deed.**
> **The dark deed.** Every corruption of a ruler brings a deed a reader can follow:
> - a war or claim on a neighbour;
> - a betrayed ally;
> - a people driven out, even one the realm does not hate;
> - the cult of a good or neutral god put down (never the realm's own faith);
> - its own general or hero exiled;
> - when none of these is possible, a cruelty within the realm, told in words only.
>
> A corrupted general or hero commits no further deed, since the corruption is itself the deed. Later wars, sacks and decisions over spoils cite the corruption that swayed them.

- Decided by: Paul, 2026-11-29 (a stage of its own) and 2026-11-30 (Q-P5-11b-1 to -5, all as recommended).
- From: "A corrupted ruler's dark deed: a stage of its own after P5-11a"; "History: P5-11b the dark deed (spec approved, readings L-B1 to L-B9)"; "Paul's answers to Q-P5-11a-5 to 8 and Q-P5-11b-1 to 5".

**A5.18 CHANGES: the lair bound is judged over two samples.**
"Living monsters are a highlight of play" says "... and a lair on a former settlement in at least 65." Proposed:
> ... and a lair on a former settlement in at least 65 on the average of two samples of 100 default worlds, neither sample below 60.

- Decided by: Paul, 2026-11-25 (Q-P5-06-1).
- From: "The bound on lairs in former settlements is an average of two samples (Paul, 2026-11-25)".

**A5.19 NEW: what history leaves for play** (add to "From history to play", under Quest hooks).
> History leaves ready hooks:
> - a relic lost or cast out at a known place;
> - a court under a corrupting relic;
> - a Forsworn hero alive in the wilds with a dark blade, and the graves and treasuries where such blades came to rest;
> - a horror sealed under a hold;
> - a hidden cult at its sanctum;
> - the wrongs of a dark deed: a people driven out, a cult put down, a general exiled;
> - a realm's regalia held by its enemy.
>
> Each has its places and years in the world file. The later lives of exiles and outlaws are written as quest hooks, not as history.

- Decided by: Paul, 2026-11-29 ("Forsworn as a quest hook is also great"; the cast-out artifact findable). The other hooks come from the spec writers' and the lead's "for the design conversation" notes.
- From: "Artifacts follow-ups: three more answers from Paul"; "P5-11 merged: lead rulings at the merge and the follow-ups left"; "History: P5-11b the dark deed"; "The deep: seals, the horrors, allies and other delvers".

ALREADY IN: ages, phases and flare-ups; calendar from year 0; phase lengths scale with the span; quiet stretches as one world line; creator gods; territory by whole regions; reach and secession; density and prowess per race; limited wars for a claimed region; a fresh claim at each re-aimed declaration; the loser's cost; revenge; shelter; flight in place of extinction; hidden faeries; the orcs' quarrel, numbers and gamble; orcs fighting goblins; runaway measured per race; events as facts; names rules and filter; regions renamed by history (about one in twelve); dwarves as forgers; sites beginning in P5; the gods coming late; mixed peoples; state by year; no sub-peoples in P5; settings taking effect; the divine script refused; budget and exit check; guilds founded in history; abandoned places and how settlements ended; monsters prefer easy targets; an undead host may overrun once; monster flare-ups force no war; race relations, meeting by word, mixed settlements and expulsions; alliances, spoils, blocs, trade and arms; the balance between the races kept; calamities in reports; living monsters in at least 85 of 100 worlds.

### 6. World database

**A6.1 CHANGES: schema versions 12 to 15.**
The table "Schema versions so far" stops at 11. Proposed rows:

| Version | Generator | Adds |
| --- | --- | --- |
| 12 | 0.27.0 | Figures: `figure` (with reign number, temper, skill and regnal number) and `book`; towers as a kind of site |
| 13 | 0.29.0 | Mountain depths: monsters that wake from the deep; a mine's depth comes from its events, not a column |
| 14 | 0.30.0 | Pantheon and cults: `god` gains domain, title and race; new table `faction` (cults first); shrines, temples and sanctums as kinds of site; champions and prophets as figure roles |
| 15 | 0.31.0 | Artifacts: `artifact_kind`, `artifact` and `artifact_holding`; smiths as a figure role |

Since then the generator has reached 0.33.0 with schema 15 unchanged.
- From: "Schema 12: figures and books (P5-06)"; "Schema 13: deep monsters (P5-07)"; "Schema 14: the pantheon and cults (P5-08)"; "Schema 15: artifacts (P5-11)".

**A6.2 CHANGES: the target table list.**
The list should change as follows:
- **Add:** `region_name`, `beast`, `monster_kind`, `book`, `artifact_kind`, `artifact` and `artifact_holding`.
- **Kept by year:** `race_relation`, `beast_population` and `settlement_race`. The list now says "at the end year".
- **Wait:** `spell` and `spellbook`. Spell invention is deferred, and phase P6 places spellbooks from the books history wrote.
- **`site`:** gets `layout_seed` only in phase P6.
- **`god`:** has a camp, domain, title and race.
- **`faction`:** `civ_id` is the founding realm, and a faction's presence in other realms is held as relation rows (lead reading).

- Why/decided by: the schema bumps above; the `faction` reading is the lead's, awaiting Paul.
- From: the schema entries above; "History: P5-08 pantheon, interventions and cults (readings)"; "History depth: the P5 overview's readings".

ALREADY IN: events store facts with no summary column; the event and layer catalogues are part of the contract; STRICT tables with no REAL columns; the project codec; no migrations; one bump per branch.

### 7. Runtime world realization

**A7.1 NEW: rugged ground.** Add to Wilderness:
> The seeded detail added to the 16 m elevation is not uniform. It is rougher in some biomes and toward the mountains, and the mountains themselves are quite rugged, with boulder fields around them. Ground under every place that ever stood, and under roads and paths, is levelled into terraces, so the ground does not change with the year shown.

- Decided by: Paul's flights of 2026-11-28; the stage was accepted after his second flight ("that looks good"; pads under every place that ever stood, against the recommendation, Q-V3D-06-4).
- From: "3D terrain track: Paul's review of 2026-11-28"; "3D terrain: V3D-06 retuned after Paul's flight".

**A7.2 NEW: towns and trees.** Add to "Cities and villages":
> A settlement clears the trees within it and thins them around it, and nothing is built in water. A town follows the terrain, with homes along roads that run straight or weave with the ground. These rules belong to phase P6's site plans.

- Decided by: Paul, 2026-11-28 (deferred to P6).
- From: "3D terrain track: Paul's review of 2026-11-28".

**A7.3 NEW (borderline): corrupted woods.** Add to "Land marked by history":
> Woods near places of evil history, such as a blight, a region named for a horror or a dark sanctum, grow corrupted: darker, sickly and strange.

- Decided by: Paul, 2026-11-29 (Q-V3D-09, which history counts as evil, as recommended).
- From: "3D terrain V3D-09: readers wanted for corrupted woods, and engine friction".

**A7.4 NEW: streaming lessons (proposal by the 3D session; accepted by Paul as guidance, 2026-12-01).** Add to "Threading and budgets":
> Creating and freeing engine objects is budgeted per frame, and each streamed cell holds few engine objects, with level of detail chosen in the shader where possible. Every material is drawn once at load, so no shader compiles during fast travel. The cost per object, not the GPU, limits fast travel.

- From: "3D terrain V3D-10 reduction round 1: what streaming costs in Godot, measured"; "3D terrain V3D-10 reduction round 2".

**A7.5 CHANGES: the three-version pin.**
"Engine version. Godot is pinned to the newest stable version that Terrain3D supports, even when a newer Godot exists." Proposed addition:
> Godot, godot-cpp and Terrain3D are pinned as three versions that change together. Terrain3D is built from vendored source through a small compatibility header. If an update would need more than eight edited vendored lines, or any edit that changes behaviour, the build uses the release's prebuilt libraries instead.

- Decided by: Paul, 2026-11-27.
- From: "Terrain3D is pinned with Godot and godot-cpp as three versions (Paul, 2026-11-27)".

ALREADY IN: battle cells are derived in P6 from the region; the land-marks list; the four style layers; site plans in P6.

### 8. Flat screen and VR

Nothing needs changing.

ALREADY IN: 90 Hz in VR as the target (Paul, 2026-11-28: "90 is better for VR, lets aim for that").

### 9. RPG systems

**A9.1 NEW: unmaking an artifact.** Add to Quests or to the ruler's quest line:
> Since history never destroys an artifact, unmaking one, for instance to save a town or city, is a quest line the game can offer.

- Decided by: Paul, 2026-11-28 (Q-P5-11-2).
- From: "Artifacts: Paul's answers to Q-P5-11-1 to 7".

**A9.2 NEW: sealed horrors.**
> A horror sealed under a hold stays sealed unless the player chooses to open it or a quest sends them there.

- Decided by: Paul, 2026-11-26 (Q-P5-07-2).
- From: "The deep: seals, the horrors, allies and other delvers (Paul, 2026-11-26)".

**A9.3 CHANGES: ruler lines and artifacts (lead suggestion).**
"Artifacts. Ruler lines send the player after artifacts once the artifacts stage of phase P5 exists, and after lesser valuables until then." The stage now exists. Proposed:
> **Artifacts.** Ruler lines send the player after artifacts: a realm's lost regalia or relic is a grievance history records. A court under a corrupting relic may ask to be rid of it, and carrying the relic off lifts the corruption by the same rule history used.

- Why/decided by: spec writer's note of 2026-11-28 for the design conversation; awaiting Paul.
- From: "Artifacts: Paul's answers to Q-P5-11-1 to 7"; "Artifacts: corruption also takes a bearer".

**A9.4 NEW (borderline): what townspeople know.**
> A figure who saw through a dark relic and cast it out, and a ruler's dark deed, are among the facts townspeople talk about.

- From: "Artifacts follow-ups: Paul's answers to the world critic's five rules"; "History: P5-11b the dark deed".

ALREADY IN: rulers named by deed, with the quest writer supplying family within the recorded history (Paul, 2026-11-25); guilds founded in history; knightly orders and faiths; the gods distant in play.

### 10. Tech stack and repository layout

**A10.1 CHANGES: repository layout and the engine row.**
The layout tree should show:
- Terrain3D vendored in `extern/terrain3d/`, with its compatibility header;
- the 3D preview code under `gdext/src/terrain/`;
- its scene under `game/viewer3d/`;
- vendored art (about 255 MB) under `game/assets/`, each asset with a manifest of its licence and a generated credits file.

The Engine row should name Terrain3D 1.1.0 beside godot-cpp 10.0.0. The "Later" line of the World viewer, "a 3D heightmap preview, which leads into terrain streaming", is now its own track (A13.4).

- Decided by: Paul, 2026-11-27 (vendoring and pin); art policy 2026-11-29.
- From: "Terrain3D is pinned with Godot and godot-cpp as three versions"; "The 3D heightmap preview starts early, in a second session".

ALREADY IN: build output outside the tree; the run copy of the project; pinned versions; C++-only friction and its response; tuning is data; viewer v1 decisions; the layer catalogue as code.

### 12. Open questions

**A12.1 CHANGES (Paul, 2026-12-01): "Generative AI for assets" is decided: allowed.**
Mark the open question of section 12 decided and change line 641 to match: AI-generated textures and assets are allowed in this project. The earlier reading follows for the record.
The digest read the V3D-09 licence policy as "no AI-generated assets". Paul: the ruling of 2026-11-29 rejected one tree pack described as AI-generated, and was not meant as a general rule. The design doc's question stays open; Paul has no objection in principle to AI-generated textures or assets.

**A12.2 CHANGES: "Art direction and asset sources".**
Add to the open item:
> Sourced art follows the licence policy of section 1, and the 3D preview already uses scanned CC0 textures and openly licensed models.

What remains open is listed in Part C (C2).

**A12.3 NEW: decided bullets for the later P5 stages.** Add to "Decided so far":
- **Pantheon:** nine gods beside the creators; about 10 to 25 acts a world; hidden cults last; cross-camp cults are rare.
- **The deep:** lost holds common, a lost realm rare (8% a ceiling); seals hold; allies and goblins take part.
- **Artifacts:** 8 to 20 a world, never destroyed in history, lost things stay lost, regalia a grievance.
- **Corruption:** rulers, generals and heroes, common, with casting out about one in four.
- **The dark deed:** every corrupted ruler commits one.
- **Cults:** they spread again.
- **Rare things:** each world should hold its own (A13.5).

ALREADY IN: sub-peoples open; movie recording on Windows; contact by sea; ruins; withheld spoils; balance between races; rulers; gods during play; terrain approach still open.

### 13. World generator prototype: phases and agent roles

**A13.1 CHANGES: the status line.**
"Status on November 25, 2026: ... P5 (history depth) is in progress at generator 0.26.0 and schema 11 ... Figures are next." Proposed:
> Status on December 1, 2026: every stage of P5 is merged through the dark deed, at generator 0.33.0 and schema 15. Next are Paul's review of P5 and the merging of `proposals.md` into this document, then the factions stage, then P6. The 3D terrain track has merged its stages V3D-01 to V3D-10.

- From: the merge records in `proposals.md` ("P5-11b merged", "3D terrain V3D-10 merged"); "A corrupted ruler's dark deed".

**A13.2 CHANGES: the P5 row's Delivers cell.**
It still lists "casters, invented spells and spellbooks; roads and improved passes; alliances, trade and wealth". Proposed:
> God interventions and cults; beast populations; named monsters; figures with minimal casters, towers and books; race relations and mixed settlements; alliances, trade, mines and arms; artifacts with corruption; refugee migrations; regions renamed by history; the mountain depths; a site table for the places history acts on.

- From: "History depth: the rest of P5 after Paul's scope decision".

**A13.3 CHANGES: the phase table gains the factions stage, and P6 changes.**
Add a row between P5 and P6:
> Factions: guilds, orders and further factions founded in history.

In the P6 row, add roads and improved passes with contact by sea, and site plans stored in the world file. Remove "3D heightmap preview in the viewer".

- Decided by: Paul, 2026-11-24 (roads and ships in P6) and 2026-11-25 (factions between P5 and P6).
- From: "Paul's answers of 2026-11-24 to the open questions"; "The design doc of 2026-11-25 read against the build (lead)".

**A13.4 NEW: the 3D terrain track.**
> A second track builds the 3D terrain preview beside P5 and P6, in its own session on its own branches, touching only the extension, the Godot project and vendored code; the lead merges its green stages. It began as a plain preview; the fly-across test of section 7 that decides the terrain approach is a later stage of it.

- Decided by: Paul, 2026-11-27 ("Plain preview first").
- From: "The 3D heightmap preview starts early, in a second session (Paul, 2026-11-27)".

**A13.5 NEW: rare things differ from world to world** (for the targets and the world critic's brief).
> **Rare happenings.** Some rare things do not happen in every world, but every world should hold enough rare happenings that worlds differ from one another. A rare kind of happening needs a floor over many worlds, not in each: a kind that never occurs in 200 worlds is dead content, not rarity. What matters is per world: each world holds a few rare happenings, and two worlds seldom hold the same set. Stages prefer adding distinct rare kinds to raising the rate of one. Validation reports a rarity census over 200 worlds: the rare kinds in each world, the share of worlds with each kind, and how often two worlds share a set.

- Decided by: Paul, 2026-12-01 (the principle). The three-point reading and the census are the lead's, to be confirmed; targets are Paul's to set (Part B, B3).
- From: "Design principle: rare things differ from world to world (Paul, 2026-12-01)".

**A13.6 NEW (borderline): models per agent role.**
> The spec writer, generator engineer, test writer, determinism auditor and viewer engineer run on the most capable model; validation, build and world critic on a cheaper one.

- Decided by: Paul, 2026-11-22. Source: `CLAUDE.md`, not `proposals.md`.

**A13.7 NEW (borderline): the project's records.**
> `README.md` stays short (idea, status, timeline, a cut sample, how to build). `CHANGELOG.md` records every merged stage. `docs/sample-world.md` holds the full sample. `docs/questions-for-paul.md` is the one tally of questions put to Paul.

- Decided by: Paul, 2026-11-29 (README). Source: `CLAUDE.md`, not `proposals.md`.

ALREADY IN: P3 and P4 approvals; agent roles; how a stage moves; rules for all agents; the human checkpoint.

### 14. Narrative enrichment by language models

Nothing needs changing.

ALREADY IN: the divine script stays refused; the pantheon stage fixed the five intervention kinds and built the seam a script source plugs into (section 5 already says the simulation has that place).

---

## Part B: decisions still open

**B1. The WOODLAND author's confirmation** (Q-V3D-08-11). Three vegetation sets in the 3D preview keep model shapes from the WOODLAND mod; no WOODLAND texture is used. A written confirmation from its author is wanted before any public release. Paul will ask. Recommendation: not needed for merges; replace the sets if it does not come.

**B2. Vassalage.** The design doc (section 5, "Scope as revised on November 24") and the alliances stage put vassalage in "a small stage after figures", but no stage has scheduled it, and it is not in the plan after P5 (factions, then P6). Decide whether it is dropped, joins the factions stage, or waits for P6. No recommendation is recorded. **Decided (Paul, 2026-12-01): it joins the factions stage as a sub-stage.** For the design doc: section 5 should say vassalage comes with the factions stage, not in P5.

**B3. Targets for rare happenings.** The rare-things principle leaves the targets to Paul "after the first census". The first rarity census of 200 default worlds at 0.33.0 was committed on 2026-12-01. Also open: confirming the lead's three-point reading (a floor over many worlds, not per world; per-world variety is the measure; add kinds rather than raise rates). **Decided (Paul, 2026-12-01):** the light targets of `proposals.md` ("Rarity targets"), checked at the factions merge; a ruler corrupted through a faith and settlements ceded should be more frequent; a last refuge held, a realm ended by the deep and a race with no living realm may stay very rare.

**B4. Should history record how far land was damaged?** The 3D session asks whether history should store the land a blight touched (cells or a radius) and, perhaps, ravaged land by year, and which renaming rule gave a region its name. Today the preview stands in a fixed radius around a blight's place. Section 7's "land marked by history" depends on the answer. No recommendation is recorded. **Decided (Paul, 2026-12-01):** history records the renaming rule and a blight's strength as values on their events; P6 derives the ground into a stored table of land marks; history keeps no record of damaged land (`proposals.md`, "Land marked by history: what history records").

**B5. Lead readings that Paul was told of but has not confirmed** (**all confirmed by Paul, 2026-12-01**: "I take the lead recommendations on all of these"; the items of Part A that were marked as awaiting confirmation now stand):
- an evil relic enshrined at a temple corrupts the rulers of every realm whose faith that cult is (Paul "may scale it back");
- the scope wording for religions and artifact lineages (A2.1);
- a faction's presence across realms by relation rows (A6.2);
- the regard rule and the five acts' effects (A5.4, A5.5);
- the ruler-line suggestion (A9.3).

**B6. The streaming lessons** of the 3D session (A7.4) are a proposal for the game's own streaming and need Paul's acceptance. **Decided (Paul, 2026-12-01): accepted as guidance**; the game's streaming design may depart from them with a reason.

**B7. The headset's figures.** Steam Link's resolution and refresh figures are still to come (Q-V3D-10-2). Until then 90 Hz at 2064 by 2208 stands.

---

## Part C: where the design doc and the build disagree

**C1. Religion against cult.** Section 9 (2026-12-01) defines a religion as open worship of a people's gods with temples, and a cult as hidden worship of a god the realm forbids. In the world file every god's following is a "cult" (a faction of kind 1), whether open or hidden. A realm's "faith" is the cult it has taken up, and only a suppressed cult hiding in a sanctum matches section 9's sense. The factions stage, or the reading of section 9 at runtime, should settle the words: for example, a cult taken as a realm's faith reads as a religion in play. **Decided (Paul, 2026-12-01): the design doc stands.** The factions stage makes the build follow: a following taken up as a realm's faith is a religion, one in hiding is a cult.

**C2. Generated against sourced art.** Section 7 sets generation as the main source, with "High" reliance for terrain materials, rocks and vegetation, and section 1 says greybox art carries the project until each generator is good enough. Since its seventh stage, the 3D preview uses scanned CC0 ground textures and openly licensed tree, shrub and boulder models, about 255 MB vendored in the repository, each approved by Paul for the preview. Nobody has decided whether this changes the game's asset strategy (sourced art as a lasting base, or placeholders until generators exist). Nobody has decided either where large art should live, given the Dropbox checkout and repository size. **Decided (Paul, 2026-12-01): the doc changes.** Sourced open-licence art and AI-generated art are a lasting base alongside the generators (sections 1 and 7). Where large art lives stays open.

**C3. Biome signatures as data (minor).** Section 7 says each biome's TOML names its scatter sets. The preview chooses species by place and draws corrupted woods from constants in its C++ code. The 3D session notes that the data should take this over "in time"; nobody has scheduled it. **Decided (Paul, 2026-12-01): the doc stands**; moving the constants into the biome TOML is owed work of the 3D track, no design change.

**C4. Recorded rulers per realm (borderline; needs a fresh measurement).** Section 9 says "typically three to eight recorded rulers per realm". The lead's check of 2026-11-25 on the figures stage found two or three recorded rulers in a realm with 27 to 188 reigns, against a spec target of a median of 3 to 8. `proposals.md` holds no later measurement, so it is unclear whether the current build meets the design's figure. **Paul, 2026-12-01: wait; no change to the doc until a fresh measurement.**

---

## Part D: left out on purpose

188 entries were read (189 headings, one of them the entry template). Entries whose design-level content Part A carries are not repeated here. The rest stay in the specs.

**P0 Foundation (13 entries).** All are accepted and merged into the design doc on 2026-11-15: licence, build root, pinned dependencies, schema v1, the layer id column, the codec, decimal strings in TOML, seed phrases, the CLI command list, the version constant, the numeric core and the P0 implementation findings. Left out: details such as the UTF-16 command line on Windows and control characters in settings files.

**P1 Geography (26 entries).** All are merged into the design doc between 2026-11-18 and 2026-11-23. Left out: schema version records (v2 to v5 column lists), the superseded walkable-terrain criterion, region naming nouns ("Mere", "Fells"), measured biome shares and habitability limits, tuning weights and pass-cut measurements.

**P2 Godot bring-up (4 entries).** The run copy, the pinned engine, C++ friction and the viewer's catalogue copy are all merged. Left out: godot-cpp overload quirks and headless-testing traps.

**P3 History core (50 entries).** Every design-level decision is in section 5 as exported. Left out: race field values (density, prowess, aggression, muster), report constants (250 events, salience 20), name-filter word counts, event kind numbers, spec revision numbers, orc target counts and their restatement, and engine questions such as resume as a library seam.

**P4 Viewer v1 (11 entries).** The library-answers rule, the movie, colours and the opening year are in section 10. Left out: the year readout at the present, arrow-key focus in a C++ screen, markers as a library answer with a command-line overlay, the report printed from the browser's lines, the movie's timing rules, tiles for changing images (already in section 12), and the eighteen viewer choices that stand as built.

**P5 History depth (72 entries).** Left out:
- schema DDL detail beyond the version summary;
- event kind ids, stream counts and report format versions;
- calibrated tuning values (border friction, spoils thresholds, undead and monster rates, skill ranges);
- validation targets and their restatements (T16 repeated battles as a rate, summary lengths, figures per world, betrayal shares, tower endings);
- the lead's rulings on spec questions (L-, G- and L-B series) and the engineers' and test writers' readings;
- audit advisories and the world critic's notes carried to later stages;
- reference-script defects;
- CI shard splits.

**3D terrain track (12 entries).** Left out:
- engine friction notes (LOD fades, per-node visibility, shadow-pass camera, albedo clamp, back-face normals);
- the stereo proxy and bench method;
- the bench watchdog, and the one hang under Linux Wayland with the NVIDIA driver (a risk to watch for the flat-screen build, not a decision);
- the juniper's removal and reeds only on open wet ground;
- per-stage tuning values.
