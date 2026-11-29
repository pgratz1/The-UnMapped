#include "terrain/pick.hpp"

#include <algorithm>
#include <cmath>

namespace unmapped::terrain {

namespace {

std::array<double, 3> at_t(const PickRay& r, double t) {
    return {r.origin[0] + r.dir[0] * t, r.origin[1] + r.dir[1] * t, r.origin[2] + r.dir[2] * t};
}

}  // namespace

std::optional<double> pick_ground(const PickRay& ray, const std::function<double(double, double)>& ground, double max_t) {
    auto below = [&](double t) {
        const auto p = at_t(ray, t);
        return p[1] <= ground(p[0], p[2]);
    };
    if (below(0.0)) {
        return 0.0;
    }
    double prev = 0.0;
    for (double t = PICK_STEP_M; t <= max_t + PICK_STEP_M; t += PICK_STEP_M) {
        const double tt = std::min(t, max_t);
        if (below(tt)) {
            double lo = prev;
            double hi = tt;
            while (hi - lo > 0.01) {
                const double mid = 0.5 * (lo + hi);
                (below(mid) ? hi : lo) = mid;
            }
            return hi;
        }
        prev = tt;
        if (tt >= max_t) {
            break;
        }
    }
    return std::nullopt;
}

std::optional<double> ray_cylinder(const PickRay& ray, const PickCylinder& c) {
    const double ox = ray.origin[0] - c.x;
    const double oz = ray.origin[2] - c.z;
    const double dx = ray.dir[0];
    const double dz = ray.dir[2];
    const double r2 = c.radius * c.radius;
    auto inside_y = [&](double t) {
        const double y = ray.origin[1] + ray.dir[1] * t;
        return y >= c.y0 && y <= c.y1;
    };
    auto inside_xz = [&](double t) {
        const double x = ox + dx * t;
        const double z = oz + dz * t;
        return x * x + z * z <= r2;
    };
    if (inside_xz(0.0) && inside_y(0.0)) {
        return 0.0;
    }
    std::optional<double> best;
    auto take = [&best](double t) {
        if (t >= 0.0 && (!best || t < *best)) {
            best = t;
        }
    };
    // The side.
    const double a = dx * dx + dz * dz;
    if (a > 1e-12) {
        const double b = 2.0 * (ox * dx + oz * dz);
        const double cc = ox * ox + oz * oz - r2;
        const double disc = b * b - 4.0 * a * cc;
        if (disc >= 0.0) {
            const double s = std::sqrt(disc);
            for (const double t : {(-b - s) / (2.0 * a), (-b + s) / (2.0 * a)}) {
                if (t >= 0.0 && inside_y(t)) {
                    take(t);
                }
            }
        }
    }
    // The caps.
    if (std::fabs(ray.dir[1]) > 1e-12) {
        for (const double y : {c.y0, c.y1}) {
            const double t = (y - ray.origin[1]) / ray.dir[1];
            if (t >= 0.0 && inside_xz(t)) {
                take(t);
            }
        }
    }
    return best;
}

std::optional<PickHit> pick_first(const PickRay& ray, std::span<const PickCylinder> items, double max_t) {
    std::optional<PickHit> best;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::optional<double> t = ray_cylinder(ray, items[i]);
        if (t && *t <= max_t && (!best || *t < best->t)) {
            best = PickHit{i, *t};
        }
    }
    return best;
}

const char* ground_type_word(int id) noexcept {
    static constexpr const char* WORDS[17] = {"unknown", "grassland", "forest floor", "carr",  "marsh", "fen",
                                              "steppe",  "heath",     "moor",         "scree", "waste", "rock",
                                              "snow",    "water",     "shore",        "pale rock", "brown rock"};
    return id >= 0 && id < 17 ? WORDS[id] : "unknown";
}

MouseState mouse_start(bool interactive, bool focused) noexcept { return MouseState{interactive && focused, false}; }

MouseState mouse_next(MouseState s, MouseEvent e, bool interactive) noexcept {
    if (!interactive) {
        return MouseState{};
    }
    switch (e) {
        case MouseEvent::focus_in:
            return MouseState{!s.pointing, s.pointing};
        case MouseEvent::focus_out:
        case MouseEvent::escape:
            return MouseState{};
        case MouseEvent::left_click:
            return s.pointing ? s : MouseState{true, false};
        case MouseEvent::right_down:
            return MouseState{false, true};
        case MouseEvent::right_up:
            return s.pointing ? MouseState{true, false} : s;
    }
    return s;
}

bool click_picks(MouseState s) noexcept { return s.pointing; }

}  // namespace unmapped::terrain
