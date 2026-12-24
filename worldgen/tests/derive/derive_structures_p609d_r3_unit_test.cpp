// P6-09d richer holds, revision r3 (docs/specs/p6-09d-richer-holds.md r3), 19.1 `worldgen-tests-structures-p609d-unit`:
// the small rules of 7.4 and 8.1 by hand and against the golden's `vector3` lines (the reach box and the reach, the
// length of a leg, the hub shift, den sizes, the forms, the turn, the row references, quarter sizes, the join point and
// its cover), the keyed draws of the new keys (11: streams 181 and 182, no new stream), and the r3 hand grids of
// worldgen/tests/data/holds/grids.txt, whose rows in the golden worldgen/tests/golden/p6-09d-holds.txt come from the
// reference alone: the four forms (H7), joins, cellar levels and the sink bound (H8), wear (H9), items and the
// strongroom (H10). Each r3 grid has a twin r3_<name>_r2 with the r3 rules off (hash lines only).
//
// Runs now: all of it; derive on each grid against the golden's rows is the last case of
// derive_structures_p609d_unit_test.cpp. Written without a compiler at hand (tests notes, section "P6-09d r3").

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09d_api.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"

namespace {

using namespace p609dapi;
using T4 = std::array<I64, 4>;

// Column indices of the golden's grid rows (the integer columns of each table, in column order).
constexpr std::size_t RM_SEQ = 1, RM_LEVEL = 2, RM_ROLE = 3, RM_STATE = 4, RM_U0 = 5, RM_V0 = 6, RM_U1 = 7, RM_V1 = 8, RM_PART = 10, RM_LOTS = 11;
constexpr std::size_t LK_SEQ = 1, LK_KIND = 2, LK_STATE = 3, LK_A = 6, LK_B = 7, LK_PART = 11;

// (r4) Fourteen r3 grids move under the r4 tuning (19.2). The golden keeps their r3 rows under the name r3_<name>_r3 (the
// same lines with hold_join_chain 0, hold_den_deep_min 1 and hold_row_deep_max 6), and this file, which states the r3
// rules, reads those: g3 maps a grid's name to its r3 twin when the golden has one.
std::string g3(const std::string& grid) {
    if (grid.rfind("r3_", 0) != 0) return grid;
    return hgolden_with("grid " + grid + "_r3 table structure ").empty() ? grid : grid + "_r3";
}
I64 gmeta(const std::string& grid, const std::string& counter) { return grid_meta(g3(grid), counter); }
std::vector<IRow> rooms(const std::string& grid) { return grid_rows(g3(grid), "structure_room"); }   // every r3 grid has one structure, the hold
std::vector<IRow> links(const std::string& grid) { return grid_rows(g3(grid), "structure_link"); }
const IRow& room(const std::vector<IRow>& rm, I64 seq) {
    for (const IRow& r : rm) {
        if (r.at(RM_SEQ) == seq) return r;
    }
    FAIL("no room " << seq);
    return rm.at(0);
}
// The tree link of a room: the first link into it that is not the entrance and not a loop on itself.
const IRow* tree_link(const std::vector<IRow>& lk, I64 seq) {
    for (const IRow& l : lk) {
        if (l.at(LK_B) == seq && l.at(LK_KIND) != 1 && l.at(LK_A) != l.at(LK_B)) return &l;
    }
    return nullptr;
}
// (parent, leg) for every added leg (role 16, no part) of a level, in room order.
std::vector<Pt> leg_tree(const std::string& grid, I64 level) {
    const auto rm = rooms(grid);
    const auto lk = links(grid);
    std::vector<Pt> out;
    for (const IRow& r : rm) {
        if (r.at(RM_LEVEL) != level || r.at(RM_ROLE) != 16 || r.at(RM_PART) != 0) continue;
        const IRow* x = tree_link(lk, r.at(RM_SEQ));
        REQUIRE(x != nullptr);
        CHECK(x->at(LK_KIND) == 2);   // a doorway
        out.push_back({x->at(LK_A), r.at(RM_SEQ)});
    }
    return out;
}
bool long_on_u(const IRow& r) { return r.at(RM_U1) - r.at(RM_U0) >= r.at(RM_V1) - r.at(RM_V0); }
Pt middle(const IRow& r) { return {(r.at(RM_U0) + r.at(RM_U1)) / 2, (r.at(RM_V0) + r.at(RM_V1)) / 2}; }
I64 count_role(const std::vector<IRow>& rm, I64 level, I64 role) {
    I64 n = 0;
    for (const IRow& r : rm) n += r.at(RM_LEVEL) == level && r.at(RM_ROLE) == role && r.at(RM_PART) == 0 ? 1 : 0;
    return n;
}
// (seq, kind, a, b, part, state) of a link.
std::array<I64, 6> link_of(const std::vector<IRow>& lk, I64 seq) {
    for (const IRow& l : lk) {
        if (l.at(LK_SEQ) == seq) return {seq, l.at(LK_KIND), l.at(LK_A), l.at(LK_B), l.at(LK_PART), l.at(LK_STATE)};
    }
    FAIL("no link " << seq);
    return {};
}
std::vector<T4> items(const std::string& grid) {   // (seq, room, kind, ref)
    std::vector<T4> out;
    for (const IRow& i : grid_rows(g3(grid), "structure_item")) out.push_back({i.at(1), i.at(2), i.at(3), i.at(4)});
    return out;
}
std::vector<std::string> report(const std::string& grid) { return hgolden_after("grid " + g3(grid) + " report "); }
std::vector<I64> states(const std::vector<IRow>& rows, std::size_t column) {
    std::vector<I64> out;
    for (const IRow& r : rows) out.push_back(r.at(column));
    return out;
}

}  // namespace

