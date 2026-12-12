// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-property-c` and the slow suite
// `roads-slow` (`worldgen-tests-slow-roads`): shipped seeds 0 to 4 at 512 (16 with item 8's budget), and shipped seeds
// 0 to 19 at 1024. Every case starts with P602_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "p6_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P6-02 16, 19.2 item 13: shipped on seeds 0 to 4 at 512") {
    P602_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        (void)p602_prop::check_world(p602api::generated(seed, 512, p602api::shipped(), "shipped"), p602api::shipped(), "shipped",
                                     "shipped 512 seed " + std::to_string(seed), seed == 0);
    }
}

}  // TEST_SUITE

TEST_SUITE("roads-slow" * doctest::skip()) {

TEST_CASE("P6-02 19.1 (slow): shipped at 1024, seeds 0 to 19") {
    P602_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    std::int64_t with_road = 0;
    for (std::uint64_t seed = 0; seed <= 19; ++seed) {
        const std::string path = p602api::generated(seed, 1024, p602api::shipped(), "shipped");
        const auto W = p602_prop::check_world(path, p602api::shipped(), "shipped", "shipped 1024 seed " + std::to_string(seed), false);
        if (seed <= 1) p602_prop::golden_case("shipped-" + std::to_string(seed) + "-1024", path, W);   // 20
        const auto w = p602_prop::witnesses(W);
        with_road += w.count("142") != 0U ? 1 : 0;
        for (const std::string& x : w) seen.insert(x);
    }
    MESSAGE("RD1 (validation's target, reported): worlds with a road " << with_road << " of 20; witnesses:" << p602_prop::joined(seen));
    // L-R15 (round four): both paths of a trade lost with the reach, citing a road ending and citing none (seen on
    // seeds 10 to 29 at 1024 in round four's replay worlds, both in most of them)
    CHECK(seen.count("73 reason 2 citing a road ending") != 0U);
    CHECK(seen.count("73 reason 2 citing none") != 0U);
    // L-R12: a trade road by a builder that does not delve and one by a dwarven builder (openers 5 to 10 are rare:
    // 16 of 341 roads on 22 worlds at 1024, so they are witnessed only by the unit cases)
    for (const char* x : {"142 opener 0", "142 opener 3"}) CHECK_MESSAGE(seen.count(x) != 0U, x);
}

}  // TEST_SUITE
