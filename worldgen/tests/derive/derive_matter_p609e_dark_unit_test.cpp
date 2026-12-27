// P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2), 24 `worldgen-tests-matter-dark-rumours-unit`:
// the grids `dark-*` (9.6: each step of DARK, the camp, the victim, the reach, a good god, an ended cult, a thing
// contained and at large) and `rumours*` (12.5) of grids-sides.txt through `derive_matters`, and `dark_side` and
// `heard_in` of the index on a shipped world.
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md).

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09e_api.hpp"
#include "p6_09e_grid_checks.hpp"

namespace {

using namespace p609e_f;

bool dark_or_rumours(const std::string& name) { return name.rfind("dark-", 0) == 0 || name.rfind("rumours", 0) == 0; }

}  // namespace

TEST_SUITE("matter-dark-rumours-unit") {

TEST_CASE("P6-09e 9.6: in the golden a dark side exists exactly where the hand fixture says, and unleash only on it") {
    std::size_t n = 0;
    for (const Grid& g : grids()) {
        if (g.name.rfind("dark-", 0) != 0) continue;
        CAPTURE(g.name);
        ++n;
        const auto gold = grid_results(g.name);
        const auto dark = p609b_f::lines_with(gold, "dark m1 ");
        std::vector<std::string> rule11, unleash_sides, unleash_endings;
        for (const std::string& l : gold) {
            const auto t = tokens(l);
            if (t.at(0) == "side" && t.at(4) == "11") rule11.push_back(l);
            if (t.at(0) == "side" && t.at(8) == "12") unleash_sides.push_back(l);
            if (t.at(0) == "ending" && t.at(4) == "12") unleash_endings.push_back(l);
        }
        CHECK(dark.size() == rule11.size());   // the DARK step is printed exactly when a side of rule 11 is stored
        CHECK(rule11.size() <= 1U);
        for (const std::string& l : unleash_sides) CHECK_MESSAGE(tokens(l).at(4) == "11", l);
        CHECK(unleash_endings.size() == unleash_sides.size());
        for (const std::string& l : unleash_endings) {
            const auto t = tokens(l);
            CHECK_MESSAGE(t.at(12) == "2", l);                        // seal 2
            CHECK_MESSAGE(t.at(14) == tokens(rule11.at(0)).at(2), l); // its side is the dark side
        }
        if (!dark.empty()) {   // a contained thing gives unleash; one at large keep (a monster) or possess (a relic)
            const bool contained = tokens(dark[0]).at(5) == "1";
            CHECK((tokens(rule11.at(0)).at(8) == "12") == contained);
        }
    }
    CHECK(n >= 12U);
}

TEST_CASE("P6-09e 12.5: in the golden every rumour row obeys the rule's bounds") {
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        const auto gold = grid_results(g.name);
        std::map<std::string, int> per_side;
        std::set<std::string> seen;
        for (const std::string& l : p609b_f::lines_with(gold, "rumour ")) {
            const auto t = tokens(l);   // rumour m<id> <seq> side <s> source <c> town <u> point <t>:<id> place <seq>
            CHECK_MESSAGE(seen.insert(t.at(1) + " " + t.at(4) + " " + t.at(8)).second, l);
            ++per_side[t.at(1) + " " + t.at(4)];
            if (t.at(4) == "0") CHECK_MESSAGE(t.at(6) == "3", l);
        }
        for (const auto& [side, rows] : per_side) {
            if (side.substr(side.find(' ') + 1) != "0") CHECK_MESSAGE(rows <= 3, side);   // rumours_per_side is at most 3
        }
    }
}

TEST_CASE("P6-09e 9.6, 12.5: the engine gives the golden's lines on the dark and rumour grids") {
    P609E_REQUIRE_INTEGRATED();
    for (const Grid& g : grids()) {
        if (dark_or_rumours(g.name)) p609e_grid::check_grid(g.name);
    }
}

TEST_CASE("P6-09e 17: dark_side and heard_in of the index agree with the stored rows") {
    P609E_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{2}}) {
        const std::string path = p609eapi::shipped_world(seed, 512);
        CAPTURE(path);
        const World w = read_world(path);
        std::vector<std::string> want;
        for (const Row& m : w.rows("matter")) {
            I64 dark = 0;
            for (const Row& s : w.of("matter_side", num(m, 0))) dark = num(s, 2) == RULE_DARK ? num(s, 1) : dark;
            want.push_back("dark_side m" + m[0] + " " + d(dark));
            std::map<I64, I64> rows;
            for (const Row& r : w.of("matter_rumour", num(m, 0))) ++rows[num(r, 4)];
            for (const auto& [town, n] : rows) want.push_back("heard_in m" + m[0] + " " + d(town) + " " + d(n));
        }
        const auto have = p609eapi::index_lines(path);
        for (const std::string& l : want) CHECK_MESSAGE(std::find(have.begin(), have.end(), l) != have.end(), l);
        CHECK(p609b_f::lines_with(have, "dark_side ").size() == w.rows("matter").size());
    }
}

}  // TEST_SUITE
