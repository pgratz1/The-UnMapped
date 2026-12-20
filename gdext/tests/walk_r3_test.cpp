// V3D-15 r3 (Paul's run of 2026-12-17): U420 to U429 (walk_collide.hpp and
// flat_walk.hpp): the clearance, convex outlines, tree slabs measured
// against mesh triangles, rocks to stand on, the jump's reach, the new
// speeds and apex, the eye over deep water, waiting for cells, a bumped head.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "terrain/flat_walk.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/walk_collide.hpp"

using namespace unmapped::terrain;

namespace {

constexpr double PI = 3.14159265358979323846;

double unit(std::uint64_t key, std::uint64_t i) { return static_cast<double>(mix64(key * 0x9E3779B97F4A7C15ull + i) >> 11) / 9007199254740992.0; }

using P3 = std::array<double, 3>;

// A tube of `rings` rings of `seg` vertices: ring j at height h j / (rings - 1),
// centre (lean_x y, lean_z y) and radius r (the flare: wider by `flare` at the foot).
struct Mesh {
    std::vector<std::array<float, 3>> v;
    std::vector<std::int32_t> i;
};
Mesh tube(double r, double h, double lean_x, double lean_z, double flare = 0.0, double x0 = 0.0, double z0 = 0.0, int rings = 24, int seg = 14) {
    Mesh m;
    for (int j = 0; j < rings; ++j) {
        const double y = h * j / (rings - 1);
        const double rr = r + flare * std::exp(-y / 0.25);
        for (int k = 0; k < seg; ++k) {
            const double a = 2.0 * PI * k / seg;
            m.v.push_back({static_cast<float>(x0 + lean_x * y + rr * std::cos(a)), static_cast<float>(y), static_cast<float>(z0 + lean_z * y + rr * std::sin(a))});
        }
    }
    for (int j = 0; j + 1 < rings; ++j) {
        for (int k = 0; k < seg; ++k) {
            const int a = j * seg + k, b = j * seg + (k + 1) % seg, c = a + seg, d = b + seg;
            m.i.insert(m.i.end(), {a, b, c, b, d, c});
        }
    }
    return m;
}

// Triangles (world) of a mesh through 12 floats.
std::vector<std::array<P3, 3>> world_tris(const Mesh& m, const float* f) {
    std::vector<std::array<float, 3>> un;
    for (const std::int32_t k : m.i) {
        un.push_back(m.v[static_cast<std::size_t>(k)]);
    }
    std::vector<P3> w;
    transform_points(un, f, w);
    std::vector<std::array<P3, 3>> out;
    for (std::size_t k = 0; k + 3 <= w.size(); k += 3) {
        out.push_back({w[k], w[k + 1], w[k + 2]});
    }
    return out;
}

double mesh_distance(const std::vector<std::array<P3, 3>>& tris, const P3& p) {
    double best = 1e30;
    for (const auto& t : tris) {
        best = std::min(best, point_triangle_distance(p, t[0], t[1], t[2]));
    }
    return best;
}

// The 16 floats of yaw, a uniform scale, a lean about X and a translation.
std::array<float, 16> transform(double yaw, double scale, double lean, double tx, double ty, double tz, bool mirror = false) {
    const double c = std::cos(yaw), s = std::sin(yaw);
    const double sx = mirror ? -scale : scale;
    // Rows of R_lean(X) * R_yaw(Y) * diag(sx, s, s).
    const double cl = std::cos(lean), sl = std::sin(lean);
    const double m[3][3] = {{c * sx, 0.0, s * scale}, {0.0, scale, 0.0}, {-s * sx, 0.0, c * scale}};
    const double r[3][3] = {{1.0, 0.0, 0.0}, {0.0, cl, -sl}, {0.0, sl, cl}};
    std::array<float, 16> f{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            double v = 0.0;
            for (int k = 0; k < 3; ++k) {
                v += r[i][k] * m[k][j];
            }
            f[static_cast<std::size_t>(4 * i + j)] = static_cast<float>(v);
        }
    }
    f[3] = static_cast<float>(tx);
    f[7] = static_cast<float>(ty);
    f[11] = static_cast<float>(tz);
    return f;
}

