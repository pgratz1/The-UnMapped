// P6-07b findable floor and hook polish (docs/specs/p6-07b-findable-floor.md r3) 14.1 items 2 and 3, CTest entry
// `worldgen-tests-floor-unit`: the hand-made grids of worldgen/tests/data/floor/ (grids.txt: the floor of 4 and 8.5;
// hooks-grids.txt: 6.1 to 6.5 and A1, A2).
//
// Runs now: every grid's hand-worked `expect` line holds in the golden's result lines (written by the reference from
// the spec), every grid has results, and the grids cover each item of 14.1 item 2 by name. After integration
// (UNMAPPED_P607B_API, generator 0.52.0): derive_sites on each floor grid gives the golden's dungeon, prize and counts
// lines, and derive_chronicles/derive_hooks on each hook grid the golden's hook and counts lines; A3's message.

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "p6_07b_api.hpp"

namespace {

std::vector<std::string> heads_of(const std::vector<std::string>& lines, const std::set<std::string>& heads) {
    std::vector<std::string> out;
    for (const std::string& l : lines) {
        if (heads.count(l.substr(0, l.find(' '))) != 0U) out.push_back(l);
    }
    return out;
}
void same_lines(const std::vector<std::string>& got, const std::vector<std::string>& want, const std::string& what) {
    CAPTURE(what);
    CHECK(got.size() == want.size());
    for (std::size_t k = 0; k < std::min(got.size(), want.size()); ++k) {
        if (got[k] != want[k]) {
            FAIL_CHECK("line " << k << ": got '" << got[k] << "' golden '" << want[k] << "'");
            return;
        }
    }
}

}  // namespace

