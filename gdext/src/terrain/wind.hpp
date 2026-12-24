// Spec V3D-14 part 3 (r11, section 7): wind and the swirling low mist, the
// plain-C++ core (no Godot types; unmapped_terrain_core). 7.1 the direction
// and strength (integers), 7.2 what sways and how far, a double mirror of
// 7.3's vertex block and the GLSL text of that block, 7.5's mist cell
// channels, time factors, place weight, window and noise texture, the
// mist march's GLSL, options and status texts. The scene side is
// terrain_preview_wind.cpp.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/moods.hpp"

namespace unmapped::terrain {

struct GroundField;
struct WaterModel;

// --- 7.1 Direction and strength --------------------------------------------------------------

struct WindDirection {
    double x = 0.0;   // east (world X)
    double z = 0.0;   // south (world Z)
    int code = 7;     // the D8 code (0 east to 7 north-east)
    bool assumed = true;  // no climate row: NE
};
// The unit vector of the climate row's wind_toward D8 code; none (or out of
// range): NE, assumed.
[[nodiscard]] WindDirection wind_direction(std::optional<std::int64_t> code) noexcept;
[[nodiscard]] const char* wind_direction_name(int code) noexcept;  // "E", "SE", ... "NE"

inline constexpr int WIND_BASE_PM = 250;  // B_w until part 4 sets wind_base_pm (clear's row)
// s = clamp(B_w + (sum_m W'_m Delta_m) / 1000, 0, 1000), the sum over 6.4's
// wind column in mood order, one division truncating toward zero;
// `fixed` (--wind-strength n) replaces it.
[[nodiscard]] int wind_strength_pm(const MoodValues& w_prime, int base_pm, std::optional<int> fixed) noexcept;

// --- 7.2 What sways ---------------------------------------------------------------------------

// r14 (7.10): conifer and conifer_shrub, the stiff conifers' trees and shrubs.
enum class SwayClass : int { still = 0, grass, herb, tree, shrub, dead, conifer, conifer_shrub };
struct SwayLook {
    double amp = 0.0;      // cover: metres at the tip; models: per metre of the instance's height H
    double h0 = 0.0;       // the height fraction below which nothing moves
    double freq = 0.0;     // Hz
    double flutter = 0.0;  // leaves: metres (vertical); else 0
    double rigid = 0.0;    // r14: 1 = the travelling phase and the gust read the instance origin, not the vertex (the plant moves as one)
};
// Cover kinds c0 to c11 (V3D-09): c0, c1, c7, c10, c11 grass; c2, c6, c8, c9
// herbs; c3 litter, c4 twigs, c5 stones still.
[[nodiscard]] SwayClass cover_sway_class(int kind) noexcept;
// Species kinds: 0, 1 tree; 2 shrub; DEAD_KIND dead; snags, stumps, rocks still.
[[nodiscard]] SwayClass model_sway_class(int species_kind) noexcept;
// 7.2's table; `leaf` gives the flutter of trees (r13: 0.16 m) and shrubs (0.10 m).
[[nodiscard]] SwayLook sway_look(SwayClass c, bool leaf) noexcept;

// r14 (7.10, Paul's run of 2026-12-18: a conifer "is going to have less
// movement than the more dangly birch style trees ... a slight swaying of the
// tree overall, leaves following the trunk"): every species slot has a sway
// kind. Stiff conifers bend as one from the foot (h0 0, no flutter, rigid
// phase), slower and less than broadleaves; dangly broadleaves (birch,
// aspen) and other broadleaves sway as r13; dead trees as r13; snags,
// stumps and rocks are still.
enum class SwayKind : int { still = 0, stiff_conifer, dangly_broadleaf, broadleaf, dead };
[[nodiscard]] SwayKind slot_sway_kind(int slot) noexcept;
[[nodiscard]] const char* sway_kind_name(SwayKind k) noexcept;
// The class (7.2's row) of a slot's materials: its kind with its tree or
// shrub size (conifer or conifer_shrub; tree or shrub; dead; still).
[[nodiscard]] SwayClass slot_sway_class(int slot) noexcept;

inline constexpr double FLUTTER_HZ = 0.7;  // r13: the leaves' flutter (r12: 1.8 Hz, a shiver too small to see)
inline constexpr int WIND_RADIUS_DEFAULT = 30;  // D, m (Q-V3D-14-3)
inline constexpr int WIND_RADIUS_MAX = 60;
inline constexpr double SWAY_FADE_M = 9.0;      // the fade band: the last 9 m of the reach
// R_imp at impostor scale 1 for a model slot: lod_switch(slot, 2)[0] x
// (1 - LOD_SPREAD / 2) x (1 - LOD_SOFT); 0 for a slot without a LOD 2. The
// shader multiplies it by unmapped_impostor_scale (the scale the LOD 1 to 2
// switch uses), so a change of quality needs no new material.
[[nodiscard]] double impostor_reach_unit(int slot) noexcept;
// The reach of a material: min(D, R_imp).
[[nodiscard]] double sway_reach(double radius_m, double r_imp) noexcept;

// --- 7.3 The displacement, mirrored in doubles (U400) --------------------------------------------

[[nodiscard]] double sway_fade(double dist, double reach) noexcept;
// The gust factor g(x, t) = 0.75 + 0.25 sin(TAU (0.11 t - x / 37)).
[[nodiscard]] double sway_gust(double x, double t) noexcept;
struct SwayInput {
    std::array<double, 3> p{};     // the vertex in world metres (unswayed)
    std::array<double, 3> o{};     // the instance origin
    double local_y = 0.0;          // VERTEX.y (local units)
    double height = 1.0;           // sway_height (local units)
    double h_world = 1.0;          // H, metres (models)
    double u = 0.0;                // the instance hash in [0, 1)
    double t = 0.0;                // unmapped_wind_time
    std::array<double, 3> head{};  // unmapped_camera
    std::array<double, 2> dir{0.0, -1.0};
    double strength = 0.0;         // s / 1000, the global
    bool shadow = false;
    bool shadows_sway = true;
    double reach = 30.0;
    bool model = false;            // A = amp * H (else amp)
    SwayLook look;
};
// The world-space offset d of 7.3 (before it is taken back to local space).
[[nodiscard]] std::array<double, 3> sway_offset(const SwayInput& in) noexcept;

// The GLSL of 7.3 for a material kind. `cover`: after the cover's lean, its
// h is hfrac, u = fract(INSTANCE_CUSTOM.y * 41.7), A = sway_amp, the local
// offset is transpose(B) d / dot(B[0], B[0]) (cover bases are a rotation
// times a uniform scale, W99); else models: u from the hash of the origin,
// A = sway_amp * H, inverse(B) d (dead trees are scaled per axis and lean,
// W99). `leaf` adds the flutter.
enum class SwayTarget { cover, leaf, bark };
[[nodiscard]] std::string sway_glsl_declarations(SwayTarget target);
[[nodiscard]] std::string sway_glsl_block(SwayTarget target);

// --- 7.5 Swirling low mist ---------------------------------------------------------------------

// Tuned on pictures (r12, four rounds; spec r11 started from 3 m, 0.07,
// 17/5/23 m and the gate 0.62/0.87/0.22, which drew an even veil).
inline constexpr double MIST_TOP_M = 1.5;
inline constexpr double MIST_DENSITY = 0.16;
// Metres per noise texel: patches, detail, warp.
inline constexpr double MIST_PATCH_M = 4.0;
inline constexpr double MIST_DETAIL_M = 1.2;
inline constexpr double MIST_WARP_M = 7.0;
// The gate on the noise: smoothstep(low - slope m, high - slope m, n).
inline constexpr double MIST_GATE_LOW = 0.64;
inline constexpr double MIST_GATE_HIGH = 0.88;
inline constexpr double MIST_GATE_SLOPE = 0.20;
// mist_colour = fog colour x (k + (1 - k) x light level): darker than r11's 0.6 (night glow).
inline constexpr double MIST_NIGHT_FACTOR = 0.3;
// 7.7 cuts applied (r12, MW1: the march cost 0.5 to 0.7 ms at 8 steps to 48 m): 5 steps to 32 m.
inline constexpr double MIST_RANGE_M = 32.0;
// r16 (7.11; Paul's headset run of 2026-12-18, second: hard lines in the
// mist). The march integrates over world-fixed intervals: the ray is cut by
// planes x = k L, z = k L (L = MIST_FINE_M up to MIST_SPLIT_M from the eye,
// MIST_COARSE_M beyond) or y = k MIST_SLICE_Y_M; each interval, clipped to
// the ray's [a, b], takes the place weight and the noise at the point where
// the ray meets the half-plane (k + 1/2) L (a point of the world) and the
// column profile's exact mean over the heights the clipped interval spans
// (mist_column_mean), times its clipped length. So the end of the ray (the
// ground, the water) and the slab's top and floor move every weight
// continuously, and the pattern stays fixed in the world. A ray takes the y
// planes when it is steep (|dir.y| from MIST_Y_FROM to MIST_Y_FULL, blended),
// else the x or the z planes by its larger horizontal part (blended over
// +-MIST_XZ_BLEND of |dir.x| - |dir.z|). A family's intervals past its cap
// (MIST_SLICE_Y_CAP for y) fade as clamp(cap - u, 0, 1).
inline constexpr double MIST_FINE_M = 2.0;
inline constexpr double MIST_COARSE_M = 6.0;
inline constexpr double MIST_SPLIT_M = 8.0;
inline constexpr double MIST_SLICE_Y_M = 0.5;
inline constexpr int MIST_SLICE_Y_CAP = 16;  // 8 m of height: from the ceiling (the highest floor round the head) down to water lower than the shore
inline constexpr double MIST_XZ_BLEND = 0.15;
inline constexpr double MIST_Y_FROM = 0.14;
inline constexpr double MIST_Y_FULL = 0.24;
inline constexpr int MIST_XZ_MAX = 8;  // loop bounds (never reached within MIST_RANGE_M)
inline constexpr int MIST_Y_MAX = 18;
// The column profile: smoothstep(-0.5, 0.4, h) - smoothstep(0.35 t, t, h)
// (h: the height over the mist's floor, t: the patch's thickness); its mean
// over the heights h0 to h1 (exact: the smoothstep's integral is a quartic).
[[nodiscard]] double mist_column(double h, double thick) noexcept;
[[nodiscard]] double mist_column_mean(double h0, double h1, double thick) noexcept;
// A plain-C++ mirror of the shader's layout (the unit tests): one entry per
// interval: the sample's distance s along the ray (on a world-fixed
// half-plane), the clipped interval [lo, hi] and the weight (the family's
// weight times the cap's fade); the shader adds weight x rho(sample, column
// mean over [lo, hi]) x (hi - lo).
struct MistSample {
    double s = 0.0;
    double lo = 0.0;
    double hi = 0.0;
    double weight = 0.0;
    int family = 0;     // 0 x, 1 z, 2 y
    double spacing = 0.0;
};
[[nodiscard]] std::vector<MistSample> mist_march_samples(const std::array<double, 3>& eye, const std::array<double, 3>& dir, double a, double b);
inline constexpr std::uint64_t MIST_NOISE_KEY = 0x6D69737477697370ull;  // "mistwisp"
inline constexpr int MIST_NOISE_SIZE = 64;
inline constexpr int MIST_WINDOW = 128;          // texels (cells) a side
inline constexpr int MIST_REBUILD_CELLS = 32;    // rebuilt when the head's cell is further than this from the centre
inline constexpr int MIST_NEAR_CELLS = 3;        // mist_near and the ceiling: the 7 x 7 cells round the head
inline constexpr double MIST_CEILING_TOPS = 1.4; // the ceiling: the highest floor + 1.4 MIST_TOP_M

// Cell channels, per mille. bog: I_mist (0 masked); evil: clamp(2 (I_corrupt
// - 250), 0, 1000) (0 masked); water: 1000 n / 9 truncating, n of the nine
// points (centre, corners, edge midpoints) with lake or pool water over the
// drawn ground.
[[nodiscard]] int mist_bog(int i_mist, bool masked) noexcept;
[[nodiscard]] int mist_evil(int i_corrupt, bool masked) noexcept;
[[nodiscard]] int mist_water(int points) noexcept;

// Time factors per mille from the sun's elevation e (centidegrees), linear
// between and truncating.
struct MistTime {
    int bog = 1000, evil = 1000, water = 0;
};
[[nodiscard]] MistTime mist_time(std::int64_t e_cd) noexcept;
// The elevation (centidegrees, truncating toward zero) of a sun elevation in degrees.
[[nodiscard]] std::int64_t elevation_cd(double degrees) noexcept;

struct MistCell {
    int bog = 0, evil = 0, water = 0;  // per mille
    int fairy = 0;                     // I_fairy_standin (6.1), per mille (0 masked)
    float floor = 0.0f;                // m: the drawn ground at the centre, or the level water there when higher
};
enum class MistSource : int { none = 0, bog, evil, water };
struct MistWeight {
    int m = 0;                         // per mille
    MistSource source = MistSource::none;
};
// m = max(bog f_bog, evil f_evil, water f_water) / 1000 x (1000 - fairy) /
// 1000 x M_w / 1000, each division truncating; the source is the channel of
// the largest weighted value (first of bog, evil, water on a tie).
[[nodiscard]] MistWeight mist_weight(const MistCell& c, const MistTime& f, int weather_pm) noexcept;

// The window: MIST_WINDOW^2 cells, the head's cell (cx, cy) at texel
// (MIST_WINDOW / 2, MIST_WINDOW / 2); cells outside the map are 0.
struct MistWindow {
    int cx = -1, cy = -1;  // the centre cell
    int n = 0;             // the map's cells a side
    std::vector<MistCell> cells;  // row-major, MIST_WINDOW^2
    [[nodiscard]] bool valid() const noexcept { return cx >= 0 && !cells.empty(); }
    [[nodiscard]] const MistCell* at(int x, int y) const noexcept;  // a map cell; null outside the window or the map
    [[nodiscard]] int x0() const noexcept { return cx - MIST_WINDOW / 2; }
    [[nodiscard]] int y0() const noexcept { return cy - MIST_WINDOW / 2; }
};
// The head's cell (nearest centre) and whether a window centred at (cx, cy)
// must be rebuilt: none yet, or the head more than MIST_REBUILD_CELLS
// cells from its centre on either axis.
[[nodiscard]] bool mist_window_stale(const MistWindow& w, int head_x, int head_y) noexcept;
// What a window reads: the mood field (I_mist, I_corrupt, I_fairy per cell),
// the masks, and per point the level water and the drawn ground.
struct MistSourceData {
    const MoodField* field = nullptr;
    unsigned moods_off = 0;          // 1 << mood: masked
    const WaterModel* water = nullptr;  // null: no level water
    const GroundField* ground = nullptr;
    float origin = 0.0f;             // the world X (and Z) of cell 0's centre
};
[[nodiscard]] MistWindow build_mist_window(const MistSourceData& src, int cx, int cy);
// The nine points of a cell with level water standing over the drawn ground
// (lakes and pools; not ribbons, sheets or channels).
[[nodiscard]] int level_water_points(const WaterModel& water, const GroundField& ground, float cx, float cz);
// The level water's surface at a point (lake or pool), when it stands over the drawn ground.
[[nodiscard]] std::optional<float> level_water_at(const WaterModel& water, const GroundField& ground, float x, float z);

// The value at the head: bilinear (6.3's cell scheme, integer) of the four
// cells' weights; the source is that of the largest corner weight.
[[nodiscard]] MistWeight mist_head(const MistWindow& w, std::int64_t x_mm, std::int64_t z_mm, const MistTime& f, int weather_pm) noexcept;
// The largest m over the 7 x 7 cells round (hx, hy) (mist_near; drawn when > 0).
[[nodiscard]] int mist_near(const MistWindow& w, int hx, int hy, const MistTime& f, int weather_pm) noexcept;
// The ceiling: the highest floor in the 7 x 7 cells round (hx, hy) + 1.4 MIST_TOP_M
// (nullopt when none of them is in the window).
[[nodiscard]] std::optional<double> mist_ceiling(const MistWindow& w, int hx, int hy) noexcept;
// V3D-16 r10 (part 4): whether the march sees no mist from a head in cell
// (hx, hy): every cell of the 11 x 11 round it (MIST_CLEAR_CELLS; the march
// samples within MIST_RANGE_M plus half a coarse interval of the eye, and
// the texture's linear filter one cell further, under 4 cells in all) has
// max(bog f_bog, evil f_evil, water f_water) (1000 - fairy) M_w at most
// MIST_CLEAR_LIMIT, so m <= 1 per mille, where the march's mist_seg returns
// 0 (it skips m <= 2 per mille; the margin covers the texture's half floats).
// Cells outside the window or the map count as clear (the shader reads 0).
inline constexpr int MIST_CLEAR_CELLS = 5;
inline constexpr std::int64_t MIST_CLEAR_LIMIT = 1000000000;
[[nodiscard]] bool mist_clear(const MistWindow& w, int hx, int hy, const MistTime& f, int weather_pm) noexcept;
// The texture's texels, RGBA floats: R bog, G evil, B water as fractions with
// the fairy clearing taken in ((1000 - fairy) / 1000), A floor - base_y.
[[nodiscard]] std::vector<float> mist_texels(const MistWindow& w, double base_y);

// mist_noise: RG8, 64 x 64; texel (x, y) is the top byte and the next of
// mix64(MIST_NOISE_KEY ^ (y << 32 | x)).
[[nodiscard]] std::vector<std::uint8_t> mist_noise_bytes();

// The low-fog pass's shader with the mist march (mist: true) or as part 2
// built it (false: the text of low_fog_shader_code()).
[[nodiscard]] std::string low_fog_mist_shader_code(bool mist);

// --- 10.1 Options, 10.4 status ---------------------------------------------------------------------

// --wind-strength auto | 0 to 1000 (auto: nullopt inside the optional).
[[nodiscard]] std::optional<std::optional<int>> parse_wind_strength(std::string_view text);
inline constexpr const char* WIND_STRENGTH_REFUSAL = ": auto or 0 to 1000";
[[nodiscard]] std::optional<int> parse_wind_radius(std::string_view text);
inline constexpr const char* WIND_RADIUS_REFUSAL = ": 0 to 60";

struct WindStatus {
    bool as_v3d13 = false;  // --look-v3d13 wind
    bool on = true;         // --wind and Alt+Z
    int strength_pm = WIND_BASE_PM;
    int dir_code = 7;
    bool assumed = false;
    int radius_m = WIND_RADIUS_DEFAULT;
    bool shadows = true;
};
// "wind 0.35 toward NE to 30 m" (", shadows still" with --wind-shadows off;
// ", direction assumed" without a climate row), "wind off", "wind as V3D-13".
[[nodiscard]] std::string wind_status_text(const WindStatus& s);
struct MistStatus {
    bool as_v3d13 = false;
    bool on = true;
    MistWeight head;
};
// "mist 0.80 (bog)", "mist none", "mist off", "mist as V3D-13".
[[nodiscard]] std::string mist_status_text(const MistStatus& s);
[[nodiscard]] inline int mist_quarter(int m) noexcept { return m / 250; }

}  // namespace unmapped::terrain
