// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) 17: part d of the property tests, split from
// history_artifacts_p511a_property_c_test.cpp so that no CTest entry nears its timeout on windows-msvc-debug: the
// artifacts-small-a cases of the golden file p5-11a-followups.txt. Every case starts with P511A_REQUIRE_INTEGRATED().

#include "p5_11a_property_common.hpp"

using namespace p511a_prop;

TEST_SUITE("history") {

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