TEST_SUITE("derive") {

// --- 7.4, 8.1: the small rules ---------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 7.4 (r3): the reach box, the reach and the length of a leg, by hand") {
    const Map t = shipped_tuning();
    // one room of level -1 with the stored rectangle (-11, -9)..(7, 4) and the entrance at (3, -5): the four corners are
    // carried into the local frame and halved, the least downwards and the greatest upwards (reading T-2)
    CHECK(reach_box({3, -5}, 3, {Rect{-11, -9, 7, 4}}) == Rect{-7, -2, 2, 5});
    CHECK(reach_box({3, -5}, 0, {Rect{-11, -9, 7, 4}}) == Rect{-2, -2, 5, 7});
    // the reach beyond a wall: 12 - 2 on side +f; never below 0
    CHECK(reach(Rect{-10, -6, 12, 9}, Rect{-2, -2, 2, 2}, 0) == 10);
    CHECK(reach(Rect{-10, -6, 12, 9}, Rect{-2, -2, 2, 2}, 2) == 8);
    CHECK(reach(Rect{-10, -6, 12, 9}, Rect{-2, -2, 2, 2}, 1) == 7);
    CHECK(reach(Rect{-10, -6, 12, 9}, Rect{-2, -2, 2, 2}, 3) == 4);
    CHECK(reach(Rect{-10, -6, 12, 9}, Rect{-14, -9, 15, 11}, 2) == 0);
    // len = min(hold_leg_max, max(base, floor(floor(e x hold_reach_permille / 1000) x pm / 1000)))
    CHECK(hold_len(t, 20, 700, 6) == 14);
    CHECK(hold_len(t, 0, 1000, 6) == 6);       // the base when the hall level does not reach
    CHECK(hold_len(t, 4097, 1000, 2) == 40);   // hold_leg_max
    Map half = t, more = t;
    half["hold_reach_permille"] = 500;
    more["hold_reach_permille"] = 1500;
    CHECK(hold_len(half, 1, 1000, 2) == 2);
    CHECK(hold_len(more, 20, 1000, 2) == 30);
    // a leg attached at the far end of its parent slides by its length less one in the positive directions
    CHECK(far_end_slide(7, 0) == 6);
    CHECK(far_end_slide(7, 1) == 6);
    CHECK(far_end_slide(7, 2) == 0);
    CHECK(far_end_slide(7, 3) == 0);
}

TEST_CASE("P6-09d 7.4 (r3): the hub shift, the sizes of a den, the forms and the turn, by hand") {
    // W_k = B + s x D_g over the eight directions, starting at +f and turning by 45 degrees
    CHECK(hub_dirs().size() == 8U);
    CHECK(hub_shift({3, -4}, 0, 5) == Pt{8, -4});
    CHECK(hub_shift({3, -4}, 3, 5) == Pt{-2, 1});
    CHECK(hub_shift({0, 0}, 7, 10) == Pt{10, -10});
    std::set<Pt> dirs(hub_dirs().begin(), hub_dirs().end());
    CHECK(dirs.size() == 8U);
    CHECK(dirs.count({0, 0}) == 0U);
    // a rough hold's den: hs - 1 + u3, at least 1, at most the cap; a hewn hub: hs, one more when it is the larger side
    CHECK(den_half(5, 1, 0) == 1);
    CHECK(den_half(5, 1, 1) == 1);
    CHECK(den_half(5, 1, 2) == 2);
    CHECK(den_half(5, 3, 0) == 2);
    CHECK(den_half(2, 4, 2) == 2);
    CHECK(hewn_half(3, 3, true) == 3);
    CHECK(hewn_half(5, 3, true) == 4);
    CHECK(hewn_half(5, 3, false) == 3);
    // forms: 1 cross and 2 spine for a hewn hold, 3 burrow and 4 run for a rough one; the next level takes the other
    CHECK(form_list(false) == Pt{1, 2});
    CHECK(form_list(true) == Pt{3, 4});
    CHECK(other_form(1) == 2);
    CHECK(other_form(2) == 1);
    CHECK(other_form(3) == 4);
    CHECK(other_form(4) == 3);
    // the turn goes to the side with the longer reach; a tie is drawn
    CHECK(turn_dir(3, 5, 2, 0) == 0);
    CHECK(turn_dir(3, 2, 5, 0) == 2);
    CHECK(turn_dir(1, 4, 4, 0) == 2);
    CHECK(turn_dir(1, 4, 4, 1) == 0);
    CHECK(turn_dir(0, 9, 1, 1) == 1);
}

TEST_CASE("P6-09d 7.4, 8.1 (r3): the row references, the size of a quarter room, the join point and its cover, by hand") {
    Map t = shipped_tuning();
    t["hold_row_deep_max"] = 6;   // r3's value (r4 ships 7): the hand facts below are r3's
    // no roomed lot row: the kit's sizes, capped by hold_row_long_max 16 and hold_row_deep_max 6
    CHECK(row_refs(t, {}, 9, 2) == Pt{9, 2});
    CHECK(row_refs(t, {}, 40, 30) == Pt{16, 6});
    // one row of 26 by 6 m: 13 by 3 steps; rows of 90 by 40 and 60 by 20: the lower medians 60 and 20, capped
    CHECK(row_refs(t, {Rect{0, 0, 26, 6}}, 9, 2) == Pt{13, 3});
    CHECK(row_refs(t, {Rect{0, 0, 6, 26}}, 9, 2) == Pt{13, 3});   // whichever way the row lies
    CHECK(row_refs(t, {Rect{0, 0, 90, 40}, Rect{0, 0, 60, 20}}, 9, 2) == Pt{16, 6});
    // a = max(2, ref_long x (500 + u0) / 1000), d = max(1, ref_deep x (600 + u1) / 1000)
    CHECK(quarter_size(16, 6, 0, 0) == Pt{8, 3});
    CHECK(quarter_size(16, 6, 700, 600) == Pt{19, 7});
    CHECK(quarter_size(2, 1, 0, 0) == Pt{2, 1});
    // N is the point of the head's stored rectangle nearest to the hub's middle Z
    CHECK(join_point({2, 23}, Rect{10, 20, 18, 26}) == Pt{10, 23});
    CHECK(join_point({25, 31}, Rect{10, 20, 18, 26}) == Pt{18, 26});
    CHECK(join_point({13, 24}, Rect{10, 20, 18, 26}) == Pt{13, 24});
    // the cover of a join is the cover of a gallery of width 2 from N to Z
    CHECK(JOIN_WIDTH == 2);
    CHECK(join_cover({4, 4}, {4, 4}) == gallery_cover({4, 4}, {4, 4}, 2));
    CHECK(join_cover({0, 0}, {6, 0}) == gallery_cover({0, 0}, {6, 0}, 2));
    CHECK(join_cover({0, 0}, {6, 0}).count({3, 0}) == 1U);
    CHECK(join_cover({0, 0}, {6, 0}).count({3, 5}) == 0U);
}

