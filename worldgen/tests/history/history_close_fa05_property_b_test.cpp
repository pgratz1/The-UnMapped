// Spec FA-05 (docs/specs/fa-05-stage-close.md r1) 16.1 and 16.2 item 8, part b: shipped on seeds 0 to 9 at 512 (14 with
// item 8's budget), threads 1 and 4, and the slow suite `close-fa05-slow` (shipped seeds 0 to 19 at 1024 with the golden
// cases shipped-0-1024 and shipped-1-1024; `turbulent` and civs4 seeds 0 to 4 at 1024; --history-span 12000 seeds 0 to 2
// at 512 with GU0's capital rule and its exemptions checked from the rows, item 42 of 0). Every case starts with
// FA05_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>

#include "fa_05_checks.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-05 14, 16.2 item 8: shipped on seeds 0 to 9 at 512") {
    FA05_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const auto w = fa05_prop::check_world(fa05api::generated(seed, 512, fa05api::shipped(), "shipped"),
                                              fa05api::shipped(), "shipped seed " + std::to_string(seed), false, true);
        for (const std::string& p : fa05_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa04_prop::joined(seen));
}

TEST_CASE("FA-05 15: the same world with 1 and 4 threads") {
    FA05_REQUIRE_INTEGRATED();
    fa05_prop::same_tables(fa05api::generated(3, 512, fa05api::small_content(), "small"),
                           fa05api::generated(3, 512, fa05api::small_content(), "small", 4));
}

}  // TEST_SUITE

TEST_SUITE("close-fa05-slow" * doctest::skip()) {

TEST_CASE("FA-05 16.1 (slow): shipped at 1024, seeds 0 to 19, with the golden cases") {
    FA05_REQUIRE_INTEGRATED();
    std::int64_t most = 0, betrayed = 0, closed = 0;
    for (std::uint64_t seed = 0; seed <= 19; ++seed) {
        const auto w = fa05_prop::check_world(fa05api::generated(seed, 1024, fa05api::shipped(), "shipped"),
                                              fa05api::shipped(), "shipped 1024 seed " + std::to_string(seed), false, true);
        if (seed <= 1) fa05_prop::golden_case("shipped-" + std::to_string(seed) + "-1024", w);
        most = std::max<std::int64_t>(most, static_cast<std::int64_t>(w.order_events().size()));
        const auto [b, c] = fa05_check::betrayal_share(w);
        betrayed += b;
        closed += c;
    }
    MESSAGE("OB5: most order events in a default 1024 world of seeds 0 to 19: " << most << "; B1 (3.3) on them: "
                                                                                  << betrayed << "/" << closed);
}

TEST_CASE("FA-05 16.1 (slow): turbulent and civs4 at 1024, seeds 0 to 4") {
    FA05_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const auto t = fa05_prop::check_world(fa05api::generated_turbulent(seed, 1024, fa05api::shipped(), "turbulent"),
                                              fa05api::shipped(), "turbulent 1024 seed " + std::to_string(seed), false);
        const auto c = fa05_prop::check_world(fa05api::generated_civs4(seed, 1024, fa05api::shipped(), "civs4"),
                                              fa05api::shipped(), "civs4 1024 seed " + std::to_string(seed), false);
        MESSAGE("seed " << seed << ": turbulent " << t.order_events().size() << ", civs4 " << c.order_events().size()
                        << " order events (reported)");
    }
}

TEST_CASE("FA-05 16.1 (slow, item 42 of 0): --history-span 12000 at 512, seeds 0 to 2: GU0's capital rule") {
    FA05_REQUIRE_INTEGRATED();
    const fa03_check::Limits lim = fa03_check::limits_of(fa05api::shipped());
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const std::string path = fa05api::generated_span(seed, 512, 12000, fa05api::shipped(), "span12000");
        REQUIRE_FALSE(path.empty());
        const auto w = fa05_prop::check_world(path, fa05api::shipped(), "span 12000 seed " + std::to_string(seed), false);
        CHECK(w.x.E() == 12000);
        std::vector<std::string> gu0;
        for (const std::string& m : fa03_check::violations(w.x, lim)) {
            if (m.rfind("1:", 0) == 0 || m.rfind("2:", 0) == 0 || m.rfind("1, 6:", 0) == 0) gu0.push_back(m);
        }
        CHECK(gu0 == std::vector<std::string>{});   // six guilds, and every standing capital holds its side's guilds
    }
}

}  // TEST_SUITE
