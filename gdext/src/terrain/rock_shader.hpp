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
// Fissures (4.8). r18 (round 7, after Paul's headset verdict on round 6:
// "less frequent and more random"; reference: a granite face with two or
// three long joints): every fissure is a finite joint, a disc of rock
// parting, not a member of a ruled set. Two sets of discs, each on a cubic
// lattice of cells (FISSURE_*_CELL m, in world space plus a per-world
// offset): a hashed share FISSURE_*_KEEP of the cells holds one disc, its
// centre at 0.3 to 0.7 of the cell along each axis, its normal uniform over
// the sphere (so no two joints share a direction by rule and none is tied to
// the slope), its radius in FISSURE_*_RADIUS. Its trace on the ground is a
// curve where the surface cuts the disc, tapering to nothing at the disc's
// rim. A pixel looks at the 8 cells nearest it (the radius stays under 0.8
// of a cell less the reach, so no farther disc can reach it).
// J, the joints: long (up to about 60 m), gently curved by a warp in the
// disc's plane (FISSURE_JOINT_WARP m at FISSURE_WARP_SCALE m), drawn as a
// slab edge: a height step across the trace (one side proud,
// FISSURE_STEP m over a ramp of FISSURE_STEP_HALF m either side; the
// normal's tilt shades it), a tone difference between the two slabs
// (FISSURE_TONE, within FISSURE_TONE_REACH m) and a dark core only where
// the gap opens (FISSURE_MAJOR_HALF_WIDTH, by an opening noise along the
// trace), drawn to FISSURE_FAR_FADE. M, the minor joints: short slab edges
// metres apart where a set is present (FISSURE_MINOR_*), a smaller step and
// a hairline core, to FISSURE_NEAR_FADE only (what one sees on foot). An area noise at
// FISSURE_AREA_SCALE leaves stretches with no fissure (FISSURE_AREA_EMPTY:
// none below, full above).
inline constexpr float FISSURE_JOINT_CELL = 40.0f;
inline constexpr float FISSURE_JOINT_KEEP = 0.75f;
inline constexpr float FISSURE_JOINT_RADIUS[2] = {12.0f, 29.0f};
inline constexpr float FISSURE_MINOR_CELL = 8.0f;
inline constexpr float FISSURE_MINOR_KEEP = 0.70f;
inline constexpr float FISSURE_MINOR_RADIUS[2] = {2.0f, 6.0f};
inline constexpr float FISSURE_AREA_SCALE = 160.0f;
inline constexpr float FISSURE_AREA_EMPTY[2] = {0.25f, 0.40f};
inline constexpr float FISSURE_WARP_SCALE[2] = {24.0f, 6.0f};
inline constexpr float FISSURE_JOINT_WARP[2] = {1.0f, 0.30f};  // at FISSURE_WARP_SCALE
inline constexpr float FISSURE_MINOR_WARP = 0.25f;             // at FISSURE_WARP_SCALE[1]
// The dark core's half-width (m) at a full opening, by a hash squared.
inline constexpr float FISSURE_MAJOR_HALF_WIDTH[2] = {0.012f, 0.045f};
inline constexpr float FISSURE_MINOR_HALF_WIDTH[2] = {0.003f, 0.010f};
// The slab edge: the proud side's height (m) and the ramp's half-width (m),
// mixed by one hash (a higher step over a wider ramp).
inline constexpr float FISSURE_STEP[2] = {0.05f, 0.14f};
inline constexpr float FISSURE_STEP_HALF[2] = {0.06f, 0.18f};
inline constexpr float FISSURE_MINOR_STEP[2] = {0.015f, 0.05f};
inline constexpr float FISSURE_MINOR_STEP_HALF[2] = {0.03f, 0.08f};
inline constexpr float FISSURE_TONE = 0.06f;
inline constexpr float FISSURE_TONE_REACH[2] = {0.5f, 4.0f};
// The core darkens the rock's own colour (albedo x FISSURE_CORE_DARK), not a
// black of its own; widened to its least width on screen it darkens only by
// FISSURE_FAR_DARK of that.
inline constexpr float FISSURE_CORE_DARK = 0.22f;
// The shade under the proud slab's lip: a band on the low side as wide as
// the ramp, darkening albedo by FISSURE_LIP_SHADE[0] up close; drawn at
// least FISSURE_LIP_SHADE[1] pixels wide at FISSURE_LIP_SHADE[2] of that
// (the joints' faint shade lines from a distance).
inline constexpr float FISSURE_LIP_SHADE[3] = {0.55f, 1.5f, 0.85f};
inline constexpr float FISSURE_FAR_DARK = 0.70f;
inline constexpr float FISSURE_NEAR_FADE[2] = {20.0f, 45.0f};
inline constexpr float FISSURE_FAR_FADE[2] = {250.0f, 420.0f};
// r19 (Paul's headset run of 2026-12-10 evening: "the joints and cracks are
// fine from a distance and seem to either get invisible or look unnatural up
// close ... leave it for just distance viewing"): every fissure line (the
// joints' slab edge, lip shade, tone and core, and the bedding seams) is for
// distance viewing only. It fades in with the distance from the camera, none
// within FISSURE_VIEW_NEAR[0] m and full from FISSURE_VIEW_NEAR[1] m, so the
// minor joints (drawn to FISSURE_NEAR_FADE only) are no longer drawn at all;
// and it is drawn only on ground too steep to walk on: P1-05's walk limit,
// a slope of 0.7002 in the relief reading (35 degrees), is 0.28 on the true
// surface drawn at --relief 1 (spec 16: k 0.4), 15.6 degrees; none where the
// drawn normal's y is at least FISSURE_STEEP_NY[1] (14 degrees), full from
// FISSURE_STEEP_NY[0] (18 degrees). (At 32 to 38 degrees the far views lost
// a third of their joints.) Joints belong on solid rock: none where the rock kinds' share of
// the pixel is under FISSURE_ROCK_SHARE[0], full from FISSURE_ROCK_SHARE[1].
inline constexpr float FISSURE_VIEW_NEAR[2] = {40.0f, 80.0f};
inline constexpr float FISSURE_STEEP_NY[2] = {0.951f, 0.970f};
inline constexpr float FISSURE_ROCK_SHARE[2] = {0.25f, 0.8f};
// The core's least width on screen (pixels across the trace) for the joints
// and the minor cracks; and the pixel across the trace (m) over which every
// set fades out (grazing views).
inline constexpr float FISSURE_MIN_PX[2] = {1.5f, 1.0f};
inline constexpr float FISSURE_PX_FADE[2] = {0.45f, 0.9f};
// A set fades where the surface's rate across its (warped) planes falls
// below this share of the full rate: a smear, not a trace.
inline constexpr float FISSURE_ANGLE_FADE[2] = {0.35f, 0.55f};
// The noise texture the fissures sample (value, its two derivatives and an
// independent value in .a), FISSURE_NOISE_SIZE square, FISSURE_NOISE_CELLS
// gradient cells along each side; tileable. RGBA float, row-major.
inline constexpr int FISSURE_NOISE_SIZE = 256;  // a power of two (the shader's exact filter masks)
inline constexpr int FISSURE_NOISE_CELLS = 64;
inline constexpr std::string_view FISSURE_NOISE_PARAM = "unm_fis_noise";
[[nodiscard]] std::vector<float> fissure_noise_texels();

// r18 measurements of the pattern (the tests U227 read them): the discs of a
// set (0 the joints, 1 the minor cracks) whose cells lie in the box
// [lo, hi) of the shader's fissure space (world position plus UNM_FOFF), as
// the shader's hash makes them. Plain C++ mirror of unm_fis_disc.
struct FissureDisc {
    std::array<double, 3> c{};  // centre
    std::array<double, 3> n{};  // unit normal
    double r = 0.0;             // radius
};
[[nodiscard]] std::vector<FissureDisc> fissure_discs(int set, const std::array<double, 3>& lo, const std::array<double, 3>& hi);
// The shader's hash of a lattice cell and a salt (unm_hd), four values in [0, 1).
[[nodiscard]] std::array<float, 4> fissure_cell_hash(int x, int y, int z, std::uint32_t salt);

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
