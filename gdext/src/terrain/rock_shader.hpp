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

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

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
    // r11 (4.8, fissures round 2): the fissure network on or off (--rock-fissures).
    bool fissures = true;
    // r13 (4.9): the rock insertion (seams, joints, cracks, fissures and the
    // kinds' sharpness) and the ground relief's insertion, each on or off;
    // at least one must be on.
    bool rock = true;
    bool relief = false;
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
// Fissures (4.8). r13 (round 4): three sets of vertical planes, one
// dominant direction per area, no grid. D, the joints: planes in bands of
// FISSURE_JOINT_BAND m, one at 0.2 to 0.8 of each band, a hashed share
// FISSURE_JOINT_KEEP kept (gaps of about 3 to 30 m), warped by noise at
// FISSURE_AREA_SCALE, 40, 9 and 2.2 m (FISSURE_JOINT_WARP, m), so that the
// direction drifts from area to area; drawn to FISSURE_FAR_FADE. P, the
// parallel cracks: the joints' area and 40 m warp plus their own at 9 and
// 2.2 m, so they run roughly parallel to the joints; narrow, near only.
// C, the cross cracks: planes at FISSURE_CROSS_ANGLE_DEG to the joints, each
// drawn only in a hashed share FISSURE_CROSS_PIECE of the joint blocks it
// crosses (short pieces ending at a joint: T junctions, or tapering out:
// dead ends); near only. An area noise (.w of the area sample) leaves
// stretches with no crack (FISSURE_AREA_EMPTY: none below, full above).
inline constexpr float FISSURE_JOINT_BAND = 7.0f;
inline constexpr float FISSURE_JOINT_KEEP = 0.80f;  // r14: 0.62 in round 4
inline constexpr float FISSURE_PARALLEL_BAND = 3.5f;
inline constexpr float FISSURE_PARALLEL_KEEP = 0.50f;  // r14: 0.35 in round 4
inline constexpr float FISSURE_CROSS_BAND = 6.0f;
inline constexpr float FISSURE_CROSS_KEEP = 0.6f;
inline constexpr float FISSURE_CROSS_PIECE = 0.3f;
inline constexpr float FISSURE_CROSS_ANGLE_DEG = 50.0f;
inline constexpr float FISSURE_AREA_SCALE = 160.0f;
inline constexpr float FISSURE_AREA_EMPTY[2] = {0.25f, 0.40f};
inline constexpr float FISSURE_JOINT_WARP[4] = {30.0f, 3.0f, 0.8f, 0.22f};  // at FISSURE_AREA_SCALE, 40, 9, 2.2 m
inline constexpr float FISSURE_PARALLEL_WARP[2] = {0.6f, 0.2f};             // own, at 9 and 2.2 m
inline constexpr float FISSURE_CROSS_WARP[3] = {8.0f, 0.7f, 0.2f};          // at FISSURE_AREA_SCALE, 9, 2.2 m
// r14 (round 5): every fissure is a narrow crack. Half-width ranges of the
// dark core (m), mixed per plane by a hash squared: the joints (major, full
// width 2.4 to 10 cm), the parallel cracks (minor), the cross cracks. Beyond
// the core a soft shoulder FISSURE_SHOULDER[0] x the half-width +
// FISSURE_SHOULDER[1] m wide, dipping FISSURE_SHOULDER[2] x its width (the
// normal's tilt), darkening albedo and ambient occlusion by up to
// FISSURE_SHOULDER_SHADE. No groove, floor, lip or parallax (round 4's).
inline constexpr float FISSURE_MAJOR_HALF_WIDTH[2] = {0.012f, 0.05f};
inline constexpr float FISSURE_MINOR_HALF_WIDTH[2] = {0.006f, 0.02f};
inline constexpr float FISSURE_CROSS_HALF_WIDTH[2] = {0.008f, 0.03f};
inline constexpr float FISSURE_SHOULDER[3] = {4.0f, 0.04f, 0.10f};
inline constexpr float FISSURE_SHOULDER_SHADE[2] = {0.55f, 0.40f};
inline constexpr float FISSURE_NEAR_FADE[2] = {50.0f, 90.0f};
inline constexpr float FISSURE_FAR_FADE[2] = {250.0f, 420.0f};
// r17 (round 6): the core's least width on screen (pixels across the
// trace) for the joints, the parallel and the cross cracks, drawn at full
// darkness while the true width is under it (the minor sets pale below a
// quarter of a pixel); and the pixel across the trace (m) over which every
// set fades out (grazing views).
inline constexpr float FISSURE_MIN_PX[3] = {1.75f, 1.0f, 1.0f};
inline constexpr float FISSURE_PX_FADE[2] = {0.45f, 0.9f};
// The crack's core replaces the rock's texture by its coverage of the
// pixel (linear albedo).
inline constexpr float FISSURE_DEEP_ALBEDO[3] = {0.030f, 0.028f, 0.026f};
// A set fades where the surface's rate across its (warped) planes falls
// below this share of the full rate: a smear, not a trace.
inline constexpr float FISSURE_ANGLE_FADE[2] = {0.35f, 0.55f};  // r17: {0.60, 0.80} in round 5
// The noise texture the fissures sample (value, its two derivatives and an
// independent value in .a), FISSURE_NOISE_SIZE square, FISSURE_NOISE_CELLS
// gradient cells along each side; tileable. RGBA float, row-major.
inline constexpr int FISSURE_NOISE_SIZE = 256;  // a power of two (the shader's exact filter masks)
inline constexpr int FISSURE_NOISE_CELLS = 64;
inline constexpr std::string_view FISSURE_NOISE_PARAM = "unm_fis_noise";
[[nodiscard]] std::vector<float> fissure_noise_texels();

