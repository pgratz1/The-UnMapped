# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.37.0 (schema 18, history report format v18). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v2
[meta]
content_hash = 59c090f1c4f6f8f230685a8cedb843e74880b6319e738fe6d4742d5216a09500
format = the-unmapped-world
generator_version = 0.37.0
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
schema_version = 18
seed = 15629206466951235176
seed_phrase = the unmapped
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history
[tables]
age = 6
artifact = 14
artifact_holding = 31
artifact_kind = 15
beast = 5
beast_population = 602
biome = 12
book = 5
civilization = 12
climate = 1
culture = 6
event = 1057
event_cause = 916
event_kind = 135
event_kind_role = 360
event_kind_value = 177
event_participant = 2522
event_value = 1772
faction = 11
figure = 80
god = 15
guild_kind = 6
layer = 19
meta = 17
monster = 11
monster_kind = 9
pass = 3
phase = 22
race = 6
race_biome = 48
race_relation = 47
region = 51
region_biome = 255
region_border = 126
region_control = 43
region_name = 4
relation = 258
settlement = 94
settlement_census = 1262
settlement_race = 148
site = 46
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
elevation_m = 0.1 4.3 41.8 64.2 114.9 538.2 941.0 1531.7 1980.3
depth_m = 2.9 140.8 230.6
land_above_m = 50:0.8351 500:0.2686 1000:0.0842 1500:0.0119 2000:0.0000
max_step_m = 77.2
step_p999_m = 60.8
slope_over = 35:0.3103 45:0.2163
slope_p50_above_500m = 1.1798
lowland_flat_share = 0.0162
edge_parallel_run_m = 2288
passes = 3
natural_gaps = 0
passes_capped = 1
pass_col_m = 257.8 316.7 579.4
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
phases_quiet = 10
phases_flare = 5
phases_final = 1
simulated_years = 1362
simulated_permille = 227
events = 1057
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 5
events_colony_founded = 85
events_became_village = 20
events_became_town = 57
events_became_city = 0
events_settlement_dwindled = 6
events_famine = 43
events_plague = 0
events_plague_spread = 74
events_succession_crisis = 19
events_civ_seceded = 4
events_settlement_abandoned = 1
events_capital_moved = 8
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 31
events_war_declared = 16
events_battle = 22
events_battle_at_pass = 0
events_siege = 27
events_sacked = 7
events_settlement_captured = 9
events_peace = 6
events_truce = 2
events_region_ceded = 4
events_civ_conquered = 1
events_settlement_abandoned_to = 3
events_refugees_settled = 1
events_tribute = 5
events_war_won = 5
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 87
events_quiet_stretch = 9
events_claim_settlements = 0
events_settlements_ceded = 0
events_claim_dropped = 1
events_refuge_hidden = 1
events_region_renamed = 4
events_monster_appeared = 7
events_undead_rose = 1
events_monster_woke = 3
events_monster_slept = 8
events_monster_raid = 43
events_settlement_overrun = 3
events_monster_slain = 5
events_monster_driven_off = 0
events_monster_died = 4
events_beasts_bold = 1
events_outpost_built = 10
events_outpost_abandoned = 6
events_settlement_fled = 1
events_peoples_met = 14
events_disposition_turned = 3
events_refugees_arrived = 3
events_settlement_mixed = 9
events_standing_changed = 1
events_people_expelled = 0
events_alliance_formed = 16
events_alliance_renewed = 6
events_alliance_lapsed = 0
events_alliance_broken = 1
events_alliance_betrayed = 1
events_ally_joined_war = 2
events_ally_refused = 3
events_ally_withdrew = 0
events_allied_battle = 6
events_trade_opened = 20
events_trade_broken = 6
events_spoils_shared = 1
events_spoils_withheld = 0
events_alliance_spurned = 0
events_mine_opened = 1
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 62
events_succession_disputed = 6
events_exiled = 2
events_reigned_at_end = 9
events_general_appointed = 10
events_battle_led = 24
events_fell_in_battle = 3
events_hero_rose = 2
events_monster_slain_by_hero = 1
events_hero_slain = 0
events_tower_founded = 4
events_book_written = 5
events_blight = 0
events_delving_deepened = 2
events_deep_woken = 0
events_deep_sealed = 0
events_hold_lost = 0
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 2
events_divine_curse = 3
events_divine_champion = 1
events_divine_monster = 3
events_divine_mark = 3
events_cult_founded = 5
events_cult_spread = 20
events_cult_adopted = 2
events_cult_suppressed = 1
events_tower_taken_up = 0
events_tower_abandoned = 2
events_artifact_made = 14
events_artifact_taken = 1
events_artifact_lost = 1
events_artifact_hoarded = 1
events_artifact_recovered = 1
events_artifact_buried = 1
events_artifact_corrupted = 0
events_bearer_corrupted = 0
events_artifact_cast_out = 0
events_tyranny = 0
events_vassal_submitted = 1
events_vassal_tribute = 0
events_vassal_joined_war = 0
events_vassal_refused = 0
events_vassal_rebelled = 0
events_vassal_freed = 0
events_vassal_absorbed = 0
events_overlord_defended = 0
events_cult_hidden = 0
events_faith_changed = 0
events_cult_uncovered = 0
events_guild_founded = 6
events_chapter_opened = 73
events_guild_driven_out = 0
events_guild_house_moved = 2
civilizations = 12
civilizations_alive = 11
settlements = 94
settlements_standing = 80
regions_held = 27
census_rows = 1262
relations = 258
region_names = 4
beasts = 5
monster_kinds = 9
beast_populations = 602
monsters = 11
sites = 46
race_relations = 47
settlement_races = 148
figures = 80
books = 5
population = 153620
population_elf = 4869
population_goblin = 101470
population_dwarf = 10987
population_faerie = 5807
population_human = 7320
population_orc = 23167
settlements_standing_elf = 4
settlements_standing_goblin = 48
settlements_standing_dwarf = 4
settlements_standing_faerie = 11
settlements_standing_human = 3
settlements_standing_orc = 10
regions_held_elf = 1
regions_held_goblin = 15
regions_held_dwarf = 1
regions_held_faerie = 5
regions_held_human = 1
regions_held_orc = 4

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
075a2789d4825659e84573a609e6600403969871e5c367b42c5264c4026ba492

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v18
level = summary
...
[ages]
a1 The Age of Elves: 0-2093, 2094 years; Elves (ra1) made by Esis (g1, good); 1 civilization founded: 1 at the awakening, 0 by secession
a2 The Age of Goblins: 2094-3326, 1233 years; Goblins (ra2) made by Slatbeex (g2, evil); 2 civilizations founded: 2 at the awakening, 0 by secession
a3 The Age of Dwarves: 3327-4225, 899 years; Dwarves (ra3) made by Nukgarin (g3, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a4 The Age of Faeries: 4226-5035, 810 years; Faeries (ra4) made by Sofosh (g4, good); 2 civilizations founded: 2 at the awakening, 0 by secession
a5 The Age of Humans: 5036-5637, 602 years; Humans (ra5) made by Birdsten (g5, neutral); 2 civilizations founded: 1 at the awakening, 1 by secession
a6 The Age of Orcs: 5638-5999, 362 years; Orcs (ra6) made by Uul'duk (g6, evil); 4 civilizations founded: 1 at the awakening, 3 by secession
[chronicle]
threshold = 46
events = 1057
shown = 225
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: The Ashes of Vaenies (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Naendnae (s3)
  peak regions: 2, 1675-2497
  peak population: 7422 in 2493
  settlements: 8 founded, 4 held at the end, 3 ruined
  wars: 0 declared, 5 defended; won 1, lost 3, drawn 1, open 0
  adversaries: 9
    The Warrens of Skruz-Snugg (c2): 3 wars, won 0, lost 2, drawn 1, open 0, 2498-3347; now at peace
    The Gnokkirk Horde (c3): 2 wars, won 1, lost 1, drawn 0, open 0, 2494-3017; now at peace
  events: 128
  fate: alive in 6000: 1 region, 4 settlements, population 4869
  milestones: 4
...
[present]
year: 6000
civilizations alive: 11 of 12
...
c10 The Warrens of Beenkgnazz: 1 region, 4 settlements, population 1470
c11 The Bink-Zark Mob: 4 regions, 7 settlements, population 10337
c12 The Gruld Horde: 1 region, 3 settlements, population 3138
regions: 51; held 27, free 24
settlements: 94; thriving 74, declining 6, ruined 14
settlement kinds: hamlet 2, village 32, town 52, city 0, fortress 8
largest settlement: Skozz Hole (s6), population 7989
ruins: 14
  s1 Vaenies in The Ashes of Vaenies (rg34): ruined 3005, e155 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s2 Simi in The Ashes of Vaenies (rg34): ruined 3006, e162 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s12 Skazib in Skragbazz's Shadow (rg37): ruined 5674, e676 sacked by The Skrab Mob (c8); last held by The Gnokkirk Horde (c3)
  s17 Skrink-Snib in The Grim Steppe (rg30): ruined 5070, e481 overrun by The Host of the Grim Steppe (m10); last held by The Warrens of Skruz-Snugg (c2)
  s32 Snax-Gneek in The Grave of Skrab (rg24), then called Wayfarer's Steppes: ruined 5938, e914 sacked by The Warband of Kal (c9); last held by The Skrab Mob (c8)
  s33 Skreekkox in The Grave of Skrab (rg24): ruined 5940, e926 sacked by The Warband of Kal (c9); last held by The Skrab Mob (c8)
  s36 Skrob-Skax in The Steppes of Bones (rg7): ruined 2995, e140 overrun by Old Gagg (m6); last held by The Warrens of Skruz-Snugg (c2)
  s40 Slibuk Pit in The Grim Steppe (rg30): ruined 5714, e720 abandoned after plague, survivors to Guggsnag Hole (s37); last held by The Warrens of Skruz-Snugg (c2)
  s48 Nog in Skragbazz's Shadow (rg37): ruined 3214, e220 overrun by Skragbazz (m7); last held by The Gnokkirk Horde (c3)
  s57 Samael in The Ashes of Vaenies (rg34): ruined 5839, e823 abandoned after plague, survivors to Naendnae (s3); last held by The Realm of Lecier (c1)
  s62 Tisiask in Knight's Weir (rg41): ruined 5147, e526 abandoned after plague, survivors to Favaewhae Glade (s65); last held by The Miaflie Court (c6)
  s67 Wildalodbury in Whinfurrow Leas (rg40): ruined 5213, e557 sacked by The Gnokkirk Horde (c3); last held by The Duchy of Rudgor (c7)
  s76 Flyn Glade in Northeast Wood (rg12): ruined 5859, e849 abandoned for fear of Ugalzakh the Gaunt (m11); last held by The Liemouvie Ring (c5)
  s83 Drog-Slok in Skragbazz's Shadow (rg37): ruined 5766, e772 sacked by The Warband of Kal (c9); last held by The Skrab Mob (c8)
hidden refuges: 0 of 1 founded by flight
open wars: 1
  e992 The Gnokkirk Horde (c3) against The Warrens of Skruz-Snugg (c2) over Brandgap Plains (rg18), since 5978
standing claims: 4
  e287 3427 The Realm of Lecier (c1) on The Gnokkirk Horde (c3): The Reaped Barrows (rg32)
  e323 3777 The Realm of Lecier (c1) on The Warrens of Skruz-Snugg (c2): Yewholt (rg39)
  e832 5852 The Warrens of Beenkgnazz (c10) on The Gnokkirk Horde (c3): Ragsike Leas (rg42)
  e855 5864 The Gnokkirk Horde (c3) on The Warrens of Beenkgnazz (c10): The Grieving Edge (rg45)
renamed regions: 4
  rg24: The Grave of Skrab since 5940, e928 after e927 civ_conquered; formerly Wayfarer's Steppes (conquest)
  rg30: The Grim Steppe since 5065, e474 after e471 battle; formerly The Mute Steppe (slaughter)
  rg34: The Ashes of Vaenies since 3005, e157 after e155 sacked; formerly Stagbarrow Tangle (capital_sack)
  rg37: Skragbazz's Shadow since 3214, e222 after e220 settlement_overrun; formerly Hailreach (ravage)
[monsters]
monsters: 11; awake 0, asleep 1, slain 6, died 4
  m5 Ithaenelae the Pale: Dragon, asleep, lair Ithaenelae's Deep (si5) in North Peaks (rg14), since 2538 e92, raids 0, killed 0, hoard 0
  m8 Mossback Drork-Bizz: Troll, slain by The Gnokkirk Horde (c3), lair Drork-Bizz's Hollow (si13) in The Frozen Spires (rg23), since 3269 e236, raids 12, killed 998, hoard 160, ended 3417 e285
  m9 Kagnox: Troll, slain by The Gnokkirk Horde (c3), lair Kagnox's Hollow (si16) in South Downs (rg44), since 3436 e293, raids 12, killed 975, hoard 156, ended 4239 e351
  and 8 more
[sites]
sites: 46; open 21; lairs 14, outposts 10, mines 1, towers 4, shrines 3, temples 5, sanctums 1
[peoples]
pairs: 15; met 14; hatred 3, wariness 7, friendship 4
  Elves and Goblins: wariness -400, met 2094 e31, turned 4077 e326 from hatred
  Elves and Humans: friendship 165, met 5036 e440, turned 5787 e788 from wariness
  Dwarves and Faeries: friendship 344, met 4226 e342, turned 5051 e462 from wariness
  never met: Elves and Dwarves
mixed: 7 settlements at E; refugees: 3 arrivals, 1987 people; expelled: 0 times, 0 people
[alliances]
alliances: 16 formed, 12 standing at E; ended: 0 lapsed, 1 broken, 0 spurned, 1 betrayed, 2 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2512-5041, against c1 The Realm of Lecier, e85; renewed 16; betrayed e446
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4226-E, by origin, e336; renewed 11
  c1 The Realm of Lecier and c6 The Miaflie Court: 4226-E, by origin, e337; renewed 11
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e349; renewed 11
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e464; renewed 6
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e483; renewed 6
  c3 The Gnokkirk Horde and c9 The Warband of Kal: 5646-E, in friendship, e642; renewed 2
  c2 The Warrens of Skruz-Snugg and c9 The Warband of Kal: 5665-E, in friendship, e662; renewed 2
  c1 The Realm of Lecier and c7 The Duchy of Rudgor: 5752-E, against c2 The Warrens of Skruz-Snugg, e748; renewed 1; joined 0, refused 1
  c3 The Gnokkirk Horde and c10 The Warrens of Beenkgnazz: 5944-E, after trade, e937
  and 3 more
calls to arms: 2 joined (2 in defence, 0 in attack), 3 refused, 0 withdrew; wars with an ally: 2 of 16
spoils: 1 owed, 1 granted, 0 withheld; 218 people owed, 218 granted
largest bloc: 293 permille, c9 with c2, c3 in 5665
trade: 20 opened, 11 standing at E; broken 6 (war 6, cooled 0, out of reach 0); arms sold 2
[vassalage]
vassalage: 1 submitted (1 after a war, 0 under threat), 1 standing at E; ended: 0 won in war, 0 by a truce, 0 at the overlord's fall, 0 by the overlord's submission, 0 by weakness, 0 released, 0 let go, 0 absorbed, 0 with the vassal's end
  c12 The Gruld Horde under c9 The Warband of Kal: 5994-E, after a war, e1032
calls: 0 joined (0 in defence, 0 in attack), 0 refused (0 excused); overlords came 0
rebellions: 0; won 0, truce 0, lost 0, open at E 0
[figures]
figures: 80; rulers 46, claimants 2, generals 10, heroes 2, casters 4, champions 1, prophets 3, smiths 8, founders 4; alive at the end 14
  f9 Innres: general of The Realm of Lecier (c1), Elven, 2648-3459; 5 battles led, 0 won; died 3459 e305
  f24 Seetyglee the Learned: caster of The Liemouvie Ring (c5), Faerie, 4822-5261; 3 books; died 5261 e596
  f23 Sleetch: general of The Gnokkirk Horde (c3), Goblin, 5028-5058; 5 battles led, 2 won; died 5058 e468
  f37 Gnaslaz Trollbane: hero of The Warrens of Skruz-Snugg (c2), Goblin, 5674-5715; slew Old Gagg (m6); died 5715 e723
  f60 Osh'ghuul: ruler of The Warband of Kal (c9), Orcish, 5923-5970, reigned 5946-5970 (warlike); died 5970 e984
  f14 Krik: founder of The Gnokkirk Horde (c3), Goblin, 4182-4227; died 4227 e343
  and 74 more
books: 5
[pantheon]
gods: 15; acts: 12 (bless 2, curse 3, champion 1, monster 3, mark 3); flares: 2
  g15 Gededus the Hunter in the Green (neutral, wild): acts 3 (monster 3); cult fa2 The Teeth of Gededus
  g2 Slatbeex the Maker of Goblins (evil, creation): acts 2 (curse 2); cult fa11 The Blood of Slatbeex
  g11 Naenmi the Lamp of the Wise (good, lore): acts 2 (bless 1, mark 1); cult fa9 The Dreamers of Naenmi
  g14 Teackhear the Shield of Battles (neutral, war): acts 2 (champion 1, mark 1); cult fa10 The Howlers of Teackhear
  g7 Azuzold the Red Banner (evil, war): acts 1 (bless 1)
  g12 Iere the Keeper of Oaths (good, oaths): acts 1 (curse 1); cult fa8 The Grovellers of Iere
  g13 Slizzgeeg the Burner of Halls (evil, ruin): acts 1 (mark 1)
[faiths]
faiths: 5 (religions 2, cults 2, hidden 1, ended 0); realms with a faith at E 2; hidden in 0 settlements at E; faiths changed 0; uncovered 0
  fa2 The Teeth of Gededus, of g15 Gededus: religion; founded 3437 e294 by f13 Natch-Nozz at si17 The Pit of Gededus in s7 Gnix; religion of c3 The Gnokkirk Horde since 3527; cult in c2 The Warrens of Skruz-Snugg, c7 The Duchy of Rudgor, c9 The Warband of Kal, c1 The Realm of Lecier, c6 The Miaflie Court, c10 The Warrens of Beenkgnazz, c5 The Liemouvie Ring, c4 The Hold of Girinnam; spread 9: c2 The Warrens of Skruz-Snugg 3527, c7 The Duchy of Rudgor 5139, c8 The Skrab Mob 5257, c9 The Warband of Kal 5702 and 5 more; present
  fa9 The Dreamers of Naenmi, of g11 Naenmi: religion; founded 5103 e507 by f24 Seetyglee the Learned at si33 The Bower of Naenmi in s61 Glaeth Hollow; religion of c5 The Liemouvie Ring since 5150; cult in c1 The Realm of Lecier, c4 The Hold of Girinnam, c6 The Miaflie Court, c7 The Duchy of Rudgor; spread 4: c1 The Realm of Lecier 5114, c4 The Hold of Girinnam 5147, c6 The Miaflie Court 5165, c7 The Duchy of Rudgor 5778; present
  fa10 The Howlers of Teackhear, of g14 Teackhear: cult; founded 5877 e869 by f52 Ghaz'ugush at si43 The Blood-Hall of Teackhear in s81 Bazshok Camp; cult in c9 The Warband of Kal, c2 The Warrens of Skruz-Snugg, c3 The Gnokkirk Horde, c12 The Gruld Horde; spread 3: c2 The Warrens of Skruz-Snugg 5941, c3 The Gnokkirk Horde 5955, c12 The Gruld Horde 5993; present
  fa11 The Blood of Slatbeex, of g2 Slatbeex: cult; founded 5950 e947 by f60 Osh'ghuul at si44 The Blood-Hall of Slatbeex in s82 Mumshurz Fort; cult in c9 The Warband of Kal, c3 The Gnokkirk Horde, c10 The Warrens of Beenkgnazz, c2 The Warrens of Skruz-Snugg, c12 The Gruld Horde; spread 4: c3 The Gnokkirk Horde 5956, c10 The Warrens of Beenkgnazz 5970, c2 The Warrens of Skruz-Snugg 5983, c12 The Gruld Horde 5989; present
  fa8 The Grovellers of Iere, of g12 Iere: hidden cult; founded 5078 e491 by f26 Sluzz at si31 The Pit of Iere in s9 Skrork-Zot Hole; hidden at si34 The Secret Pit of Iere since 5186 e547
[guilds]
guilds: 6 (by a figure of the chronicle 2, by a founder of record 4, renegade 0); chapters at E 72 in 11 realms; opened 73 (by link 29, by word 7, at the end 8); driven out 0; houses moved 2
  fa1 The White Hart Company, Company of arms: founded 3004 e149 by f9 Innres (a general) in s1 Vaenies of c1 The Realm of Lecier; house si10 The Hall of the White Hart of Naendnae in s3 Naendnae; chapters at E 9 in 5 realms: c4 The Hold of Girinnam 3, c7 The Duchy of Rudgor 3, c1 The Realm of Lecier 1, c5 The Liemouvie Ring 1 and 1 more; houses moved 2
  fa3 The Burning Eye Band, War band: founded 4202 e329 by f14 Krik (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si18 The Burning Eye Pit in s7 Gnix; chapters at E 14 in 6 realms: c2 The Warrens of Skruz-Snugg 3, c3 The Gnokkirk Horde 3, c9 The Warband of Kal 3, c10 The Warrens of Beenkgnazz 3 and 2 more
  fa4 The Moon Gate College, College of mages: founded 4285 e365 by f17 Bodin (a caster of a tower) in s53 Molithouk Hold of c4 The Hold of Girinnam; house si20 The Moon Gate Schola in s53 Molithouk Hold; chapters at E 7 in 5 realms: c4 The Hold of Girinnam 3, c1 The Realm of Lecier 1, c5 The Liemouvie Ring 1, c6 The Miaflie Court 1 and 1 more
  fa5 The Quiet Feet, Thieves' guild, hidden: founded 4501 e403 by f18 Slogg (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si21 The Back Room of the Quiet Feet in s7 Gnix; chapters at E 19 in 11 realms: c2 The Warrens of Skruz-Snugg 3, c3 The Gnokkirk Horde 3, c4 The Hold of Girinnam 3, c9 The Warband of Kal 3 and 7 more
  fa6 The Black School of Gnix, Dark college: founded 4651 e411 by f19 Grub (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si22 The Den of the Hollow Moon in s7 Gnix; chapters at E 9 in 6 realms: c10 The Warrens of Beenkgnazz 3, c9 The Warband of Kal 2, c2 The Warrens of Skruz-Snugg 1, c3 The Gnokkirk Horde 1 and 2 more
  fa7 The House of the Black Lily, Assassins' guild, hidden: founded 4801 e423 by f20 Slokbib (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si23 The Quiet House of the Black Lily in s7 Gnix; chapters at E 14 in 11 realms: c4 The Hold of Girinnam 2, c9 The Warband of Kal 2, c10 The Warrens of Beenkgnazz 2, c1 The Realm of Lecier 1 and 7 more
[artifacts]
artifacts: 14 (kept 8, borne 1, hoarded 0, lost 1, buried 1, enshrined 3); made by smiths 8 (for other realms 1), casters 2, gods 4; of deep iron 0; changed hands 3; evil 2, rulers corrupted 0, bearers corrupted 0, cast out 0, dark deeds 0
  ar13 Zug, a sword: made 5980 e1002 by g13 Slizzgeeg for c9 The Warband of Kal; lost in rg37 Skragbazz's Shadow since 5994 e1034; evil
  ar8 Agh'azaarz's Ring, a ring: made 5841 e827 by g2 Slatbeex for c9 The Warband of Kal; kept by c9 The Warband of Kal at s81 Bazshok Camp since 5841 e827; evil
  ar1 Glosthi, a hammer: made 2494 e69 by f5 Thievaerae of c1 The Realm of Lecier for c1 The Realm of Lecier; buried with f9 Innres in rg34 The Ashes of Vaenies since 3459 e306
  ar3 The Moon-Staff of Fae, a staff: made 5103 e508 by f24 Seetyglee the Learned of c5 The Liemouvie Ring at si24 Seetyglee's Moonspire for c5 The Liemouvie Ring; at si24 Seetyglee's Moonspire since 5261 e596
  ar9 Sygleell, an orb: made 5859 e852 by f47 Souwhae of c5 The Liemouvie Ring at si37 Souwhae's Moonspire for c5 The Liemouvie Ring; at si37 Souwhae's Moonspire since 5863 e854
  ar10 Gho's Idol, an idol: made 5877 e870 by g14 Teackhear at si43 The Blood-Hall of Teackhear for c9 The Warband of Kal; at si43 The Blood-Hall of Teackhear since 5877 e870
  ar14 The Black Spear of Skurkkark, a spear: made 5999 e1057 by g14 Teackhear for c2 The Warrens of Skruz-Snugg; borne by f71 Zoz Chosen of Teackhear of c2 The Warrens of Skruz-Snugg since 5999 e1057
  ar2 Goggsnuk, a hammer: made 3214 e221 by f10 Skrag of c3 The Gnokkirk Horde for c3 The Gnokkirk Horde; kept by c3 The Gnokkirk Horde at s7 Gnix since 5991 e1018
  and 6 more
```

The summary of this world is 694 lines: the ages, a chronicle of the 225 most notable of its 1,057 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 2,000 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

