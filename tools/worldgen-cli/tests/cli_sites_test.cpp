// worldgen-cli and P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r3) 23.1
// `worldgen-cli-tests-sites`: `generate --until routes` and `--until sites` (3), `report` v5 with and without
// [derived_sites] (15), and `render --markers` drawing the derived sites (16.2, r3: each glyph's centre is its body,
// in the kind's fill colour, where no history glyph or later derived glyph covers it).
//
// Every case needs generator 0.46.0 and the switch UNMAPPED_P604_API (worldgen/tests/derive/p6_04_api.hpp); before
// integration each returns with a MESSAGE. The rows are read with the test writer's port (p6_04_checks.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../../../worldgen/tests/derive/p6_04_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P604_API 1   // (the same switch as worldgen/tests/derive/p6_04_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P604_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.46.0") || worldgen::GENERATOR_VERSION == std::string_view("0.47.0") ||
           (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));   // P6-04a: rows up to L unchanged
#else
    return false;
#endif
}
#define P604_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-04 not integrated (UNMAPPED_P604_API, generator 0.46.0): case not run");   \
            return;                                                                                \
        }                                                                                          \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, const std::string& until) {
    // P6-09a L-A42 (round 3): the control root, as every suite of a stage before P6-09a. The seed 0 world of the
    // shipped root moved with the critic round's rules, and with it the share of derived glyphs left uncovered
    // that the --markers case counts; on the control root the world is the 0.60.0 one the case was written for.
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(clitest::control_data()),
                                     "--seed", "0", "--map-size", "512"};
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
        // file, schema, meta and the four tables of 12.1 differ by design
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") || starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || starts_with(line, "layer rock_district ") || starts_with(line, "table derived_site ") ||
            starts_with(line, "table site_layout ") || starts_with(line, "table dungeon ") || starts_with(line, "table event_site ") ||
            starts_with(line, "table dungeon_prize ") ||   // P6-04a: the stage's fifth table
            (starts_with(line, "table spellbook ") || starts_with(line, "table chronicle ") || starts_with(line, "table quest_"))) {   // P6-06: the stage spellbooks after marks
            continue;
        }
        out.push_back(line);
    }
    return out;
}
std::vector<std::string> stages_of(const fs::path& db) {
    auto r = worldgen::db::WorldReader::open(u8(db));
    REQUIRE(r.ok());
    return r.value().stages();
}

}  // namespace

