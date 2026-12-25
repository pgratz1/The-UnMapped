# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.60.0 (schema 35, world report format v19, history report format v23). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v19
[meta]
chronicles.no_place = 0
chronicles.survived = 0
content_hash = fc624a3203a5f5d76d0ac4405ed2451b7fa8284d1b192181888b6bc9bf40b815
creatures.bridge_river_class = 4
creatures.fill_barrow = 300
creatures.fill_battlefield = 150
creatures.fill_crossing = 300
creatures.fill_den = 1000
creatures.fill_fortress = 500
creatures.fill_heart_corrupted = 700
creatures.fill_heart_enchanted = 650
creatures.fill_heart_hallowed = 700
creatures.fill_lair = 850
creatures.fill_mine = 900
creatures.fill_sanctum = 600
creatures.fill_shrine = 300
creatures.fill_temple = 600
creatures.fill_tomb = 600
creatures.fill_tower = 700
creatures.fill_wild = 60
creatures.floor_added = 0
creatures.floor_gentle = 1
creatures.floor_kinds = 6
creatures.floor_places = 12
creatures.floor_short_gentle = 0
creatures.floor_short_kinds = 0
creatures.floor_short_places = 0
creatures.friendly_max = 2
creatures.friendly_min = 1
creatures.friendly_short = 0
creatures.kind_gap_cells = 24
creatures.lake_cells_min = 64
creatures.new_kind_permille = 2000
creatures.patch_cells = 32
creatures.prize_fit_permille = 3000
creatures.river_class_min = 3
creatures.successor_permille = 600
creatures.town_clear_cells = 16
format = the-unmapped-world
generator_version = 0.60.0
history_end_year = 6000
hooks.annals = 1
hooks.annals_min_years = 100
hooks.books_oldest_first = 1
hooks.capped = 6
hooks.claim_years = 500
hooks.faction_cap = 3
hooks.fallback = 0
hooks.floor = 1
hooks.floor_added = 0
hooks.floor_hooks = 10
hooks.floor_short = 0
hooks.floor_templates = 4
hooks.lair_raid_first = 1
hooks.near_cells = 128
hooks.plunder = 1
hooks.relic_cast_out_cult = 1
hooks.road_one_per_ruin = 1
hooks.roll_min_battles = 1
hooks.rolls = 1
hooks.skipped = 0
hooks.variety_short = 0
marks.battle_base = 1
marks.battle_max = 12
marks.battle_unit = 50
marks.blight_radius_1 = 30
marks.blight_radius_2 = 50
marks.blight_radius_3 = 80
marks.dark_base = 6
marks.dark_max = 24
marks.dark_unit = 50
marks.famine_base = 1
marks.famine_max = 8
marks.famine_unit = 20
marks.horror_base = 4
marks.horror_max = 20
marks.horror_unit = 100
marks.plague_base = 1
marks.plague_max = 8
marks.plague_unit = 20
marks.raid_base = 1
marks.raid_max = 12
marks.raid_min_dead = 1
marks.raid_unit = 4
marks.ravage_base = 2
marks.ravage_max = 12
marks.ravage_unit = 100
marks.refuge_base = 6
marks.refuge_max = 20
marks.refuge_unit = 25
marks.relic_radius = 4
marks.ruin_base = 2
marks.ruin_max = 12
marks.ruin_unit = 50
marks.sack_base = 2
marks.sack_max = 10
marks.sack_unit = 50
moods.bless_radius = 6
moods.bless_unplaced = 0
moods.blight_core_permille_1 = 250
moods.blight_core_permille_2 = 350
moods.blight_core_permille_3 = 450
moods.corrupt_floor = 3
moods.corrupt_floor_added = 0
moods.corrupt_floor_short = 0
moods.court_radius = 4
moods.court_unplaced = 0
moods.curse_radius = 6
moods.curse_unplaced = 0
moods.dark_temple_years = 300
moods.fae_refuge = 1
moods.fae_town_base = 4
moods.fae_town_max = 16
moods.fae_town_unit = 50
moods.fae_town_years = 100
moods.fae_wood_cells = 64
moods.fae_wood_years = 400
moods.foci_short = 0
moods.focus_cells = 400
moods.focus_gap_cells = 12
moods.focus_max = 4
moods.focus_radius = 2
moods.grove_timber_min = 180
moods.profane_radius = 5
moods.relic_fair_radius = 3
moods.relic_rest_radius = 4
moods.restless_radius = 3
moods.ring_rise_mm = 1500
moods.shrine_radius = 6
moods.temple_base = 4
moods.temple_max = 12
moods.temple_unit = 100
moods.temple_years = 300
moods.tower_radius = 5
param.civs_per_race = auto
param.divine_activity = normal
param.divine_script =
param.event_intensity = normal
param.history_detail = normal
param.history_span = 6000
param.map_size = 1024
param.monster_pressure = normal
param.races = elf,goblin,dwarf,faerie,human,orc
plans.access_max_m = 32
plans.area_m2 = 8
plans.centre_max_m = 80
plans.centre_step_m = 16
plans.chapter_m = 10
plans.chapter_max = 2
plans.civic_city = 5
plans.civic_fortress = 2
plans.civic_hamlet = 0
plans.civic_town = 3
plans.civic_unplaced = 0
plans.civic_village = 1
plans.decay_inner_1 = 1000
plans.decay_inner_2 = 500
plans.decay_inner_3 = 0
plans.decay_inner_4 = 0
plans.decay_outer_1 = 1000
plans.decay_outer_2 = 700
plans.decay_outer_3 = 300
plans.decay_outer_4 = 0
plans.decay_years_1 = 100
plans.decay_years_2 = 500
plans.decay_years_3 = 1500
plans.dwelling_floor = 1
plans.dwelling_missed = 0
plans.empty = 0
plans.floor_applied = 0
plans.floor_missed = 0
plans.floor_walled = 1
plans.front_m = 3
plans.front_step_m = 4
plans.frontage = 1
plans.gap_m = 4
plans.gate_only = 4
plans.gate_shore_m = 32
plans.gates_min_city = 4
plans.gates_min_fortress = 2
plans.gates_min_hamlet = 0
plans.gates_min_town = 3
plans.gates_min_village = 2
plans.gov_city = 0
plans.gov_fortress = 0
plans.gov_hamlet = 0
plans.gov_missed = 0
plans.gov_town = 1
plans.gov_village = 0
plans.granary_m = 10
plans.great_city = 1
plans.great_fortress = 1
plans.great_hamlet = 0
plans.great_missed = 0
plans.great_town = 0
plans.great_village = 0
plans.grid_min_run = 4
plans.grid_river_stop = 1
plans.guild_hall_m = 10
plans.guild_hall_pop = 3000
plans.guild_hall_unplaced = 0
plans.guild_halls_city = 2
plans.guild_halls_fortress = 1
plans.guild_halls_hamlet = 0
plans.guild_halls_max_city = 4
plans.guild_halls_max_fortress = 2
plans.guild_halls_max_hamlet = 0
plans.guild_halls_max_town = 2
plans.guild_halls_max_village = 0
plans.guild_halls_town = 1
plans.guild_halls_village = 0
plans.guild_m = 12
plans.hall_m = 14
plans.harbour_m = 12
plans.inn_m = 10
plans.landmark_search = 1
plans.landmarks_by_access = 0
plans.landmarks_unplaced = 0
plans.landmarks_unreached = 0
plans.library_m = 12
plans.lot_run_max = 8
plans.market_m = 14
plans.mine_m = 10
plans.needle_capped = 0
plans.needle_floor_m = 16
plans.needle_permille = 2500
plans.needle_undone = 0
plans.order_m = 16
plans.r_max_city = 140
plans.r_max_fortress = 56
plans.r_max_hamlet = 28
plans.r_max_town = 92
plans.r_max_village = 46
plans.r_min_city = 90
plans.r_min_fortress = 30
plans.r_min_hamlet = 16
plans.r_min_town = 50
plans.r_min_village = 25
plans.ray_cap = 1080
plans.rays_cut = 50
plans.reach_m = 64
plans.recentred = 5
plans.ring_min_m = 30
plans.river_hw_1 = 1400
plans.river_hw_10 = 32000
plans.river_hw_11 = 32000
plans.river_hw_2 = 2000
plans.river_hw_3 = 2850
plans.river_hw_4 = 4000
plans.river_hw_5 = 5650
plans.river_hw_6 = 8000
plans.river_hw_7 = 11300
plans.river_hw_8 = 16000
plans.river_hw_9 = 22650
plans.river_step_mm = 5000
plans.sanctum_m = 12
plans.seat_city = 32
plans.seat_fortress = 24
plans.seat_hamlet = 12
plans.seat_near_permille = 400
plans.seat_town = 24
plans.seat_village = 16
plans.sectors_city = 8
plans.sectors_fortress = 4
plans.sectors_hamlet = 0
plans.sectors_town = 4
plans.sectors_village = 4
plans.shop_m = 40
plans.shop_missed = 0
plans.shops_city = 3
plans.shops_fortress = 1
plans.shops_hamlet = 0
plans.shops_town = 1
plans.shops_village = 0
plans.shrine_m = 8
plans.sliver_across_city = 64
plans.sliver_across_fortress = 40
plans.sliver_across_hamlet = 0
plans.sliver_across_town = 40
plans.sliver_across_village = 24
plans.sliver_failed = 0
plans.sliver_fill_permille = 250
plans.sliver_floor_permille = 600
plans.sliver_forced = 0
plans.sliver_grade_max = 4000
plans.sliver_move_max_m = 240
plans.sliver_moved = 0
plans.sliver_old_ruins = 1
plans.sliver_permille = 500
plans.sliver_ruin = 0
plans.sliver_steep = 0
plans.slot_1 = 250
plans.slot_2 = 450
plans.slot_3 = 650
plans.smithy_m = 10
plans.spike = 1350
plans.square_city = 30
plans.square_floor_city = 24
plans.square_floor_fortress = 12
plans.square_floor_hamlet = 0
plans.square_floor_town = 16
plans.square_floor_village = 10
plans.square_fortress = 16
plans.square_hamlet = 0
plans.square_town = 20
plans.square_village = 12
plans.step_m = 8
plans.straight_m = 24
plans.temple_m = 16
plans.terrace_max = 8
plans.trunk_keep = 700
plans.turn_mm = 85
plans.wall_m = 3
plans.wayshrine_m = 6
plans.well_m = 6
prizes.barrow_arms = 800
prizes.cache_famine = 550
prizes.cache_fled = 650
prizes.cache_left = 350
prizes.cache_overrun = 800
prizes.cache_plague = 800
prizes.cache_sacked = 500
prizes.caster_staff = 1000
prizes.den_max_cells = 8
prizes.den_menace_min = 10
prizes.ended_temple_relics = 1
prizes.floor_added = 2
prizes.floor_applied = 1
prizes.floor_findables = 4
prizes.floor_guard = 2
prizes.floor_guarded = 1
prizes.floor_item = 1
prizes.floor_last_resort = 2
prizes.floor_quality = 1
prizes.floor_raid_count = 10
prizes.floor_raid_dead = 60
prizes.floor_realm_of_record = 1
prizes.floor_regalia_weight = 4
prizes.floor_relic_weight = 3
prizes.floor_short = 0
prizes.floor_staff_weight = 3
prizes.floor_unguarded = 0
prizes.grave_goods = 100
prizes.grave_worth_permille = 20
prizes.leavings = 800
prizes.leavings_worth_permille = 250
prizes.lesser_max = 3
prizes.long_reign_years = 50
prizes.lure_cells = 192
prizes.lure_neighbours = 1
prizes.mine_smith = 1000
prizes.offerings = 200
prizes.offerings_worth = 150
prizes.order_arms = 900
prizes.ore = 500
prizes.ore_lost = 900
prizes.ore_worth_per_level = 400
prizes.regalia = 1000
prizes.sanctum_relic = 1000
prizes.smithwork = 1000
prizes.spoils = 1000
prizes.temple_relic = 1000
prizes.tower_staff = 1000
prizes.town_worth_permille = 50
prizes.worth_max = 1000000
rock.banded_height = 200
rock.banded_ore = 0
rock.bare_banded = 300
rock.bare_basalt = 300
rock.bare_granite = 400
rock.bare_limestone = 0
rock.bare_share = 180
rock.bare_steep = -200
rock.basalt_height = 0
rock.basalt_ore = 600
rock.boulder_banded = 150
rock.boulder_basalt = 150
rock.boulder_granite = 500
rock.boulder_limestone = 200
rock.boulder_share = 180
rock.boulder_steep = -400
rock.buttress_banded = 300
rock.buttress_basalt = 350
rock.buttress_granite = 250
rock.buttress_limestone = 100
rock.buttress_share = 220
rock.buttress_steep = 500
rock.dens_high_max = 1600
rock.dens_high_min = 700
rock.dens_low_max = 350
rock.dens_low_min = 100
rock.dens_low_share = 250
rock.floor = 1
rock.floor_applied = 0
rock.floor_characters = 6
rock.floor_min_cells = 64
rock.floor_types = 4
rock.granite_height = 100
rock.granite_ore = -200
rock.jointed_banded = 350
rock.jointed_basalt = 300
rock.jointed_granite = 250
rock.jointed_limestone = 100
rock.jointed_share = 130
rock.jointed_steep = 300
rock.lattice = 26
rock.limestone_height = -600
rock.limestone_ore = -300
rock.pavement_banded = 300
rock.pavement_basalt = 0
rock.pavement_granite = 200
rock.pavement_limestone = 500
rock.pavement_share = 120
rock.pavement_steep = -800
rock.reroll = 1
rock.rock_height_mm = 500000
rock.rock_rise_mm = 6000
rock.scree_banded = 250
rock.scree_basalt = 300
rock.scree_granite = 300
rock.scree_limestone = 150
rock.scree_share = 170
rock.scree_steep = 600
rock.speckle_cells = 12
rock.steer = 1
rock.steer_max = 2000
rock.steer_min = 250
routes.bridge_cells = 156
routes.ferry_permille = 4000
routes.shared_ground = 1
routes.trails_untraced = 0
schema_version = 35
seed = 15629206466951235176
seed_phrase = the unmapped
sites.barrow_min_dead = 400
sites.den_fallbacks = 0
sites.fallbacks = 2
sky.band_step_su = 1960
sky.bands = 3
sky.creator_gap_max = 4
sky.creator_gap_min = 2
sky.day_amp_min = 240
sky.dec_max_su = 420
sky.dec_min_su = 140
sky.field_dec_min_su = -2660
sky.field_dropped = 0
sky.field_gap_su = 35
sky.field_mag_max = 60
sky.field_mag_min = 40
sky.field_stars = 0
sky.gap_min_su = 105
sky.heart_mag_max = 15
sky.heart_mag_min = 5
sky.jitter_su = 8
sky.latitude_su = 3640
sky.loose_dropped = 0
sky.loose_evil_max = 5
sky.loose_evil_min = 3
sky.loose_good_max = 2
sky.loose_good_min = 1
sky.loose_mag_max = 55
sky.loose_mag_min = 35
sky.loose_neutral_max = 3
sky.loose_neutral_min = 2
sky.loose_r_units = 8
sky.moon_new = 0
sky.moon_new_day = 25
sky.moon_period = 30
sky.order_level = 1
sky.order_pick = 12
sky.order_skeletons = 16
sky.pantheon_full = 1
sky.rot_max = 25
sky.scale_max = 1000
sky.scale_min = 850
sky.spread = 1
sky.star_gap_su = 14
sky.star_mag_max = 40
sky.star_mag_min = 16
sky.tilt_su = 1494
sky.unit_su = 105
sky.warm_lag_days = 12
spellbooks.guild_copy = 1
spellbooks.lore_temple_copy = 1
spellbooks.lost = 0
spellbooks.plunder = 1
spellbooks.remnant = 1
spellbooks.remnants = 0
spellbooks.sanctum_copy = 1
spellbooks.tomb_copy = 1
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history,routes,sites,marks,spellbooks,rock,plans,moods,creatures,structures,sky,hooks
structures.attempts = 8
structures.burrow_cross = 1
structures.burrow_joins = 2
structures.burrow_mouth_max = 16
structures.burrow_mouth_min = 4
structures.burrow_reach = 8
structures.burrow_unplaced = 0
structures.burrow_vault_permille = 500
structures.burrows = 1
structures.catacomb_galleries = 2
structures.catacomb_levels = 2
structures.catacomb_pop = 15000
structures.catacomb_tombs = 12
structures.catacomb_years = 12000
structures.catacombs = 2
structures.cavein_2 = 100
structures.cavein_3 = 250
structures.cavein_4 = 450
structures.collapse_2 = 150
structures.collapse_3 = 350
structures.collapse_4 = 600
structures.count = 135
structures.damage_2 = 200
structures.damage_3 = 400
structures.damage_4 = 600
structures.entry_search = 64
structures.entry_unplaced = 0
structures.fallen_site_endings = 816
structures.floor_great = 1
structures.frontier = 2
structures.great = 68
structures.great_add = 4
structures.great_count = 3
structures.great_min = 12
structures.great_rank = 1
structures.ground_relaxed = 0
structures.hold_bare = 0
structures.hold_cellar_levels = 5
structures.hold_cellar_rooms = 3
structures.hold_cellars = 1
structures.hold_den_deep_min = 2
structures.hold_floor = 1
structures.hold_floored = 0
structures.hold_forms = 1
structures.hold_hub_permille = 600
structures.hold_hub_search = 16
structures.hold_hub_shift_max = 10
structures.hold_hub_shift_min = 5
structures.hold_items = 1
structures.hold_join_chain = 1
structures.hold_joined = 27
structures.hold_leg_max = 40
structures.hold_reach_permille = 1000
structures.hold_rich = 1
structures.hold_room_people = 1000
structures.hold_rooms_max = 10
structures.hold_rooms_min = 4
structures.hold_rough_loop_permille = 600
structures.hold_rough_loops = 3
structures.hold_row_deep_max = 7
structures.hold_row_long_max = 16
structures.hold_sink_levels = 5
structures.hold_strongrooms = 1
structures.hold_sunk = 27
structures.hold_unroomed = 0
structures.hold_wear = 2
structures.hold_wear_floor = 0
structures.necropolis_spine = 4
structures.niche_permille = 400
structures.ore_sample_m = 64
structures.quarter_levels_max = 3
structures.quarter_pop_2 = 1000
structures.quarter_pop_3 = 3000
structures.road_reach_cells = 3
structures.rooms_dropped = 16
structures.split_depth = 4
structures.split_permille = 350
structures.storeys_lost_2 = 1
structures.storeys_lost_3 = 2
structures.storeys_lost_4 = 6
structures.threshold_m = 4
structures.threshold_wet = 0
structures.unplanned = 1
structures.veil = 1
[tables]
age = 6
artifact = 7
artifact_holding = 13
artifact_kind = 15
beast = 5
beast_population = 617
biome = 12
book = 6
chronicle = 14
civilization = 11
climate = 1
creature_kind = 29
creature_place = 45
creature_rule = 74
culture = 6
derived_site = 135
dungeon = 21
dungeon_prize = 11
event = 1110
event_cause = 972
event_kind = 148
event_kind_role = 422
event_kind_value = 237
event_participant = 2725
event_site = 137
event_value = 2097
faction = 13
figure = 91
god = 15
guild_kind = 6
land_mark = 323
land_mood = 53
layer = 20
meta = 575
monster = 13
monster_kind = 9
pass = 3
phase = 22
plan_kit = 6
plan_part = 4292
quest_hook = 19
quest_hook_param = 48
quest_template = 26
quest_template_param = 64
race = 6
race_biome = 48
race_relation = 57
region = 51
region_biome = 255
region_border = 126
region_control = 41
region_name = 3
relation = 294
road = 147
rock_district = 676
settlement = 95
settlement_census = 1268
settlement_race = 103
site = 47
site_layout = 182
site_plan = 95
sky_constellation = 15
sky_day = 210
sky_line = 204
sky_star = 223
sky_tide = 15
spellbook = 11
structure = 135
structure_digger = 7
structure_item = 104
structure_kit = 13
structure_level = 223
structure_link = 2128
structure_room = 2051
structure_site = 133
structure_style = 7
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
rock_district u16 1024x1024 codec=1 bytes=96148 min=1 max=676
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
phases_quiet = 10
phases_flare = 5
phases_final = 1
simulated_years = 1362
simulated_permille = 227
events = 1110
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 5
events_colony_founded = 87
events_became_village = 17
events_became_town = 56
events_became_city = 4
events_settlement_dwindled = 6
events_famine = 49
events_plague = 0
events_plague_spread = 76
events_succession_crisis = 18
events_civ_seceded = 3
events_settlement_abandoned = 0
events_capital_moved = 4
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 33
events_war_declared = 17
events_battle = 23
events_battle_at_pass = 0
events_siege = 24
events_sacked = 5
events_settlement_captured = 11
events_peace = 3
events_truce = 6
events_region_ceded = 2
events_civ_conquered = 0
events_settlement_abandoned_to = 1
events_refugees_settled = 0
events_tribute = 6
events_war_won = 6
events_search_abandoned = 1
events_refuge_held = 0
events_plague_outbreak = 84
events_quiet_stretch = 9
events_claim_settlements = 1
events_settlements_ceded = 0
events_claim_dropped = 1
events_refuge_hidden = 0
events_region_renamed = 3
events_monster_appeared = 8
events_undead_rose = 2
events_monster_woke = 5
events_monster_slept = 12
events_monster_raid = 44
events_settlement_overrun = 2
events_monster_slain = 3
events_monster_driven_off = 2
events_monster_died = 5
events_beasts_bold = 1
events_outpost_built = 6
events_outpost_abandoned = 6
events_settlement_fled = 0
events_peoples_met = 15
events_disposition_turned = 4
events_refugees_arrived = 2
events_settlement_mixed = 2
events_standing_changed = 0
events_people_expelled = 0
events_alliance_formed = 18
events_alliance_renewed = 10
events_alliance_lapsed = 1
events_alliance_broken = 1
events_alliance_betrayed = 1
events_ally_joined_war = 4
events_ally_refused = 4
events_ally_withdrew = 0
events_allied_battle = 5
events_trade_opened = 20
events_trade_broken = 5
events_spoils_shared = 0
events_spoils_withheld = 1
events_alliance_spurned = 1
events_mine_opened = 2
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 73
events_succession_disputed = 9
events_exiled = 6
events_reigned_at_end = 9
events_general_appointed = 11
events_battle_led = 21
events_fell_in_battle = 2
events_hero_rose = 2
events_monster_slain_by_hero = 1
events_hero_slain = 1
events_tower_founded = 6
events_book_written = 6
events_blight = 2
events_delving_deepened = 3
events_deep_woken = 1
events_deep_sealed = 0
events_hold_lost = 1
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 4
events_divine_curse = 3
events_divine_champion = 0
events_divine_monster = 2
events_divine_mark = 3
events_cult_founded = 3
events_cult_spread = 10
events_cult_adopted = 1
events_cult_suppressed = 0
events_tower_taken_up = 0
events_tower_abandoned = 5
events_artifact_made = 7
events_artifact_taken = 1
events_artifact_lost = 0
events_artifact_hoarded = 1
events_artifact_recovered = 0
events_artifact_buried = 0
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
events_cult_hidden = 0
events_faith_changed = 0
events_cult_uncovered = 0
events_guild_founded = 6
events_chapter_opened = 85
events_guild_driven_out = 0
events_guild_house_moved = 1
events_order_founded = 4
events_order_fought = 8
events_order_seat_lost = 1
events_order_bereft = 0
events_order_master = 0
events_order_chapter = 0
events_road_built = 13
events_pass_improved = 0
events_harbour_built = 0
events_voyage = 0
events_landfall = 0
events_sea_route_opened = 0
events_road_abandoned = 10
civilizations = 11
civilizations_alive = 11
settlements = 95
settlements_standing = 86
regions_held = 27
census_rows = 1268
relations = 294
region_names = 3
beasts = 5
monster_kinds = 9
beast_populations = 617
monsters = 13
sites = 47
race_relations = 57
settlement_races = 103
figures = 91
books = 6
population = 202445
population_elf = 8370
population_goblin = 114206
population_dwarf = 8548
population_faerie = 6559
population_human = 61361
population_orc = 3401
settlements_standing_elf = 5
settlements_standing_goblin = 53
settlements_standing_dwarf = 3
settlements_standing_faerie = 10
settlements_standing_human = 12
settlements_standing_orc = 3
regions_held_elf = 2
regions_held_goblin = 15
regions_held_dwarf = 1
regions_held_faerie = 4
regions_held_human = 4
regions_held_orc = 1
[routes]
roads = 13
roads_by_trace = 0/12/1/0/0
pass_roads = 0
trails = 134
trails_untraced = 0
sea_routes = 0
road_cells = 1898
road_cells_shared_permille = 475
road_detour_p50_permille = 1122
road_detour_p90_permille = 1909
road_beach_permille = 0
fords = 54
bridges = 57
ferries = 0
ferry_cells = 0
trail_cells = 4357
settlements_unjoined = 1
trails_per_settlement_p50 = 3
open_at_end = 3/115/0
points_bytes = 6005
[derived_sites]
battles = 49
battlefields = 49
battlefields_at_pass = 0
battlefields_beside_road_permille = 20
barrows = 29
tombs = 48/42/6
burial_grounds = 11/12
graves = 0
ruins = 9
placement_fallbacks = 2
resting_artifacts = 0/0
dungeons = 21
dungeons_with_content = 11
dungeons_by_origin = 3/2/4/0/12
dungeon_inhabitants = 16/3/1/0/0/0/1/0
dungeon_goals = 10/1/2/3/0/1/4
dungeon_levels_p50 = 1
dens = 0/0
lost_artifacts = 0/0/0/0
fallen_temples = 0
prizes = 11
prizes_by_kind = 1/3/3/4
prize_items_by_class = 1/1/0/0/1
prize_items_by_quality = 1/1/1
prize_caches_by_kind = 1/1/2/0/0
prize_cache_worth = 1465/56/1200
dungeons_with_prize = 523
floor_item = 1
findable_prizes = 4
floor_findables = 2/0/1/0
event_site_rows = 137
[land_marks]
marks = 323
by_kind = 49/160/49/5/9/47/0/4
region_marks = 2/1/1
by_source = 49/160/49/5/9/44/2/1/0/0/2/1/0/1/0
radius_p50 = 4
radius_max = 80
at_max_permille = 34
battles_marked = 49/49
plague_villages_marked = 57/57
blights_marked = 2/2
refuges_marked = 0/0
covered_land_permille = 102
[spellbooks]
books = 6
copies = 11
copies_by_place = 6/3/2/0/0/0
copies_by_state = 2/6/0/3
copies_per_book = 2/3
books_with_one_copy = 2
lost = 0
most_at_one_site = 3
[chronicles]
chronicles = 14
by_kind = 10/4
by_state = 14/0/0/0
in_dungeons = 0
survived = 0
[quest_hooks]
templates = 26
hooks = 19
templates_present = 8
by_template = 0/1/0/0/0/0/0/0/0/0/0/0/0/0/0/4/0/1/0/1/3/0/3/0/4/2
by_class = 9/6/4
givers = 3/13/3/0
fallback = 0
capped = 6
floor_added = 0
floor_short = 0
variety_short = 0
dungeons_hooked = 11
prize_dungeons = 8
prize_dungeons_unhooked = 0
findables = 7
findables_hooked = 7
findable_prizes_hooked = 4/4
[rock]
districts = 676
lattice = 26
land_districts = 310
rock_districts = 169
rock_cells_permille = 242
by_character = 28/31/31/22/26/31
character_area_permille = 125/170/166/109/195/232
by_type = 53/47/42/27
type_area_permille = 266/325/237/170
same_character_pairs_permille = 40
same_type_pairs_permille = 127
density_p50 = 970
speckle_cells = 12
pieces_extra = 0
floor_applied = 0
[plans]
plans = 95
standing = 86
ruins = 9
by_kit = 8/55/4/12/11/5
two_kit = 1
mixed = 2
walled = 20
gates = 251
field_gates = 82
streets = 872
lanes = 211
bridges = 86
landmarks = 94/11/3/7/5/0/1
landmarks_unplaced = 0
across_p50 = 140
across_max = 292
rays_cut_permille = 32
quays = 0
landings = 0
empty = 0
floor_applied = 0
parts = 4292
point_bytes = 47899
recentred = 5
squares = 94
civic = 70/27/10/15/55/43/0
civic_unplaced = 0
floor_missed = 0
access_lanes = 0
landmarks_by_access = 0
landmarks_unreached = 0
tunnels = 312
lot_rows = 1393
lots = 3771
lots_p50_town = 50
terraces = 2
trunks = 215
towers = 143
arcs = 344
galleries = 248
lots_below = 1870
dwellings_p50_town = 50
gate_only = 4
needle_capped = 0
great_missed = 0
dwelling_missed = 0
veiled = 10
landmarks_more = 0/0/0/0/2/58/8
hill = 0
mountain = 4
mountain_p_standing = 1000
governing = 48
gov_missed = 0
guild_halls = 84
guild_hall_unplaced = 0
shop_rows = 295
shops = 499
shop_missed = 0
needle_undone = 0
sliver_moved = 0
sliver_steep = 0
sliver_ruin = 0
sliver_forced = 0
sliver_failed = 0
links = 0
moved_far = 2
moved_max = 0
[moods]
moods = 53
by_mood = 8/39/6
by_source = 2/1/0/1/0/0/0/4/12/0/6/1/8/4/4/1/1/4/0/0/2/0/2/0/0/0
region_moods = 5
foci = 8/4/4
blight_cores = 2/4202
ended = 2
covered_land_permille = 70/56/0/120
foci_short = 0
bless_unplaced = 0
curse_unplaced = 0
court_unplaced = 0
corrupt_floor = 0/0
[creatures]
kinds = 29/74
places = 45
by_role = 11/0/7/20/1/6
by_anchor = 1/2/3/1/1/8/0/0/0/0/2/0/20/1/6
by_temper = 23/20/2
by_nature = 14/7/5/9/4/1/4/1
kinds_placed = 19
undead_places = 5
dungeons_occupied = 16/21
dungeons_undead = 1
mines_empty = 0/1/1/2
lairs_empty = 1/9/2/12
hearts = 16/6
dwellers = 5/16/1/1/2/5
friendly = 2/0
floor = 0/0/0/0
[structures]
structures = 135
by_type = 6/2/0/0/0/6/12/2/2/6/11/29/59
by_family = 16/2/12/46/59
by_state = 71/11/2/39/12
sites = 76/33/15/8/1
holds = 59/55/55/1
child_mines = 2
hold_rooms = 722/426/63/342/357
hold_levels = 122/122/0
hold_fit = 27/0/0
hold_rooms_p50 = 25/11/68
hold_wear = 3/0/4/1
hold_shape = 63/53/5
hold_joins = 27/0/11
hold_breaks = 1/1/0
hold_items = 7/5/1
levels = 223/85/6
rooms = 2051/722
rooms_by_family = 152/91/75/167/1566
rooms_p50_by_family = 7/4/6/1/25
rooms_p50 = 7
rooms_max = 68
built = 30/152/14
mines = 32/72/72/4294
caverns = 868/73
crypts = 627/77/14/36
catacombs = 2/2
room_states = 1888/98/49/16
links = 135/1020/173/20/61/7/711/1
link_states = 2031/7/40/50/0
burrows = 1/0/0/0/1
items = 5/17/11/9/5/0/50/7
at_plots = 4
on_roads = 20
great = 68/65/85
rooms_dropped = 16
frontier = 2
ground = 0/0/0/0
unplanned = 1
point_bytes = 5404/13403
[sky]
pantheon_full = 1
order_level = 1
order_skeletons = 16
tides = 8/1/11/7/2/14/3/10/4/15/5/9/13/12/6
tide_camps = 1/0/0/2/2/1/1/0/0/1/1/2/2/0/2
creator_gaps = 2/4
constellations = 15
stars = 15/171/37/0
lines = 204
loose_dropped = 0
field_dropped = 0
moon = 30/25
day_minutes = 480/960
noon_alt_su = 1166/4154
longest_day = 52
shortest_day = 157
warmest_day = 64
coldest_day = 169

