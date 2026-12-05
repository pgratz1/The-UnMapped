// Spec FA-03 (docs/specs/fa-03-guilds.md r1) test 18.2 item 17, part b: guilds-small on seeds 5 to 9 at 512. Each world: both readers,
// G1 to G12, the invariants of 15 on rows, the draw-level replay (reading F-T1) and the earlier stages' checks of 15
// item 11; the paths each world shows are printed. Every case starts with FA03_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_03_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-03 15, 18.2 item 17: guilds-small on seeds 5 to 9 at 512") {
    FA03_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        const std::string path = fa03api::generated(seed, 512, fa03api::small_content(), "small");
        const auto w = fa03_prop::check_world(path, fa03api::small_content(), "guilds-small seed " + std::to_string(seed));
        fa03_prop::golden_case("guilds-small-" + std::to_string(seed) + "-512", w);   // 18.3
        for (const std::string& p : fa03_prop::paths_of(w)) seen.insert(p);
    }
    // 10.4: guilds-small is made "so that every kind and path occurs in a 512 world": the commonest are required
    // here, the rest are printed (the union of parts a and b is read from both logs)
    for (const char* p : {"fit recorded", "how 0", "how 1"}) {
        CAPTURE(p);
        CHECK(seen.count(p) == 1U);
    }
    MESSAGE("paths:" << fa03_prop::joined(seen));
}

}  // TEST_SUITE
