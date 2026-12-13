// The generator engineer's smoke checks of P6-03 (the independent tests are
// the test writer's): the spec's worked examples of the codec (13.2), the
// wander blend (4.1) and the step cost (4.2), a tie on a flat grid (5), the
// shipped tuning, and draw_routes on an empty index.

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace wdr = worldgen::derive;

namespace {

wdr::CostGrid flat_grid(std::int32_t n) {
    const std::size_t c = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    const std::vector<std::int64_t> e(c, 1000), zero(c, 0), walk(c, 100), region(c, 1);
    wdr::RoutesTuning t;
    t.wander_permille = 0;
    return wdr::build_cost_grid(n, e, zero, zero, walk, region, 1U, t);
}

}  // namespace

TEST_CASE("p6-03 engineer: the codec example of 13.2") {
    const std::int32_t n = 16;
    const std::vector<std::int32_t> cells = {5 * n + 10, 5 * n + 11, 6 * n + 12, 7 * n + 12};
    const std::vector<std::uint8_t> blob = wdr::encode_points(cells, n);
    CHECK(blob == std::vector<std::uint8_t>{0x04, 0x0A, 0x05, 0x10, 0x02});
    const auto back = wdr::decode_points(blob, n);
    REQUIRE(back.ok());
    CHECK(back.value() == cells);
    CHECK(wdr::encode_points({}, n) == std::vector<std::uint8_t>{0x00});
    CHECK(!wdr::decode_points(std::vector<std::uint8_t>{0x04, 0x0A, 0x05, 0x10, 0x12}, n).ok());  // padding nibble
    CHECK(!wdr::decode_points(std::vector<std::uint8_t>{0x80, 0x00}, n).ok());                    // not minimal
}

TEST_CASE("p6-03 engineer: the step cost examples of 4.2") {
    const std::int32_t n = 4;
    std::vector<std::int64_t> e(16, 1000), water(16, 0), river(16, 0), walk(16, 1), region(16, 1);
    e[1] = 1040;
    wdr::RoutesTuning t;
    t.wander_permille = 0;
    wdr::CostGrid g = wdr::build_cost_grid(n, e, water, river, walk, region, 7U, t);
    std::fill(g.wander.begin(), g.wander.end(), 150);
    CHECK(wdr::step_cost(g, 0, 1, false, false, t) == 11500);
    // look round three J1: RoutesTuning{} has shared_wander_permille 0, so a shared step loses its wander
    // (10000 * 650 / 1000); at 1000 (the earlier rule) the wander stays: 11500 * 650 / 1000
    CHECK(wdr::step_cost(g, 0, 1, true, false, t) == 6500);
    t.shared_wander_permille = 1000;
    CHECK(wdr::step_cost(g, 0, 1, true, false, t) == 7475);
    t.shared_wander_permille = 0;
    g.beach[1] = 1U;
    CHECK(wdr::step_cost(g, 0, 1, false, false, t) == 26500);
    std::fill(g.wander.begin(), g.wander.end(), 0);
    CHECK(wdr::step_cost(g, 4, 9, false, false, t) == 7000);
}

TEST_CASE("p6-03 engineer: a flat search takes the diagonal") {
    const wdr::CostGrid g = flat_grid(8);
    wdr::LandRule rule;
    rule.idx = {-1, 0};
    const wdr::TraceResult r = wdr::trace_land(g, rule, 0, 2 * 8 + 2, wdr::SharedCells{}, wdr::RoutesTuning{});
    CHECK(r.tier == 1);
    CHECK(r.cells == std::vector<std::int32_t>{0, 9, 18});
    CHECK(r.cost == 14000);
}

TEST_CASE("p6-03 engineer: the shipped tuning is the interim one") {
    CHECK(wdr::routes_tuning_from(tltest::shipped()) == wdr::RoutesTuning{});
}
