// V3D-13 r13 (spec docs/specs/v3d-13-mountains.md 4.9): the ground relief's
// strength table, normal depths, field texture and shader insertion (U226).

#include <doctest/doctest.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "terrain/ground_relief.hpp"
#include "terrain/rock_shader.hpp"

using namespace unmapped::terrain;

namespace {

std::size_t count_in(const std::string& s, std::string_view what) {
    std::size_t n = 0;
    for (std::size_t a = s.find(what); a != std::string::npos; a = s.find(what, a + 1)) {
        ++n;
    }
    return n;
}

std::string main_glsl() {
    std::ifstream in(std::string(UNMAPPED_SOURCE_DIR) + "/extern/terrain3d/src/shaders/main.glsl", std::ios::binary);
    REQUIRE(in.good());
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

TEST_CASE("U226 ground relief: the strength table by texture id") {
    for (const int id : {9, 10, 11, 15, 16, 17}) {
        CHECK(relief_strength_pm(id) == 1000);  // rock, scree, bare ground: strong
    }
    for (const int id : {2, 3, 4, 5, 6, 7, 8}) {
        CHECK(relief_strength_pm(id) >= 400);  // forest floor, mud, steppe, stony heath and moor: medium
        CHECK(relief_strength_pm(id) <= 700);
    }
    for (const int id : {1, 14}) {
        CHECK(relief_strength_pm(id) > 0);  // grass, sand: weak
        CHECK(relief_strength_pm(id) <= 400);
    }
    CHECK(relief_strength_pm(12) == 0);  // snow
    CHECK(relief_strength_pm(13) == 0);  // water and its bed
    for (int id = 18; id < RELIEF_ID_COUNT; ++id) {
        CHECK(relief_strength_pm(id) == 0);
    }
    CHECK(relief_strength_pm(-1) == 0);
    CHECK(relief_strength_pm(RELIEF_ID_COUNT) == 0);
    // Fine normal strength: natural, at most 1.5 (no plastic look), never weaker than Terrain3D's 1.0.
    for (int id = 0; id < 18; ++id) {
        CHECK(ground_normal_depth(id) >= 1.0f);
        CHECK(ground_normal_depth(id) <= 1.5f);
    }
    CHECK(ground_normal_depth(12) == 1.0f);
    CHECK(ground_normal_depth(40) == 1.0f);
    // The two fields: non-commensurate scales, turned against each other, fades in order.
    const double ratio = static_cast<double>(RELIEF_WAVELENGTH_M[1]) / static_cast<double>(RELIEF_WAVELENGTH_M[0]);
    CHECK(std::abs(ratio - std::round(ratio)) > 0.15);
    CHECK(std::abs(RELIEF_TURN_DEG[0] - RELIEF_TURN_DEG[1]) > 30.0f);
    CHECK(RELIEF_FADE_A[0] < RELIEF_FADE_A[1]);
    CHECK(RELIEF_FADE_A[1] <= RELIEF_FADE_B[0]);
    CHECK(RELIEF_FADE_B[0] < RELIEF_FADE_B[1]);
    CHECK(RELIEF_SLOPE_GATE[0] < RELIEF_SLOPE_GATE[1]);
    CHECK(ground_relief_refusal("maybe") == "--ground-relief maybe: on or off");
    CHECK(std::string(GROUND_RELIEF_ON_STATUS) == "ground relief: on");
    CHECK(std::string(GROUND_RELIEF_OFF_STATUS) == "ground relief: off");
}

TEST_CASE("U226 ground relief: the field texture") {
    const std::vector<std::uint8_t> t = ground_relief_texels();
    constexpr int N = GROUND_RELIEF_SIZE;
    REQUIRE(t.size() == static_cast<std::size_t>(N) * N * 4);
    CHECK(t == ground_relief_texels());  // a pure function
    auto dec = [&](int x, int y, int c, double range) {
        x = ((x % N) + N) % N;
        y = ((y % N) + N) % N;
        return (t[4 * (static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x)) + static_cast<std::size_t>(c)] / 127.5 - 1.0) * range;
    };
    double g2 = 0.0, cm = 0.0, sxy = 0.0, sxx = 0.0, syy = 0.0;
    std::size_t clipped = 0;
    double step = 0.0, seam = 0.0;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const double gx = dec(x, y, 0, GROUND_RELIEF_GRAD_RANGE), gy = dec(x, y, 1, GROUND_RELIEF_GRAD_RANGE);
            g2 += gx * gx + gy * gy;
            cm += dec(x, y, 2, GROUND_RELIEF_CAVITY_RANGE);
            for (int c = 0; c < 3; ++c) {
                const std::uint8_t b = t[4 * (static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x)) + static_cast<std::size_t>(c)];
                clipped += (b == 0 || b == 255) ? 1u : 0u;
            }
            // The stored gradient agrees with the stored height's central difference.
            const double dh = dec(x + 1, y, 3, GROUND_RELIEF_CAVITY_RANGE) - dec(x - 1, y, 3, GROUND_RELIEF_CAVITY_RANGE);
            sxy += dh * gx;
            sxx += dh * dh;
            syy += gx * gx;
            if (x > 0) {
                step = std::max(step, std::abs(dec(x, y, 0, 3.0) - dec(x - 1, y, 0, 3.0)));
            }
        }
        seam = std::max(seam, std::abs(dec(0, y, 0, 3.0) - dec(N - 1, y, 0, 3.0)));
    }
    const double n = static_cast<double>(N) * N;
    CHECK(std::sqrt(g2 / n) > 0.9);
    CHECK(std::sqrt(g2 / n) < 1.1);
    CHECK(std::abs(cm / n) < 0.1);
    CHECK(static_cast<double>(clipped) < 0.005 * 3.0 * n);
    CHECK(sxy / std::sqrt(sxx * syy) > 0.9);
    CHECK(seam <= 1.5 * step);  // tileable: no jump at the wrap
}

