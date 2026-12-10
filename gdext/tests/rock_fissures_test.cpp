// U227: the fissures' pattern and material (spec V3D-13 4.8 r13, round 4;
// r14, round 5: narrow cracks only).
// Plain C++: the gaps between planes and the crossing angles come from the
// mirrors of the shader's hashes and warps in rock_shader.cpp; the material
// from the patched text of Terrain3D's main.glsl.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "terrain/rock_shader.hpp"

using namespace unmapped::terrain;

namespace {

double share_at_least(const std::vector<double>& v, double x) {
    return static_cast<double>(std::count_if(v.begin(), v.end(), [x](double g) { return g >= x; })) / static_cast<double>(v.size());
}

double median_of(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

std::size_t count_of(const std::string& s, std::string_view what) {
    std::size_t n = 0;
    for (std::size_t a = s.find(what); a != std::string::npos; a = s.find(what, a + 1)) {
        ++n;
    }
    return n;
}

}  // namespace

TEST_CASE("U227 fissures: irregular joints with empty stretches") {
    const std::vector<double> d = fissure_gaps(FISSURE_JOINT_BAND, FISSURE_JOINT_KEEP, 1, 4000);
    REQUIRE(d.size() > 1500);
    const double mn = *std::min_element(d.begin(), d.end());
    const double med = median_of(d);
    double mean = 0.0, var = 0.0;
    for (const double g : d) {
        mean += g;
    }
    mean /= static_cast<double>(d.size());
    for (const double g : d) {
        var += (g - mean) * (g - mean);
    }
    const double cv = std::sqrt(var / static_cast<double>(d.size())) / mean;
    MESSAGE("U227 joints: gaps min ", mn, " m, median ", med, " m, mean ", mean, " m, cv ", cv, ", share >= 15 m ", share_at_least(d, 15.0),
            ", >= 20 m ", share_at_least(d, 20.0));
    CHECK(mn >= 2.5);              // never a pair closer than about 2.5 m
    CHECK(med >= 6.0);             // fewer than round 3 (bands of 13 m and 11 m crossed, 4 and 5 m minor sets)
    CHECK(med <= 14.0);
    CHECK(cv >= 0.45);             // irregular, not a ruled spacing
    // r14: denser joints (keep 0.80): gaps of 15 m and more at least 5 %, of 20 m at least 2 % (the area mask adds the long empty stretches).
    CHECK(share_at_least(d, 15.0) >= 0.05);
    CHECK(share_at_least(d, 20.0) >= 0.02);
    const std::vector<double> p = fissure_gaps(FISSURE_PARALLEL_BAND, FISSURE_PARALLEL_KEEP, 3, 8000);
    REQUIRE(p.size() > 1500);
    CHECK(*std::min_element(p.begin(), p.end()) >= 1.3);
    CHECK(median_of(p) >= 5.0);
    CHECK(FISSURE_AREA_EMPTY[0] < FISSURE_AREA_EMPTY[1]);
}

TEST_CASE("U227 fissures: no grid, crossings near 90 degrees a small minority") {
    for (const std::uint64_t seed : {42ull, 42ull + 128ull, 7ull, 1000003ull}) {
        RockShaderParams p;
        p.seed = seed;
        p.dx = 700;
        p.dz = -748;
        const std::vector<double> a = fissure_crossing_angles(p, 160, 3.1);
        const double right = 1.0 - static_cast<double>(std::count_if(a.begin(), a.end(), [](double x) { return x < 75.0; })) / static_cast<double>(a.size());
        const double low = 1.0 - share_at_least(a, 20.0);
        MESSAGE("U227 seed ", seed, ": crossing angle median ", median_of(a), " deg; 75 to 90 deg ", right, ", under 20 deg ", low);
        CHECK(right <= 0.10);
        CHECK(median_of(a) >= 35.0);
        CHECK(median_of(a) <= 65.0);
    }
    // The cross cracks are rare and short: a share of the planes, each only
    // in a share of the joint blocks it crosses.
    CHECK(FISSURE_CROSS_KEEP * FISSURE_CROSS_PIECE <= 0.25f);
    CHECK(FISSURE_CROSS_ANGLE_DEG >= 40.0f);
    CHECK(FISSURE_CROSS_ANGLE_DEG <= 60.0f);
}

TEST_CASE("U227 fissures: narrow cracks whose core replaces the surface, continuous traces, no smear") {
    std::ifstream in(std::string(UNMAPPED_SOURCE_DIR) + "/extern/terrain3d/src/shaders/main.glsl", std::ios::binary);
    REQUIRE(in.good());
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    RockShaderParams params;
    params.seed = 42;
    const RockShaderPatch patch = patch_rock_shader(text, params);
    REQUIRE(patch.missing.empty());
    const std::string& c = patch.code;
    // The core, by its coverage of the pixel: the crack's albedo, ao and roughness, the rock texture's normal flattened, after the darkening.
    const std::size_t mul = c.find("mat.albedo_height.rgb *= (1.0 - dark) * fis_mul;");
    const std::size_t rep = c.find("mat.albedo_height.rgb = mix(mat.albedo_height.rgb, UNM_FDEEP, fis_cv);");
    const std::size_t flat = c.find("mat.normal_rough.xz *= 1.0 - fis_cv;");
    const std::size_t grad = c.find("mat.normal_rough.x -= dot(grad, w_tangent);");
    REQUIRE(mul != std::string::npos);
    REQUIRE(rep != std::string::npos);
    REQUIRE(flat != std::string::npos);
    CHECK(mul < rep);
    CHECK(flat < grad);  // the groove's own slope goes onto the flattened normal
    CHECK(count_of(c, "mat.normal_rough.a = mix(mat.normal_rough.a, 0.96, fis_cv);") == 1);
    // r14 (round 5): no wide groove: no wall, floor or dust material, no lip, no parallax step; the core's edge is an exact
    // box-filter coverage (no step function), and a crack under about a pixel fades rather than shimmer.
    for (const std::string_view gone : {"UNM_FDUST", "UNM_FWALL", "UNM_FDEPTH", "UNM_FPAR", "unm_groove", "normalize(mat3(INV_VIEW_MATRIX) * VIEW)", "uf_lip", "fis_cz"}) {
        CHECK_MESSAGE(count_of(c, gone) == 0, gone);
    }
    // r17 (round 6): a least width on screen at full darkness, not a fade under a pixel; a fade on the pixel across the trace.
    CHECK(count_of(c, "float vis = on * smoothstep(0.25, 1.0, (2.0 * hw + sw) / pxa);") == 0);
    CHECK(count_of(c, "float he = max(hw, 0.5 * mp.x * pxa);") == 1);
    CHECK(count_of(c, "float c = clamp((min(ds + 0.5 * pxa, he) - max(ds - 0.5 * pxa, -he)) / pxa, 0.0, 1.0);") == 1);
    CHECK(count_of(c, "float pf = 1.0 - smoothstep(UNM_FPXFADE.x, UNM_FPXFADE.y, pxa);") == 1);
    CHECK(count_of(c, "core = max(core, c * mix(on, smoothstep(0.0, 0.35, on), wn) * pf * dk);") == 1);  // a widened weak trace: dark, not grey
    CHECK(count_of(c, "vec2(UNM_FMINPX.x, 0.0), fis_cv") == 1);  // the joints at full darkness
    CHECK(count_of(c, "vec2(UNM_FMINPX.y, 1.0), fis_cv") == 1);  // the minor sets pale with their true width
    CHECK(count_of(c, "vec2(UNM_FMINPX.z, 1.0), fis_cv") == 1);
    CHECK(count_of(c, "fis_mul = uf_tone * (1.0 - UNM_FSHADE.x * uf_sh);") == 1);
    // Continuous traces: no sideways step and no width change at another set's block edge (round 3's square cuts).
    CHECK(count_of(c, "0.16 * (h.x - 0.5)") == 0);
    CHECK(count_of(c, "unm_h3(vec3(ud_r.z, 0.0, 1.0))") == 1);
    CHECK(count_of(c, "unm_h3(vec3(up_r.z, 0.0, 3.0))") == 1);
    // Widths against a pixel across the trace, not its longest footprint; seams fade where the surface lies near the bedding.
    CHECK(count_of(c, "unm_px_across(") == 6);
    CHECK(count_of(c, "seam_ang") == 2);
    // Three sets: D to the far fade, P and C within the near fade only.
    CHECK(c.find("// P, the parallel cracks") > c.find("if (unm_dist < unm_fis_near.y && uf_area > 0.0)"));
    CHECK(c.find("// C, the cross cracks") > c.find("if (unm_dist < unm_fis_near.y && uf_area > 0.0)"));
}

TEST_CASE("U227 fissures: round 5 widths, narrow only") {
    // Nothing one could step into: the widest core at most 15 cm, most a few centimetres (hash squared).
    CHECK(2.0f * FISSURE_MAJOR_HALF_WIDTH[1] <= 0.15f);
    CHECK(2.0f * FISSURE_MAJOR_HALF_WIDTH[0] <= 0.04f);
    CHECK(2.0f * (FISSURE_MAJOR_HALF_WIDTH[0] + 0.25f * (FISSURE_MAJOR_HALF_WIDTH[1] - FISSURE_MAJOR_HALF_WIDTH[0])) <= 0.06f);  // the median plane
    CHECK(FISSURE_MINOR_HALF_WIDTH[1] <= FISSURE_MAJOR_HALF_WIDTH[1]);
    CHECK(FISSURE_CROSS_HALF_WIDTH[1] <= FISSURE_MAJOR_HALF_WIDTH[1]);
    // The shoulder: soft and a little wider than the core, not a band.
    const float shoulder = FISSURE_SHOULDER[0] * FISSURE_MAJOR_HALF_WIDTH[1] + FISSURE_SHOULDER[1];
    CHECK(shoulder <= 0.25f);
    CHECK(FISSURE_SHOULDER[2] <= 0.25f);
    CHECK(FISSURE_SHOULDER_SHADE[0] < 0.6f);
    // Round 4 looked sparse on big faces: the joints a little denser.
    CHECK(FISSURE_JOINT_KEEP > 0.62f);
}

TEST_CASE("U227 fissures: round 6 least widths on screen") {
    // Joints about 1.5 to 2 pixels from the middle distance, the minor sets thinner; never a band.
    CHECK(FISSURE_MIN_PX[0] >= 1.5f);
    CHECK(FISSURE_MIN_PX[0] <= 2.0f);
    CHECK(FISSURE_MIN_PX[1] <= FISSURE_MIN_PX[0]);
    CHECK(FISSURE_MIN_PX[2] <= FISSURE_MIN_PX[0]);
    CHECK(FISSURE_MIN_PX[1] >= 0.5f);
    // The pixel fade: after the far fade's reach on a face seen square (a pixel of about 0.3 m at 400 m), before planes 2.5 m apart merge.
    CHECK(FISSURE_PX_FADE[0] < FISSURE_PX_FADE[1]);
    CHECK(FISSURE_PX_FADE[0] >= 0.3f);
    CHECK(FISSURE_PX_FADE[1] * FISSURE_MIN_PX[0] <= 2.5f);
    // Traces on faces near their planes are lines (widths along the surface), so the angle fade sits below round 5's 0.60 to 0.80.
    CHECK(FISSURE_ANGLE_FADE[1] <= 0.6f);
    CHECK(FISSURE_ANGLE_FADE[0] >= 0.3f);
}
