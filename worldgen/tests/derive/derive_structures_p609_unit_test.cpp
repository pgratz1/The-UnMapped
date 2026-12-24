// P6-09 site plans (docs/specs/p6-09-site-plans.md r2), 27.1 `worldgen-tests-structures-unit`: the small rules by hand and
// against the golden's `vector` lines (the cardinal, the local map for the four facings, 7.2's centring, attaching on
// each side with and without a gap, the slide, overlap, the junction count, the quarters' levels, the gate hall, decay
// bands, the catacomb rule, the blob codec, outlines and winding, the keyed draws of streams 181 to 184), and the
// nineteen hand grids of 27.4 and the four of round 2 (rulings R2-1 to R2-3; worldgen/tests/data/structures/grids.txt),
// whose rows in the golden come from the reference alone.
//
// Runs now: every vector through the port (p609_f), the draws through the library's P3-02 draw, the grid file and the
// hand-checked facts of the golden's grid rows. After integration: the engine's pure functions against the port, and
// derive_structure_on_grid on each grid against the golden's rows.

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09_api.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"

namespace {

using namespace p609_f;

// The golden's rows of one table of a hand grid, each as its cells.
std::vector<std::vector<std::string>> grid_rows(const std::string& grid, const std::string& table_name) {
    std::vector<std::vector<std::string>> out;
    for (const std::string& l : golden_after("grid " + grid + " row " + table_name + " ")) {
        std::vector<std::string> cells;
        std::string cur;
        for (const char c : l) {
            if (c == '|') {
                cells.push_back(cur);
                cur.clear();
            } else {
                cur += c;
            }
        }
        cells.push_back(cur);
        out.push_back(cells);
    }
    return out;
}
I64 grid_meta(const std::string& grid, const std::string& counter) {
    const auto l = golden_after("grid " + grid + " meta structures." + counter + " ");
    REQUIRE(l.size() == 1U);
    return std::stoll(l[0]);
}
I64 num(const std::string& s) { return std::stoll(s); }

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-09 6, 7: the cardinal, the local frame and 7.2's centring, by hand") {
    CHECK(card({0, 0}) == 0);     // zero: north
    CHECK(card({3, -3}) == 0);    // a tie goes to north-south
    CHECK(card({-3, 3}) == 2);
    CHECK(card({4, 3}) == 1);
    CHECK(card({-4, 3}) == 3);
    // facing 0 (north): F points in, south; R = F turned a quarter
    CHECK(frame(0).first == Pt{0, 1});
    CHECK(frame(1).first == Pt{-1, 0});
    CHECK(frame(2).first == Pt{0, -1});
    CHECK(frame(3).first == Pt{1, 0});
    for (int f = 0; f < 4; ++f) {
        const auto [F, R] = frame(f);
        CHECK(F.first * R.first + F.second * R.second == 0);
        CHECK(local_to_plan({5, 7}, f, 0, 0) == Pt{5, 7});
        const Rect r = room_rect({0, 0}, f, {0, -1, 2, 1});   // 4 m deep, 4 m wide, in front of En
        CHECK((r[2] - r[0]) * (r[3] - r[1]) == 16);
    }
    CHECK(entry_rect({3, 3}, {-7, 0}) == Rect{-5, -1, -2, 2});   // the spec's example: f0 = -5
    CHECK(entry_rect({2, 2}, {0, 0}) == Rect{-1, -1, 1, 1});
    CHECK(entry_rect({1, 1}, {1, -1}) == Rect{0, -1, 1, 0});
    CHECK(rnd(1, 2) == 1);
    CHECK(rnd(-1, 2) == 0);   // halves round up (toward +infinity)
    CHECK(rnd(-3, 2) == -1);
}

TEST_CASE("P6-09 7.3: attaching on each side, the door on the shared wall, the passage across a gap") {
    const Rect p = {0, -2, 4, 2};
    for (int sigma = 0; sigma < 4; ++sigma) {
        CAPTURE(sigma);
        const Attached a0 = attach(p, {2, 2}, sigma, 0, centred(p, {2, 2}, sigma));
        CHECK_FALSE(overlap(p, a0.rc));
        CHECK_FALSE(a0.corridor.has_value());
        CHECK(door_point(p, sigma, a0.m) == far_point(a0.rc, sigma, a0.m));   // no gap: one point on the shared wall
        const Attached a3 = attach(p, {2, 2}, sigma, 3, centred(p, {2, 2}, sigma));
        REQUIRE(a3.corridor.has_value());
        CHECK_FALSE(overlap(p, *a3.corridor));
        CHECK_FALSE(overlap(a3.rc, *a3.corridor));
        const Rect& c = *a3.corridor;
        CHECK((c[2] - c[0]) * (c[3] - c[1]) == 3);   // one step wide, three long
        const Pt dp = door_point(p, sigma, a3.m), fp = far_point(a3.rc, sigma, a3.m);
        CHECK(iabs(dp.first - fp.first) + iabs(dp.second - fp.second) == 6);   // 3 steps of 2 m
        // the slide keeps at least one step of shared wall at both ends
        const Pt lh = slide_range(p, {3, 5}, sigma);
        for (const I64 s : {lh.first, lh.second}) {
            const Attached e = attach(p, {3, 5}, sigma, 0, s);
            const I64 shared = sigma == 0 || sigma == 2 ? std::min(p[3], e.rc[3]) - std::max(p[1], e.rc[1])
                                                        : std::min(p[2], e.rc[2]) - std::max(p[0], e.rc[0]);
            CHECK(shared == 1);
        }
    }
}

