#pragma once

// World database writer (spec P0-02 sections 4.2, 5, 6).
//
// Typical use (P0-04 section 5.1):
//
//     worldgen::db::WorldWriter writer;              // steps 1-2
//     writer.set_seed(seed);                         // or set_seed_phrase(scrubbed)
//     writer.set_content_hash(content_hash);
//     writer.set_param_integer("map_size", 1024);
//     {
//         auto stage = writer.begin_stage("test_pattern");   // step 3: BEGIN
//         stage.write_layer(1, "test.ramp", ramp);
//         stage.write_layer(2, "test.hash", hash);
//         stage.commit();                                     // COMMIT
//     }
//     worldgen::db::Status status =
//         writer.finalize(out_utf8, worldgen::db::Overwrite::refuse);  // steps 4-9
//
// Contract violations (an invalid layer, a layer id out of order, a missing
// required value, SQLite rejecting a statement the writer built, an
// integrity_check or header verification failure) raise FatalError
// (P0-01 4.1). Problems with the output location, which are the user's and
// not a bug, are returned by finalize() as error values. Either way, nothing
// but the finished output file is left behind (P0-02 section 3).

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/core/sha256.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::db {

namespace testing {
struct WriterAccess;  // test hooks, worldgen/db/testing.hpp
}

namespace detail {
struct WriterState;  // the working database and pending meta values
}

// Whether finalize() may replace an existing output file (P0-02 6 step 9,
// P0-04 4.4 --force).
enum class Overwrite : std::uint8_t {
    refuse,   // an existing <out> is an output_exists error
    replace,  // an existing <out> is replaced by the final rename
};

// One row of table `pass` (P1-01 9.1): a natural pass site. path is the
// crossing polyline as u32 little-endian cell indices, 4 bytes per cell.
struct PassRow {
    std::int64_t id = 0;
    std::int64_t range_id = 0;
    std::int64_t kind = 0;    // 1 lowered pass, 0 natural gap
    std::int64_t capped = 0;  // 0 or 1
    std::int64_t col_x = 0;
    std::int64_t col_y = 0;
    std::int64_t saddle_dm = 0;
    std::int64_t col_dm = 0;
    std::vector<std::uint8_t> path;

    friend bool operator==(const PassRow&, const PassRow&) = default;  // P6-02: HistoryInputs::passes
};

// One row of table `biome` (P1-04 3, B6; schema 3): a loaded biome
// definition. id is the biome code, key the definition id, colour 0xRRGGBB,
// water 0 or 1.
struct BiomeRow {
    std::int64_t id = 0;
    std::string key;
    std::string name;
    std::int64_t colour = 0;
    std::int64_t water = 0;

    friend bool operator==(const BiomeRow&, const BiomeRow&) = default;
};

// The one row of table `climate` (P1-03 3, C7; schema 4): id 1, the D8
// code (0 E to 7 NE) the prevailing wind blows toward and the world's
// temperature offset in tenths of a degree (C2b, -50..50).
struct ClimateRow {
    std::int64_t id = 1;
    std::int64_t wind_toward = 0;
    std::int64_t temp_offset_dc = 0;
};

// One row of table `region` (P1-06 3.2; schema 5), columns in declared
// order.
struct RegionRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t biome = 0;
    std::int64_t x_min = 0;
    std::int64_t y_min = 0;
    std::int64_t x_max = 0;
    std::int64_t y_max = 0;
    std::int64_t seed_x = 0;
    std::int64_t seed_y = 0;
    std::int64_t landmass = 0;
    std::int64_t cells = 0;
    std::int64_t lake_cells = 0;
    std::int64_t river_cells = 0;
    std::int64_t river_class_max = 0;
    std::int64_t coast_cells = 0;
    std::int64_t walk_cells = 0;
    std::int64_t walk_area = 0;
    std::int64_t elev_mean_dm = 0;
    std::int64_t elev_max_dm = 0;
    std::int64_t fertility_mean = 0;
    std::int64_t forage_mean = 0;
    std::int64_t timber_mean = 0;
    std::int64_t ore_mean = 0;
    std::int64_t fresh_water_mean = 0;
    std::int64_t habitability_mean = 0;
    std::int64_t habitability_p90 = 0;
    std::int64_t ore_rich_cells = 0;
    std::int64_t ore_reach_cells = 0;

    friend bool operator==(const RegionRow&, const RegionRow&) = default;
};

// One row of table `region_border` (P1-06 3.3; schema 5): a pair of
// bordering regions a < b.
struct RegionBorderRow {
    std::int64_t a = 0;
    std::int64_t b = 0;
    std::int64_t length_m = 0;
    std::int64_t low_dm = 0;
    std::int64_t low_x = 0;
    std::int64_t low_y = 0;
    std::int64_t walk_pairs = 0;
    std::int64_t river_pairs = 0;
    std::int64_t river_class_max = 0;
    std::int64_t pass_id = 0;
    std::int64_t passes = 0;

    friend bool operator==(const RegionBorderRow&, const RegionBorderRow&) = default;
};

// One row of table `region_biome` (P1-06 3.3; schema 5): the cells of one
// biome code in one region.
struct RegionBiomeRow {
    std::int64_t region = 0;
    std::int64_t biome = 0;
    std::int64_t cells = 0;

    friend bool operator==(const RegionBiomeRow&, const RegionBiomeRow&) = default;
};

// One row of table `race` (P3-03 5.2; schema 6), columns in declared
// order. camp 0 good, 1 neutral, 2 evil; present 0 or 1; awakening_year set
// exactly when present is 1 (NULL otherwise).
struct RaceRow {
    std::int64_t id = 0;
    std::string key;
    std::string name;
    std::string plural;
    std::string adjective;
    std::int64_t camp = 0;
    std::int64_t lifespan_years = 0;
    std::int64_t generation_years = 0;
    std::int64_t culture = 0;
    std::int64_t present = 0;
    std::optional<std::int64_t> awakening_year;
    std::int64_t creator_god = 0;

    friend bool operator==(const RaceRow&, const RaceRow&) = default;
};

// One row of table `race_biome` (P3-03 5.2; schema 6): a listed biome
// preference of a race (biome = the biome code).
struct RaceBiomeRow {
    std::int64_t race = 0;
    std::int64_t biome = 0;
    std::int64_t weight = 0;

    friend bool operator==(const RaceBiomeRow&, const RaceBiomeRow&) = default;
};

// One row of table `culture` (P3-03 5.2; schema 6).
struct CultureRow {
    std::int64_t id = 0;
    std::string key;
    std::string name;
    std::int64_t race = 0;

    friend bool operator==(const CultureRow&, const CultureRow&) = default;
};

// One row of table `god` (P3-03 5.2; schema 6): a creator god, id = its
// race's id.
struct GodRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t camp = 0;
    // Schema 14 (P5-08 9): 1 creation, 2 war, 3 death, 4 harvest, 5 craft,
    // 6 wild, 7 oaths, 8 lore, 9 ruin; the title; the race it made (0 for
    // the rest of the pantheon).
    std::int64_t domain = 1;
    std::string title;
    std::int64_t race = 0;

    friend bool operator==(const GodRow&, const GodRow&) = default;
};

