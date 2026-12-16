// P6-06a ferry crossings and mark sizes (docs/specs/p6-06a-ferries-and-mark-sizes.md r1) 6, 7 on shipped worlds
// (`worldgen-tests-ferries-property`): seeds 0 to 9 at 512 with the shipped data. FE1 (no trace-4 row, no road of kinds
// 1 and 2 at trace 0; `roads_by_trace` starts `0/` and ends `/0`), invariant 3 (every M6 mark's strength is its 48's
// dead and its radius rad(raid, dead); every M9 mark's strength is years stood) checked straight from the event and
// settlement tables, independently of the port's intent list, and the stored land_mark table equal to the port's
// (invariant 4 of P6-05 at the 0.50.0 rules). Identity (5) is checked on the roads-sea world of seed 8 at 512 by the
// golden test and on seeds 0 and 1 at 1024 by the slow suite.
//
// Integration only: the shipped data holds ferry_permille and the raid fields, which a 0.49.0 loader refuses.

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "p6_06a_api.hpp"
#include "p6_06a_checks.hpp"

namespace {

using p603_f::I64;

struct Tally {
    I64 worlds = 0, roads = 0, raids = 0, refuges = 0;
    std::map<I64, I64> raid_radius, refuge_radius;
};

void check_marks(const std::string& name, const std::string& path, Tally& tl) {
    CAPTURE(name);
    const p605_f::Tuning t = p605_f::shipped_tuning();
    p605_f::World w = p605_f::load_world(path);
    if (!w.has_stage("marks")) w.stages.push_back("marks");
    const p605_f::Derived dd = p605_f::derive(w, t);
    REQUIRE_MESSAGE(dd.fatal.empty(), dd.fatal);
    REQUIRE(dd.intents.size() == dd.rows.size());
    for (std::size_t i = 0; i < dd.rows.size(); ++i) {
        const p605_f::Intent& in = dd.intents[i];
        const p605_f::Row& r = dd.rows[i];
        if (in.source != 6 && in.source != 9) continue;
        const auto ev = w.events.find(in.event);
        REQUIRE(ev != w.events.end());
        const p605_f::Event& e = ev->second;
        if (in.source == 6) {   // invariant 3, M6
            CHECK(e.kind == 48);
            CHECK(r[8] == e.value("dead"));
            CHECK(r[5] == p605_f::mark_radius(t.at("raid_base"), t.at("raid_unit"), t.at("raid_max"), e.value("dead")));
            CHECK(e.value("dead") >= t.at("raid_min_dead"));
            ++tl.raids;
            ++tl.raid_radius[r[5]];
        } else {   // invariant 3, M9: years stood from the 42's year to its town's ruin or E
            CHECK(e.kind == 42);
            const auto s = w.settlements.find(e.settlement);
            const I64 end = s != w.settlements.end() && s->second.ruined ? *s->second.ruined : w.E;
            CHECK(r[8] == std::max<I64>(1, end - e.year));
            CHECK(r[5] == p605_f::rad(t, "refuge", r[8]));
            ++tl.refuges;
            ++tl.refuge_radius[r[5]];
        }
    }
    // every raid with dead at or above raid_min_dead has its mark (none is lost)
    I64 want = 0;
    for (const auto& [id, e] : w.events) want += (e.kind == 48 && e.value("dead") >= t.at("raid_min_dead")) ? 1 : 0;
    I64 got = 0;
    for (const auto& in : dd.intents) got += in.source == 6 ? 1 : 0;
    CHECK(got == want);
    if (!p606aapi::live()) return;
    REQUIRE(w.stored.has_value());
    CHECK(*w.stored == dd.rows);
    CHECK(p605_f::land_mark_tables_problem(w, *w.stored, t).empty());
}

void check_roads(const std::string& name, const std::string& path, Tally& tl) {
    CAPTURE(name);
    const p603_f::Inputs w = p603_f::load_world(path, p603api::routes_tuning(p606aapi::shipped()));
    REQUIRE(w.stored.has_value());
    for (const p603_f::Row& r : *w.stored) {
        CHECK(r.trace != p603_f::TRACE_FERRY);   // FE1
        if (r.kind == 1 || r.kind == 2) {
            CHECK(r.trace != 0);   // FE1: no tier-0 road
            ++tl.roads;
        }
    }
    if (!p606aapi::live()) return;
    CHECK(w.ferry_limit == p606aapi::FERRY_SHIPPED);
    CHECK(p603_f::road_table_problem(w, *w.stored).empty());
    const auto lines = p603_f::routes_lines(w, *w.stored, std::stoll(w.meta.at("routes.trails_untraced")));
    bool seen = false;
    for (const std::string& l : lines) {
        if (l.rfind("roads_by_trace = ", 0) != 0) continue;
        seen = true;
        CHECK(l.rfind("roads_by_trace = 0/", 0) == 0);
        CHECK(l.size() >= 2);
        CHECK(l.substr(l.size() - 2) == "/0");
        CHECK(std::count(l.begin(), l.end(), '/') == 4);
    }
    CHECK(seen);
    for (const std::string& l : lines) {
        if (l.rfind("ferries = ", 0) == 0) CHECK(l == "ferries = 0");
        if (l.rfind("ferry_cells = ", 0) == 0) CHECK(l == "ferry_cells = 0");
    }
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-06a 6, 7 FE1, invariant 3: shipped seeds 0 to 9 at 512") {
    P606A_REQUIRE_INTEGRATED();
    Tally tl;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-512";
        const std::string path = p606aapi::generated(seed, 512, p606aapi::shipped(), name);
        check_roads(name, path, tl);
        check_marks(name, path, tl);
        ++tl.worlds;
    }
    std::string rr, fr;
    for (const auto& [r, n] : tl.raid_radius) rr += " " + std::to_string(r) + ":" + std::to_string(n);
    for (const auto& [r, n] : tl.refuge_radius) fr += " " + std::to_string(r) + ":" + std::to_string(n);
    MESSAGE(tl.worlds << " worlds, " << tl.roads << " roads, " << tl.raids << " raid marks (radius:count" << rr << "), " << tl.refuges
                      << " refuge marks (" << fr << ")");
    CHECK(tl.roads > 0);
}

TEST_CASE("P6-06a 2.10: the roads-sea world (shipped derive data, ferry on) writes meta 4000 and no ferry") {
    P606A_REQUIRE_INTEGRATED();
    const std::string path = p606aapi::generated(8, 512, p606aapi::sea_content(), "roads-sea-8-512");
    const p603_f::Inputs w = p603_f::load_world(path, p603api::routes_tuning(p606aapi::sea_content()));
    REQUIRE(w.stored.has_value());
    CHECK(w.meta.at(p606aapi::FERRY_META_KEY) == std::to_string(p606aapi::FERRY_SHIPPED));
    for (const p603_f::Row& r : *w.stored) CHECK(r.trace != p603_f::TRACE_FERRY);
}

}  // TEST_SUITE
