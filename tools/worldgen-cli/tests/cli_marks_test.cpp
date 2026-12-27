// worldgen-cli and P6-05 land marks (docs/specs/p6-05-land-marks.md r1) 20.1, 20.2 item 6 and 7:
// `worldgen-cli-tests-marks`: `generate --until sites` and `--until marks` (3), `report` v6 with and without
// [land_marks] (13), `render --land-marks` (14.2: the tint where a mark is shown, nothing without the option), and
// invariant 5 of 17 (every table of 0.46.0 but `meta`, and every layer, as the --until sites run).
//
// Every case needs generator 0.47.0 and the switch UNMAPPED_P605_API (worldgen/tests/derive/p6_05_api.hpp); before
// integration each returns with a MESSAGE. The rows are read and drawn with the test writer's port (p6_05_checks.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_05_checks.hpp"
#include "../../../worldgen/tests/p6_06a_r2_switch.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P605_API 1   // (the same switch as worldgen/tests/derive/p6_05_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P605_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.47.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));   // P6-04a: no mark moves
#else
    return false;
#endif
}
#define P605_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-05 not integrated (UNMAPPED_P605_API, generator 0.47.0): case not run");   \
            return;                                                                                \
        }                                                                                          \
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
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table layer ") || starts_with(line, "table rock_district ") || starts_with(line, "table plan_kit ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))) || starts_with(line, "table site_plan ") || (starts_with(line, "layer rock_district ") || starts_with(line, "table matter")) || starts_with(line, "table land_mark ") ||
            (starts_with(line, "table spellbook ") || starts_with(line, "table chronicle ") || starts_with(line, "table quest_"))) continue;   // P6-06: the stage spellbooks after marks
        out.push_back(line);
    }
    return out;
}

}  // namespace

