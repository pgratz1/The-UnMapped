// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1) 14 item 7, part c, and 12, 15: determinism (artifacts-small twice and
// with 1 and 4 threads); I5 on rows (every deed weight 0 and cast_repeat_permille 0: no deed, no tyranny, every value
// deed, driven and turned 0, no betrayal of motive 4, the catalogue rows still written); resume (P3-04 16.3) of an
// artifacts-small world whose history holds a deed war; the artifacts-small cases of the golden file
// p5-11b-dark-deed.txt (written by the reference at integration). Every case starts with P511B_REQUIRE_INTEGRATED().
//
// The other half of I5 (every history table equal to the same build with the deed code removed, but for the
// exceptions 12 names) needs such a build: the reference's I5 replay (p5_11b_dark_deed_reference.py fixtures) checks
// it.

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "p5_11b_property_common.hpp"

using namespace p511b_prop;

TEST_SUITE("history") {

TEST_CASE("P5-11b 12, 14 item 7: determinism: artifacts-small twice and with 1 and 4 threads gives the same tables") {
    P511B_REQUIRE_INTEGRATED();
    const std::string a = p511bapi::generated(4, 512, p511bapi::artifacts_small(), "small");
    const std::string b = p511bapi::generated(4, 512, p511bapi::artifacts_small(), "small-again");
    const std::string c = p511bapi::generated(4, 512, p511bapi::artifacts_small(), "small", 4);
    CHECK_FALSE(artifacts_prop::rows_of(a).of("artifact_corrupted").empty());
    for (const char* t : HISTORY_TABLES) {
        CAPTURE(t);
        const auto ra = chrono_test::rows_of(chrono_test::open_world(a), t);
        CHECK(ra == chrono_test::rows_of(chrono_test::open_world(b), t));
        CHECK(ra == chrono_test::rows_of(chrono_test::open_world(c), t));
    }
}

TEST_CASE("P5-11b 12 I5: deeds off and no rising sight: no deed event, every new value 0, the catalogue kept") {
    P511B_REQUIRE_INTEGRATED();
    const worldgen::data::ContentSet off =
        p511bapi::artifacts_small_with([] {
            auto e = p511bapi::all_weights(0);
            e["cast_repeat_permille"] = p511bapi::V(0);
            return e;
        }());
    for (const std::uint64_t seed : {0U, 3U}) {
        CAPTURE(seed);
        const std::string path = p511bapi::generated(seed, 512, off, "i5-off");
        check_world(path, off, "deeds off seed " + std::to_string(seed));
        const p511_check::World w = artifacts_prop::rows_of(path);
        CHECK(w.base.kid.count("tyranny") == 1U);   // the catalogue row is written
        CHECK(w.of("tyranny").empty());
        CHECK_FALSE(w.of("artifact_corrupted").empty());   // the corruptions still happen
        for (const std::int64_t e : w.of("artifact_corrupted")) CHECK(w.val(e, "deed") == 0);
        for (const std::int64_t e : w.of("exiled")) CHECK(w.val(e, "driven") == 0);
        for (const std::int64_t e : w.of("people_expelled")) CHECK(w.val(e, "turned") == 0);
        for (const std::int64_t e : w.of("alliance_betrayed")) CHECK(w.val(e, "motive") != p511bapi::MOTIVE_TURNED);
        CHECK(p511b_check::stat(w, "dark_deeds") == 0);
    }
}

TEST_CASE("P5-11b 14 item 7: resume (P3-04 16.3) gives the same world with a deed war in its history") {
    P511B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string full = p511bapi::generated(seed, 512, p511bapi::artifacts_small(), "small");
        const p511_check::World w = artifacts_prop::rows_of(full);
        bool war = false;
        for (const auto& [e, x] : p511b_check::deed_events(w)) war = war || (w.val(e, "deed") == 1 && x != 0);
        if (!war) continue;
        CAPTURE(seed);
        const std::string part = p511bapi::generated(seed, 512, p511bapi::artifacts_small(), "small", 1, "chronology");
        const eng::Tables resumed = eng::history_stage(
            p511bapi::artifacts_small(), eng::inputs_from_world(chrono_test::open_world(part), p511bapi::artifacts_small()));
        const eng::Tables stored = engine_test::tables_of_world(chrono_test::open_world(full));
        CHECK(resumed.event == stored.event);
        CHECK(resumed == stored);
        return;
    }
    FAIL("no artifacts-small seed 0 to 9 at 512 holds a deed war: resume not run");
}

TEST_CASE("P5-11b 15: the artifacts-small cases of p5-11b-dark-deed.txt (seeds 0 to 9 at 512)") {
    P511B_REQUIRE_INTEGRATED();
    if (!fs::exists(golden_path())) {
        MESSAGE("p5-11b-dark-deed.txt absent (recorded at integration): skipped");
        return;
    }
    std::size_t k = 0;
    for (const GCase& c : golden()) {
        if (c.data != "artifacts-small" || c.size == 0) continue;
        ++k;
        check_golden_case(c);
    }
    if (k == 0U) MESSAGE("p5-11b-dark-deed.txt holds no world case (recorded with --inputs at integration)");
}

}  // TEST_SUITE
