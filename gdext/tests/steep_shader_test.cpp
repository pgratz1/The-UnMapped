// Spec V3D-13 20 (r20, r21): the steep path and the crest rounding (steep_shader.hpp,
// crest_texels in alpine.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "terrain/alpine.hpp"
#include "terrain/rock_shader.hpp"
#include "terrain/steep_shader.hpp"

using namespace unmapped::terrain;

namespace {

std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Terrain3D's main.glsl with its projection insert expanded, as the plugin
// generates it with projection on.
std::string generated_with_projection() {
    const std::string dir = std::string(UNMAPPED_SOURCE_DIR) + "/extern/terrain3d/src/shaders/";
    std::string text = read_text(dir + "main.glsl");
    std::string proj = read_text(dir + "projection.glsl");
    const std::size_t a = proj.find("//INSERT: PROJECTION");
    const std::size_t b = proj.rfind(")\"");
    REQUIRE(a != std::string::npos);
    REQUIRE(b != std::string::npos);
    proj = proj.substr(a, b - a);
    const std::string mark = "//INSERT: PROJECTION";
    const std::size_t at = text.find(mark);
    REQUIRE(at != std::string::npos);
    text.replace(at, text.find('\n', at) - at, proj);
    return text;
}

std::size_t count(const std::string& s, std::string_view what) {
    std::size_t n = 0;
    for (std::size_t a = s.find(what); a != std::string::npos; a = s.find(what, a + 1)) {
        ++n;
    }
    return n;
}

}  // namespace

TEST_CASE("U274 steep faces: no projection stretches the texture, decided per pixel from the drawn face") {
    // The rule: wherever a projection can be taken (its share above 0), it stretches the texture along the face by at most
    // STEEP_MAX_STRETCH, at every slope from flat to vertical.
    float worst = 0.0f;
    for (int i = 0; i <= 1000; ++i) {
        const float ny = static_cast<float>(i) / 1000.0f;
        const float s = steep_side_share(ny);
        CHECK(s >= 0.0f);
        CHECK(s <= 1.0f);
        if (1.0f - s > 0.0f) {
            worst = std::max(worst, top_stretch(ny));
        }
        if (s > 0.0f) {
            worst = std::max(worst, side_stretch(ny));
        }
    }
    CHECK(worst <= STEEP_MAX_STRETCH);
    CHECK(steep_side_share(0.0f) == 1.0f);
    CHECK(steep_side_share(1.0f) == 0.0f);
    // Terrain3D's own rule, per vertex at 0.7071, drew top-down at 45 degrees
    // (1.41) and on any face whose vertex saw flat ground; the band holds 45.
    CHECK(steep_side_share(0.7071f) > 0.2f);
    CHECK(steep_side_share(0.7071f) < 0.8f);

    const std::string text = generated_with_projection();
    REQUIRE(count(text, "if (i_normal.y <= 0.7071067811865475) {") == 1);
    // On the rock-patched shader (the order TerrainPreview uses) and alone.
    RockShaderParams rp;
    rp.seed = 42;
    rp.kind_sharpness = 0.1f;
    const RockShaderPatch rock = patch_rock_shader(text, rp);
    REQUIRE(rock.missing.empty());
    for (const std::string* base : {&text, &rock.code}) {
        SteepShaderParams sp;
        sp.crest = true;
        const RockShaderPatch p = patch_steep_shader(*base, sp);
        REQUIRE(p.missing.empty());
        CHECK(count(p.code, STEEP_MARK) == static_cast<std::size_t>(STEEP_MARK_COUNT));
        CHECK(count(p.code, CREST_MARK) == 2);
        // Every one of the four vertices' samples uses the pixel's face normal.
        CHECK(count(p.code, "index_normal[3], h[3], mat);") == 0);
        CHECK(count(p.code, "unm_v, h[") == 4);
        CHECK(count(p.code, "vec3 unm_pn = unm_face_normal(mat3(INV_VIEW_MATRIX) * dFdxCoarse(VERTEX), mat3(INV_VIEW_MATRIX) * dFdyCoarse(VERTEX));") == 1);
        CHECK(count(p.code, "if (i_normal.y <= 0.7071067811865475)") == 0);
        CHECK(count(p.code, "if (unm_side) {") == 1);
        CHECK(count(p.code, "h[3], mat, unm_k > 0, unm_w);") == 1);
        CHECK(count(p.code, "mat, unm_k > 0, unm_w);") == 4);
        // r21: nothing of the screen (r20's dither read FRAGCOORD and sparkled).
        CHECK(count(p.code, "FRAGCOORD") == 0);
        CHECK(count(p.code, "unm_dither") == 0);
        CHECK(count(p.code, "void unm_accumulate_projected(") == 1);
        CHECK(count(p.code, "void accumulate_material(") == 1);
        // The wrapper comes after the function it calls and before fragment().
        CHECK(p.code.find("void unm_accumulate_projected(") < p.code.find("void accumulate_material("));
        CHECK(p.code.find("void accumulate_material(") < p.code.find("void fragment()"));
        // The crest code follows Terrain3D's normals and comes before the textures are read.
        CHECK(p.code.find("// UNMAPPED V3D-13 r20 crest rounding: pixel") > p.code.find("BINORMAL = mat3(VIEW_MATRIX) * w_binormal;"));
        CHECK(p.code.find("// UNMAPPED V3D-13 r20 crest rounding: pixel") < p.code.find("accumulate_material(base_ddx, base_ddy, TNB, weights[3]"));
        CHECK(patch_steep_shader(p.code, sp).missing == "already patched");
    }
    // Without Terrain3D's projection (its insert absent) the steep path is refused, nothing changed.
    const std::string plain = read_text(std::string(UNMAPPED_SOURCE_DIR) + "/extern/terrain3d/src/shaders/main.glsl");
    const RockShaderPatch none = patch_steep_shader(plain, SteepShaderParams{});
    CHECK(none.code.empty());
    CHECK(none.missing == "if (i_normal.y <= 0.7071067811865475) {");
    // Crest alone needs no projection.
    SteepShaderParams crest_only;
    crest_only.steep = false;
    crest_only.crest = true;
    const RockShaderPatch c = patch_steep_shader(plain, crest_only);
    REQUIRE(c.missing.empty());
    CHECK(count(c.code, STEEP_MARK) == 0);
    CHECK(count(c.code, CREST_MARK) == 2);
}

