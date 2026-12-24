#include "terrain/walk_collide.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <utility>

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
        case ObstacleWhat::marker:
            return "marker model";
        case ObstacleWhat::wood:
            return "stump or log";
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

bool inside(const Shape& s, WalkVec2 q) noexcept { return inside(s, q, body_everywhere()); }

namespace {

bool inside_2d(const Shape& s, WalkVec2 q, double R) noexcept {
    switch (s.kind) {
        case Shape::Kind::circle: {
            const double dx = q.x - s.x, dz = q.z - s.z;
            const double rr = s.r + R;
            return dx * dx + dz * dz < rr * rr;
        }
        case Shape::Kind::footprint: {
            const double dx = q.x - s.x, dz = q.z - s.z;
            const double d = std::hypot(dx, dz);
            if (s.r <= 0.0 || d >= s.r + R) {
                return false;
            }
            const double rr = footprint_radius(s, dx, dz);
            return rr > 0.0 && d < rr + R;
        }
        case Shape::Kind::rect: {
            const Local l = rect_local(s, q);
            return std::abs(l.u) < s.hu + R && std::abs(l.v) < s.hv + R;
        }
        case Shape::Kind::tree:
        case Shape::Kind::rock:
            return false;
    }
    return false;
}

WalkVec2 push_out_2d(const Shape& s, WalkVec2 q, double R) noexcept {
    if (s.kind == Shape::Kind::rect) {
        const Local l = rect_local(s, q);
        const double pu = s.hu + R - std::abs(l.u);
        const double pv = s.hv + R - std::abs(l.v);
        double u = l.u, v = l.v;
        if (pu <= pv) {
            u = (l.u < 0.0 ? -1.0 : 1.0) * (s.hu + R + PUSH_EPS_M);
        } else {
            v = (l.v < 0.0 ? -1.0 : 1.0) * (s.hv + R + PUSH_EPS_M);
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
    const double to = r + R + PUSH_EPS_M;
    return {s.x + dx * to, s.z + dz * to};
}

}  // namespace

WalkVec2 push_out(const Shape& s, WalkVec2 q) noexcept { return push_out(s, q, body_everywhere()); }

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
    const double reach = s.bound_r() + BODY_R_MAX_M + CELL_LIST_MARGIN_M;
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

const Shape* shape_holding(const CollideWorld& w, WalkVec2 q) { return shape_holding(w, q, body_everywhere(w.radius)); }

const Shape* shape_holding(const CollideWorld& w, WalkVec2 q, const Body& b) {
    if (!w.shapes_at) {
        return nullptr;
    }
    const std::vector<Shape>* list = w.shapes_at(q.x, q.z);
    if (list == nullptr) {
        return nullptr;
    }
    for (const Shape& s : *list) {
        if (inside(s, q, b)) {
            return &s;
        }
    }
    return nullptr;
}

bool free_at(const CollideWorld& w, WalkVec2 q) { return shape_holding(w, q) == nullptr; }

bool free_at(const CollideWorld& w, WalkVec2 q, const Body& b) { return shape_holding(w, q, b) == nullptr; }

double feet_support(const CollideWorld& w, double x, double z) {
    double s = w.support ? w.support(x, z) : 0.0;
    if (w.shapes_at) {
        if (const std::vector<Shape>* list = w.shapes_at(x, z); list != nullptr) {
            for (const Shape& sh : *list) {
                if (sh.kind != Shape::Kind::rock || !sh.rock) {
                    continue;
                }
                const double dx = x - sh.x, dz = z - sh.z;
                if (dx * dx + dz * dz > sh.r * sh.r) {
                    continue;
                }
                s = std::max(s, rock_top(*sh.rock, x, z));
            }
        }
    }
    return s;
}

double feet_support_below(const CollideWorld& w, double x, double z, double limit) {
    double s = w.support ? w.support(x, z) : 0.0;
    if (w.shapes_at) {
        if (const std::vector<Shape>* list = w.shapes_at(x, z); list != nullptr) {
            for (const Shape& sh : *list) {
                if (sh.kind != Shape::Kind::rock || !sh.rock) {
                    continue;
                }
                const double dx = x - sh.x, dz = z - sh.z;
                if (dx * dx + dz * dz > sh.r * sh.r) {
                    continue;
                }
                const double t = rock_top(*sh.rock, x, z);
                if (t <= limit) {
                    s = std::max(s, t);
                }
            }
        }
    }
    return s;
}

double penetration(const CollideWorld& w, WalkVec2 q, const Body& b) {
    if (!w.shapes_at) {
        return 0.0;
    }
    const std::vector<Shape>* list = w.shapes_at(q.x, q.z);
    if (list == nullptr) {
        return 0.0;
    }
    double d = 0.0;
    for (const Shape& s : *list) {
        if (inside(s, q, b)) {
            const WalkVec2 o = push_out(s, q, b);
            d = std::max(d, std::hypot(o.x - q.x, o.z - q.z));
        }
    }
    return d;
}

ResolveResult resolve(const CollideWorld& w, WalkVec2 p, WalkVec2 q, double f) { return resolve(w, p, q, body_at(f, w.radius)); }

ResolveResult resolve(const CollideWorld& w, WalkVec2 p, WalkVec2 q, const Body& b) {
    const double dx = q.x - p.x, dz = q.z - p.z;
    const double want = std::hypot(dx, dz);
    const WalkVec2 ax{p.x + dx, p.z};
    const WalkVec2 az{p.x, p.z + dz};
    const bool x_first = std::abs(dx) >= std::abs(dz);
    const std::array<WalkVec2, 3> tries = {q, x_first ? ax : az, x_first ? az : ax};
    const bool start_free = free_at(w, p, b);
    for (const WalkVec2 t : tries) {
        WalkVec2 c = t;
        if (w.shapes_at) {
            for (int rep = 0; rep < 6; ++rep) {
                const std::vector<Shape>* list = w.shapes_at(c.x, c.z);
                if (list == nullptr) {
                    break;
                }
                bool moved = false;
                for (const Shape& s : *list) {
                    if (inside(s, c, b)) {
                        c = push_out(s, c, b);
                        moved = true;
                    }
                }
                if (!moved) {
                    break;
                }
            }
        }
        if (!free_at(w, c, b)) {
            continue;
        }
        const double sc = feet_support(w, c.x, c.z);
        if (sc - b.f > b.climb) {
            continue;
        }
        if (sc > b.f && b.climb >= STEP_UP_M) {
            // On foot, a rock is a step only up to STEP_UP_M over the plain
            // ground; above that it is climbed only where it is no steeper
            // than ROCK_SLOPE_MAX (else a walker would creep up a steep
            // side a substep at a time).
            const double g = w.support ? w.support(c.x, c.z) : 0.0;
            if (sc > g + STEP_UP_M + 1e-9 && sc - b.f > ROCK_SLOPE_MAX * std::hypot(c.x - p.x, c.z - p.z) + 1e-9) {
                continue;
            }
        }
        if (sc > b.f) {
            // A step up lifts the whole body: free there too (a branch over a rock).
            Body up = b;
            up.f = sc;
            up.head = b.head + (sc - b.f);
            if (!free_at(w, c, up)) {
                continue;
            }
        }
        // A free start never ends far from where it was heading (a push
        // round a thin outline may not carry the body across it).
        if (start_free && std::hypot(c.x - p.x, c.z - p.z) > want + 2.0 * b.r + 0.05) {
            continue;
        }
        ResolveResult r;
        r.p = c;
        r.shortened = want > 0.0 && std::hypot(c.x - p.x, c.z - p.z) < 0.5 * want;
        r.escaped = !start_free;
        return r;
    }
    ResolveResult r;
    if (start_free) {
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
    // r3: the body stands on the ground's support (not on a rock it is in).
    const double s0 = w.support ? w.support(p.x, p.z) : 0.0;
    const Body b0 = body_at(s0, w.radius);
    const Shape* held = shape_holding(w, p, b0);
    if (held == nullptr) {
        return out;
    }
    out.from = held->what;
    for (int k = 1; k <= FREE_RINGS; ++k) {
        const double dist = FREE_RING_M * static_cast<double>(k);
        for (int d = 0; d < FREE_DIRS; ++d) {
            const WalkVec2 dir = free_direction(d);
            const WalkVec2 c{p.x + dir.x * dist, p.z + dir.z * dist};
            const double sc = feet_support(w, c.x, c.z);
            if (sc - s0 > STEP_UP_M) {
                continue;
            }
            if (!free_at(w, c, body_at(sc, w.radius))) {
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

// --- r3: bodies, outlines, slabs and rocks ----------------------------------------------

namespace {

double cross(WalkVec2 o, WalkVec2 a, WalkVec2 b) noexcept { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); }

// The nearest point to q on the segment a-b.
WalkVec2 nearest_on(WalkVec2 a, WalkVec2 b, WalkVec2 q) noexcept {
    const double ex = b.x - a.x, ez = b.z - a.z;
    const double l2 = ex * ex + ez * ez;
    double t = l2 > 0.0 ? ((q.x - a.x) * ex + (q.z - a.z) * ez) / l2 : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    return {a.x + t * ex, a.z + t * ez};
}

WalkVec2 outline_nearest(const Outline& o, WalkVec2 q) noexcept {
    if (o.v.empty()) {
        return {o.cx, o.cz};
    }
    if (o.v.size() == 1) {
        return o.v.front();
    }
    WalkVec2 best = o.v.front();
    double bd = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < o.v.size(); ++i) {
        const WalkVec2 n = nearest_on(o.v[i], o.v[(i + 1) % o.v.size()], q);
        const double d = (q.x - n.x) * (q.x - n.x) + (q.z - n.z) * (q.z - n.z);
        if (d < bd) {
            bd = d;
            best = n;
        }
    }
    return best;
}

bool slab_in_body(const Slab& s, const Body& b) noexcept { return s.y1 > b.f + KNEE_M && s.y0 < b.head; }

// The rock's outline level for a body: what stands above f + climb.
const Outline* rock_level(const RockBody& r, const Body& b) noexcept {
    const double L = b.f + b.climb;
    if (L >= r.top || r.above.empty()) {
        return nullptr;
    }
    const double t = std::floor((L - r.base) / ROCK_LEVEL_M);
    const auto k = static_cast<std::size_t>(std::clamp(t, 0.0, static_cast<double>(r.above.size() - 1)));
    return &r.above[k];
}

}  // namespace


Body body_at(double f, double r) noexcept {
    Body b;
    b.f = f;
    b.climb = STEP_UP_M;
    b.head = f + BODY_HEAD_M;
    b.r = r;
    return b;
}

Body body_everywhere(double r) noexcept {
    Body b;
    b.f = -1.0e30;
    b.climb = 0.0;
    b.head = 1.0e30;
    b.r = r;
    return b;
}

Outline convex_outline(std::vector<WalkVec2> pts, double cx, double cz, double pad) {
    Outline o;
    o.cx = cx;
    o.cz = cz;
    o.pad = pad;
    std::sort(pts.begin(), pts.end(), [](WalkVec2 a, WalkVec2 b) { return a.x < b.x || (a.x == b.x && a.z < b.z); });
    pts.erase(std::unique(pts.begin(), pts.end(), [](WalkVec2 a, WalkVec2 b) { return a.x == b.x && a.z == b.z; }), pts.end());
    if (pts.size() <= 2) {
        o.v = pts;
    } else {
        std::vector<WalkVec2> h(2 * pts.size());
        std::size_t k = 0;
        for (std::size_t i = 0; i < pts.size(); ++i) {
            while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0.0) {
                --k;
            }
            h[k++] = pts[i];
        }
        for (std::size_t i = pts.size() - 1, t = k + 1; i-- > 0;) {
            while (k >= t && cross(h[k - 2], h[k - 1], pts[i]) <= 0.0) {
                --k;
            }
            h[k++] = pts[i];
        }
        h.resize(k - 1);
        o.v = std::move(h);
    }
    for (const WalkVec2& p : o.v) {
        o.reach = std::max(o.reach, std::hypot(p.x - cx, p.z - cz));
    }
    o.reach += pad;
    return o;
}

bool outline_holds(const Outline& o, WalkVec2 q) noexcept {
    if (o.v.size() < 3) {
        return false;
    }
    for (std::size_t i = 0; i < o.v.size(); ++i) {
        if (cross(o.v[i], o.v[(i + 1) % o.v.size()], q) < 0.0) {
            return false;
        }
    }
    return true;
}

double outline_edge_distance(const Outline& o, WalkVec2 q) noexcept {
    const WalkVec2 n = outline_nearest(o, q);
    return std::hypot(q.x - n.x, q.z - n.z);
}

bool outline_inside(const Outline& o, WalkVec2 q, double r) noexcept {
    const double dx = q.x - o.cx, dz = q.z - o.cz;
    const double lim = o.reach + r;
    if (dx * dx + dz * dz >= lim * lim) {
        return false;
    }
    if (outline_holds(o, q)) {
        return true;
    }
    return outline_edge_distance(o, q) < r + o.pad;
}

WalkVec2 outline_push(const Outline& o, WalkVec2 q, double r) noexcept {
    const WalkVec2 n = outline_nearest(o, q);
    double ux = q.x - n.x, uz = q.z - n.z;
    double d = std::hypot(ux, uz);
    const bool in = outline_holds(o, q);
    if (d < 1e-9) {
        // On the boundary: outwards from the centre.
        ux = n.x - o.cx;
        uz = n.z - o.cz;
        d = std::hypot(ux, uz);
        if (d < 1e-9) {
            ux = 0.0;
            uz = -1.0;
            d = 1.0;
        }
    } else if (in) {
        ux = -ux;
        uz = -uz;
    }
    return {n.x + ux / d * (r + o.pad + PUSH_EPS_M), n.z + uz / d * (r + o.pad + PUSH_EPS_M)};
}

Shape Shape::tree(std::vector<Slab> slabs, double ox, double oz) {
    Shape s;
    s.kind = Kind::tree;
    s.what = ObstacleWhat::tree;
    s.x = s.ox = ox;
    s.z = s.oz = oz;
    s.r = 0.0;
    s.y_lo = std::numeric_limits<double>::infinity();
    s.y_hi = -std::numeric_limits<double>::infinity();
    for (const Slab& sl : slabs) {
        s.r = std::max(s.r, std::hypot(sl.o.cx - ox, sl.o.cz - oz) + sl.o.reach);
        s.y_lo = std::min(s.y_lo, sl.y0);
        s.y_hi = std::max(s.y_hi, sl.y1);
    }
    s.slabs = std::make_shared<const std::vector<Slab>>(std::move(slabs));
    return s;
}

Shape Shape::rock_solid(std::shared_ptr<const RockBody> body, ObstacleWhat what) {
    Shape s;
    s.kind = Kind::rock;
    s.what = what;
    s.x = s.ox = body->cx;
    s.z = s.oz = body->cz;
    s.r = std::max(body->above.empty() ? 0.0 : body->above.front().reach, body->top_reach);  // r4: the top's triangles reach past the hull
    s.y_lo = body->base;
    s.y_hi = body->top;
    s.rock = std::move(body);
    return s;
}

bool inside(const Shape& s, WalkVec2 q, const Body& b) noexcept {
    if (s.kind == Shape::Kind::tree) {
        if (!s.slabs || s.y_hi <= b.f + KNEE_M || s.y_lo >= b.head) {
            return false;
        }
        const double dx = q.x - s.x, dz = q.z - s.z;
        const double lim = s.r + b.r;
        if (dx * dx + dz * dz >= lim * lim) {
            return false;
        }
        for (const Slab& sl : *s.slabs) {
            if (slab_in_body(sl, b) && outline_inside(sl.o, q, b.r)) {
                return true;
            }
        }
        return false;
    }
    if (s.kind == Shape::Kind::rock) {
        if (!s.rock) {
            return false;
        }
        const double dx = q.x - s.x, dz = q.z - s.z;
        const double lim = s.r + b.r;
        if (dx * dx + dz * dz >= lim * lim) {
            return false;
        }
        const Outline* o = rock_level(*s.rock, b);
        return o != nullptr && outline_inside(*o, q, b.r);
    }
    return inside_2d(s, q, b.r);
}

WalkVec2 push_out(const Shape& s, WalkVec2 q, const Body& b) noexcept {
    if (s.kind == Shape::Kind::tree) {
        if (!s.slabs) {
            return q;
        }
        for (int rep = 0; rep < 8; ++rep) {
            const Slab* hold = nullptr;
            for (const Slab& sl : *s.slabs) {
                if (slab_in_body(sl, b) && outline_inside(sl.o, q, b.r)) {
                    hold = &sl;
                    break;
                }
            }
            if (hold == nullptr) {
                break;
            }
            q = outline_push(hold->o, q, b.r);
        }
        return q;
    }
    if (s.kind == Shape::Kind::rock) {
        const Outline* o = s.rock ? rock_level(*s.rock, b) : nullptr;
        return o != nullptr && outline_inside(*o, q, b.r) ? outline_push(*o, q, b.r) : q;
    }
    return push_out_2d(s, q, b.r);
}

double walk_clearance(double near_m, double vfov_deg, double aspect) noexcept {
    const double t = std::tan(std::clamp(vfov_deg, 1.0, 179.0) * PI / 360.0);
    const double w = t * std::max(aspect, 0.1);
    const double corner = std::max(near_m, 0.0) * std::sqrt(1.0 + t * t + w * w);
    return std::clamp(corner + CLEAR_MARGIN_M, CLEAR_MIN_M, BODY_R_MAX_M);
}

double point_triangle_distance(const std::array<double, 3>& p, const std::array<double, 3>& a, const std::array<double, 3>& b,
                               const std::array<double, 3>& c) noexcept {
    // Ericson, Real-Time Collision Detection 5.1.5.
    const auto sub = [](const std::array<double, 3>& u, const std::array<double, 3>& v) { return std::array<double, 3>{u[0] - v[0], u[1] - v[1], u[2] - v[2]}; };
    const auto dot = [](const std::array<double, 3>& u, const std::array<double, 3>& v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
    const auto at = [](const std::array<double, 3>& o, const std::array<double, 3>& u, double s, const std::array<double, 3>& v, double t) {
        return std::array<double, 3>{o[0] + s * u[0] + t * v[0], o[1] + s * u[1] + t * v[1], o[2] + s * u[2] + t * v[2]};
    };
    const auto dist = [&](const std::array<double, 3>& q) { const auto d = sub(p, q); return std::sqrt(dot(d, d)); };
    const auto ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const double d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0 && d2 <= 0.0) {
        return dist(a);
    }
    const auto bp = sub(p, b);
    const double d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0 && d4 <= d3) {
        return dist(b);
    }
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
        const double v = d1 / (d1 - d3);
        return dist(at(a, ab, v, ac, 0.0));
    }
    const auto cp = sub(p, c);
    const double d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0 && d5 <= d6) {
        return dist(c);
    }
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
        const double w = d2 / (d2 - d6);
        return dist(at(a, ab, 0.0, ac, w));
    }
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) {
        const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return dist(at(b, sub(c, b), w, sub(c, b), 0.0));
    }
    const double denom = 1.0 / (va + vb + vc);
    return dist(at(a, ab, vb * denom, ac, vc * denom));
}

// --- Tree profiles ---------------------------------------------------------------------------

namespace {

using P3 = std::array<double, 3>;

// The polygon of a triangle cut to y0 <= y <= y1 (Sutherland-Hodgman, two planes).
std::vector<P3> clip_y(const std::vector<P3>& in, double y, bool keep_above) {
    std::vector<P3> out;
    const std::size_t n = in.size();
    for (std::size_t i = 0; i < n; ++i) {
        const P3& a = in[i];
        const P3& b = in[(i + 1) % n];
        const bool ain = keep_above ? a[1] >= y : a[1] <= y;
        const bool bin = keep_above ? b[1] >= y : b[1] <= y;
        if (ain) {
            out.push_back(a);
        }
        if (ain != bin) {
            const double t = (y - a[1]) / (b[1] - a[1]);
            out.push_back({a[0] + t * (b[0] - a[0]), y, a[2] + t * (b[2] - a[2])});
        }
    }
    return out;
}

// r5 (16.2): the bark's triangles in a grid of cubes, for the rays of bark_diameters.
struct TriGrid {
    double cell = 0.1;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> cells;
    static std::uint64_t key(long long i, long long j, long long k) noexcept {
        return (static_cast<std::uint64_t>(i + 0x100000) << 42) ^ (static_cast<std::uint64_t>(j + 0x100000) << 21) ^ static_cast<std::uint64_t>(k + 0x100000);
    }
    [[nodiscard]] long long at(double x) const noexcept { return static_cast<long long>(std::floor(x / cell)); }
};

// Möller-Trumbore, two-sided: the ray's parameter at the triangle, or -1.
double ray_triangle(const P3& o, const P3& d, const P3& a, const P3& b, const P3& c) noexcept {
    const P3 e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const P3 e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const P3 p{d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
    const double det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
    if (std::abs(det) < 1e-14) {
        return -1.0;
    }
    const double inv = 1.0 / det;
    const P3 t{o[0] - a[0], o[1] - a[1], o[2] - a[2]};
    const double u = (t[0] * p[0] + t[1] * p[1] + t[2] * p[2]) * inv;
    if (u < 0.0 || u > 1.0) {
        return -1.0;
    }
    const P3 q{t[1] * e1[2] - t[2] * e1[1], t[2] * e1[0] - t[0] * e1[2], t[0] * e1[1] - t[1] * e1[0]};
    const double v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) * inv;
    if (v < 0.0 || u + v > 1.0) {
        return -1.0;
    }
    return (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * inv;
}

}  // namespace

std::vector<float> bark_diameters(std::span<const std::array<float, 3>> v, std::span<const std::int32_t> idx, double max_d) {
    const std::size_t tris = idx.empty() ? v.size() / 3 : idx.size() / 3;
    std::vector<P3> tv(3 * tris);
    for (std::size_t t = 0; t < tris; ++t) {
        for (std::size_t c = 0; c < 3; ++c) {
            const std::size_t i = idx.empty() ? 3 * t + c : static_cast<std::size_t>(idx[3 * t + c]);
            tv[3 * t + c] = i < v.size() ? P3{static_cast<double>(v[i][0]), static_cast<double>(v[i][1]), static_cast<double>(v[i][2])} : P3{0.0, 0.0, 0.0};
        }
    }
    TriGrid g;
    g.cell = BARK_RAY_CELL_M;
    for (std::size_t t = 0; t < tris; ++t) {
        const P3& a = tv[3 * t];
        const P3& b = tv[3 * t + 1];
        const P3& c = tv[3 * t + 2];
        const long long i0 = g.at(std::min({a[0], b[0], c[0]})), i1 = g.at(std::max({a[0], b[0], c[0]}));
        const long long j0 = g.at(std::min({a[1], b[1], c[1]})), j1 = g.at(std::max({a[1], b[1], c[1]}));
        const long long k0 = g.at(std::min({a[2], b[2], c[2]})), k1 = g.at(std::max({a[2], b[2], c[2]}));
        if ((i1 - i0 + 1) * (j1 - j0 + 1) * (k1 - k0 + 1) > 4096) {
            continue;  // a huge triangle (not bark of a branch): left out of the rays
        }
        for (long long i = i0; i <= i1; ++i) {
            for (long long j = j0; j <= j1; ++j) {
                for (long long k = k0; k <= k1; ++k) {
                    g.cells[TriGrid::key(i, j, k)].push_back(static_cast<std::uint32_t>(t));
                }
            }
        }
    }
    // The nearest hit of a ray from o along d (unit), within max_d; -1: none.
    const auto cast = [&](const P3& o, const P3& d, std::size_t self) {
        double best = -1.0;
        std::uint64_t last = ~std::uint64_t{0};
        const double step = 0.5 * g.cell;
        for (double s = 0.0; s <= max_d + step; s += step) {
            if (best >= 0.0 && s - step > best) {
                break;
            }
            const std::uint64_t key = TriGrid::key(g.at(o[0] + d[0] * s), g.at(o[1] + d[1] * s), g.at(o[2] + d[2] * s));
            if (key == last) {
                continue;
            }
            last = key;
            const auto it = g.cells.find(key);
            if (it == g.cells.end()) {
                continue;
            }
            for (const std::uint32_t t : it->second) {
                if (t == self) {
                    continue;
                }
                const double h = ray_triangle(o, d, tv[3 * t], tv[3 * t + 1], tv[3 * t + 2]);
                if (h > 1e-4 && h <= max_d && (best < 0.0 || h < best)) {
                    best = h;
                }
            }
        }
        return best;
    };
    std::vector<float> out(tris, 0.0f);
    for (std::size_t t = 0; t < tris; ++t) {
        const P3& a = tv[3 * t];
        const P3& b = tv[3 * t + 1];
        const P3& c = tv[3 * t + 2];
        const P3 e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const P3 e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        P3 n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const double nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (nl <= 1e-14) {
            continue;
        }
        n = {n[0] / nl, n[1] / nl, n[2] / nl};
        const P3 o{(a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, (a[2] + b[2] + c[2]) / 3.0};
        // Two directions across the normal.
        P3 u = std::abs(n[1]) < 0.9 ? P3{-n[2], 0.0, n[0]} : P3{1.0, 0.0, 0.0};
        const double ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        u = {u[0] / ul, u[1] / ul, u[2] / ul};
        const P3 w{n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2], n[0] * u[1] - n[1] * u[0]};
        // Inward (against the normal; glTF's outward winding), else outward
        // (a mesh wound the other way): a cone of 5 rays, the median hit.
        for (const double side : {-1.0, 1.0}) {
            std::array<double, 5> hits{};
            int nh = 0;
            constexpr double TILT = 0.34;  // about 19 degrees
            const std::array<P3, 5> tilt = {P3{0.0, 0.0, 0.0}, u, P3{-u[0], -u[1], -u[2]}, w, P3{-w[0], -w[1], -w[2]}};
            for (std::size_t r = 0; r < 5; ++r) {
                const double k = r == 0 ? 0.0 : TILT;
                P3 d{side * n[0] + k * tilt[r][0], side * n[1] + k * tilt[r][1], side * n[2] + k * tilt[r][2]};
                const double dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                d = {d[0] / dl, d[1] / dl, d[2] / dl};
                const double h = cast(o, d, t);
                if (h >= 0.0) {
                    hits[static_cast<std::size_t>(nh++)] = h * (r == 0 ? 1.0 : 1.0 / std::sqrt(1.0 + k * k));
                }
            }
            if (nh >= 3) {
                for (int i = 1; i < nh; ++i) {  // insertion sort (std::sort trips GCC's array-bounds warning here)
                    for (int j = i; j > 0 && hits[static_cast<std::size_t>(j - 1)] > hits[static_cast<std::size_t>(j)]; --j) {
                        std::swap(hits[static_cast<std::size_t>(j - 1)], hits[static_cast<std::size_t>(j)]);
                    }
                }
                out[t] = static_cast<float>(hits[static_cast<std::size_t>(nh / 2)]);
                break;
            }
        }
    }
    return out;
}

namespace {

// A slab's points (x, z, the bark's diameter there) in pieces: 8-connected
// cells of SLAB_CLUSTER_M (ordered: the same order every run), one convex
// outline each, padded by OUTLINE_TOL_M; only points of diameter >= dmin.
// r6 (16.6): `piece_of` (when given) gets each cell's piece index (from 0,
// in this call) and `counts` each piece's number of points.
void slab_pieces(const std::vector<std::array<double, 3>>& sp, double dmin, double y0, std::vector<Slab>& out,
                 std::map<std::pair<int, int>, int>* piece_of = nullptr, std::vector<int>* counts = nullptr) {
    std::map<std::pair<int, int>, int> cell;
    std::vector<std::pair<int, int>> keys;
    const auto key_of = [](const std::array<double, 3>& p) {
        return std::pair<int, int>{static_cast<int>(std::floor(p[0] / SLAB_CLUSTER_M)), static_cast<int>(std::floor(p[1] / SLAB_CLUSTER_M))};
    };
    for (const auto& p : sp) {
        if (p[2] >= dmin && cell.emplace(key_of(p), -1).second) {
            keys.push_back(key_of(p));
        }
    }
    if (keys.empty()) {
        return;
    }
    int pieces = 0;
    for (const auto& key : keys) {
        if (cell[key] >= 0) {
            continue;
        }
        std::vector<std::pair<int, int>> stack{key};
        cell[key] = pieces;
        while (!stack.empty()) {
            const auto c = stack.back();
            stack.pop_back();
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const auto it = cell.find({c.first + dx, c.second + dz});
                    if (it != cell.end() && it->second < 0) {
                        it->second = pieces;
                        stack.push_back(it->first);
                    }
                }
            }
        }
        ++pieces;
    }
    std::vector<std::vector<WalkVec2>> of(static_cast<std::size_t>(pieces));
    for (const auto& p : sp) {
        if (p[2] >= dmin) {
            of[static_cast<std::size_t>(cell[key_of(p)])].push_back({p[0], p[1]});
        }
    }
    if (piece_of != nullptr) {
        *piece_of = cell;
    }
    if (counts != nullptr) {
        counts->clear();
        for (const auto& piece : of) {
            counts->push_back(static_cast<int>(piece.size()));
        }
    }
    for (auto& piece : of) {
        double mx = 0.0, mz = 0.0;
        for (const WalkVec2& p : piece) {
            mx += p.x;
            mz += p.z;
        }
        const double cnt = static_cast<double>(piece.size());
        Slab sl;
        sl.y0 = y0;
        sl.y1 = y0 + SLAB_MODEL_M;
        sl.o = convex_outline(std::move(piece), mx / cnt, mz / cnt, OUTLINE_TOL_M);
        out.push_back(std::move(sl));
    }
}

}  // namespace