TEST_CASE("P6-09d 19.1 (r3): the port reproduces every `vector3` line of the golden but the keyed draws") {
    std::vector<std::string> want;
    std::map<std::string, I64> kinds;
    for (const std::string& l : hgolden_after("vector3 ")) {
        if (l.rfind("draw ", 0) == 0) continue;
        want.push_back(l);
        ++kinds[words(l).at(0)];
    }
    const std::map<std::string, I64> counts = {{"reach_box", 12}, {"reach", 5},     {"len", 54},       {"far_end", 8},      {"hub_shift", 32},
                                               {"den_half", 6},   {"other_form", 4}, {"form_list", 1}, {"turn", 16},        {"turn_arm1", 4},
                                               {"lower_median", 5}, {"row_refs", 36}, {"quarter_size", 15}, {"join_point", 11}, {"join_cover", 3}};
    CHECK(kinds == counts);
    const auto got = p609d_f::vectors3();
    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] == want[i]);
}

TEST_CASE("P6-09d 11 (r3): the new draws are P3-02's draw on free keys of streams 181 and 182 (no new stream)") {
    const std::map<std::string, std::string> names = {{"shape", "derive.structures.shape"}, {"grow", "derive.structures.grow"}};
    const auto lines = hgolden_after("vector3 draw ");
    REQUIRE(lines.size() == 252U);
    std::set<std::uint64_t> shape_keys, grow_keys;
    for (const std::string& l : lines) {
        const auto w = words(l);   // <stream> seed S w W kappa K b B k K : U pick<n> P [pick<m> Q ...]
        REQUIRE(w.size() >= 15U);
        REQUIRE(w.size() % 2 == 1U);
        CAPTURE(l);
        const std::uint64_t key = worldgen::stream_key(std::stoull(w[2]), names.at(w[0]));
        const std::uint64_t u = worldgen::history::draw(key, std::stoull(w[4]), std::stoull(w[6]), std::stoull(w[8]), std::stoull(w[10]));
        CHECK(u == std::stoull(w[12]));
        for (std::size_t at = 13; at + 1 < w.size(); at += 2) {
            REQUIRE(w[at].rfind("pick", 0) == 0);
            CHECK(worldgen::history::pick(u, std::stoull(w[at].substr(4))) == std::stoull(w[at + 1]));
        }
        const std::uint64_t b = std::stoull(w[8]) % 4096;
        (w[0] == "shape" ? shape_keys : grow_keys).insert(b);
    }
    // 11: the shape stream's keys of an added level (4089 the den's half sizes, 4090 the form, 4091 the hub shift, 4092
    // the side, as at r2) and of its arms and legs; the grow stream's of its rooms
    CHECK(shape_keys == std::set<std::uint64_t>{1, 7, 12, 16, 31, 60, 4089, 4090, 4091, 4092});
    CHECK(grow_keys == std::set<std::uint64_t>{16, 60});
    CHECK(STREAM_COUNT == 184);
}

// --- 19.1: the r3 hand grids -----------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 19.1 (r3): every r3 grid has a twin with the r3 rules off: the same structure, sites and items of P6-09, no r3 counter") {
    I64 seen = 0;
    for (const Grid& g : holds_grids()) {
        if (g.name.rfind("r3_", 0) != 0 || g.name.compare(g.name.size() - 3, 3, "_r2") == 0 || g.name.compare(g.name.size() - 3, 3, "_r3") == 0) continue;
        ++seen;
        const std::string twin = g.name + "_r2";
        CAPTURE(g.name);
        CHECK(hgolden_with("grid " + twin + " row ").empty());   // hash lines only
        // the twin's lines are the grid's, and the five lines that switch r3 off
        std::set<std::string> off;
        bool found = false;
        for (const Grid& t : holds_grids()) {
            if (t.name != twin) continue;
            found = true;
            for (const auto& w : t.lines) {
                if (w.size() == 3U && w[0] == "tuning") off.insert(w[1] + "=" + w[2]);
            }
            CHECK(t.lines.size() >= g.lines.size());
        }
        REQUIRE(found);
        for (const char* sw : {"hold_forms=0", "hold_cellars=0", "hold_sink_levels=0", "hold_items=0", "hold_wear=1"}) CHECK_MESSAGE(off.count(sw) == 1U, sw);
        for (const char* c : {"hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"}) CHECK_MESSAGE(gmeta(twin, c) == 0, c);
        // the hold itself and its member sites do not depend on the r3 rules
        for (const char* tname : {"structure ", "structure_site "}) {
            CHECK(hgolden_after("grid " + twin + " table " + tname) == hgolden_after("grid " + g.name + " table " + tname));
        }
        CHECK(report(twin).size() == 9U);
        CHECK(report(twin).at(5).rfind("hold_shape = ", 0) == 0);
        CHECK(p608d_f::ints_of(report(twin).at(5).substr(13)).at(1) == 0);   // r2: no turn
        CHECK(p608d_f::ints_of(report(twin).at(6).substr(13)).at(0) == 0);   // r2: no join
    }
    CHECK(seen == 29);
}

