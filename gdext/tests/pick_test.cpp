// Pointing and the mouse of the 3D preview (V3D-08 controls, Paul 2026-11-29).

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include "terrain/fly_state.hpp"
#include "terrain/pick.hpp"

using namespace unmapped::terrain;

TEST_CASE("U98 pick: ground hit, cylinders, first hit") {
    // A slope y = 0.5 x seen from (0, 100, 0) looking down at 45 degrees east.
    const double s = std::sqrt(0.5);
    const PickRay ray{{0.0, 100.0, 0.0}, {s, -s, 0.0}};
    const auto t = pick_ground(ray, [](double x, double) { return 0.5 * x; }, 1000.0);
    REQUIRE(t);
    const double x = ray.dir[0] * *t;
    CHECK(std::fabs((100.0 - x) - 0.5 * x) < 0.02);  // y = 100 - x on the ray meets y = x / 2 at x = 66.7
    CHECK(!pick_ground(ray, [](double, double) { return -1000.0; }, 500.0));
    // Straight down onto a cylinder and past it.
    const PickRay down{{10.0, 50.0, 5.0}, {0.0, -1.0, 0.0}};
    const auto c = ray_cylinder(down, PickCylinder{10.0, 5.0, 0.0, 20.0, 1.0});
    REQUIRE(c);
    CHECK(*c == doctest::Approx(30.0));
    CHECK(!ray_cylinder(down, PickCylinder{20.0, 5.0, 0.0, 20.0, 1.0}));
    // From the side: the nearer of two.
    const PickRay side{{0.0, 5.0, 0.0}, {1.0, 0.0, 0.0}};
    const std::vector<PickCylinder> items = {{30.0, 0.0, 0.0, 10.0, 2.0}, {10.0, 0.5, 0.0, 10.0, 1.0}, {50.0, 0.0, 0.0, 3.0, 5.0}};
    const auto hit = pick_first(side, items, 1000.0);
    REQUIRE(hit);
    CHECK(hit->index == 1);
    CHECK(hit->t == doctest::Approx(10.0 - std::sqrt(0.75)));
    CHECK(!pick_first(side, items, 5.0));
    CHECK(std::string(ground_type_word(2)) == "forest floor");
    CHECK(std::string(ground_type_word(99)) == "unknown");
}

TEST_CASE("U99 mouse: look by default, Escape frees, right button points") {
    MouseState m = mouse_start(true, true);
    CHECK(m.captured);
    CHECK(!m.pointing);
    CHECK(!mouse_start(false, true).captured);  // screenshot, bench and check runs need no mouse
    CHECK(!mouse_start(true, false).captured);
    m = mouse_next(m, MouseEvent::escape, true);
    CHECK(!m.captured);
    CHECK(!click_picks(m));
    m = mouse_next(m, MouseEvent::left_click, true);
    CHECK(m.captured);
    m = mouse_next(m, MouseEvent::right_down, true);
    CHECK(!m.captured);
    CHECK(m.pointing);
    CHECK(click_picks(m));
    m = mouse_next(m, MouseEvent::left_click, true);
    CHECK(m.pointing);  // a pick, the cursor stays free
    m = mouse_next(m, MouseEvent::right_up, true);
    CHECK(m.captured);
    CHECK(!m.pointing);
    m = mouse_next(m, MouseEvent::focus_out, true);
    CHECK(!m.captured);
    m = mouse_next(m, MouseEvent::focus_in, true);
    CHECK(m.captured);
    CHECK(!mouse_next(m, MouseEvent::left_click, false).captured);
}

TEST_CASE("U100 keys: Ctrl is fast, Shift is not") {
    FlyKeys k;
    k.w = true;
    CHECK(!fly_input(k).boost);
    k.shift = true;
    CHECK(!fly_input(k).boost);
    k.ctrl = true;
    CHECK(fly_input(k).boost);
    CHECK(fly_input(k).forward == 1);
    FlyState s;
    CHECK(speed_of(s, fly_input(k).boost) == SPEEDS[DEFAULT_SPEED_INDEX] * BOOST);
    k.ctrl = false;
    CHECK(speed_of(s, fly_input(k).boost) == SPEEDS[DEFAULT_SPEED_INDEX]);
    FlyKeys q;
    q.s = true;
    q.d = true;
    q.e = true;
    const FlyInput in = fly_input(q);
    CHECK(in.forward == -1);
    CHECK(in.right == 1);
    CHECK(in.up == 1);
}
