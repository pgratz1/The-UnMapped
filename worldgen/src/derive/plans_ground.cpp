// P6-08 6 (spec docs/specs/p6-08-settlement-plans.md): the ground at
// sub-cell points in map metres: the bilinear height, open water and the
// river test (L-P3: the channel of a water-1 cell within 7 x 7 cells, half
// widths of the 3D view's streams).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "worldgen/derive/plans.hpp"
#include "worldgen/geo/grid.hpp"
#include "worldgen/stages/elevation.hpp"

namespace worldgen::derive {

namespace {

std::size_t at(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept {
    return static_cast<std::size_t>(y * g.n + x);
}

std::int64_t clampi(std::int64_t v, std::int64_t n) noexcept {
    return std::clamp<std::int64_t>(v, 0, n - 1);
}

}  // namespace

std::int64_t plan_height_mm(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept {
    const std::int64_t x0 = plan_div(x - 8, 16), fx = plan_mod(x - 8, 16);
    const std::int64_t y0 = plan_div(y - 8, 16), fy = plan_mod(y - 8, 16);
    const auto h = [&g](std::int64_t cx, std::int64_t cy) {
        return worldgen::height_mm(std::int32_t{g.elevation[at(g, clampi(cx, g.n), clampi(cy, g.n))]});
    };
    const std::int64_t h00 = h(x0, y0), h10 = h(x0 + 1, y0), h01 = h(x0, y0 + 1), h11 = h(x0 + 1, y0 + 1);
    return plan_div(h00 * (16 - fx) * (16 - fy) + h10 * fx * (16 - fy) + h01 * (16 - fx) * fy + h11 * fx * fy, 256);
}

bool plan_open_water(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept {
    const std::int64_t side = 16 * g.n;
    if (x < 0 || y < 0 || x > side - 1 || y > side - 1) {
        return true;
    }
    const std::uint8_t w = g.water[at(g, clampi(plan_div(x, 16), g.n), clampi(plan_div(y, 16), g.n))];
    return w == 2U || w == 3U;
}

namespace {

// The channel of cell (xx, yy) when it is a river cell (water 1) on the map.
bool channel_at(const PlanGround& g, std::int64_t xx, std::int64_t yy, PlanChannel& ch) noexcept {
    if (xx < 0 || yy < 0 || xx >= g.n || yy >= g.n || g.water[at(g, xx, yy)] != 1U) {
        return false;
    }
    const std::int64_t cls = std::clamp<std::int64_t>(g.river[at(g, xx, yy)], 1, 11);
    ch.hw = g.river_hw[static_cast<std::size_t>(cls - 1)];
    ch.a = PlanVec{16 * xx + 8, 16 * yy + 8};
    ch.b = ch.a;
    const std::uint8_t d = g.flow_dir[at(g, xx, yy)];
    if (d < 8U) {
        const std::int64_t bx = xx + geo::D8_DX[d], by = yy + geo::D8_DY[d];
        if (bx >= 0 && by >= 0 && bx < g.n && by < g.n) {
            ch.b = PlanVec{16 * bx + 8, 16 * by + 8};
        }
    }
    return true;
}

}  // namespace

void plan_river_channels(const PlanGround& g, std::int64_t cx, std::int64_t cy, std::vector<PlanChannel>& out) {
    out.clear();
    PlanChannel ch;
    for (std::int64_t yy = cy - 3; yy <= cy + 3; ++yy) {
        for (std::int64_t xx = cx - 3; xx <= cx + 3; ++xx) {
            if (channel_at(g, xx, yy, ch)) {
                out.push_back(ch);
            }
        }
    }
}

bool plan_on_channel(const PlanChannel& ch, std::int64_t x, std::int64_t y) noexcept {
    const PlanVec p{x, y};
    const PlanVec ab = ch.b - ch.a, ap = p - ch.a;
    const std::int64_t l2 = plan_len2(ab);
    if (l2 == 0) {
        return plan_len2(ap) * 1000000 <= ch.hw * ch.hw;
    }
    const std::int64_t t = ap.x * ab.x + ap.y * ab.y;
    std::int64_t d2m = 0;
    if (t <= 0) {
        d2m = plan_len2(ap) * l2;
    } else if (t >= l2) {
        d2m = plan_len2(p - ch.b) * l2;
    } else {
        const std::int64_t c = plan_cross(ap, ab);
        d2m = c * c;
    }
    return d2m * 1000000 <= ch.hw * ch.hw * l2;
}

bool plan_river(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept {
    const std::int64_t cx = plan_div(x, 16), cy = plan_div(y, 16);
    PlanChannel ch;
    for (std::int64_t yy = cy - 3; yy <= cy + 3; ++yy) {
        for (std::int64_t xx = cx - 3; xx <= cx + 3; ++xx) {
            if (channel_at(g, xx, yy, ch) && plan_on_channel(ch, x, y)) {
                return true;
            }
        }
    }
    return false;
}

bool plan_wet(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept {
    return plan_open_water(g, x, y) || plan_river(g, x, y);
}

}  // namespace worldgen::derive
