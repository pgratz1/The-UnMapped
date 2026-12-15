// P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1) 17 invariants 1 to 8 on shipped seeds 0 to 9 at 512
// (20.1 `worldgen-tests-prizes-property-a`). Needs generator 0.48.0 (before integration each case returns).

#include <doctest/doctest.h>

#include <string>

#include "p6_04a_property_common.hpp"

TEST_SUITE("prizes") {

TEST_CASE("P6-04a 17 invariants 1 to 7: shipped seeds 0 to 9 at 512") {
    P604A_REQUIRE_INTEGRATED();
    const auto ts = p604api::sites_tuning(p604aapi::shipped());
    const auto tp = p604aapi::prizes_tuning(p604aapi::shipped());
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed) + "-512";
        p604a_prop::check_world(p604aapi::generated(seed, 512, p604aapi::shipped(), tag),
                                p604aapi::generated_until(seed, 512, p604aapi::shipped(), tag + "-routes", "routes"), ts, tp);
    }
}

TEST_CASE("P6-04a 17 invariant 8: two runs, and four threads for the earlier stages, give the same file") {
    P604A_REQUIRE_INTEGRATED();
    const std::string a = p604aapi::generated(4, 512, p604aapi::shipped(), "det-4-a");
    const std::string b = p604aapi::generated(4, 512, p604aapi::shipped(), "det-4-b");
    const std::string c = p604aapi::generated(4, 512, p604aapi::shipped(), "det-4-t4", 4);
    p604a_prop::check_determinism(a, b);
    p604a_prop::check_determinism(a, c);
}

}  // TEST_SUITE
