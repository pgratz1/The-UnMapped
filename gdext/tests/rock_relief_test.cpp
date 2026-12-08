// V3D-13 part 13a: the rock relief layer (spec docs/specs/v3d-13-mountains.md
// 4, 6 and 8.1: U198 to U204, the 13a parts of U209 to U211) on hand-made
// coarse worlds of 512 cells.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"

using namespace unmapped::terrain;

namespace {

constexpr int N = 512;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x); }
std::int64_t abs64(std::int64_t v) { return v < 0 ? -v : v; }
std::int64_t own_floor(std::int64_t a, std::int64_t b) { return (a % b != 0 && a < 0) ? a / b - 1 : a / b; }

Layout layout512() {
    std::string problem;
    const auto layout = layout_for(N, N, problem);
    REQUIRE(layout.has_value());
    return *layout;
}

// A coarse world (elevation dm, water, ground cells) and its plan.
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
    // snow: every coarse control is (type, overlay 12 at 255).
    DetailPlan plan(int s, std::uint64_t seed = 42, bool snow = false) const {
        control = build_control(layout, cells);
        if (snow) {
            for (std::size_t k = 0; k < control.size(); ++k) {
                control[k] = (static_cast<std::uint32_t>(cells.type[k]) << 27) | (12u << 22) | (255u << 14);
            }
        }
        colour.assign(4 * cells.type.size(), 0);
        for (std::size_t k = 0; k < cells.type.size(); ++k) {
            colour[4 * k] = static_cast<std::uint8_t>(60 + cells.type[k] * 10);
            colour[4 * k + 1] = 120;
            colour[4 * k + 2] = 180;
            colour[4 * k + 3] = 128;
        }
        return make_detail_plan(layout, s, seed, e, depth, cells, water, {}, control, colour, true, Look{});
    }
    RockCells rock_cells(const DetailPlan& p, std::int32_t kq, std::int32_t cal = HEIGHT_CAL_PM_TODAY) const {
        RockCellInputs in;
        in.n = N;
        in.elevation = e;
        in.hd = p.hd;
        in.cells = &cells;
        in.water = water;
        in.mw = p.factors.mw;
        in.kq = kq;
        in.cal_pm = cal;
        return build_rock_cells(in);
    }
};

// An alpine ridge along x = 384 (up to 1,200 m, alpine within 24 cells,
// heath to 60) on grassland at 50 m.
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

// The test's own value noise (V3D-06 6) and keys.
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

