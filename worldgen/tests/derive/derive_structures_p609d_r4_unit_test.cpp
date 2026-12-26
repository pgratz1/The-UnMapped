// P6-09d richer holds, revision r4 (docs/specs/p6-09d-richer-holds.md r4), 19.2 `worldgen-tests-structures-p609d-unit`:
// the small rules of 8.2 by hand and against the golden's `vector4` lines (the anchor of a hub, a gallery and a hall, the
// corner for every sign and for |dx| above, equal to and below |dy|, the walk, block(q), the join cover against the union
// of two gallery covers of width 2, the candidates of a round in key order, the stored points before, at and after the
// corner, the den depth under hold_den_deep_min), the rounds of a level on hand-made heads, and the r4 hand grids of
// worldgen/tests/data/holds/grids.txt, whose rows and `join` lines the golden holds (the engine's rows are compared with
// them by the case "derive on every hand grid" of derive_structures_p609d_unit_test.cpp).
//
// Everything here runs without the stage. Written without a compiler at hand (tests notes, section "P6-09d r4").

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09d_api.hpp"

namespace {

using namespace p609dapi;

// Column indices of the golden's grid rows.
constexpr std::size_t RM_SEQ = 1, RM_LEVEL = 2, RM_ROLE = 3, RM_STATE = 4, RM_U0 = 5, RM_V0 = 6, RM_U1 = 7, RM_V1 = 8, RM_PART = 10;
constexpr std::size_t LK_SEQ = 1, LK_KIND = 2, LK_A = 6, LK_B = 7, LK_PART = 11;

const std::vector<std::string>& r4_names() {
    static const std::vector<std::string> n = {"r4_three_galleries",  "r4_far_end_hall",   "r4_join_ends_at_row",         "r4_doorway",
                                               "r4_both_corners",     "r4_waits",          "r4_forced",                   "r4_hall_two_tunnels_chained",
                                               "r4_hall_centroid_outside", "r4_great_tie", "r4_fallen_row_carries",       "r4_den_two_steps",
                                               "r4_den_second_round", "r4_den_dropped"};
    return n;
}
std::vector<IRow> rooms(const std::string& grid) { return grid_rows(grid, "structure_room"); }
std::vector<IRow> links(const std::string& grid) { return grid_rows(grid, "structure_link"); }
std::vector<std::string> report(const std::string& grid) { return hgolden_after("grid " + grid + " report "); }
// The room that holds a plan part.
const IRow& part_room(const std::vector<IRow>& rm, I64 part) {
    for (const IRow& r : rm) {
        if (r.at(RM_PART) == part) return r;
    }
    FAIL("no room of part " << part);
    return rm.at(0);
}
// A `grid <name> join ...` line of the golden: what the reference's rounds decided for one join, in join order.
struct JoinLine {
    I64 level = 0, b = 0, a = 0, e = 0, p = 0, c = 0, D = 0, i = 0, forced = 0, passed = 0;
    std::vector<Pt> pts;
};
std::vector<JoinLine> join_lines(const std::string& grid) {
    std::vector<JoinLine> out;
    for (const std::string& l : hgolden_after("grid " + grid + " join ")) {
        const auto w = words(l);
        REQUIRE(w.size() == 23U);   // x<id>, then ten keys with a value, then `pts` and the points
        std::map<std::string, I64> v;
        for (std::size_t k = 1; k + 2 < w.size(); k += 2) v[w[k]] = std::stoll(w[k + 1]);
        JoinLine j;
        j.level = v.at("level");
        j.b = v.at("b");
        j.a = v.at("a");
        j.e = v.at("e");
        j.p = v.at("p");
        j.c = v.at("c");
        j.D = v.at("D");
        j.i = v.at("i");
        j.forced = v.at("forced");
        j.passed = v.at("passed");
        REQUIRE(w[21] == "pts");
        std::string cur;
        std::vector<I64> nums;
        for (const char ch : w[22] + "/") {
            if (ch == ',' || ch == '/') {
                nums.push_back(std::stoll(cur));
                cur.clear();
            } else {
                cur += ch;
            }
        }
        REQUIRE(nums.size() % 2U == 0U);
        for (std::size_t k = 0; k + 1 < nums.size(); k += 2) j.pts.push_back({nums[k], nums[k + 1]});
        out.push_back(j);
    }
    return out;
}
// The stored points of each link of a grid, by link seq.
std::map<I64, std::vector<Pt>> link_points(const std::string& grid) {
    std::map<I64, std::vector<Pt>> out;
    const auto lk = links(grid);
    const auto blobs = grid_blobs(grid, "structure_link");
    REQUIRE(lk.size() == blobs.size());
    for (std::size_t i = 0; i < lk.size(); ++i) {
        const auto dec = decode_points(blobs[i]);
        if (dec.has_value()) out[lk[i].at(LK_SEQ)] = *dec;
    }
    return out;
}
// The tree link of a room: the first link into it that is not the entrance and not a loop on itself.
const IRow* tree_link(const std::vector<IRow>& lk, I64 seq) {
    for (const IRow& l : lk) {
        if (l.at(LK_B) == seq && l.at(LK_KIND) != 1 && l.at(LK_A) != l.at(LK_B)) return &l;
    }
    return nullptr;
}
std::vector<I64> seqs(const std::vector<JoinLine>& js, bool of_a) {
    std::vector<I64> out;
    for (const JoinLine& j : js) out.push_back(of_a ? j.a : j.b);
    return out;
}

}  // namespace

