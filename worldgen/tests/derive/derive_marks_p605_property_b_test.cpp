// P6-05 land marks (docs/specs/p6-05-land-marks.md r1), 20.1 `worldgen-tests-marks-property-b`: invariants 1 to 7 of 17
// on shipped seeds 0 to 9 at 512 (invariant 5 against --until sites on seed 2, invariant 6 with four threads on seed 3),
// and the slow suite `marks-slow`: shipped seeds 0 and 1 at 1024 and seed 3 at 2048. Steps in p6_05_property_common.hpp.

#include <string>

#include <doctest/doctest.h>

#include "p6_05_property_common.hpp"

namespace {
p605_f::Tuning shipped_t() { return p605api::live() ? p605api::marks_tuning(p605api::shipped()) : p605_f::shipped_tuning(); }
}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-05 17, 20.2 item 8: shipped seeds 0 to 9 at 512") {
    const p605_f::Tuning t = shipped_t();
    p605prop::Stats st;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        const std::string path = p605api::generated(seed, 512, p605api::shipped(), tag);
        std::string sites, threads;
        if (p605api::live()) {
            if (seed == 2) sites = p605api::generated_until(seed, 512, p605api::shipped(), tag + "-sites", "sites");
            if (seed == 3) threads = p605api::generated(seed, 512, p605api::shipped(), tag + "-t4", 4);
        }
        p605prop::check_world("shipped-" + std::to_string(seed) + "-512", path, t, st, sites, threads);
    }
    p605prop::report("shipped 512 0-9", st);
}

}  // TEST_SUITE

TEST_SUITE("marks-slow" * doctest::skip()) {

TEST_CASE("P6-05 17 (slow): shipped seeds 0 and 1 at 1024 (invariant 5 on seed 0) and seed 3 at 2048") {
    const p605_f::Tuning t = shipped_t();
    p605prop::Stats st;
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed) + "-1024";
        const std::string path = p605api::generated(seed, 1024, p605api::shipped(), tag);
        std::string sites;
        if (seed == 0 && p605api::live()) sites = p605api::generated_until(seed, 1024, p605api::shipped(), tag + "-sites", "sites");
        p605prop::check_world(tag, path, t, st, sites);
    }
    p605prop::check_world("shipped-3-2048", p605api::generated(3, 2048, p605api::shipped(), "shipped-3-2048"), t, st);
    p605prop::report("shipped slow", st);
}

}  // TEST_SUITE
