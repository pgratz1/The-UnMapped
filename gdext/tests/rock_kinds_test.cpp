// V3D-13 r5 (part 13c brought forward): relief on gentle rock, ground kinds
// and the rock shader patch (spec docs/specs/v3d-13-mountains.md 4.6 to 4.8
// and 8.1: U213 to U215).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/rock_shader.hpp"
#include "terrain/vegetation.hpp"

using namespace unmapped::terrain;

namespace {

constexpr int N = 512;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x); }

Layout layout512() {
    std::string problem;
    const auto layout = layout_for(N, N, problem);
    REQUIRE(layout.has_value());
    return *layout;
}

struct World {
    Layout layout = layout512();
    std::vector<std::int16_t> e = std::vector<std::int16_t>(static_cast<std::size_t>(N) * N, 500);
    std::vector<std::uint16_t> depth = std::vector<std::uint16_t>(static_cast<std::size_t>(N) * N, 0);
    std::vector<std::uint8_t> water = std::vector<std::uint8_t>(static_cast<std::size_t>(N) * N, 0);
    GroundCells cells;
    mutable std::vector<std::uint32_t> control;
    mutable std::vector<std::uint8_t> colour;
    World() {
        const std::size_t t = static_cast<std::size_t>(N) * N;
        cells.type.assign(t, 1);
        cells.painted.assign(t, 0);
        cells.rock.assign(t, 0);
        cells.snow.assign(t, 0);
        cells.rock_variant.assign(t, 11);
        cells.snow_line.assign(t, 0);
    }
    DetailPlan plan(int s) const {
        control = build_control(layout, cells);
        colour.assign(4 * cells.type.size(), 128);
        return make_detail_plan(layout, s, 42, e, depth, cells, water, {}, control, colour, true, Look{});
    }
    RockCells rock_cells(const DetailPlan& p, std::int32_t kq) const {
        RockCellInputs in;
        in.n = N;
        in.elevation = e;
        in.hd = p.hd;
        in.cells = &cells;
        in.water = water;
        in.mw = p.factors.mw;
        in.kq = kq;
        return build_rock_cells(in);
    }
};

// The 13a ridge along x = 384 (alpine within 24 cells, heath to 60).
World alpine_world() {
    World w;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const int d = std::abs(x - 384);
            if (d < 60) {
                w.e[at(x, y)] = static_cast<std::int16_t>(500 + (60 - d) * 190);
                w.cells.type[at(x, y)] = d < 24 ? 9 : 7;
            }
        }
    }
    return w;
}

// A broad alpine dome: 1,200 m at (256, 256) falling 2 m a cell (7 degrees at k 1).
World dome_world() {
    World w;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const int d = std::max(std::abs(x - 256), std::abs(y - 256));
            if (d < 200) {
                w.e[at(x, y)] = static_cast<std::int16_t>(12000 - 20 * d);
                w.cells.type[at(x, y)] = 9;
            }
        }
    }
    return w;
}

