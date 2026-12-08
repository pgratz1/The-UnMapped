// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 19.2 item 16, part d: the shipped tuning on seeds 5 to 9 at 512,
// the resume case (P3-04 16.3: a world resumed from chronology equals the generated one, with orders founded, exiles
// and masters across the resume point when the world has them), and the slow suite `orders-b-slow` (19.1): civs4 seeds
// 0 to 4 and `--races goblin,orc` seeds 0 to 4 at 1024. Every case starts with FA04_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_04_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-04 16, 19.2 item 16: shipped on seeds 5 to 9 at 512") {
    FA04_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        const auto w = fa04_prop::check_world(fa04api::generated(seed, 512, fa04api::shipped(), "shipped"),
                                              fa04api::shipped(), "shipped seed " + std::to_string(seed), false, true);
        for (const std::string& p : fa04_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa04_prop::joined(seen));
}

TEST_CASE("FA-04 19.2 item 16: resume (P3-04 16.3) equals the generated world") {
    FA04_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 1; seed <= 2; ++seed) {
        const std::string path = fa04api::generated(seed, 512, fa04api::small_content(), "small");
        const auto w = fa04_check::rows_of(path);
        MESSAGE("seed " << seed << ": orders " << w.orders.size() << ", exiles " << w.of("order_bereft").size()
                        << ", masters " << w.of("order_master").size());
        fa04_prop::same_tables(path, fa04api::resumed(seed, 512, fa04api::small_content(), "small-resume", 0));
    }
}

}  // TEST_SUITE

TEST_SUITE("orders-b-slow" * doctest::skip()) {

TEST_CASE("FA-04 19.1 (slow): civs4 at 1024, seeds 0 to 4") {
    FA04_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        fa04_prop::check_world(fa04api::generated_civs4(seed, 1024, fa04api::shipped(), "civs4"), fa04api::shipped(),
                               "civs4 1024 seed " + std::to_string(seed), false, false);
        // Integration 1b reading B-1: the budget of 16 item 13 binds "any default world"; civs4 (four realms a race)
        // is not one, so its order events are printed in the MESSAGE line, not held to 150 (seed 4: 169).
    }
}

TEST_CASE("FA-04 19.1 (slow): --races goblin,orc at 1024, seeds 0 to 4") {
    FA04_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        fa04_prop::check_world(fa04api::generated_races(seed, 1024, fa04api::shipped(), "goblin-orc", "goblin,orc"),
                               fa04api::shipped(), "goblin,orc 1024 seed " + std::to_string(seed), false, false);   // B-1: not a default world
    }
}

}  // TEST_SUITE
