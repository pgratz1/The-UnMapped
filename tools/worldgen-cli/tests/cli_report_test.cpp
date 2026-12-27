// worldgen-cli report, spec P0-04 sections 7 and 12.4, with the amendments
// of section 14.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

#include "cli_test_support.hpp"
#include "p0_04_reference.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/testing.hpp"

namespace {

using namespace clitest;

template <class T>
std::string layer_line(const std::string& name, const char* format, const std::vector<T>& cells) {
    const auto blob = worldgen::db::encode_layer_blob(p004::grid_of<T>(256, 256, cells), worldgen::db::Codec::delta_varint);
    const auto [lo, hi] = std::minmax_element(cells.begin(), cells.end());
    return name + " " + format + " 256x256 codec=1 bytes=" + std::to_string(blob.size()) +
           " min=" + std::to_string(static_cast<long long>(*lo)) + " max=" + std::to_string(static_cast<long long>(*hi));
}

}  // namespace

TEST_CASE("cli 12.4: empty world, seed 0, exact text of section 7") {
    Sandbox sb;
    const fs::path world = sb.generate({"--until", "none", "--seed", "0"});
    const ProcessResult r = sb.cli({"report", "--db", u8(world)});
    INFO("stderr: ", r.err);
    CHECK(r.exit_code == EXIT_OK);
    CHECK(r.out == cli_report_seed_0());
    CHECK(r.err.empty());
    // On Windows in particular: no CR byte (4.4, 12.1).
    CHECK(r.out.find('\r') == std::string::npos);
    // --force without --out is accepted and has no effect (amendment 9).
    const ProcessResult f = sb.cli({"report", "--db", u8(world), "--force"});
    CHECK(f.exit_code == EXIT_OK);
    CHECK(f.out == cli_report_seed_0());
}

