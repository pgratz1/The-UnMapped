#include "viewer/route_strokes.hpp"

#include <algorithm>
#include <cstddef>

namespace unmapped {

namespace {

void set_box(RouteGeometry& g) {
    if (g.x.empty()) {
        return;
    }
    g.x0 = *std::min_element(g.x.begin(), g.x.end());
    g.x1 = *std::max_element(g.x.begin(), g.x.end());
    g.y0 = *std::min_element(g.y.begin(), g.y.end());
    g.y1 = *std::max_element(g.y.begin(), g.y.end());
}

// One pass of Chaikin's corner cutting, the ends kept: each segment (a, b)
// gives the points at 1/4 and 3/4 of it, which take a's and b's flags.
void chaikin(RouteGeometry& g) {
    const std::size_t n = g.x.size();
    if (n < 3) {
        return;
    }
    RouteGeometry out;
    out.x.reserve(2 * n);
    out.y.reserve(2 * n);
    out.wet.reserve(2 * n);
    out.x.push_back(g.x.front());
    out.y.push_back(g.y.front());
    out.wet.push_back(g.wet.front());
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const float ax = g.x[i], ay = g.y[i], bx = g.x[i + 1], by = g.y[i + 1];
        if (i > 0) {
            out.x.push_back(0.75F * ax + 0.25F * bx);
            out.y.push_back(0.75F * ay + 0.25F * by);
            out.wet.push_back(g.wet[i]);
        }
        if (i + 2 < n) {
            out.x.push_back(0.25F * ax + 0.75F * bx);
            out.y.push_back(0.25F * ay + 0.75F * by);
            out.wet.push_back(g.wet[i + 1]);
        }
    }
    out.x.push_back(g.x.back());
    out.y.push_back(g.y.back());
    out.wet.push_back(g.wet.back());
    g = std::move(out);
}

}  // namespace

std::shared_ptr<const RouteGeometry> smooth_route(std::span<const std::int32_t> cells, std::int32_t n,
                                                  std::span<const std::uint8_t> water) {
    auto g = std::make_shared<RouteGeometry>();
    if (n <= 0) {
        return g;
    }
    g->x.reserve(cells.size());
    g->y.reserve(cells.size());
    g->wet.reserve(cells.size());
    for (const std::int32_t c : cells) {
        const float x = static_cast<float>(c % n) + 0.5F;
        const float y = static_cast<float>(c / n) + 0.5F;
        if (!g->x.empty() && g->x.back() == x && g->y.back() == y) {
            continue;  // a repeated cell adds nothing
        }
        g->x.push_back(x);
        g->y.push_back(y);
        const auto at = static_cast<std::size_t>(c);
        g->wet.push_back(at < water.size() && water[at] != 0U ? 1U : 0U);
    }
    chaikin(*g);
    chaikin(*g);
    set_box(*g);
    return g;
}

std::shared_ptr<const RouteGeometry> route_point(std::int32_t cell, std::int32_t n) {
    auto g = std::make_shared<RouteGeometry>();
    if (n > 0) {
        g->x.push_back(static_cast<float>(cell % n) + 0.5F);
        g->y.push_back(static_cast<float>(cell / n) + 0.5F);
        g->wet.push_back(1U);
        set_box(*g);
    }
    return g;
}

}  // namespace unmapped
