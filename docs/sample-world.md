# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.33.0 (schema 15, history report format v14). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v2
[meta]
content_hash = 4b12826caa64b09a82049686063159b13bccc8b365d7fef09dd7fe0978f4b381
format = the-unmapped-world
generator_version = 0.33.0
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
schema_version = 15
seed = 15629206466951235176
seed_phrase = the unmapped
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history
[tables]
age = 6
artifact = 15
artifact_holding = 33
artifact_kind = 15
beast = 5
beast_population = 653
biome = 12
book = 7
civilization = 12
climate = 1
culture = 6
event = 1031
event_cause = 849
event_kind = 120
event_kind_role = 309
event_kind_value = 140
event_participant = 2324
event_value = 1613
faction = 4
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
race_relation = 58
region = 51
region_biome = 255
region_border = 126
region_control = 41
region_name = 6
relation = 177
settlement = 98
settlement_census = 1316
settlement_race = 194
site = 37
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
events = 1031
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 6
events_colony_founded = 87
events_became_village = 15
events_became_town = 61
events_became_city = 0
events_settlement_dwindled = 2
events_famine = 45
events_plague = 0
events_plague_spread = 83
events_succession_crisis = 18
events_civ_seceded = 4
events_settlement_abandoned = 1
events_capital_moved = 15
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 32
events_war_declared = 17
events_battle = 32
events_battle_at_pass = 0
events_siege = 42
events_sacked = 10
events_settlement_captured = 9
events_peace = 4
events_truce = 4
events_region_ceded = 3
events_civ_conquered = 1
events_settlement_abandoned_to = 2
events_refugees_settled = 3
events_tribute = 3
events_war_won = 6
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 89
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
events_monster_raid = 40
events_settlement_overrun = 2
events_monster_slain = 7
events_monster_driven_off = 0
events_monster_died = 4
events_beasts_bold = 1
events_outpost_built = 12
events_outpost_abandoned = 10
events_settlement_fled = 1
events_peoples_met = 15
events_disposition_turned = 4
events_refugees_arrived = 1
events_settlement_mixed = 9
events_standing_changed = 3
events_people_expelled = 0
events_alliance_formed = 15
events_alliance_renewed = 6
events_alliance_lapsed = 0
events_alliance_broken = 1
events_alliance_betrayed = 1
events_ally_joined_war = 5
events_ally_refused = 2
events_ally_withdrew = 1
events_allied_battle = 1
events_trade_opened = 20
events_trade_broken = 6
events_spoils_shared = 1
events_spoils_withheld = 0
events_alliance_spurned = 0
events_mine_opened = 1
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 64
events_succession_disputed = 8
events_exiled = 4
events_reigned_at_end = 10
events_general_appointed = 9
events_battle_led = 31
events_fell_in_battle = 1
events_hero_rose = 0
events_monster_slain_by_hero = 0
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
events_divine_bless = 5
events_divine_curse = 3
events_divine_champion = 1
events_divine_monster = 2
events_divine_mark = 1
events_cult_founded = 4
events_cult_spread = 6
events_cult_adopted = 3
events_cult_suppressed = 0
events_tower_taken_up = 0
events_tower_abandoned = 2
events_artifact_made = 15
events_artifact_taken = 4
events_artifact_lost = 0
events_artifact_hoarded = 0
events_artifact_recovered = 1
events_artifact_buried = 2
events_artifact_corrupted = 1
events_bearer_corrupted = 0
events_artifact_cast_out = 0
events_tyranny = 0
civilizations = 12
civilizations_alive = 11
settlements = 98
settlements_standing = 83
regions_held = 27
census_rows = 1316
relations = 177
region_names = 6
beasts = 5
monster_kinds = 9
beast_populations = 653
monsters = 12
sites = 37
race_relations = 58
settlement_races = 194
figures = 79
books = 7
population = 154193
population_elf = 4983
population_goblin = 101599
population_dwarf = 10987
population_faerie = 6026
population_human = 15858
population_orc = 14740
settlements_standing_elf = 4
settlements_standing_goblin = 49
settlements_standing_dwarf = 4
settlements_standing_faerie = 11
settlements_standing_human = 8
settlements_standing_orc = 7
regions_held_elf = 1
regions_held_goblin = 15
regions_held_dwarf = 1
regions_held_faerie = 5
regions_held_human = 2
regions_held_orc = 3

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
dbe05d3548032e4477d9f3565077d3e4ec28669525d03b850529e6609f32d6a1

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v14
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
events = 1031
shown = 235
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
  adversaries: 11
    The Warrens of Skruz-Snugg (c2): 4 wars, won 0, lost 3, drawn 1, open 0, 2498-4060; now at peace
    The Gnokkirk Horde (c3): 3 wars, won 1, lost 2, drawn 0, open 0, 2494-4059; now at peace
  events: 150
  fate: alive in 6000: 1 region, 4 settlements, population 4983
  milestones: 5
