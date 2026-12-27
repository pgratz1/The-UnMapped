#pragma once

// World database schema, version 9 (spec P0-02 sections 4.2, 5;
// docs/specs/schema.md; table `pass` from P1-01 section 9.1, schema 2;
// tables `biome` and `climate` from P1-04 section 3 and P1-03 section 3,
// schema 3; column climate.temp_offset_dc, schema 4, P0-02 amendment 16;
// tables `region`, `region_border` and `region_biome` from P1-06 section 3,
// schema 5, P0-02 amendment 17; tables `race`, `race_biome`, `culture`,
// `god` and `age` and the eight history `meta` keys from P3-03 sections 4.2
// and 5, schema 6, P0-02 amendment 18; the thirteen history tables and
// meta key history_end_year from P3-04 section 9, schema 7, P0-02
// amendment 19).
//
// The DDL strings below are stored verbatim in sqlite_schema and are
// therefore part of every world file. Each is one line with single spaces,
// exactly as written in P0-02 section 5.4. Never load them from a file.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace worldgen::db {

// The schema version (P0-02 5.2 rule 1). Written to PRAGMA user_version
// and meta.schema_version; a reader supports exactly this version.
inline constexpr std::int64_t SCHEMA_VERSION = 38;  // P6-09e 15.1: matter_actor gains 8 columns, matter_key 3; tables matter_side, matter_ending, matter_link, matter_rumour (P6-09b at 37, P6-09b 14.1: tables matter_kind, matter, matter_place, matter_actor, matter_event, matter_key, matter_dungeon, matter_hook (P6-09a at 36: P6-09a 10: site.ending 10, event kind 149 and the values floor, curse and maimed, no DDL change (P6-09 at 35: P6-09 17.1: tables structure_kit, structure_style, structure_digger, structure, structure_site, structure_level, structure_room, structure_link, structure_item (P6-08d at 34: P6-08d 11.1: tables sky_day, sky_tide, sky_constellation, sky_star, sky_line (P6-08a at 33: tables land_mood, creature_kind, creature_rule, creature_place (P6-08c at 32: plan_kit gains 19 kit character columns, site_plan gains veil and veil_welcome (P6-08b at 31: plan_kit gains lot_w, lot_d, civic, tunnel (P6-08 at 30: tables plan_kit, site_plan, plan_part (P6-07a at 29: table rock_district (P6-07 at 28: tables quest_template, quest_template_param, chronicle, quest_hook, quest_hook_param (P6-06a at 27: road.trace 4 ferry, land_mark.strength of M6 and M9, no DDL change (P6-06 at 26: table spellbook; P6-04a at 25: table dungeon_prize; P6-05 at 24: table land_mark; P6-04 at 23: tables derived_site, site_layout, dungeon, event_site; P6-03 at 22: table road))))))))))))

// PRAGMA application_id of every world file: 0x554E4D50, ASCII "UNMP"
// (P0-02 4.2, header offset 68 in 6.1).
inline constexpr std::uint32_t APPLICATION_ID = 0x554E4D50U;

// Page size of every world file and of the working database (P0-02 4.1, 4.2).
inline constexpr std::uint32_t PAGE_SIZE = 4096U;

// DDL of the meta table (P0-02 5.4), executed first.
inline constexpr std::string_view DDL_META =
    "CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL) STRICT, WITHOUT ROWID";

// DDL of the layer table (P0-02 5.4), executed second.
inline constexpr std::string_view DDL_LAYER =
    "CREATE TABLE layer (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, width INTEGER NOT NULL, "
    "height INTEGER NOT NULL, format TEXT NOT NULL, data BLOB NOT NULL) STRICT";

// DDL of the pass table (P1-01 9.1, schema version 2), executed third.
inline constexpr std::string_view DDL_PASS =
    "CREATE TABLE pass (id INTEGER PRIMARY KEY, range_id INTEGER NOT NULL, kind INTEGER NOT NULL, "
    "capped INTEGER NOT NULL, col_x INTEGER NOT NULL, col_y INTEGER NOT NULL, saddle_dm INTEGER NOT NULL, "
    "col_dm INTEGER NOT NULL, path BLOB NOT NULL) STRICT";

// The name of the pass table (P1-01 9.1).
inline constexpr std::string_view PASS_TABLE = "pass";

// DDL of the biome table (P1-04 3, schema version 3), executed fourth: one
// row per loaded biome definition, written by the biome stage.
inline constexpr std::string_view DDL_BIOME =
    "CREATE TABLE biome (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, "
    "colour INTEGER NOT NULL, water INTEGER NOT NULL) STRICT";

// DDL of the climate table (P1-03 3, schema version 4; the column
// temp_offset_dc is new in version 4), executed fifth: one row (id 1)
// written by the climate stage.
inline constexpr std::string_view DDL_CLIMATE =
    "CREATE TABLE climate (id INTEGER PRIMARY KEY, wind_toward INTEGER NOT NULL, temp_offset_dc INTEGER NOT NULL) "
    "STRICT";

// The names of the biome and climate tables (P1-04 3, P1-03 3).
inline constexpr std::string_view BIOME_TABLE = "biome";
inline constexpr std::string_view CLIMATE_TABLE = "climate";

// DDL of the region table (P1-06 3.1, schema version 5), executed sixth:
// one row per region, written by the regions stage in id order.
inline constexpr std::string_view DDL_REGION =
    "CREATE TABLE region (id INTEGER PRIMARY KEY, name TEXT NOT NULL, biome INTEGER NOT NULL, "
    "x_min INTEGER NOT NULL, y_min INTEGER NOT NULL, x_max INTEGER NOT NULL, y_max INTEGER NOT NULL, "
    "seed_x INTEGER NOT NULL, seed_y INTEGER NOT NULL, landmass INTEGER NOT NULL, cells INTEGER NOT NULL, "
    "lake_cells INTEGER NOT NULL, river_cells INTEGER NOT NULL, river_class_max INTEGER NOT NULL, "
    "coast_cells INTEGER NOT NULL, walk_cells INTEGER NOT NULL, walk_area INTEGER NOT NULL, "
    "elev_mean_dm INTEGER NOT NULL, elev_max_dm INTEGER NOT NULL, fertility_mean INTEGER NOT NULL, "
    "forage_mean INTEGER NOT NULL, timber_mean INTEGER NOT NULL, ore_mean INTEGER NOT NULL, "
    "fresh_water_mean INTEGER NOT NULL, habitability_mean INTEGER NOT NULL, habitability_p90 INTEGER NOT NULL, "
    "ore_rich_cells INTEGER NOT NULL, ore_reach_cells INTEGER NOT NULL) STRICT";

// DDL of the region_border table (P1-06 3.1, schema version 5), executed
// seventh: one row per pair of bordering regions, in (a, b) order.
inline constexpr std::string_view DDL_REGION_BORDER =
    "CREATE TABLE region_border (a INTEGER NOT NULL, b INTEGER NOT NULL, length_m INTEGER NOT NULL, "
    "low_dm INTEGER NOT NULL, low_x INTEGER NOT NULL, low_y INTEGER NOT NULL, walk_pairs INTEGER NOT NULL, "
    "river_pairs INTEGER NOT NULL, river_class_max INTEGER NOT NULL, pass_id INTEGER NOT NULL, "
    "passes INTEGER NOT NULL, PRIMARY KEY (a, b)) STRICT, WITHOUT ROWID";