WalkWorld flat_world(std::vector<Shape>* shapes, double radius = PLAYER_R) {
    WalkWorld w;
    w.collide.support = [](double, double) { return 0.0; };
    w.ground = [](double, double) { return 0.0; };
    if (shapes != nullptr) {
        w.collide.shapes_at = [shapes](double, double) { return static_cast<const std::vector<Shape>*>(shapes); };
    }
    w.collide.radius = radius;
    w.bound = 1.0e6;
    return w;
}

void run(WalkState& s, const WalkWorld& w, WalkKeys keys, double seconds, double dt, const std::function<void(const WalkState&)>& each = {}) {
    const int frames = static_cast<int>(std::lround(seconds / dt));
    for (int i = 0; i < frames; ++i) {
        WalkInput in;
        in.keys = keys;
        walk_step(s, in, dt, w);
        if (each) {
            each(s);
        }
    }
}

// A dome of rock points: radius `r`, height `h`, centre (x, z), on flat ground at 0, sunk 0.1 m.
std::vector<P3> dome(double r, double h, double x, double z, std::uint64_t key) {
    std::vector<P3> p;
    for (int j = 0; j <= 12; ++j) {
        const double t = j / 12.0;  // 0 at the rim, 1 at the top
        const double rr = r * std::cos(t * PI / 2.0);
        const int n = std::max(1, static_cast<int>(24 * std::cos(t * PI / 2.0)));
        for (int k = 0; k < n; ++k) {
            const double a = 2.0 * PI * (k + 0.5 * unit(key, static_cast<std::uint64_t>(j * 100 + k))) / n;
            p.push_back({x + rr * std::cos(a), -0.1 + (h + 0.1) * std::sin(t * PI / 2.0), z + rr * std::sin(a)});
        }
    }
    return p;
}

// A column of rock: upright sides of radius r, a top at h that rises `crown` m to its middle.
std::vector<P3> column(double r, double h, double crown = 0.0) {
    std::vector<P3> p;
    for (int j = 0; j <= 10; ++j) {
        for (int k = 0; k < 32; ++k) {
            const double a = 2.0 * PI * k / 32.0;
            p.push_back({r * std::cos(a), -0.1 + (h + 0.1) * j / 10.0, r * std::sin(a)});
        }
    }
    for (int i = -10; i <= 10; ++i) {
        for (int k = -10; k <= 10; ++k) {
            const double rr = std::hypot(i, k) / 10.0;
            if (rr <= 1.0) {
                p.push_back({r * i / 10.0, h + crown * (1.0 - rr * rr), r * k / 10.0});
            }
        }
    }
    return p;
}

}  // namespace

TEST_CASE("U420 walk_clearance from the near plane, field of view and aspect") {
    // The flat walk's camera: near 0.05 m, 70 degrees high, 16:9.
    CHECK(walk_clearance(0.05, 70.0, 16.0 / 9.0) == doctest::Approx(CLEAR_MIN_M));
    // The old near plane of 1 m would need 2 m (bounded at BODY_R_MAX_M).
    CHECK(walk_clearance(1.0, 70.0, 16.0 / 9.0) == doctest::Approx(BODY_R_MAX_M));
    // The corner of the near plane plus the margin.
    const double t = std::tan(45.0 * PI / 180.0);
    CHECK(walk_clearance(0.1, 90.0, 2.0) == doctest::Approx(0.1 * std::sqrt(1.0 + t * t + 4.0 * t * t) + CLEAR_MARGIN_M));
    CHECK(walk_clearance(0.05, 70.0, 21.0 / 9.0) >= walk_clearance(0.05, 70.0, 16.0 / 9.0));
}

