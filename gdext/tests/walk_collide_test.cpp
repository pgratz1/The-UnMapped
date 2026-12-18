// V3D-15 11.1: U388 to U393 and U395 (walk_collide.hpp).

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "terrain/vegetation.hpp"
#include "terrain/walk_collide.hpp"

using namespace unmapped::terrain;

namespace {

// Keyed test data: a value in [0, 1) of (key, i).
double unit(std::uint64_t key, std::uint64_t i) { return static_cast<double>(mix64(key * 0x9E3779B97F4A7C15ull + i) >> 11) / 9007199254740992.0; }

std::array<double, 16> lobed(double base, double amp, std::uint64_t key) {
    std::array<double, 16> r{};
    for (std::size_t k = 0; k < r.size(); ++k) {
        r[k] = base + amp * unit(key, k);
    }
    return r;
}

// One list for every point (the unit tests of resolve; the cells are U392's).
struct Field {
    std::vector<Shape> shapes;
    CollideWorld world() const {
        CollideWorld w;
        w.support = [](double, double) { return 0.0; };
        w.shapes_at = [this](double, double) { return &shapes; };
        return w;
    }
};

}  // namespace

TEST_CASE("U388 inside and push_out for circle, footprint and rectangle") {
    const std::vector<Shape> shapes = {Shape::circle(1.0, 2.0, 0.4), Shape::footprint(-3.0, 1.0, lobed(0.8, 0.9, 7)),
                                       Shape::rect(5.0, -2.0, 0.6, 0.8, 1.5, 0.7)};
    CHECK(inside(shapes[0], {1.0, 2.0}));
    CHECK(inside(shapes[0], {1.0 + 0.69, 2.0}));
    CHECK_FALSE(inside(shapes[0], {1.0 + 0.71, 2.0}));
    CHECK(inside(shapes[2], {5.0, -2.0}));
    CHECK_FALSE(inside(shapes[2], {5.0 + 0.6 * 1.85, -2.0 + 0.8 * 1.85}));  // along the first axis past hu + 0.3
    int pushed = 0;
    for (std::size_t s = 0; s < shapes.size(); ++s) {
        for (std::uint64_t i = 0; i < 2000; ++i) {
            const WalkVec2 q{shapes[s].x + 6.0 * (unit(s + 11, 2 * i) - 0.5), shapes[s].z + 6.0 * (unit(s + 11, 2 * i + 1) - 0.5)};
            if (!inside(shapes[s], q)) {
                continue;
            }
            const WalkVec2 o = push_out(shapes[s], q);
            ++pushed;
            CHECK_FALSE(inside(shapes[s], o));
            CHECK(outline_distance(shapes[s], o) >= PLAYER_R - 1e-9);
        }
        // At the centre: towards -Z (circles and footprints).
        if (shapes[s].kind != Shape::Kind::rect) {
            const WalkVec2 o = push_out(shapes[s], {shapes[s].x, shapes[s].z});
            CHECK(o.x == doctest::Approx(shapes[s].x));
            CHECK(o.z < shapes[s].z);
        }
    }
    CHECK(pushed > 300);
}

TEST_CASE("U389 resolve: into a trunk at every incidence, sliding, a wedge") {
    Field field;
    field.shapes.push_back(Shape::circle(0.0, 0.0, 0.3));
    const CollideWorld w = field.world();
    const double v = 4.3, dt = 1.0 / 60.0, R = 0.3 + PLAYER_R;
    for (int deg = 0; deg <= 85; deg += 5) {
        // Moving +X with the impact parameter of `deg` degrees of incidence.
        WalkVec2 p{-3.0, R * std::sin(deg * 3.14159265358979 / 180.0)};
        double least = 1e9;
        for (int f = 0; f < 120; ++f) {
            const WalkVec2 before = p;
            const int n = static_cast<int>(std::ceil(v * dt / 0.25));
            for (int k = 0; k < n; ++k) {
                p = resolve(w, p, {p.x + v * dt / n, p.z}, 0.0).p;
                REQUIRE(free_at(w, p));
            }
            if (std::abs(p.x) < 0.5) {
                least = std::min(least, std::hypot(p.x - before.x, p.z - before.z) / (v * dt));
            }
        }
        if (deg == 45) {
            CHECK(least >= 0.5);
        }
    }
    // A wedge between two trunks 0.5 m apart (surface to surface).
    Field wedge;
    wedge.shapes = {Shape::circle(0.0, 0.45, 0.2), Shape::circle(0.0, -0.45, 0.2)};
    const CollideWorld ww = wedge.world();
    WalkVec2 p{-2.0, 0.0};
    for (int f = 0; f < 60; ++f) {
        p = resolve(ww, p, {p.x + v * dt, p.z}, 0.0).p;
    }
    const WalkVec2 stuck = p;
    for (int f = 0; f < 60; ++f) {
        p = resolve(ww, p, {p.x + v * dt, p.z}, 0.0).p;
        CHECK(std::abs(p.x - stuck.x) < 1e-6);  // stuck: no creep (the last bits may differ between machines)
        CHECK(std::abs(p.z - stuck.z) < 1e-6);
        CHECK(free_at(ww, p));
    }
    for (int f = 0; f < 30; ++f) {
        p = resolve(ww, p, {p.x - v * dt, p.z}, 0.0).p;
    }
    CHECK(p.x < stuck.x - 1.0);  // backing out works
}

