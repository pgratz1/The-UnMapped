// Spec FA-03a (docs/specs/fa-03a-guild-followups.md r1) 7.2 item 11, part b: shipped on seeds 0 to 9 at 512, the
// threads case, the `zero` case (invariant 9, I0), and the slow suite `guilds-fa03a-slow` (shipped seeds 0 to 19 at
// 1024 and civs4 seeds 0 to 4). Each world: the checks of fa_03a_property_common.hpp; RB2 (8.1) is printed, not judged
// (validation's). Every case starts with FA03A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_03a_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-03a 6, 7.2 item 11: shipped on seeds 0 to 9 at 512") {
    FA03A_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    std::int64_t late = 0;
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string path = fa03aapi::generated(seed, 512, fa03aapi::shipped(), "shipped");
        const auto w = fa03a_prop::check_world(path, fa03aapi::shipped(), "shipped seed " + std::to_string(seed), seed < 2);
        late += fa03a_prop::after_close(w, fa03aapi::shipped());
        for (const std::string& p : fa03a_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("RB2 (validation): 132 after Y_late, not in E - 1: " << late);
    MESSAGE("paths:" << fa03a_prop::joined(seen));
}

TEST_CASE("FA-03a 2.3: the same world with 1 and 4 threads") {
    FA03A_REQUIRE_INTEGRATED();
    fa03_prop::same_tables(fa03aapi::generated(3, 512, fa03aapi::small_content(), "small"),
                           fa03aapi::generated(3, 512, fa03aapi::small_content(), "small", 4));
}

TEST_CASE("FA-03a 6 item 9 (I0): with `zero` the guilds write nothing and the history equals a run without them") {
    FA03A_REQUIRE_INTEGRATED();
    const std::string path = fa03aapi::generated(0, 512, fa03aapi::zero_content(), "zero");
    const fa03_check::World w = fa03_check::rows_of(path);
    CHECK(w.guild_events().empty());
    CHECK(w.guilds().empty());
    const std::string without = fa03api::world_without_guilds(0, 512, fa03aapi::zero_content(), "fa03a-zero-without");
    if (without.empty()) {
        MESSAGE("I0: no world without GuildsSubsystem (integration seam world_without_guilds): comparison not run");
        return;
    }
    fa03_prop::same_tables(path, without);
}

}  // TEST_SUITE

TEST_SUITE("guilds-fa03a-slow" * doctest::skip()) {

TEST_CASE("FA-03a 7.2 item 11 (slow): shipped at 1024, seeds 0 to 19") {
    FA03A_REQUIRE_INTEGRATED();
    std::int64_t late = 0;
    for (std::uint64_t seed = 0; seed <= 19; ++seed) {
        const auto w = fa03a_prop::check_world(fa03aapi::generated(seed, 1024, fa03aapi::shipped(), "shipped"),
                                               fa03aapi::shipped(), "shipped 1024 seed " + std::to_string(seed), false);
        late += fa03a_prop::after_close(w, fa03aapi::shipped());
    }
    MESSAGE("RB2 (validation): 132 after Y_late, not in E - 1, in 20 worlds: " << late);
}

TEST_CASE("FA-03a 7.2 item 11 (slow): civs4 at 1024, seeds 0 to 4") {
    FA03A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        fa03a_prop::check_world(fa03aapi::generated_civs4(seed, 1024, fa03aapi::shipped(), "civs4"), fa03aapi::shipped(),
                                "civs4 1024 seed " + std::to_string(seed), false);
    }
}

}  // TEST_SUITE
