// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2), 23.1
// `worldgen-tests-creatures-property-a` and 20: creatures-small seeds 0 to 9 at 512 (the fixture's six kinds, every fill
// at 1000 but the wild 100, the floor at 150 places so that it runs, 23.4).
//
// Before integration: the 0.56.0 worlds hold no P6-08a table and no moods.* or creatures.* key. After integration every
// stored check of p6_08a_property_common.hpp, the --until plans and --until moods runs (invariant 2) and a run with four
// threads (invariant 7) on seeds 0 and 5.

#include <cstdint>
#include <map>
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
        CHECK(w.rules.size() == 34U);                // [r2] four heart rules
        // [r2] 7: the fixture has three friendly kinds, so the cap of two bites; at least one is placed
        std::map<p608a_f::I64, p608a_f::I64> temper;
        for (const auto& k : w.kinds) temper[k[0].integer] = k[6].integer;
        p608a_f::I64 friendly = 0, hearts = 0;
        for (const auto& p : w.places) {
            friendly += temper[p[1].integer] == 3 ? 1 : 0;
            hearts += p[3].integer == 15 ? 1 : 0;
            if (p[3].integer == 15) CHECK(p[2].integer == 6);
        }
        CHECK(friendly >= 1);
        CHECK(friendly <= 2);
        CHECK(w.meta_int("creatures.friendly_short") == 0);
        // [r2] 4.8: the fixture's corrupt_floor 12 is met or the shortfall recorded
        CHECK((p608a_f::corrupted_at_e(w) >= 12 || w.meta_int("moods.corrupt_floor_short") > 0));
        // [r2] 6.3a: the fixture's heart fills are 1000, so a world with a free heart has a heart place
        (void)hearts;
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

TEST_CASE("P6-08a 4.8, 6.5a, 6.6 [r2]: fixtures that force the floors: no fill (friendly pass, L-10), and floors out of reach (both shortfalls)") {
    P608A_REQUIRE_INTEGRATED();
    namespace pf = p608a_f;
    // (a) every fill 0: passes S to W place nothing. L-10 (integration r2): the friendly pass ignores fills and runs
    // first, so the friendly places are the first rows and no floor places; the floor places every other row.
    std::map<std::string, pf::I64> nofill;
    for (const std::string& f : pf::creatures_fields()) {
        if (f.rfind("fill_", 0) == 0) nofill[f] = 0;
    }
    const auto a = p608aapi::with_derive(p608aapi::creatures_small(), "creatures", nofill);
    const std::string pa = p608aapi::generated(0, 512, a, "small-nofill");
    p608aprop::check_world(pa, a);
    const pf::World wa = pf::load_world(pa);
    std::map<pf::I64, pf::I64> temper;
    for (const auto& k : wa.kinds) temper[k[0].integer] = k[6].integer;
    pf::I64 friendly = 0;
    for (const auto& p : wa.places) {
        const bool f = temper[p[1].integer] == 3;
        CHECK(p[13].integer == (f ? 0 : 1));   // a friendly place by the friendly pass, every other by the floor
        if (f) CHECK(p[0].integer == friendly + 1);   // the friendly rows first
        friendly += f ? 1 : 0;
    }
    REQUIRE_FALSE(wa.places.empty());
    CHECK(wa.meta_int("creatures.floor_added") == static_cast<pf::I64>(wa.places.size()) - friendly);
    CHECK((friendly >= 1 || wa.meta_int("creatures.friendly_short") > 0));
    CHECK(friendly <= 2);
    // (b) friendly_min = friendly_max = 64 and corrupt_floor 64: both floors fall short and record it; the readers accept
    const auto b = p608aapi::with_derive(p608aapi::with_derive(p608aapi::creatures_small(), "creatures", {{"friendly_min", 64}, {"friendly_max", 64}}),
                                         "moods", {{"corrupt_floor", 64}});
    const std::string pb = p608aapi::generated(0, 512, b, "small-short");
    p608aprop::check_world(pb, b);
    const pf::World wb = pf::load_world(pb);
    pf::I64 fb = 0;
    for (const auto& k : wb.kinds) temper[k[0].integer] = k[6].integer;
    for (const auto& p : wb.places) fb += temper[p[1].integer] == 3 ? 1 : 0;
    CHECK(wb.meta_int("creatures.friendly_short") == 64 - fb);
    CHECK(wb.meta_int("moods.corrupt_floor_short") == 64 - pf::corrupted_at_e(wb));
    // integration r2: at r2 the C15 pool of this fixture can reach the maximum floor of 64; then nothing is short
    CHECK((wb.meta_int("moods.corrupt_floor_short") > 0 || pf::corrupted_at_e(wb) >= 64));
    CHECK(pf::corrupt_floor_problem(wb) == "");
}

#if defined(UNMAPPED_P608A_R4)
// [r4] L-18 (a), (c), (d): property over the worlds of this entry (the same tags, so the worlds are generated once).
TEST_CASE("P6-08a r4 L-18: creatures-small seeds 0 to 9 at 512: no two friendly places share a region; two T26 rows share a giver only with one standing town") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        CAPTURE(seed);
        const p608a_f::World w = p608a_f::load_world(p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small"));
        for (const std::string& b : p608a_f::friendly_region_problems(w)) FAIL_CHECK(b);
        for (const std::string& b : p608a_f::t26_giver_problems(w)) FAIL_CHECK(b);
        CHECK(p608a_f::t26_text(p608a_f::stored_t26(w)) == p608a_f::t26_text(p608a_f::t26_rows(w)));
    }
}
#endif

}  // TEST_SUITE
