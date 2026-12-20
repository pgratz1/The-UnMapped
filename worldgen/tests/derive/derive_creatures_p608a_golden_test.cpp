// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r1), 23.1
// `worldgen-tests-creatures-golden` and 23.5: the generated worlds against worldgen/tests/golden/p6-08a-creatures.txt,
// written by the test writer's reference (worldgen/tests/reference/p6_08a_creatures_reference.py golden) from 0.56.0
// input worlds. A world's four table lines (rows and hash; `creature_kind_numeric` without the text columns, T-4) and
// its [moods] and [creatures] report lines must be the golden's. creatures-small seeds 0 to 4 at 512 here; the shipped
// seeds 0 and 1 at 1024 in the slow suite `creatures-slow`.
//
// The hand grids (G1 to G13 of grids.txt) are checked by the reference only (`grids`, `selfcheck`): a grid world is
// not a world the generator can be asked for. Their golden lines are the reference's record.

#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08a_api.hpp"

namespace {

using namespace p608a_f;

std::vector<std::string> case_lines(const std::string& name, const std::string& what) {
    std::vector<std::string> out;
    const std::string prefix = "case " + name + " ";
    for (const std::string& l : golden_with(prefix)) {
        const std::string rest = l.substr(prefix.size());
        const std::string kind = rest.substr(0, rest.find(' '));
        const std::string cat = kind == "report" || kind == "meta" ? kind : "tables";
        if (cat == what) out.push_back(cat == "tables" ? rest : rest.substr(cat.size() + 1));
    }
    return out;
}

void p608a_check_golden_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const std::vector<std::string> tables = case_lines(name, "tables"), report = case_lines(name, "report");
    REQUIRE(tables.size() == 4U);
    REQUIRE_FALSE(report.empty());
    CHECK(table_lines(path) == tables);
    CHECK(p608aapi::report_block(path) == report);
    const World w = load_world(path);
    const std::vector<std::string> meta = case_lines(name, "meta");
    CHECK(meta.size() == 6U);
    for (const std::string& l : meta) {
        const std::vector<std::string> kv = words(l);
        CAPTURE(l);
        REQUIRE(kv.size() == 2);
        CHECK(w.meta_int(kv[0]) == std::stoll(kv[1]));
    }
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08a 23.5: the golden holds five creatures-small and two shipped world cases with four tables and both blocks") {
    for (const std::string& name : {std::string("creatures-small-0-512"), std::string("creatures-small-4-512"), std::string("shipped-0-1024"),
                                    std::string("shipped-1-1024")}) {
        CAPTURE(name);
        const std::vector<std::string> t = case_lines(name, "tables"), r = case_lines(name, "report");
        REQUIRE(t.size() == 4U);
        CHECK(words(t[0])[0] == "land_mood");
        CHECK(words(t[3])[0] == "creature_place");
        REQUIRE(r.size() == 25U);   // 17: 11 [moods] lines and 14 [creatures] lines
        CHECK(r.front() == "[moods]");
        CHECK(r[11] == "[creatures]");
    }
}

TEST_CASE("P6-08a 23.5: creatures-small seeds 0 to 4 at 512 are the golden's") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        const std::string name = "creatures-small-" + std::to_string(seed) + "-512";
        p608a_check_golden_case(name, p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small"));
    }
}

}  // TEST_SUITE

TEST_SUITE("creatures-slow" * doctest::skip()) {

TEST_CASE("P6-08a 23.5 (slow): shipped seeds 0 and 1 at 1024 are the golden's") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 1; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        p608a_check_golden_case(name, p608aapi::generated(seed, 1024, p608aapi::shipped(), "shipped"));
    }
}

}  // TEST_SUITE