TEST_CASE("U390 never stuck: random frames in a random obstacle field") {
    Field field;
    for (std::uint64_t i = 0; i < 60; ++i) {
        const double x = 40.0 * (unit(1, 3 * i) - 0.5), z = 40.0 * (unit(1, 3 * i + 1) - 0.5);
        const double t = unit(1, 3 * i + 2);
        if (t < 0.6) {
            field.shapes.push_back(Shape::circle(x, z, 0.1 + 0.5 * unit(2, i)));
        } else if (t < 0.85) {
            field.shapes.push_back(Shape::footprint(x, z, lobed(0.5, 1.5, i + 100)));
        } else {
            field.shapes.push_back(Shape::rect(x, z, unit(3, i) - 0.5, unit(4, i) - 0.5, 0.5 + 2.0 * unit(5, i), 0.5 + 2.0 * unit(6, i)));
        }
    }
    const CollideWorld w = field.world();
    int free_starts = 0, inside_starts = 0;
    for (std::uint64_t i = 0; i < 10000; ++i) {
        const WalkVec2 p{44.0 * (unit(9, 4 * i) - 0.5), 44.0 * (unit(9, 4 * i + 1) - 0.5)};
        const double a = 6.283185307 * unit(9, 4 * i + 2), d = 0.25 * unit(9, 4 * i + 3);
        const ResolveResult r = resolve(w, p, {p.x + d * std::cos(a), p.z + d * std::sin(a)}, 0.0);
        if (free_at(w, p)) {
            ++free_starts;
            REQUIRE(free_at(w, r.p));
        } else {
            ++inside_starts;
            REQUIRE(free_at(w, r.p));  // out within one frame (pushed out, or by nearest_free)
        }
    }
    CHECK(free_starts > 5000);
    CHECK(inside_starts > 100);
}

TEST_CASE("U391 nearest_free: ring and direction order, the 20 m limit") {
    Field one;
    one.shapes = {Shape::circle(0.0, 0.0, 1.0)};
    FreeResult r = nearest_free(one.world(), {0.0, 0.0});
    CHECK(r.found);
    CHECK(r.moved == doctest::Approx(1.5));  // the first ring past 1.3 m
    CHECK(r.p.x == doctest::Approx(0.0).epsilon(1e-9));
    CHECK(r.p.z == doctest::Approx(-1.5));  // north first
    CHECK(r.from == ObstacleWhat::tree);
    // North blocked: the next direction clockwise (north-north-east).
    one.shapes.push_back(Shape::rect(0.0, -2.0, 1.0, 0.0, 0.2, 1.0, ObstacleWhat::rock));
    r = nearest_free(one.world(), {0.0, 0.0});
    const WalkVec2 d1 = free_direction(1);
    CHECK(r.moved == doctest::Approx(1.5));
    CHECK(r.p.x == doctest::Approx(1.5 * d1.x));
    CHECK(r.p.z == doctest::Approx(1.5 * d1.z));
    CHECK(free_direction(4).x == doctest::Approx(1.0));  // east
    // None within 20 m: p unchanged, the flag.
    Field big;
    big.shapes = {Shape::circle(0.0, 0.0, 25.0)};
    r = nearest_free(big.world(), {1.0, 2.0});
    CHECK_FALSE(r.found);
    CHECK(r.p.x == 1.0);
    CHECK(r.p.z == 2.0);
    // A free start is kept.
    r = nearest_free(one.world(), {10.0, 10.0});
    CHECK(r.found);
    CHECK(r.moved == 0.0);
    // The support rule: a ring point more than STEP_UP_M above is not taken.
    Field wall;
    wall.shapes = {Shape::circle(0.0, 0.0, 1.0)};
    CollideWorld ww = wall.world();
    ww.support = [](double, double z) { return z < 0.0 ? 5.0 : 0.0; };
    r = nearest_free(ww, {0.0, 0.0});
    CHECK(r.found);
    CHECK(r.p.z >= 0.0);
}

