// V3D-15 r11 (Paul's headset run of 2026-12-19 after r10; spec 16.11): U474
// the view follows the feet exactly along a rock (no lag over falling
// ground), U475 a step's ease never puts the eye within VR_EYE_CLEAR_M of a
// surface round the head, U476 a landing from flight inside a rock is a
// placement, U477 stepping down the feet stop where the body fits.

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "terrain/vr_move.hpp"
#include "terrain/vr_walk.hpp"
#include "terrain/walk_collide.hpp"

using namespace unmapped::terrain;

namespace {
using P3 = std::array<double, 3>;
constexpr double DT = 1.0 / 90.0;
constexpr double SEATED_HEAD = 1.19;  // Paul's head over the room's floor, no --vr-eye

// A closed box from `y0` to `h` as a rock shape on flat ground at 0.
Shape box(double x0, double x1, double z0, double z1, double h, const std::function<double(double, double)>& ground = [](double, double) { return 0.0; }, double y0 = -0.1) {
    std::vector<P3> pts, tris;
    const P3 c[8] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {x0, h, z0}, {x1, h, z0}, {x1, h, z1}, {x0, h, z1}};
    const int faces[][3] = {{4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
    for (const auto& f : faces) {
        for (const int k : f) {
            tris.push_back(c[k]);
        }
    }
    for (double y = y0; y <= h + 1e-9; y += 0.1) {
        for (double x = x0; x <= x1 + 1e-9; x += 0.1) {
            pts.push_back({x, y, z0});
            pts.push_back({x, y, z1});
        }
        for (double z = z0; z <= z1 + 1e-9; z += 0.1) {
            pts.push_back({x0, y, z});
            pts.push_back({x1, y, z});
        }
    }
    for (double x = x0; x <= x1 + 1e-9; x += 0.25) {
        for (double z = z0; z <= z1 + 1e-9; z += 0.25) {
            pts.push_back({x, h, z});
        }
    }
    return Shape::rock_solid(rock_body(pts, 0.5 * (x0 + x1), 0.5 * (z0 + z1), ground, tris), ObstacleWhat::rock);
}

CollideWorld world_of(std::vector<Shape>* shapes, VrGround ground = [](double, double) { return 0.0; }) {
    CollideWorld w;
    w.support = std::move(ground);
    w.shapes_at = [shapes](double, double) { return static_cast<const std::vector<Shape>*>(shapes); };
    w.radius = VR_BODY_R_M;
    return w;
}

struct Rig {
    VrState s;
    VrWalk w;
    VrConfig cfg;
    VrStart start;
    VrInput in;
    VrGround ground = [](double, double) { return 0.0; };
    Rig() {
        cfg.bound = 1.0e6;
        in.focused = true;
        in.head.position = {-0.1, SEATED_HEAD, 0.1};
    }
    void place(const CollideWorld& world) {
        s = vr_start_state(start, in.head, ground, cfg);
        vr_walk_place(w, s, in.head, ground, cfg, &world);
    }
    [[nodiscard]] VrVec3 head() const { return origin_point(s.origin, in.head.position); }
};
}  // namespace

TEST_CASE("U474 r11: VR seated, running over a rock top while the ground falls away, the eye stays its height over the feet") {
    // U471's scene: the ground falls 1 m a metre toward +x; a block 8 m long
    // stands from it, its top at 0, flush with the ground at x = 0.
    const auto ground = [](double x, double) { return -x; };
    std::vector<Shape> shapes = {box(0.0, 8.0, -4.0, 4.0, 0.0, ground, -12.0)};
    const CollideWorld w = world_of(&shapes, ground);
    Rig r;
    r.ground = ground;
    r.start.x = 0.5;
    r.start.heading_deg = 90.0;
    r.in.left = {0.0, 1.0};
    r.in.grip = 1.0;
    r.place(w);
    // Stand on the top.
    const double g0 = ground(r.head().x, 0.0);
    r.s.origin.y += 0.0 - r.w.feet;
    r.w.lift += 0.0 - r.w.feet;
    r.w.feet = 0.0;
    r.w.ground_f = 0.0;
    (void)g0;
    double worst = 1.0e9;
    int frames = 0;
    for (int f = 0; f < 100; ++f) {
        (void)vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
        if (r.head().x > 7.5) {
            break;
        }
        ++frames;
        worst = std::min(worst, r.head().y - r.w.feet);
    }
    INFO("the eye's least height over the feet " << worst << " in " << frames << " frames");
    CHECK(frames > 60);
    CHECK(worst >= SEATED_HEAD - 1e-6);  // r10: down to 1.19 - 0.6
}

TEST_CASE("U475 r11: VR seated, a step's ease never brings the eye within the clearance of a surface round the head") {
    // Stairs of rock: 0.55 m, then 1.1 m 0.4 m further (the body stops at its
    // edge: the 1.65 m one behind it), then 1.65 m. Stood on the first, the
    // head is within VR_EYE_CLEAR_R_M of the second's top while the view
    // still eases up.
    std::vector<Shape> shapes = {box(-2.0, 2.0, -6.0, -1.5, 0.55), box(-2.0, 2.0, -6.0, -1.9, 1.10), box(-2.0, 2.0, -6.0, -2.3, 1.65)};
    const CollideWorld w = world_of(&shapes);
    for (const double grip : {0.0, 1.0}) {
        Rig r;
        r.in.left = {0.0, 1.0};
        r.in.grip = grip;
        r.place(w);
        double worst = 1.0e9, lag = 0.0, feet_hi = 0.0;
        for (int f = 0; f < 200; ++f) {
            (void)vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
            const VrVec3 h = r.head();
            const double near = vr_surface_near(w, r.ground, h.x, h.z, r.w.feet + STEP_UP_M);
            worst = std::min(worst, h.y - near);
            lag = std::max(lag, r.w.feet + SEATED_HEAD - h.y);
            feet_hi = std::max(feet_hi, r.w.feet);
        }
        INFO("grip " << grip << ": the eye's least height over the surfaces round it " << worst << ", the largest lag " << lag);
        CHECK(feet_hi >= 0.55 - 1e-3);  // on the first
        CHECK(worst >= VR_EYE_CLEAR_M - 1e-6);
        CHECK(lag > 0.05);  // the steps are still eased
        CHECK(lag <= VR_LIFT_LAG_M + 1e-6);
    }
}

TEST_CASE("U476 r11: VR, landing from flight inside a rock is a placement at the nearest free place") {
    std::vector<Shape> shapes = {box(-2.0, 2.0, -6.0, -2.0, 3.0)};
    const CollideWorld w = world_of(&shapes);
    Rig r;
    r.place(w);
    r.in.a = true;
    (void)vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
    r.in.a = false;
    REQUIRE(r.s.fly);
    r.in.left = {0.0, 1.0};  // fly north into the block, 1.2 m up (through it)
    for (int i = 0; i < 45; ++i) {
        (void)vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
    }
    r.in.left = {0.0, 0.0};
    (void)vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
    REQUIRE(r.head().z < -3.0);  // inside the block's outline
    r.in.a = true;
    const VrWalkEvents ev = vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
    r.in.a = false;
    CHECK_FALSE(r.s.fly);
    CHECK(ev.placed);
    const VrVec3 h = r.head();
    Body b = body_at(r.w.feet, VR_BODY_R_M);
    CHECK(free_at(w, WalkVec2{h.x, h.z}, b));
    // On the top (it stands 3 m over the ground: within the placement's reach only as a free place beside it) or beside the block.
    CHECK((r.w.feet == doctest::Approx(3.0).epsilon(1e-3) || h.z > -2.0 + VR_BODY_R_M - 0.02 || h.z < -6.0 - VR_BODY_R_M + 0.02 || std::abs(h.x) > 2.0 + VR_BODY_R_M - 0.02));
}

TEST_CASE("U477 r11: VR, stepping down into a gap narrower than the body the feet stop where it fits, and the next move never starts inside") {
    // A 0.5 m block, a 0.1 m gap, a 1.05 m block: in the gap the ground (0)
    // lies 1.05 m under the far block, so the body could not stand on it.
    std::vector<Shape> shapes = {box(-2.0, 2.0, -3.0, -0.5, 0.5), box(-2.0, 2.0, -6.0, -3.1, 1.05)};
    const CollideWorld w = world_of(&shapes);
    Rig r;
    r.start.z = -1.5;
    r.place(w);
    REQUIRE(r.w.feet == doctest::Approx(0.5).epsilon(1e-3));
    r.in.left = {0.0, 1.0};
    int inside = 0, rims = 0;
    double low = 1.0e9;
    for (int f = 0; f < 250; ++f) {
        const VrWalkEvents ev = vr_walk_step(r.w, r.s, r.in, DT, r.ground, r.cfg, r.start, &w, false);
        inside += ev.inside ? 1 : 0;
        rims += ev.rim ? 1 : 0;
        const VrVec3 h = r.head();
        if (h.z < -3.0 && h.z > -3.1) {
            low = std::min(low, r.w.feet);
        }
    }
    INFO("rim frames " << rims << ", the feet's lowest over the gap " << low);
    CHECK(inside == 0);
    CHECK(rims > 0);
    CHECK(low >= 0.45 - 1e-6);  // not down to the ground in the gap
    // Held at the rim (the far block's top a full step above it: the outline
    // levels of ROCK_LEVEL_M make that a wall), never down in the gap.
    CHECK(r.w.feet >= 0.45 - 1e-6);
}
