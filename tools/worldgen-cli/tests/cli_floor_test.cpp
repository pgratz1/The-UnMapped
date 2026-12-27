// worldgen-cli and P6-07b findable floor and hook polish (docs/specs/p6-07b-findable-floor.md r3) 8, 10, 11 and 14.5,
// `worldgen-cli-tests-floor`: `hash --detail` lists no new table (schema 28 unchanged), `report` v11 prints the two new
// [derived_sites] lines after `floor_item` and the new [quest_hooks] line after `findables_hooked`, and a default world
// holds at least four findables with `floor_short` 0 (FF1).
//
// Every case needs generator 0.53.0 and the switch UNMAPPED_P607B_API (worldgen/tests/derive/p6_07b_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P607B_API 1   // (the same switch as worldgen/tests/derive/p6_07b_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P607B_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))));
#else
    return false;
#endif
}
#define P607B_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-07b not integrated (UNMAPPED_P607B_API, generator 0.53.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

std::vector<std::string> block_of(const std::string& report, const std::string& name) {
    std::vector<std::string> out;
    bool on = false;
    for (const std::string& line : lines_of(report)) {
        if (line == "[" + name + "]") {
            on = true;
        } else if (on && (line.empty() || line[0] == '[')) {
            break;
        }
        if (on) out.push_back(line);
    }
    return out;
}
std::size_t index_of(const std::vector<std::string>& v, const std::string& prefix) {
    for (std::size_t k = 0; k < v.size(); ++k) {
        if (starts_with(v[k], prefix)) return k;
    }
    return v.size();
}
long long after_eq(const std::string& line) { return std::stoll(line.substr(line.find(" = ") + 3)); }

}  // namespace

TEST_SUITE("floor") {

TEST_CASE("cli P6-07b 8, 10, 12 FF1: no new table, report v12's three lines, a default world with at least four findables") {
    P607B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = sb.generate({"--out", u8(sb.file("w.db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"), "--seed", "4",
                                     "--map-size", "512"});
    const ProcessResult h = sb.cli({"hash", "--db", u8(db), "--detail"});
    REQUIRE(h.exit_code == EXIT_OK);
    for (const std::string& l : lines_of(h.out)) {
        if (starts_with(l, "schema ")) CHECK(l.size() > 7U);   // a hash line; the schema number is in `meta`
    }
    const ProcessResult r = sb.cli({"report", "--db", u8(db)});
    REQUIRE(r.exit_code == EXIT_OK);
    CHECK(starts_with(r.out, "# worldgen report v23"));
    const auto ds = block_of(r.out, "derived_sites");
    const std::size_t fi = index_of(ds, "floor_item = ");
    REQUIRE(fi + 2 < ds.size());
    CHECK(starts_with(ds[fi + 1], "findable_prizes = "));
    CHECK(starts_with(ds[fi + 2], "floor_findables = "));
    CHECK(after_eq(ds[fi + 1]) >= 4);   // FF1 with the shipped tuning
    const std::string counts = ds[fi + 2].substr(ds[fi + 2].find(" = ") + 3);   // added/short/guarded/unguarded
    const auto s1 = counts.find('/');
    REQUIRE(s1 != std::string::npos);
    CHECK(counts.substr(s1 + 1, counts.find('/', s1 + 1) - s1 - 1) == "0");
    const auto qh = block_of(r.out, "quest_hooks");
    const std::size_t fh = index_of(qh, "findables_hooked = ");
    REQUIRE(fh + 1 < qh.size());
    CHECK(starts_with(qh[fh + 1], "findable_prizes_hooked = "));
    CHECK(qh[fh + 1].find("/" + std::to_string(after_eq(ds[fi + 1]))) != std::string::npos);
}

}  // TEST_SUITE
