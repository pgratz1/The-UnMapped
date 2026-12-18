#pragma once

// V3D-15 r5 (16.3): collision in VR (docs/specs/v3d-15-flat-walk.md).
//
// Plain C++, no Godot types. vr_walk_step wraps V3D-11's vr_step: the
// stick's movement on foot is resolved against the flat walk's collision
// world (walk_collide.hpp: stop and slide at the head's ground point), the
// room-scale movement of the head is never blocked or pushed back, and the
// feet stand on rocks, stumps, logs and marker models up to a step high, the
// view lifted with a smoothed, rate-limited lag. Flying passes through
// everything. Without a collision world (--no-collide) it is vr_step.
// TerrainPreview (terrain_preview_vr.cpp) supplies the world; the unit tests
// (gdext/tests/walk_r5_test.cpp) use this file alone.

#include "terrain/vr_move.hpp"
#include "terrain/flat_walk.hpp"  // SUBSTEP_M
#include "terrain/walk_collide.hpp"

namespace unmapped::terrain {

inline constexpr double VR_BODY_R_M = 0.25;       // the body's radius in VR (the near plane is 0.05 m)
inline constexpr double VR_TOUCH_M = 0.02;   // a penetration up to this is touching, not inside (16.3)
inline constexpr double VR_STEP_TAU = 0.10;       // s: the lift's lag
inline constexpr double VR_STEP_UP_MPS = 2.0;     // the lift's largest speed up
inline constexpr double VR_STEP_DOWN_MPS = 3.0;   // and down (off a log or rock: a smooth descent, not a fall)

struct VrWalk {
    double lift = 0.0;         // the view's lift above the plain ground's height (smoothed)
    double feet = 0.0;         // the logical feet's height (ground or a top stood on)
    bool feet_known = false;   // false: the next step takes the ground under the head
    double placed_moved = 0.0; // the last placement's move out of a solid (m; 0: none)
};

struct VrWalkEvents {
    VrEvents ev;
    bool collided = false;   // the world was there (not --no-collide)
    bool held = false;       // stick movement waited for a cell (hold)
    bool blocked = false;    // the stick's movement was shortened
    bool inside = false;     // the head stood inside a solid at the start of the move
    double wanted = 0.0;     // m the stick asked for this frame
    double moved = 0.0;      // m it moved
};

// One frame. `world` null or without shapes: vr_step unchanged (the lift is
// 0). `hold`: stick movement waits this frame (cells not built yet).
VrWalkEvents vr_walk_step(VrWalk& walk, VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg,
                          const VrStart& start, const CollideWorld* world, bool hold = false);

// After a placement (the start, a tour stop): the feet on the ground or on a
// top at most STEP_UP_M above it, the lift applied at once (a cut).
void vr_walk_place(VrWalk& walk, VrState& state, const VrPose& head, const VrGround& ground, const VrConfig& cfg, const CollideWorld* world);

// The lift's step towards `target` over dt (VR_STEP_TAU, rate-limited).
[[nodiscard]] double vr_lift_toward(double lift, double target, double dt) noexcept;

}  // namespace unmapped::terrain
