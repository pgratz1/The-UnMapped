#pragma once

// Steep faces and summit crests in Terrain3D's shader (spec V3D-13 20, r20).
//
// 1. The steep path. Terrain3D v1.1.0 projects a texture onto a vertical
//    plane (one of eight directions) when the normal it uses has y at most
//    sqrt(0.5), else top-down; it decides per control vertex, from that
//    vertex's one-sided normal (the heights at +x and +z only). On a narrow
//    steep face (a riser, a crest's flank, a coarse far triangle) half of
//    the face's vertices see the flat ground beyond it and draw it top-down:
//    the texture, snow included, runs down the face in parallel stripes.
//    The patch decides per pixel from the face actually drawn (the cross of
//    the screen derivatives of the vertex position: right at every distance
//    tier, since it is the mesh's own triangle) and dithers between the
//    top-down and the side projection over a narrow band of slopes, so
//    neither is used where it stretches the texture by more than
//    STEEP_MAX_STRETCH.
// 2. Crest rounding. Summits and ridge crests of the mountain frame are
//    lit with a normal bent toward that of the ground smoothed over about
//    50 m (a coarse texture made at load, crest_texels in alpine.hpp), so a
//    tent-like peak reads rounder; the drawn mesh, the silhouette and every
//    height reader are unchanged.
//
// Plain C++, no Godot types: the GLSL text and the patch. TerrainPreview
// (terrain_preview_textures.cpp) applies it after patch_rock_shader;
// gdext/tests/steep_shader_test.cpp (U274, U275) checks it. Rendering only.

#include <string>
#include <string_view>

#include "terrain/rock_shader.hpp"

namespace unmapped::terrain {

inline constexpr std::string_view STEEP_MARK = "// UNMAPPED V3D-13 r20 steep projection";
inline constexpr std::string_view CREST_MARK = "// UNMAPPED V3D-13 r20 crest rounding";
inline constexpr std::string_view CREST_PARAM = "unm_crest_tex";
inline constexpr std::string_view CREST_MAP_PARAM = "unm_crest_map";

// The side projection's share by the drawn face's normal y: 0 from
// STEEP_SIDE_NY[1] (40.5 degrees) up, 1 from STEEP_SIDE_NY[0] (47.2 degrees)
// down, smoothstep between; a pixel takes the side projection where the
// share exceeds its screen dither. Terrain3D's own switch was a step at 0.7071.
inline constexpr float STEEP_SIDE_NY[2] = {0.68f, 0.76f};
// Terrain3D snaps the side projection's direction to 45 degree steps, so it
// meets a face up to 22.5 degrees off.
inline constexpr float STEEP_SNAP_COS = 0.92388f;  // cos 22.5 degrees
// The bound U274 checks: wherever a projection can be taken, it stretches
// the texture along the face by at most this.
inline constexpr float STEEP_MAX_STRETCH = 1.75f;

[[nodiscard]] float steep_side_share(float ny) noexcept;
// The stretch of each projection on a face of normal y ny (top-down 1/ny;
// side 1/(sin of the slope x cos 22.5 degrees)).
[[nodiscard]] float top_stretch(float ny) noexcept;
[[nodiscard]] float side_stretch(float ny) noexcept;

// The crest normal's strength at a weight of 1 (the texture's blue).
inline constexpr float CREST_STRENGTH = 0.75f;

struct SteepShaderParams {
    bool steep = true;   // the steep path (needs Terrain3D's projection on)
    bool crest = false;  // crest rounding (needs the crest texture)
};

// Applies the insertions to a shader Terrain3D generated (patched by
// patch_rock_shader or not). Every anchor must be found exactly once, else
// nothing is changed and `missing` names it.
[[nodiscard]] RockShaderPatch patch_steep_shader(std::string_view code, const SteepShaderParams& p);

[[nodiscard]] std::string steep_shader_functions();
[[nodiscard]] std::string crest_shader_functions();
[[nodiscard]] std::string crest_pixel_code();

inline constexpr const char* STEEP_ON_STATUS = "steep faces: per pixel, blended";
inline constexpr const char* STEEP_OFF_STATUS = "steep faces: Terrain3D";

}  // namespace unmapped::terrain
