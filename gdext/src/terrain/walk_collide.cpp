#include "terrain/walk_collide.hpp"

#include <algorithm>
#include <cmath>

namespace unmapped::terrain {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double TWO_PI = 2.0 * PI;

// The footprint's radius in the direction of (dx, dz) (footprint_covers' interpolation).
double footprint_radius(const Shape& s, double dx, double dz) noexcept {
    const double step = TWO_PI / 16.0;
    const double t = (std::atan2(dz, dx) + PI) / step - 0.5;
    const double fl = std::floor(t);
    const double w = t - fl;
    const int k0 = (static_cast<int>(fl) % 16 + 16) % 16;
    const int k1 = (k0 + 1) % 16;
    return (1.0 - w) * s.fr[static_cast<std::size_t>(k0)] + w * s.fr[static_cast<std::size_t>(k1)];
}

struct Local {
    double u = 0.0;
    double v = 0.0;
};
Local rect_local(const Shape& s, WalkVec2 q) noexcept {
    const double dx = q.x - s.x, dz = q.z - s.z;
    return {dx * s.ux + dz * s.uz, -dx * s.uz + dz * s.ux};
}

}  // namespace

const char* obstacle_word(ObstacleWhat what) noexcept {
    switch (what) {
        case ObstacleWhat::tree:
            return "tree";
        case ObstacleWhat::boulder:
            return "boulder";
        case ObstacleWhat::rock:
            return "rock";
    }
    return "tree";
}

Shape Shape::circle(double x, double z, double r, ObstacleWhat what) {
    Shape s;
    s.kind = Kind::circle;
    s.what = what;
    s.x = s.ox = x;
    s.z = s.oz = z;
    s.r = r;
    return s;
}

Shape Shape::footprint(double x, double z, const std::array<double, 16>& radii, ObstacleWhat what) {
    Shape s;
    s.kind = Kind::footprint;
    s.what = what;
    s.x = s.ox = x;
    s.z = s.oz = z;
    s.fr = radii;
    s.r = 0.0;
    for (const double r : radii) {
        s.r = std::max(s.r, r);
    }
    return s;
}

Shape Shape::rect(double x, double z, double ux, double uz, double hu, double hv, ObstacleWhat what) {
    Shape s;
    s.kind = Kind::rect;
    s.what = what;
    s.x = s.ox = x;
    s.z = s.oz = z;
    const double len = std::hypot(ux, uz);
    s.ux = len > 0.0 ? ux / len : 1.0;
    s.uz = len > 0.0 ? uz / len : 0.0;
    s.hu = hu;
    s.hv = hv;
    return s;
}

double Shape::bound_r() const noexcept {
    return kind == Kind::rect ? std::hypot(hu, hv) : r;
}

bool inside(const Shape& s, WalkVec2 q) noexcept {
    switch (s.kind) {
        case Shape::Kind::circle: {
            const double dx = q.x - s.x, dz = q.z - s.z;
            const double R = s.r + PLAYER_R;
            return dx * dx + dz * dz < R * R;
        }
        case Shape::Kind::footprint: {
            const double dx = q.x - s.x, dz = q.z - s.z;
            const double d = std::hypot(dx, dz);
            if (s.r <= 0.0 || d >= s.r + PLAYER_R) {
                return false;
            }
            const double rr = footprint_radius(s, dx, dz);
            return rr > 0.0 && d < rr + PLAYER_R;
        }
        case Shape::Kind::rect: {
            const Local l = rect_local(s, q);
            return std::abs(l.u) < s.hu + PLAYER_R && std::abs(l.v) < s.hv + PLAYER_R;
        }
    }
    return false;
}