TEST_CASE("U275 crest rounding: peaks and ridges only, never near water, nothing on plains") {
    const int n = 160;
    const std::size_t total = static_cast<std::size_t>(n) * n;
    auto at = [](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x); };
    // A pyramid (a peak at (60, 80), even flanks) and a ridge along x at
    // y = 80 from x = 100 to 130, on land at 500 dm.
    std::vector<std::int16_t> e(total, 500);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const int dp = std::max(std::abs(x - 60), std::abs(y - 80));
            const int xr = std::clamp(x, 100, 130);
            const int dr = std::max(std::abs(x - xr), std::abs(y - 80));
            const int v = std::max({500, 30000 - 900 * dp, 30000 - 900 * dr});
            e[at(x, y)] = static_cast<std::int16_t>(v);
        }
    }
    const AlpineFrame f = build_alpine_frame(n, e);
    REQUIRE(f.on());
    CrestInputs in;
    in.n = n;
    in.elevation = e;
    in.k = 0.4f;
    CrestStats st;
    const std::vector<std::uint8_t> t = crest_texels(f, in, &st);
    REQUIRE(t.size() == total * 4);
    auto w = [&](int x, int y) { return t[4 * at(x, y) + 2]; };
    CHECK(w(60, 80) >= 200);   // the peak
    CHECK(w(115, 80) >= 120);  // the ridge
    CHECK(w(61, 80) > 0);      // the band beside the crest
    CHECK(w(60, 70) == 0);     // an even flank, 10 cells down
    CHECK(w(115, 72) == 0);
    CHECK(w(10, 10) == 0);     // the plain
    CHECK(st.cells > 0);
    // The smoothed normal at the peak points up, on the flank downhill (-x side: normal x < 0 encoded below 128).
    CHECK(std::abs(static_cast<int>(t[4 * at(60, 80)]) - 128) <= 2);
    CHECK(t[4 * at(52, 80)] < 100);
    // A river two cells from the peak: no rounding within CREST_DRY_CELLS.
    std::vector<std::uint8_t> river(total, 0);
    river[at(62, 80)] = 1;
    in.river = river;
    const std::vector<std::uint8_t> t2 = crest_texels(f, in);
    for (int y = 80 - CREST_DRY_CELLS; y <= 80 + CREST_DRY_CELLS; ++y) {
        for (int x = 62 - CREST_DRY_CELLS; x <= 62 + CREST_DRY_CELLS; ++x) {
            CHECK(t2[4 * at(x, y) + 2] == 0);
        }
    }
    CHECK(t2[4 * at(115, 80) + 2] == w(115, 80));  // elsewhere unchanged
    // No frame (a flat world): no weight anywhere.
    std::vector<std::int16_t> flat(total, 500);
    const AlpineFrame ff = build_alpine_frame(n, flat);
    CrestInputs fi;
    fi.n = n;
    fi.elevation = flat;
    const std::vector<std::uint8_t> t3 = crest_texels(ff, fi);
    bool any = false;
    for (std::size_t k = 0; k < total && !t3.empty(); ++k) {
        any = any || t3[4 * k + 2] != 0;
    }
    CHECK_FALSE(any);
}

