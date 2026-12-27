// worldgen-cli and P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1) 12, 15 and 17:
// `worldgen-cli-tests-prizes`: `hash --detail` lists `dungeon_prize`, `report` v7 prints the new [derived_sites] lines,
// `generate --until routes` writes the table empty, and invariant 1 (every table but `meta` and the tables of `sites`
// and `marks` equal between the full run and the `--until routes` run).
//
// Every case needs generator 0.48.0 and the switch UNMAPPED_P604A_API (worldgen/tests/derive/p6_04a_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P604A_API 1   // (the same switch as worldgen/tests/derive/p6_04a_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P604A_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));
#else
    return false;
#endif
}
#define P604A_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-04a not integrated (UNMAPPED_P604A_API, generator 0.48.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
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
std::vector<std::string> detail_of(const Sandbox& sb, const fs::path& db, bool keep_later) {
    const ProcessResult r = sb.cli({"hash", "--db", u8(db), "--detail"});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    std::vector<std::string> out;
    for (const std::string& line : lines_of(r.out)) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") || starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || (starts_with(line, "layer rock_district ") || starts_with(line, "table matter"))) continue;
        bool later = false;
        for (const char* t : {"derived_site", "site_layout", "dungeon", "event_site", "dungeon_prize", "land_mark", "spellbook", "quest_template", "quest_template_param", "chronicle", "quest_hook", "quest_hook_param"}) {
            later = later || starts_with(line, "table " + std::string(t) + " ");
        }
        if (later && !keep_later) continue;
        out.push_back(line);
    }
    return out;
}

}  // namespace

TEST_SUITE("prizes") {

TEST_CASE("cli P6-04a 12, 15, 17 invariant 1: dungeon_prize in hash --detail, report v7, --until routes") {
    P604A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full", "");
    const fs::path routes = make(sb, "routes", "routes");
    // hash --detail lists the new table, and the earlier tables are those of the --until routes run
    const auto all = detail_of(sb, full, true);
    bool listed = false;
    for (const auto& l : all) listed = listed || starts_with(l, "table dungeon_prize ");
    CHECK(listed);
    CHECK(detail_of(sb, full, false) == detail_of(sb, routes, false));
    // report v7 with the new lines after dungeon_levels_p50; none in the --until routes world's report
    const ProcessResult r = sb.cli({"report", "--db", u8(full)});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    CHECK(starts_with(r.out, "# worldgen report v23"));
    const auto lines = lines_of(r.out);
    std::size_t at = 0;
    while (at < lines.size() && !starts_with(lines[at], "dungeon_levels_p50 = ")) ++at;
    REQUIRE(at < lines.size());
    const std::vector<std::string> keys = {"dens = ", "lost_artifacts = ", "fallen_temples = ", "prizes = ", "prizes_by_kind = ", "prize_items_by_class = ",
                                           "prize_items_by_quality = ", "prize_caches_by_kind = ", "prize_cache_worth = ", "dungeons_with_prize = "};
    for (std::size_t k = 0; k < keys.size(); ++k) {
        CAPTURE(keys[k]);
        REQUIRE(at + 1 + k < lines.size());
        CHECK(starts_with(lines[at + 1 + k], keys[k]));
    }
    const ProcessResult rr = sb.cli({"report", "--db", u8(routes)});
    REQUIRE(rr.exit_code == EXIT_OK);
    CHECK(rr.out.find("prizes_by_kind = ") == std::string::npos);
}

}  // TEST_SUITE