TEST_CASE("P6-09 7.6, 9.3, 10, 12.2: junctions, the catacomb rule, quarters, the gate hall and decay bands, by hand") {
    const std::vector<I64> nj = {1, 2, 2, 3, 4, 4, 5, 6, 6};   // n_j for n_d = 1 .. 9: two drifts in three share a junction pair
    for (I64 nd = 1; nd <= 9; ++nd) CHECK(junction_count(nd) == nj[static_cast<std::size_t>(nd - 1)]);
    const Map t = shipped_tuning();
    CHECK(catacomb_rule(t, 1, 1000000, 12000, 1) == std::pair<I64, I64>{0, 1});   // one tomb is never a catacomb
    CHECK(catacomb_rule(t, t.at("catacomb_tombs"), 0, 0, 1).first == 1);
    CHECK(catacomb_rule(t, 2, t.at("catacomb_pop"), 0, 1).first == 1);
    CHECK(catacomb_rule(t, 2, 0, t.at("catacomb_years"), 1).first == 1);
    CHECK(catacomb_rule(t, 2, t.at("catacomb_pop") - 1, t.at("catacomb_years") - 1, 1).first == 0);
    CHECK(catacomb_rule(t, t.at("catacomb_tombs"), 0, 0, 1).second == std::min<I64>(4, t.at("catacomb_levels")));
    CHECK(catacomb_rule(t, 2 * t.at("catacomb_tombs"), 0, 0, 1).second == std::min<I64>(4, t.at("catacomb_levels") + 1));
    CHECK(catacomb_rule(t, t.at("catacomb_tombs"), 0, 0, 4).second == 4);   // never fewer than the dungeon's levels
    CHECK(quarter_levels(t, 0, 0) == 0);
    CHECK(quarter_levels(t, 0, 5) == 1);
    CHECK(quarter_levels(t, t.at("quarter_pop_2"), 5) == std::min<I64>(2, t.at("quarter_levels_max")));
    CHECK(quarter_levels(t, t.at("quarter_pop_3"), 5) == std::min<I64>(3, t.at("quarter_levels_max")));
    CHECK(quarter_levels(t, t.at("quarter_pop_3"), 2) == std::min<I64>(2, t.at("quarter_levels_max")));   // G < q
    CHECK(gate_hall_half(14, 0) == 2);       // never under 2
    CHECK(gate_hall_half(14, 10000) == 14);  // the style's hall
    CHECK(gate_hall_half(14, 400) == 14);    // isqrt(400) * 707 div 1000 = 14
    CHECK(gate_hall_half(14, 100) == 6);     // 7 -> the even 6
    CHECK(decay_band({300, 1000, 2500}, 299) == 1);
    CHECK(decay_band({300, 1000, 2500}, 300) == 2);
    CHECK(decay_band({300, 1000, 2500}, 2500) == 4);
    CHECK(level_rough(3, 1));
    CHECK(level_rough(2, 4));
    CHECK_FALSE(level_rough(2, 3));
    CHECK_FALSE(level_rough(1, 2));
}

TEST_CASE("P6-09 7.8: an outline keeps inside its rectangle and convex; a winding passage has at most 16 inner points") {
    for (const Rect& rc : std::vector<Rect>{{0, 0, 1, 1}, {0, 0, 2, 2}, {-4, 2, 4, 6}, {0, 0, 8, 3}, {3, -9, 11, -1}, {0, 0, 20, 1}, {-2, 5, -1, 19}}) {
        for (I64 seed = 0; seed < 12; ++seed) {
            const auto o = outline(rc, [seed](int c, int axis, I64 n) { return (seed * 7 + c * 3 + axis) % n; });
            CAPTURE(rect_text(rc));
            CAPTURE(pts_text(o));
            CHECK(o.size() >= 4U);
            CHECK(o.size() <= 8U);
            bool pos = true, neg = true;
            for (std::size_t k = 0; k < o.size(); ++k) {
                const Pt &a = o[k], &b = o[(k + 1) % o.size()], &c = o[(k + 2) % o.size()];
                CHECK(a != b);
                CHECK((a.first >= 2 * rc[0] && a.first <= 2 * rc[2] && a.second >= 2 * rc[1] && a.second <= 2 * rc[3]));
                const I64 cr = (b.first - a.first) * (c.second - b.second) - (b.second - a.second) * (c.first - b.first);
                pos = pos && cr >= 0;
                neg = neg && cr <= 0;
            }
            CHECK((pos || neg));
        }
    }
    CHECK(outline({0, 0, 1, 1}, [](int, int, I64) { return I64{0}; }).size() == 4U);   // a 2 m side: the corners meet, duplicates dropped
    // ruling R2-3: both cuts are bounded by the shorter side, S = max(1, min(Lf, Lr) div 3). A gallery 2 m wide and 40 m
    // long loses 1 m at each corner whatever is drawn; under r2 the long cut could reach 13 m
    for (const I64 drawn : {I64{0}, I64{5}, I64{12}}) {
        I64 largest_n = 0;
        const auto along_f = outline({0, 0, 20, 1}, [drawn, &largest_n](int, int, I64 n) {
            largest_n = std::max(largest_n, n);
            return drawn % n;
        });
        CHECK(largest_n == 1);
        CHECK(along_f == std::vector<Pt>{{1, 0}, {39, 0}, {40, 1}, {39, 2}, {1, 2}, {0, 1}});
        const auto along_r = outline({0, 0, 1, 20}, [drawn](int, int, I64 n) { return drawn % n; });
        CHECK(along_r == std::vector<Pt>{{1, 0}, {2, 1}, {2, 39}, {1, 40}, {0, 39}, {0, 1}});
    }
    {   // an 18 m by 8 m room: S = 8 div 3 = 2 on both axes (r2 gave 6 along the long side)
        I64 largest_n = 0;
        const auto o = outline({0, 0, 9, 4}, [&largest_n](int, int, I64 n) {
            largest_n = std::max(largest_n, n);
            return n - 1;
        });
        CHECK(largest_n == 2);
        CHECK(o == std::vector<Pt>{{2, 0}, {16, 0}, {18, 2}, {18, 6}, {16, 8}, {2, 8}, {0, 6}, {0, 2}});
    }
    for (const I64 gamma : {I64{1}, I64{2}, I64{8}, I64{16}, I64{17}, I64{40}, I64{64}}) {
        const auto w = winding({0, -2, 4, 2}, 0, 0, gamma, [](I64) { return I64{1}; });
        CAPTURE(gamma);
        CHECK(w.size() <= 16U);
        if (gamma == 1) CHECK(w.empty());
        for (std::size_t k = 0; k + 1 < w.size(); ++k) CHECK(w[k].first < w[k + 1].first);   // it runs away from the parent
        for (const Pt& q : w) {
            CHECK(q.first > 8);
            CHECK(q.first < 8 + 2 * gamma);
        }
    }
}

TEST_CASE("P6-09 9.3, ruling R2-2: the plain line of a major catacomb fills every level, the deepest included") {
    const std::vector<I64> eight = {1, 2, 3, 4, 5, 6, 7, 8};
    // a necropolis that is no catacomb: a tomb with a row on its own level, the others on ordinal 1
    CHECK(tomb_ordinals(eight, {{2, 2}}, false, 2, 2) == std::vector<I64>{1, 2, 1, 1, 1, 1, 1, 1});
    // T_c = 2 with no rows: 1 + (k mod 2), so both levels hold burials (r2's 1 + (k mod 1) put them all on level 1)
    CHECK(tomb_ordinals(eight, {}, true, 1, 2) == std::vector<I64>{1, 2, 1, 2, 1, 2, 1, 2});
    CHECK(tomb_ordinals(eight, {}, true, 1, 3) == std::vector<I64>{1, 2, 3, 1, 2, 3, 1, 2});
    // a tomb with a row keeps T_c - (T - l) and does not use up a k: tomb 3 (levels 1 of T = 1) lies deepest
    CHECK(tomb_ordinals(eight, {{3, 1}}, true, 1, 2) == std::vector<I64>{1, 2, 2, 1, 2, 1, 2, 1});
    CHECK(tomb_ordinals(eight, {{2, 3}, {5, 1}}, true, 3, 4) == std::vector<I64>{1, 4, 2, 3, 2, 4, 1, 2});
    for (I64 Tc = 2; Tc <= 4; ++Tc) {   // with at least T_c plain tombs every ordinal 1 .. T_c is used
        std::vector<I64> tombs;
        for (I64 x = 1; x <= Tc; ++x) tombs.push_back(x);
        const auto o = tomb_ordinals(tombs, {}, true, 1, Tc);
        CHECK(std::set<I64>(o.begin(), o.end()).size() == static_cast<std::size_t>(Tc));
    }
}

