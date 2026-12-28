# Sample world

This is a full sample of what `worldgen-cli` writes for one world: the seed phrase "The Unmapped" at map size 1024. The blocks are from generator 0.63.0 (schema 38, world report format v23, history report format v24). They are regenerated at each merge that changes world bytes. The README holds a short excerpt.

## Generate, report, hash and render

```
$ worldgen-cli generate --seed-phrase "The Unmapped"
/home/you/.cache/the-unmapped/out/world-15629206466951235176.db

$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db
# worldgen report v23
[meta]
chronicles.no_place = 0
chronicles.survived = 0
content_hash = a16cc745018cedc0da6794409d891cf74205b09897dde367da2ad272d76546f9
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
creatures.kin = fen_hag:hag,griffin:griffin,hydra:hydra,lake_serpent:lake_serpent
creatures.kin_removed = 0
creatures.kind_gap_cells = 24
creatures.lake_cells_min = 64
creatures.new_kind_permille = 2000
creatures.patch_cells = 32
creatures.prize_fit_permille = 3000
creatures.river_class_min = 3
creatures.successor_permille = 600
creatures.town_clear_cells = 16
format = the-unmapped-world
generator_version = 0.63.0
history_end_year = 6000
hooks.annals = 1
hooks.annals_min_years = 100
hooks.books_oldest_first = 1
hooks.capped = 4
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
matter.allow_unredressed = 1
matter.besieged_min_lost = 3
matter.besieged_permille = 500
matter.besieged_window_years = 150
matter.blight_after_years = 50
matter.blight_min_strength = 3
matter.bonus_cap = 300
matter.candidates = 4
matter.dark = 0
matter.dark_reach_cells = 96
matter.deaths_cap = 200
matter.deaths_div = 20
matter.dominion_min_vassals = 2
matter.enabled = 1
matter.endings = 2
matter.endings_max = 4
matter.enmity_min_wars = 4
matter.events_cap = 200
matter.events_max = 12
matter.events_w = 10
matter.faith_min_towns = 1
matter.fallen_min_towns = 4
matter.fallen_min_years = 800
matter.fallen_window_years = 300
matter.floor = 0
matter.great_free = 1
matter.great_keyless = 0
matter.great_reach_permille = 250
matter.great_tied = 2
matter.hooks = 2
matter.keepers_max = 4
matter.keys_bound_max = 4
matter.keys_floor = 2
matter.keys_short = 0
matter.kind = 14
matter.lesser = 2
matter.lesser_max = 3
matter.lesser_min_score = 300
matter.links = 14
matter.margin = 46
matter.orders_max = 3
matter.realms_cap = 200
matter.realms_w = 40
matter.recent_cap = 150
matter.recent_window_years = 600
matter.refuge_max_towns = 2
matter.refuge_min_lost = 5
matter.relic_min_corruptions = 2
matter.ruins_cap = 240
matter.ruins_w = 60
matter.rumour_towns = 4
matter.rumours = 4
matter.rumours_per_side = 2
matter.scars_max = 3
matter.score = 1303
matter.scourge_min_raids = 3
matter.seats_max = 3
matter.side_pass = 0
matter.sideless = 0
matter.sides = 2
matter.sides_margin = 400
matter.sides_max = 4
matter.skipped = 0
matter.span_cap = 100
matter.thin = 0
matter.title_fallback = 0
matter.two_sided = 1
matter.voices = 2
matter.war_min_years = 15
matter.widened = 0
matter.witness_max = 4
matter.worthy_score = 300
monsters.new_kinds = 10,11,12,13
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
plans.rays_cut = 81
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
prizes.floor_guarded = 2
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
schema_version = 38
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
stages = elevation,hydrology,climate,biomes,resources,regions,chronology,history,routes,sites,marks,spellbooks,rock,plans,moods,creatures,structures,sky,hooks,matter
structures.attempts = 8
structures.burrow_cross = 1
structures.burrow_joins = 2
structures.burrow_mouth_max = 16
structures.burrow_mouth_min = 4
structures.burrow_reach = 8
structures.burrow_unplaced = 0
structures.burrow_vault_permille = 500
structures.burrows = 2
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
structures.count = 156
structures.damage_2 = 200
structures.damage_3 = 400
structures.damage_4 = 600
structures.entry_search = 64
structures.entry_unplaced = 0
structures.fallen_site_endings = 816
structures.floor_great = 1
structures.frontier = 0
structures.great = 89
structures.great_add = 4
structures.great_count = 3
structures.great_min = 12
structures.great_rank = 1
structures.ground_relaxed = 0
structures.hold_bare = 0
structures.hold_cellar_levels = 4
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
structures.hold_joined = 21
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
structures.hold_sunk = 21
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
structures.rooms_dropped = 25
structures.split_depth = 4
structures.split_permille = 350
structures.storeys_lost_2 = 1
structures.storeys_lost_3 = 2
structures.storeys_lost_4 = 6
structures.threshold_m = 4
structures.threshold_wet = 0
structures.unplanned = 2
structures.veil = 1
[tables]
age = 6
artifact = 12
artifact_holding = 28
artifact_kind = 15
beast = 5
beast_population = 632
biome = 12
book = 7
chronicle = 14
civilization = 11
climate = 1
creature_kind = 29
creature_place = 44
creature_rule = 74
culture = 6
derived_site = 143
dungeon = 30
dungeon_prize = 14
event = 1173
event_cause = 1074
event_kind = 149
event_kind_role = 425
event_kind_value = 241
event_participant = 2812
event_site = 144
event_value = 2136
faction = 14
figure = 83
god = 15
guild_kind = 6
land_mark = 380
land_mood = 50
layer = 20
matter = 3
matter_actor = 23
matter_dungeon = 3
matter_ending = 8
matter_event = 26
matter_hook = 8
matter_key = 5
matter_kind = 15
matter_link = 18
matter_place = 15
matter_rumour = 16
matter_side = 8
meta = 650
monster = 17
monster_kind = 13
pass = 3
phase = 22
plan_kit = 6
plan_part = 4141
quest_hook = 21
quest_hook_param = 50
quest_template = 26
quest_template_param = 64
race = 6
race_biome = 48
race_relation = 60
region = 51
region_biome = 255
region_border = 126
region_control = 44
region_name = 5
relation = 278
road = 145
rock_district = 676
settlement = 99
settlement_census = 1253
settlement_race = 133
site = 59
site_layout = 202
site_plan = 99
sky_constellation = 15
sky_day = 210
sky_line = 204
sky_star = 223
sky_tide = 15
spellbook = 14
structure = 156
structure_digger = 7
structure_item = 107
structure_kit = 13
structure_level = 247
structure_link = 2270
structure_room = 2192
structure_site = 152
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
events = 1173
events_awakening = 6
events_civ_founded = 8
events_settlement_founded = 8
events_quiet_era = 0
events_flare_up = 5
events_colony_founded = 91
events_became_village = 19
events_became_town = 52
events_became_city = 4
events_settlement_dwindled = 5
events_famine = 41
events_plague = 0
events_plague_spread = 77
events_succession_crisis = 17
events_civ_seceded = 3
events_settlement_abandoned = 0
events_capital_moved = 1
events_civ_ended = 0
events_ruin_faded = 0
events_claim = 33
events_war_declared = 15
events_battle = 23
events_battle_at_pass = 0
events_siege = 25
events_sacked = 6
events_settlement_captured = 9
events_peace = 3
events_truce = 6
events_region_ceded = 3
events_civ_conquered = 0
events_settlement_abandoned_to = 5
events_refugees_settled = 0
events_tribute = 5
events_war_won = 6
events_search_abandoned = 0
events_refuge_held = 0
events_plague_outbreak = 81
events_quiet_stretch = 9
events_claim_settlements = 0
events_settlements_ceded = 0
events_claim_dropped = 0
events_refuge_hidden = 0
events_region_renamed = 5
events_monster_appeared = 11
events_undead_rose = 3
events_monster_woke = 11
events_monster_slept = 17
events_monster_raid = 104
events_settlement_overrun = 4
events_monster_slain = 6
events_monster_driven_off = 2
events_monster_died = 6
events_beasts_bold = 1
events_outpost_built = 11
events_outpost_abandoned = 10
events_settlement_fled = 4
events_peoples_met = 15
events_disposition_turned = 3
events_refugees_arrived = 3
events_settlement_mixed = 3
events_standing_changed = 1
events_people_expelled = 0
events_alliance_formed = 17
events_alliance_renewed = 7
events_alliance_lapsed = 2
events_alliance_broken = 1
events_alliance_betrayed = 1
events_ally_joined_war = 5
events_ally_refused = 5
events_ally_withdrew = 0
events_allied_battle = 5
events_trade_opened = 20
events_trade_broken = 5
events_spoils_shared = 2
events_spoils_withheld = 0
events_alliance_spurned = 0
events_mine_opened = 1
events_arms_sold = 2
events_came_to_rule = 8
events_figure_died = 69
events_succession_disputed = 6
events_exiled = 3
events_reigned_at_end = 11
events_general_appointed = 8
events_battle_led = 22
events_fell_in_battle = 1
events_hero_rose = 4
events_monster_slain_by_hero = 3
events_hero_slain = 0
events_tower_founded = 5
events_book_written = 7
events_blight = 0
events_delving_deepened = 3
events_deep_woken = 0
events_deep_sealed = 0
events_hold_lost = 0
events_ally_aided_hold = 0
events_warren_delved = 3
events_warren_sealed = 0
events_divine_bless = 3
events_divine_curse = 3
events_divine_champion = 0
events_divine_monster = 3
events_divine_mark = 2
events_cult_founded = 2
events_cult_spread = 9
events_cult_adopted = 1
events_cult_suppressed = 1
events_tower_taken_up = 1
events_tower_abandoned = 4
events_artifact_made = 12
events_artifact_taken = 1
events_artifact_lost = 1
events_artifact_hoarded = 0
events_artifact_recovered = 0
events_artifact_buried = 0
events_artifact_corrupted = 0
events_bearer_corrupted = 0
events_artifact_cast_out = 0
events_tyranny = 0
events_vassal_submitted = 1
events_vassal_tribute = 3
events_vassal_joined_war = 1
events_vassal_refused = 0
events_vassal_rebelled = 0
events_vassal_freed = 0
events_vassal_absorbed = 0
events_overlord_defended = 0
events_cult_hidden = 2
events_faith_changed = 0
events_cult_uncovered = 0
events_guild_founded = 6
events_chapter_opened = 75
events_guild_driven_out = 0
events_guild_house_moved = 2
events_order_founded = 6
events_order_fought = 6
events_order_seat_lost = 1
events_order_bereft = 0
events_order_master = 1
events_order_chapter = 0
events_road_built = 10
events_pass_improved = 0
events_harbour_built = 0
events_voyage = 0
events_landfall = 0
events_sea_route_opened = 0
events_road_abandoned = 3
events_monster_moved = 1
civilizations = 11
civilizations_alive = 11
settlements = 99
settlements_standing = 84
regions_held = 28
census_rows = 1253
relations = 278
region_names = 5
beasts = 5
monster_kinds = 13
beast_populations = 632
monsters = 17
sites = 59
race_relations = 60
settlement_races = 133
figures = 83
books = 7
population = 188211
population_elf = 4635
population_goblin = 126968
population_dwarf = 11493
population_faerie = 5764
population_human = 28400
population_orc = 10951
settlements_standing_elf = 4
settlements_standing_goblin = 60
settlements_standing_dwarf = 4
settlements_standing_faerie = 8
settlements_standing_human = 4
settlements_standing_orc = 4
regions_held_elf = 1
regions_held_goblin = 18
regions_held_dwarf = 1
regions_held_faerie = 5
regions_held_human = 1
regions_held_orc = 2
[routes]
roads = 10
roads_by_trace = 0/9/1/0/0
pass_roads = 0
trails = 135
trails_untraced = 0
sea_routes = 0
road_cells = 1760
road_cells_shared_permille = 290
road_detour_p50_permille = 1123
road_detour_p90_permille = 2105
road_beach_permille = 0
fords = 56
bridges = 56
ferries = 0
ferry_cells = 0
trail_cells = 4577
settlements_unjoined = 2
trails_per_settlement_p50 = 3
open_at_end = 7/107/0
points_bytes = 5405
[derived_sites]
battles = 50
battlefields = 50
battlefields_at_pass = 0
battlefields_beside_road_permille = 20
barrows = 33
tombs = 44/39/5
burial_grounds = 12/13
graves = 0
ruins = 15
placement_fallbacks = 2
resting_artifacts = 0/0
dungeons = 30
dungeons_with_content = 17
dungeons_by_origin = 4/1/6/1/18
dungeon_inhabitants = 24/2/0/0/1/0/3/0
dungeon_goals = 15/1/2/4/0/2/6
dungeon_levels_p50 = 1
dens = 1/0
lost_artifacts = 1/0/0/1
fallen_temples = 0
prizes = 14
prizes_by_kind = 1/2/3/8
prize_items_by_class = 0/0/0/2/1
prize_items_by_quality = 0/3/0
prize_caches_by_kind = 5/0/2/0/1
prize_cache_worth = 1429/26/1108
dungeons_with_prize = 500
floor_item = 1
findable_prizes = 4
floor_findables = 2/0/2/0
event_site_rows = 144
[land_marks]
marks = 380
by_kind = 50/158/41/6/15/109/1/0
region_marks = 1/1/0
by_source = 50/158/41/6/15/104/4/1/0/1/0/0/0/0/0
radius_p50 = 4
radius_max = 12
at_max_permille = 15
battles_marked = 50/50
plague_villages_marked = 57/57
blights_marked = 0/0
refuges_marked = 1/1
covered_land_permille = 33
[spellbooks]
books = 7
copies = 14
copies_by_place = 7/4/3/0/0/0
copies_by_state = 5/5/0/4
copies_per_book = 2/3
books_with_one_copy = 1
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
hooks = 21
templates_present = 9
by_template = 1/0/0/0/0/0/0/2/1/0/0/0/0/0/0/2/0/0/1/0/3/0/3/0/6/2
by_class = 12/3/6
givers = 5/13/3/0
fallback = 0
capped = 4
floor_added = 0
floor_short = 0
variety_short = 0
dungeons_hooked = 13
prize_dungeons = 11
prize_dungeons_unhooked = 3
findables = 8
findables_hooked = 7
findable_prizes_hooked = 4/4
[great_matter]
kind = realm_besieged
title = The Narrowing of Gnuskirk
state = unredressed
floor = 0
score = 1303
margin = 46
candidates = 4
subject = 3/10
places = 6/5
places_by_role = 1/1/1/3/0/0/0/0
actors = 8
actors_by_role = 1/0/1/0/2/0/0/1/0/2/0/0/0/1
realms = 4
events = 12
keys = 5
keys_by_class = 4/1/0
key_holders = 3
keys_short = 0
great = 2/1
great_ties = 89:1:5,99:0:0,156:1:3
hooks = 2
hooks_by_tie = 0/0/2
lesser = 2
lesser_kinds = hidden_faith,scourge
thin = 0
widened = 0
sides = 2
sides_by_rule = 1/1/0/0/0/0/0/0/0/0/0
two_sided = 1
side_pass = 0
dark = 0
endings = 2
endings_by_outcome = 0/0/0/0/1/0/0/1/0/0/0/0
voices = 2
openers = 2/0/0/0
services = 0/1/1/0/0/0/0/0
stances = 1/1/0/0/2/0/1/0/1/2/0
uncommitted = 2
keys_by_reason = 1/0/0/1/1/0/1/1
links = 14
lesser_full = 2
rumours = 4
rumour_towns = 4
rumours_by_source = 2/1/1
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
plans = 99
standing = 84
ruins = 15
by_kit = 9/60/4/15/6/5
two_kit = 2
mixed = 3
walled = 14
gates = 253
field_gates = 71
streets = 819
lanes = 150
bridges = 92
landmarks = 97/11/1/8/6/0/1
landmarks_unplaced = 0
across_p50 = 142
across_max = 286
rays_cut_permille = 51
quays = 0
landings = 0
empty = 0
floor_applied = 0
parts = 4141
point_bytes = 46224
recentred = 5
squares = 97
civic = 70/23/5/17/56/44/0
civic_unplaced = 0
floor_missed = 0
access_lanes = 2
landmarks_by_access = 0
landmarks_unreached = 0
tunnels = 329
lot_rows = 1317
lots = 3667
lots_p50_town = 54
terraces = 1
trunks = 251
towers = 94
arcs = 340
galleries = 267
lots_below = 2012
dwellings_p50_town = 54
gate_only = 4
needle_capped = 0
great_missed = 0
dwelling_missed = 0
veiled = 8
landmarks_more = 0/0/0/0/1/51/8
hill = 0
mountain = 4
mountain_p_standing = 1000
governing = 44
gov_missed = 0
guild_halls = 79
guild_hall_unplaced = 0
shop_rows = 271
shops = 489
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
moods = 50
by_mood = 5/40/5
by_source = 0/0/0/0/0/0/0/4/14/0/5/1/8/4/4/1/1/3/0/0/4/0/1/0/0/0
region_moods = 4
foci = 8/4/4
blight_cores = 0/0
ended = 7
covered_land_permille = 0/44/1/46
foci_short = 0
bless_unplaced = 0
curse_unplaced = 0
court_unplaced = 0
corrupt_floor = 0/0
[creatures]
kinds = 29/74
places = 44
by_role = 12/0/8/18/0/6
by_anchor = 2/1/4/2/0/8/0/0/1/0/2/0/18/0/6
by_temper = 23/19/2
by_nature = 13/7/5/11/5/1/2/0
kinds_placed = 17
undead_places = 5
dungeons_occupied = 18/30
dungeons_undead = 2
mines_empty = 0/0/1/1
lairs_empty = 2/11/6/18
hearts = 17/6
dwellers = 6/16/1/1/3/5
friendly = 2/0
floor = 0/0/0/0
kin_removed = 0
[structures]
structures = 156
by_type = 5/2/0/1/0/11/18/1/4/5/12/33/64
by_family = 22/1/18/51/64
by_state = 79/14/9/43/11
sites = 92/29/15/14/2
holds = 64/60/54/1
child_mines = 1
hold_rooms = 782/469/64/354/372
hold_levels = 128/128/0
hold_fit = 21/0/0
hold_rooms_p50 = 25/8/68
hold_wear = 8/2/7/4
hold_shape = 64/55/4
hold_joins = 21/0/12
hold_breaks = 2/2/0
hold_items = 7/5/1
levels = 247/107/6
rooms = 2192/782
rooms_by_family = 195/30/124/184/1659
rooms_p50_by_family = 8/20/6/1/25
rooms_p50 = 6
rooms_max = 68
built = 33/195/9
mines = 16/30/30/1693
caverns = 974/88
crypts = 669/77/20/41
catacombs = 2/2
room_states = 2017/114/44/17
links = 156/1098/146/22/62/7/777/2
link_states = 2165/8/43/53/1
burrows = 0/0/2/0/1
items = 6/18/14/11/5/0/45/8
at_plots = 5
on_roads = 21
great = 89/99/156
rooms_dropped = 25
frontier = 0
ground = 0/0/0/0
unplanned = 2
point_bytes = 5645/15024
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
dd6a03f9ade0159cca52156c554eec11786fbc1e25593d9270d9946fbba873ce

$ worldgen-cli render --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --composite map
/home/you/.cache/the-unmapped/out/world-15629206466951235176.map.png
```