WalkVec2 push_out(const Shape& s, WalkVec2 q) noexcept {
    if (s.kind == Shape::Kind::rect) {
        const Local l = rect_local(s, q);
        const double pu = s.hu + PLAYER_R - std::abs(l.u);
        const double pv = s.hv + PLAYER_R - std::abs(l.v);
        double u = l.u, v = l.v;
        if (pu <= pv) {
            u = (l.u < 0.0 ? -1.0 : 1.0) * (s.hu + PLAYER_R + PUSH_EPS_M);
        } else {
            v = (l.v < 0.0 ? -1.0 : 1.0) * (s.hv + PLAYER_R + PUSH_EPS_M);
        }
        return {s.x + u * s.ux - v * s.uz, s.z + u * s.uz + v * s.ux};
    }
    double dx = q.x - s.x, dz = q.z - s.z;
    double d = std::hypot(dx, dz);
    if (d < 1e-9) {
        dx = 0.0;
        dz = -1.0;  // at the centre: towards -Z
        d = 1.0;
    }
    dx /= d;
    dz /= d;
    const double r = s.kind == Shape::Kind::circle ? s.r : footprint_radius(s, dx, dz);
    const double to = r + PLAYER_R + PUSH_EPS_M;
    return {s.x + dx * to, s.z + dz * to};
}

double outline_distance(const Shape& s, WalkVec2 q) noexcept {
    if (s.kind == Shape::Kind::rect) {
        const Local l = rect_local(s, q);
        const double du = std::abs(l.u) - s.hu, dv = std::abs(l.v) - s.hv;
        if (du > 0.0 && dv > 0.0) {
            return std::hypot(du, dv);
        }
        return std::max(du, dv);
    }
    const double dx = q.x - s.x, dz = q.z - s.z;
    const double d = std::hypot(dx, dz);
    const double r = s.kind == Shape::Kind::circle ? s.r : footprint_radius(s, d > 1e-9 ? dx : 0.0, d > 1e-9 ? dz : -1.0);
    return d - r;
}

bool shape_meets_square(const Shape& s, double x0, double z0, double side) noexcept {
    const double cx = std::clamp(s.x, x0, x0 + side);
    const double cz = std::clamp(s.z, z0, z0 + side);
    const double reach = s.bound_r() + PLAYER_R + CELL_LIST_MARGIN_M;
    const double dx = s.x - cx, dz = s.z - cz;
    return dx * dx + dz * dz <= reach * reach;
}

std::vector<Shape> cell_list(std::span<const Shape> shapes, double x0, double z0, double side) {
    std::vector<Shape> out;
    for (const Shape& s : shapes) {
        if (shape_meets_square(s, x0, z0, side)) {
            out.push_back(s);
        }
    }
    return out;
}

bool tree_kind_blocks(int kind) noexcept { return kind == 0 || kind == 1 || kind == 4; }

bool boulder_blocks(double diameter) noexcept { return diameter >= BOULDER_BLOCK_D_M - 1e-6; }

bool crag_blocks(int cls, double top, double ground) noexcept {
    // Classes 0 large and 1 medium (crags.hpp CRAG_LARGE, CRAG_MEDIUM).
    return (cls == 0 || cls == 1) && top - ground >= STEP_UP_M - 1e-6;
}

const Shape* shape_holding(const CollideWorld& w, WalkVec2 q) {
    if (!w.shapes_at) {
        return nullptr;
    }
    const std::vector<Shape>* list = w.shapes_at(q.x, q.z);
    if (list == nullptr) {
        return nullptr;
    }
    for (const Shape& s : *list) {
        if (inside(s, q)) {
            return &s;
        }
    }
    return nullptr;
}

bool free_at(const CollideWorld& w, WalkVec2 q) { return shape_holding(w, q) == nullptr; }

ResolveResult resolve(const CollideWorld& w, WalkVec2 p, WalkVec2 q, double f) {
    const double dx = q.x - p.x, dz = q.z - p.z;
    const double want = std::hypot(dx, dz);
    const WalkVec2 ax{p.x + dx, p.z};
    const WalkVec2 az{p.x, p.z + dz};
    const bool x_first = std::abs(dx) >= std::abs(dz);
    const std::array<WalkVec2, 3> tries = {q, x_first ? ax : az, x_first ? az : ax};
    for (const WalkVec2 t : tries) {
        WalkVec2 c = t;
        if (w.shapes_at) {
            for (int rep = 0; rep < 4; ++rep) {
                const std::vector<Shape>* list = w.shapes_at(c.x, c.z);
                if (list == nullptr) {
                    break;
                }
                bool moved = false;
                for (const Shape& s : *list) {
                    if (inside(s, c)) {
                        c = push_out(s, c);
                        moved = true;
                    }
                }
                if (!moved) {
                    break;
                }
            }
        }
        if (!free_at(w, c)) {
            continue;
        }
        if (w.support && w.support(c.x, c.z) - f > STEP_UP_M) {
            continue;
        }
        ResolveResult r;
        r.p = c;
        r.shortened = want > 0.0 && std::hypot(c.x - p.x, c.z - p.z) < 0.5 * want;
        return r;
    }
    ResolveResult r;
    if (free_at(w, p)) {
        r.p = p;
        r.shortened = want > 0.0;
        return r;
    }
    const FreeResult nf = nearest_free(w, p);
    r.p = nf.p;
    r.shortened = true;
    r.escaped = true;
    return r;
}

