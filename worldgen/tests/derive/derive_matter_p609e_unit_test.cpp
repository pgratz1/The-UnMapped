// P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2), 24 `worldgen-tests-matter-sides-unit`: the
// hand fixtures of worldgen/tests/data/matter/grids-sides.txt other than the `dark-*` and `rumours*` grids (K14, K15,
// the new score terms, the choice with its margin, the sides of K9, stances, voices, services, links, titles) through
// `matter_candidates` and `derive_matters`.
//
// Each grid's `expect` lines were worked by hand from the spec before the reference ran; the golden p6-09e-sides.txt
// holds every result line of every grid from the reference. The first two cases need no stage: they hold the
// hand-worked lines against the golden and recompute each candidate's score from its printed terms.
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md).

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09e_api.hpp"
#include "p6_09e_grid_checks.hpp"

namespace {

using namespace p609e_f;

bool dark_or_rumours(const std::string& name) { return name.rfind("dark-", 0) == 0 || name.rfind("rumours", 0) == 0; }

}  // namespace

TEST_SUITE("matter-sides-unit") {

TEST_CASE("P6-09e 24: every hand-worked expect line of grids-sides.txt is a result line of the golden") {
    REQUIRE(grids().size() >= 45U);
    std::size_t expects = 0;
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        const auto gold = grid_results(g.name);
        REQUIRE_FALSE(gold.empty());
        CHECK(d(static_cast<I64>(gold.size())) == golden_value("grid " + g.name + " lines "));
        const auto bad = expect_problems(g, gold);
        CHECK_MESSAGE(bad.empty(), p609e_grid::all(bad));
        expects += g.expects.size();
    }
    CHECK(expects >= 150U);
}

TEST_CASE("P6-09e 5: every candidate's score in the golden is the sum of its printed terms") {
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        const auto bad = p609e_grid::score_problems(g.name);
        CHECK_MESSAGE(bad.empty(), p609e_grid::all(bad));
    }
}

TEST_CASE("P6-09e 4 to 13: the engine gives the golden's lines on every grid but the dark and rumour grids") {
    P609E_REQUIRE_INTEGRATED();
    for (const Grid& g : grids()) {
        if (!dark_or_rumours(g.name) && !p609e_grid::is_r3(g.name)) p609e_grid::check_grid(g.name);
    }
}

}  // TEST_SUITE
