// P6-08b richer race kits [B] (docs/specs/p6-08b-richer-race-kits.md r1), 25.1 `worldgen-tests-plans-p608b-golden` and
// 25.3: the stored plans of the golden cases against worldgen/tests/golden/p6-08b-plans.txt, written by the test writer's
// reference (p6_08_plans_reference.py --055 golden) from the spec alone on 0.54.0 input worlds. For each case: the counts,
// the three table hashes (`hash --detail` convention; plan_kit with 24 columns), the nine `plans.*` counters, the `[plans]`
// lines of report v14, one hash per plan over its parts, and every `site_plan` row. plans-054 must also equal 0.54.0's
// site_plan and plan_part (25.4; the P6-08 golden's plans-small-0-512 lines). The 1024 cases and seed 3 at 2048 are in the
// slow suite `plans-p608b-slow`. The hand grids' fact lines are compared when the grid seam of p6_08b_api_impl.hpp is
// bound.

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08b_api.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using namespace p608b_f;

std::string row_text(const std::vector<Cell>& r) {
    std::string s;
    for (std::size_t i = 0; i < r.size(); ++i) s += (i ? " " : "") + d(r[i].integer);
    return s;
}
std::vector<std::string> plans_section(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE_MESSAGE(rep.ok(), "build_report: " << rep.error().message);
    std::istringstream in(rep.value());
    std::vector<std::string> out;
    std::string l;
    bool on = false;
    while (std::getline(in, l)) {
        if (!l.empty() && l[0] == '[') on = l == "[plans]";
        else if (on && !l.empty()) out.push_back(l);
    }
    return out;
}
std::vector<std::string> stored_lines(const std::string& name, const std::string& path) {
    const World w = load_world(path);
    const std::string c = "case " + name + " ";
    std::vector<std::string> out = {c + "plans " + d(static_cast<I64>(w.plan_rows.size())) + " parts " + d(static_cast<I64>(w.part_rows.size())),
                                    c + "table plan_kit " + table_hash(w.kit_rows, 24), c + "table site_plan " + table_hash(w.plan_rows, 20),
                                    c + "table plan_part " + table_hash(w.part_rows, 8)};
    std::vector<std::string> keys;
    for (const std::string& k : counters()) keys.push_back("plans." + k);
    std::sort(keys.begin(), keys.end());
    for (const std::string& k : keys) {
        const auto it = w.meta.find(k);
        out.push_back(c + "meta " + k + " " + (it == w.meta.end() ? std::string("absent") : it->second));
    }
    for (const std::string& l : plans_section(path)) out.push_back(c + l);
    for (const auto& r : w.plan_rows) {
        std::vector<std::vector<Cell>> mine;
        for (const auto& p : w.part_rows) {
            if (p[0].integer == r[0].integer) mine.push_back(p);
        }
        out.push_back(c + "plan " + d(r[0].integer) + " s" + d(r[2].integer) + " " + table_hash(mine, 8));
    }
    for (const auto& r : w.plan_rows) out.push_back(c + "row " + row_text(r));
    return out;
}
void check_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    std::vector<std::string> want;
    for (const std::string& l : golden_b("case " + name + " ")) {
        if (l.find(" equals_054 ") == std::string::npos) want.push_back(l);
    }
    REQUIRE_FALSE(want.empty());
    const std::vector<std::string> got = stored_lines(name, path);
    CHECK(got.size() == want.size());
    std::size_t bad = 0;
    for (std::size_t i = 0; i < std::min(got.size(), want.size()) && bad < 12; ++i) {
        if (got[i] != want[i]) {
            ++bad;
            FAIL_CHECK("line " << i << "\n  engine: " << got[i] << "\n  golden: " << want[i]);
        }
    }
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08b 25.3 (golden file): every case has its lines, plans-054 equals 0.54.0, the hand grids are present") {
    for (const char* n : {"plans-small-0-512", "plans-small-1-512", "plans-small-2-512", "plans-small-3-512", "plans-small-4-512", "shipped-0-1024",
                          "shipped-1-1024", "plans-054-0-512", "plans-frontage-off-0-512", "plans-floor-0-512", "plans-sliver-1-512", "plans-ferry-251-512"}) {
        CAPTURE(n);
        CHECK(golden_b(std::string("case ") + n + " table plan_part ").size() == 1U);
        CHECK(golden_b(std::string("case ") + n + " lots_p50_town = ").size() == 1U);
    }
    CHECK(golden_b("case plans-054-0-512 equals_054 ") == std::vector<std::string>{"case plans-054-0-512 equals_054 site_plan 1 plan_part 1"});
    // the 054 case's two tables are P6-08's plans-small-0-512 (the same 0.54.0 input world and content)
    for (const char* t : {"site_plan", "plan_part"}) {
        const auto a = golden_b(std::string("case plans-054-0-512 table ") + t + " ");
        const auto b = p608_f::golden_with(std::string("case plans-small-0-512 table ") + t + " ");
        REQUIRE(a.size() == 1U);
        REQUIRE(b.size() == 1U);
        CHECK(a[0].substr(a[0].rfind(' ')) == b[0].substr(b[0].rfind(' ')));
    }
    std::vector<std::string> names;
    for (const std::string& l : golden_b("grid ")) {
        const std::string n = l.substr(5, l.find(' ', 5) - 5);
        if (names.empty() || names.back() != n) names.push_back(n);
    }
    CHECK(names == std::vector<std::string>{"b_field_gate_32", "b_field_gate_16", "b_temple_front_lots", "b_lot_run_max", "b_seat_cut", "b_dwarf_halls"});
}