// One row of table `age` (P3-03 5.2; schema 6), columns in declared order.
struct AgeRow {
    std::int64_t id = 0;
    std::int64_t race = 0;
    std::int64_t start_year = 0;
    std::int64_t end_year = 0;
    std::string name;

    friend bool operator==(const AgeRow&, const AgeRow&) = default;
};

// --- The history tables (P3-04 9; schema 7) ----------------------------------
// One struct per table, columns in declared order; std::optional for the
// nullable columns (NULL exactly while the year has not happened).

// One row of table `event_kind` (P3-04 8.2, 9.2).
struct EventKindRow {
    std::int64_t id = 0;
    std::string key;
    std::int64_t caused = 0;          // 0 or 1
    std::int64_t region_use = 0;      // 0 never, 1 always, 2 optional
    std::int64_t settlement_use = 0;  // 0, 1 or 2
    std::int64_t salience = 0;        // 0 ... 100
    std::string template_text;        // column `template`

    friend bool operator==(const EventKindRow&, const EventKindRow&) = default;
};

// One row of table `event_kind_role` (P3-04 8.2, 9.2); max_count 0 =
// unbounded.
struct EventKindRoleRow {
    std::int64_t kind = 0;
    std::int64_t seq = 0;
    std::string role;
    std::int64_t entity_type = 0;
    std::int64_t min_count = 0;
    std::int64_t max_count = 0;

    friend bool operator==(const EventKindRoleRow&, const EventKindRoleRow&) = default;
};

// One row of table `event_kind_value` (P3-04 8.2, 9.2).
struct EventKindValueRow {
    std::int64_t kind = 0;
    std::int64_t seq = 0;
    std::string key;

    friend bool operator==(const EventKindValueRow&, const EventKindValueRow&) = default;
};

// One row of table `phase` (P3-04 5.7): end_year inclusive.
struct PhaseRow {
    std::int64_t id = 0;
    std::int64_t age = 0;
    std::int64_t kind = 0;  // 1 opening, 2 quiet, 3 flare-up, 4 final
    std::int64_t start_year = 0;
    std::int64_t end_year = 0;
    std::int64_t trigger_event = 0;

    friend bool operator==(const PhaseRow&, const PhaseRow&) = default;
};

// One row of table `event` (P3-04 6.6, 9.2).
struct EventRow {
    std::int64_t id = 0;
    std::int64_t year = 0;
    std::int64_t end_year = 0;
    std::int64_t kind = 0;
    std::int64_t phase = 0;
    std::int64_t region = 0;
    std::int64_t settlement = 0;
    std::int64_t salience = 0;

    friend bool operator==(const EventRow&, const EventRow&) = default;
};

// One row of table `event_participant` (P3-04 9.2): role is the role's seq
// in event_kind_role, entity_type its code.
struct EventParticipantRow {
    std::int64_t event = 0;
    std::int64_t seq = 0;
    std::int64_t role = 0;
    std::int64_t entity_type = 0;
    std::int64_t entity_id = 0;

    friend bool operator==(const EventParticipantRow&, const EventParticipantRow&) = default;
};

// One row of table `event_cause` (P3-04 9.2): cause < event.
struct EventCauseRow {
    std::int64_t event = 0;
    std::int64_t cause = 0;

    friend bool operator==(const EventCauseRow&, const EventCauseRow&) = default;
};

// One row of table `event_value` (P3-04 9.2): seq is the value key's seq in
// event_kind_value.
struct EventValueRow {
    std::int64_t event = 0;
    std::int64_t seq = 0;
    std::int64_t value = 0;

    friend bool operator==(const EventValueRow&, const EventValueRow&) = default;
};

// One row of table `civilization` (P3-04 9.2), the end state.
struct CivilizationRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t race = 0;
    std::int64_t culture = 0;
    std::int64_t home_region = 0;
    std::int64_t capital = 0;  // settlement id or 0
    std::int64_t founded_year = 0;
    std::int64_t founding_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0;

    friend bool operator==(const CivilizationRow&, const CivilizationRow&) = default;
};

// One row of table `settlement` (P3-04 9.2), the end state.
struct SettlementRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t region = 0;
    std::int64_t founder_civ = 0;
    std::int64_t founded_year = 0;
    std::int64_t founding_event = 0;
    std::int64_t owner_civ = 0;
    std::int64_t kind = 0;    // 1 hamlet ... 5 fortress
    std::int64_t status = 0;  // 1 thriving, 2 declining, 3 ruined, 4 faded
    std::int64_t population = 0;
    std::optional<std::int64_t> ruined_year;
    std::int64_t ruin_event = 0;
    std::int64_t ending = 0;  // schema 9 (P5-02 8.3): 0 standing, 1 sacked ... 5 left

    friend bool operator==(const SettlementRow&, const SettlementRow&) = default;
};

// One row of table `settlement_census` (P3-04 6.7).
struct SettlementCensusRow {
    std::int64_t settlement = 0;
    std::int64_t year = 0;
    std::int64_t owner_civ = 0;
    std::int64_t kind = 0;
    std::int64_t status = 0;
    std::int64_t population = 0;

    friend bool operator==(const SettlementCensusRow&, const SettlementCensusRow&) = default;
};

// One row of table `region_control` (P3-04 6.7): to_year NULL while open.
struct RegionControlRow {
    std::int64_t region = 0;
    std::int64_t from_year = 0;
    std::optional<std::int64_t> to_year;
    std::int64_t civ = 0;
    std::int64_t event = 0;

    friend bool operator==(const RegionControlRow&, const RegionControlRow&) = default;
};

// One row of table `region_name` (P3-04 r21 23.4, P5-12 7.2, schema 8).
struct RegionNameRow {
    std::int64_t region = 0;
    std::int64_t from_year = 0;
    std::string name;
    std::int64_t culture = 0;
    std::int64_t event = 0;

    friend bool operator==(const RegionNameRow&, const RegionNameRow&) = default;
};

// Rows of the tables of P5-02 11.2 (schema 9).
struct BeastRow {
    std::int64_t id = 0;
    std::string key;
    std::string name;
    std::string plural;
    std::int64_t menace = 0;
    std::int64_t food = 0;
    std::string bold_phrases;  // schema 10 (P5-03 16.1): the phrases joined with '|'

    friend bool operator==(const BeastRow&, const BeastRow&) = default;
};

struct MonsterKindRow {
    std::int64_t id = 0;
    std::string key;
    std::string name;
    std::string noun;
    std::int64_t grouped = 0;  // 0 or 1
    std::int64_t wake = 0;     // 1 wild, 2 dead
    std::int64_t might = 0;
    std::string raid_phrases;  // schema 10 (P5-03 16.1): the phrases joined with '|'

    friend bool operator==(const MonsterKindRow&, const MonsterKindRow&) = default;
};

struct BeastPopulationRow {
    std::int64_t region = 0;
    std::int64_t beast = 0;
    std::int64_t year = 0;
    std::int64_t count = 0;

    friend bool operator==(const BeastPopulationRow&, const BeastPopulationRow&) = default;
};

