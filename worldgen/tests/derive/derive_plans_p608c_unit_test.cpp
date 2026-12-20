// P6-08c kit character and the faerie veil [C] (docs/specs/p6-08b-richer-race-kits.md r4, L-C1 to L-C9), 25.6
// `worldgen-tests-plans-p608c-unit`: the court a_s at its clamp bounds and the 24.1 example (10.2 (a)), the seat bands 0, 1,
// 2 and n = 0 (10.7.3), the L-street with the 24.1 example, a tie in dot and a street that starts at C (10.6), the needle
// cap (10.9), the lot variation with true draws of stream 172 (10.11) and the trunk keep draws of stream 171 (10.4), and
// the hand grids' stated facts against the golden file.
//
// Two layers. (1) The port (p6_08c_checks.hpp) against the golden file's `court`, `band`, `lstreet`, `needle`, `lot_draw`,
// `trunk_draw` and `example24c` lines, and against the numbers 24.1 states: these run now and pin the port to the
// reference. (2) The rest of the unit list of 25.6 (gate-only relief, below squares, arcs, trunk positions, towers and
// their refusals, landmarks 24 to 29, the great building, galleries, below lots, the dwelling floor, loops, terraces) is
// held by the hand grids C1 to C19 of data/plans/grids-p608c.txt: their `expect` lines (the facts each grid is for) must be
// among the golden's grid lines (checked here, now), and the engine's fact lines of every grid are compared with the
// golden's by the golden test through the grid seam (engine_grid_lines) once it is bound.
// r4 adds: n_g (10.14) at its population thresholds, rule (s2) and the square centre (10.15) against the golden's
// `guild_halls`, `shop_s2` and `square_centre` lines, and the grids c20 to c26 (spec C13 to C15 and the governing,
// guild-hall and form cases; spec C16 is c09) with their hand-worked facts; c11 shows L-C9 (the cap undone for the
// anchor) and c09 L-C1 (a tower beyond the footprint).

#include <algorithm>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08c_api.hpp"

