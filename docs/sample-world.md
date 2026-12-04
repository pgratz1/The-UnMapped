# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.36.0 (schema 17, history report format v17). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v2
[meta]
content_hash = 45dc378e71314749089fd1befd6b513e627f0a58c4b0e14583b9996459419d6a
format = the-unmapped-world
generator_version = 0.36.0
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
schema_version = 17
seed = 15629206466951235176
seed_phrase = the unmapped
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history
[tables]
age = 6
artifact = 8
artifact_holding = 19
artifact_kind = 15
beast = 5
beast_population = 671
biome = 12
book = 6
civilization = 10
climate = 1
culture = 6
event = 1064
event_cause = 908
event_kind = 131
event_kind_role = 343
event_kind_value = 164
event_participant = 2493
event_value = 1652
faction = 5
figure = 87
god = 15
layer = 19
meta = 17
monster = 11
monster_kind = 9
pass = 3
phase = 24
race = 6
race_biome = 48
race_relation = 60
region = 51
region_biome = 255
region_border = 126
region_control = 48
region_name = 3
relation = 201
settlement = 101
settlement_census = 1320
settlement_race = 207
site = 36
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
events = 1064
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 6
events_colony_founded = 91
events_became_village = 17
events_became_town = 61
events_became_city = 2
events_settlement_dwindled = 5
events_famine = 49
events_plague = 0
events_plague_spread = 67
events_succession_crisis = 13
events_civ_seceded = 2
events_settlement_abandoned = 1
events_capital_moved = 10
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 42
events_war_declared = 20
events_battle = 19
events_battle_at_pass = 0
events_siege = 40
events_sacked = 12
events_settlement_captured = 5
events_peace = 7
events_truce = 2
events_region_ceded = 10
events_civ_conquered = 0
events_settlement_abandoned_to = 2
events_refugees_settled = 2
events_tribute = 3
events_war_won = 10
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 79
events_quiet_stretch = 11
events_claim_settlements = 0
events_settlements_ceded = 0
events_claim_dropped = 1
events_refuge_hidden = 2
events_region_renamed = 3
events_monster_appeared = 8
events_undead_rose = 1
events_monster_woke = 3
events_monster_slept = 8
events_monster_raid = 46
events_settlement_overrun = 3
events_monster_slain = 5
events_monster_driven_off = 0
events_monster_died = 4
events_beasts_bold = 3
events_outpost_built = 8
events_outpost_abandoned = 5
events_settlement_fled = 1
events_peoples_met = 15
events_disposition_turned = 4
events_refugees_arrived = 6
events_settlement_mixed = 15
events_standing_changed = 1
events_people_expelled = 2
events_alliance_formed = 14
events_alliance_renewed = 7
events_alliance_lapsed = 0
events_alliance_broken = 0
events_alliance_betrayed = 2
events_ally_joined_war = 5
events_ally_refused = 3
events_ally_withdrew = 0
events_allied_battle = 5
events_trade_opened = 15
events_trade_broken = 4
events_spoils_shared = 2
events_spoils_withheld = 0
events_alliance_spurned = 0
events_mine_opened = 1
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 73
events_succession_disputed = 6
events_exiled = 4
events_reigned_at_end = 10
events_general_appointed = 18
events_battle_led = 45
events_fell_in_battle = 3
events_hero_rose = 2
events_monster_slain_by_hero = 1
events_hero_slain = 0
events_tower_founded = 4
events_book_written = 6
events_blight = 0
events_delving_deepened = 3
events_deep_woken = 0
events_deep_sealed = 0
events_hold_lost = 0
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 4
events_divine_curse = 5
events_divine_champion = 0
events_divine_monster = 2
events_divine_mark = 3
events_cult_founded = 5
events_cult_spread = 19
events_cult_adopted = 4
events_cult_suppressed = 4
events_tower_taken_up = 0
events_tower_abandoned = 3
events_artifact_made = 8
events_artifact_taken = 2
events_artifact_lost = 0
events_artifact_hoarded = 0
events_artifact_recovered = 0
events_artifact_buried = 1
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
events_faith_changed = 1
events_cult_uncovered = 0
civilizations = 10
civilizations_alive = 10
settlements = 101
settlements_standing = 83
regions_held = 26
census_rows = 1320
relations = 201
region_names = 3
beasts = 5
monster_kinds = 9
beast_populations = 671
monsters = 11
sites = 36
race_relations = 60
settlement_races = 207
figures = 87
books = 6
population = 201654
population_elf = 4747
population_goblin = 109200
population_dwarf = 10987
population_faerie = 5840
population_human = 64657
population_orc = 6223
settlements_standing_elf = 4
settlements_standing_goblin = 51
settlements_standing_dwarf = 4
settlements_standing_faerie = 9
settlements_standing_human = 13
settlements_standing_orc = 2
regions_held_elf = 1
regions_held_goblin = 13
regions_held_dwarf = 1
regions_held_faerie = 4
regions_held_human = 6
regions_held_orc = 1

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
87c38a037773c88ae6144d95ea03bb5c520807723d76009afafabbdecfebd7a8

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v17
level = summary
...
[ages]
a1 The Age of Elves: 0-2093, 2094 years; Elves (ra1) made by Esis (g1, good); 1 civilization founded: 1 at the awakening, 0 by secession
a2 The Age of Goblins: 2094-3326, 1233 years; Goblins (ra2) made by Slatbeex (g2, evil); 2 civilizations founded: 2 at the awakening, 0 by secession
a3 The Age of Dwarves: 3327-4225, 899 years; Dwarves (ra3) made by Nukgarin (g3, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a4 The Age of Faeries: 4226-5035, 810 years; Faeries (ra4) made by Sofosh (g4, good); 2 civilizations founded: 2 at the awakening, 0 by secession
a5 The Age of Humans: 5036-5637, 602 years; Humans (ra5) made by Birdsten (g5, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a6 The Age of Orcs: 5638-5999, 362 years; Orcs (ra6) made by Uul'duk (g6, evil); 3 civilizations founded: 1 at the awakening, 2 by secession
[chronicle]
threshold = 46
events = 1064
shown = 246
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: The Fallen Wood (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Ithoithirdell (s56)
  peak regions: 3, 4936-5151
  peak population: 7766 in 4936
  settlements: 15 founded, 4 held at the end, 8 ruined
  wars: 0 declared, 13 defended; won 3, lost 8, drawn 2, open 0
  adversaries: 18
    The Warrens of Skruz-Snugg (c2): 7 wars, won 2, lost 3, drawn 2, open 0, 2498-5646; now at peace
    The Gnokkirk Horde (c3): 6 wars, won 1, lost 5, drawn 0, open 0, 2494-5152; now at peace
  events: 263
  fate: alive in 6000: 1 region, 4 settlements, population 4747
  milestones: 8
...
[present]
year: 6000
civilizations alive: 10 of 10
...
c10 The Warrens of Beenkgnazz: 2 regions, 8 settlements, population 18563
regions: 51; held 26, free 25
settlements: 101; thriving 77, declining 6, ruined 18
settlement kinds: hamlet 4, village 26, town 61, city 2, fortress 8
largest settlement: Stomstead (s77), population 12444
ruins: 18
  s1 Vaenies in The Fallen Wood (rg34), then called Stagbarrow Tangle: ruined 3005, e154 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s2 Simi in The Fallen Wood (rg34): ruined 3006, e159 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s3 Naendnae in The Fallen Wood (rg34): ruined 3334, e257 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s4 Aethsor in The Fallen Wood (rg34): ruined 3336, e262 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s36 Skrob-Skax in The Steppes of Bones (rg7): ruined 2995, e140 overrun by Old Gagg (m6); last held by The Warrens of Skruz-Snugg (c2)
  s37 Guggsnag Hole in The Mute Steppe (rg30): ruined 5150, e643 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s48 Nog in Skragbazz's Waste (rg37): ruined 3214, e217 overrun by Skragbazz (m7); last held by The Gnokkirk Horde (c3)
  s54 Meiedell in The Ashes of Meiedell (rg47): ruined 4062, e351 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s57 Samael in The Ashes of Meiedell (rg47): ruined 4068, e363 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s73 Lilvi in The Mute Steppe (rg30): ruined 5152, e650 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s87 Mosolo Glade in Birchbrake (rg16): ruined 5874, e910 abandoned for fear of Ugalzakh the Gaunt (m11); last held by The Liemouvie Ring (c5)
  s91 Uragh'zaal Fort in Gauntbank Plains (rg26): ruined 5875, e916 sacked by The Duchy of Rudgor (c7); last held by The Warband of Uuld'thu (c8)
  s93 Flysaflo Glade in Northeast Wood (rg12): ruined 5843, e875 overrun by Ugalzakh the Gaunt (m11); last held by The Liemouvie Ring (c5)
  and 5 more
hidden refuges: 0 of 1 founded by flight
open wars: 0
standing claims: 7
  e660 5160 The Duchy of Rudgor (c7) on The Realm of Lecier (c1): The Ashes of Meiedell (rg47)
  e720 5638 The Warband of Uuld'thu (c8) on The Gnokkirk Horde (c3): Gnarlmark (rg33)
  e857 5818 The Gnokkirk Horde (c3) on The Skradreeg Horde (c9): Yewholt (rg39)
  e890 5859 The Skradreeg Horde (c9) on The Gnokkirk Horde (c3): Gnarlmark (rg33)
  e946 5885 The Skradreeg Horde (c9) on The Duchy of Rudgor (c7): The Leas of Smoke (rg31)
  e979 5921 The Realm of Lecier (c1) on The Warrens of Skruz-Snugg (c2): The Sleeping Weald (rg48)
  e1006 5947 The Duchy of Rudgor (c7) on The Skradreeg Horde (c9): Yewholt (rg39)
renamed regions: 3
  rg34: The Fallen Wood since 3006, e161 after e159 sacked; formerly Stagbarrow Tangle (capital_sack)
  rg37: Skragbazz's Waste since 3214, e219 after e217 settlement_overrun; formerly Hailreach (ravage)
  rg47: The Ashes of Meiedell since 4062, e353 after e351 sacked; formerly Waneshaw (capital_sack)
[monsters]
monsters: 11; awake 0, asleep 1, slain 6, died 4
  m5 Ithaenelae the Pale: Dragon, asleep, lair Ithaenelae's Deep (si5) in North Peaks (rg14), since 2538 e92, raids 0, killed 0, hoard 0
  m11 Ugalzakh the Gaunt: Ogre, slain by Gleefia Ogrebane (f65) of The Liemouvie Ring (c5), lair Ugalzakh's Larder (si33) in Northeast Wood (rg12), since 5841 e871, raids 6, killed 117, hoard 7, ended 5874 e911
  m8 Mossback Drork-Bizz: Troll, slain by The Gnokkirk Horde (c3), lair The Den of Drork-Bizz (si10) in The Frozen Spires (rg23), since 3269 e233, raids 12, killed 998, hoard 160, ended 3417 e296
  and 8 more
[sites]
sites: 36; open 13; lairs 14, outposts 8, mines 1, towers 4, shrines 3, temples 6, sanctums 0
[peoples]
pairs: 15; met 15; hatred 4, wariness 7, friendship 4
  Elves and Humans: friendship 341, met 5036 e557, turned 5436 e704 from wariness
  Goblins and Humans: wariness 43, met 5036 e558, turned 5879 e931 from friendship
  Dwarves and Faeries: friendship 348, met 4226 e394, turned 5026 e552 from wariness
mixed: 7 settlements at E; refugees: 6 arrivals, 1816 people; expelled: 2 times, 1072 people
[alliances]
alliances: 14 formed, 12 standing at E; ended: 0 lapsed, 0 broken, 0 spurned, 2 betrayed, 0 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2512-4921, against c1 The Realm of Lecier, e85; renewed 16; joined 1, refused 0; spoils 1 granted, 0 withheld; betrayed e513
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4226-E, by origin, e387; renewed 11
  c1 The Realm of Lecier and c6 The Miaflie Court: 4226-E, by origin, e388; renewed 11
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e400; renewed 11
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 4941-E, after trade, e542; renewed 7
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e572; renewed 6
  c3 The Gnokkirk Horde and c7 The Duchy of Rudgor: 5172-5879, against c1 The Realm of Lecier, e662; renewed 4; joined 0, refused 1; betrayed e925
  c2 The Warrens of Skruz-Snugg and c7 The Duchy of Rudgor: 5184-E, against c1 The Realm of Lecier, e670; renewed 5; joined 0, refused 1
  c2 The Warrens of Skruz-Snugg and c8 The Warband of Uuld'thu: 5639-E, in friendship, e727; renewed 2; joined 2, refused 0
  c1 The Realm of Lecier and c7 The Duchy of Rudgor: 5648-E, after trade, e741; renewed 2; joined 2, refused 0; spoils 1 granted, 0 withheld
  and 4 more
calls to arms: 5 joined (3 in defence, 2 in attack), 3 refused, 0 withdrew; wars with an ally: 5 of 20
spoils: 2 owed, 2 granted, 0 withheld; 693 people owed, 693 granted
largest bloc: 390 permille, c7 with c1, c2, c3 in 5764
trade: 15 opened, 11 standing at E; broken 4 (war 3, cooled 0, out of reach 1); arms sold 2
[vassalage]
vassalage: none
[figures]
figures: 87; rulers 52, claimants 4, generals 18, heroes 2, casters 4, champions 0, prophets 3, smiths 4; alive at the end 11
  f20 Maellglo: general of The Realm of Lecier (c1), Elven, 3819-4376; 7 battles led, 4 won; died 4376 e463
  f9 Innres: general of The Realm of Lecier (c1), Elven, 2648-3459; 5 battles led, 0 won; died 3459 e310
  f37 Vify: caster of The Liemouvie Ring (c5), Faerie, 4817-5236; 2 books; died 5236 e683
  f68 Kozz: general of The Gnokkirk Horde (c3), Goblin, 5860-5889; 4 battles led, 1 won; fell in battle 5889 e950 in The Mute Steppe (rg30)
  f67 Gotchskik the Faithless: ruler of The Gnokkirk Horde (c3), Goblin, 5857-5886, reigned 5868-5886 (warlike); 1 war declared; died 5886 e948
  f65 Gleefia Ogrebane: hero of The Liemouvie Ring (c5), Faerie, 5764-E; slew Ugalzakh the Gaunt (m11); alive
  and 81 more
books: 6
[pantheon]
gods: 15; acts: 14 (bless 4, curse 5, champion 0, monster 2, mark 3); flares: 2
  g14 Teackhear the Shield of Battles (neutral, war): acts 5 (bless 3, mark 2); cult fa4 The Grovellers of Teackhear
  g1 Esis the Maker of Elves (good, creation): acts 3 (curse 3); cult fa1 The Teeth of Esis
  g11 Naenmi the Lamp of the Wise (good, lore): acts 2 (bless 1, mark 1); cult fa3 The Dreamers of Naenmi
  g12 Iere the Keeper of Oaths (good, oaths): acts 2 (curse 2); cult fa5 The Teeth of Iere
  g15 Gededus the Hunter in the Green (neutral, wild): acts 2 (monster 2)
[faiths]
faiths: 5 (religions 4, cults 0, hidden 0, ended 1); realms with a faith at E 4; hidden in 2 settlements at E; faiths changed 1; uncovered 0
  fa1 The Teeth of Esis, of g1 Esis: religion; founded 3406 e290 by f15 Kuskonk at si13 The Bone-House of Esis in s6 Skozz Hole; religion of c2 The Warrens of Skruz-Snugg since 3452; cult in c7 The Duchy of Rudgor, c1 The Realm of Lecier, c5 The Liemouvie Ring, c6 The Miaflie Court, c4 The Hold of Girinnam, c9 The Skradreeg Horde; spread 8: c3 The Gnokkirk Horde 3727, c7 The Duchy of Rudgor 5386, c1 The Realm of Lecier 5411, c5 The Liemouvie Ring 5436 and 4 more; present
  fa3 The Dreamers of Naenmi, of g11 Naenmi: religion; founded 5103 e604 by f37 Vify at si25 The Bower of Naenmi in s62 Tisiask; religion of c5 The Liemouvie Ring since 5143; cult in c1 The Realm of Lecier, c6 The Miaflie Court, c4 The Hold of Girinnam, c7 The Duchy of Rudgor; hidden in s26 Gnab Pit since 5930, s43 Zozzitch since 5930; spread 5: c1 The Realm of Lecier 5122, c6 The Miaflie Court 5186, c4 The Hold of Girinnam 5211, c7 The Duchy of Rudgor 5361 and 1 more; present
  fa4 The Grovellers of Teackhear, of g14 Teackhear: religion; founded 5667 e762 by f55 Zigaz at si30 The Bone-House of Teackhear in s8 Slinkbat Hole; religion of c7 The Duchy of Rudgor since 5894; cult in c2 The Warrens of Skruz-Snugg, c8 The Warband of Uuld'thu, c9 The Skradreeg Horde, c1 The Realm of Lecier, c10 The Warrens of Beenkgnazz, c5 The Liemouvie Ring; spread 6: c8 The Warband of Uuld'thu 5779, c7 The Duchy of Rudgor 5808, c9 The Skradreeg Horde 5883, c1 The Realm of Lecier 5974 and 2 more; present
  fa5 The Teeth of Iere, of g12 Iere: religion; founded 5885 e947 by f67 Gotchskik the Faithless at si36 The Pit of Iere in s9 Skrork-Zot Hole; religion of c3 The Gnokkirk Horde since 5957; present
  fa2 The Grovellers of Iere, of g12 Iere: ended; founded 5078 e585 by f40 Natch at si23 The Bone-House of Iere in s7 Gnix; cult in c3 The Gnokkirk Horde; ended 5112 e607 suppressed
[artifacts]
artifacts: 8 (kept 4, borne 0, hoarded 0, lost 0, buried 1, enshrined 3); made by smiths 4 (for other realms 0), casters 2, gods 2; of deep iron 0; changed hands 2; evil 0, rulers corrupted 0, bearers corrupted 0, cast out 0, dark deeds 0
  ar1 Glosthi, a hammer: made 2494 e69 by f5 Thievaerae of c1 The Realm of Lecier for c1 The Realm of Lecier; buried with f9 Innres in rg47 The Ashes of Meiedell since 3459 e311
  ar6 Gliawietae, a staff: made 5082 e591 by f37 Vify of c5 The Liemouvie Ring at si21 The Thorn-Tower of Vify for c5 The Liemouvie Ring; at si21 The Thorn-Tower of Vify since 5236 e683
  ar8 The Staff of Gleewhowhy, a staff: made 5843 e877 by f59 Glaglo the Learned of c5 The Liemouvie Ring at si31 Glaglo's Moonspire for c5 The Liemouvie Ring; at si31 Glaglo's Moonspire since 5989 e1040
  ar3 Sleet-Snuzz, an idol: made 3406 e291 by g1 Esis at si13 The Bone-House of Esis for c2 The Warrens of Skruz-Snugg; at si13 The Bone-House of Esis since 3406 e291
  ar2 Goggsnuk, a hammer: made 3214 e218 by f10 Skrag of c3 The Gnokkirk Horde for c3 The Gnokkirk Horde; kept by c7 The Duchy of Rudgor at s77 Stomstead since 5889 e951
  ar5 Kok, a chalice: made 5078 e586 by g12 Iere at si23 The Bone-House of Iere for c3 The Gnokkirk Horde; kept by c7 The Duchy of Rudgor at s77 Stomstead since 5881 e940
  ar7 Laelend, a spear: made 5146 e626 by f50 Endna of c1 The Realm of Lecier for c1 The Realm of Lecier; kept by c1 The Realm of Lecier at s56 Ithoithirdell since 5561 e713
  ar4 The Silver Sword of Cocen, a sword: made 4904 e508 by f33 Iethes of c1 The Realm of Lecier for c1 The Realm of Lecier; kept by c1 The Realm of Lecier at s56 Ithoithirdell since 4904 e508
```

The summary of this world is 655 lines: the ages, a chronicle of the 246 most notable of its 1,064 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 2,000 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

