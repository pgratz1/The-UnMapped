// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r2), `worldgen-tests-sites-property-c`
// (split from property-a to keep each entry short): invariants 1 to 9 of 20 on sites-small (23.4) seeds 5 to 9 at 512.

#include <string>

#include <doctest/doctest.h>

#include "p6_04_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-04 20, 23.2 item 11: sites-small seeds 5 to 9 at 512") {
    const p604_f::Tuning t = p604_f::read_tuning_file(p604_f::fixture_tuning_path());
    p604prop::Stats st;
    for (std::uint64_t seed = 5; seed < 10; ++seed) {
        p604prop::check_world("sites-small-" + std::to_string(seed) + "-512",
                              p604api::generated(seed, 512, p604api::sites_small(), "small-" + std::to_string(seed)), t, st);
    }
    p604prop::report("sites-small 5-9", st);
}

}  // TEST_SUITE