// DDL of the region_biome table (P1-06 3.1, schema version 5), executed
// eighth: cells per region and biome code, in (region, biome) order.
inline constexpr std::string_view DDL_REGION_BIOME =
    "CREATE TABLE region_biome (region INTEGER NOT NULL, biome INTEGER NOT NULL, cells INTEGER NOT NULL, "
    "PRIMARY KEY (region, biome)) STRICT, WITHOUT ROWID";

// The names of the three region tables (P1-06 3.1).
inline constexpr std::string_view REGION_TABLE = "region";
inline constexpr std::string_view REGION_BORDER_TABLE = "region_border";
inline constexpr std::string_view REGION_BIOME_TABLE = "region_biome";

// DDL of the chronology tables (P3-03 5.1, schema version 6), executed
// ninth to thirteenth: written by the chronology stage, empty when it did
// not run. race: one row per race definition (present or not); race_biome:
// one row per listed biome preference; culture: one row per culture
// definition; god: one row per race (its creator god, id = race id); age:
// one row per present race. awakening_year is NULL exactly for an absent
// race.
inline constexpr std::string_view DDL_RACE =
    "CREATE TABLE race (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT NOT NULL, "
    "adjective TEXT NOT NULL, camp INTEGER NOT NULL, lifespan_years INTEGER NOT NULL, generation_years INTEGER NOT "
    "NULL, culture INTEGER NOT NULL, present INTEGER NOT NULL, awakening_year INTEGER, creator_god INTEGER NOT NULL) "
    "STRICT";
inline constexpr std::string_view DDL_RACE_BIOME =
    "CREATE TABLE race_biome (race INTEGER NOT NULL, biome INTEGER NOT NULL, weight INTEGER NOT NULL, "
    "PRIMARY KEY (race, biome)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_CULTURE =
    "CREATE TABLE culture (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, race INTEGER NOT "
    "NULL) STRICT";
inline constexpr std::string_view DDL_GOD =
    "CREATE TABLE god (id INTEGER PRIMARY KEY, name TEXT NOT NULL, camp INTEGER NOT NULL, domain INTEGER NOT NULL, "
    "title TEXT NOT NULL, race INTEGER NOT NULL) STRICT";  // schema 14 (P5-08 9): domain, title, race
inline constexpr std::string_view DDL_AGE =
    "CREATE TABLE age (id INTEGER PRIMARY KEY, race INTEGER NOT NULL, start_year INTEGER NOT NULL, end_year INTEGER "
    "NOT NULL, name TEXT NOT NULL) STRICT";

// The names of the five chronology tables (P3-03 5.1).
inline constexpr std::string_view RACE_TABLE = "race";
inline constexpr std::string_view RACE_BIOME_TABLE = "race_biome";
inline constexpr std::string_view CULTURE_TABLE = "culture";
inline constexpr std::string_view GOD_TABLE = "god";
inline constexpr std::string_view AGE_TABLE = "age";

// DDL of the history tables (P3-04 9.1, schema version 7), executed
// fourteenth to twenty-sixth: written by the history stage, empty when it
// did not run. The event catalogue (event_kind, event_kind_role,
// event_kind_value), the phases and the event log (phase, event,
// event_participant, event_cause, event_value), the entities at the end of
// the run (civilization, settlement) and the by-year tables
// (settlement_census, region_control, relation). Nullable columns:
// civilization.ended_year, settlement.ruined_year, region_control.to_year,
// relation.until.
inline constexpr std::string_view DDL_EVENT_KIND =
    "CREATE TABLE event_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, caused INTEGER NOT NULL, region_use "
    "INTEGER NOT NULL, settlement_use INTEGER NOT NULL, salience INTEGER NOT NULL, template TEXT NOT NULL) STRICT";
inline constexpr std::string_view DDL_EVENT_KIND_ROLE =
    "CREATE TABLE event_kind_role (kind INTEGER NOT NULL, seq INTEGER NOT NULL, role TEXT NOT NULL, entity_type "
    "INTEGER NOT NULL, min_count INTEGER NOT NULL, max_count INTEGER NOT NULL, PRIMARY KEY (kind, seq)) STRICT, "
    "WITHOUT ROWID";
inline constexpr std::string_view DDL_EVENT_KIND_VALUE =
    "CREATE TABLE event_kind_value (kind INTEGER NOT NULL, seq INTEGER NOT NULL, key TEXT NOT NULL, PRIMARY KEY "
    "(kind, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_PHASE =
    "CREATE TABLE phase (id INTEGER PRIMARY KEY, age INTEGER NOT NULL, kind INTEGER NOT NULL, start_year INTEGER NOT "
    "NULL, end_year INTEGER NOT NULL, trigger_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_EVENT =
    "CREATE TABLE event (id INTEGER PRIMARY KEY, year INTEGER NOT NULL, end_year INTEGER NOT NULL, kind INTEGER NOT "
    "NULL, phase INTEGER NOT NULL, region INTEGER NOT NULL, settlement INTEGER NOT NULL, salience INTEGER NOT NULL) "
    "STRICT";
inline constexpr std::string_view DDL_EVENT_PARTICIPANT =
    "CREATE TABLE event_participant (event INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, "
    "entity_type INTEGER NOT NULL, entity_id INTEGER NOT NULL, PRIMARY KEY (event, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_EVENT_CAUSE =
    "CREATE TABLE event_cause (event INTEGER NOT NULL, cause INTEGER NOT NULL, PRIMARY KEY (event, cause)) STRICT, "
    "WITHOUT ROWID";
inline constexpr std::string_view DDL_EVENT_VALUE =
    "CREATE TABLE event_value (event INTEGER NOT NULL, seq INTEGER NOT NULL, value INTEGER NOT NULL, PRIMARY KEY "
    "(event, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_CIVILIZATION =
    "CREATE TABLE civilization (id INTEGER PRIMARY KEY, name TEXT NOT NULL, race INTEGER NOT NULL, culture INTEGER "
    "NOT NULL, home_region INTEGER NOT NULL, capital INTEGER NOT NULL, founded_year INTEGER NOT NULL, founding_event "
    "INTEGER NOT NULL, ended_year INTEGER, ending_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SETTLEMENT =
    "CREATE TABLE settlement (id INTEGER PRIMARY KEY, name TEXT NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, "
    "region INTEGER NOT NULL, founder_civ INTEGER NOT NULL, founded_year INTEGER NOT NULL, founding_event INTEGER NOT "
    "NULL, owner_civ INTEGER NOT NULL, kind INTEGER NOT NULL, status INTEGER NOT NULL, population INTEGER NOT NULL, "
    "ruined_year INTEGER, ruin_event INTEGER NOT NULL, ending INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SETTLEMENT_CENSUS =
    "CREATE TABLE settlement_census (settlement INTEGER NOT NULL, year INTEGER NOT NULL, owner_civ INTEGER NOT NULL, "
    "kind INTEGER NOT NULL, status INTEGER NOT NULL, population INTEGER NOT NULL, PRIMARY KEY (settlement, year)) "
    "STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_REGION_CONTROL =
    "CREATE TABLE region_control (region INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, civ INTEGER "
    "NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (region, from_year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_RELATION =
    "CREATE TABLE relation (a_type INTEGER NOT NULL, a_id INTEGER NOT NULL, b_type INTEGER NOT NULL, b_id INTEGER NOT "
    "NULL, kind TEXT NOT NULL, since INTEGER NOT NULL, until INTEGER, since_event INTEGER NOT NULL, until_event "
    "INTEGER NOT NULL, PRIMARY KEY (a_type, a_id, b_type, b_id, kind, since)) STRICT, WITHOUT ROWID";

