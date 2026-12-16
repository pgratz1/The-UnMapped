// The generator engineer's smoke checks of P6-06a (the independent tests are
// the test writer's): the ferry search of 2.2 on a hand-made lake, the reuse
// of a crossing (SHARED_FERRY), RoadIndex's crossing, width_at and ferry on a
// ferry row, the ferry pass of draw_routes, the shipped tuning, the raid and
// refuge radii of 3.3, and M6 and M9 on hand rows.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

namespace {

constexpr std::int32_t N = 16;

// A lake (water 2) with a mainland in columns 0 to 3 (body 1, region 1) and
// an island in columns 10 to 13, rows 5 to 9 (body 2, region 2).
struct Lake {
    std::vector<std::int64_t> water, region;
    std::vector<std::uint32_t> body;
    wdr::CostGrid grid;
};

Lake lake() {
    Lake l;
    const std::size_t c = static_cast<std::size_t>(N) * static_cast<std::size_t>(N);
    l.water.assign(c, 2);
    l.region.assign(c, 0);
    l.body.assign(c, 0U);
    for (std::int32_t y = 0; y < N; ++y) {
        for (std::int32_t x = 0; x < N; ++x) {
            const std::size_t i = static_cast<std::size_t>(y * N + x);
            if (x <= 3) {
                l.water[i] = 0;
                l.region[i] = 1;
                l.body[i] = 1U;
            } else if (x >= 10 && x <= 13 && y >= 5 && y <= 9) {
                l.water[i] = 0;
                l.region[i] = 2;
                l.body[i] = 2U;
            }
        }
    }
    const std::vector<std::int64_t> e(c, 1000), zero(c, 0), walk(c, 100);
    wdr::RoutesTuning t;
    t.wander_permille = 0;
    l.grid = wdr::build_cost_grid(N, e, l.water, zero, walk, l.region, 1U, t);
    return l;
}

wdr::LandRule both_regions() {
    wdr::LandRule rule;
    rule.idx = {-1, 0, 1};
    return rule;
}

std::int32_t at(std::int32_t x, std::int32_t y) {
    return y * N + x;
}

}  // namespace

TEST_CASE("p6-06a engineer: the ferry search crosses at the narrows") {
    const Lake l = lake();
    const wdr::RoutesTuning t;
    REQUIRE(t.ferry_permille == 4000);
    const wdr::TraceResult r = wdr::trace_ferry(l.grid, both_regions(), l.body, at(1, 7), at(12, 7), {}, t);
    REQUIRE(r.tier == 4);
    std::vector<std::int32_t> expected;
    for (std::int32_t x = 1; x <= 12; ++x) {
        expected.push_back(at(x, 7));
    }
    CHECK(r.cells == expected);
    // land 2 + 2 steps of 5000, onto and off the water 2 x 20000, 5 water steps of 20000
    CHECK(r.cost == 4 * 5000 + 2 * 20000 + 5 * 20000);
    // off, or one body: no ferry
    wdr::RoutesTuning off = t;
    off.ferry_permille = 0;
    CHECK(wdr::trace_ferry(l.grid, both_regions(), l.body, at(1, 7), at(12, 7), {}, off).tier == 0);
    CHECK(wdr::trace_ferry(l.grid, both_regions(), l.body, at(1, 7), at(2, 2), {}, t).tier == 0);
}

TEST_CASE("p6-06a engineer: a later ferry takes the earlier crossing") {
    const Lake l = lake();
    const wdr::RoutesTuning t;
    std::vector<std::uint8_t> mask(static_cast<std::size_t>(N) * N, 0U);
    for (std::int32_t x = 4; x <= 9; ++x) {
        mask[static_cast<std::size_t>(at(x, 6))] = wdr::SHARED_FERRY;
    }
    const wdr::SharedCells shared{&mask, wdr::SHARED_FERRY};
    const wdr::TraceResult r = wdr::trace_ferry(l.grid, both_regions(), l.body, at(1, 7), at(12, 7), shared, t);
    REQUIRE(r.tier == 4);
    std::int64_t wet = 0;
    for (const std::int32_t c : r.cells) {
        if (l.water[static_cast<std::size_t>(c)] >= 2) {
            ++wet;
            CHECK(c / N == 6);
        }
    }
    CHECK(wet == 6);
    // the bit of a road (SHARED_ROAD) is not read by the ferry search
    std::vector<std::uint8_t> road(mask.size(), 0U);
    for (std::int32_t x = 4; x <= 9; ++x) {
        road[static_cast<std::size_t>(at(x, 6))] = wdr::SHARED_ROAD;
    }
    const wdr::SharedCells road_shared{&road, wdr::SHARED_FERRY};
    CHECK(wdr::trace_ferry(l.grid, both_regions(), l.body, at(1, 7), at(12, 7), road_shared, t).cells.at(3) ==
          at(4, 7));
}