TEST_SUITE("derive") {

// --- 8.2: the small rules --------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 8.2 (r4): the anchor, the corner, the walk and block(q), by hand") {
    using B4 = std::array<Pt, 4>;
    CHECK(chain_block({0, 0}) == B4{{{-1, -1}, {0, -1}, {-1, 0}, {0, 0}}});
    CHECK(chain_block({-3, 2}) == B4{{{-4, 1}, {-3, 1}, {-4, 2}, {-3, 2}}});
    // the hub clamps the end (r3's N); a hall gives its centroid; a gallery its nearer end point, the first on a tie
    const Rect hub = {-8, -8, 8, 8};
    CHECK(chain_anchor_hub(hub, {20, 3}) == Pt{8, 3});
    CHECK(chain_anchor_hub(hub, {-20, -30}) == Pt{-8, -8});
    CHECK(chain_anchor_hub(hub, {0, 0}) == Pt{0, 0});
    CHECK(chain_anchor_gallery({0, 0}, {10, 0}, {2, 3}) == Pt{0, 0});
    CHECK(chain_anchor_gallery({0, 0}, {10, 0}, {9, -4}) == Pt{10, 0});
    CHECK(chain_anchor_gallery({0, 0}, {10, 0}, {5, 7}) == Pt{0, 0});     // a tie: the first point
    CHECK(chain_anchor_gallery({10, 0}, {0, 0}, {5, 7}) == Pt{10, 0});    // the first point, whichever it is
    // K0 = (z.x, n.y) when |dx| >= |dy|, else (n.x, z.y); K1 is the other; no corner on a straight or empty route
    const auto K = [](Pt n, Pt z, int c) { return chain_route(n, z, c).K; };
    CHECK(K({0, 0}, {5, 3}, 0) == Pt{5, 0});
    CHECK(K({0, 0}, {5, 3}, 1) == Pt{0, 3});
    CHECK(K({0, 0}, {3, 5}, 0) == Pt{0, 5});
    CHECK(K({0, 0}, {3, 5}, 1) == Pt{3, 0});
    CHECK(K({0, 0}, {4, -4}, 0) == Pt{4, 0});      // equal: as for |dx| above |dy|
    CHECK(K({0, 0}, {-5, -3}, 0) == Pt{-5, 0});
    CHECK(K({0, 0}, {-3, 5}, 0) == Pt{0, 5});
    CHECK(K({10, -7}, {15, -4}, 0) == Pt{15, -7});
    CHECK_FALSE(chain_route({0, 0}, {6, 0}, 0).corner);
    CHECK_FALSE(chain_route({0, 0}, {6, 0}, 1).corner);
    CHECK_FALSE(chain_route({4, 4}, {4, 4}, 0).corner);
    CHECK(chain_route({0, 0}, {5, 3}, 0).D == 8);
    CHECK(chain_route({4, 4}, {4, 4}, 0).D == 0);
    // the walk runs from z to n in unit steps: q_0 = z, q_D = n, through the corner
    CHECK(chain_route({0, 0}, {3, -2}, 0).walk == std::vector<Pt>{{3, -2}, {3, -1}, {3, 0}, {2, 0}, {1, 0}, {0, 0}});
    CHECK(chain_route({0, 0}, {3, -2}, 1).walk == std::vector<Pt>{{3, -2}, {2, -2}, {1, -2}, {0, -2}, {0, -1}, {0, 0}});
    CHECK(chain_route({2, 5}, {7, 5}, 0).walk == std::vector<Pt>{{7, 5}, {6, 5}, {5, 5}, {4, 5}, {3, 5}, {2, 5}});
    CHECK(chain_route({4, 4}, {4, 4}, 0).walk == std::vector<Pt>{{4, 4}});
    for (const Pt z : {Pt{5, 3}, Pt{-5, 3}, Pt{3, -5}, Pt{-4, -4}, Pt{6, 0}, Pt{0, 0}}) {
        for (const int c : {0, 1}) {
            const ChainRoute r = chain_route({0, 0}, z, c);
            CAPTURE(z.first);
            CAPTURE(z.second);
            REQUIRE(static_cast<I64>(r.walk.size()) == r.D + 1);
            CHECK(r.walk.front() == z);
            CHECK(r.walk.back() == Pt{0, 0});
            for (std::size_t i = 1; i < r.walk.size(); ++i) {
                CHECK(chain_abs(r.walk[i].first - r.walk[i - 1].first) + chain_abs(r.walk[i].second - r.walk[i - 1].second) == 1);
            }
        }
    }
}