TEST_CASE("P6-09 17.1: the blob codec round-trips, an empty list is zero bytes, and the strict decoder refuses bad blobs") {
    for (const auto& pts : std::vector<std::vector<Pt>>{{}, {{0, 0}}, {{1, 2}, {-3, 4}, {-3, -200}}, {{4096, -4096}, {0, 0}, {63, 64}, {-64, -65}}}) {
        const auto back = decode_points(encode_points(pts));
        REQUIRE(back.has_value());
        CHECK(*back == pts);
    }
    CHECK(encode_points({}).empty());
    CHECK(hex(encode_points({{0, 0}})) == "010000");
    CHECK(hex(encode_points({{1, -1}})) == "010201");
    CHECK_FALSE(decode_points(std::string("\x00", 1)).has_value());           // a count of 0 is not canonical: no points is no bytes
    CHECK_FALSE(decode_points(std::string("\x01\x00", 2)).has_value());       // short
    CHECK_FALSE(decode_points(std::string("\x01\x00\x00\x00", 4)).has_value());   // trailing byte
    CHECK_FALSE(decode_points(std::string("\x81\x00\x00\x00", 4)).has_value());   // a non-minimal varint
}

TEST_CASE("P6-09 27.3: the port reproduces every `vector` line of the golden but the keyed draws") {
    std::vector<std::string> want;
    for (const std::string& l : golden_after("vector ")) {
        if (l.rfind("draw ", 0) != 0) want.push_back(l);
    }
    const auto got = vectors();
    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] == want[i]);
}

TEST_CASE("P6-09 16: the golden's draws are P3-02's draw on the keys of streams 181 to 184, with pick and chance") {
    const std::map<std::string, std::string> names = {{"shape", "derive.structures.shape"}, {"grow", "derive.structures.grow"},
                                                      {"wear", "derive.structures.wear"}, {"rough", "derive.structures.rough"}};
    const auto lines = golden_after("vector draw ");
    REQUIRE(lines.size() == 40U);
    for (const std::string& l : lines) {
        const auto w = words(l);   // <stream> seed S w W kappa K b B k K : U pick3 P chance500 C
        REQUIRE(w.size() == 17U);
        CAPTURE(l);
        const std::uint64_t key = worldgen::stream_key(std::stoull(w[2]), names.at(w[0]));
        const std::uint64_t u = worldgen::history::draw(key, std::stoull(w[4]), std::stoull(w[6]), std::stoull(w[8]), std::stoull(w[10]));
        CHECK(u == std::stoull(w[12]));
        CHECK(worldgen::history::pick(u, 3) == std::stoull(w[14]));
        CHECK((worldgen::history::pick(u, 1000) < 500 ? 1 : 0) == std::stoi(w[16]));
    }
    for (const auto& [n, name] : streams()) {
        const auto g = golden_after("constant stream " + d(n) + " ");
        REQUIRE(g.size() == 1U);
        CHECK(g[0] == name + " " + std::to_string(worldgen::stream_key(0, name)));
    }
}

TEST_CASE("P6-09 16, 17.5: the engine's stream names and pure rules are the port's") {
    P609_REQUIRE_INTEGRATED();
    for (const auto& [n, name] : streams()) CHECK(p609api::engine_stream_name(static_cast<int>(n)) == name);
    for (I64 x = -5; x <= 5; ++x) {
        for (I64 y = -5; y <= 5; ++y) CHECK(p609api::engine_card({x, y}) == card({x, y}));
    }
    for (int f = 0; f < 4; ++f) {
        for (const Pt& ab : std::vector<Pt>{{0, 0}, {3, 1}, {-2, 5}, {-7, -9}}) {
            CHECK(p609api::engine_local_to_plan({10, -20}, f, ab.first, ab.second) == local_to_plan({10, -20}, f, ab.first, ab.second));
        }
        for (const Rect& rc : std::vector<Rect>{{0, -2, 3, 1}, {-4, -4, -1, 0}, {2, 3, 9, 4}}) CHECK(p609api::engine_room_rect({10, -20}, f, rc) == room_rect({10, -20}, f, rc));
    }
    for (const Rect& rc : std::vector<Rect>{{0, 0, 1, 1}, {0, 0, 2, 2}, {-4, 2, 4, 6}, {0, 0, 8, 3}, {0, 0, 20, 1}, {0, 0, 1, 20}, {0, 0, 9, 4}}) {   // the last three: R2-3
        for (const std::array<I64, 4>& cuts : std::vector<std::array<I64, 4>>{{0, 0, 0, 0}, {1, 0, 1, 0}, {1, 1, 1, 1}, {2, 1, 0, 2}}) {
            CHECK(p609api::engine_outline(rc, cuts) == outline(rc, [&cuts](int c, int axis, I64 n) { return (cuts[static_cast<std::size_t>(c)] + axis) % n; }));
        }
    }
    for (const I64 gamma : {I64{1}, I64{2}, I64{8}, I64{40}}) {
        for (const int sigma : {0, 1, 2, 3}) {
            CHECK(p609api::engine_winding({0, -2, 4, 2}, sigma, 0, gamma) == winding({0, -2, 4, 2}, sigma, 0, gamma, [](I64 j) { return (j % 3) - 1; }));
        }
    }
    const Map t = shipped_tuning();
    for (const I64 n : {I64{1}, I64{2}, t.at("catacomb_tombs"), 2 * t.at("catacomb_tombs")}) {
        for (const I64 pop : {I64{0}, t.at("catacomb_pop")}) {
            for (const I64 T : {I64{1}, I64{3}, I64{4}}) CHECK(p609api::engine_catacomb(t, n, pop, 0, T) == catacomb_rule(t, n, pop, 0, T));
        }
    }
}

