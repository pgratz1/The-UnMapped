// worldgen-cli and P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1) 22.1 `worldgen-cli-tests-sky`: `generate
// --until creatures`, `--until sky` and the full run (3), report v17 with and without [sky] (15), `render --sky 1` and `--sky
// 8` (16: the file name and a 1024 x 1024 RGBA PNG; the pixel hashes are the library golden test's, since the test PNG reader
// reads RGB only), the refusal without tides and of a tide outside 1 to 15, and the data roots sky-tight (refused by
// sky_ranges) and sky-overlap (the stage's separation fatal of 7), whose messages are the golden's `tight` lines.
//
// Every case needs generator 0.58.0 and the switch UNMAPPED_P608D_API (worldgen/tests/derive/p6_08d_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_08d_checks.hpp"
#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608D_API 1   // (the same switch as worldgen/tests/derive/p6_08d_api.hpp)

namespace {

using namespace clitest;
namespace pd = p608d_f;

bool integrated() {
#if defined(UNMAPPED_P608D_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))));
#else
    return false;
#endif
}
#define P608D_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-08d not integrated (UNMAPPED_P608D_API, generator 0.58.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

fs::path game_data() { return fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"; }
std::vector<std::string> gen_args(const Sandbox& sb, const std::string& name, const fs::path& data, std::uint64_t seed, int size,
                                  const std::string& until) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(data), "--seed", std::to_string(seed),
                                     "--map-size", std::to_string(size)};
    if (!until.empty()) {
        args.push_back("--until");
        args.push_back(until);
    }
    return args;
}
fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512, const std::string& until = "") {
    return sb.generate(gen_args(sb, name, game_data(), seed, size, until));
}
std::string run_ok(const Sandbox& sb, const std::vector<std::string>& args) {
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
// a copy of game/data with derive/sky.toml from the fixture `name` (worldgen/tests/data/sky/<name>)
fs::path root_with(const Sandbox& sb, const std::string& name) {
    const fs::path root = sb.file("root-" + name);
    fs::copy(game_data(), root, fs::copy_options::recursive);
    fs::copy_file(pd::fixture_path(name), root / "derive" / "sky.toml", fs::copy_options::overwrite_existing);
    return root;
}
std::vector<std::string> sky_lines(const std::string& report) { return pd::sky_block(report); }
bool has_table_line(const std::string& detail, const std::string& table) { return detail.find("\ntable " + table + " ") != std::string::npos; }

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-08d 3, 11.4, 15: --until creatures writes no sky, --until sky all but hooks, the full run both") {
    P608D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path cre = make(sb, "creatures", 0, 512, "creatures"), sky = make(sb, "sky", 0, 512, "sky"), full = make(sb, "full", 0, 512);
    const std::string hc = run_ok(sb, {"hash", "--db", u8(cre), "--detail"}), hs = run_ok(sb, {"hash", "--db", u8(sky), "--detail"}),
                      hf = run_ok(sb, {"hash", "--db", u8(full), "--detail"});
    for (const std::string& t : pd::new_tables()) {
        CAPTURE(t);
        CHECK(has_table_line(hs, t));
        CHECK(has_table_line(hf, t));
    }
    // the five tables are empty in the creatures world and the same in the sky and the full world
    std::string sky_tables_s, sky_tables_f;
    for (const std::string& t : pd::new_tables()) {
        const auto line_of = [&](const std::string& h) {
            const auto at = h.find("\ntable " + t + " ");
            return at == std::string::npos ? std::string() : h.substr(at + 1, h.find('\n', at + 1) - at - 1);
        };
        sky_tables_s += line_of(hs) + "\n";
        sky_tables_f += line_of(hf) + "\n";
    }
    CHECK(sky_tables_s == sky_tables_f);
    const std::string rc = run_ok(sb, {"report", "--db", u8(cre)}), rs = run_ok(sb, {"report", "--db", u8(sky)}),
                      rf = run_ok(sb, {"report", "--db", u8(full)});
    CHECK(rc.rfind(std::string(pd::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(rf.rfind(std::string(pd::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(sky_lines(rc).empty());
    CHECK(sky_lines(rs) == sky_lines(rf));
    CHECK(sky_lines(rf) == pd::case_lines("sky-small-0-512", "report"));   // shipped data = sky-small (22.4)
}

TEST_CASE("cli P6-08d 16: render --sky 1 and --sky 8 write <stem>.sky-<t>.png, 1024 x 1024 RGBA") {
    P608D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "w", 0, 512);
    for (const int t : {1, 8}) {
        CAPTURE(t);
        // S-17, settled at integration (I-3): spec 16's file name <stem>.sky-<t>.png is the default output; an
        // explicit --out PATH is used as given (P0-04 4), like every other render.
        run_ok(sb, {"render", "--db", u8(db), "--sky", std::to_string(t)});
        const fs::path got = sb.out_dir() / (u8(db.stem()) + ".sky-" + std::to_string(t) + ".png");
        REQUIRE(fs::exists(got));
        const fs::path dir = sb.file("sky-" + std::to_string(t));
        fs::create_directories(dir);
        run_ok(sb, {"render", "--db", u8(db), "--sky", std::to_string(t), "--out", u8(dir / "s.png")});
        REQUIRE(fs::exists(dir / "s.png"));
        CHECK(read_bytes(dir / "s.png") == read_bytes(got));
        const Bytes b = read_bytes(got);
        REQUIRE(b.size() > 33U);
        const auto be32 = [&](std::size_t o) {
            return (std::uint32_t{b[o]} << 24U) | (std::uint32_t{b[o + 1]} << 16U) | (std::uint32_t{b[o + 2]} << 8U) | std::uint32_t{b[o + 3]};
        };
        CHECK(be32(16) == 1024U);
        CHECK(be32(20) == 1024U);
        CHECK(b[24] == 8U);   // bit depth
        CHECK(b[25] == 6U);   // RGBA
    }
}

TEST_CASE("cli P6-08d 16: render --sky refuses a world without tides and a tide outside 1 to 15") {
    P608D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path cre = make(sb, "creatures", 0, 512, "creatures"), full = make(sb, "full", 0, 512);
    const ProcessResult r = sb.cli({"render", "--db", u8(cre), "--sky", "1", "--out", u8(sb.file("x.png"))});
    CHECK(r.exit_code != EXIT_OK);
    CHECK(r.err.find("sky: the world has no tides") != std::string::npos);
    for (const char* t : {"0", "16", "-1", "x"}) {
        CAPTURE(t);
        const ProcessResult q = sb.cli({"render", "--db", u8(full), "--sky", t, "--out", u8(sb.file("y.png"))});
        CHECK(q.exit_code != EXIT_OK);
    }
}

TEST_CASE("cli P6-08d 7, 8, 22.4: sky-tight is refused by sky_ranges; sky-overlap stops the stage with the separation fatal") {
    P608D_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const auto tight = pd::golden_with("tight sky-tight ");
    REQUIRE(tight.size() == 1U);
    const ProcessResult a = sb.cli([&] {
        auto v = gen_args(sb, "tight", root_with(sb, "sky-tight"), 0, 512, "");
        v.insert(v.begin(), "generate");
        return v;
    }());
    CHECK(a.exit_code != EXIT_OK);
    CHECK_MESSAGE(a.err.find(tight[0].substr(std::string("tight sky-tight ").size())) != std::string::npos, a.err);
    const auto over = pd::golden_with("tight sky-overlap 0 ");
    REQUIRE(over.size() == 1U);
    const ProcessResult b = sb.cli([&] {
        auto v = gen_args(sb, "overlap", root_with(sb, "sky-overlap"), 0, 512, "");
        v.insert(v.begin(), "generate");
        return v;
    }());
    CHECK(b.exit_code != EXIT_OK);
    CHECK_MESSAGE(b.err.find(over[0].substr(std::string("tight sky-overlap 0 ").size())) != std::string::npos, b.err);
}

}  // TEST_SUITE