## The great matter

The world's great matter and its lesser matters, as the tools show them (`report --matter`; the game never announces it, the player finds it):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --matter
great matter: The Narrowing of Gnuskirk
A realm besieged; unredressed; score 1303
sides:
  1. The Warrens of Beenkgnazz (c10) wants to be restored; voice: Drizkork (f82); opens by standing with The Warrens of Beenkgnazz (c10) (against its foe: The Liemouvie Ring (c5)); court: Gnuskirk (s71)
  2. The Warrens of Skruz-Snugg (c2) wants to possess The Warrens of Beenkgnazz (c10); voice: Nagreezz (f74); opens by standing with The Warrens of Skruz-Snugg (c2) (its own work: A road given up); court: Skozz Hole (s6)
rumours:
  Snax-Gneek (s32): of the matter, approach; points at Gnuskirk (s71)
  Gnuskirk (s71): of side 1, seat; points at The Warrens of Beenkgnazz (c10)
  Skozz Hole (s6): of side 2, seat; points at The Warrens of Skruz-Snugg (c2)
  Skubkink (s49): of side 2, border; points at The Warrens of Beenkgnazz (c10)
actors:
  heir: The Warrens of Beenkgnazz (c10), victim of The Warrens of Skruz-Snugg (c2); side 1; wants to be restored
  threat: The Warrens of Skruz-Snugg (c2), holding Sleet-Snuzz (ar3); side 2; wants to possess The Warrens of Beenkgnazz (c10)
  people: Goblin (ra2)
  order: The Sworn Band of the Sable Hound (fa11), ally of The Warrens of Skruz-Snugg (c2); side 2; wants to possess The Warrens of Beenkgnazz (c10)
  witness: The Gnokkirk Horde (c3), refused The Warrens of Beenkgnazz (c10); uncommitted
  witness: The Bink-Zark Mob (c11), refused The Warrens of Beenkgnazz (c10); uncommitted
  voice: Drizkork (f82), speaks for The Warrens of Beenkgnazz (c10); side 1; wants to restore The Warrens of Beenkgnazz (c10)
  voice: Nagreezz (f74), speaks for The Warrens of Skruz-Snugg (c2); side 2; wants to possess The Warrens of Beenkgnazz (c10)
