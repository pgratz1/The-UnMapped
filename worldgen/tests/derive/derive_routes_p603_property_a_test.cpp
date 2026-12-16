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

TEST_CASE("P6-03 L-N6: smooth_cells 0 stores the search's chains; only the road table and meta differ from smoothing on") {
    P603_REQUIRE_INTEGRATED();
    const worldgen::data::ContentSet off = p603api::with_routes(p603api::small_content(), {{"smooth_cells", 0}});
    const p603_f::Tuning t = p603api::routes_tuning(off);
    REQUIRE(t.at("smooth_cells") == 0);
    const std::string path_off = p603api::generated(1, 512, off, "small-1-smooth-off");
    const std::string path_on = p603api::generated(1, 512, p603api::small_content(), "small-1");
    p603_prop::check_world("small-1-smooth-off", path_off, t, "");   // includes: every stored chain is the found chain
    const p603_f::Inputs w_off = p603_f::load_world(path_off, t);
    const p603_f::Inputs w_on = p603_f::load_world(path_on, p603api::routes_tuning(p603api::small_content()));
    REQUIRE(w_off.stored.has_value());
    REQUIRE(w_on.stored.has_value());
    // the port's unsmoothed network on the smoothing-on world's inputs is the off world's table
    CHECK(p603_f::rows_hash(p603_f::network(w_on, false).rows) == p603_f::rows_hash(*w_off.stored));
    // same rows by id, kind, ends, years and tier: smoothing moves cells only
    REQUIRE(w_off.stored->size() == w_on.stored->size());
    std::size_t moved = 0;
    for (std::size_t k = 0; k < w_off.stored->size(); ++k) {
        const p603_f::Row& a = (*w_off.stored)[k];
        const p603_f::Row& b = (*w_on.stored)[k];
        CHECK(a.kind == b.kind);
        CHECK(a.from_settlement == b.from_settlement);
        CHECK(a.to_settlement == b.to_settlement);
        CHECK(a.built_event == b.built_event);
        CHECK(a.ended_year == b.ended_year);
        moved += a.points != b.points ? 1U : 0U;
    }
    CHECK(moved > 0U);
    const auto a = p603_prop::content_hashes(path_off), b = p603_prop::content_hashes(path_on);
    CHECK(a == b);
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
