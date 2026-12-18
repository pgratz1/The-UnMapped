// V3D-15 r5 (Paul's run of 2026-12-18; spec 16): U434 to U437. The
// thickness of a slab's parts, thin wood that does not block, low wood (a
// stump) to stand on, and collision in VR (vr_walk.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "terrain/flat_walk.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/vr_walk.hpp"
#include "terrain/walk_collide.hpp"

using namespace unmapped::terrain;

namespace {

constexpr double PI = 3.14159265358979323846;
using P3 = std::array<double, 3>;

struct Mesh {
    std::vector<std::array<float, 3>> v;
    std::vector<std::int32_t> i;
};

// A tube from a to b of radius r (seg sides, rings rings), appended to m.
void add_tube(Mesh& m, const P3& a, const P3& b, double r, int rings = 16, int seg = 14) {
    const P3 d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const P3 t{d[0] / len, d[1] / len, d[2] / len};
    // Two unit vectors across the axis.
    P3 u = std::abs(t[1]) < 0.9 ? P3{-t[2], 0.0, t[0]} : P3{1.0, 0.0, 0.0};
    const double ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    u = {u[0] / ul, u[1] / ul, u[2] / ul};
    const P3 w{t[1] * u[2] - t[2] * u[1], t[2] * u[0] - t[0] * u[2], t[0] * u[1] - t[1] * u[0]};
    const auto base = static_cast<std::int32_t>(m.v.size());
    for (int j = 0; j < rings; ++j) {
        const double s = static_cast<double>(j) / (rings - 1);
        for (int k = 0; k < seg; ++k) {
            const double ang = 2.0 * PI * k / seg;
            const double cu = r * std::cos(ang), cw = r * std::sin(ang);
            m.v.push_back({static_cast<float>(a[0] + d[0] * s + u[0] * cu + w[0] * cw), static_cast<float>(a[1] + d[1] * s + u[1] * cu + w[1] * cw),
                           static_cast<float>(a[2] + d[2] * s + u[2] * cu + w[2] * cw)});
        }
    }
    for (int j = 0; j + 1 < rings; ++j) {
        for (int k = 0; k < seg; ++k) {
            const std::int32_t p = base + j * seg + k, q = base + j * seg + (k + 1) % seg, r2 = p + seg, s2 = q + seg;
            m.i.insert(m.i.end(), {p, q, r2, q, s2, r2});
        }
    }
}

// The 16 floats of a yaw and a uniform scale, at (tx, ty, tz).
std::array<float, 16> placed(double yaw, double scale, double tx, double ty, double tz) {
    const double c = std::cos(yaw), s = std::sin(yaw);
    std::array<float, 16> f{};
    f[0] = static_cast<float>(c * scale);
    f[2] = static_cast<float>(s * scale);
    f[3] = static_cast<float>(tx);
    f[5] = static_cast<float>(scale);
    f[7] = static_cast<float>(ty);
    f[8] = static_cast<float>(-s * scale);
    f[10] = static_cast<float>(c * scale);
    f[11] = static_cast<float>(tz);
    return f;
}

std::vector<std::array<float, 3>> soup(const Mesh& m) {
    std::vector<std::array<float, 3>> out;
    for (const std::int32_t k : m.i) {
        out.push_back(m.v[static_cast<std::size_t>(k)]);
    }
    return out;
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

// A box of rock from y = -0.1 to h over [x0, x1] x [z0, z1]: its corner points and triangles.
struct Box {
    std::vector<P3> pts, tris;
};
Box box(double x0, double x1, double z0, double z1, double h) {
    Box b;
    const P3 c[8] = {{x0, -0.1, z0}, {x1, -0.1, z0}, {x1, -0.1, z1}, {x0, -0.1, z1}, {x0, h, z0}, {x1, h, z0}, {x1, h, z1}, {x0, h, z1}};
    const int faces[][3] = {{4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
    for (const auto& f : faces) {
        for (const int k : f) {
            b.tris.push_back(c[k]);
        }
    }
    // Points every 0.1 m over the box's faces (the hull's levels need them at every height).
    for (double y = -0.1; y <= h + 1e-9; y += 0.1) {
        for (double x = x0; x <= x1 + 1e-9; x += 0.1) {
            b.pts.push_back({x, y, z0});
            b.pts.push_back({x, y, z1});
        }
        for (double z = z0; z <= z1 + 1e-9; z += 0.1) {
            b.pts.push_back({x0, y, z});
            b.pts.push_back({x1, y, z});
        }
    }
    return b;
}

Shape box_rock(double x0, double x1, double z0, double z1, double h) {
    const Box b = box(x0, x1, z0, z1, h);
    const std::function<double(double, double)> ground = [](double, double) { return 0.0; };
    return Shape::rock_solid(rock_body(b.pts, 0.5 * (x0 + x1), 0.5 * (z0 + z1), ground, b.tris), ObstacleWhat::rock);
}

// A VR state on foot at the origin, the head 1.7 m above it looking north (-Z).
struct VrRig {
    VrState s;
    VrWalk w;
    VrConfig cfg;
    VrStart start;
    VrInput in;
    VrGround ground = [](double, double) { return 0.0; };
    VrRig() {
        cfg.bound = 1.0e6;
        in.focused = true;
        in.head.position = {0.0, 1.7, 0.0};
    }
    [[nodiscard]] VrVec3 head() const { return origin_point(s.origin, in.head.position); }
};

CollideWorld vr_world(std::vector<Shape>* shapes) {
    CollideWorld w;
    w.support = [](double, double) { return 0.0; };
    w.shapes_at = [shapes](double, double) { return static_cast<const std::vector<Shape>*>(shapes); };
    w.radius = VR_BODY_R_M;
    return w;
}

}  // namespace

TEST_CASE("U434 r5: the bark's thickness at each triangle is the tube's diameter there, also where a branch leaves the trunk") {
    const auto side_triangles = [](std::size_t from, std::size_t to) {
        std::vector<std::size_t> out;
        for (std::size_t t = from; t < to; ++t) {
            out.push_back(t);
        }
        return out;
    };
    // Tubes of diameter 0.3 upright, at 20 and 45 degrees: every side triangle 0.27 to 0.31.
    for (const double rise : {100.0, 1.0, 0.36}) {
        Mesh m;
        add_tube(m, {0.0, 0.0, 0.0}, {4.0, 4.0 * rise, 0.0}, 0.15, 30, 18);
        const std::vector<float> d = bark_diameters(m.v, m.i);
        REQUIRE(d.size() == m.i.size() / 3);
        int n = 0;
        // Away from the open ends (the first and last three rings).
        for (const std::size_t t : side_triangles(3 * 36, d.size() - 3 * 36)) {
            CHECK(d[t] >= 0.27f);
            CHECK(d[t] <= 0.31f);
            ++n;
        }
        CHECK(n > 100);
    }
    // A trunk of 0.4 and a branch of 0.08 leaving it: the branch's triangles
    // (past its first 0.25 m) are thin, the trunk's (away from the joint) thick.
    Mesh m;
    add_tube(m, {0.0, 0.0, 0.0}, {0.0, 4.0, 0.0}, 0.2, 30);
    const std::size_t trunk_tris = m.i.size() / 3;
    add_tube(m, {0.0, 1.5, 0.0}, {2.0, 2.0, 0.0}, 0.04, 30, 8);
    const std::vector<float> d = bark_diameters(m.v, m.i);
    int thin = 0, thick = 0;
    for (std::size_t t = 0; t < d.size(); ++t) {
        const auto& a = m.v[static_cast<std::size_t>(m.i[3 * t])];
        if (t >= trunk_tris && a[0] > 0.45f && a[0] < 1.9f) {
            CHECK(d[t] <= 0.1f);
            ++thin;
        } else if (t < trunk_tris && a[1] > 0.3f && a[1] < 3.7f && (a[1] < 1.3f || a[1] > 2.2f)) {
            CHECK(d[t] >= 0.36f);
            ++thick;
        }
    }
    CHECK(thin > 50);
    CHECK(thick > 100);
    // The levels: 0.03 m doubling every three.
    CHECK(thick_level_m(0) == doctest::Approx(0.03));
    CHECK(thick_level_m(3) == doctest::Approx(0.06));
    CHECK(thick_level(0.25) == 9);  // 0.03 * 2^3 = 0.24
    CHECK(thick_level(0.0) == -1);
    CHECK(thick_level(100.0) == THICK_LEVELS - 1);
}

TEST_CASE("U435 r5: thin branches do not block, the trunk and a heavy limb do, at the scale placed") {
    // A trunk of 0.4 m, a thin branch of 0.08 m reaching east at 1.2 to 1.6 m,
    // a heavy limb of 0.32 m reaching west at 1.2 to 1.5 m.
    Mesh m;
    add_tube(m, {0.0, 0.0, 0.0}, {0.0, 6.0, 0.0}, 0.2, 30);
    add_tube(m, {0.1, 1.2, 0.0}, {2.6, 1.6, 0.0}, 0.04, 30, 8);
    add_tube(m, {-0.1, 1.2, 0.0}, {-2.6, 1.5, 0.0}, 0.16, 30);
    const TreeProfile prof = tree_profile(m.v, m.i);
    const Body body = body_at(0.0, PLAYER_R);
    const auto at = [&](double scale, double min_thick, WalkVec2 q) {
        const std::array<float, 16> f = placed(0.3, scale, 0.0, 0.0, 0.0);
        std::vector<Shape> out;
        place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, out, min_thick);
        REQUIRE(out.size() == 1);
        // The point turned with the tree.
        const double c = std::cos(0.3), s = std::sin(0.3);
        const WalkVec2 w{c * q.x * scale + s * q.z * scale, -s * q.x * scale + c * q.z * scale};
        return inside(out.front(), w, body);
    };
    const auto pieces = [&](double scale, double min_thick) {
        const std::array<float, 16> f = placed(0.0, scale, 0.0, 0.0, 0.0);
        std::vector<Shape> out;
        place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, out, min_thick);
        return out.empty() ? std::size_t{0} : out.front().slabs->size();
    };
    // Under the thin branch, 2 m out: all wood blocks (r4); r5 passes.
    CHECK(at(1.0, 0.0, {2.0, 0.0}));
    CHECK(!at(1.0, THICK_WOOD_M, {2.0, 0.0}));
    // The trunk and the heavy limb block either way.
    CHECK(at(1.0, THICK_WOOD_M, {0.4, 0.0}));
    CHECK(at(1.0, THICK_WOOD_M, {-2.0, 0.0}));
    CHECK(at(1.0, THICK_WOOD_M, {0.0, 0.4}));
    // Scaled to 0.7 the limb (0.22 m) no longer blocks; the trunk (0.28 m) does.
    CHECK(!at(0.7, THICK_WOOD_M, {-2.0, 0.0}));
    CHECK(at(0.7, THICK_WOOD_M, {0.0, 0.3}));
    // Scaled to 2 the thin branch (0.16 m) still passes.
    CHECK(!at(2.0, THICK_WOOD_M, {2.0, 0.0}));
    CHECK(pieces(1.0, THICK_WOOD_M) < pieces(1.0, 0.0));
    MESSAGE("U435 slabs per tree, all wood ", pieces(1.0, 0.0), ", thick wood ", pieces(1.0, THICK_WOOD_M));
}

TEST_CASE("U436 r5: a stump is low wood, stood on at its drawn top, jumped onto and walked across, never thrown off") {
    // A stump: a 0.5 m trunk 0.9 m high with a flat top and two low roots.
    Mesh m;
    add_tube(m, {0.0, -0.05, 0.0}, {0.0, 0.9, 0.0}, 0.5, 12, 20);
    {
        const auto c = static_cast<std::int32_t>(m.v.size());
        m.v.push_back({0.0f, 0.9f, 0.0f});
        const std::int32_t top_ring = c - 20;
        for (int k = 0; k < 20; ++k) {
            m.i.insert(m.i.end(), {c, top_ring + k, top_ring + (k + 1) % 20});
        }
    }
    add_tube(m, {0.4, 0.1, 0.0}, {1.6, -0.05, 0.0}, 0.12, 8, 10);
    add_tube(m, {-0.3, 0.1, 0.3}, {-1.1, -0.05, 1.1}, 0.1, 8, 10);
    const TreeProfile prof = tree_profile(m.v, m.i);
    const std::array<float, 16> f = placed(0.4, 1.1, 0.0, 0.0, 0.0);
    CHECK(is_low_wood(prof, f.data()));
    CHECK(placed_bark_height(prof, f.data()) == doctest::Approx((prof.top - prof.base) * 1.1).epsilon(1e-6));
    CHECK(prof.top - prof.base < 1.1);
    const std::array<float, 16> big = placed(0.4, 2.7, 0.0, 0.0, 0.0);
    CHECK(!is_low_wood(prof, big.data()));  // 2.57 m: a tree's slabs
    std::vector<P3> pts, tris;
    const std::vector<std::array<float, 3>> pm = decimate_points(m.v, WOOD_POINT_CELL_M);
    transform_points(pm, f.data(), pts);
    transform_points(soup(m), f.data(), tris);
    const std::function<double(double, double)> ground = [](double, double) { return 0.0; };
    const std::shared_ptr<const RockBody> body = rock_body(pts, 0.0, 0.0, ground, tris);
    REQUIRE(body);
    const double top = 0.9 * 1.1;
    CHECK(rock_top(*body, 0.0, 0.0) == doctest::Approx(top).epsilon(1e-4));
    const auto drawn = [&](double x, double z) {
        double t = 0.0;
        for (std::size_t k = 0; k + 3 <= tris.size(); k += 3) {
            t = std::max(t, triangle_vertical_hit(tris[k], tris[k + 1], tris[k + 2], x, z));
        }
        return t;
    };
    // r5: jumped onto from 1.8 m away in 8 directions, it holds the feet on its top.
    std::vector<Shape> wood = {Shape::rock_solid(body, ObstacleWhat::wood)};
    // r4: the same stump as a tree's slabs, for the contrast (the cause of Paul's fall).
    std::vector<Shape> slabs;
    place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, slabs, 0.0);
    REQUIRE(slabs.size() == 1);
    int r4_on_top = 0;
    for (int k = 0; k < 8; ++k) {
        for (const bool r5 : {true, false}) {
            const WalkWorld w = flat_world(r5 ? &wood : &slabs);
            WalkState s;
            const double a = 2.0 * PI * k / 8.0 + 0.1;
            s.x = 1.8 * std::sin(a);
            s.z = -1.8 * std::cos(a);
            s.f = s.ground_f = s.s1 = s.s2 = 0.0;
            s.heading_deg = std::fmod(a * 180.0 / PI + 180.0, 360.0);
            int on_top = 0;
            double worst = 0.0;
            bool escaped = false;
            bool jumped = false, released = false;
            for (int frame = 0; frame < 120; ++frame) {
                // W held, a jump 1.2 m from the middle (pressed against its side the
                // body rises onto it, r3), W let go once over its top.
                WalkInput in;
                const bool near = std::hypot(s.x, s.z) <= 1.2;
                released = released || (jumped && drawn(s.x, s.z) > 0.5);  // over the top: W let go
                in.keys.w = !released;
                in.keys.space = !jumped && near;
                jumped = jumped || near;
                const WalkEvents ev = walk_step(s, in, 1.0 / 60.0, w);
                escaped = escaped || ev.escaped;
                if (s.on_ground && drawn(s.x, s.z) > 0.5) {
                    ++on_top;
                    worst = std::max(worst, std::abs(s.f - drawn(s.x, s.z)));
                }
            }
            if (r5) {
                CHECK(on_top > 30);
                CHECK(worst <= 0.1);
                CHECK(!escaped);
                CHECK(s.f == doctest::Approx(top).epsilon(0.1));
            } else {
                r4_on_top += s.f > 0.5 ? 1 : 0;
            }
        }
    }
    CHECK(r4_on_top == 0);  // r4: never stood on it
    // r5: walked across from a step onto its top (it is 0.99 m: jumped), and off the far side.
    {
        const WalkWorld w = flat_world(&wood);
        WalkState s;
        s.x = 0.0;
        s.z = 0.0;
        s.f = s.ground_f = s.s1 = s.s2 = feet_support(w.collide, 0.0, 0.0);
        s.heading_deg = 90.0;
        double below = 0.0;
        for (int frame = 0; frame < 120; ++frame) {
            WalkInput in;
            in.keys.w = true;
            walk_step(s, in, 1.0 / 60.0, w);
            below = std::max(below, drawn(s.x, s.z) - s.f);
        }
        CHECK(below <= 1e-6);
        CHECK(s.x > 2.0);
        CHECK(s.f == doctest::Approx(0.0));
    }
}

