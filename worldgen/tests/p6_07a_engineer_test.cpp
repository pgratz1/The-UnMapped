// The generator engineer's smoke checks of P6-07a (the independent tests are
// the test writer's): the arithmetic of the spec's worked examples (5.1,
// 5.4, 6.2, 6.3, 6.4), the exactness of the 3 x 3 rule against all sites,
// the precomputed geometry against the plain field, the speckle pass on a
// hand grid, the field table and the data check rock_shares.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/rock.hpp"

namespace wdr = worldgen::derive;

TEST_CASE("p6-07a engineer: smoothstep, floor division and the lattice") {
    CHECK(wdr::rock_smooth(0) == 0);
    CHECK(wdr::rock_smooth(8) == 4);
    CHECK(wdr::rock_smooth(200) == 2048);
    CHECK(wdr::rock_smooth(399) == 4095);
    CHECK(wdr::rock_div(-7, 2) == -4);
    CHECK(wdr::rock_mod(-7, 2) == 1);
    CHECK(wdr::rock_div(7, 2) == 3);
    CHECK(wdr::rock_lattice(512) == 13);
    CHECK(wdr::rock_lattice(1024) == 26);
    CHECK(wdr::rock_lattice(2048) == 52);
}

TEST_CASE("p6-07a engineer: the worked example of 5.4") {
    // X field: v(4,1) = 30, v(5,1) = -60, v(4,2) = 90, v(5,2) = 0; sx = s(8), sy = s(200).
    CHECK(wdr::rock_blend(30, -60, 90, 0, wdr::rock_smooth(8), wdr::rock_smooth(200)) == 60);
    CHECK(wdr::rock_blend(-45, -45, -45, -45, 4, 2048) == -45);
    // Rounding at a half: W = 2^23 rounds up, W = -2^23 rounds to 0.
    CHECK(wdr::rock_blend(0, 0, 0, 0, 0, 0) == 0);
    const std::int64_t lattice = 26;
    std::vector<wdr::RockSite> sites(static_cast<std::size_t>(lattice * lattice), wdr::RockSite{-100000, -100000});
    const auto put = [&](std::int64_t i, std::int64_t j, std::int64_t ox, std::int64_t oy) {
        sites[static_cast<std::size_t>(j * lattice + i)] = wdr::RockSite{640 * i + ox, 640 * j + oy};
    };
    put(1, 0, 500, 300);
    put(2, 0, 130, 400);
    put(3, 0, 200, 200);
    put(1, 1, 300, 150);
    put(2, 1, 450, 140);
    put(3, 1, 128, 128);
    CHECK(wdr::rock_nearest(sites, lattice, 1668, 555) == 29);
}

TEST_CASE("p6-07a engineer: mid-rank, pick and density examples") {
    const std::vector<std::int64_t> members = {0, 0, 0, 0, 0, 0, 120, 300, 300, 610};
    CHECK(wdr::rock_mid_rank(members, 300) == 800);
    CHECK(wdr::rock_mid_rank(members, 0) == 300);
    const std::vector<std::int64_t> w = {167400, 154800, 258500, 86400, 143650, 205700};
    CHECK(wdr::rock_pick(w, 600000) == wdr::ROCK_PAVEMENT);
    CHECK(wdr::rock_pick(w, 0) == 0);
    CHECK(wdr::rock_pick(w, 1016449) == 5);
    const wdr::RockTuning t;
    CHECK(wdr::rock_density(120, t) == 220);
    CHECK(wdr::rock_density(640, t) == 1168);
    CHECK(wdr::rock_density(0, t) == 100);
    CHECK(wdr::rock_density(999, t) == 1598);
    // The shipped steering of 6.3 at f_steep = 850.
    std::int64_t total = 0;
    for (std::size_t c = 0; c < 6; ++c) {
        const std::int64_t fac = std::clamp<std::int64_t>(1000 + wdr::rock_div(t.steep[c] * 350, 1000), 250, 2000);
        total += t.share[c] * fac;
    }
    CHECK(total == 1016450);
}