TEST_CASE("P6-09d 8.2 (r4): the stored points and the cover of a join, by hand") {
    // n = (0, 0), z = (6, -4), K0 = (6, 0) at walk index 4: the passage that ends before the corner or at it stores two
    // points (the corner is not strictly inside), one that ends after it three
    const ChainRoute r = chain_route({0, 0}, {6, -4}, 0);
    REQUIRE(r.corner);
    REQUIRE(r.K == Pt{6, 0});
    REQUIRE(r.walk.at(4) == Pt{6, 0});
    CHECK(chain_points(r, 0) == std::vector<Pt>{{6, -4}, {6, -4}});            // a doorway: two equal points
    CHECK(chain_points(r, 2) == std::vector<Pt>{{6, -2}, {6, -4}});
    CHECK(chain_points(r, 4) == std::vector<Pt>{{6, 0}, {6, -4}});
    CHECK(chain_points(r, 5) == std::vector<Pt>{{5, 0}, {6, 0}, {6, -4}});
    CHECK(chain_points(r, 10) == std::vector<Pt>{{0, 0}, {6, 0}, {6, -4}});
    CHECK(chain_points(chain_route({0, 0}, {0, 5}, 0), 5) == std::vector<Pt>{{0, 0}, {0, 5}});
    for (I64 i = 0; i <= r.D; ++i) CHECK(chain_straight(chain_points(r, i)));
    // the cover is the union of block(q) over the lattice points: cell for cell the two section-2 gallery covers of width 2
    const std::vector<std::vector<Pt>> joins = {{{0, 0}, {4, 0}, {4, 3}}, {{2, -3}, {2, 1}}, {{4, 4}, {4, 4}}, {{-5, -2}, {-5, -6}, {-1, -6}}};
    for (const auto& pts : joins) {
        Cover un;
        for (std::size_t i = 1; i < pts.size(); ++i) {
            const Cover g = gallery_cover(pts[i - 1], pts[i], JOIN_WIDTH);
            un.insert(g.begin(), g.end());
        }
        CHECK(chain_cover(pts) == un);
    }
    CHECK(chain_cover({{4, 4}, {4, 4}}).size() == 4U);
    CHECK(chain_cover({{0, 0}, {4, 0}}).size() == 12U);   // five lattice points: six cells long, two wide
    // a diagonal leg, one point or four points are no join (invariant 17)
    CHECK_FALSE(chain_straight({{0, 0}, {3, 2}}));
    CHECK_FALSE(chain_straight({{0, 0}, {3, 0}, {4, 2}}));
    CHECK_FALSE(chain_straight({{0, 0}}));
    CHECK_FALSE(chain_straight({{0, 0}, {1, 0}, {1, 1}, {2, 1}}));
    CHECK(chain_straight({{0, 0}, {0, 0}}));
    // a gallery of width 1 has no cover, so a join to its end point cannot be cut at it (T-23)
    CHECK(gallery_cover({28, 4}, {50, 4}, 1).empty());
}

TEST_CASE("P6-09d 7.4 (r4): a den is at least hold_den_deep_min steps deep; the bound wins over the draw and over ref_deep") {
    CHECK(quarter_size_r4(16, 3, 0, 0, 1) == quarter_size(16, 3, 0, 0));       // 1 = no bound: r3's size
    CHECK(quarter_size_r4(16, 3, 0, 0, 1) == Pt{8, 1});
    CHECK(quarter_size_r4(16, 3, 0, 0, 2) == Pt{8, 2});
    CHECK(quarter_size_r4(16, 1, 0, 600, 4).second == 4);
    CHECK(quarter_size_r4(16, 7, 0, 0, 2).second == 4);                         // the draw already gives more
    CHECK(quarter_size_r4(16, 7, 0, 600, 2).second == 8);
    for (const I64 ref : {I64{1}, I64{2}, I64{6}, I64{7}, I64{16}}) {
        for (const I64 u1 : {I64{0}, I64{300}, I64{600}}) {
            for (const I64 m : {I64{1}, I64{2}, I64{3}, I64{4}}) {
                const Pt q = quarter_size_r4(16, ref, 350, u1, m);
                CHECK(q.second == std::max(m, quarter_size(16, ref, 350, u1).second));
                CHECK(q.first == quarter_size(16, ref, 350, u1).first);         // the length does not change
            }
        }
    }
}

TEST_CASE("P6-09d 19.2 (r4): the port reproduces every `vector4` line of the golden") {
    std::map<std::string, I64> kinds;
    const auto want = hgolden_after("vector4 ");
    for (const std::string& l : want) ++kinds[words(l).at(0)];
    const std::map<std::string, I64> counts = {{"anchor_gallery", 6}, {"anchor_hall", 1}, {"anchor_hub", 5}, {"block", 3},  {"candidates", 21}, {"chain", 11},
                                               {"corner", 30},        {"den_depth", 27},  {"join_cover4", 5}, {"points", 21}, {"walk", 7}};
    CHECK(kinds == counts);
    const auto got = vectors4();
    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] == want[i]);
    // the cover lines all say the union of the gallery covers is the join cover
    for (const std::string& l : hgolden_after("vector4 join_cover4 ")) CHECK(l.compare(l.size() - 20, 20, "union_of_galleries 1") == 0);
}

// --- 8.2: the rounds of a level, on hand-made heads -----------------------------------------------------------------------------------

