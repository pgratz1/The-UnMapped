#pragma once

// P6-08a 14: the inputs of the stages moods and creatures rebuilt from a
// loaded world, for the reader checks of LandMoodIndex and CreatureIndex
// (private). A DerivedWorld owns every row and layer; the inputs it gives
// hold spans into it, so it is neither copied nor moved after loading.

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/derive/moods.hpp"
#include "worldgen/history/timeline.hpp"

namespace worldgen::inspect::detail {

struct DerivedWorld {
    DerivedWorld() = default;
    DerivedWorld(const DerivedWorld&) = delete;
    DerivedWorld& operator=(const DerivedWorld&) = delete;

    std::uint64_t seed = 0;
    std::int32_t n = 0;
    std::vector<std::int64_t> region64;
    std::vector<std::uint16_t> region, district;
    std::vector<std::uint8_t> biome, water, river, timber, rock_cells, woodland;
    std::vector<std::uint32_t> lake;
    std::vector<std::int16_t> elevation;
    std::vector<db::RegionRow> regions;
    std::vector<db::BiomeRow> biomes;
    std::vector<db::DerivedSiteRow> derived;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::DungeonPrizeRow> prizes;
    std::vector<db::SitePlanRow> plans;
    std::vector<db::RockDistrictTableRow> districts;
    std::vector<derive::CreatureRoad> roads;
    std::vector<db::LandMoodTableRow> moods;
    derive::MarksHistoryRows hrows;
    std::vector<derive::BattlefieldCell> fields;
    derive::MarksInput marks_input;
    std::vector<derive::MarkIntent> marks;
};

// Loads what the moods recomputation reads (with_creatures: also what the
// creatures recomputation reads). The marks are recomputed with the marks
// tuning of meta. Returns the first error.
[[nodiscard]] std::optional<db::Error> load_derived_world(const db::WorldReader& world,
                                                          const history::LoadedHistory& history, bool with_creatures,
                                                          DerivedWorld& out);

[[nodiscard]] derive::MoodsInput moods_input_of(const DerivedWorld& w, const history::LoadedHistory& history);
[[nodiscard]] derive::CreaturesInput creatures_input_of(const DerivedWorld& w, const history::LoadedHistory& history,
                                                        std::span<const db::CreatureKindTableRow> kinds,
                                                        std::span<const db::CreatureRuleTableRow> rules);

}  // namespace worldgen::inspect::detail