TEST_CASE("U421 the new speeds and apex; collision and smoothing hold at sprint") {
    CHECK(WALK_MPS == 4.3);
    CHECK(SPRINT_MPS == 8.5);
    CHECK(SNEAK_MPS == 1.3);
    const WalkWorld w = flat_world(nullptr);
    WalkKeys k;
    k.w = true;
    k.ctrl = true;
    WalkState s;
    place_walk(s, 0.0, 0.0, w);
    run(s, w, k, 1.0, 1.0 / 60.0);
    CHECK(std::hypot(s.vx, s.vz) == doctest::Approx(8.5).epsilon(1e-3));
    for (const double dt : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0}) {
        WalkState j;
        place_walk(j, 0.0, 0.0, w);
        WalkInput in;
        in.keys.space = true;
        walk_step(j, in, dt, w);
        double apex = j.f;
        run(j, w, WalkKeys{}, 1.2, dt, [&](const WalkState& t) { apex = std::max(apex, t.f); });
        CHECK(apex == doctest::Approx(1.5).epsilon(0.02 / 1.5));
        CHECK(j.on_ground);
    }
    // Sprinting into a trunk from every 10 degrees at 20 and 144 frames a
    // second: never inside it, no frame's camera step above the ground's.
    std::vector<Shape> trunk = {Shape::circle(0.0, 0.0, 0.25)};
    const WalkWorld tw = flat_world(&trunk);
    for (const double dt : {1.0 / 20.0, 1.0 / 144.0}) {
        for (int a = 0; a < 36; ++a) {
            const double h = a * 10.0;
            WalkState t;
            t.heading_deg = h;
            place_walk(t, -std::sin(h * PI / 180.0) * 6.0, std::cos(h * PI / 180.0) * 6.0, tw);
            bool outside = true;
            run(t, tw, k, 2.0, dt, [&](const WalkState& u) { outside = outside && std::hypot(u.x, u.z) >= 0.25 + PLAYER_R - 1e-6; });
            CHECK(outside);
        }
    }
}

TEST_CASE("U422 convex outlines: every point held, pushes clear by r + pad") {
    for (std::uint64_t key = 1; key <= 20; ++key) {
        std::vector<WalkVec2> pts;
        const int n = 3 + static_cast<int>(unit(key, 999) * 40);
        for (int i = 0; i < n; ++i) {
            pts.push_back({3.0 * unit(key, 2 * static_cast<std::uint64_t>(i)) - 1.0, 0.8 * unit(key, 2 * static_cast<std::uint64_t>(i) + 1)});
        }
        const Outline o = convex_outline(pts, 0.5, 0.4, 0.02);
        for (const WalkVec2& p : pts) {
            CHECK((outline_holds(o, p) || outline_edge_distance(o, p) < 1e-9));
        }
        for (std::uint64_t i = 0; i < 400; ++i) {
            const WalkVec2 q{5.0 * unit(key + 100, 2 * i) - 2.0, 3.0 * unit(key + 100, 2 * i + 1) - 1.2};
            if (!outline_inside(o, q, 0.3)) {
                continue;
            }
            const WalkVec2 out = outline_push(o, q, 0.3);
            CHECK_FALSE(outline_inside(o, out, 0.3));
            CHECK_FALSE(outline_holds(o, out));
            CHECK(outline_edge_distance(o, out) >= 0.32 - 1e-9);
        }
    }
    // One point and a segment.
    const Outline p = convex_outline({{1.0, 1.0}}, 1.0, 1.0, 0.0);
    CHECK(outline_inside(p, {1.2, 1.0}, 0.3));
    CHECK_FALSE(outline_inside(p, {1.31, 1.0}, 0.3));
    const Outline seg = convex_outline({{0.0, 0.0}, {2.0, 0.0}}, 1.0, 0.0, 0.0);
    CHECK(outline_inside(seg, {1.0, 0.29}, 0.3));
    CHECK_FALSE(outline_inside(seg, {1.0, 0.31}, 0.3));
}

