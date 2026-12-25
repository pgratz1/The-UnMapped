// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1), 19 `worldgen-tests-structures-p609d-unit`: the covers of 2
// by hand and against the golden's `vector` lines (a rectangle, a plot polygon with centres on its edges, a gallery band
// with its strict edge and round ends), the small rules of 5 to 7 (hall classes, the great hall's order, levels and room
// counts by population, the hub's half side and search order, the dwellings of an added room), the keyed draws of an
// added level (11), and the hand grids of worldgen/tests/data/holds/grids.txt, whose rows in the golden
// worldgen/tests/golden/p6-09d-holds.txt come from the reference alone.
//
// Runs now: every vector through the port (p609d_f), the draws through the library's P3-02 draw, the grid file and the
// hand-checked facts of the golden's grid rows. Needs generator 0.60.0: derive on each grid against the golden's rows.
// Written without a compiler at hand (tests notes, section "P6-09d").
//
// r3: the 24 grids of r2 carry the lines that switch the r3 rules off (hold_forms, hold_cellars, hold_sink_levels and
// hold_items 0, hold_wear 1), so their rows are r2's and the cases below stand; their counters and report lines gain
// the r3 entries, all 0. The r3 grids and their twins are in derive_structures_p609d_r3_unit_test.cpp.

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
#include "worldgen/core/sha256.hpp"
#include "worldgen/history/draw.hpp"

namespace {

using namespace p609dapi;
using T3 = std::array<I64, 3>;
using T4 = std::array<I64, 4>;
using T6 = std::array<I64, 6>;

// The golden's rows of a hand grid for one structure (the hold is structure 1 in every grid with one hold).
std::vector<IRow> rows_of(const std::string& grid, const std::string& table_name, I64 structure = 1) {
    std::vector<IRow> out;
    for (const IRow& r : grid_rows(grid, table_name)) {
        if (r.at(0) == structure) out.push_back(r);
    }
    return out;
}
std::vector<Pt> level_kinds(const std::string& grid, I64 structure = 1) {   // (level, kind) in row order: deepest first
    std::vector<Pt> out;
    for (const IRow& r : rows_of(grid, "structure_level", structure)) out.push_back({r.at(1), r.at(2)});
    return out;
}
std::vector<T3> part_level_role(const std::string& grid) {
    std::vector<T3> out;
    for (const IRow& r : rows_of(grid, "structure_room")) out.push_back({r.at(10), r.at(2), r.at(3)});
    return out;
}
// (kind, level, to_level, a, b, part) of the hold's links.
std::vector<T6> link_facts(const std::string& grid) {
    std::vector<T6> out;
    for (const IRow& l : rows_of(grid, "structure_link")) out.push_back({l.at(2), l.at(4), l.at(5), l.at(6), l.at(7), l.at(11)});
    return out;
}
// The blob of row `index` (in the table's row order over all structures) as points.
std::vector<Pt> points_of(const std::string& grid, const std::string& table_name, I64 structure, I64 seq) {
    const auto rows = grid_rows(grid, table_name);
    const auto blobs = grid_blobs(grid, table_name);
    REQUIRE(rows.size() == blobs.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].at(0) == structure && rows[i].at(1) == seq) {
            const auto pts = decode_points(blobs[i]);
            REQUIRE(pts.has_value());
            return *pts;
        }
    }
    FAIL("no row " << seq << " in " << table_name << " of " << grid);
    return {};
}
const IRow& link_into(const std::vector<IRow>& links, I64 room) {   // the first link whose b is the room
    for (const IRow& l : links) {
        if (l.at(7) == room) return l;
    }
    FAIL("no link into room " << room);
    return links.at(0);
}
Cover cells(std::initializer_list<Pt> pts) { return Cover(pts.begin(), pts.end()); }

}  // namespace

TEST_SUITE("derive") {

// --- 2: covers by hand ---------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 2: the cover of a rectangle and of a plot polygon, by hand") {
    // a stored rectangle [u0, u1) x [v0, v1)
    CHECK(rect_cover({-2, 3, 1, 5}) == cells({{-2, 3}, {-1, 3}, {0, 3}, {-2, 4}, {-1, 4}, {0, 4}}));
    CHECK(rect_cover({0, 0, 0, 5}).empty());
    // an axis-aligned plot covers the cells of its rectangle
    const std::vector<Pt> square = {{0, 0}, {4, 0}, {4, 4}, {0, 4}};
    CHECK(poly_cover(square) == rect_cover({0, 0, 4, 4}));
    // the winding does not matter (even-odd)
    CHECK(poly_cover({{0, 4}, {4, 4}, {4, 0}, {0, 0}}) == rect_cover({0, 0, 4, 4}));
    // a diamond |x - 3| + |y - 3| <= 3: a cell is covered when its centre is strictly inside, so the twelve cells whose
    // centres lie on the four slanted edges (such as (0, 2): centre (0.5, 2.5), 2.5 + 0.5 = 3) are not
    const Cover diamond = poly_cover({{0, 3}, {3, 0}, {6, 3}, {3, 6}});
    CHECK(diamond.size() == 12U);
    CHECK(diamond.count({2, 2}) == 1U);
    CHECK(diamond.count({1, 2}) == 1U);    // centre (1.5, 2.5): 1.5 + 0.5 = 2 < 3
    CHECK(diamond.count({0, 2}) == 0U);    // on the edge
    CHECK(diamond.count({1, 1}) == 0U);    // centre (1.5, 1.5): 1.5 + 1.5 = 3, on the edge
    CHECK(diamond.count({2, 1}) == 1U);
    for (const Pt& c : diamond) {
        const I64 dx2 = iabs(2 * c.first + 1 - 6), dy2 = iabs(2 * c.second + 1 - 6);   // doubled offsets from the centre (3, 3)
        CHECK(dx2 + dy2 < 6);
    }
    // a right triangle with legs 5: centres on the hypotenuse x + y = 5 are out
    const Cover tri = poly_cover({{0, 0}, {5, 0}, {0, 5}});
    CHECK(tri.size() == 10U);
    CHECK(tri.count({3, 0}) == 1U);
    CHECK(tri.count({4, 0}) == 0U);   // centre (4.5, 0.5) on the hypotenuse
    CHECK(tri.count({2, 2}) == 0U);
    // a polygon of no area covers nothing
    CHECK(poly_cover({{0, 0}, {9, 0}, {9, 0}, {0, 0}}).empty());
    CHECK(poly_cover({{0, 0}, {7, 3}}).empty());
    CHECK(poly_cover({}).empty());
    // two plots that share an edge share no cell (14, strictness)
    const Cover left = poly_cover({{0, 0}, {3, 0}, {3, 4}, {0, 4}}), right = poly_cover({{3, 0}, {7, 0}, {7, 4}, {3, 4}});
    for (const Pt& c : left) CHECK(right.count(c) == 0U);
    CHECK(left.size() + right.size() == 28U);
}

