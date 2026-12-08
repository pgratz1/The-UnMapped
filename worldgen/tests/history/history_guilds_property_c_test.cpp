// Spec FA-03 (docs/specs/fa-03-guilds.md r1) test 18.2 item 17, part c: the shipped data on seeds 0 to 4 at 512, and one and four threads (16). Each world: both readers,
// G1 to G12, the invariants of 15 on rows, the draw-level replay (reading F-T1) and the earlier stages' checks of 15
// item 11; the paths each world shows are printed. Every case starts with FA03_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_03_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-03 15, 18.2 item 17: shipped on seeds 0 to 4 at 512") {
    FA03_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const std::string path = fa03api::generated(seed, 512, fa03api::shipped(), "shipped");
        const auto w = fa03_prop::check_world(path, fa03api::shipped(), "shipped seed " + std::to_string(seed));
        for (const std::string& p : fa03_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa03_prop::joined(seen));
}

TEST_CASE("FA-03 17: one and four threads give the same world (guilds-small)") {
    FA03_REQUIRE_INTEGRATED();
    const std::string a = fa03api::generated(0, 512, fa03api::small_content(), "small-th", 1);
    const std::string b = fa03api::generated(0, 512, fa03api::small_content(), "small-th", 4);
    CHECK(dbtest::read_file(a) == dbtest::read_file(b));
}

}  // TEST_SUITE
