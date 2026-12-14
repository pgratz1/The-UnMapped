// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r2), 23.1 `worldgen-tests-sites-property-a`:
// invariants 1 to 9 of 20 on sites-small (23.4) seeds 0 to 4 at 512 (5 to 9: property_c); invariant 8 against
// --until routes on seeds 0 and 1, invariant 9 with four threads on seed 2. Steps in p6_04_property_common.hpp.

#include <string>

#include <doctest/doctest.h>

#include "p6_04_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-04 20, 23.2 item 11: sites-small seeds 0 to 4 at 512") {
    const p604_f::Tuning t = p604_f::read_tuning_file(p604_f::fixture_tuning_path());
    p604prop::Stats st;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string tag = "small-" + std::to_string(seed);
        const std::string path = p604api::generated(seed, 512, p604api::sites_small(), tag);
        std::string routes, threads;
        if (p604api::INTEGRATED && p604api::engine_is_046()) {
            if (seed < 2) routes = p604api::generated_until(seed, 512, p604api::sites_small(), tag + "-routes", "routes");
            if (seed == 2) threads = p604api::generated(seed, 512, p604api::sites_small(), tag + "-t4", 4);
        }
        p604prop::check_world("sites-small-" + std::to_string(seed) + "-512", path, t, st, routes, threads);
    }
    p604prop::report("sites-small 0-4", st);
}

}  // TEST_SUITE