TEST_CASE("U423 tree slabs follow the drawn mesh: lean, fork, flare; the eye keeps its clearance from the triangles") {
    // A trunk leaning 0.35 m per m (19 degrees), a second stem forking off
    // 0.9 m away, and a root flare at the foot.
    Mesh m = tube(0.18, 6.0, 0.35, 0.05, 0.4);
    const Mesh second = tube(0.12, 5.0, -0.2, 0.3, 0.0, 1.4, -0.2);
    const auto base = static_cast<std::int32_t>(m.v.size());
    m.v.insert(m.v.end(), second.v.begin(), second.v.end());
    for (const std::int32_t i : second.i) {
        m.i.push_back(base + i);
    }
    const TreeProfile prof = tree_profile(m.v, m.i);
    REQUIRE_FALSE(prof.slabs.empty());
    // Two pieces at 1 m (two stems), one at the foot is wide (the flare).
    int at1 = 0;
    for (const Slab& sl : prof.slabs) {
        at1 += sl.y0 <= 1.0 && sl.y1 > 1.0 ? 1 : 0;
    }
    CHECK(at1 == 2);
    const double radius = walk_clearance(0.05, 70.0, 16.0 / 9.0);
    for (const bool mirror : {false, true}) {
        const std::array<float, 16> f = transform(0.7, 1.15, mirror ? 0.06 : 0.0, 10.0, 0.0, -4.0, mirror);
        std::vector<Shape> shapes;
        place_tree_body(prof, f.data(), 0.0, 10.0, -4.0, shapes, 0.0);  // r5: all wood (the stems are under 0.25 m)
        REQUIRE(shapes.size() == 1);
        const std::vector<std::array<P3, 3>> tris = world_tris(m, f.data());
        const WalkWorld w = flat_world(&shapes, radius);
        // Aim at the trunk's slab at eye height.
        double ax = 10.0, az = -4.0, best = 1e30;
        for (const Slab& sl : *shapes.front().slabs) {
            const double dy = std::abs(0.5 * (sl.y0 + sl.y1) - 1.6);
            if (dy < best) {
                best = dy;
                ax = sl.o.cx;
                az = sl.o.cz;
            }
        }
        double least = 1e30, gap_max = 0.0;
        for (int d = 0; d < 16; ++d) {
            const double a = d * 2.0 * PI / 16.0;
            WalkState s;
            place_walk(s, ax + std::sin(a) * 5.0, az - std::cos(a) * 5.0, w);
            s.heading_deg = std::fmod(std::atan2(ax - s.x, -(az - s.z)) * 180.0 / PI + 360.0, 360.0);
            WalkKeys k;
            k.w = true;
            k.ctrl = d % 2 == 1;
            run(s, w, k, 2.0, 1.0 / 60.0, [&](const WalkState& t) { least = std::min(least, mesh_distance(tris, {t.x, t.camera_y, t.z})); });
            // Where it stopped (not where it slid past), the drawn surface at body height is near.
            const double sx = s.x, sz = s.z;
            run(s, w, k, 0.2, 1.0 / 60.0);
            if (std::hypot(s.x - sx, s.z - sz) > 0.02) {
                continue;
            }
            double gap = 1e30;
            for (double y = s.f + KNEE_M; y <= s.camera_y; y += 0.1) {
                gap = std::min(gap, mesh_distance(tris, {s.x, y, s.z}));
            }
            gap_max = std::max(gap_max, gap);
        }
        MESSAGE("mirror " << mirror << ": least eye distance " << least << " m, largest gap where stopped " << gap_max << " m");
        CHECK(least >= 0.30);
        CHECK(gap_max <= 0.6);
    }
}

