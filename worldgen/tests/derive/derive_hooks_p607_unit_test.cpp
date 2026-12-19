// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2) 18.1 item 2, CTest entry
// `worldgen-tests-hooks-unit`: the hand-made grids of worldgen/tests/data/hooks/grids.txt (every template with a case
// true and one false per condition of 6.2, T18's (a) to (g) and each row of 6.3, R1 to R3 and S1 to S4, the floor steps
// and both shortfalls, the variety step, the switches; the grid `fate` for settlement_fate and ruin_site_of) and
// check_place_world with each table out of key order.
//
// Runs now: the golden's grid lines (written by the reference) against the hand-worked `expect` lines, the fate lines
// against the `expectfate` lines, and the coverage the spec asks for. After integration: the stage's derive_chronicles
// and derive_hooks on each grid against the golden's lines (a chronicle line without the reference's rule word), and
// places.hpp's additions.

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "p6_07_api.hpp"

namespace {

// The golden's grid lines as the stage writes them: a chronicle line without its trailing ` rule <word>`.
std::vector<std::string> engine_form(const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& l : lines) {
        const auto at = l.rfind(" rule ");
        out.push_back(l.rfind("chronicle ", 0) == 0 && at != std::string::npos ? l.substr(0, at) : l);
    }
    return out;
}

}  // namespace

TEST_SUITE("hooks") {

TEST_CASE("P6-07 18.1 item 2: the golden's grid lines are the hand-worked expect lines") {
    const auto expects = p607_f::grid_expects();
    const auto names = p607_f::grid_names();
    REQUIRE(names.size() == expects.size());
    for (const std::string& name : names) {
        CAPTURE(name);
        if (name == "fate") continue;
        CHECK(p607_f::grid_results(name) == expects.at(name));
        CHECK_FALSE(expects.at(name).empty());
    }
    std::vector<std::string> fates;
    for (const auto& [g, ls] : p607_f::grid_expects("expectfate")) fates.insert(fates.end(), ls.begin(), ls.end());
    CHECK(p607_f::fate_results() == fates);
    CHECK_FALSE(fates.empty());
    // the six place messages of 10.1
    std::vector<std::string> pm;
    for (const char* t : {"settlement", "civilization", "event", "event_participant", "site", "derived_site"}) {
        pm.push_back("place_message " + std::string(t) + " places: " + t + " rows are not in key order");
    }
    CHECK(p607_f::with_prefix(p607_f::golden(), "place_message ") == pm);
}

TEST_CASE("P6-07 18.1 item 2: every case the spec names has a grid, and every template and rule appears") {
    const auto names = p607_f::grid_names();
    const std::set<std::string> have(names.begin(), names.end());
    for (const char* g : {"t16-edge", "t18-a", "t18-b-edge", "t18-b-old", "t18-c", "t18-d-defender", "t18-superseded", "t18-join", "t18-e-after",
                          "t18-f-ally", "t18-f-vassal", "t18-g-overlord", "t18-dup", "t18-cap", "t11-nodeed", "t11-expel", "t11-suppress", "t11-exile",
                          "t11-tyranny", "t20-dead", "t23-g1", "t23-g3", "t23-fallback", "t24-dead", "t25-tie", "t25-pointed", "t16-rank",
                          "annals-sacked", "annals-conquered", "t12-nohost", "r1", "floor", "floor-short", "floor-regular", "floor-met", "floor-off",
                          "fate"}) {
        CHECK_MESSAGE(have.count(g) == 1U, "no grid " << g);
    }
    std::set<int> templ;
    std::set<std::string> rules;
    bool fallback = false, floor = false;
    for (const std::string& name : names) {
        for (const std::string& l : p607_f::grid_results(name)) {
            const auto t = p607_f::tokens(l);
            if (t[0] == "hook") {
                templ.insert(std::stoi(t[1].substr(1)));
                fallback = fallback || l.find(" fb1 ") != std::string::npos;
                floor = floor || l.find(" fl1 ") != std::string::npos;
            } else if (t[0] == "chronicle") {
                rules.insert(t.back());
            }
        }
    }
    for (int n = 1; n <= p607_f::TEMPLATE_COUNT; ++n) CHECK_MESSAGE(templ.count(n) == 1U, "no grid writes T" << n);
    // Annals use S3 and S4 only (L-H7: never plundered); S1 and S2 are covered by the grid fate (10.2).
    for (const char* r : {"S3", "S4", "R1", "R2", "R3F1", "R3F2", "R3F4"}) CHECK_MESSAGE(rules.count(r) == 1U, "no grid writes a chronicle by " << r);
    CHECK(fallback);
    CHECK(floor);
}

TEST_CASE("P6-07 4 to 7: derive_chronicles and derive_hooks on each grid give the golden's lines") {
    P607_REQUIRE_INTEGRATED();
    for (const std::string& name : p607_f::grid_names()) {
        if (name == "fate") continue;
        CAPTURE(name);
        const auto got = p607api::engine_grid_lines(name);
        REQUIRE(got.has_value());
        CHECK(*got == engine_form(p607_f::grid_results(name)));
    }
}

TEST_CASE("P6-07 10: settlement_fate and ruin_site_of on the grid fate; check_place_world with each table out of order") {
    P607_REQUIRE_INTEGRATED();
    const auto got = p607api::engine_fate_lines();
    REQUIRE(got.has_value());
    CHECK(*got == p607_f::fate_results());
    for (const std::string& l : p607_f::with_prefix(p607_f::golden(), "place_message ")) {
        const auto t = p607_f::tokens(l);
        CAPTURE(t[1]);
        CHECK(p607api::engine_place_message(t[1]) == l.substr(("place_message " + t[1] + " ").size()));
    }
}

}  // TEST_SUITE
