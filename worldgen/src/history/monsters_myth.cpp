// The named monsters of spec P6-09a (docs/specs/p6-09a-named-monsters.md
// sections 6.2 to 6.8), part of the monsters subsystem: the shore habitat,
// the lair ground, the shore prey, roaming, the wasting and the floor.
//
// Each rule is switched by the data of a monster kind or of history.monsters
// (spec 3); with every such field absent nothing here changes a world.
// Integers only; keyed draws only (one: hist.monsters.roam); members hold
// ids and integers.

#include "worldgen/history/monsters.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::history {

namespace {

constexpr std::uint8_t WATER_LAND = 0;  // layer water (P1-02)
constexpr std::uint8_t WATER_LAKE = 2;

}  // namespace

// --- 6.2: the shore habitat -------------------------------------------------------------------------

// The water layer kept and shore(r) counted, one row-major scan (5, 6.2).
void MonstersSubsystem::prepare_shore(const StepContext& ctx) {
    const HistoryInputs& in = ctx.inputs();
    const std::vector<std::uint16_t>& region = *in.region_layer.get_if<std::uint16_t>();  // checked by prepare
    water_ = *in.water_layer.get_if<std::uint8_t>();
    shore_.assign(static_cast<std::size_t>(region_count_), 0);
    for (std::size_t i = 0; i < water_.size(); ++i) {
        const std::int64_t r = region[i];
        if (water_[i] == WATER_LAND && r >= 1 && r <= region_count_ && shore_cell(i)) {
            ++shore_[static_cast<std::size_t>(r - 1)];
        }
    }
}

// A land cell with a 4-neighbour inside the map that is lake (spec 0).
bool MonstersSubsystem::shore_cell(std::size_t c) const {
    const auto n = static_cast<std::size_t>(map_size_);
    const std::size_t x = c % n;
    const std::size_t y = c / n;
    return (y > 0 && water_[c - n] == WATER_LAKE) || (x > 0 && water_[c - 1] == WATER_LAKE) ||
           (x + 1 < n && water_[c + 1] == WATER_LAKE) || (y + 1 < n && water_[c + n] == WATER_LAKE);
}

// 6.2: H_k(r) >= max(1, habitat_min_k).
bool MonstersSubsystem::habitat_allows(std::size_t kind, std::int64_t region) const {
    const std::int64_t h = habitat_kind_[static_cast<std::size_t>(region - 1) * kinds_.size() + kind];
    return h >= std::max<std::int64_t>(1, kinds_[kind].habitat_min);
}

}  // namespace worldgen::history