// --- 27.4: the hand grids --------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09 27.4: grids.txt holds the nineteen hand grids and the four of round 2 that the golden was written from") {
    const auto gs = grids();
    REQUIRE(gs.size() == 43U);   // 19 of r2, 4 of round 2, 8 of round 3, 12 of round 4
    const std::vector<std::string> names = {"tower_slope", "tower_ruined", "tower_wet", "reserved_cell", "seat_keep", "mine_plot_ore_left",
                                            "child_mine_seal", "mountain_hold", "hill_hold", "goblin_warren_sealed", "necropolis_5",
                                            "catacomb_12", "goblin_tomb", "barrow_plain", "barrow_ghouls", "lair_horror_awake",
                                            "fallen_temple_relic", "undercroft_no_plot", "undercroft_dug_necropolis",
                                            "great_second_fit", "great_none_fit", "catacomb_plain_two_levels", "gallery_long_rough",
                                            "great_worthy_beats_large", "great_none_worthy", "great_none_worthy_none_fit",
                                            "great_worthy_none_fit", "great_rank_0", "great_rank_1", "great_worthy_disused",
                                            "great_worthy_min_0", "great_three_fit", "great_four_cap", "great_count_1",
                                            "great_count_8", "great_count_min_0", "great_second_unfit", "great_unworthy_never",
                                            "great_none_worthy_three", "hold_pop_999", "hold_pop_1000", "hold_pop_2999",
                                            "hold_pop_3000"};
    for (std::size_t i = 0; i < gs.size(); ++i) {
        CHECK(gs[i].name == names[i]);
        CHECK_FALSE(golden_with("grid " + gs[i].name + " table structure ").empty());
        CHECK(golden_with("grid " + gs[i].name + " meta ").size() == 19U);   // P6-09d 12 (r3): the eight hold counters too
    }
    std::string text;
    for (const std::string& l : file_lines(grids_path(), true)) text += l + "\n";
    CHECK(golden_with("grids_sha256 ") == std::vector<std::string>{"grids_sha256 " + worldgen::sha256_hex(std::string_view(text))});
}

TEST_CASE("P6-09 7.7, 9.6, 12: the golden's barrows by hand (a plain sealed chamber; the same held by ghouls, dug into)") {
    // a plain barrow with three fallen figures: one mound level, one burial chamber, a sealed door, three burials
    const auto s = grid_rows("barrow_plain", "structure");
    REQUIRE(s.size() == 1U);
    CHECK(num(s[0][1]) == 12);    // type barrow
    CHECK(num(s[0][2]) == 4);     // family crypt
    CHECK(num(s[0][16]) == 2);    // entry: mouth
    CHECK(num(s[0][19]) == 4);    // state sealed
    const auto lv = grid_rows("barrow_plain", "structure_level");
    REQUIRE(lv.size() == 1U);
    CHECK(num(lv[0][2]) == 10);   // mound
    const auto rm = grid_rows("barrow_plain", "structure_room");
    REQUIRE(rm.size() == 1U);
    CHECK(num(rm[0][3]) == 9);    // burial chamber
    const auto lk = grid_rows("barrow_plain", "structure_link");
    REQUIRE(lk.size() == 1U);
    CHECK(num(lk[0][2]) == 1);
    CHECK(num(lk[0][3]) == 2);    // sealed
    const auto it = grid_rows("barrow_plain", "structure_item");
    REQUIRE(it.size() == 3U);
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK(num(it[i][3]) == 7);
        CHECK(num(it[i][4]) == 21 + static_cast<I64>(i));
    }
    CHECK(grid_meta("barrow_plain", "burrows") == 0);
    // held by ghouls, which dig: taken, the door still sealed, exactly one way-in burrow of width 1 after every other link
    const auto gs = grid_rows("barrow_ghouls", "structure");
    CHECK(num(gs.at(0)[19]) == 5);
    const auto gl = grid_rows("barrow_ghouls", "structure_link");
    REQUIRE(gl.size() == 2U);
    CHECK(num(gl[0][3]) == 2);
    CHECK(num(gl[1][2]) == 8);
    CHECK(num(gl[1][3]) == 0);
    CHECK(num(gl[1][6]) == 0);    // a = 0: from outside
    CHECK(num(gl[1][7]) == 1);
    CHECK(num(gl[1][10]) == 1);
    CHECK(grid_meta("barrow_ghouls", "burrows") == 1);
    CHECK(grid_meta("barrow_ghouls", "burrow_unplaced") == 0);
    const auto gi = grid_rows("barrow_ghouls", "structure_item");
    REQUIRE(gi.size() == 4U);
    CHECK(num(gi[0][3]) == 2);    // the creature place first, then the burials
}

TEST_CASE("P6-09 10, 12.2, 9.3: the golden's holds, ruined tower and necropolis by hand") {
    // a ruined tower of decay 4 with books: fallen, storeys lost, the books still have rooms
    const auto t = grid_rows("tower_ruined", "structure");
    CHECK(num(t.at(0)[19]) == 3);
    CHECK(num(t[0][20]) == 4);
    // 12.2: n_lost = min(n_up, storeys_lost_4 = 6), so every storey above the ground floor is gone (a tower has 2 to 4)
    CHECK(num(t[0][21]) >= shipped_kit("tower").at("up_min"));
    CHECK(num(t[0][21]) <= shipped_kit("tower").at("up_max"));
    CHECK(grid_rows("tower_ruined", "structure_item").size() == 2U);
    for (const auto& r : grid_rows("tower_ruined", "structure_level")) CHECK(num(r[1]) <= 0);
    // a child mine at depth 3: entered from the hold, 1 + 3 main levels, each working level with its deepening event
    const auto c = grid_rows("child_mine_seal", "structure");
    REQUIRE(c.size() == 2U);
    CHECK(num(c[0][1]) == 13);
    CHECK(num(c[1][1]) == 8);
    CHECK(num(c[1][5]) == 1);     // parent: the hold
    CHECK(num(c[1][6]) >= 1);     // parent_room
    CHECK(num(c[1][16]) == 6);    // entry: from the parent structure
    std::vector<I64> events;
    for (const auto& r : grid_rows("child_mine_seal", "structure_level")) {
        if (num(r[0]) == 2 && num(r[2]) == 6) events.push_back(num(r[5]));
    }
    CHECK(events == std::vector<I64>{903, 902, 901});   // ascending level: the deepest first
    // a mountain hold with a below square: room 1 is the gate hall (entry), the square the great hall; quarters on three levels
    const auto h = grid_rows("mountain_hold", "structure_room");
    REQUIRE(h.size() >= 4U);
    CHECK(num(h[0][3]) == 1);
    CHECK(num(h[1][3]) == 3);
    CHECK(num(h[1][10]) > 0);
    std::set<I64> quarter_levels_seen;
    I64 lots = 0;
    for (const auto& r : h) {
        if (num(r[3]) == 6) {
            quarter_levels_seen.insert(num(r[2]));
            lots += num(r[11]);
        }
    }
    CHECK(quarter_levels_seen == std::set<I64>{-3, -2, -1});
    CHECK(lots == 12);   // 4 + 3 lots on the first gallery, 5 on the third
    // a hill hold without a below square: room 1 is the great hall
    CHECK(num(grid_rows("hill_hold", "structure_room").at(0)[3]) == 3);
    // a goblin hold, warren depth 2, sealed: two delving levels with their events, a gate chamber and the seal
    std::vector<I64> delving;
    for (const auto& r : grid_rows("goblin_warren_sealed", "structure_level")) {
        if (num(r[2]) == 9) delving.push_back(num(r[5]));
    }
    CHECK(delving == std::vector<I64>{820, 800});
    bool gate = false, sealed = false;
    for (const auto& r : grid_rows("goblin_warren_sealed", "structure_room")) gate = gate || num(r[3]) == 10;
    for (const auto& r : grid_rows("goblin_warren_sealed", "structure_link")) sealed = sealed || (num(r[3]) == 2 && num(r[2]) != 1);
    CHECK(gate);
    CHECK(sealed);
    // a necropolis of five tombs: one structure, the first tomb its owner, the others members, five burials
    const auto ns = grid_rows("necropolis_5", "structure_site");
    I64 owners = 0, members = 0, burials = 0;
    for (const auto& r : ns) {
        owners += num(r[2]) == 1 ? 1 : 0;
        members += num(r[2]) == 2 ? 1 : 0;
    }
    CHECK(owners == 1);
    CHECK(members == 4);
    for (const auto& r : grid_rows("necropolis_5", "structure_item")) burials += num(r[3]) == 7 ? 1 : 0;
    CHECK(burials == 5);
    CHECK(num(grid_rows("necropolis_5", "structure").at(0)[30]) == 0);
    // twelve tombs: a major catacomb of at least catacomb_levels main levels
    const auto cs = grid_rows("catacomb_12", "structure");
    CHECK(num(cs.at(0)[30]) == 1);
    I64 main = 0;
    for (const auto& r : grid_rows("catacomb_12", "structure_level")) main += num(r[3]) > 0 ? 1 : 0;
    CHECK(main >= shipped_tuning().at("catacomb_levels"));
    CHECK(main <= 4);
    CHECK(grid_meta("catacomb_12", "catacombs") == 1);
    // an undercroft held by a digger beside a necropolis on the same plan: a burrow into the neighbour
    bool into = false;
    for (const auto& r : grid_rows("undercroft_dug_necropolis", "structure_link")) into = into || (num(r[2]) == 8 && num(r[8]) == 2 && num(r[9]) >= 1);
    CHECK(into);
}

