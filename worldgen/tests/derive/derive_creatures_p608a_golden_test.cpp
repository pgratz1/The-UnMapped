// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2), 23.1
// `worldgen-tests-creatures-golden` and 23.5: the generated worlds against worldgen/tests/golden/p6-08a-creatures.txt,
// written by the test writer's reference (worldgen/tests/reference/p6_08a_creatures_reference.py golden) from 0.56.0
// input worlds. A world's four table lines (rows and hash; `creature_kind_numeric` without the text columns, T-4) and
// its [moods] and [creatures] report lines must be the golden's. creatures-small seeds 0 to 4 at 512 here; the shipped
// seeds 0 and 1 at 1024 in the slow suite `creatures-slow`.
//
// [r2] Each world case also has its T26 rows (12a, from the stored creature rows: `t26_rows` here against the golden, and
// the stored quest_hook rows of template 26 against both), the T26 counts, and the hash of `report --creatures`.
//
// The hand grids (G1 to G24 of grids.txt) are checked by the reference only (`grids`, `selfcheck`): a grid world is
// not a world the generator can be asked for. Their golden lines are the reference's record.

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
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
        const std::string cat = kind == "report" || kind == "meta" || kind == "t26" || kind == "t26_counts" || kind == "creatures_lines" ? kind : "tables";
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
    // P6-09a 10 (world report v21): [creatures] closes with kin_removed, a line the P6-08a reference does not
    // write; the cases run on the control root, which has no kin, so it reads 0 (14)
    std::vector<std::string> block = p608aapi::report_block(path);
    REQUIRE_FALSE(block.empty());
    CHECK(block.back() == "kin_removed = 0");
    block.pop_back();
    CHECK(block == report);
    const World w = load_world(path);
    const std::vector<std::string> meta = case_lines(name, "meta");
    CHECK(meta.size() == 11U);   // [r2] the five floor keys and friendly_short, the six moods counters
    for (const std::string& l : meta) {
        const std::vector<std::string> kv = words(l);
        CAPTURE(l);
        REQUIRE(kv.size() == 2);
        CHECK(w.meta_int(kv[0]) == std::stoll(kv[1]));
    }
    // [r2] 12a: T26 from the stored creature rows, and the stored hooks of template 26
    std::vector<std::string> t26;
    for (const T26Row& t : t26_rows(w)) {
        std::string l;
        for (const I64 x : t.row) l += (l.empty() ? "" : " ") + d(x);
        l += " params";
        for (const I64 x : t.params) l += " " + d(x);
        t26.push_back(l);
    }
    CHECK(t26 == case_lines(name, "t26"));
    CHECK(t26_text(stored_t26(w)) == t26_text(t26_rows(w)));
    // [r2] 17.1: report --creatures, as `<n> <sha256>` of the text with a final LF
    const std::vector<std::string> cl = p608aapi::creatures_lines(path);
    std::string text;
    for (const std::string& l : cl) text += l + "\n";
    const std::vector<std::string> want = case_lines(name, "creatures_lines");
    REQUIRE(want.size() == 1U);
    CHECK(d(static_cast<I64>(cl.size()) - 1) + " " + worldgen::sha256_hex(std::string_view(text)) == want[0]);
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08a 23.5 [r2]: the golden holds five creatures-small and two shipped world cases with four tables, both blocks and T26") {
    for (const std::string& name : {std::string("creatures-small-0-512"), std::string("creatures-small-4-512"), std::string("shipped-0-1024"),
                                    std::string("shipped-1-1024")}) {
        CAPTURE(name);
        const std::vector<std::string> t = case_lines(name, "tables"), r = case_lines(name, "report");
        REQUIRE(t.size() == 4U);
        CHECK(words(t[0])[0] == "land_mood");
        CHECK(words(t[3])[0] == "creature_place");
        REQUIRE(r.size() == 31U);   // 17 [r2]: 14 [moods] lines and 17 [creatures] lines
        CHECK(r.front() == "[moods]");
        CHECK(r[14] == "[creatures]");
        CHECK(r[13].rfind("corrupt_floor = ", 0) == 0);
        CHECK(r.back().rfind("floor = ", 0) == 0);
        CHECK(case_lines(name, "t26_counts").size() == 1U);
        CHECK(case_lines(name, "t26").size() <= 2U);   // cap 2 (12a)
        // invariant 7: one or two friendly places in every golden world (the line `friendly = <n>/<short>`)
        const auto f = std::find_if(r.begin(), r.end(), [](const std::string& l) { return l.rfind("friendly = ", 0) == 0; });
        REQUIRE(f != r.end());
        const char n = (*f)[11];
        CHECK((n == '1' || n == '2'));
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