namespace {

using namespace p608c_f;

std::vector<std::string> golden_vectors() {
    std::vector<std::string> out;
    for (const char* p : {"court ", "band ", "lstreet ", "needle ", "lot_draw ", "trunk_draw "}) {
        for (const std::string& l : golden_c(p)) out.push_back(l);
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08c 10.2, 10.4, 10.6, 10.7.3, 10.9, 10.11 (port): the port's vector lines are the golden's") {
    const auto want = golden_vectors();
    const auto got = vector_lines_c();
    REQUIRE(want.size() == 40U);
    CHECK(got.size() == want.size());
    for (std::size_t i = 0; i < std::min(got.size(), want.size()); ++i) {
        CAPTURE(i);
        CHECK(got[i] == want[i]);
    }
    CHECK(example24c_lines() == golden_c("example24c "));
}

TEST_CASE("P6-08c r4 10.14, 10.15 (port): n_g, rule (s2) and the square centre are the golden's") {
    CHECK(vector_lines_r4() == [] {
        std::vector<std::string> out;
        for (const char* p : {"guild_halls ", "shop_s2 ", "square_centre "}) {
            for (const std::string& l : golden_c(p)) out.push_back(l);
        }
        return out;
    }());
    CHECK(golden_c("guild_halls ").size() == 35U);
}

TEST_CASE("P6-08c r4 10.14: n_g = min(max, base + P div pop), 0 when the kit has no guild halls") {
    // shipped: town base 1, max 2; city base 2, max 4; fortress base 1, max 2; pop 3000
    CHECK(n_guild_halls(1, 1, 2, 2999, 3000) == 1);
    CHECK(n_guild_halls(1, 1, 2, 3000, 3000) == 2);
    CHECK(n_guild_halls(1, 1, 2, 100000, 3000) == 2);
    CHECK(n_guild_halls(1, 2, 4, 5999, 3000) == 3);
    CHECK(n_guild_halls(1, 2, 4, 6000, 3000) == 4);
    CHECK(n_guild_halls(0, 2, 4, 6000, 3000) == 0);   // faerie (kit guild_halls 0)
    CHECK(n_guild_halls(1, 0, 0, 9000, 3000) == 0);   // hamlets and villages (max 0)
}

TEST_CASE("P6-08c 24.1: the worked example's stated numbers") {
    // a human-sized dwarf town: P 5770, R 50, court_m2k 340: Rc = isqrt(5770 * 340 / 3142) = 24, a_s = 24 * 1000 / 50 = 480
    CHECK(isqrt(5770 * 340 / 3142) == 24);
    CHECK(court_a_s(5770, 50, 340, 300, 700) == 480);
    CHECK((52 * 480 / 1000) / 2 * 2 - 4 == 20);   // the build ring on a 52 m ray, inset 4 (b; 0.55.0 gave 10)
    CHECK((52 * 300 / 1000) / 2 * 2 - 4 == 10);
    // clamps: never below `above`, never above court_max; above 1000 or court_m2k 0 keep `above`
    CHECK(court_a_s(100, 50, 340, 300, 700) == 300);
    CHECK(court_a_s(200000, 50, 340, 300, 700) == 700);
    CHECK(court_a_s(5770, 50, 0, 300, 700) == 300);
    CHECK(court_a_s(5770, 50, 340, 1000, 950) == 1000);
    // L-street from G (30, -40) to C (0, 0), k0 0: the four grid directions give dots, the largest is direction 8, L1 40
    const auto [a1, a2] = l_street_dirs({30, -40}, {0, 0}, 0);
    CHECK(a1 == 8);
    CHECK(a2 == 12);
    CHECK(l_street({30, -40}, {0, 0}, 0) == std::vector<Pt>{{30, -40}, {30, 0}, {0, 0}});
}

TEST_CASE("P6-08c 10.7.3: seat bands 0 (square front or n 0), 1 inside n R / 1000, 2 beyond") {
    CHECK(band_of({30, 0}, {0, 0}, 400, 50, true) == 0);
    CHECK(band_of({30, 0}, {0, 0}, 0, 50, false) == 0);
    CHECK(band_of({20, 0}, {0, 0}, 400, 50, false) == 1);   // exactly at n R / 1000 = 20
    CHECK(band_of({21, 0}, {0, 0}, 400, 50, false) == 2);
    CHECK(band_of({12, 16}, {0, 0}, 400, 50, false) == 1);  // |S - C| = 20
}

TEST_CASE("P6-08c 10.6: the L-street: a direct street when G lies on a grid line, a tie in dot takes the first of the list, a street from C is one point") {
    CHECK(l_street({40, 0}, {0, 0}, 0) == std::vector<Pt>{{40, 0}, {0, 0}});
    CHECK(l_street({0, 0}, {0, 0}, 0) == std::vector<Pt>{{0, 0}});
    // G on the diagonal: two grid directions have equal dots, the list order (k0, k0 + 4, ...) decides
    const Pt G = {30, 30};
    const auto [a1, a2] = l_street_dirs(G, {0, 0}, 0);
    CHECK(dot_dir(sub({0, 0}, G), 0) == dot_dir(sub({0, 0}, G), 12));
    CHECK(a1 == 0);
    CHECK(a2 == 12);
}

TEST_CASE("P6-08c 10.9: the needle cap is max(the eighth smallest ray x permille / 1000, the floor), even, and only lowers rays") {
    {
        const auto [cap, r] = needle_cap({40, 40, 40, 40, 40, 40, 40, 40, 6, 6, 6, 6, 6, 6, 6, 6}, 2500, 16);
        CHECK(cap == 16);   // 6 * 2.5 = 15 < floor 16
        CHECK(r[0] == 16);
        CHECK(r[8] == 6);
    }
    {
        const auto [cap, r] = needle_cap(std::vector<I64>(16, 30), 2500, 16);
        CHECK(cap == 74);   // 30 * 2.5 = 75, even 74: nothing changes
        CHECK(r == std::vector<I64>(16, 30));
    }
}

TEST_CASE("P6-08c 10.11, 10.4: lot sizes vary by +-lot_vary from one draw of stream 172; trunk keep draws of stream 171") {
    // the two digits of the draw in base 2 v + 1, each shifted by -v, floored at 4
    CHECK(vary_sizes(0, 8, 12, 3) == std::pair<I64, I64>{5, 9});
    CHECK(vary_sizes(6, 8, 12, 3) == std::pair<I64, I64>{11, 9});
    CHECK(vary_sizes(48, 8, 12, 3) == std::pair<I64, I64>{11, 15});
    CHECK(vary_sizes(0, 4, 6, 2) == std::pair<I64, I64>{4, 4});   // the floor of 4
    // draws differ by key and are reproducible
    CHECK(lot_draw(0, 1, 0, 0, 0) != lot_draw(0, 1, 0, 0, 1));
    CHECK(lot_draw(0, 7, 3, 2, 1) == lot_draw(0, 7, 3, 2, 1));
    CHECK(trunk_draw(0, 1, 1, 0) != trunk_draw(0, 1, 1, 15));
    CHECK(lot_draw(1, 1, 0, 0, 0) != lot_draw(0, 1, 0, 0, 0));
}

TEST_CASE("P6-08c 25.6 (hand grids): every grid's stated facts are among the golden's lines for it") {
    const auto& grids = p608capi::grids_c();
    REQUIRE(grids.size() >= 40U);
    std::set<std::string> names;
    for (const auto& g : grids) {
        CAPTURE(g.name);
        names.insert(g.name);
        const auto lines = golden_c("grid " + g.name + " ");
        REQUIRE_FALSE(lines.empty());
        CHECK_FALSE(g.expect.empty());
        for (const std::string& e : g.expect) {
            CAPTURE(e);
            const std::string want = "grid " + g.name + " " + e;   // a fact line or its head (the reference's prefix match)
            CHECK(std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l == want || l.rfind(want + " ", 0) == 0; }));
        }
    }
    // the twelve facts 25.6 names, C1 to C12, each have a grid
    for (const char* n : {"c01_access_square", "c02_tunnel_next_pair", "c03_cut_bridge", "c04_lstreet_river", "c05_arc_plot", "c06_terrace", "c07_gallery",
                          "c08_floor_lot", "c09_tower_wet", "c10_seat_band", "c11_needle", "c12_below_square"})
        CHECK(names.count(n) == 1U);
    // r4: spec C13 to C15 (C16 is c09), the governing cases, guild halls by population and the dwarf forms
    for (const char* n : {"c20_gov_square_front", "c21_gov_last_resort", "c22_shop_floor", "c24a_city_seat", "c24b_city_old_seat", "c24c_city_temple",
                          "c24d_town_temple", "c24e_capital_town", "c24f_both_kinds", "c25a_city_6000", "c25b_town_2999", "c25c_town_3000",
                          "c25d_faerie_town", "c26_mountain", "c26b_hill", "c26c_mountain_at_bound", "c26d_hill_above_bound", "c11c_needle_kept"})
        CHECK(names.count(n) == 1U);
}