TEST_CASE("P6-09d 2: the cover of a gallery band, by hand: wd metres wide, round ends, distance exactly wd not covered") {
    // along the x axis from (0, 0) to (6, 0), width 2: centres at y = -0.5 and 0.5 are half a metre from the axis
    // (doubled: 1 < 2); the cells left of x = 0 and right of x = 6 have centres at doubled distance sqrt(1 + 1) < 2
    Cover want;
    for (I64 x = -1; x <= 6; ++x) {
        want.insert({x, -1});
        want.insert({x, 0});
    }
    CHECK(gallery_cover({0, 0}, {6, 0}, 2) == want);
    // width 3 adds no row: the next centres are 1.5 m from the axis, doubled 3, and 3 < 3 fails
    CHECK(gallery_cover({0, 0}, {6, 0}, 3) == want);
    // width 4 adds the rows y = -2 and y = 1 over the segment; at the ends only where the round cap reaches
    const Cover w4 = gallery_cover({0, 0}, {6, 0}, 4);
    CHECK(w4.count({0, 1}) == 1U);
    CHECK(w4.count({5, -2}) == 1U);
    CHECK(w4.count({-1, 1}) == 1U);    // centre (-0.5, 1.5): doubled (-1, 3), 1 + 9 = 10 < 16
    CHECK(w4.count({-2, 0}) == 1U);    // centre (-1.5, 0.5): doubled (-3, 1), 10 < 16
    CHECK(w4.count({-2, 1}) == 0U);    // doubled (-3, 3): 18 >= 16
    CHECK(w4.count({0, 2}) == 0U);     // doubled distance 5
    // the direction of the segment does not matter
    CHECK(gallery_cover({6, 0}, {0, 0}, 4) == w4);
    // a band along y, width 5: centres at doubled distance 1 and 3 are in, 5 is exactly wd and out
    const Cover w5 = gallery_cover({0, 0}, {0, 8}, 5);
    for (I64 y = 0; y < 8; ++y) {
        CHECK(w5.count({-2, y}) == 1U);
        CHECK(w5.count({1, y}) == 1U);
        CHECK(w5.count({-3, y}) == 0U);
        CHECK(w5.count({2, y}) == 0U);
    }
    // a segment of no length is a disc; width 0 covers nothing
    CHECK(gallery_cover({4, 4}, {4, 4}, 3) == cells({{3, 3}, {4, 3}, {3, 4}, {4, 4}}));
    CHECK(gallery_cover({4, 4}, {4, 4}, 1).empty());
    CHECK(gallery_cover({0, 0}, {6, 0}, 0).empty());
    // a gallery and a plot that only touch share no cell: the band of width 2 about y = 0 and a plot from y = 1 up
    const Cover plot = poly_cover({{0, 1}, {6, 1}, {6, 5}, {0, 5}});
    for (const Pt& c : gallery_cover({0, 0}, {6, 0}, 2)) CHECK(plot.count(c) == 0U);
}

