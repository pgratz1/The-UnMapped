#pragma once

// Ground relief in Terrain3D's shader (spec V3D-13 4.9, r13): a mid-scale
// normal field between the ground textures' own repeat and the mesh's
// vertices, sampled twice in world space at two scales, with a strength per
// ground texture, a slope gate, a fade by pixel footprint and a slight
// darkening of hollows; and the fine normal strength (Terrain3D's
// per-texture normal_depth) per texture slot.
//
// Plain C++, no Godot types: the texture's texels, the tables, the GLSL text
// (inserted by patch_rock_shader, rock_shader.hpp, with its own mark) and the
// option's texts. TerrainPreview (terrain_preview_textures.cpp) uploads the
// texture and sets the normal depths. Rendering only: nothing here reaches
// the mesh, the maps or any buffer that is hashed.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace unmapped::terrain {

// Marks the insertion (twice: functions and pixel code).
inline constexpr std::string_view GROUND_RELIEF_MARK = "// UNMAPPED V3D-13 ground relief";
inline constexpr std::string_view GROUND_RELIEF_PARAM = "unm_gr_tex";

// The field's texture: RGBA8, GROUND_RELIEF_SIZE square, GROUND_RELIEF_CELLS
// noise cells a side, tileable. R, G: the height's gradient per cell (root
// mean square length 1), encoded (v / GROUND_RELIEF_GRAD_RANGE + 1) * 127.5;
// B: the cavity (height minus its blur, unit deviation), encoded with
// GROUND_RELIEF_CAVITY_RANGE; A: the height, encoded like B.
inline constexpr int GROUND_RELIEF_SIZE = 512;
inline constexpr int GROUND_RELIEF_CELLS = 16;
inline constexpr double GROUND_RELIEF_GRAD_RANGE = 3.0;
inline constexpr double GROUND_RELIEF_CAVITY_RANGE = 2.5;
[[nodiscard]] std::vector<std::uint8_t> ground_relief_texels();

// The two fields (A: bumps and hollows; B: swells and low ridges): metres a
// noise cell, the turn (degrees), the RMS slope (tan) at full strength, the
// footprint fade (metres a pixel, from, to) and the hollows' share of the
// darkening.
inline constexpr float RELIEF_WAVELENGTH_M[2] = {5.9f, 25.3f};
inline constexpr float RELIEF_TURN_DEG[2] = {37.0f, -71.0f};
inline constexpr float RELIEF_SLOPE[2] = {0.32f, 0.20f};
inline constexpr float RELIEF_FADE_A[2] = {1.2f, 2.4f};
inline constexpr float RELIEF_FADE_B[2] = {5.0f, 12.0f};
inline constexpr float RELIEF_OCC[2] = {0.6f, 0.4f};
// The darkening of hollows: albedo and ambient occlusion per unit occ.
inline constexpr float RELIEF_OCC_ALBEDO = 0.12f;
inline constexpr float RELIEF_OCC_AO = 0.30f;
// The slope gate on the drawn normal's y (full above .y, none below .x).
inline constexpr float RELIEF_SLOPE_GATE[2] = {0.55f, 0.80f};

// The strength by texture id (Terrain3D's 32 ids), per mille.
inline constexpr int RELIEF_ID_COUNT = 32;
[[nodiscard]] int relief_strength_pm(int id) noexcept;
// Terrain3D's normal_depth of texture slot id with the relief on (1.0 with it off).
[[nodiscard]] float ground_normal_depth(int id) noexcept;

[[nodiscard]] std::string ground_relief_functions(std::uint64_t seed);
[[nodiscard]] std::string ground_relief_pixel_code();

inline constexpr const char* GROUND_RELIEF_ON_STATUS = "ground relief: on";
inline constexpr const char* GROUND_RELIEF_OFF_STATUS = "ground relief: off";
[[nodiscard]] std::string ground_relief_refusal(std::string_view v);

}  // namespace unmapped::terrain
