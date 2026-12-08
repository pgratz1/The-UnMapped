// V3D-13 r5 (part 13c brought forward): relief on gentle rock, ground kinds
// and the rock shader patch (spec docs/specs/v3d-13-mountains.md 4.6 to 4.8
// and 8.1: U213 to U215).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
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
std::int64_t own_floor(std::int64_t a, std::int64_t b) { return (a % b != 0 && a < 0) ? a / b - 1 : a / b; }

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

// The test's own value noise and keys (V3D-06 6).
std::uint32_t own_hash(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    std::uint32_t h = a * 0x8DA6B343u + b * 0xD8163841u + c * 0xCB1AB31Fu;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}
std::int64_t own_octave(std::uint32_t key, std::int64_t l, std::int64_t xm, std::int64_t zm) {
    auto val = [key](std::int64_t p, std::int64_t q) {
        return static_cast<std::int64_t>(own_hash(static_cast<std::uint32_t>(p), static_cast<std::uint32_t>(q), key) >> 16) - 32768;
    };
    auto sm = [](std::int64_t t) { return (t * t * (196608 - 2 * t)) >> 32; };
    const std::int64_t L = xm / l, K = zm / l;
    const std::int64_t sx = sm((xm % l) * 65536 / l), sy = sm((zm % l) * 65536 / l);
    const std::int64_t top = val(L, K) * (65536 - sx) + val(L + 1, K) * sx;
    const std::int64_t bot = val(L, K + 1) * (65536 - sx) + val(L + 1, K + 1) * sx;
    return (top * (65536 - sy) + bot * sy) >> 32;
}
std::uint32_t own_key(std::uint64_t seed, int k) {
    return static_cast<std::uint32_t>(mix64(seed ^ (0x64657461696C3036ull ^ (static_cast<std::uint64_t>(k) << 8))) >> 32);
}

// The bed hash h_k of 4.3 at bedding height sigma.
std::uint64_t own_bed_hash(std::uint64_t seed, std::int64_t sigma) {
    const std::int64_t j = own_floor(sigma, 128000);
    const std::int64_t off = sigma - 128000 * j;
    const std::uint64_t base = mix64(seed ^ 0x6265647331336134ull ^ (static_cast<std::uint64_t>(j) * 0x9E3779B97F4A7C15ull));
    std::int64_t wgt[8], sum = 0;
    for (int k = 0; k < 8; ++k) {
        const auto q = static_cast<std::int64_t>(mix64(base + static_cast<std::uint64_t>(k) + 1) % 1000);
        wgt[k] = 100 + 900 * q * q / 1000000;
        sum += wgt[k];
    }
    std::int64_t acc = 0;
    for (int k = 0; k < 8; ++k) {
        acc += wgt[k];
        if (off < (k + 1) * 6000 + 80000 * acc / sum || k == 7) {
            return mix64(base + static_cast<std::uint64_t>(k) + 1);
        }
    }
    return 0;
}

struct OwnKind {
    std::uint32_t control = 0;
    int kind = 0;
};
// The test's own 4.7.
OwnKind own_kind(std::uint64_t seed, const RockParts& pa, std::int64_t xm, std::int64_t zm, std::uint32_t cc, std::int64_t r0) {
    OwnKind o{cc, 0};
    const std::uint32_t base = cc >> 27, ov = (cc >> 22) & 31u;
    const std::int64_t bl = (cc >> 14) & 255;
    if (pa.w < 150 || base > 10 || (ov == 12 && bl >= 128)) {
        return o;
    }
    if (ov == 11 || ov == 15 || ov == 16) {
        r0 = std::max(r0, bl);
    }
    const std::int64_t n12 = own_octave(own_key(seed, 29), 32, xm, zm);
    const std::int64_t n24 = own_octave(own_key(seed, 30), 24, xm, zm);
    const std::int64_t n96 = own_octave(own_key(seed, 31), 96, xm, zm);
    const std::uint64_t bh = own_bed_hash(seed, pa.sigma + own_floor(1500 * n12, 32768));
    const std::uint64_t q = (bh >> 40) % 20;
    std::size_t ki = q <= 8 ? 0 : q <= 15 ? 1 : 2;
    if (n96 > 16384) {
        ki = (ki + 1) % 3;
    }
    const std::uint32_t ids[3] = {11, 15, 16};
    std::int64_t loose = std::clamp<std::int64_t>((-pa.c0 - 22000) * 1000 / 8000, 0, 1000) * pa.w_g / 1000;
    if (pa.weak) {
        loose = std::max<std::int64_t>(loose, 380);
    }
    if (pa.foot) {
        loose = std::max<std::int64_t>(loose, 900);
    }
    loose = std::clamp<std::int64_t>(loose + own_floor(250 * n24, 32768), 0, 1000);
    const std::int64_t rb = std::clamp<std::int64_t>(r0, 0, 255) * (1000 - loose) / 1000;
    const std::int64_t snow = ov == 12 ? bl : 0;
    std::int64_t pb = 0;
    std::uint32_t pid = 7;
    if (r0 < 128) {
        const std::int64_t t = own_floor(4 * n96 + n24, 5);
        const std::int64_t sh = (!pa.riser && pa.w_st >= 500 && pa.ls >= 500) ? 4000 : 0;
        const std::int64_t li = std::clamp<std::int64_t>((t - (6000 - sh)) * 255 / 8000, 0, 255);
        const std::int64_t tu = snow == 0 ? std::clamp<std::int64_t>((-t - (8000 - sh)) * 255 / 8000, 0, 255) : 0;
        pb = std::max(li, tu) * (128 - std::max<std::int64_t>(0, r0)) / 128;
        pid = tu > li ? 8u : 7u;
    }
    const bool solid = ov == 11 || ov == 15 || ov == 16;
    const std::int64_t other = (ov != base && ov != 12 && !solid) ? bl : 0;
    std::uint32_t pick = base;
    std::int64_t pick_b = 0;
    int kind = loose >= 500 ? 2 : 0;
    auto offer = [&](std::uint32_t id, std::int64_t b, int k) {
        if (b > pick_b) {
            pick = id;
            pick_b = b;
            kind = k;
        }
    };
    offer(ids[ki], rb, 1);
    offer(9u, base == 9 ? 0 : std::clamp<std::int64_t>(r0, 0, 255) * loose / 1000, 2);
    offer(12u, snow, 0);
    offer(pid, pb, pid == 8 ? 4 : 3);
    offer(ov, other, 0);
    if (kind == 0 && pick_b < 128 && pick != 12u) {
        kind = 2;
    }
    if (pick == 12u && kind == 2) {
        kind = 0;
    }
    if (pick_b == 0) {
        pick = base;
    }
    o.control = (base << 27) | (pick << 22) | (static_cast<std::uint32_t>(pick_b) << 14) | (static_cast<std::uint32_t>((bh >> 48) & 15u) << 10);
    o.kind = kind;
    return o;
}

