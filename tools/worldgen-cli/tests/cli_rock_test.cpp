// worldgen-cli and P6-07a rock character (docs/specs/p6-07a-rock-character.md r1) 18.1 `worldgen-cli-tests-rock`:
// `generate --until hooks` and the full run (3), `report` v12 with and without [rock] (13), and `render --composite rock`
// and `rock_type` and `render --layer rock_district` (14).
//
// Every case needs generator 0.53.0 and the switch UNMAPPED_P607A_API (worldgen/tests/derive/p6_07a_api.hpp); before
// integration each returns with a MESSAGE. The rows are read, recomputed and drawn with the test writer's port
// (p6_07a_checks.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_07a_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P607A_API 1   // (the same switch as worldgen/tests/derive/p6_07a_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P607A_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))));
#else
    return false;
#endif
}
#define P607A_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-07a not integrated (UNMAPPED_P607A_API, generator 0.53.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, const std::string& until) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"),
                                     "--seed", "1", "--map-size", "512"};
    if (!until.empty()) {
        args.push_back("--until");
        args.push_back(until);
    }
    return sb.generate(args);
}
std::string report_of(const Sandbox& sb, const fs::path& db) {
    const ProcessResult r = sb.cli({"report", "--db", u8(db)});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
std::vector<std::string> detail_of(const Sandbox& sb, const fs::path& db) {
    const ProcessResult r = sb.cli({"hash", "--db", u8(db), "--detail"});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    std::vector<std::string> out;
    for (const std::string& line : lines_of(r.out)) {
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") ||
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
            starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || (starts_with(line, "layer rock_district ") || starts_with(line, "table matter")) ||
            starts_with(line, "table quest_") || starts_with(line, "table chronicle ")) continue;   // P6-08a r2 12a.1: hooks runs after rock
        out.push_back(line);
    }
    return out;
}
std::vector<std::uint8_t> render(const Sandbox& sb, const fs::path& db, const std::vector<std::string>& what, const std::string& name) {
    std::vector<std::string> args = {"render", "--db", u8(db), "--out", u8(sb.file(name))};
    args.insert(args.end(), what.begin(), what.end());
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    const pngtest::Image img = pngtest::decode(read_bytes(sb.file(name)));
    REQUIRE(img.ok);
    return img.rgb;
}

}  // namespace