TEST_CASE("p6-07a engineer: the 3 x 3 rule is the nearest of all sites, and the geometry is the field") {
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{42}}) {
        const std::int64_t n = 128;
        const wdr::RockGeometry g(seed, n);
        const std::uint64_t key = worldgen::stream_key(seed, worldgen::streams::test_hash);
        for (std::int64_t k = 0; k < 400; ++k) {
            const auto x = static_cast<std::int64_t>(worldgen::hash_at3(key, k, 0, 0) % std::uint64_t(16 * n));
            const auto y = static_cast<std::int64_t>(worldgen::hash_at3(key, k, 1, 0) % std::uint64_t(16 * n));
            CHECK(g.field(x, y) == wdr::rock_field_district(seed, n, x, y));
            CHECK(g.warp(0, x, y) == wdr::rock_warp(seed, 0, x, y));
            // Brute force over every site at the warped point.
            const std::int64_t px = std::clamp<std::int64_t>(x + g.warp(0, x, y), 0, 16 * n - 1);
            const std::int64_t py = std::clamp<std::int64_t>(y + g.warp(1, x, y), 0, 16 * n - 1);
            std::int64_t best = 0, best_d = 0;
            for (std::size_t s = 0; s < g.sites().size(); ++s) {
                const std::int64_t dx = px - g.sites()[s].x, dy = py - g.sites()[s].y;
                if (best == 0 || dx * dx + dy * dy < best_d) {
                    best = static_cast<std::int64_t>(s) + 1;
                    best_d = dx * dx + dy * dy;
                }
            }
            CHECK(g.field(x, y) == best);
        }
        for (std::int64_t j = 0; j < g.lattice(); ++j) {
            for (std::int64_t i = 0; i < g.lattice(); ++i) {
                CHECK(g.sites()[static_cast<std::size_t>(j * g.lattice() + i)] == wdr::rock_site(seed, i, j));
            }
        }
        // Thread counts give the same layer.
        CHECK(wdr::rock_layer(g, 1).values == wdr::rock_layer(g, 4).values);
    }
}

TEST_CASE("p6-07a engineer: the speckle pass changes cells with no neighbour of their own value") {
    // 4 x 4: the interior cell (1, 1) is enclosed by 2s; (2, 2) is not.
    const std::vector<std::uint16_t> raw = {2, 2, 2, 2,  //
                                            2, 1, 2, 2,  //
                                            2, 2, 3, 3,  //
                                            2, 2, 3, 3};
    const wdr::RockLayer out = wdr::rock_speckle(raw, 4);
    CHECK(out.speckle_cells == 1);
    CHECK(out.values[5] == 2);
    CHECK(out.values[10] == 3);
    // L-R2: an edge cell with no neighbour of its own value takes the most frequent one; a two-two tie goes to the smaller id.
    const std::vector<std::uint16_t> edge = {2, 1, 2, 2, 2, 2, 2, 2, 2};
    CHECK(wdr::rock_speckle(edge, 3).speckle_cells == 1);
    CHECK(wdr::rock_speckle(edge, 3).values[1] == 2);
    const std::vector<std::uint16_t> tie = {5, 5, 5, 3, 9, 3, 5, 5, 5};
    const wdr::RockLayer t = wdr::rock_speckle(tie, 3);
    CHECK(t.speckle_cells == 3);
    CHECK(t.values[4] == 3);
}

TEST_CASE("p6-07a engineer: the field table and rock_shares") {
    CHECK(wdr::rock_fields().size() == 59);
    CHECK(wdr::rock_fields()[3].name == "bare_share");
    CHECK(wdr::rock_fields()[9].name == "bare_granite");
    CHECK(wdr::rock_fields()[58].name == "floor_types");
    const wdr::RockTuning shipped;
    CHECK(!wdr::rock_shares_problem(shipped));
    wdr::RockTuning bad = shipped;
    bad.share[0] = 0;
    bad.base[1][0] = 0;
    bad.dens_low_max = bad.dens_high_min + 1;
    CHECK(wdr::rock_shares_problem(bad) ==
          std::optional<std::string>("rock: character shares sum to 820, expected 1000; rock: boulder types sum to "
                                     "500, expected 1000; rock: density bounds out of order"));
    for (std::size_t k = 0; k < wdr::ROCK_FIELD_COUNT; ++k) {
        wdr::RockTuning t;
        wdr::set_rock_field(t, k, wdr::rock_field(shipped, k) + 1);
        CHECK(wdr::rock_field(t, k) == wdr::rock_field(shipped, k) + 1);
    }
}
