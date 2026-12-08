// Spec FA-02 (docs/specs/fa-02-faiths.md r2) test 17.2 item 14, first part: faiths-small on seeds 0 to 9 at 512 (both
// readers, F1 to F10, the invariants of 15, the earlier stages' checks of 15 item 11, the paths shown), one and four
// threads, and the resume (P3-04 16.3) of a world with a hidden row, a faith change and a spread across the resume
// point. Every case starts with FA02_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_02_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-02 15, 17.2 item 14: faiths-small on seeds 0 to 9 at 512") {
    FA02_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = fa02api::generated(seed, 512, fa02api::small_content(), "small");
        const auto w = fa02_prop::check_world(path, fa02api::small_content(), "faiths-small seed " + std::to_string(seed));
        for (const std::string& p : fa02_prop::paths_of(w)) seen.insert(p);
    }
    // 10.2: "so that each new path occurs in a 512 world"
    for (const char* p : {"faiths_changed", "cults_gone_under", "cults_uncovered", "spreads_by_vassal_link"}) {
        CAPTURE(p);
        CHECK(seen.count(p) == 1U);
    }
    std::string all;
    for (const std::string& p : seen) all += " [" + p + "]";
    MESSAGE("paths:" << all);
}

TEST_CASE("FA-02 16: one and four threads give the same world (faiths-small)") {
    FA02_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string a = fa02api::generated(seed, 512, fa02api::small_content(), "small", 1);
        const std::string b = fa02api::generated(seed, 512, fa02api::small_content(), "small", 4);
        CHECK(dbtest::read_file(a) == dbtest::read_file(b));
    }
}

TEST_CASE("FA-02 17.2 item 14: a world resumed from chronology equals the generated one") {
    FA02_REQUIRE_INTEGRATED();
    bool done = false;
    for (std::uint64_t seed = 0; seed < 10 && !done; ++seed) {
        const std::string path = fa02api::generated(seed, 512, fa02api::small_content(), "small");
        const fa02_check::World w = fa02_check::rows_of(path);
        if (w.rows("hidden_in").empty() || w.of("faith_changed").empty() || w.of("cult_spread").empty()) continue;
        CAPTURE(seed);
        fa02_prop::same_tables(path, fa02api::resumed(seed, 512, fa02api::small_content(), "small-resume", 0));
        done = true;
    }
    if (!done) MESSAGE("faiths-small seeds 0 to 9 at 512 hold no world with a hidden row, a change and a spread: not run");
}

}  // TEST_SUITE
