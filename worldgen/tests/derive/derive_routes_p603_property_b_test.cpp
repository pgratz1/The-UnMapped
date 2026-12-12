// P6-03 road network (docs/specs/p6-03-road-network.md r1) 24.1 `worldgen-tests-routes-property-b` and
// `worldgen-tests-slow-routes`, 24.2 item 12: shipped seeds 0 to 9 at 512 (default), and in the slow suite
// `routes-slow` shipped seeds 0 to 19 at 1024, roads-sea seed 8 at 512, a 12000-year span at 512 and seed 0 at 2048.

#include <doctest/doctest.h>

#include "p6_03_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-03 21: shipped seeds 0 to 9 at 512 hold invariants 1 to 10") {
    P603_REQUIRE_INTEGRATED();
    const p603_f::Tuning t = p603api::routes_tuning(p603api::shipped());
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed) + "-512";
        const std::string path = p603api::generated(seed, 512, p603api::shipped(), tag);
        const std::string hist = seed == 0 ? p603api::generated_until(seed, 512, p603api::shipped(), tag + "-history", "history") : "";
        p603_prop::check_world(tag, path, t, hist);
    }
}

}  // TEST_SUITE

TEST_SUITE("routes-slow" * doctest::skip()) {

TEST_CASE("P6-03 21 (slow): shipped seeds 0 to 19 at 1024") {
    P603_REQUIRE_INTEGRATED();
    const p603_f::Tuning t = p603api::routes_tuning(p603api::shipped());
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed) + "-1024";
        p603_prop::check_world(tag, p603api::generated(seed, 1024, p603api::shipped(), tag), t, "");
    }
}

TEST_CASE("P6-03 21 (slow): roads-sea seed 8 at 512, span 12000 seed 0 at 512, seed 0 at 2048") {
    P603_REQUIRE_INTEGRATED();
    {
        const std::string path = p603api::generated(8, 512, p603api::sea_content(), "sea-8");
        const p603_f::Tuning t = p603api::routes_tuning(p603api::sea_content());
        p603_prop::check_world("roads-sea-8-512", path, t, "");
        const auto w = p603_prop::witnesses(path, t);
        CHECK(w.count("kind 4") == 1U);
    }
    const p603_f::Tuning t = p603api::routes_tuning(p603api::shipped());
    p603_prop::check_world("span-12000-0-512", p603api::generated_span(0, 512, 12000, p603api::shipped(), "span-12000"), t, "");
    p603_prop::check_world("shipped-0-2048", p603api::generated(0, 2048, p603api::shipped(), "shipped-0-2048"), t, "");
}

}  // TEST_SUITE