$ worldgen-cli hash --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
d4eaba52519b465104c64458f8577989aba7fe998e8cb12db774e226f27e4eb7

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v23
level = summary
...
[ages]
a1 The Age of Elves: 0-2093, 2094 years; Elves (ra1) made by Esis (g1, good); 1 civilization founded: 1 at the awakening, 0 by secession
a2 The Age of Goblins: 2094-3326, 1233 years; Goblins (ra2) made by Slatbeex (g2, evil); 2 civilizations founded: 2 at the awakening, 0 by secession
a3 The Age of Dwarves: 3327-4225, 899 years; Dwarves (ra3) made by Nukgarin (g3, neutral); 1 civilization founded: 1 at the awakening, 0 by secession
a4 The Age of Faeries: 4226-5035, 810 years; Faeries (ra4) made by Sofosh (g4, good); 2 civilizations founded: 2 at the awakening, 0 by secession
a5 The Age of Humans: 5036-5637, 602 years; Humans (ra5) made by Birdsten (g5, neutral); 2 civilizations founded: 1 at the awakening, 1 by secession
a6 The Age of Orcs: 5638-5999, 362 years; Orcs (ra6) made by Uul'duk (g6, evil); 3 civilizations founded: 1 at the awakening, 2 by secession
[chronicle]
threshold = 41
events = 1110
shown = 246
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: Stagbarrow Tangle (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Vaenies (s1)
  peak regions: 2, 1675-2545
  peak population: 9525 in 5637
  settlements: 8 founded, 5 held at the end, 3 ruined
  wars: 1 declared, 6 defended; won 0, lost 3, drawn 4, open 0
  adversaries: 10
    The Warrens of Skruz-Snugg (c2): 4 wars, won 0, lost 1, drawn 3, open 0, 2548-5963; now at peace
    The Gnokkirk Horde (c3): 3 wars, won 0, lost 2, drawn 1, open 0, 2544-3423; now at peace
  events: 166
  fate: alive in 6000: 2 regions, 5 settlements, population 8370
  milestones: 5
...
[present]
year: 6000
civilizations alive: 11 of 11
...
c10 The Warrens of Beenkgnazz: 1 region, 3 settlements, population 4908
c11 The Bink-Zark Mob: 3 regions, 6 settlements, population 11469
regions: 51; held 27, free 24
settlements: 95; thriving 80, declining 6, ruined 9
settlement kinds: hamlet 1, village 29, town 55, city 2, fortress 8
largest settlement: Meam (s78), population 17043
ruins: 9
  s5 Arvies in Yewholt (rg39): ruined 2546, e80 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s32 Solsiedell in Yewholt (rg39): ruined 3010, e166 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s41 Slark in The Grim Steppe (rg30): ruined 5180, e559 overrun by The Host of the Grim Steppe (m8); last held by The Warrens of Skruz-Snugg (c2)
  s51 Annglisdell in Yewholt (rg39): ruined 3340, e224 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s55 Kundhourin in The Lost Peaks (rg22): ruined 5973, e1053 lost to Tarinkhou (m13); last held by The Hold of Girinnam (c4)
  s62 Tisiask in Knight's Weir (rg41): ruined 5147, e540 abandoned after plague, survivors to Favaewhae Glade (s65); last held by The Miaflie Court (c6)
  s83 Faeshtwi Hollow in Glesae's Waste (rg43): ruined 5707, e762 overrun by Glesae the Red (m11); last held by The Miaflie Court (c6)
  s84 Azosh Fort in Gauntbank Plains (rg26): ruined 5998, e1089 sacked by The Duchy of Rudgor (c7); last held by The Warband of Kal (c9)
  s85 Daazazam in Drover's Fall (rg35): ruined 5774, e829 sacked by The Duchy of Rudgor (c7); last held by The Warband of Kal (c9)
hidden refuges: 0 of 0 founded by flight
open wars: 1
  e1078 The Warband of Kal (c9) against The Duchy of Rudgor (c7) over The Leas of Smoke (rg31), since 5993
standing claims: 7
  e284 3752 The Realm of Lecier (c1) on The Gnokkirk Horde (c3): The Reaped Barrows (rg32)
  e657 5486 The Gnokkirk Horde (c3) on The Skrab Mob (c8): The Leas of Smoke (rg31)
  e662 5536 The Skrab Mob (c8) on The Gnokkirk Horde (c3): Gnarlmark (rg33)
  e672 5586 The Gnokkirk Horde (c3) on The Duchy of Rudgor (c7): The Sleeping Weald (rg48)
  e678 5638 The Warband of Kal (c9) on The Gnokkirk Horde (c3): Wayfarer's Steppes (rg24)
  e953 5939 The Skrab Mob (c8) on The Warrens of Beenkgnazz (c10): The Grim Steppe (rg30)
  e986 5950 The Skrab Mob (c8) on The Duchy of Rudgor (c7): The Leas of Smoke (rg31)
renamed regions: 3
  rg22: The Lost Peaks since 5973, e1058 after e1053 hold_lost; formerly The Stunted Needles (deep)
  rg30: The Grim Steppe since 5054, e479 after e478 battle_led; formerly The Mute Steppe (slaughter)
  rg43: Glesae's Waste since 5707, e766 after e762 settlement_overrun; formerly Hoarscar Weald (ravage)
[monsters]
monsters: 13; awake 0, asleep 4, slain 4, died 5
  m5 Zeerk-Kreex: Troll, asleep, lair The Den of Zeerk-Kreex (si8) in Mason's Steppes (rg8), since 2994 e151, raids 11, killed 837, hoard 152
  m11 Glesae the Red: Dragon, asleep, lair Glesae's Deep (si38) in Glesae's Waste (rg43), since 5672 e730, raids 4, killed 179, hoard 63
  m13 Tarinkhou: Ymrach, asleep, lair The Coils of Tarinkhou (si45) in The Lost Peaks (rg22), since 5973 e1052, raids 1, killed 95, hoard 9, hoard ar7
  m10 The Screamers of Snag: Wyvern, asleep, lair Snag's Crag (si35) in Whinfurrow Leas (rg40), since 5669 e727, raids 3, killed 163, hoard 0
  and 9 more
[sites]
sites: 47; open 22; lairs 15, outposts 6, mines 2, towers 6, shrines 3, temples 3, sanctums 0
[peoples]
pairs: 15; met 15; hatred 3, wariness 7, friendship 5
  Elves and Goblins: wariness -480, met 2094 e31, turned 4626 e420 from hatred
  Elves and Humans: friendship 348, met 5036 e449, turned 5561 e665 from wariness
  Goblins and Humans: friendship 249, met 5036 e450, turned 5896 e909 from wariness
  Dwarves and Faeries: friendship 344, met 4226 e348, turned 5026 e444 from wariness
mixed: 2 settlements at E; refugees: 2 arrivals, 840 people; expelled: 0 times, 0 people
[alliances]
alliances: 18 formed, 14 standing at E; ended: 1 lapsed, 1 broken, 1 spurned, 1 betrayed, 0 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2567-3017, against c1 The Realm of Lecier, e99; renewed 2; joined 1, refused 0; spoils 0 granted, 1 withheld; soured e170; spurned e178
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 3035-5041, against c1 The Realm of Lecier, e183; renewed 13; betrayed e455
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4226-E, by origin, e342; renewed 11
  c1 The Realm of Lecier and c6 The Miaflie Court: 4226-E, by origin, e343; renewed 11
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e353; renewed 11
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e482; renewed 6
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e496; renewed 6
  c2 The Warrens of Skruz-Snugg and c8 The Skrab Mob: 5226-E, in friendship, e600; renewed 5; joined 1, refused 1
  c3 The Gnokkirk Horde and c7 The Duchy of Rudgor: 5645-E, against c2 The Warrens of Skruz-Snugg, e701; renewed 2
  c3 The Gnokkirk Horde and c9 The Warband of Kal: 5646-E, in friendship, e708; renewed 2
  and 6 more
calls to arms: 4 joined (3 in defence, 1 in attack), 4 refused, 0 withdrew; wars with an ally: 4 of 17
spoils: 1 owed, 0 granted, 1 withheld; 229 people owed, 0 granted
largest bloc: 351 permille, c7 with c1, c2, c3 in 5727
trade: 20 opened, 15 standing at E; broken 5 (war 5, cooled 0, out of reach 0); arms sold 2
[vassalage]
vassalage: none
[figures]
figures: 91; rulers 53, claimants 6, generals 11, heroes 2, casters 6, champions 0, prophets 3, smiths 5, founders 5; alive at the end 15
  f17 Nesmae the Accursed: caster of The Realm of Lecier (c1), Elven, 3668-4232; 3 books, a blight; died 4232 e352
  f27 Geenk: general of The Warrens of Skruz-Snugg (c2), Goblin, 5021-5063; 6 battles led, 3 won; died 5063 e489
  f6 Eleinn: caster of The Realm of Lecier (c1), Elven, 2083-2719; 2 books; died 2719 e123
  f58 Veesa Ogrebane: hero of The Liemouvie Ring (c5), Faerie, 5740-5990; slew Ug'murk (m12); slain by Tarinkhou (m13) 5990 e1076
  f25 Droskonk the Faithless: ruler of The Gnokkirk Horde (c3), Goblin, 5007-5042, reigned 5023-5042 (grasping); 1 war declared; died 5042 e459
  f14 Thoglae: founder of The Realm of Lecier (c1), Elven, 3327-3827; died 3827 e285
  and 85 more
books: 6
[pantheon]
gods: 15; acts: 12 (bless 4, curse 3, champion 0, monster 2, mark 3); flares: 1
  g15 Gededus the Hunter in the Green (neutral, wild): acts 4 (curse 1, monster 2, mark 1)
  g11 Naenmi the Lamp of the Wise (good, lore): acts 2 (bless 1, mark 1)
  g12 Iere the Keeper of Oaths (good, oaths): acts 2 (bless 1, curse 1); cult fa10 The Order of Iere
  g14 Teackhear the Shield of Battles (neutral, war): acts 2 (bless 2); cult fa12 The Order of Teackhear
  g6 Uul'duk the Maker of Orcs (evil, creation): acts 1 (mark 1)
  g10 Twywae the Giver of Harvests (good, harvest): acts 1 (curse 1); cult fa13 The Silver Ring of Twywae
[faiths]
faiths: 3 (religions 1, cults 2, hidden 0, ended 0); realms with a faith at E 1; hidden in 0 settlements at E; faiths changed 0; uncovered 0
  fa10 The Order of Iere, of g12 Iere: religion; founded 5691 e748 by f45 Tant at si37 The Temple of Iere in s67 Wildalodbury; religion of c7 The Duchy of Rudgor since 5759; cult in c1 The Realm of Lecier, c6 The Miaflie Court, c5 The Liemouvie Ring, c4 The Hold of Girinnam, c3 The Gnokkirk Horde; spread 5: c1 The Realm of Lecier 5701, c6 The Miaflie Court 5717, c5 The Liemouvie Ring 5731, c4 The Hold of Girinnam 5820 and 1 more; present
  fa12 The Order of Teackhear, of g14 Teackhear: cult; founded 5869 e889 by f59 Stuledol at si43 The Temple of Teackhear in s78 Meam; cult in c7 The Duchy of Rudgor, c10 The Warrens of Beenkgnazz, c2 The Warrens of Skruz-Snugg; spread 2: c10 The Warrens of Beenkgnazz 5914, c2 The Warrens of Skruz-Snugg 5966; present
  fa13 The Silver Ring of Twywae, of g10 Twywae: cult; founded 5909 e923 by f64 Viaskta at si44 The Moon-Glade of Twywae in s61 Glaeth Hollow; cult in c5 The Liemouvie Ring, c1 The Realm of Lecier, c6 The Miaflie Court, c7 The Duchy of Rudgor; spread 3: c1 The Realm of Lecier 5949, c6 The Miaflie Court 5979, c7 The Duchy of Rudgor 5997; present
[guilds]
guilds: 6 (by a figure of the chronicle 1, 0 of them exiles or outlaws; by a founder of record 5); chapters at E 79 in 11 realms; opened 85 (by link 33, by word 6, at the end 9, returned 0); driven out 0; houses moved 1
  fa1 The Open Eye Conclave, College of mages: founded 2549 e88 by f6 Eleinn (a caster of a tower) in s1 Vaenies of c1 The Realm of Lecier; house si6 The Open Eye Schola in s1 Vaenies; chapters at E 8 in 5 realms: c7 The Duchy of Rudgor 3, c4 The Hold of Girinnam 2, c1 The Realm of Lecier 1, c5 The Liemouvie Ring 1 and 1 more
  fa3 The Morning Star Company, Company of arms: founded 3577 e279 by f14 Thoglae (a founder of record) in s1 Vaenies of c1 The Realm of Lecier; house si14 The Morning Star Barracks in s1 Vaenies; chapters at E 9 in 5 realms: c7 The Duchy of Rudgor 3, c1 The Realm of Lecier 2, c4 The Hold of Girinnam 2, c5 The Liemouvie Ring 1 and 1 more
  fa4 The Reavers of the Cracked Shield, War band: founded 3877 e287 by f15 Kuskonk (a founder of record) in s6 Skozz Hole of c2 The Warrens of Skruz-Snugg; house si15 The Fighting Ring of the Cracked Shield in s6 Skozz Hole; chapters at E 15 in 6 realms: c3 The Gnokkirk Horde 5, c2 The Warrens of Skruz-Snugg 3, c8 The Skrab Mob 3, c11 The Bink-Zark Mob 2 and 2 more
  fa5 The Coven of the Weeping Eye, Dark college: founded 4270 e365 by f20 Slokbib (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si18 The Den of the Weeping Eye in s7 Gnix; chapters at E 8 in 6 realms: c3 The Gnokkirk Horde 3, c2 The Warrens of Skruz-Snugg 1, c8 The Skrab Mob 1, c9 The Warband of Kal 1 and 2 more
  fa6 The Loaded Dice of Kundhourin, Thieves' guild, hidden: founded 4307 e382 by f22 Gurdkoun (a founder of record) in s55 Kundhourin of c4 The Hold of Girinnam; house si46 The Loaded Dice Cellar in s67 Wildalodbury; chapters at E 22 in 11 realms: c3 The Gnokkirk Horde 5, c7 The Duchy of Rudgor 4, c1 The Realm of Lecier 2, c2 The Warrens of Skruz-Snugg 2 and 7 more; houses moved 1
  fa7 The Brethren of the Hidden Thorn, Assassins' guild, hidden: founded 4601 e419 by f23 Sleetch (a founder of record) in s6 Skozz Hole of c2 The Warrens of Skruz-Snugg; house si21 The Shuttered House of the Hidden Thorn in s6 Skozz Hole; chapters at E 17 in 11 realms: c3 The Gnokkirk Horde 4, c7 The Duchy of Rudgor 3, c4 The Hold of Girinnam 2, c1 The Realm of Lecier 1 and 7 more
[orders]
orders: 4 (by rulers 4, heroes 0, champions 0); at E serving 4, in exile 0, keeping watch 0, disbanded 0; seats lost 1; masters 0; chapters at E 0
  fa2 The Wardens of the Shield Wall (border): founded 2557 e95 by f7 Glellse (a ruler) for c1 The Realm of Lecier; sworn to c1 The Realm of Lecier; seat si7 The Shield Wall Watch in s1 Vaenies; serving c1 The Realm of Lecier; fought 3
  fa8 The Sworn Band of the Broken Lance (border): founded 5056 e483 by f31 Skrograt the Old (a ruler) for c3 The Gnokkirk Horde; sworn to c3 The Gnokkirk Horde; seat si25 The Broken Lance Redoubt in s35 Bab Pit; serving c3 The Gnokkirk Horde; fought 2
  fa9 The Iron Gate Sworn (border): founded 5056 e484 by f32 Krub (a ruler) for c2 The Warrens of Skruz-Snugg; sworn to c2 The Warrens of Skruz-Snugg; seat si32 The Iron Gate Redoubt in s6 Skozz Hole; serving c2 The Warrens of Skruz-Snugg; fought 2
  fa11 The Knights of Iere (holy): founded 5759 e809 by f52 Alantmid (a ruler) for c7 The Duchy of Rudgor; sworn to g12 Iere; seat si40 The Commandery of the Open Hand in s67 Wildalodbury; serving c7 The Duchy of Rudgor; fought 1
[roads]
roads: 13 (trade 13, opening 0, realm 0, pass 0); open at E 3; abandoned 10; passes improved 0; cuts 0; bridges 2
sea: none
  e135 2844 road s15 Kunk-Slitch Hole (c2) - s18 Grutch (c3): trade, 2 borders; abandoned 5050 e474 (lost); ends grew 4640/4467 to 2293/2617
  e430 4801 road s55 Kundhourin (c4) - s61 Glaeth Hollow (c5): trade, 2 borders; abandoned 5974 e1059 (ruined); ends grew 5026/401 to 0/1277
  e432 4876 road s55 Kundhourin (c4) - s62 Tisiask (c6): trade, 3 borders; abandoned 5148 e542 (ruined); ends grew 5026/467 to 6000/0
  e568 5186 road s55 Kundhourin (c4) - s65 Favaewhae Glade (c6): trade, 3 borders; abandoned 5974 e1060 (ruined); ends grew 6000/1281 to 0/1229
  e633 5336 road s61 Glaeth Hollow (c5) - s65 Favaewhae Glade (c6): trade, 4 borders; open; ends grew 1384/1431 to 1141/1390
  e637 5386 road s67 Wildalodbury (c7) - s56 Ithoithirdell (c1): trade, 1 borders; open; ends grew 10142/2902 to 15518/3281
  e647 5436 road s19 Snunkskink Hole (c2) - s71 Gnuskirk (c8): trade, 1 borders; abandoned 5728 e788 (lost); ends grew 2900/1933 to 3367/4608
  e810 5760 road s84 Azosh Fort (c9) - s15 Kunk-Slitch Hole (c2): trade, 3 borders, 1 bridges; abandoned 5945 e971 (lost); ends grew 3487/1994 to 3728/1766
[artifacts]
artifacts: 7 (kept 3, borne 2, hoarded 1, lost 0, buried 0, enshrined 1); made by smiths 5 (for other realms 1), casters 0, gods 2; of deep iron 1; changed hands 2; evil 1, rulers corrupted 0, bearers corrupted 0, cast out 0, dark deeds 0
  ar4 Ashil's Helm, a helm: made 5837 e865 by g6 Uul'duk for c7 The Duchy of Rudgor; borne by f82 Gudreack of c7 The Duchy of Rudgor since 5993 e1080; evil
  ar7 The Axe of Braimdrad, an axe of deep iron: made 5973 e1056 by f80 Dounbur of c4 The Hold of Girinnam at si11 The Mines of Kundhourin for c4 The Hold of Girinnam; in the hoard of m13 Tarinkhou since 5973 e1057
  ar5 Brean's Reliquary, a reliquary: made 5869 e890 by g14 Teackhear at si43 The Temple of Teackhear for c7 The Duchy of Rudgor; at si43 The Temple of Teackhear since 5869 e890
  ar1 Glosthi, a spear: made 3000 e155 by f9 Innres of c1 The Realm of Lecier for c1 The Realm of Lecier; borne by f74 Meithor of c1 The Realm of Lecier since 5957 e1006
  ar2 Goggsnuk, a hammer: made 5180 e561 by f37 Gnaslaz of c2 The Warrens of Skruz-Snugg for c2 The Warrens of Skruz-Snugg; kept by c2 The Warrens of Skruz-Snugg at s6 Skozz Hole since 5992 e1077
  ar6 The Black Sword of Zizzdrork, a sword: made 5963 e1024 by f78 Skeeg of c10 The Warrens of Beenkgnazz for c10 The Warrens of Beenkgnazz; kept by c3 The Gnokkirk Horde at s7 Gnix since 5965 e1043
  ar3 Tair, a sword: made 5707 e765 by f47 Ganthu of c4 The Hold of Girinnam at si11 The Mines of Kundhourin for c6 The Miaflie Court; kept by c6 The Miaflie Court at s65 Favaewhae Glade since 5707 e765
```

The summary of this world is 714 lines: the ages, a chronicle of the 246 most notable of its 1,110 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 800 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