std::int64_t hc_at(const DetailPlan& p, const RockPlan& rp, int xf, int yf) {
    const std::int64_t b = field_mm(p, xf, yf);
    return rock_hc(b, rock_at(rp, p, xf, yf, b).r, rp.kq);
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

TEST_CASE("U214 ground kinds against the test's own copy; variety along the fall line") {
    const World w = alpine_world();
    const DetailPlan p = w.plan(4);
    const RockPlan rp = make_rock_plan(w.rock_cells(p, 400), nullptr, 42, Relief{0.4f});
    std::array<std::uint64_t, GROUND_KIND_COUNT> counts{};
    std::set<std::uint32_t> rock_ids;
    std::uint64_t checked = 0, lines = 0, varied = 0;
    for (int yf = 400; yf < 1600; yf += 40) {
        // One fall line of the east flank: x from the crest outwards.
        std::set<std::pair<int, std::uint32_t>> seen;
        int in_line = 0;
        for (int xf = 4 * 361; xf < 4 * 420; ++xf) {
            const std::int64_t b = field_mm(p, xf, yf);
            const RockParts pa = rock_at(rp, p, xf, yf, b);
            const std::int64_t h = rock_hc(b, pa.r, rp.kq);
            const std::int64_t hl = hc_at(p, rp, xf - 1, yf), hr = hc_at(p, rp, xf + 1, yf);
            const std::int64_t hu = hc_at(p, rp, xf, yf - 1), hd = hc_at(p, rp, xf, yf + 1);
            const std::uint32_t cc = fine_control(p, xf, yf, h, hl, hr, hu, hd);
            const std::int64_t dx = hr - hl, dz = hd - hu;
            const std::int64_t r0 = fine_rock(isqrt64(dx * dx + dz * dz), p.s);
            const KindOut got = ground_kind(rp, pa, 4 * xf, 4 * yf, cc, r0);
            const OwnKind want = own_kind(42, pa, 4 * xf, 4 * yf, cc, r0);
            CHECK(got.control == want.control);
            CHECK(static_cast<int>(got.kind) == want.kind);
            ++checked;
            if (pa.w < KIND_W_MIN) {
                CHECK(got.control == cc);
                continue;
            }
            ++counts[static_cast<std::size_t>(got.kind)];
            const std::uint32_t ov = (got.control >> 22) & 31u;
            if (got.kind == GroundKind::rock) {
                rock_ids.insert(ov);
            }
            // 32 m windows of the fall line.
            seen.insert({static_cast<int>(got.kind), got.kind == GroundKind::rock ? ov : 0u});
            if (++in_line == 8) {
                ++lines;
                varied += seen.size() >= 2 ? 1u : 0u;
                seen.clear();
                in_line = 0;
            }
        }
    }
    // A snow-held vertex is never changed.
    RockParts any;
    any.w = 1000;
    const std::uint32_t snowy = (9u << 27) | (12u << 22) | (200u << 14);
    CHECK(ground_kind(rp, any, 100, 100, snowy, 255).control == snowy);
    const std::uint64_t kinds = counts[1] + counts[2] + counts[3] + counts[4];
    MESSAGE("U214: ", checked, " vertices checked; kinds rock ", counts[1], ", scree ", counts[2], ", lichen ", counts[3], ", turf ",
            counts[4], ", none ", counts[0], "; rock ids ", rock_ids.size(), "; 32 m windows ", lines, ", with two kinds or more ", varied);
    REQUIRE(kinds > 1000);
    CHECK(rock_ids.size() == 3);
    for (std::size_t k = 1; k <= 4; ++k) {
        CHECK(counts[k] * 100 >= 2 * kinds);
    }
    CHECK(varied * 100 >= 60 * lines);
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
    // Texts of 4.8 and 6.
    CHECK(rock_shading_missing_status("x") == "rock shading: off (anchor missing: x)");
    CHECK(rock_shading_refusal("maybe") == "--rock-shading maybe: on or off");
    CHECK(ground_kinds_refusal("2") == "--ground-kinds 2: on or off");
    CHECK(ground_kinds_status_text({0, 1, 2, 3, 4}) == "ground kinds: 1 rock, 2 scree, 3 lichen, 4 turf vertices");
    CHECK(parse_on_off("on") == std::optional<bool>(true));
    CHECK(!parse_on_off("yes").has_value());
}