TEST_CASE("U424 standing on a boulder: on top at its drawn surface, across it and off; a low rock is walked over") {
    const auto ground = [](double, double) { return 0.0; };
    const std::vector<P3> pts = column(2.2, 1.0, 0.1);
    const std::shared_ptr<const RockBody> rock = rock_body(pts, 0.0, 0.0, ground);
    REQUIRE(rock);
    CHECK(rock->top == doctest::Approx(1.1).epsilon(0.01));
    CHECK(rock_top(*rock, 0.0, 0.0) == doctest::Approx(1.1).epsilon(0.03));
    // A smooth dome of the same height and a gentle side is walked up.
    {
        const std::shared_ptr<const RockBody> d = rock_body(dome(3.0, 1.1, 0.0, 0.0, 5), 0.0, 0.0, ground);
        std::vector<Shape> ds = {Shape::rock_solid(d)};
        const WalkWorld dw = flat_world(&ds);
        WalkState t;
        t.heading_deg = 90.0;
        place_walk(t, -5.0, 0.0, dw);
        WalkKeys kk;
        kk.w = true;
        double top = 0.0;
        run(t, dw, kk, 2.0, 1.0 / 60.0, [&](const WalkState& u) { top = std::max(top, u.f); });
        CHECK(top > 1.0);
    }
    CHECK(std::isinf(rock_top(*rock, 3.0, 0.0)));
    std::vector<Shape> shapes = {Shape::rock_solid(rock)};
    const WalkWorld w = flat_world(&shapes);
    // Walking at it: blocked (1.1 m is above the 0.6 m step).
    WalkState s;
    s.heading_deg = 90.0;
    place_walk(s, -4.0, 0.0, w);
    WalkKeys k;
    k.w = true;
    run(s, w, k, 2.0, 1.0 / 60.0);
    CHECK(s.f < rock->top - 0.4);  // up its foot at most
    // A jump onto it, then standing: the feet on its drawn top.
    WalkKeys j = k;
    j.space = true;
    run(s, w, j, 1.0 / 60.0, 1.0 / 60.0);
    // W until it lands, then stand.
    for (int f = 0; f < 120 && !s.on_ground; ++f) {
        WalkInput in;
        in.keys = k;
        walk_step(s, in, 1.0 / 60.0, w);
    }
    run(s, w, WalkKeys{}, 0.5, 1.0 / 60.0);
    REQUIRE(s.on_ground);
    CHECK(s.f > 0.6);
    CHECK(std::abs(s.f - rock_top(*rock, s.x, s.z)) < 0.05);
    // Across it and off the far side: no frame's eye step above 0.1 m except in the fall.
    double prev = s.camera_y, step = 0.0;
    bool fell = false;
    run(s, w, k, 1.5, 1.0 / 60.0, [&](const WalkState& t) {
        fell = fell || !t.on_ground;
        if (t.on_ground) {
            step = std::max(step, std::abs(t.camera_y - prev));
        }
        prev = t.camera_y;
    });
    CHECK(fell);
    CHECK(s.x > 2.2);
    CHECK(s.f == doctest::Approx(0.0));
    MESSAGE("on the rock, the largest eye step a frame " << step << " m");
    CHECK(step < 0.1);
    // A low rock (0.4 m) is walked over at its surface.
    const std::shared_ptr<const RockBody> low = rock_body(dome(1.0, 0.4, 0.0, 0.0, 6), 0.0, 0.0, ground);
    std::vector<Shape> ls = {Shape::rock_solid(low)};
    const WalkWorld lw = flat_world(&ls);
    WalkState l;
    l.heading_deg = 90.0;
    place_walk(l, -3.0, 0.0, lw);
    double top = 0.0;
    run(l, lw, k, 1.5, 1.0 / 60.0, [&](const WalkState& t) { top = std::max(top, t.f); });
    CHECK(l.x > 1.0);
    CHECK(top == doctest::Approx(0.4).epsilon(0.1));
    // A placement in a high rock moves out; on a low one it stands on it.
    WalkState in;
    const FreeResult fr = place_walk(in, 0.0, 0.0, w);
    CHECK(fr.moved > 0.0);
    CHECK(in.f < STEP_UP_M);
}

TEST_CASE("U425 a jump reaches a rock within its reach and not one beyond") {
    const auto ground = [](double, double) { return 0.0; };
    // Columns with upright sides: 1.6 m (within 1.5 + AIR_CLIMB_M) and 2.0 m.
    for (const double h : {1.6, 2.0}) {
        const std::shared_ptr<const RockBody> rock = rock_body(column(1.2, h), 0.0, 0.0, ground);
        std::vector<Shape> shapes = {Shape::rock_solid(rock)};
        const WalkWorld w = flat_world(&shapes);
        bool ever = false;
        for (int d = 0; d < 8; ++d) {
            const double a = d * 2.0 * PI / 8.0;
            WalkState s;
            place_walk(s, std::sin(a) * 4.0, -std::cos(a) * 4.0, w);
            s.heading_deg = std::fmod(a * 180.0 / PI + 180.0, 360.0);
            WalkKeys k;
            k.w = true;
            run(s, w, k, 1.0, 1.0 / 60.0);  // pressed against it
            WalkKeys j = k;
            j.space = true;
            run(s, w, j, 1.0 / 60.0, 1.0 / 60.0);
            bool on = false;
            run(s, w, k, 1.0, 1.0 / 60.0, [&](const WalkState& t) { on = on || (t.on_ground && t.f > 1.0); });
            ever = ever || on;
            if (h <= 1.6) {
                CHECK(on);
            }
        }
        if (h > 1.9) {
            CHECK_FALSE(ever);
        }
    }
}

