// Spec V3D-14 6.13: the directional shadow's grid far from the origin
// (shadow_fit.hpp). U332 to U336.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "terrain/atmosphere.hpp"
#include "terrain/perf.hpp"
#include "terrain/shadow_fit.hpp"

using namespace unmapped::terrain;

namespace {

double dot3(const Vec3d& a, const Vec3d& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

struct Pose {
    Vec3d eye;
    double heading, pitch;
};

// A head standing still in the headset: sub-millimetre drift and a few
// hundredths of a degree a frame (the recorded run of 2026-12-15 moved
// 0.05 to 0.3 mm and 0.01 to 0.05 degrees a frame at the snow stop).
std::vector<Pose> standing_head(const Vec3d& at, double heading, double pitch, int frames) {
    std::vector<Pose> out;
    std::uint32_t s = 12345u;
    auto next = [&s]() {
        s = s * 1664525u + 1013904223u;
        return static_cast<double>(s >> 8) / 16777216.0 - 0.5;  // [-0.5, 0.5)
    };
    Pose p{at, heading, pitch};
    for (int i = 0; i < frames; ++i) {
        out.push_back(p);
        p.eye[0] += 0.0004 * next();
        p.eye[1] += 0.0002 * next();
        p.eye[2] += 0.0004 * next();
        p.heading += 0.06 * next();
        p.pitch += 0.04 * next();
    }
    return out;
}

struct Moves {
    double worst_x = 0.0, worst_y = 0.0;
    int frames_x = 0, frames_y = 0;  // frames whose grid moved more than 0.05 texel
};

// The split-1 grid of the vr quality (two splits, 40 m, atlas `atlas`) over
// the poses, with the light rolled by shadow_roll_next when `roll` is set.
Moves grid_moves(const std::vector<Pose>& poses, const std::array<double, 3>& dir, bool roll, int atlas) {
    const LightAxes base = light_axes(dir);
    Moves m;
    bool has = false;
    double r = 0.0;
    ShadowGrid prev{};
    LightAxes prev_axes{};
    for (std::size_t i = 0; i < poses.size(); ++i) {
        const Pose& p = poses[i];
        const double next = roll ? shadow_roll_next(base.x, base.y, p.eye, has, r) : 0.0;
        const bool same = has && next == r;
        has = true;
        r = next;
        const LightAxes a = rolled(base, r);
        const ShadowGrid g = godot_split_fit(p.eye, p.heading, p.pitch, 100.0, 0.05, 40.0, a.x, a.y, atlas);
        if (i > 0 && (same || !roll)) {
            const std::array<double, 2> mv = shadow_grid_move(prev, g, a.x, a.y, p.eye);
            m.worst_x = std::max(m.worst_x, mv[0]);
            m.worst_y = std::max(m.worst_y, mv[1]);
            m.frames_x += mv[0] > 0.05 ? 1 : 0;
            m.frames_y += mv[1] > 0.05 ? 1 : 0;
        }
        prev = g;
        prev_axes = a;
    }
    (void)prev_axes;
    return m;
}

// The snow stops of the headset reviews (seed 42 at 2048, cell 792 1649 and
// 793 1650), about 10.6 km from the origin; morning and early afternoon.
const Vec3d SNOW_A{-3712.36, 598.21, 9993.23};
const Vec3d SNOW_B{-3698.44, 601.30, 10008.21};

}  // namespace

TEST_CASE("U332 the roll puts the head on the plane square to the light's rolled y axis") {
    for (const int minutes : {7 * 60, 9 * 60, 13 * 60 + 32, 17 * 60}) {
        const LightAxes a = light_axes(sun_direction(minutes));
        for (const Vec3d& head : {SNOW_A, SNOW_B, Vec3d{5000.0, 40.0, -7000.0}, Vec3d{0.5, 1.0, 0.25}}) {
            const LightAxes r = rolled(a, shadow_roll_for(a.x, a.y, head));
            CHECK(std::abs(dot3(r.y, head)) < 1.0e-6 * (1.0 + std::sqrt(dot3(head, head))));
            // Still a light along the same direction, orthonormal.
            CHECK(std::abs(dot3(r.z, a.z) - 1.0) < 1.0e-12);
            CHECK(std::abs(dot3(r.x, r.y)) < 1.0e-12);
            CHECK(std::abs(dot3(r.x, r.x) - 1.0) < 1.0e-12);
        }
    }
}

TEST_CASE("U333 the roll is held within SHADOW_ROLL_HOLD_M of its plane and taken afresh past it") {
    const LightAxes a = light_axes(sun_direction(9 * 60));
    const double r0 = shadow_roll_for(a.x, a.y, SNOW_A);
    CHECK(shadow_roll_next(a.x, a.y, SNOW_A, false, 0.0) == r0);
    const LightAxes r = rolled(a, r0);
    // 50 m along the rolled y axis: held; 80 m: a new roll.
    const Vec3d near{SNOW_A[0] + 50.0 * r.y[0], SNOW_A[1] + 50.0 * r.y[1], SNOW_A[2] + 50.0 * r.y[2]};
    const Vec3d far{SNOW_A[0] + 80.0 * r.y[0], SNOW_A[1] + 80.0 * r.y[1], SNOW_A[2] + 80.0 * r.y[2]};
    CHECK(shadow_roll_next(a.x, a.y, near, true, r0) == r0);
    CHECK(shadow_roll_next(a.x, a.y, far, true, r0) != r0);
    // Walking along x' (or along the light) never needs a new roll.
    const Vec3d along{SNOW_A[0] + 900.0 * r.x[0], SNOW_A[1] + 900.0 * r.x[1], SNOW_A[2] + 900.0 * r.x[2]};
    CHECK(shadow_roll_next(a.x, a.y, along, true, r0) == r0);
}

TEST_CASE("U334 Godot's float fit: a still head 10 km out moves the shadow grid every frame; at the origin it does not") {
    // The cause of the headset's shadow noise (6.13), kept as a test so a
    // change of the fit's inputs that brings it back is caught.
    const std::array<double, 3> dir = sun_direction(13 * 60 + 32);
    const Moves far_a = grid_moves(standing_head(SNOW_B, 337.0, -24.0, 120), dir, false, 4096);
    CHECK(far_a.frames_x + far_a.frames_y > 60);
    CHECK(std::max(far_a.worst_x, far_a.worst_y) > 0.3);
    const Moves origin = grid_moves(standing_head(Vec3d{3.0, 40.0, -5.0}, 337.0, -24.0, 120), dir, false, 4096);
    CHECK(origin.frames_x == 0);
    CHECK(origin.frames_y == 0);
    CHECK(std::max(origin.worst_x, origin.worst_y) < 0.02);
}

TEST_CASE("U335 with the roll the coarse (y) axis of the grid stays still under a still head far out") {
    for (const int minutes : {7 * 60, 9 * 60, 13 * 60 + 32, 16 * 60}) {
        const std::array<double, 3> dir = sun_direction(minutes);
        for (const Vec3d& at : {SNOW_A, SNOW_B, Vec3d{9000.0, 300.0, 9000.0}, Vec3d{-12000.0, 900.0, 2000.0}}) {
            const Moves m = grid_moves(standing_head(at, 319.0, -35.0, 120), dir, true, 4096);
            CHECK(m.frames_y == 0);
            CHECK(m.worst_y < 0.02);
        }
    }
}

TEST_CASE("U336 the vr quality's first split keeps the x texel, and so the jitter left by the fit, under a centimetre") {
    // The jitter along x cannot be removed (U334): it is at most half a
    // texel, so the vr quality's split and atlas bound it.
    const QualitySettings v = quality_settings(Quality::vr);
    CHECK(v.shadow_splits == 2);
    CHECK(v.shadow_atlas == 8192);
    CHECK(v.shadow_split1 == 50);
    const double far = 0.05 + static_cast<double>(v.shadow_split1) / 1000.0 * (static_cast<double>(v.shadow_distance) - 0.05);
    const LightAxes a = light_axes(sun_direction(9 * 60));
    const ShadowGrid g = godot_split_fit(SNOW_A, 319.0, -35.0, 100.0, 0.05, far, a.x, a.y, v.shadow_atlas);
    CHECK(static_cast<double>(g.texel_x) < 0.01);
    CHECK(static_cast<double>(g.texel_y) < 0.02);
    // The flat quality keeps Godot's atlas and V3D-10's split.
    const QualitySettings f = quality_settings(Quality::flat);
    CHECK(f.shadow_atlas == 4096);
    CHECK(f.shadow_split1 == 100);
}
