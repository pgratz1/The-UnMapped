// P6-08c kit character and the faerie veil [C] (docs/specs/p6-08b-richer-race-kits.md r4), 25.6
// `worldgen-tests-plans-p608c-property-a`: shipped seeds 0 to 4 at 512 meet invariants 1 to 26 (22) by the port's
// independent scans (p608_f::scan_invariants and p608b_f::scan_invariants_055 with the [C] rules, p608c_f::
// scan_invariants_056 for 16 to 23: the veil from the owner kit, gate-only plans, dry towers, lot rows and plots at every
// metre, galleries along a ray from the wall ring, towers inside the footprint and clear of streets, the dwelling floor and
// great building counters, arcs on built dry ground; r4: the form, towers in the map (L-C1), the
// governing house, guild halls and shop rows, and 15 with no exemption (L-C9)), `load` and `verify` pass, the PlanIndex [C] readers agree with the
// stored rows, and seed 0 gives the same three tables and counters at 1 and 4 threads.

#include <doctest/doctest.h>

#include "p6_08c_property_common.hpp"

using namespace p608cprop;

TEST_SUITE("derive") {

TEST_CASE("P6-08c 22 (part a): shipped seeds 0 to 4 at 512 meet invariants 1 to 26; seed 0 is the same at 1 and 4 threads") {
    P608C_REQUIRE_INTEGRATED();
    I64 towers = 0, arcs = 0, galleries = 0, trunks = 0, veiled = 0, governing = 0, halls = 0, shop_rows = 0, forms = 0;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        const Scan056 c = check_world(tag, p608capi::generated(seed, 512, p608api::shipped(), tag));
        towers += c.towers;
        arcs += c.arcs;
        galleries += c.galleries;
        trunks += c.trunks;
        veiled += c.veiled;
        governing += c.governing;
        halls += c.guild_halls;
        shop_rows += c.shop_rows;
        forms += c.hill + c.mountain;
    }
    CHECK(towers > 0);   // the scans saw what they check (the golden's plans-small 0 to 4 hold every [C] part)
    CHECK(arcs > 0);
    CHECK(galleries > 0);
    CHECK(trunks > 0);
    CHECK(veiled > 0);
    CHECK(governing > 0);   // r4: every standing town without a seat is governed (24)
    CHECK(halls > 0);
    CHECK(shop_rows > 0);
    CHECK(forms > 0);
    check_threads(0, "shipped-0");
}

}  // TEST_SUITE