WalkVec2 free_direction(int k) noexcept {
    const double a = static_cast<double>(k) * TWO_PI / static_cast<double>(FREE_DIRS);
    return {std::sin(a), -std::cos(a)};
}

FreeResult nearest_free(const CollideWorld& w, WalkVec2 p) {
    FreeResult out;
    out.p = p;
    const Shape* held = shape_holding(w, p);
    if (held == nullptr) {
        return out;
    }
    out.from = held->what;
    const double s0 = w.support ? w.support(p.x, p.z) : 0.0;
    for (int k = 1; k <= FREE_RINGS; ++k) {
        const double dist = FREE_RING_M * static_cast<double>(k);
        for (int d = 0; d < FREE_DIRS; ++d) {
            const WalkVec2 dir = free_direction(d);
            const WalkVec2 c{p.x + dir.x * dist, p.z + dir.z * dist};
            if (!free_at(w, c)) {
                continue;
            }
            if (w.support && w.support(c.x, c.z) - s0 > STEP_UP_M) {
                continue;
            }
            out.p = c;
            out.moved = dist;
            return out;
        }
    }
    out.found = false;
    return out;
}

TrunkCircles trunk_circles(std::span<const std::array<float, 3>> feet, std::span<const int> counts, float trunk_r) {
    TrunkCircles out;
    std::vector<int> runs(counts.begin(), counts.end());
    if (runs.empty() && !feet.empty()) {
        runs.push_back(static_cast<int>(feet.size()));
    }
    std::size_t at = 0;
    for (const int n : runs) {
        if (n <= 0 || at + static_cast<std::size_t>(n) > feet.size()) {
            break;
        }
        const std::span<const std::array<float, 3>> stem = feet.subspan(at, static_cast<std::size_t>(n));
        at += static_cast<std::size_t>(n);
        TrunkCircle c;
        for (const auto& p : stem) {
            c.x += static_cast<double>(p[0]);
            c.y += static_cast<double>(p[1]);
            c.z += static_cast<double>(p[2]);
        }
        c.x /= static_cast<double>(n);
        c.y /= static_cast<double>(n);
        c.z /= static_cast<double>(n);
        double r = static_cast<double>(trunk_r);
        if (!(r > 0.0)) {
            std::vector<double> d;
            d.reserve(stem.size());
            for (const auto& p : stem) {
                d.push_back(std::hypot(static_cast<double>(p[0]) - c.x, static_cast<double>(p[2]) - c.z));
            }
            std::sort(d.begin(), d.end());
            const double median = d.size() % 2 == 1 ? d[d.size() / 2] : 0.5 * (d[d.size() / 2 - 1] + d[d.size() / 2]);
            r = STEM_MEDIAN_SHARE * median;
        }
        c.r = std::clamp(r, STEM_R_MIN_M, STEM_R_MAX_M);
        out.push_back(c);
    }
    return out;
}

void place_trunk_circles(const TrunkCircles& circles, const float* f, double ox, double oz, std::vector<Shape>& out) {
    const auto d = [f](int i) { return static_cast<double>(f[i]); };
    const double scale = std::max(std::hypot(d(0), d(8)), std::hypot(d(2), d(10)));
    for (const TrunkCircle& c : circles) {
        const double X = d(0) * c.x + d(1) * c.y + d(2) * c.z + d(3);
        const double Z = d(8) * c.x + d(9) * c.y + d(10) * c.z + d(11);
        Shape s = Shape::circle(X, Z, c.r * scale, ObstacleWhat::tree);
        s.ox = ox;
        s.oz = oz;
        out.push_back(s);
    }
}

}  // namespace unmapped::terrain
