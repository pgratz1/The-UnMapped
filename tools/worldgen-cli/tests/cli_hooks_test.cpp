// worldgen-cli and P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2) 9, 13 and 18.1 item 8,
// `worldgen-cli-tests-hooks`: `hash --detail` lists the five tables, `report` v10 prints [chronicles] and [quest_hooks]
// after [spellbooks], `generate --until spellbooks` writes the tables empty and prints neither block, and invariant 1
// (every table but `meta` and the five equal between the full run and the `--until spellbooks` run).
//
// Every case needs generator 0.51.0 and the switch UNMAPPED_P607_API (worldgen/tests/derive/p6_07_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P607_API 1   // (the same switch as worldgen/tests/derive/p6_07_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P607_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))));
#else
    return false;
#endif
}
#define P607_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-07 not integrated (UNMAPPED_P607_API, generator 0.51.0): case not run");   \
            return;                                                                                \
        }                                                                                          \
    } while (false)

const std::vector<std::string>& new_tables() {
    static const std::vector<std::string> t = {"chronicle", "quest_hook", "quest_hook_param", "quest_template", "quest_template_param"};
    return t;
}
fs::path make(const Sandbox& sb, const std::string& name, const std::string& until) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"),
                                     "--seed", "4", "--map-size", "512"};
    if (!until.empty()) {
        args.push_back("--until");
        args.push_back(until);
    }
    return sb.generate(args);
}
std::vector<std::string> detail_of(const Sandbox& sb, const fs::path& db, bool keep_new) {
    const ProcessResult r = sb.cli({"hash", "--db", u8(db), "--detail"});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    std::vector<std::string> out;
    for (const std::string& line : lines_of(r.out)) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") || starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || (starts_with(line, "layer rock_district ") || starts_with(line, "table matter"))) continue;
        bool is_new = false;
        for (const auto& t : new_tables()) is_new = is_new || starts_with(line, "table " + t + " ");
        if (!keep_new && is_new) continue;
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

TEST_SUITE("hooks") {

TEST_CASE("cli P6-07 9, 13, 15 invariant 1: the five tables in hash --detail, report v10, --until spellbooks") {
    P607_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path full = make(sb, "full", "");
    const fs::path until = make(sb, "spellbooks", "spellbooks");
    for (const auto& t : new_tables()) {
        bool listed = false;
        for (const auto& l : detail_of(sb, full, true)) listed = listed || starts_with(l, "table " + t + " ");
        CHECK_MESSAGE(listed, t);
    }
    CHECK(detail_of(sb, full, false) == detail_of(sb, until, false));
    const ProcessResult rf = sb.cli({"report", "--db", u8(full)});
    const ProcessResult ru = sb.cli({"report", "--db", u8(until)});
    REQUIRE(rf.exit_code == EXIT_OK);
    REQUIRE(ru.exit_code == EXIT_OK);
    CHECK(starts_with(rf.out, "# worldgen report v23"));
    const auto ch = block_of(rf.out, "chronicles");
    REQUIRE(ch.size() == 6U);
    const std::vector<std::string> ck = {"chronicles = ", "by_kind = ", "by_state = ", "in_dungeons = ", "survived = "};
    for (std::size_t k = 0; k < ck.size(); ++k) CHECK_MESSAGE(starts_with(ch[k + 1], ck[k]), ch[k + 1]);
    const auto hk = block_of(rf.out, "quest_hooks");
    REQUIRE(hk.size() == 18U);
    const std::vector<std::string> hkeys = {"templates = 26", "hooks = ", "templates_present = ", "by_template = ", "by_class = ", "givers = ",
                                            "fallback = ", "capped = ", "floor_added = ", "floor_short = ", "variety_short = ", "dungeons_hooked = ",
                                            "prize_dungeons = ", "prize_dungeons_unhooked = ", "findables = ", "findables_hooked = ", "findable_prizes_hooked = "};
    for (std::size_t k = 0; k < hkeys.size(); ++k) CHECK_MESSAGE(starts_with(hk[k + 1], hkeys[k]), hk[k + 1]);
    const auto sp = rf.out.find("\n[spellbooks]\n");
    const auto cp = rf.out.find("\n[chronicles]\n");
    const auto qp = rf.out.find("\n[quest_hooks]\n");
    CHECK(sp < cp);
    CHECK(cp < qp);
    CHECK(block_of(ru.out, "chronicles").empty());
    CHECK(block_of(ru.out, "quest_hooks").empty());
    // the earlier blocks are those of the --until spellbooks run
    for (const char* b : {"routes", "derived_sites", "land_marks", "spellbooks"}) CHECK(block_of(rf.out, b) == block_of(ru.out, b));
}

}  // TEST_SUITE