places:
  heart: Gnuskirk (s71) at (242, 484)
  approach: Snax-Gneek (s32) at (233, 453)
  stronghold: Skozz Hole (s6) at (368, 205); of The Warrens of Skruz-Snugg (c2)
  key place: Gnix (s7) at (465, 649)
  key place: Kagnox's Crag (si21) at (624, 248)
  key place: The Secret Pit of Iere (si41) at (554, 719)
events:
  5944: The Warrens of Skruz-Snugg and the Warrens of Beenkgnazz opened trade.
  5958: The Warrens of Beenkgnazz laid claim to Brandgap Plains, held by the Warrens of Skruz-Snugg.
  5963: The Warrens of Skruz-Snugg under Korkzeek declared war on the Warrens of Beenkgnazz over the Bloody Steppe.
  5963: Weary of war, the Gnokkirk Horde would not take up arms for the Warrens of Beenkgnazz against the Warrens of Skruz-Snugg.
  5963: Fearing the strength of the foe, the Bink-Zark Mob would not take up arms for the Warrens of Beenkgnazz against the Warrens of Skruz-Snugg, and its ally did not forget it.
  5965: The Warrens of Skruz-Snugg defeated the Warrens of Beenkgnazz in the Bloody Steppe; 217 of the defeated and 53 of the victors fell.
  5965: The Warrens of Skruz-Snugg took Slug from the Warrens of Beenkgnazz; 119 died.
  5971: The Warrens of Beenkgnazz defeated the Warrens of Skruz-Snugg in the Bloody Steppe; 339 of the defeated and 48 of the victors fell.
  5978: The Warrens of Skruz-Snugg took Nog from the Warrens of Beenkgnazz; 106 died.
  5981: The Warrens of Skruz-Snugg took Skubkink from the Warrens of Beenkgnazz; 104 died.
  5981: The Warrens of Beenkgnazz sued the Warrens of Skruz-Snugg for peace after 18 years of war.
  5981: The Warrens of Beenkgnazz paid tribute to the Warrens of Skruz-Snugg; 457 were carried off.
