// worldgen-cli and P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1) 8, 11 and 16.1 item 8:
// `worldgen-cli-tests-spellbooks`: `hash --detail` lists `spellbook`, `report` v8 prints the [spellbooks] block after
// [land_marks], `generate --until marks` writes the table empty and prints no block, and invariant 1 (every table but
// `meta` and `spellbook` equal between the full run and the `--until marks` run).
//
// Every case needs generator 0.49.0 and the switch UNMAPPED_P606_API (worldgen/tests/derive/p6_06_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P606_API 1   // (the same switch as worldgen/tests/derive/p6_06_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P606_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))))));
#else
    return false;
#endif
}
#define P606_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-06 not integrated (UNMAPPED_P606_API, generator 0.49.0): case not run");   \
            return;                                                                                \
        }                                                                                          \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, const std::string& until) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"),
                                     "--seed", "4", "--map-size", "512"};
    if (!until.empty()) {
        args.push_back("--until");
        args.push_back(until);
    }
    return sb.generate(args);
}
std::vector<std::string> detail_of(const Sandbox& sb, const fs::path& db, bool keep_spellbook) {
    const ProcessResult r = sb.cli({"hash", "--db", u8(db), "--detail"});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    std::vector<std::string> out;
    for (const std::string& line : lines_of(r.out)) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") || starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || (starts_with(line, "layer rock_district ") || starts_with(line, "table matter"))) continue;
        if (!keep_spellbook && starts_with(line, "table spellbook ")) continue;
        if (starts_with(line, "table chronicle ") || starts_with(line, "table quest_")) continue;   // P6-07
        out.push_back(line);
    }
    return out;
}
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

}  // namespace

TEST_SUITE("spellbooks") {

TEST_CASE("cli P6-06 8, 11, 13 invariant 1: spellbook in hash --detail, report v8, --until marks") {
    P606_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full", "");
    const fs::path marks = make(sb, "marks", "marks");
    bool listed = false;
    for (const auto& l : detail_of(sb, full, true)) listed = listed || starts_with(l, "table spellbook ");
    CHECK(listed);
    CHECK(detail_of(sb, full, false) == detail_of(sb, marks, false));
    // the --until marks world holds the table empty: its hash is the empty table's
    std::string empty_hash, full_hash;
    for (const auto& l : detail_of(sb, marks, true)) {
        if (starts_with(l, "table spellbook ")) empty_hash = l;
    }
    for (const auto& l : detail_of(sb, full, true)) {
        if (starts_with(l, "table spellbook ")) full_hash = l;
    }
    CHECK_FALSE(empty_hash.empty());
    const ProcessResult rf = sb.cli({"report", "--db", u8(full)});
    const ProcessResult rm = sb.cli({"report", "--db", u8(marks)});
    REQUIRE(rf.exit_code == EXIT_OK);
    REQUIRE(rm.exit_code == EXIT_OK);
    CHECK(starts_with(rf.out, "# worldgen report v23"));
    const auto blk = block_of(rf.out, "spellbooks");
    REQUIRE(blk.size() == 9U);
    const std::vector<std::string> keys = {"books = ", "copies = ", "copies_by_place = ", "copies_by_state = ", "copies_per_book = ",
                                           "books_with_one_copy = ", "lost = ", "most_at_one_site = "};
    for (std::size_t k = 0; k < keys.size(); ++k) CHECK_MESSAGE(starts_with(blk[k + 1], keys[k]), blk[k + 1]);
    CHECK(rf.out.find("\n[land_marks]\n") < rf.out.find("\n[spellbooks]\n"));
    CHECK(block_of(rm.out, "spellbooks").empty());
    // the earlier blocks are those of the --until marks run
    for (const char* b : {"routes", "derived_sites", "land_marks"}) CHECK(block_of(rf.out, b) == block_of(rm.out, b));
    if (blk[1] != "books = 0") CHECK(full_hash != empty_hash);
}

}  // TEST_SUITE