std::int64_t own_gate(std::int64_t x, std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) {
    if (x <= a) {
        return 0;
    }
    if (x < b) {
        return (x - a) * 1000 / (b - a);
    }
    if (x <= c) {
        return 1000;
    }
    return x < d ? (d - x) * 1000 / (d - c) : 0;
}
// r4: Lv of a bed h thick at rise p, E of a bed, T(u) - u, the bed blocks.
std::int64_t own_lv_h(std::int64_t p, std::int64_t h) {
    return std::clamp<std::int64_t>(1000 - own_floor(6000 * std::max<std::int64_t>(0, p) * 1000 + 160 * h, 320 * h), 350, 950);
}
std::int64_t own_lv(std::int64_t gd) { return own_lv_h(gd, 16000); }
std::int64_t own_e(std::int64_t h) { return std::max<std::int64_t>(150, 1000 - 13600000 / h); }
std::int64_t own_dst(std::int64_t u, std::int64_t h, std::int64_t e, std::int64_t lv) {
    const std::int64_t ul = h * lv / 1000;
    const std::int64_t rise = own_floor(h * e, 1000);
    const std::int64_t t = u <= ul ? own_floor(u * e, lv) : rise + own_floor((u - ul) * (h - rise), h - ul);
    return t - u;
}
struct OwnBed {
    std::int64_t h = 0, u = 0;
    bool weak = false;
};
OwnBed own_bed(std::uint64_t seed, std::int64_t sigma) {
    const std::int64_t j = own_floor(sigma, 128000);
    const std::int64_t off = sigma - 128000 * j;
    const std::uint64_t base = mix64(seed ^ 0x6265647331336134ull ^ (static_cast<std::uint64_t>(j) * 0x9E3779B97F4A7C15ull));
    std::int64_t wgt[8], sum = 0;
    bool weak[8];
    for (int k = 0; k < 8; ++k) {
        const std::uint64_t hh = mix64(base + static_cast<std::uint64_t>(k) + 1);
        const auto q = static_cast<std::int64_t>(hh % 1000);
        wgt[k] = 100 + 900 * q * q / 1000000;
        sum += wgt[k];
        weak[k] = (hh >> 32) % 3 == 0;
    }
    std::int64_t lo = 0, acc = 0;
    for (int k = 0; k < 8; ++k) {
        acc += wgt[k];
        const std::int64_t hi = (k + 1) * 6000 + 80000 * acc / sum;
        if (off < hi || k == 7) {
            return OwnBed{hi - lo, off - lo, weak[k]};
        }
        lo = hi;
    }
    return {};
}
struct OwnR {
    std::int64_t r = 0;
    std::int64_t c0 = 0;
    std::int64_t ls = 0;
    bool riser = false;
};
// The test's own 4.3 at omega w (per mille), drawn base gdv, unit aspect
// (ax, az) x 1024, (xm, zm) metres, world height b (mm), relief kq.
OwnR own_r(std::uint64_t seed, std::int64_t kq, std::int64_t w, std::int64_t gdv, std::int64_t ax, std::int64_t az, std::int64_t xm,
           std::int64_t zm, std::int64_t b) {
    static const std::int64_t dir[16][2] = {{1024, 0},   {946, 392},   {724, 724},   {392, 946},   {0, 1024},   {-392, 946},
                                            {-724, 724}, {-946, 392},  {-1024, 0},   {-946, -392}, {-724, -724}, {-392, -946},
                                            {0, -1024},  {392, -946},  {724, -724},  {946, -392}};
    const std::uint64_t dh = mix64(seed ^ 0x7374726174613133ull);
    const auto q = static_cast<std::size_t>(dh >> 60);
    const std::int64_t dip = 141 + static_cast<std::int64_t>((dh & 0xFFFFFFFFull) % 225);
    const std::int64_t bd = b > 0 ? own_floor(b * kq, 1000) : b;
    const std::int64_t sigma = bd + own_floor(dip * (dir[q][0] * 1000 * xm + dir[q][1] * 1000 * zm), 1024000) +
                               own_floor(16000 * own_octave(own_key(seed, 21), 640, xm, zm) + 8000 * own_octave(own_key(seed, 26), 416, xm, zm),
                                         32768);
    const OwnBed bed = own_bed(seed, sigma);
    const std::int64_t p = gdv - own_floor(320 * dip / 1000 * (dir[q][0] * ax + dir[q][1] * az), 1024 * 1024);
    const std::int64_t e = own_e(bed.h);
    const std::int64_t lv = std::max(own_lv_h(p, bed.h), e + 100);
    const std::int64_t dbed = bed.weak ? 0 : own_dst(bed.u, bed.h, e, lv);
    const std::int64_t coff = own_floor(16000 * (own_lv(std::max<std::int64_t>(0, p)) - 150), 2000);
    const std::int64_t xd = 10 * xm, zd = 10 * zm;
    // r3: blended over the two DIR16 frames either side of the aspect.
    std::int64_t best = -1, q1 = 0;
    for (std::int64_t i = 0; i < 16; ++i) {
        const std::int64_t d = dir[i][0] * ax + dir[i][1] * az;
        if (i == 0 || d > best) {
            best = d;
            q1 = i;
        }
    }
    const std::int64_t cr1 = dir[q1][0] * az - dir[q1][1] * ax;
    const std::int64_t q2 = cr1 >= 0 ? (q1 + 1) % 16 : (q1 + 15) % 16;
    const std::int64_t cr2 = abs64(dir[q2][0] * az - dir[q2][1] * ax);
    const std::int64_t w2 = abs64(cr1) + cr2 > 0 ? abs64(cr1) * 1000 / (abs64(cr1) + cr2) : 0;
    const std::int64_t fq[2] = {q1, q2}, fw[2] = {1000 - w2, w2};
    std::int64_t cc[2] = {0, 0};
    for (int i = 0; i < 2; ++i) {
        for (int f = 0; f < 2; ++f) {
            const std::int64_t dx = dir[fq[f]][0], dz = dir[fq[f]][1];
            const std::int64_t a = own_floor(-dz * xd + dx * zd, 1024) + (1 << 20);
            const std::int64_t bb = own_floor(own_floor(dx * xd + dz * zd, 1024), 6) + (1 << 20);
            cc[i] += fw[f] * (2 * abs64(own_octave(own_key(seed, 22 + i), i == 0 ? 1600 : 560, a, bb)) - 32768);
        }
        cc[i] = own_floor(cc[i], 1000);
    }
    const std::int64_t c0 = cc[0], c1 = cc[1];
    const std::int64_t gul = own_floor(GUL_AMP_MM[0] * c0 + GUL_AMP_MM[1] * c1, 32768);
    const std::int64_t kn0 = own_floor(KN_AMP_MM[0] * (32767 - 2 * abs64(own_octave(own_key(seed, 24), 640, xd, zd))) +
                                          KN_AMP_MM[1] * (32767 - 2 * abs64(own_octave(own_key(seed, 25), 240, xd, zd))),
                                      32768);
    const std::int64_t wg0 = gdv <= 45 ? 0 : gdv < 86 ? (gdv - 45) * 1000 / 41 : 1000;
    // r5 (4.6): gentle rock.
    const std::int64_t wlo = 1000 - wg0;
    const std::int64_t wst = std::max(std::min(own_gate(gdv, 68, 116, 381, 554), own_gate(p, 45, 86, 1 << 30, 1 << 30)), wlo * 700 / 1000);
    const std::int64_t wg = std::max(wg0, wlo * 500 / 1000);
    const std::int64_t kn = own_floor(kn0 * (1000 + wlo * 1000 / 1000), 1000);
    std::int64_t ls = 0;
    if (wst > 0) {
        const std::int64_t n = own_floor(2 * own_octave(own_key(seed, 27), 160, xm, zm) + own_octave(own_key(seed, 28), 64, xm, zm), 3);
        ls = std::clamp<std::int64_t>((n + 4000) * 1000 / 6000, 0, 1000) * std::clamp<std::int64_t>((c0 + 26000) * 1000 / 14000, 0, 1000) / 1000;
    }
    const std::int64_t dst = own_floor(ls * (dbed + coff), 1000);
    OwnR o;
    o.r = std::clamp<std::int64_t>(own_floor(w * (own_floor(wst * dst, 1000) + own_floor(wg * gul, 1000) + kn), 1000), -12000, 12000);
    o.c0 = c0;
    o.ls = ls;
    o.riser = !bed.weak && bed.u > bed.h * lv / 1000;
    return o;
}

std::uint64_t hash_floats(std::uint64_t h, const std::vector<float>& v) {
    for (const float f : v) {
        std::uint32_t b = 0;
        std::memcpy(&b, &f, 4);
        for (int i = 0; i < 4; ++i) {
            h ^= (b >> (8 * i)) & 0xFFu;
            h *= 0x100000001B3ull;
        }
    }
    return h;
}
std::uint64_t hash_mesh(std::uint64_t h, const WaterMeshData& d) {
    for (const auto* v : {&d.positions, &d.custom0, &d.alpha, &d.uv, &d.uv2, &d.custom1, &d.white, &d.edge, &d.rim, &d.fill}) {
        h = hash_floats(h, *v);
    }
    h ^= fnv1a64(d.indices.data(), d.indices.size() * 4);
    for (const WaterStone& s : d.stones) {
        h = hash_floats(h, {s.x, s.y, s.z, s.d, s.yaw, s.gx, s.gz, s.fill});
    }
    return h;
}
std::uint64_t hash_stones(const std::vector<WaterStone>& st) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (const WaterStone& s : st) {
        h = hash_floats(h, {s.x, s.y, s.z, s.d, s.yaw, s.keep, s.gx, s.gz, s.fill});
    }
    return h;
}

}  // namespace

