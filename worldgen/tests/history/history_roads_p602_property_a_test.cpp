// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-property-a` and 19.2 item 13:
// roads-small seeds 0 to 4 at 512 (the invariants of 16 through p6_02_property_common.hpp, with every earlier
// stage's), and the witnesses of 19.4 the fixture shows. Every case starts with P602_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "p6_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P6-02 16, 19.2 item 13, 20: roads-small on seeds 0 to 4 at 512, with the golden world cases") {
    P602_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const std::string path = p602api::generated(seed, 512, p602api::small_content(), "small");
        const auto W = p602_prop::check_world(path, p602api::small_content(), "roads-small",
                                              "roads-small seed " + std::to_string(seed), seed < 2);
        p602_prop::golden_case("roads-small-" + std::to_string(seed) + "-512", path, W);   // 20
        for (const std::string& x : p602_prop::witnesses(W)) seen.insert(x);
    }
    MESSAGE("witnesses:" << p602_prop::joined(seen));
    CHECK(seen.count("142") == 1U);   // 19.4: roads-small holds roads
}

}  // TEST_SUITE