...
[present]
year: 6000
civilizations alive: 11 of 12
...
c11 The Bink-Zark Mob: 4 regions, 7 settlements, population 11549
c12 The Uuld'grakh Horde: 1 region, 4 settlements, population 6775
regions: 51; held 27, free 24
settlements: 98; thriving 72, declining 11, ruined 15
settlement kinds: hamlet 1, village 28, town 61, city 0, fortress 8
largest settlement: Skozz Hole (s6), population 7985
ruins: 15
  s1 Vaenies in The Fallen Wood (rg34), then called Stagbarrow Tangle: ruined 3005, e154 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s2 Simi in The Fallen Wood (rg34): ruined 3006, e159 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s3 Naendnae in The Fallen Wood (rg34): ruined 3334, e257 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s4 Aethsor in The Fallen Wood (rg34): ruined 3336, e262 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s16 Slug in The Ashes of Slug (rg44): ruined 5706, e786 sacked by The Warrens of Skruz-Snugg (c2); last held by The Gnokkirk Horde (c3)
  s17 Skrink-Snib in The Mute Steppe (rg30): ruined 5052, e496 sacked by The Gnokkirk Horde (c3); last held by The Warrens of Skruz-Snugg (c2)
  s18 Grutch in The Fallen Steppe (rg24): ruined 5655, e675 sacked by The Gnokkirk Horde (c3); last held by The Skrab Mob (c8)
  s31 Gneezkeezz in Hound's Wolds (rg25): ruined 5961, e962 sacked by The Duchy of Rudgor (c7); last held by The Warrens of Skruz-Snugg (c2)
  s36 Skrob-Skax in The Steppes of Bones (rg7): ruined 2995, e140 overrun by Old Gagg (m6); last held by The Warrens of Skruz-Snugg (c2)
  s48 Nog in Skragbazz's Waste (rg37): ruined 3214, e217 overrun by Skragbazz (m7); last held by The Gnokkirk Horde (c3)
  s57 Samael in Samael's Fall (rg47): ruined 4059, e354 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s62 Tisiask in Briarbrake (rg13): ruined 5147, e555 abandoned after plague, survivors to Favaewhae Glade (s65); last held by The Liemouvie Ring (c5)
  s68 Sotwee Glade in Knight's Weir (rg41): ruined 5735, e814 abandoned after plague, survivors to Glaewie Glade (s64); last held by The Miaflie Court (c6)
  s69 Ashodwick in The Fallen Downs (rg40): ruined 5217, e589 sacked by The Gnokkirk Horde (c3); last held by The Duchy of Rudgor (c7)
  s79 Feeglia in Northeast Wood (rg12): ruined 5850, e876 abandoned for fear of Ug'murk (m12); last held by The Liemouvie Ring (c5)
hidden refuges: 0 of 3 founded by flight
open wars: 1
  e992 The Gnokkirk Horde (c3) against The Warrens of Skruz-Snugg (c2) over The Mute Steppe (rg30), since 5978
standing claims: 5
  e446 4501 The Realm of Lecier (c1) on The Warrens of Skruz-Snugg (c2): Yewholt (rg39)
  e454 4776 The Realm of Lecier (c1) on The Gnokkirk Horde (c3): Samael's Fall (rg47), for Meiedell (s54)
  e868 5838 The Gnokkirk Horde (c3) on The Warrens of Beenkgnazz (c10): The Grieving Edge (rg45)
  e878 5852 The Warrens of Beenkgnazz (c10) on The Gnokkirk Horde (c3): Ragsike Leas (rg42)
  e890 5870 The Warband of Kal (c9) on The Gnokkirk Horde (c3): Skragbazz's Waste (rg37)
renamed regions: 6
  rg24: The Fallen Steppe since 5655, e677 after e675 sacked; formerly Wayfarer's Steppes
  rg34: The Fallen Wood since 3006, e161 after e159 sacked; formerly Stagbarrow Tangle
  rg37: Skragbazz's Waste since 3214, e219 after e217 settlement_overrun; formerly Hailreach
  rg40: The Fallen Downs since 5217, e594 after e589 sacked; formerly Whinfurrow Leas
  rg44: The Ashes of Slug since 5706, e788 after e786 sacked; formerly South Downs
  rg47: Samael's Fall since 4059, e359 after e354 sacked; formerly Waneshaw
