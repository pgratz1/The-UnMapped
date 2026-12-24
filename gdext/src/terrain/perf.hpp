#pragma once

// V3D-10 performance for VR: the plain-C++ core (no Godot types), spec
// docs/specs/v3d-10-performance.md sections 5, 6, 8 and 9.2.
//
//   - the five camera paths of 5 as poses by frame index (never by wall
//     time), with the sea and rock moves;
//   - nearest-rank percentiles, the result line and the summary line of 6.3
//     with the verdict of the targets of 10;
//   - the quality table of 8.2 (levels flat and vr), the overrides and the
//     option parsers and refusals of 6.1, 7.1 and 8.1;
//   - the picture metric of 9.2.

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

// --- 5. Camera paths -------------------------------------------------------------------

// V3D-12 6.4 adds shore, river and stream (after the five of V3D-10; "all"
// is unchanged, "water" runs the three).
enum class PerfPath : int { walk = 0, rough = 1, mountain = 2, far = 3, fly = 4, shore = 5, river = 6, stream = 7 };
inline constexpr int PERF_PATH_COUNT = 8;
inline constexpr std::array<const char*, PERF_PATH_COUNT> PERF_PATH_NAMES = {"walk", "rough", "mountain", "far", "fly", "shore", "river", "stream"};
inline constexpr int PERF_WATER_FRAMES = 1800;
inline constexpr int PERF_STEPS_PER_S = 90;     // the nominal step 1/90 s
inline constexpr int PERF_WARMUP_FRAMES = 120;  // at the start pose, after the settle
inline constexpr double PERF_SETTLE_MAX_S = 30.0;
inline constexpr float PERF_EYE_M = 1.7f;
inline constexpr float PERF_WALK_M_PER_S = 2.0f;
inline constexpr int PERF_WALK_FRAMES = 3600;
inline constexpr int PERF_MOUNTAIN_FRAMES = 1800;
inline constexpr int PERF_FAR_FRAMES = 2700;
inline constexpr float PERF_MOUNTAIN_ABOVE = 20.0f;
inline constexpr float PERF_FAR_ALTITUDE = 2500.0f;
inline constexpr float PERF_FLY_ABOVE = 60.0f;   // above the ground, never below the sea + 60
inline constexpr int PERF_FLY_SLOW_FRAMES = 5400;  // 60 s at 200 m/s
inline constexpr int PERF_FLY_FAST_MAX = 2700;     // then at most 30 s at 800 m/s
// The cells of 5 on a 1024 map (scaled by N / 1024).
inline constexpr std::array<int, 2> PERF_ROUGH_CELL = {664, 440};
inline constexpr float PERF_ROUGH_HEADING = 300.0f;
inline constexpr std::array<int, 2> PERF_MOUNTAIN_CELL = {568, 392};
inline constexpr std::array<int, 2> PERF_FAR_CELL = {512, 700};

// "all", "water" or a comma list of walk, rough, mountain, far, fly, shore,
// river, stream; the paths in the
// order of 5 (6.1: "it runs the paths in that order"); nullopt for anything
// else (an empty item, an unknown or repeated name).
[[nodiscard]] std::optional<std::vector<PerfPath>> parse_perf_paths(const std::string& text);
inline constexpr const char* PERF_PATHS_REFUSAL = ": all, water, or a comma list of walk, rough, mountain, far, fly, shore, river, stream";

// What the paths read of the world.
struct PerfWorld {
    const Layout* layout = nullptr;
    // The forest path's start (V3D-03 12.1, lead's ruling) and its column x*.
    int forest_x = 0;
    int forest_y = 0;
    bool forest_north = true;
    bool forest_found = false;
    int forest_column = 0;
    // V3D-04's highest land cell (peak_view), when found.
    int peak_x = 0;
    int peak_y = 0;
    bool peak_found = false;
    std::function<float(float, float)> ground;  // ground_top at (X, Z)
    // 5's moves: a cell that may stand (land, not sea, lake or rock). Empty:
    // every cell may.
    std::function<bool(int, int)> usable;
    // V3D-12 6.4: the --at-water places beach, river and stream (x, z, heading),
    // when the world has them; a path without its place starts at the map centre.
    std::array<std::optional<std::array<float, 3>>, 3> water;
};

