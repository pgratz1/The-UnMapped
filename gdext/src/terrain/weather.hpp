#pragma once

// Spec V3D-14 (atmosphere), part 4: weather (8, r17). Plain C++ (no Godot
// types), part of unmapped_terrain_core, so the unit tests (U460 to U467)
// link it without Godot. The scene side is terrain_preview_weather.cpp.
//
// The choice (8.1), the snow share (8.3), the drop lists and the canopy
// factor (8.4) and the lightning schedule (8.5) are integers (R2); the
// weather table's factors and the drop's place on its column are doubles
// that drive rendering only. Nothing reaches a world file.

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/atmosphere.hpp"
#include "terrain/motes.hpp"

namespace unmapped::terrain {

struct MoodBase;

// --- 8.1, 8.2 Kinds and their values ----------------------------------------------------------

// The step order of Alt+U and the left trigger (r17: a spectrum).
// r19: snowstorm, a storm that falls as snow (Paul, 2026-12-18: "it could
// be heavier in a snowstorm"), last in the step order.
enum class Weather : int { clear = 0, light_clouds = 1, overcast = 2, rain = 3, storm = 4, snow = 5, snowstorm = 6 };
inline constexpr int WEATHER_COUNT = 7;
// r19: blizzard, the snowstorm's heavy, wind-driven snow.
enum class Precip : int { none = 0, rain = 1, heavy = 2, snow = 3, blizzard = 4 };

struct WeatherRow {
    const char* name;      // the option value: "light-clouds"
    const char* word;      // the status word: "light clouds"
    double sun;            // times the casting light's energy (sun and moon)
    double ambient;        // times the ambient energy
    double shadow_opacity; // times the casting light's shadow opacity
    double cloud_cover;    // the sky's cover (the moor mood adds to it)
    int fog_end;           // m: the base V_b of 6.5
    int fog_begin;         // m: B_b
    int wind_base_pm;      // B_w of 7.1
    int mist_pm;           // M_w of 7.5
    Precip precip;
    double grey;           // r17: the share by which sky, clouds and fog turn grey
    double sky;            // r17: the grey sky's brightness against the horizon's luma
    double saturation_drop;  // r17: off the grade's saturation
};
extern const std::array<WeatherRow, WEATHER_COUNT> WEATHER_TABLE;
[[nodiscard]] const WeatherRow& weather_row(Weather w) noexcept;
[[nodiscard]] const char* weather_name(Weather w) noexcept;
[[nodiscard]] const char* weather_word(Weather w) noexcept;
// --weather: -1 auto, else the kind's index; nullopt refused.
[[nodiscard]] std::optional<int> parse_weather(std::string_view text) noexcept;
inline constexpr const char* WEATHER_REFUSAL = ": auto, clear, light-clouds, overcast, rain, storm, snow, snowstorm";
// The next kind (dir > 0) or the previous one, wrapping.
[[nodiscard]] Weather weather_step(Weather w, int dir) noexcept;

// --- 8.1 auto ---------------------------------------------------------------------------------

inline constexpr std::uint64_t WEATHER_KEY = 0x7765617468657221ull;  // "weather!"
inline constexpr int WEATHER_KERNEL_M = 480;
// (clear, light clouds, overcast, rain, storm) per mille, per rainfall band
// (r19: storm under 10 % but in the wettest band, the fair kinds the most
// common below 1500 mm).
inline constexpr std::array<std::array<int, 5>, 4> WEATHER_SHARES = {{
    {450, 300, 180, 70, 0},
    {330, 280, 220, 130, 40},
    {220, 230, 250, 220, 80},
    {120, 150, 250, 330, 150},
}};
// u = (uint32(mix64(seed ^ WEATHER_KEY ^ (x << 16 | y))) * 1000) >> 32.
[[nodiscard]] int weather_u(std::uint64_t seed, int x, int y) noexcept;
// Band by r: < 500, 500 to 899, 900 to 1499, >= 1500.
[[nodiscard]] int rainfall_band(std::int64_t rain_mm) noexcept;
// The first kind whose cumulative share exceeds u; at T <= 0 (tenths of a
// degree) rain becomes snow and storm becomes snowstorm (r19).
[[nodiscard]] Weather weather_from_climate(int u, std::int64_t rain_mm, std::int64_t temp_tenths) noexcept;
// 6.2's kernel mean of a layer at cell (x, y): cells q with centre distance
// d = isqrt((16 dx)^2 + (16 dy)^2) < R, weight R - d, inside the map,
// sum w v / sum w truncating; nullopt when the layer is not n * n.
[[nodiscard]] std::optional<std::int64_t> layer_kernel_mean(std::span<const std::uint16_t> layer, int n, int x, int y, int radius_m);
[[nodiscard]] std::optional<std::int64_t> layer_kernel_mean(std::span<const std::int16_t> layer, int n, int x, int y, int radius_m);

// r19 (Paul's headset run of 2026-12-18: storm at every stop): the area
// whose weather a place takes. A cell of a land region (region id > 0)
// takes its region; the sea (id 0) and a world without a region layer
// take a block of WEATHER_BLOCK_CELLS x WEATHER_BLOCK_CELLS cells.
inline constexpr int WEATHER_BLOCK_CELLS = 64;  // 1,024 m
inline constexpr std::uint64_t WEATHER_REGION_TAG = 0x7265670000000000ull;  // "reg" in the top bytes
struct WeatherArea {
    bool region = false;
    int id = 0;          // the region id (region)
    int bx = 0, by = 0;  // the block (else)
};
[[nodiscard]] WeatherArea weather_area(std::span<const std::uint16_t> region, int n, int x, int y) noexcept;
// u of an area: a region's mix64(seed ^ WEATHER_KEY ^ WEATHER_REGION_TAG ^ id),
// a block's weather_u(seed, bx, by); both (uint32(h) * 1000) >> 32.
[[nodiscard]] int weather_area_u(std::uint64_t seed, const WeatherArea& a) noexcept;
// The sums of rainfall and temperature and the cell count per region id
// (index = id), one pass over the map; empty without the three layers.
struct WeatherRegionSums {
    std::vector<std::int64_t> rain, temp, cells;
};
[[nodiscard]] WeatherRegionSums weather_region_sums(std::span<const std::uint16_t> region, std::span<const std::uint16_t> rainfall,
                                                    std::span<const std::int16_t> temperature);
struct WeatherAuto {
    Weather kind = Weather::clear;
    bool layers = false;     // both climate layers present
    WeatherArea area;
    std::int64_t rain_mm = 0;      // the area's mean, truncating
    std::int64_t temp_tenths = 0;  // the area's mean, truncating toward zero
    int u = 0;
};
// The kind of the area holding cell (x, y): its u and the means of the
// two layers over its cells (a region from `sums`, a block over its cells
// inside the map).
[[nodiscard]] WeatherAuto weather_auto(std::uint64_t seed, int n, int x, int y, std::span<const std::uint16_t> rainfall,
                                       std::span<const std::int16_t> temperature, std::span<const std::uint16_t> region,
                                       const WeatherRegionSums& sums);
// "region 6" or "block 8 3".
[[nodiscard]] std::string weather_area_text(const WeatherArea& a);

// --- 8.2 applied --------------------------------------------------------------------------------

// The base of 6.5 under a weather: fog end and begin, the light factors, the
// cover (0 with clouds off), the grey of the fog and zenith colours, the
// saturation.
void weather_apply_base(MoodBase& b, const WeatherRow& w, bool clouds_on);
// The sky's uniforms under a weather (8.2 r17): the cover, the grey of the
// gradient and the clouds, the discs, glow and stars hidden by the grey.
void weather_apply_sky(SkyUniforms& u, const WeatherRow& w, bool clouds_on);
// A colour turned toward the grey of luma L by g.
[[nodiscard]] Rgb grey_toward(const Rgb& c, double L, double g) noexcept;
[[nodiscard]] double luma(const Rgb& c) noexcept;

// --- 8.3 Snow high up -----------------------------------------------------------------------------

// The temperature layer bilinear at a head position (mm in the viewer's
// frame; 6.3's cell and weights), tenths of a degree, truncating; nullopt
// without the layer.
[[nodiscard]] std::optional<std::int64_t> temperature_at(std::span<const std::int16_t> layer, int n, std::int64_t x_mm, std::int64_t z_mm);
// sigma per mille: T_h = T - 6.5 C per km above the drawn ground (tenths:
// above_mm * 65 / 1,000,000, truncating; 0 below ground); clamp((10 - T_h) * 50, 0, 1000).
[[nodiscard]] int snow_share_pm(std::int64_t temp_tenths, std::int64_t above_mm) noexcept;

// --- 8.4 Precipitation (r17: keyed drops on the stage clock) --------------------------------------

inline constexpr std::uint64_t RAIN_KEY = 0x7261696E64726F70ull;  // "raindrop"
inline constexpr std::uint64_t SNOW_KEY = 0x736E6F77666C616Bull;  // "snowflak"
inline constexpr int PRECIP_REACH_CELLS = 2;    // 5 x 5 cells: 80 x 80 m
inline constexpr int RAIN_PER_CELL = 240;        // 6,000 over 25 cells
inline constexpr int STORM_PER_CELL = 480;       // 12,000
inline constexpr int SNOW_PER_CELL = 400;        // 10,000 (r18: 200 read as a few dots)
inline constexpr double PRECIP_COLUMN_M = 16.0;  // from the ground up
inline constexpr double RAIN_SPEED_MPS = 7.0;
inline constexpr double RAIN_SLANT_MPS = 3.0;    // times s / 1000 along the wind
inline constexpr double SNOW_SPEED_MPS = 0.9;
inline constexpr double SNOW_DRIFT_MPS = 1.5;
// r19: the snowstorm's snow (Precip::blizzard, and the snow share of a
// storm at height): five times the drops, larger flakes, falling faster
// and driven harder (tuned on pictures: 1000 a cell with 40 mm flakes read
// as a few more dots than plain snow).
inline constexpr int BLIZZARD_PER_CELL = 2000;
inline constexpr double BLIZZARD_SIZE_M = 0.06;
inline constexpr double BLIZZARD_SPEED_MPS = 2.0;
inline constexpr double BLIZZARD_DRIFT_MPS = 3.5;
inline constexpr double SNOW_WOBBLE_M = 0.3;
inline constexpr double RAIN_WIDTH_M = 0.012;
inline constexpr double RAIN_LENGTH_M = 0.5;
inline constexpr double RAIN_ALPHA = 0.25;
inline constexpr double SNOW_SIZE_M = 0.04;
inline constexpr double SNOW_ALPHA = 0.85;
inline constexpr double RAIN_RADIUS_M = 40.0;
inline constexpr double RAIN_FADE_M = 12.0;
inline constexpr double SNOW_RADIUS_M = 28.0;
inline constexpr double SNOW_FADE_M = 8.0;
inline constexpr double PRECIP_NEAR_M = 0.3;
inline constexpr double PRECIP_MIN_PIXELS = 1.5;
inline constexpr double PRECIP_MIN_ANGLE_VR = 0.00066;  // rad: 1.5 pixels of the Quest 3 eye
inline constexpr double PRECIP_HIDE_ABOVE_M = 40.0;
inline constexpr int CANOPY_CUT_PM = 750;  // under W'_canopy 1000 a quarter still falls

// Drops per 16 m cell at the full amount; halved at quality vr (8.7).
[[nodiscard]] int precip_per_cell(Precip p, bool vr) noexcept;
// The canopy factor per mille: 1000 - CANOPY_CUT_PM * w / 1000.
[[nodiscard]] int precip_canopy_pm(int canopy_w) noexcept;
struct PrecipAmounts {
    int rain_pm = 0;  // the share of the rain system's drops drawn
    int snow_pm = 0;
    Precip rain_kind = Precip::none;  // rain or heavy
    int sigma_pm = 0;
    bool snow_heavy = false;  // r19: storm or snowstorm: the snow falls as a blizzard
};
// The amounts at the head: rain and storm (1000 - sigma) and sigma, snow
// and snowstorm sigma 1000; times the canopy factor; 0 when off or above the cut-off.
[[nodiscard]] PrecipAmounts precip_amounts(const WeatherRow& w, int sigma_pm, int canopy_w, std::int64_t above_mm, bool on) noexcept;

struct Drop {
    std::int64_t x_mm = 0, z_mm = 0;  // its column, the viewer's frame
    float phase = 0.0f;      // [0, 1): where on the column at t 0
    float threshold = 0.0f;  // [0, 1): drawn when the amount is above it
    float wob_a = 0.0f, wob_b = 0.0f;  // [0, 1): the snow's wobble phases
};
// The drops of one cell: ids 0 to per_cell - 1 of anchor_key(key, cell, id).
void cell_drops(AnchorCell c, int n, std::uint64_t key, int per_cell, std::vector<Drop>& out);
// The cells round the head's anchor cell, row-major.
[[nodiscard]] std::vector<AnchorCell> precip_cells(AnchorCell head, int n);

// The shader's place of a drop at clock t (doubles; the shader does the
// same in float).
//
// r21 (V3D-14 8.4; Paul's headset run of 2026-12-19: snow "coming down and
// then shooting back up" over a ridge, and drops not reaching the ground):
// a drop lives T = column / speed seconds, f = fract(phase + t / T) of the
// way through its life. It ends at its own place (x_mm, z_mm) and starts
// upwind of it by the drift times T, so the ground under the head is reached
// by the drops of the cells round it, whatever the wind (before, it started
// there and drifted up to 28 m downwind: upwind of the head nothing reached
// the ground). Snow wobbles and flutters on top (the wobble at the moment
// each place is passed). Its height falls in a straight line, at a constant
// speed through one life, from its top to the surface at its end: top = the
// higher of that surface plus the column and every sampled surface along its
// path plus DROP_TOP_CLEAR_M; so it never rises within a life (r20 set it a
// column over the ground under its place: carried up a slope steeper than
// its fall it rose). It is hidden from the first path sample it has passed
// under the surface (it met a slope or a rock on its way) until its life
// ends, so it never comes out of the far side of a ridge or rock; between
// samples a drop under the surface is hidden by the depth test; the next
// life starts at its top and fades in. The surface is the height map's (precip_map_surface): the drawn ground
// or water, or a drawn rock's top.
//
// The drift a life takes is the one in force when it began (PrecipDrift):
// a change of the wind never moves a falling drop sideways or up.
inline constexpr int DROP_PATH_SAMPLES = 8;       // the path's surface samples, s = k / 8
inline constexpr double DROP_TOP_CLEAR_M = 0.5;   // the top over every sampled surface
inline constexpr double DROP_SURFACE_EPS_M = 0.02;
struct PrecipDrift {
    std::array<double, 2> a{0.0, 0.0};  // lives begun before t_switch
    std::array<double, 2> b{0.0, 0.0};  // lives begun from t_switch on
    double t_switch = -1.0e30;
    [[nodiscard]] std::array<double, 2> at(double life_start) const noexcept { return life_start < t_switch ? a : b; }
};
// The wind's new drift for the lives beginning from t on, taken only when
// every life begun before the last switch has ended (t >= t_switch + life);
// `reset` (a weather step, the first call) takes it at once.
void precip_drift_update(PrecipDrift& d, std::array<double, 2> target, double t, double life_s, bool reset) noexcept;
struct DropPlace {
    double x = 0.0, y = 0.0, z = 0.0;
    double fall = 0.0;  // f
    bool shown = true;  // r21: false from meeting the surface to the life's end
    double top = 0.0, end = 0.0;  // r21: the life's top and its end's surface
};
[[nodiscard]] DropPlace drop_place(const Drop& d, double ground_y, double t, double speed, std::array<double, 2> drift, bool snow) noexcept;
[[nodiscard]] DropPlace drop_place(const Drop& d, const std::function<double(double, double)>& surface, double t, double speed, std::array<double, 2> drift,
                                   bool snow);
[[nodiscard]] DropPlace drop_place(const Drop& d, const std::function<double(double, double)>& surface, double t, double speed, const PrecipDrift& drift,
                                   bool snow);

// r21 (8.4): the height map under the drops (built off the main thread):
// n x n texels `step` metres apart, texel (i, j) centred on (x0 + i step,
// z0 + j step); per texel the ground (the drawn ground, water or the sea;
// read bilinearly, as the shader's linear sampler does) and the top of a
// drawn rock where one covers the whole texel (read nearest; NO_ROCK where
// none: a texel a rock only partly covers stays the ground's, so a drop by a
// rock's side falls past it to the ground rather than ending in the air
// beside it, and is hidden by the rock where it passes into it).
inline constexpr float PRECIP_NO_ROCK = -1.0e4f;
struct PrecipMap {
    double x0 = 0.0, z0 = 0.0, step = 1.0;
    int n = 0;
    std::vector<float> rg;  // 2 per texel, row-major (j, i): ground, rock top
    float lo = 0.0f, hi = 0.0f;
};
struct PrecipTri {
    std::array<double, 3> a, b, c;
};
// ground(x, z) per texel centre; the rock tops from the triangles (their
// highest crossing of a vertical line), sampled at the texel's centre, edge
// midpoints and corners: a texel's rock top is the lowest of those nine, and
// none unless all nine meet a triangle.
[[nodiscard]] PrecipMap build_precip_map(double x0, double z0, double step, int n, const std::function<double(double, double)>& ground,
                                         std::span<const PrecipTri> tris);
// The surface the shader reads at (x, z): max(bilinear ground, nearest rock
// top), the texture's edge clamped.
[[nodiscard]] double precip_map_surface(const PrecipMap& m, double x, double z) noexcept;
// r20: a snow flake's quick flutter on top of the slow wobble (m).
inline constexpr double SNOW_FLUTTER_M = 0.04;
// The drift (m/s) of a system: the wind's unit direction times s / 1000
// times the slant (rain) or the drift (snow).
[[nodiscard]] std::array<double, 2> precip_drift(std::array<double, 2> dir, int strength_pm, bool snow, bool heavy = false) noexcept;
// r19: the snow system's drops per cell and fall speed (heavy: a blizzard).
[[nodiscard]] int snow_per_cell(bool heavy, bool vr) noexcept;
[[nodiscard]] double snow_speed(bool heavy) noexcept;

// --- 5.11 Cloud drift (r19) -----------------------------------------------------------------------

// The clouds' speed on their plane, m/s: 12 + 36 s / 1000 (r20; r19 8 + 24) (s the wind's
// strength per mille, clamped to 0 to 1000); 0 when the wind is off.
inline constexpr double CLOUD_SPEED_BASE_MPS = 12.0;  // r20: 1.5 times r19 (Paul: too slow)
inline constexpr double CLOUD_SPEED_WIND_MPS = 36.0;
[[nodiscard]] double cloud_speed_mps(int strength_pm, bool wind_on) noexcept;
// The offset (km on the cloud plane, the sky shader's units) summed over
// the stage clock: a step forward adds dir v (t - t0) / 1000; a clock that
// stands or is set back (or the first call) sets dir v t / 1000. So a change
// of speed changes how fast the clouds move, never where they are.
struct CloudDrift {
    bool set = false;
    double t = 0.0;
    std::array<double, 2> off{0.0, 0.0};
};
void cloud_drift_step(CloudDrift& d, double t, std::array<double, 2> dir, double speed_mps) noexcept;

// The rain and snow shaders (spatial; unmapped_wind_time and unmapped_camera only).
[[nodiscard]] const char* precip_shader_code() noexcept;

// --- 8.5 Lightning --------------------------------------------------------------------------------

inline constexpr std::uint64_t LIGHTNING_KEY = 0x6C696768746E696Eull;  // "lightnin"
inline constexpr double LIGHTNING_FIRST_S = 20.0;
inline constexpr int LIGHTNING_GAP_MIN_S = 45;
inline constexpr int LIGHTNING_GAP_SPAN = 76;   // 45 to 120 s
inline constexpr double FLASH_RISE_S = 0.15;
inline constexpr double FLASH_HOLD_S = 0.10;
inline constexpr double FLASH_FALL_S = 0.60;
inline constexpr double FLASH_AMBIENT_ADD = 0.35;
inline constexpr double FLASH_SKY_ADD = 0.30;
// The gap before flash k (k >= 1): 45 + mix64(seed ^ LIGHTNING_KEY ^ k) mod 76.
[[nodiscard]] int lightning_gap_s(std::uint64_t seed, std::uint64_t k) noexcept;
// t_k: t_0 = 20 s, t_k = t_{k-1} + gap(k).
[[nodiscard]] double lightning_time(std::uint64_t seed, std::uint64_t k) noexcept;
// The envelope (0 to 1) at clock t: the last flash at or before t, rise
// (smoothstep), hold, fall (smoothstep); 0 outside, and 0 when frozen.
[[nodiscard]] double lightning_envelope(std::uint64_t seed, double t, bool frozen) noexcept;

// --- 10.4 Status ------------------------------------------------------------------------------------

struct WeatherStatus {
    bool as_v3d13 = false;
    Weather kind = Weather::clear;
    bool from_auto = false;
    bool layers = false;
    std::int64_t rain_mm = 0;
    std::int64_t temp_tenths = 0;
    std::string area;  // r19: "region 6", shown with auto
    int sigma_pm = 0;  // shown with rain or storm when > 0
    bool precip_off = false;
    bool lightning_off = false;
};
// "weather rain (auto: 1130 mm, 6.4 C), snow 0.40 here"; "weather as V3D-13".
[[nodiscard]] std::string weather_status_text(const WeatherStatus& s);
// "6.4 C", "-0.5 C" from tenths.
[[nodiscard]] std::string tenths_c(std::int64_t tenths);

// --- 10.3 The left trigger ----------------------------------------------------------------------------

inline constexpr double TRIGGER_ON = 0.8;
inline constexpr double TRIGGER_OFF = 0.3;
// One frame: true on a step; armed follows the hysteresis. Unfocused: no
// step, the arming still follows (so a held trigger does not fire on focus).
[[nodiscard]] bool trigger_step(bool& armed, double value, bool focused) noexcept;

}  // namespace unmapped::terrain