TEST_CASE("U437 r5: VR collision: blocked by a trunk, slides, steps onto a low rock smoothly, a head inside, flying free") {
    const double dt = 1.0 / 72.0;
    // Blocked: a trunk 2 m ahead; the stick held forward for 3 s.
    {
        std::vector<Shape> shapes = {Shape::circle(0.0, -2.0, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        r.in.left = {0.0, 1.0};
        bool blocked = false;
        for (int i = 0; i < 216; ++i) {
            const VrWalkEvents ev = vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
            blocked = blocked || ev.blocked;
            CHECK(std::hypot(r.head().x, r.head().z + 2.0) >= 0.3 + VR_BODY_R_M - 1e-6);
        }
        CHECK(blocked);
        CHECK(r.head().z == doctest::Approx(-2.0 + 0.3 + VR_BODY_R_M).epsilon(0.02));
        CHECK(r.s.origin.y == doctest::Approx(0.0));
    }
    // Slides: the trunk 0.2 m to the side of the path; the head goes round it.
    {
        std::vector<Shape> shapes = {Shape::circle(0.2, -2.0, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        r.in.left = {0.0, 1.0};
        for (int i = 0; i < 288; ++i) {
            (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
            CHECK(std::hypot(r.head().x - 0.2, r.head().z + 2.0) >= 0.3 + VR_BODY_R_M - 1e-6);
        }
        CHECK(r.head().z < -3.0);
    }
    // Steps onto a 0.4 m rock (lifted smoothly, at most the rate a frame) and is stopped by a 0.9 m one.
    for (const double h : {0.4, 0.9}) {
        std::vector<Shape> shapes = {box_rock(-1.5, 1.5, -4.0, -1.5, h)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        r.in.left = {0.0, 1.0};
        double last_y = r.s.origin.y, max_rise = 0.0;
        for (int i = 0; i < 144; ++i) {
            (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
            max_rise = std::max(max_rise, r.s.origin.y - last_y);
            last_y = r.s.origin.y;
        }
        if (h < STEP_UP_M) {
            CHECK(r.head().z < -2.5);
            CHECK(r.w.feet == doctest::Approx(h).epsilon(1e-6));
            CHECK(r.s.origin.y == doctest::Approx(h).epsilon(1e-3));
            CHECK(max_rise <= VR_STEP_UP_MPS * dt + 1e-9);
            CHECK(max_rise > 0.0);
        } else {
            CHECK(r.head().z >= -1.5 + VR_BODY_R_M - 0.02);
            CHECK(r.s.origin.y == doctest::Approx(0.0));
        }
        // And off its far edge (the 0.4 m rock): a smooth descent to the ground.
        if (h < STEP_UP_M) {
            last_y = r.s.origin.y;
            double max_drop = 0.0;
            for (int i = 0; i < 144; ++i) {
                (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
                max_drop = std::max(max_drop, last_y - r.s.origin.y);
                last_y = r.s.origin.y;
            }
            CHECK(r.head().z < -4.5);
            CHECK(r.s.origin.y == doctest::Approx(0.0));
            CHECK(max_drop <= VR_STEP_DOWN_MPS * dt + 1e-9);
        }
    }
    // The room's movement is never blocked: the head walked into the trunk
    // in the room stays there; the stick does not go deeper, but leads out.
    {
        std::vector<Shape> shapes = {Shape::circle(0.0, -2.0, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        for (int i = 0; i <= 20; ++i) {
            r.in.head.position = {0.0, 1.7, -1.8 * i / 20.0};  // the player steps into it
            const VrOrigin o = r.s.origin;
            (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
            CHECK(r.s.origin.x == o.x);
            CHECK(r.s.origin.z == o.z);
        }
        CHECK(r.head().z == doctest::Approx(-1.8));
        r.in.left = {0.0, 1.0};  // deeper: no move
        VrWalkEvents ev = vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
        CHECK(ev.inside);
        CHECK(r.head().z == doctest::Approx(-1.8));
        r.in.left = {0.0, -1.0};  // out: moves
        for (int i = 0; i < 72; ++i) {
            ev = vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
        }
        CHECK(r.head().z > -1.0);
    }
    // Flying passes through; landing (right A) on the 0.9 m rock stands on it.
    {
        std::vector<Shape> shapes = {Shape::circle(0.0, -2.0, 0.3), box_rock(-1.5, 1.5, -6.0, -4.0, 0.9)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        r.in.a = true;
        (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
        r.in.a = false;
        REQUIRE(r.s.fly);
        r.in.right = {0.0, 1.0};  // up
        for (int i = 0; i < 25; ++i) {
            (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
        }
        r.in.right = {0.0, 0.0};
        CHECK(r.s.origin.y > 1.0);
        r.in.left = {0.0, 1.0};
        while (r.head().z > -5.0) {
            (void)vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
        }
        r.in.left = {0.0, 0.0};
        r.in.a = true;
        const VrWalkEvents ev = vr_walk_step(r.w, r.s, r.in, dt, r.ground, r.cfg, r.start, &w);
        CHECK(ev.ev.fly_left);
        CHECK(r.s.origin.y == doctest::Approx(0.9).epsilon(1e-3));
        CHECK(r.w.feet == doctest::Approx(0.9).epsilon(1e-3));
    }
    // --no-collide (no world): exactly V3D-11's step.
    {
        VrRig a, b;
        a.in.left = b.in.left = {0.3, 1.0};
        a.in.right = b.in.right = {0.8, 0.0};
        const VrGround hill = [](double x, double z) { return 0.1 * x + 0.05 * z; };
        for (int i = 0; i < 100; ++i) {
            (void)vr_walk_step(a.w, a.s, a.in, dt, hill, a.cfg, a.start, nullptr);
            (void)vr_step(b.s, b.in, dt, hill, b.cfg, b.start);
            CHECK(a.s.origin.x == b.s.origin.x);
            CHECK(a.s.origin.y == b.s.origin.y);
            CHECK(a.s.origin.z == b.s.origin.z);
            CHECK(a.s.origin.yaw == b.s.origin.yaw);
        }
    }
}