TEST_CASE("P6-09d 8.2 (r4): the rounds of a level: nearest first, the tie-break keys, a join cut at the first connected room, a head that waits, a forced join") {
    std::map<std::string, std::vector<ChainJoin>> J;
    for (const auto& [name, heads] : chain_scenes()) J[name] = chain_level(chain_hub(), heads);
    const auto order = [&J](const char* name) {
        std::vector<I64> o;
        for (const ChainJoin& j : J.at(name)) o.push_back(j.h);
        return o;
    };
    const Tok HUB = {0, 0, 0};
    // nearest first (D 12 before 16), then o(h) on a tie in D: head 0 before head 1, both at 16 m of the hub
    CHECK(order("tie_order") == std::vector<I64>{2, 0, 1});
    for (const ChainJoin& j : J.at("tie_order")) CHECK(j.a == HUB);
    // the candidates of a round in key order (D, o, e, p, c): each key in turn
    {
        const auto heads = chain_scenes().at(0).second;
        const auto c1 = chain_candidates(chain_hub(), heads, {HUB}, {0, 1, 2});
        REQUIRE(c1.size() == 4U);   // two halls with one end, a gallery with two; one parent; no corner
        CHECK(c1[0] == ChainCand{12, 2, 0, 0, 0});
        CHECK(c1[1] == ChainCand{16, 0, 0, 0, 0});
        CHECK(c1[2] == ChainCand{16, 1, 0, 0, 0});   // o(h) breaks the tie in D
        CHECK(c1[3] == ChainCand{32, 2, 1, 0, 0});   // the gallery's far end
        const auto c2 = chain_candidates(chain_hub(), heads, {HUB, Tok{1, 0, 0}}, {1, 2});
        CHECK(std::is_sorted(c2.begin(), c2.end()));
        bool both = false;   // a route with a corner is two candidates, c 0 before c 1, equal in every earlier key
        for (std::size_t i = 1; i < c2.size(); ++i) {
            both = both || (c2[i][4] == 1 && c2[i - 1][4] == 0 && c2[i][0] == c2[i - 1][0] && c2[i][1] == c2[i - 1][1] && c2[i][2] == c2[i - 1][2] && c2[i][3] == c2[i - 1][3]);
        }
        CHECK(both);
    }
    // three galleries side by side: the middle one (head 2) is nearest and joins the hub; the others chain to it
    CHECK(order("three_side_by_side") == std::vector<I64>{2, 0, 1});
    CHECK(J.at("three_side_by_side").at(0).a == HUB);
    CHECK(J.at("three_side_by_side").at(1).a == Tok{1, 2, 0});
    CHECK(J.at("three_side_by_side").at(2).a == Tok{1, 2, 0});
    // a join that ends at a dwelling row of a joined gallery: a is the row, the passage is cut short, two points
    {
        const ChainJoin& j = J.at("ends_at_row").at(1);
        CHECK(j.a == Tok{2, 0, 0});
        CHECK(j.i < j.D);
        CHECK(j.pts.size() == 2U);
        CHECK(j.pts.back() == Pt{24, -40});
    }
    // a doorway: the gallery's first point lies on the joined hall's edge, i = 0, two equal points
    {
        const ChainJoin& j = J.at("doorway").at(1);
        CHECK(j.i == 0);
        CHECK(j.pts == std::vector<Pt>{{28, 4}, {28, 4}});
        CHECK(j.a == Tok{1, 0, 0});
    }
    // both corners tried: K0 is blocked by an unjoined group, K1 is clear
    CHECK(J.at("both_corners").at(0).c == 1);
    CHECK(J.at("both_corners").at(0).a == HUB);
    CHECK_FALSE(J.at("both_corners").at(0).forced);
    // a head that waits: head 0 is nearer but blocked in round 1 by head 1, which joins first; then head 0 joins it
    CHECK(order("waits") == std::vector<I64>{1, 0});
    CHECK(J.at("waits").at(1).a == Tok{1, 1, 0});
    CHECK(J.at("waits").at(1).p == 0);        // the hub was the parent tried; the passage met the joined hall first
    CHECK_FALSE(J.at("waits").at(1).forced);
    // a forced join: each group lies across the other's every route; the first candidate in key order is forced and
    // passes the other group's row, which then joins it by an ordinary join
    CHECK(J.at("forced").at(0).forced);
    CHECK(J.at("forced").at(0).h == 0);
    CHECK(J.at("forced").at(0).passed == 1);
    CHECK(J.at("forced").at(0).a == HUB);
    CHECK_FALSE(J.at("forced").at(1).forced);
    CHECK(J.at("forced").at(1).a == Tok{1, 0, 0});
    // a hall whose centroid lies outside its cover: no room is met on the way, the passage runs to n and a = p
    {
        const ChainJoin& j = J.at("centroid_outside").at(1);
        CHECK(j.i == j.D);
        CHECK(j.D == 5);
        CHECK(j.a == Tok{1, 0, 0});
    }
    // a head whose two ends give different parents: the far end is nearer a joined hall than the first end is to the hub
    {
        const ChainJoin& j = J.at("far_end").at(1);
        CHECK(j.e == 1);
        CHECK(j.a == Tok{1, 0, 0});
        CHECK(j.pts.size() == 3U);
    }
    // only a forced join passes a room (invariant 18), and every join's points are axis-parallel (17)
    for (const auto& [name, joins] : J) {
        CAPTURE(name);
        for (const ChainJoin& j : joins) {
            CHECK(chain_straight(j.pts));
            if (!j.forced) CHECK(j.passed == 0);
            CHECK(j.i <= j.D);
        }
    }
    CHECK(J.at("no_heads").empty());
}

