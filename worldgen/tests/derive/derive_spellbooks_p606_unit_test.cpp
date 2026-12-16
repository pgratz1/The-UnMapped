// P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1) 16.1 items 2 to 6, CTest entry `worldgen-tests-spellbooks-unit`:
// the hand-made grids of worldgen/tests/data/spellbooks/grids.txt (places 1 to 5 with their conditions true and false,
// guilds by founder and by chapter in force at y, opened in y and closed in y, a wild tower, lore and other faiths, two
// sanctums, an ended following, each switch at 0; the fate table F1 to F4 with tower endings 4, 5 and 7, a suppressed
// temple, an overrun and an abandoned town, F1 to a standing capital, F2 for a sacker ended, a capital ruined, capital 0
// and C = u, plunder 0; duplicates; the remnant and remnant 0; a world with no book; a caster with three books, a tomb
// with an artifact goal, two casters dying in one event (L-S6) and P6-04 7.1's fallback tomb).
//
// Runs now: the golden's grid lines (written by the reference) against the hand-worked `expect` lines, and the coverage
// of every grid. After integration: the stage's own derive_spellbooks on each grid against the golden's lines.

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "p6_06_api.hpp"

TEST_SUITE("spellbooks") {

TEST_CASE("P6-06 16.1 items 2 to 6: the golden's grid lines are the hand-worked expect lines") {
    const auto expects = p606_f::grid_expects();
    REQUIRE(expects.size() == p606_f::grid_names().size());
    for (const std::string& name : p606_f::grid_names()) {
        CAPTURE(name);
        CHECK(p606_f::grid_results(name) == expects.at(name));
        CHECK_FALSE(expects.at(name).empty());
    }
}

TEST_CASE("P6-06 16.1 items 2 to 6: every case the spec names has a grid") {
    const auto names = p606_f::grid_names();
    for (const char* g : {"written-wild", "tomb-off", "no-tomb", "tomb-artifact", "library", "three-books", "two-deaths", "tomb-shared",
                          "guild-founder", "coven-founder", "guild-company", "guild-nohouse", "guild-moved", "guild-off", "chapter",
                          "chapter-opened-in-y", "chapter-closed-in-y", "chapter-wild", "founder-and-chapter", "lore", "lore-faith-changed",
                          "non-lore", "lore-off", "faith-later", "faith-closed-in-y", "two-faiths", "temple-suppressed", "sanctums",
                          "sanctum-ended-following", "sanctum-off", "tower-ended-4", "tower-ended-5", "tower-ended-7", "overrun", "abandoned",
                          "sacked", "sacked-sacker-ended", "sacked-capital-ruined", "sacked-capital-zero", "sacked-own-capital",
                          "sacked-plunder-off", "two-to-one", "remnant", "remnant-off", "no-book"}) {
        CHECK_MESSAGE(std::find(names.begin(), names.end(), g) != names.end(), "no grid " << g);
    }
    // each state appears in some grid's rows, and each place
    std::vector<bool> place(7, false), state(5, false);
    for (const std::string& name : names) {
        for (const std::string& l : p606_f::grid_results(name)) {
            const auto t = p606_f::tokens(l);
            if (t[0] != "row") continue;
            place.at(static_cast<std::size_t>(std::stoi(t[3]))) = true;
            state.at(static_cast<std::size_t>(std::stoi(t[4]))) = true;
        }
    }
    for (int k = 1; k <= 6; ++k) CHECK_MESSAGE(place[static_cast<std::size_t>(k)], "place " << k);
    for (int k = 1; k <= 4; ++k) CHECK_MESSAGE(state[static_cast<std::size_t>(k)], "state " << k);
}

TEST_CASE("P6-06 4 to 6: derive_spellbooks on each grid gives the golden's lines") {
    P606_REQUIRE_INTEGRATED();
    for (const std::string& name : p606_f::grid_names()) {
        CAPTURE(name);
        const auto got = p606api::engine_grid_lines(name);
        REQUIRE(got.has_value());
        CHECK(*got == p606_f::grid_results(name));
    }
}

}  // TEST_SUITE
