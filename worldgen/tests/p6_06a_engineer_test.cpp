// The generator engineer's smoke checks of P6-06a (the independent tests are
// the test writer's): the ferry search of 2.2 on a hand-made lake, the reuse
// of a crossing (SHARED_FERRY), RoadIndex's crossing, width_at and ferry on a
// ferry row, the ferry pass of draw_routes (r2 15.2, 15.3), the dash cells,
// shown_land_marks and land_mark_pixel (15.1, the hand cases of 15.6), the shipped tuning, the raid and
// refuge radii of 3.3, and M6 and M9 on hand rows.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/land_mark_index.hpp"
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
    // r2 15.2: the drawing. Crossing cells x = 4 to 9 (m = 6): dashes at
    // positions 0 and 5 (x = 4 and 9) as a cased road, gaps left, no case on
    // a crossing cell.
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
    const wi::Rgb black{0, 0, 0};
    CHECK(px(4, 7) == wi::ROUTE_ROAD_CORE);
    CHECK(px(9, 7) == wi::ROUTE_ROAD_CORE);
    for (std::int32_t x = 5; x <= 8; ++x) {
        CHECK(px(x, 7) == black);  // gaps: no dash, no case
    }
    CHECK(px(4, 6) == wi::ROUTE_BRIDGE_EDGE);
    CHECK(px(5, 8) == wi::ROUTE_BRIDGE_EDGE);
    CHECK(px(6, 6) == black);
    CHECK(px(3, 6) == wi::ROUTE_ROAD_EDGE);  // a dry neighbour
    CHECK(px(2, 7) == wi::ROUTE_ROAD_CORE);
    CHECK(px(11, 7) == wi::ROUTE_ROAD_CORE);
    // with roads off: no crossing
    std::fill(rgb.begin(), rgb.end(), std::uint8_t{0});
    wi::MarkerOptions no_roads;
    no_roads.roads = false;
    wi::draw_routes(rgb, N, N, 1U, ix, water8, 20, no_roads);
    CHECK(px(4, 7) == black);
    // 15.3: an old ferry, its legs by p mod 6 < 4 and its crossing's dash
    // cells in old-road colours
    std::fill(rgb.begin(), rgb.end(), std::uint8_t{0});
    row.ended_year = 15;
    const wi::RoadIndex old = wi::RoadIndex::from_rows({row}, N, l.water);
    wi::draw_routes(rgb, N, N, 1U, old, water8, 20, wi::MarkerOptions{});
    CHECK(px(4, 7) == wi::ROUTE_OLD_ROAD);
    CHECK(px(9, 7) == wi::ROUTE_OLD_ROAD);
    for (std::int32_t x = 5; x <= 8; ++x) {
        CHECK(px(x, 7) == black);
    }
    CHECK(px(4, 6) == wi::ROUTE_OLD_ROAD_EDGE);
    CHECK(px(1, 7) == wi::ROUTE_OLD_ROAD);
    CHECK(px(10, 7) == wi::ROUTE_OLD_ROAD);       // p 9
    CHECK(px(11, 7) == wi::ROUTE_OLD_ROAD_EDGE);  // p 10, a gap cased by its neighbour
    CHECK(px(12, 7) == black);                    // p 11, a gap
    // old roads off: nothing
    std::fill(rgb.begin(), rgb.end(), std::uint8_t{0});
    wi::MarkerOptions no_old;
    no_old.old_roads = false;
    wi::draw_routes(rgb, N, N, 1U, old, water8, 20, no_old);
    CHECK(std::all_of(rgb.begin(), rgb.end(), [](std::uint8_t v) { return v == 0U; }));
}

TEST_CASE("p6-06a engineer: ferry dash cells of 15.2") {
    const auto dashes = [](std::size_t m) {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < m; ++i) {
            if (wi::ferry_dash_cell(i, m)) {
                out.push_back(i);
            }
        }
        return out;
    };
    using V = std::vector<std::size_t>;
    CHECK(dashes(1) == V{0});
    CHECK(dashes(2) == V{0});
    CHECK(dashes(3) == V{0});
    CHECK(dashes(5) == V{0, 4});
    CHECK(dashes(9) == V{0, 1, 7, 8});
    CHECK(dashes(12) == V{0, 1, 10, 11});
    CHECK(dashes(14) == V{0, 1, 6, 7, 12, 13});
    CHECK(!wi::ferry_dash_cell(3, 3));
    for (std::size_t m = 8; m <= 200; ++m) {
        const V d = dashes(m);
        REQUIRE(d.size() == 2U * ((m + 4U) / 6U));
        CHECK(d.front() == 0U);
        CHECK(d.back() == m - 1U);
        for (std::size_t j = 2; j < d.size(); j += 2) {
            CHECK(d[j] - d[j - 1] >= 5U);  // gaps of at least 4 cells
        }
    }
}

