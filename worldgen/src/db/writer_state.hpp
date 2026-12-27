#pragma once

// Private state of WorldWriter, shared by writer.cpp and testing.cpp.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "db/sqlite_util.hpp"
#include "worldgen/db/testing.hpp"

namespace worldgen::db::detail {

// The last primary key written to each history table (P3-04 9.3).
struct HistoryKeys {
    using Pair = std::pair<std::int64_t, std::int64_t>;
    std::int64_t event_kind = 0;
    Pair event_kind_role{0, 0};
    Pair event_kind_value{0, 0};
    std::int64_t phase = 0;
    std::int64_t event = 0;
    Pair event_participant{0, 0};
    Pair event_cause{0, 0};
    Pair event_value{0, 0};
    std::int64_t civilization = 0;
    std::int64_t settlement = 0;
    Pair settlement_census{0, 0};
    Pair region_control{0, 0};
    std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::string, std::int64_t> relation{
        0, 0, 0, 0, std::string(), 0};
    Pair region_name{0, 0};  // schema 8
    // schema 9 (P5-02)
    std::int64_t beast = 0;
    std::int64_t monster_kind = 0;
    std::tuple<std::int64_t, std::int64_t, std::int64_t> beast_population{0, 0, 0};
    std::int64_t monster = 0;
    std::int64_t site = 0;
    // schema 10 (P5-03)
    std::tuple<std::int64_t, std::int64_t, std::int64_t> race_relation{0, 0, 0};
    std::tuple<std::int64_t, std::int64_t, std::int64_t> settlement_race{0, 0, 0};
    // schema 12 (P5-06)
    std::int64_t figure = 0;
    std::int64_t book = 0;
    std::int64_t faction = 0;  // schema 14 (P5-08)
    // schema 15 (P5-11)
    std::int64_t artifact_kind = 0;
    std::int64_t artifact = 0;
    Pair artifact_holding{0, 0};
    std::int64_t guild_kind = 0;  // schema 18 (FA-03)
    std::int64_t road = 0;        // schema 22 (P6-03)
    // schema 23 (P6-04)
    std::int64_t derived_site = 0;
    std::int64_t site_layout = 0;
    std::int64_t dungeon = 0;
    Pair event_site{0, 0};
    std::int64_t land_mark = 0;  // schema 24 (P6-05)
    std::int64_t dungeon_prize = 0;  // schema 25 (P6-04a)
    std::int64_t spellbook = 0;      // schema 26 (P6-06)
    // schema 28 (P6-07)
    std::int64_t quest_template = 0;
    Pair quest_template_param{0, 0};
    std::int64_t chronicle = 0;
    std::int64_t quest_hook = 0;
    Pair quest_hook_param{0, 0};
    std::int64_t rock_district = 0;  // schema 29 (P6-07a)
    std::int64_t plan_kit = 0;  // schema 30 (P6-08)
    std::int64_t site_plan = 0;
    Pair plan_part{0, 0};
    std::int64_t land_mood = 0;  // schema 33 (P6-08a)
    std::int64_t creature_kind = 0;
    Pair creature_rule{0, 0};
    std::int64_t creature_place = 0;
    std::int64_t sky_day = 0;  // schema 34 (P6-08d)
    std::int64_t sky_tide = 0;
    std::int64_t sky_constellation = 0;
    std::int64_t sky_star = 0;
    Pair sky_line{0, 0};
    std::int64_t structure_kit = 0;  // schema 35 (P6-09)
    std::int64_t structure_style = -1;  // race 0 is the first row
    Pair structure_digger{0, 0};
    std::int64_t structure = 0;
    std::int64_t structure_site = 0;
    Pair structure_level{0, -1000000};
    Pair structure_room{0, 0};
    Pair structure_link{0, 0};
    Pair structure_item{0, 0};
    std::int64_t matter_kind = 0;  // schema 37 (P6-09b)
    std::int64_t matter = 0;
    Pair matter_place{0, 0};
    Pair matter_actor{0, 0};
    Pair matter_event{0, 0};
    Pair matter_key{0, 0};
    std::int64_t matter_dungeon = 0;
    Pair matter_hook{0, 0};
    Pair matter_side{0, 0};  // schema 38 (P6-09e)
    Pair matter_ending{0, 0};
    std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::int64_t> matter_link{0, 0, 0, 0, 0};
    Pair matter_rumour{0, 0};
};

struct WriterState {
    Connection db;                 // the working database; closed by finalize
    bool finalized = false;        // finalize() has been entered
    bool stage_open = false;       // a StageWriter transaction is open
    std::int64_t next_layer_id = 1;
    std::int64_t stage_start_layer_id = 1;  // next_layer_id at begin_stage, restored on rollback
    std::int64_t next_pass_id = 1;          // table pass (P1-01 9.1)
    std::int64_t stage_start_pass_id = 1;   // next_pass_id at begin_stage, restored on rollback
    std::int64_t last_biome_id = 0;         // table biome (P1-04 B6): the largest id written
    std::int64_t stage_start_biome_id = 0;  // last_biome_id at begin_stage, restored on rollback
    bool climate_written = false;           // table climate (P1-03 C7): its one row
    bool stage_start_climate = false;       // climate_written at begin_stage, restored on rollback
    // Tables region, region_border, region_biome (P1-06 RG14): the last key
    // written to each ((0, 0) before the first row) and its value at
    // begin_stage, restored on rollback.
    std::int64_t last_region_id = 0;
    std::int64_t stage_start_region_id = 0;
    std::pair<std::int64_t, std::int64_t> last_border_key{0, 0};
    std::pair<std::int64_t, std::int64_t> stage_start_border_key{0, 0};
    std::pair<std::int64_t, std::int64_t> last_region_biome_key{0, 0};
    std::pair<std::int64_t, std::int64_t> stage_start_region_biome_key{0, 0};
    // Tables race, race_biome, culture, god, age (P3-03 5.3): the last key
    // written and its value at begin_stage, restored on rollback.
    std::int64_t last_race_id = 0;
    std::int64_t stage_start_race_id = 0;
    std::pair<std::int64_t, std::int64_t> last_race_biome_key{0, 0};
    std::pair<std::int64_t, std::int64_t> stage_start_race_biome_key{0, 0};
    std::int64_t last_culture_id = 0;
    std::int64_t stage_start_culture_id = 0;
    std::int64_t last_god_id = 0;
    std::int64_t stage_start_god_id = 0;
    std::int64_t last_age_id = 0;
    std::int64_t stage_start_age_id = 0;
    // The thirteen history tables (P3-04 9.3): the last key written to each
    // (all zero before the first row) and their values at begin_stage,
    // restored on rollback.
    HistoryKeys history_keys;
    HistoryKeys stage_start_history_keys;
    std::vector<std::string> stages;              // committed stages, run order
    std::optional<std::uint64_t> seed;
    std::string seed_phrase;                      // empty for a numeric seed
    std::optional<std::string> content_hash;      // 64 lowercase hex digits
    std::map<std::string, std::string> params;    // full key "param.<name>" -> canonical value
    std::map<std::string, std::string> stage_meta;  // set_stage_meta_integer: full key -> canonical value

    // Test hooks (worldgen/db/testing.hpp).
    testing::FailurePoint failure_point = testing::FailurePoint::none;
    testing::FailureMode failure_mode = testing::FailureMode::throw_fatal;
    testing::MetaOrder meta_order = testing::MetaOrder::ascending;
    testing::FsFaults fs_faults;
};

// FatalError unless the writer is usable (not moved from, not finalized).
WriterState& live_state(WriterState* state, const char* operation);

// Inserts one layer row; FatalError naming the layer if SQLite rejects it.
void insert_layer(WriterState& state, std::int64_t id, std::string_view name, std::int64_t width,
                  std::int64_t height, std::string_view format, std::span<const std::uint8_t> data);

}  // namespace worldgen::db::detail
