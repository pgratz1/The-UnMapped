// Spec FA-04a (docs/specs/fa-04a-orders-in-battle.md r1) 14.1 and 14.2 item 14, part b: shipped on seeds 0 to 9 at
// 512 (the invariants of 6 and FA-04 16, 6 item 10's budget), threads 1 and 4, and the slow suite `orders-fa04a-slow`
// (shipped seeds 0 to 19 at 1024 with the golden cases shipped-0-1024 and shipped-1-1024, `turbulent` and civs4 seeds
// 0 to 4 at 1024, whose order events are reported against 150: OB6). Every case starts with FA04A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>

#include "fa_04a_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-04a 6, 14.2 item 14: shipped on seeds 0 to 9 at 512") {
    FA04A_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const auto w = fa04a_prop::check_world(fa04aapi::generated(seed, 512, fa04aapi::shipped(), "shipped"),
                                               fa04aapi::shipped(), "shipped seed " + std::to_string(seed), false, true);
        for (const std::string& p : fa04a_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa04a_prop::joined(seen));
}

TEST_CASE("FA-04a 13: the same world with 1 and 4 threads") {
    FA04A_REQUIRE_INTEGRATED();
    fa04a_prop::same_tables(fa04aapi::generated(3, 512, fa04aapi::small_content(), "small"),
                            fa04aapi::generated(3, 512, fa04aapi::small_content(), "small", 4));
}

}  // TEST_SUITE

TEST_SUITE("orders-fa04a-slow" * doctest::skip()) {

TEST_CASE("FA-04a 14.1 (slow): shipped at 1024, seeds 0 to 19, with the golden cases") {
    FA04A_REQUIRE_INTEGRATED();
    std::int64_t most = 0;
    for (std::uint64_t seed = 0; seed <= 19; ++seed) {
        const auto w = fa04a_prop::check_world(fa04aapi::generated(seed, 1024, fa04aapi::shipped(), "shipped"),
                                               fa04aapi::shipped(), "shipped 1024 seed " + std::to_string(seed), false,
                                               true);
        if (seed <= 1) fa04a_prop::golden_case("shipped-" + std::to_string(seed) + "-1024", w);
        most = std::max<std::int64_t>(most, static_cast<std::int64_t>(w.order_events().size()));
    }
    MESSAGE("OB5: most order events in a default 1024 world of seeds 0 to 19: " << most);
}

TEST_CASE("FA-04a 14.1 (slow): turbulent and civs4 at 1024, seeds 0 to 4 (OB6 reported)") {
    FA04A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const auto t = fa04a_prop::check_world(fa04aapi::generated_turbulent(seed, 1024, fa04aapi::shipped(), "turbulent"),
                                               fa04aapi::shipped(), "turbulent 1024 seed " + std::to_string(seed), false);
        const auto c = fa04a_prop::check_world(fa04aapi::generated_civs4(seed, 1024, fa04aapi::shipped(), "civs4"),
                                               fa04aapi::shipped(), "civs4 1024 seed " + std::to_string(seed), false);
        MESSAGE("OB6 seed " << seed << ": turbulent " << t.order_events().size() << ", civs4 " << c.order_events().size()
                            << " order events (150 expected, reported)");
    }
}

}  // TEST_SUITE
