#pragma once

// V3D-15 r5 (16.3): collision in VR (docs/specs/v3d-15-flat-walk.md).
//
// Plain C++, no Godot types. vr_walk_step wraps V3D-11's vr_step: the
// head's whole movement on foot (the sticks' and, r6, the room's: leaning
// and walking in the room) is resolved against the flat walk's collision
// world (walk_collide.hpp: stop and slide at the head's ground point), so a
// head leaning into a trunk or rock is pushed back by the rig; the feet stand
// on rocks, stumps, logs and marker models up to a step high, the view lifted
// with a smoothed, rate-limited lag; the right stick pushed up jumps (r6).
// Flying passes through everything. Without a collision world
// (--no-collide) it is vr_step, but for the jump.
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
// r10 (16.9; Paul's headset run of 2026-12-19 at 520 500: running onto a
// rock flush with a slope he sank into it and was slowly pushed back out):
// the view never lags more than this below the feet. Running over a rock top
// while the ground under it falls away, the lift must grow as fast as the run
// times the slope (6 m/s over a slope of 1: 6 m/s), and its rate limit of
// VR_STEP_UP_MPS left the eye up to 1.5 m inside the rock. One step up is
// still eased whole.
inline constexpr double VR_LIFT_LAG_M = STEP_UP_M;
// r11 (16.11; Paul's headset run of 2026-12-19 after r10, seated, the eye
// about 1.15 m over the feet: "I seemed to sink in and get pushed back"):
// the view's feet are the feet less an ease that only a step makes. A rise
// of the feet steeper than a walkable rock slope (ROCK_SLOPE_MAX times the
// frame's horizontal move) is a step: its excess is eased (VR_STEP_TAU,
// VR_STEP_UP_MPS, at most VR_LIFT_LAG_M); a climb along a rock or the
// ground is followed exactly, so running up or across a rock never leaves
// the view behind; a drop likewise eases down (VR_STEP_DOWN_MPS). The ease
// never puts the eye lower than VR_EYE_CLEAR_M over any surface the feet
// could stand on within VR_EYE_CLEAR_R_M of the head (ground and rock tops
// up to a step over the feet: higher rock is a wall the body keeps off), so
// the eye never enters a rock it climbs onto; it never lifts the view above
// the feet (a player crouching in the room keeps his height).
inline constexpr double VR_EYE_CLEAR_M = 0.15;
inline constexpr double VR_EYE_CLEAR_R_M = 0.35;
// r6 (16.5): the jump on the right stick pushed up (y forward), on foot only:
// above VR_JUMP_ON with y dominant (y > |x|, so a snap turn never jumps),
// armed again below VR_JUMP_OFF (one push, one jump). The flat walk's jump
// (JUMP_MPS, GRAVITY: apex 1.5 m). The right stick pulled down does nothing
// on foot (kept for sneaking).
inline constexpr double VR_JUMP_ON = 0.7;
inline constexpr double VR_JUMP_OFF = 0.3;

struct VrWalk {
    double lift = 0.0;         // the view's lift above the plain ground's height (smoothed)
    double feet = 0.0;         // the logical feet's height (ground or a top stood on)
    bool feet_known = false;   // false: the next step takes the ground under the head
    double placed_moved = 0.0; // the last placement's move out of a solid (m; 0: none)
    // r6 (16.5): the head's place in the rig after last frame (its local
    // position): the room's movement since is resolved with the stick's.
    VrVec3 prev_local;
    bool prev_known = false;
    // r6 (16.5): the jump.
    bool air = false;          // in a jump or a fall from it
    double vy = 0.0;           // m/s, up positive
    bool jump_armed = true;    // the right stick came back below VR_JUMP_OFF
    double ground_f = 0.0;     // the feet when last standing (the air's climb, as the flat walk)
    // r11 (16.11): the view's feet are feet - ease (positive: the view below
    // the feet after a step up; negative: above them after a step down).
    double ease = 0.0;
};

struct VrWalkEvents {
    VrEvents ev;
    bool collided = false;   // the world was there (not --no-collide)
    bool held = false;       // stick movement waited for a cell (hold)
    bool blocked = false;    // the stick's movement was shortened
    bool inside = false;     // the head stood inside a solid at the start of the move
    double wanted = 0.0;     // m the sticks and the room asked for this frame
    double moved = 0.0;      // m it moved
    bool pushed = false;     // r6: the room's movement (a lean) was shortened: the rig pushed back
    double push = 0.0;       // r6: m the rig was moved back this frame
    bool jumped = false;     // r6: a jump started
    bool landed = false;     // r6: a jump ended on the ground or a top
    bool bumped = false;     // r6: a rise stopped by a branch or a rock above the head
    double rise = 0.0;       // r6: the feet's rise this frame on foot (m; the exit line's largest)
    bool rim = false;        // r11: stepping down, the feet held where the body fits (16.11)
    bool placed = false;     // r11: a landing from flight inside a solid was a placement
};

// One frame. `world` null or without shapes: vr_step unchanged (the lift is
// 0). `hold`: stick movement waits this frame (cells not built yet).
VrWalkEvents vr_walk_step(VrWalk& walk, VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg,
                          const VrStart& start, const CollideWorld* world, bool hold = false);

// After a placement (the start, a tour stop): the feet on the ground or on a
// top at most STEP_UP_M above it, the lift applied at once (a cut).
void vr_walk_place(VrWalk& walk, VrState& state, const VrPose& head, const VrGround& ground, const VrConfig& cfg, const CollideWorld* world);

// r7 (16.5): the unit direction out of the solids holding p (the sum of
// their push-outs; zero when none holds it). A move from p with a part
// against it has that part cut; the rest is taken.
[[nodiscard]] WalkVec2 vr_outward(const CollideWorld& w, WalkVec2 p, const Body& b);

// The lift's step towards `target` over dt (VR_STEP_TAU, rate-limited).
[[nodiscard]] double vr_lift_toward(double lift, double target, double dt) noexcept;

// r11 (16.11): the highest surface the feet could stand on (ground, rock tops
// at most `limit`) at (x, z) and on two rings round it out to
// VR_EYE_CLEAR_R_M.
[[nodiscard]] double vr_surface_near(const CollideWorld& w, const VrGround& ground, double x, double z, double limit);

}  // namespace unmapped::terrain