// The names of the thirteen history tables (P3-04 9.1), in DDL order.
inline constexpr std::string_view EVENT_KIND_TABLE = "event_kind";
inline constexpr std::string_view EVENT_KIND_ROLE_TABLE = "event_kind_role";
inline constexpr std::string_view EVENT_KIND_VALUE_TABLE = "event_kind_value";
inline constexpr std::string_view PHASE_TABLE = "phase";
inline constexpr std::string_view EVENT_TABLE = "event";
inline constexpr std::string_view EVENT_PARTICIPANT_TABLE = "event_participant";
inline constexpr std::string_view EVENT_CAUSE_TABLE = "event_cause";
inline constexpr std::string_view EVENT_VALUE_TABLE = "event_value";
inline constexpr std::string_view CIVILIZATION_TABLE = "civilization";
inline constexpr std::string_view SETTLEMENT_TABLE = "settlement";
inline constexpr std::string_view SETTLEMENT_CENSUS_TABLE = "settlement_census";
inline constexpr std::string_view REGION_CONTROL_TABLE = "region_control";
inline constexpr std::string_view RELATION_TABLE = "relation";
inline constexpr std::array<std::string_view, 13> HISTORY_TABLES = {
    EVENT_KIND_TABLE,        EVENT_KIND_ROLE_TABLE,   EVENT_KIND_VALUE_TABLE, PHASE_TABLE,
    EVENT_TABLE,             EVENT_PARTICIPANT_TABLE, EVENT_CAUSE_TABLE,      EVENT_VALUE_TABLE,
    CIVILIZATION_TABLE,      SETTLEMENT_TABLE,        SETTLEMENT_CENSUS_TABLE, REGION_CONTROL_TABLE,
    RELATION_TABLE};

// DDL of table region_name (P3-04 r21 23.4, P5-12 7.2, schema version 8),
// executed twenty-seventh, after relation: one row per renaming of a region
// by history, written by the history stage in (region, from_year) order,
// empty when it did not run. region.name is never rewritten.
inline constexpr std::string_view DDL_REGION_NAME =
    "CREATE TABLE region_name (region INTEGER NOT NULL, from_year INTEGER NOT NULL, name TEXT NOT NULL, culture "
    "INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (region, from_year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view REGION_NAME_TABLE = "region_name";

// DDL of the tables of P5-02 11.1 (schema version 9), executed after
// region_name, in this order: the beast and monster kinds of the data, the
// beast counts by region and year, the monsters and the sites, written by
// the history stage, empty when it did not run. Nullable columns:
// monster.died, site.ended_year.
inline constexpr std::string_view DDL_BEAST =
    "CREATE TABLE beast (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT NOT NULL, "
    "menace INTEGER NOT NULL, food INTEGER NOT NULL, bold_phrases TEXT NOT NULL) STRICT";
inline constexpr std::string_view DDL_MONSTER_KIND =
    "CREATE TABLE monster_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, noun TEXT NOT "
    "NULL, grouped INTEGER NOT NULL, wake INTEGER NOT NULL, might INTEGER NOT NULL, raid_phrases TEXT NOT NULL) "
    "STRICT";
inline constexpr std::string_view DDL_BEAST_POPULATION =
    "CREATE TABLE beast_population (region INTEGER NOT NULL, beast INTEGER NOT NULL, year INTEGER NOT NULL, count "
    "INTEGER NOT NULL, PRIMARY KEY (region, beast, year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MONSTER =
    "CREATE TABLE monster (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, lair_site INTEGER NOT "
    "NULL, born INTEGER NOT NULL, born_event INTEGER NOT NULL, died INTEGER, death_event INTEGER NOT NULL, slain_by "
    "INTEGER NOT NULL, status INTEGER NOT NULL, hoard INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SITE =
    "CREATE TABLE site (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, region INTEGER NOT NULL, x "
    "INTEGER NOT NULL, y INTEGER NOT NULL, settlement INTEGER NOT NULL, founder_civ INTEGER NOT NULL, monster INTEGER "
    "NOT NULL, origin_year INTEGER NOT NULL, origin_event INTEGER NOT NULL, ended_year INTEGER, ending_event INTEGER "
    "NOT NULL, ending INTEGER NOT NULL) STRICT";
inline constexpr std::string_view BEAST_TABLE = "beast";
inline constexpr std::string_view MONSTER_KIND_TABLE = "monster_kind";
inline constexpr std::string_view BEAST_POPULATION_TABLE = "beast_population";
inline constexpr std::string_view MONSTER_TABLE = "monster";
inline constexpr std::string_view SITE_TABLE = "site";

// DDL of the tables of P5-03 16.1 (schema version 10), executed after site,
// in this order: the dispositions of the race pairs by year and the shares
// and standings of the races of each settlement by year, written by the
// history stage, empty when it did not run.
inline constexpr std::string_view DDL_RACE_RELATION =
    "CREATE TABLE race_relation (race_a INTEGER NOT NULL, race_b INTEGER NOT NULL, year INTEGER NOT NULL, "
    "disposition INTEGER NOT NULL, band INTEGER NOT NULL, PRIMARY KEY (race_a, race_b, year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_SETTLEMENT_RACE =
    "CREATE TABLE settlement_race (settlement INTEGER NOT NULL, race INTEGER NOT NULL, year INTEGER NOT NULL, share "
    "INTEGER NOT NULL, standing INTEGER NOT NULL, PRIMARY KEY (settlement, race, year)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view RACE_RELATION_TABLE = "race_relation";
inline constexpr std::string_view SETTLEMENT_RACE_TABLE = "settlement_race";

// DDL of the tables of P5-06 9.1 and 9.3 (schema version 12), executed after
// settlement_race, in this order: the named figures and the books, written
// by the history stage, empty when it did not run. Nullable column:
// figure.died.
inline constexpr std::string_view DDL_FIGURE =
    "CREATE TABLE figure (id INTEGER PRIMARY KEY, name TEXT NOT NULL, epithet TEXT NOT NULL, role INTEGER NOT NULL, "
    "race INTEGER NOT NULL, culture INTEGER NOT NULL, civ INTEGER NOT NULL, born INTEGER NOT NULL, office_from "
    "INTEGER NOT NULL, start_event INTEGER NOT NULL, died INTEGER, death_event INTEGER NOT NULL, death_region INTEGER "
    "NOT NULL, death_settlement INTEGER NOT NULL, status INTEGER NOT NULL, reign_no INTEGER NOT NULL, regnal INTEGER "
    "NOT NULL, temper INTEGER NOT NULL, skill INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_BOOK =
    "CREATE TABLE book (id INTEGER PRIMARY KEY, title TEXT NOT NULL, author INTEGER NOT NULL, site INTEGER NOT NULL, "
    "year INTEGER NOT NULL, event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view FIGURE_TABLE = "figure";