TEST_CASE("U198 rock weight, L_wet and aspect (4.1)") {
    auto own_rk = [](std::int64_t g, std::int64_t type, std::int64_t mw) {
        const std::int64_t st = std::clamp<std::int64_t>((g - 224) * 1000 / 233, 0, 1000);
        const std::int64_t mt = std::max<std::int64_t>(300, std::clamp<std::int64_t>((mw - 150) * 1000 / 350, 0, 1000));
        return std::max<std::int64_t>(st, type == 9 ? 600 : 0) * mt / 1000;
    };
    for (const std::int64_t g : {223, 224, 340, 457, 600}) {
        for (const std::uint8_t type : {std::uint8_t{1}, std::uint8_t{9}}) {
            for (const std::int64_t mw : {0, 150, 330, 500, 1000}) {
                CHECK(rock_weight(g, type, false, 0, mw, 1000, 1000) == own_rk(g, type, mw));
            }
        }
    }
    CHECK(rock_weight(223, 1, false, 0, 1000, 1000, 1000) == 0);
    CHECK(rock_weight(457, 1, false, 0, 1000, 1000, 1000) == 1000);
    CHECK(rock_weight(340, 1, false, 0, 1000, 1000, 1000) == 497);
    CHECK(rock_weight(457, 1, false, 0, 0, 1000, 1000) == 300);  // the m_t floor
    CHECK(rock_weight(600, 9, false, 1, 1000, 1000, 1000) == 0);  // wet
    CHECK(rock_weight(600, 9, true, 0, 1000, 1000, 1000) == 0);   // painted
    CHECK(rock_weight(600, 9, false, 0, 1000, 200, 1000) == 0);   // low
    CHECK(rock_weight(600, 9, false, 0, 1000, 201, 1000) == 1000);
    CHECK(rock_weight(600, 13, false, 0, 1000, 1000, 1000) == 0);  // not land
    CHECK(lwet_ramp(12) == 0);
    CHECK(lwet_ramp(18) == 500);
    CHECK(lwet_ramp(24) == 1000);
    // Aspect: flat (1024, 0); planes falling to +x, -x, +z, -z.
    for (int dir = 0; dir < 5; ++dir) {
        World w;
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int t = dir == 0 ? 0 : dir == 1 ? -x : dir == 2 ? x : dir == 3 ? -y : y;
                w.e[at(x, y)] = static_cast<std::int16_t>(10000 + 10 * t);
            }
        }
        const DetailPlan p = w.plan(8);
        const RockCells rc = w.rock_cells(p, 1000);
        const std::size_t k = at(256, 256);
        const int want[5][2] = {{1024, 0}, {1024, 0}, {-1024, 0}, {0, 1024}, {0, -1024}};
        CHECK(rc.ax[k] == want[dir][0]);
        CHECK(rc.az[k] == want[dir][1]);
    }
}

