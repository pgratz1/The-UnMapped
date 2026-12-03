# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.35.0 (schema 16, history report format v16). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v2
[meta]
content_hash = 170060e3f9cd11deab1bf3bc7f4b9c4769b3a457f0973fd545bf5a14d66b8e71
format = the-unmapped-world
generator_version = 0.35.0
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
schema_version = 16
seed = 15629206466951235176
seed_phrase = the unmapped
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history
[tables]
age = 6
artifact = 12
artifact_holding = 24
artifact_kind = 15
beast = 5
beast_population = 648
biome = 12
book = 7
civilization = 12
climate = 1
culture = 6
event = 1017
event_cause = 809
event_kind = 128
event_kind_role = 328
event_kind_value = 159
event_participant = 2246
event_value = 1589
faction = 2
figure = 79
god = 15
layer = 19
meta = 17
monster = 12
monster_kind = 9
pass = 3
phase = 24
race = 6
race_biome = 48
race_relation = 53
region = 51
region_biome = 255
region_border = 126
region_control = 42
region_name = 6
relation = 165
settlement = 99
settlement_census = 1337
settlement_race = 183
site = 35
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
phases_quiet = 11
phases_flare = 6
phases_final = 1
simulated_years = 1412
simulated_permille = 235
events = 1017
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 6
events_colony_founded = 88
events_became_village = 18
events_became_town = 63
events_became_city = 0
events_settlement_dwindled = 5
events_famine = 45
events_plague = 0
events_plague_spread = 90
events_succession_crisis = 20
events_civ_seceded = 4
events_settlement_abandoned = 1
events_capital_moved = 10
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 32
events_war_declared = 16
events_battle = 39
events_battle_at_pass = 0
events_siege = 35
events_sacked = 9
events_settlement_captured = 6
events_peace = 4
events_truce = 1
events_region_ceded = 4
events_civ_conquered = 0
events_settlement_abandoned_to = 2
events_refugees_settled = 3
events_tribute = 4
events_war_won = 9
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 90
events_quiet_stretch = 10
events_claim_settlements = 1
events_settlements_ceded = 0
events_claim_dropped = 0
events_refuge_hidden = 3
events_region_renamed = 6
events_monster_appeared = 8
events_undead_rose = 2
events_monster_woke = 3
events_monster_slept = 8
events_monster_raid = 45
events_settlement_overrun = 3
events_monster_slain = 6
events_monster_driven_off = 0
events_monster_died = 4
events_beasts_bold = 1
events_outpost_built = 11
events_outpost_abandoned = 10
events_settlement_fled = 1
events_peoples_met = 15
events_disposition_turned = 3
events_refugees_arrived = 2
events_settlement_mixed = 6
events_standing_changed = 4
events_people_expelled = 0
events_alliance_formed = 14
events_alliance_renewed = 6
events_alliance_lapsed = 0
events_alliance_broken = 2
events_alliance_betrayed = 1
events_ally_joined_war = 1
events_ally_refused = 4
events_ally_withdrew = 0
events_allied_battle = 0
events_trade_opened = 21
events_trade_broken = 4
events_spoils_shared = 1
events_spoils_withheld = 0
events_alliance_spurned = 0
events_mine_opened = 1
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 63
events_succession_disputed = 9
events_exiled = 5
events_reigned_at_end = 12
events_general_appointed = 7
events_battle_led = 17
events_fell_in_battle = 1
events_hero_rose = 1
events_monster_slain_by_hero = 1
events_hero_slain = 0
events_tower_founded = 4
events_book_written = 7
events_blight = 0
events_delving_deepened = 3
events_deep_woken = 0
events_deep_sealed = 0
events_hold_lost = 0
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 4
events_divine_curse = 2
events_divine_champion = 1
events_divine_monster = 2
events_divine_mark = 1
events_cult_founded = 2
events_cult_spread = 4
events_cult_adopted = 3
events_cult_suppressed = 0
events_tower_taken_up = 0
events_tower_abandoned = 2
events_artifact_made = 12
events_artifact_taken = 1
events_artifact_lost = 0
events_artifact_hoarded = 0
events_artifact_recovered = 1
events_artifact_buried = 1
events_artifact_corrupted = 0
events_bearer_corrupted = 0
events_artifact_cast_out = 0
events_tyranny = 0
events_vassal_submitted = 1
events_vassal_tribute = 3
events_vassal_joined_war = 0
events_vassal_refused = 0
events_vassal_rebelled = 0
events_vassal_freed = 0
events_vassal_absorbed = 0
events_overlord_defended = 0
civilizations = 12
civilizations_alive = 12
settlements = 99
settlements_standing = 84
regions_held = 27
census_rows = 1337
relations = 165
region_names = 6
beasts = 5
monster_kinds = 9
beast_populations = 648
monsters = 12
sites = 35
race_relations = 53
settlement_races = 183
figures = 79
books = 7
population = 169688
population_elf = 5427
population_goblin = 129831
population_dwarf = 10987
population_faerie = 6068
population_human = 6037
population_orc = 11338
settlements_standing_elf = 4
settlements_standing_goblin = 57
settlements_standing_dwarf = 4
settlements_standing_faerie = 11
settlements_standing_human = 3
settlements_standing_orc = 5
regions_held_elf = 1
regions_held_goblin = 17
regions_held_dwarf = 1
regions_held_faerie = 5
regions_held_human = 1
regions_held_orc = 2

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
4d86f26eaafb62e9069fa1276587453766bd1bc6f274cb10cda4c6a591fa5fd7

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v16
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
threshold = 41
events = 1017
shown = 250
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: The Fallen Wood (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Raeier (s60)
  peak regions: 2, 1675-2497
  peak population: 7422 in 2493
  settlements: 12 founded, 4 held at the end, 5 ruined
  wars: 0 declared, 7 defended; won 1, lost 5, drawn 1, open 0
  adversaries: 8
    The Warrens of Skruz-Snugg (c2): 4 wars, won 0, lost 3, drawn 1, open 0, 2498-4060; now at peace
    The Gnokkirk Horde (c3): 3 wars, won 1, lost 2, drawn 0, open 0, 2494-4059; now at peace
  events: 147
  fate: alive in 6000: 1 region, 4 settlements, population 5427
  milestones: 5
...
[present]
year: 6000
civilizations alive: 12 of 12
...
c11 The Bink-Zark Mob: 1 region, 1 settlement, population 4804
c12 The Nub-Slatch Mob: 1 region, 3 settlements, population 2272
regions: 51; held 27, free 24
settlements: 99; thriving 74, declining 10, ruined 15
settlement kinds: hamlet 2, village 29, town 60, city 0, fortress 8
largest settlement: Skozz Hole (s6), population 7921
ruins: 15
  s1 Vaenies in The Fallen Wood (rg34), then called Stagbarrow Tangle: ruined 3005, e154 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s2 Simi in The Fallen Wood (rg34): ruined 3006, e159 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s3 Naendnae in The Fallen Wood (rg34): ruined 3334, e257 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s4 Aethsor in The Fallen Wood (rg34): ruined 3336, e262 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s17 Skrink-Snib in The Mute Steppe (rg30): ruined 5052, e496 sacked by The Gnokkirk Horde (c3); last held by The Warrens of Skruz-Snugg (c2)
  s18 Grutch in The Fallen Steppe (rg24): ruined 5655, e675 sacked by The Gnokkirk Horde (c3); last held by The Skrab Mob (c8)
  s36 Skrob-Skax in The Steppes of Bones (rg7): ruined 2995, e140 overrun by Old Gagg (m6); last held by The Warrens of Skruz-Snugg (c2)
  s48 Nog in Skragbazz's Waste (rg37): ruined 3214, e217 overrun by Skragbazz (m7); last held by The Gnokkirk Horde (c3)
  s57 Samael in Samael's Fall (rg47): ruined 4059, e354 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s62 Tisiask in Briarbrake (rg13): ruined 5147, e555 abandoned after plague, survivors to Favaewhae Glade (s65); last held by The Liemouvie Ring (c5)
  s68 Sotwee Glade in Knight's Weir (rg41): ruined 5735, e789 abandoned after plague, survivors to Glaewie Glade (s64); last held by The Miaflie Court (c6)
  s69 Ashodwick in The Fallen Downs (rg40): ruined 5217, e589 sacked by The Gnokkirk Horde (c3); last held by The Duchy of Rudgor (c7)
  s79 Feeglia in Northeast Wood (rg12): ruined 5850, e860 abandoned for fear of Ug'murk (m12); last held by The Liemouvie Ring (c5)
  s81 Bontham in Wakecombe Wolds (rg17): ruined 5715, e767 sacked by The Warrens of Skruz-Snugg (c2); last held by The Duchy of Rudgor (c7)
  s88 Sleez-Skizz Hole in The Mute Steppe (rg30): ruined 5715, e764 overrun by The Dead of the Reaped Barrows (m11); last held by The Warrens of Skruz-Snugg (c2)
hidden refuges: 0 of 3 founded by flight
open wars: 1
  e956 The Gnokkirk Horde (c3) against The Warrens of Skruz-Snugg (c2) over The Mute Steppe (rg30), since 5978
standing claims: 7
  e446 4501 The Realm of Lecier (c1) on The Warrens of Skruz-Snugg (c2): Yewholt (rg39)
  e454 4776 The Realm of Lecier (c1) on The Gnokkirk Horde (c3): Samael's Fall (rg47), for Meiedell (s54)
  e649 5638 The Warband of Kal (c9) on The Skrab Mob (c8): The Fallen Steppe (rg24)
  e850 5838 The Gnokkirk Horde (c3) on The Warrens of Beenkgnazz (c10): The Fallen Downs (rg40)
  e862 5854 The Warrens of Beenkgnazz (c10) on The Gnokkirk Horde (c3): Gnarlmark (rg33)
  e925 5940 The Bink-Zark Mob (c11) on The Warrens of Beenkgnazz (c10): The Leas of Smoke (rg31)
  e933 5945 The Warrens of Beenkgnazz (c10) on The Bink-Zark Mob (c11): The Fallen Downs (rg40)
renamed regions: 6
  rg24: The Fallen Steppe since 5655, e677 after e675 sacked; formerly Wayfarer's Steppes (capital_sack)
  rg32: The Rout of Gnokkirk since 5706, e745 after e744 battle; formerly The Reaped Barrows (slaughter)
  rg34: The Fallen Wood since 3006, e161 after e159 sacked; formerly Stagbarrow Tangle (capital_sack)
  rg37: Skragbazz's Waste since 3214, e219 after e217 settlement_overrun; formerly Hailreach (ravage)
  rg40: The Fallen Downs since 5217, e594 after e589 sacked; formerly Whinfurrow Leas (capital_sack)
  rg47: Samael's Fall since 4059, e359 after e354 sacked; formerly Waneshaw (capital_sack)
[monsters]
monsters: 12; awake 0, asleep 1, slain 7, died 4
  m5 Ithaenelae the Pale: Dragon, asleep, lair Ithaenelae's Deep (si5) in North Peaks (rg14), since 2538 e92, raids 0, killed 0, hoard 0
  m11 The Dead of the Reaped Barrows: Undead, slain by The Gnokkirk Horde (c3), lair The Barrows of the Reaped Barrows (si32) in The Mute Steppe (rg30), since 5705 e743, raids 6, killed 794, hoard 0, ended 5745 e795
  m8 Mossback Drork-Bizz: Troll, slain by The Gnokkirk Horde (c3), lair The Den of Drork-Bizz (si10) in The Frozen Spires (rg23), since 3269 e233, raids 12, killed 998, hoard 160, ended 3417 e296
  and 9 more
[sites]
sites: 35; open 7; lairs 15, outposts 11, mines 1, towers 4, shrines 1, temples 3, sanctums 0
[peoples]
pairs: 15; met 15; hatred 3, wariness 8, friendship 4
  Elves and Goblins: wariness -400, met 2094 e31, turned 4801 e456 from hatred
  Elves and Humans: friendship 168, met 5036 e470, turned 5716 e774 from wariness
  Dwarves and Faeries: friendship 344, met 4226 e384, turned 5051 e493 from wariness
mixed: 2 settlements at E; refugees: 2 arrivals, 3272 people; expelled: 0 times, 0 people
[alliances]
alliances: 14 formed, 11 standing at E; ended: 0 lapsed, 2 broken, 0 spurned, 1 betrayed, 0 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2512-5041, against c1 The Realm of Lecier, e85; renewed 16; joined 1, refused 0; spoils 1 granted, 0 withheld; betrayed e476
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e391; renewed 11
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4359-E, by origin, e436; renewed 10
  c1 The Realm of Lecier and c6 The Miaflie Court: 4359-E, by origin, e437; renewed 10
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e504; renewed 6
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e520; renewed 6
  c2 The Warrens of Skruz-Snugg and c8 The Skrab Mob: 5226-E, in friendship, e597; renewed 5; joined 0, refused 1
  c3 The Gnokkirk Horde and c9 The Warband of Kal: 5646-E, in friendship, e659; renewed 2
  c2 The Warrens of Skruz-Snugg and c9 The Warband of Kal: 5665-E, in friendship, e690; renewed 2
  c2 The Warrens of Skruz-Snugg and c10 The Warrens of Beenkgnazz: 5904-E, in friendship, e903
  and 2 more
calls to arms: 1 joined (0 in defence, 1 in attack), 4 refused, 0 withdrew; wars with an ally: 1 of 16
spoils: 1 owed, 1 granted, 0 withheld; 607 people owed, 607 granted
largest bloc: 312 permille, c9 with c2, c3, c8 in 5666
trade: 21 opened, 17 standing at E; broken 4 (war 4, cooled 0, out of reach 0); arms sold 2
[vassalage]
vassalage: 1 submitted (1 after a war, 0 under threat), 1 standing at E; ended: 0 won in war, 0 by a truce, 0 at the overlord's fall, 0 by the overlord's submission, 0 by weakness, 0 released, 0 let go, 0 absorbed, 0 with the vassal's end
  c8 The Skrab Mob under c3 The Gnokkirk Horde: 5666-E, after a war, e694; tribute 3 times, 1158 people
calls: 0 joined (0 in defence, 0 in attack), 0 refused (0 excused); overlords came 0
rebellions: 0; won 0, truce 0, lost 0, open at E 0
[figures]
figures: 79; rulers 54, claimants 5, generals 6, heroes 1, casters 4, champions 1, prophets 1, smiths 7; alive at the end 15
  f9 Innres: general of The Realm of Lecier (c1), Elven, 2648-3459; 5 battles led, 0 won; died 3459 e310
  f31 Simie: caster of The Liemouvie Ring (c5), Faerie, 4780-5180; 2 books; died 5180 e570
  f26 Thror: caster of The Hold of Girinnam (c4), Dwarven, 4096-4451; 2 books; died 4451 e445
  f29 Skeedrazz: general of The Warrens of Skruz-Snugg (c2), Goblin, 5023-5052; 3 battles led, 1 won; fell in battle 5052 e497 in The Mute Steppe (rg30)
  f42 Grug-Snink the Old: ruler of The Gnokkirk Horde (c3), Goblin, 5635-5667, reigned 5646-5667 (grasping); 1 war declared, 1 won; died 5667 e695
  f56 Hairn Ogrebane: hero of The Hold of Girinnam (c4), Dwarven, 5778-E; slew Ug'murk (m12); alive
  and 73 more
books: 7
[pantheon]
gods: 15; acts: 10 (bless 4, curse 2, champion 1, monster 2, mark 1); flares: 2
  g11 Naenmi the Lamp of the Wise (good, lore): acts 3 (bless 2, mark 1); cult fa2 The Silver Ring of Naenmi
  g14 Teackhear the Shield of Battles (neutral, war): acts 3 (bless 2, champion 1)
  g15 Gededus the Hunter in the Green (neutral, wild): acts 2 (monster 2)
  g1 Esis the Maker of Elves (good, creation): acts 1 (curse 1); cult fa1 The Teeth of Esis
  g12 Iere the Keeper of Oaths (good, oaths): acts 1 (curse 1)
[cults]
cults: 2 (present 2, hidden 0, ended 0)
  fa1 The Teeth of Esis, of g1 Esis: founded 3406 e290 by f15 Kuskonk at si13 The Bone-House of Esis in s6 Skozz Hole; in c2 The Warrens of Skruz-Snugg; faith of c2 The Warrens of Skruz-Snugg since 3452; present
  fa2 The Silver Ring of Naenmi, of g11 Naenmi: founded 5103 e543 by f31 Simie at si24 The Moon-Glade of Naenmi in s62 Tisiask; in c5 The Liemouvie Ring, c6 The Miaflie Court, c4 The Hold of Girinnam, c1 The Realm of Lecier, c7 The Duchy of Rudgor; faith of c5 The Liemouvie Ring since 5134, c4 The Hold of Girinnam since 5261; present
[artifacts]
artifacts: 12 (kept 5, borne 2, hoarded 0, lost 0, buried 1, enshrined 4); made by smiths 7 (for other realms 0), casters 3, gods 2; of deep iron 0; changed hands 1; evil 0, rulers corrupted 0, bearers corrupted 0, cast out 0, dark deeds 0
  ar1 Glosthi, a hammer: made 2494 e69 by f5 Thievaerae of c1 The Realm of Lecier for c1 The Realm of Lecier; buried with f9 Innres in rg47 Samael's Fall since 3459 e311
  ar4 Khoukna's Rune-Staff, a staff: made 4285 e411 by f26 Thror of c4 The Hold of Girinnam at si16 The Rune-Tower of Thror for c4 The Hold of Girinnam; at si16 The Rune-Tower of Thror since 4451 e445
  ar6 Damwuck, a staff: made 5048 e486 by f32 Hemgent of c7 The Duchy of Rudgor at si20 The Tower of Hemgent for c7 The Duchy of Rudgor; at si20 The Tower of Hemgent since 5086 e533
  ar7 Wynflie, a staff: made 5074 e524 by f31 Simie of c5 The Liemouvie Ring at si17 Simie's Moonspire for c5 The Liemouvie Ring; at si17 Simie's Moonspire since 5180 e570
  ar3 Sleet-Snuzz, an idol: made 3406 e291 by g1 Esis at si13 The Bone-House of Esis for c2 The Warrens of Skruz-Snugg; at si13 The Bone-House of Esis since 3406 e291
  ar10 The Black Sword of Keeb, a sword: made 5691 e719 by f47 Snagg-Skox of c2 The Warrens of Skruz-Snugg for c2 The Warrens of Skruz-Snugg; borne by f67 Gotchskik Chosen of Teackhear of c2 The Warrens of Skruz-Snugg since 5993 e1003
  ar12 Snirkgrig, a hauberk: made 5993 e1004 by g14 Teackhear for c2 The Warrens of Skruz-Snugg; borne by f67 Gotchskik Chosen of Teackhear of c2 The Warrens of Skruz-Snugg since 5993 e1004
  ar5 Kok, a hauberk: made 5041 e479 by f30 Keenk of c2 The Warrens of Skruz-Snugg for c2 The Warrens of Skruz-Snugg; kept by c2 The Warrens of Skruz-Snugg at s6 Skozz Hole since 5742 e794
  and 4 more
```

The summary of this world is 703 lines: the ages, a chronicle of the 250 most notable of its 1,017 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 2,000 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

