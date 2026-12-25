// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2), 23.1
// `worldgen-tests-creatures-property-b` and 20, 21: shipped seeds 0 to 9 at 512, the identity of roads-sea seed 8 at 512
// against 0.56.0 (worldgen/tests/golden/p6-08a-identity.txt, invariant 2), and in the slow suite `creatures-slow` the
// shipped seeds 0 to 2 at 1024 (identity and the stored checks) and seed 3 at 2048 (the stored checks).
//
// Before integration the identity case runs on 0.56.0 itself (it must hold there by construction; a failure means the
// golden or the C++ identity cut is wrong, not the stage).

#include <cstdint>
#include <map>
#include <set>
#include <string>

#include <doctest/doctest.h>

#include "p6_08a_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-08a 20, 21: shipped seeds 0 to 9 at 512 pass every stored check; the floor holds or records its shortfall") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        CAPTURE(seed);
        const std::string path = p608aapi::generated(seed, 512, p608aapi::shipped(), "shipped");
        p608aprop::check_world(path, p608aapi::shipped());
        const p608a_f::World w = p608a_f::load_world(path);
        CHECK(w.kinds.size() == 29U);   // 11.1 [r2]
        std::set<p608a_f::I64> kinds;
        p608a_f::I64 gentle = 0;
        std::map<p608a_f::I64, p608a_f::I64> temper;
        for (const auto& k : w.kinds) temper[k[0].integer] = k[6].integer;
        for (const auto& p : w.places) {
            kinds.insert(p[1].integer);
            gentle += temper[p[1].integer] != 1 ? 1 : 0;
        }
        // 6.6 with the shipped floor 12 places, 6 kinds, 1 gentle (11.3): reached unless a shortfall is recorded
        CHECK((w.places.size() >= 12U || w.meta_int("creatures.floor_short_places") > 0));
        CHECK((kinds.size() >= 6U || w.meta_int("creatures.floor_short_kinds") > 0));
        CHECK((gentle >= 1 || w.meta_int("creatures.floor_short_gentle") > 0));
        // 21 MT1 at the floor of the poorest world: every 512 world has some mood
        CHECK_FALSE(w.moods.empty());
        // [r2] P-1, P-2 (invariants 2 and 7): one or two friendly creatures and at least three corrupted rows at E
        p608a_f::I64 friendly = 0;
        for (const auto& p : w.places) friendly += temper[p[1].integer] == 3 ? 1 : 0;
        CHECK((friendly >= 1 || w.meta_int("creatures.friendly_short") > 0));
        CHECK(friendly <= 2);
        CHECK((p608a_f::corrupted_at_e(w) >= 3 || w.meta_int("moods.corrupt_floor_short") > 0));
        // [r2] 12a: one T26 row per friendly place with a standing settlement
        CHECK(p608a_f::stored_t26(w).size() <= static_cast<std::size_t>(friendly));
    }
}

TEST_CASE("P6-08a 20 invariant 2: shipped seed 3 at 512 equals its --until plans and --until moods runs") {
    P608A_REQUIRE_INTEGRATED();
    p608aprop::check_until(3, 512, p608aapi::shipped(), "shipped");
}

TEST_CASE("P6-08a 13.4 [r2]: roads-sea seed 8 at 512 keeps every 0.56.0 line but meta, the new tables and the hooks tables, both history reports and the hooks rows of templates 1 to 25") {
    const std::string path = p608aapi::generated(8, 512, p608aapi::shipped_sea(), "sea");
    const std::vector<std::string> want = p608aprop::identity_golden("roads-sea-8-512");
    REQUIRE(want.size() > 40U);
    CHECK(p609a_identity::narrowed(p608aprop::identity_case("roads-sea-8-512", path)) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9
}

#if defined(UNMAPPED_P608A_R4)
// [r4] L-18 (a), (c), (d): property over the worlds of this entry (the same tags, so the worlds are generated once).
TEST_CASE("P6-08a r4 L-18: shipped seeds 0 to 9 at 512: no two friendly places share a region; two T26 rows share a giver only with one standing town") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        CAPTURE(seed);
        const p608a_f::World w = p608a_f::load_world(p608aapi::generated(seed, 512, p608aapi::shipped(), "shipped"));
        for (const std::string& b : p608a_f::friendly_region_problems(w)) FAIL_CHECK(b);
        for (const std::string& b : p608a_f::t26_giver_problems(w)) FAIL_CHECK(b);
        CHECK(p608a_f::t26_text(p608a_f::stored_t26(w)) == p608a_f::t26_text(p608a_f::t26_rows(w)));
    }
}
#endif

}  // TEST_SUITE

TEST_SUITE("creatures-slow" * doctest::skip()) {

TEST_CASE("P6-08a 13.4 (slow) [r2]: shipped seeds 0 to 2 at 1024 keep every 0.56.0 line but meta, the new and the hooks tables, and hooks 1 to 25") {
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        CAPTURE(name);
        const std::string path = p608aapi::generated(seed, 1024, p608aapi::shipped(), "shipped");
        CHECK(p609a_identity::narrowed(p608aprop::identity_case(name, path)) == p609a_identity::narrowed(p608aprop::identity_golden(name)));
        if (p608aapi::live()) p608aprop::check_world(path, p608aapi::shipped());
    }
}

TEST_CASE("P6-08a 20 (slow): shipped seed 3 at 2048 passes every stored check") {
    P608A_REQUIRE_INTEGRATED();
    const std::string path = p608aapi::generated(3, 2048, p608aapi::shipped(), "shipped");
    p608aprop::check_world(path, p608aapi::shipped());
}

}  // TEST_SUITE
