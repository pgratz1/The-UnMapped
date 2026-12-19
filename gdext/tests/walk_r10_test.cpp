// V3D-15 r10 (Paul's headset run of 2026-12-19; spec 16.9): U471 the VR
// view never lags more than a step below the feet while running over a rock
// flush with a falling slope; bench (by hand) of rock_body's cost.

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "terrain/crags.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/vr_walk.hpp"
#include "terrain/walk_collide.hpp"

using namespace unmapped::terrain;

namespace {
using P3 = std::array<double, 3>;
}  // namespace

TEST_CASE("bench r10 rock_body of a crag prototype" * doctest::skip()) {
    const auto ground = [](double x, double) { return -0.6 * x; };
    for (int p = 0; p < 4; ++p) {
        const CragMesh m = build_crag_mesh(42, p, 0);
        std::vector<P3> tris;
        for (std::size_t i = 0; i + 3 <= m.positions.size(); i += 3) {
            tris.push_back({static_cast<double>(m.positions[i]) * 15.0, static_cast<double>(m.positions[i + 1]) * 9.0 - 3.0,
                            static_cast<double>(m.positions[i + 2]) * 15.0});
        }
        for (const bool cr : {false, true}) {
            const auto t0 = std::chrono::steady_clock::now();
            std::size_t pts = 0;
            for (int k = 0; k < 20; ++k) {
                const auto b = rock_body(tris, 0.0, 0.0, ground, tris, cr);
                for (const auto& o : b->above) {
                    pts += o.v.size();
                }
            }
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20.0;
            std::printf("proto %d tris %zu crossings %d: %.3f ms, outline points %zu\n", p, tris.size() / 3, cr ? 1 : 0, ms, pts / 20);
        }
    }
}

TEST_CASE("U471 r10: VR, running over a rock flush with a falling slope the view stays within a step of the feet") {
    // The ground falls 1 m a metre toward +x; a flat-topped block 8 m long
    // stands from it, its top at 0, flush with the ground at x = 0.
    const auto ground = [](double x, double) { return -x; };
    std::vector<P3> pts, tris;
    const double x0 = 0.0, x1 = 8.0, z0 = -4.0, z1 = 4.0, y0 = -12.0, y1 = 0.0;
    for (double x = x0; x <= x1 + 1e-9; x += 0.5) {
        for (double z = z0; z <= z1 + 1e-9; z += 0.5) {
            pts.push_back({x, y1, z});
            pts.push_back({x, y0, z});
        }
    }
    const P3 A{x0, y1, z0}, B{x1, y1, z0}, C{x1, y1, z1}, D{x0, y1, z1}, E{x0, y0, z0}, F{x1, y0, z0}, G{x1, y0, z1}, H{x0, y0, z1};
    for (const auto& t : std::vector<std::array<P3, 3>>{{A, B, C}, {A, C, D}, {E, F, B}, {E, B, A}, {F, G, C}, {F, C, B}, {G, H, D}, {G, D, C}, {H, E, A}, {H, A, D}}) {
        tris.insert(tris.end(), t.begin(), t.end());
    }
    const auto body = rock_body(pts, 4.0, 0.0, ground, tris);
    REQUIRE(body != nullptr);
    std::vector<Shape> shapes = {Shape::rock_solid(body, ObstacleWhat::rock)};
    CollideWorld w;
    w.support = ground;
    w.shapes_at = [&](double, double) { return static_cast<const std::vector<Shape>*>(&shapes); };
    w.radius = VR_BODY_R_M;
    VrConfig cfg;
    cfg.bound = 1.0e6;
    cfg.eye = 1.7;
    VrStart start;
    start.x = 0.5;
    start.heading_deg = 90.0;  // east, down the slope over the block
    VrInput in;
    in.focused = true;
    in.head.position = {0.0, 1.7, 0.0};
    in.left = {0.0, 1.0};
    in.grip = 1.0;  // run
    VrState s = vr_start_state(start, in.head, ground, cfg);
    VrWalk walk;
    vr_walk_place(walk, s, in.head, ground, cfg, &w);
    // Stand on the block's top (the placement stands on the ground's level here: 0.5 m under it).
    s.origin.y += 0.0 - walk.feet;
    walk.lift += 0.0 - walk.feet;
    walk.feet = 0.0;
    walk.ground_f = 0.0;
    double worst = 1.0e9, feet_hi = -1.0e9;
    for (int f = 0; f < 100; ++f) {
        (void)vr_walk_step(walk, s, in, 1.0 / 90.0, ground, cfg, start, &w, false);
        const VrVec3 h = origin_point(s.origin, in.head.position);
        if (h.x > 7.5) {
            break;
        }
        worst = std::min(worst, h.y - walk.feet);
        feet_hi = std::max(feet_hi, walk.feet);
    }
    INFO("the eye's least height over the feet " << worst);
    CHECK(feet_hi == doctest::Approx(0.0).epsilon(1e-6));  // on the top throughout
    CHECK(worst >= 1.7 - VR_LIFT_LAG_M - VR_GROUND_MAX_BELOW - 1e-6);  // r9: down to -1.5 (inside the block)
}

TEST_CASE("U473 r10: the position readout's line") {
    CHECK(readout_text(520, 501, 2.44, 136.4, "snowstorm") == "cell 520 501, 2.4 m above the ground, heading 136, snowstorm");
    CHECK(readout_text(0, 1023, 33.25, -0.4, "clear") == "cell 0 1023, 33.2 m above the ground, heading 0, clear");
    CHECK(readout_text(7, 8, -0.04, 359.6, "rain") == "cell 7 8, 0.0 m above the ground, heading 0, rain");
    CHECK(READOUT_PERIOD_S <= 0.5);  // a few times a second
}