TEST_CASE("P6-09d 5 to 7: hall classes, the great hall, levels and rooms by population, the hub, by hand") {
    // 5 step 1: the below square first, then the seat's kind, then the rest
    CHECK(hall_class(10) == 0);
    for (const I64 use : {I64{11}, I64{27}, I64{30}, I64{31}}) CHECK(hall_class(use) == 1);
    for (const I64 use : {I64{12}, I64{13}, I64{20}, I64{28}}) CHECK(hall_class(use) == 2);
    // 6: the largest hall; equal areas: the as-built name; then the smaller seq
    CHECK(great_hall_order({{100, 1, 1}, {400, 0, 2}, {144, 0, 3}}) == 1U);
    CHECK(great_hall_order({{196, 0, 1}, {196, 1, 3}, {196, 0, 2}}) == 1U);
    CHECK(great_hall_order({{196, 0, 4}, {196, 0, 2}, {100, 1, 1}}) == 1U);
    CHECK(great_hall_order({{784, 1, 1}, {784, 0, 2}}) == 0U);
    // 7.1 with the shipped thresholds 1000 and 3000 (P6-09 R4-3)
    const Map t = shipped_tuning();
    CHECK(hold_levels_pop(t, 999) == 1);
    CHECK(hold_levels_pop(t, 1000) == 2);
    CHECK(hold_levels_pop(t, 2999) == 2);
    CHECK(hold_levels_pop(t, 3000) == 3);
    // 7.2: n_r = min(max, min + P div people); n_g = min(4, max(2, (n_r + 2) div 3)), 0 with no room
    CHECK(hold_room_counts(t, 0) == std::pair<I64, I64>{4, 2});
    CHECK(hold_room_counts(t, 999) == std::pair<I64, I64>{4, 2});
    CHECK(hold_room_counts(t, 1000) == std::pair<I64, I64>{5, 2});
    CHECK(hold_room_counts(t, 3000) == std::pair<I64, I64>{7, 3});
    CHECK(hold_room_counts(t, 4959) == std::pair<I64, I64>{8, 3});
    CHECK(hold_room_counts(t, 6000) == std::pair<I64, I64>{10, 4});
    CHECK(hold_room_counts(t, 1000000) == std::pair<I64, I64>{10, 4});   // capped by hold_rooms_max
    Map none = t;
    none["hold_rooms_min"] = 0;
    none["hold_rooms_max"] = 0;
    CHECK(hold_room_counts(none, 5000) == std::pair<I64, I64>{0, 0});
    Map one = t;
    one["hold_rooms_min"] = 1;
    one["hold_rooms_max"] = 1;
    CHECK(hold_room_counts(one, 0) == std::pair<I64, I64>{1, 2});       // at least two galleries when there is a room
    // 7.3: hs = max(1, (a * permille) div 2000) steps; a goblin gate hall a = 10, a dwarven a = 14
    CHECK(hub_half(10, 600) == 3);
    CHECK(hub_half(14, 600) == 4);
    CHECK(hub_half(14, 1000) == 7);   // a hub as large as room 1
    CHECK(hub_half(2, 250) == 1);     // never below one step
    // the search order: rings outward, in a ring by j then i
    CHECK(hub_candidates(0) == std::vector<Pt>{{0, 0}});
    const auto c1 = hub_candidates(1);
    REQUIRE(c1.size() == 9U);
    CHECK(c1 == std::vector<Pt>{{0, 0}, {-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}});
    CHECK(hub_candidates(16).size() == 33U * 33U);
    CHECK(hub_candidates(2).at(9) == Pt{-2, -2});
    // 7.5: a dwelling for every four square steps, at least one
    CHECK(added_lots(1, 1) == 1);
    CHECK(added_lots(3, 3) == 2);
    CHECK(added_lots(4, 5) == 5);
}

TEST_CASE("P6-09d 19: the port reproduces every `vector` line of the golden but the keyed draws") {
    std::vector<std::string> want;
    for (const std::string& l : hgolden_after("vector ")) {
        if (l.rfind("draw ", 0) != 0) want.push_back(l);
    }
    const auto got = p609d_f::vectors();
    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] == want[i]);
}

TEST_CASE("P6-09d 11: the draws of an added level are P3-02's draw on the keys of streams 181 and 182 (no new stream)") {
    const std::map<std::string, std::string> names = {{"shape", "derive.structures.shape"}, {"grow", "derive.structures.grow"}};
    const auto lines = hgolden_after("vector draw ");
    REQUIRE(lines.size() == 60U);   // two seeds, two levels: the side turn, and seven draws of two rooms
    std::size_t turns = 0;
    for (const std::string& l : lines) {
        const auto w = words(l);   // <stream> seed S w W kappa K b B k K : U pick<n> P pick<m> Q
        REQUIRE(w.size() == 17U);
        CAPTURE(l);
        const std::uint64_t key = worldgen::stream_key(std::stoull(w[2]), names.at(w[0]));
        const std::uint64_t u = worldgen::history::draw(key, std::stoull(w[4]), std::stoull(w[6]), std::stoull(w[8]), std::stoull(w[10]));
        CHECK(u == std::stoull(w[12]));
        for (const std::size_t at : {std::size_t{13}, std::size_t{15}}) {
            REQUIRE(w[at].rfind("pick", 0) == 0);
            CHECK(worldgen::history::pick(u, std::stoull(w[at].substr(4))) == std::stoull(w[at + 1]));
        }
        // 7.4: the side turn is drawn at b = 4096 * lambda + 4092, k = 0; a room's draws at b = 4096 * lambda + i
        const std::uint64_t b = std::stoull(w[8]);
        if (w[0] == "shape") {
            ++turns;
            CHECK(b % 4096 == 4092U);
            CHECK(w[10] == "0");
        } else {
            CHECK((b % 4096 == 1U || b % 4096 == 5U));
        }
    }
    CHECK(turns == 4U);
    CHECK(STREAM_COUNT == 184);
}

// --- 19: the hand grids --------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 19: grids.txt of data/holds holds the hand grids the golden was written from") {
    const auto gs = holds_grids();
    const std::vector<std::string> names = {"warren_400", "warren_1000", "warren_4959", "gallery_crosses_hall", "halls_stacked", "square_under_gate",
                                            "unroomed_levels_max_1", "mine_head_sunk", "seat_larger_than_square", "hub_no_place",
                                            "gallery_quarter_length", "level_rooms_drop", "warren_delving_2", "fallen_hold_decay4",
                                            "fallen_hold_nowear", "warren_400_floored", "floor_three_holds", "floor_off", "floor_ruined_larger",
                                            "no_gallery_hold", "rooms_zero", "dwarf_3500", "rich_0_mountain_hold", "mountain_hold_rich"};
    // (r3) then 29 grids r3_<name>, each followed by its twin r3_<name>_r2; (r4) then 14 grids r4_<name>, each followed by
    // its twin r4_<name>_r3, and last the r3 twins r3_<name>_r3 of the 14 r3 grids that move under the r4 tuning
    REQUIRE(gs.size() == names.size() + 58U + 28U + 14U);
    for (std::size_t i = names.size() + 58U; i < names.size() + 86U; i += 2) {
        CAPTURE(gs[i].name);
        CHECK(gs[i].name.rfind("r4_", 0) == 0);
        CHECK(gs[i + 1].name == gs[i].name + "_r3");
    }
    for (std::size_t i = names.size() + 86U; i < gs.size(); ++i) {
        CAPTURE(gs[i].name);
        CHECK(gs[i].name.rfind("r3_", 0) == 0);
        CHECK(gs[i].name.compare(gs[i].name.size() - 3, 3, "_r3") == 0);
    }
    for (std::size_t i = names.size(); i < names.size() + 58U; i += 2) {
        CAPTURE(gs[i].name);
        CHECK(gs[i].name.rfind("r3_", 0) == 0);
        CHECK(gs[i + 1].name == gs[i].name + "_r2");
    }
    for (std::size_t i = 0; i < gs.size(); ++i) {
        CAPTURE(gs[i].name);
        CHECK_FALSE(hgolden_with("grid " + gs[i].name + " table structure ").empty());
        CHECK(hgolden_with("grid " + gs[i].name + " table ").size() == 6U);
        CHECK(hgolden_with("grid " + gs[i].name + " meta ").size() == 19U);    // the eleven counters of 0.59.0, four of r2, four of r3
        CHECK(hgolden_with("grid " + gs[i].name + " report ").size() == 9U);
    }
    for (std::size_t i = 0; i < names.size(); ++i) {
        CAPTURE(names[i]);
        CHECK(gs[i].name == names[i]);
        // (r3) an r2 grid switches the r3 rules off, so its rows are r2's
        std::set<std::string> off;
        for (const auto& w : gs[i].lines) {
            if (w.size() == 3U && w[0] == "tuning") off.insert(w[1] + "=" + w[2]);
        }
        if (names[i] != "rich_0_mountain_hold") {
            // integration: fallen_hold_nowear keeps its own hold_wear 0 (the grid's subject), which also gives r2's rows
            const std::string wear = names[i] == "fallen_hold_nowear" ? "hold_wear=0" : "hold_wear=1";
            for (const std::string& sw : {std::string("hold_forms=0"), std::string("hold_cellars=0"), std::string("hold_sink_levels=0"), std::string("hold_items=0"), wear}) CHECK_MESSAGE(off.count(sw) == 1U, sw);
        }
        if (names[i] != "rich_0_mountain_hold") {
            for (const char* c : {"hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"}) CHECK_MESSAGE(grid_meta(names[i], c) == 0, c);
        }
        // T-20: a grid with one hold would always hold the floor hold, so every grid but the four floor grids switches
        // the floor off
        bool floor_off = false;
        for (const auto& w : gs[i].lines) floor_off = floor_off || (w.size() == 3U && w[0] == "tuning" && w[1] == "hold_floor" && w[2] == "0");
        const bool floor_grid = names[i] == "warren_400_floored" || names[i] == "floor_three_holds" || names[i] == "floor_ruined_larger";
        if (names[i] != "rich_0_mountain_hold") CHECK(floor_off == !floor_grid);
    }
    std::string text;
    for (const std::string& l : file_lines(holds_grids_path(), true)) text += l + "\n";
    CHECK(hgolden_with("grids_sha256 ") == std::vector<std::string>{"grids_sha256 " + worldgen::sha256_hex(std::string_view(text))});
}

TEST_CASE("P6-09d H1: a warren of 400 by hand: room 1, the seat hall, two galleries and three lot rows on one level") {
    const std::string g = "warren_400";
    CHECK(level_kinds(g) == std::vector<Pt>{{-1, 7}});
    const auto rm = rows_of(g, "structure_room");
    REQUIRE(rm.size() == 7U);
    std::vector<I64> roles, lots, parts;
    for (const IRow& r : rm) {
        roles.push_back(r.at(3));
        lots.push_back(r.at(11));
        parts.push_back(r.at(10));
        CHECK(r.at(2) == -1);
        CHECK(r.at(4) == 0);
    }
    CHECK(roles == std::vector<I64>{3, 4, 16, 6, 6, 16, 6});   // great hall (room 1 is the largest), seat hall, gallery, two rows, gallery, row
    CHECK(lots == std::vector<I64>{0, 0, 0, 6, 5, 0, 7});      // 18 dwellings: the rows' lot counts
    CHECK(parts == std::vector<I64>{0, 2, 4, 5, 6, 7, 8});     // each plan room names its part; room 1 none
    // 8: the hall and each gallery hang from room 1 by their plan tunnels, each row from its gallery
    CHECK(link_facts(g) == std::vector<T6>{{1, 0, -1, 0, 1, 0}, {7, -1, -1, 1, 2, 3}, {7, -1, -1, 1, 3, 4}, {7, -1, -1, 3, 4, 5},
                                           {7, -1, -1, 3, 5, 6}, {7, -1, -1, 1, 6, 7}, {7, -1, -1, 6, 7, 8}});
    for (const char* c : {"hold_sunk", "hold_unroomed", "hold_bare", "hold_floored", "rooms_dropped"}) CHECK(grid_meta(g, c) == 0);
    CHECK(hgolden_after("grid " + g + " report ") == std::vector<std::string>{"hold_rooms = 6/3/0/0/0", "hold_levels = 1/1/0", "hold_fit = 0/0/0",
                                                                             "hold_rooms_p50 = 7/7/7", "hold_wear = 0/0/0/0", "hold_shape = 0/0/0",
                                                                             "hold_joins = 0/0/0", "hold_breaks = 0/0/0", "hold_items = 0/0/0"});
    // the same warren as the only hold of a world with hold_floor 1 is the floor hold: a second level (7.1)
    CHECK(grid_meta("warren_400_floored", "hold_floored") == 1);
    CHECK(level_kinds("warren_400_floored") == std::vector<Pt>{{-2, 8}, {-1, 7}});
    const auto first7 = rows_of("warren_400_floored", "structure_room");
    REQUIRE(first7.size() > 7U);
    for (std::size_t i = 0; i < 7; ++i) CHECK(first7[i] == rm[i]);   // the hall level is unchanged
}

