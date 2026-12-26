// P6-09 site plans (docs/specs/p6-09-site-plans.md r2), 27.1 `worldgen-tests-structures-golden` and 27.3: the generated
// worlds against worldgen/tests/golden/p6-09-structures.txt, written by the test writer's reference
// (worldgen/tests/reference/p6_09_structures_reference.py golden) from the earlier tables of 0.58.0 worlds, which the
// stage must not change (17.4). A world's nine table lines (rows and hash), its 53 meta keys and its [structures] report
// block must be the golden's. structures-small seeds 0 to 4, structures-deep and structures-dug seed 0 at 512 here; the
// shipped seeds 0 and 1 at 1024 in the slow suite `structures-slow`. The `render --site-plan` pixel hashes of 27.3 are
// not in the golden (tests notes: the reference does not draw); validation records them.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09_api.hpp"

namespace {

using namespace p609_f;

void check_golden_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const std::vector<std::string> tables = case_lines(name, "table"), report = case_lines(name, "report"), meta = case_lines(name, "meta");
    REQUIRE(tables.size() == 9U);
    REQUIRE(meta.size() == 84U);     // P6-09d 12 (r3)
    REQUIRE(report.size() == 41U);   // P6-09d 15 (r3)
    const auto got = table_lines(path);
    REQUIRE(got.size() == 9U);
    for (std::size_t i = 0; i < 9; ++i) CHECK(got[i] == tables[i]);
    const World w = load_world(path);
    for (const std::string& l : meta) {
        const auto kv = words(l);
        CAPTURE(l);
        CHECK(w.meta_int(kv.at(0)) == std::stoll(kv.at(1)));
    }
    CHECK(structures_block(p609api::world_report(path)) == report);
    // ruling R2-1: the great dungeon is the reference's choice and stores the rooms (not collapsed) the reference counted
    bool great_line = false;
    for (const GreatRule& g : great_rules()) {
        if (g.kind != "case" || g.name != name) continue;
        great_line = true;
        CHECK(w.meta_int("structures.great") == g.chosen);
        CHECK(great_uncollapsed(w) == g.stored);
        // ruling R3-1: when a candidate is worthy the great dungeon is a worthy one
        if (!g.worthy.empty() && g.chosen != 0) CHECK(std::find(g.worthy.begin(), g.worthy.end(), g.chosen) != g.worthy.end());
        // ruling R4-2: the rows with great = 1 are the reference's great dungeons, at most great_count of them
        std::vector<I64> all = g.all();
        CHECK(static_cast<I64>(all.size()) <= w.meta_int("structures.great_count"));
        std::sort(all.begin(), all.end());
        CHECK(great_ids(w) == all);
    }
    CHECK(great_line);
    CHECK(p609api::index_problem(path).empty());
    CHECK(p609api::verify_problem(path).empty());
}

}  // namespace

TEST_SUITE("structures-golden") {

TEST_CASE("P6-09 27.3: the golden holds nine world cases, each with nine tables, 82 meta keys, the report block and the floor") {
    const std::vector<std::string> names = {"structures-small-0-512", "structures-small-1-512", "structures-small-2-512",
                                            "structures-small-3-512", "structures-small-4-512", "structures-deep-0-512",
                                            "structures-dug-0-512",   "shipped-0-1024",         "shipped-1-1024"};
    for (const std::string& n : names) {
        CAPTURE(n);
        const auto tables = case_lines(n, "table");
        REQUIRE(tables.size() == 9U);
        for (std::size_t i = 0; i < 9; ++i) CHECK(words(tables[i]).at(0) == new_tables()[i]);
        const auto meta = case_lines(n, "meta");
        REQUIRE(meta.size() == 84U);
        std::vector<std::string> keys;
        for (const std::string& l : meta) keys.push_back(words(l).at(0));
        CHECK(keys == meta_keys());
        const auto report = case_lines(n, "report");
        REQUIRE(report.size() == 41U);
        CHECK(report[0] == "[structures]");
        CHECK(report[1] == "structures = " + words(tables[3]).at(1));   // the structure table's rows
        CHECK(case_lines(n, "floor").size() == 1U);
        // the echo tables do not depend on the seed: 13 kits, race 0 and six races
        CHECK(words(tables[0]).at(1) == "13");
        CHECK(words(tables[1]).at(1) == "7");
    }
    // the same data gives the same echo rows: kits and styles of every structures-small and shipped case
    for (const std::size_t t : {std::size_t{0}, std::size_t{1}, std::size_t{2}}) {
        for (const char* n : {"structures-small-1-512", "structures-small-4-512", "shipped-0-1024", "shipped-1-1024"})
            CHECK(case_lines(n, "table")[t] == case_lines("structures-small-0-512", "table")[t]);
    }
    CHECK(case_lines("structures-deep-0-512", "table")[0] != case_lines("structures-small-0-512", "table")[0]);   // its kits differ
    CHECK(case_lines("structures-dug-0-512", "table")[2] != case_lines("structures-small-0-512", "table")[2]);    // everything digs
    // the fixtures read the same earlier tables as structures-small seed 0: the same sites are covered
    CHECK(words(case_lines("structures-deep-0-512", "table")[4]).at(1) == words(case_lines("structures-small-0-512", "table")[4]).at(1));
    CHECK(case_lines("structures-dug-0-512", "table")[4] == case_lines("structures-small-0-512", "table")[4]);
}

TEST_CASE("P6-09 27.3: structures-small seeds 0 to 4 at 512 equal the golden") {
    P609_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        check_golden_case(name, p609api::generated(seed, 512, p609api::structures_content("structures-small"), name));
    }
}

TEST_CASE("P6-09 27.3, 27.4: structures-deep and structures-dug seed 0 at 512 equal the golden") {
    P609_REQUIRE_INTEGRATED();
    for (const char* fixture : {"structures-deep", "structures-dug"}) {
        const std::string name = std::string(fixture) + "-0-512";
        check_golden_case(name, p609api::generated(0, 512, p609api::structures_content(fixture), name));
    }
}

}  // TEST_SUITE

TEST_SUITE("structures-slow" * doctest::skip()) {

TEST_CASE("P6-09 27.3 (slow): shipped seeds 0 and 1 at 1024 equal the golden") {
    P609_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        check_golden_case(name, p609api::generated(seed, 1024, p609api::shipped(), name));
    }
}

}  // TEST_SUITE