TEST_CASE("U392 cells: an obstacle at a corner, every shape within 0.8 m is listed") {
    // A circle on the corner of four 16 m squares is in each of them.
    const Shape corner = Shape::circle(8.0, 8.0, 0.3);
    const std::vector<Shape> one = {corner};
    CHECK(cell_list(one, -8.0, -8.0, 16.0).size() == 1);
    CHECK(cell_list(one, 8.0, -8.0, 16.0).size() == 1);
    CHECK(cell_list(one, -8.0, 8.0, 16.0).size() == 1);
    CHECK(cell_list(one, 8.0, 8.0, 16.0).size() == 1);
    CHECK(cell_list(one, 24.0, 8.0, 16.0).empty());
    // Random shapes round one square: a point of the square sees, in its
    // list, every shape whose bounding circle comes within 0.3 + 0.5 m.
    std::vector<Shape> shapes;
    for (std::uint64_t i = 0; i < 400; ++i) {
        const double x = 40.0 * (unit(21, 2 * i) - 0.5), z = 40.0 * (unit(21, 2 * i + 1) - 0.5);
        shapes.push_back(unit(22, i) < 0.5 ? Shape::circle(x, z, 0.1 + 0.5 * unit(23, i)) : Shape::footprint(x, z, lobed(0.4, 2.0, i)));
    }
    const std::vector<Shape> list = cell_list(shapes, -8.0, -8.0, 16.0);
    for (std::uint64_t i = 0; i < 2000; ++i) {
        const WalkVec2 q{-8.0 + 16.0 * unit(24, 2 * i), -8.0 + 16.0 * unit(24, 2 * i + 1)};
        for (const Shape& s : shapes) {
            if (std::hypot(q.x - s.x, q.z - s.z) - s.bound_r() > PLAYER_R + CELL_LIST_MARGIN_M) {
                continue;
            }
            bool listed = false;
            for (const Shape& l : list) {
                listed = listed || (l.x == s.x && l.z == s.z);
            }
            REQUIRE(listed);
        }
    }
}

TEST_CASE("U393 the blocking rules of 6.1") {
    CHECK(tree_kind_blocks(0));
    CHECK(tree_kind_blocks(1));
    CHECK(tree_kind_blocks(4));
    CHECK_FALSE(tree_kind_blocks(2));
    CHECK_FALSE(tree_kind_blocks(3));
    CHECK_FALSE(boulder_blocks(0.79));
    CHECK(boulder_blocks(0.80));
    CHECK(boulder_blocks(2.5));
    CHECK_FALSE(crag_blocks(2, 10.0, 0.0));  // small never
    CHECK_FALSE(crag_blocks(1, 0.59, 0.0));
    CHECK(crag_blocks(1, 0.60, 0.0));
    CHECK(crag_blocks(0, 100.6, 100.0));
}

TEST_CASE("U395 TrunkCircles: two stems, the median rule, yaw and scale") {
    std::vector<std::array<float, 3>> feet;
    // Stem 1 about (0, 0), radius 0.2; stem 2 about (1.5, 0.3), radius 0.1.
    for (int k = 0; k < 8; ++k) {
        const float a = static_cast<float>(k) * 0.785398f;
        feet.push_back({0.2f * std::cos(a), 0.0f, 0.2f * std::sin(a)});
    }
    for (int k = 0; k < 6; ++k) {
        const float a = static_cast<float>(k) * 1.047198f;
        feet.push_back({1.5f + 0.1f * std::cos(a), 0.05f, 0.3f + 0.1f * std::sin(a)});
    }
    const std::vector<int> counts = {8, 6};
    TrunkCircles c = trunk_circles(feet, counts, 0.0f);
    REQUIRE(c.size() == 2);
    CHECK(c[0].x == doctest::Approx(0.0).epsilon(1e-6));
    CHECK(c[0].r == doctest::Approx(0.12).epsilon(1e-4));  // 0.6 x 0.2
    CHECK(c[1].x == doctest::Approx(1.5).epsilon(1e-5));
    CHECK(c[1].z == doctest::Approx(0.3).epsilon(1e-5));
    CHECK(c[1].r == doctest::Approx(0.08));  // 0.06 clamped up
    c = trunk_circles(feet, counts, 0.25f);
    CHECK(c[0].r == doctest::Approx(0.25));
    CHECK(c[1].r == doctest::Approx(0.25));
    CHECK(trunk_circles(feet, counts, 2.0f)[0].r == doctest::Approx(0.6));  // clamped down
    // Yaw 90 degrees, scale 2, at (10, 20): model +X goes to world -Z.
    // The rows of instance_floats' transform: yaw about +Y, then the scale.
    const float f[16] = {0.0f, 0.0f, 2.0f, 10.0f, 0.0f, 2.0f, 0.0f, 0.0f, -2.0f, 0.0f, 0.0f, 20.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::vector<Shape> out;
    place_trunk_circles(c, f, 10.0, 20.0, out);
    REQUIRE(out.size() == 2);
    CHECK(out[0].x == doctest::Approx(10.0).epsilon(1e-5));
    CHECK(out[0].z == doctest::Approx(20.0).epsilon(1e-5));
    CHECK(out[0].r == doctest::Approx(0.5).epsilon(1e-4));
    CHECK(std::hypot(out[1].x - 10.0, out[1].z - 20.0) == doctest::Approx(2.0 * std::hypot(1.5, 0.3)).epsilon(1e-4));
    CHECK(out[1].ox == 10.0);
    CHECK(out[1].oz == 20.0);
}