inline constexpr std::string_view BOOK_TABLE = "book";

// DDL of table faction (P5-08 9, schema version 14), executed after book:
// the cults (kind 1), written by the history stage in ascending id, empty
// when it did not run. Nullable column: ended_year.
inline constexpr std::string_view DDL_FACTION =
    "CREATE TABLE faction (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, civ INTEGER NOT NULL, "
    "god INTEGER NOT NULL, founder INTEGER NOT NULL, seat INTEGER NOT NULL, founded_year INTEGER NOT NULL, "
    "founding_event INTEGER NOT NULL, ended_year INTEGER, ending_event INTEGER NOT NULL, ending INTEGER NOT NULL, "
    "status INTEGER NOT NULL, subkind INTEGER NOT NULL) STRICT";  // schema 18 (FA-03 12.1): subkind
inline constexpr std::string_view FACTION_TABLE = "faction";

// DDL of the tables of P5-11 9 (schema version 15), executed after faction:
// the artifact kinds (one row per artifact definition), the artifacts
// (ascending id) and their holdings ((artifact, seq) ascending; to_year NULL
// for the open holding), written by the history stage, empty when it did not
// run (artifact_kind is written whenever the history stage runs).
inline constexpr std::string_view DDL_ARTIFACT_KIND =
    "CREATE TABLE artifact_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, noun TEXT "
    "NOT NULL, class INTEGER NOT NULL, battle_permille INTEGER NOT NULL, hunt_permille INTEGER NOT NULL, "
    "claim_permille INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_ARTIFACT =
    "CREATE TABLE artifact (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, civ INTEGER NOT NULL, "
    "maker_kind INTEGER NOT NULL, maker INTEGER NOT NULL, god INTEGER NOT NULL, maker_civ INTEGER NOT NULL, "
    "maker_site INTEGER NOT NULL, made_year INTEGER NOT NULL, made_event INTEGER NOT NULL, occasion_event INTEGER "
    "NOT NULL, deep INTEGER NOT NULL, status INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_ARTIFACT_HOLDING =
    "CREATE TABLE artifact_holding (artifact INTEGER NOT NULL, seq INTEGER NOT NULL, from_year INTEGER NOT NULL, "
    "to_year INTEGER, state INTEGER NOT NULL, holder_type INTEGER NOT NULL, holder INTEGER NOT NULL, region INTEGER "
    "NOT NULL, settlement INTEGER NOT NULL, site INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, event "
    "INTEGER NOT NULL, until_event INTEGER NOT NULL, PRIMARY KEY (artifact, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view ARTIFACT_KIND_TABLE = "artifact_kind";
inline constexpr std::string_view ARTIFACT_TABLE = "artifact";
inline constexpr std::string_view ARTIFACT_HOLDING_TABLE = "artifact_holding";

// DDL of table guild_kind (FA-03 12.1, schema version 18), executed after
// artifact_holding: an echo of the guild data, written by the history stage
// in id order whenever it runs.
inline constexpr std::string_view DDL_GUILD_KIND =
    "CREATE TABLE guild_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, noun TEXT NOT "
    "NULL, side INTEGER NOT NULL, hidden INTEGER NOT NULL, min_kind INTEGER NOT NULL, work TEXT NOT NULL) STRICT";
inline constexpr std::string_view GUILD_KIND_TABLE = "guild_kind";

// DDL of table road (P6-03 13.1, schema version 22), executed after
// guild_kind: the derived road network (roads, pass roads, trails and sea
// routes as cell chains), written by the stage routes in id order.
inline constexpr std::string_view DDL_ROAD =
    "CREATE TABLE road (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, width INTEGER NOT NULL, from_settlement "
    "INTEGER NOT NULL, to_settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, to_site INTEGER NOT NULL, builder "
    "INTEGER NOT NULL, partner INTEGER NOT NULL, built_year INTEGER NOT NULL, built_event INTEGER NOT NULL, "
    "ended_year INTEGER, ending_event INTEGER NOT NULL, trace INTEGER NOT NULL, cells INTEGER NOT NULL, points BLOB "
    "NOT NULL) STRICT";
inline constexpr std::string_view ROAD_TABLE = "road";

// DDL of the tables of P6-04 12.1 (schema version 23), executed after road,
// in this order: the derived sites (ids after every site.id, kinds 11 to 15),
// the layout seed of every site of either table, the dungeon records and the
// links of events to derived sites. Written by the stage sites only.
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
inline constexpr std::string_view DERIVED_SITE_TABLE = "derived_site";
inline constexpr std::string_view SITE_LAYOUT_TABLE = "site_layout";
inline constexpr std::string_view DUNGEON_TABLE = "dungeon";
inline constexpr std::string_view EVENT_SITE_TABLE = "event_site";

// DDL of the table of P6-05 9.1 (schema version 24), executed after
// event_site: the land marks, written by the stage marks only.
inline constexpr std::string_view DDL_LAND_MARK =
    "CREATE TABLE land_mark (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT "
    "NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, strength "
    "INTEGER NOT NULL) STRICT";
inline constexpr std::string_view LAND_MARK_TABLE = "land_mark";

// DDL of the table of P6-04a 12.1 (schema version 25), executed after
// land_mark: the prizes of the dungeons (artifacts, hoards, lesser items and
// caches), written by the stage sites only, ascending (site, rank), ids from 1.
inline constexpr std::string_view DDL_DUNGEON_PRIZE =
    "CREATE TABLE dungeon_prize (id INTEGER PRIMARY KEY, site INTEGER NOT NULL, kind INTEGER NOT NULL, subkind "
    "INTEGER NOT NULL, ref INTEGER NOT NULL, quality INTEGER NOT NULL, worth INTEGER NOT NULL, civ INTEGER NOT NULL, "
    "figure INTEGER NOT NULL, source_event INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DUNGEON_PRIZE_TABLE = "dungeon_prize";

// DDL of the table of P6-06 8.1 (schema version 26), executed after
// dungeon_prize: the copies of the books, written by the stage spellbooks
// only, ascending (book, place, site, settlement), ids from 1.
inline constexpr std::string_view DDL_SPELLBOOK =
    "CREATE TABLE spellbook (id INTEGER PRIMARY KEY, book INTEGER NOT NULL, place INTEGER NOT NULL, state INTEGER "
    "NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT "
    "NULL) STRICT";
inline constexpr std::string_view SPELLBOOK_TABLE = "spellbook";