// --- 19.2: the r4 hand grids -------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 19.2 (r4): every r4 grid has a twin with the r4 rules off (hash lines only); the fourteen r3 grids that move keep their r3 rows as twins") {
    std::map<std::string, const Grid*> by;
    const auto gs = holds_grids();
    for (const Grid& g : gs) by[g.name] = &g;
    for (const std::string& name : r4_names()) {
        CAPTURE(name);
        REQUIRE(by.count(name) == 1U);
        REQUIRE(by.count(name + "_r3") == 1U);
        const Grid& t = *by.at(name + "_r3");
        std::set<std::string> off;
        for (const auto& w : t.lines) {
            if (w.size() == 3U && w[0] == "tuning") off.insert(w[1] + "=" + w[2]);
        }
        for (const char* sw : {"hold_join_chain=0", "hold_den_deep_min=1", "hold_row_deep_max=6"}) CHECK_MESSAGE(off.count(sw) == 1U, sw);
        CHECK(t.lines.size() == by.at(name)->lines.size() + 3U);
        CHECK(hgolden_with("grid " + name + "_r3 row ").empty());                  // hash lines only
        CHECK_FALSE(hgolden_with("grid " + name + " row structure_room ").empty());
        // the hold and its member sites do not depend on the r4 rules; r3's joins all leave the hub
        for (const char* tname : {"structure ", "structure_site "}) {
            CHECK(hgolden_after("grid " + name + "_r3 table " + tname) == hgolden_after("grid " + name + " table " + tname));
        }
        const auto a = p608d_f::ints_of(report(name).at(6).substr(13)), b = p608d_f::ints_of(report(name + "_r3").at(6).substr(13));
        REQUIRE(a.size() == 3U);
        REQUIRE(b.size() == 3U);
        CHECK(b[2] == 0);
        CHECK(a[0] == b[0]);                                                        // the same heads are joined
        CHECK(a[1] == b[1]);
        CHECK(hgolden_with("grid " + name + "_r3 join ").empty());
    }
    // the r3 twins of the r3 grids that move under the r4 tuning: rows kept, the grid's lines and the three values of r3
    I64 moved = 0;
    for (const Grid& g : gs) {
        if (g.name.rfind("r3_", 0) != 0 || g.name.compare(g.name.size() - 3, 3, "_r3") != 0) continue;
        ++moved;
        CAPTURE(g.name);
        const std::string base = g.name.substr(0, g.name.size() - 3);
        REQUIRE(by.count(base) == 1U);
        CHECK(g.lines.size() == by.at(base)->lines.size() + 3U);
        CHECK_FALSE(hgolden_with("grid " + g.name + " row structure_room ").empty());
        bool differs = false;   // it is a twin because the grid moved: some table line differs
        for (const char* tname : {"structure_room ", "structure_link ", "structure_level ", "structure_item "}) {
            differs = differs || hgolden_after("grid " + g.name + " table " + tname) != hgolden_after("grid " + base + " table " + tname);
        }
        CHECK(differs);
        CHECK(p608d_f::ints_of(report(g.name).at(6).substr(13)).at(2) == 0);
    }
    CHECK(moved == 14);
}

TEST_CASE("P6-09d 8.2, 19.2 (r4): every join of the r4 grids: the golden's join lines against its rows (a, the points, the order of the rooms)") {
    for (const std::string& name : r4_names()) {
        CAPTURE(name);
        const auto js = join_lines(name);
        const auto rm = rooms(name);
        const auto lk = links(name);
        const auto pts = link_points(name);
        std::map<I64, const IRow*> by;
        for (const IRow& r : rm) by[r.at(RM_SEQ)] = &r;
        I64 not_hub = 0, last_b = 0;
        for (const JoinLine& j : js) {
            CAPTURE(j.b);
            const IRow* x = tree_link(lk, j.b);
            REQUIRE(x != nullptr);
            CHECK(x->at(LK_KIND) == 3);
            CHECK(x->at(LK_A) == j.a);
            CHECK(pts.at(x->at(LK_SEQ)) == j.pts);
            CHECK(chain_straight(j.pts));
            CHECK(j.a < j.b);                              // a join's a is placed before its b
            CHECK(j.b > last_b);                           // the sunk groups are in join order (8.2, the room order)
            last_b = j.b;
            CHECK(by.at(j.a)->at(RM_LEVEL) == j.level);
            CHECK(by.at(j.b)->at(RM_LEVEL) == j.level);
            CHECK(j.i <= j.D);
            if (j.forced == 0) CHECK(j.passed == 0);       // invariant 18
            const bool hub = by.at(j.a)->at(RM_ROLE) == 5 && by.at(j.a)->at(RM_PART) == 0;
            not_hub += hub ? 0 : 1;
            // the walk of the stored points is the first i steps of the route: its length is i
            CHECK(static_cast<I64>(polyline_walk(j.pts).size()) == j.i + 1);
        }
        const auto counts = p608d_f::ints_of(report(name).at(6).substr(13));
        REQUIRE(counts.size() == 3U);
        CHECK(counts[2] == not_hub);                       // 15 (r4): joined heads whose join's a is not a hub
        CHECK(counts[0] == static_cast<I64>(js.size()));   // each head once, however many tunnels (T-15)
        CHECK(counts[0] == grid_meta(name, "hold_joined"));
    }
}

