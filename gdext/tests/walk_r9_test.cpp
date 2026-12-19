// V3D-15 r9 (Paul's headset run of 2026-12-19: fell into rocks at 519..520,
// 501 of seed 42 at 1024; spec 16.8): U469 a rock's outlines from its drawn
// triangles hold the band where a face crosses a level between vertices
// metres apart; U470 the VR walk keeps its feet while cells are missing.

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

#include "terrain/vr_move.hpp"
#include "terrain/vr_walk.hpp"
#include "terrain/walk_collide.hpp"

using namespace unmapped::terrain;

namespace {

using P3 = std::array<double, 3>;

// A pyramid 3 m high on flat ground at 0, its four base corners 4 m from the
// apex (a crag piece's few, far-apart vertices).
std::shared_ptr<const RockBody> pyramid() {
    const P3 apex{0.0, 3.0, 0.0};
    const std::array<P3, 4> c = {P3{4.0, 0.0, 0.0}, P3{0.0, 0.0, 4.0}, P3{-4.0, 0.0, 0.0}, P3{0.0, 0.0, -4.0}};
    std::vector<P3> pts = {apex, c[0], c[1], c[2], c[3]};
    std::vector<P3> tris;
    for (int i = 0; i < 4; ++i) {
        tris.push_back(apex);
        tris.push_back(c[static_cast<std::size_t>(i)]);
        tris.push_back(c[static_cast<std::size_t>((i + 1) % 4)]);
    }
    return rock_body(pts, 0.0, 0.0, [](double, double) { return 0.0; }, tris);
}

}  // namespace

TEST_CASE("U469 r9: a rock's outlines hold where its faces cross each level, not only its vertices") {
    const auto body = pyramid();
    REQUIRE(body != nullptr);
    const Shape s = Shape::rock_solid(body, ObstacleWhat::rock);
    const Body on_ground = body_at(0.0, VR_BODY_R_M);
    // 1.5 m from the apex the face stands 1.875 m high: more than a step over
    // the feet, so the body is held (r8: the hull of the vertices above 0.6 m
    // was the apex alone, and the body stood there inside the rock).
    CHECK(rock_top(*body, 1.5, 0.0) == doctest::Approx(1.875));
    CHECK(inside(s, WalkVec2{1.5, 0.0}, on_ground));
    CHECK(inside(s, WalkVec2{2.5, 0.0}, on_ground));  // the face 1.125 m high
    // The face is 0.5 m high at 3.33 m (the level below the feet plus a step is
    // taken, as before): beyond that and the body's radius the body is free.
    CHECK_FALSE(inside(s, WalkVec2{3.7, 0.0}, on_ground));
    // Standing on the face at 1.875 m the body is free there and held where
    // the face rises more than a step (2.2 m: 2.4 m less a hair).
    const Body on_face = body_at(1.875, VR_BODY_R_M);
    CHECK_FALSE(inside(s, WalkVec2{1.5, 0.0}, on_face));
    CHECK(inside(s, WalkVec2{0.3, 0.0}, on_face));
}

TEST_CASE("U470 r9: VR, the feet keep their height on a rock while the cells round the head are missing") {
    auto body = pyramid();
    std::vector<Shape> shapes = {Shape::rock_solid(body, ObstacleWhat::rock)};
    bool built = true;
    CollideWorld w;
    w.support = [](double, double) { return 0.0; };
    w.shapes_at = [&](double, double) { return built ? static_cast<const std::vector<Shape>*>(&shapes) : nullptr; };
    w.radius = VR_BODY_R_M;
    VrState s;
    VrWalk walk;
    VrConfig cfg;
    cfg.bound = 1.0e6;
    cfg.eye = 1.7;
    VrStart start;
    start.x = 1.5;
    VrInput in;
    in.focused = true;
    in.head.position = {0.0, 1.7, 0.0};
    const VrGround ground = [](double, double) { return 0.0; };
    s = vr_start_state(start, in.head, ground, cfg);
    // Placed at 1.5 m on the face (1.875 m high): held there, so moved out
    // to a free place, and the feet stand on what is there.
    vr_walk_place(walk, s, in.head, ground, cfg, &w);
    const VrVec3 h0 = origin_point(s.origin, in.head.position);
    CHECK(walk.feet == doctest::Approx(std::max(0.0, rock_top(*body, h0.x, h0.z))).epsilon(1e-6));
    // Stand on the face: feet on its top at 2.5 m (1.125 m), then the cells go missing.
    walk.feet = 1.125;
    walk.ground_f = 1.125;
    s.origin.x += 2.5 - h0.x;
    s.origin.z += 0.0 - h0.z;
    walk.prev_known = false;
    built = false;
    for (int i = 0; i < 10; ++i) {
        (void)vr_walk_step(walk, s, in, 1.0 / 90.0, ground, cfg, start, &w, true);
    }
    CHECK(walk.feet == doctest::Approx(1.125));  // r8: the ground (0), inside the rock
    built = true;
    (void)vr_walk_step(walk, s, in, 1.0 / 90.0, ground, cfg, start, &w, false);
    CHECK(walk.feet == doctest::Approx(1.125).epsilon(1e-3));
}