// r6: r4's control and the ground kinds on a window of fine vertices (no snow corners).
struct KindWindow {
    int x0 = 0, y0 = 0, nx = 0, ny = 0;
    std::vector<std::uint32_t> r4, got;
    std::vector<int> kind;
    std::vector<std::int32_t> w, dim;
    std::size_t at(int x, int y) const { return static_cast<std::size_t>(y - y0) * static_cast<std::size_t>(nx) + static_cast<std::size_t>(x - x0); }
    // The id Terrain3D draws most at the vertex.
    std::uint32_t dom(int x, int y) const {
        const std::uint32_t c = got[at(x, y)];
        return ((c >> 14) & 255u) >= 128 ? (c >> 22) & 31u : c >> 27;
    }
};
KindWindow kind_window(const DetailPlan& p, const RockPlan& rp, int x0, int y0, int nx, int ny) {
    KindWindow kw{x0, y0, nx, ny, {}, {}, {}, {}, {}};
    const int ex = nx + 2;
    std::vector<std::int64_t> hc(static_cast<std::size_t>(ex) * static_cast<std::size_t>(ny + 2));
    std::vector<RockParts> parts(static_cast<std::size_t>(nx) * static_cast<std::size_t>(ny));
    for (int y = -1; y <= ny; ++y) {
        for (int x = -1; x <= nx; ++x) {
            const std::int64_t b = field_mm(p, x0 + x, y0 + y);
            const RockParts pa = rock_at(rp, p, x0 + x, y0 + y, b);
            hc[static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(ex) + static_cast<std::size_t>(x + 1)] = rock_hc(b, pa.r, rp.kq);
            if (x >= 0 && y >= 0 && x < nx && y < ny) {
                parts[kw.at(x0 + x, y0 + y)] = pa;
            }
        }
    }
    auto H = [&](int x, int y) { return hc[static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(ex) + static_cast<std::size_t>(x + 1)]; };
    for (int y = 0; y < ny; ++y) {
        for (int x = 0; x < nx; ++x) {
            const std::uint32_t cc = fine_control(p, x0 + x, y0 + y, H(x, y), H(x - 1, y), H(x + 1, y), H(x, y - 1), H(x, y + 1));
            const RockParts& pa = parts[kw.at(x0 + x, y0 + y)];
            const KindOut ko = ground_kind(rp, pa, 4 * (x0 + x), 4 * (y0 + y), cc, 0);
            kw.r4.push_back(cc);
            kw.got.push_back(ko.control);
            kw.kind.push_back(static_cast<int>(ko.kind));
            kw.w.push_back(pa.wk);
            kw.dim.push_back(ko.dim);
        }
    }
    return kw;
}

// The share (0 to 255) of texture id in a control word.
std::uint32_t id_share(std::uint32_t c, std::uint32_t id) {
    const std::uint32_t bl = (c >> 14) & 255u;
    return ((c >> 27) == id ? 255u - bl : 0u) + (((c >> 22) & 31u) == id ? bl : 0u);
}
// Isolated: a kind vertex holding an id at half or more that none of its four
// neighbours holds at all (Terrain3D draws it as a lone spot round the
// vertex); thin: one whose drawn id holds fewer than three of its 3 x 3.
struct Speckle {
    std::uint64_t kinds = 0, isolated = 0, thin = 0, edges = 0, soft = 0;
};
Speckle speckle(const KindWindow& kw) {
    Speckle s;
    for (int y = kw.y0 + 1; y < kw.y0 + kw.ny - 1; ++y) {
        for (int x = kw.x0 + 1; x < kw.x0 + kw.nx - 1; ++x) {
            if (kw.kind[kw.at(x, y)] == 0) {
                continue;
            }
            ++s.kinds;
            const std::uint32_t d = kw.dom(x, y);
            bool iso = false;
            for (const std::uint32_t id : {kw.got[kw.at(x, y)] >> 27, (kw.got[kw.at(x, y)] >> 22) & 31u}) {
                iso = iso || (id_share(kw.got[kw.at(x, y)], id) >= 128 && id_share(kw.got[kw.at(x - 1, y)], id) == 0 &&
                              id_share(kw.got[kw.at(x + 1, y)], id) == 0 && id_share(kw.got[kw.at(x, y - 1)], id) == 0 &&
                              id_share(kw.got[kw.at(x, y + 1)], id) == 0);
            }
            s.isolated += iso ? 1u : 0u;
            int same = 0;
            for (int b = -1; b <= 1; ++b) {
                for (int a = -1; a <= 1; ++a) {
                    same += kw.dom(x + a, y + b) == d ? 1 : 0;
                }
            }
            s.thin += same < 3 ? 1u : 0u;
            if (kw.dom(x + 1, y) != d || kw.dom(x, y + 1) != d) {
                ++s.edges;
                const std::uint32_t bl = (kw.got[kw.at(x, y)] >> 14) & 255u;
                s.soft += bl > 0 && bl < 255 ? 1u : 0u;
            }
        }
    }
    return s;
}

}  // namespace