TEST_CASE("P6-09d 8.2, 19.2 (r4): the join grids, each for what it shows") {
    using V = std::vector<I64>;
    using Pts = std::vector<Pt>;
    // three sunk galleries side by side: the middle one (part 12) joins the hub, the others chain to it; the room order
    // follows the join order, not the gallery seq; each gallery's row follows its gallery
    {
        const auto js = join_lines("r4_three_galleries");
        const auto rm = rooms("r4_three_galleries");
        REQUIRE(js.size() == 3U);
        CHECK(V{part_room(rm, 12).at(RM_SEQ), part_room(rm, 10).at(RM_SEQ), part_room(rm, 13).at(RM_SEQ), part_room(rm, 11).at(RM_SEQ), part_room(rm, 14).at(RM_SEQ)} ==
              V{7, 8, 9, 10, 11});
        CHECK(seqs(js, false) == V{7, 8, 10});
        CHECK(seqs(js, true) == V{2, 7, 7});
        CHECK(js[0].pts == Pts{{8, 0}, {20, 0}});
        CHECK(js[1].pts == Pts{{20, -1}, {20, -20}});   // cut where the block first touches the middle gallery's band
        CHECK(js[2].pts == Pts{{20, 1}, {20, 20}});
        CHECK(report("r4_three_galleries").at(6) == "hold_joins = 3/0/2");
        CHECK(report("r4_three_galleries_r3").at(6) == "hold_joins = 3/0/0");
        // a row hangs from its gallery by its plan tunnel (kind 7), as before
        const auto lk = links("r4_three_galleries");
        CHECK(tree_link(lk, 9)->at(LK_KIND) == 7);
        CHECK(tree_link(lk, 9)->at(LK_A) == 8);
        CHECK(tree_link(lk, 11)->at(LK_A) == 10);
    }
    // a head whose two ends give different parents: the gallery joins the hall by its far end, around a corner
    {
        const auto js = join_lines("r4_far_end_hall");
        REQUIRE(js.size() == 2U);
        CHECK(js[1].e == 1);
        CHECK(js[1].a == 7);
        CHECK(rooms("r4_far_end_hall").at(6).at(RM_ROLE) != 16);   // room 7 is the hall
        CHECK(js[1].pts == Pts{{24, -4}, {24, -20}, {22, -20}});
    }
    // a join that ends at a dwelling row of a joined gallery: a is a role-6 plan room, three points cut to two
    {
        const auto js = join_lines("r4_join_ends_at_row");
        const auto rm = rooms("r4_join_ends_at_row");
        REQUIRE(js.size() == 2U);
        CHECK(js[1].a == 8);
        CHECK(V{rm.at(7).at(RM_SEQ), rm.at(7).at(RM_ROLE)} == V{8, 6});
        CHECK(rm.at(7).at(RM_PART) > 0);
        CHECK(js[1].pts == Pts{{24, -28}, {24, -40}});
        CHECK(js[1].i < js[1].D);
        CHECK(js[0].pts.size() == 3U);   // the gallery itself reaches the hub around a corner
    }
    // a doorway: i = 0, two equal points
    {
        const auto js = join_lines("r4_doorway");
        REQUIRE(js.size() == 2U);
        CHECK(js[1].i == 0);
        CHECK(js[1].pts == Pts{{28, 4}, {28, 4}});
        CHECK(js[1].a == 7);
    }
    // both corners tried
    {
        const auto js = join_lines("r4_both_corners");
        REQUIRE(js.size() == 2U);
        CHECK(V{js[0].c, js[0].a, js[0].forced} == V{1, 2, 0});
        CHECK(js[0].pts == Pts{{8, -8}, {8, -30}, {40, -30}});
    }
    // a head that waits: the long hall joins in round 1, the nearer hall in round 2, to that hall
    {
        const auto js = join_lines("r4_waits");
        const auto rm = rooms("r4_waits");
        REQUIRE(js.size() == 2U);
        CHECK(part_room(rm, 12).at(RM_SEQ) < part_room(rm, 10).at(RM_SEQ));
        CHECK(V{js[1].b, js[1].a, js[1].p, js[1].forced} == V{part_room(rm, 10).at(RM_SEQ), part_room(rm, 12).at(RM_SEQ), 0, 0});
        CHECK(js[1].D < js[0].D);   // nearer, and still later
    }
    // a forced join passes the other group's row; that group then joins it
    {
        const auto js = join_lines("r4_forced");
        REQUIRE(js.size() == 2U);
        CHECK(V{js[0].forced, js[0].passed, js[0].a} == V{1, 1, 2});
        CHECK(V{js[1].forced, js[1].passed, js[1].a} == V{0, 0, js[0].b});
        CHECK(js[0].pts == Pts{{8, 0}, {30, 0}});
    }
    // a sunk hall with two hall tunnels chained to a gallery: two links, one geometry, the first the tree link
    {
        const auto lk = links("r4_hall_two_tunnels_chained");
        const auto pts = link_points("r4_hall_two_tunnels_chained");
        std::vector<const IRow*> two;
        for (const IRow& l : lk) {
            if (l.at(LK_KIND) == 3 && l.at(LK_B) == 8) two.push_back(&l);
        }
        REQUIRE(two.size() == 2U);
        CHECK(V{two[0]->at(LK_A), two[1]->at(LK_A), two[0]->at(LK_PART), two[1]->at(LK_PART)} == V{7, 7, 12, 13});
        CHECK(pts.at(two[0]->at(LK_SEQ)) == pts.at(two[1]->at(LK_SEQ)));
        CHECK(pts.at(two[0]->at(LK_SEQ)).size() == 3U);
        CHECK(tree_link(lk, 8) == two[0]);
        CHECK(rooms("r4_hall_two_tunnels_chained").at(6).at(RM_ROLE) == 16);   // room 7, the a, is the gallery
        CHECK(grid_meta("r4_hall_two_tunnels_chained", "hold_joined") == 2);   // two heads, three join links
        CHECK(report("r4_hall_two_tunnels_chained").at(6) == "hold_joins = 2/0/1");
    }
    // a hall whose centroid lies outside its cover: the passage runs to the centroid, a = the hall (the "no such i" case)
    {
        const auto js = join_lines("r4_hall_centroid_outside");
        REQUIRE(js.size() == 2U);
        CHECK(V{js[1].i, js[1].D, js[1].a} == V{5, 5, js[0].b});
        CHECK(js[1].pts == Pts{{42, 0}, {47, 0}});
    }
    // the great hall on a tie in area and the first seat hall keep r3's order (by part), whatever the join order
    {
        const auto rm = rooms("r4_great_tie");
        const auto js = join_lines("r4_great_tie");
        CHECK(V{part_room(rm, 10).at(RM_ROLE), part_room(rm, 11).at(RM_ROLE)} == V{3, 5});   // part 10 is the great hall
        CHECK(part_room(rm, 11).at(RM_SEQ) < part_room(rm, 10).at(RM_SEQ));                   // though it is joined, and stored, later
        CHECK(part_room(rm, 13).at(RM_SEQ) < part_room(rm, 12).at(RM_SEQ));                   // the seat halls too
        const auto items = grid_rows("r4_great_tie", "structure_item");
        REQUIRE(items.size() == 1U);
        CHECK(V{items[0].at(2), items[0].at(3), items[0].at(4)} == V{part_room(rm, 12).at(RM_SEQ), 4, 9});   // the kept book: the first seat hall by r3's order
        REQUIRE(js.size() == 4U);
        CHECK(report("r4_great_tie").at(6) == "hold_joins = 4/0/2");
    }
    // a fallen hold: a join that hangs from a standing row between two collapsed rows carries the way (9.1)
    {
        const auto rm = rooms("r4_fallen_row_carries");
        const auto js = join_lines("r4_fallen_row_carries");
        REQUIRE(js.size() == 2U);
        CHECK(V{part_room(rm, 11).at(RM_STATE), part_room(rm, 12).at(RM_STATE), part_room(rm, 13).at(RM_STATE)} == V{2, 0, 2});
        CHECK(js[1].a == part_room(rm, 12).at(RM_SEQ));
        CHECK(js[1].b == part_room(rm, 14).at(RM_SEQ));
        CHECK(part_room(rm, 14).at(RM_STATE) != 2);
        CHECK(part_room(rm, 10).at(RM_STATE) != 2);   // the gallery behind which they hang stands too (invariant 14)
    }
}

