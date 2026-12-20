// V3D-15 11.1: U380 to U387, U394 and U396 (flat_walk.hpp; the flat shot
// line of vr_move.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "terrain/flat_walk.hpp"
#include "terrain/fly_state.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/water.hpp"

using namespace unmapped::terrain;

namespace {

double unit(std::uint64_t key, std::uint64_t i) { return static_cast<double>(mix64(key * 0x9E3779B97F4A7C15ull + i) >> 11) / 9007199254740992.0; }

template <class F>
WalkWorld world_of(const F& support, std::vector<Shape>* shapes = nullptr) {
    WalkWorld w;
    w.collide.support = support;
    w.ground = support;
    if (shapes != nullptr) {
        w.collide.shapes_at = [shapes](double, double) { return static_cast<const std::vector<Shape>*>(shapes); };
    }
    w.bound = 1.0e6;
    return w;
}

double zero(double, double) { return 0.0; }

WalkWorld plane() { return world_of(&zero); }

// Runs `seconds` of frames of dt with the keys held; calls each(state) after every frame.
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

WalkState standing(const WalkWorld& w, double heading = 0.0) {
    WalkState s;
    s.heading_deg = heading;
    place_walk(s, 0.0, 0.0, w);
    return s;
}

WalkKeys space_keys() {
    WalkKeys k;
    k.space = true;
    return k;
}

double hspeed(const WalkState& s) { return std::hypot(s.vx, s.vz); }

// A field of 4 m spacing with keyed random corner heights (0 to `amp` m).
GroundField random_field(double amp, std::uint64_t key) {
    GroundField f;
    f.layout.n = 129;
    f.layout.spacing = 4.0f;
    f.layout.origin = -256.0f;
    f.heights.resize(129u * 129u);
    for (std::size_t i = 0; i < f.heights.size(); ++i) {
        f.heights[i] = static_cast<float>(amp * unit(key, i));
    }
    return f;
}

}  // namespace

TEST_CASE("U380 keys to wish: level by heading in both modes; E and Q only in fly; arrows; diagonals") {
    WalkKeys k;
    k.e = true;
    CHECK(walk_wish(k, WalkMode::walk).up == 0);
    CHECK(walk_wish(k, WalkMode::fly).up == 1);
    k = WalkKeys{};
    k.q = true;
    CHECK(walk_wish(k, WalkMode::walk).up == 0);
    CHECK(walk_wish(k, WalkMode::fly).up == -1);
    const WalkVec2 diag = wish_direction(30.0, 1, 1);
    CHECK(std::hypot(diag.x, diag.z) == doctest::Approx(1.0));
    const WalkVec2 north = wish_direction(0.0, 1, 0);
    CHECK(north.z == doctest::Approx(-1.0));
    const WalkVec2 east = wish_direction(90.0, 1, 0);
    CHECK(east.x == doctest::Approx(1.0));
    const WalkWorld w = plane();
    for (const double pitch : {80.0, -80.0}) {
        for (const WalkMode mode : {WalkMode::walk, WalkMode::fly}) {
            WalkState s = standing(w, 90.0);
            if (mode == WalkMode::fly) {
                place_fly(s, 0.0, 50.0, 0.0, w);
            }
            s.pitch_deg = pitch;
            const double y0 = s.camera_y;
            WalkKeys wk;
            wk.w = true;
            run(s, w, wk, 1.0, 1.0 / 60.0);
            CHECK(s.camera_y == doctest::Approx(y0).epsilon(1e-9));  // pitch never tilts movement
            CHECK(s.x > 3.0);
            CHECK(std::abs(s.z) < 1e-9);
        }
    }
    // Arrows: 90 degrees a second of yaw, 60 of pitch.
    WalkState s = standing(w);
    WalkKeys ak;
    ak.left = true;
    ak.up = true;
    run(s, w, ak, 0.5, 0.01);
    CHECK(s.heading_deg == doctest::Approx(315.0));
    CHECK(s.pitch_deg == doctest::Approx(30.0));
    // Diagonals are not faster.
    WalkState d = standing(w);
    WalkKeys dk;
    dk.w = true;
    dk.d = true;
    run(d, w, dk, 1.0, 1.0 / 60.0);
    CHECK(hspeed(d) == doctest::Approx(WALK_MPS).epsilon(1e-3));
}