TEST_CASE("P6-09 rulings R3-1 and R3-2: the golden's round-3 grids by hand (worthy candidates first, the order by great_rank)") {
    // structure row: [1] type, [4] owner id, [19] state, [29] great. A working mine (type 8, state 1) whose dungeon row has
    // no inhabitant and no goal is the unworthy candidate; it has four levels and is first in the order of 9.5.
    const auto kept = [](const char* name, I64 id) {   // the rooms of structure `id` that are not collapsed
        I64 n = 0;
        for (const auto& r : grid_rows(name, "structure_room")) n += (num(r[0]) == id && num(r[4]) != 2) ? 1 : 0;
        return n;
    };
    const auto has_line = [](const char* name, const std::vector<std::string>& line) {
        for (const Grid& g : grids()) {
            if (g.name != name) continue;
            for (const auto& l : g.lines) {
                if (l == line) return true;
            }
        }
        return false;
    };
    const I64 great_min = shipped_tuning().at("great_min");
    {
        // (a) great_worthy_beats_large: the mine (77 rooms as the great dungeon, fit) is unworthy; a lair of two levels with
        // a monster is worthy and fit, so it is chosen although it is smaller and later in the order
        const char* name = "great_worthy_beats_large";
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 2U);
        CHECK(num(s[0][1]) == 8);
        CHECK(num(s[0][19]) == 1);    // in use
        CHECK(num(s[0][29]) == 0);
        CHECK(num(s[1][1]) == 7);
        CHECK(num(s[1][29]) == 1);
        CHECK(grid_meta(name, "great") == 2);
        CHECK(has_line(name, {"dungeon", "1", "0", "0", "0", "0", "4"}));   // nobody and nothing in the mine
        CHECK(has_line(name, {"dungeon", "2", "1", "3", "0", "0", "2"}));   // an inhabitant in the lair
        CHECK(kept(name, 1) > kept(name, 2));   // the mine is the larger, also built as an ordinary structure
        CHECK(kept(name, 2) >= great_min);
    }
    {
        // (b) great_none_worthy: two working mines with empty rows: no candidate is worthy, so R2-1 as before over all:
        // the first (four levels) is fit and chosen
        const char* name = "great_none_worthy";
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 2U);
        for (const auto& r : s) {
            CHECK(num(r[1]) == 8);
            CHECK(num(r[19]) == 1);
        }
        CHECK(num(s[0][29]) == 1);
        CHECK(num(s[1][29]) == 0);
        CHECK(grid_meta(name, "great") == 1);
        CHECK(kept(name, 1) >= great_min);
        // great_none_worthy_none_fit: mines of two levels and one, great_min 40: none is fit, the one of most rooms
        const char* none = "great_none_worthy_none_fit";
        CHECK(has_line(none, {"tuning", "great_min", "40"}));
        CHECK(grid_meta(none, "great") == 1);
        CHECK(kept(none, 1) < 40);
        CHECK(kept(none, 2) < kept(none, 1));
    }
    {
        // (c) great_worthy_none_fit: great_min 30. Candidates: the working mine (site 3, unworthy, 79 rooms as the
        // great dungeon and so fit), the fallen temple with a relic (site 1, worthy, 4 rooms), the lair (site 2, worthy,
        // 21 rooms); by the shipped great_rank 1 of R4-1 the temple with its prize is first, then the mine, then the lair. No worthy candidate is fit: the worthy one with most rooms is chosen, not the fit unworthy mine
        const char* name = "great_worthy_none_fit";
        CHECK(has_line(name, {"tuning", "great_min", "30"}));
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 3U);
        I64 temple = 0, lair = 0, mine = 0;
        for (const auto& r : s) {
            if (num(r[1]) == 3) temple = num(r[0]);
            if (num(r[1]) == 7) lair = num(r[0]);
            if (num(r[1]) == 8) mine = num(r[0]);
            CHECK(num(r[29]) == (num(r[1]) == 7 ? 1 : 0));
        }
        REQUIRE(temple != 0);
        REQUIRE(lair != 0);
        REQUIRE(mine != 0);
        CHECK(grid_meta(name, "great") == lair);
        CHECK(kept(name, lair) < 30);
        CHECK(kept(name, temple) < kept(name, lair));
        CHECK(kept(name, mine) >= 30);   // fit even as an ordinary structure, and still not chosen
    }
    {
        // (d) great_rank_0 and great_rank_1: lair 1 has three levels and no prize, lair 2 two levels and one prize; both
        // are worthy and fit. Rank 0 orders by (T, prizes): lair 1 first. Rank 1 orders by (prizes, T): lair 2 first
        // (round 4: great_rank ships as 1, so the grid of value 0 is the one that sets it; both set great_count 1, which
        // keeps the pair a test of the order alone)
        CHECK_FALSE(has_line("great_rank_0", {"tuning", "great_rank", "1"}));
        CHECK(has_line("great_rank_0", {"tuning", "great_rank", "0"}));
        CHECK(has_line("great_rank_1", {"tuning", "great_rank", "1"}));
        CHECK(has_line("great_rank_0", {"tuning", "great_count", "1"}));
        CHECK(has_line("great_rank_1", {"tuning", "great_count", "1"}));
        for (const char* name : {"great_rank_0", "great_rank_1"}) {
            CAPTURE(name);
            const auto s = grid_rows(name, "structure");
            REQUIRE(s.size() == 2U);
            CHECK(num(s[0][1]) == 7);
            CHECK(num(s[1][1]) == 7);
            CHECK(has_line(name, {"dungeon", "1", "1", "3", "0", "0", "3"}));
            CHECK(has_line(name, {"dungeon", "2", "1", "4", "2", "61", "2"}));
            CHECK(has_line(name, {"prize", "61", "2", "2", "7"}));
        }
        CHECK(grid_meta("great_rank_0", "great") == 1);
        CHECK(grid_meta("great_rank_1", "great") == 2);
        CHECK(kept("great_rank_0", 1) >= great_min);
        CHECK(kept("great_rank_1", 2) >= great_min);
        // the field changes the choice only: the structures and their sites are the same in both grids
        CHECK(grid_rows("great_rank_0", "structure_site") == grid_rows("great_rank_1", "structure_site"));
        CHECK(grid_rows("great_rank_0", "structure").size() == grid_rows("great_rank_1", "structure").size());
    }
    {
        // (e) great_worthy_disused: both mines have empty dungeon rows; the second was abandoned in year 5000 (site
        // ending 7), so its state is not 1 and it is worthy for that alone; the working mine of four levels is not
        for (const char* name : {"great_worthy_disused", "great_worthy_min_0"}) {
            CAPTURE(name);
            const auto s = grid_rows(name, "structure");
            REQUIRE(s.size() == 2U);
            CHECK(num(s[0][1]) == 8);
            CHECK(num(s[0][19]) == 1);
            CHECK(num(s[1][1]) == 8);
            CHECK(num(s[1][19]) == 2);    // abandoned
            CHECK(num(s[0][29]) == 0);
            CHECK(num(s[1][29]) == 1);
            CHECK(grid_meta(name, "great") == 2);
            CHECK(has_line(name, {"dungeon", "1", "0", "0", "0", "0", "4"}));
            CHECK(has_line(name, {"dungeon", "2", "0", "0", "0", "0", "2"}));
        }
        // great_min 0 makes no trial and still takes the first worthy candidate, not the first candidate; the rows of
        // the two grids are equal
        CHECK(has_line("great_worthy_min_0", {"tuning", "great_min", "0"}));
        for (const char* tn : {"structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"}) {
            CHECK(grid_rows("great_worthy_disused", tn) == grid_rows("great_worthy_min_0", tn));
        }
    }
}

