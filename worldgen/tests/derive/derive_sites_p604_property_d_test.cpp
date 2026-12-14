// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r2), `worldgen-tests-sites-property-d`
// (split from property-b to keep each entry short): invariants 1 to 9 of 20 on shipped seeds 5 to 9 at 512.

#include <string>

#include <doctest/doctest.h>

#include "p6_04_property_common.hpp"

namespace {
p604_f::Tuning shipped_t() { return p604api::INTEGRATED ? p604api::sites_tuning(p604api::shipped()) : p604_f::shipped_tuning(); }
}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-04 20, 23.2 item 11: shipped seeds 5 to 9 at 512") {
    const p604_f::Tuning t = shipped_t();
    p604prop::Stats st;
    for (std::uint64_t seed = 5; seed < 10; ++seed) {
        p604prop::check_world("shipped-" + std::to_string(seed) + "-512", p604api::generated(seed, 512, p604api::shipped(), "shipped-" + std::to_string(seed)),
                              t, st);
    }
    p604prop::report("shipped 512 5-9", st);
}

}  // TEST_SUITE