TEST_CASE("U381 speeds: walk, sprint (Ctrl, W twice), sneak; the fly list") {
    const WalkWorld w = plane();
    WalkKeys k;
    k.w = true;
    WalkState s = standing(w);
    run(s, w, k, 1.0, 1.0 / 60.0);
    CHECK(hspeed(s) == doctest::Approx(4.3).epsilon(1e-3));
    k.ctrl = true;
    run(s, w, k, 1.0, 1.0 / 60.0);
    CHECK(hspeed(s) == doctest::Approx(SPRINT_MPS).epsilon(1e-3));
    k.ctrl = false;
    k.shift = true;
    run(s, w, k, 1.0, 1.0 / 60.0);
    CHECK(hspeed(s) == doctest::Approx(1.3).epsilon(1e-3));
    // W twice: press edges 0.29 s apart latch, 0.31 s do not.
    for (const double gap : {0.29, 0.31}) {
        WalkState t = standing(w);
        WalkKeys on;
        on.w = true;
        const double dt = 0.01;
        run(t, w, on, 0.05, dt);
        run(t, w, WalkKeys{}, gap - 0.05, dt);
        run(t, w, on, 1.0, dt);
        CHECK(t.latch == (gap < 0.3));
        CHECK(hspeed(t) == doctest::Approx(gap < 0.3 ? SPRINT_MPS : WALK_MPS).epsilon(1e-3));
    }
    // The latch ends on W's release, on Shift and on a blocked substep.
    {
        WalkState t = standing(w);
        t.latch = true;
        WalkKeys on;
        on.w = true;
        run(t, w, on, 0.1, 0.01);
        CHECK(t.latch);
        run(t, w, WalkKeys{}, 0.02, 0.01);
        CHECK_FALSE(t.latch);
        t.latch = true;
        WalkKeys sh = on;
        sh.shift = true;
        run(t, w, sh, 0.02, 0.01);
        CHECK_FALSE(t.latch);
        std::vector<Shape> wall = {Shape::rect(0.0, -3.0, 1.0, 0.0, 10.0, 1.0, ObstacleWhat::rock)};
        const WalkWorld ww = world_of([](double, double) { return 0.0; }, &wall);
        WalkState b = standing(ww);
        b.latch = true;
        run(b, ww, on, 1.0, 0.01);
        CHECK_FALSE(b.latch);
    }
    // Fly: default 10, the wheel saturates at 2 and 2000, sprint x 2.
    WalkState f;
    CHECK(fly_speed(f, false) == 10.0);
    CHECK(fly_speed(f, true) == 20.0);
    for (int i = 0; i < 20; ++i) {
        fly_speed_step(f, -1);
    }
    CHECK(fly_speed(f, false) == 2.0);
    for (int i = 0; i < 20; ++i) {
        fly_speed_step(f, 1);
    }
    CHECK(fly_speed(f, false) == 2000.0);
    CHECK(fly_speed_index(5.0) == 1);
    CHECK_FALSE(fly_speed_index(7.0).has_value());
}

TEST_CASE("U382 Space: a jump, twice to fly and back; Shift down to the ground walks") {
    const WalkWorld w = plane();
    WalkKeys sp;
    sp.space = true;
    for (const double gap : {0.29, 0.31}) {
        WalkState s = standing(w);
        const double dt = 0.01;
        run(s, w, sp, 0.03, dt);
        CHECK_FALSE(s.on_ground);
        CHECK(s.vy > 0.0);
        run(s, w, WalkKeys{}, gap - 0.03, dt);
        run(s, w, sp, 0.03, dt);
        CHECK((s.mode == WalkMode::fly) == (gap < 0.3));
    }
    WalkState s = standing(w);
    place_fly(s, 0.0, 30.0, 0.0, w);
    run(s, w, sp, 0.02, 0.01);
    run(s, w, WalkKeys{}, 0.1, 0.01);
    run(s, w, sp, 0.02, 0.01);
    CHECK(s.mode == WalkMode::walk);  // flying, twice: walk (a fall)
    CHECK_FALSE(s.on_ground);
    WalkState d = standing(w);
    place_fly(d, 0.0, 30.0, 0.0, w);
    WalkKeys down;
    down.shift = true;
    run(d, w, down, 5.0, 1.0 / 60.0);
    CHECK(d.mode == WalkMode::walk);
    CHECK(d.on_ground);
    CHECK(d.f == doctest::Approx(0.0));
}

