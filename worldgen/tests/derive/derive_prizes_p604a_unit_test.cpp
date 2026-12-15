// P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1) 4 to 9 on hand-made grids (20.2 items 2 to 8):
// worldgen/tests/data/prizes/grids.txt holds each grid with the results worked out by hand from the spec (`expect`
// lines); the golden file holds the reference's results (`grid <name> ...` lines).
//
// Runs now: every hand-worked expect holds in the golden's grid lines (the reference agrees with the hand reading of
// the spec), and the grids cover each item of 20.2 they are meant to. After integration (p6_04a_api.hpp, INTEGRATION
// item 3): the engine's grid lines are the golden's.

#include <algorithm>
#include <doctest/doctest.h>

#include <set>
#include <string>
#include <vector>

#include "p6_04a_api.hpp"

namespace {

std::set<std::string> grids_in_golden() {
    std::set<std::string> out;
    for (const std::string& l : p604a_f::with_prefix(p604a_f::golden(), "grid ")) out.insert(p604a_f::tokens(l).at(1));
    return out;
}
bool any_result(const std::string& grid, const std::string& pattern) {
    for (const std::string& r : p604a_f::grid_results(grid)) {
        if (p604a_f::matches(r, pattern)) return true;
    }
    return false;
}

}  // namespace

