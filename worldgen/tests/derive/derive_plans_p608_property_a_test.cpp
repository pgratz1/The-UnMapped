// P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r3a), 27.1 `worldgen-tests-plans-property-a` and `-b`:
// shipped seeds 0 to 9 at 512 (seeds 0 to 4 in the suite of part a, 5 to 9 in part b) and the fixtures of 27.4: the
// invariants of 24 with the port's independent scans (p608_f::scan_invariants: one plan per settlement that ever stood,
// separation of neighbours' footprints, nothing built on open water or on a river without a bridge, walls on dry ground,
// every built point inside its footprint, plots on no reserved cell and never overlapping), the reader's verdict, and
// thread counts 1 and 4 giving the same three tables. The scans use the tolerances of spec r3a (2: near, 1.5 m; 24
// invariant 3: a sample fails only when none of its eight neighbours passes) and check invariants 8 and 9.

#include <doctest/doctest.h>

#include "p6_08_property_common.hpp"

using namespace p608prop;

TEST_SUITE("derive") {

TEST_CASE("P6-08 24 (part a): shipped seeds 0 to 4 at 512 meet the invariants; seed 0 is the same at 1 and 4 threads") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        check_world(tag, p608api::generated(seed, 512, p608api::shipped(), tag), shipped_tuning());
    }
    check_threads(0, "shipped-0");
}

}  // TEST_SUITE
