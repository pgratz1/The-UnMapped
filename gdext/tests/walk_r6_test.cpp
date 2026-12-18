// V3D-15 r6 (Paul's headset run of 2026-12-18; spec 16.5 to 16.7): U438 to
// U441. The head pushed back out of solids when it leans into them, the
// jump on the right stick in VR, the stems of every tree blocking whatever
// their thickness, and the low mist's samples fixed in the world.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "terrain/flat_walk.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/vr_walk.hpp"
#include "terrain/walk_collide.hpp"
#include "terrain/wind.hpp"

using namespace unmapped::terrain;

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double DT = 1.0 / 72.0;
using P3 = std::array<double, 3>;

struct Mesh {
    std::vector<std::array<float, 3>> v;
    std::vector<std::int32_t> i;
};

void add_tube(Mesh& m, const P3& a, const P3& b, double r, int rings = 16, int seg = 12) {
    const P3 d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const P3 t{d[0] / len, d[1] / len, d[2] / len};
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

std::array<float, 16> placed(double scale) {
    std::array<float, 16> f{};
    f[0] = f[5] = f[10] = static_cast<float>(scale);
    return f;
}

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
    VrWalkEvents step(const CollideWorld* world) { return vr_walk_step(w, s, in, DT, ground, cfg, start, world); }
};

CollideWorld vr_world(std::vector<Shape>* shapes) {
    CollideWorld w;
    w.support = [](double, double) { return 0.0; };
    w.shapes_at = [shapes](double, double) { return static_cast<const std::vector<Shape>*>(shapes); };
    w.radius = VR_BODY_R_M;
    return w;
}

}  // namespace