TEST_SUITE("prizes") {

TEST_CASE("P6-04a 20.2 items 2 to 8: every hand-worked expect of grids.txt holds in the golden's grid lines") {
    const auto bad = p604a_f::expect_failures([](const std::string& g) { return p604a_f::grid_results(g); });
    std::string all;
    for (const auto& b : bad) all += "\n  " + b;
    CHECK_MESSAGE(bad.empty(), "expects that fail:" << all);
    const auto ex = p604a_f::grid_expects();
    CHECK(ex.size() >= 150U);
    std::set<std::string> with_expects;
    for (const auto& e : ex) with_expects.insert(e.grid);
    CHECK(with_expects == grids_in_golden());   // every grid has hand-worked expects, and the golden holds every grid
}

TEST_CASE("P6-04a 20.2: the grids cover the required cases") {
    // item 2: laid, loose, temple switch on and off
    CHECK(any_result("qualify", "lost * laid *"));
    CHECK(any_result("qualify", "lost * denned *"));
    CHECK(any_result("qualify", "report fallen_temples = 1"));
    CHECK(any_result("qualify-off", "report fallen_temples = 0"));
    // items 3 and 5: one den for two relics; level 0, 1 and 3; ids after L; den_fallbacks
    CHECK(any_result("dens", "lost 3 denned 4"));
    CHECK(any_result("dens", "lost 4 denned 4"));
    CHECK(any_result("dens", "den * 16 * * * 0 0 * * level 1"));
    CHECK(any_result("dens", "den * 16 * * * 0 0 * * level 3"));
    CHECK(any_result("dens", "den_fallbacks 2"));
    // item 4: carried, the hoard kept, the link-4 rows, lure_cells 0
    CHECK(any_result("lair", "lost * carried *"));
    CHECK(any_result("lair", "prize * * 2 0 * 0 * 0 0 *"));
    CHECK(any_result("lair", "link * * 4"));
    CHECK_FALSE(any_result("lair-off", "link * * 4"));
    // item 6: T1 to T4, and T1 with no dead kind
    for (const char* t : {"T1", "T2", "T3", "T4"}) CHECK(any_result("tenant", std::string("tenant * ") + t));
    CHECK(any_result("tenant-nodead", "tenant 1 T2"));
    // item 7: sources 1 to 15, true and false; lesser_max 0, 1, 2; the cap
    std::set<int> yes, no;
    for (const char* g : {"fortress", "fortress-max1", "fortress-max0", "fortress-smith", "fortress-cap", "tombs"}) {
        for (const std::string& r : p604a_f::grid_results(g)) {
            const auto t = p604a_f::tokens(r);
            if (t.empty() || t[0] != "sources") continue;
            for (std::size_t k = 2; k < t.size(); ++k) {
                if (t[k] == "-") continue;
                (t[k].back() == '+' ? yes : no).insert(std::stoi(t[k].substr(0, t[k].size() - 1)));
            }
        }
    }
    for (int s = 1; s <= 15; ++s) {
        CAPTURE(s);
        CHECK(yes.count(s) == 1U);
    }
    CHECK(no.count(1) == 1U);   // the yield draw at p = 0
    CHECK(any_result("fortress-max0", "dungeon 4 2 0 0 0 0 3"));
    CHECK(any_result("fortress-cap", "prize 1 4 4 * 0 0 7 1 0 28"));
    // item 8: the artifact goal over the hoard, lesser goals 5 and 6
    CHECK(any_result("lair", "dungeon 1 5 1 1 1 1 2"));
    CHECK(any_result("fortress", "dungeon * * * * 5 * *") == false);   // the fortress grid's goals: caches first
    CHECK(any_result("fortress", "dungeon * * * * 6 * *"));
    CHECK(any_result("fortress-smith", "dungeon * * * * 5 * *"));
}

TEST_CASE("P6-04a round 2 (L-P10, L-P11): the grids cover the new rules") {
    // L-P11: a relic carried to a neighbouring region's lair; a nearer neighbouring lair beats a farther own-region
    // one; a lair two regions away does not carry; lure_neighbours 0 gives the earlier result
    CHECK(any_result("neighbours", "lost 1 carried 2"));     // s2 in region 2 at D 15 over s1 in region 1 at D 20
    CHECK(any_result("neighbours", "lost 3 carried 4"));     // a region-2 relic in region 1's lair at D 20
    CHECK(any_result("neighbours", "lost 2 denned 5"));      // s3 at D 20 is two regions away
    CHECK(any_result("neighbours-off", "lost 1 carried 1"));
    CHECK(any_result("neighbours-off", "lost 3 denned 6"));
    // L-P10: the floor item of highest chance (tie: smallest site), source order at even chance on one site, none
    // when an item or an artifact exists, none without an eligible pair, none when the field is 0
    CHECK(any_result("floor", "floor 4 13"));
    CHECK(any_result("floor", "prize 3 4 3 3 0 2 0 1 1 20"));
    CHECK(any_result("floor-order", "floor 6 2"));
    CHECK(any_result("floor-item", "floor - not_needed"));
    CHECK(any_result("floor-artifact", "floor - not_needed"));
    CHECK(any_result("floor-none", "floor - no_pair"));
    CHECK(any_result("floor-off", "floor - off"));
    // every round-1 grid keeps the earlier rules (the grids' base has both new fields absent)
    for (const std::string& g : grids_in_golden()) {
        if (p604aapi::round2_grid(g)) continue;
        CAPTURE(g);
        CHECK(any_result(g, "floor - off"));
    }
}

TEST_CASE("P6-04a round 2 (L-P10a): the floor's second step lays arms of the fallen at the largest fallen fortress") {
    // the golden's (reference) lines first, then the engine's, which needs the round-2 engine with L-P10a
    CHECK(any_result("floor-fallen", "floor 2 16"));
    CHECK(any_result("floor-fallen-tie", "floor 1 16"));
    CHECK(any_result("floor-fallen-cache", "floor 2 16"));
    CHECK(any_result("floor-fallen-step1", "floor 2 3"));
    CHECK(any_result("floor-fallen-max0", "floor - no_pair"));
    CHECK(any_result("floor-none", "floor - no_pair"));
    P604A_REQUIRE_R2();
    struct Want {
        const char* grid;
        std::vector<std::string> yes, no;
    };
    const std::vector<Want> wants = {
        {"floor-fallen", {"prize 1 2 3 * 0 1 0 2 0 6", "dungeon 1 3 0 0 0 0 1", "dungeon 2 3 0 0 5 1 2"}, {"prize 2"}},
        {"floor-fallen-tie", {"prize 1 1 3 * 0 1 0 1 0 5", "dungeon 1 3 0 0 5 1 1"}, {"prize 2"}},
        {"floor-fallen-cache", {"prize 2 2 4 * 0 0 30 2 0 6", "prize 3 2 3 * 0 1 0 2 0 6", "dungeon 2 3 0 0 6 2 2"}, {}},
        {"floor-fallen-step1", {"prize 1 2 3 5 0 2 0 1 0 20", "dungeon 3 3 0 0 0 0 2"}, {"prize 2"}},
        {"floor-fallen-max0", {"dungeon 2 3 0 0 0 0 2"}, {"prize"}},
        {"floor-none", {"dungeon 6 3 0 0 6 3 2"}, {"prize 4"}}};
    for (const Want& x : wants) {
        CAPTURE(x.grid);
        const auto got = p604aapi::engine_grid_lines(x.grid);
        if (!got) {
            MESSAGE("engine_grid_lines is not bound (p6_04a_api.hpp INTEGRATION item 3): grid not run");
            return;
        }
        const auto has = [&](const std::string& pat) {
            return std::any_of(got->begin(), got->end(), [&](const std::string& r) { return p604a_f::matches(r, pat); });
        };
        const auto starts = [&](const std::string& pat) {   // a line whose first tokens match pat
            const auto pt = p604a_f::tokens(pat);
            return std::any_of(got->begin(), got->end(), [&](const std::string& r) {
                auto rt = p604a_f::tokens(r);
                if (rt.size() < pt.size()) return false;
                rt.resize(pt.size());
                std::string head;
                for (const auto& t : rt) head += (head.empty() ? "" : " ") + t;
                return p604a_f::matches(head, pat);
            });
        };
        for (const std::string& p : x.yes) CHECK_MESSAGE(has(p), "missing " << p);
        for (const std::string& p : x.no) CHECK_MESSAGE(!starts(p), "unexpected " << p);
    }
}

TEST_CASE("P6-04a 4 to 9: the engine's grid lines are the golden's") {
    P604A_REQUIRE_INTEGRATED();
    for (const std::string& g : grids_in_golden()) {
        CAPTURE(g);
        if (p604aapi::round2_grid(g) && !p604aapi::r2_live()) {
            MESSAGE("round-2 grid " << g << " needs the round-2 engine (UNMAPPED_P604A_R2): not run");
            continue;
        }
        const auto got = p604aapi::engine_grid_lines(g);
        if (!got) {
            MESSAGE("engine_grid_lines is not bound (p6_04a_api.hpp INTEGRATION item 3): grid not run");
            return;
        }
        // The engine gives the lines of grid_engine_heads() only (no per-source trial list, no in-memory report).
        std::vector<std::string> want;
        for (const std::string& r : p604a_f::grid_results(g)) {
            const std::string head = r.substr(0, r.find(' '));
            const auto& hs = p604aapi::grid_engine_heads();
            if (std::find(hs.begin(), hs.end(), head) != hs.end()) want.push_back(r);
        }
        CHECK(*got == want);
    }
}

}  // TEST_SUITE
