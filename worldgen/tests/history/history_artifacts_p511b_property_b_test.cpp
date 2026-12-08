// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1) 14 item 7, part b: the invariants of 11 on the shipped data at 512
// (seeds 0 to 9), with the deed counts reported; and the slow suite artifacts-p511b-slow: the shipped data at 1024 on
// seeds 0 to 19 and `--event-intensity turbulent` on seeds 0 to 4, and the shipped case of the golden file. Every
// case starts with P511B_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

#include "p5_11b_property_common.hpp"

using namespace p511b_prop;

TEST_SUITE("history") {

TEST_CASE("P5-11b 11, 14 item 7: the shipped data, seeds 0 to 9 at 512: the invariants") {
    P511B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = p503run::world_path(seed, 512);
        check_world(path, conflict_test::shipped(), "shipped seed " + std::to_string(seed));
        MESSAGE("shipped seed " << seed << ":" << stats_line(artifacts_prop::rows_of(path)));
    }
}

}  // TEST_SUITE

TEST_SUITE("artifacts-p511b-slow" * doctest::skip()) {

TEST_CASE("P5-11b 11 (slow): the shipped data at 1024, seeds 0 to 19") {
    P511B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        const std::string path = p503run::world_path(seed, 1024);
        check_world(path, conflict_test::shipped(), "shipped 1024 seed " + std::to_string(seed));
        MESSAGE("shipped 1024 seed " << seed << ":" << stats_line(artifacts_prop::rows_of(path)));
    }
}

TEST_CASE("P5-11b 11 (slow): --event-intensity turbulent at 1024, seeds 0 to 4") {
    P511B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string path =
            p511api::generated(seed, 1024, conflict_test::shipped(), "turbulent", 1, "", "turbulent");
        check_world(path, conflict_test::shipped(), "turbulent 1024 seed " + std::to_string(seed));
    }
}

TEST_CASE("P5-11b 15 (slow): the shipped case of p5-11b-dark-deed.txt (seed 42 at 1024)") {
    P511B_REQUIRE_INTEGRATED();
    if (!fs::exists(golden_path())) {
        MESSAGE("p5-11b-dark-deed.txt absent (recorded at integration): skipped");
        return;
    }
    for (const GCase& c : golden()) {
        if (c.data == "shipped") check_golden_case(c);
    }
}

}  // TEST_SUITE
