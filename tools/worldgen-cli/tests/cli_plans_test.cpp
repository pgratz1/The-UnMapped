// worldgen-cli and P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r3a) 27.1 `worldgen-cli-tests-plans`:
// `generate --until rock` and the full run (3), report v13 with and without [plans] (20), `render --plan` and
// `render --composite map --plans` (21), and in the slow suite the identity of every 0.53.0 table, layer and history
// report on shipped seeds 0 and 1 at 1024 (24 invariant 7, PN2; worldgen/tests/golden/p6-08-identity.txt).
//
// Every case needs generator 0.54.0 and the switch UNMAPPED_P608A_API (worldgen/tests/derive/p6_08_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_08_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608A_API 1   // (the same switch as worldgen/tests/derive/p6_08_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P608A_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.55.0");   // P6-08b integration
#else
    return false;
#endif
}
bool retired_055() { return worldgen::GENERATOR_VERSION != std::string_view("0.54.0"); }
// P6-08b integration: superseded at 0.55.0 by cli_plans_p608b_test.cpp (report v14); retired.
#define P608_RETIRED_AT_055()                                                           \
    do {                                                                          \
        if (retired_055()) {                                                  \
            MESSAGE("P6-08 case superseded at 0.55.0 by the P6-08b tests: not run");  \
            return;                                                                \
        }                                                                          \
    } while (false)

#define P608A_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                            \
        if (!integrated()) {                                                                        \
            MESSAGE("P6-08 not integrated (UNMAPPED_P608A_API, generator 0.54.0): case not run");   \
            return;                                                                                 \
        }                                                                                           \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, const std::string& until, std::uint64_t seed = 1, int size = 512) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"),
                                     "--seed", std::to_string(seed), "--map-size", std::to_string(size)};
    if (!until.empty()) {
        args.push_back("--until");
        args.push_back(until);
    }
    return sb.generate(args);
}
std::string run_ok(const Sandbox& sb, const std::vector<std::string>& args) {
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
std::vector<std::string> detail_of(const Sandbox& sb, const fs::path& db) {
    std::vector<std::string> out;
    for (const std::string& line : lines_of(run_ok(sb, {"hash", "--db", u8(db), "--detail"}))) {
        if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table plan_kit ") ||
            starts_with(line, "table site_plan ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))))
            continue;
        out.push_back(line);
    }
    return out;
}

}  // namespace

TEST_SUITE("plans") {

TEST_CASE("cli P6-08 3, 20, 24 invariant 7: --until rock skips plans; report v13 with [plans] last only on the full run") {
    P608_RETIRED_AT_055();
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path rock = make(sb, "rock", "rock");
    const fs::path full = make(sb, "full", "");
    {
        auto a = worldgen::db::WorldReader::open(u8(rock));
        auto b = worldgen::db::WorldReader::open(u8(full));
        REQUIRE(a.ok());
        REQUIRE(b.ok());
        const auto sa = a.value().stages(), sbs = b.value().stages();
        CHECK(std::find(sa.begin(), sa.end(), "plans") == sa.end());
        REQUIRE_FALSE(sbs.empty());
        CHECK(sbs.back() == "plans");
    }
    const std::string rr = run_ok(sb, {"report", "--db", u8(rock)}), rf = run_ok(sb, {"report", "--db", u8(full)});
    CHECK(starts_with(rr, "# worldgen report v13\n"));
    CHECK(starts_with(rf, "# worldgen report v13\n"));
    CHECK(rr.find("[plans]") == std::string::npos);
    const std::size_t at = rf.find("\n[plans]\n");
    REQUIRE(at != std::string::npos);
    CHECK(rf.find("\n[", at + 1) == std::string::npos);
    // every other table and layer as the --until rock run
    CHECK(detail_of(sb, rock) == detail_of(sb, full));
    // the [plans] lines agree with the stored tables where the port can count them
    const p608_f::World w = p608_f::load_world(u8(full));
    const std::string block = rf.substr(at + 1);
    CHECK(block.find("\nplans = " + p608_f::d(static_cast<std::int64_t>(w.plan_rows.size())) + "\n") != std::string::npos);
    CHECK(block.find("\nparts = " + p608_f::d(static_cast<std::int64_t>(w.part_rows.size())) + "\n") != std::string::npos);
    std::int64_t bytes = 0;
    for (const auto& p : w.parts) bytes += static_cast<std::int64_t>(p.blob.size());
    CHECK(block.find("\npoint_bytes = " + p608_f::d(bytes) + "\n") != std::string::npos);
}

TEST_CASE("cli P6-08 21: render --plan writes the box C +- (max r_k + 48) m at S pixels a metre; map --plans renders") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world", "");
    const p608_f::World w = p608_f::load_world(u8(db));
    REQUIRE_FALSE(w.plan_rows.empty());
    const auto& row = w.plan_rows.front();
    const auto ps = w.parts_of(row[0].integer);
    REQUIRE_FALSE(ps.empty());
    const p608_f::Pt C = {row[9].integer, row[10].integer};
    std::int64_t maxr = 0;   // max r_k: the footprint vertices are C + off(r_k, k0 + k)
    for (const auto& v : ps[0]->pts) maxr = std::max(maxr, p608_f::isqrt(p608_f::norm2(p608_f::sub(v, C))) + 1);
    for (const int scale : {1, 2}) {
        CAPTURE(scale);
        // --out is a file path (output.cpp): scale 1 names its file, scale 2 takes the default `<stem>.plan-<id>.png`
        fs::path png;
        if (scale == 1) {
            png = sb.file("plan-1.png");
            run_ok(sb, {"render", "--db", u8(db), "--plan", p608_f::d(row[2].integer), "--scale", "1", "--no-legend", "--out", u8(png)});
        } else {
            png = sb.out_dir() / ("world.plan-" + p608_f::d(row[2].integer) + ".png");
            run_ok(sb, {"render", "--db", u8(db), "--plan", p608_f::d(row[2].integer), "--scale", std::to_string(scale), "--no-legend"});  // P6-08d: the square picture without the panel
        }
        REQUIRE(fs::exists(png));
        std::vector<fs::path> pngs{png};
        CHECK(pngs[0].filename().string().find("plan-") != std::string::npos);
        const pngtest::Image img = pngtest::decode(read_bytes(u8(pngs[0])));
        REQUIRE(img.ok);
        // side = (2 * (max r_k + 48) + 1) * S, max r_k read back from the vertices within 1 m (rounding of off)
        const std::int64_t side = static_cast<std::int64_t>(img.width);
        CHECK(img.width == img.height);
        CHECK(side >= (2 * (maxr - 2 + 48) + 1) * scale);
        CHECK(side <= (2 * (maxr + 48) + 1) * scale);
    }
    CHECK(sb.cli({"render", "--db", u8(db), "--plan", "999999", "--out", u8(sb.file("none"))}).exit_code != EXIT_OK);
    run_ok(sb, {"render", "--db", u8(db), "--composite", "map", "--plans", "--out", u8(sb.file("map-plans.png"))});
    const fs::path rock = make(sb, "rock", "rock");
    CHECK(sb.cli({"render", "--db", u8(rock), "--plan", "1", "--out", u8(sb.file("no"))}).exit_code != EXIT_OK);
}

}  // TEST_SUITE