TEST_CASE("P6-09d 19.2 (r4): the r3 grids under the r4 tuning: two sunk groups in line with the hub are a chain, no longer a crossing") {
    // r3: both halls hang from the hub and the far one's join crosses the near hall (the twin keeps those rows)
    const auto old = grid_rows("r3_join_crosses_plan_room_r3", "structure_link");
    const auto now = links("r3_join_crosses_plan_room");
    std::vector<I64> a_old, a_now;
    for (const IRow& l : old) {
        if (l.at(LK_KIND) == 3) a_old.push_back(l.at(LK_A));
    }
    for (const IRow& l : now) {
        if (l.at(LK_KIND) == 3) a_now.push_back(l.at(LK_A));
    }
    CHECK(a_old == std::vector<I64>{2, 2});
    CHECK(a_now == std::vector<I64>{2, 5});   // the far hall hangs from the near hall
    CHECK(report("r3_join_crosses_plan_room").at(6) == "hold_joins = 2/0/1");
    CHECK(report("r3_join_crosses_plan_room_r3").at(6) == "hold_joins = 2/0/0");
    const auto pts = link_points("r3_join_crosses_plan_room");
    for (const IRow& l : now) {
        if (l.at(LK_KIND) == 3) CHECK(chain_straight(pts.at(l.at(LK_SEQ))));
    }
    // every r3 grid's report line has three counts, and with joins from the hub alone the third is 0
    for (const Grid& g : holds_grids()) {
        const auto r = report(g.name);
        REQUIRE(r.size() == 9U);
        CAPTURE(g.name);
        const auto counts = p608d_f::ints_of(r.at(6).substr(13));
        REQUIRE(counts.size() == 3U);
        CHECK(counts[2] <= counts[0]);
        if (g.name.compare(g.name.size() - 3, 3, "_r2") == 0 || g.name.compare(g.name.size() - 3, 3, "_r3") == 0) CHECK(counts[2] == 0);
    }
}