TEST_CASE("U213 gentle rock: the dome terms") {
    const World w = dome_world();
    const DetailPlan p = w.plan(4);
    const RockPlan rp = make_rock_plan(w.rock_cells(p, 400), nullptr, 42, Relief{0.4f});
    std::uint64_t with_w = 0, big = 0, risers = 0;
    for (int yf = 4 * 150; yf < 4 * 360; yf += 3) {
        for (int xf = 4 * 150; xf < 4 * 360; xf += 3) {
            const RockParts r = rock_at(rp, p, xf, yf, field_mm(p, xf, yf));
            if (r.w <= 0) {
                continue;
            }
            ++with_w;
            big += std::abs(r.r) >= 1000 ? 1u : 0u;
            risers += r.riser && r.ls >= 500 ? 1u : 0u;
        }
    }
    MESSAGE("U213 dome: ", with_w, " vertices with w > 0, ", big, " with |R| >= 1 m, ", risers, " riser vertices");
    REQUIRE(with_w > 10000);
    CHECK(big * 100 >= 30 * with_w);
    CHECK(risers > 100);
    // On steep ground (gdv >= 86) the dome terms vanish: w_st and w_g are r4's.
    RockCells rc;
    rc.kq = 1000;
    const RockPlan flat = make_rock_plan(rc, nullptr, 42, Relief{1.0f});
    for (int i = 0; i < 32; ++i) {
        const std::int64_t gdv = 86 + 13 * i;
        const RockParts r = rock_terms(flat, 1000, gdv, 1024, 0, 100 + 37 * i, 200 + 11 * i, 500000);
        CHECK(r.w_g == 1000);
        CHECK(r.w_st == std::min(gate_st(gdv), gate_p(strata_rise(flat, gdv, 1024, 0))));
    }
    // On flat ground w_st and w_g carry the dome weights.
    const RockParts f = rock_terms(flat, 1000, 0, 1024, 0, 300, 300, 500000);
    CHECK(f.w_g == DOME_GUL_PM);
    CHECK(f.w_st == DOME_ST_PM);
}

TEST_CASE("U214 ground kinds: shares, drawable controls, variety along the fall line") {
    // r6: the tone groups: every run of one tone is at least TONE_MIN_MM of bedding thick.
    {
        RockCells rc;
        rc.kq = 1000;
        const RockPlan flat = make_rock_plan(rc, nullptr, 42, Relief{1.0f});
        std::uint8_t prev = tone_at(flat, -2000000).tone;
        std::int64_t run_start = -2000000;
        std::set<int> tones;
        bool first = true;
        for (std::int64_t sg = -2000000; sg < 2000000; sg += 250) {
            const ToneAt t = tone_at(flat, sg);
            tones.insert(t.tone);
            CHECK(t.d_lo >= 0);
            CHECK(t.d_hi > 0);
            if (t.tone != prev) {
                CHECK(t.d_lo < 250);
                CHECK(t.below == prev);
                if (!first) {
                    CHECK(sg - run_start >= TONE_MIN_MM);
                }
                first = false;
                run_start = sg;
                prev = t.tone;
            }
        }
        CHECK(tones.size() == 3);
    }
    const World w = alpine_world();
    const DetailPlan p = w.plan(4);
    const RockPlan rp = make_rock_plan(w.rock_cells(p, 400), nullptr, 42, Relief{0.4f});
    std::array<std::uint64_t, GROUND_KIND_COUNT> counts{};
    std::set<std::uint32_t> rock_ids;
    std::uint64_t lines = 0, varied = 0, checked = 0;
    for (int yf = 400; yf < 1600; yf += 40) {
        // One fall line of the east flank: x from the crest outwards.
        const KindWindow kw = kind_window(p, rp, 4 * 361, yf, 4 * 59, 1);
        std::set<std::uint32_t> seen;
        int in_line = 0;
        for (int xf = 4 * 361; xf < 4 * 420; ++xf) {
            const std::size_t i = kw.at(xf, yf);
            ++checked;
            CHECK(control_drawable(kw.got[i]));
            if (kw.w[i] < KIND_W_MIN) {
                CHECK(kw.got[i] == kw.r4[i]);
                CHECK(kw.dim[i] == 1000);
                continue;
            }
            CHECK(kw.dim[i] >= 0);
            CHECK(kw.dim[i] <= 1000);
            ++counts[static_cast<std::size_t>(kw.kind[i])];
            if (kw.kind[i] == 1 && (kw.dom(xf, yf) == 11 || kw.dom(xf, yf) == 15 || kw.dom(xf, yf) == 16)) {
                rock_ids.insert(kw.dom(xf, yf));
            }
            // 32 m windows of the fall line.
            seen.insert(kw.dom(xf, yf));
            if (++in_line == 8) {
                ++lines;
                varied += seen.size() >= 2 ? 1u : 0u;
                seen.clear();
                in_line = 0;
            }
        }
    }
    // A snow-held vertex is never changed; a vertex outside the rock layer neither.
    RockParts any;
    any.w = 1000;
    any.wk = 1000;
    const std::uint32_t snowy = (9u << 27) | (12u << 22) | (200u << 14);
    CHECK(ground_kind(rp, any, 100, 100, snowy, 0).control == snowy);
    RockParts faint;
    faint.w = KIND_W_MIN - 1;
    const std::uint32_t plain = (9u << 27) | (11u << 22) | (90u << 14);
    CHECK(ground_kind(rp, faint, 100, 100, plain, 0).control == plain);
    // Every kind vertex has its shares in two drawable slots.
    CHECK(control_drawable((11u << 27) | (15u << 22) | (100u << 14)));
    CHECK(!control_drawable((9u << 27) | (9u << 22) | (255u << 14)));
    CHECK(control_drawable((9u << 27) | (17u << 22) | (100u << 14)));  // r7: scree's slot
    CHECK(!control_drawable((17u << 27) | (11u << 22)));  // ...only ever an overlay
    CHECK(!control_drawable((9u << 27) | (18u << 22)));
    CHECK(!control_drawable((9u << 27) | (11u << 22) | 1u));
    // Lichen and turf on the gentle dome.
    const World dw = dome_world();
    const DetailPlan dp = dw.plan(4);
    const RockPlan drp = make_rock_plan(dw.rock_cells(dp, 400), nullptr, 42, Relief{0.4f});
    const KindWindow dk = kind_window(dp, drp, 4 * 200, 4 * 200, 400, 400);
    for (std::size_t i = 0; i < dk.kind.size(); ++i) {
        CHECK(control_drawable(dk.got[i]));
        if (dk.w[i] >= KIND_W_MIN) {
            ++counts[static_cast<std::size_t>(dk.kind[i])];
        }
    }
    const std::uint64_t kinds = counts[1] + counts[2] + counts[3] + counts[4];
    MESSAGE("U214: ", checked, " fall-line vertices; kinds rock ", counts[1], ", scree ", counts[2], ", lichen ", counts[3], ", turf ",
            counts[4], ", none ", counts[0], "; rock ids ", rock_ids.size(), "; 32 m windows ", lines, ", with two ids or more ", varied);
    REQUIRE(kinds > 1000);
    CHECK(rock_ids.size() == 3);
    for (std::size_t k = 1; k <= 4; ++k) {
        CHECK(counts[k] * 100 >= 2 * kinds);
    }
    CHECK(varied * 100 >= 35 * lines);
}

TEST_CASE("U216 ground kinds: no lone vertices, soft boundaries (r6)") {
    // The ridge's east flank and the dome's top, every vertex of a window.
    const World w = alpine_world();
    const DetailPlan p = w.plan(4);
    const RockPlan rp = make_rock_plan(w.rock_cells(p, 400), nullptr, 42, Relief{0.4f});
    const World dw = dome_world();
    const DetailPlan dp = dw.plan(4);
    const RockPlan drp = make_rock_plan(dw.rock_cells(dp, 400), nullptr, 42, Relief{0.4f});
    for (const KindWindow& kw : {kind_window(p, rp, 4 * 362, 600, 4 * 56, 300), kind_window(dp, drp, 4 * 180, 4 * 180, 600, 600)}) {
        const Speckle s = speckle(kw);
        MESSAGE("U216 window at ", kw.x0, ", ", kw.y0, ": ", s.kinds, " kind vertices, ", s.isolated, " isolated, ", s.thin,
                " thin, ", s.edges, " on a boundary of which ", s.soft, " blended");
        REQUIRE(s.kinds > 10000);
        CHECK(s.isolated * 1000 <= 2 * s.kinds);  // at most 0.2 %
        CHECK(s.thin * 1000 <= 10 * s.kinds);     // at most 1 %
        CHECK(s.soft * 100 >= 50 * s.edges);      // most boundary vertices hold both kinds
        for (const std::uint32_t c : kw.got) {
            CHECK(control_drawable(c));
        }
    }
}

