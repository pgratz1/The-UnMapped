// Spec FA-02 (docs/specs/fa-02-faiths.md r2) test 17.2 item 14, second part: the shipped tuning on seeds 0 to 9 at
// 512, and invariant 10 (I0) on the rows: with the zero tuning no event of kinds 129 to 131, no hidden_in row and at
// most one spread per faction and step (the equality with the 0.35.0 rules is the reference's: `check-world --i0`).
// Slow suite "faiths-slow" (entry -slow-faiths): seeds 0 to 19 at 1024 shipped, 0 to 4 under --divine-activity
// meddling, 0 to 4 with --civs-per-race 4. Every case starts with FA02_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <string>

#include "fa_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-02 15, 17.2 item 14: the shipped tuning on seeds 0 to 9 at 512") {
    FA02_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        fa02_prop::check_world(fa02api::generated(seed, 512, fa02api::shipped(), "shipped"), fa02api::shipped(),
                               "shipped seed " + std::to_string(seed));
    }
}

TEST_CASE("FA-02 15 item 10 (I0): the zero tuning writes none of the new rows") {
    FA02_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        const std::string path = fa02api::generated(seed, 512, fa02api::zero_content(), "zero");
        const auto w = fa02_prop::check_world(path, fa02api::zero_content(), "zero seed " + std::to_string(seed));
        for (const auto& [id, key] : fa02api::new_kinds()) CHECK(w.of(key).empty());
        CHECK(w.rows("hidden_in").empty());
        std::map<std::pair<std::int64_t, std::int64_t>, int> per;
        for (const std::int64_t e : w.of("cult_spread")) CHECK(++per[{w.one(e, "faction"), w.year(e)}] <= 1);
    }
}

}  // TEST_SUITE

TEST_SUITE("faiths-slow" * doctest::skip()) {

TEST_CASE("FA-02 17.2 item 14 (slow): shipped at 1024, meddling and civs4") {
    FA02_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        fa02_prop::check_world(fa02api::generated(seed, 1024, fa02api::shipped(), "shipped"), fa02api::shipped(),
                               "shipped 1024 seed " + std::to_string(seed));
    }
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        fa02_prop::check_world(fa02api::generated(seed, 1024, fa02api::shipped(), "meddling", 1, "meddling"),
                               fa02api::shipped(), "meddling 1024 seed " + std::to_string(seed));
        fa02_prop::check_world(fa02api::generated_civs4(seed, 1024, fa02api::shipped(), "civs4"), fa02api::shipped(),
                               "civs4 1024 seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE
