// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 19.2 item 16, part c: the shipped tuning on seeds 0 to 4 at 512
// (the budget of 16 item 13 included), and the slow suite `orders-slow` (19.1): shipped seeds 0 to 19 at 1024, with
// the golden stats of fa-04-orders.txt's cases shipped-0-1024 and shipped-1-1024. Every case starts with
// FA04_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_04_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-04 16, 19.2 item 16: shipped on seeds 0 to 4 at 512") {
    FA04_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const auto w = fa04_prop::check_world(fa04api::generated(seed, 512, fa04api::shipped(), "shipped"),
                                              fa04api::shipped(), "shipped seed " + std::to_string(seed), seed == 0, true);
        for (const std::string& p : fa04_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa04_prop::joined(seen));
}

}  // TEST_SUITE

TEST_SUITE("orders-slow" * doctest::skip()) {

TEST_CASE("FA-04 19.1 (slow): shipped at 1024, seeds 0 to 19, with the golden stats of seeds 0 and 1") {
    FA04_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    std::int64_t record_only = 0;
    for (std::uint64_t seed = 0; seed <= 19; ++seed) {
        const auto w = fa04_prop::check_world(fa04api::generated(seed, 1024, fa04api::shipped(), "shipped"),
                                              fa04api::shipped(), "shipped 1024 seed " + std::to_string(seed), false, true);
        if (seed <= 1) fa04_prop::golden_case("shipped-" + std::to_string(seed) + "-1024", w);
        const auto f136 = w.of("order_founded");
        if (f136.size() == 1U && w.v(f136[0], "record") == 1) ++record_only;
        for (const std::string& p : fa04_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("OR2 (validation): worlds whose only order is the record founding: " << record_only << " of 20");
    MESSAGE("paths:" << fa04_prop::joined(seen));
}

}  // TEST_SUITE