TEST_SUITE("rock") {

TEST_CASE("cli P6-07a 3, 13, 16 invariant 4: --until spellbooks skips rock; report v12 with [rock] last only on the full run") {
    P607A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path hooks = make(sb, "spellbooks", "spellbooks");   // P6-08a 3 [r2]: the stage before rock
    const fs::path full = make(sb, "full", "");
    {
        auto a = worldgen::db::WorldReader::open(u8(hooks));
        auto b = worldgen::db::WorldReader::open(u8(full));
        REQUIRE(a.ok());
        REQUIRE(b.ok());
        const auto sa = a.value().stages(), sbs = b.value().stages();
        CHECK(std::find(sa.begin(), sa.end(), "rock") == sa.end());
        REQUIRE_FALSE(sbs.empty());
        CHECK(sbs.back() == "matter");   // P6-08a 3 [r2]: hooks is the last stage
        CHECK(std::find(sbs.begin(), sbs.end(), "rock") != sbs.end());
        CHECK_FALSE(a.value().read_layer("rock_district").ok());
        CHECK(b.value().read_layer("rock_district").ok());
    }
    const std::string rh = report_of(sb, hooks), rf = report_of(sb, full);
    CHECK(starts_with(rh, "# worldgen report v23\n"));
    CHECK(starts_with(rf, "# worldgen report v23\n"));
    CHECK(rh.find("[rock]") == std::string::npos);
    const std::size_t at = rf.find("\n[rock]\n");
    REQUIRE(at != std::string::npos);
    const p607a_f::World w = p607a_f::load_world(u8(full));
    const auto t = p607a_f::tuning_from_meta(w.meta);
    REQUIRE(t.has_value());
    const p607a_f::Result res = p607a_f::derive(w.seed, w.n, w.elev, w.water, w.ore, *t);
    std::string want;
    for (const std::string& l : p607a_f::rock_lines(res.rows, res.L, res.speckle, res.applied, res.F, w.n)) want += l + "\n";
    const std::size_t plans_at = rf.find("\n[plans]\n", at + 1);   // P6-08: [plans] follows [rock]
    REQUIRE(plans_at != std::string::npos);
    CHECK(rf.substr(at + 1, plans_at - at) == want);
    // every line before the block is the --until hooks report's but for the stage's meta, table and layer lines
    std::set<std::string> ls;
    for (const std::string& l : lines_of(rh)) ls.insert(l);
    // P6-08a r2 12a.1: hooks now runs after rock, so the [chronicles] and [quest_hooks] blocks (which the report
    // prints between [spellbooks] and [rock]) are the full run's only
    const std::size_t chron_at = rf.find("\n[chronicles]\n");
    const std::string before = chron_at != std::string::npos && chron_at < at ? rf.substr(0, chron_at + 1) : rf.substr(0, at + 1);
    for (const std::string& l : lines_of(before)) {
        if (ls.count(l) != 0U) continue;
        // P6-09b: the full run ends with the stage matter: its table lines (`matter = `, `matter_<table> = `) and meta keys (`matter.<key> = `)
        const bool known = starts_with(l, "matter") || starts_with(l, "rock.") || starts_with(l, "sky.") || starts_with(l, "sky_") || starts_with(l, "structures.") || starts_with(l, "structure") || starts_with(l, "hooks.") || starts_with(l, "chronicles.") || starts_with(l, "quest_") || starts_with(l, "chronicle = ") || starts_with(l, "plans.") || starts_with(l, "moods.") || starts_with(l, "creatures.") || starts_with(l, "creature_") || starts_with(l, "land_mood") || starts_with(l, "plan_") || starts_with(l, "site_plan") || starts_with(l, "stages = ") || starts_with(l, "meta = ") || starts_with(l, "rock_district") ||
                           starts_with(l, "layer = ");
        CHECK_MESSAGE(known, "a line before [rock] that the --until hooks report lacks: " << l);
    }
    // invariant 4: every other table and layer as the --until hooks run
    CHECK(detail_of(sb, hooks) == detail_of(sb, full));
    CHECK(w.stored.has_value());
    CHECK(*w.stored == res.rows);
}

TEST_CASE("cli P6-07a 14.2: render --composite rock and rock_type are the port's tint of the map; --layer rock_district renders") {
    P607A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world", "");
    const p607a_f::World w = p607a_f::load_world(u8(db));
    REQUIRE(w.stored.has_value());
    REQUIRE(w.layer.has_value());
    const auto t = p607a_f::tuning_from_meta(w.meta);
    REQUIRE(t.has_value());
    const p607a_f::Mask m = p607a_f::rock_mask(w.elev, w.water, w.n, *t);
    const std::vector<std::uint8_t> map1 = render(sb, db, {"--composite", "map"}, "map.png");
    for (const bool by_type : {false, true}) {
        CAPTURE(by_type);
        const std::vector<std::uint8_t> got = render(sb, db, {"--composite", by_type ? "rock_type" : "rock"}, by_type ? "rt.png" : "r.png");
        CHECK(got == p607a_f::composite(map1, *w.layer, *w.stored, w.water, m, w.n, by_type, 1));
    }
    const ProcessResult r = sb.cli({"render", "--db", u8(db), "--layer", "rock_district", "--out", u8(sb.file("layer.png"))});
    INFO("stderr: ", r.err);
    CHECK(r.exit_code == EXIT_OK);
    // without the stage the composite is refused (not available)
    const fs::path hooks = make(sb, "spellbooks", "spellbooks");   // P6-08a 3 [r2]: the stage before rock
    CHECK(sb.cli({"render", "--db", u8(hooks), "--composite", "rock", "--out", u8(sb.file("no.png"))}).exit_code != EXIT_OK);
}

}  // TEST_SUITE