// A cell of a 1024 map on a map of n cells (x n / 1024).
[[nodiscard]] std::array<int, 2> scaled_cell(std::array<int, 2> cell1024, int n) noexcept;
// 5: the nearest usable cell to (x, y) by squared distance, ties the smaller
// row, then the smaller column; (x, y) itself when it is usable or when no
// cell is.
[[nodiscard]] std::array<int, 2> nearest_usable(int n, const std::function<bool(int, int)>& usable, int x, int y);

struct PerfPlan {
    PerfPath path = PerfPath::walk;
    int frames = 0;
    int cell_x = 0;        // the start cell used
    int cell_y = 0;
    int asked_x = 0;       // before the move of 5
    int asked_y = 0;
    float x0 = 0.0f;       // start X, Z
    float z0 = 0.0f;
    float y0 = 0.0f;       // mountain: the standing height; far: the altitude
    float heading0 = 0.0f;
    float length_m = 0.0f; // fly: from the south edge to the north edge
    [[nodiscard]] bool moved() const noexcept { return cell_x != asked_x || cell_y != asked_y; }
};

struct PerfPose {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float heading_deg = 0.0f;
    float pitch_deg = 0.0f;
};

// P-fly's frames for a flight of length L m: 200 m/s for at most 60 s,
// then 800 m/s to L or for at most 30 s (5,892 at 1024, 7,735 at 2048).
[[nodiscard]] int fly_frames(float length_m) noexcept;
// P-fly's distance flown at frame k.
[[nodiscard]] double fly_distance(int k) noexcept;
[[nodiscard]] PerfPlan plan_path(PerfPath path, const PerfWorld& world);
// The pose at frame k (0 to frames - 1) of 5's table.
[[nodiscard]] PerfPose path_pose(const PerfPlan& plan, int k, const PerfWorld& world);

// --- 6. Measurement and the result line --------------------------------------------------

struct PerfSample {
    std::uint64_t frame_us = 0;
    std::uint64_t gpu_us = 0;
    std::uint64_t render_cpu_us = 0;
    std::uint64_t main_us = 0;
    std::uint64_t calls = 0;
    std::uint64_t triangles = 0;
    std::uint64_t objects = 0;
};

// 6.3: nearest rank on the sorted values, p(q) = v[ceil(q n / 100) - 1];
// 0 for no values.
[[nodiscard]] std::uint64_t percentile(std::vector<std::uint64_t> values, int q);
// Microseconds as milliseconds with one decimal, truncated ("9.0").
[[nodiscard]] std::string ms_truncated(std::uint64_t usec);

struct PerfView {
    int width = 0;            // the window
    int height = 0;
    int eye_width = 0;        // 0: no stereo proxy
    int eye_height = 0;
    bool route_b = false;     // 7.3's fallback ("stereo-b")
};
[[nodiscard]] std::string perf_view_text(const PerfView& view);

struct PerfResult {
    PerfPath path = PerfPath::walk;
    int map = 0;
    std::string quality;
    PerfView view;
    bool virtual_display = false;
    std::string adapter;
    std::string driver;
    int refresh_hz = 0;
    std::vector<PerfSample> samples;
    std::uint64_t memory_static_bytes = 0;
    std::uint64_t cells_late = 0;
    std::uint64_t attach_max_us = 0;
    int cell_x = 0;
    int cell_y = 0;
    bool moved = false;
    int asked_x = 0;
    int asked_y = 0;
};

struct PerfFigures {
    std::uint64_t frame_median = 0, frame_p95 = 0, frame_p99 = 0, frame_max = 0;
    std::uint64_t frame_max_after_first = 0;  // V3: after frame 0
    std::uint64_t over_11_1 = 0, over_13_9 = 0, over_22_2 = 0;
    std::uint64_t over_22_2_after_first = 0;
    // Q-V3D-10-8 (Paul, 2026-11-30): of those over 22.2, the excused ones
    // (excused_frame), counted separately.
    std::uint64_t excused = 0;
    std::uint64_t excused_after_first = 0;
    std::uint64_t gpu_median = 0, gpu_p95 = 0;
    std::uint64_t render_median = 0, render_p95 = 0;
    std::uint64_t main_median = 0, main_p95 = 0;
    std::uint64_t calls_max = 0, triangles_max = 0, objects_max = 0;
};
[[nodiscard]] PerfFigures perf_figures(std::span<const PerfSample> samples);
// Q-V3D-10-8: a frame over 22.2 ms is excused when its own measured times
// are each under 11.1 ms: main + render cpu, and gpu.
[[nodiscard]] constexpr bool excused_frame(std::uint64_t frame_us, std::uint64_t main_us, std::uint64_t render_cpu_us,
                                           std::uint64_t gpu_us) noexcept {
    return frame_us > 22200 && main_us + render_cpu_us < 11100 && gpu_us < 11100;
}

