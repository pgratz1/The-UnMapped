// Spec V3D-13 20 (r20): the steep path and the crest rounding (steep_shader.hpp,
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
        CHECK(count(p.code, STEEP_MARK) == 9);
        CHECK(count(p.code, CREST_MARK) == 2);
        // Every one of the four vertices' samples uses the pixel's face normal.
        CHECK(count(p.code, "index_normal[3], h[3], mat);") == 0);
        CHECK(count(p.code, "unm_pn, h[") == 4);
        CHECK(count(p.code, "vec3 unm_pn = unm_face_normal(base_ddx, base_ddy);") == 1);
        CHECK(count(p.code, "if (i_normal.y <= 0.7071067811865475)") == 0);
        CHECK(count(p.code, "if (unm_side) {") == 1);
        CHECK(count(p.code, "h[3], mat, unm_dither);") == 1);
        CHECK(count(p.code, "mat, unm_dither);") == 4);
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
    auto at = [n](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x); };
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