TEST_CASE("U217 scree is small and broken (r7)") {
    // The ridge's east flank: runs of scree-dominant vertices across the fall
    // line (along y) are mostly 8 to 30 m (p95 at most 30 m, p99 at most
    // 50 m); scree is an overlay only, at least 1 % and at most 25 % of the
    // kind vertices.
    const World w = alpine_world();
    const DetailPlan p = w.plan(4);
    const RockPlan rp = make_rock_plan(w.rock_cells(p, 400), nullptr, 42, Relief{0.4f});
    const KindWindow kw = kind_window(p, rp, 4 * 362, 200, 4 * 56, 1400);
    std::vector<int> runs;
    std::uint64_t scree = 0, kinds = 0;
    for (int x = kw.x0; x < kw.x0 + kw.nx; ++x) {
        int run = 0;
        for (int y = kw.y0; y < kw.y0 + kw.ny; ++y) {
            const std::uint32_t c = kw.got[kw.at(x, y)];
            CHECK((c >> 27) != SCREE_ID);
            kinds += kw.kind[kw.at(x, y)] != 0 ? 1u : 0u;
            if (kw.dom(x, y) == SCREE_ID) {
                ++scree;
                ++run;
            } else if (run > 0) {
                runs.push_back(run);
                run = 0;
            }
        }
        if (run > 0) {
            runs.push_back(run);
        }
    }
    std::sort(runs.begin(), runs.end());
    REQUIRE(runs.size() > 50);
    const int p95 = runs[runs.size() * 95 / 100];
    const int p99 = runs[runs.size() * 99 / 100];
    MESSAGE("U217: ", scree, " scree-dominant of ", kinds, " kind vertices; ", runs.size(), " runs across the fall line, median ",
            4 * runs[runs.size() / 2], " m, p95 ", 4 * p95, " m, p99 ", 4 * p99, " m, max ", 4 * runs.back(), " m");
    CHECK(4 * p95 <= 30);
    CHECK(4 * p99 <= 50);
    CHECK(scree * 100 >= kinds);       // scree is there: at least 1 %
    CHECK(scree * 100 <= 25 * kinds);  // and never most of the rock
}

