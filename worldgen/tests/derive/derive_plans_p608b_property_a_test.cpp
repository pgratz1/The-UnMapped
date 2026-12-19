// P6-08b richer race kits [B] (docs/specs/p6-08b-richer-race-kits.md r1), 25.1 `worldgen-tests-plans-p608b-property-a`:
// shipped seeds 0 to 4 at 512 meet invariants 1 to 15 (22) by the port's independent scans (p608_f::scan_invariants with
// P6-08b's rules for 5 and 9; p608b_f::scan_invariants_055 for 10 to 15: no street sample strictly inside a plot or lot
// row, landmarks and civic plots front by class, lot rows do not overlap, stand dry and front their street, the floor and
// civic counters match, tunnels stay in the footprint and every below plot has a tunnel chain to C), the reader passes,
// and seed 0 gives the same three tables and counters at 1 and 4 threads.

#include <doctest/doctest.h>

#include "p6_08b_property_common.hpp"

using namespace p608bprop;

TEST_SUITE("derive") {

TEST_CASE("P6-08b 22 (part a): shipped seeds 0 to 4 at 512 meet invariants 1 to 15; seed 0 is the same at 1 and 4 threads") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    I64 lot_rows = 0, tunnels = 0, below = 0;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        const Scan055 b = check_world(tag, p608bapi::generated(seed, 512, p608api::shipped(), tag));
        lot_rows += b.lot_rows;
        tunnels += b.tunnels;
        below += b.below;
    }
    CHECK(lot_rows > 0);   // the scans saw what they check (the golden's plans-small 0 to 4 hold lot rows and tunnels)
    CHECK(tunnels > 0);
    CHECK(below > 0);
    check_threads(0, "shipped-0");
}

}  // TEST_SUITE