double thick_level_m(int k) noexcept { return THICK_LEVEL0_M * std::exp2(static_cast<double>(k) / THICK_LEVELS_PER_OCTAVE); }

int thick_level(double model_thickness) noexcept {
    if (!(model_thickness > 0.0)) {
        return -1;
    }
    const double k = std::round(THICK_LEVELS_PER_OCTAVE * std::log2(model_thickness / THICK_LEVEL0_M));
    return static_cast<int>(std::clamp(k, 0.0, static_cast<double>(THICK_LEVELS - 1)));
}

TreeProfile tree_profile(std::span<const std::array<float, 3>> v, std::span<const std::int32_t> idx, double height) {
    TreeProfile out;
    if (v.empty()) {
        return out;
    }
    double lo = std::numeric_limits<double>::infinity();
    double hi = -std::numeric_limits<double>::infinity();
    for (const auto& p : v) {
        lo = std::min(lo, static_cast<double>(p[1]));
        hi = std::max(hi, static_cast<double>(p[1]));
    }
    out.base = lo;
    out.top = hi;
    const std::vector<float> diam = bark_diameters(v, idx);  // r5 (16.2)
    const int slabs = static_cast<int>(std::ceil(height / SLAB_MODEL_M));
    std::vector<std::vector<std::array<double, 3>>> pts(static_cast<std::size_t>(slabs));
    const std::size_t tris = idx.empty() ? v.size() / 3 : idx.size() / 3;
    const auto vert = [&](std::size_t t, int c) -> P3 {
        const std::size_t i = idx.empty() ? 3 * t + static_cast<std::size_t>(c) : static_cast<std::size_t>(idx[3 * t + static_cast<std::size_t>(c)]);
        if (i >= v.size()) {
            return {0.0, 1.0e30, 0.0};
        }
        return {static_cast<double>(v[i][0]), static_cast<double>(v[i][1]), static_cast<double>(v[i][2])};
    };
    for (std::size_t t = 0; t < tris; ++t) {
        const std::vector<P3> tri = {vert(t, 0), vert(t, 1), vert(t, 2)};
        const double ylo = std::min({tri[0][1], tri[1][1], tri[2][1]});
        const double yhi = std::max({tri[0][1], tri[1][1], tri[2][1]});
        if (ylo >= lo + height || yhi > 1.0e29) {
            continue;
        }
        const double d = static_cast<double>(diam[t]);
        const int k0 = std::max(0, static_cast<int>(std::floor((ylo - lo) / SLAB_MODEL_M)));
        const int k1 = std::min(slabs - 1, static_cast<int>(std::floor((yhi - lo) / SLAB_MODEL_M)));
        for (int k = k0; k <= k1; ++k) {
            const double y0 = lo + SLAB_MODEL_M * k, y1 = y0 + SLAB_MODEL_M;
            const std::vector<P3> poly = clip_y(clip_y(tri, y0, true), y1, false);
            auto& into = pts[static_cast<std::size_t>(k)];
            for (std::size_t i = 0; i < poly.size(); ++i) {
                const P3& a = poly[i];
                const P3& b = poly[(i + 1) % poly.size()];
                const double len = std::hypot(b[0] - a[0], b[2] - a[2]);
                const int n = std::max(1, static_cast<int>(std::ceil(len / SLAB_SAMPLE_M)));
                for (int j = 0; j < n; ++j) {
                    const double u = static_cast<double>(j) / n;
                    into.push_back({a[0] + u * (b[0] - a[0]), a[2] + u * (b[2] - a[2]), d});
                }
            }
        }
    }
    out.thick.resize(static_cast<std::size_t>(THICK_LEVELS));
    // r6 (16.6; Paul, 2026-12-18: "Trunks of trees, even medium/smaller ones,
    // should still have collisions"): the stems block whatever their
    // thickness; the thickness rule (16.2) applies to the rest of the bark.
    // A stem starts as any bark within STEM_SEED_M of the lowest (a fir's
    // branch tips may reach lower than its trunk's foot) and goes up slab by slab:
    // the next slab's stem is its bark within STEM_FOLLOW_M of the stem's
    // outline below (a lean of up to about 25 degrees is followed); a branch
    // leaving it is cut off there (only its first STEM_FOLLOW_M stays with the
    // stem), since its bark lies outside that band; above STEM_SEED_M a stem
    // that ends does not start again.
    std::vector<Slab> stem_prev;
    int prev_k = -2;
    for (int k = 0; k < slabs; ++k) {
        const auto& sp = pts[static_cast<std::size_t>(k)];
        if (sp.empty()) {
            continue;
        }
        const double y0 = lo + SLAB_MODEL_M * k;
        slab_pieces(sp, -1.0, y0, out.slabs);
        std::vector<std::array<double, 3>> stem, rest;
        for (const auto& p : sp) {
            bool in_stem = y0 < lo + STEM_SEED_M;
            if (prev_k == k - 1) {
                for (const Slab& t : stem_prev) {
                    if (outline_inside(t.o, WalkVec2{p[0], p[1]}, STEM_FOLLOW_M)) {
                        in_stem = true;
                        break;
                    }
                }
            }
            (in_stem ? stem : rest).push_back(p);
        }
        stem_prev.clear();
        if (!stem.empty()) {
            slab_pieces(stem, -1.0, y0, stem_prev);
        }
        prev_k = k;
        double dmax = 0.0;
        for (const auto& p : rest) {
            dmax = std::max(dmax, p[2]);
        }
        for (int l = 0; l < THICK_LEVELS; ++l) {
            auto& level = out.thick[static_cast<std::size_t>(l)];
            level.insert(level.end(), stem_prev.begin(), stem_prev.end());
            if (!rest.empty() && thick_level_m(l) <= dmax) {
                slab_pieces(rest, thick_level_m(l), y0, level);
            }
        }
    }
    return out;
}