TEST_CASE("P6-09 rulings R4-2 and R4-3: the golden's round-4 grids by hand (up to great_count great dungeons from the worthy and fit, quarters by population)") {
    // structure row: [0] id, [1] type (7 lair, 8 mine, 3 temple), [4] owner id (the site), [29] great
    const auto kept = [](const char* name, I64 id) {   // the rooms of structure `id` that are not collapsed
        I64 n = 0;
        for (const auto& r : grid_rows(name, "structure_room")) n += (num(r[0]) == id && num(r[4]) != 2) ? 1 : 0;
        return n;
    };
    const auto has_line = [](const char* name, const std::vector<std::string>& line) {
        for (const Grid& g : grids()) {
            if (g.name != name) continue;
            for (const auto& l : g.lines) {
                if (l == line) return true;
            }
        }
        return false;
    };
    const auto greats = [](const char* name) {   // the structure ids with great = 1, ascending
        std::vector<I64> out;
        for (const auto& r : grid_rows(name, "structure")) {
            if (num(r[29]) == 1) out.push_back(num(r[0]));
        }
        std::sort(out.begin(), out.end());
        return out;
    };
    std::map<std::string, GreatRule> rule;
    for (const GreatRule& g : great_rules()) {
        if (g.kind == "grid") rule[g.name] = g;
    }
    const I64 great_min = shipped_tuning().at("great_min");
    REQUIRE(shipped_tuning().at("great_count") == 3);
    REQUIRE(shipped_tuning().at("great_rank") == 1);
    // Four lairs with a monster: site 1 two levels and two prizes, site 2 four levels and none, site 3 three levels and
    // three prizes, site 4 two levels and one prize. By great_rank 1 the order is that of the prizes: 3, 1, 4, 2.
    for (const char* name : {"great_four_cap", "great_count_1", "great_count_8", "great_count_min_0"}) {
        CAPTURE(name);
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 4U);
        for (std::size_t i = 0; i < 4; ++i) {
            CHECK(num(s[i][0]) == static_cast<I64>(i + 1));
            CHECK(num(s[i][1]) == 7);
            CHECK(num(s[i][4]) == static_cast<I64>(i + 1));
        }
        REQUIRE(rule.count(name) == 1U);
        CHECK(rule[name].candidates == std::vector<I64>{3, 1, 4, 2});
        CHECK(rule[name].worthy == std::vector<I64>{3, 1, 4, 2});
        CHECK(rule[name].chosen == 3);
        CHECK(grid_meta(name, "great") == 3);   // structures.great is the first one
    }
    {
        // (a) great_three_fit: the first three lairs alone; all are worthy and fit, all are chosen, in the order 3, 1, 2
        const char* name = "great_three_fit";
        REQUIRE(grid_rows(name, "structure").size() == 3U);
        CHECK(greats(name) == std::vector<I64>{1, 2, 3});
        CHECK(grid_meta(name, "great") == 3);
        REQUIRE(rule.count(name) == 1U);
        CHECK(rule[name].candidates == std::vector<I64>{3, 1, 2});
        CHECK(rule[name].also == std::vector<I64>{1, 2});
        CHECK(rule[name].tried.size() == 3U);
        for (const I64 id : {1, 2, 3}) {
            CHECK(kept(name, id) >= great_min);
            CHECK(kept(name, id) == rule[name].tried_rooms(id));   // built for the world, each stores what its trial stored
        }
    }
    {
        // great_four_cap: a fourth fit worthy candidate is not chosen: great_count 3 great dungeons, 3, 1 and 4; site 2,
        // the largest by levels and last by prizes, is an ordinary structure and is not even tried
        const char* name = "great_four_cap";
        CHECK(greats(name) == std::vector<I64>{1, 3, 4});
        CHECK(rule[name].also == std::vector<I64>{1, 4});
        CHECK(rule[name].tried.size() == 3U);
        CHECK(rule[name].tried_rooms(2) == -1);
        // the three great dungeons have the rows they have in great_count_8, and lair 2 the rows it has in great_count_1
        for (const char* tn : {"structure_level", "structure_room", "structure_link", "structure_item"}) {
            std::vector<std::vector<std::string>> a, b, c, e;
            for (const auto& r : grid_rows(name, tn)) (num(r[0]) == 2 ? c : a).push_back(r);
            for (const auto& r : grid_rows("great_count_8", tn)) {
                if (num(r[0]) != 2) b.push_back(r);
            }
            for (const auto& r : grid_rows("great_count_1", tn)) {
                if (num(r[0]) == 2) e.push_back(r);
            }
            CHECK(a == b);
            CHECK(c == e);   // a structure's rows are those of building it with its final great value, whatever was tried
        }
    }
    {
        // (d) great_count_1 is round 3: the first fit worthy candidate alone, one trial
        const char* name = "great_count_1";
        CHECK(has_line(name, {"tuning", "great_count", "1"}));
        CHECK(greats(name) == std::vector<I64>{3});
        CHECK(rule[name].also.empty());
        CHECK(rule[name].tried.size() == 1U);
        // lair 3 has the same rows whether or not further ones are chosen
        for (const char* tn : {"structure_level", "structure_room", "structure_link", "structure_item"}) {
            std::vector<std::vector<std::string>> a, b;
            for (const auto& r : grid_rows(name, tn)) {
                if (num(r[0]) == 3) a.push_back(r);
            }
            for (const auto& r : grid_rows("great_four_cap", tn)) {
                if (num(r[0]) == 3) b.push_back(r);
            }
            CHECK(a == b);
        }
        // great_count_8: no more great dungeons than there are worthy and fit candidates
        CHECK(has_line("great_count_8", {"tuning", "great_count", "8"}));
        CHECK(greats("great_count_8") == std::vector<I64>{1, 2, 3, 4});
        CHECK(rule["great_count_8"].also == std::vector<I64>{1, 4, 2});
        // great_count_min_0: great_min 0 makes no trial and every candidate fit: the first three worthy ones, and the
        // rows equal those of great_four_cap
        CHECK(has_line("great_count_min_0", {"tuning", "great_min", "0"}));
        CHECK(rule["great_count_min_0"].tried.empty());
        CHECK(rule["great_count_min_0"].also == std::vector<I64>{1, 4});
        for (const char* tn : {"structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"}) {
            CHECK(grid_rows("great_count_min_0", tn) == grid_rows("great_four_cap", tn));
        }
    }
    {
        // (b) great_second_unfit: a lair with two prizes (site 2), the fallen temple with a relic (site 1; 4 rooms even as
        // a great dungeon) and a lair with no prize (site 3). The second worthy candidate is unfit and skipped; the third
        // is chosen. No fallback: the temple is never a further great dungeon
        const char* name = "great_second_unfit";
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 3U);
        CHECK(num(s[0][1]) == 3);
        CHECK(num(s[0][29]) == 0);
        CHECK(greats(name) == std::vector<I64>{2, 3});
        CHECK(grid_meta(name, "great") == 2);
        REQUIRE(rule.count(name) == 1U);
        CHECK(rule[name].candidates == std::vector<I64>{2, 1, 3});
        CHECK(rule[name].worthy == std::vector<I64>{2, 1, 3});
        CHECK(rule[name].also == std::vector<I64>{3});
        CHECK(rule[name].tried_rooms(1) >= 0);
        CHECK(rule[name].tried_rooms(1) < great_min);
        CHECK(kept(name, 1) < great_min);
        CHECK(kept(name, 3) >= great_min);
    }
    {
        // (c) great_unworthy_never: a lair with a prize (site 1), a working mine of four levels with an empty row (site 2,
        // second in the order, fit and unworthy) and a lair with no prize (site 3). The mine is never a great dungeon and
        // is not tried; the lairs are
        const char* name = "great_unworthy_never";
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 3U);
        CHECK(num(s[1][1]) == 8);
        CHECK(num(s[1][19]) == 1);   // in use
        CHECK(num(s[1][29]) == 0);
        CHECK(has_line(name, {"dungeon", "2", "0", "0", "0", "0", "4"}));
        CHECK(greats(name) == std::vector<I64>{1, 3});
        REQUIRE(rule.count(name) == 1U);
        CHECK(rule[name].candidates == std::vector<I64>{1, 2, 3});
        CHECK(rule[name].worthy == std::vector<I64>{1, 3});
        CHECK(rule[name].also == std::vector<I64>{3});
        CHECK(rule[name].tried_rooms(2) == -1);
        CHECK(kept(name, 2) >= great_min);   // fit even as an ordinary structure
    }
    {
        // (e) great_none_worthy_three: three working mines with empty rows, each fit. No candidate is worthy: one great
        // dungeon by R2-1 over all of them, and no further one although great_count is 3
        const char* name = "great_none_worthy_three";
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 3U);
        for (const auto& r : s) CHECK(num(r[1]) == 8);
        CHECK(greats(name) == std::vector<I64>{1});
        REQUIRE(rule.count(name) == 1U);
        CHECK(rule[name].worthy.empty());
        CHECK(rule[name].also.empty());
        CHECK(rule[name].tried.size() == 1U);
        CHECK(kept(name, 2) >= great_min);
        // the same on the grids of earlier rounds: a first one chosen by a fallback has no further ones
        for (const char* old : {"great_none_worthy", "great_none_worthy_none_fit", "great_none_fit", "great_worthy_none_fit"}) {
            CAPTURE(old);
            CHECK(greats(old).size() == 1U);
            CHECK(rule[old].also.empty());
        }
    }
    {
        // (f) R4-3: the mountain hold of 27.4 with populations just below and at quarter_pop_2 1000 and quarter_pop_3 3000:
        // quarters (role 6, column [3]; level in [2]) on one, two, two and three levels
        const auto levels = [](const char* name) {
            std::set<I64> out;
            for (const auto& r : grid_rows(name, "structure_room")) {
                if (num(r[3]) == 6) out.insert(num(r[2]));
            }
            return out;
        };
        CHECK(levels("hold_pop_999") == std::set<I64>{-1});
        CHECK(levels("hold_pop_1000") == std::set<I64>{-2, -1});
        CHECK(levels("hold_pop_2999") == std::set<I64>{-2, -1});
        CHECK(levels("hold_pop_3000") == std::set<I64>{-3, -2, -1});
        CHECK(levels("mountain_hold") == std::set<I64>{-3, -2, -1});   // population 9000
        for (const char* name : {"hold_pop_999", "hold_pop_1000", "hold_pop_2999", "hold_pop_3000"}) {
            CAPTURE(name);
            CHECK(grid_rows(name, "structure").size() == 1U);
            CHECK(greats(name).empty());   // a hold is no candidate
            CHECK(grid_meta(name, "great") == 0);
        }
        // the golden's vectors hold the thresholds themselves
        CHECK(golden_with("vector quarter_levels pop 999 galleries 3 : 1").size() == 1U);
        CHECK(golden_with("vector quarter_levels pop 1000 galleries 3 : 2").size() == 1U);
        CHECK(golden_with("vector quarter_levels pop 2999 galleries 3 : 2").size() == 1U);
        CHECK(golden_with("vector quarter_levels pop 3000 galleries 3 : 3").size() == 1U);
    }
}

