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
#include <string>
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

TEST_CASE("U441 r16 (V3D-14 7.11): the low mist's intervals are fixed in the world and its depth has no steps") {
    // r15: samples on world-fixed planes (the mist no longer moved with the
    // head). r16 (Paul's run of 2026-12-18: hard lines in the mist, a V on the
    // lake): each world-fixed interval is clipped to the ray and takes the
    // column's exact mean, so the depth is continuous in the ray's end and
    // the slab's floor, and the pattern is still fixed in the world.
    const auto unit = [](P3 d) {
        const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        return P3{d[0] / l, d[1] / l, d[2] / l};
    };
    const auto at = [](const P3& e, const P3& d, double s) { return P3{e[0] + d[0] * s, e[1] + d[1] * s, e[2] + d[2] * s}; };
    const auto coord = [](const P3& q, int family) { return family == 0 ? q[0] : family == 1 ? q[2] : q[1]; };
    // 1. Two eyes 4 m apart on one ray: every interval that lies inside the
    // part of the ray both share, in the same tier for both, is the same
    // world interval with the same sample point and weight.
    for (const P3 dir0 : {P3{0.55, -0.08, -0.83}, P3{-0.7, -0.1, 0.68}, P3{0.3, -0.5, 0.2}}) {
        const P3 dir = unit(dir0);
        const P3 e1{3017.3, 201.7, -1488.6};
        const P3 e2 = at(e1, dir, 4.0);
        const double b = 30.0;
        const std::vector<MistSample> s1 = mist_march_samples(e1, dir, 0.3, b);
        const std::vector<MistSample> s2 = mist_march_samples(e2, dir, 0.3, b - 4.0);
        const auto key = [&](const P3& e, const MistSample& m) {
            const P3 q = at(e, dir, m.s), l = at(e, dir, m.lo), h = at(e, dir, m.hi);
            return std::array<long long, 8>{m.family, std::llround(m.spacing * 10.0), std::llround(q[0] * 1000.0), std::llround(q[1] * 1000.0),
                                            std::llround(q[2] * 1000.0), std::llround(l[1] * 1000.0), std::llround(h[1] * 1000.0), std::llround(m.weight * 1.0e6)};
        };
        std::map<std::array<long long, 8>, int> from1;
        for (const MistSample& m : s1) {
            from1[key(e1, m)] += 1;
        }
        int same = 0, compared = 0;
        for (const MistSample& m : s2) {
            // Wholly in the shared part (from 4.3 m of the farther eye), in
            // both ranges and, for x and z, in the same tier for both eyes;
            // for y, short of the cap's fade from the nearer eye too.
            const double lo1 = m.lo + 4.0, hi1 = m.hi + 4.0;
            const double dc = std::abs(dir[m.family == 0 ? 0 : m.family == 1 ? 2 : 1]);
            const bool whole = std::abs((m.hi - m.lo) - m.spacing / dc) < 1e-9;
            const bool fine2 = m.hi <= MIST_SPLIT_M + 1e-9, fine1 = hi1 <= MIST_SPLIT_M + 1e-9;
            const bool coarse2 = m.lo >= MIST_SPLIT_M - 1e-9, coarse1 = lo1 >= MIST_SPLIT_M - 1e-9;
            const bool tier = m.family == 2 ? (lo1 - 0.3) * dc / m.spacing < MIST_SLICE_Y_CAP - 1.0 : (fine1 && fine2) || (coarse1 && coarse2);
            if (!whole || lo1 < 0.3 || hi1 > b || !tier) {
                continue;
            }
            ++compared;
            same += from1.count(key(e2, m)) > 0 ? 1 : 0;
        }
        MESSAGE("U441 dir ", dir[0], " ", dir[1], " ", dir[2], ": ", same, " of ", compared, " whole intervals the same world intervals from both eyes");
        CHECK(compared >= 1);
        CHECK(same == compared);
        // 2. Every sample lies on a world-fixed half-plane of its family.
        for (const MistSample& m : s1) {
            const double c = coord(at(e1, dir, m.s), m.family) / m.spacing - 0.5;
            CHECK(std::abs(c - std::round(c)) < 1e-6);
        }
        // 3. The family weights sum to 1 and each family's intervals tile [a, b] once.
        std::array<double, 3> len{}, w{};
        for (const MistSample& m : s1) {
            len[static_cast<std::size_t>(m.family)] += m.hi - m.lo;
            w[static_cast<std::size_t>(m.family)] = std::max(w[static_cast<std::size_t>(m.family)], m.weight);
        }
        double wsum = 0.0;
        for (int f = 0; f < 3; ++f) {
            wsum += w[static_cast<std::size_t>(f)];
            if (w[static_cast<std::size_t>(f)] > 0.0 && f < 2) {
                CHECK(len[static_cast<std::size_t>(f)] == doctest::Approx(b - 0.3).epsilon(1e-9));
            }
        }
        CHECK(wsum == doctest::Approx(1.0).epsilon(1e-9));
    }
    // 4. The column mean is the profile's mean (numerically) and the profile.
    for (const double thick : {0.9, 1.5, 2.1}) {
        for (const auto& hh : {std::array<double, 2>{-0.8, 0.1}, std::array<double, 2>{0.2, 0.6}, std::array<double, 2>{-0.3, 2.5}, std::array<double, 2>{1.9, 0.0},
                               std::array<double, 2>{0.3, 0.3004}}) {
            double sum = 0.0;
            const int n = 4000;
            for (int i = 0; i < n; ++i) {
                sum += mist_column(hh[0] + (hh[1] - hh[0]) * (i + 0.5) / n, thick);
            }
            CHECK(mist_column_mean(hh[0], hh[1], thick) == doctest::Approx(sum / n).epsilon(1e-3));
        }
    }
    // 5. No steps: the optical depth of a world-fixed field with the column
    // profile (floor at y 0, the eye 1.2 m up, rays falling to the ground)
    // as the ray's end, or the floor, moves by 1 mm. r15's point samples
    // dropped a whole spacing's weight when a plane crossed the end.
    const auto field = [](double x, double z) { return 0.5 + 0.5 * std::sin(x * 1.3) * std::cos(z * 0.9); };
    const auto tau = [&](const P3& e, const P3& d, double b, double floor_y) {
        double t = 0.0;
        for (const MistSample& m : mist_march_samples(e, d, 0.3, b)) {
            const P3 q = at(e, d, m.s);
            const double h0 = e[1] + d[1] * m.lo - floor_y, h1 = e[1] + d[1] * m.hi - floor_y;
            t += m.weight * field(q[0], q[2]) * mist_column_mean(h0, h1, MIST_TOP_M) * (m.hi - m.lo);
        }
        return t;
    };
    const auto tau_r15 = [&](const P3& e, const P3& d, double b, double floor_y) {
        // r15: point samples on x planes every 2.5 m, each weighing a whole spacing.
        double t = 0.0;
        const double ds = 2.5 / std::abs(d[0]);
        const double ea = (e[0] + d[0] * 0.3) / 2.5;
        double s = ((d[0] > 0.0 ? std::ceil(ea) : std::floor(ea)) * 2.5 - e[0]) / d[0];
        for (; s <= b; s += ds) {
            const P3 q = at(e, d, s);
            t += field(q[0], q[2]) * mist_column(q[1] - floor_y, MIST_TOP_M) * ds;
        }
        return t;
    };
    // Continuity: the largest change for 0.1 mm is about a tenth of that for
    // 1 mm (a step would give the same for both).
    const auto largest = [](const std::function<double(double)>& f, double from, double to, double h) {
        double best = 0.0, prev = f(from);
        for (double x = from + h; x < to; x += h) {
            const double v = f(x);
            best = std::max(best, std::abs(v - prev));
            prev = v;
        }
        return best;
    };
    for (const P3 dir0 : {P3{0.9, -0.08, -0.3}, P3{0.6, -0.35, 0.55}, P3{0.2, -0.6, -0.3}}) {
        const P3 dir = unit(dir0);
        const P3 eye{811.4, 1.2, -2037.9};
        const auto by_end = [&](double b) { return tau(eye, dir, b, 0.0); };
        const auto by_end15 = [&](double b) { return tau_r15(eye, dir, b, 0.0); };
        const auto by_floor = [&](double f) { return tau(eye, dir, 25.0, f); };
        const double e1 = largest(by_end, 2.0, 30.0, 1e-3), e01 = largest(by_end, 2.0, 30.0, 1e-4);
        const double r1 = largest(by_end15, 2.0, 30.0, 1e-3), r01 = largest(by_end15, 2.0, 30.0, 1e-4);
        const double f1 = largest(by_floor, -0.6, 0.6, 1e-3), f01 = largest(by_floor, -0.6, 0.6, 1e-4);
        MESSAGE("U441 dir ", dir[0], " ", dir[1], " ", dir[2], ": largest change of the depth for 1 mm and 0.1 mm of ray end ", e1, ", ", e01,
                " (r15 layout ", r1, ", ", r01, "); of floor ", f1, ", ", f01);
        CHECK(e01 <= 0.2 * e1 + 1e-9);
        CHECK(f01 <= 0.2 * f1 + 1e-9);
    }
}

