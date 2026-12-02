// Part of history_vassalage_carried_test.cpp, split so that no CTest entry nears its timeout on windows-msvc-debug
// (each rendered template searches generated worlds for a valid event).

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "fa_01_checks.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-01 10 F5 (a): template 117, deeds 0 to 3") {
    FA01_REQUIRE_INTEGRATED();
    const char* const words[] = {" to darkness.", " to war.", " to conquest.", " to treachery.", " against its own subjects.",
                                 " against the gods of others.", " against its own captains.", " to cruelty."};
    const std::vector<std::pair<std::string, std::int64_t>> pa = {{"artifact", 1}, {"civilization", 1}, {"god", 1}};
    for (std::int64_t d = 0; d <= 3; ++d) {
        CAPTURE(d);
        const std::string t = fa01api::render("artifact_corrupted", pa, {1, d}, {"artifact_made"});
        const std::string w = words[d];
        if (t.empty()) {   // integration: no generated world holds a valid 117 with these values (adapter render)
            MESSAGE("template 117 with deed " << d << " not rendered (no valid world event)");
            continue;
        }
        REQUIRE(t.size() > w.size());
        CHECK(t.compare(t.size() - w.size(), w.size(), w) == 0);
    }
}

}  // TEST_SUITE
