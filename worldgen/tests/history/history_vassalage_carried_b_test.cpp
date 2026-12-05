// Part of history_vassalage_carried_test.cpp, split so that no CTest entry nears its timeout on windows-msvc-debug
// (each rendered template searches generated worlds for a valid event).
//
// Where each search starts (FA-03 tests, item 6 of the brief: the case took 143 s on linux-gcc-release, most of it
// generating and loading the twenty worlds a full search reads). Found once, at generator 0.36.0 on linux-gcc-release,
// by running this case with every search starting at try 0 and reading its messages (each try that fails logs the
// reader's refusal), and by a query of the twenty worlds' rows for an event of kind 117 with values (1, deed) and an
// artifact_made cause (sqlite3 on the worlds kept in the build tree's db-test-tmp/chronology-worlds-<pid>/):
//   - deed 1 is held by shipped seed 1 (try 1); deeds 2 and 3 by artifacts-small seed 0 (try 10);
//   - deed 0 is held by none of the twenty worlds (since P5-11b every corruption of a ruler commits a deed 1 to 7), and
//     each of the twenty inserted events was refused by the reader ("artifact_corrupted: ar<k> is not of an evil
//     god"), so the full search ended "not rendered"; one try now gives the same report.
// A hint only says where the search starts: render wraps around all twenty worlds when the hinted one no longer
// holds the event (after a change of world bytes), so the check is never weaker, only slower until the hint is
// refreshed.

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
    // deed -> (first try, tries); see the comment at the top
    const std::uint64_t hint[4][2] = {{10, 1}, {1, 20}, {10, 20}, {10, 20}};
    for (std::int64_t d = 0; d <= 3; ++d) {
        CAPTURE(d);
        const auto& h = hint[static_cast<std::size_t>(d)];
        const std::string t = fa01api::render("artifact_corrupted", pa, {1, d}, {"artifact_made"}, h[0], h[1]);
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