TEST_CASE("U442 r7 (16.5): pulling the head back out of a solid never moves the rig") {
    // Paul's headset run (2026-12-18, r6): leaning into a trunk pushed him
    // back as it should, but pulling back out stuck a little ("the world came
    // with me"). A lean 0.3 m past the touch, the head dipping 0.1 m as a
    // lean does, then the same back in steps: while the head retreats the
    // rig origin stays where the push left it, and the head is never inside.
    const auto tree_shape = [](double lean_deg, double r, double flare) {
        Mesh m;
        const double t = std::tan(lean_deg * PI / 180.0);
        add_tube(m, {0.0, 0.0, 0.0}, {0.0, 0.6, 0.0}, r + flare, 8, 16);
        add_tube(m, {0.0, 0.0, 0.0}, {-4.0 * t, 4.0, 0.0}, r, 24, 16);
        add_tube(m, {-1.6 * t, 1.6, 0.0}, {-1.8, 1.9, 0.3}, 0.15, 16, 10);  // a thick low branch to the west
        const TreeProfile prof = tree_profile(m.v, m.i);
        std::vector<Shape> out;
        const std::array<float, 16> f = placed(1.0);
        place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, out, THICK_WOOD_M);
        return out;
    };
    struct Case {
        const char* name;
        std::vector<Shape> shapes;
        double angle;  // the lean's direction, degrees off north
    };
    std::vector<Case> cases;
    cases.push_back({"circle", {Shape::circle(0.0, 0.0, 0.3)}, 0.0});
    cases.push_back({"circle at an angle", {Shape::circle(0.0, 0.0, 0.3)}, 25.0});
    cases.push_back({"leaning tree", tree_shape(12.0, 0.22, 0.08), 0.0});
    cases.push_back({"leaning tree at an angle", tree_shape(12.0, 0.22, 0.08), -30.0});
    cases.push_back({"rock", {box_rock(-0.8, 0.8, -0.4, 0.4, 1.2)}, 10.0});
    for (Case& c : cases) {
        VrRig r;
        r.s.origin.z = 1.0;  // the head starts 1 m south of the solid's centre (the world origin)
        const CollideWorld w = vr_world(&c.shapes);
        (void)r.step(&w);
        const double ux = std::sin(c.angle * PI / 180.0), uz = -std::cos(c.angle * PI / 180.0);
        // Find the touch: the lean's length when the head is first pushed.
        double touch = -1.0;
        {
            VrRig probe = r;
            for (int i = 1; i <= 200 && touch < 0.0; ++i) {
                const double d = 0.01 * i;
                probe.in.head.position = {ux * d, 1.7, uz * d};
                if (probe.step(&w).pushed) {
                    touch = d;
                }
            }
        }
        REQUIRE_MESSAGE(touch > 0.0, c.name);
        const double deepest = touch + 0.3;
        int inside = 0;
        const auto head_inside = [&](const VrRig& rr) {
            const VrVec3 h = rr.head();
            Body b;
            b.f = rr.w.feet;
            b.climb = STEP_UP_M;
            b.head = rr.s.origin.y + rr.in.head.position.y + BODY_TOP_M;
            b.r = w.radius;
            return !free_at(w, WalkVec2{h.x, h.z}, b) && penetration(w, WalkVec2{h.x, h.z}, b) > VR_TOUCH_M;
        };
        for (int i = 0; i <= 30; ++i) {
            const double d = deepest * std::min(i, 20) / 20.0;
            r.in.head.position = {ux * d, 1.7 - 0.1 * d / deepest, uz * d};
            const VrWalkEvents ev = r.step(&w);
            inside += ev.inside || head_inside(r) ? 1 : 0;
        }
        CHECK_MESSAGE(inside == 0, c.name);
        const double ox = r.s.origin.x, oz = r.s.origin.z;
        CHECK_MESSAGE(std::hypot(ox, oz - 1.0) > 0.1, c.name);  // the lean was pushed back (less where it slid)
        double drift = 0.0;
        for (int i = 1; i <= 30; ++i) {
            const double d = deepest * (1.0 - std::min(i, 20) / 20.0);
            r.in.head.position = {ux * d, 1.7 - 0.1 * d / deepest, uz * d};
            const VrWalkEvents ev = r.step(&w);
            inside += ev.inside || head_inside(r) ? 1 : 0;
            drift = std::max(drift, std::hypot(r.s.origin.x - ox, r.s.origin.z - oz));
        }
        MESSAGE("U442 ", std::string(c.name), ": touch at ", touch, " m, pushed back ", std::hypot(ox, oz - 1.0), " m, the rig moved ", drift, " m while the head retreated");
        CHECK_MESSAGE(drift < 1e-9, c.name);
        CHECK_MESSAGE(inside == 0, c.name);
    }
}