// 6.3's line (without a trailing newline). As built it ends with
// "; cell (<x>, <y>)" and, after a move of 5, " moved from (<x>, <y>)".
[[nodiscard]] std::string perf_line(const PerfResult& result);
// The targets of 10 that the results miss, in id order: at vr V1 to V4, at
// flat V6; a path not run is not judged.
[[nodiscard]] std::vector<std::string> perf_verdict(const std::string& quality, std::span<const PerfResult> results);
[[nodiscard]] std::string perf_summary_line(const std::string& quality, const PerfView& view, std::span<const PerfResult> results);
inline constexpr const char* PERF_PREFIX = "UNMAPPED-PERF v1: ";

// --- V3D-11 10. The VR run's summary line ---------------------------------------------

// One frame of a --vr run: the interval between successive frame_post_draw
// signals and the frame's own measures (V3D-10 6.2); whether the near tier
// and cover had settled after the open (and stayed counted since) and
// whether the session was focussed.
struct VrFrame {
    std::uint64_t interval_us = 0;
    std::uint64_t main_us = 0;
    std::uint64_t render_cpu_us = 0;
    std::uint64_t gpu_us = 0;
    bool settled = false;
    bool focused = false;
};
struct VrSummary {
    int map = 0;
    std::string quality;
    int eye_width = 0;
    int eye_height = 0;
    int refresh_hz = 0;
    std::string adapter;
    std::string runtime;
    std::vector<VrFrame> frames;
    int shots = 0;  // headset feedback 4 (Q): pictures saved with the Y button
};
// own = max(main + render cpu, gpu).
[[nodiscard]] constexpr std::uint64_t vr_own_us(const VrFrame& f) noexcept {
    return f.main_us + f.render_cpu_us > f.gpu_us ? f.main_us + f.render_cpu_us : f.gpu_us;
}
// 10's line (counted frames: settled and focussed), without a newline.
[[nodiscard]] std::string vr_summary_line(const VrSummary& summary);
inline constexpr const char* VR_PREFIX = "UNMAPPED-VR v1: ";

// --- 8. Quality levels -----------------------------------------------------------------

enum class Quality { flat, vr };
// --veg-shadows: on (V3D-09: LOD 0 casts, then each tree's class card),
// cards (as built: the cards past LOD 0 dropped, LOD 0 still casts; 8.2's
// vr row), off (nothing casts).
enum class VegShadows { on, cards, off };
// V3D-16 part 9: a model's lod1_shade is in force (1) only with `cards`,
// where LOD 0 casts on itself and LOD 1 has no shadow at all; with `on` LOD 1
// stands in its class card's shadow, with `off` LOD 0 is not shaded either.
[[nodiscard]] constexpr float lod1_shade_share(VegShadows v) noexcept { return v == VegShadows::cards ? 1.0f : 0.0f; }
enum class AlphaEdge { scissor, a2c };

struct QualitySettings {
    int shadow_distance = 1500;
    int shadow_splits = 4;
    // V3D-14 6.13: the first split's end (per mille of the distance) and the
    // directional shadow atlas (texels a side; Godot's default 4096).
    int shadow_split1 = 100;
    int shadow_atlas = 4096;
    VegShadows veg_shadows = VegShadows::on;
    bool ssao = true;
    int cover_radius = 128;
    int cover_density = 1000;
    int veg_radius = 2048;
    std::uint64_t instance_cap = 2000000;
    int far_end = 6000;
    int lod_scale = 1000;
    // Headset feedback 3 (M): the scale of the switch from model (LOD 1) to
    // impostor card alone (per mille of the nominal 150 m for trees, 80 m
    // for shrubs); lod_scale scales the other model switches.
    int impostor_scale = 1000;
    bool fog = true;
    int render_scale = 1000;
    AlphaEdge alpha_edge = AlphaEdge::scissor;
    // V3D-12 6.2: the water's normal fade end (m) and roughness floor (soft 0.10).
    int water_fade = 1500;
    bool water_glint_soft = false;
    friend bool operator==(const QualitySettings&, const QualitySettings&) = default;
};

