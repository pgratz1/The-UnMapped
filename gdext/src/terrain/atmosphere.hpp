#pragma once

// Spec V3D-14 (atmosphere), part 1: the sky state and day and night. Plain
// C++ (no Godot types), so the unit tests (gdext-terrain-tests, U305 to
// U307, U317, U318) link it without Godot. The scene side is
// terrain_preview_atmosphere.cpp.
//
// The sun's direction and the light table are doubles (V3D-14 R2): they
// drive rendering only, nothing reaches a world file.

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace unmapped::terrain {

// --- 5.1 Time of day ---------------------------------------------------------------------

// Integer minutes of local solar time in [0, 1440).
struct TimePreset {
    const char* name;
    int minutes;
};
inline constexpr std::array<TimePreset, 7> TIME_PRESETS = {{
    {"dawn", 6 * 60},
    {"morning", 9 * 60},
    {"noon", 12 * 60},
    {"afternoon", 13 * 60 + 32},
    {"dusk", 18 * 60},
    {"twilight", 18 * 60 + 50},
    {"night", 23 * 60},
}};
inline constexpr int TIME_DEFAULT_MINUTES = 13 * 60 + 32;  // afternoon (Q-V3D-14-2)
inline constexpr const char* TIME_REFUSAL =
    ": HH:MM (00:00 to 23:59) or dawn, morning, noon, afternoon, dusk, twilight, night";  // "--time <v>" + this

// "HH:MM" (two digits each, 00:00 to 23:59) or a preset name; else nullopt.
[[nodiscard]] std::optional<int> parse_time(std::string_view text);
// "13:32".
[[nodiscard]] std::string time_text(int minutes);
// The preset's name at exactly these minutes, or nullptr.
[[nodiscard]] const char* time_preset_name(int minutes) noexcept;
// Key Y and the left X: the next preset in cycle order (from a non-preset
// time the next preset later in the day; after night, dawn); dir < 0 the
// previous one (from a non-preset time the previous preset earlier in the
// day; before dawn, night).
[[nodiscard]] int time_step(int minutes, int dir) noexcept;

// --- 5.2 Sun and moon direction ----------------------------------------------------------

inline constexpr double SUN_LAT_DEG = 52.0;
inline constexpr double SUN_DECL_DEG = 4.5;

struct SunAngles {
    double azimuth_deg = 0.0;    // 0 north, clockwise, [0, 360)
    double elevation_deg = 0.0;  // above the horizon, negative below
};
// 5.2's formulas at t minutes.
[[nodiscard]] SunAngles sun_angles(int minutes) noexcept;
// As built (r4): the angles the viewer uses. At 13:32 (the afternoon
// preset, 210.0/38.8 by the formula) exactly V3D-07's 210/39, so the
// default draws today's picture; every other time the formula's angles.
inline constexpr double SUN7_AZIMUTH = 210.0;
inline constexpr double SUN7_ELEVATION = 39.0;
[[nodiscard]] SunAngles sun_angles_shown(int minutes) noexcept;
// The direction the sunlight travels (the Sun light's -Z axis) in the
// viewer's frame (-Z north, +X east, +Y up), as V3D-07's sun_direction:
// (-cos e sin A, -sin e, cos e cos A), of sun_angles(t). The unit vector
// toward the sun is its negation; the moon's light travels opposite
// (moon_direction = -sun_direction: a full moon opposite the sun).
[[nodiscard]] std::array<double, 3> sun_direction(int minutes) noexcept;
[[nodiscard]] std::array<double, 3> moon_direction(int minutes) noexcept;
[[nodiscard]] std::array<double, 3> light_direction(const SunAngles& a) noexcept;
// Sunrise and sunset at H0 = acos(-tan phi tan delta), in minutes (doubles).
[[nodiscard]] double sunrise_minutes() noexcept;
[[nodiscard]] double sunset_minutes() noexcept;

// --- 5.3 Light table -----------------------------------------------------------------------

using Rgb = std::array<double, 3>;  // sRGB
struct LightRow {
    double elevation_deg = 0.0;
    double sun_energy = 0.0;
    Rgb sun_colour{};
    double ambient_energy = 0.0;
    Rgb ambient_colour{};
    Rgb zenith{};
    Rgb horizon{};  // = the fog colour
};
// Godot 4.7.2's ProceduralSkyMaterial top colour (W90, read from the
// engine's shader text): the 39 and 60 rows' zenith.
inline constexpr Rgb PROCEDURAL_SKY_TOP = {0.385, 0.454, 0.55};
// The rows of 5.3 as tuned on pictures (the revision note r4 lists the
// changes from r3's starting values). The 39 row is V3D-07 9.1's light and
// V3D-08's SKY_HORIZON_RGB, unchanged.
extern const std::array<LightRow, 8> LIGHT_TABLE;
// Linear in e between rows; the -18 row below -18, the 60 row above 60;
// exactly a row at its e.
[[nodiscard]] LightRow light_at(double elevation_deg) noexcept;
inline constexpr double AMBIENT_FLOOR = 0.22;  // 13 invariant 7

// --- 5.4, 5.5 The sky state ------------------------------------------------------------------

inline constexpr Rgb MOON_COLOUR = {0.62, 0.70, 0.92};
inline constexpr double MOON_ENERGY = 0.30;  // r4: 0.10 left the night unreadable, 0.45; r10: 0.30 (6.16)
inline constexpr double SUN_HIDDEN_BELOW_DEG = -6.0;
inline constexpr double SUN_CASTS_ABOVE_DEG = -2.0;
inline constexpr double MOON_SKY_ABOVE_DEG = -2.0;
inline constexpr double STAR_FADE_START_DEG = -6.0;  // stars from 0 at -6 to full at -12
inline constexpr double STAR_FADE_FULL_DEG = -12.0;
inline constexpr double GLOW_TOP_DEG = 20.0;         // the warm glow: (1 - e/20) on [0, 20]

[[nodiscard]] double smoothstep01(double edge0, double edge1, double x) noexcept;

struct SkyState {
    int minutes = TIME_DEFAULT_MINUTES;
    SunAngles sun;          // sun_angles_shown
    SunAngles moon;         // opposite the sun
    LightRow light;         // light_at(sun elevation)
    bool sun_visible = true;  // e >= -6
    bool sun_casts = true;    // e > -2; else the moon casts (R7)
    double moon_energy = 0.0; // MOON_ENERGY x smoothstep(0, 10, moon e)
    bool moon_visible = false;  // moon_energy > 0
    double moon_disc = 0.0;   // the moon disc's brightness in the sky (0 when below -2)
    double stars = 0.0;       // 0 to 1
    double glow = 0.0;        // the warm glow's weight
    double sun_disc = 0.0;    // the sun disc's brightness (0 below -1)
    // true when the state is V3D-13's (the default afternoon): the sky
    // draws Godot's procedural formula as before, bit for bit.
    bool v3d13_sky = true;
};
[[nodiscard]] SkyState sky_state(int minutes);

// The sea's colour below the horizon and in the far fog follows the light:
// the share of daylight min(1, (sun + ambient/2) / (0.83 + 0.8/2)); exactly 1
// at 39 degrees and above.
[[nodiscard]] double sea_light_factor(const LightRow& row) noexcept;

// The sky shader (shader_type sky) that replaces the ProceduralSkyMaterial
// while the sky item is on. Its first branch (atm_on false) is Godot
// 4.7.2's ProceduralSkyMaterial shader as the engine generates it (no sky
// cover texture), so V3D-13's state draws the same sky; the second is 5.4's
// gradient, glow and clouds. After both, outside the radiance cubemap pass:
// the sun disc, the moon disc and the stars. No TIME and no POSITION, so the
// radiance updates only when a uniform or a light changes (W91).
[[nodiscard]] const char* atmosphere_sky_shader_code() noexcept;
// V3D-14 r7 (6.11): the low-lying fog and sky haze pass (a spatial shader).
[[nodiscard]] const char* low_fog_shader_code() noexcept;
// The sky material's parameters of 5.4 for a state (the check's T181
// compares them with the material's). Directions toward the body, unit.
struct SkyUniforms {
    bool atm_on = false;
    Rgb top{};      // sky_top_color (sRGB)
    Rgb horizon{};  // sky_horizon_color (sRGB)
    std::array<double, 3> sun_toward{};
    Rgb sun_colour{};       // sRGB
    double sun_sky = 0.0;   // the procedural glow's brightness (the sun's energy)
    double sun_disc = 0.0;
    double glow = 0.0;
    Rgb glow_colour{};
    std::array<double, 3> moon_toward{};
    double moon = 0.0;
    double stars = 0.0;
    // r5: clouds (view only: no shadows, no change to light or ambient).
    double cloud_cover = 0.0;      // share of the sky; CLOUD_COVER_FAIR, 0 with --clouds off
    double cloud_threshold = 1.0;  // cloud_threshold(cloud_cover)
    Rgb cloud_lit{};               // sRGB: the side toward the light
    Rgb cloud_shade{};             // sRGB: the thick and far side
    Rgb cloud_haze{};              // sRGB: the horizon colour they fade into
    std::array<double, 2> cloud_light{0.0, 1.0};  // horizontal unit (x, z) toward the light that lights them
};
inline constexpr double SUN_DISC_RADIUS_DEG = 0.55;
inline constexpr double MOON_DISC_RADIUS_DEG = 0.6;
inline constexpr double STAR_RADIUS_DEG = 0.035;  // VR; a flat window at least STAR_MIN_PIXELS
inline constexpr double STAR_MIN_PIXELS = 0.7;
inline constexpr int STAR_CELLS = 1024;          // per cube face
inline constexpr int STAR_PER_100K = 120;        // r4: 0.12 % of the cells hold a star (6 % was too dense)
inline constexpr double SUN_DISC_BRIGHTNESS = 3.0;
inline constexpr double MOON_DISC_BRIGHTNESS = 0.9;
inline constexpr double GLOW_STRENGTH = 0.85;
inline constexpr Rgb GLOW_COLOUR = {1.00, 0.62, 0.36};
// r5 (headset review of part 1): fair-weather clouds, a light broken cover.
// The one value part 4's weather table drives (8.2's cover column).
inline constexpr double CLOUD_COVER_FAIR = 0.30;
// The noise threshold whose share of the sky above it is the cover (the
// shader's three octaves, measured on 2.6 million samples; linear between
// the measured points); 1 (no cloud) at cover 0.
[[nodiscard]] double cloud_threshold(double cover) noexcept;
[[nodiscard]] SkyUniforms sky_uniforms(const SkyState& s, bool stars_on, bool clouds_on);

// --- 10.1 Options ---------------------------------------------------------------------------

struct LookV3d13 {
    bool sky = false;
    bool time = false;
    bool moods = false;
    bool wind = false;
    bool mist = false;  // r11 (7.5)
    bool weather = false;
    [[nodiscard]] bool all() const noexcept { return sky && time && moods && wind && mist && weather; }
    [[nodiscard]] bool any() const noexcept { return sky || time || moods || wind || mist || weather; }
};
// "all", or a comma list of sky, time, moods, wind, mist, weather (repeats
// allowed): those items true.
[[nodiscard]] std::optional<LookV3d13> parse_look_v3d13(std::string_view list);
inline constexpr const char* LOOK_V3D13_REFUSAL = ": all, or a comma list of sky, time, moods, wind, mist, weather";
// --stars and --clouds: rock_relief.hpp's parse_on_off and perf.hpp's ON_OFF_REFUSAL.
// UNMAPPED_ATMOSPHERE=off is --look-v3d13 all.
[[nodiscard]] bool atmosphere_env_off(std::string_view value) noexcept;

// --- r5: the directional shadow filter -------------------------------------------------------

// --shadow-filter auto|soft|hard. Godot's soft filter turns its sample disc by
// a hash of the screen pixel: still with a still camera, but fixed to the
// screen, so in the headset it slides over the ground with the head and
// differs between the eyes (sparkle). r5 made auto hard in stereo; 6.13
// (r8) found the cause of the remaining noise in Godot's float fit far from
// the origin, whose grid jitter the hard filter shows at full contrast: with
// the vr quality's finer first split (texels 4 times smaller, so the soft
// disc and its screen pattern 4 times narrower) auto is the project's soft
// filter everywhere again; `stereo` no longer changes the choice.
enum class ShadowFilter { automatic, soft, hard };
[[nodiscard]] std::optional<ShadowFilter> parse_shadow_filter(std::string_view text) noexcept;
inline constexpr const char* SHADOW_FILTER_REFUSAL = ": auto, soft or hard";
// The filter to set: true hard, false soft; nullopt leaves the project's
// setting alone (auto in a flat window).
[[nodiscard]] std::optional<bool> shadow_filter_hard(ShadowFilter f, bool stereo) noexcept;

// --- 10.4 Status line (part 1's items) ------------------------------------------------------

struct AtmosphereStatus {
    LookV3d13 look;
    int minutes = TIME_DEFAULT_MINUTES;
    bool light_v3d06 = false;  // key L at V3D-06's light: time does not move the sun
    bool fog_on = true;
    double fog_end_m = 16000.0;
    std::string moods;  // part 2: moods.hpp's mood_status_text, before the fog (empty: none)
    std::string wind_mist;  // part 3 (r11): "wind ..., mist ..." after the time (empty: none)
    std::string weather;    // part 4 (r17): "weather ..." after the time, before the wind (empty: none)
};
// "atmosphere: time 13:32 (afternoon, sun 210/39); fog depth to 16000 m",
// "atmosphere: V3D-13 (--look-v3d13 all)", and with --look-v3d13 time
// "atmosphere: time 13:32 as V3D-13 (--look-v3d13 time); ...".
[[nodiscard]] std::string atmosphere_status_line(const AtmosphereStatus& s);

// --- 10.3 VR: left X steps the time ------------------------------------------------------------
// (vr_move.hpp's VrInput::x_left, VrState::x_was, VrEvents::time_step.)

// --- r10 (6.16): plants that glowed against their surroundings ---------------------------
// Foliage specular (the leaf and impostor shaders), 0.3 before r10. With the
// crown normals bent up (up_bend) and flipped toward the viewer, a crown seen
// against a low light shows its normals at grazing view and catches Godot's
// GGX lobe and Fresnel f90 (16.5 x F0): a pine in front of the moon read
// frosted white. 0.1 lowers F0 and f90 by 9.
inline constexpr double FOLIAGE_SPECULAR = 0.1;
// Ground cover: the kind's tint maps its atlas's mean onto the ground colour,
// so a texel far above that mean (lp_tall_grass, c7: pale seed heads 3 to
// 3.5 times its mean luminance on 9 % of its texels) lands at 3 to 4 times
// the ground's albedo. Per kind, the cap on a texel's luminance as a multiple
// of the atlas's mean luminance; 0 = none (every other kind: under 1 % of
// texels above 3 times).
inline constexpr std::array<double, 12> COVER_LUMA_CAP = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.8, 0.0, 0.0, 0.0, 0.0};
// The cap in texture units (linear luminance) for kind c with the atlas mean
// (linear RGB); 0 when the kind has none or the kind is out of range.
[[nodiscard]] double cover_luma_cap(int kind, const std::array<double, 3>& mean_lin) noexcept;

}  // namespace unmapped::terrain
