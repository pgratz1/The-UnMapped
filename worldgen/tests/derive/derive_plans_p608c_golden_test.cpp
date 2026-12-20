// P6-08c kit character and the faerie veil [C] (docs/specs/p6-08b-richer-race-kits.md r4, L-C1 to L-C9), 25.6
// `worldgen-tests-plans-p608c-golden`: the stored plans of the golden cases against worldgen/tests/golden/p6-08c-plans.txt,
// written by the test writer's reference (p6_08_plans_reference.py --056 golden) from the spec alone on 0.55.0 input
// worlds. For each case: the counts, the three table hashes (`hash --detail` convention; plan_kit with 46 columns,
// site_plan with 23), the sixteen `plans.*` counters, the `[plans]` lines of report v15, one hash per plan over its parts,
// and every `site_plan` row. plans-055 must equal 0.55.0's plans (the P6-08b golden's plans-small-0-512) in every plan the
// golden does not list as `differs_055` (reading C-9: the below square of 10.2 (c) and the landmarks 24 to 29 of 10.7.2
// have no switch, so two plans move), with veil, veil_welcome and form 0 (L-C7: the fixture is not byte-equal to 0.55.0 as
// a whole; the comparison is per plan). r4 adds the case plans-trade-1-512. The hand grids' fact lines are compared when the grid
// seam of p6_08c_api_impl.hpp is bound. The 1024 cases and seed 3 at 2048 are in the slow suite `plans-p608c-slow`.

#include <algorithm>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08c_property_common.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using namespace p608c_f;

std::string row_text(const std::vector<Cell>& r) {
    std::string s;
    for (std::size_t i = 0; i < r.size(); ++i) s += (i ? " " : "") + d(r[i].integer);
    return s;
}
std::vector<std::string> plans_section(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE_MESSAGE(rep.ok(), "build_report: " << rep.error().message);
    std::istringstream in(rep.value());
    std::vector<std::string> out;
    std::string l;
    bool on = false;
    while (std::getline(in, l)) {
        if (!l.empty() && l[0] == '[') on = l == "[plans]";
        else if (on && !l.empty()) out.push_back(l);
    }
    return out;
}
std::vector<std::string> stored_lines(const std::string& name, const std::string& path) {
    const World w = load_world(path);
    const std::string c = "case " + name + " ";
    std::vector<std::string> out = {c + "plans " + d(static_cast<I64>(w.plan_rows.size())) + " parts " + d(static_cast<I64>(w.part_rows.size())),
                                    c + "table plan_kit " + table_hash(w.kit_rows, 46), c + "table site_plan " + table_hash(w.plan_rows, 24),
                                    c + "table plan_part " + table_hash(w.part_rows, 8)};
    std::vector<std::string> keys;
    for (const std::string& k : counters_c()) keys.push_back("plans." + k);
    std::sort(keys.begin(), keys.end());
    for (const std::string& k : keys) {
        const auto it = w.meta.find(k);
        out.push_back(c + "meta " + k + " " + (it == w.meta.end() ? std::string("absent") : it->second));
    }
    for (const std::string& l : plans_section(path)) out.push_back(c + l);
    for (const auto& r : w.plan_rows) {
        std::vector<std::vector<Cell>> mine;
        for (const auto& p : w.part_rows) {
            if (p[0].integer == r[0].integer) mine.push_back(p);
        }
        out.push_back(c + "plan " + d(r[0].integer) + " s" + d(r[2].integer) + " " + table_hash(mine, 8));
    }
    for (const auto& r : w.plan_rows) out.push_back(c + "row " + row_text(r));
    return out;
}
void check_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    std::vector<std::string> want;
    for (const std::string& l : golden_c("case " + name + " ")) {
        if (l.find(" equals_055 ") == std::string::npos && l.find(" differs_055 ") == std::string::npos) want.push_back(l);
    }
    REQUIRE_FALSE(want.empty());
    const std::vector<std::string> got = stored_lines(name, path);
    CHECK(got.size() == want.size());
    std::size_t bad = 0;
    for (std::size_t i = 0; i < std::min(got.size(), want.size()) && bad < 12; ++i) {
        if (got[i] != want[i]) {
            ++bad;
            FAIL_CHECK("line " << i << "\n  engine: " << got[i] << "\n  golden: " << want[i]);
        }
    }
}
std::set<std::string> differs_055() {
    std::set<std::string> out;
    for (const std::string& l : golden_c("case plans-055-0-512 differs_055 ")) {
        std::istringstream in(l.substr(std::string("case plans-055-0-512 differs_055 ").size()));
        std::string p;
        in >> p;
        out.insert(p.substr(1));
    }
    return out;
}
std::vector<std::string> grid_names() {
    std::vector<std::string> names;
    for (const std::string& l : golden_c("grid ")) {
        const std::string n = l.substr(5, l.find(' ', 5) - 5);
        if (names.empty() || names.back() != n) names.push_back(n);
    }
    return names;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08c 25.6 (golden file): every case has its lines, plans-055 against 0.55.0, the hand grids are the grids file's") {
    for (const auto& g : p608capi::golden_cases()) {
        CAPTURE(g.name);
        CHECK(golden_c("case " + g.name + " table plan_part ").size() == 1U);
        CHECK(golden_c("case " + g.name + " landmarks_more = ").size() == 1U);
        CHECK(golden_c("case " + g.name + " row ").size() == golden_c("case " + g.name + " plan ").size());
    }
    const auto eq = golden_c("case plans-055-0-512 equals_055 ");
    REQUIRE(eq.size() == 1U);
    CHECK(eq[0].find(" differ " + d(static_cast<I64>(differs_055().size())) + " ") != std::string::npos);
    // plans-055 against the P6-08b golden's plans-small-0-512 (0.55.0, the same input world): every plan not listed as
    // differing has the same part hash and the same first 20 row columns, and veil 0, 0
    const auto skip = differs_055();
    const std::string c55 = "case plans-055-0-512 ";
    const std::string c54 = "case plans-small-0-512 ";
    const auto p55 = golden_c(c55 + "plan "), p54 = golden_b(c54 + "plan ");
    const auto r55 = golden_c(c55 + "row "), r54 = golden_b(c54 + "row ");
    REQUIRE(p55.size() == p54.size());
    REQUIRE(r55.size() == r54.size());
    std::size_t same = 0;
    for (std::size_t i = 0; i < p55.size(); ++i) {
        const std::string id = p55[i].substr(c55.size() + 5, p55[i].find(' ', c55.size() + 5) - c55.size() - 5);
        if (skip.count(id)) continue;
        CAPTURE(id);
        CHECK(p55[i].substr(c55.size()) == p54[i].substr(c54.size()));
        std::istringstream a(r55[i].substr(c55.size() + 4)), b(r54[i].substr(c54.size() + 4));
        std::vector<I64> va, vb;
        for (I64 x = 0; a >> x;) va.push_back(x);
        for (I64 x = 0; b >> x;) vb.push_back(x);
        REQUIRE(va.size() == 24U);   // r5: sliver last
        REQUIRE(vb.size() == 20U);
        CHECK(std::vector<I64>(va.begin(), va.begin() + 20) == vb);
        CHECK(va[20] == 0);
        CHECK(va[21] == 0);
        CHECK(va[22] == 0);   // r4: form 0 when gate_only_mm is absent
        CHECK(va[23] == 0);   // r5: sliver 0 when the r5 fields are absent
        ++same;
    }
    CHECK(same + skip.size() == p55.size());
    std::vector<std::string> file_names;
    for (const auto& g : p608capi::grids_c()) file_names.push_back(g.name);
    CHECK(grid_names() == file_names);
}

TEST_CASE("P6-08c 25.6: plans-small seeds 0 to 4 at 512 are the golden's") {
    P608C_REQUIRE_INTEGRATED();
    for (const auto& g : p608capi::golden_cases()) {
        if (g.fixture == "small" && g.size == 512) check_case(g.name, p608capi::golden_world(g));
    }
}

TEST_CASE("P6-08c 25.6: plans-055, the [C] fixtures and plans-ferry seed 251 at 512 are the golden's") {
    P608C_REQUIRE_INTEGRATED();
    for (const auto& g : p608capi::golden_cases()) {
        if (g.fixture != "small") check_case(g.name, p608capi::golden_world(g));
    }
}

TEST_CASE("P6-08c 25.6: the engine's fact lines of the hand grids are the golden's") {
    P608C_REQUIRE_INTEGRATED();
    for (const std::string& n : grid_names()) {
        CAPTURE(n);
        const auto got = p608capi::engine_grid_lines(n);
        if (!got) {
            MESSAGE("no grid seam bound in p6_08c_api_impl.hpp: the hand grids are checked by the reference only");
            return;
        }
        // integration: the seam's result holds the stored rows and the counters, not the reference's internal logs
        std::vector<std::string> want;
        for (const std::string& l : golden_c("grid " + n + " ")) {
            if (p608capi::engine_grid_fact(l.substr(std::string("grid " + n + " ").size()))) want.push_back(l);
        }
        CHECK(*got == want);
    }
}

}  // TEST_SUITE

TEST_SUITE("plans-p608c-slow" * doctest::skip()) {

TEST_CASE("P6-08c 25.6 (slow): shipped seeds 0 and 1 at 1024 are the golden's and meet invariants 1 to 26") {
    // The identity of every non-plan table, layer and both history reports against 0.55.0 (p6-08c-identity.txt) is
    // checked by cli_plans_p608c_test.cpp on the same worlds.
    P608C_REQUIRE_INTEGRATED();
    for (const auto& g : p608capi::golden_cases()) {
        if (g.size != 1024) continue;
        const std::string path = p608capi::golden_world(g);
        check_case(g.name, path);
        p608cprop::check_world(g.name, path);
    }
}

TEST_CASE("P6-08c 25.6 (slow): seed 3 at 2048 meets invariants 1 to 26 and verify passes") {
    P608C_REQUIRE_INTEGRATED();
    p608cprop::check_world("shipped-3-2048", p608capi::generated(3, 2048, p608api::shipped(), "shipped-3-2048", 4));
}

TEST_CASE("P6-08c r5 25.6b (slow): the former slivers of seeds 53 and 146 at 1024 are moved, meet invariants 1 to 29, and none fails") {
    // settlements 53/27 (a goblin town on a spit before r5) and 146/116 (a dwarf hill hold)
    P608C_REQUIRE_INTEGRATED();
    for (const auto& [seed, sid] : {std::pair<std::uint64_t, I64>{53, 27}, std::pair<std::uint64_t, I64>{146, 116}}) {
        CAPTURE(seed);
        const std::string path = p608capi::generated(seed, 1024, p608api::shipped(), "sliver-" + std::to_string(seed) + "-1024", 4);
        const Scan056 c = p608cprop::check_world("sliver-" + std::to_string(seed), path);
        CHECK(c.sliver[5] == 0);
        CHECK(c.sliver[1] + c.sliver[2] + c.sliver[3] + c.sliver[4] > 0);
        const World w = load_world(path);
        const std::vector<Cell>* row = nullptr;   // the plan of settlement `sid` (owner_id)
        for (const auto& r : w.plan_rows) {
            if (r[2].integer == sid) row = &r;
        }
        REQUIRE(row != nullptr);
        CHECK((*row)[23].integer >= 1);
        CHECK((*row)[23].integer <= 4);
    }
}

}  // TEST_SUITE