endings:
  1. restore The Warrens of Beenkgnazz (c10); to The Warrens of Beenkgnazz (c10); The Warrens of Skruz-Snugg (c2) loses; favoured by The Warrens of Beenkgnazz (c10), Drizkork (f82)
  2. possess The Warrens of Beenkgnazz (c10); to The Warrens of Skruz-Snugg (c2); The Warrens of Beenkgnazz (c10) loses; favoured by The Warrens of Skruz-Snugg (c2), The Sworn Band of the Sable Hound (fa11), Nagreezz (f74)
keys:
  bound: Glosthi (ar1) at Gnix (s7); held by The Gnokkirk Horde (c3)
  bound: Sleet-Snuzz (ar3) at Skozz Hole (s6); held by The Warrens of Skruz-Snugg (c2); forged for The Warrens of Skruz-Snugg (c2)
  bound: item (pz6) at Kagnox's Crag (si21); near
  bound: annals (ch10) at Gnuskirk (s71); held by The Warrens of Beenkgnazz (c10); named in The Warrens of Beenkgnazz (c10)
  great: item (pz8) at The Secret Pit of Iere (si41); prize of x89
great dungeons:
  The Secret Pit of Iere (si41): kin
  The Pit of Uz'baaz (si52): free
  den (si202): near
hooks:
  A hidden sanctum: The Gnokkirk Horde (c3) -> The Secret Pit of Iere (si41)
  Talk of treasure: Skronub (s54) -> Kagnox's Crag (si21)
crosses:
  The Whisper in the Secret Pit of Iere: shares The Gnokkirk Horde (c3)
  The Whisper in the Secret Pit of Iere: meets at Gnix (s7)
  The Whisper in the Secret Pit of Iere: meets at The Secret Pit of Iere (si41)
  The Whisper in the Secret Pit of Iere: shares the hook A hidden sanctum
  The Whisper in the Secret Pit of Iere: is bound to The Gnokkirk Horde (c3)
  The Whisper in the Secret Pit of Iere: is bound to The Warrens of Beenkgnazz (c10)
  The Terror of Kraz's Crag: shares The Warrens of Skruz-Snugg (c2)
  The Terror of Kraz's Crag: shares The Gnokkirk Horde (c3)
  The Terror of Kraz's Crag: shares Nagreezz (f74)
  The Terror of Kraz's Crag: meets at Skozz Hole (s6)
  The Terror of Kraz's Crag: is bound to The Realm of Lecier (c1)
  The Terror of Kraz's Crag: is bound to The Warrens of Skruz-Snugg (c2)
  The Terror of Kraz's Crag: is bound to The Liemouvie Ring (c5)
  The Terror of Kraz's Crag: is bound to The Warrens of Beenkgnazz (c10)

