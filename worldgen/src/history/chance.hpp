#pragma once

// The chance tests of P3-05 3.3 shared by the history subsystems (FA-04 10
// item 2, closing FA-03a's audit A1): chance_scaled(u, p, scale) is true with
// probability min(1, p / scale) by the draw u; chance_pm is per mille,
// chance_ppm per million. One formula, formerly copied into peoples.cpp,
// monsters_deep.cpp and guilds.cpp; the move changes no world byte. Not a
// public header.

#include <algorithm>
#include <cstdint>

#include "worldgen/core/checked.hpp"
#include "worldgen/core/fx.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::history::chance_detail {

inline bool chance_scaled(std::uint64_t u, std::int64_t p, std::int64_t scale) {
    constexpr std::int64_t one_raw = std::int64_t{1} << 32;
    const std::int64_t raw = std::min(one_raw, floor_div(checked_mul(std::max<std::int64_t>(0, p), one_raw), scale));
    return chance(u, Fx::from_raw(raw));
}

inline bool chance_pm(std::uint64_t u, std::int64_t p) {
    return chance_scaled(u, p, 1000);
}

inline bool chance_ppm(std::uint64_t u, std::int64_t p) {
    return chance_scaled(u, p, 1000000);
}

}  // namespace worldgen::history::chance_detail