double placed_bark_height(const TreeProfile& profile, const float* f) noexcept {
    const double col = std::sqrt(static_cast<double>(f[1]) * static_cast<double>(f[1]) + static_cast<double>(f[5]) * static_cast<double>(f[5]) +
                                 static_cast<double>(f[9]) * static_cast<double>(f[9]));
    return (profile.top - profile.base) * col;
}

bool is_low_wood(const TreeProfile& profile, const float* f) noexcept {
    return !profile.slabs.empty() && placed_bark_height(profile, f) <= LOW_WOOD_MAX_M;
}
const std::vector<Slab>& tree_slabs_for(const TreeProfile& profile, const float* f, double min_thick) noexcept {
    if (!(min_thick > 0.0) || profile.thick.empty()) {
        return profile.slabs;
    }
    const double stretch_h = std::max(std::hypot(static_cast<double>(f[0]), static_cast<double>(f[8])), std::hypot(static_cast<double>(f[2]), static_cast<double>(f[10])));
    const int k = thick_level(min_thick / std::max(stretch_h, 1e-9));
    return k < 0 ? profile.slabs : profile.thick[static_cast<std::size_t>(k)];
}

void place_tree_body(const TreeProfile& profile, const float* f, double ground, double ox, double oz, std::vector<Shape>& out, double min_thick) {
    const auto d = [f](int i) { return static_cast<double>(f[i]); };
    std::vector<Slab> slabs;
    // r5 (16.2): only wood at least min_thick thick as placed.
    for (const Slab& m : tree_slabs_for(profile, f, min_thick)) {
        const double ym = 0.5 * (m.y0 + m.y1);
        const double half_h = 0.5 * (m.y1 - m.y0);
        const double reach = m.o.reach;
        // Heights: the slab's own, tilted by a lean across its outline.
        const double yc = d(4) * m.o.cx + d(5) * ym + d(6) * m.o.cz + d(7);
        const double yh = std::abs(d(5)) * half_h + (std::abs(d(4)) + std::abs(d(6))) * reach;
        if (yc + yh < ground - TREE_BODY_BELOW_M || yc - yh > ground + TREE_BODY_ABOVE_M) {
            continue;
        }
        Slab w;
        w.y0 = yc - yh;
        w.y1 = yc + yh;
        const double wcx = d(0) * m.o.cx + d(1) * ym + d(2) * m.o.cz + d(3);
        const double wcz = d(8) * m.o.cx + d(9) * ym + d(10) * m.o.cz + d(11);
        std::vector<WalkVec2> pts;
        pts.reserve(m.o.v.size());
        for (const WalkVec2& p : m.o.v) {
            pts.push_back({d(0) * p.x + d(1) * ym + d(2) * p.z + d(3), d(8) * p.x + d(9) * ym + d(10) * p.z + d(11)});
        }
        // The pad scales with the horizontal part; a lean moves the slab's points across its height.
        const double stretch = std::max(std::hypot(d(0), d(8)), std::hypot(d(2), d(10)));
        const double shift = (std::abs(d(1)) + std::abs(d(9))) * half_h;
        w.o = convex_outline(std::move(pts), wcx, wcz, m.o.pad * stretch + shift);
        slabs.push_back(w);
    }
    if (!slabs.empty()) {
        out.push_back(Shape::tree(std::move(slabs), ox, oz));
    }
}