TEST_CASE("P6-09d H7, 7.4 (r3): a hewn hold's levels are a cross and a spine, never the form above; hubs lie 10 to 20 m apart") {
    // r3_form_cross: level -2 a cross (three arms off the hub), level -3 a spine (the third leg off the first)
    CHECK(leg_tree("r3_form_cross", -2) == std::vector<Pt>{{2, 11}, {2, 12}, {2, 13}});
    CHECK(leg_tree("r3_form_cross", -3) == std::vector<Pt>{{3, 21}, {3, 22}, {21, 23}});
    // r3_form_spine: the other seed order, a spine above a cross
    CHECK(leg_tree("r3_form_spine", -2) == std::vector<Pt>{{2, 11}, {2, 12}, {11, 13}});
    CHECK(leg_tree("r3_form_spine", -3) == std::vector<Pt>{{3, 21}, {3, 22}, {3, 23}});
    for (const char* g : {"r3_form_cross", "r3_form_spine"}) {
        CAPTURE(g);
        const auto rm = rooms(g);
        REQUIRE(rm.size() == 30U);
        // the hubs are rooms 2 and 3, squares (a hewn hub), and lie 10 to 20 m apart (5 to 10 steps of shift)
        const IRow& h2 = room(rm, 2);
        const IRow& h3 = room(rm, 3);
        CHECK(T4{h2.at(RM_LEVEL), h2.at(RM_ROLE), h3.at(RM_LEVEL), h3.at(RM_ROLE)} == T4{-2, 5, -3, 5});
        CHECK(h2.at(RM_U1) - h2.at(RM_U0) == h2.at(RM_V1) - h2.at(RM_V0));
        const I64 apart = std::max(iabs(middle(h2).first - middle(h3).first), iabs(middle(h2).second - middle(h3).second));
        CHECK(apart >= 10);
        CHECK(apart <= 20);
        // seven quarter rooms on each level (3,500 people), each with dwellings
        for (const I64 lv : {I64{-2}, I64{-3}}) {
            CHECK(count_role(rm, lv, 6) == 7);
            for (const IRow& r : rm) {
                if (r.at(RM_LEVEL) == lv && r.at(RM_ROLE) == 6 && r.at(RM_PART) == 0) CHECK(r.at(RM_LOTS) >= 1);
            }
        }
        CHECK(gmeta(g, "rooms_dropped") == 0);
        CHECK(report(g).at(0) == "hold_rooms = 7/3/2/6/14");
        CHECK(report(g).at(5) == "hold_shape = 2/1/0");   // two hubbed levels, one with a turn (the spine)
    }
    // the spine's third leg crosses its parent: the long axes differ
    const auto rm = rooms("r3_form_spine");
    CHECK(long_on_u(room(rm, 11)) != long_on_u(room(rm, 13)));
    CHECK(long_on_u(room(rm, 11)) == long_on_u(room(rm, 12)));   // the two legs of the spine run on one line
    // the twins: r2's level, all legs off the hub
    CHECK(report("r3_form_cross_r2").at(5) == "hold_shape = 2/0/0");
}

TEST_CASE("P6-09d H7, 7.4 (r3): a rough hold's levels are a burrow and a run: arms that turn, and more legs than a hewn hold's") {
    // r3_form_burrow: level -2 a burrow (three arms of two legs, the second across the first), level -3 a run
    CHECK(leg_tree("r3_form_burrow", -2) == std::vector<Pt>{{2, 10}, {10, 11}, {2, 12}, {12, 13}, {2, 14}, {14, 15}});
    CHECK(leg_tree("r3_form_burrow", -3) == std::vector<Pt>{{3, 23}, {23, 24}, {24, 25}, {3, 26}, {26, 27}, {27, 28}, {24, 29}});
    // r3_form_run: a run above a burrow
    CHECK(leg_tree("r3_form_run", -2) == std::vector<Pt>{{2, 10}, {10, 11}, {11, 12}, {2, 13}, {13, 14}, {14, 15}, {11, 16}});
    CHECK(leg_tree("r3_form_run", -3) == std::vector<Pt>{{3, 24}, {24, 25}, {3, 26}, {26, 27}, {3, 28}, {28, 29}});
    for (const char* g : {"r3_form_burrow", "r3_form_run", "r3_burrow_two_arms", "r3_warren_4959"}) {
        CAPTURE(g);
        const auto rm = rooms(g);
        // every leg off a leg turns: its long axis is the other one
        for (const I64 lv : {I64{-2}, I64{-3}}) {
            for (const Pt& e : leg_tree(g, lv)) {
                const IRow& parent = room(rm, e.first);
                if (parent.at(RM_ROLE) == 16) CHECK_MESSAGE(long_on_u(parent) != long_on_u(room(rm, e.second)), "leg " << e.second);
            }
        }
    }
    CHECK(report("r3_form_burrow").at(0) == "hold_rooms = 6/3/2/13/14");
    CHECK(report("r3_form_burrow").at(5) == "hold_shape = 2/2/0");   // both levels turn
    CHECK(report("r3_form_burrow_r2").at(0) == "hold_rooms = 6/3/2/6/14");
    // a hold of two arms (1,500 people): each arm of the burrow has three legs
    CHECK(leg_tree("r3_burrow_two_arms", -2) == std::vector<Pt>{{2, 9}, {9, 10}, {10, 11}, {2, 12}, {12, 13}, {13, 14}});
    CHECK(count_role(rooms("r3_burrow_two_arms"), -2, 6) == 5);
    // the warren of 4,959: two levels of different form, eight quarter rooms on each, at most twelve legs (invariant 5)
    const auto big = rooms("r3_warren_4959");
    CHECK(leg_tree("r3_warren_4959", -2).size() == 7U);
    CHECK(leg_tree("r3_warren_4959", -3).size() == 6U);
    CHECK(count_role(big, -2, 6) == 8);
    CHECK(count_role(big, -3, 6) == 8);
    const I64 apart = std::max(iabs(middle(room(big, 2)).first - middle(room(big, 3)).first), iabs(middle(room(big, 2)).second - middle(room(big, 3)).second));
    CHECK(apart >= 10);
    CHECK(apart <= 20);
    // the same warren under r2's rules had three legs on each level (hold_rooms' fourth count: 13 against 6)
    CHECK(report("r3_warren_4959").at(0) == "hold_rooms = 6/3/2/13/16");
    CHECK(report("r3_warren_4959_r2").at(0) == "hold_rooms = 6/3/2/6/16");
}