TEST_SUITE("plans-cli-slow" * doctest::skip()) {

TEST_CASE("cli P6-08 24 invariant 7, PN2 (slow): shipped seeds 0 and 1 at 1024 keep every 0.53.0 table, layer and history report") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    std::vector<std::string> want;
    for (const std::string& l : p608_f::identity_lines()) want.push_back(l);
    std::vector<std::string> got;
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const fs::path db = make(sb, name, "", seed, 1024);
        for (const std::string& l : detail_of(sb, db)) got.push_back(name + " " + l);
        for (const std::string level : {"summary", "full"}) {
            // as the reference: split on LF keeping the empty last piece, drop generator_version, join with LF
            const std::string out = run_ok(sb, {"report", "--db", u8(db), "--history", "--level", level});
            std::string txt;
            bool firstl = true;
            std::size_t a = 0;
            while (true) {
                const std::size_t b = out.find('\n', a);
                const std::string l = out.substr(a, b == std::string::npos ? std::string::npos : b - a);
                if (l.find("generator_version") == std::string::npos) {
                    txt += (firstl ? "" : "\n") + l;
                    firstl = false;
                }
                if (b == std::string::npos) break;
                a = b + 1;
            }
            got.push_back(name + " history " + level + " " + worldgen::sha256_hex(std::string_view(txt)));
        }
    }
    CHECK(got == want);
}

}  // TEST_SUITE