TEST_CASE("U226 ground relief: the shader insertion") {
    const std::string text = main_glsl();
    RockShaderParams params;
    params.seed = 42;
    params.relief = true;
    const RockShaderPatch patch = patch_rock_shader(text, params);
    REQUIRE(patch.missing.empty());
    CHECK(count_in(patch.code, GROUND_RELIEF_MARK) == 2);
    CHECK(count_in(patch.code, ROCK_SHADER_MARK) == 2);
    // Removing both insertions gives the text back; the relief's pixel code
    // follows the rock's, before the anchor's line.
    const std::string rf = rock_shader_functions(params) + "\n";
    const std::string gf = ground_relief_functions(params.seed) + "\n";
    const std::string rp = rock_shader_pixel_code();
    const std::string gp = ground_relief_pixel_code();
    CHECK(patch.code.find(gf) > patch.code.find(rf));
    CHECK(patch.code.find(gp) > patch.code.find(rp));
    CHECK(patch.code.find(gp) < patch.code.find(ROCK_SHADER_ANCHOR));
    std::string back = patch.code;
    for (const std::string* part : {&rf, &gf, &rp, &gp}) {
        back.erase(back.find(*part), part->size());
    }
    CHECK(back == text);
    CHECK(count_in(patch.code, "uniform sampler2D unm_gr_tex : filter_linear_mipmap, repeat_enable;") == 1);
    CHECK(count_in(patch.code, "const float UNM_GR_S[32] = float[32](0.500, 0.350, 0.600,") == 1);
    char line[160];
    std::snprintf(line, sizeof line, "const vec2 UNM_GR_SLOPE = vec2(%.3f, %.3f);", static_cast<double>(RELIEF_SLOPE[0]),
                  static_cast<double>(RELIEF_SLOPE[1]));
    CHECK(count_in(patch.code, line) == 1);
    std::snprintf(line, sizeof line, "const vec4 UNM_GR_FADE = vec4(%.2f, %.2f, %.2f, %.2f);", static_cast<double>(RELIEF_FADE_A[0]),
                  static_cast<double>(RELIEF_FADE_A[1]), static_cast<double>(RELIEF_FADE_B[0]), static_cast<double>(RELIEF_FADE_B[1]));
    CHECK(count_in(patch.code, line) == 1);
    // World space only: no view direction or camera in the relief's code (stable in stereo).
    for (const std::string_view view : {"VIEW", "v_camera_pos", "CAMERA", "INV_VIEW_MATRIX"}) {
        CHECK(count_in(gp, view) == 0);
        CHECK(count_in(gf, view) == 0);
    }
    CHECK(count_in(gp, "unm_gr_strength(control, weights)") == 1);
    CHECK(count_in(gp, "mat.normal_rough.x -= dot(ugr_v, w_tangent);") == 1);
    CHECK(count_in(gp, "ugr_v /= max(mat.normal_map_depth, 0.25);") == 1);
    // r13 (cost): the field is read only where the relief is drawn, with derivatives taken outside the branch.
    CHECK(count_in(gp, "textureGrad(unm_gr_tex") == 2);
    CHECK(count_in(gp, "texture(unm_gr_tex") == 0);
    // The relief alone (--rock-shading off): no rock insertion and no kinds' sharpness.
    RockShaderParams alone = params;
    alone.rock = false;
    alone.kind_sharpness = 0.1f;
    const RockShaderPatch pa = patch_rock_shader(text, alone);
    REQUIRE(pa.missing.empty());
    CHECK(count_in(pa.code, ROCK_SHADER_MARK) == 0);
    CHECK(count_in(pa.code, ROCK_SHARP_MARK) == 0);
    CHECK(count_in(pa.code, GROUND_RELIEF_MARK) == 2);
    std::string back2 = pa.code;
    back2.erase(back2.find(gf), gf.size());
    back2.erase(back2.find(gp), gp.size());
    CHECK(back2 == text);
    CHECK(patch_rock_shader(pa.code, alone).missing == "already patched");
    // Neither: nothing to insert. The relief is off by default (U215's patch is unchanged).
    RockShaderParams none = alone;
    none.relief = false;
    CHECK(patch_rock_shader(text, none).missing == "nothing to insert");
    CHECK(!RockShaderParams{}.relief);
    // The seed moves the fields' offsets.
    CHECK(ground_relief_functions(1) != ground_relief_functions(2));
}