struct MonsterRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t kind = 0;
    std::int64_t lair_site = 0;
    std::int64_t born = 0;
    std::int64_t born_event = 0;
    std::optional<std::int64_t> died;
    std::int64_t death_event = 0;
    std::int64_t slain_by = 0;
    std::int64_t status = 0;  // 1 awake, 2 asleep, 3 slain, 4 died
    std::int64_t hoard = 0;

    friend bool operator==(const MonsterRow&, const MonsterRow&) = default;
};

struct SiteRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t kind = 0;  // 1 lair, 2 outpost
    std::int64_t region = 0;
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t settlement = 0;
    std::int64_t founder_civ = 0;
    std::int64_t monster = 0;
    std::int64_t origin_year = 0;
    std::int64_t origin_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0;
    std::int64_t ending = 0;  // 0 open, 1 to 6 (P5-02 11.2)

    friend bool operator==(const SiteRow&, const SiteRow&) = default;
};

// Rows of the tables of P5-03 16.2 (schema 10).
struct RaceRelationRow {
    std::int64_t race_a = 0;
    std::int64_t race_b = 0;
    std::int64_t year = 0;
    std::int64_t disposition = 0;
    std::int64_t band = 0;  // 0 hatred, 1 wariness, 2 friendship

    friend bool operator==(const RaceRelationRow&, const RaceRelationRow&) = default;
};

struct SettlementRaceRow {
    std::int64_t settlement = 0;
    std::int64_t race = 0;
    std::int64_t year = 0;
    std::int64_t share = 0;     // per mille, 0: the race left
    std::int64_t standing = 0;  // 0 subject, 1 tolerated, 2 accepted, 3 ruling

    friend bool operator==(const SettlementRaceRow&, const SettlementRaceRow&) = default;
};

// Rows of the tables of P5-06 9.1 and 9.3 (schema 12).
struct FigureRow {
    std::int64_t id = 0;
    std::string name;
    std::string epithet;
    std::int64_t role = 0;  // 1 ruler, 2 claimant, 3 general, 4 hero, 5 caster
    std::int64_t race = 0;
    std::int64_t culture = 0;
    std::int64_t civ = 0;
    std::int64_t born = 0;
    std::int64_t office_from = 0;
    std::int64_t start_event = 0;
    std::optional<std::int64_t> died;
    std::int64_t death_event = 0;
    std::int64_t death_region = 0;
    std::int64_t death_settlement = 0;
    std::int64_t status = 0;  // 1 alive, 2 in exile, 3 died, 4 fell in battle, 5 slain, 6 fell with its realm
    std::int64_t reign_no = 0;
    std::int64_t regnal = 0;
    std::int64_t temper = 0;  // 0 steady, 1 warlike, 2 peaceable, 3 grasping, 4 just
    std::int64_t skill = 0;

    friend bool operator==(const FigureRow&, const FigureRow&) = default;
};

struct BookRow {
    std::int64_t id = 0;
    std::string title;
    std::int64_t author = 0;
    std::int64_t site = 0;
    std::int64_t year = 0;
    std::int64_t event = 0;

    friend bool operator==(const BookRow&, const BookRow&) = default;
};

// One row of table faction (P5-08 9, schema 14).
struct FactionRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t kind = 1;  // 1 cult
    std::int64_t civ = 0;
    std::int64_t god = 0;
    std::int64_t founder = 0;
    std::int64_t seat = 0;
    std::int64_t founded_year = 0;
    std::int64_t founding_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0;
    std::int64_t ending = 0;  // 0 not ended, 1 suppressed, 2 its realms fell
    std::int64_t status = 1;  // 1 present, 2 hidden, 3 ended
    // FA-03 12.1 (schema 18): 0 for a cult, the guild_kind id for a guild.
    std::int64_t subkind = 0;

    friend bool operator==(const FactionRow&, const FactionRow&) = default;
};

// One row of table guild_kind (FA-03 12.1, schema 18): an echo of the guild data.
struct GuildKindRow {
    std::int64_t id = 0;
    std::string key, title, noun;
    std::int64_t side = 0;  // 0 both, 1 bright, 2 dark
    std::int64_t hidden = 0, min_kind = 1;
    std::string work;

    friend bool operator==(const GuildKindRow&, const GuildKindRow&) = default;
};

// One row of table road (P6-03 13.1, schema 22): ended_year NULL while open;
// points the chain code of 13.2.
struct RoadTableRow {
    std::int64_t id = 0;
    std::int64_t kind = 0;   // 1 road, 2 pass road, 3 trail, 4 sea route
    std::int64_t width = 0;  // 0 none, 1 trail, 2 road
    std::int64_t from_settlement = 0, to_settlement = 0, from_site = 0, to_site = 0;
    std::int64_t builder = 0, partner = 0;
    std::int64_t built_year = 0, built_event = 0;
    std::optional<std::int64_t> ended_year;
    std::int64_t ending_event = 0;
    std::int64_t trace = 0;  // 0 none, 1 to 3 the tier
    std::int64_t cells = 0;
    std::vector<std::uint8_t> points;

    friend bool operator==(const RoadTableRow&, const RoadTableRow&) = default;
};

// The rows of the tables of P6-04 12.1 (schema 23).
struct DerivedSiteRow {
    std::int64_t id = 0;
    std::int64_t kind = 0;  // 11 battlefield, 12 barrow, 13 tomb, 14 grave, 15 ruin
    std::int64_t region = 0, x = 0, y = 0, settlement = 0, founder_civ = 0;
    std::int64_t origin_year = 0, origin_event = 0;

    friend bool operator==(const DerivedSiteRow&, const DerivedSiteRow&) = default;
};

struct SiteLayoutRow {
    std::int64_t site = 0;
    std::int64_t layout_seed = 0;

    friend bool operator==(const SiteLayoutRow&, const SiteLayoutRow&) = default;
};

struct DungeonTableRow {
    std::int64_t site = 0;
    std::int64_t origin = 0, inhabitant_type = 0, inhabitant = 0, goal_type = 0, goal = 0, levels = 0;

    friend bool operator==(const DungeonTableRow&, const DungeonTableRow&) = default;
};

struct EventSiteTableRow {
    std::int64_t event = 0, site = 0, link = 0;

    friend bool operator==(const EventSiteTableRow&, const EventSiteTableRow&) = default;
};

// One row of table land_mark (P6-05 9.1, schema 24), columns in declared
// order: radius 0 a region mark, 1 to 128 a point mark.
struct LandMarkTableRow {
    std::int64_t id = 0, kind = 0, region = 0, x = 0, y = 0, radius = 0, year = 0, event = 0, strength = 0;

    friend bool operator==(const LandMarkTableRow&, const LandMarkTableRow&) = default;
};

// One row of table dungeon_prize (P6-04a 12.1, schema 25), columns in
// declared order: kind 1 artifact, 2 hoard, 3 lesser item, 4 cache.
struct DungeonPrizeRow {
    std::int64_t id = 0, site = 0, kind = 0, subkind = 0, ref = 0, quality = 0, worth = 0, civ = 0, figure = 0;
    std::int64_t source_event = 0;