TEST_CASE("P6-09d 7.4 (r3): legs that are cut or dropped, the second round of quarter rooms, a hold with no lot row") {
    // r3_leg_quarter: the second leg has no room for its length and is laid at a quarter of it (2 steps: 4 m)
    {
        const auto rm = rooms("r3_leg_quarter");
        const IRow& leg = room(rm, 12);
        CHECK(leg.at(RM_ROLE) == 16);
        CHECK(std::max(leg.at(RM_U1) - leg.at(RM_U0), leg.at(RM_V1) - leg.at(RM_V0)) == 4);
        CHECK(gmeta("r3_leg_quarter", "rooms_dropped") == 0);
        CHECK(count_role(rm, -2, 6) == 5);
    }
    // r3_arm_drops: legs that find no place are dropped, each counted once with the legs that hung from it (T-5)
    CHECK(gmeta("r3_arm_drops", "rooms_dropped") == 5);
    CHECK(gmeta("r3_arm_drops_r2", "rooms_dropped") == 0);
    CHECK(report("r3_arm_drops").at(0) == "hold_rooms = 8/0/2/9/13");
    // r3_quarter_second_round: all five quarter rooms are laid, where r2 dropped one
    CHECK(count_role(rooms("r3_quarter_second_round"), -2, 6) == 5);
    CHECK(gmeta("r3_quarter_second_round", "rooms_dropped") == 0);
    CHECK(gmeta("r3_quarter_second_round_r2", "rooms_dropped") == 1);
    // r3_no_lot_row: no roomed lot row, so the quarter rooms take the kit's sizes; a hewn cross of two legs
    CHECK(leg_tree("r3_no_lot_row", -2) == std::vector<Pt>{{2, 5}, {2, 6}});
    CHECK(count_role(rooms("r3_no_lot_row"), -2, 6) == 5);
    CHECK(report("r3_no_lot_row").at(0) == "hold_rooms = 2/0/1/2/5");
}

TEST_CASE("P6-09d H8, 8.1 (r3): a sunk group hangs from its level's hub by a join; its own rooms keep their plan tunnels") {
    using L6 = std::array<I64, 6>;
    // four sunk halls around a hub: four joins (kind 3) from the hub, each naming its plan tunnel's part; none from room 1
    {
        const auto lk = links("r3_leg_quarter");
        for (I64 i = 0; i < 4; ++i) CHECK(link_of(lk, 7 + i) == L6{7 + i, 3, 2, 7 + i, 14 + i, 0});
        CHECK(gmeta("r3_leg_quarter", "hold_sunk") == 4);
        CHECK(gmeta("r3_leg_quarter", "hold_joined") == 4);
        CHECK(report("r3_leg_quarter").at(6) == "hold_joins = 4/0/0");
        CHECK(report("r3_leg_quarter_r2").at(6) == "hold_joins = 0/4/0");   // r2: each hangs from room 1 by a shaft
    }
    // a sunk gallery is joined by a link with no part; its two lot rows hang from it by their plan tunnels (kind 7)
    {
        const auto lk = links("r3_sunk_gallery_joined");
        CHECK(link_of(lk, 4) == L6{4, 3, 2, 4, 0, 0});
        CHECK(link_of(lk, 5) == L6{5, 7, 4, 5, 5, 0});
        CHECK(link_of(lk, 6) == L6{6, 7, 4, 6, 6, 0});
        CHECK(gmeta("r3_sunk_gallery_joined", "hold_joined") == 1);   // one group, one join
        const auto rm = rooms("r3_sunk_gallery_joined");
        CHECK(T4{room(rm, 4).at(RM_LEVEL), room(rm, 4).at(RM_ROLE), room(rm, 4).at(RM_PART), room(rm, 5).at(RM_LEVEL)} == T4{-2, 16, 4, -2});
    }
    // a sunk hall with two plan tunnels: a join for each, counted once (T-15); its third tunnel loops on the hall
    {
        const auto lk = links("r3_sunk_hall_two_tunnels");
        CHECK(link_of(lk, 4) == L6{4, 3, 2, 4, 6, 0});
        CHECK(link_of(lk, 6) == L6{6, 3, 2, 4, 8, 0});
        CHECK(link_of(lk, 7) == L6{7, 7, 4, 4, 9, 0});
        CHECK(gmeta("r3_sunk_hall_two_tunnels", "hold_sunk") == 1);
        CHECK(gmeta("r3_sunk_hall_two_tunnels", "hold_joined") == 1);
    }
    // two sunk halls in line with the hub: the far one's join crosses the near hall, which is allowed (8.1)
    {
        const auto lk = links("r3_join_crosses_plan_room");
        CHECK(link_of(lk, 5) == L6{5, 3, 2, 5, 8, 0});
        CHECK(link_of(lk, 6) == L6{6, 3, 2, 6, 9, 0});
        CHECK(gmeta("r3_join_crosses_plan_room", "hold_joined") == 2);
        const auto rm = rooms("r3_join_crosses_plan_room");
        // the hub at (0, 0), the halls at u 26..34 and 44..52 on the same v: the line to the far hall passes the near one
        CHECK(middle(room(rm, 2)) == Pt{0, 0});
        CHECK(room(rm, 5).at(RM_U1) < room(rm, 6).at(RM_U0));
        CHECK(room(rm, 5).at(RM_V0) == room(rm, 6).at(RM_V0));
    }
    // one way down: on every r3 grid, a level's first room is reached from the level above by exactly one link
    for (const Grid& g : holds_grids()) {
        if (g.name.rfind("r3_", 0) != 0 || g.name.compare(g.name.size() - 3, 3, "_r2") == 0 || gmeta(g.name, "hold_bare") != 0) continue;
        CAPTURE(g.name);
        std::map<I64, I64> down;   // to_level -> links that change level into a level of the hold's own (kind 4 or 5)
        for (const IRow& l : links(g.name)) {
            if (l.at(4) != l.at(5) && l.at(LK_KIND) != 1) ++down[l.at(5)];
        }
        for (const auto& [lv, n] : down) CHECK_MESSAGE(n == 1, "level " << lv << " has " << n << " ways down");
    }
}

TEST_CASE("P6-09d H8, 5, 7.5 (r3): cellar levels: a hub, two legs and chambers under a sunk group; the sink bound; a bare level") {
    using L6 = std::array<I64, 6>;
    // r3_cellar_400: 400 people, so no population level; the sunk hall's level gets a hub, two legs and three chambers
    {
        const auto rm = rooms("r3_cellar_400");
        REQUIRE(rm.size() == 10U);
        CHECK(T4{room(rm, 2).at(RM_LEVEL), room(rm, 2).at(RM_ROLE), room(rm, 2).at(RM_PART), room(rm, 4).at(RM_LEVEL)} == T4{-2, 5, 0, -2});
        CHECK(leg_tree("r3_cellar_400", -2) == std::vector<Pt>{{2, 6}, {2, 7}});
        CHECK(count_role(rm, -2, 2) == 3);   // hold_cellar_rooms
        CHECK(count_role(rm, -2, 6) == 0);   // no quarter room: nobody lives here
        for (const I64 q : {I64{8}, I64{9}, I64{10}}) {
            CHECK(room(rm, q).at(RM_ROLE) == 2);
            CHECK(room(rm, q).at(RM_LOTS) == 0);
        }
        CHECK(link_of(links("r3_cellar_400"), 4) == L6{4, 3, 2, 4, 6, 0});
        CHECK(gmeta("r3_cellar_400", "hold_cellar_levels") == 1);
        CHECK(gmeta("r3_cellar_400", "hold_joined") == 1);
        CHECK(report("r3_cellar_400").at(5) == "hold_shape = 1/0/1");
        CHECK(report("r3_cellar_400").at(6) == "hold_joins = 1/0/0");
        // r2: the level is the sunk hall alone (four rooms in the hold)
        CHECK(report("r3_cellar_400_r2").at(3) == "hold_rooms_p50 = 4/4/4");
        CHECK(report("r3_cellar_400_r2").at(6) == "hold_joins = 0/1/0");
    }
    // the sink bound: three stacked plots find levels -2, -3 and -4 with hold_sink_levels 5; with the bound absent the
    // third finds none (quarter_levels_max 3) and is unroomed
    {
        std::vector<I64> lv, lv_off;
        for (const IRow& r : grid_rows("r3_sink_level_4", "structure_level")) lv.push_back(r.at(1));
        for (const IRow& r : grid_rows("r3_sink_level_4_off", "structure_level")) lv_off.push_back(r.at(1));
        CHECK(lv == std::vector<I64>{-4, -3, -2, -1});
        CHECK(lv_off == std::vector<I64>{-3, -2, -1});
        CHECK(gmeta("r3_sink_level_4", "hold_unroomed") == 0);
        CHECK(gmeta("r3_sink_level_4", "hold_sunk") == 3);
        CHECK(gmeta("r3_sink_level_4", "hold_joined") == 3);
        CHECK(gmeta("r3_sink_level_4", "hold_cellar_levels") == 3);
        CHECK(gmeta("r3_sink_level_4_off", "hold_unroomed") == 1);
        CHECK(gmeta("r3_sink_level_4_off", "hold_cellar_levels") == 2);
        const auto rm = rooms("r3_sink_level_4");
        for (const I64 k : {I64{2}, I64{3}, I64{4}}) {
            CHECK(count_role(rm, -k, 2) == 3);
            CHECK(leg_tree("r3_sink_level_4", -k).size() == 2U);
        }
        const auto lk = links("r3_sink_level_4");
        CHECK(link_of(lk, 6) == L6{6, 3, 2, 6, 8, 0});
        CHECK(link_of(lk, 7) == L6{7, 3, 3, 7, 9, 0});
        CHECK(link_of(lk, 8) == L6{8, 3, 4, 8, 10, 0});
        // one way down: room 1 to hub 2 to hub 3 to hub 4, by shafts
        CHECK(link_of(lk, 2) == L6{2, 4, 1, 2, 0, 0});
        CHECK(link_of(lk, 3) == L6{3, 4, 2, 3, 0, 0});
        CHECK(link_of(lk, 4) == L6{4, 4, 3, 4, 0, 0});
    }
    // r3_cellar_bare: the sunk hall fills its level and hold_hub_search is 0, so no hub: a bare level, the hall hung
    // from room 1 by its shaft as at r2
    {
        CHECK(rooms("r3_cellar_bare").size() == 3U);
        CHECK(link_of(links("r3_cellar_bare"), 2) == L6{2, 4, 1, 2, 4, 0});
        CHECK(gmeta("r3_cellar_bare", "hold_bare") == 1);
        CHECK(gmeta("r3_cellar_bare", "hold_joined") == 0);
        CHECK(gmeta("r3_cellar_bare", "hold_cellar_levels") == 0);
        CHECK(report("r3_cellar_bare").at(6) == "hold_joins = 0/1/0");
        CHECK(hgolden_after("grid r3_cellar_bare table structure_room ") == hgolden_after("grid r3_cellar_bare_r2 table structure_room "));
    }
}

TEST_CASE("P6-09d H9, 9.1 (r3): wear at hold_wear 2: the floor, a collapsed gallery with what lies behind it, a caved-in tunnel") {
    // r3_fallen_floor (decay 2): chance breaks nothing, so the floor collapses the last lot row and blocks its tunnel,
    // and the great hall is damaged
    {
        const auto rm = rooms("r3_fallen_floor");
        CHECK(states(rm, RM_STATE) == std::vector<I64>{1, 0, 0, 0, 0, 0, 2});
        CHECK(room(rm, 1).at(RM_ROLE) == 3);
        CHECK(T4{room(rm, 7).at(RM_ROLE), room(rm, 7).at(RM_PART), room(rm, 7).at(RM_LOTS), 0} == T4{6, 8, 7, 0});
        CHECK(states(links("r3_fallen_floor"), LK_STATE) == std::vector<I64>{0, 0, 0, 0, 0, 0, 3});
        CHECK(gmeta("r3_fallen_floor", "hold_wear_floor") == 1);
        CHECK(report("r3_fallen_floor").at(4) == "hold_wear = 0/0/1/0");
        CHECK(report("r3_fallen_floor").at(7) == "hold_breaks = 1/1/1");
        // r2 (hold_wear 1): the same hold shows nothing broken
        CHECK(report("r3_fallen_floor_r2").at(7) == "hold_breaks = 1/0/0");
    }
    // r3_fallen_gallery (decay 4): a gallery collapses and so does the lot row behind it; every way into a collapsed
    // room is blocked; the seat hall is never collapsed
    {
        const auto rm = rooms("r3_fallen_gallery");
        CHECK(states(rm, RM_STATE) == std::vector<I64>{1, 0, 0, 2, 1, 2, 2});
        CHECK(T4{room(rm, 6).at(RM_ROLE), room(rm, 6).at(RM_PART), room(rm, 7).at(RM_ROLE), room(rm, 4).at(RM_ROLE)} == T4{16, 7, 6, 6});
        CHECK(states(links("r3_fallen_gallery"), LK_STATE) == std::vector<I64>{0, 0, 0, 3, 0, 3, 3});
        CHECK(gmeta("r3_fallen_gallery", "hold_wear_floor") == 0);   // chance did it
        CHECK(report("r3_fallen_gallery").at(4) == "hold_wear = 1/0/3/0");
    }
    // r3_fallen_tunnel (decay 4): a gallery's tunnel caves in though the gallery stands: a blocked way and no collapse
    {
        const auto rm = rooms("r3_fallen_tunnel");
        for (const IRow& r : rm) CHECK(r.at(RM_STATE) != 2);
        CHECK(states(links("r3_fallen_tunnel"), LK_STATE) == std::vector<I64>{0, 0, 0, 0, 0, 3, 0});
        CHECK(link_of(links("r3_fallen_tunnel"), 6) == std::array<I64, 6>{6, 7, 1, 6, 7, 3});
        CHECK(gmeta("r3_fallen_tunnel", "hold_wear_floor") == 0);
        CHECK(report("r3_fallen_tunnel").at(4) == "hold_wear = 4/0/0/1");
        CHECK(report("r3_fallen_tunnel").at(7) == "hold_breaks = 1/1/0");
    }
    // on all three: a collapsed plan room is a lot row or a gallery, and the link into it is collapsed
    for (const char* g : {"r3_fallen_floor", "r3_fallen_gallery", "r3_fallen_tunnel", "r3_strongroom"}) {
        CAPTURE(g);
        const auto rm = rooms(g);
        const auto lk = links(g);
        for (const IRow& r : rm) {
            if (r.at(RM_STATE) != 2) continue;
            if (r.at(RM_PART) > 0) CHECK((r.at(RM_ROLE) == 6 || r.at(RM_ROLE) == 16));
            for (const IRow& l : lk) {
                if (l.at(LK_A) == r.at(RM_SEQ) || l.at(LK_B) == r.at(RM_SEQ)) CHECK(l.at(LK_STATE) == 3);
            }
        }
    }
}

TEST_CASE("P6-09d 9.1, invariant 13 (r3): where nothing may collapse the floor leaves a damaged great hall; a hold that keeps an item everywhere") {
    // r3_fallen_gate_and_seat: room 1 and the seat hall only: nothing may collapse and no tunnel may cave in, so the
    // floor's one mark is the damaged great hall (room 1 is the great hall here)
    {
        const auto rm = rooms("r3_fallen_gate_and_seat");
        REQUIRE(rm.size() == 2U);
        CHECK(T4{room(rm, 1).at(RM_ROLE), room(rm, 1).at(RM_STATE), room(rm, 2).at(RM_ROLE), room(rm, 2).at(RM_STATE)} == T4{3, 1, 4, 0});
        CHECK(states(links("r3_fallen_gate_and_seat"), LK_STATE) == std::vector<I64>{0, 0});
        CHECK(gmeta("r3_fallen_gate_and_seat", "hold_wear_floor") == 1);
        CHECK(report("r3_fallen_gate_and_seat").at(7) == "hold_breaks = 1/0/1");
    }
    // r3_fallen_all_kept (decay 4): four sunk halls around a hub, an item in each: no room collapses and no join is
    // blocked, since an item never lies in or behind a collapsed room (P6-09 invariant 5)
    {
        const auto rm = rooms("r3_fallen_all_kept");
        REQUIRE(rm.size() == 6U);
        for (const IRow& r : rm) CHECK(r.at(RM_STATE) != 2);
        CHECK(states(links("r3_fallen_all_kept"), LK_STATE) == std::vector<I64>{0, 0, 0, 0, 0, 0});
        CHECK(items("r3_fallen_all_kept") == std::vector<T4>{{1, 3, 4, 1}, {2, 4, 5, 2}, {3, 5, 4, 3}, {4, 6, 5, 4}});
        CHECK(gmeta("r3_fallen_all_kept", "hold_joined") == 4);
        CHECK(gmeta("r3_fallen_all_kept", "hold_wear_floor") == 0);   // the golden's count: the floor did not act here
        CHECK(report("r3_fallen_all_kept").at(7) == "hold_breaks = 1/0/0");
        CHECK(report("r3_fallen_all_kept").at(8) == "hold_items = 1/4/0");
    }
}

