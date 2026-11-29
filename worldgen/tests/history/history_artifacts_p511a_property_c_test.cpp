// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) 14 I3 and I4 and 17: part c of the property tests (the
// other half is history_artifacts_p511a_property_b_test.cpp, with the helpers of p5_11a_property_common.hpp): I3
// (with cast_max_permille 0 no event 119 and no cast-out epithet, and the history tables do not depend on the other
// cast_* fields), I4 (with corrupt_ruler_sack_permille 0 no sacked cites an event 117) and the artifacts-small-a
// cases of the golden file p5-11a-followups.txt. Every case starts with P511A_REQUIRE_INTEGRATED().

#include "p5_11a_property_common.hpp"

using namespace p511a_prop;

TEST_SUITE("history") {

TEST_CASE("P5-11a 14 I3: cast_max_permille 0: no 119, no cast-out epithet; the other cast_* fields change nothing") {
    P511A_REQUIRE_INTEGRATED();
    using p511aapi::V;
    const auto off = p511aapi::artifacts_small_a_with({{"cast_max_permille", V(0)}});
    const auto off2 = p511aapi::artifacts_small_a_with(
        {{"cast_max_permille", V(0)}, {"cast_out_permille", p511aapi::cast_roles(1000, 1000, 1000)},
         {"cast_reign_permille", V(1000)}, {"cast_skill_permille", V(1000)}, {"cast_slayer_permille", V(1000)}});
    for (const std::uint64_t seed : {0U, 3U}) {
        CAPTURE(seed);
        const std::string a = p511aapi::generated(seed, 512, off, "i3-off");
        const std::string b = p511aapi::generated(seed, 512, off2, "i3-off2");
        const p511_check::World w = artifacts_prop::rows_of(a);
        CHECK(w.of("artifact_cast_out").empty());
        for (const auto& [f, r] : w.base.figure) {
            const std::string ep = p511_check::S(*r, 2);
            CHECK((ep != "the Wise" && ep != "the Unbowed" && ep != "the Steadfast"));
        }
        CHECK(w.base.kid.count("artifact_cast_out") == 1U);   // the catalogue row is written
        for (const char* t : HISTORY_TABLES) {
            CAPTURE(t);
            CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
        }
        // the corruptions still happen where the test would have been made
        CHECK_FALSE(w.of("artifact_corrupted").empty());
    }
}

TEST_CASE("P5-11a 14 I4: corrupt_ruler_sack_permille 0: no sacked cites an event 117") {
    P511A_REQUIRE_INTEGRATED();
    using p511aapi::V;
    const auto off = p511aapi::artifacts_small_a_with({{"corrupt_ruler_sack_permille", V(0)}});
    for (const std::uint64_t seed : {0U, 1U, 2U}) {
        CAPTURE(seed);
        const p511_check::World w = artifacts_prop::rows_of(p511aapi::generated(seed, 512, off, "i4-off"));
        CHECK(p511a_check::stat(w, "sacks_by_corrupted_rulers") == 0);
        CHECK(p511a_check::violations(w, p511a_check::tuning_of(off)) == std::vector<std::string>{});
    }
}

TEST_CASE("P5-11a 17: the artifacts-small-a cases of p5-11a-followups.txt (seeds 0 to 9 at 512)") {
    P511A_REQUIRE_INTEGRATED();
    if (!fs::exists(golden_path())) {
        MESSAGE("p5-11a-followups.txt absent (recorded at integration): skipped");
        return;
    }
    std::size_t k = 0;
    for (const GCase& c : golden()) {
        if (c.data != "artifacts-small-a" || c.size == 0) continue;
        ++k;
        check_golden_case(c);
    }
    if (k == 0U) MESSAGE("p5-11a-followups.txt holds no world case yet (fixture lines only before integration)");
}

}  // TEST_SUITE