TEST_CASE("U199 strata: ledge share, beds, T, d_st, gates, DIR16") {
    // Lv of the 16 m reference bed at gdv 0, 56, 116, 185, 320, 554, 2000 (rounded, clamped at both ends).
    const std::int64_t gds[] = {0, 56, 116, 185, 320, 554, 2000};
    const std::int64_t lvs[] = {950, 934, 864, 783, 625, 351, 350};
    for (int i = 0; i < 7; ++i) {
        CHECK(ledge_share(gds[i]) == lvs[i]);
        CHECK(ledge_share(gds[i]) == own_lv(gds[i]));
    }
    CHECK(bed_rise_pm(6000) == 150);
    CHECK(bed_rise_pm(16000) == 150);
    CHECK(bed_rise_pm(36000) == 623);
    for (const std::int64_t h : {std::int64_t{6000}, std::int64_t{11000}, std::int64_t{16000}, std::int64_t{36000}, std::int64_t{53000}}) {
        const std::int64_t e = bed_rise_pm(h);
        CHECK(e == own_e(h));
        for (const std::int64_t p : gds) {
            const std::int64_t lv = std::max(ledge_share_h(p, h), e + 100);
            CHECK(ledge_share_h(p, h) == own_lv_h(p, h));
            const std::int64_t ul = h * lv / 1000;
            for (const std::int64_t u : {std::int64_t{0}, ul - 1, ul, h - 1}) {
                CHECK(strata_d(u, h, e, lv) == own_dst(u, h, e, lv));
            }
            // T(0) = 0 and T(h) = h: d is 0 at both bed edges, so beds of any
            // thickness, weak or not, join without a step.
            CHECK(strata_t(0, h, e, lv) == 0);
            CHECK(strata_t(h, h, e, lv) == h);
            CHECK(strata_d(h - 1, h, e, lv) <= 0);
            CHECK(abs64(strata_d(h - 1, h, e, lv)) <= (h - h * e / 1000) / std::max<std::int64_t>(1, h - ul) + 2);
            // The riser rises at most ST_RISE_MAX_MM (+1 mm rounding), and below the ledge's top d is never positive.
            CHECK(h - own_floor(h * e, 1000) <= 13601);
            std::int64_t worst = 0;
            for (std::int64_t u = 0; u < h; u += 7) {
                CHECK(strata_d(u, h, e, lv) <= 0);
                worst = std::max(worst, abs64(strata_d(u, h, e, lv)));
            }
            CHECK(worst <= 13600);
        }
    }
    // The riser of 4.3's table: 6,000 +- 50 mm wide at p 56 to 554 on a 16 m bed.
    for (std::int64_t gd = 56; gd <= 554; ++gd) {
        const double width = static_cast<double>(1000 - ledge_share(gd)) * 16.0 * 320.0 / static_cast<double>(gd);
        CHECK(std::abs(width - 6000.0) <= 50.0);
    }
    // Bed blocks: eight beds of at least 6 m filling 128 m; over 512 blocks of seeds 0 and 42 the
    // thickness runs about 6 to 36 m with a mean of 16 m, a third weak.
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{42}}) {
        std::int64_t lo = 1 << 30, hi = 0, weak = 0, n = 0, over30 = 0, under9 = 0;
        for (std::int64_t j = -256; j < 256; ++j) {
            const BedBlock b = bed_block(seed, j);
            CHECK(b.start[0] == 0);
            CHECK(b.start[8] == 128000);
            for (std::size_t k = 0; k < 8; ++k) {
                const std::int64_t h = b.start[k + 1] - b.start[k];
                CHECK(h >= 6000);
                lo = std::min(lo, h);
                hi = std::max(hi, h);
                over30 += h > 30000 ? 1 : 0;
                under9 += h < 9000 ? 1 : 0;
                weak += (b.weak >> k) & 1u;
                ++n;
                const OwnBed ob = own_bed(seed, j * 128000 + b.start[k]);
                CHECK(ob.h == h);
                CHECK(ob.u == 0);
                CHECK(ob.weak == (((b.weak >> k) & 1u) != 0));
            }
        }
        MESSAGE("U199 seed ", seed, ": beds ", lo, " to ", hi, " mm, ", over30, " over 30 m, ", under9, " under 9 m, ", weak, " of ", n, " weak");
        CHECK(lo < 9000);
        CHECK(hi > 30000);
        CHECK(weak * 1000 >= 280 * n);
        CHECK(weak * 1000 <= 390 * n);
    }
    // The world's dip: 8 to 20 deg.
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        CHECK(strata_dip_pm(seed) >= 141);
        CHECK(strata_dip_pm(seed) <= 365);
    }
    CHECK(gate_st(68) == 0);
    CHECK(gate_st(92) == 500);
    CHECK(gate_st(116) == 1000);
    CHECK(gate_st(381) == 1000);
    CHECK(gate_st(554) == 0);
    CHECK(gate_g(45) == 0);
    CHECK(gate_g(86) == 1000);
    CHECK(gate_g(5000) == 1000);
    CHECK(gate_p(45) == 0);
    CHECK(gate_p(86) == 1000);
    CHECK(ledge_gully_fade(-26000) == 0);
    CHECK(ledge_gully_fade(-19000) == 500);
    CHECK(ledge_gully_fade(-12000) == 1000);
    for (const auto& d : DIR16) {
        const double len = std::sqrt(static_cast<double>(d[0]) * d[0] + static_cast<double>(d[1]) * d[1]);
        CHECK(std::abs(len - 1024.0) <= 2.0);
    }
    CHECK(slope_degrees(0) == 0);
    CHECK(slope_degrees(320) == 45);
    CHECK(slope_degrees(319) == 44);
    CHECK(slope_degrees(116) == 19);
    CHECK(slope_degrees(117) == 20);
}

TEST_CASE("U200 gullies and knobs against the test's own copy") {
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{42}}) {
        for (const std::int32_t kq : {1000, 400}) {
            RockCells rc;
            rc.kq = kq;
            const RockPlan rp = make_rock_plan(rc, nullptr, seed, Relief{static_cast<float>(kq) / 1000.0f});
            for (int i = 0; i < 64; ++i) {
                const std::int64_t xm = 100 + 97 * i, zm = 300 + 61 * i;
                const std::int64_t gdv = 30 + 9 * i;
                const double ang = 0.4 * i;
                const auto ax = static_cast<std::int64_t>(std::lround(1024.0 * std::cos(ang)));
                const auto az = static_cast<std::int64_t>(std::lround(1024.0 * std::sin(ang)));
                const std::int64_t b = 400000 + 1733 * i;
                const RockParts got = rock_terms(rp, 1000, gdv, ax, az, xm, zm, b);
                const OwnR want = own_r(seed, kq, 1000, gdv, ax, az, xm, zm, b);
                CHECK(got.r == want.r);
                CHECK(got.c0 == want.c0);
                CHECK(got.ls == want.ls);
                CHECK(got.riser == want.riser);
            }
        }
    }
}

TEST_CASE("U201 R: bounds, zeros, recorded hashes") {
    const World w = alpine_world();
    for (const std::int32_t kq : {1000, 400}) {
        const DetailPlan p = w.plan(4);
        const RockPlan rp = make_rock_plan(w.rock_cells(p, kq), nullptr, 42, Relief{static_cast<float>(kq) / 1000.0f});
        std::uint64_t h = 0xCBF29CE484222325ull;
        std::uint64_t nonzero = 0;
        for (int yf = 1000; yf < 1100; ++yf) {
            for (int xf = 4 * 300; xf < 4 * 470; ++xf) {
                const std::int64_t b = field_mm(p, xf, yf);
                const RockParts r = rock_at(rp, p, xf, yf, b);
                CHECK(abs64(r.r) <= ROCK_MAX_MM);
                if (rock_omega(rp, p, xf, yf) == 0) {
                    CHECK(r.r == 0);
                }
                nonzero += r.r != 0 ? 1u : 0u;
                const std::int32_t v = r.r;
                h ^= fnv1a64(&v, 4);
                h *= 0x100000001B3ull;
            }
        }
        CHECK(nonzero > 10000);
        MESSAGE("U201 kq ", kq, ": FNV ", h, ", ", nonzero, " vertices with R != 0");
        // Recorded with GCC 2026-12-07, r5 (the dome terms of 4.6; integer only: the same on every compiler).
        CHECK(h == (kq == 1000 ? 8251086388730304184ull : 6022616402608645527ull));
    }
    // omega 0 gives R = 0 (tau 0 and pad 0 enter through omega).
    RockCells rc;
    const RockPlan rp = make_rock_plan(rc, nullptr, 42, Relief{});
    CHECK(rock_terms(rp, 0, 200, 1024, 0, 100, 100, 500000).r == 0);
}

TEST_CASE("U202 the water is untouched: bytes equal with the rock relief on and off, R = 0 within 24 m of water") {
    // The alpine ridge with a river from its crest east into the sea at x >= 480 and a lake on the west flank.
    World w = alpine_world();
    std::vector<std::uint8_t> flow(static_cast<std::size_t>(N) * N, 8), river(static_cast<std::size_t>(N) * N, 0);
    std::vector<std::uint32_t> accum(static_cast<std::size_t>(N) * N, 1), lake(static_cast<std::size_t>(N) * N, 0);
    for (int y = 0; y < N; ++y) {
        for (int x = 480; x < N; ++x) {
            w.water[at(x, y)] = 3;
            w.e[at(x, y)] = -50;
            w.cells.type[at(x, y)] = 14;
        }
    }
    for (int x = 386; x < 480; ++x) {
        const std::size_t k = at(x, 256);
        w.water[k] = 1;
        flow[k] = 0;
        river[k] = static_cast<std::uint8_t>(1 + (x - 386) / 16);
        accum[k] = static_cast<std::uint32_t>(489 * (1 + 3 * (x - 386)));
    }
    for (int y = 120; y < 130; ++y) {
        for (int x = 340; x < 350; ++x) {
            w.water[at(x, y)] = 2;
            lake[at(x, y)] = 1;
            w.depth[at(x, y)] = 40;
            w.cells.type[at(x, y)] = 13;
        }
    }
    const int s = 8;
    DetailPlan p = w.plan(s);
    WaterInputs in;
    in.n = N;
    in.water = w.water;
    in.water_depth = w.depth;
    in.flow_dir = flow;
    in.flow_accum = accum;
    in.river = river;
    in.lake = lake;
    in.elevation = w.e;
    in.ground_type = w.cells.type;
    const Relief rel{0.4f};
    WaterBuild b;
    b.in = &in;
    b.relief = rel;
    b.detail = true;
    b.seed = 42;
    b.grid.v = p.v;
    b.grid.s_mm = 1000 * s;
    b.grid.origin_mm = -8000 * N;
    const DetailPlan* pp = &p;
    b.field = [pp](int x, int y) { return field_mm(*pp, x, y); };
    const WaterModel m = build_water_model(b);
    REQUIRE(!m.net.pieces.empty());
    p.water = &m;
    const RockPlan rp = make_rock_plan(w.rock_cells(p, relief_kq(rel.k)), &m, 42, rel);
    // R = 0 within 24 m of every piece and level vertex.
    std::uint64_t near = 0, rocky_beyond = 0;
    for (int yf = 0; yf < p.v; ++yf) {
        for (int xf = 4 * 40; xf < p.v; ++xf) {
            const PointMm v = m.vertex_mm(xf, yf);
            bool close = m.level_at_vertex(xf, yf) != NO_LEVEL;
            for (const std::uint32_t id : m.pieces_near(v)) {
                const Piece& pc = m.net.pieces[id];
                const PieceHit hh = piece_hit(pc, v);
                close = close || hh.r <= width_at(pc, hh) / 2 + 24000;
            }
            if (!close) {
                continue;
            }
            ++near;
            CHECK(rock_omega(rp, p, xf, yf) == 0);
        }
    }
    for (int xf = 4 * 386 / 2; xf < 4 * 420 / 2; ++xf) {
        rocky_beyond += rock_omega(rp, p, xf, 256 * 2 + 28) > 0 ? 1u : 0u;  // 224 m from the stream (its gap at s 8: 205 m)
    }
    MESSAGE("U202 vertices near water ", near, ", rocky at 224 m ", rocky_beyond);
    CHECK(near > 1000);
    CHECK(rocky_beyond > 10);
    // The drawn fields with and without the layer; the water read from each.
    GroundField off = build_ground_field(p);
    apply_relief(rel, off.heights);
    off.relief = rel;
    p.rock = &rp;
    const GroundField on = build_ground_field(p);
    REQUIRE(!on.rock.empty());
    std::uint64_t differ = 0, differ_r0 = 0;
    for (std::size_t k = 0; k < on.heights.size(); ++k) {
        const int xf = static_cast<int>(k % static_cast<std::size_t>(p.v)), yf = static_cast<int>(k / static_cast<std::size_t>(p.v));
        if (on.heights[k] != off.heights[k]) {
            ++differ;
            differ_r0 += on.rock.at(xf, yf) == 0 ? 1u : 0u;
        }
    }
    CHECK(differ > 1000);
    CHECK(differ_r0 == 0);  // drawn = V3D-12's drawn where R = 0
    std::uint64_t h_on = 0xCBF29CE484222325ull, h_off = h_on;
    const int tiles = surface_tiles(m);
    for (int tz = 0; tz < tiles; ++tz) {
        for (int tx = 0; tx < tiles; ++tx) {
            for (int band = 0; band < 3; ++band) {
                for (int lod = 0; lod < 2; ++lod) {
                    h_on = hash_mesh(h_on, ribbon_tile(m, on, tx, tz, band, lod));
                    h_off = hash_mesh(h_off, ribbon_tile(m, off, tx, tz, band, lod));
                }
            }
        }
    }
    CHECK(h_on == h_off);
    std::vector<std::uint32_t> all(m.net.pieces.size());
    for (std::size_t i = 0; i < all.size(); ++i) {
        all[i] = static_cast<std::uint32_t>(i);
    }
    std::vector<WaterStone> s_on = spring_stones(m, on, 42), s_off = spring_stones(m, off, 42);
    channel_stones(m, on, all, s_on);
    channel_stones(m, off, all, s_off);
    pool_stones(m, pool_shore(m, on), on, s_on);
    pool_stones(m, pool_shore(m, off), off, s_off);
    joint_stones(m, on, s_on);
    joint_stones(m, off, s_off);
    CHECK(hash_stones(s_on) == hash_stones(s_off));
    const SeaTexture t_on = sea_texture(m, b.field, on), t_off = sea_texture(m, b.field, off);
    CHECK(t_on.rg == t_off.rg);
}