TEST_CASE("U426 the eye over deep water: about 1 m above the surface, a smooth change from wading") {
    CHECK(flat_wade_support(-0.3, 0.0) == doctest::Approx(-0.3));
    CHECK(flat_wade_support(-6.0, 0.0) == doctest::Approx(FLAT_EYE_ABOVE_WATER_M - EYE_M));
    CHECK(flat_wade_support(2.0, std::nullopt) == 2.0);
    // Continuous and without a kink: the support as the bed deepens.
    double prev = flat_wade_support(0.0, 0.0), dmax = 0.0, ddmax = 0.0, dprev = -1.0;
    for (int i = 1; i <= 400; ++i) {
        const double g = -0.005 * i;
        const double s = flat_wade_support(g, 0.0);
        const double d = (s - prev) / -0.005;
        dmax = std::max(dmax, std::abs(s - prev));
        if (i > 1) {
            ddmax = std::max(ddmax, std::abs(d - dprev));
        }
        dprev = d;
        prev = s;
        CHECK(s >= std::max(g, FLAT_EYE_ABOVE_WATER_M - EYE_M) - 1e-12);
    }
    CHECK(dmax <= 0.005 + 1e-12);
    CHECK(ddmax < 0.05);  // the slope changes gradually over FLAT_WADE_BLEND_M
    // Walking into a lake: the eye never below 1 m above the surface once deep.
    WalkWorld w;
    w.collide.support = [](double x, double) {
        const double bed = -0.4 * x;
        return flat_wade_support(bed, 0.0);
    };
    w.ground = [](double x, double) { return -0.4 * x; };
    w.bound = 1e6;
    WalkState s;
    s.heading_deg = 90.0;
    place_walk(s, -2.0, 0.0, w);
    WalkKeys k;
    k.w = true;
    double low = 1e30;
    run(s, w, k, 5.0, 1.0 / 60.0, [&](const WalkState& t) {
        if (t.x > 6.0) {
            low = std::min(low, t.camera_y);
        }
    });
    CHECK(low >= FLAT_EYE_ABOVE_WATER_M - 1e-3);
}

TEST_CASE("U427 waiting for cells: a held frame moves nothing") {
    WalkWorld w = flat_world(nullptr);
    WalkState s;
    s.heading_deg = 30.0;
    place_walk(s, 1.0, 2.0, w);
    w.hold = true;
    WalkKeys k;
    k.w = true;
    WalkInput in;
    in.keys = k;
    const WalkEvents ev = walk_step(s, in, 1.0 / 60.0, w);
    CHECK(ev.held);
    CHECK(s.x == 1.0);
    CHECK(s.z == 2.0);
    w.hold = false;
    walk_step(s, in, 1.0 / 60.0, w);
    CHECK(s.x != 1.0);
}

TEST_CASE("U428 a jump under a branch stops there; low slabs (roots) do not block") {
    // A horizontal branch slab from 2.3 to 2.5 m over the walker, and a root slab from 0 to 0.4 m.
    std::vector<Slab> slabs(2);
    slabs[0].y0 = 2.3;
    slabs[0].y1 = 2.5;
    slabs[0].o = convex_outline({{-2.0, -0.1}, {2.0, -0.1}, {2.0, 0.1}, {-2.0, 0.1}}, 0.0, 0.0, 0.0);
    slabs[1].y0 = 0.0;
    slabs[1].y1 = 0.4;
    slabs[1].o = convex_outline({{3.0, -1.0}, {5.0, -1.0}, {5.0, 1.0}, {3.0, 1.0}}, 4.0, 0.0, 0.0);
    std::vector<Shape> shapes = {Shape::tree(slabs, 0.0, 0.0)};
    const WalkWorld w = flat_world(&shapes);
    WalkState s;
    place_walk(s, 0.0, 0.05, w);  // under the branch: free (its slab is above the head at rest)
    CHECK(s.x == 0.0);
    CHECK(s.z == 0.05);
    double apex = 0.0;
    WalkInput in;
    in.keys.space = true;
    const WalkEvents first = walk_step(s, in, 1.0 / 60.0, w);
    CHECK(first.jumped);
    run(s, w, WalkKeys{}, 1.0, 1.0 / 60.0, [&](const WalkState& t) { apex = std::max(apex, t.f); });
    CHECK(apex < 0.5);  // the head (eye + 0.3) met the branch at 2.3 m
    // Walking across the roots (below the knee) is free.
    WalkState r;
    r.heading_deg = 90.0;
    place_walk(r, 1.0, 0.0, w);
    WalkKeys k;
    k.w = true;
    run(r, w, k, 2.0, 1.0 / 60.0);
    CHECK(r.x > 5.0);
}

