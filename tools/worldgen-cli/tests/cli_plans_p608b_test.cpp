// worldgen-cli and P6-08b richer race kits [B] (docs/specs/p6-08b-richer-race-kits.md r1) 25.1
// `worldgen-cli-tests-plans-p608b`: report v14's twelve new [plans] lines against the stored tables (19), `render --plan`
// on a ruin of decay 3 or 4 and on a dwarf hold with halls below (8), and in the slow suite the identity of every table,
// layer and history report but meta and the three plan tables on shipped seeds 0 and 1 at 1024 against 0.54.0
// (worldgen/tests/golden/p6-08b-identity.txt, 25.3).
//
// Every case needs generator 0.55.0 and the switch UNMAPPED_P608B_API (worldgen/tests/derive/p6_08b_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_08b_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608B_API 1   // (the same switch as worldgen/tests/derive/p6_08b_api.hpp)

namespace {

using namespace clitest;
namespace pb = p608b_f;

bool integrated() {
#if defined(UNMAPPED_P608B_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))));   // P6-08c integration
#else
    return false;
#endif
}
// P6-08c integration: superseded at 0.56.0 by cli_plans_p608c_test.cpp (identity against 0.55.0, report v15).
#define P608B_CLI_RETIRED_AT_056()                                                          \
    do {                                                                                    \
        if (worldgen::GENERATOR_VERSION != std::string_view("0.55.0")) {                    \
            MESSAGE("P6-08b case superseded at 0.56.0 by the P6-08c tests: not run");       \
            return;                                                                         \
        }                                                                                   \
    } while (false)
#define P608B_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-08b not integrated (UNMAPPED_P608B_API, generator 0.55.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512) {
    return sb.generate({"--out", u8(sb.file(name + ".db")), "--data", u8(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"), "--seed",
                        std::to_string(seed), "--map-size", std::to_string(size)});
}
std::string run_ok(const Sandbox& sb, const std::vector<std::string>& args) {
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
std::map<std::string, std::string> plans_block(const std::string& report) {
    std::map<std::string, std::string> kv;
    const std::size_t at = report.find("\n[plans]\n");
    REQUIRE(at != std::string::npos);
    for (const std::string& l : lines_of(report.substr(at + 9))) {
        const std::size_t eq = l.find(" = ");
        if (eq != std::string::npos) kv[l.substr(0, eq)] = l.substr(eq + 3);
    }
    return kv;
}

}  // namespace

TEST_SUITE("plans") {

TEST_CASE("cli P6-08b 19: report v14's new [plans] lines agree with the stored tables and meta") {
    P608B_CLI_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world");
    const std::string rep = run_ok(sb, {"report", "--db", u8(db)});
    CHECK(starts_with(rep, "# worldgen report v14\n"));
    const auto kv = plans_block(rep);
    const pb::World w = pb::load_world(u8(db));
    std::int64_t squares = 0, access = 0, tunnels = 0, rows = 0, lots = 0;
    std::vector<std::int64_t> civic(7, 0);
    std::map<std::int64_t, std::int64_t> lots_of;
    for (const pb::Part& p : w.parts) {
        squares += p.kind == 7 && p.use == 10;
        access += p.kind == 5 && p.use == 6;
        tunnels += p.kind == 11;
        if (p.kind == 12) {
            ++rows;
            lots += p.use;
            lots_of[p.plan] += p.use;
        }
        if (p.kind == 7 && p.use >= 17 && p.use <= 23) ++civic[static_cast<std::size_t>(p.use - 17)];
    }
    std::string cv;
    for (std::size_t i = 0; i < 7; ++i) cv += (i ? "/" : "") + pb::d(civic[i]);
    // lots_p50_town: the lower median over standing plans of kind 3 (B-17: plans with no lot count as 0)
    std::vector<std::int64_t> town;
    for (const auto& r : w.plan_rows) {
        if (r[14].integer == 0 && pb::plan_kind(w, r[2].integer) == 3) town.push_back(lots_of.count(r[0].integer) ? lots_of[r[0].integer] : 0);
    }
    std::sort(town.begin(), town.end());
    const std::int64_t p50 = town.empty() ? 0 : town[(town.size() - 1) / 2];
    CHECK(kv.at("squares") == pb::d(squares));
    CHECK(kv.at("civic") == cv);
    CHECK(kv.at("access_lanes") == pb::d(access));
    CHECK(kv.at("tunnels") == pb::d(tunnels));
    CHECK(kv.at("lot_rows") == pb::d(rows));
    CHECK(kv.at("lots") == pb::d(lots));
    CHECK(kv.at("lots_p50_town") == pb::d(p50));
    for (const char* k : {"recentred", "civic_unplaced", "floor_missed", "landmarks_by_access", "landmarks_unreached"})
        CHECK(kv.at(k) == w.meta.at(std::string("plans.") + k));
}

TEST_CASE("cli P6-08b 8: render --plan draws a ruin of decay 3 or 4 and a dwarf hold with halls below") {
    P608B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world", 0, 512);
    const pb::World w = pb::load_world(u8(db));
    std::int64_t ruin = -1, hold = -1;
    std::int64_t dwarf = -1;
    for (const auto& r : w.kit_rows) {
        if (r[1].bytes == "dwarf") dwarf = r[0].integer;
    }
    for (const auto& r : w.plan_rows) {
        if (ruin < 0 && r[14].integer >= 3) ruin = r[2].integer;
        if (hold < 0 && r[3].integer == dwarf) {
            for (const pb::Part* p : w.parts_of(r[0].integer)) {
                if (p->kind == 11) hold = r[2].integer;
            }
        }
    }
    int drawn = 0;
    for (const std::int64_t s : {ruin, hold}) {
        if (s < 0) continue;
        CAPTURE(s);
        const fs::path png = sb.file("plan-" + pb::d(s) + ".png");
        run_ok(sb, {"render", "--db", u8(db), "--plan", pb::d(s), "--scale", "1", "--no-legend", "--out", u8(png)});
        const pngtest::Image img = pngtest::decode(read_bytes(u8(png)));
        REQUIRE(img.ok);
        CHECK(img.width == img.height);
        ++drawn;
    }
    if (ruin < 0 || hold < 0) MESSAGE("seed 0 at 512 lacks " << (ruin < 0 ? "a ruin of decay 3 or 4 " : "") << (hold < 0 ? "a dwarf hold with a tunnel" : ""));
    CHECK(drawn > 0);
}

}  // TEST_SUITE

TEST_SUITE("plans-p608b-cli-slow" * doctest::skip()) {

TEST_CASE("cli P6-08b 25.3 (slow): shipped seeds 0 and 1 at 1024 keep every 0.54.0 table but the plan tables, every layer and both history reports") {
    P608B_CLI_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const std::vector<std::string> want = pb::identity_lines_b();
    std::vector<std::string> got;
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const fs::path db = make(sb, name, seed, 1024);
        for (const std::string& line : lines_of(run_ok(sb, {"hash", "--db", u8(db), "--detail"}))) {
            if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table plan_kit ") ||
                starts_with(line, "table site_plan ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))))
                continue;
            got.push_back(name + " " + line);
        }
        for (const std::string level : {"summary", "full"}) {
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