// --- Rocks ------------------------------------------------------------------------------------

int rock_point_level(double d) noexcept {
    for (int k = static_cast<int>(ROCK_POINT_CELLS.size()) - 1; k > 0; --k) {
        if (ROCK_POINT_CELLS[static_cast<std::size_t>(k)] * d <= ROCK_POINT_SPACING_M) {
            return k;
        }
    }
    return 0;
}

std::vector<std::array<float, 3>> decimate_points(std::span<const std::array<float, 3>> points, double cell) {
    std::vector<std::array<float, 3>> out;
    std::map<std::array<long long, 3>, bool> seen;
    for (const auto& p : points) {
        const std::array<long long, 3> key = {static_cast<long long>(std::floor(static_cast<double>(p[0]) / cell)),
                                              static_cast<long long>(std::floor(static_cast<double>(p[1]) / cell)),
                                              static_cast<long long>(std::floor(static_cast<double>(p[2]) / cell))};
        if (seen.emplace(key, true).second) {
            out.push_back(p);
        }
    }
    return out;
}

void transform_points(std::span<const std::array<float, 3>> model, const float* m, std::vector<std::array<double, 3>>& out) {
    out.clear();
    out.reserve(model.size());
    const auto d = [m](int i) { return static_cast<double>(m[i]); };
    for (const auto& p : model) {
        const double x = static_cast<double>(p[0]), y = static_cast<double>(p[1]), z = static_cast<double>(p[2]);
        out.push_back({d(0) * x + d(1) * y + d(2) * z + d(3), d(4) * x + d(5) * y + d(6) * z + d(7), d(8) * x + d(9) * y + d(10) * z + d(11)});
    }
}

double triangle_vertical_hit(const std::array<double, 3>& a, const std::array<double, 3>& b, const std::array<double, 3>& c, double x,
                             double z) noexcept {
    const double d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    if (std::abs(d) < 1e-12) {
        return -std::numeric_limits<double>::infinity();
    }
    const double l1 = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / d;
    const double l2 = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / d;
    const double l3 = 1.0 - l1 - l2;
    constexpr double E = -1e-9;
    if (l1 < E || l2 < E || l3 < E) {
        return -std::numeric_limits<double>::infinity();
    }
    return l1 * a[1] + l2 * b[1] + l3 * c[1];
}

namespace {
// r9 (V3D-15 16.8): the triangles' level crossings in a rock's outlines.
constexpr double ROCK_CROSS_MIN_M = 0.25;
constexpr double ROCK_CROSS_STRIDE = 2.0;
}  // namespace

std::shared_ptr<const RockBody> rock_body(std::span<const std::array<double, 3>> points, double cx, double cz,
                                          const std::function<double(double, double)>& ground, std::span<const std::array<double, 3>> tris, bool crossings) {
    std::vector<std::array<double, 3>> kept;
    double rise = -std::numeric_limits<double>::infinity();
    // The ground is read only where a point could be under it: below the
    // ground at the centre plus the farthest point's distance (a 45 degree slope).
    const double g0 = ground ? ground(cx, cz) : -1.0e30;
    double far = 0.0;
    for (const auto& p : points) {
        far = std::max(far, std::hypot(p[0] - cx, p[2] - cz));
    }
    for (const auto& p : points) {
        const double g = !ground ? -1.0e30 : (p[1] > g0 + far + 0.1 ? g0 : ground(p[0], p[2]));
        if (p[1] < g - ROCK_BURIED_M) {
            continue;
        }
        kept.push_back(p);
        rise = std::max(rise, p[1] - g);
    }
    if (kept.empty() || rise < ROCK_MIN_RISE_M) {
        return nullptr;
    }
    auto b = std::make_shared<RockBody>();
    b->cx = cx;
    b->cz = cz;
    b->base = std::numeric_limits<double>::infinity();
    b->top = -std::numeric_limits<double>::infinity();
    for (const auto& p : kept) {
        b->base = std::min(b->base, p[1]);
        b->top = std::max(b->top, p[1]);
    }
    const auto levels = static_cast<std::size_t>(std::floor((b->top - b->base) / ROCK_LEVEL_M)) + 1;
    std::vector<std::vector<WalkVec2>> by_level(levels);
    for (const auto& p : kept) {
        const auto k = std::min(levels - 1, static_cast<std::size_t>(std::floor((p[1] - b->base) / ROCK_LEVEL_M)));
        by_level[k].push_back({p[0], p[2]});
    }
    // r9 (V3D-15 16.8; Paul's fall into a crag at 520 501): with the drawn
    // triangles, what stands above level k is the triangles clipped to that
    // level, not their vertices alone. A large crag's vertices lie metres
    // apart, so the hull of the vertices above a level missed the band where
    // a face crosses it (up to metres): the body passed into the rock's side
    // below a top higher than a step, the feet then took the ground under it
    // (VR, which never rises more than a step) and stood inside the rock. Each
    // triangle adds, per level its span crosses, the points where its edges
    // cross that level; an edge from a buried vertex to a kept one adds the
    // point where it leaves the ground (bisection), so the rim where a rock
    // emerges from a slope is held too.
    if (!tris.empty() && crossings) {
        const auto add = [&](double x, double y, double z) {
            if (y < b->base - 1e-9 || y > b->top + 1e-9) {
                return;
            }
            const auto k = std::min(levels - 1, static_cast<std::size_t>(std::max(0.0, std::floor((y - b->base) / ROCK_LEVEL_M + 1e-9))));
            by_level[k].push_back({x, z});
        };
        const auto kept_at = [&](const std::array<double, 3>& P) {
            if (!ground) {
                return true;
            }
            const double g = P[1] > g0 + far + 0.1 ? g0 : ground(P[0], P[2]);
            return P[1] >= g - ROCK_BURIED_M;
        };
        for (std::size_t t = 0; t + 3 <= tris.size(); t += 3) {
            const std::array<const std::array<double, 3>*, 3> v = {&tris[t], &tris[t + 1], &tris[t + 2]};
            const double lo = std::min({(*v[0])[1], (*v[1])[1], (*v[2])[1]});
            const double hi = std::max({(*v[0])[1], (*v[1])[1], (*v[2])[1]});
            if (hi < b->base) {
                continue;
            }
            std::array<bool, 3> keep{};
            for (int i = 0; i < 3; ++i) {
                keep[static_cast<std::size_t>(i)] = kept_at(*v[static_cast<std::size_t>(i)]);
            }
            if (!keep[0] && !keep[1] && !keep[2]) {
                continue;
            }
            for (int e = 0; e < 3; ++e) {
                const std::array<double, 3>& A = *v[static_cast<std::size_t>(e)];
                const std::array<double, 3>& B = *v[static_cast<std::size_t>((e + 1) % 3)];
                const bool ka = keep[static_cast<std::size_t>(e)], kb = keep[static_cast<std::size_t>((e + 1) % 3)];
                // The kept part of the edge: [u0, u1] of A + u (B - A).
                double u0 = 0.0, u1 = 1.0;
                if (ka != kb) {
                    double lo_u = 0.0, hi_u = 1.0;  // ka: kept at lo_u
                    for (int it = 0; it < 12; ++it) {
                        const double m = 0.5 * (lo_u + hi_u);
                        const std::array<double, 3> P = {A[0] + m * (B[0] - A[0]), A[1] + m * (B[1] - A[1]), A[2] + m * (B[2] - A[2])};
                        ((kept_at(P) == ka) ? lo_u : hi_u) = m;
                    }
                    const double u = ka ? lo_u : hi_u;
                    (ka ? u1 : u0) = u;
                    add(A[0] + u * (B[0] - A[0]), A[1] + u * (B[1] - A[1]), A[2] + u * (B[2] - A[2]));
                } else if (!ka) {
                    continue;
                }
                const double ya = A[1] + u0 * (B[1] - A[1]), yb = A[1] + u1 * (B[1] - A[1]);
                const double ylo = std::min(ya, yb), yhi = std::max(ya, yb);
                // An edge shorter than ROCK_CROSS_MIN_M across adds nothing
                // the hull of its ends misses by more than that; the rest add
                // a crossing every ROCK_CROSS_STRIDE levels (the cost of the
                // build and of the queries stays near r8's).
                const double run = std::hypot(B[0] - A[0], B[2] - A[2]) * (u1 - u0);
                if (yhi - ylo < 1e-9 || run < ROCK_CROSS_MIN_M) {
                    continue;
                }
                const double k0 = std::ceil((std::max(ylo, b->base) - b->base) / ROCK_LEVEL_M - 1e-9);
                for (double k = k0; b->base + k * ROCK_LEVEL_M <= yhi && k < static_cast<double>(levels); k += ROCK_CROSS_STRIDE) {
                    const double y = b->base + k * ROCK_LEVEL_M;
                    const double u = (y - A[1]) / (B[1] - A[1]);
                    add(A[0] + u * (B[0] - A[0]), y, A[2] + u * (B[2] - A[2]));
                }
            }
            (void)lo;
        }
    }
    // What stands above level k: its own points and the outline above it.
    b->above.assign(levels, Outline{});
    for (std::size_t k = levels; k-- > 0;) {
        std::vector<WalkVec2> pts = std::move(by_level[k]);
        if (k + 1 < levels) {
            pts.insert(pts.end(), b->above[k + 1].v.begin(), b->above[k + 1].v.end());
        }
        b->above[k] = convex_outline(std::move(pts), cx, cz, OUTLINE_TOL_M);
    }
    const double reach = b->above.front().reach;
    if (!tris.empty()) {
        // r4: the top is the drawn mesh itself: the highest of its
        // triangles over a point (the winding is not read: a mirrored
        // instance turns it), relative to (cx, base, cz), in buckets of a
        // square grid.
        for (std::size_t t = 0; t + 3 <= tris.size(); t += 3) {
            const auto& A = tris[t];
            const auto& B = tris[t + 1];
            const auto& C = tris[t + 2];
            const double ny = (B[2] - A[2]) * (C[0] - A[0]) - (B[0] - A[0]) * (C[2] - A[2]);
            if (std::abs(ny) <= 1e-12 || std::max({A[1], B[1], C[1]}) < b->base) {
                continue;  // vertical (no height over any point), or wholly buried
            }
            std::array<float, 9> f{};
            for (int v = 0; v < 3; ++v) {
                const auto& P = v == 0 ? A : v == 1 ? B : C;
                f[static_cast<std::size_t>(3 * v)] = static_cast<float>(P[0] - cx);
                f[static_cast<std::size_t>(3 * v + 1)] = static_cast<float>(P[1] - b->base);
                f[static_cast<std::size_t>(3 * v + 2)] = static_cast<float>(P[2] - cz);
            }
            b->up.push_back(f);
            for (const auto* P : {&A, &B, &C}) {
                b->top_reach = std::max(b->top_reach, std::hypot((*P)[0] - cx, (*P)[2] - cz));
            }
        }
        const double treach = std::max(reach, b->top_reach);
        b->tb = std::max(0.25, treach / 12.0);
        b->tn = std::max(1, static_cast<int>(std::ceil(2.0 * treach / b->tb)));
        b->tx0 = -0.5 * b->tb * b->tn;
        const auto cells = static_cast<std::size_t>(b->tn) * static_cast<std::size_t>(b->tn);
        std::vector<std::vector<std::uint32_t>> lists(cells);
        for (std::size_t t = 0; t < b->up.size(); ++t) {
            const auto& f = b->up[t];
            const double x0 = static_cast<double>(std::min({f[0], f[3], f[6]})), x1 = static_cast<double>(std::max({f[0], f[3], f[6]}));
            const double z0 = static_cast<double>(std::min({f[2], f[5], f[8]})), z1 = static_cast<double>(std::max({f[2], f[5], f[8]}));
            const int i0 = std::clamp(static_cast<int>(std::floor((x0 - b->tx0) / b->tb)), 0, b->tn - 1);
            const int i1 = std::clamp(static_cast<int>(std::floor((x1 - b->tx0) / b->tb)), 0, b->tn - 1);
            const int j0 = std::clamp(static_cast<int>(std::floor((z0 - b->tx0) / b->tb)), 0, b->tn - 1);
            const int j1 = std::clamp(static_cast<int>(std::floor((z1 - b->tx0) / b->tb)), 0, b->tn - 1);
            for (int j = j0; j <= j1; ++j) {
                for (int i = i0; i <= i1; ++i) {
                    lists[static_cast<std::size_t>(j) * static_cast<std::size_t>(b->tn) + static_cast<std::size_t>(i)].push_back(static_cast<std::uint32_t>(t));
                }
            }
        }
        b->tstart.assign(cells + 1, 0);
        for (std::size_t k = 0; k < cells; ++k) {
            b->tstart[k + 1] = b->tstart[k] + static_cast<std::uint32_t>(lists[k].size());
        }
        b->tidx.reserve(b->tstart[cells]);
        for (const auto& l : lists) {
            b->tidx.insert(b->tidx.end(), l.begin(), l.end());
        }
        return b;
    }
    // The top: the highest point in each bin of a grid over the outline.
    b->g = std::clamp(reach / 10.0, 0.06, 0.2);
    b->gw = b->gh = std::max(1, static_cast<int>(std::ceil(2.0 * reach / b->g)));
    b->gx0 = cx - 0.5 * b->g * b->gw;
    b->gz0 = cz - 0.5 * b->g * b->gh;
    b->h.assign(static_cast<std::size_t>(b->gw) * static_cast<std::size_t>(b->gh), std::numeric_limits<float>::quiet_NaN());
    for (const auto& p : kept) {
        const int i = std::clamp(static_cast<int>(std::floor((p[0] - b->gx0) / b->g)), 0, b->gw - 1);
        const int j = std::clamp(static_cast<int>(std::floor((p[2] - b->gz0) / b->g)), 0, b->gh - 1);
        float& h = b->h[static_cast<std::size_t>(j) * static_cast<std::size_t>(b->gw) + static_cast<std::size_t>(i)];
        if (std::isnan(h) || static_cast<float>(p[1]) > h) {
            h = static_cast<float>(p[1]);
        }
    }
    // Bins that no point fell in take their neighbours' mean (twice).
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<float> next = b->h;
        for (int j = 0; j < b->gh; ++j) {
            for (int i = 0; i < b->gw; ++i) {
                const std::size_t at = static_cast<std::size_t>(j) * static_cast<std::size_t>(b->gw) + static_cast<std::size_t>(i);
                if (!std::isnan(b->h[at])) {
                    continue;
                }
                float sum = 0.0f;
                int cnt = 0;
                for (int dj = -1; dj <= 1; ++dj) {
                    for (int di = -1; di <= 1; ++di) {
                        const int ii = i + di, jj = j + dj;
                        if (ii < 0 || jj < 0 || ii >= b->gw || jj >= b->gh) {
                            continue;
                        }
                        const float v = b->h[static_cast<std::size_t>(jj) * static_cast<std::size_t>(b->gw) + static_cast<std::size_t>(ii)];
                        if (!std::isnan(v)) {
                            sum += v;
                            ++cnt;
                        }
                    }
                }
                next[at] = cnt > 0 ? sum / static_cast<float>(cnt) : std::numeric_limits<float>::quiet_NaN();
            }
        }
        b->h = std::move(next);
    }
    return b;
}

namespace {
// The height of an up-facing local triangle over (x, z), with a small
// tolerance on its edges (float vertices: no hairline gap between neighbours).
double up_hit(const std::array<float, 9>& f, double x, double z) noexcept {
    const double ax = static_cast<double>(f[0]), ay = static_cast<double>(f[1]), az = static_cast<double>(f[2]), bx = static_cast<double>(f[3]), by = static_cast<double>(f[4]), bz = static_cast<double>(f[5]), cx = static_cast<double>(f[6]), cy = static_cast<double>(f[7]), cz = static_cast<double>(f[8]);
    const double d = (bz - cz) * (ax - cx) + (cx - bx) * (az - cz);
    if (std::abs(d) < 1e-12) {
        return -std::numeric_limits<double>::infinity();
    }
    const double l1 = ((bz - cz) * (x - cx) + (cx - bx) * (z - cz)) / d;
    const double l2 = ((cz - az) * (x - cx) + (ax - cx) * (z - cz)) / d;
    const double l3 = 1.0 - l1 - l2;
    constexpr double E = -1e-4;
    if (l1 < E || l2 < E || l3 < E) {
        return -std::numeric_limits<double>::infinity();
    }
    return l1 * ay + l2 * by + l3 * cy;
}
}  // namespace

double rock_top(const RockBody& b, double x, double z) noexcept {
    if (!b.up.empty()) {
        // r4: the highest drawn triangle over (x, z).
        const double lx = x - b.cx, lz = z - b.cz;
        const int i = static_cast<int>(std::floor((lx - b.tx0) / b.tb)), j = static_cast<int>(std::floor((lz - b.tx0) / b.tb));
        if (i < 0 || j < 0 || i >= b.tn || j >= b.tn) {
            return -std::numeric_limits<double>::infinity();
        }
        const std::size_t k = static_cast<std::size_t>(j) * static_cast<std::size_t>(b.tn) + static_cast<std::size_t>(i);
        double best = -std::numeric_limits<double>::infinity();
        for (std::uint32_t q = b.tstart[k]; q < b.tstart[k + 1]; ++q) {
            const auto& f = b.up[b.tidx[q]];
            const double y = up_hit(f, lx, lz);
            best = std::max(best, y);
        }
        return std::isfinite(best) ? best + b.base : best;
    }
    if (b.above.empty() || !outline_holds(b.above.front(), WalkVec2{x, z})) {
        return -std::numeric_limits<double>::infinity();
    }
    // Bilinear between bin centres, over the bins that have a height.
    const double u = (x - b.gx0) / b.g - 0.5, v = (z - b.gz0) / b.g - 0.5;
    const int i0 = static_cast<int>(std::floor(u)), j0 = static_cast<int>(std::floor(v));
    const double fu = u - i0, fv = v - j0;
    double sum = 0.0, wsum = 0.0, best = -std::numeric_limits<double>::infinity();
    for (int dj = 0; dj <= 1; ++dj) {
        for (int di = 0; di <= 1; ++di) {
            const int i = std::clamp(i0 + di, 0, b.gw - 1), j = std::clamp(j0 + dj, 0, b.gh - 1);
            const float h = b.h[static_cast<std::size_t>(j) * static_cast<std::size_t>(b.gw) + static_cast<std::size_t>(i)];
            if (std::isnan(h)) {
                continue;
            }
            const double w = (di == 0 ? 1.0 - fu : fu) * (dj == 0 ? 1.0 - fv : fv);
            sum += w * static_cast<double>(h);
            wsum += w;
            best = std::max(best, static_cast<double>(h));
        }
    }
    if (wsum > 1e-9) {
        return sum / wsum;
    }
    return best;
}

}  // namespace unmapped::terrain