lesser matter 2: The Whisper in the Secret Pit of Iere
A hidden faith; contained; score 1257
sides:
  1. The Grovellers of Iere (fa12) wants to restore The Grovellers of Iere (fa12); voice: none; opens by standing with The Grovellers of Iere (fa12) (its god's work: Iere (g12)); court: Gnix (s7)
  2. The Gnokkirk Horde (c3) wants to destroy The Grovellers of Iere (fa12); voice: Slik-Gnux (f75); opens by standing with The Gnokkirk Horde (c3) (its own work: A lair near a town); court: Gnix (s7)
rumours:
  Skrurk (s55): of the matter, approach; points at The Secret Pit of Iere (si41)
  Gnix (s7): of side 1, seat; points at The Grovellers of Iere (fa12)
  Gnix (s7): of side 2, seat; points at The Gnokkirk Horde (c3)
  Skrurk (s55): of side 2, border; points at The Grovellers of Iere (fa12)
actors:
  party: The Grovellers of Iere (fa12), victim of The Gnokkirk Horde (c3); side 1; wants to restore The Grovellers of Iere (fa12)
  patron: Iere (g12), patron of The Grovellers of Iere (fa12); side 1; wants to restore The Grovellers of Iere (fa12)
  warden: The Gnokkirk Horde (c3), holding The Secret Pit of Iere (si41); side 2; wants to destroy The Grovellers of Iere (fa12)
  voice: Slik-Gnux (f75), speaks for The Gnokkirk Horde (c3); side 2; wants to destroy The Grovellers of Iere (fa12)
places:
  heart: The Secret Pit of Iere (si41) at (554, 719)
  approach: Skrurk (s55) at (529, 683)
  seat: Gnix (s7) at (465, 649); of The Gnokkirk Horde (c3)
events:
  5077: Angered by an oath broken, Iere the Keeper of Oaths turned the fortunes of war against the Gnokkirk Horde.
  5078: In the name of Iere the Keeper of Oaths, Gatch founded the Grovellers of Iere at the Bone-House of Iere in Gnix.
  5085: The Gnokkirk Horde under Zutchskik put down the Grovellers of Iere, and its faithful fled into hiding.
  5085: Put down by the Gnokkirk Horde, the faithful of the Grovellers of Iere kept their rites in secret in Gnix.
  5085: Outlawed by the Gnokkirk Horde, the faithful of the Grovellers of Iere gathered in hidden rooms of Skrink-Snib.
  5975: Angered by a call to arms refused, Iere the Keeper of Oaths turned the fortunes of war against the Gnokkirk Horde.
endings:
  1. restore The Grovellers of Iere (fa12); to The Grovellers of Iere (fa12); The Gnokkirk Horde (c3) loses; favoured by The Grovellers of Iere (fa12), Iere (g12)
  2. destroy The Grovellers of Iere (fa12); to The Gnokkirk Horde (c3); The Grovellers of Iere (fa12) loses; exposed; favoured by The Gnokkirk Horde (c3), Slik-Gnux (f75)
hooks:
  A hidden cult in a town: The Gnokkirk Horde (c3) -> Gnix (s7)
  A hidden cult in a town: The Gnokkirk Horde (c3) -> Skrink-Snib (s17)
  A hidden sanctum: The Gnokkirk Horde (c3) -> The Secret Pit of Iere (si41)
  A vassal's grievance: The Skrab Mob (c8) -> The Gnokkirk Horde (c3)

lesser matter 3: The Terror of Kraz's Crag
A scourge; asleep; score 792
sides:
  1. The Realm of Lecier (c1) wants to destroy The Brood of Kraz (m13); voice: Glenos (f73); opens by standing with The Realm of Lecier (c1) (its own work: Talk of treasure); court: Simi (s2)
  2. The Teeth of Gededus (fa3) wants to keep The Brood of Kraz (m13); voice: none; opens by standing with The Teeth of Gededus (fa3) (its god's work: Gededus (g15)); court: The Pit of Gededus (si15)
  3. The Liemouvie Ring (c5) wants to keep The Brood of Kraz (m13); voice: Wiou (f77); opens by standing with The Liemouvie Ring (c5) (its own work: A creature to seek); court: Tisiask (s62)
  4. The Warrens of Skruz-Snugg (c2) wants to wake The Brood of Kraz (m13); voice: Nagreezz (f74); opens by standing with The Warrens of Skruz-Snugg (c2) (its own work: A road given up); court: Skozz Hole (s6); the dark party
rumours:
  Beamrum (s86): of the matter, approach; points at Kraz's Crag (si43)
  Simi (s2): of side 1, seat; points at The Realm of Lecier (c1)
  Naendnae (s3): of side 1, border; points at The Brood of Kraz (m13)
  Skozz Hole (s6): of side 2, seat; points at The Teeth of Gededus (fa3)
  Tisiask (s62): of side 3, seat; points at The Liemouvie Ring (c5)
  Faeshtwi Hollow (s83): of side 3, border; points at The Brood of Kraz (m13)
  Skozz Hole (s6): of side 4, seat; points at The Warrens of Skruz-Snugg (c2)
  Skubkink (s49): of side 4, border; points at The Brood of Kraz (m13)
actors:
  threat: The Brood of Kraz (m13)
  patron: Gededus (g15), patron of The Brood of Kraz (m13)
  party: The Realm of Lecier (c1), enemy of The Warrens of Skruz-Snugg (c2); side 1; wants to destroy The Brood of Kraz (m13)
  party: The Teeth of Gededus (fa3); side 2; wants to keep The Brood of Kraz (m13)
  party: The Liemouvie Ring (c5), enemy of The Warrens of Skruz-Snugg (c2); side 3; wants to keep The Brood of Kraz (m13)
  party: The Warrens of Skruz-Snugg (c2), enemy of The Realm of Lecier (c1); side 4; wants to wake The Brood of Kraz (m13)
  holder: The Duchy of Rudgor (c7), ally of The Warrens of Skruz-Snugg (c2); side 4; wants to wake The Brood of Kraz (m13)
  witness: The Gnokkirk Horde (c3), enemy of The Realm of Lecier (c1); uncommitted
  voice: Glenos (f73), speaks for The Realm of Lecier (c1); side 1; wants to destroy The Brood of Kraz (m13)
  voice: Wiou (f77), speaks for The Liemouvie Ring (c5); side 3; wants to keep The Brood of Kraz (m13)
  voice: Nagreezz (f74), speaks for The Warrens of Skruz-Snugg (c2); side 4; wants to wake The Brood of Kraz (m13)
places:
  heart: Kraz's Crag (si43) at (334, 620)
  approach: Beamrum (s86) at (350, 615)
  stronghold: Simi (s2) at (151, 530); of The Realm of Lecier (c1)
  stronghold: The Pit of Gededus (si15) at (368, 205); of The Teeth of Gededus (fa3)
  stronghold: Tisiask (s62) at (825, 280); of The Liemouvie Ring (c5)
  stronghold: Skozz Hole (s6) at (368, 205); of The Warrens of Skruz-Snugg (c2)
events:
  5536: The Duchy of Rudgor sent settlers from Ashumwick to found Beamrum in Whinfurrow Leas.
  5561: Bontham in Waneshaw grew into a city.
  5586: Alinwick in the Sleeping Weald grew into a city.
  5669: Angered by the felling of the wild and a city grown great, Gededus the Hunter in the Green loosed the Brood of Kraz, a brood of wyverns, against the Duchy of Rudgor.
  5678: The Brood of Kraz stooped on Naendnae; 50 died.
  5685: The Brood of Kraz came screaming down on Snirksneex; 57 died.
  5690: The Brood of Kraz came screaming down on Aethsor; 53 died.
  5690: The Realm of Lecier drove the Brood of Kraz back to their lair in Whinfurrow Leas.
endings:
  1. destroy The Brood of Kraz (m13); to The Realm of Lecier (c1); The Brood of Kraz (m13) loses; favoured by The Realm of Lecier (c1), Glenos (f73)
  2. keep The Brood of Kraz (m13); to The Teeth of Gededus (fa3); The Realm of Lecier (c1) loses; favoured by The Teeth of Gededus (fa3)
  3. keep The Brood of Kraz (m13); to The Liemouvie Ring (c5); The Realm of Lecier (c1) loses; favoured by The Liemouvie Ring (c5), Wiou (f77)
  4. wake The Brood of Kraz (m13); to The Warrens of Skruz-Snugg (c2); The Realm of Lecier (c1) loses; loosed; favoured by The Warrens of Skruz-Snugg (c2), The Duchy of Rudgor (c7), Nagreezz (f74)
hooks:
  A relic lost: The Realm of Lecier (c1) -> The Silver Hauberk of Onntha (ar2)
  A lair near a town: Beamrum (s86) -> The Brood of Kraz (m13)
```

## The history report

The history of the same world, as a readable report (`--level full` lists every event; the excerpt is cut at each `...`):

```
$ worldgen-cli report --db ~/.cache/the-unmapped/out/world-15629206466951235176.db --history
# worldgen history v24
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
threshold = 46
events = 1173
shown = 232
== a1 The Age of Elves: 0-2093
-- p1 opening: 0-149, 150 years; trigger e1; 8 events
...
[civilizations]
c1 The Realm of Lecier
  race: Elf (ra1)
  home: The Ruin of Vaenies (rg34), temperate_forest
  founded: 0 in The Age of Elves (a1), e2
  capital: Simi (s2)
  peak regions: 2, 1675-2544
  peak population: 7522 in 2543
  settlements: 9 founded, 4 held at the end, 4 ruined
  wars: 0 declared, 6 defended; won 0, lost 4, drawn 2, open 0
  adversaries: 12
    The Warrens of Skruz-Snugg (c2): 3 wars, won 0, lost 1, drawn 2, open 0, 2548-3980; now at peace
    The Gnokkirk Horde (c3): 3 wars, won 0, lost 3, drawn 0, open 0, 2544-3966; now at peace
  events: 161
  fate: alive in 6000: 1 region, 4 settlements, population 4635
  milestones: 4
...
[present]
year: 6000
civilizations alive: 11 of 11
...
c10 The Warrens of Beenkgnazz: 1 region, 1 settlement, population 4412
c11 The Bink-Zark Mob: 3 regions, 6 settlements, population 11733
regions: 51; held 28, free 23
settlements: 99; thriving 78, declining 6, ruined 15
settlement kinds: hamlet 2, village 36, town 51, city 2, fortress 8
largest settlement: Ashodwick (s69), population 15882
ruins: 15
  s1 Vaenies in The Ruin of Vaenies (rg34): ruined 2550, e113 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s5 Arvies in Yewholt (rg39): ruined 2545, e101 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s38 Nathanae in Yewholt (rg39): ruined 3015, e200 sacked by The Gnokkirk Horde (c3); last held by The Realm of Lecier (c1)
  s40 Slibuk Pit in The Steppes of Bones (rg7): ruined 2995, e185 overrun by Skragbazz (m7); last held by The Warrens of Skruz-Snugg (c2)
  s50 Thaeond in Yewholt (rg39): ruined 3341, e263 sacked by The Warrens of Skruz-Snugg (c2); last held by The Realm of Lecier (c1)
  s58 Gnuk in The Bloody Steppe (rg30): ruined 5068, e578 overrun by The Dead of the Bloody Steppe (m12); last held by The Gnokkirk Horde (c3)
  s65 Favaewhae Glade in Briarbrake (rg13): ruined 5107, e620 abandoned for fear of Edint (m11), survivors to Tisiask (s62); last held by The Liemouvie Ring (c5)
  s66 Glotwyss in Briarbrake (rg13): ruined 5912, e1058 abandoned for fear of Uz'baaz the Hungering (m16), survivors to Tisiask (s62); last held by The Liemouvie Ring (c5)
  s68 Sotwee Glade in Knight's Weir (rg41): ruined 5735, e904 abandoned after plague, survivors to Glaewie Glade (s64); last held by The Miaflie Court (c6)
  s73 Volae Hollow in Briarbrake (rg13): ruined 5887, e1035 abandoned for fear of Uz'baaz the Hungering (m16), survivors to Glotwyss (s66); last held by The Liemouvie Ring (c5)
  s78 Twialiaglo in Briarbrake (rg13): ruined 5888, e1040 abandoned for fear of Uz'baaz the Hungering (m16), survivors to Glotwyss (s66); last held by The Liemouvie Ring (c5)
  s82 Alinwick in The Cinder Wood (rg48): ruined 5681, e841 sacked by The Gnokkirk Horde (c3); last held by The Duchy of Rudgor (c7)
  s84 Shie Hollow in Northeast Wood (rg12): ruined 5731, e899 sacked by The Warrens of Skruz-Snugg (c2); last held by The Liemouvie Ring (c5)
  s89 Mawiath Hollow in Northeast Wood (rg12): ruined 5844, e989 overrun by Uz'baaz the Hungering (m16); last held by The Liemouvie Ring (c5)
  s97 Kruk in The Forsaken Steppe (rg35): ruined 5980, e1142 overrun by The Dead of the Grim Steppe (m17); last held by The Warband of Kal (c9)
hidden refuges: 0 of 0 founded by flight
open wars: 0
standing claims: 5
  e638 5147 The Realm of Lecier (c1) on The Gnokkirk Horde (c3): Yewholt (rg39)
  e711 5261 The Skrab Mob (c8) on The Duchy of Rudgor (c7): Whinfurrow Leas (rg40)
  e764 5561 The Duchy of Rudgor (c7) on The Skrab Mob (c8): Yewholt (rg39)
  e775 5638 The Warband of Kal (c9) on The Gnokkirk Horde (c3): The Bloody Steppe (rg30)
  e995 5853 The Skrab Mob (c8) on The Warrens of Beenkgnazz (c10): The Bloody Steppe (rg30)
renamed regions: 5
  rg24: The Grim Steppe since 5951, e1100 after e1098 battle; formerly Wayfarer's Steppes (slaughter)
  rg30: The Bloody Steppe since 5048, e557 after e552 battle_led; formerly The Mute Steppe (slaughter)
  rg34: The Ruin of Vaenies since 2550, e115 after e113 sacked; formerly Stagbarrow Tangle (capital_sack)
  rg35: The Forsaken Steppe since 5980, e1143 after e1142 settlement_overrun; formerly Drover's Fall (ravage)
  rg48: The Cinder Wood since 5681, e844 after e841 sacked; formerly The Sleeping Weald (great_sack)
[monsters]
monsters: 17; awake 0, asleep 2, slain 9, died 6
  m13 The Brood of Kraz: Wyvern, asleep, lair Kraz's Crag (si43) in Whinfurrow Leas (rg40), since 5669 e824, raids 3, killed 160, hoard 0
  m14 Ithonaeglie the Red: Dragon, asleep, lair Ithonaeglie's Deep (si45) in Southeast Moor (rg36), since 5672 e826, raids 0, killed 0, hoard 0
  m16 Uz'baaz the Hungering: Ogre, slain by Whiesh Ogrebane (f67) of The Liemouvie Ring (c5), lair The Pit of Uz'baaz (si52) in Northeast Wood (rg12), since 5841 e983, raids 12, killed 181, hoard 6, ended 5922 e1061
  m7 Skragbazz: Troll, slain by The Warrens of Skruz-Snugg (c2), lair The Den of Skragbazz (si14) in The Steppes of Bones (rg7), since 2994 e183, raids 9, killed 639, hoard 107, ended 3037 e224
  and 13 more
[sites]
sites: 59; open 21; lairs 22, outposts 11, mines 1, towers 5, shrines 2, temples 2, sanctums 1
[peoples]
pairs: 15; met 15; hatred 3, wariness 8, friendship 4
  Elves and Goblins: wariness -400, met 2094 e33, turned 4701 e506 from hatred
  Goblins and Humans: friendship 249, met 5036 e528, turned 5806 e954 from wariness
  Dwarves and Faeries: friendship 349, met 4226 e410, turned 4676 e504 from wariness
mixed: 2 settlements at E; refugees: 3 arrivals, 9224 people; expelled: 0 times, 0 people
[alliances]
alliances: 17 formed, 13 standing at E; ended: 2 lapsed, 1 broken, 0 spurned, 1 betrayed, 0 with a realm
  c2 The Warrens of Skruz-Snugg and c3 The Gnokkirk Horde: 2567-5041, against c1 The Realm of Lecier, e129; renewed 16; joined 2, refused 0; spoils 2 granted, 0 withheld; betrayed e534
  c1 The Realm of Lecier and c5 The Liemouvie Ring: 4226-E, by origin, e405; renewed 11; joined 1, refused 0
  c1 The Realm of Lecier and c6 The Miaflie Court: 4226-E, by origin, e406; renewed 11
  c5 The Liemouvie Ring and c6 The Miaflie Court: 4235-E, in friendship, e417; renewed 11
  c4 The Hold of Girinnam and c6 The Miaflie Court: 5056-E, after trade, e567; renewed 6
  c4 The Hold of Girinnam and c5 The Liemouvie Ring: 5071-E, after trade, e582; renewed 6
  c2 The Warrens of Skruz-Snugg and c8 The Skrab Mob: 5226-E, in friendship, e685; renewed 5; joined 1, refused 0
  c3 The Gnokkirk Horde and c9 The Warband of Kal: 5646-E, in friendship, e787; renewed 2
  c2 The Warrens of Skruz-Snugg and c7 The Duchy of Rudgor: 5656-E, after trade, e796; renewed 2; joined 0, refused 1
  c2 The Warrens of Skruz-Snugg and c9 The Warband of Kal: 5665-E, in friendship, e814; renewed 2
  and 4 more
calls to arms: 5 joined (3 in defence, 2 in attack), 5 refused, 0 withdrew; wars with an ally: 5 of 15
spoils: 2 owed, 2 granted, 0 withheld; 480 people owed, 480 granted
largest bloc: 352 permille, c9 with c2, c3, c8 in 5681
trade: 20 opened, 15 standing at E; broken 5 (war 5, cooled 0, out of reach 0); arms sold 2
[vassalage]
vassalage: 1 submitted (1 after a war, 0 under threat), 1 standing at E; ended: 0 won in war, 0 by a truce, 0 at the overlord's fall, 0 by the overlord's submission, 0 by weakness, 0 released, 0 let go, 0 absorbed, 0 with the vassal's end
  c8 The Skrab Mob under c3 The Gnokkirk Horde: 5664-E, after a war, e812; tribute 3 times, 1361 people; joined 1, refused 0
calls: 1 joined (0 in defence, 1 in attack), 0 refused (0 excused); overlords came 0
rebellions: 0; won 0, truce 0, lost 0, open at E 0
[figures]
figures: 83; rulers 50, claimants 3, generals 8, heroes 4, casters 6, champions 0, prophets 2, smiths 7, founders 3; alive at the end 13
  f8 Glefes the Learned: caster of The Realm of Lecier (c1), Elven, 2174-2894; 3 books; died 2894 e172
  f30 Keenk: general of The Gnokkirk Horde (c3), Goblin, 5018-5061; 5 battles led, 4 won; died 5061 e571
  f45 Tant: general of The Duchy of Rudgor (c7), Human, 5185-5244; 5 battles led, 2 won; died 5244 e696
  f15 Kuskonk Trollbane: hero of The Gnokkirk Horde (c3), Goblin, 3406-3444; slew Drork-Bizz Stonehide (m8); died 3444 e305
  f34 Greegneez the Old: ruler of The Gnokkirk Horde (c3), Goblin, 5026-5063, reigned 5042-5063 (warlike); founded fa10 The Sworn Band of the Watchfire; died 5063 e573
  f24 Kaz: founder of The Warrens of Skruz-Snugg (c2), Goblin, 4243-4286; died 4286 e441
  and 77 more
books: 7
[pantheon]
gods: 15; acts: 11 (bless 3, curse 3, champion 0, monster 3, mark 2); flares: 1
  g15 Gededus the Hunter in the Green (neutral, wild): acts 4 (curse 1, monster 3); cult fa3 The Teeth of Gededus
  g12 Iere the Keeper of Oaths (good, oaths): acts 3 (bless 1, curse 2); cult fa12 The Grovellers of Iere
  g11 Naenmi the Lamp of the Wise (good, lore): acts 2 (bless 1, mark 1)
  g13 Slizzgeeg the Burner of Halls (evil, ruin): acts 1 (mark 1)
  g14 Teackhear the Shield of Battles (neutral, war): acts 1 (bless 1)
[faiths]
faiths: 2 (religions 1, cults 0, hidden 1, ended 0); realms with a faith at E 1; hidden in 2 settlements at E; faiths changed 0; uncovered 0
  fa3 The Teeth of Gededus, of g15 Gededus: religion; founded 2995 e186 by f9 Skreekeenk at si15 The Pit of Gededus in s6 Skozz Hole; religion of c2 The Warrens of Skruz-Snugg since 3194; cult in c3 The Gnokkirk Horde, c7 The Duchy of Rudgor, c8 The Skrab Mob, c1 The Realm of Lecier, c6 The Miaflie Court, c5 The Liemouvie Ring, c4 The Hold of Girinnam, c9 The Warband of Kal, c10 The Warrens of Beenkgnazz; spread 9: c3 The Gnokkirk Horde 3269, c7 The Duchy of Rudgor 5186, c8 The Skrab Mob 5261, c1 The Realm of Lecier 5286 and 5 more; present
  fa12 The Grovellers of Iere, of g12 Iere: hidden cult; founded 5078 e588 by f36 Gatch at si40 The Bone-House of Iere in s7 Gnix; hidden in s7 Gnix since 5085, s17 Skrink-Snib since 5085; hidden at si41 The Secret Pit of Iere since 5085 e596
[guilds]
guilds: 6 (by a figure of the chronicle 3, 0 of them exiles or outlaws; by a founder of record 3); chapters at E 78 in 11 realms; opened 75 (by link 29, by word 6, at the end 2, returned 0); driven out 0; houses moved 2
  fa1 The Free Company of the Swift Arrow, Company of arms: founded 2544 e98 by f5 Thievaerae (a general) in s1 Vaenies of c1 The Realm of Lecier; house si10 The Hall of the Swift Arrow in s2 Simi; chapters at E 9 in 5 realms: c4 The Hold of Girinnam 3, c7 The Duchy of Rudgor 3, c1 The Realm of Lecier 1, c5 The Liemouvie Ring 1 and 1 more; houses moved 1
  fa2 The Open Eye Conclave, College of mages: founded 2549 e110 by f8 Glefes the Learned (a caster of a tower) in s1 Vaenies of c1 The Realm of Lecier; house si11 The Library of the Open Eye in s3 Naendnae; chapters at E 9 in 5 realms: c4 The Hold of Girinnam 3, c1 The Realm of Lecier 2, c7 The Duchy of Rudgor 2, c5 The Liemouvie Ring 1 and 1 more; houses moved 1
  fa4 The Red Fang Band, War band: founded 3417 e298 by f15 Kuskonk Trollbane (a hero) in s7 Gnix of c3 The Gnokkirk Horde; house si19 The Red Fang Pit in s7 Gnix; chapters at E 14 in 6 realms: c2 The Warrens of Skruz-Snugg 3, c3 The Gnokkirk Horde 3, c8 The Skrab Mob 3, c9 The Warband of Kal 2 and 2 more
  fa7 The Coven of the Weeping Eye, Dark college: founded 4270 e435 by f24 Kaz (a founder of record) in s6 Skozz Hole of c2 The Warrens of Skruz-Snugg; house si28 The Undercroft of the Weeping Eye in s6 Skozz Hole; chapters at E 8 in 6 realms: c3 The Gnokkirk Horde 3, c2 The Warrens of Skruz-Snugg 1, c8 The Skrab Mob 1, c9 The Warband of Kal 1 and 2 more
  fa8 The Loaded Dice of Gnix, Thieves' guild, hidden: founded 4307 e458 by f26 Sluzz (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si30 The Loaded Dice Cellar in s7 Gnix; chapters at E 23 in 11 realms: c2 The Warrens of Skruz-Snugg 3, c3 The Gnokkirk Horde 3, c4 The Hold of Girinnam 3, c7 The Duchy of Rudgor 3 and 7 more
  fa9 The Brethren of the Hidden Thorn, Assassins' guild, hidden: founded 4601 e498 by f27 Geenk (a founder of record) in s7 Gnix of c3 The Gnokkirk Horde; house si31 The Quiet House of the Hidden Thorn in s7 Gnix; chapters at E 15 in 11 realms: c3 The Gnokkirk Horde 3, c4 The Hold of Girinnam 3, c1 The Realm of Lecier 1, c2 The Warrens of Skruz-Snugg 1 and 7 more
[orders]
orders: 6 (by rulers 5, heroes 1, champions 0); at E serving 6, in exile 0, keeping watch 0, disbanded 0; seats lost 1; masters 1; chapters at E 0
  fa5 The Sworn Band of the Red Spear (hunt): founded 3417 e299 by f15 Kuskonk Trollbane (a hero) for c3 The Gnokkirk Horde; sworn to c3 The Gnokkirk Horde; seat si20 The Den of the Red Spear in s7 Gnix; serving c3 The Gnokkirk Horde; fought 3
  fa6 The Grey Tower Wardens (border): founded 3967 e361 by f21 Nimes (a ruler) for c1 The Realm of Lecier; sworn to c1 The Realm of Lecier; seat si24 The Bower of the Grey Tower in s2 Simi; serving c1 The Realm of Lecier; fought 1
  fa10 The Sworn Band of the Watchfire (border): founded 5049 e562 by f34 Greegneez the Old (a ruler) for c3 The Gnokkirk Horde; sworn to c3 The Gnokkirk Horde; seat si55 The Den of the Watchfire in s8 Slinkbat Hole; serving c3 The Gnokkirk Horde; masters f42 Grug-Snink Wyrmbane; fought 1
  fa11 The Sworn Band of the Sable Hound (border): founded 5049 e563 by f35 Krux-Krigg (a ruler) for c2 The Warrens of Skruz-Snugg; sworn to c2 The Warrens of Skruz-Snugg; seat si38 The Den of the Sable Hound in s6 Skozz Hole; serving c2 The Warrens of Skruz-Snugg
  fa13 The Knights of the Long Wall (border): founded 5701 e875 by f57 Alom (a ruler) for c7 The Duchy of Rudgor; sworn to c7 The Duchy of Rudgor; seat si48 Long Wall Keep in s69 Ashodwick; serving c7 The Duchy of Rudgor; fought 1
  fa14 The Chief's Blades of the Red Rampart (border): founded 5844 e991 by f65 Kuz (a ruler) for c9 The Warband of Kal; sworn to c9 The Warband of Kal; seat si53 The War Hall of the Red Rampart in s88 Boz'uguum; serving c9 The Warband of Kal
[roads]
roads: 10 (trade 10, opening 0, realm 0, pass 0); open at E 7; abandoned 3; passes improved 0; cuts 0; bridges 0
sea: none
  e165 2844 road s14 Zodrib Pit (c2) - s17 Skrink-Snib (c3): trade, 2 borders; abandoned 5932 e1072 (lost); ends grew 4704/4470 to 2293/2829
  e486 4376 road s56 Dondkuk (c4) - s62 Tisiask (c5): trade, 2 borders; open; ends grew 5101/428 to 6000/1431
  e497 4526 road s56 Dondkuk (c4) - s63 Fiwiety Hollow (c6): trade, 3 borders; open; ends grew 5101/467 to 6000/1499
  e729 5336 road s62 Tisiask (c5) - s63 Fiwiety Hollow (c6): trade, 4 borders; open; ends grew 1235/1486 to 1431/1499
  e748 5436 road s18 Grutch (c2) - s71 Gnuskirk (c8): trade, 1 borders; abandoned 5665 e813 (lost); ends grew 2607/1928 to 3367/4623
  e769 5611 road s69 Ashodwick (c7) - s23 Skot Pit (c8): trade, 1 borders; open; ends grew 10087/3456 to 15882/4588
  e922 5760 road s87 Aam'ugag Fort (c9) - s9 Skrork-Zot Hole (c2): trade, 1 borders; open; ends grew 2613/2823 to 7575/3087
  e996 5854 road s87 Aam'ugag Fort (c9) - s16 Slug (c10): trade, 1 borders; abandoned 5966 e1125 (lost); ends grew 4102/1134 to 7070/1075
[artifacts]
artifacts: 12 (kept 8, borne 1, hoarded 0, lost 1, buried 0, enshrined 2); made by smiths 7 (for other realms 0), casters 4, gods 1; of deep iron 0; changed hands 2; evil 1, rulers corrupted 0, bearers corrupted 0, cast out 0, dark deeds 0
  ar11 The Red Hammer of Ald'shol, a hammer: made 5871 e1021 by g13 Slizzgeeg for c9 The Warband of Kal; kept by c9 The Warband of Kal at s87 Aam'ugag Fort since 5871 e1021; evil
  ar2 The Silver Hauberk of Onntha, a hauberk: made 3952 e332 by f18 Siellie of c1 The Realm of Lecier for c1 The Realm of Lecier; lost in rg34 The Ruin of Vaenies since 3953 e337
  ar6 Gliawietae, an orb: made 5223 e679 by f32 Ialltee of c5 The Liemouvie Ring at si32 Ialltee's Moonspire for c5 The Liemouvie Ring; at si32 Ialltee's Moonspire since 5261 e712
  ar9 Sygleell, a staff: made 5793 e942 by f61 Feevae of c5 The Liemouvie Ring at si49 The Thorn-Tower of Feevae for c5 The Liemouvie Ring; at si49 The Thorn-Tower of Feevae since 5795 e943
  ar10 The Moon-Staff of Mieshvo, a staff: made 5828 e973 by f64 Viaskta of c5 The Liemouvie Ring at si49 The Thorn-Tower of Feevae for c5 The Liemouvie Ring; borne by f64 Viaskta of c5 The Liemouvie Ring since 5828 e973
  ar1 Glosthi, an axe: made 2544 e97 by f6 Eleinn of c1 The Realm of Lecier for c1 The Realm of Lecier; kept by c3 The Gnokkirk Horde at s7 Gnix since 5061 e571
  ar3 Sleet-Snuzz, an axe: made 5041 e537 by f31 Skrograt of c2 The Warrens of Skruz-Snugg for c2 The Warrens of Skruz-Snugg; kept by c2 The Warrens of Skruz-Snugg at s6 Skozz Hole since 5951 e1097
  ar7 Giltald, a helm: made 5669 e822 by f54 Ashock of c7 The Duchy of Rudgor for c7 The Duchy of Rudgor; kept by c7 The Duchy of Rudgor at s69 Ashodwick since 5868 e1017
  and 4 more
[stats]
end_year = 6000
events = 1173
summary_threshold = 46
summary_events = 232
civilizations = 11
civilizations_alive = 11
civilizations_ended = 0
settlements_standing = 84
settlements_ruined = 15
population = 188211
share_max_permille = 176
wars = 15
wars_open = 0
races_alive = 6
wars_hollow_permille = 266
regions_renamed = 5
refuges_hidden = 0
```

The summary of this world is 710 lines: the ages, a chronicle of the 232 most notable of its 1,173 events with every war's declaration, deciding battle and ending, a block per civilization with its wars and adversaries, and the present day with its ruins, refuges, open wars and standing claims.

## About the hash and the maps

That hash is the same on every supported compiler and platform, and with any number of threads. A seed phrase is scrubbed before use (lower-cased, with everything other than a to z and 0 to 9 treated as a space), so `"the-unmapped!"` and `"THE  UNMAPPED"` give this same world. The rendered map, about 16 km across with peaks near 800 m, three passes, four lakes and about 200 river sources:

The rainfall layer of the same world (`render --layer rainfall`): dark is wet. The prevailing wind decides which side of each range gets the rain:

The biome map (`render --composite biomes`): dark green is forest, pale green grassland, straw yellow steppe, blue-green wet woodland along the large rivers, pale teal marsh, grey-brown fen, mauve highland moor, rust brown heath and pale grey alpine ground. This world drew a temperature offset of −1.0 °C, so it is a cold one:

Habitability (`render --layer habitability`), here drawn over the relief: brighter land is better to live on. About 43% of this world's land is habitable and 63% can be walked, in two separate areas:

Regions (`render --composite regions`): the biome map with the borders of this world's 51 regions in black. Borders follow ridge crests in the mountains and large rivers in the lowlands:

