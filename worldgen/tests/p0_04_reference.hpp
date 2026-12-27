#pragma once

// Reference values for the P0-04 tests (spec P0-04 sections 5.2, 7, 8),
// built by the tests from the spec text and the core functions, never from
// the P0-04 code under test. Shared by worldgen-tests (library tests) and
// worldgen-cli-tests (integration tests).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/checked.hpp"
#include "worldgen/core/fx.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/noise.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/layer_blob.hpp"

namespace p004 {

inline constexpr std::uint32_t SIDE = 256;
inline constexpr std::size_t CELLS = static_cast<std::size_t>(SIDE) * SIDE;

// The DDL of P0-02 5.4, copied from the spec text.
inline constexpr std::string_view DDL_META =
    "CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_LAYER =
    "CREATE TABLE layer (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, width INTEGER NOT NULL, height INTEGER "
    "NOT NULL, format TEXT NOT NULL, data BLOB NOT NULL) STRICT";
// The DDL of table `pass` (schema version 2), copied from P1-01 9.1.
inline constexpr std::string_view DDL_PASS =
    "CREATE TABLE pass (id INTEGER PRIMARY KEY, range_id INTEGER NOT NULL, kind INTEGER NOT NULL, capped INTEGER NOT "
    "NULL, col_x INTEGER NOT NULL, col_y INTEGER NOT NULL, saddle_dm INTEGER NOT NULL, col_dm INTEGER NOT NULL, path "
    "BLOB NOT NULL) STRICT";
// The DDL of tables `biome` and `climate` (schema version 4), copied from
// P1-04 3 and P1-03 3.
inline constexpr std::string_view DDL_BIOME =
    "CREATE TABLE biome (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, colour INTEGER NOT "
    "NULL, water INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_CLIMATE =
    "CREATE TABLE climate (id INTEGER PRIMARY KEY, wind_toward INTEGER NOT NULL, temp_offset_dc INTEGER NOT NULL) "
    "STRICT";
// The DDL of tables `region`, `region_border` and `region_biome` (schema
// version 5), copied from P1-06 3.1.
inline constexpr std::string_view DDL_REGION =
    "CREATE TABLE region (id INTEGER PRIMARY KEY, name TEXT NOT NULL, biome INTEGER NOT NULL, x_min INTEGER NOT NULL, "
    "y_min INTEGER NOT NULL, x_max INTEGER NOT NULL, y_max INTEGER NOT NULL, seed_x INTEGER NOT NULL, seed_y INTEGER "
    "NOT NULL, landmass INTEGER NOT NULL, cells INTEGER NOT NULL, lake_cells INTEGER NOT NULL, river_cells INTEGER NOT "
    "NULL, river_class_max INTEGER NOT NULL, coast_cells INTEGER NOT NULL, walk_cells INTEGER NOT NULL, walk_area "
    "INTEGER NOT NULL, elev_mean_dm INTEGER NOT NULL, elev_max_dm INTEGER NOT NULL, fertility_mean INTEGER NOT NULL, "
    "forage_mean INTEGER NOT NULL, timber_mean INTEGER NOT NULL, ore_mean INTEGER NOT NULL, fresh_water_mean INTEGER "
    "NOT NULL, habitability_mean INTEGER NOT NULL, habitability_p90 INTEGER NOT NULL, ore_rich_cells INTEGER NOT NULL, "
    "ore_reach_cells INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_REGION_BORDER =
    "CREATE TABLE region_border (a INTEGER NOT NULL, b INTEGER NOT NULL, length_m INTEGER NOT NULL, low_dm INTEGER NOT "
    "NULL, low_x INTEGER NOT NULL, low_y INTEGER NOT NULL, walk_pairs INTEGER NOT NULL, river_pairs INTEGER NOT NULL, "
    "river_class_max INTEGER NOT NULL, pass_id INTEGER NOT NULL, passes INTEGER NOT NULL, PRIMARY KEY (a, b)) STRICT, "
    "WITHOUT ROWID";
inline constexpr std::string_view DDL_REGION_BIOME =
    "CREATE TABLE region_biome (region INTEGER NOT NULL, biome INTEGER NOT NULL, cells INTEGER NOT NULL, PRIMARY KEY "
    "(region, biome)) STRICT, WITHOUT ROWID";
// The DDL of tables `race`, `race_biome`, `culture`, `god` and `age`
// (schema version 6), copied from P3-03 5.1.
inline constexpr std::string_view DDL_RACE =
    "CREATE TABLE race (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT"
    " NOT NULL, adjective TEXT NOT NULL, camp INTEGER NOT NULL, lifespan_years INTEGER NOT NULL, generati"
    "on_years INTEGER NOT NULL, culture INTEGER NOT NULL, present INTEGER NOT NULL, awakening_year INTEGE"
    "R, creator_god INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_RACE_BIOME =
    "CREATE TABLE race_biome (race INTEGER NOT NULL, biome INTEGER NOT NULL, weight INTEGER NOT NULL, PRI"
    "MARY KEY (race, biome)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_CULTURE =
    "CREATE TABLE culture (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, race INT"
    "EGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_GOD =
    "CREATE TABLE god (id INTEGER PRIMARY KEY, name TEXT NOT NULL, camp INTEGER NOT NULL, domain INTEGER NOT NULL, "
    "title TEXT NOT NULL, race INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_AGE =
    "CREATE TABLE age (id INTEGER PRIMARY KEY, race INTEGER NOT NULL, start_year INTEGER NOT NULL, end_ye"
    "ar INTEGER NOT NULL, name TEXT NOT NULL) STRICT";
// The DDL of the thirteen history tables (schema version 7), copied from
// P3-04 9.1.
inline constexpr std::string_view DDL_EVENT_KIND =
    "CREATE TABLE event_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, caused INTEGER NOT NULL, "
    "region_use INTEGER NOT NULL, settlement_use INTEGER NOT NULL, salience INTEGER NOT NULL, template TE"
    "XT NOT NULL) STRICT";
inline constexpr std::string_view DDL_EVENT_KIND_ROLE =
    "CREATE TABLE event_kind_role (kind INTEGER NOT NULL, seq INTEGER NOT NULL, role TEXT NOT NULL, entit"
    "y_type INTEGER NOT NULL, min_count INTEGER NOT NULL, max_count INTEGER NOT NULL, PRIMARY KEY (kind, "
    "seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_EVENT_KIND_VALUE =
    "CREATE TABLE event_kind_value (kind INTEGER NOT NULL, seq INTEGER NOT NULL, key TEXT NOT NULL, PRIMA"
    "RY KEY (kind, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_PHASE =
    "CREATE TABLE phase (id INTEGER PRIMARY KEY, age INTEGER NOT NULL, kind INTEGER NOT NULL, start_year "
    "INTEGER NOT NULL, end_year INTEGER NOT NULL, trigger_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_EVENT =
    "CREATE TABLE event (id INTEGER PRIMARY KEY, year INTEGER NOT NULL, end_year INTEGER NOT NULL, kind I"
    "NTEGER NOT NULL, phase INTEGER NOT NULL, region INTEGER NOT NULL, settlement INTEGER NOT NULL, salie"
    "nce INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_EVENT_PARTICIPANT =
    "CREATE TABLE event_participant (event INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL,"
    " entity_type INTEGER NOT NULL, entity_id INTEGER NOT NULL, PRIMARY KEY (event, seq)) STRICT, WITHOUT"
    " ROWID";
inline constexpr std::string_view DDL_EVENT_CAUSE =
    "CREATE TABLE event_cause (event INTEGER NOT NULL, cause INTEGER NOT NULL, PRIMARY KEY (event, cause)"
    ") STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_EVENT_VALUE =
    "CREATE TABLE event_value (event INTEGER NOT NULL, seq INTEGER NOT NULL, value INTEGER NOT NULL, PRIM"
    "ARY KEY (event, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_CIVILIZATION =
    "CREATE TABLE civilization (id INTEGER PRIMARY KEY, name TEXT NOT NULL, race INTEGER NOT NULL, cultur"
    "e INTEGER NOT NULL, home_region INTEGER NOT NULL, capital INTEGER NOT NULL, founded_year INTEGER NOT"
    " NULL, founding_event INTEGER NOT NULL, ended_year INTEGER, ending_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SETTLEMENT =
    "CREATE TABLE settlement (id INTEGER PRIMARY KEY, name TEXT NOT NULL, x INTEGER NOT NULL, y INTEGER N"
    "OT NULL, region INTEGER NOT NULL, founder_civ INTEGER NOT NULL, founded_year INTEGER NOT NULL, found"
    "ing_event INTEGER NOT NULL, owner_civ INTEGER NOT NULL, kind INTEGER NOT NULL, status INTEGER NOT NU"
    "LL, population INTEGER NOT NULL, ruined_year INTEGER, ruin_event INTEGER NOT NULL, ending INTEGER NOT NULL) "
    "STRICT";   // P5-02 11.1 (schema 9): the last column ending
inline constexpr std::string_view DDL_SETTLEMENT_CENSUS =
    "CREATE TABLE settlement_census (settlement INTEGER NOT NULL, year INTEGER NOT NULL, owner_civ INTEGE"
    "R NOT NULL, kind INTEGER NOT NULL, status INTEGER NOT NULL, population INTEGER NOT NULL, PRIMARY KEY"
    " (settlement, year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_REGION_CONTROL =
    "CREATE TABLE region_control (region INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, c"
    "iv INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (region, from_year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_RELATION =
    "CREATE TABLE relation (a_type INTEGER NOT NULL, a_id INTEGER NOT NULL, b_type INTEGER NOT NULL, b_id"
    " INTEGER NOT NULL, kind TEXT NOT NULL, since INTEGER NOT NULL, until INTEGER, since_event INTEGER NO"
    "T NULL, until_event INTEGER NOT NULL, PRIMARY KEY (a_type, a_id, b_type, b_id, kind, since)) STRICT,"
    " WITHOUT ROWID";
// Table region_name (schema 8, P5-12 7.2; docs/specs/schema.md).
inline constexpr std::string_view DDL_REGION_NAME =
    "CREATE TABLE region_name (region INTEGER NOT NULL, from_year INTEGER NOT NULL, name TEXT NOT NULL, cultur"
    "e INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (region, from_year)) STRICT, WITHOUT ROWID";
// The five tables of P5-02 11.1 (schema 9), byte for byte.
inline constexpr std::string_view DDL_BEAST =
    "CREATE TABLE beast (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT NOT NULL, "
    "menace INTEGER NOT NULL, food INTEGER NOT NULL, bold_phrases TEXT NOT NULL) STRICT";   // P5-03 16.1
inline constexpr std::string_view DDL_MONSTER_KIND =
    "CREATE TABLE monster_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, noun TEXT NOT "
    "NULL, grouped INTEGER NOT NULL, wake INTEGER NOT NULL, might INTEGER NOT NULL, raid_phrases TEXT NOT NULL) "
    "STRICT";   // P5-03 16.1
inline constexpr std::string_view DDL_BEAST_POPULATION =
    "CREATE TABLE beast_population (region INTEGER NOT NULL, beast INTEGER NOT NULL, year INTEGER NOT NULL, count "
    "INTEGER NOT NULL, PRIMARY KEY (region, beast, year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MONSTER =
    "CREATE TABLE monster (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, lair_site INTEGER NOT "
    "NULL, born INTEGER NOT NULL, born_event INTEGER NOT NULL, died INTEGER, death_event INTEGER NOT NULL, slain_by "
    "INTEGER NOT NULL, status INTEGER NOT NULL, hoard INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SITE =
    "CREATE TABLE site (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, region INTEGER NOT NULL, "
    "x INTEGER NOT NULL, y INTEGER NOT NULL, settlement INTEGER NOT NULL, founder_civ INTEGER NOT NULL, monster "
    "INTEGER NOT NULL, origin_year INTEGER NOT NULL, origin_event INTEGER NOT NULL, ended_year INTEGER, ending_event "
    "INTEGER NOT NULL, ending INTEGER NOT NULL) STRICT";
// The two tables of P5-03 16.1 (schema 10), byte for byte.
inline constexpr std::string_view DDL_RACE_RELATION =
    "CREATE TABLE race_relation (race_a INTEGER NOT NULL, race_b INTEGER NOT NULL, year INTEGER NOT NULL, disposition "
    "INTEGER NOT NULL, band INTEGER NOT NULL, PRIMARY KEY (race_a, race_b, year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_SETTLEMENT_RACE =
    "CREATE TABLE settlement_race (settlement INTEGER NOT NULL, race INTEGER NOT NULL, year INTEGER NOT NULL, share "
    "INTEGER NOT NULL, standing INTEGER NOT NULL, PRIMARY KEY (settlement, race, year)) STRICT, WITHOUT ROWID";
// The two tables of P5-06 9.1 and 9.3 (schema 12), byte for byte.
inline constexpr std::string_view DDL_FIGURE =
    "CREATE TABLE figure (id INTEGER PRIMARY KEY, name TEXT NOT NULL, epithet TEXT NOT NULL, role INTEGER NOT NULL, "
    "race INTEGER NOT NULL, culture INTEGER NOT NULL, civ INTEGER NOT NULL, born INTEGER NOT NULL, office_from "
    "INTEGER NOT NULL, start_event INTEGER NOT NULL, died INTEGER, death_event INTEGER NOT NULL, death_region INTEGER "
    "NOT NULL, death_settlement INTEGER NOT NULL, status INTEGER NOT NULL, reign_no INTEGER NOT NULL, regnal INTEGER "
    "NOT NULL, temper INTEGER NOT NULL, skill INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_BOOK =
    "CREATE TABLE book (id INTEGER PRIMARY KEY, title TEXT NOT NULL, author INTEGER NOT NULL, site INTEGER NOT NULL, "
    "year INTEGER NOT NULL, event INTEGER NOT NULL) STRICT";
// The table of P5-08 9 (schema 14), byte for byte.
inline constexpr std::string_view DDL_FACTION =
    "CREATE TABLE faction (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, civ INTEGER NOT NULL, "
    "god INTEGER NOT NULL, founder INTEGER NOT NULL, seat INTEGER NOT NULL, founded_year INTEGER NOT NULL, "
    "founding_event INTEGER NOT NULL, ended_year INTEGER, ending_event INTEGER NOT NULL, ending INTEGER NOT NULL, "
    "status INTEGER NOT NULL, subkind INTEGER NOT NULL) STRICT";   // schema 18 (FA-03 12.1): subkind
// The three tables of P5-11 9 (schema 15), byte for byte (spec text).
inline constexpr std::string_view DDL_ARTIFACT_KIND =
    "CREATE TABLE artifact_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, noun TEXT NOT "
    "NULL, class INTEGER NOT NULL, battle_permille INTEGER NOT NULL, hunt_permille INTEGER NOT NULL, claim_permille "
    "INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_ARTIFACT =
    "CREATE TABLE artifact (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, civ INTEGER NOT NULL, "
    "maker_kind INTEGER NOT NULL, maker INTEGER NOT NULL, god INTEGER NOT NULL, maker_civ INTEGER NOT NULL, maker_site "
    "INTEGER NOT NULL, made_year INTEGER NOT NULL, made_event INTEGER NOT NULL, occasion_event INTEGER NOT NULL, deep "
    "INTEGER NOT NULL, status INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_ARTIFACT_HOLDING =
    "CREATE TABLE artifact_holding (artifact INTEGER NOT NULL, seq INTEGER NOT NULL, from_year INTEGER NOT NULL, "
    "to_year INTEGER, state INTEGER NOT NULL, holder_type INTEGER NOT NULL, holder INTEGER NOT NULL, region INTEGER "
    "NOT NULL, settlement INTEGER NOT NULL, site INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, event "
    "INTEGER NOT NULL, until_event INTEGER NOT NULL, PRIMARY KEY (artifact, seq)) STRICT, WITHOUT ROWID";
// The table of FA-03 12.1 (schema 18), byte for byte (spec text).
inline constexpr std::string_view DDL_GUILD_KIND =
    "CREATE TABLE guild_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, noun TEXT NOT "
    "NULL, side INTEGER NOT NULL, hidden INTEGER NOT NULL, min_kind INTEGER NOT NULL, work TEXT NOT NULL) STRICT";
// The table of P6-03 13.1 (schema 22), byte for byte (spec text on one line).
inline constexpr std::string_view DDL_ROAD =
    "CREATE TABLE road (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, width INTEGER NOT NULL, from_settlement "
    "INTEGER NOT NULL, to_settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, to_site INTEGER NOT NULL, builder "
    "INTEGER NOT NULL, partner INTEGER NOT NULL, built_year INTEGER NOT NULL, built_event INTEGER NOT NULL, "
    "ended_year INTEGER, ending_event INTEGER NOT NULL, trace INTEGER NOT NULL, cells INTEGER NOT NULL, points BLOB "
    "NOT NULL) STRICT";
// The four tables of P6-04 12.1 (schema 23), byte for byte (spec text on one line).
inline constexpr std::string_view DDL_DERIVED_SITE =
    "CREATE TABLE derived_site (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER "
    "NOT NULL, y INTEGER NOT NULL, settlement INTEGER NOT NULL, founder_civ INTEGER NOT NULL, origin_year INTEGER NOT "
    "NULL, origin_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SITE_LAYOUT =
    "CREATE TABLE site_layout (site INTEGER PRIMARY KEY, layout_seed INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_DUNGEON =
    "CREATE TABLE dungeon (site INTEGER PRIMARY KEY, origin INTEGER NOT NULL, inhabitant_type INTEGER NOT NULL, "
    "inhabitant INTEGER NOT NULL, goal_type INTEGER NOT NULL, goal INTEGER NOT NULL, levels INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_EVENT_SITE =
    "CREATE TABLE event_site (event INTEGER NOT NULL, site INTEGER NOT NULL, link INTEGER NOT NULL, PRIMARY KEY "
    "(event, site)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_LAND_MARK =   // P6-05 9.1 (schema 24)
    "CREATE TABLE land_mark (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT "
    "NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, strength INTEGER "
    "NOT NULL) STRICT";
inline constexpr std::string_view DDL_DUNGEON_PRIZE =   // P6-04a 12.1 (schema 25)
    "CREATE TABLE dungeon_prize (id INTEGER PRIMARY KEY, site INTEGER NOT NULL, kind INTEGER NOT NULL, subkind "
    "INTEGER NOT NULL, ref INTEGER NOT NULL, quality INTEGER NOT NULL, worth INTEGER NOT NULL, civ INTEGER NOT NULL, "
    "figure INTEGER NOT NULL, source_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SPELLBOOK =   // P6-06 8.1 (schema 26)
    "CREATE TABLE spellbook (id INTEGER PRIMARY KEY, book INTEGER NOT NULL, place INTEGER NOT NULL, state INTEGER "
    "NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT "
    "NULL) STRICT";
inline constexpr std::string_view DDL_QUEST_TEMPLATE =   // P6-07 9.1 (schema 28)
    "CREATE TABLE quest_template (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, form TEXT "
    "NOT NULL, class INTEGER NOT NULL, target_type INTEGER NOT NULL, cap INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_QUEST_TEMPLATE_PARAM =
    "CREATE TABLE quest_template_param (template INTEGER NOT NULL, seq INTEGER NOT NULL, key TEXT NOT NULL, type "
    "INTEGER NOT NULL, PRIMARY KEY (template, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_CHRONICLE =
    "CREATE TABLE chronicle (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject "
    "INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER NOT NULL, events INTEGER NOT NULL, state INTEGER "
    "NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT "
    "NULL) STRICT";
inline constexpr std::string_view DDL_QUEST_HOOK =
    "CREATE TABLE quest_hook (id INTEGER PRIMARY KEY, template INTEGER NOT NULL, giver_type INTEGER NOT NULL, "
    "giver_id INTEGER NOT NULL, target_type INTEGER NOT NULL, target_id INTEGER NOT NULL, site INTEGER NOT NULL, "
    "settlement INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, year INTEGER NOT "
    "NULL, event INTEGER NOT NULL, fallback INTEGER NOT NULL, floor INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_QUEST_HOOK_PARAM =
    "CREATE TABLE quest_hook_param (hook INTEGER NOT NULL, seq INTEGER NOT NULL, value INTEGER NOT NULL, PRIMARY KEY "
    "(hook, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_ROCK_DISTRICT =   // P6-07a 9.1 (schema 29)
    "CREATE TABLE rock_district (id INTEGER PRIMARY KEY, site_x INTEGER NOT NULL, site_y INTEGER NOT NULL, cells "
    "INTEGER NOT NULL, land_cells INTEGER NOT NULL, rock_cells INTEGER NOT NULL, character INTEGER NOT NULL, "
    "rock_type INTEGER NOT NULL, density INTEGER NOT NULL, joint INTEGER NOT NULL) STRICT";
// P6-08 16 (schema 30); P6-08c (L-M1): schema 32 columns (plan_kit to 46, site_plan to 23; r5 10.16: 24, sliver)
inline constexpr std::string_view DDL_PLAN_KIT =
    "CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, "
    "rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, "
    "weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, "
    "wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT "
    "NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT "
    "NULL, lanes INTEGER NOT NULL, lot_w INTEGER NOT NULL, lot_d INTEGER NOT NULL, civic BLOB NOT NULL, "
    "tunnel INTEGER NOT NULL, terrace_mm INTEGER NOT NULL, gate_only_mm INTEGER NOT NULL, gate_only_m "
    "INTEGER NOT NULL, court_m2k INTEGER NOT NULL, court_max INTEGER NOT NULL, galleries INTEGER NOT "
    "NULL, arc INTEGER NOT NULL, arc_2 INTEGER NOT NULL, tunnel_loops INTEGER NOT NULL, trunk_gap_m "
    "INTEGER NOT NULL, trunk_m INTEGER NOT NULL, tower_every INTEGER NOT NULL, tower_m INTEGER NOT NULL, "
    "grid_main INTEGER NOT NULL, veil_m INTEGER NOT NULL, veil_welcome_m INTEGER NOT NULL, lot_vary "
    "INTEGER NOT NULL, great INTEGER NOT NULL, great_m INTEGER NOT NULL, gov_m INTEGER NOT NULL, "
    "guild_halls INTEGER NOT NULL, shops INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SITE_PLAN =
    "CREATE TABLE site_plan (id INTEGER PRIMARY KEY, owner_type INTEGER NOT NULL, owner_id INTEGER NOT "
    "NULL, kit INTEGER NOT NULL, owner_kit INTEGER NOT NULL, year INTEGER NOT NULL, anchor_x INTEGER NOT "
    "NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, cx INTEGER NOT NULL, cy INTEGER NOT NULL, "
    "radius INTEGER NOT NULL, axis INTEGER NOT NULL, walled INTEGER NOT NULL, decay INTEGER NOT NULL, "
    "ruin INTEGER NOT NULL, stone INTEGER NOT NULL, clear_inner INTEGER NOT NULL, clear_outer INTEGER NOT "
    "NULL, layout_seed INTEGER NOT NULL, veil INTEGER NOT NULL, veil_welcome INTEGER NOT NULL, form "
    "INTEGER NOT NULL, sliver INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_PLAN_PART =
    "CREATE TABLE plan_part (plan INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, use INTEGER NOT "
    "NULL, race INTEGER NOT NULL, width INTEGER NOT NULL, ref INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY "
    "(plan, seq)) STRICT, WITHOUT ROWID";
// P6-08a 13.1 (schema 33)
inline constexpr std::string_view DDL_LAND_MOOD =
    "CREATE TABLE land_mood (id INTEGER PRIMARY KEY, mood INTEGER NOT NULL, source INTEGER NOT NULL, parent INTEGER "
    "NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, core INTEGER "
    "NOT NULL, ground INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, event INTEGER NOT NULL, cause "
    "INTEGER NOT NULL, strength INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_CREATURE_KIND =
    "CREATE TABLE creature_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT "
    "NOT NULL, noun TEXT NOT NULL, nature INTEGER NOT NULL, temper INTEGER NOT NULL, might INTEGER NOT NULL, "
    "group_min INTEGER NOT NULL, group_max INTEGER NOT NULL, world_max INTEGER NOT NULL, quest INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_CREATURE_RULE =
    "CREATE TABLE creature_rule (kind INTEGER NOT NULL, seq INTEGER NOT NULL, anchor INTEGER NOT NULL, weight INTEGER "
    "NOT NULL, biomes INTEGER NOT NULL, height_min INTEGER NOT NULL, height_max INTEGER NOT NULL, rock INTEGER NOT "
    "NULL, timber_min INTEGER NOT NULL, water INTEGER NOT NULL, mood INTEGER NOT NULL, focus INTEGER NOT NULL, camp "
    "INTEGER NOT NULL, profane INTEGER NOT NULL, prize INTEGER NOT NULL, strength_min INTEGER NOT NULL, min_cells "
    "INTEGER NOT NULL, sources INTEGER NOT NULL, PRIMARY KEY (kind, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_CREATURE_PLACE =
    "CREATE TABLE creature_place (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, role INTEGER NOT NULL, anchor "
    "INTEGER NOT NULL, rule INTEGER NOT NULL, site INTEGER NOT NULL, ref INTEGER NOT NULL, region INTEGER NOT NULL, x "
    "INTEGER NOT NULL, y INTEGER NOT NULL, count INTEGER NOT NULL, event INTEGER NOT NULL, mood INTEGER NOT NULL, "
    "floor INTEGER NOT NULL) STRICT";
// P6-08d 11 (schema 34)
inline constexpr std::string_view DDL_SKY_DAY =
    "CREATE TABLE sky_day (day INTEGER PRIMARY KEY, tide INTEGER NOT NULL, tide_day INTEGER NOT NULL, season "
    "INTEGER NOT NULL, sun INTEGER NOT NULL, sun_dec INTEGER NOT NULL, noon_alt INTEGER NOT NULL, day_minutes "
    "INTEGER NOT NULL, warmth INTEGER NOT NULL, midnight_ra INTEGER NOT NULL, moon_age INTEGER NOT NULL, moon_lit "
    "INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SKY_TIDE =
    "CREATE TABLE sky_tide (tide INTEGER PRIMARY KEY, god INTEGER NOT NULL, first_day INTEGER NOT NULL, camp "
    "INTEGER NOT NULL, kind INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SKY_CONSTELLATION =
    "CREATE TABLE sky_constellation (god INTEGER PRIMARY KEY, tide INTEGER NOT NULL, asterism TEXT NOT NULL, name "
    "TEXT NOT NULL, ra INTEGER NOT NULL, dec INTEGER NOT NULL, rotation INTEGER NOT NULL, scale INTEGER NOT NULL, "
    "stars INTEGER NOT NULL, lines INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SKY_STAR =
    "CREATE TABLE sky_star (id INTEGER PRIMARY KEY, god INTEGER NOT NULL, role INTEGER NOT NULL, seq INTEGER NOT "
    "NULL, gx INTEGER NOT NULL, gy INTEGER NOT NULL, ra INTEGER NOT NULL, dec INTEGER NOT NULL, mag INTEGER NOT "
    "NULL, colour INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SKY_LINE =
    "CREATE TABLE sky_line (a INTEGER NOT NULL, b INTEGER NOT NULL, god INTEGER NOT NULL, PRIMARY KEY (a, b)) "
    "STRICT, WITHOUT ROWID";
// P6-09 17.1 (schema 35)
inline constexpr std::string_view DDL_STRUCTURE_KIT =
    "CREATE TABLE structure_kit (type INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, family INTEGER NOT NULL, "
    "top INTEGER NOT NULL, up_min INTEGER NOT NULL, up_max INTEGER NOT NULL, core INTEGER NOT NULL, cellar "
    "INTEGER NOT NULL, yard INTEGER NOT NULL, count_min INTEGER NOT NULL, count_max INTEGER NOT NULL, span_min "
    "INTEGER NOT NULL, span_max INTEGER NOT NULL, sub_min INTEGER NOT NULL, sub_max INTEGER NOT NULL, gap_min "
    "INTEGER NOT NULL, gap_max INTEGER NOT NULL, room_min INTEGER NOT NULL, room_max INTEGER NOT NULL, main_min "
    "INTEGER NOT NULL, main_max INTEGER NOT NULL, vault INTEGER NOT NULL, branch INTEGER NOT NULL, extent "
    "INTEGER NOT NULL, loops_max INTEGER NOT NULL, loop_permille INTEGER NOT NULL, shape INTEGER NOT NULL, "
    "descent INTEGER NOT NULL, inhabitant_last INTEGER NOT NULL, hidden INTEGER NOT NULL, sealed_door INTEGER "
    "NOT NULL, burrows INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_STYLE =
    "CREATE TABLE structure_style (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, scale INTEGER NOT NULL, "
    "built INTEGER NOT NULL, descent INTEGER NOT NULL, storeys_add INTEGER NOT NULL, storey_dm INTEGER NOT NULL, "
    "hall_m INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_DIGGER =
    "CREATE TABLE structure_digger (class INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (class, ref)) "
    "STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE =
    "CREATE TABLE structure (id INTEGER PRIMARY KEY, type INTEGER NOT NULL, family INTEGER NOT NULL, owner_type "
    "INTEGER NOT NULL, owner_id INTEGER NOT NULL, parent INTEGER NOT NULL, parent_room INTEGER NOT NULL, plan "
    "INTEGER NOT NULL, part INTEGER NOT NULL, race INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER "
    "NOT NULL, unit INTEGER NOT NULL, eu INTEGER NOT NULL, ev INTEGER NOT NULL, facing INTEGER NOT NULL, entry "
    "INTEGER NOT NULL, hidden INTEGER NOT NULL, road INTEGER NOT NULL, state INTEGER NOT NULL, decay INTEGER NOT "
    "NULL, storeys_lost INTEGER NOT NULL, shape INTEGER NOT NULL, descent INTEGER NOT NULL, storey_dm INTEGER "
    "NOT NULL, scale INTEGER NOT NULL, stone INTEGER NOT NULL, veil INTEGER NOT NULL, veil_welcome INTEGER NOT "
    "NULL, great INTEGER NOT NULL, catacomb INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_SITE =
    "CREATE TABLE structure_site (site INTEGER PRIMARY KEY, structure INTEGER NOT NULL, role INTEGER NOT NULL, "
    "plan INTEGER NOT NULL, part INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_LEVEL =
    "CREATE TABLE structure_level (structure INTEGER NOT NULL, level INTEGER NOT NULL, kind INTEGER NOT NULL, "
    "ordinal INTEGER NOT NULL, floor_dm INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (structure, "
    "level)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE_ROOM =
    "CREATE TABLE structure_room (structure INTEGER NOT NULL, seq INTEGER NOT NULL, level INTEGER NOT NULL, role "
    "INTEGER NOT NULL, state INTEGER NOT NULL, u0 INTEGER NOT NULL, v0 INTEGER NOT NULL, u1 INTEGER NOT NULL, v1 "
    "INTEGER NOT NULL, site INTEGER NOT NULL, part INTEGER NOT NULL, lots INTEGER NOT NULL, outline BLOB NOT "
    "NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE_LINK =
    "CREATE TABLE structure_link (structure INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, state "
    "INTEGER NOT NULL, level INTEGER NOT NULL, to_level INTEGER NOT NULL, a INTEGER NOT NULL, b INTEGER NOT "
    "NULL, to_structure INTEGER NOT NULL, to_room INTEGER NOT NULL, width INTEGER NOT NULL, part INTEGER NOT "
    "NULL, points BLOB NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE_ITEM =
    "CREATE TABLE structure_item (structure INTEGER NOT NULL, seq INTEGER NOT NULL, room INTEGER NOT NULL, kind "
    "INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID";
// P6-09b (schema 37): the eight matter tables, the DDL of p6_09b_matter_reference.py.
inline constexpr std::string_view DDL_MATTER_KIND =
    "CREATE TABLE matter_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, label TEXT NOT NULL, base INTEGER NOT NULL, enabled INTEGER NOT NULL, floor_only INTEGER NOT NULL, forms TEXT NOT NULL) STRICT";
inline constexpr std::string_view DDL_MATTER =
    "CREATE TABLE matter (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, state INTEGER NOT NULL, floor INTEGER NOT NULL, score INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject INTEGER NOT NULL, title TEXT NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, origin_event INTEGER NOT NULL, chronicle INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_MATTER_PLACE =
    "CREATE TABLE matter_place (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, form INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, structure INTEGER NOT NULL, ref_type INTEGER NOT NULL, ref_id INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_ACTOR =
    "CREATE TABLE matter_actor (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, event INTEGER NOT NULL, side INTEGER NOT NULL, stance INTEGER NOT NULL, toward_type INTEGER NOT NULL, toward INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_EVENT =
    "CREATE TABLE matter_event (matter INTEGER NOT NULL, event INTEGER NOT NULL, role INTEGER NOT NULL, PRIMARY KEY (matter, event)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_KEY =
    "CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, reason INTEGER NOT NULL, reason_type INTEGER NOT NULL, reason_ref INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_DUNGEON =
    "CREATE TABLE matter_dungeon (structure INTEGER PRIMARY KEY, matter INTEGER NOT NULL, tie INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_MATTER_HOOK =
    "CREATE TABLE matter_hook (matter INTEGER NOT NULL, hook INTEGER NOT NULL, tie INTEGER NOT NULL, PRIMARY KEY (matter, hook)) STRICT, WITHOUT ROWID";
// P6-09e (schema 38): the four new matter tables and the new columns of matter_actor and matter_key,
// the DDL of p6_09b_matter_reference.py.
inline constexpr std::string_view DDL_MATTER_SIDE =
    "CREATE TABLE matter_side (matter INTEGER NOT NULL, seq INTEGER NOT NULL, rule INTEGER NOT NULL, lead INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, voice INTEGER NOT NULL, open_type INTEGER NOT NULL, open_ref INTEGER NOT NULL, service INTEGER NOT NULL, service_type INTEGER NOT NULL, service_ref INTEGER NOT NULL, service_hook INTEGER NOT NULL, place INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_ENDING =
    "CREATE TABLE matter_ending (matter INTEGER NOT NULL, seq INTEGER NOT NULL, outcome INTEGER NOT NULL, object_type INTEGER NOT NULL, object INTEGER NOT NULL, gainer_type INTEGER NOT NULL, gainer INTEGER NOT NULL, loser_type INTEGER NOT NULL, loser INTEGER NOT NULL, seal INTEGER NOT NULL, side INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_LINK =
    "CREATE TABLE matter_link (a INTEGER NOT NULL, b INTEGER NOT NULL, tie INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (a, b, tie, type, ref)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_RUMOUR =
    "CREATE TABLE matter_rumour (matter INTEGER NOT NULL, seq INTEGER NOT NULL, side INTEGER NOT NULL, source INTEGER NOT NULL, settlement INTEGER NOT NULL, point_type INTEGER NOT NULL, point_ref INTEGER NOT NULL, place INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view EMPTY_CONTENT_HASH =
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

// --- 5.2 test pattern, computed cell by cell from the formulas ---------------

// test.ramp: (x + 2y) mod 256.
inline std::vector<std::uint8_t> ramp_cells() {
    std::vector<std::uint8_t> v(CELLS);
    for (std::uint32_t y = 0; y < SIDE; ++y) {
        for (std::uint32_t x = 0; x < SIDE; ++x) {
            v[y * SIDE + x] = static_cast<std::uint8_t>((x + 2U * y) % 256U);
        }
    }
    return v;
}

// test.hash: hash_at(stream_key(seed, "test.hash"), x, y) >> 56.
inline std::vector<std::uint8_t> hash_cells(std::uint64_t seed) {
    const std::uint64_t key = worldgen::stream_key(seed, "test.hash");
    std::vector<std::uint8_t> v(CELLS);
    for (std::int64_t y = 0; y < SIDE; ++y) {
        for (std::int64_t x = 0; x < SIDE; ++x) {
            v[static_cast<std::size_t>(y * SIDE + x)] = static_cast<std::uint8_t>(worldgen::hash_at(key, x, y) >> 56U);
        }
    }
    return v;
}

// test.noise: mul_div(n.raw, 32767, 2^32), n = fbm2(stream_key(seed,
// "test.noise"), from_int(x) + HALF, from_int(y) + HALF, 5,
// from_raw(134217728), from_int(2), HALF).
inline std::vector<std::int16_t> noise_cells(std::uint64_t seed) {
    using worldgen::Fx;
    const std::uint64_t key = worldgen::stream_key(seed, "test.noise");
    const Fx base_freq = Fx::from_raw(134217728);
    const Fx lacunarity = Fx::from_int(2);
    std::vector<std::int16_t> v(CELLS);
    for (std::int64_t y = 0; y < SIDE; ++y) {
        const Fx fy = Fx::from_int(y) + Fx::HALF;
        for (std::int64_t x = 0; x < SIDE; ++x) {
            const Fx fx = Fx::from_int(x) + Fx::HALF;
            const Fx n = worldgen::fbm2(key, fx, fy, 5, base_freq, lacunarity, Fx::HALF);
            const std::int64_t value = worldgen::mul_div(n.raw(), 32767, std::int64_t{1} << 32);
            v[static_cast<std::size_t>(y * SIDE + x)] = static_cast<std::int16_t>(value);
        }
    }
    return v;
}

template <class T>
worldgen::db::LayerGrid grid_of(std::uint32_t width, std::uint32_t height, std::vector<T> values) {
    worldgen::db::LayerGrid grid;
    grid.width = width;
    grid.height = height;
    grid.values = std::move(values);
    return grid;
}

// --- Section 8 encodings, written out by hand ---------------------------------

class Encoder {
public:
    void u8(std::uint8_t v) { bytes_.push_back(v); }
    void u16(std::uint16_t v) { le(v, 2); }
    void u32(std::uint32_t v) { le(v, 4); }
    void u64(std::uint64_t v) { le(v, 8); }
    void i64(std::int64_t v) { le(static_cast<std::uint64_t>(v), 8); }
    void str(std::span<const std::uint8_t> s) {
        u64(s.size());
        bytes_.insert(bytes_.end(), s.begin(), s.end());
    }
    void str(std::string_view s) {
        u64(s.size());
        for (const char c : s) {
            bytes_.push_back(static_cast<std::uint8_t>(c));
        }
    }
    // Column values: tag byte, then content.
    void col_null() { u8(0x00); }
    void col_integer(std::int64_t v) {
        u8(0x01);
        i64(v);
    }
    void col_text(std::string_view s) {
        u8(0x03);
        str(s);
    }
    void col_blob(std::span<const std::uint8_t> b) {
        u8(0x04);
        str(b);
    }
    [[nodiscard]] worldgen::Sha256Digest digest() const { return worldgen::sha256(bytes_); }
    [[nodiscard]] const std::vector<std::uint8_t>& bytes() const noexcept { return bytes_; }

private:
    void le(std::uint64_t v, int n) {
        for (int i = 0; i < n; ++i) {
            bytes_.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
        }
    }
    std::vector<std::uint8_t> bytes_;
};

using MetaRows = std::vector<std::pair<std::string, std::string>>;

// The seventeen meta rows of a P0 world in key order (P0-02 8; the eight
// history keys at their defaults since schema 6, P3-03 4.2; history_end_year
// since schema 7, P3-04 9.4).
inline MetaRows meta_rows(std::uint64_t seed, std::string_view phrase = {}, std::string_view stages = {},
                          std::string_view map_size = "1024") {
    return {
        {"content_hash", std::string(EMPTY_CONTENT_HASH)},
        {"format", "the-unmapped-world"},
        {"generator_version", "0.63.0"},
        {"history_end_year", "6000"},
        {"param.civs_per_race", "auto"},
        {"param.divine_activity", "normal"},
        {"param.divine_script", ""},
        {"param.event_intensity", "normal"},
        {"param.history_detail", "normal"},
        {"param.history_span", "6000"},
        {"param.map_size", std::string(map_size)},
        {"param.monster_pressure", "normal"},
        {"param.races", "elf,goblin,dwarf,faerie,human,orc"},
        {"schema_version", "38"},   // P6-06a 2.7; P6-06 8.1; P6-04a 12.1; P6-05 9; P6-04 12.1; P5-03 16.1; P5-04 9.2; FA-02 12.1; FA-03 12.1
        {"seed", std::to_string(seed)},
        {"seed_phrase", std::string(phrase)},
        {"stages", std::string(stages)},
    };
}

// table meta: u64 column count (2), then each row's key and value as TEXT.
inline worldgen::Sha256Digest meta_table_hash(const MetaRows& rows) {
    Encoder e;
    e.u64(2);
    for (const auto& [key, value] : rows) {
        e.col_text(key);
        e.col_text(value);
    }
    return e.digest();
}

// One layer row of table layer, as stored.
struct LayerRow {
    std::int64_t id;
    std::string name;
    std::int64_t width;
    std::int64_t height;
    std::string format;
    std::vector<std::uint8_t> data;
};

// table layer: u64 column count (6), then each row in id order.
inline worldgen::Sha256Digest layer_table_hash(const std::vector<LayerRow>& rows) {
    Encoder e;
    e.u64(6);
    for (const LayerRow& r : rows) {
        e.col_integer(r.id);
        e.col_text(r.name);
        e.col_integer(r.width);
        e.col_integer(r.height);
        e.col_text(r.format);
        e.col_blob(r.data);
    }
    return e.digest();
}

// One row of table `pass` (P1-01 9.1), as stored.
struct PassTableRow {
    std::int64_t id, range_id, kind, capped, col_x, col_y, saddle_dm, col_dm;
    std::vector<std::uint8_t> path;
};

// table pass: u64 column count (9), then each row in id order.
inline worldgen::Sha256Digest pass_table_hash(const std::vector<PassTableRow>& rows) {
    Encoder e;
    e.u64(9);
    for (const PassTableRow& r : rows) {
        for (const std::int64_t v : {r.id, r.range_id, r.kind, r.capped, r.col_x, r.col_y, r.saddle_dm, r.col_dm}) {
            e.col_integer(v);
        }
        e.col_blob(r.path);
    }
    return e.digest();
}

// table pass with no rows: the column count 9 only.
inline worldgen::Sha256Digest empty_pass_table_hash() { return pass_table_hash({}); }

// tables biome (5 columns) and climate (3 columns) with no rows (schema 4):
// the column count only.
inline worldgen::Sha256Digest empty_table_hash(std::uint64_t columns) {
    Encoder e;
    e.u64(columns);
    return e.digest();
}
inline worldgen::Sha256Digest empty_biome_table_hash() { return empty_table_hash(5); }
inline worldgen::Sha256Digest empty_climate_table_hash() { return empty_table_hash(3); }
// tables region (28 columns), region_border (11) and region_biome (3) with
// no rows (schema 5).
inline worldgen::Sha256Digest empty_region_table_hash() { return empty_table_hash(28); }
inline worldgen::Sha256Digest empty_region_border_table_hash() { return empty_table_hash(11); }
inline worldgen::Sha256Digest empty_region_biome_table_hash() { return empty_table_hash(3); }
// tables race (12 columns), race_biome (3), culture (4), god (3) and age (5)
// with no rows (schema 6).
inline worldgen::Sha256Digest empty_race_table_hash() { return empty_table_hash(12); }
inline worldgen::Sha256Digest empty_race_biome_table_hash() { return empty_table_hash(3); }
inline worldgen::Sha256Digest empty_culture_table_hash() { return empty_table_hash(4); }
inline worldgen::Sha256Digest empty_god_table_hash() { return empty_table_hash(6); }   // schema 14: domain, title, race
inline worldgen::Sha256Digest empty_age_table_hash() { return empty_table_hash(5); }
// The thirteen history tables with no rows (schema 7), by column count.
inline worldgen::Sha256Digest empty_event_kind_table_hash() { return empty_table_hash(7); }
inline worldgen::Sha256Digest empty_event_kind_role_table_hash() { return empty_table_hash(6); }
inline worldgen::Sha256Digest empty_event_kind_value_table_hash() { return empty_table_hash(3); }
inline worldgen::Sha256Digest empty_phase_table_hash() { return empty_table_hash(6); }
inline worldgen::Sha256Digest empty_event_table_hash() { return empty_table_hash(8); }
inline worldgen::Sha256Digest empty_event_participant_table_hash() { return empty_table_hash(5); }
inline worldgen::Sha256Digest empty_event_cause_table_hash() { return empty_table_hash(2); }
inline worldgen::Sha256Digest empty_event_value_table_hash() { return empty_table_hash(3); }
inline worldgen::Sha256Digest empty_civilization_table_hash() { return empty_table_hash(10); }
inline worldgen::Sha256Digest empty_settlement_table_hash() { return empty_table_hash(15); }   // P5-02: 15
inline worldgen::Sha256Digest empty_settlement_census_table_hash() { return empty_table_hash(6); }
inline worldgen::Sha256Digest empty_region_control_table_hash() { return empty_table_hash(5); }
inline worldgen::Sha256Digest empty_relation_table_hash() { return empty_table_hash(9); }
// table region_name (5 columns) with no rows (schema 8, P5-12 7.2).
inline worldgen::Sha256Digest empty_region_name_table_hash() { return empty_table_hash(5); }
// the five tables of P5-02 11.1 with no rows (schema 9).
inline worldgen::Sha256Digest empty_beast_table_hash() { return empty_table_hash(7); }   // P5-03 16.1: 7
inline worldgen::Sha256Digest empty_monster_kind_table_hash() { return empty_table_hash(8); }   // P5-03 16.1: 8
inline worldgen::Sha256Digest empty_beast_population_table_hash() { return empty_table_hash(4); }
inline worldgen::Sha256Digest empty_monster_table_hash() { return empty_table_hash(11); }
inline worldgen::Sha256Digest empty_site_table_hash() { return empty_table_hash(14); }
// the two tables of P5-03 16.1 with no rows (schema 10).
inline worldgen::Sha256Digest empty_race_relation_table_hash() { return empty_table_hash(5); }
inline worldgen::Sha256Digest empty_settlement_race_table_hash() { return empty_table_hash(5); }
// the two tables of P5-06 (schema 12) with no rows.
inline worldgen::Sha256Digest empty_figure_table_hash() { return empty_table_hash(19); }
inline worldgen::Sha256Digest empty_book_table_hash() { return empty_table_hash(6); }
inline worldgen::Sha256Digest empty_faction_table_hash() { return empty_table_hash(14); }   // schema 18 (14 at schema 14: 13 columns)
inline worldgen::Sha256Digest empty_guild_kind_table_hash() { return empty_table_hash(8); }   // FA-03 12.1
// the three tables of P5-11 9 (schema 15) with no rows.
inline worldgen::Sha256Digest empty_artifact_kind_table_hash() { return empty_table_hash(8); }
inline worldgen::Sha256Digest empty_artifact_table_hash() { return empty_table_hash(14); }
inline worldgen::Sha256Digest empty_artifact_holding_table_hash() { return empty_table_hash(14); }

// schema of every world at schema version 8 (the name is the P0 one):
// sqlite_schema rows ordered by type, then name: the automatic indexes of
// biome.key, culture.key, event_kind.key, layer.name and race.key (sql NULL,
// amendment 10), then the twenty-seven tables with their DDL. rootpage is excluded.
inline worldgen::Sha256Digest p0_schema_hash() {
    Encoder e;
    const auto index = [&e](std::string_view name, std::string_view table) {
        e.col_text("index");
        e.col_text(name);
        e.col_text(table);
        e.col_null();
    };
    const auto table = [&e](std::string_view name, std::string_view ddl) {
        e.col_text("table");
        e.col_text(name);
        e.col_text(name);
        e.col_text(ddl);
    };
    index("sqlite_autoindex_artifact_kind_1", "artifact_kind");   // P5-11 9
    index("sqlite_autoindex_beast_1", "beast");                 // P5-02 11.1
    index("sqlite_autoindex_biome_1", "biome");
    index("sqlite_autoindex_creature_kind_1", "creature_kind");   // P6-08a 13.1
    index("sqlite_autoindex_culture_1", "culture");
    index("sqlite_autoindex_event_kind_1", "event_kind");
    index("sqlite_autoindex_guild_kind_1", "guild_kind");   // FA-03 12.1
    index("sqlite_autoindex_layer_1", "layer");
    index("sqlite_autoindex_matter_kind_1", "matter_kind");   // P6-09b (key UNIQUE)
    index("sqlite_autoindex_monster_kind_1", "monster_kind");   // P5-02 11.1
    index("sqlite_autoindex_plan_kit_1", "plan_kit");   // P6-08 16 (plan_kit.key UNIQUE)
    index("sqlite_autoindex_quest_template_1", "quest_template");   // P6-07 9.1
    index("sqlite_autoindex_race_1", "race");
    index("sqlite_autoindex_structure_kit_1", "structure_kit");   // P6-09 17.1 (key UNIQUE)
    index("sqlite_autoindex_structure_style_1", "structure_style");
    table("age", DDL_AGE);
    table("artifact", DDL_ARTIFACT);   // P5-11 9
    table("artifact_holding", DDL_ARTIFACT_HOLDING);
    table("artifact_kind", DDL_ARTIFACT_KIND);
    table("beast", DDL_BEAST);
    table("beast_population", DDL_BEAST_POPULATION);
    table("biome", DDL_BIOME);
    table("book", DDL_BOOK);   // P5-06 9.3
    table("chronicle", DDL_CHRONICLE);   // P6-07 9.1
    table("civilization", DDL_CIVILIZATION);
    table("climate", DDL_CLIMATE);
    table("creature_kind", DDL_CREATURE_KIND);   // P6-08a 13.1 (schema 33)
    table("creature_place", DDL_CREATURE_PLACE);
    table("creature_rule", DDL_CREATURE_RULE);
    table("culture", DDL_CULTURE);
    table("derived_site", DDL_DERIVED_SITE);   // P6-04 12.1 (schema 23)
    table("dungeon", DDL_DUNGEON);
    table("dungeon_prize", DDL_DUNGEON_PRIZE);   // P6-04a 12.1
    table("event", DDL_EVENT);
    table("event_cause", DDL_EVENT_CAUSE);
    table("event_kind", DDL_EVENT_KIND);
    table("event_kind_role", DDL_EVENT_KIND_ROLE);
    table("event_kind_value", DDL_EVENT_KIND_VALUE);
    table("event_participant", DDL_EVENT_PARTICIPANT);
    table("event_site", DDL_EVENT_SITE);   // P6-04 12.1
    table("event_value", DDL_EVENT_VALUE);
    table("faction", DDL_FACTION);   // P5-08 9
    table("figure", DDL_FIGURE);   // P5-06 9.1
    table("god", DDL_GOD);
    table("guild_kind", DDL_GUILD_KIND);   // FA-03 12.1
    table("land_mark", DDL_LAND_MARK);   // P6-05 9.1
    table("land_mood", DDL_LAND_MOOD);   // P6-08a 13.1
    table("layer", DDL_LAYER);
    table("matter", DDL_MATTER);   // P6-09b
    table("matter_actor", DDL_MATTER_ACTOR);   // P6-09b
    table("matter_dungeon", DDL_MATTER_DUNGEON);   // P6-09b
    table("matter_ending", DDL_MATTER_ENDING);   // P6-09e
    table("matter_event", DDL_MATTER_EVENT);   // P6-09b
    table("matter_hook", DDL_MATTER_HOOK);   // P6-09b
    table("matter_key", DDL_MATTER_KEY);   // P6-09b
    table("matter_kind", DDL_MATTER_KIND);   // P6-09b
    table("matter_link", DDL_MATTER_LINK);   // P6-09e
    table("matter_place", DDL_MATTER_PLACE);   // P6-09b
    table("matter_rumour", DDL_MATTER_RUMOUR);   // P6-09e
    table("matter_side", DDL_MATTER_SIDE);   // P6-09e
    table("meta", DDL_META);
    table("monster", DDL_MONSTER);
    table("monster_kind", DDL_MONSTER_KIND);
    table("pass", DDL_PASS);
    table("phase", DDL_PHASE);
    table("plan_kit", DDL_PLAN_KIT);   // P6-08 16 (schema 30)
    table("plan_part", DDL_PLAN_PART);
    table("quest_hook", DDL_QUEST_HOOK);   // P6-07 9.1
    table("quest_hook_param", DDL_QUEST_HOOK_PARAM);
    table("quest_template", DDL_QUEST_TEMPLATE);
    table("quest_template_param", DDL_QUEST_TEMPLATE_PARAM);
    table("race", DDL_RACE);
    table("race_biome", DDL_RACE_BIOME);
    table("race_relation", DDL_RACE_RELATION);   // P5-03 16.1
    table("region", DDL_REGION);
    table("region_biome", DDL_REGION_BIOME);
    table("region_border", DDL_REGION_BORDER);
    table("region_control", DDL_REGION_CONTROL);
    table("region_name", DDL_REGION_NAME);
    table("relation", DDL_RELATION);
    table("road", DDL_ROAD);   // P6-03 13.1 (schema 22)
    table("rock_district", DDL_ROCK_DISTRICT);   // P6-07a 9.1 (schema 29)
    table("settlement", DDL_SETTLEMENT);
    table("settlement_census", DDL_SETTLEMENT_CENSUS);
    table("settlement_race", DDL_SETTLEMENT_RACE);   // P5-03 16.1
    table("site", DDL_SITE);
    table("site_layout", DDL_SITE_LAYOUT);   // P6-04 12.1
    table("site_plan", DDL_SITE_PLAN);   // P6-08 16
    table("sky_constellation", DDL_SKY_CONSTELLATION);   // P6-08d 11
    table("sky_day", DDL_SKY_DAY);
    table("sky_line", DDL_SKY_LINE);
    table("sky_star", DDL_SKY_STAR);
    table("sky_tide", DDL_SKY_TIDE);
    table("spellbook", DDL_SPELLBOOK);   // P6-06 8.1
    table("structure", DDL_STRUCTURE);   // P6-09 17.1
    table("structure_digger", DDL_STRUCTURE_DIGGER);
    table("structure_item", DDL_STRUCTURE_ITEM);
    table("structure_kit", DDL_STRUCTURE_KIT);
    table("structure_level", DDL_STRUCTURE_LEVEL);
    table("structure_link", DDL_STRUCTURE_LINK);
    table("structure_room", DDL_STRUCTURE_ROOM);
    table("structure_site", DDL_STRUCTURE_SITE);
    table("structure_style", DDL_STRUCTURE_STYLE);
    return e.digest();
}

// The `table` lines of hash --detail for a world whose only non-empty
// tables are layer and meta (schema 8): (name, digest) in ascending name.
inline std::vector<std::pair<std::string, worldgen::Sha256Digest>> empty_world_tables(
    const worldgen::Sha256Digest& layer, const worldgen::Sha256Digest& meta) {
    return {
        {"age", empty_age_table_hash()},
        {"artifact", empty_artifact_table_hash()},   // P5-11 9
        {"artifact_holding", empty_artifact_holding_table_hash()},
        {"artifact_kind", empty_artifact_kind_table_hash()},
        {"beast", empty_beast_table_hash()},                        // P5-02 11.1
        {"beast_population", empty_beast_population_table_hash()},
        {"biome", empty_biome_table_hash()},
        {"book", empty_book_table_hash()},   // P5-06 9.3
        {"chronicle", empty_table_hash(12)},   // P6-07 9.1
        {"civilization", empty_civilization_table_hash()},
        {"climate", empty_climate_table_hash()},
        {"creature_kind", empty_table_hash(12)},   // P6-08a 13.1
        {"creature_place", empty_table_hash(14)},
        {"creature_rule", empty_table_hash(18)},
        {"culture", empty_culture_table_hash()},
        {"derived_site", empty_table_hash(9)},   // P6-04 12.1
        {"dungeon", empty_table_hash(7)},
        {"dungeon_prize", empty_table_hash(10)},   // P6-04a 12.1
        {"event", empty_event_table_hash()},
        {"event_cause", empty_event_cause_table_hash()},
        {"event_kind", empty_event_kind_table_hash()},
        {"event_kind_role", empty_event_kind_role_table_hash()},
        {"event_kind_value", empty_event_kind_value_table_hash()},
        {"event_participant", empty_event_participant_table_hash()},
        {"event_site", empty_table_hash(3)},   // P6-04 12.1
        {"event_value", empty_event_value_table_hash()},
        {"faction", empty_faction_table_hash()},   // P5-08 9
        {"figure", empty_figure_table_hash()},   // P5-06 9.1
        {"god", empty_god_table_hash()},
        {"guild_kind", empty_guild_kind_table_hash()},   // FA-03 12.1
        {"land_mark", empty_table_hash(9)},   // P6-05 9.1
        {"land_mood", empty_table_hash(15)},   // P6-08a 13.1
        {"layer", layer},
        {"matter", empty_table_hash(12)},   // P6-09b
        {"matter_actor", empty_table_hash(14)},   // P6-09b
        {"matter_dungeon", empty_table_hash(3)},   // P6-09b
        {"matter_ending", empty_table_hash(11)},   // P6-09e
        {"matter_event", empty_table_hash(3)},   // P6-09b
        {"matter_hook", empty_table_hash(3)},   // P6-09b
        {"matter_key", empty_table_hash(10)},   // P6-09b
        {"matter_kind", empty_table_hash(7)},   // P6-09b
        {"matter_link", empty_table_hash(5)},   // P6-09e
        {"matter_place", empty_table_hash(12)},   // P6-09b
        {"matter_rumour", empty_table_hash(8)},   // P6-09e
        {"matter_side", empty_table_hash(16)},   // P6-09e
        {"meta", meta},
        {"monster", empty_monster_table_hash()},
        {"monster_kind", empty_monster_kind_table_hash()},
        {"pass", empty_pass_table_hash()},
        {"phase", empty_phase_table_hash()},
        {"plan_kit", empty_table_hash(46)},   // P6-08 16; P6-08c (L-M1)
        {"plan_part", empty_table_hash(8)},
        {"quest_hook", empty_table_hash(15)},   // P6-07 9.1
        {"quest_hook_param", empty_table_hash(3)},
        {"quest_template", empty_table_hash(7)},
        {"quest_template_param", empty_table_hash(4)},
        {"race", empty_race_table_hash()},
        {"race_biome", empty_race_biome_table_hash()},
        {"race_relation", empty_race_relation_table_hash()},       // P5-03 16.1
        {"region", empty_region_table_hash()},
        {"region_biome", empty_region_biome_table_hash()},
        {"region_border", empty_region_border_table_hash()},
        {"region_control", empty_region_control_table_hash()},
        {"region_name", empty_region_name_table_hash()},
        {"relation", empty_relation_table_hash()},
        {"road", empty_table_hash(16)},   // P6-03 13.1
        {"rock_district", empty_table_hash(10)},   // P6-07a 9.1
        {"settlement", empty_settlement_table_hash()},
        {"settlement_census", empty_settlement_census_table_hash()},
        {"settlement_race", empty_settlement_race_table_hash()},   // P5-03 16.1
        {"site", empty_site_table_hash()},
        {"site_layout", empty_table_hash(2)},   // P6-04 12.1
        {"site_plan", empty_table_hash(24)},   // P6-08 16; P6-08c (L-M1); r5 sliver
        {"sky_constellation", empty_table_hash(10)},   // P6-08d 11
        {"sky_day", empty_table_hash(12)},
        {"sky_line", empty_table_hash(3)},
        {"sky_star", empty_table_hash(10)},
        {"sky_tide", empty_table_hash(5)},
        {"spellbook", empty_table_hash(8)},   // P6-06 8.1
        {"structure", empty_table_hash(32)},   // P6-09 17.1
        {"structure_digger", empty_table_hash(2)},
        {"structure_item", empty_table_hash(5)},
        {"structure_kit", empty_table_hash(32)},
        {"structure_level", empty_table_hash(6)},
        {"structure_link", empty_table_hash(13)},
        {"structure_room", empty_table_hash(13)},
        {"structure_site", empty_table_hash(5)},
        {"structure_style", empty_table_hash(8)},
    };
}

// layer <name>: u32 width, u32 height, u8 type code, then elements
// little-endian at their natural size.
inline worldgen::Sha256Digest layer_hash_u8(std::uint32_t w, std::uint32_t h, const std::vector<std::uint8_t>& v) {
    Encoder e;
    e.u32(w);
    e.u32(h);
    e.u8(1);
    for (const std::uint8_t x : v) {
        e.u8(x);
    }
    return e.digest();
}
inline worldgen::Sha256Digest layer_hash_i16(std::uint32_t w, std::uint32_t h, const std::vector<std::int16_t>& v) {
    Encoder e;
    e.u32(w);
    e.u32(h);
    e.u8(4);
    for (const std::int16_t x : v) {
        e.u16(static_cast<std::uint16_t>(x));
    }
    return e.digest();
}

// --- Section 7 report -------------------------------------------------------------

// The exact report of section 7 for generate --seed 0, in format v3 (P0-04
// amendment 16, P1-00 10.3, P1-07 7): the header line is "# worldgen report v4"; the
// v1 sections follow unchanged, and an empty world has no [geography].
inline constexpr std::string_view REPORT_SEED_0 =
    "# worldgen report v23\n"
    "[meta]\n"
    "content_hash = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\n"
    "format = the-unmapped-world\n"
    "generator_version = 0.63.0\n"
    "history_end_year = 6000\n"
    "param.civs_per_race = auto\n"
    "param.divine_activity = normal\n"
    "param.divine_script =\n"
    "param.event_intensity = normal\n"
    "param.history_detail = normal\n"
    "param.history_span = 6000\n"
    "param.map_size = 1024\n"
    "param.monster_pressure = normal\n"
    "param.races = elf,goblin,dwarf,faerie,human,orc\n"
    "schema_version = 38\n"
    "seed = 0\n"
    "seed_phrase =\n"
    "stages =\n"
    "[tables]\n"
    "age = 0\n"
    "artifact = 0\nartifact_holding = 0\nartifact_kind = 0\n"
    "beast = 0\n"
    "beast_population = 0\n"
    "biome = 0\nbook = 0\n"
    "chronicle = 0\n"
    "civilization = 0\n"
    "climate = 0\n"
    "creature_kind = 0\ncreature_place = 0\ncreature_rule = 0\n"
    "culture = 0\n"
    "derived_site = 0\n"
    "dungeon = 0\n"
    "dungeon_prize = 0\n"
    "event = 0\n"
    "event_cause = 0\n"
    "event_kind = 0\n"
    "event_kind_role = 0\n"
    "event_kind_value = 0\n"
    "event_participant = 0\n"
    "event_site = 0\n"
    "event_value = 0\nfaction = 0\nfigure = 0\n"
    "god = 0\n"
    "guild_kind = 0\n"
    "land_mark = 0\n"
    "land_mood = 0\n"
    "layer = 0\n"
    "matter = 0\n"
    "matter_actor = 0\n"
    "matter_dungeon = 0\n"
    "matter_ending = 0\n"
    "matter_event = 0\n"
    "matter_hook = 0\n"
    "matter_key = 0\n"
    "matter_kind = 0\n"
    "matter_link = 0\n"
    "matter_place = 0\n"
    "matter_rumour = 0\n"
    "matter_side = 0\n"
    "meta = 17\n"
    "monster = 0\n"
    "monster_kind = 0\n"
    "pass = 0\n"
    "phase = 0\n"
    "plan_kit = 0\nplan_part = 0\n"
    "quest_hook = 0\n"
    "quest_hook_param = 0\n"
    "quest_template = 0\n"
    "quest_template_param = 0\n"
    "race = 0\n"
    "race_biome = 0\n"
    "race_relation = 0\n"
    "region = 0\n"
    "region_biome = 0\n"
    "region_border = 0\n"
    "region_control = 0\n"
    "region_name = 0\n"
    "relation = 0\n"
    "road = 0\nrock_district = 0\n"
    "settlement = 0\n"
    "settlement_census = 0\n"
    "settlement_race = 0\n"
    "site = 0\n"
    "site_layout = 0\nsite_plan = 0\nsky_constellation = 0\nsky_day = 0\nsky_line = 0\nsky_star = 0\nsky_tide = 0\nspellbook = 0\nstructure = 0\nstructure_digger = 0\nstructure_item = 0\nstructure_kit = 0\nstructure_level = 0\nstructure_link = 0\nstructure_room = 0\nstructure_site = 0\nstructure_style = 0\n"
    "[layers]\n"
    "(none)\n";

}  // namespace p004