TEST_CASE("U438 r6: a head leaning into a solid is pushed back, smoothly, and slides along it") {
    // Into a trunk 2 m north, leaning 1.8 m in the room over 20 frames.
    {
        std::vector<Shape> shapes = {Shape::circle(0.0, -2.0, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        (void)r.step(&w);
        bool pushed = false;
        for (int i = 0; i <= 40; ++i) {
            const double z0 = r.in.head.position.z;
            r.in.head.position = {0.0, 1.7, -1.8 * std::min(i, 20) / 20.0};
            const VrWalkEvents ev = r.step(&w);
            pushed = pushed || ev.pushed;
            CHECK(std::hypot(r.head().x, r.head().z + 2.0) >= 0.3 + VR_BODY_R_M - 1e-6);
            CHECK(ev.push <= std::abs(r.in.head.position.z - z0) + 1e-9);  // never more than the head moved
            CHECK(!ev.inside);
        }
        CHECK(pushed);
        CHECK(r.head().z == doctest::Approx(-2.0 + 0.3 + VR_BODY_R_M).epsilon(0.02));
        // Leaning back out: the head is free to go, the rig stays where it was put.
        const double oz = r.s.origin.z;
        for (int i = 0; i <= 20; ++i) {
            r.in.head.position = {0.0, 1.7, -1.8 + 1.8 * i / 20.0};
            (void)r.step(&w);
            CHECK(r.s.origin.z == doctest::Approx(oz));
        }
    }
    // Leaning past it at an angle slides round it (the head keeps its distance).
    {
        std::vector<Shape> shapes = {Shape::circle(0.15, -1.0, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        (void)r.step(&w);
        for (int i = 0; i <= 60; ++i) {
            r.in.head.position = {0.0, 1.7, -2.0 * i / 60.0};
            (void)r.step(&w);
            CHECK(std::hypot(r.head().x - 0.15, r.head().z + 1.0) >= 0.3 + VR_BODY_R_M - 1e-6);
        }
        CHECK(r.head().z < -1.3);  // past it
    }
    // A low rock (0.4 m) is stepped onto by a lean; a high one (0.9 m) pushes back.
    for (const double h : {0.4, 0.9}) {
        std::vector<Shape> shapes = {box_rock(-1.5, 1.5, -3.0, -0.6, h)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        (void)r.step(&w);
        for (int i = 0; i <= 60; ++i) {
            r.in.head.position = {0.0, 1.7, -1.0 * std::min(i, 20) / 20.0};
            (void)r.step(&w);
        }
        if (h < STEP_UP_M) {
            CHECK(r.head().z == doctest::Approx(-1.0).epsilon(1e-6));
            CHECK(r.w.feet == doctest::Approx(h).epsilon(1e-6));
        } else {
            CHECK(r.head().z >= -0.6 + VR_BODY_R_M - 0.02);
            CHECK(r.w.feet == doctest::Approx(0.0));
        }
    }
    // Starting inside (the head already in the trunk): not snapped out; a
    // lean deeper is held, a lean out is free.
    {
        std::vector<Shape> shapes = {Shape::circle(0.0, -0.3, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        VrWalkEvents ev = r.step(&w);
        CHECK(r.head().z == doctest::Approx(0.0));
        r.in.head.position = {0.0, 1.7, -0.1};
        ev = r.step(&w);
        CHECK(ev.inside);
        CHECK(r.head().z == doctest::Approx(0.0));
        r.in.head.position = {0.0, 1.7, 0.2};
        ev = r.step(&w);
        CHECK(r.head().z == doctest::Approx(0.3));
    }
    // Flying: leaning is free.
    {
        std::vector<Shape> shapes = {Shape::circle(0.0, -1.0, 0.3)};
        const CollideWorld w = vr_world(&shapes);
        VrRig r;
        r.in.a = true;
        (void)r.step(&w);
        r.in.a = false;
        REQUIRE(r.s.fly);
        r.in.head.position = {0.0, 1.7, -1.0};
        (void)r.step(&w);
        CHECK(r.head().z == doctest::Approx(-1.0));
    }
}

TEST_CASE("U439 r6: the right stick pushed up jumps (apex 1.5 m), once a push, on foot only; down does nothing") {
    std::vector<Shape> none;
    const CollideWorld w = vr_world(&none);
    const double apex_m = JUMP_MPS * JUMP_MPS / (2.0 * GRAVITY);
    // Held up for 3 s: one jump, apex 1.5 m, landed on the ground.
    {
        VrRig r;
        r.in.right = {0.0, 1.0};
        double apex = 0.0;
        int jumps = 0, lands = 0;
        for (int i = 0; i < 216; ++i) {
            const VrWalkEvents ev = r.step(&w);
            jumps += ev.jumped ? 1 : 0;
            lands += ev.landed ? 1 : 0;
            apex = std::max(apex, r.s.origin.y);
        }
        CHECK(jumps == 1);
        CHECK(lands == 1);
        CHECK(apex == doctest::Approx(apex_m).epsilon(0.02));
        CHECK(r.s.origin.y == doctest::Approx(0.0).epsilon(1e-3));
        CHECK(!r.w.air);
        // Released below VR_JUMP_OFF and pushed again: a second jump.
        r.in.right = {0.0, 0.2};
        (void)r.step(&w);
        r.in.right = {0.0, 0.9};
        CHECK(r.step(&w).jumped);
    }
    // A snap turn (x dominant, y above VR_JUMP_ON) does not jump but turns.
    {
        VrRig r;
        r.in.right = {0.9, 0.75};
        const VrWalkEvents ev = r.step(&w);
        CHECK(!ev.jumped);
        CHECK(ev.ev.turns == -1);
    }
    // Down does nothing on foot: the same as no input.
    {
        VrRig a, b;
        a.in.right = {0.0, -1.0};
        for (int i = 0; i < 72; ++i) {
            (void)a.step(&w);
            (void)b.step(&w);
            CHECK(a.s.origin.x == b.s.origin.x);
            CHECK(a.s.origin.y == b.s.origin.y);
            CHECK(a.s.origin.z == b.s.origin.z);
            CHECK(a.s.origin.yaw == b.s.origin.yaw);
        }
    }
    // Flying: up rises (fly), no jump.
    {
        VrRig r;
        r.in.a = true;
        (void)r.step(&w);
        r.in.a = false;
        r.in.right = {0.0, 1.0};
        const VrWalkEvents ev = r.step(&w);
        CHECK(!ev.jumped);
        CHECK(r.s.origin.y > 0.0);
        CHECK(!r.w.air);
    }
    // Onto a 0.9 m rock (above a step): jumped from 0.5 m off with the stick forward, it stands on it.
    {
        std::vector<Shape> shapes = {box_rock(-1.5, 1.5, -4.0, -1.0, 0.9)};
        const CollideWorld wr = vr_world(&shapes);
        VrRig r;
        r.s.origin.z = -0.2;
        r.in.left = {0.0, 1.0};
        for (int i = 0; i < 36; ++i) {
            (void)r.step(&wr);
        }
        CHECK(r.w.feet == doctest::Approx(0.0));  // stopped at its face
        r.in.right = {0.0, 1.0};
        bool landed = false;
        for (int i = 0; i < 144; ++i) {
            landed = r.step(&wr).landed || landed;
        }
        CHECK(landed);
        CHECK(r.w.feet == doctest::Approx(0.9).epsilon(1e-3));
        CHECK(r.head().z < -1.0);
        CHECK(r.s.origin.y == doctest::Approx(0.9).epsilon(2e-3));
    }
    // A branch over the head stops the rise (a bump).
    {
        std::vector<Shape> shapes;
        Slab sl;
        sl.y0 = 2.4;
        sl.y1 = 2.6;
        sl.o = convex_outline({{-1.0, -1.0}, {1.0, -1.0}, {1.0, 1.0}, {-1.0, 1.0}}, 0.0, 0.0, 0.0);
        shapes.push_back(Shape::tree({sl}, 0.0, 0.0));
        const CollideWorld wb = vr_world(&shapes);
        VrRig r;
        r.in.right = {0.0, 1.0};
        bool bumped = false;
        double apex = 0.0;
        for (int i = 0; i < 144; ++i) {
            bumped = r.step(&wb).bumped || bumped;
            apex = std::max(apex, r.s.origin.y);
        }
        CHECK(bumped);
        CHECK(apex < 0.4);
        CHECK(r.s.origin.y == doctest::Approx(0.0).epsilon(1e-3));
    }
    // --no-collide: the jump works, and after it the step is V3D-11's again.
    {
        VrRig a, b;
        a.in.right = {0.0, 1.0};
        double apex = 0.0;
        for (int i = 0; i < 144; ++i) {
            (void)vr_walk_step(a.w, a.s, a.in, DT, a.ground, a.cfg, a.start, nullptr);
            apex = std::max(apex, a.s.origin.y);
        }
        CHECK(apex == doctest::Approx(apex_m).epsilon(0.02));
        CHECK(a.w.lift == 0.0);
        a.in.right = b.in.right = {0.0, 0.0};
        a.in.left = b.in.left = {0.3, 1.0};
        b.s = a.s;
        for (int i = 0; i < 50; ++i) {
            (void)vr_walk_step(a.w, a.s, a.in, DT, a.ground, a.cfg, a.start, nullptr);
            (void)vr_step(b.s, b.in, DT, b.ground, b.cfg, b.start);
            CHECK(a.s.origin.x == b.s.origin.x);
            CHECK(a.s.origin.y == b.s.origin.y);
            CHECK(a.s.origin.z == b.s.origin.z);
        }
    }
}

TEST_CASE("U440 r6: the stem of every tree blocks whatever its thickness; thin branches still pass") {
    const Body body = body_at(0.0, PLAYER_R);
    const auto blocks = [&](const TreeProfile& prof, double scale, WalkVec2 q) {
        const std::array<float, 16> f = placed(scale);
        std::vector<Shape> out;
        place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, out, THICK_WOOD_M);
        return !out.empty() && inside(out.front(), q, body);
    };
    // A sapling: a stem of 0.08 m to 4 m, thin branches east at 1.2 m and west at 1.7 m.
    {
        Mesh m;
        add_tube(m, {0.0, 0.0, 0.0}, {0.0, 4.0, 0.0}, 0.04, 24, 10);
        add_tube(m, {0.02, 1.2, 0.0}, {1.6, 1.5, 0.0}, 0.015, 16, 6);
        add_tube(m, {-0.02, 1.7, 0.0}, {-1.6, 2.1, 0.0}, 0.015, 16, 6);
        const TreeProfile prof = tree_profile(m.v, m.i);
        for (const double scale : {0.5, 1.0, 2.0}) {
            CHECK(blocks(prof, scale, {0.0, 0.0}));
            CHECK(blocks(prof, scale, {0.3, 0.05}));
            CHECK(!blocks(prof, scale, {1.2 * scale, 0.0}));   // under the east branch
            CHECK(!blocks(prof, scale, {-1.2 * scale, 0.0}));  // under the west branch
        }
    }
    // A thin stem leaning 20 degrees is followed up through the body's height.
    {
        Mesh m;
        const double lean = std::tan(20.0 * PI / 180.0);
        add_tube(m, {0.0, 0.0, 0.0}, {3.0 * lean, 3.0, 0.0}, 0.05, 24, 10);
        const TreeProfile prof = tree_profile(m.v, m.i);
        std::vector<Shape> out;
        const std::array<float, 16> f = placed(1.0);
        place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, out, THICK_WOOD_M);
        REQUIRE(out.size() == 1);
        for (const double y : {0.8, 1.4, 2.0}) {
            Body b = body_at(y - 0.7, PLAYER_R);
            b.head = y + 0.1;
            CHECK(inside(out.front(), WalkVec2{y * lean, 0.0}, b));
        }
    }
    // Two stems from the foot (a clump): both block.
    {
        Mesh m;
        add_tube(m, {-0.6, 0.0, 0.0}, {-0.7, 3.0, 0.0}, 0.05, 24, 10);
        add_tube(m, {0.6, 0.0, 0.0}, {0.7, 3.0, 0.0}, 0.05, 24, 10);
        const TreeProfile prof = tree_profile(m.v, m.i);
        CHECK(blocks(prof, 1.0, {-0.65, 0.0}));
        CHECK(blocks(prof, 1.0, {0.65, 0.0}));
    }
}

TEST_CASE("U441 r15 (V3D-14 7.11): the low mist's samples are fixed in the world, not to the eye") {
    // Two eyes on one ray towards a world point P, 4 m apart: the samples
    // past the nearer one's start lie at the same world points with the same
    // weights, so the mist there is the same seen from either.
    const P3 dir0{0.55, -0.08, -0.83};
    const double dl = std::sqrt(dir0[0] * dir0[0] + dir0[1] * dir0[1] + dir0[2] * dir0[2]);
    const P3 dir{dir0[0] / dl, dir0[1] / dl, dir0[2] / dl};
    const P3 e1{3017.3, 201.7, -1488.6};
    const P3 e2{e1[0] + 4.0 * dir[0], e1[1] + 4.0 * dir[1], e1[2] + 4.0 * dir[2]};
    const double b = 30.0;
    const std::vector<MistSample> s1 = mist_march_samples(e1, dir, 0.3, b);
    const std::vector<MistSample> s2 = mist_march_samples(e2, dir, 0.3, b - 4.0);
    // World points keyed by family and position (mm).
    const auto key = [&](const P3& e, const MistSample& m) {
        return std::array<long long, 4>{m.family, std::llround((e[0] + dir[0] * m.s) * 1000.0), std::llround((e[1] + dir[1] * m.s) * 1000.0),
                                        std::llround((e[2] + dir[2] * m.s) * 1000.0)};
    };
    std::map<std::array<long long, 4>, double> from1;
    for (const MistSample& m : s1) {
        if (m.s >= 4.3 && m.s <= b) {
            from1[key(e1, m)] = m.weight;
        }
    }
    int same = 0, compared = 0;
    for (const MistSample& m : s2) {
        if (m.s < 0.3 || m.s + 4.0 > b - 1e-6) {
            continue;
        }
        ++compared;
        const auto it = from1.find(key(e2, m));
        if (it != from1.end() && std::abs(it->second - m.weight) < 1e-6) {
            ++same;
        }
    }
    CHECK(compared >= 6);
    CHECK(same == compared);
    // Every sample lies on its family's world plane.
    for (const MistSample& m : s1) {
        const int axis = m.family == 0 ? 0 : m.family == 1 ? 2 : 1;
        const double spacing = m.family == 2 ? MIST_SLICE_Y_M : MIST_SLICE_M;
        const double c = e1[static_cast<std::size_t>(axis)] + dir[static_cast<std::size_t>(axis)] * m.s;
        CHECK(std::abs(c / spacing - std::round(c / spacing)) < 1e-6);
    }
    // A world-fixed field integrated from both eyes over the shared segment
    // agrees; the r12 layout (5 steps at fixed distances from the eye) does not.
    const auto field = [](double x, double z) { return 0.5 + 0.5 * std::sin(x * 1.3) * std::cos(z * 0.9); };
    double t1 = 0.0, t2 = 0.0;
    for (const MistSample& m : s1) {
        if (m.s >= 4.3) {
            t1 += m.weight * field(e1[0] + dir[0] * m.s, e1[2] + dir[2] * m.s);
        }
    }
    for (const MistSample& m : s2) {
        if (m.s >= 0.3) {
            t2 += m.weight * field(e2[0] + dir[0] * m.s, e2[2] + dir[2] * m.s);
        }
    }
    CHECK(t1 == doctest::Approx(t2).epsilon(1e-6));
    // The r12 layout (5 steps at fixed distances from the eye, over each
    // eye's own range): no sample of the nearer eye is at a world point of
    // the farther one's.
    const auto old_points = [&](const P3& e, double bb) {
        std::vector<P3> pts;
        for (int i = 0; i < 5; ++i) {
            const double fm = (i + 0.5) / 5.0;
            const double s = 0.3 + (bb - 0.3) * fm * fm;
            pts.push_back({e[0] + dir[0] * s, e[1] + dir[1] * s, e[2] + dir[2] * s});
        }
        return pts;
    };
    int old_same = 0;
    for (const P3& p : old_points(e2, b - 4.0)) {
        for (const P3& q : old_points(e1, b)) {
            old_same += std::abs(p[0] - q[0]) + std::abs(p[2] - q[2]) < 0.01 ? 1 : 0;
        }
    }
    MESSAGE("U441 the shared segment from two eyes 4 m apart: world planes ", t1, " and ", t2, " (", same, " of ", compared,
            " samples at the same world points); the r12 march ", old_same, " of 5");
    // The weights sum to the ray's length (the planes cover it), within one spacing.
    double wsum = 0.0;
    for (const MistSample& m : s1) {
        wsum += m.weight;
    }
    CHECK(std::abs(wsum - (b - 0.3)) < MIST_SLICE_M / std::min(std::abs(dir[0]), std::abs(dir[2])) + 1e-6);
}
