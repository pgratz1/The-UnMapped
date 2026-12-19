// P6-08c kit character and the faerie veil [C] (docs/specs/p6-08b-richer-race-kits.md r4), 25.6
// `worldgen-tests-plans-p608c-property-b`: shipped seeds 5 to 9 at 512 meet invariants 1 to 26 and seed 5 gives the same
// tables at 1 and 4 threads; every [C] fixture world meets its invariants (plans-055: 1 to 15 and 18) and holds the
// fact it was made for (25.6).

#include <doctest/doctest.h>

#include "p6_08c_property_common.hpp"

using namespace p608cprop;

TEST_SUITE("derive") {

TEST_CASE("P6-08c 22 (part b): shipped seeds 5 to 9 at 512 meet invariants 1 to 26; seed 5 is the same at 1 and 4 threads") {
    P608C_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) {
        const std::string tag = "shipped-" + std::to_string(seed);
        check_world(tag, p608capi::generated(seed, 512, p608api::shipped(), tag));
    }
    check_threads(5, "shipped-5");
}

TEST_CASE("P6-08c 22, 25.6 (part b): the [C] fixtures meet their invariants and show their facts") {
    P608C_REQUIRE_INTEGRATED();
    for (const auto& g : p608capi::golden_cases()) {
        if (g.fixture == "small" || g.fixture == "ferry") continue;
        const std::string path = p608capi::golden_world(g);
        const Scan056 c = check_world(g.name, path, g.fixture != "055");
        const World w = load_world(path);
        CAPTURE(g.name);
        if (g.fixture == "055") {
            for (const auto& r : w.plan_rows) {
                CHECK(r[20].integer == 0);
                CHECK(r[21].integer == 0);
                CHECK(r[22].integer == 0);
            }
            CHECK(c.towers == 0);
            CHECK(c.arcs == 0);
            CHECK(c.trunks == 0);
        }
        if (g.fixture == "gate-only") CHECK(meta_int(w, "plans.gate_only", 0) > 0);
        if (g.fixture == "veil") CHECK(c.veiled > 0);
        if (g.fixture == "great") CHECK(c.great > 0);
        if (g.fixture == "needle") CHECK(meta_int(w, "plans.needle_capped", 0) > 0);
        if (g.fixture == "great") CHECK(c.governing > 0);   // r4: towns keep great_town 0 and take governing houses
        if (g.fixture == "trade") {   // r4: halls per 1000 people, shop rows by the floor, halls and shops in villages
            CHECK(c.guild_halls > 0);
            CHECK(c.shop_rows > 0);
        }
    }
}

}  // TEST_SUITE
