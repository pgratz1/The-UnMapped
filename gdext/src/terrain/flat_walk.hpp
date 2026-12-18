#pragma once

// V3D-15 4, 5: the flat screen's walk and fly (docs/specs/v3d-15-flat-walk.md).
//
// Plain C++, no Godot types. Minecraft's keys: in walk mode WASD walk level
// by the heading with gravity, a jump on Space, sneak on Shift and sprint on
// Ctrl or W twice; the feet follow the drawn ground (through `support`) and
// the eye follows the feet through two cascaded first-order lags, so a kink
// of the triangulated ground is felt as a bounded acceleration, not a step.
// Fly mode is level flight (Space up, Shift down) through everything.
// TerrainPreview (terrain_preview_walk.cpp) feeds it the keys and mouse,
// the support and the collision of walk_collide.hpp, and places its camera
// at (x, camera_y, z). The unit tests (gdext/tests/flat_walk_test.cpp) use
// this file alone. Viewer-side doubles; nothing reaches a world file.

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "terrain/walk_collide.hpp"

namespace unmapped::terrain {

// --- 5. Constants ---------------------------------------------------------------------------
inline constexpr double WALK_MPS = 4.3;
inline constexpr double SPRINT_MPS = 8.5;   // r3 (Paul, 2026-12-17: "running/sprinting should be faster")
inline constexpr double SNEAK_MPS = 1.3;
inline constexpr double EYE_M = 1.7;        // = VR_FALLBACK_EYE
inline constexpr double SNEAK_EYE_M = 1.4;
inline constexpr double GRAVITY = 32.0;     // m/s^2
inline constexpr double JUMP_MPS = 9.8;     // r3: apex 1.50 m (was 8.9, 1.24 m)
inline constexpr double FALL_MAX_MPS = 78.0;
inline constexpr double H_TAU_GROUND = 0.05;
inline constexpr double H_TAU_AIR = 0.30;
inline constexpr double H_TAU_AIR_GAIN = 0.10;  // r3: in the air, speed gained towards the wish
inline constexpr double STICK_DROP_M = 0.05;
inline constexpr double STICK_SLOPE = 1.5;  // 56 degrees
inline constexpr double VIEW_TAU = 0.05;
inline constexpr double VIEW_MAX_BELOW = 0.65;  // r3: above STEP_UP_M, so a step onto a rock is smoothed, not cut
inline constexpr double VIEW_MAX_ABOVE = 1.0;
inline constexpr double EYE_TAU = 0.08;
inline constexpr double DT_MAX = 0.05;
inline constexpr double SUBSTEP_M = 0.25;
inline constexpr double TAP_S = 0.30;       // press edge to press edge
inline constexpr std::array<double, 10> FLY_SPEEDS = {2.0, 5.0, 10.0, 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0};
inline constexpr int FLY_DEFAULT_INDEX = 2;  // 10 m/s
inline constexpr double FLY_SPRINT = 2.0;
inline constexpr double EYE_MIN_ABOVE = 0.3;
inline constexpr double WALK_MAX_ALTITUDE = 30000.0;  // fly_state's MAX_ALTITUDE
inline constexpr double WALK_ABOVE_MAX = 2.2;         // --above and tour stops at or below this walk (5)
// The look keys (unchanged from the fly camera).
inline constexpr double WALK_ARROW_YAW_DEG_PER_S = 90.0;
inline constexpr double WALK_ARROW_PITCH_DEG_PER_S = 60.0;

// r3 (Paul, 2026-12-17: "eyes should be above the water till we get
// swimming working"): on the flat screen the eye stays about
// FLAT_EYE_ABOVE_WATER_M above deep water. The feet stand on the larger of
// the bed and level + FLAT_EYE_ABOVE_WATER_M - EYE_M, blended over
// FLAT_WADE_BLEND_M (a smooth maximum), so wading into deep water lifts the
// eye without a kink. VR keeps swim_support.
inline constexpr double FLAT_EYE_ABOVE_WATER_M = 1.0;
inline constexpr double FLAT_WADE_BLEND_M = 0.3;
[[nodiscard]] double flat_wade_support(double ground, std::optional<double> level) noexcept;

enum class WalkMode { walk, fly };

// The keys held this frame.
struct WalkKeys {
    bool w = false, a = false, s = false, d = false;
    bool e = false, q = false;
    bool space = false, shift = false, ctrl = false;
    bool left = false, right = false, up = false, down = false;  // arrows
};

struct WalkInput {
    WalkKeys keys;
    double yaw_deg = 0.0;    // mouse deltas (positive: turn right)
    double pitch_deg = 0.0;  // positive: look up
};

// The wanted movement of the keys (4): forward and right -1, 0 or 1;
// up (fly only: Space or E, less Shift or Q).
struct WalkWish {
    int forward = 0;
    int right = 0;
    int up = 0;
};
[[nodiscard]] WalkWish walk_wish(const WalkKeys& k, WalkMode mode) noexcept;
// The level unit direction of a wish at a heading (0 north -Z, 90 east +X);
// (0, 0) for no wish. Diagonals are not faster.
[[nodiscard]] WalkVec2 wish_direction(double heading_deg, int forward, int right) noexcept;

struct WalkState {
    // Feet and velocities.
    double x = 0.0;
    double f = 0.0;  // the feet's height
    double ground_f = -1.0e30;  // r3: the feet's height when last on the ground (in the air, a rock below ground_f + STEP_UP_M does not block)
    double z = 0.0;
    double vx = 0.0, vz = 0.0, vy = 0.0;
    bool on_ground = true;
    WalkMode mode = WalkMode::walk;
    double heading_deg = 0.0;
    double pitch_deg = 0.0;
    int fly_index = FLY_DEFAULT_INDEX;
    // Sprint latch, taps and edges.
    bool latch = false;
    double clock = 0.0;  // s, the frame deltas summed
    double last_space = -1.0e9;
    double last_w = -1.0e9;
    bool space_was = false;
    bool w_was = false;
    // The view's filter stages and the eye offset (6).
    double s1 = 0.0, s2 = 0.0, e = EYE_M;
    double camera_y = EYE_M;
    // Seconds in each mode (the exit line, 8.1).
    double walk_s = 0.0;
    double fly_s = 0.0;
};

// What the scene supplies: the support of the feet (5: swim_support of the
// drawn ground), the drawn ground (the eye's floor), the collision (shapes
// may be absent: --no-collide) and the map's bound on |x| and |z|.
struct WalkWorld {
    CollideWorld collide;
    std::function<double(double, double)> ground;
    double bound = 1.0e9;
    // r3: the collision cells round the feet are not built yet: no
    // horizontal move this frame (the scene builds them on workers; a
    // main-thread build was a visible hitch).
    bool hold = false;
};

struct WalkEvents {
    bool mode_changed = false;  // the mode is now state.mode
    bool jumped = false;
    bool escaped = false;       // a substep started inside a shape (nearest_free)
    bool rim_landed = false;    // r5 (16.1): a fall landed on a higher part within the body's radius
    bool latch_ended = false;
    double moved = 0.0;         // horizontal m this frame
    bool held = false;          // r3: no horizontal move (WalkWorld::hold)
    bool bumped = false;        // r3: a rise stopped by a branch or a rock above the head
};

// One frame (5): look, edges, then the walk or fly step. frame_dt is the
// frame's delta (the clock for taps and the arrows); the movement uses
// min(frame_dt, DT_MAX).
WalkEvents walk_step(WalkState& s, const WalkInput& in, double frame_dt, const WalkWorld& w);

// Placements (5): the feet at (x, z) on the support, moved out of any shape
// by nearest_free (when the world has shapes), mode walk; the filter reset.
FreeResult place_walk(WalkState& s, double x, double z, const WalkWorld& w);
// A fly placement: the camera at (x, camera_y, z) (the feet EYE_M below,
// not under the support).
void place_fly(WalkState& s, double x, double camera_y, double z, const WalkWorld& w);

// The fly speed in m/s (x FLY_SPRINT when sprinting).
[[nodiscard]] double fly_speed(const WalkState& s, bool sprint) noexcept;
// One step of FLY_SPEEDS, saturating at 2 and 2000.
void fly_speed_step(WalkState& s, int delta) noexcept;
// The index of v in FLY_SPEEDS (none when it is not one of them).
[[nodiscard]] std::optional<int> fly_speed_index(double v) noexcept;
// The speed a walk frame moves at for these keys (sneak, sprint, walk).
[[nodiscard]] double walk_speed(const WalkState& s, const WalkKeys& k) noexcept;
// --above a: the start walks when a <= WALK_ABOVE_MAX (5).
[[nodiscard]] bool above_walks(double above) noexcept;
// The start's mode (5): walk with --walk, or with --above a <= 2.2; else fly.
[[nodiscard]] bool start_walks(bool walk_option, std::optional<double> above) noexcept;
// A tour stop's mode (5): walk without --above or with above <= 2.2.
[[nodiscard]] bool tour_stop_walks(std::optional<double> above) noexcept;

// --- 7. Options ------------------------------------------------------------------------------
struct WalkOptions {
    bool walk = false;        // --walk
    bool fullscreen = false;  // --fullscreen
    bool no_collide = false;  // --no-collide
    bool shot_dir_given = false;
    std::string shot_dir;     // --shot-dir <dir>
    std::string script;       // --walk-script <file> (r3)
};
// The runs that take _process's earlier branches (7), in the order they are
// named in refusals.
inline constexpr const char* WALK_REFUSED_WITH[] = {"--vr", "--perf", "--perf-frames", "--bench", "--screenshot", "--shot-sequence",
                                                    "--check", "--replay", "--picture-diff"};
// Clears each given walk option that a run in args (or vr) excludes and
// returns its line "<option> cannot be combined with <other>" (other: the
// first of WALK_REFUSED_WITH present), in the order --walk, --fullscreen,
// --shot-dir, --no-collide (r5: --no-collide is kept with --vr, where it
// turns VR collision off). The run continues without it.
[[nodiscard]] std::vector<std::string> refuse_walk_options(WalkOptions& o, const std::vector<std::string>& args, bool vr);
// r3: --walk-script <file> (a --walk run, for pictures and checks by hand):
// the run's keys come from the file, not the keyboard. One step a line, '#'
// starts a comment:
//   keys <frames> [w a s d e q space ctrl shift ...]   hold these for <frames> frames
//   wait <frames>        no keys
//   turn <deg>           yaw by <deg> (positive: right) in one frame
//   pitch <deg>          pitch by <deg> (positive: up) in one frame
//   aim tree|rock [n]    turn to the n-th nearest tree or rock solid (from 1), at its part at eye height
//   press tree|rock [n]  the same, then W turned to it each frame until the walker stops (at most 900 frames)
//   shot                 F2's picture
//   tour                 B: the next tour stop
//   quit                 end the run (after the pictures are written)
struct WalkScriptStep {
    enum class Op { keys, turn, pitch, aim, press, shot, tour, quit };
    Op op = Op::keys;
    int frames = 0;
    WalkKeys keys;
    double value = 0.0;
    bool rock = false;  // aim: a rock (else a tree)
    bool wood = false;  // r5: aim at a stump or log (low wood, or under r4 a stump's or snag's tree shape)
};
// The steps, or the first error as "line <n>: <what>" in *error.
[[nodiscard]] std::vector<WalkScriptStep> parse_walk_script(const std::string& text, std::string* error);

// F2's folder: <root>/out/vr/shots with root = UNMAPPED_BUILD_ROOT when set
// and not empty, else <home>/.cache/the-unmapped.
[[nodiscard]] std::string default_shot_dir(const std::string& build_root, const std::string& home);
// --speed v (7): the interactive fly speed's index in FLY_SPEEDS; none when v
// is not one of them (the refusal).
inline constexpr const char* WALK_SPEED_REFUSAL = ": not one of 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000";

// --- 8. Lines ---------------------------------------------------------------------------------
// "walk: walking" or "walk: flying".
[[nodiscard]] std::string walk_mode_line(WalkMode mode);
// "walk: moved <d> m out of a <what>" or "walk: no free place within 20 m";
// empty when the place was free.
[[nodiscard]] std::string walk_free_line(const FreeResult& r);
// The HUD's first line with details off (8.2): "<walk|fly> <speed> m/s, cell <cx> <cy>, <time>".
[[nodiscard]] std::string walk_hud_line(WalkMode mode, double speed, int cx, int cy, const std::string& time);
// The status text of a bare view key (4): "view keys need Alt: Alt+<letter> <name>";
// empty for a letter that is not a view key.
[[nodiscard]] std::string alt_hint(char letter);
// The name of an Alt view key ("start", "trees", ...); null for other letters.
[[nodiscard]] const char* alt_key_name(char letter) noexcept;

}  // namespace unmapped::terrain
