// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-property-b` and 19.2 item 13:
// roads-small seeds 5 to 9 at 512 and the roads-sea fixture (19.4) on seeds 0 to 2, with the witnesses of 19.4 over
// both parts' seeds reported. Every case starts with P602_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "p6_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P6-02 16, 19.2 item 13: roads-small on seeds 5 to 9 at 512") {
    P602_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        const auto W = p602_prop::check_world(p602api::generated(seed, 512, p602api::small_content(), "small"),
                                              p602api::small_content(), "roads-small", "roads-small seed " + std::to_string(seed),
                                              false);
        for (const std::string& x : p602_prop::witnesses(W)) seen.insert(x);
    }
    MESSAGE("witnesses:" << p602_prop::joined(seen));
}

TEST_CASE("P6-02 19.4: roads-sea on seeds 0 to 2 at 512 (voyages, landfalls, landings, sea routes; the witness seed is "
          "named at integration)") {
    P602_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const auto W = p602_prop::check_world(p602api::generated(seed, 512, p602api::sea_content(), "sea"),
                                              p602api::sea_content(), "roads-sea", "roads-sea seed " + std::to_string(seed), false);
        const auto w = p602_prop::witnesses(W);
        MESSAGE("roads-sea seed " << seed << ":" << p602_prop::joined(w));
        for (const std::string& x : w) seen.insert(x);
    }
    // Reading T-9: reported, not required, until the witness seed of 19.4 is picked on the built engine.
    for (const char* x : {"145 peopled", "146", "147", "landing"}) {
        if (seen.count(x) == 0U) MESSAGE("roads-sea seeds 0 to 2 hold no [" << x << "] (reported)");
    }
}

}  // TEST_SUITE
