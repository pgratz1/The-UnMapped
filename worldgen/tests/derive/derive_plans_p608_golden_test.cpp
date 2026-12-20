// P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r3a), 27.1 `worldgen-tests-plans-golden` and 27.3: the
// stored plans of the golden cases against worldgen/tests/golden/p6-08-plans.txt, written by the test writer's reference
// (worldgen/tests/reference/p6_08_plans_reference.py golden) from the spec alone on 0.53.0 input worlds. For each case:
// the counts, the three table hashes (the `hash --detail` convention), the four `plans.*` counters, the `[plans]` lines of
// report v13, one hash per plan over its parts, and every `site_plan` row. The 1024 cases are in the slow suite
// `plans-slow`, with the identity of every 0.53.0 table and layer (p6-08-identity.txt). The hand grids' fact lines are
// compared when the grid seam of p6_08_api_impl.hpp is bound.

#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08_api.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using namespace p608_f;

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

// The golden lines of one case, recomputed from the stored world.
std::vector<std::string> stored_lines(const std::string& name, const std::string& path) {
    const World w = load_world(path);
    const std::string c = "case " + name + " ";
    std::vector<std::string> out = {c + "plans " + d(static_cast<I64>(w.plan_rows.size())) + " parts " + d(static_cast<I64>(w.part_rows.size())),
                                    c + "table plan_kit " + table_hash(w.kit_rows, 20), c + "table site_plan " + table_hash(w.plan_rows, 20),
                                    c + "table plan_part " + table_hash(w.part_rows, 8)};
    for (const char* k : {"plans.empty", "plans.floor_applied", "plans.landmarks_unplaced", "plans.rays_cut"}) {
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
    const std::vector<std::string> want = golden_with("case " + name + " ");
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

TEST_CASE("P6-08 27.3: plans-small seeds 0 to 4 at 512 are the golden's") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        check_case("plans-small-" + std::to_string(seed) + "-512", p608api::generated(seed, 512, p608api::plans_content("small"), "small-" + std::to_string(seed)));
    }
}

TEST_CASE("P6-08 27.3, 27.4: plans-crowd, plans-nowall and plans-r2 seed 0 and plans-ferry seed 251 at 512 are the golden's") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    check_case("plans-crowd-0-512", p608api::generated(0, 512, p608api::plans_content("crowd"), "crowd-0"));
    check_case("plans-nowall-0-512", p608api::generated(0, 512, p608api::plans_content("nowall"), "nowall-0"));
    check_case("plans-ferry-251-512", p608api::generated(251, 512, p608api::plans_content("ferry"), "ferry-251"));
    check_case("plans-r2-0-512", p608api::generated(0, 512, p608api::plans_content("r2"), "r2-0"));
    // the fixtures do what 27.4 asks of them
    CHECK(golden_with("case plans-nowall-0-512 meta plans.floor_applied ") == std::vector<std::string>{"case plans-nowall-0-512 meta plans.floor_applied 1"});
    CHECK(golden_with("case plans-r2-0-512 field_gates = ") == std::vector<std::string>{"case plans-r2-0-512 field_gates = 0"});
    CHECK(golden_with("case plans-r2-0-512 lanes = ") == std::vector<std::string>{"case plans-r2-0-512 lanes = 0"});
    CHECK(golden_with("case plans-ferry-251-512 landings = ") == std::vector<std::string>{"case plans-ferry-251-512 landings = 1"});
}

TEST_CASE("P6-08 27.3: the engine's fact lines of the hand grids are the golden's") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    std::vector<std::string> names;
    for (const std::string& l : golden_with("grid ")) {
        const std::string n = l.substr(5, l.find(' ', 5) - 5);
        if (names.empty() || names.back() != n) names.push_back(n);
    }
    REQUIRE(names.size() == 24U);
    for (const std::string& n : names) {
        CAPTURE(n);
        const auto got = p608api::engine_grid_lines(n);
        if (!got) {
            MESSAGE("no grid seam bound in p6_08_api_impl.hpp: the hand grids are checked by the reference only");
            return;
        }
        CHECK(*got == golden_with("grid " + n + " "));
    }
}

}  // TEST_SUITE

TEST_SUITE("plans-slow" * doctest::skip()) {

TEST_CASE("P6-08 27.3 (slow): shipped seeds 0 and 1 at 1024 are the golden's") {
    P608_RETIRED_AT_055();
    // The identity of every 0.53.0 table and layer and of both history reports (24 invariant 7, PN2) is checked by
    // cli_plans_test.cpp, which runs `hash --detail` and `report --history` on the same worlds.
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        check_case(name, p608api::generated(seed, 1024, p608api::shipped(), name));
    }
}

TEST_CASE("P6-08 27.1 (slow): seed 3 at 2048 meets the invariants of 24") {
    P608A_REQUIRE_INTEGRATED();
    const std::string path = p608api::generated(3, 2048, p608api::shipped(), "shipped-3-2048", 4);
    const World w = load_world(path);
    // At 0.56.0 P6-08's invariant scan with P6-08's rules is superseded, as in p6_08_property_common.hpp: invariant 5
    // must test an access lane (use 6, B-22) and a warren arc (use 7, P6-08b 10.3 step 3 "plot-clear (P6-08 9.4)", C-11)
    // like lanes, and invariant 4 must take the build ring of the court by population and the below square (P6-08b 10.2
    // (a) to (c)). The P6-08c scan with those rules, rules_c(), runs on this same world in
    // `P6-08c 25.6 (slow): seed 3 at 2048 meets invariants 1 to 26 and verify passes`.
    if (p608api::retired_056()) {
        MESSAGE("P6-08 invariant scan superseded at 0.56.0 by the P6-08c tests: not checked");
    } else {
        const Scan s = scan_invariants(w, shipped_tuning());
        CHECK(s.hard.empty());
        for (std::size_t i = 0; i < std::min<std::size_t>(s.hard.size(), 10); ++i) MESSAGE(s.hard[i]);
    }
    CHECK(p608api::index_problem(path).empty());
}

}  // TEST_SUITE
