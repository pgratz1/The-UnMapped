// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-property-d` and the slow suite
// `roads-b-slow` (`worldgen-tests-slow-roads-b`): shipped seeds 5 to 9 at 512, and civs4 seeds 0 to 4, --races
// elf,dwarf seeds 0 to 4 and span 12000 seeds 0 to 1 at 512. Every case starts with P602_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

#include "p6_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P6-02 16, 19.2 item 13: shipped on seeds 5 to 9 at 512") {
    P602_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        (void)p602_prop::check_world(p602api::generated(seed, 512, p602api::shipped(), "shipped"), p602api::shipped(), "shipped",
                                     "shipped 512 seed " + std::to_string(seed), false);
    }
}

}  // TEST_SUITE

TEST_SUITE("roads-b-slow" * doctest::skip()) {

TEST_CASE("P6-02 19.1 (slow): civs4 seeds 0 to 4, --races elf,dwarf seeds 0 to 4, span 12000 seeds 0 to 1, at 512") {
    P602_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        (void)p602_prop::check_world(p602api::generated_civs4(seed, 512, p602api::shipped(), "civs4"), p602api::shipped(),
                                     "shipped", "civs4 seed " + std::to_string(seed), false);
        (void)p602_prop::check_world(p602api::generated_races(seed, 512, p602api::shipped(), "elf-dwarf", "elf,dwarf"),
                                     p602api::shipped(), "shipped", "elf,dwarf seed " + std::to_string(seed), false);
    }
    for (std::uint64_t seed = 0; seed <= 1; ++seed) {
        (void)p602_prop::check_world(p602api::generated_span(seed, 512, 12000, p602api::shipped(), "span12000"),
                                     p602api::shipped(), "shipped", "span 12000 seed " + std::to_string(seed), false);
    }
}

}  // TEST_SUITE
