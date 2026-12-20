// worldgen-cli and P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r1) 23.1
// `worldgen-cli-tests-creatures`: `generate --until plans|moods|creatures` (3), report v16's [moods] and [creatures]
// blocks only when their stage ran (17), `render --markers` with `--no-moods` and `--no-creatures` (18), and in the slow
// suite the identity of every table, layer and history report but meta and the four new tables on shipped seeds 0 and
// 1 at 1024 against 0.56.0 (worldgen/tests/golden/p6-08a-identity.txt, 13.4).
//
// Every case needs generator 0.57.0 and the switch UNMAPPED_P608A_API (worldgen/tests/derive/p6_08a_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_08a_checks.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608A_API 1   // (the same switch as worldgen/tests/derive/p6_08a_api.hpp)

namespace {

using namespace clitest;
namespace pa = p608a_f;

bool integrated() {
#if defined(UNMAPPED_P608A_API)
    return worldgen::GENERATOR_VERSION == std::string_view("0.57.0");
#else
    return false;
#endif
}
#define P608A_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-08a not integrated (UNMAPPED_P608A_API, generator 0.57.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512, const std::string& until = "") {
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
std::vector<std::uint8_t> markers_png(const Sandbox& sb, const fs::path& db, const std::string& year, const std::vector<std::string>& extra,
                                      const std::string& name) {
    const fs::path dir = sb.file(name);
    fs::create_directories(dir);
    std::vector<std::string> args = {"render", "--db", u8(db), "--composite", "map", "--year", year, "--markers", "--out", u8(dir / "m.png")};
    args.insert(args.end(), extra.begin(), extra.end());
    run_ok(sb, args);
    // render writes a year-suffixed name with --markers (P4-04): take the one file
    fs::path got;
    for (const auto& e : fs::directory_iterator(dir)) {
        if (e.path().extension() == ".png") got = e.path();
    }
    REQUIRE_FALSE(got.empty());
    const pngtest::Image img = pngtest::decode(read_bytes(got));
    REQUIRE(img.ok);
    return img.rgb;
}

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-08a 3, 13.4, 17: --until plans, moods and creatures write the stages' tables, keys and report blocks only") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path plans = make(sb, "plans", 0, 512, "plans"), moods = make(sb, "moods", 0, 512, "moods"), full = make(sb, "full", 0, 512, "creatures");
    const std::string hp = run_ok(sb, {"hash", "--db", u8(plans), "--detail"}), hm = run_ok(sb, {"hash", "--db", u8(moods), "--detail"}),
                      hf = run_ok(sb, {"hash", "--db", u8(full), "--detail"});
    for (const char* t : {"table land_mood ", "table creature_kind ", "table creature_rule ", "table creature_place "}) {
        CAPTURE(t);
        const bool is_mood = std::string_view(t) == "table land_mood ";
        // Every world holds every table (the schema is fixed): a stage that has not run leaves its tables empty, so
        // their hash lines equal those of the world before it (integration reading I-2).
        const auto line_of = [t](const std::string& text) {
            const std::size_t at = text.find(t);
            return at == std::string::npos ? std::string() : text.substr(at, text.find('\n', at) - at);
        };
        REQUIRE_FALSE(line_of(hp).empty());
        CHECK((line_of(hm) != line_of(hp)) == is_mood);
        CHECK(line_of(hf) != line_of(hp));
    }
    const std::string rp = run_ok(sb, {"report", "--db", u8(plans)}), rm = run_ok(sb, {"report", "--db", u8(moods)}),
                      rf = run_ok(sb, {"report", "--db", u8(full)});
    for (const std::string* r : {&rp, &rm, &rf}) CHECK(starts_with(*r, "# worldgen report v16"));
    CHECK_FALSE(contains(rp, "\n[moods]\n"));
    CHECK(contains(rm, "\n[moods]\n"));
    CHECK_FALSE(contains(rm, "\n[creatures]\n"));
    CHECK(contains(rf, "\n[moods]\n"));
    CHECK(contains(rf, "\n[creatures]\n"));
    // 17: the blocks come after every v15 section, [moods] before [creatures], and say what the tables hold
    CHECK(rf.find("\n[moods]\n") < rf.find("\n[creatures]\n"));
    const pa::World w = pa::load_world(u8(full));
    CHECK(contains(rf, "\nmoods = " + pa::d(static_cast<pa::I64>(w.moods.size())) + "\n"));
    CHECK(contains(rf, "\nplaces = " + pa::d(static_cast<pa::I64>(w.places.size())) + "\n"));
    CHECK(contains(rf, "\nkinds = " + pa::d(static_cast<pa::I64>(w.kinds.size())) + "/" + pa::d(static_cast<pa::I64>(w.rules.size())) + "\n"));
}

TEST_CASE("cli P6-08a 18: render --markers draws moods and creatures; --no-moods and --no-creatures each remove theirs") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world");
    const pa::World w = pa::load_world(u8(db));
    REQUIRE_FALSE(w.moods.empty());
    REQUIRE_FALSE(w.places.empty());
    const std::string y = pa::d(w.E);
    const std::vector<std::uint8_t> on = markers_png(sb, db, y, {}, "on"), no_moods = markers_png(sb, db, y, {"--no-moods"}, "nomoods"),
                                    no_creatures = markers_png(sb, db, y, {"--no-creatures"}, "nocreatures"),
                                    none = markers_png(sb, db, y, {"--no-moods", "--no-creatures"}, "none");
    REQUIRE(on.size() == none.size());
    CHECK(on != no_moods);
    CHECK(on != no_creatures);
    CHECK(no_moods != none);
    CHECK(no_creatures != none);
    // the same options twice give the same bytes
    CHECK(markers_png(sb, db, y, {}, "on2") == on);
}

}  // TEST_SUITE

TEST_SUITE("creatures-cli-slow" * doctest::skip()) {

TEST_CASE("cli P6-08a 13.4 (slow): shipped seeds 0 and 1 at 1024 keep every 0.56.0 table but the new ones, every layer and both history reports") {
    P608A_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    std::vector<std::string> want, got;
    for (const std::string& l : pa::identity_golden_lines()) {
        if (starts_with(l, "shipped-0-1024 ") || starts_with(l, "shipped-1-1024 ")) want.push_back(l);
    }
    REQUIRE(want.size() > 100U);
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const fs::path db = make(sb, name, seed, 1024);
        for (const std::string& line : lines_of(run_ok(sb, {"hash", "--db", u8(db), "--detail"}))) {
            if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table land_mood ") ||
                starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || starts_with(line, "table creature_place "))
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