TEST_CASE("U383 the jump's apex, the fall's cap, the dt clamp") {
    const WalkWorld w = plane();
    for (const double dt : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0}) {
        WalkState s = standing(w);
        WalkKeys sp;
        sp.space = true;
        double apex = 0.0;
        WalkInput in;
        in.keys = sp;
        walk_step(s, in, dt, w);
        apex = s.f;
        run(s, w, WalkKeys{}, 1.0, dt, [&](const WalkState& t) { apex = std::max(apex, t.f); });
        CHECK(apex == doctest::Approx(1.50).epsilon(0.02 / 1.50));  // r3 (was 1.24)
        CHECK(s.on_ground);
    }
    WalkState s = standing(w);
    place_fly(s, 0.0, 20000.0, 0.0, w);
    run(s, w, space_keys(), 0.02, 0.01);
    run(s, w, WalkKeys{}, 0.1, 0.01);
    run(s, w, space_keys(), 0.02, 0.01);
    REQUIRE(s.mode == WalkMode::walk);
    double vmin = 0.0;
    run(s, w, WalkKeys{}, 5.0, 1.0 / 60.0, [&](const WalkState& t) { vmin = std::min(vmin, t.vy); });
    CHECK(vmin == doctest::Approx(-FALL_MAX_MPS));
    // A frame of 0.5 s moves as one of DT_MAX.
    WalkState c = standing(w);
    WalkInput in;
    in.keys.w = true;
    walk_step(c, in, 0.5, w);
    CHECK(std::hypot(c.x, c.z) <= WALK_MPS * DT_MAX + 1e-9);
    CHECK(c.clock == doctest::Approx(0.5));
}

