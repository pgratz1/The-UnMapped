// P6-07a rock character (docs/specs/p6-07a-rock-character.md r1), 18.1 `worldgen-tests-rock-unit`: s(t) at 0, 1, 200,
// 399; the warp's rounding at +-0.5; the worked example of 5.4 with injected draws; a tie to the smaller id; the edge
// clamp; the exactness bound of 5.2 (brute force over all sites on random points); the speckle pass on hand grids;
// mid-rank with ties; pick at r = 0 and T - 1; density at u = 0, 249, 250, 999; the reroll and the floor on the hand
// grids (worldgen/tests/data/rock/grids.txt: a donor tie, no donor, a type with base 0).
//
// The port's cases (p6_07a_checks.hpp) run now; the library's pure functions of 10 are compared with the port after
// integration. The library has no seam for injected draws, a hand-made R or hand-made features (10 lists none), so the
// worked example, the hand grids and the floor are the port's alone (R-5); the engine meets them through RK5 and RK6 on
// generated worlds.

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07a_api.hpp"

namespace {

using namespace p607a_f;

const std::vector<Grid>& grids() {
    static const std::vector<Grid> g = parse_grids();
    return g;
}
// A fixed sequence of points in map metres (an LCG, as the reference's lcg_points).
std::vector<std::pair<I64, I64>> points(I64 n, int count, U64 seed) {
    std::vector<std::pair<I64, I64>> out;
    U64 x = seed;
    for (int k = 0; k < count; ++k) {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
        const I64 X = static_cast<I64>((x >> 20) % static_cast<U64>(16 * n));
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
        const I64 Y = static_cast<I64>((x >> 20) % static_cast<U64>(16 * n));
        out.emplace_back(X, Y);
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-07a 5.1: s(t) at 0, 1, 8, 200, 399, rising; L at 512, 1024, 2048") {
    CHECK(s_weight(0) == 0);
    CHECK(s_weight(1) == 0);
    CHECK(s_weight(8) == 4);
    CHECK(s_weight(200) == 2048);
    CHECK(s_weight(399) == 4095);
    for (I64 t = 0; t < 399; ++t) CHECK(s_weight(t) <= s_weight(t + 1));
    CHECK(lattice(512) == 13);
    CHECK(lattice(1024) == 26);
    CHECK(lattice(2048) == 52);
    if (!p607aapi::live()) return;
    for (const I64 n : {1, 40, 41, 512, 1024, 2048}) CHECK(p607aapi::engine_lattice(n) == lattice(n));
}

TEST_CASE("P6-07a 5.1, 12: the warp rounds half up with floor division, also below zero") {
    // W = +-2^23 is exactly +-0.5 m: +0.5 rounds to 1, -0.5 to 0, a hair below -0.5 to -1
    const I64 h = I64{1} << 23, one = I64{1} << 24;
    CHECK(p607a_f::fdiv(h + h, one) == 1);
    CHECK(p607a_f::fdiv(-h + h, one) == 0);
    CHECK(p607a_f::fdiv(-h - 1 + h, one) == -1);
    CHECK(p607a_f::fdiv(I64{-1}, I64{1000}) == -1);
    CHECK(p607a_f::fdiv(I64{-1000}, I64{1000}) == -1);
    CHECK(p607a_f::fdiv(I64{-1001}, I64{1000}) == -2);
    CHECK(p607a_f::fmod(I64{-1}, I64{400}) == 399);
    // constant node values: the warp is the value itself (the weights sum to 4096^2)
    for (const I64 c : {-120, -45, -1, 0, 1, 60, 120}) {
        const NodeFn v = [c](I64, I64, I64) { return c; };
        for (const auto& [X, Y] : points(512, 20, 7)) CHECK(warp_scalar(v, 0, X, Y) == c);
    }
    // node values -1 and 0 halfway: W = -2048 * 4096 * 4096 / 2 ... a mixed case worked by hand: v(a,b) = -1, others 0,
    // at tx = ty = 200 (sx = sy = 2048): W = -1 * 2048 * 2048 = -4194304, (W + 2^23) div 2^24 = 0
    const NodeFn half = [](I64, I64 a, I64 b) { return (a == 0 && b == 0) ? I64{-1} : I64{0}; };
    CHECK(warp_scalar(half, 0, 200, 200) == 0);
    const NodeFn neg = [](I64, I64 a, I64) { return a == 0 ? I64{-120} : I64{-119}; };
    // A = -120 * 2048 - 119 * 2048 = -489472; W = A * 4096 = -2004877312; (W + 8388608) div 16777216 = -119 (-118.999...)
    CHECK(warp_scalar(neg, 0, 200, 0) == -119);
    if (!p607aapi::live()) return;
    for (const std::uint64_t seed : {0ULL, 42ULL}) {
        const NodeFn v = world_nodes(seed);
        for (const auto& [X, Y] : points(1024, 200, seed + 3)) {
            CHECK(p607aapi::engine_warp(seed, 0, X, Y) == warp_scalar(v, 0, X, Y));
            CHECK(p607aapi::engine_warp(seed, 1, X, Y) == warp_scalar(v, 1, X, Y));
        }
    }
}

TEST_CASE("P6-07a 5.4: the worked example with the spec's draws gives district 29") {
    I64 w0 = 0, w1 = 0;
    const FieldPoint p = example_54(&w0, &w1);
    CHECK(w0 == 60);
    CHECK(w1 == -45);
    CHECK(p.px == 1668);
    CHECK(p.py == 555);
    CHECK(p.i0 == 2);
    CHECK(p.j0 == 0);
    std::vector<I64> d2;
    for (const Candidate& c : p.cands) d2.push_back(c.d2);
    CHECK(d2 == std::vector<I64>{343809, 90589, 330329, 585209, 54469, 189769});
    CHECK(p.district == 29);
}

TEST_CASE("P6-07a 5.2: a tie goes to the smaller id; the clamp pins warped points to the map") {
    const OffFn mid = [](I64, I64) { return std::pair<I64, I64>{320, 320}; };
    const NodeFn zero = [](I64, I64, I64) { return I64{0}; };
    CHECK(field_scalar(80, 640, 320, zero, mid).district == 1);   // equally far from sites 1 and 2
    CHECK(field_scalar(80, 320, 640, zero, mid).district == 1);   // from 1 and 3
    CHECK(field_scalar(80, 640, 640, zero, mid).district == 1);   // from all four
    const FieldPoint lo = field_scalar(80, 0, 0, [](I64, I64, I64) { return I64{-120}; }, mid);
    CHECK(lo.px == 0);
    CHECK(lo.py == 0);
    const FieldPoint hi = field_scalar(80, 1279, 1279, [](I64, I64, I64) { return I64{120}; }, mid);
    CHECK(hi.px == 1279);
    CHECK(hi.py == 1279);
    CHECK(hi.i0 == 1);   // L = 2: the clamp keeps the own square inside the lattice
    // edge squares: a site past the edge (offset 511 in the last square of a 41-cell map) still owns its square's corner
    CHECK(lattice(41) == 2);
    if (!p607aapi::live()) return;
    for (const std::uint64_t seed : {0ULL, 42ULL}) {
        for (const I64 n : {I64{512}, I64{1024}}) {
            const I64 top = 16 * n - 1;
            for (const auto& [X, Y] : std::vector<std::pair<I64, I64>>{{0, 0}, {top, 0}, {0, top}, {top, top}, {top / 2, 0}, {0, top / 2}}) {
                CHECK(p607aapi::engine_field_district(seed, n, X, Y) == field_scalar(n, X, Y, world_nodes(seed), world_offsets(seed)).district);
            }
        }
    }
}

TEST_CASE("P6-07a 5.2: the 3 x 3 rule equals the nearest of all sites (brute force on random points)") {
    CHECK(511 * 511 * 2 == 522242);
    CHECK(769 * 769 == 591361);
    for (const std::uint64_t seed : {0ULL, 42ULL, 7ULL}) {
        const NodeFn v = world_nodes(seed);
        const OffFn off = world_offsets(seed);
        for (const I64 n : {I64{64}, I64{512}}) {
            for (const auto& [X, Y] : points(n, 120, seed * 31 + static_cast<U64>(n))) {
                CAPTURE(X);
                CAPTURE(Y);
                const I64 dd = field_scalar(n, X, Y, v, off).district;
                CHECK(dd == nearest_all_sites(n, X, Y, v, off));
                if (p607aapi::live()) CHECK(p607aapi::engine_field_district(seed, n, X, Y) == dd);
            }
        }
    }
    // adversarial sites: every own site at its far corner (offset 511), every other at its near corner (128)
    for (const auto& [X, Y] : points(512, 300, 99)) {
        const OffFn far = [&](I64 i, I64 j) {
            const bool own = i == X / 640 && j == Y / 640;
            return own ? std::pair<I64, I64>{511, 511} : std::pair<I64, I64>{128, 128};
        };
        const NodeFn zero = [](I64, I64, I64) { return I64{0}; };
        CHECK(field_scalar(512, X, Y, zero, far).district == nearest_all_sites(512, X, Y, zero, far));
    }
}

TEST_CASE("P6-07a 5.2, 5.3: the whole-map field equals the point field, and the engine's layer equals the port's") {
    for (const std::uint64_t seed : {0ULL, 42ULL}) {
        const I64 n = 128;
        const RockField fld(seed, n);
        const NodeFn v = world_nodes(seed);
        const OffFn off = world_offsets(seed);
        for (const auto& [X, Y] : points(n, 200, seed + 11)) CHECK(fld.raw(X, Y) == field_scalar(n, X, Y, v, off).district);
        for (I64 i = 0; i < fld.L; ++i) {
            for (I64 j = 0; j < fld.L; ++j) {
                const auto [ox, oy] = site_offset(keys(seed).site, i, j);
                CHECK(fld.site_x[sz(j * fld.L + i)] == 640 * i + ox);
                CHECK(ox >= 128);
                CHECK(ox <= 511);
                CHECK(oy >= 128);
                CHECK(oy <= 511);
            }
        }
        if (!p607aapi::live()) continue;
        for (I64 i = 0; i < fld.L; ++i) {
            CHECK(p607aapi::engine_site(seed, i, 0) == std::pair<I64, I64>{fld.site_x[sz(i)], fld.site_y[sz(i)]});
        }
        const auto [F, speck] = speckle(fld.raw_layer(), n, n);
        CHECK(p607aapi::engine_layer(seed, n) == F);
        (void)speck;
    }
}

TEST_CASE("P6-07a 5.3: the speckle pass on the hand grids") {
    int seen = 0;
    for (const Grid& g : grids()) {
        if (g.kind != "speckle") continue;
        CAPTURE(g.name);
        ++seen;
        const auto [F, n] = speckle_grid(g);
        CHECK(F == g.F);
        CHECK(n == g.speckle_n);
        const I64 w = static_cast<I64>(g.R[0].size()), h = static_cast<I64>(g.R.size());
        std::vector<I64> flat;
        for (const auto& r : F) flat.insert(flat.end(), r.begin(), r.end());
        // invariant 3 holds wherever the cells around a changed cell kept their R; the checkerboard
        // is the case where they did not (the pass reads R only, so its inner cells all flip and
        // stay isolated), so it is left out here
        if (w == h && g.name != "checker" && g.name != "tie") {   // L-R2: tie, like checker, changes cells whose neighbours also change
            const std::vector<Row> none;
            for (const std::string& f : invariant_failures(none, flat, w)) CHECK_MESSAGE(f.rfind("3:", 0) != 0, f);   // invariant 3
        }
    }
    CHECK(seen == 8);   // L-R2: the hand grids with `tie` and `checker`
}

TEST_CASE("P6-07a 6.2: mid-ranks, with ties; non-members 500") {
    const std::vector<I64> vals = {0, 0, 0, 0, 0, 0, 120, 300, 300, 610};
    CHECK(mid_rank(vals, 300) == 800);
    CHECK(mid_rank(vals, 0) == 300);
    CHECK(mid_rank(vals, 610) == 950);
    CHECK(mid_rank(vals, 120) == 650);
    CHECK(mid_rank({5}, 5) == 500);
    CHECK(mid_rank({7, 7}, 7) == 500);
    CHECK(mid_ranks({9, 1, 9, 4}, {true, false, true, true}) == std::vector<I64>{666, 500, 666, 166});
    std::vector<bool> all(vals.size(), true);
    std::vector<I64> one;
    for (const I64 x : vals) one.push_back(mid_rank(vals, x));
    CHECK(mid_ranks(vals, all) == one);
    if (!p607aapi::live()) return;
    for (const I64 x : vals) CHECK(p607aapi::engine_mid_rank(vals, x) == mid_rank(vals, x));
    CHECK(p607aapi::engine_mid_rank({7, 7}, 7) == 500);
}

TEST_CASE("P6-07a 6.3: pick at r = 0 and r = T - 1, zero weights skipped; the spec's example") {
    const std::vector<I64> w = {167400, 154800, 258500, 86400, 143650, 205700};
    CHECK(pick(w, 0) == 0);
    CHECK(pick(w, 1016449) == 5);
    CHECK(pick(w, 1016450) == 0);   // h mod T
    CHECK(pick(w, 600000) == 3);
    CHECK(pick(w, 167399) == 0);
    CHECK(pick(w, 167400) == 1);
    CHECK(pick({0, 5, 0, 5}, 0) == 1);
    CHECK(pick({0, 5, 0, 5}, 5) == 3);
    CHECK(pick({0, 5, 0, 5}, 9) == 3);
    CHECK(pick({400, 300, 300, 0}, 999) == 2);
    CHECK(char_weights(shipped_tuning(), 850) == w);
    if (!p607aapi::live()) return;
    for (const std::uint64_t h : {0ULL, 1ULL, 600000ULL, 1016449ULL, 1016450ULL, ~0ULL}) CHECK(p607aapi::engine_pick(w, h) == pick(w, h));
    CHECK(p607aapi::engine_pick({0, 5, 0, 5}, 5) == 3);
}

TEST_CASE("P6-07a 6.4: density at u = 0, 120, 249, 250, 640, 999") {
    const Tuning t = shipped_tuning();
    CHECK(density(t, 0) == 100);
    CHECK(density(t, 120) == 220);
    CHECK(density(t, 249) == 349);
    CHECK(density(t, 250) == 700);
    CHECK(density(t, 640) == 1168);
    CHECK(density(t, 999) == 1598);
    for (I64 uu = 0; uu < 1000; ++uu) {
        CHECK(density(t, uu) >= t.at("dens_low_min"));
        CHECK(density(t, uu) < t.at("dens_high_max"));
    }
}

TEST_CASE("P6-07a 6.3, 6.4, 7: the draw grids (reroll, steering, clamps, the floor with a donor tie, no donor, a type with base 0)") {
    int seen = 0;
    for (const Grid& g : grids()) {
        if (g.kind != "draws") continue;
        CAPTURE(g.name);
        ++seen;
        const auto [rows, applied] = draws_grid(g);
        CHECK(applied == g.applied);
        REQUIRE(static_cast<I64>(g.expect.size()) == g.L * g.L);
        for (const auto& [id, e] : g.expect) {
            CAPTURE(id);
            CHECK(rows[sz(id - 1)] == e);
        }
    }
    CHECK(seen == 8);
}

TEST_CASE("P6-07a 7: the floor never changes density or joint, and fires for five characters under rock-forced shares") {
    const Tuning t = fixture_tuning("forced");
    const I64 L = 4;
    std::vector<Feat> feats(16);
    std::vector<I64> rocks;
    for (I64 q = 0; q < 16; ++q) rocks.push_back(q % 3 == 0 ? 0 : 10 + q);   // floor_min_cells 1: ten in E
    const DrawFn h = world_draw(5);
    const auto [rows, applied] = draws(L, t, feats, rocks, h);
    CHECK(applied >= 5);
    std::set<I64> chars;
    for (I64 q = 0; q < 16; ++q) {
        if (rocks[sz(q)] >= 1) chars.insert(rows[sz(q)][0]);
        CHECK(rows[sz(q)][2] == density(t, static_cast<I64>(h(q % L, q / L, 2) % 1000U)));
        CHECK(rows[sz(q)][3] == static_cast<I64>(h(q % L, q / L, 3) % 360U));
    }
    CHECK(chars.size() == 6U);
    Tuning off = t;
    off["floor"] = 0;
    const auto [rows0, applied0] = draws(L, off, feats, rocks, h);
    CHECK(applied0 == 0);
    for (const auto& r : rows0) CHECK(r[0] == 0);   // every district bare without the floor
}

TEST_CASE("P6-07a 10: the words and the district text (after integration)") {
    P607A_REQUIRE_INTEGRATED();
    for (int c = 0; c < 6; ++c) CHECK(p607aapi::word_character(c) == characters()[sz(c)]);
    for (int t = 0; t < 4; ++t) CHECK(p607aapi::word_type(t) == types()[sz(t)]);
    CHECK(p607aapi::district_text({29, 1730, 780, 1600, 1500, 300, 2, 1, 1168, 47}) == "district 29: buttress, basalt, density 1168, joints 47 deg");
    // RockIndex::from_rows (the test seam): a 3 x 3 layer of four hand districts
    const std::vector<I64> layer = {1, 1, 2, 1, 3, 2, 3, 3, 4};
    std::vector<Row> rows;
    for (I64 id = 1; id <= 4; ++id) rows.push_back({id, 200, 200, 2, 2, 0, 0, 0, 100, 0});
    CHECK(p607aapi::rows_at_cell(rows, layer, 3, 1, 1) == 3);
    CHECK(p607aapi::rows_at_cell(rows, layer, 3, 2, 2) == 4);
    CHECK(p607aapi::rows_at_cell(rows, layer, 3, 3, 0) == -1);
    CHECK(p607aapi::rows_at_cell(rows, layer, 3, -1, 0) == -1);
}

}  // TEST_SUITE