// The columns of 8.2 (vr: the interim starting values Paul accepted).
[[nodiscard]] QualitySettings quality_settings(Quality level) noexcept;
[[nodiscard]] const char* quality_name(Quality level) noexcept;

// An explicit option wins over the level (8.2).
struct QualityOverrides {
    std::optional<int> shadow_distance;
    std::optional<int> shadow_splits;
    std::optional<VegShadows> veg_shadows;
    std::optional<bool> ssao;
    std::optional<int> cover_radius;
    std::optional<int> cover_density;
    std::optional<int> veg_radius;
    std::optional<std::uint64_t> instance_cap;
    std::optional<int> far_end;
    std::optional<int> lod_scale;
    std::optional<int> impostor_scale;
    std::optional<bool> fog;
    std::optional<int> render_scale;
    std::optional<AlphaEdge> alpha_edge;
    std::optional<int> water_fade;
    std::optional<bool> water_glint_soft;
    // V3D-16 r13 (--vr-lean): with a shadow distance other than the level's,
    // the first split keeps the level's metres (its per mille is rescaled),
    // so the shadows near the viewer keep their texel. Without it the split
    // scales with the distance, as before.
    bool keep_split1_m = false;
};
// The first split (per mille of `distance`) that ends where `level_pm` of
// `level_distance` does, rounded to nearest and kept in 1 to 900.
[[nodiscard]] int shadow_split1_keep(int level_pm, int level_distance, int distance) noexcept;
struct ResolvedQuality {
    QualitySettings settings;
    std::vector<std::string> overrides;  // option names (without --) whose value differs from the level's, in 8.2's order
};
[[nodiscard]] ResolvedQuality resolve_quality(Quality level, const QualityOverrides& given);
// "quality: <level>[; overrides <items>]" (8.2); pending: the far budget or
// far end of the level differs from what is drawn until the next open.
[[nodiscard]] std::string quality_status(Quality level, const std::vector<std::string>& overrides, bool pending);
// The items of 8.2 that need a reopen (far budget and far end) differ.
[[nodiscard]] bool quality_needs_reopen(const QualitySettings& drawn, const QualitySettings& wanted) noexcept;

// Parsers; nullopt is a refusal with the text "--<option> <v>" + the
// constant after it.
[[nodiscard]] std::optional<Quality> parse_quality(const std::string& text);
inline constexpr const char* QUALITY_REFUSAL = ": flat or vr";
[[nodiscard]] bool parse_look_v3d09(const std::string& text);
inline constexpr const char* LOOK_V3D09_REFUSAL = ": all or reeds";
inline constexpr const char* LOOK_V3D09_VR_REFUSAL = "--look-v3d09 all cannot be combined with --quality vr";
[[nodiscard]] std::optional<std::array<int, 2>> parse_stereo_size(const std::string& text);
inline constexpr const char* STEREO_SIZE_REFUSAL = ": <w>x<h>, each 512 to 4096";
inline constexpr int STEREO_DEFAULT_WIDTH = 2368;   // the Quest 3 eye SteamVR asks for (headset run 2026-12-01; was 2064 x 2208)
inline constexpr int STEREO_DEFAULT_HEIGHT = 2536;
[[nodiscard]] std::optional<int> parse_int_range(const std::string& text, int lo, int hi);
inline constexpr const char* SHADOW_DISTANCE_REFUSAL = ": a whole number from 200 to 3000";
[[nodiscard]] std::optional<int> parse_shadow_splits(const std::string& text);
inline constexpr const char* SHADOW_SPLITS_REFUSAL = ": 1, 2 or 4";
[[nodiscard]] std::optional<VegShadows> parse_veg_shadows(const std::string& text);
inline constexpr const char* VEG_SHADOWS_REFUSAL = ": on, cards or off";
[[nodiscard]] std::optional<bool> parse_on_off(const std::string& text);
inline constexpr const char* ON_OFF_REFUSAL = ": on or off";
inline constexpr const char* FAR_END_REFUSAL = ": a whole number from 1000 to 6000";
inline constexpr const char* LOD_SCALE_REFUSAL = ": a whole number from 100 to 2000";
inline constexpr const char* IMPOSTOR_SCALE_REFUSAL = ": a whole number from 100 to 2000";
inline constexpr const char* RENDER_SCALE_REFUSAL = ": a whole number from 500 to 1000";
// a2c is refused in this part (it needs MSAA and the foliage shaders' edge:
// step 2's ablation builds it).
[[nodiscard]] std::optional<AlphaEdge> parse_alpha_edge(const std::string& text);
inline constexpr const char* ALPHA_EDGE_REFUSAL = ": scissor (a2c is not built yet: V3D-10 step 2)";
// 6.1: the options --perf refuses, in the order the text lists them; the
// first one given (by this list's order) is named.
inline constexpr std::array<const char*, 14> PERF_CONFLICTS = {
    "--screenshot", "--gpu-view", "--bench", "--check", "--at", "--at-forest", "--at-peak",
    "--at-marker", "--at-wood", "--at-corruption", "--alt", "--above", "--heading", "--pitch"};
