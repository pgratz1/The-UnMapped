#pragma once

// The look pass of the 3D terrain preview (spec V3D-04 sections 5, 8, 9).
//
// Plain C++, no Godot types: which items are drawn with V3D-04's look
// (`Look`, the option --look-v3d03), the light's constants for both looks,
// the sun's direction and the start of --at-peak. TerrainPreview applies
// them to the scene; the unit tests (gdext/tests/look_test.cpp) use this
// file without Godot.
//
// sun_direction uses floating point and std::sin and std::cos: rendering
// only, compared with tolerances and never hashed (spec 13).

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

struct GroundCells;

// true = the V3D-04 look of that item; false = V3D-03's (section 9).
struct Look {
    bool rock = true;
    bool light = true;
    bool snow = true;
    bool shrubs = true;
    bool sea = true;
};

// `all`, or a comma list of rock, light, snow, shrubs, sea (repeats
// allowed): those items false. Anything else: std::nullopt.
[[nodiscard]] std::optional<Look> parse_look_v3d03(std::string_view list);

// The items drawn as in V3D-03, in the order rock, light, snow, shrubs,
// sea, joined by ", "; empty when none is.
[[nodiscard]] std::string restored_items(const Look& look);

// Section 5: the light of V3D-04 ...
inline constexpr float SUN_AZIMUTH_DEG = 210.0f;  // the sun's position, clockwise from north
inline constexpr float SUN_ELEVATION_DEG = 45.0f;
inline constexpr float SUN_ENERGY = 0.75f;
inline constexpr float AMBIENT_SKY_CONTRIBUTION = 0.4f;
inline constexpr std::array<float, 3> AMBIENT_RGB = {0.70f, 0.74f, 0.82f};  // sRGB
inline constexpr float AMBIENT_ENERGY = 0.8f;
// ... and V3D-03's (the scene file's values).
inline constexpr float V3D03_SUN_AZIMUTH_DEG = 315.0f;
inline constexpr float V3D03_SUN_ELEVATION_DEG = 40.0f;
inline constexpr float V3D03_SUN_ENERGY = 1.0f;
inline constexpr float V3D03_AMBIENT_SKY_CONTRIBUTION = 1.0f;
inline constexpr std::array<float, 3> V3D03_AMBIENT_RGB = {0.0f, 0.0f, 0.0f};
inline constexpr float V3D03_AMBIENT_ENERGY = 1.0f;

// --- V3D-07 9: the lighting pass and the texture items ---------------------------------

// true = the V3D-07 item; false = V3D-06's (--look-v3d06).
struct Look7 {
    bool light = true;
    bool shadows = true;
    bool ao = true;
    bool macro = true;
    bool projection = true;
};

// `all`, or a comma list of light, shadows, ao, macro, projection (repeats
// allowed): those items false. Anything else: std::nullopt.
[[nodiscard]] std::optional<Look7> parse_look_v3d06(std::string_view list);
// The items drawn as in V3D-06, in the order light, shadows, ao, macro,
// projection, joined by ", "; empty when none is.
[[nodiscard]] std::string restored_items_v3d06(const Look7& look);
inline constexpr const char* LOOK_V3D06_REFUSAL = ": all, or a comma list of light, shadows, ao, macro, projection";

// --- V3D-08 9.1: real models, ground cover and vegetation shadows -----------------------

// true = the V3D-08 item; false = V3D-07's (--look-v3d07).
struct Look8 {
    bool models = true;
    bool cover = true;
    bool veg_shadows = true;
    bool fog = true;    // second tuning round: the distance fog
    bool grade = true;  // second tuning round: the muted colour grade
};

// V3D-08 second tuning round (Paul, 2026-11-29). The distance fog: depth fog
// in the sky's horizon colour from FOG8_BEGIN to FOG8_END, at most
// FOG8_DENSITY of the picture, with curve FOG8_CURVE (slow near, faster far).
inline constexpr float FOG8_BEGIN = 400.0f;
inline constexpr float FOG8_END = 16000.0f;
inline constexpr float FOG8_DENSITY = 0.75f;
inline constexpr float FOG8_CURVE = 1.1f;
// The sky's horizon colour (Godot's ProceduralSkyMaterial default, the
// preview's sky), the fog's colour.
inline constexpr std::array<float, 3> SKY_HORIZON_RGB = {0.6463f, 0.6558f, 0.6708f};
// The colour grade: the Environment's adjustment, one place for the whole
// picture (ground, grass, foliage, sea and sky): saturation and contrast.
inline constexpr float GRADE_SATURATION = 0.62f;
inline constexpr float GRADE_CONTRAST = 1.04f;
inline constexpr float GRADE_BRIGHTNESS = 0.98f;

// `all`, or a comma list of models, cover, veg-shadows, fog, grade (repeats allowed):
// those items false. Anything else: std::nullopt.
[[nodiscard]] std::optional<Look8> parse_look_v3d07(std::string_view list);
// The items drawn as in V3D-07, in the order models, cover, veg-shadows,
// joined by ", "; empty when none is.
[[nodiscard]] std::string restored_items_v3d07(const Look8& look);
inline constexpr const char* LOOK_V3D07_REFUSAL = ": all, or a comma list of models, cover, veg-shadows, fog, grade";