TEST_CASE("U443 r7 (16.5a): the VR jump's view follows the flat walk's arc frame by frame, the landing frame too") {
    // Paul (2026-12-18): "something about the arc doesn't quite seem right".
    // The view in the air is the ballistic arc of JUMP_MPS and GRAVITY with
    // no lag and no rate limit (the step lift's smoothing is for steps), and
    // the landing frame puts it on the ground at once.
    std::vector<Shape> none;
    const CollideWorld w = vr_world(&none);
    VrRig r;
    (void)r.step(&w);
    const double y0 = r.s.origin.y;
    r.in.right = {0.0, 1.0};
    int n = 0;
    bool landed = false;
    double worst = 0.0;
    for (int i = 1; i <= 120 && !landed; ++i) {
        const VrWalkEvents ev = r.step(&w);
        r.in.right = {0.0, 0.0};
        const double t = i * DT;
        const double arc = std::max(0.0, JUMP_MPS * t - 0.5 * GRAVITY * t * t);
        landed = ev.landed;
        const double got = r.s.origin.y - y0;
        worst = std::max(worst, std::abs(got - (landed ? 0.0 : arc)));
        n = i;
    }
    MESSAGE("U443 the view against the arc: largest difference ", worst, " m over ", n, " frames (", n * DT, " s; the arc's ", 2.0 * JUMP_MPS / GRAVITY, " s)");
    CHECK(landed);
    CHECK(worst < 1e-9);
    CHECK(n * DT == doctest::Approx(2.0 * JUMP_MPS / GRAVITY).epsilon(0.03));
}