TEST_CASE("P6-09d H4: a warren of 1,000 and of 4,959 by hand: a hub under the gate hall, galleries off it, quarter rooms off them") {
    {
        const std::string g = "warren_1000";
        CHECK(level_kinds(g) == std::vector<Pt>{{-2, 8}, {-1, 7}});
        const auto rm = rows_of(g, "structure_room");
        const auto lk = rows_of(g, "structure_link");
        std::vector<IRow> add;
        for (const IRow& r : rm) {
            if (r.at(2) == -2) add.push_back(r);
        }
        REQUIRE(add.size() >= 2U);
        CHECK(add[0].at(3) == 5);                                                              // the hub is the level's first room
        CHECK(Rect{add[0].at(5), add[0].at(6), add[0].at(7), add[0].at(8)} == Rect{-6, -6, 6, 6});   // hs = max(1, 10 * 600 div 2000) = 3 steps, centred
        I64 gals = 0, qs = 0;
        for (const IRow& r : add) {
            CHECK(r.at(10) == 0);
            gals += r.at(3) == 16 ? 1 : 0;
            qs += r.at(3) == 6 ? 1 : 0;
            if (r.at(3) == 6) CHECK(r.at(11) >= 1);
        }
        CHECK(static_cast<I64>(add.size()) == 1 + gals + qs);
        CHECK(gals <= 2);                                             // n_g = 2
        CHECK(gals + qs + grid_meta(g, "rooms_dropped") == 2 + 5);    // n_r = min(10, 4 + 1000 div 1000) = 5: laid or dropped
        // 8: the hub hangs from room 1 by a shaft (a goblin's descent) at the hub's centre
        const IRow& hub_link = link_into(lk, add[0].at(1));
        CHECK(T4{hub_link.at(2), hub_link.at(4), hub_link.at(5), hub_link.at(6)} == T4{5, -1, -2, 1});
        CHECK(points_of(g, "structure_link", 1, hub_link.at(1)) == std::vector<Pt>{{0, 0}});
        // each gallery opens off the hub, each quarter room off a gallery or the hub, by a door on the level
        for (std::size_t i = 1; i < add.size(); ++i) {
            const IRow& door = link_into(lk, add[i].at(1));
            CHECK(door.at(2) == 2);
            CHECK(door.at(4) == -2);
            CHECK(door.at(5) == -2);
            I64 from_role = 0;
            for (const IRow& r : add) from_role = r.at(1) == door.at(6) ? r.at(3) : from_role;
            if (add[i].at(3) == 16) {
                CHECK(from_role == 5);
            } else {
                CHECK((from_role == 5 || from_role == 16));
            }
        }
        // 7.6: outlines in a warren for the added rooms, none for a plan room or room 1
        const auto all = grid_rows(g, "structure_room");
        const auto blobs = grid_blobs(g, "structure_room");
        REQUIRE(all.size() == blobs.size());
        for (std::size_t i = 0; i < all.size(); ++i) {
            CAPTURE(all[i].at(1));
            CHECK(blobs[i].empty() == (all[i].at(10) > 0 || all[i].at(1) == 1));
        }
    }
    {
        const std::string g = "warren_4959";
        CHECK(level_kinds(g) == std::vector<Pt>{{-3, 8}, {-2, 8}, {-1, 7}});
        const auto rm = rows_of(g, "structure_room");
        std::vector<IRow> hubs;
        for (const I64 k : {I64{-2}, I64{-3}}) {
            I64 gals = 0, qs = 0;
            bool first = true;
            for (const IRow& r : rm) {
                if (r.at(2) != k) continue;
                if (first) {
                    CHECK(r.at(3) == 5);
                    hubs.push_back(r);
                    first = false;
                }
                gals += r.at(3) == 16 ? 1 : 0;
                qs += r.at(3) == 6 ? 1 : 0;
            }
            CHECK(gals <= 3);   // n_g = min(4, max(2, (8 + 2) div 3)) = 3
            CHECK(qs <= 8);     // n_r = min(10, 4 + 4959 div 1000) = 8
            CHECK(gals >= 1);
            CHECK(qs >= 1);
        }
        REQUIRE(hubs.size() == 2U);
        // 8: the hub of level -3 hangs from the hub of level -2
        const IRow down = link_into(rows_of(g, "structure_link"), hubs[1].at(1));
        CHECK(T4{down.at(2), down.at(4), down.at(5), down.at(6)} == T4{5, -2, -3, hubs[0].at(1)});
    }
}

