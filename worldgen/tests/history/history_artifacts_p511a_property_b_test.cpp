// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) 16 item 8, part b, and 14, 17 (the cases I3, I4 and the golden file are in the c file): the invariants of 13 on the
// shipped data at 512 (seeds 0 to 9); determinism (artifacts-small-a twice and with 1 and 4 threads); I3 (14: with
// cast_max_permille 0 no event 119 and no cast-out epithet, and the history tables do not depend on the other cast_*
// fields: two worlds that differ only in them are equal table for table); I4 (with corrupt_ruler_sack_permille 0 no
// sacked cites an event 117); resume (P3-04 16.3) of an artifacts-small-a world whose history holds a casting-out; the
// golden file p5-11a-followups.txt (events 119 and the stats of 8.7, written by the reference); and the slow suite
// artifacts-p511a-slow: the shipped data at 1024 on seeds 0 to 19 and `--event-intensity turbulent` on seeds 0 to 4.
// Every case starts with P511A_REQUIRE_INTEGRATED().
//
// The other half of I3 (the tables equal those of the same build with the test removed) needs such a build: the
// reference's I3 replay (p5_11a_followups_reference.py fixtures) checks it.

#include "p5_11a_property_common.hpp"

using namespace p511a_prop;

TEST_SUITE("history") {

TEST_CASE("P5-11a 13, 16 item 8: the shipped data, seeds 0 to 9 at 512: the invariants") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = p503run::world_path(seed, 512);
        check_world(path, conflict_test::shipped(), "shipped seed " + std::to_string(seed));
        MESSAGE("shipped seed " << seed << ":" << stats_line(artifacts_prop::rows_of(path)));
    }
}

TEST_CASE("P5-11a 14: determinism: artifacts-small-a twice and with 1 and 4 threads gives the same tables") {
    P511A_REQUIRE_INTEGRATED();
    const std::string a = p511aapi::generated(4, 512, p511aapi::artifacts_small_a(), "small-a");
    const std::string b = p511aapi::generated(4, 512, p511aapi::artifacts_small_a(), "small-a-again");
    const std::string c = p511aapi::generated(4, 512, p511aapi::artifacts_small_a(), "small-a", 4);
    for (const char* t : HISTORY_TABLES) {
        CAPTURE(t);
        const auto ra = chrono_test::rows_of(chrono_test::open_world(a), t);
        CHECK(ra == chrono_test::rows_of(chrono_test::open_world(b), t));
        CHECK(ra == chrono_test::rows_of(chrono_test::open_world(c), t));
    }
}

TEST_CASE("P5-11a 16 item 8: resume (P3-04 16.3) gives the same world with a casting-out in its history") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string full = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a");
        const p511_check::World w = artifacts_prop::rows_of(full);
        if (w.of("artifact_cast_out").empty()) continue;
        CAPTURE(seed);
        const std::string part = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a", 1, "chronology");
        const eng::Tables resumed = eng::history_stage(
            p511aapi::artifacts_small_a(), eng::inputs_from_world(chrono_test::open_world(part), p511aapi::artifacts_small_a()));
        const eng::Tables stored = engine_test::tables_of_world(chrono_test::open_world(full));
        CHECK(resumed.event == stored.event);
        CHECK(resumed == stored);
        return;
    }
    FAIL("no artifacts-small-a seed 0 to 9 at 512 holds a casting-out: resume not run");
}

}  // TEST_SUITE

TEST_SUITE("artifacts-p511a-slow" * doctest::skip()) {

TEST_CASE("P5-11a 13 (slow): the shipped data at 1024, seeds 0 to 19") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        const std::string path = p503run::world_path(seed, 1024);
        check_world(path, conflict_test::shipped(), "shipped 1024 seed " + std::to_string(seed));
        MESSAGE("shipped 1024 seed " << seed << ":" << stats_line(artifacts_prop::rows_of(path)));
    }
}

TEST_CASE("P5-11a 13 (slow): --event-intensity turbulent at 1024, seeds 0 to 4") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string path =
            p511api::generated(seed, 1024, conflict_test::shipped(), "turbulent", 1, "", "turbulent");
        check_world(path, conflict_test::shipped(), "turbulent 1024 seed " + std::to_string(seed));
    }
}

TEST_CASE("P5-11a 17 (slow): the shipped case of p5-11a-followups.txt (seed 42 at 1024)") {
    P511A_REQUIRE_INTEGRATED();
    if (!fs::exists(golden_path())) return;
    for (const GCase& c : golden()) {
        if (c.data == "shipped") check_golden_case(c);
    }
}

}  // TEST_SUITE
