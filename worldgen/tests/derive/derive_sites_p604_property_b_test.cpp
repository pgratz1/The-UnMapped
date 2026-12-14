// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r2), 23.1 `worldgen-tests-sites-property-b`:
// invariants 1 to 9 of 20 on shipped seeds 0 to 4 at 512 (5 to 9: property_d) (invariant 8 against --until routes on seed 0, invariant 9
// with four threads on seed 1), and the slow suite `sites-slow`: shipped seeds 0 and 1 at 1024 and seed 3 at 2048.
// Steps in p6_04_property_common.hpp.

#include <string>

#include <doctest/doctest.h>

#include "p6_04_property_common.hpp"

namespace {
p604_f::Tuning shipped_t() { return p604api::INTEGRATED ? p604api::sites_tuning(p604api::shipped()) : p604_f::shipped_tuning(); }
}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-04 20, 23.2 item 11: shipped seeds 0 to 4 at 512") {
    const p604_f::Tuning t = shipped_t();
    p604prop::Stats st;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        const std::string path = p604api::generated(seed, 512, p604api::shipped(), tag);
        std::string routes, threads;
        if (p604api::INTEGRATED && p604api::engine_is_046()) {
            if (seed == 0) routes = p604api::generated_until(seed, 512, p604api::shipped(), tag + "-routes", "routes");
            if (seed == 1) threads = p604api::generated(seed, 512, p604api::shipped(), tag + "-t4", 4);
        }
        p604prop::check_world("shipped-" + std::to_string(seed) + "-512", path, t, st, routes, threads);
    }
    p604prop::report("shipped 512 0-4", st);
}

}  // TEST_SUITE

TEST_SUITE("sites-slow" * doctest::skip()) {

TEST_CASE("P6-04 20 (slow): shipped seeds 0 and 1 at 1024 (invariant 8 on seed 0) and seed 3 at 2048") {
    const p604_f::Tuning t = shipped_t();
    p604prop::Stats st;
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed) + "-1024";
        const std::string path = p604api::generated(seed, 1024, p604api::shipped(), tag);
        std::string routes;
        if (seed == 0 && p604api::INTEGRATED && p604api::engine_is_046()) routes = p604api::generated_until(seed, 1024, p604api::shipped(), tag + "-routes", "routes");
        p604prop::check_world(tag, path, t, st, routes);
    }
    p604prop::check_world("shipped-3-2048", p604api::generated(3, 2048, p604api::shipped(), "shipped-3-2048"), t, st);
    p604prop::report("shipped slow", st);
}

}  // TEST_SUITE