TEST_CASE("P6-09d H2: groups that overlap sink to a level of their own: a gallery across a hall, two halls, a square under the gate hall") {
    {
        // a gallery whose band crosses the seat hall: it sinks with its two rows (one group), by a stair from room 1
        const std::string g = "gallery_crosses_hall";
        CHECK(part_level_role(g) == std::vector<T3>{{0, -1, 3}, {2, -1, 4}, {4, -2, 16}, {5, -2, 6}, {6, -2, 6}});
        CHECK(grid_meta(g, "hold_sunk") == 1);
        CHECK(grid_meta(g, "hold_unroomed") == 0);
        CHECK(level_kinds(g) == std::vector<Pt>{{-2, 8}, {-1, 7}});
        const auto lk = link_facts(g);
        REQUIRE(lk.size() == 5U);
        CHECK(lk[2] == T6{4, -1, -2, 1, 3, 0});   // a dwarven descent is a stair; a sunk gallery's link carries no part
        CHECK(points_of(g, "structure_link", 1, 3) == std::vector<Pt>{{30, -30}});
        CHECK(lk[3] == T6{7, -2, -2, 3, 4, 5});   // the rows stay with their gallery, on its level
        CHECK(lk[4] == T6{7, -2, -2, 3, 5, 6});
    }
    {
        // two halls one over another: the later class sinks; its hall tunnel becomes the stair, its loop a tunnel on its level
        const std::string g = "halls_stacked";
        CHECK(part_level_role(g) == std::vector<T3>{{0, -1, 3}, {2, -1, 5}, {3, -2, 5}, {4, -1, 4}});
        CHECK(link_facts(g) == std::vector<T6>{{1, 0, -1, 0, 1, 0}, {7, -1, -1, 1, 2, 5}, {4, -1, -2, 1, 3, 6}, {7, -1, -1, 1, 4, 7}, {7, -2, -2, 3, 3, 8}});
        CHECK(points_of(g, "structure_link", 1, 3) == std::vector<Pt>{{34, 4}});
        CHECK(grid_meta(g, "hold_sunk") == 1);
    }
    {
        // a below square under room 1 sinks; the hub of level -2 cannot lie on it and moves off centre
        const std::string g = "square_under_gate";
        const auto rm = rows_of(g, "structure_room");
        REQUIRE(rm.size() >= 5U);
        CHECK(rm[0].at(3) == 3);
        CHECK(T3{rm[1].at(10), rm[1].at(2), rm[1].at(3)} == T3{2, -2, 5});
        const Rect square = {rm[1].at(5), rm[1].at(6), rm[1].at(7), rm[1].at(8)};
        CHECK(square == Rect{-4, -10, 16, 10});
        const IRow* hub = nullptr;
        for (const IRow& r : rm) {
            if (hub == nullptr && r.at(2) == -2 && r.at(10) == 0) hub = &r;
        }
        REQUIRE(hub != nullptr);
        CHECK(hub->at(3) == 5);
        const Rect hr = {hub->at(5), hub->at(6), hub->at(7), hub->at(8)};
        CHECK(hr != Rect{-8, -8, 8, 8});   // hs = 4 steps at the centre would lie on the square
        const Cover plot = rect_cover(square);
        for (const Pt& c : rect_cover(hr)) CHECK(plot.count(c) == 0U);
        // no added room of the level lies on the sunk square
        for (const IRow& r : rm) {
            if (r.at(2) != -2 || r.at(10) != 0) continue;
            for (const Pt& c : rect_cover({r.at(5), r.at(6), r.at(7), r.at(8)})) CHECK(plot.count(c) == 0U);
        }
        CHECK(grid_meta(g, "hold_sunk") == 1);
    }
}

TEST_CASE("P6-09d H2, H3: no free level leaves a plot unroomed; a child mine hangs from its plot's room or from room 1") {
    {
        const std::string g = "unroomed_levels_max_1";   // quarter_levels_max 1: the mine-head plot over the seat hall has no level
        const auto rm = rows_of(g, "structure_room");
        REQUIRE(rm.size() == 2U);
        CHECK(Pt{rm[0].at(10), rm[0].at(2)} == Pt{0, -1});
        CHECK(Pt{rm[1].at(10), rm[1].at(2)} == Pt{2, -1});
        CHECK(grid_meta(g, "hold_unroomed") == 1);
        CHECK(grid_meta(g, "hold_sunk") == 0);
        CHECK(rows_of(g, "structure_link").size() == 2U);
        I64 children = 0;
        for (const IRow& s : grid_rows(g, "structure")) {
            if (s.at(5) != 1) continue;
            ++children;
            CHECK(s.at(6) == 1);   // parent_room: room 1, as built for a plot without a room
        }
        CHECK(children == 1);
    }
    {
        const std::string g = "mine_head_sunk";   // the same plan with three levels allowed: the plot sinks and is a room
        const auto rm = rows_of(g, "structure_room");
        REQUIRE(rm.size() >= 3U);
        CHECK(Pt{rm[2].at(10), rm[2].at(2)} == Pt{3, -2});
        CHECK(grid_meta(g, "hold_sunk") == 1);
        CHECK(grid_meta(g, "hold_unroomed") == 0);
        I64 deepest = 0;
        for (const IRow& s : grid_rows(g, "structure")) {
            if (s.at(5) == 1) CHECK(s.at(6) == 3);   // parent_room: the mine head's room
        }
        for (const IRow& l : rows_of(g, "structure_level", 2)) deepest = std::min(deepest, l.at(1));
        CHECK(deepest == -4);   // the child's two levels hang below the plot's level -2
    }
    {
        // a seat hall larger than the below square and than room 1 is the great hall (role 3); the square keeps 5,
        // and room 1 is the gate hall (role 1); the member lair's occupant and prize lie in the great hall
        const std::string g = "seat_larger_than_square";
        std::vector<Pt> part_role;
        for (const IRow& r : rows_of(g, "structure_room")) part_role.push_back({r.at(10), r.at(3)});
        CHECK(part_role == std::vector<Pt>{{0, 1}, {2, 5}, {3, 3}});
        std::vector<Pt> items;   // (kind, room)
        for (const IRow& it : rows_of(g, "structure_item")) items.push_back({it.at(3), it.at(2)});
        std::sort(items.begin(), items.end());
        CHECK(items == std::vector<Pt>{{1, 3}, {3, 3}});
    }
}

