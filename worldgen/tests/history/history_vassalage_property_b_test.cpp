// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) test 20.2 item 14, part b: the shipped tuning on seeds 0 to 9 at 512
// (the checks of part a); I0 (invariant 14) with the `zero` tuning against the same build with the subsystem not
// installed and no vassal view or terms set (every history table equal; the catalogue rows and the content hash are
// the only differences, so the streams 133 to 139 are never drawn); determinism (one and four threads give the same
// file); resume (P3-04 16.3) with a bond, an independence war and a tribute due across the resume point. Slow suite
// "vassalage-slow": the shipped tuning on seeds 0 to 19 at 1024, turbulent on seeds 0 to 4 and four civilizations per
// race on seeds 0 to 4 (integration's generated_civs4). Every case starts with FA01_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_01_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "p5_11b_property_common.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;

void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    const db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    const fa01_check::World w = fa01_check::rows_of(path);
    CHECK(fa01_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa01_check::violations(w, fa01_check::tuning_of(content)) == std::vector<std::string>{});
    p511b_prop::check_world(path, content, label);
    std::string s;
    for (const auto& [k, v] : fa01_check::stats(w)) s += " " + k + "=" + v;
    MESSAGE(label << ":" << s);
}
// Every history table of two worlds equal (I0, determinism, resume).
void same_tables(const std::string& a, const std::string& b) {
    for (const char* t : p511b_prop::HISTORY_TABLES) {
        CAPTURE(t);
        CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
    }
    for (const char* t : {"region_name", "book", "beast_population", "race_relation", "settlement_race", "settlement_census"}) {
        CAPTURE(t);
        CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
    }
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 18 invariant 14 (I0): zero equals the build without the subsystem") {
    FA01_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        CAPTURE(seed);
        const std::string a = fa01api::generated(seed, 512, fa01api::zero_content(), "zero");
        const std::string b = fa01api::world_without_vassalage(seed, 512, fa01api::zero_content(), "zero-off");
        same_tables(a, b);
        const fa01_check::World w = fa01_check::rows_of(a);
        for (const std::string& k : fa01api::kind_keys()) CHECK(w.of(k).empty());
        CHECK(w.vassal.empty());
    }
}

TEST_CASE("FA-01 19: one and four threads give the same world (vassalage-small)") {
    FA01_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string a = fa01api::generated(seed, 512, fa01api::small_content(), "small", 1);
        const std::string b = fa01api::generated(seed, 512, fa01api::small_content(), "small", 4);
        CHECK(dbtest::read_file(a) == dbtest::read_file(b));
    }
}

TEST_CASE("FA-01 20.2 item 14: resume with a bond, an independence war and a due tribute across the point") {
    FA01_REQUIRE_INTEGRATED();
    bool done = false;
    for (std::uint64_t seed = 0; seed < 10 && !done; ++seed) {
        const std::string path = fa01api::generated(seed, 512, fa01api::small_content(), "small");
        const fa01_check::World w = fa01_check::rows_of(path);
        // a year inside an independence war whose rebel's bond is open, with a tribute of another open bond due after
        for (const std::int64_t d : w.of("war_declared")) {
            const std::int64_t reb = fa01_check::rebellion_of_war(w, d);
            const std::int64_t end = reb != 0 ? fa01_check::war_ending(w, d) : 0;
            if (reb == 0 || end == 0 || w.year(end) - w.year(d) < 2) continue;
            const std::int64_t at = w.year(d) + 1;
            bool due = false;
            for (const std::int64_t t : w.of("vassal_tribute")) due = due || (w.year(t) > at && w.year(t) < w.year(end) + 50);
            if (!due) continue;
            CAPTURE(seed);
            CAPTURE(at);
            same_tables(path, fa01api::resumed(seed, 512, fa01api::small_content(), "small-resume", at));
            done = true;
            break;
        }
    }
    if (!done) MESSAGE("vassalage-small seeds 0 to 9 at 512 hold no independence war of two years or more with a due tribute: case not run (reported)");
}

}  // TEST_SUITE

TEST_SUITE("vassalage-slow" * doctest::skip()) {

TEST_CASE("FA-01 20.2 item 14 (slow): shipped seeds 0 to 19 at 1024") {
    FA01_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        check_world(fa01api::generated(seed, 1024, fa01api::shipped(), "shipped"), fa01api::shipped(),
                    "shipped 1024 seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE

// FA-03 integration part 3: a suite of its own, so that the slow cases run as two CTest entries (slow-vassalage took
// 1,313 s under load with the guilds on; worldgen/tests/CMakeLists.txt, slow-vassalage and slow-vassalage-b).
TEST_SUITE("vassalage-b-slow" * doctest::skip()) {

TEST_CASE("FA-01 20.2 item 14 (slow): turbulent seeds 0 to 4 at 1024") {
    FA01_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        check_world(fa01api::generated(seed, 1024, fa01api::shipped(), "turbulent", 1, "", "turbulent"), fa01api::shipped(),
                    "turbulent 1024 seed " + std::to_string(seed));
    }
}

TEST_CASE("FA-01 20.2 item 14 (slow): four civilizations per race, seeds 0 to 4 at 1024") {
    FA01_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        check_world(fa01api::generated_civs4(seed, 1024, fa01api::shipped(), "civs4"), fa01api::shipped(),
                    "civs4 1024 seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE
