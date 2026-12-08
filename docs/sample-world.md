# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.40.0 (schema 20, world report format v3, history report format v20). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v3
[meta]
content_hash = d399006aa2c85a5754b0e20643c9ac5769b9c208a92bbd843934ebd85ca26d55
format = the-unmapped-world
generator_version = 0.40.0
history_end_year = 6000
param.civs_per_race = auto
param.divine_activity = normal
param.divine_script =
param.event_intensity = normal
param.history_detail = normal
param.history_span = 6000
param.map_size = 1024
param.monster_pressure = normal
param.races = elf,goblin,dwarf,faerie,human,orc
schema_version = 20
seed = 15629206466951235176
seed_phrase = the unmapped
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history
[tables]
age = 6
artifact = 11
artifact_holding = 21
artifact_kind = 15
beast = 5
beast_population = 633
biome = 12
book = 1
civilization = 11
climate = 1
culture = 6
event = 1051
event_cause = 890
event_kind = 141
event_kind_role = 391
event_kind_value = 194
event_participant = 2517
event_value = 1822
faction = 12
figure = 74
god = 15
guild_kind = 6
layer = 19
meta = 17
monster = 15
monster_kind = 9
pass = 3
phase = 26
race = 6
race_biome = 48
race_relation = 50
region = 51
region_biome = 255
region_border = 126
region_control = 40
region_name = 3
relation = 238
settlement = 98
settlement_census = 1408
settlement_race = 146
site = 52
[layers]
elevation i16 1024x1024 codec=1 bytes=1175180 min=-2306 max=19803
water u8 1024x1024 codec=1 bytes=34948 min=0 max=3
water_depth u16 1024x1024 codec=1 bytes=640156 min=0 max=2306
flow_dir u8 1024x1024 codec=1 bytes=236314 min=0 max=8
flow_accum u32 1024x1024 codec=1 bytes=468500 min=0 max=120835
river u8 1024x1024 codec=1 bytes=27457 min=0 max=8
lake u32 1024x1024 codec=1 bytes=2234 min=0 max=4
coast_dist i16 1024x1024 codec=1 bytes=1022256 min=-6579 max=5008
temperature i16 1024x1024 codec=1 bytes=274872 min=-65 max=84
rainfall u16 1024x1024 codec=1 bytes=1019690 min=497 max=4535
biome u8 1024x1024 codec=1 bytes=48513 min=1 max=12
fertility u8 1024x1024 codec=1 bytes=164027 min=0 max=255
ore u8 1024x1024 codec=1 bytes=185325 min=0 max=255
timber u8 1024x1024 codec=1 bytes=113153 min=0 max=255
fresh_water u8 1024x1024 codec=1 bytes=360860 min=0 max=255
forage u8 1024x1024 codec=1 bytes=196390 min=0 max=255
habitability u8 1024x1024 codec=1 bytes=255314 min=0 max=199
walk_area u16 1024x1024 codec=1 bytes=24902 min=0 max=2
region u16 1024x1024 codec=1 bytes=23636 min=0 max=51
[geography]
cells = 1048576
land_cells = 419430
ocean_cells = 629146
land_fraction = 0.4000
landmasses = 1
largest_landmass_share = 1.0000
coastline_m = 60320
coast_ratio = 1.6421
land_solidity = 0.8933
elevation_m = 0.04 1.72 16.72 25.68 45.96 215.28 376.40 612.68 792.12
depth_m = 2.9 140.8 230.6
land_above_m = 20:0.8351 200:0.2686 400:0.0842 600:0.0119 800:0.0000
max_step_m = 30.88
step_p999_m = 24.32
slope_over = 15.6:0.3103 21.8:0.2163
slope_p50_above_200m = 0.4719
lowland_flat_share = 0.0162
edge_parallel_run_m = 2288
passes = 3
natural_gaps = 0
passes_capped = 1
pass_col_m = 103.12 126.68 231.76
passes_walkable = 2
lakes = 4
lake_cells = 12438
lake_share_of_land = 0.0297
largest_lake_cells = 7820
river_cells = 8370
river_share_of_land = 0.0200
river_sources = 208
river_mouths = 49
major_rivers = 15
longest_river_m = 11685
largest_basin_share = 0.2881
wind_toward = NW
temp_offset_c = -1.0
temperature_c = -6.5 -0.7 4.2 6.1 7.7
rainfall_mm = 497 553 706 1457 4535
land_below_0c = 0.1249
rain_contrast = 2.6347
biome_share = temperate_forest:0.2927 grassland:0.1449 marsh:0.0053 highland_moor:0.1038 alpine:0.1533 blighted_waste:0.0000 heath:0.0798 steppe:0.1646 wet_woodland:0.0182 fen:0.0374
biome_patches = 475
scores_p50 = fertility:72 ore:0 timber:26 fresh_water:139 forage:89 habitability:40
scores_p90 = fertility:255 ore:81 timber:255 fresh_water:235 forage:180 habitability:142
fertile_share = 0.3921
habitable_share = 0.4303
ore_rich_share = 0.0668
walk_areas = 2
walk_main_share = 0.6155
walk_share = 0.6259
regions = 51
region_area_km2 = 0.82 1.78 5.25
region_borders = 126
region_borders_walkable = 95
region_borders_river = 19
region_borders_pass = 3
regions_isolated = 0
regions_upland = 9
[chronology]
races_present = 6
awakening_years = 0 2094 3327 4226 5036 5638
age_years = 2094 1233 899 810 602 362
age_years_min = 362
gods = 15
[history]
end_year = 6000
phases_opening = 6
phases_quiet = 12
phases_flare = 7
phases_final = 1
simulated_years = 1462
simulated_permille = 243
events = 1051
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 7
events_colony_founded = 89
events_became_village = 16
events_became_town = 62
events_became_city = 3
events_settlement_dwindled = 5
events_famine = 48
events_plague = 0
events_plague_spread = 73
events_succession_crisis = 13
events_civ_seceded = 3
events_settlement_abandoned = 0
events_capital_moved = 7
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 27
events_war_declared = 11
events_battle = 19
events_battle_at_pass = 0
events_siege = 24
events_sacked = 6
events_settlement_captured = 7
events_peace = 4
events_truce = 2
events_region_ceded = 4
events_civ_conquered = 0
events_settlement_abandoned_to = 3
events_refugees_settled = 1
events_tribute = 1
events_war_won = 4
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 88
events_quiet_stretch = 11
events_claim_settlements = 3
events_settlements_ceded = 0
events_claim_dropped = 0
events_refuge_hidden = 1
events_region_renamed = 3
events_monster_appeared = 8
events_undead_rose = 2
events_monster_woke = 6
events_monster_slept = 10
events_monster_raid = 70
events_settlement_overrun = 3
events_monster_slain = 7
events_monster_driven_off = 3
events_monster_died = 4
events_beasts_bold = 1
events_outpost_built = 7
events_outpost_abandoned = 5
events_settlement_fled = 1
events_peoples_met = 14
events_disposition_turned = 3
events_refugees_arrived = 2
events_settlement_mixed = 3
events_standing_changed = 1
events_people_expelled = 0
events_alliance_formed = 16
events_alliance_renewed = 7
events_alliance_lapsed = 1
events_alliance_broken = 0
events_alliance_betrayed = 1
events_ally_joined_war = 1
events_ally_refused = 1
events_ally_withdrew = 0
events_allied_battle = 0
events_trade_opened = 17
events_trade_broken = 3
events_spoils_shared = 0
events_spoils_withheld = 1
events_alliance_spurned = 1
events_mine_opened = 2
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 58
events_succession_disputed = 6
events_exiled = 3
events_reigned_at_end = 10
events_general_appointed = 7
events_battle_led = 17
events_fell_in_battle = 1
events_hero_rose = 3
events_monster_slain_by_hero = 1
events_hero_slain = 0
events_tower_founded = 4
events_book_written = 1
events_blight = 1
events_delving_deepened = 4
events_deep_woken = 1
events_deep_sealed = 0
events_hold_lost = 3
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 2
events_divine_curse = 5
events_divine_champion = 0
events_divine_monster = 4
events_divine_mark = 3
events_cult_founded = 4
events_cult_spread = 14
events_cult_adopted = 2
events_cult_suppressed = 1
events_tower_taken_up = 1
events_tower_abandoned = 3
events_artifact_made = 11
events_artifact_taken = 0
events_artifact_lost = 0
events_artifact_hoarded = 1
events_artifact_recovered = 0
events_artifact_buried = 2
events_artifact_corrupted = 0
events_bearer_corrupted = 0
events_artifact_cast_out = 0
events_tyranny = 0
events_vassal_submitted = 0
events_vassal_tribute = 0
events_vassal_joined_war = 0
events_vassal_refused = 0
events_vassal_rebelled = 0
events_vassal_freed = 0
events_vassal_absorbed = 0
events_overlord_defended = 0
events_cult_hidden = 2
events_faith_changed = 0
events_cult_uncovered = 2
events_guild_founded = 6
events_chapter_opened = 75
events_guild_driven_out = 0
events_guild_house_moved = 5
events_order_founded = 2
events_order_fought = 4
events_order_seat_lost = 0
events_order_bereft = 0
events_order_master = 0
events_order_chapter = 0
civilizations = 11
civilizations_alive = 11
settlements = 98
settlements_standing = 83
regions_held = 29
census_rows = 1408
relations = 238
region_names = 3
beasts = 5
monster_kinds = 9
beast_populations = 633
monsters = 15
sites = 52
race_relations = 50
settlement_races = 146
figures = 74
books = 1
population = 200123
population_elf = 4873
population_goblin = 127003
population_dwarf = 6000
population_faerie = 5651
population_human = 54087
population_orc = 2509
settlements_standing_elf = 4
settlements_standing_goblin = 54
settlements_standing_dwarf = 1
settlements_standing_faerie = 11
settlements_standing_human = 12
settlements_standing_orc = 1
regions_held_elf = 1
regions_held_goblin = 18
regions_held_dwarf = 1
regions_held_faerie = 5
regions_held_human = 3
regions_held_orc = 1

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
9fa217e07b147833864d92187010506ea08a7b5227e6800e9ced32a7aea9cec8

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v20
level = summary
...
[ages]
a1 The Age of Elves: 0-2093, 2094 years; Elves (ra1) made by Esis (g1, good); 1 civilization founded: 1 at the awakening, 0 by secession
a2 The Age of Goblins: 2094-3326, 1233 years; Goblins (ra2) made by Slatbeex (g2, evil); 2 civilizations founded: 2 at the awakening, 0 by secession
a3 The Age of Dwarves: 3327-4225, 899 years; Dwarves (ra3) made by Nukgarin (g3, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a4 The Age of Faeries: 4226-5035, 810 years; Faeries (ra4) made by Sofosh (g4, good); 2 civilizations founded: 2 at the awakening, 0 by secession
a5 The Age of Humans: 5036-5637, 602 years; Humans (ra5) made by Birdsten (g5, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a6 The Age of Orcs: 5638-5999, 362 years; Orcs (ra6) made by Uul'duk (g6, evil); 4 civilizations founded: 1 at the awakening, 3 by secession
[chronicle]
threshold = 31
events = 1051
shown = 246
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: The Ashes of Vaenies (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Aethsor (s4)
  peak regions: 2, 1675-2497
  peak population: 7422 in 2493
  settlements: 9 founded, 4 held at the end, 4 ruined
  wars: 0 declared, 5 defended; won 1, lost 3, drawn 1, open 0
  adversaries: 10
    The Warrens of Skruz-Snugg (c2): 3 wars, won 0, lost 2, drawn 1, open 0, 2498-3344; now at peace
    The Gnokkirk Horde (c3): 2 wars, won 1, lost 1, drawn 0, open 0, 2494-3017; now at peace
  events: 141
  fate: alive in 6000: 1 region, 4 settlements, population 4873
  milestones: 4
...
[present]
year: 6000
civilizations alive: 11 of 11
...
c10 The Warrens of Beenkgnazz: 3 regions, 6 settlements, population 11754
c11 The Bink-Zark Mob: 1 region, 1 settlement, population 2365
regions: 51; held 29, free 22
settlements: 98; thriving 75, declining 8, ruined 15
settlement kinds: hamlet 3, village 21, town 65, city 1, fortress 8
largest settlement: Stal (s68), population 12471
ruins: 15
  s1 Vaenies in The Ashes of Vaenies (rg34): ruined 3005, e155 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s2 Simi in The Ashes of Vaenies (rg34): ruined 3006, e162 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s3 Naendnae in The Ashes of Vaenies (rg34): ruined 3343, e261 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s36 Skrob-Skax in The Steppes of Bones (rg7): ruined 2995, e140 overrun by Old Gagg (m6); last held by The Warrens of Skruz-Snugg (c2)
  s37 Guggsnag Hole in The Bloody Steppe (rg30), then called The Mute Steppe: ruined 4474, e481 sacked by The Gnokkirk Horde (c3); last held by The Warrens of Skruz-Snugg (c2)
  s40 Slibuk Pit in The Bloody Steppe (rg30): ruined 4475, e485 sacked by The Gnokkirk Horde (c3); last held by The Warrens of Skruz-Snugg (c2)
  s48 Nog in Hailreach (rg37): ruined 3214, e222 overrun by Skragbazz (m7); last held by The Gnokkirk Horde (c3)
  s53 Molithouk Hold in The Sunken Peaks (rg22), then called The Stunted Needles: ruined 4451, e456 lost to The Swarm Beneath Thrurnmom (m11); last held by The Hold of Girinnam (c4)
  s57 Samael in The Ashes of Vaenies (rg34): ruined 5886, e917 abandoned for fear of The Druz Brood (m14), survivors to Ithoithirdell (s56); last held by The Realm of Lecier (c1)
  s58 Brindtair Hold in The Sunken Peaks (rg22): ruined 4466, e466 lost to The Swarm Beneath Thrurnmom (m11); last held by The Hold of Girinnam (c4)
  s60 Grailimarn Deep in The Sunken Peaks (rg22): ruined 5118, e615 lost to The Swarm Beneath Thrurnmom (m11); last held by The Hold of Girinnam (c4)
  s62 Tisiask in Knight's Weir (rg41): ruined 5147, e635 abandoned after plague, survivors to Glotwyss (s66); last held by The Miaflie Court (c6)
  s65 Favaewhae Glade in Briarbrake (rg13): ruined 5714, e790 abandoned after plague, survivors to Glaeth Hollow (s61); last held by The Liemouvie Ring (c5)
  s83 Uga'ghuul in Gauntbank Plains (rg26): ruined 5951, e996 sacked by The Duchy of Rudgor (c7); last held by The Warband of Uuld'thu (c8)
  s85 Liasaglo Hollow in Northeast Wood (rg12): ruined 5859, e888 overrun by A'azaak the Gaunt (m15); last held by The Liemouvie Ring (c5)
hidden refuges: 1 of 1 founded by flight
  s97 Kruk in Wakecombe Wolds (rg17): The Warband of Uuld'thu (c8), population 2509, founded 5951 by flight from Uga'ghuul (s83), e997
open wars: 0
standing claims: 13
  e237 3319 The Gnokkirk Horde (c3) on The Realm of Lecier (c1): The Ashes of Vaenies (rg34)
  e339 3777 The Realm of Lecier (c1) on The Warrens of Skruz-Snugg (c2): Yewholt (rg39)
  e515 4601 The Realm of Lecier (c1) on The Gnokkirk Horde (c3): The Reaped Barrows (rg32)
  e569 5069 The Gnokkirk Horde (c3) on The Duchy of Rudgor (c7): Whinfurrow Leas (rg40)
  e610 5112 The Duchy of Rudgor (c7) on The Warrens of Skruz-Snugg (c2): Yewholt (rg39)
  e611 5112 The Duchy of Rudgor (c7) on The Gnokkirk Horde (c3): The Reaped Barrows (rg32)
  e696 5511 The Warrens of Skruz-Snugg (c2) on The Duchy of Rudgor (c7): Waneshaw (rg47)
  e708 5638 The Warband of Uuld'thu (c8) on The Gnokkirk Horde (c3): Brandgap Plains (rg18)
  e921 5889 The Gnokkirk Horde (c3) on The Skradreeg Horde (c9): The Heath of Nettles (rg15)
  e960 5933 The Skradreeg Horde (c9) on The Gnokkirk Horde (c3): Wayfarer's Steppes (rg24)
  e1003 5956 The Warrens of Skruz-Snugg (c2) on The Gnokkirk Horde (c3): Brandgap Plains (rg18)
  e1021 5973 The Gnokkirk Horde (c3) on The Warrens of Skruz-Snugg (c2): Brandgap Plains (rg18), for Gib (s10), Snirksneex (s21)
  e1029 5988 The Skradreeg Horde (c9) on The Bink-Zark Mob (c11): The Weald of Candles (rg4)
renamed regions: 3
  rg22: The Sunken Peaks since 4466, e467 after e466 hold_lost; formerly The Stunted Needles (deep)
  rg30: The Bloody Steppe since 4475, e488 after e483 battle; formerly The Mute Steppe (slaughter)
  rg34: The Ashes of Vaenies since 3005, e157 after e155 sacked; formerly Stagbarrow Tangle (capital_sack)
[monsters]
monsters: 15; awake 0, asleep 3, slain 8, died 4
  m11 The Swarm Beneath Thrurnmom: Ysgarth, asleep, lair The Warrens of Thrurnmom (si30) in The Sunken Peaks (rg22), since 4451 e455, raids 9, killed 542, hoard 18, hoard ar4
  m5 Ithaenelae the Pale: Dragon, asleep, lair Ithaenelae's Deep (si5) in North Peaks (rg14), since 2538 e92, raids 0, killed 0, hoard 0
  m13 The Restless of Brandgap Plains: Undead, asleep, lair The Howes of Brandgap Plains (si42) in Brandgap Plains (rg18), since 5131 e630, raids 4, killed 579, hoard 0
  m9 Kagnox: Troll, slain by The Gnokkirk Horde (c3), lair Kagnox's Hollow (si21) in South Downs (rg44), since 3436 e309, raids 18, killed 1492, hoard 233, ended 4091 e369
  and 11 more
[sites]
sites: 52; open 22; lairs 18, outposts 7, mines 2, towers 4, shrines 3, temples 4, sanctums 1
[peoples]
pairs: 15; met 14; hatred 3, wariness 7, friendship 4
  Elves and Goblins: wariness -363, met 2094 e31, turned 4202 e377 from hatred
  Goblins and Humans: friendship 247, met 5036 e552, turned 5561 e700 from wariness
  Dwarves and Faeries: friendship 344, met 4226 e391, turned 4976 e543 from wariness
  never met: Elves and Dwarves
mixed: 1 settlement at E; refugees: 2 arrivals, 1413 people; expelled: 0 times, 0 people
[alliances]
alliances: 16 formed, 13 standing at E; ended: 1 lapsed, 0 broken, 1 spurned, 1 betrayed, 0 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2512-3412, against c1 The Realm of Lecier, e85; renewed 5; joined 1, refused 0; spoils 0 granted, 1 withheld; soured e269; spurned e296
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 3422-4468, against c1 The Realm of Lecier, e301; renewed 6; betrayed e469
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4226-E, by origin, e386; renewed 11
  c1 The Realm of Lecier and c6 The Miaflie Court: 4226-E, by origin, e387; renewed 11
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e393; renewed 11
  c4 The Hold of Girinnam and c6 The Miaflie Court: 4566-E, after trade, e511; renewed 9
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e571; renewed 6
  c3 The Gnokkirk Horde and c7 The Duchy of Rudgor: 5172-E, against c2 The Warrens of Skruz-Snugg, e645; renewed 5
  c2 The Warrens of Skruz-Snugg and c8 The Warband of Uuld'thu: 5639-E, in friendship, e715; renewed 2
  c1 The Realm of Lecier and c7 The Duchy of Rudgor: 5648-E, after trade, e723; renewed 2; joined 0, refused 1
  and 5 more
calls to arms: 1 joined (0 in defence, 1 in attack), 1 refused, 0 withdrew; wars with an ally: 1 of 11
spoils: 1 owed, 0 granted, 1 withheld; 289 people owed, 0 granted
largest bloc: 351 permille, c7 with c1, c2, c3 in 5656
trade: 17 opened, 14 standing at E; broken 3 (war 3, cooled 0, out of reach 0); arms sold 2
[vassalage]
vassalage: none
[figures]
figures: 74; rulers 43, claimants 3, generals 7, heroes 3, casters 5, champions 0, prophets 2, smiths 7, founders 4; alive at the end 15
  f9 Innres: general of The Realm of Lecier (c1), Elven, 2648-3459; 5 battles led, 0 won; died 3459 e320
  f41 Zutchskik: general of The Warrens of Skruz-Snugg (c2), Goblin, 5669-5704; 3 battles led, 1 won; died 5704 e771
  f49 Faegliesh the Accursed: caster of The Liemouvie Ring (c5), Faerie, 5588-5957; a blight; died 5957 e1005
  f17 Grork: ruler of The Warrens of Skruz-Snugg (c2), Goblin, 3388-3416, reigned 3398-3416 (warlike); founded fa4 The Sworn Band of the Golden Key; died 3416 e299
  f51 Sillflo Ogrebane: hero of The Liemouvie Ring (c5), Faerie, 5777-E; slew A'azaak the Gaunt (m15); alive
  f19 Grub: founder of The Gnokkirk Horde (c3), Goblin, 3855-3902; died 3902 e342
  and 68 more
books: 1
[pantheon]
gods: 15; acts: 14 (bless 2, curse 5, champion 0, monster 4, mark 3); flares: 4
  g15 Gededus the Hunter in the Green (neutral, wild): acts 4 (monster 4); cult fa5 The Teeth of Gededus
  g1 Esis the Maker of Elves (good, creation): acts 3 (curse 2, mark 1); cult fa3 The Grovellers of Esis
  g12 Iere the Keeper of Oaths (good, oaths): acts 2 (bless 1, mark 1)
  g2 Slatbeex the Maker of Goblins (evil, creation): acts 1 (curse 1)
  g9 Zazgrotch the Hollow Keeper (evil, death): acts 1 (curse 1)
  g10 Twywae the Giver of Harvests (good, harvest): acts 1 (curse 1); cult fa12 The Dreamers of Twywae
  g11 Naenmi the Lamp of the Wise (good, lore): acts 1 (mark 1); cult fa11 The Silver Ring of Naenmi
  g14 Teackhear the Shield of Battles (neutral, war): acts 1 (bless 1)
[faiths]
faiths: 4 (religions 2, cults 1, hidden 1, ended 0); realms with a faith at E 2; hidden in 0 settlements at E; faiths changed 0; uncovered 2
  fa5 The Teeth of Gededus, of g15 Gededus: religion; founded 3437 e310 by f18 Slogg at si22 The Pit of Gededus in s7 Gnix; religion of c3 The Gnokkirk Horde since 3477; cult in c2 The Warrens of Skruz-Snugg, c7 The Duchy of Rudgor, c1 The Realm of Lecier, c5 The Liemouvie Ring, c4 The Hold of Girinnam, c6 The Miaflie Court, c8 The Warband of Uuld'thu, c10 The Warrens of Beenkgnazz; spread 8: c2 The Warrens of Skruz-Snugg 3577, c7 The Duchy of Rudgor 5129, c1 The Realm of Lecier 5311, c5 The Liemouvie Ring 5411 and 4 more; present
  fa11 The Silver Ring of Naenmi, of g11 Naenmi: religion; founded 5836 e875 by f49 Faegliesh the Accursed at si49 The Bower of Naenmi in s61 Glaeth Hollow; religion of c5 The Liemouvie Ring since 5883; cult in c6 The Miaflie Court, c4 The Hold of Girinnam, c1 The Realm of Lecier, c7 The Duchy of Rudgor; spread 4: c6 The Miaflie Court 5839, c4 The Hold of Girinnam 5850, c1 The Realm of Lecier 5935, c7 The Duchy of Rudgor 5936; present
  fa12 The Dreamers of Twywae, of g10 Twywae: cult; founded 5951 e992 by f49 Faegliesh the Accursed at si52 The Bower of Twywae in s79 Feeglia; cult in c5 The Liemouvie Ring, c6 The Miaflie Court, c1 The Realm of Lecier; spread 2: c6 The Miaflie Court 5970, c1 The Realm of Lecier 5976; present
  fa3 The Grovellers of Esis, of g1 Esis: hidden cult; founded 3406 e290 by f16 Zokink at si18 The Bone-House of Esis in s6 Skozz Hole; hidden at si20 The Secret Pit of Esis since 3408 e293
[guilds]
guilds: 6 (by a figure of the chronicle 2, 0 of them exiles or outlaws; by a founder of record 4); chapters at E 66 in 11 realms; opened 75 (by link 38, by word 4, at the end 7, returned 0); driven out 0; houses moved 5
  fa1 The Company of the Stone Tower, Company of arms: founded 3004 e149 by f9 Innres (a general) in s1 Vaenies of c1 The Realm of Lecier; house si17 The Mustering Yard of the Stone Tower in s4 Aethsor; chapters at E 7 in 5 realms: c7 The Duchy of Rudgor 3, c1 The Realm of Lecier 1, c4 The Hold of Girinnam 1, c5 The Liemouvie Ring 1 and 1 more; houses moved 3
  fa6 The Reavers of the Cracked Shield, War band: founded 3877 e341 by f19 Grub (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si23 The Fighting Ring of the Cracked Shield in s7 Gnix; chapters at E 10 in 6 realms: c2 The Warrens of Skruz-Snugg 3, c3 The Gnokkirk Horde 3, c8 The Warband of Uuld'thu 1, c9 The Skradreeg Horde 1 and 2 more
  fa7 The Coven of the Weeping Eye, Dark college: founded 4270 e406 by f23 Sleetch (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si26 The Den of the Weeping Eye in s7 Gnix; chapters at E 8 in 6 realms: c3 The Gnokkirk Horde 3, c2 The Warrens of Skruz-Snugg 1, c8 The Warband of Uuld'thu 1, c9 The Skradreeg Horde 1 and 2 more
  fa8 The Endless Scroll College, College of mages: founded 4285 e410 by f24 Thrammdar (a caster of a tower) in s53 Molithouk Hold of c4 The Hold of Girinnam; house si43 The Endless Scroll Lyceum in s59 Karnthraid; chapters at E 7 in 5 realms: c7 The Duchy of Rudgor 3, c1 The Realm of Lecier 1, c4 The Hold of Girinnam 1, c5 The Liemouvie Ring 1 and 1 more; houses moved 2
  fa9 The Loaded Dice of Skozz Hole, Thieves' guild, hidden: founded 4307 e424 by f25 Droskonk (a founder of record) in s6 Skozz Hole of c2 The Warrens of Skruz-Snugg; house si29 The Back Room of the Loaded Dice in s6 Skozz Hole; chapters at E 19 in 11 realms: c2 The Warrens of Skruz-Snugg 3, c3 The Gnokkirk Horde 3, c7 The Duchy of Rudgor 3, c9 The Skradreeg Horde 3 and 7 more
  fa10 The Brethren of the Hidden Thorn, Assassins' guild, hidden: founded 4601 e516 by f30 Keenk (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si35 The Hidden Thorn Garden in s7 Gnix; chapters at E 15 in 11 realms: c3 The Gnokkirk Horde 3, c7 The Duchy of Rudgor 3, c1 The Realm of Lecier 1, c2 The Warrens of Skruz-Snugg 1 and 7 more
[orders]
orders: 2 (by rulers 2, heroes 0, champions 0); at E serving 2, in exile 0, keeping watch 0, disbanded 0; seats lost 0; masters 0; chapters at E 0
  fa2 The Grey Tower Sworn (border): founded 3021 e189 by f10 Skrag (a ruler) for c2 The Warrens of Skruz-Snugg; sworn to c2 The Warrens of Skruz-Snugg; seat si11 The Den of the Grey Tower in s6 Skozz Hole; serving c2 The Warrens of Skruz-Snugg
  fa4 The Sworn Band of the Golden Key (relic): founded 3407 e292 by f17 Grork (a ruler) for c2 The Warrens of Skruz-Snugg; sworn to ar3 Sleet-Snuzz; seat si19 The Den of the Golden Key in s8 Slinkbat Hole; serving c2 The Warrens of Skruz-Snugg
[artifacts]
artifacts: 11 (kept 6, borne 0, hoarded 1, lost 0, buried 2, enshrined 2); made by smiths 7 (for other realms 2), casters 1, gods 3; of deep iron 0; changed hands 1; evil 2, rulers corrupted 0, bearers corrupted 0, cast out 0, dark deeds 0
  ar6 The Black Hammer of Zizzdrork, a hammer: made 4543 e507 by g2 Slatbeex for c3 The Gnokkirk Horde; kept by c3 The Gnokkirk Horde at s7 Gnix since 4543 e507; evil
  ar11 The Shield of Twall, a shield: made 5927 e953 by g9 Zazgrotch for c5 The Liemouvie Ring; kept by c5 The Liemouvie Ring at s61 Glaeth Hollow since 5927 e953; evil
  ar4 Khoukna's Rune-Axe, an axe: made 4451 e459 by f27 Mindthrard of c4 The Hold of Girinnam at si16 The Delvings of Molithouk Hold for c4 The Hold of Girinnam; in the hoard of m11 The Swarm Beneath Thrurnmom since 4451 e460
  ar1 Glosthi, a hammer: made 2494 e69 by f5 Thievaerae of c1 The Realm of Lecier for c1 The Realm of Lecier; buried with f9 Innres in rg34 The Ashes of Vaenies since 3459 e321
  ar5 Kok, a hauberk: made 4468 e471 by f29 Skeedrazz of c2 The Warrens of Skruz-Snugg for c2 The Warrens of Skruz-Snugg; buried with f41 Zutchskik in rg8 Mason's Steppes since 5704 e772
  ar3 Sleet-Snuzz, an idol: made 3406 e291 by g1 Esis at si18 The Bone-House of Esis for c2 The Warrens of Skruz-Snugg; at si20 The Secret Pit of Esis since 3408 e293
  ar7 Wynflie, an orb: made 5042 e556 by f32 Ialltee of c5 The Liemouvie Ring at si36 The Thorn-Tower of Ialltee for c5 The Liemouvie Ring; at si36 The Thorn-Tower of Ialltee since 5261 e666
  ar8 The Sword of Sturster, a sword: made 5736 e805 by f45 Tant of c7 The Duchy of Rudgor for c7 The Duchy of Rudgor; kept by c7 The Duchy of Rudgor at s68 Stal since 5958 e1006
  and 3 more
```

The summary of this world is 712 lines: the ages, a chronicle of the 246 most notable of its 1,051 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 800 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