TEST_CASE("P6-09d H4, 7.3 to 7.5: a hub with no place leaves a bare level; galleries shorten; rooms drop") {
    {
        // hold_hub_search 0 and a below square under the centre: level -2 holds the sunk square alone (bare), and the
        // hub of level -3 hangs from room 1 by a shaft across two levels
        const std::string g = "hub_no_place";
        CHECK(grid_meta(g, "hold_bare") == 1);
        const auto rm = rows_of(g, "structure_room");
        std::vector<I64> on2;
        const IRow* hub = nullptr;
        for (const IRow& r : rm) {
            if (r.at(2) == -2) on2.push_back(r.at(1));
            if (hub == nullptr && r.at(2) == -3) hub = &r;
        }
        CHECK(on2 == std::vector<I64>{2});
        REQUIRE(hub != nullptr);
        CHECK(hub->at(3) == 5);
        const IRow hl = link_into(rows_of(g, "structure_link"), hub->at(1));
        CHECK(T4{hl.at(2), hl.at(4), hl.at(5), hl.at(6)} == T4{5, -1, -3, 1});
        CHECK(level_kinds(g).size() == 3U);   // the bare level is still a level
    }
    {
        // four sunk bars around a hole of 44 m: a gallery fits only shortened (l0, l0 div 2, l0 div 4)
        const std::string g = "gallery_quarter_length";
        CHECK(grid_meta(g, "hold_sunk") == 4);
        CHECK(grid_meta(g, "rooms_dropped") == 1);
        I64 gals = 0;
        for (const IRow& r : rows_of(g, "structure_room")) {
            if (r.at(2) != -2 || r.at(10) != 0 || r.at(3) != 16) continue;
            ++gals;
            const I64 longer = std::max(r.at(7) - r.at(5), r.at(8) - r.at(6)), shorter = std::min(r.at(7) - r.at(5), r.at(8) - r.at(6));
            CHECK(shorter == 2);    // one step wide (dwarven scale 1000: 2 m)
            CHECK(longer <= 14);    // inside the hole: 22 m from the centre less the hub's 8
            CHECK(longer >= 4);     // never shorter than two steps (7.4)
        }
        CHECK(gals >= 1);
    }
    {
        // a hole of 20 m: the hub fits, no gallery and no quarter room does: 2 + 5 dropped, and the level is not bare
        const std::string g = "level_rooms_drop";
        std::vector<Pt> added;   // (role, part) of the rooms of level -2 that are no plan rooms
        for (const IRow& r : rows_of(g, "structure_room")) {
            if (r.at(2) == -2 && r.at(10) == 0) added.push_back({r.at(3), r.at(10)});
        }
        CHECK(added == std::vector<Pt>{{5, 0}});
        CHECK(grid_meta(g, "rooms_dropped") == 7);
        CHECK(grid_meta(g, "hold_sunk") == 4);
        CHECK(grid_meta(g, "hold_bare") == 0);
    }
    {
        // hold_rooms_min 0 and hold_rooms_max 0: the hub alone (reading T-4), nothing dropped
        const std::string g = "rooms_zero";
        std::vector<Pt> on2;
        for (const IRow& r : rows_of(g, "structure_room")) {
            if (r.at(2) == -2) on2.push_back({r.at(3), r.at(10)});
        }
        CHECK(on2 == std::vector<Pt>{{5, 0}});
        CHECK(grid_meta(g, "rooms_dropped") == 0);
    }
    // a hold without a gallery: room 1 and its hall, nothing else
    CHECK(part_level_role("no_gallery_hold") == std::vector<T3>{{0, -1, 3}, {2, -1, 5}});
}

TEST_CASE("P6-09d H5: a goblin delving hangs from the deepest hub, below the quarter levels") {
    const std::string g = "warren_delving_2";
    CHECK(level_kinds(g) == std::vector<Pt>{{-4, 9}, {-3, 9}, {-2, 8}, {-1, 7}});
    const IRow* hub = nullptr;
    const IRow* first = nullptr;
    const auto rm = rows_of(g, "structure_room");
    for (const IRow& r : rm) {
        if (hub == nullptr && r.at(2) == -2) hub = &r;
        if (first == nullptr && r.at(2) == -3) first = &r;
    }
    REQUIRE(hub != nullptr);
    REQUIRE(first != nullptr);
    CHECK(hub->at(3) == 5);
    const IRow dl = link_into(rows_of(g, "structure_link"), first->at(1));
    CHECK(T4{dl.at(2), dl.at(4), dl.at(5), dl.at(6)} == T4{5, -2, -3, hub->at(1)});
    CHECK(points_of(g, "structure_link", 1, dl.at(1)) == std::vector<Pt>{{0, 0}});
}

