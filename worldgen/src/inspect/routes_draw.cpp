// P6-03 17: the routes of a year drawn in cells (draw_routes).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace worldgen::inspect {

namespace {

constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

[[noreturn]] void draw_fatal(const std::string& what) {
    throw FatalError("draw_markers: " + what);
}

}  // namespace

void draw_routes(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                 const RoadIndex& index, std::span<const std::uint8_t> water, std::int64_t year,
                 const MarkerOptions& options) {
    if (scale < MIN_RENDER_SCALE || scale > MAX_RENDER_SCALE) {
        draw_fatal("scale " + db::format_u64(scale) + " outside 1 to 16");
    }
    const std::uint64_t w = std::uint64_t{width} * scale;
    const std::uint64_t h = std::uint64_t{height} * scale;
    const bool overflow = w != 0 && h > (std::uint64_t{0xFFFFFFFFFFFFFFFFULL} / 3U) / w;
    if (overflow || w * h * 3U != static_cast<std::uint64_t>(rgb.size())) {
        draw_fatal("buffer of " + db::format_u64(rgb.size()) + " bytes, expected 3 x " + db::format_u64(w) + " x " +
                   db::format_u64(h));
    }
    if (index.rows().empty()) {
        return;
    }
    const std::uint64_t cells = std::uint64_t{width} * height;
    if (static_cast<std::uint64_t>(water.size()) != cells) {
        draw_fatal("water of " + db::format_u64(water.size()) + " cells, expected " + db::format_u64(cells));
    }
    const std::int64_t n = index.map_size();
    const auto plot = [&](std::int32_t c, Rgb colour) {
        const std::int64_t x = c % n, y = c / n;
        if (x < 0 || y < 0 || x >= std::int64_t{width} || y >= std::int64_t{height}) {
            return;
        }
        for (std::uint64_t dy = 0; dy < scale; ++dy) {
            for (std::uint64_t dx = 0; dx < scale; ++dx) {
                const std::uint64_t px = static_cast<std::uint64_t>(x) * scale + dx;
                const std::uint64_t py = static_cast<std::uint64_t>(y) * scale + dy;
                const std::size_t at = static_cast<std::size_t>((py * w + px) * 3U);
                rgb[at] = colour.r;
                rgb[at + 1] = colour.g;
                rgb[at + 2] = colour.b;
            }
        }
    };
    const std::vector<std::int64_t> in_force = index.in_force(year);
    // 1. old roads.
    if (options.old_roads) {
        for (const std::int64_t id : index.old_roads(year)) {
            for (const std::int32_t c : index.row(id)->cells) {
                plot(c, ROUTE_OLD_ROAD);
            }
        }
    }
    // 2. sea routes: dashes of four cells, gaps of two.
    if (options.sea_routes) {
        for (const std::int64_t id : in_force) {
            const RoadRow& r = *index.row(id);
            if (r.kind != 4) {
                continue;
            }
            for (std::size_t p = 0; p < r.cells.size(); ++p) {
                if (p % 6U < 4U) {
                    plot(r.cells[p], ROUTE_SEA);
                }
            }
        }
    }
    // 3. trails: every other cell.
    if (options.trails) {
        for (const std::int64_t id : in_force) {
            const RoadRow& r = *index.row(id);
            if (r.kind != 3) {
                continue;
            }
            for (std::size_t p = 0; p < r.cells.size(); p += 2U) {
                plot(r.cells[p], ROUTE_TRAIL);
            }
        }
    }
    // 4, 5. the casing on dry cells next to a road cell, then the core.
    if (options.roads) {
        std::vector<std::uint8_t> core(static_cast<std::size_t>(cells), 0U);
        std::vector<std::int32_t> list;
        for (const std::int64_t id : in_force) {
            const RoadRow& r = *index.row(id);
            if (r.kind != 1 && r.kind != 2) {
                continue;
            }
            for (const std::int32_t c : r.cells) {
                const std::int64_t x = c % n, y = c / n;
                if (x >= std::int64_t{width} || y >= std::int64_t{height}) {
                    continue;
                }
                const std::size_t i = static_cast<std::size_t>(y * std::int64_t{width} + x);
                if (core[i] == 0U) {
                    core[i] = 1U;
                    list.push_back(static_cast<std::int32_t>(i));
                }
            }
        }
        const std::int64_t W = width, H = height;
        for (const std::int32_t i : list) {
            const std::int64_t x = i % W, y = i / W;
            for (int d = 0; d < 8; ++d) {
                const std::int64_t nx = x + DX[d], ny = y + DY[d];
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) {
                    continue;
                }
                const std::size_t j = static_cast<std::size_t>(ny * W + nx);
                if (core[j] == 0U && water[j] == 0U) {
                    plot(static_cast<std::int32_t>(ny * n + nx), ROUTE_ROAD_EDGE);
                }
            }
        }
        for (const std::int32_t i : list) {
            plot(static_cast<std::int32_t>((i / W) * n + i % W), ROUTE_ROAD_CORE);
        }
    }
}

}  // namespace worldgen::inspect
