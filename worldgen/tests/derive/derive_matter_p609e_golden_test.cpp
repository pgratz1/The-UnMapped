// P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2), 24 `worldgen-tests-matter-sides-golden`: the
// golden file p6-09e-sides.txt on shipped worlds: for seeds 0 to 4 at 512 the hash of each of the twelve matter tables,
// of the [great_matter] block and of the dossier's block headers, and the ten new counts. The same worlds at 1024
// (seeds 0, 1, 7 and 42) are in the slow suite `matter-sides-slow`.
//
// The golden comes from the Python reference (worldgen/tests/reference/p6_09b_matter_reference.py golden), run on
// 0.61.0 worlds of game/data; it is never regenerated from the C++ engine to make a test pass.
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md).

#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09e_api.hpp"

namespace {

using namespace p609e_f;

void check_golden_world(std::uint64_t seed, I64 size) {
    const std::string name = "shipped-" + std::to_string(seed) + "-" + std::to_string(size);
    CAPTURE(name);
    const std::string path = p609eapi::shipped_world(seed, size);
    const World w = read_world(path);
    REQUIRE(w.ran);
    for (const auto& [table, columns] : tables()) {
        const auto g = tokens(world_value(name, "table " + table));
        REQUIRE(g.size() == 2U);
        CHECK_MESSAGE(d(static_cast<I64>(w.rows(table).size())) == g[0], table << ": rows");
        CHECK_MESSAGE(table_hash(w.rows(table)) == g[1], table << ": the stored rows differ from the reference's");
    }
    for (const char* k : {"dark", "endings", "links", "rumour_towns", "rumours", "side_pass", "sideless", "sides", "two_sided", "voices"}) {
        CHECK_MESSAGE(w.meta.at(std::string("matter.") + k) == world_value(name, std::string("meta matter.") + k), k);
    }
    const auto block = report_block(p609eapi::world_report(path), "great_matter");
    const auto gb = tokens(world_value(name, "block"));
    CHECK(d(static_cast<I64>(block.size())) == gb.at(0));
    CHECK(lines_hash(block) == gb.at(1));
    const auto [text, error] = p609eapi::dossier(path);
    REQUIRE(error.empty());
    CHECK(headers_of_text(text) == dossier_headers(w));
    CHECK(p609eapi::index(path).error.empty());
}

}  // namespace

TEST_SUITE("matter-sides-golden") {

TEST_CASE("P6-09e 24: the golden names every world, table and count it must") {
    for (const std::string& name : world_names()) {
        CAPTURE(name);
        CHECK(with_prefix(golden(), "world " + name + " table ").size() == TABLE_COUNT);
        CHECK(with_prefix(golden(), "world " + name + " meta matter.").size() == 10U);
        CHECK(with_prefix(golden(), "world " + name + " block ").size() == 1U);
        CHECK(with_prefix(golden(), "world " + name + " dossier_skeleton ").size() == 1U);
        // invariants 13 and 14 on the reference's own result: two endings at least, a side with an opener
        CHECK(std::stoll(world_value(name, "meta matter.endings")) >= 2);
        CHECK(world_value(name, "meta matter.sideless") == "0");
    }
}

TEST_CASE("P6-09e 24: shipped seeds 0 to 4 at 512 store the reference's rows") {
    P609E_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) check_golden_world(seed, 512);
}

}  // TEST_SUITE

TEST_SUITE("matter-sides-slow" * doctest::skip()) {

TEST_CASE("P6-09e 24: shipped seeds 0, 1, 7 and 42 at 1024 store the reference's rows") {
    P609E_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{7}, std::uint64_t{42}}) check_golden_world(seed, 1024);
}

}  // TEST_SUITE