namespace {

constexpr std::int32_t M = 32;

wi::LandMarkRow mark(std::int64_t id, int kind, std::int64_t x, std::int64_t y, std::int32_t radius, std::int64_t year) {
    wi::LandMarkRow r;
    r.id = id;
    r.kind = kind;
    r.region = 1;
    r.x = x;
    r.y = y;
    r.radius = radius;
    r.year = year;
    return r;
}

std::size_t cell(std::int64_t x, std::int64_t y) {
    return static_cast<std::size_t>(y * M + x);
}

wi::Rgb mix(wi::Rgb c, wi::Rgb t, std::uint32_t a) {
    const auto f = [a](std::uint8_t u, std::uint8_t v) {
        return static_cast<std::uint8_t>((std::uint32_t{u} * (16U - a) + std::uint32_t{v} * a + 8U) / 16U);
    };
    return wi::Rgb{f(c.r, t.r), f(c.g, t.g), f(c.b, t.b)};
}

}  // namespace

TEST_CASE("p6-06a engineer: shown_land_marks and land_mark_pixel, hand cases of 15.6") {
    const std::vector<std::uint16_t> land(static_cast<std::size_t>(M) * M, 1U);
    // (a) radius 2 at (10, 10)
    {
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows({mark(1, 1, 10, 10, 2, 100)}, land, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, land, M, M, 200);
        std::vector<std::pair<int, int>> rings, fills;
        for (int y = 0; y < M; ++y) {
            for (int x = 0; x < M; ++x) {
                if (s.id[cell(x, y)] == 1) {
                    (s.ring[cell(x, y)] != 0U ? rings : fills).emplace_back(x, y);
                } else {
                    CHECK(s.ring[cell(x, y)] == 0U);
                }
            }
        }
        const std::vector<std::pair<int, int>> want_rings = {{10, 8}, {9, 9}, {11, 9}, {8, 10}, {12, 10},
                                                             {9, 11}, {11, 11}, {10, 12}};
        const std::vector<std::pair<int, int>> want_fills = {{10, 9}, {9, 10}, {10, 10}, {11, 10}, {10, 11}};
        CHECK(rings == want_rings);
        CHECK(fills == want_fills);
        // draw_land_marks paints land_mark_pixel on both
        const wi::Rgb base{100, 150, 100};
        std::vector<std::uint8_t> rgb(static_cast<std::size_t>(M) * M * 3U);
        for (std::size_t i = 0; i < rgb.size(); i += 3U) {
            rgb[i] = base.r;
            rgb[i + 1U] = base.g;
            rgb[i + 2U] = base.b;
        }
        wi::draw_land_marks(rgb, M, M, 1U, ix, land, 200, wi::MarkerOptions{});
        const auto px = [&](int x, int y) {
            const std::size_t i = cell(x, y) * 3U;
            return wi::Rgb{rgb[i], rgb[i + 1U], rgb[i + 2U]};
        };
        CHECK(px(10, 10) == mix(base, wi::MARK_COLOUR_BATTLEFIELD, 8U));
        CHECK(px(8, 10) == wi::land_mark_pixel(base, 1, false, true));
        CHECK(px(7, 10) == base);
    }
    // (b) radius 12: ring = covered cells with an uncovered 4-neighbour
    {
        const wi::LandMarkRow r = mark(1, 4, 15, 16, 12, 100);
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows({r}, land, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, land, M, M, 200);
        const auto in = [](int x, int y) { return (x - 15) * (x - 15) + (y - 16) * (y - 16) <= 144; };
        int want = 0, got = 0;
        for (int y = 0; y < M; ++y) {
            for (int x = 0; x < M; ++x) {
                const bool ring = in(x, y) && (!in(x + 1, y) || !in(x - 1, y) || !in(x, y + 1) || !in(x, y - 1));
                want += ring ? 1 : 0;
                got += s.ring[cell(x, y)];
                CHECK((s.ring[cell(x, y)] != 0U) == ring);
            }
        }
        CHECK(got == want);
        CHECK(got > 40);
    }
    // (c) overlap: priority, then the younger of one kind
    {
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows(
            {mark(1, 5, 14, 10, 4, 100), mark(2, 1, 10, 10, 4, 100), mark(3, 6, 10, 22, 3, 100),
             mark(4, 6, 13, 22, 3, 300)},
            land, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, land, M, M, 400);
        CHECK(s.id[cell(14, 10)] == 2);    // battlefield before ruin
        CHECK(s.ring[cell(14, 10)] == 1U);  // the battlefield's ring crosses the ruin's fill
        CHECK(s.id[cell(10, 10)] == 2);
        CHECK(s.ring[cell(10, 10)] == 0U);  // the ruin's ring (its dx = -4) is cut under the battlefield
        CHECK(s.id[cell(18, 10)] == 1);
        CHECK(s.ring[cell(18, 10)] == 1U);
        CHECK(s.id[cell(11, 22)] == 4);  // the younger raid
        CHECK(s.id[cell(10, 22)] == 4);
        CHECK(s.ring[cell(10, 22)] == 1U);  // mark 4's edge crosses mark 3's centre
        CHECK(s.id[cell(7, 22)] == 3);
        CHECK(s.ring[cell(7, 22)] == 1U);
    }
    // (d) a disc crossing the map's edge: the border is no edge of the mark
    {
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows({mark(1, 2, 1, 10, 4, 100), mark(2, 2, 16, 0, 4, 100)},
                                                                  land, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, land, M, M, 200);
        for (int y = 7; y <= 13; ++y) {
            CHECK(s.id[cell(0, y)] == 1);
            CHECK(s.ring[cell(0, y)] == (y == 7 || y == 13 ? 1U : 0U));
        }
        for (int x = 12; x <= 20; ++x) {
            CHECK(s.ring[cell(x, 0)] == (x == 12 || x == 20 ? 1U : 0U));
        }
    }
    // (e) at a coast (ocean from x = 20): nothing on the ocean, no ring along the shore
    {
        std::vector<std::uint16_t> coast = land;
        for (int y = 0; y < M; ++y) {
            for (int x = 20; x < M; ++x) {
                coast[cell(x, y)] = 0U;
            }
        }
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows({mark(1, 3, 19, 10, 4, 100)}, coast, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, coast, M, M, 200);
        for (int y = 0; y < M; ++y) {
            CHECK(s.id[cell(20, y)] == 0);
            CHECK(s.ring[cell(20, y)] == 0U);
        }
        for (int y = 8; y <= 12; ++y) {
            CHECK(s.ring[cell(19, y)] == 0U);
        }
        CHECK(s.ring[cell(15, 10)] == 1U);
        std::vector<std::uint8_t> rgb(static_cast<std::size_t>(M) * M * 3U, 90U);
        wi::draw_land_marks(rgb, M, M, 1U, ix, coast, 200, wi::MarkerOptions{});
        CHECK(rgb[cell(21, 10) * 3U] == 90U);
        CHECK(rgb[cell(19, 10) * 3U] != 90U);
    }
    // (f) an old mark: fill 4, ring 6
    {
        const wi::Rgb base{200, 200, 200};
        CHECK(wi::land_mark_pixel(base, 1, true, false) == mix(base, wi::MARK_COLOUR_BATTLEFIELD, 4U));
        const wi::Rgb ring6 = mix(base, wi::MARK_COLOUR_BATTLEFIELD, 6U);  // luma 200 -> 140: kept
        CHECK(wi::land_mark_pixel(base, 1, true, true) == ring6);
        CHECK(wi::land_mark_pixel(base, 1, false, true) == mix(base, wi::MARK_COLOUR_BATTLEFIELD, 12U));
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows({mark(1, 1, 10, 10, 3, 100)}, land, M);
        std::vector<std::uint8_t> rgb(static_cast<std::size_t>(M) * M * 3U, 200U);
        wi::draw_land_marks(rgb, M, M, 1U, ix, land, 100 + wi::OLD_RUIN_YEARS, wi::MarkerOptions{});
        CHECK(wi::Rgb{rgb[cell(10, 10) * 3U], rgb[cell(10, 10) * 3U + 1U], rgb[cell(10, 10) * 3U + 2U]} ==
              mix(base, wi::MARK_COLOUR_BATTLEFIELD, 4U));
        CHECK(wi::Rgb{rgb[cell(7, 10) * 3U], rgb[cell(7, 10) * 3U + 1U], rgb[cell(7, 10) * 3U + 2U]} == ring6);
    }
    // (g) the contrast rule both ways
    {
        CHECK(wi::land_mark_pixel(wi::MARK_COLOUR_FAMINE, 3, false, true) == wi::Rgb{85, 75, 30});
        CHECK(wi::land_mark_pixel(wi::MARK_COLOUR_SACKED, 4, false, true) == wi::Rgb{187, 147, 137});
    }
    // (h) radius 1 and a corrupted mark of radius 5: no ring; the corrupted fill 9 (old 5)
    {
        const wi::LandMarkIndex ix =
            wi::LandMarkIndex::from_rows({mark(1, 1, 5, 5, 1, 100), mark(2, 8, 20, 20, 5, 100)}, land, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, land, M, M, 200);
        CHECK(s.id[cell(5, 4)] == 1);
        CHECK(s.id[cell(20, 15)] == 2);
        CHECK(std::all_of(s.ring.begin(), s.ring.end(), [](std::uint8_t v) { return v == 0U; }));
        const wi::Rgb base{200, 180, 150};
        CHECK(wi::MARK_COLOUR_CORRUPTED == wi::Rgb{40, 10, 55});
        CHECK(wi::land_mark_pixel(base, 8, false, false) == mix(base, wi::MARK_COLOUR_CORRUPTED, 9U));
        CHECK(wi::land_mark_pixel(base, 8, true, false) == mix(base, wi::MARK_COLOUR_CORRUPTED, 5U));
    }
    // a region mark: hatch cells only, never a ring
    {
        wi::LandMarkRow r = mark(1, 2, 0, 0, 0, 100);
        const wi::LandMarkIndex ix = wi::LandMarkIndex::from_rows({r}, land, M);
        const wi::ShownLandMarks s = wi::shown_land_marks(ix, land, M, M, 200);
        CHECK(s.id[cell(3, 1)] == 1);
        CHECK(s.id[cell(3, 2)] == 0);
        CHECK(std::all_of(s.ring.begin(), s.ring.end(), [](std::uint8_t v) { return v == 0U; }));
    }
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