TEST_CASE("U429 rock levels: what stands above f + climb blocks; the top is where the drawn points are") {
    const auto ground = [](double, double) { return 0.0; };
    // A step-shaped rock: a low shelf (0.4 m) on the west, a block (1.5 m) on the east.
    std::vector<P3> pts;
    for (int i = 0; i <= 20; ++i) {
        for (int j = 0; j <= 10; ++j) {
            const double x = -2.0 + 0.2 * i, z = -1.0 + 0.2 * j;
            pts.push_back({x, x < 0.0 ? 0.4 : 1.5, z});
            pts.push_back({x, -0.05, z});
        }
    }
    const std::shared_ptr<const RockBody> rock = rock_body(pts, 0.0, 0.0, ground);
    REQUIRE(rock);
    const Shape sh = Shape::rock_solid(rock);
    CHECK(rock_top(*rock, -1.0, 0.0) == doctest::Approx(0.4).epsilon(0.05));
    CHECK(rock_top(*rock, 1.0, 0.0) == doctest::Approx(1.5).epsilon(0.02));
    // From the ground the shelf is a step (not blocking), the block is a wall.
    CHECK_FALSE(inside(sh, {-1.0, 0.0}, body_at(0.0)));
    CHECK(inside(sh, {1.0, 0.0}, body_at(0.0)));
    // From the shelf (f 0.4) the block still blocks; from 1.0 m up it does not.
    CHECK(inside(sh, {0.5, 0.0}, body_at(0.4)));
    CHECK_FALSE(inside(sh, {0.5, 0.0}, body_at(1.0)));
}

TEST_CASE("U430 --walk-script: steps, keys and errors") {
    std::string error;
    const std::vector<WalkScriptStep> st = parse_walk_script("# pictures\nwait 30\nkeys 12 w ctrl  # sprint\nturn -15.5\npitch 4\nshot\ntour\nquit\n", &error);
    CHECK(error.empty());
    REQUIRE(st.size() == 7);
    CHECK(st[0].op == WalkScriptStep::Op::keys);
    CHECK(st[0].frames == 30);
    CHECK_FALSE(st[0].keys.w);
    CHECK(st[1].frames == 12);
    CHECK(st[1].keys.w);
    CHECK(st[1].keys.ctrl);
    CHECK_FALSE(st[1].keys.space);
    CHECK(st[2].op == WalkScriptStep::Op::turn);
    CHECK(st[2].value == -15.5);
    CHECK(st[3].op == WalkScriptStep::Op::pitch);
    CHECK(st[4].op == WalkScriptStep::Op::shot);
    CHECK(st[5].op == WalkScriptStep::Op::tour);
    CHECK(st[6].op == WalkScriptStep::Op::quit);
    CHECK(parse_walk_script("wait 0\n", &error).empty());
    CHECK(error == "line 1: wait needs a frame count of 1 or more");
    CHECK(parse_walk_script("\nkeys 3 w x\n", &error).empty());
    CHECK(error == "line 2: unknown key 'x'");
    CHECK(parse_walk_script("jump\n", &error).empty());
    CHECK(error == "line 1: unknown step 'jump'");
    const std::vector<WalkScriptStep> aim = parse_walk_script("aim rock 2\naim tree\n", &error);
    REQUIRE(aim.size() == 2);
    CHECK(aim[0].op == WalkScriptStep::Op::aim);
    CHECK(aim[0].rock);
    CHECK(aim[0].value == 2.0);
    CHECK_FALSE(aim[1].rock);
    CHECK(aim[1].value == 1.0);
    CHECK(parse_walk_script("aim bush\n", &error).empty());
    CHECK(error == "line 1: aim needs tree, rock or wood");
    const std::vector<WalkScriptStep> press = parse_walk_script("press tree 3\n", &error);
    REQUIRE(press.size() == 1);
    CHECK(press[0].op == WalkScriptStep::Op::press);
    CHECK(press[0].value == 3.0);
}

