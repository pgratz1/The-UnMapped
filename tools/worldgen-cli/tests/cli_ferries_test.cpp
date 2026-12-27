// worldgen-cli and P6-06a ferry crossings (docs/specs/p6-06a-ferries-and-mark-sizes.md r1) 2.8, 2.9, 9:
// `worldgen-cli-tests-ferries`: a world generated with `--data worldgen/tests/data/ferry` (the shipped data with
// bridge_cells 0), its `report` v9 with the [routes] block of the port (`ferries` and `ferry_cells` after `bridges`), and
// `render --markers` drawing a ferry's crossing as cased road dashes (pass 3a, r2 15.2; ROUTE_FERRY is gone). The world
// is seed 57 at 512; FE2's ferries are at 1024 (slow suite of worldgen-tests), so a case that needs a ferry row reports
// when the 512 world has none.
//
// Every case needs generator 0.50.0 and the switch UNMAPPED_P606A_API (worldgen/tests/derive/p6_06a_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_03_checks.hpp"
#include "../../../worldgen/tests/p6_06a_r2_switch.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P606A_API 1   // (the same switch as worldgen/tests/derive/p6_06a_api.hpp)

namespace {

using namespace clitest;

bool integrated() {
#if defined(UNMAPPED_P606A_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))));
#else
    return false;
#endif
}
#define P606A_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                            \
        if (!integrated()) {                                                                        \
            MESSAGE("P6-06a not integrated (UNMAPPED_P606A_API, generator 0.50.0): case not run");  \
            return;                                                                                 \
        }                                                                                           \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, const std::string& root) {
    const fs::path data = root == "shipped" ? fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"
                                            : fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "worldgen" / "tests" / "data" / root;
    return sb.generate({"--out", u8(sb.file(name + ".db")), "--data", u8(data), "--seed", "57", "--map-size", "512"});
}
std::string report_of(const Sandbox& sb, const fs::path& db) {
    const ProcessResult r = sb.cli({"report", "--db", u8(db)});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
p603_f::Inputs inputs_of(const fs::path& db) {
    p603_f::Tuning t = p603_f::interim();   // the port's values (meta gives the reader's limits)
    t["bridge_cells"] = 0;
    return p603_f::load_world(u8(db), t);
}

}  // namespace

TEST_SUITE("ferries") {

TEST_CASE("cli P6-06a 2.8: report v9 on a ferry world; [routes] is the port's with ferries and ferry_cells after bridges") {
    P606A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "ferry", "ferry");
    const std::string rep = report_of(sb, db);
    CHECK(starts_with(rep, "# worldgen report v23\n"));
    const p603_f::Inputs w = inputs_of(db);
    REQUIRE(w.stored.has_value());
    CHECK(w.meta.at("routes.ferry_permille") == "4000");
    CHECK(w.meta.at("routes.bridge_cells") == "0");
    std::string want;
    for (const std::string& l : p603_f::routes_lines(w, *w.stored, std::stoll(w.meta.at("routes.trails_untraced")))) want += l + "\n";
    CHECK(rep.find(want) != std::string::npos);
    const auto b = rep.find("\nbridges = "), f = rep.find("\nferries = "), fc = rep.find("\nferry_cells = ");
    REQUIRE(b != std::string::npos);
    REQUIRE(f != std::string::npos);
    REQUIRE(fc != std::string::npos);
    CHECK(b < f);
    CHECK(f < fc);
    // bridge_cells 0: no road row of trace 1 to 3 holds a lake or sea cell (the report's `bridges` also counts river
    // bridges, P6-03 16, so it need not be 0); every wet cell of a road lies on a ferry's crossing.
    for (const p603_f::Row& r : *w.stored) {
        if (r.kind != 1 && r.kind != 2) continue;
        const auto cells = p603_f::decode_points(r.points, w.N);
        REQUIRE(cells.has_value());
        for (const auto c : *cells) {
            if (w.grid.water[static_cast<std::size_t>(c)] >= 2) CHECK(r.trace == 4);
        }
    }
}