TEST_CASE("P6-08c 25.6 (hand grids, hand-worked facts): C4 L-streets, C9 tower stores, C10 the seat by the square, C11 the cap, C12 a below square") {
    const auto has = [](const std::string& grid, const std::string& fact) {
        const auto lines = golden_c("grid " + grid + " ");
        return std::find(lines.begin(), lines.end(), "grid " + grid + " " + fact) != lines.end();
    };
    CHECK(has("c04_lstreet_river", "s1 lstreet 0 0,-34;0,0"));
    CHECK(has("c04_lstreet_river", "s1 lstreet 4 34,0;0,0"));
    CHECK(has("c04_lstreet_river", "s1 lstreet 8 0,34;0,0"));
    CHECK(has("c09_tower_wet", "s1 tower 2 ray 4 wet"));       // spec C16: the lake cell refuses the first slot
    CHECK(has("c09_tower_wet", "s1 tower 2 ray 4 stored"));    // and the shifted one is stored
    CHECK(has("c09_tower_wet", "s1 part_beyond_footprint 1")); // L-C1: a corner beyond the footprint is allowed
    CHECK(has("c10_seat_band", "s1 seat 11 by_square 1"));
    CHECK(has("c11_needle", "s1 needle_capped 0"));            // L-C9: the cap would lose the anchor and is undone
    CHECK(has("c11_needle", "s1 needle_undone 1"));
    CHECK(has("c11c_needle_kept", "s1 needle_capped 1"));
    // r5 25.6b: one grid per ladder step, the failed case and its twin with r5 off, and a gate court that is no sliver
    CHECK(has("r5_c17_spit_moved", "s1 sliver 1"));
    CHECK(has("r5_c17_spit_moved", "s1 link 1"));
    CHECK(has("r5_c18_moved_anchor_in", "s1 sliver 1"));
    CHECK(has("r5_c18_moved_anchor_in", "s1 link 0"));
    CHECK(has("r5_c19_steep_3000", "s1 sliver 2"));
    CHECK(has("r5_c20_old_ruin", "s1 sliver 3"));
    CHECK(has("r5_c21_floor_lake", "s1 sliver 4"));
    CHECK(has("r5_c22_failed", "s1 sliver 5"));
    CHECK(has("r5_c22b_off", "s1 sliver 0"));
    CHECK(has("r5_c23_gate_court", "s1 sliver 0"));
    CHECK(has("r5_c23_gate_court", "s1 gate_only 1"));
    {   // C22: a failed plan keeps its step-0 plan, so its rays are those of the same grid with r5 off
        std::vector<std::string> a, b;
        for (const std::string& l : golden_c("grid r5_c22_failed s1 r ")) a.push_back(l.substr(std::string("grid r5_c22_failed ").size()));
        for (const std::string& l : golden_c("grid r5_c22b_off s1 r ")) b.push_back(l.substr(std::string("grid r5_c22b_off ").size()));
        CHECK_FALSE(a.empty());
        CHECK(a == b);
    }
    CHECK(has("c11b_needle_off", "s1 needle_capped 0"));
    CHECK(has("c12_below_square", "s1 present below_square 1"));
    CHECK(has("c14_gate_only", "s1 gate_only 1"));
    CHECK(has("c15_veil", "s1 veil 20 150"));
    CHECK(has("c15b_veil_owner", "s1 veil 0 0"));
    CHECK(has("c15c_veil_ruin", "s1 veil 0 0"));
    // r4
    CHECK(has("c20_gov_square_front", "s1 seat 31 by_square 1"));
    CHECK(has("c21_gov_last_resort", "s1 gov_stage 4 gov_missed 0"));
    CHECK(has("c21b_gov_missed", "s1 gov_stage 0 gov_missed 1"));
    CHECK(has("c22_shop_floor", "s1 shop_rows 21,22,23,25 shop_missed 0"));   // 25 (d2 565) before 23 and 24 (596 each), 23 before 24 by position
    CHECK(has("c22b_shop_off", "s1 shop_rows - shop_missed 0"));
    CHECK(has("c24d_town_temple", "s1 plot 31 1 surface direct"));
    CHECK(has("c24e_capital_town", "s1 gov_stage 0 gov_missed 0"));
    CHECK(has("c24f_both_kinds", "s1 present great 1"));
    CHECK(has("c25a_city_6000", "s1 guild_halls n_g 4 placed 4 unplaced 0"));
    CHECK(has("c25b_town_2999", "s1 guild_halls n_g 1 placed 1 unplaced 0"));
    CHECK(has("c25c_town_3000", "s1 guild_halls n_g 2 placed 2 unplaced 0"));
    CHECK(has("c25d_faerie_town", "s1 guild_halls n_g 0 placed 0 unplaced 0"));
    CHECK(has("c26_mountain", "s1 form 2 relief 16000"));
    CHECK(has("c26_mountain", "s1 present wall 0"));
    CHECK(has("c26b_hill", "s1 form 1 relief 0"));
    CHECK(has("c26c_mountain_at_bound", "s1 form 2 relief 16000"));
    CHECK(has("c26d_hill_above_bound", "s1 form 1 relief 16000"));
}

}  // TEST_SUITE