TEST_SUITE("marks") {

TEST_CASE("cli P6-05 3, 13, 17 invariant 5: --until sites and --until marks; report v6 with [land_marks] only on the full run") {
    P605_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path sites = make(sb, "sites", "sites");
    const fs::path full = make(sb, "full", "marks");
    const fs::path dflt = make(sb, "default", "");
    {
        auto a = worldgen::db::WorldReader::open(u8(sites));
        auto b = worldgen::db::WorldReader::open(u8(full));
        REQUIRE(a.ok());
        REQUIRE(b.ok());
        const auto sa = a.value().stages(), sb_ = b.value().stages();
        CHECK(std::find(sa.begin(), sa.end(), "marks") == sa.end());
        REQUIRE_FALSE(sb_.empty());
        CHECK(sb_.back() == "marks");
    }
    {   // --until marks is the full run but for the stage spellbooks (P6-06), which follows it
        CHECK(detail_of(sb, full) == detail_of(sb, dflt));
    }
    const std::string rs = report_of(sb, sites), rf = report_of(sb, full);
    CHECK(starts_with(rs, "# worldgen report v23\n"));
    CHECK(starts_with(rf, "# worldgen report v23\n"));
    CHECK(rs.find("[land_marks]") == std::string::npos);
    const std::size_t at = rf.find("\n[land_marks]\n");
    REQUIRE(at != std::string::npos);
    CHECK(rf.find("\n[derived_sites]\n") < at);
    // the block is the port's
    const p605_f::World w = p605_f::load_world(u8(full));
    REQUIRE(w.stored.has_value());
    const auto t = p605_f::tuning_from_meta(w);
    REQUIRE(t.has_value());
    std::string want;
    for (const std::string& l : p605_f::land_mark_lines(w, *w.stored, *t)) want += l + "\n";
    CHECK(rf.substr(at + 1, want.size()) == want);
    // every line before the block is the --until sites report's but for the stage's meta lines
    std::set<std::string> ls;
    for (const std::string& l : lines_of(rs)) ls.insert(l);
    for (const std::string& l : lines_of(rf.substr(0, at + 1))) {
        if (ls.count(l) != 0U) continue;
        const bool known = starts_with(l, "marks.") || starts_with(l, "stages = ") || starts_with(l, "meta = ") || starts_with(l, "land_mark = ") ||
                           starts_with(l, "spellbooks.") || starts_with(l, "spellbook = ");   // P6-06: spellbooks after marks
        CHECK_MESSAGE(known, "a line before [land_marks] that the --until sites report lacks: " << l);
    }
    // invariant 5
    CHECK(detail_of(sb, sites) == detail_of(sb, full));
}

TEST_CASE("cli P6-05 14.2, 20.2 item 7: render --markers tints land marks first, as the port's draw_land_marks; --no-land-marks turns them off") {
    P605_CLI_REQUIRE_INTEGRATED();
    P606A_REQUIRE_R2();   // the port draws by P6-06a r2 15.1
    Sandbox sb;
    const fs::path db = make(sb, "world", "");
    const p605_f::World w = p605_f::load_world(u8(db));
    REQUIRE(w.stored.has_value());
    REQUIRE_FALSE(w.stored->empty());
    const auto png = [&](const std::vector<std::string>& extra, const std::string& name) {
        std::vector<std::string> args = {"render", "--db", u8(db), "--composite", "map", "--out", u8(sb.file(name))};
        args.insert(args.end(), extra.begin(), extra.end());
        const ProcessResult r = sb.cli(args);
        INFO("stderr: ", r.err);
        REQUIRE(r.exit_code == EXIT_OK);
        // render writes <out> for the plain map and a year-suffixed name with --year/--markers (P4-04): take the one file
        fs::path got;
        for (const auto& e : fs::directory_iterator(sb.file(""))) {
            const std::string f = e.path().filename().string();
            if (f.rfind(name.substr(0, name.size() - 4), 0) == 0 && e.path().extension() == ".png") got = e.path();
        }
        REQUIRE_FALSE(got.empty());
        const std::vector<std::uint8_t> bytes = read_bytes(got);
        const pngtest::Image img = pngtest::decode(bytes);
        REQUIRE(img.ok);
        fs::remove(got);
        return img.rgb;
    };
    for (const p605_f::I64 year : {w.E / 2, w.E}) {
        CAPTURE(year);
        const std::string y = std::to_string(year);
        const std::vector<std::uint8_t> plain = png({}, "plain.png")  /* integration: render refuses --year on map without --markers (P4-04) */;
        const std::vector<std::uint8_t> off = png({"--year", y, "--markers", "--no-land-marks"}, "off.png");
        const std::vector<std::uint8_t> on = png({"--year", y, "--markers"}, "on.png");
        REQUIRE(plain.size() == on.size());
        REQUIRE(off.size() == on.size());
        CHECK(on != off);
        // the overlay's order puts land marks first: wherever no later overlay drew (off equals plain), the pixel with
        // land marks is the port's tint of the plain map
        std::vector<std::uint8_t> want = plain;
        p605_f::draw_land_marks(want, w.N, w.N, 1, *w.stored, w.region, year);
        std::size_t free_px = 0, bad = 0;
        for (std::size_t i = 0; i + 2 < on.size(); i += 3) {
            if (off[i] != plain[i] || off[i + 1] != plain[i + 1] || off[i + 2] != plain[i + 2]) continue;
            ++free_px;
            bad += (on[i] != want[i] || on[i + 1] != want[i + 1] || on[i + 2] != want[i + 2]) ? 1U : 0U;
        }
        CHECK(free_px > on.size() / 6U);
        CHECK(bad == 0U);
    }
}

TEST_CASE("cli P6-05 11: the generated table passes the port's reader checks under its meta tuning") {
    P605_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "full", "");
    const p605_f::World w = p605_f::load_world(u8(db));
    REQUIRE(w.stored.has_value());
    CHECK(w.stored->size() > 0U);   // a witness on seed 1 at 512, not a rule
    const auto t = p605_f::tuning_from_meta(w);
    REQUIRE(t.has_value());
    CHECK(p605_f::land_mark_tables_problem(w, *w.stored, *t).empty());
    const p605_f::Derived dd = p605_f::derive(w, *t);
    CHECK(dd.rows == *w.stored);
}

}  // TEST_SUITE