// DDL of the tables of P6-07 9.1 (schema version 28), executed after
// spellbook: the quest templates (an echo of the data kind quest_hook and the
// compiled parameter lists), the placed chronicles and the quest hooks,
// written by the stage hooks only.
inline constexpr std::string_view DDL_QUEST_TEMPLATE =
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
inline constexpr std::string_view QUEST_TEMPLATE_TABLE = "quest_template";
inline constexpr std::string_view QUEST_TEMPLATE_PARAM_TABLE = "quest_template_param";
inline constexpr std::string_view CHRONICLE_TABLE = "chronicle";
inline constexpr std::string_view QUEST_HOOK_TABLE = "quest_hook";
inline constexpr std::string_view QUEST_HOOK_PARAM_TABLE = "quest_hook_param";

// DDL of the table of P6-07a 9.1 (schema version 29), executed after
// quest_hook_param: the rock districts, written by the stage rock only.
inline constexpr std::string_view DDL_ROCK_DISTRICT =
    "CREATE TABLE rock_district (id INTEGER PRIMARY KEY, site_x INTEGER NOT NULL, site_y INTEGER NOT NULL, cells "
    "INTEGER NOT NULL, land_cells INTEGER NOT NULL, rock_cells INTEGER NOT NULL, character INTEGER NOT NULL, "
    "rock_type INTEGER NOT NULL, density INTEGER NOT NULL, joint INTEGER NOT NULL) STRICT";
inline constexpr std::string_view ROCK_DISTRICT_TABLE = "rock_district";

// DDL of the tables of P6-08 16 (schema version 30), executed after
// rock_district: the settlement plans, written by the stage plans only.
inline constexpr std::string_view DDL_PLAN_KIT =
    "CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB "
    "NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, "
    "ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled "
    "INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER "
    "NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL, lanes INTEGER NOT NULL, lot_w INTEGER NOT NULL, lot_d "
    "INTEGER NOT NULL, civic BLOB NOT NULL, tunnel INTEGER NOT NULL, terrace_mm INTEGER NOT NULL, gate_only_mm "
    "INTEGER NOT NULL, gate_only_m INTEGER NOT NULL, court_m2k INTEGER NOT NULL, court_max INTEGER NOT NULL, "
    "galleries INTEGER NOT NULL, arc INTEGER NOT NULL, arc_2 INTEGER NOT NULL, tunnel_loops INTEGER NOT NULL, "
    "trunk_gap_m INTEGER NOT NULL, trunk_m INTEGER NOT NULL, tower_every INTEGER NOT NULL, tower_m INTEGER NOT "
    "NULL, grid_main INTEGER NOT NULL, veil_m INTEGER NOT NULL, veil_welcome_m INTEGER NOT NULL, lot_vary INTEGER "
    "NOT NULL, great INTEGER NOT NULL, great_m INTEGER NOT NULL, gov_m INTEGER NOT NULL, guild_halls INTEGER NOT "
    "NULL, shops INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_SITE_PLAN =
    "CREATE TABLE site_plan (id INTEGER PRIMARY KEY, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, kit "
    "INTEGER NOT NULL, owner_kit INTEGER NOT NULL, year INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y "
    "INTEGER NOT NULL, unit INTEGER NOT NULL, cx INTEGER NOT NULL, cy INTEGER NOT NULL, radius INTEGER NOT NULL, "
    "axis INTEGER NOT NULL, walled INTEGER NOT NULL, decay INTEGER NOT NULL, ruin INTEGER NOT NULL, stone INTEGER "
    "NOT NULL, clear_inner INTEGER NOT NULL, clear_outer INTEGER NOT NULL, layout_seed INTEGER NOT NULL, veil INTEGER "
    "NOT NULL, veil_welcome INTEGER NOT NULL, form INTEGER NOT NULL, sliver INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_PLAN_PART =
    "CREATE TABLE plan_part (plan INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, use INTEGER NOT "
    "NULL, race INTEGER NOT NULL, width INTEGER NOT NULL, ref INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY "
    "(plan, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view PLAN_KIT_TABLE = "plan_kit";
inline constexpr std::string_view SITE_PLAN_TABLE = "site_plan";
inline constexpr std::string_view PLAN_PART_TABLE = "plan_part";

// DDL of the tables of P6-08a 13.1 (schema version 33), executed after
// plan_part in this order: land_mood (stage moods), creature_kind,
// creature_rule and creature_place (stage creatures).
inline constexpr std::string_view DDL_LAND_MOOD =
    "CREATE TABLE land_mood (id INTEGER PRIMARY KEY, mood INTEGER NOT NULL, source INTEGER NOT NULL, parent INTEGER "
    "NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, core INTEGER "
    "NOT NULL, ground INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, event INTEGER NOT NULL, cause "
    "INTEGER NOT NULL, strength INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_CREATURE_KIND =
    "CREATE TABLE creature_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT "
    "NOT NULL, noun TEXT NOT NULL, nature INTEGER NOT NULL, temper INTEGER NOT NULL, might INTEGER NOT NULL, "
    "group_min INTEGER NOT NULL, group_max INTEGER NOT NULL, world_max INTEGER NOT NULL, quest INTEGER NOT NULL) "
    "STRICT";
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
inline constexpr std::string_view LAND_MOOD_TABLE = "land_mood";
inline constexpr std::string_view CREATURE_KIND_TABLE = "creature_kind";
inline constexpr std::string_view CREATURE_RULE_TABLE = "creature_rule";
inline constexpr std::string_view CREATURE_PLACE_TABLE = "creature_place";

// DDL of the tables of P6-08d 11.1 (schema version 34), executed after
// creature_place in this order, all written by the stage sky.
inline constexpr std::string_view DDL_SKY_DAY =
    "CREATE TABLE sky_day (day INTEGER PRIMARY KEY, tide INTEGER NOT NULL, tide_day INTEGER NOT NULL, season INTEGER "
    "NOT NULL, sun INTEGER NOT NULL, sun_dec INTEGER NOT NULL, noon_alt INTEGER NOT NULL, day_minutes INTEGER NOT "
    "NULL, warmth INTEGER NOT NULL, midnight_ra INTEGER NOT NULL, moon_age INTEGER NOT NULL, moon_lit INTEGER NOT "
    "NULL) STRICT";