TEST_CASE("P6-09d H10, 9.2 (r3): annals, books and rolls are items of the hold: in the seat, a library, a guild house; never on the surface") {
    // a capital with annals and a kept book: all three lie in the seat hall (room 3, role 4)
    CHECK(rooms("r3_capital_annals").at(2).at(RM_ROLE) == 4);
    CHECK(items("r3_capital_annals") == std::vector<T4>{{1, 3, 4, 9}, {2, 3, 5, 1}, {3, 3, 5, 4}});
    CHECK(report("r3_capital_annals").at(8) == "hold_items = 1/3/0");
    CHECK(items("r3_capital_annals_r2").empty());   // (the twin has no rows in the golden; its table line says 0)
    CHECK(words(hgolden_after("grid r3_capital_annals_r2 table structure_item ").at(0)).at(0) == "0");
    // the annals of a fallen capital stay in its ruin
    CHECK(items("r3_fallen_capital_ruin_annals") == std::vector<T4>{{1, 3, 5, 2}});
    for (const IRow& r : rooms("r3_fallen_capital_ruin_annals")) CHECK(r.at(RM_STATE) != 2);
    // a library's copy lies in the library hall (room 3), a guild's copy and roll in the guild house (room 4)
    CHECK(items("r3_library_and_guild") == std::vector<T4>{{1, 3, 4, 3}, {2, 4, 4, 5}, {3, 4, 5, 6}});
    CHECK(report("r3_library_and_guild").at(8) == "hold_items = 1/3/0");
    // a plot above ground is no room of the hold: its book is not an item
    CHECK(items("r3_surface_plot_no_item").empty());
    CHECK(rooms("r3_surface_plot_no_item").size() == 2U);
    CHECK(report("r3_surface_plot_no_item").at(8) == "hold_items = 0/0/0");
}

TEST_CASE("P6-09d H10, 9.2 (r3): the strongroom: one added room off the deepest hubbed level's leg, holding the member site's prizes") {
    // r3_strongroom: a fallen hold with two cellar levels and a member-site lair with two prizes
    {
        const auto rm = rooms("r3_strongroom");
        const auto lk = links("r3_strongroom");
        REQUIRE(rm.size() == 18U);
        const IRow& vault = room(rm, 18);
        CHECK(T4{vault.at(RM_LEVEL), vault.at(RM_ROLE), vault.at(RM_STATE), vault.at(RM_PART)} == T4{-3, 8, 0, 0});
        CHECK(T4{vault.at(RM_U1) - vault.at(RM_U0), vault.at(RM_V1) - vault.at(RM_V0), vault.at(RM_LOTS), 0} == T4{4, 4, 0, 0});   // two steps square
        I64 vaults = 0;
        for (const IRow& r : rm) vaults += r.at(RM_ROLE) == 8 ? 1 : 0;
        CHECK(vaults == 1);
        // it opens off a leg of the deepest level (room 14), and every link on the way from room 1 is open
        CHECK(link_of(lk, 18) == std::array<I64, 6>{18, 2, 14, 18, 0, 0});
        I64 at = 18, steps = 0;
        while (at != 1 && steps < 10) {
            const IRow* x = tree_link(lk, at);
            REQUIRE(x != nullptr);
            CHECK(x->at(LK_STATE) != 3);
            CHECK(room(rm, at).at(RM_STATE) != 2);
            at = x->at(LK_A);
            ++steps;
        }
        CHECK(at == 1);
        CHECK(steps == 4);   // 18 from 14 from 3 from 2 from 1
        // the site's marker stays in room 1 (P6-09 12); its two prizes lie in the strongroom
        CHECK(items("r3_strongroom") == std::vector<T4>{{1, 1, 1, 1}, {2, 18, 3, 61}, {3, 18, 3, 62}});
        CHECK(gmeta("r3_strongroom", "hold_strongrooms") == 1);
        CHECK(report("r3_strongroom").at(8) == "hold_items = 1/0/1");
        // r2: the prizes lie where P6-09 put them, and there is no strongroom
        CHECK(report("r3_strongroom_r2").at(8) == "hold_items = 1/0/0");
    }
    // no hub below level -1: no strongroom, the prizes lie in the seat hall as at P6-09
    {
        const auto rm = rooms("r3_strongroom_no_hub");
        for (const IRow& r : rm) CHECK(r.at(RM_ROLE) != 8);
        CHECK(items("r3_strongroom_no_hub") == std::vector<T4>{{1, 1, 1, 1}, {2, 3, 3, 61}, {3, 3, 3, 62}});
        CHECK(gmeta("r3_strongroom_no_hub", "hold_strongrooms") == 0);
        CHECK(hgolden_after("grid r3_strongroom_no_hub table structure_item ") == hgolden_after("grid r3_strongroom_no_hub_r2 table structure_item "));
    }
    // prizes bound for a sealed horror's chamber stay there (room 42, role 7): no strongroom though the hold has a hub
    {
        const auto rm = rooms("r3_strongroom_sealed_horror");
        REQUIRE(rm.size() == 42U);
        for (const IRow& r : rm) CHECK(r.at(RM_ROLE) != 8);
        CHECK(room(rm, 42).at(RM_ROLE) == 7);
        CHECK(room(rm, 2).at(RM_ROLE) == 5);
        CHECK(items("r3_strongroom_sealed_horror") == std::vector<T4>{{1, 41, 6, 830}, {2, 42, 1, 1}, {3, 42, 3, 61}, {4, 42, 3, 62}});
        CHECK(gmeta("r3_strongroom_sealed_horror", "hold_strongrooms") == 0);
    }
}

}  // TEST_SUITE