TEST_CASE("p6-06a engineer: RoadIndex and draw_routes on a ferry row") {
    const Lake l = lake();
    wi::RoadRow row;
    row.id = 1;
    row.kind = 1;
    row.width = 2;
    row.trace = 4;
    row.built_year = 10;
    for (std::int32_t x = 1; x <= 12; ++x) {
        row.cells.push_back(at(x, 7));
    }
    const wi::RoadIndex bare = wi::RoadIndex::from_rows({row}, N);
    CHECK(!bare.ferry(1).has_value());
    CHECK(bare.crossing(at(5, 7)) == wi::Crossing::none);
    const wi::RoadIndex ix = wi::RoadIndex::from_rows({row}, N, l.water);
    const std::optional<wi::FerryCrossing> f = ix.ferry(1);
    REQUIRE(f.has_value());
    CHECK(*f == wi::FerryCrossing{at(3, 7), at(4, 7), at(9, 7), at(10, 7)});
    CHECK(!ix.ferry(2).has_value());
    CHECK(ix.crossing(at(5, 7)) == wi::Crossing::ferry);
    CHECK(ix.crossing(at(2, 7)) == wi::Crossing::none);
    CHECK(ix.width_at(at(5, 7)) == 0);
    CHECK(ix.width_at(at(2, 7)) == 2);
    // the drawing: crossing cells at chain positions p mod 4 < 2 (4, 5, 8), no case on the water
    std::vector<std::uint8_t> water8(l.water.size());
    for (std::size_t i = 0; i < water8.size(); ++i) {
        water8[i] = static_cast<std::uint8_t>(l.water[i]);
    }
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(N) * N * 3U, 0U);
    wi::draw_routes(rgb, N, N, 1U, ix, water8, 20, wi::MarkerOptions{});
    const auto px = [&](std::int32_t x, std::int32_t y) {
        const std::size_t i = static_cast<std::size_t>(at(x, y)) * 3U;
        return wi::Rgb{rgb[i], rgb[i + 1U], rgb[i + 2U]};
    };
    const auto same = [](wi::Rgb a, wi::Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
    for (std::int32_t x = 4; x <= 9; ++x) {
        const std::size_t p = static_cast<std::size_t>(x - 1);
        CHECK(same(px(x, 7), p % 4U < 2U ? wi::ROUTE_FERRY : wi::Rgb{0, 0, 0}));
        CHECK(same(px(x, 6), wi::Rgb{0, 0, 0}));
    }
    CHECK(same(px(2, 7), wi::ROUTE_ROAD_CORE));
    CHECK(same(px(11, 7), wi::ROUTE_ROAD_CORE));
    // an old ferry: the legs only
    std::fill(rgb.begin(), rgb.end(), std::uint8_t{0});
    row.ended_year = 15;
    const wi::RoadIndex old = wi::RoadIndex::from_rows({row}, N, l.water);
    wi::draw_routes(rgb, N, N, 1U, old, water8, 20, wi::MarkerOptions{});
    for (std::int32_t x = 4; x <= 9; ++x) {
        CHECK(same(px(x, 7), wi::Rgb{0, 0, 0}));
    }
    CHECK(same(px(1, 7), wi::ROUTE_OLD_ROAD));
}

