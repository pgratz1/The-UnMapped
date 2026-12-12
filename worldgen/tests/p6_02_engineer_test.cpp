// The generator engineer's smoke checks of P6-02 (the independent tests are
// the test writer's): the shipped tuning loads, the catalogue rows of kinds
// 142 to 148, a generated 512 world read by both history readers with its
// roads in the timeline, and the link drawing of 14.4.

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/history/roads.hpp"
#include "worldgen/inspect/markers.hpp"

namespace {

using namespace tltest;

}  // namespace

TEST_CASE("p6-02 engineer: the shipped tuning") {
    const wh::RoadsTuning t = wh::roads_tuning_from(shipped());
    CHECK(t.enabled == 1);
    CHECK(t.roads_max >= 1);
    CHECK(t.gate_floor_permille == 200);
}

TEST_CASE("p6-02 engineer: the catalogue rows of kinds 142 to 148") {
    const wh::EventCatalogue c = wh::event_catalogue(shipped());
    const std::array<const char*, 7> keys = {"road_built", "pass_improved",    "harbour_built", "voyage",
                                             "landfall",   "sea_route_opened", "road_abandoned"};
    std::int64_t id = 142;
    for (const char* k : keys) {
        const wh::KindDef* d = c.find(k);
        REQUIRE_MESSAGE(d != nullptr, k);
        CHECK(d->id == id);
        CHECK(d->caused);
        ++id;
    }
    CHECK(c.find("battle")->value_seq("landing") == 4);
    CHECK(c.find("battle")->value_seq("gate") == 5);
    CHECK(c.find("allied_battle")->value_seq("gate") == 6);
    CHECK(c.find("battle_led")->value_seq("gate") == 6);
}

TEST_CASE("p6-02 engineer: a 512 world with roads, both readers and the timeline") {
    WorldSpec spec;
    spec.name = "p602-engineer-s0-512";
    spec.seed = 0;
    const std::string path = world(spec);
    const db::WorldReader r = open_reader(path);
    const wh::LoadedHistory h = load(r);  // read_history_tables (R1 to R13), HistoryView::load and the timeline
    const std::int64_t last = h.timeline.end_year() - 1;
    std::int64_t roads = 0;
    for (const db::RelationRow& x : h.tables.relations) {
        roads += x.kind == "road" ? 1 : 0;
    }
    CHECK(roads >= 1);
    for (const wh::RoadLink& l : h.timeline.roads_at(last)) {
        CHECK((l.way == 1 || l.way == 2));
        if (l.way == 1) {
            CHECK(l.regions.size() >= 2U);
            CHECK(h.timeline.border_built_at(l.regions[0], l.regions[1], last));
        }
    }
}

TEST_CASE("p6-02 engineer: draw_road_links") {
    std::vector<std::uint8_t> rgb(3U * 8U * 8U, 0);
    const std::vector<wi::RoadLinkMarker> links = {wi::RoadLinkMarker{1, 1, {{0, 0}, {4, 2}}},
                                                   wi::RoadLinkMarker{2, 2, {{0, 7}, {7, 7}}}};
    wi::draw_road_links(rgb, 8, 8, 1, links);
    const auto at = [&](std::size_t x, std::size_t y) { return rgb[(y * 8U + x) * 3U]; };
    CHECK(at(0, 0) == wi::MARKER_ROAD.r);
    CHECK(at(4, 2) == wi::MARKER_ROAD.r);
    CHECK(at(1, 1) == wi::MARKER_ROAD.r);  // the tie at x = 1 steps toward +y
    CHECK(at(0, 7) == wi::MARKER_SEA_ROUTE.r);
    CHECK(at(1, 7) == 0);  // every other pixel
    CHECK(at(2, 7) == wi::MARKER_SEA_ROUTE.r);
}