// "" when none of the given options conflicts, else
// "--perf cannot be combined with <option>".
[[nodiscard]] std::string perf_conflict_refusal(std::span<const std::string> given);

// --- 9.2 Picture metric ----------------------------------------------------------------

struct PictureDiff {
    bool same_size = false;
    double mean_abs = 0.0;            // over every channel and pixel, of 255
    std::uint64_t over16 = 0;         // pixels with a channel differing by more than 16
    double over16_share = 0.0;        // of the pixels
    bool pass = false;                // mean <= 1.0 and share <= 0.5 %
};
inline constexpr double PICTURE_MEAN_MAX = 1.0;
inline constexpr double PICTURE_OVER16_MAX = 0.005;
// Two 8-bit RGB images (3 bytes a pixel, row-major) of w x h.
[[nodiscard]] PictureDiff picture_diff(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b, int w, int h);

// --- The bench's watchdog (as built, after a real-display run hung) ------------
//
// A helper thread of the --perf run. Once armed (the first measured frame),
// if no frame completes (beat) for the timeout, it calls on_hang with the
// line `UNMAPPED-PERF v1: hang path <name> phase <what> frame <n>`. The
// default on_hang prints the line to stdout, flushes it and ends the process
// with std::_Exit(PERF_HANG_EXIT), so perf_bench.sh records the run as failed
// and goes on; nothing of the engine runs after it. Everything the main
// thread sets is an atomic; the thread holds no engine object.
inline constexpr int PERF_HANG_TIMEOUT_MS = 60000;
inline constexpr int PERF_HANG_EXIT = 3;
[[nodiscard]] std::string perf_hang_line(const char* path, const char* phase, const char* stage, int frame);

class PerfWatchdog {
public:
    using OnHang = std::function<void(const std::string& line)>;
    // An empty on_hang is the default (print, flush, _Exit).
    explicit PerfWatchdog(int timeout_ms = PERF_HANG_TIMEOUT_MS, OnHang on_hang = {});
    ~PerfWatchdog();  // stops and joins
    PerfWatchdog(const PerfWatchdog&) = delete;
    PerfWatchdog& operator=(const PerfWatchdog&) = delete;

    // Main thread. Each pointer must point at a string literal (or another
    // string that lives as long as the watchdog).
    void state(const char* path, const char* phase, int frame) noexcept;
    void stage(const char* what) noexcept;  // "process", "draw", "between frames"
    void arm() noexcept;                    // also a beat
    void beat() noexcept;                   // a frame completed
    // Any thread: a new allowance, in force from the next check (headset
    // feedback 4: the VR watchdog's longer first-frame allowance).
    void set_timeout_ms(int timeout_ms) noexcept { timeout_ms_.store(timeout_ms); }
    [[nodiscard]] int timeout_ms() const noexcept { return timeout_ms_.load(); }
    [[nodiscard]] bool fired() const noexcept { return fired_.load(); }

private:
    void loop();
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::atomic<const char*> path_{"?"};
    std::atomic<const char*> phase_{"?"};
    std::atomic<const char*> stage_{"?"};
    std::atomic<int> frame_{0};
    std::atomic<bool> armed_{false};
    std::atomic<std::int64_t> last_ms_{0};
    std::atomic<bool> fired_{false};
    std::atomic<int> timeout_ms_{PERF_HANG_TIMEOUT_MS};
};