TEST_SUITE("floor") {

TEST_CASE("P6-07b 4, 14.1 item 2: every floor grid's hand-worked expect line holds in the golden") {
    const auto bad = p607b_f::expect_failures(p607b_f::floor_grids_path(), [](const std::string& g) { return p607b_f::golden_results("grid", g); });
    for (const auto& b : bad) FAIL_CHECK(b);
    CHECK(p607b_f::grid_expects(p607b_f::floor_grids_path()).size() >= 150U);
    for (const std::string& g : p607b_f::grid_names(p607b_f::floor_grids_path())) {
        CAPTURE(g);
        const auto r = p607b_f::golden_results("grid", g);
        CHECK(std::count_if(r.begin(), r.end(), [](const std::string& l) { return l.rfind("counts ", 0) == 0; }) == 1);
        CHECK(std::count_if(r.begin(), r.end(), [](const std::string& l) { return l.rfind("F ", 0) == 0; }) == 1);
    }
}

TEST_CASE("P6-07b 6, 14.1 item 3: every hook grid's hand-worked expect line holds in the golden") {
    const auto bad = p607b_f::expect_failures(p607b_f::hook_grids_path(), [](const std::string& g) { return p607b_f::golden_results("hgrid", g); });
    for (const auto& b : bad) FAIL_CHECK(b);
    CHECK(p607b_f::grid_expects(p607b_f::hook_grids_path()).size() >= 40U);
    for (const std::string& g : p607b_f::grid_names(p607b_f::hook_grids_path())) {
        CAPTURE(g);
        const auto r = p607b_f::golden_results("hgrid", g);
        CHECK(std::count_if(r.begin(), r.end(), [](const std::string& l) { return l.rfind("counts ", 0) == 0; }) == 1);
    }
}

TEST_CASE("P6-07b 14.1 items 2 and 3: the grids cover the listed cases by name") {
    const auto fg = p607b_f::grid_names(p607b_f::floor_grids_path());
    const auto hg = p607b_f::grid_names(p607b_f::hook_grids_path());
    const auto has = [](const std::vector<std::string>& v, const std::string& n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    for (const char* n : {"count", "count-n2", "count-n1", "count-n0", "rec", "rec-off", "faith-since", "faith-until", "faith-ended", "temple-at",
                          "temple-late", "caster-at", "caster-late", "caster-two", "capital", "capital-q0", "raid", "raid-dead0", "raid-count0",
                          "offers", "offers-lr0", "offers-lr1", "offers-lr2", "repeat", "quiet-lr0", "quiet-lr1", "lesser-max", "goal-cache",
                          "guards", "guards-g1", "guards-two", "guards-inhabited", "k9-off"}) {
        CHECK_MESSAGE(has(fg, n), "floor grid " << n);
    }
    // each key k1 to k12 and the site-id tie decides at least one pick of the golden's grid lines
    std::vector<std::string> by;
    for (const std::string& l : p607b_f::with_prefix(p607b_f::golden(), "grid ")) {
        if (l.find(" pick ") != std::string::npos) by.push_back(l.substr(l.rfind(' ') + 1));
    }
    for (int k = 1; k <= 12; ++k) CHECK_MESSAGE(std::count(by.begin(), by.end(), "k" + std::to_string(k)) >= 1, "a pick decided by k" << k);
    CHECK(std::count(by.begin(), by.end(), "site") >= 1);
    for (const char* n : {"t1-cast", "t1-cult", "t1-hidden", "t1-ended", "t1-god0", "t1-cast-off", "t1-a2", "t16", "t16-off", "t21-ruin", "t21-event",
                          "t21-standing", "t21-ruin-off", "fcap", "fcap-off", "fcap-giver", "t23", "t23-off", "t23-dup", "t25-a1"}) {
        CHECK_MESSAGE(has(hg, n), "hook grid " << n);
    }
}

TEST_CASE("P6-07b 4, 14.1 item 2: derive_sites on each floor grid gives the golden's dungeon, prize and counts lines") {
    P607B_REQUIRE_INTEGRATED();
    for (const std::string& g : p607b_f::grid_names(p607b_f::floor_grids_path())) {
        const auto got = p607bapi::engine_floor_grid_lines(g);
        REQUIRE(got.has_value());
        same_lines(*got, heads_of(p607b_f::golden_results("grid", g), {"dungeon", "prize", "counts"}), "floor grid " + g);
    }
}

TEST_CASE("P6-07b 6, 14.1 item 3: the hook rules on each hook grid give the golden's hook and counts lines") {
    P607B_REQUIRE_INTEGRATED();
    for (const std::string& g : p607b_f::grid_names(p607b_f::hook_grids_path())) {
        const auto got = p607bapi::engine_hook_grid_lines(g);
        REQUIRE(got.has_value());
        same_lines(heads_of(*got, {"hook", "counts"}), heads_of(p607b_f::golden_results("hgrid", g), {"hook", "counts"}), "hook grid " + g);
    }
}

TEST_CASE("P6-07b 6.4: the faction cap exempts the hooks floor's rows (they are never refused and never counted)") {
    P607B_REQUIRE_INTEGRATED();
    // fcap: faction_cap 1, regular rows t8 (800) and t9 (801), one t9 candidate refused (capped 1). The floor adds rows
    // (T25 and T22 only, 7.2) with `floor` 1; none of them is refused for a faction and the regular rows and the capped
    // count are those of the grid without the floor.
    const auto off = p607bapi::engine_hook_grid_lines("fcap");
    const auto on = p607bapi::engine_hook_grid_lines("fcap", {{"floor", 1}, {"floor_hooks", 10}, {"floor_templates", 4}});
    REQUIRE(off.has_value());
    REQUIRE(on.has_value());
    std::vector<std::string> regular, floor_rows;
    for (const std::string& l : heads_of(*on, {"hook"})) {
        (l.find(" fl1 ") != std::string::npos ? floor_rows : regular).push_back(l);
    }
    CHECK(regular == heads_of(*off, {"hook"}));
    // (the grid has no T25 or T22 source, so the floor may add none: the case pins that turning it on moves no regular row
    // and no capped count; the floor rows of shipped worlds are checked by invariants and the reference)
    const auto counts = heads_of(*on, {"counts"});
    REQUIRE(counts.size() == 1U);
    CHECK(counts[0].find("counts capped 1 ") == 0U);
    CHECK(counts[0].find(" floor_added " + std::to_string(floor_rows.size()) + " ") != std::string::npos);
}

TEST_CASE("P6-07b 6.7 A3: check_hooks_input refuses a span out of key order with the spec's message") {
    P607B_REQUIRE_INTEGRATED();
    CHECK(p607bapi::hooks_input_message("region") == "hooks: input region rows are not in key order");
}

}  // TEST_SUITE