inline constexpr std::string_view DDL_SKY_TIDE =
    "CREATE TABLE sky_tide (tide INTEGER PRIMARY KEY, god INTEGER NOT NULL, first_day INTEGER NOT NULL, camp INTEGER "
    "NOT NULL, kind INTEGER NOT NULL) STRICT";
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
inline constexpr std::string_view SKY_DAY_TABLE = "sky_day";
inline constexpr std::string_view SKY_TIDE_TABLE = "sky_tide";
inline constexpr std::string_view SKY_CONSTELLATION_TABLE = "sky_constellation";
inline constexpr std::string_view SKY_STAR_TABLE = "sky_star";
inline constexpr std::string_view SKY_LINE_TABLE = "sky_line";
// Schema 35 (P6-09 17.1): the nine structure tables, created last.
inline constexpr std::string_view DDL_STRUCTURE_KIT =
    "CREATE TABLE structure_kit (type INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, family INTEGER NOT N"
    "ULL, top INTEGER NOT NULL, up_min INTEGER NOT NULL, up_max INTEGER NOT NULL, core INTEGER NOT NULL, "
    "cellar INTEGER NOT NULL, yard INTEGER NOT NULL, count_min INTEGER NOT NULL, count_max INTEGER NOT NU"
    "LL, span_min INTEGER NOT NULL, span_max INTEGER NOT NULL, sub_min INTEGER NOT NULL, sub_max INTEGER "
    "NOT NULL, gap_min INTEGER NOT NULL, gap_max INTEGER NOT NULL, room_min INTEGER NOT NULL, room_max IN"
    "TEGER NOT NULL, main_min INTEGER NOT NULL, main_max INTEGER NOT NULL, vault INTEGER NOT NULL, branch"
    " INTEGER NOT NULL, extent INTEGER NOT NULL, loops_max INTEGER NOT NULL, loop_permille INTEGER NOT NU"
    "LL, shape INTEGER NOT NULL, descent INTEGER NOT NULL, inhabitant_last INTEGER NOT NULL, hidden INTEG"
    "ER NOT NULL, sealed_door INTEGER NOT NULL, burrows INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_STYLE =
    "CREATE TABLE structure_style (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, scale INTEGER NOT "
    "NULL, built INTEGER NOT NULL, descent INTEGER NOT NULL, storeys_add INTEGER NOT NULL, storey_dm INTE"
    "GER NOT NULL, hall_m INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_DIGGER =
    "CREATE TABLE structure_digger (class INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (class, ref"
    ")) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE =
    "CREATE TABLE structure (id INTEGER PRIMARY KEY, type INTEGER NOT NULL, family INTEGER NOT NULL, owne"
    "r_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, parent INTEGER NOT NULL, parent_room INTEGER NOT"
    " NULL, plan INTEGER NOT NULL, part INTEGER NOT NULL, race INTEGER NOT NULL, anchor_x INTEGER NOT NUL"
    "L, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, eu INTEGER NOT NULL, ev INTEGER NOT NULL, facin"
    "g INTEGER NOT NULL, entry INTEGER NOT NULL, hidden INTEGER NOT NULL, road INTEGER NOT NULL, state IN"
    "TEGER NOT NULL, decay INTEGER NOT NULL, storeys_lost INTEGER NOT NULL, shape INTEGER NOT NULL, desce"
    "nt INTEGER NOT NULL, storey_dm INTEGER NOT NULL, scale INTEGER NOT NULL, stone INTEGER NOT NULL, vei"
    "l INTEGER NOT NULL, veil_welcome INTEGER NOT NULL, great INTEGER NOT NULL, catacomb INTEGER NOT NULL"
    ", layout_seed INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_SITE =
    "CREATE TABLE structure_site (site INTEGER PRIMARY KEY, structure INTEGER NOT NULL, role INTEGER NOT "
    "NULL, plan INTEGER NOT NULL, part INTEGER NOT NULL) STRICT";
inline constexpr std::string_view DDL_STRUCTURE_LEVEL =
    "CREATE TABLE structure_level (structure INTEGER NOT NULL, level INTEGER NOT NULL, kind INTEGER NOT N"
    "ULL, ordinal INTEGER NOT NULL, floor_dm INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (struc"
    "ture, level)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE_ROOM =
    "CREATE TABLE structure_room (structure INTEGER NOT NULL, seq INTEGER NOT NULL, level INTEGER NOT NUL"
    "L, role INTEGER NOT NULL, state INTEGER NOT NULL, u0 INTEGER NOT NULL, v0 INTEGER NOT NULL, u1 INTEG"
    "ER NOT NULL, v1 INTEGER NOT NULL, site INTEGER NOT NULL, part INTEGER NOT NULL, lots INTEGER NOT NUL"
    "L, outline BLOB NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE_LINK =
    "CREATE TABLE structure_link (structure INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL"
    ", state INTEGER NOT NULL, level INTEGER NOT NULL, to_level INTEGER NOT NULL, a INTEGER NOT NULL, b I"
    "NTEGER NOT NULL, to_structure INTEGER NOT NULL, to_room INTEGER NOT NULL, width INTEGER NOT NULL, pa"
    "rt INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_STRUCTURE_ITEM =
    "CREATE TABLE structure_item (structure INTEGER NOT NULL, seq INTEGER NOT NULL, room INTEGER NOT NULL"
    ", kind INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view STRUCTURE_KIT_TABLE = "structure_kit";
inline constexpr std::string_view STRUCTURE_STYLE_TABLE = "structure_style";
inline constexpr std::string_view STRUCTURE_DIGGER_TABLE = "structure_digger";
inline constexpr std::string_view STRUCTURE_TABLE = "structure";
inline constexpr std::string_view STRUCTURE_SITE_TABLE = "structure_site";
inline constexpr std::string_view STRUCTURE_LEVEL_TABLE = "structure_level";
inline constexpr std::string_view STRUCTURE_ROOM_TABLE = "structure_room";
inline constexpr std::string_view STRUCTURE_LINK_TABLE = "structure_link";
inline constexpr std::string_view STRUCTURE_ITEM_TABLE = "structure_item";
// Schema 37 (P6-09b 14.1): the eight tables of the stage matter, created last.
inline constexpr std::string_view DDL_MATTER_KIND =
    "CREATE TABLE matter_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, label TEXT NOT NULL, base INTEGER "
    "NOT NULL, enabled INTEGER NOT NULL, floor_only INTEGER NOT NULL, forms TEXT NOT NULL) STRICT";
inline constexpr std::string_view DDL_MATTER =
    "CREATE TABLE matter (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, state INTEGER NOT NULL, floor INTEGER NOT "
    "NULL, score INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject INTEGER NOT NULL, title TEXT NOT NULL, "
    "year INTEGER NOT NULL, event INTEGER NOT NULL, origin_event INTEGER NOT NULL, chronicle INTEGER NOT NULL) "
    "STRICT";
inline constexpr std::string_view DDL_MATTER_PLACE =
    "CREATE TABLE matter_place (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, form INTEGER "
    "NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y "
    "INTEGER NOT NULL, structure INTEGER NOT NULL, ref_type INTEGER NOT NULL, ref_id INTEGER NOT NULL, PRIMARY KEY "
    "(matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_ACTOR =
    "CREATE TABLE matter_actor (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, type INTEGER "
    "NOT NULL, ref INTEGER NOT NULL, event INTEGER NOT NULL, side INTEGER NOT NULL, stance INTEGER NOT NULL, "
    "toward_type INTEGER NOT NULL, toward INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, "
    "want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_EVENT =
    "CREATE TABLE matter_event (matter INTEGER NOT NULL, event INTEGER NOT NULL, role INTEGER NOT NULL, PRIMARY KEY "
    "(matter, event)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_KEY =
    "CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT "
    "NULL, class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, reason INTEGER NOT NULL, "
    "reason_type INTEGER NOT NULL, reason_ref INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_DUNGEON =
    "CREATE TABLE matter_dungeon (structure INTEGER PRIMARY KEY, matter INTEGER NOT NULL, tie INTEGER NOT NULL) "
    "STRICT";