// --- The VR watchdog (headset feedback 2) --------------------------------------
//
// SteamVR's compositor crashed in a session and the main thread stayed
// blocked in the runtime's frame wait for ever. In --vr mode a PerfWatchdog
// with VR_HANG_TIMEOUT_MS is armed at the first drawn frame of the session
// and fed by every drawn frame; when it fires, the report below goes to
// stdout and the process ends with VR_HANG_EXIT. The frames live in a
// VrFrameLog, which the watchdog thread may copy when the main thread does
// not hold it within half a second (a short form otherwise).
inline constexpr int VR_HANG_TIMEOUT_MS = 10000;
// Headset feedback 4 (S): until the session's first frame is rendered the
// allowance is 60 s (a heavy scene's first frame on a laptop in a low power
// state took longer than 10 s); 10 s from then on.
inline constexpr int VR_FIRST_FRAME_TIMEOUT_MS = 60000;
[[nodiscard]] constexpr int vr_watchdog_timeout_ms(bool first_frame_rendered) noexcept {
    return first_frame_rendered ? VR_HANG_TIMEOUT_MS : VR_FIRST_FRAME_TIMEOUT_MS;
}
inline constexpr int VR_HANG_EXIT = 4;
inline constexpr int VR_LOST_EXIT = 5;  // the runtime reported the session lost

class VrFrameLog {
public:
    void add(const VrFrame& f);                 // main thread
    [[nodiscard]] std::vector<VrFrame> take();  // main thread: the frames, the log emptied
    // Any thread: a copy, or nullopt when the log stays held for `wait_ms`.
    [[nodiscard]] std::optional<std::vector<VrFrame>> try_copy(int wait_ms) const;
    [[nodiscard]] std::size_t size() const noexcept { return count_.load(); }

private:
    mutable std::timed_mutex m_;
    std::vector<VrFrame> frames_;
    std::atomic<std::size_t> count_{0};
};

// "TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for 10 s); quitting"
[[nodiscard]] std::string vr_hang_line(int timeout_ms);
// Before the first rendered frame (S):
// "TerrainPreview: vr: no first frame was rendered in 60 s; quitting"
[[nodiscard]] std::string vr_first_frame_line(int timeout_ms);
// The watchdog's lines (each ending in a newline): the hang line, then the
// summary line when given (non-empty), else the short form
// "UNMAPPED-VR v1: watchdog: <frames> frames recorded, no summary".
// With first_frame_rendered false the first line is vr_first_frame_line.
[[nodiscard]] std::string vr_hang_report(int timeout_ms, const std::string& summary_line, std::size_t frames,
                                         bool first_frame_rendered = true);
// The line of an orderly end the runtime reports: "session loss pending",
// "instance exiting" or "session stopping".
[[nodiscard]] std::string vr_end_line(const char* what);

// --- V3D-14 4.4 lever 3: node making after a jump -------------------------------------

// A tour step (or any move of the head farther than JUMP_CUT_M in one frame)
// leaves the near tier, the cover and the stones a backlog of nodes to make.
// Once the tiers have settled the backlog drained an eighth a frame up to
// max (384): the main thread and the renderer then took about 6 ms between
// them a frame for half a second. For JUMP_CAP_FRAMES after a jump the
// frame makes at most per_frame (128), as walking does; elsewhere unchanged.
inline constexpr double JUMP_CUT_M = 100.0;
inline constexpr int JUMP_CAP_FRAMES = 270;  // 3 s at 90 Hz
// The nodes to make this frame from a backlog: unlimited before the tiers
// first settle (the open), else an eighth of the backlog, at least per_frame,
// at most max, or at most per_frame within the frames after a jump.
[[nodiscard]] std::size_t node_ops_make(bool streaming, bool after_jump, std::size_t backlog, std::size_t per_frame, std::size_t max) noexcept;
// The frames left of the cap after this frame: JUMP_CAP_FRAMES when the head
// moved farther than JUMP_CUT_M since the last frame (and the cap is on),
// else one fewer, never below 0.
[[nodiscard]] int jump_cap_frames(int left, double moved_m, bool on) noexcept;

}  // namespace unmapped::terrain