    friend bool operator==(const DungeonPrizeRow&, const DungeonPrizeRow&) = default;
};

// One row of table spellbook (P6-06 8.1, schema 26), columns in declared
// order: place 1 written ... 6 remnant, state 1 kept ... 4 entombed.
struct SpellbookTableRow {
    std::int64_t id = 0, book = 0, place = 0, state = 0, site = 0, settlement = 0, from_site = 0, event = 0;

    friend bool operator==(const SpellbookTableRow&, const SpellbookTableRow&) = default;
};

// The rows of the tables of P6-07 9.1 (schema 28), columns in declared order.
// quest_template: class 1 ready, 2 tension, 3 prize talk; target_type 0 varies.
struct QuestTemplateRow {
    std::int64_t id = 0;
    std::string key, title, form;
    std::int64_t cls = 0, target_type = 0, cap = 0;

    friend bool operator==(const QuestTemplateRow&, const QuestTemplateRow&) = default;
};
// quest_template_param: column template is templ.
struct QuestTemplateParamRow {
    std::int64_t templ = 0, seq = 0;
    std::string key;
    std::int64_t type = 0;

    friend bool operator==(const QuestTemplateParamRow&, const QuestTemplateParamRow&) = default;
};
// chronicle: kind 1 annals, 2 roll; state 1 kept ... 4 carried.
struct ChronicleRow {
    std::int64_t id = 0, kind = 0, subject_type = 0, subject = 0, from_year = 0, to_year = 0, events = 0;
    std::int64_t state = 0, site = 0, settlement = 0, from_site = 0, event = 0;

    friend bool operator==(const ChronicleRow&, const ChronicleRow&) = default;
};
// quest_hook: column template is templ.
struct QuestHookRow {
    std::int64_t id = 0, templ = 0, giver_type = 0, giver_id = 0, target_type = 0, target_id = 0;
    std::int64_t site = 0, settlement = 0, region = 0, x = 0, y = 0, year = 0, event = 0, fallback = 0, floor = 0;

    friend bool operator==(const QuestHookRow&, const QuestHookRow&) = default;
};
struct QuestHookParamRow {
    std::int64_t hook = 0, seq = 0, value = 0;

    friend bool operator==(const QuestHookParamRow&, const QuestHookParamRow&) = default;
};

// One row of table rock_district (P6-07a 9.1, schema 29), columns in
// declared order.
struct RockDistrictTableRow {
    std::int64_t id = 0, site_x = 0, site_y = 0, cells = 0, land_cells = 0, rock_cells = 0, character = 0,
                 rock_type = 0, density = 0, joint = 0;

    friend bool operator==(const RockDistrictTableRow&, const RockDistrictTableRow&) = default;
};

// The rows of the tables of P6-08 16 (schema 30), columns in declared order.
struct PlanKitRow {
    std::int64_t race = 0;
    std::string key;
    std::int64_t size = 0;
    std::vector<std::uint8_t> rays;  // 16 u16 little-endian
    std::int64_t jitter = 0, max_grade = 0, above = 0, weave = 0, ring = 0, grid = 0, street = 0, wall_kind = 0,
                 walled = 0, wall_inset = 0, core = 0, home_use = 0, clear = 0, thin = 0, square = 0, lanes = 0;
    // Schema 31 (P6-08b 15.1)
    std::int64_t lot_w = 0, lot_d = 0;
    std::vector<std::uint8_t> civic;  // 6 u16 little-endian
    std::int64_t tunnel = 0;
    // Schema 32 (P6-08c 15.2)
    std::int64_t terrace_mm = 0, gate_only_mm = 0, gate_only_m = 0, court_m2k = 0, court_max = 0, galleries = 0,
                 arc = 0, arc_2 = 0, tunnel_loops = 0, trunk_gap_m = 0, trunk_m = 0, tower_every = 0, tower_m = 0,
                 grid_main = 0, veil_m = 0, veil_welcome_m = 0, lot_vary = 0, great = 0, great_m = 0;
    std::int64_t gov_m = 0, guild_halls = 0, shops = 0;  // schema 32 as amended by P6-08c r4

    friend bool operator==(const PlanKitRow&, const PlanKitRow&) = default;
};
struct SitePlanRow {
    std::int64_t id = 0, owner_type = 0, owner_id = 0, kit = 0, owner_kit = 0, year = 0, anchor_x = 0, anchor_y = 0,
                 unit = 0, cx = 0, cy = 0, radius = 0, axis = 0, walled = 0, decay = 0, ruin = 0, stone = 0,
                 clear_inner = 0, clear_outer = 0, layout_seed = 0;
    std::int64_t veil = 0, veil_welcome = 0;  // schema 32 (P6-08c 15.2)
    std::int64_t form = 0;                    // schema 32 as amended by P6-08c r4: 0 none, 1 hill, 2 mountain
    std::int64_t sliver = 0;                  // schema 32 as amended by P6-08c r5 (10.16.6): 0 to 5

    friend bool operator==(const SitePlanRow&, const SitePlanRow&) = default;
};
struct PlanPartRow {
    std::int64_t plan = 0, seq = 0, kind = 0, use = 0, race = 0, width = 0, ref = 0;
    std::vector<std::uint8_t> points;

    friend bool operator==(const PlanPartRow&, const PlanPartRow&) = default;
};

// The rows of the tables of P6-08a 13.1 (schema 33), columns in declared
// order.
struct LandMoodTableRow {
    std::int64_t id = 0, mood = 0, source = 0, parent = 0, region = 0, x = 0, y = 0, radius = 0, core = 0,
                 ground = 0, from_year = 0;
    std::optional<std::int64_t> to_year;
    std::int64_t event = 0, cause = 0, strength = 0;

    friend bool operator==(const LandMoodTableRow&, const LandMoodTableRow&) = default;
};
struct CreatureKindTableRow {
    std::int64_t id = 0;
    std::string key, name, plural, noun;
    std::int64_t nature = 0, temper = 0, might = 0, group_min = 0, group_max = 0, world_max = 0;
    std::int64_t quest = 0;  // P6-08a r2 13.1

    friend bool operator==(const CreatureKindTableRow&, const CreatureKindTableRow&) = default;
};
struct CreatureRuleTableRow {
    std::int64_t kind = 0, seq = 0, anchor = 0, weight = 0, biomes = 0, height_min = 0, height_max = 0, rock = 0,
                 timber_min = 0, water = 0, mood = 0, focus = 0, camp = 0, profane = 0, prize = 0, strength_min = 0,
                 min_cells = 0;
    std::int64_t sources = 0;  // P6-08a r2 13.1

    friend bool operator==(const CreatureRuleTableRow&, const CreatureRuleTableRow&) = default;
};
struct CreaturePlaceTableRow {
    std::int64_t id = 0, kind = 0, role = 0, anchor = 0, rule = 0, site = 0, ref = 0, region = 0, x = 0, y = 0,
                 count = 0, event = 0, mood = 0, floor = 0;

    friend bool operator==(const CreaturePlaceTableRow&, const CreaturePlaceTableRow&) = default;
};

