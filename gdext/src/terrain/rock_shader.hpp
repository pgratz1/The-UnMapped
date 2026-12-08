#pragma once

// Rock shading in Terrain3D's shader (spec V3D-13 4.8, r5): seams along the
// bedding, a crossing joint set and fine cracks, and (r9) a fissure network
// of block cells, on solid rock only.
//
// Plain C++, no Godot types: the GLSL text and the patch that inserts it
// into the shader Terrain3D generates. TerrainPreview
// (terrain_preview_textures.cpp) reads the generated code from an empty
// shader override, patches it here and sets it back; the unit tests
// (gdext/tests/rock_shader_test.cpp, U215) patch Terrain3D's main.glsl.
// Rendering only: nothing here reaches a buffer that is hashed.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace unmapped::terrain {

struct RockShaderParams {
    std::int64_t dip_pm = 141;  // the world's dip, tan per mille (4.3)
    std::int32_t dx = 1024;     // the dip direction x 1024 (DIR16)
    std::int32_t dz = 0;
    std::uint64_t seed = 0;     // offsets the noise per world
    // r7 (4.7): the blend sharpness of the rock ground kinds' textures (ids
    // 11, 15, 16, 17), mixed per pixel with Terrain3D's blend_sharpness by
    // the bilinear share of those ids; below 0: not patched.
    float kind_sharpness = -1.0f;
};

// Where the insertion goes: the helper functions before the first anchor,
// the per-pixel code before the second (both found exactly once).
inline constexpr std::string_view ROCK_SHADER_FN_ANCHOR = "void fragment()";
inline constexpr std::string_view ROCK_SHADER_ANCHOR = "vec3 normal_map = fma(normalize(mat.normal_rough.xzy)";
// Marks the insertion (T145 and U215 count it).
inline constexpr std::string_view ROCK_SHADER_MARK = "// UNMAPPED V3D-13 rock shading";
// r7: the three lines the kinds' sharpness replaces (each found exactly once):
// a field of Terrain3D's material struct, the struct's construction in
// fragment() and the sharpness in accumulate_material().
inline constexpr std::string_view ROCK_SHARP_STRUCT_ANCHOR = "float total_weight;";
inline constexpr std::string_view ROCK_SHARP_MAT_ANCHOR = "material mat = material(vec4(0.0), vec4(0.0), 0., 0., 0., 0.);";
inline constexpr std::string_view ROCK_SHARP_LINE_ANCHOR = "float sharpness = fma(60., blend_sharpness, 4.);";
inline constexpr std::string_view ROCK_SHARP_MARK = "// UNMAPPED V3D-13 r7 kind sharpness";

// Fades (m, from the camera; spec 4.8).
inline constexpr float SEAM_FADE[2] = {60.0f, 180.0f};
inline constexpr float JOINT_FADE[2] = {50.0f, 150.0f};
inline constexpr float CRACK_FADE[2] = {12.0f, 35.0f};
// r9 fissures: the mean spacing of the three plane sets (m: across the
// strike, along it, the bedding), the distance fade (m) and the footprint
// fade (m per pixel).
inline constexpr float FISSURE_SPACING[3] = {4.0f, 5.0f, 3.0f};
inline constexpr float FISSURE_FADE[2] = {140.0f, 320.0f};
inline constexpr float FISSURE_PX_FADE[2] = {0.25f, 0.60f};

[[nodiscard]] std::string rock_shader_functions(const RockShaderParams& p);
[[nodiscard]] std::string rock_shader_pixel_code();

struct RockShaderPatch {
    std::string code;      // the patched shader (empty when not patched)
    std::string missing;   // the first anchor not found exactly once, else empty
};
[[nodiscard]] RockShaderPatch patch_rock_shader(std::string_view generated, const RockShaderParams& p);

// The status of 4.8.
inline constexpr const char* ROCK_SHADING_ON_STATUS = "rock shading: seams, joints, cracks, fissures";
inline constexpr const char* ROCK_SHADING_OFF_STATUS = "rock shading: off";
[[nodiscard]] std::string rock_shading_missing_status(std::string_view anchor);
[[nodiscard]] std::string rock_shading_refusal(std::string_view v);
[[nodiscard]] std::string ground_kinds_refusal(std::string_view v);

}  // namespace unmapped::terrain