TEST_CASE("P6-08b 25.3: plans-small seeds 0 to 4 at 512 are the golden's") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed)
        check_case("plans-small-" + std::to_string(seed) + "-512", p608bapi::generated(seed, 512, p608bapi::plans_content("small"), "small-" + std::to_string(seed)));
}

TEST_CASE("P6-08b 25.3, 25.4: plans-054, -frontage-off, -floor seed 0, plans-sliver seed 1 and plans-ferry seed 251 at 512 are the golden's") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    const std::string p054 = p608bapi::generated(0, 512, p608bapi::plans_content("054"), "054-0");
    check_case("plans-054-0-512", p054);
    {   // 25.4: site_plan and plan_part byte for byte 0.54.0's
        const World w = load_world(p054);
        CHECK(("case plans-small-0-512 table site_plan " + table_hash(w.plan_rows, 20)) == p608_f::golden_with("case plans-small-0-512 table site_plan ").at(0));
        CHECK(("case plans-small-0-512 table plan_part " + table_hash(w.part_rows, 8)) == p608_f::golden_with("case plans-small-0-512 table plan_part ").at(0));
    }
    check_case("plans-frontage-off-0-512", p608bapi::generated(0, 512, p608bapi::plans_content("frontage-off"), "frontage-off-0"));
    check_case("plans-floor-0-512", p608bapi::generated(0, 512, p608bapi::plans_content("floor"), "floor-0"));
    check_case("plans-sliver-1-512", p608bapi::generated(1, 512, p608bapi::plans_content("sliver"), "sliver-1"));
    check_case("plans-ferry-251-512", p608bapi::generated(251, 512, p608bapi::plans_content("ferry"), "ferry-251"));
}

TEST_CASE("P6-08b 25.3: the engine's fact lines of the hand grids are the golden's") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    std::vector<std::string> names;
    for (const std::string& l : golden_b("grid ")) {
        const std::string n = l.substr(5, l.find(' ', 5) - 5);
        if (names.empty() || names.back() != n) names.push_back(n);
    }
    for (const std::string& n : names) {
        CAPTURE(n);
        const auto got = p608bapi::engine_grid_lines(n);
        if (!got) {
            MESSAGE("no grid seam bound in p6_08b_api_impl.hpp: the hand grids are checked by the reference only");
            return;
        }
        CHECK(*got == golden_b("grid " + n + " "));
    }
}

}  // TEST_SUITE

TEST_SUITE("plans-p608b-slow" * doctest::skip()) {

TEST_CASE("P6-08b 25.3 (slow): shipped seeds 0 and 1 at 1024 are the golden's") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    // The identity of every non-plan table, layer and both history reports against 0.54.0 (p6-08b-identity.txt) is
    // checked by cli_plans_p608b_test.cpp on the same worlds.
    P608B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        check_case(name, p608bapi::generated(seed, 1024, p608api::shipped(), name));
    }
}

TEST_CASE("P6-08b 25.1 (slow): seed 3 at 2048 meets invariants 1 to 15") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    const std::string path = p608bapi::generated(3, 2048, p608api::shipped(), "shipped-3-2048", 4);
    const World w = load_world(path);
    const Scan s = scan_invariants(w, tuning_of_meta(w), rules_of(w));
    CHECK(s.hard.empty());
    for (std::size_t i = 0; i < std::min<std::size_t>(s.hard.size(), 10); ++i) MESSAGE(s.hard[i]);
    const Scan055 b = scan_invariants_055(w, tuning_of_meta(w));
    CHECK(b.hard.empty());
    for (std::size_t i = 0; i < std::min<std::size_t>(b.hard.size(), 10); ++i) MESSAGE(b.hard[i]);
    CHECK(p608api::index_problem(path).empty());
}

}  // TEST_SUITE