TEST_CASE("U384 smoothing: at rest, a slope kink, a random 4 m field") {
    // At rest on a plane at 3 m.
    const WalkWorld w3 = world_of([](double, double) { return 3.0; });
    WalkState r = standing(w3);
    run(r, w3, WalkKeys{}, 1.0, 1.0 / 60.0);
    CHECK(r.camera_y == doctest::Approx(4.7).epsilon(0.001 / 4.7));
    // A kink 0 -> 0.5 at x = 0, walked at 4.3 m/s.
    const WalkWorld kink = world_of([](double x, double) { return x > 0.0 ? 0.5 * x : 0.0; });
    WalkState s;
    s.heading_deg = 90.0;
    place_walk(s, -10.0, 0.0, kink);
    const double dt = 1.0 / 240.0;
    std::vector<double> y;
    bool overshoot = false;
    WalkKeys k;
    k.w = true;
    run(s, kink, k, 4.0, dt, [&](const WalkState& t) {
        y.push_back(t.camera_y);
        overshoot = overshoot || t.s2 > t.f + 1e-9;
    });
    double peak = 0.0;
    for (std::size_t i = 241; i + 1 < y.size(); ++i) {  // after the start's acceleration
        peak = std::max(peak, std::abs(y[i + 1] - 2.0 * y[i] + y[i - 1]) / (dt * dt));
    }
    const double bound = 4.3 * 0.5 / (std::exp(1.0) * VIEW_TAU);
    CHECK(peak <= 1.1 * bound);
    CHECK(peak > 0.5 * bound);
    CHECK_FALSE(overshoot);
    // A 4 m field of random corner heights: no frame-to-frame jump of the
    // camera above speed x dt x max slope + 1 mm; the old step on the same
    // path shows its steps.
    const GroundField field = random_field(1.0, 77);
    double max_slope = 0.0;
    for (int j = 0; j + 1 < field.layout.n; ++j) {
        for (int i = 0; i + 1 < field.layout.n; ++i) {
            const float X = (static_cast<float>(i) + 0.3f - 64.0f) * 4.0f, Z = (static_cast<float>(j) + 0.6f - 64.0f) * 4.0f;
            const float X2 = (static_cast<float>(i) + 0.6f - 64.0f) * 4.0f, Z2 = (static_cast<float>(j) + 0.3f - 64.0f) * 4.0f;
            max_slope = std::max({max_slope, static_cast<double>(ground_drawn_slope(field, X, Z)), static_cast<double>(ground_drawn_slope(field, X2, Z2))});
        }
    }
    const WalkWorld fw = world_of([&field](double x, double z) { return static_cast<double>(ground_drawn(field, static_cast<float>(x), static_cast<float>(z))); });
    WalkState g;
    g.heading_deg = 63.0;
    place_walk(g, -100.0, 40.0, fw);
    const double fdt = 1.0 / 60.0;
    double prev = g.camera_y, worst = 0.0, worst_old = 0.0;
    double prev_old = static_cast<double>(ground_top(field, static_cast<float>(g.x), static_cast<float>(g.z))) + static_cast<double>(GROUND_MARGIN);
    run(g, fw, k, 20.0, fdt, [&](const WalkState& t) {
        worst = std::max(worst, std::abs(t.camera_y - prev));
        prev = t.camera_y;
        const double old = static_cast<double>(ground_top(field, static_cast<float>(t.x), static_cast<float>(t.z))) + static_cast<double>(GROUND_MARGIN);
        worst_old = std::max(worst_old, std::abs(old - prev_old));
        prev_old = old;
    });
    const double limit = WALK_MPS * fdt * max_slope + 0.001;
    CHECK(worst <= limit);
    CHECK(worst_old > limit);  // the documented contrast: the old floor steps
    MESSAGE("random field: largest camera step " << worst << " m, the old floor's " << worst_old << " m, limit " << limit << " m");
}

TEST_CASE("U385 descents: 0.8 stays on the ground, 2.0 leaves and lands, a 3 m ledge falls") {
    WalkKeys k;
    k.w = true;
    {
        const WalkWorld w = world_of([](double x, double) { return -0.8 * x; });
        WalkState s;
        s.heading_deg = 90.0;
        place_walk(s, 0.0, 0.0, w);
        bool always = true;
        run(s, w, k, 3.0, 1.0 / 60.0, [&](const WalkState& t) { always = always && t.on_ground; });
        CHECK(always);
    }
    {
        // At 30 frames a second (at 60 the per-frame allowance of
        // STICK_DROP_M still holds a 2.0 slope at walking speed).
        const WalkWorld w = world_of([](double x, double) { return -2.0 * x; });
        WalkState s;
        s.heading_deg = 90.0;
        place_walk(s, 0.0, 0.0, w);
        int left = 0, landed = 0;
        bool was = true;
        run(s, w, k, 3.0, 1.0 / 30.0, [&](const WalkState& t) {
            left += was && !t.on_ground ? 1 : 0;
            landed += !was && t.on_ground ? 1 : 0;
            was = t.on_ground;
        });
        CHECK(left > 0);
        CHECK(landed > 0);
    }
    {
        const WalkWorld w = world_of([](double x, double) { return x < 0.0 ? 3.0 : 0.0; });
        WalkState s;
        s.heading_deg = 90.0;
        place_walk(s, -1.0, 0.0, w);
        double t_air = 0.0;
        bool landed = false;
        run(s, w, k, 2.0, 1.0 / 120.0, [&](const WalkState& t) {
            if (!t.on_ground) {
                t_air += 1.0 / 120.0;
            } else if (t_air > 0.0) {
                landed = true;
            }
        });
        CHECK(landed);
        CHECK(t_air == doctest::Approx(std::sqrt(2.0 * 3.0 / GRAVITY)).epsilon(0.1));
        CHECK(s.f == 0.0);
    }
}

