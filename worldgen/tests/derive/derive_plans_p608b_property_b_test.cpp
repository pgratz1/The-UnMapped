// P6-08b richer race kits [B] (docs/specs/p6-08b-richer-race-kits.md r1), 25.1 `worldgen-tests-plans-p608b-property-b`:
// shipped seeds 5 to 9 at 512 and the fixtures of 25.4 (plans-054 seed 0 held to P6-08's invariants only, plans-frontage-off
// seed 0, plans-floor seed 0, plans-sliver seed 1, the ferry root seed 251) meet the invariants as in part a; seed 5 gives
// the same tables at 1 and 4 threads. With frontage 0, invariants 10, 11 and 14 do not bind (B-21).

#include <doctest/doctest.h>

#include "p6_08b_property_common.hpp"

using namespace p608bprop;

TEST_SUITE("derive") {

TEST_CASE("P6-08b 22 (part b): shipped seeds 5 to 9 at 512 meet invariants 1 to 15; seed 5 is the same at 1 and 4 threads") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        check_world(tag, p608bapi::generated(seed, 512, p608api::shipped(), tag));
    }
    check_threads(5, "shipped-5");
}

TEST_CASE("P6-08b 22, 25.4 (part b): the fixtures meet their invariants") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    check_world("plans-054-0", p608bapi::generated(0, 512, p608bapi::plans_content("054"), "054-0"), false);
    check_world("plans-frontage-off-0", p608bapi::generated(0, 512, p608bapi::plans_content("frontage-off"), "frontage-off-0"));
    check_world("plans-floor-0", p608bapi::generated(0, 512, p608bapi::plans_content("floor"), "floor-0"));
    const std::string sl = p608bapi::generated(1, 512, p608bapi::plans_content("sliver"), "sliver-1");
    check_world("plans-sliver-1", sl);
    CHECK(load_world(sl).meta.at("plans.recentred") != "0");
    check_world("plans-ferry-251", p608bapi::generated(251, 512, p608bapi::plans_content("ferry"), "ferry-251"));
}

}  // TEST_SUITE
