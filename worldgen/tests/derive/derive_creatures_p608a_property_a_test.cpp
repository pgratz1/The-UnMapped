// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r1), 23.1
// `worldgen-tests-creatures-property-a` and 20: creatures-small seeds 0 to 9 at 512 (the fixture's six kinds, every fill
// at 1000 but the wild 100, the floor at 150 places so that it runs, 23.4).
//
// Before integration: the 0.56.0 worlds hold no P6-08a table and no moods.* or creatures.* key. After integration every
// stored check of p6_08a_property_common.hpp, the --until plans and --until moods runs (invariant 2) and a run with four
// threads (invariant 7) on seeds 0 and 5.

#include <cstdint>
#include <string>

#include <doctest/doctest.h>

#include "p6_08a_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-08a 13.1: a 0.56.0 world holds no P6-08a table and no moods or creatures key") {
    if (p608aapi::live()) return;
    const std::string path = p608aapi::generated(0, 512, p608aapi::creatures_small(), "small");
    const p608a_f::World w = p608a_f::load_world(path);
    CHECK(w.moods.empty());
    CHECK(w.kinds.empty());
    CHECK(w.places.empty());
    CHECK_FALSE(w.has_stage("moods"));
    CHECK(p608a_f::meta_problems(w).empty());
}

TEST_CASE("P6-08a 20: creatures-small seeds 0 to 9 at 512 pass every stored check, the readers and the indexes") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        CAPTURE(seed);
        const std::string path = p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small");
        p608aprop::check_world(path, p608aapi::creatures_small());
        const p608a_f::World w = p608a_f::load_world(path);
        CHECK(w.kinds.size() == 6U);                 // 23.4: the six fixture kinds
        CHECK(w.rules.size() == 30U);
        // 6.6: with floor_places 150 every world reaches 150 places or records the shortfall
        CHECK((static_cast<p608a_f::I64>(w.places.size()) >= 150 || w.meta_int("creatures.floor_short_places") > 0));
    }
}

TEST_CASE("P6-08a 20 invariants 2 and 7: creatures-small seeds 0 and 5 equal their --until runs and a four-thread run") {
    P608A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{5}}) {
        CAPTURE(seed);
        p608aprop::check_until(seed, 512, p608aapi::creatures_small(), "small");
        const std::string one = p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small");
        const std::string four = p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small", 4);
        CHECK(p608a_f::table_lines(one) == p608a_f::table_lines(four));
        CHECK(p608aprop::identity_lines(one) == p608aprop::identity_lines(four));
    }
}

}  // TEST_SUITE