[monsters]
monsters: 12; awake 0, asleep 1, slain 7, died 4
  m5 Ithaenelae the Pale: Dragon, asleep, lair Ithaenelae's Deep (si5) in North Peaks (rg14), since 2538 e92, raids 0, killed 0, hoard 0
  m8 Mossback Drork-Bizz: Troll, slain by The Gnokkirk Horde (c3), lair The Den of Drork-Bizz (si10) in The Frozen Spires (rg23), since 3269 e233, raids 12, killed 998, hoard 160, ended 3417 e296
  m6 Old Gagg: Troll, slain by The Warrens of Skruz-Snugg (c2), lair Gagg's Hollow (si7) in The Steppes of Bones (rg7), since 2994 e138, raids 8, killed 466, hoard 75, ended 5692 e755
  and 9 more
[sites]
sites: 37; open 10; lairs 14, outposts 12, mines 1, towers 4, shrines 1, temples 5, sanctums 0
[peoples]
pairs: 15; met 15; hatred 4, wariness 7, friendship 4
  Elves and Goblins: hatred -529, met 2094 e31, turned 5972 e985 from wariness
  Elves and Humans: friendship 253, met 5036 e470, turned 5725 e809 from wariness
  Dwarves and Faeries: friendship 344, met 4226 e384, turned 5051 e493 from wariness
mixed: 5 settlements at E; refugees: 1 arrival, 269 people; expelled: 0 times, 0 people
[alliances]
alliances: 15 formed, 12 standing at E; ended: 0 lapsed, 1 broken, 0 spurned, 1 betrayed, 1 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2512-5041, against c1 The Realm of Lecier, e85; renewed 16; joined 1, refused 0; spoils 1 granted, 0 withheld; betrayed e476
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e391; renewed 11
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4359-E, by origin, e436; renewed 10; joined 1, refused 0
  c1 The Realm of Lecier and c6 The Miaflie Court: 4359-E, by origin, e437; renewed 10
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e504; renewed 6
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e520; renewed 6
  c3 The Gnokkirk Horde and c9 The Warband of Kal: 5646-E, in friendship, e659; renewed 2
  c2 The Warrens of Skruz-Snugg and c9 The Warband of Kal: 5665-E, in friendship, e690; renewed 2
  c1 The Realm of Lecier and c7 The Duchy of Rudgor: 5711-E, against c2 The Warrens of Skruz-Snugg, e791; renewed 1; joined 1, refused 0
  c2 The Warrens of Skruz-Snugg and c10 The Warrens of Beenkgnazz: 5904-E, in friendship, e907
  and 3 more
calls to arms: 5 joined (4 in defence, 1 in attack), 2 refused, 1 withdrew; wars with an ally: 5 of 17
spoils: 1 owed, 1 granted, 0 withheld; 607 people owed, 607 granted
largest bloc: 312 permille, c9 with c2, c3 in 5691
trade: 20 opened, 13 standing at E; broken 6 (war 6, cooled 0, out of reach 0); arms sold 2
[figures]
figures: 79; rulers 52, claimants 4, generals 9, heroes 0, casters 4, champions 1, prophets 2, smiths 7; alive at the end 13
  f45 Azum'ugush the Unbeaten: general of The Warband of Kal (c9), Orcish, 5646-5704; 7 battles led, 7 won; died 5704 e776
  f9 Innres: general of The Realm of Lecier (c1), Elven, 2648-3459; 5 battles led, 0 won; died 3459 e310
  f31 Simie: caster of The Liemouvie Ring (c5), Faerie, 4780-5180; 2 books; died 5180 e570
  f63 Bruld: general of The Duchy of Rudgor (c7), Human, 5933-5995; 6 battles led, 4 won; died 5995 e1017
  f26 Thror: caster of The Hold of Girinnam (c4), Dwarven, 4096-4451; 2 books; died 4451 e445
  f61 Thuug: ruler of The Warband of Kal (c9), Orcish, 5923-5970, reigned 5946-5970 (warlike); died 5970 e981
  and 73 more
