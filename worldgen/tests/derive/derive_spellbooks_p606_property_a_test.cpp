// P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1) 13 invariants 1 to 7 on shipped seeds 0 to 9 at 512
// (16.1 item 9, CTest entry `worldgen-tests-spellbooks-property-a`). Needs generator 0.49.0.

#include <doctest/doctest.h>

#include <string>

#include "p6_06_property_common.hpp"

TEST_SUITE("spellbooks") {

TEST_CASE("P6-06 13 invariants 1 to 6: shipped seeds 0 to 9 at 512") {
    P606_REQUIRE_INTEGRATED();
    const p606_f::Tuning t = p606api::spellbooks_tuning(p606api::shipped());
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed) + "-512";
        p606_prop::check_world(p606api::generated(seed, 512, p606api::shipped(), tag),
                               p606api::generated_until(seed, 512, p606api::shipped(), tag + "-marks", "marks"), t);
    }
}

TEST_CASE("P6-06 13 invariant 7: two runs, and four threads for the earlier stages, give the same file") {
    P606_REQUIRE_INTEGRATED();
    const std::string a = p606api::generated(4, 512, p606api::shipped(), "det-4-a");
    const std::string b = p606api::generated(4, 512, p606api::shipped(), "det-4-b");
    const std::string c = p606api::generated(4, 512, p606api::shipped(), "det-4-t4", 4);
    p606_prop::check_determinism(a, b);
    p606_prop::check_determinism(a, c);
}

}  // TEST_SUITE
