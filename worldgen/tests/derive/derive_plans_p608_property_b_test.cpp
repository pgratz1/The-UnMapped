// P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r3a), 27.1 `worldgen-tests-plans-property-a` and `-b`:
// shipped seeds 0 to 9 at 512 (seeds 0 to 4 in the suite of part a, 5 to 9 in part b) and the fixtures of 27.4: the
// invariants of 24 with the port's independent scans (p608_f::scan_invariants: one plan per settlement that ever stood,
// separation of neighbours' footprints, nothing built on open water or on a river without a bridge, walls on dry ground,
// every built point inside its footprint, plots on no reserved cell and never overlapping), the reader's verdict, and
// thread counts 1 and 4 giving the same three tables. The scans use the tolerances of spec r3a (2: near, 1.5 m; 24
// invariant 3: a sample fails only when none of its eight neighbours passes) and check invariants 8 and 9.

#include <doctest/doctest.h>

#include "p6_08_property_common.hpp"

using namespace p608prop;

TEST_SUITE("derive") {

TEST_CASE("P6-08 24 (part b): shipped seeds 5 to 9 at 512 and the fixtures meet the invariants; seed 5 at 1 and 4 threads") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        check_world(tag, p608api::generated(seed, 512, p608api::shipped(), tag), shipped_tuning());
    }
    check_threads(5, "shipped-5");
    check_world("plans-crowd-0", p608api::generated(0, 512, p608api::plans_content("crowd"), "crowd-0"), p608api::fixture_tuning("crowd"));
    check_world("plans-nowall-0", p608api::generated(0, 512, p608api::plans_content("nowall"), "nowall-0"), p608api::fixture_tuning("nowall"));
    check_world("plans-ferry-251", p608api::generated(251, 512, p608api::plans_content("ferry"), "ferry-251"), shipped_tuning());
    // F1: with no kit walled, the floor walls exactly one plan
    const World nw = load_world(p608api::generated(0, 512, p608api::plans_content("nowall"), "nowall-0"));
    CHECK(nw.meta.at("plans.floor_applied") == "1");
    I64 walled = 0;
    for (const auto& r : nw.plan_rows) walled += r[13].integer;
    CHECK(walled == 1);
    // the ferry fixture has a landing stage (kind 10; notes R-17, R-18)
    const World fw = load_world(p608api::generated(251, 512, p608api::plans_content("ferry"), "ferry-251"));
    I64 landings = 0;
    for (const Part& p : fw.parts) landings += p.kind == 10;
    CHECK(landings >= 1);
}

}  // TEST_SUITE
