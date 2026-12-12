// P6-03 road network (docs/specs/p6-03-road-network.md r1) 24.1 `worldgen-tests-routes-property-a`, 24.2 item 12:
// the roads-small fixture (P6-02) at 512, seeds 0 to 9: invariants 1 to 10 (p6_03_property_common.hpp), with the
// history identity (9) against the same build's --until history world on seeds 0 and 1, and determinism (11): a
// second run and a run with four threads give the same bytes. (24.1 names one property file for -a and -b; shards
// are by file, so it is two, reading T-9.)

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_03_property_common.hpp"

TEST_SUITE("derive") {

TEST_CASE("P6-03 21: roads-small seeds 0 to 9 at 512 hold invariants 1 to 10") {
    P603_REQUIRE_INTEGRATED();
    const p603_f::Tuning t = p603api::routes_tuning(p603api::small_content());
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string tag = "small-" + std::to_string(seed);
        const std::string path = p603api::generated(seed, 512, p603api::small_content(), tag);
        const std::string hist = seed < 2 ? p603api::generated_until(seed, 512, p603api::small_content(), tag + "-history", "history") : "";
        p603_prop::check_world(tag, path, t, hist);
        const auto w = p603_prop::witnesses(path, t);
        seen.insert(w.begin(), w.end());
    }
    // 24.4: the fixture's witnesses (a missing one is reported, not failed: the lead names where it lives)
    for (const char* want : {"kind 1", "kind 2", "kind 3", "tier 1", "shared", "ford", "bridge", "old road", "tier 2", "tier 3"}) {
        if (seen.count(want) == 0U) MESSAGE("roads-small seeds 0 to 9 at 512 show no witness: " << want);
    }
    CHECK(seen.count("kind 1") == 1U);
    CHECK(seen.count("kind 3") == 1U);
}

TEST_CASE("P6-03 21 invariant 11: two runs and four threads give the same world bytes") {
    P603_REQUIRE_INTEGRATED();
    const std::string a = p603api::generated(3, 512, p603api::small_content(), "det-a", 1);
    const std::string b = p603api::generated(3, 512, p603api::small_content(), "det-b", 1);
    const std::string c = p603api::generated(3, 512, p603api::small_content(), "det-c", 4);
    CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(b));
    CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(c));
}

}  // TEST_SUITE
