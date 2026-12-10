// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 19.2 item 16, part a: orders-small on seeds 0 to 4 at 512 (every
// check of fa_04_property_common.hpp, and the golden stats of fa-04-orders.txt's cases orders-small-0-512 to -4-512).
// Every case starts with FA04_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_04_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-04 16, 19.2 item 16: orders-small on seeds 0 to 4 at 512, with the golden stats of 20") {
    FA04_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const std::string path = fa04api::generated(seed, 512, fa04api::small_content(), "small");
        const auto w = fa04_prop::check_world(path, fa04api::small_content(), "orders-small seed " + std::to_string(seed),
                                              seed == 0);
        fa04_prop::golden_case("orders-small-" + std::to_string(seed) + "-512", w);
        for (const std::string& p : fa04_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa04_prop::joined(seen));
}

}  // TEST_SUITE
