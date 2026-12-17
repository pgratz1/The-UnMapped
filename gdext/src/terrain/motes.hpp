#pragma once

// Spec V3D-14 6.14 (r9): fairy motes, world-anchored particles near the
// head in the fairy stand-in's places: fireflies at night (fewer at dusk and
// twilight) and pale sparkles by day. Plain C++ (no Godot types), so the unit
// tests (gdext-terrain-tests, U350 to U355) link it without Godot. The scene
// side is terrain_preview_motes.cpp.
//
// The anchoring (cells of the 16 m world grid round the head, keyed draws
// per cell and id) is written for reuse by part 4's rain and snow (8.4):
// anchor_cells, anchor_key and anchor_offset_mm know nothing of motes.
// Nothing reaches a world file.

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "terrain/moods.hpp"

namespace unmapped::terrain {

// --- World anchoring (reusable: part 4's precipitation) ------------------------------------

inline constexpr std::int64_t ANCHOR_CELL_MM = 16000;  // the world grid (V3D-12 3.1)
struct AnchorCell {
    int x = 0, y = 0;
    friend bool operator==(const AnchorCell&, const AnchorCell&) = default;
};
// The cell whose centre is nearest the head (mm in the viewer's frame,
// centres at 16000 (i - n/2)), clamped to the map.
[[nodiscard]] AnchorCell anchor_head_cell(std::int64_t x_mm, std::int64_t z_mm, int n) noexcept;
// The cells within `reach` of c in x and y, inside the map, row-major.
[[nodiscard]] std::vector<AnchorCell> anchor_cells(AnchorCell c, int reach, int n);
// The keyed draw of item `id` of a cell for one kind (mix64 of V3D-02):
// mix64(mix64(kind_key ^ (uint32(x) << 32 | uint32(y))) ^ id).
[[nodiscard]] std::uint64_t anchor_key(std::uint64_t kind_key, AnchorCell c, std::uint32_t id) noexcept;
// The item's place in its cell: (x, z) in [0, 16000) mm from the cell's
// north-west corner, bits 0 to 15 and 16 to 31 of the key.
[[nodiscard]] std::array<std::int64_t, 2> anchor_offset_mm(std::uint64_t key) noexcept;
// The cell's north-west corner (mm): 16000 (i - n/2) - 8000.
[[nodiscard]] std::int64_t anchor_corner_mm(int i, int n) noexcept;

// --- The stage clock (R4: unmapped_wind_time) -----------------------------------------------

enum class ClockRun { interactive, frames, frozen };
// R4: --wind-time fixes it in every run; else interactive runs the seconds
// since open, --perf and --replay frame / 90, screenshots and checks 0.
[[nodiscard]] double stage_clock(ClockRun run, std::optional<double> fixed, double since_open_s, std::uint64_t frame) noexcept;
[[nodiscard]] std::optional<double> parse_wind_time(std::string_view text);
inline constexpr const char* WIND_TIME_REFUSAL = ": 0 to 3600";

// --- Motes ---------------------------------------------------------------------------------------

enum class MoteKind : int { firefly = 0, sparkle = 1 };
inline constexpr std::uint64_t FIREFLY_KEY = 0x66697265666C7931ull;  // "firefly1"
inline constexpr std::uint64_t SPARKLE_KEY = 0x737061726B6C6531ull;  // "sparkle1"
inline constexpr int MOTE_REACH_CELLS = 2;        // 5 x 5 cells round the head's cell (80 m)
inline constexpr double MOTE_RADIUS_M = 24.0;     // drawn to this distance from the head centre
inline constexpr double MOTE_FADE_M = 6.0;        // faded out over the last 6 m
inline constexpr double MOTE_NEAR_M = 0.5;        // none nearer the head centre
inline constexpr double MOTE_NEAR_FULL_M = 1.0;   // full from here
inline constexpr double MOTE_HIDE_ABOVE_M = 30.0; // the head this high above the ground: none drawn
// Per 16 m cell at fairy weight 1000 and the kind's full time factor.
inline constexpr int FIREFLY_PER_CELL = 24;  // r10: 18 before (Paul: "30-40% more")
inline constexpr int SPARKLE_PER_CELL = 14;
// Heights above the support (the drawn ground or a water surface, the
// highest within 1 m): fireflies 0.25 to 1.75 m, sparkles 0.6 to 3.0 m.
inline constexpr int FIREFLY_LOW_MM = 250;
inline constexpr int FIREFLY_SPAN_MM = 1500;
inline constexpr int SPARKLE_LOW_MM = 600;
inline constexpr int SPARKLE_SPAN_MM = 2400;
inline constexpr double MOTE_SUPPORT_REACH_M = 1.0;
// World sizes of the glow quads (diameter) and the smallest angle drawn.
inline constexpr double FIREFLY_SIZE_M = 0.08;
inline constexpr double SPARKLE_SIZE_M = 0.05;
inline constexpr double MOTE_MIN_PIXELS = 2.5;
inline constexpr double MOTE_MIN_ANGLE_VR = 0.0011;  // rad: 2.5 pixels of the Quest 3 eye (about 0.025 deg each)

// Time factors (per mille) from the sun's elevation in centidegrees
// (llround of degrees x 100), linear and truncating: fireflies 1000 at or
// below -8 deg, 0 at or above +6 deg; sparkles 0 at or below +2 deg, 1000
// at or above +14 deg. The presets: dusk and dawn (+3.6) fireflies 171,
// sparkles 133; twilight (-4.1) fireflies 721, sparkles 0; night 1000, 0;
// morning, noon, afternoon 0, 1000.
[[nodiscard]] int firefly_time_permille(double sun_elevation_deg) noexcept;
[[nodiscard]] int sparkle_time_permille(double sun_elevation_deg) noexcept;
struct MoteCaps {
    int firefly = 0;  // ids per cell: FIREFLY_PER_CELL x time / 1000
    int sparkle = 0;
    friend bool operator==(const MoteCaps&, const MoteCaps&) = default;
};
[[nodiscard]] MoteCaps mote_caps(double sun_elevation_deg) noexcept;
// A mote exists when the draw r = (uint32(key >> 32) x 1000) >> 32 is
// below the fairy weight at its place (per mille): the number fades in with
// the weight, and a mote's existence depends on its own place only.
[[nodiscard]] int mote_draw(std::uint64_t key) noexcept;
[[nodiscard]] bool mote_exists(std::uint64_t key, int weight) noexcept;

struct Mote {
    AnchorCell cell;
    std::uint32_t id = 0;
    MoteKind kind = MoteKind::firefly;
    std::int64_t x_mm = 0, z_mm = 0;  // the viewer's frame
    int height_mm = 0;                // above the support
    std::array<float, 3> phase{};     // the shader's phases, each in [0, 1)
};
// The weight at a point (mm): the scene's fairy weight (fairy_weight_at).
using WeightAt = std::function<int(std::int64_t x_mm, std::int64_t z_mm)>;
// The motes of one cell: firefly ids 0 to caps.firefly - 1, then sparkle
// ids 0 to caps.sparkle - 1, each kept when mote_exists.
void cell_motes(AnchorCell c, int n, const MoteCaps& caps, const WeightAt& weight_at, std::vector<Mote>& out);
// Every mote of the cells within MOTE_REACH_CELLS of the head's cell, cells row-major.
[[nodiscard]] std::vector<Mote> motes_near(AnchorCell head, int n, const MoteCaps& caps, const WeightAt& weight_at);

// The fairy weight at a point: 6.3's bilinear of K_fairy (6.2) at the four
// cells round it, without the altitude terms (the place, not the head). The
// kernels are kept for at most CAPACITY cells (25 cells' corners are 36).
class FairyKernelCache {
public:
    static constexpr std::size_t CAPACITY = 64;
    [[nodiscard]] int get(const MoodField& f, int x, int y, int radius_m);
    void clear() noexcept { entries_.clear(); }

private:
    struct Entry {
        int x, y, r, k;
    };
    std::vector<Entry> entries_;  // oldest first
};
[[nodiscard]] int fairy_weight_at(const MoodField& f, FairyKernelCache& cache, std::int64_t x_mm, std::int64_t z_mm, int radius_m);

// The motes' shader (spatial, unshaded, additive, no depth write, no TIME):
// billboards at the mote's world position for each eye, the wander and the
// blink from unmapped_wind_time and the instance's phases, faded by the
// distance to the head centre (unmapped_camera) and by the low-fog layer.
[[nodiscard]] const char* motes_shader_code() noexcept;
// Colours (linear) and gains.
inline constexpr std::array<double, 3> FIREFLY_COLOUR = {0.80, 1.00, 0.22};
inline constexpr std::array<double, 3> SPARKLE_COLOUR = {1.00, 0.96, 0.86};
inline constexpr double FIREFLY_GAIN = 3.0;
inline constexpr double SPARKLE_GAIN = 4.0;

}  // namespace unmapped::terrain
