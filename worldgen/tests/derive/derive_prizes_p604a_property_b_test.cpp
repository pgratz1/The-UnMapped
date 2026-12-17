// P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1) 17 invariants 1 to 7 on prizes-small seeds 0 to 9 at
// 512 (20.1 `worldgen-tests-prizes-property-b`), and in the slow suite seed 3 at 2048. Needs generator 0.48.0.

#include <doctest/doctest.h>

#include <string>

#include "p6_04a_property_common.hpp"

TEST_SUITE("prizes") {

TEST_CASE("P6-04a 17 invariants 1 to 7: prizes-small seeds 0 to 9 at 512") {
    P604A_REQUIRE_INTEGRATED();
    const auto ts = p604api::sites_tuning(p604aapi::prizes_small());
    const auto tp = p604a_f::with_absent(p604a_f::read_tuning_file(p604a_f::fixture_tuning_path()));   // round 2: the fixture gains no field
    CHECK(p604aapi::prizes_tuning(p604aapi::prizes_small()) == tp);
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string tag = "small-" + std::to_string(seed);
        p604a_prop::check_world(p604aapi::generated(seed, 512, p604aapi::prizes_small(), tag),
                                p604aapi::generated_until(seed, 512, p604aapi::prizes_small(), tag + "-routes", "routes"), ts, tp);
    }
}

}  // TEST_SUITE

TEST_SUITE("prizes-slow" * doctest::skip()) {

TEST_CASE("P6-04a 17 invariants 1 to 7 (slow): shipped seed 3 at 2048") {
    P604A_REQUIRE_INTEGRATED();
    p604a_prop::check_world(p604aapi::generated(3, 2048, p604aapi::shipped(), "shipped-3-2048"),
                            p604aapi::generated_until(3, 2048, p604aapi::shipped(), "shipped-3-2048-routes", "routes"),
                            p604api::sites_tuning(p604aapi::shipped()), p604aapi::prizes_tuning(p604aapi::shipped()));
}

}  // TEST_SUITE
