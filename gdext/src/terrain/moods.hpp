#pragma once

// Spec V3D-14 (atmosphere), part 2: place moods. Plain C++ (no Godot
// types), so the unit tests (gdext-terrain-tests, U308 to U311, U318) link
// it without Godot. The scene side is terrain_preview_atmosphere.cpp.
//
// The indicators (6.1), the kernel (6.2) and the weight at the head (6.3)
// are integers (R2); the combination of 6.5 is doubles (it drives rendering
// only). Nothing reaches a world file.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/atmosphere.hpp"

namespace worldgen::history {
struct LoadedHistory;
}
namespace worldgen::db {
class WorldReader;
}

namespace unmapped::terrain {

// --- 6.1 Moods and their indicators --------------------------------------------------------

enum class Mood : int { corrupt = 0, mist = 1, moor = 2, steppe = 3, canopy = 4, high = 5, fairy_standin = 6 };
inline constexpr int MOOD_COUNT = 7;
inline constexpr std::array<const char*, MOOD_COUNT> MOOD_IDS = {"corrupt", "mist", "moor", "steppe", "canopy", "high", "fairy_standin"};
using MoodValues = std::array<int, MOOD_COUNT>;  // per mille, by Mood
[[nodiscard]] constexpr std::size_t mi(Mood m) noexcept { return static_cast<std::size_t>(m); }

// 6.1's biome rows: the indicators a cell of this biome key gives (corrupt
// 600 on blighted_waste; mist 1000 on marsh and fen, 700 on wet_woodland;
// moor, steppe and high 1000 on their biome; canopy 1000 on
// temperate_forest and wet_woodland); 0 for every other key.
[[nodiscard]] MoodValues biome_mood_indicators(std::string_view key) noexcept;
inline constexpr int BLIGHTED_WASTE_CORRUPT = 600;

// The fairy stand-in's facts at the shown year Y (6.1; W93): the regions
// held at Y by a civilization of race `faerie` and the settlements standing
// at Y owned by a faerie civilization or with a faerie share >= 500 per mille.
struct FairyFacts {
    bool faeries = false;                  // any region or settlement: else "none"
    std::vector<std::int64_t> regions;     // ascending
    struct Place {
        int x = 0, y = 0;                  // cell
        std::int64_t settlement = 0;
    };
    std::vector<Place> settlements;        // ascending settlement id
};
inline constexpr int FAIRY_REGION_INDICATOR = 350;
inline constexpr int FAIRY_FALL_R0 = 150;  // m
inline constexpr int FAIRY_FALL_R1 = 700;  // m
inline constexpr int FAIRY_SHARE_MIN = 500;
// Read through the timeline: region_holder, civilization_info, settlement_state
// and settlement_races at Y (0 <= Y <= E).
[[nodiscard]] FairyFacts fairy_facts(const worldgen::history::LoadedHistory& history, std::int64_t year);
// Load the history and read the facts at min(year, E) (E without a year).
// No history, or any error: facts with faeries false.
[[nodiscard]] FairyFacts load_fairy_facts(const worldgen::db::WorldReader& reader, std::optional<std::int64_t> year);

// What the indicators read, per cell (row-major, n * n). Empty spans give 0.
struct MoodField {
    int n = 0;
    std::span<const std::uint8_t> biome;        // layer biome (ids)
    std::array<MoodValues, 256> by_biome{};     // indicators per biome id (biome_mood_indicators of its key)
    std::span<const std::uint16_t> corruption;  // V3D-09 7.3's grid c (empty: X off or no history)
    std::span<const std::uint16_t> region;      // layer region
    std::vector<std::uint8_t> fairy_region;     // by region id: 1 when held by faeries at Y
    std::vector<FairyFacts::Place> fairy_places;
    bool faeries = false;
    // Set by_biome from (id, key) pairs.
    void set_biome_key(std::int64_t id, std::string_view key) noexcept;
    void set_fairy(const FairyFacts& f);
};

// 6.1: I_m(x, y) for every mood.
[[nodiscard]] MoodValues mood_indicators(const MoodField& f, int x, int y) noexcept;

// --- 6.2 Kernel -----------------------------------------------------------------------------

inline constexpr int MOOD_RADIUS_DEFAULT = 160;  // m
inline constexpr int MOOD_RADIUS_MIN = 64;
inline constexpr int MOOD_RADIUS_MAX = 512;
// K_m(c) = sum w I_m(q) / sum w over the cells q with centre distance
// d = isqrt((16 dx)^2 + (16 dy)^2) < R, w = R - d, inside the map; int64,
// truncating; row-major order of q.
[[nodiscard]] MoodValues mood_kernel(const MoodField& f, int x, int y, int radius_m);

// --- 6.3 The weight at the head ----------------------------------------------------------------

struct MoodCell {
    int i0 = 0, j0 = 0;      // the cell whose centre is at or west (north) of the head, clamped to [0, N - 2]
    std::int64_t fx = 0, fz = 0;  // mm from its centre, clamped to [0, 16000]
};
[[nodiscard]] MoodCell mood_cell(std::int64_t x_mm, std::int64_t z_mm, int n) noexcept;
// W of 6.3 from the four corner kernels (i0, j0), (i0 + 1, j0), (i0, j0 + 1), (i0 + 1, j0 + 1).
[[nodiscard]] MoodValues mood_bilinear(const std::array<MoodValues, 4>& k, std::int64_t fx, std::int64_t fz) noexcept;
// g: 1000 at <= 40 m above the drawn ground, 0 at >= 300 m, linear between
// (truncating); h: 1000 at <= 12 m, 0 at >= 35 m.
[[nodiscard]] int mood_ground_factor(std::int64_t above_mm) noexcept;
[[nodiscard]] int mood_canopy_factor(std::int64_t above_mm) noexcept;
// W' of 6.3 from W.
[[nodiscard]] MoodValues mood_altitude(const MoodValues& w, std::int64_t above_mm) noexcept;

// The kernels of at most 16 cells, computed when the head enters a new cell.
class MoodKernelCache {
public:
    static constexpr std::size_t CAPACITY = 16;
    [[nodiscard]] const MoodValues& get(const MoodField& f, int x, int y, int radius_m);
    void clear() noexcept { entries_.clear(); }
    [[nodiscard]] std::size_t computed() const noexcept { return computed_; }

private:
    struct Entry {
        int x, y, r;
        MoodValues k;
    };
    std::vector<Entry> entries_;  // oldest first
    std::size_t computed_ = 0;
};

// W'_m at a head position (mm; above_mm the head's height above the drawn
// ground), each mood whose bit is set in `off` (1 << m) given 0.
[[nodiscard]] MoodValues mood_weights(const MoodField& f, MoodKernelCache& cache, std::int64_t x_mm, std::int64_t z_mm,
                                      std::int64_t above_mm, int radius_m, unsigned off = 0);

// --- 6.4, 6.5 Targets and their combination ------------------------------------------------------

struct MoodTarget {
    double fog_end = 0.0;    // m (reducing), or the factor (extending: steppe, high)
    double fog_begin = 0.0;  // m, or the factor
    double sun = 1.0;
    double ambient = 1.0;
    double saturation = 0.0;
    int wind = 0;            // per mille (part 3)
};
// 6.4 as tuned (the revision note r6 gives the changes from the draft).
extern const std::array<MoodTarget, MOOD_COUNT> MOOD_TARGETS;
inline constexpr Rgb MOOD_CORRUPT_FOG = {0.36, 0.37, 0.27};  // r7: a sickly olive haze (r6 0.26, 0.28, 0.25)
inline constexpr double MOOD_MIST_LIGHTER = 1.08;
inline constexpr Rgb MOOD_MOOR_GREY = {0.60, 0.62, 0.64};
inline constexpr Rgb MOOD_CANOPY_FOG = {0.44, 0.49, 0.42};  // r6: less green on far hills
inline constexpr Rgb MOOD_CANOPY_AMBIENT = {0.55, 0.68, 0.50};
inline constexpr Rgb MOOD_FAIRY_FOG = {0.80, 0.82, 0.70};
inline constexpr Rgb MOOD_FAIRY_AMBIENT = {0.80, 0.86, 0.74};
inline constexpr double MOOD_HIGH_ZENITH = 0.2;
inline constexpr double MOOD_MOOR_CLOUD = 0.5;
inline constexpr double MOOD_FAIRY_SCATTER = 0.15;  // r9 6.14 (r6 0.25)
inline constexpr double MOOD_MIST_HEIGHT_DENSITY = 0.0;   // 6.6: r7: 0, the low fog pass (6.11) replaces Godot's height fog (r6 0.05: depth-independent, fog at the feet)
inline constexpr double MOOD_MIST_HEIGHT_M = 2.5;         // 6.6: above the drawn ground under the head (r6: 6 m put the feet in thick mist)
// r7 (6.11, Paul's headset review of part 2): the corrupt mood's light
// quality (a pale sickly sun, a greenish ambient) and its fog colour.
inline constexpr Rgb MOOD_CORRUPT_SUN_TINT = {0.97, 1.00, 0.74};
inline constexpr Rgb MOOD_CORRUPT_AMBIENT = {0.60, 0.66, 0.50};
// r7 6.11: low-lying fog, per metre of path inside the layer at w 1 (the
// largest w_m x value over the moods), and the layer: its top LOW_FOG_TOP_M
// over the low ground round the head, the density falling by e every
// LOW_FOG_FALLOFF_M above it, nothing nearer the eye than LOW_FOG_CLEAR_M.
inline constexpr std::array<double, MOOD_COUNT> MOOD_LOW_FOG = {0.0110, 0.0120, 0.0030, 0.0, 0.0, 0.0, 0.0};
inline constexpr double LOW_FOG_TOP_M = 5.0;
inline constexpr double LOW_FOG_FALLOFF_M = 5.0;
inline constexpr double LOW_FOG_CLEAR_M = 6.0;
inline constexpr double LOW_FOG_RAMP_M = 14.0;   // the fog reaches full density over this far past the clear distance
inline constexpr double LOW_FOG_MAX_ALPHA = 0.92;
// r13 (Paul, 2026-12-17: a hard haze edge at the horizon): the sky takes
// the layer's haze of a ray LOW_FOG_HORIZON_DIP (dir.y) under the
// horizontal, fading out over LOW_FOG_HORIZON_SPAN of dir.y above it.
inline constexpr double LOW_FOG_HORIZON_DIP = 0.01;
inline constexpr double LOW_FOG_HORIZON_SPAN = 0.10;
inline constexpr int LOW_GROUND_PERMILLE = 250;  // the low ground: this quantile of the drawn ground within the mood radius
// r7 6.11: the sky's haze follows the combined fog: the extra share of fog
// the moods give at SKY_HAZE_REF_M over the base's, times SKY_HAZE_GAIN.
inline constexpr double SKY_HAZE_REF_M = 1500.0;
inline constexpr double SKY_HAZE_GAIN = 1.0;
inline constexpr double SKY_HAZE_TOP = 0.60;     // the share of the horizon's haze left at the zenith
inline constexpr double SATURATION_MIN = 0.35;
inline constexpr double SATURATION_MAX = 0.85;

// The base the moods act on (5.3 and V3D-08's fog).
struct MoodBase {
    double fog_end = 16000.0;
    double fog_begin = 400.0;
    Rgb fog{};           // the horizon colour
    Rgb zenith{};
    double light = 1.0;  // the day's light level in [0, 1]: the mood colours of 6.4 are day colours, scaled by it
    double sun_energy = 0.0;
    double ambient_energy = 0.0;
    Rgb ambient_colour{};
    double saturation = 0.62;
    double cloud_cover = 0.0;
};
struct MoodLook {
    double fog_end = 16000.0;
    double fog_begin = 400.0;
    Rgb fog{};
    double sun_factor = 1.0;      // times the casting light's energy (sun or moon)
    double sun_energy = 0.0;      // base x sun_factor
    double ambient_energy = 0.0;  // base x the ambient factors, at least AMBIENT_FLOOR
    Rgb ambient_colour{};
    double saturation = 0.62;
    double height_fog_density = 0.0;  // 6.6
    double sun_scatter = 0.0;
    double cloud_cover = 0.0;
    Rgb sun_tint = {1.0, 1.0, 1.0};  // r7: times the casting light's colour
    double low_fog = 0.0;             // r7 6.11: per metre inside the layer
    double sky_haze = 0.0;            // r7 6.11: 0 to 1
};
// 6.5: w per mille (W'). With every weight 0 the look is the base exactly.
[[nodiscard]] MoodLook mood_combine(const MoodBase& base, const MoodValues& w);
// r7 6.11: depth fog's share at distance d with begin, end (FOG8_DENSITY,
// FOG8_CURVE), as Godot's depth fog draws it.
[[nodiscard]] double depth_fog_share(double d, double begin, double end) noexcept;
// r7 6.11: the low ground of a set of drawn ground heights: the
// LOW_GROUND_PERMILLE quantile (sorted copy; 0 for an empty set).
[[nodiscard]] double low_ground_level(std::vector<float> heights);
// The light level of a light row: the smaller of the horizon's luma over the 39
// row's and sea_light_factor (the light on the land), at most 1.
[[nodiscard]] double mood_light_level(const LightRow& row) noexcept;

// --- 10.1 Options ---------------------------------------------------------------------------------

// --moods on | off | a comma list of mood ids to turn off: the bit mask of
// moods off (1 << m); on 0, off every bit.
inline constexpr unsigned MOODS_ALL = (1u << MOOD_COUNT) - 1u;
[[nodiscard]] std::optional<unsigned> parse_moods(std::string_view text);
inline constexpr const char* MOODS_REFUSAL = ": on, off, or a comma list of corrupt, mist, moor, steppe, canopy, high, fairy_standin";
[[nodiscard]] std::optional<int> parse_mood_radius(std::string_view text);
inline constexpr const char* MOOD_RADIUS_REFUSAL = ": 64 to 512";
enum class FogMode { depth, volumetric };
[[nodiscard]] std::optional<FogMode> parse_fog_mode(std::string_view text) noexcept;
inline constexpr const char* FOG_MODE_REFUSAL = ": depth or volumetric";

// --- 6.7 Volumetric mode (buildable, off by default) -----------------------------------------------

inline constexpr int VOLUME_BLOCK_CELLS = 4;    // boxes of 64 m
inline constexpr int VOLUME_REACH_M = 400;      // within 400 m of the head
inline constexpr int VOLUME_K_MIN = 500;        // K_mist or K_corrupt at the block's centre cell
inline constexpr double VOLUME_LENGTH_M = 400.0;
inline constexpr double VOLUME_HEIGHT_M = 24.0;
struct FogBox {
    int bx = 0, by = 0;   // block (cells bx * 4 to bx * 4 + 3)
    int k_mist = 0, k_corrupt = 0;
};
// The blocks whose centre is within VOLUME_REACH_M of the head's cell and
// whose centre cell's K_mist or K_corrupt is at least VOLUME_K_MIN,
// row-major.
[[nodiscard]] std::vector<FogBox> fog_boxes(const MoodField& f, int head_x, int head_y, int radius_m, unsigned off);

// --- 10.4 Status ------------------------------------------------------------------------------------

struct MoodStatus {
    bool as_v3d13 = false;  // --look-v3d13 moods
    bool off = false;       // --moods off or key I
    MoodValues w{};
    bool faeries = false;
};
// "moods corrupt 0.62, mist 0.00, moor 0.00, steppe 0.00, canopy 0.41, high
// 0.00, fairy (stand-in) 0.00" (fairy (stand-in) none without faerie land);
// "moods off"; "moods as V3D-13".
[[nodiscard]] std::string mood_status_text(const MoodStatus& s);
// The quarter a weight is in (0 to 4): the status is printed when one changes.
[[nodiscard]] inline int mood_quarter(int w) noexcept { return w / 250; }

}  // namespace unmapped::terrain