// Amendment 15: a scrubbed phrase has no backslash or control byte, so the
// escaping of 12.4 is checked on a test-only world: the seed-0 empty world
// with one extra meta row written through the test hook. The reader tolerates
// unknown meta keys (P0-02 5.5); the report prints every meta row (section 7).
TEST_CASE("cli 12.4: escaping in meta values (test-only world)") {
    Sandbox sb;
    auto world_with = [&](const std::string& name, const std::string& sql_value) {
        const fs::path world = sb.generate({"--until", "none", "--seed", "0", "--out", u8(sb.file(name))});
        const auto s = worldgen::db::testing::execute_on_file(
            u8(world), "INSERT INTO meta (key, value) VALUES ('zz.test_value', " + sql_value + ")");
        REQUIRE(s.ok());
        return world;
    };
    auto report_with_line = [](const std::string& line) {
        std::string s = "# worldgen report v23\n[meta]\n";
        for (const auto& [k, v] : cli_meta_rows(0)) {
            s += v.empty() ? k + " =\n" : k + " = " + v + "\n";
        }
        s += line;
        s += "[tables]\nage = 0\nartifact = 0\nartifact_holding = 0\nartifact_kind = 0\nbeast = 0\nbeast_population = 0\nbiome = 0\nbook = 0\nchronicle = 0\ncivilization = 0\nclimate = 0\ncreature_kind = 0\ncreature_place = 0\ncreature_rule = 0\nculture = 0\nderived_site = 0\ndungeon = 0\ndungeon_prize = 0\nevent = 0\nevent_cause = 0\nevent_kind = 0\nevent_kind_role = 0\nevent_kind_value = 0\nevent_participant = 0\nevent_site = 0\nevent_value = 0\nfaction = 0\nfigure = 0\ngod = 0\nguild_kind = 0\nland_mark = 0\nland_mood = 0\nlayer = 0\nmatter = 0\nmatter_actor = 0\nmatter_dungeon = 0\nmatter_ending = 0\nmatter_event = 0\nmatter_hook = 0\nmatter_key = 0\nmatter_kind = 0\nmatter_link = 0\nmatter_place = 0\nmatter_rumour = 0\nmatter_side = 0\nmeta = 18\nmonster = 0\nmonster_kind = 0\npass = 0\nphase = 0\nplan_kit = 0\nplan_part = 0\nquest_hook = 0\nquest_hook_param = 0\nquest_template = 0\nquest_template_param = 0\nrace = 0\nrace_biome = 0\nrace_relation = 0\nregion = 0\nregion_biome = 0\nregion_border = 0\nregion_control = 0\nregion_name = 0\nrelation = 0\nroad = 0\nrock_district = 0\nsettlement = 0\nsettlement_census = 0\nsettlement_race = 0\nsite = 0\nsite_layout = 0\nsite_plan = 0\nsky_constellation = 0\nsky_day = 0\nsky_line = 0\nsky_star = 0\nsky_tide = 0\nspellbook = 0\nstructure = 0\nstructure_digger = 0\nstructure_item = 0\nstructure_kit = 0\nstructure_level = 0\nstructure_link = 0\nstructure_room = 0\nstructure_site = 0\nstructure_style = 0\n[layers]\n(none)\n";
        return s;
    };
    SUBCASE("backslash and tab") {
        const fs::path world = world_with("w.db", "'a\\b' || char(9) || 'c'");
        const ProcessResult r = sb.cli({"report", "--db", u8(world)});
        INFO("stderr: ", r.err);
        REQUIRE(r.exit_code == EXIT_OK);
        CHECK(contains(r.out, "\nzz.test_value = a\\\\b\\x09c\n"));
        CHECK(r.out == report_with_line("zz.test_value = a\\\\b\\x09c\n"));
    }
    SUBCASE("other control characters and UTF-8") {
        // x 0x01 y 0x1F 0x7F "Ünmapped Wörld" LF z CR
        const fs::path world = world_with(
            "w.db", "'x' || char(1) || 'y' || char(31) || char(127) || CAST(X'C39C6E6D61707065642057C3B6726C64' AS TEXT) || "
                    "char(10) || 'z' || char(13)");
        const ProcessResult r = sb.cli({"report", "--db", u8(world)});
        INFO("stderr: ", r.err);
        REQUIRE(r.exit_code == EXIT_OK);
        CHECK(contains(r.out, "\nzz.test_value = x\\x01y\\x1F\\x7F" + std::string(PHRASE_NON_ASCII) + "\\x0Az\\x0D\n"));
        CHECK(r.out.find('\r') == std::string::npos);
    }
}

TEST_CASE("cli 12.4: test-pattern world") {
    Sandbox sb;
    const fs::path world = sb.generate({"--seed", "0", "--test-pattern"});
    const ProcessResult r = sb.cli({"report", "--db", u8(world)});
    REQUIRE(r.exit_code == EXIT_OK);
    const std::vector<std::string> lines = lines_of(r.out);
    REQUIRE(lines.size() == 112);  // P6-09 17.1: nine structure tables;  // P6-08d 11: five sky tables;  // P6-08a 13.1: four tables;  // P6-06 8.1: spellbook;  // P6-04a 12.1: dungeon_prize;  // P6-05: land_mark;  // P6-04 12.1: four tables;  // P6-03: road; FA-03 12.1: guild_kind; 17 meta rows and 37 tables since schema 15 (P5-08 9)
    CHECK(r.out.back() == '\n');
    CHECK(lines[0] == "# worldgen report v23");
    CHECK(lines[1] == "[meta]");
    CHECK(lines[18] == "stages = test_pattern");
    CHECK(lines[19] == "[tables]");
    std::vector<std::string> tables;
    for (const char* t : {"age", "artifact", "artifact_holding", "artifact_kind", "beast", "beast_population", "biome", "book", "chronicle", "civilization", "climate", "creature_kind", "creature_place", "creature_rule", "culture", "derived_site", "dungeon", "dungeon_prize", "event", "event_cause", "event_kind",
                          "event_kind_role", "event_kind_value", "event_participant", "event_site", "event_value", "faction", "figure", "god", "guild_kind", "land_mark", "land_mood", "layer", "matter", "matter_actor", "matter_dungeon", "matter_ending", "matter_event", "matter_hook", "matter_key", "matter_kind", "matter_link", "matter_place", "matter_rumour", "matter_side",
                          "meta", "monster", "monster_kind", "pass", "phase", "plan_kit", "plan_part", "quest_hook", "quest_hook_param", "quest_template", "quest_template_param", "race", "race_biome", "race_relation", "region", "region_biome", "region_border",
                          "region_control", "region_name", "relation", "road", "rock_district", "settlement", "settlement_census", "settlement_race", "site", "site_layout", "site_plan", "sky_constellation", "sky_day", "sky_line", "sky_star", "sky_tide", "spellbook", "structure", "structure_digger", "structure_item", "structure_kit", "structure_level", "structure_link", "structure_room", "structure_site", "structure_style"}) {
        const std::string n(t);
        tables.push_back(n + " = " + (n == "layer" ? "3" : n == "meta" ? "17" : "0"));
    }
    for (std::size_t k = 0; k < tables.size(); ++k) {
        CHECK(lines[20 + k] == tables[k]);
    }
    CHECK(lines[108] == "[layers]");   // P6-09: 76 tables
    CHECK(starts_with(lines[109], "test.ramp u8 256x256 codec=1 bytes="));
    CHECK(lines[109].substr(lines[109].size() - 14) == " min=0 max=255");
    CHECK(lines[109] == layer_line("test.ramp", "u8", p004::ramp_cells()));
    CHECK(lines[110] == layer_line("test.hash", "u8", p004::hash_cells(0)));
    CHECK(lines[111] == layer_line("test.noise", "i16", p004::noise_cells(0)));
    MESSAGE("seed-0 pattern report layer lines:\n", lines[109], "\n", lines[110], "\n", lines[111]);
}