TEST_CASE("U386 step-up and walls") {
    WalkKeys k;
    k.w = true;
    for (const double rise : {0.5, 0.7}) {
        const WalkWorld w = world_of([rise](double x, double) { return x > 0.0 ? rise : 0.0; });
        WalkState s;
        s.heading_deg = 90.0;
        place_walk(s, -2.0, 0.0, w);
        run(s, w, k, 2.0, 1.0 / 60.0);
        if (rise < 0.6) {
            CHECK(s.x > 2.0);
            CHECK(s.f == doctest::Approx(rise));
        } else {
            CHECK(s.x <= 0.0);  // refused on foot
            WalkKeys j = k;
            j.space = true;
            run(s, w, j, 0.05, 1.0 / 60.0);
            run(s, w, k, 2.0, 1.0 / 60.0);
            CHECK(s.x > 2.0);  // climbed from a jump
            CHECK(s.f == doctest::Approx(rise));
        }
    }
    // A diagonal into a wall (a 2 m rise at x > 0) keeps the along-wall part.
    const WalkWorld w = world_of([](double x, double) { return x > 0.0 ? 2.0 : 0.0; });
    WalkState s;
    s.heading_deg = 45.0;  // north-east: +X and -Z
    place_walk(s, -0.5, 0.0, w);
    run(s, w, k, 2.0, 1.0 / 60.0);
    CHECK(s.x <= 0.0);
    CHECK(s.z < -0.7 * 4.3 * std::sin(0.785398) * 1.5);
}

TEST_CASE("U387 water: shallow on the bed, deep with the eye above the surface") {
    const auto water = [](double ground) {
        return world_of([ground](double, double) {
            return static_cast<double>(swim_support(static_cast<float>(ground), 0.0f, static_cast<float>(EYE_M)));
        });
    };
    const WalkWorld shallow = water(-0.6);
    WalkState s = standing(shallow);
    run(s, shallow, WalkKeys{}, 1.0, 1.0 / 60.0);
    CHECK(s.f == doctest::Approx(-0.6));
    CHECK(s.camera_y == doctest::Approx(-0.6 + EYE_M).epsilon(1e-3));
    const WalkWorld deep = water(-6.0);
    WalkState d = standing(deep);
    run(d, deep, WalkKeys{}, 1.0, 1.0 / 60.0);
    // The support of swim_support: the eye at least SWIM_EYE_M above the
    // surface (with a 1.7 m eye the wading depth of 1.4 m rules: 0.3 m).
    CHECK(d.camera_y >= static_cast<double>(SWIM_EYE_M) - 1e-6);
    CHECK(d.camera_y == doctest::Approx(EYE_M - static_cast<double>(WADE_DEPTH_M)).epsilon(1e-3));
}

TEST_CASE("U394 frame-rate independence: 1/30 against 1/240") {
    const GroundField field = random_field(1.2, 91);
    const WalkWorld fw = world_of([&field](double x, double z) { return static_cast<double>(ground_drawn(field, static_cast<float>(x), static_cast<float>(z))); });
    WalkKeys k;
    k.w = true;
    // The camera's y as a function of the distance walked, at each rate.
    const auto path = [&](double dt) {
        WalkState s;
        s.heading_deg = 100.0;
        place_walk(s, -90.0, 10.0, fw);
        std::vector<std::array<double, 2>> out;
        run(s, fw, k, 15.0, dt, [&](const WalkState& t) { out.push_back({t.x, t.camera_y}); });
        return out;
    };
    const auto a = path(1.0 / 30.0);
    const auto b = path(1.0 / 240.0);
    double worst = 0.0;
    for (const auto& p : a) {
        if (p[0] < -85.0) {
            continue;  // the start's acceleration differs by a frame
        }
        // b's camera at the same x (linear between its frames).
        for (std::size_t i = 1; i < b.size(); ++i) {
            if (b[i - 1][0] <= p[0] && p[0] <= b[i][0]) {
                const double t = (p[0] - b[i - 1][0]) / std::max(1e-12, b[i][0] - b[i - 1][0]);
                worst = std::max(worst, std::abs(p[1] - (b[i - 1][1] + t * (b[i][1] - b[i - 1][1]))));
                break;
            }
        }
    }
    MESSAGE("1/30 against 1/240: largest camera difference " << worst << " m");
    CHECK(worst <= 0.02);
}