// The rows of the tables of P6-08d 11.1 (schema 34), columns in declared
// order.
struct SkyDayRow {
    std::int64_t day = 0, tide = 0, tide_day = 0, season = 0, sun = 0, sun_dec = 0, noon_alt = 0, day_minutes = 0,
                 warmth = 0, midnight_ra = 0, moon_age = 0, moon_lit = 0;
    friend bool operator==(const SkyDayRow&, const SkyDayRow&) = default;
};
struct SkyTideRow {
    std::int64_t tide = 0, god = 0, first_day = 0, camp = 0, kind = 0;
    friend bool operator==(const SkyTideRow&, const SkyTideRow&) = default;
};
struct SkyConstellationRow {
    std::int64_t god = 0, tide = 0;
    std::string asterism, name;
    std::int64_t ra = 0, dec = 0, rotation = 0, scale = 0, stars = 0, lines = 0;
    friend bool operator==(const SkyConstellationRow&, const SkyConstellationRow&) = default;
};
struct SkyStarRow {
    std::int64_t id = 0, god = 0, role = 0, seq = 0, gx = 0, gy = 0, ra = 0, dec = 0, mag = 0, colour = 0;
    friend bool operator==(const SkyStarRow&, const SkyStarRow&) = default;
};
struct SkyLineRow {
    std::int64_t a = 0, b = 0, god = 0;
    friend bool operator==(const SkyLineRow&, const SkyLineRow&) = default;
};

// The rows of the tables of P6-09 17.1 (schema 35). A kit's fields in the
// table's column order (derive::structure_kit_fields()).
struct StructureKitRow {
    std::int64_t type = 0;
    std::string key;
    std::array<std::int64_t, 30> fields{};
    friend bool operator==(const StructureKitRow&, const StructureKitRow&) = default;
};
struct StructureStyleRow {
    std::int64_t race = 0;
    std::string key;
    std::int64_t scale = 0, built = 0, descent = 0, storeys_add = 0, storey_dm = 0, hall_m = 0;
    friend bool operator==(const StructureStyleRow&, const StructureStyleRow&) = default;
};
struct StructureDiggerRow {
    std::int64_t cls = 0, ref = 0;  // column `class`
    friend bool operator==(const StructureDiggerRow&, const StructureDiggerRow&) = default;
};
struct StructureTableRow {
    std::int64_t id = 0, type = 0, family = 0, owner_type = 0, owner_id = 0, parent = 0, parent_room = 0, plan = 0,
                 part = 0, race = 0, anchor_x = 0, anchor_y = 0, unit = 0, eu = 0, ev = 0, facing = 0, entry = 0,
                 hidden = 0, road = 0, state = 0, decay = 0, storeys_lost = 0, shape = 0, descent = 0, storey_dm = 0,
                 scale = 0, stone = 0, veil = 0, veil_welcome = 0, great = 0, catacomb = 0, layout_seed = 0;
    friend bool operator==(const StructureTableRow&, const StructureTableRow&) = default;
};
struct StructureSiteTableRow {
    std::int64_t site = 0, structure = 0, role = 0, plan = 0, part = 0;
    friend bool operator==(const StructureSiteTableRow&, const StructureSiteTableRow&) = default;
};
struct StructureLevelTableRow {
    std::int64_t structure = 0, level = 0, kind = 0, ordinal = 0, floor_dm = 0, event = 0;
    friend bool operator==(const StructureLevelTableRow&, const StructureLevelTableRow&) = default;
};
struct StructureRoomTableRow {
    std::int64_t structure = 0, seq = 0, level = 0, role = 0, state = 0, u0 = 0, v0 = 0, u1 = 0, v1 = 0, site = 0,
                 part = 0, lots = 0;
    std::vector<std::uint8_t> outline;
    friend bool operator==(const StructureRoomTableRow&, const StructureRoomTableRow&) = default;
};
struct StructureLinkTableRow {
    std::int64_t structure = 0, seq = 0, kind = 0, state = 0, level = 0, to_level = 0, a = 0, b = 0, to_structure = 0,
                 to_room = 0, width = 0, part = 0;
    std::vector<std::uint8_t> points;
    friend bool operator==(const StructureLinkTableRow&, const StructureLinkTableRow&) = default;
};
struct StructureItemTableRow {
    std::int64_t structure = 0, seq = 0, room = 0, kind = 0, ref = 0;
    friend bool operator==(const StructureItemTableRow&, const StructureItemTableRow&) = default;
};

// The rows of the tables of P6-09b 14.1 (schema 37), columns in declared
// order (matter_key: column class is cls).
struct MatterKindRow {
    std::int64_t id = 0;
    std::string key, label;
    std::int64_t base = 0, enabled = 0, floor_only = 0;
    std::string forms;  // the forms joined by '|'
    friend bool operator==(const MatterKindRow&, const MatterKindRow&) = default;
};
struct MatterRow {
    std::int64_t id = 0, kind = 0, state = 0, floor = 0, score = 0, subject_type = 0, subject = 0;
    std::string title;
    std::int64_t year = 0, event = 0, origin_event = 0, chronicle = 0;
    friend bool operator==(const MatterRow&, const MatterRow&) = default;
};
struct MatterPlaceRow {
    std::int64_t matter = 0, seq = 0, role = 0, form = 0, site = 0, settlement = 0, region = 0, x = 0, y = 0,
                 structure = 0, ref_type = 0, ref_id = 0;
    friend bool operator==(const MatterPlaceRow&, const MatterPlaceRow&) = default;
};
struct MatterActorRow {
    std::int64_t matter = 0, seq = 0, role = 0, type = 0, ref = 0, event = 0;
    // Schema 38 (P6-09e 15.1).
    std::int64_t side = 0, stance = 0, toward_type = 0, toward = 0, want = 0, want_type = 0, want_ref = 0, ending = 0;
    friend bool operator==(const MatterActorRow&, const MatterActorRow&) = default;
};
struct MatterEventRow {
    std::int64_t matter = 0, event = 0, role = 0;
    friend bool operator==(const MatterEventRow&, const MatterEventRow&) = default;
};
struct MatterKeyRow {
    std::int64_t matter = 0, seq = 0, type = 0, ref = 0, cls = 0, place = 0, holder_civ = 0;
    std::int64_t reason = 0, reason_type = 0, reason_ref = 0;  // schema 38 (P6-09e 15.1)
    friend bool operator==(const MatterKeyRow&, const MatterKeyRow&) = default;
};
struct MatterDungeonRow {
    std::int64_t structure = 0, matter = 0, tie = 0;
    friend bool operator==(const MatterDungeonRow&, const MatterDungeonRow&) = default;
};
struct MatterHookRow {
    std::int64_t matter = 0, hook = 0, tie = 0;
    friend bool operator==(const MatterHookRow&, const MatterHookRow&) = default;
};
// The rows of the tables of P6-09e 15.1 (schema 38), columns in declared order.
struct MatterSideRow {
    std::int64_t matter = 0, seq = 0, rule = 0, lead = 0, want = 0, want_type = 0, want_ref = 0, ending = 0, voice = 0,
                 open_type = 0, open_ref = 0, service = 0, service_type = 0, service_ref = 0, service_hook = 0,
                 place = 0;
    friend bool operator==(const MatterSideRow&, const MatterSideRow&) = default;
};
struct MatterEndingRow {
    std::int64_t matter = 0, seq = 0, outcome = 0, object_type = 0, object = 0, gainer_type = 0, gainer = 0,
                 loser_type = 0, loser = 0, seal = 0, side = 0;
    friend bool operator==(const MatterEndingRow&, const MatterEndingRow&) = default;
};
struct MatterLinkRow {
    std::int64_t a = 0, b = 0, tie = 0, type = 0, ref = 0;
    friend bool operator==(const MatterLinkRow&, const MatterLinkRow&) = default;
};
struct MatterRumourRow {
    std::int64_t matter = 0, seq = 0, side = 0, source = 0, settlement = 0, point_type = 0, point_ref = 0, place = 0;
    friend bool operator==(const MatterRumourRow&, const MatterRumourRow&) = default;
};

