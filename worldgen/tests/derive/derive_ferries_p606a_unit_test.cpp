// P6-06a ferry crossings and mark sizes (docs/specs/p6-06a-ferries-and-mark-sizes.md r1) 9: the hand grids.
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

}  // TEST_SUITE