TEST_CASE("P6-09d 7.4, 19.2 (r4): the den grids: no den under two steps on a side; a den that is placed in the second round; a den that is dropped") {
    // the dens of a grid: the added quarter rooms (role 6, no part) of the levels below -1 (the warren is a rough hold)
    const auto dens = [](const std::string& grid) {
        std::vector<I64> sides;
        for (const IRow& r : rooms(grid)) {
            if (r.at(RM_ROLE) != 6 || r.at(RM_PART) != 0 || r.at(RM_LEVEL) >= -1) continue;
            sides.push_back(std::min((r.at(RM_U1) - r.at(RM_U0)) / STEP_M, (r.at(RM_V1) - r.at(RM_V0)) / STEP_M));
        }
        return sides;
    };
    for (const char* name : {"r4_den_two_steps", "r4_den_second_round", "r4_den_dropped"}) {
        CAPTURE(name);
        const auto sides = dens(name);
        REQUIRE(!sides.empty());
        CHECK(*std::min_element(sides.begin(), sides.end()) >= 2);   // invariant 19 at the shipped bound
        CHECK(grid_meta(name, "hold_joined") == 0);                  // no sunk head: only the den rule differs from the twin
    }
    // with the same draws: the bound raises a den and nothing else changes; or a den no longer fits and is dropped
    CHECK(report("r4_den_two_steps").at(0) == report("r4_den_two_steps_r3").at(0));
    CHECK(grid_meta("r4_den_two_steps", "rooms_dropped") == grid_meta("r4_den_two_steps_r3", "rooms_dropped"));
    CHECK(hgolden_after("grid r4_den_two_steps table structure_room ") != hgolden_after("grid r4_den_two_steps_r3 table structure_room "));
    CHECK(report("r4_den_second_round").at(0) == report("r4_den_second_round_r3").at(0));   // the same count of rooms, laid elsewhere
    CHECK(grid_meta("r4_den_second_round", "rooms_dropped") == 0);
    CHECK(hgolden_after("grid r4_den_second_round table structure_room ") != hgolden_after("grid r4_den_second_round_r3 table structure_room "));
    CHECK(grid_meta("r4_den_dropped", "rooms_dropped") == 1);
    CHECK(grid_meta("r4_den_dropped_r3", "rooms_dropped") == 0);
    CHECK(report("r4_den_dropped").at(0) == "hold_rooms = 6/3/2/13/13");
    CHECK(report("r4_den_dropped_r3").at(0) == "hold_rooms = 6/3/2/13/14");
}

TEST_CASE("P6-09d 13, 18.2 (r4): the golden's world lines: the reader case d_st7_join_diagonal, and the joins4 line of every case") {
    const auto sql = hgolden_after("reader_sql d_st7_join_diagonal ");
    REQUIRE(sql.size() == 1U);
    CHECK(sql[0].find("UPDATE structure_link SET points = X'") != std::string::npos);
    CHECK(hgolden_after("reader d_st7_join_diagonal ") .size() == 1U);
    CHECK(hgolden_after("reader d_st7_join_diagonal ").at(0).find("is malformed") != std::string::npos);
    // the planted blob decodes to three points with a diagonal leg
    {
        const std::string hex = sql[0].substr(sql[0].find("X'") + 2, sql[0].find('\'', sql[0].find("X'") + 2) - sql[0].find("X'") - 2);
        std::string bytes;
        for (std::size_t i = 0; i + 1 < hex.size(); i += 2) bytes.push_back(static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
        const auto dec = decode_points(bytes);
        REQUIRE(dec.has_value());
        CHECK(dec->size() == 3U);
        CHECK_FALSE(chain_straight(*dec));
    }
    I64 chained = 0;
    for (const Case& c : all_world_cases()) {
        CAPTURE(c.name);
        const auto j = golden_joins4(c.name);
        const Map t = case_tuning(c);
        if (!chain_on(t) || t.at("hold_rich") != 1) {
            CHECK(j.at("joins") == 0);     // r3's and r2's joins are the r3 scan's
            CHECK(j.at("forced") == 0);
        } else {
            ++chained;
            CHECK(j.at("joins") > 0);
            CHECK(j.at("from_hub") <= j.at("joins"));
            CHECK(j.at("passing") <= j.at("forced"));   // invariant 18: only a forced join passes a room
            CHECK(j.at("dens_under_two") == 0);          // RH13's hard floor
            WARN_MESSAGE(j.at("passing") == 0, c.name << ": " << j.at("passing") << " joins pass a room (RH15 r4)");
        }
        CHECK(j.at("dens_two_steps_or_less") <= j.at("dens"));
    }
    CHECK(chained == 8);   // the shipped cases: seeds 0 to 4 at 512 and 0 to 2 at 1024
    // the same worlds at r3's values show what the bound removes: dens one step deep
    I64 strips = 0;
    for (const Case& c : cases_r3_512()) strips += golden_joins4(c.name).at("dens_under_two");
    CHECK(strips > 0);
}

}  // TEST_SUITE