inline constexpr std::string_view DDL_MATTER_HOOK =
    "CREATE TABLE matter_hook (matter INTEGER NOT NULL, hook INTEGER NOT NULL, tie INTEGER NOT NULL, PRIMARY KEY "
    "(matter, hook)) STRICT, WITHOUT ROWID";
// Schema 38 (P6-09e 15.1): four more tables of the stage matter, created last.
inline constexpr std::string_view DDL_MATTER_SIDE =
    "CREATE TABLE matter_side (matter INTEGER NOT NULL, seq INTEGER NOT NULL, rule INTEGER NOT NULL, lead INTEGER NOT "
    "NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, "
    "voice INTEGER NOT NULL, open_type INTEGER NOT NULL, open_ref INTEGER NOT NULL, service INTEGER NOT NULL, "
    "service_type INTEGER NOT NULL, service_ref INTEGER NOT NULL, service_hook INTEGER NOT NULL, place INTEGER NOT "
    "NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_ENDING =
    "CREATE TABLE matter_ending (matter INTEGER NOT NULL, seq INTEGER NOT NULL, outcome INTEGER NOT NULL, "
    "object_type INTEGER NOT NULL, object INTEGER NOT NULL, gainer_type INTEGER NOT NULL, gainer INTEGER NOT NULL, "
    "loser_type INTEGER NOT NULL, loser INTEGER NOT NULL, seal INTEGER NOT NULL, side INTEGER NOT NULL, PRIMARY KEY "
    "(matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_LINK =
    "CREATE TABLE matter_link (a INTEGER NOT NULL, b INTEGER NOT NULL, tie INTEGER NOT NULL, type INTEGER NOT NULL, "
    "ref INTEGER NOT NULL, PRIMARY KEY (a, b, tie, type, ref)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view DDL_MATTER_RUMOUR =
    "CREATE TABLE matter_rumour (matter INTEGER NOT NULL, seq INTEGER NOT NULL, side INTEGER NOT NULL, source "
    "INTEGER NOT NULL, settlement INTEGER NOT NULL, point_type INTEGER NOT NULL, point_ref INTEGER NOT NULL, place "
    "INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID";
inline constexpr std::string_view MATTER_KIND_TABLE = "matter_kind";
inline constexpr std::string_view MATTER_TABLE = "matter";
inline constexpr std::string_view MATTER_PLACE_TABLE = "matter_place";
inline constexpr std::string_view MATTER_ACTOR_TABLE = "matter_actor";
inline constexpr std::string_view MATTER_EVENT_TABLE = "matter_event";
inline constexpr std::string_view MATTER_KEY_TABLE = "matter_key";
inline constexpr std::string_view MATTER_DUNGEON_TABLE = "matter_dungeon";
inline constexpr std::string_view MATTER_HOOK_TABLE = "matter_hook";
inline constexpr std::string_view MATTER_SIDE_TABLE = "matter_side";
inline constexpr std::string_view MATTER_ENDING_TABLE = "matter_ending";
inline constexpr std::string_view MATTER_LINK_TABLE = "matter_link";
inline constexpr std::string_view MATTER_RUMOUR_TABLE = "matter_rumour";

// The DDL statements in execution order (P0-02 5.4, section 6 step 2;
// schema 7: meta, layer, pass, biome, climate, region, region_border,
// region_biome, race, race_biome, culture, god, age, then the thirteen
// history tables of P3-04 9.1; schema 8: then region_name; schema 9: then
// beast, monster_kind, beast_population, monster, site; schema 10: then
// race_relation, settlement_race; schema 12: then figure, book; schema 14:
// then faction; schema 15: then artifact_kind, artifact, artifact_holding;
// schema 18: then guild_kind; schema 22: then road; schema 23: then
// derived_site, site_layout, dungeon, event_site; schema 24: then land_mark;
// schema 25: then dungeon_prize; schema 26: then spellbook; schema 28: then
// quest_template, quest_template_param, chronicle, quest_hook, quest_hook_param;
// schema 29: then rock_district; schema 30: then plan_kit, site_plan, plan_part; schema 33: then land_mood, creature_kind, creature_rule, creature_place; schema 34: then sky_day, sky_tide, sky_constellation, sky_star, sky_line).
inline constexpr std::array<std::string_view, 88> DDL_STATEMENTS = {
    DDL_META,           DDL_LAYER,           DDL_PASS,
    DDL_BIOME,          DDL_CLIMATE,         DDL_REGION,
    DDL_REGION_BORDER,  DDL_REGION_BIOME,    DDL_RACE,
    DDL_RACE_BIOME,     DDL_CULTURE,         DDL_GOD,
    DDL_AGE,            DDL_EVENT_KIND,      DDL_EVENT_KIND_ROLE,
    DDL_EVENT_KIND_VALUE, DDL_PHASE,         DDL_EVENT,
    DDL_EVENT_PARTICIPANT, DDL_EVENT_CAUSE,  DDL_EVENT_VALUE,
    DDL_CIVILIZATION,   DDL_SETTLEMENT,      DDL_SETTLEMENT_CENSUS,
    DDL_REGION_CONTROL, DDL_RELATION,        DDL_REGION_NAME,
    DDL_BEAST,          DDL_MONSTER_KIND,    DDL_BEAST_POPULATION,
    DDL_MONSTER,        DDL_SITE,            DDL_RACE_RELATION,
    DDL_SETTLEMENT_RACE, DDL_FIGURE,         DDL_BOOK,
    DDL_FACTION,        DDL_ARTIFACT_KIND,   DDL_ARTIFACT,
    DDL_ARTIFACT_HOLDING, DDL_GUILD_KIND, DDL_ROAD,
    DDL_DERIVED_SITE,   DDL_SITE_LAYOUT,     DDL_DUNGEON,
    DDL_EVENT_SITE,     DDL_LAND_MARK,       DDL_DUNGEON_PRIZE,
    DDL_SPELLBOOK,      DDL_QUEST_TEMPLATE,  DDL_QUEST_TEMPLATE_PARAM,
    DDL_CHRONICLE,      DDL_QUEST_HOOK,      DDL_QUEST_HOOK_PARAM,
    DDL_ROCK_DISTRICT,  DDL_PLAN_KIT,        DDL_SITE_PLAN,
    DDL_PLAN_PART,      DDL_LAND_MOOD,       DDL_CREATURE_KIND,
    DDL_CREATURE_RULE,  DDL_CREATURE_PLACE,  DDL_SKY_DAY,
    DDL_SKY_TIDE,       DDL_SKY_CONSTELLATION, DDL_SKY_STAR,
    DDL_SKY_LINE,       DDL_STRUCTURE_KIT, DDL_STRUCTURE_STYLE,
    DDL_STRUCTURE_DIGGER, DDL_STRUCTURE, DDL_STRUCTURE_SITE,
    DDL_STRUCTURE_LEVEL, DDL_STRUCTURE_ROOM, DDL_STRUCTURE_LINK, DDL_STRUCTURE_ITEM,  // schema 35: the structure tables (P6-09)
    DDL_MATTER_KIND,    DDL_MATTER,          DDL_MATTER_PLACE,
    DDL_MATTER_ACTOR,   DDL_MATTER_EVENT,    DDL_MATTER_KEY,
    DDL_MATTER_DUNGEON, DDL_MATTER_HOOK,     // schema 37: the matter tables (P6-09b)
    DDL_MATTER_SIDE,    DDL_MATTER_ENDING,   DDL_MATTER_LINK,
    DDL_MATTER_RUMOUR};  // schema 38: sides, endings, links, rumours (P6-09e)


