#include "viewer/smooth_map.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "worldgen/db/layer_blob.hpp"
#include "worldgen/inspect/map_lines.hpp"
#include "worldgen/inspect/markers.hpp"

namespace unmapped {

void smooth_classes(SmoothMap& map, const worldgen::db::LayerGrid& elevation, const worldgen::db::LayerGrid* water,
                    const worldgen::db::LayerGrid* region) {
    const auto* e = elevation.get_if<std::int16_t>();
    const auto* w = water != nullptr ? water->get_if<std::uint8_t>() : nullptr;
    const auto* r = region != nullptr ? region->get_if<std::uint16_t>() : nullptr;
    const std::size_t n = std::size_t{elevation.width} * elevation.height;
    if (e == nullptr || e->size() != n || (water != nullptr && (w == nullptr || w->size() != n)) ||
        (region != nullptr && (r == nullptr || r->size() != n))) {
        map.kind.clear();
        map.region.clear();
        return;
    }
    map.kind.assign(n, SmoothMap::KIND_LAND);
    map.region.assign(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        if (w != nullptr && (*w)[i] == 2U) {
            map.kind[i] = SmoothMap::KIND_LAKE;
        } else if ((*e)[i] < 0) {
            map.kind[i] = SmoothMap::KIND_SEA;
        }
        if (r != nullptr) {
            map.region[i] = (*r)[i];
        }
    }
}

void smooth_holders(SmoothMap& map, std::span<const std::int64_t> holders, std::span<const std::int64_t> overlords) {
    const std::size_t n = map.region.size();
    map.holder.assign(n, 0);
    map.group.assign(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint16_t v = map.region[i];
        const std::int64_t h = v < holders.size() ? holders[v] : 0;
        if (h <= 0) {
            continue;
        }
        const std::int64_t o = static_cast<std::size_t>(h) < overlords.size() ? overlords[static_cast<std::size_t>(h)] : 0;
        map.holder[i] = static_cast<std::uint16_t>(h & 0xFFFF);
        map.group[i] = static_cast<std::uint16_t>((o > 0 ? o : h) & 0xFFFF);
    }
}

std::vector<RiverStroke> river_strokes(const worldgen::db::LayerGrid& water, const worldgen::db::LayerGrid& river,
                                       const worldgen::db::LayerGrid& flow_dir) {
    std::vector<RiverStroke> out;
    if (worldgen::inspect::river_chains_problem(water, river, flow_dir)) {
        return out;
    }
    const auto n = static_cast<std::int32_t>(water.width);
    std::vector<std::int32_t> run;
    for (const worldgen::inspect::RiverChain& chain : worldgen::inspect::river_chains(water, river, flow_dir)) {
        std::size_t start = 0;
        while (start + 1 < chain.cells.size()) {
            std::size_t end = start + 1;  // the run is [start, end], end the first cell of another class or the last
            while (end + 1 < chain.cells.size() && chain.classes[end] == chain.classes[start]) {
                ++end;
            }
            run.assign(chain.cells.begin() + static_cast<std::ptrdiff_t>(start),
                       chain.cells.begin() + static_cast<std::ptrdiff_t>(end) + 1);
            out.push_back({chain.classes[start], smooth_route(run, n, {})});
            start = end;
        }
    }
    return out;
}

float river_width_px(std::uint8_t river_class) noexcept {
    switch (river_class) {
        case 0:
        case 1:
        case 2: return 2.0F;
        case 3: return 2.5F;
        case 4: return 3.0F;
        case 5: return 3.5F;
        default: return 4.0F;
    }
}

float line_growth(double zoom) noexcept {
    if (!(zoom > 2.0)) {
        return 0.0F;
    }
    return static_cast<float>(std::clamp(std::log2(zoom / 2.0) / 5.0, 0.0, 1.0));
}

float river_width_px(std::uint8_t river_class, double zoom) noexcept {
    return river_width_px(river_class) * (1.0F + line_growth(zoom));
}

std::vector<std::uint8_t> smooth_mark_tints(std::span<const std::uint32_t> cells, std::span<const std::uint8_t> tints,
                                            std::uint32_t side) {
    std::vector<std::uint8_t> out(cells.size() * 4U, 0);
    if (side == 0 || tints.size() != cells.size() * 4U) {
        return out;
    }
    const std::size_t count = std::size_t{side} * side;
    // The mark entry of each cell, -1 none.
    std::vector<std::int32_t> at(count, -1);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (cells[i] < count) {
            at[cells[i]] = static_cast<std::int32_t>(i);
        }
    }
    const auto same = [&](std::size_t i, std::int64_t x, std::int64_t y) {
        if (x < 0 || y < 0 || x >= side || y >= side) {
            return false;
        }
        const std::int32_t j = at[static_cast<std::size_t>(y) * side + static_cast<std::size_t>(x)];
        // One patch: the same kind and age (the ring byte is no edge).
        return j >= 0 && std::equal(tints.begin() + static_cast<std::ptrdiff_t>(i * 4U),
                                    tints.begin() + static_cast<std::ptrdiff_t>(i * 4U + 2U),
                                    tints.begin() + static_cast<std::ptrdiff_t>(j) * 4);
    };
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const std::uint32_t c = cells[i];
        const auto x = static_cast<std::int64_t>(c % side);
        const auto y = static_cast<std::int64_t>(c / side);
        // Chebyshev distance to the patch's edge: 1, 2 or 3 (3 or more).
        int d = 3;
        for (int r = 1; r <= 2 && d == 3; ++r) {
            for (std::int64_t dy = -r; dy <= r && d == 3; ++dy) {
                for (std::int64_t dx = -r; dx <= r; ++dx) {
                    if ((dx == -r || dx == r || dy == -r || dy == r) && !same(i, x + dx, y + dy)) {
                        d = r;
                        break;
                    }
                }
            }
        }
        const std::uint32_t hash = (c * 2654435761U) ^ (c >> 7U) * 40503U;
        const std::uint32_t jitter = (hash >> 27U) & 3U;  // 0 to 3
        // Edge cells 1/6 to 4/6, the next ring 3/6 to 6/6, the inside whole.
        const std::uint32_t sixths = d == 3 ? 6U : std::min<std::uint32_t>(6U, static_cast<std::uint32_t>(2 * d - 1) + jitter);
        // P6-06a 15.1: the library's colour and fill weight (8/16, old 4/16;
        // the corrupted wood 9/16, old 5/16); the ring is a line of its own.
        const std::uint8_t* t = tints.data() + i * 4U;
        const int kind = t[0];
        const worldgen::inspect::Rgb colour = worldgen::inspect::land_mark_colour(kind);
        const std::uint32_t r = colour.r, g = colour.g, b = colour.b;
        const std::uint32_t sixteenths = worldgen::inspect::land_mark_fill(kind, t[1] != 0U);
        out[i * 4U] = static_cast<std::uint8_t>(r);
        out[i * 4U + 1U] = static_cast<std::uint8_t>(g);
        out[i * 4U + 2U] = static_cast<std::uint8_t>(b);
        out[i * 4U + 3U] = static_cast<std::uint8_t>(std::min<std::uint32_t>(255U, sixteenths * 255U * sixths / 96U));
    }
    return out;
}

}  // namespace unmapped