TEST_CASE("U203 slope: drawn steps between neighbours") {
    const World w = alpine_world();
    for (const float k : {1.0f, 0.4f}) {
        DetailPlan p = w.plan(4);
        const RockPlan rp = make_rock_plan(w.rock_cells(p, relief_kq(k)), nullptr, 42, Relief{k});
        p.rock = &rp;
        const int y0 = 900, y1 = 1000;
        std::vector<float> h(static_cast<std::size_t>(p.v) * static_cast<std::size_t>(p.v));
        build_detail_band(p, y0, y1, h, {}, {});
        std::int64_t worst = 0, worst_r = 0;
        const auto H = [&](int xx, int yy) {
            return static_cast<std::int64_t>(
                std::lround(h[static_cast<std::size_t>(yy) * static_cast<std::size_t>(p.v) + static_cast<std::size_t>(xx)] * 1000.0f));
        };
        const auto R = [&](int xx, int yy) { return static_cast<std::int64_t>(rock_at(rp, p, xx, yy, field_mm(p, xx, yy)).r); };
        for (int y = y0; y + 1 < y1; ++y) {
            for (int x = 4 * 300; x < 4 * 470; ++x) {
                worst = std::max({worst, abs64(H(x + 1, y) - H(x, y)), abs64(H(x, y + 1) - H(x, y))});
                if (x % 5 == 0) {
                    const std::int64_t r = R(x, y);
                    worst_r = std::max({worst_r, abs64(R(x + 1, y) - r), abs64(R(x, y + 1) - r)});
                }
            }
        }
        MESSAGE("U203 k ", k, ": worst drawn step ", worst, " mm, R alone ", worst_r, " mm");
        // r3: 16 m at the target; at k 1 (the look being abandoned) the
        // fixture's own base already steps 11 m, so the bound there is R's.
        if (k < 1.0f) {
            CHECK(worst <= 16000);
        }
        // r4: at k 1 the 16 m gullies of 4.3 step R by up to 11.5 m on this fixture; the 10 m bound is the target's.
        CHECK(worst_r <= (k < 1.0f ? 10000 : 12000));
    }
}

TEST_CASE("U204 relief: drawn, Hc and control where R = 0") {
    CHECK(rock_hc(100000, 3000, 400) == 107500);
    CHECK(rock_hc(100000, -3001, 400) == 100000 - 7503);
    CHECK(rock_hc(100000, 2500, 1000) == 102500);
    const Relief rel{0.4f};
    CHECK(std::abs(rock_drawn(rel, 500000, 1234) - (rel.map(500.0f) + 1.234f)) <= 0.001f);
    CHECK(rock_drawn(rel, 500000, 0) == rel.map(500.0f));
    const World w = alpine_world();
    std::array<std::vector<std::uint32_t>, 2> ctl;
    std::array<std::vector<std::int32_t>, 2> rr;
    const int y0 = 1200, y1 = 1232;
    std::size_t i = 0;
    for (const float k : {1.0f, 0.4f}) {
        DetailPlan p = w.plan(4);
        const RockPlan rp = make_rock_plan(w.rock_cells(p, relief_kq(k)), nullptr, 42, Relief{k});
        p.rock = &rp;
        const std::size_t total = static_cast<std::size_t>(p.v) * static_cast<std::size_t>(p.v);
        std::vector<float> h(total);
        std::vector<std::uint32_t> c(total);
        std::vector<std::uint8_t> o(4 * total);
        build_detail_band(p, y0, y1, h, c, o);
        ctl[i] = c;
        rr[i].assign(total, 0);
        for (int y = y0 - 1; y <= y1; ++y) {
            for (int x = 0; x < p.v; ++x) {
                const std::int64_t b = field_mm(p, x, y);
                const RockParts r = rock_at(rp, p, x, y, b);
                rr[i][static_cast<std::size_t>(y) * static_cast<std::size_t>(p.v) + static_cast<std::size_t>(x)] = r.r;
                if (y >= y0 && y < y1) {
                    const float got = h[static_cast<std::size_t>(y) * static_cast<std::size_t>(p.v) + static_cast<std::size_t>(x)];
                    const float want = Relief{k}.map(static_cast<float>(b) / 1000.0f) + static_cast<float>(r.r) / 1000.0f;
                    CHECK(std::abs(got - want) <= 0.001f);
                }
            }
        }
        ++i;
    }
    const int v = 4 * N;
    std::uint64_t compared = 0, differ = 0;
    for (int y = y0; y < y1; ++y) {
        for (int x = 1; x + 1 < v; ++x) {
            bool calm = true;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const std::size_t q = static_cast<std::size_t>(y + dy) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x + dx);
                    calm = calm && rr[0][q] == 0 && rr[1][q] == 0;
                }
            }
            if (calm) {
                const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x);
                differ += ctl[0][k] != ctl[1][k] ? 1u : 0u;
                ++compared;
            }
        }
    }
    CHECK(compared > 10000);
    CHECK(differ == 0);
}