TEST_CASE("p6-06a engineer: the shipped tuning and the radii of 3.3") {
    CHECK(wdr::routes_tuning_from(tltest::shipped()) == wdr::RoutesTuning{});
    CHECK(wdr::marks_tuning_from(tltest::shipped()) == wdr::MarksTuning{});
    CHECK(wdr::marks_field_names().at(15) == "raid_min_dead");
    CHECK(wdr::marks_field_names().at(16) == "raid_base");
    CHECK(wdr::marks_field_names().at(18) == "raid_max");
    const wdr::MarksTuning t;
    const auto raid = [&t](std::int64_t dead) { return wdr::mark_radius(t.raid_base, t.raid_unit, t.raid_max, dead); };
    const auto refuge = [&t](std::int64_t y) { return wdr::mark_radius(t.refuge_base, t.refuge_unit, t.refuge_max, y); };
    CHECK(raid(15) == 2);
    CHECK(raid(30) == 3);
    CHECK(raid(54) == 4);
    CHECK(raid(90) == 5);
    CHECK(raid(165) == 7);
    CHECK(raid(304) == 9);
    CHECK(raid(483) == 11);
    CHECK(raid(484) == 12);
    CHECK(raid(1007) == 12);
    CHECK(refuge(222) == 8);
    CHECK(refuge(426) == 10);
    CHECK(refuge(825) == 11);
    CHECK(refuge(1445) == 13);
    CHECK(refuge(2224) == 15);
    CHECK(refuge(2579) == 16);
}

TEST_CASE("p6-06a engineer: M6 by its dead and M9 by the years stood") {
    const worldgen::history::EventCatalogue& cat = worldgen::history::compiled_event_catalogue();
    const worldgen::history::KindDef* raid = cat.find("monster_raid");
    const worldgen::history::KindDef* hidden = cat.find("refuge_hidden");
    REQUIRE(raid != nullptr);
    REQUIRE(hidden != nullptr);
    const std::size_t c = 64U * 64U;
    const std::vector<std::int64_t> region(c, 1);
    std::vector<wdb::RegionRow> regions(1);
    regions[0].id = 1;
    std::vector<wdb::SettlementRow> towns(2);
    towns[0].id = 1;
    towns[0].x = 10;
    towns[0].y = 10;
    towns[0].region = 1;
    towns[1].id = 2;
    towns[1].x = 40;
    towns[1].y = 40;
    towns[1].region = 1;
    towns[1].ruined_year = 900;
    towns[1].ruin_event = 4;
    std::vector<wdb::EventRow> events;
    events.push_back(wdb::EventRow{1, 100, 100, raid->id, 1, 1, 1, 0});
    events.push_back(wdb::EventRow{2, 200, 300, hidden->id, 1, 1, 1, 0});  // town 1 stands to E = 1000
    events.push_back(wdb::EventRow{3, 400, 450, hidden->id, 1, 1, 2, 0});  // town 2 ruined in 900
    events.push_back(wdb::EventRow{4, 900, 900, hidden->id, 1, 1, 2, 0});  // hidden in its ruin year
    std::vector<wdb::EventValueRow> values;
    values.push_back(wdb::EventValueRow{1, raid->value_seq("dead"), 304});
    wdr::MarksInput in;
    in.n = 64;
    in.end_year = 1000;
    in.region_layer = region;
    in.regions = regions;
    in.events = events;
    in.event_values = values;
    in.settlements = towns;
    const wdr::MarksTuning t;
    const std::vector<wdr::MarkIntent> marks = wdr::derive_marks(in, t);
    std::vector<std::pair<std::int64_t, std::int64_t>> seen;  // (strength, radius) by event
    for (const wdr::MarkIntent& m : marks) {
        if (m.source == wdr::SOURCE_M6) {
            CHECK(m.row.event == 1);
            CHECK(m.row.strength == 304);
            CHECK(m.row.radius == 9);
        } else if (m.source == wdr::SOURCE_M9) {
            seen.emplace_back(m.row.strength, m.row.radius);
        }
    }
    REQUIRE(seen.size() == 3U);
    CHECK(seen[0] == std::make_pair(std::int64_t{800}, std::int64_t{11}));  // 1000 - 200
    CHECK(seen[1] == std::make_pair(std::int64_t{500}, std::int64_t{10}));  // 900 - 400
    CHECK(seen[2] == std::make_pair(std::int64_t{1}, std::int64_t{6}));     // max(1, 0)
}