// r13 measurements of the pattern (plain C++ mirrors of the shader's
// hashes and warps; the tests U227 read them). The noise texture sampled
// as the shader does (linear filter, repeat) at q noise cells.
[[nodiscard]] std::array<float, 4> fissure_noise_at(const std::vector<float>& texels, double qx, double qy);
// The shader's hash of a plane index (unm_hj) in [0, 1).
[[nodiscard]] float fissure_plane_hash(int j, int salt);
// The gaps (m) between consecutive kept planes of a set along its normal,
// over `planes` bands from band 0 (unwarped).
[[nodiscard]] std::vector<double> fissure_gaps(float band, float keep, int salt, int planes);
// The crossing angle (degrees, 0 to 90) between the joints' and the cross
// cracks' traces on level ground at n points of a grid of spacing step (m).
[[nodiscard]] std::vector<double> fissure_crossing_angles(const RockShaderParams& p, int n, double step);

[[nodiscard]] std::string rock_shader_functions(const RockShaderParams& p);
[[nodiscard]] std::string rock_shader_pixel_code(bool fissures = true);

struct RockShaderPatch {
    std::string code;      // the patched shader (empty when not patched)
    std::string missing;   // the first anchor not found exactly once, else empty
};
[[nodiscard]] RockShaderPatch patch_rock_shader(std::string_view generated, const RockShaderParams& p);

// The status of 4.8.
inline constexpr const char* ROCK_SHADING_ON_STATUS = "rock shading: seams, joints, cracks, fissures";
inline constexpr const char* ROCK_SHADING_NO_FISSURES_STATUS = "rock shading: seams, joints, cracks";
inline constexpr const char* ROCK_SHADING_OFF_STATUS = "rock shading: off";
[[nodiscard]] std::string rock_shading_missing_status(std::string_view anchor);
[[nodiscard]] std::string rock_shading_refusal(std::string_view v);
[[nodiscard]] std::string ground_kinds_refusal(std::string_view v);
[[nodiscard]] std::string rock_fissures_refusal(std::string_view v);

}  // namespace unmapped::terrain