TEST_CASE("U396 options, start and tour modes, the flat shot line") {
    WalkOptions o;
    o.walk = o.fullscreen = o.no_collide = true;
    o.shot_dir_given = true;
    o.shot_dir = "/x";
    std::vector<std::string> lines = refuse_walk_options(o, {"--at", "--screenshot", "--check"}, false);
    REQUIRE(lines.size() == 4);
    CHECK(lines[0] == "--walk cannot be combined with --screenshot");
    CHECK(lines[1] == "--fullscreen cannot be combined with --screenshot");
    CHECK(lines[2] == "--shot-dir cannot be combined with --screenshot");
    CHECK(lines[3] == "--no-collide cannot be combined with --screenshot");
    CHECK_FALSE(o.walk);
    CHECK_FALSE(o.shot_dir_given);
    WalkOptions v;
    v.walk = true;
    lines = refuse_walk_options(v, {"--perf"}, true);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0] == "--walk cannot be combined with --vr");
    WalkOptions keep;
    keep.walk = true;
    CHECK(refuse_walk_options(keep, {"--at", "--tour"}, false).empty());
    CHECK(keep.walk);
    for (const char* other : WALK_REFUSED_WITH) {
        WalkOptions x;
        x.no_collide = true;
        // r5 (16.3): --no-collide is kept with --vr (it turns VR collision off).
        const bool vr = std::string(other) == "--vr";
        CHECK(refuse_walk_options(x, {other}, false).size() == (vr ? 0u : 1u));
        CHECK(x.no_collide == vr);
    }
    CHECK(default_shot_dir("", "/home/u") == "/home/u/.cache/the-unmapped/out/vr/shots");
    CHECK(default_shot_dir("/fast/root", "/home/u") == "/fast/root/out/vr/shots");
    // Start and tour modes.
    CHECK(start_walks(true, std::nullopt));
    CHECK_FALSE(start_walks(false, std::nullopt));
    CHECK(start_walks(false, 2.2));
    CHECK_FALSE(start_walks(false, 2.3));
    CHECK(tour_stop_walks(std::nullopt));
    CHECK(tour_stop_walks(1.7));
    CHECK_FALSE(tour_stop_walks(30.0));
    // Lines.
    CHECK(walk_mode_line(WalkMode::walk) == "walk: walking");
    CHECK(walk_mode_line(WalkMode::fly) == "walk: flying");
    FreeResult fr;
    fr.moved = 1.25;
    fr.from = ObstacleWhat::boulder;
    CHECK(walk_free_line(fr) == "walk: moved 1.25 m out of a boulder");
    fr.found = false;
    CHECK(walk_free_line(fr) == "walk: no free place within 20 m");
    CHECK(walk_free_line(FreeResult{}).empty());
    CHECK(alt_hint('T') == "view keys need Alt: Alt+T trees");
    CHECK(alt_hint('W').empty());
    CHECK(walk_hud_line(WalkMode::fly, 10.0, 880, 660, "12:00") == "fly 10.0 m/s, cell 880 660, 12:00");
    VrShotPlace p;
    p.head = {1.0, 2.0, 3.0};
    p.forward = {1.0, 0.0, 0.0};
    p.cell_x = 4;
    p.cell_y = 5;
    p.above = 1.7;
    CHECK(vr_shot_line("/d/a.png", p, ShotLine::flat) ==
          "shot /d/a.png: eye 1.0 2.0 3.0 m, cell 4 5, heading 90, pitch 0; return with --at 4 5 --heading 90 --above 1.7 --pitch 0");
    CHECK(vr_shot_line("/d/a.png", p).rfind("vr: shot /d/a.png: head 1.0 2.0 3.0 m", 0) == 0);
}
