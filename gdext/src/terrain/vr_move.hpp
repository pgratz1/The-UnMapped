#pragma once

// V3D-11 the VR viewer: the plain-C++ core (no Godot types), spec
// docs/specs/v3d-11-vr-viewer.md sections 5 and 6.
//
//   - stick shaping, the walking direction, walk, run and fly velocity, the
//     snap turn about the head, ground following and the start pose (5.3);
//   - the options of --vr and their refusals (6).
//
// TerrainPreview (terrain_preview_vr.cpp) reads the tracked poses and the
// controllers, calls vr_step once a frame and applies the origin it returns
// to its XROrigin3D. Every quantity is a viewer-side float or double;
// nothing reaches a world file.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace unmapped::terrain {

// --- 5.3 constants ---------------------------------------------------------------------
inline constexpr double VR_DEADZONE = 0.15;
inline constexpr double VR_WALK_MPS = 1.4;
inline constexpr double VR_RUN_MPS = 6.0;
inline constexpr double VR_FLY_MPS = 8.0;
inline constexpr double VR_FLY_FAST_MPS = 40.0;
inline constexpr double VR_FLY_UP_MPS = 4.0;
inline constexpr double VR_FLY_UP_FAST_MPS = 20.0;
inline constexpr double VR_FLY_MAX_ABOVE = 2000.0;
inline constexpr double VR_SNAP_DEG = 30.0;
inline constexpr double VR_SNAP_ON = 0.6;
inline constexpr double VR_SNAP_OFF = 0.3;
// Headset feedback 1: 0.15 -> 0.06 once the rig stands on the drawn
// surface (continuous); the lag on the forest start's slopes falls from
// 8 to 3 cm walking and from 34 to 13 cm running.
inline constexpr double VR_GROUND_TAU = 0.06;
inline constexpr double VR_GROUND_MAX_BELOW = 0.25;
inline constexpr double VR_DT_MAX = 0.05;
inline constexpr double VR_GRIP_HELD = 0.5;
inline constexpr double VR_DIRECTION_MIN = 0.2;  // 5.3 step 2: shorter than this, the up-axis rule
// 6.1 ranges.
inline constexpr double VR_LIFT_MAX = 2.0;
inline constexpr double VR_EYE_MIN = 1.0;
inline constexpr double VR_EYE_MAX = 2.2;
// The fallback's eye height above the ground on foot (the bench's eye, V3D-10 5).
inline constexpr double VR_FALLBACK_EYE = 1.7;

struct VrVec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// 5.3 step 1: the shaped stick (|s'| <= 1, direction kept).
struct VrStick {
    double x = 0.0;
    double y = 0.0;
};
[[nodiscard]] VrStick shape_stick(VrStick s) noexcept;

// A tracked pose's position and two axes, in the origin's space (as the
// XRCamera3D's and XRController3D's local transforms give them).
struct VrPose {
    VrVec3 position;
    VrVec3 forward{0.0, 0.0, -1.0};  // the -Z axis
    VrVec3 up{0.0, 1.0, 0.0};        // the +Y axis
};

// The origin: a position and a yaw about the vertical axis (radians,
// Godot's rotation.y: positive turns to the left seen from above).
struct VrOrigin {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double yaw = 0.0;
};
// A point or direction of the origin's space in the world.
[[nodiscard]] VrVec3 origin_point(const VrOrigin& o, const VrVec3& local) noexcept;
[[nodiscard]] VrVec3 origin_direction(const VrOrigin& o, const VrVec3& local) noexcept;

// 5.3 step 2: the level walking direction of a pose's world axes: -Z with y
// set to 0, or when that is shorter than 0.2, +Y (looking down) or -Y
// (looking up) with y set to 0; normalised. (0, 0, -1) when both vanish.
[[nodiscard]] VrVec3 walk_direction(const VrVec3& forward, const VrVec3& up) noexcept;
// r = f x up.
[[nodiscard]] VrVec3 walk_right(const VrVec3& f) noexcept;

// 5.3 step 4: turn the origin by angle (radians, about +Y) about the
// vertical axis through the world point h.
void turn_about(VrOrigin& o, const VrVec3& h, double angle) noexcept;

// 5.3 step 5: one step of ground following towards g.
[[nodiscard]] double follow_ground(double y, double g, double dt) noexcept;

enum class VrMoveMode { head, hand };

struct VrConfig {
    VrMoveMode move = VrMoveMode::head;
    double lift = 0.0;              // --vr-lift
    std::optional<double> eye;      // --vr-eye (lift is then ignored)
    double bound = 1.0e9;           // the largest |X| and |Z| of the origin
};

// One frame's input. Sticks raw (-1 to 1, y forward), grip 0 to 1.
struct VrInput {
    VrStick left;
    VrStick right;
    double grip = 0.0;        // left grip
    bool a = false;           // right A (ax_button) held
    bool b = false;           // right B (by_button) held
    bool x_left = false;      // V3D-14 10.3: left X (ax_button) held
    double trigger_left = 0.0;  // V3D-14 10.3 (r17): the left trigger, 0 to 1
    double trigger_right = 0.0;  // V3D-16 r13: the right trigger, 0 to 1 (the --vr-lean toggle)
    bool focused = false;     // movement is ignored otherwise (5.2)
    VrPose head;
    VrPose hand;              // the left controller (--vr-move hand)
};

// How a run starts (6.1, 5.3 step 7).
struct VrStart {
    double x = 0.0;           // the start cell's centre
    double z = 0.0;
    double heading_deg = 0.0; // 0 north (-Z), 90 east (+X)
    enum class Kind { foot, above, alt } kind = Kind::foot;
    double value = 0.0;       // above: m above the ground; alt: the altitude
};

struct VrState {
    VrOrigin origin;
    bool fly = false;
    bool snap_armed = true;
    bool a_was = false;
    bool b_was = false;
    bool x_was = false;       // V3D-14 10.3
    bool trigger_armed = true;  // V3D-14 10.3 (r17): the left trigger's hysteresis
    bool lean_armed = true;     // V3D-16 r13: the right trigger's
};

// What a step did (for the caller's lines and the tests).
struct VrEvents {
    int turns = 0;            // +1 left, -1 right
    bool fly_entered = false;
    bool fly_left = false;
    bool back_to_start = false;
    bool time_step = false;   // V3D-14 10.3: the left X's press edge (next time preset)
    bool weather_step = false;  // V3D-14 10.3 (r17): the left trigger above 0.8 while armed (next weather)
    bool lean_step = false;     // V3D-16 r13: the right trigger likewise (--vr-lean on or off)
};

using VrGround = std::function<double(double, double)>;

// The origin height on foot at the head's world point h (the head's local
// height head_y): ground + lift, or with --vr-eye ground + eye - head_y.
[[nodiscard]] double foot_height(const VrConfig& cfg, double ground, double head_y) noexcept;

// 5.3 step 7: the origin put so the head is over the start's centre, yawed
// to the heading, at once at its height (foot: foot_height; above: ground +
// value; alt: max(value, ground)) and in fly mode for above and alt.
[[nodiscard]] VrState vr_start_state(const VrStart& start, const VrPose& head, const VrGround& ground, const VrConfig& cfg);
// V3D-16 r12: a tour jump. As vr_start_state, but the origin is turned so
// that the head's own level facing (walk_direction of its axes in the
// origin's space, so the player may stand turned any way in the room) ends
// up on the start's heading; the head's pitch and roll stay the player's.
// tour_origin_yaw is that yaw (radians, in (-pi, pi]).
[[nodiscard]] double tour_origin_yaw(double heading_deg, const VrVec3& head_forward, const VrVec3& head_up) noexcept;
[[nodiscard]] VrState tour_start_state(const VrStart& start, const VrPose& head, const VrGround& ground, const VrConfig& cfg);

// One frame (5.3): buttons on their press edge, snap turn, walking or
// flying, ground following. dt is clamped to at most 0.05 s.
VrEvents vr_step(VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg, const VrStart& start);

// --- 6. Options ------------------------------------------------------------------------------

// The --vr options as parsed, and the arguments left for the flat parser.
struct VrOptions {
    bool vr = false;
    VrConfig config;
    int test_frames = 0;                 // --vr-test-frames <n> (the check's quit; not in the spec)
    bool quality_flat = false;           // an explicit --quality flat
    std::vector<std::string> args;       // for the flat parser: refused options and the --vr ones removed,
                                         // --quality vr and --hud off added as implied
    std::vector<std::string> lines;      // to print, in order, each after "TerrainPreview: "
    std::string shot_dir;                // --vr-shot-dir <dir> (headset feedback 4, Q; vr_view.sh passes it)
};
// Without --vr and --vr-* options the arguments come back unchanged.
[[nodiscard]] VrOptions parse_vr_options(const std::vector<std::string>& args);
// 6.2's refused options, in the spec's order.
inline constexpr const char* VR_REFUSED[] = {"--stereo-proxy", "--perf", "--perf-frames", "--screenshot", "--shot-sequence", "--bench",
                                            "--check", "--gpu-view", "--picture-diff", "--pitch", "--hud on"};