// The rows of the tables of P5-11 9 (schema 15).
struct ArtifactKindRow {
    std::int64_t id = 0;
    std::string key, title, noun;
    std::int64_t artifact_class = 1;  // column class: 1 arms, 2 armour, 3 regalia, 4 relic, 5 staff
    std::int64_t battle_permille = 0, hunt_permille = 0, claim_permille = 0;

    friend bool operator==(const ArtifactKindRow&, const ArtifactKindRow&) = default;
};

struct ArtifactRow {
    std::int64_t id = 0;
    std::string name;
    std::int64_t kind = 0, civ = 0;
    std::int64_t maker_kind = 1;  // 1 smith, 2 smith of another realm's forge, 3 caster, 4 god
    std::int64_t maker = 0, god = 0, maker_civ = 0, maker_site = 0;
    std::int64_t made_year = 0, made_event = 0, occasion_event = 0;
    std::int64_t deep = 0;
    std::int64_t status = 1;  // the open holding's state

    friend bool operator==(const ArtifactRow&, const ArtifactRow&) = default;
};

struct ArtifactHoldingRow {
    std::int64_t artifact = 0, seq = 0, from_year = 0;
    std::optional<std::int64_t> to_year;  // NULL for the open holding
    std::int64_t state = 1;  // 1 kept, 2 borne, 3 hoarded, 4 lost, 5 buried, 6 enshrined
    std::int64_t holder_type = 0, holder = 0;
    std::int64_t region = 0, settlement = 0, site = 0, x = 0, y = 0;
    std::int64_t event = 0, until_event = 0;

    friend bool operator==(const ArtifactHoldingRow&, const ArtifactHoldingRow&) = default;
};

// One row of table `relation` (P3-04 6.7): until NULL and until_event 0
// while open.
struct RelationRow {
    std::int64_t a_type = 0;
    std::int64_t a_id = 0;
    std::int64_t b_type = 0;
    std::int64_t b_id = 0;
    std::string kind;
    std::int64_t since = 0;
    std::optional<std::int64_t> until;
    std::int64_t since_event = 0;
    std::int64_t until_event = 0;

    friend bool operator==(const RelationRow&, const RelationRow&) = default;
};

// One stage's transaction on the working database (P0-02 6 step 3).
// Obtained from WorldWriter::begin_stage; at most one is open at a time.
// Destroying it without commit() rolls the transaction back and leaves no
// trace (P0-02 14.6): its rows are gone (their layer names can be used
// again), the stage is not recorded in meta.stages (its name can be used
// again), and next_layer_id() returns to its value at begin_stage. Movable, not copyable; it must not
// outlive its WorldWriter.
class StageWriter {
public:
    StageWriter(StageWriter&& other) noexcept;
    StageWriter& operator=(StageWriter&&) = delete;
    StageWriter(const StageWriter&) = delete;
    StageWriter& operator=(const StageWriter&) = delete;
    ~StageWriter();

    // Encodes grid with codec (P0-02 7) and inserts it as layer row `id`
    // (P0-02 5.6). Ids are explicit and must be 1, 2, 3, ... in the order
    // layers are written across all stages, i.e. id must equal
    // WorldWriter::next_layer_id(). FatalError if the stage is closed, the
    // id is out of order, layer_name is not a valid layer name
    // (is_valid_layer_name), the grid is invalid (is_valid_layer_grid), or
    // SQLite rejects the row (for example a duplicate name).
    void write_layer(std::int64_t id, std::string_view layer_name, const LayerGrid& grid,
                     Codec codec = Codec::delta_varint);

    // Inserts one row of table `pass` (P1-01 9.1). Ids are 1, 2, 3, ... in
    // the order rows are written across the world (ascending primary key,
    // P0-02 6 step 3). FatalError if the stage is closed, the id is out of
    // order, kind or capped is not 0 or 1, or SQLite rejects the row.
    void write_pass(const PassRow& row);

    // Inserts one row of table `biome` (P1-04 B6). Rows are written in
    // strictly ascending id (ascending primary key, P0-02 6 step 3).
    // FatalError if the stage is closed, the id is not above every id
    // written before (or below 1), water is not 0 or 1, or SQLite rejects
    // the row (for example a duplicate key).
    void write_biome(const BiomeRow& row);

    // Inserts the row of table `climate` (P1-03 C7). FatalError if the
    // stage is closed, the id is not 1, the table already has its row,
    // wind_toward is outside 0..7, or SQLite rejects the row.
    void write_climate(const ClimateRow& row);

    // Insert one row of tables `region`, `region_border` and `region_biome`
    // (P1-06 RG14). Rows of each table are written in strictly ascending
    // primary key (id; (a, b); (region, biome)), P0-02 6 step 3. FatalError
    // if the stage is closed, a key is not above every key written before
    // to that table, region.id is below 1, region_border has a >= b or a < 1,
    // region_biome has region < 1, or SQLite rejects the row.
    void write_region(const RegionRow& row);
    void write_region_border(const RegionBorderRow& row);
    void write_region_biome(const RegionBiomeRow& row);

    // Insert one row of tables `race`, `race_biome`, `culture`, `god` and
    // `age` (P3-03 5.3). Rows of each table are written in strictly
    // ascending primary key (id; (race, biome); id; id; id), P0-02 6 step 3.
    // FatalError if the stage is closed, a key is not above every key
    // written before to that table, an id (race_biome.race) is below 1,
    // race.present is not 0 or 1, race.awakening_year is not set exactly
    // when present is 1, a camp is not 0, 1 or 2, age.end_year is below
    // age.start_year, or SQLite rejects the row
    // (for example a duplicate key text).
    void write_race(const RaceRow& row);
    void write_race_biome(const RaceBiomeRow& row);
    void write_culture(const CultureRow& row);
    void write_god(const GodRow& row);
    void write_age(const AgeRow& row);

