// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-property-b` and 19.2 item 13:
// roads-small seeds 5 to 9 at 512 and the roads-sea fixture (19.4) on its seed W = 8, with the witnesses of 19.4. Every case starts with P602_REQUIRE_INTEGRATED().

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

TEST_CASE("P6-02 19.4: roads-sea on its seed W = 8 at 512 (voyages, landfalls, landings, sea routes)") {
    P602_REQUIRE_INTEGRATED();
    // Round two: seeds 0 to 2 hold no harbour (one landmass in reach); seed 8, picked on the reference's replay, holds
    // every sea path (p6_02_roads_reference.ROADS_SEA_W)
    const std::string path = p602api::generated(8, 512, p602api::sea_content(), "sea");
    const auto W = p602_prop::check_world(path, p602api::sea_content(), "roads-sea", "roads-sea seed 8", false);
    p602_prop::golden_case("roads-sea-W-512", path, W);   // 20
    const auto seen = p602_prop::witnesses(W);
    MESSAGE("roads-sea seed 8:" << p602_prop::joined(seen));
    for (const char* x : {"145 peopled", "145 empty", "146", "147", "landing"}) {
        CHECK_MESSAGE(seen.count(x) != 0U, "roads-sea seed 8 holds no [" << x << "]");
    }
}

}  // TEST_SUITE