// --- Headset feedback 4 (Q): the screenshot button --------------------------------------
//
// The left controller's Y (by_button) saves a picture of the view. A shot is
// taken on the press edge, at most one a second (an edge sooner is dropped).
inline constexpr double VR_SHOT_MIN_SECONDS = 1.0;
inline constexpr int VR_SHOT_WIDTH = 1280;
struct VrShotGate {
    bool was = false;
    double last_s = -1.0e9;
};
[[nodiscard]] bool vr_shot_press(VrShotGate& gate, bool held, double now_s) noexcept;
// "<yyyymmdd-hhmmss>-<nn>.png" (nn: the run's shot number, two digits or more).
[[nodiscard]] std::string vr_shot_file_name(int year, int month, int day, int hour, int minute, int second, int nn);
// The picture's height for VR_SHOT_WIDTH at an eye's aspect (eye_w x eye_h;
// 720 when either is 0), even.
[[nodiscard]] int vr_shot_height(int eye_w, int eye_h) noexcept;
// The flat camera's angles of a world direction: heading 0 north (-Z), 90
// east (+X), in [0, 360); pitch positive up, -90 to 90.
[[nodiscard]] double vr_heading_deg(const VrVec3& forward) noexcept;
[[nodiscard]] double vr_pitch_deg(const VrVec3& forward) noexcept;
struct VrShotPlace {
    VrVec3 head;          // world metres
    VrVec3 forward;       // the head's -Z in the world
    int cell_x = 0;
    int cell_y = 0;
    double above = 0.0;   // the head above the drawn ground, m
};
// "vr: shot <file>: head <x> <y> <z> m, cell <cx> <cy>, heading <h>, pitch <p>;
//  return with --at <cx> <cy> --heading <h> --above <a> (flat: also --pitch <p>)"
[[nodiscard]] std::string vr_shot_line(const std::string& file, const VrShotPlace& place);
// V3D-15 8.3: the flat F2 picture's line, with no prefix:
// "shot <file>: eye <x> <y> <z> m, cell <cx> <cy>, heading <h>, pitch <p>;
//  return with --at <cx> <cy> --heading <h> --above <a> --pitch <p>".
enum class ShotLine { vr, flat };
[[nodiscard]] std::string vr_shot_line(const std::string& file, const VrShotPlace& place, ShotLine form);

// --- The tour (--tour <file>): places stepped through with the right B ----------------------
//
// One place per line, `<label>: --at <cx> <cy> [--heading <deg>] [--above <m>]`
// (the start options' forms; without --above on foot at the ground). Blank
// lines and lines whose first non-blank character is '#' are ignored. The
// label is the text before the first ':' that is followed (after blanks) by
// "--". At most VR_TOUR_MAX places.
inline constexpr int VR_TOUR_MAX = 64;
inline constexpr double VR_TOUR_HOLD_SECONDS = 1.0;   // B held this long: back one place
// r19 (V3D-15 15.5; Paul's headset run of 2026-12-18: the long labels went
// before he could read them): the tour text's time in view, VR's panel and
// the flat view's text alike: TOUR_TEXT_MIN_SECONDS, plus
// TOUR_TEXT_PER_WORD_SECONDS for each word of the shown text ("n/N label")
// past TOUR_TEXT_FREE_WORDS, at most TOUR_TEXT_MAX_SECONDS; shown again at
// every arrival at a stop (the same stop too).
inline constexpr double TOUR_TEXT_MIN_SECONDS = 8.0;
inline constexpr double TOUR_TEXT_PER_WORD_SECONDS = 0.4;
inline constexpr int TOUR_TEXT_FREE_WORDS = 12;
inline constexpr double TOUR_TEXT_MAX_SECONDS = 30.0;
[[nodiscard]] int text_word_count(std::string_view text) noexcept;
[[nodiscard]] double tour_text_seconds(std::string_view text) noexcept;
struct TourPlace {
    std::string label;
    int cx = 0;
    int cy = 0;
    std::optional<double> heading;  // degrees, 0 north, 90 east; none: 0
    std::optional<double> above;    // m above the ground (fly mode); none: on foot
    int line = 0;                   // in the file, from 1
};
struct TourParse {
    std::vector<TourPlace> places;
    std::string error;  // "line <n>: <why>", or "no places"; empty when parsed
};
[[nodiscard]] TourParse parse_tour(const std::string& text);

// The B button with a tour: a press shorter than VR_TOUR_HOLD_SECONDS moves
// on at its release; a press held that long moves back once, at that moment
// (the release then does nothing).
enum class TourStep { none, next, previous };
struct TourGate {
    bool was = false;
    double down_s = 0.0;
    bool back_done = false;
};
[[nodiscard]] TourStep tour_button(TourGate& gate, bool held, double now_s) noexcept;
// The index after a step, wrapping; current -1 (no place yet) gives 0 for
// next and count - 1 for previous.
[[nodiscard]] int tour_index(int current, int count, TourStep step) noexcept;
// The start a place gives (x, z: the cell's centre in metres).
[[nodiscard]] VrStart tour_start(const TourPlace& place, double x, double z) noexcept;
// "tour <i>/<n> <label>: cell <cx> <cy>, heading <h>" (i from 1; the head's
// cell and whole-degree heading as found after the move).
[[nodiscard]] std::string tour_line(int index, int count, const std::string& label, int cell_x, int cell_y, double heading_deg);

// V3D-15 r10 (16.10): the position readout, one line low in the view, fixed
// to the head (VR; the flat view adds it to its HUD), updated every
// READOUT_PERIOD_S; off at the start, --readout on|off, the left thumbstick's
// click toggles it in VR. "cell 520 501, 2.4 m above the ground, heading
// 136, snowstorm" (the heading 0 to 359, rounded; the height to 0.1 m).
inline constexpr double READOUT_PERIOD_S = 0.25;
[[nodiscard]] std::string readout_text(int cell_x, int cell_y, double above_m, double heading_deg, const std::string& weather);
// The panel's text, "<i>/<n> <label>".
[[nodiscard]] std::string tour_panel_text(int index, int count, const std::string& label);

}  // namespace unmapped::terrain
