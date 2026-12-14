// P6-05 land marks (docs/specs/p6-05-land-marks.md r1), 20.1 `worldgen-tests-marks-property-a`: invariants 1 to 7 of 17
// on marks-small seeds 0 to 9 at 512 (invariant 5 against --until sites on seed 0, invariant 6 with four threads on seed
// 1). Steps in p6_05_property_common.hpp.

#include <string>

#include <doctest/doctest.h>

#include "p6_05_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-05 17, 20.2 item 8: marks-small seeds 0 to 9 at 512") {
    const p605_f::Tuning t = p605_f::small_tuning();
    p605prop::Stats st;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string tag = "small-" + std::to_string(seed);
        const std::string path = p605api::generated(seed, 512, p605api::marks_small(), tag);
        std::string sites, threads;
        if (p605api::live()) {
            if (seed == 0) sites = p605api::generated_until(seed, 512, p605api::marks_small(), tag + "-sites", "sites");
            if (seed == 1) threads = p605api::generated(seed, 512, p605api::marks_small(), tag + "-t4", 4);
        }
        p605prop::check_world("marks-small-" + std::to_string(seed) + "-512", path, t, st, sites, threads);
    }
    p605prop::report("marks-small 512 0-9", st);
}

}  // TEST_SUITE