TEST_CASE("U209 rock relief options and texts (13a)") {
    CHECK(parse_rock_relief("on") == std::optional<bool>(true));
    CHECK(parse_rock_relief("off") == std::optional<bool>(false));
    CHECK(!parse_rock_relief("yes"));
    CHECK(rock_relief_refusal("yes") == "--rock-relief yes: on or off");
    CHECK(parse_look_v3d12("mountains"));
    CHECK(!parse_look_v3d12("water"));
    CHECK(look_v3d12_refusal("water") == "--look-v3d12 water: mountains");
    CHECK(std::string(ROCK_RELIEF_OFF_STATUS) == "rock relief: off");
    RockReliefStats s;
    s.vertices = 1234;
    s.total = 10000;
    s.rms_m = 2.345;
    s.build_ms = 171.4;
    CHECK(rock_relief_status_text(s) == "rock relief: 1234 vertices (12.3%), rms 2.35 m; built in 171 ms");
    RockCover c;
    c.cells = 81127;
    c.strata_pm = 965;
    c.ledges_pm = 512;
    c.gullies_pm = 984;
    c.deciles = {23, 25, 27, 29, 32, 34, 37, 41, 45};
    CHECK(rock_cover_text(c) == "rock cover: 81127 cells with rk >= 500; strata 965 permille, ledges 512 permille, gullies 984 permille; "
                                "drawn slope deciles 23 25 27 29 32 34 37 41 45 deg");
    CHECK(rock_cover_status_text(c) == "rock cover: strata 965 permille, ledges 512 permille, gullies 984 permille");
    CHECK(relief_kq(0.4f) == 400);
    CHECK(relief_kq(1.0f) == 1000);
    CHECK(relief_kq(0.35f) == 350);
    CHECK(height_cal(224, 400) == 90);
    CHECK(height_cal(457, 400) == 183);
    CHECK(height_cal(200, 400) == 80);
    CHECK(height_cal(224, 1000) == 224);
}

TEST_CASE("U210 shading: snow on ledges, rock on risers, darkening") {
    // Planes under the snow line whose drawn base at k 0.4 is 20 and 30 deg
    // (world tan 0.910 and 1.443), alpine, rising along +x from x 150 to 250.
    for (const std::int64_t rise : {std::int64_t{1456}, std::int64_t{2309}}) {  // dm per cell x 10
        World w;
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int t = std::clamp(x, 150, 250) - 150;
                w.e[at(x, y)] = static_cast<std::int16_t>(1000 + rise * t / 10);
                w.cells.type[at(x, y)] = 9;
            }
        }
        // r4: a seed whose beds rise across this face (dip direction x >= 0.7: p >= gd), so the face is a scarp.
        std::uint64_t seed = 42;
        while (DIR16[static_cast<std::size_t>(strata_dip(seed))][0] < 724) {
            ++seed;
        }
        for (const float k : {0.4f, 1.0f}) {
            DetailPlan p = w.plan(4, seed, true);
            const RockPlan rp = make_rock_plan(w.rock_cells(p, relief_kq(k)), nullptr, seed, Relief{k});
            const std::size_t total = static_cast<std::size_t>(p.v) * static_cast<std::size_t>(p.v);
            const int y0 = 1000, y1 = 1064;
            std::vector<float> h(total);
            std::vector<std::uint32_t> c_off(total), c_on(total);
            std::vector<std::uint8_t> o_off(4 * total), o_on(4 * total);
            build_detail_band(p, y0, y1, h, c_off, o_off);
            p.rock = &rp;
            build_detail_band(p, y0, y1, h, c_on, o_on);
            std::uint64_t ledges = 0, ledge_snow = 0, risers = 0, riser_rock = 0, dark_checked = 0, dark_bad = 0, snow_dark = 0;
            const auto parts = [&](int x, int y) { return rock_at(rp, p, x, y, field_mm(p, x, y)); };
            for (int y = y0 + 1; y + 1 < y1; ++y) {
                for (int x = 4 * 180; x < 4 * 220; ++x) {
                    const std::size_t kk = static_cast<std::size_t>(y) * static_cast<std::size_t>(p.v) + static_cast<std::size_t>(x);
                    const RockParts r = parts(x, y);
                    const std::uint32_t cc = c_on[kk];
                    const std::uint32_t overlay = (cc >> 22) & 0x1F, blend = (cc >> 14) & 0xFF;
                    const bool snow = overlay == 12 && blend >= 128;
                    const bool rock = overlay != 12 && blend >= 128;
                    bool ledge5 = !r.riser;
                    for (const auto& [dx, dy] : {std::pair{-1, 0}, std::pair{1, 0}, std::pair{0, -1}, std::pair{0, 1}}) {
                        ledge5 = ledge5 && !parts(x + dx, y + dy).riser;
                    }
                    if (ledge5 && r.w_st == 1000 && r.ls == 1000) {
                        ++ledges;
                        ledge_snow += snow ? 1u : 0u;
                    }
                    if (r.riser && r.w_st == 1000 && r.ls == 1000) {
                        ++risers;
                        riser_rock += rock ? 1u : 0u;
                    }
                    // Darkening against the test's own copy.
                    const std::int64_t m = std::max<std::int64_t>(0, -static_cast<std::int64_t>(r.c0));
                    const std::int64_t dk =
                        static_cast<std::int64_t>(r.w) * (110 * m * r.w_g / (32768 * 1000) + (r.riser ? 28 * r.w_st / 1000 * r.ls / 1000 : 0)) / 1000;
                    for (std::size_t ch = 0; ch < 3; ++ch) {
                        const std::int64_t base = o_off[4 * kk + ch];
                        const std::int64_t want = snow ? base : (base * (255 - dk) + 127) / 255;
                        dark_bad += o_on[4 * kk + ch] != want ? 1u : 0u;
                    }
                    ++dark_checked;
                    snow_dark += snow && std::memcmp(&o_on[4 * kk], &o_off[4 * kk], 4) != 0 ? 1u : 0u;
                }
            }
            MESSAGE("U210 rise ", rise, " k ", k, ": ledges ", ledge_snow, " of ", ledges, " snow; risers ", riser_rock, " of ", risers, " rock");
            // r3: at the target nearly every ledge is snow; risers are rock
            // where the weight is full (the 30 deg base: s_t 1000); on the
            // 20 deg base the alpine weight a_t 600 leaves risers 8 m high,
            // some still snow. At k 1 the V3D-06 noise moves ledges and
            // risers off the coarse slope (printed; ledges still snow).
            // r4: a thick bed's riser stops at 13.6 m and its ledge takes the
            // rest of the bed, so some ledges slope enough to shed snow, and a
            // thin bed's riser is lower (5 m) and may hold some: the bounds are
            // shares, measured on these fixtures with a margin.
            CHECK(ledge_snow * 100 >= 85 * ledges);
            if (k < 1.0f) {
                CHECK(ledges > 100);
                CHECK(risers > 100);
                CHECK(riser_rock * 100 >= (rise > 2000 ? 82 : 70) * risers);
            }
            CHECK(dark_checked > 1000);
            CHECK(dark_bad == 0);
            CHECK(snow_dark == 0);
        }
    }
}

TEST_CASE("U211 height calibration: a lowered world at k 1 against today's at k 0.4") {
    const World a = alpine_world();
    World b = alpine_world();
    for (std::size_t k = 0; k < b.e.size(); ++k) {
        if (b.e[k] > 0) {
            b.e[k] = static_cast<std::int16_t>(own_floor(400 * static_cast<std::int64_t>(a.e[k]), 1000));
        }
    }
    const DetailPlan pa = a.plan(4);
    const DetailPlan pb = b.plan(4);
    // The mountain weight of V3D-06 reads heights unscaled (spec 15.2, later);
    // both read today's here, so that 4.1's own rules are what is compared.
    RockCellInputs ia;
    ia.n = N;
    ia.elevation = a.e;
    ia.hd = pa.hd;
    ia.cells = &a.cells;
    ia.water = a.water;
    ia.mw = pa.factors.mw;
    ia.kq = 400;
    ia.cal_pm = 1000;
    RockCellInputs ib = ia;
    ib.elevation = b.e;
    ib.hd = pb.hd;
    ib.kq = 1000;
    ib.cal_pm = 400;
    const RockCells ca = build_rock_cells(ia), cb = build_rock_cells(ib);
    std::int64_t worst_gd = 0, worst_rk = 0, worst_gate = 0, worst_lv = 0;
    for (std::size_t k = 0; k < ca.rk.size(); ++k) {
        worst_gd = std::max<std::int64_t>(worst_gd, std::abs(ca.gd[k] - cb.gd[k]));
        worst_rk = std::max<std::int64_t>(worst_rk, std::abs(ca.rk[k] - cb.rk[k]));
        worst_gate = std::max({worst_gate, abs64(gate_st(ca.gd[k]) - gate_st(cb.gd[k])), abs64(gate_g(ca.gd[k]) - gate_g(cb.gd[k]))});
        worst_lv = std::max(worst_lv, abs64(ledge_share(ca.gd[k]) - ledge_share(cb.gd[k])));
    }
    MESSAGE("U211 worst gd ", worst_gd, ", rk ", worst_rk, ", gates ", worst_gate, ", Lv ", worst_lv);
    CHECK(worst_gd <= 1);
    CHECK(worst_rk <= 15);
    CHECK(worst_gate <= 15);
    CHECK(worst_lv <= 15);
    // R on the same base shape (the world heights B and fdiv(400 B, 1000)).
    const RockPlan ra = make_rock_plan(ca, nullptr, 42, Relief{0.4f});
    const RockPlan rb = make_rock_plan(cb, nullptr, 42, Relief{1.0f});
    std::int64_t worst_r = 0;
    for (int yf = 1000; yf < 1040; ++yf) {
        for (int xf = 4 * 330; xf < 4 * 440; xf += 3) {
            const std::int64_t up = upsample_mm(pa.hd, N, 4, xf, yf);
            const RockParts r1 = rock_at(ra, pa, xf, yf, up);
            const RockParts r2 = rock_at(rb, pb, xf, yf, own_floor(400 * up, 1000));
            worst_r = std::max(worst_r, abs64(r1.r - r2.r));
        }
    }
    MESSAGE("U211 worst R ", worst_r, " mm");
    CHECK(worst_r <= 100);
}

TEST_CASE("U212 strata are not regular: riser spacing along the fall line, ledges that stop") {
    // r4: on the alpine fixture at k 0.4, along fall lines (rows of constant z
    // across the ridge's east flank) the spacings between successive riser feet
    // of full-strength ledges are not all within 20 % of each other; and the
    // flank holds ledge-free rock (ledge strength 0) as well as full ledges.
    const World w = alpine_world();
    DetailPlan p = w.plan(4);
    const RockPlan rp = make_rock_plan(w.rock_cells(p, relief_kq(0.4f)), nullptr, 42, Relief{0.4f});
    std::uint64_t rows = 0, irregular = 0, rock = 0, none = 0, full = 0;
    for (int yf = 600; yf < 1400; yf += 40) {
        std::vector<int> feet;
        bool was = false;
        for (int xf = 4 * 386; xf < 4 * 440; ++xf) {
            const RockParts r = rock_at(rp, p, xf, yf, field_mm(p, xf, yf));
            if (r.w_st >= 500) {
                ++rock;
                none += r.ls == 0 ? 1u : 0u;
                full += r.ls == 1000 ? 1u : 0u;
            }
            const bool on = r.riser && r.ls >= 500 && r.w_st >= 500;
            if (on && !was) {
                feet.push_back(xf);
            }
            was = on;
        }
        if (feet.size() < 3) {
            continue;
        }
        ++rows;
        int lo = 1 << 30, hi = 0;
        for (std::size_t i = 1; i < feet.size(); ++i) {
            lo = std::min(lo, feet[i] - feet[i - 1]);
            hi = std::max(hi, feet[i] - feet[i - 1]);
        }
        irregular += 10 * hi > 12 * lo ? 1u : 0u;
    }
    MESSAGE("U212 rows with 3 or more risers ", rows, ", irregular ", irregular, "; strata vertices ", rock, ", no ledge ", none, ", full ", full);
    CHECK(rows >= 5);
    CHECK(irregular == rows);
    CHECK(none * 10 >= rock);
    CHECK(full * 10 >= rock);
}
