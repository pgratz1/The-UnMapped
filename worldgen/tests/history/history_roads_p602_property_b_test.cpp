// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-property-b` and 19.2 item 13:
// roads-small seeds 5 to 9 at 512 and the roads-sea fixture (19.4) on its seed W = 8, with the witnesses of 19.4. Every case starts with P602_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>

#include "p6_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P6-02 16, 19.2 item 13: roads-small on seeds 5 to 9 at 512") {
    P602_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        const auto W = p602_prop::check_world(p602api::generated(seed, 512, p602api::small_content(), "small"),
                                              p602api::small_content(), "roads-small", "roads-small seed " + std::to_string(seed),
                                              false);
        for (const std::string& x : p602_prop::witnesses(W)) seen.insert(x);
    }
    MESSAGE("witnesses:" << p602_prop::joined(seen));
}

TEST_CASE("P6-02 19.4: roads-sea on its seed W = 8 at 512 (voyages, landfalls, landings, sea routes)") {
    P602_REQUIRE_INTEGRATED();
    // Round two: seeds 0 to 2 hold no harbour (one landmass in reach); seed 8, picked on the reference's replay, holds
    // every sea path (p6_02_roads_reference.ROADS_SEA_W)
    const std::string path = p602api::generated(8, 512, p602api::sea_content(), "sea");
    const auto W = p602_prop::check_world(path, p602api::sea_content(), "roads-sea", "roads-sea seed 8", false);
    p602_prop::golden_case("roads-sea-W-512", path, W);   // 20
    const auto seen = p602_prop::witnesses(W);
    MESSAGE("roads-sea seed 8:" << p602_prop::joined(seen));
    for (const char* x : {"145 peopled", "145 empty", "146", "147", "landing"}) {
        CHECK_MESSAGE(seen.count(x) != 0U, "roads-sea seed 8 holds no [" << x << "]");
    }
}

TEST_CASE("P6-02 L-R14: a town of 99 years is no harbour town, one of 100 is (roads-sea seed 8 at 512)") {
    P602_REQUIRE_INTEGRATED();
    // Witness found by a sweep of roads-sea seeds 0 to 39 at 512 (round four): in seed 8 the first harbour opens on the
    // first town (founded in year 0) the first year the filter lets it. harbour_min_years 100 (shipped; roads-sea does
    // not edit it): the harbour waits for year 100; 99: it opens in year 99, with every earlier event the same.
    std::map<std::string, worldgen::data::Value> e99;
    for (const auto& [k, v] : p602api::fixture("roads-sea")) e99[k] = p503api::V(v);
    e99["harbour_min_years"] = p503api::V(99);
    const worldgen::data::ContentSet c99 = p503api::with_history(p602api::shipped(), "roads", e99);
    REQUIRE(p602api::tuning_of(p602api::sea_content()).at("harbour_min_years") == 100);
    REQUIRE(p602api::tuning_of(c99).at("harbour_min_years") == 99);
    const auto A = p602_check::rows_of(p602api::generated(8, 512, p602api::sea_content(), "sea"));
    const auto B = p602_check::rows_of(p602api::generated(8, 512, c99, "sea-min99"));
    const auto ha = A.of("harbour_built"), hb = B.of("harbour_built");
    REQUIRE_FALSE(ha.empty());
    REQUIRE_FALSE(hb.empty());
    const std::int64_t ea = ha.front(), eb = hb.front();
    const std::int64_t ta = A.one(ea, "settlement"), tb = B.one(eb, "settlement");
    REQUIRE(A.stl(ta) != nullptr);
    const std::int64_t founded = p508_check::I(*A.stl(ta), 6);
    CHECK(ea == eb);
    CHECK(ta == tb);
    CHECK(A.year(ea).value_or(-1) - founded == 100);
    CHECK(B.year(eb).value_or(-1) - founded == 99);
    for (std::int64_t e = 1; e < ea; ++e) {   // the same history before the harbour
        CAPTURE(e);
        CHECK(A.key(e) == B.key(e));
        CHECK(A.year(e) == B.year(e));
    }
    // the property in both worlds: no harbour town younger than the tuning's harbour_min_years
    const auto gr = p602_prop::gate_races(A, p602api::sea_content());
    CHECK(p602_check::lr_violations(A, p602api::tuning_of(p602api::sea_content()), gr) == std::vector<std::string>{});
    CHECK(p602_check::lr_violations(B, p602api::tuning_of(c99), gr) == std::vector<std::string>{});
    // B's first harbour, a town of 99 years, is refused by the shipped threshold
    CHECK_FALSE(p602_check::lr_violations(B, p602api::tuning_of(p602api::sea_content()), gr).empty());
}

}  // TEST_SUITE