TEST_SUITE("sites") {

TEST_CASE("cli P6-04 3, 15: --until routes and --until sites; report v5 with [derived_sites] only on the full run") {
    P604_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path routes = make(sb, "routes", "routes");
    const fs::path full = make(sb, "full", "sites");
    const fs::path dflt = make(sb, "default", "");
    const auto sr = stages_of(routes), sf = stages_of(full);
    CHECK(std::find(sr.begin(), sr.end(), "sites") == sr.end());
    REQUIRE_FALSE(sf.empty());
    CHECK(sf.back() == "sites");
    // --until sites is the full run, byte for byte in every table but those the stage marks (P6-05) writes
    {
        const ProcessResult a = sb.cli({"hash", "--db", u8(full), "--detail"});
        const ProcessResult b = sb.cli({"hash", "--db", u8(dflt), "--detail"});
        REQUIRE(a.exit_code == EXIT_OK);
        REQUIRE(b.exit_code == EXIT_OK);
        const auto keep = [](const std::string& out) {
            std::vector<std::string> v;
            for (const std::string& l : lines_of(out)) {
                if (!starts_with(l, "file ") && !starts_with(l, "schema ") && !starts_with(l, "table meta ") &&
                // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
                    !starts_with(l, "table land_mark ") && !starts_with(l, "table layer ") && !starts_with(l, "table rock_district ") && !starts_with(l, "table plan_kit ") && !starts_with(l, "table plan_part ") && !starts_with(l, "table land_mood ") && !starts_with(l, "table creature_kind ") && !starts_with(l, "table creature_rule ") && !(starts_with(l, "table creature_place ") || (starts_with(l, "table sky_") || starts_with(l, "table structure"))) && !starts_with(l, "table site_plan ") && !(starts_with(l, "layer rock_district ") || starts_with(l, "table matter")) && !starts_with(l, "table spellbook ") && !starts_with(l, "table chronicle ") && !starts_with(l, "table quest_")) {
                    v.push_back(l);
                }
            }
            return v;
        };
        CHECK(keep(a.out) == keep(b.out));
    }
    const std::string rr = report_of(sb, routes), rf = report_of(sb, full);
    CHECK(starts_with(rr, "# worldgen report v23\n"));
    CHECK(starts_with(rf, "# worldgen report v23\n"));
    CHECK(rr.find("[derived_sites]") == std::string::npos);
    const std::size_t at = rf.find("\n[derived_sites]\n");
    REQUIRE(at != std::string::npos);
    CHECK(rf.find("\n[routes]\n") < at);
    // every line before the block is the --until routes report's but for the stage's meta lines
    std::set<std::string> lr;
    for (const std::string& l : lines_of(rr)) lr.insert(l);
    for (const std::string& l : lines_of(rf.substr(0, at + 1))) {
        if (lr.count(l) != 0U) continue;
        const bool known = starts_with(l, "sites.barrow_min_dead = ") || starts_with(l, "sites.fallbacks = ") || starts_with(l, "stages = ") ||
                           starts_with(l, "meta = ") || starts_with(l, "derived_site = ") || starts_with(l, "site_layout = ") ||
                           starts_with(l, "dungeon = ") || starts_with(l, "event_site = ") ||
                           // P6-04a (0.48.0): the stage's prize meta keys (L-P9), the den fallbacks and the new table
                           starts_with(l, "prizes.") || starts_with(l, "sites.den_fallbacks = ") || starts_with(l, "dungeon_prize = ");
        CHECK_MESSAGE(known, "a line before [derived_sites] that the --until routes report lacks: " << l);
    }
    // the block's keys, in 15's order
    std::size_t from = at;
    for (const char* key : {"battles", "battlefields", "battlefields_at_pass", "battlefields_beside_road_permille", "barrows", "tombs", "burial_grounds", "graves",
                                 "ruins", "placement_fallbacks", "resting_artifacts", "dungeons", "dungeons_with_content", "dungeons_by_origin", "dungeon_inhabitants",
                                 "dungeon_goals", "dungeon_levels_p50", "event_site_rows"}) {
        const std::string k = key;
        const std::size_t p = rf.find("\n" + k + " = ", from);
        CHECK_MESSAGE(p != std::string::npos, k);
        if (p != std::string::npos) from = p + 1;
    }
    // invariant 8: every table that exists at 0.45.0 but meta, and every layer, as --until routes
    CHECK(detail_of(sb, routes) == detail_of(sb, full));
}

TEST_CASE("cli P6-04 16.2: render --markers draws the derived sites' glyphs") {
    P604_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world", "");
    const p604_f::World w = p604_f::load_world(u8(db));
    REQUIRE(w.stored.has_value());
    // the centre of each glyph of kinds 11 to 14 is its body (16.1, r3), drawn in the kind's fill colour (16.2):
    // battlefield (170,30,30), barrow (112,132,82), tomb and grave MARKER_TOMB (165,165,175)
    std::vector<std::pair<p604_f::I64, std::array<std::uint8_t, 3>>> ink;
    for (const p604_f::DRow& r : w.stored->derived) {
        if (r[1] < 11 || r[1] > 14 || r[7] > w.E) continue;
        const std::array<std::uint8_t, 3> fill = r[1] == 11 ? std::array<std::uint8_t, 3>{170, 30, 30}
                                                 : r[1] == 12 ? std::array<std::uint8_t, 3>{112, 132, 82}
                                                              : std::array<std::uint8_t, 3>{165, 165, 175};
        ink.emplace_back(w.cell(r[3], r[4]), fill);
    }
    REQUIRE_FALSE(ink.empty());
    const auto black = [&](const fs::path& png) {
        const std::vector<std::uint8_t> bytes = read_bytes(png);
        const pngtest::Image img = pngtest::decode(bytes);
        REQUIRE(img.ok);
        std::size_t n = 0;
        for (const auto& [c, fill] : ink) {
            const std::size_t o = static_cast<std::size_t>(c) * 3U;
            n += img.rgb[o] == fill[0] && img.rgb[o + 1] == fill[1] && img.rgb[o + 2] == fill[2] ? 1U : 0U;
        }
        return n;
    };
    const ProcessResult r = sb.cli({"render", "--db", u8(db), "--composite", "map", "--markers", "--out", u8(sb.file("m.png"))});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    const std::size_t with = black(sb.file("m.png"));
    // most centres show ink; the rest lie under a history glyph, drawn above (16.2's order)
    CHECK(with * 2U > ink.size());
    // without markers no derived glyph is drawn: far fewer centres show their fill colour
    const ProcessResult r0 = sb.cli({"render", "--db", u8(db), "--composite", "map", "--out", u8(sb.file("plain.png"))});
    REQUIRE(r0.exit_code == EXIT_OK);
    CHECK(black(sb.file("plain.png")) * 4U < with);
}

}  // TEST_SUITE