TEST_CASE("U215 the rock shader patch on Terrain3D's main.glsl") {
    std::ifstream in(std::string(UNMAPPED_SOURCE_DIR) + "/extern/terrain3d/src/shaders/main.glsl", std::ios::binary);
    REQUIRE(in.good());
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    RockShaderParams params;
    params.seed = 42;
    const RockShaderPatch patch = patch_rock_shader(text, params);
    REQUIRE(patch.missing.empty());
    auto count = [](const std::string& s, std::string_view what) {
        std::size_t n = 0;
        for (std::size_t a = s.find(what); a != std::string::npos; a = s.find(what, a + 1)) {
            ++n;
        }
        return n;
    };
    CHECK(count(patch.code, ROCK_SHADER_MARK) == 2);  // the functions and the pixel code
    CHECK(count(patch.code, ROCK_SHADER_ANCHOR) == 1);
    // The original text is kept: removing the insertions gives it back.
    std::string back = patch.code;
    const std::string fn = rock_shader_functions(params) + "\n";
    const std::string px = rock_shader_pixel_code();
    back.erase(back.find(fn), fn.size());
    back.erase(back.find(px), px.size());
    CHECK(back == text);
    // The pixel code sits before the anchor's line, after the functions.
    CHECK(patch.code.find(px) > patch.code.find(fn));
    CHECK(patch.code.find(px) < patch.code.find(ROCK_SHADER_ANCHOR));
    // Without an anchor: no patch, the anchor named.
    std::string cut = text;
    cut.erase(cut.find(ROCK_SHADER_ANCHOR), ROCK_SHADER_ANCHOR.size());
    const RockShaderPatch none = patch_rock_shader(cut, params);
    CHECK(none.code.empty());
    CHECK(none.missing == std::string(ROCK_SHADER_ANCHOR));
    CHECK(patch_rock_shader(patch.code, params).missing == "already patched");
    // r11: the fissure network, its plane sets, fades, frame and noise texture, once each.
    CHECK(count(patch.code, "float unm_fset(vec3 P, vec3 n, vec3 N, vec3 U, vec3 V,") == 1);
    CHECK(count(patch.code, "unm_fset(uf_p, w_normal,") == 4);
    CHECK(count(patch.code, "const vec4 UNM_FSPACING = vec4(13.00, 11.00, 4.00, 5.00);") == 1);
    // r12 (round 3): widths, depth, the per-view eye direction of the parallax step, block relief on the major sets.
    CHECK(count(patch.code, "const vec4 UNM_FHW = vec4(0.100, 0.400, 0.025, 0.100);") == 1);
    CHECK(count(patch.code, "const vec2 UNM_FDEPTH = vec2(1.60, 1.20);") == 1);
    CHECK(count(patch.code, "const vec2 UNM_FPAR = vec2(20.0, 40.0);") == 1);
    CHECK(count(patch.code, "normalize(mat3(INV_VIEW_MATRIX) * VIEW)") == 1);
    CHECK(count(patch.code, "uf_gentle, 1.0, uf_occ, uf_lip, uf_tone, fis_grad);") == 2);
    CHECK(count(patch.code, "uf_gentle, 0.0, uf_occ, uf_lip, uf_tone, fis_grad);") == 2);
    CHECK(FISSURE_MAJOR_HALF_WIDTH[0] >= 0.1f);
    CHECK(FISSURE_MAJOR_HALF_WIDTH[1] <= 0.4f);
    CHECK(FISSURE_MINOR_HALF_WIDTH[0] >= 0.025f);
    CHECK(FISSURE_MINOR_HALF_WIDTH[1] <= 0.1f);
    CHECK(FISSURE_PARALLAX_FADE[1] < FISSURE_NEAR_FADE[0]);
    CHECK(count(patch.code, "const vec2 UNM_FIS_ANG = vec2(0.60, 0.80);") == 1);
    CHECK(count(patch.code, "const vec3 UNM_DH = vec3(1.000000, 0.000000, 0.000000);") == 1);
    CHECK(count(patch.code, "const vec2 unm_fis_near = vec2(50.0, 90.0);") == 1);
    CHECK(count(patch.code, "const vec2 unm_fis_far = vec2(250.0, 420.0);") == 1);
    CHECK(count(patch.code, "uniform sampler2D unm_fis_noise : filter_linear, repeat_enable;") == 1);
    CHECK(count(patch.code, "const vec3 UNM_ES = vec3(0.000000, 0.000000, 1.000000);") == 1);  // strike for the default dip direction +x
    CHECK(count(patch.code, "unm_dist < max(unm_seam_fade.y, unm_fis_end)") == 1);
    CHECK(count(patch.code, "const float unm_fis_end = unm_fis_far.y;") == 1);
    CHECK(count(patch.code, "mat.albedo_height.rgb *= (1.0 - dark) * fis_mul;") == 1);
    CHECK(FISSURE_NEAR_FADE[0] < FISSURE_NEAR_FADE[1]);
    CHECK(FISSURE_NEAR_FADE[1] < FISSURE_FAR_FADE[0]);
    CHECK(FISSURE_FAR_FADE[0] < FISSURE_FAR_FADE[1]);
    CHECK(FISSURE_ANGLE_FADE[0] < FISSURE_ANGLE_FADE[1]);
    // --rock-fissures off: the fissure block never runs (its end distance is 0).
    RockShaderParams nof = params;
    nof.fissures = false;
    const RockShaderPatch pn = patch_rock_shader(text, nof);
    REQUIRE(pn.missing.empty());
    CHECK(count(pn.code, "const float unm_fis_end = 0.0;") == 1);
    CHECK(count(pn.code, "const float unm_fis_end = unm_fis_far.y;") == 0);
    CHECK(std::string(ROCK_SHADING_NO_FISSURES_STATUS) == "rock shading: seams, joints, cracks");
    CHECK(rock_fissures_refusal("x") == "--rock-fissures x: on or off");
    // The noise texture: size, tileable (the value at the left and right edge
    // continue each other), values about +-1 and .w in 0..1.
    const std::vector<float> nz = fissure_noise_texels();
    REQUIRE(nz.size() == static_cast<std::size_t>(FISSURE_NOISE_SIZE) * FISSURE_NOISE_SIZE * 4);
    float vmax = 0.0f, wmin = 1.0f, wmax = 0.0f, seam = 0.0f, step = 0.0f;
    for (int y = 0; y < FISSURE_NOISE_SIZE; ++y) {
        const auto at = [&](int x, int c) { return nz[4 * (static_cast<std::size_t>(y) * FISSURE_NOISE_SIZE + static_cast<std::size_t>(x)) + static_cast<std::size_t>(c)]; };
        for (int x = 0; x < FISSURE_NOISE_SIZE; ++x) {
            vmax = std::max(vmax, std::abs(at(x, 0)));
            wmin = std::min(wmin, at(x, 3));
            wmax = std::max(wmax, at(x, 3));
            if (x > 0) {
                step = std::max(step, std::abs(at(x, 0) - at(x - 1, 0)));
            }
        }
        seam = std::max(seam, std::abs(at(0, 0) - at(FISSURE_NOISE_SIZE - 1, 0)));
    }
    CHECK(vmax > 0.5f);
    CHECK(vmax < 1.6f);
    CHECK(wmin >= 0.0f);
    CHECK(wmax <= 1.0f);
    CHECK(seam <= 1.5f * step);  // no jump at the wrap
    CHECK(std::string(ROCK_SHADING_ON_STATUS) == "rock shading: seams, joints, cracks, fissures");
    // r7: the kinds' sharpness replaces three lines, each once, and keeps the rest.
    RockShaderParams sharp = params;
    sharp.kind_sharpness = 0.1f;
    const RockShaderPatch sp = patch_rock_shader(text, sharp);
    REQUIRE(sp.missing.empty());
    CHECK(count(sp.code, ROCK_SHARP_MARK) == 3);
    CHECK(count(sp.code, ROCK_SHARP_LINE_ANCHOR) == 0);
    CHECK(count(sp.code, ROCK_SHARP_MAT_ANCHOR) == 0);
    CHECK(count(sp.code, "float sharpness = mat.unm_sharp;") == 1);
    CHECK(count(sp.code, "mix(blend_sharpness, 0.100, unm_kind_share(control, weights))") == 1);
    CHECK(count(sp.code, "bool unm_kind_id(uint id)") == 1);
    CHECK(sp.code.find("float unm_sharp;") > sp.code.find("struct material"));
    std::string cut2 = text;
    cut2.erase(cut2.find(ROCK_SHARP_LINE_ANCHOR), ROCK_SHARP_LINE_ANCHOR.size());
    CHECK(patch_rock_shader(cut2, sharp).missing == std::string(ROCK_SHARP_LINE_ANCHOR));
    CHECK(patch_rock_shader(cut2, params).missing.empty());  // without the kinds' sharpness the line is not needed
    // Texts of 4.8 and 6.
    CHECK(rock_shading_missing_status("x") == "rock shading: off (anchor missing: x)");
    CHECK(rock_shading_refusal("maybe") == "--rock-shading maybe: on or off");
    CHECK(ground_kinds_refusal("2") == "--ground-kinds 2: on or off");
    CHECK(ground_kinds_status_text({0, 1, 2, 3, 4}) == "ground kinds: 1 rock, 2 scree, 3 lichen, 4 turf vertices");
    CHECK(parse_on_off("on") == std::optional<bool>(true));
    CHECK(!parse_on_off("yes").has_value());
}