TEST_CASE("P6-09d H6: a fallen hold of decay 4: plan rooms damaged and never collapsed, added rooms collapsed; hold_wear 0 keeps them whole") {
    const auto st = rows_of("fallen_hold_decay4", "structure");
    REQUIRE(st.size() == 1U);
    CHECK(Pt{st[0].at(19), st[0].at(20)} == Pt{3, 4});   // state ruined, decay 4
    const auto rm = rows_of("fallen_hold_decay4", "structure_room"), rm0 = rows_of("fallen_hold_nowear", "structure_room");
    REQUIRE(rm.size() == rm0.size());
    I64 damaged_plan = 0, fallen_added = 0, fallen_added0 = 0;
    for (std::size_t i = 0; i < rm.size(); ++i) {
        const bool kept = rm[i].at(10) > 0 || rm[i].at(1) == 1;
        if (kept) {
            CHECK(rm[i].at(4) != 2);     // never collapsed
            CHECK(rm0[i].at(4) == 0);    // hold_wear 0: intact
            damaged_plan += rm[i].at(4) == 1 && rm[i].at(10) > 0 ? 1 : 0;
        } else {
            fallen_added += rm[i].at(4) == 2 ? 1 : 0;
            fallen_added0 += rm0[i].at(4) == 2 ? 1 : 0;
            CHECK(rm[i].at(4) == rm0[i].at(4));   // hold_wear changes plan rooms and room 1 alone
        }
        // hold_wear changes a state and nothing else
        IRow a = rm[i], b = rm0[i];
        a.at(4) = 0;
        b.at(4) = 0;
        CHECK(a == b);
    }
    CHECK(damaged_plan > 0);
    CHECK(fallen_added > 0);
    CHECK(fallen_added == fallen_added0);
    CHECK(rows_of("fallen_hold_decay4", "structure_link") == rows_of("fallen_hold_nowear", "structure_link"));
    // the prize of the ruin lies in a room that is not collapsed
    const auto items = rows_of("fallen_hold_decay4", "structure_item");
    REQUIRE(items.size() == 1U);
    for (const IRow& r : rm) {
        if (r.at(1) == items[0].at(2)) CHECK(r.at(4) != 2);
    }
    CHECK(hgolden_after("grid fallen_hold_nowear report hold_wear = ").at(0).rfind("0/", 0) == 0);
}

TEST_CASE("P6-09d 7.1: the floor hold: the largest standing hold gets a second level when none has one") {
    const auto levels_of = [](const std::string& g, I64 hold) { return static_cast<I64>(rows_of(g, "structure_level", hold).size()); };
    // three warrens of 300, 700 and 500 people, all under quarter_pop_2: the one of 700 is floored
    CHECK(grid_meta("floor_three_holds", "hold_floored") == 1);
    CHECK(std::vector<I64>{levels_of("floor_three_holds", 1), levels_of("floor_three_holds", 2), levels_of("floor_three_holds", 3)} == std::vector<I64>{1, 2, 1});
    // hold_floor 0: none
    CHECK(grid_meta("floor_off", "hold_floored") == 0);
    CHECK(grid_rows("floor_off", "structure_level").size() == 3U);
    // a standing hold of 300 comes before a ruined one of 900 (reading T-10)
    CHECK(grid_meta("floor_ruined_larger", "hold_floored") == 1);
    CHECK(std::vector<I64>{levels_of("floor_ruined_larger", 1), levels_of("floor_ruined_larger", 2)} == std::vector<I64>{1, 2});
    // a hold that has two levels by its people needs no floor
    CHECK(grid_meta("warren_1000", "hold_floored") == 0);
}

TEST_CASE("P6-09d 17 invariant 8: with hold_rich 0 and hold_wear 0 a hand grid has the rows of 0.59.0") {
    // rich_0_mountain_hold is the P6-09 grid mountain_hold (which carries `tuning hold_rich 0` and `hold_wear 0`): the
    // same lines in both goldens, and those of p6-09-structures.txt are the ones recorded at 0.59.0 (tests notes T-1)
    const auto old = golden_after("grid mountain_hold "), now = hgolden_after("grid rich_0_mountain_hold ");
    std::vector<std::string> a, b;
    for (const std::string& l : old) {
        if (l.rfind("table ", 0) == 0 || l.rfind("row ", 0) == 0) a.push_back(l);
    }
    for (const std::string& l : now) {
        if (l.rfind("table ", 0) == 0 || l.rfind("row ", 0) == 0) b.push_back(l);
    }
    REQUIRE(!a.empty());
    CHECK(a == b);
    // the same plan with the shipped switches: three levels still (9,000 people), and more rooms
    CHECK(level_kinds("mountain_hold_rich").size() == 3U);
    CHECK(rows_of("mountain_hold_rich", "structure_room").size() > rows_of("rich_0_mountain_hold", "structure_room").size());
    // every P6-09 grid with a hold is run at hold_rich 0 and hold_wear 0
    for (const Grid& g : grids()) {
        bool hold = false, rich_off = false, wear_off = false;
        for (const auto& w : g.lines) {
            hold = hold || (w.at(0) == "plan");
            rich_off = rich_off || (w.size() == 3U && w[0] == "tuning" && w[1] == "hold_rich" && w[2] == "0");
            wear_off = wear_off || (w.size() == 3U && w[0] == "tuning" && w[1] == "hold_wear" && w[2] == "0");
        }
        CAPTURE(g.name);
        if (rich_off || wear_off) {
            CHECK(hold);
            CHECK(rich_off);
            CHECK(wear_off);
        }
    }
}

TEST_CASE("P6-09d 19: derive on every hand grid of data/holds gives the golden's rows and counters") {
    P609D_REQUIRE_INTEGRATED();
    for (const Grid& g : holds_grids()) {
        CAPTURE(g.name);
        std::vector<std::string> want;
        for (const std::string& l : hgolden_after("grid " + g.name + " ")) {
            // the report lines are the reference's count of the rows; (r4) the join lines are the r4 unit file's
            if (l.rfind("report ", 0) != 0 && l.rfind("join ", 0) != 0) want.push_back(l);
        }
        bool rows = false;
        for (const std::string& l : want) rows = rows || l.rfind("row ", 0) == 0;
        std::vector<std::string> got;
        for (const std::string& l : p609api::engine_grid(g)) {
            if (rows || l.rfind("row ", 0) != 0) got.push_back(l);   // (r3) a twin r3_<name>_r2 has hash lines only
        }
        REQUIRE(got.size() == want.size());
        for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] == want[i]);
    }
}

}  // TEST_SUITE