TEST_CASE("U300 steep faces r21: blended by slope near, a world-anchored switch far, every weighted projection within the stretch bound") {
    // Every projection that takes weight stays within STEEP_MAX_STRETCH: top-down while its share is below 1, each side
    // direction while the side share is above 0 and that direction's own share above 0, over every slope and every
    // angle of the face between two of Terrain3D's eight directions.
    float worst = 0.0f;
    const float pi = 3.14159265358979f;
    for (int i = 0; i <= 400; ++i) {
        const float ny = static_cast<float>(i) / 400.0f;
        const float s = steep_side_share(ny);
        if (1.0f - s > 0.0f) {
            worst = std::max(worst, top_stretch(ny));
        }
        for (int j = 0; j <= 90; ++j) {
            const float f = static_cast<float>(j) / 90.0f;          // the face's place between two directions
            const float off_near = std::min(f, 1.0f - f) * pi / 4;  // 0 to 22.5 degrees
            const float off_far = pi / 4 - off_near;                // 22.5 to 45 degrees
            const float d = steep_dir_share(ny, std::cos(off_far));
            CHECK(d >= 0.0f);
            CHECK(d <= 0.5f);
            if (s > 0.0f && 1.0f - d > 0.0f) {
                worst = std::max(worst, side_stretch_at(ny, std::cos(off_near)));
            }
            if (s > 0.0f && d > 0.0f) {
                worst = std::max(worst, side_stretch_at(ny, std::cos(off_far)));
                CHECK(off_far <= std::acos(STEEP_DIR_MAX_COS) + 1e-4f);
            }
        }
    }
    CHECK(worst <= STEEP_MAX_STRETCH);
    // The direction blend is continuous across the snap: half and half where both directions are 22.5 degrees off
    // (the straight-edged panel of r20 came from a step there), and a steep face blends over a band either side.
    CHECK(steep_dir_share(0.5f, STEEP_SNAP_COS) == doctest::Approx(0.5));
    CHECK(steep_dir_share(0.5f, std::cos(25.0f * pi / 180.0f)) > 0.1f);
    CHECK(steep_dir_share(0.5f, std::cos(40.0f * pi / 180.0f)) == 0.0f);
    // Near the camera the weight is the share itself (two samples, no switch); far it is a switch against the noise,
    // softened over STEEP_FAR_WIDTH; the mean over a uniform noise stays near the share.
    CHECK(steep_width(0.0f) == 1.0f);
    CHECK(steep_width(STEEP_NEAR_M[0]) == 1.0f);
    CHECK(steep_width(STEEP_NEAR_M[1]) == doctest::Approx(static_cast<double>(STEEP_FAR_WIDTH)));
    CHECK(steep_width(1000.0f) == doctest::Approx(static_cast<double>(STEEP_FAR_WIDTH)));
    for (const float w : {1.0f, 0.6f, 0.3f, STEEP_FAR_WIDTH}) {
        for (const float sh : {0.0f, 0.1f, 0.37f, 0.5f, 0.8f, 1.0f}) {
            double mean = 0.0;
            float last = -1.0f;
            for (int k = 0; k < 1000; ++k) {
                const float n = (static_cast<float>(k) + 0.5f) / 1000.0f;
                const float v = steep_soft(sh, n, w);
                CHECK(v >= 0.0f);
                CHECK(v <= 1.0f);
                mean += static_cast<double>(v);
                if (k > 0) {
                    CHECK(v <= last + 1e-6f);  // a higher noise value never raises the weight
                }
                last = v;
            }
            CHECK(std::abs(mean / 1000.0 - static_cast<double>(sh)) <= 0.15);  // about the share's area at every width
            if (w == 1.0f) {
                CHECK(steep_soft(sh, 0.13f, w) == doctest::Approx(static_cast<double>(sh)));
            }
            // Outside the band nothing is blended at any width.
            if (sh == 0.0f || sh == 1.0f) {
                CHECK(steep_soft(sh, 0.5f, w) == sh);
            }
        }
    }
    // Far, most of the band takes one projection: a pixel samples twice only where the noise is within half the width.
    int two = 0;
    for (int k = 0; k < 1000; ++k) {
        const float v = steep_soft(0.5f, (static_cast<float>(k) + 0.5f) / 1000.0f, STEEP_FAR_WIDTH);
        two += v > STEEP_MIN_WEIGHT && v < 1.0f - STEEP_MIN_WEIGHT ? 1 : 0;
    }
    CHECK(two < 200);
}

