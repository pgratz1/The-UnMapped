#pragma once

// P6-08a: private parts of the stage creatures shared by its rules and its
// reader checks.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "derive/marks_internal.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/moods.hpp"

namespace worldgen::derive::creatures_detail {

// Floor division (b > 0).
[[nodiscard]] constexpr std::int64_t floor_div(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}

inline constexpr std::uint8_t WATER_DRY = 1U, WATER_RIVER = 2U, WATER_LAKE = 4U, WATER_SHORE = 8U, WATER_COAST = 16U;
inline constexpr std::uint8_t MOOD_ANY = 1U, MOOD_BIT_CORRUPTED = 2U, MOOD_BIT_ENCHANTED = 4U, MOOD_BIT_HALLOWED = 8U,
                              MOOD_BIT_CORE = 16U, MOOD_BIT_RING = 32U, MOOD_BIT_GROVE = 64U, MOOD_BIT_SPRING = 128U;

// Calls f(cell index, x, y) for every cell a mood row covers (4.7), in
// ascending cell index.
template <class F>
void for_cover(const CreaturesInput& in, const db::LandMoodTableRow& m, F&& f) {
    const std::int32_t n = in.n;
    std::int64_t x0 = 0, x1 = n - 1, y0 = 0, y1 = n - 1;
    if (m.radius > 0) {
        x0 = std::max<std::int64_t>(0, m.x - m.radius);
        x1 = std::min<std::int64_t>(n - 1, m.x + m.radius);
        y0 = std::max<std::int64_t>(0, m.y - m.radius);
        y1 = std::min<std::int64_t>(n - 1, m.y + m.radius);
    } else {
        const db::RegionRow* r = marks_detail::by_id(in.regions, m.region);
        if (r == nullptr) {
            return;
        }
        x0 = std::max<std::int64_t>(0, r->x_min);
        x1 = std::min<std::int64_t>(n - 1, r->x_max);
        y0 = std::max<std::int64_t>(0, r->y_min);
        y1 = std::min<std::int64_t>(n - 1, r->y_max);
    }
    static const std::vector<std::uint8_t> none;
    for (std::int64_t y = y0; y <= y1; ++y) {
        for (std::int64_t x = x0; x <= x1; ++x) {
            const auto xi = static_cast<std::int32_t>(x), yi = static_cast<std::int32_t>(y);
            if (m.radius > 0 ? land_mood_covers(m, xi, yi, {}, {}, none, n)
                             : land_mood_covers(m, xi, yi, in.region_layer, in.biome_layer, in.woodland, n)) {
                f(static_cast<std::size_t>(y * n + x), xi, yi);
            }
        }
    }
}

// Per-cell facts read by the cell filters (10.2, 10.3).
struct CellFacts {
    CellFacts(const CreaturesInput& in, const CreaturesTuning& t);
    std::int32_t n = 0;
    std::vector<std::uint8_t> clear;       // 1 a clear cell (2)
    std::vector<std::int32_t> height_m;    // h_m(c)
    std::vector<std::uint8_t> rock;        // 0 not a rock cell, else character + 1
    std::vector<std::uint8_t> water_bits;  // WATER_*
    std::vector<std::uint8_t> mood_bits;   // MOOD_* holding at E
};

// The facts of one anchor at a site (5).
struct AnchorFacts {
    std::int64_t anchor = 0, god = 0, strength = 0, event = 0, ref = 0, profane = 0;
};

[[nodiscard]] bool cell_matches(const CellFacts& f, const CreaturesInput& in, const db::CreatureRuleTableRow& r,
                                std::size_t c);
[[nodiscard]] bool site_matches(const db::CreatureRuleTableRow& r, const AnchorFacts& a, std::int64_t god_camp,
                                bool has_god, std::int64_t prize_mask);

}  // namespace worldgen::derive::creatures_detail