    // Insert one row of each of the thirteen history tables (P3-04 9.3).
    // Rows of each table are written in strictly ascending primary key (id;
    // (kind, seq); (event, seq); (event, cause); (settlement, year);
    // (region, from_year); (a_type, a_id, b_type, b_id, kind, since) with
    // kind compared by bytes), P0-02 6 step 3. FatalError if the stage is
    // closed, a key is not above every key written before to that table,
    // its first component is below 1, or SQLite rejects the row.
    void write_event_kind(const EventKindRow& row);
    void write_event_kind_role(const EventKindRoleRow& row);
    void write_event_kind_value(const EventKindValueRow& row);
    void write_phase(const PhaseRow& row);
    void write_event(const EventRow& row);
    void write_event_participant(const EventParticipantRow& row);
    void write_event_cause(const EventCauseRow& row);
    void write_event_value(const EventValueRow& row);
    void write_civilization(const CivilizationRow& row);
    void write_settlement(const SettlementRow& row);
    void write_settlement_census(const SettlementCensusRow& row);
    void write_region_control(const RegionControlRow& row);
    void write_relation(const RelationRow& row);
    // Table region_name (schema 8): rows in ascending (region, from_year).
    void write_region_name(const RegionNameRow& row);
    // The tables of P5-02 (schema 9): rows in ascending primary key (id;
    // id; (region, beast, year); id; id).
    void write_beast(const BeastRow& row);
    void write_monster_kind(const MonsterKindRow& row);
    void write_beast_population(const BeastPopulationRow& row);
    void write_monster(const MonsterRow& row);
    void write_site(const SiteRow& row);
    // The tables of P5-03 (schema 10): rows in ascending primary key
    // ((race_a, race_b, year); (settlement, race, year)).
    void write_race_relation(const RaceRelationRow& row);
    void write_settlement_race(const SettlementRaceRow& row);
    // The tables of P5-06 (schema 12): rows in ascending id.
    void write_figure(const FigureRow& row);
    void write_book(const BookRow& row);
    // Table faction (P5-08, schema 14): rows in ascending id.
    void write_faction(const FactionRow& row);
    // The tables of P5-11 (schema 15): artifact_kind and artifact in
    // ascending id, artifact_holding in ascending (artifact, seq).
    void write_artifact_kind(const ArtifactKindRow& row);
    void write_artifact(const ArtifactRow& row);
    void write_artifact_holding(const ArtifactHoldingRow& row);
    // Table guild_kind (FA-03, schema 18): rows in ascending id.
    void write_guild_kind(const GuildKindRow& row);
    // Schema 22 (P6-03 13.1): ascending id, 1, 2, ...
    void write_road(const RoadTableRow& row);
    // Schema 23 (P6-04 12.1): derived_site ascending id (any first id >= 1),
    // site_layout and dungeon ascending site, event_site ascending (event,
    // site).
    void write_derived_site(const DerivedSiteRow& row);
    void write_site_layout(const SiteLayoutRow& row);
    void write_dungeon(const DungeonTableRow& row);
    void write_event_site(const EventSiteTableRow& row);
    // Schema 24 (P6-05 9.1): land_mark ascending id, 1, 2, ...
    void write_land_mark(const LandMarkTableRow& row);
    // Schema 25 (P6-04a 12.1): dungeon_prize ascending id, 1, 2, ...
    void write_dungeon_prize(const DungeonPrizeRow& row);
    // Schema 26 (P6-06 8.1): spellbook ascending id, 1, 2, ...
    void write_spellbook(const SpellbookTableRow& row);
    // Schema 28 (P6-07 9.1): quest_template ascending id 1, 2, ...;
    // quest_template_param and quest_hook_param ascending (template, seq) and
    // (hook, seq); chronicle and quest_hook ascending id 1, 2, ...
    void write_quest_template(const QuestTemplateRow& row);
    void write_quest_template_param(const QuestTemplateParamRow& row);
    void write_chronicle(const ChronicleRow& row);
    void write_quest_hook(const QuestHookRow& row);
    void write_quest_hook_param(const QuestHookParamRow& row);
    // Schema 29 (P6-07a 9.1): rock_district ascending id, 1, 2, ...
    void write_rock_district(const RockDistrictTableRow& row);
    // Schema 30 (P6-08 16): plan_kit ascending race, site_plan ascending id,
    // plan_part ascending (plan, seq).
    void write_plan_kit(const PlanKitRow& row);
    void write_site_plan(const SitePlanRow& row);
    void write_plan_part(const PlanPartRow& row);
    // Schema 33 (P6-08a 13.1): land_mood ascending id; creature_kind ascending
    // id; creature_rule ascending (kind, seq); creature_place ascending id.
    void write_land_mood(const LandMoodTableRow& row);
    void write_creature_kind(const CreatureKindTableRow& row);
    void write_creature_rule(const CreatureRuleTableRow& row);
    void write_creature_place(const CreaturePlaceTableRow& row);
    // Schema 34 (P6-08d 11.1): sky_day ascending day; sky_tide ascending tide;
    // sky_constellation ascending god; sky_star ascending id; sky_line
    // ascending (a, b).
    void write_sky_day(const SkyDayRow& row);
    void write_sky_tide(const SkyTideRow& row);
    void write_sky_constellation(const SkyConstellationRow& row);
    void write_sky_star(const SkyStarRow& row);
    void write_sky_line(const SkyLineRow& row);
    // Schema 35 (P6-09 17.1): each table ascending by its key.
    void write_structure_kit(const StructureKitRow& row);
    void write_structure_style(const StructureStyleRow& row);
    void write_structure_digger(const StructureDiggerRow& row);
    void write_structure(const StructureTableRow& row);
    void write_structure_site(const StructureSiteTableRow& row);
    void write_structure_level(const StructureLevelTableRow& row);
    void write_structure_room(const StructureRoomTableRow& row);
    void write_structure_link(const StructureLinkTableRow& row);
    void write_structure_item(const StructureItemTableRow& row);
    // Schema 37 (P6-09b 14.2): each table ascending by its key.
    void write_matter_kind(const MatterKindRow& row);
    void write_matter(const MatterRow& row);
    void write_matter_place(const MatterPlaceRow& row);
    void write_matter_actor(const MatterActorRow& row);
    void write_matter_event(const MatterEventRow& row);
    void write_matter_key(const MatterKeyRow& row);
    void write_matter_dungeon(const MatterDungeonRow& row);
    void write_matter_hook(const MatterHookRow& row);
    // Schema 38 (P6-09e 15.2): each table ascending by its key.
    void write_matter_side(const MatterSideRow& row);
    void write_matter_ending(const MatterEndingRow& row);
    void write_matter_link(const MatterLinkRow& row);
    void write_matter_rumour(const MatterRumourRow& row);

    // COMMIT, and append the stage name to meta.stages (P0-02 5.5, 6 step 3).
    // FatalError if already committed or SQLite fails.
    void commit();

    // The stage name given to begin_stage.
    [[nodiscard]] const std::string& name() const noexcept { return name_; }

private:
    friend class WorldWriter;
    friend struct testing::WriterAccess;
    StageWriter(detail::WriterState& state, std::string stage_name);

    detail::WriterState* state_;  // nullptr once committed, rolled back or moved from
    std::string name_;
};