// Spec 30 and 1.05; 39 and 0.83 in the tuning round of 2026-11-28 (Paul: at
// 30 the foothills lie in the ranges' cast shadow). Energy keeps flat ground
// at 0.525 of direct light (0.83 sin 39 = 0.522), as at 30 degrees.
inline constexpr float SUN7_ELEVATION_DEG = 39.0f;
inline constexpr float SUN7_ENERGY = 0.83f;
inline constexpr float SHADOW_MAX_DISTANCE = 1500.0f;
inline constexpr std::array<float, 3> SHADOW_SPLITS = {0.1f, 0.2f, 0.5f};
inline constexpr float SHADOW_NORMAL_BIAS = 2.0f;
// V3D-09 tuning round: the sun's shadow opacity with V3D-09's woods (1.0,
// Godot's default, with --look-v3d08 species): the floor under a closed
// canopy was near black; 0.85 lifts every cast shadow by 15 % of the direct
// light and leaves lit ground unchanged. Tune 2 (Paul: the forest floor
// under canopy still too dark): 0.85 -> 0.70.
inline constexpr float SHADOW_OPACITY9 = 0.70f;
inline constexpr float SSAO_RADIUS = 3.0f;
inline constexpr float SSAO_INTENSITY = 1.5f;
inline constexpr float SSAO_POWER = 1.5f;
inline constexpr float SSAO_DETAIL = 0.5f;
inline constexpr float SSAO_HORIZON = 0.06f;
inline constexpr float SSAO_SHARPNESS = 0.98f;
inline constexpr float SSAO_LIGHT_AFFECT = 0.0f;

// The direction the light travels (the light's -Z axis), X east, Y up,
// Z south: (-cos e sin A, -sin e, cos e cos A).
[[nodiscard]] std::array<float, 3> sun_direction(float azimuth_deg, float elevation_deg);

// V3D-13 13x (Paul's headset run of 2026-12-10: far trees "a little off in
// color in the distance, maybe make them a little bit darker"): a constant
// per class only centres the card-to-model ratio; seen against the sun the
// cards still drew 1.08 (dead) and 1.12 (conifers) times their models, from
// the side 0.93. The class shader dims a card by IMPOSTOR_BACKLIT_DIM times
// the cosine between the horizontal view direction to it and the
// horizontal direction toward the sun (unmapped_sun_toward, minus
// sun_direction), 0 from the side and behind: card_backlit_factor, the
// class shader's term for a card at (dx, dz) from the camera.
inline constexpr float IMPOSTOR_BACKLIT_DIM = 0.15f;
[[nodiscard]] float card_backlit_factor(float dx, float dz, const std::array<float, 3>& sun_toward) noexcept;

// Section 8: the start of --at-peak. The land cell (types 1 to 10, not
// painted) of largest elevation, ties to the smaller row then column; the
// camera cell (x, min(n - 1, y + 125)), 2,000 m south. No land (or no
// ground cells): the centre for both, found false.
struct PeakView {
    int x = 0;
    int y = 0;
    int cam_x = 0;
    int cam_y = 0;
    bool found = false;
};

inline constexpr int PEAK_VIEW_ROWS = 125;

[[nodiscard]] PeakView peak_view(const Layout& layout, std::span<const std::int16_t> elevation, const GroundCells& cells);


// --- V3D-09 9: --look-v3d08, --corruption, the start options --------------------------

// true = the V3D-09 item; false = V3D-08's (--look-v3d08).
struct Look9 {
    bool species = true;     // V3D-08's slots and species_draw_at
    bool cover = true;       // c0 to c5 only
    bool corruption = true;  // no corruption at all
    bool far = true;         // the eight far ids of V3D-08
};
// `all`, or a comma list of species, cover, corruption, far (repeats
// allowed): those items false. Anything else: std::nullopt.
[[nodiscard]] std::optional<Look9> parse_look_v3d08(std::string_view list);
// The items drawn as in V3D-08, in the order species, cover, corruption,
// far, joined by ", "; empty when none is.
[[nodiscard]] std::string restored_items_v3d08(const Look9& look);
inline constexpr const char* LOOK_V3D08_REFUSAL = ": all, or a comma list of species, cover, corruption, far";
// 9: --look-v3d07 all implies --look-v3d08 all (the look after both options).
[[nodiscard]] Look9 look9_after(const Look9& look9, const Look8& look8) noexcept;
// --corruption on|off.
[[nodiscard]] std::optional<bool> parse_corruption(std::string_view v);
inline constexpr const char* CORRUPTION_REFUSAL = ": on or off";  // "--corruption <v>" + this
// 9: the refusal of a combination of start options, or empty: --at-wood and
// --at-corruption with each other or with --at, --at-forest, --at-marker.
[[nodiscard]] std::string start_options_refusal(bool at, bool at_forest, bool at_marker, bool at_wood, bool at_corruption);

}  // namespace unmapped::terrain