// --- meta keys (P0-02 5.5) --------------------------------------------------

inline constexpr std::string_view META_CONTENT_HASH = "content_hash";        // 64 lowercase hex digits
inline constexpr std::string_view META_FORMAT = "format";                    // literal WORLD_FORMAT
inline constexpr std::string_view META_GENERATOR_VERSION = "generator_version";  // MAJOR.MINOR.PATCH
inline constexpr std::string_view META_HISTORY_END_YEAR = "history_end_year";  // = param.history_span (P3-04 9.4)
inline constexpr std::string_view META_PARAM_CIVS_PER_RACE = "param.civs_per_race";      // auto, 1 ... 4
inline constexpr std::string_view META_PARAM_DIVINE_ACTIVITY = "param.divine_activity";  // distant, normal, meddling
inline constexpr std::string_view META_PARAM_DIVINE_SCRIPT = "param.divine_script";      // empty or 64 lower-case hex
inline constexpr std::string_view META_PARAM_EVENT_INTENSITY = "param.event_intensity";  // calm, normal, turbulent
inline constexpr std::string_view META_PARAM_HISTORY_DETAIL = "param.history_detail";    // sparse, normal, dense
inline constexpr std::string_view META_PARAM_HISTORY_SPAN = "param.history_span";        // 2000 ... 12000
inline constexpr std::string_view META_PARAM_MAP_SIZE = "param.map_size";    // 512, 1024 or 2048
inline constexpr std::string_view META_PARAM_MONSTER_PRESSURE = "param.monster_pressure";  // low, normal, high
inline constexpr std::string_view META_PARAM_RACES = "param.races";          // race ids joined by ','
inline constexpr std::string_view META_SCHEMA_VERSION = "schema_version";    // decimal, = user_version
inline constexpr std::string_view META_SEED = "seed";                        // unsigned decimal
inline constexpr std::string_view META_SEED_PHRASE = "seed_phrase";          // scrubbed phrase or empty
inline constexpr std::string_view META_STAGES = "stages";                    // comma-separated stage names

// Prefix of every parameter key (P0-02 5.5, "Rules for parameters").
inline constexpr std::string_view META_PARAM_PREFIX = "param.";

// Value of meta.format (P0-02 5.5).
inline constexpr std::string_view WORLD_FORMAT = "the-unmapped-world";

// The map sizes allowed for param.map_size (P0-02 5.5, P0-03 6).
inline constexpr std::array<std::int64_t, 3> ALLOWED_MAP_SIZES = {512, 1024, 2048};

// Every key required at SCHEMA_VERSION, in ascending byte order, which is
// the order the writer inserts them (P0-02 5.5, section 6 step 4).
inline constexpr std::array<std::string_view, 17> REQUIRED_META_KEYS = {
    META_CONTENT_HASH,
    META_FORMAT,
    META_GENERATOR_VERSION,
    META_HISTORY_END_YEAR,
    META_PARAM_CIVS_PER_RACE,
    META_PARAM_DIVINE_ACTIVITY,
    META_PARAM_DIVINE_SCRIPT,
    META_PARAM_EVENT_INTENSITY,
    META_PARAM_HISTORY_DETAIL,
    META_PARAM_HISTORY_SPAN,
    META_PARAM_MAP_SIZE,
    META_PARAM_MONSTER_PRESSURE,
    META_PARAM_RACES,
    META_SCHEMA_VERSION,
    META_SEED,
    META_SEED_PHRASE,
    META_STAGES,
};

// The eight history settings keys of P3-03 4.2, in ascending byte order
// (also the order of history::history_meta_entries).
inline constexpr std::array<std::string_view, 8> HISTORY_META_KEYS = {
    META_PARAM_CIVS_PER_RACE, META_PARAM_DIVINE_ACTIVITY, META_PARAM_DIVINE_SCRIPT,   META_PARAM_EVENT_INTENSITY,
    META_PARAM_HISTORY_DETAIL, META_PARAM_HISTORY_SPAN,  META_PARAM_MONSTER_PRESSURE, META_PARAM_RACES,
};

// True if key is one of HISTORY_META_KEYS.
[[nodiscard]] bool is_history_meta_key(std::string_view key) noexcept;

// True if value is the canonical text of history key `key` (P3-03 4.2):
//   param.civs_per_race     "auto", "1", "2", "3" or "4"
//   param.divine_activity   "distant", "normal" or "meddling"
//   param.divine_script     empty, or 64 lower-case hex digits (the P5 form)
//   param.event_intensity   "calm", "normal" or "turbulent"
//   param.history_detail    "sparse", "normal" or "dense"
//   param.history_span      canonical decimal 2000 ... 12000
//   param.monster_pressure  "low", "normal" or "high"
//   param.races             one or more ids of the P0-03 definition id
//                           grammar joined by ',', none twice
// False for any other key.
[[nodiscard]] bool is_canonical_history_meta_value(std::string_view key, std::string_view value);

// True if key matches [a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)* (P0-02 5.5). No
// length limit is specified for meta keys.
[[nodiscard]] bool is_valid_meta_key(std::string_view key) noexcept;

// True if name is a valid stage name: the stream-name grammar without dots,
// [a-z][a-z0-9_]*, 1 to 64 bytes (P0-02 5.5, key "stages"; P0-01 7.3).
[[nodiscard]] bool is_valid_stage_name(std::string_view name) noexcept;

// True if name is a valid layer name: the stream-name grammar of P0-01 7.3,
// 1 to 64 bytes (P0-02 5.6).
[[nodiscard]] bool is_valid_layer_name(std::string_view name) noexcept;

// --- Canonical forms of meta values (P0-02 5.5) -----------------------------

// Canonical decimal text of an integer: "0", or [1-9][0-9]* with a leading
// "-" for negative values (P0-02 5.5: seed, schema_version, integer param.*).
[[nodiscard]] std::string format_u64(std::uint64_t value);
[[nodiscard]] std::string format_i64(std::int64_t value);

// Parses canonical unsigned decimal text ("0" or [1-9][0-9]*, at most
// 2^64 - 1); std::nullopt for anything else (sign, leading zero, empty,
// overflow, any other character) (P0-02 5.5, key "seed").
[[nodiscard]] std::optional<std::uint64_t> parse_canonical_u64(std::string_view text) noexcept;

// True if text is a canonical generator version: MAJOR.MINOR.PATCH, each
// "0" or [1-9][0-9]* (P0-02 5.5).
[[nodiscard]] bool is_canonical_version(std::string_view text) noexcept;

}  // namespace worldgen::db