TEST_CASE("U444 r7 (16.5a): a head inside a tree that moves away from it never moves the rig") {
    // The body's height changes between frames (the head dips and rises, the
    // feet follow the ground), so a lean resolved last frame can start this
    // one inside other slabs of a tree. Heads placed inside leaning trees
    // (with a flare and a thick branch at head height) at 16 bearings, three
    // distances and two heights move out radially over 20 frames, rising: no
    // frame whose move has no part against the push-out direction there moves
    // the rig. r6's rule (a substep only when the penetration does not grow)
    // moved it in 54 of these 576 retreats, by up to 0.03 m a frame.
    int moved_cases = 0, cases = 0;
    double worst = 0.0;
    for (const double lean : {0.0, 15.0, 30.0}) {
        for (const double flare : {0.0, 0.15}) {
            Mesh m;
            const double t = std::tan(lean * PI / 180.0);
            add_tube(m, {0.0, 0.0, 0.0}, {0.0, 0.6, 0.0}, 0.2 + flare, 8, 16);
            add_tube(m, {0.0, 0.0, 0.0}, {-4.0 * t, 4.0, 0.0}, 0.2, 24, 16);
            add_tube(m, {-1.6 * t, 1.6, 0.0}, {-1.6 * t + 0.9, 1.95, 0.9}, 0.14, 16, 10);
            const TreeProfile prof = tree_profile(m.v, m.i);
            std::vector<Shape> shapes;
            const std::array<float, 16> f = placed(1.0);
            place_tree_body(prof, f.data(), 0.0, 0.0, 0.0, shapes, THICK_WOOD_M);
            const CollideWorld w = vr_world(&shapes);
            for (int a = 0; a < 16; ++a) {
                for (const double r0 : {0.3, 0.4, 0.5}) {
                    for (const double hy : {1.4, 1.7}) {
                        const double ang = a * PI / 8.0;
                        const double hx = r0 * std::cos(ang), hz = r0 * std::sin(ang);
                        VrRig r;
                        r.s.origin.x = hx;
                        r.s.origin.z = hz;
                        r.in.head.position = {0.0, hy, 0.0};
                        (void)r.step(&w);
                        double drift = 0.0;
                        const auto nrm_at = [&](const VrRig& rr) {
                            const VrVec3 h = rr.head();
                            Body bb;
                            bb.f = rr.w.feet; bb.climb = STEP_UP_M; bb.head = rr.s.origin.y + rr.in.head.position.y + BODY_TOP_M; bb.r = w.radius;
                            double nx = 0.0, nz = 0.0;
                            for (const Shape& s : shapes) {
                                if (inside(s, WalkVec2{h.x, h.z}, bb)) {
                                    const WalkVec2 o = push_out(s, WalkVec2{h.x, h.z}, bb);
                                    const double l = std::hypot(o.x - h.x, o.z - h.z);
                                    if (l > 1e-12) { nx += (o.x - h.x) / l; nz += (o.z - h.z) / l; }
                                }
                            }
                            return std::array<double, 3>{nx, nz, std::hypot(nx, nz)};
                        };
                        for (int i = 1; i <= 20; ++i) {
                            const std::array<double, 3> n0 = nrm_at(r);
                            const double px = r.s.origin.x, pz = r.s.origin.z;
                            const double d = 0.6 * i / 20.0;
                            const VrVec3 prevl = r.in.head.position;
                            r.in.head.position = {d * std::cos(ang), hy + (1.75 - hy) * i / 20.0, d * std::sin(ang)};
                            const double mx = r.in.head.position.x - prevl.x, mz = r.in.head.position.z - prevl.z;
                            (void)r.step(&w);
                            if (n0[2] > 1e-9 && mx * n0[0] + mz * n0[1] >= 0.0) {
                                drift = std::max(drift, std::hypot(r.s.origin.x - px, r.s.origin.z - pz));  // a frame moving away moved the rig
                            }
                        }
                        ++cases;
                        if (drift > 1e-6) {
                            ++moved_cases;
                            worst = std::max(worst, drift);
                        }
                    }
                }
            }
        }
    }
    MESSAGE("U444 retreats from inside a tree: ", moved_cases, " of ", cases, " moved the rig on a frame moving away, at most ", worst, " m");
    CHECK(cases == 576);
    CHECK(moved_cases == 0);
}