books: 7
[pantheon]
gods: 15; acts: 12 (bless 5, curse 3, champion 1, monster 2, mark 1); flares: 2
  g14 Teackhear the Shield of Battles (neutral, war): acts 4 (bless 3, champion 1); cult fa3 The Teeth of Teackhear
  g11 Naenmi the Lamp of the Wise (good, lore): acts 2 (bless 1, mark 1); cult fa2 The Silver Ring of Naenmi
  g15 Gededus the Hunter in the Green (neutral, wild): acts 2 (monster 2)
  g1 Esis the Maker of Elves (good, creation): acts 1 (curse 1); cult fa1 The Teeth of Esis
  g2 Slatbeex the Maker of Goblins (evil, creation): acts 1 (curse 1)
  g7 Azuzold the Red Banner (evil, war): acts 1 (bless 1); cult fa4 The Blood of Azuzold
  g12 Iere the Keeper of Oaths (good, oaths): acts 1 (curse 1)
[cults]
cults: 4 (present 4, hidden 0, ended 0)
  fa1 The Teeth of Esis, of g1 Esis: founded 3406 e290 by f15 Kuskonk at si13 The Bone-House of Esis in s6 Skozz Hole; in c2 The Warrens of Skruz-Snugg; faith of c2 The Warrens of Skruz-Snugg since 3452; present
  fa2 The Silver Ring of Naenmi, of g11 Naenmi: founded 5103 e543 by f31 Simie at si24 The Moon-Glade of Naenmi in s62 Tisiask; in c5 The Liemouvie Ring, c6 The Miaflie Court, c4 The Hold of Girinnam, c1 The Realm of Lecier, c7 The Duchy of Rudgor; faith of c5 The Liemouvie Ring since 5134, c4 The Hold of Girinnam since 5261; present
  fa3 The Teeth of Teackhear, of g14 Teackhear: founded 5783 e839 by f53 Gniskot at si33 The Pit of Teackhear in s52 Gizz Hole; in c3 The Gnokkirk Horde, c9 The Warband of Kal; present
  fa4 The Blood of Azuzold, of g7 Azuzold: founded 5963 e970 by f61 Thuug at si36 The Blood-Hall of Azuzold in s84 Azosh Fort; in c9 The Warband of Kal, c10 The Warrens of Beenkgnazz; present
[artifacts]
artifacts: 15 (kept 5, borne 3, hoarded 0, lost 0, buried 2, enshrined 5); made by smiths 7 (for other realms 0), casters 4, gods 4; of deep iron 0; changed hands 4; evil 2, rulers corrupted 1, bearers corrupted 0, cast out 0, dark deeds 1
  ar11 The Red Sword of Ald'shol, a sword: made 5705 e783 by g2 Slatbeex for c9 The Warband of Kal; kept by c9 The Warband of Kal at s84 Azosh Fort since 5705 e783; evil, corrupted 1
  ar14 The Red Shield of Thal, a shield: made 5962 e968 by g7 Azuzold for c9 The Warband of Kal; kept by c9 The Warband of Kal at s84 Azosh Fort since 5962 e968; evil
  ar2 Goggsnuk, a hammer: made 3214 e218 by f10 Skrag of c3 The Gnokkirk Horde for c3 The Gnokkirk Horde; buried with f51 Slorkskrot in rg8 Mason's Steppes since 5741 e817
  ar1 Glosthi, a hammer: made 2494 e69 by f5 Thievaerae of c1 The Realm of Lecier for c1 The Realm of Lecier; buried with f9 Innres in rg47 Samael's Fall since 3459 e311
  ar4 Khoukna's Rune-Staff, a staff: made 4285 e411 by f26 Thror of c4 The Hold of Girinnam at si16 The Rune-Tower of Thror for c4 The Hold of Girinnam; at si16 The Rune-Tower of Thror since 4451 e445
  ar6 Damwuck, a staff: made 5048 e486 by f32 Hemgent of c7 The Duchy of Rudgor at si20 The Tower of Hemgent for c7 The Duchy of Rudgor; at si20 The Tower of Hemgent since 5086 e533
  ar7 Wynflie, a staff: made 5074 e524 by f31 Simie of c5 The Liemouvie Ring at si17 Simie's Moonspire for c5 The Liemouvie Ring; at si17 Simie's Moonspire since 5180 e570
  ar12 The Moon-Orb of Miaskmie, an orb: made 5748 e820 by f52 Whaetiefli the Learned of c5 The Liemouvie Ring at si31 Whaetiefli's Moonspire for c5 The Liemouvie Ring; at si31 Whaetiefli's Moonspire since 5946 e941
  and 7 more
```

The summary of this world is 681 lines: the ages, a chronicle of the 235 most notable of its 1,031 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 2,000 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

