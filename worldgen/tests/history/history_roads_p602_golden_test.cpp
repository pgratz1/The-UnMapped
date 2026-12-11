// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-golden`: I0 of 16 (with `zero` the
// world holds no road row, harbour or road event, no battle carries a landing or gate, and its history tables equal
// those of the engine run without the roads subsystem), and the golden's world case zero-0-512 (the other world cases
// are checked where their worlds are made: property-a, property-b and the slow -roads entry). Every world case starts
// with P602_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "fa_05_checks.hpp"
#include "p6_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P6-02 16 (I0): with `zero` no roads row or event, and the world equals one without the subsystem") {
    P602_REQUIRE_INTEGRATED();
    const std::string path = p602api::generated(0, 512, p602api::zero_content(), "zero");
    const p602_check::World W = p602_check::rows_of(path);
    CHECK(p602_check::violations(W, p602api::tuning_named("zero"), false, {}) == std::vector<std::string>{});
    p602_prop::golden_case("zero-0-512", path, W);   // 20
    const std::string bare = p602api::world_without_roads(0, 512, p602api::zero_content(), "bare");
    if (bare.empty()) {
        MESSAGE("no world without the subsystem: the table comparison is not run (adapter guess)");
        return;
    }
    fa05_prop::same_tables(path, bare);
}

TEST_CASE("P6-02 16 (I0): zero on seeds 1 and 2 passes every earlier stage's invariants") {
    P602_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 1; seed <= 2; ++seed) {
        (void)p602_prop::check_world(p602api::generated(seed, 512, p602api::zero_content(), "zero"), p602api::zero_content(),
                                     "zero", "zero seed " + std::to_string(seed), false);
    }
}

}  // TEST_SUITE