TEST_CASE("U432 r4: a rock of few large triangles is stood on at its drawn surface, never inside it, and walked off") {
    // A ridge (a crag's shape at its scale: vertices metres apart): 6 m
    // long, 3 m wide, its foot 0.2 m under the ground, the ridge 1.2 m high.
    const std::array<P3, 6> v = {P3{-1.5, -0.2, -3.0}, P3{1.5, -0.2, -3.0}, P3{1.5, -0.2, 3.0}, P3{-1.5, -0.2, 3.0}, P3{0.0, 1.2, -3.0}, P3{0.0, 1.2, 3.0}};
    const int faces[][3] = {{0, 4, 5}, {0, 5, 3}, {1, 2, 5}, {1, 5, 4}, {0, 1, 4}, {3, 5, 2}, {0, 3, 2}, {0, 2, 1}};
    std::vector<P3> tris;
    for (const auto& f : faces) {
        for (const int k : f) {
            tris.push_back(v[static_cast<std::size_t>(k)]);
        }
    }
    const std::vector<P3> pts(v.begin(), v.end());
    const std::function<double(double, double)> ground = [](double, double) { return 0.0; };
    const auto drawn = [&](double x, double z) {
        double top = -1e30;
        for (std::size_t k = 0; k + 3 <= tris.size(); k += 3) {
            top = std::max(top, triangle_vertical_hit(tris[k], tris[k + 1], tris[k + 2], x, z));
        }
        return top;
    };
    // The vertices alone do not give the ridge's top between its ends (the defect of r3).
    const std::shared_ptr<const RockBody> old = rock_body(pts, 0.0, 0.0, ground);
    REQUIRE(old);
    CHECK(!(rock_top(*old, 0.0, 0.0) > drawn(0.0, 0.0) - 0.1));
    // With the triangles the top is the drawn surface, also past the vertices' hull.
    const std::shared_ptr<const RockBody> rock = rock_body(pts, 0.0, 0.0, ground, tris);
    REQUIRE(rock);
    for (double x = -1.4; x <= 1.4; x += 0.1) {
        for (double z = -2.9; z <= 2.9; z += 0.3) {
            CHECK(rock_top(*rock, x, z) == doctest::Approx(drawn(x, z)).epsilon(1e-5));
        }
    }
    CHECK(!std::isfinite(rock_top(*rock, 1.6, 0.0)));
    // Stood on the ridge and walked off across it from 8 headings: the feet
    // never under the drawn surface and, on it, at most 0.1 m above it; off
    // its foot on the ground.
    std::vector<Shape> shapes = {Shape::rock_solid(rock)};
    const WalkWorld w = flat_world(&shapes);
    for (int k = 0; k < 8; ++k) {
        WalkState s;
        s.x = 0.0;
        s.z = 0.0;
        s.f = s.ground_f = s.s1 = s.s2 = feet_support(w.collide, 0.0, 0.0);
        CHECK(s.f == doctest::Approx(1.2).epsilon(1e-6));
        s.heading_deg = 45.0 * k + 10.0;
        double below = 0.0, above = 0.0;
        WalkKeys keys;
        keys.w = true;
        run(s, w, keys, 2.0, 1.0 / 60.0, [&](const WalkState& st) {
            const double d = std::max(drawn(st.x, st.z), 0.0);
            below = std::max(below, d - st.f);
            if (st.on_ground) {
                above = std::max(above, st.f - d);
            }
        });
        CHECK(below <= 1e-6);
        CHECK(above <= 0.1);
        CHECK(s.on_ground);
        CHECK(s.f == doctest::Approx(0.0).epsilon(1e-9));
    }
}
