// V3D-11 11.1: U134 to U140 (vr_move.hpp, and vr_summary_line of perf.hpp),
// with the walking mode's --vr-eye under U136's rules (15, Paul's addition).

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <vector>

#include "terrain/perf.hpp"
#include "terrain/vr_move.hpp"

using namespace unmapped::terrain;

namespace {

constexpr double PI = std::numbers::pi;

double flat_ground(double, double) { return 0.0; }

double angle_diff(double a, double b) {
    double d = std::fmod(a - b, 2.0 * PI);
    if (d > PI) {
        d -= 2.0 * PI;
    } else if (d < -PI) {
        d += 2.0 * PI;
    }
    return std::abs(d);
}

double len(VrVec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

// A head at local (hx, hy, hz) looking along heading h (radians from -Z
// towards +X) and pitched by p (radians, negative down).
VrPose head_pose(double hx, double hy, double hz, double h = 0.0, double p = 0.0) {
    VrPose pose;
    pose.position = {hx, hy, hz};
    pose.forward = {std::sin(h) * std::cos(p), std::sin(p), -std::cos(h) * std::cos(p)};
    pose.up = {-std::sin(h) * std::sin(p), std::cos(p), std::cos(h) * std::sin(p)};
    return pose;
}

VrInput focused_input() {
    VrInput in;
    in.focused = true;
    in.head = head_pose(0.0, 1.6, 0.0);
    in.hand = in.head;
    return in;
}

}  // namespace

TEST_CASE("U134 snap turn about the head, hysteresis, twelve turns") {
    VrState s;
    s.origin = {10.0, 0.0, -5.0, 0.3};
    const VrState start = s;
    VrConfig cfg;
    const VrStart st;
    VrInput in = focused_input();
    in.head = head_pose(0.7, 1.6, -0.4);
    const VrVec3 h0 = origin_point(s.origin, in.head.position);
    in.right.x = 0.65;
    const VrEvents ev = vr_step(s, in, 0.0, flat_ground, cfg, st);
    CHECK(ev.turns == -1);
    const VrVec3 h1 = origin_point(s.origin, in.head.position);
    CHECK(std::abs(h1.x - h0.x) < 1e-9);
    CHECK(std::abs(h1.z - h0.z) < 1e-9);
    CHECK((std::abs(s.origin.x - start.origin.x) > 1e-3 || std::abs(s.origin.z - start.origin.z) > 1e-3));
    CHECK(angle_diff(s.origin.yaw, start.origin.yaw - PI / 6.0) < 1e-9);  // right: -30 degrees
    // Hysteresis: 0.65, 0.5, 0.65 is one turn; 0.65, 0.2, 0.65 two.
    auto turns_of = [&](std::vector<double> xs) {
        VrState t = start;
        int n = 0;
        for (double x : xs) {
            VrInput i2 = in;
            i2.right.x = x;
            n += std::abs(vr_step(t, i2, 0.0, flat_ground, cfg, st).turns);
        }
        return n;
    };
    CHECK(turns_of({0.65, 0.5, 0.65}) == 1);
    CHECK(turns_of({0.65, 0.2, 0.65}) == 2);
    CHECK(turns_of({-0.65, -0.2, -0.65, 0.0}) == 2);
    // Left is +30 degrees.
    VrState l = start;
    in.right.x = -0.7;
    CHECK(vr_step(l, in, 0.0, flat_ground, cfg, st).turns == 1);
    CHECK(angle_diff(l.origin.yaw, start.origin.yaw + PI / 6.0) < 1e-9);
    // Twelve turns give the start pose.
    VrState t = start;
    for (int k = 0; k < 12; ++k) {
        in.right.x = 0.9;
        vr_step(t, in, 0.0, flat_ground, cfg, st);
        in.right.x = 0.0;
        vr_step(t, in, 0.0, flat_ground, cfg, st);
    }
    CHECK(std::abs(t.origin.x - start.origin.x) < 1e-4);
    CHECK(std::abs(t.origin.z - start.origin.z) < 1e-4);
    CHECK(angle_diff(t.origin.yaw, start.origin.yaw) < 1e-4);
}

TEST_CASE("U135 stick shaping") {
    CHECK(shape_stick({0.1, 0.1}).x == 0.0);
    CHECK(shape_stick({0.0, 0.15}).y == 0.0);
    const VrStick full = shape_stick({0.6, 0.8});
    CHECK(std::abs(std::hypot(full.x, full.y) - 1.0) < 1e-12);
    CHECK(std::abs(full.x / full.y - 0.75) < 1e-12);
    const VrStick half = shape_stick({0.0, -0.575});
    CHECK(std::abs(std::hypot(half.x, half.y) - 0.5) < 1e-12);
    CHECK(half.y < 0.0);
    const VrStick over = shape_stick({1.0, 1.0});  // a stick past the unit circle
    CHECK(std::hypot(over.x, over.y) <= 1.0 + 1e-12);
    CHECK(std::abs(over.x - over.y) < 1e-12);
}

TEST_CASE("U136 walk: speeds, level walking, up-axis rule, hand mode, dt clamp, --vr-eye") {
    VrConfig cfg;
    const VrStart st;
    auto moved = [&](VrInput in, double dt, const VrConfig& c) {
        VrState s;
        vr_step(s, in, dt, flat_ground, c, st);
        return VrVec3{s.origin.x, 0.0, s.origin.z};
    };
    VrInput in = focused_input();
    in.left = {0.0, 1.0};
    VrVec3 d = moved(in, 0.01, cfg);
    CHECK(std::abs(d.z + 0.014) < 1e-9);  // 1.4 m/s north
    CHECK(std::abs(d.x) < 1e-12);
    in.grip = 0.6;
    d = moved(in, 0.01, cfg);
    CHECK(std::abs(d.z + 0.06) < 1e-9);  // 6.0 with grip
    in.grip = 0.0;
    in.left = {1.0, 1.0};  // diagonal
    d = moved(in, 0.01, cfg);
    CHECK(len(d) <= 0.014 + 1e-12);
    // Pitched 60 degrees down: level, at full speed.
    in.left = {0.0, 1.0};
    in.head = head_pose(0.0, 1.6, 0.0, PI / 2.0, -PI / 3.0);  // facing east
    VrState s;
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(std::abs(s.origin.x - 0.014) < 1e-9);
    CHECK(std::abs(s.origin.z) < 1e-9);
    CHECK(std::abs(s.origin.y) < 1e-9);
    // Straight down: the head's up axis (east).
    in.head = head_pose(0.0, 1.6, 0.0, PI / 2.0, -PI / 2.0);
    d = moved(in, 0.01, cfg);
    CHECK(std::abs(d.x - 0.014) < 1e-9);
    // Straight up: the opposite of the up axis (still east).
    in.head = head_pose(0.0, 1.6, 0.0, PI / 2.0, PI / 2.0);
    d = moved(in, 0.01, cfg);
    CHECK(std::abs(d.x - 0.014) < 1e-9);
    // Strafe right while facing north goes east.
    in.head = head_pose(0.0, 1.6, 0.0);
    in.left = {1.0, 0.0};
    d = moved(in, 0.01, cfg);
    CHECK(std::abs(d.x - 0.014) < 1e-9);
    // Hand mode follows the left controller (pointing west), not the head.
    VrConfig hand = cfg;
    hand.move = VrMoveMode::hand;
    in.left = {0.0, 1.0};
    in.hand = head_pose(0.2, 1.0, -0.3, -PI / 2.0);
    d = moved(in, 0.01, hand);
    CHECK(std::abs(d.x + 0.014) < 1e-9);
    CHECK(std::abs(moved(in, 0.01, cfg).z + 0.014) < 1e-9);  // head mode: north
    // The origin's yaw turns the walking direction with it.
    VrState y;
    y.origin.yaw = -PI / 2.0;  // turned right: the head's -Z is east
    vr_step(y, in, 0.01, flat_ground, cfg, st);
    CHECK(std::abs(y.origin.x - 0.014) < 1e-9);
    // dt clamped at 0.05.
    d = moved(in, 0.5, cfg);
    CHECK(std::abs(d.z + 1.4 * 0.05) < 1e-9);
    // Not focused: no movement.
    in.focused = false;
    d = moved(in, 0.01, cfg);
    CHECK(len(d) == 0.0);
    // --vr-eye 1.7: the eyes at 1.7 m above the ground whatever the posture
    // (standing 1.6, crouching 0.9), lift ignored.
    VrConfig eye = cfg;
    eye.eye = 1.7;
    eye.lift = 0.5;
    for (double posture : {1.6, 0.9}) {
        VrState e;
        VrInput i2 = focused_input();
        i2.head = head_pose(0.0, posture, 0.0);
        for (int k = 0; k < 400; ++k) {
            vr_step(e, i2, 1.0 / 90.0, [](double, double) { return 12.0; }, eye, st);
        }
        CHECK(std::abs(origin_point(e.origin, i2.head.position).y - (12.0 + 1.7)) < 1e-6);
    }
    CHECK(foot_height(eye, 3.0, 1.2) == doctest::Approx(3.5));
}

TEST_CASE("U137 ground following") {
    // Falling step of 1 m: 63 % after tau (5.4 frames of 1/90 s at 0.06 s).
    double y = 0.0;
    for (int k = 0; k < 5; ++k) {
        y = follow_ground(y, -1.0, 1.0 / 90.0);
    }
    y = follow_ground(y, -1.0, (VR_GROUND_TAU * 90.0 - 5.0) / 90.0);
    CHECK(std::abs(-y - 0.632) <= 0.01);
    // A 2 m rising step is never more than 0.25 m below.
    y = 0.0;
    for (int k = 0; k < 90; ++k) {
        y = follow_ground(y, 2.0, 1.0 / 90.0);
        CHECK(2.0 - y <= 0.25 + 1e-12);
    }
    // A falling step is smoothed (not cut).
    y = 2.0;
    y = follow_ground(y, 0.0, 1.0 / 90.0);
    CHECK(y > 1.5);
    CHECK(y < 2.0);
    // In vr_step: the origin follows the ground under the head; reset sets
    // y = g at once; lift adds.
    VrConfig cfg;
    cfg.lift = 0.5;
    VrStart st;
    st.x = 100.0;
    st.z = 50.0;
    st.heading_deg = 90.0;
    VrInput in = focused_input();
    in.head = head_pose(0.3, 1.6, 0.2);
    const auto ramp = [](double x, double) { return x * 0.1; };
    VrState s = vr_start_state(st, in.head, ramp, cfg);
    const VrVec3 h = origin_point(s.origin, in.head.position);
    CHECK(std::abs(h.x - 100.0) < 1e-9);  // the head over the start's centre
    CHECK(std::abs(h.z - 50.0) < 1e-9);
    CHECK(std::abs(s.origin.y - (10.0 + 0.5)) < 1e-9);
    CHECK(std::abs(s.origin.yaw + PI / 2.0) < 1e-9);
    CHECK_FALSE(s.fly);
    in.left = {0.0, 1.0};
    for (int k = 0; k < 90; ++k) {
        vr_step(s, in, 1.0 / 90.0, ramp, cfg, st);  // walking east, uphill
    }
    const VrVec3 h2 = origin_point(s.origin, in.head.position);
    CHECK(h2.x > 101.0);
    CHECK(h2.x * 0.1 + 0.5 - s.origin.y <= 0.25);
    in.left = {};
    in.b = true;  // back to the start
    vr_step(s, in, 1.0 / 90.0, ramp, cfg, st);
    CHECK(std::abs(s.origin.y - 10.5) < 1e-9);
    CHECK(std::abs(origin_point(s.origin, in.head.position).x - 100.0) < 1e-9);
}

TEST_CASE("U138 fly mode") {
    VrConfig cfg;
    VrStart st;
    VrInput in = focused_input();
    VrState s;
    s.origin.y = 0.0;
    in.a = true;
    CHECK(vr_step(s, in, 0.0, flat_ground, cfg, st).fly_entered);
    CHECK(s.fly);
    CHECK(s.origin.y == 0.0);  // entering keeps the height
    in.a = false;
    in.left = {0.0, 1.0};
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(std::abs(s.origin.z + 0.08) < 1e-9);  // 8 m/s
    in.grip = 0.9;
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(std::abs(s.origin.z + 0.08 + 0.4) < 1e-9);  // 40 m/s
    in.left = {};
    in.right = {0.0, 1.0};
    in.grip = 0.0;
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(std::abs(s.origin.y - 0.04) < 1e-9);  // 4 m/s up
    in.grip = 0.9;
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(std::abs(s.origin.y - 0.24) < 1e-9);  // 20 m/s up
    for (int k = 0; k < 20000; ++k) {
        vr_step(s, in, 0.05, flat_ground, cfg, st);
    }
    CHECK(s.origin.y == doctest::Approx(2000.0));  // clamped to g + 2000
    in.right = {0.0, -1.0};
    for (int k = 0; k < 20000; ++k) {
        vr_step(s, in, 0.05, flat_ground, cfg, st);
    }
    CHECK(s.origin.y == 0.0);  // and never below g
    in.right = {0.0, 1.0};
    vr_step(s, in, 0.05, flat_ground, cfg, st);
    CHECK(s.origin.y > 0.5);
    // Leaving fly mode is a cut to the ground.
    in.right = {};
    in.a = true;
    CHECK(vr_step(s, in, 0.01, flat_ground, cfg, st).fly_left);
    CHECK_FALSE(s.fly);
    CHECK(s.origin.y == 0.0);
    // Start kinds: --above and --alt start flying.
    const auto g5 = [](double, double) { return 5.0; };
    st.kind = VrStart::Kind::above;
    st.value = 60.0;
    VrState a = vr_start_state(st, in.head, g5, cfg);
    CHECK(a.fly);
    CHECK(a.origin.y == 65.0);
    st.kind = VrStart::Kind::alt;
    st.value = 2.0;
    a = vr_start_state(st, in.head, g5, cfg);
    CHECK(a.fly);
    CHECK(a.origin.y == 5.0);  // at least the ground
}

TEST_CASE("U139 options of --vr") {
    using V = std::vector<std::string>;
    // Without --vr nothing changes.
    const V flat = {"/w.db", "--quality", "flat", "--bench", "--hud", "on"};
    VrOptions o = parse_vr_options(flat);
    CHECK_FALSE(o.vr);
    CHECK(o.args == flat);
    CHECK(o.lines.empty());
    // --vr implies quality vr and HUD off.
    o = parse_vr_options({"/w.db", "--vr", "--at-forest"});
    CHECK(o.vr);
    CHECK(o.args == V{"/w.db", "--at-forest", "--quality", "vr", "--hud", "off"});
    CHECK(o.lines.empty());
    // An explicit --quality flat wins and says so.
    o = parse_vr_options({"--vr", "/w.db", "--quality", "flat"});
    CHECK(o.args == V{"/w.db", "--quality", "flat", "--hud", "off"});
    CHECK(o.lines == V{"vr: quality flat by option"});
    // Every refusal of 6.2, in the spec's order, with the values removed.
    o = parse_vr_options({"/w.db", "--hud", "on", "--pitch", "10", "--picture-diff", "a.png", "b.png", "--gpu-view", "x", "--check", "/d",
                          "--bench", "--shot-sequence", "3", "2", "--screenshot", "/s.png", "--perf-frames", "5", "--perf", "walk",
                          "--stereo-proxy", "1024x1024", "--vr", "--heading", "90", "--stereo-proxy", "--year", "10"});
    CHECK(o.args == V{"/w.db", "--heading", "90", "--year", "10", "--quality", "vr", "--hud", "off"});
    CHECK(o.lines == V{"--stereo-proxy cannot be combined with --vr", "--perf cannot be combined with --vr",
                       "--perf-frames cannot be combined with --vr", "--screenshot cannot be combined with --vr",
                       "--shot-sequence cannot be combined with --vr", "--bench cannot be combined with --vr",
                       "--check cannot be combined with --vr", "--gpu-view cannot be combined with --vr",
                       "--picture-diff cannot be combined with --vr", "--pitch cannot be combined with --vr",
                       "--hud on cannot be combined with --vr"});
    // --hud off stays, once.
    o = parse_vr_options({"--vr", "--hud", "off"});
    CHECK(o.args == V{"--hud", "off", "--quality", "vr"});
    // Values and value errors.
    o = parse_vr_options({"--vr", "--vr-move", "hand", "--vr-lift", "0.5", "--vr-eye", "1.7"});
    CHECK(o.config.move == VrMoveMode::hand);
    CHECK(o.config.lift == 0.5);
    CHECK(o.config.eye == 1.7);
    CHECK(o.lines.empty());
    o = parse_vr_options({"--vr", "--vr-move", "foot", "--vr-lift", "3", "--vr-lift", "x", "--vr-eye", "0.9", "--vr-eye", "2.3"});
    CHECK(o.config.move == VrMoveMode::head);
    CHECK(o.config.lift == 0.0);
    CHECK_FALSE(o.config.eye.has_value());
    CHECK(o.lines == V{"--vr-move foot: head or hand", "--vr-lift 3: 0 to 2", "--vr-lift x: 0 to 2", "--vr-eye 0.9: 1.0 to 2.2",
                       "--vr-eye 2.3: 1.0 to 2.2"});
    CHECK(o.args == V{"--quality", "vr", "--hud", "off"});
    // Without --vr.
    o = parse_vr_options({"/w.db", "--vr-move", "head", "--vr-lift", "1", "--vr-eye", "1.7"});
    CHECK(o.lines == V{"--vr-move needs --vr", "--vr-lift needs --vr", "--vr-eye needs --vr"});
    CHECK(o.args == V{"/w.db"});
}

TEST_CASE("U140 vr_summary_line") {
    VrSummary v;
    v.map = 1024;
    v.quality = "vr";
    v.eye_width = 2016;
    v.eye_height = 2240;
    v.refresh_hz = 90;
    v.adapter = "GPU X";
    v.runtime = "SteamVR/OpenXR 2.7.4";
    auto frame = [](std::uint64_t interval, std::uint64_t main, std::uint64_t render, std::uint64_t gpu, bool settled = true,
                    bool focused = true) {
        VrFrame f;
        f.interval_us = interval;
        f.main_us = main;
        f.render_cpu_us = render;
        f.gpu_us = gpu;
        f.settled = settled;
        f.focused = focused;
        return f;
    };
    v.frames.push_back(frame(500000, 9000, 9000, 9000, false));  // before the settle: left out
    v.frames.push_back(frame(400000, 9000, 9000, 9000, true, false));  // unfocused: left out
    for (int i = 0; i < 96; ++i) {
        v.frames.push_back(frame(11100, 2000, 1000, 4000 + static_cast<std::uint64_t>(i) * 10));
    }
    v.frames.push_back(frame(17000, 6000, 6000, 5000));   // own 12.0: over 11.1; interval over 16.7
    v.frames.push_back(frame(30000, 3000, 1000, 5000));   // own 5.0: over 22.2, excused
    v.frames.push_back(frame(30000, 3000, 1000, 12000));  // gpu 12.0: over 22.2, not excused
    v.frames.push_back(frame(23000, 8000, 3200, 1000));   // main + render 11.2: not excused
    const std::string line = vr_summary_line(v);
    CHECK(line ==
          "UNMAPPED-VR v1: map 1024 quality vr eye 2016x2240 refresh 90 gpu \"GPU X\" runtime \"SteamVR/OpenXR 2.7.4\": frames 100, "
          "seconds 1.1; interval median 11.1, p95 11.1, p99 30.0, max 30.0 ms; own median 4.4, p95 4.9, p99 12.0 ms; gpu median 4.4, "
          "p95 4.9 ms; main median 2.0, p95 2.0 ms; render cpu median 1.0, p95 1.0 ms; own over 11.1 3; interval over 16.7 4, "
          "over 22.2 3 (excused 1); shots 0");
    // No counted frame.
    VrSummary e = v;
    e.frames = {frame(30000, 0, 0, 0, false)};
    CHECK(vr_summary_line(e).find(": frames 0, seconds 0.0; interval median 0.0") != std::string::npos);
    CHECK(vr_own_us(frame(1, 3, 4, 6)) == 7);
    CHECK(vr_own_us(frame(1, 3, 4, 8)) == 8);
}

// Headset feedback 4 (Q): the screenshot button's plain rules.
TEST_CASE("U178 the VR screenshot button: edge, rate, file name, line, option") {
    VrShotGate g;
    CHECK(!vr_shot_press(g, false, 0.0));
    CHECK(vr_shot_press(g, true, 0.1));    // the press edge
    CHECK(!vr_shot_press(g, true, 0.2));   // held: no edge
    CHECK(!vr_shot_press(g, false, 0.3));
    CHECK(!vr_shot_press(g, true, 0.6));   // an edge within 1 s: dropped
    CHECK(!vr_shot_press(g, false, 1.2));
    CHECK(vr_shot_press(g, true, 1.7));    // 1.6 s after the first
    CHECK(!vr_shot_press(g, false, 1.8));
    CHECK(!vr_shot_press(g, true, 2.69));  // 0.99 s after the last shot
    CHECK(!vr_shot_press(g, false, 2.8));
    CHECK(vr_shot_press(g, true, 2.71 + 0.1));

    CHECK(vr_shot_file_name(2026, 12, 3, 9, 5, 7, 1) == "20261203-090507-01.png");
    CHECK(vr_shot_file_name(2026, 1, 31, 23, 59, 59, 123) == "20260131-235959-123.png");
    CHECK(vr_shot_height(2368, 2536) == 1372);  // 1370.8 rounded, then even
    CHECK(vr_shot_height(1024, 1024) == 1280);
    CHECK(vr_shot_height(0, 0) == 720);

    CHECK(vr_heading_deg({0.0, 0.0, -1.0}) == doctest::Approx(0.0));
    CHECK(vr_heading_deg({1.0, 0.0, 0.0}) == doctest::Approx(90.0));
    CHECK(vr_heading_deg({0.0, 0.0, 1.0}) == doctest::Approx(180.0));
    CHECK(vr_heading_deg({-1.0, 0.0, 0.0}) == doctest::Approx(270.0));
    CHECK(vr_pitch_deg({0.0, 1.0, -1.0}) == doctest::Approx(45.0));
    CHECK(vr_pitch_deg({0.0, -0.5, -0.866025}) == doctest::Approx(-30.0).epsilon(1e-4));

    VrShotPlace p;
    p.head = {123.44, 56.75, -890.06};
    p.forward = {0.0, -0.5, -0.866025};  // north, 30 degrees down
    p.cell_x = 263;
    p.cell_y = 200;
    p.above = 1.73;
    CHECK(vr_shot_line("/r/out/vr/shots/20261203-090507-01.png", p) ==
          "vr: shot /r/out/vr/shots/20261203-090507-01.png: head 123.4 56.8 -890.1 m, cell 263 200, heading 0, pitch -30; return with "
          "--at 263 200 --heading 0 --above 1.7 (flat: also --pitch -30)");
    p.forward = {-0.0001, 0.0, -1.0};  // 359.99 rounds to 0
    CHECK(vr_shot_line("f.png", p).find("heading 0, pitch 0;") != std::string::npos);

    VrOptions o = parse_vr_options({"/w.db", "--vr", "--vr-shot-dir", "/r/out/vr/shots"});
    CHECK(o.shot_dir == "/r/out/vr/shots");
    CHECK(o.lines.empty());
    CHECK(std::find(o.args.begin(), o.args.end(), std::string("--vr-shot-dir")) == o.args.end());
    o = parse_vr_options({"/w.db", "--vr", "--vr-shot-dir"});
    CHECK(o.shot_dir.empty());
    REQUIRE(o.lines.size() == 1);
    CHECK(o.lines[0] == "--vr-shot-dir needs a directory");
    o = parse_vr_options({"/w.db", "--vr-shot-dir", "/d"});
    REQUIRE(o.lines.size() == 1);
    CHECK(o.lines[0] == "--vr-shot-dir needs --vr");
}

// --- The tour (--tour <file>): U179 to U181 ----------------------------------------------------

TEST_CASE("U179 parse_tour: the file's forms and its refusals") {
    const std::string text =
        "# a tour\n"
        "\n"
        "Forest edge: --at 120 340\n"
        "  Peak: north face : --at 5 6 --heading 270 --above 40.5  \r\n"
        "Lake: --heading -30 --at 0 0 --above 0";  // no newline at the end
    const TourParse t = parse_tour(text);
    REQUIRE(t.error.empty());
    REQUIRE(t.places.size() == 3);
    CHECK(t.places[0].label == "Forest edge");
    CHECK(t.places[0].cx == 120);
    CHECK(t.places[0].cy == 340);
    CHECK_FALSE(t.places[0].heading.has_value());
    CHECK_FALSE(t.places[0].above.has_value());
    CHECK(t.places[0].line == 3);
    CHECK(t.places[1].label == "Peak: north face");
    CHECK(*t.places[1].heading == 270.0);
    CHECK(*t.places[1].above == 40.5);
    CHECK(t.places[1].line == 4);
    CHECK(t.places[2].label == "Lake");
    CHECK(*t.places[2].heading == -30.0);
    CHECK(*t.places[2].above == 0.0);
    CHECK(t.places[2].line == 5);

    auto error_of = [](const std::string& s) { return parse_tour(s).error; };
    CHECK(error_of("") == "no places");
    CHECK(error_of("# only\n\n") == "no places");
    CHECK(error_of("A: --at 1 2\nB --at 1 2\n") == "line 2: not '<label>: --at <cx> <cy> [--heading <deg>] [--above <m>]'");
    CHECK(error_of(": --at 1 2") == "line 1: no label before ':'");
    CHECK(error_of("A: --at 1") == "line 1: --at needs two cells");
    CHECK(error_of("A: --at 1 x") == "line 1: --at needs two cells");
    CHECK(error_of("A: --at 1 2 --at 3 4") == "line 1: --at given twice");
    CHECK(error_of("A: --heading 10") == "line 1: no --at <cx> <cy>");
    CHECK(error_of("A: --at 1 2 --heading") == "line 1: --heading needs a number");
    CHECK(error_of("A: --at 1 2 --above x") == "line 1: --above needs a number");
    CHECK(error_of("A: --at 1 2 --above -1") == "line 1: --above -1: 0 to 2000");
    CHECK(error_of("A: --at 1 2 --above 5 --above 6") == "line 1: --above given twice");
    CHECK(error_of("A: --at 1 2 --pitch 5") == "line 1: '--pitch' is not --at, --heading or --above");
    CHECK(parse_tour("A: --at 1 2\n").places.size() == 1);
    // At most 64 places.
    std::string many;
    for (int i = 0; i < 64; ++i) {
        many += "P" + std::to_string(i) + ": --at " + std::to_string(i) + " 0\n";
    }
    CHECK(parse_tour(many).places.size() == 64);
    CHECK(error_of(many + "# c\nP64: --at 1 1\n") == "line 66: more than 64 places");
}

TEST_CASE("U180 tour_button and tour_index: press, hold one second, wrap") {
    TourGate g;
    CHECK(tour_button(g, false, 0.0) == TourStep::none);
    CHECK(tour_button(g, true, 1.0) == TourStep::none);   // down
    CHECK(tour_button(g, true, 1.5) == TourStep::none);   // still short
    CHECK(tour_button(g, false, 1.6) == TourStep::next);  // a short press: next at the release
    CHECK(tour_button(g, false, 1.7) == TourStep::none);
    CHECK(tour_button(g, true, 2.0) == TourStep::none);
    CHECK(tour_button(g, true, 2.99) == TourStep::none);
    CHECK(tour_button(g, true, 3.0) == TourStep::previous);  // held one second: back, at once
    CHECK(tour_button(g, true, 5.0) == TourStep::none);      // once per press
    CHECK(tour_button(g, false, 5.1) == TourStep::none);     // and nothing at the release
    CHECK(tour_button(g, true, 5.2) == TourStep::none);
    CHECK(tour_button(g, false, 5.25) == TourStep::next);

    CHECK(tour_index(-1, 3, TourStep::next) == 0);
    CHECK(tour_index(0, 3, TourStep::next) == 1);
    CHECK(tour_index(2, 3, TourStep::next) == 0);
    CHECK(tour_index(-1, 3, TourStep::previous) == 2);
    CHECK(tour_index(0, 3, TourStep::previous) == 2);
    CHECK(tour_index(2, 3, TourStep::previous) == 1);
    CHECK(tour_index(1, 3, TourStep::none) == 1);
    CHECK(tour_index(-1, 0, TourStep::next) == -1);
}

TEST_CASE("U181 tour_start, tour_line and the panel's text") {
    TourPlace foot;
    foot.label = "Ford";
    foot.cx = 3;
    foot.cy = 4;
    const VrStart a = tour_start(foot, 100.0, -50.0);
    CHECK(a.x == 100.0);
    CHECK(a.z == -50.0);
    CHECK(a.heading_deg == 0.0);
    CHECK(a.kind == VrStart::Kind::foot);
    TourPlace high = foot;
    high.heading = 135.0;
    high.above = 60.0;
    const VrStart b = tour_start(high, 1.0, 2.0);
    CHECK(b.kind == VrStart::Kind::above);
    CHECK(b.value == 60.0);
    CHECK(b.heading_deg == 135.0);
    // The start state of a place above the ground is in fly mode, on foot not.
    const VrGround flat = [](double, double) { return 10.0; };
    const VrConfig cfg;
    CHECK(vr_start_state(b, VrPose{}, flat, cfg).fly);
    CHECK(vr_start_state(b, VrPose{}, flat, cfg).origin.y == doctest::Approx(70.0));
    CHECK_FALSE(vr_start_state(a, VrPose{}, flat, cfg).fly);

    CHECK(tour_line(1, 7, "North cliffs", 120, 340, 269.6) == "tour 2/7 North cliffs: cell 120 340, heading 270");
    CHECK(tour_line(0, 1, "A", 0, 0, 359.7) == "tour 1/1 A: cell 0 0, heading 0");
    CHECK(tour_line(0, 1, "A", 0, 0, -90.0) == "tour 1/1 A: cell 0 0, heading 270");
    CHECK(tour_panel_text(6, 7, "North cliffs") == "7/7 North cliffs");
}

TEST_CASE("U500 V3D-16 r12: a tour jump turns the origin so that the head faces the place's heading") {
    const double deg = PI / 180.0;
    const VrGround flat = [](double, double) { return 10.0; };
    const VrConfig cfg;
    // A head turned by `yaw` degrees to the right in the room and pitched by `pitch` (negative: down).
    const auto head_turned = [deg](double yaw, double pitch) {
        VrPose p;
        p.position = {0.4, 1.6, -0.3};
        const double cy = std::cos(yaw * deg), sy = std::sin(yaw * deg), cp = std::cos(pitch * deg), sp = std::sin(pitch * deg);
        p.forward = {sy * cp, sp, -cy * cp};
        p.up = {-sy * sp, cp, cy * sp};
        return p;
    };
    const auto diff = [](double a, double b) {
        double d = std::fmod(a - b, 360.0);
        if (d > 180.0) {
            d -= 360.0;
        } else if (d < -180.0) {
            d += 360.0;
        }
        return std::abs(d);
    };
    // The head at rest: the yaw is vr_start_state's.
    CHECK(tour_origin_yaw(90.0, {0.0, 0.0, -1.0}, {0.0, 1.0, 0.0}) == doctest::Approx(-PI / 2.0));
    for (const double heading : {0.0, 54.0, 179.5, 180.0, 249.0, 359.0}) {
        for (const double yaw : {0.0, 35.0, 90.0, 179.0, 181.0, 249.0, 355.0, -120.0, 725.0}) {
            for (const double pitch : {0.0, -25.0, 40.0, -89.9}) {
                const VrPose head = head_turned(yaw, pitch);
                VrStart st;
                st.x = 100.0;
                st.z = -50.0;
                st.heading_deg = heading;
                st.kind = VrStart::Kind::above;
                st.value = 3.0;
                const VrState s = tour_start_state(st, head, flat, cfg);
                CHECK(s.origin.yaw > -PI - 1e-12);
                CHECK(s.origin.yaw <= PI + 1e-12);
                CHECK(s.origin.yaw == doctest::Approx(tour_origin_yaw(heading, head.forward, head.up)));
                // The head faces the heading (looking nearly straight down, its level facing does).
                const VrVec3 f = origin_direction(s.origin, walk_direction(head.forward, head.up));
                CHECK(diff(vr_heading_deg(f), heading) < 1e-6);
                if (std::abs(pitch) < 80.0) {
                    const VrVec3 fw = origin_direction(s.origin, head.forward);
                    CHECK(diff(vr_heading_deg(fw), heading) < 1e-6);
                    CHECK(vr_pitch_deg(fw) == doctest::Approx(pitch));  // the pitch stays the player's
                }
                // The head over the place, the height as vr_start_state's.
                const VrVec3 h = origin_point(s.origin, head.position);
                CHECK(h.x == doctest::Approx(100.0));
                CHECK(h.z == doctest::Approx(-50.0));
                CHECK(s.origin.y == doctest::Approx(13.0));
                CHECK(s.fly);
            }
        }
    }
    // Before r12 the origin alone faced the heading: a head turned 195 degrees faced 249 at a stop of 54.
    VrStart st;
    st.heading_deg = 54.0;
    const VrPose turned = head_turned(195.0, 0.0);
    const VrVec3 old_f = origin_direction(vr_start_state(st, turned, flat, cfg).origin, turned.forward);
    CHECK(diff(vr_heading_deg(old_f), 249.0) < 1e-6);
    const VrVec3 new_f = origin_direction(tour_start_state(st, turned, flat, cfg).origin, turned.forward);
    CHECK(diff(vr_heading_deg(new_f), 54.0) < 1e-6);
}