TEST_CASE("cli P6-06a 2.8, FE1: report v9 on a shipped world; no ferry and roads_by_trace of five counts starting 0/ and ending /0") {
    P606A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const std::string rep = report_of(sb, make(sb, "shipped", "shipped"));
    CHECK(starts_with(rep, "# worldgen report v23\n"));
    CHECK(rep.find("\nferries = 0\n") != std::string::npos);
    CHECK(rep.find("\nferry_cells = 0\n") != std::string::npos);
    const auto at = rep.find("\nroads_by_trace = ");
    REQUIRE(at != std::string::npos);
    const std::string line = rep.substr(at + 1, rep.find('\n', at + 1) - at - 1);
    CHECK(std::count(line.begin(), line.end(), '/') == 4);
    CHECK(starts_with(line, "roads_by_trace = 0/"));
    CHECK(line.substr(line.size() - 2) == "/0");
}

TEST_CASE("cli P6-06a 2.9, r2 15.2: render --markers draws a ferry's dash cells in ROUTE_ROAD_CORE and leaves its gaps uncased") {
    P606A_CLI_REQUIRE_INTEGRATED();
    P606A_REQUIRE_R2();
    Sandbox sb;
    const fs::path db = make(sb, "ferry", "ferry");
    const p603_f::Inputs w = inputs_of(db);
    REQUIRE(w.stored.has_value());
    std::set<p603_f::I32> on, off;
    for (const p603_f::Row& r : *w.stored) {
        if (r.trace != p603_f::TRACE_FERRY || !p603_f::in_force(r, w.E)) continue;
        const auto cs = p603_f::cells_of(r, w.N);
        for (const p603_f::I32 c : p603_f::crossing_of_cells(cs, w.grid.water)) off.insert(c);
        for (const p603_f::I32 c : p603_f::ferry_dash_cells(cs, w.grid.water)) on.insert(c);
    }
    for (const p603_f::I32 c : on) off.erase(c);
    // a gap cell within 2 cells of a land cell of any road may carry that road's case or core: not judged
    std::set<p603_f::I32> land;
    for (const p603_f::Row& r : *w.stored) {
        for (const p603_f::I32 c : p603_f::cells_of(r, w.N)) {
            if (w.grid.water[p603_f::sz(c)] < p603_f::LAKE) land.insert(c);
        }
    }
    for (auto it = off.begin(); it != off.end();) {
        bool near = false;
        const p603_f::I64 x = *it % w.N, y = *it / w.N;
        for (p603_f::I64 dy = -2; dy <= 2 && !near; ++dy) {
            for (p603_f::I64 dx = -2; dx <= 2 && !near; ++dx) {
                const p603_f::I64 a = x + dx, b = y + dy;
                near = a >= 0 && b >= 0 && a < w.N && b < w.N && land.count(static_cast<p603_f::I32>(b * w.N + a)) != 0U;
            }
        }
        it = near ? off.erase(it) : std::next(it);
    }
    if (on.empty()) {
        MESSAGE("seed 57 at 512 with the ferry root holds no ferry in force at E: the drawing case is not run");
        return;
    }
    const ProcessResult r = sb.cli({"render", "--db", u8(db), "--composite", "map", "--markers", "--out", u8(sb.file("m.png"))});
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    const pngtest::Image img = pngtest::decode(read_bytes(sb.file("m.png")));
    REQUIRE(img.ok);
    const auto is = [&](p603_f::I32 c, p603_f::Rgb k) {
        const std::size_t o = static_cast<std::size_t>(c) * 3U;
        return img.rgb[o] == k.r && img.rgb[o + 1] == k.g && img.rgb[o + 2] == k.b;
    };
    std::size_t hits = 0, gaps = 0;
    for (const p603_f::I32 c : on) hits += is(c, p603_f::ROUTE_ROAD_CORE) ? 1U : 0U;
    for (const p603_f::I32 c : off) {
        gaps += (is(c, p603_f::ROUTE_ROAD_CORE) || is(c, p603_f::ROUTE_ROAD_EDGE) || is(c, p603_f::ROUTE_BRIDGE_EDGE)) ? 1U : 0U;
    }
    // most dash cells show the road's core (the rest lie under a marker glyph); no gap cell away from road land is cased
    CHECK(hits * 2U > on.size());
    CHECK(gaps == 0U);
}

}  // TEST_SUITE
