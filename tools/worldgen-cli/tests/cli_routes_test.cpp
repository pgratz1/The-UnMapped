// worldgen-cli and the P6-03 road network (docs/specs/p6-03-road-network.md r1) 24.1 `worldgen-cli-tests-routes`:
// `generate --until history` and `--until routes` (3), `report` v4 with and without [routes] (16), the two worlds equal
// but for `road` and `meta` (21 invariant 9 through `hash --detail`), and `render --markers` drawing the routes under
// the markers (17.2): the core colour where a road is in force at E and no glyph covers it.
//
// Every case needs generator 0.45.0 and the switch UNMAPPED_P603_API (worldgen/tests/derive/p6_03_api.hpp); before
// integration each returns with a MESSAGE. The road rows are read and decoded with the test writer's port
// (worldgen/tests/derive/p6_03_checks.hpp), which uses no P6-03 library API.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_03_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P603_API 1   // (the same switch as worldgen/tests/derive/p6_03_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P603_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.46.0") || worldgen::GENERATOR_VERSION == std::string_view("0.47.0") ||
           (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));   // P6-04, P6-05, P6-04a: no route change
#else
    return false;
#endif
}
#define P603_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-03 not integrated (UNMAPPED_P603_API, generator 0.46.0): case not run");   \
            return;                                                                                \
        }                                                                                          \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, const std::string& until) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"),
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
        // file, schema (its page count moves with the new table), meta and road differ by design
        // P6-04 (0.46.0): the stage sites after routes fills four tables of its own, so --until routes is no longer
        // the full run; the two runs agree on everything else
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") || starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || (starts_with(line, "layer rock_district ") || starts_with(line, "table matter")) || starts_with(line, "table road ") ||
            starts_with(line, "table derived_site ") || starts_with(line, "table site_layout ") || starts_with(line, "table dungeon ") ||
            starts_with(line, "table event_site ") || starts_with(line, "table land_mark ") ||
            starts_with(line, "table dungeon_prize ") || (starts_with(line, "table spellbook ") || starts_with(line, "table chronicle ") || starts_with(line, "table quest_"))) {   // P6-06: spellbooks after marks
            // P6-04a: the stage sites' fifth table   // P6-05: the stage marks after sites
            continue;
        }
        out.push_back(line);
    }
    return out;
}
pngtest::Image png_of(const fs::path& p) {
    const std::vector<std::uint8_t> bytes = read_bytes(p);
    return pngtest::decode(bytes);
}
std::vector<std::string> stages_of(const fs::path& db) {
    auto r = worldgen::db::WorldReader::open(u8(db));
    REQUIRE(r.ok());
    return r.value().stages();
}

}  // namespace

TEST_SUITE("routes") {

TEST_CASE("cli P6-03 3, 16: --until history and --until routes; report v4 with [routes] only on the full run") {
    P603_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path hist = make(sb, "hist", "history");
    const fs::path full = make(sb, "full", "routes");
    const fs::path dflt = make(sb, "default", "");
    const auto sh = stages_of(hist), sf = stages_of(full);
    CHECK(std::find(sh.begin(), sh.end(), "routes") == sh.end());
    REQUIRE_FALSE(sf.empty());
    CHECK(sf.back() == "routes");
    // --until routes is the full run but for the four tables of P6-04
    CHECK(detail_of(sb, full) == detail_of(sb, dflt));
    {
        auto a = worldgen::db::WorldReader::open(u8(full));
        auto b = worldgen::db::WorldReader::open(u8(dflt));
        REQUIRE(a.ok());
        REQUIRE(b.ok());
        CHECK(p603_f::read_road_table(a.value()) == p603_f::read_road_table(b.value()));
    }
    const std::string rh = report_of(sb, hist), rf = report_of(sb, full);
    CHECK(starts_with(rh, "# worldgen report v23\n"));
    CHECK(starts_with(rf, "# worldgen report v23\n"));
    CHECK(rh.find("[routes]") == std::string::npos);
    const std::size_t at = rf.find("\n[routes]\n");
    REQUIRE(at != std::string::npos);
    // every v3 line unchanged: the full report is the history report plus the block; before it only the meta lines of
    // the stage differ (`stages`, the three keys of L-N2, L-N8 and L-N9 and P6-06a's routes.ferry_permille, the table list's `meta` and `road` counts)
    std::set<std::string> lh;
    for (const std::string& l : lines_of(rh)) lh.insert(l);
    std::size_t extra = 0;
    for (const std::string& l : lines_of(rf.substr(0, at + 1))) {
        if (lh.count(l) != 0U) continue;
        ++extra;
        const bool known = starts_with(l, "routes.bridge_cells = ") || starts_with(l, "routes.shared_ground = ") ||
                           starts_with(l, "routes.trails_untraced = ") ||
                           starts_with(l, "routes.ferry_permille = ") ||   // P6-06a 2.7
                           starts_with(l, "stages = ") || starts_with(l, "meta = ") || starts_with(l, "road = ");
        CHECK_MESSAGE(known, "a line before [routes] that the --until history report lacks: " << l);
    }
    CHECK_MESSAGE(extra <= 7U, "lines before [routes] that the --until history report lacks: " << extra);
    for (const std::string& k : p603_f::routes_keys()) CHECK_MESSAGE(rf.find("\n" + k + " = ", at) != std::string::npos, k);
    // 21 invariant 9: every table but road and meta, and every layer, as --until history
    CHECK(detail_of(sb, hist) == detail_of(sb, full));
}

TEST_CASE("cli P6-03 17.2: render --markers draws the routes at E under the markers") {
    P603_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world", "");
    auto opened = worldgen::db::WorldReader::open(u8(db));
    REQUIRE(opened.ok());
    const auto rows = p603_f::read_road_table(opened.value());
    REQUIRE(rows.has_value());
    const auto N = static_cast<p603_f::I64>(opened.value().map_size());
    const p603_f::I64 E = std::stoll(opened.value().meta("history_end_year").value_or("0"));
    std::vector<p603_f::I32> core;
    for (const p603_f::Row& r : *rows) {
        if ((r.kind == 1 || r.kind == 2) && p603_f::in_force(r, E)) {
            for (const p603_f::I32 c : p603_f::cells_of(r, N)) core.push_back(c);
        }
    }
    REQUIRE_FALSE(core.empty());
    const ProcessResult r = sb.cli({"render", "--db", u8(db), "--composite", "map", "--markers", "--out", u8(sb.file("m.png"))});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    const pngtest::Image img = png_of(sb.file("m.png"));
    REQUIRE(img.ok);
    std::size_t hits = 0;
    for (const p603_f::I32 c : core) {
        const std::size_t o = static_cast<std::size_t>(c) * 3U;
        const p603_f::Rgb k = p603_f::ROUTE_ROAD_CORE;   // look round two: (250, 236, 196)
        hits += img.rgb[o] == k.r && img.rgb[o + 1] == k.g && img.rgb[o + 2] == k.b ? 1U : 0U;
    }
    // most core cells show ROUTE_ROAD_CORE; the rest lie under a marker glyph
    CHECK(hits * 2U > core.size());
}

}  // TEST_SUITE