TEST_CASE("P6-09 rulings R2-1 to R2-3: the golden's round-2 grids by hand (the great dungeon's choice, a two-level catacomb, a long rough gallery)") {
    // R2-1, great_second_fit: a fallen temple with a relic on a town's reserved cell (three levels, a prize: first in the
    // order of 9.5) stores 4 rooms even as the great dungeon; a lair of three levels is second and fit, so it is chosen
    for (const char* name : {"great_second_fit", "great_none_fit"}) {
        CAPTURE(name);
        const auto s = grid_rows(name, "structure");
        REQUIRE(s.size() == 2U);
        CHECK(num(s[0][1]) == 3);     // temple, site 1
        CHECK(num(s[0][4]) == 1);
        CHECK(num(s[0][29]) == 0);    // not the great dungeon
        CHECK(num(s[1][1]) == 7);     // lair, site 2
        CHECK(num(s[1][4]) == 2);
        CHECK(num(s[1][29]) == 1);
        CHECK(grid_meta(name, "great") == 2);
        I64 temple_rooms = 0, lair_rooms = 0;
        for (const auto& r : grid_rows(name, "structure_room")) {
            if (num(r[4]) == 2) continue;   // collapsed rooms do not count
            temple_rooms += num(r[0]) == 1 ? 1 : 0;
            lair_rooms += num(r[0]) == 2 ? 1 : 0;
        }
        // the temple that was tried and not chosen is stored as an ordinary structure, as if it had never been tried
        CHECK(temple_rooms < shipped_tuning().at("great_min"));
        CHECK(lair_rooms >= shipped_tuning().at("great_min"));
        CHECK(lair_rooms < 64);       // great_none_fit sets great_min 64: no candidate is fit, the one of most rooms is chosen
    }
    bool none_fit_line = false;
    for (const Grid& g : grids()) {
        if (g.name != "great_none_fit") continue;
        for (const auto& l : g.lines) none_fit_line = none_fit_line || l == std::vector<std::string>{"tuning", "great_min", "64"};
    }
    CHECK(none_fit_line);
    // the two grids differ only in great_min, and the choice is the same: every row but the tuning is equal
    for (const char* tn : {"structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"}) {
        CHECK(grid_rows("great_second_fit", tn) == grid_rows("great_none_fit", tn));
    }
    // R2-2, catacomb_plain_two_levels: twelve tombs, none with a row: a major catacomb of two main levels, six burial
    // chambers on each (odd tombs on ordinal 1, even tombs on 2)
    const auto cs = grid_rows("catacomb_plain_two_levels", "structure");
    REQUIRE(cs.size() == 1U);
    CHECK(num(cs[0][30]) == 1);
    std::map<I64, I64> ordinal_of_level;
    for (const auto& r : grid_rows("catacomb_plain_two_levels", "structure_level")) {
        if (num(r[3]) > 0) ordinal_of_level[num(r[1])] = num(r[3]);
    }
    CHECK(ordinal_of_level.size() == 2U);
    std::map<I64, std::vector<I64>> tombs_on;   // ordinal -> the tombs of its burial chambers
    for (const auto& r : grid_rows("catacomb_plain_two_levels", "structure_room")) {
        if (num(r[3]) == 9) tombs_on[ordinal_of_level.at(num(r[2]))].push_back(num(r[9]));
    }
    for (auto& [o, tombs] : tombs_on) std::sort(tombs.begin(), tombs.end());
    CHECK(tombs_on[1] == std::vector<I64>{1, 3, 5, 7, 9, 11});
    CHECK(tombs_on[2] == std::vector<I64>{2, 4, 6, 8, 10, 12});
    // catacomb_12 (tomb 7 has a row with levels 1 of T = 1, so it lies on T_c = 2): both levels hold burials as well
    std::set<I64> burial_levels;
    for (const auto& r : grid_rows("catacomb_12", "structure_room")) {
        if (num(r[3]) == 9) burial_levels.insert(num(r[2]));
    }
    CHECK(burial_levels.size() == 2U);
    // R2-3, gallery_long_rough: a goblin ruler's tomb (a rough crypt) with galleries of 60 scaled steps. Every gallery
    // (role 16) is 2 m wide and its outline has six points: it loses 1 m at each corner and ends in no long taper
    const auto gs = grid_rows("gallery_long_rough", "structure");
    REQUIRE(gs.size() == 1U);
    CHECK(num(gs[0][22]) == 4);       // shape: burrow (rough)
    I64 galleries = 0, longest = 0;
    for (const auto& r : grid_rows("gallery_long_rough", "structure_room")) {
        if (num(r[3]) != 16) continue;
        ++galleries;
        const I64 du = num(r[7]) - num(r[5]), dv = num(r[8]) - num(r[6]);
        CHECK(std::min(du, dv) == 2);
        longest = std::max(longest, std::max(du, dv));
        std::string blob;
        for (std::size_t k = 0; k + 1 < r[12].size(); k += 2) blob += static_cast<char>(std::stoi(r[12].substr(k, 2), nullptr, 16));
        const auto pts = decode_points(blob);
        REQUIRE(pts.has_value());
        REQUIRE(pts->size() == 6U);
        for (const Pt& q : *pts) {   // every point within 1 m of a corner of the stored rectangle along both axes
            const I64 off_u = std::min(q.first - num(r[5]), num(r[7]) - q.first), off_v = std::min(q.second - num(r[6]), num(r[8]) - q.second);
            CHECK((off_u >= 0 && off_u <= 1));
            CHECK((off_v >= 0 && off_v <= 1));
        }
    }
    CHECK(galleries >= 2);
    CHECK(longest >= 40);
}

TEST_CASE("P6-09 17.5, 27.4: derive_structure_on_grid gives the golden's rows on every hand grid") {
    P609_REQUIRE_INTEGRATED();
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        const auto want = golden_after("grid " + g.name + " ");
        const auto got = p609api::engine_grid(g);
        REQUIRE(got.size() == want.size());
        for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] == want[i]);
    }
}

}  // TEST_SUITE
