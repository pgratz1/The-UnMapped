// P6-03 17: the routes of a year drawn in cells (draw_routes).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace worldgen::inspect {

namespace {

constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr int FERRY_TRACE = static_cast<int>(derive::TRACE_FERRY);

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
    // P6-06a 2.9: a crossing cell of a ferry road (trace 4): lake or sea.
    const auto is_crossing = [&water](const RoadRow& r, std::size_t local_cell) {
        return r.trace == FERRY_TRACE && water[local_cell] >= 2U;
    };
    const std::int64_t W = width, H = height;
    // The cell index in water / mask coordinates, -1 outside the image.
    const auto local = [&](std::int32_t c) -> std::int64_t {
        const std::int64_t x = c % n, y = c / n;
        return x < W && y < H ? y * W + x : -1;
    };
    // P6-06a 15.2: the crossing of a ferry road (trace 4): its water cells
    // in chain order, as (chain position, local cell, dash).
    struct CrossingCell {
        std::size_t p = 0;
        std::int64_t i = -1;
        bool dash = false;
    };
    const auto crossing_of = [&](const RoadRow& r) {
        std::vector<CrossingCell> out;
        if (r.trace != FERRY_TRACE) {
            return out;
        }
        for (std::size_t p = 0; p < r.cells.size(); ++p) {
            const std::int64_t i = local(r.cells[p]);
            if (i >= 0 && is_crossing(r, static_cast<std::size_t>(i))) {
                out.push_back({p, i, false});
            }
        }
        for (std::size_t k = 0; k < out.size(); ++k) {
            out[k].dash = ferry_dash_cell(k, out.size());
        }
        return out;
    };
    // A cased line: the case on the 8-neighbours of each listed cell that
    // are neither listed nor in the no-case set (on a dry neighbour `edge`;
    // on a water neighbour of a listed water cell `bridge_edge`, nothing
    // beside a dry one), then the core on every listed cell.
    std::vector<std::uint8_t> mask(static_cast<std::size_t>(cells), 0U);
    const auto cased = [&](const std::vector<std::int32_t>& list, const std::vector<std::int32_t>& no_case, Rgb core,
                           Rgb edge, Rgb bridge_edge) {
        for (const std::int32_t i : list) {
            mask[static_cast<std::size_t>(i)] = 1U;
        }
        for (const std::int32_t i : no_case) {
            mask[static_cast<std::size_t>(i)] = 1U;
        }
        for (const std::int32_t i : list) {
            const std::int64_t x = i % W, y = i / W;
            const bool wet = water[static_cast<std::size_t>(i)] != 0U;
            for (int d = 0; d < 8; ++d) {
                const std::int64_t nx = x + DX[d], ny = y + DY[d];
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) {
                    continue;
                }
                const std::size_t j = static_cast<std::size_t>(ny * W + nx);
                if (mask[j] != 0U) {
                    continue;
                }
                if (water[j] == 0U) {
                    plot(static_cast<std::int32_t>(ny * n + nx), edge);
                } else if (wet) {
                    plot(static_cast<std::int32_t>(ny * n + nx), bridge_edge);
                }
            }
        }
        for (const std::int32_t i : list) {
            plot(static_cast<std::int32_t>((i / W) * n + i % W), core);
            mask[static_cast<std::size_t>(i)] = 0U;
        }
        for (const std::int32_t i : no_case) {
            mask[static_cast<std::size_t>(i)] = 0U;
        }
    };
    // 1. old roads: dashes of four cells and gaps of two on land, solid on
    // water, each cased; an old ferry's crossing as its dash cells (P6-06a
    // 15.3), no case on any of its crossing cells.
    if (options.old_roads) {
        std::vector<std::int32_t> list;
        std::vector<std::int32_t> no_case;
        for (const std::int64_t id : index.old_roads(year)) {
            const RoadRow& r = *index.row(id);
            const std::vector<std::int32_t>& rc = r.cells;
            const std::vector<CrossingCell> crossing = crossing_of(r);
            std::size_t k = 0;
            for (std::size_t p = 0; p < rc.size(); ++p) {
                const std::int64_t i = local(rc[p]);
                if (k < crossing.size() && crossing[k].p == p) {
                    no_case.push_back(static_cast<std::int32_t>(i));
                    if (crossing[k].dash) {
                        list.push_back(static_cast<std::int32_t>(i));
                    }
                    ++k;
                    continue;
                }
                if (i >= 0 && (p % 6U < 4U || water[static_cast<std::size_t>(i)] != 0U)) {
                    list.push_back(static_cast<std::int32_t>(i));
                }
            }
        }
        cased(list, no_case, ROUTE_OLD_ROAD, ROUTE_OLD_ROAD_EDGE, ROUTE_OLD_ROAD_EDGE);
    }
    // 2. sea routes: dashes of four cells, gaps of two, and at each end a
    // solid line from the quay cell to its harbour glyph (SITE_GLYPH_OFFSET
    // cells south).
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
            if (!r.cells.empty()) {
                for (const std::int32_t end : {r.cells.front(), r.cells.back()}) {
                    for (std::int64_t k = 1; k < SITE_GLYPH_OFFSET; ++k) {
                        const std::int64_t y = end / n + k;
                        if (y < n) {
                            plot(static_cast<std::int32_t>(y * n + end % n), ROUTE_SEA);
                        }
                    }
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
    // 3a. P6-06a 15.2: the crossings of the ferry roads in force, their dash
    // cells as a cased road (no case on any crossing cell), ascending row id
    // then chain order, each cell once.
    if (options.roads) {
        std::vector<std::int32_t> list;
        std::vector<std::int32_t> no_case;
        std::vector<std::uint8_t> seen(static_cast<std::size_t>(cells), 0U);
        for (const std::int64_t id : in_force) {
            const RoadRow& r = *index.row(id);
            if ((r.kind != 1 && r.kind != 2) || r.trace != FERRY_TRACE) {
                continue;
            }
            for (const CrossingCell& c : crossing_of(r)) {
                no_case.push_back(static_cast<std::int32_t>(c.i));
                if (c.dash && seen[static_cast<std::size_t>(c.i)] == 0U) {
                    seen[static_cast<std::size_t>(c.i)] = 1U;
                    list.push_back(static_cast<std::int32_t>(c.i));
                }
            }
        }
        cased(list, no_case, ROUTE_ROAD_CORE, ROUTE_ROAD_EDGE, ROUTE_BRIDGE_EDGE);
    }
    // 4, 5. roads: the case (ROUTE_ROAD_EDGE on dry cells, ROUTE_BRIDGE_EDGE
    // on the water beside a road cell on water), then the core.
    if (options.roads) {
        std::vector<std::int32_t> list;
        std::vector<std::uint8_t> seen(static_cast<std::size_t>(cells), 0U);
        for (const std::int64_t id : in_force) {
            const RoadRow& r = *index.row(id);
            if (r.kind != 1 && r.kind != 2) {
                continue;
            }
            for (const std::int32_t c : r.cells) {
                const std::int64_t i = local(c);
                if (i >= 0 && is_crossing(r, static_cast<std::size_t>(i))) {
                    continue;  // P6-06a 2.9: a ferry road's land cells only
                }
                if (i >= 0 && seen[static_cast<std::size_t>(i)] == 0U) {
                    seen[static_cast<std::size_t>(i)] = 1U;
                    list.push_back(static_cast<std::int32_t>(i));
                }
            }
        }
        cased(list, {}, ROUTE_ROAD_CORE, ROUTE_ROAD_EDGE, ROUTE_BRIDGE_EDGE);
    }
}

}  // namespace worldgen::inspect
