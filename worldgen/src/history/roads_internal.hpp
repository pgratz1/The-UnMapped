#pragma once

// Helpers shared by roads.cpp and roads_sea.cpp (P6-02). Not public API.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "worldgen/history/engine.hpp"

namespace worldgen::history::roads_detail {

// 3.2: the streams of 10.1, index into RoadsSubsystem::keys_.
enum RoadsStream : std::size_t { BUILD = 0, HARBOUR, VOYAGE };

// The ids of every standing visible settlement owned by civ, ascending.
[[nodiscard]] std::vector<std::int64_t> towns_of(const StepContext& context, std::int64_t civ);
// a < b ordered pair key.
[[nodiscard]] inline std::pair<std::int64_t, std::int64_t> pair_key(std::int64_t a, std::int64_t b) noexcept {
    return a < b ? std::pair<std::int64_t, std::int64_t>{a, b} : std::pair<std::int64_t, std::int64_t>{b, a};
}

}  // namespace worldgen::history::roads_detail
