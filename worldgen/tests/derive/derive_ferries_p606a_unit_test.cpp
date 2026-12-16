// P6-06a ferry crossings and mark sizes (docs/specs/p6-06a-ferries-and-mark-sizes.md r2) 9 and 15.6: the hand grids.
// `worldgen-tests-ferries-unit`. The chains, landings and search costs below were worked by hand from 2.1 to 2.4 before
// the reference ran (arithmetic in docs/reviews/p6-06a-tests-notes.md, "Hand values"); the cases that read the golden
// check that the reference agrees with them, the integrated cases that the library does (engine_grid_rows,
// engine_ferry_search, RoadIndex::from_rows with the water span). The marks grids' `expect` rows (3.1, 3.3) are hand
// values too: the marks port must give them.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "p6_06a_api.hpp"
#include "p6_06a_checks.hpp"

namespace {

using namespace p606a_f;
using XY = std::vector<std::pair<I64, I64>>;

XY row_xy(const std::string& grid_name, I64 id) {
    const p603_f::Inputs w = grid(grid_name);
    for (const Row& r : rows_from_lines(p606aapi::golden(), grid_name)) {
        if (r.id == id) return xy_of(p603_f::cells_of(r, w.N), w.N);
    }
    FAIL("no golden row " << id << " of " << grid_name);
    return {};
}
I64 row_trace(const std::string& grid_name, I64 id) {
    for (const Row& r : rows_from_lines(p606aapi::golden(), grid_name)) {
        if (r.id == id) return r.trace;
    }
    FAIL("no golden row " << id << " of " << grid_name);
    return -1;
}
XY line(I64 x0, I64 x1, I64 y) {
    XY out;
    for (I64 x = x0; x <= x1; ++x) out.emplace_back(x, y);
    return out;
}
const p603_f::Event& road_event(const p603_f::Inputs& w, std::size_t k) {
    std::size_t seen = 0;
    for (const p603_f::Event& e : w.events) {
        if (e.kind == p603_f::EV_ROAD && seen++ == k) return e;
    }
    FAIL("no road event " << k);
    return w.events.front();
}

struct Hand {
    std::string grid;
    I64 id;
    I64 trace;
    XY chain;                                       // empty for trace 0
    std::optional<std::array<std::pair<I64, I64>, 4>> ferry;   // La, first water, last water, Lb
};
const std::vector<Hand>& hand() {
    static const std::vector<Hand> h = {
        {"ferry-lake", 1, 4, line(2, 9, 4), {{{{5, 4}, {6, 4}, {7, 4}, {8, 4}}}}},
        {"ferry-off", 1, 0, {}, std::nullopt},
        {"ferry-bridge", 1, 1, line(2, 9, 4), std::nullopt},
        {"ferry-shore-town", 1, 4, line(5, 9, 4), {{{{5, 4}, {6, 4}, {7, 4}, {8, 4}}}}},
        {"ferry-twice", 1, 4, line(2, 9, 4), {{{{5, 4}, {6, 4}, {7, 4}, {8, 4}}}}},
        {"ferry-twice", 2, 4, {{2, 5}, {3, 4}, {4, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4}, {9, 5}}, {{{{5, 4}, {6, 4}, {7, 4}, {8, 4}}}}},
        {"ferry-sea", 1, 4, line(2, 10, 5), {{{{5, 5}, {6, 5}, {8, 5}, {9, 5}}}}},
        {"ferry-none", 1, 0, {}, std::nullopt},
        {"ferry-ties", 1, 4, {{3, 4}, {3, 3}, {4, 3}, {5, 3}, {6, 3}, {7, 3}, {8, 3}, {9, 4}}, {{{{3, 3}, {4, 3}, {7, 3}, {8, 3}}}}},
        {"ferry-land", 1, 1, line(0, 5, 2), std::nullopt},
    };
    return h;
}
// 2.2's search costs by hand (shipped shared_permille 650; ferry_permille 4000; flat land 5000 or 7000 a step).
struct HandCost {
    std::string grid;
    std::size_t road;
    std::optional<I64> cost;
    XY shared_ferry;   // cells with SHARED_FERRY set before the search
};
const std::vector<HandCost>& hand_costs() {
    static const std::vector<HandCost> h = {
        {"ferry-lake", 0, 80000, {}},           // 3 x 5000 + 3 x 20000 + 5000
        {"ferry-shore-town", 0, 65000, {}},     // 3 x 20000 + 5000
        {"ferry-sea", 0, 115000, {}},           // 5000 + 5000 + 12500 (beach) + 4 x 20000 + 12500 (beach)
        {"ferry-ties", 0, 112000, {}},          // 5000 + 5 x 20000 + 7000 (the tie at b: see the notes)
        {"ferry-none", 0, std::nullopt, {}},    // no water path: the pinch's corners are river cells
        {"ferry-twice", 1, 80000, {}},          // road 2 alone: row 5 (row 4 would be 84000)
        {"ferry-twice", 1, 77000, {{6, 4}, {7, 4}}},   // 17000 + 20000 + 13000 + 20000 + 7000
    };
    return h;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-06a 2.1 to 2.4: the golden's rows of the ferry grids are the hand-worked chains") {
    for (const Hand& h : hand()) {
        CAPTURE(h.grid);
        CAPTURE(h.id);
        CHECK(row_trace(h.grid, h.id) == h.trace);
        CHECK(row_xy(h.grid, h.id) == h.chain);
        const std::string f = p606aapi::golden_one("ferry " + h.grid + " r" + std::to_string(h.id) + " ");
        std::string want = "ferry " + h.grid + " r" + std::to_string(h.id) + " ";
        if (!h.ferry) {
            want += "-";
        } else {
            for (std::size_t k = 0; k < 4; ++k) want += (k ? " " : "") + std::to_string((*h.ferry)[k].first) + "," + std::to_string((*h.ferry)[k].second);
        }
        CHECK(f == want);
    }
}

TEST_CASE("P6-06a 2.1: a trace-0 row stays empty and a ferry row is legal under the port's W1 and W7") {
    for (const std::string& name : p606aapi::ferry_grid_names()) {
        CAPTURE(name);
        const p603_f::Inputs w = grid(name);
        for (const Row& r : rows_from_lines(p606aapi::golden(), name)) {
            if (r.trace == 0) CHECK(r.cells == 0);
            if (r.trace == p603_f::TRACE_FERRY) {
                CHECK((r.kind == 1 || r.kind == 2));
                CHECK(w.ferry_limit > 0);
                CHECK(p603_f::ferry_chain_problem(w.grid, p603_f::cells_of(r, w.N)) < 0);
                const auto& b = w.grid.bodies();
                const I64 a = w.cell(r.from_settlement), z = w.cell(r.to_settlement);
                CHECK(b[p603_f::sz(a)] != 0);
                CHECK(b[p603_f::sz(z)] != 0);
                CHECK(b[p603_f::sz(a)] != b[p603_f::sz(z)]);   // invariant 1: different bodies
            }
        }
    }
}

TEST_CASE("P6-06a 2.4: the second road of ferry-twice rides the first's crossing (SHARED_FERRY) and its land cells") {
    const XY r1 = row_xy("ferry-twice", 1), r2 = row_xy("ferry-twice", 2);
    // the crossing (6,4) (7,4) and the landings (5,4) (8,4) are shared; without SHARED_FERRY road 2 would cross on row 5
    for (const auto& c : XY{{5, 4}, {6, 4}, {7, 4}, {8, 4}}) {
        CHECK(std::find(r1.begin(), r1.end(), c) != r1.end());
        CHECK(std::find(r2.begin(), r2.end(), c) != r2.end());
    }
    CHECK(std::find(r2.begin(), r2.end(), std::make_pair(I64{6}, I64{5})) == r2.end());
}

TEST_CASE("P6-06a 3.1, 3.3: the marks port gives every hand `expect` row of the marks grids") {
    for (const p605_f::Grid& g : p605_f::parse_grids()) {
        if (g.expect.empty()) continue;
        CAPTURE(g.name);
        const auto dd = p605_f::derive(g.w, g.t);
        REQUIRE(dd.fatal.empty());
        CHECK(dd.rows == g.expect);
    }
}

TEST_CASE("P6-06a 3.3: the example radii of the spec") {
    const p605_f::Tuning t = p605_f::shipped_tuning();
    const std::vector<std::pair<I64, I64>> raid = {{15, 2}, {30, 3}, {54, 4}, {90, 5}, {165, 7}, {304, 9}, {484, 12}, {1007, 12}, {483, 11}};
    for (const auto& [dead, r] : raid) CHECK(p605_f::rad(t, "raid", dead) == r);
    const std::vector<std::pair<I64, I64>> refuge = {{222, 8}, {426, 10}, {825, 11}, {1445, 13}, {2224, 15}, {2579, 16}};
    for (const auto& [years, r] : refuge) CHECK(p605_f::rad(t, "refuge", years) == r);
    CHECK(p605_f::rad(t, "ravage", 7000) == 10);   // an overrun keeps the monster's might (M7)
    CHECK(p605_f::rad(p605_f::small_tuning(), "raid", 1007) == 5);
}

TEST_CASE("P6-06a 2.1 to 2.5: the library's road network on each ferry grid is the golden's rows") {
    P606A_REQUIRE_INTEGRATED();
    for (const std::string& name : p606aapi::ferry_grid_names()) {
        CAPTURE(name);
        const p603_f::Inputs w = grid(name);
        const std::vector<Row> want = rows_from_lines(p606aapi::golden(), name);
        const std::vector<Row> got = p606aapi::engine_grid_rows(w);
        REQUIRE(got.size() == want.size());
        for (std::size_t k = 0; k < got.size(); ++k) CHECK(p603_f::row_line(got[k]) == p603_f::row_line(want[k]));
    }
}

TEST_CASE("P6-06a 2.2: the library's ferry search gives the hand-worked costs and the tie by the smaller predecessor") {
    P606A_REQUIRE_INTEGRATED();
    for (const HandCost& h : hand_costs()) {
        CAPTURE(h.grid);
        CAPTURE(h.shared_ferry.size());
        const p603_f::Inputs w = grid(h.grid);
        std::vector<std::uint8_t> mask(p603_f::sz(w.N * w.N), 0);
        for (const auto& [x, y] : h.shared_ferry) mask[p603_f::sz(y * w.N + x)] = 1;
        const auto r = p606aapi::engine_ferry_search(w, road_event(w, h.road), mask);
        REQUIRE(r.has_value() == h.cost.has_value());
        if (h.cost) CHECK(r->second == *h.cost);
        if (h.grid == "ferry-ties") CHECK(xy_of(r->first, w.N) == XY{{3, 4}, {3, 3}, {4, 3}, {5, 3}, {6, 3}, {7, 3}, {8, 3}, {9, 4}});
    }
}

TEST_CASE("P6-06a 2.7: RoadIndex::from_rows with the water span gives the golden's ferry, crossing and width_at") {
    P606A_REQUIRE_INTEGRATED();
    for (const std::string& name : p606aapi::ferry_grid_names()) {
        CAPTURE(name);
        const p603_f::Inputs w = grid(name);
        const std::vector<Row> rows = rows_from_lines(p606aapi::golden(), name);
        const auto n = static_cast<I32>(w.N);
        for (const Row& r : rows) {
            const auto f = p606aapi::rows_ferry(rows, n, w.grid.water, r.id);
            std::string s = "ferry " + name + " r" + std::to_string(r.id) + " ";
            if (!f) {
                s += "-";
            } else {
                for (std::size_t k = 0; k < 4; ++k) s += (k ? " " : "") + xy((*f)[k], w.N);
            }
            CHECK(p606aapi::golden_one("ferry " + name + " r" + std::to_string(r.id) + " ") == s);
        }
        // the cells on rows (from_rows holds no river layer: only cells with no river are compared)
        for (const std::string& l : p606aapi::golden_of("cell " + name + " ")) {
            const auto ws = words(l);
            const auto comma = ws[2].find(',');
            const I32 c = static_cast<I32>(std::stoll(ws[2].substr(comma + 1)) * w.N + std::stoll(ws[2].substr(0, comma)));
            if (w.grid.water[p603_f::sz(c)] == p603_f::RIVER) continue;
            CHECK(std::string(crossing_word(p606aapi::rows_crossing(rows, n, w.grid.water, c))) == ws[4]);
            CHECK(std::to_string(p606aapi::rows_width_at(rows, n, w.grid.water, c)) == ws[6]);
        }
    }
}

// --- r2 15.6: the hand canvases (worldgen/tests/data/marks/grids.txt and routes/grids.txt, `canvas` blocks) -------------

namespace {
// The hand checks of one mark canvas on (shown id, ring flags, scale-1 drawing); a list of failures.
std::vector<std::string> mark_canvas_misses(const p605_f::MarkCanvas& c, const std::vector<I64>& id, const std::vector<std::uint8_t>& ring,
                                            const std::vector<std::uint8_t>& rgb) {
    std::vector<std::string> out;
    std::set<std::pair<I64, I64>> got;
    for (std::size_t i = 0; i < ring.size(); ++i) {
        if (ring[i] != 0U) got.emplace(static_cast<I64>(i) % c.W, static_cast<I64>(i) / c.W);
    }
    if (c.ring && got != *c.ring) out.push_back(c.name + ": ring cells differ from the hand set");
    if (c.ringcount && static_cast<I64>(got.size()) != *c.ringcount) out.push_back(c.name + ": ring count " + std::to_string(got.size()));
    for (const auto& [xy, want] : c.shown) {
        if (id[p605_f::sz(xy.second * c.W + xy.first)] != want) out.push_back(c.name + ": shown at " + std::to_string(xy.first) + "," + std::to_string(xy.second));
    }
    for (const auto& [xy, want] : c.pixel) {
        const std::size_t at = p605_f::sz((xy.second * c.W + xy.first) * 3);
        if (std::array<std::uint8_t, 3>{rgb[at], rgb[at + 1], rgb[at + 2]} != want) {
            out.push_back(c.name + ": pixel at " + std::to_string(xy.first) + "," + std::to_string(xy.second));
        }
    }
    return out;
}
std::vector<std::string> ferry_canvas_misses(const p603_f::FerryCanvas& c, const std::vector<std::uint8_t>& rgb) {
    std::vector<std::string> out;
    for (const auto& [xy, word] : c.pixel) {
        const std::size_t at = p603_f::sz((xy.second * c.W + xy.first) * 3);
        const p603_f::Rgb want = p603_f::pixel_word(word);
        if (rgb[at] != want.r || rgb[at + 1] != want.g || rgb[at + 2] != want.b) {
            out.push_back(c.name + ": pixel at " + std::to_string(xy.first) + "," + std::to_string(xy.second) + " is not " + word);
        }
    }
    return out;
}
}  // namespace

TEST_CASE("P6-06a r2 15.6: the mark canvases (a) to (h) hold their hand rings, shown marks and pixels under the port") {
    const auto cs = p605_f::parse_canvases();
    REQUIRE(cs.size() == 8U);
    for (const p605_f::MarkCanvas& c : cs) {
        CAPTURE(c.name);
        const p605_f::Shown s = p605_f::shown_land_marks(c.rows, c.region, c.W, c.H, c.year);
        CHECK(mark_canvas_misses(c, s.id, s.ring, p605_f::canvas_buffer(c, 1)).empty());
        // 15.1: scale 2 is scale 1 scaled up, and a ring cell is never on an ocean cell or of kind 8 or radius < 2
        const auto b1 = p605_f::canvas_buffer(c, 1), b2 = p605_f::canvas_buffer(c, 2);
        bool same = true;
        for (I64 y = 0; y < 2 * c.H && same; ++y) {
            for (I64 x = 0; x < 2 * c.W; ++x) {
                for (std::size_t q = 0; q < 3; ++q) same = same && b2[p605_f::sz((y * 2 * c.W + x) * 3) + q] == b1[p605_f::sz(((y / 2) * c.W + x / 2) * 3) + q];
            }
        }
        CHECK(same);
        for (std::size_t i = 0; i < s.ring.size(); ++i) {
            if (s.ring[i] == 0U) continue;
            CHECK(c.region[i] != 0);
            for (const p605_f::Row& m : c.rows) {
                if (m[0] == s.id[i]) CHECK((m[5] >= 2 && m[1] != 8));
            }
        }
    }
}

TEST_CASE("P6-06a r2 15.1: land_mark_pixel by hand: the weights, the old weights, the corrupted wood and both contrast branches") {
    using A = std::array<std::uint8_t, 3>;
    const A grey{200, 200, 200};
    CHECK(p605_f::land_mark_pixel(grey, 1, false, false) == A{185, 115, 115});   // (200 x 8 + 170 x 8 + 8) div 16 ...
    CHECK(p605_f::land_mark_pixel(grey, 1, false, true) == A{178, 73, 73});      // 12/16; L 104 against 200: kept
    CHECK(p605_f::land_mark_pixel(grey, 1, true, false) == A{193, 158, 158});    // 4/16
    CHECK(p605_f::land_mark_pixel(grey, 1, true, true) == A{189, 136, 136});     // 6/16; L 151: kept
    CHECK(p605_f::land_mark_pixel(grey, 8, false, false) == A{110, 93, 118});    // (40, 10, 55) at 9/16
    CHECK(p605_f::land_mark_pixel(grey, 8, true, false) == A{150, 141, 155});    // at 5/16
    CHECK(p605_f::land_mark_pixel(A{100, 100, 100}, 1, false, true) == A{204, 151, 151});   // L 79 against 100: lightened
    CHECK(p605_f::land_mark_pixel(A{170, 150, 60}, 3, false, true) == A{85, 75, 30});      // own colour, L 145: darkened
    CHECK(p605_f::land_mark_pixel(A{120, 40, 20}, 4, false, true) == A{187, 147, 137});    // own colour, L 61: lightened
    CHECK(p605_f::land_mark_pixel(A{170, 150, 60}, 3, false, false) == A{170, 150, 60});   // a fill of its own colour
    if (!p606a_r2::LIVE) {
        MESSAGE("P6-06a r2 not integrated: the library's land_mark_pixel not compared");
        return;
    }
    CHECK(p606aapi::engine_land_mark_pixel(grey, 1, false, false) == A{185, 115, 115});
    CHECK(p606aapi::engine_land_mark_pixel(grey, 1, false, true) == A{178, 73, 73});
    CHECK(p606aapi::engine_land_mark_pixel(grey, 1, true, false) == A{193, 158, 158});
    CHECK(p606aapi::engine_land_mark_pixel(grey, 1, true, true) == A{189, 136, 136});
    CHECK(p606aapi::engine_land_mark_pixel(grey, 8, false, false) == A{110, 93, 118});
    CHECK(p606aapi::engine_land_mark_pixel(grey, 8, true, false) == A{150, 141, 155});
    CHECK(p606aapi::engine_land_mark_pixel(A{100, 100, 100}, 1, false, true) == A{204, 151, 151});
    CHECK(p606aapi::engine_land_mark_pixel(A{170, 150, 60}, 3, false, true) == A{85, 75, 30});
    CHECK(p606aapi::engine_land_mark_pixel(A{120, 40, 20}, 4, false, true) == A{187, 147, 137});
}

TEST_CASE("P6-06a r2 15.6: the library's shown_land_marks and draw_land_marks hold the mark canvases' hand values") {
    P606A_REQUIRE_R2();
    for (const p605_f::MarkCanvas& c : p605_f::parse_canvases()) {
        CAPTURE(c.name);
        const auto s = p606aapi::engine_shown_land_marks(c.rows, c.region, c.W, c.H, c.year);
        std::vector<std::uint8_t> rgb = p605_f::canvas_base(c, 1);
        REQUIRE(p605api::engine_draw_rows(rgb, c.W, c.H, 1, c.rows, c.region, c.year, true));
        CHECK(mark_canvas_misses(c, s.id, s.ring, rgb).empty());
    }
}

TEST_CASE("P6-06a r2 15.2: the dash positions by hand (m 1, 2, 3, 5, 9, 12, 14 and the table's edges)") {
    using V = std::vector<I64>;
    CHECK(p603_f::ferry_dash_positions(1) == V{0});
    CHECK(p603_f::ferry_dash_positions(2) == V{0});
    CHECK(p603_f::ferry_dash_positions(3) == V{0});
    CHECK(p603_f::ferry_dash_positions(4) == V{0, 3});
    CHECK(p603_f::ferry_dash_positions(5) == V{0, 4});
    CHECK(p603_f::ferry_dash_positions(7) == V{0, 6});
    CHECK(p603_f::ferry_dash_positions(8) == V{0, 1, 6, 7});
    CHECK(p603_f::ferry_dash_positions(9) == V{0, 1, 7, 8});
    CHECK(p603_f::ferry_dash_positions(12) == V{0, 1, 10, 11});
    CHECK(p603_f::ferry_dash_positions(13) == V{0, 1, 11, 12});
    CHECK(p603_f::ferry_dash_positions(14) == V{0, 1, 6, 7, 12, 13});
    for (I64 m = 8; m < 200; ++m) {   // 6 invariant 5 and 15.2: first at 0, last ending at m - 1, gaps of 4 or more
        const V p = p603_f::ferry_dash_positions(m);
        CAPTURE(m);
        REQUIRE(p.size() % 2U == 0U);
        CHECK(p.front() == 0);
        CHECK(p.back() == m - 1);
        for (std::size_t j = 2; j < p.size(); j += 2) CHECK(p[j] - p[j - 1] - 1 >= 4);
    }
}

TEST_CASE("P6-06a r2 15.6: the ferry canvases hold their hand dashes and pixels under the port; every dash on a crossing cell, no case on one") {
    const auto cs = p603_f::parse_canvases();
    REQUIRE(cs.size() == 4U);
    for (const p603_f::FerryCanvas& c : cs) {
        CAPTURE(c.name);
        for (const auto& [id, want] : c.dash) {
            for (const p603_f::Row& r : c.rows) {
                if (r.id == id) {
                    CHECK(p603_f::ferry_dash_positions(static_cast<I64>(p603_f::crossing_of_cells(p603_f::cells_of(r, c.W), c.water).size())) == want);
                }
            }
        }
        const auto rgb = p603_f::canvas_buffer(c, 1);
        CHECK(ferry_canvas_misses(c, rgb).empty());
        // 6 invariant 5: a crossing cell is a dash (core) or untouched; never a case colour
        for (const p603_f::Row& r : c.rows) {
            const bool drawn = c.o.old_roads ? (p603_f::in_force(r, c.year) || p603_f::old_road(r, c.year)) : p603_f::in_force(r, c.year);
            if (!drawn) continue;
            const auto cross = p603_f::crossing_of_cells(p603_f::cells_of(r, c.W), c.water);
            const auto dash = p603_f::ferry_dash_cells(p603_f::cells_of(r, c.W), c.water);
            const p603_f::Rgb core = p603_f::in_force(r, c.year) ? p603_f::ROUTE_ROAD_CORE : p603_f::ROUTE_OLD_ROAD;
            for (const I32 cell : cross) {
                const std::size_t at = p603_f::sz(cell) * 3U;
                const bool is_dash = std::find(dash.begin(), dash.end(), cell) != dash.end();
                const p603_f::Rgb want = is_dash ? core : p603_f::Rgb{0, 0, 0};
                CHECK((rgb[at] == want.r && rgb[at + 1] == want.g && rgb[at + 2] == want.b));
            }
        }
    }
}

TEST_CASE("P6-06a r2 15.6: the library's draw_routes holds the ferry canvases' hand pixels") {
    P606A_REQUIRE_R2();
    for (const p603_f::FerryCanvas& c : p603_f::parse_canvases()) {
        CAPTURE(c.name);
        const std::vector<std::uint8_t> water(c.water.begin(), c.water.end());
        std::vector<std::uint8_t> rgb(p603_f::sz(3 * c.W * c.H), 0);
        REQUIRE(p603api::engine_draw_rows(rgb, static_cast<std::uint32_t>(c.W), static_cast<std::uint32_t>(c.H), 1U, c.rows, water, c.year, c.o));
        CHECK(ferry_canvas_misses(c, rgb).empty());
    }
}

}  // TEST_SUITE