// The writer: an in-memory working database plus the meta values the caller
// supplies (P0-02 4.2, 5.5, 6). Move-only. One writer produces one file.
class WorldWriter {
public:
    // Steps 1-2 of P0-02 section 6: opens the in-memory working database,
    // applies the pragmas of 4.2 in order, and creates the schema of 5.4 in
    // one transaction. FatalError if SQLite fails.
    WorldWriter();
    ~WorldWriter();
    WorldWriter(WorldWriter&& other) noexcept;
    WorldWriter& operator=(WorldWriter&& other) noexcept;
    WorldWriter(const WorldWriter&) = delete;
    WorldWriter& operator=(const WorldWriter&) = delete;

    // --- meta values (P0-02 5.5); each may be set again, the last value wins

    // A numeric world seed: meta.seed = canonical decimal, meta.seed_phrase
    // empty. Required (this or set_seed_phrase) before finalize().
    void set_seed(std::uint64_t value);

    // A text-phrase seed: phrase must already be scrubbed, i.e. 1 to 256
    // bytes and scrub_phrase(phrase) == phrase (P0-01 7.3, P0-02 amendment
    // 12); otherwise FatalError. Sets meta.seed_phrase = phrase and
    // meta.seed = phrase_seed(phrase).
    void set_seed_phrase(std::string_view phrase);

    // meta.content_hash = 64 lowercase hex digits of digest (P0-03 8).
    // Required before finalize().
    void set_content_hash(const Sha256Digest& digest);

    // meta.param.<name> = value in canonical decimal. FatalError if
    // "param." + name is not a valid meta key (is_valid_meta_key), or if
    // name is "map_size" and value is not in ALLOWED_MAP_SIZES.
    // param.map_size is required before finalize().
    void set_param_integer(std::string_view name, std::int64_t value);

    // meta.param.<name> = canonical_decimal(decimal_text) (P0-01 5.6), for
    // fixed-point parameters. FatalError if the name is invalid as above,
    // or the text fails the decimal grammar.
    void set_param_decimal(std::string_view name, std::string_view decimal_text);

    // meta.param.<name> = value, as given (P3-03 4.1). FatalError if
    // "param." + name is not a valid meta key, if name is "map_size" (an
    // integer parameter), or if "param." + name is one of the eight history
    // keys (HISTORY_META_KEYS) and value is not its canonical text
    // (is_canonical_history_meta_value). set_param_integer and
    // set_param_decimal apply the same canonical check to the text they
    // produce. Every key of REQUIRED_META_KEYS under "param." is required
    // before finalize().
    void set_param_text(std::string_view name, std::string_view value);

    // meta.<key> = value in canonical decimal: a count a stage records about
    // its own output, so that a reader never recomputes it from the tuning
    // present when it runs (P6-03 lead ruling L-N2: routes.trails_untraced).
    // FatalError if key is not a valid meta key, has no '.', starts with
    // "param.", or is a key the writer sets itself (format, generator_version,
    // schema_version, seed, seed_phrase, content_hash, stages,
    // history_end_year). The last value set wins; meta is written in
    // ascending key order with every other key.
    void set_stage_meta_integer(std::string_view key, std::int64_t value);
    // The same for a text value (P6-09a 10: creatures.kin). The text is
    // printable ASCII without control characters, at most 4096 bytes; it may
    // be empty.
    void set_stage_meta_text(std::string_view key, std::string_view value);
    // P6-09b 2: the value a stage of this run set for a stage meta key
    // (set_stage_meta_integer or set_stage_meta_text); nullopt when none did.
    [[nodiscard]] std::optional<std::string> stage_meta(std::string_view key) const;

    // The seed set so far, or 0 if none (stages derive their streams from it).
    [[nodiscard]] std::uint64_t seed() const noexcept;

    // --- stages (P0-02 6 step 3)

    // BEGIN a stage's transaction. FatalError if another stage is open, the
    // writer is finalized, stage_name is not a valid stage name
    // (is_valid_stage_name), or a stage of that name already committed.
    [[nodiscard]] StageWriter begin_stage(std::string_view stage_name);

    // The id the next layer must have: 1 + the number of layers written.
    [[nodiscard]] std::int64_t next_layer_id() const noexcept;

    // Names of the committed stages, in run order (becomes meta.stages).
    [[nodiscard]] const std::vector<std::string>& stages() const noexcept;

    // --- output (P0-02 6 steps 4-9)

    // Checks the output location without writing anything, in this order:
    //   - output_write_failed if out_utf8 is empty, not strict UTF-8, or
    //     contains a NUL byte (is_valid_utf8_path);
    //   - output_exists if out_utf8 is a directory (whatever overwrite says),
    //     or exists and overwrite is refuse;
    //   - output_parent_missing if its parent directory does not exist.
    // finalize() runs the same checks first; a caller may run them before
    // generating to fail early.
    [[nodiscard]] static Status check_output(std::string_view out_utf8, Overwrite overwrite);

    // Steps 4-9 of P0-02 section 6: checks the output location as
    // check_output does; writes meta (ascending key order); runs
    // integrity_check; creates a partial <out>.partial-<pid>-<k> of its own,
    // exclusively (OutputClaim, P6-09f 3); VACUUM INTO the partial; closes
    // the working database; verifies the header (6.1) and meta of the
    // partial; and renames it to <out>. out_utf8 is a UTF-8 path, relative paths
    // resolving against the current directory.
    //
    // Errors returned for problems with the output location:
    //   - output_write_failed: the path is empty, not strict UTF-8 or holds
    //     a NUL byte (nothing is written); the partial cannot be created or
    //     its 100 possible names are taken; VACUUM INTO fails; or,
    //     under refuse, the existence check of <out> just before the rename
    //     reports an error (for example permission denied);
    //   - output_exists: <out> is a directory, or exists under refuse
    //     (checked at the start and again just before the rename);
    //   - output_parent_missing: the parent directory does not exist;
    //   - output_rename_failed: the rename into place did not succeed.
    // Raises FatalError for contract violations: a stage still open, seed /
    // content hash not set, a required param.* key not set ("WorldWriter::
    // finalize: meta key '<key>' was not set", the first in ascending order), finalize() called twice, a
    // failed integrity_check or header verification.
    //
    // Rename and the existing <out>. Ok is returned only when a rename call
    // succeeded, so the new file is at <out>. On POSIX the rename replaces
    // an existing <out> atomically. Under replace, if the first rename
    // fails and the replace fallback is enabled (always on Windows; on
    // other platforms only while testing::FsFaults are set), an existing
    // regular-file <out> is moved aside to <out>.replaced-<pid>-<k>, the
    // rename is tried once more, and the aside copy is removed, or moved
    // back if the retry failed (OutputClaim::place, P6-09f 4). The fallback
    // is not atomic, but after every output_rename_failed the old bytes
    // exist, at <out> or at the aside name that the message gives. An aside
    // copy that cannot be removed after a success stays, and Ok is returned.
    //
    // On every failure path, returned or thrown, the working database is
    // closed and then the partial and its journal are deleted. No file that
    // this call did not create is deleted, whatever its name; a run that is
    // killed may leave its own. After finalize(), the writer accepts no
    // further calls except destruction.
    [[nodiscard]] Status finalize(std::string_view out_utf8, Overwrite overwrite);

private:
    friend struct testing::WriterAccess;
    std::unique_ptr<detail::WriterState> state_;
};

}  // namespace worldgen::db