TEST_CASE("cli 12.4: --out writes the same bytes as stdout") {
    Sandbox sb;
    const fs::path world = sb.generate({"--seed", "0", "--test-pattern"});
    const ProcessResult to_stdout = sb.cli({"report", "--db", u8(world)});
    REQUIRE(to_stdout.exit_code == EXIT_OK);
    const fs::path out = sb.file("report.txt");
    const ProcessResult to_file = sb.cli({"report", "--db", u8(world), "--out", u8(out)});
    REQUIRE(to_file.exit_code == EXIT_OK);
    CHECK(to_file.out.empty());  // amendment 9
    CHECK(read_text(out) == to_stdout.out);

    const ProcessResult refused = sb.cli({"report", "--db", u8(world), "--out", u8(out)});
    CHECK(refused.exit_code == EXIT_OUTPUT);
    CHECK(refused.out.empty());
    write_text(out, "old");
    CHECK(sb.cli({"report", "--db", u8(world), "--out", u8(out)}).exit_code == EXIT_OUTPUT);
    CHECK(read_text(out) == "old");
    CHECK(sb.cli({"report", "--db", u8(world), "--out", u8(out), "--force"}).exit_code == EXIT_OK);
    CHECK(read_text(out) == to_stdout.out);
    CHECK(sb.cli({"report", "--db", u8(world), "--out", u8(sb.file("no/dir/r.txt"))}).exit_code == EXIT_OUTPUT);
}

TEST_CASE("cli 12.4: report errors and excluded tables") {
    Sandbox sb;
    write_text(sb.file("text.db"), "plain text\n");
    CHECK(sb.cli({"report", "--db", u8(sb.file("text.db"))}).exit_code == EXIT_INPUT);
    CHECK(sb.cli({"report", "--db", u8(sb.files())}).exit_code == EXIT_INPUT);  // a directory

    // sqlite_* tables (here sqlite_stat1, made by ANALYZE) are not listed.
    const fs::path world = sb.generate({"--until", "none", "--seed", "0", "--out", u8(sb.file("w.db"))});
    REQUIRE(worldgen::db::testing::execute_on_file(u8(world), "ANALYZE").ok());
    const ProcessResult r = sb.cli({"report", "--db", u8(world)});
    CHECK(r.exit_code == EXIT_OK);
    CHECK(r.out == cli_report_seed_0());
}