TEST_CASE("U301 steep faces r21: the patch adds the pixel's projections in one loop around Terrain3D's four calls") {
    const std::string text = generated_with_projection();
    RockShaderParams rp;
    rp.seed = 42;
    rp.kind_sharpness = 0.1f;
    const RockShaderPatch rock = patch_rock_shader(text, rp);
    REQUIRE(rock.missing.empty());
    for (const std::string* base : {&text, &rock.code}) {
        for (const bool debug : {false, true}) {
            SteepShaderParams sp;
            sp.debug = debug;
            const RockShaderPatch p = patch_steep_shader(*base, sp);
            REQUIRE(p.missing.empty());
            const std::size_t init = p.code.find("material mat = material(vec4(0.0), vec4(0.0), 0., 0., 0., 0.");
            const std::size_t loop = p.code.find("for (int unm_k = int(unm_p.z); unm_k <= int(unm_p.w); unm_k++) {");
            const std::size_t first = p.code.find("unm_v, h[3], mat, unm_k > 0, unm_w);");
            const std::size_t last = p.code.find("unm_v, h[0], mat, unm_k > 0, unm_w);");
            const std::size_t end = p.code.find("\t}" + std::string(" ") + std::string(STEEP_MARK) + "\n\n\t// normalize accumulated values");
            const std::size_t norm = p.code.find("// normalize accumulated values back to 0.0 - 1.0 range.");
            REQUIRE(init != std::string::npos);
            REQUIRE(loop != std::string::npos);
            REQUIRE(end != std::string::npos);
            CHECK(init < loop);
            CHECK(loop < first);
            CHECK(first < last);
            CHECK(last < end);
            CHECK(end < norm);
            // Each projection scales its textures' weights inside Terrain3D's function (both texture slots), so the
            // projections add into the one material.
            const std::size_t body = p.code.find("void unm_accumulate_projected(");
            const std::size_t body_end = p.code.find("\n}\n", body);
            std::size_t scaled = 0;
            for (std::size_t a = p.code.find(")) * weight * unm_pw;", body); a != std::string::npos && a < body_end;
                 a = p.code.find(")) * weight * unm_pw;", a + 1)) {
                ++scaled;
            }
            CHECK(scaled == 2);
            CHECK(count(p.code, ")) * weight;") == count(*base, ")) * weight;") - 2);
            CHECK(count(p.code, "unm_projections(unm_pn, v_vertex, length(VERTEX))") == 1);
            CHECK(count(p.code, "vec4 unm_projections(vec3 n, vec3 wp, float dist)") == 1);
            CHECK(p.code.find("vec4 unm_projections(") < p.code.find("void fragment()"));
            CHECK(count(p.code, "FRAGCOORD") == 0);
            CHECK(count(p.code, "UNMAPPED_STEEP_DEBUG") == 0);
            CHECK((count(p.code, "unm_ds > 0.0 && unm_ds < 1.0") == 1) == debug);
        }
    }
}
